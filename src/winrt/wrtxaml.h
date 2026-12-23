/*
 * wrtxaml.h - RetroExtender's Windows Runtime: XAML, what its parts share
 * by ages2001
 *
 *   wrtxaml.c   Application, Window, Frame, properties (DependencyObject),
 *               values from texts, resources, events, input
 *   wrtxbf.c    compiled pages (.xbf) and the objects they describe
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
void   *xa_make(const char *type);                           /* a new object, of the system's or of the program's; NULL */
void   *xa_resource(WO *from, const char *key);              /* looked up from an element upwards; a reference; NULL */
HRESULT xa_append(void *coll, void *item);                   /* to a vector, whoever made it */

/* ---- the tree -------------------------------------------------------------------------------------- */
enum { ET_ELEMENT, ET_GRID, ET_STACK, ET_CANVAS, ET_PANEL, ET_BORDER, ET_CONTENT, ET_BUTTON, ET_CHECK, ET_RADIO, ET_TOGGLE, ET_TEXT, ET_BOX, ET_IMAGE, ET_RECT, ET_ELLIPSE, ET_LINE, ET_POLY, ET_ITEMS, ET_SCROLL, ET_PROGRESS, ET_SLIDER, ET_VIEWBOX, ET_REL, ET_WEB };
typedef struct XE {
    WO *o; struct XE *up, *kid, *next; int type;
    float x, y, w, h;                                        /* its place in the parent, without the margin */
    float dw, dh;                                            /* the size it wants, with the margin */
    float uw, uh;                                            /* ... of what is in it, without */
    BYTE live, loaded, swap, hot, down, focus, tab; int stamp;
    float ow, oh;                                            /* its size before (stamp: it has changed) */
    void *x_; int nx; float sx, sy, mx, my;                  /* what its kind keeps: tracks, a bitmap, a swap chain; scrolled to, at most */
} XE;
typedef struct XW { CVIEW *v; WO *win; XE *root; int dirty, posted, shown; float w, h; XE *over, *hold, *focus; HDC mem; HBITMAP bm, old; int bw, bh; struct XW *next; CRITICAL_SECTION cs; } XW;       /* what a view has of XAML */
XE  *xe_of(WO *o);                                           /* NULL: no UIElement */
XE  *xe_from(void *p);                                       /* also behind the program's own class */
XW  *xe_win(XE *e);                                          /* the window it is in; NULL */
XW  *xw_here(void);                                          /* of this thread */
void xe_kids(XE *e);                                         /* its properties have changed: who is in it? */
void xe_dirty(XE *e); void xw_dirty(XW *w); void xw_layout(XW *w); void xw_paint(XW *w, HDC dc, const RECT *r);
void xe_changed(WO *o, const char *key);
void xe_where(XE *e, float *x, float *y);                    /* its place in the window */
XE  *xe_hit(XE *e, float x, float y);
void xe_gone(XE *e);
double xe_d(XE *e, const char *k, double def); int xe_i(XE *e, const char *k, int def); int xe_b(XE *e, const char *k, int def);
int  xe_seen(XE *e);                                         /* Visibility */
void xw_loaded(XW *w); void xe_sized(XE *e, float ow, float oh); int xe_measure(XE *e, float w, float h); void xe_arrange(XE *e, float x, float y, float w, float h);
int  xe_custom(XE *e, int arrange, float w, float h, float *rw, float *rh);           /* MeasureOverride / ArrangeOverride of the program's own class; 0: it has none */
void __cdecl xp_present(void *ctx);
HS   wrt_resource_quiet(const char *name);                   /* a text of resources.pri; NULL and no line in the trace */
/* ---- wrtxbf.c ---- */
HRESULT xb_load(const BYTE *b, DWORD n, void *root, void **out);                      /* root: the object the page is for (LoadComponent), or NULL */
const char *xb_typename(int stable); HRESULT xb_template(WO *t, void **out);          /* what a DataTemplate or ControlTemplate describes, made once more */
void xa_dress(XE *e, int implicit);                          /* its Style, or the one for all of its type */
void *xa_look(WO *o, const char *key);                       /* only in what this object has itself */
void xa_bind(void *obj, const char *owner, const char *prop, WO *binding);
extern XW *xw_list;
WO *xa_args(const char *cls, void *source);                  /* RoutedEventArgs and the like */
int xa_route(XE *e, const char *ev, WO *args);               /* from the element upwards; 1 handled */
WO *xa_app(void);
#endif
