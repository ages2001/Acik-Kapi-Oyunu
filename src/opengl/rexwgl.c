/*
 * rexwgl.c - RetroExtender OpenGL (OPENGL32.DLL): the Windows side of Mesa's
 *            software rasteriser
 * by ages2001
 *
 * Windows got OpenGL with NT 3.5 and Windows 95 OSR 2; NT 3.1 has neither
 * OPENGL32.DLL nor the pixel format functions of GDI32 (REXSHIM has those
 * and passes them on to the wgl... functions here, src/shim/shimapi14.c).
 * This file takes the place of Mesa's own drivers/windows/gdi: that one
 * names its buffers by the HDC (a program that gets a fresh one for every
 * frame would get a new picture each time), draws into a DIB section (NT 3.1
 * has none) and does not support 16 and 256 colours.
 *
 *   - the picture of a window belongs to the window; its size is looked at in
 *     wglMakeCurrent, glViewport and SwapBuffers
 *   - it is memory, A8R8G8B8, the bottom row first, and is brought to the
 *     screen by REXDX's dxscreen.c: any colour depth, dithered where needed
 *   - pixel formats: 32 and 24 bits, double and single buffered, depth 24 or
 *     16 with or without stencil and accumulation buffer
 *   - what is not done says so: no swap interval (GDI knows no retrace),
 *     no bitmaps as targets, no font outlines, no layers, no GL above 2.1
 */
#include <windows.h>
#include "main/glheader.h"
#include "main/imports.h"
#include "main/context.h"
#include "main/extensions.h"
#include "main/fbobject.h"
#include "main/formats.h"
#include "main/framebuffer.h"
#include "main/macros.h"
#include "main/mtypes.h"
#include "main/renderbuffer.h"
#include "main/version.h"
#include "glapi/glapi.h"
#include "drivers/common/driverfuncs.h"
#include "drivers/common/meta.h"
#include "swrast/swrast.h"
#include "swrast/s_context.h"
#include "swrast/s_renderbuffer.h"
#include "swrast_setup/swrast_setup.h"
#include "tnl/tnl.h"
#include "tnl/t_context.h"
#include "tnl/t_pipeline.h"
#include "vbo/vbo.h"
#include "rexdx.h"

#define WGL WINGDIAPI
#ifndef ERROR_INVALID_PIXEL_FORMAT
#define ERROR_INVALID_PIXEL_FORMAT 2000
#endif

/* ---- pixel formats ------------------------------------------------------ */
typedef struct { BYTE dbl, alpha, depth, stencil, accum; } PF;
static const PF g_pf[] = {
    { 1, 8, 24, 8, 0 },  { 1, 0, 24, 8, 0 },  { 1, 8, 16, 0, 0 }, { 1, 0, 16, 0, 0 },
    { 1, 8, 24, 8, 16 }, { 1, 8, 0, 0, 0 },
    { 0, 8, 24, 8, 0 },  { 0, 0, 24, 8, 0 },  { 0, 8, 16, 0, 0 }, { 0, 0, 16, 0, 0 },
    { 0, 8, 24, 8, 16 }, { 0, 8, 0, 0, 0 }
};
#define NPF ((int)(sizeof g_pf / sizeof g_pf[0]))
static const char P_PF[] = "RexGL.PixelFormat";
static struct { HDC dc; int pf; } g_mdc[8];             /* memory DCs: only so that the format is told */

static void describe(int i, PIXELFORMATDESCRIPTOR *p)
{
    const PF *f = &g_pf[i - 1];
    memset(p, 0, sizeof *p);
    p->nSize = sizeof *p; p->nVersion = 1;
    p->dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | (f->dbl ? PFD_DOUBLEBUFFER | 0x00000400UL /* PFD_SWAP_COPY */ : 0);
    p->iPixelType = PFD_TYPE_RGBA; p->cColorBits = (BYTE)(24 + f->alpha);
    p->cRedBits = p->cGreenBits = p->cBlueBits = 8; p->cRedShift = 16; p->cGreenShift = 8; p->cBlueShift = 0;
    p->cAlphaBits = f->alpha; p->cAlphaShift = (BYTE)(f->alpha ? 24 : 0);
    p->cAccumBits = (BYTE)(f->accum * 4); p->cAccumRedBits = p->cAccumGreenBits = p->cAccumBlueBits = p->cAccumAlphaBits = f->accum;
    p->cDepthBits = f->depth; p->cStencilBits = f->stencil; p->iLayerType = PFD_MAIN_PLANE;
}
WGL int WINAPI wglDescribePixelFormat(HDC dc, int i, UINT n, PIXELFORMATDESCRIPTOR *p)
{
    PIXELFORMATDESCRIPTOR d;
    if (!p) return NPF;
    if (i < 1 || i > NPF) { SetLastError(ERROR_INVALID_PIXEL_FORMAT); return 0; }
    describe(i, &d); memcpy(p, &d, n < sizeof d ? n : sizeof d);
    return NPF;
}
/* how far a format is from what is asked; -1: not possible */
static int distance(const PF *f, int dbl, int color, int alpha, int depth, int stencil, int accum)
{
    int d = 0;
    if (dbl >= 0 && f->dbl != dbl) return -1;
    if (depth > f->depth) d += 200 + depth - f->depth; else d += (f->depth - depth) / 4;
    if (stencil > f->stencil) d += 150; else d += f->stencil - stencil;
    if (accum && !f->accum) d += 120; else if (!accum && f->accum) d += 16;
    if (alpha && !f->alpha) d += 100; else if (!alpha && f->alpha) d += color >= 32 ? 0 : 1;
    return d;
}
WGL int WINAPI wglChoosePixelFormat(HDC dc, const PIXELFORMATDESCRIPTOR *p)
{
    int i, best = 0, bd = 0x7FFFFFFF;
    if (!p || (p->nSize && p->nSize < 32)) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    if (p->iPixelType != PFD_TYPE_RGBA || (p->dwFlags & PFD_DRAW_TO_BITMAP)) { SetLastError(ERROR_INVALID_PIXEL_FORMAT); return 0; }
    for (i = 0; i < NPF; i++) {
        int d = distance(&g_pf[i], (p->dwFlags & PFD_DOUBLEBUFFER_DONTCARE) ? -1 : (p->dwFlags & PFD_DOUBLEBUFFER) != 0, p->cColorBits, p->cAlphaBits,
                         (p->dwFlags & 0x20000000UL /* PFD_DEPTH_DONTCARE */) ? 0 : p->cDepthBits, p->cStencilBits, p->cAccumBits);
        if (d >= 0 && d < bd) { bd = d; best = i + 1; }
    }
    if (!best) SetLastError(ERROR_INVALID_PIXEL_FORMAT);
    return best;
}
WGL int WINAPI wglGetPixelFormat(HDC dc)
{
    HWND w = WindowFromDC(dc); int i;
    if (w) i = (int)(INT_PTR)GetPropA(w, P_PF);
    else { int k; for (k = i = 0; k < 8; k++) if (g_mdc[k].dc == dc) i = g_mdc[k].pf; }
    if (!i) SetLastError(ERROR_INVALID_PIXEL_FORMAT);
    return i;
}
WGL BOOL WINAPI wglSetPixelFormat(HDC dc, int i, const PIXELFORMATDESCRIPTOR *p)
{
    HWND w = WindowFromDC(dc); int have;
    if (i < 1 || i > NPF) { SetLastError(ERROR_INVALID_PIXEL_FORMAT); return FALSE; }
    have = wglGetPixelFormat(dc);
    if (have) { if (have == i) { SetLastError(0); return TRUE; } SetLastError(ERROR_INVALID_PIXEL_FORMAT); return FALSE; }     /* once for a window */
    if (w) return SetPropA(w, P_PF, (HANDLE)(INT_PTR)i);
    memmove(g_mdc + 1, g_mdc, sizeof g_mdc - sizeof g_mdc[0]); g_mdc[0].dc = dc; g_mdc[0].pf = i;
    return TRUE;
}

/* ---- the picture of a window -------------------------------------------- */
typedef struct RFB { struct gl_framebuffer base; HWND w; HDC mdc; int front; struct RFB *next; } RFB;
typedef struct RCTX { struct gl_context gl; int pf; HDC dc, rdc; DWORD tid; void *tri; } RCTX;
static RFB *g_fb; static RCTX *g_ctx[64];
static CRITICAL_SECTION g_cs;
/* rextri.c: triangles through REXDX's rasteriser, and the formats it needs */
void **rxgl_slot(struct gl_context *g) { return &((RCTX *)g)->tri; }
void rxt_init(struct gl_context *ctx); void rxt_free(struct gl_context *ctx); void rxt_prim(struct gl_context *ctx);
gl_format rxt_texformat(struct gl_context *ctx, GLint internal, GLenum format, GLenum type);
void rxt_copytex(struct gl_context *ctx, struct gl_texture_image *im, GLint tx, GLint ty, struct gl_renderbuffer *rb, GLint x, GLint y, GLsizei w, GLsizei h);
struct gl_renderbuffer *rxt_renderbuffer(struct gl_context *ctx, GLuint name);
void rxt_window_depth(struct gl_framebuffer *fb, int depth, int stencil);

static struct gl_config *visual(int pf)
{
    const PF *f = &g_pf[pf - 1];           /* (a depth buffer always has 24 bits, also for the formats that promise 16) */
    return _mesa_create_visual(f->dbl, GL_FALSE, 8, 8, 8, f->alpha, f->depth ? 24 : 0, f->stencil, f->accum, f->accum, f->accum, f->alpha ? f->accum : 0, 0);
}
static GLboolean color_storage(struct gl_context *ctx, struct gl_renderbuffer *rb, GLenum ifmt, GLuint w, GLuint h)
{
    struct swrast_renderbuffer *s = swrast_renderbuffer(rb);
    if (ifmt == GL_RGB) { rb->Format = MESA_FORMAT_XRGB8888; rb->_BaseFormat = GL_RGB; } else { rb->Format = MESA_FORMAT_ARGB8888; rb->_BaseFormat = GL_RGBA; }
    free(s->Buffer); s->Buffer = NULL; s->RowStride = w * 4;
    if (w && h) {
        s->Buffer = calloc(h, w * 4);
        if (!s->Buffer) { rb->Width = rb->Height = 0; _mesa_error(ctx, GL_OUT_OF_MEMORY, "colour buffer %u x %u", w, h); return GL_FALSE; }
    }
    rb->Width = w; rb->Height = h;
    return GL_TRUE;
}
static void color_delete(struct gl_renderbuffer *rb) { free(swrast_renderbuffer(rb)->Buffer); free(rb); }
static void add_color(struct gl_framebuffer *fb, gl_buffer_index b, int alpha)
{
    struct swrast_renderbuffer *s = CALLOC_STRUCT(swrast_renderbuffer);
    if (!s) return;
    _mesa_init_renderbuffer(&s->Base, 0);
    s->Base.InternalFormat = alpha ? GL_RGBA : GL_RGB; s->Base.AllocStorage = color_storage; s->Base.Delete = color_delete;
    _mesa_add_renderbuffer(fb, b, &s->Base);
}
static void dc_size(HWND w, HDC dc, GLuint *cx, GLuint *cy)
{
    RECT r;
    if (w) GetClientRect(w, &r); else { r.left = r.top = 0; r.right = GetDeviceCaps(dc, HORZRES); r.bottom = GetDeviceCaps(dc, VERTRES); }
    *cx = r.right > r.left ? r.right - r.left : 1; *cy = r.bottom > r.top ? r.bottom - r.top : 1;
}
static RFB *find_fb(HWND w, HDC dc) { RFB *f; for (f = g_fb; f; f = f->next) if (w ? f->w == w : !f->w && f->mdc == dc) return f; return NULL; }
static RFB *get_fb(HDC dc, int pf)
{
    HWND w = WindowFromDC(dc); RFB *f = find_fb(w, dc), **pp; struct gl_config *v; GLuint cx, cy; int i;
    if (f) return f;
    /* the pictures of windows that are gone */
    for (pp = &g_fb; (f = *pp) != NULL; ) {
        int used = 0;
        for (i = 0; i < 64; i++) if (g_ctx[i] && (g_ctx[i]->gl.WinSysDrawBuffer == &f->base || g_ctx[i]->gl.WinSysReadBuffer == &f->base)) used = 1;
        if (f->w && !IsWindow(f->w) && !used) { struct gl_framebuffer *b = &f->base; *pp = f->next; _mesa_reference_framebuffer(&b, NULL); }
        else pp = &f->next;
    }
    f = CALLOC_STRUCT(RFB); v = visual(pf);
    if (!f || !v) { free(f); return NULL; }
    _mesa_initialize_window_framebuffer(&f->base, v);
    if (g_pf[pf - 1].dbl) add_color(&f->base, BUFFER_BACK_LEFT, g_pf[pf - 1].alpha);
    add_color(&f->base, BUFFER_FRONT_LEFT, g_pf[pf - 1].alpha);
    rxt_window_depth(&f->base, v->haveDepthBuffer, v->haveStencilBuffer);
    _swrast_add_soft_renderbuffers(&f->base, GL_FALSE, GL_FALSE, GL_FALSE, v->haveAccumBuffer, GL_FALSE, GL_FALSE);
    _mesa_destroy_visual(v);
    f->w = w; f->mdc = w ? NULL : dc; f->next = g_fb; g_fb = f;
    dc_size(w, dc, &cx, &cy);
    _mesa_resize_framebuffer(NULL, &f->base, cx, cy);
    return f;
}
static void fit(struct gl_context *ctx, RFB *f)
{
    GLuint cx, cy;
    if (f->w && (!IsWindow(f->w) || IsIconic(f->w))) return;
    dc_size(f->w, f->mdc, &cx, &cy);
    if (cx != f->base.Width || cy != f->base.Height) { _mesa_resize_framebuffer(ctx, &f->base, cx, cy); if (ctx) ctx->NewState |= _NEW_BUFFERS; }
}
static BYTE *bits_of(RFB *f, gl_buffer_index b) { struct gl_renderbuffer *r = f->base.Attachment[b].Renderbuffer; return r ? swrast_renderbuffer(r)->Buffer : NULL; }
static void show(RFB *f, gl_buffer_index b)
{
    RXIMG im; BYTE *p = bits_of(f, b); int w = f->base.Width, h = f->base.Height;
    if (!p || !f->w || !IsWindow(f->w)) return;
    memset(&im, 0, sizeof im);
    im.bits = p + (h - 1) * w * 4; im.pitch = -w * 4; im.w = w; im.h = h; im.fmt = RXF_X8R8G8B8;      /* the bottom row is the first in memory */
    rx_show(f->w, &im, NULL, NULL, 0);
}

/* ---- what Mesa asks its driver ------------------------------------------ */
static const GLubyte *drv_string(struct gl_context *ctx, GLenum n) { return n == GL_RENDERER ? (const GLubyte *)"RetroExtender software renderer (Mesa swrast)" : NULL; }
static void drv_state(struct gl_context *ctx, GLbitfield s)
{
    _swrast_InvalidateState(ctx, s); _swsetup_InvalidateState(ctx, s); _vbo_InvalidateState(ctx, s); _tnl_InvalidateState(ctx, s);
}
static void drv_size(struct gl_framebuffer *b, GLuint *w, GLuint *h) { RFB *f = (RFB *)b; dc_size(f->w, f->mdc, w, h); }
static void drv_viewport(struct gl_context *ctx, GLint x, GLint y, GLsizei w, GLsizei h)
{
    if (ctx->WinSysDrawBuffer && ctx->WinSysDrawBuffer->Name == 0 && ctx->WinSysDrawBuffer != _mesa_get_incomplete_framebuffer()) fit(ctx, (RFB *)ctx->WinSysDrawBuffer);
}
/* glFlush, glFinish: what was drawn into the front buffer is seen now */
static void drv_flush(struct gl_context *ctx)
{
    RFB *f = (RFB *)ctx->WinSysDrawBuffer;
    if (!f || &f->base == _mesa_get_incomplete_framebuffer()) return;
    if (!f->base.Visual.doubleBufferMode || (f->front && ctx->DrawBuffer == &f->base && ctx->DrawBuffer->_NumColorDrawBuffers &&
        ctx->DrawBuffer->_ColorDrawBufferIndexes[0] == BUFFER_FRONT_LEFT)) show(f, BUFFER_FRONT_LEFT);
}
/* the front buffer of a double-buffered window is only filled once a program uses it */
static void front_wanted(struct gl_context *ctx, GLenum b)
{
    RFB *f = (RFB *)ctx->WinSysDrawBuffer; BYTE *s, *d;
    if (!f || &f->base == _mesa_get_incomplete_framebuffer() || ctx->DrawBuffer != &f->base || f->front || !f->base.Visual.doubleBufferMode) return;
    if (b != GL_FRONT && b != GL_FRONT_LEFT && b != GL_FRONT_AND_BACK && b != GL_LEFT) return;
    s = bits_of(f, BUFFER_BACK_LEFT); d = bits_of(f, BUFFER_FRONT_LEFT);
    if (s && d) memcpy(d, s, f->base.Width * f->base.Height * 4);
    f->front = 1;
}
static void drv_drawbuf(struct gl_context *ctx, GLenum b) { front_wanted(ctx, b); }
static void drv_readbuf(struct gl_context *ctx, GLenum b) { front_wanted(ctx, b); }

static void (*g_prim)(struct gl_context *, GLenum);
static void drv_prim(struct gl_context *ctx, GLenum mode) { rxt_prim(ctx); g_prim(ctx, mode); }

/* ---- contexts ----------------------------------------------------------- */
static RCTX *new_ctx(int pf, RCTX *share)
{
    struct dd_function_table fn; struct gl_config *v; RCTX *c = CALLOC_STRUCT(RCTX); struct gl_context *g; int i;
    if (!c) return NULL;
    g = &c->gl; v = visual(pf);
    _mesa_init_driver_functions(&fn);
    fn.GetString = drv_string; fn.UpdateState = drv_state; fn.GetBufferSize = drv_size; fn.Viewport = drv_viewport; fn.Flush = drv_flush;
    fn.DrawBuffer = drv_drawbuf; fn.ReadBuffer = drv_readbuf; fn.ChooseTextureFormat = rxt_texformat; fn.NewRenderbuffer = rxt_renderbuffer; fn.CopyTexSubImage2D = rxt_copytex;
    if (!v || !_mesa_initialize_context(g, API_OPENGL, v, share ? &share->gl : NULL, &fn, c)) { if (v) _mesa_destroy_visual(v); free(c); return NULL; }
    _mesa_destroy_visual(v);
    _mesa_enable_sw_extensions(g); _mesa_enable_1_3_extensions(g); _mesa_enable_1_4_extensions(g);
    _mesa_enable_1_5_extensions(g); _mesa_enable_2_0_extensions(g); _mesa_enable_2_1_extensions(g);
    _mesa_meta_init(g);
    if (!_swrast_CreateContext(g) || !_vbo_CreateContext(g) || !_tnl_CreateContext(g) || !_swsetup_CreateContext(g)) { _mesa_free_context_data(g); free(c); return NULL; }
    rxt_init(g);
    TNL_CONTEXT(g)->Driver.RunPipeline = _tnl_run_pipeline;
    _swsetup_Wakeup(g); g_prim = TNL_CONTEXT(g)->Driver.Render.PrimitiveNotify; TNL_CONTEXT(g)->Driver.Render.PrimitiveNotify = drv_prim;
    c->pf = pf;
    for (i = 0; i < 64; i++) if (!g_ctx[i]) { g_ctx[i] = c; break; }
    if (i == 64) { SetLastError(ERROR_NO_SYSTEM_RESOURCES); return NULL; }
    return c;
}
static int is_ctx(const void *h) { int i; for (i = 0; h && i < 64; i++) if (g_ctx[i] == h) return 1; if (h) SetLastError(ERROR_INVALID_HANDLE); return 0; }
static RCTX *cur(void) { struct gl_context *g = _mesa_get_current_context(); return (RCTX *)g; }

WGL HGLRC WINAPI wglCreateContext(HDC dc)
{
    int pf = wglGetPixelFormat(dc); RCTX *c;
    if (!pf) return NULL;
    EnterCriticalSection(&g_cs); c = new_ctx(pf, NULL); LeaveCriticalSection(&g_cs);
    rx_log("OpenGL context %lx, pixel format %lu", (DWORD)(ULONG_PTR)c, (DWORD)pf);
    return (HGLRC)c;
}
WGL HGLRC WINAPI wglCreateLayerContext(HDC dc, int layer) { if (layer) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; } return wglCreateContext(dc); }
static BOOL make_current(HDC dc, HDC rdc, RCTX *c)
{
    RFB *d, *r; int pf; RCTX *o = cur();
    if (!c) {
        if (o) { o->tid = 0; _mesa_make_current(NULL, NULL, NULL); }
        return TRUE;
    }
    if (!is_ctx(c)) return FALSE;
    if (c->tid && c->tid != GetCurrentThreadId()) { SetLastError(ERROR_BUSY); return FALSE; }
    pf = wglGetPixelFormat(dc);
    if (!pf || g_pf[pf - 1].dbl != g_pf[c->pf - 1].dbl) { SetLastError(ERROR_INVALID_PIXEL_FORMAT); return FALSE; }
    EnterCriticalSection(&g_cs);
    d = get_fb(dc, pf); r = rdc == dc ? d : get_fb(rdc, wglGetPixelFormat(rdc) ? wglGetPixelFormat(rdc) : pf);
    if (d && r) {
        if (o && o != c) o->tid = 0;
        fit(NULL, d); if (r != d) fit(NULL, r);
        c->dc = dc; c->rdc = rdc; c->tid = GetCurrentThreadId();
        _mesa_make_current(&c->gl, &d->base, &r->base);
    }
    LeaveCriticalSection(&g_cs);
    if (!d || !r) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    return TRUE;
}
WGL BOOL WINAPI wglMakeCurrent(HDC dc, HGLRC h) { return make_current(dc, dc, (RCTX *)h); }
WGL HGLRC WINAPI wglGetCurrentContext(void) { return (HGLRC)cur(); }
WGL HDC WINAPI wglGetCurrentDC(void) { RCTX *c = cur(); return c ? c->dc : NULL; }
WGL BOOL WINAPI wglDeleteContext(HGLRC h)
{
    RCTX *c = (RCTX *)h; int i;
    if (!is_ctx(c)) return FALSE;
    if (c->tid && c->tid != GetCurrentThreadId()) { SetLastError(ERROR_BUSY); return FALSE; }
    EnterCriticalSection(&g_cs);
    /* Mesa frees a context's objects with the context current */
    if (cur() == c) _mesa_make_current(NULL, NULL, NULL);
    for (i = 0; i < 64; i++) if (g_ctx[i] == c) g_ctx[i] = NULL;
    _mesa_meta_free(&c->gl);
    rxt_free(&c->gl);
    _swsetup_DestroyContext(&c->gl); _tnl_DestroyContext(&c->gl); _vbo_DestroyContext(&c->gl); _swrast_DestroyContext(&c->gl);
    _mesa_free_context_data(&c->gl);
    free(c);
    LeaveCriticalSection(&g_cs);
    return TRUE;
}
WGL BOOL WINAPI wglShareLists(HGLRC a, HGLRC b)
{
    if (!is_ctx(a) || !is_ctx(b)) return FALSE;
    return _mesa_share_state(&((RCTX *)b)->gl, &((RCTX *)a)->gl);
}
WGL BOOL WINAPI wglCopyContext(HGLRC a, HGLRC b, UINT mask)
{
    if (!is_ctx(a) || !is_ctx(b)) return FALSE;
    _mesa_copy_context(&((RCTX *)a)->gl, &((RCTX *)b)->gl, mask);
    return TRUE;
}
WGL BOOL WINAPI wglSwapBuffers(HDC dc)
{
    HWND w = WindowFromDC(dc); RCTX *c = cur(); RFB *f;
    EnterCriticalSection(&g_cs); f = find_fb(w, dc); LeaveCriticalSection(&g_cs);
    if (!f) { SetLastError(wglGetPixelFormat(dc) ? 0 : ERROR_INVALID_PIXEL_FORMAT); return wglGetPixelFormat(dc) != 0; }
    if (c && c->gl.WinSysDrawBuffer == &f->base) _mesa_notifySwapBuffers(&c->gl);
    if (!f->base.Visual.doubleBufferMode) { show(f, BUFFER_FRONT_LEFT); return TRUE; }
    show(f, BUFFER_BACK_LEFT);
    if (f->front) { BYTE *s = bits_of(f, BUFFER_BACK_LEFT), *d = bits_of(f, BUFFER_FRONT_LEFT); if (s && d) memcpy(d, s, f->base.Width * f->base.Height * 4); }
    if (c && c->gl.WinSysDrawBuffer == &f->base) fit(&c->gl, f);
    return TRUE;
}
WGL BOOL WINAPI wglSwapLayerBuffers(HDC dc, UINT planes) { return (planes & 1) ? wglSwapBuffers(dc) : TRUE; }
WGL BOOL WINAPI wglDescribeLayerPlane(HDC dc, int pf, int layer, UINT n, LPLAYERPLANEDESCRIPTOR d) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
WGL int WINAPI wglGetLayerPaletteEntries(HDC dc, int layer, int first, int n, COLORREF *c) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
WGL int WINAPI wglSetLayerPaletteEntries(HDC dc, int layer, int first, int n, const COLORREF *c) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
WGL BOOL WINAPI wglRealizeLayerPalette(HDC dc, int layer, BOOL on) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }

/* ---- fonts as display lists --------------------------------------------- */
/* one glBitmap for each character, as the font draws it into a black and white bitmap */
static BOOL font_bitmaps(HDC dc, DWORD first, DWORD count, DWORD list, int wide)
{
    TEXTMETRICA tm; HDC m; HBITMAP b, ob; HFONT of; DWORD i; int cw, ch, pad; BOOL ok = TRUE;
    struct { BITMAPINFOHEADER h; DWORD c[2]; } bi; BYTE *bits; GLint al, sb, lf, rl, sr, sp;
    if (!cur()) { SetLastError(ERROR_INVALID_FUNCTION); return FALSE; }
    if (!GetTextMetricsA(dc, &tm)) return FALSE;
    pad = tm.tmHeight / 2 + 2; cw = tm.tmMaxCharWidth * 2 + 2 * pad; cw = (cw + 31) & ~31; ch = tm.tmHeight;
    m = CreateCompatibleDC(dc); b = CreateBitmap(cw, ch, 1, 1, NULL); bits = malloc(cw / 8 * ch);
    if (!m || !b || !bits) { if (m) DeleteDC(m); if (b) DeleteObject(b); free(bits); return FALSE; }
    ob = SelectObject(m, b); of = SelectObject(m, GetCurrentObject(dc, OBJ_FONT));
    SetTextColor(m, RGB(255, 255, 255)); SetBkColor(m, 0); SetBkMode(m, OPAQUE); SetTextAlign(m, TA_LEFT | TA_TOP);
    memset(&bi, 0, sizeof bi); bi.h.biSize = sizeof bi.h; bi.h.biWidth = cw; bi.h.biHeight = ch; bi.h.biPlanes = 1; bi.h.biBitCount = 1; bi.c[1] = 0xFFFFFF;
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &al); glGetIntegerv(GL_UNPACK_SWAP_BYTES, &sb); glGetIntegerv(GL_UNPACK_LSB_FIRST, &lf);
    glGetIntegerv(GL_UNPACK_ROW_LENGTH, &rl); glGetIntegerv(GL_UNPACK_SKIP_ROWS, &sr); glGetIntegerv(GL_UNPACK_SKIP_PIXELS, &sp);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4); glPixelStorei(GL_UNPACK_SWAP_BYTES, 0); glPixelStorei(GL_UNPACK_LSB_FIRST, 0);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0); glPixelStorei(GL_UNPACK_SKIP_ROWS, 0); glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
    for (i = 0; i < count && ok; i++) {
        WCHAR wc = (WCHAR)(first + i); char c = (char)(first + i); INT adv = tm.tmAveCharWidth;
        if (wide) GetCharWidthW(dc, first + i, first + i, &adv); else GetCharWidthA(dc, first + i, first + i, &adv);
        PatBlt(m, 0, 0, cw, ch, BLACKNESS);
        if (wide) TextOutW(m, pad, 0, &wc, 1); else TextOutA(m, pad, 0, &c, 1);
        GdiFlush();
        SelectObject(m, ob);
        ok = GetDIBits(m, b, 0, ch, bits, (BITMAPINFO *)&bi, DIB_RGB_COLORS) != 0;
        SelectObject(m, b);
        glNewList(list + i, GL_COMPILE);
        glBitmap(cw, ch, (GLfloat)pad, (GLfloat)tm.tmDescent, (GLfloat)adv, 0, bits);
        glEndList();
    }
    glPixelStorei(GL_UNPACK_ALIGNMENT, al); glPixelStorei(GL_UNPACK_SWAP_BYTES, sb); glPixelStorei(GL_UNPACK_LSB_FIRST, lf);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, rl); glPixelStorei(GL_UNPACK_SKIP_ROWS, sr); glPixelStorei(GL_UNPACK_SKIP_PIXELS, sp);
    SelectObject(m, of); SelectObject(m, ob); DeleteDC(m); DeleteObject(b); free(bits);
    return ok;
}
WGL BOOL WINAPI wglUseFontBitmapsA(HDC dc, DWORD f, DWORD n, DWORD l) { return font_bitmaps(dc, f, n, l, 0); }
WGL BOOL WINAPI wglUseFontBitmapsW(HDC dc, DWORD f, DWORD n, DWORD l) { return font_bitmaps(dc, f, n, l, 1); }
WGL BOOL WINAPI wglUseFontOutlinesA(HDC dc, DWORD f, DWORD n, DWORD l, FLOAT dev, FLOAT ex, int fmt, LPGLYPHMETRICSFLOAT g)
{ rx_once("wglUseFontOutlines"); SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
WGL BOOL WINAPI wglUseFontOutlinesW(HDC dc, DWORD f, DWORD n, DWORD l, FLOAT dev, FLOAT ex, int fmt, LPGLYPHMETRICSFLOAT g)
{ rx_once("wglUseFontOutlines"); SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }

/* ---- WGL extensions ----------------------------------------------------- */
static const char g_ext[] = "WGL_ARB_extensions_string WGL_EXT_extensions_string WGL_ARB_pixel_format WGL_ARB_make_current_read WGL_ARB_create_context";
static const char *WINAPI ext_arb(HDC dc) { return g_ext; }
static const char *WINAPI ext_ext(void) { return g_ext; }
static BOOL WINAPI mcr(HDC d, HDC r, HGLRC c) { return make_current(d, r, (RCTX *)c); }
static HDC WINAPI cur_read(void) { RCTX *c = cur(); return c ? c->rdc : NULL; }
/* the value of a WGL_ARB_pixel_format attribute; 0: unknown name */
static int attrib(int pf, int a, int *v)
{
    const PF *f = &g_pf[pf - 1];
    switch (a) {
    case 0x2000: *v = NPF; break;                               /* NUMBER_PIXEL_FORMATS */
    case 0x2001: *v = 1; break;                                 /* DRAW_TO_WINDOW */
    case 0x2002: *v = 0; break;                                 /* DRAW_TO_BITMAP */
    case 0x2003: *v = 0x2027; break;                            /* ACCELERATION: FULL - asked for by nearly every program */
    case 0x2004: case 0x2005: *v = 0; break;                    /* NEED_PALETTE, NEED_SYSTEM_PALETTE */
    case 0x2006: *v = 0; break;                                 /* SWAP_LAYER_BUFFERS */
    case 0x2007: *v = 0x2029; break;                            /* SWAP_METHOD: COPY */
    case 0x2008: case 0x2009: *v = 0; break;                    /* overlays, underlays */
    case 0x200A: case 0x200B: case 0x200C: case 0x200D: case 0x200E: case 0x200F: *v = 0; break;
    case 0x2010: *v = 1; break;                                 /* SUPPORT_OPENGL */
    case 0x2011: *v = f->dbl; break;                            /* DOUBLE_BUFFER */
    case 0x2012: *v = 0; break;                                 /* STEREO */
    case 0x2013: *v = 0x202B; break;                            /* PIXEL_TYPE: TYPE_RGBA */
    case 0x2014: *v = 24 + f->alpha; break;                     /* COLOR_BITS */
    case 0x2015: case 0x2017: case 0x2019: *v = 8; break;       /* RED, GREEN, BLUE_BITS */
    case 0x2016: *v = 16; break; case 0x2018: *v = 8; break; case 0x201A: *v = 0; break;
    case 0x201B: *v = f->alpha; break; case 0x201C: *v = f->alpha ? 24 : 0; break;
    case 0x201D: *v = f->accum * 4; break; case 0x201E: case 0x201F: case 0x2020: case 0x2021: *v = f->accum; break;
    case 0x2022: *v = f->depth; break; case 0x2023: *v = f->stencil; break; case 0x2024: *v = 0; break;
    default: *v = 0; return 0;
    }
    return 1;
}
static BOOL WINAPI pf_iv(HDC dc, int pf, int layer, UINT n, const int *a, int *v)
{
    UINT i;
    if ((pf < 1 && !(n == 1 && a[0] == 0x2000)) || pf > NPF) { SetLastError(ERROR_INVALID_PIXEL_FORMAT); return FALSE; }
    for (i = 0; i < n; i++) if (!attrib(pf < 1 ? 1 : pf, a[i], &v[i])) { SetLastError(ERROR_INVALID_DATA); return FALSE; }
    return TRUE;
}
static BOOL WINAPI pf_fv(HDC dc, int pf, int layer, UINT n, const int *a, FLOAT *v)
{ UINT i; int t; for (i = 0; i < n; i++) { if (!pf_iv(dc, pf, layer, 1, a + i, &t)) return FALSE; v[i] = (FLOAT)t; } return TRUE; }
static BOOL WINAPI pf_choose(HDC dc, const int *ia, const FLOAT *fa, UINT max, int *out, UINT *count)
{
    int i, k, n = 0, dist[NPF], idx[NPF], dbl = -1, color = 0, alpha = 0, depth = 0, stencil = 0, accum = 0, bad = 0;
    for (k = 0; k < 2; k++) for (i = 0; k ? fa && fa[i] != 0 : ia && ia[i] != 0; i += 2) {
        int a = k ? (int)fa[i] : ia[i], v = k ? (int)fa[i + 1] : ia[i + 1], t;
        switch (a) {
        case 0x2011: dbl = v != 0; break; case 0x2014: color = v; break; case 0x201B: alpha = v; break; case 0x2022: depth = v; break;
        case 0x2023: stencil = v; break; case 0x201D: accum = v; break; case 0x2015: case 0x2017: case 0x2019: if (v > 8) bad = 1; break;
        case 0x2003: case 0x2007: case 0x2024: case 0x201E: case 0x201F: case 0x2020: case 0x2021: break;      /* no wish that rules a format out */
        case 0x2041: case 0x2042: if (v > 0) bad = 1; break;                                                    /* multisampling: none */
        default: if (!attrib(1, a, &t)) { if (v) bad = 1; } else if (t != v) bad = 1;
        }
    }
    for (i = 0; i < NPF && !bad; i++) {
        int d = distance(&g_pf[i], dbl, color, alpha, depth, stencil, accum), j;
        if (d < 0 || d >= 100) continue;                                        /* at least what is asked */
        for (j = n; j > 0 && dist[j - 1] > d; j--) { dist[j] = dist[j - 1]; idx[j] = idx[j - 1]; }
        dist[j] = d; idx[j] = i + 1; n++;
    }
    for (i = 0; i < n && i < (int)max; i++) out[i] = idx[i];
    if (count) *count = n;
    return TRUE;
}
static HGLRC WINAPI create_attribs(HDC dc, HGLRC share, const int *a)
{
    int maj = 1, min = 0, pf = wglGetPixelFormat(dc), prof = 0; RCTX *c;
    if (!pf || (share && !is_ctx(share))) return NULL;
    for (; a && a[0]; a += 2) { if (a[0] == 0x2091) maj = a[1]; else if (a[0] == 0x2092) min = a[1]; else if (a[0] == 0x9126) prof = a[1]; }
    if (maj > 2 || (maj == 2 && min > 1) || prof) { SetLastError(prof ? 0x2096 : 0x2095); return NULL; }     /* ERROR_INVALID_PROFILE_ARB, ERROR_INVALID_VERSION_ARB */
    EnterCriticalSection(&g_cs); c = new_ctx(pf, (RCTX *)share); LeaveCriticalSection(&g_cs);
    return (HGLRC)c;
}
WGL PROC WINAPI wglGetProcAddress(LPCSTR n)
{
    static const struct { const char *n; void *p; } own[] = {
        { "wglGetExtensionsStringARB", ext_arb }, { "wglGetExtensionsStringEXT", ext_ext }, { "wglMakeContextCurrentARB", mcr }, { "wglGetCurrentReadDCARB", cur_read },
        { "wglGetPixelFormatAttribivARB", pf_iv }, { "wglGetPixelFormatAttribfvARB", pf_fv }, { "wglChoosePixelFormatARB", pf_choose }, { "wglCreateContextAttribsARB", create_attribs } };
    int i, o; void **t; static void *nop; PROC p;
    if (!n || !((ULONG_PTR)n >> 16)) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    for (i = 0; i < (int)(sizeof own / sizeof own[0]); i++) if (!strcmp(n, own[i].n)) return (PROC)own[i].p;
    o = _glapi_get_proc_offset(n); t = (void **)_glapi_get_dispatch();
    /* a function Mesa knows by name and does not do has the entry all unused places have */
    if (o >= 0 && t && cur()) {
        if (!nop) { int k = _glapi_get_proc_offset("glTexturePageCommitmentEXT"); nop = t[k > 0 ? k : _glapi_get_dispatch_table_size() - 1]; }
        if (t[o] == nop) o = -1;
    }
    p = o >= 0 ? (PROC)_glapi_get_proc_address(n) : NULL;
    if (!p) SetLastError(ERROR_PROC_NOT_FOUND);
    return p;
}
WGL PROC WINAPI wglGetDefaultProcAddress(LPCSTR n) { return wglGetProcAddress(n); }

/* ---- the DLL ------------------------------------------------------------ */
HINSTANCE rx_inst; int rx_tracing; static char g_file[MAX_PATH];
void *rx_alloc(DWORD n) { return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n ? n : 1); }
void rx_free(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
void rx_log(const char *fmt, ...)
{
    char b[400]; va_list a; HANDLE h; DWORD w, e = GetLastError(); int n;
    if (!rx_tracing) return;
    n = wsprintfA(b, "[%lu pid %lu] OPENGL32 ", GetTickCount(), GetCurrentProcessId());
    va_start(a, fmt); n += wvsprintfA(b + n, fmt, a); va_end(a);
    lstrcpyA(b + n, "\r\n");
    h = CreateFileA(g_file, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) { SetFilePointer(h, 0, NULL, FILE_END); WriteFile(h, b, (DWORD)n + 2, &w, NULL); CloseHandle(h); }
    SetLastError(e);
}
void rx_once(const char *what)
{
    static const char *seen[32]; static int n; int i;
    for (i = 0; i < n; i++) if (seen[i] == what) return;
    if (n < 32) seen[n++] = what;
    rx_log("not available: %s", what);
}
BOOL WINAPI DllMain(HINSTANCE inst, DWORD why, LPVOID r)
{
    if (why == DLL_PROCESS_ATTACH) { rx_inst = inst; InitializeCriticalSection(&g_cs); rx_tracing = GetEnvironmentVariableA("REX_TRACE", g_file, MAX_PATH) > 0 && g_file[0]; }
    return TRUE;
}
