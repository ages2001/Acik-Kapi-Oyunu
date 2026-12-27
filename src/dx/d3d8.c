/*
 * d3d8.c - RetroExtender DirectX: the Direct3D 8 interfaces
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * A thin layer over the same device as Direct3D 9 (dxres.c, dxtnl.c, dxras.c,
 * dxsh.c).  What is different from version 9 is done here: filters and
 * addressing are texture stage states, a vertex shader handle may be a vertex
 * format, shaders and state blocks are numbers, the base vertex belongs to
 * SetIndices, render target and depth buffer are set together, and the
 * structures are a little shorter.
 *
 * Open Watcom has no d3d8.h: the methods take plain pointers, the structures
 * that differ are below.  Not there, and said so: volume textures,
 * multisampling, patches, more than one swap chain, ProcessVertices.
 */
#include "dxd3d.h"
#include "rexlegacy.h"

void rx_caps8(D3DCAPS9 *c); int rx_mode(int i, int *w, int *h); HRESULT rx_checkfmt8(DWORD usage, DWORD type, DWORD f); void rx_raster(D3DRASTER_STATUS *o);
#define BAD D3DERR_INVALIDCALL
typedef struct { UINT w, h; DWORD fmt; UINT n; DWORD ms, effect; HWND wnd; BOOL windowed, autods; DWORD dsfmt, flags; UINT hz, interval; } PP8;      /* D3DPRESENT_PARAMETERS */
typedef struct { DWORD fmt, type, usage, pool; UINT size; DWORD ms; UINT w, h; } SDESC8;       /* D3DSURFACE_DESC */
#pragma pack(push, 4)                /* (x86: see dxd3d.h) */
typedef struct { char driver[512], text[512]; LARGE_INTEGER ver; DWORD vendor, device, subsys, rev; GUID id; DWORD whql; } IDENT8;
#pragma pack(pop)
typedef char ident8_size[sizeof(IDENT8) == 1068 ? 1 : -1];
#define CAPS8 212                                                    /* bytes of D3DCAPS8, which is the beginning of D3DCAPS9 */
typedef struct { RXSBLK *sb[256]; } OWN8;                            /* state block tokens */
#define GDEF(n, a, b, c, d, e, f, g, h, i, j, k) static const GUID n = { a, b, c, { d, e, f, g, h, i, j, k } }
GDEF(i_d3d, 0x1DD9E8DAUL, 0x1C77, 0x4D40, 0xB0, 0xCF, 0x98, 0xFE, 0xFD, 0xFF, 0x95, 0x12);
GDEF(i_dev, 0x7385E5DFUL, 0x8FE8, 0x41D5, 0x86, 0xB6, 0xD7, 0xB4, 0x85, 0x47, 0xB6, 0xCF);
GDEF(i_res, 0x1B36BB7BUL, 0x09B7, 0x410A, 0xB4, 0x45, 0x7D, 0x14, 0x30, 0xD7, 0xB3, 0x3F);
GDEF(i_btx, 0xB4211CFAUL, 0x51B9, 0x4A9F, 0xAB, 0x78, 0xDB, 0x99, 0xB2, 0xBB, 0x67, 0x8E);
GDEF(i_tex, 0xE4CDD575UL, 0x2866, 0x4F01, 0xB1, 0x2E, 0x7E, 0xEC, 0xE1, 0xEC, 0x93, 0x58);
GDEF(i_cub, 0x3EE5B968UL, 0x2ACA, 0x4C34, 0x8B, 0xB5, 0x7E, 0x0C, 0x3D, 0x19, 0xB7, 0x50);
GDEF(i_vb, 0x8AEEEAC7UL, 0x05F9, 0x44D4, 0xB5, 0x91, 0x00, 0x0B, 0x0D, 0xF1, 0xCB, 0x95);
GDEF(i_ib, 0x0E689C9AUL, 0x053D, 0x44A0, 0x9D, 0x92, 0xDB, 0x0E, 0x3D, 0x75, 0x0F, 0x86);
GDEF(i_sf, 0xB96EEBCAUL, 0xB326, 0x4EA5, 0x88, 0x2F, 0x2F, 0xF5, 0xBA, 0xE0, 0x21, 0xDD);
GDEF(i_sw, 0x928C088BUL, 0x76B9, 0x4C6B, 0xA5, 0x36, 0xA5, 0x90, 0x85, 0x38, 0x76, 0xCD);

static const void *vt(int which);
enum { T_D3D, T_DEV, T_SF, T_TX, T_CX, T_VB, T_IB, T_SW };
static int is(const GUID *a, const GUID *b) { return !memcmp(a, b, 16); }
static HRESULT WINAPI u_QI(RXOBJ *T, const GUID *r, void **o)
{
    const GUID *g = NULL; int res = 0;
    if (!o) return E_POINTER;
    switch (T->type) {
    case RXO_D3D: g = &i_d3d; break; case RXO_DEV: g = &i_dev; break; case RXO_SURF: g = &i_sf; break; case RXO_SWAP: g = &i_sw; break;
    case RXO_TEX: g = &i_tex; res = 2; break; case RXO_CUBE: g = &i_cub; res = 2; break; case RXO_VB: g = &i_vb; res = 1; break; case RXO_IB: g = &i_ib; res = 1; break; default: break;
    }
    if (is(r, &IID_IUnknown) || (g && is(r, g)) || (res && is(r, &i_res)) || (res == 2 && is(r, &i_btx))) { *o = T; rx_addref(T); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI u_AddRef(void *T) { return rx_addref(T); }
static ULONG WINAPI u_Release(void *T) { return rx_release(T); }
static HRESULT WINAPI u_GetDevice(RXOBJ *T, void **o) { if (!o) return BAD; *o = T->dev; rx_addref(T->dev); return D3D_OK; }
static HRESULT WINAPI u_SetPrivateData(RXOBJ *T, const GUID *g, const void *v, DWORD n, DWORD f) { return rx_setpriv(T, g, v, n, f); }
static HRESULT WINAPI u_GetPrivateData(RXOBJ *T, const GUID *g, void *v, DWORD *n) { return rx_getpriv(T, g, v, n); }
static HRESULT WINAPI u_FreePrivateData(RXOBJ *T, const GUID *g) { return rx_freepriv(T, g); }
static void WINAPI u_PreLoad(void *T) { (void)T; }

/* ---- surfaces ---------------------------------------------------------------- */
static HRESULT WINAPI s_GetContainer(RXSURF *T, const GUID *r, void **o) { RXOBJ *c = T->cont ? T->cont : &T->o.dev->o; return o ? u_QI(c, r, o) : BAD; }
static UINT bytesof(const RXLEV *l) { return (UINT)l->pitch * (UINT)rx_rows(l->fmt, l->h); }
static HRESULT WINAPI s_GetDesc(RXSURF *T, SDESC8 *o) { if (!o) return BAD; o->fmt = T->l->fmt; o->type = 1; o->usage = T->usage; o->pool = T->pool; o->size = bytesof(T->l); o->ms = 0; o->w = (UINT)T->l->w; o->h = (UINT)T->l->h; return D3D_OK; }
static HRESULT WINAPI s_LockRect(RXSURF *T, D3DLOCKED_RECT *o, const RECT *r, DWORD f) { return rx_surf_lock(T, o, r, f); }
static HRESULT WINAPI s_UnlockRect(RXSURF *T) { return rx_surf_unlock(T); }

/* ---- textures ------------------------------------------------------------------ */
static DWORD WINAPI t_SetPriority(RXT *T, DWORD n) { DWORD o = (DWORD)T->prio; if (T->pool != D3DPOOL_MANAGED) return 0; T->prio = (int)n; return o; }
static DWORD WINAPI t_GetPriority(RXT *T) { return (DWORD)T->prio; }
static DWORD WINAPI t_GetType(RXT *T) { return T->o.type == RXO_CUBE ? D3DRTYPE_CUBETEXTURE : D3DRTYPE_TEXTURE; }
static DWORD WINAPI t_SetLOD(RXT *T, DWORD n) { DWORD o = (DWORD)T->lod; if (T->pool != D3DPOOL_MANAGED) return 0; T->lod = n >= (DWORD)T->x.nlev ? T->x.nlev - 1 : (int)n; T->o.dev->dirty = 1; return o; }
static DWORD WINAPI t_GetLOD(RXT *T) { return (DWORD)T->lod; }
static DWORD WINAPI t_GetLevelCount(RXT *T) { return (DWORD)T->x.nlev; }
static HRESULT face(RXT *T, UINT f, UINT i, RXSURF **o) { *o = f < 6 ? rx_tex_surf(T, (int)f, i, vt(T_SF)) : NULL; return *o ? D3D_OK : BAD; }
static HRESULT WINAPI t_GetLevelDesc(RXT *T, UINT i, SDESC8 *o) { RXSURF *s; return !o || face(T, 0, i, &s) != D3D_OK ? BAD : s_GetDesc(s, o); }
static HRESULT WINAPI t_GetSurfaceLevel(RXT *T, UINT i, RXSURF **o) { HRESULT h; if (!o) return BAD; h = face(T, 0, i, o); if (h == D3D_OK) rx_addref(*o); return h; }
static HRESULT WINAPI t_LockRect(RXT *T, UINT i, D3DLOCKED_RECT *o, const RECT *r, DWORD f) { RXSURF *s; return face(T, 0, i, &s) != D3D_OK ? BAD : rx_surf_lock(s, o, r, f); }
static HRESULT WINAPI t_UnlockRect(RXT *T, UINT i) { RXSURF *s; return face(T, 0, i, &s) != D3D_OK ? BAD : rx_surf_unlock(s); }
static HRESULT WINAPI t_AddDirtyRect(RXT *T, const RECT *r) { (void)T; (void)r; return D3D_OK; }        /* (UpdateTexture copies all of it) */
static HRESULT WINAPI c_GetCubeMapSurface(RXT *T, DWORD f, UINT i, RXSURF **o) { HRESULT h; if (!o) return BAD; h = face(T, f, i, o); if (h == D3D_OK) rx_addref(*o); return h; }
static HRESULT WINAPI c_LockRect(RXT *T, DWORD f, UINT i, D3DLOCKED_RECT *o, const RECT *r, DWORD fl) { RXSURF *s; return face(T, f, i, &s) != D3D_OK ? BAD : rx_surf_lock(s, o, r, fl); }
static HRESULT WINAPI c_UnlockRect(RXT *T, DWORD f, UINT i) { RXSURF *s; return face(T, f, i, &s) != D3D_OK ? BAD : rx_surf_unlock(s); }
static HRESULT WINAPI c_AddDirtyRect(RXT *T, DWORD f, const RECT *r) { (void)T; (void)f; (void)r; return D3D_OK; }

/* ---- vertex and index buffers ----------------------------------------------------- */
static DWORD WINAPI b_SetPriority(RXBUF *T, DWORD n) { DWORD o = (DWORD)T->prio; if (T->pool != D3DPOOL_MANAGED) return 0; T->prio = (int)n; return o; }
static DWORD WINAPI b_GetPriority(RXBUF *T) { return (DWORD)T->prio; }
static DWORD WINAPI b_GetType(RXBUF *T) { return T->o.type == RXO_VB ? 6 : 7; }
static HRESULT WINAPI b_Lock(RXBUF *T, UINT at, UINT n, BYTE **o, DWORD f) { (void)n; (void)f; if (!o || at > T->size) return BAD; *o = T->p + at; T->locks++; return D3D_OK; }      /* (drawing is over when a draw call returns: nothing to wait for, nothing to discard) */
static HRESULT WINAPI b_Unlock(RXBUF *T) { if (T->locks) T->locks--; return D3D_OK; }
static HRESULT WINAPI b_GetDesc(RXBUF *T, DWORD *o) { if (!o) return BAD; o[0] = T->o.type == RXO_VB ? D3DFMT_VERTEXDATA : T->fmt; o[1] = b_GetType(T); o[2] = T->usage; o[3] = T->pool; o[4] = T->size; if (T->o.type == RXO_VB) o[5] = T->fvf; return D3D_OK; }

/* ---- the device ----------------------------------------------------------------------- */
#define ST (d->rec ? &d->rec->s : &d->s)
#define MK(f) if (d->rec) d->rec->m.f = 1; else d->dirty = 1
#define OWN ((OWN8 *)d->own)
static HRESULT params(const PP8 *a, D3DPRESENT_PARAMETERS *p)
{
    memset(p, 0, sizeof *p);
    if (a->ms > 1 || a->effect < 1 || a->effect > 4) return BAD;
    p->BackBufferWidth = a->w; p->BackBufferHeight = a->h; p->BackBufferFormat = (D3DFORMAT)a->fmt; p->BackBufferCount = a->n; p->SwapEffect = (D3DSWAPEFFECT)(a->effect == 4 ? 3 : a->effect);        /* COPY_VSYNC: COPY */
    p->hDeviceWindow = a->wnd; p->Windowed = a->windowed; p->EnableAutoDepthStencil = a->autods; p->AutoDepthStencilFormat = (D3DFORMAT)a->dsfmt; p->Flags = a->flags & 1; p->FullScreen_RefreshRateInHz = a->hz;
    p->PresentationInterval = a->effect == 4 ? 1 : a->windowed ? D3DPRESENT_INTERVAL_IMMEDIATE : a->interval;      /* (a window is not tied to the monitor's pictures in version 8) */
    return D3D_OK;
}
static void given(PP8 *a, const D3DPRESENT_PARAMETERS *p) { a->w = p->BackBufferWidth; a->h = p->BackBufferHeight; a->fmt = p->BackBufferFormat; a->n = p->BackBufferCount; }
static HRESULT WINAPI d_TestCooperativeLevel(RXDEV *d) { (void)d; return D3D_OK; }        /* nothing is ever lost */
static UINT WINAPI d_GetAvailableTextureMem(RXDEV *d) { MEMORYSTATUS m; (void)d; m.dwLength = sizeof m; GlobalMemoryStatus(&m); return m.dwAvailPhys > 0x10000000UL ? 0x10000000UL : m.dwAvailPhys & ~0xFFFFFUL; }
static HRESULT WINAPI d_ResourceManagerDiscardBytes(RXDEV *d, DWORD n) { (void)d; (void)n; return D3D_OK; }
static HRESULT WINAPI d_GetDirect3D(RXDEV *d, void **o) { if (!o) return BAD; *o = d->d3d; rx_addref(*o); return D3D_OK; }
static void caps(BYTE *o)
{
    D3DCAPS9 c; rx_caps8(&c);
    c.Caps2 |= 0x80000UL; c.Caps3 = 0x20;                            /* CANRENDERWINDOWED; ALPHA_FULLSCREEN_FLIP_OR_DISCARD */
    c.PrimitiveMiscCaps &= 0xFFF; c.RasterCaps = (c.RasterCaps & 0x7FFFFFUL) | 0x4000;        /* ZBIAS instead of DEPTHBIAS */
    c.SrcBlendCaps &= 0x1FFF; c.DestBlendCaps &= 0x1FFF; c.StencilCaps &= 0xFF; c.VertexProcessingCaps &= 0x7F;
    if ((c.VertexShaderVersion & 0xFFFF) > 0x101) c.VertexShaderVersion = 0xFFFE0101UL;
    if (c.MaxVertexShaderConst > 96) c.MaxVertexShaderConst = 96;
    if ((c.PixelShaderVersion & 0xFFFF) > 0x104) c.PixelShaderVersion = 0xFFFF0104UL;
    memcpy(o, &c, CAPS8);
}
static HRESULT WINAPI d_GetDeviceCaps(RXDEV *d, BYTE *c) { (void)d; if (!c) return BAD; caps(c); return D3D_OK; }
static void dmode(D3DDISPLAYMODE *m, const RXDEV *d)
{
    m->Width = (UINT)GetSystemMetrics(SM_CXSCREEN); m->Height = (UINT)GetSystemMetrics(SM_CYSCREEN); m->RefreshRate = 60; m->Format = (D3DFORMAT)rx_screen_fmt();
    if (d && !d->pp.Windowed) { m->Width = d->pp.BackBufferWidth; m->Height = d->pp.BackBufferHeight; m->Format = d->pp.BackBufferFormat; }
}
static HRESULT WINAPI d_GetDisplayMode(RXDEV *d, D3DDISPLAYMODE *m) { if (!m) return BAD; dmode(m, d); return D3D_OK; }
static HRESULT WINAPI d_GetCreationParameters(RXDEV *d, D3DDEVICE_CREATION_PARAMETERS *p) { if (!p) return BAD; p->AdapterOrdinal = 0; p->DeviceType = D3DDEVTYPE_HAL; p->hFocusWindow = d->focus; p->BehaviorFlags = d->behave; return D3D_OK; }
static HRESULT WINAPI d_SetCursorProperties(RXDEV *d, UINT x, UINT y, RXSURF *s) { (void)d; (void)x; (void)y; (void)s; rx_once("a cursor made of a Direct3D surface"); return BAD; }        /* (CursorCaps 0) */
static void WINAPI d_SetCursorPosition(RXDEV *d, int x, int y, DWORD f) { (void)d; (void)f; rx_view_point(&x, &y); SetCursorPos(x, y); }
static BOOL WINAPI d_ShowCursor(RXDEV *d, BOOL b) { (void)b; return d->cursor; }
static HRESULT WINAPI d_CreateAdditionalSwapChain(RXDEV *d, void *p, void **o) { (void)d; (void)p; if (o) *o = NULL; rx_once("a second swap chain"); return D3DERR_NOTAVAILABLE; }
static HRESULT WINAPI d_Reset(RXDEV *d, PP8 *a)
{
    D3DPRESENT_PARAMETERS p; HRESULT h; int i;
    if (!a || params(a, &p) != D3D_OK) return BAD;
    if (OWN) for (i = 0; i < 256; i++) if (OWN->sb[i]) { rx_release(OWN->sb[i]); OWN->sb[i] = NULL; }
    h = rx_dev_reset(d, &p, vt(T_SF)); rx_state8(d); given(a, &p); return h;
}
static HRESULT WINAPI d_Present(RXDEV *d, const RECT *s, const RECT *q, HWND w, const RGNDATA *g) { (void)g; rx_swap_show(d->sw, s, q, w); return D3D_OK; }
static HRESULT WINAPI d_GetBackBuffer(RXDEV *d, UINT i, DWORD t, void **o) { (void)t; if (!o) return BAD; *o = NULL; if (i >= (UINT)d->sw->nbb) return BAD; *o = d->sw->bb[i]; rx_addref(*o); return D3D_OK; }
static HRESULT WINAPI d_GetRasterStatus(RXDEV *d, D3DRASTER_STATUS *o) { (void)d; if (!o) return BAD; rx_raster(o); return D3D_OK; }
static void WINAPI d_SetGammaRamp(RXDEV *d, DWORD f, const D3DGAMMARAMP *g) { (void)f; rx_setgamma(d, g); }
static void WINAPI d_GetGammaRamp(RXDEV *d, D3DGAMMARAMP *g) { int i; if (!g) return; if (d->gamma) *g = *d->gamma; else for (i = 0; i < 256; i++) g->red[i] = g->green[i] = g->blue[i] = (WORD)(i * 257); }
static HRESULT WINAPI d_CreateTexture(RXDEV *d, UINT w, UINT h, UINT n, DWORD u, DWORD f, DWORD p, RXT **o) { return o ? rx_tex_new(d, 0, w, h, n, u, f, p, vt(T_TX), o) : BAD; }
static HRESULT WINAPI d_CreateVolumeTexture(RXDEV *d, UINT w, UINT h, UINT z, UINT n, DWORD u, DWORD f, DWORD p, void **o) { (void)d; (void)w; (void)h; (void)z; (void)n; (void)u; (void)f; (void)p; if (o) *o = NULL; rx_once("a volume texture"); return BAD; }
static HRESULT WINAPI d_CreateCubeTexture(RXDEV *d, UINT w, UINT n, DWORD u, DWORD f, DWORD p, RXT **o) { return o ? rx_tex_new(d, 1, w, w, n, u, f, p, vt(T_CX), o) : BAD; }
static HRESULT WINAPI d_CreateVertexBuffer(RXDEV *d, UINT n, DWORD u, DWORD fvf, DWORD p, RXBUF **o) { if (!o || !n) return BAD; *o = rx_buf(d, RXO_VB, n, u, fvf, D3DFMT_VERTEXDATA, p, vt(T_VB)); return *o ? D3D_OK : E_OUTOFMEMORY; }
static HRESULT WINAPI d_CreateIndexBuffer(RXDEV *d, UINT n, DWORD u, DWORD f, DWORD p, RXBUF **o) { if (!o || !n || (f != D3DFMT_INDEX16 && f != D3DFMT_INDEX32)) return BAD; *o = rx_buf(d, RXO_IB, n, u, 0, f, p, vt(T_IB)); return *o ? D3D_OK : E_OUTOFMEMORY; }
static HRESULT mksurf(RXDEV *d, UINT w, UINT h, DWORD f, DWORD u, DWORD p, int lockable, RXSURF **o)
{
    if (!o) return BAD;
    *o = NULL; if (!w || !h || w > 4096 || h > 4096) return BAD;
    *o = rx_surf(d, f, w, h, u, p, lockable, vt(T_SF)); return *o ? D3D_OK : D3DERR_OUTOFVIDEOMEMORY;
}
static HRESULT WINAPI d_CreateRenderTarget(RXDEV *d, UINT w, UINT h, DWORD f, DWORD ms, BOOL l, RXSURF **o) { if (ms > 1 || !rx_can_target(f)) { if (o) *o = NULL; return ms > 1 ? D3DERR_NOTAVAILABLE : BAD; } return mksurf(d, w, h, f, D3DUSAGE_RENDERTARGET, D3DPOOL_DEFAULT, l, o); }
static HRESULT WINAPI d_CreateDepthStencilSurface(RXDEV *d, UINT w, UINT h, DWORD f, DWORD ms, RXSURF **o) { if (ms > 1 || !rx_isdepth(f)) { if (o) *o = NULL; return ms > 1 ? D3DERR_NOTAVAILABLE : BAD; } return mksurf(d, w, h, f, D3DUSAGE_DEPTHSTENCIL, D3DPOOL_DEFAULT, 0, o); }
static HRESULT WINAPI d_CreateImageSurface(RXDEV *d, UINT w, UINT h, DWORD f, RXSURF **o) { if (!rx_can_texture(f)) { if (o) *o = NULL; return BAD; } return mksurf(d, w, h, f, 0, D3DPOOL_SYSTEMMEM, 1, o); }
static HRESULT WINAPI d_CopyRects(RXDEV *d, RXSURF *s, const RECT *r, UINT n, RXSURF *q, const POINT *p)
{
    UINT i; (void)d;
    if (!s || !q || s == q || s->l->fmt != q->l->fmt || rx_isdepth(s->l->fmt)) return BAD;
    if (!n) { RECT a; SetRect(&a, 0, 0, s->l->w, s->l->h); return a.right > q->l->w || a.bottom > q->l->h ? BAD : rx_blt(q->l, &a, s->l, &a, RX_FLT_POINT); }
    if (!r) return BAD;
    for (i = 0; i < n; i++) {
        RECT b = r[i]; if (p) OffsetRect(&b, p[i].x - b.left, p[i].y - b.top);
        if (b.left < 0 || b.top < 0 || b.right > q->l->w || b.bottom > q->l->h || rx_blt(q->l, &b, s->l, &r[i], RX_FLT_POINT) != D3D_OK) return BAD;
    }
    return D3D_OK;
}
static HRESULT WINAPI d_UpdateTexture(RXDEV *d, RXT *a, RXT *b) { (void)d; if (!a || !b || a->pool != D3DPOOL_SYSTEMMEM || b->pool != D3DPOOL_DEFAULT) return BAD; return rx_tex_update(a, b); }
static HRESULT WINAPI d_GetFrontBuffer(RXDEV *d, RXSURF *s) { return rx_front(d, s); }
static HRESULT WINAPI d_SetRenderTarget(RXDEV *d, RXSURF *a, RXSURF *z)
{
    if (a && !(a->usage & D3DUSAGE_RENDERTARGET)) return BAD;
    if (z && !(z->usage & D3DUSAGE_DEPTHSTENCIL)) return BAD;
    if (z && (z->l->w < (a ? a : d->rt)->l->w || z->l->h < (a ? a : d->rt)->l->h)) return BAD;       /* (the depth buffer must not be smaller) */
    if (a) {
        rx_bind((RXOBJ **)&d->rt, &a->o); memset(&d->s.vp, 0, sizeof d->s.vp); d->s.vp.Width = (DWORD)a->l->w; d->s.vp.Height = (DWORD)a->l->h; d->s.vp.MaxZ = 1.0f; SetRect(&d->s.sc, 0, 0, a->l->w, a->l->h);
    }
    rx_bind((RXOBJ **)&d->ds, (RXOBJ *)z); d->dirty = 1; return D3D_OK;
}
static HRESULT WINAPI d_GetRenderTarget(RXDEV *d, void **o) { if (!o) return BAD; *o = d->rt; rx_addref(*o); return D3D_OK; }
static HRESULT WINAPI d_GetDepthStencilSurface(RXDEV *d, void **o) { if (!o) return BAD; *o = d->ds; if (!d->ds) return D3DERR_NOTFOUND; rx_addref(*o); return D3D_OK; }
static HRESULT WINAPI d_BeginScene(RXDEV *d) { if (d->scene) return BAD; d->scene = 1; return D3D_OK; }
static HRESULT WINAPI d_EndScene(RXDEV *d) { if (!d->scene) return BAD; d->scene = 0; return D3D_OK; }
static HRESULT WINAPI d_Clear(RXDEV *d, DWORD n, const D3DRECT *r, DWORD f, DWORD c, float z, DWORD s) { return rx_clearcall(d, n, r, f, c, z, s); }
static HRESULT WINAPI d_SetTransform(RXDEV *d, DWORD s, const D3DMATRIX *m) { return rx_xf(d, s, m, 0); }
static HRESULT WINAPI d_GetTransform(RXDEV *d, DWORD s, D3DMATRIX *m) { int i = rx_xfi(s); if (!m || i < 0) return BAD; *m = d->s.xf[i]; return D3D_OK; }
static HRESULT WINAPI d_MultiplyTransform(RXDEV *d, DWORD s, const D3DMATRIX *m) { return rx_xf(d, s, m, 1); }
static HRESULT WINAPI d_SetViewport(RXDEV *d, const D3DVIEWPORT9 *v) { if (!v || v->X + v->Width > (DWORD)d->rt->l->w || v->Y + v->Height > (DWORD)d->rt->l->h) return BAD; ST->vp = *v; MK(vp); return D3D_OK; }
static HRESULT WINAPI d_GetViewport(RXDEV *d, D3DVIEWPORT9 *v) { if (!v) return BAD; *v = d->s.vp; return D3D_OK; }
static HRESULT WINAPI d_SetMaterial(RXDEV *d, const D3DMATERIAL9 *m) { if (!m) return BAD; ST->mat = *m; MK(mat); return D3D_OK; }
static HRESULT WINAPI d_GetMaterial(RXDEV *d, D3DMATERIAL9 *m) { if (!m) return BAD; *m = d->s.mat; return D3D_OK; }
static HRESULT WINAPI d_SetLight(RXDEV *d, DWORD i, const D3DLIGHT9 *l) { RXLIGHT *q; if (!l || l->Type < 1 || l->Type > 3) return BAD; q = rx_light(ST, i, 1); if (!q) return BAD; q->l = *l; MK(lt); return D3D_OK; }
static HRESULT WINAPI d_GetLight(RXDEV *d, DWORD i, D3DLIGHT9 *l) { RXLIGHT *q = rx_light(&d->s, i, 0); if (!l || !q) return BAD; *l = q->l; return D3D_OK; }
static HRESULT WINAPI d_LightEnable(RXDEV *d, DWORD i, BOOL b) { RXLIGHT *q = rx_light(ST, i, 1); if (!q) return BAD; q->on = b != 0; MK(lt); return D3D_OK; }
static HRESULT WINAPI d_GetLightEnable(RXDEV *d, DWORD i, BOOL *b) { RXLIGHT *q = rx_light(&d->s, i, 0); if (!b || !q) return BAD; *b = q->on ? 128 : 0; return D3D_OK; }
static HRESULT WINAPI d_SetClipPlane(RXDEV *d, DWORD i, const float *p) { if (i >= 6 || !p) return BAD; memcpy(ST->clip[i], p, 16); MK(clip[i]); return D3D_OK; }
static HRESULT WINAPI d_GetClipPlane(RXDEV *d, DWORD i, float *p) { if (i >= 6 || !p) return BAD; memcpy(p, d->s.clip[i], 16); return D3D_OK; }
static HRESULT WINAPI d_SetRenderState(RXDEV *d, DWORD n, DWORD v) { if (n == 10 && (v & 0xFFFF)) rx_once("render state LINEPATTERN"); rx_rs(d, n, v); return D3D_OK; }
static HRESULT WINAPI d_GetRenderState(RXDEV *d, DWORD n, DWORD *v) { if (!v || n >= 210) return BAD; *v = d->s.rs[n]; return D3D_OK; }
/* state blocks are numbers here */
static HRESULT keep(RXDEV *d, RXSBLK *b, DWORD *o) { int i; if (!OWN) d->own = rx_alloc(sizeof(OWN8)); if (OWN) for (i = 0; i < 256; i++) if (!OWN->sb[i]) { OWN->sb[i] = b; *o = (DWORD)i + 1; return D3D_OK; } rx_release(b); rx_once("more than 256 state blocks"); return E_OUTOFMEMORY; }
static RXSBLK *sb(RXDEV *d, DWORD t) { return OWN && t >= 1 && t <= 256 ? OWN->sb[t - 1] : NULL; }
static HRESULT WINAPI d_BeginStateBlock(RXDEV *d) { if (d->rec) return BAD; d->rec = (RXSBLK *)rx_obj(sizeof *d->rec, RXO_SBLK, d, NULL); return d->rec ? D3D_OK : E_OUTOFMEMORY; }
static HRESULT WINAPI d_EndStateBlock(RXDEV *d, DWORD *o) { RXSBLK *b = d->rec; if (!o || !b) return BAD; d->rec = NULL; return keep(d, b, o); }
static HRESULT WINAPI d_ApplyStateBlock(RXDEV *d, DWORD t) { RXSBLK *b = sb(d, t); if (d->rec) return BAD; if (b) rx_apply(d, b); return D3D_OK; }        /* (an unknown token is not an error, as on Windows) */
static HRESULT WINAPI d_CaptureStateBlock(RXDEV *d, DWORD t) { RXSBLK *b = sb(d, t); if (!b) return BAD; rx_capture(d, b); return D3D_OK; }
static HRESULT WINAPI d_DeleteStateBlock(RXDEV *d, DWORD t) { RXSBLK *b = sb(d, t); if (!b) return BAD; OWN->sb[t - 1] = NULL; rx_release(b); return D3D_OK; }
static HRESULT WINAPI d_CreateStateBlock(RXDEV *d, DWORD k, DWORD *o)
{
    RXSBLK *b;
    if (!o || k < 1 || k > 3 || d->rec) return BAD;
    b = (RXSBLK *)rx_obj(sizeof *b, RXO_SBLK, d, NULL); if (!b) return E_OUTOFMEMORY;
    rx_mask_type(&b->m, (int)k); rx_capture(d, b); return keep(d, b, o);
}
static HRESULT WINAPI d_SetClipStatus(RXDEV *d, const DWORD *c) { (void)d; return c ? D3D_OK : BAD; }
static HRESULT WINAPI d_GetClipStatus(RXDEV *d, DWORD *c) { (void)d; if (!c) return BAD; c[0] = 0; c[1] = 0xFFFFFFFFUL; return D3D_OK; }
static HRESULT WINAPI d_GetTexture(RXDEV *d, DWORD i, void **o) { if (!o || i >= 8) return BAD; *o = d->s.tex[i]; if (*o) rx_addref(*o); return D3D_OK; }
static HRESULT WINAPI d_SetTexture(RXDEV *d, DWORD i, RXT *t) { if (i >= 8) return BAD; rx_tex(d, i, t); return D3D_OK; }
static HRESULT WINAPI d_GetTextureStageState(RXDEV *d, DWORD s, DWORD n, DWORD *v) { if (!v || s >= 8 || n >= 33) return BAD; *v = d->s.tss[s][n]; return D3D_OK; }
static HRESULT WINAPI d_SetTextureStageState(RXDEV *d, DWORD s, DWORD n, DWORD v) { if (s < 8) { rx_tss(d, s, n, v); rx_tss_smp(d, s, n, v); } return D3D_OK; }
static HRESULT WINAPI d_ValidateDevice(RXDEV *d, DWORD *n) { HRESULT h = rx_validate(d); if (n) *n = 1; return h; }
static HRESULT WINAPI d_GetInfo(RXDEV *d, DWORD i, void *p, DWORD n) { (void)d; (void)i; (void)p; (void)n; return S_FALSE; }
static HRESULT WINAPI d_SetPaletteEntries(RXDEV *d, UINT n, const PALETTEENTRY *e) { return rx_setpal(d, n, e); }
static HRESULT WINAPI d_GetPaletteEntries(RXDEV *d, UINT n, PALETTEENTRY *e) { if (!e || n >= (UINT)d->npal || !d->pals[n]) return BAD; memcpy(e, d->pals[n]->e, 1024); return D3D_OK; }
static HRESULT WINAPI d_SetCurrentTexturePalette(RXDEV *d, UINT n) { return rx_palette(d, n); }
static HRESULT WINAPI d_GetCurrentTexturePalette(RXDEV *d, UINT *n) { if (!n) return BAD; *n = (UINT)d->curpal; return D3D_OK; }

/* ---- drawing ------------------------------------------------------------------------------- */
static HRESULT WINAPI d_DrawPrimitive(RXDEV *d, DWORD p, UINT s, UINT n) { return rx_drawcall(d, (int)p, n, s, 0, 0, NULL, 0, NULL, 0); }
static HRESULT WINAPI d_DrawIndexedPrimitive(RXDEV *d, DWORD p, UINT mi, UINT nv, UINT s, UINT n) { (void)mi; (void)nv; return rx_drawcall(d, (int)p, n, s, (int)d->s.ibase, 1, NULL, 0, NULL, 0); }
static void noup(RXDEV *d) { rx_bind((RXOBJ **)&d->s.str[0].b, NULL); d->s.str[0].off = d->s.str[0].stride = 0; }        /* (as documented) */
static HRESULT WINAPI d_DrawPrimitiveUP(RXDEV *d, DWORD p, UINT n, const void *v, UINT st) { HRESULT h; if (!v || !st) return BAD; h = rx_drawcall(d, (int)p, n, 0, 0, 0, v, st, NULL, 0); noup(d); return h; }
static HRESULT WINAPI d_DrawIndexedPrimitiveUP(RXDEV *d, DWORD p, UINT mi, UINT nv, UINT n, const void *ix, DWORD f, const void *v, UINT st) { HRESULT h; (void)mi; (void)nv; if (!v || !ix || !st) return BAD; h = rx_drawcall(d, (int)p, n, 0, 0, 1, v, st, ix, f == D3DFMT_INDEX32 ? 4 : 2); noup(d); rx_bind((RXOBJ **)&d->s.ib, NULL); return h; }
static HRESULT WINAPI d_ProcessVertices(RXDEV *d, UINT a, UINT b, UINT n, RXBUF *o, DWORD f) { (void)d; (void)a; (void)b; (void)n; (void)o; (void)f; rx_once("ProcessVertices"); return BAD; }
static HRESULT WINAPI d_SetStreamSource(RXDEV *d, UINT i, RXBUF *b, UINT st) { if (i >= 16) return BAD; rx_bind((RXOBJ **)&ST->str[i].b, (RXOBJ *)b); ST->str[i].off = 0; ST->str[i].stride = st; MK(str[i]); return D3D_OK; }
static HRESULT WINAPI d_GetStreamSource(RXDEV *d, UINT i, void **b, UINT *st) { if (!b || i >= 16) return BAD; *b = d->s.str[i].b; if (*b) rx_addref(*b); if (st) *st = d->s.str[i].stride; return D3D_OK; }
static HRESULT WINAPI d_SetIndices(RXDEV *d, RXBUF *b, UINT base) { rx_bind((RXOBJ **)&ST->ib, (RXOBJ *)b); ST->ibase = base; MK(ib); return D3D_OK; }
static HRESULT WINAPI d_GetIndices(RXDEV *d, void **o, UINT *base) { if (!o) return BAD; *o = d->s.ib; if (*o) rx_addref(*o); if (base) *base = d->s.ibase; return D3D_OK; }

/* ---- vertex and pixel shaders: numbers; an even one is a vertex format ------------------------- */
static int usage8(DWORD reg, D3DVERTEXELEMENT9 *e)                   /* the fixed inputs D3DVSDE_POSITION (0) ... NORMAL2 (16) as a declaration of version 9 */
{
    static const BYTE u[17][2] = { { 0, 0 }, { 1, 0 }, { 2, 0 }, { 3, 0 }, { 4, 0 }, { 10, 0 }, { 10, 1 }, { 5, 0 }, { 5, 1 }, { 5, 2 }, { 5, 3 }, { 5, 4 }, { 5, 5 }, { 5, 6 }, { 5, 7 }, { 0, 1 }, { 3, 1 } };
    if (reg > 16) return 0;
    e->Usage = u[reg][0]; e->UsageIndex = u[reg][1]; return 1;
}
static int decl8(const DWORD *t, D3DVERTEXELEMENT9 *e, RXSH *s, int fixed, int *size)      /* tokens of CreateVertexShader; -1: not understood */
{
    static const BYTE sz[8] = { 4, 8, 12, 16, 4, 4, 4, 8 }; int n = 0, k, i; UINT str = 0, off = 0; DWORD v;
    for (i = 0; t[i] != 0xFFFFFFFFUL && i < 600; i++) switch ((v = t[i]) >> 29) {
    case 0: break;                                                   /* NOP */
    case 1: if (v & 0x10000000UL) return -1; str = v & 15; off = 0; break;      /* a stream (the tesselator: no) */
    case 2:
        if (v & 0x10000000UL) { off += ((v >> 16) & 15) * 4; break; }      /* D3DVSD_SKIP */
        k = (int)((v >> 16) & 15); if (k > 7 || n >= 32) return -1;
        e[n].Stream = (WORD)str; e[n].Offset = (WORD)off; e[n].Type = (BYTE)k; e[n].Method = 0;
        if (fixed) { if (!usage8(v & 31, &e[n])) return -1; } else { if ((v & 31) > 15) return -1; e[n].Usage = 5; e[n].UsageIndex = s->reg[n] = (BYTE)(v & 31); }
        off += sz[k]; n++; break;
    case 4: {                                                        /* constants that are set together with the shader */
        int c = (int)((v >> 25) & 15), at = (int)(v & 0x7F); if (at + c > 96) return -1;
        memcpy(s->c[at], &t[i + 1], c * 16); for (k = 0; k < c; k++) s->cset[at + k] = 1;
        i += c * 4; break; }
    default: return -1;
    }
    *size = i + 1; return n;
}
static HRESULT WINAPI d_CreateVertexShader(RXDEV *d, const DWORD *decl, const DWORD *fn, DWORD *o, DWORD usage)
{
    RXSH *s; D3DVERTEXELEMENT9 e[33]; int n, size = 0; HRESULT h; (void)usage;
    if (!decl || !o) return BAD;
    *o = 0; h = rx_sh_new(d, 0, fn, NULL, &s); if (h != D3D_OK) return h;
    n = decl8(decl, e, s, fn == NULL, &size); if (n < 0) { rx_release(s); return BAD; }
    s->decl = rx_decl(d, e, n, 0, NULL); s->dtok = (DWORD *)rx_alloc((DWORD)size * 4); if (!s->decl || !s->dtok) { rx_release(s); return E_OUTOFMEMORY; }
    memcpy(s->dtok, decl, size * 4); s->ndtok = size; *o = s->handle; return D3D_OK;
}
static HRESULT WINAPI d_SetVertexShader(RXDEV *d, DWORD v)
{
    RXSH *s; int i; HRESULT h;
    if (!(v & 1)) {
        if (v && (h = rx_fvf(d, v, NULL)) != D3D_OK) return h;
        rx_bind(&ST->vs, NULL); ST->vsh = v; MK(vs); MK(decl); return D3D_OK;
    }
    s = rx_sh_find(d, 0, v); if (!s) return BAD;
    rx_bind((RXOBJ **)&ST->decl, &s->decl->o); ST->fvf = 0; rx_bind(&ST->vs, s->fn ? &s->o : NULL); ST->vsh = v; MK(decl); MK(vs);
    for (i = 0; i < 96; i++) if (s->cset[i]) { memcpy(ST->vc[i], s->c[i], 16); MK(vc[i]); }
    return D3D_OK;
}
static HRESULT WINAPI d_GetVertexShader(RXDEV *d, DWORD *o) { if (!o) return BAD; *o = d->s.vsh; return D3D_OK; }
static HRESULT WINAPI d_DeleteVertexShader(RXDEV *d, DWORD v) { RXSH *s = rx_sh_find(d, 0, v); if (!s) return BAD; if (d->s.vsh == v) { rx_bind(&d->s.vs, NULL); d->s.vsh = 0; d->dirty = 1; } rx_release(s); return D3D_OK; }
static HRESULT WINAPI d_SetVertexShaderConstant(RXDEV *d, DWORD r, const void *v, DWORD n) { DWORD i; if (!v || r + n > 96) return BAD; memcpy(ST->vc[r], v, n * 16); for (i = 0; i < n; i++) { MK(vc[r + i]); } return D3D_OK; }
static HRESULT WINAPI d_GetVertexShaderConstant(RXDEV *d, DWORD r, void *v, DWORD n) { if (!v || r + n > 96) return BAD; memcpy(v, d->s.vc[r], n * 16); return D3D_OK; }
static HRESULT tokens(const DWORD *t, int n, void *o, DWORD *size) { DWORD have; if (!size || !t) return BAD; have = *size; *size = (DWORD)n * 4; if (!o) return D3D_OK; if (have < (DWORD)n * 4) return D3DERR_MOREDATA; memcpy(o, t, n * 4); return D3D_OK; }
static HRESULT WINAPI d_GetVertexShaderDeclaration(RXDEV *d, DWORD v, void *o, DWORD *n) { RXSH *s = rx_sh_find(d, 0, v); return s ? tokens(s->dtok, s->ndtok, o, n) : BAD; }
static HRESULT WINAPI d_GetVertexShaderFunction(RXDEV *d, DWORD v, void *o, DWORD *n) { RXSH *s = rx_sh_find(d, 0, v); return s ? tokens(s->fn, s->nfn, o, n) : BAD; }
static HRESULT WINAPI d_CreatePixelShader(RXDEV *d, const DWORD *fn, DWORD *o) { RXSH *s; HRESULT h; if (!fn || !o) return BAD; *o = 0; h = rx_sh_new(d, 1, fn, NULL, &s); if (h == D3D_OK) *o = s->handle; return h; }
static HRESULT WINAPI d_SetPixelShader(RXDEV *d, DWORD v) { RXSH *s = v ? rx_sh_find(d, 1, v) : NULL; if (v && !s) return BAD; rx_bind(&ST->ps, (RXOBJ *)s); ST->psh = v; MK(ps); return D3D_OK; }
static HRESULT WINAPI d_GetPixelShader(RXDEV *d, DWORD *o) { if (!o) return BAD; *o = d->s.psh; return D3D_OK; }
static HRESULT WINAPI d_DeletePixelShader(RXDEV *d, DWORD v) { RXSH *s = rx_sh_find(d, 1, v); if (!s) return BAD; if (d->s.psh == v) { rx_bind(&d->s.ps, NULL); d->s.psh = 0; d->dirty = 1; } rx_release(s); return D3D_OK; }
static HRESULT WINAPI d_SetPixelShaderConstant(RXDEV *d, DWORD r, const void *v, DWORD n) { DWORD i; if (!v || r + n > 8) return BAD; memcpy(ST->pc[r], v, n * 16); for (i = 0; i < n; i++) { MK(pc[r + i]); } return D3D_OK; }
static HRESULT WINAPI d_GetPixelShaderConstant(RXDEV *d, DWORD r, void *v, DWORD n) { if (!v || r + n > 8) return BAD; memcpy(v, d->s.pc[r], n * 16); return D3D_OK; }
static HRESULT WINAPI d_GetPixelShaderFunction(RXDEV *d, DWORD v, void *o, DWORD *n) { RXSH *s = rx_sh_find(d, 1, v); return s ? tokens(s->fn, s->nfn, o, n) : BAD; }
static HRESULT WINAPI d_DrawPatch(RXDEV *d, UINT h, const float *s, const void *i) { (void)d; (void)h; (void)s; (void)i; return BAD; }
static HRESULT WINAPI d_DeletePatch(RXDEV *d, UINT h) { (void)d; (void)h; return BAD; }

/* ---- the Direct3D object ------------------------------------------------------------------------- */
static HRESULT WINAPI o_RegisterSoftwareDevice(RXOBJ *T, void *f) { (void)T; (void)f; return D3D_OK; }
static UINT WINAPI o_GetAdapterCount(RXOBJ *T) { (void)T; return 1; }
static HRESULT WINAPI o_GetAdapterIdentifier(RXOBJ *T, UINT a, DWORD f, IDENT8 *o)
{
    static const GUID g = { 0x52455844, 0x5801, 0x4d33, { 0x80, 0x01, 'r', 'e', 'x', 'd', 'x', 1 } }; (void)T; (void)f;
    if (a || !o) return BAD;
    memset(o, 0, sizeof *o); lstrcpyA(o->driver, "rexdx.dll"); lstrcpyA(o->text, "RetroExtender Direct3D (software)"); o->id = g; return D3D_OK;
}
/* the modes: each size with 16 and with 32 bits */
static UINT WINAPI o_GetAdapterModeCount(RXOBJ *T, UINT a) { int n = 0, w, h; (void)T; if (a) return 0; while (rx_mode(n, &w, &h)) n++; return (UINT)n * 2; }
static HRESULT WINAPI o_EnumAdapterModes(RXOBJ *T, UINT a, UINT i, D3DDISPLAYMODE *m) { int w, h; (void)T; if (a || !m || !rx_mode((int)(i / 2), &w, &h)) return BAD; m->Width = (UINT)w; m->Height = (UINT)h; m->RefreshRate = 60; m->Format = (D3DFORMAT)(i & 1 ? RXF_X8R8G8B8 : RXF_R5G6B5); return D3D_OK; }
static HRESULT WINAPI o_GetAdapterDisplayMode(RXOBJ *T, UINT a, D3DDISPLAYMODE *m) { (void)T; if (a || !m) return BAD; dmode(m, NULL); return D3D_OK; }
static int scr(DWORD f) { return f == RXF_X8R8G8B8 || f == RXF_R5G6B5 || f == RXF_X1R5G5B5; }
static HRESULT WINAPI o_CheckDeviceType(RXOBJ *T, UINT a, DWORD t, DWORD df, DWORD bf, BOOL win) { (void)T; if (a || t < 1 || t > 3) return BAD; if (t != 1 || !scr(df) || !rx_can_target(bf)) return D3DERR_NOTAVAILABLE; return !win && (df == RXF_R5G6B5) != (bf == RXF_R5G6B5) ? D3DERR_NOTAVAILABLE : D3D_OK; }
static HRESULT WINAPI o_CheckDeviceFormat(RXOBJ *T, UINT a, DWORD t, DWORD af, DWORD u, DWORD rt, DWORD f) { (void)T; if (a) return BAD; if (t != 1 || !scr(af)) return D3DERR_NOTAVAILABLE; return rx_checkfmt8(u, rt, f); }
static HRESULT WINAPI o_CheckDeviceMultiSampleType(RXOBJ *T, UINT a, DWORD t, DWORD f, BOOL win, DWORD ms) { (void)T; (void)f; (void)win; if (a) return BAD; return t == 1 && ms <= 1 ? D3D_OK : D3DERR_NOTAVAILABLE; }
static HRESULT WINAPI o_CheckDepthStencilMatch(RXOBJ *T, UINT a, DWORD t, DWORD af, DWORD rf, DWORD zf) { (void)T; (void)af; if (a) return BAD; return t == 1 && rx_can_target(rf) && rx_isdepth(zf) ? D3D_OK : D3DERR_NOTAVAILABLE; }
static HRESULT WINAPI o_GetDeviceCaps(RXOBJ *T, UINT a, DWORD t, BYTE *c) { (void)T; if (a || !c) return BAD; if (t != 1) return t == 2 || t == 3 ? D3DERR_NOTAVAILABLE : BAD; caps(c); return D3D_OK; }
/* The monitor's handle: the system's (Windows 98, 2000 and later), else the one
 * REXSHIM's EnumDisplayMonitors and MonitorFromPoint give out.  WPF looks for the
 * adapter's among those it has enumerated, and shows nothing when it is not there. */
HANDLE rx_monitor(void)
{
    typedef HANDLE (WINAPI *P)(POINT, DWORD); P f = (P)GetProcAddress(GetModuleHandleA("USER32.DLL"), "MonitorFromPoint"); POINT p; HANDLE h;
    p.x = p.y = 0; h = f ? f(p, 1) : NULL;
    return h ? h : (HANDLE)(ULONG_PTR)0x00010001;
}
static HMONITOR WINAPI o_GetAdapterMonitor(RXOBJ *T, UINT a) { (void)T; return a ? NULL : (HMONITOR)rx_monitor(); }
static HRESULT WINAPI o_CreateDevice(RXOBJ *T, UINT a, DWORD t, HWND w, DWORD b, PP8 *pp, RXDEV **o)
{
    RXDEV *d; D3DPRESENT_PARAMETERS p; HRESULT h;
    if (o) *o = NULL;
    if (a || !pp || !o || (!w && !pp->wnd)) return BAD;
    if (t != 1) { rx_once("a reference device"); return D3DERR_NOTAVAILABLE; }
    if (params(pp, &p) != D3D_OK) return BAD;
    d = (RXDEV *)rx_obj(sizeof *d, RXO_DEV, NULL, vt(T_DEV)); if (!d) return E_OUTOFMEMORY;
    d->ver = 8; d->d3d = T; rx_addref(T); d->focus = w; d->behave = b;
    h = rx_dev_init(d, &p, vt(T_SW), vt(T_SF));
    if (h != D3D_OK) { rx_release(d); return h; }
    rx_state8(d); given(pp, &p);
    rx_log("Direct3D 8: device %ux%u format %lu, %s, depth buffer %s", p.BackBufferWidth, p.BackBufferHeight, (DWORD)p.BackBufferFormat, (LPSTR)(p.Windowed ? "in a window" : "full screen"), (LPSTR)(d->ds ? "yes" : "no"));
    *o = d; return D3D_OK;
}
void *WINAPI rxe_Direct3DCreate8(UINT sdk) { (void)sdk; return rx_obj(sizeof(RXOBJ), RXO_D3D, NULL, vt(T_D3D)); }       /* (220 with Microsoft's kit; others pass what they like) */

/* ---- the method tables ----------------------------------------------------------------------------- */
#define V(f) ((const void *)(f))
#define U_HEAD V(u_QI), V(u_AddRef), V(u_Release)
#define R_HEAD U_HEAD, V(u_GetDevice), V(u_SetPrivateData), V(u_GetPrivateData), V(u_FreePrivateData)
static const void *const o_vt[] = { U_HEAD, V(o_RegisterSoftwareDevice), V(o_GetAdapterCount), V(o_GetAdapterIdentifier), V(o_GetAdapterModeCount), V(o_EnumAdapterModes), V(o_GetAdapterDisplayMode), V(o_CheckDeviceType), V(o_CheckDeviceFormat), V(o_CheckDeviceMultiSampleType),
    V(o_CheckDepthStencilMatch), V(o_GetDeviceCaps), V(o_GetAdapterMonitor), V(o_CreateDevice) };
static const void *const d_vt[] = { U_HEAD, V(d_TestCooperativeLevel), V(d_GetAvailableTextureMem), V(d_ResourceManagerDiscardBytes), V(d_GetDirect3D), V(d_GetDeviceCaps), V(d_GetDisplayMode), V(d_GetCreationParameters), V(d_SetCursorProperties), V(d_SetCursorPosition), V(d_ShowCursor),
    V(d_CreateAdditionalSwapChain), V(d_Reset), V(d_Present), V(d_GetBackBuffer), V(d_GetRasterStatus), V(d_SetGammaRamp), V(d_GetGammaRamp), V(d_CreateTexture), V(d_CreateVolumeTexture), V(d_CreateCubeTexture), V(d_CreateVertexBuffer), V(d_CreateIndexBuffer), V(d_CreateRenderTarget),
    V(d_CreateDepthStencilSurface), V(d_CreateImageSurface), V(d_CopyRects), V(d_UpdateTexture), V(d_GetFrontBuffer), V(d_SetRenderTarget), V(d_GetRenderTarget), V(d_GetDepthStencilSurface), V(d_BeginScene), V(d_EndScene), V(d_Clear), V(d_SetTransform), V(d_GetTransform), V(d_MultiplyTransform),
    V(d_SetViewport), V(d_GetViewport), V(d_SetMaterial), V(d_GetMaterial), V(d_SetLight), V(d_GetLight), V(d_LightEnable), V(d_GetLightEnable), V(d_SetClipPlane), V(d_GetClipPlane), V(d_SetRenderState), V(d_GetRenderState), V(d_BeginStateBlock), V(d_EndStateBlock), V(d_ApplyStateBlock),
    V(d_CaptureStateBlock), V(d_DeleteStateBlock), V(d_CreateStateBlock), V(d_SetClipStatus), V(d_GetClipStatus), V(d_GetTexture), V(d_SetTexture), V(d_GetTextureStageState), V(d_SetTextureStageState), V(d_ValidateDevice), V(d_GetInfo), V(d_SetPaletteEntries), V(d_GetPaletteEntries),
    V(d_SetCurrentTexturePalette), V(d_GetCurrentTexturePalette), V(d_DrawPrimitive), V(d_DrawIndexedPrimitive), V(d_DrawPrimitiveUP), V(d_DrawIndexedPrimitiveUP), V(d_ProcessVertices), V(d_CreateVertexShader), V(d_SetVertexShader), V(d_GetVertexShader), V(d_DeleteVertexShader),
    V(d_SetVertexShaderConstant), V(d_GetVertexShaderConstant), V(d_GetVertexShaderDeclaration), V(d_GetVertexShaderFunction), V(d_SetStreamSource), V(d_GetStreamSource), V(d_SetIndices), V(d_GetIndices), V(d_CreatePixelShader), V(d_SetPixelShader), V(d_GetPixelShader), V(d_DeletePixelShader),
    V(d_SetPixelShaderConstant), V(d_GetPixelShaderConstant), V(d_GetPixelShaderFunction), V(d_DrawPatch), V(d_DrawPatch), V(d_DeletePatch) };
static const void *const s_vt[] = { R_HEAD, V(s_GetContainer), V(s_GetDesc), V(s_LockRect), V(s_UnlockRect) };
#define B_TEX R_HEAD, V(t_SetPriority), V(t_GetPriority), V(u_PreLoad), V(t_GetType), V(t_SetLOD), V(t_GetLOD), V(t_GetLevelCount), V(t_GetLevelDesc)
static const void *const t_vt[] = { B_TEX, V(t_GetSurfaceLevel), V(t_LockRect), V(t_UnlockRect), V(t_AddDirtyRect) };
static const void *const c_vt[] = { B_TEX, V(c_GetCubeMapSurface), V(c_LockRect), V(c_UnlockRect), V(c_AddDirtyRect) };
static const void *const b_vt[] = { R_HEAD, V(b_SetPriority), V(b_GetPriority), V(u_PreLoad), V(b_GetType), V(b_Lock), V(b_Unlock), V(b_GetDesc) };
static const void *const w_vt[] = { U_HEAD };                        /* (the swap chain is never handed out) */
const RXTAB rx_tabs_d8[] = { RXTAB_OF(o_vt, "IDirect3D8"), RXTAB_OF(d_vt, "IDirect3DDevice8"), RXTAB_OF(s_vt, "IDirect3DSurface8"), RXTAB_OF(t_vt, "IDirect3DTexture8"), RXTAB_OF(c_vt, "IDirect3DCubeTexture8"), RXTAB_OF(b_vt, "IDirect3DVertexBuffer8"), { NULL, 0, NULL } };
static const void *vt(int w) { return w == T_D3D ? o_vt : w == T_DEV ? d_vt : w == T_SF ? s_vt : w == T_TX ? t_vt : w == T_CX ? c_vt : w == T_SW ? w_vt : b_vt; }
