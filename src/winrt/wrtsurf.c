/*
 * wrtsurf.c - RetroExtender's Windows Runtime: pictures a program draws itself
 * with Direct3D or Direct2D (SurfaceImageSource, VirtualSurfaceImageSource)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   ISurfaceImageSourceNative         SetDevice, BeginDraw gives an IDXGISurface
 *   ISurfaceImageSourceNativeWithD2D  the same, or an ID2D1DeviceContext
 *
 * The whole picture is one texture; what has been drawn is copied to the image
 * at EndDraw.  A virtual one is asked for all of itself at once.
 */
#include "wrtxaml.h"
#include "wrtcore.h"
#define WUX "Windows.UI.Xaml."
typedef struct { IUnknown *dev, *d3d, *tex, *surf, *d2d, *ctx; int w, h, in; } SUR;
static const GUID I_D3D = { 0xDB6F6DDB, 0xAC77, 0x4E88, { 0x82, 0x53, 0x81, 0x9D, 0xF9, 0xBB, 0xF1, 0x40 } }, I_SURF = { 0xCAFCB56C, 0x6AC3, 0x4889, { 0xBF, 0x47, 0x9E, 0x23, 0xBB, 0xD2, 0x60, 0xEC } }, I_D2DEV = { 0x47DD575D, 0xAC05, 0x4CDD, { 0x80, 0x49, 0x9B, 0x02, 0xCD, 0x16, 0xF4, 0x4C } }, I_D2CTX = { 0xE8F7FE7A, 0x191C, 0x466D, { 0xAD, 0x95, 0x97, 0x56, 0x78, 0xBD, 0xA9, 0x98 } };
#define CALL(p, n, t) ((HRESULT (WINAPI *) t)VT(p)[n])
static void let(IUnknown **p) { if (*p) RELEASE(*p); *p = NULL; }
static void wrt_sur_end(WO *o);
static SUR *sur(WO *o, int make)
{
    SUR *s = (SUR *)wrt_get_i(o, "*sur", 0); if (s || !make) return s; if ((s = (SUR *)wrt_alloc(sizeof *s)) == NULL) return NULL;
    s->w = wrt_get_i(o, "PixelWidth", 0); s->h = wrt_get_i(o, "PixelHeight", 0); wrt_put_i(o, "*sur", (int)s); o->fin = wrt_sur_end; return s;
}
static void wrt_sur_end(WO *o) { SUR *s = sur(o, 0); if (!s) return; let(&s->ctx); let(&s->surf); let(&s->tex); let(&s->d3d); let(&s->d2d); let(&s->dev); wrt_free(s); }
static HRESULT WINAPI n_dev(XF *t, IUnknown *d)              /* an ID3D11Device or IDXGIDevice, or an ID2D1Device; NULL: none any more */
{
    SUR *s = sur(t->o, 1); void *p; if (!s) return E_OUTOFMEMORY; let(&s->ctx); let(&s->surf); let(&s->tex); let(&s->d3d); let(&s->d2d); let(&s->dev); s->in = 0; if (!d) return S_OK;
    if (SUCCEEDED(QI(d, &I_D2DEV, &p)) && p) s->d2d = (IUnknown *)p; else if (SUCCEEDED(QI(d, &I_D3D, &p)) && p) s->d3d = (IUnknown *)p; else return E_INVALIDARG; ADDREF(d); s->dev = d; return S_OK;
}
static HRESULT texture(SUR *s)
{ DWORD d[11]; void *p = NULL; HRESULT hr; if (s->surf) return S_OK; if (!s->d3d) return E_FAIL; memset(d, 0, sizeof d); d[0] = (DWORD)s->w; d[1] = (DWORD)s->h; d[2] = d[3] = d[5] = 1; d[4] = 87; d[8] = 0x28; hr = CALL(s->d3d, 5, (void *, void *, void *, void **))(s->d3d, d, NULL, &p); if (FAILED(hr)) return hr; s->tex = (IUnknown *)p; hr = QI(s->tex, &I_SURF, &p); if (SUCCEEDED(hr)) s->surf = (IUnknown *)p; return hr; }
static HRESULT begin(WO *o, const RECT *r, const GUID *iid, void **out, POINT *at)
{
    SUR *s = sur(o, 1); void *p = NULL; HRESULT hr; if (!out || !at) return E_POINTER; *out = NULL; if (!s || !s->dev) return 0x802B0020L; if (s->in) return 0x802B0021L; if (r && (r->right <= r->left || r->bottom <= r->top || r->right > s->w || r->bottom > s->h || r->left < 0 || r->top < 0)) return E_INVALIDARG;
    at->x = r ? r->left : 0; at->y = r ? r->top : 0;         /* (the texture is the whole picture: a part of it is at its own place) */
    if (s->d2d) {
        if (!s->ctx) {
            DWORD q[6]; void *bm = NULL; hr = CALL(s->d2d, 4, (void *, int, void **))(s->d2d, 0, &p); if (FAILED(hr)) return hr; s->ctx = (IUnknown *)p; memset(q, 0, sizeof q); q[0] = 87; q[1] = 1; q[4] = 1;
            hr = CALL(p, 57, (void *, UINT, UINT, const void *, UINT, const void *, void **))(p, (UINT)s->w, (UINT)s->h, NULL, 0, q, &bm); if (FAILED(hr)) { let(&s->ctx); return hr; } ((void (WINAPI *)(void *, void *))VT(p)[74])(p, bm); RELEASE((IUnknown *)bm);
        }
        if (FAILED(hr = QI(s->ctx, iid ? iid : &I_D2CTX, &p))) return hr; ((void (WINAPI *)(void *))VT(s->ctx)[48])(s->ctx); *out = p; s->in = 1; return S_OK;
    }
    if (FAILED(hr = texture(s)) || FAILED(hr = QI(s->surf, iid ? iid : &I_SURF, &p))) return hr; *out = p; s->in = 1; return S_OK;
}
static HRESULT WINAPI n_begin(XF *t, RECT r, void **out, POINT *at) { return begin(t->o, &r, NULL, out, at); }
static HRESULT WINAPI n_begin2(XF *t, const RECT *r, const GUID *iid, void **out, POINT *at) { return begin(t->o, r, iid, out, at); }
static HRESULT WINAPI n_end(XF *t)
{
    typedef int (WINAPI *P)(IUnknown *, int, int *); static P bits; SUR *s = sur(t->o, 0); int b[5]; IUnknown *sf; void *tg = NULL, *u = NULL; HRESULT hr = S_OK; HMODULE m; BYTE *o; int x, y; if (!s || !s->in) return 0x802B0020L; s->in = 0;
    if (s->ctx) { hr = CALL(s->ctx, 49, (void *, void *, void *))(s->ctx, NULL, NULL); if (FAILED(hr)) return hr; ((void (WINAPI *)(void *, void **))VT(s->ctx)[75])(s->ctx, &tg); }
    if ((o = (BYTE *)wrt_alloc((DWORD)s->w * s->h * 4)) == NULL) { if (tg) RELEASE((IUnknown *)tg); return E_OUTOFMEMORY; }
    memset(b, 0, sizeof b); sf = s->surf; if (tg) { typedef int (WINAPI *Q)(void *, int *); Q f = (Q)wrt_shim("RexD2dBits"); if (!f || !f(tg, b)) hr = E_FAIL; } else { if (!bits && (m = GetModuleHandleA("REXDX.DLL")) != NULL) bits = (P)GetProcAddress(m, "RexDxgiBits"); if (!bits || !bits(sf, 0, b)) hr = E_FAIL; } (void)u;
    if (SUCCEEDED(hr)) for (y = 0; y < s->h && y < b[3]; y++) {
        const BYTE *q = (const BYTE *)b[1] + y * b[0]; BYTE *d = o + (DWORD)y * s->w * 4; for (x = 0; x < s->w && x < b[2]; x++, q += 4, d += 4) { int a = q[3], k; if (!a) continue; for (k = 0; k < 3; k++) { int v = q[k] * 255 / a; d[k] = (BYTE)(v > 255 ? 255 : v); } d[3] = (BYTE)a; }
    }
    if (tg) RELEASE((IUnknown *)tg); if (FAILED(hr)) { wrt_free(o); return hr; } if (wrt_get_i(t->o, "*solid", 0)) for (x = 3; x < s->w * s->h * 4; x += 4) o[x] = 255;
    xp_give(t->o, s->w, s->h, o); return S_OK;
}
static HRESULT WINAPI n_ok(XF *t) { (void)t; return S_OK; }
/* IVirtualSurfaceImageSourceNative */
static HRESULT WINAPI v_inval(XF *t, RECT r) { IUnknown *c = (IUnknown *)wrt_get_o(t->o, "*need"); (void)r; if (c) CALL(c, 3, (void *))(c); return S_OK; }
static HRESULT WINAPI v_count(XF *t, DWORD *n) { (void)t; if (!n) return E_POINTER; *n = 1; return S_OK; }
static HRESULT WINAPI v_rects(XF *t, RECT *r, DWORD n) { if (!r || !n) return E_INVALIDARG; SetRect(r, 0, 0, wrt_get_i(t->o, "PixelWidth", 0), wrt_get_i(t->o, "PixelHeight", 0)); return S_OK; }
static HRESULT WINAPI v_seen(XF *t, RECT *r) { return v_rects(t, r, 1); }
static HRESULT WINAPI v_tell(XF *t, IUnknown *c) { wrt_put_o(t->o, "*need", c); if (c) CALL(c, 3, (void *))(c); return S_OK; }
static HRESULT WINAPI v_size(XF *t, int w, int h) { SUR *s = sur(t->o, 0); if (w <= 0 || h <= 0) return E_INVALIDARG; if (s && s->in) return 0x802B0021L; wrt_put_i(t->o, "PixelWidth", w); wrt_put_i(t->o, "PixelHeight", h); if (s) { let(&s->ctx); let(&s->surf); let(&s->tex); s->w = w; s->h = h; } return S_OK; }
static void *const V_N[] = { (void *)xi_qi, (void *)xi_add, (void *)xi_rel, (void *)n_dev, (void *)n_begin, (void *)n_end };
static void *const V_N2[] = { (void *)xi_qi, (void *)xi_add, (void *)xi_rel, (void *)n_dev, (void *)n_begin2, (void *)n_end, (void *)n_ok, (void *)n_ok };
static void *const V_V[] = { (void *)xi_qi, (void *)xi_add, (void *)xi_rel, (void *)n_dev, (void *)n_begin, (void *)n_end, (void *)v_inval, (void *)v_count, (void *)v_rects, (void *)v_seen, (void *)v_tell, (void *)v_size };
const WX wrt_x_surf[] = {
    { WUX "Media.Imaging.VirtualSurfaceImageSource", { 0xE9550983, 0x4456, 0x4B4D, { 0x9D, 0x4E, 0xB5, 0xE9, 0x5D, 0x4D, 0xE7, 0x9B } }, V_V }, { WUX "Media.Imaging.SurfaceImageSource", { 0xF2E9EDC1, 0xD307, 0x4525, { 0x98, 0x86, 0x0F, 0xAF, 0xAA, 0x44, 0x16, 0x3C } }, V_N }, { WUX "Media.Imaging.SurfaceImageSource", { 0x54298223, 0x41E1, 0x4A41, { 0x9C, 0x08, 0x02, 0xE8, 0x25, 0x68, 0x64, 0xA1 } }, V_N2 }, { NULL } };
