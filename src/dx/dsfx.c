/*
 * dsfx.c - RetroExtender DirectX: DirectSound's effects as media objects
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * DirectX 8 and 9 come with a set of sound effects as COM classes (DSDMO.DLL).
 * RenderWare's sound library makes the I3DL2 reverb by itself and sends all it
 * mixes through it (ProcessInput / ProcessOutput, or Process on the spot); it
 * does not look whether the class was there (measured: the demo of Asterix &
 * Obelix XXL 2 stops at a NULL pointer without it).  GameMaker makes all its
 * buffers with DSBCAPS_CTRLFX and says "no sound device" when that is refused
 * (measured: the demo of Undertale); dsound.c sends such a buffer's sound
 * through the effects of SetFX.
 *
 * The reverbs: the sound of both channels goes through a low-pass (what the
 * walls swallow of the heights) into a delay line.  Four taps of it are the
 * first reflections; the late part comes from four comb filters for each side
 * - each with its own low-pass, so that the heights fade as fast as asked -
 * and two all-pass filters behind them (Schroeder's and Moorer's structure).
 * The dry sound stays as it is.  Whole numbers only: 16 bits plus three.
 * Waves' reverb is the same room with its four settings.
 *
 * The others work in floating point, frame by frame: gargle (the loudness goes
 * up and down), chorus and flanger (a delay that a slow oscillator moves, with
 * feedback), echo, distortion (low-pass, a bent curve, band-pass), compressor
 * (looks ahead by its predelay) and the parametric equaliser.  Ranges and
 * first settings are those of dsound.h and Microsoft's description.  Not here:
 * IMediaParams (curves over time), and said so.
 */
#include "rexdx.h"
#include <math.h>
#include <objbase.h>
#include <mmsystem.h>
#include "rexlegacy.h"

typedef __int64 TIME64;
typedef struct { LONG room, roomhf; float roll, decay, hfratio; LONG refl; float refldelay; LONG rev; float revdelay, diffusion, density, hfref; } I3D;      /* DSFXI3DL2Reverb */
typedef struct { GUID major, sub; BOOL fixed, temporal; ULONG sample; GUID form; void *unk; ULONG cb; BYTE *fmt; } MTYPE;                                   /* DMO_MEDIA_TYPE */
typedef struct { void *buf; DWORD status; TIME64 t, len; } OUTBUF;                                                                                            /* DMO_OUTPUT_DATA_BUFFER */
typedef struct { void *q, *a; ULONG (WINAPI *Release)(void *); HRESULT (WINAPI *SetLength)(void *, DWORD); HRESULT (WINAPI *GetMaxLength)(void *, DWORD *); HRESULT (WINAPI *GetBufferAndLength)(void *, BYTE **, DWORD *); } MBUF;
#define MB(b) (*(MBUF **)(b))
#define MB_ADDREF(b) (((ULONG (WINAPI *)(void *))MB(b)->a)(b))
#define NOT_ACCEPTED ((HRESULT)0x80040205L)       /* DMO_E_... */
#define NO_STREAM    ((HRESULT)0x80040201L)
#define NOT_SET      ((HRESULT)0x80040203L)
#define NOT_NOW      ((HRESULT)0x80040204L)
#define NO_MORE      ((HRESULT)0x80040206L)
static const GUID mt_audio = { 0x73647561, 0, 0x10, { 0x80, 0, 0, 0xAA, 0, 0x38, 0x9B, 0x71 } }, mt_pcm = { 1, 0, 0x10, { 0x80, 0, 0, 0xAA, 0, 0x38, 0x9B, 0x71 } }, mt_float = { 3, 0, 0x10, { 0x80, 0, 0, 0xAA, 0, 0x38, 0x9B, 0x71 } },
    mt_wave = { 0x05589F81, 0xC356, 0x11CE, { 0xBF, 0x01, 0, 0xAA, 0, 0x55, 0x59, 0x5A } },
    ii_mo = { 0xD8AD0F58, 0x5494, 0x4102, { 0x97, 0xC5, 0xEC, 0x79, 0x8E, 0x59, 0xBC, 0xF4 } }, ii_inplace = { 0x651B9AD0, 0x0FC7, 0x4AA9, { 0x95, 0x38, 0xD8, 0x99, 0x31, 0x01, 0x07, 0x41 } };

/* the settings of the other effects: name, range, first value */
typedef union { float f; LONG l; } NUM;
typedef struct { GUID cls, ii; int n, whole; float r[7][3]; } KIND;     /* whole: bit k: setting k is a whole number */
enum { K_ROOM, K_GARGLE, K_CHORUS, K_FLANGER, K_ECHO, K_BENT, K_PRESS, K_EQ, K_WAVES, KINDS };
static const KIND kinds[KINDS] = {
    { { 0xEF985E71, 0xD5C7, 0x42D4, { 0xBA, 0x4D, 0x2D, 0x07, 0x3E, 0x2E, 0x96, 0xF4 } }, { 0x4B166A6A, 0x0D66, 0x43F3, { 0x80, 0xE3, 0xEE, 0x62, 0x80, 0xDE, 0xE1, 0xA4 } }, 0, 0, { { 0, 0, 0 } } },
    { { 0xDAFD8210, 0x5711, 0x4B91, { 0x9F, 0xE3, 0xF7, 0x5B, 0x7A, 0xE2, 0x79, 0xBF } }, { 0xD616F352, 0xD622, 0x11CE, { 0xAA, 0xC5, 0x00, 0x20, 0xAF, 0x0B, 0x99, 0xA3 } }, 2, 3, { { 1, 1000, 20 }, { 0, 1, 0 } } },
    { { 0xEFE6629C, 0x81F7, 0x4281, { 0xBD, 0x91, 0xC9, 0xD6, 0x04, 0xA9, 0x5A, 0xF6 } }, { 0x880842E3, 0x145F, 0x43E6, { 0xA9, 0x34, 0xA7, 0x18, 0x06, 0xE5, 0x05, 0x47 } }, 7, 0x50,
        { { 0, 100, 50 }, { 0, 100, 10 }, { -99, 99, 25 }, { 0, 10, 1.1f }, { 0, 1, 1 }, { 0, 20, 16 }, { 0, 4, 3 } } },
    { { 0xEFCA3D92, 0xDFD8, 0x4672, { 0xA6, 0x03, 0x74, 0x20, 0x89, 0x4B, 0xAD, 0x98 } }, { 0x903E9878, 0x2C92, 0x4072, { 0x9B, 0x2C, 0xEA, 0x68, 0xF5, 0x39, 0x67, 0x83 } }, 7, 0x50,
        { { 0, 100, 50 }, { 0, 100, 100 }, { -99, 99, -50 }, { 0, 10, 0.25f }, { 0, 1, 1 }, { 0, 4, 2 }, { 0, 4, 2 } } },
    { { 0xEF3E932C, 0xD40B, 0x4F51, { 0x8C, 0xCF, 0x3F, 0x98, 0xF1, 0xB2, 0x9D, 0x5D } }, { 0x8BD28EDF, 0x50DB, 0x4E92, { 0xA2, 0xBD, 0x44, 0x54, 0x88, 0xD1, 0xED, 0x42 } }, 5, 0x10,
        { { 0, 100, 50 }, { 0, 100, 50 }, { 1, 2000, 500 }, { 1, 2000, 500 }, { 0, 1, 0 } } },
    { { 0xEF114C90, 0xCD1D, 0x484E, { 0x96, 0xE5, 0x09, 0xCF, 0xAF, 0x91, 0x2A, 0x21 } }, { 0x8ECF4326, 0x455F, 0x4D8B, { 0xBD, 0xA9, 0x8D, 0x5D, 0x3E, 0x9E, 0x3E, 0x0B } }, 5, 0,
        { { -60, 0, -18 }, { 0, 100, 15 }, { 100, 8000, 2400 }, { 100, 8000, 2400 }, { 100, 8000, 8000 } } },
    { { 0xEF011F79, 0x4000, 0x406D, { 0x87, 0xAF, 0xBF, 0xFB, 0x3F, 0xC3, 0x9D, 0x57 } }, { 0x4BBD1154, 0x62F6, 0x4E2C, { 0xA1, 0x5C, 0xD3, 0xB6, 0xC4, 0x17, 0xF7, 0xA0 } }, 6, 0,
        { { -60, 60, 0 }, { 0.01f, 500, 10 }, { 50, 3000, 200 }, { -60, 0, -20 }, { 1, 100, 3 }, { 0, 4, 4 } } },
    { { 0x120CED89, 0x3BF4, 0x4173, { 0xA1, 0x32, 0x3C, 0xB4, 0x06, 0xCF, 0x32, 0x31 } }, { 0xC03CA9FE, 0xFE90, 0x4204, { 0x80, 0x78, 0x82, 0x33, 0x4C, 0xD1, 0x77, 0xDA } }, 3, 0,
        { { 80, 16000, 8000 }, { 1, 36, 12 }, { -15, 15, 0 } } },
    { { 0x87FC0268, 0x9A55, 0x4360, { 0x95, 0xAA, 0x00, 0x4A, 0x1D, 0x9D, 0xE2, 0x6C } }, { 0x46858C3A, 0x0DC6, 0x45E3, { 0xB7, 0x60, 0xD4, 0xEE, 0xF1, 0x6C, 0xB3, 0x25 } }, 4, 0,
        { { -96, 0, 0 }, { -96, 0, 0 }, { 0.001f, 3000, 1000 }, { 0.001f, 0.999f, 0.001f } } } };

#define COMBS 4
typedef struct { double b0, b1, b2, a1, a2, z[2][2]; } FILT;         /* two poles, two zeros; what it remembers for each channel */
typedef struct { int *b, n, i, lp, g, d, in; } LINE;                 /* length, place, low-pass; feedback, damping, level of what goes in (1.0 = 65536) */
typedef struct FX FX;
typedef struct { const void *vt; FX *o; } FACE;
struct FX {
    FACE f[3]; long ref; CRITICAL_SECTION cs; I3D p; DWORD preset; LONG quality; WAVEFORMATEX w; int have;
    void *in; DWORD at;                                              /* the buffer that waits, and how far it has been read */
    int *mem, *echo; DWORD mask, pos; LINE c[2][COMBS], a[2][2]; int lp, dlp, tap[4], ke, late, kl, on, dry;
    int kind; NUM q[7]; float *dl[2]; DWORD dm, dp; double u[8], ph, env, gain; FILT fl, fb;      /* the others: settings, delay lines, numbers made of the settings, oscillator, loudness, filters */
};
#define FXO(me) (((FACE *)(me))->o)
static void in(FX *x) { EnterCriticalSection(&x->cs); }
static HRESULT out(FX *x, HRESULT h) { LeaveCriticalSection(&x->cs); return h; }

#ifdef __WATCOMC__
int mulk(int a, int k);                                              /* a * k / 65536 */
#pragma aux mulk = "imul edx" "shrd eax,edx,16" parm [eax] [edx] value [eax] modify exact [eax edx];
#else
static int mulk(int a, int k) { return (int)(((__int64)a * k) >> 16); }
#endif
static int fix(double v) { return rx_f2i(v * 65536.0); }
static double level(LONG mb) { return mb <= -10000 ? 0 : pow(10.0, mb / 2000.0); }           /* hundredths of a decibel */
/* a one-pole low-pass that lets g (0..1) of frequency f through: its feedback */
static double damp(double g, double f, double rate)
{
    double c, a, b;
    if (g >= 0.999 || f >= rate / 2) return 0;
    if (g < 0.001) g = 0.001;
    c = cos(6.28318530718 * f / rate); a = 1 - g * g * c; b = 1 - g * g;
    a = (a - sqrt(a * a - b * b)) / b; return a < 0 ? 0 : a > 0.99 ? 0.99 : a;
}
/* the coefficients for the present settings */
static void tune2(FX *x);
static void tune(FX *x)
{
    I3D *p = &x->p; double r = x->w.nSamplesPerSec, late, early, g, h; int c, i; static const int e[4] = { 0, 53, 97, 149 };      /* (tenths of a millisecond) */
    if (x->kind != K_ROOM && x->kind != K_WAVES) { tune2(x); return; }
    x->dry = 65536;
    if (x->kind == K_WAVES) {
        x->dry = fix(pow(10.0, x->q[0].f / 20)); p->room = p->roomhf = 0; p->roll = 0; p->refl = -10000; p->refldelay = 0.007f; p->revdelay = 0.011f; p->diffusion = p->density = 100; p->hfref = 5000;
        p->rev = (LONG)(x->q[1].f * 100); p->decay = x->q[2].f < 10 ? 0.01f : x->q[2].f / 1000; p->hfratio = x->q[3].f < 0.05f ? 0.05f : x->q[3].f;
    }
    late = level(p->room) * level(p->rev); early = level(p->room) * level(p->refl);
    x->on = late > 0 || early > 0; x->dlp = fix(1 - damp(level(p->roomhf), p->hfref, r));
    for (i = 0; i < 4; i++) x->tap[i] = (int)(p->refldelay * r + e[i] * r / 10000) + 1;
    x->ke = fix(early * 0.7071); x->late = (int)((p->refldelay + p->revdelay) * r) + 1; x->kl = fix(late);
    for (c = 0; c < 2; c++) {
        for (i = 0; i < COMBS; i++) {
            LINE *l = &x->c[c][i];
            g = pow(10.0, -3.0 * l->n / (r * p->decay)); h = pow(10.0, -3.0 * l->n / (r * p->decay * p->hfratio));
            l->g = fix(g); l->d = fix(damp(h / g, p->hfref, r)); l->in = fix(sqrt((1 - g * g) / COMBS));      /* the same loudness whatever the decay */
        }
        for (i = 0; i < 2; i++) x->a[c][i].g = fix(0.6 * p->diffusion / 100);
    }
}
static void still(FX *x)                                             /* nothing sounds any more */
{
    int c, i;
    for (c = 0; c < 2; c++) if (x->dl[c]) memset(x->dl[c], 0, (x->dm + 1) * sizeof(float));
    memset(x->fl.z, 0, sizeof x->fl.z); memset(x->fb.z, 0, sizeof x->fb.z); x->ph = x->env = 0; x->gain = 1;
    if (x->echo) memset(x->echo, 0, (x->mask + 1) * sizeof(int));
    for (c = 0; c < 2; c++) { for (i = 0; i < COMBS; i++) { if (x->c[c][i].b) memset(x->c[c][i].b, 0, x->c[c][i].n * sizeof(int)); x->c[c][i].lp = 0; } for (i = 0; i < 2; i++) if (x->a[c][i].b) memset(x->a[c][i].b, 0, x->a[c][i].n * sizeof(int)); }
    x->lp = 0;
}
static int build(FX *x)                                              /* the delay lines for the present sample rate */
{
    static const int cn[COMBS] = { 1116, 1277, 1422, 1557 }, an[2] = { 556, 225 }; double r = x->w.nSamplesPerSec / 44100.0; int c, i, *m; DWORD n, k = 1024;
    if (x->kind != K_ROOM && x->kind != K_WAVES) {
        static const int ms[KINDS] = { 0, 0, 42, 10, 2002, 0, 6, 0, 0 };         /* the longest delay */
        rx_free(x->mem); x->mem = NULL; x->dl[0] = x->dl[1] = NULL; x->dp = 0;
        if (ms[x->kind]) {
            for (k = 64; k < (DWORD)(x->w.nSamplesPerSec * (double)ms[x->kind] / 1000) + 4; k *= 2) ;
            x->mem = (int *)rx_alloc(k * x->w.nChannels * sizeof(float)); if (!x->mem) return 0;
            for (c = 0; c < x->w.nChannels; c++) x->dl[c] = (float *)x->mem + c * k;
            x->dm = k - 1;
        }
        still(x); tune(x); return 1;
    }
    while (k < x->w.nSamplesPerSec * 45 / 100) k *= 2;
    for (n = k, c = 0; c < 2; c++) { for (i = 0; i < COMBS; i++) { LINE *l = &x->c[c][i]; l->n = (int)((cn[i] + c * 23) * r) + 1; l->i = 0; n += l->n; } for (i = 0; i < 2; i++) { LINE *l = &x->a[c][i]; l->n = (int)((an[i] + c * 23) * r) + 1; l->i = 0; n += l->n; } }
    rx_free(x->mem); x->mem = m = (int *)rx_alloc(n * sizeof(int)); x->echo = NULL; if (!m) return 0;
    x->echo = m; x->mask = k - 1; x->pos = 0; m += k;
    for (c = 0; c < 2; c++) { for (i = 0; i < COMBS; i++) { x->c[c][i].b = m; m += x->c[c][i].n; } for (i = 0; i < 2; i++) { x->a[c][i].b = m; m += x->a[c][i].n; } }
    still(x); tune(x); return 1;
}
/* ---- the other effects ---------------------------------------------------- */
#define TWOPI 6.28318530717958648
static void pass(FILT *f, int what, double hz, double bw, double gain, double rate)     /* 0 low-pass, 1 band-pass (bw in hertz), 2 a hill of gain dB (bw in half tones): the usual formulas of two-pole filters */
{
    double w, s, c, al, g, a0;
    if (hz > rate * 0.45) hz = rate * 0.45;
    w = TWOPI * hz / rate; s = sin(w); c = cos(w);
    if (what == 0) { al = s * 0.70710678; a0 = 1 + al; f->b0 = f->b2 = (1 - c) / 2 / a0; f->b1 = (1 - c) / a0; f->a2 = (1 - al) / a0; }
    else if (what == 1) { al = s * bw / hz / 2; a0 = 1 + al; f->b0 = al / a0; f->b1 = 0; f->b2 = -al / a0; f->a2 = (1 - al) / a0; }
    else { al = 0.34657359 * bw / 12 * w / s; al = s * (exp(al) - exp(-al)) / 2; g = pow(10.0, gain / 40); a0 = 1 + al / g; f->b0 = (1 + al * g) / a0; f->b1 = -2 * c / a0; f->b2 = (1 - al * g) / a0; f->a2 = (1 - al / g) / a0; }
    f->a1 = -2 * c / a0;
}
static double flow(FILT *f, int c, double v)
{
    double *z = f->z[c], o = f->b0 * v + z[0];
    z[0] = f->b1 * v - f->a1 * o + z[1]; z[1] = f->b2 * v - f->a2 * o; return o;
}
static void tune2(FX *x)
{
    NUM *q = x->q; double r = x->w.nSamplesPerSec, *u = x->u, e;
    switch (x->kind) {
    case K_GARGLE: u[0] = q[0].l / r; break;
    case K_CHORUS: case K_FLANGER: u[0] = q[3].f / r; u[1] = q[5].f * r / 1000; u[2] = q[1].f / 100; u[3] = q[2].f / 100; u[4] = q[0].f / 100; u[5] = (q[6].l - 2) * 0.25; break;
    case K_ECHO: u[0] = floor(q[2].f * r / 1000 + 0.5); u[1] = floor(q[3].f * r / 1000 + 0.5); if (u[0] < 1) u[0] = 1; if (u[1] < 1) u[1] = 1; u[3] = q[1].f / 100; u[4] = q[0].f / 100; break;
    case K_BENT: e = q[1].f / 100; if (e > 0.99) e = 0.99; u[0] = pow(10.0, q[0].f / 20); u[1] = 2 * e / (1 - e); pass(&x->fl, 0, q[4].f, 0, 0, r); pass(&x->fb, 1, q[2].f, q[3].f, 0, r); break;
    case K_PRESS: u[0] = pow(10.0, q[0].f / 20); u[1] = 1 - exp(-1000.0 / (q[1].f * r)); u[2] = 1 - exp(-1000.0 / (q[2].f * r)); u[3] = pow(10.0, q[3].f / 20); u[4] = 1.0 / q[4].f - 1; u[5] = floor(q[5].f * r / 1000 + 0.5); break;
    case K_EQ: pass(&x->fl, 2, q[0].f, q[1].f, q[2].f, r); break;
    }
}
static double swing(double p, int sine) { p -= floor(p); return sine ? sin(TWOPI * p) : p < 0.25 ? 4 * p : p < 0.75 ? 2 - 4 * p : 4 * p - 4; }         /* -1 .. 1 */
static double tiny(double v) { return v < 1e-7 && v > -1e-7 ? 0 : v; }                 /* (numbers near zero are slow) */
/* one frame, -1 .. 1 */
static void frame(FX *x, double *s, int ch)
{
    NUM *q = x->q; double *u = x->u, v[2], y; int c; DWORD m = x->dm, k; float *l;
    switch (x->kind) {
    case K_GARGLE:
        y = q[1].l ? x->ph < 0.5 : x->ph < 0.5 ? 2 * x->ph : 2 - 2 * x->ph;
        for (c = 0; c < ch; c++) s[c] *= y;
        x->ph += u[0]; if (x->ph >= 1) x->ph -= 1;
        break;
    case K_CHORUS: case K_FLANGER:
        for (c = 0; c < ch; c++) {
            y = u[1] * (1 + u[2] * swing(x->ph + c * u[5], (int)q[4].l)); if (y < 1) y = 1;
            l = x->dl[c]; k = (DWORD)y; y -= k; k = x->dp - k; y = l[k & m] + (l[(k - 1) & m] - l[k & m]) * y;
            l[x->dp & m] = (float)tiny(s[c] + u[3] * y); s[c] += (y - s[c]) * u[4];
        }
        x->dp++; x->ph += u[0]; if (x->ph >= 1) x->ph -= 1;
        break;
    case K_ECHO:
        for (c = 0; c < ch; c++) v[c] = x->dl[c][(x->dp - (DWORD)u[c]) & m];
        for (c = 0; c < ch; c++) { x->dl[c][x->dp & m] = (float)tiny(s[c] + u[3] * v[q[4].l && ch == 2 ? 1 - c : c]); s[c] += (v[c] - s[c]) * u[4]; }
        x->dp++;
        break;
    case K_BENT:
        for (c = 0; c < ch; c++) { y = flow(&x->fl, c, s[c]); y = (1 + u[1]) * y / (1 + u[1] * fabs(y)); s[c] = flow(&x->fb, c, y) * u[0]; }
        break;
    case K_PRESS:
        y = fabs(s[0]); if (ch == 2 && fabs(s[1]) > y) y = fabs(s[1]);
        x->env = tiny(x->env + (y - x->env) * u[y > x->env ? 1 : 2]);
        if (!(x->dp & 7)) x->gain = (x->env > u[3] ? pow(x->env / u[3], u[4]) : 1) * u[0];
        for (c = 0; c < ch; c++) { x->dl[c][x->dp & m] = (float)s[c]; s[c] = x->dl[c][(x->dp - (DWORD)u[5]) & m] * x->gain; }
        x->dp++;
        break;
    case K_EQ:
        for (c = 0; c < ch; c++) s[c] = flow(&x->fl, c, s[c]);
        break;
    }
}
static void work2(FX *x, BYTE *d, DWORD n, int zero)
{
    int bits = x->w.wBitsPerSample, ch = x->w.nChannels, c, v; double s[2];
    for (; n; n--, d += x->w.nBlockAlign) {
        for (c = 0; c < ch; c++) s[c] = zero ? 0 : bits == 16 ? ((short *)d)[c] / 32768.0 : bits == 8 ? (d[c] - 128) / 128.0 : ((float *)d)[c];
        frame(x, s, ch);
        for (c = 0; c < ch; c++) {
            if (bits == 32) { ((float *)d)[c] = (float)s[c]; continue; }
            if (bits == 16) { v = rx_f2i(s[c] * 32768.0); ((short *)d)[c] = (short)(v > 32767 ? 32767 : v < -32768 ? -32768 : v); }
            else { v = rx_f2i(s[c] * 128.0); d[c] = (BYTE)((v > 127 ? 127 : v < -128 ? -128 : v) + 128); }
        }
    }
    for (c = 0; c < 4; c++) { x->fl.z[c >> 1][c & 1] = tiny(x->fl.z[c >> 1][c & 1]); x->fb.z[c >> 1][c & 1] = tiny(x->fb.z[c >> 1][c & 1]); }
}

/* n frames where they are; zero: silence goes in, only what still sounds comes out */
static void work(FX *x, BYTE *d, DWORD n, int zero)
{
    int bits = x->w.wBitsPerSample, ch = x->w.nChannels, s[2], w[2], c, i, v, y; DWORD m = x->mask;
    if (x->kind != K_ROOM && x->kind != K_WAVES) { work2(x, d, n, zero); return; }
    if (!x->on && x->dry == 65536 && !zero) return;
    for (; n; n--, d += x->w.nBlockAlign) {
        for (c = 0; c < ch; c++) s[c] = zero ? 0 : bits == 16 ? ((short *)d)[c] : bits == 8 ? (d[c] - 128) << 8 : rx_f2i(((float *)d)[c] * 32768.0f);
        if (x->dry != 65536) for (c = 0; c < ch; c++) s[c] = mulk(s[c], x->dry);
        v = ch == 2 ? (s[0] + s[1]) * 4 : s[0] * 8;
        x->lp += mulk(v - x->lp, x->dlp); x->echo[x->pos & m] = x->lp;
        v = mulk(x->echo[(x->pos - x->late) & m], x->kl);
        for (c = 0; c < ch; c++) {
            LINE *l = x->c[c]; int o = 0;
            for (i = 0; i < COMBS; i++, l++) {
                y = l->b[l->i]; l->lp = y + mulk(l->lp - y, l->d); l->b[l->i] = mulk(v, l->in) + mulk(l->lp, l->g);
                if (++l->i == l->n) l->i = 0;
                o += i & 1 ? -y : y;                                 /* (turned round in turns: no tone of all four together) */
            }
            for (l = x->a[c], i = 0; i < 2; i++, l++) { y = l->b[l->i]; o += mulk(y, l->g); l->b[l->i] = o; o = y - mulk(o, l->g); if (++l->i == l->n) l->i = 0; }
            w[c] = (o + mulk(x->echo[(x->pos - x->tap[c]) & m] - x->echo[(x->pos - x->tap[c + 2]) & m], x->ke)) >> 3;
        }
        x->pos++;
        for (c = 0; c < ch; c++) {
            v = s[c] + w[c];
            if (bits == 32) { ((float *)d)[c] = v / 32768.0f; continue; }
            v = v > 32767 ? 32767 : v < -32768 ? -32768 : v;
            if (bits == 16) ((short *)d)[c] = (short)v; else d[c] = (BYTE)((v >> 8) + 128);
        }
    }
}

/* ---- the object --------------------------------------------------------- */
static HRESULT WINAPI x_QI(void *me, const GUID *g, void **o)
{
    FX *x = FXO(me); int k;
    if (!o) return E_POINTER;
    *o = NULL; k = !memcmp(g, &IID_IUnknown, 16) || !memcmp(g, &ii_mo, 16) ? 0 : !memcmp(g, &ii_inplace, 16) ? 1 : !memcmp(g, &kinds[x->kind].ii, 16) ? 2 : -1;
    if (k < 0) return E_NOINTERFACE;
    rexl_add(&x->ref, 1); *o = &x->f[k]; return S_OK;
}
static ULONG WINAPI x_AddRef(void *me) { return (ULONG)rexl_add(&FXO(me)->ref, 1); }
static ULONG WINAPI x_Release(void *me)
{
    FX *x = FXO(me); long n = rexl_add(&x->ref, -1);
    if (n) return (ULONG)n;
    if (x->in) MB(x->in)->Release(x->in);
    DeleteCriticalSection(&x->cs); rx_free(x->mem); rx_free(x); return 0;
}
static HRESULT WINAPI x_GetStreamCount(void *me, DWORD *i, DWORD *o) { (void)me; if (!i || !o) return E_POINTER; *i = *o = 1; return S_OK; }
static HRESULT WINAPI x_StreamInfo(void *me, DWORD k, DWORD *fl) { (void)me; if (k) return NO_STREAM; if (!fl) return E_POINTER; *fl = 1 | 4; return S_OK; }     /* whole samples, all of one size */
static HRESULT WINAPI x_GetType(void *me, DWORD k, DWORD n, MTYPE *t) { (void)me; (void)n; (void)t; return k ? NO_STREAM : NO_MORE; }                          /* no format is preferred */
static int same(const WAVEFORMATEX *a, const WAVEFORMATEX *b) { return a->wFormatTag == b->wFormatTag && a->nChannels == b->nChannels && a->nSamplesPerSec == b->nSamplesPerSec && a->wBitsPerSample == b->wBitsPerSample && a->nBlockAlign == b->nBlockAlign; }
static HRESULT audio(const MTYPE *t, WAVEFORMATEX *w)
{
    const WAVEFORMATEX *f;
    if (!t) return E_POINTER;
    if (memcmp(&t->major, &mt_audio, 16) || (memcmp(&t->sub, &mt_pcm, 16) && memcmp(&t->sub, &mt_float, 16)) || memcmp(&t->form, &mt_wave, 16) || !t->fmt || t->cb < 16) return NOT_ACCEPTED;
    f = (const WAVEFORMATEX *)t->fmt;
    if (!(f->wFormatTag == 1 && (f->wBitsPerSample == 8 || f->wBitsPerSample == 16)) && !(f->wFormatTag == 3 && f->wBitsPerSample == 32)) return NOT_ACCEPTED;
    if (f->nChannels < 1 || f->nChannels > 2 || f->nSamplesPerSec < 100 || f->nSamplesPerSec > 200000UL) return NOT_ACCEPTED;
    memcpy(w, f, 16); w->cbSize = 0; w->nBlockAlign = (WORD)(w->nChannels * w->wBitsPerSample / 8); w->nAvgBytesPerSec = w->nSamplesPerSec * w->nBlockAlign; return S_OK;
}
static void drop(FX *x) { if (x->in) { MB(x->in)->Release(x->in); x->in = NULL; } }
static HRESULT WINAPI x_SetInputType(void *me, DWORD k, const MTYPE *t, DWORD fl)
{
    FX *x = FXO(me); WAVEFORMATEX w; HRESULT h;
    if (k) return NO_STREAM;
    if (fl & 2) { in(x); drop(x); x->have = 0; return out(x, S_OK); }        /* forget the format */
    if ((h = audio(t, &w)) != S_OK || (fl & 1)) return h;
    in(x);
    if (x->have && same(&w, &x->w)) return out(x, S_OK);
    drop(x); x->w = w; x->have = build(x); return out(x, x->have ? S_OK : E_OUTOFMEMORY);
}
static HRESULT WINAPI x_SetOutputType(void *me, DWORD k, const MTYPE *t, DWORD fl)
{
    FX *x = FXO(me); WAVEFORMATEX w; HRESULT h;
    if (k) return NO_STREAM;
    if (fl & 2) return S_OK;
    if ((h = audio(t, &w)) != S_OK) return h;
    in(x); return out(x, x->have && same(&w, &x->w) ? S_OK : NOT_ACCEPTED);  /* what goes in comes out */
}
static HRESULT WINAPI x_GetCurrentType(void *me, DWORD k, MTYPE *t)
{
    typedef void *(WINAPI *ALLOC)(size_t); FX *x = FXO(me); HMODULE m = GetModuleHandleA("OLE32.DLL"); ALLOC a = m ? (ALLOC)GetProcAddress(m, "CoTaskMemAlloc") : NULL;
    if (k) return NO_STREAM;
    if (!t) return E_POINTER;
    if (!x->have) return NOT_SET;
    memset(t, 0, sizeof *t); t->fmt = a ? (BYTE *)a(sizeof(WAVEFORMATEX)) : NULL; if (!t->fmt) return E_OUTOFMEMORY;
    t->major = mt_audio; t->sub = x->w.wFormatTag == 3 ? mt_float : mt_pcm; t->form = mt_wave; t->fixed = TRUE; t->sample = x->w.nBlockAlign; t->cb = sizeof(WAVEFORMATEX); memcpy(t->fmt, &x->w, sizeof(WAVEFORMATEX)); return S_OK;
}
static HRESULT WINAPI x_InputSize(void *me, DWORD k, DWORD *n, DWORD *ahead, DWORD *al) { FX *x = FXO(me); if (k) return NO_STREAM; if (!n || !ahead || !al) return E_POINTER; if (!x->have) return NOT_SET; *n = x->w.nBlockAlign; *ahead = 0; *al = 1; return S_OK; }
static HRESULT WINAPI x_OutputSize(void *me, DWORD k, DWORD *n, DWORD *al) { FX *x = FXO(me); if (k) return NO_STREAM; if (!n || !al) return E_POINTER; if (!x->have) return NOT_SET; *n = x->w.nBlockAlign; *al = 1; return S_OK; }
static HRESULT WINAPI x_GetInputMaxLatency(void *me, DWORD k, TIME64 *t) { (void)me; if (k) return NO_STREAM; if (!t) return E_POINTER; *t = 0; return S_OK; }
static HRESULT WINAPI x_SetInputMaxLatency(void *me, DWORD k, TIME64 t) { (void)me; (void)k; (void)t; return E_NOTIMPL; }
static HRESULT WINAPI x_Flush(void *me) { FX *x = FXO(me); in(x); drop(x); still(x); return out(x, S_OK); }
static HRESULT WINAPI x_Discontinuity(void *me, DWORD k) { (void)me; return k ? NO_STREAM : S_OK; }
static HRESULT WINAPI x_Resources(void *me) { return FXO(me)->have ? S_OK : NOT_SET; }
static HRESULT WINAPI x_GetInputStatus(void *me, DWORD k, DWORD *fl) { FX *x = FXO(me); if (k) return NO_STREAM; if (!fl) return E_POINTER; *fl = x->have && !x->in; return x->have ? S_OK : NOT_SET; }
static HRESULT WINAPI x_ProcessInput(void *me, DWORD k, void *b, DWORD fl, TIME64 t, TIME64 len)
{
    FX *x = FXO(me); (void)fl; (void)t; (void)len;
    if (k) return NO_STREAM;
    if (!b) return E_POINTER;
    in(x);
    if (!x->have) return out(x, NOT_SET);
    if (x->in) return out(x, NOT_NOW);
    MB_ADDREF(b); x->in = b; x->at = 0; return out(x, S_OK);
}
static HRESULT WINAPI x_ProcessOutput(void *me, DWORD fl, DWORD n, OUTBUF *o, DWORD *st)
{
    FX *x = FXO(me); BYTE *s = NULL, *d = NULL; DWORD ns = 0, max = 0, old = 0, k; (void)fl;
    if (!n || !o || !st) return n ? E_POINTER : E_INVALIDARG;
    *st = 0; in(x); o->status = 0;
    if (!x->have) return out(x, NOT_SET);
    if (!x->in) { if (o->buf) MB(o->buf)->SetLength(o->buf, 0); return out(x, S_FALSE); }
    if (!o->buf) { drop(x); return out(x, S_FALSE); }                        /* (nobody wants it) */
    if (MB(x->in)->GetBufferAndLength(x->in, &s, &ns) < 0 || MB(o->buf)->GetBufferAndLength(o->buf, &d, &old) < 0 || MB(o->buf)->GetMaxLength(o->buf, &max) < 0 || !s || !d) return out(x, E_FAIL);
    k = ns > x->at ? ns - x->at : 0; if (k > max) k = max;
    k -= k % x->w.nBlockAlign;
    if (d != s + x->at) memmove(d, s + x->at, k);
    work(x, d, k / x->w.nBlockAlign, 0); MB(o->buf)->SetLength(o->buf, k); x->at += k;
    if (x->at + x->w.nBlockAlign > ns) drop(x); else o->status = 0x1000000UL;       /* there is more */
    return out(x, S_OK);
}
static HRESULT WINAPI x_Lock(void *me, LONG on) { FX *x = FXO(me); if (on) in(x); else out(x, 0); return S_OK; }
static HRESULT WINAPI x_Process(void *me, ULONG n, BYTE *d, TIME64 t, DWORD fl)
{
    FX *x = FXO(me); (void)t;
    if (!d && n) return E_POINTER;
    in(x);
    if (!x->have) return out(x, NOT_SET);
    work(x, d, n / x->w.nBlockAlign, (int)(fl & 1)); return out(x, S_OK);
}
static HRESULT make(int kind, const GUID *id, void **o);
static HRESULT WINAPI x_Clone(void *me, void **o)
{
    FX *x = FXO(me), *y; HRESULT h;
    if (!o) return E_POINTER;
    h = make(x->kind, &ii_inplace, o); if (h != S_OK) return h;
    y = FXO(*o); in(x); y->p = x->p; memcpy(y->q, x->q, sizeof x->q); y->preset = x->preset; y->quality = x->quality; y->w = x->w; y->have = x->have && build(y); return out(x, S_OK);
}
static HRESULT WINAPI x_GetLatency(void *me, TIME64 *t) { (void)me; if (!t) return E_POINTER; *t = 0; return S_OK; }

/* ---- its settings --------------------------------------------------------- */
#define OUTSIDE(v, a, b) ((v) < (a) || (v) > (b))
static HRESULT WINAPI x_SetAll(void *me, const I3D *p)
{
    FX *x = FXO(me);
    if (!p) return E_POINTER;
    if (OUTSIDE(p->room, -10000, 0) || OUTSIDE(p->roomhf, -10000, 0) || OUTSIDE(p->roll, 0, 10) || OUTSIDE(p->decay, 0.1f, 20) || OUTSIDE(p->hfratio, 0.1f, 2) || OUTSIDE(p->refl, -10000, 1000) || OUTSIDE(p->refldelay, 0, 0.3f) ||
        OUTSIDE(p->rev, -10000, 2000) || OUTSIDE(p->revdelay, 0, 0.1f) || OUTSIDE(p->diffusion, 0, 100) || OUTSIDE(p->density, 0, 100) || OUTSIDE(p->hfref, 20, 20000)) return E_INVALIDARG;
    in(x); x->p = *p; if (x->have) tune(x); return out(x, S_OK);
}
static HRESULT WINAPI x_GetAll(void *me, I3D *p) { FX *x = FXO(me); if (!p) return E_POINTER; in(x); *p = x->p; return out(x, S_OK); }
/* the rooms of dsound.h (I3DL2_ENVIRONMENT_PRESET_...): heights; decay and its ratio for the heights / 100; reflections, delay ms; reverb, delay ms; diffusion, density */
static const short rooms[30][9] = {
    { -100, 149, 83, -2602, 7, 200, 11, 100, 100 }, { -100, 149, 83, -2602, 7, 200, 11, 100, 100 }, { -6000, 17, 10, -1204, 1, 207, 2, 100, 100 }, { -454, 40, 83, -1646, 2, 53, 3, 100, 100 }, { -1200, 149, 54, -370, 7, 1030, 11, 100, 60 },
    { -6000, 50, 10, -1376, 3, -1104, 4, 100, 100 }, { -300, 231, 64, -711, 12, 83, 17, 100, 100 }, { -476, 432, 59, -789, 20, -289, 30, 100, 100 }, { -500, 392, 70, -1230, 20, -2, 29, 100, 100 }, { 0, 291, 130, -602, 15, -302, 22, 100, 100 },
    { -698, 724, 33, -1166, 20, 16, 30, 100, 100 }, { -1000, 1005, 23, -602, 20, 198, 30, 100, 100 }, { -4000, 30, 10, -1831, 2, -1630, 30, 100, 100 }, { -300, 149, 59, -1219, 7, 441, 11, 100, 100 }, { -237, 270, 79, -1214, 13, 395, 20, 100, 100 },
    { -270, 149, 86, -1204, 7, -4, 11, 100, 100 }, { -3300, 149, 54, -2560, 162, -613, 88, 79, 100 }, { -800, 149, 67, -2273, 7, 2217, 11, 50, 100 }, { -2500, 149, 21, -2780, 300, -2014, 100, 27, 100 }, { -1000, 149, 83, -10000, 61, 500, 25, 100, 100 },
    { -2000, 149, 50, -2466, 179, -2514, 100, 21, 100 }, { 0, 165, 150, -1363, 8, -1153, 12, 100, 100 }, { -1000, 281, 14, 429, 14, 648, 11, 80, 60 }, { -4000, 149, 10, -449, 7, 1700, 11, 100, 100 }, { -600, 110, 83, -400, 5, 500, 10, 100, 100 },
    { -600, 130, 83, -1000, 10, -200, 20, 100, 100 }, { -600, 150, 83, -1600, 20, -1000, 40, 100, 100 }, { -600, 180, 70, -1300, 15, -800, 30, 100, 100 }, { -600, 180, 70, -2000, 30, -1400, 60, 100, 100 }, { -200, 130, 90, 0, 2, 0, 10, 100, 75 } };
static void room(I3D *p, int k)
{
    const short *s = rooms[k];
    p->room = -1000; p->roomhf = s[0]; p->roll = 0; p->decay = (float)(s[1] * 0.01); p->hfratio = (float)(s[2] * 0.01); p->refl = s[3]; p->refldelay = (float)(s[4] * 0.001); p->rev = s[5]; p->revdelay = (float)(s[6] * 0.001); p->diffusion = s[7]; p->density = s[8]; p->hfref = 5000;
}
static HRESULT WINAPI x_SetPreset(void *me, DWORD k) { FX *x = FXO(me); if (k > 29) return E_INVALIDARG; in(x); room(&x->p, (int)k); x->preset = k; if (x->have) tune(x); return out(x, S_OK); }
static HRESULT WINAPI x_GetPreset(void *me, DWORD *k) { if (!k) return E_POINTER; *k = FXO(me)->preset; return S_OK; }
static HRESULT WINAPI x_SetQuality(void *me, LONG q) { if (q < 0 || q > 3) return E_INVALIDARG; FXO(me)->quality = q; return S_OK; }                 /* (one quality for all) */
static HRESULT WINAPI x_GetQuality(void *me, LONG *q) { if (!q) return E_POINTER; *q = FXO(me)->quality; return S_OK; }

#define V(f) ((const void *)(f))
static const void *const vt0[] = { V(x_QI), V(x_AddRef), V(x_Release), V(x_GetStreamCount), V(x_StreamInfo), V(x_StreamInfo), V(x_GetType), V(x_GetType), V(x_SetInputType), V(x_SetOutputType), V(x_GetCurrentType), V(x_GetCurrentType), V(x_InputSize), V(x_OutputSize),
    V(x_GetInputMaxLatency), V(x_SetInputMaxLatency), V(x_Flush), V(x_Discontinuity), V(x_Resources), V(x_Resources), V(x_GetInputStatus), V(x_ProcessInput), V(x_ProcessOutput), V(x_Lock) };
static const void *const vt1[] = { V(x_QI), V(x_AddRef), V(x_Release), V(x_Process), V(x_Clone), V(x_GetLatency) };
static const void *const vt2[] = { V(x_QI), V(x_AddRef), V(x_Release), V(x_SetAll), V(x_GetAll), V(x_SetPreset), V(x_GetPreset), V(x_SetQuality), V(x_GetQuality) };
/* the others' settings: all are checked, none is taken when one is outside */
static HRESULT WINAPI q_SetAll(void *me, const NUM *p)
{
    FX *x = FXO(me); const KIND *k = &kinds[x->kind]; int i;
    if (!p) return E_POINTER;
    for (i = 0; i < k->n; i++) { if (k->whole >> i & 1 ? OUTSIDE(p[i].l, (LONG)k->r[i][0], (LONG)k->r[i][1]) : !(p[i].f >= k->r[i][0] && p[i].f <= k->r[i][1])) return E_INVALIDARG; }
    in(x); memcpy(x->q, p, k->n * sizeof(NUM)); if (x->have) tune(x); return out(x, S_OK);
}
static HRESULT WINAPI q_GetAll(void *me, NUM *p) { FX *x = FXO(me); if (!p) return E_POINTER; in(x); memcpy(p, x->q, kinds[x->kind].n * sizeof(NUM)); return out(x, S_OK); }
static const void *const vt3[] = { V(x_QI), V(x_AddRef), V(x_Release), V(q_SetAll), V(q_GetAll) };
static HRESULT make(int kind, const GUID *id, void **o)
{
    FX *x = (FX *)rx_alloc(sizeof *x); HRESULT h; int k;
    if (!x) return E_OUTOFMEMORY;
    x->f[0].vt = vt0; x->f[1].vt = vt1; x->f[2].vt = kind == K_ROOM ? (const void *)vt2 : (const void *)vt3; for (k = 0; k < 3; k++) x->f[k].o = x;
    x->kind = kind; for (k = 0; k < kinds[kind].n; k++) if (kinds[kind].whole >> k & 1) x->q[k].l = (LONG)kinds[kind].r[k][2]; else x->q[k].f = kinds[kind].r[k][2];
    x->ref = 1; x->quality = 2; x->dry = 65536; room(&x->p, 0); InitializeCriticalSection(&x->cs);
    h = x_QI(&x->f[0], id, o); x_Release(&x->f[0]); return h;
}
/* the class by its GUID (dxcom.c, and SetFX below) */
HRESULT rx_fx_com(const GUID *cls, const GUID *id, void **o)
{
    int k;
    for (k = 0; k < KINDS; k++) if (!memcmp(cls, &kinds[k].cls, 16)) return make(k, id, o);
    return CLASS_E_CLASSNOTAVAILABLE;
}

/* ---- for dsound.c: an effect ready for a buffer's format -------------------- */
typedef struct { void *f[24]; } VT;                                  /* IMediaObject: 8 SetInputType, 9 SetOutputType; IMediaObjectInPlace: 3 Process */
#define F(p, n) (((VT *)*(void **)(p))->f[n])
HRESULT rx_fx_ask(void *mo, const GUID *id, void **o) { return ((HRESULT (WINAPI *)(void *, const GUID *, void **))F(mo, 0))(mo, id, o); }
void rx_fx_close(void *mo, void *ip) { if (ip) ((ULONG (WINAPI *)(void *))F(ip, 2))(ip); if (mo) ((ULONG (WINAPI *)(void *))F(mo, 2))(mo); }
void rx_fx_run(void *ip, BYTE *d, DWORD n) { ((HRESULT (WINAPI *)(void *, ULONG, BYTE *, TIME64, DWORD))F(ip, 3))(ip, n, d, 0, 0); }
HRESULT rx_fx_open(const GUID *cls, WAVEFORMATEX *w, void **mo, void **ip)
{
    typedef HRESULT (WINAPI *SETTYPE)(void *, DWORD, const MTYPE *, DWORD); typedef HRESULT (WINAPI *CREATE)(const GUID *, void *, DWORD, const GUID *, void **);
    HRESULT h = rx_fx_com(cls, &ii_mo, mo); MTYPE t; HMODULE m; CREATE c;
    *ip = NULL;
    if (h == CLASS_E_CLASSNOTAVAILABLE) {                                 /* another maker's effect */
        m = LoadLibraryA("OLE32.DLL"); c = m ? (CREATE)GetProcAddress(m, "CoCreateInstance") : NULL;
        h = c ? c(cls, NULL, CLSCTX_INPROC_SERVER, &ii_mo, mo) : REGDB_E_CLASSNOTREG;
    }
    if (h != S_OK) { *mo = NULL; return h < 0 ? h : E_FAIL; }
    memset(&t, 0, sizeof t); t.major = mt_audio; t.sub = mt_pcm; t.fixed = TRUE; t.sample = w->nBlockAlign; t.form = mt_wave; t.cb = sizeof *w; t.fmt = (BYTE *)w;
    h = ((SETTYPE)F(*mo, 8))(*mo, 0, &t, 0); if (h == S_OK) h = ((SETTYPE)F(*mo, 9))(*mo, 0, &t, 0);
    if (h == S_OK && rx_fx_ask(*mo, &ii_inplace, ip) != S_OK) { *ip = NULL; rx_once("DirectSound: an effect that does not work on the spot"); h = (HRESULT)0x887800DCL; }      /* DSERR_FXUNAVAILABLE */
    if (h != S_OK) { rx_fx_close(*mo, *ip); *mo = *ip = NULL; }
    return h;
}
