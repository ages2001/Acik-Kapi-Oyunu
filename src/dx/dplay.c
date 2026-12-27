/*
 * dplay.c - RetroExtender DirectX: DirectPlay, its lobby, and DirectMusic, without anything behind them
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Many games of the DirectX 5 to 7 years import DPLAYX.DLL for their network
 * part, ask the lobby whether they were started from one, and go on without;
 * set-up programs create these classes to find out how new the installed
 * DirectX is.  So the objects are there and say how things are:
 *   DirectPlay   has no service provider: none is enumerated, no connection
 *                can be initialized, everything else is DPERR_UNINITIALIZED;
 *   the lobby    did not start this program (DPERR_NOTLOBBIED);
 *   DirectMusic  has no port and no clock.
 */
#include "rexdx.h"
#include <objbase.h>
#include "rexlegacy.h"

#define DP(n) ((HRESULT)(0x88770000UL + (n)))
#define UNINIT DP(320)                                               /* DPERR_UNINITIALIZED */
#define NOSP DP(1040)                                                /* DPERR_NOSERVICEPROVIDER */
#define NOTLOBBIED DP(1070)
typedef struct { const void *vt; void *o; } IF2;
typedef struct { IF2 i[2]; const GUID *id; int n; long ref; } OBJ;    /* id: the n names of i[1]; i[0] has the first one or none */
static HRESULT WINAPI u_QI(IF2 *me, const GUID *g, void **o)
{
    OBJ *b = (OBJ *)me->o; int k;
    if (!o) return E_INVALIDARG;
    *o = NULL;
    for (k = 0; k < b->n && memcmp(g, &b->id[k], 16); k++) {}
    if (!memcmp(g, &IID_IUnknown, 16)) k = 0;
    if (k == b->n) return E_NOINTERFACE;
    rexl_add(&b->ref, 1); *o = &b->i[k ? 1 : 0]; return S_OK;
}
static ULONG WINAPI u_AddRef(IF2 *me) { return (ULONG)rexl_add(&((OBJ *)me->o)->ref, 1); }
static ULONG WINAPI u_Release(IF2 *me) { OBJ *b = (OBJ *)me->o; long n = rexl_add(&b->ref, -1); if (n > 0) return (ULONG)n; rx_free(b); return 0; }
/* n words on the stack to take away */
typedef void *A;
static HRESULT WINAPI un1(A a) { (void)a; return UNINIT; }
static HRESULT WINAPI un2(A a, A b) { (void)a; (void)b; return UNINIT; }
static HRESULT WINAPI un3(A a, A b, A c) { (void)a; (void)b; (void)c; return UNINIT; }
static HRESULT WINAPI un4(A a, A b, A c, A d) { (void)a; (void)b; (void)c; (void)d; return UNINIT; }
static HRESULT WINAPI un5(A a, A b, A c, A d, A e) { (void)a; (void)b; (void)c; (void)d; (void)e; return UNINIT; }
static HRESULT WINAPI un6(A a, A b, A c, A d, A e, A f) { (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; return UNINIT; }
static HRESULT WINAPI un7(A a, A b, A c, A d, A e, A f, A g) { (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; return UNINIT; }
static HRESULT WINAPI un10(A a, A b, A c, A d, A e, A f, A g, A h, A i, A j) { (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; (void)i; (void)j; return UNINIT; }
static HRESULT WINAPI p_EnumConnections(IF2 *me, const GUID *app, void *cb, void *ctx, DWORD fl) { (void)me; (void)app; (void)ctx; (void)fl; return cb ? S_OK : E_INVALIDARG; }      /* (there are none) */
static HRESULT WINAPI p_InitializeConnection(IF2 *me, void *c, DWORD fl) { (void)me; (void)fl; rx_once("DirectPlay: a connection (no service provider)"); return c ? NOSP : E_INVALIDARG; }
#define V(f) ((const void *)(f))
#define HEAD V(u_QI), V(u_AddRef), V(u_Release)
static const void *const p_vt1[] = { HEAD, V(un3), V(un1), V(un5), V(un4), V(un3), V(un2), V(un2), V(un2), V(un5), V(un5), V(un5), V(un6), V(un2), V(un3), V(un3), V(un6), V(un2), V(un2), V(un6), V(un2), V(un6), V(un4) };
static const void *const p_vt4[] = { HEAD,
    V(un3), V(un1), V(un6), V(un7), V(un3), V(un2), V(un2), V(un6), V(un5), V(un5), V(un6), V(un3), V(un5), V(un4), V(un3), V(un4), V(un4), V(un5), V(un4), V(un3), V(un2), V(un3), V(un6), V(un6), V(un5), V(un4), V(un5), V(un4), V(un3),      /* IDirectPlay2: AddPlayerToGroup ... SetSessionDesc */
    V(un3), V(un7), V(un3), V(p_EnumConnections), V(un6), V(un5), V(p_InitializeConnection), V(un5), V(un5), V(un4), V(un3), V(un3), V(un3), V(un5), V(un3),      /* IDirectPlay3: AddGroupToGroup ... GetPlayerFlags */
    V(un3), V(un3), V(un10), V(un6), V(un3), V(un4) };                /* IDirectPlay4: GetGroupOwner ... CancelPriority */
static const GUID p_id[7] = {
    { 0x5454E9A0UL, 0xDB65, 0x11CE, { 0x92, 0x1C, 0x00, 0xAA, 0x00, 0x6C, 0x49, 0x72 } },                                                                  /* IDirectPlay */
    { 0x2B74F7C0UL, 0x9154, 0x11CF, { 0xA9, 0xCD, 0x00, 0xAA, 0x00, 0x68, 0x86, 0xE3 } }, { 0x9D460580UL, 0xA822, 0x11CF, { 0x96, 0x0C, 0x00, 0x80, 0xC7, 0x53, 0x4E, 0x82 } },      /* 2, 2A */
    { 0x133EFE40UL, 0x32DC, 0x11D0, { 0x9C, 0xFB, 0x00, 0xA0, 0xC9, 0x0A, 0x43, 0xCB } }, { 0x133EFE41UL, 0x32DC, 0x11D0, { 0x9C, 0xFB, 0x00, 0xA0, 0xC9, 0x0A, 0x43, 0xCB } },      /* 3, 3A */
    { 0x0AB1C530UL, 0x4745, 0x11D1, { 0xA7, 0xA1, 0x00, 0x00, 0xF8, 0x03, 0xAB, 0xFC } }, { 0x0AB1C531UL, 0x4745, 0x11D1, { 0xA7, 0xA1, 0x00, 0x00, 0xF8, 0x03, 0xAB, 0xFC } } };    /* 4, 4A */

/* the lobby */
static HRESULT WINAPI l_none3(A a, A b, A c) { (void)a; (void)b; (void)c; return E_NOTIMPL; }
static HRESULT WINAPI l_none2(A a, A b) { (void)a; (void)b; return E_NOTIMPL; }
static HRESULT WINAPI l_none4(A a, A b, A c, A d) { (void)a; (void)b; (void)c; (void)d; return NOTLOBBIED; }
static HRESULT WINAPI l_none5(A a, A b, A c, A d, A e) { (void)a; (void)b; (void)c; (void)d; (void)e; return NOTLOBBIED; }
static HRESULT WINAPI l_none6(A a, A b, A c, A d, A e, A f) { (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; return NOTLOBBIED; }
static HRESULT WINAPI l_no5(A a, A b, A c, A d, A e) { (void)a; (void)b; (void)c; (void)d; (void)e; return E_NOTIMPL; }
static HRESULT WINAPI l_no7(A a, A b, A c, A d, A e, A f, A g) { (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; return E_NOTIMPL; }
static HRESULT WINAPI l_EnumLocalApplications(IF2 *me, void *cb, void *ctx, DWORD fl) { (void)me; (void)ctx; (void)fl; return cb ? S_OK : E_INVALIDARG; }      /* (none is registered) */
static const void *const l_vt[] = { HEAD, V(l_none4), V(l_no7), V(l_no5), V(l_no5), V(l_EnumLocalApplications), V(l_none4), V(l_none6), V(l_no5), V(l_none5), V(l_none4), V(l_none4),       /* Connect CreateAddress EnumAddress EnumAddressTypes EnumLocalApplications GetConnectionSettings ReceiveLobbyMessage RunApplication SendLobbyMessage SetConnectionSettings SetLobbyMessageEvent */
    V(l_no5), V(l_none5), V(l_none3), V(l_none3), V(l_none2) };       /* 2: CreateCompoundAddress; 3: ConnectEx RegisterApplication UnregisterApplication WaitForConnectionSettings */
static const GUID l_id[6] = {
    { 0xAF465C71UL, 0x9588, 0x11CF, { 0xA0, 0x20, 0x00, 0xAA, 0x00, 0x61, 0x57, 0xAC } }, { 0x26C66A70UL, 0xB367, 0x11CF, { 0xA0, 0x24, 0x00, 0xAA, 0x00, 0x61, 0x57, 0xAC } },
    { 0x0194C220UL, 0xA303, 0x11D0, { 0x9C, 0x4F, 0x00, 0xA0, 0xC9, 0x05, 0x42, 0x5E } }, { 0x1BB4AF80UL, 0xA303, 0x11D0, { 0x9C, 0x4F, 0x00, 0xA0, 0xC9, 0x05, 0x42, 0x5E } },
    { 0x2DB72490UL, 0x652C, 0x11D1, { 0xA7, 0xA8, 0x00, 0x00, 0xF8, 0x03, 0xAB, 0xFC } }, { 0x2DB72491UL, 0x652C, 0x11D1, { 0xA7, 0xA8, 0x00, 0x00, 0xF8, 0x03, 0xAB, 0xFC } } };

/* DirectMusic */
#define NOCLASS ((HRESULT)0x80040154L)                               /* REGDB_E_CLASSNOTREG: the synthesizer a port would be */
static HRESULT WINAPI m_EnumPort(IF2 *me, DWORD i, void *c) { (void)me; (void)i; return c ? S_FALSE : E_POINTER; }
static HRESULT WINAPI m_CreateMusicBuffer(IF2 *me, void *d, void **o, void *u) { (void)me; (void)d; (void)u; if (o) *o = NULL; return E_NOTIMPL; }
static HRESULT WINAPI m_CreatePort(IF2 *me, const GUID *g, void *p, void **o, void *u) { (void)me; (void)g; (void)p; (void)u; if (o) *o = NULL; rx_once("DirectMusic: a port"); return NOCLASS; }
static HRESULT WINAPI m_GetMasterClock(IF2 *me, GUID *g, void **c) { (void)me; (void)g; if (c) *c = NULL; return E_NOTIMPL; }
static HRESULT WINAPI m_No2(IF2 *me, void *a) { (void)me; (void)a; return E_NOTIMPL; }
static HRESULT WINAPI m_Activate(IF2 *me, BOOL on) { (void)me; (void)on; return S_OK; }      /* (all ports there are) */
static HRESULT WINAPI m_GetDefaultPort(IF2 *me, GUID *g) { (void)me; if (!g) return E_POINTER; memset(g, 0, sizeof *g); return NOCLASS; }
static HRESULT WINAPI m_SetDirectSound(IF2 *me, void *d, HWND w) { (void)me; (void)d; (void)w; return S_OK; }      /* (for ports made later) */
static const void *const m_vt[] = { HEAD, V(m_EnumPort), V(m_CreateMusicBuffer), V(m_CreatePort), V(m_EnumPort), V(m_GetMasterClock), V(m_No2), V(m_Activate), V(m_GetDefaultPort), V(m_SetDirectSound), V(m_No2) };
static const GUID m_id[3] = {
    { 0x6536115AUL, 0x7B2D, 0x11D2, { 0xBA, 0x18, 0x00, 0x00, 0xF8, 0x75, 0xAC, 0x12 } }, { 0x6FC2CAE1UL, 0xBC78, 0x11D2, { 0xAF, 0xA6, 0x00, 0xAA, 0x00, 0x24, 0xD8, 0xB6 } },      /* IDirectMusic, 2 */
    { 0x2D3629F7UL, 0x813D, 0x4939, { 0x85, 0x08, 0xF0, 0x5C, 0x6B, 0x75, 0xFD, 0x97 } } };                                                                /* IDirectMusic8 */
const RXTAB rx_tabs_dp[] = { RXTAB_OF(p_vt1, "IDirectPlay"), RXTAB_OF(p_vt4, "IDirectPlay4"), RXTAB_OF(l_vt, "IDirectPlayLobby3"), RXTAB_OF(m_vt, "IDirectMusic8"), { NULL, 0, NULL } };

static HRESULT make(int what, const GUID *id, void **o)              /* 0 DirectPlay, 1 lobby, 2 DirectMusic; id NULL: the first interface */
{
    OBJ *b = (OBJ *)rx_alloc(sizeof *b); HRESULT h = S_OK;
    if (!b) return E_OUTOFMEMORY;
    b->i[0].vt = what == 0 ? p_vt1 : what == 1 ? l_vt : m_vt; b->i[1].vt = what == 0 ? p_vt4 : b->i[0].vt; b->i[0].o = b->i[1].o = b;
    b->id = what == 0 ? p_id : what == 1 ? l_id : m_id; b->n = what == 0 ? 7 : what == 1 ? 6 : 3; b->ref = 1; *o = &b->i[0];
    if (id) { h = u_QI(&b->i[0], id, o); u_Release(&b->i[0]); }
    return h;
}
HRESULT rx_dplay_com(const GUID *id, void **o) { return make(0, id, o); }
HRESULT rx_dplobby_com(const GUID *id, void **o) { return make(1, id, o); }
HRESULT rx_dmusic_com(const GUID *id, void **o) { return make(2, id, o); }
HRESULT WINAPI rxe_DirectPlayCreate(const GUID *sp, void **o, void *u)
{
    static const GUID none = { 0, 0, 0, { 0, 0, 0, 0, 0, 0, 0, 0 } };
    if (!o || !sp) return E_INVALIDARG;
    *o = NULL;
    return u ? CLASS_E_NOAGGREGATION : memcmp(sp, &none, 16) ? DP(250) : make(0, NULL, o);        /* a certain service provider: DPERR_UNAVAILABLE */
}
HRESULT WINAPI rxe_DirectPlayEnumerateA(void *cb, void *ctx) { (void)ctx; return cb ? S_OK : E_INVALIDARG; }       /* service providers: there are none; A and W */
static HRESULT lobby(const GUID *sp, void **o, void *u, void *data, DWORD n, int a)
{
    if (!o || sp || data || n) return E_INVALIDARG;
    *o = NULL;
    return u ? CLASS_E_NOAGGREGATION : make(1, &l_id[a], o);
}
HRESULT WINAPI rxe_DirectPlayLobbyCreateA(const GUID *sp, void **o, void *u, void *data, DWORD n) { return lobby(sp, o, u, data, n, 1); }
HRESULT WINAPI rxe_DirectPlayLobbyCreateW(const GUID *sp, void **o, void *u, void *data, DWORD n) { return lobby(sp, o, u, data, n, 0); }
