/*
 * ddraw.c - RetroExtender DirectX: DirectDraw 1 to 7
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Surfaces are memory, a blit is a loop over it, and the picture goes to the
 * screen through dxscreen.c.  The display mode is never changed - Windows
 * NT 3.1 cannot - so the mode a program sets is played: its window covers the
 * screen, the primary surface has the size and depth that were asked for, and
 * it is shown enlarged by whole numbers, or fitted and filtered where that
 * would leave much of the screen black.  Without exclusive mode the primary
 * surface stands for the desktop: what is drawn on it goes to the window right
 * away.
 *
 * One object serves all versions of its interface: an interface pointer is the
 * address of a small IFC (method table, object, version), and the tables of
 * the older versions are the beginning of version 7's.  Versions 1 to 3 pass
 * DDSURFACEDESC, 4 and 7 DDSURFACEDESC2, which begins with the same bytes.
 *
 * Direct3D 2 to 7 are further interfaces of the same objects (d3d7.c).
 *
 * Not there, and said so: overlays, YUV formats, cube maps, rotation, alpha
 * blits, blits by raster operations with a pattern, compressing to DXT.
 */
#define DIRECTDRAW_VERSION 0x0700
#include "dxddraw.h"
#include "rexlegacy.h"

#if defined(__GNUC__) && !defined(DDCAPS_DX1)
#define DDCAPS_DX1 DDCAPS_DX3                                       /* (mingw's header leaves the first one out) */
#endif
#define VRAM (32UL << 20)                                           /* what surfaces in "video memory" may take together */
static CRITICAL_SECTION g_cs; static LONG g_csi; static DDX *g_dd;
void rx_dd_in(void) { rexl_cs_once(&g_csi, &g_cs); EnterCriticalSection(&g_cs); }
HRESULT rx_dd_out(HRESULT h) { LeaveCriticalSection(&g_cs); return h; }
#define in rx_dd_in
#define out rx_dd_out
enum { VT_X1, VT_X, VT_S, VT_P, VT_C, VT_G, VT_D3 };
static const void *vt(int which);                                   /* the method tables, at the end */
static const GUID d3_id[NX - 4 + 2] = {                             /* IDirect3D 1 2 3 7, IDirect3DTexture 1 2 */
    { 0x3BBA0080UL, 0x2421, 0x11CF, { 0xA3, 0x1A, 0x00, 0xAA, 0x00, 0xB9, 0x33, 0x56 } }, { 0x6AAE1EC1UL, 0x662A, 0x11D0, { 0x88, 0x9D, 0x00, 0xAA, 0x00, 0xBB, 0xB7, 0x6A } },
    { 0xBB223240UL, 0xE72B, 0x11D0, { 0xA9, 0xB4, 0x00, 0xAA, 0x00, 0xC0, 0x99, 0x3E } }, { 0xF5049E77UL, 0x4861, 0x11D2, { 0xA4, 0x07, 0x00, 0xA0, 0xC9, 0x06, 0x29, 0xA8 } },
    { 0x2CDCD9E0UL, 0x25A0, 0x11CF, { 0xA3, 0x1A, 0x00, 0xAA, 0x00, 0xB9, 0x33, 0x56 } }, { 0x93281502UL, 0x8CF8, 0x11D0, { 0x89, 0xAB, 0x00, 0xA0, 0xC9, 0x05, 0x41, 0x29 } } };
static const GUID *const x_id[NX] = { &IID_IDirectDraw, &IID_IDirectDraw2, &IID_IDirectDraw4, &IID_IDirectDraw7, &d3_id[0], &d3_id[1], &d3_id[2], &d3_id[3] };
static const GUID *const s_id[NSF] = { &IID_IDirectDrawSurface, &IID_IDirectDrawSurface2, &IID_IDirectDrawSurface3, &IID_IDirectDrawSurface4, &IID_IDirectDrawSurface7, &IID_IDirectDrawGammaControl, &d3_id[4], &d3_id[5] };
static const int s_ver[NSF] = { 1, 2, 3, 4, 7, 0, 1, 2 };
#define if_add rx_if_add
#define if_sub rx_if_sub
long rx_if_add(IFC *i, long *used) { long n = rexl_add(&i->ref, 1); if (n == 1) rexl_add(used, 1); return n; }
long rx_if_sub(IFC *i, long *used) { long n = rexl_add(&i->ref, -1); if (n == 0) rexl_add(used, -1); return n; }
static int sver(int ver) { return ver >= 4 ? ver : 1; }             /* DirectDraw 1 and 2 give out surfaces of version 1 */
static IFC *sif(DDSF *s, int ver) { IFC *i = &s->i[ver == 7 ? 4 : ver - 1]; if_add(i, &s->ref); return i; }   /* a surface for a caller of that surface version */
static struct { DWORD since, shows, blits; double show, blit; } g_st;
static void stats(void)
{
    DWORD t = GetTickCount();
    if (!g_st.since) g_st.since = t;
    if (t - g_st.since < 5000) return;
    rx_log("DirectDraw: %lu pictures shown in %lu ms, %d ms each; %lu blits, %d ms together", g_st.shows, t - g_st.since, (int)(g_st.show / RX_MAX(g_st.shows, 1)), g_st.blits, (int)g_st.blit);
    memset(&g_st, 0, sizeof g_st); g_st.since = t;
}

/* ---- pixel formats -------------------------------------------------------- */
static DWORD depth(DWORD bits) { return bits == 16 ? RXF_D16 : bits == 24 || bits == 32 ? RXF_D24X8 : 0; }
static DWORD pf_in(const DDPIXELFORMAT *p)                          /* 0: none this library has */
{
    static const struct { DWORD bits, r, g, a, f; } t[] = {
        { 16, 0xF800, 0x7E0, 0, RXF_R5G6B5 }, { 16, 0x7C00, 0x3E0, 0, RXF_X1R5G5B5 }, { 16, 0x7C00, 0x3E0, 0x8000, RXF_A1R5G5B5 }, { 16, 0xF00, 0xF0, 0, RXF_X4R4G4B4 }, { 16, 0xF00, 0xF0, 0xF000, RXF_A4R4G4B4 },
        { 24, 0xFF0000, 0xFF00, 0, RXF_R8G8B8 }, { 32, 0xFF0000, 0xFF00, 0, RXF_X8R8G8B8 }, { 32, 0xFF0000, 0xFF00, 0xFF000000UL, RXF_A8R8G8B8 }, { 32, 0xFF, 0xFF00, 0, RXF_X8B8G8R8 }, { 32, 0xFF, 0xFF00, 0xFF000000UL, RXF_A8B8G8R8 }, { 8, 0xE0, 0x1C, 0, RXF_R3G3B2 } };
    int i; DWORD a = (p->dwFlags & DDPF_ALPHAPIXELS) ? p->dwRGBAlphaBitMask : 0;
    if (p->dwFlags & DDPF_FOURCC) return rx_isdxt(p->dwFourCC) ? p->dwFourCC : 0;
    if (p->dwFlags & DDPF_ZBUFFER) return p->dwFlags & DDPF_STENCILBUFFER ? (p->dwZBufferBitDepth == 32 && p->dwStencilBitDepth == 8 ? RXF_D24S8 : 0) : depth(p->dwZBufferBitDepth);
    if (p->dwFlags & DDPF_LUMINANCE) return p->dwLuminanceBitCount == 8 && !a ? RXF_L8 : p->dwLuminanceBitCount == 16 && a == 0xFF00 ? RXF_A8L8 : 0;
    if (p->dwFlags & DDPF_ALPHA) return p->dwAlphaBitDepth == 8 ? RXF_A8 : 0;
    if (p->dwFlags & DDPF_PALETTEINDEXED8) return RXF_P8;
    if (p->dwFlags & DDPF_RGB) for (i = 0; i < sizeof t / sizeof t[0]; i++) if (t[i].bits == p->dwRGBBitCount && t[i].r == p->dwRBitMask && t[i].g == p->dwGBitMask && t[i].a == a) return t[i].f;
    return 0;
}
void rx_pf_out(DWORD fmt, DDPIXELFORMAT *p)
{
    const RXFMT *f = rx_fmt(fmt);
    memset(p, 0, sizeof *p); p->dwSize = sizeof *p;
    if (rx_isdxt(fmt)) { p->dwFlags = DDPF_FOURCC; p->dwFourCC = fmt; return; }
    if (rx_isdepth(fmt)) {                                          /* as it lies in memory: the depth above, the stencil below (16 bits: see s_Lock) */
        p->dwFlags = DDPF_ZBUFFER; p->dwZBufferBitDepth = fmt == RXF_D16 ? 16 : 32; p->dwZBitMask = fmt == RXF_D16 ? 0xFFFF : 0xFFFFFF00UL;
        if (fmt == RXF_D24S8) { p->dwFlags |= DDPF_STENCILBUFFER; p->dwStencilBitDepth = 8; p->dwStencilBitMask = 0xFF; }
        return;
    }
    p->dwRGBBitCount = f->bits;
    if (fmt == RXF_L8 || fmt == RXF_A8L8) { p->dwFlags = DDPF_LUMINANCE | (f->an ? DDPF_ALPHAPIXELS : 0); p->dwLuminanceBitMask = 0xFF; p->dwLuminanceAlphaBitMask = f->an ? 0xFF00 : 0; return; }
    if (fmt == RXF_A8) { p->dwFlags = DDPF_ALPHA; return; }
    if (fmt == RXF_P8) { p->dwFlags = DDPF_RGB | DDPF_PALETTEINDEXED8; return; }
    p->dwFlags = DDPF_RGB | (f->an ? DDPF_ALPHAPIXELS : 0);
    p->dwRBitMask = ((1UL << f->rn) - 1) << f->rs; p->dwGBitMask = ((1UL << f->gn) - 1) << f->gs; p->dwBBitMask = ((1UL << f->bn) - 1) << f->bs; p->dwRGBAlphaBitMask = f->an ? ((1UL << f->an) - 1) << f->as : 0;
}
static int bypp(DWORD fmt) { const RXFMT *f = rx_fmt(fmt); return f ? f->bits / 8 : 4; }        /* (depth: always 32 bits) */
static DWORD layout(DWORD f) { return f == RXF_A8R8G8B8 ? RXF_X8R8G8B8 : f == RXF_A1R5G5B5 ? RXF_X1R5G5B5 : f == RXF_A4R4G4B4 ? RXF_X4R4G4B4 : f == RXF_A8B8G8R8 ? RXF_X8B8G8R8 : f; }
static int pitchof(DWORD fmt, int w) { return rx_isdxt(fmt) ? rx_pitch(fmt, w) : (w * bypp(fmt) + 7) & ~7; }
static DWORD bytes(DWORD fmt, int w, int h) { return (DWORD)pitchof(fmt, w) * rx_rows(fmt, h); }
static const DWORD *defpal(void)                                    /* no palette set: the 20 static colours of Windows, and a cube */
{
    static const DWORD s[20] = { 0, 0x800000, 0x8000, 0x808000, 0x80, 0x800080, 0x8080, 0xC0C0C0, 0xC0DCC0, 0xA6CAF0, 0xFFFBF0, 0xA0A0A4, 0x808080, 0xFF0000, 0xFF00, 0xFFFF00, 0xFF, 0xFF00FF, 0xFFFF, 0xFFFFFF };
    static DWORD t[256]; int i;
    if (!t[255]) for (i = 0; i < 256; i++) t[i] = i < 10 ? s[i] : i > 245 ? s[i - 236] : (DWORD)((i - 10) % 6 * 51) | ((DWORD)((i - 10) / 6 % 6 * 51) << 8) | ((DWORD)RX_MIN((i - 10) / 36 * 51, 255) << 16);
    return t;
}
const DWORD *rx_surf_pal(DDSF *s, DDPL **o)                          /* the colours its indexes mean */
{
    DDPL *p = s->pal; DDSF *t = s->root ? s->root : s->mtop;
    if (!p && t) p = t->pal;
    if (!p && s->x->front) p = s->x->front->pal;
    if (o) *o = p;
    return p ? p->rgb : defpal();
}
static void image(DDSF *s, RXIMG *m)
{
    m->bits = s->m->p; m->pitch = s->pitch; m->w = s->w; m->h = s->h; m->fmt = s->fmt; m->pal = NULL;
    if (s->fmt == RXF_P8) m->pal = rx_surf_pal(s, NULL);
}
static void modeof(DDX *x, int *w, int *h, DWORD *fmt)
{
    if (x->mw) { *w = x->mw; *h = x->mh; *fmt = x->mfmt; }
    else { *w = GetSystemMetrics(SM_CXSCREEN); *h = GetSystemMetrics(SM_CYSCREEN); *fmt = rx_screen_fmt(); }
}
#define ISDESK(s) ((s)->caps & DDSCAPS_PRIMARYSURFACE && !(s)->x->excl)            /* the primary surface without exclusive mode */

/* ---- to the screen ---------------------------------------------------------- */
static void place(DDX *x, int w, int h, RECT *r)                    /* where the picture goes in the window that covers the screen */
{
    RECT c; int k, dw, dh, ar = h;
    GetClientRect(x->w, &c);
    k = RX_MIN(c.right / w, c.bottom / h); dw = w * k; dh = h * k;
    if (k < 1 || dw * 10 < c.right * 8 || dh * 10 < c.bottom * 8) {
        if ((w == 320 && h == 200) || (w == 640 && h == 400)) ar = w * 3 / 4;       /* (these filled a 4:3 monitor) */
        dw = c.right; dh = MulDiv(ar, dw, w);
        if (dh > c.bottom) { dh = c.bottom; dw = MulDiv(w, dh, ar); }
    }
    r->left = (c.right - dw) / 2; r->top = (c.bottom - dh) / 2; r->right = r->left + dw; r->bottom = r->top + dh;
}
static void show(DDX *x, const RECT *part)                          /* the front buffer; part: what has changed in it */
{
    DDSF *f = x->front; RXIMG m; RECT d; double t0 = 0;
    SetRectEmpty(&x->dirty);
    if (!f || !x->excl || LOST(f) || !IsWindow(x->w) || IsIconic(x->w)) return;
    if (rx_tracing) t0 = rx_now();
    image(f, &m); place(x, f->w, f->h, &d);
    if (x->gamma) rx_gamma(&m, (const D3DGAMMARAMP *)x->gamma, x->w, NULL, &d); else rx_show_part(x->w, &m, NULL, &d, RXS_STRETCH, part);
    x->shown = GetTickCount();
    if (rx_tracing) { g_st.shows++; g_st.show += rx_now() - t0; stats(); }
}
/* Something was drawn on the picture that is seen.  It is shown at once when
 * the last time was long ago; a program that draws in many small pieces gets
 * them together some milliseconds later, from a thread of ours, whether it
 * handles messages meanwhile or not. */
static HANDLE g_ev;
static DWORD WINAPI later(LPVOID p)
{
    DDX *x; (void)p;
    for (;;) {
        WaitForSingleObject(g_ev, INFINITE); Sleep(12);
        in();
        for (x = g_dd; x; x = x->next) if (x->pend) { RECT r = x->dirty; x->pend = 0; if (!IsRectEmpty(&r)) show(x, &r); }
        out(0);
    }
}
#define changed rx_dd_changed
void rx_dd_changed(DDSF *s, const RECT *r)
{
    DDX *x = s->x; RECT a, all;
    if (s != x->front || !x->excl) return;
    SetRect(&all, 0, 0, s->w, s->h);
    if (!r) r = &all;
    if (!IntersectRect(&a, r, &all)) return;
    UnionRect(&x->dirty, &x->dirty, &a);
    if (GetTickCount() - x->shown >= 15) { a = x->dirty; show(x, &a); return; }
    if (x->pend) return;
    if (!g_ev) {
        DWORD id; HANDLE t; char me[MAX_PATH];
        if (GetModuleFileNameA(rx_inst, me, MAX_PATH)) LoadLibraryA(me);     /* the thread stays, so does this DLL */
        g_ev = CreateEventA(NULL, FALSE, FALSE, NULL); t = CreateThread(NULL, 0, later, NULL, 0, &id); if (t) CloseHandle(t);
    }
    x->pend = 1; SetEvent(g_ev);
}
static void flush(DDX *x) { RECT r = x->dirty; if (!IsRectEmpty(&r)) show(x, &r); }

/* the monitor of a program: 60 pictures a second */
#define FRAME (1000.0 / 60.0)
static double phase(void) { double t = rx_now(); return t - FRAME * (double)(long)(t / FRAME); }       /* ms since the last vertical blank */
static void nap(double ms) { double e = rx_now() + ms; do Sleep(ms >= 2.0 ? 1 : 0); while ((ms = e - rx_now()) > 0.5); }

/* the desktop: into the memory of the primary surface, or from there to the window */
static HWND inwin(DDX *x, const RECT *d)                            /* the program's own window, when all of d lies in it */
{
    RECT c; POINT o;
    if (!x->w || !IsWindow(x->w) || !IsWindowVisible(x->w) || IsIconic(x->w)) return NULL;
    GetClientRect(x->w, &c); o.x = o.y = 0; ClientToScreen(x->w, &o); OffsetRect(&c, o.x, o.y);
    return d->left >= c.left && d->top >= c.top && d->right <= c.right && d->bottom <= c.bottom ? x->w : NULL;
}
static void desk_get(DDSF *f, const RECT *r)
{
    HWND win = inwin(f->x, r); BITMAPINFOHEADER bi; int w = r->right - r->left, h = r->bottom - r->top, y; HDC sc = GetDC(win), dc = CreateCompatibleDC(sc); POINT p; HBITMAP b = CreateCompatibleBitmap(sc, w, h); DWORD *t = (DWORD *)rx_alloc((DWORD)w * h * 4);
    p.x = r->left; p.y = r->top; if (win) ScreenToClient(win, &p);   /* (asked of the window itself: what it drew a moment ago is there) */
    if (b && t && dc) {
        HGDIOBJ o = SelectObject(dc, b);
        BitBlt(dc, 0, 0, w, h, sc, p.x, p.y, SRCCOPY); SelectObject(dc, o);
        memset(&bi, 0, sizeof bi); bi.biSize = sizeof bi; bi.biWidth = w; bi.biHeight = h; bi.biPlanes = 1; bi.biBitCount = 32;
        if (GetDIBits(dc, b, 0, h, t, (BITMAPINFO *)&bi, DIB_RGB_COLORS)) for (y = 0; y < h; y++) rx_from32(f->fmt, t + (h - 1 - y) * w, f->m->p + (r->top + y) * f->pitch + r->left * bypp(f->fmt), w);
    }
    if (b) DeleteObject(b);
    if (dc) DeleteDC(dc);
    ReleaseDC(win, sc); rx_free(t);
}
static void desk_put(DDX *x, DDCL *c, const RXIMG *m, const RECT *sr, const RECT *dr)
{
    HWND w = c ? c->w : NULL; RECT d = *dr; POINT o; double t0 = 0;
    if (rx_tracing) t0 = rx_now();
    if (!w) w = inwin(x, &d);
    if (w) { if (!IsWindow(w) || IsIconic(w)) return; o.x = o.y = 0; ClientToScreen(w, &o); OffsetRect(&d, -o.x, -o.y); }
    rx_show(w, m, sr, &d, 0);
    if (rx_tracing) { g_st.shows++; g_st.show += rx_now() - t0; stats(); }
}

/* ---- blits ------------------------------------------------------------------- */
typedef struct { DWORD lo, hi, mask; } KEY;
static void ropb(int t, BYTE *d, const BYTE *s, int n)               /* t: the operation's table, bit 0 for S=0 D=0, 1: S=0 D=1, 2: S=1 D=0, 3 */
{
    DWORD a = (t & 1) ? ~0UL : 0, b = (t & 2) ? ~0UL : 0, c = (t & 4) ? ~0UL : 0, e = (t & 8) ? ~0UL : 0, x, y;
    for (; n >= 4; n -= 4, d += 4, s += 4) { x = *(const DWORD *)s; y = *(DWORD *)d; *(DWORD *)d = (~x & ~y & a) | (~x & y & b) | (x & ~y & c) | (x & y & e); }
    for (; n > 0; n--, d++, s++) { x = *s; y = *d; *d = (BYTE)((~x & ~y & a) | (~x & y & b) | (x & ~y & c) | (x & y & e)); }
}
static DWORD px(const BYTE *p, int by) { return by == 1 ? *p : by == 2 ? *(const WORD *)p : by == 4 ? *(const DWORD *)p : (DWORD)p[0] | ((DWORD)p[1] << 8) | ((DWORD)p[2] << 16); }
/* the pixels of s that the colour keys let through, over d */
static void keyed(BYTE *d, const BYTE *s, int n, int by, const KEY *sk, const KEY *dk)
{
    int i;
    if (!dk && sk->lo == sk->hi && by != 3) {
        DWORD k = sk->lo;
        if (by == 1) { BYTE c = (BYTE)k; for (i = 0; i < n; i++) if (s[i] != c) d[i] = s[i]; }
        else if (by == 2) { const WORD *p = (const WORD *)s; WORD *q = (WORD *)d, m = (WORD)sk->mask, c = (WORD)k; for (i = 0; i < n; i++) if ((p[i] & m) != c) q[i] = p[i]; }
        else { const DWORD *p = (const DWORD *)s; DWORD *q = (DWORD *)d, m = sk->mask; for (i = 0; i < n; i++) if ((p[i] & m) != k) q[i] = p[i]; }
        return;
    }
    for (i = 0; i < n; i++, d += by, s += by) {
        if (sk && (px(s, by) & sk->mask) - sk->lo <= sk->hi - sk->lo) continue;
        if (dk && (px(d, by) & dk->mask) - dk->lo > dk->hi - dk->lo) continue;
        d[0] = s[0]; if (by > 1) d[1] = s[1]; if (by > 2) d[2] = s[2]; if (by > 3) d[3] = s[3];
    }
}
/* dr of d from sr of s (the same pixel layout), inside clip; op: the raster operation's table, 0xC = copy; mir: 1 left-right 2 up-down */
static int blit(const RXIMG *d, const RECT *dr, const RXIMG *s, const RECT *sr, const RECT *clip, const KEY *sk, const KEY *dk, int op, int mir)
{
    int dw = dr->right - dr->left, dh = dr->bottom - dr->top, sw = sr->right - sr->left, sh = sr->bottom - sr->top, by = bypp(d->fmt), x0 = RX_MAX(dr->left, clip->left), x1 = RX_MIN(dr->right, clip->right), y0 = RX_MAX(dr->top, clip->top), y1 = RX_MIN(dr->bottom, clip->bottom), n = x1 - x0, j, i, plain = dw == sw && !(mir & 1), same = d->bits == s->bits, up, last = -1;
    DWORD du, dv; BYTE *t = NULL, *lastq = NULL; RXIMG c; RECT o;
    if (n <= 0 || y1 <= y0) return 1;
    if (same && !IntersectRect(&o, dr, sr)) same = 0;
    if (same && (dw != sw || dh != sh || mir)) {                     /* onto itself, scaled: from a copy */
        c = *s; c.w = sw; c.h = sh; c.pitch = sw * by; c.bits = (BYTE *)rx_alloc((DWORD)c.pitch * sh); if (!c.bits) return 0;
        for (j = 0; j < sh; j++) memcpy(c.bits + j * c.pitch, s->bits + (sr->top + j) * s->pitch + sr->left * by, c.pitch);
        SetRect(&o, 0, 0, sw, sh); i = blit(d, dr, &c, &o, clip, sk, dk, op, mir); rx_free(c.bits); return i;
    }
    if (!plain || same) { t = (BYTE *)rx_alloc((DWORD)n * by); if (!t) return 0; }
    du = ((DWORD)sw << 16) / dw; dv = ((DWORD)sh << 16) / dh; up = same && dr->top > sr->top;
    for (j = 0; j < y1 - y0; j++) {
        int y = up ? y1 - 1 - j : y0 + j, v = y - dr->top, sy; const BYTE *p; BYTE *q = d->bits + y * d->pitch + x0 * by;
        if (mir & 2) v = dh - 1 - v;
        sy = sr->top + (dh == sh ? v : (int)((DWORD)v * dv >> 16)); p = s->bits + sy * s->pitch + sr->left * by;
        if (plain) {
            p += (x0 - dr->left) * by;
            if (same) { if (op == 0xC && !sk && !dk) { memmove(q, p, n * by); continue; } memcpy(t, p, n * by); p = t; }
        } else {
            if (sy == last && op == 0xC && !sk && !dk) { memcpy(q, lastq, n * by); lastq = q; continue; }
            if (sy != last) {
                int u0 = x0 - dr->left, st = 1; DWORD u;
                if (mir & 1) { u0 = dw - 1 - u0; st = -1; }
                if (dw == sw) for (i = 0; i < n; i++, u0 += st) { const BYTE *z = p + u0 * by; if (by == 1) t[i] = *z; else if (by == 2) ((WORD *)t)[i] = *(const WORD *)z; else if (by == 4) ((DWORD *)t)[i] = *(const DWORD *)z; else memcpy(t + i * 3, z, 3); }
                else {
                    u = du * (DWORD)u0; if (st < 0) du = 0UL - du;
                    if (by == 1) for (i = 0; i < n; i++, u += du) t[i] = p[u >> 16];
                    else if (by == 2) for (i = 0; i < n; i++, u += du) ((WORD *)t)[i] = ((const WORD *)p)[u >> 16];
                    else if (by == 4) for (i = 0; i < n; i++, u += du) ((DWORD *)t)[i] = ((const DWORD *)p)[u >> 16];
                    else for (i = 0; i < n; i++, u += du) memcpy(t + i * 3, p + (u >> 16) * 3, 3);
                    if (st < 0) du = 0UL - du;
                }
                last = sy;
            }
            p = t; lastq = q;
        }
        if (op != 0xC) ropb(op, q, p, n * by); else if (sk || dk) keyed(q, p, n, by, sk, dk); else memcpy(q, p, n * by);
    }
    rx_free(t);
    return 1;
}
static void keyof(DDSF *s, const DDCOLORKEY *c, KEY *k) { const RXFMT *f = rx_fmt(s->fmt); k->mask = f->bits == 32 ? 0xFFFFFFUL : f->bits == 24 ? 0xFFFFFFUL : f->bits == 16 ? (f->rn == 5 && f->gn == 5 ? 0x7FFF : f->rn == 4 ? 0xFFF : 0xFFFF) : 0xFF; k->lo = c->dwColorSpaceLowValue & k->mask; k->hi = c->dwColorSpaceHighValue & k->mask; if (k->hi < k->lo) k->hi = k->lo; }
void rx_surf_key(DDSF *s, DWORD *lo, DWORD *hi, DWORD *mask) { KEY k; keyof(s, &s->key[3], &k); *lo = k.lo; *hi = k.hi; *mask = k.mask; }       /* its source colour key, for textures */
/* the visible part of a clipper, in the coordinates of the surface (screen, for the primary one) */
static HRGN cliprgn(DDCL *c)
{
    HRGN r, t; RECT a; POINT o; HWND w, top;
    if (!c->w) { r = CreateRectRgn(0, 0, 0, 0); if (c->rgn) CombineRgn(r, c->rgn, NULL, RGN_COPY); return r; }
    GetClientRect(c->w, &a); o.x = o.y = 0; ClientToScreen(c->w, &o);
    r = CreateRectRgn(o.x, o.y, o.x + a.right, o.y + a.bottom);
    t = CreateRectRgn(0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)); CombineRgn(r, r, t, RGN_AND); DeleteObject(t);
    for (top = c->w; (w = GetParent(top)) != NULL && (GetWindowLongA(top, GWL_STYLE) & WS_CHILD); top = w) {}
    for (w = GetTopWindow(NULL); w && w != top; w = GetWindow(w, GW_HWNDNEXT)) if (IsWindowVisible(w) && !IsIconic(w)) { GetWindowRect(w, &a); t = CreateRectRgnIndirect(&a); CombineRgn(r, r, t, RGN_DIFF); DeleteObject(t); }
    return r;
}
static RGNDATA *rgndata(HRGN r) { DWORD n = GetRegionData(r, 0, NULL); RGNDATA *d = n ? (RGNDATA *)rx_alloc(n) : NULL; if (d && !GetRegionData(r, n, d)) { rx_free(d); d = NULL; } return d; }
/* a blit or fill of any kind; s NULL: fill with raw */
static HRESULT draw(DDSF *d, const RECT *dr, DDSF *s, const RECT *sr, const KEY *sk, const KEY *dk, int op, int mir, DWORD raw)
{
    RXIMG di, si, tmp; RECT all, a, b; int k, n = 1, desk = ISDESK(d), list = d->clip && !d->clip->w; RGNDATA *g = NULL; const RECT *cl; HRESULT h = DD_OK; double t0 = 0;
    if (list && !d->clip->rgn) return DDERR_NOCLIPLIST;
    if (rx_tracing) t0 = rx_now();
    SetRect(&all, 0, 0, d->w, d->h); image(d, &di); tmp.bits = NULL; b = *dr; d->uniq++;
    if (s) {
        if (ISDESK(s)) desk_get(s, sr);
        image(s, &si); b = *sr;
        if (rx_isdxt(d->fmt)) {                                      /* compressed: blocks as they are, or not at all */
            if (sk || dk || op != 0xC || mir || !rx_copy(&di, dr, &si, sr, RX_FLT_POINT)) { rx_once("DirectDraw: a blit into a DXT surface that is not a plain copy"); return DDERR_UNSUPPORTED; }
            goto done;
        }
        if (rx_isdepth(s->fmt) != rx_isdepth(d->fmt)) return DDERR_UNSUPPORTED;
        if (rx_isdxt(s->fmt)) {                                      /* unpacked first */
            tmp = si; tmp.fmt = RXF_A8R8G8B8; tmp.pitch = si.w * 4; tmp.bits = (BYTE *)rx_alloc((DWORD)tmp.pitch * si.h); if (!tmp.bits) return DDERR_OUTOFMEMORY;
            rx_dxt32(si.fmt, si.bits, si.pitch, si.w, si.h, (DWORD *)tmp.bits, si.w); si = tmp;
        }
        if (desk && !sk && !dk && op == 0xC && !mir && !list) { desk_put(d->x, d->clip, &si, sr, dr); goto done; }
        if (layout(si.fmt) != layout(d->fmt)) {                      /* another format: converted first, then as usual */
            BYTE *old = tmp.bits;
            if (sk || dk || op != 0xC || d->fmt == RXF_P8) { rx_free(old); rx_once("DirectDraw: a blit between formats with a colour key or operation, or to palette pixels"); return DDERR_UNSUPPORTED; }
            tmp = di; tmp.w = sr->right - sr->left; tmp.h = sr->bottom - sr->top; tmp.pitch = tmp.w * 4; tmp.bits = (BYTE *)rx_alloc((DWORD)tmp.pitch * tmp.h);
            if (!tmp.bits) { rx_free(old); return DDERR_OUTOFMEMORY; }
            SetRect(&b, 0, 0, tmp.w, tmp.h); rx_copy(&tmp, &b, &si, sr, RX_FLT_POINT); si = tmp; rx_free(old);
        }
    }
    if (desk) { if (!IntersectRect(&a, dr, &all)) goto done; if (sk || dk || op != 0xC || list) desk_get(d, &a); }
    if (list) { HRGN r = cliprgn(d->clip); g = rgndata(r); DeleteObject(r); n = g ? (int)g->rdh.nCount : 0; }
    cl = g ? (const RECT *)g->Buffer : &all;
    for (k = 0; k < n; k++) {
        RECT c; if (!IntersectRect(&c, &cl[k], &all)) continue;
        if (s) { if (!blit(&di, dr, &si, &b, &c, sk, dk, op, mir)) h = DDERR_OUTOFMEMORY; }
        else if (IntersectRect(&a, dr, &c)) rx_fill(&di, &a, raw);
    }
    if (desk && IntersectRect(&a, dr, &all)) desk_put(d->x, d->clip, &di, &a, &a);
    else changed(d, dr);
done:
    rx_free(tmp.bits); rx_free(g);
    if (rx_tracing) { g_st.blits++; g_st.blit += rx_now() - t0; }
    return h;
}
static int usable(DDSF *s, HRESULT *h) { if (LOST(s)) *h = DDERR_SURFACELOST; else if (s->locks || s->dc) *h = DDERR_SURFACEBUSY; else return 1; return 0; }
static int within(const RECT *r, const DDSF *s) { return r->left >= 0 && r->top >= 0 && r->right <= s->w && r->bottom <= s->h && r->left < r->right && r->top < r->bottom; }
static HRESULT WINAPI s_Blt(IFC *me, RECT *dr, IFC *si, RECT *sr, DWORD fl, DDBLTFX *fx)
{
    DDSF *d = SURF(me), *s = SURF(si); RECT a, b; KEY sk, dk; const KEY *psk = NULL, *pdk = NULL; int op = 0xC, mir = 0; HRESULT h = DD_OK;
    if ((fl & (DDBLT_COLORFILL | DDBLT_DDFX | DDBLT_ROP | DDBLT_KEYSRCOVERRIDE | DDBLT_KEYDESTOVERRIDE)) && (!fx || fx->dwSize != sizeof *fx)) return DDERR_INVALIDPARAMS;
    if (fl & DDBLT_ROTATIONANGLE) return DDERR_NOROTATIONHW;
    if ((fl & DDBLT_DEPTHFILL) && (!fx || fx->dwSize != sizeof *fx || !d || !rx_isdepth(d->fmt))) return DDERR_INVALIDPARAMS;
    if (fl & DDBLT_ZBUFFER) return DDERR_NOZBUFFERHW;
    if (fl & DDBLT_DDROPS) return DDERR_NODDROPSHW;
    if (fl & 0x1FF) return DDERR_NOALPHAHW;
    in();
    if (!usable(d, &h) || (s && !usable(s, &h))) return out(h);
    if (dr) a = *dr; else SetRect(&a, 0, 0, d->w, d->h);
    if (a.left >= a.right || a.top >= a.bottom || (!d->clip && !ISDESK(d) && !within(&a, d))) return out(DDERR_INVALIDRECT);
    if (fl & (DDBLT_COLORFILL | DDBLT_DEPTHFILL)) {
        if (rx_isdxt(d->fmt)) return out(DDERR_UNSUPPORTED);
        return out(draw(d, &a, NULL, NULL, NULL, NULL, 0xC, 0, d->fmt == RXF_D16 ? (fx->dwFillDepth & 0xFFFF) * 0x10001UL : fx->dwFillColor));
    }
    if (fl & DDBLT_ROP) {
        op = (int)((fx->dwROP >> 16) & 0xFF);
        if (op >> 4 != (op & 15)) return out(DDERR_NORASTEROPHW);
        op &= 15;
        if (!s && (op == 0 || op == 15)) return out(draw(d, &a, NULL, NULL, NULL, NULL, 0xC, 0, op ? (d->fmt == RXF_P8 ? 0xFF : ~0UL) : 0));
    }
    if (!s) return out(DDERR_INVALIDPARAMS);
    if (sr) b = *sr; else SetRect(&b, 0, 0, s->w, s->h);
    if (!within(&b, s)) return out(DDERR_INVALIDRECT);
    if (fl & DDBLT_DDFX) {
        if (fx->dwDDFX & (DDBLTFX_ROTATE90 | DDBLTFX_ROTATE180 | DDBLTFX_ROTATE270)) return out(DDERR_NOROTATIONHW);
        mir = ((fx->dwDDFX & DDBLTFX_MIRRORLEFTRIGHT) ? 1 : 0) | ((fx->dwDDFX & DDBLTFX_MIRRORUPDOWN) ? 2 : 0);
    }
    if (fl & DDBLT_KEYSRCOVERRIDE) { keyof(s, &fx->ddckSrcColorkey, &sk); psk = &sk; }
    else if (fl & DDBLT_KEYSRC) { if (!s->hask[3]) return out(DDERR_INVALIDPARAMS); keyof(s, &s->key[3], &sk); psk = &sk; }
    if (fl & DDBLT_KEYDESTOVERRIDE) { keyof(d, &fx->ddckDestColorkey, &dk); pdk = &dk; }
    else if (fl & DDBLT_KEYDEST) { if (!d->hask[1]) return out(DDERR_INVALIDPARAMS); keyof(d, &d->key[1], &dk); pdk = &dk; }
    return out(draw(d, &a, s, &b, psk, pdk, op, mir, 0));
}
static HRESULT WINAPI s_BltFast(IFC *me, DWORD x, DWORD y, IFC *si, RECT *sr, DWORD tr)
{
    DDSF *d = SURF(me), *s = SURF(si); RECT a, b; KEY sk, dk; HRESULT h;
    if (!s) return DDERR_INVALIDPARAMS;
    in();
    if (!usable(d, &h) || !usable(s, &h)) return out(h);
    if (d->clip) return out(DDERR_BLTFASTCANTCLIP);
    if (sr) b = *sr; else SetRect(&b, 0, 0, s->w, s->h);
    if (!within(&b, s)) return out(DDERR_INVALIDRECT);
    SetRect(&a, (int)x, (int)y, (int)x + b.right - b.left, (int)y + b.bottom - b.top);
    if (!within(&a, d)) return out(DDERR_INVALIDRECT);
    if ((tr & DDBLTFAST_SRCCOLORKEY)) { if (!s->hask[3]) return out(DDERR_NOCOLORKEY); keyof(s, &s->key[3], &sk); }
    if ((tr & DDBLTFAST_DESTCOLORKEY)) { if (!d->hask[1]) return out(DDERR_NOCOLORKEY); keyof(d, &d->key[1], &dk); }
    return out(draw(d, &a, s, &b, (tr & DDBLTFAST_SRCCOLORKEY) ? &sk : NULL, (tr & DDBLTFAST_DESTCOLORKEY) ? &dk : NULL, 0xC, 0, 0));
}
static HRESULT WINAPI s_BltBatch(IFC *me, void *b, DWORD n, DWORD fl) { (void)me; (void)b; (void)n; (void)fl; return DDERR_UNSUPPORTED; }

/* ---- surfaces: life ------------------------------------------------------------ */
static int mem_new(DDSF *s)                                          /* pixels for the surface as it is described; some room behind them for programs that draw a little too far */
{
    DMEM *m = (DMEM *)rx_alloc(sizeof *m); if (!m) return 0;
    s->pitch = pitchof(s->fmt, s->w); m->p = (BYTE *)rx_alloc(bytes(s->fmt, s->w, s->h) + (s->caps & DDSCAPS_TEXTURE ? 64 : 4096)); m->ref = 1; m->own = 1;
    if (!m->p) { rx_free(m); return 0; }
    s->m = m; return 1;
}
static void mem_drop(DDSF *s) { DMEM *m = s->m; s->m = NULL; if (m && --m->ref == 0) { if (m->own) rx_free(m->p); rx_free(m); } }
static DDSF *surf_new(DDX *x, int made, int w, int h, DWORD fmt, DWORD caps)
{
    DDSF *s = (DDSF *)rx_alloc(sizeof *s); int k;
    if (!s) return NULL;
    for (k = 0; k < NSF; k++) { s->i[k].vt = k > 5 ? rx_d3d_vt(k - 2) : vt(k == 5 ? VT_G : VT_S); s->i[k].o = s; s->i[k].ver = s_ver[k]; }
    s->x = x; s->made = made; s->w = w; s->h = h; s->fmt = fmt; s->caps = caps; s->seq = x->seq; s->uniq = 1;
    s->next = x->all; x->all = s;
    if (caps & DDSCAPS_VIDEOMEMORY) x->used += bytes(fmt, w, h);
    return s;
}
static void clip_drop(DDCL *c) { if (c && rexl_add(&c->ref, -1) == 0) { if (c->rgn) DeleteObject(c->rgn); if (c->last) DeleteObject(c->last); rx_free(c); } }
static void x_free(DDX *x);
/* The mode a program has set: REXSHIM tells it of that one when it asks GDI
 * (GetDeviceCaps), and makes its bitmaps in it.  Clickteam's games turn their
 * pictures into the display's format and copy them into the surfaces themselves. */
static DWORD g_mbits, g_msize;
DWORD WINAPI rxe_RexDxMode(DWORD *size) { if (size) *size = g_msize; return g_mbits; }         /* bits, 0: none is set; width, height (high word) */
static void uncover(DDX *x) { HWND w = x->w; if (x->excl) { x->excl = 0; x->mw = 0; g_mbits = 0; x->seq++; rx_cover(w, 0); } }
#define x_let rx_x_let
long rx_x_let(IFC *i)                                           /* one reference less; surfaces of version 1 to 3 do not keep the object, but their memory stays usable */
{
    DDX *x = (DDX *)i->o; long n = if_sub(i, &x->ref);
    if (x->ref <= 0) { uncover(x); in(); if (!x->all) x_free(x); out(0); }
    return n;
}
static void pal_drop(DDPL *p) { if (p && rexl_add(&p->ref, -1) == 0) { IFC *h = p->hold; rx_free(p); if (h) x_let(h); } }
static void x_free(DDX *x) { DDX **pp; for (pp = &g_dd; *pp; pp = &(*pp)->next) if (*pp == x) { *pp = x->next; break; } rx_free(x->gamma); rx_free(x); }
static void surf_free(DDSF *s)
{
    DDX *x = s->x; DDSF **pp, *b; IFC *hold = s->hold; int k;
    rexl_add(&x->ref, 1); rx_d3d_gone(s);
    if ((b = s->zb) != NULL) { s->zb = NULL; if_sub(&b->i[s->zi], &b->ref); if (b->ref <= 0) surf_free(b); }
    if ((b = s->mip) != NULL) { s->mip = NULL; b->mtop = NULL; { DDSF *q; for (q = b->mip; q; q = q->mip) q->mtop = b; } if (b->i[b->first].ref > 0) if_sub(&b->i[b->first], &b->ref); if (b->ref <= 0) surf_free(b); }      /* (the smaller levels follow one another) */
    for (k = 0; k < s->nring; k++) {                                 /* the attachment, or the chain, had one reference */
        IFC *i; b = s->ring[k]; i = &b->i[b->expl ? b->expl - 1 : b->first];
        b->root = NULL; b->expl = 0; if (i->ref > 0) if_sub(i, &b->ref);
        if (b->ref <= 0) surf_free(b); else b->seq = x->seq;
    }
    if (x->front == s) x->front = NULL;
    if (s->dc && s->dcb) { RXIMG m; image(s, &m); rx_dc_close(s->dc, s->dcb, s->dcm, &m, 0); }
    for (pp = &x->all; *pp; pp = &(*pp)->next) if (*pp == s) { *pp = s->next; break; }
    if (s->caps & DDSCAPS_VIDEOMEMORY) x->used -= RX_MIN(x->used, bytes(s->fmt, s->w, s->h));
    pal_drop(s->pal); clip_drop(s->clip); mem_drop(s);
    while (s->p.priv) rx_freepriv(&s->p, &s->p.priv->id);
    rx_free(s);
    if (hold) if_sub(hold, &x->ref);
    if (rexl_add(&x->ref, -1) <= 0) { uncover(x); if (!x->all) x_free(x); }
}
#define s_QueryInterface rx_s_QueryInterface
#define s_AddRef rx_s_AddRef
#define s_Release rx_s_Release
HRESULT WINAPI rx_s_QueryInterface(IFC *me, const GUID *g, void **o)
{
    DDSF *s = SURF(me); int k;
    if (!o) return DDERR_INVALIDPARAMS;
    *o = NULL;
    for (k = 0; k < NSF; k++) if (!memcmp(g, s_id[k], 16)) break;
    if (!memcmp(g, &IID_IUnknown, 16)) k = 0;
    if (k == NSF || (k == 5 && !(s->caps & DDSCAPS_PRIMARYSURFACE)) || (k > 5 && !(s->caps & DDSCAPS_TEXTURE))) { rx_log("a DirectDraw surface has no interface {%08lX-%04X-%04X-...}", g->Data1, g->Data2, g->Data3); return E_NOINTERFACE; }
    if_add(&s->i[k], &s->ref); *o = &s->i[k]; return DD_OK;
}
ULONG WINAPI rx_s_AddRef(IFC *me) { return (ULONG)if_add(me, &SURF(me)->ref); }
ULONG WINAPI rx_s_Release(IFC *me)
{
    DDSF *s = SURF(me); long n;
    in();
    if (me->ref <= 0) { out(0); return 0; }
    n = if_sub(me, &s->ref);
    if (s->ref <= 0 && !s->root && !s->mtop) surf_free(s);           /* (a back buffer lives as long as its front buffer, a mip level as long as its texture) */
    out(0);
    return (ULONG)n;
}
static void describe(DDSF *s, DDSURFACEDESC2 *d)                     /* dwSize is set; DDSURFACEDESC and ...2 */
{
    DWORD n = d->dwSize; static const DWORD kf[4] = { DDSD_CKDESTOVERLAY, DDSD_CKDESTBLT, DDSD_CKSRCOVERLAY, DDSD_CKSRCBLT }; int k; DDCOLORKEY *c = &d->ddckCKDestOverlay;
    memset(d, 0, n == sizeof(DDSURFACEDESC) ? n : sizeof(DDSURFACEDESC2)); d->dwSize = n;
    d->dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PITCH | DDSD_PIXELFORMAT; d->dwWidth = s->w; d->dwHeight = s->h; d->lPitch = s->pitch;
    rx_pf_out(s->fmt, &d->ddpfPixelFormat);
    if (s->nring) { d->dwFlags |= DDSD_BACKBUFFERCOUNT; d->dwBackBufferCount = s->nring; }
    if (rx_isdxt(s->fmt)) { d->dwFlags ^= DDSD_PITCH | DDSD_LINEARSIZE; d->dwLinearSize = (DWORD)s->pitch * rx_rows(s->fmt, s->h); }
    if (rx_isdepth(s->fmt) && n == sizeof(DDSURFACEDESC)) { d->dwFlags |= DDSD_ZBUFFERBITDEPTH; d->dwMipMapCount = d->ddpfPixelFormat.dwZBufferBitDepth; }
    else if (s->caps & DDSCAPS_MIPMAP) { d->dwFlags |= DDSD_MIPMAPCOUNT; d->dwMipMapCount = s->nmip; }
    for (k = 0; k < 4; k++) if (s->hask[k]) { d->dwFlags |= kf[k]; c[k] = s->key[k]; }
    d->ddsCaps.dwCaps = s->caps; if (n != sizeof(DDSURFACEDESC)) d->ddsCaps.dwCaps2 = s->caps2;
}
static int sizeok(IFC *me, const DDSURFACEDESC2 *d) { return d && d->dwSize == (me->ver >= 4 ? sizeof(DDSURFACEDESC2) : sizeof(DDSURFACEDESC)); }
static HRESULT WINAPI s_GetSurfaceDesc(IFC *me, DDSURFACEDESC2 *d) { if (!sizeok(me, d)) return DDERR_INVALIDPARAMS; in(); describe(SURF(me), d); return out(DD_OK); }
static HRESULT WINAPI s_GetPixelFormat(IFC *me, DDPIXELFORMAT *p) { if (!p || p->dwSize != sizeof *p) return DDERR_INVALIDPARAMS; rx_pf_out(SURF(me)->fmt, p); return DD_OK; }
static HRESULT WINAPI s_GetCaps(IFC *me, DDSCAPS2 *c) { DDSF *s = SURF(me); if (!c) return DDERR_INVALIDPARAMS; c->dwCaps = s->caps; if (me->ver >= 4) { c->dwCaps2 = s->caps2; c->dwCaps3 = c->dwCaps4 = 0; } return DD_OK; }

/* ---- surfaces: memory, GDI ------------------------------------------------------- */
static HRESULT WINAPI s_Lock(IFC *me, RECT *r, DDSURFACEDESC2 *d, DWORD fl, HANDLE ev)
{
    DDSF *s = SURF(me); RECT a; DWORD n; (void)ev;
    if (!d || (d->dwSize != sizeof(DDSURFACEDESC) && d->dwSize != sizeof(DDSURFACEDESC2))) return DDERR_INVALIDPARAMS;
    in();
    if (LOST(s)) return out(DDERR_SURFACELOST);
    if (r) a = *r; else SetRect(&a, 0, 0, s->w, s->h);
    if (!within(&a, s)) return out(DDERR_INVALIDPARAMS);
    if (s->dc) return out(DDERR_SURFACEBUSY);
    if (s->fmt == RXF_D16) { rx_once("Lock of a 16-bit depth buffer (it has 24 bits inside)"); return out(DDERR_CANTLOCKSURFACE); }
    if (s->locks) { RECT t; if (!r || IntersectRect(&t, &a, &s->lr)) return out(DDERR_SURFACEBUSY); }
    else { SetRectEmpty(&s->lr); s->wrote = 0; }
    if (ISDESK(s) && !(fl & (DDLOCK_WRITEONLY | DDLOCK_DISCARDCONTENTS))) desk_get(s, &a);
    n = d->dwSize; describe(s, d); d->dwSize = n;
    d->lpSurface = rx_isdxt(s->fmt) ? s->m->p + a.top / 4 * s->pitch + a.left / 4 * rx_pitch(s->fmt, 4) : s->m->p + a.top * s->pitch + a.left * bypp(s->fmt);      /* (Windows leaves DDSD_LPSURFACE out of dwFlags) */
    UnionRect(&s->lr, &s->lr, &a); s->locks++; if (!(fl & DDLOCK_READONLY)) s->wrote = 1;
    return out(DD_OK);
}
static HRESULT WINAPI s_Unlock(IFC *me, void *p)
{
    DDSF *s = SURF(me); (void)p;
    in();
    if (!s->locks) return out(DDERR_NOTLOCKED);
    if (--s->locks == 0 && s->wrote) { s->uniq++; if (ISDESK(s)) { RXIMG m; image(s, &m); desk_put(s->x, s->clip, &m, &s->lr, &s->lr); } else changed(s, &s->lr); }
    return out(DD_OK);
}
static HRESULT WINAPI s_GetDC(IFC *me, HDC *dc)
{
    DDSF *s = SURF(me); RXIMG m;
    if (!dc) return DDERR_INVALIDPARAMS;
    *dc = NULL; in();
    if (LOST(s)) return out(DDERR_SURFACELOST);
    if (!rx_fmt(s->fmt) || s->fmt == RXF_L8 || s->fmt == RXF_A8L8 || s->fmt == RXF_A8) return out(DDERR_CANTCREATEDC);
    if (s->dc) return out(DDERR_DCALREADYCREATED);
    if (s->locks) return out(DDERR_SURFACEBUSY);
    if (ISDESK(s)) { s->dc = GetDC(NULL); s->dcb = NULL; }
    else { image(s, &m); s->dc = rx_dc_open(&m, &s->dcb, &s->dcm); }
    if (!s->dc) return out(DDERR_CANTCREATEDC);
    *dc = s->dc; return out(DD_OK);
}
static HRESULT WINAPI s_ReleaseDC(IFC *me, HDC dc)
{
    DDSF *s = SURF(me); RXIMG m;
    in();
    if (!s->dc || dc != s->dc) return out(DDERR_NODC);
    if (!s->dcb) ReleaseDC(NULL, dc);
    else { image(s, &m); rx_dc_close(s->dc, s->dcb, s->dcm, &m, 1); s->uniq++; }
    s->dc = NULL; s->dcb = NULL; changed(s, NULL);
    return out(DD_OK);
}
static HRESULT WINAPI s_IsLost(IFC *me) { DDSF *s = SURF(me); return LOST(s) ? DDERR_SURFACELOST : DD_OK; }
static HRESULT restore(DDSF *s)                                      /* for the mode that is set now */
{
    int k, w, h; DWORD f; DDSF *r = s->root ? s->root : s;
    if (!LOST(s)) return DD_OK;
    modeof(s->x, &w, &h, &f);
    for (k = -1; k < r->nring; k++) {
        DDSF *b = k < 0 ? r : r->ring[k];
        if (b->locks || b->dc) return DDERR_SURFACEBUSY;
        mem_drop(b); b->w = w; b->h = h; b->fmt = f; b->seq = s->x->seq;
        if (!mem_new(b)) { b->seq--; return DDERR_OUTOFVIDEOMEMORY; }
        b->uniq++;
    }
    changed(r, NULL);
    return DD_OK;
}
static HRESULT WINAPI s_Restore(IFC *me) { in(); return out(restore(SURF(me))); }
static HRESULT WINAPI s_SetSurfaceDesc(IFC *me, DDSURFACEDESC2 *d, DWORD fl)      /* a surface in memory of the program's own */
{
    DDSF *s = SURF(me); DWORD f = 0; DMEM *m;
    if (!d || fl || !(d->dwFlags & DDSD_LPSURFACE) || !d->lpSurface || (s->caps & (DDSCAPS_PRIMARYSURFACE | DDSCAPS_VIDEOMEMORY)) || s->root || s->nring) return DDERR_INVALIDPARAMS;
    if ((d->dwFlags & DDSD_PIXELFORMAT) && (f = pf_in(&d->ddpfPixelFormat)) == 0) return DDERR_INVALIDPIXELFORMAT;
    if ((d->dwFlags & DDSD_WIDTH) && !(d->dwFlags & DDSD_PITCH)) return DDERR_INVALIDPARAMS;
    in();
    if (s->locks || s->dc) return out(DDERR_SURFACEBUSY);
    m = (DMEM *)rx_alloc(sizeof *m); if (!m) return out(DDERR_OUTOFMEMORY);
    mem_drop(s); m->ref = 1; m->p = (BYTE *)d->lpSurface; s->m = m;
    if (f) s->fmt = f; if (d->dwFlags & DDSD_WIDTH) s->w = (int)d->dwWidth; if (d->dwFlags & DDSD_HEIGHT) s->h = (int)d->dwHeight; if (d->dwFlags & DDSD_PITCH) s->pitch = (int)d->lPitch;
    return out(DD_OK);
}

/* ---- flipping, attached surfaces --------------------------------------------------- */
static HRESULT WINAPI s_Flip(IFC *me, IFC *ov, DWORD fl)
{
    DDSF *f = SURF(me), *t = SURF(ov); DDX *x = f->x; DMEM *m; int k, prim = (f->caps & DDSCAPS_PRIMARYSURFACE) != 0; double now;
    in();
    if (!f->nring) return out(DDERR_NOTFLIPPABLE);
    if (LOST(f)) return out(DDERR_SURFACELOST);
    if (prim && !x->excl) return out(DDERR_NOEXCLUSIVEMODE);
    if (f->locks || f->dc) return out(DDERR_SURFACEBUSY);
    for (k = 0; k < f->nring; k++) { if (f->ring[k]->locks || f->ring[k]->dc) return out(DDERR_SURFACEBUSY); if (t == f->ring[k]) break; }
    if (t && k == f->nring) return out(DDERR_NOTFLIPPABLE);
    if (prim && !(fl & DDFLIP_NOVSYNC)) {                            /* one picture per blank of the monitor, or per 2 to 4 */
        k = (int)((fl >> 24) & 7); out(0);
        now = rx_now(); x->flip += FRAME * (k > 1 ? k : 1);
        if (x->flip < now - 50) x->flip = now; else if (x->flip > now + 100) x->flip = now + 100;
        if (x->flip > now + 1) nap(x->flip - now);
        in();
    }
    m = f->m;
    if (t) { f->m = t->m; t->m = m; }
    else { f->m = f->ring[0]->m; for (k = 0; k + 1 < f->nring; k++) f->ring[k]->m = f->ring[k + 1]->m; f->ring[k]->m = m; }
    f->uniq++; for (k = 0; k < f->nring; k++) f->ring[k]->uniq++;
    if (f == x->front) show(x, NULL);
    return out(DD_OK);
}
static HRESULT WINAPI s_Status(IFC *me, DWORD fl) { (void)fl; return SURF(me)->locks || SURF(me)->dc ? DDERR_SURFACEBUSY : DD_OK; }
static HRESULT WINAPI s_AddAttachedSurface(IFC *me, IFC *ai)
{
    DDSF *s = SURF(me), *a = SURF(ai);
    if (!a || a == s) return DDERR_CANNOTATTACHSURFACE;
    in();
    if (a->caps & DDSCAPS_ZBUFFER) {
        if (s->zb == a) return out(DDERR_SURFACEALREADYATTACHED);
        if (s->zb || (s->caps & DDSCAPS_ZBUFFER) || a->w < s->w || a->h < s->h) return out(DDERR_CANNOTATTACHSURFACE);
        s->zb = a; s->zi = (int)(ai - a->i); if_add(ai, &a->ref); return out(DD_OK);
    }
    if (a->root || s->root == a) return out(DDERR_SURFACEALREADYATTACHED);
    if (s->root) s = s->root;
    if (a->nring || s->nring == NRING || a->w != s->w || a->h != s->h || layout(a->fmt) != layout(s->fmt) || a->pitch != s->pitch) return out(DDERR_CANNOTATTACHSURFACE);
    a->root = s; a->expl = (int)(ai - a->i) + 1; if_add(ai, &a->ref); a->seq = s->seq;
    if (!s->nring) a->caps |= DDSCAPS_BACKBUFFER;
    a->caps |= DDSCAPS_FLIP; s->caps |= DDSCAPS_FLIP | DDSCAPS_FRONTBUFFER; s->ring[s->nring++] = a;
    return out(DD_OK);
}
static HRESULT WINAPI s_DeleteAttachedSurface(IFC *me, DWORD fl, IFC *ai)
{
    DDSF *s = SURF(me), *a = SURF(ai); int k, n = 0;
    if (fl) return DDERR_INVALIDPARAMS;
    in();
    if (s->zb && (!a || a == s->zb)) { DDSF *b = s->zb; s->zb = NULL; if_sub(&b->i[s->zi], &b->ref); if (b->ref <= 0) surf_free(b); n = 1; if (a) return out(DD_OK); }
    if (a && s->root == a) return out(DDERR_CANNOTDETACHSURFACE);    /* the other way round */
    if (s->root) s = s->root;
    for (k = 0; k < s->nring; ) {
        DDSF *b = s->ring[k];
        if ((a && b != a) || !b->expl) { if (a == b) return out(DDERR_CANNOTDETACHSURFACE); k++; continue; }
        memmove(&s->ring[k], &s->ring[k + 1], (s->nring - k - 1) * sizeof s->ring[0]); s->nring--; n++;
        k = b->expl - 1; b->root = NULL; b->expl = 0; b->caps &= ~(DDSCAPS_BACKBUFFER | DDSCAPS_FLIP); if_sub(&b->i[k], &b->ref); if (b->ref <= 0) surf_free(b); k = 0;
    }
    if (!s->nring) s->caps &= ~(DDSCAPS_FLIP | (s->caps & DDSCAPS_PRIMARYSURFACE ? 0 : DDSCAPS_FRONTBUFFER));
    return out(n || !a ? DD_OK : DDERR_SURFACENOTATTACHED);
}
static DDSF *after(DDSF *s)                                          /* the next surface in the ring, NULL: alone */
{
    DDSF *r = s->root ? s->root : s; int k;
    if (!r->nring) return NULL;
    if (s == r) return r->ring[0];
    for (k = 0; k < r->nring && r->ring[k] != s; k++) {}
    return k + 1 < r->nring ? r->ring[k + 1] : r;
}
static HRESULT WINAPI s_GetAttachedSurface(IFC *me, DDSCAPS2 *c, IFC **o)
{
    DDSF *s = SURF(me), *a[3]; int k; DWORD c2 = c && me->ver == 7 ? c->dwCaps2 : 0;         /* (a program of DirectX 6 gives garbage there: the GTA 2 demo) */
    if (!c || !o) return DDERR_INVALIDPARAMS;
    *o = NULL; in();
    a[0] = s->zb; a[1] = s->mip; a[2] = after(s);
    for (k = 0; k < 3; k++) if (a[k] && (a[k]->caps & c->dwCaps) == c->dwCaps && (a[k]->caps2 & c2) == c2) { *o = sif(a[k], me->ver); return out(DD_OK); }
    return out(DDERR_NOTFOUND);
}
typedef HRESULT (WINAPI *SCB)(IFC *, DDSURFACEDESC2 *, void *);
static HRESULT give(DDSF *s, int ver, void *ctx, SCB cb) { DDSURFACEDESC2 d; d.dwSize = ver >= 4 ? sizeof(DDSURFACEDESC2) : sizeof(DDSURFACEDESC); describe(s, &d); return cb(sif(s, ver), &d, ctx); }
static HRESULT WINAPI s_EnumAttachedSurfaces(IFC *me, void *ctx, SCB cb)
{
    DDSF *s = SURF(me), *a[3]; int k;
    if (!cb) return DDERR_INVALIDPARAMS;
    a[0] = s->zb; a[1] = s->mip; a[2] = after(s);
    for (k = 0; k < 3; k++) if (a[k] && give(a[k], me->ver, ctx, cb) == DDENUMRET_CANCEL) break;
    return DD_OK;
}

/* ---- surfaces: colour keys, palette, clipper, the rest --------------------------------- */
static int keyix(DWORD fl) { fl &= ~(DWORD)DDCKEY_COLORSPACE; return fl == DDCKEY_DESTOVERLAY ? 0 : fl == DDCKEY_DESTBLT ? 1 : fl == DDCKEY_SRCOVERLAY ? 2 : fl == DDCKEY_SRCBLT ? 3 : -1; }
static HRESULT WINAPI s_SetColorKey(IFC *me, DWORD fl, DDCOLORKEY *c)
{
    DDSF *s = SURF(me); int k = keyix(fl);
    if (k < 0) return DDERR_INVALIDPARAMS;
    if (!(k & 1)) return DDERR_NOOVERLAYHW;
    in(); s->hask[k] = c != NULL; s->uniq++;                         /* (a texture is looked at again) */
    if (c) { s->key[k] = *c; if (!(fl & DDCKEY_COLORSPACE)) s->key[k].dwColorSpaceHighValue = c->dwColorSpaceLowValue; }
    return out(DD_OK);
}
static HRESULT WINAPI s_GetColorKey(IFC *me, DWORD fl, DDCOLORKEY *c) { DDSF *s = SURF(me); int k = keyix(fl); if (k < 0 || !c) return DDERR_INVALIDPARAMS; if (!s->hask[k]) return DDERR_NOCOLORKEY; *c = s->key[k]; return DD_OK; }
static HRESULT WINAPI s_SetPalette(IFC *me, IFC *pi)
{
    DDSF *s = SURF(me); DDPL *p = pi ? (DDPL *)pi->o : NULL, *old;
    if (s->fmt != RXF_P8) return DDERR_INVALIDPIXELFORMAT;
    in(); if (s->root) s = s->root; if (s->mtop) s = s->mtop;
    old = s->pal; if (p) rexl_add(&p->ref, 1); s->pal = p; pal_drop(old); changed(s, NULL);
    return out(DD_OK);
}
static HRESULT WINAPI s_GetPalette(IFC *me, IFC **o)
{
    DDSF *s = SURF(me); DDPL *p;
    if (!o) return DDERR_INVALIDPARAMS;
    p = s->pal ? s->pal : s->root ? s->root->pal : s->mtop ? s->mtop->pal : NULL; *o = NULL;
    if (!p) return DDERR_NOPALETTEATTACHED;
    rexl_add(&p->ref, 1); *o = &p->i; return DD_OK;
}
static HRESULT WINAPI s_SetClipper(IFC *me, IFC *ci) { DDSF *s = SURF(me); DDCL *c = ci ? (DDCL *)ci->o : NULL, *old; in(); old = s->clip; if (!old && !c) return out(DDERR_NOCLIPPERATTACHED); if (c) rexl_add(&c->ref, 1); s->clip = c; clip_drop(old); return out(DD_OK); }
static HRESULT WINAPI s_GetClipper(IFC *me, IFC **o) { DDSF *s = SURF(me); if (!o) return DDERR_INVALIDPARAMS; *o = NULL; if (!s->clip) return DDERR_NOCLIPPERATTACHED; rexl_add(&s->clip->ref, 1); *o = &s->clip->i; return DD_OK; }
static HRESULT WINAPI s_Initialize(IFC *me, void *a, void *b) { (void)me; (void)a; (void)b; return DDERR_ALREADYINITIALIZED; }
static HRESULT WINAPI s_GetDDInterface(IFC *me, void **o) { DDSF *s = SURF(me); if (!o) return DDERR_INVALIDPARAMS; if_add(&s->x->i[s->made], &s->x->ref); *o = &s->x->i[s->made]; return DD_OK; }
static HRESULT WINAPI s_PageLock(IFC *me, DWORD fl) { (void)me; (void)fl; return DD_OK; }
static HRESULT WINAPI s_SetPrivateData(IFC *me, const GUID *g, void *v, DWORD n, DWORD fl) { HRESULT h; in(); h = rx_setpriv(&SURF(me)->p, g, v, n, fl & 1); return out(h == D3D_OK ? DD_OK : h == E_OUTOFMEMORY ? h : DDERR_INVALIDPARAMS); }
static HRESULT WINAPI s_GetPrivateData(IFC *me, const GUID *g, void *v, DWORD *n) { HRESULT h; in(); h = rx_getpriv(&SURF(me)->p, g, v, n); return out(h == D3D_OK ? DD_OK : h == D3DERR_MOREDATA ? DDERR_MOREDATA : h == D3DERR_NOTFOUND ? DDERR_NOTFOUND : DDERR_INVALIDPARAMS); }
static HRESULT WINAPI s_FreePrivateData(IFC *me, const GUID *g) { HRESULT h; in(); h = rx_freepriv(&SURF(me)->p, g); return out(h == D3D_OK ? DD_OK : DDERR_NOTFOUND); }
static HRESULT WINAPI s_GetUniquenessValue(IFC *me, DWORD *v) { if (!v) return DDERR_INVALIDPARAMS; *v = SURF(me)->uniq; return DD_OK; }
static HRESULT WINAPI s_ChangeUniquenessValue(IFC *me) { SURF(me)->uniq++; return DD_OK; }
static HRESULT WINAPI s_NotTexture(IFC *me, DWORD v) { (void)me; (void)v; return DDERR_INVALIDOBJECT; }            /* priority, detail: managed textures only */
static HRESULT WINAPI s_NoOverlay1(IFC *me, void *a) { (void)me; (void)a; return DDERR_NOTAOVERLAYSURFACE; }
static HRESULT WINAPI s_NoOverlay2(IFC *me, void *a, void *b) { (void)me; (void)a; (void)b; return DDERR_NOTAOVERLAYSURFACE; }
static HRESULT WINAPI s_EnumOverlayZOrders(IFC *me, DWORD fl, void *c, void *cb) { (void)me; (void)fl; (void)c; (void)cb; return DDERR_NOOVERLAYHW; }
static HRESULT WINAPI s_UpdateOverlay(IFC *me, RECT *a, IFC *b, RECT *c, DWORD fl, void *fx) { (void)me; (void)a; (void)b; (void)c; (void)fl; (void)fx; return DDERR_NOTAOVERLAYSURFACE; }
/* gamma: the picture is shown through the ramp */
static HRESULT WINAPI g_GetGammaRamp(IFC *me, DWORD fl, WORD *g) { DDX *x = SURF(me)->x; int k; (void)fl; if (!g) return DDERR_INVALIDPARAMS; in(); if (x->gamma) memcpy(g, x->gamma, 1536); else for (k = 0; k < 768; k++) g[k] = (WORD)((k & 255) * 257); return out(DD_OK); }
static HRESULT WINAPI g_SetGammaRamp(IFC *me, DWORD fl, WORD *g)
{
    DDX *x = SURF(me)->x; int k;
    if (!g) return DDERR_INVALIDPARAMS;
    if (fl) return DDERR_UNSUPPORTED;                                /* DDSGR_CALIBRATE: no calibrator */
    in();
    for (k = 0; k < 768 && g[k] >> 8 == (k & 255); k++) {}
    if (k == 768) { rx_free(x->gamma); x->gamma = NULL; } else if (x->gamma || (x->gamma = (WORD *)rx_alloc(1536)) != NULL) memcpy(x->gamma, g, 1536); else return out(DDERR_OUTOFMEMORY);
    if (x->front) changed(x->front, NULL);
    return out(DD_OK);
}

/* ---- palettes ------------------------------------------------------------------------ */
static HRESULT WINAPI p_QueryInterface(IFC *me, const GUID *g, void **o) { if (!o) return DDERR_INVALIDPARAMS; *o = NULL; if (memcmp(g, &IID_IDirectDrawPalette, 16) && memcmp(g, &IID_IUnknown, 16)) return E_NOINTERFACE; rexl_add(&((DDPL *)me->o)->ref, 1); *o = me; return DD_OK; }
static ULONG WINAPI p_AddRef(IFC *me) { return (ULONG)rexl_add(&((DDPL *)me->o)->ref, 1); }
static ULONG WINAPI p_Release(IFC *me) { DDPL *p = (DDPL *)me->o; long n = p->ref - 1; in(); pal_drop(p); out(0); return (ULONG)n; }
static HRESULT WINAPI p_Initialize(IFC *me, void *a, DWORD b, void *c) { (void)me; (void)a; (void)b; (void)c; return DDERR_ALREADYINITIALIZED; }
static HRESULT WINAPI p_GetCaps(IFC *me, DWORD *c) { if (!c) return DDERR_INVALIDPARAMS; *c = ((DDPL *)me->o)->caps; return DD_OK; }
static DWORD pal_n(DDPL *p) { return p->caps & DDPCAPS_1BIT ? 2 : p->caps & DDPCAPS_2BIT ? 4 : p->caps & DDPCAPS_4BIT ? 16 : 256; }
static HRESULT WINAPI p_GetEntries(IFC *me, DWORD fl, DWORD at, DWORD n, PALETTEENTRY *e)
{
    DDPL *p = (DDPL *)me->o; DWORD i;
    if (fl || !e || at + n > pal_n(p) || at + n < at) return DDERR_INVALIDPARAMS;
    if (p->caps & DDPCAPS_8BITENTRIES) for (i = 0; i < n; i++) ((BYTE *)e)[i] = p->e[at + i].peRed; else memcpy(e, p->e + at, n * sizeof *e);
    return DD_OK;
}
static void pal_set(DDPL *p, DWORD at, DWORD n, const PALETTEENTRY *e)
{
    DWORD i, m = pal_n(p);
    p->seq++;
    for (i = 0; i < n; i++) {
        if (p->caps & DDPCAPS_8BITENTRIES) p->e[at + i].peRed = ((const BYTE *)e)[i];
        else { p->e[at + i] = e[i]; p->rgb[at + i] = ((DWORD)(p->caps & DDPCAPS_ALPHA ? e[i].peFlags : 0) << 24) | ((DWORD)e[i].peRed << 16) | ((DWORD)e[i].peGreen << 8) | e[i].peBlue; }
    }
    if (m == 256 && !(p->caps & DDPCAPS_ALLOW256)) { p->rgb[0] = 0; p->rgb[255] = 0xFFFFFFUL; memset(&p->e[0], 0, 4); memset(&p->e[255], 0xFF, 3); }     /* these two stay black and white */
}
static HRESULT WINAPI p_SetEntries(IFC *me, DWORD fl, DWORD at, DWORD n, PALETTEENTRY *e)
{
    DDPL *p = (DDPL *)me->o; DDX *x;
    if (fl || !e || at + n > pal_n(p) || at + n < at) return DDERR_INVALIDPARAMS;
    in(); pal_set(p, at, n, e);
    for (x = g_dd; x; x = x->next) if (x->front && x->front->pal == p) changed(x->front, NULL);
    return out(DD_OK);
}

/* ---- clippers ------------------------------------------------------------------------ */
static HRESULT WINAPI c_QueryInterface(IFC *me, const GUID *g, void **o) { if (!o) return DDERR_INVALIDPARAMS; *o = NULL; if (memcmp(g, &IID_IDirectDrawClipper, 16) && memcmp(g, &IID_IUnknown, 16)) return E_NOINTERFACE; rexl_add(&((DDCL *)me->o)->ref, 1); *o = me; return DD_OK; }
static ULONG WINAPI c_AddRef(IFC *me) { return (ULONG)rexl_add(&((DDCL *)me->o)->ref, 1); }
static ULONG WINAPI c_Release(IFC *me) { DDCL *c = (DDCL *)me->o; long n = c->ref - 1; in(); clip_drop(c); out(0); return (ULONG)n; }
static HRESULT WINAPI c_GetClipList(IFC *me, RECT *r, RGNDATA *d, DWORD *n)
{
    DDCL *c = (DDCL *)me->o; HRGN g, t; DWORD need, have;
    if (!n) return DDERR_INVALIDPARAMS;
    if (c->w && !IsWindow(c->w)) return E_FAIL;
    if (!c->w && !c->rgn) return DDERR_NOCLIPLIST;
    g = cliprgn(c);
    if (r) { t = CreateRectRgnIndirect(r); CombineRgn(g, g, t, RGN_AND); DeleteObject(t); }
    need = GetRegionData(g, 0, NULL); have = *n; *n = need;
    if (d && have >= need) GetRegionData(g, need, d);
    DeleteObject(g);
    return d && have < need ? DDERR_REGIONTOOSMALL : DD_OK;
}
static HRESULT WINAPI c_GetHWnd(IFC *me, HWND *w) { if (!w) return DDERR_INVALIDPARAMS; *w = ((DDCL *)me->o)->w; return DD_OK; }
static HRESULT WINAPI c_Initialize(IFC *me, void *a, DWORD b) { DDCL *c = (DDCL *)me->o; (void)a; (void)b; if (!c->raw) return DDERR_ALREADYINITIALIZED; c->raw = 0; return DD_OK; }
static HRESULT WINAPI c_IsClipListChanged(IFC *me, BOOL *b)
{
    DDCL *c = (DDCL *)me->o; HRGN g;
    if (!b) return DDERR_INVALIDPARAMS;
    in(); g = cliprgn(c); *b = c->last ? !EqualRgn(g, c->last) : FALSE; if (c->last) DeleteObject(c->last); c->last = g;
    return out(DD_OK);
}
static HRESULT WINAPI c_SetClipList(IFC *me, RGNDATA *d, DWORD fl)
{
    DDCL *c = (DDCL *)me->o; DWORD i; HRGN g = NULL, t; const RECT *r;
    (void)fl;
    if (c->w) return DDERR_CLIPPERISUSINGHWND;
    if (d) {
        g = CreateRectRgn(0, 0, 0, 0);
        for (i = 0, r = (const RECT *)d->Buffer; i < d->rdh.nCount; i++) { t = CreateRectRgnIndirect(&r[i]); CombineRgn(g, g, t, RGN_OR); DeleteObject(t); }
    }
    in(); if (c->rgn) DeleteObject(c->rgn); c->rgn = g; return out(DD_OK);
}
static HRESULT WINAPI c_SetHWnd(IFC *me, DWORD fl, HWND w) { DDCL *c = (DDCL *)me->o; if (fl || (w && !IsWindow(w))) return DDERR_INVALIDPARAMS; in(); c->w = w; return out(DD_OK); }     /* (a list that was set before comes back when the window goes) */

/* ---- the DirectDraw object ------------------------------------------------------------ */
#define x_QueryInterface rx_x_QueryInterface
#define x_AddRef rx_x_AddRef
#define x_Release rx_x_Release
HRESULT WINAPI rx_x_QueryInterface(IFC *me, const GUID *g, void **o)
{
    DDX *x = DDO(me); int k;
    if (!o) return DDERR_INVALIDPARAMS;
    *o = NULL;
    for (k = 0; k < NX; k++) if (!memcmp(g, x_id[k], 16)) break;
    if (!memcmp(g, &IID_IUnknown, 16)) k = 0;
    if (k == NX) { rx_log("DirectDraw has no interface {%08lX-%04X-%04X-...}", g->Data1, g->Data2, g->Data3); return E_NOINTERFACE; }
    if_add(&x->i[k], &x->ref); *o = &x->i[k]; return DD_OK;
}
ULONG WINAPI rx_x_AddRef(IFC *me) { return (ULONG)if_add(me, &DDO(me)->ref); }
ULONG WINAPI rx_x_Release(IFC *me) { return me->ref > 0 ? (ULONG)x_let(me) : 0; }
static HRESULT WINAPI x_Ok(IFC *me) { (void)me; return DD_OK; }
static HRESULT clipper(IFC **o) { DDCL *c; if (!o) return DDERR_INVALIDPARAMS; *o = NULL; c = (DDCL *)rx_alloc(sizeof *c); if (!c) return DDERR_OUTOFMEMORY; c->i.vt = vt(VT_C); c->i.o = c; c->ref = 1; *o = &c->i; return DD_OK; }
static HRESULT WINAPI x_CreateClipper(IFC *me, DWORD fl, IFC **o, void *u) { (void)me; return u ? CLASS_E_NOAGGREGATION : fl ? DDERR_INVALIDPARAMS : clipper(o); }
static HRESULT WINAPI x_CreatePalette(IFC *me, DWORD fl, PALETTEENTRY *e, IFC **o, void *u)
{
    DDPL *p;
    if (u) return CLASS_E_NOAGGREGATION;
    if (!DDO(me)->coop) return DDERR_NOCOOPERATIVELEVELSET;
    if (!o) return DDERR_INVALIDPARAMS;
    *o = NULL; if (!(fl & (DDPCAPS_1BIT | DDPCAPS_2BIT | DDPCAPS_4BIT | DDPCAPS_8BIT))) return DDERR_INVALIDPARAMS;
    p = (DDPL *)rx_alloc(sizeof *p); if (!p) return DDERR_OUTOFMEMORY;
    p->i.vt = vt(VT_P); p->i.o = p; p->ref = 1; p->caps = fl; if (e) pal_set(p, 0, pal_n(p), e);
    if (me->ver >= 4) { p->hold = me; if_add(me, &DDO(me)->ref); }
    *o = &p->i; return DD_OK;
}
static HRESULT WINAPI x_CreateSurface(IFC *me, DDSURFACEDESC2 *u, IFC **o, void *outer)
{
    DDX *x = DDO(me); DDSURFACEDESC2 d; DDSF *s, *b, *up; DWORD c, fmt; int w, h, k, vk, bb = 0, nm = 1, made = (int)(me - x->i); DMEM *um = NULL;
    if (outer) return CLASS_E_NOAGGREGATION;
    if (!o) return DDERR_INVALIDPARAMS;
    *o = NULL; if (!sizeok(me, u)) return DDERR_INVALIDPARAMS;
    memset(&d, 0, sizeof d); memcpy(&d, u, u->dwSize);
    if (!x->coop) return DDERR_NOCOOPERATIVELEVELSET;
    c = d.ddsCaps.dwCaps;                                            /* (counts without DDSD_CAPS as well) */
    if ((c & DDSCAPS_ZBUFFER) && (c & (DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_TEXTURE | DDSCAPS_3DDEVICE))) return DDERR_INVALIDCAPS;
    if (c & (DDSCAPS_OVERLAY | DDSCAPS_VIDEOPORT)) return DDERR_NOOVERLAYHW;
    if (c & DDSCAPS_ALPHA) return DDERR_NOALPHAHW;
    if (c & DDSCAPS_MIPMAP) {                                        /* the number of levels; all there can be when it is not given */
        if (!(c & DDSCAPS_TEXTURE)) return DDERR_INVALIDCAPS;
        if (d.dwFlags & DDSD_MIPMAPCOUNT) nm = (int)d.dwMipMapCount; else if (c & DDSCAPS_COMPLEX) nm = -1;
        if (nm == 0 || nm > RX_LEVELS || (nm > 1 && !(c & DDSCAPS_COMPLEX))) return DDERR_INVALIDPARAMS;
    } else if ((d.dwFlags & DDSD_MIPMAPCOUNT) && me->ver >= 4 && d.dwMipMapCount > 1) return DDERR_INVALIDCAPS;
    if ((d.ddsCaps.dwCaps2 & (DDSCAPS2_CUBEMAP | DDSCAPS2_VOLUME)) || (c & (DDSCAPS_SYSTEMMEMORY | DDSCAPS_VIDEOMEMORY)) == (DDSCAPS_SYSTEMMEMORY | DDSCAPS_VIDEOMEMORY) || (c & (DDSCAPS_FLIP | DDSCAPS_COMPLEX)) == DDSCAPS_FLIP || ((c & DDSCAPS_BACKBUFFER) && me->ver > 1)) return DDERR_INVALIDCAPS;
    if ((c & DDSCAPS_FLIP) && (d.dwFlags & DDSD_BACKBUFFERCOUNT)) bb = (int)d.dwBackBufferCount;
    if ((c & DDSCAPS_FLIP) && (bb < 1 || bb > NRING - 1)) return bb < 1 ? DDERR_INVALIDCAPS : DDERR_INVALIDPARAMS;
    in(); modeof(x, &w, &h, &fmt);
    if (c & DDSCAPS_PRIMARYSURFACE) {
        if (d.dwFlags & (DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT)) return out(DDERR_INVALIDPARAMS);
        if (x->front) return out(DDERR_PRIMARYSURFACEALREADYEXISTS);
        if (bb && !x->excl) return out(DDERR_NOEXCLUSIVEMODE);
        c |= DDSCAPS_VISIBLE | (bb ? DDSCAPS_FRONTBUFFER : 0) | (c & DDSCAPS_SYSTEMMEMORY ? 0 : DDSCAPS_VIDEOMEMORY | DDSCAPS_LOCALVIDMEM);
    } else {
        if ((d.dwFlags & (DDSD_WIDTH | DDSD_HEIGHT)) != (DDSD_WIDTH | DDSD_HEIGHT) || !d.dwWidth || !d.dwHeight || d.dwWidth > 8192 || d.dwHeight > 8192) return out(DDERR_INVALIDPARAMS);
        w = (int)d.dwWidth; h = (int)d.dwHeight;
        k = RX_MAX(w, h); vk = 1; while (k > 1) { k >>= 1; vk++; }
        if (nm < 0) nm = vk; else if (nm > vk) return out(DDERR_INVALIDPARAMS);
        if (c & DDSCAPS_ZBUFFER) {                                   /* version 1 to 3 name the bits only */
            if (d.dwFlags & DDSD_PIXELFORMAT) fmt = d.ddpfPixelFormat.dwFlags & DDPF_ZBUFFER ? pf_in(&d.ddpfPixelFormat) : 0;
            else fmt = me->ver < 4 && (d.dwFlags & DDSD_ZBUFFERBITDEPTH) ? depth(d.dwMipMapCount) : 0;
            if (!fmt) return out(DDERR_INVALIDPIXELFORMAT);
        } else if ((d.dwFlags & DDSD_PIXELFORMAT) && (fmt = pf_in(&d.ddpfPixelFormat)) == 0) { rx_log("DirectDraw surface format not available: flags %lX, FourCC %lX, %lu bits, masks %lX %lX", d.ddpfPixelFormat.dwFlags, d.ddpfPixelFormat.dwFourCC, d.ddpfPixelFormat.dwRGBBitCount, d.ddpfPixelFormat.dwRBitMask, d.ddpfPixelFormat.dwGBitMask); return out(DDERR_INVALIDPIXELFORMAT); }
        if (c & DDSCAPS_FLIP) c |= DDSCAPS_FRONTBUFFER;
        if (d.dwFlags & DDSD_LPSURFACE) {                            /* the program's own memory */
            if (!d.lpSurface || !(c & DDSCAPS_SYSTEMMEMORY) || !(d.dwFlags & DDSD_PITCH) || bb || d.lPitch < w * bypp(fmt)) return out(DDERR_INVALIDPARAMS);
            um = (DMEM *)rx_alloc(sizeof *um); if (!um) return out(DDERR_OUTOFMEMORY);
            um->ref = 1; um->p = (BYTE *)d.lpSurface;
        }
        if (!(c & DDSCAPS_SYSTEMMEMORY)) {
            int fits = x->used + bytes(fmt, w, h) * (bb + 1) <= VRAM;
            if (!fits && (c & DDSCAPS_VIDEOMEMORY)) return out(DDERR_OUTOFVIDEOMEMORY);
            c = fits ? (c | DDSCAPS_VIDEOMEMORY | DDSCAPS_LOCALVIDMEM) : ((c & ~DDSCAPS_LOCALVIDMEM) | DDSCAPS_SYSTEMMEMORY);
        }
    }
    s = surf_new(x, made, w, h, fmt, c); if (!s) { rx_free(um); return out(DDERR_OUTOFMEMORY); }
    vk = me->ver == 7 ? 4 : me->ver == 4 ? 3 : 0; if_add(&s->i[vk], &s->ref); s->caps2 = d.ddsCaps.dwCaps2;
    if (me->ver >= 4) { s->hold = me; if_add(me, &x->ref); }
    if (um) { s->m = um; s->pitch = (int)d.lPitch; } else if (!mem_new(s)) { surf_free(s); return out(DDERR_OUTOFMEMORY); }
    for (k = 0; k < bb; k++) {
        b = surf_new(x, made, w, h, fmt, (c & ~(DDSCAPS_PRIMARYSURFACE | DDSCAPS_VISIBLE | DDSCAPS_FRONTBUFFER)) | (k ? 0 : DDSCAPS_BACKBUFFER));
        if (!b) { surf_free(s); return out(DDERR_OUTOFMEMORY); }
        if_add(&b->i[vk], &b->ref); b->first = vk; b->root = s; s->ring[s->nring++] = b; if (!mem_new(b)) { surf_free(s); return out(DDERR_OUTOFMEMORY); }
    }
    for (k = 1, up = s, s->nmip = nm; k < nm; k++, up = b) {         /* the smaller levels, one behind the other */
        b = surf_new(x, made, RX_MAX(w >> k, 1), RX_MAX(h >> k, 1), fmt, c); if (!b) { surf_free(s); return out(DDERR_OUTOFMEMORY); }
        if_add(&b->i[vk], &b->ref); b->first = vk; b->mtop = s; b->nmip = nm - k; b->caps2 = s->caps2 | DDSCAPS2_MIPMAPSUBLEVEL; up->mip = b;
        if (!mem_new(b)) { surf_free(s); return out(DDERR_OUTOFMEMORY); }
    }
    for (k = 0; k < 4; k++) if (d.dwFlags & (k == 0 ? DDSD_CKDESTOVERLAY : k == 1 ? DDSD_CKDESTBLT : k == 2 ? DDSD_CKSRCOVERLAY : DDSD_CKSRCBLT)) { s->hask[k] = 1; s->key[k] = (&d.ddckCKDestOverlay)[k]; }
    if (c & DDSCAPS_PRIMARYSURFACE) { x->front = s; x->shown = GetTickCount() - 1000; rx_log("DirectDraw %d: primary surface %dx%d format %lu, %d back buffers, %s", me->ver, w, h, fmt, bb, x->excl ? "full screen" : "in a window"); }
    *o = &s->i[vk];
    return out(DD_OK);
}
static HRESULT WINAPI x_DuplicateSurface(IFC *me, IFC *si, IFC **o)
{
    DDX *x = DDO(me); DDSF *s = SURF(si), *n;
    if (!s || !o) return DDERR_INVALIDPARAMS;
    *o = NULL; in();
    if (s->root || s->nring || s->mip || s->mtop || (s->caps & DDSCAPS_PRIMARYSURFACE)) return out(DDERR_CANTDUPLICATE);
    n = surf_new(x, s->made, s->w, s->h, s->fmt, s->caps & ~(DDSCAPS_VIDEOMEMORY | DDSCAPS_LOCALVIDMEM)); if (!n) return out(DDERR_OUTOFMEMORY);
    n->caps = s->caps; n->nmip = 1; if (n->caps & DDSCAPS_VIDEOMEMORY) x->used += bytes(s->fmt, s->w, s->h);
    if (me->ver >= 4) { n->hold = me; if_add(me, &x->ref); }
    n->m = s->m; n->m->ref++; n->pitch = s->pitch; memcpy(n->key, s->key, sizeof s->key); memcpy(n->hask, s->hask, sizeof s->hask);
    *o = sif(n, sver(me->ver)); return out(DD_OK);
}
static const short g_modes[][2] = { { 320, 200 }, { 320, 240 }, { 400, 300 }, { 512, 384 }, { 640, 400 }, { 640, 480 }, { 800, 600 }, { 1024, 768 }, { 1152, 864 }, { 1280, 1024 }, { 1600, 1200 } };
static const DWORD g_depth[4] = { RXF_P8, RXF_R5G6B5, RXF_R8G8B8, RXF_X8R8G8B8 };
/* the sizes offered: up to 800x600 always (larger ones than the screen's are shown smaller), then what the screen has room for, and its own;
 * 2: not offered - a program would choose a larger picture than anybody can see - but taken (mode_set) */
static int mode_at(int k, int *w, int *h)
{
    int n = sizeof g_modes / sizeof g_modes[0], sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN), i;
    if (k < n) { *w = g_modes[k][0]; *h = g_modes[k][1]; return *w <= 800 || (*w <= sw && *h <= sh) ? 1 : 2; }     /* 2: skipped */
    if (k > n) return 0;
    for (i = 0; i < n; i++) if (g_modes[i][0] == sw && g_modes[i][1] == sh) return 0;
    *w = sw; *h = sh; return 1;
}
static void describe_mode(DDSURFACEDESC2 *d, int ver, int w, int h, DWORD fmt)
{
    memset(d, 0, sizeof *d); d->dwSize = ver >= 4 ? sizeof(DDSURFACEDESC2) : sizeof(DDSURFACEDESC);
    d->dwFlags = DDSD_HEIGHT | DDSD_WIDTH | DDSD_PITCH | DDSD_PIXELFORMAT | DDSD_REFRESHRATE; d->dwWidth = w; d->dwHeight = h; d->lPitch = pitchof(fmt, w); d->dwRefreshRate = 60; rx_pf_out(fmt, &d->ddpfPixelFormat);
}
static HRESULT WINAPI x_EnumDisplayModes(IFC *me, DWORD fl, DDSURFACEDESC2 *f, void *ctx, HRESULT (WINAPI *cb)(DDSURFACEDESC2 *, void *))
{
    int i, k, w, h, r;
    if (!cb) return DDERR_INVALIDPARAMS;                            /* (of a pixel format only the number of bits counts, as on Windows) */
    for (i = 0; i < 4; i++) for (k = 0; (r = mode_at(k, &w, &h)) != 0; k++) {
        DDSURFACEDESC2 d;
        if (r == 2) continue;
        if (f && (((f->dwFlags & DDSD_WIDTH) && f->dwWidth != (DWORD)w) || ((f->dwFlags & DDSD_HEIGHT) && f->dwHeight != (DWORD)h) || ((f->dwFlags & DDSD_REFRESHRATE) && f->dwRefreshRate && f->dwRefreshRate != 60) || ((f->dwFlags & DDSD_PIXELFORMAT) && f->ddpfPixelFormat.dwRGBBitCount != (DWORD)rx_fmt(g_depth[i])->bits))) continue;
        describe_mode(&d, me->ver, w, h, g_depth[i]); if (!(fl & DDEDM_REFRESHRATES)) d.dwRefreshRate = 0;
        if (cb(&d, ctx) == DDENUMRET_CANCEL) return DD_OK;
    }
    return DD_OK;
}
static HRESULT WINAPI x_EnumSurfaces(IFC *me, DWORD fl, DDSURFACEDESC2 *d, void *ctx, SCB cb)
{
    DDX *x = DDO(me); DDSF *s, *n;
    if (!cb || !fl || (!(fl & DDENUMSURFACES_ALL) && !d)) return DDERR_INVALIDPARAMS;
    if (!(fl & DDENUMSURFACES_DOESEXIST)) return DDERR_UNSUPPORTED;                  /* "could be created": try CreateSurface */
    if (!(fl & DDENUMSURFACES_ALL)) return DDERR_UNSUPPORTED;                        /* matching: not done */
    for (s = x->all; s; s = n) { n = s->next; if (give(s, sver(me->ver), ctx, cb) == DDENUMRET_CANCEL) break; }
    return DD_OK;
}
static HRESULT WINAPI x_GetCaps(IFC *me, DDCAPS_DX7 *a, DDCAPS_DX7 *b)
{
    DDCAPS_DX7 c; DDX *x = DDO(me); int i, k; static const DWORD blt = DDCAPS_BLT | DDCAPS_BLTCOLORFILL | DDCAPS_BLTSTRETCH | DDCAPS_COLORKEY | DDCAPS_CANCLIP | DDCAPS_CANCLIPSTRETCHED;
    if (!a && !b) return DDERR_INVALIDPARAMS;
    for (k = 0; k < 2; k++) { DDCAPS_DX7 *t = k ? b : a; if (t && t->dwSize != sizeof(DDCAPS_DX1) && t->dwSize != sizeof(DDCAPS_DX3) && t->dwSize != sizeof(DDCAPS_DX5) && t->dwSize != sizeof(DDCAPS_DX6) && t->dwSize != sizeof(DDCAPS_DX7)) return DDERR_INVALIDPARAMS; }
    memset(&c, 0, sizeof c);
    c.dwCaps = blt | DDCAPS_3D | DDCAPS_BLTDEPTHFILL | DDCAPS_GDI | DDCAPS_PALETTE | DDCAPS_READSCANLINE | DDCAPS_CANBLTSYSMEM; c.dwZBufferBitDepths = DDBD_16 | DDBD_24 | DDBD_32; c.dwNumFourCCCodes = 5;
    c.dwCaps2 = DDCAPS2_WIDESURFACES | DDCAPS2_NOPAGELOCKREQUIRED | DDCAPS2_CANRENDERWINDOWED | DDCAPS2_PRIMARYGAMMA | DDCAPS2_FLIPNOVSYNC | DDCAPS2_FLIPINTERVAL;
    c.dwCKeyCaps = c.dwSVBCKeyCaps = c.dwVSBCKeyCaps = c.dwSSBCKeyCaps = DDCKEYCAPS_SRCBLT | DDCKEYCAPS_SRCBLTCLRSPACE | DDCKEYCAPS_DESTBLT | DDCKEYCAPS_DESTBLTCLRSPACE;
    c.dwFXCaps = c.dwSVBFXCaps = c.dwVSBFXCaps = c.dwSSBFXCaps = DDFXCAPS_BLTMIRRORLEFTRIGHT | DDFXCAPS_BLTMIRRORUPDOWN | DDFXCAPS_BLTSTRETCHX | DDFXCAPS_BLTSTRETCHXN | DDFXCAPS_BLTSTRETCHY | DDFXCAPS_BLTSTRETCHYN | DDFXCAPS_BLTSHRINKX | DDFXCAPS_BLTSHRINKXN | DDFXCAPS_BLTSHRINKY | DDFXCAPS_BLTSHRINKYN;
    c.dwPalCaps = DDPCAPS_8BIT | DDPCAPS_ALLOW256 | DDPCAPS_PRIMARYSURFACE; c.dwSVBCaps = c.dwVSBCaps = c.dwSSBCaps = blt;
    c.dwVidMemTotal = VRAM; c.dwVidMemFree = VRAM - RX_MIN(x->used, VRAM); c.dwAlignStrideAlign = 8;
    for (i = 0; i < 16; i++) { DWORD n = (DWORD)i * 17; c.dwRops[n / 32] |= 1UL << (n % 32); }
    memcpy(c.dwSVBRops, c.dwRops, sizeof c.dwRops); memcpy(c.dwVSBRops, c.dwRops, sizeof c.dwRops); memcpy(c.dwSSBRops, c.dwRops, sizeof c.dwRops);
    c.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE | DDSCAPS_FRONTBUFFER | DDSCAPS_BACKBUFFER | DDSCAPS_FLIP | DDSCAPS_COMPLEX | DDSCAPS_OFFSCREENPLAIN | DDSCAPS_PALETTE | DDSCAPS_SYSTEMMEMORY | DDSCAPS_VIDEOMEMORY | DDSCAPS_LOCALVIDMEM | DDSCAPS_VISIBLE | DDSCAPS_TEXTURE | DDSCAPS_MIPMAP | DDSCAPS_3DDEVICE | DDSCAPS_ZBUFFER;
    c.ddsOldCaps.dwCaps = c.ddsCaps.dwCaps;
    for (k = 0; k < 2; k++) { DDCAPS_DX7 *t = k ? b : a; if (t) { DWORD n = t->dwSize; memcpy(t, &c, n); t->dwSize = n; } }
    return DD_OK;
}
static HRESULT WINAPI x_GetDisplayMode(IFC *me, DDSURFACEDESC2 *d) { int w, h; DWORD f, n; DDSURFACEDESC2 t; if (!d || ((n = d->dwSize) != sizeof(DDSURFACEDESC) && n != sizeof(DDSURFACEDESC2))) return DDERR_INVALIDPARAMS; modeof(DDO(me), &w, &h, &f); describe_mode(&t, me->ver, w, h, f); memcpy(d, &t, n); d->dwSize = n; return DD_OK; }
static HRESULT WINAPI x_GetFourCCCodes(IFC *me, DWORD *n, DWORD *c) { DWORD i; (void)me; if (!n) return DDERR_INVALIDPARAMS; for (i = 0; c && i < *n && i < 5; i++) c[i] = RXF_DXT(i + 1); *n = 5; return DD_OK; }
static HRESULT WINAPI x_GetGDISurface(IFC *me, IFC **o) { DDX *x = DDO(me); if (!o) return DDERR_INVALIDPARAMS; *o = NULL; if (!x->front) return DDERR_NOTFOUND; *o = sif(x->front, sver(me->ver)); return DD_OK; }
static HRESULT WINAPI x_GetMonitorFrequency(IFC *me, DWORD *f) { (void)me; if (!f) return DDERR_INVALIDPARAMS; *f = 60; return DD_OK; }
static HRESULT WINAPI x_GetScanLine(IFC *me, DWORD *l) { int w, h, y; DWORD f; if (!l) return DDERR_INVALIDPARAMS; modeof(DDO(me), &w, &h, &f); y = (int)(phase() / FRAME * h * 1.08); *l = (DWORD)y; return y >= h ? DDERR_VERTICALBLANKINPROGRESS : DD_OK; }
static HRESULT WINAPI x_GetVerticalBlankStatus(IFC *me, BOOL *b) { (void)me; if (!b) return DDERR_INVALIDPARAMS; *b = phase() > FRAME / 1.08; return DD_OK; }
static HRESULT WINAPI x_Initialize(IFC *me, GUID *g) { DDX *x = DDO(me); if (!x->raw) return DDERR_ALREADYINITIALIZED; if (g && g != (GUID *)DDCREATE_EMULATIONONLY) return DDERR_INVALIDDIRECTDRAWGUID; x->raw = 0; return DD_OK; }
static HRESULT WINAPI x_RestoreDisplayMode(IFC *me) { DDX *x = DDO(me); in(); g_mbits = 0; if (x->excl) { RECT c; GetClientRect(x->w, &c); rx_view(x->w, c.right, c.bottom, NULL); } if (x->mw) { x->mw = 0; x->seq++; } return out(DD_OK); }
static HRESULT WINAPI x_SetCooperativeLevel(IFC *me, HWND w, DWORD fl)
{
    DDX *x = DDO(me); int ex = (fl & DDSCL_EXCLUSIVE) != 0;
    if (fl & DDSCL_SETFOCUSWINDOW) {                                 /* nothing but the focus window: DirectDraw's own hooks are not needed here */
        if (fl & ~(DWORD)(DDSCL_SETFOCUSWINDOW | DDSCL_NOWINDOWCHANGES)) return DDERR_INVALIDPARAMS;
        return x->excl ? DDERR_HWNDALREADYSET : w && !IsWindow(w) ? DDERR_INVALIDPARAMS : DD_OK;
    }
    if ((ex && !(fl & DDSCL_FULLSCREEN)) || !(fl & (DDSCL_EXCLUSIVE | DDSCL_NORMAL))) return DDERR_INVALIDPARAMS;
    if (w && !IsWindow(w)) return DDERR_INVALIDPARAMS;
    if (fl & DDSCL_CREATEDEVICEWINDOW) { if (!ex) return DDERR_INVALIDPARAMS; rx_once("DDSCL_CREATEDEVICEWINDOW"); return DDERR_NOFOCUSWINDOW; }     /* (as if no focus window had been set) */
    if (ex && (!w || (GetWindowLongA(w, GWL_STYLE) & WS_CHILD))) return DDERR_INVALIDPARAMS;
    if (!ex || w != x->w) uncover(x);
    x->w = w; x->coop = fl;
    if (ex && !x->excl) { x->excl = 1; if (x->front) x->seq++; rx_cover(w, 1); }
    return DD_OK;
}
static HRESULT mode_set(DDX *x, DWORD w, DWORD h, DWORD bpp)
{
    int k, r, mw, mh; DWORD f = bpp == 8 ? RXF_P8 : bpp == 16 ? RXF_R5G6B5 : bpp == 24 ? RXF_R8G8B8 : bpp == 32 ? RXF_X8R8G8B8 : 0;
    if (!f) return DDERR_INVALIDMODE;
    for (k = 0; (r = mode_at(k, &mw, &mh)) != 0; k++) if ((DWORD)mw == w && (DWORD)mh == h) break;      /* (also the larger ones that are not offered: who asks for 1024x768 outright knows no other) */
    if (!r) return DDERR_INVALIDMODE;
    if (!x->excl) {                                                  /* a real mode change would be needed: only the one that is there */
        int sw, sh; DWORD sf; modeof(x, &sw, &sh, &sf);
        return (DWORD)sw == w && (DWORD)sh == h && rx_fmt(sf)->bits == (int)bpp ? DD_OK : DDERR_NOEXCLUSIVEMODE;
    }
    in(); g_msize = w | h << 16; g_mbits = bpp;
    { RECT d; place(x, (int)w, (int)h, &d); rx_view(x->w, (int)w, (int)h, &d); }
    if (x->mw != (int)w || x->mh != (int)h || x->mfmt != f) { x->mw = (int)w; x->mh = (int)h; x->mfmt = f; x->seq++; rx_log("DirectDraw mode %lux%lu, %lu bits", w, h, bpp); }
    return out(DD_OK);
}
static HRESULT WINAPI x_SetDisplayMode1(IFC *me, DWORD w, DWORD h, DWORD bpp) { return mode_set(DDO(me), w, h, bpp); }
static HRESULT WINAPI x_SetDisplayMode(IFC *me, DWORD w, DWORD h, DWORD bpp, DWORD hz, DWORD fl) { (void)fl; return hz && hz != 60 ? DDERR_INVALIDMODE : mode_set(DDO(me), w, h, bpp); }
static HRESULT WINAPI x_WaitForVerticalBlank(IFC *me, DWORD fl, HANDLE ev)
{
    double p; (void)ev;
    if (fl != DDWAITVB_BLOCKBEGIN && fl != DDWAITVB_BLOCKEND) return fl == DDWAITVB_BLOCKBEGINEVENT ? DDERR_UNSUPPORTED : DDERR_INVALIDPARAMS;
    in(); flush(DDO(me)); out(0);
    p = (fl == DDWAITVB_BLOCKBEGIN ? FRAME / 1.08 : FRAME) - phase(); if (p <= 0) p += FRAME;
    nap(p); return DD_OK;
}
static HRESULT WINAPI x_GetAvailableVidMem(IFC *me, DDSCAPS2 *c, DWORD *t, DWORD *f) { DDX *x = DDO(me); if (!c || (!t && !f)) return DDERR_INVALIDPARAMS; if (c->dwCaps & (DDSCAPS_NONLOCALVIDMEM | DDSCAPS_SYSTEMMEMORY)) return DDERR_INVALIDCAPS; if (t) *t = VRAM; if (f) *f = VRAM - RX_MIN(x->used, VRAM); return DD_OK; }
static HRESULT WINAPI x_GetSurfaceFromDC(IFC *me, HDC dc, IFC **o) { DDSF *s; if (!o) return DDERR_INVALIDPARAMS; *o = NULL; in(); for (s = DDO(me)->all; s; s = s->next) if (dc && s->dc == dc) { *o = sif(s, sver(me->ver)); return out(DD_OK); } return out(DDERR_NOTFOUND); }
static HRESULT WINAPI x_RestoreAllSurfaces(IFC *me) { DDSF *s; HRESULT h = DD_OK, r; in(); for (s = DDO(me)->all; s; s = s->next) if ((r = restore(s)) != DD_OK) h = r; return out(h); }
static HRESULT WINAPI x_GetDeviceIdentifier(IFC *me, DDDEVICEIDENTIFIER2 *d, DWORD fl)
{
    static const GUID id = { 0x52455844, 0x4452, 0x4157, { 0x52, 0x65, 0x74, 0x72, 0x6F, 0x45, 0x78, 0x74 } }; (void)fl;
    if (!d) return DDERR_INVALIDPARAMS;
    memset(d, 0, me->ver >= 7 ? offsetof(DDDEVICEIDENTIFIER2, dwWHQLLevel) + 4 : offsetof(DDDEVICEIDENTIFIER, guidDeviceIdentifier) + 16);     /* (without the room to the next 8 bytes) */
    lstrcpyA(d->szDriver, "rexdx.dll"); lstrcpyA(d->szDescription, "RetroExtender DirectDraw (software)"); d->guidDeviceIdentifier = id;
    return DD_OK;
}
static HRESULT WINAPI x_NoModeTest(IFC *me, void *a, DWORD b, DWORD c) { (void)me; (void)a; (void)b; (void)c; return DDERR_UNSUPPORTED; }
static HRESULT WINAPI x_EvaluateMode(IFC *me, DWORD fl, DWORD *t) { (void)me; (void)fl; (void)t; return DDERR_UNSUPPORTED; }

#define V(f) ((const void *)(f))
#define X_HEAD V(x_QueryInterface), V(x_AddRef), V(x_Release), V(x_Ok), V(x_CreateClipper), V(x_CreatePalette), V(x_CreateSurface), V(x_DuplicateSurface), V(x_EnumDisplayModes), V(x_EnumSurfaces), V(x_Ok), V(x_GetCaps), V(x_GetDisplayMode), V(x_GetFourCCCodes), \
    V(x_GetGDISurface), V(x_GetMonitorFrequency), V(x_GetScanLine), V(x_GetVerticalBlankStatus), V(x_Initialize), V(x_RestoreDisplayMode), V(x_SetCooperativeLevel)
static const void *const x_vt1[] = { X_HEAD, V(x_SetDisplayMode1), V(x_WaitForVerticalBlank) };
static const void *const x_vt[] = { X_HEAD, V(x_SetDisplayMode), V(x_WaitForVerticalBlank), V(x_GetAvailableVidMem), V(x_GetSurfaceFromDC), V(x_RestoreAllSurfaces), V(x_Ok), V(x_GetDeviceIdentifier), V(x_NoModeTest), V(x_EvaluateMode) };
static const void *const s_vt[] = {
    V(s_QueryInterface), V(s_AddRef), V(s_Release), V(s_AddAttachedSurface), V(s_NoOverlay1), V(s_Blt), V(s_BltBatch), V(s_BltFast), V(s_DeleteAttachedSurface), V(s_EnumAttachedSurfaces), V(s_EnumOverlayZOrders), V(s_Flip), V(s_GetAttachedSurface),
    V(s_Status), V(s_GetCaps), V(s_GetClipper), V(s_GetColorKey), V(s_GetDC), V(s_Status), V(s_NoOverlay2), V(s_GetPalette), V(s_GetPixelFormat), V(s_GetSurfaceDesc), V(s_Initialize), V(s_IsLost), V(s_Lock), V(s_ReleaseDC), V(s_Restore), V(s_SetClipper),
    V(s_SetColorKey), V(s_NoOverlay2), V(s_SetPalette), V(s_Unlock), V(s_UpdateOverlay), V(s_NoOverlay1), V(s_NoOverlay2), V(s_GetDDInterface), V(s_PageLock), V(s_PageLock), V(s_SetSurfaceDesc), V(s_SetPrivateData), V(s_GetPrivateData), V(s_FreePrivateData),
    V(s_GetUniquenessValue), V(s_ChangeUniquenessValue), V(s_NotTexture), V(s_NotTexture), V(s_NotTexture), V(s_NotTexture) };
static const void *const p_vt[] = { V(p_QueryInterface), V(p_AddRef), V(p_Release), V(p_GetCaps), V(p_GetEntries), V(p_Initialize), V(p_SetEntries) };
static const void *const c_vt[] = { V(c_QueryInterface), V(c_AddRef), V(c_Release), V(c_GetClipList), V(c_GetHWnd), V(c_Initialize), V(c_IsClipListChanged), V(c_SetClipList), V(c_SetHWnd) };
static const void *const g_vt[] = { V(s_QueryInterface), V(s_AddRef), V(s_Release), V(g_GetGammaRamp), V(g_SetGammaRamp) };
const RXTAB rx_tabs_dd[] = { RXTAB_OF(x_vt1, "IDirectDraw"), RXTAB_OF(x_vt, "IDirectDraw7"), RXTAB_OF(s_vt, "IDirectDrawSurface7"), RXTAB_OF(p_vt, "IDirectDrawPalette"), RXTAB_OF(c_vt, "IDirectDrawClipper"), RXTAB_OF(g_vt, "IDirectDrawGammaControl"), { NULL, 0, NULL } };
static const void *vt(int which) { return which == VT_X1 ? x_vt1 : which == VT_X ? x_vt : which == VT_S ? s_vt : which == VT_P ? p_vt : which == VT_C ? c_vt : g_vt; }

/* ---- entry points ------------------------------------------------------------------------ */
static HRESULT create(const GUID *g, int k, void **o)
{
    static const int ver[4] = { 1, 2, 4, 7 }; DDX *x; int i;
    if (g == (const GUID *)DDCREATE_HARDWAREONLY) return DDERR_NODIRECTDRAWHW;
    if (g && g != (const GUID *)DDCREATE_EMULATIONONLY) return DDERR_INVALIDDIRECTDRAWGUID;             /* (the enumeration names none but the default) */
    x = (DDX *)rx_alloc(sizeof *x); if (!x) return DDERR_OUTOFMEMORY;
    for (i = 0; i < NX; i++) { x->i[i].vt = i < 4 ? vt(i ? VT_X : VT_X1) : rx_d3d_vt(i - 4); x->i[i].o = x; x->i[i].ver = i < 4 ? ver[i] : i == 7 ? 7 : i - 3; }
    if_add(&x->i[k], &x->ref); in(); x->next = g_dd; g_dd = x; out(0);
    *o = &x->i[k]; return DD_OK;
}
HRESULT WINAPI rxe_DirectDrawCreate(GUID *g, void **o, void *u) { if (!o) return DDERR_INVALIDPARAMS; *o = NULL; return u ? CLASS_E_NOAGGREGATION : create(g, 0, o); }
HRESULT WINAPI rxe_DirectDrawCreateEx(GUID *g, void **o, const GUID *id, void *u) { if (!o) return DDERR_INVALIDPARAMS; *o = NULL; if (u) return CLASS_E_NOAGGREGATION; return memcmp(id, &IID_IDirectDraw7, 16) ? DDERR_INVALIDPARAMS : create(g, 3, o); }
HRESULT WINAPI rxe_DirectDrawCreateClipper(DWORD fl, void **o, void *u) { return fl || u ? DDERR_INVALIDPARAMS : clipper((IFC **)o); }
HRESULT WINAPI rxe_DirectDrawEnumerateA(BOOL (WINAPI *cb)(GUID *, LPSTR, LPSTR, void *), void *c) { if (!cb) return DDERR_INVALIDPARAMS; cb(NULL, "Primary Display Driver", "display", c); return DD_OK; }
/* the wide versions have never worked on Windows; programs count on it */
HRESULT WINAPI rxe_DirectDrawEnumerateW(BOOL (WINAPI *cb)(GUID *, LPWSTR, LPWSTR, void *), void *c) { (void)c; return cb ? DDERR_UNSUPPORTED : DDERR_INVALIDPARAMS; }
HRESULT WINAPI rxe_DirectDrawEnumerateExA(BOOL (WINAPI *cb)(GUID *, LPSTR, LPSTR, void *, HANDLE), void *c, DWORD fl) { if (!cb || (fl & ~7UL)) return DDERR_INVALIDPARAMS; cb(NULL, "Primary Display Driver", "display", c, NULL); return DD_OK; }
HRESULT WINAPI rxe_DirectDrawEnumerateExW(BOOL (WINAPI *cb)(GUID *, LPWSTR, LPWSTR, void *, HANDLE), void *c, DWORD fl) { (void)cb; (void)c; (void)fl; return DDERR_UNSUPPORTED; }
HRESULT rx_ddraw_com(const GUID *id, void **o)                      /* CoCreateInstance */
{
    void *x; HRESULT h = create(NULL, 0, &x);
    if (h != DD_OK) return h;
    DDO((IFC *)x)->raw = 1; h = x_QueryInterface((IFC *)x, id, o); x_Release((IFC *)x); return h;
}
HRESULT rx_clipper_com(const GUID *id, void **o)
{
    IFC *c; HRESULT h = clipper(&c);
    if (h != DD_OK) return h;
    ((DDCL *)c->o)->raw = 1; h = c_QueryInterface(c, id, o); c_Release(c); return h;
}
