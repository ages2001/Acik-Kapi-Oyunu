/*
 * wrtxbf.c - RetroExtender's Windows Runtime: XAML - compiled pages (.xbf)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Visual Studio turns App.xaml into App.xbf, "XAML Binary Format" version 2:
 * tables of strings, types and properties, then one or more streams of small
 * steps ("make a Grid", "set Width to 5", "add it to Children") that are gone
 * through here with a stack of the objects being made.  The system's types and
 * properties have fixed numbers (xbfnames.bin, tools/mkxbfnames.py).
 *
 * The first stream is the page.  Others hold what Windows makes only when it
 * is needed: the values of a dictionary, a Style's setters, templates, visual
 * states.  Dictionaries and styles are made at once (a value that is asked for
 * before its turn is made then); a template is kept and made for each use.
 */
#include "wrtxaml.h"
#define WUX "Windows.UI.Xaml."
#define WUC "Windows.UI.Xaml.Controls."
#define PARSE ((HRESULT)0x802B000AL)

/* ---- the numbers of the system's types -------------------------------------------------- */
static const BYTE *g_nm; static DWORD g_nt, g_np;
static int names(void) { HRSRC r; HGLOBAL g; if (g_nm) return 1; r = FindResourceA(wrt_inst, "XBFNAMES", RT_RCDATA); g = r ? LoadResource(wrt_inst, r) : NULL; g_nm = g ? (const BYTE *)LockResource(g) : NULL; if (!g_nm || memcmp(g_nm, "XBFN", 4)) { g_nm = NULL; return 0; } g_nt = ((const DWORD *)g_nm)[1]; g_np = ((const DWORD *)g_nm)[2]; return 1; }
const char *xb_typename(int n) { return names() && (DWORD)n < g_nt ? (const char *)g_nm + ((const DWORD *)(g_nm + 12))[n] : ""; }
static const char *propname(int n, const char **owner) { const DWORD *p; *owner = ""; if (!names() || (DWORD)n >= g_np) return ""; p = (const DWORD *)(g_nm + 12 + 4 * g_nt) + 2 * n; *owner = xb_typename((int)p[1]); return (const char *)g_nm + p[0]; }

/* ---- a file ----------------------------------------------------------------------------------- */
typedef struct { const BYTE *b; DWORD n; const DWORD *str; DWORD nstr, nns, nty, npr, nsec, *sat; const DWORD *ns, *ty, *pr, *sec, *xns; DWORD nxns; DWORD base; int own; } XB;        /* sat: where each string begins; base: where the streams begin */
typedef struct PEND { struct PEND *next; void *dict; char key[120]; int sec; DWORD at; int busy; } PEND;     /* a resource that is not made yet */
typedef struct { void *o; int coll; } FR;
typedef struct RUN_ { XTC c; XB *x; FR s[64]; int d; void *v; void *root; void *conn; WO *names; PEND *pend; int skip; HRESULT hr; const char *cls; int steps; void *into, *page, *conn2, *bc[12]; int nbc; struct RUN_ *prev; } RUN;
#define U4(p) (*(const DWORD *)(p))
#define U2(p) (*(const WORD *)(p))
static int table(const BYTE *b, DWORD n, DWORD *at, int z, DWORD *cnt, const DWORD **t) { if (*at + 4 > n) return 0; *cnt = U4(b + *at); *at += 4; if (*cnt > 0x100000UL || *cnt * z > n - *at) return 0; *t = (const DWORD *)(b + *at); *at += *cnt * z; return 1; }
static XB *open_xb(const BYTE *b, DWORD n)
{
    XB *x; DWORD at, i, k; const DWORD *t; DWORD c;
    if (n < 140 || memcmp(b, "XBF", 4)) return NULL;
    if (U4(b + 12) != 2) { wrt_log("a compiled page of version %lu.%lu: only 2 is read", U4(b + 12), U4(b + 16)); return NULL; }
    if ((x = (XB *)wrt_alloc(sizeof *x)) == NULL) return NULL;
    x->b = b; x->n = n; at = 20 + 6 * 8 + 64; if (at + 4 > n) goto bad;
    x->nstr = U4(b + at); at += 4; if (x->nstr > 0x40000UL || (x->sat = (DWORD *)wrt_alloc((x->nstr + 1) * 4)) == NULL) goto bad;
    for (i = 0; i < x->nstr; i++) { if (at + 4 > n) goto bad; k = U4(b + at); if (k > n / 2 || at + 4 + k * 2 + 2 > n) goto bad; x->sat[i] = at; at += 4 + k * 2 + 2; }
    if (!table(b, n, &at, 8, &c, &t) || !table(b, n, &at, 8, &x->nns, &x->ns) || !table(b, n, &at, 12, &x->nty, &x->ty) || !table(b, n, &at, 12, &x->npr, &x->pr) || !table(b, n, &at, 4, &x->nxns, &x->xns) || !table(b, n, &at, 8, &x->nsec, &x->sec)) goto bad;
    x->base = at; if (!x->nsec) goto bad;
    for (i = 0; i < x->nsec; i++) if (x->sec[2 * i] > x->sec[2 * i + 1] || x->base + x->sec[2 * i + 1] > n) goto bad;
    return x;
bad: wrt_free(x->sat); wrt_free(x); return NULL;
}
static void close_xb(XB *x) { if (x->own) return; wrt_free(x->sat); wrt_free(x); }
static XB *g_kept[48]; static int g_nkept;                   /* the same page again (a dictionary several controls name): no second copy */
static void keep_xb(XB *x)                                   /* a template needs it as long as the program runs */
{ BYTE *c; DWORD off; if (x->own || (c = (BYTE *)wrt_alloc(x->n)) == NULL) return; memcpy(c, x->b, x->n); off = (DWORD)(c - x->b); x->ns = (const DWORD *)((DWORD)x->ns + off); x->ty = (const DWORD *)((DWORD)x->ty + off); x->pr = (const DWORD *)((DWORD)x->pr + off); x->sec = (const DWORD *)((DWORD)x->sec + off); x->xns = (const DWORD *)((DWORD)x->xns + off); x->b = c; x->own = 1; if (g_nkept < 48) g_kept[g_nkept++] = x; }
static HS str(XB *x, DWORD i) { return i < x->nstr ? hs_new((const WCHAR *)(x->b + x->sat[i] + 4), (int)U4(x->b + x->sat[i])) : NULL; }
static void stra(XB *x, DWORD i, char *b, int cb) { HS h = str(x, i); hs_to_a(h, b, cb); hs_del(h); }
static void tyname1(XB *x, DWORD id, char *b);
static void tyname(XB *x, DWORD id, char *b)                 /* the full name (260); a page can have a class of XAML's under the name of its assembly only (Windows.UI.Xaml.Pivot) */
{ const char *f, *p, *q; tyname1(x, id, b); if (!strncmp(b, WUX, 16) && !wm_class(b)) { for (p = q = b; *p; p++) if (*p == '.') q = p + 1; if ((f = xa_full(q)) != NULL) lstrcpyA(b, f); } }
static void tyname1(XB *x, DWORD id, char *b)
{
    const DWORD *t; char n[128]; b[0] = 0;
    if (id & 0x8000) { wrt_ncpy(b, xb_typename((int)(id & 0x7FFF)), 260); return; }
    if (id >= x->nty) return;
    t = x->ty + 3 * id; stra(x, t[2], n, sizeof n);
    if ((t[0] & 2) && t[1] < x->nxns) {                       /* a type the compiler did not know (from a newer Windows, or a library): the namespace is the page's ("using:...") */
        char q[200], *p; const char *f; stra(x, x->xns[t[1]], q, sizeof q); if ((p = strchr(q, '?')) != NULL) *p = 0;
        if (!strncmp(q, "using:", 6)) { wsprintfA(b, "%.120s.%.120s", q + 6, n); return; } if ((f = xa_full(n)) != NULL) { wrt_ncpy(b, f, 260); return; }
    }
    if (!(t[0] & 2) && t[1] < x->nns) { stra(x, x->ns[2 * t[1] + 1], b, 130); if (b[0]) lstrcatA(b, "."); } lstrcatA(b, n);
}
static void prname(XB *x, DWORD id, char *n, char *owner)
{
    n[0] = owner[0] = 0;
    if (id & 0x8000) { const char *o, *p = propname((int)(id & 0x7FFF), &o); wrt_ncpy(n, p, 128); wrt_ncpy(owner, o, 260); return; }
    if (id < x->npr) { stra(x, x->pr[3 * id + 2], n, 128); tyname(x, x->pr[3 * id + 1] & 0x7FFF, owner); }
}

/* ---- a stream ------------------------------------------------------------------------------------ */
typedef struct { const BYTE *p, *e; int bad; } CUR;
static int r1(CUR *c) { if (c->p >= c->e) { c->bad = 1; return 0; } return *c->p++; }
static DWORD r2(CUR *c) { DWORD v; if (c->e - c->p < 2) { c->bad = 1; return 0; } v = U2(c->p); c->p += 2; return v; }
static DWORD r4(CUR *c) { DWORD v; if (c->e - c->p < 4) { c->bad = 1; return 0; } v = U4(c->p); c->p += 4; return v; }
static DWORD r7(CUR *c) { DWORD v = 0; int s = 0, b; do { b = r1(c); v |= (DWORD)(b & 127) << s; s += 7; } while (b & 128 && s < 35 && !c->bad); return v; }
static HS rs(CUR *c) { DWORD n = r4(c); HS h; if (c->bad || (DWORD)(c->e - c->p) < n * 2 || n > 0x100000UL) { c->bad = 1; return NULL; } h = hs_new((const WCHAR *)c->p, (int)n); c->p += n * 2; return h; }
static void constant(XB *x, CUR *c, XV *v)                   /* v->v.s is the caller's to give back */
{
    int k = r1(c), i; memset(v, 0, sizeof *v);
    switch (k) {
    case 1: case 2: v->k = XK_BOOL; v->v.i = k == 2; return;
    case 3: v->k = XK_FLOAT; { DWORD d = r4(c); memcpy(&v->v.f, &d, 4); } return;
    case 4: v->k = XK_INT; v->v.i = (int)r4(c); return;
    case 5: v->k = XK_STR; v->v.s = str(x, r2(c)); return;
    case 6: v->k = XK_THICK; for (i = 0; i < 4; i++) { DWORD d = r4(c); memcpy(&v->v.q[i], &d, 4); } return;
    case 7: v->k = XK_GRID; v->v.q[0] = (float)(int)r4(c); { DWORD d = r4(c); memcpy(&v->v.q[1], &d, 4); } return;
    case 8: v->k = XK_COLOR; v->v.c = r4(c); return;
    case 9: v->k = XK_STR; v->v.s = rs(c); return;
    case 10: v->k = XK_STR; return;
    case 11: v->k = XK_ENUM; r2(c); v->v.i = (int)r4(c); return;
    default: c->bad = 1; return;
    }
}
static void vfree(XV *v) { if (v->k == XK_STR) hs_del(v->v.s); }

/* ---- objects ---------------------------------------------------------------------------------------- */
static void value(RUN *r, void *o) { if (r->v) RELEASE(r->v); r->v = o; }          /* takes the reference */
static void *top(RUN *r) { return r->d > 0 ? r->s[r->d - 1].o : NULL; }
static void push(RUN *r, void *o) { if (r->d >= 64) { r->hr = PARSE; if (o) RELEASE(o); return; } r->s[r->d].o = o; r->s[r->d++].coll = 0; }
static void pop(RUN *r) { if (r->d <= 0) { r->hr = PARSE; return; } value(r, r->s[--r->d].o); }
static XE *near_(RUN *r) { int i; XE *e; for (i = r->d - 1; i >= 0; i--) if ((e = xe_from(r->s[i].o)) != NULL) return e; return r->root ? xe_from(r->root) : r->c.tp ? xe_of(r->c.tp) : NULL; }         /* the element an object belongs to */
static void set(RUN *r, void *o, DWORD prop, const XV *v)
{
    char n[128], own[260]; HRESULT hr; WO *b; if (!o) { return; }
    prname(r->x, prop, n, own);
    if (v->k == XK_OBJ && v->v.u && (b = wo_inner(v->v.u)) != NULL && b->outer && wo_is(b, WUX "Markup.MarkupExtension")) {      /* a markup extension of the program's own: asked for the value */
        void *p = NULL, *r2 = NULL; XV x; hr = QI(v->v.u, wrt_iid(WUX "Markup.IMarkupExtensionOverrides"), &p); if (FAILED(hr) || !p) return; hr = ((HRESULT (WINAPI *)(void *, void **))VT(p)[6])(p, &r2); RELEASE(p); if (FAILED(hr)) { wrt_log("a markup extension answers %08lX", hr); return; }
        x.k = r2 ? XK_OBJ : XK_NULL; x.v.u = (IUnknown *)r2; set(r, o, prop, &x); if (r2) RELEASE(r2); return;
    }
    if (v->k == XK_OBJ && v->v.u && (b = wo_of(v->v.u)) != NULL && b->c) {
        const char *c = NM(b->c->name);
        if (!strcmp(c, WUX "Data.Binding") && wrt_prop(b, "*tb")) { char p[120]; hs_to_a(wrt_get_s(b, "*tbp"), p, sizeof p); xt_tbind(near_(r), o, own[0] ? own : NULL, n, p, r->c.tp); return; }
        if (!strcmp(c, WUX "Data.Binding") && strcmp(own, WUX "Setter")) { xt_bind(near_(r), o, own[0] ? own : NULL, n, b, r->c.tp); return; }              /* (a style's setter keeps the binding itself) */
        if (!strcmp(c, WUX "Data.RelativeSource") && strcmp(n, "RelativeSource")) return;
    }
    if (v->k == XK_STR && !strcmp(n, "Property") && (b = wo_of(o)) != NULL && wrt_prop(b, "*tb")) { wrt_put_s(b, "*tbp", v->v.s); return; }        /* a property of the program's own: only its name is in the page */
    hr = xa_set(o, own[0] ? own : NULL, n, v);
    if (FAILED(hr)) { char m[300]; WO *w = wo_inner(o); wsprintfA(m, "%.120s of %.120s: %08lX", n, w && w->c ? NM(w->c->name) : "(the program's own class)", hr); wrt_once("a page sets what is not there:", m); }
}
static void *lookup(RUN *r, const char *key)                 /* {StaticResource key}; a reference */
{
    int i; void *p = NULL; PEND *q; WO *o;
    for (i = r->d - 1; i >= 0 && !p; i--) if ((o = wo_inner(r->s[i].o)) != NULL && (p = xa_look(o, key)) == NULL)
        for (q = r->pend; q && !p; q = q->next) if (!q->busy && q->dict == r->s[i].o && !strcmp(q->key, key)) { extern void xb_pending(void *run, void *pend); xb_pending(r, q); if ((o = wo_inner(r->s[i].o)) != NULL) p = xa_look(o, key); break; }          /* the nearest dictionary first, also with what it has not made yet */
    if (p) return p;
    for (q = r->pend; q; q = q->next) if (!q->busy && !strcmp(q->key, key)) { extern void xb_pending(void *run, void *pend); xb_pending(r, q); for (i = r->d - 1; i >= 0 && !p; i--) if ((o = wo_inner(r->s[i].o)) != NULL) p = xa_look(o, key); if (!p && (o = wo_inner(q->dict)) != NULL) p = xa_look(o, key); if (p) return p; }
    if (r->page && (o = wo_inner(r->page)) != NULL && (p = xa_look(o, key)) != NULL) return p;          /* a template: what its page has, also before it is in the tree */
    return xa_resource(r->c.scope, key);
}
static void *newobj(const char *n)                           /* an element that is made later has something in its place that is not seen */
{ WO *q; void *u = NULL; if (strcmp(n, "DeferredElement") && strcmp(n, WUX "DeferredElement")) return xa_make(n); if ((q = wo_new(WUX "Controls.Canvas")) != NULL) { wrt_put_i(q, "*defer", 1); wrt_put_i(q, "Visibility", 1); wo_out(q, &u); } return u; }
static void *newin(RUN *r, const char *n) { void *o = newobj(n); WO *w; if (o && r->c.tp && strstr(n, "ContentPresenter") && (w = wo_inner(o)) != NULL) wrt_put_i(w, "*tp", (int)r->c.tp); return o; }          /* (xt_presenters: whose template it is in) */
static void literal(RUN *r, DWORD type, const XV *v)         /* <x:Double>5</x:Double>, <Color>Red</Color> */
{
    char n[260]; WT w; DWORD q[9]; int k; void *o = NULL; const MIF *i;
    static const struct { const char *n; char c; BYTE z; } S[] = { { "String", 's', 4 }, { "Double", 'd', 8 }, { "Int32", 'i', 4 }, { "Boolean", 'b', 1 }, { "Single", 'f', 4 }, { "UInt32", 'i', 4 }, { "Int64", 'l', 8 }, { "Object", 0, 0 } };
    tyname(r->x, type, n); memset(&w, 0, sizeof w);
    for (k = 0; k < 8; k++) if (!strcmp(n, S[k].n)) { w.code = S[k].c; w.size = S[k].z; break; }
    if (!w.code) for (k = 0; k < wm_nty; k++) if (!strcmp(NM(wm_ty[k].name), n)) { w.type = (WORD)k; w.code = wm_ty[k].kind == 2 ? 'e' : wm_ty[k].kind == 3 ? 'v' : 'o'; w.size = 4; if (w.code == 'v' && (i = wm_gen("Windows.Foundation.IReference`1", n)) != NULL) w.size = wm_argtype(i, 0).size; break; }
    if (w.code == 'o' && !strcmp(n, WUX "Media.SolidColorBrush")) for (k = 0; k < wm_nty; k++) if (!strcmp(NM(wm_ty[k].name), WUX "Media.Brush")) w.type = (WORD)k;
    if (w.code && SUCCEEDED(xa_convert(v, &w, q))) { xa_box(&w, q, &o); xa_leave(&w, q); }
    if (!o && !w.code && v->k == XK_STR) o = xa_from(n, v->v.s);
    if (!o && (o = xa_make(n)) != NULL && v->k == XK_STR) { XV t = *v; xa_set(o, NULL, "Text", &t); }
    if (!o) { wrt_once("a page has a value of a type that is not there:", n); }
    push(r, o);
}
static void run(RUN *r, int sec, DWORD at, int how);         /* how: 0 to the end, 1 one object, 2 one step */

/* what a Style holds: one setter after the other */
static void setter(RUN *r, void *style, void *s) { void *c = NULL; if (SUCCEEDED(xa_get(style, NULL, "Setters", &c)) && c) { xa_append(c, s); RELEASE(c); } }
static WO *setter_for(RUN *r, CUR *c, int named)
{
    char n[128], own[260]; WO *s = wo_new(WUX "Setter"), *d; DWORD id;
    if (named) { stra(r->x, r2(c), n, sizeof n); id = r2(c); tyname(r->x, id, own); } else prname(r->x, r2(c), n, own);
    if (!s) return NULL;
    d = xa_prop(own, n); if (d) wrt_put_o(s, "Property", wo_def(d)); return s;
}
/* objects of a stream that are only there on some versions of Windows: { place, conditions }; the places of those that are not there here go into no[] */
static int condition(XB *x, DWORD type, DWORD arg);
static int absent(RUN *r, CUR *c, DWORD *no, int max) { DWORD n = r7(c), m; int k = 0; while (n-- && !c->bad) { DWORD at = r7(c); int ok = 1; for (m = r7(c); m && !c->bad; m--) { DWORD t = r2(c), a = r2(c); if (!r->skip && !condition(r->x, t, a)) ok = 0; } if (!ok && k < max) no[k++] = at; } return k; }
static void style(RUN *r, CUR *c, int sec, int ext)
{
    DWORD n = r7(c), i; void *st = top(r); XV v; WO *s; void *p;
    for (i = 0; i < n && !c->bad; i++) {
        int k = (int)r7(c); DWORD at;                        /* flags: 10h the property has a number; 1, 2 {StaticResource}, {ThemeResource}; 4 a text, 8 any object, 20h a value, 40h all of it is in the other stream */
        k = k & 0x40 ? k & 0x50 : k & 0x3F;
        switch (k) {
        case 1: case 2: case 0x11: case 0x12: case 8: case 0x18:
            s = setter_for(r, c, !(k & 0x10)); at = r7(c); if (!s || r->skip) { wo_rel(s); break; } wo_ref(s); push(r, wo_def(s));
            if (k & 8) { run(r, sec, at, 1); if (r->v) wrt_put_o(s, "Value", r->v); } else run(r, sec, at, 2);
            pop(r); value(r, NULL); setter(r, st, wo_def(s)); wo_rel(s); break;
        case 0x20: case 0x30: case 4: case 0x14: s = setter_for(r, c, !(k & 0x10)); if (k & 4) { v.k = XK_STR; v.v.s = str(r->x, r2(c)); } else constant(r->x, c, &v); if (s && !r->skip) { p = NULL; { XV u = v; WT w; DWORD q[9]; int t; memset(&w, 0, sizeof w); for (t = 0; t < wm_nty; t++) if (!strcmp(NM(wm_ty[t].name), "Object")) { w.type = (WORD)t; break; } w.code = 'o'; w.size = 4; if (v.k == XK_THICK || v.k == XK_GRID) { const char *y = v.k == XK_THICK ? WUX "Thickness" : WUX "GridLength"; const MIF *mi = wm_gen("Windows.Foundation.IReference`1", y); if (mi) { w = wm_argtype(mi, 0); if (SUCCEEDED(xa_convert(&u, &w, q))) xa_box(&w, q, &p); } } else if (SUCCEEDED(xa_convert(&u, &w, q))) p = *(void **)q; } wrt_put_o(s, "Value", p); if (p) RELEASE(p); setter(r, st, wo_def(s)); } wo_rel(s); vfree(&v); break;
        case 0x40: case 0x50: if (!ext) { r2(c); if (k == 0x40) r2(c); } at = r7(c); if (!r->skip) { run(r, sec, at, 1); if (r->v) setter(r, st, r->v); value(r, NULL); } break;       /* a whole Setter */
        default: c->bad = 1; return;
        }
    }
    if (ext) absent(r, c, NULL, 0);
}
static void put_key(void *dict, const char *key, void *val)
{ WO *d = wo_inner(dict); HS h; void *b = NULL; if (!d || !val) return; h = hs_a(key); wrt_box_s(h, &b); hs_del(h); if (b) { wmap_put(d, &b, &val); RELEASE(b); } }
void xb_pending(void *rr, void *pp)
{
    RUN *r = (RUN *)rr; PEND *q = (PEND *)pp; void *keepv = r->v; r->v = NULL; q->busy = 1;
    ADDREF(q->dict); push(r, q->dict); run(r, q->sec, q->at, 1); if (r->v) put_key(q->dict, q->key, r->v); value(r, NULL); if (r->d > 0) { r->d--; RELEASE(q->dict); } r->v = keepv;
}
/* Most of what a dictionary has is never asked for (a theme has 2000 brushes and styles, for light, dark and high contrast): a value is
 * made when somebody wants it, as Windows does it.  The objects it lay in while the page was read are remembered without keeping them. */
typedef struct { DWORD h, at; int sec; WORD str; short next; BYTE state, style; } LZE;          /* state: 0 waits, 1 is being made, 2 done */
typedef struct { XB *x; WO *dict; int *quiet; LZE *e; int n, cap; short head[256]; void *ch[24]; int nch; void *page; } LAZY;
static RUN *g_run;                                          /* the pages that are being read (the thread of the window; the last one first) */
static DWORD hashw(const WCHAR *w, DWORD n, int style) { DWORD h = style ? 77 : 5381; while (n--) h = h * 33 + *w++; return h; }
static const WCHAR *strw(XB *x, DWORD i, DWORD *n) { if (i >= x->nstr) { *n = 0; return L""; } *n = U4(x->b + x->sat[i]); return (const WCHAR *)(x->b + x->sat[i] + 4); }
static void lz_add(LAZY *z, WORD st, int sec, DWORD at, int style)
{
    LZE *e; DWORD n; const WCHAR *w; if (z->n >= z->cap) { LZE *q = (LZE *)wrt_alloc((z->cap + 256) * sizeof *q); if (!q) return; if (z->n) memcpy(q, z->e, z->n * sizeof *q); wrt_free(z->e); z->e = q; z->cap += 256; } if (z->n >= 32000) return;
    e = &z->e[z->n]; w = strw(z->x, st, &n); e->h = hashw(w, n, style); e->at = at; e->sec = sec; e->str = st; e->style = (BYTE)style; e->state = 0; e->next = z->head[e->h & 255]; z->head[e->h & 255] = (short)z->n++;          /* (the last one of a name comes first) */
}
static LZE *lz_find(LAZY *z, const void *key)                /* key: a boxed text */
{
    HS s = NULL; const WCHAR *w, *q; UINT n; DWORD h, m; int i, st = 0; LZE *e = NULL; if (wrt_box_kind(*(void *const *)key) != PT_STRING || wrt_unbox(*(void *const *)key, PT_STRING, &s) <= 0) return NULL;
    w = hs_raw(s, &n); if (n > 7 && w[0] == '*' && !memcmp(w, L"*style:", 14)) { w += 7; n -= 7; st = 1; }
    h = hashw(w, n, st); for (i = z->head[h & 255]; i >= 0 && !e; i = z->e[i].next) if (z->e[i].h == h && z->e[i].style == st && (q = strw(z->x, z->e[i].str, &m)) != NULL && m == n && !memcmp(q, w, n * 2)) e = &z->e[i];
    hs_del(s); return e;
}
static void *com(WO *o) { void *p = o->outer ? (void *)o->outer : wo_def(o); if (p) ADDREF(p); return p; }
static void lz_make(LAZY *z, LZE *e)
{
    RUN r, *q = NULL; WO *w, *pg; int i, k; char b[130], key[160]; if (e->state) return; e->state = 1; memset(&r, 0, sizeof r); r.x = z->x; wo_ref(z->dict);
    if ((pg = wo_weak_get(z->page)) != NULL) { r.page = com(pg); for (q = g_run; q && (!q->root || wo_inner(q->root) != pg); q = q->prev) ; w = q ? q->names : wo_of(wrt_get_o(pg, "*names")); if (w) { r.names = w; wo_ref(w); }
        if (q) for (; r.nbc < q->nbc; r.nbc++) { r.bc[r.nbc] = q->bc[r.nbc]; ADDREF(r.bc[r.nbc]); }          /* (that page is just being read: what is bound in it is not kept anywhere else yet) */
        else if ((w = wo_of(wrt_get_o(pg, "*bcs"))) != NULL) { DWORD q; for (q = 0; q < wv_n(w) && r.nbc < 12; q++) if ((r.bc[r.nbc] = wv_at(w, q)) != NULL) { ADDREF(r.bc[r.nbc]); r.nbc++; } } QI(r.page, wrt_iid(WUX "Markup.IComponentConnector"), &r.conn); QI(r.page, wrt_iid(WUX "Markup.IComponentConnector2"), &r.conn2); }
    if (!r.names) r.names = wmap_new("String", "Object", 0);
    for (i = z->nch - 1; i >= 0; i--) if ((w = wo_weak_get(z->ch[i])) != NULL) { push(&r, com(w)); wo_rel(w); }
    push(&r, com(z->dict)); stra(z->x, e->str, b, 120); wsprintfA(key, e->style ? "*style:%s" : "%s", (LPSTR)b);
    run(&r, e->sec, e->at, 1); k = *z->quiet; *z->quiet = 1; if (r.v) put_key(r.s[r.d - 1].o, key, r.v); else wrt_log("a resource of a dictionary cannot be made: %s", key); *z->quiet = k; e->state = 2;
    value(&r, NULL); while (r.d > 0) pop(&r); value(&r, NULL); while (r.pend) { PEND *p = r.pend; r.pend = p->next; wrt_free(p); } wo_rel(r.names); if (r.conn) RELEASE(r.conn); if (r.conn2) RELEASE(r.conn2); if (q) for (i = q->nbc; i < r.nbc; i++) { q->bc[q->nbc++] = r.bc[i]; ADDREF(r.bc[i]); } while (r.nbc > 0) { r.nbc--; RELEASE(r.bc[r.nbc]); } if (r.page) RELEASE(r.page); if (pg) wo_rel(pg); wo_rel(z->dict);
}
void xb_lz_get(void *lz, const void *key) { LZE *e = lz_find((LAZY *)lz, key); if (e) lz_make((LAZY *)lz, e); }
void xb_lz_all(void *lz) { LAZY *z = (LAZY *)lz; int i, j; for (i = 0; i < z->n; i++) { LZE *e = &z->e[i]; if (e->state) continue; for (j = z->head[e->h & 255]; j > i; j = z->e[j].next) if (z->e[j].h == e->h && z->e[j].str == e->str && z->e[j].style == e->style) break; if (j > i) { e->state = 2; continue; } lz_make(z, e); } }
void xb_lz_drop(void *lz, const void *key) { LZE *e = lz_find((LAZY *)lz, key); if (e && !e->state) e->state = 2; }
void xb_lz_free(void *lz) { LAZY *z = (LAZY *)lz; int i; for (i = 0; i < z->nch; i++) wo_weak_end(z->ch[i]); wo_weak_end(z->page); wrt_free(z->e); wrt_free(z); }
static LAZY *lz_new(RUN *r, void *d)                         /* NULL: this one is made at once (a template's: what it needs is there only now) */
{
    LAZY *z; WO *o, *w; void **at; int i, *quiet; if (r->skip || !d || r->c.tp || r->c.scope || (o = wo_inner(d)) == NULL || (at = wmap_lazy(o, &quiet)) == NULL) return NULL;
    if (*at) { z = (LAZY *)*at; xb_lz_all(z); *at = NULL; xb_lz_free(z); } if ((z = (LAZY *)wrt_alloc(sizeof *z)) == NULL) return NULL; keep_xb(r->x); if (!r->x->own) { wrt_free(z); return NULL; }
    z->x = r->x; z->dict = o; z->quiet = quiet; for (i = 0; i < 256; i++) z->head[i] = -1; for (i = r->d - 2; i >= 0 && z->nch < 24; i--) if (r->s[i].o && (w = wo_inner(r->s[i].o)) != NULL && w != o) z->ch[z->nch++] = wo_weak(w);
    w = r->root ? wo_inner(r->root) : r->page ? wo_inner(r->page) : NULL; if (w) z->page = wo_weak(w); *at = z; return z;
}
static void dictionary(RUN *r, CUR *c, int sec, int ver)     /* ver: 1, 2, 3 */
{
    DWORD n = r7(c), i, m; PEND *p; void *d = top(r); char k[160]; LAZY *z = lz_new(r, d); WORD named[64]; int nn = 0;
    for (i = 0; i < n && !c->bad; i++) { char b[120]; DWORD at; WORD st = r2(c); at = r7(c); if (z) { lz_add(z, st, sec, at, 0); continue; } stra(r->x, st, b, sizeof b); if (!r->skip && d && (p = (PEND *)wrt_alloc(sizeof *p)) != NULL) { lstrcpyA(p->key, b); p->sec = sec; p->at = at; p->dict = d; p->next = r->pend; r->pend = p; } }
    m = r7(c); for (i = 0; i < m && !c->bad; i++) { WORD st = r2(c); if (nn < 64) named[nn++] = st; }          /* these have a name in the page too: they are made with it */
    m = r7(c); for (i = 0; i < m && !c->bad; i++) { char b[120]; DWORD at; WORD st = r2(c); at = r7(c); if (z) { lz_add(z, st, sec, at, 1); continue; } stra(r->x, st, b, sizeof b); if (!r->skip && d) { run(r, sec, at, 1); wsprintfA(k, "*style:%.120s", b); if (r->v) put_key(d, k, r->v); value(r, NULL); } }       /* styles for all of a type */
    if (ver == 3) {                                          /* keys with several values, one for each version of Windows */
        typedef struct { WORD st; DWORD at; } ONE; ONE *q = (ONE *)wrt_alloc(400 * sizeof *q); int nq = 0, w, no, half = 0; DWORD bad[100];
        for (w = 0; w < 2; w++) { half = w ? half : 0; for (m = r7(c); m && !c->bad; m--) { WORD st = r2(c); DWORD t, at; for (t = r7(c); t && !c->bad; t--) { at = r7(c); if (q && nq < 400) { q[nq].st = st; q[nq++].at = at; } } } if (!w) half = nq; }
        no = absent(r, c, bad, 100); for (w = 0; q && w < nq && !r->skip && d; w++) { int j; char b[120]; for (j = 0; j < no && bad[j] != q[w].at; j++) ; if (j < no) continue; if (z) { lz_add(z, q[w].st, sec, q[w].at, w >= half); continue; } stra(r->x, q[w].st, b, sizeof b); wsprintfA(k, w >= half ? "*style:%.120s" : "%.120s", (LPSTR)b); run(r, sec, q[w].at, 1); if (r->v) put_key(d, k, r->v); value(r, NULL); } wrt_free(q);
    } else { if (ver == 1) r7(c); m = r7(c); for (i = 0; i < m && !c->bad; i++) r2(c); }
    if (z) { int j; for (j = 0; j < nn; j++) for (i = 0; i < (DWORD)z->n; i++) if (z->e[i].str == named[j] && !z->e[i].style) lz_make(z, &z->e[i]); return; }
    for (;;) { for (p = r->pend; p && (p->busy || p->dict != d); p = p->next) ; if (!p) break; xb_pending(r, p); }
    { PEND **q; for (q = &r->pend; *q; ) if ((*q)->dict == d) { p = *q; *q = p->next; wrt_free(p); } else q = &(*q)->next; }
}
static void states(CUR *c)                                   /* visual states: only to get past them */
{
    DWORD n = r7(c), i, j, m; for (i = 0; i < n && !c->bad; i++) r7(c);
    n = r7(c); for (i = 0; i < n && !c->bad; i++) { r2(c); r7(c); r7(c); m = r7(c); for (j = 0; j < m && !c->bad; j++) r7(c); m = r7(c); for (j = 0; j < m && !c->bad; j++) { DWORD q = r7(c); while (q-- && !c->bad) r7(c); } m = r7(c); for (j = 0; j < m && !c->bad; j++) r7(c); m = r7(c); for (j = 0; j < m && !c->bad; j++) r7(c); r7(c); }
    n = r7(c); for (i = 0; i < n && !c->bad; i++) { r2(c); r7(c); r7(c); }
    n = r7(c); for (i = 0; i < n && !c->bad; i++) { r2(c); r2(c); r7(c); }
    r7(c); n = r7(c); for (i = 0; i < n && !c->bad; i++) { r7(c); r7(c); r7(c); }
    n = r7(c); for (i = 0; i < n && !c->bad; i++) r7(c);
    r7(c); n = r7(c); for (i = 0; i < n && !c->bad; i++) r2(c);
}
static void runtime_data(RUN *r, CUR *c)
{
    int sec = (int)r7(c), t; DWORD n = r7(c), m = r7(c), i;
    for (i = 0; i < n + m && !c->bad; i++) r2(c);
    t = (int)r7(c); if (c->bad || sec < 0 || (DWORD)sec >= r->x->nsec) { c->bad = 1; return; }
    switch (t) {
    case 2: case 8: style(r, c, sec, 0); return;
    case 11: style(r, c, sec, 1); return;
    case 7: dictionary(r, c, sec, 0); return; case 371: dictionary(r, c, sec, 1); return; case 10: dictionary(r, c, sec, 3); return;
    case 1: case 3: case 4: case 5: case 420: states(c); if (!r->skip && !c->bad) { int d = r->d; r->into = d > 1 ? r->s[d - 2].o : top(r); run(r, sec, 0, 0); r->into = NULL; while (r->d > d) { void *o = r->s[--r->d].o; if (o) RELEASE(o); } } return;          /* (they stand once more in that part, as ordinary steps) */
    case 6: case 9: case 745: case 746: { char b[120]; XV v; int now = 0; stra(r->x, r2(c), b, sizeof b); if (t != 746 && t != 745) { n = r7(c); for (i = 0; i < n && !c->bad; i++) { r2(c); constant(r->x, c, &v); vfree(&v); } } if (t == 9) now = r7(c) == 2; if (!r->skip) { WO *q = r->d > 0 ? wo_of(top(r)) : NULL; if (q && wrt_prop(q, "*defer")) { HS h = hs_a(b); keep_xb(r->x); wrt_put_s(q, "*dname", h); hs_del(h); wrt_put_i(q, "*dxb", (int)r->x); wrt_put_i(q, "*dsec", sec); wrt_put_i(q, "*page", (int)(r->root ? r->root : r->page)); wrt_put_i(q, "*dtp", (int)r->c.tp);
            if (now) {                                       /* x:Load="True": made at once, in the place of what stood for it */
                static const char *const L[] = { "*dxb", "*dsec", "*page", "*dtp" }; void *keep = r->v; WO *w; int k; r->v = NULL; run(r, sec, 0, 1);
                if (r->v && (w = wo_inner(r->v)) != NULL && r->d > 0) { wrt_put_s(w, "*dname", wrt_get_s(q, "*dname")); for (k = 0; k < 4; k++) wrt_put_i(w, L[k], wrt_get_i(q, L[k], 0)); if (r->s[r->d - 1].o) RELEASE(r->s[r->d - 1].o); r->s[r->d - 1].o = r->v; r->v = NULL; } value(r, keep);
            } } else wrt_once("an element that is to be made later (x:Load) is not made:", b); } return; }
    default: wrt_log("a compiled page has data of kind %d", t); c->bad = 1;
    }
}
static void uid(RUN *r, HS id)                               /* x:Uid: "Name.Text", "Name.[using:Windows.UI.Xaml.Controls]ToolTipService.ToolTip" ... in the resources */
{
    char b[200], k[460], q[220], own[200]; const char *ow; char *p, *d; int pack = 0, n = 0; DWORD at = 0; HS t; XV v; HRESULT hr;
    hs_to_a(id, k, sizeof k); wrt_ncpy(q, k, sizeof q); if (k[0] == '/') wsprintfA(k, "ms-resource:%.180s", q); wrt_ncpy(b, k, sizeof b);
    while (wrt_resource_under(b, &pack, &at, q, sizeof q) && n++ < 100) {
        wsprintfA(k, "%.190s/%.215s", b, q); if ((t = wrt_resource_quiet(k)) == NULL) continue;
        ow = NULL; p = q; if (*p == '[' && (d = strchr(p, ']')) != NULL) { *d++ = 0; if (!strncmp(p, "[using:", 7) && (p = strchr(d, '/')) != NULL) { *p++ = 0; wsprintfA(own, "%.90s.%.90s", q + 7, d); ow = own; } else p = d; }
        else if ((d = strrchr(p, '/')) != NULL) { *d = 0; ow = xa_full(p); p = d + 1; }
        v.k = XK_STR; v.v.s = t; hr = xa_set(top(r), ow, p, &v); hs_del(t); if (FAILED(hr) && wrt_tracing) { char m[300]; wsprintfA(m, "%.200s: %08lX", k, hr); wrt_once("resources of an element that it does not take:", m); }
    }
}
static int condition(XB *x, DWORD type, DWORD arg)            /* contract7Present:... : 1 it is so here */
{
    char t[260], a[200], *p; int no; tyname(x, type, t); stra(x, arg, a, sizeof a); no = strstr(t, "Not") != NULL; p = strchr(a, ',');
    if (strstr(t, "ContractPresent") || strstr(t, "ContractNotPresent")) { int v = 0; if (p) for (p++; *p; p++) if (*p >= '0' && *p <= '9') v = v * 10 + *p - '0'; else if (*p == ',') break; return (strstr(a, "UniversalApiContract") && v <= wrt_contract()) != no; }
    if (strstr(t, "TypePresent") || strstr(t, "TypeNotPresent")) { const MCL *k = wm_class(a); return (k != NULL && (k->flags >> 8) <= wrt_contract()) != no; }
    wrt_once("a condition in a page that is not known (taken as not so):", t); return 0;
}
static void name(RUN *r, HS n)
{
    void *o = top(r); WO *w; XV v; char b[120]; if (!o || !n) return;
    v.k = XK_STR; v.v.s = n; if ((w = wo_inner(o)) != NULL && xe_of(w)) xa_set(o, NULL, "Name", &v); else if (w) wrt_put_s(w, "Name", n);
    hs_to_a(n, b, sizeof b); if (o != r->root && r->names) wmap_put(r->names, &n, &o); if (o == r->root && w) wrt_put_s(w, "*rname", n);
}
static void joined(RUN *r, int id, void *o)               /* the page hears of an element with events or {x:Bind}; its bindings (GetBindingConnector) hear of all that follow */
{
    HRESULT hr = S_OK; void *b = NULL; int i;
    if (wrt_tracing) { WO *w = wo_inner(o); wrt_log("Connect %d: %s%s%s", id, w && w->c ? NM(w->c->name) : "?", r->conn ? "" : ", no connector", r->root ? "" : ", no root"); }
    if (r->conn) hr = ((HRESULT (WINAPI *)(void *, int, void *))VT(r->conn)[6])(r->conn, id, o); if (FAILED(hr)) wrt_log("IComponentConnector.Connect(%d): %08lX", id, hr);
    if (r->conn2) { hr = ((HRESULT (WINAPI *)(void *, int, void *, void **))VT(r->conn2)[6])(r->conn2, id, o, &b); if (FAILED(hr)) wrt_log("IComponentConnector2.GetBindingConnector(%d): %08lX", id, hr); else if (b) { if (r->nbc < 12) r->bc[r->nbc++] = b; else RELEASE(b); } }
    for (i = 0; i < r->nbc; i++) { hr = ((HRESULT (WINAPI *)(void *, int, void *))VT(r->bc[i])[6])(r->bc[i], id, o); if (FAILED(hr)) wrt_log("bindings of a page: Connect(%d): %08lX", id, hr); }
}
static void run(RUN *r, int sec, DWORD at, int how)
{
    XB *x = r->x; CUR c; int d0 = r->d, deep = 0, k; XV v; DWORD id, id2; char n[260], own[260]; void *p; XV w;
    c.p = x->b + x->base + x->sec[2 * sec] + at; c.e = x->b + x->base + x->sec[2 * sec + 1]; c.bad = 0; if (c.p > c.e) { r->hr = PARSE; return; }
    if (++deep, ++r->steps > 200000) { r->hr = PARSE; return; }
    while (c.p < c.e && !c.bad && SUCCEEDED(r->hr)) {
        const BYTE *was = c.p; k = r1(&c); w.k = XK_OBJ;
        switch (k) {
        case 1: if (!r->skip) { if (r->into) { ADDREF(r->into); push(r, r->into); r->into = NULL; } else push(r, NULL); } break;
        case 2: if (!r->skip) pop(r); break;
        case 3: case 18: r2(&c); hs_del(rs(&c)); if (k == 18 && !r->skip) push(r, NULL); break;
        case 4: constant(x, &c, &v); if (!r->skip) { WT t; DWORD q[9]; int i; memset(&t, 0, sizeof t); t.code = 'o'; t.size = 4; for (i = 0; i < wm_nty; i++) if (!strcmp(NM(wm_ty[i].name), "Object")) t.type = (WORD)i; if (SUCCEEDED(xa_convert(&v, &t, q))) value(r, *(void **)q); } vfree(&v); break;
        case 7: case 32: id = r2(&c); if (r->skip) break; w.v.u = (IUnknown *)r->v; if (k == 32 && w.v.u && wo_of(w.v.u) && wo_of(w.v.u)->c && !strcmp(NM(wo_of(w.v.u)->c->name), WUX "Markup.NullExtension")) w.v.u = NULL; set(r, top(r), id, &w); break;
        case 8: if (!r->skip && top(r) && r->v) { HRESULT hr = xa_append(top(r), r->v); if (FAILED(hr)) { WO *q = wo_inner(top(r)); wsprintfA(n, "%.200s: %08lX", q && q->c ? NM(q->c->name) : "", hr); wrt_once("a page adds something to what cannot take it:", n); } } break;
        case 9: if (!r->skip && r->v) { WO *q = wo_inner(r->v); struct { HS name; int kind; } y; if (q && wrt_get(q, "TargetType", &y, 8)) { hs_to_a(y.name, own, 200); wsprintfA(n, "*style:%.200s", own); put_key(top(r), n, r->v); } } break;
        case 10: constant(x, &c, &v); if (!r->skip && v.k == XK_STR) { hs_to_a(v.v.s, n, sizeof n); put_key(top(r), n, r->v); } vfree(&v); break;
        case 11: hs_del(rs(&c)); break;                      /* x:Class: the object is there already */
        case 12: constant(x, &c, &v); if (!r->skip && top(r)) joined(r, v.v.i, top(r)); break;
        case 13: constant(x, &c, &v); if (!r->skip && v.k == XK_STR) name(r, v.v.s); vfree(&v); break;
        case 14: constant(x, &c, &v); if (!r->skip && v.k == XK_STR && top(r)) uid(r, v.v.s); vfree(&v); break;
        case 15: runtime_data(r, &c); break;
        case 17: { int s2; DWORD a, b; WO *t = wo_inner(top(r)); id = r2(&c); s2 = (int)r7(&c); a = r7(&c); b = r7(&c); for (a += b; a && !c.bad; a--) r2(&c); if (!r->skip && t && s2 >= 0 && (DWORD)s2 < x->nsec) { keep_xb(x); wrt_put_i(t, "*xb", (int)x); wrt_put_i(t, "*sec", s2); wrt_put_i(t, "*page", (int)(r->root ? r->root : r->page)); } break; }
        case 19: id = r2(&c); if (r->skip) break; prname(x, id, n, own); p = NULL; if (top(r) && (FAILED(xa_get(top(r), own[0] ? own : NULL, n, &p)) || !p)) { char m[300]; wsprintfA(m, "%.120s (%.120s)", n, own); wrt_once("a page fills what is not there:", m); } push(r, p); break;
        case 20: tyname(x, r2(&c), n); if (r->skip) break; if (!strcmp(n, WUX "TemplateBinding") || !strcmp(n, "TemplateBinding")) { WO *q = wo_new(WUX "Data.Binding"); void *u = NULL; if (q) { wrt_put_i(q, "*tb", 1); wo_out(q, &u); } push(r, u); break; } if (!strcmp(n, "NullExtension") || !strcmp(n, "x:Null") || !strcmp(n, WUX "NullExtension")) { push(r, NULL); break; } push(r, newin(r, n)); break;            /* (<TemplateBinding Property="X"/>: written out, no class of the metadata) */
        case 21: case 22: id = r2(&c); constant(x, &c, &v); if (!r->skip) literal(r, id, &v); vfree(&v); break;
        case 23: tyname(x, r2(&c), n); if (r->skip || r->d <= 0) break; if (!r->s[r->d - 1].o) { if (r->root && !r->cls) { r->cls = "x"; ADDREF(r->root); r->s[r->d - 1].o = r->root; } else r->s[r->d - 1].o = newin(r, n); } break;
        case 24: case 25: id = r2(&c); constant(x, &c, &v); if (!r->skip && r->d > 0) { literal(r, id, &v); if (r->d > 1) { r->d--; if (r->s[r->d - 1].o) RELEASE(r->s[r->d - 1].o); r->s[r->d - 1].o = r->s[r->d].o; } } vfree(&v); break;
        case 26: case 27: id = r2(&c); constant(x, &c, &v); if (!r->skip) set(r, top(r), id, &v); vfree(&v); break;
        case 28: id = r2(&c); id2 = r2(&c); if (r->skip) break; prname(x, id2, n, own); { WO *b = top(r) ? wo_of(top(r)) : NULL; if (b && wrt_prop(b, "*tb")) { HS h; if (own[0] && r->c.tp && wm_class(own) && !wo_is(r->c.tp, own)) { char q[300]; wsprintfA(q, "(%.120s.%.120s)", own, n); h = hs_a(q); } else h = hs_a(n); wrt_put_s(b, "*tbp", h); hs_del(h); break; } } { WO *q = xa_prop(own, n); if (q) { w.v.u = (IUnknown *)wo_def(q); set(r, top(r), id, &w); } } break;
        case 29: id = r2(&c); tyname(x, r2(&c), n); if (r->skip) break; w.k = XK_STR; w.v.s = hs_a(n); set(r, top(r), id, &w); hs_del(w.v.s); break;
        case 30: case 36: id = r2(&c); constant(x, &c, &v); if (!r->skip && v.k == XK_STR) { hs_to_a(v.v.s, n, sizeof n); if ((w.v.u = (IUnknown *)lookup(r, n)) != NULL) { set(r, top(r), id, &w); RELEASE(w.v.u); if (k == 36) { char n2[128]; prname(x, id, n2, own); if (!strcmp(n2, "Color")) xa_theme_key(top(r), n); } } } vfree(&v); break;
        case 31: id = r2(&c); id2 = r2(&c); if (r->skip || !top(r)) break; { char n2[128], own2[260]; prname(x, id, n, own); prname(x, id2, n2, own2); if (own2[0] && r->c.tp && wm_class(own2) && !wo_is(r->c.tp, own2)) { char q[128]; wsprintfA(q, "(%.70s.%.50s)", own2, n2); lstrcpyA(n2, q); } xt_tbind(near_(r), top(r), own[0] ? own : NULL, n, n2, r->c.tp); } break;
        case 33: case 40: if (r->skip) break; if (k == 40 || r->d > 0) { void *t = top(r); WO *q = wo_inner(t); if (q && q->c && !strcmp(NM(q->c->name), WUX "Markup.StaticResource")) { } pop(r); } if (how == 1 && r->d == d0) return; if (r->d < d0) return; break;
        case 34: case 35: constant(x, &c, &v); if (!r->skip && v.k == XK_STR) { hs_to_a(v.v.s, n, sizeof n); push(r, lookup(r, n)); pop(r); } vfree(&v); if (how == 1 && r->d == d0) return; break;
        case 38: id = r2(&c); id2 = r2(&c); if (r->skip) r->skip++; else if (!condition(x, id, id2)) r->skip = 1; break;
        case 39: if (r->skip) r->skip--; break;
        default: wrt_log("a compiled page has a step %d at %lX that is not known", k, (DWORD)(was - x->b)); r->hr = PARSE; break;
        }
        if (how == 2) return;
        if (how == 1 && r->d == d0 && (k == 2 || k == 33 || k == 40 || k == 34 || k == 35)) return;
    }
    if (c.bad) { wrt_log("a compiled page is damaged (part %d)", sec); r->hr = PARSE; }
}
static WO *g_into;                                           /* names go into this map instead of a new one (an element made later) */
static HRESULT go(XB *x, int sec, void *root, const XTC *tc, void *page, WO **names, void **out)
{
    RUN r; WO *w; memset(&r, 0, sizeof r); r.x = x; r.root = root; if (tc) r.c = *tc; r.page = page;
    if (g_into) { r.names = g_into; wo_ref(g_into); g_into = NULL; } else r.names = wmap_new("String", "Object", 0);
    if (!root && page && (w = wo_inner(page)) != NULL && (w = wo_of(wrt_get_o(w, "*bcs"))) != NULL) { DWORD i; for (i = 0; i < wv_n(w) && r.nbc < 12; i++) if ((r.bc[r.nbc] = wv_at(w, i)) != NULL) { ADDREF(r.bc[r.nbc]); r.nbc++; } }          /* (the page's bindings hear of what is made later too) */
    if (root || page) { QI(root ? root : page, wrt_iid(WUX "Markup.IComponentConnector"), &r.conn); QI(root ? root : page, wrt_iid(WUX "Markup.IComponentConnector2"), &r.conn2); }
    if (root) { if ((w = wo_inner(root)) != NULL && r.names) wrt_put_o(w, "*names", wo_def(r.names)); }
    r.prev = g_run; g_run = &r; run(&r, sec, 0, 0); g_run = r.prev;
    while (r.d > 0) pop(&r);
    while (r.pend) { PEND *p = r.pend; r.pend = p->next; wrt_free(p); }
    if (!root && r.v && r.names && (w = wo_inner(r.v)) != NULL && !wrt_prop(w, "*names")) wrt_put_o(w, "*names", wo_def(r.names));
    if (out) { *out = r.v; r.v = NULL; } value(&r, NULL);
    if (names) *names = r.names; else wo_rel(r.names); if (r.conn) RELEASE(r.conn); if (r.conn2) RELEASE(r.conn2); if (root && r.nbc && (w = wo_inner(root)) != NULL) { WO *l = wv_new("Object"); int i; for (i = 0; l && i < r.nbc; i++) wv_add(l, &r.bc[i]); wrt_put_own(w, "*bcs", l); } while (r.nbc > 0) { r.nbc--; RELEASE(r.bc[r.nbc]); }
    return r.hr;
}
HRESULT xb_load(const BYTE *b, DWORD n, void *root, void **out)
{
    XB *x; HRESULT hr; int i; if (out) *out = NULL;
    for (i = 0; i < g_nkept; i++) if (g_kept[i]->n == n && !memcmp(g_kept[i]->b, b, n)) { if (!names()) break; if (wrt_tracing) wrt_log("a compiled page that is known: %lu bytes", n); return go(g_kept[i], 0, root, NULL, NULL, NULL, out); }
    if (!names() || (x = open_xb(b, n)) == NULL) { wrt_log("this is no compiled page (%lu bytes)", n); return PARSE; }
    if (wrt_tracing) wrt_log("a compiled page: %lu bytes, %lu parts", n, x->nsec);
    hr = go(x, 0, root, NULL, NULL, NULL, out); close_xb(x);
    return hr;
}
HRESULT xb_template(WO *t, const XTC *c, WO **names, void **out)
{
    XB *x = (XB *)wrt_get_i(t, "*xb", 0); if (names) *names = NULL; *out = NULL; if (!x && wrt_prop(t, "*xt")) return xr_template(t, c, names, out);
    return x ? go(x, wrt_get_i(t, "*sec", 0), NULL, c, (void *)wrt_get_i(t, "*page", 0), names, out) : E_FAIL;
}

/* x:Load, x:DeferLoadStrategy: an empty Canvas stands where the element will be, until somebody asks for its name */
static XE *waits(XE *e, HS n, XE **own)                     /* own: in whom it is (what is in a closed Popup is not hung in the tree) */
{
    static const char *const K[] = { "Child", "Content", "Pane" }; XE *k, *r; HS q; int i; if (wrt_prop(e->o, "*defer") && (q = wrt_get_s(e->o, "*dname")) != NULL && hs_same(q, n)) return e;
    for (k = e->kid; k; k = k->next) { if (!*own || (*own)->kid != k) *own = e; if (wrt_prop(k->o, "*names")) continue; if ((r = waits(k, n, own)) != NULL) { if (r == k) *own = e; return r; } }
    for (i = 0; i < 3; i++) if ((k = xe_from(wrt_get_o(e->o, K[i]))) != NULL && !k->up && k != e && !wrt_prop(k->o, "*names") && (r = waits(k, n, own)) != NULL) { if (r == k) *own = e; return r; } return NULL;
}
static const char *const XL[] = { "*dxb", "*dsec", "*page", "*dtp" };
WO *xb_deferred(XE *from, HS name)                           /* made and put in its place; no reference; NULL: there is none of that name below */
{
    XE *up = NULL, *p = from && name ? waits(from, name, &up) : NULL, *q; WO *o, *v, *tp, *m = NULL, *r = NULL; void *u = NULL; XTC c; DWORD i; HRESULT hr; XV x; static const char *const K[] = { "Content", "Child", "Pane" }; if (!p && from && name && from->tpl && from->kid && wrt_prop(from->kid->o, "*names")) { up = from; p = waits(from->kid, name, &up); }         /* (what a control's template holds has names of its own, and the control asks for them) */
    if (!p || (p->up ? (up = p->up) : up) == NULL) return NULL;
    o = p->o; wo_ref(o); tp = (WO *)wrt_get_i(o, "*dtp", 0); c.tp = tp; c.scope = up->o; if (tp) m = wo_of(wrt_get_o(tp, "*tnames")); for (q = up; q && !m; q = q->up) m = wo_of(wrt_get_o(q->o, "*names")); g_into = m; wrt_put_s(o, "*dname", NULL);
    hr = go((XB *)wrt_get_i(o, "*dxb", 0), wrt_get_i(o, "*dsec", 0), NULL, &c, (void *)wrt_get_i(o, "*page", 0), NULL, &u); g_into = NULL;
    if (SUCCEEDED(hr) && u && (r = wo_inner(u)) != NULL) { for (i = 0; i < 4; i++) wrt_put_i(r, XL[i], wrt_get_i(o, XL[i], 0)); wrt_put_s(r, "*dnm", name); }        /* (it may go again: xb_unload) */
    if (FAILED(hr) || !u) { wrt_log("an element that was to be made later cannot be made: %08lX", hr); wo_rel(o); return NULL; }
    r = wo_inner(u); if ((v = wo_of(wrt_get_o(up->o, "Children"))) != NULL && wv_of(v)) for (i = 0; i < wv_n(v); i++) if (wo_inner(wv_at(v, i)) == o) { void **b = (void **)wv_of(v)->b + i; void *old = *b; p->up = NULL; *b = xe_from(u) ? xe_me(xe_from(u)) : u; ADDREF(*b); RELEASE(old); break; }
    for (i = 0; i < 3; i++) if (wo_inner(wrt_get_o(up->o, K[i])) == o) { p->up = NULL; x.k = XK_OBJ; x.v.u = (IUnknown *)u; xa_set(xe_me(up), NULL, K[i], &x); }
    xe_kids(up); xe_dirty(up); if (tp && (q = xe_of(tp)) != NULL && xe_from(u)) xt_presenters(xe_from(u), tp); RELEASE(u); wo_rel(o); return r;
}
HRESULT xb_unload(void *obj)                                 /* XamlMarkupHelper.UnloadObject (x:Load is false again): the empty Canvas comes back in its place */
{
    static const char *const K[] = { "Content", "Child", "Pane" }; XE *e = xe_from(obj), *up, *q; WO *o, *ph, *v, *m = NULL, *tp, *a; HS n; DWORD i; XV x; void *pu = NULL, *me; if (!e || !wrt_get_i(e->o, "*dxb", 0)) return E_INVALIDARG; if ((up = e->up) == NULL) return S_OK;
    o = e->o; if ((ph = wo_new(WUX "Controls.Canvas")) == NULL) return E_OUTOFMEMORY; wrt_put_i(ph, "*defer", 1); wrt_put_i(ph, "Visibility", 1); for (i = 0; i < 4; i++) wrt_put_i(ph, XL[i], wrt_get_i(o, XL[i], 0)); n = hs_dup(wrt_get_s(o, "*dnm")); wrt_put_s(ph, "*dname", n); wo_out(ph, &pu);
    me = xe_me(e); ADDREF(me); tp = (WO *)wrt_get_i(o, "*dtp", 0); if (tp) m = wo_of(wrt_get_o(tp, "*tnames")); for (q = up; q && !m; q = q->up) m = wo_of(wrt_get_o(q->o, "*names")); if (m && n) wmap_del(m, &n); hs_del(n);
    if ((v = wo_of(wrt_get_o(up->o, "Children"))) != NULL && wv_of(v)) for (i = 0; i < wv_n(v); i++) if (wo_inner(wv_at(v, i)) == o) { void **b = (void **)wv_of(v)->b + i; void *old = *b; e->up = NULL; *b = pu; ADDREF(pu); RELEASE(old); break; }
    for (i = 0; i < 3; i++) if (wo_inner(wrt_get_o(up->o, K[i])) == o) { e->up = NULL; x.k = XK_OBJ; x.v.u = (IUnknown *)pu; xa_set(xe_me(up), NULL, K[i], &x); }
    xe_kids(up); xe_dirty(up); if (wrt_has(o, "Unloaded") && (a = wo_new(WUX "RoutedEventArgs")) != NULL) { wrt_fire(o, "Unloaded", me, wo_def(a)); wo_rel(a); } RELEASE(pu); RELEASE(me); return S_OK;
}
