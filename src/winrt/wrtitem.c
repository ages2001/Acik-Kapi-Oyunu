/*
 * wrtitem.c - RetroExtender's Windows Runtime: XAML - lists and what opens
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * ItemsControl and all that are built on it (ListView, GridView, ListBox,
 * ComboBox, FlipView, Pivot): the items of Items or ItemsSource each get a
 * container (ListViewItem ...), the containers get their place in the panel of
 * the ItemsPresenter; selection; groups of a CollectionViewSource.
 *
 * Popup, Flyout, MenuFlyout, ContentDialog: what lies over the page.  An open
 * Popup keeps its place in the tree (its child belongs to it), but it is
 * drawn last and asked first when the mouse comes (wrtxlay.c).
 *
 * Long lists: containers are made for what can be seen and a little more; the
 * others when the list is scrolled that far.
 */
#include "wrtxaml.h"
#include <math.h>
#define WUX "Windows.UI.Xaml."
#define WUC "Windows.UI.Xaml.Controls."
#define WUI "Windows.UI.Xaml.Interop."
#define FIRST 40                                             /* containers made at once */

struct OBS;
typedef struct IC { WO *list; void **box, **head; DWORD n, made; int dirty, sel, busy; struct OBS *obs; XE *pres; WO *panel; BYTE *on; } IC;          /* head: what stands above item i (a group's header); on: selected, one by one */
static void *mee(XE *e) { return e->o->outer ? (void *)e->o->outer : wo_def(e->o); }
static int is(XE *e, const char *c) { return wo_is(e->o, c); }
static void put_xo(WO *o, const char *k, void *v) { XV x; x.k = v ? XK_OBJ : XK_NULL; x.v.u = (IUnknown *)v; xa_set(o->outer ? (void *)o->outer : wo_def(o), NULL, k, &x); }
static void changed(WO *o, const char *k) { if (o->chg) o->chg(o, k); }

/* ---- hearing of changes in a list of the program's ------------------------------------------------ */
typedef struct OBS { void *const *v; LONG ref; XE *e; void *o; LONGLONG tok; int kind; WO *w; } OBS;        /* kind: 6 + 1 the method that ends it; w: a vector of ours */
static HRESULT WINAPI ob_qi(OBS *t, const GUID *iid, void **out)
{
    static const GUID U = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }, A = { 0x94EA2B94, 0xE9CC, 0x49E0, { 0xC0, 0xFF, 0xEE, 0x64, 0xCA, 0x8F, 0x5B, 0x90 } }; if (!out) return E_POINTER;
    if (!memcmp(iid, &U, 16) || !memcmp(iid, &A, 16) || !memcmp(iid, wrt_iid(WUI "BindableVectorChangedEventHandler"), 16) || !memcmp(iid, wrt_iid(WUI "NotifyCollectionChangedEventHandler"), 16)) { *out = t; InterlockedIncrement(&t->ref); return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI ob_add(OBS *t) { InterlockedIncrement(&t->ref); return 2; }
static ULONG WINAPI ob_rel(OBS *t) { if (InterlockedDecrement(&t->ref) > 0) return 1; wrt_free(t); return 0; }
static HRESULT WINAPI ob_told(OBS *t, void *s, void *a) { XE *e = t->e; (void)s; (void)a; if (e && e->x_) { ((IC *)e->x_)->dirty = 1; it_stale(e); } return S_OK; }
static void *const V_OB[] = { (void *)ob_qi, (void *)ob_add, (void *)ob_rel, (void *)ob_told };
static void ob_end(IC *c)
{
    OBS *t = c->obs; c->obs = NULL; if (!t) return; t->e = NULL;
    if (t->w) { wrt_unlisten(t->w, "VectorChanged", t->tok); wo_rel(t->w); } else if (t->o) { ((HRESULT (WINAPI *)(void *, LONGLONG))VT(t->o)[7])(t->o, t->tok); RELEASE(t->o); }
    ob_rel(t);
}
static void ob_new(XE *e, IC *c, void *src)
{
    OBS *t = (OBS *)wrt_alloc(sizeof *t); WO *w = wo_of(src); static const char *const I[] = { WUI "IBindableObservableVector", WUI "INotifyCollectionChanged" }; int i; if (!t) return;
    t->v = V_OB; t->ref = 1; t->e = e; c->obs = t;
    if (w && w->fin == wv_fin()) { t->w = w; wo_ref(w); t->tok = wrt_listen(w, "VectorChanged", t); return; }
    for (i = 0; i < 2; i++) if (SUCCEEDED(QI(src, wrt_iid(I[i]), &t->o)) && t->o) { if (SUCCEEDED(((HRESULT (WINAPI *)(void *, void *, LONGLONG *))VT(t->o)[6])(t->o, t, &t->tok))) return; RELEASE(t->o); t->o = NULL; }
    { const MIF *m = wm_gen("Windows.Foundation.Collections.IObservableVector`1", "Object"); if (m && SUCCEEDED(QI(src, &m->iid, &t->o)) && t->o) { if (SUCCEEDED(((HRESULT (WINAPI *)(void *, void *, LONGLONG *))VT(t->o)[6])(t->o, t, &t->tok))) return; RELEASE(t->o); t->o = NULL; } }          /* (C++/WinRT's lists have only that) */
}

/* ---- going through any list -------------------------------------------------------------------------- */
typedef void (*EACH)(void *item, void *ctx);
static int each(void *p, EACH fn, void *ctx)                 /* 0: this is no list */
{
    WO *w = wo_of(p); DWORD i; int n; void *v = NULL, *it, *k; const MIF *m; HRESULT hr; static const char *const G[] = { "Windows.Foundation.Collections.IVector`1", "Windows.Foundation.Collections.IVectorView`1" };
    if (w && w->fin == wv_fin() && w->d) { char q = wv_of(w)->t.code; for (i = 0; i < wv_n(w); i++) { it = wv_at(w, i); if (q == 's') { k = NULL; wrt_box_s((HS)it, &k); fn(k, ctx); if (k) RELEASE(k); } else if (q == 'o') fn(it, ctx); } return 1; }
    if (wrt_box_kind(p) == PT_STRING) return 0;
    if (SUCCEEDED(QI(p, wrt_iid(WUI "IBindableVector"), &v)) && v) { n = 0; ((HRESULT (WINAPI *)(void *, int *))VT(v)[7])(v, &n); for (i = 0; i < (DWORD)n; i++) { it = NULL; if (FAILED(((HRESULT (WINAPI *)(void *, DWORD, void **))VT(v)[6])(v, i, &it))) break; fn(it, ctx); if (it) RELEASE(it); } RELEASE(v); return 1; }
    for (i = 0; i < 2; i++) if ((m = wm_gen(G[i], "Object")) != NULL && SUCCEEDED(QI(p, &m->iid, &v)) && v) { DWORD z = 0, j; ((HRESULT (WINAPI *)(void *, DWORD *))VT(v)[7])(v, &z); for (j = 0; j < z; j++) { it = NULL; if (FAILED(((HRESULT (WINAPI *)(void *, DWORD, void **))VT(v)[6])(v, j, &it))) break; fn(it, ctx); if (it) RELEASE(it); } RELEASE(v); return 1; }
    v = NULL; if (FAILED(QI(p, wrt_iid(WUI "IBindableIterable"), &v)) || !v) { m = wm_gen("Windows.Foundation.Collections.IIterable`1", "Object"); if (!m || FAILED(QI(p, &m->iid, &v)) || !v) return 0; }
    k = NULL; hr = ((HRESULT (WINAPI *)(void *, void **))VT(v)[6])(v, &k); RELEASE(v); if (FAILED(hr) || !k) return 1;
    for (i = 0; i < 100000UL; i++) { BYTE has = 0; ((HRESULT (WINAPI *)(void *, BYTE *))VT(k)[7])(k, &has); if (!has) break; it = NULL; ((HRESULT (WINAPI *)(void *, void **))VT(k)[6])(k, &it); fn(it, ctx); if (it) RELEASE(it); ((HRESULT (WINAPI *)(void *, BYTE *))VT(k)[8])(k, &has); }
    RELEASE(k); return 1;
}
typedef struct { WO *list, *grp; int groups; const char *path; void *g; } FILL;         /* grp: for each item the group it begins, or NULL */
static void add(void *it, void *ctx) { FILL *f = (FILL *)ctx; void *g = f->g; f->g = NULL; if (it || 1) { wv_add(f->list, &it); wv_add(f->grp, &g); } }
static void group(void *it, void *ctx)
{
    FILL *f = (FILL *)ctx; void *in = NULL; f->g = it; if (f->path && f->path[0]) { char b[100]; wrt_ncpy(b, f->path, sizeof b); if (FAILED(xa_member(it, b, 0, &in))) in = NULL; }
    if (!each(in ? in : it, add, f)) add(it, f); if (in) RELEASE(in); f->g = NULL;
}

/* ---- the control ------------------------------------------------------------------------------------------ */
static IC *ic(XE *e) { IC *c = (IC *)e->x_; if (!c && (c = (IC *)wrt_alloc(sizeof *c)) != NULL) { c->sel = -1; c->dirty = 1; e->x_ = c; } return c; }
static void boxes_free(IC *c) { DWORD i; for (i = 0; i < c->n; i++) { if (c->box && c->box[i]) { WO *w = wo_inner(c->box[i]); if (w) wrt_put_i(w, "*own", 0); RELEASE(c->box[i]); } if (c->head && c->head[i]) RELEASE(c->head[i]); } wrt_free(c->box); wrt_free(c->head); wrt_free(c->on); c->box = c->head = NULL; c->on = NULL; }
void it_free(XE *e) { IC *c = (IC *)e->x_; if (!c) return; ob_end(c); boxes_free(c); wo_rel(c->list); wo_rel(c->panel); e->x_ = NULL; wrt_free(c); }
static XE *owner_of(XE *e) { XE *q = e; void *p; while (q && q->type != ET_ITEMS) { if (q->type == ET_ITEM && (p = (void *)wrt_get_i(q->o, "*own", 0)) != NULL) return (XE *)p; q = q->up; } return q; }
XE *it_owner(XE *e) { return owner_of(e); }
void it_stale(XE *e) { IC *c = (IC *)e->x_; if (!c) return; if (c->pres) xe_dirty(c->pres); xe_dirty(e); }
static int one(XE *e) { return is(e, WUC "Pivot") || is(e, WUC "FlipView"); }          /* shows only the one that is selected */
static const char *boxclass(XE *e)
{
    static const char *const T[][2] = { { WUC "ListView", WUC "ListViewItem" }, { WUC "GridView", WUC "GridViewItem" }, { WUC "ListBox", WUC "ListBoxItem" }, { WUC "ComboBox", WUC "ComboBoxItem" }, { WUC "FlipView", WUC "FlipViewItem" }, { WUC "Pivot", WUC "PivotItem" } }; int i;
    for (i = 0; i < 6; i++) if (is(e, T[i][0])) return T[i][1]; return WUC "ContentPresenter";
}
static int own_box(XE *e, void *item) { XE *k = item ? xe_from(item) : NULL; const char *c; if (!k) return 0; c = boxclass(e); return !strcmp(c, WUC "ContentPresenter") ? 1 : wo_is(k->o, c); }
static void prepare(XE *e, void *box, void *item)            /* what PrepareContainerForItemOverride does by itself */
{
    WO *w = wo_inner(box), *t, *o = e->o; void *s, *p; HS h; UINT L; if (!w) return;
    if (!wrt_prop(w, "Style") && !is(e, WUC "Pivot")) {
        if ((s = wrt_get_o(o, "ItemContainerStyle")) != NULL) put_xo(w, "Style", s);
        else if ((s = wrt_get_o(o, "ItemContainerStyleSelector")) != NULL && SUCCEEDED(QI(s, wrt_iid(WUC "IStyleSelectorOverrides"), &p)) && p) { s = NULL; ((HRESULT (WINAPI *)(void *, void *, void *, void **))VT(p)[6])(p, item, box, &s); RELEASE(p); if (s) { put_xo(w, "Style", s); RELEASE(s); } }
    }
    if (box == item || wo_inner(item) == w) return;
    s = wrt_get_o(o, "ItemTemplate"); if (s) ADDREF(s); else if ((p = wrt_get_o(o, "ItemTemplateSelector")) != NULL) s = xa_select(p, item, box);
    if (s) { put_xo(w, "ContentTemplate", s); RELEASE(s); }
    h = wrt_get_s(o, "DisplayMemberPath"); hs_raw(h, &L);
    if (L && (t = wo_new(WUX "Data.Binding")) != NULL) { XV v; WO *pp = wo_new(WUX "PropertyPath"); if (pp) { wrt_put_s(pp, "Path", h); wrt_put_own(t, "Path", pp); } wrt_put_o(t, "Source", item); v.k = XK_NULL; xt_bind(xe_of(w), box, NULL, "Content", t, NULL); wo_rel(t); (void)v; } else put_xo(w, "Content", item);
    put_xo(w, "DataContext", item);
}
static void *box_new(XE *e) { WO *b = wo_new(boxclass(e)); void *r = NULL; if (b) wo_out(b, &r); return r; }
static void mark(XE *e, IC *c, DWORD i) { XE *k = c->box && i < c->n && c->box[i] ? xe_from(c->box[i]) : NULL; BYTE on = (BYTE)(c->on && i < c->n && c->on[i]); if (!k || k->sel == on) return; k->sel = on; wrt_put(k->o, "IsSelected", 'b', &on, 1); changed(k->o, "IsSelected"); xt_looks(k, 1); (void)e; }
static void box_for(XE *e, IC *c, DWORD i)
{
    void *item = wv_at(c->list, i), *b = NULL, *ov = NULL; BYTE own = 0; WO *w; if (c->box[i]) return;
    if (e->o->outer) ov = wo_over(e->o, WUC "IItemsControlOverrides");
    if (ov) { if (FAILED(((HRESULT (WINAPI *)(void *, void *, BYTE *))VT(ov)[6])(ov, item, &own))) own = 0; if (!own) ((HRESULT (WINAPI *)(void *, void **))VT(ov)[7])(ov, &b); } else own = (BYTE)own_box(e, item);
    if (own) { b = item; ADDREF(b); } else if (!b) b = box_new(e);
    if (!b) { if (ov) RELEASE(ov); return; }
    c->box[i] = b; if ((w = wo_inner(b)) != NULL) { wrt_put_i(w, "*own", (int)e); wrt_put_i(w, "*at", (int)i); }
    if (ov) { ((HRESULT (WINAPI *)(void *, void *, void *))VT(ov)[9])(ov, b, item); RELEASE(ov); } else prepare(e, b, item);
    mark(e, c, i);
    if (wrt_has(e->o, "ContainerContentChanging")) { WO *a = xa_args(WUC "ContainerContentChangingEventArgs", NULL); if (a) { wrt_put_o(a, "Item", item); wrt_put_o(a, "ItemContainer", b); wrt_put_i(a, "ItemIndex", (int)i); wrt_fire(e->o, "ContainerContentChanging", mee(e), wo_def(a)); wo_rel(a); } }
}
static void *header_for(XE *e, void *g)                      /* above a group's first item */
{
    WO *v = wo_of(wrt_get_o(e->o, "GroupStyle")), *s = v && wv_n(v) ? wo_inner(wv_at(v, 0)) : NULL, *h = wo_new(is(e, WUC "GridView") ? WUC "GridViewHeaderItem" : is(e, WUC "ListView") ? WUC "ListViewHeaderItem" : WUC "ContentControl"); void *t, *r = NULL; if (!h) return NULL;
    if (s && (t = wrt_get_o(s, "HeaderContainerStyle")) != NULL) put_xo(h, "Style", t); if (s && (t = wrt_get_o(s, "HeaderTemplate")) != NULL) put_xo(h, "ContentTemplate", t); else if (s && (t = wrt_get_o(s, "HeaderTemplateSelector")) != NULL && (t = xa_select(t, g, wo_def(h))) != NULL) { put_xo(h, "ContentTemplate", t); RELEASE(t); }
    put_xo(h, "Content", g); put_xo(h, "DataContext", g); wo_out(h, &r); return r;
}
static WO *panel_for(XE *e)
{
    WO *t = wo_inner(wrt_get_o(e->o, "ItemsPanel")), *r = NULL; XTC x; void *p = NULL; if (one(e)) return wo_new(WUC "Grid");
    if (t && xb_has(t)) { x.tp = NULL; x.scope = e->o; if (SUCCEEDED(xb_template(t, &x, NULL, &p)) && p) { r = wo_inner(p); if (r && r->outer) return r; if (r) return r; RELEASE(p); } }
    return wo_new(is(e, WUC "GridView") ? WUC "ItemsWrapGrid" : is(e, WUC "ListView") ? WUC "ItemsStackPanel" : WUC "StackPanel");
}
static void fill(XE *e, IC *c)                               /* the containers that are made, into the panel */
{
    WO *v; WVEC *q; void (*was)(WO *, int, DWORD); DWORD i; void *u = NULL; if (!c->panel) return;
    if (!wrt_prop(c->panel, "Children")) { xa_get(wo_def(c->panel), NULL, "Children", &u); if (u) RELEASE(u); } if ((v = wo_of(wrt_get_o(c->panel, "Children"))) == NULL || (q = wv_of(v)) == NULL) return;
    was = q->changed; q->changed = NULL; wv_clear(v);
    if (one(e)) { if (c->sel >= 0 && (DWORD)c->sel < c->n) { box_for(e, c, (DWORD)c->sel); if (c->box[c->sel]) { void *p = xe_me(xe_from(c->box[c->sel])); wv_add(v, &p); } } }
    else for (i = 0; i < c->made && i < c->n; i++) { XE *k; void *p; box_for(e, c, i); if (c->head && c->head[i] && (k = xe_from(c->head[i])) != NULL) { p = xe_me(k); wv_add(v, &p); } if (c->box[i] && (k = xe_from(c->box[i])) != NULL) { p = xe_me(k); wv_add(v, &p); } }
    q->changed = was; { XE *k = xe_of(c->panel); if (k) xe_kids(k); }
}
static int index_of(IC *c, void *item)
{
    DWORD i; void *a = NULL, *b = NULL; int r = -1; HS s = NULL, t; static const GUID U = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }; if (!item || !c->list) return -1;
    QI(item, &U, &a); if (wrt_box_kind(item) == PT_STRING) wrt_unbox(item, PT_STRING, &s);
    for (i = 0; i < c->n && r < 0; i++) { void *p = wv_at(c->list, i); if (!p) continue; if (p == item) { r = (int)i; break; } b = NULL; QI(p, &U, &b); if (b == a) r = (int)i; if (b) RELEASE(b); if (r < 0 && s && wrt_box_kind(p) == PT_STRING) { t = NULL; wrt_unbox(p, PT_STRING, &t); if (hs_same(s, t)) r = (int)i; hs_del(t); } }
    if (a) RELEASE(a); hs_del(s); return r;
}
static void combo(XE *e, IC *c)                              /* what a closed ComboBox shows */
{
    XE *p; void *item = c->list && c->sel >= 0 && (DWORD)c->sel < c->n ? wv_at(c->list, (DWORD)c->sel) : NULL, *t; WO *cp = wo_part(e, "ContentPresenter"), *ph = wo_part(e, "PlaceholderTextBlock"), *w; if (!cp || (p = xe_of(cp)) == NULL) return;
    t = wrt_get_o(e->o, "ItemTemplate"); if (t) ADDREF(t); else if (wrt_get_o(e->o, "ItemTemplateSelector") && item) t = xa_select(wrt_get_o(e->o, "ItemTemplateSelector"), item, mee(e));
    if (item && own_box(e, item) && (w = wo_inner(item)) != NULL) { item = wrt_get_o(w, "Content"); if (item && xe_from(item)) { char b[200]; int n = 0; HS h; void *s = NULL; n = xe_text(xe_from(item), b, sizeof b); (void)n; h = hs_a(b); wrt_box_s(h, &s); hs_del(h); put_xo(cp, "Content", s); if (s) RELEASE(s); if (t) RELEASE(t); if (ph) wrt_put_i(ph, "Visibility", 1); wrt_put_o(e->o, "SelectionBoxItem", s); return; } }
    wrt_put_o(e->o, "SelectionBoxItem", item); wrt_put_o(e->o, "SelectionBoxItemTemplate", t); put_xo(cp, "ContentTemplate", item ? t : NULL);
    { HS h = wrt_get_s(e->o, "DisplayMemberPath"); UINT L; hs_raw(h, &L); if (L && item) { char b[100]; void *v = NULL; hs_to_a(h, b, sizeof b); if (SUCCEEDED(xa_member(item, b, 0, &v)) && v) { put_xo(cp, "Content", v); RELEASE(v); item = NULL; h = NULL; } else put_xo(cp, "Content", item); } else if (!item && !ph && wrt_get_s(e->o, "PlaceholderText")) { void *s = NULL; wrt_box_s(wrt_get_s(e->o, "PlaceholderText"), &s); put_xo(cp, "Content", s); if (s) RELEASE(s); } else put_xo(cp, "Content", item); }
    if (item) put_xo(cp, "DataContext", item); if (ph) { wrt_put_i(ph, "Visibility", c->sel >= 0 ? 1 : 0); changed(ph, "Visibility"); } if (t) RELEASE(t);
}
static void headers(XE *e, IC *c)                            /* the row of a Pivot's headers */
{
    WO *h = wo_part(e, "Header"), *v; WVEC *q; void (*was)(WO *, int, DWORD); DWORD i; void *u = NULL; WO *s2 = NULL; if (!h || !is(e, WUC "Pivot")) return; (void)s2;
    if (!wrt_prop(h, "Children")) { xa_get(wo_def(h), NULL, "Children", &u); if (u) RELEASE(u); } if ((v = wo_of(wrt_get_o(h, "Children"))) == NULL || (q = wv_of(v)) == NULL) return;
    was = q->changed; q->changed = NULL; wv_clear(v);
    for (i = 0; i < c->n; i++) {
        WO *b = wo_new(WUC "Primitives.PivotHeaderItem"), *pi; void *p, *t, *x; if (!b) break; if ((b->c == NULL)) { wo_rel(b); break; }
        box_for(e, c, i); pi = c->box[i] ? wo_inner(c->box[i]) : NULL; p = pi && own_box(e, wv_at(c->list, i)) ? wrt_get_o(pi, "Header") : wv_at(c->list, i); if ((t = wrt_get_o(e->o, "HeaderTemplate")) != NULL) put_xo(b, "ContentTemplate", t);
        put_xo(b, "Content", p); put_xo(b, "DataContext", p && !xe_from(p) ? p : NULL); if (!p || xe_from(p)) { WP *z = wrt_prop(b, "DataContext"); if (z) z->code = 0; } wrt_put_i(b, "*own", (int)e); wrt_put_i(b, "*at", (int)i); { XE *k = xe_of(b); if (k) k->sel = (BYTE)((int)i == c->sel); } x = wo_def(b); wv_add(v, &x); wo_rel(b);
    }
    q->changed = was; { XE *k = xe_of(h); if (k) xe_kids(k); }
}
static void selected(XE *e, IC *c, int was, void *old)       /* the properties are set, the handlers called */
{
    WO *a, *x, *y; void *now = c->list && c->sel >= 0 && (DWORD)c->sel < c->n ? wv_at(c->list, (DWORD)c->sel) : NULL; HS vp; UINT L; void *val = NULL;
    c->busy++; wrt_put_i(e->o, "SelectedIndex", c->sel); wrt_put_o(e->o, "SelectedItem", now); vp = wrt_get_s(e->o, "SelectedValuePath"); hs_raw(vp, &L); if (L && now) { char b[100]; hs_to_a(vp, b, sizeof b); xa_member(now, b, 0, &val); wrt_put_o(e->o, "SelectedValue", val); if (val) RELEASE(val); } else wrt_put_o(e->o, "SelectedValue", now);
    changed(e->o, "SelectedIndex"); changed(e->o, "SelectedItem"); changed(e->o, "SelectedValue"); c->busy--;
    if (is(e, WUC "ComboBox")) combo(e, c); if (one(e)) { fill(e, c); headers(e, c); } if (wo_is(e->o, WUC "Pivot") || is(e, WUC "FlipView")) xe_dirty(e);
    if (was == c->sel && old == now) return;
    if ((a = xa_args(WUC "SelectionChangedEventArgs", mee(e))) != NULL) { x = wv_new("Object"); y = wv_new("Object"); if (now && x) wv_add(x, &now); if (old && y) wv_add(y, &old); wrt_put_own(a, "AddedItems", x); wrt_put_own(a, "RemovedItems", y); wrt_fire(e->o, "SelectionChanged", mee(e), wo_def(a)); wo_rel(a); }
}
static void picked(IC *c, WO *o)                             /* SelectedItems */
{ WO *v; DWORD i; WVEC *q; void (*was)(WO *, int, DWORD); void *u = NULL; if (!wrt_prop(o, "SelectedItems")) { if (!wo_is(o, WUC "ListViewBase") && !wo_is(o, WUC "ListBox")) return; xa_get(wo_def(o), NULL, "SelectedItems", &u); if (u) RELEASE(u); } if ((v = wo_of(wrt_get_o(o, "SelectedItems"))) == NULL || (q = wv_of(v)) == NULL) return; was = q->changed; q->changed = NULL; wv_clear(v); for (i = 0; i < c->n; i++) if (c->on && c->on[i]) { void *p = wv_at(c->list, i); wv_add(v, &p); } q->changed = was; }
static void choose(XE *e, IC *c, int i)                      /* only this one; -1: none */
{
    int was = c->sel; DWORD k; void *old = c->list && was >= 0 && (DWORD)was < c->n ? wv_at(c->list, (DWORD)was) : NULL; if (i >= (int)c->n) i = -1; if (i == was) return; if (old) ADDREF(old);
    if (c->on) memset(c->on, 0, c->n); c->sel = i; if (i >= 0 && c->on) c->on[i] = 1; for (k = 0; k < c->n; k++) mark(e, c, k); picked(c, e->o); selected(e, c, was, old); if (old) RELEASE(old);
}
static void refresh(XE *e, IC *c)                            /* the list anew; containers of items that stay are kept */
{
    void *src = wrt_get_o(e->o, "ItemsSource"); WO *old = c->list, *cvs, *gl; void **ob = c->box, *was = NULL; DWORD on = c->n, i, k, made; FILL f; char path[100]; int s;
    c->dirty = 0; ob_end(c); memset(&f, 0, sizeof f); f.list = wv_new("Object"); f.grp = gl = wv_new("Object"); if (!f.list || !gl) return;
    if (c->sel >= 0 && old && (DWORD)c->sel < on && (was = wv_at(old, (DWORD)c->sel)) != NULL) ADDREF(was);
    if (src && (cvs = wo_of(src)) != NULL && cvs->c && !strcmp(NM(cvs->c->name), WUX "Data.CollectionViewSource")) { WO *pp = wo_of(wrt_get_o(cvs, "ItemsPath")); src = wrt_get_o(cvs, "Source"); if (pp) { hs_to_a(wrt_get_s(pp, "Path"), path, sizeof path); f.path = path; } if (wrt_get_i(cvs, "IsSourceGrouped", 0)) f.groups = 1; }
    if (src) { ob_new(e, c, src); if (!each(src, f.groups ? group : add, &f)) wrt_once("an ItemsSource that cannot be read:", e->o->c ? NM(e->o->c->name) : ""); } else if ((cvs = wo_of(wrt_get_o(e->o, "Items"))) != NULL) each(wo_def(cvs), add, &f);
    c->list = f.list; c->n = wv_n(f.list); c->box = (void **)wrt_alloc((c->n + 1) * sizeof(void *)); wrt_free(c->on); c->on = (BYTE *)wrt_alloc(c->n + 1);
    for (i = 0; i < c->n && ob; i++) { void *p = wv_at(c->list, i); if (i < on && wv_at(old, i) == p) k = i; else for (k = 0; k < on; k++) if (ob[k] && wv_at(old, k) == p) break; if (k < on && ob[k]) { WO *w; c->box[i] = ob[k]; ob[k] = NULL; if ((w = wo_inner(c->box[i])) != NULL) wrt_put_i(w, "*at", (int)i); } }
    if (ob) { for (i = 0; i < on; i++) if (ob[i]) { WO *w = wo_inner(ob[i]); if (w) wrt_put_i(w, "*own", 0); RELEASE(ob[i]); } wrt_free(ob); }
    if (c->head) { for (i = 0; i < on; i++) if (c->head[i]) RELEASE(c->head[i]); wrt_free(c->head); c->head = NULL; }
    if (f.groups && (c->head = (void **)wrt_alloc((c->n + 1) * sizeof(void *))) != NULL) for (i = 0; i < c->n; i++) { void *g = wv_at(gl, i); if (g) c->head[i] = header_for(e, g); }
    made = c->made; if (made < FIRST) made = FIRST; c->made = made; wo_rel(old); wo_rel(gl);
    /* what was selected stays selected; at the beginning: what the program has asked for */
    s = was ? index_of(c, was) : -1; if (s < 0 && !was && c->n) { int a = wrt_get_i(e->o, "SelectedIndex", -1); void *it = wrt_get_o(e->o, "SelectedItem"); if (it && (s = index_of(c, it)) < 0) s = a; else if (!it) s = a; if (s >= (int)c->n) s = -1; }
    if (s < 0 && c->n && one(e)) s = 0;
    if (was || c->n) { int ws = c->sel; c->sel = s; if (s >= 0 && c->on) c->on[s] = 1; for (i = 0; i < c->n; i++) mark(e, c, i); picked(c, e->o); if (ws != s || (one(e) || is(e, WUC "ComboBox"))) { void *now = s >= 0 ? wv_at(c->list, (DWORD)s) : NULL; if (now == was) ws = s; selected(e, c, ws, was); } }
    if (was) RELEASE(was);
    if (wrt_tracing) wrt_log("%s: %lu items, %d selected", e->o->c ? NM(e->o->c->name) : "?", c->n, c->sel);
}
void it_fresh(XE *p)                                         /* an ItemsPresenter is about to be measured: is all there? */
{
    XE *e = owner_of(p); IC *c; int again; if (!e || (c = ic(e)) == NULL) return; again = c->dirty || c->pres != p || !c->panel;
    if (c->pres != p) { c->pres = p; wo_rel(c->panel); c->panel = NULL; }
    if (is(e, WUC "ListViewBase")) { static const char *const H[] = { "Header", "HeaderTemplate", "*hdr", "Footer", "FooterTemplate", "*ftr" }; int i; void *h; for (i = 0; i < 6; i += 3) if ((h = wrt_get_o(e->o, H[i])) != NULL && !wrt_get_o(p->o, H[i + 2])) { WO *cp = wo_new(WUC "ContentPresenter"); if (cp) { put_xo(cp, "ContentTemplate", wrt_get_o(e->o, H[i + 1])); put_xo(cp, "Content", h); wrt_put_own(p->o, H[i + 2], cp); xe_kids(p); } } }
    if (!c->panel) { c->panel = panel_for(e); if (c->panel) { wrt_put_i(c->panel, "*items", (int)e); wrt_put_o(p->o, "*panel", wo_def(c->panel)); wrt_put_o(e->o, "ItemsPanelRoot", wo_def(c->panel)); } xe_kids(p); }
    if (c->dirty) refresh(e, c); if (again) { fill(e, c); headers(e, c); xt_sync(p, e->ctx); }
}
void it_ready(XE *e) { IC *c; if (e->type != ET_ITEMS || (c = ic(e)) == NULL) return; if (c->dirty && (is(e, WUC "ComboBox") || !c->pres)) refresh(e, c); if (is(e, WUC "ComboBox")) combo(e, c); }          /* (a closed ComboBox: its list is not measured, but it shows what is selected) */
int it_more(XE *s)                                           /* a ScrollViewer has been scrolled near its end: 1 more containers */
{
    XE *k; for (k = s->kid; k; k = k->kid) if (k->type == ET_IPRES) { XE *e = owner_of(k); IC *c = e ? (IC *)e->x_ : NULL; if (!c || c->made >= c->n) return 0; if (s->sy + 2 * s->h < s->my && s->sx + 2 * s->w < s->mx + s->w + 1) return 0; c->made += FIRST; fill(e, c); xt_sync(k, e->ctx); xe_dirty(k); return 1; }
    return 0;
}
void it_into(XE *k)                                          /* whatever scrolls around it is moved so that it is seen */
{
    XE *s; float x, y, sx, sy; for (s = k->up; s; s = s->up) if (s->type == ET_SCROLL) {
        xe_where(k, &x, &y); xe_where(s, &sx, &sy); y -= sy; x -= sx; if (y < 0) s->sy += y; else if (y + k->h > s->h) s->sy += k->h > s->h ? y : y + k->h - s->h; if (x < 0) s->sx += x; else if (x + k->w > s->w) s->sx += k->w > s->w ? x : x + k->w - s->w;
        if (s->sy > s->my) s->sy = s->my; if (s->sy < 0) s->sy = 0; if (s->sx > s->mx) s->sx = s->mx; if (s->sx < 0) s->sx = 0; xe_dirty(s);
    }
}
void it_show(XE *e, int i)                                   /* ScrollIntoView */
{
    IC *c = (IC *)e->x_; XE *k; if (!c || i < 0 || (DWORD)i >= c->n) return;
    if ((DWORD)i >= c->made) { c->made = i + FIRST; if (c->panel) { fill(e, c); xe_dirty(e); } } { XW *w = xe_win(e); if (w) xw_layout(w); } if (!c->box[i] || (k = xe_from(c->box[i])) == NULL || !k->up) return;
    it_into(k);
}

/* ---- properties and clicks --------------------------------------------------------------------------------------- */
void it_prop(XE *e, const char *k)                           /* a property of an ItemsControl has been set */
{
    IC *c = ic(e); if (!c || c->busy) return;
    if (!strcmp(k, "Items") || !strcmp(k, "Children") || !strcmp(k, "ItemsSource")) { c->dirty = 1; it_stale(e); if (is(e, WUC "ComboBox") && e->live) it_ready(e); return; }
    if (!strcmp(k, "ItemTemplate") || !strcmp(k, "ItemTemplateSelector") || !strcmp(k, "ItemContainerStyle") || !strcmp(k, "ItemContainerStyleSelector") || !strcmp(k, "DisplayMemberPath")) { if (c->box) { DWORD i; for (i = 0; i < c->n; i++) if (c->box[i]) { RELEASE(c->box[i]); c->box[i] = NULL; } if (c->panel) fill(e, c); it_stale(e); } return; }
    if (!strcmp(k, "ItemsPanel")) { wo_rel(c->panel); c->panel = NULL; it_stale(e); return; }
    if (!strcmp(k, "SelectedIndex")) { if (c->list && !c->dirty) choose(e, c, wrt_get_i(e->o, k, -1)); return; }
    if (!strcmp(k, "SelectedItem")) { void *p = wrt_get_o(e->o, k); int i; if (!c->list || c->dirty) { if (!p) wrt_put_i(e->o, "SelectedIndex", -1); return; } i = index_of(c, p); choose(e, c, i); return; }
    if (!strcmp(k, "SelectedValue")) { void *p = wrt_get_o(e->o, k), *v; HS vp = wrt_get_s(e->o, "SelectedValuePath"); UINT L; DWORD i; char b[100]; hs_raw(vp, &L); if (!c->list || c->dirty) return; if (!L) { choose(e, c, index_of(c, p)); return; } hs_to_a(vp, b, sizeof b); for (i = 0; i < c->n; i++) { v = NULL; if (SUCCEEDED(xa_member(wv_at(c->list, i), b, 0, &v)) && v) { double x, y; HS s = NULL, t = NULL; int same = v == p || (wrt_unbox(v, PT_F8, &x) > 0 && p && wrt_unbox(p, PT_F8, &y) > 0 && x == y); if (!same && wrt_box_kind(v) == PT_STRING && p && wrt_box_kind(p) == PT_STRING) { wrt_unbox(v, PT_STRING, &s); wrt_unbox(p, PT_STRING, &t); same = hs_same(s, t); hs_del(s); hs_del(t); } RELEASE(v); if (same) { choose(e, c, (int)i); return; } } } return; }
    if (!strcmp(k, "IsDropDownOpen")) { WO *p = wo_part(e, "Popup"), *a; int on = wrt_get_i(e->o, k, 0); if (p) { WO *b; double max = wrt_get_d(e->o, "MaxDropDownHeight", 400); if (on && (b = wo_inner(wrt_get_o(p, "Child"))) != NULL) { XE *w = xe_of(b); if (w && !(max > 1e9) && max == max) { wrt_put_d(b, "MaxHeight", max); } wrt_put_d(b, "MinWidth", e->w); } wrt_put_i(p, "*below", (int)e); wrt_put_i(p, "IsLightDismissEnabled", 1); { BYTE y = (BYTE)on; wrt_put(p, "IsOpen", 'b', &y, 1); } changed(p, "IsOpen"); }
        if (on && c->sel >= 0) it_show(e, c->sel); xt_goto_a(e, on ? "Opened" : "Closed"); a = wo_new(WUX "RoutedEventArgs"); wrt_fire(e->o, on ? "DropDownOpened" : "DropDownClosed", mee(e), a ? wo_def(a) : NULL); wo_rel(a); return; }
}
static void item_click(XE *e, IC *c, DWORD i)
{ WO *a; if (!wrt_has(e->o, "ItemClick") || (a = xa_args(WUC "ItemClickEventArgs", c->box[i])) == NULL) return; wrt_put_o(a, "ClickedItem", wv_at(c->list, i)); wrt_fire(e->o, "ItemClick", mee(e), wo_def(a)); wo_rel(a); }
int it_click(XE *b)                                          /* a container has been clicked; 1: it was one */
{
    XE *e = (XE *)wrt_get_i(b->o, "*own", 0); IC *c; int i, m, ctrl = GetKeyState(VK_CONTROL) < 0; if (!e || (c = (IC *)e->x_) == NULL) return 0; i = wrt_get_i(b->o, "*at", -1); if (i < 0 || (DWORD)i >= c->n) return 0;
    wo_ref(e->o);
    if (is(e, WUC "ListViewBase")) {
        m = wrt_get_i(e->o, "SelectionMode", 1); if (wrt_get_i(e->o, "IsItemClickEnabled", 0)) item_click(e, c, (DWORD)i); c = (IC *)e->x_;
        if (c && m == 1) choose(e, c, ctrl && c->sel == i ? -1 : i); else if (c && m > 1) { int was = c->sel; if (m == 3 && !ctrl) choose(e, c, i); else if ((DWORD)i < c->n) { void *old = NULL; c->on[i] = (BYTE)!c->on[i]; mark(e, c, (DWORD)i); if (c->on[i] && c->sel < 0) c->sel = i; else if (!c->on[i] && c->sel == i) { DWORD k; c->sel = -1; for (k = 0; k < c->n; k++) if (c->on[k]) { c->sel = (int)k; break; } } picked(c, e->o); old = c->on[i] ? NULL : wv_at(c->list, (DWORD)i); { WO *a = xa_args(WUC "SelectionChangedEventArgs", mee(e)), *x = wv_new("Object"), *y = wv_new("Object"); void *now = c->on[i] ? wv_at(c->list, (DWORD)i) : NULL; c->busy++; wrt_put_i(e->o, "SelectedIndex", c->sel); wrt_put_o(e->o, "SelectedItem", c->sel >= 0 ? wv_at(c->list, (DWORD)c->sel) : NULL); changed(e->o, "SelectedIndex"); changed(e->o, "SelectedItem"); c->busy--; if (now) wv_add(x, &now); if (old) wv_add(y, &old); if (a) { wrt_put_own(a, "AddedItems", x); wrt_put_own(a, "RemovedItems", y); wrt_fire(e->o, "SelectionChanged", mee(e), wo_def(a)); wo_rel(a); } } } (void)was; }
    } else if (is(e, WUC "ListBox") && wrt_get_i(e->o, "SelectionMode", 0) == 1) { c->on[i] = (BYTE)!c->on[i]; mark(e, c, (DWORD)i); picked(c, e->o); selected(e, c, -2, NULL); }
    else { choose(e, c, i); if (is(e, WUC "ComboBox")) { BYTE no = 0; wrt_put(e->o, "IsDropDownOpen", 'b', &no, 1); changed(e->o, "IsDropDownOpen"); } }
    wo_rel(e->o); return 1;
}
int it_key(XE *e, int vk)                                    /* arrows in a list, or in what has the focus there; 1: taken */
{
    XE *o = e->type == ET_ITEMS ? e : owner_of(e); IC *c; int i, n, side; if (!o || (c = (IC *)o->x_) == NULL || !c->n || (GetKeyState(VK_MENU) < 0 && vk == VK_F4)) return 0; side = is(o, WUC "Pivot") || is(o, WUC "FlipView");
    i = c->sel < 0 && e->type == ET_ITEM ? wrt_get_i(e->o, "*at", c->sel) : c->sel; n = (int)c->n;
    if ((vk == VK_RETURN || vk == VK_SPACE) && e->type == ET_ITEM) return it_click(e);
    if (is(o, WUC "ComboBox") && (vk == VK_RETURN || vk == VK_SPACE || vk == VK_F4)) { BYTE y = (BYTE)!wrt_get_i(o->o, "IsDropDownOpen", 0); wrt_put(o->o, "IsDropDownOpen", 'b', &y, 1); changed(o->o, "IsDropDownOpen"); return 1; }
    if (vk == (side ? VK_RIGHT : VK_DOWN)) i++; else if (vk == (side ? VK_LEFT : VK_UP)) i--; else if (vk == VK_HOME) i = 0; else if (vk == VK_END) i = n - 1; else return 0;
    if (i < 0 || i >= n) return 1; if (!is(o, WUC "ListViewBase") || wrt_get_i(o->o, "SelectionMode", 1)) choose(o, c, i); it_show(o, i); return 1;
}

/* ---- Popup and flyouts ---------------------------------------------------------------------------------------------- */
XE *pop_loose[16]; static int g_open;                        /* popups that are in no page's tree: "up" is the element they were opened at */
static void event(WO *o, const char *ev) { WO *a; if (wrt_has(o, ev) && (a = wo_new(WUX "RoutedEventArgs")) != NULL) { wrt_fire(o, ev, o->outer ? (void *)o->outer : wo_def(o), wo_def(a)); wo_rel(a); } }
static void set_open(WO *p, int on) { BYTE y = (BYTE)on; if (wrt_get_i(p, "IsOpen", 0) == on) return; wrt_put(p, "IsOpen", 'b', &y, 1); changed(p, "IsOpen"); }
void pop_prop(XE *e)                                         /* IsOpen has been set */
{
    int on = xe_b(e, "IsOpen", 0), i; XW *w; if ((e->nx != 0) == on) return;
    if (on) { e->nx = ++g_open; if (!e->up) { for (i = 0; i < 16 && pop_loose[i]; i++) ; if (i < 16) { pop_loose[i] = e; wo_ref(e->o); } if ((w = xw_for(e->o)) != NULL && w->root) e->up = w->root; e->tab = 0; } xe_kids(e); { XE *q = e->up; void *c = NULL; for (; q && !c; q = q->up) c = wrt_get_o(q->o, "DataContext"); xt_sync(e, c); } if ((w = xe_win(e)) != NULL) xw_dirty(w); event(e->o, "Opened"); }
    else { WO *f; if ((w = xe_win(e)) != NULL) xw_dirty(w); e->nx = 0; xe_kids(e); wo_ref(e->o); f = wo_of(wrt_get_o(e->o, "*fly")); if (f) wo_ref(f); for (i = 0; i < 16; i++) if (pop_loose[i] == e) { pop_loose[i] = NULL; e->up = NULL; wo_rel(e->o); } event(e->o, "Closed"); if ((XE *)wrt_get_i(e->o, "*below", 0) != NULL) { XE *b = (XE *)wrt_get_i(e->o, "*below", 0); if (b->type == ET_ITEMS && wrt_get_i(b->o, "IsDropDownOpen", 0)) { BYTE no = 0; wrt_put(b->o, "IsDropDownOpen", 'b', &no, 1); changed(b->o, "IsDropDownOpen"); } } if (f) { wrt_put_o(f, "*pop", NULL); wrt_put_i(f, "IsOpen", 0); event(f, "Closed"); wo_rel(f); } wo_rel(e->o); }
}
static void list(XE *e, XE **a, int *n) { XE *k; if (!xe_seen(e)) return; if (e->type == ET_POPUP && e->nx && *n < 16) a[(*n)++] = e; for (k = e->kid; k; k = k->next) list(k, a, n); }
int pop_all(XW *w, XE **a)                                   /* the open ones, the last opened at the end (16) */
{
    int n = 0, i, j; XE *t; if (!g_open) return 0; if (w->root) list(w->root, a, &n); for (i = 0; i < 16; i++) if (pop_loose[i] && n < 16 && xe_win(pop_loose[i]) == w) { for (j = 0; j < n && a[j] != pop_loose[i]; j++) ; if (j == n) list(pop_loose[i], a, &n); }
    for (i = 1; i < n; i++) for (j = i; j > 0 && a[j - 1]->nx > a[j]->nx; j--) { t = a[j]; a[j] = a[j - 1]; a[j - 1] = t; } return n;
}
void pop_gone(XE *e) { int i; for (i = 0; i < 16; i++) if (pop_loose[i] && pop_loose[i]->up == e) pop_loose[i]->up = NULL; }
void pop_place(XW *w, XE *e)                                 /* measured and put in its place */
{
    XE *k = e->kid; float x, y, px, py, L = 0, T = 0, W = w->w, H = w->h; XE *at = (XE *)wrt_get_i(e->o, "*below", 0); int pl = wrt_get_i(e->o, "*place", 1); double hx = xe_d(e, "HorizontalOffset", 0), hy = xe_d(e, "VerticalOffset", 0); if (!k) return; if (!wrt_get_i(e->o, "*full", 0)) isle_room(w, &L, &T, &W, &H);         /* (an island's may lie anywhere on the screen) */
    xe_measure(k, 1e30f, 1e30f); if (k->dh > H - T || k->dw > W - L) xe_measure(k, k->dw > W - L ? W - L : k->dw, k->dh > H - T ? H - T : k->dh); e->x = e->y = 0; e->w = e->h = 0; xe_where(e, &px, &py);
    if (wrt_get_i(e->o, "*full", 0)) { xe_measure(k, W, H); xe_arrange(k, -px, -py, W, H); return; }
    if (at) {                                                /* beside an element: where there is room */
        xe_where(at, &x, &y); if (wrt_get_i(e->o, "*pt", 0)) { FPOINT q; q.x = q.y = 0; wrt_get(e->o, "*pos", &q, 8); x += q.x; y += q.y; }
        else if (at->type == ET_ITEMS) { y += at->h; if (y + k->dh > H && y - at->h - k->dh >= T) y -= at->h + k->dh; }
        else if (pl == 4) { x = L + (W - L - k->dw) / 2; y = T + (H - T - k->dh) / 2; }
        else { int t; float a = x, b = y; for (t = 0; t < 2; t++) { int q = t ? (pl ^ 1) : pl; if (q == 0) { x = a + (at->w - k->dw) / 2; y = b - k->dh - 4; } else if (q == 1) { x = a + (at->w - k->dw) / 2; y = b + at->h + 4; } else if (q == 2) { x = a - k->dw - 4; y = b + (at->h - k->dh) / 2; } else { x = a + at->w + 4; y = b + (at->h - k->dh) / 2; } if (q < 2 ? y >= T && y + k->dh <= H : x >= L && x + k->dw <= W) break; } }
        if (x + k->dw > W) x = W - k->dw; if (y + k->dh > H) y = H - k->dh; if (x < L) x = L; if (y < T) y = T; hx = x - px; hy = y - py;
    }
    xe_arrange(k, (float)hx, (float)hy, k->dw, k->dh);
}
int pop_away(XW *w, XE *hit)                                 /* a click outside what is open and goes by it: 1 it is closed now */
{
    XE *a[16], *q; int n = pop_all(w, a), i, r = 0;
    for (i = n - 1; i >= 0; i--) { for (q = hit; q && q != a[i]; q = q->up) ; if (q) break; if (!xe_b(a[i], "IsLightDismissEnabled", 0)) break; set_open(a[i]->o, 0); r = 1; }
    return r;
}
int pop_light(XW *w) { XE *a[16]; int n = pop_all(w, a); if (n && xe_b(a[n - 1], "IsLightDismissEnabled", 0)) { set_open(a[n - 1]->o, 0); return 1; } return 0; }       /* the last one that goes by a click beside it: 1 it is closed now */
int pop_esc(XW *w) { XE *a[16]; int n = pop_all(w, a); if (!n) return 0; if (xe_b(a[n - 1], "IsLightDismissEnabled", 0)) { set_open(a[n - 1]->o, 0); return 1; } if (wrt_get_i(a[n - 1]->o, "*full", 0)) { WO *d = wo_inner(wrt_get_o(a[n - 1]->o, "*dlg")); if (d) { dlg_end(d, 0); return 1; } } return 0; }

/* what a flyout is shown in: made by it (or by the program's class, which may have asked us for ours first), filled here */
static WO *pres_new(WO *f) { return wo_new(wo_is(f, WUC "MenuFlyout") ? WUC "MenuFlyoutPresenter" : WUC "FlyoutPresenter"); }
static void pres_fill(WO *f, WO *pr)
{
    void *s, *u = NULL; DWORD i; WO *it, *v = wo_of(wrt_get_o(f, "Items")); if (wo_is(pr, WUC "MenuFlyoutPresenter")) {
        if ((s = wrt_get_o(f, "MenuFlyoutPresenterStyle")) != NULL) put_xo(pr, "Style", s); xa_get(wo_def(pr), NULL, "Items", &u); if (u) RELEASE(u); it = wo_of(wrt_get_o(pr, "Items")); if (it && wv_n(it)) wv_clear(it);
        for (i = 0; v && it && i < wv_n(v); i++) { void *x = wv_at(v, i); WO *xw = wo_inner(x); if (xw) { XE *xe = xe_of(xw); wrt_put_o(xw, "*menu", wo_def(f)); if (xe) xe->hot = xe->down = 0; } wv_add(it, &x); } acc_wide(f);
    } else if (wo_is(pr, WUC "FlyoutPresenter")) { if ((s = wrt_get_o(f, "FlyoutPresenterStyle")) != NULL) put_xo(pr, "Style", s); put_xo(pr, "Content", wrt_get_o(f, "Content")); }
}
static void fly_close(WO *f) { WO *p = wo_of(wrt_get_o(f, "*pop")); if (p) set_open(p, 0); }
void fly_open(WO *f, XE *at, const FPOINT *pt)
{
    WO *p, *pr, *bg = NULL; void *ov = NULL, *c = NULL, *s; const char *cls = f->c ? NM(f->c->name) : ""; XE *k; int menu = wo_is(f, WUC "MenuFlyout"); BYTE yes = 1; (void)cls; (void)bg; if (!at) return; fly_close(f);
    event(f, "Opening"); if ((p = wo_new(WUC "Primitives.Popup")) == NULL) return;
    if (f->outer && (ov = wo_over(f, WUC "Primitives.IFlyoutBaseOverrides")) != NULL) { if (FAILED(((HRESULT (WINAPI *)(void *, void **))VT(ov)[6])(ov, &c))) c = NULL; RELEASE(ov); }
    if (!c && (pr = pres_new(f)) != NULL) { c = wo_def(pr); ADDREF(c); wo_rel(pr); } if (!c) { wo_rel(p); return; }
    if ((pr = wo_inner(c)) != NULL) pres_fill(f, pr); wrt_put_o(p, "Child", c); RELEASE(c);
    if ((k = xe_of(p)) == NULL) { wo_rel(p); return; } wrt_put_i(p, "*below", (int)at); wrt_put_i(p, "*place", wrt_get_i(f, "Placement", menu ? 1 : 0)); if (pt) { wrt_put_i(p, "*pt", 1); wrt_put(p, "*pos", 'v', pt, 8); } wrt_put(p, "IsLightDismissEnabled", 'b', &yes, 1); wrt_put_o(p, "*fly", wo_def(f)); wrt_put_o(f, "*pop", wo_def(p)); wrt_put_o(f, "Target", xe_me(at));
    xe_type_of(k); k->up = at; { int i; for (i = 0; i < 16 && pop_loose[i]; i++) ; if (i < 16) { pop_loose[i] = k; wo_ref(p); } } wrt_put(f, "IsOpen", 'b', &yes, 1); set_open(p, 1); event(f, "Opened"); wo_rel(p);
}
int fly_menu(XE *b)                                          /* an entry of a menu has been clicked; 1: it was one */
{
    WO *f = wo_of(wrt_get_o(b->o, "*menu")); if (!wo_is(b->o, WUC "MenuFlyoutItemBase")) return 0; if (wo_is(b->o, WUC "MenuFlyoutSeparator")) return 1;
    if (wo_is(b->o, WUC "MenuFlyoutSubItem")) { WO *m = wo_new(WUC "MenuFlyout"); void *u = NULL; WO *it, *v = wo_of(wrt_get_o(b->o, "Items")); DWORD i; if (!m) return 1; xa_get(wo_def(m), NULL, "Items", &u); if (u) RELEASE(u); it = wo_of(wrt_get_o(m, "Items")); for (i = 0; v && it && i < wv_n(v); i++) { void *x = wv_at(v, i); wv_add(it, &x); } wrt_put_i(m, "Placement", 3); if (f) wrt_put_o(m, "*parent", wo_def(f)); fly_open(m, b, NULL); wo_rel(m); return 1; }
    if (wo_is(b->o, WUC "ToggleMenuFlyoutItem")) { BYTE y = (BYTE)!wrt_get_i(b->o, "IsChecked", 0); wrt_put(b->o, "IsChecked", 'b', &y, 1); changed(b->o, "IsChecked"); }
    while (f) { WO *up = wo_of(wrt_get_o(f, "*parent")); if (up) wo_ref(up); fly_close(f); if (up) wo_rel(up); f = up; } return 1;
}
int it_part(XE *b)                                           /* a button of a list's or bar's template; 1: it was one */
{
    HS n = wrt_get_s(b->o, "Name"); XE *q; IC *c; int d; if (!n) return 0;
    if (hs_isa(n, "MoreButton")) { for (q = b->up; q && !wo_is(q->o, WUC "CommandBar"); q = q->up) ; if (q) { WO *p = wo_part(q, "OverflowPopup"); if (p) { wrt_put_i(p, "*below", (int)b); wrt_put_i(p, "*place", 1); wrt_put_i(p, "IsLightDismissEnabled", 1); set_open(p, !wrt_get_i(p, "IsOpen", 0)); return 1; } } return 0; }
    d = hs_isa(n, "NextButtonHorizontal") || hs_isa(n, "NextButtonVertical") || hs_isa(n, "NextButton") ? 1 : hs_isa(n, "PreviousButtonHorizontal") || hs_isa(n, "PreviousButtonVertical") || hs_isa(n, "PreviousButton") ? -1 : 0; if (!d) return 0;
    for (q = b->up; q && q->type != ET_ITEMS; q = q->up) ; if (!q || !one(q) || (c = (IC *)q->x_) == NULL) return 0; d += c->sel; if (d >= 0 && (DWORD)d < c->n) choose(q, c, d); return 1;
}
static HRESULT WINAPI fb_show(WF *t, void *at) { XE *e = xe_from(at); if (!e) return E_INVALIDARG; fly_open(t->o, e, NULL); return S_OK; }
static HRESULT WINAPI fb_showp(WF *t, void *at, FPOINT p) { XE *e = at ? xe_from(at) : xw_here() ? xw_here()->root : NULL; if (!e) return E_INVALIDARG; fly_open(t->o, e, &p); return S_OK; }
static HRESULT WINAPI fb_showo(WF *t, void *at, void *opt)   /* FlyoutShowOptions */
{
    XE *e = at ? xe_from(at) : xw_here() ? xw_here()->root : NULL; WO *o = wo_of(opt); void *p; FPOINT q; FRECT r; int where = o ? wrt_get_i(o, "Placement", 13) : 13, have = 0; if (!e) return E_INVALIDARG; q.x = q.y = 0;
    if (o && (p = wrt_get_o(o, "Position")) != NULL && wrt_unbox(p, PT_POINT, &q) > 0) have = 1;
    if (!have && o && (p = wrt_get_o(o, "ExclusionRect")) != NULL && wrt_unbox(p, PT_RECT, &r) > 0) { q.x = r.x; q.y = r.y + r.h; have = 1; }
    if (where != 13 && !have) wrt_put_i(t->o, "Placement", where); fly_open(t->o, e, have ? &q : NULL); return S_OK;
}
static HRESULT WINAPI fb_hide(WF *t) { fly_close(t->o); return S_OK; }
static HRESULT WINAPI fs_get(WF *t, void *at, void **out) { WO *o = wo_inner(at); void *p; (void)t; if (!out) return E_POINTER; *out = NULL; if (o && (p = wrt_get_o(o, "FlyoutBase.AttachedFlyout")) != NULL) { ADDREF(p); *out = p; } return S_OK; }
static HRESULT WINAPI fs_set(WF *t, void *at, void *f) { WO *o = wo_inner(at); (void)t; if (o) wrt_put_o(o, "FlyoutBase.AttachedFlyout", f); return S_OK; }
static HRESULT WINAPI fs_show(WF *t, void *at) { WO *o = wo_inner(at), *f; (void)t; if (o && (f = wo_inner(wrt_get_o(o, "FlyoutBase.AttachedFlyout"))) != NULL) fly_open(f, xe_of(o), NULL); return S_OK; }

/* ---- ContentDialog -------------------------------------------------------------------------------------------------------- */
void dlg_end(WO *d, int result)                              /* 0 none, 1 the first button, 2 the second */
{
    WO *p = wo_of(wrt_get_o(d, "*pop")), *op = wo_of(wrt_get_o(d, "*op")), *a; if (!p) return; wo_ref(d); wo_ref(p); if (op) wo_ref(op);
    if (wrt_has(d, "Closing") && (a = xa_args(WUC "ContentDialogClosingEventArgs", NULL)) != NULL) { int no; wrt_put_i(a, "Result", result); wrt_fire(d, "Closing", d->outer ? (void *)d->outer : wo_def(d), wo_def(a)); no = wrt_get_i(a, "Cancel", 0); wo_rel(a); if (no) { wo_rel(p); wo_rel(op); wo_rel(d); return; } }
    wrt_put_o(d, "*pop", NULL); wrt_put_o(d, "*op", NULL); set_open(p, 0); wrt_put_o(p, "Child", NULL); if (op) { wa_done(op, S_OK, &result); wo_rel(op); }
    if (wrt_has(d, "Closed") && (a = xa_args(WUC "ContentDialogClosedEventArgs", NULL)) != NULL) { wrt_put_i(a, "Result", result); wrt_fire(d, "Closed", d->outer ? (void *)d->outer : wo_def(d), wo_def(a)); wo_rel(a); }
    wo_rel(p); wo_rel(d);
}
void dlg_look(XE *e)                                         /* which of its buttons there are, and which is the first choice */
{
    static const char *const V[] = { "NoneVisible", "PrimaryVisible", "SecondaryVisible", "PrimaryAndSecondaryVisible", "CloseVisible", "PrimaryAndCloseVisible", "SecondaryAndCloseVisible", "AllVisible" }, *const D[] = { "NoDefaultButton", "PrimaryAsDefaultButton", "SecondaryAsDefaultButton", "CloseAsDefaultButton" }, *const T[] = { "PrimaryButtonText", "SecondaryButtonText", "CloseButtonText" };
    int i, n = 0; UINT L; for (i = 0; i < 3; i++) { HS s = wrt_get_s(e->o, T[i]); if (s && (hs_raw(s, &L), L)) n |= 1 << i; } xt_goto_a(e, V[n]); i = xe_i(e, "DefaultButton", 0); xt_goto_a(e, D[i & 3]); xt_goto_a(e, xe_b(e, "FullSizeDesired", 0) ? "FullDialogSizing" : "DefaultDialogSizing"); xt_goto_a(e, "DialogShowing");
}
int dlg_click(XE *b)                                         /* one of a dialog's buttons; 1: it was one */
{
    XE *q; HS n = wrt_get_s(b->o, "Name"); int which = hs_isa(n, "PrimaryButton") ? 1 : hs_isa(n, "SecondaryButton") ? 2 : hs_isa(n, "CloseButton") ? 3 : 0; WO *d, *a; void *c, *p; static const char *const E[] = { "PrimaryButtonClick", "SecondaryButtonClick", "CloseButtonClick" }, *const C[] = { "PrimaryButtonCommand", "SecondaryButtonCommand", "CloseButtonCommand" }; char k[60]; int no = 0; if (!which) return 0;
    for (q = b->up; q && !wo_is(q->o, WUC "ContentDialog"); q = q->up) ; if (!q || wo_part(q, which == 1 ? "PrimaryButton" : which == 2 ? "SecondaryButton" : "CloseButton") != b->o) return 0; d = q->o; wo_ref(d);
    if ((a = xa_args(WUC "ContentDialogButtonClickEventArgs", NULL)) != NULL) { wrt_fire(d, E[which - 1], xe_me(q), wo_def(a)); no = wrt_get_i(a, "Cancel", 0); wo_rel(a); }
    if (!no && (c = wrt_get_o(d, C[which - 1])) != NULL) { wsprintfA(k, "%sParameter", C[which - 1]); p = wrt_get_o(d, k); ((HRESULT (WINAPI *)(void *, void *))VT(c)[9])(c, p); }
    if (!no) dlg_end(d, which == 3 ? 0 : which); wo_rel(d); return 1;
}
static HRESULT WINAPI cd_show(WF *t, void **out)
{
    WO *d = t->o, *p, *op; XE *k; if (!out) return E_POINTER; *out = NULL; if (wrt_get_o(d, "*pop")) return wrt_error(0x80000019L, "The dialog is open already."); if ((op = wa_op(WUC "ContentDialogResult")) == NULL || (p = wo_new(WUC "Primitives.Popup")) == NULL) return E_OUTOFMEMORY;
    k = xe_of(d); if (k && k->up) { XE *u = k->up; wrt_put_o(d, "*was", xe_me(u)); { WO *v = wo_of(wrt_get_o(u->o, "Children")); DWORD i; for (i = 0; v && i < wv_n(v); i++) if (wo_inner(wv_at(v, i)) == d) { wo_ref(d); wv_del(v, i); xe_kids(u); break; } } k->up = NULL; }
    wrt_put_i(d, "Visibility", 0); wrt_put_o(p, "Child", d->outer ? (void *)d->outer : wo_def(d)); wrt_put_i(p, "*full", 1); wrt_put_o(p, "*dlg", d->outer ? (void *)d->outer : wo_def(d)); wrt_put_o(d, "*pop", wo_def(p)); wrt_put_o(d, "*op", wo_def(op)); set_open(p, 1); event(d, "Opened"); wo_rel(p);
    return wo_out(op, out);
}
static HRESULT WINAPI cd_hide(WF *t) { dlg_end(t->o, 0); return S_OK; }

/* ---- SplitView: the pane beside or over the content ------------------------------------------------------------------------ */
void split_room(XE *e, float w, float *pane, float *left)    /* how wide the pane is, and where the content begins */
{
    int open = xe_b(e, "IsPaneOpen", 0), m = xe_i(e, "DisplayMode", 0); float o = (float)xe_d(e, "OpenPaneLength", 320), c = (float)xe_d(e, "CompactPaneLength", 48); if (o > w) o = w;
    *pane = open ? o : m >= 2 ? c : 0; *left = m == 0 ? 0 : m == 1 ? *pane : m == 2 ? c : *pane;
}
void split_set(XE *e)                                        /* TemplateSettings: the widths a template of a SplitView works with */
{
    WO *o = wo_of(wrt_get_o(e->o, "TemplateSettings")); double op = xe_d(e, "OpenPaneLength", 320), c = xe_d(e, "CompactPaneLength", 48), v[4]; int i; DWORD g[4]; static const char *const N[] = { "OpenPaneLength", "NegativeOpenPaneLength", "OpenPaneLengthMinusCompactLength", "NegativeOpenPaneLengthMinusCompactLength" };
    if (!o) { if ((o = wo_new(WUC "Primitives.SplitViewTemplateSettings")) == NULL) return; wrt_put_own(e->o, "TemplateSettings", o); o = wo_of(wrt_get_o(e->o, "TemplateSettings")); }
    v[0] = op; v[1] = -op; v[2] = op - c; v[3] = c - op; for (i = 0; i < 4; i++) if (wrt_get_d(o, N[i], -1e9) != v[i]) { wrt_put_d(o, N[i], v[i]); changed(o, N[i]); }
    for (i = 0; i < 2; i++) { const char *k = i ? "CompactPaneGridLength" : "OpenPaneGridLength"; double *q = (double *)g, was = -1; wrt_get(o, k, g, 16); was = wrt_prop(o, k) ? *q : -1; *q = i ? c : op; g[2] = 1; g[3] = 0; if (was != *q) { wrt_put(o, k, 'v', g, 16); changed(o, k); } }
}
void split_prop(XE *e) { static const char *const M[] = { "OpenOverlay", "OpenInline", "OpenCompactOverlay", "OpenInline" }; int m = xe_i(e, "DisplayMode", 0) & 3; char b[40]; if (xe_b(e, "IsPaneOpen", 0)) wsprintfA(b, "%s%s", M[m], xe_i(e, "PanePlacement", 0) ? "Right" : "Left"); else if (m >= 2) wsprintfA(b, "ClosedCompact%s", xe_i(e, "PanePlacement", 0) ? "Right" : "Left"); else lstrcpyA(b, "Closed"); xt_goto_a(e, b); xe_dirty(e); }
int split_away(XW *w, XE *hit)                               /* a click beside an open pane that lies over the page: it closes */
{
    XE *q, *p, *s = NULL; WO *a; (void)w; for (q = hit; q; q = q->up) if (q->type == ET_SPLIT && xe_b(q, "IsPaneOpen", 0) && !(xe_i(q, "DisplayMode", 0) & 1)) { s = q; break; } if (!s) return 0; p = xe_from(wrt_get_o(s->o, "Pane")); for (q = hit; q && q != s; q = q->up) if (q == p) return 0;
    if (wrt_has(s->o, "PaneClosing") && (a = xa_args(WUC "SplitViewPaneClosingEventArgs", NULL)) != NULL) { int no; wrt_fire(s->o, "PaneClosing", mee(s), wo_def(a)); no = wrt_get_i(a, "Cancel", 0); wo_rel(a); if (no) return 0; }
    { BYTE z = 0; wrt_put(s->o, "IsPaneOpen", 'b', &z, 1); changed(s->o, "IsPaneOpen"); wrt_fire(s->o, "PaneClosed", mee(s), NULL); } return 1;
}

/* ---- what programs call ------------------------------------------------------------------------------------------------------- */
static HRESULT WINAPI io_is(WF *t, void *item, BYTE *b) { XE *e = xe_of(t->o); if (!b) return E_POINTER; *b = (BYTE)(e ? own_box(e, item) : 0); return S_OK; }
static HRESULT WINAPI io_new(WF *t, void **out) { XE *e = xe_of(t->o); void *p; HRESULT hr; if (!out) return E_POINTER; *out = NULL; p = e ? box_new(e) : NULL; if (!p) return E_FAIL; hr = QI(p, wrt_iid(WUX "IDependencyObject"), out); RELEASE(p); return hr; }
static HRESULT WINAPI io_prep(WF *t, void *box, void *item) { XE *e = xe_of(t->o); if (e) prepare(e, box, item); return S_OK; }
static HRESULT WINAPI im_item(WF *t, void *box, void **out) { XE *e = xe_of(t->o); IC *c = e ? (IC *)e->x_ : NULL; WO *w = wo_inner(box); int i; if (!out) return E_POINTER; *out = NULL; if (c && w && (XE *)wrt_get_i(w, "*own", 0) == e && (i = wrt_get_i(w, "*at", -1)) >= 0 && (DWORD)i < c->n && (*out = wv_at(c->list, (DWORD)i)) != NULL) ADDREF(*out); return S_OK; }
static HRESULT WINAPI im_index(WF *t, void *box, int *out) { XE *e = xe_of(t->o); WO *w = wo_inner(box); if (!out) return E_POINTER; *out = w && e && (XE *)wrt_get_i(w, "*own", 0) == e ? wrt_get_i(w, "*at", -1) : -1; return S_OK; }
static HRESULT WINAPI im_at(WF *t, int i, void **out) { XE *e = xe_of(t->o); IC *c = e ? (IC *)e->x_ : NULL; if (!out) return E_POINTER; *out = NULL; if (!c || i < 0 || (DWORD)i >= c->n || !c->box || !c->box[i]) return S_OK; return QI(c->box[i], wrt_iid(WUX "IDependencyObject"), out); }
static HRESULT WINAPI im_box(WF *t, void *item, void **out) { XE *e = xe_of(t->o); IC *c = e ? (IC *)e->x_ : NULL; if (!out) return E_POINTER; *out = NULL; return c ? im_at(t, index_of(c, item), out) : S_OK; }
static HRESULT WINAPI lv_into(WF *t, void *item) { XE *e = xe_of(t->o); IC *c = e ? (IC *)e->x_ : NULL; if (c) it_show(e, index_of(c, item)); return S_OK; }
static HRESULT WINAPI lv_into2(WF *t, void *item, int how) { (void)how; return lv_into(t, item); }
static HRESULT WINAPI lv_all(WF *t) { XE *e = xe_of(t->o); IC *c = e ? (IC *)e->x_ : NULL; DWORD i; if (!c || !c->on || wrt_get_i(t->o, "SelectionMode", 1) < 2) return S_OK; for (i = 0; i < c->n; i++) { c->on[i] = 1; mark(e, c, i); } if (c->n && c->sel < 0) c->sel = 0; picked(c, t->o); selected(e, c, -2, NULL); return S_OK; }
static HRESULT WINAPI ds_sel(WF *t, void *item, void *box, void **out) { void *ov = t->o->outer ? wo_over(t->o, WUC "IDataTemplateSelectorOverrides") : NULL; HRESULT hr; if (!out) return E_POINTER; *out = NULL; if (!ov) return S_OK; hr = ((HRESULT (WINAPI *)(void *, void *, void *, void **))VT(ov)[6])(ov, item, box, out); RELEASE(ov); return hr; }
static HRESULT WINAPI ss_sel(WF *t, void *item, void *box, void **out) { void *ov = t->o->outer ? wo_over(t->o, WUC "IStyleSelectorOverrides") : NULL; HRESULT hr; if (!out) return E_POINTER; *out = NULL; if (!ov) return S_OK; hr = ((HRESULT (WINAPI *)(void *, void *, void *, void **))VT(ov)[6])(ov, item, box, out); RELEASE(ov); return hr; }
static HRESULT WINAPI ss_core(WF *t, void *item, void *box, void **out) { (void)t; (void)item; (void)box; if (!out) return E_POINTER; *out = NULL; return S_OK; }
static const WM M_SS[] = { { "SelectStyle", (void *)ss_sel }, { NULL, NULL } }, M_SSO[] = { { "SelectStyleCore", (void *)ss_core }, { NULL, NULL } };
static HRESULT WINAPI ds_sel1(WF *t, void *item, void **out) { return ds_sel(t, item, NULL, out); }
static HRESULT WINAPI ds_none(WF *t, void *item, void *box, void **out) { (void)t; (void)item; (void)box; if (!out) return E_POINTER; *out = NULL; return S_OK; }
static HRESULT WINAPI ds_none1(WF *t, void *item, void **out) { (void)t; (void)item; if (!out) return E_POINTER; *out = NULL; return S_OK; }
void *xa_select(void *sel, void *item, void *box)            /* DataTemplateSelector: a reference; NULL */
{
    void *p = NULL, *r = NULL; if (SUCCEEDED(QI(sel, wrt_iid(WUC "IDataTemplateSelectorOverrides"), &p)) && p) { ((HRESULT (WINAPI *)(void *, void *, void *, void **))VT(p)[6])(p, item, box, &r); RELEASE(p); }
    p = NULL; if (!r && SUCCEEDED(QI(sel, wrt_iid(WUC "IDataTemplateSelectorOverrides2"), &p)) && p) { ((HRESULT (WINAPI *)(void *, void *, void **))VT(p)[6])(p, item, &r); RELEASE(p); } return r;
}
static HRESULT WINAPI nothing(WF *t, void *a) { (void)t; (void)a; return S_OK; }
static HRESULT WINAPI nothing2(WF *t, void *a, void *b) { (void)t; (void)a; (void)b; return S_OK; }
static HRESULT WINAPI fo_pres(WF *t, void **out) { WO *p; if (!out) return E_POINTER; *out = NULL; return (p = pres_new(t->o)) == NULL ? E_OUTOFMEMORY : wo_out(p, out); }
static const WM M_IO[] = { { "IsItemItsOwnContainerOverride", (void *)io_is }, { "GetContainerForItemOverride", (void *)io_new }, { "PrepareContainerForItemOverride", (void *)io_prep }, { "OnItemsChanged", (void *)nothing }, { "*", (void *)nothing2 }, { NULL, NULL } };
static const WM M_IM[] = { { "ItemFromContainer", (void *)im_item }, { "ContainerFromItem", (void *)im_box }, { "IndexFromContainer", (void *)im_index }, { "ContainerFromIndex", (void *)im_at }, { NULL, NULL } };
static const WM M_LV[] = { { "ScrollIntoView#27", (void *)lv_into }, { "ScrollIntoView#30", (void *)lv_into2 }, { "SelectAll", (void *)lv_all }, { NULL, NULL } };
static const WM M_LB[] = { { "ScrollIntoView", (void *)lv_into }, { "SelectAll", (void *)lv_all }, { NULL, NULL } };
static const WM M_DTS[] = { { "SelectTemplate", (void *)ds_sel }, { NULL, NULL } };
static const WM M_DTS2[] = { { "SelectTemplate", (void *)ds_sel1 }, { NULL, NULL } };
static const WM M_DTO[] = { { "SelectTemplateCore", (void *)ds_none }, { "SelectStyleCore", (void *)ds_none }, { NULL, NULL } };
static const WM M_DTO2[] = { { "SelectTemplateCore", (void *)ds_none1 }, { NULL, NULL } };
static const WM M_FB[] = { { "ShowAt", (void *)fb_show }, { "Hide", (void *)fb_hide }, { NULL, NULL } };
static const WM M_FB5[] = { { "ShowAt", (void *)fb_showo }, { NULL, NULL } };
static const WM M_MF2[] = { { "ShowAt", (void *)fb_showp }, { NULL, NULL } };
static const WM M_FBS[] = { { "GetAttachedFlyout", (void *)fs_get }, { "SetAttachedFlyout", (void *)fs_set }, { "ShowAttachedFlyout", (void *)fs_show }, { NULL, NULL } };
static const WM M_FBO[] = { { "CreatePresenter", (void *)fo_pres }, { NULL, NULL } };
static const WM M_CD[] = { { "ShowAsync", (void *)cd_show }, { "Hide", (void *)cd_hide }, { NULL, NULL } };
static const WM M_CBO[] = { { "*", (void *)nothing }, { NULL, NULL } };
const WI wrt_i_item[] = { { WUC "IItemsControlOverrides", M_IO, 0 }, { WUC "IItemContainerMapping", M_IM, 0 }, { WUC "IListViewBase", M_LV, 0 }, { WUC "IListBox", M_LB, 0 }, { WUC "IDataTemplateSelector", M_DTS, 0 }, { WUC "IStyleSelector", M_SS, 0 }, { WUC "IStyleSelectorOverrides", M_SSO, 0 }, { WUC "IDataTemplateSelector2", M_DTS2, 0 }, { WUC "IDataTemplateSelectorOverrides", M_DTO, 0 }, { WUC "IDataTemplateSelectorOverrides2", M_DTO2, 0 }, { WUC "IStyleSelectorOverrides", M_DTO, 0 }, { WUC "Primitives.IFlyoutBase", M_FB, 0 }, { WUC "Primitives.IFlyoutBase5", M_FB5, 0 }, { WUC "IMenuFlyout2", M_MF2, 0 }, { WUC "Primitives.IFlyoutBaseStatics", M_FBS, 0 }, { WUC "Primitives.IFlyoutBaseOverrides", M_FBO, 0 }, { WUC "IContentDialog", M_CD, 0 }, { WUC "IComboBoxOverrides", M_CBO, 0 }, { NULL, NULL, 0 } };
