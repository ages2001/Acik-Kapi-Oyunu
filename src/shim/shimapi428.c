/*
 * shimapi428.c - RetroExtender shim, batch 428: Direct2D's render targets
 *                without a graphics card (Windows before 7)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * RichEdit 8 (Windows 11's Notepad), and other programs since Windows 7, draw
 * their windows with Direct2D.  Here a target is a picture in memory, 32 bits
 * a pixel, into which everything is drawn by the processor; EndDraw puts it on
 * the window or the device context.
 *
 *   window (CreateHwndRenderTarget), device context (CreateDCRenderTarget),
 *   picture (CreateCompatibleRenderTarget), ID2D1GdiInteropRenderTarget;
 *   lines, rectangles, rounded rectangles, ellipses, geometries, texts
 *   (letters are the outlines DirectWrite gives), pictures, clips, layers;
 *   brushes: one colour, linear and radial gradients, pictures.
 *
 * Edges are smooth: each row of pixels is gone through four times.  Texts have
 * DirectWrite's correction for dark and light letters (contrast 1, gamma 1.8).
 * Effects are in shimapi521.c.  Not there: meshes, WIC targets; strokes have
 * no dashes.
 */
#include <windows.h>
#include <string.h>
#include <math.h>
#include "rex.h"
#include "shimhost.h"
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
#define NOTIMPL28 ((HRESULT)0x80004001L)
#define BADSTATE28 ((HRESULT)0x88990001L)
typedef struct { float x, y; } P2;
typedef struct { float r, g, b, a; } CF;
static const GUID U28 = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }, DC28 = { 0x1C51BC64, 0xDE61, 0x46FD, { 0x98, 0x99, 0x63, 0xA5, 0xD8, 0xF0, 0x39, 0x50 } }, GI28 = { 0xE0DB51C3, 0x6F77, 0x4BAE, { 0xB3, 0xD5, 0xE4, 0x75, 0x09, 0xB3, 0x58, 0x38 } };
static const GUID BM28 = { 0xA2296057, 0xEA42, 0x4099, { 0x98, 0x3B, 0x53, 0x9F, 0xB6, 0x50, 0x54, 0x26 } }, IM28 = { 0x65019F75, 0x8DA2, 0x497C, { 0xB3, 0x2C, 0xDF, 0xA3, 0x4E, 0x48, 0xED, 0xE6 } }, SB28 = { 0x28506E39, 0xEBF6, 0x46A1, { 0xBB, 0x47, 0xFD, 0x85, 0x56, 0x5A, 0xB9, 0x57 } };
int rexsh_d2_fx(void *img); HRESULT rexsh_d2_effect(void *fac, const GUID *id, void **o); DWORD rexsh_d2_comp(DWORD d, DWORD s, int mode);
typedef struct { int l, t, r, b; } IR28; void rexsh_d2_fxsize(void *img, IR28 *b); int rexsh_d2_fxbits(void *img, const IR28 *n, DWORD *o); struct BR28;
static int same28(const GUID *a, const GUID *b) { return !memcmp(a, b, 16); }
static int d228(const GUID *g, int lo) { static const DWORD T[3] = { 0x11DC12E2, 0x1100ED9F, 0xF955A043 }; return g->Data1 == 0x2CD90600UL + (DWORD)lo && !memcmp(&g->Data2, T, 12); }
static void *mem28(DWORD n) { return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n); }
static void free28(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
#define VT28(p, n) (((void **)*(void **)(p))[n])
static void addref28(void *p) { if (p) ((ULONG (WINAPI *)(void *))VT28(p, 1))(p); }
static void release28(void *p) { if (p) ((ULONG (WINAPI *)(void *))VT28(p, 2))(p); }

/* ---- what all objects here have --------------------------------------------------------------------------------- */
enum { K_RT, K_BMP, K_SOLID, K_LIN, K_RAD, K_PIC, K_STOPS, K_LAYER, K_BLOCK, K_DEV, K_REAL, K_CMD };
typedef struct { void *const *v; LONG ref; void *fac; int kind; } HD;          /* the beginning of each of them */
typedef struct { HD h; int w, h_; DWORD *px; int own; float dx, dy; DWORD fmt[2]; void *rt; IUnknown *surf; DWORD opt; int mapped; } BMP;          /* px: blue green red alpha, multiplied with alpha */
typedef struct { HD h; int n, ext; struct { float at; CF c; } s[64]; } STOPS;
typedef struct { HD h; float op, m[6]; CF c; P2 a, b; float rx, ry; STOPS *st; BMP *bm; int ex, ey, ip; void *img; float sr[4], ox, oy; } BR;
typedef struct { DWORD *px; float op; BR *mask; BYTE *geo; int cx0, cy0, cx1, cy1, nc; } LY;
typedef struct RT { HD h; void *const *gi; int type; int w, hh; DWORD *px; HWND wnd; HDC dc, memdc; HBITMAP bm; RECT rc; float m[6], dx, dy; int aa, taa, in; RECT c[40]; int nc; LY ly[8]; int nl; DWORD fmt[2]; void *trp; DWORD tag[4]; BMP *pic; HRESULT hr; BMP *tgt; void *dev; int unit, pb; DWORD ctl[3]; struct CMD28 *cmd; int probe; float bb[4]; } RT;     /* type: 0 window, 1 device context, 2 picture, 3 ID2D1DeviceContext */
static int more28(const HD *o, const GUID *i); static void gone28(HD *o); FARPROC rexsh_dx11(const char *fn);
static ULONG WINAPI o_add(HD *o) { return (ULONG)(InterlockedIncrement(&o->ref), o->ref); }
static void rt_free(RT *r);
static ULONG WINAPI o_rel(HD *o)
{
    LONG n = InterlockedDecrement(&o->ref); if (n > 0) return (ULONG)o->ref; if (n < 0) return 0; o->ref = 0x40000000; gone28(o);
    if (o->kind == K_BMP) { if (((BMP *)o)->own) free28(((BMP *)o)->px); if (((BMP *)o)->rt) release28(((BMP *)o)->rt); } else if (o->kind == K_RT) rt_free((RT *)o); else if (o->kind >= K_LIN && o->kind <= K_PIC) { release28(((BR *)o)->st); if (((BR *)o)->img) { free28(((BR *)o)->bm); release28(((BR *)o)->img); } else release28(((BR *)o)->bm); }
    release28(o->fac); free28(o); return 0;
}
static HRESULT WINAPI o_qi(HD *o, const GUID *i, void **out)
{
    int ok = same28(i, &U28) || d228(i, 0x91); if (!out) return E_POINTER; *out = NULL;
    switch (o->kind) {
    case K_RT: { RT *r = (RT *)o; if (same28(i, &GI28)) { o_add(o); *out = &r->gi; return S_OK; } ok = ok || d228(i, 0x94) || (r->type == 0 && d228(i, 0x98)) || (r->type == 1 && same28(i, &DC28)) || (r->type == 2 && d228(i, 0x95)); break; }
    case K_BMP: ok = ok || same28(i, &BM28) || same28(i, &IM28); break; case K_SOLID: ok = ok || d228(i, 0xA8) || d228(i, 0xA9); break; case K_LIN: ok = ok || d228(i, 0xA8) || d228(i, 0xAB); break; case K_RAD: ok = ok || d228(i, 0xA8) || d228(i, 0xAC); break;
    case K_PIC: ok = ok || d228(i, 0xA8) || d228(i, 0xAA); break; case K_STOPS: ok = ok || d228(i, 0xA7); break; case K_LAYER: ok = ok || d228(i, 0x9B); break; case K_BLOCK: ok = ok || same28(i, &SB28); break;
    }
    if (!ok && !more28(o, i)) return E_NOINTERFACE; o_add(o); *out = o; return S_OK;
}
static void WINAPI o_fac(HD *o, void **f) { addref28(o->fac); *f = o->fac; }
static void *make28(int kind, DWORD size, void *const *v, void *fac) { HD *o = (HD *)mem28(size); if (o) { o->v = v; o->ref = 1; o->fac = fac; addref28(fac); o->kind = kind; } return o; }

/* ---- matrices, colours -------------------------------------------------------------------------------------------- */
static const float ONE28[6] = { 1, 0, 0, 1, 0, 0 };
static void mul28(const float *a, const float *b, float *o)  /* first a, then b */
{ float r[6]; r[0] = a[0] * b[0] + a[1] * b[2]; r[1] = a[0] * b[1] + a[1] * b[3]; r[2] = a[2] * b[0] + a[3] * b[2]; r[3] = a[2] * b[1] + a[3] * b[3]; r[4] = a[4] * b[0] + a[5] * b[2] + b[4]; r[5] = a[4] * b[1] + a[5] * b[3] + b[5]; memcpy(o, r, 24); }
static int inv28(const float *a, float *o) { float d = a[0] * a[3] - a[1] * a[2], r[6]; if (fabs(d) < 1e-12) return 0; r[0] = a[3] / d; r[1] = -a[1] / d; r[2] = -a[2] / d; r[3] = a[0] / d; r[4] = -(a[4] * r[0] + a[5] * r[2]); r[5] = -(a[4] * r[1] + a[5] * r[3]); memcpy(o, r, 24); return 1; }
static P2 at28(const float *m, float x, float y) { P2 q; q.x = x * m[0] + y * m[2] + m[4]; q.y = x * m[1] + y * m[3] + m[5]; return q; }
static int cl28(float v) { int i = (int)(v * 255 + 0.5f); return i < 0 ? 0 : i > 255 ? 255 : i; }
static DWORD pre28(const CF *c, float op) { float a = c->a * op; if (a < 0) a = 0; if (a > 1) a = 1; return (DWORD)cl28(a) << 24 | (DWORD)cl28(c->r * a) << 16 | (DWORD)cl28(c->g * a) << 8 | (DWORD)cl28(c->b * a); }
static DWORD mix28(DWORD a, DWORD b, int t) { int u = 256 - t; return (((a & 0xFF00FF) * u + (b & 0xFF00FF) * t) >> 8 & 0xFF00FF) | (((a >> 8 & 0xFF00FF) * u + (b >> 8 & 0xFF00FF) * t) & 0xFF00FF00UL); }
static DWORD scale28(DWORD c, int a) { a += a >> 7; return ((c & 0xFF00FF) * a >> 8 & 0xFF00FF) | ((c >> 8 & 0xFF00FF) * a & 0xFF00FF00UL); }          /* a: 0 to 255 */
static void over28(DWORD *d, DWORD s) { DWORD a = 255 - (s >> 24); if (!a) *d = s; else if (s) *d = s + scale28(*d, (int)a); }

/* ---- what fills: a brush made ready for one drawing --------------------------------------------------------------- */
typedef struct { int kind; DWORD c; float m[6]; const BR *b; DWORD ramp[257]; float op, len; } PT28;
static void pic28(BR *b)                                     /* what an image brush paints with, worked out once more */
{
    IR28 a, c; int w, h; free28(b->bm); b->bm = NULL; if (!b->img) return; rexsh_d2_fxsize(b->img, &a); c.l = (int)floor(b->sr[0]); c.t = (int)floor(b->sr[1]); c.r = (int)ceil(b->sr[2]); c.b = (int)ceil(b->sr[3]); if (c.l < -8192) c.l = -8192; if (c.t < -8192) c.t = -8192; if (c.r - c.l > 8192) { c.l = a.l; c.r = a.r; } if (c.b - c.t > 8192) { c.t = a.t; c.b = a.b; }
    w = c.r - c.l; h = c.b - c.t; if (w <= 0 || h <= 0 || w > 8192 || h > 8192 || (b->bm = (BMP *)mem28(sizeof(BMP) + (DWORD)w * h * 4)) == NULL) return; b->bm->px = (DWORD *)(b->bm + 1); b->bm->w = w; b->bm->h_ = h; b->bm->dx = b->bm->dy = 96; b->ox = (float)c.l; b->oy = (float)c.t; rexsh_d2_fxbits(b->img, &c, b->bm->px);
}
static void ready28(const RT *r, BR *b, float op, PT28 *p)
{
    float m[6], s[6]; int i, k; memset(p, 0, 24 + 16); p->b = b; p->op = op * (b ? b->op : 1); p->kind = b ? b->h.kind : K_SOLID; if (!b) return;
    if (p->kind == K_SOLID) { p->c = pre28(&b->c, p->op); return; }
    memcpy(s, ONE28, 24); s[0] = r->dx / 96; s[3] = r->dy / 96; mul28(b->m, r->m, m); mul28(m, s, m); if (!inv28(m, p->m)) { p->kind = K_SOLID; p->c = 0; return; }
    if (p->kind == K_PIC) { if (b->img && !r->probe) pic28(b); return; }
    if (b->st && b->st->n) for (i = 0; i <= 256; i++) { float t = i / 256.0f; CF c; for (k = 0; k < b->st->n && b->st->s[k].at < t; k++) ; if (k == 0) c = b->st->s[0].c; else if (k == b->st->n) c = b->st->s[k - 1].c; else { float w = b->st->s[k].at - b->st->s[k - 1].at, u = w > 0 ? (t - b->st->s[k - 1].at) / w : 1; const CF *x = &b->st->s[k - 1].c, *y = &b->st->s[k].c; c.r = x->r + (y->r - x->r) * u; c.g = x->g + (y->g - x->g) * u; c.b = x->b + (y->b - x->b) * u; c.a = x->a + (y->a - x->a) * u; } p->ramp[i] = pre28(&c, p->op); }
}
static int wrap28(int v, int n, int how) { if (how == 0) return v < 0 ? 0 : v >= n ? n - 1 : v; if (how == 1) { v %= n; return v < 0 ? v + n : v; } v %= 2 * n; if (v < 0) v += 2 * n; return v < n ? v : 2 * n - 1 - v; }
static DWORD pixel28(const BMP *b, float x, float y, int ex, int ey, int smooth)
{
    int ix, iy, fx, fy; DWORD a, c; if (!b || !b->px || b->w <= 0 || b->h_ <= 0) return 0; if (!smooth) return b->px[wrap28((int)floor(y), b->h_, ey) * b->w + wrap28((int)floor(x), b->w, ex)];
    x -= 0.5f; y -= 0.5f; ix = (int)floor(x); iy = (int)floor(y); fx = (int)((x - ix) * 256); fy = (int)((y - iy) * 256);
#define AT28(i, j) b->px[wrap28(j, b->h_, ey) * b->w + wrap28(i, b->w, ex)]
    a = mix28(AT28(ix, iy), AT28(ix + 1, iy), fx); c = mix28(AT28(ix, iy + 1), AT28(ix + 1, iy + 1), fx); return mix28(a, c, fy);
}
static DWORD paint28(const PT28 *p, int x, int y)
{
    const BR *b = p->b; P2 q; float t; if (p->kind == K_SOLID) return p->c; q = at28(p->m, x + 0.5f, y + 0.5f);
    if (p->kind == K_PIC) { DWORD c = pixel28(b->bm, (q.x - b->ox) * (b->bm ? b->bm->dx / 96 : 1), (q.y - b->oy) * (b->bm ? b->bm->dy / 96 : 1), b->ex, b->ey, b->ip); return p->op < 0.999f ? scale28(c, cl28(p->op)) : c; }
    if (p->kind == K_LIN) { float dx = b->b.x - b->a.x, dy = b->b.y - b->a.y, l = dx * dx + dy * dy; t = l > 0 ? ((q.x - b->a.x) * dx + (q.y - b->a.y) * dy) / l : 1; }
    else { float ux = b->rx > 0 ? (q.x - b->a.x) / b->rx : 0, uy = b->ry > 0 ? (q.y - b->a.y) / b->ry : 0, fx = b->rx > 0 ? b->b.x / b->rx : 0, fy = b->ry > 0 ? b->b.y / b->ry : 0, dx = ux - fx, dy = uy - fy, A = dx * dx + dy * dy, B = 2 * (fx * dx + fy * dy), C = fx * fx + fy * fy - 1, D = B * B - 4 * A * C; t = A > 1e-9f && D >= 0 ? 2 * A / (-B + (float)sqrt(D)) : 0; }          /* from the focus out to the rim */
    if (b->st && b->st->ext == 1) t -= (float)floor(t); else if (b->st && b->st->ext == 2) { t = (float)fabs(t); t -= 2 * (float)floor(t / 2); if (t > 1) t = 2 - t; } if (t < 0) t = 0; if (t > 1) t = 1; return p->ramp[(int)(t * 256)];
}

/* ---- outlines and how they are filled ----------------------------------------------------------------------------- */
typedef struct { float x0, y0, x1, y1; } ED;                 /* going down when y1 > y0 */
typedef struct { void *const *v; LONG ref; ED *e; int n, cap, mode; float m[6]; P2 st, cur; int in; int stroke, skip; float half; void *own; } SH;     /* also an ID2D1SimplifiedGeometrySink */
static void edge28(SH *s, P2 a, P2 b) { ED *e; if (s->n >= s->cap) { ED *q = (ED *)mem28((s->cap * 2 + 64) * sizeof *q); if (!q) return; if (s->n) memcpy(q, s->e, s->n * sizeof *q); free28(s->e); s->e = q; s->cap = s->cap * 2 + 64; } e = &s->e[s->n++]; e->x0 = a.x; e->y0 = a.y; e->x1 = b.x; e->y1 = b.y; }
static void quad28(SH *s, P2 a, P2 b, P2 c, P2 d) { float t = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); if (t < 0) { P2 q = b; b = d; d = q; } edge28(s, a, b); edge28(s, b, c); edge28(s, c, d); edge28(s, d, a); }          /* always the same way round: what lies over each other stays filled */
static void disc28(SH *s, P2 c, float r) { int i, n = r < 1 ? 6 : r < 4 ? 10 : 20; P2 a, b, f; a.x = c.x + r; a.y = c.y; f = a; for (i = 1; i <= n; i++) { double t = 6.283185307 * i / n; b.x = c.x + r * (float)cos(t); b.y = c.y + r * (float)sin(t); if (i == n) b = f; edge28(s, a, b); a = b; } }
static void piece28(SH *s, P2 a, P2 b)                       /* a piece of an outline: an edge, or (stroke) a bar with round ends */
{
    float dx = b.x - a.x, dy = b.y - a.y, l; P2 q[4]; if (!s->stroke) { edge28(s, a, b); return; } if (s->skip) return; l = (float)sqrt(dx * dx + dy * dy); if (l < 1e-5f) return; dx *= s->half / l; dy *= s->half / l;
    q[0].x = a.x - dy; q[0].y = a.y + dx; q[1].x = b.x - dy; q[1].y = b.y + dx; q[2].x = b.x + dy; q[2].y = b.y - dx; q[3].x = a.x + dy; q[3].y = a.y - dx; quad28(s, q[0], q[1], q[2], q[3]);
}
static HRESULT WINAPI k_qi(SH *k, const GUID *i, void **o) { (void)i; if (!o) return E_POINTER; k->ref++; *o = k; return S_OK; }
static ULONG WINAPI k_add(SH *k) { return (ULONG)++k->ref; }
static ULONG WINAPI k_rel(SH *k) { return (ULONG)--k->ref; }
static void WINAPI k_mode(SH *k, int m) { k->mode = m; }
static void WINAPI k_flags(SH *k, int f) { k->skip = f & 1; }
static void WINAPI k_begin(SH *k, float x, float y, int how) { (void)how; k->st = k->cur = at28(k->m, x, y); k->in = 1; }
static void WINAPI k_lines(SH *k, const P2 *p, UINT n) { UINT i; for (i = 0; i < n; i++) { P2 q = at28(k->m, p[i].x, p[i].y); piece28(k, k->cur, q); if (k->stroke && k->half > 0.6f) disc28(k, q, k->half); k->cur = q; } }
static void WINAPI k_curves(SH *k, const P2 *p, UINT n)
{
    UINT i; int j; for (i = 0; i < n; i++, p += 3) { P2 a = k->cur, b = at28(k->m, p[0].x, p[0].y), c = at28(k->m, p[1].x, p[1].y), d = at28(k->m, p[2].x, p[2].y); double l = fabs(b.x - a.x) + fabs(b.y - a.y) + fabs(c.x - b.x) + fabs(c.y - b.y) + fabs(d.x - c.x) + fabs(d.y - c.y); int z = (int)(sqrt(l) * 0.9) + 2; if (z > 48) z = 48;
        for (j = 1; j <= z; j++) { double t = (double)j / z, u = 1 - t; P2 q; q.x = (float)(u * u * u * a.x + 3 * u * u * t * b.x + 3 * u * t * t * c.x + t * t * t * d.x); q.y = (float)(u * u * u * a.y + 3 * u * u * t * b.y + 3 * u * t * t * c.y + t * t * t * d.y); if (j == z) q = d; piece28(k, k->cur, q); if (k->stroke && k->half > 0.8f) disc28(k, q, k->half); k->cur = q; } }
}
static void WINAPI k_end(SH *k, int closed) { if (k->in && (closed || !k->stroke)) { piece28(k, k->cur, k->st); if (k->stroke && k->half > 0.6f) disc28(k, k->st, k->half); } k->in = 0; }
static HRESULT WINAPI k_close(SH *k) { (void)k; return S_OK; }
static void *const V_SH[] = { (void *)k_qi, (void *)k_add, (void *)k_rel, (void *)k_mode, (void *)k_flags, (void *)k_begin, (void *)k_lines, (void *)k_curves, (void *)k_end, (void *)k_close };
static void full28(const RT *r, float *m) { float s[6]; memcpy(s, ONE28, 24); if (!r->unit) { s[0] = r->dx / 96; s[3] = r->dy / 96; } mul28(r->m, s, m); }          /* from the program's units to pixels */
static void sh28(const RT *r, SH *s) { memset(s, 0, sizeof *s); s->v = V_SH; s->ref = 1; full28(r, s->m); }
static void strk28(SH *s, float w) { float z = (float)sqrt(fabs(s->m[0] * s->m[3] - s->m[1] * s->m[2])); s->stroke = 1; s->mode = 1; s->half = w * z / 2; if (s->half < 0.35f) s->half = 0.35f; }
static void clip28(const RT *r, RECT *q) { q->left = q->top = 0; q->right = r->w; q->bottom = r->hh; if (r->nc) *q = r->c[r->nc - 1]; }
typedef struct { float x; int d; } CX;
typedef void (*ROW28)(void *ctx, int y, int x0, int x1, const unsigned short *cov);         /* cov: 0 to 256 */
static void scan28(const SH *s, const RECT *clip, int sharp, ROW28 fn, void *ctx)
{
    float ya = 1e9f, yb = -1e9f; int i, y, w = clip->right - clip->left, sub; unsigned short *acc; CX *x; int cap = 256; if (w <= 0 || !s->n) return;
    for (i = 0; i < s->n; i++) { const ED *e = &s->e[i]; if (e->y0 < ya) ya = e->y0; if (e->y1 < ya) ya = e->y1; if (e->y0 > yb) yb = e->y0; if (e->y1 > yb) yb = e->y1; }
    if (ya < clip->top) ya = (float)clip->top; if (yb > clip->bottom) yb = (float)clip->bottom; if (!(ya < yb)) return; acc = (unsigned short *)mem28((DWORD)(w + 2) * 2); x = (CX *)mem28(cap * sizeof *x); if (!acc || !x) { free28(acc); free28(x); return; }
    for (y = (int)floor(ya); y < (int)ceil(yb); y++) {
        int lo = w, hi = 0; for (sub = 0; sub < 4; sub++) {
            float yy = y + (sharp ? 0.5f : (sub + 0.5f) / 4); int n = 0, wind = 0;
            for (i = 0; i < s->n; i++) { const ED *e = &s->e[i]; float t; int d = 1; float a0 = e->y0, a1 = e->y1; if (a0 > a1) { a0 = e->y1; a1 = e->y0; d = -1; } if (yy < a0 || yy >= a1) continue; t = (yy - e->y0) / (e->y1 - e->y0); if (n >= cap) { CX *q = (CX *)mem28(cap * 2 * sizeof *q); if (!q) break; memcpy(q, x, cap * sizeof *q); free28(x); x = q; cap *= 2; } { float v = e->x0 + (e->x1 - e->x0) * t - clip->left; int j = n++; while (j > 0 && x[j - 1].x > v) { x[j] = x[j - 1]; j--; } x[j].x = v; x[j].d = d; } }
            for (i = 0; i + 1 < n; i++) {
                float a, b; int ia, ib, k; wind += x[i].d; if (s->mode ? !wind : !((i + 1) & 1)) continue; a = x[i].x; b = x[i + 1].x; if (sharp) { a = (float)floor(a + 0.5f); b = (float)floor(b + 0.5f); } if (a < 0) a = 0; if (b > w) b = (float)w; if (a >= b) continue; ia = (int)a; ib = (int)b; if (ia < lo) lo = ia; if (ib + 1 > hi) hi = ib + 1;
                if (ia == ib) acc[ia] = (unsigned short)(acc[ia] + (int)((b - a) * 64 + 0.5f)); else { acc[ia] = (unsigned short)(acc[ia] + (int)((ia + 1 - a) * 64 + 0.5f)); for (k = ia + 1; k < ib; k++) acc[k] = (unsigned short)(acc[k] + 64); acc[ib] = (unsigned short)(acc[ib] + (int)((b - ib) * 64 + 0.5f)); }
            }
        }
        if (hi > w) hi = w; if (lo < hi) { fn(ctx, y, clip->left + lo, clip->left + hi, acc + lo); memset(acc + lo, 0, (hi - lo + 1) * 2); }
    }
    free28(acc); free28(x);
}
typedef struct { RT *r; PT28 *p; const unsigned short *lut; PT28 *mask; } FI;
static void fill_row(void *c, int y, int x0, int x1, const unsigned short *cov)
{
    FI *f = (FI *)c; DWORD *d = f->r->px + (DWORD)y * f->r->w; int x, solid = f->p->kind == K_SOLID; DWORD k = f->p->c;
    for (x = x0; x < x1; x++) { int a = cov[x - x0]; DWORD q; if (!a) continue; if (a > 256) a = 256; if (f->lut) a = f->lut[a]; q = solid ? k : paint28(f->p, x, y); if (f->mask) q = scale28(q, (int)(paint28(f->mask, x, y) >> 24)); if (a >= 256) over28(&d[x], q); else over28(&d[x], scale28(q, a - (a >> 8))); }
}
static void far28(RT *r, float x, float y) { if (x < r->bb[0]) r->bb[0] = x; if (y < r->bb[1]) r->bb[1] = y; if (x > r->bb[2]) r->bb[2] = x; if (y > r->bb[3]) r->bb[3] = y; }
static void put28(RT *r, SH *s, BR *b, BR *mask, int sharp) { PT28 *p; FI f; RECT c; if (r->probe) { int i; for (i = 0; i < s->n; i++) { far28(r, s->e[i].x0, s->e[i].y0); far28(r, s->e[i].x1, s->e[i].y1); } free28(s->e); s->e = NULL; return; } p = (PT28 *)mem28(2 * sizeof *p); if (p && r->px) { ready28(r, b, 1, p); f.r = r; f.p = p; f.lut = NULL; f.mask = NULL; if (mask) { ready28(r, mask, 1, p + 1); f.mask = p + 1; } clip28(r, &c); scan28(s, &c, sharp, fill_row, &f); } free28(p); free28(s->e); s->e = NULL; }

/* ---- drawing ---------------------------------------------------------------------------------------------------------- */
#define ALIAS (r->aa == 1)
static void rectpath(SH *s, const float *q) { P2 a[3]; k_begin(s, q[0], q[1], 0); a[0].x = q[2]; a[0].y = q[1]; a[1].x = q[2]; a[1].y = q[3]; a[2].x = q[0]; a[2].y = q[3]; k_lines(s, a, 3); k_end(s, 1); }
static void roundpath(SH *s, const float *q, float rx, float ry)
{
    P2 c[3]; float k = 0.44771525f, w = (q[2] - q[0]) / 2, h = (q[3] - q[1]) / 2; if (rx > w) rx = w; if (ry > h) ry = h; if (rx <= 0 || ry <= 0) { rectpath(s, q); return; }
#define LN(X, Y) { P2 l; l.x = (X); l.y = (Y); k_lines(s, &l, 1); }
#define CV(a, b, d, e, f, g) { c[0].x = (a); c[0].y = (b); c[1].x = (d); c[1].y = (e); c[2].x = (f); c[2].y = (g); k_curves(s, c, 1); }
    k_begin(s, q[0] + rx, q[1], 0); LN(q[2] - rx, q[1]); CV(q[2] - rx * k, q[1], q[2], q[1] + ry * k, q[2], q[1] + ry); LN(q[2], q[3] - ry); CV(q[2], q[3] - ry * k, q[2] - rx * k, q[3], q[2] - rx, q[3]); LN(q[0] + rx, q[3]); CV(q[0] + rx * k, q[3], q[0], q[3] - ry * k, q[0], q[3] - ry); LN(q[0], q[1] + ry); CV(q[0], q[1] + ry * k, q[0] + rx * k, q[1], q[0] + rx, q[1]); k_end(s, 1);
}
static void WINAPI r_line(RT *r, P2 a, P2 b, BR *br, float w, void *st) { SH s; (void)st; if (!br) return; sh28(r, &s); strk28(&s, w); k_begin(&s, a.x, a.y, 0); a = at28(s.m, b.x, b.y); piece28(&s, s.cur, a); put28(r, &s, br, NULL, ALIAS); }
static void WINAPI r_rect(RT *r, const float *q, BR *b, float w, void *st) { SH s; float o[4], i[4], h = w / 2; (void)st; if (!b) return; sh28(r, &s); o[0] = q[0] - h; o[1] = q[1] - h; o[2] = q[2] + h; o[3] = q[3] + h; i[0] = q[0] + h; i[1] = q[1] + h; i[2] = q[2] - h; i[3] = q[3] - h; rectpath(&s, o); if (i[0] < i[2] && i[1] < i[3]) rectpath(&s, i); put28(r, &s, b, NULL, ALIAS); }
static void WINAPI r_frect(RT *r, const float *q, BR *b) { SH s; if (!b) return; sh28(r, &s); rectpath(&s, q); put28(r, &s, b, NULL, ALIAS); }
static void WINAPI r_round(RT *r, const float *q, BR *b, float w, void *st) { SH s; float o[4], i[4], h = w / 2; (void)st; if (!b) return; sh28(r, &s); o[0] = q[0] - h; o[1] = q[1] - h; o[2] = q[2] + h; o[3] = q[3] + h; i[0] = q[0] + h; i[1] = q[1] + h; i[2] = q[2] - h; i[3] = q[3] - h; roundpath(&s, o, q[4] + h, q[5] + h); if (i[0] < i[2] && i[1] < i[3]) roundpath(&s, i, q[4] - h, q[5] - h); put28(r, &s, b, NULL, ALIAS); }
static void WINAPI r_fround(RT *r, const float *q, BR *b) { SH s; if (!b) return; sh28(r, &s); roundpath(&s, q, q[4], q[5]); put28(r, &s, b, NULL, ALIAS); }
static void ell28(const float *e, float d, float *q) { q[0] = e[0] - e[2] - d; q[1] = e[1] - e[3] - d; q[2] = e[0] + e[2] + d; q[3] = e[1] + e[3] + d; }
static void WINAPI r_ell(RT *r, const float *e, BR *b, float w, void *st) { SH s; float q[4]; (void)st; if (!b) return; sh28(r, &s); ell28(e, w / 2, q); roundpath(&s, q, 1e6f, 1e6f); ell28(e, -w / 2, q); if (q[0] < q[2] && q[1] < q[3]) roundpath(&s, q, 1e6f, 1e6f); put28(r, &s, b, NULL, ALIAS); }
static void WINAPI r_fell(RT *r, const float *e, BR *b) { SH s; float q[4]; if (!b) return; sh28(r, &s); ell28(e, 0, q); roundpath(&s, q, 1e6f, 1e6f); put28(r, &s, b, NULL, ALIAS); }
static void geo28(void *g, SH *s) { ((HRESULT (WINAPI *)(void *, int, const float *, float, void *))VT28(g, 9))(g, 0, NULL, 0.25f, s); }           /* Simplify */
static void WINAPI r_geo(RT *r, void *g, BR *b, float w, void *st) { SH s; (void)st; if (!g || !b) return; sh28(r, &s); strk28(&s, w); geo28(g, &s); s.mode = 1; put28(r, &s, b, NULL, ALIAS); }
static void WINAPI r_fgeo(RT *r, void *g, BR *b, BR *op) { SH s; if (!g || !b) return; sh28(r, &s); geo28(g, &s); put28(r, &s, b, op, ALIAS); }
static void WINAPI r_mesh(RT *r, void *m, BR *b) { (void)r; (void)m; (void)b; }
static void WINAPI r_bitmap(RT *r, BMP *b, const float *dst, float op, int ip, const float *src)
{
    float d[4], q[4], m[6], v[6], t[6]; RECT c; int x, y; P2 a[4]; float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f; if (!b || !b->px || (!r->px && !r->probe)) return; if (src) memcpy(q, src, 16); else { q[0] = q[1] = 0; q[2] = b->w * 96 / b->dx; q[3] = b->h_ * 96 / b->dy; } if (dst) memcpy(d, dst, 16); else { d[0] = d[1] = 0; d[2] = q[2] - q[0]; d[3] = q[3] - q[1]; }
    if (d[2] <= d[0] || d[3] <= d[1] || q[2] <= q[0] || q[3] <= q[1]) return; full28(r, m); a[0] = at28(m, d[0], d[1]); a[1] = at28(m, d[2], d[1]); a[2] = at28(m, d[2], d[3]); a[3] = at28(m, d[0], d[3]); for (x = 0; x < 4; x++) { if (a[x].x < x0) x0 = a[x].x; if (a[x].x > x1) x1 = a[x].x; if (a[x].y < y0) y0 = a[x].y; if (a[x].y > y1) y1 = a[x].y; }
    if (r->probe) { far28(r, x0, y0); far28(r, x1, y1); return; } if (!inv28(m, v)) return; memset(t, 0, 24); t[0] = (q[2] - q[0]) / (d[2] - d[0]) * b->dx / 96; t[3] = (q[3] - q[1]) / (d[3] - d[1]) * b->dy / 96; t[4] = q[0] * b->dx / 96 - d[0] * t[0]; t[5] = q[1] * b->dy / 96 - d[1] * t[3]; mul28(v, t, v); clip28(r, &c); x = (int)floor(x0 + 0.5f); if (x > c.left) c.left = x; x = (int)floor(x1 + 0.5f); if (x < c.right) c.right = x; y = (int)floor(y0 + 0.5f); if (y > c.top) c.top = y; y = (int)floor(y1 + 0.5f); if (y < c.bottom) c.bottom = y;
    { int one = fabs(v[0] - 1) < 1e-4 && fabs(v[3] - 1) < 1e-4 && fabs(v[1]) < 1e-5 && fabs(v[2]) < 1e-5, k = cl28(op); float ex0 = (float)floor(q[0] * b->dx / 96), ey0 = (float)floor(q[1] * b->dy / 96), ex1 = (float)ceil(q[2] * b->dx / 96), ey1 = (float)ceil(q[3] * b->dy / 96);
      for (y = c.top; y < c.bottom; y++) { DWORD *o = r->px + (DWORD)y * r->w; for (x = c.left; x < c.right; x++) { P2 p = at28(v, x + 0.5f, y + 0.5f); DWORD s; if (p.x < ex0 || p.y < ey0 || p.x > ex1 || p.y > ey1) continue; s = pixel28(b, p.x, p.y, 0, 0, ip && !one); if (k < 255) s = scale28(s, k); over28(&o[x], s); } } }
}
static void WINAPI r_mask(RT *r, BMP *b, BR *br, int c, const float *dst, const float *src) { BR t; (void)c; if (!b || !br) return; if (br->h.kind == K_SOLID) { BMP n = *b; DWORD i, z = (DWORD)b->w * b->h_, k = pre28(&br->c, br->op); if ((n.px = (DWORD *)mem28(z * 4)) == NULL) return; for (i = 0; i < z; i++) n.px[i] = scale28(k, (int)(b->px[i] >> 24)); r_bitmap(r, &n, dst, 1, 1, src); free28(n.px); } (void)t; }

/* ---- texts -------------------------------------------------------------------------------------------------------------- */
typedef struct { void *face; float em; const WORD *id; const float *adv; const P2 *off; int side; UINT bidi; } RUNX;
typedef struct { void *face; float em; UINT n; const WORD *id; const float *adv; const P2 *off; BOOL side; UINT bidi; } GRUN;          /* DWRITE_GLYPH_RUN */
typedef struct { void *face; WORD id; BYTE ph; float em, sx; int x, y, w, h; BYTE *b; } GC28;
static GC28 g_gc[512]; static CRITICAL_SECTION g_cs28; static volatile LONG g_csok28;
static void lock28(void) { static LONG first; if (g_csok28 != 2) { if (!InterlockedExchange(&first, 1)) { InitializeCriticalSection(&g_cs28); g_csok28 = 2; } while (g_csok28 != 2) Sleep(1); } EnterCriticalSection(&g_cs28); }
static void levels28(const BR *b, unsigned short *l)         /* what is covered: how much of the colour */
{
    float f = 0, k, t; int i; if (b->h.kind == K_SOLID) f = b->c.r * 0.30f + b->c.g * 0.59f + b->c.b * 0.11f; k = 3 - 4 * f; if (k < 0) k = 0; if (k > 1) k = 1;
    for (i = 0; i <= 256; i++) { float a = i / 256.0f; a = a * (k + 1) / (a * k + 1); t = a + a * (1 - a) * ((0.1469f * f - 0.8911f) * a + (1.4644f * f - 0.3234f)); l[i] = (unsigned short)(t < 0 ? 0 : t > 1 ? 256 : (int)(t * 256 + 0.5f)); }
}
typedef struct { BYTE *b; int w, x, y; } GR;
static void glyph_row(void *c, int y, int x0, int x1, const unsigned short *cov) { GR *g = (GR *)c; int x; for (x = x0; x < x1; x++) { int a = cov[x - x0]; g->b[(DWORD)(y - g->y) * g->w + (x - g->x)] = (BYTE)(a > 255 ? 255 : a); } }
static int outline28(void *face, float em, WORD id, int side, SH *s) { float adv = 0; HRESULT hr = ((HRESULT (WINAPI *)(void *, float, const WORD *, const float *, const P2 *, UINT, BOOL, BOOL, void *))VT28(face, 14))(face, em, &id, &adv, NULL, 1, side, FALSE, s); s->mode = 1; return SUCCEEDED(hr); }
static GC28 *glyph28(void *face, float em, float sx, WORD id, int ph)         /* a letter as it is covered, from the outline; sx: how much wider */
{
    DWORD k = ((DWORD)face >> 4) * 31 + id * 7 + (DWORD)(em * 64) * 131 + ph; GC28 *g = &g_gc[(k ^ k >> 9) & 511]; SH s; int i; float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f; RECT c; GR w;
    if (g->face == face && g->id == id && g->ph == ph && g->em == em && g->sx == sx) return g; if (g->face) { release28(g->face); free28(g->b); } memset(g, 0, sizeof *g); g->face = face; addref28(face); g->id = id; g->ph = (BYTE)ph; g->em = em; g->sx = sx;
    memset(&s, 0, sizeof s); s.v = V_SH; s.ref = 1; memcpy(s.m, ONE28, 24); s.m[0] = sx; s.m[4] = ph / 4.0f; if (!outline28(face, em, id, 0, &s) || !s.n) { free28(s.e); return g; }
    for (i = 0; i < s.n; i++) { const ED *e = &s.e[i]; if (e->x0 < x0) x0 = e->x0; if (e->x0 > x1) x1 = e->x0; if (e->y0 < y0) y0 = e->y0; if (e->y0 > y1) y1 = e->y0; } g->x = (int)floor(x0) - 1; g->y = (int)floor(y0) - 1; g->w = (int)ceil(x1) + 2 - g->x; g->h = (int)ceil(y1) + 2 - g->y;
    if (g->w > 0 && g->h > 0 && g->w < 4000 && g->h < 4000 && (g->b = (BYTE *)mem28((DWORD)g->w * g->h)) != NULL) { c.left = g->x; c.top = g->y; c.right = g->x + g->w; c.bottom = g->y + g->h; w.b = g->b; w.w = g->w; w.x = g->x; w.y = g->y; scan28(&s, &c, 0, glyph_row, &w); } free28(s.e); return g;
}
static HRESULT WINAPI n_glyphb(RT *r, float x, float y, const DWORD *g, int how, float *o);
static void WINAPI r_glyphs(RT *r, P2 at, const GRUN *g, BR *b, int measuring)
{
    float m[6], x = at.x, *own = NULL; UINT i; unsigned short l[257]; PT28 *p; RECT c; const float *adv = g ? g->adv : NULL; int plain; (void)measuring; if (r->probe) { float q[4]; if (g && g->face && g->n && SUCCEEDED(n_glyphb(r, at.x, at.y, (const DWORD *)g, 0, q)) && q[2] > q[0]) { far28(r, q[0], q[1]); far28(r, q[2], q[3]); } return; } if (!g || !g->face || !b || !g->n || !r->px || (p = (PT28 *)mem28(sizeof *p)) == NULL) return;
    if (!adv && (own = (float *)mem28(g->n * 4)) != NULL) {  /* the font's own widths */
        struct { WORD upm, a, d; short gap; WORD cap, xh; short up; WORD ut; short sp; WORD st; } fm; int *mt = (int *)mem28(g->n * 28); memset(&fm, 0, sizeof fm); ((void (WINAPI *)(void *, void *))VT28(g->face, 8))(g->face, &fm); if (mt && fm.upm && SUCCEEDED(((HRESULT (WINAPI *)(void *, const WORD *, UINT, void *, BOOL))VT28(g->face, 10))(g->face, g->id, g->n, mt, g->side))) for (i = 0; i < g->n; i++) own[i] = mt[i * 7 + 1] * g->em / fm.upm; free28(mt); adv = own;
    }
    full28(r, m); ready28(r, b, 1, p); levels28(b, l); clip28(r, &c); plain = fabs(m[1]) < 1e-5 && fabs(m[2]) < 1e-5 && m[0] > 0 && m[3] > 0 && !g->side;
    lock28(); for (i = 0; i < g->n; i++) {
        float a = adv ? adv[i] : 0, gx, gy; P2 q; if (g->bidi & 1) x -= a; gx = x + (g->off ? (g->bidi & 1 ? -g->off[i].x : g->off[i].x) : 0); gy = at.y - (g->off ? g->off[i].y : 0); q = at28(m, gx, gy); if (!(g->bidi & 1)) x += a;
        if (plain && g->em * m[3] < 200) {
            int ph, px, py, u, v; GC28 *t; float fx = (float)floor(q.x); ph = (int)((q.x - fx) * 4); px = (int)fx; py = (int)floor(q.y + 0.5f); t = glyph28(g->face, g->em * m[3], m[0] / m[3], g->id[i], ph); if (!t->b) continue;
            for (v = 0; v < t->h; v++) { int Y = py + t->y + v; const BYTE *s = t->b + (DWORD)v * t->w; DWORD *d; if (Y < c.top || Y >= c.bottom) continue; d = r->px + (DWORD)Y * r->w; for (u = 0; u < t->w; u++) if (s[u]) { int X = px + t->x + u, k; DWORD w; if (X < c.left || X >= c.right) continue; k = l[s[u] + (s[u] >> 7)]; w = p->kind == K_SOLID ? p->c : paint28(p, X, Y); over28(&d[X], k >= 256 ? w : scale28(w, k - (k >> 8))); } }
        } else { SH s; FI f; float z[6], o[6]; memcpy(o, ONE28, 24); o[4] = gx; o[5] = gy; mul28(o, m, z); memset(&s, 0, sizeof s); s.v = V_SH; s.ref = 1; memcpy(s.m, z, 24); if (outline28(g->face, g->em, g->id[i], g->side, &s)) { f.r = r; f.p = p; f.lut = l; f.mask = NULL; scan28(&s, &c, 0, fill_row, &f); } free28(s.e); }
    } LeaveCriticalSection(&g_cs28);
    free28(p); free28(own);
}
typedef struct { void *const *v; LONG ref; RT *r; BR *b; } TR28;          /* IDWriteTextRenderer: what a text layout is drawn with */
static HRESULT WINAPI t_qi(TR28 *t, const GUID *i, void **o) { (void)i; if (!o) return E_POINTER; t->ref++; *o = t; return S_OK; }
static ULONG WINAPI t_add(TR28 *t) { return (ULONG)++t->ref; }
static ULONG WINAPI t_rel(TR28 *t) { return (ULONG)--t->ref; }
static HRESULT WINAPI t_snap(TR28 *t, void *c, BOOL *b) { (void)t; (void)c; *b = FALSE; return S_OK; }
static HRESULT WINAPI t_tran(TR28 *t, void *c, float *m) { (void)c; memcpy(m, t->r->m, 24); return S_OK; }
static HRESULT WINAPI t_ppd(TR28 *t, void *c, float *f) { (void)c; *f = t->r->dx / 96; return S_OK; }
static BR *effect28(TR28 *t, void *e) { void *b = NULL; BR *q = t->b; static const GUID B = { 0x2CD906A8, 0x12E2, 0x11DC, { 0x9F, 0xED, 0x00, 0x11, 0x43, 0xA0, 0x55, 0xF9 } }; if (e && SUCCEEDED(((HRESULT (WINAPI *)(void *, const GUID *, void **))VT28(e, 0))(e, &B, &b)) && b) { if (VT28(b, 0) == (void *)o_qi) q = (BR *)b; release28(b); } return q; }
static HRESULT WINAPI t_run(TR28 *t, void *c, float x, float y, int mode, const GRUN *g, const void *d, void *e) { P2 p; (void)c; (void)d; p.x = x; p.y = y; r_glyphs(t->r, p, g, effect28(t, e), mode); return S_OK; }
static HRESULT WINAPI t_under(TR28 *t, void *c, float x, float y, const float *u, void *e) { float q[4]; (void)c; q[0] = x; q[1] = y + u[2]; q[2] = x + u[0]; q[3] = q[1] + (u[1] < 1 ? 1 : u[1]); r_frect(t->r, q, effect28(t, e)); return S_OK; }
static HRESULT WINAPI t_obj(TR28 *t, void *c, float x, float y, void *o, BOOL s, BOOL rl, void *e) { if (!o) return E_INVALIDARG; return ((HRESULT (WINAPI *)(void *, void *, void *, float, float, BOOL, BOOL, void *))VT28(o, 3))(o, c, t, x, y, s, rl, e); }
static void *const V_TR[] = { (void *)t_qi, (void *)t_add, (void *)t_rel, (void *)t_snap, (void *)t_tran, (void *)t_ppd, (void *)t_run, (void *)t_under, (void *)t_under, (void *)t_obj };
static void WINAPI r_layout(RT *r, P2 at, void *lay, BR *b, int opt) { TR28 t; (void)opt; if (!lay || !b) return; t.v = V_TR; t.ref = 1; t.r = r; t.b = b; ((HRESULT (WINAPI *)(void *, void *, void *, float, float))VT28(lay, 58))(lay, NULL, &t, at.x, at.y); }
static void WINAPI r_push(RT *r, const float *q, int mode); static void WINAPI r_pop(RT *r);
HRESULT WINAPI rex_DWriteCreateFactory(int type, const GUID *iid, void **out);
static void WINAPI r_text(RT *r, const WCHAR *s, UINT n, void *fmt, const float *q, BR *b, int opt, int mode)
{
    static const GUID I = { 0xB859EE5A, 0xD838, 0x4B5B, { 0xA2, 0xE8, 0x1A, 0xDC, 0x7D, 0x93, 0xDB, 0x48 } }; static void *f; void *l = NULL; P2 at; (void)mode; if (!s || !fmt || !q || !b) return; if (!f && (FAILED(rex_DWriteCreateFactory(0, &I, &f)) || !f)) return;
    if (FAILED(((HRESULT (WINAPI *)(void *, const WCHAR *, UINT, void *, float, float, void **))VT28(f, 18))(f, s, n, fmt, q[2] - q[0], q[3] - q[1], &l)) || !l) return; at.x = q[0]; at.y = q[1]; if (opt & 2) r_push(r, q, 0); r_layout(r, at, l, b, opt); if (opt & 2) r_pop(r); release28(l);
}

/* ---- brushes, pictures and so on ------------------------------------------------------------------------------------- */
static void WINAPI b_setop(BR *b, float f) { b->op = f; }
static void WINAPI b_setm(BR *b, const float *m) { memcpy(b->m, m ? m : ONE28, 24); }
static float WINAPI b_op(BR *b) { return b->op; }
static void WINAPI b_m(BR *b, float *m) { memcpy(m, b->m, 24); }
static void WINAPI b_setc(BR *b, const CF *c) { b->c = *c; }
static CF *WINAPI b_c(BR *b, CF *c) { *c = b->c; return c; }
static void WINAPI b_seta(BR *b, P2 p) { b->a = p; }
static void WINAPI b_setb(BR *b, P2 p) { b->b = p; }
static P2 *WINAPI b_a(BR *b, P2 *p) { *p = b->a; return p; }
static P2 *WINAPI b_b(BR *b, P2 *p) { *p = b->b; return p; }
static void WINAPI b_setrx(BR *b, float f) { b->rx = f; }
static void WINAPI b_setry(BR *b, float f) { b->ry = f; }
static float WINAPI b_rx(BR *b) { return b->rx; }
static float WINAPI b_ry(BR *b) { return b->ry; }
static void WINAPI b_st(BR *b, void **o) { addref28(b->st); *o = b->st; }
static void WINAPI b_sex(BR *b, int v) { b->ex = v; }
static void WINAPI b_sey(BR *b, int v) { b->ey = v; }
static void WINAPI b_sip(BR *b, int v) { b->ip = v; }
static void WINAPI b_sbm(BR *b, BMP *m) { addref28(m); release28(b->bm); b->bm = m; }
static int WINAPI b_ex(BR *b) { return b->ex; }
static int WINAPI b_ey(BR *b) { return b->ey; }
static int WINAPI b_ip(BR *b) { return b->ip; }
static void WINAPI b_bm(BR *b, void **o) { addref28(b->bm); *o = b->bm; }
#define BASE28 (void *)o_qi, (void *)o_add, (void *)o_rel, (void *)o_fac
#define BRUSH28 BASE28, (void *)b_setop, (void *)b_setm, (void *)b_op, (void *)b_m
static void *const V_SOLID[] = { BRUSH28, (void *)b_setc, (void *)b_c };
static void *const V_LIN[] = { BRUSH28, (void *)b_seta, (void *)b_setb, (void *)b_a, (void *)b_b, (void *)b_st };
static void *const V_RAD[] = { BRUSH28, (void *)b_seta, (void *)b_setb, (void *)b_setrx, (void *)b_setry, (void *)b_a, (void *)b_b, (void *)b_rx, (void *)b_ry, (void *)b_st };
static void WINAPI b_sip1(BR *b, int v); static int WINAPI b_gip1(BR *b); static void WINAPI t_get1(STOPS *q, void *o, UINT n); static int WINAPI t_one(STOPS *q); static int WINAPI t_two(STOPS *q); static int WINAPI t_zero(STOPS *q);
static void *const V_PICB[] = { BRUSH28, (void *)b_sex, (void *)b_sey, (void *)b_sip, (void *)b_sbm, (void *)b_ex, (void *)b_ey, (void *)b_ip, (void *)b_bm, (void *)b_sip1, (void *)b_gip1 };
static UINT WINAPI s_n(STOPS *s) { return (UINT)s->n; }
static void WINAPI s_get(STOPS *s, void *o, UINT n) { UINT i; if (n > (UINT)s->n) { memset((BYTE *)o + s->n * 20, 0, (n - s->n) * 20); n = (UINT)s->n; } for (i = 0; i < n; i++) memcpy((BYTE *)o + i * 20, &s->s[i], 20); }
static int WINAPI s_gamma(STOPS *s) { (void)s; return 0; }
static int WINAPI s_ext(STOPS *s) { return s->ext; }
static void *const V_STOPS[] = { BASE28, (void *)s_n, (void *)s_get, (void *)s_gamma, (void *)s_ext, (void *)t_get1, (void *)t_one, (void *)t_two, (void *)t_one, (void *)t_zero };
static P2 *WINAPI m_size(BMP *b, P2 *p) { p->x = b->w * 96 / b->dx; p->y = b->h_ * 96 / b->dy; return p; }
static UINT *WINAPI m_psize(BMP *b, UINT *p) { p[0] = (UINT)b->w; p[1] = (UINT)b->h_; return p; }
static DWORD *WINAPI m_fmt(BMP *b, DWORD *p) { p[0] = b->fmt[0]; p[1] = b->fmt[1]; return p; }
static void WINAPI m_dpi(BMP *b, float *x, float *y) { if (x) *x = b->dx; if (y) *y = b->dy; }
static void copy28(BMP *b, const RECT *d, const BYTE *s, UINT pitch, DWORD fmt, DWORD alpha)       /* fmt: 28 RGBA, 87 BGRA, 65 A8 */
{ int x, y; for (y = d->top; y < d->bottom; y++) { DWORD *o = b->px + (DWORD)y * b->w; const BYTE *q = s + (DWORD)(y - d->top) * pitch; if (fmt == 65) { for (x = d->left; x < d->right; x++) o[x] = (DWORD)*q++ << 24; continue; } for (x = d->left; x < d->right; x++, q += 4) { DWORD v = *(const DWORD *)q; if (fmt == 28) v = (v & 0xFF00FF00UL) | (v & 0xFF) << 16 | (v >> 16 & 0xFF); if (alpha == 3) v |= 0xFF000000UL; else if (alpha == 2) v = (v & 0xFF000000UL) | (scale28(v, (int)(v >> 24)) & 0xFFFFFF); o[x] = v; } } }
static int part28(const BMP *b, const UINT *p, const UINT *src, int sw, int sh, RECT *d) { d->left = p ? (int)p[0] : 0; d->top = p ? (int)p[1] : 0; d->right = d->left + (src ? (int)(src[2] - src[0]) : sw); d->bottom = d->top + (src ? (int)(src[3] - src[1]) : sh); if (d->right > b->w) d->right = b->w; if (d->bottom > b->h_) d->bottom = b->h_; return d->left < d->right && d->top < d->bottom; }
static HRESULT WINAPI m_copyb(BMP *b, const UINT *p, BMP *s, const UINT *src) { RECT d; int y; if (!s || !s->px) return E_INVALIDARG; if (!part28(b, p, src, s->w, s->h_, &d)) return S_OK; for (y = d.top; y < d.bottom; y++) memmove(b->px + (DWORD)y * b->w + d.left, s->px + (DWORD)(y - d.top + (src ? src[1] : 0)) * s->w + (src ? src[0] : 0), (d.right - d.left) * 4); return S_OK; }
static HRESULT WINAPI m_copyrt(BMP *b, const UINT *p, RT *r, const UINT *src) { BMP t; if (!r || r->h.kind != K_RT || !r->px) return E_INVALIDARG; t.px = r->px; t.w = r->w; t.h_ = r->hh; return m_copyb(b, p, &t, src); }
static HRESULT WINAPI m_copym(BMP *b, const UINT *q, const void *s, UINT pitch) { RECT d; d.left = q ? (int)q[0] : 0; d.top = q ? (int)q[1] : 0; d.right = q ? (int)q[2] : b->w; d.bottom = q ? (int)q[3] : b->h_; if (!s || d.right > b->w || d.bottom > b->h_) return E_INVALIDARG; copy28(b, &d, (const BYTE *)s, pitch, b->fmt[0], b->fmt[1]); return S_OK; }
static void WINAPI m_ctx(BMP *b, void **o); static DWORD WINAPI m_opt(BMP *b); static HRESULT WINAPI m_surf(BMP *b, void **o); static HRESULT WINAPI m_map(BMP *b, DWORD how, DWORD *o); static HRESULT WINAPI m_unmap(BMP *b);
static void *const V_BMP[] = { BASE28, (void *)m_size, (void *)m_psize, (void *)m_fmt, (void *)m_dpi, (void *)m_copyb, (void *)m_copyrt, (void *)m_copym, (void *)m_ctx, (void *)m_opt, (void *)m_surf, (void *)m_map, (void *)m_unmap };
static P2 *WINAPI l_size(HD *h, P2 *p) { (void)h; p->x = p->y = 0; return p; }
static void *const V_LAYER[] = { BASE28, (void *)l_size };
typedef struct { HD h; DWORD d[12]; void *trp; DWORD pb, unit; } BLK;        /* antialias, text antialias, two tags, matrix */
static void WINAPI z_get(BLK *b, void *d) { memcpy(d, b->d, 48); }
static void WINAPI z_set(BLK *b, const void *d) { memcpy(b->d, d, 48); }
static void WINAPI z_sett(BLK *b, void *p) { addref28(p); release28(b->trp); b->trp = p; }
static void WINAPI z_gett(BLK *b, void **p) { addref28(b->trp); *p = b->trp; }
static void WINAPI z_get1(BLK *b, DWORD *d); static void WINAPI z_set1(BLK *b, const DWORD *d);
static void *const V_BLK[] = { BASE28, (void *)z_get, (void *)z_set, (void *)z_sett, (void *)z_gett, (void *)z_get1, (void *)z_set1 };
static void *const V_REAL28[] = { BASE28 };
HRESULT rexsh_d2_block(void *fac, const void *d, void *trp, void **out) { BLK *b; if (!out) return E_INVALIDARG; *out = b = (BLK *)make28(K_BLOCK, sizeof *b, V_BLK, fac); if (!b) return E_OUTOFMEMORY; if (d) memcpy(b->d, d, 48); else { b->d[6] = b->d[9] = 0x3F800000UL; } z_sett(b, trp); return S_OK; }

static HRESULT brush28(RT *r, int kind, void *const *v, const float *prop, BR **o) { BR *b; *o = b = (BR *)make28(kind, sizeof *b, v, r->h.fac); if (!b) return E_OUTOFMEMORY; b->op = prop ? prop[0] : 1; memcpy(b->m, prop ? prop + 1 : ONE28, 24); return S_OK; }
static BMP *bitmap28(void *fac, UINT w, UINT h, const float *prop) { BMP *b; if (!w || !h || w > 16384 || h > 16384 || (b = (BMP *)make28(K_BMP, sizeof *b, V_BMP, fac)) == NULL) return NULL; b->w = (int)w; b->h_ = (int)h; b->own = 1; b->fmt[0] = 87; b->fmt[1] = 1; b->dx = b->dy = 96; if (prop) { if (((const DWORD *)prop)[0]) b->fmt[0] = ((const DWORD *)prop)[0]; if (((const DWORD *)prop)[1]) b->fmt[1] = ((const DWORD *)prop)[1]; if (prop[2] > 0) b->dx = prop[2]; if (prop[3] > 0) b->dy = prop[3]; } if ((b->px = (DWORD *)mem28(w * h * 4)) == NULL) { o_rel(&b->h); return NULL; } return b; }
static HRESULT WINAPI r_mkbmp(RT *r, UINT w, UINT h, const void *data, UINT pitch, const float *prop, void **o) { BMP *b; RECT d; if (!o) return E_INVALIDARG; if ((*o = b = bitmap28(r->h.fac, w, h, prop)) == NULL) return E_OUTOFMEMORY; if (data) { d.left = d.top = 0; d.right = (int)w; d.bottom = (int)h; copy28(b, &d, (const BYTE *)data, pitch, b->fmt[0], b->fmt[1]); } return S_OK; }
static HRESULT WINAPI r_mkwic(RT *r, void *src, const float *prop, void **o)   /* IWICBitmapSource: GetSize 3, GetPixelFormat 4, CopyPixels 7 */
{
    UINT w = 0, h = 0, x; BMP *b; GUID f; int bpp = 32; HRESULT hr; if (!src || !o) return E_INVALIDARG; *o = NULL; hr = ((HRESULT (WINAPI *)(void *, UINT *, UINT *))VT28(src, 3))(src, &w, &h); if (FAILED(hr)) return hr; ((HRESULT (WINAPI *)(void *, GUID *))VT28(src, 4))(src, &f); x = f.Data4[7]; if (f.Data1 != 0x6FDDC324UL || (x != 0x0E && x != 0x0F && x != 0x10)) return 0x88982F80L;          /* 32 bits BGR, BGRA, PBGRA only, as Direct2D */
    if ((b = bitmap28(r->h.fac, w, h, prop)) == NULL) return E_OUTOFMEMORY; hr = ((HRESULT (WINAPI *)(void *, const void *, UINT, UINT, void *))VT28(src, 7))(src, NULL, w * 4, w * h * 4, b->px); if (FAILED(hr)) { o_rel(&b->h); return hr; } if (x == 0x0E) for (x = 0; x < w * h; x++) b->px[x] |= 0xFF000000UL; (void)bpp; *o = b; return S_OK;
}
static HRESULT WINAPI r_mkshared(RT *r, const GUID *i, void *data, const void *prop, void **o) { (void)r; (void)prop; if (o) *o = NULL; if (same28(i, &BM28) && data && VT28(data, 0) == (void *)o_qi) { addref28(data); *o = data; return S_OK; } return NOTIMPL28; }
static HRESULT WINAPI r_mkpicb(RT *r, BMP *b, const int *ex, const float *prop, void **o) { BR *q; HRESULT hr; if (!o) return E_INVALIDARG; hr = brush28(r, K_PIC, V_PICB, prop, &q); *o = q; if (q) { b_sbm(q, b); if (ex) { q->ex = ex[0]; q->ey = ex[1]; q->ip = ex[2]; } else q->ip = 1; } return hr; }
static HRESULT WINAPI r_mksolid(RT *r, const CF *c, const float *prop, void **o) { BR *q; HRESULT hr; if (!o || !c) return E_INVALIDARG; hr = brush28(r, K_SOLID, V_SOLID, prop, &q); *o = q; if (q) q->c = *c; return hr; }
static HRESULT WINAPI r_mkstops(RT *r, const void *s, UINT n, int gamma, int ext, void **o) { STOPS *q; UINT i; (void)gamma; if (!o || !s || !n) return E_INVALIDARG; *o = q = (STOPS *)make28(K_STOPS, sizeof *q, V_STOPS, r->h.fac); if (!q) return E_OUTOFMEMORY; if (n > 64) n = 64; q->ext = ext; for (i = 0; i < n; i++) { int j = q->n++; memcpy(&q->s[j], (const BYTE *)s + i * 20, 20); while (j > 0 && q->s[j - 1].at > q->s[j].at) { BYTE t[20]; memcpy(t, &q->s[j], 20); memcpy(&q->s[j], &q->s[j - 1], 20); memcpy(&q->s[j - 1], t, 20); j--; } } return S_OK; }
static HRESULT WINAPI r_mklin(RT *r, const P2 *p, const float *prop, STOPS *s, void **o) { BR *q; HRESULT hr; if (!o || !p || !s) return E_INVALIDARG; hr = brush28(r, K_LIN, V_LIN, prop, &q); *o = q; if (q) { q->a = p[0]; q->b = p[1]; q->st = s; addref28(s); } return hr; }
static HRESULT WINAPI r_mkrad(RT *r, const float *p, const float *prop, STOPS *s, void **o) { BR *q; HRESULT hr; if (!o || !p || !s) return E_INVALIDARG; hr = brush28(r, K_RAD, V_RAD, prop, &q); *o = q; if (q) { memcpy(&q->a, p, 16); q->rx = p[4]; q->ry = p[5]; q->st = s; addref28(s); } return hr; }
static RT *target28(void *fac, int type, const float *prop);
static HRESULT size28(RT *r, int w, int h)
{ if (w < 1) w = 1; if (h < 1) h = 1; if (r->px && r->w == w && r->hh == h) return S_OK; if (w > 16384 || h > 16384) return E_INVALIDARG; free28(r->px); r->w = w; r->hh = h; r->nc = 0; r->px = (DWORD *)mem28((DWORD)w * h * 4); return r->px ? S_OK : E_OUTOFMEMORY; }
static HRESULT WINAPI r_mkcomp(RT *r, const float *s, const UINT *ps, const DWORD *fmt, int opt, void **o)
{ RT *t; HRESULT hr; float w = s ? s[0] : r->w * 96 / r->dx, h = s ? s[1] : r->hh * 96 / r->dy; int pw = ps ? (int)ps[0] : (int)ceil(w * r->dx / 96), ph = ps ? (int)ps[1] : (int)ceil(h * r->dy / 96); (void)opt; if (!o) return E_INVALIDARG; if ((*o = t = target28(r->h.fac, 2, NULL)) == NULL) return E_OUTOFMEMORY; if (fmt && fmt[0]) memcpy(t->fmt, fmt, 8); else { t->fmt[0] = 87; t->fmt[1] = 1; } t->dx = s && ps && w > 0 ? pw * 96 / w : r->dx; t->dy = s && ps && h > 0 ? ph * 96 / h : r->dy; hr = size28(t, pw, ph); if (FAILED(hr)) { o_rel(&t->h); *o = NULL; } return hr; }
static HRESULT WINAPI r_mklayer(RT *r, const float *s, void **o) { (void)s; if (!o) return E_INVALIDARG; *o = make28(K_LAYER, sizeof(HD), V_LAYER, r->h.fac); return *o ? S_OK : E_OUTOFMEMORY; }
static HRESULT WINAPI r_mkmesh(RT *r, void **o) { (void)r; if (o) *o = NULL; return NOTIMPL28; }
static void WINAPI r_setm(RT *r, const float *m) { memcpy(r->m, m, 24); }
static void WINAPI r_getm(RT *r, float *m) { memcpy(m, r->m, 24); }
static void WINAPI r_setaa(RT *r, int v) { r->aa = v; }
static int WINAPI r_getaa(RT *r) { return r->aa; }
static void WINAPI r_settaa(RT *r, int v) { r->taa = v; }
static int WINAPI r_gettaa(RT *r) { return r->taa; }
static void WINAPI r_settrp(RT *r, void *p) { addref28(p); release28(r->trp); r->trp = p; }
static void WINAPI r_gettrp(RT *r, void **p) { addref28(r->trp); *p = r->trp; }
static void WINAPI r_settags(RT *r, DWORD a, DWORD b, DWORD c, DWORD d) { r->tag[0] = a; r->tag[1] = b; r->tag[2] = c; r->tag[3] = d; }
static void WINAPI r_gettags(RT *r, DWORD *a, DWORD *b) { if (a) memcpy(a, r->tag, 8); if (b) memcpy(b, r->tag + 2, 8); }
static void WINAPI r_push(RT *r, const float *q, int mode)
{
    float m[6]; P2 a[4]; float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f; RECT c, n; int i; (void)mode; if (r->nc >= 40) return; full28(r, m); a[0] = at28(m, q[0], q[1]); a[1] = at28(m, q[2], q[1]); a[2] = at28(m, q[2], q[3]); a[3] = at28(m, q[0], q[3]); for (i = 0; i < 4; i++) { if (a[i].x < x0) x0 = a[i].x; if (a[i].x > x1) x1 = a[i].x; if (a[i].y < y0) y0 = a[i].y; if (a[i].y > y1) y1 = a[i].y; }
    if (x0 < -30000) x0 = -30000; if (y0 < -30000) y0 = -30000; if (x1 > 30000) x1 = 30000; if (y1 > 30000) y1 = 30000; clip28(r, &c); n.left = (int)floor(x0 + 0.5f); n.top = (int)floor(y0 + 0.5f); n.right = (int)floor(x1 + 0.5f); n.bottom = (int)floor(y1 + 0.5f); if (n.left < c.left) n.left = c.left; if (n.top < c.top) n.top = c.top; if (n.right > c.right) n.right = c.right; if (n.bottom > c.bottom) n.bottom = c.bottom; if (n.right < n.left) n.right = n.left; if (n.bottom < n.top) n.bottom = n.top; r->c[r->nc++] = n;
}
static void WINAPI r_pop(RT *r) { if (r->nc > (r->nl ? r->ly[r->nl - 1].nc : 0)) r->nc--; }
typedef struct { BYTE *b; int w; } MK;
static void mask_row(void *c, int y, int x0, int x1, const unsigned short *cov) { MK *k = (MK *)c; int x; for (x = x0; x < x1; x++) k->b[(DWORD)y * k->w + x] = (BYTE)(cov[x - x0] > 255 ? 255 : cov[x - x0]); }
static void WINAPI r_layer(RT *r, const float *p, void *layer)          /* D2D1_LAYER_PARAMETERS: rect 0-3, mask 4, mode 5, matrix 6-11, opacity 12, brush 13, options 14 */
{
    LY *l; RECT c; void *g; (void)layer; if (r->nl >= 8 || !p || !r->px) { r->hr = BADSTATE28; return; } l = &r->ly[r->nl]; memset(l, 0, sizeof *l); l->px = r->px; if ((r->px = (DWORD *)mem28((DWORD)r->w * r->hh * 4)) == NULL) { r->px = l->px; return; }
    r_push(r, p, 0); l->nc = r->nc; r->nl++; l->op = p[12]; l->mask = *(BR *const *)(p + 13); addref28(l->mask); clip28(r, &c); g = *(void *const *)(p + 4);
    if (g && (l->geo = (BYTE *)mem28((DWORD)r->w * r->hh)) != NULL) { SH s; MK k; sh28(r, &s); mul28(p + 6, s.m, s.m); geo28(g, &s); k.b = l->geo; k.w = r->w; scan28(&s, &c, 0, mask_row, &k); free28(s.e); }
}
static void WINAPI r_unlayer(RT *r)
{
    LY *l; RECT c; int x, y; DWORD *s, *t; PT28 *p = NULL; if (!r->nl) { r->hr = BADSTATE28; return; } l = &r->ly[--r->nl]; r->nc = l->nc; clip28(r, &c); s = r->px; t = r->px = l->px; if (l->mask && (p = (PT28 *)mem28(sizeof *p)) != NULL) ready28(r, l->mask, 1, p);
    for (y = c.top; y < c.bottom; y++) for (x = c.left; x < c.right; x++) { DWORD q = s[(DWORD)y * r->w + x]; if (!q) continue; if (l->op < 0.999f) q = scale28(q, cl28(l->op)); if (l->geo) q = scale28(q, l->geo[(DWORD)y * r->w + x]); if (p) q = scale28(q, (int)(paint28(p, x, y) >> 24)); over28(&t[(DWORD)y * r->w + x], q); }
    free28(p); free28(s); free28(l->geo); release28(l->mask); if (r->nc) r->nc--;
}
static HRESULT WINAPI r_flush(RT *r, void *a, void *b) { if (a) memset(a, 0, 8); if (b) memset(b, 0, 8); return r->hr; }
static void WINAPI r_save(RT *r, BLK *b) { if (!b) return; b->d[0] = (DWORD)r->aa; b->d[1] = (DWORD)r->taa; memcpy(b->d + 2, r->tag, 16); memcpy(b->d + 6, r->m, 24); z_sett(b, r->trp); }
static void WINAPI r_back(RT *r, BLK *b) { if (!b) return; r->aa = (int)b->d[0]; r->taa = (int)b->d[1]; memcpy(r->tag, b->d + 2, 16); memcpy(r->m, b->d + 6, 24); r_settrp(r, b->trp); }
static void WINAPI r_clear(RT *r, const CF *c) { RECT q; int x, y; CF z; DWORD v; if (r->probe) { if (c && c->a > 0) { far28(r, -4e6f, -4e6f); far28(r, 4e6f, 4e6f); } return; } memset(&z, 0, sizeof z); if (c) z = *c; if (r->fmt[1] == 3) z.a = 1; v = pre28(&z, 1); clip28(r, &q); if (r->px) for (y = q.top; y < q.bottom; y++) for (x = q.left; x < q.right; x++) r->px[(DWORD)y * r->w + x] = v; }
static void WINAPI r_begin(RT *r)
{
    r->in = 1; r->hr = S_OK; r->nc = 0; if (r->type == 1 && r->dc && r->px) {          /* what is there already stays under what is drawn */
        BITMAPINFOHEADER h; HDC d = CreateCompatibleDC(r->dc); HBITMAP bm = CreateCompatibleBitmap(r->dc, r->w, r->hh); DWORD i; if (d && bm) { HGDIOBJ o = SelectObject(d, bm); BitBlt(d, 0, 0, r->w, r->hh, r->dc, r->rc.left, r->rc.top, SRCCOPY); SelectObject(d, o); memset(&h, 0, sizeof h); h.biSize = sizeof h; h.biWidth = r->w; h.biHeight = r->hh; h.biPlanes = 1; h.biBitCount = 24; { DWORD st = ((DWORD)r->w * 3 + 3) & ~3UL; BYTE *b = (BYTE *)mem28(st * r->hh); int x, y; if (b && GetDIBits(d, bm, 0, r->hh, b, (BITMAPINFO *)&h, DIB_RGB_COLORS)) for (y = 0; y < r->hh; y++) { const BYTE *s = b + (DWORD)(r->hh - 1 - y) * st; for (x = 0; x < r->w; x++, s += 3) r->px[(DWORD)y * r->w + x] = 0xFF000000UL | (DWORD)s[2] << 16 | (DWORD)s[1] << 8 | s[0]; } free28(b); } } if (bm) DeleteObject(bm); if (d) DeleteDC(d); (void)i;
    }
}
static void show28(RT *r, HDC dc, int x0, int y0)
{
    BITMAPINFOHEADER h; DWORD st = ((DWORD)r->w * 3 + 3) & ~3UL; BYTE *b = (BYTE *)mem28(st * r->hh); int x, y; if (!b) return; memset(&h, 0, sizeof h); h.biSize = sizeof h; h.biWidth = r->w; h.biHeight = r->hh; h.biPlanes = 1; h.biBitCount = 24;
    for (y = 0; y < r->hh; y++) { BYTE *d = b + (DWORD)(r->hh - 1 - y) * st; const DWORD *s = r->px + (DWORD)y * r->w; for (x = 0; x < r->w; x++, d += 3) { DWORD c = s[x]; d[0] = (BYTE)c; d[1] = (BYTE)(c >> 8); d[2] = (BYTE)(c >> 16); } } SetDIBitsToDevice(dc, x0, y0, r->w, r->hh, 0, 0, 0, r->hh, b, (BITMAPINFO *)&h, DIB_RGB_COLORS); free28(b);
}
static HRESULT WINAPI r_end(RT *r, void *a, void *b)
{
    HRESULT hr = r->hr; r_flush(r, a, b); if (!r->in) return BADSTATE28; r->in = 0; r->hr = S_OK; while (r->nl) r_unlayer(r); if (!r->px) return S_OK;
    if (r->type == 0 && IsWindow(r->wnd)) { HDC dc = GetDC(r->wnd); show28(r, dc, 0, 0); ReleaseDC(r->wnd, dc); } else if (r->type == 1 && r->dc) show28(r, r->dc, r->rc.left, r->rc.top); return hr;
}
static DWORD *WINAPI r_fmt(RT *r, DWORD *p) { p[0] = r->fmt[0]; p[1] = r->fmt[1]; return p; }
static void WINAPI r_setdpi(RT *r, float x, float y) { r->dx = x > 0 ? x : 96; r->dy = y > 0 ? y : 96; }
static void WINAPI r_dpi(RT *r, float *x, float *y) { if (x) *x = r->dx; if (y) *y = r->dy; }
static P2 *WINAPI r_size(RT *r, P2 *p) { p->x = r->w * 96 / r->dx; p->y = r->hh * 96 / r->dy; return p; }
static UINT *WINAPI r_psize(RT *r, UINT *p) { p[0] = (UINT)r->w; p[1] = (UINT)r->hh; return p; }
static UINT WINAPI r_max(RT *r) { (void)r; return 16384; }
static BOOL WINAPI r_sup(RT *r, const DWORD *p) { (void)r; return !p || p[0] <= 1; }          /* no hardware */
static int WINAPI w_state(RT *r) { return !IsWindowVisible(r->wnd) ? 1 : 0; }
static HRESULT WINAPI w_resize(RT *r, const UINT *s) { if (!s) return E_INVALIDARG; return size28(r, (int)s[0], (int)s[1]); }
static HWND WINAPI w_hwnd(RT *r) { return r->wnd; }
static HRESULT WINAPI d_bind(RT *r, HDC dc, const RECT *q) { if (!dc || !q) return E_INVALIDARG; r->dc = dc; r->rc = *q; return size28(r, q->right - q->left, q->bottom - q->top); }
static HRESULT WINAPI c_bitmap(RT *r, void **o) { if (!o) return E_INVALIDARG; if (!r->pic) { BMP *b = (BMP *)make28(K_BMP, sizeof *b, V_BMP, r->h.fac); if (!b) return E_OUTOFMEMORY; b->w = r->w; b->h_ = r->hh; b->dx = r->dx; b->dy = r->dy; b->fmt[0] = r->fmt[0]; b->fmt[1] = r->fmt[1]; b->px = r->px; b->rt = r; o_add(&r->h); *o = b; return S_OK; } return E_FAIL; }          /* it lives with the target's pixels */
#define TARGET28 BASE28, (void *)r_mkbmp, (void *)r_mkwic, (void *)r_mkshared, (void *)r_mkpicb, (void *)r_mksolid, (void *)r_mkstops, (void *)r_mklin, (void *)r_mkrad, (void *)r_mkcomp, (void *)r_mklayer, (void *)r_mkmesh, \
    (void *)r_line, (void *)r_rect, (void *)r_frect, (void *)r_round, (void *)r_fround, (void *)r_ell, (void *)r_fell, (void *)r_geo, (void *)r_fgeo, (void *)r_mesh, (void *)r_mask, (void *)r_bitmap, (void *)r_text, (void *)r_layout, (void *)r_glyphs, (void *)r_setm, (void *)r_getm, \
    (void *)r_setaa, (void *)r_getaa, (void *)r_settaa, (void *)r_gettaa, (void *)r_settrp, (void *)r_gettrp, (void *)r_settags, (void *)r_gettags, (void *)r_layer, (void *)r_unlayer, (void *)r_flush, (void *)r_save, (void *)r_back, (void *)r_push, (void *)r_pop, (void *)r_clear, (void *)r_begin, (void *)r_end, \
    (void *)r_fmt, (void *)r_setdpi, (void *)r_dpi, (void *)r_size, (void *)r_psize, (void *)r_max, (void *)r_sup
static void *const V_HWND[] = { TARGET28, (void *)w_state, (void *)w_resize, (void *)w_hwnd };
static void *const V_DCT[] = { TARGET28, (void *)d_bind };
static void *const V_COMP[] = { TARGET28, (void *)c_bitmap };
/* ID2D1GdiInteropRenderTarget: a device context with the picture in it; what GDI draws is taken over */
#define GR28(g) ((RT *)((BYTE *)(g) - (DWORD)&((RT *)0)->gi))
static HRESULT WINAPI i_qi(void *g, const GUID *i, void **o) { return o_qi(&GR28(g)->h, i, o); }
static ULONG WINAPI i_add(void *g) { return o_add(&GR28(g)->h); }
static ULONG WINAPI i_rel(void *g) { return o_rel(&GR28(g)->h); }
static HRESULT WINAPI i_dc(void *g, int mode, HDC *o) { RT *r = GR28(g); HDC d; (void)mode; if (!o) return E_INVALIDARG; *o = NULL; if (!r->px || r->memdc) return BADSTATE28; d = GetDC(NULL); r->memdc = CreateCompatibleDC(d); r->bm = CreateCompatibleBitmap(d, r->w, r->hh); ReleaseDC(NULL, d); if (!r->memdc || !r->bm) return E_OUTOFMEMORY; SelectObject(r->memdc, r->bm); show28(r, r->memdc, 0, 0); *o = r->memdc; return S_OK; }
static HRESULT WINAPI i_reldc(void *g, const RECT *u)
{
    RT *r = GR28(g), t; (void)u; if (!r->memdc) return BADSTATE28; t = *r; t.type = 1; t.dc = r->memdc; t.rc.left = t.rc.top = 0; r_begin(&t); DeleteDC(r->memdc); DeleteObject(r->bm); r->memdc = NULL; r->bm = NULL; return S_OK;
}
static void *const V_GI[] = { (void *)i_qi, (void *)i_add, (void *)i_rel, (void *)i_dc, (void *)i_reldc };
static void rt_free(RT *r) { while (r->nl) r_unlayer(r); if (r->memdc) DeleteDC(r->memdc); if (r->bm) DeleteObject(r->bm); release28(r->trp); free28(r->px); }
static RT *target28(void *fac, int type, const float *prop)  /* D2D1_RENDER_TARGET_PROPERTIES: type, format, alpha, dpi x, dpi y, usage, level */
{ RT *r = (RT *)make28(K_RT, sizeof *r, type == 0 ? V_HWND : type == 1 ? V_DCT : V_COMP, fac); if (!r) return NULL; r->gi = V_GI; r->type = type; memcpy(r->m, ONE28, 24); r->dx = prop && prop[3] > 0 ? prop[3] : 96; r->dy = prop && prop[4] > 0 ? prop[4] : 96; r->fmt[0] = prop && ((const DWORD *)prop)[1] ? ((const DWORD *)prop)[1] : 87; r->fmt[1] = prop && ((const DWORD *)prop)[2] ? ((const DWORD *)prop)[2] : type == 1 ? 1 : 3; return r; }
HRESULT rexsh_d2_hwnd(void *fac, const void *prop, const DWORD *hp, void **o)          /* D2D1_HWND_RENDER_TARGET_PROPERTIES: window, size, present options */
{ RT *r; HRESULT hr; RECT q; if (!o || !hp) return E_INVALIDARG; *o = NULL; if (!IsWindow((HWND)hp[0])) return E_INVALIDARG; if ((r = target28(fac, 0, (const float *)prop)) == NULL) return E_OUTOFMEMORY; r->wnd = (HWND)hp[0]; GetClientRect(r->wnd, &q); hr = size28(r, hp[1] ? (int)hp[1] : q.right, hp[2] ? (int)hp[2] : q.bottom); if (FAILED(hr)) { o_rel(&r->h); return hr; } *o = r; return S_OK; }
HRESULT rexsh_d2_dc(void *fac, const void *prop, void **o) { if (!o) return E_INVALIDARG; *o = target28(fac, 1, (const float *)prop); return *o ? S_OK : E_OUTOFMEMORY; }

/* ---- Direct2D 1.1: a device, a device context that draws into pictures, also those of DXGI ------------------------------
 * The picture of a DXGI surface is copied in when it becomes the target and back
 * when a drawing ends: the Direct3D here keeps it in memory as well.
 * Not there: printing, colour contexts, meta files. */
typedef struct { HD h; IUnknown *dxgi; DWORD mem[2]; int prio; } DEV28;
typedef struct { int pitch; BYTE *bits; int w, h; DWORD fmt; } BITS28;
static const GUID DV28 = { 0x47DD575D, 0xAC05, 0x4CDD, { 0x80, 0x49, 0x9B, 0x02, 0xCD, 0x16, 0xF4, 0x4C } }, DV128 = { 0xD21768E1, 0x23A4, 0x4823, { 0xA1, 0x4B, 0x7C, 0x3E, 0xBA, 0x85, 0xD6, 0x58 } }, CX28 = { 0xE8F7FE7A, 0x191C, 0x466D, { 0xAD, 0x95, 0x97, 0x56, 0x78, 0xBD, 0xA9, 0x98 } }, CX128 = { 0xD37F57E4, 0x6908, 0x459F, { 0xA1, 0x99, 0xE7, 0x2F, 0x24, 0xF7, 0x99, 0x87 } },
    BM128 = { 0xA898A84C, 0x3873, 0x4588, { 0xB0, 0x8B, 0xEB, 0xBF, 0x97, 0x8D, 0xF0, 0x41 } }, BB128 = { 0x41343A53, 0xE41A, 0x49A2, { 0x91, 0xCD, 0x21, 0x79, 0x3B, 0xBB, 0x62, 0xE5 } }, SC128 = { 0xAE1572F4, 0x5DD0, 0x4777, { 0x99, 0x8B, 0x92, 0x79, 0x47, 0x2A, 0xE6, 0x3B } }, SB128 = { 0x689F1F85, 0xC72E, 0x4E33, { 0x8F, 0x19, 0x85, 0x75, 0x4E, 0xFD, 0x5A, 0xCE } },
    SURF28 = { 0xCAFCB56C, 0x6AC3, 0x4889, { 0xBF, 0x47, 0x9E, 0x23, 0xBB, 0xD2, 0x60, 0xEC } }, DXD28 = { 0x54EC77FA, 0x1377, 0x44E6, { 0x8C, 0x32, 0x88, 0xFD, 0x5F, 0x44, 0xC8, 0x4C } }, REAL28 = { 0xA16907D7, 0xBC02, 0x4801, { 0x99, 0xE8, 0x8C, 0xF7, 0xF4, 0x85, 0xF7, 0x74 } };
static const GUID CL28 = { 0xB4F34A19, 0x2383, 0x4D76, { 0x94, 0xF6, 0xEC, 0x34, 0x36, 0x57, 0xC3, 0xDC } }, IB28 = { 0xFE9E984D, 0x3F95, 0x407C, { 0xB5, 0xDB, 0xCB, 0x94, 0xD4, 0xE8, 0xF8, 0x7C } };
static int more28(const HD *o, const GUID *i)                /* interfaces of 1.1 (o_qi) */
{
    switch (o->kind) {
    case K_RT: return ((const RT *)o)->type == 3 && (same28(i, &CX28) || same28(i, &CX128)); case K_BMP: return same28(i, &BM128); case K_PIC: return same28(i, ((const BR *)o)->img ? &IB28 : &BB128);
    case K_STOPS: return same28(i, &SC128); case K_BLOCK: return same28(i, &SB128); case K_DEV: return same28(i, &DV28) || same28(i, &DV128); case K_REAL: return same28(i, &REAL28); case K_CMD: return same28(i, &IM28) || same28(i, &CL28);
    } return 0;
}
static int bits28(IUnknown *surf, int changed, BITS28 *b)
{ typedef int (WINAPI *P)(IUnknown *, int, BITS28 *); static P p; if (!p) p = (P)rexsh_dx11("RexDxgiBits"); return p && p(surf, changed, b); }
static void in28(BMP *b) { BITS28 s; RECT d; if (!b->surf || !b->px || !bits28(b->surf, 0, &s)) return; d.left = d.top = 0; d.right = s.w < b->w ? s.w : b->w; d.bottom = s.h < b->h_ ? s.h : b->h_; copy28(b, &d, s.bits, (UINT)s.pitch, s.fmt == 28 || s.fmt == 29 ? 28 : 87, b->fmt[1]); }
static void out28(BMP *b)
{
    BITS28 s; int x, y, w, h; if (!b || !b->surf || !b->px || !bits28(b->surf, 1, &s)) return; w = s.w < b->w ? s.w : b->w; h = s.h < b->h_ ? s.h : b->h_;
    for (y = 0; y < h; y++) { const DWORD *q = b->px + (DWORD)y * b->w; DWORD *o = (DWORD *)(s.bits + y * s.pitch); if (s.fmt == 28 || s.fmt == 29) for (x = 0; x < w; x++) o[x] = (q[x] & 0xFF00FF00UL) | (q[x] & 0xFF) << 16 | (q[x] >> 16 & 0xFF); else memcpy(o, q, w * 4); }
}
static void cmdend28(struct CMD28 *c);
static void gone28(HD *o)
{ if (o->kind == K_CMD) cmdend28((struct CMD28 *)o); else if (o->kind == K_BMP) release28(((BMP *)o)->surf); else if (o->kind == K_DEV) release28(((DEV28 *)o)->dxgi); else if (o->kind == K_RT && ((RT *)o)->type == 3) { RT *r = (RT *)o; while (r->nl) r_unlayer(r); if (r->tgt) { r->px = NULL; release28(r->tgt); } release28(r->cmd); release28(r->dev); } }
/* ID2D1Bitmap1 */
static void WINAPI m_ctx(BMP *b, void **o) { (void)b; if (o) *o = NULL; }
static DWORD WINAPI m_opt(BMP *b) { return b->opt; }
static HRESULT WINAPI m_surf(BMP *b, void **o) { if (!o) return E_INVALIDARG; if ((*o = b->surf) == NULL) return (HRESULT)0x88990005L; addref28(b->surf); return S_OK; }
static HRESULT WINAPI m_map(BMP *b, DWORD how, DWORD *o) { (void)how; if (!o) return E_INVALIDARG; if (!(b->opt & 4)) return E_INVALIDARG; if (b->mapped) return BADSTATE28; in28(b); b->mapped = 1; o[0] = (DWORD)b->w * 4; o[1] = (DWORD)b->px; return S_OK; }
static HRESULT WINAPI m_unmap(BMP *b) { if (!b->mapped) return BADSTATE28; b->mapped = 0; out28(b); return S_OK; }
/* ID2D1BitmapBrush1, ID2D1GradientStopCollection1, ID2D1DrawingStateBlock1 */
static void WINAPI b_sip1(BR *b, int v) { b->ip = v; } static int WINAPI b_gip1(BR *b) { return b->ip; }
static void WINAPI t_get1(STOPS *q, void *o, UINT n) { UINT i; for (i = 0; i < n && i < (UINT)q->n; i++) memcpy((BYTE *)o + i * 20, &q->s[i], 20); }
static int WINAPI t_one(STOPS *q) { (void)q; return 1; } static int WINAPI t_two(STOPS *q) { (void)q; return 1; } static int WINAPI t_zero(STOPS *q) { (void)q; return 0; }
static void WINAPI z_get1(BLK *b, DWORD *d) { memcpy(d, b->d, 48); d[12] = b->pb; d[13] = b->unit; }
static void WINAPI z_set1(BLK *b, const DWORD *d) { memcpy(b->d, d, 48); b->pb = d[12]; b->unit = d[13]; }
HRESULT rexsh_d2_block1(void *fac, const void *d, void *trp, void **out) { HRESULT hr = rexsh_d2_block(fac, d, trp, out); if (SUCCEEDED(hr) && d) { ((BLK *)*out)->pb = ((const DWORD *)d)[12]; ((BLK *)*out)->unit = ((const DWORD *)d)[13]; } return hr; }

/* ID2D1DeviceContext */
static void take28(RT *r, BMP *b)
{
    if (b) o_add(&b->h); if (r->tgt) { out28(r->tgt); o_rel(&r->tgt->h); } r->tgt = b; r->px = NULL; r->w = r->hh = 0; r->nc = 0; if (!b) return;
    in28(b); r->px = b->px; r->w = b->w; r->hh = b->h_; r->fmt[0] = b->fmt[0]; r->fmt[1] = b->fmt[1]; r->dx = b->dx; r->dy = b->dy;
}
static void rec28(RT *r, int on);
static void WINAPI n_target(RT *r, HD *b)
{
    int cmd = b && VT28(b, 0) == (void *)o_qi && b->kind == K_CMD; if (b && !cmd && (VT28(b, 0) != (void *)o_qi || b->kind != K_BMP || !(((BMP *)b)->opt & 1))) { r->hr = E_INVALIDARG; return; }
    if (r->cmd) { rec28(r, 0); release28(r->cmd); r->cmd = NULL; } else while (r->nl) r_unlayer(r); take28(r, cmd ? NULL : (BMP *)b); if (cmd) { o_add(b); r->cmd = (struct CMD28 *)b; r->nc = r->nl = 0; r->w = r->hh = 0; r->dx = r->dy = 96; rec28(r, 1); }
}
static void WINAPI n_gettgt(RT *r, void **o) { if (!o) return; *o = r->cmd ? (void *)r->cmd : (void *)r->tgt; addref28(*o); }
static void WINAPI n_begin(RT *r) { r->in = 1; r->hr = r->tgt || r->cmd ? S_OK : BADSTATE28; r->nc = 0; if (r->tgt) in28(r->tgt); }
static HRESULT WINAPI n_flush(RT *r, void *a, void *b) { if (a) memset(a, 0, 8); if (b) memset(b, 0, 8); if (!r->nl) out28(r->tgt); return r->hr; }
static HRESULT WINAPI n_end(RT *r, void *a, void *b) { HRESULT hr; if (!r->in) return BADSTATE28; while (r->nl) r_unlayer(r); hr = n_flush(r, a, b); r->in = 0; r->hr = S_OK; return hr; }
static HRESULT WINAPI n_mkbmp(RT *r, UINT w, UINT h, const void *data, UINT pitch, const DWORD *p, void **o)          /* format, alpha, dpi, dpi, options, colour context */
{ HRESULT hr; float q[4]; if (!o) return E_INVALIDARG; if (p) { memcpy(q, p, 16); if (q[2] <= 0) q[2] = 96; if (q[3] <= 0) q[3] = 96; } hr = r_mkbmp(r, w, h, data, pitch, p ? q : NULL, o); if (SUCCEEDED(hr) && p) ((BMP *)*o)->opt = p[4]; return hr; }
static HRESULT WINAPI n_mkwic(RT *r, void *src, const DWORD *p, void **o) { HRESULT hr = r_mkwic(r, src, (const float *)p, o); if (SUCCEEDED(hr) && p) ((BMP *)*o)->opt = p[4]; return hr; }
static HRESULT WINAPI n_no3(RT *r, int a, const void *b, UINT n, void **o) { (void)r; (void)a; (void)b; (void)n; if (o) *o = NULL; return NOTIMPL28; }
/* ID2D1ImageBrush */
static void WINAPI j_img(BR *b, void *i) { addref28(i); release28(b->img); b->img = i; } static void WINAPI j_src(BR *b, const float *q) { memcpy(b->sr, q, 16); }
static void WINAPI j_gimg(BR *b, void **o) { addref28(b->img); *o = b->img; } static void WINAPI j_gsrc(BR *b, float *q) { memcpy(q, b->sr, 16); }
static void *const V_IMGB[] = { BRUSH28, (void *)j_img, (void *)b_sex, (void *)b_sey, (void *)b_sip, (void *)j_src, (void *)j_gimg, (void *)b_ex, (void *)b_ey, (void *)b_ip, (void *)j_gsrc };
static HRESULT WINAPI n_mkimgb(RT *r, void *i, const float *q, const float *prop, void **o) { BR *b; HRESULT hr; if (!o || !q) return E_INVALIDARG; hr = brush28(r, K_PIC, V_IMGB, prop, &b); *o = b; if (b) { const int *e = (const int *)(q + 4); j_img(b, i); memcpy(b->sr, q, 16); b->ex = e[0]; b->ey = e[1]; b->ip = e[2]; } return hr; }
static HRESULT WINAPI n_mkcmd(RT *r, void **o);
static HRESULT WINAPI n_no2(RT *r, const void *a, void **o) { (void)r; (void)a; if (o) *o = NULL; return NOTIMPL28; }
static HRESULT WINAPI n_mksurf(RT *r, IUnknown *u, const DWORD *p, void **o)
{
    BITS28 s; void *q; BMP *b; float f[4]; if (!u || !o) return E_INVALIDARG; *o = NULL; if (FAILED(u->lpVtbl->QueryInterface(u, (REFIID)&SURF28, &q))) return E_INVALIDARG; if (!bits28((IUnknown *)q, 0, &s) || (s.fmt != 87 && s.fmt != 88 && s.fmt != 28 && s.fmt != 91)) { release28(q); return 0x88982F80L; }
    f[0] = f[1] = 0; f[2] = f[3] = 96; if (p) memcpy(f, p, 16); if (!*(DWORD *)&f[0]) *(DWORD *)&f[0] = s.fmt; if (!*(DWORD *)&f[1]) *(DWORD *)&f[1] = s.fmt == 88 ? 3 : 1; if (f[2] <= 0) f[2] = 96; if (f[3] <= 0) f[3] = 96; if ((b = bitmap28(r->h.fac, (UINT)s.w, (UINT)s.h, f)) == NULL) { release28(q); return E_OUTOFMEMORY; } b->surf = (IUnknown *)q; b->opt = p ? p[4] : 1; in28(b); *o = b; return S_OK;
}
static HRESULT WINAPI n_effect(RT *r, const GUID *i, void **o) { return rexsh_d2_effect(r->h.fac, i, o); }
static HRESULT WINAPI n_mkstops(RT *r, const void *s, UINT n, int pre, int post, int prec, int ext, int how, void **o) { (void)pre; (void)post; (void)prec; (void)how; return r_mkstops(r, s, n, 0, ext, o); }
static HRESULT WINAPI n_mkpicb(RT *r, BMP *b, const int *ex, const float *prop, void **o) { return r_mkpicb(r, b, ex, prop, o); }
static BOOL WINAPI n_fmt(RT *r, DWORD f) { (void)r; return f == 87 || f == 28 || f == 88 || f == 65 || f == 91; }
static BOOL WINAPI n_prec(RT *r, int p) { (void)r; return p == 1 || p == 2; }
static int isbmp28(void *b) { return b && VT28(b, 0) == (void *)o_qi && ((HD *)b)->kind == K_BMP; }
static HRESULT WINAPI n_local(RT *r, BMP *b, float *o) { (void)r; if (!b || !o) return E_INVALIDARG; if (!isbmp28(b)) { IR28 q; int i; rexsh_d2_fxsize(b, &q); o[0] = (float)q.l; o[1] = (float)q.t; o[2] = (float)q.r; o[3] = (float)q.b; for (i = 0; i < 4; i++) if (o[i] <= -4e6f) o[i] = -3.4e38f; else if (o[i] >= 4e6f) o[i] = 3.4e38f; return S_OK; } o[0] = o[1] = 0; o[2] = b->w * 96 / b->dx; o[3] = b->h_ * 96 / b->dy; return S_OK; }
static HRESULT WINAPI n_world(RT *r, BMP *b, float *o)
{ float q[4]; P2 a[4]; int i; HRESULT hr = n_local(r, b, q); if (FAILED(hr)) return hr; a[0] = at28(r->m, q[0], q[1]); a[1] = at28(r->m, q[2], q[1]); a[2] = at28(r->m, q[2], q[3]); a[3] = at28(r->m, q[0], q[3]); o[0] = o[1] = 1e30f; o[2] = o[3] = -1e30f; for (i = 0; i < 4; i++) { if (a[i].x < o[0]) o[0] = a[i].x; if (a[i].y < o[1]) o[1] = a[i].y; if (a[i].x > o[2]) o[2] = a[i].x; if (a[i].y > o[3]) o[3] = a[i].y; } return S_OK; }
typedef struct { void *const *v; float b[4]; P2 at; } BS28;                    /* a sink that only looks how far it goes */
static HRESULT WINAPI e_qi(BS28 *k, const GUID *i, void **o) { (void)i; *o = k; return S_OK; } static ULONG WINAPI e_ref(BS28 *k) { (void)k; return 1; } static void WINAPI e_nop(BS28 *k, int m) { (void)k; (void)m; } static HRESULT WINAPI e_close(BS28 *k) { (void)k; return S_OK; }
static void e_pt(BS28 *k, float x, float y) { if (x < k->b[0]) k->b[0] = x; if (y < k->b[1]) k->b[1] = y; if (x > k->b[2]) k->b[2] = x; if (y > k->b[3]) k->b[3] = y; }
static void WINAPI e_begin(BS28 *k, float x, float y, int how) { (void)how; e_pt(k, x, y); } static void WINAPI e_lines(BS28 *k, const P2 *p, UINT n) { while (n--) { e_pt(k, p->x, p->y); p++; } } static void WINAPI e_curves(BS28 *k, const P2 *p, UINT n) { e_lines(k, p, n * 3); }
static void *const V_BS[] = { (void *)e_qi, (void *)e_ref, (void *)e_ref, (void *)e_nop, (void *)e_nop, (void *)e_begin, (void *)e_lines, (void *)e_curves, (void *)e_nop, (void *)e_close };
static HRESULT WINAPI n_glyphb(RT *r, float x, float y, const DWORD *g, int how, float *o)      /* DWRITE_GLYPH_RUN: face, size, count, indices, advances, offsets, sideways, bidi */
{ BS28 k; HRESULT hr; P2 a[4]; int i; float z[4]; (void)how; if (!g || !o || !g[0]) return E_INVALIDARG; k.v = V_BS; k.b[0] = k.b[1] = 1e30f; k.b[2] = k.b[3] = -1e30f; hr = ((HRESULT (WINAPI *)(void *, float, const void *, const void *, const void *, UINT, BOOL, BOOL, void *))VT28(g[0], 14))((void *)g[0], *(const float *)&g[1], (const void *)g[3], (const void *)g[4], (const void *)g[5], g[2], (BOOL)g[6], (BOOL)(g[7] & 1), &k); if (FAILED(hr)) return hr;
  if (k.b[2] < k.b[0]) { memset(o, 0, 16); return S_OK; } z[0] = k.b[0] + x; z[1] = k.b[1] + y; z[2] = k.b[2] + x; z[3] = k.b[3] + y; a[0] = at28(r->m, z[0], z[1]); a[1] = at28(r->m, z[2], z[1]); a[2] = at28(r->m, z[2], z[3]); a[3] = at28(r->m, z[0], z[3]); k.b[0] = k.b[1] = 1e30f; k.b[2] = k.b[3] = -1e30f; for (i = 0; i < 4; i++) e_pt(&k, a[i].x, a[i].y); memcpy(o, k.b, 16); return S_OK; }
static void WINAPI n_dev(RT *r, void **o) { addref28(r->dev); *o = r->dev; }
static void WINAPI n_setctl(RT *r, const DWORD *c) { memcpy(r->ctl, c, 12); } static void WINAPI n_getctl(RT *r, DWORD *c) { memcpy(c, r->ctl, 12); }
static void WINAPI n_setpb(RT *r, int v) { r->pb = v; } static int WINAPI n_getpb(RT *r) { return r->pb; }
static void WINAPI n_setunit(RT *r, int v) { r->unit = v; } static int WINAPI n_getunit(RT *r) { return r->unit; }
static void WINAPI n_glyphs(RT *r, P2 at, const void *run, const void *desc, BR *b, int how) { (void)desc; r_glyphs(r, at, run, b, how); }
static void WINAPI n_image(RT *r, HD *g, const float *at, const float *part, int ip, int comp)
{
    BMP *b = (BMP *)g; float q[4], d[4], m[6], v[6], t[6]; IR28 e, n; RECT c; P2 a[4]; BMP z; int x, y, i, all; if (!g) return;
    if (isbmp28(g) && !comp) { in28(b); n_local(r, b, q); if (part) memcpy(q, part, 16); d[0] = at ? at[0] : 0; d[1] = at ? at[1] : 0; d[2] = d[0] + q[2] - q[0]; d[3] = d[1] + q[3] - q[1]; r_bitmap(r, b, d, 1, ip, q); return; }
    rexsh_d2_fxsize(g, &e); if (part) { if (part[0] > e.l) e.l = (int)floor(part[0]); if (part[1] > e.t) e.t = (int)floor(part[1]); if (part[2] < e.r) e.r = (int)ceil(part[2]); if (part[3] < e.b) e.b = (int)ceil(part[3]); }
    memcpy(t, ONE28, 24); t[4] = (at ? at[0] : 0) - (part ? part[0] : 0); t[5] = (at ? at[1] : 0) - (part ? part[1] : 0); full28(r, m); mul28(t, m, m); if (e.r <= e.l || e.b <= e.t) { e.l = e.t = e.r = e.b = 0; }
    if (r->probe) { if (e.r > e.l) for (i = 0; i < 4; i++) { P2 o = at28(m, (float)(i & 1 ? e.r : e.l), (float)(i & 2 ? e.b : e.t)); far28(r, o.x, o.y); } return; }
    if (!r->px || !inv28(m, v)) return; clip28(r, &c); if (c.right <= c.left || c.bottom <= c.top) return; a[0] = at28(v, (float)c.left, (float)c.top); a[1] = at28(v, (float)c.right, (float)c.top); a[2] = at28(v, (float)c.right, (float)c.bottom); a[3] = at28(v, (float)c.left, (float)c.bottom);
    q[0] = q[1] = 1e30f; q[2] = q[3] = -1e30f; for (i = 0; i < 4; i++) { if (a[i].x < q[0]) q[0] = a[i].x; if (a[i].y < q[1]) q[1] = a[i].y; if (a[i].x > q[2]) q[2] = a[i].x; if (a[i].y > q[3]) q[3] = a[i].y; }
    n.l = (int)floor(q[0]) - 1; n.t = (int)floor(q[1]) - 1; n.r = (int)ceil(q[2]) + 1; n.b = (int)ceil(q[3]) + 1; if (n.l < e.l) n.l = e.l; if (n.t < e.t) n.t = e.t; if (n.r > e.r) n.r = e.r; if (n.b > e.b) n.b = e.b; memset(&z, 0, sizeof z); z.w = n.r - n.l; z.h_ = n.b - n.t; z.dx = z.dy = 96;
    if (z.w > 0 && z.h_ > 0) { if ((double)z.w * z.h_ > 64e6 || (z.px = (DWORD *)mem28((DWORD)z.w * z.h_ * 4)) == NULL) { r->hr = E_OUTOFMEMORY; return; } if (!rexsh_d2_fxbits(g, &n, z.px)) { free28(z.px); r->hr = E_FAIL; return; } }
    all = comp == 2 || comp == 3 || comp == 4 || comp == 7 || comp == 10; i = ip && !(fabs(v[0] - 1) < 1e-4 && fabs(v[3] - 1) < 1e-4 && fabs(v[1]) < 1e-5 && fabs(v[2]) < 1e-5 && fabs(v[4] - floor(v[4] + 0.5)) < 1e-3 && fabs(v[5] - floor(v[5] + 0.5)) < 1e-3);
    for (y = c.top; y < c.bottom; y++) { DWORD *o = r->px + (DWORD)y * r->w; for (x = c.left; x < c.right; x++) { P2 p = at28(v, x + 0.5f, y + 0.5f); DWORD k = 0; if (z.px && p.x >= n.l && p.y >= n.t && p.x < n.r && p.y < n.b) k = pixel28(&z, p.x - n.l, p.y - n.t, 0, 0, i); else if (!all) continue; o[x] = rexsh_d2_comp(o[x], k, comp); } }
    free28(z.px);
}
static void WINAPI n_meta(RT *r, void *m, const float *at) { (void)m; (void)at; r->hr = NOTIMPL28; }
static void WINAPI n_bitmap(RT *r, BMP *b, const float *dst, float op, int ip, const float *src, const float *persp) { (void)persp; if (b) in28(b); r_bitmap(r, b, dst, op, ip, src); }
static void WINAPI n_bitmap0(RT *r, BMP *b, const float *dst, float op, int ip, const float *src) { if (b) in28(b); r_bitmap(r, b, dst, op, ip, src); }
static HRESULT WINAPI n_inval(RT *r, void *e, UINT i, const float *q) { (void)r; (void)i; (void)q; return e ? S_OK : E_INVALIDARG; }          /* (nothing is kept here that could be out of date) */
static HRESULT WINAPI n_invn(RT *r, void *e, UINT *n) { (void)r; (void)e; if (n) *n = 0; return e ? S_OK : E_INVALIDARG; }
static HRESULT WINAPI n_need(RT *r, void *e, const float *q, const void *d, float *o, UINT n) { (void)r; (void)e; (void)q; (void)d; (void)o; (void)n; return E_INVALIDARG; }
static void WINAPI n_mask(RT *r, BMP *b, BR *br, const float *dst, const float *src) { if (b) in28(b); r_mask(r, b, br, 0, dst, src); }
/* ID2D1GeometryRealization: the geometry itself, drawn anew each time */
typedef struct { HD h; void *geo, *st; float w; int line; } REA;
static HRESULT real28(RT *r, void *g, float w, void *st, int line, void **o) { REA *k; if (!g || !o) return E_INVALIDARG; if ((*o = k = (REA *)make28(K_REAL, sizeof *k, V_REAL28, r->h.fac)) == NULL) return E_OUTOFMEMORY; k->geo = g; addref28(g); k->st = st; addref28(st); k->w = w; k->line = line; return S_OK; }
static HRESULT WINAPI n_fillr(RT *r, void *g, float tol, void **o) { (void)tol; return real28(r, g, 0, NULL, 0, o); }
static HRESULT WINAPI n_strokr(RT *r, void *g, float tol, float w, void *st, void **o) { (void)tol; return real28(r, g, w, st, 1, o); }
static void WINAPI n_drawr(RT *r, REA *k, BR *b) { if (!k || !b) return; if (k->line) r_geo(r, k->geo, b, k->w, k->st); else r_fgeo(r, k->geo, b, NULL); }
static P2 *WINAPI n_size(RT *r, P2 *p) { p->x = r->unit ? (float)r->w : r->w * 96 / r->dx; p->y = r->unit ? (float)r->hh : r->hh * 96 / r->dy; return p; }
static HRESULT WINAPI n_mkcomp(RT *r, const float *s, const UINT *ps, const DWORD *fmt, int opt, void **o) { return r_mkcomp(r, s, ps, fmt, opt, o); }
static void *const V_CX[] = { BASE28, (void *)r_mkbmp, (void *)r_mkwic, (void *)r_mkshared, (void *)r_mkpicb, (void *)r_mksolid, (void *)r_mkstops, (void *)r_mklin, (void *)r_mkrad, (void *)n_mkcomp, (void *)r_mklayer, (void *)r_mkmesh,
    (void *)r_line, (void *)r_rect, (void *)r_frect, (void *)r_round, (void *)r_fround, (void *)r_ell, (void *)r_fell, (void *)r_geo, (void *)r_fgeo, (void *)r_mesh, (void *)r_mask, (void *)n_bitmap0, (void *)r_text, (void *)r_layout, (void *)r_glyphs, (void *)r_setm, (void *)r_getm,
    (void *)r_setaa, (void *)r_getaa, (void *)r_settaa, (void *)r_gettaa, (void *)r_settrp, (void *)r_gettrp, (void *)r_settags, (void *)r_gettags, (void *)r_layer, (void *)r_unlayer, (void *)n_flush, (void *)r_save, (void *)r_back, (void *)r_push, (void *)r_pop, (void *)r_clear, (void *)n_begin, (void *)n_end,
    (void *)r_fmt, (void *)r_setdpi, (void *)r_dpi, (void *)n_size, (void *)r_psize, (void *)r_max, (void *)r_sup,
    (void *)n_mkbmp, (void *)n_mkwic, (void *)n_no3 /* CreateColorContext */, (void *)n_no2, (void *)n_no2, (void *)n_mksurf, (void *)n_effect, (void *)n_mkstops, (void *)n_mkimgb, (void *)n_mkpicb, (void *)n_mkcmd, (void *)n_fmt, (void *)n_prec, (void *)n_local, (void *)n_world, (void *)n_glyphb, (void *)n_dev, (void *)n_target, (void *)n_gettgt,
    (void *)n_setctl, (void *)n_getctl, (void *)n_setpb, (void *)n_getpb, (void *)n_setunit, (void *)n_getunit, (void *)n_glyphs, (void *)n_image, (void *)n_meta, (void *)n_bitmap, (void *)r_layer /* (options stand where the older ones do) */, (void *)n_inval, (void *)n_invn, (void *)n_inval, (void *)n_need, (void *)n_mask,
    (void *)n_fillr, (void *)n_strokr, (void *)n_drawr };
/* ---- command lists: what is drawn is written down, and drawn again where the list is ---------------------------
 * How a call is written down: 4 2 6 L places of so many floats (L: a layer's), o an object, b a brush as it is
 * now, t a text with its length next, g letters, z left out, d as it is. */
typedef struct OP28 { struct OP28 *next; int fn, n; float m[6]; int aa, taa, unit; DWORD a[10]; const char *sig; } OP28;
typedef struct CMD28 { HD h; OP28 *first, *last; int closed; } CMD28;
static const struct { short at; const char *sig; } REC28[] = { { 15, "ddddbdo" }, { 16, "4bdo" }, { 17, "4b" }, { 18, "6bdo" }, { 19, "6b" }, { 20, "4bdo" }, { 21, "4b" }, { 22, "obdo" }, { 23, "obb" }, { 25, "obd44" }, { 26, "o4dd4" }, { 27, "tdo4bdd" }, { 28, "ddobd" }, { 29, "ddgbd" }, { 40, "Lz" }, { 41, "" }, { 45, "4d" }, { 46, "" }, { 47, "4" }, { 82, "ddgzbd" }, { 83, "o24dd" }, { 85, "o4dd4z" }, { 91, "ob44" }, { 94, "ob" }, { 0, NULL } };
static void *copyof28(const void *p, DWORD n) { void *q; if (!p || (q = mem28(n)) == NULL) return NULL; memcpy(q, p, n); return q; }
static BR *brushof28(BR *b) { BR *q; if (!b || (q = (BR *)copyof28(b, sizeof *b)) == NULL) return NULL; q->h.ref = 1; addref28(q->h.fac); addref28(q->st); if (q->img) { q->bm = NULL; addref28(q->img); } else addref28(q->bm); return q; }
static void rec1(RT *r, int fn, const DWORD *a)
{
    OP28 *p; int i, k; const char *s; CMD28 *c = r->cmd; if (!c || c->closed) { r->hr = BADSTATE28; return; } for (k = 0; REC28[k].sig && REC28[k].at != fn; k++) ; if ((s = REC28[k].sig) == NULL || (p = (OP28 *)mem28(sizeof *p)) == NULL) { r->hr = E_OUTOFMEMORY; return; }
    p->fn = fn; p->sig = s; p->n = (int)strlen(s); memcpy(p->m, r->m, 24); p->aa = r->aa; p->taa = r->taa; p->unit = r->unit;
    for (i = 0; s[i]; i++) { DWORD v = a[i]; const void *q = (const void *)v; switch (s[i]) {
        case '2': v = (DWORD)copyof28(q, 8); break; case '4': v = (DWORD)copyof28(q, 16); break; case '6': v = (DWORD)copyof28(q, 24); break; case 'o': addref28((void *)v); break; case 'b': v = (DWORD)brushof28((BR *)v); break; case 't': v = (DWORD)copyof28(q, a[i + 1] * 2 + 2); break; case 'z': v = 0; break;
        case 'L': { DWORD *l = (DWORD *)copyof28(q, 60); if (l) { addref28((void *)l[4]); l[13] = (DWORD)brushof28((BR *)l[13]); } v = (DWORD)l; break; }
        case 'g': { GRUN *g = (GRUN *)copyof28(q, sizeof *g); if (g) { addref28(g->face); g->id = (const WORD *)copyof28(g->id, g->n * 2 + 2); g->adv = (const float *)copyof28(g->adv, g->n * 4 + 4); g->off = (const P2 *)copyof28(g->off, g->n * 8 + 8); } v = (DWORD)g; break; }
        } p->a[i] = v; }
    if (c->last) c->last->next = p; else c->first = p; c->last = p;
}
static void cmdend28(CMD28 *c)
{
    OP28 *p, *q; int i; for (p = c->first; p; p = q) { q = p->next; for (i = 0; p->sig[i]; i++) { DWORD v = p->a[i]; if (!v) continue; switch (p->sig[i]) { case '2': case '4': case '6': case 't': free28((void *)v); break; case 'o': case 'b': release28((void *)v); break; case 'L': release28((void *)((DWORD *)v)[4]); release28((void *)((DWORD *)v)[13]); free28((void *)v); break; case 'g': { GRUN *g = (GRUN *)v; release28(g->face); free28((void *)g->id); free28((void *)g->adv); free28((void *)g->off); free28(g); break; } } } free28(p); }
}
static void again28(CMD28 *c, RT *r, const float *m)
{
    OP28 *p; const DWORD *a; for (p = c->first; p; p = p->next) { void *f = V_CX[p->fn]; mul28(p->m, m, r->m); r->aa = p->aa; r->taa = p->taa; r->unit = p->unit; a = p->a; switch (p->n) {
        case 0: ((void (WINAPI *)(RT *))f)(r); break; case 1: ((void (WINAPI *)(RT *, DWORD))f)(r, a[0]); break; case 2: ((void (WINAPI *)(RT *, DWORD, DWORD))f)(r, a[0], a[1]); break; case 3: ((void (WINAPI *)(RT *, DWORD, DWORD, DWORD))f)(r, a[0], a[1], a[2]); break; case 4: ((void (WINAPI *)(RT *, DWORD, DWORD, DWORD, DWORD))f)(r, a[0], a[1], a[2], a[3]); break;
        case 5: ((void (WINAPI *)(RT *, DWORD, DWORD, DWORD, DWORD, DWORD))f)(r, a[0], a[1], a[2], a[3], a[4]); break; case 6: ((void (WINAPI *)(RT *, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD))f)(r, a[0], a[1], a[2], a[3], a[4], a[5]); break; case 7: ((void (WINAPI *)(RT *, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD))f)(r, a[0], a[1], a[2], a[3], a[4], a[5], a[6]); break; } }
}
#define R0(n) static void WINAPI q##n(RT *r) { rec1(r, n, NULL); }
#define R1(n) static void WINAPI q##n(RT *r, DWORD a) { rec1(r, n, &a); }
#define R2(n) static void WINAPI q##n(RT *r, DWORD a, DWORD b) { DWORD v[2]; v[0] = a; v[1] = b; rec1(r, n, v); }
#define R3(n) static void WINAPI q##n(RT *r, DWORD a, DWORD b, DWORD c) { DWORD v[3]; v[0] = a; v[1] = b; v[2] = c; rec1(r, n, v); }
#define R4(n) static void WINAPI q##n(RT *r, DWORD a, DWORD b, DWORD c, DWORD d) { DWORD v[4]; v[0] = a; v[1] = b; v[2] = c; v[3] = d; rec1(r, n, v); }
#define R5(n) static void WINAPI q##n(RT *r, DWORD a, DWORD b, DWORD c, DWORD d, DWORD e) { DWORD v[5]; v[0] = a; v[1] = b; v[2] = c; v[3] = d; v[4] = e; rec1(r, n, v); }
#define R6(n) static void WINAPI q##n(RT *r, DWORD a, DWORD b, DWORD c, DWORD d, DWORD e, DWORD f) { DWORD v[6]; v[0] = a; v[1] = b; v[2] = c; v[3] = d; v[4] = e; v[5] = f; rec1(r, n, v); }
#define R7(n) static void WINAPI q##n(RT *r, DWORD a, DWORD b, DWORD c, DWORD d, DWORD e, DWORD f, DWORD g) { DWORD v[7]; v[0] = a; v[1] = b; v[2] = c; v[3] = d; v[4] = e; v[5] = f; v[6] = g; rec1(r, n, v); }
R7(15) R4(16) R2(17) R4(18) R2(19) R4(20) R2(21) R4(22) R3(23) R5(25) R5(26) R7(27) R5(28) R5(29) R2(40) R0(41) R2(45) R0(46) R1(47) R6(82) R5(83) R6(85) R4(91) R2(94)
static void *const Q28[] = { (void *)q15, (void *)q16, (void *)q17, (void *)q18, (void *)q19, (void *)q20, (void *)q21, (void *)q22, (void *)q23, (void *)q25, (void *)q26, (void *)q27, (void *)q28, (void *)q29, (void *)q40, (void *)q41, (void *)q45, (void *)q46, (void *)q47, (void *)q82, (void *)q83, (void *)q85, (void *)q91, (void *)q94 };
static void rec28(RT *r, int on)
{ static void *v[sizeof V_CX / sizeof V_CX[0]]; int i; if (!on) { r->h.v = V_CX; return; } memcpy(v, V_CX, sizeof v); for (i = 0; REC28[i].sig; i++) v[REC28[i].at] = Q28[i]; v[86] = (void *)q40; r->h.v = v; }
static HRESULT WINAPI w_stream(CMD28 *c, void *sink) { (void)c; (void)sink; return NOTIMPL28; }
static HRESULT WINAPI w_close(CMD28 *c) { if (c->closed) return BADSTATE28; c->closed = 1; return S_OK; }
static void *const V_CMD[] = { BASE28, (void *)w_stream, (void *)w_close };
static HRESULT WINAPI n_mkcmd(RT *r, void **o) { if (!o) return E_INVALIDARG; *o = make28(K_CMD, sizeof(CMD28), V_CMD, r->h.fac); return *o ? S_OK : E_OUTOFMEMORY; }
/* for the effects: how far a bitmap or a command list goes (o NULL), or its pixels in n; 0: neither */
int rexsh_d2_src(void *img, IR28 *b, const IR28 *n, DWORD *o)
{
    HD *g = (HD *)img; int x, y, w, h; if (!g || VT28(g, 0) != (void *)o_qi) return 0;
    if (g->kind == K_BMP) { BMP *p = (BMP *)g; float fx = p->dx / 96, fy = p->dy / 96; w = (int)ceil(p->w / fx - 0.001); h = (int)ceil(p->h_ / fy - 0.001); if (b) { b->l = b->t = 0; b->r = w; b->b = h; } if (!o) return 1; in28(p); for (y = n->t; y < n->b; y++) for (x = n->l; x < n->r; x++, o++) *o = x < 0 || y < 0 || x >= w || y >= h || !p->px ? 0 : fx == 1 && fy == 1 ? p->px[(DWORD)y * p->w + x] : pixel28(p, (x + 0.5f) * fx, (y + 0.5f) * fy, 0, 0, 1); return 1; }
    if (g->kind == K_CMD) {
        CMD28 *c = (CMD28 *)g; RT *r = (RT *)mem28(sizeof *r); float m[6]; if (!r) return 0; memcpy(m, ONE28, 24); r->h.v = V_CX; r->h.ref = 1; r->h.kind = K_RT; r->h.fac = g->fac; r->type = 3; r->dx = r->dy = 96; r->fmt[0] = 87; r->fmt[1] = 1;
        if (b) { r->probe = 1; r->bb[0] = r->bb[1] = 1e30f; r->bb[2] = r->bb[3] = -1e30f; again28(c, r, m); if (r->bb[2] < r->bb[0]) b->l = b->t = b->r = b->b = 0; else { int i; for (i = 0; i < 4; i++) { float f = r->bb[i]; if (f < -4e6f) f = -4e6f; if (f > 4e6f) f = 4e6f; ((int *)b)[i] = (int)(i < 2 ? floor(f) : ceil(f)); } } }
        if (o) { r->probe = 0; r->hr = S_OK; r->nc = 0; r->w = n->r - n->l; r->hh = n->b - n->t; r->px = o; m[4] = (float)-n->l; m[5] = (float)-n->t; again28(c, r, m); while (r->nl) r_unlayer(r); } free28(r); return 1;
    } return 0;
}
int rexsh_d2_wic(void *src, int *w, int *h, DWORD **px)
{ RT r; void *b; memset(&r, 0, sizeof r); if (FAILED(r_mkwic(&r, src, NULL, &b))) return 0; *w = ((BMP *)b)->w; *h = ((BMP *)b)->h_; *px = ((BMP *)b)->px; ((BMP *)b)->own = 0; o_rel((HD *)b); return 1; }
/* ID2D1Device */
static HRESULT WINAPI v_ctx(DEV28 *d, int opt, void **o) { RT *r; (void)opt; if (!o) return E_INVALIDARG; if ((*o = r = target28(d->h.fac, 3, NULL)) == NULL) return E_OUTOFMEMORY; r->h.v = V_CX; r->dev = d; o_add(&d->h); r->aa = 0; r->fmt[0] = r->fmt[1] = 0; return S_OK; }
static HRESULT WINAPI v_print(DEV28 *d, void *a, void *b, void *c, void **o) { (void)d; (void)a; (void)b; (void)c; if (o) *o = NULL; return NOTIMPL28; }
static void WINAPI v_setmem(DEV28 *d, DWORD lo, DWORD hi) { d->mem[0] = lo; d->mem[1] = hi; } static ULONGLONG WINAPI v_getmem(DEV28 *d) { ULARGE_INTEGER u; u.LowPart = d->mem[0]; u.HighPart = d->mem[1]; return u.QuadPart; }
static void WINAPI v_clear(DEV28 *d, UINT ms) { (void)d; (void)ms; }
static int WINAPI v_getp(DEV28 *d) { return d->prio; } static void WINAPI v_setp(DEV28 *d, int p) { d->prio = p; }
static void *const V_DV[] = { BASE28, (void *)v_ctx, (void *)v_print, (void *)v_setmem, (void *)v_getmem, (void *)v_clear, (void *)v_getp, (void *)v_setp, (void *)v_ctx };
HRESULT rexsh_d2_device(void *fac, IUnknown *dxgi, void **o)
{ void *q; DEV28 *d; if (!o) return E_INVALIDARG; *o = NULL; if (!dxgi || FAILED(dxgi->lpVtbl->QueryInterface(dxgi, (REFIID)&DXD28, &q))) return E_INVALIDARG; if ((*o = d = (DEV28 *)make28(K_DEV, sizeof *d, V_DV, fac)) == NULL) { release28(q); return E_OUTOFMEMORY; } d->dxgi = (IUnknown *)q; d->mem[0] = 0x10000000UL; return S_OK; }
/* a target that draws into a surface of DXGI, as Windows 7 has it */
HRESULT rexsh_d2_dxgi(void *fac, IUnknown *surf, const void *prop, void **o)
{ RT *r; DWORD p[6]; void *b; HRESULT hr; const DWORD *q = (const DWORD *)prop; if (!o) return E_INVALIDARG; *o = NULL; if ((r = target28(fac, 3, NULL)) == NULL) return E_OUTOFMEMORY; r->h.v = V_CX; memset(p, 0, sizeof p); if (q) { p[0] = q[1]; p[1] = q[2]; p[2] = q[3]; p[3] = q[4]; } p[4] = 3; hr = n_mksurf(r, surf, p, &b); if (FAILED(hr)) { o_rel(&r->h); return hr; } take28(r, (BMP *)b); o_rel((HD *)b); *o = r; return S_OK; }
/* for REXWRT's SurfaceImageSource: the pixels of a bitmap */
int WINAPI rex_RexD2dBits(void *bm, int *o)
{ BMP *b = (BMP *)bm; if (!b || !o || VT28(b, 0) != (void *)o_qi || b->h.kind != K_BMP || !b->px) return 0; o[0] = b->w * 4; o[1] = (int)b->px; o[2] = b->w; o[3] = b->h_; o[4] = (int)b->fmt[0]; return 1; }
