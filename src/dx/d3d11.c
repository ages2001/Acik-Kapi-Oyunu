/*
 * d3d11.c - RetroExtender DirectX: Direct3D 11 at feature level 9.3
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Direct3D 11 also runs on graphics cards of the Direct3D 9 generation: it
 * calls that "feature level 9_1 to 9_3", and a program made for Windows 8 and
 * later (every packaged one has to) is content with it or says so.  The
 * shaders for these levels (vs_4_0_level_9_3 ...) carry their program twice:
 * for Direct3D 10, and in a part named "Aon9" for shader version 2, together
 * with lists that say which constants of the program's buffers go to which
 * register.  So the rasteriser and the shaders of Direct3D 9 (dxras.c, dxsm.c)
 * can do the work; here is the way from the one to the other.
 *
 * Not there, and said so: feature levels from 10_0 on (shaders without Aon9,
 * geometry, hull, domain and compute shaders, unordered access), deferred
 * contexts, multisampling.
 *
 * Direct3D 11 has the middle of a pixel at 0.5, version 9 at 0: the shaders
 * for level 9 add a constant to the position for that ("Vertex Shader position
 * offset"), which is filled in at every drawing call.
 */
#define DX11_GUIDS
#include "dx11.h"
#include "dxsh.h"
#include "rexlegacy.h"
#include <math.h>

#define HR_UNSUP ((HRESULT)0x887A0004L)          /* DXGI_ERROR_UNSUPPORTED */
#define HR_CALL  ((HRESULT)0x887A0001L)          /* DXGI_ERROR_INVALID_CALL */
static int same(REFIID a, const GUID *b) { return !memcmp(a, b, sizeof(GUID)); }

/* ---- objects ------------------------------------------------------------------------- */
void *g_new(DWORD size, int kind, GDEV *d, const void *vt)
{
    GOBJ *o = (GOBJ *)rx_alloc(size);
    if (!o) return NULL;
    o->vt = vt; o->kind = kind; o->ref = 1; o->dev = d; g_dxgi_init(o); if (d) g_add(d);
    return o;
}
static void dev_free(GDEV *d);
static void destroy(GOBJ *o)
{
    RXPRIV *p, *q; int i;
    for (p = o->priv; p; p = q) { q = p->next; if (p->flags & 1) { IUnknown *u = *(IUnknown **)(p + 1); u->lpVtbl->Release(u); } rx_free(p); }
    switch (o->kind) {
    case GK_BUF: if (((GBUF *)o)->b) rx_release(((GBUF *)o)->b); break;
    case GK_TEX: for (i = 0; i < 6; i++) if (((GTEX *)o)->t[i]) rx_release(((GTEX *)o)->t[i]); break;
    case GK_SRV: case GK_RTV: case GK_DSV: g_bind(&((GVIEW *)o)->res, NULL); break;
    case GK_VS: case GK_PS: if (((GSH *)o)->sh) rx_release(((GSH *)o)->sh); rx_free(((GSH *)o)->map); break;
    case GK_LAYOUT: if (((GLAY *)o)->decl) rx_release(((GLAY *)o)->decl); break;
    default: g_dxgi_free(o);
    }
    rx_free(o);
}
/* ref: what the program holds; iref: what the device holds, a view on its texture.  The context is a part of the device */
ULONG g_add(void *p)
{
    GOBJ *o = (GOBJ *)p; LONG n;
    if (o->kind == GK_CTX) return g_add(o->dev);
    n = rexl_add(&o->ref, 1); if (n == 1 && o->dev && &o->dev->o != o) g_add(o->dev);
    return (ULONG)n;
}
ULONG g_rel(void *p)
{
    GOBJ *o = (GOBJ *)p; LONG n; GDEV *d;
    if (o->kind == GK_CTX) return g_rel(o->dev);
    if (o->ref <= 0) return 0;
    n = rexl_add(&o->ref, -1); if (n) return (ULONG)n;
    if (o->kind == GK_DEV) { dev_free((GDEV *)o); return 0; }
    d = o->dev; if (!o->iref) destroy(o);
    if (d) g_rel(d);
    return 0;
}
void g_bind(void *slot, void *v)
{
    GOBJ **s = (GOBJ **)slot, *o = *s, *n = (GOBJ *)v;
    if (o == n) return;
    if (n) rexl_add(&n->iref, 1);
    *s = n;
    if (o && rexl_add(&o->iref, -1) == 0 && o->ref <= 0) destroy(o);
}
static const GUID *const *iids(int kind)
{
    static const GUID *const dev[] = { &IID_ID3D11Device, &IID_ID3D11Device1, NULL }, *const ctx[] = { &IID_ID3D11DeviceChild, &IID_ID3D11DeviceContext, &IID_ID3D11DeviceContext1, NULL }, *const buf[] = { &IID_ID3D11DeviceChild, &IID_ID3D11Resource, &IID_ID3D11Buffer, NULL },
        *const t1[] = { &IID_ID3D11DeviceChild, &IID_ID3D11Resource, &IID_ID3D11Texture2D, NULL }, *const srv[] = { &IID_ID3D11DeviceChild, &IID_ID3D11View, &IID_ID3D11ShaderResourceView, NULL }, *const rtv[] = { &IID_ID3D11DeviceChild, &IID_ID3D11View, &IID_ID3D11RenderTargetView, NULL }, *const dsv[] = { &IID_ID3D11DeviceChild, &IID_ID3D11View, &IID_ID3D11DepthStencilView, NULL },
        *const lay[] = { &IID_ID3D11DeviceChild, &IID_ID3D11InputLayout, NULL }, *const vs[] = { &IID_ID3D11DeviceChild, &IID_ID3D11VertexShader, NULL }, *const ps[] = { &IID_ID3D11DeviceChild, &IID_ID3D11PixelShader, NULL }, *const bl[] = { &IID_ID3D11DeviceChild, &IID_ID3D11BlendState, &IID_ID3D11BlendState1, NULL }, *const ds[] = { &IID_ID3D11DeviceChild, &IID_ID3D11DepthStencilState, NULL },
        *const rs[] = { &IID_ID3D11DeviceChild, &IID_ID3D11RasterizerState, &IID_ID3D11RasterizerState1, NULL }, *const ss[] = { &IID_ID3D11DeviceChild, &IID_ID3D11SamplerState, NULL }, *const qu[] = { &IID_ID3D11DeviceChild, &IID_ID3D11Asynchronous, &IID_ID3D11Query, &IID_ID3D11Predicate, NULL },
        *const fa[] = { &IID_IDXGIObject, &IID_IDXGIFactory, &IID_IDXGIFactory1, &IID_IDXGIFactory2, NULL }, *const ad[] = { &IID_IDXGIObject, &IID_IDXGIAdapter, &IID_IDXGIAdapter1, &IID_IDXGIAdapter2, NULL }, *const ou[] = { &IID_IDXGIObject, &IID_IDXGIOutput, &IID_IDXGIOutput1, NULL }, *const sw[] = { &IID_IDXGIObject, &IID_IDXGIDeviceSubObject, &IID_IDXGISwapChain, &IID_IDXGISwapChain1, &IID_IDXGISwapChain2, NULL };
    static const GUID *const *const t[] = { NULL, dev, ctx, buf, t1, srv, rtv, dsv, lay, vs, ps, bl, ds, rs, ss, qu, fa, ad, ou, sw };
    return t[kind];
}
HRESULT g_qi(void *p, REFIID r, void **out)
{
    GOBJ *o = (GOBJ *)p; const GUID *const *g; int i; char b[80]; const GUID *q = (const GUID *)r;
    if (!out) return E_POINTER;
    *out = NULL;
    if (o->kind == GK_TEX && ((GTEX *)o)->dim != 2 && same(r, &IID_ID3D11Texture2D)) return E_NOINTERFACE;
    if (o->kind == GK_TEX && ((GTEX *)o)->dim != 2 && same(r, ((GTEX *)o)->dim == 1 ? &IID_ID3D11Texture1D : &IID_ID3D11Texture3D)) { *out = o; g_add(o); return S_OK; }
    if (same(r, &IID_IUnknown)) { *out = o; g_add(o); return S_OK; }
    for (g = iids(o->kind); *g; g++) if (same(r, *g)) { *out = o; g_add(o); return S_OK; }
    if ((i = g_dxgi_sub(o, r)) >= 0) { *out = &o->sub[i]; g_add(o); return S_OK; }
    if (rx_tracing) { wsprintfA(b, "D3D11 object %d: {%08lX-%04X-%04X}", o->kind, q->Data1, q->Data2, q->Data3); rx_log("no interface %s", b); }
    return E_NOINTERFACE;
}
HRESULT g_priv_set(GOBJ *o, REFGUID g, UINT n, const void *v, int unk)
{
    RXPRIV **pp, *p;
    for (pp = &o->priv; (p = *pp) != NULL; pp = &p->next) if (same(&p->id, (const GUID *)g)) { *pp = p->next; if (p->flags & 1) { IUnknown *u = *(IUnknown **)(p + 1); u->lpVtbl->Release(u); } rx_free(p); break; }
    if (!v || (unk && !*(IUnknown *const *)v)) return S_OK;
    if ((p = (RXPRIV *)rx_alloc(sizeof *p + n)) == NULL) return E_OUTOFMEMORY;
    p->id = *(const GUID *)g; p->size = n; p->flags = (DWORD)unk; memcpy(p + 1, v, n); if (unk) { IUnknown *u = *(IUnknown *const *)v; u->lpVtbl->AddRef(u); }
    p->next = o->priv; o->priv = p;
    return S_OK;
}
HRESULT g_priv_get(GOBJ *o, REFGUID g, UINT *n, void *v)
{
    RXPRIV *p; UINT have;
    if (!n) return E_INVALIDARG;
    have = *n; *n = 0;
    for (p = o->priv; p; p = p->next) if (same(&p->id, (const GUID *)g)) { *n = p->size; if (!v) return S_OK; if (have < p->size) return (HRESULT)0x887A0003L; memcpy(v, p + 1, p->size); if (p->flags & 1) { IUnknown *u = *(IUnknown **)(p + 1); u->lpVtbl->AddRef(u); } return S_OK; }
    return (HRESULT)0x887A0002L;                 /* DXGI_ERROR_NOT_FOUND */
}
#define UNK(P, IF) \
    static HRESULT STDMETHODCALLTYPE P##_QI(IF *T, REFIID r, void **o) { return g_qi(T, r, o); } static ULONG STDMETHODCALLTYPE P##_AddRef(IF *T) { return g_add(T); } static ULONG STDMETHODCALLTYPE P##_Release(IF *T) { return g_rel(T); }
#define CHILD(P, IF) UNK(P, IF) \
    static void STDMETHODCALLTYPE P##_GetDevice(IF *T, ID3D11Device **d) { *d = (ID3D11Device *)((GOBJ *)T)->dev; g_add(*d); } \
    static HRESULT STDMETHODCALLTYPE P##_GPD(IF *T, REFGUID g, UINT *n, void *v) { return g_priv_get((GOBJ *)T, g, n, v); } static HRESULT STDMETHODCALLTYPE P##_SPD(IF *T, REFGUID g, UINT n, const void *v) { return g_priv_set((GOBJ *)T, g, n, v, 0); } \
    static HRESULT STDMETHODCALLTYPE P##_SPI(IF *T, REFGUID g, const IUnknown *v) { return g_priv_set((GOBJ *)T, g, sizeof v, &v, 1); }
#define CHILDV(P) P##_QI, P##_AddRef, P##_Release, P##_GetDevice, P##_GPD, P##_SPD, P##_SPI

/* ---- formats ------------------------------------------------------------------------------ */
static const struct { short f, bytes; DWORD in; char srgb, kind; } FT[] = {         /* kind: 1 texture, 2 target, 4 depth, 8 vertices only; bytes: of a pixel, or (negative) of a block of 4 x 4 */
    { DXGI_FORMAT_R8G8B8A8_TYPELESS, 4, RXF_A8B8G8R8, 0, 3 }, { DXGI_FORMAT_R8G8B8A8_UNORM, 4, RXF_A8B8G8R8, 0, 3 }, { DXGI_FORMAT_R8G8B8A8_UNORM_SRGB, 4, RXF_A8B8G8R8, 1, 3 }, { DXGI_FORMAT_B8G8R8A8_TYPELESS, 4, RXF_A8R8G8B8, 0, 3 }, { DXGI_FORMAT_B8G8R8A8_UNORM, 4, RXF_A8R8G8B8, 0, 3 }, { DXGI_FORMAT_B8G8R8A8_UNORM_SRGB, 4, RXF_A8R8G8B8, 1, 3 },
    { DXGI_FORMAT_B8G8R8X8_TYPELESS, 4, RXF_X8R8G8B8, 0, 3 }, { DXGI_FORMAT_B8G8R8X8_UNORM, 4, RXF_X8R8G8B8, 0, 3 }, { DXGI_FORMAT_B8G8R8X8_UNORM_SRGB, 4, RXF_X8R8G8B8, 1, 3 }, { DXGI_FORMAT_B5G6R5_UNORM, 2, RXF_R5G6B5, 0, 3 }, { DXGI_FORMAT_B5G5R5A1_UNORM, 2, RXF_A1R5G5B5, 0, 3 }, { DXGI_FORMAT_B4G4R4A4_UNORM, 2, RXF_A4R4G4B4, 0, 1 },
    { DXGI_FORMAT_R8_TYPELESS, 1, RXF_R8, 0, 1 }, { DXGI_FORMAT_R8_UNORM, 1, RXF_R8, 0, 1 }, { DXGI_FORMAT_A8_UNORM, 1, RXF_A8, 0, 1 }, { DXGI_FORMAT_R8G8_TYPELESS, 2, RXF_R8G8, 0, 1 }, { DXGI_FORMAT_R8G8_UNORM, 2, RXF_R8G8, 0, 1 }, { DXGI_FORMAT_R8G8_SNORM, 2, RXF_V8U8, 0, 1 }, { DXGI_FORMAT_R8G8B8A8_SNORM, 4, RXF_Q8W8V8U8, 0, 1 }, { DXGI_FORMAT_R16G16_SNORM, 4, RXF_V16U16, 0, 1 },
    { DXGI_FORMAT_R10G10B10A2_UNORM, 4, RXF_A2B10G10R10, 0, 3 }, { DXGI_FORMAT_R16G16_UNORM, 4, RXF_G16R16, 0, 3 }, { DXGI_FORMAT_R16G16B16A16_TYPELESS, 8, RXF_A16B16G16R16F, 0, 3 }, { DXGI_FORMAT_R16G16B16A16_FLOAT, 8, RXF_A16B16G16R16F, 0, 3 }, { DXGI_FORMAT_R16G16B16A16_UNORM, 8, RXF_A16B16G16R16, 0, 3 },
    { DXGI_FORMAT_R16_FLOAT, 2, RXF_R16F, 0, 3 }, { DXGI_FORMAT_R16G16_FLOAT, 4, RXF_G16R16F, 0, 3 }, { DXGI_FORMAT_R32_FLOAT, 4, RXF_R32F, 0, 3 }, { DXGI_FORMAT_R32G32_FLOAT, 8, RXF_G32R32F, 0, 3 }, { DXGI_FORMAT_R32G32B32A32_FLOAT, 16, RXF_A32B32G32R32F, 0, 3 },
    { DXGI_FORMAT_BC1_TYPELESS, -8, RXF_DXT(1), 0, 1 }, { DXGI_FORMAT_BC1_UNORM, -8, RXF_DXT(1), 0, 1 }, { DXGI_FORMAT_BC1_UNORM_SRGB, -8, RXF_DXT(1), 1, 1 }, { DXGI_FORMAT_BC2_TYPELESS, -16, RXF_DXT(3), 0, 1 }, { DXGI_FORMAT_BC2_UNORM, -16, RXF_DXT(3), 0, 1 }, { DXGI_FORMAT_BC2_UNORM_SRGB, -16, RXF_DXT(3), 1, 1 }, { DXGI_FORMAT_BC3_TYPELESS, -16, RXF_DXT(5), 0, 1 }, { DXGI_FORMAT_BC3_UNORM, -16, RXF_DXT(5), 0, 1 }, { DXGI_FORMAT_BC3_UNORM_SRGB, -16, RXF_DXT(5), 1, 1 },
    { DXGI_FORMAT_D16_UNORM, 2, RXF_D16, 0, 4 }, { DXGI_FORMAT_R16_TYPELESS, 2, RXF_D16, 0, 4 }, { DXGI_FORMAT_D24_UNORM_S8_UINT, 4, RXF_D24S8, 0, 4 }, { DXGI_FORMAT_R24G8_TYPELESS, 4, RXF_D24S8, 0, 4 }, { DXGI_FORMAT_D32_FLOAT, 4, RXF_D24X8, 0, 4 }, { DXGI_FORMAT_R32_TYPELESS, 4, RXF_D24X8, 0, 4 },
    { DXGI_FORMAT_R32G32B32_FLOAT, 12, 0, 0, 8 }, { DXGI_FORMAT_R8G8B8A8_UINT, 4, 0, 0, 8 }, { DXGI_FORMAT_R16G16_SINT, 4, 0, 0, 8 }, { DXGI_FORMAT_R16G16B16A16_SINT, 8, 0, 0, 8 }, { DXGI_FORMAT_R16G16B16A16_SNORM, 8, 0, 0, 8 } };
static int frow(DXGI_FORMAT f) { int i; for (i = 0; i < (int)(sizeof FT / sizeof FT[0]); i++) if (FT[i].f == (int)f) return i; return -1; }
DWORD g_fmt(DXGI_FORMAT f, int *bytes, int *srgb) { int i = frow(f); if (bytes) *bytes = i < 0 ? 0 : FT[i].bytes; if (srgb) *srgb = i < 0 ? 0 : FT[i].srgb; return i < 0 ? 0 : FT[i].in; }

/* ---- buffers ----------------------------------------------------------------------------------- */
#define BF ((GBUF *)T)
CHILD(bu, ID3D11Buffer)
static void STDMETHODCALLTYPE bu_GetType(ID3D11Buffer *T, D3D11_RESOURCE_DIMENSION *t) { (void)T; *t = D3D11_RESOURCE_DIMENSION_BUFFER; }
static void STDMETHODCALLTYPE bu_SetEP(ID3D11Buffer *T, UINT p) { (void)T; (void)p; } static UINT STDMETHODCALLTYPE bu_GetEP(ID3D11Buffer *T) { (void)T; return 0; }
static void STDMETHODCALLTYPE bu_GetDesc(ID3D11Buffer *T, D3D11_BUFFER_DESC *d) { *d = BF->d; }
static const ID3D11BufferVtbl V_BU = { CHILDV(bu), bu_GetType, bu_SetEP, bu_GetEP, bu_GetDesc };
#define DV ((GDEV *)T)
static HRESULT STDMETHODCALLTYPE dv_CreateBuffer(ID3D11Device1 *T, const D3D11_BUFFER_DESC *q, const D3D11_SUBRESOURCE_DATA *in, ID3D11Buffer **out)
{
    GBUF *b;
    if (out) *out = NULL; if (!q || !q->ByteWidth) return E_INVALIDARG;
    if (q->Usage == D3D11_USAGE_IMMUTABLE && !in) return E_INVALIDARG;
    if ((q->BindFlags & D3D11_BIND_CONSTANT_BUFFER) && (q->ByteWidth & 15)) return E_INVALIDARG;
    if (q->BindFlags & (D3D11_BIND_UNORDERED_ACCESS | D3D11_BIND_STREAM_OUTPUT)) { rx_once("D3D11: buffers for unordered access and stream output"); return E_INVALIDARG; }
    if (!out) return S_FALSE;
    if ((b = (GBUF *)g_new(sizeof *b, GK_BUF, DV, &V_BU)) == NULL) return E_OUTOFMEMORY;
    b->d = *q; b->b = rx_buf(DV->r, RXO_VB, q->ByteWidth, 0, 0, 0, D3DPOOL_DEFAULT, NULL); if (!b->b) { g_rel(b); return E_OUTOFMEMORY; }
    if (in && in->pSysMem) memcpy(b->b->p, in->pSysMem, q->ByteWidth);
    *out = (ID3D11Buffer *)b;
    return S_OK;
}

/* ---- textures ------------------------------------------------------------------------------------- */
#define TX ((GTEX *)T)
CHILD(tx, ID3D11Texture2D)
static void STDMETHODCALLTYPE tx_GetType(ID3D11Texture2D *T, D3D11_RESOURCE_DIMENSION *t) { *t = (D3D11_RESOURCE_DIMENSION)(D3D11_RESOURCE_DIMENSION_BUFFER + TX->dim); }
static void STDMETHODCALLTYPE tx_SetEP(ID3D11Texture2D *T, UINT p) { (void)T; (void)p; } static UINT STDMETHODCALLTYPE tx_GetEP(ID3D11Texture2D *T) { (void)T; return 0; }
static void STDMETHODCALLTYPE tx_GetDesc(ID3D11Texture2D *T, D3D11_TEXTURE2D_DESC *d)
{
    const GTEX *t = TX;
    if (t->dim == 1) { D3D11_TEXTURE1D_DESC *q = (D3D11_TEXTURE1D_DESC *)d; q->Width = t->w; q->MipLevels = t->levels; q->ArraySize = t->layers; q->Format = t->fmt; q->Usage = t->use; q->BindFlags = t->bind; q->CPUAccessFlags = t->cpu; q->MiscFlags = t->misc; return; }
    if (t->dim == 3) { D3D11_TEXTURE3D_DESC *q = (D3D11_TEXTURE3D_DESC *)d; q->Width = t->w; q->Height = t->h; q->Depth = t->depth; q->MipLevels = t->levels; q->Format = t->fmt; q->Usage = t->use; q->BindFlags = t->bind; q->CPUAccessFlags = t->cpu; q->MiscFlags = t->misc; return; }
    d->Width = t->w; d->Height = t->h; d->MipLevels = t->levels; d->ArraySize = t->layers; d->Format = t->fmt; d->SampleDesc.Count = 1; d->SampleDesc.Quality = 0; d->Usage = t->use; d->BindFlags = t->bind; d->CPUAccessFlags = t->cpu; d->MiscFlags = t->misc;
}
static const ID3D11Texture2DVtbl V_TX = { CHILDV(tx), tx_GetType, tx_SetEP, tx_GetEP, tx_GetDesc };
RXLEV *g_level(GTEX *t, UINT sub, int *slice)    /* a subresource: level + layer * levels */
{
    UINT l = sub % t->levels, a = sub / t->levels; if (slice) *slice = 0;
    if (a >= t->layers) return NULL;
    return t->nt == 1 && t->layers == 6 ? &t->t[0]->x.lev[a][l] : a < 6 && t->t[a] ? &t->t[a]->x.lev[0][l] : NULL;
}
static void put(GTEX *t, RXLEV *v, UINT level, const D3D11_BOX *b, const void *src, UINT pitch, UINT slice)     /* memory into a level */
{
    int by; UINT x = b ? b->left : 0, y = b ? b->top : 0, z = b ? b->front : 0, deep = RX_MAX(t->depth >> level, 1), h1 = (UINT)v->h / deep, w = (b ? b->right : (UINT)v->w) - x, h = (b ? b->bottom : h1) - y, d = (b ? b->back : deep) - z, i, k, n, rows; const BYTE *s = (const BYTE *)src;
    g_fmt(t->fmt, &by, NULL);
    if (by < 0) { x /= 4; y /= 4; w = (w + 3) / 4; h = (h + 3) / 4; by = -by; h1 = (h1 + 3) / 4; }
    n = w * by; rows = h;
    for (k = 0; k < d; k++) for (i = 0; i < rows; i++) memcpy(v->bits + ((z + k) * h1 + y + i) * v->pitch + x * by, s + k * slice + i * pitch, n);
    v->dirty = 1;
}
static HRESULT mktex(GDEV *d, int dim, UINT w, UINT h, UINT depth, UINT levels, UINT layers, DXGI_FORMAT f, D3D11_USAGE use, UINT bind, UINT cpu, UINT misc, const D3D11_SUBRESOURCE_DATA *in, GTEX **out)
{
    int k = frow(f), i, cube = (misc & D3D11_RESOURCE_MISC_TEXTURECUBE) != 0, full = 1; GTEX *t; DWORD u = 0; HRESULT hr = S_OK; UINT a = RX_MAX(w, RX_MAX(h, depth));
    if (out) *out = NULL;
    if (!w || !h || !depth || !layers) return E_INVALIDARG;
    if (k < 0 || FT[k].kind == 8) { rx_log("D3D11: no textures of format %d", (int)f); return E_INVALIDARG; }
    if ((bind & D3D11_BIND_RENDER_TARGET && !(FT[k].kind & 2)) || (bind & D3D11_BIND_DEPTH_STENCIL && !(FT[k].kind & 4)) || bind & D3D11_BIND_UNORDERED_ACCESS) { rx_log("D3D11: format %d cannot be used that way (%X)", (int)f, bind); return E_INVALIDARG; }
    if (FT[k].kind == 4 && bind & D3D11_BIND_SHADER_RESOURCE) { rx_once("D3D11: a depth buffer that is read as a texture (feature level 10)"); return E_INVALIDARG; }
    if (use == D3D11_USAGE_IMMUTABLE && !in) return E_INVALIDARG;
    if (layers > 6 || (cube && layers != 6) || (dim == 3 && layers != 1)) { rx_once("D3D11: arrays of textures (feature level 10)"); return E_INVALIDARG; }
    while (a > 1) { a >>= 1; full++; }
    if (!levels || levels > (UINT)full) levels = (UINT)full;
    if (!out) return S_FALSE;
    if ((t = (GTEX *)g_new(sizeof *t, GK_TEX, d, &V_TX)) == NULL) return E_OUTOFMEMORY;
    t->dim = dim; t->w = w; t->h = h; t->depth = depth; t->levels = levels; t->layers = layers; t->fmt = f; t->use = use; t->bind = bind; t->cpu = cpu; t->misc = misc; t->nt = cube ? 1 : (int)layers;
    if (bind & D3D11_BIND_DEPTH_STENCIL || FT[k].kind == 4) u = D3DUSAGE_DEPTHSTENCIL; else if (bind & D3D11_BIND_RENDER_TARGET) u = D3DUSAGE_RENDERTARGET;
    GLOCK(d);
    for (i = 0; i < t->nt && hr == S_OK; i++) hr = dim == 3 ? rx_vol_new(d->r, w, h, depth, levels, 0, FT[k].in, D3DPOOL_DEFAULT, NULL, &t->t[i]) : rx_tex_new(d->r, cube, w, h, levels, u, FT[k].in, D3DPOOL_DEFAULT, NULL, &t->t[i]);
    if (hr == S_OK && in) for (i = 0; i < (int)(levels * layers); i++) if (in[i].pSysMem) put(t, g_level(t, (UINT)i, NULL), (UINT)i % levels, NULL, in[i].pSysMem, in[i].SysMemPitch, in[i].SysMemSlicePitch);
    GUNLOCK(d);
    if (hr != S_OK) { rx_log("D3D11: a texture of %u x %u, format %d: %08lX", w, h, (int)f, hr); g_rel(t); return hr == E_OUTOFMEMORY || hr == D3DERR_OUTOFVIDEOMEMORY ? E_OUTOFMEMORY : E_INVALIDARG; }
    *out = t;
    return S_OK;
}
HRESULT g_tex2d(GDEV *d, const D3D11_TEXTURE2D_DESC *q, const D3D11_SUBRESOURCE_DATA *in, GTEX **out)
{
    if (q->SampleDesc.Count > 1) { rx_once("D3D11: multisampling"); return E_INVALIDARG; }
    return mktex(d, 2, q->Width, q->Height, 1, q->MipLevels, q->ArraySize, q->Format, q->Usage, q->BindFlags, q->CPUAccessFlags, q->MiscFlags, in, out);
}
static HRESULT STDMETHODCALLTYPE dv_CreateTexture1D(ID3D11Device1 *T, const D3D11_TEXTURE1D_DESC *q, const D3D11_SUBRESOURCE_DATA *in, ID3D11Texture1D **out) { return q ? mktex(DV, 1, q->Width, 1, 1, q->MipLevels, q->ArraySize, q->Format, q->Usage, q->BindFlags, q->CPUAccessFlags, q->MiscFlags, in, (GTEX **)out) : E_INVALIDARG; }
static HRESULT STDMETHODCALLTYPE dv_CreateTexture2D(ID3D11Device1 *T, const D3D11_TEXTURE2D_DESC *q, const D3D11_SUBRESOURCE_DATA *in, ID3D11Texture2D **out) { return q ? g_tex2d(DV, q, in, (GTEX **)out) : E_INVALIDARG; }
static HRESULT STDMETHODCALLTYPE dv_CreateTexture3D(ID3D11Device1 *T, const D3D11_TEXTURE3D_DESC *q, const D3D11_SUBRESOURCE_DATA *in, ID3D11Texture3D **out) { return q ? mktex(DV, 3, q->Width, q->Height, q->Depth, q->MipLevels, 1, q->Format, q->Usage, q->BindFlags, q->CPUAccessFlags, q->MiscFlags, in, (GTEX **)out) : E_INVALIDARG; }

/* ---- views -------------------------------------------------------------------------------------------- */
#define VW ((GVIEW *)T)
CHILD(vw, ID3D11ShaderResourceView)
static void STDMETHODCALLTYPE vw_GetResource(ID3D11ShaderResourceView *T, ID3D11Resource **r) { *r = (ID3D11Resource *)VW->res; g_add(VW->res); }
static void STDMETHODCALLTYPE vw_GetDescS(ID3D11ShaderResourceView *T, D3D11_SHADER_RESOURCE_VIEW_DESC *d) { *d = VW->d.srv; }
static void STDMETHODCALLTYPE vw_GetDescR(ID3D11ShaderResourceView *T, D3D11_RENDER_TARGET_VIEW_DESC *d) { *d = VW->d.rtv; }
static void STDMETHODCALLTYPE vw_GetDescD(ID3D11ShaderResourceView *T, D3D11_DEPTH_STENCIL_VIEW_DESC *d) { *d = VW->d.dsv; }
static const void *const V_SRV[] = { CHILDV(vw), vw_GetResource, vw_GetDescS }, *const V_RTV[] = { CHILDV(vw), vw_GetResource, vw_GetDescR }, *const V_DSV[] = { CHILDV(vw), vw_GetResource, vw_GetDescD };
static HRESULT mkview(GDEV *d, int kind, ID3D11Resource *res, DXGI_FORMAT f, UINT level, UINT nlev, UINT layer, GVIEW **out)
{
    GTEX *t = (GTEX *)res; GVIEW *v; int a = 0;
    if (out) *out = NULL;
    if (!t) return E_INVALIDARG;
    if (t->o.kind != GK_TEX) { rx_once("D3D11: a view of a buffer (feature level 10)"); return E_INVALIDARG; }
    if (f == DXGI_FORMAT_UNKNOWN) f = t->fmt;
    if (g_fmt(f, NULL, &a) != g_fmt(t->fmt, NULL, NULL)) { rx_log("D3D11: a view with format %d of a texture with format %d", (int)f, (int)t->fmt); return E_INVALIDARG; }
    if (level >= t->levels || layer >= t->layers * t->depth) return E_INVALIDARG;
    if (!out) return S_FALSE;
    if ((v = (GVIEW *)g_new(sizeof *v, kind, d, kind == GK_SRV ? (void *)V_SRV : kind == GK_RTV ? (void *)V_RTV : (void *)V_DSV)) == NULL) return E_OUTOFMEMORY;
    g_bind(&v->res, t); v->fmt = f; v->srgb = a; v->level = level; v->nlev = nlev == 0xFFFFFFFFUL || level + nlev > t->levels ? t->levels - level : nlev; v->layer = layer; v->t = t->nt == 1 ? t->t[0] : t->t[layer];
    if (kind != GK_SRV) { GLOCK(d); v->s = rx_tex_surf(v->t, t->nt == 1 && t->layers == 6 ? (int)layer : 0, level, NULL); GUNLOCK(d); if (!v->s) { g_rel(v); return E_OUTOFMEMORY; } }
    *out = v;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE dv_CreateSRV(ID3D11Device1 *T, ID3D11Resource *r, const D3D11_SHADER_RESOURCE_VIEW_DESC *q, ID3D11ShaderResourceView **out)
{
    D3D11_SHADER_RESOURCE_VIEW_DESC k; const GTEX *t = (const GTEX *)r; HRESULT hr; UINT layer = 0;
    if (!r) return E_INVALIDARG;
    if (q) k = *q; else { memset(&k, 0, sizeof k); k.ViewDimension = t->o.kind != GK_TEX ? D3D11_SRV_DIMENSION_BUFFER : t->dim == 1 ? D3D11_SRV_DIMENSION_TEXTURE1D : t->dim == 3 ? D3D11_SRV_DIMENSION_TEXTURE3D : t->misc & D3D11_RESOURCE_MISC_TEXTURECUBE ? D3D11_SRV_DIMENSION_TEXTURECUBE : t->layers > 1 ? D3D11_SRV_DIMENSION_TEXTURE2DARRAY : D3D11_SRV_DIMENSION_TEXTURE2D; k.Texture2D.MipLevels = 0xFFFFFFFFUL; if (t->o.kind == GK_TEX) k.Format = t->fmt; }
    if (k.ViewDimension == D3D11_SRV_DIMENSION_TEXTURE2DARRAY) { if (q && q->Texture2DArray.ArraySize == 1) layer = q->Texture2DArray.FirstArraySlice; else { rx_once("D3D11: a view of several textures of an array (feature level 10)"); return E_INVALIDARG; } }
    hr = mkview(DV, GK_SRV, r, k.Format, k.Texture2D.MostDetailedMip, k.Texture2D.MipLevels, layer, (GVIEW **)out);
    if (hr == S_OK) { GVIEW *v = (GVIEW *)*out; k.Format = v->fmt; k.Texture2D.MipLevels = v->nlev; v->d.srv = k; }
    return hr;
}
static HRESULT STDMETHODCALLTYPE dv_CreateUAV(ID3D11Device1 *T, ID3D11Resource *r, const D3D11_UNORDERED_ACCESS_VIEW_DESC *q, ID3D11UnorderedAccessView **out) { (void)T; (void)r; (void)q; if (out) *out = NULL; rx_once("D3D11: unordered access (feature level 11)"); return E_INVALIDARG; }
static HRESULT STDMETHODCALLTYPE dv_CreateRTV(ID3D11Device1 *T, ID3D11Resource *r, const D3D11_RENDER_TARGET_VIEW_DESC *q, ID3D11RenderTargetView **out)
{
    D3D11_RENDER_TARGET_VIEW_DESC k; HRESULT hr; UINT layer = 0;
    if (!r || (((GTEX *)r)->o.kind == GK_TEX && !(((GTEX *)r)->bind & D3D11_BIND_RENDER_TARGET))) return E_INVALIDARG;
    if (q) k = *q; else { memset(&k, 0, sizeof k); k.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D; }
    if (k.ViewDimension == D3D11_RTV_DIMENSION_TEXTURE2DARRAY) layer = k.Texture2DArray.FirstArraySlice;
    hr = mkview(DV, GK_RTV, r, k.Format, k.Texture2D.MipSlice, 1, layer, (GVIEW **)out); if (hr == S_OK) { k.Format = ((GVIEW *)*out)->fmt; ((GVIEW *)*out)->d.rtv = k; }
    return hr;
}
static HRESULT STDMETHODCALLTYPE dv_CreateDSV(ID3D11Device1 *T, ID3D11Resource *r, const D3D11_DEPTH_STENCIL_VIEW_DESC *q, ID3D11DepthStencilView **out)
{
    D3D11_DEPTH_STENCIL_VIEW_DESC k; HRESULT hr; UINT layer = 0;
    if (!r || (((GTEX *)r)->o.kind == GK_TEX && !(((GTEX *)r)->bind & D3D11_BIND_DEPTH_STENCIL))) return E_INVALIDARG;
    if (q) k = *q; else { memset(&k, 0, sizeof k); k.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D; }
    if (k.ViewDimension == D3D11_DSV_DIMENSION_TEXTURE2DARRAY) layer = k.Texture2DArray.FirstArraySlice;
    hr = mkview(DV, GK_DSV, r, k.Format, k.Texture2D.MipSlice, 1, layer, (GVIEW **)out); if (hr == S_OK) { k.Format = ((GVIEW *)*out)->fmt; ((GVIEW *)*out)->d.dsv = k; }
    return hr;
}

/* ---- shaders --------------------------------------------------------------------------------------------- */
static const DWORD *chunk(const void *code, SIZE_T n, DWORD tag, DWORD *len)      /* a part of the container "DXBC" */
{
    const BYTE *b = (const BYTE *)code; const DWORD *h = (const DWORD *)code; DWORD i;
    if (!b || n < 32 || h[0] != RXF_4CC('D', 'X', 'B', 'C') || h[6] > n || h[7] > 64) return NULL;
    for (i = 0; i < h[7]; i++) if (h[8 + i] + 8 <= n) { const DWORD *c = (const DWORD *)(b + h[8 + i]); if (c[0] == tag && h[8 + i] + 8 + c[1] <= n) { *len = c[1]; return c + 2; } }
    return NULL;
}
CHILD(sh, ID3D11VertexShader)
static const ID3D11VertexShaderVtbl V_SH = { CHILDV(sh) };
static HRESULT mkshader(GDEV *d, int ps, const void *code, SIZE_T n, GSH **out)
{
    GSH *s; DWORD len; const DWORD *a = chunk(code, n, RXF_4CC('A', 'o', 'n', '9'), &len); const BYTE *b = (const BYTE *)a; const WORD *w; HRESULT hr; int i, k; BYTE *m;
    if (out) *out = NULL;
    if (!a || len < 36) { rx_log("D3D11: a %s shader for feature level 10 or later: not there", (LPSTR)(ps ? "pixel" : "vertex")); return E_INVALIDARG; }
    if (!out) return S_FALSE;
    w = (const WORD *)(a + 4);                   /* pairs { number, place }: constants, whole numbers for loops, -, samplers, constants made at run time; the program lies at a[3] */
    if (a[3] + a[2] > len) return E_INVALIDARG;
    if ((s = (GSH *)g_new(sizeof *s, ps ? GK_PS : GK_VS, d, &V_SH)) == NULL) return E_OUTOFMEMORY;
    s->nmap = w[0]; s->nloop = w[2]; s->nsmp = w[6]; s->nrun = w[8];
    if (w[1] + w[0] * 12UL > len || w[3] + w[2] * 8UL > len || w[7] + w[6] * 4UL > len || w[9] + w[8] * 4UL > len || (m = (BYTE *)rx_alloc(w[0] * 12 + w[2] * 8 + w[6] * 4 + w[8] * 4 + 4)) == NULL) { g_rel(s); return E_INVALIDARG; }
    s->map = (GMAP *)m; s->loop = (GLOOP *)(m + w[0] * 12); s->smp = (GSMP *)((BYTE *)s->loop + w[2] * 8); s->run = (GRUN *)((BYTE *)s->smp + w[6] * 4);
    memcpy(s->map, b + w[1], w[0] * 12); memcpy(s->loop, b + w[3], w[2] * 8); memcpy(s->smp, b + w[7], w[6] * 4); memcpy(s->run, b + w[9], w[8] * 4);
    GLOCK(d); hr = rx_sh_new(d->r, ps, (const DWORD *)(b + a[3]), NULL, &s->sh); GUNLOCK(d);
    if (rx_tracing) { rx_log("D3D11: %s shader %lX, %lu bytes: %08lX", (LPSTR)(ps ? "pixel" : "vertex"), ((const DWORD *)(b + a[3]))[0], a[2], hr); for (i = 0; i < s->nmap; i++) rx_log("   buffer %d from %d, %d registers -> c%d", s->map[i].cb, s->map[i].from, s->map[i].n, s->map[i].to); for (k = 0; k < s->nsmp; k++) rx_log("   texture %d, sampler %d -> s%d", s->smp[k].res, s->smp[k].smp, s->smp[k].to); }
    if (hr != S_OK) { g_rel(s); return E_INVALIDARG; }
    *out = s;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE dv_CreateVS(ID3D11Device1 *T, const void *c, SIZE_T n, ID3D11ClassLinkage *l, ID3D11VertexShader **out) { (void)l; return mkshader(DV, 0, c, n, (GSH **)out); }
static HRESULT STDMETHODCALLTYPE dv_CreatePS(ID3D11Device1 *T, const void *c, SIZE_T n, ID3D11ClassLinkage *l, ID3D11PixelShader **out) { (void)l; return mkshader(DV, 1, c, n, (GSH **)out); }
static HRESULT noshader(const char *what, void **out) { if (out) *out = NULL; rx_once(what); return E_INVALIDARG; }
static HRESULT STDMETHODCALLTYPE dv_CreateGS(ID3D11Device1 *T, const void *c, SIZE_T n, ID3D11ClassLinkage *l, ID3D11GeometryShader **out) { (void)T; (void)c; (void)n; (void)l; return noshader("D3D11: geometry shaders", (void **)out); }
static HRESULT STDMETHODCALLTYPE dv_CreateGSSO(ID3D11Device1 *T, const void *c, SIZE_T n, const D3D11_SO_DECLARATION_ENTRY *e, UINT ne, const UINT *st, UINT ns, UINT ras, ID3D11ClassLinkage *l, ID3D11GeometryShader **out) { (void)T; (void)c; (void)n; (void)e; (void)ne; (void)st; (void)ns; (void)ras; (void)l; return noshader("D3D11: stream output", (void **)out); }
static HRESULT STDMETHODCALLTYPE dv_CreateHS(ID3D11Device1 *T, const void *c, SIZE_T n, ID3D11ClassLinkage *l, ID3D11HullShader **out) { (void)T; (void)c; (void)n; (void)l; return noshader("D3D11: hull shaders", (void **)out); }
static HRESULT STDMETHODCALLTYPE dv_CreateDS(ID3D11Device1 *T, const void *c, SIZE_T n, ID3D11ClassLinkage *l, ID3D11DomainShader **out) { (void)T; (void)c; (void)n; (void)l; return noshader("D3D11: domain shaders", (void **)out); }
static HRESULT STDMETHODCALLTYPE dv_CreateCS(ID3D11Device1 *T, const void *c, SIZE_T n, ID3D11ClassLinkage *l, ID3D11ComputeShader **out) { (void)T; (void)c; (void)n; (void)l; return noshader("D3D11: compute shaders", (void **)out); }
static HRESULT STDMETHODCALLTYPE dv_CreateCL(ID3D11Device1 *T, ID3D11ClassLinkage **out) { (void)T; return noshader("D3D11: class linkage", (void **)out); }

/* ---- what the vertices look like ------------------------------------------------------------------------------ */
CHILD(ly, ID3D11InputLayout)
static const ID3D11InputLayoutVtbl V_LY = { CHILDV(ly) };
static int decltype_(DXGI_FORMAT f, int *bytes)
{
    static const struct { short f; BYTE t, n; } m[] = { { DXGI_FORMAT_R32_FLOAT, D3DDECLTYPE_FLOAT1, 4 }, { DXGI_FORMAT_R32G32_FLOAT, D3DDECLTYPE_FLOAT2, 8 }, { DXGI_FORMAT_R32G32B32_FLOAT, D3DDECLTYPE_FLOAT3, 12 }, { DXGI_FORMAT_R32G32B32A32_FLOAT, D3DDECLTYPE_FLOAT4, 16 }, { DXGI_FORMAT_B8G8R8A8_UNORM, D3DDECLTYPE_D3DCOLOR, 4 },
        { DXGI_FORMAT_R8G8B8A8_UINT, D3DDECLTYPE_UBYTE4, 4 }, { DXGI_FORMAT_R16G16_SINT, D3DDECLTYPE_SHORT2, 4 }, { DXGI_FORMAT_R16G16B16A16_SINT, D3DDECLTYPE_SHORT4, 8 }, { DXGI_FORMAT_R8G8B8A8_UNORM, D3DDECLTYPE_UBYTE4N, 4 }, { DXGI_FORMAT_R16G16_SNORM, D3DDECLTYPE_SHORT2N, 4 }, { DXGI_FORMAT_R16G16B16A16_SNORM, D3DDECLTYPE_SHORT4N, 8 },
        { DXGI_FORMAT_R16G16_UNORM, D3DDECLTYPE_USHORT2N, 4 }, { DXGI_FORMAT_R16G16B16A16_UNORM, D3DDECLTYPE_USHORT4N, 8 }, { DXGI_FORMAT_R16G16_FLOAT, D3DDECLTYPE_FLOAT16_2, 4 }, { DXGI_FORMAT_R16G16B16A16_FLOAT, D3DDECLTYPE_FLOAT16_4, 8 } }; int i;
    for (i = 0; i < (int)(sizeof m / sizeof m[0]); i++) if (m[i].f == (int)f) { *bytes = m[i].n; return m[i].t; }
    return -1;
}
static HRESULT STDMETHODCALLTYPE dv_CreateLayout(ID3D11Device1 *T, const D3D11_INPUT_ELEMENT_DESC *e, UINT n, const void *code, SIZE_T cn, ID3D11InputLayout **out)
{
    D3DVERTEXELEMENT9 v[32]; UINT at[16], i, k; DWORD len; const DWORD *g = chunk(code, cn, RXF_4CC('I', 'S', 'G', 'N'), &len); GLAY *l; int by, t, m = 0; BYTE sl[32], st[32], in[32];
    if (out) *out = NULL; if ((!e && n) || !g || n > 32) return E_INVALIDARG;
    memset(at, 0, sizeof at); memset(v, 0, sizeof v); memset(sl, 0, sizeof sl); memset(st, 1, sizeof st); memset(in, 0, sizeof in);
    for (i = 0; i < n; i++) {
        UINT off = e[i].AlignedByteOffset; const DWORD *q;
        if (e[i].InputSlot >= 16) return E_INVALIDARG;
        if ((t = decltype_(e[i].Format, &by)) < 0) { rx_log("D3D11: vertices with format %d (feature level 10)", (int)e[i].Format); return E_INVALIDARG; }
        if (off == 0xFFFFFFFFUL) off = (at[e[i].InputSlot] + RX_MIN((UINT)by, 4) - 1) & ~(RX_MIN((UINT)by, 4) - 1);
        at[e[i].InputSlot] = off + by; in[e[i].InputSlot] = e[i].InputSlotClass == D3D11_INPUT_PER_INSTANCE_DATA; st[e[i].InputSlot] = (BYTE)RX_MAX(e[i].InstanceDataStepRate, 1);
        for (k = 0, q = g + 2; k < g[0]; k++, q += 6) if (q[1] == e[i].SemanticIndex && !lstrcmpiA((const char *)g + q[0], e[i].SemanticName)) break;     /* { name, index, system value, type, register, mask } */
        if (k == g[0]) continue;                 /* (the shader does not read it) */
        v[m].Stream = (WORD)e[i].InputSlot; v[m].Offset = (WORD)off; v[m].Type = (BYTE)t; v[m].Usage = D3DDECLUSAGE_TEXCOORD; v[m].UsageIndex = (BYTE)q[4]; m++;        /* (the shader's register n is its input "texcoord n") */
    }
    if (!out) return S_FALSE;
    if ((l = (GLAY *)g_new(sizeof *l, GK_LAYOUT, DV, &V_LY)) == NULL) return E_OUTOFMEMORY;
    l->n = m; memcpy(l->step, st, 32); memcpy(l->inst, in, 32); GLOCK(DV); l->decl = rx_decl(DV->r, v, m, 0, NULL); GUNLOCK(DV); if (!l->decl) { g_rel(l); return E_OUTOFMEMORY; }
    *out = (ID3D11InputLayout *)l;
    return S_OK;
}

/* ---- states: what the program wrote down ------------------------------------------------------------------------- */
#define SS ((GSTATE *)T)
CHILD(st, ID3D11BlendState1)
static void STDMETHODCALLTYPE st_BDesc(ID3D11BlendState1 *T, D3D11_BLEND_DESC *d) { int i; const D3D11_BLEND_DESC1 *b = &SS->d.b; d->AlphaToCoverageEnable = b->AlphaToCoverageEnable; d->IndependentBlendEnable = b->IndependentBlendEnable; for (i = 0; i < 8; i++) { d->RenderTarget[i].BlendEnable = b->RenderTarget[i].BlendEnable; memcpy(&d->RenderTarget[i].SrcBlend, &b->RenderTarget[i].SrcBlend, 24); d->RenderTarget[i].RenderTargetWriteMask = b->RenderTarget[i].RenderTargetWriteMask; } }
static void STDMETHODCALLTYPE st_BDesc1(ID3D11BlendState1 *T, D3D11_BLEND_DESC1 *d) { *d = SS->d.b; }
static void STDMETHODCALLTYPE st_ZDesc(ID3D11BlendState1 *T, D3D11_DEPTH_STENCIL_DESC *d) { *d = SS->d.z; }
static void STDMETHODCALLTYPE st_RDesc(ID3D11BlendState1 *T, D3D11_RASTERIZER_DESC *d) { memcpy(d, &SS->d.r, sizeof *d); }
static void STDMETHODCALLTYPE st_RDesc1(ID3D11BlendState1 *T, D3D11_RASTERIZER_DESC1 *d) { *d = SS->d.r; }
static void STDMETHODCALLTYPE st_SDesc(ID3D11BlendState1 *T, D3D11_SAMPLER_DESC *d) { *d = SS->d.s; }
static UINT STDMETHODCALLTYPE st_QSize(ID3D11BlendState1 *T) { switch (SS->d.q.Query) { case D3D11_QUERY_EVENT: case D3D11_QUERY_OCCLUSION_PREDICATE: return sizeof(BOOL); case D3D11_QUERY_TIMESTAMP_DISJOINT: return sizeof(D3D11_QUERY_DATA_TIMESTAMP_DISJOINT); default: return 8; } }
static void STDMETHODCALLTYPE st_QDesc(ID3D11BlendState1 *T, D3D11_QUERY_DESC *d) { *d = SS->d.q; }
static const void *const V_BL[] = { CHILDV(st), st_BDesc, st_BDesc1 }, *const V_ZS[] = { CHILDV(st), st_ZDesc }, *const V_RS[] = { CHILDV(st), st_RDesc, st_RDesc1 }, *const V_SS[] = { CHILDV(st), st_SDesc }, *const V_QU[] = { CHILDV(st), st_QSize, st_QDesc };
static HRESULT mkstate(GDEV *d, int kind, const void *vt, const void *q, DWORD n, void **out) { GSTATE *s; if (out) *out = NULL; if (!q) return E_INVALIDARG; if (!out) return S_FALSE; if ((s = (GSTATE *)g_new(sizeof *s, kind, d, vt)) == NULL) return E_OUTOFMEMORY; memcpy(&s->d, q, n); *out = s; return S_OK; }
static HRESULT STDMETHODCALLTYPE dv_CreateBlend(ID3D11Device1 *T, const D3D11_BLEND_DESC *q, ID3D11BlendState **out)
{
    D3D11_BLEND_DESC1 b; int i; if (!q) return E_INVALIDARG; memset(&b, 0, sizeof b); b.AlphaToCoverageEnable = q->AlphaToCoverageEnable; b.IndependentBlendEnable = q->IndependentBlendEnable;
    for (i = 0; i < 8; i++) { const D3D11_RENDER_TARGET_BLEND_DESC *s = &q->RenderTarget[q->IndependentBlendEnable ? i : 0]; b.RenderTarget[i].BlendEnable = s->BlendEnable; memcpy(&b.RenderTarget[i].SrcBlend, &s->SrcBlend, 24); b.RenderTarget[i].LogicOp = D3D11_LOGIC_OP_NOOP; b.RenderTarget[i].RenderTargetWriteMask = s->RenderTargetWriteMask; }
    return mkstate(DV, GK_BLEND, V_BL, &b, sizeof b, (void **)out);
}
static HRESULT STDMETHODCALLTYPE dv_CreateDepth(ID3D11Device1 *T, const D3D11_DEPTH_STENCIL_DESC *q, ID3D11DepthStencilState **out) { return mkstate(DV, GK_DEPTH, V_ZS, q, sizeof *q, (void **)out); }
static HRESULT STDMETHODCALLTYPE dv_CreateRast(ID3D11Device1 *T, const D3D11_RASTERIZER_DESC *q, ID3D11RasterizerState **out) { D3D11_RASTERIZER_DESC1 r; if (!q) return E_INVALIDARG; memset(&r, 0, sizeof r); memcpy(&r, q, sizeof *q); return mkstate(DV, GK_RAST, V_RS, &r, sizeof r, (void **)out); }
static HRESULT STDMETHODCALLTYPE dv_CreateSamp(ID3D11Device1 *T, const D3D11_SAMPLER_DESC *q, ID3D11SamplerState **out) { return mkstate(DV, GK_SAMP, V_SS, q, sizeof *q, (void **)out); }
static HRESULT STDMETHODCALLTYPE dv_CreateQuery(ID3D11Device1 *T, const D3D11_QUERY_DESC *q, ID3D11Query **out)
{
    if (!q) return E_INVALIDARG;
    switch (q->Query) { case D3D11_QUERY_EVENT: case D3D11_QUERY_OCCLUSION: case D3D11_QUERY_TIMESTAMP: case D3D11_QUERY_TIMESTAMP_DISJOINT: case D3D11_QUERY_OCCLUSION_PREDICATE: break; default: rx_once("D3D11: this kind of query"); if (out) *out = NULL; return E_NOTIMPL; }
    return mkstate(DV, GK_QUERY, V_QU, q, sizeof *q, (void **)out);
}
static HRESULT STDMETHODCALLTYPE dv_CreatePredicate(ID3D11Device1 *T, const D3D11_QUERY_DESC *q, ID3D11Predicate **out) { return dv_CreateQuery(T, q, (ID3D11Query **)out); }
static HRESULT STDMETHODCALLTYPE dv_CreateCounter(ID3D11Device1 *T, const D3D11_COUNTER_DESC *q, ID3D11Counter **out) { (void)T; (void)q; if (out) *out = NULL; return HR_UNSUP; }
static HRESULT STDMETHODCALLTYPE dv_CreateBlend1(ID3D11Device1 *T, const D3D11_BLEND_DESC1 *q, ID3D11BlendState1 **out) { return mkstate(DV, GK_BLEND, V_BL, q, sizeof *q, (void **)out); }
static HRESULT STDMETHODCALLTYPE dv_CreateRast1(ID3D11Device1 *T, const D3D11_RASTERIZER_DESC1 *q, ID3D11RasterizerState1 **out) { return mkstate(DV, GK_RAST, V_RS, q, sizeof *q, (void **)out); }

/* ---- the device: the rest ------------------------------------------------------------------------------------------- */
UNK(dv, ID3D11Device1)
static HRESULT STDMETHODCALLTYPE dv_CreateDef(ID3D11Device1 *T, UINT f, ID3D11DeviceContext **out) { (void)T; (void)f; if (out) *out = NULL; rx_once("D3D11: deferred contexts"); return HR_UNSUP; }
static HRESULT STDMETHODCALLTYPE dv_CreateDef1(ID3D11Device1 *T, UINT f, ID3D11DeviceContext1 **out) { return dv_CreateDef(T, f, (ID3D11DeviceContext **)out); }
static HRESULT STDMETHODCALLTYPE dv_OpenShared(ID3D11Device1 *T, HANDLE h, REFIID r, void **out) { (void)T; (void)h; (void)r; if (out) *out = NULL; rx_once("D3D11: resources shared between devices"); return E_INVALIDARG; }
static HRESULT STDMETHODCALLTYPE dv_OpenSharedN(ID3D11Device1 *T, LPCWSTR n, DWORD a, REFIID r, void **out) { (void)n; (void)a; return dv_OpenShared(T, NULL, r, out); }
static HRESULT STDMETHODCALLTYPE dv_FormatSupport(ID3D11Device1 *T, DXGI_FORMAT f, UINT *s)
{
    int k = frow(f), by; (void)T;
    if (!s) return E_INVALIDARG;
    *s = 0;
    if (k < 0) return E_FAIL;
    if (FT[k].kind & 1) *s |= D3D11_FORMAT_SUPPORT_TEXTURE1D | D3D11_FORMAT_SUPPORT_TEXTURE2D | D3D11_FORMAT_SUPPORT_TEXTURE3D | D3D11_FORMAT_SUPPORT_TEXTURECUBE | D3D11_FORMAT_SUPPORT_SHADER_LOAD | D3D11_FORMAT_SUPPORT_SHADER_SAMPLE | D3D11_FORMAT_SUPPORT_MIP | D3D11_FORMAT_SUPPORT_CPU_LOCKABLE;
    if (FT[k].kind & 2) *s |= D3D11_FORMAT_SUPPORT_RENDER_TARGET | D3D11_FORMAT_SUPPORT_BLENDABLE | D3D11_FORMAT_SUPPORT_MIP_AUTOGEN | (f == DXGI_FORMAT_B8G8R8A8_UNORM || f == DXGI_FORMAT_R8G8B8A8_UNORM ? D3D11_FORMAT_SUPPORT_DISPLAY : 0);
    if (FT[k].kind & 4) *s |= D3D11_FORMAT_SUPPORT_TEXTURE2D | D3D11_FORMAT_SUPPORT_DEPTH_STENCIL;
    if (decltype_(f, &by) >= 0) *s |= D3D11_FORMAT_SUPPORT_BUFFER | D3D11_FORMAT_SUPPORT_IA_VERTEX_BUFFER;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE dv_Multi(ID3D11Device1 *T, DXGI_FORMAT f, UINT c, UINT *n) { (void)T; if (!n) return E_INVALIDARG; *n = c == 1 && frow(f) >= 0 ? 1 : 0; return S_OK; }
static void STDMETHODCALLTYPE dv_CounterInfo(ID3D11Device1 *T, D3D11_COUNTER_INFO *i) { (void)T; memset(i, 0, sizeof *i); }
static HRESULT STDMETHODCALLTYPE dv_Counter(ID3D11Device1 *T, const D3D11_COUNTER_DESC *q, D3D11_COUNTER_TYPE *t, UINT *a, LPSTR n, UINT *nl, LPSTR u, UINT *ul, LPSTR d, UINT *dl) { (void)T; (void)q; (void)t; (void)a; (void)n; (void)nl; (void)u; (void)ul; (void)d; (void)dl; return HR_UNSUP; }
static HRESULT STDMETHODCALLTYPE dv_Feature(ID3D11Device1 *T, D3D11_FEATURE f, void *p, UINT n)
{
    DWORD *q = (DWORD *)p;
    if (!p) return E_INVALIDARG;
    if (f == D3D11_FEATURE_FORMAT_SUPPORT) { if (n != 8) return E_INVALIDARG; return dv_FormatSupport(T, (DXGI_FORMAT)q[0], &((UINT *)p)[1]); }
    if (f == D3D11_FEATURE_FORMAT_SUPPORT2) { if (n != 8) return E_INVALIDARG; q[1] = 0; return S_OK; }
    if (f > 30) return E_INVALIDARG;
    memset(p, 0, n);                             /* no doubles, no compute shaders, no sharing, no lists of commands made by the driver */
    if (f == D3D11_FEATURE_THREADING) q[0] = TRUE;       /* (what is made from several threads at once waits for each other) */
    if (f == D3D11_FEATURE_D3D9_OPTIONS && n >= 4) q[0] = TRUE;                        /* textures of any size may repeat */
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE dv_GPD(ID3D11Device1 *T, REFGUID g, UINT *n, void *v) { return g_priv_get((GOBJ *)T, g, n, v); }
static HRESULT STDMETHODCALLTYPE dv_SPD(ID3D11Device1 *T, REFGUID g, UINT n, const void *v) { return g_priv_set((GOBJ *)T, g, n, v, 0); }
static HRESULT STDMETHODCALLTYPE dv_SPI(ID3D11Device1 *T, REFGUID g, const IUnknown *v) { return g_priv_set((GOBJ *)T, g, sizeof v, &v, 1); }
static D3D_FEATURE_LEVEL STDMETHODCALLTYPE dv_Level(ID3D11Device1 *T) { return DV->level; }
static UINT STDMETHODCALLTYPE dv_Flags(ID3D11Device1 *T) { return DV->flags; }
static HRESULT STDMETHODCALLTYPE dv_Removed(ID3D11Device1 *T) { (void)T; return S_OK; }
static void STDMETHODCALLTYPE dv_Ctx(ID3D11Device1 *T, ID3D11DeviceContext **c) { *c = (ID3D11DeviceContext *)&DV->ctx; g_add(T); }
static void STDMETHODCALLTYPE dv_Ctx1(ID3D11Device1 *T, ID3D11DeviceContext1 **c) { *c = (ID3D11DeviceContext1 *)&DV->ctx; g_add(T); }
static HRESULT STDMETHODCALLTYPE dv_SetEx(ID3D11Device1 *T, UINT f) { DV->except = f; return S_OK; } static UINT STDMETHODCALLTYPE dv_GetEx(ID3D11Device1 *T) { return DV->except; }
static HRESULT STDMETHODCALLTYPE dv_CtxState(ID3D11Device1 *T, UINT f, const D3D_FEATURE_LEVEL *l, UINT n, UINT v, REFIID r, D3D_FEATURE_LEVEL *c, ID3DDeviceContextState **out) { (void)T; (void)f; (void)l; (void)n; (void)v; (void)r; (void)c; if (out) *out = NULL; rx_once("D3D11: states of the context kept apart"); return E_NOTIMPL; }
static const ID3D11Device1Vtbl V_DV = { dv_QI, dv_AddRef, dv_Release, dv_CreateBuffer, dv_CreateTexture1D, dv_CreateTexture2D, dv_CreateTexture3D, dv_CreateSRV, dv_CreateUAV, dv_CreateRTV, dv_CreateDSV, dv_CreateLayout, dv_CreateVS, dv_CreateGS, dv_CreateGSSO, dv_CreatePS, dv_CreateHS, dv_CreateDS, dv_CreateCS, dv_CreateCL,
    dv_CreateBlend, dv_CreateDepth, dv_CreateRast, dv_CreateSamp, dv_CreateQuery, dv_CreatePredicate, dv_CreateCounter, dv_CreateDef, dv_OpenShared, dv_FormatSupport, dv_Multi, dv_CounterInfo, dv_Counter, dv_Feature, dv_GPD, dv_SPD, dv_SPI, dv_Level, dv_Flags, dv_Removed, dv_Ctx, dv_SetEx, dv_GetEx, dv_Ctx1, dv_CreateDef1, dv_CreateBlend1, dv_CreateRast1, dv_CtxState, dv_OpenShared, dv_OpenSharedN };

/* ---- the context: drawing ----------------------------------------------------------------------------------------------- */
#undef DV
#define DV (((GOBJ *)T)->dev)
typedef ID3D11DeviceContext1 CTX;
UNK(cx, CTX)
static DWORD fbits(float f) { union { float f; DWORD d; } u; u.f = f; return u.d; }
static void consts(GDEV *d, const GSH *s, GBUF *const *cb, const UINT *first, float (*c)[4], int (*ci)[4], int nc)
{
    int i, k, j;
    for (i = 0; i < s->nmap; i++) {
        const GMAP *m = &s->map[i]; const GBUF *b = m->cb < GN_CB ? cb[m->cb] : NULL; const BYTE *p; DWORD at, have;
        for (k = 0; k < m->n && m->to + k < nc; k++) {
            float *o = c[m->to + k]; at = (m->from + k + (b ? first[m->cb] : 0)) * 16; have = b ? b->b->size : 0;
            if (at + 16 > have) { memset(o, 0, 16); continue; }
            p = b->b->p + at;
            if (!*(const DWORD *)m->conv) { memcpy(o, p, 16); continue; }
            for (j = 0; j < 4; j++) { DWORD v = ((const DWORD *)p)[j]; o[j] = m->conv[j] == 1 ? (float)(v >> 1) * 2.0f + (float)(v & 1) : m->conv[j] == 2 ? (float)(int)v : m->conv[j] == 3 ? (v ? 1.0f : 0.0f) : *(const float *)&((const DWORD *)p)[j]; }
        }
    }
    for (i = 0; i < s->nloop; i++) {             /* i#: how often, from, step */
        const GLOOP *l = &s->loop[i]; const GBUF *b = l->cb < GN_CB ? cb[l->cb] : NULL; DWORD at = b ? (l->reg + first[l->cb]) * 16 + l->comp * 4 : 0; int *o = ci[l->to & 15];
        o[0] = b && at + 4 <= b->b->size ? *(const int *)(b->b->p + at) : 0; o[1] = 0; o[2] = 1; o[3] = 0; if (o[0] > 255) o[0] = 255; if (o[0] < 0) o[0] = 0;
    }
    for (i = 0; i < s->nrun; i++) if (s->run[i].to < nc) {
        float *o = c[s->run[i].to]; memset(o, 0, 16);
        if (!s->run[i].what && !s->sh->ps) { o[0] = d->vp[0].Width > 0 ? -1.0f / d->vp[0].Width : 0; o[1] = d->vp[0].Height > 0 ? 1.0f / d->vp[0].Height : 0; }
        else rx_once("D3D11: a constant of the shader that is made at run time and not known");
    }
}
static void samplers(GDEV *d, const GSH *s, GVIEW *const *sr, GSTATE *const *ss, int base)
{
    RXDEV *r = d->r; int i;
    for (i = 0; i < s->nsmp; i++) {
        const GSMP *m = &s->smp[i]; const GVIEW *v = m->res < GN_SR ? sr[m->res] : NULL; const GSTATE *q = m->smp < GN_SS ? ss[m->smp] : NULL; DWORD n = (DWORD)(base + m->to);
        rx_tex(r, n, v ? v->t : NULL); if (!v) continue;
        if (q) {
            const D3D11_SAMPLER_DESC *p = &q->d.s; const int f = (int)p->Filter; float lo = p->MinLOD > 0 ? p->MinLOD : 0;
            rx_smp(r, n, D3DSAMP_ADDRESSU, p->AddressU); rx_smp(r, n, D3DSAMP_ADDRESSV, p->AddressV); rx_smp(r, n, D3DSAMP_ADDRESSW, p->AddressW);
            rx_smp(r, n, D3DSAMP_MINFILTER, f & 0x40 || f & 0x10 ? 2 : 1); rx_smp(r, n, D3DSAMP_MAGFILTER, f & 0x40 || f & 4 ? 2 : 1); rx_smp(r, n, D3DSAMP_MIPFILTER, v->nlev < 2 || p->MaxLOD <= 0 ? 0 : f & 1 || f & 0x40 ? 2 : 1);
            rx_smp(r, n, D3DSAMP_MIPMAPLODBIAS, fbits(p->MipLODBias)); rx_smp(r, n, D3DSAMP_MAXMIPLEVEL, v->level + (DWORD)lo);
            rx_smp(r, n, D3DSAMP_BORDERCOLOR, (DWORD)rx_f2i(RX_MIN(RX_MAX(p->BorderColor[3], 0), 1) * 255.0f) << 24 | (DWORD)rx_f2i(RX_MIN(RX_MAX(p->BorderColor[0], 0), 1) * 255.0f) << 16 | (DWORD)rx_f2i(RX_MIN(RX_MAX(p->BorderColor[1], 0), 1) * 255.0f) << 8 | (DWORD)rx_f2i(RX_MIN(RX_MAX(p->BorderColor[2], 0), 1) * 255.0f));
        } else { rx_smp(r, n, D3DSAMP_ADDRESSU, 3); rx_smp(r, n, D3DSAMP_ADDRESSV, 3); rx_smp(r, n, D3DSAMP_ADDRESSW, 3); rx_smp(r, n, D3DSAMP_MINFILTER, 2); rx_smp(r, n, D3DSAMP_MAGFILTER, 2); rx_smp(r, n, D3DSAMP_MIPFILTER, v->nlev > 1 ? 2 : 0); rx_smp(r, n, D3DSAMP_MAXMIPLEVEL, v->level); }
        rx_smp(r, n, D3DSAMP_SRGBTEXTURE, v->srgb);
    }
}
static int apply(GDEV *d)                        /* what is set, for the rasteriser; 0: nothing can be drawn */
{
    RXDEV *r = d->r; int i; const D3D11_VIEWPORT *v = &d->vp[0]; D3DVIEWPORT9 *p = &r->s.vp; RXSURF *first = d->rt[0] ? d->rt[0]->s : NULL;
    if (!d->vs || !d->lay || !d->nvp) return 0;
    rx_bind(&r->s.vs, &d->vs->sh->o); rx_bind(&r->s.ps, d->ps ? &d->ps->sh->o : NULL); rx_bind((RXOBJ **)&r->s.decl, &d->lay->decl->o);
    if (!first) { if (!d->ds) return 0; if (!d->none || d->none->l->w < d->ds->s->l->w || d->none->l->h < d->ds->s->l->h) { if (d->none) rx_release(d->none); d->none = rx_surf(r, RXF_X8R8G8B8, (UINT)d->ds->s->l->w, (UINT)d->ds->s->l->h, D3DUSAGE_RENDERTARGET, D3DPOOL_DEFAULT, 0, NULL); } first = d->none; if (!first) return 0; }      /* depth only */
    rx_bind((RXOBJ **)&r->rt, &first->o); for (i = 0; i < 3; i++) rx_bind((RXOBJ **)&r->rtx[i], d->rt[i + 1] ? &d->rt[i + 1]->s->o : NULL); rx_bind((RXOBJ **)&r->ds, d->ds ? &d->ds->s->o : NULL);
    p->X = (DWORD)RX_MAX(rx_f2i(v->TopLeftX), 0); p->Y = (DWORD)RX_MAX(rx_f2i(v->TopLeftY), 0); p->Width = (DWORD)RX_MAX(rx_f2i(v->Width), 1); p->Height = (DWORD)RX_MAX(rx_f2i(v->Height), 1); p->MinZ = v->MinDepth; p->MaxZ = v->MaxDepth;
    for (i = 0; i < 16; i++) {
        GBUF *b = d->vb[i]; rx_bind((RXOBJ **)&r->s.str[i].b, b ? &b->b->o : NULL); r->s.str[i].off = d->voff[i]; r->s.str[i].stride = d->vstr[i]; r->s.str[i].freq = 1;
    }
    consts(d, d->vs, d->vcb, d->vf, r->s.vc, r->s.vi, 256); samplers(d, d->vs, d->vsr, d->vss, 17); if (d->ps) { consts(d, d->ps, d->pcb, d->pf, r->s.pc, r->s.pi, 224); samplers(d, d->ps, d->psr, d->pss, 0); }
    {   /* blending */
        const D3D11_BLEND_DESC1 *b = d->blend ? &d->blend->d.b : NULL; const D3D11_RENDER_TARGET_BLEND_DESC1 *q = b ? &b->RenderTarget[0] : NULL; DWORD k = 0;
        rx_rs(r, D3DRS_ALPHABLENDENABLE, q && q->BlendEnable); rx_rs(r, D3DRS_ALPHATESTENABLE, 0); rx_rs(r, D3DRS_FOGENABLE, 0); rx_rs(r, D3DRS_LIGHTING, 0); rx_rs(r, D3DRS_CLIPPLANEENABLE, 0);
        if (q && q->BlendEnable) { rx_rs(r, D3DRS_SRCBLEND, q->SrcBlend); rx_rs(r, D3DRS_DESTBLEND, q->DestBlend); rx_rs(r, D3DRS_BLENDOP, q->BlendOp); rx_rs(r, D3DRS_SEPARATEALPHABLENDENABLE, 1); rx_rs(r, D3DRS_SRCBLENDALPHA, q->SrcBlendAlpha); rx_rs(r, D3DRS_DESTBLENDALPHA, q->DestBlendAlpha); rx_rs(r, D3DRS_BLENDOPALPHA, q->BlendOpAlpha); }
        for (i = 0; i < 4; i++) k |= (DWORD)rx_f2i(RX_MIN(RX_MAX(d->bf[i], 0), 1) * 255.0f) << (i == 3 ? 24 : 16 - 8 * i);
        rx_rs(r, D3DRS_BLENDFACTOR, k); rx_rs(r, D3DRS_COLORWRITEENABLE, !d->rt[0] || !d->ps ? 0 : q ? q->RenderTargetWriteMask : 15); for (i = 1; i < 4; i++) rx_rs(r, (DWORD)(190 + i - 1), b ? b->RenderTarget[b->IndependentBlendEnable ? i : 0].RenderTargetWriteMask : 15);
        rx_rs(r, D3DRS_SRGBWRITEENABLE, d->rt[0] && d->rt[0]->srgb);
    }
    {   /* depth and stencil */
        const D3D11_DEPTH_STENCIL_DESC *z = d->depth ? &d->depth->d.z : NULL; const D3D11_DEPTH_STENCILOP_DESC *f, *b; int ccw = d->rast && d->rast->d.r.FrontCounterClockwise;
        rx_rs(r, D3DRS_ZENABLE, d->ds && (!z || z->DepthEnable)); rx_rs(r, D3DRS_ZWRITEENABLE, !z || z->DepthWriteMask == D3D11_DEPTH_WRITE_MASK_ALL); rx_rs(r, D3DRS_ZFUNC, z ? z->DepthFunc : D3D11_COMPARISON_LESS); rx_rs(r, D3DRS_STENCILENABLE, z && z->StencilEnable);
        if (z && z->StencilEnable) {
            f = ccw ? &z->BackFace : &z->FrontFace; b = ccw ? &z->FrontFace : &z->BackFace;         /* f: faces that go round clockwise */
            rx_rs(r, D3DRS_TWOSIDEDSTENCILMODE, 1); rx_rs(r, D3DRS_STENCILREF, d->sref); rx_rs(r, D3DRS_STENCILMASK, z->StencilReadMask); rx_rs(r, D3DRS_STENCILWRITEMASK, z->StencilWriteMask);
            rx_rs(r, D3DRS_STENCILFAIL, f->StencilFailOp); rx_rs(r, D3DRS_STENCILZFAIL, f->StencilDepthFailOp); rx_rs(r, D3DRS_STENCILPASS, f->StencilPassOp); rx_rs(r, D3DRS_STENCILFUNC, f->StencilFunc);
            rx_rs(r, D3DRS_CCW_STENCILFAIL, b->StencilFailOp); rx_rs(r, D3DRS_CCW_STENCILZFAIL, b->StencilDepthFailOp); rx_rs(r, D3DRS_CCW_STENCILPASS, b->StencilPassOp); rx_rs(r, D3DRS_CCW_STENCILFUNC, b->StencilFunc);
        }
    }
    {   /* the rasteriser's own */
        const D3D11_RASTERIZER_DESC1 *q = d->rast ? &d->rast->d.r : NULL; int c = q ? (int)q->CullMode : D3D11_CULL_BACK, ccw = q && q->FrontCounterClockwise;
        rx_rs(r, D3DRS_CULLMODE, c == D3D11_CULL_NONE ? 1 : (c == D3D11_CULL_BACK) != ccw ? 3 : 2); rx_rs(r, D3DRS_FILLMODE, q && q->FillMode == D3D11_FILL_WIREFRAME ? 2 : 3); rx_rs(r, D3DRS_SHADEMODE, 2);
        rx_rs(r, D3DRS_DEPTHBIAS, fbits(q ? (float)q->DepthBias / 16777216.0f : 0)); rx_rs(r, D3DRS_SLOPESCALEDEPTHBIAS, fbits(q ? q->SlopeScaledDepthBias : 0));
        rx_rs(r, D3DRS_SCISSORTESTENABLE, q && q->ScissorEnable && d->nsc); if (d->nsc) SetRect(&r->s.sc, d->sc[0].left, d->sc[0].top, d->sc[0].right, d->sc[0].bottom);
    }
    r->dirty = 1;
    return 1;
}
static int prims(D3D11_PRIMITIVE_TOPOLOGY t, UINT n, int *prim)
{
    switch (t) { case D3D11_PRIMITIVE_TOPOLOGY_POINTLIST: *prim = 1; return (int)n; case D3D11_PRIMITIVE_TOPOLOGY_LINELIST: *prim = 2; return (int)(n / 2); case D3D11_PRIMITIVE_TOPOLOGY_LINESTRIP: *prim = 3; return n > 1 ? (int)n - 1 : 0;
    case D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST: *prim = 4; return (int)(n / 3); case D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP: *prim = 5; return n > 2 ? (int)n - 2 : 0; default: rx_once("D3D11: this primitive topology"); return 0; }
}
static void draw(GDEV *d, UINT n, UINT start, int basev, int indexed, UINT inst, UINT i0)
{
    int prim, c, k, i; UINT q; HRESULT hr = S_OK;
    GLOCK(d); c = prims(d->top, n, &prim);
    if (c > 0 && (!indexed || d->ib) && (k = apply(d)) == 1) {
        RXDEV *r = d->r; int isz = d->ibf == DXGI_FORMAT_R32_UINT ? 4 : 2;
        if (indexed) { rx_bind((RXOBJ **)&r->s.ib, &d->ib->b->o); d->ib->b->fmt = isz == 4 ? D3DFMT_INDEX32 : D3DFMT_INDEX16; start += d->iboff / isz; }
        for (q = 0; q < inst && hr == S_OK; q++) {
            for (i = 0; i < 16; i++) if (d->lay->inst[i] && d->vb[i]) { r->s.str[i].off = d->voff[i] + (i0 + q / d->lay->step[i]) * d->vstr[i]; r->s.str[i].stride = 0; }          /* the same for all vertices of an instance */
            hr = rx_drawcall(r, prim, (UINT)c, start, basev, indexed, NULL, 0, NULL, 0);
        }
        if (hr != S_OK) rx_log("D3D11: a drawing call was refused (%08lX)", hr);
    }
    GUNLOCK(d);
}
static void STDMETHODCALLTYPE cx_DrawIndexed(CTX *T, UINT n, UINT s, INT b) { draw(DV, n, s, b, 1, 1, 0); }
static void STDMETHODCALLTYPE cx_Draw(CTX *T, UINT n, UINT s) { draw(DV, n, s, 0, 0, 1, 0); }
static void STDMETHODCALLTYPE cx_DrawII(CTX *T, UINT n, UINT c, UINT s, INT b, UINT i) { draw(DV, n, s, b, 1, c, i); }
static void STDMETHODCALLTYPE cx_DrawI(CTX *T, UINT n, UINT c, UINT s, UINT i) { draw(DV, n, s, 0, 0, c, i); }

/* ---- setting and asking ----------------------------------------------------------------------------------------------------- */
static void setv(GDEV *d, void *arr, UINT max, UINT at, UINT n, const void *const *p) { UINT i; GLOCK(d); for (i = 0; i < n && at + i < max; i++) g_bind((void **)arr + at + i, p ? (void *)p[i] : NULL); GUNLOCK(d); }
static void getv(GDEV *d, void *arr, UINT max, UINT at, UINT n, void **p) { UINT i; if (!p) return; GLOCK(d); for (i = 0; i < n; i++) { p[i] = at + i < max ? ((void **)arr)[at + i] : NULL; if (p[i]) g_add(p[i]); } GUNLOCK(d); }
#define SETV(N, IF, F, MAX) static void STDMETHODCALLTYPE N(CTX *T, UINT a, UINT n, IF *const *p) { setv(DV, DV->F, MAX, a, n, (const void *const *)p); }
#define GETV(N, IF, F, MAX) static void STDMETHODCALLTYPE N(CTX *T, UINT a, UINT n, IF **p) { getv(DV, DV->F, MAX, a, n, (void **)p); }
#define NOSET(N, IF) static void STDMETHODCALLTYPE N(CTX *T, UINT a, UINT n, IF *const *p) { (void)T; (void)a; (void)n; (void)p; }
#define NOGET(N, IF) static void STDMETHODCALLTYPE N(CTX *T, UINT a, UINT n, IF **p) { (void)T; (void)a; if (p) memset(p, 0, n * sizeof *p); }
#define NOSH(N, G, IF) static void STDMETHODCALLTYPE N(CTX *T, IF *s, ID3D11ClassInstance *const *c, UINT n) { (void)T; (void)s; (void)c; (void)n; } static void STDMETHODCALLTYPE G(CTX *T, IF **s, ID3D11ClassInstance **c, UINT *n) { (void)T; (void)c; if (s) *s = NULL; if (n) *n = 0; }
static void cbs(GDEV *d, GBUF **a, UINT *f, UINT *c, UINT at, UINT n, ID3D11Buffer *const *p, const UINT *first, const UINT *num) { UINT i; GLOCK(d); for (i = 0; i < n && at + i < GN_CB; i++) { g_bind(&a[at + i], p ? (void *)p[i] : NULL); f[at + i] = first ? first[i] : 0; c[at + i] = num ? num[i] : 4096; } GUNLOCK(d); }
static void STDMETHODCALLTYPE cx_VSCB(CTX *T, UINT a, UINT n, ID3D11Buffer *const *p) { cbs(DV, DV->vcb, DV->vf, DV->vn, a, n, p, NULL, NULL); } static void STDMETHODCALLTYPE cx_PSCB(CTX *T, UINT a, UINT n, ID3D11Buffer *const *p) { cbs(DV, DV->pcb, DV->pf, DV->pn, a, n, p, NULL, NULL); }
static void STDMETHODCALLTYPE cx_VSCB1(CTX *T, UINT a, UINT n, ID3D11Buffer *const *p, const UINT *f, const UINT *c) { cbs(DV, DV->vcb, DV->vf, DV->vn, a, n, p, f, c); } static void STDMETHODCALLTYPE cx_PSCB1(CTX *T, UINT a, UINT n, ID3D11Buffer *const *p, const UINT *f, const UINT *c) { cbs(DV, DV->pcb, DV->pf, DV->pn, a, n, p, f, c); }
GETV(cx_VSGCB, ID3D11Buffer, vcb, GN_CB) GETV(cx_PSGCB, ID3D11Buffer, pcb, GN_CB)
static void STDMETHODCALLTYPE cx_VSGCB1(CTX *T, UINT a, UINT n, ID3D11Buffer **p, UINT *f, UINT *c) { UINT i; cx_VSGCB(T, a, n, p); for (i = 0; i < n && a + i < GN_CB; i++) { if (f) f[i] = DV->vf[a + i]; if (c) c[i] = DV->vn[a + i]; } } static void STDMETHODCALLTYPE cx_PSGCB1(CTX *T, UINT a, UINT n, ID3D11Buffer **p, UINT *f, UINT *c) { UINT i; cx_PSGCB(T, a, n, p); for (i = 0; i < n && a + i < GN_CB; i++) { if (f) f[i] = DV->pf[a + i]; if (c) c[i] = DV->pn[a + i]; } }
SETV(cx_PSSR, ID3D11ShaderResourceView, psr, GN_SR) SETV(cx_VSSR, ID3D11ShaderResourceView, vsr, GN_SR) SETV(cx_PSSS, ID3D11SamplerState, pss, GN_SS) SETV(cx_VSSS, ID3D11SamplerState, vss, GN_SS) GETV(cx_PSGSR, ID3D11ShaderResourceView, psr, GN_SR) GETV(cx_VSGSR, ID3D11ShaderResourceView, vsr, GN_SR) GETV(cx_PSGSS, ID3D11SamplerState, pss, GN_SS) GETV(cx_VSGSS, ID3D11SamplerState, vss, GN_SS)
static void STDMETHODCALLTYPE cx_PSS(CTX *T, ID3D11PixelShader *s, ID3D11ClassInstance *const *c, UINT n) { (void)c; (void)n; setv(DV, &DV->ps, 1, 0, 1, (const void *const *)&s); } static void STDMETHODCALLTYPE cx_VSS(CTX *T, ID3D11VertexShader *s, ID3D11ClassInstance *const *c, UINT n) { (void)c; (void)n; setv(DV, &DV->vs, 1, 0, 1, (const void *const *)&s); }
static void STDMETHODCALLTYPE cx_PSGS(CTX *T, ID3D11PixelShader **s, ID3D11ClassInstance **c, UINT *n) { (void)c; if (n) *n = 0; getv(DV, &DV->ps, 1, 0, 1, (void **)s); } static void STDMETHODCALLTYPE cx_VSGS(CTX *T, ID3D11VertexShader **s, ID3D11ClassInstance **c, UINT *n) { (void)c; if (n) *n = 0; getv(DV, &DV->vs, 1, 0, 1, (void **)s); }
static void STDMETHODCALLTYPE cx_IALay(CTX *T, ID3D11InputLayout *l) { setv(DV, &DV->lay, 1, 0, 1, (const void *const *)&l); } static void STDMETHODCALLTYPE cx_IAGLay(CTX *T, ID3D11InputLayout **l) { getv(DV, &DV->lay, 1, 0, 1, (void **)l); }
static void STDMETHODCALLTYPE cx_IAVB(CTX *T, UINT a, UINT n, ID3D11Buffer *const *p, const UINT *s, const UINT *o) { UINT i; setv(DV, DV->vb, 16, a, n, (const void *const *)p); for (i = 0; i < n && a + i < 16; i++) { DV->vstr[a + i] = s ? s[i] : 0; DV->voff[a + i] = o ? o[i] : 0; } }
static void STDMETHODCALLTYPE cx_IAGVB(CTX *T, UINT a, UINT n, ID3D11Buffer **p, UINT *s, UINT *o) { UINT i; getv(DV, DV->vb, 16, a, n, (void **)p); for (i = 0; i < n && a + i < 16; i++) { if (s) s[i] = DV->vstr[a + i]; if (o) o[i] = DV->voff[a + i]; } }
static void STDMETHODCALLTYPE cx_IAIB(CTX *T, ID3D11Buffer *b, DXGI_FORMAT f, UINT o) { setv(DV, &DV->ib, 1, 0, 1, (const void *const *)&b); DV->ibf = f; DV->iboff = o; } static void STDMETHODCALLTYPE cx_IAGIB(CTX *T, ID3D11Buffer **b, DXGI_FORMAT *f, UINT *o) { getv(DV, &DV->ib, 1, 0, 1, (void **)b); if (f) *f = DV->ibf; if (o) *o = DV->iboff; }
static void STDMETHODCALLTYPE cx_IATop(CTX *T, D3D11_PRIMITIVE_TOPOLOGY t) { DV->top = t; } static void STDMETHODCALLTYPE cx_IAGTop(CTX *T, D3D11_PRIMITIVE_TOPOLOGY *t) { *t = DV->top; }
static void STDMETHODCALLTYPE cx_OMRT(CTX *T, UINT n, ID3D11RenderTargetView *const *p, ID3D11DepthStencilView *z) { UINT i; GDEV *d = DV; GLOCK(d); for (i = 0; i < 8; i++) g_bind(&d->rt[i], i < n && p ? (void *)p[i] : NULL); g_bind(&d->ds, z); d->nrt = n; GUNLOCK(d); }
static void STDMETHODCALLTYPE cx_OMRTU(CTX *T, UINT n, ID3D11RenderTargetView *const *p, ID3D11DepthStencilView *z, UINT u, UINT nu, ID3D11UnorderedAccessView *const *pu, const UINT *c) { (void)u; (void)nu; (void)pu; (void)c; if (n != 0xFFFFFFFFUL) cx_OMRT(T, n, p, z); }
static void STDMETHODCALLTYPE cx_OMGRT(CTX *T, UINT n, ID3D11RenderTargetView **p, ID3D11DepthStencilView **z) { getv(DV, DV->rt, 8, 0, n, (void **)p); getv(DV, &DV->ds, 1, 0, 1, (void **)z); }
static void STDMETHODCALLTYPE cx_OMGRTU(CTX *T, UINT n, ID3D11RenderTargetView **p, ID3D11DepthStencilView **z, UINT u, UINT nu, ID3D11UnorderedAccessView **pu) { (void)u; cx_OMGRT(T, n, p, z); if (pu) memset(pu, 0, nu * sizeof *pu); }
static void STDMETHODCALLTYPE cx_OMB(CTX *T, ID3D11BlendState *b, const FLOAT f[4], UINT m) { int i; setv(DV, &DV->blend, 1, 0, 1, (const void *const *)&b); for (i = 0; i < 4; i++) DV->bf[i] = f ? f[i] : 1.0f; DV->smask = m; } static void STDMETHODCALLTYPE cx_OMGB(CTX *T, ID3D11BlendState **b, FLOAT f[4], UINT *m) { getv(DV, &DV->blend, 1, 0, 1, (void **)b); if (f) memcpy(f, DV->bf, 16); if (m) *m = DV->smask; }
static void STDMETHODCALLTYPE cx_OMD(CTX *T, ID3D11DepthStencilState *b, UINT r) { setv(DV, &DV->depth, 1, 0, 1, (const void *const *)&b); DV->sref = r; } static void STDMETHODCALLTYPE cx_OMGD(CTX *T, ID3D11DepthStencilState **b, UINT *r) { getv(DV, &DV->depth, 1, 0, 1, (void **)b); if (r) *r = DV->sref; }
static void STDMETHODCALLTYPE cx_RSS(CTX *T, ID3D11RasterizerState *b) { setv(DV, &DV->rast, 1, 0, 1, (const void *const *)&b); } static void STDMETHODCALLTYPE cx_RSGS(CTX *T, ID3D11RasterizerState **b) { getv(DV, &DV->rast, 1, 0, 1, (void **)b); }
static void STDMETHODCALLTYPE cx_RSV(CTX *T, UINT n, const D3D11_VIEWPORT *v) { if (n > 16) return; DV->nvp = n; if (n) memcpy(DV->vp, v, n * sizeof *v); } static void STDMETHODCALLTYPE cx_RSGV(CTX *T, UINT *n, D3D11_VIEWPORT *v) { UINT k = DV->nvp; if (v) { if (*n < k) k = *n; memcpy(v, DV->vp, k * sizeof *v); if (*n > k) memset(v + k, 0, (*n - k) * sizeof *v); } *n = DV->nvp; }
static void STDMETHODCALLTYPE cx_RSC(CTX *T, UINT n, const D3D11_RECT *v) { if (n > 16) return; DV->nsc = n; if (n) memcpy(DV->sc, v, n * sizeof *v); } static void STDMETHODCALLTYPE cx_RSGC(CTX *T, UINT *n, D3D11_RECT *v) { UINT k = DV->nsc; if (v) { if (*n < k) k = *n; memcpy(v, DV->sc, k * sizeof *v); if (*n > k) memset(v + k, 0, (*n - k) * sizeof *v); } *n = DV->nsc; }
NOSET(cx_nCB, ID3D11Buffer) NOSET(cx_nSR, ID3D11ShaderResourceView) NOSET(cx_nSS, ID3D11SamplerState) NOGET(cx_nGCB, ID3D11Buffer) NOGET(cx_nGSR, ID3D11ShaderResourceView) NOGET(cx_nGSS, ID3D11SamplerState) NOGET(cx_nGUA, ID3D11UnorderedAccessView)
NOSH(cx_GSS, cx_GSGS, ID3D11GeometryShader) NOSH(cx_HSS, cx_HSGS, ID3D11HullShader) NOSH(cx_DSS, cx_DSGS, ID3D11DomainShader) NOSH(cx_CSS, cx_CSGS, ID3D11ComputeShader)
static void STDMETHODCALLTYPE cx_nCB1(CTX *T, UINT a, UINT n, ID3D11Buffer *const *p, const UINT *f, const UINT *c) { (void)T; (void)a; (void)n; (void)p; (void)f; (void)c; } static void STDMETHODCALLTYPE cx_nGCB1(CTX *T, UINT a, UINT n, ID3D11Buffer **p, UINT *f, UINT *c) { (void)T; (void)a; (void)f; (void)c; if (p) memset(p, 0, n * sizeof *p); }
static void STDMETHODCALLTYPE cx_CSUA(CTX *T, UINT a, UINT n, ID3D11UnorderedAccessView *const *p, const UINT *c) { (void)T; (void)a; (void)n; (void)p; (void)c; }
static void STDMETHODCALLTYPE cx_SO(CTX *T, UINT n, ID3D11Buffer *const *p, const UINT *o) { (void)T; (void)n; (void)p; (void)o; } static void STDMETHODCALLTYPE cx_SOG(CTX *T, UINT n, ID3D11Buffer **p) { (void)T; if (p) memset(p, 0, n * sizeof *p); }
static void STDMETHODCALLTYPE cx_DrawAuto(CTX *T) { (void)T; rx_once("D3D11: DrawAuto"); } static void STDMETHODCALLTYPE cx_Ind(CTX *T, ID3D11Buffer *b, UINT o) { (void)T; (void)b; (void)o; rx_once("D3D11: drawing calls whose numbers lie in a buffer (feature level 11)"); } static void STDMETHODCALLTYPE cx_Disp(CTX *T, UINT x, UINT y, UINT z) { (void)T; (void)x; (void)y; (void)z; rx_once("D3D11: compute shaders"); }

/* ---- questions ------------------------------------------------------------------------------------------------------------------- */
static ULONGLONG clock_(LARGE_INTEGER *f) { LARGE_INTEGER c; if (f) QueryPerformanceFrequency(f); QueryPerformanceCounter(&c); return (ULONGLONG)c.QuadPart; }
static void STDMETHODCALLTYPE cx_Begin(CTX *T, ID3D11Asynchronous *a) { GSTATE *q = (GSTATE *)a; if (!q) return; GLOCK(DV); if ((q->d.q.Query == D3D11_QUERY_OCCLUSION || q->d.q.Query == D3D11_QUERY_OCCLUSION_PREDICATE) && !q->open) { q->open = 1; rx_counting++; q->from = rx_drawn; } q->done = 0; GUNLOCK(DV); }
static void STDMETHODCALLTYPE cx_End(CTX *T, ID3D11Asynchronous *a) { GSTATE *q = (GSTATE *)a; if (!q) return; GLOCK(DV); if (q->open) { q->open = 0; rx_counting--; q->n = rx_drawn - q->from; } if (q->d.q.Query == D3D11_QUERY_TIMESTAMP) q->t = clock_(NULL); q->done = 1; GUNLOCK(DV); }
static HRESULT STDMETHODCALLTYPE cx_GetData(CTX *T, ID3D11Asynchronous *a, void *p, UINT n, UINT f)
{
    GSTATE *q = (GSTATE *)a; (void)T; (void)f;
    if (!q) return E_INVALIDARG;
    if (!q->done) return HR_CALL;
    if (!p) return S_OK;
    if (n != st_QSize((ID3D11BlendState1 *)q)) return E_INVALIDARG;
    switch (q->d.q.Query) { case D3D11_QUERY_EVENT: *(BOOL *)p = TRUE; break; case D3D11_QUERY_OCCLUSION_PREDICATE: *(BOOL *)p = q->n != 0; break; case D3D11_QUERY_OCCLUSION: *(ULONGLONG *)p = q->n; break; case D3D11_QUERY_TIMESTAMP: *(ULONGLONG *)p = q->t; break;
    case D3D11_QUERY_TIMESTAMP_DISJOINT: { LARGE_INTEGER c; clock_(&c); ((D3D11_QUERY_DATA_TIMESTAMP_DISJOINT *)p)->Frequency = (UINT64)c.QuadPart; ((D3D11_QUERY_DATA_TIMESTAMP_DISJOINT *)p)->Disjoint = FALSE; break; } default: return E_INVALIDARG; }
    return S_OK;
}
static void STDMETHODCALLTYPE cx_Pred(CTX *T, ID3D11Predicate *p, WINBOOL v) { (void)T; (void)v; if (p) rx_once("D3D11: drawing that depends on a predicate (it is always done)"); } static void STDMETHODCALLTYPE cx_GPred(CTX *T, ID3D11Predicate **p, WINBOOL *v) { (void)T; if (p) *p = NULL; if (v) *v = FALSE; }

/* ---- contents ----------------------------------------------------------------------------------------------------------------------- */
static HRESULT STDMETHODCALLTYPE cx_Map(CTX *T, ID3D11Resource *res, UINT sub, D3D11_MAP how, UINT fl, D3D11_MAPPED_SUBRESOURCE *m)
{
    GOBJ *o = (GOBJ *)res; (void)fl;
    if (m) memset(m, 0, sizeof *m);
    if (!o || !m) return E_INVALIDARG;
    if (o->kind == GK_BUF) { GBUF *b = (GBUF *)o; if (sub || (b->d.Usage != D3D11_USAGE_DYNAMIC && b->d.Usage != D3D11_USAGE_STAGING)) return E_INVALIDARG; m->pData = b->b->p; m->RowPitch = m->DepthPitch = b->d.ByteWidth; return S_OK; }
    if (o->kind == GK_TEX) {
        GTEX *t = (GTEX *)o; RXLEV *v = g_level(t, sub, NULL); UINT deep;
        if (!v || (t->use != D3D11_USAGE_DYNAMIC && t->use != D3D11_USAGE_STAGING)) return E_INVALIDARG;
        if (rx_isdepth(v->fmt)) { rx_once("D3D11: a depth buffer in memory"); return E_INVALIDARG; }
        deep = RX_MAX(t->depth >> (sub % t->levels), 1); m->pData = v->bits; m->RowPitch = (UINT)v->pitch; m->DepthPitch = (UINT)(v->pitch * rx_rows(v->fmt, v->h)) / deep; if (how != D3D11_MAP_READ) v->dirty = 1;
        return S_OK;
    }
    return E_INVALIDARG;
}
static void STDMETHODCALLTYPE cx_Unmap(CTX *T, ID3D11Resource *res, UINT sub) { GTEX *t = (GTEX *)res; (void)T; if (t && t->o.kind == GK_TEX) { RXLEV *v = g_level(t, sub, NULL); if (v) v->dirty = 1; } }
static void STDMETHODCALLTYPE cx_Update(CTX *T, ID3D11Resource *res, UINT sub, const D3D11_BOX *b, const void *src, UINT pitch, UINT slice)
{
    GOBJ *o = (GOBJ *)res; if (!o || !src) return;
    GLOCK(DV);
    if (o->kind == GK_BUF) { GBUF *q = (GBUF *)o; UINT x = b ? b->left : 0, e = b ? b->right : q->d.ByteWidth; if (e <= q->d.ByteWidth && x < e) memcpy(q->b->p + x, src, e - x); }
    else if (o->kind == GK_TEX) { GTEX *t = (GTEX *)o; RXLEV *v = g_level(t, sub, NULL); if (v && !rx_isdepth(v->fmt) && (!b || (b->right <= (UINT)((v->w + 3) & ~3) && b->left < b->right && b->top < b->bottom && b->bottom <= (UINT)((v->h + 3) & ~3)))) put(t, v, sub % t->levels, b, src, pitch, slice); }
    GUNLOCK(DV);
}
static void STDMETHODCALLTYPE cx_Update1(CTX *T, ID3D11Resource *res, UINT sub, const D3D11_BOX *b, const void *src, UINT pitch, UINT slice, UINT fl) { (void)fl; cx_Update(T, res, sub, b, src, pitch, slice); }
static void STDMETHODCALLTYPE cx_CopyRgn(CTX *T, ID3D11Resource *dst, UINT ds, UINT x, UINT y, UINT z, ID3D11Resource *src, UINT ss, const D3D11_BOX *b)
{
    GOBJ *a = (GOBJ *)dst, *q = (GOBJ *)src; if (!a || !q || a->kind != q->kind) return;
    GLOCK(DV);
    if (a->kind == GK_BUF) { GBUF *p = (GBUF *)a, *s = (GBUF *)q; UINT l = b ? b->left : 0, r = b ? b->right : s->d.ByteWidth; if (r <= s->d.ByteWidth && l < r && x + (r - l) <= p->d.ByteWidth) memmove(p->b->p + x, s->b->p + l, r - l); }
    else {
        GTEX *p = (GTEX *)a, *s = (GTEX *)q; RXLEV *v = g_level(p, ds, NULL), *w = g_level(s, ss, NULL); RECT f, t;
        if (v && w && (p->depth > 1 || s->depth > 1)) { UINT d1 = RX_MAX(s->depth >> (ss % s->levels), 1), k, z0 = b ? b->front : 0, z1 = b ? b->back : d1, hs = (UINT)w->h / d1, hd = (UINT)v->h / RX_MAX(p->depth >> (ds % p->levels), 1); for (k = z0; k < z1; k++) { SetRect(&f, b ? (int)b->left : 0, (int)(k * hs + (b ? b->top : 0)), b ? (int)b->right : w->w, (int)(k * hs + (b ? b->bottom : hs))); SetRect(&t, (int)x, (int)((z + k - z0) * hd + y), (int)x + f.right - f.left, (int)((z + k - z0) * hd + y) + f.bottom - f.top); rx_blt(v, &t, w, &f, RX_FLT_POINT); } }
        else if (v && w) { SetRect(&f, 0, 0, w->w, w->h); if (b) SetRect(&f, (int)b->left, (int)b->top, (int)b->right, (int)b->bottom); SetRect(&t, (int)x, (int)y, (int)x + f.right - f.left, (int)y + f.bottom - f.top); if (rx_blt(v, &t, w, &f, RX_FLT_POINT) != D3D_OK) rx_once("D3D11: a copy between these textures"); }
    }
    GUNLOCK(DV);
}
static void STDMETHODCALLTYPE cx_CopyRgn1(CTX *T, ID3D11Resource *dst, UINT ds, UINT x, UINT y, UINT z, ID3D11Resource *src, UINT ss, const D3D11_BOX *b, UINT fl) { (void)fl; cx_CopyRgn(T, dst, ds, x, y, z, src, ss, b); }
static void STDMETHODCALLTYPE cx_Copy(CTX *T, ID3D11Resource *dst, ID3D11Resource *src)
{
    GTEX *a = (GTEX *)dst, *b = (GTEX *)src; UINT i;
    if (!a || !b || a->o.kind != b->o.kind) return;
    if (a->o.kind == GK_BUF) { cx_CopyRgn(T, dst, 0, 0, 0, 0, src, 0, NULL); return; }
    for (i = 0; i < a->levels * a->layers && i < b->levels * b->layers; i++) cx_CopyRgn(T, dst, i, 0, 0, 0, src, i, NULL);
}
static void STDMETHODCALLTYPE cx_Resolve(CTX *T, ID3D11Resource *dst, UINT ds, ID3D11Resource *src, UINT ss, DXGI_FORMAT f) { (void)f; cx_CopyRgn(T, dst, ds, 0, 0, 0, src, ss, NULL); }
static void STDMETHODCALLTYPE cx_CopySC(CTX *T, ID3D11Buffer *b, UINT o, ID3D11UnorderedAccessView *v) { (void)T; (void)b; (void)o; (void)v; }
static DWORD argb(const FLOAT *c) { return (DWORD)rx_f2i(RX_MIN(RX_MAX(c[3], 0), 1) * 255.0f) << 24 | (DWORD)rx_f2i(RX_MIN(RX_MAX(c[0], 0), 1) * 255.0f) << 16 | (DWORD)rx_f2i(RX_MIN(RX_MAX(c[1], 0), 1) * 255.0f) << 8 | (DWORD)rx_f2i(RX_MIN(RX_MAX(c[2], 0), 1) * 255.0f); }
static void clearrt(GVIEW *v, const FLOAT *c, const RECT *r)
{
    RXLEV *l = v->s->l; FLOAT k[4]; int i; RECT q; memcpy(k, c, 16);
    if (v->srgb) for (i = 0; i < 3; i++) k[i] = k[i] <= 0.0031308f ? k[i] * 12.92f : (float)(1.055 * pow(k[i], 1 / 2.4) - 0.055);
    if (r) q = *r; else SetRect(&q, 0, 0, l->w, l->h);
    rx_clear(l, NULL, &q, 1, argb(k), 0, 0);
}
static void STDMETHODCALLTYPE cx_ClearRT(CTX *T, ID3D11RenderTargetView *v, const FLOAT c[4]) { if (!v) return; GLOCK(DV); clearrt((GVIEW *)v, c, NULL); GUNLOCK(DV); }
static void STDMETHODCALLTYPE cx_ClearDS(CTX *T, ID3D11DepthStencilView *v, UINT f, FLOAT z, UINT8 s) { RXLEV *l; RECT r; if (!v) return; GLOCK(DV); l = ((GVIEW *)v)->s->l; SetRect(&r, 0, 0, l->w, l->h); rx_clear(NULL, l, &r, (f & D3D11_CLEAR_DEPTH ? 2 : 0) | (f & D3D11_CLEAR_STENCIL ? 4 : 0), 0, z, s); GUNLOCK(DV); }
static void STDMETHODCALLTYPE cx_ClearUU(CTX *T, ID3D11UnorderedAccessView *v, const UINT c[4]) { (void)T; (void)v; (void)c; } static void STDMETHODCALLTYPE cx_ClearUF(CTX *T, ID3D11UnorderedAccessView *v, const FLOAT c[4]) { (void)T; (void)v; (void)c; }
static void STDMETHODCALLTYPE cx_ClearV(CTX *T, ID3D11View *v, const FLOAT c[4], const D3D11_RECT *r, UINT n) { UINT i; if (!v || ((GOBJ *)v)->kind != GK_RTV) return; GLOCK(DV); if (!n || !r) clearrt((GVIEW *)v, c, NULL); else for (i = 0; i < n; i++) clearrt((GVIEW *)v, c, (const RECT *)&r[i]); GUNLOCK(DV); }
static void STDMETHODCALLTYPE cx_Mips(CTX *T, ID3D11ShaderResourceView *view)
{
    GVIEW *v = (GVIEW *)view; int f, l; if (!v || !v->t) return;
    GLOCK(DV); if (!rx_isdxt(v->t->x.fmt) && !v->t->x.vol) for (f = 0; f < v->t->x.nface; f++) for (l = (int)v->level + 1; l < (int)(v->level + v->nlev); l++) rx_blt(&v->t->x.lev[f][l], NULL, &v->t->x.lev[f][l - 1], NULL, RX_FLT_LINEAR); GUNLOCK(DV);
}
static void STDMETHODCALLTYPE cx_SetLOD(CTX *T, ID3D11Resource *r, FLOAT f) { (void)T; if (r && ((GOBJ *)r)->kind == GK_TEX) ((GTEX *)r)->minlod = f; } static FLOAT STDMETHODCALLTYPE cx_GetLOD(CTX *T, ID3D11Resource *r) { (void)T; return r && ((GOBJ *)r)->kind == GK_TEX ? ((GTEX *)r)->minlod : 0.0f; }
static void STDMETHODCALLTYPE cx_Exec(CTX *T, ID3D11CommandList *c, WINBOOL r) { (void)T; (void)c; (void)r; }
static void STDMETHODCALLTYPE cx_Clear(CTX *T)
{
    GDEV *d = DV; int i; void *z[32]; memset(z, 0, sizeof z);
    setv(d, d->vcb, GN_CB, 0, GN_CB, NULL); setv(d, d->pcb, GN_CB, 0, GN_CB, NULL); setv(d, d->vsr, GN_SR, 0, GN_SR, NULL); setv(d, d->psr, GN_SR, 0, GN_SR, NULL); setv(d, d->vss, GN_SS, 0, GN_SS, NULL); setv(d, d->pss, GN_SS, 0, GN_SS, NULL); setv(d, d->vb, 16, 0, 16, NULL); setv(d, d->rt, 8, 0, 8, NULL);
    setv(d, &d->vs, 1, 0, 1, NULL); setv(d, &d->ps, 1, 0, 1, NULL); setv(d, &d->lay, 1, 0, 1, NULL); setv(d, &d->ib, 1, 0, 1, NULL); setv(d, &d->ds, 1, 0, 1, NULL); setv(d, &d->blend, 1, 0, 1, NULL); setv(d, &d->depth, 1, 0, 1, NULL); setv(d, &d->rast, 1, 0, 1, NULL);
    d->nvp = d->nsc = d->nrt = 0; d->top = (D3D11_PRIMITIVE_TOPOLOGY)0; d->sref = 0; d->smask = 0xFFFFFFFFUL; for (i = 0; i < 4; i++) d->bf[i] = 1.0f;
}
static void STDMETHODCALLTYPE cx_Flush(CTX *T) { (void)T; } static D3D11_DEVICE_CONTEXT_TYPE STDMETHODCALLTYPE cx_Type(CTX *T) { (void)T; return D3D11_DEVICE_CONTEXT_IMMEDIATE; } static UINT STDMETHODCALLTYPE cx_Flags(CTX *T) { (void)T; return 0; }
static HRESULT STDMETHODCALLTYPE cx_Finish(CTX *T, WINBOOL r, ID3D11CommandList **c) { (void)T; (void)r; if (c) *c = NULL; return HR_CALL; }
static void STDMETHODCALLTYPE cx_Disc(CTX *T, ID3D11Resource *r) { (void)T; (void)r; } static void STDMETHODCALLTYPE cx_DiscV(CTX *T, ID3D11View *r) { (void)T; (void)r; } static void STDMETHODCALLTYPE cx_DiscV1(CTX *T, ID3D11View *r, const D3D11_RECT *q, UINT n) { (void)T; (void)r; (void)q; (void)n; }
static void STDMETHODCALLTYPE cx_Swap(CTX *T, ID3DDeviceContextState *s, ID3DDeviceContextState **o) { (void)T; (void)s; if (o) *o = NULL; }
static void STDMETHODCALLTYPE cx_GetDevice(CTX *T, ID3D11Device **d) { *d = (ID3D11Device *)DV; g_add(DV); }
static HRESULT STDMETHODCALLTYPE cx_GPD(CTX *T, REFGUID g, UINT *n, void *v) { return g_priv_get((GOBJ *)T, g, n, v); } static HRESULT STDMETHODCALLTYPE cx_SPD(CTX *T, REFGUID g, UINT n, const void *v) { return g_priv_set((GOBJ *)T, g, n, v, 0); } static HRESULT STDMETHODCALLTYPE cx_SPI(CTX *T, REFGUID g, const IUnknown *v) { return g_priv_set((GOBJ *)T, g, sizeof v, &v, 1); }

static const ID3D11DeviceContext1Vtbl V_CX = {
    cx_QI, cx_AddRef, cx_Release, cx_GetDevice, cx_GPD, cx_SPD, cx_SPI, cx_VSCB, cx_PSSR, cx_PSS, cx_PSSS, cx_VSS, cx_DrawIndexed, cx_Draw, cx_Map, cx_Unmap, cx_PSCB, cx_IALay, cx_IAVB, cx_IAIB, cx_DrawII, cx_DrawI, cx_nCB, cx_GSS, cx_IATop, cx_VSSR, cx_VSSS, cx_Begin, cx_End, cx_GetData, cx_Pred, cx_nSR, cx_nSS, cx_OMRT, cx_OMRTU, cx_OMB, cx_OMD, cx_SO,
    cx_DrawAuto, cx_Ind, cx_Ind, cx_Disp, cx_Ind, cx_RSS, cx_RSV, cx_RSC, cx_CopyRgn, cx_Copy, cx_Update, cx_CopySC, cx_ClearRT, cx_ClearUU, cx_ClearUF, cx_ClearDS, cx_Mips, cx_SetLOD, cx_GetLOD, cx_Resolve, cx_Exec, cx_nSR, cx_HSS, cx_nSS, cx_nCB, cx_nSR, cx_DSS, cx_nSS, cx_nCB, cx_nSR, cx_CSUA, cx_CSS, cx_nSS, cx_nCB,
    cx_VSGCB, cx_PSGSR, cx_PSGS, cx_PSGSS, cx_VSGS, cx_PSGCB, cx_IAGLay, cx_IAGVB, cx_IAGIB, cx_nGCB, cx_GSGS, cx_IAGTop, cx_VSGSR, cx_VSGSS, cx_GPred, cx_nGSR, cx_nGSS, cx_OMGRT, cx_OMGRTU, cx_OMGB, cx_OMGD, cx_SOG, cx_RSGS, cx_RSGV, cx_RSGC, cx_nGSR, cx_HSGS, cx_nGSS, cx_nGCB, cx_nGSR, cx_DSGS, cx_nGSS, cx_nGCB, cx_nGSR, cx_nGUA, cx_CSGS, cx_nGSS, cx_nGCB,
    cx_Clear, cx_Flush, cx_Type, cx_Flags, cx_Finish, cx_CopyRgn1, cx_Update1, cx_Disc, cx_DiscV, cx_VSCB1, cx_nCB1, cx_nCB1, cx_nCB1, cx_PSCB1, cx_nCB1, cx_VSGCB1, cx_nGCB1, cx_nGCB1, cx_nGCB1, cx_PSGCB1, cx_nGCB1, cx_Swap, cx_ClearV, cx_DiscV1 };

/* ---- making a device -------------------------------------------------------------------------------------------------------------------- */
static void dev_free(GDEV *d)
{
    d->o.ref = 0x10000000L; cx_Clear((CTX *)&d->ctx);
    if (d->none) rx_release(d->none);
    g_bind(&d->adapter, NULL); if (d->r) rx_release(d->r);
    DeleteCriticalSection(&d->cs); rx_free(d);
}
GDEV *g_device_of(IUnknown *u) { GDEV *d = NULL; if (!u || FAILED(u->lpVtbl->QueryInterface(u, &IID_ID3D11Device, (void **)&d))) return NULL; g_rel(d); return d; }          /* no reference */
HRESULT WINAPI rxe_D3D11CreateDevice(IDXGIAdapter *ad, D3D_DRIVER_TYPE type, HMODULE sw, UINT flags, const D3D_FEATURE_LEVEL *lv, UINT n, UINT sdk, ID3D11Device **dev, D3D_FEATURE_LEVEL *got, ID3D11DeviceContext **ctx)
{
    GDEV *d; UINT i; D3D_FEATURE_LEVEL l = (D3D_FEATURE_LEVEL)0; D3DPRESENT_PARAMETERS p; HRESULT hr; (void)ad; (void)sw; (void)sdk;
    if (dev) *dev = NULL; if (ctx) *ctx = NULL; if (got) *got = (D3D_FEATURE_LEVEL)0;
    if (!lv || !n) l = D3D_FEATURE_LEVEL_9_3; else for (i = 0; i < n; i++) if (lv[i] <= D3D_FEATURE_LEVEL_9_3) { l = lv[i]; break; }
    rx_log("D3D11CreateDevice: driver type %d, flags %X, levels %X ..%X (%u) -> %X", (int)type, flags, lv && n ? (int)lv[0] : 0, lv && n ? (int)lv[n - 1] : 0, n, (int)l);
    if (!l) { rx_log("the program needs feature level %X at least: not there", (int)lv[n - 1]); return HR_UNSUP; }
    if (rx_smlevel < 30) rx_smlevel = 30;        /* (dxsm.c counts with the FPU where there is no SSE2) */
    if ((d = (GDEV *)rx_alloc(sizeof *d)) == NULL) return E_OUTOFMEMORY;
    d->o.vt = &V_DV; d->o.kind = GK_DEV; d->o.ref = 1; d->o.dev = d; d->ctx.vt = &V_CX; d->ctx.kind = GK_CTX; d->ctx.ref = 1; d->ctx.dev = d; d->level = l; d->flags = flags; d->smask = 0xFFFFFFFFUL; d->latency = 3; d->bf[0] = d->bf[1] = d->bf[2] = d->bf[3] = 1.0f; InitializeCriticalSection(&d->cs); g_dxgi_init(&d->o);
    d->r = (RXDEV *)rx_obj(sizeof *d->r, RXO_DEV, NULL, NULL); if (!d->r) { rx_free(d); return E_OUTOFMEMORY; }
    d->r->o.dev = d->r; d->r->ver = 9; d->r->type = 1; memset(&p, 0, sizeof p); p.BackBufferWidth = p.BackBufferHeight = 1; p.BackBufferFormat = (D3DFORMAT)RXF_X8R8G8B8; p.BackBufferCount = 1; p.SwapEffect = D3DSWAPEFFECT_COPY; p.Windowed = TRUE; p.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
    hr = rx_dev_init(d->r, &p, NULL, NULL); if (hr != S_OK) { rx_log("the rasteriser: %08lX", hr); g_rel(d); return E_FAIL; }
    { GOBJ *a = g_adapter(); g_bind(&d->adapter, a); if (a) g_rel(a); }
    if (got) *got = l;
    if (ctx) { *ctx = (ID3D11DeviceContext *)&d->ctx; g_add(d); }
    if (dev) *dev = (ID3D11Device *)d; else g_rel(d);
    return dev || ctx ? S_OK : S_FALSE;
}
