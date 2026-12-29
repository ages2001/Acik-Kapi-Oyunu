/*
 * wrtxtpl.c - RetroExtender's Windows Runtime: XAML - templates, visual states, bindings
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * A control with a ControlTemplate is what the template says: its tree is made
 * once more for each control and becomes the control's only child.  Values the
 * template takes from the control ({TemplateBinding}) and {Binding} are the
 * same thing here, a BD: where a value comes from, step by step, where it goes
 * and who has to be listened to on the way.  Bindings to the DataContext are
 * done before each layout (xt_sync), when it is another one than last time.
 *
 * A visual state sets properties, at once: animations go to their last value.
 * What was there before is kept and comes back when the state is left.
 */
#include "wrtxaml.h"
#define WUX "Windows.UI.Xaml."
#define WUC "Windows.UI.Xaml.Controls."
#define UNSET ((void *)1)
#define OBJ(w) ((w)->outer ? (void *)(w)->outer : wo_def(w))

/* ---- paths: "A.B[2].C", "(Grid.Row)", "(Border.Background).(SolidColorBrush.Color)" ------------------------- */
typedef struct { char *own, *prop; int index; } SEG;         /* index: -1 none, else prop is NULL */
typedef struct { int n; SEG s[8]; char *text; } PATH;
const char *xa_full(const char *c)                       /* the full name of a class of XAML's that a path names shortly */
{
    static const char *const P[] = { WUC, WUX "Controls.Primitives.", WUX, WUX "Media.", WUX "Shapes.", WUX "Documents.", WUX "Media.Animation.", WUX "Automation." }; char b[260]; int i; const MCL *k; const char *p;
    if (strchr(c, '.')) return c; if ((p = strchr(c, ':')) != NULL) c = p + 1;
    for (i = 0; i < 8; i++) { wsprintfA(b, "%s%.100s", P[i], c); if ((k = wm_class(b)) != NULL) return NM(k->name); }
    return NULL;
}
static void path_free(PATH *p) { wrt_free(p->text); p->text = NULL; p->n = 0; }
static void path_of(PATH *p, const char *t)
{
    char *s; SEG *q; memset(p, 0, sizeof *p); if ((p->text = (char *)wrt_alloc(lstrlenA(t) + 1)) == NULL) return; lstrcpyA(p->text, t); s = p->text;
    while (*s && p->n < 8) {
        while (*s == ' ' || *s == '.') s++;
        if (!*s) break;
        q = &p->s[p->n++]; q->own = q->prop = NULL; q->index = -1;
        if (*s == '(') { char *d = NULL; q->prop = ++s; while (*s && *s != ')') { if (*s == '.') d = s; s++; } if (*s) *s++ = 0; if (d) { *d = 0; q->own = q->prop; q->prop = d + 1; } }
        else if (*s == '[') { q->index = 0; for (*s++ = 0; *s && *s != ']'; s++) if (*s >= '0' && *s <= '9') q->index = q->index * 10 + *s - '0'; if (*s) s++; }
        else { q->prop = s; while (*s && *s != '.' && *s != '[') s++; if (*s == '.') *s++ = 0; }         /* (a [ ends the name in the next round) */
    }
}
static HRESULT item_at(void *o, int i, void **out)
{
    static const char *const V[] = { "Windows.Foundation.Collections.IVector`1", "Windows.Foundation.Collections.IVectorView`1", "Windows.Foundation.Collections.IObservableVector`1" }; static const char *const T[] = { "Object", "String" }; int a, b; void *p; const MIF *m; HRESULT hr = E_FAIL; *out = NULL;
    for (a = 0; a < 2; a++) for (b = 0; b < 2; b++) if ((m = wm_gen(V[a], T[b])) != NULL && SUCCEEDED(QI(o, &m->iid, &p)) && p) {
        if (b) { HS s = NULL; hr = ((HRESULT (WINAPI *)(void *, int, HS *))VT(p)[6])(p, i, &s); if (SUCCEEDED(hr)) hr = wrt_box_s(s, out); hs_del(s); } else hr = ((HRESULT (WINAPI *)(void *, int, void **))VT(p)[6])(p, i, out);
        RELEASE(p); return hr;
    }
    if (SUCCEEDED(QI(o, wrt_iid(WUX "Interop.IBindableVector"), &p)) && p) { hr = ((HRESULT (WINAPI *)(void *, int, void **))VT(p)[6])(p, i, out); RELEASE(p); }
    return hr;
}
static HRESULT seg_get(void *o, const SEG *s, void **out) { *out = NULL; if (s->index >= 0) return item_at(o, s->index, out); if (s->own) return xa_get(o, xa_full(s->own), s->prop, out); return xa_member(o, s->prop, 0, out); }

/* ---- names --------------------------------------------------------------------------------------------------- */
static WO *in_map(WO *o, const char *map, HS h) { WO *m = wo_of(wrt_get_o(o, map)); void **p = m ? (void **)wmap_find(m, &h) : NULL; return p ? wo_inner(*p) : NULL; }
WO *xt_named(XE *e, const char *name) { HS h = hs_a(name); WO *r = NULL; for (; e && !r; e = e->up) if ((r = in_map(e->o, "*names", h)) == NULL && wrt_prop(e->o, "*rname") && hs_same(wrt_get_s(e->o, "*rname"), h)) r = e->o; hs_del(h); return r; }          /* (the page itself has a name in its own scope, and often another one outside) */
static WO *below(XE *e, HS h) { XE *k; WO *r = in_map(e->o, "*names", h); for (k = e->kid; k && !r; k = k->next) r = below(k, h); return r; }

/* ---- bindings ------------------------------------------------------------------------------------------------------ */
typedef struct { void *o; WO *w; const char *key; LONGLONG tok; } SUB;          /* o: an INotifyPropertyChanged, or w: an object of ours */
typedef struct BD {
    void *const *v; LONG ref; struct BD *next; XE *at; void *t; int hold; WO *tw; const char *owner, *prop; WO *b, *tp; char *sprop; PATH path; int sync, busy, dead;       /* t: what it sets (hold: with a reference); sync: it goes by the DataContext, or by names */
    SUB sub[9]; int nsub, two; const char *tkey; LONGLONG ttok; void *src;
} BD;
static HRESULT WINAPI bd_qi(BD *b, const GUID *iid, void **out)
{
    static const GUID U = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }, A = { 0x94EA2B94, 0xE9CC, 0x49E0, { 0xC0, 0xFF, 0xEE, 0x64, 0xCA, 0x8F, 0x5B, 0x90 } };
    if (!out) return E_POINTER;
    if (!memcmp(iid, &U, 16) || !memcmp(iid, &A, 16) || !memcmp(iid, wrt_iid(WUX "Data.PropertyChangedEventHandler"), 16) || !memcmp(iid, wrt_iid(WUX "DependencyPropertyChangedCallback"), 16)) { *out = b; InterlockedIncrement(&b->ref); return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI bd_add(BD *b) { InterlockedIncrement(&b->ref); return 2; }
static ULONG WINAPI bd_rel(BD *b) { if (InterlockedDecrement(&b->ref) > 0) return 1; wrt_free(b->sprop); path_free(&b->path); wo_rel(b->b); wrt_free(b); return 0; }
static void bd_do(BD *b);
static void unsub(BD *b)
{
    int i, n = b->nsub; b->nsub = 0;
    for (i = 0; i < n; i++) { SUB *s = &b->sub[i]; if (s->w) { wrt_unlisten(s->w, s->key, s->tok); wo_rel(s->w); } else if (s->o) { ((HRESULT (WINAPI *)(void *, LONGLONG))VT(s->o)[7])(s->o, s->tok); RELEASE(s->o); } }
}
static void sub(BD *b, void *o, const char *prop)            /* tell me when it changes */
{
    SUB *s; void *p = NULL; WO *w; if (b->nsub >= 9 || !o) return; s = &b->sub[b->nsub]; memset(s, 0, sizeof *s);
    if ((w = wo_inner(o)) != NULL && prop && xa_watch(w, prop, (IUnknown *)b, &s->key, &s->tok)) { s->w = w; wo_ref(w); if (++b->nsub >= 9) return; s++; memset(s, 0, sizeof *s); }
    if (w && !w->outer) return;
    if (SUCCEEDED(QI(o, wrt_iid(WUX "Data.INotifyPropertyChanged"), &p)) && p) { if (SUCCEEDED(((HRESULT (WINAPI *)(void *, void *, LONGLONG *))VT(p)[6])(p, b, &s->tok))) { s->o = p; b->nsub++; } else RELEASE(p); }
}
static void back(BD *b);
static HRESULT WINAPI bd_told(BD *b, void *sender, void *args)          /* PropertyChanged, or a property of ours */
{
    void *p = NULL; HS n = NULL; UINT l; int i, mine = 0; if (b->dead || b->busy) return S_OK;
    if (args && SUCCEEDED(QI(args, wrt_iid(WUX "Data.IPropertyChangedEventArgs"), &p)) && p) {
        ((HRESULT (WINAPI *)(void *, HS *))VT(p)[6])(p, &n); RELEASE(p); hs_raw(n, &l); if (!l) mine = 1;
        for (i = 0; i < b->path.n && !mine; i++) if (b->path.s[i].prop && hs_isa(n, b->path.s[i].prop)) mine = 1;
        hs_del(n); if (!mine) return S_OK;
    } else if (b->two && sender && wo_inner(sender) == b->tw) { back(b); return S_OK; }
    bd_do(b); return S_OK;
}
static void *const V_BD[] = { (void *)bd_qi, (void *)bd_add, (void *)bd_rel, (void *)bd_told };
static int conv(BD *b, int rev, void *v, const char *type, void **out)               /* IValueConverter; 0: there is none */
{
    void *c = b->b ? wrt_get_o(b->b, "Converter") : NULL, *p = NULL; struct { HS n; int k; } y; HRESULT hr; *out = NULL; if (!c || FAILED(QI(c, wrt_iid(WUX "Data.IValueConverter"), &p)) || !p) return 0;
    y.n = hs_a(type); y.k = strchr(type, '.') ? 1 : 0;
    hr = ((HRESULT (WINAPI *)(void *, void *, HS, int, void *, HS, void **))VT(p)[rev ? 7 : 6])(p, v, y.n, y.k, wrt_get_o(b->b, "ConverterParameter"), wrt_get_s(b->b, "ConverterLanguage"), out); hs_del(y.n); RELEASE(p);
    if (FAILED(hr)) { if (wrt_tracing) wrt_log("a converter answers %08lX (%s)", hr, b->prop); *out = NULL; return -1; }
    return 1;
}
static int unset(void *v)                                    /* DependencyProperty.UnsetValue */
{
    static void *u; WO *o = v ? wo_of(v) : NULL; if (!o) return 0;
    if (!u) { WO *s = wo_static(WUX "DependencyProperty"); WF *f = s ? wo_face(s, wm_iface(WUX "IDependencyPropertyStatics")) : NULL; if (f) ((HRESULT (WINAPI *)(void *, void **))VT(f)[6])(f, &u); }
    return u && o == wo_of(u);
}
static void set_to(BD *b, void *v)
{
    XV x; HRESULT hr; x.k = v ? XK_OBJ : XK_NULL; x.v.u = (IUnknown *)v; b->busy = 1; if (!xa_under(b->t, b->owner, b->prop, &x, &hr)) hr = xa_set(b->t, b->owner, b->prop, &x); b->busy = 0;
    if (FAILED(hr)) { char m[200]; wsprintfA(m, "%.80s of %.90s: %08lX", b->prop, b->tw && b->tw->c ? NM(b->tw->c->name) : "", hr); wrt_once("a binding cannot set", m); }
}
static void *start(BD *b)                                    /* where the path begins; a reference; NULL: not there (yet) */
{
    WO *w, *rs, *cv; HS n; void *s, *u; char k[100];
    if (b->sprop) { u = b->tp ? OBJ(b->tp) : NULL; if (u) ADDREF(u); return u; }
    if ((s = wrt_get_o(b->b, "Source")) != NULL) {
        if ((cv = wo_of(s)) != NULL && cv->c && !strcmp(NM(cv->c->name), WUX "Data.CollectionViewSource")) { sub(b, s, "Source"); if (strcmp(b->prop, "ItemsSource") && (u = wrt_get_o(cv, "Source")) != NULL) s = u; }          /* (a list takes the whole: groups) */
        ADDREF(s); return s;
    }
    if ((n = wrt_get_s(b->b, "ElementName")) != NULL) { b->sync = 1; hs_to_a(n, k, sizeof k); w = b->at ? xt_named(b->at, k) : NULL; if (!w && b->tp) w = in_map(b->tp, "*tnames", n); u = w ? OBJ(w) : NULL; if (u) ADDREF(u); return u; }
    if ((rs = wo_of(wrt_get_o(b->b, "RelativeSource"))) != NULL) { u = wrt_get_i(rs, "Mode", 0) == 1 ? b->tp ? OBJ(b->tp) : NULL : b->t; if (u) ADDREF(u); return u; }
    b->sync = 1; u = b->src == UNSET ? NULL : b->src; if (u) ADDREF(u); return u;
}
static void bd_do(BD *b)                                     /* from the source to the target */
{
    void *cur, *nx = NULL, *v, *f, *c = NULL; int i, ok; char type[200], m[220]; HS h = NULL; if (b->dead || b->busy || !b->t) return;
    unsub(b); cur = start(b); ok = cur != NULL;
    for (i = 0; ok && i < b->path.n; i++) {
        if (!cur) { ok = 0; break; }
        sub(b, cur, b->path.s[i].own ? NULL : b->path.s[i].prop);
        if (FAILED(seg_get(cur, &b->path.s[i], &nx))) { if (wrt_tracing) { h = xa_name(cur); hs_to_a(h, type, 120); hs_del(h); wsprintfA(m, "%.80s of %.100s", b->path.s[i].prop ? b->path.s[i].prop : "[]", type); wrt_once("a binding asks for what is not there:", m); } ok = 0; nx = NULL; }
        RELEASE(cur); cur = nx;
    }
    v = cur;
    if (ok) { xa_type(b->t, b->owner, b->prop, type); if (!type[0]) lstrcpyA(type, "Object"); if ((i = conv(b, 0, v, type, &c)) != 0) { if (v) RELEASE(v); v = c; if (i < 0) ok = 0; } if (ok && unset(v)) ok = 0; }
    if (!ok) { if (b->b && (f = wrt_get_o(b->b, "FallbackValue")) != NULL) set_to(b, f); }
    else if (!v && b->b && (f = wrt_get_o(b->b, "TargetNullValue")) != NULL) set_to(b, f); else set_to(b, v);
    if (v) RELEASE(v);
    if (b->b && wrt_get_i(b->b, "Mode", 1) == 2) unsub(b);   /* OneTime */
}
static void back(BD *b)                                      /* TwoWay: from the target to the source */
{
    void *v = NULL, *cur, *nx = NULL, *c = NULL; int i; HRESULT hr; if (!b->path.n || !b->b || FAILED(xa_get(b->t, b->owner, b->prop, &v))) return;
    cur = start(b);
    for (i = 0; i < b->path.n - 1 && cur; i++) { if (FAILED(seg_get(cur, &b->path.s[i], &nx))) nx = NULL; RELEASE(cur); cur = nx; }
    i = conv(b, 1, v, "Object", &c); if (i) { if (v) RELEASE(v); v = c; }
    if (cur && i >= 0 && !unset(v) && b->path.s[b->path.n - 1].prop) { b->busy = 1; hr = xa_member(cur, b->path.s[b->path.n - 1].prop, 1, &v); b->busy = 0; if (FAILED(hr) && wrt_tracing) wrt_log("a binding cannot give %s back: %08lX", b->path.s[b->path.n - 1].prop, hr); }
    if (cur) RELEASE(cur); if (v) RELEASE(v);
}
static void drop(BD *b) { void *t = b->t; b->dead = 1; unsub(b); if (b->tkey) wrt_unlisten(b->tw, b->tkey, b->ttok); b->tkey = NULL; b->t = NULL; if (b->hold && t) RELEASE(t); bd_rel(b); }
static BD *bd_new(XE *at, void *obj, const char *owner, const char *prop, WO *tp)
{
    BD *b, **q, *x; WO *w = wo_inner(obj); if (!w || !at || (b = (BD *)wrt_alloc(sizeof *b)) == NULL) return NULL;
    memset(b, 0, sizeof *b); b->v = V_BD; b->ref = 1; b->at = at; b->t = obj; b->tw = w; b->owner = owner ? xa_key(NULL, owner) : NULL; b->prop = xa_key(NULL, prop); b->tp = tp; b->src = UNSET; if (at->o != w) { b->hold = 1; ADDREF(obj); }
    for (q = &at->bd; *q; q = &(*q)->next) if ((*q)->tw == w && (*q)->prop == b->prop && (*q)->owner == b->owner) { x = *q; *q = x->next; drop(x); break; }                  /* (a new one in the place of an old one) */
    b->next = at->bd; at->bd = b;
    return b;
}
void xt_tbind(XE *at, void *obj, const char *owner, const char *prop, const char *sprop, WO *tp)
{
    BD *b; if (!tp || (b = bd_new(at, obj, owner, prop, tp)) == NULL) return;
    if ((b->sprop = (char *)wrt_alloc(lstrlenA(sprop) + 1)) != NULL) lstrcpyA(b->sprop, sprop); path_of(&b->path, sprop); bd_do(b);
}
void xt_bind(XE *at, void *obj, const char *owner, const char *prop, WO *bi, WO *tp)
{
    BD *b = bd_new(at, obj, owner, prop, tp); WO *p; HS s; char t[300]; if (!b) { wrt_once("a binding of an object that belongs to no element is not followed:", prop); return; } b->b = bi; wo_ref(bi); t[0] = 0;
    if ((p = wo_of(wrt_get_o(bi, "Path"))) != NULL && (s = wrt_get_s(p, "Path")) != NULL) hs_to_a(s, t, sizeof t); path_of(&b->path, t);
    b->two = wrt_get_i(bi, "Mode", 1) == 3; if (b->two && !xa_watch(b->tw, prop, (IUnknown *)b, &b->tkey, &b->ttok)) b->two = 0;
    if (wrt_get_s(bi, "ElementName")) b->sync = 1; else bd_do(b);                      /* (the names are known when the page is made) */
}
void xt_unbind(XE *e) { BD *b, *n; b = e->bd; e->bd = NULL; for (; b; b = n) { n = b->next; drop(b); } }
static void context(XE *e, void *ctx)                        /* DataContextChanged */
{
    WO *a; if (!wrt_has(e->o, "DataContextChanged") || (a = xa_args(WUX "DataContextChangedEventArgs", NULL)) == NULL) return;
    wrt_put_o(a, "NewValue", ctx); wrt_fire(e->o, "DataContextChanged", xe_me(e), wo_def(a)); wo_rel(a);
}
void xt_sync(XE *e, void *ctx)
{
    static const char *dc; BD *b, *n; XE *k, *q; WP *p; int guard = 0; if (!dc) dc = xa_key(NULL, "DataContext");
    for (b = e->bd; b; b = b->next) if (b->sync && b->prop == dc && b->tw == e->o && b->src != ctx) { b->src = ctx; bd_do(b); break; }          /* it goes by the one from above */
    if ((p = wrt_prop(e->o, "DataContext")) != NULL && p->code == 'o') ctx = (void *)p->v.u;
    if (!e->ctxed || e->ctx != ctx) {
        int first = !e->ctxed; e->ctxed = 1; e->ctx = ctx; if (ctx) ADDREF(ctx);
        for (b = e->bd; b && guard < 1000; b = n, guard++) { n = b->next; if (b->sync && b->prop != dc && (b->src != ctx || first)) { b->src = ctx; bd_do(b); } }
        context(e, ctx); if (ctx) RELEASE(ctx);
    }
    for (k = e->kid; k; k = q) { q = k->next; xt_sync(k, ctx); }
}

/* ---- visual states ----------------------------------------------------------------------------------------------------- */
#define VSG "VisualStateManager.VisualStateGroups"
static WO *groups(XE *e)                                     /* of a control: in its template, or in what a page or UserControl holds */
{
    WO *g; if (!e->tpl && (g = wo_of(wrt_get_o(e->o, VSG))) != NULL) return g;
    return e->kid ? wo_of(wrt_get_o(e->kid->o, VSG)) : NULL;
}
static WO *called(XE *e, HS h, int all)                      /* an element the program has made and named itself; all: also inside other pages */
{ XE *k; WO *r = NULL; HS n; for (k = e->kid; k && !r; k = k->next) { n = wrt_get_s(k->o, "Name"); if (n && hs_same(n, h)) return k->o; if (all || !wrt_prop(k->o, "*names")) r = called(k, h, all); } return r; }
static WO *part(XE *e, const char *name)                     /* what a state's TargetName means */
{
    HS h = hs_a(name); WO *r = e->tpl ? in_map(e->o, "*tnames", h) : NULL; XE *q;
    for (q = e; q && !r; q = q->up) r = in_map(q->o, "*names", h);
    if (!r) r = called(e, h, 0); if (!r) r = below(e, h); if (!r) r = xb_deferred(e, h); if (!r) r = called(e, h, 1);
    hs_del(h); return r;
}
static void *value_of(XE *e, WO *bi)                         /* {Binding} as the value of a setter or key frame: what it gives now; a reference; NULL */
{
    BD b; void *cur, *nx, *c = NULL; int i; WO *p; HS s; char t[300]; memset(&b, 0, sizeof b); b.at = e; b.t = xe_me(e); b.tw = e->o; b.tp = e->o; b.b = bi; b.prop = "Value"; b.src = e->ctx; b.nsub = 9; t[0] = 0; if ((p = wo_of(wrt_get_o(bi, "Path"))) != NULL && (s = wrt_get_s(p, "Path")) != NULL) hs_to_a(s, t, sizeof t); path_of(&b.path, t);
    cur = start(&b); for (i = 0; i < b.path.n && cur; i++) { nx = NULL; if (FAILED(seg_get(cur, &b.path.s[i], &nx))) nx = NULL; RELEASE(cur); cur = nx; } if (conv(&b, 0, cur, "Object", &c)) { if (cur) RELEASE(cur); cur = c; } path_free(&b.path); return cur;
}
static void keep_sv(WO *grp, XSV *s) { if (!s) return; xa_hold(s); s->next = (XSV *)wrt_get_i(grp, "*sv", 0); wrt_put_i(grp, "*sv", (int)s); }
static void change(WO *grp, WO *o, PATH *p, int from, void *v)          /* the property at the end of a path gets v, for as long as the state lasts */
{
    void *cur = OBJ(o), *nx = NULL; int i; XV x; HRESULT hr; const char *ow; SEG *s; ADDREF(cur);
    for (i = from; i < p->n - 1; i++) {
        WO *b, *c; BYTE q[4]; double op; s = &p->s[i]; ow = s->own ? xa_full(s->own) : NULL; if (FAILED(seg_get(cur, s, &nx)) || !nx) { RELEASE(cur); return; }
        if ((b = wo_of(nx)) != NULL && b->c && s->prop && !strcmp(NM(b->c->name), WUX "Media.SolidColorBrush") && (c = wo_new(WUX "Media.SolidColorBrush")) != NULL) {          /* a brush may be shared: this one gets its own */
            if (wrt_get(b, "Color", q, 4)) wrt_put(c, "Color", 'v', q, 4); if (wrt_get(b, "Opacity", &op, 8)) wrt_put_d(c, "Opacity", op);
            keep_sv(grp, xa_save(cur, ow, s->prop)); x.k = XK_OBJ; x.v.u = (IUnknown *)wo_def(c); xa_set(cur, ow, s->prop, &x); RELEASE(nx); nx = NULL; wo_out(c, &nx);
        }
        RELEASE(cur); cur = nx;
    }
    s = &p->s[p->n - 1];
    if (s->prop) {
        ow = s->own ? xa_full(s->own) : NULL; keep_sv(grp, xa_save(cur, ow, s->prop)); x.k = v ? XK_OBJ : XK_NULL; x.v.u = (IUnknown *)v; hr = xa_set(cur, ow, s->prop, &x);
        if (FAILED(hr)) { char m[200]; WO *w = wo_inner(cur); wsprintfA(m, "%.80s of %.90s: %08lX", s->prop, w && w->c ? NM(w->c->name) : "", hr); wrt_once("a visual state cannot set", m); }
    }
    RELEASE(cur);
}
static void timeline(XE *e, WO *grp, WO *sb, WO *t)          /* one animation: its last value */
{
    HS n = wrt_get_s(t, "Storyboard.TargetName"), q = wrt_get_s(t, "Storyboard.TargetProperty"); WO *o, *v, *i; char b[200]; void *val = NULL; PATH p; const char *c = t->c ? NM(t->c->name) : ""; DWORD k;
    if ((v = wo_of(wrt_get_o(t, "Children"))) != NULL) { for (k = 0; k < wv_n(v); k++) if ((i = wo_inner(wv_at(v, k))) != NULL) timeline(e, grp, t, i); return; }
    if (!n) n = wrt_get_s(sb, "Storyboard.TargetName"); if (!q) q = wrt_get_s(sb, "Storyboard.TargetProperty"); if (strstr(c, "Theme")) return;       /* (PointerDownThemeAnimation and the like: only a movement) */
    if ((o = wo_inner(wrt_get_o(t, "*target"))) == NULL && (o = wo_inner(wrt_get_o(sb, "*target"))) == NULL && n) { hs_to_a(n, b, sizeof b); o = e ? part(e, b) : NULL; } if (!o || !q) return;
    if ((v = wo_of(wrt_get_o(t, "KeyFrames"))) != NULL && wv_n(v)) { if ((i = wo_inner(wv_at(v, wv_n(v) - 1))) != NULL) xa_get(wo_def(i), NULL, "Value", &val); } else { xa_get(wo_def(t), NULL, "To", &val); if (!val) xa_get(wo_def(t), NULL, "From", &val); }
    hs_to_a(q, b, sizeof b); path_of(&p, b); if (val && e && (i = wo_of(val)) != NULL && i->c && !strcmp(NM(i->c->name), WUX "Data.Binding")) { void *x = value_of(e, i); RELEASE(val); val = x; if (!val) { path_free(&p); return; } } if (p.n) change(grp, o, &p, 0, val); path_free(&p); if (val) RELEASE(val);
}
static void leave(WO *grp) { XSV *s = (XSV *)wrt_get_i(grp, "*sv", 0), *n; if (!s) return; wrt_put_i(grp, "*sv", 0); for (; s; s = n) { n = s->next; xa_back(s); } }
static void setter2(XE *e, WO *grp, WO *s, void *val);
static void setter(XE *e, WO *grp, WO *s)
{ void *v = wrt_get_o(s, "Value"), *x; WO *b = v ? wo_of(v) : NULL; if (b && e && b->c && !strcmp(NM(b->c->name), WUX "Data.Binding")) { if ((x = value_of(e, b)) != NULL) { setter2(e, grp, s, x); RELEASE(x); } } else setter2(e, grp, s, v); }
static void setter2(XE *e, WO *grp, WO *s, void *val)        /* Target: "Name.Property", or an object with a path */
{
    WO *t = wo_of(wrt_get_o(s, "Target")), *pp, *o; PATH p; HS n; char b[200]; if (!t) return;
    if ((n = wrt_get_s(t, "*text")) == NULL) { pp = wo_of(wrt_get_o(t, "Path")); o = wo_inner(wrt_get_o(t, "Target")); if (!pp || !o) return; hs_to_a(wrt_get_s(pp, "Path"), b, sizeof b); path_of(&p, b); if (p.n) change(grp, o, &p, 0, val); path_free(&p); return; }
    hs_to_a(n, b, sizeof b); path_of(&p, b);
    if (p.n > 1 && p.s[0].prop) { if ((o = part(e, p.s[0].prop)) != NULL) { if (p.n == 3 && p.s[1].prop && !p.s[1].own && p.s[2].prop && !p.s[2].own) { char y[200]; xa_type(OBJ(o), NULL, p.s[1].prop, y); if (!y[0] && xa_full(p.s[1].prop)) { p.s[1].own = p.s[1].prop; p.s[1].prop = p.s[2].prop; p.n = 2; } }          /* "Name.Grid.Column": of an attached property, without its brackets */
        change(grp, o, &p, 1, val); } else { hs_to_a(n, b, sizeof b); wrt_once("a visual state names what is not there:", b); } }
    path_free(&p);
}
static void enter(XE *e, WO *grp, WO *st)
{
    WO *v, *s, *was = wo_of(wrt_get_o(grp, "CurrentState")), *a, *t; DWORD i; if (st == was) return;
    if (was) wo_ref(was); leave(grp); wrt_put_o(grp, "CurrentState", st ? wo_def(st) : NULL);
    if (st) {
        if ((v = wo_of(wrt_get_o(st, "Setters"))) != NULL) for (i = 0; i < wv_n(v); i++) if ((s = wo_inner(wv_at(v, i))) != NULL) setter(e, grp, s);
        if ((s = wo_of(wrt_get_o(st, "Storyboard"))) != NULL && (v = wo_of(wrt_get_o(s, "Children"))) != NULL) for (i = 0; i < wv_n(v); i++) if ((t = wo_inner(wv_at(v, i))) != NULL) timeline(e, grp, s, t);
    }
    if ((wrt_has(grp, "CurrentStateChanged") || wrt_has(grp, "CurrentStateChanging")) && (a = xa_args(WUX "VisualStateChangedEventArgs", NULL)) != NULL) { wrt_put_o(a, "OldState", was ? wo_def(was) : NULL); wrt_put_o(a, "NewState", st ? wo_def(st) : NULL); wrt_put_o(a, "Control", xe_me(e)); wrt_fire(grp, "CurrentStateChanging", wo_def(grp), wo_def(a)); wrt_fire(grp, "CurrentStateChanged", wo_def(grp), wo_def(a)); wo_rel(a); }
    if (was) wo_rel(was);
}
int xt_goto(XE *e, HS name)
{
    WO *g = groups(e), *x, *v, *s; DWORD i, k; HS n; if (!g) return 0;
    for (i = 0; i < wv_n(g); i++) if ((x = wo_inner(wv_at(g, i))) != NULL && (v = wo_of(wrt_get_o(x, "States"))) != NULL) for (k = 0; k < wv_n(v); k++) if ((s = wo_inner(wv_at(v, k))) != NULL && (n = wrt_get_s(s, "Name")) != NULL && hs_same(n, name)) { wo_ref(s); enter(e, x, s); wo_rel(s); return 1; }
    return 0;
}
int xt_goto_a(XE *e, const char *s) { HS h = hs_a(s); int r = xt_goto(e, h); hs_del(h); return r; }
WO *wo_part(XE *e, const char *name) { HS h = hs_a(name); WO *r = e->tpl ? in_map(e->o, "*tnames", h) : NULL; hs_del(h); return r; }
static int to(XE *e, const char *s) { HS h = hs_a(s); int r = xt_goto(e, h); hs_del(h); return r; }
static int silent(XE *e)                                     /* these go to no state by themselves: what is made of them does it (or means something of its own by "Normal") */
{
    static const char *const N[] = { "Control", "ContentControl", "UserControl", "ItemsControl", "Page", "Frame" }; const char *n = e->o->c ? NM(e->o->c->name) : ""; int i; if (strncmp(n, WUC, sizeof WUC - 1)) return 0;
    for (i = 0; i < 6; i++) if (!strcmp(n + sizeof WUC - 1, N[i])) return 1; return 0;
}
void xt_looks(XE *e, int go)
{
    int on = 0; BYTE b = 0; void *c; const char *m, *pre; char k[40]; (void)go; if (!e->tpl || !e->kid || silent(e)) return; if (e->type == ET_BUTTON && e->o->c && !strcmp(NM(e->o->c->name), WUC "Primitives.ButtonBase")) return;        /* (ButtonBase shows nothing by itself: a class made from it does) */
    m = !xe_b(e, "IsEnabled", 1) ? "Disabled" : e->down ? "Pressed" : e->hot ? "PointerOver" : "Normal";
    if (e->type >= ET_CHECK && e->type <= ET_TOGGLE) {
        if ((c = wrt_get_o(e->o, "IsChecked")) != NULL) { wrt_unbox(c, PT_BOOL, &b); on = b != 0; } else if (wrt_prop(e->o, "IsChecked") && xe_b(e, "IsThreeState", 0)) on = 2;
        pre = on == 1 ? "Checked" : on == 2 ? "Indeterminate" : "Unchecked";
        if (e->type == ET_CHECK) wsprintfA(k, "%s%s", (LPSTR)pre, (LPSTR)m); else if (on && e->type == ET_TOGGLE) wsprintfA(k, "%s%s", (LPSTR)pre, (LPSTR)(strcmp(m, "Normal") ? m : "")); else lstrcpyA(k, m);
        if (e->type == ET_RADIO || !to(e, k)) { to(e, m); to(e, pre); }                    /* (one group for both, or two of them) */
    } else if (wo_is(e->o, WUC "MenuFlyoutItemBase") || !e->sel) { if (!to(e, m) && !strcmp(m, "Pressed")) to(e, "PointerOver"); if (wo_is(e->o, WUC "ToggleMenuFlyoutItem")) to(e, xe_b(e, "IsChecked", 0) ? "Checked" : "Unchecked"); if (e->type == ET_ITEM) to(e, "Unselected"); }
    else { wsprintfA(k, "Selected%s", (LPSTR)(strcmp(m, "Normal") ? m : "")); if (!to(e, k)) { wsprintfA(k, "%sSelected", (LPSTR)m); if (!to(e, k)) { to(e, m); to(e, "Selected"); } } }
    if (e->type == ET_TOGGLE && wo_is(e->o, WUC "ToggleSwitch")) to(e, xe_b(e, "IsOn", 0) ? "On" : "Off");
    to(e, e->focus > 1 ? "Focused" : "Unfocused"); if (e->focus == 1) to(e, "PointerFocused");           /* (the frame is for the keyboard only) */
}
/* AdaptiveTrigger, and triggers of the program's own */
static int active(XW *w, WO *st, double *best)               /* -1: this state has no triggers */
{
    WO *v = wo_of(wrt_get_o(st, "StateTriggers")), *t; DWORD i; int any = 0; double mw, mh; *best = -1; if (!v || !wv_n(v)) return -1;
    for (i = 0; i < wv_n(v); i++) if ((t = wo_inner(wv_at(v, i))) != NULL) {
        if (!t->outer && wo_is(t, WUX "AdaptiveTrigger")) { mw = wrt_get_d(t, "MinWindowWidth", 0); mh = wrt_get_d(t, "MinWindowHeight", 0); if (w->w >= mw && w->h >= mh) { any = 1; if (mw * 4096 + mh > *best) *best = mw * 4096 + mh; } }          /* (the widest one wins, then the highest) */
        else if (wrt_get_i(t, "*active", 0)) { any = 1; *best = 1e12; }
    }
    return any;
}
static void adapt(XW *w, XE *e)
{
    WO *g = wo_of(wrt_get_o(e->o, VSG)), *x, *v, *s, *best; DWORD i, k; XE *q, *n; double b, m; int has, a;
    for (i = 0; g && i < wv_n(g); i++) if ((x = wo_inner(wv_at(g, i))) != NULL && (v = wo_of(wrt_get_o(x, "States"))) != NULL) {
        has = 0; best = NULL; m = -2; for (k = 0; k < wv_n(v); k++) if ((s = wo_inner(wv_at(v, k))) != NULL && (a = active(w, s, &b)) >= 0) { has = 1; if (a && b > m) { m = b; best = s; } }
        if (has) enter(e->up ? e->up : e, x, best);
    }
    for (q = e->kid; q; q = n) { n = q->next; adapt(w, q); }
}
void xt_adapt(XW *w) { if (w->root) adapt(w, w->root); }

/* ---- the template of a control ---------------------------------------------------------------------------------------------- */
void xt_presenters(XE *e, WO *tp)                        /* a ContentPresenter that is not told what it shows, shows what the control holds; only those of the template (*tp), not one inside of what it shows */
{
    XE *k; BD *b; const char *c = xa_key(NULL, "Content");
    if ((e->type == ET_PRESENT || (e->type == ET_SCROLL && wo_is(e->o, WUC "ContentPresenter"))) && wo_is(tp, WUC "ContentControl") && (WO *)wrt_get_i(e->o, "*tp", 0) == tp && !wrt_prop(e->o, "Content")) { for (b = e->bd; b && b->prop != c; b = b->next) ; if (!b) { xt_tbind(e, xe_me(e), NULL, "ContentTemplate", "ContentTemplate", tp); xt_tbind(e, xe_me(e), NULL, "Content", "Content", tp); } }
    if (!e->tpl) for (k = e->kid; k; k = k->next) xt_presenters(k, tp);
}
static void bar_ready(XE *e)                                 /* a CommandBar's buttons go into its two lists */
{
    static const char *const P[] = { "PrimaryCommands", "PrimaryItemsControl", "SecondaryCommands", "SecondaryItemsControl" }; int i; WO *l; XV x; void *u; if (!wo_is(e->o, WUC "CommandBar")) return;
    for (i = 0; i < 4; i += 2) if ((l = wo_part(e, P[i + 1])) != NULL) { u = NULL; xa_get(xe_me(e), NULL, P[i], &u); if (!u) continue; x.k = XK_OBJ; x.v.u = (IUnknown *)u; xa_set(wo_def(l), NULL, "ItemsSource", &x); if (i == 2 && (l = wo_part(e, "MoreButton")) != NULL) { WO *v = wo_of(u); wrt_put_i(l, "Visibility", v && wv_of(v) && wv_n(v) ? 0 : 1); } RELEASE(u); }
}
static void called_ready(WO *o) { void *ov; if (o->outer && (ov = wo_over(o, WUX "IFrameworkElementOverrides")) != NULL) { ((HRESULT (WINAPI *)(void *))VT(ov)[8])(ov); RELEASE(ov); } }        /* OnApplyTemplate */
void xt_icon(XE *e)                                          /* PathIcon, BitmapIcon: a Grid of their own with a Path or an Image in it; a class made from them puts something else there */
{
    WO *o = e->o, *g = wo_of(wrt_get_o(o, "*troot")), *k = NULL, *l; XV x; int first = !g; void *p; if (!wo_is(o, WUC "IconElement") || e->icon) return;
    if (!g) { if ((g = wo_new(WUC "Grid")) == NULL) return; wrt_put_own(o, "*troot", g); e->tpl = 1; xe_kids(e); }
    x.k = XK_OBJ; if (wo_is(o, WUC "PathIcon") && (p = wrt_get_o(o, "Data")) != NULL) { if ((k = wo_new(WUX "Shapes.Path")) != NULL) { wrt_put_i(k, "*ink", 1); x.v.u = (IUnknown *)p; xa_set(wo_def(k), NULL, "Data", &x); } }
    else if (wo_is(o, WUC "BitmapIcon") && (p = wrt_get_o(o, "UriSource")) != NULL && (k = wo_new(WUC "Image")) != NULL) { WO *b = wo_new(WUX "Media.Imaging.BitmapImage"); if (b) { x.v.u = (IUnknown *)p; xa_set(wo_def(b), NULL, "UriSource", &x); x.v.u = (IUnknown *)wo_def(b); xa_set(wo_def(k), NULL, "Source", &x); wo_rel(b); } wrt_put_i(k, "*ink", wrt_get_i(o, "ShowAsMonochrome", 1)); }
    if (k) { p = NULL; xa_get(wo_def(g), NULL, "Children", &p); if (p && (l = wo_of(p)) != NULL) { wv_clear(l); xa_append(p, wo_def(k)); } if (p) RELEASE(p); wo_rel(k); xe_dirty(e); }
    if (first) called_ready(o);
}
void xt_header(XE *e)                                        /* the line above a control is there when it has one */
{
    WO *o = e->o; if (!e->tpl) return;
    if ((wrt_get_o(o, "Header") || wrt_get_o(o, "HeaderTemplate")) && (wo_is(o, WUC "TextBox") || wo_is(o, WUC "PasswordBox") || wo_is(o, WUC "RichEditBox") || wo_is(o, WUC "ComboBox") || wo_is(o, WUC "AutoSuggestBox") || wo_is(o, WUC "CalendarDatePicker") || wo_is(o, WUC "DatePicker") || wo_is(o, WUC "TimePicker") || wo_is(o, WUC "Slider") || wo_is(o, WUC "ToggleSwitch"))) { WO *hp = wo_part(e, "HeaderContentPresenter"); if (!hp) { HS hn = hs_a("HeaderContentPresenter"); hp = xb_deferred(e, hn); hs_del(hn); } if (hp) { wrt_put_i(hp, "Visibility", 0); if (xe_of(hp)) xe_dirty(xe_of(hp)); } }
}
/* TwoPaneView: one pane, two beside each other, or two above each other, by the room there is */
static void tp_len(XE *e, const char *part_, const char *prop, const float *v) { WO *o = part(e, part_); XV x; if (!o) return; x.k = XK_GRID; x.v.q[0] = v[0]; x.v.q[1] = v[1]; x.v.q[2] = x.v.q[3] = 0; xa_set(wo_def(o), NULL, prop, &x); }
static void tp_int(XE *e, const char *part_, const char *owner, const char *prop, int v) { WO *o = part(e, part_); XV x; if (!o) return; x.k = XK_INT; x.v.i = v; xa_set(wo_def(o), owner, prop, &x); }
void xt_panes(XE *e, float w, float h)
{
    typedef struct { double v; int kind, pad; } GLEN; WO *o = e->o; int wide = xe_i(e, "WideModeConfiguration", 1), tall = xe_i(e, "TallModeConfiguration", 1), first = xe_i(e, "PanePriority", 0), m, k, two, was = wrt_get_i(o, "Mode", 0); GLEN l1, l2; float all[2] = { 2, 1 }, no[2] = { 1, 0 }, p[2], q[2]; void *me;
    m = wide && w < 1e29f && w >= xe_d(e, "MinWideModeWidth", 641) ? 1 : tall && h < 1e29f && h >= xe_d(e, "MinTallModeHeight", 641) ? 2 : 0; k = 0x1000 | m << 8 | wide << 6 | tall << 4 | (first & 1); if (!e->tpl || !part(e, "PART_Pane1")) return;
    if (!wrt_get(o, "Pane1Length", &l1, sizeof l1)) { l1.v = 1; l1.kind = 2; } if (!wrt_get(o, "Pane2Length", &l2, sizeof l2)) { l2.v = 1; l2.kind = 2; }
    if (wrt_get_i(o, "*panes", 0) == k) return; wrt_put_i(o, "*panes", k); p[0] = (float)l1.kind; p[1] = (float)l1.v; q[0] = (float)l2.kind; q[1] = (float)l2.v; two = (m == 1 && wide == 2) || (m == 2 && tall == 2);          /* two: the second pane comes first */
    tp_len(e, "PART_C1", "Width", m != 1 ? all : two ? q : p); tp_len(e, "PART_C2", "Width", m != 1 ? no : two ? p : q); tp_len(e, "PART_R1", "Height", m != 2 ? all : two ? q : p); tp_len(e, "PART_R2", "Height", m != 2 ? no : two ? p : q);
    tp_int(e, "PART_Pane1", WUC "Grid", "Column", m == 1 && two); tp_int(e, "PART_Pane1", WUC "Grid", "Row", m == 2 && two); tp_int(e, "PART_Pane2", WUC "Grid", "Column", m == 1 && !two); tp_int(e, "PART_Pane2", WUC "Grid", "Row", m == 2 && !two);
    tp_int(e, "PART_Pane1", NULL, "Visibility", !m && first == 1); tp_int(e, "PART_Pane2", NULL, "Visibility", !m && first != 1); wrt_put(o, "Mode", 'e', &m, 4);
    me = o->outer ? (void *)o->outer : wo_def(o); if (m != was) wrt_fire(o, "ModeChanged", me, me);
}
void xt_apply(XE *e)
{
    WO *o = e->o, *t = wo_inner(wrt_get_o(o, "Template")), *names = NULL; void *r = NULL; XTC c; HRESULT hr; XE *k;
    if (!t) { xt_icon(e); return; } if (wrt_get_o(o, "*tdone") == wo_def(t)) return;
    if (wrt_tracing) { char n[80]; HS h = wrt_get_s(o, "Name"); n[0] = 0; if (h) hs_to_a(h, n, 80); wrt_log("template for %s \"%s\" (stack at %p)", o->c ? NM(o->c->name) : "?", n, (void *)&k); }
    if (wo_is(o, WUC "MenuFlyoutItem")) acc_text(o); if (e->type == ET_SPLIT) split_set(e); wrt_put_o(o, "*tdone", wo_def(t)); wo_ref(o); e->tpl = 1; wrt_put_o(o, "*troot", NULL); xe_kids(e); c.tp = o; c.scope = o; hr = xb_template(t, &c, &names, &r);
    if (FAILED(hr) || !r || (k = xe_from(r)) == NULL) { wrt_log("the template of %s cannot be made: %08lX", o->c ? NM(o->c->name) : "?", hr); e->tpl = 0; if (r) RELEASE(r); wo_rel(names); xe_kids(e); wo_rel(o); return; }
    if (names) wrt_put_own(o, "*tnames", names);
    wrt_put_o(o, "*troot", r); RELEASE(r); xe_kids(e); xt_presenters(k, o);
    xt_header(e);
    called_ready(o); xt_looks(e, 0); it_ready(e); bar_ready(e); if (wo_is(o, WUC "MenuFlyoutItem")) acc_show(e); if (wo_is(o, WUC "ContentDialog")) dlg_look(e); if (e->type == ET_SPLIT) split_prop(e); wo_rel(o);
}

/* ---- what programs call ---------------------------------------------------------------------------------------------------------- */
static HRESULT WINAPI vs_go(WF *t, void *c, HS s, BYTE tr, BYTE *ok) { XE *e = xe_from(c); (void)t; (void)tr; if (!ok) return E_POINTER; *ok = (BYTE)(e ? xt_goto(e, s) : 0); return S_OK; }
static HRESULT WINAPI ct_child(WF *t, HS n, void **out) { WO *m = wo_of(wrt_get_o(t->o, "*tnames")); void **p; if (!out) return E_POINTER; *out = NULL; p = m ? (void **)wmap_find(m, &n) : NULL; return p ? QI(*p, wrt_iid(WUX "IDependencyObject"), out) : S_OK; }
static HRESULT WINAPI ct_apply(WF *t, BYTE *ok) { XE *e = xe_of(t->o); int was; if (!ok) return E_POINTER; *ok = 0; if (!e) return S_OK; was = e->tpl; if (!e->live && e->up) { e->live = 1; xa_dress(e, 1); } e->waits = 0; xt_apply(e); *ok = (BYTE)(!was && e->tpl); return S_OK; }
static HRESULT WINAPI dt_load(WF *t, void **out) { XTC c; void *r = NULL; HRESULT hr; if (!out) return E_POINTER; *out = NULL; memset(&c, 0, sizeof c); hr = xb_template(t->o, &c, NULL, &r); if (SUCCEEDED(hr) && r) { hr = QI(r, wrt_iid(WUX "IDependencyObject"), out); RELEASE(r); } return hr; }
static HRESULT WINAPI tr_set(WF *t, BYTE on) { XW *w; wrt_put_i(t->o, "*active", on); for (w = xw_list; w; w = w->next) xt_adapt(w); return S_OK; }
/* a storyboard a program starts: it is at its end at once */
typedef struct { void *const *v; LONG ref; WO *o; } FIN;
static HRESULT WINAPI fi_qi(FIN *t, const GUID *iid, void **out) { static const GUID U = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }, A = { 0x94EA2B94, 0xE9CC, 0x49E0, { 0xC0, 0xFF, 0xEE, 0x64, 0xCA, 0x8F, 0x5B, 0x90 } }; if (!memcmp(iid, &U, 16) || !memcmp(iid, &A, 16)) { *out = t; InterlockedIncrement(&t->ref); return S_OK; } *out = NULL; return E_NOINTERFACE; }
static ULONG WINAPI fi_add(FIN *t) { InterlockedIncrement(&t->ref); return 2; }
static ULONG WINAPI fi_rel(FIN *t) { if (InterlockedDecrement(&t->ref) > 0) return 1; wo_rel(t->o); wrt_free(t); return 0; }
static HRESULT WINAPI fi_run(FIN *t) { wrt_put_i(t->o, "*state", 1); wrt_fire(t->o, "Completed", wo_def(t->o), NULL); return S_OK; }
static void *const V_FI[] = { (void *)fi_qi, (void *)fi_add, (void *)fi_rel, (void *)fi_run };
static HRESULT WINAPI sb_begin(WF *t)
{
    WO *o = t->o, *v = wo_of(wrt_get_o(o, "Children")), *k; DWORD i; XW *w = xw_here(); FIN *f;
    leave(o); for (i = 0; v && i < wv_n(v); i++) if ((k = wo_inner(wv_at(v, i))) != NULL) timeline(w ? w->root : NULL, o, o, k);
    wrt_put_i(o, "*state", 0); if (w && wrt_has(o, "Completed") && (f = (FIN *)wrt_alloc(sizeof *f)) != NULL) { f->v = V_FI; f->ref = 1; f->o = o; wo_ref(o); wc_post(w->v, 1, f); fi_rel(f); }
    return S_OK;
}
static HRESULT WINAPI sb_stop(WF *t) { leave(t->o); wrt_put_i(t->o, "*state", 2); return S_OK; }
static HRESULT WINAPI sb_none(WF *t) { (void)t; return S_OK; }
static HRESULT WINAPI sb_state(WF *t, int *s) { if (!s) return E_POINTER; *s = wrt_get_i(t->o, "*state", 2) == 2 ? 2 : 1; return S_OK; }
static HRESULT WINAPI ss_target(WF *t, void *tl, void *obj) { WO *o = wo_inner(tl); (void)t; if (!o) return E_INVALIDARG; wrt_put_o(o, "*target", obj); return S_OK; }
static HRESULT WINAPI bo_set(WF *t, void *target, void *dp, void *bi)          /* BindingOperations.SetBinding, FrameworkElement.SetBinding */
{ WO *o = wo_inner(target), *b = wo_inner(bi), *d = dp ? wo_of(dp) : NULL; const char *n = d ? xa_dpname(d) : NULL; XE *e = xe_from(target); (void)t; if (!o || !b || !n) return E_INVALIDARG; xt_bind(e, target, NULL, n, b, NULL); if (e) { e->ctxed = 0; xe_dirty(e); } return S_OK; }
static HRESULT WINAPI fe_bind(WF *t, void *dp, void *bi) { return bo_set(t, OBJ(t->o), dp, bi); }

static const WM M_VS[] = { { "GoToState", (void *)vs_go }, { NULL, NULL } };
static const WM M_CP[] = { { "GetTemplateChild", (void *)ct_child }, { NULL, NULL } };
static const WM M_CT[] = { { "ApplyTemplate", (void *)ct_apply }, { NULL, NULL } };
static const WM M_DT[] = { { "LoadContent", (void *)dt_load }, { NULL, NULL } };
static const WM M_TR[] = { { "SetActive", (void *)tr_set }, { NULL, NULL } };
static const WM M_SB[] = { { "Begin", (void *)sb_begin }, { "Stop", (void *)sb_stop }, { "SkipToFill", (void *)sb_none }, { "Pause", (void *)sb_none }, { "Resume", (void *)sb_none }, { "GetCurrentState", (void *)sb_state }, { NULL, NULL } };
static const WM M_SS[] = { { "SetTarget", (void *)ss_target }, { NULL, NULL } };
static const WM M_BO[] = { { "SetBinding", (void *)bo_set }, { NULL, NULL } };
static const WM M_FE[] = { { "SetBinding", (void *)fe_bind }, { NULL, NULL } };
const WI wrt_i_xtpl[] = {
    { WUX "IVisualStateManagerStatics", M_VS, 0 }, { WUC "IControlProtected", M_CP, 0 }, { WUC "IControl", M_CT, 0 }, { WUX "IDataTemplate", M_DT, 0 }, { WUX "IStateTriggerBaseProtected", M_TR, 0 },
    { WUX "Media.Animation.IStoryboard", M_SB, 0 }, { WUX "Media.Animation.IStoryboardStatics", M_SS, 0 }, { WUX "Data.IBindingOperationsStatics", M_BO, 0 }, { WUX "IFrameworkElement", M_FE, 0 }, { NULL, NULL, 0 } };
