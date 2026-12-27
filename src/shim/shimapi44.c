/*
 * shimapi44.c - RetroExtender shim: Core Audio (MMDevAPI / WASAPI) over the
 *               system's waveOut / waveIn
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The Core Audio interfaces are Windows Vista.  Chromium (and so Electron
 * and the Chromium browsers) plays and records only through them: without
 * CLSID_MMDeviceEnumerator it logs "CoCreateInstance(MMDeviceEnumerator)
 * failed: 80040154" and has no low-latency audio at all.  REXSHIM serves the
 * class (CoCreateInstance, shimapi11.c / shimapi16.c) on every system that
 * lacks it, with one endpoint per waveOut device (render) and per waveIn
 * device (capture) of the system:
 *
 *   IMMDeviceEnumerator  EnumAudioEndpoints, GetDefaultAudioEndpoint (device
 *                        0 of each kind; E_NOTFOUND where the system has
 *                        none), GetDevice by id, notification clients kept
 *   IMMDeviceCollection, IMMDevice (Activate, OpenPropertyStore, GetId,
 *                        GetState), IMMEndpoint
 *   IPropertyStore       PKEY_Device_FriendlyName, _DeviceDesc,
 *                        PKEY_DeviceInterface_FriendlyName (the device's
 *                        name from waveOutGetDevCaps / waveInGetDevCaps),
 *                        PKEY_AudioEngine_DeviceFormat, PKEY_AudioEndpoint_
 *                        FormFactor / _GUID
 *   IAudioClient(2, 3)   shared mode: the mix format is 32-bit float at the
 *                        device's rate (48000, else 44100, else 22050 Hz,
 *                        as waveOutOpen's WAVE_FORMAT_QUERY says) and channel
 *                        count; a client format of 16/24/32-bit PCM or float
 *                        with the same rate and channels is taken too.  The
 *                        engine period is 10 ms.  Exclusive mode is refused
 *                        (AUDCLNT_E_EXCLUSIVE_MODE_NOT_ALLOWED).
 *   IAudioRenderClient, IAudioCaptureClient, IAudioClock(2),
 *   ISimpleAudioVolume, IAudioStreamVolume, IAudioSessionControl(2),
 *   IAudioEndpointVolume (the waveOut volume)
 *
 * The engine: each stream has a ring of the client's buffer size.  A thread
 * keeps ten 10 ms blocks queued at the waveOut device (16-bit PCM): each
 * finished block is filled from the ring - converted, with the stream and
 * session volume - or with silence when the ring is empty, and written
 * again; the event of an event-driven client is set once per period.
 * Capture runs the other way from waveIn blocks into the ring, one packet
 * per period.  The clock follows waveOutGetPosition (bytes in shared mode,
 * as Windows does: frequency = rate * block align).  Client buffers are 100 ms
 * at least and ten blocks are queued: the engine thread runs on the system
 * timer (timeBeginPeriod(1) while it plays).
 */
#include <windows.h>
#include <mmsystem.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI
LPVOID WINAPI rex_CoTaskMemAlloc(SIZE_T n);                    /* shimapi11.c */
void WINAPI rex_CoTaskMemFree(LPVOID p);

#define A44_OK          ((HRESULT)0)
#define A44_FALSE       ((HRESULT)1)
#define A44_NOIFACE     ((HRESULT)0x80004002L)
#define A44_POINTER     ((HRESULT)0x80004003L)
#define A44_INVALID     ((HRESULT)0x80070057L)
#define A44_OOM         ((HRESULT)0x8007000EL)
#define A44_NOTFOUND    ((HRESULT)0x80070490L)              /* HRESULT_FROM_WIN32(ERROR_NOT_FOUND) */
#define A44_NOTIMPL     ((HRESULT)0x80004001L)
#define A44_NOTINIT     ((HRESULT)0x88890001L)
#define A44_ALREADY     ((HRESULT)0x88890002L)
#define A44_WRONGEP     ((HRESULT)0x88890003L)
#define A44_NOTSTOPPED  ((HRESULT)0x88890005L)
#define A44_TOOLARGE    ((HRESULT)0x88890006L)
#define A44_ORDER       ((HRESULT)0x88890007L)
#define A44_FORMAT      ((HRESULT)0x88890008L)
#define A44_SIZE        ((HRESULT)0x88890009L)
#define A44_EXCLUSIVE   ((HRESULT)0x8889000EL)
#define A44_EVNOTEXP    ((HRESULT)0x88890011L)
#define A44_EVNOTSET    ((HRESULT)0x88890014L)
#define A44_BUFERR      ((HRESULT)0x88890018L)
#define A44_EMPTY       ((HRESULT)0x08890001L)              /* AUDCLNT_S_BUFFER_EMPTY */
#define A44_NOTRUNNING  ((HRESULT)0x88890017L)              /* AUDCLNT_E_RESOURCES_INVALIDATED: unused */

static int geq44(const GUID *a, const GUID *b) { return a && b && memcmp(a, b, sizeof(GUID)) == 0; }
#define G44(n, a, b, c, d0, d1, d2, d3, d4, d5, d6, d7) static const GUID n = { a, b, c, { d0, d1, d2, d3, d4, d5, d6, d7 } }
G44(IID_Unk44,    0x00000000, 0x0000, 0x0000, 0xC0,0,0,0,0,0,0,0x46);
G44(CLSID_MMDE44, 0xBCDE0395, 0xE52F, 0x467C, 0x8E,0x3D,0xC4,0x57,0x92,0x91,0x69,0x2E);
G44(IID_MMDE44,   0xA95664D2, 0x9614, 0x4F35, 0xA7,0x46,0xDE,0x8D,0xB6,0x36,0x17,0xE6);
G44(IID_MMDC44,   0x0BD7A1BE, 0x7A1A, 0x44DB, 0x83,0x97,0xCC,0x53,0x92,0x38,0x7B,0x5E);
G44(IID_MMD44,    0xD666063F, 0x1587, 0x4E43, 0x81,0xF1,0xB9,0x48,0xE8,0x07,0x36,0x3F);
G44(IID_MMEP44,   0x1BE09788, 0x6894, 0x4089, 0x85,0x86,0x9A,0x2A,0x6C,0x26,0x5A,0xC5);
G44(IID_PS44,     0x886D8EEB, 0x8CF2, 0x4446, 0x8D,0x02,0xCD,0xBA,0x1D,0xBD,0xCF,0x99);
G44(IID_AC44,     0x1CB9AD4C, 0xDBFA, 0x4C32, 0xB1,0x78,0xC2,0xF5,0x68,0xA7,0x03,0xB2);
G44(IID_AC2_44,   0x726778CD, 0xF60A, 0x4EDA, 0x82,0xDE,0xE4,0x76,0x10,0xCD,0x78,0xAA);
G44(IID_AC3_44,   0x7ED4EE07, 0x8E67, 0x4CD4, 0x8C,0x1A,0x2B,0x7A,0x59,0x87,0xAD,0x42);
G44(IID_ARC44,    0xF294ACFC, 0x3146, 0x4483, 0xA7,0xBF,0xAD,0xDC,0xA7,0xC2,0x60,0xE2);
G44(IID_ACC44,    0xC8ADBD64, 0xE71E, 0x48A0, 0xA4,0xDE,0x18,0x5C,0x39,0x5C,0xD3,0x17);
G44(IID_CLK44,    0xCD63314F, 0x3FBA, 0x4A1B, 0x81,0x2C,0xEF,0x96,0x35,0x87,0x28,0xE7);
G44(IID_CLK2_44,  0x6F49FF73, 0x6727, 0x49AC, 0xA0,0x08,0xD9,0x8C,0xF5,0xE7,0x00,0x48);
G44(IID_SAV44,    0x87CE5498, 0x68D6, 0x44E5, 0x92,0x15,0x6D,0xA4,0x7E,0xF8,0x83,0xD8);
G44(IID_ASV44,    0x93014887, 0x242D, 0x4068, 0x8A,0x15,0xCF,0x5E,0x93,0xB9,0x0F,0xE3);
G44(IID_ASC44,    0xF4B1A599, 0x7266, 0x4319, 0xA8,0xCA,0xE7,0x0A,0xCB,0x11,0xE8,0xCD);
G44(IID_ASC2_44,  0xBFB7FF88, 0x7239, 0x4FC9, 0x8F,0xA2,0x07,0xC9,0x50,0xBE,0x9C,0x6D);
G44(IID_AEV44,    0x5CDF2C82, 0x841E, 0x4546, 0x97,0x22,0x0C,0xF7,0x40,0x78,0x22,0x9A);
G44(PK_DEV44,     0xA45C254E, 0xDF1C, 0x4EFD, 0x80,0x20,0x67,0xD1,0x46,0xA8,0x50,0xE0);   /* pid 14 FriendlyName, 2 DeviceDesc */
G44(PK_IF44,      0x026E516E, 0xB814, 0x414B, 0x83,0xCD,0x85,0x6D,0x6F,0xEF,0x48,0x22);   /* pid 2 DeviceInterface_FriendlyName */
G44(PK_FMT44,     0xF19F064D, 0x082C, 0x4E27, 0xBC,0x73,0x68,0x82,0xA1,0xBB,0x8E,0x4C);   /* pid 0 AudioEngine_DeviceFormat */
G44(PK_EP44,      0x1DA5D803, 0xD492, 0x4EDD, 0x8C,0x23,0xE0,0xC0,0xFF,0xEE,0x7F,0x0E);   /* pid 0 FormFactor, 4 GUID */
G44(SUB_FLOAT44,  0x00000003, 0x0000, 0x0010, 0x80,0x00,0x00,0xAA,0x00,0x38,0x9B,0x71);
G44(SUB_PCM44,    0x00000001, 0x0000, 0x0010, 0x80,0x00,0x00,0xAA,0x00,0x38,0x9B,0x71);

/* ---- winmm --------------------------------------------------------------- */
typedef MMRESULT (WINAPI *P_WOO)(HWAVEOUT *, UINT, const WAVEFORMATEX *, DWORD_PTR, DWORD_PTR, DWORD);
typedef MMRESULT (WINAPI *P_WOH)(HWAVEOUT, WAVEHDR *, UINT);
typedef MMRESULT (WINAPI *P_WOC)(HWAVEOUT);
typedef MMRESULT (WINAPI *P_WOP)(HWAVEOUT, MMTIME *, UINT);
typedef MMRESULT (WINAPI *P_WOV)(HWAVEOUT, DWORD);
typedef MMRESULT (WINAPI *P_WOGV)(HWAVEOUT, DWORD *);
typedef MMRESULT (WINAPI *P_WIO)(HWAVEIN *, UINT, const WAVEFORMATEX *, DWORD_PTR, DWORD_PTR, DWORD);
typedef MMRESULT (WINAPI *P_WIH)(HWAVEIN, WAVEHDR *, UINT);
typedef MMRESULT (WINAPI *P_WIC)(HWAVEIN);
typedef UINT (WINAPI *P_NUM)(void);
typedef MMRESULT (WINAPI *P_CAPS)(UINT_PTR, void *, UINT);
static struct {
    int tried;
    P_NUM onum, inum; P_CAPS ocaps, icaps;
    P_WOO oopen; P_WOH oprep, ounprep, owrite; P_WOC oclose, oreset; P_WOP opos; P_WOV osetvol; P_WOGV ogetvol;
    P_WIO iopen; P_WIH iprep, iunprep, iadd; P_WIC iclose, istart, istop, ireset;
} w44;
static int mm44(void)
{
    if (!w44.tried) {
        HMODULE m = GetModuleHandleA("WINMM.DLL");
        if (!m) m = LoadLibraryA("WINMM.DLL");
        w44.tried = 1;
        if (m) {
            w44.onum = (P_NUM)GetProcAddress(m, "waveOutGetNumDevs");
            w44.inum = (P_NUM)GetProcAddress(m, "waveInGetNumDevs");
            w44.ocaps = (P_CAPS)GetProcAddress(m, "waveOutGetDevCapsA");
            w44.icaps = (P_CAPS)GetProcAddress(m, "waveInGetDevCapsA");
            w44.oopen = (P_WOO)GetProcAddress(m, "waveOutOpen");
            w44.oprep = (P_WOH)GetProcAddress(m, "waveOutPrepareHeader");
            w44.ounprep = (P_WOH)GetProcAddress(m, "waveOutUnprepareHeader");
            w44.owrite = (P_WOH)GetProcAddress(m, "waveOutWrite");
            w44.oclose = (P_WOC)GetProcAddress(m, "waveOutClose");
            w44.oreset = (P_WOC)GetProcAddress(m, "waveOutReset");
            w44.opos = (P_WOP)GetProcAddress(m, "waveOutGetPosition");
            w44.osetvol = (P_WOV)GetProcAddress(m, "waveOutSetVolume");
            w44.ogetvol = (P_WOGV)GetProcAddress(m, "waveOutGetVolume");
            w44.iopen = (P_WIO)GetProcAddress(m, "waveInOpen");
            w44.iprep = (P_WIH)GetProcAddress(m, "waveInPrepareHeader");
            w44.iunprep = (P_WIH)GetProcAddress(m, "waveInUnprepareHeader");
            w44.iadd = (P_WIH)GetProcAddress(m, "waveInAddBuffer");
            w44.iclose = (P_WIC)GetProcAddress(m, "waveInClose");
            w44.istart = (P_WIC)GetProcAddress(m, "waveInStart");
            w44.istop = (P_WIC)GetProcAddress(m, "waveInStop");
            w44.ireset = (P_WIC)GetProcAddress(m, "waveInReset");
        }
    }
    return w44.onum && w44.oopen && w44.owrite && w44.oprep;
}
/* number of devices: flow 0 render (waveOut), 1 capture (waveIn) */
static UINT ndev44(int flow)
{
    if (!mm44()) return 0;
    if (flow == 0) return w44.onum();
    return (w44.inum && w44.iopen && w44.iadd) ? w44.inum() : 0;
}
static void name44(int flow, UINT id, WCHAR *out, int cap)
{
    BYTE caps[128]; const char *nm = NULL; int i;
    memset(caps, 0, sizeof caps);
    /* WAVEOUTCAPSA / WAVEINCAPSA: wMid, wPid, vDriverVersion, szPname[32] */
    if (flow == 0 && w44.ocaps && w44.ocaps(id, caps, 52) == 0) nm = (const char *)caps + 8;
    if (flow == 1 && w44.icaps && w44.icaps(id, caps, 48) == 0) nm = (const char *)caps + 8;
    if (!nm || !nm[0]) nm = flow ? "Microphone" : "Speakers";
    for (i = 0; nm[i] && i < cap - 1 && i < 31; i++) out[i] = (WCHAR)(BYTE)nm[i];
    out[i] = 0;
}
/* the device's format: the highest rate and the channels it opens with */
static void devfmt44(int flow, UINT id, DWORD *rate, WORD *ch)
{
    static const DWORD rates[3] = { 48000, 44100, 22050 };
    int r, c;
    for (r = 0; r < 3; r++) for (c = 2; c >= 1; c--) {
        WAVEFORMATEX f; MMRESULT e;
        memset(&f, 0, sizeof f);
        f.wFormatTag = WAVE_FORMAT_PCM; f.nChannels = (WORD)c; f.nSamplesPerSec = rates[r];
        f.wBitsPerSample = 16; f.nBlockAlign = (WORD)(2 * c); f.nAvgBytesPerSec = rates[r] * f.nBlockAlign;
        if (flow == 0) e = w44.oopen(NULL, id, &f, 0, 0, WAVE_FORMAT_QUERY);
        else e = w44.iopen ? w44.iopen(NULL, id, &f, 0, 0, WAVE_FORMAT_QUERY) : 1;
        if (e == 0) { *rate = rates[r]; *ch = (WORD)c; return; }
    }
    *rate = 44100; *ch = 2;
}
typedef struct {                                                 /* WAVEFORMATEXTENSIBLE */
    WAVEFORMATEX f; WORD valid; DWORD mask; GUID sub;
} A44_WFX;
static void mixfmt44(A44_WFX *x, DWORD rate, WORD ch)
{
    memset(x, 0, sizeof *x);
    x->f.wFormatTag = 0xFFFE; x->f.nChannels = ch; x->f.nSamplesPerSec = rate;
    x->f.wBitsPerSample = 32; x->f.nBlockAlign = (WORD)(4 * ch); x->f.nAvgBytesPerSec = rate * x->f.nBlockAlign;
    x->f.cbSize = 22; x->valid = 32; x->mask = ch == 2 ? 3 : 4;   /* FL|FR, or FC */
    x->sub = SUB_FLOAT44;
}

/* ======================================================================== */
/*  objects                                                                 */
/* ======================================================================== */
typedef struct A44_DEV { const void *v; const void *vep; LONG ref; int flow; UINT id; } A44_DEV;
typedef struct { const void *v; LONG ref; int flow; UINT n; } A44_COLL;
typedef struct { const void *v; LONG ref; int flow; UINT id; } A44_PS;
typedef struct { const void *v; LONG ref; void *clients[8]; } A44_ENUM;
typedef struct { const void *v; LONG ref; UINT id; float vol; BOOL mute; } A44_EPV;

#define A44_PERIOD_HNS 100000                                    /* 10 ms */
#define A44_NBLK 10                                              /* 100 ms queued at the device */
#define A44_MINBUF (A44_PERIOD_HNS * 10)                         /* the smallest client buffer */
typedef struct A44_CL {
    const void *v;                                               /* IAudioClient3 */
    const void *vrend, *vcap, *vclk, *vsav, *vasv, *vasc;        /* the services, sharing one object */
    LONG ref;
    int flow; UINT id;
    CRITICAL_SECTION cs;
    int inited, started;
    DWORD flags;
    A44_WFX fmt;                                                 /* the client's format */
    int kind;                                                    /* 0 float32, 1 pcm16, 2 pcm24, 3 pcm32 */
    DWORD rate; WORD ch, blk;
    UINT32 period, buffer;                                       /* frames */
    BYTE *ring; UINT32 rpos, padding;                            /* ring of 'buffer' frames */
    BYTE *tmp; UINT32 tmpn;                                      /* GetBuffer across the ring's end */
    UINT32 getn; int getting;
    UINT64 played;                                               /* frames handed back by the device */
    UINT64 posbase;                                              /* the position before the last Stop */
    UINT64 lastpos;
    UINT64 qpcbase;
    HANDLE ev, thread, stop;
    HWAVEOUT wo; HWAVEIN wi;
    WAVEHDR hdr[A44_NBLK]; BYTE *blk16; UINT32 blkframes;
    float svol; BOOL smute; float chvol[8];
    void *events;                                                /* IAudioSessionEvents, kept */
} A44_CL;

static HRESULT dev_make44(int flow, UINT id, const GUID *iid, void **out);

/* ---- IUnknown helpers ---------------------------------------------------- */
#define SELF(T, p, field) ((T *)((BYTE *)(p) - offsetof(T, field)))
#ifndef offsetof
#define offsetof(T, m) ((size_t)&((T *)0)->m)
#endif

/* ---- IPropertyStore ------------------------------------------------------ */
typedef struct { GUID fmtid; DWORD pid; } A44_PKEY;
typedef struct { WORD vt, r1, r2, r3; union { ULONG ul; WCHAR *pw; struct { ULONG cb; BYTE *p; } blob; ULONGLONG pad; } u; } A44_PV;
static HRESULT WINAPI ps_QI(A44_PS *t, const GUID *iid, void **out)
{
    if (!out) return A44_POINTER;
    if (geq44(iid, &IID_Unk44) || geq44(iid, &IID_PS44)) { InterlockedIncrement(&t->ref); *out = t; return A44_OK; }
    *out = NULL; return A44_NOIFACE;
}
static ULONG WINAPI ps_AddRef(A44_PS *t) { return (ULONG)InterlockedIncrement(&t->ref); }
static ULONG WINAPI ps_Release(A44_PS *t) { LONG r = InterlockedDecrement(&t->ref); if (!r) HeapFree(GetProcessHeap(), 0, t); return (ULONG)r; }
static const A44_PKEY ps_keys[6] = {
    { { 0xA45C254E, 0xDF1C, 0x4EFD, { 0x80,0x20,0x67,0xD1,0x46,0xA8,0x50,0xE0 } }, 14 },
    { { 0xA45C254E, 0xDF1C, 0x4EFD, { 0x80,0x20,0x67,0xD1,0x46,0xA8,0x50,0xE0 } }, 2 },
    { { 0x026E516E, 0xB814, 0x414B, { 0x83,0xCD,0x85,0x6D,0x6F,0xEF,0x48,0x22 } }, 2 },
    { { 0xF19F064D, 0x082C, 0x4E27, { 0xBC,0x73,0x68,0x82,0xA1,0xBB,0x8E,0x4C } }, 0 },
    { { 0x1DA5D803, 0xD492, 0x4EDD, { 0x8C,0x23,0xE0,0xC0,0xFF,0xEE,0x7F,0x0E } }, 0 },
    { { 0x1DA5D803, 0xD492, 0x4EDD, { 0x8C,0x23,0xE0,0xC0,0xFF,0xEE,0x7F,0x0E } }, 4 }
};
static HRESULT WINAPI ps_GetCount(A44_PS *t, DWORD *n) { (void)t; if (!n) return A44_POINTER; *n = 6; return A44_OK; }
static HRESULT WINAPI ps_GetAt(A44_PS *t, DWORD i, A44_PKEY *k) { (void)t; if (!k) return A44_POINTER; if (i >= 6) return A44_INVALID; *k = ps_keys[i]; return A44_OK; }
static WCHAR *wdup44(const WCHAR *s)
{
    int n = 0; WCHAR *d;
    while (s[n]) n++;
    d = (WCHAR *)rex_CoTaskMemAlloc((SIZE_T)(n + 1) * sizeof(WCHAR));
    if (d) memcpy(d, s, (SIZE_T)(n + 1) * sizeof(WCHAR));
    return d;
}
static void devid44(int flow, UINT id, WCHAR *out)
{
    /* "{0.0.0.00000000}.{52455830-0000-0000-0000-0000000000NN}" (0.0.1 for capture) */
    static const char hx[] = "0123456789abcdef";
    const char *t = "{0.0.0.00000000}.{52455830-0000-0000-0000-0000000000";
    int i = 0;
    for (; t[i]; i++) out[i] = (WCHAR)t[i];
    if (flow) out[5] = '1';
    out[i++] = (WCHAR)hx[(id >> 4) & 15]; out[i++] = (WCHAR)hx[id & 15];
    out[i++] = '}'; out[i] = 0;
}
static void epguid44(int flow, UINT id, WCHAR *out)
{
    WCHAR full[80]; int i;
    devid44(flow, id, full);
    for (i = 0; full[17 + i]; i++) out[i] = full[17 + i];        /* "{5245...}" */
    out[i] = 0;
}
static HRESULT WINAPI ps_GetValue(A44_PS *t, const A44_PKEY *k, A44_PV *v)
{
    WCHAR nm[64];
    if (!k || !v) return A44_POINTER;
    memset(v, 0, sizeof *v);
    if ((geq44(&k->fmtid, &PK_DEV44) && (k->pid == 14 || k->pid == 2)) || (geq44(&k->fmtid, &PK_IF44) && k->pid == 2)) {
        name44(t->flow, t->id, nm, 64);
        if (geq44(&k->fmtid, &PK_DEV44) && k->pid == 2) {
            int i = 0; const char *d = t->flow ? "Microphone" : "Speakers";
            for (; d[i]; i++) nm[i] = (WCHAR)d[i];
            nm[i] = 0;
        } else if (geq44(&k->fmtid, &PK_DEV44)) {
            /* "Speakers (<device>)", as Windows names the endpoint */
            WCHAR full[64]; int i = 0, j; const char *d = t->flow ? "Microphone (" : "Speakers (";
            for (; d[i]; i++) full[i] = (WCHAR)d[i];
            for (j = 0; nm[j] && i < 61; j++) full[i++] = nm[j];
            full[i++] = ')'; full[i] = 0;
            memcpy(nm, full, sizeof full);
        }
        v->u.pw = wdup44(nm);
        if (!v->u.pw) return A44_OOM;
        v->vt = 31;                                              /* VT_LPWSTR */
        return A44_OK;
    }
    if (geq44(&k->fmtid, &PK_FMT44) && k->pid == 0) {
        A44_WFX *x = (A44_WFX *)rex_CoTaskMemAlloc(sizeof *x); DWORD rate; WORD ch;
        if (!x) return A44_OOM;
        devfmt44(t->flow, t->id, &rate, &ch);
        mixfmt44(x, rate, ch);
        x->f.wBitsPerSample = 16; x->valid = 16; x->sub = SUB_PCM44;
        x->f.nBlockAlign = (WORD)(2 * ch); x->f.nAvgBytesPerSec = rate * x->f.nBlockAlign;
        v->vt = 65; v->u.blob.cb = sizeof *x; v->u.blob.p = (BYTE *)x;   /* VT_BLOB */
        return A44_OK;
    }
    if (geq44(&k->fmtid, &PK_EP44) && k->pid == 0) { v->vt = 19; v->u.ul = t->flow ? 4 : 1; return A44_OK; }   /* Microphone / Speakers */
    if (geq44(&k->fmtid, &PK_EP44) && k->pid == 4) {
        epguid44(t->flow, t->id, nm);
        v->u.pw = wdup44(nm);
        if (!v->u.pw) return A44_OOM;
        v->vt = 31;
        return A44_OK;
    }
    return A44_OK;                                               /* VT_EMPTY: not set */
}
static HRESULT WINAPI ps_SetValue(A44_PS *t, const A44_PKEY *k, const A44_PV *v) { (void)t; (void)k; (void)v; return (HRESULT)0x80030005L; /* STG_E_ACCESSDENIED */ }
static HRESULT WINAPI ps_Commit(A44_PS *t) { (void)t; return A44_OK; }
static const void *const ps_vt[] = { (void *)ps_QI, (void *)ps_AddRef, (void *)ps_Release, (void *)ps_GetCount, (void *)ps_GetAt, (void *)ps_GetValue, (void *)ps_SetValue, (void *)ps_Commit };

/* ---- IAudioEndpointVolume ------------------------------------------------ */
static HRESULT WINAPI ev_QI(A44_EPV *t, const GUID *iid, void **out)
{
    if (!out) return A44_POINTER;
    if (geq44(iid, &IID_Unk44) || geq44(iid, &IID_AEV44)) { InterlockedIncrement(&t->ref); *out = t; return A44_OK; }
    *out = NULL; return A44_NOIFACE;
}
static ULONG WINAPI ev_AddRef(A44_EPV *t) { return (ULONG)InterlockedIncrement(&t->ref); }
static ULONG WINAPI ev_Release(A44_EPV *t) { LONG r = InterlockedDecrement(&t->ref); if (!r) HeapFree(GetProcessHeap(), 0, t); return (ULONG)r; }
static HRESULT WINAPI ev_Reg(A44_EPV *t, void *c) { (void)t; return c ? A44_OK : A44_POINTER; }
static HRESULT WINAPI ev_GetChannelCount(A44_EPV *t, UINT *n) { (void)t; if (!n) return A44_POINTER; *n = 2; return A44_OK; }
/* the scalar <-> the waveOut volume (both channels, 0..0xFFFF) */
static void ev_apply(A44_EPV *t)
{
    DWORD w;
    if (!mm44() || !w44.osetvol) return;
    w = t->mute ? 0 : (DWORD)(t->vol * 65535.0f + 0.5f);
    w44.osetvol((HWAVEOUT)(UINT_PTR)t->id, w | (w << 16));
}
static float db44(float s)
{
    /* 20 log10(s), from the bits of the float: enough for a volume display */
    float r = -96.0f; int i;
    if (s <= 0.0000158f) return r;
    for (r = 0.0f, i = 0; s < 1.0f && i < 200; i++) { s *= 1.0592537f; r -= 0.5f; }   /* 10^(0.5/20) */
    return r;
}
static float scal44(float db)
{
    float s = 1.0f; int i;
    if (db >= 0.0f) return 1.0f;
    for (i = 0; db < 0.0f && i < 200; i++) { s /= 1.0592537f; db += 0.5f; }
    return s;
}
static HRESULT WINAPI ev_SetMasterDb(A44_EPV *t, float db, const GUID *c) { (void)c; if (db < -96.0f || db > 0.0f) return A44_INVALID; t->vol = scal44(db); ev_apply(t); return A44_OK; }
static HRESULT WINAPI ev_SetMasterScalar(A44_EPV *t, float s, const GUID *c) { (void)c; if (s < 0.0f || s > 1.0f) return A44_INVALID; t->vol = s; ev_apply(t); return A44_OK; }
static HRESULT WINAPI ev_GetMasterDb(A44_EPV *t, float *db) { if (!db) return A44_POINTER; *db = db44(t->vol); return A44_OK; }
static HRESULT WINAPI ev_GetMasterScalar(A44_EPV *t, float *s) { if (!s) return A44_POINTER; *s = t->vol; return A44_OK; }
static HRESULT WINAPI ev_SetChDb(A44_EPV *t, UINT ch, float db, const GUID *c) { if (ch >= 2) return A44_INVALID; return ev_SetMasterDb(t, db, c); }
static HRESULT WINAPI ev_SetChScalar(A44_EPV *t, UINT ch, float s, const GUID *c) { if (ch >= 2) return A44_INVALID; return ev_SetMasterScalar(t, s, c); }
static HRESULT WINAPI ev_GetChDb(A44_EPV *t, UINT ch, float *db) { if (ch >= 2) return A44_INVALID; return ev_GetMasterDb(t, db); }
static HRESULT WINAPI ev_GetChScalar(A44_EPV *t, UINT ch, float *s) { if (ch >= 2) return A44_INVALID; return ev_GetMasterScalar(t, s); }
static HRESULT WINAPI ev_SetMute(A44_EPV *t, BOOL m, const GUID *c) { BOOL o = t->mute; (void)c; t->mute = m ? 1 : 0; ev_apply(t); return o == t->mute ? A44_FALSE : A44_OK; }
static HRESULT WINAPI ev_GetMute(A44_EPV *t, BOOL *m) { if (!m) return A44_POINTER; *m = t->mute; return A44_OK; }
static HRESULT WINAPI ev_GetStepInfo(A44_EPV *t, UINT *st, UINT *cnt)
{
    if (!st || !cnt) return A44_POINTER;
    *cnt = 101; *st = (UINT)(t->vol * 100.0f + 0.5f);
    return A44_OK;
}
static HRESULT WINAPI ev_StepUp(A44_EPV *t, const GUID *c) { float v = t->vol + 0.01f; return ev_SetMasterScalar(t, v > 1.0f ? 1.0f : v, c); }
static HRESULT WINAPI ev_StepDown(A44_EPV *t, const GUID *c) { float v = t->vol - 0.01f; return ev_SetMasterScalar(t, v < 0.0f ? 0.0f : v, c); }
static HRESULT WINAPI ev_QueryHw(A44_EPV *t, DWORD *m) { (void)t; if (!m) return A44_POINTER; *m = 1; return A44_OK; }   /* ENDPOINT_HARDWARE_SUPPORT_VOLUME */
static HRESULT WINAPI ev_GetRange(A44_EPV *t, float *mn, float *mx, float *inc)
{ (void)t; if (!mn || !mx || !inc) return A44_POINTER; *mn = -96.0f; *mx = 0.0f; *inc = 0.5f; return A44_OK; }
static const void *const ev_vt[] = {
    (void *)ev_QI, (void *)ev_AddRef, (void *)ev_Release, (void *)ev_Reg, (void *)ev_Reg, (void *)ev_GetChannelCount,
    (void *)ev_SetMasterDb, (void *)ev_SetMasterScalar, (void *)ev_GetMasterDb, (void *)ev_GetMasterScalar,
    (void *)ev_SetChDb, (void *)ev_SetChScalar, (void *)ev_GetChDb, (void *)ev_GetChScalar,
    (void *)ev_SetMute, (void *)ev_GetMute, (void *)ev_GetStepInfo, (void *)ev_StepUp, (void *)ev_StepDown,
    (void *)ev_QueryHw, (void *)ev_GetRange
};

/* ======================================================================== */
/*  the audio client                                                         */
/* ======================================================================== */
static HRESULT cl_make44(int flow, UINT id, const GUID *iid, void **out);
#define CL_FROM(p, f) SELF(A44_CL, p, f)

static ULONG cl_addref(A44_CL *c) { return (ULONG)InterlockedIncrement(&c->ref); }
static void cl_halt(A44_CL *c);
static UINT64 pos44(A44_CL *c);
static ULONG cl_release(A44_CL *c)
{
    LONG r = InterlockedDecrement(&c->ref);
    if (!r) {
        cl_halt(c);
        if (c->wo) { w44.oreset(c->wo); }
        if (c->wo) {
            int i;
            for (i = 0; i < A44_NBLK; i++) if (c->hdr[i].dwFlags & WHDR_PREPARED) w44.ounprep(c->wo, &c->hdr[i], sizeof c->hdr[i]);
            w44.oclose(c->wo);
        }
        if (c->wi) {
            int i;
            w44.ireset(c->wi);
            for (i = 0; i < A44_NBLK; i++) if (c->hdr[i].dwFlags & WHDR_PREPARED) w44.iunprep(c->wi, &c->hdr[i], sizeof c->hdr[i]);
            w44.iclose(c->wi);
        }
        if (c->events) (*(ULONG (WINAPI **)(void *))(*(void ***)c->events + 2))(c->events);
        if (c->ring) HeapFree(GetProcessHeap(), 0, c->ring);
        if (c->tmp) HeapFree(GetProcessHeap(), 0, c->tmp);
        if (c->blk16) HeapFree(GetProcessHeap(), 0, c->blk16);
        if (c->stop) CloseHandle(c->stop);
        DeleteCriticalSection(&c->cs);
        HeapFree(GetProcessHeap(), 0, c);
    }
    return (ULONG)r;
}
static HRESULT cl_qi(A44_CL *c, const GUID *iid, void **out)
{
    if (!out) return A44_POINTER;
    if (geq44(iid, &IID_Unk44) || geq44(iid, &IID_AC44) || geq44(iid, &IID_AC2_44) || geq44(iid, &IID_AC3_44)) {
        cl_addref(c); *out = &c->v; return A44_OK;
    }
    *out = NULL; return A44_NOIFACE;
}
static HRESULT WINAPI ac_QI(void *p, const GUID *iid, void **out) { return cl_qi(CL_FROM(p, v), iid, out); }
static ULONG WINAPI ac_AddRef(void *p) { return cl_addref(CL_FROM(p, v)); }
static ULONG WINAPI ac_Release(void *p) { return cl_release(CL_FROM(p, v)); }

/* the client format: 0 float32, 1 pcm16, 2 pcm24, 3 pcm32; -1 not taken */
static int fmtkind44(const WAVEFORMATEX *f, DWORD rate, WORD ch)
{
    const A44_WFX *x = (const A44_WFX *)f; int fl = 0, bits;
    if (!f || f->nSamplesPerSec != rate || f->nChannels != ch) return -1;
    if (f->wFormatTag == 3) fl = 1;                             /* WAVE_FORMAT_IEEE_FLOAT */
    else if (f->wFormatTag == 1) fl = 0;
    else if (f->wFormatTag == 0xFFFE && f->cbSize >= 22) {
        if (geq44(&x->sub, &SUB_FLOAT44)) fl = 1;
        else if (!geq44(&x->sub, &SUB_PCM44)) return -1;
    } else return -1;
    bits = f->wBitsPerSample;
    if (f->nBlockAlign != (WORD)(ch * bits / 8)) return -1;
    if (fl) return bits == 32 ? 0 : -1;
    return bits == 16 ? 1 : bits == 24 ? 2 : bits == 32 ? 3 : -1;
}
static HRESULT WINAPI ac_Initialize(void *p, int mode, DWORD flags, LONGLONG dur, LONGLONG per, const WAVEFORMATEX *f, const GUID *sess)
{
    A44_CL *c = CL_FROM(p, v); DWORD rate; WORD ch; int k; UINT32 frames;
    (void)sess; (void)per;
    if (!f) return A44_POINTER;
    if (mode != 0) return A44_EXCLUSIVE;                         /* AUDCLNT_SHAREMODE_EXCLUSIVE */
    EnterCriticalSection(&c->cs);
    if (c->inited) { LeaveCriticalSection(&c->cs); return A44_ALREADY; }
    devfmt44(c->flow, c->id, &rate, &ch);
    k = fmtkind44(f, rate, ch);
    if (k < 0) { LeaveCriticalSection(&c->cs); return A44_FORMAT; }
    memset(&c->fmt, 0, sizeof c->fmt);
    memcpy(&c->fmt, f, f->wFormatTag == 0xFFFE ? sizeof(A44_WFX) : sizeof(WAVEFORMATEX));
    c->kind = k; c->rate = rate; c->ch = ch; c->blk = f->nBlockAlign;
    c->flags = flags;
    c->period = rate / 100;                                      /* 10 ms */
    /* at least 100 ms: the engine thread is woken by the system's timer,
     * 10-15 ms apart on these systems and later still under load, and the
     * client refills only when it runs (measured on NT 3.1 with AUDIONT:
     * a 20 ms buffer played a quarter of the time) */
    if (dur < A44_MINBUF) dur = A44_MINBUF;
    frames = (UINT32)((dur * (LONGLONG)rate + 9999999) / 10000000);
    if (frames > rate * 2) frames = rate * 2;                    /* two seconds at most */
    c->buffer = frames;
    c->ring = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (SIZE_T)frames * c->blk);
    c->tmp = (BYTE *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)frames * c->blk);
    c->blkframes = c->period;
    c->blk16 = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (SIZE_T)A44_NBLK * c->blkframes * 2 * ch);
    if (!c->ring || !c->tmp || !c->blk16) { LeaveCriticalSection(&c->cs); return A44_OOM; }
    {   /* the device, 16-bit PCM at the same rate and channels */
        WAVEFORMATEX d; MMRESULT e; int i;
        memset(&d, 0, sizeof d);
        d.wFormatTag = WAVE_FORMAT_PCM; d.nChannels = ch; d.nSamplesPerSec = rate; d.wBitsPerSample = 16;
        d.nBlockAlign = (WORD)(2 * ch); d.nAvgBytesPerSec = rate * d.nBlockAlign;
        e = c->flow == 0 ? w44.oopen(&c->wo, c->id, &d, 0, 0, CALLBACK_NULL)
                         : w44.iopen(&c->wi, c->id, &d, 0, 0, CALLBACK_NULL);
        if (e) { c->wo = NULL; c->wi = NULL; LeaveCriticalSection(&c->cs); return (HRESULT)0x8889000AL; }   /* AUDCLNT_E_DEVICE_IN_USE */
        for (i = 0; i < A44_NBLK; i++) {
            memset(&c->hdr[i], 0, sizeof c->hdr[i]);
            c->hdr[i].lpData = (LPSTR)(c->blk16 + (SIZE_T)i * c->blkframes * 2 * ch);
            c->hdr[i].dwBufferLength = c->blkframes * 2u * ch;
            if (c->flow == 0) { w44.oprep(c->wo, &c->hdr[i], sizeof c->hdr[i]); c->hdr[i].dwFlags |= WHDR_DONE; }
            else w44.iprep(c->wi, &c->hdr[i], sizeof c->hdr[i]);
        }
    }
    c->inited = 1;
    LeaveCriticalSection(&c->cs);
    return A44_OK;
}
static HRESULT WINAPI ac_GetBufferSize(void *p, UINT32 *n) { A44_CL *c = CL_FROM(p, v); if (!n) return A44_POINTER; if (!c->inited) return A44_NOTINIT; *n = c->buffer; return A44_OK; }
static HRESULT WINAPI ac_GetStreamLatency(void *p, LONGLONG *l) { A44_CL *c = CL_FROM(p, v); if (!l) return A44_POINTER; if (!c->inited) return A44_NOTINIT; *l = (LONGLONG)A44_PERIOD_HNS * A44_NBLK;   /* what is queued at the device */ return A44_OK; }
static HRESULT WINAPI ac_GetCurrentPadding(void *p, UINT32 *n)
{
    A44_CL *c = CL_FROM(p, v);
    if (!n) return A44_POINTER;
    if (!c->inited) return A44_NOTINIT;
    EnterCriticalSection(&c->cs); *n = c->padding; LeaveCriticalSection(&c->cs);
    return A44_OK;
}
static HRESULT WINAPI ac_IsFormatSupported(void *p, int mode, const WAVEFORMATEX *f, WAVEFORMATEX **closest)
{
    A44_CL *c = CL_FROM(p, v); DWORD rate; WORD ch;
    if (!f) return A44_POINTER;
    if (closest) *closest = NULL;
    if (mode != 0) return A44_FORMAT;                            /* exclusive: none */
    devfmt44(c->flow, c->id, &rate, &ch);
    if (fmtkind44(f, rate, ch) >= 0) return A44_OK;
    if (closest) {
        A44_WFX *x = (A44_WFX *)rex_CoTaskMemAlloc(sizeof *x);
        if (x) { mixfmt44(x, rate, ch); *closest = &x->f; return A44_FALSE; }
    }
    return A44_FORMAT;
}
static HRESULT WINAPI ac_GetMixFormat(void *p, WAVEFORMATEX **f)
{
    A44_CL *c = CL_FROM(p, v); DWORD rate; WORD ch; A44_WFX *x;
    if (!f) return A44_POINTER;
    devfmt44(c->flow, c->id, &rate, &ch);
    x = (A44_WFX *)rex_CoTaskMemAlloc(sizeof *x);
    if (!x) { *f = NULL; return A44_OOM; }
    mixfmt44(x, rate, ch);
    *f = &x->f;
    return A44_OK;
}
static HRESULT WINAPI ac_GetDevicePeriod(void *p, LONGLONG *def, LONGLONG *mn)
{
    (void)p;
    if (!def && !mn) return A44_POINTER;
    if (def) *def = A44_PERIOD_HNS;
    if (mn) *mn = A44_PERIOD_HNS;
    return A44_OK;
}

/* ---- the engine ---------------------------------------------------------- */
static int clamp16(LONG v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : (int)v; }
/* client frames -> 16-bit device frames, with the volume (0..65536) */
static void conv_out44(A44_CL *c, const BYTE *src, short *dst, UINT32 n, LONG vol)
{
    UINT32 i, s = n * c->ch;
    for (i = 0; i < s; i++) {
        LONG v;
        switch (c->kind) {
        case 0: { float f = ((const float *)src)[i]; if (f > 1.0f) f = 1.0f; if (f < -1.0f) f = -1.0f; v = (LONG)(f * 32767.0f); break; }
        case 1: v = ((const short *)src)[i]; break;
        case 2: v = (LONG)(((ULONG)src[i * 3 + 1] | ((ULONG)src[i * 3 + 2] << 8)) << 16) >> 16; break;
        default: v = ((const LONG *)src)[i] >> 16; break;
        }
        dst[i] = (short)clamp16((LONG)(((LONGLONG)v * vol) >> 16));
    }
}
static void conv_in44(A44_CL *c, const short *src, BYTE *dst, UINT32 n)
{
    UINT32 i, s = n * c->ch;
    for (i = 0; i < s; i++) {
        LONG v = src[i];
        switch (c->kind) {
        case 0: ((float *)dst)[i] = (float)v / 32768.0f; break;
        case 1: ((short *)dst)[i] = (short)v; break;
        case 2: dst[i * 3] = 0; dst[i * 3 + 1] = (BYTE)v; dst[i * 3 + 2] = (BYTE)(v >> 8); break;
        default: ((LONG *)dst)[i] = v << 16; break;
        }
    }
}
static LONG vol44(A44_CL *c)
{
    float v = c->smute ? 0.0f : c->svol;
    if (c->ch && c->chvol[0] < 1.0f) v *= c->chvol[0];
    if (v >= 1.0f) return 65536;
    if (v <= 0.0f) return 0;
    return (LONG)(v * 65536.0f);
}
static void render_block44(A44_CL *c, WAVEHDR *h)
{
    UINT32 n = c->blkframes, take = c->padding < n ? c->padding : n, k;
    short *d = (short *)h->lpData;
    LONG vol = vol44(c);
    UINT32 first = c->buffer - c->rpos;                         /* frames before the ring's end */
    if (take) {
        k = take < first ? take : first;
        conv_out44(c, c->ring + (SIZE_T)c->rpos * c->blk, d, k, vol);
        if (take > k) conv_out44(c, c->ring, d + (SIZE_T)k * c->ch, take - k, vol);
        c->rpos = (c->rpos + take) % c->buffer;
        c->padding -= take;
    }
    if (take < n) memset(d + (SIZE_T)take * c->ch, 0, (SIZE_T)(n - take) * c->ch * 2);
}
static void capture_block44(A44_CL *c, WAVEHDR *h)
{
    UINT32 n = (UINT32)(h->dwBytesRecorded / (2u * c->ch)), room, wpos, k;
    if (!n) return;
    room = c->buffer - c->padding;
    if (n > room) {                                              /* the client did not read: the oldest go */
        UINT32 drop = n - room;
        c->rpos = (c->rpos + drop) % c->buffer; c->padding -= drop;
    }
    wpos = (c->rpos + c->padding) % c->buffer;
    k = c->buffer - wpos < n ? c->buffer - wpos : n;
    conv_in44(c, (const short *)h->lpData, c->ring + (SIZE_T)wpos * c->blk, k);
    if (n > k) conv_in44(c, (const short *)h->lpData + (SIZE_T)k * c->ch, c->ring, n - k);
    c->padding += n;
}
typedef MMRESULT (WINAPI *P_TBP)(UINT);
static DWORD WINAPI engine44(LPVOID p)
{
    A44_CL *c = (A44_CL *)p; int i;
    HMODULE wm = GetModuleHandleA("WINMM.DLL");
    P_TBP tbp = wm ? (P_TBP)GetProcAddress(wm, "timeBeginPeriod") : NULL;
    P_TBP tep = wm ? (P_TBP)GetProcAddress(wm, "timeEndPeriod") : NULL;
    if (tbp) tbp(1);                                             /* the finest timer the system has */
    /* the first blocks go to the device at once */
    EnterCriticalSection(&c->cs);
    for (i = 0; i < A44_NBLK; i++) {
        if (c->flow == 0) { render_block44(c, &c->hdr[i]); c->hdr[i].dwFlags &= ~WHDR_DONE; w44.owrite(c->wo, &c->hdr[i], sizeof c->hdr[i]); }
        else { c->hdr[i].dwFlags &= ~WHDR_DONE; c->hdr[i].dwBytesRecorded = 0; w44.iadd(c->wi, &c->hdr[i], sizeof c->hdr[i]); }
    }
    if (c->flow == 1) w44.istart(c->wi);
    LeaveCriticalSection(&c->cs);
    if (c->ev && c->flow == 0) SetEvent(c->ev);
    while (WaitForSingleObject(c->stop, 4) == WAIT_TIMEOUT) {
        int done = 0;
        EnterCriticalSection(&c->cs);
        for (i = 0; i < A44_NBLK; i++) {
            WAVEHDR *h = &c->hdr[i];
            if (!(h->dwFlags & WHDR_DONE)) continue;
            done++;
            if (c->flow == 0) {
                c->played += c->blkframes;
                render_block44(c, h);
                h->dwFlags &= ~WHDR_DONE;
                w44.owrite(c->wo, h, sizeof *h);
            } else {
                capture_block44(c, h);
                c->played += h->dwBytesRecorded / (2u * c->ch);
                h->dwFlags &= ~WHDR_DONE; h->dwBytesRecorded = 0;
                w44.iadd(c->wi, h, sizeof *h);
            }
        }
        LeaveCriticalSection(&c->cs);
        if (done && c->ev) SetEvent(c->ev);
    }
    if (tep) tep(1);
    return 0;
}
static void cl_halt(A44_CL *c)
{
    if (c->thread) {
        SetEvent(c->stop);
        WaitForSingleObject(c->thread, 5000);
        CloseHandle(c->thread);
        c->thread = NULL;
    }
}
static HRESULT WINAPI ac_Start(void *p)
{
    A44_CL *c = CL_FROM(p, v); DWORD tid;
    EnterCriticalSection(&c->cs);
    if (!c->inited) { LeaveCriticalSection(&c->cs); return A44_NOTINIT; }
    if (c->started) { LeaveCriticalSection(&c->cs); return A44_NOTSTOPPED; }
    if ((c->flags & 0x40000) && !c->ev) { LeaveCriticalSection(&c->cs); return A44_EVNOTSET; }
    if (!c->stop) c->stop = CreateEventA(NULL, TRUE, FALSE, NULL);
    ResetEvent(c->stop);
    c->started = 1;
    LeaveCriticalSection(&c->cs);
    c->thread = CreateThread(NULL, 0, engine44, c, 0, &tid);
    if (!c->thread) { c->started = 0; return A44_OOM; }
    SetThreadPriority(c->thread, THREAD_PRIORITY_TIME_CRITICAL);
    return A44_OK;
}
static HRESULT WINAPI ac_Stop(void *p)
{
    A44_CL *c = CL_FROM(p, v); int i;
    if (!c->inited) return A44_NOTINIT;
    if (!c->started) return A44_FALSE;
    cl_halt(c);
    EnterCriticalSection(&c->cs);
    /* the blocks still queued come back (and the frames in them are lost, as
     * the engine's buffer is on Windows) */
    c->posbase = pos44(c);                                       /* waveOutReset sets the device's position to 0 */
    c->played = 0;
    if (c->flow == 0) w44.oreset(c->wo); else w44.istop(c->wi), w44.ireset(c->wi);
    for (i = 0; i < A44_NBLK; i++) c->hdr[i].dwFlags |= WHDR_DONE;
    c->started = 0;
    LeaveCriticalSection(&c->cs);
    return A44_OK;
}
static HRESULT WINAPI ac_Reset(void *p)
{
    A44_CL *c = CL_FROM(p, v);
    if (!c->inited) return A44_NOTINIT;
    if (c->started) return A44_NOTSTOPPED;
    if (c->getting) return A44_BUFERR;
    EnterCriticalSection(&c->cs);
    c->padding = 0; c->rpos = 0; c->played = 0; c->posbase = 0; c->lastpos = 0;
    LeaveCriticalSection(&c->cs);
    return A44_OK;
}
static HRESULT WINAPI ac_SetEventHandle(void *p, HANDLE e)
{
    A44_CL *c = CL_FROM(p, v);
    if (!e) return A44_INVALID;
    if (!c->inited) return A44_NOTINIT;
    if (!(c->flags & 0x40000)) return A44_EVNOTEXP;
    c->ev = e;
    return A44_OK;
}
static HRESULT WINAPI ac_GetService(void *p, const GUID *iid, void **out)
{
    A44_CL *c = CL_FROM(p, v);
    if (!out) return A44_POINTER;
    *out = NULL;
    if (!c->inited) return A44_NOTINIT;
    if (geq44(iid, &IID_ARC44)) { if (c->flow != 0) return A44_WRONGEP; *out = &c->vrend; }
    else if (geq44(iid, &IID_ACC44)) { if (c->flow != 1) return A44_WRONGEP; *out = &c->vcap; }
    else if (geq44(iid, &IID_CLK44) || geq44(iid, &IID_CLK2_44)) *out = &c->vclk;
    else if (geq44(iid, &IID_SAV44)) *out = &c->vsav;
    else if (geq44(iid, &IID_ASV44)) *out = &c->vasv;
    else if (geq44(iid, &IID_ASC44) || geq44(iid, &IID_ASC2_44)) *out = &c->vasc;
    else return A44_NOIFACE;
    cl_addref(c);
    return A44_OK;
}
/* IAudioClient2 */
static HRESULT WINAPI ac_IsOffloadCapable(void *p, int cat, BOOL *b) { (void)p; (void)cat; if (!b) return A44_POINTER; *b = FALSE; return A44_OK; }
static HRESULT WINAPI ac_SetClientProperties(void *p, const void *pr) { (void)p; return pr ? A44_OK : A44_POINTER; }
static HRESULT WINAPI ac_GetBufferSizeLimits(void *p, const WAVEFORMATEX *f, BOOL ev, LONGLONG *mn, LONGLONG *mx)
{ (void)p; (void)f; (void)ev; if (!mn || !mx) return A44_POINTER; *mn = A44_MINBUF; *mx = 20000000; return A44_OK; }
/* IAudioClient3: one engine period (10 ms) */
static HRESULT WINAPI ac_GetSharedModeEnginePeriod(void *p, const WAVEFORMATEX *f, UINT32 *def, UINT32 *fund, UINT32 *mn, UINT32 *mx)
{
    (void)p;
    if (!f || !def || !fund || !mn || !mx) return A44_POINTER;
    *def = *fund = *mn = *mx = f->nSamplesPerSec / 100;
    return A44_OK;
}
static HRESULT WINAPI ac_GetCurrentSharedModeEnginePeriod(void *p, WAVEFORMATEX **f, UINT32 *per)
{
    A44_CL *c = CL_FROM(p, v); HRESULT hr;
    if (!f || !per) return A44_POINTER;
    hr = ac_GetMixFormat(p, f);
    if (hr < 0) return hr;
    *per = (*f)->nSamplesPerSec / 100;
    (void)c;
    return A44_OK;
}
static HRESULT WINAPI ac_InitializeSharedAudioStream(void *p, DWORD flags, UINT32 per, const WAVEFORMATEX *f, const GUID *sess)
{
    if (!f) return A44_POINTER;
    if (per != f->nSamplesPerSec / 100) return A44_INVALID;
    return ac_Initialize(p, 0, flags, (LONGLONG)A44_PERIOD_HNS * 2, 0, f, sess);
}
static const void *const ac_vt[] = {
    (void *)ac_QI, (void *)ac_AddRef, (void *)ac_Release,
    (void *)ac_Initialize, (void *)ac_GetBufferSize, (void *)ac_GetStreamLatency, (void *)ac_GetCurrentPadding,
    (void *)ac_IsFormatSupported, (void *)ac_GetMixFormat, (void *)ac_GetDevicePeriod, (void *)ac_Start,
    (void *)ac_Stop, (void *)ac_Reset, (void *)ac_SetEventHandle, (void *)ac_GetService,
    (void *)ac_IsOffloadCapable, (void *)ac_SetClientProperties, (void *)ac_GetBufferSizeLimits,
    (void *)ac_GetSharedModeEnginePeriod, (void *)ac_GetCurrentSharedModeEnginePeriod, (void *)ac_InitializeSharedAudioStream
};

/* ---- the services: one QueryInterface for all ----------------------------- */
static HRESULT svc_qi44(A44_CL *c, const void *self, const GUID *mine, const GUID *mine2, const GUID *iid, void **out)
{
    if (!out) return A44_POINTER;
    if (geq44(iid, &IID_Unk44) || geq44(iid, mine) || (mine2 && geq44(iid, mine2))) { cl_addref(c); *out = (void *)self; return A44_OK; }
    *out = NULL; return A44_NOIFACE;
}
/* IAudioRenderClient */
static HRESULT WINAPI rc_QI(void *p, const GUID *i, void **o) { return svc_qi44(CL_FROM(p, vrend), p, &IID_ARC44, NULL, i, o); }
static ULONG WINAPI rc_AddRef(void *p) { return cl_addref(CL_FROM(p, vrend)); }
static ULONG WINAPI rc_Release(void *p) { return cl_release(CL_FROM(p, vrend)); }
static HRESULT WINAPI rc_GetBuffer(void *p, UINT32 n, BYTE **data)
{
    A44_CL *c = CL_FROM(p, vrend); UINT32 wpos;
    if (!data) return A44_POINTER;
    *data = NULL;
    EnterCriticalSection(&c->cs);
    if (c->getting) { LeaveCriticalSection(&c->cs); return A44_ORDER; }
    if (n > c->buffer - c->padding) { LeaveCriticalSection(&c->cs); return A44_TOOLARGE; }
    if (!n) { LeaveCriticalSection(&c->cs); return A44_OK; }
    wpos = (c->rpos + c->padding) % c->buffer;
    *data = wpos + n <= c->buffer ? c->ring + (SIZE_T)wpos * c->blk : c->tmp;   /* across the end: a copy */
    c->getn = n; c->getting = 1;
    LeaveCriticalSection(&c->cs);
    return A44_OK;
}
static HRESULT WINAPI rc_ReleaseBuffer(void *p, UINT32 n, DWORD flags)
{
    A44_CL *c = CL_FROM(p, vrend); UINT32 wpos, k;
    EnterCriticalSection(&c->cs);
    if (!c->getting) { LeaveCriticalSection(&c->cs); return n ? A44_ORDER : A44_OK; }
    if (n > c->getn) { LeaveCriticalSection(&c->cs); return A44_SIZE; }
    wpos = (c->rpos + c->padding) % c->buffer;
    k = c->buffer - wpos < n ? c->buffer - wpos : n;
    if (flags & 2) {                                             /* AUDCLNT_BUFFERFLAGS_SILENT */
        BYTE z = 0;
        memset(c->ring + (SIZE_T)wpos * c->blk, z, (SIZE_T)k * c->blk);
        if (n > k) memset(c->ring, z, (SIZE_T)(n - k) * c->blk);
    } else if (wpos + c->getn > c->buffer) {                     /* the copy goes into the ring */
        memcpy(c->ring + (SIZE_T)wpos * c->blk, c->tmp, (SIZE_T)k * c->blk);
        if (n > k) memcpy(c->ring, c->tmp + (SIZE_T)k * c->blk, (SIZE_T)(n - k) * c->blk);
    }
    c->padding += n;
    c->getting = 0;
    LeaveCriticalSection(&c->cs);
    return A44_OK;
}
static const void *const rc_vt[] = { (void *)rc_QI, (void *)rc_AddRef, (void *)rc_Release, (void *)rc_GetBuffer, (void *)rc_ReleaseBuffer };

/* IAudioCaptureClient: one packet = one period, or what there is */
static UINT32 packet44(A44_CL *c) { return c->padding >= c->period ? c->period : 0; }
static HRESULT WINAPI cc_QI(void *p, const GUID *i, void **o) { return svc_qi44(CL_FROM(p, vcap), p, &IID_ACC44, NULL, i, o); }
static ULONG WINAPI cc_AddRef(void *p) { return cl_addref(CL_FROM(p, vcap)); }
static ULONG WINAPI cc_Release(void *p) { return cl_release(CL_FROM(p, vcap)); }
static HRESULT WINAPI cc_GetBuffer(void *p, BYTE **data, UINT32 *n, DWORD *flags, UINT64 *devpos, UINT64 *qpc)
{
    A44_CL *c = CL_FROM(p, vcap); UINT32 k, first;
    if (!data || !n || !flags) return A44_POINTER;
    *data = NULL; *n = 0; *flags = 0;
    EnterCriticalSection(&c->cs);
    if (c->getting) { LeaveCriticalSection(&c->cs); return A44_ORDER; }
    k = packet44(c);
    if (!k) { LeaveCriticalSection(&c->cs); return A44_EMPTY; }
    first = c->buffer - c->rpos;
    if (k <= first) *data = c->ring + (SIZE_T)c->rpos * c->blk;
    else {
        memcpy(c->tmp, c->ring + (SIZE_T)c->rpos * c->blk, (SIZE_T)first * c->blk);
        memcpy(c->tmp + (SIZE_T)first * c->blk, c->ring, (SIZE_T)(k - first) * c->blk);
        *data = c->tmp;
    }
    *n = k; c->getn = k; c->getting = 1;
    if (devpos) *devpos = c->played - c->padding;
    if (qpc) {
        LARGE_INTEGER q, f;
        if (QueryPerformanceCounter(&q) && QueryPerformanceFrequency(&f) && f.QuadPart)
            *qpc = (UINT64)((q.QuadPart / f.QuadPart) * 10000000 + (q.QuadPart % f.QuadPart) * 10000000 / f.QuadPart);
        else *qpc = (UINT64)GetTickCount() * 10000;
    }
    LeaveCriticalSection(&c->cs);
    return A44_OK;
}
static HRESULT WINAPI cc_ReleaseBuffer(void *p, UINT32 n)
{
    A44_CL *c = CL_FROM(p, vcap);
    EnterCriticalSection(&c->cs);
    if (!c->getting) { LeaveCriticalSection(&c->cs); return A44_ORDER; }
    if (n && n != c->getn) { LeaveCriticalSection(&c->cs); return A44_SIZE; }
    if (n) { c->rpos = (c->rpos + n) % c->buffer; c->padding -= n; }
    c->getting = 0;
    LeaveCriticalSection(&c->cs);
    return A44_OK;
}
static HRESULT WINAPI cc_GetNextPacketSize(void *p, UINT32 *n)
{
    A44_CL *c = CL_FROM(p, vcap);
    if (!n) return A44_POINTER;
    EnterCriticalSection(&c->cs); *n = packet44(c); LeaveCriticalSection(&c->cs);
    return A44_OK;
}
static const void *const cc_vt[] = { (void *)cc_QI, (void *)cc_AddRef, (void *)cc_Release, (void *)cc_GetBuffer, (void *)cc_ReleaseBuffer, (void *)cc_GetNextPacketSize };

/* IAudioClock (2) */
static HRESULT WINAPI ck_QI(void *p, const GUID *i, void **o) { return svc_qi44(CL_FROM(p, vclk), p, &IID_CLK44, &IID_CLK2_44, i, o); }
static ULONG WINAPI ck_AddRef(void *p) { return cl_addref(CL_FROM(p, vclk)); }
static ULONG WINAPI ck_Release(void *p) { return cl_release(CL_FROM(p, vclk)); }
static HRESULT WINAPI ck_GetFrequency(void *p, UINT64 *f) { A44_CL *c = CL_FROM(p, vclk); if (!f) return A44_POINTER; *f = (UINT64)c->rate * c->blk; return A44_OK; }
static UINT64 pos44(A44_CL *c)
{
    /* the frames the device has played: waveOutGetPosition (a driver may hand
     * blocks back once it has mixed them, before they are heard), never more
     * than the device has been given; else the blocks handed back */
    UINT64 pos = c->posbase + c->played, given = c->posbase + c->played + (UINT64)A44_NBLK * c->blkframes;
    if (c->flow == 0 && c->started && w44.opos) {
        MMTIME t; memset(&t, 0, sizeof t); t.wType = TIME_SAMPLES;
        if (w44.opos(c->wo, &t, sizeof t) == 0 && t.wType == TIME_SAMPLES) {
            pos = c->posbase + t.u.sample;
            if (pos > given) pos = given;
        }
    }
    if (pos < c->lastpos) pos = c->lastpos;                     /* never backwards */
    c->lastpos = pos;
    return pos;
}
static HRESULT WINAPI ck_GetPosition(void *p, UINT64 *pos, UINT64 *qpc)
{
    A44_CL *c = CL_FROM(p, vclk);
    if (!pos) return A44_POINTER;
    EnterCriticalSection(&c->cs);
    *pos = pos44(c) * c->blk;
    LeaveCriticalSection(&c->cs);
    if (qpc) {
        LARGE_INTEGER q, f;
        if (QueryPerformanceCounter(&q) && QueryPerformanceFrequency(&f) && f.QuadPart)
            *qpc = (UINT64)((q.QuadPart / f.QuadPart) * 10000000 + (q.QuadPart % f.QuadPart) * 10000000 / f.QuadPart);
        else *qpc = (UINT64)GetTickCount() * 10000;
    }
    return A44_OK;
}
static HRESULT WINAPI ck_GetCharacteristics(void *p, DWORD *ch) { (void)p; if (!ch) return A44_POINTER; *ch = 1; return A44_OK; }   /* AUDIOCLOCK_CHARACTERISTIC_FIXED_FREQ */
static HRESULT WINAPI ck_GetDevicePosition(void *p, UINT64 *pos, UINT64 *qpc)
{
    A44_CL *c = CL_FROM(p, vclk);
    HRESULT hr = ck_GetPosition(p, pos, qpc);
    if (hr >= 0 && pos) *pos /= c->blk;                          /* IAudioClock2: frames */
    return hr;
}
static const void *const ck_vt[] = { (void *)ck_QI, (void *)ck_AddRef, (void *)ck_Release, (void *)ck_GetFrequency, (void *)ck_GetPosition, (void *)ck_GetCharacteristics, (void *)ck_GetDevicePosition };

/* ISimpleAudioVolume */
static HRESULT WINAPI sv_QI(void *p, const GUID *i, void **o) { return svc_qi44(CL_FROM(p, vsav), p, &IID_SAV44, NULL, i, o); }
static ULONG WINAPI sv_AddRef(void *p) { return cl_addref(CL_FROM(p, vsav)); }
static ULONG WINAPI sv_Release(void *p) { return cl_release(CL_FROM(p, vsav)); }
static HRESULT WINAPI sv_SetMaster(void *p, float v, const GUID *ctx) { (void)ctx; if (v < 0.0f || v > 1.0f) return A44_INVALID; CL_FROM(p, vsav)->svol = v; return A44_OK; }
static HRESULT WINAPI sv_GetMaster(void *p, float *v) { if (!v) return A44_POINTER; *v = CL_FROM(p, vsav)->svol; return A44_OK; }
static HRESULT WINAPI sv_SetMute(void *p, BOOL m, const GUID *ctx) { (void)ctx; CL_FROM(p, vsav)->smute = m ? 1 : 0; return A44_OK; }
static HRESULT WINAPI sv_GetMute(void *p, BOOL *m) { if (!m) return A44_POINTER; *m = CL_FROM(p, vsav)->smute; return A44_OK; }
static const void *const sv_vt[] = { (void *)sv_QI, (void *)sv_AddRef, (void *)sv_Release, (void *)sv_SetMaster, (void *)sv_GetMaster, (void *)sv_SetMute, (void *)sv_GetMute };

/* IAudioStreamVolume: the first channel's volume is applied to all (16-bit
 * device mix) */
static HRESULT WINAPI as_QI(void *p, const GUID *i, void **o) { return svc_qi44(CL_FROM(p, vasv), p, &IID_ASV44, NULL, i, o); }
static ULONG WINAPI as_AddRef(void *p) { return cl_addref(CL_FROM(p, vasv)); }
static ULONG WINAPI as_Release(void *p) { return cl_release(CL_FROM(p, vasv)); }
static HRESULT WINAPI as_GetChannelCount(void *p, UINT32 *n) { if (!n) return A44_POINTER; *n = CL_FROM(p, vasv)->ch; return A44_OK; }
static HRESULT WINAPI as_SetChannelVolume(void *p, UINT32 i, float v)
{ A44_CL *c = CL_FROM(p, vasv); if (i >= c->ch || v < 0.0f || v > 1.0f) return A44_INVALID; c->chvol[i] = v; return A44_OK; }
static HRESULT WINAPI as_GetChannelVolume(void *p, UINT32 i, float *v)
{ A44_CL *c = CL_FROM(p, vasv); if (!v) return A44_POINTER; if (i >= c->ch) return A44_INVALID; *v = c->chvol[i]; return A44_OK; }
static HRESULT WINAPI as_SetAll(void *p, UINT32 n, const float *v)
{
    A44_CL *c = CL_FROM(p, vasv); UINT32 i;
    if (!v) return A44_POINTER;
    if (n != c->ch) return A44_INVALID;
    for (i = 0; i < n; i++) if (v[i] < 0.0f || v[i] > 1.0f) return A44_INVALID;
    for (i = 0; i < n; i++) c->chvol[i] = v[i];
    return A44_OK;
}
static HRESULT WINAPI as_GetAll(void *p, UINT32 n, float *v)
{
    A44_CL *c = CL_FROM(p, vasv); UINT32 i;
    if (!v) return A44_POINTER;
    if (n != c->ch) return A44_INVALID;
    for (i = 0; i < n; i++) v[i] = c->chvol[i];
    return A44_OK;
}
static const void *const as_vt[] = { (void *)as_QI, (void *)as_AddRef, (void *)as_Release, (void *)as_GetChannelCount, (void *)as_SetChannelVolume, (void *)as_GetChannelVolume, (void *)as_SetAll, (void *)as_GetAll };

/* IAudioSessionControl (2) */
static HRESULT WINAPI sc_QI(void *p, const GUID *i, void **o) { return svc_qi44(CL_FROM(p, vasc), p, &IID_ASC44, &IID_ASC2_44, i, o); }
static ULONG WINAPI sc_AddRef(void *p) { return cl_addref(CL_FROM(p, vasc)); }
static ULONG WINAPI sc_Release(void *p) { return cl_release(CL_FROM(p, vasc)); }
static HRESULT WINAPI sc_GetState(void *p, int *st) { if (!st) return A44_POINTER; *st = CL_FROM(p, vasc)->started ? 1 : 0; return A44_OK; }   /* Active / Inactive */
static HRESULT WINAPI sc_GetString(void *p, WCHAR **s) { (void)p; if (!s) return A44_POINTER; *s = wdup44(L""); return *s ? A44_OK : A44_OOM; }
static HRESULT WINAPI sc_SetString(void *p, const WCHAR *s, const GUID *ctx) { (void)p; (void)ctx; return s ? A44_OK : A44_POINTER; }
static HRESULT WINAPI sc_GetGrouping(void *p, GUID *g) { (void)p; if (!g) return A44_POINTER; memset(g, 0, sizeof *g); return A44_OK; }
static HRESULT WINAPI sc_SetGrouping(void *p, const GUID *g, const GUID *ctx) { (void)p; (void)ctx; return g ? A44_OK : A44_POINTER; }
static HRESULT WINAPI sc_Register(void *p, void *ev)
{
    A44_CL *c = CL_FROM(p, vasc);
    if (!ev) return A44_POINTER;
    (*(ULONG (WINAPI **)(void *))(*(void ***)ev + 1))(ev);      /* AddRef */
    EnterCriticalSection(&c->cs);
    if (c->events) (*(ULONG (WINAPI **)(void *))(*(void ***)c->events + 2))(c->events);
    c->events = ev;
    LeaveCriticalSection(&c->cs);
    return A44_OK;
}
static HRESULT WINAPI sc_Unregister(void *p, void *ev)
{
    A44_CL *c = CL_FROM(p, vasc); void *old = NULL;
    if (!ev) return A44_POINTER;
    EnterCriticalSection(&c->cs);
    if (c->events == ev) { old = c->events; c->events = NULL; }
    LeaveCriticalSection(&c->cs);
    if (old) (*(ULONG (WINAPI **)(void *))(*(void ***)old + 2))(old);
    return old ? A44_OK : A44_NOTFOUND;
}
static HRESULT WINAPI sc_GetSessionId(void *p, WCHAR **s)
{
    WCHAR b[64]; DWORD pid = GetCurrentProcessId(); int i = 0, k; const char *t = "{0.0.0.00000000}|REX|";
    (void)p;
    if (!s) return A44_POINTER;
    for (; t[i]; i++) b[i] = (WCHAR)t[i];
    for (k = 28; k >= 0; k -= 4) b[i++] = (WCHAR)"0123456789ABCDEF"[(pid >> k) & 15];
    b[i] = 0;
    *s = wdup44(b);
    return *s ? A44_OK : A44_OOM;
}
static HRESULT WINAPI sc_GetProcessId(void *p, DWORD *pid) { (void)p; if (!pid) return A44_POINTER; *pid = GetCurrentProcessId(); return A44_OK; }
static HRESULT WINAPI sc_IsSystemSounds(void *p) { (void)p; return A44_FALSE; }
static HRESULT WINAPI sc_SetDucking(void *p, BOOL b) { (void)p; (void)b; return A44_OK; }
static const void *const sc_vt[] = {
    (void *)sc_QI, (void *)sc_AddRef, (void *)sc_Release, (void *)sc_GetState, (void *)sc_GetString, (void *)sc_SetString,
    (void *)sc_GetString, (void *)sc_SetString, (void *)sc_GetGrouping, (void *)sc_SetGrouping,
    (void *)sc_Register, (void *)sc_Unregister,
    (void *)sc_GetSessionId, (void *)sc_GetSessionId, (void *)sc_GetProcessId, (void *)sc_IsSystemSounds, (void *)sc_SetDucking
};

static HRESULT cl_make44(int flow, UINT id, const GUID *iid, void **out)
{
    A44_CL *c = (A44_CL *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *c);
    HRESULT hr; int i;
    if (!c) return A44_OOM;
    c->v = ac_vt; c->vrend = rc_vt; c->vcap = cc_vt; c->vclk = ck_vt; c->vsav = sv_vt; c->vasv = as_vt; c->vasc = sc_vt;
    c->ref = 1; c->flow = flow; c->id = id; c->svol = 1.0f;
    for (i = 0; i < 8; i++) c->chvol[i] = 1.0f;
    InitializeCriticalSection(&c->cs);
    hr = cl_qi(c, iid, out);
    cl_release(c);
    return hr;
}

/* ======================================================================== */
/*  IMMDevice, IMMEndpoint, IMMDeviceCollection, IMMDeviceEnumerator         */
/* ======================================================================== */
#define DEV_FROM_EP(p) SELF(A44_DEV, p, vep)
static HRESULT WINAPI dv_QI(A44_DEV *t, const GUID *iid, void **out)
{
    if (!out) return A44_POINTER;
    if (geq44(iid, &IID_Unk44) || geq44(iid, &IID_MMD44)) { InterlockedIncrement(&t->ref); *out = t; return A44_OK; }
    if (geq44(iid, &IID_MMEP44)) { InterlockedIncrement(&t->ref); *out = &t->vep; return A44_OK; }
    *out = NULL; return A44_NOIFACE;
}
static ULONG WINAPI dv_AddRef(A44_DEV *t) { return (ULONG)InterlockedIncrement(&t->ref); }
static ULONG WINAPI dv_Release(A44_DEV *t) { LONG r = InterlockedDecrement(&t->ref); if (!r) HeapFree(GetProcessHeap(), 0, t); return (ULONG)r; }
static HRESULT WINAPI dv_Activate(A44_DEV *t, const GUID *iid, DWORD ctx, void *params, void **out)
{
    (void)ctx; (void)params;
    if (!out) return A44_POINTER;
    *out = NULL;
    if (geq44(iid, &IID_AC44) || geq44(iid, &IID_AC2_44) || geq44(iid, &IID_AC3_44)) return cl_make44(t->flow, t->id, iid, out);
    if (geq44(iid, &IID_AEV44)) {
        A44_EPV *e = (A44_EPV *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *e);
        DWORD w = 0xFFFFFFFFUL;
        if (!e) return A44_OOM;
        e->v = ev_vt; e->ref = 1; e->id = t->id;
        if (t->flow == 0 && mm44() && w44.ogetvol && w44.ogetvol((HWAVEOUT)(UINT_PTR)t->id, &w) == 0) e->vol = (float)(w & 0xFFFF) / 65535.0f;
        else e->vol = 1.0f;
        *out = e;
        return A44_OK;
    }
    return A44_NOIFACE;
}
static HRESULT WINAPI dv_OpenPropertyStore(A44_DEV *t, DWORD stgm, void **out)
{
    A44_PS *s;
    (void)stgm;
    if (!out) return A44_POINTER;
    s = (A44_PS *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *s);
    if (!s) { *out = NULL; return A44_OOM; }
    s->v = ps_vt; s->ref = 1; s->flow = t->flow; s->id = t->id;
    *out = s;
    return A44_OK;
}
static HRESULT WINAPI dv_GetId(A44_DEV *t, WCHAR **id)
{
    WCHAR b[80];
    if (!id) return A44_POINTER;
    devid44(t->flow, t->id, b);
    *id = wdup44(b);
    return *id ? A44_OK : A44_OOM;
}
static HRESULT WINAPI dv_GetState(A44_DEV *t, DWORD *st) { (void)t; if (!st) return A44_POINTER; *st = 1; return A44_OK; }   /* DEVICE_STATE_ACTIVE */
static const void *const dv_vt[] = { (void *)dv_QI, (void *)dv_AddRef, (void *)dv_Release, (void *)dv_Activate, (void *)dv_OpenPropertyStore, (void *)dv_GetId, (void *)dv_GetState };
static HRESULT WINAPI ep_QI(void *p, const GUID *iid, void **out) { return dv_QI(DEV_FROM_EP(p), iid, out); }
static ULONG WINAPI ep_AddRef(void *p) { return dv_AddRef(DEV_FROM_EP(p)); }
static ULONG WINAPI ep_Release(void *p) { return dv_Release(DEV_FROM_EP(p)); }
static HRESULT WINAPI ep_GetDataFlow(void *p, int *f) { if (!f) return A44_POINTER; *f = DEV_FROM_EP(p)->flow; return A44_OK; }
static const void *const ep_vt[] = { (void *)ep_QI, (void *)ep_AddRef, (void *)ep_Release, (void *)ep_GetDataFlow };

static HRESULT dev_make44(int flow, UINT id, const GUID *iid, void **out)
{
    A44_DEV *d = (A44_DEV *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *d);
    HRESULT hr;
    if (!d) return A44_OOM;
    d->v = dv_vt; d->vep = ep_vt; d->ref = 1; d->flow = flow; d->id = id;
    hr = dv_QI(d, iid, out);
    dv_Release(d);
    return hr;
}

static HRESULT WINAPI co_QI(A44_COLL *t, const GUID *iid, void **out)
{
    if (!out) return A44_POINTER;
    if (geq44(iid, &IID_Unk44) || geq44(iid, &IID_MMDC44)) { InterlockedIncrement(&t->ref); *out = t; return A44_OK; }
    *out = NULL; return A44_NOIFACE;
}
static ULONG WINAPI co_AddRef(A44_COLL *t) { return (ULONG)InterlockedIncrement(&t->ref); }
static ULONG WINAPI co_Release(A44_COLL *t) { LONG r = InterlockedDecrement(&t->ref); if (!r) HeapFree(GetProcessHeap(), 0, t); return (ULONG)r; }
static HRESULT WINAPI co_GetCount(A44_COLL *t, UINT *n) { if (!n) return A44_POINTER; *n = t->n; return A44_OK; }
static HRESULT WINAPI co_Item(A44_COLL *t, UINT i, void **out)
{
    UINT k = 0, outs = t->flow == 2 ? ndev44(0) : 0; int fl = t->flow;
    if (!out) return A44_POINTER;
    *out = NULL;
    if (i >= t->n) return A44_INVALID;
    if (fl == 2) { if (i < outs) fl = 0, k = i; else fl = 1, k = i - outs; }   /* eAll: render, then capture */
    else k = i;
    return dev_make44(fl, k, &IID_MMD44, out);
}
static const void *const co_vt[] = { (void *)co_QI, (void *)co_AddRef, (void *)co_Release, (void *)co_GetCount, (void *)co_Item };

static HRESULT WINAPI en_QI(A44_ENUM *t, const GUID *iid, void **out)
{
    if (!out) return A44_POINTER;
    if (geq44(iid, &IID_Unk44) || geq44(iid, &IID_MMDE44)) { InterlockedIncrement(&t->ref); *out = t; return A44_OK; }
    *out = NULL; return A44_NOIFACE;
}
static ULONG WINAPI en_AddRef(A44_ENUM *t) { return (ULONG)InterlockedIncrement(&t->ref); }
static ULONG WINAPI en_Release(A44_ENUM *t)
{
    LONG r = InterlockedDecrement(&t->ref);
    if (!r) {
        int i;
        for (i = 0; i < 8; i++) if (t->clients[i]) (*(ULONG (WINAPI **)(void *))(*(void ***)t->clients[i] + 2))(t->clients[i]);
        HeapFree(GetProcessHeap(), 0, t);
    }
    return (ULONG)r;
}
static HRESULT WINAPI en_EnumAudioEndpoints(A44_ENUM *t, int flow, DWORD mask, void **out)
{
    A44_COLL *c;
    (void)t;
    if (!out) return A44_POINTER;
    *out = NULL;
    if (flow < 0 || flow > 2 || !mask || (mask & ~0xFUL)) return A44_INVALID;
    c = (A44_COLL *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *c);
    if (!c) return A44_OOM;
    c->v = co_vt; c->ref = 1; c->flow = flow;
    c->n = (mask & 1) ? (flow == 2 ? ndev44(0) + ndev44(1) : ndev44(flow)) : 0;   /* DEVICE_STATE_ACTIVE */
    *out = c;
    return A44_OK;
}
static HRESULT WINAPI en_GetDefaultAudioEndpoint(A44_ENUM *t, int flow, int role, void **out)
{
    (void)t;
    if (!out) return A44_POINTER;
    *out = NULL;
    if ((flow != 0 && flow != 1) || role < 0 || role > 2) return A44_INVALID;
    if (!ndev44(flow)) return A44_NOTFOUND;
    return dev_make44(flow, 0, &IID_MMD44, out);
}
static HRESULT WINAPI en_GetDevice(A44_ENUM *t, const WCHAR *id, void **out)
{
    UINT i, f;
    (void)t;
    if (!id || !out) return A44_POINTER;
    *out = NULL;
    for (f = 0; f < 2; f++) for (i = 0; i < ndev44((int)f); i++) {
        WCHAR b[80]; int k;
        devid44((int)f, i, b);
        for (k = 0; b[k] && id[k] && (b[k] == id[k] || (b[k] >= 'a' && b[k] <= 'f' && id[k] == b[k] - 32)); k++) ;
        if (!b[k] && !id[k]) return dev_make44((int)f, i, &IID_MMD44, out);
    }
    return A44_NOTFOUND;
}
static HRESULT WINAPI en_Register(A44_ENUM *t, void *cl)
{
    int i;
    if (!cl) return A44_POINTER;
    for (i = 0; i < 8; i++) if (!t->clients[i]) {
        (*(ULONG (WINAPI **)(void *))(*(void ***)cl + 1))(cl);
        t->clients[i] = cl;
        return A44_OK;
    }
    return A44_OOM;
}
static HRESULT WINAPI en_Unregister(A44_ENUM *t, void *cl)
{
    int i;
    if (!cl) return A44_POINTER;
    for (i = 0; i < 8; i++) if (t->clients[i] == cl) {
        t->clients[i] = NULL;
        (*(ULONG (WINAPI **)(void *))(*(void ***)cl + 2))(cl);
        return A44_OK;
    }
    return A44_NOTFOUND;
}
static const void *const en_vt[] = { (void *)en_QI, (void *)en_AddRef, (void *)en_Release, (void *)en_EnumAudioEndpoints, (void *)en_GetDefaultAudioEndpoint, (void *)en_GetDevice, (void *)en_Register, (void *)en_Unregister };

/* CoCreateInstance(CLSID_MMDeviceEnumerator) where the system has no such
 * class (shimapi16.c's class table) */
HRESULT rexsh_audio_create(const GUID *clsid, const GUID *iid, void **out)
{
    A44_ENUM *e; HRESULT hr;
    if (!geq44(clsid, &CLSID_MMDE44)) return (HRESULT)0x80040154L;   /* REGDB_E_CLASSNOTREG */
    e = (A44_ENUM *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *e);
    if (!e) return A44_OOM;
    e->v = en_vt; e->ref = 1;
    hr = en_QI(e, iid, out);
    en_Release(e);
    return hr;
}
