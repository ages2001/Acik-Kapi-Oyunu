/*
 * smcore.h - RetroExtender DirectX: shaders of version 2 and 3, what the part
 *            that counts and the part that draws have in common
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * smcore.c is compiled by GCC, twice: with SSE2 and for a 486's FPU.  It knows
 * nothing of Direct3D's objects and calls nobody; the structures here have the
 * same layout for GCC and Open Watcom (-zp8).
 *
 * Everything is counted for up to 64 pixels (16 squares of 2 x 2, for the
 * differences dsx, dsy and the mip level) or 64 vertices at a time: a register
 * is four rows of 64 numbers.
 */
#ifndef SMCORE_H
#define SMCORE_H
#define SMN 64
typedef float SMROW[SMN];
/* where registers live (rows of four) */
enum { SMR_TEMP = 0, SMR_IN = 32, SMR_OUT = 48, SMR_DEPTH = 52, SMR_ADDR = 64, SMR_PRED, SMR_POS, SMR_FACE, SMR_ZERO, SMR_S0, SMR_S1, SMR_S2, SMR_S3, SMR_T, SMR_C = 76 };
/* SMR_IN: v0..15; a pixel shader 2.x has v0, v1 and then t0..7 at SMR_IN + 2.  SMR_OUT: oPos, oFog, oPts, oD0, oD1, oT0..7 (vertex, 2.x), o0..11 (3.0), oC0..3 and oDepth (pixel) */
typedef struct { unsigned short reg; unsigned char sw[4], neg, abs, rel, relsw; unsigned short num; } SMSRC;       /* rel: 1 a0.relsw, 2 aL; num: the constant's or input's own number then */
typedef struct {
    unsigned short op, d; unsigned char mask, sat, spec, own, pred, prnot, prsw[4], ns, samp, drel, drelsw;          /* own: the result is a source too */
    int to; SMSRC s[4];
} SMI;
typedef struct {
    int n, vs, ver, nregs; const SMI *i;
    int flow, kills, depth;                      /* it has branches; texkill; writes depth */
} SMP;
/* ---- textures ---- */
enum { SMF_ARGB = 0, SMF_R16F, SMF_GR16F, SMF_ARGB16F, SMF_R32F, SMF_GR32F, SMF_ARGB32F, SMF_GR16, SMF_ARGB16, SMF_L16, SMF_DEPTH, SMF_V8U8, SMF_Q8W8V8U8, SMF_V16U16, SMF_FORMATS };
typedef struct { const unsigned char *bits; int pitch, w, h, d, slice; } SMLEV;     /* bytes */
typedef struct {
    int kind, fmt, nlev, noa;                    /* kind: 0 none, 1 flat, 2 cube, 3 volume; noa: alpha reads 1 */
    int mag, min, mip, au, av, aw, maxlev, srgb, shadow, aniso; float bias, border[4];
    SMLEV l[6][13];
} SMTEX;
typedef struct { float v, dx, dy; } SMPLANE;
typedef struct {
    SMROW (*r)[4]; const float (*c)[4]; int nc; const int (*ic)[4]; const int *bc;    /* registers; constants as they are, for a0 and aL; whole numbers and booleans */
    const SMTEX *tex; int *kill; int n;          /* kill: 0 a pixel that is not drawn (any more), -1 one that is; n: a multiple of 4 */
} SMCTX;
typedef struct {
    void (__cdecl *run)(const SMP *p, SMCTX *x);
    void (__cdecl *fill)(float *o, float v, int n);
    /* values at pixels: (v + dx x + dy y), times w when there is one */
    void (__cdecl *plane)(const SMPLANE *p, const float *x, const float *y, const float *w, float *o, int n);
    void (__cdecl *persp)(const SMPLANE *q, const float *x, const float *y, float *w, int n);                      /* 1 / (1 / w) */
    void (__cdecl *pack)(SMROW *rgba, unsigned long *o, int n, int srgb);           /* to A8R8G8B8 */
    void (__cdecl *fetch)(int fmt, const unsigned char *const *at, SMROW *rgba, int n);             /* targets that are not A8R8G8B8 */
    void (__cdecl *store)(int fmt, unsigned char *const *at, SMROW *rgba, const int *m, int n);
    void (__cdecl *blend)(SMROW *s, SMROW *d, const int *f, const float *k, int n);                 /* f: op, src, dst, op alpha, src alpha, dst alpha; s: the result */
} SMFN;
extern const SMFN *__cdecl sse_sm(void); extern const SMFN *__cdecl x87_sm(void);
#endif
