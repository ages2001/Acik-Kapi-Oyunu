/*
 * wrtpri.c - RetroExtender's Windows Runtime: resources.pri, the texts and pictures of a package
 * by ages2001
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
static HS get(const char *name, const char *map, int say)
{
    WCHAR w[300], p[400], *t; REXPRIV v; int i, n, ok; HS h = NULL;
    if (!name[0]) return NULL;
    n = MultiByteToWideChar(CP_ACP, 0, name, -1, w, 300) - 1; if (n <= 0) return NULL;
    path_of(w, n, map && *map ? map : "Resources", p, 400);
    ok = look(p, 1, &v);
    if (!ok) { for (i = 0; p[i]; i++) if (p[i] == '.') p[i] = '/'; ok = look(p, 1, &v); }          /* ("Button.Content" of a .resw file is Button/Content) */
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
