/*
 * fxtest.c - FXTEST.EXE: DirectSound's effects, measured
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   FXTEST OUT.TXT [DLL]      DLL: REXDX.DLL (default), DSOUND.DLL, DSDMO.DLL
 *
 * Every class is made by DllGetClassObject and asked for its first settings
 * (as Microsoft describes them); then sounds go through it on the spot, and
 * what comes out is measured: where an echo stands and how loud it is, how
 * many decibels the equaliser gives to its frequency and to another one, what
 * the compressor leaves of a loud tone, how fast the reverb dies.  After that
 * the same through sound buffers: the answers of SetFX and GetObjectInPath
 * (those of Windows, known from Wine's tests), and a short beep with an echo,
 * for the recording: 440 Hz, 100 ms, then again 300 ms later as loud (half and half).
 */
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <mmsystem.h>
#include <dsound.h>

typedef __int64 T64;
typedef struct { GUID major, sub; BOOL fixed, temporal; ULONG sample; GUID form; void *unk; ULONG cb; BYTE *fmt; } MTYPE;
typedef struct { void *f[32]; } VT;
#define M(p, n) (((VT *)*(void **)(p))->f[n])
#define ASK(p, g, o) (((HRESULT (WINAPI *)(void *, const GUID *, void **))M(p, 0))(p, g, o))
#define LET(p) (((ULONG (WINAPI *)(void *))M(p, 2))(p))
#define ALL(p, v) (((HRESULT (WINAPI *)(void *, const void *))M(p, 3))(p, v))
#define GET(p, v) (((HRESULT (WINAPI *)(void *, void *))M(p, 4))(p, v))
#define RATE 44100
#define PI2 6.28318530717958648
static FILE *out; static int bad, good;
static void want(const char *what, double lo, double hi, double v) { int ok = v >= lo && v <= hi; if (ok) good++; else bad++; fprintf(out, "%-3s %-58s %.4f (%.4f to %.4f)\n", ok ? "ok" : "BAD", what, v, lo, hi); fflush(out); }
static void wanth(const char *what, HRESULT w, HRESULT h) { int ok = w == h; if (ok) good++; else bad++; fprintf(out, "%-3s %-58s %08lX (%08lX)\n", ok ? "ok" : "BAD", what, (unsigned long)h, (unsigned long)w); fflush(out); }
static const GUID i_fac = { 1, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }, i_mo = { 0xD8AD0F58, 0x5494, 0x4102, { 0x97, 0xC5, 0xEC, 0x79, 0x8E, 0x59, 0xBC, 0xF4 } },
    i_ip = { 0x651B9AD0, 0x0FC7, 0x4AA9, { 0x95, 0x38, 0xD8, 0x99, 0x31, 0x01, 0x07, 0x41 } }, g_all = { 0xAA114DE5, 0xC262, 0x4169, { 0xA1, 0xC8, 0x23, 0xD6, 0x98, 0xCC, 0x73, 0xB5 } }, g_nul = { 0, 0, 0, { 0 } },
    t_audio = { 0x73647561, 0, 0x10, { 0x80, 0, 0, 0xAA, 0, 0x38, 0x9B, 0x71 } }, t_pcm = { 1, 0, 0x10, { 0x80, 0, 0, 0xAA, 0, 0x38, 0x9B, 0x71 } }, t_wave = { 0x05589F81, 0xC356, 0x11CE, { 0xBF, 0x01, 0, 0xAA, 0, 0x55, 0x59, 0x5A } };
enum { GARGLE, CHORUS, FLANGER, ECHO, BENT, PRESS, EQ, ROOM, WAVES, NFX };
static const struct { const char *name; GUID cls, ii; int n, whole; float def[12]; } K[NFX] = {
    { "gargle",     { 0xDAFD8210, 0x5711, 0x4B91, { 0x9F, 0xE3, 0xF7, 0x5B, 0x7A, 0xE2, 0x79, 0xBF } }, { 0xD616F352, 0xD622, 0x11CE, { 0xAA, 0xC5, 0x00, 0x20, 0xAF, 0x0B, 0x99, 0xA3 } }, 2, 3, { 20, 0 } },
    { "chorus",     { 0xEFE6629C, 0x81F7, 0x4281, { 0xBD, 0x91, 0xC9, 0xD6, 0x04, 0xA9, 0x5A, 0xF6 } }, { 0x880842E3, 0x145F, 0x43E6, { 0xA9, 0x34, 0xA7, 0x18, 0x06, 0xE5, 0x05, 0x47 } }, 7, 0x50, { 50, 10, 25, 1.1f, 1, 16, 3 } },
    { "flanger",    { 0xEFCA3D92, 0xDFD8, 0x4672, { 0xA6, 0x03, 0x74, 0x20, 0x89, 0x4B, 0xAD, 0x98 } }, { 0x903E9878, 0x2C92, 0x4072, { 0x9B, 0x2C, 0xEA, 0x68, 0xF5, 0x39, 0x67, 0x83 } }, 7, 0x50, { 50, 100, -50, 0.25f, 1, 2, 2 } },
    { "echo",       { 0xEF3E932C, 0xD40B, 0x4F51, { 0x8C, 0xCF, 0x3F, 0x98, 0xF1, 0xB2, 0x9D, 0x5D } }, { 0x8BD28EDF, 0x50DB, 0x4E92, { 0xA2, 0xBD, 0x44, 0x54, 0x88, 0xD1, 0xED, 0x42 } }, 5, 0x10, { 50, 50, 500, 500, 0 } },
    { "distortion", { 0xEF114C90, 0xCD1D, 0x484E, { 0x96, 0xE5, 0x09, 0xCF, 0xAF, 0x91, 0x2A, 0x21 } }, { 0x8ECF4326, 0x455F, 0x4D8B, { 0xBD, 0xA9, 0x8D, 0x5D, 0x3E, 0x9E, 0x3E, 0x0B } }, 5, 0, { -18, 15, 2400, 2400, 8000 } },
    { "compressor", { 0xEF011F79, 0x4000, 0x406D, { 0x87, 0xAF, 0xBF, 0xFB, 0x3F, 0xC3, 0x9D, 0x57 } }, { 0x4BBD1154, 0x62F6, 0x4E2C, { 0xA1, 0x5C, 0xD3, 0xB6, 0xC4, 0x17, 0xF7, 0xA0 } }, 6, 0, { 0, 10, 200, -20, 3, 4 } },
    { "equaliser",  { 0x120CED89, 0x3BF4, 0x4173, { 0xA1, 0x32, 0x3C, 0xB4, 0x06, 0xCF, 0x32, 0x31 } }, { 0xC03CA9FE, 0xFE90, 0x4204, { 0x80, 0x78, 0x82, 0x33, 0x4C, 0xD1, 0x77, 0xDA } }, 3, 0, { 8000, 12, 0 } },
    { "I3DL2",      { 0xEF985E71, 0xD5C7, 0x42D4, { 0xBA, 0x4D, 0x2D, 0x07, 0x3E, 0x2E, 0x96, 0xF4 } }, { 0x4B166A6A, 0x0D66, 0x43F3, { 0x80, 0xE3, 0xEE, 0x62, 0x80, 0xDE, 0xE1, 0xA4 } }, 12, 0xA3, { -1000, -100, 0, 1.49f, 0.83f, -2602, 0.007f, 200, 0.011f, 100, 100, 5000 } },
    { "Waves",      { 0x87FC0268, 0x9A55, 0x4360, { 0x95, 0xAA, 0x00, 0x4A, 0x1D, 0x9D, 0xE2, 0x6C } }, { 0x46858C3A, 0x0DC6, 0x45E3, { 0xB7, 0x60, 0xD4, 0xEE, 0xF1, 0x6C, 0xB3, 0x25 } }, 4, 0, { 0, 0, 1000, 0.001f } } };
typedef union { float f; LONG l; } NUM;

static short s[RATE * 2 * 2];                                        /* two seconds, two channels */
static void *g_mo, *g_ip, *g_fx;
static int make(HMODULE m, int k)
{
    HRESULT (WINAPI *gc)(const GUID *, const GUID *, void **) = (void *)GetProcAddress(m, "DllGetClassObject"); void *c = NULL; HRESULT h; MTYPE t; WAVEFORMATEX w;
    g_mo = g_ip = g_fx = NULL;
    h = gc ? gc(&K[k].cls, &i_fac, &c) : E_FAIL; if (h == S_OK) { h = ((HRESULT (WINAPI *)(void *, void *, const GUID *, void **))M(c, 3))(c, NULL, &i_mo, &g_mo); LET(c); }
    if (h != S_OK) { wanth(K[k].name, S_OK, h); return 0; }
    memset(&w, 0, sizeof w); w.wFormatTag = 1; w.nChannels = 2; w.nSamplesPerSec = RATE; w.wBitsPerSample = 16; w.nBlockAlign = 4; w.nAvgBytesPerSec = RATE * 4;
    memset(&t, 0, sizeof t); t.major = t_audio; t.sub = t_pcm; t.fixed = TRUE; t.sample = 4; t.form = t_wave; t.cb = sizeof w; t.fmt = (BYTE *)&w;
    if (ASK(g_mo, &i_ip, &g_ip) != S_OK || ASK(g_mo, &K[k].ii, &g_fx) != S_OK) { wanth(K[k].name, S_OK, E_NOINTERFACE); return 0; }
    h = ((HRESULT (WINAPI *)(void *, DWORD, const MTYPE *, DWORD))M(g_mo, 8))(g_mo, 0, &t, 0); if (h == S_OK) h = ((HRESULT (WINAPI *)(void *, DWORD, const MTYPE *, DWORD))M(g_mo, 9))(g_mo, 0, &t, 0);
    if (h != S_OK) { wanth("  its format", S_OK, h); return 0; }
    return 1;
}
static void done(void) { LET(g_fx); LET(g_ip); want("  references left", 0, 0, LET(g_mo)); }
/* settings: whole numbers where K says so */
static HRESULT set(int k, const double *v) { NUM n[12]; int i; for (i = 0; i < K[k].n; i++) if (K[k].whole >> i & 1) n[i].l = (LONG)v[i]; else n[i].f = (float)v[i]; return ALL(g_fx, n); }
static void run(void) { DWORD i, k; for (i = 0; i < sizeof s; i += k) { k = 4 * 1013; if (k > sizeof s - i) k = sizeof s - i; ((HRESULT (WINAPI *)(void *, ULONG, BYTE *, T64, DWORD))M(g_ip, 3))(g_ip, k, (BYTE *)s + i, 0, 0); } }
static void click(void) { memset(s, 0, sizeof s); s[0] = s[1] = 16000; }
static void tone(double hz, double a) { int i; for (i = 0; i < RATE * 2; i++) s[2 * i] = s[2 * i + 1] = (short)(int)floor(a * 32767 * sin(PI2 * hz * i / RATE) + 0.5); }
/* the loudness of one frequency from second a on, 0.5 s long: its amplitude */
static double part(int c, double hz, double a) { double x = 0, y = 0; int i, i0 = (int)(a * RATE), n = RATE / 2; for (i = i0; i < i0 + n; i++) { x += s[2 * i + c] * cos(PI2 * hz * i / RATE); y += s[2 * i + c] * sin(PI2 * hz * i / RATE); } return sqrt(x * x + y * y) * 2 / n / 32767; }
static double power(double a, double b) { double e = 0; int i, i0 = (int)(a * RATE), i1 = (int)(b * RATE); for (i = i0; i < i1; i++) e += (double)s[2 * i] * s[2 * i]; return e / (i1 - i0); }
static void first(int k)
{
    NUM n[12]; int i, w = 0; memset(n, 0xCC, sizeof n);
    fprintf(out, "-- %s\n", K[k].name); wanth("GetAllParameters", S_OK, GET(g_fx, n));
    for (i = 0; i < K[k].n; i++) if (K[k].whole >> i & 1 ? n[i].l != (LONG)K[k].def[i] : n[i].f != K[k].def[i]) { fprintf(out, "    setting %d\n", i); w++; }
    want("  settings that differ from the described first ones", 0, 0, w);
    n[0].l = 0x7F000000; wanth("  a setting out of range", E_INVALIDARG, ALL(g_fx, n));
}
static void effects(HMODULE m)
{
    double a, b; int i, k;
    if (make(m, GARGLE)) {
        static const double sq[2] = { 10, 1 }, tr[2] = { 10, 0 };
        first(GARGLE); set(GARGLE, sq); tone(1000, 0.5); run(); want("  square: half of the power is left", 0.48, 0.52, power(0, 1) / (0.125 * 32767 * 32767)); want("  square: quiet from 0.06 to 0.09 s", 0, 0.001, power(0.06, 0.09));
        set(GARGLE, tr); tone(1000, 0.5); run(); want("  triangle: a third of the power is left", 0.32, 0.35, power(0, 1) / (0.125 * 32767 * 32767)); done();
    }
    for (k = CHORUS; k <= FLANGER; k++) if (make(m, k)) {
        static const double fixed[7] = { 100, 0, 50, 1, 1, 3, 2 }, move[7] = { 100, 50, 0, 2, 0, 4, 4 };
        first(k); set(k, fixed); click(); run(); want("  3 ms without depth: the click, 132 frames later", 15000 * 0.65, 16001, s[2 * 132]); want("  and half of it after twice the time", 7000 * 0.45, 8001, s[2 * 264] > s[2 * 265] ? s[2 * 264] : s[2 * 265]);
        want("  nothing where it was", 0, 0, abs(s[0]));
        set(k, move); tone(1000, 0.5); run(); a = part(0, 1000, 0.5); want("  a moving delay takes the tone apart (1000 Hz left over)", 0, 0.45, a); want("  but no loudness", 0.95, 1.05, power(0.5, 1.5) / (0.125 * 32767 * 32767)); done();
    }
    if (make(m, ECHO)) {
        static const double e[5] = { 100, 50, 100, 200, 0 }, swap[5] = { 50, 50, 100, 300, 1 };
        first(ECHO); set(ECHO, e); click(); run(); want("  left after 100 ms", 15990, 16001, s[2 * 4410]); want("  left after 200 ms, half", 7990, 8001, s[2 * 8820]); want("  left after 300 ms, a quarter", 3990, 4001, s[2 * 13230]); want("  right after 200 ms", 15990, 16001, s[2 * 8820 + 1]); want("  right after 100 ms", 0, 0, s[2 * 4410 + 1]);
        set(ECHO, swap); memset(s, 0, sizeof s); run(); run(); memset(s, 0, sizeof s); s[0] = 16000; run();
        want("  half dry", 7990, 8001, s[0]); want("  sides change: the second echo of the left is on the right", 3990, 4001, s[2 * 17640 + 1]); want("  and not on the left", 0, 3, abs(s[2 * 8820])); done();
    }
    if (make(m, BENT)) {
        static const double e[5] = { -6, 100, 1500, 8000, 8000 }, z[5] = { 0, 0, 1000, 2000, 8000 };
        first(BENT); set(BENT, z); tone(1000, 0.25); run(); want("  no edge: 1000 Hz at its centre passes", 0.24, 0.26, part(0, 1000, 0.5)); want("  and stays clean at 3000 Hz", 0, 0.002, part(0, 3000, 0.5));
        set(BENT, e); tone(500, 0.25); run(); a = part(0, 500, 0.5); b = part(0, 1500, 0.5); want("  edge 100: 500 Hz becomes square, a third at 1500 Hz", 0.3, 0.5, b / a); done();
    }
    if (make(m, PRESS)) {
        static const double e[6] = { 0, 1, 3000, -20, 4, 0 }, u[6] = { 6, 1, 3000, -20, 4, 4 };
        first(PRESS); set(PRESS, e); tone(1000, 1.0); run(); want("  0 dB in, threshold -20, 4 to 1: -15 dB out", -15.3, -14.7, 20 * log10(part(0, 1000, 1.4)));
        memset(s, 0, sizeof s); for (i = 0; i < 12; i++) run();
        set(PRESS, u); tone(1000, 0.05); run(); want("  -26 dB in: 6 dB louder, nothing else", -20.3, -19.8, 20 * log10(part(0, 1000, 1.4))); done();
    }
    if (make(m, EQ)) {
        static const double e[3] = { 1000, 12, 12 }, l[3] = { 1000, 12, -15 };
        first(EQ); set(EQ, e); tone(1000, 0.1); run(); want("  1000 Hz + 12 dB", 11.8, 12.2, 20 * log10(part(0, 1000, 1) / 0.1)); tone(707.1, 0.1); run(); want("  half an octave below: about half of it", 5, 7.5, 20 * log10(part(0, 707.1, 1) / 0.1)); tone(100, 0.1); run(); want("  100 Hz stays", -0.2, 0.3, 20 * log10(part(0, 100, 1) / 0.1));
        set(EQ, l); tone(1000, 0.5); run(); want("  1000 Hz - 15 dB", -15.2, -14.8, 20 * log10(part(1, 1000, 1) / 0.5)); done();
    }
    if (make(m, ROOM)) { first(ROOM); done(); }
    if (make(m, WAVES)) {
        static const double e[4] = { -6, -3, 1000, 0.9 };
        first(WAVES); set(WAVES, e); click(); run(); want("  the click itself, 6 dB less", 7990, 8080, s[0]); want("  dies by 60 dB in a second", -28, -20, 10 * log10(power(0.55, 0.65) / power(0.15, 0.25))); done();
    }
}

static void buffers(HMODULE m)
{
    HRESULT (WINAPI *cre)(LPCGUID, LPDIRECTSOUND8 *, LPUNKNOWN) = (void *)GetProcAddress(m, "DirectSoundCreate8"); IDirectSound8 *ds = NULL; IDirectSoundBuffer *b = NULL; IDirectSoundBuffer8 *q = NULL;
    DSBUFFERDESC d; WAVEFORMATEX w; DSEFFECTDESC e[2]; DWORD r[2], n, k, i; void *p, *o; HWND wnd; HRESULT h; NUM v[5];
    fprintf(out, "-- sound buffers\n"); if (!cre) return;
    h = cre(NULL, &ds, NULL); wanth("DirectSoundCreate8", DS_OK, h); if (h != DS_OK) return;
    wnd = CreateWindowA("STATIC", "FXTEST", WS_POPUP, 0, 0, 10, 10, NULL, NULL, NULL, NULL); IDirectSound8_SetCooperativeLevel(ds, wnd, DSSCL_PRIORITY);
    memset(&w, 0, sizeof w); w.wFormatTag = 1; w.nChannels = 1; w.nSamplesPerSec = 22050; w.wBitsPerSample = 16; w.nBlockAlign = 2; w.nAvgBytesPerSec = 44100;
    memset(&d, 0, sizeof d); d.dwSize = sizeof d; d.dwFlags = DSBCAPS_PRIMARYBUFFER | DSBCAPS_CTRLFX; wanth("a primary buffer with effects", E_INVALIDARG, IDirectSound8_CreateSoundBuffer(ds, &d, &b, NULL));
    d.dwFlags = DSBCAPS_GLOBALFOCUS; d.dwBufferBytes = 44100; d.lpwfxFormat = &w; memset(e, 0, sizeof e); e[0].dwSize = e[1].dwSize = sizeof e[0]; e[0].guidDSFXClass = K[EQ].cls;
    if (IDirectSound8_CreateSoundBuffer(ds, &d, &b, NULL) == DS_OK && IDirectSoundBuffer_QueryInterface(b, &IID_IDirectSoundBuffer8, (void **)&q) == S_OK) { wanth("SetFX without DSBCAPS_CTRLFX", DSERR_CONTROLUNAVAIL, IDirectSoundBuffer8_SetFX(q, 1, e, r)); IDirectSoundBuffer8_Release(q); IDirectSoundBuffer_Release(b); }
    d.dwFlags |= DSBCAPS_CTRLFX; h = IDirectSound8_CreateSoundBuffer(ds, &d, &b, NULL); wanth("a buffer with DSBCAPS_CTRLFX", DS_OK, h); if (h != DS_OK || IDirectSoundBuffer_QueryInterface(b, &IID_IDirectSoundBuffer8, (void **)&q) != S_OK) return;
    wanth("SetFX(1, NULL)", E_INVALIDARG, IDirectSoundBuffer8_SetFX(q, 1, NULL, NULL)); wanth("SetFX(0, e)", E_INVALIDARG, IDirectSoundBuffer8_SetFX(q, 0, e, NULL)); wanth("SetFX(0, NULL, r)", E_INVALIDARG, IDirectSoundBuffer8_SetFX(q, 0, NULL, r));
    r[0] = 9; wanth("SetFX(equaliser)", DS_OK, IDirectSoundBuffer8_SetFX(q, 1, e, r)); want("  its result", DSFXR_LOCSOFTWARE, DSFXR_LOCSOFTWARE, r[0]);
    IDirectSoundBuffer8_Lock(q, 0, 0, &p, &n, NULL, NULL, DSBLOCK_ENTIREBUFFER); r[0] = 9; wanth("SetFX while locked", DSERR_INVALIDCALL, IDirectSoundBuffer8_SetFX(q, 1, e, r)); want("  the result is not touched", 9, 9, r[0]);
    memset(p, 0, n); IDirectSoundBuffer8_Unlock(q, p, n, NULL, 0);
    IDirectSoundBuffer8_Play(q, 0, 0, DSBPLAY_LOOPING); wanth("SetFX while it plays", DSERR_INVALIDCALL, IDirectSoundBuffer8_SetFX(q, 1, e, r)); IDirectSoundBuffer8_Stop(q);
    e[1].guidDSFXClass = g_nul; r[0] = r[1] = 9; wanth("SetFX(equaliser, nothing)", REGDB_E_CLASSNOTREG, IDirectSoundBuffer8_SetFX(q, 2, e, r)); want("  the first: present", DSFXR_PRESENT, DSFXR_PRESENT, r[0]); want("  the second: unknown", DSFXR_UNKNOWN, DSFXR_UNKNOWN, r[1]);
    wanth("  and none is there", DSERR_OBJECTNOTFOUND, IDirectSoundBuffer8_GetObjectInPath(q, &g_all, 0, &i_mo, &o));
    e[1].guidDSFXClass = K[ECHO].cls; wanth("SetFX(equaliser, echo)", DS_OK, IDirectSoundBuffer8_SetFX(q, 2, e, r));
    wanth("GetObjectInPath(NULL)", E_INVALIDARG, IDirectSoundBuffer8_GetObjectInPath(q, &g_all, 0, &i_mo, NULL)); wanth("GetObjectInPath(no class)", DSERR_OBJECTNOTFOUND, IDirectSoundBuffer8_GetObjectInPath(q, &g_nul, 0, &i_mo, &o));
    wanth("  the first is no echo", E_NOINTERFACE, IDirectSoundBuffer8_GetObjectInPath(q, &g_all, 0, &K[ECHO].ii, &o)); wanth("  the second is", S_OK, h = IDirectSoundBuffer8_GetObjectInPath(q, &g_all, 1, &K[ECHO].ii, &o));
    if (h == S_OK) {
        v[0].f = 50; v[1].f = 0; v[2].f = v[3].f = 300; v[4].l = 0; wanth("  its settings", S_OK, ALL(o, v)); LET(o);
        IDirectSoundBuffer8_Lock(q, 0, 0, &p, &n, NULL, NULL, DSBLOCK_ENTIREBUFFER); memset(p, 0, n); for (i = 0; i < 2205; i++) ((short *)p)[i] = (short)(int)(16000 * sin(PI2 * 440 * i / 22050)); IDirectSoundBuffer8_Unlock(q, p, n, NULL, 0);
        IDirectSoundBuffer8_SetCurrentPosition(q, 0); k = GetTickCount(); wanth("Play: 440 Hz, 100 ms, and its echo 300 ms later", DS_OK, IDirectSoundBuffer8_Play(q, 0, 0, 0));
        do { Sleep(20); IDirectSoundBuffer8_GetStatus(q, &i); } while ((i & DSBSTATUS_PLAYING) && GetTickCount() - k < 20000);
        want("  a second of sound, ms", 900, 4000, GetTickCount() - k); Sleep(300);
    }
    wanth("SetFX(0)", DS_OK, IDirectSoundBuffer8_SetFX(q, 0, NULL, NULL)); wanth("  none is there", DSERR_OBJECTNOTFOUND, IDirectSoundBuffer8_GetObjectInPath(q, &g_all, 0, &i_mo, &o));
    IDirectSoundBuffer8_Release(q); want("references left: buffer", 0, 0, IDirectSoundBuffer_Release(b)); want("references left: device", 0, 0, IDirectSound8_Release(ds));
}
int main(int argc, char **argv)
{
    HMODULE m; const char *dll = argc > 2 ? argv[2] : "REXDX.DLL";
    if (argc < 2 || !(out = fopen(argv[1], "w"))) return 1;
    m = LoadLibraryA(dll); if (!m) { fprintf(out, "%s: not loaded (%lu)\n", dll, GetLastError()); return 1; }
    if (GetProcAddress(m, "DllGetClassObject")) effects(m);
    buffers(m);
    fprintf(out, "%d checks, %d wrong\n", good + bad, bad); fclose(out);
    return bad != 0;
}
