/*
 * dx11.h - RetroExtender DirectX: Direct3D 11 and DXGI, what the two parts share
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The headers of Direct3D 11 are mingw-w64's (Wine's, LGPL); Open Watcom has
 * none.  build.sh puts them into a folder of their own.
 */
#ifndef DX11_H
#define DX11_H
#include "dxd3d.h"
#define WINBOOL BOOL
#define CONST_VTBL const
#define __C89_NAMELESS
#define __C89_NAMELESSSTRUCTNAME
#define __C89_NAMELESSUNIONNAME
#define __C89_NAMELESSUNIONNAME1
#define __C89_NAMELESSUNIONNAME2
#define D3DCOLORVALUE_DEFINED                    /* (d3d9.h has it) */
#ifndef __MSABI_LONG
#define __MSABI_LONG(x) x##L
#endif
#ifdef DX11_GUIDS                                /* d3d11.c: the numbers of the interfaces are kept there */
#include <initguid.h>
#endif
#ifdef __WATCOMC__
#pragma enum int                                 /* Open Watcom gives an enumeration as few bytes as it needs: D3D_FEATURE_LEVEL had two */
#endif
#include <d3d11_1.h>
#include <dxgi1_3.h>
#ifdef __WATCOMC__
#pragma enum pop
typedef char dx11_enum_size[sizeof(D3D_FEATURE_LEVEL) == 4 && sizeof(D3D11_SAMPLER_DESC) == 52 && sizeof(D3D11_TEXTURE2D_DESC) == 44 && sizeof(DXGI_SWAP_CHAIN_DESC1) == 48 ? 1 : -1];
#endif
#define RXF_R8   RXF_4CC('R', 'X', 'R', '8')         /* one channel, two: green and blue read 0 (dxfmt.c) */
#define RXF_R8G8 RXF_4CC('R', 'X', 'G', '8')

/* every object: sub are the pointers of its further interfaces (IDXGISurface of a texture ...) */
typedef struct GOBJ { const void *vt; const void *sub[3]; LONG ref, iref; int kind; struct GDEV *dev; struct RXPRIV *priv; } GOBJ;
enum { GK_DEV = 1, GK_CTX, GK_BUF, GK_TEX, GK_SRV, GK_RTV, GK_DSV, GK_LAYOUT, GK_VS, GK_PS, GK_BLEND, GK_DEPTH, GK_RAST, GK_SAMP, GK_QUERY, GK_FACT, GK_ADAPT, GK_OUT, GK_SWAP };
typedef struct { GOBJ o; D3D11_BUFFER_DESC d; RXBUF *b; int mapped; } GBUF;
typedef struct { GOBJ o; int dim; UINT w, h, depth, levels, layers, bind, cpu, misc; D3D11_USAGE use; DXGI_FORMAT fmt; RXT *t[6]; int nt; float minlod; int back; } GTEX;       /* t: a texture for each layer, or one cube / volume; back: a swap chain's */
typedef struct { GOBJ o; GOBJ *res; DXGI_FORMAT fmt; int srgb; UINT level, nlev, layer; RXT *t; RXSURF *s; union { D3D11_SHADER_RESOURCE_VIEW_DESC srv; D3D11_RENDER_TARGET_VIEW_DESC rtv; D3D11_DEPTH_STENCIL_VIEW_DESC dsv; } d; } GVIEW;
typedef struct { WORD cb, from, n, to; BYTE conv[4]; } GMAP; typedef struct { WORD cb, reg, comp, to; } GLOOP; typedef struct { BYTE res, smp, to, z; } GSMP; typedef struct { WORD what, to; } GRUN;
typedef struct { GOBJ o; RXSH *sh; int nmap, nloop, nsmp, nrun; GMAP *map; GLOOP *loop; GSMP *smp; GRUN *run; } GSH;
typedef struct { GOBJ o; RXDECL *decl; int n; BYTE slot[32], step[32], inst[32]; } GLAY;
typedef struct { GOBJ o; union { D3D11_BLEND_DESC1 b; D3D11_DEPTH_STENCIL_DESC z; D3D11_RASTERIZER_DESC1 r; D3D11_SAMPLER_DESC s; D3D11_QUERY_DESC q; } d; DWORD from, n; int open, done; ULONGLONG t; } GSTATE;
#define GN_CB 14
#define GN_SR 32
#define GN_SS 16
typedef struct GDEV {
    GOBJ o; D3D_FEATURE_LEVEL level; UINT flags, except; GOBJ ctx; RXDEV *r; RXSURF *none; CRITICAL_SECTION cs; GOBJ *adapter; UINT latency;
    /* what is set */
    GBUF *vcb[GN_CB], *pcb[GN_CB]; UINT vf[GN_CB], vn[GN_CB], pf[GN_CB], pn[GN_CB]; GVIEW *vsr[GN_SR], *psr[GN_SR]; GSTATE *vss[GN_SS], *pss[GN_SS]; GSH *vs, *ps; GLAY *lay; GBUF *vb[16]; UINT vstr[16], voff[16]; GBUF *ib; DXGI_FORMAT ibf; UINT iboff; D3D11_PRIMITIVE_TOPOLOGY top;
    GVIEW *rt[8], *ds; UINT nrt; GSTATE *blend, *depth, *rast; float bf[4]; UINT smask, sref; D3D11_VIEWPORT vp[16]; UINT nvp; D3D11_RECT sc[16]; UINT nsc;
} GDEV;
extern const GUID *const g_iids[];
void *g_new(DWORD size, int kind, GDEV *d, const void *vt); ULONG g_add(void *o); ULONG g_rel(void *o); void g_bind(void *slot, void *n); HRESULT g_qi(void *o, REFIID r, void **out);
HRESULT g_priv_set(GOBJ *o, REFGUID g, UINT n, const void *v, int unk); HRESULT g_priv_get(GOBJ *o, REFGUID g, UINT *n, void *v);
HRESULT g_tex2d(GDEV *d, const D3D11_TEXTURE2D_DESC *q, const D3D11_SUBRESOURCE_DATA *in, GTEX **out);
DWORD g_fmt(DXGI_FORMAT f, int *bytes, int *srgb);                 /* the format inside; 0: not one of these */
RXLEV *g_level(GTEX *t, UINT sub, int *slice);
GDEV *g_device_of(IUnknown *u);
int g_dxgi_sub(GOBJ *o, REFIID r); void g_dxgi_init(GOBJ *o); void g_dxgi_free(GOBJ *o);           /* dxgi.c: the interfaces of DXGI on devices and textures */
GOBJ *g_adapter(void);
#define GLOCK(d) EnterCriticalSection(&(d)->cs)
#define GUNLOCK(d) LeaveCriticalSection(&(d)->cs)
#endif
