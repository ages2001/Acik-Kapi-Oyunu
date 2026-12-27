/*
 * d3d9.c - RetroExtender DirectX: the Direct3D 9 interfaces
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * One adapter with one device type (HAL), fixed-function vertex and pixel
 * processing.  Not there, and said so: vertex and pixel shaders (caps version
 * 0.0, Create*Shader fails), volume textures, multisampling, patches,
 * occlusion queries, more than one swap chain or render target.
 */
#include <math.h>
#include <stdlib.h>
#include "dxd3d.h"
#include "dxsh.h"
#include "rexlegacy.h"

#define D3D9_API HRESULT STDMETHODCALLTYPE
#define DEV(T) RXDEV *d = (RXDEV *)(T)
#define HR_BAD D3DERR_INVALIDCALL

/* the shader version offered: 3.0 where the processor has SSE2, 1.4 otherwise - a program that is offered more uses it, and every pixel then costs an old processor ten times as much */
int rx_smlevel = -1; static int g_ver = 9;
static void level(void) { char b[8]; if (rx_smlevel < 0) rx_smlevel = GetEnvironmentVariableA("REX_DXPS", b, sizeof b) ? atoi(b) : rx_has_sse2() ? 30 : 14; }
void rx_caps8(D3DCAPS9 *c) { g_ver = 8; rx_caps(c); g_ver = 9; }
/* ---- what the device can do (Direct3D 8 reports the same) ------------------------ */
void rx_caps(D3DCAPS9 *c)
{
    level(); memset(c, 0, sizeof *c);
    c->DeviceType = D3DDEVTYPE_HAL; c->Caps2 = D3DCAPS2_FULLSCREENGAMMA | D3DCAPS2_DYNAMICTEXTURES; c->Caps3 = D3DCAPS3_ALPHA_FULLSCREEN_FLIP_OR_DISCARD | D3DCAPS3_COPY_TO_VIDMEM | D3DCAPS3_COPY_TO_SYSTEMMEM;
    c->PresentationIntervals = D3DPRESENT_INTERVAL_IMMEDIATE | D3DPRESENT_INTERVAL_ONE | D3DPRESENT_INTERVAL_TWO;
    c->DevCaps = D3DDEVCAPS_EXECUTESYSTEMMEMORY | D3DDEVCAPS_TLVERTEXSYSTEMMEMORY | D3DDEVCAPS_TLVERTEXVIDEOMEMORY | D3DDEVCAPS_TEXTURESYSTEMMEMORY | D3DDEVCAPS_TEXTUREVIDEOMEMORY | D3DDEVCAPS_DRAWPRIMTLVERTEX |
                 D3DDEVCAPS_CANRENDERAFTERFLIP | D3DDEVCAPS_DRAWPRIMITIVES2 | D3DDEVCAPS_DRAWPRIMITIVES2EX | D3DDEVCAPS_HWRASTERIZATION;      /* (the device draws - with the processor) */
    c->PrimitiveMiscCaps = D3DPMISCCAPS_MASKZ | D3DPMISCCAPS_CULLNONE | D3DPMISCCAPS_CULLCW | D3DPMISCCAPS_CULLCCW | D3DPMISCCAPS_COLORWRITEENABLE | D3DPMISCCAPS_CLIPTLVERTS | D3DPMISCCAPS_TSSARGTEMP | D3DPMISCCAPS_BLENDOP |
                           D3DPMISCCAPS_PERSTAGECONSTANT | D3DPMISCCAPS_SEPARATEALPHABLEND;
    c->RasterCaps = D3DPRASTERCAPS_ZTEST | D3DPRASTERCAPS_FOGVERTEX | D3DPRASTERCAPS_FOGTABLE | D3DPRASTERCAPS_MIPMAPLODBIAS | D3DPRASTERCAPS_FOGRANGE | D3DPRASTERCAPS_WFOG | D3DPRASTERCAPS_ZFOG | D3DPRASTERCAPS_COLORPERSPECTIVE |
                    D3DPRASTERCAPS_SCISSORTEST | D3DPRASTERCAPS_SLOPESCALEDEPTHBIAS | D3DPRASTERCAPS_DEPTHBIAS;
    c->ZCmpCaps = c->AlphaCmpCaps = 0xFF; c->SrcBlendCaps = 0x3FFF; c->DestBlendCaps = 0x3FFF;
    c->ShadeCaps = D3DPSHADECAPS_COLORGOURAUDRGB | D3DPSHADECAPS_SPECULARGOURAUDRGB | D3DPSHADECAPS_ALPHAGOURAUDBLEND | D3DPSHADECAPS_FOGGOURAUD;
    c->TextureCaps = D3DPTEXTURECAPS_PERSPECTIVE | D3DPTEXTURECAPS_ALPHA | D3DPTEXTURECAPS_PROJECTED | D3DPTEXTURECAPS_CUBEMAP | D3DPTEXTURECAPS_MIPMAP;
    c->TextureFilterCaps = D3DPTFILTERCAPS_MINFPOINT | D3DPTFILTERCAPS_MINFLINEAR | D3DPTFILTERCAPS_MIPFPOINT | D3DPTFILTERCAPS_MIPFLINEAR | D3DPTFILTERCAPS_MAGFPOINT | D3DPTFILTERCAPS_MAGFLINEAR;
    c->CubeTextureFilterCaps = D3DPTFILTERCAPS_MINFPOINT | D3DPTFILTERCAPS_MINFLINEAR | D3DPTFILTERCAPS_MAGFPOINT | D3DPTFILTERCAPS_MAGFLINEAR;
    c->TextureAddressCaps = D3DPTADDRESSCAPS_WRAP | D3DPTADDRESSCAPS_MIRROR | D3DPTADDRESSCAPS_CLAMP | D3DPTADDRESSCAPS_BORDER | D3DPTADDRESSCAPS_INDEPENDENTUV | D3DPTADDRESSCAPS_MIRRORONCE;
    c->LineCaps = D3DLINECAPS_TEXTURE | D3DLINECAPS_ZTEST | D3DLINECAPS_BLEND | D3DLINECAPS_ALPHACMP | D3DLINECAPS_FOG;
    c->MaxTextureWidth = c->MaxTextureHeight = 2048; c->MaxTextureRepeat = 8192; c->MaxTextureAspectRatio = 2048; c->MaxAnisotropy = 1; c->MaxVertexW = 1e10f;
    c->GuardBandLeft = c->GuardBandTop = -7000.0f; c->GuardBandRight = c->GuardBandBottom = 7000.0f;
    c->StencilCaps = 0xFF | D3DSTENCILCAPS_TWOSIDED; c->FVFCaps = 8 | D3DFVFCAPS_PSIZE;
    c->TextureOpCaps = 0x3FFFFFFUL & ~(D3DTEXOPCAPS_PREMODULATE | D3DTEXOPCAPS_BUMPENVMAP | D3DTEXOPCAPS_BUMPENVMAPLUMINANCE);
    c->MaxTextureBlendStages = 8; c->MaxSimultaneousTextures = 8;
    c->VertexProcessingCaps = D3DVTXPCAPS_TEXGEN | D3DVTXPCAPS_MATERIALSOURCE7 | D3DVTXPCAPS_DIRECTIONALLIGHTS | D3DVTXPCAPS_POSITIONALLIGHTS | D3DVTXPCAPS_LOCALVIEWER | D3DVTXPCAPS_TEXGEN_SPHEREMAP;
    c->MaxActiveLights = 8; c->MaxUserClipPlanes = 6; c->MaxVertexBlendMatrices = 4; c->MaxVertexBlendMatrixIndex = 255; c->MaxPointSize = 64.0f;
    c->MaxPrimitiveCount = 0xFFFFF; c->MaxVertexIndex = 0xFFFFFF; c->MaxStreams = 16; c->MaxStreamStride = 508;
    c->DevCaps2 = D3DDEVCAPS2_STREAMOFFSET | D3DDEVCAPS2_CAN_STRETCHRECT_FROM_TEXTURES | D3DDEVCAPS2_VERTEXELEMENTSCANSHARESTREAMOFFSET;
    c->NumberOfAdaptersInGroup = 1; c->DeclTypes = 0x3FF; c->NumSimultaneousRTs = 1;
    /* Shaders.  REX_DXVS and REX_DXPS=<version, 0 11 14 20 30> tell a program less. */
    level();
    { char b[8]; int v = GetEnvironmentVariableA("REX_DXVS", b, sizeof b) ? atoi(b) : g_ver == 9 && rx_smlevel >= 30 ? 30 : 20;
      c->VertexShaderVersion = D3DVS_VERSION(v >= 20 ? 2 : v >= 11 ? 1 : 0, v >= 20 ? 0 : v >= 11 ? 1 : 0); c->MaxVertexShaderConst = v >= 11 ? 256 : 0; if (v >= 20) { c->VS20Caps.NumTemps = 12; c->VS20Caps.StaticFlowControlDepth = 1; } }
    { int v = g_ver == 9 ? rx_smlevel : rx_smlevel > 14 ? 14 : rx_smlevel; c->PixelShaderVersion = D3DPS_VERSION(v >= 11 ? 1 : 0, v >= 14 ? 4 : v >= 11 ? v - 10 : 0); c->PixelShader1xMaxValue = v >= 11 ? 8.0f : 0; }
    c->StretchRectFilterCaps = D3DPTFILTERCAPS_MINFPOINT | D3DPTFILTERCAPS_MINFLINEAR | D3DPTFILTERCAPS_MAGFPOINT | D3DPTFILTERCAPS_MAGFLINEAR;
    if (g_ver == 9 && rx_smlevel >= 20) {        /* dxsm.c */
        const int three = rx_smlevel >= 30;
        c->PixelShaderVersion = three ? D3DPS_VERSION(3, 0) : D3DPS_VERSION(2, 0); if (three && D3DSHADER_VERSION_MAJOR(c->VertexShaderVersion) == 2) { char b[8]; if (!GetEnvironmentVariableA("REX_DXVS", b, sizeof b)) c->VertexShaderVersion = D3DVS_VERSION(3, 0); }
        c->PixelShader1xMaxValue = 1e10f; c->MaxVShaderInstructionsExecuted = 65535; c->MaxPShaderInstructionsExecuted = three ? 65535 : 96;
        c->VS20Caps.NumTemps = 32; c->VS20Caps.StaticFlowControlDepth = 4; c->PS20Caps.NumTemps = 32; c->PS20Caps.NumInstructionSlots = 512;
        if (three) { c->VS20Caps.Caps = D3DVS20CAPS_PREDICATION; c->VS20Caps.DynamicFlowControlDepth = 24; c->PS20Caps.Caps = D3DPS20CAPS_ARBITRARYSWIZZLE | D3DPS20CAPS_GRADIENTINSTRUCTIONS | D3DPS20CAPS_PREDICATION | D3DPS20CAPS_NODEPENDENTREADLIMIT | D3DPS20CAPS_NOTEXINSTRUCTIONLIMIT; c->PS20Caps.DynamicFlowControlDepth = 24; c->PS20Caps.StaticFlowControlDepth = 4;
                     c->MaxVertexShader30InstructionSlots = c->MaxPixelShader30InstructionSlots = 32768; c->VertexTextureFilterCaps = D3DPTFILTERCAPS_MINFPOINT | D3DPTFILTERCAPS_MAGFPOINT | D3DPTFILTERCAPS_MIPFPOINT | D3DPTFILTERCAPS_MINFLINEAR | D3DPTFILTERCAPS_MAGFLINEAR | D3DPTFILTERCAPS_MIPFLINEAR; }
        c->TextureCaps |= D3DPTEXTURECAPS_VOLUMEMAP | D3DPTEXTURECAPS_MIPVOLUMEMAP | D3DPTEXTURECAPS_MIPCUBEMAP; c->VolumeTextureFilterCaps = c->TextureFilterCaps; c->VolumeTextureAddressCaps = c->TextureAddressCaps; c->MaxVolumeExtent = 512; c->CubeTextureFilterCaps = c->TextureFilterCaps;
        c->NumSimultaneousRTs = 4; c->PrimitiveMiscCaps |= D3DPMISCCAPS_INDEPENDENTWRITEMASKS | D3DPMISCCAPS_MRTPOSTPIXELSHADERBLENDING | D3DPMISCCAPS_FOGVERTEXCLAMPED; c->Caps3 |= D3DCAPS3_LINEAR_TO_SRGB_PRESENTATION;
    }
}
/* the display modes a program may choose: the usual ones (shown in a window
 * that covers the screen, scaled to it) and the screen's own */
int rx_mode(int i, int *w, int *h)
{
    static const short m[][2] = { { 320, 200 }, { 320, 240 }, { 400, 300 }, { 512, 384 }, { 640, 400 }, { 640, 480 }, { 800, 600 }, { 1024, 768 } };
    int n = (int)(sizeof m / sizeof m[0]), k, sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    if (i < 0) return 0;
    if (i < n) { *w = m[i][0]; *h = m[i][1]; return 1; }
    for (k = 0; k < n; k++) if (m[k][0] == sw && m[k][1] == sh) return 0;
    if (i > n) return 0;
    *w = sw; *h = sh;
    return 1;
}
static int adapter_fmt(DWORD f) { return f == RXF_X8R8G8B8 || f == RXF_R5G6B5 || f == RXF_X1R5G5B5; }
HRESULT rx_checkfmt(DWORD usage, DWORD type, DWORD f)
{
    int ok;
    level();
    if (usage & D3DUSAGE_DMAP) return D3DERR_NOTAVAILABLE;
    if (rx_smlevel < 20) { if (usage & (0x100000UL /* vertex texture */ | 0x10000UL | 0x40000UL /* sRGB */ | 0x8000UL /* bump */)) return D3DERR_NOTAVAILABLE; if (type == 4 || type == 2) return D3DERR_NOTAVAILABLE; }
    else {
        if (usage & 0x8000UL && !(f == RXF_V8U8 || f == RXF_Q8W8V8U8 || f == RXF_V16U16)) return D3DERR_NOTAVAILABLE;
        if (usage & 0x50000UL && (rx_iswide(f) || rx_isdepth(f))) return D3DERR_NOTAVAILABLE;            /* (sRGB: formats of 8 bits a channel and fewer) */
        if (f == RXF_NULL) return D3DERR_NOTAVAILABLE;
        if (type == 4 || type == 2) return !(usage & (D3DUSAGE_RENDERTARGET | D3DUSAGE_DEPTHSTENCIL)) && rx_can_texture(f) && f != RXF_P8 ? D3D_OK : D3DERR_NOTAVAILABLE;
    }
    /* Palette textures work, but nobody is invited to use them: they are kept
     * twice here (5 bytes a point, a 32-bit texture 4), and an engine that is
     * offered them squeezes its pictures into 256 colours while it loads
     * (RenderWare 3: three minutes of an emulated PC on NT 3.1).  Most cards
     * of the years of Direct3D 8 and 9 did not have them either. */
    if (f == RXF_P8) return D3DERR_NOTAVAILABLE;
    if (type == 1) ok = (usage & D3DUSAGE_DEPTHSTENCIL) ? rx_isdepth(f) : (usage & D3DUSAGE_RENDERTARGET) ? rx_can_target(f) : rx_can_texture(f);
    else if (type == 3 || type == 5) ok = (usage & D3DUSAGE_DEPTHSTENCIL) ? 0 : (usage & D3DUSAGE_RENDERTARGET) ? rx_can_target(f) : rx_can_texture(f);
    else if (type == 6) ok = f == D3DFMT_VERTEXDATA; else ok = f == D3DFMT_INDEX16 || f == D3DFMT_INDEX32;
    if (!ok) return D3DERR_NOTAVAILABLE;
    return (usage & D3DUSAGE_AUTOGENMIPMAP) ? D3DOK_NOAUTOGEN : D3D_OK;
}

HRESULT rx_checkfmt8(DWORD usage, DWORD type, DWORD f) { level(); if (type == 4 || type == 2 || f == RXF_V8U8 || rx_iswide(f) || (usage & 0x158000UL) || (type != 1 && usage & D3DUSAGE_DEPTHSTENCIL)) return D3DERR_NOTAVAILABLE; return rx_checkfmt(usage, type, f); }

/* ---- common to all --------------------------------------------------------------- */
static int is(REFIID a, const GUID *b) { return !memcmp(a, b, sizeof(GUID)); }
static HRESULT qi(void *o, REFIID r, void **out, const GUID *a, const GUID *b, const GUID *c)
{
    if (!out) return E_POINTER;
    if (is(r, &IID_IUnknown) || is(r, a) || (b && is(r, b)) || (c && is(r, c))) { *out = o; rx_addref(o); return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}
#define UNK(P, IF, A, B, C) \
    static D3D9_API P##_QI(IF *T, REFIID r, void **o) { return qi(T, r, o, A, B, C); } \
    static ULONG STDMETHODCALLTYPE P##_AddRef(IF *T) { return rx_addref(T); } \
    static ULONG STDMETHODCALLTYPE P##_Release(IF *T) { return rx_release(T); }
static HRESULT getdev(void *o, IDirect3DDevice9 **p) { if (!p) return HR_BAD; *p = (IDirect3DDevice9 *)((RXOBJ *)o)->dev; rx_addref(*p); return D3D_OK; }
#define GDEV(P, IF) static D3D9_API P##_GetDevice(IF *T, IDirect3DDevice9 **p) { return getdev(T, p); }
#define PRIVD(P, IF) \
    static D3D9_API P##_SPD(IF *T, REFGUID g, CONST void *v, DWORD n, DWORD f) { return rx_setpriv((RXOBJ *)T, g, v, n, f); } \
    static D3D9_API P##_GPD(IF *T, REFGUID g, void *v, DWORD *n) { return rx_getpriv((RXOBJ *)T, g, v, n); } \
    static D3D9_API P##_FPD(IF *T, REFGUID g) { return rx_freepriv((RXOBJ *)T, g); }
#define PRIO(P, IF, X) \
    static DWORD STDMETHODCALLTYPE P##_SetPrio(IF *T, DWORD n) { DWORD o = (DWORD)(X); (X) = (int)n; return o; } \
    static DWORD STDMETHODCALLTYPE P##_GetPrio(IF *T) { return (DWORD)(X); } \
    static void STDMETHODCALLTYPE P##_PreLoad(IF *T) { (void)T; }

/* ---- surfaces ---------------------------------------------------------------------- */
#define SF ((RXSURF *)T)
UNK(sf, IDirect3DSurface9, &IID_IDirect3DSurface9, &IID_IDirect3DResource9, NULL) GDEV(sf, IDirect3DSurface9) PRIVD(sf, IDirect3DSurface9)
static DWORD STDMETHODCALLTYPE sf_SetPrio(IDirect3DSurface9 *T, DWORD n) { (void)T; (void)n; return 0; }
static DWORD STDMETHODCALLTYPE sf_GetPrio(IDirect3DSurface9 *T) { (void)T; return 0; }
static void STDMETHODCALLTYPE sf_PreLoad(IDirect3DSurface9 *T) { (void)T; }
static D3DRESOURCETYPE STDMETHODCALLTYPE sf_GetType(IDirect3DSurface9 *T) { (void)T; return D3DRTYPE_SURFACE; }
static D3D9_API sf_GetContainer(IDirect3DSurface9 *T, REFIID r, void **o)
{
    if (!o) return HR_BAD;
    if (SF->cont) { IUnknown *u = (IUnknown *)SF->cont; return u->lpVtbl->QueryInterface(u, r, o); }
    { IUnknown *u = (IUnknown *)SF->o.dev; return u->lpVtbl->QueryInterface(u, r, o); }
}
static void sdesc(const RXSURF *s, D3DSURFACE_DESC *o)
{
    o->Format = (D3DFORMAT)s->l->fmt; o->Type = D3DRTYPE_SURFACE; o->Usage = s->usage; o->Pool = (D3DPOOL)s->pool; o->MultiSampleType = D3DMULTISAMPLE_NONE; o->MultiSampleQuality = 0; o->Width = (UINT)s->l->w; o->Height = (UINT)s->l->h;
}
static D3D9_API sf_GetDesc(IDirect3DSurface9 *T, D3DSURFACE_DESC *o) { if (!o) return HR_BAD; sdesc(SF, o); return D3D_OK; }
static D3D9_API sf_LockRect(IDirect3DSurface9 *T, D3DLOCKED_RECT *o, CONST RECT *r, DWORD f) { return rx_surf_lock(SF, o, r, f); }
static D3D9_API sf_UnlockRect(IDirect3DSurface9 *T) { return rx_surf_unlock(SF); }
static D3D9_API sf_GetDC(IDirect3DSurface9 *T, HDC *p) { return rx_surf_getdc(SF, p); }
static D3D9_API sf_ReleaseDC(IDirect3DSurface9 *T, HDC h) { return rx_surf_reldc(SF, h); }
static const IDirect3DSurface9Vtbl v_sf = { sf_QI, sf_AddRef, sf_Release, sf_GetDevice, sf_SPD, sf_GPD, sf_FPD, sf_SetPrio, sf_GetPrio, sf_PreLoad, sf_GetType, sf_GetContainer, sf_GetDesc, sf_LockRect, sf_UnlockRect, sf_GetDC, sf_ReleaseDC };

/* ---- textures ------------------------------------------------------------------------- */
#define TX ((RXT *)T)
#define BASETEX(P, IF, IID, TY) \
    UNK(P, IF, &IID, &IID_IDirect3DBaseTexture9, &IID_IDirect3DResource9) GDEV(P, IF) PRIVD(P, IF) PRIO(P, IF, TX->prio) \
    static D3DRESOURCETYPE STDMETHODCALLTYPE P##_GetType(IF *T) { (void)T; return TY; } \
    static DWORD STDMETHODCALLTYPE P##_SetLOD(IF *T, DWORD n) { DWORD o = (DWORD)TX->lod; if (TX->pool != D3DPOOL_MANAGED) return 0; TX->lod = n >= (DWORD)TX->x.nlev ? TX->x.nlev - 1 : (int)n; TX->o.dev->dirty = 1; return o; } \
    static DWORD STDMETHODCALLTYPE P##_GetLOD(IF *T) { return (DWORD)TX->lod; } \
    static DWORD STDMETHODCALLTYPE P##_GetLevelCount(IF *T) { return (DWORD)TX->x.nlev; } \
    static D3D9_API P##_SetAG(IF *T, D3DTEXTUREFILTERTYPE f) { (void)T; return f == D3DTEXF_NONE ? HR_BAD : D3D_OK; } \
    static D3DTEXTUREFILTERTYPE STDMETHODCALLTYPE P##_GetAG(IF *T) { (void)T; return D3DTEXF_LINEAR; } \
    static void STDMETHODCALLTYPE P##_GenMips(IF *T) { (void)T; }
BASETEX(tx, IDirect3DTexture9, IID_IDirect3DTexture9, D3DRTYPE_TEXTURE)
static HRESULT tsurf(RXT *t, int f, UINT l, RXSURF **s) { *s = rx_tex_surf(t, f, l, &v_sf); return *s ? D3D_OK : HR_BAD; }
static D3D9_API tx_GetLevelDesc(IDirect3DTexture9 *T, UINT l, D3DSURFACE_DESC *o) { RXSURF *s; if (!o || tsurf(TX, 0, l, &s)) return HR_BAD; sdesc(s, o); return D3D_OK; }
static D3D9_API tx_GetSurfaceLevel(IDirect3DTexture9 *T, UINT l, IDirect3DSurface9 **o) { RXSURF *s; if (!o) return HR_BAD; *o = NULL; if (tsurf(TX, 0, l, &s)) return HR_BAD; rx_addref(s); *o = (IDirect3DSurface9 *)s; return D3D_OK; }
static D3D9_API tx_LockRect(IDirect3DTexture9 *T, UINT l, D3DLOCKED_RECT *o, CONST RECT *r, DWORD f) { RXSURF *s; return tsurf(TX, 0, l, &s) ? HR_BAD : rx_surf_lock(s, o, r, f); }
static D3D9_API tx_UnlockRect(IDirect3DTexture9 *T, UINT l) { RXSURF *s; return tsurf(TX, 0, l, &s) ? HR_BAD : rx_surf_unlock(s); }
static D3D9_API tx_AddDirtyRect(IDirect3DTexture9 *T, CONST RECT *r) { (void)T; (void)r; return D3D_OK; }
static const IDirect3DTexture9Vtbl v_tx = { tx_QI, tx_AddRef, tx_Release, tx_GetDevice, tx_SPD, tx_GPD, tx_FPD, tx_SetPrio, tx_GetPrio, tx_PreLoad, tx_GetType, tx_SetLOD, tx_GetLOD, tx_GetLevelCount, tx_SetAG, tx_GetAG, tx_GenMips,
    tx_GetLevelDesc, tx_GetSurfaceLevel, tx_LockRect, tx_UnlockRect, tx_AddDirtyRect };
/* volumes: a level is an RXSURF like any other, with an interface of its own */
UNK(vo, IDirect3DVolume9, &IID_IDirect3DVolume9, NULL, NULL) GDEV(vo, IDirect3DVolume9) PRIVD(vo, IDirect3DVolume9)
static int vdeep(const RXSURF *s) { return RX_MAX(s->tex->x.vol >> s->level, 1); }
static int vhigh(const RXSURF *s) { return RX_MAX(s->tex->h >> s->level, 1); }
static D3D9_API vo_GetContainer(IDirect3DVolume9 *T, REFIID r, void **o) { IUnknown *u = (IUnknown *)SF->cont; return o ? u->lpVtbl->QueryInterface(u, r, o) : HR_BAD; }
static D3D9_API vo_GetDesc(IDirect3DVolume9 *T, D3DVOLUME_DESC *o) { if (!o) return HR_BAD; o->Format = (D3DFORMAT)SF->l->fmt; o->Type = D3DRTYPE_VOLUME; o->Usage = SF->usage; o->Pool = (D3DPOOL)SF->pool; o->Width = (UINT)SF->l->w; o->Height = (UINT)vhigh(SF); o->Depth = (UINT)vdeep(SF); return D3D_OK; }
static D3D9_API vo_LockBox(IDirect3DVolume9 *T, D3DLOCKED_BOX *o, CONST D3DBOX *b, DWORD f)
{
    D3DLOCKED_RECT k; RECT r; HRESULT h; const RXLEV *l = SF->l; int rows;
    if (!o) return HR_BAD;
    o->pBits = NULL; if (b && (b->Left >= b->Right || b->Top >= b->Bottom || b->Front >= b->Back || b->Right > (UINT)l->w || b->Bottom > (UINT)vhigh(SF) || b->Back > (UINT)vdeep(SF))) return HR_BAD;
    h = rx_surf_lock(SF, &k, NULL, f); if (h != D3D_OK) return h; (void)r;
    rows = rx_rows(l->fmt, l->h) / vdeep(SF); o->RowPitch = k.Pitch; o->SlicePitch = k.Pitch * rows; o->pBits = k.pBits;
    if (b) { const RXFMT *q = rx_fmt(l->fmt); o->pBits = (BYTE *)k.pBits + b->Front * o->SlicePitch + (rx_isdxt(l->fmt) ? b->Top / 4 * k.Pitch + b->Left / 4 * (l->fmt == RXF_DXT(1) ? 8 : 16) : b->Top * k.Pitch + b->Left * (q ? q->bits : 32) / 8); }
    return D3D_OK;
}
static D3D9_API vo_UnlockBox(IDirect3DVolume9 *T) { return rx_surf_unlock(SF); }
static const IDirect3DVolume9Vtbl v_vo = { vo_QI, vo_AddRef, vo_Release, vo_GetDevice, vo_SPD, vo_GPD, vo_FPD, vo_GetContainer, vo_GetDesc, vo_LockBox, vo_UnlockBox };
BASETEX(vx, IDirect3DVolumeTexture9, IID_IDirect3DVolumeTexture9, D3DRTYPE_VOLUMETEXTURE)
static IDirect3DVolume9 *vsurf(RXT *t, UINT l) { return (IDirect3DVolume9 *)rx_tex_surf(t, 0, l, &v_vo); }
static D3D9_API vx_GetLevelDesc(IDirect3DVolumeTexture9 *T, UINT l, D3DVOLUME_DESC *o) { IDirect3DVolume9 *s = vsurf(TX, l); return s ? vo_GetDesc(s, o) : HR_BAD; }
static D3D9_API vx_GetVolumeLevel(IDirect3DVolumeTexture9 *T, UINT l, IDirect3DVolume9 **o) { IDirect3DVolume9 *s = vsurf(TX, l); if (!o) return HR_BAD; *o = NULL; if (!s) return HR_BAD; rx_addref(s); *o = s; return D3D_OK; }
static D3D9_API vx_LockBox(IDirect3DVolumeTexture9 *T, UINT l, D3DLOCKED_BOX *o, CONST D3DBOX *b, DWORD f) { IDirect3DVolume9 *s = vsurf(TX, l); return s ? vo_LockBox(s, o, b, f) : HR_BAD; }
static D3D9_API vx_UnlockBox(IDirect3DVolumeTexture9 *T, UINT l) { IDirect3DVolume9 *s = vsurf(TX, l); return s ? vo_UnlockBox(s) : HR_BAD; }
static D3D9_API vx_AddDirtyBox(IDirect3DVolumeTexture9 *T, CONST D3DBOX *b) { (void)T; (void)b; return D3D_OK; }
static const IDirect3DVolumeTexture9Vtbl v_vx = { vx_QI, vx_AddRef, vx_Release, vx_GetDevice, vx_SPD, vx_GPD, vx_FPD, vx_SetPrio, vx_GetPrio, vx_PreLoad, vx_GetType, vx_SetLOD, vx_GetLOD, vx_GetLevelCount, vx_SetAG, vx_GetAG, vx_GenMips,
    vx_GetLevelDesc, vx_GetVolumeLevel, vx_LockBox, vx_UnlockBox, vx_AddDirtyBox };
BASETEX(cx, IDirect3DCubeTexture9, IID_IDirect3DCubeTexture9, D3DRTYPE_CUBETEXTURE)
static D3D9_API cx_GetLevelDesc(IDirect3DCubeTexture9 *T, UINT l, D3DSURFACE_DESC *o) { RXSURF *s; if (!o || tsurf(TX, 0, l, &s)) return HR_BAD; sdesc(s, o); return D3D_OK; }
static D3D9_API cx_GetCubeMapSurface(IDirect3DCubeTexture9 *T, D3DCUBEMAP_FACES f, UINT l, IDirect3DSurface9 **o) { RXSURF *s; if (!o) return HR_BAD; *o = NULL; if (tsurf(TX, (int)f, l, &s)) return HR_BAD; rx_addref(s); *o = (IDirect3DSurface9 *)s; return D3D_OK; }
static D3D9_API cx_LockRect(IDirect3DCubeTexture9 *T, D3DCUBEMAP_FACES f, UINT l, D3DLOCKED_RECT *o, CONST RECT *r, DWORD fl) { RXSURF *s; return tsurf(TX, (int)f, l, &s) ? HR_BAD : rx_surf_lock(s, o, r, fl); }
static D3D9_API cx_UnlockRect(IDirect3DCubeTexture9 *T, D3DCUBEMAP_FACES f, UINT l) { RXSURF *s; return tsurf(TX, (int)f, l, &s) ? HR_BAD : rx_surf_unlock(s); }
static D3D9_API cx_AddDirtyRect(IDirect3DCubeTexture9 *T, D3DCUBEMAP_FACES f, CONST RECT *r) { (void)T; (void)f; (void)r; return D3D_OK; }
static const IDirect3DCubeTexture9Vtbl v_cx = { cx_QI, cx_AddRef, cx_Release, cx_GetDevice, cx_SPD, cx_GPD, cx_FPD, cx_SetPrio, cx_GetPrio, cx_PreLoad, cx_GetType, cx_SetLOD, cx_GetLOD, cx_GetLevelCount, cx_SetAG, cx_GetAG, cx_GenMips,
    cx_GetLevelDesc, cx_GetCubeMapSurface, cx_LockRect, cx_UnlockRect, cx_AddDirtyRect };

/* ---- vertex and index buffers ------------------------------------------------------------ */
#define BF ((RXBUF *)T)
static HRESULT blk(RXBUF *b, UINT o, UINT n, void **p) { if (!p) return HR_BAD; if (o > b->size || n > b->size - o) { *p = NULL; return HR_BAD; } *p = b->p + o; b->locks++; return D3D_OK; }
UNK(vb, IDirect3DVertexBuffer9, &IID_IDirect3DVertexBuffer9, &IID_IDirect3DResource9, NULL) GDEV(vb, IDirect3DVertexBuffer9) PRIVD(vb, IDirect3DVertexBuffer9) PRIO(vb, IDirect3DVertexBuffer9, BF->prio)
static D3DRESOURCETYPE STDMETHODCALLTYPE vb_GetType(IDirect3DVertexBuffer9 *T) { (void)T; return (D3DRESOURCETYPE)6; }
static D3D9_API vb_Lock(IDirect3DVertexBuffer9 *T, UINT o, UINT n, void **p, DWORD f) { (void)f; return blk(BF, o, n, p); }
static D3D9_API vb_Unlock(IDirect3DVertexBuffer9 *T) { if (BF->locks) BF->locks--; return D3D_OK; }
static D3D9_API vb_GetDesc(IDirect3DVertexBuffer9 *T, D3DVERTEXBUFFER_DESC *o) { if (!o) return HR_BAD; o->Format = D3DFMT_VERTEXDATA; o->Type = (D3DRESOURCETYPE)6; o->Usage = BF->usage; o->Pool = (D3DPOOL)BF->pool; o->Size = BF->size; o->FVF = BF->fvf; return D3D_OK; }
static const IDirect3DVertexBuffer9Vtbl v_vb = { vb_QI, vb_AddRef, vb_Release, vb_GetDevice, vb_SPD, vb_GPD, vb_FPD, vb_SetPrio, vb_GetPrio, vb_PreLoad, vb_GetType, vb_Lock, vb_Unlock, vb_GetDesc };
UNK(ib, IDirect3DIndexBuffer9, &IID_IDirect3DIndexBuffer9, &IID_IDirect3DResource9, NULL) GDEV(ib, IDirect3DIndexBuffer9) PRIVD(ib, IDirect3DIndexBuffer9) PRIO(ib, IDirect3DIndexBuffer9, BF->prio)
static D3DRESOURCETYPE STDMETHODCALLTYPE ib_GetType(IDirect3DIndexBuffer9 *T) { (void)T; return D3DRTYPE_INDEXBUFFER; }
static D3D9_API ib_Lock(IDirect3DIndexBuffer9 *T, UINT o, UINT n, void **p, DWORD f) { (void)f; return blk(BF, o, n, p); }
static D3D9_API ib_Unlock(IDirect3DIndexBuffer9 *T) { if (BF->locks) BF->locks--; return D3D_OK; }
static D3D9_API ib_GetDesc(IDirect3DIndexBuffer9 *T, D3DINDEXBUFFER_DESC *o) { if (!o) return HR_BAD; o->Format = (D3DFORMAT)BF->fmt; o->Type = D3DRTYPE_INDEXBUFFER; o->Usage = BF->usage; o->Pool = (D3DPOOL)BF->pool; o->Size = BF->size; return D3D_OK; }
static const IDirect3DIndexBuffer9Vtbl v_ib = { ib_QI, ib_AddRef, ib_Release, ib_GetDevice, ib_SPD, ib_GPD, ib_FPD, ib_SetPrio, ib_GetPrio, ib_PreLoad, ib_GetType, ib_Lock, ib_Unlock, ib_GetDesc };

/* ---- vertex declarations ------------------------------------------------------------------- */
UNK(vd, IDirect3DVertexDeclaration9, &IID_IDirect3DVertexDeclaration9, NULL, NULL) GDEV(vd, IDirect3DVertexDeclaration9)
static const D3DVERTEXELEMENT9 g_end = { 0xFF, 0, 17, 0, 0, 0 };
static D3D9_API vd_GetDeclaration(IDirect3DVertexDeclaration9 *T, D3DVERTEXELEMENT9 *e, UINT *n)
{
    RXDECL *v = (RXDECL *)T;
    if (!n) return HR_BAD;
    *n = (UINT)v->n + 1; if (e) { memcpy(e, v->e, v->n * sizeof *e); e[v->n] = g_end; }
    return D3D_OK;
}
static const IDirect3DVertexDeclaration9Vtbl v_vd = { vd_QI, vd_AddRef, vd_Release, vd_GetDevice, vd_GetDeclaration };

/* ---- shaders (the work: dxsh.c, dxvs.c) ---------------------------------------------------- */
static HRESULT code(RXSH *s, void *p, UINT *n) { if (!n) return HR_BAD; if (p && *n < (UINT)s->nfn * 4) return HR_BAD; *n = (UINT)s->nfn * 4; if (p) memcpy(p, s->fn, *n); return D3D_OK; }
UNK(vs, IDirect3DVertexShader9, &IID_IDirect3DVertexShader9, NULL, NULL) GDEV(vs, IDirect3DVertexShader9)
static D3D9_API vs_GetFunction(IDirect3DVertexShader9 *T, void *p, UINT *n) { return code((RXSH *)T, p, n); }
static const IDirect3DVertexShader9Vtbl v_vs = { vs_QI, vs_AddRef, vs_Release, vs_GetDevice, vs_GetFunction };
UNK(ps, IDirect3DPixelShader9, &IID_IDirect3DPixelShader9, NULL, NULL) GDEV(ps, IDirect3DPixelShader9)
static D3D9_API ps_GetFunction(IDirect3DPixelShader9 *T, void *p, UINT *n) { return code((RXSH *)T, p, n); }
static const IDirect3DPixelShader9Vtbl v_ps = { ps_QI, ps_AddRef, ps_Release, ps_GetDevice, ps_GetFunction };

/* ---- state blocks ------------------------------------------------------------------------------ */
UNK(sb, IDirect3DStateBlock9, &IID_IDirect3DStateBlock9, NULL, NULL) GDEV(sb, IDirect3DStateBlock9)
static D3D9_API sb_Capture(IDirect3DStateBlock9 *T) { RXSBLK *b = (RXSBLK *)T; if (b->o.dev->rec) return HR_BAD; rx_capture(b->o.dev, b); return D3D_OK; }
static D3D9_API sb_Apply(IDirect3DStateBlock9 *T) { RXSBLK *b = (RXSBLK *)T; if (b->o.dev->rec) return HR_BAD; rx_apply(b->o.dev, b); return D3D_OK; }
static const IDirect3DStateBlock9Vtbl v_sb = { sb_QI, sb_AddRef, sb_Release, sb_GetDevice, sb_Capture, sb_Apply };

/* ---- queries: "is the device done?" (it always is), and how many pixels a shader of version 2 or later drew ---- */
typedef struct { RXOBJ o; D3DQUERYTYPE t; DWORD from, n; int open; } RXQU;
#define QU ((RXQU *)T)
UNK(qu, IDirect3DQuery9, &IID_IDirect3DQuery9, NULL, NULL) GDEV(qu, IDirect3DQuery9)
static D3DQUERYTYPE STDMETHODCALLTYPE qu_GetType(IDirect3DQuery9 *T) { return QU->t; }
static DWORD STDMETHODCALLTYPE qu_GetDataSize(IDirect3DQuery9 *T) { (void)T; return sizeof(BOOL); }
static D3D9_API qu_Issue(IDirect3DQuery9 *T, DWORD f) { if (QU->t == D3DQUERYTYPE_EVENT) return f == D3DISSUE_END ? D3D_OK : HR_BAD; if (f == D3DISSUE_BEGIN) { if (!QU->open) { QU->open = 1; rx_counting++; } QU->from = rx_drawn; } else if (f == D3DISSUE_END) { if (QU->open) { QU->open = 0; rx_counting--; QU->n = rx_drawn - QU->from; } } else return HR_BAD; QU->o.dev->dirty = 1; return D3D_OK; }
static D3D9_API qu_GetData(IDirect3DQuery9 *T, void *p, DWORD n, DWORD f) { (void)T; (void)f; if (p && n) { BOOL b = QU->t == D3DQUERYTYPE_EVENT ? TRUE : (BOOL)QU->n; memcpy(p, &b, n < sizeof b ? n : sizeof b); } return S_OK; }
static const IDirect3DQuery9Vtbl v_qu = { qu_QI, qu_AddRef, qu_Release, qu_GetDevice, qu_GetType, qu_GetDataSize, qu_Issue, qu_GetData };

/* ---- the swap chain -------------------------------------------------------------------------------- */
#define SW ((RXSWAP *)T)
static void dmode(D3DDISPLAYMODE *m, const RXDEV *d)
{
    if (d && d->sw && d->sw->full) { m->Width = (UINT)d->sw->w; m->Height = (UINT)d->sw->h; m->Format = (D3DFORMAT)(d->sw->fmt == RXF_A8R8G8B8 ? RXF_X8R8G8B8 : d->sw->fmt == RXF_A1R5G5B5 ? RXF_X1R5G5B5 : d->sw->fmt); }
    else { m->Width = (UINT)GetSystemMetrics(SM_CXSCREEN); m->Height = (UINT)GetSystemMetrics(SM_CYSCREEN); m->Format = (D3DFORMAT)rx_screen_fmt(); }
    m->RefreshRate = 60;
}
void rx_raster(D3DRASTER_STATUS *o)              /* where a 60 Hz beam would be */
{
    LARGE_INTEGER f, c; double t;
    if (!QueryPerformanceFrequency(&f) || !QueryPerformanceCounter(&c)) { f.QuadPart = 1000; c.QuadPart = GetTickCount(); }
    t = (double)c.QuadPart / (double)f.QuadPart * 60.0; t -= floor(t);
    o->ScanLine = (UINT)(t * 525); o->InVBlank = o->ScanLine >= 480; if (o->InVBlank) o->ScanLine = 0;
}
UNK(sw, IDirect3DSwapChain9, &IID_IDirect3DSwapChain9, NULL, NULL) GDEV(sw, IDirect3DSwapChain9)
static D3D9_API sw_Present(IDirect3DSwapChain9 *T, CONST RECT *s, CONST RECT *q, HWND w, CONST RGNDATA *g, DWORD f) { (void)g; (void)f; rx_swap_show(SW, s, q, w); return D3D_OK; }
static D3D9_API sw_GetFront(IDirect3DSwapChain9 *T, IDirect3DSurface9 *s) { return rx_front(SW->o.dev, (RXSURF *)s); }
static D3D9_API sw_GetBackBuffer(IDirect3DSwapChain9 *T, UINT i, D3DBACKBUFFER_TYPE t, IDirect3DSurface9 **o) { (void)t; if (!o) return HR_BAD; *o = NULL; if (i >= (UINT)SW->nbb) return HR_BAD; *o = (IDirect3DSurface9 *)SW->bb[i]; rx_addref(*o); return D3D_OK; }
static D3D9_API sw_GetRaster(IDirect3DSwapChain9 *T, D3DRASTER_STATUS *o) { (void)T; if (!o) return HR_BAD; rx_raster(o); return D3D_OK; }
static D3D9_API sw_GetMode(IDirect3DSwapChain9 *T, D3DDISPLAYMODE *m) { if (!m) return HR_BAD; dmode(m, SW->o.dev); return D3D_OK; }
static D3D9_API sw_GetPP(IDirect3DSwapChain9 *T, D3DPRESENT_PARAMETERS *p) { if (!p) return HR_BAD; *p = SW == SW->o.dev->sw ? SW->o.dev->pp : SW->pp; return D3D_OK; }
static const IDirect3DSwapChain9Vtbl v_sw = { sw_QI, sw_AddRef, sw_Release, sw_Present, sw_GetFront, sw_GetBackBuffer, sw_GetRaster, sw_GetMode, sw_GetDevice, sw_GetPP };

/* ---- the device --------------------------------------------------------------------------------------- */
#define ST (d->rec ? &d->rec->s : &d->s)
#define MK(f) if (d->rec) d->rec->m.f = 1; else d->dirty = 1
UNK(dv, IDirect3DDevice9, &IID_IDirect3DDevice9, NULL, NULL)
static D3D9_API dv_TestCoop(IDirect3DDevice9 *T) { (void)T; return D3D_OK; }
static UINT STDMETHODCALLTYPE dv_AvailTex(IDirect3DDevice9 *T) { MEMORYSTATUS m; (void)T; m.dwLength = sizeof m; GlobalMemoryStatus(&m); return m.dwAvailPhys > 0x10000000UL ? 0x10000000UL : m.dwAvailPhys & ~0xFFFFFUL; }
static D3D9_API dv_Evict(IDirect3DDevice9 *T) { (void)T; return D3D_OK; }
static D3D9_API dv_GetD3D(IDirect3DDevice9 *T, IDirect3D9 **o) { DEV(T); if (!o) return HR_BAD; *o = (IDirect3D9 *)d->d3d; rx_addref(*o); return D3D_OK; }
static D3D9_API dv_GetCaps(IDirect3DDevice9 *T, D3DCAPS9 *c) { DEV(T); if (!c) return HR_BAD; rx_caps(c); c->DeviceType = (D3DDEVTYPE)d->type; return D3D_OK; }
static D3D9_API dv_GetMode(IDirect3DDevice9 *T, UINT i, D3DDISPLAYMODE *m) { DEV(T); if (i || !m) return HR_BAD; dmode(m, d); return D3D_OK; }
static D3D9_API dv_GetCP(IDirect3DDevice9 *T, D3DDEVICE_CREATION_PARAMETERS *p) { DEV(T); if (!p) return HR_BAD; p->AdapterOrdinal = 0; p->DeviceType = (D3DDEVTYPE)d->type; p->hFocusWindow = d->focus; p->BehaviorFlags = d->behave; return D3D_OK; }
static D3D9_API dv_CurProps(IDirect3DDevice9 *T, UINT x, UINT y, IDirect3DSurface9 *s) { (void)T; (void)x; (void)y; (void)s; rx_once("a cursor made of a Direct3D surface"); return HR_BAD; }      /* (CursorCaps 0) */
static void STDMETHODCALLTYPE dv_CurPos(IDirect3DDevice9 *T, int x, int y, DWORD f) { (void)T; (void)f; rx_view_point(&x, &y); SetCursorPos(x, y); }
static BOOL STDMETHODCALLTYPE dv_ShowCur(IDirect3DDevice9 *T, BOOL b) { DEV(T); BOOL o = d->cursor; (void)b; return o; }
/* one more for another window (WPF: one for each 3D picture; editors with several views) */
static D3D9_API dv_AddSwap(IDirect3DDevice9 *T, D3DPRESENT_PARAMETERS *p, IDirect3DSwapChain9 **o)
{
    DEV(T); RXSWAP *s; HRESULT h;
    if (!p || !o) return HR_BAD;
    *o = NULL;
    if (!p->Windowed || d->sw->full || p->MultiSampleType > 1) return HR_BAD;              /* (there can be no second one beside a full screen) */
    s = (RXSWAP *)rx_obj(sizeof *s, RXO_SWAP, d, &v_sw); if (!s) return E_OUTOFMEMORY;
    h = rx_swap_init(d, s, p, d->focus, &v_sf);
    if (h != D3D_OK) { rx_release(s); return h; }
    *o = (IDirect3DSwapChain9 *)s;
    return D3D_OK;
}
static D3D9_API dv_GetSwap(IDirect3DDevice9 *T, UINT i, IDirect3DSwapChain9 **o) { DEV(T); if (!o) return HR_BAD; *o = NULL; if (i) return HR_BAD; *o = (IDirect3DSwapChain9 *)d->sw; rx_addref(*o); return D3D_OK; }
static UINT STDMETHODCALLTYPE dv_NumSwap(IDirect3DDevice9 *T) { (void)T; return 1; }
static D3D9_API dv_Reset(IDirect3DDevice9 *T, D3DPRESENT_PARAMETERS *p) { DEV(T); if (!p) return HR_BAD; return rx_dev_reset(d, p, &v_sf); }
static D3D9_API dv_Present(IDirect3DDevice9 *T, CONST RECT *s, CONST RECT *q, HWND w, CONST RGNDATA *g) { DEV(T); (void)g; rx_swap_show(d->sw, s, q, w); return D3D_OK; }
static D3D9_API dv_GetBB(IDirect3DDevice9 *T, UINT c, UINT i, D3DBACKBUFFER_TYPE t, IDirect3DSurface9 **o) { DEV(T); if (c) { if (o) *o = NULL; return HR_BAD; } return sw_GetBackBuffer((IDirect3DSwapChain9 *)d->sw, i, t, o); }
static D3D9_API dv_GetRaster(IDirect3DDevice9 *T, UINT c, D3DRASTER_STATUS *o) { (void)T; if (c || !o) return HR_BAD; rx_raster(o); return D3D_OK; }
static D3D9_API dv_Dialog(IDirect3DDevice9 *T, BOOL b) { (void)T; (void)b; return D3D_OK; }          /* (a GDI dialog is always possible) */
static void STDMETHODCALLTYPE dv_SetGamma(IDirect3DDevice9 *T, UINT c, DWORD f, CONST D3DGAMMARAMP *g) { DEV(T); (void)c; (void)f; rx_setgamma(d, g); }
static void STDMETHODCALLTYPE dv_GetGamma(IDirect3DDevice9 *T, UINT c, D3DGAMMARAMP *g) { DEV(T); int i; (void)c; if (!g) return; if (d->gamma) *g = *d->gamma; else for (i = 0; i < 256; i++) g->red[i] = g->green[i] = g->blue[i] = (WORD)(i * 257); }
static D3D9_API dv_MkTex(IDirect3DDevice9 *T, UINT w, UINT h, UINT n, DWORD u, D3DFORMAT f, D3DPOOL p, IDirect3DTexture9 **o, HANDLE *sh) { DEV(T); (void)sh; if (!o) return HR_BAD; return rx_tex_new(d, 0, w, h, n, u, f, p, &v_tx, (RXT **)o); }
static D3D9_API dv_MkVol(IDirect3DDevice9 *T, UINT w, UINT h, UINT z, UINT n, DWORD u, D3DFORMAT f, D3DPOOL p, IDirect3DVolumeTexture9 **o, HANDLE *sh) { DEV(T); (void)sh; if (!o) return HR_BAD; if (rx_smlevel < 20) { *o = NULL; rx_once("a volume texture"); return HR_BAD; } return rx_vol_new(d, w, h, z, n, u, f, p, &v_vx, (RXT **)o); }
static D3D9_API dv_MkCube(IDirect3DDevice9 *T, UINT w, UINT n, DWORD u, D3DFORMAT f, D3DPOOL p, IDirect3DCubeTexture9 **o, HANDLE *sh) { DEV(T); (void)sh; if (!o) return HR_BAD; return rx_tex_new(d, 1, w, w, n, u, f, p, &v_cx, (RXT **)o); }
static D3D9_API dv_MkVB(IDirect3DDevice9 *T, UINT n, DWORD u, DWORD fvf, D3DPOOL p, IDirect3DVertexBuffer9 **o, HANDLE *sh) { DEV(T); (void)sh; if (!o || !n) return HR_BAD; *o = (IDirect3DVertexBuffer9 *)rx_buf(d, RXO_VB, n, u, fvf, D3DFMT_VERTEXDATA, p, &v_vb); return *o ? D3D_OK : E_OUTOFMEMORY; }
static D3D9_API dv_MkIB(IDirect3DDevice9 *T, UINT n, DWORD u, D3DFORMAT f, D3DPOOL p, IDirect3DIndexBuffer9 **o, HANDLE *sh) { DEV(T); (void)sh; if (!o || !n || (f != D3DFMT_INDEX16 && f != D3DFMT_INDEX32)) return HR_BAD; *o = (IDirect3DIndexBuffer9 *)rx_buf(d, RXO_IB, n, u, 0, f, p, &v_ib); return *o ? D3D_OK : E_OUTOFMEMORY; }
static HRESULT mksurf(RXDEV *d, UINT w, UINT h, DWORD f, DWORD u, DWORD p, int lockable, IDirect3DSurface9 **o)
{
    if (!o) return HR_BAD;
    *o = NULL; if (!w || !h || w > 4096 || h > 4096) return HR_BAD;
    *o = (IDirect3DSurface9 *)rx_surf(d, f, w, h, u, p, lockable, &v_sf);
    return *o ? D3D_OK : D3DERR_OUTOFVIDEOMEMORY;
}
static D3D9_API dv_MkRT(IDirect3DDevice9 *T, UINT w, UINT h, D3DFORMAT f, D3DMULTISAMPLE_TYPE m, DWORD q, BOOL l, IDirect3DSurface9 **o, HANDLE *sh) { DEV(T); (void)q; (void)sh; if (m > 1 || !rx_can_target(f)) { if (o) *o = NULL; return HR_BAD; } return mksurf(d, w, h, f, D3DUSAGE_RENDERTARGET, D3DPOOL_DEFAULT, l, o); }
static D3D9_API dv_MkDS(IDirect3DDevice9 *T, UINT w, UINT h, D3DFORMAT f, D3DMULTISAMPLE_TYPE m, DWORD q, BOOL b, IDirect3DSurface9 **o, HANDLE *sh) { DEV(T); (void)q; (void)b; (void)sh; if (m > 1 || !rx_isdepth(f)) { if (o) *o = NULL; return HR_BAD; } return mksurf(d, w, h, f, D3DUSAGE_DEPTHSTENCIL, D3DPOOL_DEFAULT, 0, o); }
static D3D9_API dv_UpdSurf(IDirect3DDevice9 *T, IDirect3DSurface9 *s, CONST RECT *r, IDirect3DSurface9 *q, CONST POINT *p)
{
    RXSURF *a = (RXSURF *)s, *b = (RXSURF *)q; RECT x, y; (void)T;
    if (!a || !b || a->pool != D3DPOOL_SYSTEMMEM || b->pool != D3DPOOL_DEFAULT || a->l->fmt != b->l->fmt) return HR_BAD;
    if (r) x = *r; else SetRect(&x, 0, 0, a->l->w, a->l->h);
    y = x; OffsetRect(&y, (p ? p->x : 0) - x.left, (p ? p->y : 0) - x.top);
    return rx_blt(b->l, &y, a->l, &x, RX_FLT_POINT);
}
static D3D9_API dv_UpdTex(IDirect3DDevice9 *T, IDirect3DBaseTexture9 *s, IDirect3DBaseTexture9 *q) { RXT *a = (RXT *)s, *b = (RXT *)q; (void)T; if (!a || !b || a->pool != D3DPOOL_SYSTEMMEM || b->pool != D3DPOOL_DEFAULT) return HR_BAD; return rx_tex_update(a, b); }
static D3D9_API dv_GetRTData(IDirect3DDevice9 *T, IDirect3DSurface9 *s, IDirect3DSurface9 *q)
{
    RXSURF *a = (RXSURF *)s, *b = (RXSURF *)q; (void)T;
    if (!a || !b || b->pool != D3DPOOL_SYSTEMMEM || a->l->fmt != b->l->fmt || a->l->w != b->l->w || a->l->h != b->l->h) return HR_BAD;
    return rx_blt(b->l, NULL, a->l, NULL, RX_FLT_POINT);
}
static D3D9_API dv_GetFront(IDirect3DDevice9 *T, UINT c, IDirect3DSurface9 *s) { DEV(T); return c ? HR_BAD : rx_front(d, (RXSURF *)s); }
static D3D9_API dv_Stretch(IDirect3DDevice9 *T, IDirect3DSurface9 *s, CONST RECT *r, IDirect3DSurface9 *q, CONST RECT *p, D3DTEXTUREFILTERTYPE f)
{
    RXSURF *a = (RXSURF *)s, *b = (RXSURF *)q; (void)T;
    if (!a || !b || a->pool != D3DPOOL_DEFAULT || b->pool != D3DPOOL_DEFAULT) return HR_BAD;
    return rx_blt(b->l, p, a->l, r, f == D3DTEXF_LINEAR ? RX_FLT_LINEAR : RX_FLT_POINT);
}
static D3D9_API dv_ColorFill(IDirect3DDevice9 *T, IDirect3DSurface9 *s, CONST RECT *r, D3DCOLOR c) { RXSURF *a = (RXSURF *)s; RECT q; (void)T; if (!a || rx_isdepth(a->l->fmt) || !rx_fmt(a->l->fmt)) return HR_BAD; if (r) q = *r; else SetRect(&q, 0, 0, a->l->w, a->l->h); rx_clear(a->l, NULL, &q, 1, c, 0, 0); return D3D_OK; }
static D3D9_API dv_MkOff(IDirect3DDevice9 *T, UINT w, UINT h, D3DFORMAT f, D3DPOOL p, IDirect3DSurface9 **o, HANDLE *sh) { DEV(T); (void)sh; if (p == D3DPOOL_MANAGED || !rx_can_texture(f)) { if (o) *o = NULL; return HR_BAD; } return mksurf(d, w, h, f, 0, p, 1, o); }
static D3D9_API dv_SetRT(IDirect3DDevice9 *T, DWORD i, IDirect3DSurface9 *s)
{
    DEV(T); RXSURF *a = (RXSURF *)s;
    if (i) { if (i > 3 || (a && (rx_smlevel < 20 || !(a->usage & D3DUSAGE_RENDERTARGET)))) return HR_BAD; rx_bind((RXOBJ **)&d->rtx[i - 1], (RXOBJ *)a); d->dirty = 1; return D3D_OK; }
    if (!a || !(a->usage & D3DUSAGE_RENDERTARGET)) return HR_BAD;
    rx_bind((RXOBJ **)&d->rt, a->tex ? &a->o : &a->o); d->dirty = 1;
    memset(&d->s.vp, 0, sizeof d->s.vp); d->s.vp.Width = (DWORD)a->l->w; d->s.vp.Height = (DWORD)a->l->h; d->s.vp.MaxZ = 1.0f; SetRect(&d->s.sc, 0, 0, a->l->w, a->l->h);
    return D3D_OK;
}
static D3D9_API dv_GetRT(IDirect3DDevice9 *T, DWORD i, IDirect3DSurface9 **o) { DEV(T); if (!o) return HR_BAD; *o = NULL; if (i >= 4) return HR_BAD; if (i) { if (!d->rtx[i - 1]) return D3DERR_NOTFOUND; *o = (IDirect3DSurface9 *)d->rtx[i - 1]; rx_addref(*o); return D3D_OK; } *o = (IDirect3DSurface9 *)d->rt; rx_addref(*o); return D3D_OK; }
static D3D9_API dv_SetDS(IDirect3DDevice9 *T, IDirect3DSurface9 *s) { DEV(T); RXSURF *a = (RXSURF *)s; if (a && !(a->usage & D3DUSAGE_DEPTHSTENCIL)) return HR_BAD; rx_bind((RXOBJ **)&d->ds, (RXOBJ *)a); d->dirty = 1; return D3D_OK; }
static D3D9_API dv_GetDS(IDirect3DDevice9 *T, IDirect3DSurface9 **o) { DEV(T); if (!o) return HR_BAD; *o = (IDirect3DSurface9 *)d->ds; if (!d->ds) return D3DERR_NOTFOUND; rx_addref(*o); return D3D_OK; }
static D3D9_API dv_Begin(IDirect3DDevice9 *T) { DEV(T); if (d->scene) return HR_BAD; d->scene = 1; return D3D_OK; }
static D3D9_API dv_End(IDirect3DDevice9 *T) { DEV(T); if (!d->scene) return HR_BAD; d->scene = 0; return D3D_OK; }
static D3D9_API dv_Clear(IDirect3DDevice9 *T, DWORD n, CONST D3DRECT *r, DWORD f, D3DCOLOR c, float z, DWORD s) { DEV(T); return rx_clearcall(d, n, r, f, c, z, s); }
static D3D9_API dv_SetXf(IDirect3DDevice9 *T, D3DTRANSFORMSTATETYPE s, CONST D3DMATRIX *m) { DEV(T); return rx_xf(d, s, m, 0); }
static D3D9_API dv_GetXf(IDirect3DDevice9 *T, D3DTRANSFORMSTATETYPE s, D3DMATRIX *m) { DEV(T); int i = rx_xfi(s); if (!m || i < 0) return HR_BAD; *m = d->s.xf[i]; return D3D_OK; }
static D3D9_API dv_MulXf(IDirect3DDevice9 *T, D3DTRANSFORMSTATETYPE s, CONST D3DMATRIX *m) { DEV(T); return rx_xf(d, s, m, 1); }
static D3D9_API dv_SetVP(IDirect3DDevice9 *T, CONST D3DVIEWPORT9 *v) { DEV(T); if (!v) return HR_BAD; ST->vp = *v; MK(vp); return D3D_OK; }
static D3D9_API dv_GetVP(IDirect3DDevice9 *T, D3DVIEWPORT9 *v) { DEV(T); if (!v) return HR_BAD; *v = d->s.vp; return D3D_OK; }
static D3D9_API dv_SetMat(IDirect3DDevice9 *T, CONST D3DMATERIAL9 *m) { DEV(T); if (!m) return HR_BAD; ST->mat = *m; MK(mat); return D3D_OK; }
static D3D9_API dv_GetMat(IDirect3DDevice9 *T, D3DMATERIAL9 *m) { DEV(T); if (!m) return HR_BAD; *m = d->s.mat; return D3D_OK; }
static D3D9_API dv_SetLight(IDirect3DDevice9 *T, DWORD i, CONST D3DLIGHT9 *l) { DEV(T); RXLIGHT *q; if (!l || l->Type < D3DLIGHT_POINT || l->Type > D3DLIGHT_DIRECTIONAL) return HR_BAD; q = rx_light(ST, i, 1); if (!q) return HR_BAD; q->l = *l; MK(lt); return D3D_OK; }
static D3D9_API dv_GetLight(IDirect3DDevice9 *T, DWORD i, D3DLIGHT9 *l) { DEV(T); RXLIGHT *q = rx_light(&d->s, i, 0); if (!l || !q) return HR_BAD; *l = q->l; return D3D_OK; }
static D3D9_API dv_LightOn(IDirect3DDevice9 *T, DWORD i, BOOL b) { DEV(T); RXLIGHT *q = rx_light(ST, i, 1); if (!q) return HR_BAD; q->on = b != 0; MK(lt); return D3D_OK; }
static D3D9_API dv_GetLightOn(IDirect3DDevice9 *T, DWORD i, BOOL *b) { DEV(T); RXLIGHT *q = rx_light(&d->s, i, 0); if (!b || !q) return HR_BAD; *b = q->on ? 128 : 0; return D3D_OK; }
static D3D9_API dv_SetClip(IDirect3DDevice9 *T, DWORD i, CONST float *p) { DEV(T); if (i >= 6 || !p) return HR_BAD; memcpy(ST->clip[i], p, 16); MK(clip[i]); return D3D_OK; }
static D3D9_API dv_GetClip(IDirect3DDevice9 *T, DWORD i, float *p) { DEV(T); if (i >= 6 || !p) return HR_BAD; memcpy(p, d->s.clip[i], 16); return D3D_OK; }
static D3D9_API dv_SetRS(IDirect3DDevice9 *T, D3DRENDERSTATETYPE s, DWORD v) { DEV(T); rx_rs(d, s, v); return D3D_OK; }
static D3D9_API dv_GetRS(IDirect3DDevice9 *T, D3DRENDERSTATETYPE s, DWORD *v) { DEV(T); if (!v || (DWORD)s >= 210) return HR_BAD; *v = d->s.rs[s]; return D3D_OK; }
static D3D9_API dv_MkSB(IDirect3DDevice9 *T, D3DSTATEBLOCKTYPE t, IDirect3DStateBlock9 **o)
{
    DEV(T); RXSBLK *b;
    if (!o || t < 1 || t > 3 || d->rec) return HR_BAD;
    *o = NULL; b = (RXSBLK *)rx_obj(sizeof *b, RXO_SBLK, d, &v_sb); if (!b) return E_OUTOFMEMORY;
    rx_mask_type(&b->m, t); rx_capture(d, b); *o = (IDirect3DStateBlock9 *)b;
    return D3D_OK;
}
static D3D9_API dv_BeginSB(IDirect3DDevice9 *T) { DEV(T); if (d->rec) return HR_BAD; d->rec = (RXSBLK *)rx_obj(sizeof *d->rec, RXO_SBLK, d, &v_sb); return d->rec ? D3D_OK : E_OUTOFMEMORY; }
static D3D9_API dv_EndSB(IDirect3DDevice9 *T, IDirect3DStateBlock9 **o) { DEV(T); if (!o || !d->rec) return HR_BAD; *o = (IDirect3DStateBlock9 *)d->rec; d->rec = NULL; return D3D_OK; }
static D3D9_API dv_SetCS(IDirect3DDevice9 *T, CONST D3DCLIPSTATUS9 *c) { (void)T; return c ? D3D_OK : HR_BAD; }
static D3D9_API dv_GetCS(IDirect3DDevice9 *T, D3DCLIPSTATUS9 *c) { (void)T; if (!c) return HR_BAD; c->ClipUnion = 0; c->ClipIntersection = 0xFFFFFFFFUL; return D3D_OK; }
static int smpi(DWORD i) { return i < 16 ? (int)i : i >= 256 && i <= 260 ? (int)i - 240 : -1; }
static D3D9_API dv_GetTex(IDirect3DDevice9 *T, DWORD i, IDirect3DBaseTexture9 **o) { DEV(T); int k = smpi(i); if (!o) return HR_BAD; *o = NULL; if (k < 0) return HR_BAD; *o = (IDirect3DBaseTexture9 *)d->s.tex[k]; if (*o) rx_addref(*o); return D3D_OK; }
static D3D9_API dv_SetTex(IDirect3DDevice9 *T, DWORD i, IDirect3DBaseTexture9 *t) { DEV(T); int k = smpi(i); if (k < 0) return D3D_OK; rx_tex(d, (DWORD)k, (RXT *)t); return D3D_OK; }
static D3D9_API dv_GetTSS(IDirect3DDevice9 *T, DWORD i, D3DTEXTURESTAGESTATETYPE s, DWORD *v) { DEV(T); if (!v || i >= 8 || (DWORD)s >= 33) return HR_BAD; *v = d->s.tss[i][s]; return D3D_OK; }
static D3D9_API dv_SetTSS(IDirect3DDevice9 *T, DWORD i, D3DTEXTURESTAGESTATETYPE s, DWORD v) { DEV(T); rx_tss(d, i, s, v); return D3D_OK; }
static D3D9_API dv_GetSmp(IDirect3DDevice9 *T, DWORD i, D3DSAMPLERSTATETYPE s, DWORD *v) { DEV(T); int k = smpi(i); if (!v || k < 0 || (DWORD)s >= 14) return HR_BAD; *v = d->s.smp[k][s]; return D3D_OK; }
static D3D9_API dv_SetSmp(IDirect3DDevice9 *T, DWORD i, D3DSAMPLERSTATETYPE s, DWORD v) { DEV(T); int k = smpi(i); if (k >= 0) rx_smp(d, (DWORD)k, s, v); return D3D_OK; }
static D3D9_API dv_Validate(IDirect3DDevice9 *T, DWORD *n) { DEV(T); HRESULT h = rx_validate(d); if (n && h == D3D_OK) *n = 1; return h; }
static D3D9_API dv_SetPal(IDirect3DDevice9 *T, UINT n, CONST PALETTEENTRY *e) { DEV(T); return rx_setpal(d, n, e); }
static D3D9_API dv_GetPal(IDirect3DDevice9 *T, UINT n, PALETTEENTRY *e) { DEV(T); if (!e || n >= (UINT)d->npal || !d->pals[n]) return HR_BAD; memcpy(e, d->pals[n]->e, 1024); return D3D_OK; }
static D3D9_API dv_SetCurPal(IDirect3DDevice9 *T, UINT n) { DEV(T); return rx_palette(d, n); }
static D3D9_API dv_GetCurPal(IDirect3DDevice9 *T, UINT *n) { DEV(T); if (!n) return HR_BAD; *n = (UINT)d->curpal; return D3D_OK; }
static D3D9_API dv_SetScis(IDirect3DDevice9 *T, CONST RECT *r) { DEV(T); if (!r) return HR_BAD; ST->sc = *r; MK(sc); return D3D_OK; }
static D3D9_API dv_GetScis(IDirect3DDevice9 *T, RECT *r) { DEV(T); if (!r) return HR_BAD; *r = d->s.sc; return D3D_OK; }
static D3D9_API dv_SetSVP(IDirect3DDevice9 *T, BOOL b) { (void)T; (void)b; return D3D_OK; }
static BOOL STDMETHODCALLTYPE dv_GetSVP(IDirect3DDevice9 *T) { (void)T; return TRUE; }
static D3D9_API dv_SetNP(IDirect3DDevice9 *T, float f) { (void)T; return f > 1.0f ? HR_BAD : D3D_OK; }
static float STDMETHODCALLTYPE dv_GetNP(IDirect3DDevice9 *T) { (void)T; return 0.0f; }
static D3D9_API dv_Draw(IDirect3DDevice9 *T, D3DPRIMITIVETYPE p, UINT s, UINT n) { DEV(T); return rx_drawcall(d, p, n, s, 0, 0, NULL, 0, NULL, 0); }
static D3D9_API dv_DrawI(IDirect3DDevice9 *T, D3DPRIMITIVETYPE p, INT b, UINT mi, UINT nv, UINT s, UINT n) { DEV(T); (void)mi; (void)nv; return rx_drawcall(d, p, n, s, b, 1, NULL, 0, NULL, 0); }
static void noup(RXDEV *d) { rx_bind((RXOBJ **)&d->s.str[0].b, NULL); d->s.str[0].off = d->s.str[0].stride = 0; }      /* (as documented) */
static D3D9_API dv_DrawUP(IDirect3DDevice9 *T, D3DPRIMITIVETYPE p, UINT n, CONST void *v, UINT st) { DEV(T); HRESULT h; if (!v || !st) return HR_BAD; h = rx_drawcall(d, p, n, 0, 0, 0, v, st, NULL, 0); noup(d); return h; }
static D3D9_API dv_DrawIUP(IDirect3DDevice9 *T, D3DPRIMITIVETYPE p, UINT mi, UINT nv, UINT n, CONST void *ix, D3DFORMAT f, CONST void *v, UINT st) { DEV(T); HRESULT h; (void)mi; (void)nv; if (!v || !ix || !st) return HR_BAD; h = rx_drawcall(d, p, n, 0, 0, 1, v, st, ix, f == D3DFMT_INDEX32 ? 4 : 2); noup(d); rx_bind((RXOBJ **)&d->s.ib, NULL); return h; }
static D3D9_API dv_ProcV(IDirect3DDevice9 *T, UINT a, UINT b, UINT n, IDirect3DVertexBuffer9 *o, IDirect3DVertexDeclaration9 *v, DWORD f) { (void)T; (void)a; (void)b; (void)n; (void)o; (void)v; (void)f; rx_once("ProcessVertices"); return HR_BAD; }
static D3D9_API dv_MkDecl(IDirect3DDevice9 *T, CONST D3DVERTEXELEMENT9 *e, IDirect3DVertexDeclaration9 **o)
{
    DEV(T); int n = 0;
    if (!e || !o) return HR_BAD;
    *o = NULL;
    while (n < 65 && e[n].Stream != 0xFF) { if (e[n].Type > 16 || (e[n].Offset & 3)) return E_FAIL; n++; }
    if (n > 64) return HR_BAD;
    *o = (IDirect3DVertexDeclaration9 *)rx_decl(d, e, n, 0, &v_vd);
    return *o ? D3D_OK : E_OUTOFMEMORY;
}
static D3D9_API dv_SetDecl(IDirect3DDevice9 *T, IDirect3DVertexDeclaration9 *v) { DEV(T); rx_bind((RXOBJ **)&ST->decl, (RXOBJ *)v); ST->fvf = v ? ((RXDECL *)v)->fvf : 0; MK(decl); return D3D_OK; }
static D3D9_API dv_GetDecl(IDirect3DDevice9 *T, IDirect3DVertexDeclaration9 **o) { DEV(T); if (!o) return HR_BAD; *o = (IDirect3DVertexDeclaration9 *)d->s.decl; if (*o) rx_addref(*o); return D3D_OK; }
static D3D9_API dv_SetFVF(IDirect3DDevice9 *T, DWORD f) { DEV(T); return f ? rx_fvf(d, f, &v_vd) : D3D_OK; }
static D3D9_API dv_GetFVF(IDirect3DDevice9 *T, DWORD *f) { DEV(T); if (!f) return HR_BAD; *f = d->s.fvf; return D3D_OK; }
static D3D9_API dv_MkVS(IDirect3DDevice9 *T, CONST DWORD *f, IDirect3DVertexShader9 **o) { DEV(T); RXSH *s; HRESULT h; if (!f || !o) return HR_BAD; *o = NULL; h = rx_sh_new(d, 0, f, &v_vs, &s); if (h == D3D_OK) *o = (IDirect3DVertexShader9 *)s; return h; }
static D3D9_API dv_SetVS(IDirect3DDevice9 *T, IDirect3DVertexShader9 *s) { DEV(T); rx_bind(&ST->vs, (RXOBJ *)s); MK(vs); return D3D_OK; }
static D3D9_API dv_GetVS(IDirect3DDevice9 *T, IDirect3DVertexShader9 **o) { DEV(T); if (!o) return HR_BAD; *o = (IDirect3DVertexShader9 *)d->s.vs; if (*o) rx_addref(*o); return D3D_OK; }
#define CONSTS(NAME, TY, CTY, F, N, W) \
    static D3D9_API dv_Set##NAME(IDirect3DDevice9 *T, UINT s, CONST CTY *v, UINT n) { DEV(T); UINT i; if (!v || s + n > N) return HR_BAD; memcpy((TY *)ST->F + s * W, v, n * W * sizeof(TY)); for (i = 0; i < n; i++) { MK(F[s + i]); } return D3D_OK; } \
    static D3D9_API dv_Get##NAME(IDirect3DDevice9 *T, UINT s, CTY *v, UINT n) { DEV(T); if (!v || s + n > N) return HR_BAD; memcpy(v, (TY *)d->s.F + s * W, n * W * sizeof(TY)); return D3D_OK; }
CONSTS(VCF, float, float, vc, 256, 4) CONSTS(VCI, int, int, vi, 16, 4) CONSTS(VCB, BOOL, BOOL, vb, 16, 1) CONSTS(PCF, float, float, pc, 224, 4) CONSTS(PCI, int, int, pi, 16, 4) CONSTS(PCB, BOOL, BOOL, pb, 16, 1)
static D3D9_API dv_SetStr(IDirect3DDevice9 *T, UINT i, IDirect3DVertexBuffer9 *b, UINT o, UINT st) { DEV(T); if (i >= 16) return HR_BAD; rx_bind((RXOBJ **)&ST->str[i].b, (RXOBJ *)b); ST->str[i].off = o; ST->str[i].stride = st; MK(str[i]); return D3D_OK; }
static D3D9_API dv_GetStr(IDirect3DDevice9 *T, UINT i, IDirect3DVertexBuffer9 **b, UINT *o, UINT *st) { DEV(T); if (!b || i >= 16) return HR_BAD; *b = (IDirect3DVertexBuffer9 *)d->s.str[i].b; if (*b) rx_addref(*b); if (o) *o = d->s.str[i].off; if (st) *st = d->s.str[i].stride; return D3D_OK; }
static D3D9_API dv_SetFreq(IDirect3DDevice9 *T, UINT i, UINT f) { DEV(T); if (i >= 16 || !(f & 0x7FFFFFUL)) return HR_BAD; if ((f >> 30) == 3 || (!i && (f >> 30) == 2)) return HR_BAD; ST->str[i].freq = f; MK(str[i]); return D3D_OK; }
static D3D9_API dv_GetFreq(IDirect3DDevice9 *T, UINT i, UINT *f) { DEV(T); if (i >= 16 || !f) return HR_BAD; *f = d->s.str[i].freq; return D3D_OK; }
static D3D9_API dv_SetIB(IDirect3DDevice9 *T, IDirect3DIndexBuffer9 *b) { DEV(T); rx_bind((RXOBJ **)&ST->ib, (RXOBJ *)b); MK(ib); return D3D_OK; }
static D3D9_API dv_GetIB(IDirect3DDevice9 *T, IDirect3DIndexBuffer9 **o) { DEV(T); if (!o) return HR_BAD; *o = (IDirect3DIndexBuffer9 *)d->s.ib; if (*o) rx_addref(*o); return D3D_OK; }
static D3D9_API dv_MkPS(IDirect3DDevice9 *T, CONST DWORD *f, IDirect3DPixelShader9 **o) { DEV(T); RXSH *s; HRESULT h; if (!f || !o) return HR_BAD; *o = NULL; h = rx_sh_new(d, 1, f, &v_ps, &s); if (h == D3D_OK) *o = (IDirect3DPixelShader9 *)s; return h; }
static D3D9_API dv_SetPS(IDirect3DDevice9 *T, IDirect3DPixelShader9 *s) { DEV(T); rx_bind(&ST->ps, (RXOBJ *)s); MK(ps); return D3D_OK; }
static D3D9_API dv_GetPS(IDirect3DDevice9 *T, IDirect3DPixelShader9 **o) { DEV(T); if (!o) return HR_BAD; *o = (IDirect3DPixelShader9 *)d->s.ps; if (*o) rx_addref(*o); return D3D_OK; }
static D3D9_API dv_RectP(IDirect3DDevice9 *T, UINT h, CONST float *s, CONST D3DRECTPATCH_INFO *i) { (void)T; (void)h; (void)s; (void)i; return HR_BAD; }
static D3D9_API dv_TriP(IDirect3DDevice9 *T, UINT h, CONST float *s, CONST D3DTRIPATCH_INFO *i) { (void)T; (void)h; (void)s; (void)i; return HR_BAD; }
static D3D9_API dv_DelP(IDirect3DDevice9 *T, UINT h) { (void)T; (void)h; return HR_BAD; }
static D3D9_API dv_MkQ(IDirect3DDevice9 *T, D3DQUERYTYPE t, IDirect3DQuery9 **o)
{
    DEV(T);
    if (t != D3DQUERYTYPE_EVENT && t != D3DQUERYTYPE_OCCLUSION) { if (o) *o = NULL; return D3DERR_NOTAVAILABLE; }
    if (!o) return D3D_OK;
    *o = (IDirect3DQuery9 *)rx_obj(sizeof(RXQU), RXO_QUERY, d, &v_qu); if (*o) ((RXQU *)*o)->t = t;
    return *o ? D3D_OK : E_OUTOFMEMORY;
}
static const IDirect3DDevice9Vtbl v_dv = { dv_QI, dv_AddRef, dv_Release, dv_TestCoop, dv_AvailTex, dv_Evict, dv_GetD3D, dv_GetCaps, dv_GetMode, dv_GetCP, dv_CurProps, dv_CurPos, dv_ShowCur, dv_AddSwap, dv_GetSwap, dv_NumSwap,
    dv_Reset, dv_Present, dv_GetBB, dv_GetRaster, dv_Dialog, dv_SetGamma, dv_GetGamma, dv_MkTex, dv_MkVol, dv_MkCube, dv_MkVB, dv_MkIB, dv_MkRT, dv_MkDS, dv_UpdSurf, dv_UpdTex, dv_GetRTData, dv_GetFront, dv_Stretch, dv_ColorFill,
    dv_MkOff, dv_SetRT, dv_GetRT, dv_SetDS, dv_GetDS, dv_Begin, dv_End, dv_Clear, dv_SetXf, dv_GetXf, dv_MulXf, dv_SetVP, dv_GetVP, dv_SetMat, dv_GetMat, dv_SetLight, dv_GetLight, dv_LightOn, dv_GetLightOn, dv_SetClip, dv_GetClip,
    dv_SetRS, dv_GetRS, dv_MkSB, dv_BeginSB, dv_EndSB, dv_SetCS, dv_GetCS, dv_GetTex, dv_SetTex, dv_GetTSS, dv_SetTSS, dv_GetSmp, dv_SetSmp, dv_Validate, dv_SetPal, dv_GetPal, dv_SetCurPal, dv_GetCurPal, dv_SetScis, dv_GetScis,
    dv_SetSVP, dv_GetSVP, dv_SetNP, dv_GetNP, dv_Draw, dv_DrawI, dv_DrawUP, dv_DrawIUP, dv_ProcV, dv_MkDecl, dv_SetDecl, dv_GetDecl, dv_SetFVF, dv_GetFVF, dv_MkVS, dv_SetVS, dv_GetVS, dv_SetVCF, dv_GetVCF, dv_SetVCI, dv_GetVCI,
    dv_SetVCB, dv_GetVCB, dv_SetStr, dv_GetStr, dv_SetFreq, dv_GetFreq, dv_SetIB, dv_GetIB, dv_MkPS, dv_SetPS, dv_GetPS, dv_SetPCF, dv_GetPCF, dv_SetPCI, dv_GetPCI, dv_SetPCB, dv_GetPCB, dv_RectP, dv_TriP, dv_DelP, dv_MkQ };

/* ---- IDirect3D9 ---------------------------------------------------------------------------------------- */
UNK(d9, IDirect3D9, &IID_IDirect3D9, NULL, NULL)
/* A program may bring a software rasteriser of its own (D3DDEVTYPE_SW): WPF does, for its
 * 3D pictures (RGB9RAST_2.DLL of the .NET Framework 3.0's set-up).  Direct3D here is one
 * already, so once a rasteriser is registered that device type is the same as the usual one;
 * the program's own is not called. */
static LONG g_sw9;
#define DTYPE9(t) ((t) == D3DDEVTYPE_HAL || ((t) == D3DDEVTYPE_SW && g_sw9))
static D3D9_API d9_RegSW(IDirect3D9 *T, void *f) { (void)T; if (!f) return HR_BAD; InterlockedExchange(&g_sw9, 1); rx_once("a software rasteriser of the program's: ours is used"); return D3D_OK; }
/* RGB9RAST.DLL's one function, for programs that must have such a rasteriser to hand over (rexcore.c): of no use to another Direct3D */
HRESULT WINAPI rxe_D3D9GetSWInfo(void *caps, void *calls, DWORD *n, void **list) { (void)caps; (void)calls; (void)n; (void)list; return D3DERR_NOTAVAILABLE; }
static UINT STDMETHODCALLTYPE d9_Count(IDirect3D9 *T) { (void)T; return 1; }
void rx_ident(char *driver, char *desc, DWORD *ver)           /* (512 characters each) */
{
    lstrcpyA(driver, "REXDX.DLL"); lstrcpyA(desc, "RetroExtender software Direct3D"); ver[0] = 0x00010000UL; ver[1] = 0x00010000UL;
}
static D3D9_API d9_Ident(IDirect3D9 *T, UINT a, DWORD f, D3DADAPTER_IDENTIFIER9 *i)
{
    static const GUID g = { 0x52455844, 0x5801, 0x4d33, { 0x90, 0x01, 'r', 'e', 'x', 'd', 'x', 1 } }; (void)T; (void)f;
    if (a || !i) return HR_BAD;
    memset(i, 0, sizeof *i); rx_ident(i->Driver, i->Description, (DWORD *)&i->DriverVersion); lstrcpyA(i->DeviceName, "\\\\.\\DISPLAY1"); i->DeviceIdentifier = g;
    return D3D_OK;
}
static UINT STDMETHODCALLTYPE d9_ModeCount(IDirect3D9 *T, UINT a, D3DFORMAT f) { int n = 0, w, h; (void)T; if (a || !adapter_fmt(f)) return 0; while (rx_mode(n, &w, &h)) n++; return (UINT)n; }
static D3D9_API d9_Modes(IDirect3D9 *T, UINT a, D3DFORMAT f, UINT i, D3DDISPLAYMODE *m) { int w, h; (void)T; if (a || !m || !adapter_fmt(f) || !rx_mode((int)i, &w, &h)) return HR_BAD; m->Width = (UINT)w; m->Height = (UINT)h; m->RefreshRate = 60; m->Format = f; return D3D_OK; }
static D3D9_API d9_Mode(IDirect3D9 *T, UINT a, D3DDISPLAYMODE *m) { (void)T; if (a || !m) return HR_BAD; dmode(m, NULL); return D3D_OK; }
static D3D9_API d9_ChkType(IDirect3D9 *T, UINT a, D3DDEVTYPE t, D3DFORMAT f, D3DFORMAT b, BOOL w) { (void)T; (void)w; if (a) return HR_BAD; return DTYPE9(t) && adapter_fmt(f) && (rx_can_target(b) || (w && b == D3DFMT_UNKNOWN)) ? D3D_OK : D3DERR_NOTAVAILABLE; }
static D3D9_API d9_ChkFmt(IDirect3D9 *T, UINT a, D3DDEVTYPE t, D3DFORMAT f, DWORD u, D3DRESOURCETYPE r, D3DFORMAT c) { (void)T; if (a) return HR_BAD; return DTYPE9(t) && adapter_fmt(f) ? rx_checkfmt(u, r, c) : D3DERR_NOTAVAILABLE; }
static D3D9_API d9_ChkMS(IDirect3D9 *T, UINT a, D3DDEVTYPE t, D3DFORMAT f, BOOL w, D3DMULTISAMPLE_TYPE m, DWORD *q) { (void)T; (void)f; (void)w; if (a) return HR_BAD; if (q) *q = m == D3DMULTISAMPLE_NONE; return DTYPE9(t) && m == D3DMULTISAMPLE_NONE ? D3D_OK : D3DERR_NOTAVAILABLE; }
static D3D9_API d9_ChkDS(IDirect3D9 *T, UINT a, D3DDEVTYPE t, D3DFORMAT f, D3DFORMAT r, D3DFORMAT z) { (void)T; (void)f; if (a) return HR_BAD; return DTYPE9(t) && rx_can_target(r) && rx_isdepth(z) ? D3D_OK : D3DERR_NOTAVAILABLE; }
static D3D9_API d9_ChkConv(IDirect3D9 *T, UINT a, D3DDEVTYPE t, D3DFORMAT s, D3DFORMAT q) { (void)T; if (a) return HR_BAD; return DTYPE9(t) && rx_can_target(q) && rx_can_target(s) ? D3D_OK : D3DERR_NOTAVAILABLE; }
static D3D9_API d9_Caps(IDirect3D9 *T, UINT a, D3DDEVTYPE t, D3DCAPS9 *c) { (void)T; if (a || !c) return HR_BAD; if (!DTYPE9(t)) return D3DERR_NOTAVAILABLE; rx_caps(c); c->DeviceType = t; return D3D_OK; }
static HMONITOR STDMETHODCALLTYPE d9_Mon(IDirect3D9 *T, UINT a) { (void)T; return a ? NULL : (HMONITOR)rx_monitor(); }          /* (the primary monitor's handle in REXSHIM) */
/* WPF asks for a hardware device for each of its windows and draws them with its own
 * software renderer when there is none.  That renderer is made for text and flat
 * pictures and much faster than the same through Direct3D without a graphics card
 * (measured on NT 3.1: 50 pictures a second against one that did not come in five
 * minutes).  So it is told the truth, that there is no 3D hardware; the software
 * device it makes for 3D pictures inside its windows (D3DDEVTYPE_SW) is ours. */
static int wpf9(const void *ra)
{
    MEMORY_BASIC_INFORMATION m; char f[MAX_PATH]; int i;
    if (!VirtualQuery(ra, &m, sizeof m) || !m.AllocationBase || !GetModuleFileNameA((HMODULE)m.AllocationBase, f, MAX_PATH)) return 0;
    for (i = lstrlenA(f); i > 0 && f[i - 1] != '\\'; i--) ;
    f[i + 6] = 0;
    return !lstrcmpiA(f + i, "wpfgfx") || !lstrcmpiA(f + i, "milcor");
}
static D3D9_API d9_MkDev(IDirect3D9 *T, UINT a, D3DDEVTYPE t, HWND w, DWORD f, D3DPRESENT_PARAMETERS *p, IDirect3DDevice9 **o)
{
    RXDEV *d; HRESULT h;
    if (!o) return HR_BAD;
    *o = NULL;
    if (a || !p) return HR_BAD;
    if (!DTYPE9(t)) return D3DERR_NOTAVAILABLE;
    if (t == D3DDEVTYPE_HAL && wpf9(((void *const *)&T)[-1])) return D3DERR_NOTAVAILABLE;
    if (p->MultiSampleType > 1) { rx_once("multisampling"); return HR_BAD; }
    d = (RXDEV *)rx_obj(sizeof *d, RXO_DEV, NULL, &v_dv); if (!d) return E_OUTOFMEMORY;
    d->ver = 9; d->type = t; d->focus = w; d->behave = f; d->d3d = (RXOBJ *)T; rx_addref(T);
    h = rx_dev_init(d, p, &v_sw, &v_sf);
    rx_log("Direct3D 9 device: %ux%u format %u %s, flags %lx: %lx", p->BackBufferWidth, p->BackBufferHeight, p->BackBufferFormat, p->Windowed ? "windowed" : "full screen", f, h);
    if (h != D3D_OK) { d->o.ref = 1; rx_release(d); return h; }
    *o = (IDirect3DDevice9 *)d;
    return D3D_OK;
}
static const IDirect3D9Vtbl v_d9 = { d9_QI, d9_AddRef, d9_Release, d9_RegSW, d9_Count, d9_Ident, d9_ModeCount, d9_Modes, d9_Mode, d9_ChkType, d9_ChkFmt, d9_ChkMS, d9_ChkDS, d9_ChkConv, d9_Caps, d9_Mon, d9_MkDev };
const RXTAB rx_tabs_d9[] = { RXTAB_OF(v_d9, "IDirect3D9"), RXTAB_OF(v_dv, "IDirect3DDevice9"), RXTAB_OF(v_sf, "IDirect3DSurface9"), RXTAB_OF(v_tx, "IDirect3DTexture9"), RXTAB_OF(v_cx, "IDirect3DCubeTexture9"), RXTAB_OF(v_vb, "IDirect3DVertexBuffer9"), RXTAB_OF(v_ib, "IDirect3DIndexBuffer9"),
    RXTAB_OF(v_vd, "IDirect3DVertexDeclaration9"), RXTAB_OF(v_vs, "IDirect3DVertexShader9"), RXTAB_OF(v_ps, "IDirect3DPixelShader9"), RXTAB_OF(v_sb, "IDirect3DStateBlock9"), RXTAB_OF(v_qu, "IDirect3DQuery9"), RXTAB_OF(v_sw, "IDirect3DSwapChain9"), { NULL, 0, NULL } };
IDirect3D9 *WINAPI rxe_Direct3DCreate9(UINT sdk)
{
    if ((sdk & 0x7FFFFFFFUL) != 32 && (sdk & 0x7FFFFFFFUL) != 31) return NULL;
    return (IDirect3D9 *)rx_obj(sizeof(RXOBJ), RXO_D3D, NULL, &v_d9);
}
