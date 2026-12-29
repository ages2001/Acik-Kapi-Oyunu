/*
 * wrtxaml.h - RetroExtender's Windows Runtime: XAML, what its parts share
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   wrtxaml.c   Application, Window, Frame, properties (DependencyObject),
 *               values from texts, resources, events, input
 *   wrtxbf.c    compiled pages (.xbf) and the objects they describe
 *   wrtxtpl.c   templates of controls, visual states, bindings, lists
 *   wrtxlay.c   the tree of elements: measuring, arranging, drawing
 */
#ifndef WRTXAML_H
#define WRTXAML_H
#include "wrt.h"
#include "wrtcore.h"

/* ---- values that are not of their final type yet (from a page or a program) ------------------- */
enum { XK_NULL, XK_BOOL, XK_INT, XK_FLOAT, XK_STR, XK_THICK, XK_GRID, XK_COLOR, XK_ENUM, XK_OBJ };
typedef struct { int k; union { int i; float f; float q[4]; DWORD c; HS s; IUnknown *u; } v; } XV;          /* XK_GRID: q[0] the kind (0 auto, 1 pixel, 2 star), q[1]; XK_COLOR: AARRGGBB; no references of its own */
HRESULT xa_convert(const XV *v, const WT *t, DWORD *out);    /* to the bytes a method takes (up to 32); strings and objects with a reference: xa_leave() */
void    xa_leave(const WT *t, DWORD *v);
HRESULT xa_box(const WT *t, const void *v, void **out);      /* a value of that type as an object */
const char *xa_key(const char *owner, const char *prop);     /* "Grid.Row": one pointer for each text */
HRESULT xa_set(void *obj, const char *owner, const char *prop, const XV *v);          /* owner: the full name of the class that has it (attached), or NULL */
HRESULT xa_get(void *obj, const char *owner, const char *prop, void **out);           /* as an object; strings and numbers in a box */
WO     *xa_prop(const char *owner, const char *prop);        /* its DependencyProperty; no reference */
void   *xa_from(const char *type, HS s);
void   *xa_make(const char *type);                           /* a new object, of the system's or of the program's; NULL */
HS      xa_name(void *obj);                                  /* the class of an object, the program's own too; a reference */
void   *xa_resource(WO *from, const char *key);              /* looked up from an element upwards; a reference; NULL */
HRESULT xa_append(void *coll, void *item);                   /* to a vector, whoever made it */

/* ---- the tree -------------------------------------------------------------------------------------- */
enum { ET_ELEMENT, ET_GRID, ET_STACK, ET_CANVAS, ET_PANEL, ET_WRAP, ET_IPRES, ET_POPUP, ET_SPLIT, ET_BORDER, ET_PRESENT, ET_CONTENT, ET_BUTTON, ET_CHECK, ET_RADIO, ET_TOGGLE, ET_ITEM, ET_TEXT, ET_BOX, ET_IMAGE, ET_RECT, ET_ELLIPSE, ET_LINE, ET_POLY, ET_ITEMS, ET_SCROLL, ET_PROGRESS, ET_SLIDER, ET_VIEWBOX, ET_REL, ET_WEB };
typedef struct XE {
    WO *o; struct XE *up, *kid, *next; int type;
    float x, y, w, h;                                        /* its place in the parent, without the margin */
    float dw, dh;                                            /* the size it wants, with the margin */
    float uw, uh;                                            /* ... of what is in it, without */
    BYTE live, loaded, swap, hot, down, focus, tab, tpl, sel, icon, waits; int stamp;          /* tpl: what is in it comes from its template */
    struct BD *bd; void *ctx; BYTE ctxed;                     /* its bindings; the DataContext they were done with */
    float ow, oh;                                            /* its size before (stamp: it has changed) */
    float z;                                                 /* Viewbox: how much larger */
    DWORD based;                                             /* which of its class's own methods have been reached (wrtxaml.c, over_()) */
    float slot[4];                                           /* the room it was given, with the margin */
    BYTE md, ad, nm; DWORD gen; float mc[2][6], ca, ch, ra, rh, aw, ah;      /* md, ad: to be measured, arranged again; mc: the last two answers of xe_measure; ca/ch: the room asked with last, ra/rh: really measured with; aw/ah: arranged to */
    struct XE *was;                                          /* what it was in last */
    void *x_; int nx; float sx, sy, mx, my;                  /* what its kind keeps: tracks, a bitmap, a swap chain; scrolled to, at most */
} XE;
typedef struct XW { CVIEW *v; WO *win; XE *root; int dirty, posted, shown, busy; float w, h; XE *over, *hold, *focus; HDC mem; HBITMAP bm, old; int bw, bh; struct XW *next; CRITICAL_SECTION cs;  WO *xroot, *uictx; } XW;       /* what a view has of XAML */
XE  *xe_of(WO *o);                                           /* NULL: no UIElement */
XE  *xe_from(void *p);                                       /* also behind the program's own class */
XW  *xe_win(XE *e);                                          /* the window it is in; NULL */
XW  *xw_here(void);                                          /* of this thread */
XW  *xw_make(CVIEW *v); XW *xw_for(WO *o); void xw_content(XW *w, void *p); void xw_first(XW *w, int last, int restore); void xw_redraw(XW *w); void xw_paint_popup(XW *w, XE *pop, HDC dc, const RECT *r, int x, int y, int behind);          /* behind: what is seen through it is in dc already */
void dlg_look(XE *e); int  pop_light(XW *w); void isle_popups(XW *w); void isle_redraw(XW *w); COLORREF isle_ground(XW *w); int isle_room(XW *w, float *l, float *t, float *r, float *b); int isle_over(XW *w);          /* wrtisle.c */
void xe_kids(XE *e);                                         /* its properties have changed: who is in it? */
void xe_dirty(XE *e); void xe_mark(XE *e, int arr, int deep); void xw_post(XW *w); void xw_dirty(XW *w); extern DWORD xw_gen; void xw_layout(XW *w); void xw_paint(XW *w, HDC dc, const RECT *r);
void xe_changed(WO *o, const char *key); void xe_toggled(XE *e, int sw);
void xe_where(XE *e, float *x, float *y);                    /* its place in the window */
XE  *xe_hit(XE *e, float x, float y); WO *xe_link(XE *e, float px, float py); int wrt_go(void *uri);          /* wrtsys.c: opens an address */
void xe_gone(XE *e);
double xe_d(XE *e, const char *k, double def); int xe_i(XE *e, const char *k, int def); int xe_b(XE *e, const char *k, int def);
XE  *xe_viewer(XE *e); XE *xe_scroller(XE *e); void sv_told(XE *e, int mid);
int  xe_seen(XE *e);                                         /* Visibility */
void xw_loaded(XW *w); void xe_sized(XE *e, float ow, float oh); int xe_measure(XE *e, float w, float h); void xe_arrange(XE *e, float x, float y, float w, float h);
int  xe_custom(XE *e, int arrange, float w, float h, float *rw, float *rh);           /* MeasureOverride / ArrangeOverride of the program's own class; 0: it has none */
void __cdecl xp_present(void *ctx);
int  wrt_resource_under(const char *name, int *pack, DWORD *at, char *rest, int cr);
HS   wrt_resource_quiet(const char *name);                   /* a text of resources.pri; NULL and no line in the trace */
/* ---- lines and curves ---- */
typedef struct { int n, cap; float *p; BYTE *t; float x0, y0, x1, y1; } GEO;          /* t: 0 begins a figure, 1 a line, 2 a point of a curve (three of them), + 8 the figure is closed here */
void xg_add(GEO *g, float x, float y, int t); void xg_free(GEO *g); void xg_svg(GEO *g, const char *t, int n);          /* xg_svg: "M 0,0 L 10,5 C ... Z" */
void xp_give(WO *source, int w, int h, BYTE *px);             /* a picture source has other pixels now (blue green red alpha); it keeps them */
int svg_size(const char *txt, DWORD n, int *w, int *h); BYTE *svg_draw(const char *txt, DWORD n, int w, int h);          /* wrtsvg.c */
void xg_arc(GEO *g, double x0, double y0, double rx, double ry, double rot, int large, int sweep, double x, double y);
extern float xg_pen; void xg_draw(HDC dc, const GEO *g, const float *m, HBRUSH b, HPEN p, int wind);
/* ---- wrtvexp.c: values that follow others, shapes ---- */
void vx_start(WO *o, HS name, WO *an); void vx_stop(WO *o, HS name); void *vx_ctl(WO *o, HS name);
int  vx_val(WO *o, const char *name, float *v, int depth);   /* a property's value at this moment; how many numbers, 0: it has none */
void vx_draw(HDC dc, WO *v, float x, float y, COLORREF under, float z, double op);
/* ---- wrtxbf.c ---- */
typedef struct { WO *tp; WO *scope; } XTC;                    /* what a template is made for: the control (NULL: data), and from where resources are looked up */
HRESULT xb_load(const BYTE *b, DWORD n, void *root, void **out);                      /* root: the object the page is for (LoadComponent), or NULL */
const char *xb_typename(int stable); HRESULT xb_template(WO *t, const XTC *c, WO **names, void **out);         /* what a DataTemplate or ControlTemplate describes, made once more; names: String -> Object of its named parts */
WO *xb_deferred(XE *from, HS name); HRESULT xb_unload(void *obj); void xt_presenters(XE *e, WO *tp);
void xa_dress(XE *e, int implicit);                          /* its Style, or the one for all of its type */
extern int xa_dark; void xa_theme_of(WO *o); void xa_theme_in(XW *w); void xa_theme_key(void *brush, const char *key);          /* the theme: light or dark */
void *xa_look(WO *o, const char *key);                       /* only in what this object has itself */
/* ---- wrtxaml.c, for wrtxtpl.c ---- */
typedef struct XSV { struct XSV *next, *all; WO *o; const char *key; WP was; int had, own; WO *dp; void *old; } XSV;           /* a property as it was before a visual state changed it */
int xa_under(void *obj, const char *owner, const char *prop, XV *x, HRESULT *hr);              /* a visual state holds that property: the value waits beneath it; 0: nobody holds it */
XSV *xa_save(void *obj, const char *owner, const char *prop); void xa_hold(XSV *s); void xa_back(XSV *s);         /* xa_back: as it was; gives s back */
int  xa_watch(WO *o, const char *prop, IUnknown *h, const char **key, LONGLONG *tok);        /* h is called when the property changes; 0: no such property */
void xa_type(void *obj, const char *owner, const char *prop, char *b);                      /* the name of a property's type (200); "" */
HRESULT xa_member(void *obj, const char *prop, int put, void **v);                          /* a property of any object by its name, also a class of the program's own */
void xa_redress(XE *e);                                      /* its Style is another one */
void *xe_me(XE *e); const char *xa_dpname(WO *d);
/* ---- wrtxtpl.c ---- */
const char *xa_full(const char *c);                          /* "Grid": "Windows.UI.Xaml.Controls.Grid"; NULL */
void xt_bind(XE *at, void *obj, const char *owner, const char *prop, WO *b, WO *tp);        /* {Binding}; at: the element it belongs to */
void xt_tbind(XE *at, void *obj, const char *owner, const char *prop, const char *sprop, WO *tp);      /* {TemplateBinding} */
void xt_unbind(XE *e);                                       /* (the element is going) */
void xt_sync(XE *e, void *ctx);                              /* bindings of e and below, for the DataContext from above */
void xt_icon(XE *e); void xt_panes(XE *e, float w, float h); void xt_apply(XE *e); void xt_header(XE *e);                                        /* the Template of a control */
void xt_looks(XE *e, int go);                                /* the states a control has by itself: PointerOver, Pressed, Disabled, Checked, Focused ... */
int  xt_goto(XE *e, HS name); void xt_adapt(XW *w);          /* AdaptiveTrigger */
WO  *xt_named(XE *e, const char *name);                      /* in the name scope e belongs to; no reference */
int  xt_goto_a(XE *e, const char *state); WO *wo_part(XE *e, const char *name);          /* a named part of a control's template */
/* ---- wrtitem.c: lists and what opens ---- */
void it_free(XE *e); XE *it_owner(XE *e); void it_stale(XE *e); void it_fresh(XE *presenter); void it_ready(XE *e); int it_more(XE *scroll); void it_into(XE *k); void it_show(XE *e, int i);
void it_prop(XE *e, const char *k); int it_click(XE *box); int it_key(XE *e, int vk); int it_part(XE *button);
void pop_prop(XE *e); int pop_all(XW *w, XE **a); void pop_gone(XE *e); void pop_place(XW *w, XE *e); int pop_away(XW *w, XE *hit); int pop_esc(XW *w); extern XE *pop_loose[16];
void fly_open(WO *f, XE *at, const FPOINT *pt); int fly_menu(XE *b); void dlg_end(WO *d, int result); int dlg_click(XE *b);
void split_room(XE *e, float w, float *pane, float *left); void split_set(XE *e); void split_prop(XE *e); int split_away(XW *w, XE *hit);
void *xa_select(void *selector, void *item, void *box);      /* a DataTemplateSelector's answer; a reference; NULL */
int  xe_type_of(XE *e); int xe_text(XE *e, char *b, int max); XE *xw_hit(XW *w, float x, float y);
/* ---- wrtxtxt.c: XAML from its text ---- */
int  xb_has(WO *t); HRESULT xr_template(WO *t, const XTC *x, WO **names, void **out); void *xr_text(char *utf8, WO *scope, HRESULT *hr);          /* xb_has: a template with something in it */
WO  *xr_default(const char *cls);                            /* the style of defaults.xaml for a class; no reference; NULL */
/* ---- wrtvis.c: Windows.UI.Composition ---- */
int  vis_of(XE *e, float *x, float *y, double *op); void vis_draw(XE *e, HDC dc, float x, float y, COLORREF under, float z, double op); void wc_later(WO *o, const char *ev);          /* wc_later: an event with no arguments, when the queue is reached */
/* ---- wrtsym.c: the symbol fonts ---- */
typedef struct { int h, w, it, sub, soft, used, tall, asc, over, lh, base; char face[64]; HFONT f, b; void *fc; } TXF;          /* wrttext.c: a font; lh: the height of a line, base: from its top to the letters' feet; soft: b is four times as large and tall, asc, over are its */
TXF *tx_font(const char *face, int h, int w, int it); void tx_family(const char *src, int h, int *w, char *face); int tx_draw(HDC dc, int x, int y, int w, int h, void (*f)(HDC dc, void *p), void *p); int tx_there(const char *face); int tx_soft(void); int tx_wide(TXF *t, const WCHAR *s, int n); void tx_out(HDC dc, TXF *t, int x, int y, const WCHAR *s, int n); void tx_end(void); int tx_has(TXF *t, WCHAR c);
int  sy_font(HS src, char *face); int  sy_is(WCHAR c); int sy_known(WCHAR c); void sy_draw(HDC dc, WCHAR c, int x, int y, int em);
extern XW *xw_list;
WO *xa_args(const char *cls, void *source);                  /* RoutedEventArgs and the like */
int acc_key(XW *w, XE *focus, int vk); void acc_text(WO *o); void acc_show(XE *e); void acc_wide(WO *menu); void xe_click(XE *e);          /* wrtacc.c: keyboard accelerators; xe_click: what a click on it does */
int xa_route(XE *e, const char *ev, WO *args);               /* from the element upwards; 1 handled */
WO *xa_app(void);
#endif
