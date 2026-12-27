/*
 * wrtpri.c - RetroExtender's Windows Runtime: resources.pri, the texts and pictures of a package
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The format is in src/common/rexpri.h.  Asked for are texts ("ms-resource:Name",
 * ResourceLoader), files with a scale or language in their name (Logo.scale-200.png
 * for ms-appx:///Logo.png), and compiled XAML pages, which are usually inside.
 *
 * REXLDR puts the packages a bundle has for a language or a size of screen, and
 * those of frameworks, into the program's folder; their resources.pri are
 * REXDEP20.PRI and up, and REXDEP0.PRI and up.
 */
#include "wrt.h"
#define REXPRI_OPEN(f) wrt_open(f)
#define REXPRI_UNDER
#include "../common/rexpri.h"

static struct { REXPRI f; int no; } g_pri[45]; static int g_n, g_tried;      /* no: -1 the program's own */ static char g_lang[100]; static REXPRIQ g_q;
static void pri(void)
{
    char f[MAX_PATH + 20]; int i;
    wrt_lock();
    if (!g_tried) {
        const WPK *k = wrt_package(); g_tried = 1;
        lstrcpyA(f, k->dir); lstrcatA(f, "\\resources.pri"); if (rexp_open(f, &g_pri[g_n].f)) g_pri[g_n++].no = -1; else wrt_log("no resources.pri in %s", k->dir);
        for (i = 0; i < 44; i++) { wsprintfA(f, "%s\\REXDEP%d.PRI", k->dir, i); if (GetFileAttributesA(f) != 0xFFFFFFFFUL && rexp_open(f, &g_pri[g_n].f)) g_pri[g_n++].no = i; }
        wrt_language(g_lang); lstrcatA(g_lang, ";en-US"); g_q.lang = g_lang; g_q.scale = 100;
    }
    wrt_unlock();
}
static int look(const WCHAR *p, int text, REXPRIV *v)        /* text: a language's own package before the program's */
{
    int i, pass; pri();
    for (pass = 0; pass < 3; pass++) for (i = 0; i < g_n; i++) if ((g_pri[i].no >= 20 ? !text : g_pri[i].no < 0 ? text : 2) == pass && rexp_get(&g_pri[i].f, p, &g_q, v)) return 1;
    return 0;
}
/* "ms-resource:Name", "ms-resource:///Resources/Name", "Name", "/Files/x", "Group.Text": as a path in the file */
static void path_of(const WCHAR *s, int n, const char *map, WCHAR *o, int co)
{
    int i = 0, k = 0, whole = 0; static const char pre[] = "ms-resource:";
    while (i < n && pre[i] && (s[i] | 32) == (WCHAR)(pre[i] | 32)) i++;
    if (pre[i]) i = 0;
    if (i + 1 < n && s[i] == '/' && s[i + 1] == '/') { i += 2; while (i < n && s[i] != '/') i++; whole = 1; } else if (i < n && s[i] == '/') whole = 1;
    while (i < n && s[i] == '/') i++;
    if (!whole) { while (*map && k < co - 2) o[k++] = (WCHAR)(BYTE)*map++; o[k++] = '/'; }
    for (; i < n && k < co - 1; i++) o[k++] = s[i] == '\\' ? '/' : s[i];
    o[k] = 0;
}
static HS get(const char *name, const char *map, int say);
HS wrt_resource(const char *dir, const char *name, const char *map) { (void)dir; return get(name, map, 1); }
HS wrt_resource_quiet(const char *name) { return get(name, NULL, 0); }
int wrt_resource_under(const char *name, int *pack, DWORD *at, char *rest, int cr)         /* the names below one ("okButton": "Content" ...), the program's own and its languages'; 0: no more; *pack and *at: 0 at first */
{
    WCHAR w[300], p[400]; int n = MultiByteToWideChar(CP_ACP, 0, name, -1, w, 300) - 1; DWORD k; if (n <= 0) return 0; path_of(w, n, "Resources", p, 400); pri();
    for (; *pack < g_n; ++*pack, *at = 0) if ((k = rexp_under(&g_pri[*pack].f, p, *at, rest, cr)) != 0) { *at = k; return 1; }
    return 0;
}
static HS get(const char *name, const char *map, int say)
{
    WCHAR w[300], p[400], *t; REXPRIV v; int i, n, ok; HS h = NULL;
    if (!name[0]) return NULL;
    n = MultiByteToWideChar(CP_ACP, 0, name, -1, w, 300) - 1; if (n <= 0) return NULL;
    path_of(w, n, map && *map ? map : "Resources", p, 400);
    ok = look(p, 1, &v);
    if (!ok) { for (i = 0; p[i]; i++) if (p[i] == '.') p[i] = '/'; ok = look(p, 1, &v); }          /* ("Button.Content" of a .resw file is Button/Content) */
    if (!ok && (!map || !*map)) { path_of(w, n, "", p, 400); ok = look(p[0] == '/' ? p + 1 : p, 1, &v); }          /* ("ms-resource:Resources/Name" of a manifest: with its map in front) */
    if (!ok || (v.kind & 255) > 1) { if (say) wrt_once("no such text in resources.pri:", name); return NULL; }
    if ((t = (WCHAR *)wrt_alloc(v.n * 2 + 4)) == NULL) return NULL;
    n = rexp_text(&v, t, (int)v.n + 2); h = hs_new(t, n); wrt_free(t);
    return h;
}
/* a file of the package by the name a program uses for it ("Assets/Logo.png", "App.xbf"): 1: data, 2: the name of the file that fits here (into file, MAX_PATH) */
int wrt_pri_file(const WCHAR *rel, const BYTE **data, DWORD *n, WCHAR *file)
{
    WCHAR p[400]; REXPRIV v; int k = 6, i; static const char pre[] = "Files/";
    for (i = 0; i < 6; i++) p[i] = (WCHAR)pre[i];
    while (*rel == '/' || *rel == '\\') rel++;
    for (; *rel && k < 399; rel++) p[k++] = *rel == '\\' ? '/' : *rel;
    p[k] = 0;
    if (!look(p, 0, &v)) return 0;
    if ((v.kind & 255) == 2) { if (data) *data = v.p; if (n) *n = v.n; return 1; }
    if ((v.kind & 255) == 1 && file) { rexp_text(&v, file, MAX_PATH); return 2; }
    return 0;
}

/* ---- Windows.ApplicationModel.Resources.Core: the same by name, for the runtime of .NET Native and others ------------ */
#define RC "Windows.ApplicationModel.Resources.Core."
#define RAW(name) static HRESULT WINAPI name(const WTH *h, DWORD *a)
#define SELF (((WF *)a[0])->o)
#define MN NM(h->m->name)
static HRESULT cx_init(WO *o)                                /* ResourceContext: what a resource is chosen by */
{
    static const char *const Q[][2] = { { "Contrast", "standard" }, { "Scale", "100" }, { "TargetSize", "256" }, { "LayoutDirection", "LTR" }, { "Theme", "Light" }, { "AlternateForm", "" }, { "DXFeatureLevel", "DX9" }, { "Configuration", "" }, { "DeviceFamily", "Desktop" } };
    WO *m = wmap_new("String", "String", 1), *v = wv_view("String"); HS k, s; int i; char b[40], *q; if (!m || !v) return E_OUTOFMEMORY;
    for (i = 0; i < 9; i++) { k = hs_a(Q[i][0]); s = hs_a(Q[i][1]); wmap_put(m, &k, &s); hs_del(k); hs_del(s); }
    wrt_language(b); k = hs_a("Language"); s = hs_a(b); wmap_put(m, &k, &s); hs_del(k); wv_add(v, &s); hs_del(s); q = strchr(b, '-'); k = hs_a("HomeRegion"); s = hs_a(q ? q + 1 : "US"); wmap_put(m, &k, &s); hs_del(k); hs_del(s);
    o->bag = 1; wrt_put_own(o, "QualifierValues", m); wrt_put_own(o, "Languages", v);
    return S_OK;
}
RAW(cx_get) { (void)h; if (!a[1]) return E_POINTER; *(void **)a[1] = NULL; return wo_out(wo_new(RC "ResourceContext"), (void *)a[1]); }
static WO *map_new(const WCHAR *path) { WO *o = wo_new(RC "ResourceMap"); HS s; if (!o) return NULL; o->bag = 1; s = hs_new(path, -1); wrt_put_s(o, "*path", s); hs_del(s); return o; }
RAW(rm_cur) { WO *o, *m, *c; WCHAR none = 0; (void)h; if (!a[1]) return E_POINTER; *(void **)a[1] = NULL; if (!wrt_prop(SELF, "*one")) { o = wo_new(RC "ResourceManager"); m = map_new(&none); c = wo_new(RC "ResourceContext"); if (!o || !m || !c) return E_OUTOFMEMORY; o->bag = 1; wrt_put_own(o, "MainResourceMap", m); wrt_put_own(o, "DefaultContext", c); wrt_put_own(SELF, "*one", o); } return wo_give(wo_of(wrt_get_o(SELF, "*one")), (void *)a[1]); }
RAW(rm_all)                                                 /* one map for each package: the program's own, frameworks */
{
    WO *m = wmap_new("String", RC "ResourceMap", 2), *q; char n[120]; HS k; int i; WCHAR none = 0; void *v; (void)h; if (!a[1]) return E_POINTER; *(void **)a[1] = NULL; if (!m) return E_OUTOFMEMORY; pri();
    for (i = 0; i < g_n; i++) if (rexp_mapname(&g_pri[i].f, n, sizeof n)) { k = hs_a(n); if (!wmap_find(m, &k) && (q = map_new(&none)) != NULL) { v = wo_def(q); wmap_put(m, &k, &v); wo_rel(q); } hs_del(k); }
    return wo_out(m, (void *)a[1]);
}
RAW(rm_isref) { UINT n; const WCHAR *w = hs_raw((HS)a[1], &n); static const char pre[] = "ms-resource:"; int i; (void)h; if (!a[2]) return E_POINTER; for (i = 0; pre[i] && (UINT)i < n && (w[i] | 32) == (WCHAR)(pre[i] | 32); i++) ; *(BYTE *)a[2] = (BYTE)!pre[i]; return S_OK; }
static void below(WO *map, HS name, WCHAR *p)                /* "Resources" + "Errors/Text" */
{
    UINT n, m; const WCHAR *w = hs_raw(wrt_get_s(map, "*path"), &n), *s = hs_raw(name, &m); int k = 0; static const char pre[] = "ms-resource:"; UINT i;
    for (i = 0; pre[i] && i < m && (s[i] | 32) == (WCHAR)(pre[i] | 32); i++) ;
    if (!pre[i]) { s += i; m -= i; if (m > 1 && s[0] == '/' && s[1] == '/') { for (s += 2, m -= 2; m && *s != '/'; s++) m--; } }
    while (m && *s == '/') s++, m--;
    if (n + m > 390) { p[0] = 0; return; }
    for (i = 0; i < n; i++) p[k++] = w[i]; if (n) p[k++] = '/';
    for (i = 0; i < m; i++) p[k++] = s[i] == '\\' ? '/' : s[i];
    p[k] = 0;
}
RAW(mp_sub)
{
    WCHAR p[400]; int i, ok = 0; (void)h;
    if (!a[2]) return E_POINTER; *(void **)a[2] = NULL; below(SELF, (HS)a[1], p); pri();
    for (i = 0; i < g_n && !ok; i++) ok = rexp_dir(&g_pri[i].f, p);
    return ok ? wo_out(map_new(p), (void *)a[2]) : S_OK;     /* NULL: no such part */
}
RAW(mp_val)
{
    WCHAR p[400], *t; REXPRIV v; WO *o; HS s; int n, k, at = SLOT(h) == 8 ? 3 : 2; BYTE y = 1;
    if (!a[at]) return E_POINTER; *(void **)a[at] = NULL; below(SELF, (HS)a[1], p);
    if (!look(p, 1, &v)) { for (k = 0; p[k]; k++) if (p[k] == '.') p[k] = '/'; if (!look(p, 1, &v)) return S_OK; }
    if ((o = wo_new(RC "ResourceCandidate")) == NULL) return E_OUTOFMEMORY;
    o->bag = 1; wrt_put(o, "IsMatch", 'b', &y, 1); wrt_put(o, "IsMatchAsDefault", 'b', &y, 1); wrt_put(o, "IsDefault", 'b', &y, 1);
    if ((v.kind & 255) < 2 && (t = (WCHAR *)wrt_alloc(v.n * 2 + 4)) != NULL) { n = rexp_text(&v, t, (int)v.n + 2); if (n && (v.kind & 255) == 1) { WCHAR f[MAX_PATH * 2]; MultiByteToWideChar(CP_ACP, 0, wrt_package()->dir, -1, f, MAX_PATH); k = lstrlenW(f); if (k + n < MAX_PATH * 2 - 2) { f[k++] = '\\'; memcpy(f + k, t, (n + 1) * 2); s = hs_new(f, k + n); } else s = NULL; } else s = hs_new(t, n); wrt_put_s(o, "ValueAsString", s); hs_del(s); wrt_free(t); }
    return wo_out(o, (void *)a[at]);
}
static const WM M_CXS[] = { { "GetForCurrentView", (void *)cx_get }, { "GetForViewIndependentUse", (void *)cx_get }, { "CreateMatchingContext", (void *)cx_get }, { NULL, NULL } };
static const WM M_RMS[] = { { "get_Current", (void *)rm_cur }, { "IsResourceReference", (void *)rm_isref }, { NULL, NULL } };
static const WM M_MP[] = { { "GetSubtree", (void *)mp_sub }, { "GetValue", (void *)mp_val }, { NULL, NULL } };
static const WM M_RM[] = { { "get_AllResourceMaps", (void *)rm_all }, { NULL, NULL } };
const WI wrt_i_pri[] = { { RC "IResourceManager", M_RM, 1 }, { RC "IResourceContextStatics2", M_CXS, 1 }, { RC "IResourceContextStatics3", M_CXS, 1 }, { RC "IResourceManagerStatics", M_RMS, 1 }, { RC "IResourceMap", M_MP, 1 }, { NULL, NULL, 0 } };
const WC wrt_c_pri[] = { { RC "ResourceContext", cx_init, 1 }, { NULL, NULL, 0 } };
