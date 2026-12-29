/*
 * wrtxtxt.c - RetroExtender's Windows Runtime: XAML from its text
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * XamlReader.Load, and the looks that controls have when neither the program
 * nor its page gives them a template (defaults.xaml, part of this DLL; written
 * for it, not Microsoft's generic.xaml).
 *
 * What a page's text can hold and this reader knows: elements and values,
 * attributes, attached properties, property elements, resources with x:Key and
 * styles for a type, templates, visual states, {Binding}, {TemplateBinding},
 * {StaticResource}, {ThemeResource}, {RelativeSource}, {x:Null}.  There are no
 * event handlers and no x:Class in such a text (Windows refuses them too).
 */
#include "wrtxaml.h"
#define WUX "Windows.UI.Xaml."
#define WUC "Windows.UI.Xaml.Controls."
#define PARSE ((HRESULT)0x802B000AL)

typedef struct AT { struct AT *next; char *k, *v; } AT;
typedef struct ND { struct ND *up, *kid, *next; char *name, *text; AT *at; } ND;          /* text: what stands between the tags, without the elements */
typedef struct DOC { ND *root; char *buf; int keep; const char *bad; } DOC;                /* keep: a template refers to it */
typedef struct { DOC *doc; WO *tp, *scope, *names; void *st[64]; int d; HRESULT hr; void *page; } BC;

/* ---- the text as a tree --------------------------------------------------------------------- */
static int blank(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
static char *ent(char *s, char *e)                           /* the entities, in place; its new end */
{
    char *d = s; while (s < e) {
        if (*s != '&') { *d++ = *s++; continue; }
        if (!strncmp(s, "&lt;", 4)) { *d++ = '<'; s += 4; } else if (!strncmp(s, "&gt;", 4)) { *d++ = '>'; s += 4; } else if (!strncmp(s, "&amp;", 5)) { *d++ = '&'; s += 5; } else if (!strncmp(s, "&quot;", 6)) { *d++ = '"'; s += 6; } else if (!strncmp(s, "&apos;", 6)) { *d++ = '\''; s += 6; }
        else if (s[1] == '#') { DWORD c = 0; WCHAR w[2]; BYTE b[8]; int n, i; s += 2; if (*s == 'x' || *s == 'X') for (s++; s < e && *s != ';'; s++) c = c * 16 + (*s <= '9' ? *s - '0' : (*s | 32) - 'a' + 10); else for (; s < e && *s != ';'; s++) c = c * 10 + *s - '0'; if (*s == ';') s++; n = 1; if (c > 0xFFFF) { w[0] = (WCHAR)(0xD7C0 + (c >> 10)); w[1] = (WCHAR)(0xDC00 | (c & 0x3FF)); n = 2; } else w[0] = (WCHAR)c; n = wrt_to8(w, n, b); for (i = 0; i < n; i++) *d++ = (char)b[i]; }          /* (never longer than "&#1;") */
        else *d++ = *s++;
    }
    return d;
}
static void nd_free(ND *n) { ND *k, *m; AT *a, *b; for (k = n->kid; k; k = m) { m = k->next; nd_free(k); } for (a = n->at; a; a = b) { b = a->next; wrt_free(a); } wrt_free(n->text); wrt_free(n); }
static void doc_free(DOC *d) { if (d->keep) return; if (d->root) nd_free(d->root); wrt_free(d->buf); wrt_free(d); }
static void text(ND *n, const char *s, int l)                /* added to what is there */
{
    int h = n->text ? lstrlenA(n->text) : 0, i; char *t; for (i = 0; i < l && blank(s[i]); i++) ; if (i == l) return;
    if ((t = (char *)wrt_alloc(h + l + 1)) == NULL) return; if (h) memcpy(t, n->text, h); memcpy(t + h, s, l); t[h + l] = 0; wrt_free(n->text); n->text = t;
}
static DOC *doc_of(char *b)                                  /* b: UTF-8, taken over */
{
    DOC *d = (DOC *)wrt_alloc(sizeof *d); ND *up = NULL, *n, **q; char *p = b, *s, *e, c; AT *a, **qa; if (!d) return NULL; d->buf = b;
    if ((BYTE)p[0] == 0xEF && (BYTE)p[1] == 0xBB) p += 3;
    while (*p) {
        if (*p != '<') { for (s = p; *p && *p != '<'; p++) ; if (up) { char *t; int l = (int)(p - s); if ((t = (char *)wrt_alloc(l + 1)) != NULL) { memcpy(t, s, l); t[l] = 0; text(up, t, (int)(ent(t, t + l) - t)); wrt_free(t); } } continue; }
        if (!strncmp(p, "<!--", 4)) { if ((p = strstr(p, "-->")) == NULL) { d->bad = "a comment"; return d; } p += 3; continue; }
        if (!strncmp(p, "<![CDATA[", 9)) { s = p + 9; if ((p = strstr(s, "]]>")) == NULL) { d->bad = "CDATA"; return d; } if (up) text(up, s, (int)(p - s)); p += 3; continue; }
        if (p[1] == '?' || p[1] == '!') { while (*p && *p != '>') p++; if (*p) p++; continue; }
        if (p[1] == '/') { for (p += 2; *p && *p != '>'; p++) ; if (*p) p++; if (!up) { d->bad = "an end without a beginning"; return d; } up = up->up; continue; }
        if ((n = (ND *)wrt_alloc(sizeof *n)) == NULL) return d; n->up = up; if (up) { for (q = &up->kid; *q; q = &(*q)->next) ; *q = n; } else if (d->root) { wrt_free(n); d->bad = "more than one element"; return d; } else d->root = n;
        for (n->name = ++p; *p && !blank(*p) && *p != '>' && *p != '/'; p++) ; qa = &n->at;
        for (c = *p, *p = 0; ; ) {
            if (blank(c)) { do c = *++p; while (blank(c)); }
            if (!c) { d->bad = "an element that does not end"; return d; }
            if (c == '>') { p++; up = n; break; }
            if (c == '/') { if (*++p == '>') p++; break; }
            for (s = p; *p && *p != '=' && !blank(*p); p++) ; e = p; while (blank(*p)) p++; if (*p != '=') { d->bad = "an attribute without a value"; return d; } *e = 0; do p++; while (blank(*p)); c = *p; if (c != '"' && c != '\'') { d->bad = "an attribute without quotes"; return d; }
            if ((a = (AT *)wrt_alloc(sizeof *a)) == NULL) return d; a->k = s; a->v = ++p; while (*p && *p != c) p++; if (!*p) { d->bad = "a value that does not end"; return d; } *ent(a->v, p) = 0; *qa = a; qa = &a->next; c = *++p; if (c && !blank(c) && c != '>' && c != '/') c = ' ', p--;
        }
    }
    if (up || !d->root) d->bad = "the end is missing"; return d;
}
static const char *at_of(ND *n, const char *k) { AT *a; for (a = n->at; a; a = a->next) if (!strcmp(a->k, k)) return a->v; return NULL; }

/* ---- names ------------------------------------------------------------------------------------ */
static const char *full(ND *n, const char *s, char *b)       /* "Button", "local:Thing": the full name of the class; NULL */
{
    const char *p = strchr(s, ':'), *v, *r; char k[60]; int l; ND *q;
    if (!p) { if ((r = xa_full(s)) != NULL) { wrt_ncpy(b, r, 260); return b; } wsprintfA(b, "%.120s", s); return wm_class(b) ? b : NULL; }
    l = (int)(p - s); if (l > 40) return NULL; lstrcpyA(k, "xmlns:"); memcpy(k + 6, s, l); k[6 + l] = 0;
    for (q = n; q; q = q->up) if ((v = at_of(q, k)) != NULL) { if (!strncmp(v, "using:", 6)) { wsprintfA(b, "%.120s.%.120s", v + 6, p + 1); return b; } if (strstr(v, "winfx/2006/xaml/presentation")) return full(n, p + 1, b); wsprintfA(b, "x:%.120s", p + 1); return b; }
    if (l == 1 && *s == 'x') { wsprintfA(b, "x:%.120s", p + 1); return b; }
    return NULL;
}
static const char *type_above(ND *n, char *b)                /* the TargetType a Setter or a binding of a template goes by */
{ const char *v; ND *q; for (q = n; q; q = q->up) if ((v = at_of(q, "TargetType")) != NULL) return full(q, v, b); return NULL; }

/* ---- values ------------------------------------------------------------------------------------- */
static void *resource(BC *c, const char *k) { int i; void *r = NULL; WO *o; for (i = c->d - 1; i >= 0 && !r; i--) if ((o = wo_inner(c->st[i])) != NULL) r = xa_look(o, k); return r ? r : xa_resource(c->scope, k); }
static XE *near_(BC *c) { int i; XE *e; for (i = c->d - 1; i >= 0; i--) if ((e = xe_from(c->st[i])) != NULL) return e; return c->tp ? xe_of(c->tp) : NULL; }
static void *make(BC *c, ND *n);
static void *typed(const char *type, const char *s)          /* a value of one of the system's types from its text; NULL */
{
    const MIF *m; WT t; XV v; DWORD b[9]; void *r = NULL; m = wm_gen("Windows.Foundation.IReference`1", type); v.k = XK_STR; v.v.s = hs_a(s);
    if (m) { t = wm_argtype(m, 0); if (SUCCEEDED(xa_convert(&v, &t, b))) { xa_box(&t, b, &r); xa_leave(&t, b); } }
    if (!r) r = xa_from(type, v.v.s); hs_del(v.v.s); return r;
}
static HS u8(const char *s) { int n = lstrlenA(s); WCHAR *w = (WCHAR *)wrt_alloc((n + 1) * 2); HS h = NULL; if (w) { h = hs_new(w, wrt_utf8((const BYTE *)s, n, w)); wrt_free(w); } return h; }
static int word(const char **p, char *b, int max)            /* up to a comma, a '=' or the end; what is in quotes or braces belongs together */
{
    const char *s = *p; int n = 0, depth = 0; char q = 0; while (blank(*s)) s++;
    for (; *s; s++) { if (q) { if (*s == q) { q = 0; continue; } } else if (*s == '\'' || *s == '"') { q = *s; continue; } else if (*s == '{') depth++; else if (*s == '}') { if (!depth) break; depth--; } else if (!depth && (*s == ',' || *s == '=')) break; if (n < max - 1) b[n++] = *s; }
    while (n && b[n - 1] == ' ') n--; b[n] = 0; *p = s; return n;
}
static void *markup(BC *c, ND *n, const char *s, char *tb)   /* "{...}"; a reference; tb: the property a TemplateBinding names (120) */
{
    char kind[60], a[400], v[400]; int k = 0; void *o = NULL, *r = NULL; const char *p = s + 1; XV x; tb[0] = 0;
    while (blank(*p)) p++; while (*p && !blank(*p) && *p != '}' && k < 59) kind[k++] = *p++; kind[k] = 0;
    if (!strcmp(kind, "x:Null")) return NULL;
    if (!strcmp(kind, "StaticResource") || !strcmp(kind, "ThemeResource")) { word(&p, a, sizeof a); if (*p == '=') { p++; word(&p, a, sizeof a); } if ((r = resource(c, a)) == NULL) c->hr = PARSE; return r; }
    if (!strcmp(kind, "TemplateBinding")) { word(&p, a, sizeof a); if (*p == '=') { p++; word(&p, a, sizeof a); } wrt_ncpy(tb, a, 110); return NULL; }
    if (!strcmp(kind, "Binding")) o = xa_make(WUX "Data.Binding"); else if (!strcmp(kind, "RelativeSource")) o = xa_make(WUX "Data.RelativeSource"); else { wrt_once("a page's text asks for:", kind); c->hr = PARSE; return NULL; }
    while (o && *p && *p != '}') {
        if (*p == ',') p++; if (!word(&p, a, sizeof a) && *p != '=') break;
        if (*p == '=') { p++; word(&p, v, sizeof v); } else { lstrcpyA(v, a); lstrcpyA(a, !strcmp(kind, "Binding") ? "Path" : "Mode"); }
        if (v[0] == '{' && v[1] != '}') { char t2[120]; r = markup(c, n, v, t2); x.k = r ? XK_OBJ : XK_NULL; x.v.u = (IUnknown *)r; xa_set(o, NULL, a, &x); if (r) RELEASE(r); }
        else { x.k = XK_STR; x.v.s = u8(v); if (FAILED(xa_set(o, NULL, a, &x))) wrt_once("a page's text: a binding does not know", a); hs_del(x.v.s); }
    }
    return o;
}
static void put(BC *c, ND *n, void *o, const char *owner, const char *prop, const char *v)      /* prop="v" */
{
    XV x; HRESULT hr; char tb[120]; WO *b, *w = wo_inner(o); void *r;
    if (v[0] == '{' && v[1] != '}') {
        r = markup(c, n, v, tb);
        if (tb[0]) { char q[300], g[260], *d; wrt_ncpy(q, tb, sizeof q); if ((d = strrchr(q, '.')) != NULL && q[0] != '(') { const char *ow; *d++ = 0; ow = full(n, q, g); if (ow && c->tp && !wo_is(c->tp, ow)) wsprintfA(tb, "(%.60s.%.50s)", q, d); else wrt_ncpy(tb, strrchr(tb, '.') + 1, 100); } xt_tbind(near_(c), o, owner, prop, tb, c->tp); return; }
        if (r && (b = wo_of(r)) != NULL && b->c && !strcmp(NM(b->c->name), WUX "Data.Binding") && !(w && wo_is(w, WUX "Setter"))) { xt_bind(near_(c), o, owner, prop, b, c->tp); RELEASE(r); return; }
        x.k = r ? XK_OBJ : XK_NULL; x.v.u = (IUnknown *)r; hr = xa_set(o, owner, prop, &x); if (r) RELEASE(r);
    } else { if (v[0] == '{') v += 2; x.k = XK_STR; x.v.s = u8(v); hr = xa_set(o, owner, prop, &x); hs_del(x.v.s); }
    if (FAILED(hr)) { char m[260]; wsprintfA(m, "%.80s of %.120s: %08lX", prop, w && w->c ? NM(w->c->name) : "?", hr); wrt_once("a page's text sets what is not there:", m); if (!c->doc->keep || c->page) c->hr = hr; }
}
static void setter(BC *c, ND *n, void *o)
{
    char b[260], t[260], *q; const char *p = at_of(n, "Property"), *v = at_of(n, "Value"), *ow; WO *d; XV x; void *r;
    if (p) { wrt_ncpy(t, p, sizeof t); if ((q = strrchr(t, '.')) != NULL) { *q++ = 0; ow = full(n, t, b); } else { q = t; ow = type_above(n, b); } if (ow && (d = xa_prop(ow, q)) != NULL) wrt_put_o(wo_inner(o), "Property", wo_def(d)); else { wrt_once("a style of a page's text sets", p); c->hr = PARSE; } }
    if ((p = at_of(n, "Target")) != NULL) put(c, n, o, NULL, "Target", p);
    if (v) put(c, n, o, NULL, "Value", v); else { ND *k; for (k = n->kid; k; k = k->next) { ND *m = strchr(k->name, '.') ? k->kid : k; if (m && (r = make(c, m)) != NULL) { x.k = XK_OBJ; x.v.u = (IUnknown *)r; xa_set(o, NULL, "Value", &x); RELEASE(r); } else if (k->text) put(c, n, o, NULL, "Value", k->text); } }
}
static void to_dict(WO *d, ND *n, void *v)
{
    const char *k = at_of(n, "x:Key"), *t; char b[300]; HS h; void *x = NULL; if (!k) k = at_of(n, "x:Name");
    if (!k && (t = at_of(n, "TargetType")) != NULL) { char f[260]; if (full(n, t, f)) { wsprintfA(b, "*style:%.250s", f); k = b; } }
    if (!k || !v) return; h = u8(k); wrt_box_s(h, &x); hs_del(h); if (x) { wmap_put(d, &x, &v); RELEASE(x); }
}
static int is_map(WO *o) { return o && o->fin && (wo_is(o, WUX "ResourceDictionary") || (!wv_of(o) && o->c == NULL && o->fin != wv_fin())); }
static void into(BC *c, void *coll, ND *k)                   /* the elements below k into a collection or dictionary */
{
    WO *d = wo_inner(coll); void *v; int m = d && (d->fin != wv_fin()); (void)is_map;
    for (; k; k = k->next) { if (strchr(k->name, '.')) continue; if ((v = make(c, k)) == NULL) continue; if (m) to_dict(d, k, v); else if (FAILED(xa_append(coll, v))) { wrt_once("a page's text: this cannot be added:", k->name); c->hr = PARSE; } RELEASE(v); }
}
static const char *content(WO *o)                            /* the property that takes what stands between the tags */
{
    static const char *const T[][2] = { { WUC "Panel", "Children" }, { WUC "ContentPresenter", "Content" }, { WUC "ItemsControl", "Items" }, { WUC "UserControl", "Content" }, { WUC "ContentControl", "Content" }, { WUC "Border", "Child" }, { WUC "Viewbox", "Child" }, { WUC "Primitives.Popup", "Child" }, { WUC "TextBlock", "Inlines" }, { WUC "RichTextBlock", "Blocks" }, { WUX "Documents.Paragraph", "Inlines" }, { WUX "Documents.Span", "Inlines" }, { WUX "Documents.Run", "Text" },
        { WUC "SplitView", "Content" }, { WUC "Flyout", "Content" }, { WUC "MenuFlyout", "Items" }, { WUC "MenuFlyoutSubItem", "Items" }, { WUX "Style", "Setters" }, { WUX "VisualStateGroup", "States" }, { WUX "VisualState", "Storyboard" }, { WUX "Media.Animation.Storyboard", "Children" }, { WUX "Media.Animation.ObjectAnimationUsingKeyFrames", "KeyFrames" }, { WUX "Media.Animation.DoubleAnimationUsingKeyFrames", "KeyFrames" }, { WUX "Media.Animation.ColorAnimationUsingKeyFrames", "KeyFrames" },
        { WUX "Media.GradientBrush", "GradientStops" }, { WUX "Media.PathGeometry", "Figures" }, { WUX "Media.PathFigure", "Segments" }, { WUX "Media.GeometryGroup", "Children" }, { WUX "Media.TransformGroup", "Children" }, { WUC "RelativePanel", "Children" } }; int i;
    for (i = 0; i < (int)(sizeof T / sizeof T[0]); i++) if (wo_is(o, T[i][0])) return T[i][1]; return NULL;
}
static void inside(BC *c, ND *n, void *o)
{
    WO *w = wo_inner(o); ND *k, *own; char b[260], t[200], *q; const char *ow, *cp; void *coll, *v; XV x; HRESULT hr; if (!w) return;
    for (k = n->kid; k; k = k->next) if (strchr(k->name, '.')) {              /* <Grid.RowDefinitions> */
        wrt_ncpy(t, k->name, sizeof t); q = strrchr(t, '.'); *q++ = 0; ow = full(n, t, b); if (ow && (wo_is(w, ow) || !wm_class(ow))) ow = NULL;
        if (!k->kid) { if (k->text) put(c, n, o, ow, q, k->text); continue; }
        coll = NULL; xa_get(o, ow, q, &coll); { WO *cw = coll ? wo_inner(coll) : NULL; int list = cw && (cw->fin == wv_fin() || wo_is(cw, WUX "ResourceDictionary") || !strcmp(q, "ThemeDictionaries")); if (cw && !list && wv_of(cw) && !strcmp(q, "Setters")) list = 1;
            if (list && !(k->kid->next == NULL && !strcmp(k->kid->name, "ResourceDictionary") && !strcmp(q, "Resources"))) { c->st[c->d < 63 ? c->d++ : c->d] = coll; into(c, coll, k->kid); c->d--; }
            else if ((v = make(c, k->kid)) != NULL) { WO *bd = wo_of(v); if (bd && bd->c && !strcmp(NM(bd->c->name), WUX "Data.Binding")) xt_bind(near_(c), o, ow, q, bd, c->tp); else { x.k = XK_OBJ; x.v.u = (IUnknown *)v; hr = xa_set(o, ow, q, &x); if (FAILED(hr)) { wsprintfA(b, "%.60s of %.100s: %08lX", q, n->name, hr); wrt_once("a page's text sets what is not there:", b); c->hr = hr; } } RELEASE(v); } }
        if (coll) RELEASE(coll);
    }
    for (own = n->kid; own && strchr(own->name, '.'); own = own->next) ;
    if (wo_is(w, WUX "ResourceDictionary")) { into(c, o, own); return; }
    if ((cp = content(w)) == NULL) { if (own) wrt_once("a page's text: nothing is known to go into", n->name); return; }
    if (!own) { if (n->text) { if (!strcmp(cp, "Inlines")) cp = "Text"; if (!strcmp(cp, "Content") || !strcmp(cp, "Text")) put(c, n, o, NULL, cp, n->text); } return; }
    coll = NULL; if (strcmp(cp, "Content") && strcmp(cp, "Child") && strcmp(cp, "Storyboard")) xa_get(o, NULL, cp, &coll);
    if (coll) { into(c, coll, own); RELEASE(coll); } else if ((v = make(c, own)) != NULL) { x.k = XK_OBJ; x.v.u = (IUnknown *)v; xa_set(o, NULL, cp, &x); RELEASE(v); }
}
static void *make(BC *c, ND *n)
{
    char b[260]; const char *f = full(n, n->name, b), *t; void *o = NULL; WO *w; AT *a; HS h;
    if (!strcmp(n->name, "StaticResource") || !strcmp(n->name, "ThemeResource")) { t = at_of(n, "ResourceKey"); return t ? resource(c, t) : NULL; }
    if (!f) { wrt_once("a page's text names an unknown class:", n->name); c->hr = PARSE; return NULL; }
    if (f[0] == 'x' && f[1] == ':') { const char *s = n->text ? n->text : ""; double d; int i; BYTE y; while (blank(*s)) s++;
        if (!strcmp(f + 2, "Null")) return NULL; if (!strcmp(f + 2, "String")) { h = u8(n->text ? n->text : ""); wrt_box_s(h, &o); hs_del(h); } else if (!strcmp(f + 2, "Boolean")) { y = (BYTE)(*s == 'T' || *s == 't'); wrt_box(PT_BOOL, &y, &o); } else { h = u8(s); { WT dt; XV v; DWORD q[9]; const MIF *m = wm_gen("Windows.Foundation.IReference`1", "Double"); d = 0; if (m) { dt = wm_argtype(m, 0); v.k = XK_STR; v.v.s = h; if (SUCCEEDED(xa_convert(&v, &dt, q))) memcpy(&d, q, 8); } } hs_del(h); i = (int)d; if (!strcmp(f + 2, "Int32")) wrt_box(PT_I4, &i, &o); else wrt_box(PT_F8, &d, &o); } return o; }
    { const MCL *k = wm_class(f); if (k == NULL) { if ((o = typed(f, n->text ? n->text : "")) != NULL) return o; { char g[260]; static const char *const P[] = { "Windows.UI.", "Windows.UI.Text.", "Windows.Foundation." }; int i; const char *s = strrchr(f, '.'); s = s ? s + 1 : f; for (i = 0; i < 3; i++) { wsprintfA(g, "%s%.100s", P[i], s); if ((o = typed(g, n->text ? n->text : "")) != NULL) return o; } } } }
    if ((o = xa_make(f)) == NULL) { wrt_once("a page's text: cannot be made:", f); c->hr = PARSE; return NULL; }
    if (c->tp && strstr(f, "ContentPresenter")) { WO *w = wo_inner(o); if (w) wrt_put_i(w, "*tp", (int)c->tp); }
    if ((w = wo_inner(o)) == NULL) return o;
    if (c->d >= 63) { c->hr = PARSE; return o; }
    c->st[c->d++] = o;
    if (wo_is(w, WUX "Setter")) { setter(c, n, o); c->d--; return o; }
    if ((t = at_of(n, "x:Name")) != NULL || (t = at_of(n, "Name")) != NULL) { XV v; v.k = XK_STR; v.v.s = u8(t); if (xe_of(w)) xa_set(o, NULL, "Name", &v); else wrt_put_s(w, "Name", v.v.s); if (c->names) wmap_put(c->names, &v.v.s, &o); hs_del(v.v.s); }
    for (a = n->at; a; a = a->next) {
        char k[160], *q; if (!strncmp(a->k, "xmlns", 5) || !strncmp(a->k, "x:", 2) || !strcmp(a->k, "Name") || !strncmp(a->k, "d:", 2) || !strncmp(a->k, "mc:", 3)) continue;
        if (!strcmp(a->k, "TargetType")) { char g[260]; XV v; if (full(n, a->v, g)) { v.k = XK_STR; v.v.s = hs_a(g); xa_set(o, NULL, "TargetType", &v); hs_del(v.v.s); } continue; }
        wrt_ncpy(k, a->k, sizeof k); if ((q = strrchr(k, '.')) != NULL) { char g[260]; const char *ow; *q++ = 0; ow = full(n, k, g); if (!ow) { wrt_once("a page's text: nobody has the property", a->k); c->hr = PARSE; continue; } put(c, n, o, ow, q, a->v); } else put(c, n, o, NULL, k, a->v);
    }
    if (wo_is(w, WUX "FrameworkTemplate")) { ND *k; for (k = n->kid; k && strchr(k->name, '.'); k = k->next) ; if (k) { c->doc->keep = 1; wrt_put_i(w, "*xt", (int)k); wrt_put_i(w, "*xtd", (int)c->doc); } }
    else inside(c, n, o);
    c->d--; return o;
}
int xb_has(WO *t) { return t && (wrt_prop(t, "*xb") || wrt_prop(t, "*xt")); }
HRESULT xr_template(WO *t, const XTC *x, WO **names, void **out)
{
    BC c; void *r; WO *w; memset(&c, 0, sizeof c); c.doc = (DOC *)wrt_get_i(t, "*xtd", 0); c.tp = x->tp; c.scope = x->scope; c.names = wmap_new("String", "Object", 0); *out = r = make(&c, (ND *)wrt_get_i(t, "*xt", 0));
    if (r && c.names && (w = wo_inner(r)) != NULL && !wrt_prop(w, "*names")) wrt_put_o(w, "*names", wo_def(c.names));
    if (names) *names = c.names; else wo_rel(c.names); return r ? S_OK : FAILED(c.hr) ? c.hr : E_FAIL;
}
void *xr_text(char *b, WO *scope, HRESULT *hr)               /* b: UTF-8, taken over; a reference */
{
    DOC *d = doc_of(b); BC c; void *r = NULL; WO *w; memset(&c, 0, sizeof c); *hr = E_OUTOFMEMORY; if (!d) return NULL;
    if (d->bad) { wrt_log("this is no XAML: %s", d->bad); *hr = PARSE; doc_free(d); return NULL; }
    c.doc = d; c.scope = scope; c.page = scope; c.names = wmap_new("String", "Object", 0); r = make(&c, d->root);
    if (r && c.names && (w = wo_inner(r)) != NULL && !wrt_prop(w, "*names")) wrt_put_o(w, "*names", wo_def(c.names)); wo_rel(c.names);
    *hr = r ? S_OK : FAILED(c.hr) ? c.hr : PARSE; doc_free(d); return r;
}
/* ---- XamlReader -------------------------------------------------------------------------------- */
static HRESULT WINAPI rd_load(WF *t, HS s, void **out)
{
    UINT n; const WCHAR *w = hs_raw(s, &n); char *b; HRESULT hr; int l; (void)t; if (!out) return E_POINTER; *out = NULL; if ((b = (char *)wrt_alloc(n * 3 + 1)) == NULL) return E_OUTOFMEMORY;
    l = wrt_to8(w, (int)n, (BYTE *)b); b[l] = 0; *out = xr_text(b, NULL, &hr); return *out ? S_OK : wrt_error(hr, "The XAML cannot be read.");
}
static const WM M_RD[] = { { "Load", (void *)rd_load }, { "LoadWithInitialTemplateValidation", (void *)rd_load }, { NULL, NULL } };
const WI wrt_i_xtxt[] = { { WUX "Markup.IXamlReaderStatics", M_RD, 0 }, { NULL, NULL, 0 } };

/* ---- the looks of controls that nobody has given any ---------------------------------------------- */
WO *xr_default(const char *cls)                              /* the Style of defaults.xaml for this class; no reference; NULL */
{
    static WO *d; static int tried; char k[300]; HS h; void *x = NULL, **p;
    if (!tried) {
        HRSRC r = FindResourceA(wrt_inst, "DEFAULTS", RT_RCDATA); HGLOBAL g = r ? LoadResource(wrt_inst, r) : NULL; const char *s = g ? (const char *)LockResource(g) : NULL; DWORD n = r ? SizeofResource(wrt_inst, r) : 0; char *b; HRESULT hr; void *o; tried = 1;
        if (s && (b = (char *)wrt_alloc(n + 1)) != NULL) { memcpy(b, s, n); b[n] = 0; if ((o = xr_text(b, NULL, &hr)) == NULL) wrt_log("defaults.xaml cannot be read: %08lX", hr); else d = wo_inner(o); }
    }
    if (!d) return NULL; wsprintfA(k, "*style:%.250s", cls); h = hs_a(k); wrt_box_s(h, &x); hs_del(h); if (!x) return NULL; p = (void **)wmap_find(d, &x); RELEASE(x); return p ? wo_inner(*p) : NULL;
}
