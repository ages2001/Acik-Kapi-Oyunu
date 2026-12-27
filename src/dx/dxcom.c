/*
 * dxcom.c - RetroExtender DirectX: the class objects, for CoCreateInstance
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Programs may create DirectDraw, DirectSound and DirectInput as COM classes.
 * With DirectX installed the registry names its DLLs for them; without it
 * REXSHIM's CoCreateInstance finds these here (shimapi120.c).  An object made
 * this way is told by Initialize() what to work with.
 */
#include "rexdx.h"
#include <objbase.h>
#include "rexlegacy.h"

HRESULT rx_ddraw_com(const GUID *id, void **o);                     /* ddraw.c */
HRESULT rx_clipper_com(const GUID *id, void **o);
HRESULT rx_dsound_com(int v8, const GUID *id, void **o);            /* dsound.c */
HRESULT rx_dinput_com(int v8, const GUID *id, void **o);            /* dinput.c */
HRESULT rx_dplay_com(const GUID *id, void **o);                     /* dplay.c */
HRESULT rx_dplobby_com(const GUID *id, void **o);
HRESULT rx_dmusic_com(const GUID *id, void **o);
HRESULT rx_fx_com(const GUID *cls, const GUID *id, void **o);       /* dsfx.c: DirectSound's effects */
static HRESULT ds7(const GUID *id, void **o) { return rx_dsound_com(0, id, o); }
static HRESULT ds8(const GUID *id, void **o) { return rx_dsound_com(1, id, o); }
static HRESULT di7(const GUID *id, void **o) { return rx_dinput_com(0, id, o); }
static HRESULT di8(const GUID *id, void **o) { return rx_dinput_com(1, id, o); }

typedef struct { const void *vt; GUID id; HRESULT (*make)(const GUID *, void **); } CLS;
static HRESULT WINAPI f_QI(CLS *me, const GUID *g, void **o)
{
    if (!o) return E_POINTER;
    *o = NULL;
    if (memcmp(g, &IID_IUnknown, 16) && memcmp(g, &IID_IClassFactory, 16)) return E_NOINTERFACE;
    *o = me; return S_OK;
}
static ULONG WINAPI f_AddRef(CLS *me) { (void)me; return 2; }        /* (they are static) */
static ULONG WINAPI f_Release(CLS *me) { (void)me; return 1; }
static HRESULT WINAPI f_CreateInstance(CLS *me, void *outer, const GUID *id, void **o)
{
    if (!o) return E_POINTER;
    *o = NULL;
    return outer ? CLASS_E_NOAGGREGATION : me->make ? me->make(id, o) : rx_fx_com(&me->id, id, o);
}
static HRESULT WINAPI f_LockServer(CLS *me, BOOL on) { (void)me; (void)on; return S_OK; }
#define V(f) ((const void *)(f))
static const void *const f_vt[] = { V(f_QI), V(f_AddRef), V(f_Release), V(f_CreateInstance), V(f_LockServer) };
static CLS g_cls[] = {
    { f_vt, { 0xD7B70EE0, 0x4340, 0x11CF, { 0xB0, 0x63, 0x00, 0x20, 0xAF, 0xC2, 0xCD, 0x35 } }, rx_ddraw_com },        /* CLSID_DirectDraw */
    { f_vt, { 0x3C305196, 0x50DB, 0x11D3, { 0x9C, 0xFE, 0x00, 0xC0, 0x4F, 0xD9, 0x30, 0xC5 } }, rx_ddraw_com },        /* CLSID_DirectDraw7 */
    { f_vt, { 0x593817A0, 0x7DB3, 0x11CF, { 0xA2, 0xDE, 0x00, 0xAA, 0x00, 0xB9, 0x33, 0x56 } }, rx_clipper_com },      /* CLSID_DirectDrawClipper */
    { f_vt, { 0x47D4D946, 0x62E8, 0x11CF, { 0x93, 0xBC, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00 } }, ds7 },                 /* CLSID_DirectSound */
    { f_vt, { 0x3901CC3F, 0x84B5, 0x4FA4, { 0xBA, 0x35, 0xAA, 0x81, 0x72, 0xB8, 0xA0, 0x9B } }, ds8 },                 /* CLSID_DirectSound8 */
    { f_vt, { 0x25E609E0, 0xB259, 0x11CF, { 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00 } }, di7 },                 /* CLSID_DirectInput */
    { f_vt, { 0x25E609E4, 0xB259, 0x11CF, { 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00 } }, di8 },                 /* CLSID_DirectInput8 */
    { f_vt, { 0xD1EB6D20, 0x8923, 0x11D0, { 0x9D, 0x97, 0x00, 0xA0, 0xC9, 0x0A, 0x43, 0xCB } }, rx_dplay_com },        /* CLSID_DirectPlay */
    { f_vt, { 0x2FE8F810, 0xB2A5, 0x11D0, { 0xA7, 0x87, 0x00, 0x00, 0xF8, 0x03, 0xAB, 0xFC } }, rx_dplobby_com },      /* CLSID_DirectPlayLobby */
    { f_vt, { 0x636B9F10, 0x0C7D, 0x11D1, { 0x95, 0xB2, 0x00, 0x20, 0xAF, 0xDC, 0x74, 0x21 } }, rx_dmusic_com },       /* CLSID_DirectMusic */
#define FXC(a, b, c, d, e, f, g, h, i, j, k) { f_vt, { a, b, c, { d, e, f, g, h, i, j, k } }, NULL }        /* GUID_DSFX_STANDARD_... */
    FXC(0xDAFD8210, 0x5711, 0x4B91, 0x9F, 0xE3, 0xF7, 0x5B, 0x7A, 0xE2, 0x79, 0xBF), FXC(0xEFE6629C, 0x81F7, 0x4281, 0xBD, 0x91, 0xC9, 0xD6, 0x04, 0xA9, 0x5A, 0xF6),      /* GARGLE, CHORUS */
    FXC(0xEFCA3D92, 0xDFD8, 0x4672, 0xA6, 0x03, 0x74, 0x20, 0x89, 0x4B, 0xAD, 0x98), FXC(0xEF3E932C, 0xD40B, 0x4F51, 0x8C, 0xCF, 0x3F, 0x98, 0xF1, 0xB2, 0x9D, 0x5D),      /* FLANGER, ECHO */
    FXC(0xEF114C90, 0xCD1D, 0x484E, 0x96, 0xE5, 0x09, 0xCF, 0xAF, 0x91, 0x2A, 0x21), FXC(0xEF011F79, 0x4000, 0x406D, 0x87, 0xAF, 0xBF, 0xFB, 0x3F, 0xC3, 0x9D, 0x57),      /* DISTORTION, COMPRESSOR */
    FXC(0x120CED89, 0x3BF4, 0x4173, 0xA1, 0x32, 0x3C, 0xB4, 0x06, 0xCF, 0x32, 0x31), FXC(0xEF985E71, 0xD5C7, 0x42D4, 0xBA, 0x4D, 0x2D, 0x07, 0x3E, 0x2E, 0x96, 0xF4),      /* PARAMEQ, I3DL2REVERB */
    FXC(0x87FC0268, 0x9A55, 0x4360, 0x95, 0xAA, 0x00, 0x4A, 0x1D, 0x9D, 0xE2, 0x6C) };                                                                                    /* WAVES_REVERB */
HRESULT WINAPI rxe_DllGetClassObject(const GUID *c, const GUID *id, void **o)
{
    int k;
    if (!o) return E_INVALIDARG;
    *o = NULL;
    for (k = 0; k < sizeof g_cls / sizeof g_cls[0]; k++) if (!memcmp(c, &g_cls[k].id, 16)) return f_QI(&g_cls[k], id, o);
    return CLASS_E_CLASSNOTAVAILABLE;
}
HRESULT WINAPI rxe_DllCanUnloadNow(void) { return S_FALSE; }
