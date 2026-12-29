/*
 * wrtsvc.c - RetroExtender's Windows Runtime: services a program can ask for that are not here
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The Microsoft Store, an account of Microsoft's, an advertising number,
 * devices behind a permission: a program meets them as on a Windows 10 where
 * they are out of reach.  Nothing is ever said to be bought, licensed, signed
 * in or allowed; questions are answered with "no", and what would need the
 * service ends with an error.
 */
#include "wrt.h"
#define RAW(name) static HRESULT WINAPI name(const WTH *h, DWORD *a)
#define SELF (((WF *)a[0])->o)
#define STO "Windows.ApplicationModel.Store."
#define OID "Windows.Security.Authentication.OnlineId."
#define NOT_HERE ((HRESULT)0x80070032L)                      /* ERROR_NOT_SUPPORTED */
static int out_at(const WTH *h, WT *t) { int k = 0, c; while ((c = wm_args(h->m, h->inst, k, t)) != 0) { if (c & 0x80) return k; k++; } return -1; }
static DWORD *slot(const WTH *h, DWORD *a, int k) { WT t; int i, at = 1; for (i = 0; i < k; i++) { int c = wm_args(h->m, h->inst, i, &t); at += c & 0x80 ? 1 : (t.size + 3) / 4; } return a + at; }
/* any method that hands an operation out: it is over at once, with an error */
RAW(no_service)
{
    WT t; int k = out_at(h, &t); DWORD *p; const MIF *i;
    if (h->op == 'a' || h->op == 'r' || h->op == 'g' || h->op == 'p') return WRT_PASS;
    if (k < 0) return WRT_PASS;
    p = slot(h, a, k); if (!*p) return E_POINTER; i = wm_if + wm_ty[t.type].num;
    if (t.code != 'o' || wm_ty[t.type].name || i->kind != 3) return WRT_PASS;
    if (wrt_tracing) { char b[160]; wsprintfA(b, "%.90s.%.60s", NM(h->i->name), NM(h->m->name)); wrt_once("a service that is not here:", b); }
    return wa_readyx(i, NULL, NOT_HERE, NULL, (void *)*p);
}
/* ---- the Store ------------------------------------------------------------------------- */
RAW(st_licence)
{
    WO *o, *m; LONGLONG never = 0x7FFFFFFFFFFFFFFFLL; BYTE no = 0; (void)h;
    if (!a[1]) return E_POINTER; *(void **)a[1] = NULL;
    if (!wrt_prop(SELF, "*lic")) {
        if ((o = wo_new(STO "LicenseInformation")) == NULL) return E_OUTOFMEMORY;
        o->bag = 1; wrt_put(o, "IsActive", 'b', &no, 1); wrt_put(o, "IsTrial", 'b', &no, 1); wrt_put(o, "ExpirationDate", 'v', &never, 8);         /* no licence is known here */
        if ((m = wmap_new("String", STO "ProductLicense", 2)) != NULL) wrt_put_own(o, "ProductLicenses", m);
        wrt_put_own(SELF, "*lic", o); wrt_once("the Microsoft Store is not here: the program is told that no licence is known", "");
    }
    return wo_give(wo_of(wrt_get_o(SELF, "*lic")), (void *)a[1]);
}
RAW(st_appid) { (void)h; if (!a[1]) return E_POINTER; memset((void *)a[1], 0, 16); return wrt_error((HRESULT)0x80070490L, "This package has no entry of the Microsoft Store."); }       /* ERROR_NOT_FOUND */
RAW(st_link) { char b[200]; HS s; WO *u; (void)h; if (!a[1]) return E_POINTER; *(void **)a[1] = NULL; wsprintfA(b, "ms-windows-store://pdp/?PFN=%.150s", wrt_package()->family); s = hs_a(b); u = wrt_uri(s); hs_del(s); return u ? wo_out(u, (void *)a[1]) : E_FAIL; }
static const WM M_APP[] = { { "get_LicenseInformation", (void *)st_licence }, { "get_AppId", (void *)st_appid }, { "get_LinkUri", (void *)st_link }, { "*", (void *)no_service }, { NULL, NULL } };
static const WM M_NO[] = { { "*", (void *)no_service }, { NULL, NULL } };
/* ---- an account of Microsoft's: nobody is signed in, and nobody can be ------------------------ */
RAW(oi_make) { WO *o; int two = !strcmp(NM(h->m->name), "CreateOnlineIdServiceTicketRequest"), at = two ? 3 : 2; if (!a[at]) return E_POINTER; *(void **)a[at] = NULL; if ((o = wo_new(OID "OnlineIdServiceTicketRequest")) == NULL) return E_OUTOFMEMORY; o->bag = 1; wrt_put_s(o, "Service", (HS)a[1]); if (two) wrt_put_s(o, "Policy", (HS)a[2]); return wo_out(o, (void *)a[at]); }
RAW(oi_sign)
{
    int more = !strcmp(NM(h->m->name), "AuthenticateUserAsync") && SLOT(h) == 7, out = !strcmp(NM(h->m->name), "SignOutUserAsync"); DWORD p = a[out ? 1 : more ? 3 : 2];
    wrt_once("signing in with an account of Microsoft's is not possible here", "");
    if (out) return wa_readyx(wm_iface("Windows.Foundation.IAsyncAction"), OID "SignOutUserOperation", NOT_HERE, NULL, (void *)p);
    return wa_readyx(wm_gen("Windows.Foundation.IAsyncOperation`1", OID "UserIdentity"), OID "UserAuthenticationOperation", NOT_HERE, NULL, (void *)p);
}
static const WM M_OIF[] = { { "*", (void *)oi_make }, { NULL, NULL } };
static const WM M_OIA[] = { { "AuthenticateUserAsync", (void *)oi_sign }, { "SignOutUserAsync", (void *)oi_sign }, { NULL, NULL } };
/* ---- small answers -------------------------------------------------------------------------------- */
RAW(no_text) { (void)h; if (!a[1]) return E_POINTER; *(HS *)a[1] = NULL; return S_OK; }                    /* AdvertisingId: empty, as when the user has switched it off */
RAW(no_bool) { (void)h; if (!a[1]) return E_POINTER; *(BYTE *)a[1] = 0; return S_OK; }
RAW(dv_access)                                               /* DeviceAccessInformation of any device: DeniedBySystem */
{
    WT t; int k = out_at(h, &t); DWORD *p; WO *o; if (k < 0) return WRT_PASS;
    p = slot(h, a, k); if (!*p) return E_POINTER; *(void **)*p = NULL; if ((o = wo_new("Windows.Devices.Enumeration.DeviceAccessInformation")) == NULL) return E_OUTOFMEMORY;
    o->bag = 1; wrt_put_i(o, "CurrentStatus", 3);
    return wo_out(o, (void *)*p);
}
RAW(is_none)                                                 /* asked for what there is none of: no list items, no object, "no" */
{
    WT t, r; int k = out_at(h, &t); DWORD *p; const MIF *i; DWORD z[2]; HRESULT hr; WO *l = NULL; if (h->op == 'a' || h->op == 'r' || k < 0) return WRT_PASS; p = slot(h, a, k); if (!*p) return E_POINTER; memset(z, 0, sizeof z);
    if (t.code != 'o') { memset((void *)*p, 0, t.size); return S_OK; } if (wm_ty[t.type].name) return WRT_PASS; i = wm_if + wm_ty[t.type].num; if (i->kind != 3) return WRT_PASS;
    r = wm_argtype(i, 0); if (r.code == 'o' && !wm_ty[r.type].name) { if ((l = wv_newi(wm_if + wm_ty[r.type].num)) == NULL) return E_OUTOFMEMORY; z[0] = (DWORD)wo_def(l); } hr = wa_readyx(i, NULL, S_OK, z, (void *)*p); if (l) wo_rel(l); return hr;
}
static const WM M_NONE[] = { { "Exists", (void *)is_none }, { "FindAllAsync", (void *)is_none }, { "FindAllForApplicationAsync", (void *)is_none }, { "FindAllForPackageAsync", (void *)is_none }, { "FindUriSchemeHandlersAsync", (void *)is_none }, { "FindFileHandlersAsync", (void *)is_none }, { "FindAccountProviderAsync", (void *)is_none }, { NULL, NULL } };          /* tiles on Start, programs for an address, providers of accounts */
RAW(no_alarm) { WT t; int k = out_at(h, &t), v = 3; if (h->op == 'a' || h->op == 'r' || k != 0) return WRT_PASS; if (!a[1]) return E_POINTER; if (t.code == 'o') return wa_readyx(wm_if + wm_ty[t.type].num, NULL, S_OK, &v, (void *)a[1]); *(int *)a[1] = v; return S_OK; }          /* AlarmAccessStatus.Denied: nothing here wakes a closed program */
static const WM M_ALM[] = { { "*", (void *)no_alarm }, { NULL, NULL } };
static const WM M_ADV[] = { { "get_AdvertisingId", (void *)no_text }, { NULL, NULL } };
static const WM M_DES[] = { { "*", (void *)no_bool }, { NULL, NULL } };
static const WM M_DEV[] = { { "*", (void *)dv_access }, { NULL, NULL } };

const WI wrt_i_svc[] = {
    { "Windows.UI.StartScreen.ISecondaryTileStatics*", M_NONE, 1 }, { "Windows.System.ILauncherStatics2", M_NONE, 1 }, { "Windows.Security.Authentication.Web.Core.IWebAuthenticationCoreManagerStatics*", M_NONE, 1 }, { "Windows.ApplicationModel.Background.IAlarmApplicationManagerStatics", M_ALM, 1 },
    { STO "ICurrentApp", M_APP, 1 }, { STO "ICurrentApp*", M_NO, 1 }, { OID "IOnlineIdServiceTicketRequestFactory", M_OIF, 1 }, { OID "IOnlineIdAuthenticator", M_OIA, 1 },
    { "Windows.System.UserProfile.IAdvertisingManagerStatics", M_ADV, 1 }, { "Windows.ApplicationModel.IDesignModeStatics*", M_DES, 1 }, { "Windows.Devices.Enumeration.IDeviceAccessInformationStatics", M_DEV, 1 }, { NULL, NULL, 0 } };
const WC wrt_c_svc[] = { { OID "OnlineIdAuthenticator", NULL, 1 }, { NULL, NULL, 0 } };
