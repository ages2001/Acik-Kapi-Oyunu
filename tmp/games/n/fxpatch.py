import re
p='dsfx.c'; s=open(p).read()
a=s.index('/*\n * dsfx.c'); b=s.index(' */\n#include "rexdx.h"')
s=s[:a]+'''/*
 * dsfx.c - RetroExtender DirectX: DirectSound's effects as media objects
 * by ages2001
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
'''+s[b:]
# kinds, before COMBS
s=s.replace('''#define COMBS 4
''','''/* the settings of the other effects: name, range, first value */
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
''')
s=s.replace('''int lp, dlp, tap[4], ke, late, kl, on;
};''','''int lp, dlp, tap[4], ke, late, kl, on, dry;
    int kind; NUM q[7]; float *dl[2]; DWORD dm, dp; double u[8], ph, env, gain; FILT fl, fb;      /* the others: settings, delay lines, numbers made of the settings, oscillator, loudness, filters */
};''')
s=s.replace('''static void tune(FX *x)
{
    const I3D *p = &x->p; double''','''static void tune2(FX *x);
static void tune(FX *x)
{
    I3D *p = &x->p; double''')
s=s.replace('''    const I3D *p = &x->p; double r = x->w''','''    I3D *p = &x->p; double r = x->w''')
s=s.replace('''late = level(p->room) * level(p->rev), early = level(p->room) * level(p->refl), g, h; int c, i; static const int e[4] = { 0, 53, 97, 149 };      /* (tenths of a millisecond) */
''','''late, early, g, h; int c, i; static const int e[4] = { 0, 53, 97, 149 };      /* (tenths of a millisecond) */
    if (x->kind != K_ROOM && x->kind != K_WAVES) { tune2(x); return; }
    x->dry = 65536;
    if (x->kind == K_WAVES) {
        x->dry = fix(pow(10.0, x->q[0].f / 20)); p->room = p->roomhf = 0; p->roll = 0; p->refl = -10000; p->refldelay = 0.007f; p->revdelay = 0.011f; p->diffusion = p->density = 100; p->hfref = 5000;
        p->rev = (LONG)(x->q[1].f * 100); p->decay = x->q[2].f < 10 ? 0.01f : x->q[2].f / 1000; p->hfratio = x->q[3].f < 0.05f ? 0.05f : x->q[3].f;
    }
    late = level(p->room) * level(p->rev); early = level(p->room) * level(p->refl);
''')
s=s.replace('''    if (x->echo) memset(x->echo, 0''','''    for (c = 0; c < 2; c++) if (x->dl[c]) memset(x->dl[c], 0, (x->dm + 1) * sizeof(float));
    memset(x->fl.z, 0, sizeof x->fl.z); memset(x->fb.z, 0, sizeof x->fb.z); x->ph = x->env = 0; x->gain = 1;
    if (x->echo) memset(x->echo, 0''')
s=s.replace('''/ 44100.0; int c, i, *m; DWORD n, k = 1024;
''','''/ 44100.0; int c, i, *m; DWORD n, k = 1024;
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
''')
s=s.replace('''/* n frames where they are; zero:''','''/* ---- the other effects ---------------------------------------------------- */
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

/* n frames where they are; zero:''')
s=s.replace('''    if (!x->on && !zero) return;
''','''    if (x->kind != K_ROOM && x->kind != K_WAVES) { work2(x, d, n, zero); return; }
    if (!x->on && x->dry == 65536 && !zero) return;
''')
s=s.replace('''rx_f2i(((float *)d)[c] * 32768.0f);
        v = ch''','''rx_f2i(((float *)d)[c] * 32768.0f);
        if (x->dry != 65536) for (c = 0; c < ch; c++) s[c] = mulk(s[c], x->dry);
        v = ch''')
s=s.replace('''!memcmp(g, &ii_i3dl2, 16) ? 2 : -1;''','''!memcmp(g, &kinds[x->kind].ii, 16) ? 2 : -1;''')
s=s.replace('''{ 0x97, 0xC5, 0xEC, 0x79, 0x8E, 0x59, 0xBC, 0xF4 } }, ii_inplace = { 0x651B9AD0, 0x0FC7, 0x4AA9, { 0x95, 0x38, 0xD8, 0x99, 0x31, 0x01, 0x07, 0x41 } },
    ii_i3dl2 = { 0x4B166A6A, 0x0D66, 0x43F3, { 0x80, 0xE3, 0xEE, 0x62, 0x80, 0xDE, 0xE1, 0xA4 } };''','''{ 0x97, 0xC5, 0xEC, 0x79, 0x8E, 0x59, 0xBC, 0xF4 } }, ii_inplace = { 0x651B9AD0, 0x0FC7, 0x4AA9, { 0x95, 0x38, 0xD8, 0x99, 0x31, 0x01, 0x07, 0x41 } };''')
s=s.replace('''HRESULT rx_i3dl2_com(const GUID *id, void **o);
static HRESULT WINAPI x_Clone''','''static HRESULT make(int kind, const GUID *id, void **o);
static HRESULT WINAPI x_Clone''')
s=s.replace('''h = rx_i3dl2_com(&ii_inplace, o);''','''h = make(x->kind, &ii_inplace, o);''').replace('''y->p = x->p; y->preset''','''y->p = x->p; memcpy(y->q, x->q, sizeof x->q); y->preset''')
i=s.index('HRESULT rx_i3dl2_com(const GUID *id, void **o)\n{')
s=s[:i]+'''/* the others' settings: all are checked, none is taken when one is outside */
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
'''
open(p,'w').write(s)
