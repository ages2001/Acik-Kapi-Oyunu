/*
 * dxgi.c - RetroExtender DirectX: DXGI, the way of a Direct3D 11 picture to the window
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * One adapter (the processor), one output (the screen as it is), swap chains
 * for a window, for the CoreWindow of a packaged program and "for
 * composition" (XAML's SwapChainPanel; REXWRT.DLL puts that one on the screen).
 * A swap chain has one buffer here, whatever number was asked for: what the
 * program draws is shown by Present and stays.
 */
#include "dx11.h"
#include "rexlegacy.h"
#include <stddef.h>
#ifndef DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL
#define DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL ((DXGI_SWAP_EFFECT)3)
#endif
#define HR_CALL  ((HRESULT)0x887A0001L)
#define HR_NOT   ((HRESULT)0x887A0002L)          /* DXGI_ERROR_NOT_FOUND */
#define HR_MORE  ((HRESULT)0x887A0003L)
#define HR_AVAIL ((HRESULT)0x887A0022L)          /* DXGI_ERROR_NOT_CURRENTLY_AVAILABLE */
static int same(REFIID a, const GUID *b) { return !memcmp(a, b, sizeof(GUID)); }
#define OBJ(P, IF, X) \
    static HRESULT STDMETHODCALLTYPE P##_QI(IF *T, REFIID r, void **o) { return g_qi(X, r, o); } static ULONG STDMETHODCALLTYPE P##_AddRef(IF *T) { return g_add(X); } static ULONG STDMETHODCALLTYPE P##_Release(IF *T) { return g_rel(X); } \
    static HRESULT STDMETHODCALLTYPE P##_SPD(IF *T, REFGUID g, UINT n, const void *v) { return g_priv_set((GOBJ *)(X), g, n, v, 0); } static HRESULT STDMETHODCALLTYPE P##_SPI(IF *T, REFGUID g, const IUnknown *v) { return g_priv_set((GOBJ *)(X), g, sizeof v, &v, 1); } \
    static HRESULT STDMETHODCALLTYPE P##_GPD(IF *T, REFGUID g, UINT *n, void *v) { return g_priv_get((GOBJ *)(X), g, n, v); }
#define OBJV(P) P##_QI, P##_AddRef, P##_Release, P##_SPD, P##_SPI, P##_GPD, P##_GetParent

typedef struct { GOBJ o; GOBJ *fact; } GADA;
typedef struct { GOBJ o; HWND wa; } GFAC;
typedef struct GSWAP { GOBJ o; HWND w; IUnknown *core; GTEX *buf; DXGI_SWAP_CHAIN_DESC1 d; DXGI_SWAP_CHAIN_FULLSCREEN_DESC f; UINT shown; DWORD last; int full, comp; DXGI_RGBA back; DXGI_MODE_ROTATION rot; GOBJ *fact; DXGI_MATRIX_3X2_F mx; WINDOWPLACEMENT was; LONG style;
    void (__cdecl *tell)(void *ctx); void *tctx; } GSWAP;           /* tell: REXWRT's, for a swap chain without a window: there is a new picture */
static GOBJ *mkfact(void);

/* ---- the output -------------------------------------------------------------------- */
OBJ(ou, IDXGIOutput1, T)
static HRESULT STDMETHODCALLTYPE ou_GetParent(IDXGIOutput1 *T, REFIID r, void **p) { GOBJ *a = g_adapter(); HRESULT h; (void)T; if (!a) return E_OUTOFMEMORY; h = g_qi(a, r, p); g_rel(a); return h; }
static HRESULT STDMETHODCALLTYPE ou_GetDesc(IDXGIOutput1 *T, DXGI_OUTPUT_DESC *d) { (void)T; if (!d) return HR_CALL; memset(d, 0, sizeof *d); MultiByteToWideChar(CP_ACP, 0, "\\\\.\\DISPLAY1", -1, d->DeviceName, 32); d->DesktopCoordinates.right = GetSystemMetrics(SM_CXSCREEN); d->DesktopCoordinates.bottom = GetSystemMetrics(SM_CYSCREEN); d->AttachedToDesktop = TRUE; d->Rotation = DXGI_MODE_ROTATION_IDENTITY; d->Monitor = rx_monitor(); return S_OK; }
static int shows(DXGI_FORMAT f) { return f == DXGI_FORMAT_B8G8R8A8_UNORM || f == DXGI_FORMAT_R8G8B8A8_UNORM || f == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB || f == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB || f == DXGI_FORMAT_B8G8R8X8_UNORM || f == DXGI_FORMAT_R16G16B16A16_FLOAT || f == DXGI_FORMAT_R10G10B10A2_UNORM; }
static HRESULT STDMETHODCALLTYPE ou_Modes1(IDXGIOutput1 *T, DXGI_FORMAT f, UINT fl, UINT *n, DXGI_MODE_DESC1 *m)
{
    int i, w, h, k = 0; UINT have; (void)T; (void)fl;
    if (!n) return HR_CALL;
    have = *n; *n = 0; if (!shows(f)) return S_OK;
    for (i = 0; rx_mode(i, &w, &h); i++) if (w >= 640 && w <= GetSystemMetrics(SM_CXSCREEN) && h <= GetSystemMetrics(SM_CYSCREEN)) {
        if (m) { if ((UINT)k >= have) { *n = (UINT)k; return HR_MORE; } memset(&m[k], 0, sizeof *m); m[k].Width = (UINT)w; m[k].Height = (UINT)h; m[k].RefreshRate.Numerator = 60; m[k].RefreshRate.Denominator = 1; m[k].Format = f; m[k].ScanlineOrdering = DXGI_MODE_SCANLINE_ORDER_PROGRESSIVE; }
        k++;
    }
    *n = (UINT)k;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE ou_Modes(IDXGIOutput1 *T, DXGI_FORMAT f, UINT fl, UINT *n, DXGI_MODE_DESC *m)
{ DXGI_MODE_DESC1 q[24]; UINT i, k = 24; HRESULT h = ou_Modes1(T, f, fl, &k, q); if (FAILED(h) || !n) return h; if (m && *n < k) { k = *n; h = HR_MORE; } if (m) for (i = 0; i < k; i++) { m[i].Width = q[i].Width; m[i].Height = q[i].Height; m[i].RefreshRate = q[i].RefreshRate; m[i].Format = q[i].Format; m[i].ScanlineOrdering = q[i].ScanlineOrdering; m[i].Scaling = q[i].Scaling; } *n = k; return h; }
static HRESULT STDMETHODCALLTYPE ou_Closest(IDXGIOutput1 *T, const DXGI_MODE_DESC *a, DXGI_MODE_DESC *b, IUnknown *d) { (void)T; (void)d; if (!a || !b) return HR_CALL; *b = *a; if (!b->Width) b->Width = (UINT)GetSystemMetrics(SM_CXSCREEN); if (!b->Height) b->Height = (UINT)GetSystemMetrics(SM_CYSCREEN); if (b->Format == DXGI_FORMAT_UNKNOWN) b->Format = DXGI_FORMAT_B8G8R8A8_UNORM; b->RefreshRate.Numerator = 60; b->RefreshRate.Denominator = 1; b->ScanlineOrdering = DXGI_MODE_SCANLINE_ORDER_PROGRESSIVE; return S_OK; }
static HRESULT STDMETHODCALLTYPE ou_Closest1(IDXGIOutput1 *T, const DXGI_MODE_DESC1 *a, DXGI_MODE_DESC1 *b, IUnknown *d) { (void)T; (void)d; if (!a || !b) return HR_CALL; *b = *a; b->RefreshRate.Numerator = 60; b->RefreshRate.Denominator = 1; return S_OK; }
static HRESULT STDMETHODCALLTYPE ou_VBlank(IDXGIOutput1 *T) { (void)T; Sleep(16); return S_OK; }
static HRESULT STDMETHODCALLTYPE ou_Own(IDXGIOutput1 *T, IUnknown *d, WINBOOL x) { (void)T; (void)d; (void)x; return E_NOTIMPL; } static void STDMETHODCALLTYPE ou_Disown(IDXGIOutput1 *T) { (void)T; }
static HRESULT STDMETHODCALLTYPE ou_GCaps(IDXGIOutput1 *T, DXGI_GAMMA_CONTROL_CAPABILITIES *c) { (void)T; if (!c) return HR_CALL; memset(c, 0, sizeof *c); return HR_CALL; } static HRESULT STDMETHODCALLTYPE ou_SGamma(IDXGIOutput1 *T, const DXGI_GAMMA_CONTROL *c) { (void)T; (void)c; return HR_CALL; } static HRESULT STDMETHODCALLTYPE ou_GGamma(IDXGIOutput1 *T, DXGI_GAMMA_CONTROL *c) { (void)T; (void)c; return HR_CALL; }
static HRESULT STDMETHODCALLTYPE ou_Surf(IDXGIOutput1 *T, IDXGISurface *s) { (void)T; (void)s; return E_NOTIMPL; } static HRESULT STDMETHODCALLTYPE ou_Stat(IDXGIOutput1 *T, DXGI_FRAME_STATISTICS *s) { (void)T; (void)s; return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE ou_Surf1(IDXGIOutput1 *T, IDXGIResource *s) { (void)T; (void)s; return E_NOTIMPL; } static HRESULT STDMETHODCALLTYPE ou_Dup(IDXGIOutput1 *T, IUnknown *d, IDXGIOutputDuplication **o) { (void)T; (void)d; if (o) *o = NULL; return (HRESULT)0x887A0004L; }
static const IDXGIOutput1Vtbl V_OU = { OBJV(ou), ou_GetDesc, ou_Modes, ou_Closest, ou_VBlank, ou_Own, ou_Disown, ou_GCaps, ou_SGamma, ou_GGamma, ou_Surf, ou_Surf, ou_Stat, ou_Modes1, ou_Closest1, ou_Surf1, ou_Dup };

/* ---- the adapter ------------------------------------------------------------------------- */
OBJ(ad, IDXGIAdapter2, T)
static HRESULT STDMETHODCALLTYPE ad_GetParent(IDXGIAdapter2 *T, REFIID r, void **p) { GADA *a = (GADA *)T; if (!a->fact) { GOBJ *f = mkfact(); g_bind(&a->fact, f); if (f) g_rel(f); } return a->fact ? g_qi(a->fact, r, p) : E_OUTOFMEMORY; }
static HRESULT STDMETHODCALLTYPE ad_Outputs(IDXGIAdapter2 *T, UINT i, IDXGIOutput **o) { (void)T; if (!o) return HR_CALL; *o = NULL; if (i) return HR_NOT; *o = (IDXGIOutput *)g_new(sizeof(GOBJ), GK_OUT, NULL, &V_OU); return *o ? S_OK : E_OUTOFMEMORY; }
static HRESULT STDMETHODCALLTYPE ad_Desc2(IDXGIAdapter2 *T, DXGI_ADAPTER_DESC2 *d)
{
    MEMORYSTATUS m; (void)T;
    if (!d) return HR_CALL;
    memset(d, 0, sizeof *d); MultiByteToWideChar(CP_ACP, 0, "RetroExtender Direct3D 11 (drawn by the processor)", -1, d->Description, 128);
    d->VendorId = 0x1414; d->DeviceId = 0x8C; m.dwLength = sizeof m; GlobalMemoryStatus(&m); d->SharedSystemMemory = m.dwTotalPhys / 2; d->DedicatedVideoMemory = 0; d->DedicatedSystemMemory = 0; d->AdapterLuid.LowPart = 1; d->Flags = DXGI_ADAPTER_FLAG_SOFTWARE;       /* the numbers of Windows' own software adapter */
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE ad_Desc1(IDXGIAdapter2 *T, DXGI_ADAPTER_DESC1 *d) { DXGI_ADAPTER_DESC2 q; if (!d) return HR_CALL; ad_Desc2(T, &q); memcpy(d, &q, sizeof *d); return S_OK; }
static HRESULT STDMETHODCALLTYPE ad_Desc(IDXGIAdapter2 *T, DXGI_ADAPTER_DESC *d) { DXGI_ADAPTER_DESC2 q; if (!d) return HR_CALL; ad_Desc2(T, &q); memcpy(d, &q, sizeof *d); return S_OK; }
static HRESULT STDMETHODCALLTYPE ad_Iface(IDXGIAdapter2 *T, REFGUID g, LARGE_INTEGER *v) { (void)T; (void)g; if (v) v->QuadPart = 0; return (HRESULT)0x887A0004L; }       /* (asks for Direct3D 10) */
static const IDXGIAdapter2Vtbl V_AD = { OBJV(ad), ad_Outputs, ad_Desc, ad_Iface, ad_Desc1, ad_Desc2 };
GOBJ *g_adapter(void) { return (GOBJ *)g_new(sizeof(GADA), GK_ADAPT, NULL, &V_AD); }

/* ---- a swap chain ------------------------------------------------------------------------------ */
OBJ(sw, IDXGISwapChain2, T)
#define SW ((GSWAP *)T)
static HRESULT STDMETHODCALLTYPE sw_GetParent(IDXGISwapChain2 *T, REFIID r, void **p) { return g_qi(SW->fact, r, p); }
static HRESULT STDMETHODCALLTYPE sw_GetDevice(IDXGISwapChain2 *T, REFIID r, void **p) { return g_qi(SW->o.dev, r, p); }
static HRESULT mkbuf(GSWAP *s)
{
    D3D11_TEXTURE2D_DESC q; GTEX *t; HRESULT h; memset(&q, 0, sizeof q); q.Width = s->d.Width; q.Height = s->d.Height; q.MipLevels = q.ArraySize = 1; q.Format = s->d.Format; q.SampleDesc.Count = 1; q.BindFlags = D3D11_BIND_RENDER_TARGET | (s->d.BufferUsage & DXGI_USAGE_SHADER_INPUT ? D3D11_BIND_SHADER_RESOURCE : 0);
    h = g_tex2d(s->o.dev, &q, NULL, &t); if (FAILED(h)) return h;
    t->back = 1; g_bind(&s->buf, t); g_rel(t);
    return S_OK;
}
static void paint(GSWAP *s, const RECT *part)
{
    RXLEV *l; RXIMG m; RECT src, dst; HWND w = s->w;
    if (!s->buf || !w || !IsWindow(w) || IsIconic(w)) return;
    l = g_level(s->buf, 0, NULL); m.bits = l->bits; m.pitch = l->pitch; m.w = l->w; m.h = l->h; m.fmt = l->fmt; m.pal = NULL; SetRect(&src, 0, 0, l->w, l->h);
    if (s->d.Scaling == DXGI_SCALING_NONE) { dst = src; rx_show(w, &m, &src, &dst, 0); } else rx_show(w, &m, &src, NULL, RXS_STRETCH);
    (void)part;
}
/* the window asks for its picture again (REXWRT's WM_PAINT; it finds this under the window's property "REX.Present") */
typedef struct { DWORD size; void (__cdecl *paint)(void *ctx); void *ctx; } HOOKP;
static void __cdecl again(void *p) { GSWAP *s = (GSWAP *)p; if (s->shown) paint(s, NULL); }
static HRESULT STDMETHODCALLTYPE sw_Present(IDXGISwapChain2 *T, UINT iv, UINT fl)
{
    GSWAP *s = SW; double t0 = 0, t1 = 0; DWORD t, step;
    if (fl & DXGI_PRESENT_TEST) return S_OK;
    if (iv > 4) return HR_CALL;
    if (rx_tracing) t0 = rx_now();
    if (iv) { step = iv * 17 - 1; t = GetTickCount(); while (s->last && t - s->last < step) { Sleep(1); t = GetTickCount(); } s->last = t; }
    if (rx_tracing) t1 = rx_now();
    GLOCK(s->o.dev); if (s->w) paint(s, NULL); GUNLOCK(s->o.dev);
    if (!s->shown++ && s->w) PostMessageA(s->w, RegisterWindowMessageA("RetroExtender.FirstPicture"), 0, 0);
    if (s->tell) s->tell(s->tctx);
    if (rx_tracing) {                            /* how fast, once in ten seconds */
        static double since, show; static UINT n; show += rx_now() - t1; n++; if (since == 0) since = t0;
        if (rx_now() - since > 10000) { double q = rx_now() - since; MEMORYSTATUS ms; ms.dwLength = sizeof ms; GlobalMemoryStatus(&ms); rx_log("D3D11: %u pictures in %u ms, %u ms of them for showing; free: %u KB of memory, %u KB with the paging file, %u KB of addresses", n, (UINT)q, (UINT)show, (UINT)(ms.dwAvailPhys >> 10), (UINT)(ms.dwAvailPageFile >> 10), (UINT)(ms.dwAvailVirtual >> 10)); since = 0; show = 0; n = 0; }
    }
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sw_Present1(IDXGISwapChain2 *T, UINT iv, UINT fl, const DXGI_PRESENT_PARAMETERS *p) { (void)p; return sw_Present(T, iv, fl); }
static HRESULT STDMETHODCALLTYPE sw_GetBuffer(IDXGISwapChain2 *T, UINT i, REFIID r, void **o) { if (!o) return HR_CALL; *o = NULL; if (i >= (SW->d.BufferCount ? SW->d.BufferCount : 1)) return HR_CALL; return g_qi(SW->buf, r, o); }
static HRESULT STDMETHODCALLTYPE sw_SetFull(IDXGISwapChain2 *T, WINBOOL on, IDXGIOutput *o)
{
    GSWAP *s = SW; (void)o;
    if (!s->w || s->core) return HR_AVAIL;       /* (a CoreWindow: ApplicationView does it) */
    if ((on != 0) == s->full) return S_OK;
    s->full = on != 0; rx_cover(s->w, s->full);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE sw_GetFull(IDXGISwapChain2 *T, WINBOOL *on, IDXGIOutput **o) { if (on) *on = SW->full; if (o) *o = NULL; return S_OK; }
static HRESULT STDMETHODCALLTYPE sw_GetDesc1(IDXGISwapChain2 *T, DXGI_SWAP_CHAIN_DESC1 *d) { if (!d) return E_INVALIDARG; *d = SW->d; return S_OK; }
static HRESULT STDMETHODCALLTYPE sw_GetDesc(IDXGISwapChain2 *T, DXGI_SWAP_CHAIN_DESC *d)
{
    const GSWAP *s = SW; if (!d) return E_INVALIDARG; memset(d, 0, sizeof *d);
    d->BufferDesc.Width = s->d.Width; d->BufferDesc.Height = s->d.Height; d->BufferDesc.Format = s->d.Format; d->BufferDesc.RefreshRate = s->f.RefreshRate; d->BufferDesc.ScanlineOrdering = s->f.ScanlineOrdering; d->BufferDesc.Scaling = s->f.Scaling; d->SampleDesc = s->d.SampleDesc; d->BufferUsage = s->d.BufferUsage; d->BufferCount = s->d.BufferCount; d->OutputWindow = s->w; d->Windowed = !s->full; d->SwapEffect = s->d.SwapEffect; d->Flags = s->d.Flags;
    return S_OK;
}
static void sizes(GSWAP *s, UINT *w, UINT *h) { RECT r; SetRect(&r, 0, 0, 1, 1); if (s->w) GetClientRect(s->w, &r); if (!*w) *w = (UINT)RX_MAX(r.right, 1); if (!*h) *h = (UINT)RX_MAX(r.bottom, 1); }
static HRESULT STDMETHODCALLTYPE sw_Resize(IDXGISwapChain2 *T, UINT n, UINT w, UINT h, DXGI_FORMAT f, UINT fl)
{
    GSWAP *s = SW; HRESULT hr; if (n > 16) return HR_CALL;
    if (s->buf && s->buf->o.ref > 0) { rx_once("DXGI: ResizeBuffers while the program still holds the old buffer"); return HR_CALL; }
    sizes(s, &w, &h); if (n) s->d.BufferCount = n; s->d.Width = w; s->d.Height = h; if (f != DXGI_FORMAT_UNKNOWN) s->d.Format = f; s->d.Flags = fl;
    hr = mkbuf(s); if (SUCCEEDED(hr)) s->shown = s->shown ? 1 : 0;
    return hr;
}
static HRESULT STDMETHODCALLTYPE sw_Target(IDXGISwapChain2 *T, const DXGI_MODE_DESC *m) { RECT r; if (!m) return HR_CALL; if (!SW->w || SW->core || SW->full) return S_OK; SetRect(&r, 0, 0, (int)m->Width, (int)m->Height); AdjustWindowRectEx(&r, (DWORD)GetWindowLongA(SW->w, GWL_STYLE), GetMenu(SW->w) != NULL, (DWORD)GetWindowLongA(SW->w, GWL_EXSTYLE)); SetWindowPos(SW->w, NULL, 0, 0, r.right - r.left, r.bottom - r.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE); return S_OK; }
static HRESULT STDMETHODCALLTYPE sw_Output(IDXGISwapChain2 *T, IDXGIOutput **o) { (void)T; if (!o) return HR_CALL; *o = (IDXGIOutput *)g_new(sizeof(GOBJ), GK_OUT, NULL, &V_OU); return *o ? S_OK : E_OUTOFMEMORY; }
static HRESULT STDMETHODCALLTYPE sw_Stats(IDXGISwapChain2 *T, DXGI_FRAME_STATISTICS *s) { LARGE_INTEGER c; if (!s) return HR_CALL; memset(s, 0, sizeof *s); s->PresentCount = s->PresentRefreshCount = s->SyncRefreshCount = SW->shown; QueryPerformanceCounter(&c); s->SyncQPCTime = c; return S_OK; }
static HRESULT STDMETHODCALLTYPE sw_Count(IDXGISwapChain2 *T, UINT *n) { if (!n) return HR_CALL; *n = SW->shown; return S_OK; }
static HRESULT STDMETHODCALLTYPE sw_FullDesc(IDXGISwapChain2 *T, DXGI_SWAP_CHAIN_FULLSCREEN_DESC *d) { if (!d) return HR_CALL; *d = SW->f; d->Windowed = !SW->full; return S_OK; }
static HRESULT STDMETHODCALLTYPE sw_Hwnd(IDXGISwapChain2 *T, HWND *w) { if (!w) return HR_CALL; *w = SW->core ? NULL : SW->w; return *w ? S_OK : HR_CALL; }
static HRESULT STDMETHODCALLTYPE sw_Core(IDXGISwapChain2 *T, REFIID r, void **o) { if (!o) return HR_CALL; *o = NULL; return SW->core ? SW->core->lpVtbl->QueryInterface(SW->core, r, o) : HR_CALL; }
static WINBOOL STDMETHODCALLTYPE sw_Mono(IDXGISwapChain2 *T) { (void)T; return FALSE; } static HRESULT STDMETHODCALLTYPE sw_Restrict(IDXGISwapChain2 *T, IDXGIOutput **o) { (void)T; if (!o) return HR_CALL; *o = NULL; return S_OK; }
static HRESULT STDMETHODCALLTYPE sw_SBack(IDXGISwapChain2 *T, const DXGI_RGBA *c) { if (!c) return HR_CALL; SW->back = *c; return S_OK; } static HRESULT STDMETHODCALLTYPE sw_GBack(IDXGISwapChain2 *T, DXGI_RGBA *c) { if (!c) return HR_CALL; *c = SW->back; return S_OK; }
static HRESULT STDMETHODCALLTYPE sw_SRot(IDXGISwapChain2 *T, DXGI_MODE_ROTATION r) { if (r > DXGI_MODE_ROTATION_IDENTITY) { rx_once("DXGI: a turned picture"); return HR_CALL; } SW->rot = r; return S_OK; } static HRESULT STDMETHODCALLTYPE sw_GRot(IDXGISwapChain2 *T, DXGI_MODE_ROTATION *r) { if (!r) return HR_CALL; *r = SW->rot; return S_OK; }
static HRESULT STDMETHODCALLTYPE sw_SSrc(IDXGISwapChain2 *T, UINT w, UINT h) { if (w == SW->d.Width && h == SW->d.Height) return S_OK; rx_once("DXGI: SetSourceSize"); return E_NOTIMPL; } static HRESULT STDMETHODCALLTYPE sw_GSrc(IDXGISwapChain2 *T, UINT *w, UINT *h) { if (w) *w = SW->d.Width; if (h) *h = SW->d.Height; return S_OK; }
static HRESULT STDMETHODCALLTYPE sw_SLat(IDXGISwapChain2 *T, UINT n) { (void)T; return n ? S_OK : HR_CALL; } static HRESULT STDMETHODCALLTYPE sw_GLat(IDXGISwapChain2 *T, UINT *n) { (void)T; if (!n) return HR_CALL; *n = 1; return S_OK; }      /* (no picture ever waits here) */
static HANDLE STDMETHODCALLTYPE sw_Wait(IDXGISwapChain2 *T) { return SW->d.Flags & DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT ? CreateEventA(NULL, TRUE, TRUE, NULL) : NULL; }
static HRESULT STDMETHODCALLTYPE sw_SMx(IDXGISwapChain2 *T, const DXGI_MATRIX_3X2_F *m) { if (!m) return HR_CALL; SW->mx = *m; return S_OK; } static HRESULT STDMETHODCALLTYPE sw_GMx(IDXGISwapChain2 *T, DXGI_MATRIX_3X2_F *m) { if (!m) return HR_CALL; *m = SW->mx; return S_OK; }
static const IDXGISwapChain2Vtbl V_SW = { OBJV(sw), sw_GetDevice, sw_Present, sw_GetBuffer, sw_SetFull, sw_GetFull, sw_GetDesc, sw_Resize, sw_Target, sw_Output, sw_Stats, sw_Count, sw_GetDesc1, sw_FullDesc, sw_Hwnd, sw_Core, sw_Present1, sw_Mono, sw_Restrict, sw_SBack, sw_GBack, sw_SRot, sw_GRot, sw_SSrc, sw_GSrc, sw_SLat, sw_GLat, sw_Wait, sw_SMx, sw_GMx };
static HRESULT mkswap(GOBJ *fact, IUnknown *dev, HWND w, IUnknown *core, int comp, const DXGI_SWAP_CHAIN_DESC1 *d, const DXGI_SWAP_CHAIN_FULLSCREEN_DESC *f, void **out)
{
    GSWAP *s; GDEV *g = g_device_of(dev); HRESULT h; HOOKP *k;
    if (!out || !d) return HR_CALL;
    *out = NULL; if (!g) { rx_log("DXGI: a swap chain for something that is no Direct3D 11 device"); return HR_CALL; }
    if (!shows(d->Format) || d->SampleDesc.Count > 1 || d->Stereo) { rx_log("DXGI: a swap chain with format %d, %u samples: not there", (int)d->Format, d->SampleDesc.Count); return HR_CALL; }
    if ((s = (GSWAP *)g_new(sizeof *s, GK_SWAP, g, &V_SW)) == NULL) return E_OUTOFMEMORY;
    s->w = w; s->comp = comp; s->d = *d; s->core = core; if (core) core->lpVtbl->AddRef(core); g_bind(&s->fact, fact); s->rot = DXGI_MODE_ROTATION_IDENTITY; s->mx._11 = s->mx._22 = 1.0f; if (f) s->f = *f; s->f.Windowed = TRUE; if (!s->d.BufferCount) s->d.BufferCount = 1; if (!s->d.SampleDesc.Count) s->d.SampleDesc.Count = 1;
    if (comp && (!d->Width || !d->Height)) { g_rel(s); return HR_CALL; }
    sizes(s, &s->d.Width, &s->d.Height); if (FAILED(h = mkbuf(s))) { g_rel(s); return h; }
    rx_log("DXGI: a swap chain of %u x %u, format %d, %s", s->d.Width, s->d.Height, (int)d->Format, (LPSTR)(comp ? "without a window" : core ? "for a CoreWindow" : "for a window"));
    if (w && core && (k = (HOOKP *)rx_alloc(sizeof *k)) != NULL) { k->size = sizeof *k; k->paint = again; k->ctx = s; SetPropA(w, "REX.Present", (HANDLE)k); }
    *out = s;
    return S_OK;
}
/* for REXWRT (XAML's SwapChainPanel): the picture of a swap chain made for composition - into a DC, or without one straight to the window ctx -, and a call when there is a new one (tell, with ctx; ctx NULL: no more) */
int WINAPI rxe_RexDxgiPicture(IUnknown *chain, HDC dc, const RECT *to, void (__cdecl *tell)(void *), void *ctx)
{
    GSWAP *s = NULL; RXIMG m; RXLEV *l; int r = 0;
    if (!chain || FAILED(chain->lpVtbl->QueryInterface(chain, &IID_IDXGISwapChain1, (void **)&s))) return 0;
    if (((GOBJ *)s)->kind == GK_SWAP && s->buf) {
        if (tell) { s->tell = ctx ? tell : NULL; s->tctx = ctx; }
        else if (!dc && to && ctx && s->shown) {             /* straight to a window (ctx), at that place in it */
            RECT src, dst; GLOCK(s->o.dev); l = g_level(s->buf, 0, NULL); m.bits = l->bits; m.pitch = l->pitch; m.w = l->w; m.h = l->h; m.fmt = l->fmt; m.pal = NULL; SetRect(&src, 0, 0, l->w, l->h); dst = *to;
            rx_show((HWND)ctx, &m, &src, &dst, 0); GUNLOCK(s->o.dev);
        }
        if (dc && s->shown) {
            RECT src, dst; GLOCK(s->o.dev); l = g_level(s->buf, 0, NULL); m.bits = l->bits; m.pitch = l->pitch; m.w = l->w; m.h = l->h; m.fmt = l->fmt; m.pal = NULL; SetRect(&src, 0, 0, l->w, l->h); dst = *to; rx_show_dc(dc, &m, &src, &dst);
            GUNLOCK(s->o.dev);
        }
        r = s->shown ? 2 : 1;
    }
    g_rel(s);
    return r;
}

/* ---- the factory ----------------------------------------------------------------------------------- */
OBJ(fa, IDXGIFactory2, T)
static HRESULT STDMETHODCALLTYPE fa_GetParent(IDXGIFactory2 *T, REFIID r, void **p) { (void)T; (void)r; if (p) *p = NULL; return E_NOINTERFACE; }
static HRESULT STDMETHODCALLTYPE fa_Adapters1(IDXGIFactory2 *T, UINT i, IDXGIAdapter1 **a) { GADA *g; if (!a) return HR_CALL; *a = NULL; if (i) return HR_NOT; g = (GADA *)g_adapter(); if (!g) return E_OUTOFMEMORY; g_bind(&g->fact, T); *a = (IDXGIAdapter1 *)g; return S_OK; }
static HRESULT STDMETHODCALLTYPE fa_Adapters(IDXGIFactory2 *T, UINT i, IDXGIAdapter **a) { return fa_Adapters1(T, i, (IDXGIAdapter1 **)a); }
static HRESULT STDMETHODCALLTYPE fa_SetAssoc(IDXGIFactory2 *T, HWND w, UINT f) { (void)f; ((GFAC *)T)->wa = w; return S_OK; } static HRESULT STDMETHODCALLTYPE fa_GetAssoc(IDXGIFactory2 *T, HWND *w) { if (!w) return HR_CALL; *w = ((GFAC *)T)->wa; return S_OK; }
static HRESULT STDMETHODCALLTYPE fa_Swap(IDXGIFactory2 *T, IUnknown *dev, DXGI_SWAP_CHAIN_DESC *d, IDXGISwapChain **out)
{
    DXGI_SWAP_CHAIN_DESC1 q; DXGI_SWAP_CHAIN_FULLSCREEN_DESC f; HRESULT h; if (!d) return HR_CALL;
    memset(&q, 0, sizeof q); memset(&f, 0, sizeof f); q.Width = d->BufferDesc.Width; q.Height = d->BufferDesc.Height; q.Format = d->BufferDesc.Format; q.SampleDesc = d->SampleDesc; q.BufferUsage = d->BufferUsage; q.BufferCount = d->BufferCount; q.SwapEffect = d->SwapEffect; q.Flags = d->Flags; f.RefreshRate = d->BufferDesc.RefreshRate; f.ScanlineOrdering = d->BufferDesc.ScanlineOrdering; f.Scaling = d->BufferDesc.Scaling;
    h = mkswap((GOBJ *)T, dev, d->OutputWindow, NULL, 0, &q, &f, (void **)out); if (SUCCEEDED(h) && !d->Windowed) sw_SetFull((IDXGISwapChain2 *)*out, TRUE, NULL);
    return h;
}
static HRESULT STDMETHODCALLTYPE fa_Soft(IDXGIFactory2 *T, HMODULE m, IDXGIAdapter **a) { (void)m; return fa_Adapters(T, 0, a); }
static WINBOOL STDMETHODCALLTYPE fa_Current(IDXGIFactory2 *T) { (void)T; return TRUE; } static WINBOOL STDMETHODCALLTYPE fa_Stereo(IDXGIFactory2 *T) { (void)T; return FALSE; }
static HRESULT STDMETHODCALLTYPE fa_ForHwnd(IDXGIFactory2 *T, IUnknown *dev, HWND w, const DXGI_SWAP_CHAIN_DESC1 *d, const DXGI_SWAP_CHAIN_FULLSCREEN_DESC *f, IDXGIOutput *o, IDXGISwapChain1 **out) { (void)o; if (!w) return HR_CALL; return mkswap((GOBJ *)T, dev, w, NULL, 0, d, f, (void **)out); }
typedef struct { const struct { HRESULT (STDMETHODCALLTYPE *QI)(void *, REFIID, void **); ULONG (STDMETHODCALLTYPE *AddRef)(void *); ULONG (STDMETHODCALLTYPE *Release)(void *); HRESULT (STDMETHODCALLTYPE *Wnd)(void *, HWND *); } *v; } CWI;
static HRESULT STDMETHODCALLTYPE fa_ForCore(IDXGIFactory2 *T, IUnknown *dev, IUnknown *w, const DXGI_SWAP_CHAIN_DESC1 *d, IDXGIOutput *o, IDXGISwapChain1 **out)
{
    static const GUID iw = { 0x45D64A29, 0xA63E, 0x4CB6, { 0xB4, 0x98, 0x57, 0x81, 0xD2, 0x98, 0xCB, 0x4F } }; CWI *c = NULL; HWND h = NULL; (void)o;       /* ICoreWindowInterop */
    if (!w || FAILED(w->lpVtbl->QueryInterface(w, &iw, (void **)&c))) return HR_CALL;
    c->v->Wnd(c, &h); c->v->Release(c);
    return h ? mkswap((GOBJ *)T, dev, h, w, 0, d, NULL, (void **)out) : HR_CALL;
}
static HRESULT STDMETHODCALLTYPE fa_ForComp(IDXGIFactory2 *T, IUnknown *dev, const DXGI_SWAP_CHAIN_DESC1 *d, IDXGIOutput *o, IDXGISwapChain1 **out) { (void)o; return mkswap((GOBJ *)T, dev, NULL, NULL, 1, d, NULL, (void **)out); }
static HRESULT STDMETHODCALLTYPE fa_Luid(IDXGIFactory2 *T, HANDLE h, LUID *l) { (void)T; (void)h; (void)l; return HR_CALL; }
static HRESULT STDMETHODCALLTYPE fa_RegW(IDXGIFactory2 *T, HWND w, UINT m, DWORD *c) { static LONG n; (void)T; (void)w; (void)m; if (c) *c = (DWORD)rexl_add(&n, 1); return S_OK; } static HRESULT STDMETHODCALLTYPE fa_RegE(IDXGIFactory2 *T, HANDLE e, DWORD *c) { (void)e; return fa_RegW(T, NULL, 0, c); } static void STDMETHODCALLTYPE fa_Unreg(IDXGIFactory2 *T, DWORD c) { (void)T; (void)c; }        /* (what is told of here never happens) */
static const IDXGIFactory2Vtbl V_FA = { OBJV(fa), fa_Adapters, fa_SetAssoc, fa_GetAssoc, fa_Swap, fa_Soft, fa_Adapters1, fa_Current, fa_Stereo, fa_ForHwnd, fa_ForCore, fa_Luid, fa_RegW, fa_RegE, fa_Unreg, fa_RegW, fa_RegE, fa_Unreg, fa_ForComp };
static GOBJ *mkfact(void) { return (GOBJ *)g_new(sizeof(GFAC), GK_FACT, NULL, &V_FA); }
HRESULT WINAPI rxe_CreateDXGIFactory1(REFIID r, void **o) { GOBJ *f = mkfact(); HRESULT h; if (!o) return HR_CALL; *o = NULL; if (!f) return E_OUTOFMEMORY; h = g_qi(f, r, o); g_rel(f); return h; }
HRESULT WINAPI rxe_CreateDXGIFactory2(UINT fl, REFIID r, void **o) { (void)fl; return rxe_CreateDXGIFactory1(r, o); }

/* ---- the same objects seen from DXGI: a device, a texture ------------------------------------------- */
#define BASE(n) ((GOBJ *)((BYTE *)T - offsetof(GOBJ, sub) - (n) * sizeof(void *)))
#define DVV ((GDEV *)BASE(0))
OBJ(xd, IDXGIDevice3, BASE(0))
static HRESULT STDMETHODCALLTYPE xd_GetParent(IDXGIDevice3 *T, REFIID r, void **p) { return g_qi(DVV->adapter, r, p); }
static HRESULT STDMETHODCALLTYPE xd_Adapter(IDXGIDevice3 *T, IDXGIAdapter **a) { if (!a) return E_INVALIDARG; *a = (IDXGIAdapter *)DVV->adapter; g_add(*a); return S_OK; }
static HRESULT STDMETHODCALLTYPE xd_Surface(IDXGIDevice3 *T, const DXGI_SURFACE_DESC *d, UINT n, DXGI_USAGE u, const DXGI_SHARED_RESOURCE *s, IDXGISurface **o) { (void)T; (void)d; (void)n; (void)u; (void)s; (void)o; rx_once("DXGI: IDXGIDevice.CreateSurface"); return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE xd_Resid(IDXGIDevice3 *T, IUnknown *const *r, DXGI_RESIDENCY *s, UINT n) { UINT i; (void)T; (void)r; for (i = 0; s && i < n; i++) s[i] = DXGI_RESIDENCY_FULLY_RESIDENT; return S_OK; }
static HRESULT STDMETHODCALLTYPE xd_SPrio(IDXGIDevice3 *T, INT p) { (void)T; return p >= -7 && p <= 7 ? S_OK : E_INVALIDARG; } static HRESULT STDMETHODCALLTYPE xd_GPrio(IDXGIDevice3 *T, INT *p) { (void)T; if (!p) return E_POINTER; *p = 0; return S_OK; }
static HRESULT STDMETHODCALLTYPE xd_SLat(IDXGIDevice3 *T, UINT n) { if (n > 16) return HR_CALL; DVV->latency = n ? n : 3; return S_OK; } static HRESULT STDMETHODCALLTYPE xd_GLat(IDXGIDevice3 *T, UINT *n) { if (!n) return E_POINTER; *n = DVV->latency; return S_OK; }
static HRESULT STDMETHODCALLTYPE xd_Offer(IDXGIDevice3 *T, UINT n, IDXGIResource *const *r, DXGI_OFFER_RESOURCE_PRIORITY p) { (void)T; (void)n; (void)r; (void)p; return S_OK; } static HRESULT STDMETHODCALLTYPE xd_Reclaim(IDXGIDevice3 *T, UINT n, IDXGIResource *const *r, WINBOOL *d) { (void)T; (void)r; if (d) memset(d, 0, n * sizeof *d); return S_OK; }      /* (what was offered was not taken) */
static HRESULT STDMETHODCALLTYPE xd_Event(IDXGIDevice3 *T, HANDLE e) { (void)T; SetEvent(e); return S_OK; } static void STDMETHODCALLTYPE xd_Trim(IDXGIDevice3 *T) { (void)T; }
static const IDXGIDevice3Vtbl V_XD = { OBJV(xd), xd_Adapter, xd_Surface, xd_Resid, xd_SPrio, xd_GPrio, xd_SLat, xd_GLat, xd_Offer, xd_Reclaim, xd_Event, xd_Trim };
/* ID3D10Multithread: whether calls from several threads wait for each other (they always do here) */
typedef struct { const void *v; } MT;
static HRESULT STDMETHODCALLTYPE mt_QI(MT *T, REFIID r, void **o) { return g_qi(BASE(1), r, o); } static ULONG STDMETHODCALLTYPE mt_AddRef(MT *T) { return g_add(BASE(1)); } static ULONG STDMETHODCALLTYPE mt_Release(MT *T) { return g_rel(BASE(1)); }
static void STDMETHODCALLTYPE mt_Enter(MT *T) { GLOCK((GDEV *)BASE(1)); } static void STDMETHODCALLTYPE mt_Leave(MT *T) { GUNLOCK((GDEV *)BASE(1)); } static WINBOOL STDMETHODCALLTYPE mt_Set(MT *T, WINBOOL on) { (void)T; (void)on; return TRUE; } static WINBOOL STDMETHODCALLTYPE mt_Get(MT *T) { (void)T; return TRUE; }
static const void *const V_MT[] = { mt_QI, mt_AddRef, mt_Release, mt_Enter, mt_Leave, mt_Set, mt_Get };
#define TXV ((GTEX *)BASE(0))
OBJ(xs, IDXGISurface1, BASE(0))
static HRESULT STDMETHODCALLTYPE xs_GetParent(IDXGISurface1 *T, REFIID r, void **p) { return g_qi(TXV->o.dev, r, p); }
static HRESULT STDMETHODCALLTYPE xs_GetDevice(IDXGISurface1 *T, REFIID r, void **p) { return g_qi(TXV->o.dev, r, p); }
static HRESULT STDMETHODCALLTYPE xs_Desc(IDXGISurface1 *T, DXGI_SURFACE_DESC *d) { if (!d) return HR_CALL; d->Width = TXV->w; d->Height = TXV->h; d->Format = TXV->fmt; d->SampleDesc.Count = 1; d->SampleDesc.Quality = 0; return S_OK; }
static HRESULT STDMETHODCALLTYPE xs_Map(IDXGISurface1 *T, DXGI_MAPPED_RECT *m, UINT f) { RXLEV *l = g_level(TXV, 0, NULL); (void)f; if (!m || TXV->use != D3D11_USAGE_STAGING) return HR_CALL; m->Pitch = l->pitch; m->pBits = l->bits; return S_OK; }
static HRESULT STDMETHODCALLTYPE xs_Unmap(IDXGISurface1 *T) { g_level(TXV, 0, NULL)->dirty = 1; return S_OK; }
static HRESULT STDMETHODCALLTYPE xs_GetDC(IDXGISurface1 *T, WINBOOL d, HDC *dc) { (void)T; (void)d; if (dc) *dc = NULL; rx_once("DXGI: IDXGISurface1.GetDC"); return E_NOTIMPL; } static HRESULT STDMETHODCALLTYPE xs_RelDC(IDXGISurface1 *T, RECT *r) { (void)T; (void)r; return HR_CALL; }
static const IDXGISurface1Vtbl V_XS = { OBJV(xs), xs_GetDevice, xs_Desc, xs_Map, xs_Unmap, xs_GetDC, xs_RelDC };
OBJ(xr, IDXGIResource1, BASE(1))
static HRESULT STDMETHODCALLTYPE xr_GetParent(IDXGIResource1 *T, REFIID r, void **p) { return g_qi(BASE(1)->dev, r, p); } static HRESULT STDMETHODCALLTYPE xr_GetDevice(IDXGIResource1 *T, REFIID r, void **p) { return g_qi(BASE(1)->dev, r, p); }
static HRESULT STDMETHODCALLTYPE xr_Shared(IDXGIResource1 *T, HANDLE *h) { (void)T; if (h) *h = NULL; rx_once("DXGI: shared handles"); return HR_CALL; } static HRESULT STDMETHODCALLTYPE xr_Usage(IDXGIResource1 *T, DXGI_USAGE *u) { if (!u) return HR_CALL; *u = BASE(1)->kind == GK_TEX ? (((GTEX *)BASE(1))->bind & D3D11_BIND_RENDER_TARGET ? DXGI_USAGE_RENDER_TARGET_OUTPUT : 0) | (((GTEX *)BASE(1))->bind & D3D11_BIND_SHADER_RESOURCE ? DXGI_USAGE_SHADER_INPUT : 0) | (((GTEX *)BASE(1))->back ? DXGI_USAGE_BACK_BUFFER : 0) : 0; return S_OK; }
static HRESULT STDMETHODCALLTYPE xr_SPrio(IDXGIResource1 *T, UINT p) { (void)T; (void)p; return S_OK; } static HRESULT STDMETHODCALLTYPE xr_GPrio(IDXGIResource1 *T, UINT *p) { (void)T; if (!p) return HR_CALL; *p = DXGI_RESOURCE_PRIORITY_NORMAL; return S_OK; }
static HRESULT STDMETHODCALLTYPE xr_Sub(IDXGIResource1 *T, UINT i, IDXGISurface2 **s) { (void)T; (void)i; if (s) *s = NULL; return E_NOTIMPL; } static HRESULT STDMETHODCALLTYPE xr_Handle(IDXGIResource1 *T, const SECURITY_ATTRIBUTES *a, DWORD c, const WCHAR *n, HANDLE *h) { (void)a; (void)c; (void)n; return xr_Shared(T, h); }
static const IDXGIResource1Vtbl V_XR = { OBJV(xr), xr_GetDevice, xr_Shared, xr_Usage, xr_SPrio, xr_GPrio, xr_Sub, xr_Handle };

void g_dxgi_init(GOBJ *o)
{
    if (o->kind == GK_DEV) { o->sub[0] = &V_XD; o->sub[1] = V_MT; }
    if (o->kind == GK_TEX) { o->sub[0] = &V_XS; o->sub[1] = &V_XR; }
    if (o->kind == GK_BUF) o->sub[1] = &V_XR;
}
int g_dxgi_sub(GOBJ *o, REFIID r)
{
    static const GUID mt = { 0x9B7E4E00, 0x342C, 0x4106, { 0xA1, 0x9F, 0x4F, 0x27, 0x04, 0xF6, 0x89, 0xF0 } };
    if (o->kind == GK_DEV) { if (same(r, &IID_IDXGIDevice) || same(r, &IID_IDXGIDevice1) || same(r, &IID_IDXGIDevice2) || same(r, &IID_IDXGIDevice3) || same(r, &IID_IDXGIObject)) return 0; if (same(r, &mt)) return 1; }
    if (o->kind == GK_TEX && ((GTEX *)o)->dim == 2 && ((GTEX *)o)->layers == 1 && ((GTEX *)o)->levels == 1 && (same(r, &IID_IDXGISurface) || same(r, &IID_IDXGISurface1) || same(r, &IID_IDXGIDeviceSubObject) || same(r, &IID_IDXGIObject))) return 0;
    if ((o->kind == GK_TEX || o->kind == GK_BUF) && (same(r, &IID_IDXGIResource) || same(r, &IID_IDXGIResource1))) return 1;
    return -1;
}
void g_dxgi_free(GOBJ *o)
{
    if (o->kind == GK_ADAPT) g_bind(&((GADA *)o)->fact, NULL);
    if (o->kind == GK_SWAP) { GSWAP *s = (GSWAP *)o; if (s->full) rx_cover(s->w, 0); if (s->w && IsWindow(s->w)) { HOOKP *k = (HOOKP *)GetPropA(s->w, "REX.Present"); if (k && k->ctx == s) { RemovePropA(s->w, "REX.Present"); rx_free(k); } } g_bind(&s->buf, NULL); g_bind(&s->fact, NULL); if (s->core) s->core->lpVtbl->Release(s->core); }
}
HRESULT WINAPI rxe_D3D11CreateDevice(IDXGIAdapter *ad, D3D_DRIVER_TYPE type, HMODULE sw, UINT flags, const D3D_FEATURE_LEVEL *lv, UINT n, UINT sdk, ID3D11Device **dev, D3D_FEATURE_LEVEL *got, ID3D11DeviceContext **ctx);
HRESULT WINAPI rxe_D3D11CreateDeviceAndSwapChain(IDXGIAdapter *ad, D3D_DRIVER_TYPE type, HMODULE m, UINT flags, const D3D_FEATURE_LEVEL *lv, UINT n, UINT sdk, const DXGI_SWAP_CHAIN_DESC *sd, IDXGISwapChain **sc, ID3D11Device **dev, D3D_FEATURE_LEVEL *got, ID3D11DeviceContext **ctx)
{
    ID3D11Device *d = NULL; HRESULT h; GOBJ *f; if (sc) *sc = NULL;
    h = rxe_D3D11CreateDevice(ad, type, m, flags, lv, n, sdk, sd || dev ? &d : NULL, got, ctx); if (FAILED(h)) return h;
    if (sd && sc && d) { DXGI_SWAP_CHAIN_DESC q = *sd; f = mkfact(); h = f ? fa_Swap((IDXGIFactory2 *)f, (IUnknown *)d, &q, sc) : E_OUTOFMEMORY; if (f) g_rel(f); if (FAILED(h)) { if (ctx && *ctx) { g_rel(*ctx); *ctx = NULL; } g_rel(d); return h; } }
    if (dev) *dev = d; else if (d) g_rel(d);
    return h;
}
/* for REXSHIM's Direct2D: where the picture of a surface is; changed: it has written there */
int WINAPI rxe_RexDxgiBits(IUnknown *surf, int changed, int *b)
{
    IDXGISurface1 *s = NULL; RXLEV *l; GOBJ *g; if (!surf || !b || FAILED(surf->lpVtbl->QueryInterface(surf, &IID_IDXGISurface1, (void **)&s))) return 0;
    if (((IUnknown *)s)->lpVtbl->Release != (void *)xs_Release) { s->lpVtbl->Release(s); return 0; }          /* not one of ours */
    g = (GOBJ *)((BYTE *)s - offsetof(GOBJ, sub)); l = g_level((GTEX *)g, 0, NULL); if (changed) l->dirty = 1; b[0] = l->pitch; b[1] = (int)l->bits; b[2] = l->w; b[3] = l->h; b[4] = (int)((GTEX *)g)->fmt; s->lpVtbl->Release(s); return l->bits != NULL;
}
