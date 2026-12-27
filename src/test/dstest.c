/*
 * dstest.c - DSTEST.EXE: DirectSound, call by call, with sounds whose
 *            recording can be measured
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   DSTEST OUT.TXT [DLL [3d | fx]]   DLL: REXDX.DLL (default) or DSOUND.DLL
 *
 * Every line of OUT.TXT is one check: what was asked, what came back.  The
 * sounds are, in this order, 600 ms each with 300 ms of silence between:
 *   1  440 Hz both channels      2  the same, pan hard left     3  hard right
 *   4  440 Hz at -12 dB          5  the same buffer at twice its frequency
 *   6  8 bit stereo 11025 Hz: 500 Hz left, 1000 Hz right
 *   7  a 50 ms loop of 1000 Hz   8  440 + 660 Hz: a duplicate at 3/2 the rate
 *   9  a stream: 4 x 60 ms ring filled at its position notifications, a
 *      sweep from 300 to 1200 Hz - a gap or a repeat shows as a jump
 * With 3d: only 3D sounds, 440 Hz at half of full scale, 300 ms each; what
 * each has to be (left, right of full scale, Hz) stands in its line.
 * With fx: DirectSound's reverb as a media object, no sound card needed: its
 * answers, and what a click turns into, measured (REXDX.DLL, or DSDMO.DLL).
 * tools/sndcmp.py measures the recording (QEMU: -audiodev wav).
 */
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mmsystem.h>
#include <dsound.h>

static FILE *out;
static IDirectSound8 *ds;
static void say(const char *what, HRESULT h) { fprintf(out, "%-44s %08lX\n", what, (unsigned long)h); fflush(out); }
static void fmt(WAVEFORMATEX *f, int rate, int ch, int bits)
{
    memset(f, 0, sizeof *f); f->wFormatTag = WAVE_FORMAT_PCM; f->nChannels = (WORD)ch; f->nSamplesPerSec = rate; f->wBitsPerSample = (WORD)bits;
    f->nBlockAlign = (WORD)(ch * bits / 8); f->nAvgBytesPerSec = rate * f->nBlockAlign;
}
static IDirectSoundBuffer *make(int rate, int ch, int bits, DWORD bytes, DWORD flags)
{
    DSBUFFERDESC d; WAVEFORMATEX f; IDirectSoundBuffer *b = NULL; HRESULT h;
    fmt(&f, rate, ch, bits); memset(&d, 0, sizeof d); d.dwSize = sizeof(DSBUFFERDESC1); d.dwFlags = flags; d.dwBufferBytes = bytes; d.lpwfxFormat = &f;
    h = IDirectSound_CreateSoundBuffer(ds, &d, &b, NULL);
    if (h != DS_OK) say("CreateSoundBuffer", h);
    return b;
}
#define PI2 6.28318530717958648
/* a tone per channel */
static void tone(IDirectSoundBuffer *b, int rate, int ch, int bits, double hz0, double hz1, double a)
{
    void *p, *q; DWORD n, m, i, fr; int c;
    if (IDirectSoundBuffer_Lock(b, 0, 0, &p, &n, &q, &m, DSBLOCK_ENTIREBUFFER) != DS_OK) { say("Lock", 1); return; }
    fr = n / (ch * bits / 8);
    for (i = 0; i < fr; i++) for (c = 0; c < ch; c++) {
        double v = a * sin(PI2 * (c ? hz1 : hz0) * i / rate);
        if (bits == 8) ((BYTE *)p)[i * ch + c] = (BYTE)(int)(128.5 + v * 127); else ((short *)p)[i * ch + c] = (short)(int)floor(v * 32767 + 0.5);
    }
    IDirectSoundBuffer_Unlock(b, p, n, q, m);
}
static void play(IDirectSoundBuffer *b, const char *what, int ms)
{
    DWORD t = GetTickCount(), s = 0; HRESULT h;
    IDirectSoundBuffer_SetCurrentPosition(b, 0);
    h = IDirectSoundBuffer_Play(b, 0, 0, 0);
    do { Sleep(10); IDirectSoundBuffer_GetStatus(b, &s); } while ((s & DSBSTATUS_PLAYING) && GetTickCount() - t < 5000);
    fprintf(out, "%-44s %08lX, played %lu ms (%d)\n", what, (unsigned long)h, GetTickCount() - t, ms); fflush(out);
    Sleep(300);
}
static BOOL CALLBACK list(LPGUID g, LPCSTR d, LPCSTR m, LPVOID x) { (void)x; fprintf(out, "  device: %s [%s]%s\n", d, m, g ? "" : " (default)"); return TRUE; }

/* a sound in space, and what of it has to arrive */
static void space(void)
{
    DSBUFFERDESC de; IDirectSoundBuffer *p = NULL, *b; IDirectSound3DListener *l = NULL; IDirectSound3DBuffer *q = NULL; HRESULT h;
    memset(&de, 0, sizeof de); de.dwSize = sizeof de; de.dwFlags = DSBCAPS_PRIMARYBUFFER | DSBCAPS_CTRL3D;
    h = IDirectSound_CreateSoundBuffer(ds, &de, &p, NULL); say("primary buffer with CTRL3D", h); if (h != DS_OK) return;
    h = IDirectSoundBuffer_QueryInterface(p, &IID_IDirectSound3DListener, (void **)&l); say("IDirectSound3DListener", h); if (h != DS_OK) return;
    b = make(22050, 1, 16, 22050 * 2 * 3 / 10, DSBCAPS_CTRL3D | DSBCAPS_CTRLVOLUME | DSBCAPS_CTRLFREQUENCY | DSBCAPS_GLOBALFOCUS); if (!b) return;
    h = IDirectSoundBuffer_QueryInterface(b, &IID_IDirectSound3DBuffer, (void **)&q); say("IDirectSound3DBuffer", h); if (h != DS_OK) return;
    tone(b, 22050, 1, 16, 440, 0, 0.5);
    IDirectSound3DBuffer_SetPosition(q, 0, 0, 1, DS3D_IMMEDIATE); play(b, "10: in front            0.500 0.500 440", 300);
    IDirectSound3DBuffer_SetPosition(q, -1, 0, 0, DS3D_IMMEDIATE); play(b, "11: left                0.500 0.000 440", 300);
    IDirectSound3DBuffer_SetPosition(q, 1, 0, 0, DS3D_IMMEDIATE); play(b, "12: right               0.000 0.500 440", 300);
    IDirectSound3DBuffer_SetPosition(q, 0, 0, 2, DS3D_IMMEDIATE); play(b, "13: distance 2          0.250 0.250 440", 300);
    IDirectSound3DBuffer_SetPosition(q, 0, 0, 8, DS3D_IMMEDIATE); play(b, "14: distance 8          0.062 0.062 440", 300);
    IDirectSound3DBuffer_SetMaxDistance(q, 4, DS3D_IMMEDIATE); play(b, "15: 8, but at most 4    0.125 0.125 440", 300);
    IDirectSound3DBuffer_SetMaxDistance(q, 1000, DS3D_IMMEDIATE); IDirectSound3DBuffer_SetPosition(q, 0, 0, 1, DS3D_IMMEDIATE);
    IDirectSound3DListener_SetOrientation(l, 1, 0, 0, 0, 1, 0, DS3D_IMMEDIATE); play(b, "16: listener looks right 0.500 0.000 440", 300);
    IDirectSound3DListener_SetOrientation(l, 0, 0, 1, 0, 1, 0, DS3D_IMMEDIATE);
    IDirectSound3DBuffer_SetConeOrientation(q, 0, 0, 1, DS3D_IMMEDIATE); IDirectSound3DBuffer_SetConeAngles(q, 90, 180, DS3D_IMMEDIATE); IDirectSound3DBuffer_SetConeOutsideVolume(q, -1200, DS3D_IMMEDIATE);
    play(b, "17: behind its cone     0.125 0.125 440", 300);
    IDirectSound3DBuffer_SetConeAngles(q, 360, 360, DS3D_IMMEDIATE); IDirectSound3DBuffer_SetVelocity(q, 0, 0, -34, DS3D_IMMEDIATE); play(b, "18: coming at 34 m/s    0.500 0.500 489", 270);
    IDirectSound3DBuffer_SetVelocity(q, 0, 0, 0, DS3D_IMMEDIATE); IDirectSound3DBuffer_SetPosition(q, -1, 0, 0, DS3D_DEFERRED); play(b, "19: left, not yet said  0.500 0.500 440", 300);
    IDirectSound3DListener_CommitDeferredSettings(l); play(b, "20: now                 0.500 0.000 440", 300);
    IDirectSound3DBuffer_SetMode(q, DS3DMODE_DISABLE, DS3D_IMMEDIATE); play(b, "21: 3D off              0.500 0.500 440", 300);
    say("references: 3D buffer", (HRESULT)IDirectSound3DBuffer_Release(q)); say("references: buffer", (HRESULT)IDirectSoundBuffer_Release(b)); say("references: listener", (HRESULT)IDirectSound3DListener_Release(l)); say("references: primary buffer", (HRESULT)IDirectSoundBuffer_Release(p));
}

/* ---- fx: the I3DL2 reverb, driven like RenderWare's sound library does it ---- */
typedef struct { GUID major, sub; BOOL fixed, temporal; ULONG sample; GUID form; void *unk; ULONG cb; BYTE *fmt; } MTYPE;
typedef struct { void *buf; DWORD status; __int64 t, len; } OUTBUF;
typedef struct { LONG room, roomhf; float roll, decay, hfratio; LONG refl; float refldelay; LONG rev; float revdelay, diffusion, density, hfref; } I3D;
typedef struct { const void *const *vt; long ref; BYTE *p; DWORD n, max; } BUF;
static HRESULT WINAPI b_QI(BUF *b, const GUID *g, void **o) { (void)b; (void)g; *o = NULL; return E_NOINTERFACE; }
static ULONG WINAPI b_AddRef(BUF *b) { return (ULONG)++b->ref; }
static ULONG WINAPI b_Release(BUF *b) { return (ULONG)--b->ref; }
static HRESULT WINAPI b_SetLength(BUF *b, DWORD n) { if (n > b->max) return E_INVALIDARG; b->n = n; return S_OK; }
static HRESULT WINAPI b_GetMax(BUF *b, DWORD *n) { *n = b->max; return S_OK; }
static HRESULT WINAPI b_Get(BUF *b, BYTE **p, DWORD *n) { if (p) *p = b->p; if (n) *n = b->n; return S_OK; }
static const void *const b_vt[] = { (const void *)b_QI, (const void *)b_AddRef, (const void *)b_Release, (const void *)b_SetLength, (const void *)b_GetMax, (const void *)b_Get };
#define M(o, k) ((*(void ***)(o))[k])
static int g_bad; static void want(const char *t, double lo, double hi, double got) { int bad = got < lo || got > hi; g_bad += bad; fprintf(out, "%-52s %10.3f to %10.3f: %10.3f%s\n", t, lo, hi, got, bad ? "  WRONG" : ""); fflush(out); }
static void wanth(const char *t, HRESULT w, HRESULT h) { int bad = w != h; g_bad += bad; fprintf(out, "%-52s %08lX: %08lX%s\n", t, (unsigned long)w, (unsigned long)h, bad ? "  WRONG" : ""); fflush(out); }
#define FXR 44100
#define FXN (FXR * 5 / 2)
static short g_s[FXN * 2];
/* a tone of 20 ms (hz 0: one click), then silence, through the effect on the spot, and how it dies away: seconds for 60 dB, energy of what was added against what went in, first sample of it in ms */
static void decay(void *ip, void *mo, double hz, double *t60, double *en, double *first)
{
    static double e[FXN]; double in = 0, sum = 0, a = 0, b = 0; int i, k = hz > 0 ? FXR / 50 : 1, f = -1, i5 = -1, i35 = -1; short *d = (short *)malloc(k * 2);
    ((HRESULT (WINAPI *)(void *))M(mo, 16))(mo);                          /* Flush */
    memset(g_s, 0, sizeof g_s);
    for (i = 0; i < k; i++) { double v = hz > 0 ? 0.4 * sin(PI2 * hz * i / FXR) * sin(PI2 * i / (2.0 * k)) : 0.9; d[i] = g_s[i * 2] = g_s[i * 2 + 1] = (short)(v * 32767); in += 2.0 * d[i] * d[i]; }
    for (i = 0; i < FXN; i += 1050) ((HRESULT (WINAPI *)(void *, ULONG, BYTE *, __int64, DWORD))M(ip, 3))(ip, 4 * (FXN - i < 1050 ? FXN - i : 1050), (BYTE *)(g_s + i * 2), 0, 0);
    for (i = 0; i < k; i++) { g_s[i * 2] -= d[i]; g_s[i * 2 + 1] -= d[i]; }        /* without the dry sound */
    for (i = 0; i < FXN; i++) { a = g_s[i * 2]; b = g_s[i * 2 + 1]; if (f < 0 && (a > 8 || a < -8)) f = i; e[i] = a * a + b * b; sum += e[i]; }
    for (a = sum, i = 0; i < FXN; i++) { if (i5 < 0 && a < sum * 0.31623) i5 = i; if (i35 < 0 && a < sum * 0.000316) i35 = i; a -= e[i]; }
    *en = sum / in; *first = f * 1000.0 / FXR; *t60 = i5 >= 0 && i35 > i5 ? (double)(i35 - i5) * 2 / FXR : 0; free(d);
}
static int effect(HMODULE m)
{
    static const GUID cl = { 0xEF985E71, 0xD5C7, 0x42D4, { 0xBA, 0x4D, 0x2D, 0x07, 0x3E, 0x2E, 0x96, 0xF4 } }, cf = { 1, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }, imo = { 0xD8AD0F58, 0x5494, 0x4102, { 0x97, 0xC5, 0xEC, 0x79, 0x8E, 0x59, 0xBC, 0xF4 } },
        ipl = { 0x651B9AD0, 0x0FC7, 0x4AA9, { 0x95, 0x38, 0xD8, 0x99, 0x31, 0x01, 0x07, 0x41 } }, ifx = { 0x4B166A6A, 0x0D66, 0x43F3, { 0x80, 0xE3, 0xEE, 0x62, 0x80, 0xDE, 0xE1, 0xA4 } },
        audio = { 0x73647561, 0, 0x10, { 0x80, 0, 0, 0xAA, 0, 0x38, 0x9B, 0x71 } }, pcm = { 1, 0, 0x10, { 0x80, 0, 0, 0xAA, 0, 0x38, 0x9B, 0x71 } }, wave = { 0x05589F81, 0xC356, 0x11CE, { 0xBF, 0x01, 0, 0xAA, 0, 0x55, 0x59, 0x5A } };
    HRESULT (WINAPI *gc)(const GUID *, const GUID *, void **) = (void *)GetProcAddress(m, "DllGetClassObject"); void *c = NULL, *mo = NULL, *ip = NULL, *fx = NULL, *m2 = NULL; I3D p; MTYPE t; WAVEFORMATEX w; double t60, en, first, e0; DWORD fl, st; int i; BUF bi, bo; OUTBUF o; static short a[4096], b[4096], r[4096];
#define SETT(ob, k, fl) ((HRESULT (WINAPI *)(void *, DWORD, const MTYPE *, DWORD))M(ob, k))(ob, 0, &t, fl)
#define ALL(pp) ((HRESULT (WINAPI *)(void *, I3D *))M(fx, 3))(fx, pp)
    if (!gc) { say("no DllGetClassObject", 1); return 1; }
    wanth("class object", S_OK, gc(&cl, &cf, &c)); if (!c) return 1;
    wanth("CreateInstance(IMediaObject)", S_OK, ((HRESULT (WINAPI *)(void *, void *, const GUID *, void **))M(c, 3))(c, NULL, &imo, &mo)); if (!mo) return 1;
    wanth("IMediaObjectInPlace", S_OK, ((HRESULT (WINAPI *)(void *, const GUID *, void **))M(mo, 0))(mo, &ipl, &ip)); wanth("IDirectSoundFXI3DL2Reverb", S_OK, ((HRESULT (WINAPI *)(void *, const GUID *, void **))M(mo, 0))(mo, &ifx, &fx)); if (!ip || !fx) return 1;
    memset(&p, 0, sizeof p); wanth("GetAllParameters", S_OK, ((HRESULT (WINAPI *)(void *, I3D *))M(fx, 4))(fx, &p)); want("  decay time at the beginning", 1.489, 1.491, p.decay); want("  reverb level at the beginning", 200, 200, p.rev);
    i = p.room; p.room = 1; wanth("room level above 0", E_INVALIDARG, ALL(&p)); p.room = i;
    memset(&t, 0, sizeof t); t.major = audio; t.sub = pcm; t.form = wave; t.cb = sizeof w; t.fmt = (BYTE *)&w; fmt(&w, FXR, 2, 24); wanth("SetInputType, 24 bits", (HRESULT)0x80040205L, SETT(mo, 8, 0));
    fmt(&w, FXR, 2, 16); wanth("SetInputType, 16 bits stereo", S_OK, SETT(mo, 8, 0)); w.nChannels = 1; w.nBlockAlign = 2; wanth("SetOutputType, mono", (HRESULT)0x80040205L, SETT(mo, 9, 0)); fmt(&w, FXR, 2, 16); wanth("SetOutputType, stereo", S_OK, SETT(mo, 9, 0));
    p.room = 0; p.roomhf = 0; p.refl = -10000; p.refldelay = 0.010f; p.rev = 0; p.revdelay = 0.020f; p.decay = 1.0f; p.hfratio = 1.0f; wanth("SetAllParameters", S_OK, ALL(&p));
    decay(ip, mo, 0, &t60, &en, &first); want("click, decay 1.0 s: seconds for 60 dB", 0.93, 1.07, t60); want("  energy added (reverb 0 dB: 1)", 0.6, 1.6, en); want("  begins after 30 ms and the first comb's 25", 55, 57, first); e0 = en;
    p.decay = 0.4f; ALL(&p); decay(ip, mo, 0, &t60, &en, &first); want("click, decay 0.4 s", 0.36, 0.44, t60); want("  energy as before", e0 * 0.6, e0 * 1.6, en);
    p.decay = 1.0f; p.rev = -2000; ALL(&p); decay(ip, mo, 0, &t60, &en, &first); want("click, reverb -20 dB: energy, dB", -20.7, -19.3, 10 * log10(en / e0));
    p.rev = 0; p.hfratio = 0.4f; ALL(&p); decay(ip, mo, 300, &t60, &en, &first); want("300 Hz, decay 1.0 s, heights 0.4: seconds", 0.9, 1.1, t60); decay(ip, mo, 5000, &t60, &en, &first); want("5000 Hz, the same: seconds", 0.34, 0.48, t60);
    p.rev = -10000; p.refl = 0; ALL(&p); decay(ip, mo, 0, &t60, &en, &first); want("first reflections alone begin after 10 ms", 9.9, 10.2, first); want("  their energy (0 dB: 1)", 0.8, 1.2, en);
    p.room = -10000; ALL(&p); decay(ip, mo, 0, &t60, &en, &first); want("room off: nothing is added", 0, 0, en);
    /* the other way round: buffers in and out, against Process with the same sound */
    wanth("CreateInstance, a second one", S_OK, ((HRESULT (WINAPI *)(void *, void *, const GUID *, void **))M(c, 3))(c, NULL, &imo, &m2)); wanth("SetInputType", S_OK, SETT(m2, 8, 0)); wanth("SetOutputType", S_OK, SETT(m2, 9, 0));
    ((HRESULT (WINAPI *)(void *, DWORD))M(fx, 5))(fx, 0); ((HRESULT (WINAPI *)(void *))M(mo, 16))(mo);
    for (i = 0; i < 4096; i++) a[i] = r[i] = (short)(9000 * sin(PI2 * (i / 2) * (i & 1 ? 700.0 : 440.0) / FXR));
    ((HRESULT (WINAPI *)(void *, ULONG, BYTE *, __int64, DWORD))M(ip, 3))(ip, sizeof r, (BYTE *)r, 0, 0);
    bi.vt = bo.vt = b_vt; bi.ref = bo.ref = 1; bi.p = (BYTE *)a; bi.n = bi.max = sizeof a; bo.p = (BYTE *)b; bo.n = 0; bo.max = 5000;
    ((HRESULT (WINAPI *)(void *, DWORD, DWORD *))M(m2, 20))(m2, 0, &fl); want("GetInputStatus: takes data", 1, 1, fl);
    wanth("ProcessInput", S_OK, ((HRESULT (WINAPI *)(void *, DWORD, void *, DWORD, __int64, __int64))M(m2, 21))(m2, 0, &bi, 1, 0, 0)); wanth("ProcessInput again", (HRESULT)0x80040204L, ((HRESULT (WINAPI *)(void *, DWORD, void *, DWORD, __int64, __int64))M(m2, 21))(m2, 0, &bi, 1, 0, 0));
    memset(&o, 0, sizeof o); o.buf = &bo; wanth("ProcessOutput, room for 5000 of 8192", S_OK, ((HRESULT (WINAPI *)(void *, DWORD, DWORD, OUTBUF *, DWORD *))M(m2, 22))(m2, 0, 1, &o, &st)); want("  bytes", 5000, 5000, bo.n); want("  there is more", 1, 1, (o.status & 0x1000000) != 0);
    bo.p = (BYTE *)b + 5000; bo.n = 0; bo.max = 3192; wanth("ProcessOutput, the rest", S_OK, ((HRESULT (WINAPI *)(void *, DWORD, DWORD, OUTBUF *, DWORD *))M(m2, 22))(m2, 0, 1, &o, &st)); want("  bytes", 3192, 3192, bo.n); want("  there is more", 0, 0, (o.status & 0x1000000) != 0); want("  the input buffer was given back", 1, 1, bi.ref);
    want("  the same as with Process", 0, 0, memcmp(b, r, sizeof r)); wanth("ProcessOutput without input", S_FALSE, ((HRESULT (WINAPI *)(void *, DWORD, DWORD, OUTBUF *, DWORD *))M(m2, 22))(m2, 0, 1, &o, &st));
    want("references of the second one", 0, 0, ((ULONG (WINAPI *)(void *))M(m2, 2))(m2)); ((ULONG (WINAPI *)(void *))M(ip, 2))(ip); ((ULONG (WINAPI *)(void *))M(fx, 2))(fx); want("references of the first one", 0, 0, ((ULONG (WINAPI *)(void *))M(mo, 2))(mo));
    fprintf(out, "%d wrong\n", g_bad); return 0;
}
int main(int argc, char **argv)
{
    typedef HRESULT (WINAPI *CRE)(LPCGUID, LPDIRECTSOUND8 *, LPUNKNOWN); typedef HRESULT (WINAPI *ENU)(LPDSENUMCALLBACKA, LPVOID);
    HMODULE m; CRE cre; ENU enu; HRESULT h; IDirectSoundBuffer *p = NULL, *a, *b, *c, *d; DSBUFFERDESC de; WAVEFORMATEX f; DSCAPS cp; DWORD x, y, i, fl = DSBCAPS_CTRLVOLUME | DSBCAPS_CTRLPAN | DSBCAPS_CTRLFREQUENCY | DSBCAPS_GLOBALFOCUS;
    LONG v; HWND w; void *q1, *q2; const char *dll = argc > 2 ? argv[2] : "REXDX.DLL";
    if (argc < 2 || !(out = fopen(argv[1], "w"))) return 1;
    m = LoadLibraryA(dll); if (!m) { fprintf(out, "%s: not loaded (%lu)\n", dll, GetLastError()); return 1; }
    if (argc > 3 && !lstrcmpiA(argv[3], "fx")) { i = effect(m); fclose(out); return (int)i; }
    cre = (CRE)GetProcAddress(m, "DirectSoundCreate8"); enu = (ENU)GetProcAddress(m, "DirectSoundEnumerateA");
    if (!cre || !enu) { fprintf(out, "%s: no DirectSound\n", dll); return 1; }
    say("DirectSoundEnumerate", enu(list, NULL));
    h = cre(NULL, &ds, NULL); say("DirectSoundCreate8", h); if (h != DS_OK) return 1;
    w = CreateWindowA("STATIC", "DSTEST", WS_POPUP, 0, 0, 10, 10, NULL, NULL, NULL, NULL);
    if (argc > 3) { say("SetCooperativeLevel(PRIORITY)", IDirectSound_SetCooperativeLevel(ds, w, DSSCL_PRIORITY)); space(); say("references: DirectSound", (HRESULT)IDirectSound_Release(ds)); fclose(out); return 0; }
    say("CreateSoundBuffer(NULL)", IDirectSound_CreateSoundBuffer(ds, NULL, &a, NULL));
    say("SetCooperativeLevel(no window)", IDirectSound_SetCooperativeLevel(ds, NULL, DSSCL_PRIORITY));
    say("SetCooperativeLevel(NORMAL)", IDirectSound_SetCooperativeLevel(ds, w, DSSCL_NORMAL));
    memset(&cp, 0, sizeof cp); cp.dwSize = sizeof cp; h = IDirectSound_GetCaps(ds, &cp); say("GetCaps", h); fprintf(out, "  flags %08lX\n", cp.dwFlags);
    memset(&de, 0, sizeof de); de.dwSize = sizeof de; de.dwFlags = DSBCAPS_PRIMARYBUFFER;
    say("primary buffer", IDirectSound_CreateSoundBuffer(ds, &de, &p, NULL));
    fmt(&f, 44100, 2, 16); say("SetFormat at NORMAL", IDirectSoundBuffer_SetFormat(p, &f));
    say("SetCooperativeLevel(PRIORITY)", IDirectSound_SetCooperativeLevel(ds, w, DSSCL_PRIORITY));
    say("SetFormat at PRIORITY", IDirectSoundBuffer_SetFormat(p, &f));
    memset(&f, 0, sizeof f); h = IDirectSoundBuffer_GetFormat(p, &f, sizeof f, &x); say("GetFormat", h); fprintf(out, "  %lu Hz, %d channels, %d bits, size %lu\n", f.nSamplesPerSec, (int)f.nChannels, (int)f.wBitsPerSample, x);
    say("Lock of the primary buffer", IDirectSoundBuffer_Lock(p, 0, 100, &q1, &x, &q2, &y, 0));

    a = make(22050, 1, 16, 22050 * 2 * 6 / 10, fl); if (!a) return 1;
    tone(a, 22050, 1, 16, 440, 0, 0.5);
    IDirectSoundBuffer_GetVolume(a, &v); fprintf(out, "  volume %ld", v); IDirectSoundBuffer_GetPan(a, &v); fprintf(out, " pan %ld", v); IDirectSoundBuffer_GetFrequency(a, &x); fprintf(out, " frequency %lu\n", x);
    say("SetVolume(1)", IDirectSoundBuffer_SetVolume(a, 1)); say("SetVolume(-10001)", IDirectSoundBuffer_SetVolume(a, -10001)); say("SetFrequency(99)", IDirectSoundBuffer_SetFrequency(a, 99));
    say("SetFormat of a secondary buffer", IDirectSoundBuffer_SetFormat(a, &f));
    h = IDirectSoundBuffer_Lock(a, 26000, 1000, &q1, &x, &q2, &y, 0); say("Lock across the end", h); fprintf(out, "  %lu + %lu bytes, second at the start: %d\n", x, y, (BYTE *)q2 == (BYTE *)q1 - 26000);
    say("Lock past the end", IDirectSoundBuffer_Lock(a, 26460, 10, &q1, &x, &q2, &y, 0));
    say("SetCurrentPosition past the end", IDirectSoundBuffer_SetCurrentPosition(a, 26460));

    play(a, "1: 440 Hz", 600);
    IDirectSoundBuffer_SetPan(a, DSBPAN_LEFT); play(a, "2: left", 600);
    IDirectSoundBuffer_SetPan(a, DSBPAN_RIGHT); play(a, "3: right", 600);
    IDirectSoundBuffer_SetPan(a, 0); IDirectSoundBuffer_SetVolume(a, -1200); play(a, "4: -12 dB", 600);
    IDirectSoundBuffer_SetVolume(a, 0); IDirectSoundBuffer_SetFrequency(a, 44100); play(a, "5: twice the frequency", 300);
    IDirectSoundBuffer_SetFrequency(a, DSBFREQUENCY_ORIGINAL);
    b = make(11025, 2, 8, 11025 * 2 * 6 / 10, fl); if (b) { tone(b, 11025, 2, 8, 500, 1000, 0.5); play(b, "6: 8 bit stereo", 600); }
    c = make(22050, 1, 16, 22050 / 20 * 2, fl & ~DSBCAPS_CTRLPAN);
    if (c) {
        DWORD t, last = 0, wraps = 0; tone(c, 22050, 1, 16, 1000, 0, 0.5);
        say("SetPan without the control", IDirectSoundBuffer_SetPan(c, 0));
        IDirectSoundBuffer_Play(c, 0, 0, DSBPLAY_LOOPING); t = GetTickCount();
        while (GetTickCount() - t < 600) { IDirectSoundBuffer_GetCurrentPosition(c, &x, &y); if (x < last) wraps++; last = x; Sleep(5); }
        IDirectSoundBuffer_GetStatus(c, &x); IDirectSoundBuffer_Stop(c); IDirectSoundBuffer_GetStatus(c, &y);
        fprintf(out, "7: loop: status %lX, after Stop %lX, the play cursor went round %lu times (10-12)\n", x, y, wraps); fflush(out);
        Sleep(300);
    }
    h = IDirectSound_DuplicateSoundBuffer(ds, a, &d); say("DuplicateSoundBuffer", h);
    if (h == DS_OK) {
        IDirectSoundBuffer_SetFrequency(d, 33075); IDirectSoundBuffer_SetCurrentPosition(a, 0);
        IDirectSoundBuffer_Play(d, 0, 0, 0); play(a, "8: with a duplicate at 3/2 the rate", 600); IDirectSoundBuffer_Release(d);
    }
    {   /* a stream */
        IDirectSoundBuffer *s; IDirectSoundNotify *n = NULL; DSBPOSITIONNOTIFY pn[5]; HANDLE ev[5]; DWORD part = 22050 * 60 / 1000 * 2, k, got = 0; double ph = 0; int left = 25; DWORD t = GetTickCount();
        s = make(22050, 1, 16, part * 4, fl | DSBCAPS_CTRLPOSITIONNOTIFY | DSBCAPS_GETCURRENTPOSITION2);
        h = s ? IDirectSoundBuffer_QueryInterface(s, &IID_IDirectSoundNotify, (void **)&n) : 1; say("IDirectSoundNotify", h);
        if (h == DS_OK) {
            for (i = 0; i < 5; i++) { ev[i] = CreateEventA(NULL, FALSE, FALSE, NULL); pn[i].hEventNotify = ev[i]; pn[i].dwOffset = i < 4 ? (i + 1) * part - 2 : DSBPN_OFFSETSTOP; }
            say("SetNotificationPositions", IDirectSoundNotify_SetNotificationPositions(n, 5, pn));
            for (k = 0; k < 4; k++) SetEvent(ev[k]);
            for (i = 0; left > 0; ) {
                DWORD r = got < 4 ? WAIT_OBJECT_0 + got : WaitForMultipleObjects(4, ev, FALSE, 1000);
                if (r > WAIT_OBJECT_0 + 3) { fprintf(out, "  no notification within a second\n"); break; }
                if (got < 4) ResetEvent(ev[r]);
                if (IDirectSoundBuffer_Lock(s, (r - WAIT_OBJECT_0) * part, part, &q1, &x, &q2, &y, 0) != DS_OK) break;
                for (k = 0; k < x / 2; k++) { double u = (double)i++ / (22050 * 1.5); ph += PI2 * (300 + 900 * u) / 22050; ((short *)q1)[k] = (short)(int)(sin(ph) * 16000); }
                IDirectSoundBuffer_Unlock(s, q1, x, q2, y); left--; got++;
                if (got == 4) IDirectSoundBuffer_Play(s, 0, 0, DSBPLAY_LOOPING);
            }
            for (k = 0; k < 4; k++) WaitForSingleObject(ev[(got + k) % 4], 200);      /* the filled rest is heard */
            IDirectSoundBuffer_Stop(s);
            fprintf(out, "9: stream: %lu parts in %lu ms (1500 + start), stop event %s\n", got, GetTickCount() - t, WaitForSingleObject(ev[4], 0) == WAIT_OBJECT_0 ? "came" : "did not come");
            IDirectSoundNotify_Release(n);
        }
        if (s) IDirectSoundBuffer_Release(s);
        Sleep(300);
    }
    /* what is not there says so */
    memset(&de, 0, sizeof de); de.dwSize = sizeof de; de.dwFlags = DSBCAPS_CTRL3D; de.dwBufferBytes = 1000; fmt(&f, 22050, 1, 16); de.lpwfxFormat = &f; d = NULL;
    h = IDirectSound_CreateSoundBuffer(ds, &de, &d, NULL); say("a 3D buffer", h); if (h == DS_OK) IDirectSoundBuffer_Release(d);
    f.wFormatTag = 85; de.dwFlags = 0; say("an MP3 buffer", IDirectSound_CreateSoundBuffer(ds, &de, &d, NULL));
    if (c) IDirectSoundBuffer_Release(c); if (b) IDirectSoundBuffer_Release(b);
    fprintf(out, "references left: buffer %lu", IDirectSoundBuffer_Release(a)); fprintf(out, ", primary %lu", IDirectSoundBuffer_Release(p)); fprintf(out, ", device %lu\n", IDirectSound_Release(ds));
    fprintf(out, "done\n"); fclose(out);
    return 0;
}
