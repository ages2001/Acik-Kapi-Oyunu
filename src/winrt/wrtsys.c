/*
 * wrtsys.c - RetroExtender's Windows Runtime: the package, its data, addresses, the system
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Package, PackageId, ApplicationData with its settings (kept in SETTINGS.DAT
 * of the package's data folder), Uri, Launcher, ApiInformation, AnalyticsInfo,
 * MemoryManager, ApplicationLanguages and other classes that only answer
 * questions.
 *
 * What version of Windows a program is told: the least one its manifest asks
 * for (10.0.10240 at least).  It then uses nothing newer than what every
 * Windows it runs on has to have, and ApiInformation says the same.
 */
#include "wrt.h"
#include "wrtcore.h"
int wrt_go(void *uri);
#include "../common/rexlegacy.h"
#define OUTP(x) if (!out) return E_POINTER; *out = (x); return S_OK
static void put_b(WO *o, const char *k, int v) { BYTE b = (BYTE)(v != 0); wrt_put(o, k, 'b', &b, 1); }
static void put_a(WO *o, const char *k, const char *s) { HS h = hs_a(s); wrt_put_s(o, k, h); hs_del(h); }

/* ---- the package ------------------------------------------------------------------------ */
const WPK *wrt_package(void)
{
    static WPK *k; char exe[MAX_PATH]; WPK *n;
    if (k) return k;
    n = (WPK *)wrt_alloc(sizeof *n); if (!n) { static WPK z; return &z; }
    GetModuleFileNameA(NULL, exe, MAX_PATH);
    if (!rexa_find(exe, n)) {                                /* a program without a package: answers for the few who ask all the same */
        const char *b = exe, *p; for (p = exe; *p; p++) if (*p == '\\') b = p + 1;
        lstrcpyA(n->name, b); lstrcpyA(n->app, "App"); lstrcpyA(n->display, b);
    }
    k = n;                                                   /* (looking up its names asks for the package again) */
    { HS s = NULL; int i; char *f[4]; f[0] = n->display; f[1] = n->pubdisp; f[2] = n->desc; f[3] = n->appname; for (i = 0; i < 4; i++) if (!strncmp(f[i], "ms-resource:", 12) && (s = wrt_resource(n->dir, f[i], NULL)) != NULL) { hs_to_a(s, f[i], 128); hs_del(s); } }
    if (wrt_tracing) wrt_log("package \"%s\" in %s, program %s, entry point %s", n->have ? n->full : "(none)", n->dir, n->app, n->entry);
    return k;
}
WORD wrt_build(void)                                         /* of the Windows 10 we say we are */
{
    static WORD b; WORD v[4];
    if (b) return b;
    rexa_ver(wrt_package()->minos, v); b = v[0] == 10 && v[2] > 10240 ? v[2] : 10240; if (b > 19041) b = 19041;
    return b;
}
int wrt_contract(void) { WORD b = wrt_build(); return b >= 19041 ? 10 : b >= 18362 ? 8 : b >= 17763 ? 7 : b >= 17134 ? 6 : b >= 16299 ? 5 : b >= 15063 ? 4 : b >= 14393 ? 3 : b >= 10586 ? 2 : 1; }

/* folders: by REXSHIM's functions, which know long names on every drive */
static BOOL mkdirs(WCHAR *p)
{
    typedef BOOL (WINAPI *P)(LPCWSTR, LPSECURITY_ATTRIBUTES); P f = (P)wrt_shim("CreateDirectoryW"); int i; BOOL r = FALSE;
    if (!f) return FALSE;
    for (i = 3; ; i++) if (!p[i] || p[i] == '\\') { WCHAR c = p[i]; p[i] = 0; r = f(p, NULL) || GetLastError() == ERROR_ALREADY_EXISTS; p[i] = c; if (!c) return r; }
}
const WCHAR *wrt_datadirw(int which)
{
    static const char *const sub[] = { "LocalState", "RoamingState", "TempState", "LocalCache", "Settings", "SystemAppData", "AC" }; static WCHAR d[7][MAX_PATH]; char a[MAX_PATH];
    if (which < 0 || which > 6) which = 0;
    if (!d[which][0]) {
        typedef HRESULT (WINAPI *P)(HWND, int, HANDLE, DWORD, LPSTR); P f = (P)wrt_shim("SHGetFolderPathA"); int n;
        if (!f || FAILED(f(NULL, 0x001C | 0x8000, NULL, 0, a)) || !a[0]) { GetWindowsDirectoryA(a, MAX_PATH); }                 /* CSIDL_LOCAL_APPDATA */
        n = lstrlenA(a); if (n && a[n - 1] == '\\') a[--n] = 0;
        wsprintfA(a + n, "\\Packages\\%.120s\\%s", wrt_package()->have ? wrt_package()->family : wrt_package()->name, sub[which]);
        MultiByteToWideChar(CP_ACP, 0, a, -1, d[which], MAX_PATH);
        if (!mkdirs(d[which])) wrt_log("the folder %s cannot be made: error %lu", a, GetLastError());
    }
    return d[which];
}
static HRESULT ver8(WO *o, const char *k, const WORD *v) { wrt_put(o, k, 'v', v, 8); return S_OK; }
/* PackageSignatureKind by the package's own signature file, as far as it can be
 * read without checking it: 0 none, 3 the certificate is one of the Store's,
 * 1 somebody else's (Developer) */
static int signer(const char *dir)
{
    static const char ST[] = "Microsoft Marketplace CA"; char f[MAX_PATH]; HANDLE h; DWORD n, i; BYTE *b; int r = 0;
    wsprintfA(f, "%.230s\\AppxSignature.p7x", dir); h = wrt_open(f); if (h == INVALID_HANDLE_VALUE) return 0;
    n = GetFileSize(h, NULL); b = n && n < 0x100000UL ? (BYTE *)wrt_alloc(n) : NULL;
    if (b && ReadFile(h, b, n, &n, NULL)) { r = 1; for (i = 0; i + sizeof ST - 1 <= n; i++) if (!memcmp(b + i, ST, sizeof ST - 1)) { r = 3; break; } }
    wrt_free(b); CloseHandle(h);
    return r;
}
static HRESULT pk_init(WO *o)
{
    const WPK *p = wrt_package(); WO *id = wo_new("Windows.ApplicationModel.PackageId"); WORD v[4]; LONGLONG t = 0; WCHAR w[MAX_PATH]; HS h; WIN32_FIND_DATAA fd; HANDLE f;
    if (!id) return E_OUTOFMEMORY;
    v[0] = p->ver[0]; v[1] = p->ver[1]; v[2] = p->ver[2]; v[3] = p->ver[3];
    put_a(id, "Name", p->name); ver8(id, "Version", v); wrt_put_i(id, "Architecture", !lstrcmpiA(p->arch, "neutral") ? 11 : !lstrcmpiA(p->arch, "x64") ? 9 : 0); put_a(id, "ResourceId", p->resid); put_a(id, "Publisher", p->publisher); put_a(id, "PublisherId", p->pubid); put_a(id, "FullName", p->full); put_a(id, "FamilyName", p->family); put_a(id, "ProductId", ""); put_a(id, "Author", "");
    wrt_put_own(o, "Id", id); put_b(o, "IsFramework", p->framework); put_a(o, "DisplayName", p->display); put_a(o, "PublisherDisplayName", p->pubdisp); put_a(o, "Description", p->desc); put_b(o, "IsResourcePackage", 0); put_b(o, "IsBundle", 0); put_b(o, "IsDevelopmentMode", 0); put_b(o, "IsOptional", 0);
    MultiByteToWideChar(CP_ACP, 0, p->dir, -1, w, MAX_PATH); h = hs_new(w, -1); wrt_put_own(o, "InstalledLocation", wrt_folder(h)); wrt_put_s(o, "InstalledPath", h); wrt_put_s(o, "EffectivePath", h); hs_del(h);
    { char l[200]; int i; wsprintfA(l, "ms-appx:///%.160s", p->logo); for (i = 0; l[i]; i++) if (l[i] == '\\') l[i] = '/'; h = hs_a(l); wrt_put_own(o, "Logo", wrt_uri(h)); hs_del(h); }
    wrt_put_i(o, "SignatureKind", signer(p->dir));
    if ((f = FindFirstFileA(p->dir, &fd)) != INVALID_HANDLE_VALUE) { t = (LONGLONG)fd.ftLastWriteTime.dwHighDateTime << 32 | fd.ftLastWriteTime.dwLowDateTime; FindClose(f); }
    wrt_put(o, "InstalledDate", 'v', &t, 8); wrt_put(o, "InstallDate", 'v', &t, 8); wrt_put_own(o, "Dependencies", wv_view("Windows.ApplicationModel.Package"));
    return S_OK;
}
static HRESULT WINAPI pk_cur(WF *t, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL; if (!wrt_package()->have) return wrt_error((HRESULT)0x80073D54L, "The process has no package identity.");               /* APPMODEL_ERROR_NO_PACKAGE */
    if (!wrt_prop(t->o, "*cur")) wrt_put_own(t->o, "*cur", wo_new("Windows.ApplicationModel.Package"));
    if ((*out = wrt_get_o(t->o, "*cur")) == NULL) return E_OUTOFMEMORY;
    ADDREF(*out);
    return S_OK;
}
static HRESULT WINAPI pk_status(WF *t, void **out)
{
    static const char *const no[] = { "NotAvailable", "PackageOffline", "DataOffline", "Disabled", "NeedsRemediation", "LicenseIssue", "Modified", "Tampered", "DependencyIssue", "Servicing", "DeploymentInProgress", "IsPartiallyStaged", NULL }; WO *o = wo_new("Windows.ApplicationModel.PackageStatus"); int i;
    (void)t; if (!out) return E_POINTER; *out = NULL; if (!o) return E_OUTOFMEMORY;
    for (i = 0; no[i]; i++) put_b(o, no[i], 0);
    return wo_out(o, out);
}
static const WM M_PKS[] = { { "get_Current", (void *)pk_cur }, { NULL, NULL } };
static const WM M_PK3[] = { { "get_Status", (void *)pk_status }, { NULL, NULL } };

/* ---- settings: ApplicationDataContainer --------------------------------------------------------- */
/* SETTINGS.DAT: "RWS1", then a container: DWORD values { name, type, value }, DWORD containers { name, container };
 * a text is WORD length + letters; type: PropertyType, | 1024 an array (DWORD number of items before it), 1000 a composite value (values as above) */
typedef struct { BYTE *b; DWORD n, cap, at; int bad; } BUF;
static void bput(BUF *b, const void *p, DWORD n) { if (b->n + n > b->cap) { DWORD c = b->cap * 2 + n + 256; BYTE *q = (BYTE *)wrt_alloc(c); if (!q) { b->bad = 1; return; } if (b->b) memcpy(q, b->b, b->n); wrt_free(b->b); b->b = q; b->cap = c; } memcpy(b->b + b->n, p, n); b->n += n; }
static int bget(BUF *b, void *p, DWORD n) { if (b->bad || b->at + n > b->n) { b->bad = 1; memset(p, 0, n); return 0; } memcpy(p, b->b + b->at, n); b->at += n; return 1; }
static void bputs(BUF *b, HS s) { UINT n; const WCHAR *w = hs_raw(s, &n); bput(b, &n, 4); bput(b, w, n * 2); }
static HS bgets(BUF *b) { DWORD n; HS s = NULL; WCHAR *w; bget(b, &n, 4); if (b->bad || n > 0x100000UL || b->at + n * 2 > b->n) { if (n) b->bad = 1; return NULL; } if ((w = (WCHAR *)wrt_alloc(n * 2 + 2)) != NULL) { bget(b, w, n * 2); s = hs_new(w, (int)n); wrt_free(w); } return s; }
static const BYTE g_pz[] = { 0, 1, 2, 2, 4, 4, 8, 8, 4, 8, 2, 1, 0, 0, 8, 8, 16, 8, 8, 16 };
static WO *g_set[2]; static int g_dirty[2]; static DWORD g_when[2]; static int g_loading;
static void vals_out(BUF *b, WO *m)
{
    DWORD i, n = 0, at = b->n; WVEC *k = &((WVEC *)m->d)[0], *v = &((WVEC *)m->d)[1];
    bput(b, &n, 4);
    for (i = 0; i < k->n; i++) {
        void *u = ((void **)v->b)[i]; int t; BYTE q[16]; WO *o = wo_of(u); HS s;
        if (o && wo_is(o, "Windows.Storage.ApplicationDataCompositeValue")) { bputs(b, ((HS *)k->b)[i]); t = 1000; bput(b, &t, 4); vals_out(b, o); n++; continue; }
        t = wrt_box_kind(u);
        if (t > 0 && t < 20 && t != PT_OBJECT) {
            memset(q, 0, sizeof q); if (!wrt_unbox(u, t, q)) continue;
            bputs(b, ((HS *)k->b)[i]); bput(b, &t, 4); if (t == PT_STRING) { s = *(HS *)q; bputs(b, s); hs_del(s); } else bput(b, q, g_pz[t]);
            n++;
        } else if (t >= 1024) {                              /* an array: the number of its items before them */
            DWORD k2, cnt; const BYTE *it; int e = t & 1023;
            if (e >= 20 || e == PT_OBJECT || !wrt_box_items(u, &cnt, &it)) { wrt_once("a setting of this kind is not kept:", "an array"); continue; }
            bputs(b, ((HS *)k->b)[i]); bput(b, &t, 4); bput(b, &cnt, 4);
            for (k2 = 0; k2 < cnt; k2++) if (e == PT_STRING) bputs(b, ((HS const *)it)[k2]); else bput(b, it + k2 * g_pz[e], g_pz[e]);
            n++;
        } else wrt_once("a setting of this kind is not kept:", "");
    }
    *(DWORD *)(b->b + at) = n;
}
static void vals_in(BUF *b, WO *m)
{
    DWORD n; HS k, s; int t; BYTE q[16]; void *u;
    for (bget(b, &n, 4); n && !b->bad; n--) {
        k = bgets(b); bget(b, &t, 4); u = NULL;
        if (t == 1000) { WO *c = wo_new("Windows.Storage.ApplicationDataCompositeValue"); if (!c) break; vals_in(b, c); wo_out(c, &u); }
        else if (t == PT_STRING) { s = bgets(b); wrt_box_s(s, &u); hs_del(s); }
        else if (t >= 1024 && (t & 1023) < 20 && (g_pz[t & 1023] || (t & 1023) == PT_STRING)) {
            DWORD cnt, j; int e = t & 1023; BYTE *it; bget(b, &cnt, 4); if (b->bad || cnt > b->n) { b->bad = 1; hs_del(k); break; }
            if ((it = (BYTE *)wrt_alloc(cnt * (e == PT_STRING ? 4 : g_pz[e]) + 1)) != NULL) { for (j = 0; j < cnt; j++) if (e == PT_STRING) ((HS *)it)[j] = bgets(b); else bget(b, it + j * g_pz[e], g_pz[e]); if (!b->bad) wrt_box_array(e, it, cnt, &u); if (e == PT_STRING) for (j = 0; j < cnt; j++) hs_del(((HS *)it)[j]); wrt_free(it); }
        }
        else if (t > 0 && t < 20 && g_pz[t]) { bget(b, q, g_pz[t]); wrt_box(t, q, &u); } else b->bad = 1;
        if (u) { wmap_put(m, &k, &u); RELEASE(u); }
        hs_del(k);
    }
}
static void cont_out(BUF *b, WO *c)
{
    WO *v = (WO *)c->d, *s = wo_of(wrt_get_o(c, "Containers")); DWORD i, n = 0; WVEC *k = s ? (WVEC *)s->d : NULL;
    vals_out(b, v); if (k) n = k->n; bput(b, &n, 4);
    for (i = 0; i < n; i++) { bputs(b, ((HS *)k->b)[i]); cont_out(b, wo_of(((void **)k[1].b)[i])); }
}
static WO *cont_new(HS name, int loc); 
static void cont_in(BUF *b, WO *c)
{
    DWORD n; WO *s = wo_of(wrt_get_o(c, "Containers"));
    vals_in(b, (WO *)c->d);
    for (bget(b, &n, 4); n && !b->bad; n--) { HS k = bgets(b); WO *x = cont_new(k, wrt_get_i(c, "Locality", 0)); void *u; if (!x) break; cont_in(b, x); u = wo_def(x); if (s) wmap_put(s, &k, &u); wo_rel(x); hs_del(k); }
}
static HANDLE set_file(int loc, DWORD acc, DWORD how)
{
    typedef HANDLE (WINAPI *P)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE); P f = (P)wrt_shim("CreateFileW"); WCHAR p[MAX_PATH + 16];
    lstrcpyW(p, wrt_datadirw(4)); lstrcatW(p, loc ? L"\\ROAMING.DAT" : L"\\SETTINGS.DAT");
    return f ? f(p, acc, FILE_SHARE_READ, NULL, how, FILE_ATTRIBUTE_NORMAL, NULL) : INVALID_HANDLE_VALUE;
}
static void set_save(int loc)
{
    BUF b; HANDLE h; DWORD w;
    if (!g_set[loc]) return;
    memset(&b, 0, sizeof b); wrt_lock(); g_dirty[loc] = 0; bput(&b, "RWS1", 4); cont_out(&b, g_set[loc]); wrt_unlock();
    if (!b.bad && (h = set_file(loc, GENERIC_WRITE, CREATE_ALWAYS)) != INVALID_HANDLE_VALUE) { WriteFile(h, b.b, b.n, &w, NULL); CloseHandle(h); } else wrt_log("the settings cannot be written: error %lu", GetLastError());
    wrt_free(b.b); g_when[loc] = GetTickCount();
}
void wrt_flush(void) { int i; for (i = 0; i < 2; i++) if (g_dirty[i]) set_save(i); }                  /* at the program's end */
static void set_note(WO *m, int what, DWORD at) { int loc = m->bag >> 8 & 1; (void)what; (void)at; if (g_loading) return; g_dirty[loc] = 1; if (GetTickCount() - g_when[loc] > 1000) set_save(loc); }
static WO *cont_new(HS name, int loc)
{
    WO *c = wo_new("Windows.Storage.ApplicationDataContainer"), *v = wo_new("Windows.Storage.ApplicationDataContainerSettings");
    if (!c || !v) return NULL;
    v->bag |= loc << 8; ((WVEC *)v->d)->changed = set_note; c->d = v;             /* (held by the property) */
    wrt_put_own(c, "Values", v); wrt_put_s(c, "Name", name); wrt_put_i(c, "Locality", loc); wrt_put_own(c, "Containers", wmap_new("String", "Windows.Storage.ApplicationDataContainer", 2));
    return c;
}
static WO *settings(int loc)
{
    wrt_lock();
    if (!g_set[loc]) {
        WO *c = cont_new(NULL, loc); HANDLE h; BUF b; char m[4];
        memset(&b, 0, sizeof b); g_loading = 1;
        if (c && (h = set_file(loc, GENERIC_READ, OPEN_EXISTING)) != INVALID_HANDLE_VALUE) {
            b.n = GetFileSize(h, NULL); if (b.n > 8 && b.n < 0x2000000UL && (b.b = (BYTE *)wrt_alloc(b.n)) != NULL) { DWORD r; if (ReadFile(h, b.b, b.n, &r, NULL) && r == b.n && bget(&b, m, 4) && !memcmp(m, "RWS1", 4)) cont_in(&b, c); }
            CloseHandle(h); wrt_free(b.b); if (b.bad) wrt_log("the settings are damaged: what could be read is used");
        }
        g_loading = 0; g_set[loc] = c;
    }
    wrt_unlock();
    return g_set[loc];
}
static HRESULT WINAPI ac_create(WF *t, HS name, int how, void **out)
{
    WO *s = wo_of(wrt_get_o(t->o, "Containers")), *c; void **p, *u;
    if (!out) return E_POINTER;
    *out = NULL; if (!s) return E_FAIL;
    if ((p = (void **)wmap_find(s, &name)) != NULL) { ADDREF(*p); *out = *p; return S_OK; }
    if (how == 1) return wrt_error((HRESULT)0x80070490L, "There is no such container.");
    if ((c = cont_new(name, wrt_get_i(t->o, "Locality", 0))) == NULL) return E_OUTOFMEMORY;
    u = wo_def(c); wmap_put(s, &name, &u); set_note((WO *)t->o->d, 1, 0);
    return wo_out(c, out);
}
static HRESULT WINAPI ac_delete(WF *t, HS name)
{
    WO *s = wo_of(wrt_get_o(t->o, "Containers")); WVEC *k = s ? (WVEC *)s->d : NULL; DWORD i;
    for (i = 0; k && i < k->n; i++) if (hs_same(((HS *)k->b)[i], name)) { hs_del(((HS *)k->b)[i]); RELEASE(((void **)k[1].b)[i]); memmove((HS *)k->b + i, (HS *)k->b + i + 1, (k->n - i - 1) * 4); memmove((void **)k[1].b + i, (void **)k[1].b + i + 1, (k->n - i - 1) * 4); k->n--; k[1].n--; k->stamp++; break; }
    set_note((WO *)t->o->d, 2, 0);
    return S_OK;
}
static const WM M_AC[] = { { "CreateContainer", (void *)ac_create }, { "DeleteContainer", (void *)ac_delete }, { NULL, NULL } };

/* ---- ApplicationData --------------------------------------------------------------------------------- */
static HRESULT folder_of(int which, void **out) { HS h; WO *f; if (!out) return E_POINTER; *out = NULL; h = hs_new(wrt_datadirw(which), -1); f = wrt_folder(h); hs_del(h); return wo_out(f, out); }
static HRESULT WINAPI ad_cur(WF *t, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL; if (!wrt_package()->have) return wrt_error((HRESULT)0x80073D54L, "The process has no package identity.");
    if (!wrt_prop(t->o, "*cur")) wrt_put_own(t->o, "*cur", wo_new("Windows.Storage.ApplicationData"));
    if ((*out = wrt_get_o(t->o, "*cur")) == NULL) return E_OUTOFMEMORY;
    ADDREF(*out);
    return S_OK;
}
static HRESULT WINAPI ad_lset(WF *t, void **out) { (void)t; if (!out) return E_POINTER; return wo_give(settings(0), out); }
static HRESULT WINAPI ad_rset(WF *t, void **out) { (void)t; if (!out) return E_POINTER; return wo_give(settings(1), out); }
static HRESULT WINAPI ad_lf(WF *t, void **out) { (void)t; return folder_of(0, out); }
static HRESULT WINAPI ad_rf(WF *t, void **out) { (void)t; return folder_of(1, out); }
static HRESULT WINAPI ad_tf(WF *t, void **out) { (void)t; return folder_of(2, out); }
static HRESULT WINAPI ad_cf(WF *t, void **out) { (void)t; return folder_of(3, out); }
static int g_adver = -1;
static HRESULT WINAPI ad_ver(WF *t, DWORD *out) { (void)t; if (g_adver < 0) { HS k = hs_a("*version"); void **p = (void **)wmap_find((WO *)settings(0)->d, &k); int v = 0; if (p) wrt_unbox(*p, PT_I4, &v); g_adver = v; hs_del(k); } OUTP((DWORD)g_adver); }
/* SetVersionAsync: the program's handler brings its data to the new version; the number is kept when it is through, also when it takes its time (GetDeferral) */
typedef struct { WO *op; LONG open; DWORD want; } SVR;
static void sv_end(SVR *v) { HS k; void *b = NULL; int n = (int)v->want; if (rexl_add(&v->open, -1) != 0) return; k = hs_a("*version"); wrt_box(PT_I4, &n, &b); if (b) { wmap_put((WO *)settings(0)->d, &k, &b); RELEASE(b); } hs_del(k); g_adver = n; set_note((WO *)settings(0)->d, 1, 0); wa_done(v->op, S_OK, NULL); wo_rel(v->op); wrt_free(v); }
static HRESULT WINAPI svd_done(WF *t) { SVR *v = (SVR *)t->o->d; t->o->d = NULL; if (v) sv_end(v); return S_OK; }
static HRESULT WINAPI svr_defer(WF *t, void **out) { SVR *v = (SVR *)t->o->d; WO *o; if (!out) return E_POINTER; *out = NULL; if (!v) return (HRESULT)0x8000000EL; if ((o = wo_new("Windows.Storage.SetVersionDeferral")) == NULL) return E_OUTOFMEMORY; o->d = v; rexl_add(&v->open, 1); return wo_out(o, out); }
static const WM M_SVR[] = { { "GetDeferral", (void *)svr_defer }, { NULL, NULL } };
static const WM M_SVD[] = { { "Complete", (void *)svd_done }, { NULL, NULL } };
static HRESULT WINAPI ad_setver(WF *t, DWORD want, IUnknown *h, void **out)
{
    SVR *v; WO *r; DWORD now = 0; HRESULT hr; if (!out) return E_POINTER; *out = NULL; ad_ver(t, &now); if ((v = (SVR *)wrt_alloc(sizeof *v)) == NULL) return E_OUTOFMEMORY;
    if ((v->op = wa_op(NULL)) == NULL || (r = wo_new("Windows.Storage.SetVersionRequest")) == NULL) { if (v->op) wo_rel(v->op); wrt_free(v); return E_OUTOFMEMORY; }
    v->want = want; v->open = 1; wo_ref(v->op); hr = wo_out(v->op, out); if (FAILED(hr)) { wo_rel(v->op); wo_rel(r); wrt_free(v); return hr; }
    wrt_put(r, "CurrentVersion", 'i', &now, 4); wrt_put(r, "DesiredVersion", 'i', &want, 4); r->d = v;
    if (h) hr = ((HRESULT (WINAPI *)(void *, void *))VT(h)[3])(h, wo_def(r)); r->d = NULL; wo_rel(r);
    if (FAILED(hr)) { wa_done(v->op, hr, NULL); wo_rel(v->op); if (v->open == 1) wrt_free(v); return S_OK; } sv_end(v); return S_OK;
}
static HRESULT WINAPI ad_quota(WF *t, LONGLONG *out) { (void)t; OUTP(0); }                /* KB that go to the user's other computers: none do */
static HRESULT WINAPI ad_signal(WF *t) { wrt_fire_own(t->o, "DataChanged", NULL); return S_OK; }
static const WM M_AD[] = { { "get_Version", (void *)ad_ver }, { "get_LocalSettings", (void *)ad_lset }, { "get_RoamingSettings", (void *)ad_rset }, { "get_LocalFolder", (void *)ad_lf }, { "get_RoamingFolder", (void *)ad_rf }, { "get_TemporaryFolder", (void *)ad_tf }, { "get_RoamingStorageQuota", (void *)ad_quota }, { "SignalDataChanged", (void *)ad_signal }, { "SetVersionAsync", (void *)ad_setver }, { NULL, NULL } };
static HRESULT WINAPI ad_pub(WF *t, HS name, void **out)       /* shared by the programs of one publisher; only what the manifest names (PublisherCacheFolders) */
{
    WCHAR w[MAX_PATH + 80]; const WCHAR *f = wrt_datadirw(0), *u; int n, k; char id[80], b[80]; const char *fam = wrt_package()->family, *q = strrchr(fam, '_'); HS h; WO *o; (void)t; if (!out) return E_POINTER; *out = NULL; u = hs_raw(name, NULL); if (!name || hs_isa(name, "..") || !q) return E_INVALIDARG;
    for (k = 0; u[k]; k++) if (u[k] == '\\' || u[k] == '/' || u[k] == ':') return E_INVALIDARG; hs_to_a(name, b, sizeof b); for (n = 0; f[n] && n < MAX_PATH - 1; n++) w[n] = f[n]; w[n] = 0; for (k = 0; n > 0 && k < 3; n--) if (w[n - 1] == '\\') k++;          /* ...\Packages\FAMILY\LocalState */
    w[n] = 0; wsprintfA(id, "\\Publishers\\%.40s", q + 1); for (k = 0; id[k]; k++) { w[n++] = (WCHAR)(BYTE)id[k]; w[n] = 0; if (id[k + 1] == '\\' || !id[k + 1]) CreateDirectoryW(w, NULL); } w[n++] = '\\'; for (k = 0; u[k] && k < 60; k++) w[n++] = u[k]; w[n] = 0; CreateDirectoryW(w, NULL);
    h = hs_new(w, -1); o = wrt_folder(h); hs_del(h); return wo_out(o, out);
}
static const WM M_AD3[] = { { "GetPublisherCacheFolder", (void *)ad_pub }, { NULL, NULL } };
static const WM M_AD2[] = { { "get_LocalCacheFolder", (void *)ad_cf }, { NULL, NULL } };
static const WM M_ADS[] = { { "get_Current", (void *)ad_cur }, { NULL, NULL } };

/* ---- Uri ------------------------------------------------------------------------------------------------- */
typedef struct { WCHAR *s; int n, sch, us, ue, ps, pe, hs, he, port, pa, pq, pf; } URI;       /* places in s: scheme's end, user, password, host, path, query, fragment */
static void ufin(WO *o) { URI *u = (URI *)o->d; if (u) { wrt_free(u->s); wrt_free(u); } }
static int uparse(URI *u)
{
    int i = 0, e; WCHAR *s = u->s;
    while (i < u->n && ((s[i] | 32) >= 'a' && (s[i] | 32) <= 'z' || (i && (s[i] >= '0' && s[i] <= '9' || s[i] == '+' || s[i] == '-' || s[i] == '.')))) { if (s[i] >= 'A' && s[i] <= 'Z') s[i] += 32; i++; }
    if (i < 2 || i >= u->n || s[i] != ':') return 0;
    u->sch = i++; u->port = 0;
    if (i + 1 < u->n && s[i] == '/' && s[i + 1] == '/') {
        int k; i += 2; for (e = i; e < u->n && s[e] != '/' && s[e] != '?' && s[e] != '#' && s[e] != '\\'; e++) ;
        for (k = i; k < e && s[k] != '@'; k++) ;
        if (k < e) { u->us = i; for (u->ue = i; u->ue < k && s[u->ue] != ':'; u->ue++) ; u->ps = u->ue < k ? u->ue + 1 : k; u->pe = k; i = k + 1; }
        u->hs = i; for (k = e; k > i && s[k - 1] >= '0' && s[k - 1] <= '9'; k--) ;
        if (k > i && k < e && s[k - 1] == ':') { int q; for (q = k; q < e; q++) u->port = u->port * 10 + s[q] - '0'; u->he = k - 1; } else u->he = e;
        for (k = u->hs; k < u->he; k++) if (s[k] >= 'A' && s[k] <= 'Z') s[k] += 32;
        i = e;
    }
    u->pa = i; while (i < u->n && s[i] != '?' && s[i] != '#') { if (s[i] == '\\') s[i] = '/'; i++; }
    u->pq = i; while (i < u->n && s[i] != '#') i++;
    u->pf = i;
    return 1;
}
static int schm(const URI *u, const char *n) { int i; for (i = 0; i < u->sch; i++) if (n[i] != (char)u->s[i]) return 0; return !n[i]; }
static WO *mkuri(const WCHAR *w, UINT n, HS raw)
{
    URI *u; WO *o; UINT i, k = 0; static const char hex[] = "0123456789ABCDEF";
    while (n && *w <= ' ') w++, n--; while (n && w[n - 1] <= ' ') n--;
    if (!n || (u = (URI *)wrt_alloc(sizeof *u)) == NULL) return NULL;
    if ((u->s = (WCHAR *)wrt_alloc((n * 9 + 2) * 2)) == NULL) { wrt_free(u); return NULL; }
    for (i = 0; i < n; i++) {
        unsigned c = w[i];                                   /* a space and letters outside of ASCII are written as %xx (UTF-8) */
        if (c == ' ' || c == '"' || c == '<' || c == '>') { u->s[k++] = '%'; u->s[k++] = (WCHAR)hex[c >> 4]; u->s[k++] = (WCHAR)hex[c & 15]; }
        else if (c >= 0x80) { BYTE b[3]; int m = 0, q; if (c < 0x800) { b[m++] = (BYTE)(0xC0 | c >> 6); b[m++] = (BYTE)(0x80 | (c & 63)); } else { b[m++] = (BYTE)(0xE0 | c >> 12); b[m++] = (BYTE)(0x80 | (c >> 6 & 63)); b[m++] = (BYTE)(0x80 | (c & 63)); } for (q = 0; q < m; q++) { u->s[k++] = '%'; u->s[k++] = (WCHAR)hex[b[q] >> 4]; u->s[k++] = (WCHAR)hex[b[q] & 15]; } }
        else u->s[k++] = (WCHAR)c;
    }
    u->n = (int)k;
    if (!uparse(u) || (o = wo_new("Windows.Foundation.Uri")) == NULL) { wrt_free(u->s); wrt_free(u); return NULL; }
    if (u->hs && u->pa == u->n) u->s[u->n++] = '/', u->pq = u->pf = u->n;     /* http://host -> http://host/ */
    o->d = u; o->fin = ufin; wrt_put_s(o, "RawUri", raw);
    return o;
}
WO *wrt_uri(HS s) { UINT n; const WCHAR *w = hs_raw(s, &n); return mkuri(w, n, s); }
static WO *combine(const URI *b, HS rel)
{
    UINT n; const WCHAR *r = hs_raw(rel, &n); WCHAR *w; WO *o; int k = 0, i, base; URI t;
    if (!n) return mkuri(b->s, (UINT)b->n, rel);
    memset(&t, 0, sizeof t); if ((t.s = (WCHAR *)wrt_alloc(n * 2 + 2)) != NULL) { memcpy(t.s, r, n * 2); t.n = (int)n; i = uparse(&t); wrt_free(t.s); if (i) return mkuri(r, n, rel); }      /* it is a whole one */
    if ((w = (WCHAR *)wrt_alloc((b->n + n + 4) * 2)) == NULL) return NULL;
    memcpy(w, b->s, b->n * 2);
    if (r[0] == '/' && n > 1 && r[1] == '/') k = b->sch + 1; else if (r[0] == '/' || r[0] == '\\') k = b->pa; else if (r[0] == '?') k = b->pq; else if (r[0] == '#') k = b->pf; else { k = b->pq; while (k > b->pa && w[k - 1] != '/') k--; if (k == b->pa) w[k++] = '/'; }
    memcpy(w + k, r, n * 2); k += (int)n; base = b->pa;
    for (i = base; i < k && w[i] != '?' && w[i] != '#'; ) {  /* "/./" and "/x/../" go */
        if (w[i] == '/' && w[i + 1] == '.' && (i + 2 == k || w[i + 2] == '/')) { memmove(w + i, w + i + 2, (k - i - 2) * 2); k -= 2; w[k] = 0; continue; }
        if (w[i] == '/' && w[i + 1] == '.' && w[i + 2] == '.' && (i + 3 == k || w[i + 3] == '/')) { int j = i; while (j > base && w[--j] != '/') ; memmove(w + j, w + i + 3, (k - i - 3) * 2); k -= i + 3 - j; w[k] = 0; i = j; continue; }
        i++;
    }
    o = mkuri(w, (UINT)k, rel); wrt_free(w);
    return o;
}
#define UR ((URI *)t->o->d)
static HRESULT part(const URI *u, int a, int b, HS *out) { if (!out) return E_POINTER; *out = b > a ? hs_new(u->s + a, b - a) : NULL; return S_OK; }
static HRESULT WINAPI u_abs(WF *t, HS *out) { return part(UR, 0, UR->n, out); }
static HRESULT WINAPI u_domain(WF *t, HS *out) { URI *u = UR; int i, dots = 0, alpha = 0; for (i = u->hs; i < u->he; i++) if ((u->s[i] | 32) >= 'a' && (u->s[i] | 32) <= 'z') alpha = 1; if (!alpha) return part(u, 0, 0, out); for (i = u->he; i > u->hs; i--) if (u->s[i - 1] == '.' && ++dots == 2) break; return part(u, dots ? i : u->hs, dots ? u->he : u->hs, out); }
static HRESULT WINAPI u_ext(WF *t, HS *out) { URI *u = UR; int i; for (i = u->pq; i > u->pa && u->s[i - 1] != '/' && u->s[i - 1] != '.'; i--) ; return i > u->pa && u->s[i - 1] == '.' ? part(u, i - 1, u->pq, out) : part(u, 0, 0, out); }
static HRESULT WINAPI u_frag(WF *t, HS *out) { return part(UR, UR->pf, UR->n, out); }
static HRESULT WINAPI u_host(WF *t, HS *out) { return part(UR, UR->hs, UR->he, out); }
static HRESULT WINAPI u_pass(WF *t, HS *out) { return part(UR, UR->ps, UR->pe, out); }
static HRESULT WINAPI u_path(WF *t, HS *out) { return part(UR, UR->pa, UR->pq, out); }
static HRESULT WINAPI u_query(WF *t, HS *out) { return part(UR, UR->pq, UR->pf, out); }
static HRESULT WINAPI u_scheme(WF *t, HS *out) { return part(UR, 0, UR->sch, out); }
static HRESULT WINAPI u_user(WF *t, HS *out) { return part(UR, UR->us, UR->ue, out); }
static HRESULT WINAPI u_port(WF *t, int *out) { const URI *u = UR; OUTP(u->port ? u->port : schm(u, "http") ? 80 : schm(u, "https") ? 443 : schm(u, "ftp") ? 21 : 0); }
static HRESULT WINAPI u_susp(WF *t, BYTE *out) { (void)t; OUTP(0); }
static HRESULT WINAPI u_equal(WF *t, void *p, BYTE *out) { WO *o = wo_of(p); if (!out) return E_POINTER; *out = (BYTE)(o && o->fin == ufin && ((URI *)o->d)->n == UR->n && !memcmp(((URI *)o->d)->s, UR->s, UR->n * 2)); return p ? S_OK : E_POINTER; }
static HRESULT WINAPI u_combine(WF *t, HS rel, void **out) { WO *o; if (!out) return E_POINTER; *out = NULL; o = combine(UR, rel); return o ? wo_out(o, out) : E_INVALIDARG; }
static HRESULT WINAPI u_make(WF *t, HS s, void **out) { WO *o; (void)t; if (!out) return E_POINTER; *out = NULL; o = wrt_uri(s); return o ? wo_out(o, out) : wrt_error(E_INVALIDARG, "This is not a valid absolute URI."); }
static HRESULT WINAPI u_make2(WF *t, HS s, HS rel, void **out) { WO *o, *r; (void)t; if (!out) return E_POINTER; *out = NULL; o = wrt_uri(s); if (!o) return wrt_error(E_INVALIDARG, "This is not a valid absolute URI."); r = combine((URI *)o->d, rel); wo_rel(o); return r ? wo_out(r, out) : E_INVALIDARG; }
static int hexv(WCHAR c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; }
static HRESULT WINAPI u_unesc(WF *t, HS s, HS *out)
{
    UINT n, i; const WCHAR *w = hs_raw(s, &n); BYTE *b; WCHAR *r; int k = 0, m = 0; (void)t;
    if (!out) return E_POINTER;
    b = (BYTE *)wrt_alloc(n * 3 + 1); r = (WCHAR *)wrt_alloc(n * 2 + 2); if (!b || !r) return E_OUTOFMEMORY;
    for (i = 0; i < n; i++) if (w[i] == '%' && i + 2 < n + 0 && hexv(w[i + 1]) >= 0 && hexv(w[i + 2]) >= 0) { b[k++] = (BYTE)(hexv(w[i + 1]) << 4 | hexv(w[i + 2])); i += 2; } else if (w[i] < 0x80) b[k++] = (BYTE)w[i]; else if (w[i] < 0x800) { b[k++] = (BYTE)(0xC0 | w[i] >> 6); b[k++] = (BYTE)(0x80 | (w[i] & 63)); } else { b[k++] = (BYTE)(0xE0 | w[i] >> 12); b[k++] = (BYTE)(0x80 | (w[i] >> 6 & 63)); b[k++] = (BYTE)(0x80 | (w[i] & 63)); }
    m = wrt_utf8(b, k, r); *out = hs_new(r, m); wrt_free(b); wrt_free(r);
    return S_OK;
}
static HRESULT WINAPI u_esc(WF *t, HS s, HS *out)
{
    static const char hex[] = "0123456789ABCDEF"; UINT n, i; const WCHAR *w = hs_raw(s, &n); WCHAR *r; int k = 0; (void)t;
    if (!out) return E_POINTER;
    if ((r = (WCHAR *)wrt_alloc(n * 18 + 2)) == NULL) return E_OUTOFMEMORY;
    for (i = 0; i < n; i++) {
        unsigned c = w[i]; BYTE b[3]; int m = 0, q;
        if ((c | 32) >= 'a' && (c | 32) <= 'z' || c >= '0' && c <= '9' || c == '-' || c == '.' || c == '_' || c == '~') { r[k++] = (WCHAR)c; continue; }
        if (c < 0x80) b[m++] = (BYTE)c; else if (c < 0x800) { b[m++] = (BYTE)(0xC0 | c >> 6); b[m++] = (BYTE)(0x80 | (c & 63)); } else { b[m++] = (BYTE)(0xE0 | c >> 12); b[m++] = (BYTE)(0x80 | (c >> 6 & 63)); b[m++] = (BYTE)(0x80 | (c & 63)); }
        for (q = 0; q < m; q++) { r[k++] = '%'; r[k++] = (WCHAR)hex[b[q] >> 4]; r[k++] = (WCHAR)hex[b[q] & 15]; }
    }
    *out = hs_new(r, k); wrt_free(r);
    return S_OK;
}
static const WM M_U[] = { { "get_AbsoluteUri", (void *)u_abs }, { "get_DisplayUri", (void *)u_abs }, { "get_Domain", (void *)u_domain }, { "get_Extension", (void *)u_ext }, { "get_Fragment", (void *)u_frag }, { "get_Host", (void *)u_host }, { "get_Password", (void *)u_pass }, { "get_Path", (void *)u_path }, { "get_Query", (void *)u_query }, { "get_SchemeName", (void *)u_scheme }, { "get_UserName", (void *)u_user },
    { "get_Port", (void *)u_port }, { "get_Suspicious", (void *)u_susp }, { "Equals", (void *)u_equal }, { "CombineUri", (void *)u_combine }, { NULL, NULL } };
static const WM M_U2[] = { { "get_AbsoluteCanonicalUri", (void *)u_abs }, { "get_DisplayIri", (void *)u_abs }, { NULL, NULL } };
static const WM M_UF[] = { { "CreateUri", (void *)u_make }, { "CreateWithRelativeUri", (void *)u_make2 }, { NULL, NULL } };
static const WM M_UE[] = { { "UnescapeComponent", (void *)u_unesc }, { "EscapeComponent", (void *)u_esc }, { NULL, NULL } };
int wrt_http_text(WO *o, HS *out);                           /* wrthttp.c */
static HRESULT WINAPI sb_text(WF *t, HS *out) { if (!out) return E_POINTER; if (wrt_http_text(t->o, out)) return S_OK; if (t->o->fin == ufin) return u_abs(t, out); if (t->o->c) *out = hs_a(NM(t->o->c->name)); else *out = NULL; return S_OK; }        /* IStringable: the class's name when there is nothing better */
static const WM M_SB[] = { { "ToString", (void *)sb_text }, { NULL, NULL } };

int wrt_utf8(const BYTE *s, int n, WCHAR *w)                 /* the letters written */
{
    int i = 0, k = 0; unsigned c;
    while (i < n) {
        c = s[i++];
        if (c >= 0xF0 && i + 2 < n) { c = (c & 7) << 18 | (s[i] & 63) << 12 | (s[i + 1] & 63) << 6 | (s[i + 2] & 63); i += 3; c -= 0x10000; w[k++] = (WCHAR)(0xD800 + (c >> 10)); c = 0xDC00 + (c & 0x3FF); }
        else if (c >= 0xE0 && i + 1 < n) { c = (c & 15) << 12 | (s[i] & 63) << 6 | (s[i + 1] & 63); i += 2; } else if (c >= 0xC0 && i < n) c = (c & 31) << 6 | (s[i++] & 63);
        w[k++] = (WCHAR)c;
    }
    return k;
}
int wrt_to8(const WCHAR *w, int n, BYTE *b)                  /* at most 3 bytes a letter; b NULL: only counts */
{
    int i, k = 0; BYTE t[4], *d;
    for (i = 0; i < n; i++) {
        unsigned c = w[i]; d = b ? b + k : t;
        if (c < 0x80) { d[0] = (BYTE)c; k++; } else if (c < 0x800) { d[0] = (BYTE)(0xC0 | c >> 6); d[1] = (BYTE)(0x80 | (c & 63)); k += 2; }
        else if (c >= 0xD800 && c < 0xDC00 && i + 1 < n && w[i + 1] >= 0xDC00 && w[i + 1] < 0xE000) { c = 0x10000 + ((c & 0x3FF) << 10) + (w[++i] & 0x3FF); d[0] = (BYTE)(0xF0 | c >> 18); d[1] = (BYTE)(0x80 | (c >> 12 & 63)); d[2] = (BYTE)(0x80 | (c >> 6 & 63)); d[3] = (BYTE)(0x80 | (c & 63)); k += 4; }
        else { d[0] = (BYTE)(0xE0 | c >> 12); d[1] = (BYTE)(0x80 | (c >> 6 & 63)); d[2] = (BYTE)(0x80 | (c & 63)); k += 3; }
    }
    return k;
}

/* ---- PasswordVault: names and passwords of this package, for this user; the passwords as CryptProtectData gives them ------------ */
#define PWC "Windows.Security.Credentials.PasswordCredential"
#define NO_ELEMENT ((HRESULT)0x80070490L)
typedef struct { DWORD cb; BYTE *pb; } BLOB_;
typedef struct PWE { struct PWE *next; HS res, user; BLOB_ pw; } PWE;
static PWE *g_pw; static int g_pwread;
static int seal(int open_, const BLOB_ *in, BLOB_ *out)
{
    typedef BOOL (WINAPI *P)(BLOB_ *, LPCWSTR, BLOB_ *, PVOID, PVOID, DWORD, BLOB_ *); typedef BOOL (WINAPI *U)(BLOB_ *, LPWSTR *, BLOB_ *, PVOID, PVOID, DWORD, BLOB_ *); BLOB_ i = *in, o; BOOL ok; FARPROC f = wrt_shim(open_ ? "CryptUnprotectData" : "CryptProtectData"); memset(out, 0, sizeof *out); o.cb = 0; o.pb = NULL; if (!f) return 0;
    ok = open_ ? ((U)f)(&i, NULL, NULL, NULL, NULL, 1, &o) : ((P)f)(&i, L"", NULL, NULL, NULL, 1, &o); if (!ok || !o.pb) return 0;
    if ((out->pb = (BYTE *)wrt_alloc(o.cb + 2)) != NULL) { memcpy(out->pb, o.pb, o.cb); out->cb = o.cb; } memset(o.pb, 0, o.cb); LocalFree(o.pb); return out->pb != NULL;
}
static HANDLE pw_file(DWORD acc, DWORD disp) { char a[MAX_PATH]; HS d = hs_new(wrt_datadirw(5), -1); hs_to_a(d, a, MAX_PATH - 12); hs_del(d); lstrcatA(a, "\\VAULT.DAT"); return CreateFileA(a, acc, 0, NULL, disp, 0, NULL); }
static void pw_read(void)
{
    BUF b; HANDLE h; char m[4]; DWORD r, n; if (g_pwread) return; g_pwread = 1; memset(&b, 0, sizeof b); if ((h = pw_file(GENERIC_READ, OPEN_EXISTING)) == INVALID_HANDLE_VALUE) return;
    b.n = GetFileSize(h, NULL); if (b.n >= 4 && b.n < 0x1000000UL && (b.b = (BYTE *)wrt_alloc(b.n)) != NULL && ReadFile(h, b.b, b.n, &r, NULL) && r == b.n && bget(&b, m, 4) && !memcmp(m, "RWV1", 4))
        while (b.at < b.n && !b.bad) { PWE *e = (PWE *)wrt_alloc(sizeof *e); if (!e) break; e->res = bgets(&b); e->user = bgets(&b); bget(&b, &n, 4); if (b.bad || n > b.n - b.at || (e->pw.pb = (BYTE *)wrt_alloc(n + 1)) == NULL) { hs_del(e->res); hs_del(e->user); wrt_free(e); break; } bget(&b, e->pw.pb, n); e->pw.cb = n; e->next = g_pw; g_pw = e; }
    CloseHandle(h); wrt_free(b.b);
}
static HRESULT pw_write(void)
{
    BUF b; PWE *e; HANDLE h; DWORD w = 0; int ok; memset(&b, 0, sizeof b); bput(&b, "RWV1", 4); for (e = g_pw; e; e = e->next) { bputs(&b, e->res); bputs(&b, e->user); bput(&b, &e->pw.cb, 4); bput(&b, e->pw.pb, e->pw.cb); }
    ok = !b.bad && (h = pw_file(GENERIC_WRITE, CREATE_ALWAYS)) != INVALID_HANDLE_VALUE; if (ok) { ok = WriteFile(h, b.b, b.n, &w, NULL) && w == b.n; CloseHandle(h); } wrt_free(b.b); return ok ? S_OK : HRESULT_FROM_WIN32(GetLastError() ? GetLastError() : ERROR_WRITE_FAULT);
}
static PWE **pw_at(HS res, HS user) { PWE **p; pw_read(); for (p = &g_pw; *p; p = &(*p)->next) if (hs_same((*p)->res, res) && hs_same((*p)->user, user)) break; return p; }
static void pw_free(PWE *e) { hs_del(e->res); hs_del(e->user); if (e->pw.pb) memset(e->pw.pb, 0, e->pw.cb); wrt_free(e->pw.pb); wrt_free(e); }
static WO *pw_obj(PWE *e, int with)
{
    WO *o = wo_new(PWC); BLOB_ c; if (!o) return NULL; wrt_put_s(o, "Resource", e->res); wrt_put_s(o, "UserName", e->user);
    if (with && seal(1, &e->pw, &c)) { HS s = hs_new((const WCHAR *)c.pb, (int)(c.cb / 2)); wrt_put_s(o, "Password", s); hs_del(s); memset(c.pb, 0, c.cb); wrt_free(c.pb); } return o;
}
static HRESULT pw_list(HS res, HS user, void **out)
{
    WO *v, *o; PWE *e; int n = 0; if (!out) return E_POINTER; *out = NULL; wrt_lock(); pw_read(); if ((v = wv_view(PWC)) == NULL) { wrt_unlock(); return E_OUTOFMEMORY; }
    for (e = g_pw; e; e = e->next) if ((!res || hs_same(e->res, res)) && (!user || hs_same(e->user, user)) && (o = pw_obj(e, 0)) != NULL) { void *u = wo_def(o); wv_add(v, &u); wo_rel(o); n++; }
    wrt_unlock(); if (!n && (res || user)) { wo_rel(v); return wrt_error(NO_ELEMENT, "Element not found."); } return wo_out(v, out);
}
static HRESULT WINAPI pv_add(WF *t, void *c)
{
    WO *o = wo_of(c); PWE **p, *e; BLOB_ in, sealed; UINT n; HS r, u; HRESULT hr; (void)t; if (!o) return E_POINTER; r = wrt_get_s(o, "Resource"); u = wrt_get_s(o, "UserName"); in.pb = (BYTE *)hs_raw(wrt_get_s(o, "Password"), &n); in.cb = n * 2; if (!n || !r || !u) return E_INVALIDARG;
    if (!seal(0, &in, &sealed)) return wrt_error(HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED), "Passwords cannot be protected on this system."); wrt_lock(); p = pw_at(r, u); if ((e = *p) == NULL) { if ((e = (PWE *)wrt_alloc(sizeof *e)) == NULL) { wrt_unlock(); wrt_free(sealed.pb); return E_OUTOFMEMORY; } e->res = hs_dup(r); e->user = hs_dup(u); *p = e; } else wrt_free(e->pw.pb);
    e->pw = sealed; hr = pw_write(); wrt_unlock(); return hr;
}
static HRESULT WINAPI pv_remove(WF *t, void *c) { WO *o = wo_of(c); PWE **p, *e; HRESULT hr; (void)t; if (!o) return E_POINTER; wrt_lock(); p = pw_at(wrt_get_s(o, "Resource"), wrt_get_s(o, "UserName")); if ((e = *p) == NULL) hr = NO_ELEMENT; else { *p = e->next; pw_free(e); hr = pw_write(); } wrt_unlock(); return hr; }
static HRESULT WINAPI pv_get(WF *t, HS res, HS user, void **out) { PWE **p; WO *o; (void)t; if (!out) return E_POINTER; *out = NULL; wrt_lock(); p = pw_at(res, user); o = *p ? pw_obj(*p, 1) : NULL; wrt_unlock(); return o ? wo_out(o, out) : wrt_error(NO_ELEMENT, "Element not found."); }
static HRESULT WINAPI pv_byres(WF *t, HS res, void **out) { (void)t; return res ? pw_list(res, NULL, out) : E_INVALIDARG; }
static HRESULT WINAPI pv_byuser(WF *t, HS user, void **out) { (void)t; return user ? pw_list(NULL, user, out) : E_INVALIDARG; }
static HRESULT WINAPI pv_all(WF *t, void **out) { (void)t; return pw_list(NULL, NULL, out); }
static const WM M_PV[] = { { "Add", (void *)pv_add }, { "Remove", (void *)pv_remove }, { "Retrieve", (void *)pv_get }, { "FindAllByResource", (void *)pv_byres }, { "FindAllByUserName", (void *)pv_byuser }, { "RetrieveAll", (void *)pv_all }, { NULL, NULL } };
static HRESULT WINAPI pc_make(WF *t, HS res, HS user, HS pw, void **out) { WO *o; (void)t; if (!out) return E_POINTER; *out = NULL; if ((o = wo_new(PWC)) == NULL) return E_OUTOFMEMORY; wrt_put_s(o, "Resource", res); wrt_put_s(o, "UserName", user); wrt_put_s(o, "Password", pw); return wo_out(o, out); }
static HRESULT WINAPI pc_fill(WF *t) { PWE **p; WO *o; wrt_lock(); p = pw_at(wrt_get_s(t->o, "Resource"), wrt_get_s(t->o, "UserName")); o = *p ? pw_obj(*p, 1) : NULL; wrt_unlock(); if (!o) return NO_ELEMENT; wrt_put_s(t->o, "Password", wrt_get_s(o, "Password")); wo_rel(o); return S_OK; }
static const WM M_PCF[] = { { "CreatePasswordCredential", (void *)pc_make }, { NULL, NULL } };
static const WM M_PCR[] = { { "RetrievePassword", (void *)pc_fill }, { NULL, NULL } };

/* ---- Launcher --------------------------------------------------------------------------------------------------- */
typedef struct { HS s; } LNC;
static void launch(WO *op, void *ctx)
{
    LNC *l = (LNC *)ctx; typedef HINSTANCE (WINAPI *P)(HWND, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, INT); P f = (P)wrt_shim("ShellExecuteW"); BYTE ok; HINSTANCE r;
    if (!f) f = (P)GetProcAddress(LoadLibraryA("SHELL32.DLL"), "ShellExecuteW");
    r = f ? f(NULL, L"open", hs_raw(l->s, NULL), NULL, NULL, SW_SHOWNORMAL) : 0; ok = (BYTE)((UINT)r > 32);
    if (!ok) wrt_log("nothing opens this address or file (%lu)", (DWORD)r);
    hs_del(l->s); wrt_free(l); wa_done(op, S_OK, &ok);
}
static HRESULT start(HS s, void **out) { LNC *l = (LNC *)wrt_alloc(sizeof *l); if (!l) return E_OUTOFMEMORY; l->s = hs_dup(s); return wa_run("Boolean", launch, l, out); }
static HRESULT WINAPI ln_uri(WF *t, void *u, void **out) { WO *o = wo_of(u); HS s = NULL; HRESULT hr; (void)t; if (!out) return E_POINTER; *out = NULL; if (!o || o->fin != ufin) return E_INVALIDARG; s = hs_new(((URI *)o->d)->s, ((URI *)o->d)->n); hr = start(s, out); hs_del(s); return hr; }
int wrt_go(void *uri) { void *op = NULL; HRESULT hr = ln_uri(NULL, uri, &op); if (op) RELEASE(op); return SUCCEEDED(hr); }          /* a link in a page */
static HRESULT WINAPI ln_uri2(WF *t, void *u, void *opt, void **out) { (void)opt; return ln_uri(t, u, out); }
static HRESULT WINAPI ln_file(WF *t, void *u, void **out) { WO *o = wo_of(u); (void)t; if (!out) return E_POINTER; *out = NULL; return o && wrt_get_s(o, "Path") ? start(wrt_get_s(o, "Path"), out) : E_INVALIDARG; }
static HRESULT WINAPI ln_file2(WF *t, void *u, void *opt, void **out) { (void)opt; return ln_file(t, u, out); }
static const WM M_LN[] = { { "LaunchFileAsync#6", (void *)ln_file }, { "LaunchFileAsync#7", (void *)ln_file2 }, { "LaunchUriAsync#8", (void *)ln_uri }, { "LaunchUriAsync#9", (void *)ln_uri2 }, { NULL, NULL } };
static const WM M_LN3[] = { { "LaunchFolderAsync#6", (void *)ln_file }, { "LaunchFolderAsync#7", (void *)ln_file2 }, { NULL, NULL } };

/* ---- ApiInformation ------------------------------------------------------------------------------------------------ */
static int has_type(HS s)
{
    char b[200]; const MCL *c; const MIF *i; int k;
    hs_to_a(s, b, sizeof b); if ((c = wm_class(b)) != NULL) return (c->flags >> 8) <= wrt_contract();
    if ((i = wm_iface(b)) != NULL) return i->arg <= wrt_contract();
    for (k = 0; k < wm_nty; k++) if (wm_ty[k].name && !strcmp(NM(wm_ty[k].name), b)) return 1;       /* enumerations, structures */
    return 0;
}
static int has_member(HS cls, HS m, const char *pre, int fac)       /* a method "pre" + m in an interface of the class that the version has */
{
    char b[200], n[120]; const MCL *c; const WORD *l; int k, q; const MIF *i;
    hs_to_a(cls, b, sizeof b); lstrcpyA(n, pre); hs_to_a(m, n + lstrlenA(pre), 100); c = wm_class(b);
    for (; c; c = c->base == 0xFFFF ? NULL : wm_cl + c->base) for (q = 0; q < 1 + fac; q++) for (l = (const WORD *)(wm_ls + (q ? c->facs : c->ifs)), k = 0; k < (q ? c->nfac : c->nif); k++) {
        int j; i = wm_if + l[2 * k]; if (i->kind == 3 || i->arg > wrt_contract()) continue;
        for (j = 0; j < i->nm; j++) if (!strcmp(NM(wm_me[i->first + j].name), n)) return 1;
    }
    return 0;
}
static HRESULT WINAPI ai_type(WF *t, HS s, BYTE *out) { (void)t; OUTP((BYTE)has_type(s)); }
static HRESULT WINAPI ai_meth(WF *t, HS s, HS m, BYTE *out) { (void)t; OUTP((BYTE)has_member(s, m, "", 1)); }
static HRESULT WINAPI ai_methn(WF *t, HS s, HS m, DWORD n, BYTE *out) { (void)t; (void)n; OUTP((BYTE)has_member(s, m, "", 1)); }
static HRESULT WINAPI ai_event(WF *t, HS s, HS m, BYTE *out) { (void)t; OUTP((BYTE)has_member(s, m, "add_", 1)); }
static HRESULT WINAPI ai_prop(WF *t, HS s, HS m, BYTE *out) { (void)t; OUTP((BYTE)has_member(s, m, "get_", 1)); }
static HRESULT WINAPI ai_wprop(WF *t, HS s, HS m, BYTE *out) { (void)t; OUTP((BYTE)has_member(s, m, "put_", 1)); }
static HRESULT WINAPI ai_rprop(WF *t, HS s, HS m, BYTE *out) { (void)t; OUTP((BYTE)(has_member(s, m, "get_", 1) && !has_member(s, m, "put_", 1))); }
static HRESULT WINAPI ai_enum(WF *t, HS s, HS m, BYTE *out) { (void)t; (void)s; (void)m; wrt_once("ApiInformation.IsEnumNamedValuePresent: names of values are not in the tables", ""); OUTP(0); }
static HRESULT WINAPI ai_con2(WF *t, HS s, WORD maj, WORD min, BYTE *out) { int v = hs_isa(s, "Windows.Foundation.UniversalApiContract") ? wrt_contract() : hs_isa(s, "Windows.Foundation.FoundationContract") ? 3 : 0; (void)t; (void)min; OUTP((BYTE)(maj <= v)); }
static HRESULT WINAPI ai_con(WF *t, HS s, WORD maj, BYTE *out) { return ai_con2(t, s, maj, 0, out); }
static const WM M_AI[] = { { "IsTypePresent", (void *)ai_type }, { "IsMethodPresent#7", (void *)ai_meth }, { "IsMethodPresent#8", (void *)ai_methn }, { "IsEventPresent", (void *)ai_event }, { "IsPropertyPresent", (void *)ai_prop }, { "IsReadOnlyPropertyPresent", (void *)ai_rprop }, { "IsWriteablePropertyPresent", (void *)ai_wprop }, { "IsEnumNamedValuePresent", (void *)ai_enum }, { "IsApiContractPresent#14", (void *)ai_con }, { "IsApiContractPresent#15", (void *)ai_con2 }, { NULL, NULL } };

/* ---- the system, the computer --------------------------------------------------------------------------------------- */
static HRESULT WINAPI pw_all(const WTH *h, DWORD *a)         /* PowerManager: a battery or none */
{
    typedef BOOL (WINAPI *P)(LPSYSTEM_POWER_STATUS); static P f; static int tried; SYSTEM_POWER_STATUS s; const char *n = NM(h->m->name); int bat; LONGLONG l; if (strncmp(n, "get_", 4)) return WRT_PASS; if (!a[1]) return E_POINTER;
    if (!tried) { tried = 1; if ((f = (P)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "GetSystemPowerStatus")) == NULL) f = (P)wrt_shim("GetSystemPowerStatus"); } memset(&s, 0, sizeof s); s.ACLineStatus = 1; s.BatteryFlag = 128; s.BatteryLifePercent = 255; s.BatteryLifeTime = 0xFFFFFFFFUL; if (f) f(&s);
    bat = !(s.BatteryFlag & 128) && s.BatteryFlag != 255; if (!strcmp(n, "get_EnergySaverStatus")) *(int *)a[1] = 0; else if (!strcmp(n, "get_BatteryStatus")) *(int *)a[1] = !bat ? 0 : s.BatteryFlag & 8 ? 3 : s.ACLineStatus == 0 ? 1 : 2; else if (!strcmp(n, "get_PowerSupplyStatus")) *(int *)a[1] = s.ACLineStatus == 0 ? 0 : 2;
    else if (!strcmp(n, "get_RemainingChargePercent")) *(int *)a[1] = bat && s.BatteryLifePercent <= 100 ? s.BatteryLifePercent : 100; else { l = bat && s.BatteryLifeTime != 0xFFFFFFFFUL ? (LONGLONG)s.BatteryLifeTime * 10000000 : 0x7FFFFFFFFFFFFFFFI64; memcpy((void *)a[1], &l, 8); } return S_OK;
}
static const WM M_PWR[] = { { "*", (void *)pw_all }, { NULL, NULL } };
/* Windows Information Protection: an administrator's rules for a company's files.  There are none here, every file is an ordinary one, and that is the answer. */
#define WSE "Windows.Security.EnterpriseData."
static DWORD last_arg(const WTH *h) { int n = 0; WT t; while (wm_args(h->m, h->inst, n, &t)) n++; return (DWORD)n; }
static HRESULT WINAPI pp_all(const WTH *h, DWORD *a)
{
    const char *n = NM(h->m->name); void *out; int zero = 0;
    if (!strncmp(n, "add_", 4) || !strncmp(n, "remove_", 7) || !strcmp(n, "CreateCurrentThreadNetworkContext")) return WRT_PASS;
    if (!strcmp(n, "ClearProcessUIPolicy") || !strcmp(n, "RevokeContent") || !strcmp(n, "LogAuditEvent")) return S_OK;
    out = (void *)a[!strcmp(n, "HasContentBeenRevokedSince") ? 4 : last_arg(h)]; if (!out) return E_POINTER;
    if (!strcmp(n, "GetForCurrentView")) { static WO *one; if (!one) one = wo_new(WSE "ProtectionPolicyManager"); *(void **)out = NULL; return one ? wo_give(one, (void **)out) : E_OUTOFMEMORY; }
    if (!strcmp(n, "GetPrimaryManagedIdentityForNetworkEndpointAsync")) { *(void **)out = NULL; return wa_ready("String", S_OK, &zero, out); }
    if (!strncmp(n, "RequestAccess", 13)) { *(void **)out = NULL; return wa_ready(WSE "ProtectionPolicyEvaluationResult", S_OK, &zero, out); }          /* Allowed */
    if (!strncmp(n, "IsFileProtectionRequired", 24)) { *(void **)out = NULL; return wa_ready("Boolean", S_OK, &zero, out); }
    if (strstr(n, "PrimaryManagedIdentity")) { *(void **)out = NULL; return S_OK; }                 /* "" */
    if (!strncmp(n, "CheckAccess", 11) || !strcmp(n, "GetEnforcementLevel")) *(int *)out = 0;       /* Allowed, NoProtection */
    else *(BYTE *)out = (BYTE)!strcmp(n, "IsUserDecryptionAllowed");
    return S_OK;
}
static HRESULT WINAPI fp_all(const WTH *h, DWORD *a)
{
    const char *n = NM(h->m->name); void **out = (void **)a[last_arg(h)]; int zero = 0; WO *o; BYTE yes = 1; if (!out) return E_POINTER; *out = NULL;
    if (!strcmp(n, "IsContainerAsync")) return wa_ready("Boolean", S_OK, &zero, out);
    if (strcmp(n, "GetProtectionInfoAsync") && strcmp(n, "UnprotectAsync")) return WRT_PASS;
    if ((o = wo_new(WSE "FileProtectionInfo")) == NULL) return E_OUTOFMEMORY; wrt_put_i(o, "Status", 1); wrt_put(o, "IsRoamable", 'b', &yes, 1); { void *u = wo_def(o); HRESULT hr = wa_ready(WSE "FileProtectionInfo", S_OK, &u, out); wo_rel(o); return hr; }          /* Unprotected */
}
static const WM M_PPM[] = { { "*", (void *)pp_all }, { NULL, NULL } }, M_FPM[] = { { "*", (void *)fp_all }, { NULL, NULL } };
static HRESULT WINAPI la_try(WF *t, HS id, HS tok, HS who, void **out)            /* features Microsoft lets only some programs use: none of them is here */
{ WO *o; (void)t; (void)tok; (void)who; if (!out) return E_POINTER; *out = NULL; if ((o = wo_new("Windows.ApplicationModel.LimitedAccessFeatureRequestResult")) == NULL) return E_OUTOFMEMORY; wrt_put_s(o, "FeatureId", id); wrt_put_i(o, "Status", 3); return wo_out(o, out); }        /* Unavailable */
static const WM M_LAF[] = { { "TryUnlockFeature", (void *)la_try }, { NULL, NULL } };
static HRESULT WINAPI an_info(WF *t, void **out) { WO *o = wo_new("Windows.System.Profile.AnalyticsVersionInfo"); char b[40]; (void)t; if (!out) return E_POINTER; *out = NULL; if (!o) return E_OUTOFMEMORY; put_a(o, "DeviceFamily", "Windows.Desktop"); wsprintfA(b, "%lu", 0UL); { ULONGLONG v = (ULONGLONG)10 << 48 | (ULONGLONG)wrt_build() << 16; char *p = b + 30; *p = 0; do { *--p = (char)('0' + (int)(v % 10)); v /= 10; } while (v); put_a(o, "DeviceFamilyVersion", p); } return wo_out(o, out); }
static HRESULT WINAPI an_form(WF *t, HS *out) { (void)t; OUTP(hs_a("Desktop")); }
static const WM M_AN[] = { { "get_VersionInfo", (void *)an_info }, { "get_DeviceForm", (void *)an_form }, { NULL, NULL } };
static HRESULT ea_init(WO *o) { char n[64]; DWORD z = sizeof n; static const GUID g; put_a(o, "OperatingSystem", "WINDOWS"); if (!GetComputerNameA(n, &z)) n[0] = 0; put_a(o, "FriendlyName", n); put_a(o, "SystemManufacturer", ""); put_a(o, "SystemProductName", ""); put_a(o, "SystemSku", ""); put_a(o, "SystemHardwareVersion", ""); put_a(o, "SystemFirmwareVersion", ""); wrt_put(o, "Id", 'g', &g, 16); return S_OK; }
static HRESULT WINAPI mm_use(WF *t, ULONGLONG *out) { typedef BOOL (WINAPI *P)(HANDLE, void *, DWORD); P f = (P)wrt_shim("GetProcessMemoryInfo"); DWORD c[10]; (void)t; memset(c, 0, sizeof c); c[0] = sizeof c; if (f) f(GetCurrentProcess(), c, sizeof c); OUTP(c[7]); }
static HRESULT WINAPI mm_limit(WF *t, ULONGLONG *out) { MEMORYSTATUS m; (void)t; m.dwLength = sizeof m; GlobalMemoryStatus(&m); OUTP(m.dwTotalPhys); }
static HRESULT WINAPI mm_level(WF *t, int *out) { (void)t; OUTP(0); }
static HRESULT WINAPI mm_report(WF *t, void **out)           /* what the program has taken and what there is */
{
    WO *o; MEMORYSTATUS m; ULONGLONG v = 0; if (!out) return E_POINTER; *out = NULL; if ((o = wo_new("Windows.System.AppMemoryReport")) == NULL) return E_OUTOFMEMORY; m.dwLength = sizeof m; GlobalMemoryStatus(&m);
    mm_use(t, &v); wrt_put(o, "PrivateCommitUsage", 'l', &v, 8); wrt_put(o, "PeakPrivateCommitUsage", 'l', &v, 8); wrt_put(o, "TotalCommitUsage", 'l', &v, 8); v = m.dwTotalPhys; wrt_put(o, "TotalCommitLimit", 'l', &v, 8); wrt_put(o, "ExpectedTotalCommitLimit", 'l', &v, 8); return wo_out(o, out);
}
static const WM M_MM2[] = { { "GetAppMemoryReport", (void *)mm_report }, { NULL, NULL } };
static const WM M_MM[] = { { "get_AppMemoryUsage", (void *)mm_use }, { "get_AppMemoryUsageLimit", (void *)mm_limit }, { "get_AppMemoryUsageLevel", (void *)mm_level }, { NULL, NULL } };
static HRESULT WINAPI gh_new(WF *t, GUID *out) { typedef HRESULT (WINAPI *P)(GUID *); P f = (P)wrt_shim("CoCreateGuid"); (void)t; if (!out) return E_POINTER; return f ? f(out) : E_FAIL; }
static HRESULT WINAPI gh_empty(WF *t, GUID *out) { static const GUID z; (void)t; OUTP(z); }
static HRESULT WINAPI gh_eq(WF *t, const GUID *a, const GUID *b, BYTE *out) { (void)t; if (!a || !b) return E_POINTER; OUTP((BYTE)!memcmp(a, b, 16)); }
static const WM M_GH[] = { { "CreateNewGuid", (void *)gh_new }, { "get_Empty", (void *)gh_empty }, { "Equals", (void *)gh_eq }, { NULL, NULL } };
void wrt_language(char *b)                                   /* "tr-TR": the user's */
{
    typedef int (WINAPI *P)(LCID, LCTYPE, LPSTR, int); HMODULE k = GetModuleHandleA("KERNEL32.DLL"); P f = (P)wrt_shim("GetLocaleInfoA"); LCID l = GetUserDefaultLCID(); char c[12]; if (!f) f = (P)GetProcAddress(k, "GetLocaleInfoA");
    b[0] = c[0] = 0; if (f) { f(l, 0x59, b, 9); f(l, 0x5A, c, 9); }          /* LOCALE_SISO639LANGNAME, -3166CTRYNAME */
    if (!b[0]) lstrcpyA(b, "en"); if (!c[0]) lstrcpyA(c, "US"); lstrcatA(b, "-"); lstrcatA(b, c);
}
static HRESULT WINAPI al_get(WF *t, HS *out) { (void)t; OUTP(hs_dup(wrt_get_s(t->o, "*over"))); }
static HRESULT WINAPI al_put(WF *t, HS s) { wrt_put_s(t->o, "*over", s); return S_OK; }
static HRESULT WINAPI al_list(WF *t, void **out) { WO *v = wv_view("String"); char b[32]; HS h; if (!out) return E_POINTER; *out = NULL; if (!v) return E_OUTOFMEMORY; h = wrt_get_s(t->o, "*over"); if (h) wv_add(v, &h); wrt_language(b); h = hs_a(b); wv_add(v, &h); hs_del(h); return wo_out(v, out); }
static const WM M_AL[] = { { "get_PrimaryLanguageOverride", (void *)al_get }, { "put_PrimaryLanguageOverride", (void *)al_put }, { "get_Languages", (void *)al_list }, { "get_ManifestLanguages", (void *)al_list }, { NULL, NULL } };
static HRESULT gr_set(WO *o, const char *two) { put_a(o, "Code", two); put_a(o, "CodeTwoLetter", two); put_a(o, "CodeThreeLetter", ""); put_a(o, "CodeThreeDigit", ""); put_a(o, "DisplayName", two); put_a(o, "NativeName", two); return S_OK; }
static HRESULT gr_init(WO *o) { char b[32]; wrt_language(b); return gr_set(o, strchr(b, '-') ? strchr(b, '-') + 1 : "US"); }
static HRESULT WINAPI gr_make(WF *t, HS s, void **out) { WO *o = wo_new("Windows.Globalization.GeographicRegion"); char b[16]; (void)t; if (!out) return E_POINTER; *out = NULL; if (!o) return E_OUTOFMEMORY; hs_to_a(s, b, sizeof b); gr_set(o, b); return wo_out(o, out); }
static HRESULT WINAPI gr_sup(WF *t, HS s, BYTE *out) { UINT n; (void)t; hs_raw(s, &n); OUTP((BYTE)(n == 2 || n == 3)); }
static const WM M_GRF[] = { { "CreateGeographicRegion", (void *)gr_make }, { NULL, NULL } };
static const WM M_GRS[] = { { "IsSupported", (void *)gr_sup }, { NULL, NULL } };

/* ---- the network: is there one ------------------------------------------------------------------------------------------ */
static int online(void)
{
    typedef DWORD (WINAPI *P)(void *, DWORD *, BOOL); static P f; static BYTE b[4096]; DWORD n = sizeof b, i, k; const DWORD *t = (const DWORD *)b;
    if (!f) f = (P)wrt_shim("GetIpForwardTable");
    if (!f || f(b, &n, FALSE)) return 0;
    for (i = 0, k = t[0]; i < k; i++) if (!t[1 + 14 * i] && t[1 + 14 * i + 3]) return 1;         /* a way to everywhere: destination 0, a next hop */
    return 0;
}
static WO *profile(void)
{
    WO *o = wo_new("Windows.Networking.Connectivity.ConnectionProfile"), *c = wo_new("Windows.Networking.Connectivity.ConnectionCost");
    if (!o || !c) return NULL;
    put_a(o, "ProfileName", "Network"); wrt_put_i(c, "NetworkCostType", 1); put_b(c, "Roaming", 0); put_b(c, "OverDataLimit", 0); put_b(c, "ApproachingDataLimit", 0); wrt_put_own(o, "*cost", c); put_b(o, "IsWwanConnectionProfile", 0); put_b(o, "IsWlanConnectionProfile", 0);
    return o;
}
static HRESULT WINAPI ni_all(WF *t, void **out) { WO *v = wv_view("Windows.Networking.Connectivity.ConnectionProfile"), *p; void *u; (void)t; if (!out) return E_POINTER; *out = NULL; if (!v) return E_OUTOFMEMORY; if (online() && (p = profile()) != NULL) { u = wo_def(p); wv_add(v, &u); wo_rel(p); } return wo_out(v, out); }
static HRESULT WINAPI ni_inet(WF *t, void **out) { (void)t; if (!out) return E_POINTER; *out = NULL; return online() ? wo_out(profile(), out) : S_OK; }
static HRESULT WINAPI cp_level(WF *t, int *out) { (void)t; OUTP(online() ? 3 : 0); }
static HRESULT WINAPI cp_cost(WF *t, void **out) { if (!out) return E_POINTER; if ((*out = wrt_get_o(t->o, "*cost")) != NULL) ADDREF(*out); return S_OK; }
static const WM M_NI[] = { { "GetConnectionProfiles", (void *)ni_all }, { "GetInternetConnectionProfile", (void *)ni_inet }, { NULL, NULL } };
static const WM M_CP[] = { { "GetNetworkConnectivityLevel", (void *)cp_level }, { "GetConnectionCost", (void *)cp_cost }, { NULL, NULL } };

/* ---- texts of the program: ResourceLoader ------------------------------------------------------------------------------------ */
static HRESULT WINAPI rl_get(WF *t, HS name, HS *out) { char m[80], b[300]; if (!out) return E_POINTER; hs_to_a(wrt_get_s(t->o, "*map"), m, sizeof m); hs_to_a(name, b, sizeof b); *out = wrt_resource(wrt_package()->dir, b, m[0] ? m : "Resources"); return S_OK; }      /* (nothing there: an empty text and no error, as on Windows) */
static HRESULT WINAPI rl_map(WF *t, HS m, void **out) { WO *o = wo_new("Windows.ApplicationModel.Resources.ResourceLoader"); (void)t; if (!out) return E_POINTER; *out = NULL; if (!o) return E_OUTOFMEMORY; wrt_put_s(o, "*map", m); return wo_out(o, out); }
static HRESULT WINAPI rl_cur(WF *t, void **out) { return rl_map(t, NULL, out); }
static const WM M_RL[] = { { "GetString", (void *)rl_get }, { NULL, NULL } };
static const WM M_RLF[] = { { "CreateResourceLoaderByName", (void *)rl_map }, { NULL, NULL } };
static const WM M_RLS[] = { { "GetForCurrentView#6", (void *)rl_cur }, { "GetForCurrentView#7", (void *)rl_map }, { "GetForViewIndependentUse#8", (void *)rl_cur }, { "GetForViewIndependentUse#9", (void *)rl_map }, { NULL, NULL } };

const WI wrt_i_sys[] = {
    { WSE "IProtectionPolicyManagerStatics*", M_PPM, 1 }, { WSE "IFileProtectionManagerStatics*", M_FPM, 1 },
    { "Windows.ApplicationModel.IPackageStatics", M_PKS, 0 }, { "Windows.ApplicationModel.IPackage3", M_PK3, 0 }, { "Windows.Storage.IApplicationDataContainer", M_AC, 0 }, { "Windows.Storage.IApplicationData", M_AD, 0 }, { "Windows.Storage.ISetVersionRequest", M_SVR, 0 }, { "Windows.Security.Credentials.IPasswordVault", M_PV, 0 }, { "Windows.Security.Credentials.ICredentialFactory", M_PCF, 0 }, { "Windows.Security.Credentials.IPasswordCredential", M_PCR, 0 }, { "Windows.Storage.ISetVersionDeferral", M_SVD, 0 }, { "Windows.Storage.IApplicationData2", M_AD2, 0 }, { "Windows.Storage.IApplicationData3", M_AD3, 0 }, { "Windows.Storage.IApplicationDataStatics", M_ADS, 0 },
    { "Windows.Foundation.IUriRuntimeClass", M_U, 0 }, { "Windows.Foundation.IUriRuntimeClassWithAbsoluteCanonicalUri", M_U2, 0 }, { "Windows.Foundation.IUriRuntimeClassFactory", M_UF, 0 }, { "Windows.Foundation.IUriEscapeStatics", M_UE, 0 }, { "Windows.Foundation.IStringable", M_SB, 0 },
    { "Windows.System.ILauncherStatics", M_LN, 0 }, { "Windows.System.ILauncherStatics3", M_LN3, 0 }, { "Windows.Foundation.Metadata.IApiInformationStatics", M_AI, 0 }, { "Windows.System.Profile.IAnalyticsInfoStatics", M_AN, 0 }, { "Windows.System.IMemoryManagerStatics", M_MM, 0 }, { "Windows.System.IMemoryManagerStatics2", M_MM2, 0 }, { "Windows.System.Power.IPowerManagerStatics", M_PWR, 1 }, { "Windows.ApplicationModel.ILimitedAccessFeaturesStatics", M_LAF, 0 }, { "Windows.Foundation.IGuidHelperStatics", M_GH, 0 },
    { "Windows.Globalization.IApplicationLanguagesStatics", M_AL, 0 }, { "Windows.Globalization.IGeographicRegionFactory", M_GRF, 0 }, { "Windows.Globalization.IGeographicRegionStatics", M_GRS, 0 }, { "Windows.Networking.Connectivity.INetworkInformationStatics", M_NI, 0 }, { "Windows.Networking.Connectivity.IConnectionProfile", M_CP, 0 },
    { "Windows.ApplicationModel.Resources.IResourceLoader", M_RL, 0 }, { "Windows.ApplicationModel.Resources.IResourceLoaderFactory", M_RLF, 0 }, { "Windows.ApplicationModel.Resources.IResourceLoaderStatics2", M_RLS, 0 }, { NULL, NULL, 0 } };
const WC wrt_c_sys[] = { { "Windows.ApplicationModel.Package", pk_init, 0 }, { "Windows.Security.ExchangeActiveSyncProvisioning.EasClientDeviceInformation", ea_init, 0 }, { "Windows.Globalization.GeographicRegion", gr_init, 0 }, { "Windows.System.LauncherOptions", NULL, 1 }, { "Windows.Storage.SetVersionRequest", NULL, 1 }, { PWC, NULL, 1 }, { "Windows.Storage.SetVersionDeferral", NULL, 1 }, { "Windows.System.FolderLauncherOptions", NULL, 1 },
    { "Windows.Storage.ApplicationDataContainerSettings", wmap_init, 0 }, { "Windows.Storage.ApplicationDataCompositeValue", wmap_init, 0 }, { NULL, NULL, 0 } };
