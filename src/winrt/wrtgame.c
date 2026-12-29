/*
 * wrtgame.c - RetroExtender's Windows Runtime: what games and small programs ask for beside their window
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Gamepad (XInput's, by way of REXSHIM), sensors (there are none),
 * MessageDialog, DisplayRequest (no screen saver while a film runs),
 * UIViewSettings, the clipboard's text, hashes, HMAC and AES
 * (BCrypt's functions), background tasks and notifications (which there are
 * none of: a program is told that they are switched off).
 */
#include "wrt.h"
#include "wrtcore.h"
#define RAW(name) static HRESULT WINAPI name(const WTH *h, DWORD *a)
#define SELF (((WF *)a[0])->o)
#define MN NM(h->m->name)
#define OUT1 if (!a[1]) return E_POINTER
WO *wrt_buffer(const void *p, DWORD n); BYTE *wrt_bufbytes(void *u, DWORD *n);          /* wrtstor.c */
WO *wmap_newi(const MIF *i);
static const MIF *of_param(const WTH *h, int k) { WT t; return wm_args(h->m, h->inst, k, &t) ? wm_if + wm_ty[t.type].num : NULL; }

/* ---- game controllers --------------------------------------------------------------------------- */
#define GI "Windows.Gaming.Input."
typedef struct { DWORD packet; WORD buttons; BYTE lt, rt; SHORT lx, ly, rx, ry; } XST;
static DWORD xget(DWORD i, XST *x) { typedef DWORD (WINAPI *P)(DWORD, XST *); static P f; static int no; if (!f && !no) { f = (P)wrt_shim("XInputGetState"); no = !f; } return f ? f(i, x) : 1167; }       /* ERROR_DEVICE_NOT_CONNECTED */
RAW(gp_all)                                                  /* the same object for the same controller */
{
    static WO *pad[4]; WO *v; DWORD i; XST x; void *u; (void)h;
    OUT1; *(void **)a[1] = NULL; if ((v = wv_view(GI "Gamepad")) == NULL) return E_OUTOFMEMORY;
    for (i = 0; i < 4; i++) {
        if (xget(i, &x)) continue;
        wrt_lock(); if (!pad[i] && (pad[i] = wo_new(GI "Gamepad")) != NULL) wrt_put_i(pad[i], "*no", (int)i); wrt_unlock();
        if (pad[i] && (u = wo_def(pad[i])) != NULL) wv_add(v, &u);
    }
    return wo_out(v, (void *)a[1]);
}
RAW(gp_read)                                                 /* struct GamepadReading: time, buttons, two triggers, two sticks */
{
    static const WORD B[] = { 0x10, 0x20, 0x1000, 0x2000, 0x4000, 0x8000, 1, 2, 4, 8, 0x100, 0x200, 0x40, 0x80 };                /* Menu, View, A, B, X, Y, up, down, left, right, shoulders, sticks */
    struct { ULONGLONG t; DWORD b, pad; double d[6]; } r; XST x; int i; LARGE_INTEGER c, f; (void)h;
    OUT1; memset(&r, 0, sizeof r); memset(&x, 0, sizeof x);
    if (!xget((DWORD)wrt_get_i(SELF, "*no", 0), &x)) {
        for (i = 0; i < 14; i++) if (x.buttons & B[i]) r.b |= 1UL << i;
        r.d[0] = x.lt / 255.0; r.d[1] = x.rt / 255.0; r.d[2] = x.lx < 0 ? x.lx / 32768.0 : x.lx / 32767.0; r.d[3] = x.ly < 0 ? x.ly / 32768.0 : x.ly / 32767.0; r.d[4] = x.rx < 0 ? x.rx / 32768.0 : x.rx / 32767.0; r.d[5] = x.ry < 0 ? x.ry / 32768.0 : x.ry / 32767.0;
    }
    if (QueryPerformanceFrequency(&f) && f.QuadPart && QueryPerformanceCounter(&c)) r.t = (ULONGLONG)((double)c.QuadPart * 1e6 / (double)f.QuadPart);          /* microseconds */
    memcpy((void *)a[1], &r, 64);
    return S_OK;
}
RAW(gp_shake) { typedef DWORD (WINAPI *P)(DWORD, WORD *); P f = (P)wrt_shim("XInputSetState"); double d[4]; WORD m[2]; (void)h; memcpy(d, a + 1, 32); m[0] = (WORD)(d[0] <= 0 ? 0 : d[0] >= 1 ? 65535 : d[0] * 65535); m[1] = (WORD)(d[1] <= 0 ? 0 : d[1] >= 1 ? 65535 : d[1] * 65535); wrt_put(SELF, "Vibration", 'v', d, 32); if (f) f((DWORD)wrt_get_i(SELF, "*no", 0), m); return S_OK; }
RAW(gp_shook) { (void)h; OUT1; if (!wrt_get(SELF, "Vibration", (void *)a[1], 32)) memset((void *)a[1], 0, 32); return S_OK; }
RAW(gi_none)                                                 /* the other kinds (wheels, flight sticks, arcade sticks): none; also FromGameController */
{
    WT t; const MIF *i;
    if (h->op == 'g' && wm_args(h->m, h->inst, 0, &t) && t.code == 'o' && !wm_ty[t.type].name && (i = wm_if + wm_ty[t.type].num)->kind == 3) { OUT1; *(void **)a[1] = NULL; return wo_out(wv_newi(i), (void *)a[1]); }
    if (!strcmp(MN, "FromGameController")) { if (!a[2]) return E_POINTER; *(void **)a[2] = NULL; return S_OK; }
    return WRT_PASS;
}
static const WM M_GPS[] = { { "get_Gamepads", (void *)gp_all }, { NULL, NULL } };
static const WM M_GP[] = { { "GetCurrentReading", (void *)gp_read }, { "put_Vibration", (void *)gp_shake }, { "get_Vibration", (void *)gp_shook }, { NULL, NULL } };
static const WM M_GIN[] = { { "*", (void *)gi_none }, { NULL, NULL } };

/* ---- sensors: GetDefault() of all of them gives nothing, as on a Windows 10 without one ------------- */
RAW(sn_none) { WT t; int c; const char *m = MN; if (strncmp(m, "GetDefault", 10) || !(c = wm_args(h->m, h->inst, 0, &t)) || !(c & 0x80) || t.code != 'o' || !wm_ty[t.type].name) return WRT_PASS; OUT1; *(void **)a[1] = NULL; return S_OK; }
static const WM M_SN[] = { { "*", (void *)sn_none }, { NULL, NULL } };

/* ---- MessageDialog ----------------------------------------------------------------------------------- */
#define UP "Windows.UI.Popups."
#pragma pack(push, 1)
typedef struct { int id; const WCHAR *s; } TBTN;
typedef struct { DWORD cb; HWND own; HINSTANCE inst; DWORD fl, common; const WCHAR *title; const void *icon; const WCHAR *head, *text; UINT n; const TBTN *b; int def; UINT nr; const void *r; int dr; const WCHAR *more[4]; const void *fi; const WCHAR *foot; void *cbk; LONG ctx; UINT w; } TDLG;
#pragma pack(pop)
/* a call on a view's own thread, as a handler of the Windows Runtime's */
typedef struct { void *const *v; LONG ref; IUnknown *f; void *arg; } LATER;
static HRESULT WINAPI lt_qi(LATER *t, const GUID *i, void **o) { (void)i; InterlockedIncrement(&t->ref); *o = t; return S_OK; }
static ULONG WINAPI lt_add(LATER *t) { InterlockedIncrement(&t->ref); return 1; }
static ULONG WINAPI lt_rel(LATER *t) { if (InterlockedDecrement(&t->ref) == 0) { RELEASE(t->f); if (t->arg) RELEASE(t->arg); wrt_free(t); return 0; } return 1; }
static HRESULT WINAPI lt_go(LATER *t) { return ((HRESULT (WINAPI *)(void *, void *))VT(t->f)[3])(t->f, t->arg); }
static void *const V_LT[] = { (void *)lt_qi, (void *)lt_add, (void *)lt_rel, (void *)lt_go };
static void on_view(CVIEW *v, void *f, void *arg)
{
    LATER *t = (LATER *)wrt_alloc(sizeof *t); if (!t) return;
    t->v = V_LT; t->ref = 1; t->f = (IUnknown *)f; ADDREF(f); t->arg = arg; if (arg) ADDREF(arg);
    if (!v || !wc_post(v, 0, t)) lt_go(t);
    lt_rel(t);
}
static HRESULT md_init(WO *o) { WO *v = wv_new(UP "IUICommand"); if (!v) return E_OUTOFMEMORY; wrt_put_own(o, "Commands", v); wrt_put_i(o, "CancelCommandIndex", -1); return S_OK; }
RAW(md_make) { WO *o; int two = !strcmp(MN, "CreateWithTitle"), at = two ? 3 : 2; if (!a[at]) return E_POINTER; *(void **)a[at] = NULL; if ((o = wo_new(UP "MessageDialog")) == NULL) return E_OUTOFMEMORY; wrt_put_s(o, "Content", (HS)a[1]); wrt_put_s(o, "Title", two ? (HS)a[2] : NULL); return wo_out(o, (void *)a[at]); }
RAW(sc_make) { WO *o; (void)h; if (!a[4]) return E_POINTER; *(void **)a[4] = NULL; if ((o = wo_new("Windows.UI.ApplicationSettings.SettingsCommand")) == NULL) return E_OUTOFMEMORY; wrt_put_o(o, "Id", (void *)a[1]); wrt_put_s(o, "Label", (HS)a[2]); wrt_put_o(o, "Invoked", (void *)a[3]); return wo_out(o, (void *)a[4]); }
static const WM M_SCF[] = { { "CreateSettingsCommand", (void *)sc_make }, { NULL, NULL } };
RAW(uc_make) { WO *o; int k = SLOT(h), at = k == 6 ? 2 : k == 7 ? 3 : 4; if (!a[at]) return E_POINTER; *(void **)a[at] = NULL; if ((o = wo_new(UP "UICommand")) == NULL) return E_OUTOFMEMORY; wrt_put_s(o, "Label", (HS)a[1]); if (k > 6) wrt_put_o(o, "Invoked", (void *)a[2]); if (k > 7) wrt_put_o(o, "Id", (void *)a[3]); return wo_out(o, (void *)a[at]); }
typedef struct { WO *d; CVIEW *v; } MDJ;
static void md_work(WO *op, void *ctx)
{
    typedef HRESULT (WINAPI *P)(const TDLG *, int *, int *, BOOL *); P f = (P)wrt_shim("TaskDialogIndirect"); MDJ *j = (MDJ *)ctx; WO *c = wo_of(wrt_get_o(j->d, "Commands")); TDLG t; TBTN b[4]; HS lab[4]; DWORD i, n = c ? wv_n(c) : 0; int r = 0, cancel = wrt_get_i(j->d, "CancelCommandIndex", -1), def = wrt_get_i(j->d, "DefaultCommandIndex", 0); void *u = NULL, *fn = NULL; HRESULT hr; HWND own = j->v ? j->v->h : NULL;
    memset(&t, 0, sizeof t); memset(lab, 0, sizeof lab); if (n > 4) n = 4;
    t.cb = sizeof t; t.own = own; t.title = hs_raw(wrt_get_s(j->d, "Title"), NULL); if (!*t.title) { static WCHAR nm[128]; MultiByteToWideChar(CP_ACP, 0, wrt_package()->display, -1, nm, 128); t.title = nm; } t.text = hs_raw(wrt_get_s(j->d, "Content"), NULL);
    for (i = 0; i < n; i++) { void *q = wv_at(c, i); ((HRESULT (WINAPI *)(void *, HS *))VT(q)[6])(q, &lab[i]); b[i].id = 100 + (int)i; b[i].s = hs_raw(lab[i], NULL); }
    if (n) { t.n = n; t.b = b; t.def = 100 + def; if (cancel >= 0) t.fl |= 8; } else t.common = 0x20;                  /* TDF_ALLOW_DIALOG_CANCELLATION; "Close" */
    hr = f ? f(&t, &r, NULL, NULL) : HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
    if (SUCCEEDED(hr) && n) { i = r >= 100 && r < 100 + (int)n ? (DWORD)(r - 100) : cancel >= 0 && cancel < (int)n ? (DWORD)cancel : 0; u = wv_at(c, i); ((HRESULT (WINAPI *)(void *, void **))VT(u)[8])(u, &fn); if (fn) { on_view(j->v, fn, u); RELEASE(fn); } }
    else if (SUCCEEDED(hr)) { WO *o = wo_new(UP "UICommand"); if (o) { u = wo_def(o); wa_done(op, hr, &u); wo_rel(o); goto end; } hr = E_OUTOFMEMORY; }
    wa_done(op, hr, &u);
end:
    for (i = 0; i < n; i++) hs_del(lab[i]); wo_rel(j->d); wrt_free(j);
}
RAW(md_show) { MDJ *j; HRESULT hr; (void)h; OUT1; if ((j = (MDJ *)wrt_alloc(sizeof *j)) == NULL) return E_OUTOFMEMORY; j->d = SELF; wo_ref(SELF); j->v = wc_view(); if (!j->v) j->v = wc_main(); hr = wa_run(UP "IUICommand", md_work, j, (void *)a[1]); if (FAILED(hr)) { wo_rel(j->d); wrt_free(j); } return hr; }
static const WM M_MDF[] = { { "*", (void *)md_make }, { NULL, NULL } };
static const WM M_MD[] = { { "ShowAsync", (void *)md_show }, { NULL, NULL } };
static const WM M_UCF[] = { { "*", (void *)uc_make }, { NULL, NULL } };

/* ---- DisplayRequest ------------------------------------------------------------------------------------- */
static LONG g_awake; static BOOL g_saver;
RAW(dr_set)
{
    typedef DWORD (WINAPI *P)(DWORD); P f = (P)wrt_shim("SetThreadExecutionState"); int on = !strcmp(MN, "RequestActive"), n = wrt_get_i(SELF, "*n", 0);
    if (!on && !n) return WE_ILLEGAL;
    wrt_put_i(SELF, "*n", n + (on ? 1 : -1));
    if (on && g_awake++ == 0) { SystemParametersInfoA(SPI_GETSCREENSAVEACTIVE, 0, &g_saver, 0); if (g_saver) SystemParametersInfoA(SPI_SETSCREENSAVEACTIVE, FALSE, NULL, 0); if (f) f(0x80000003UL); }
    if (!on && --g_awake == 0) { if (g_saver) SystemParametersInfoA(SPI_SETSCREENSAVEACTIVE, TRUE, NULL, 0); if (f) f(0x80000000UL); }
    return S_OK;
}
void wrt_awake_end(void) { if (g_awake > 0 && g_saver) { g_awake = 0; SystemParametersInfoA(SPI_SETSCREENSAVEACTIVE, TRUE, NULL, 0); } }          /* the program ends without having said so */
static const WM M_DR[] = { { "*", (void *)dr_set }, { NULL, NULL } };
RAW(uv_get) { OUT1; *(void **)a[1] = NULL; (void)h; if (!wrt_prop(SELF, "*one")) { WO *o = wo_new("Windows.UI.ViewManagement.UIViewSettings"); if (!o) return E_OUTOFMEMORY; o->bag = 1; wrt_put_i(o, "UserInteractionMode", 0); wrt_put_own(SELF, "*one", o); } return wo_give(wo_of(wrt_get_o(SELF, "*one")), (void *)a[1]); }                /* mouse */
static const WM M_UV[] = { { "GetForCurrentView", (void *)uv_get }, { NULL, NULL } };

#define NOT "Windows.UI.Notifications."
#define BKG "Windows.ApplicationModel.Background."
/* ---- background tasks and notifications: switched off --------------------------------------------------------- */
RAW(bt_any)                                                  /* BackgroundTaskRegistration.AllTasks: empty */
{ WT t; if (h->op != 'g' || !wm_args(h->m, h->inst, 0, &t) || t.code != 'o' || wm_ty[t.type].name || wm_if[wm_ty[t.type].num].kind != 3) return WRT_PASS; OUT1; *(void **)a[1] = NULL; return wo_out(wmap_newi(wm_if + wm_ty[t.type].num), (void *)a[1]); }
RAW(be_any)                                                  /* BackgroundExecutionManager: DeniedByUser */
{
    int no = 5, two = SLOT(h) == 7 || SLOT(h) == 11; const char *m = MN; DWORD out = a[two ? 2 : 1];
    if (wrt_build() < 14393) no = 1;                         /* ("Denied" of the older ones) */
    if (!strcmp(m, "RemoveAccess")) return S_OK;
    if (!out) return E_POINTER;
    if (!strcmp(m, "GetAccessStatus")) { *(int *)out = no; return S_OK; }
    return wa_readyx(of_param(h, two ? 1 : 0), NULL, S_OK, &no, (void *)out);
}
RAW(nt_maker)                                                /* ToastNotificationManager.CreateToastNotifier, CreateTileUpdaterFor..., CreateBadgeUpdaterFor... */
{
    WT t; int k = 0, c, at = 1; WO *o; if (strncmp(MN, "Create", 6)) return WRT_PASS;
    while ((c = wm_args(h->m, h->inst, k, &t)) != 0 && !(c & 0x80)) { k++; at++; } if (!c || !wm_ty[t.type].name) return WRT_PASS;
    if (!a[at]) return E_POINTER; *(void **)a[at] = NULL; if ((o = wo_new(NM(wm_ty[t.type].name))) == NULL) return E_OUTOFMEMORY;
    o->bag = 1; wrt_put_i(o, "Setting", 2);                  /* NotificationSetting.DisabledForUser */
    return wo_out(o, (void *)a[at]);
}
RAW(nt_any)                                                  /* what such an object is told: nothing is shown, as Setting has said */
{
    WT t; const char *m = MN; if (h->op == 'g' || h->op == 'p' || h->op == 'a' || h->op == 'r') return WRT_PASS;
    if (wm_args(h->m, h->inst, 0, &t) & 0x80) { OUT1; *(void **)a[1] = NULL; return wo_out(wv_newi(wm_if + wm_ty[t.type].num), (void *)a[1]); }                /* GetScheduled... */
    wrt_once("notifications and tiles are switched off here, nothing is shown:", m);
    return S_OK;
}
RAW(nt_make) { WT t; int k = 0, c, at = 1; WO *o; while ((c = wm_args(h->m, h->inst, k, &t)) != 0 && !(c & 0x80)) { at += (t.size + 3) / 4; k++; } if (!c || !a[at]) return E_POINTER; *(void **)a[at] = NULL; if (!SELF->c || (o = wo_new(NM(SELF->c->name))) == NULL) return E_OUTOFMEMORY; o->bag = 1; wrt_put_o(o, "Content", (void *)a[1]); return wo_out(o, (void *)a[at]); }
/* Triggers and tasks can be made and registered, as on a Windows 10 where the
 * user has denied them (RequestAccessAsync says so): they never run. */
RAW(tg_make) { WT t; int k = 0, c, at = 1; if (strcmp(MN, "Create")) return WRT_PASS; while ((c = wm_args(h->m, h->inst, k, &t)) != 0 && !(c & 0x80)) { at += (t.size + 3) / 4; k++; } if (!c || !a[at]) return E_POINTER; *(void **)a[at] = NULL; return SELF->c ? wo_out(wo_new(NM(SELF->c->name)), (void *)a[at]) : E_FAIL; }
RAW(tb_any)
{
    static LONG no; WO *o; GUID g;
    if (strcmp(MN, "Register")) return S_OK;               /* SetTrigger, AddCondition */
    OUT1; *(void **)a[1] = NULL; if ((o = wo_new(BKG "BackgroundTaskRegistration")) == NULL) return E_OUTOFMEMORY;
    o->bag = 1; wrt_put_s(o, "Name", wrt_get_s(SELF, "Name")); memset(&g, 0, sizeof g); g.Data1 = 0x52455854UL; g.Data2 = (WORD)InterlockedIncrement(&no); wrt_put(o, "TaskId", 'g', &g, 16); (void)h;
    wrt_once("a background task is registered, and will not run: background tasks are not there", "");
    return wo_out(o, (void *)a[1]);
}
RAW(tr_off) { (void)h; (void)a; return S_OK; }               /* Unregister */
static const WM M_TG[] = { { "*", (void *)tg_make }, { NULL, NULL } };
static const WM M_TB[] = { { "SetTrigger", (void *)tb_any }, { "AddCondition", (void *)tb_any }, { "Register", (void *)tb_any }, { NULL, NULL } };
static const WM M_TR[] = { { "Unregister", (void *)tr_off }, { NULL, NULL } };

/* ---- GlobalizationPreferences -------------------------------------------------------------------- */
RAW(gb_any)
{
    const char *m = MN; char b[40], *q; WO *v; HS s; typedef int (WINAPI *P)(LCID, LCTYPE, LPSTR, int); P f = (P)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "GetLocaleInfoA"); LCID l = GetUserDefaultLCID(); OUT1; if (h->op != 'g') return WRT_PASS;
    wrt_language(b); if (!f) f = (P)wrt_shim("GetLocaleInfoA");
    if (!strcmp(m, "get_HomeGeographicRegion")) { q = strchr(b, '-'); *(HS *)a[1] = hs_a(q ? q + 1 : "US"); return S_OK; }
    if (!strcmp(m, "get_WeekStartsOn")) { char d[4]; d[0] = '0'; if (f) f(l, LOCALE_IFIRSTDAYOFWEEK, d, 4); *(int *)a[1] = (d[0] - '0' + 1) % 7; return S_OK; }              /* (Windows: 0 is Monday; here 0 is Sunday) */
    if (!strcmp(m, "get_Calendars")) lstrcpyA(b, "GregorianCalendar");
    else if (!strcmp(m, "get_Clocks")) { char d[4]; d[0] = '1'; if (f) f(l, LOCALE_ITIME, d, 4); lstrcpyA(b, d[0] == '0' ? "12HourClock" : "24HourClock"); }
    else if (!strcmp(m, "get_Currencies")) { b[0] = 0; if (f) f(l, LOCALE_SINTLSYMBOL, b, 8); b[3] = 0; if (!b[0]) lstrcpyA(b, "USD"); }
    else if (strcmp(m, "get_Languages")) return WRT_PASS;
    *(void **)a[1] = NULL; if ((v = wv_view("String")) == NULL) return E_OUTOFMEMORY; s = hs_a(b); wv_add(v, &s); hs_del(s);
    return wo_out(v, (void *)a[1]);
}
static const WM M_GB[] = { { "*", (void *)gb_any }, { NULL, NULL } };
static const WM M_BT[] = { { "*", (void *)bt_any }, { NULL, NULL } };
static const WM M_BE[] = { { "*", (void *)be_any }, { NULL, NULL } };
static const WM M_NTS[] = { { "*", (void *)nt_maker }, { NULL, NULL } };
static const WM M_NT[] = { { "*", (void *)nt_any }, { NULL, NULL } };
static const WM M_NTF[] = { { "*", (void *)nt_make }, { NULL, NULL } };

/* ---- the clipboard: text and what a program keeps in a DataPackage ----------------------------------------------- */
#define DT "Windows.ApplicationModel.DataTransfer."
static HRESULT dp_init(WO *o) { WO *m = wmap_new("String", "Object", 0); if (!m) return E_OUTOFMEMORY; o->bag = 1; wrt_put_own(o, "*data", m); return S_OK; }
static void dp_put(WO *o, const char *k, void *v) { WO *m = wo_of(wrt_get_o(o, "*data")); HS s = hs_a(k); if (m && v) wmap_put(m, &s, &v); hs_del(s); }
static void dp_text(WO *o, const char *k, HS t) { void *b = NULL; if (SUCCEEDED(wrt_box_s(t, &b))) { dp_put(o, k, b); RELEASE(b); } }
RAW(dp_any)
{
    static const struct { const char *m, *k; } T[] = { { "SetText", "Text" }, { "SetHtmlFormat", "HTML Format" }, { "SetRtf", "Rich Text Format" } }; const char *m = MN; int i; WO *d = wo_of(wrt_get_o(SELF, "*data"));
    for (i = 0; i < 3; i++) if (!strcmp(m, T[i].m)) { if (!a[1]) return E_INVALIDARG; dp_text(SELF, T[i].k, (HS)a[1]); return S_OK; }
    if (!strcmp(m, "SetUri")) { dp_put(SELF, "UniformResourceLocatorW", (void *)a[1]); return S_OK; }
    if (!strcmp(m, "SetData") && d) { HS k = (HS)a[1]; void *v = (void *)a[2]; if (!k || !v) return E_INVALIDARG; wmap_put(d, &k, &v); return S_OK; }
    if (!strcmp(m, "GetView")) { WO *v; OUT1; *(void **)a[1] = NULL; if ((v = wo_new(DT "DataPackageView")) == NULL) return E_OUTOFMEMORY; wrt_put_o(v, "*data", wo_def(d)); return wo_out(v, (void *)a[1]); }
    return WRT_PASS;
}
int wmap_at(WO *o, DWORD i, HS *k, HS *v);                   /* wrtcoll.c */
RAW(dv_any)
{
    static const struct { const char *m, *k; } T[] = { { "GetTextAsync", "Text" }, { "GetHtmlFormatAsync", "HTML Format" }, { "GetRtfAsync", "Rich Text Format" }, { "GetUriAsync", "UniformResourceLocatorW" } }; const char *m = MN; WO *d = wo_of(wrt_get_o(SELF, "*data")); int i; HS k, s = NULL; void **v;
    if (!d) return WRT_PASS;
    if (!strcmp(m, "Contains")) { if (!a[2]) return E_POINTER; k = (HS)a[1]; *(BYTE *)a[2] = (BYTE)(wmap_find(d, &k) != NULL); return S_OK; }
    if (!strcmp(m, "get_AvailableFormats")) { WO *l = wv_view("String"); HS x; OUT1; *(void **)a[1] = NULL; if (!l) return E_OUTOFMEMORY; for (i = 0; wmap_at(d, (DWORD)i, &k, &x); i++) wv_add(l, &k); return wo_out(l, (void *)a[1]); }
    if (!strcmp(m, "ReportOperationCompleted")) return S_OK;
    for (i = 0; i < 4; i++) if (!strcmp(m, T[i].m)) {
        int two = i == 0 && SLOT(h) == 13; HRESULT hr; if (two) k = hs_dup((HS)a[1]); else k = hs_a(T[i].k);
        v = (void **)wmap_find(d, &k); hs_del(k); if (i == 3) return wa_readyx(of_param(h, 0), NULL, v ? S_OK : (HRESULT)0x80040064L, v, (void *)a[1]);          /* DV_E_FORMATETC */
        if (v) wrt_unbox(*v, PT_STRING, &s); hr = wa_readyx(of_param(h, two ? 1 : 0), NULL, v ? S_OK : (HRESULT)0x80040064L, &s, (void *)a[two ? 2 : 1]); hs_del(s);
        return hr;
    }
    if (!strcmp(m, "GetDataAsync")) { k = (HS)a[1]; v = (void **)wmap_find(d, &k); return wa_readyx(of_param(h, 1), NULL, v ? S_OK : (HRESULT)0x80040064L, v, (void *)a[2]); }
    return WRT_PASS;
}
static HWND cb_owner(void) { CVIEW *v = wc_view(); if (!v) v = wc_main(); return v ? v->h : NULL; }
RAW(cb_any)
{
    const char *m = MN;
    if (!strcmp(m, "Flush")) return S_OK;                    /* (what is set is the clipboard's own at once) */
    if (!strcmp(m, "Clear")) { if (!OpenClipboard(cb_owner())) return HRESULT_FROM_WIN32(GetLastError()); EmptyClipboard(); CloseClipboard(); return S_OK; }
    if (!strcmp(m, "SetContent")) {
        WO *p = wo_of((void *)a[1]), *d = p ? wo_of(wrt_get_o(p, "*data")) : NULL; HS k = hs_a("Text"), s = NULL; void **v = d ? (void **)wmap_find(d, &k) : NULL; UINT n; const WCHAR *w; HGLOBAL g; char *b; int z; hs_del(k);
        if (!v) { wrt_once("Clipboard.SetContent: only text goes to the clipboard", ""); return E_NOTIMPL; } wrt_unbox(*v, PT_STRING, &s); w = hs_raw(s, &n);
        if (!OpenClipboard(cb_owner())) { hs_del(s); return HRESULT_FROM_WIN32(GetLastError()); } EmptyClipboard();
        if (!(GetVersion() & 0x80000000UL) && (g = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, n * 2 + 2)) != NULL) { WCHAR *q = (WCHAR *)GlobalLock(g); memcpy(q, w, n * 2); q[n] = 0; GlobalUnlock(g); SetClipboardData(CF_UNICODETEXT, g); }
        else { z = WideCharToMultiByte(CP_ACP, 0, w, (int)n, NULL, 0, NULL, NULL); if ((g = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, z + 1)) != NULL) { b = (char *)GlobalLock(g); WideCharToMultiByte(CP_ACP, 0, w, (int)n, b, z, NULL, NULL); b[z] = 0; GlobalUnlock(g); SetClipboardData(CF_TEXT, g); } }
        CloseClipboard(); hs_del(s); wrt_fire(SELF, "ContentChanged", NULL, NULL);
        return S_OK;
    }
    if (!strcmp(m, "GetContent")) {
        WO *p = wo_new(DT "DataPackage"), *v; HANDLE g; HS s = NULL; OUT1; *(void **)a[1] = NULL; if (!p) return E_OUTOFMEMORY;
        if (OpenClipboard(cb_owner())) {
            if (!(GetVersion() & 0x80000000UL) && (g = GetClipboardData(CF_UNICODETEXT)) != NULL) { const WCHAR *w = (const WCHAR *)GlobalLock(g); if (w) s = hs_new(w, -1); GlobalUnlock(g); }
            else if ((g = GetClipboardData(CF_TEXT)) != NULL) { const char *b = (const char *)GlobalLock(g); int n = b ? MultiByteToWideChar(CP_ACP, 0, b, -1, NULL, 0) : 0; WCHAR *w = n ? (WCHAR *)wrt_alloc(n * 2) : NULL; if (w) { MultiByteToWideChar(CP_ACP, 0, b, -1, w, n); s = hs_new(w, -1); wrt_free(w); } GlobalUnlock(g); }
            CloseClipboard();
        }
        if (s) { dp_text(p, "Text", s); hs_del(s); }
        if ((v = wo_new(DT "DataPackageView")) == NULL) { wo_rel(p); return E_OUTOFMEMORY; } wrt_put_o(v, "*data", wrt_get_o(p, "*data")); wo_rel(p);
        return wo_out(v, (void *)a[1]);
    }
    return WRT_PASS;
}
RAW(sf_any) { static const struct { const char *m, *k; } T[] = { { "get_Text", "Text" }, { "get_Uri", "UniformResourceLocatorW" }, { "get_Html", "HTML Format" }, { "get_Rtf", "Rich Text Format" }, { "get_Bitmap", "Bitmap" }, { "get_StorageItems", "Shell IDList Array" }, { "get_WebLink", "UniformResourceLocatorW" }, { "get_ApplicationLink", "ApplicationLink" } }; int i; OUT1; for (i = 0; i < 8; i++) if (!strcmp(MN, T[i].m)) { *(HS *)a[1] = hs_a(T[i].k); return S_OK; } return WRT_PASS; }
static const WM M_DP[] = { { "*", (void *)dp_any }, { NULL, NULL } };
static const WM M_DV[] = { { "*", (void *)dv_any }, { NULL, NULL } };
static const WM M_CB[] = { { "*", (void *)cb_any }, { NULL, NULL } };
static const WM M_SF[] = { { "*", (void *)sf_any }, { NULL, NULL } };

/* ---- hashes, HMAC, symmetric ciphers: BCrypt's ------------------------------------------------------------------------- */
#define CC "Windows.Security.Cryptography.Core."
static struct { LONG (WINAPI *open)(void **, const WCHAR *, const WCHAR *, DWORD); LONG (WINAPI *close)(void *, DWORD); LONG (WINAPI *hash)(void *, void **, BYTE *, DWORD, BYTE *, DWORD, DWORD); LONG (WINAPI *data)(void *, BYTE *, DWORD, DWORD); LONG (WINAPI *fin)(void *, BYTE *, DWORD, DWORD); LONG (WINAPI *kill)(void *);
    LONG (WINAPI *set)(void *, const WCHAR *, BYTE *, DWORD, DWORD); LONG (WINAPI *key)(void *, void **, BYTE *, DWORD, BYTE *, DWORD, DWORD); LONG (WINAPI *enc)(void *, BYTE *, DWORD, void *, BYTE *, DWORD, BYTE *, DWORD, DWORD *, DWORD); LONG (WINAPI *dec)(void *, BYTE *, DWORD, void *, BYTE *, DWORD, BYTE *, DWORD, DWORD *, DWORD); LONG (WINAPI *keyoff)(void *); } C;
static int crypt_there(void)
{
    static const char *const N[] = { "BCryptOpenAlgorithmProvider", "BCryptCloseAlgorithmProvider", "BCryptCreateHash", "BCryptHashData", "BCryptFinishHash", "BCryptDestroyHash", "BCryptSetProperty", "BCryptGenerateSymmetricKey", "BCryptEncrypt", "BCryptDecrypt", "BCryptDestroyKey" }; FARPROC f[11]; int i;
    if (C.keyoff) return 1; for (i = 0; i < 11; i++) if ((f[i] = wrt_shim(N[i])) == NULL) return 0; memcpy(&C, f, sizeof f); return 1;
}
#define NTHR(s) ((s) < 0 ? (HRESULT)((s) | 0x10000000L) : S_OK)
static const struct { const char *n; int len; } HA[] = { { "MD5", 16 }, { "SHA1", 20 }, { "SHA256", 32 }, { "SHA384", 48 }, { "SHA512", 64 } };
static int hash_no(HS s, int mac) { char b[40], *p = b; int i; hs_to_a(s, b, sizeof b); if (mac) { if (strncmp(b, "HMAC_", 5)) return -1; p += 5; } for (i = 0; i < 5; i++) if (!lstrcmpiA(p, HA[i].n)) return i; return -1; }
static HRESULT digest(int k, int mac, const BYTE *key, DWORD nk, const BYTE *p, DWORD n, void *out)
{
    WCHAR w[12]; void *al = NULL, *hh = NULL; BYTE r[64]; LONG s; int i; *(void **)out = NULL; if (!crypt_there()) return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
    for (i = 0; (w[i] = (BYTE)HA[k].n[i]) != 0; i++) ;
    s = C.open(&al, w, NULL, mac ? 8 : 0); if (s >= 0) s = C.hash(al, &hh, NULL, 0, mac ? (BYTE *)key : NULL, mac ? nk : 0, 0); if (s >= 0 && n) s = C.data(hh, (BYTE *)p, n, 0); if (s >= 0) s = C.fin(hh, r, HA[k].len, 0); if (hh) C.kill(hh); if (al) C.close(al, 0);
    return s < 0 ? NTHR(s) : wo_out(wrt_buffer(r, HA[k].len), out);
}
static const struct { const char *n; const char *alg, *mode; int block, pad; } SA[] = { { "AES_CBC", "AES", "ChainingModeCBC", 16, 0 }, { "AES_CBC_PKCS7", "AES", "ChainingModeCBC", 16, 1 }, { "AES_ECB", "AES", "ChainingModeECB", 16, 0 }, { "AES_ECB_PKCS7", "AES", "ChainingModeECB", 16, 1 },
    { "3DES_CBC", "3DES", "ChainingModeCBC", 8, 0 }, { "3DES_CBC_PKCS7", "3DES", "ChainingModeCBC", 8, 1 }, { "3DES_ECB", "3DES", "ChainingModeECB", 8, 0 }, { "3DES_ECB_PKCS7", "3DES", "ChainingModeECB", 8, 1 } };
static int wide(const char *a, WCHAR *w) { int i; for (i = 0; (w[i] = (BYTE)a[i]) != 0; i++) ; return i; }
RAW(cr_open)                                                 /* OpenAlgorithm of the three kinds; *k: which one */
{
    const char *i = NM(h->i->name), *c; int k = -1; WO *o; char b[40];
    if (strcmp(MN, "OpenAlgorithm")) return WRT_PASS; if (!a[2]) return E_POINTER; *(void **)a[2] = NULL;
    if (strstr(i, "IHash")) k = hash_no((HS)a[1], 0), c = CC "HashAlgorithmProvider"; else if (strstr(i, "IMac")) k = hash_no((HS)a[1], 1), c = CC "MacAlgorithmProvider";
    else { c = CC "SymmetricKeyAlgorithmProvider"; hs_to_a((HS)a[1], b, sizeof b); for (k = (int)(sizeof SA / sizeof *SA) - 1; k >= 0 && lstrcmpiA(SA[k].n, b); k--) ; }
    if (k < 0) { hs_to_a((HS)a[1], b, sizeof b); wrt_once("an algorithm that is not here:", b); return (HRESULT)0xD0000225L; }                /* STATUS_NOT_FOUND */
    if ((o = wo_new(c)) == NULL) return E_OUTOFMEMORY; o->bag = 1; wrt_put_s(o, "AlgorithmName", (HS)a[1]); wrt_put_i(o, "*k", k);
    if (c == NULL || strstr(c, "Symmetric")) wrt_put_i(o, "BlockLength", SA[k].block); else wrt_put_i(o, strstr(c, "Mac") ? "MacLength" : "HashLength", HA[k].len);
    return wo_out(o, (void *)a[2]);
}
RAW(cr_name) { char b[24], *q; const char *m = MN + 4, *i = NM(h->i->name); OUT1; if (h->op != 'g' || strlen(m) > 20) return WRT_PASS; if (strstr(i, "IHashAlgorithmNames")) lstrcpyA(b, m); else if (strstr(i, "IMacAlgorithmNames") && !strncmp(m, "Hmac", 4)) { lstrcpyA(b, "HMAC_"); lstrcatA(b, m + 4); } else if (strstr(i, "ISymmetricAlgorithmNames")) { int k = 0, n = 0; for (; m[k]; k++) { if (k && m[k] >= 'A' && m[k] <= 'Z') b[n++] = '_'; b[n++] = m[k]; } b[n] = 0; if (!strncmp(b, "Triple", 6)) return WRT_PASS; } else return WRT_PASS; for (q = b; *q; q++) if (*q >= 'a') *q -= 32; *(HS *)a[1] = hs_a(b); return S_OK; }         /* "Sha256": SHA256; "HmacSha1": HMAC_SHA1; "AesCbcPkcs7": AES_CBC_PKCS7 */
RAW(cr_data) { DWORD n = 0; BYTE *b; (void)h; if (strcmp(MN, "HashData")) return WRT_PASS; if (!a[2]) return E_POINTER; *(void **)a[2] = NULL; if (!a[1]) return E_POINTER; b = wrt_bufbytes((void *)a[1], &n); return digest(wrt_get_i(SELF, "*k", 0), 0, NULL, 0, b, n, (void *)a[2]); }
typedef struct { BYTE *b; DWORD n, cap; } ACC;
static void acfin(WO *o) { ACC *c = (ACC *)o->d; if (c) { wrt_free(c->b); wrt_free(c); } }
RAW(cr_new)                                                  /* CreateHash() of a hash; CreateHash(key) of an HMAC */
{
    int mac = strstr(NM(h->i->name), "IMac") != NULL, at = mac ? 2 : 1; WO *o; if (strcmp(MN, "CreateHash")) return WRT_PASS;
    if (!a[at]) return E_POINTER; *(void **)a[at] = NULL; if ((o = wo_new(CC "CryptographicHash")) == NULL || (o->d = wrt_alloc(sizeof(ACC))) == NULL) return E_OUTOFMEMORY; o->fin = acfin;
    wrt_put_i(o, "*k", wrt_get_i(SELF, "*k", 0)); wrt_put_i(o, "*mac", mac); if (mac) wrt_put_o(o, "*key", (void *)a[1]);
    return wo_out(o, (void *)a[at]);
}
RAW(cr_app)
{
    ACC *c = (ACC *)SELF->d; DWORD n = 0; BYTE *b; (void)h; if (!a[1] || !c) return E_POINTER; b = wrt_bufbytes((void *)a[1], &n);
    if (c->n + n > c->cap) { DWORD z = c->cap * 2 + n + 256; BYTE *q = (BYTE *)wrt_alloc(z); if (!q) return E_OUTOFMEMORY; if (c->b) memcpy(q, c->b, c->n); wrt_free(c->b); c->b = q; c->cap = z; }
    if (n && b) memcpy(c->b + c->n, b, n); c->n += n;
    return S_OK;
}
RAW(cr_val) { ACC *c = (ACC *)SELF->d; DWORD nk = 0; BYTE *k = NULL; HRESULT hr; (void)h; OUT1; if (!c) return E_FAIL; if (wrt_get_i(SELF, "*mac", 0)) k = wrt_bufbytes(wrt_get_o(SELF, "*key"), &nk); hr = digest(wrt_get_i(SELF, "*k", 0), wrt_get_i(SELF, "*mac", 0), k, nk, c->b, c->n, (void *)a[1]); c->n = 0; return hr; }
RAW(cr_key)                                                  /* CreateKey, CreateSymmetricKey: *what 1 HMAC, 2 a cipher */
{
    WO *o; DWORD n = 0; int mac = !strcmp(MN, "CreateKey"); if (!mac && strcmp(MN, "CreateSymmetricKey")) return mac ? S_OK : WRT_PASS; if (!a[2]) return E_POINTER; *(void **)a[2] = NULL; if (!a[1]) return E_POINTER; wrt_bufbytes((void *)a[1], &n);
    if (!mac && n != 16 && n != 24 && n != 32) return E_INVALIDARG;
    if ((o = wo_new(CC "CryptographicKey")) == NULL) return E_OUTOFMEMORY; o->bag = 1; wrt_put_i(o, "*what", mac ? 1 : 2); wrt_put_i(o, "*k", wrt_get_i(SELF, "*k", 0)); wrt_put_o(o, "*key", (void *)a[1]); wrt_put_i(o, "KeySize", (int)n * 8);
    return wo_out(o, (void *)a[2]);
}
static HRESULT cipher(WO *key, int dec, void *data, void *iv, void *out)
{
    int k = wrt_get_i(key, "*k", 0); WCHAR w[24]; BYTE v[16], *kb, *d, *r; DWORD nk = 0, n = 0, ni = 0, got = 0; void *al = NULL, *kh = NULL; LONG s; WO *o; HRESULT hr;
    *(void **)out = NULL; if (!crypt_there()) return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED); kb = wrt_bufbytes(wrt_get_o(key, "*key"), &nk); d = wrt_bufbytes(data, &n); memset(v, 0, sizeof v); if (iv) { BYTE *p = wrt_bufbytes(iv, &ni); if (ni > 16) ni = 16; if (p) memcpy(v, p, ni); }
    if (!SA[k].pad && n % SA[k].block) return E_INVALIDARG;
    if ((r = (BYTE *)wrt_alloc(n + 32)) == NULL) return E_OUTOFMEMORY;
    wide(SA[k].alg, w); s = C.open(&al, w, NULL, 0); if (s >= 0) { int c = wide(SA[k].mode, w); s = C.set(al, L"ChainingMode", (BYTE *)w, (c + 1) * 2, 0); }
    if (s >= 0) s = C.key(al, &kh, NULL, 0, kb, nk, 0);
    if (s >= 0) s = (dec ? C.dec : C.enc)(kh, d, n, NULL, strstr(SA[k].mode, "ECB") ? NULL : v, strstr(SA[k].mode, "ECB") ? 0 : SA[k].block, r, n + 32, &got, SA[k].pad ? 1 : 0);
    if (kh) C.keyoff(kh); if (al) C.close(al, 0);
    if (s < 0) hr = NTHR(s); else { o = wrt_buffer(r, got); hr = wo_out(o, out); }
    wrt_free(r);
    return hr;
}
RAW(ce_any)
{
    const char *m = MN; WO *k = wo_of((void *)a[1]); int what = k ? wrt_get_i(k, "*what", 0) : 0; DWORD nk = 0, n = 0, ns = 0; BYTE *kb, *d, *g; HRESULT hr;
    if (!strcmp(m, "Encrypt") || !strcmp(m, "Decrypt")) { if (!a[4]) return E_POINTER; *(void **)a[4] = NULL; return what == 2 && a[2] ? cipher(k, *m == 'D', (void *)a[2], (void *)a[3], (void *)a[4]) : E_INVALIDARG; }
    if (what != 1) return WRT_PASS;
    kb = wrt_bufbytes(wrt_get_o(k, "*key"), &nk); d = wrt_bufbytes((void *)a[2], &n);
    if (!strcmp(m, "Sign")) return a[3] ? digest(wrt_get_i(k, "*k", 0), 1, kb, nk, d, n, (void *)a[3]) : E_POINTER;
    if (!strcmp(m, "VerifySignature")) { void *u = NULL; BYTE *r, x = 0; DWORD i; if (!a[4]) return E_POINTER; *(BYTE *)a[4] = 0; hr = digest(wrt_get_i(k, "*k", 0), 1, kb, nk, d, n, &u); if (FAILED(hr)) return hr; r = wrt_bufbytes(u, &nk); g = wrt_bufbytes((void *)a[3], &ns); if (g && ns == nk) { for (i = 0; i < ns; i++) x |= (BYTE)(r[i] ^ g[i]); *(BYTE *)a[4] = (BYTE)!x; } RELEASE(u); return S_OK; }
    return WRT_PASS;
}
static const WM M_CRO[] = { { "*", (void *)cr_open }, { NULL, NULL } };
static const WM M_CRN[] = { { "*", (void *)cr_name }, { NULL, NULL } };
static const WM M_CRH[] = { { "HashData", (void *)cr_data }, { "CreateHash", (void *)cr_new }, { NULL, NULL } };
static const WM M_CRM[] = { { "CreateKey", (void *)cr_key }, { "CreateHash", (void *)cr_new }, { "CreateSymmetricKey", (void *)cr_key }, { NULL, NULL } };
static const WM M_CRC[] = { { "Append", (void *)cr_app }, { "GetValueAndReset", (void *)cr_val }, { NULL, NULL } };
static const WM M_CRE[] = { { "*", (void *)ce_any }, { NULL, NULL } };

const WI wrt_i_game[] = {
    { GI "IGamepadStatics", M_GPS, 1 }, { GI "IGamepad", M_GP, 1 }, { GI "IGamepadStatics2", M_GIN, 1 }, { GI "IRawGameControllerStatics", M_GIN, 1 }, { GI "IArcadeStickStatics*", M_GIN, 1 }, { GI "IRacingWheelStatics*", M_GIN, 1 }, { GI "IFlightStickStatics", M_GIN, 1 }, { GI "IUINavigationControllerStatics*", M_GIN, 1 }, { "Windows.Devices.Sensors.I*", M_SN, 1 },
    { UP "IMessageDialogFactory", M_MDF, 1 }, { UP "IMessageDialog", M_MD, 1 }, { UP "IUICommandFactory", M_UCF, 1 }, { "Windows.UI.ApplicationSettings.ISettingsCommandFactory", M_SCF, 1 }, { "Windows.System.Display.IDisplayRequest", M_DR, 1 }, { "Windows.UI.ViewManagement.IUIViewSettingsStatics", M_UV, 1 },
    { BKG "IBackgroundTaskRegistrationStatics*", M_BT, 1 }, { BKG "IBackgroundTaskBuilder", M_TB, 1 }, { BKG "IBackgroundTaskRegistration", M_TR, 1 }, { BKG "IMaintenanceTriggerFactory", M_TG, 1 }, { BKG "ITimeTriggerFactory", M_TG, 1 }, { BKG "ISystemTriggerFactory", M_TG, 1 }, { BKG "ISystemConditionFactory", M_TG, 1 }, { BKG "IPushNotificationTriggerFactory", M_TG, 1 }, { "Windows.System.UserProfile.IGlobalizationPreferencesStatics*", M_GB, 1 }, { BKG "IBackgroundExecutionManagerStatics*", M_BE, 1 },
    { NOT "IToastNotificationManagerStatics", M_NTS, 1 }, { NOT "ITileUpdateManagerStatics", M_NTS, 1 }, { NOT "IBadgeUpdateManagerStatics", M_NTS, 1 }, { NOT "IToastNotifier", M_NT, 1 }, { NOT "ITileUpdater", M_NT, 1 }, { NOT "ITileUpdater2", M_NT, 1 }, { NOT "IBadgeUpdater", M_NT, 1 }, { NOT "IToastNotificationFactory", M_NTF, 1 }, { NOT "ITileNotificationFactory", M_NTF, 1 }, { NOT "IBadgeNotificationFactory", M_NTF, 1 },
    { DT "IDataPackageView*", M_DV, 1 }, { DT "IDataPackage", M_DP, 1 }, { DT "IClipboardStatics", M_CB, 1 }, { DT "IStandardDataFormatsStatics*", M_SF, 1 },
    { CC "IHashAlgorithmProviderStatics", M_CRO, 1 }, { CC "IMacAlgorithmProviderStatics", M_CRO, 1 }, { CC "ISymmetricKeyAlgorithmProviderStatics", M_CRO, 1 }, { CC "IHashAlgorithmNamesStatics", M_CRN, 1 }, { CC "IMacAlgorithmNamesStatics", M_CRN, 1 }, { CC "ISymmetricAlgorithmNamesStatics", M_CRN, 1 },
    { CC "IHashAlgorithmProvider", M_CRH, 1 }, { CC "IMacAlgorithmProvider*", M_CRM, 1 }, { CC "ISymmetricKeyAlgorithmProvider", M_CRM, 1 }, { CC "IHashComputation", M_CRC, 1 }, { CC "ICryptographicEngineStatics", M_CRE, 1 }, { NULL, NULL, 0 } };
const WC wrt_c_game[] = { { "Windows.UI.ApplicationSettings.SettingsCommand", NULL, 1 }, { BKG "BackgroundTaskBuilder", NULL, 1 }, { BKG "MaintenanceTrigger", NULL, 1 }, { BKG "TimeTrigger", NULL, 1 }, { BKG "SystemTrigger", NULL, 1 }, { BKG "SystemCondition", NULL, 1 }, { BKG "PushNotificationTrigger", NULL, 1 }, { UP "MessageDialog", md_init, 1 }, { UP "UICommand", NULL, 1 }, { DT "DataPackage", dp_init, 1 }, { DT "DataPackageView", NULL, 1 }, { DT "DataPackagePropertySet", wmap_init, 1 }, { NULL, NULL, 0 } };
