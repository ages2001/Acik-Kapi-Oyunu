/*
 * wrt.h - RetroExtender's Windows Runtime (REXWRT.DLL): what its parts share
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Packaged programs ("UWP", since Windows 8) get every system class by name
 * from RoGetActivationFactory.  A Windows without the Windows Runtime has
 * none of them; REXSHIM (shimapi204.c) asks this DLL then.
 *
 *   wrtmain.c   entry points, trace, the tables of classes (wrtmeta.bin,
 *               made by tools/mkwinrt.py from Microsoft's metadata)
 *   wrtobj.c    objects: any class with the interfaces the tables give it,
 *               method tables made when they are asked for, aggregation,
 *               properties, events
 *   wrtcoll.c   vectors, maps, iterators, references to values, operations
 *   wrtcore.c   CoreApplication, CoreWindow, CoreDispatcher and what they hand out
 *   wrtxml.c    Windows.Data.Xml.Dom, the templates of tiles and toasts
 *   wrtcomp.c   Windows.Storage.Compression
 *   wrtnum.c    numbers as texts
 *   wrtsys.c    package, storage, settings, display, system information
 *
 * An object is a WO; each interface of it a program has asked for is a WF
 * (the pointer the program holds).  A method is written like this
 *
 *   static HRESULT WINAPI cw_Activate(WF *t) { ... t->o ... }
 *
 * and named in a table { "Activate", cw_Activate } of its interface.  What no
 * table names is done by wrt_call(): for the classes marked as bags a put_X
 * is kept and get_X gives it back, add_X and remove_X keep handlers for
 * wrt_fire(); all the rest answers E_NOTIMPL and is written into the trace.
 *
 * Rule of the house: what is not done says so and never reports success.
 * Imports only what Windows NT 3.1 has (tools/verify_build.py checks).
 */
#ifndef WRT_H
#define WRT_H

#include <windows.h>
#include <string.h>
#include "../common/rexappx.h"

/* ---- the tables (tools/mkwinrt.py tells their layout) ------------------------ */
typedef struct { GUID iid; DWORD name, first; WORD nm; BYTE kind, na; WORD def, arg; } MIF;
typedef struct { DWORD name, sig; } MME;
typedef struct { DWORD name; WORD kind, num; } MTY;
typedef struct { DWORD name; WORD base, flags, nif, nfac; DWORD ifs, facs; } MCL;
extern const BYTE *wm_base; extern const MIF *wm_if; extern const MME *wm_me; extern const BYTE *wm_sig; extern const MTY *wm_ty; extern const MCL *wm_cl; extern const BYTE *wm_ls; extern const char *wm_nm;
extern int wm_nif, wm_ncl, wm_nty;
#define NM(o) (wm_nm + (o))
const MIF *wm_iid(const GUID *iid);                          /* NULL: not in the tables */
const MIF *wm_iface(const char *name);                       /* not for generic ones with types */
const MCL *wm_class(const char *name);
const MIF *wm_gen(const char *def, const char *arg);         /* "Windows.Foundation.IAsyncOperation`1", "Windows.Storage.StorageFile": the generic one with that (first) type */
const MIF *wm_gen2(const char *def, const char *a, const char *b);
void wm_ifname(const MIF *i, char *b, int cb);               /* also for generic ones with types */
void wm_rtname(const MIF *i, char *b, int cb);               /* as GetRuntimeClassName gives it */
const char *wm_argname(const MIF *i, int k);                 /* the k-th type of a generic interface; "" when that is generic itself */

typedef struct { BYTE code, size; WORD type; } WT;           /* a kind of value: the code of tools/mkwinrt.py, its bytes, its type */
const MIF *wm_sib(const MIF *i, const char *def, int k, int n); const MIF *wm_over(const MIF *i, const char *def); WT wm_argtype(const MIF *i, int k);

/* ---- strings (HSTRING, of REXSHIM) ------------------------------------------------ */
typedef struct HS_ *HS;
HS   hs_new(const WCHAR *s, int n);                          /* n < 0: up to its end */
HS   hs_a(const char *s);
HS   hs_dup(HS h);
void hs_del(HS h);
const WCHAR *hs_raw(HS h, UINT *n);
int  hs_isa(HS h, const char *s);                            /* the same text */
int  hs_same(HS a, HS b);
int  hs_to_a(HS h, char *b, int cb);                         /* in the ANSI code page; its length */

/* ---- objects -------------------------------------------------------------------------- */
typedef struct WO WO; typedef struct WF WF;
struct WF { void *const *v; WO *o; const MIF *i; WF *next; };
typedef struct WP { struct WP *next; const char *key; DWORD hash; BYTE code; BYTE size; BYTE src; union { DWORD d[4]; float f; double g; LONGLONG l; HS s; IUnknown *u; void *p; } v; } WP;      /* one property; size > 16: v.p; src: who set it: 0 the program or the page, 1 a style */
typedef struct WE { struct WE *next; const char *key; DWORD hash; IUnknown *h; LONGLONG id; } WE;         /* one handler of an event */
struct WO {
    WF *f; LONG ref; const MCL *c; int fac;                  /* fac: the object of the class itself (factories, statics) */
    WF in;                                                   /* aggregated: what the outer object holds of this one */
    IUnknown *outer;                                         /* aggregated: whose interfaces are given out */
    const MIF *xi[4]; int nxi;                               /* interfaces beside those of the class */
    WP *p; WE *e;
    void *d; void (*fin)(WO *o);                             /* the data of whoever made it */
    WT ty[2];                                                /* a collection's or value's types */
    void *wk; int bag;                                       /* its weak reference; bag: properties without a method of their own are kept */
    void (*chg)(WO *o, const char *key);                     /* told when such a property has been set */
};
/* what the parts give: methods by interface, and what a new object of a class needs */
typedef struct { const char *m; void *f; } WM;
typedef struct { const char *iface; const WM *m; int raw; } WI;                 /* iface: with '*' at its end all that begin so; raw: HRESULT WINAPI f(const WTH *, DWORD *args) */
typedef struct { const char *cls; HRESULT (*init)(WO *o); int bag; } WC;                /* cls: a class, or with '*' at its end all that begin so; bag: properties are kept and given back */
typedef struct { const MIF *i; const MME *m; void *f; const char *key; DWORD hash; WORD nb; BYTE op, raw; int no; const MIF *inst; } WTH;
#define SLOT(h) ((h)->no + 6)                                /* its place in the table: which one of several with the same name */      /* one method; i: the interface it is defined in, inst: with its types */
/* interfaces that are not in the metadata (IBufferByteAccess ...): the object is t->o as well; the first three methods are always xi_qi, xi_add, xi_rel */
typedef struct { void *const *v; WO *o; } XF;
typedef struct { const char *cls; GUID iid; void *const *v; } WX;
HRESULT WINAPI xi_qi(XF *t, const GUID *iid, void **out); ULONG WINAPI xi_add(XF *t); ULONG WINAPI xi_rel(XF *t);
extern const WI *const wrt_ifs[]; extern const WC *const wrt_cls[]; extern const WX *const wrt_xis[];

WO  *wo_new(const char *cls);                                /* one reference; its default interface: wo_def() */
WO  *wo_make(const MCL *c, const MIF *extra);
void *wo_def(WO *o);                                         /* the pointer a program gets for the class (its default interface); takes no reference */
HRESULT wo_out(WO *o, void *out);                            /* hands the only reference over as the default interface */
HRESULT wo_give(WO *o, void *out);                           /* gives another reference */
void wo_ref(WO *o); void wo_rel(WO *o);
HRESULT wo_qi(WO *o, const GUID *iid, void **out);
WF  *wo_face(WO *o, const MIF *i);                           /* takes no reference */
WO  *wo_of(void *p);                                         /* the object behind a pointer a program hands in; NULL: not one of these (the program's own class) */
WO  *wo_inner(void *p);                                      /* the same, also behind an object of the program's that is built on one of these */
WO  *wo_static(const char *cls);                             /* the object of a class itself; takes no reference */
int  wo_is(WO *o, const char *cls);                          /* of that class or one built on it */
HRESULT wrt_factory(const MCL *c, void **out);
void wrt_fire(WO *o, const char *event, void *sender, void *args);
void wrt_fire_own(WO *o, const char *event, void *args);     /* sender: the object itself */
int  wrt_has(WO *o, const char *event);
DWORD wrt_hash(const char *s);
WP  *wrt_prop(WO *o, const char *key);                       /* NULL: never set */
void wrt_put(WO *o, const char *key, BYTE code, const void *v, int size);                /* strings and objects: a reference of its own is taken */
void wrt_put_i(WO *o, const char *key, int v); void wrt_put_f(WO *o, const char *key, float v); void wrt_put_d(WO *o, const char *key, double v);
void wrt_put_s(WO *o, const char *key, HS v); void wrt_put_o(WO *o, const char *key, void *v);
int  wrt_is_tn(const WT *t);                                /* Windows.UI.Xaml.Interop.TypeName */
int  wrt_same(WO *o, const char *key, BYTE code, const void *v, int size);
void wrt_put_own(WO *o, const char *key, WO *v);             /* the reference is handed over */
int  wrt_get_i(WO *o, const char *key, int def); double wrt_get_d(WO *o, const char *key, double def); void *wrt_get_o(WO *o, const char *key); HS wrt_get_s(WO *o, const char *key);       /* no reference */
int  wrt_get(WO *o, const char *key, void *v, int size);
const GUID *wrt_iid(const char *iface);
#define WRT_PASS ((HRESULT)0xE0520001L)                       /* a raw method that leaves the call to what is done without it */
void *wo_over(WO *o, const char *iface);                     /* the methods a program's class may have replaced (IApplicationOverrides ...): its pointer, with a reference */
extern void *const wrt_nothing;                              /* for tables marked raw: a method that has nothing to do here, and that is right (S_OK) */
#define QI(p, iid, out) (((IUnknown *)(p))->lpVtbl->QueryInterface((IUnknown *)(p), (iid), (void **)(out)))
#define ADDREF(p) (((IUnknown *)(p))->lpVtbl->AddRef((IUnknown *)(p)))
#define RELEASE(p) (((IUnknown *)(p))->lpVtbl->Release((IUnknown *)(p)))
#define VT(p) (*(void ***)(p))                               /* the methods of a program's object by number: 6 is the first one behind IInspectable's */
HRESULT wrt_error(HRESULT hr, const char *text);             /* RoOriginateError */
HRESULT wo_call(WF *f, int slot, const DWORD *args, DWORD nb);                         /* a method by its place in the table; args: nb bytes behind the object */
int  wm_args(const MME *m, const MIF *inst, int k, WT *t);   /* the k-th parameter: its code (80h: out), 0 when there are fewer */
HRESULT wrt_missing(const WTH *h, DWORD *a);                 /* what a method answers that is not there: E_NOTIMPL, and a line in the trace */
int  wrt_default(WO *o, const char *key, const WT *t, void *out);                       /* (wrtxaml.c) a property nobody has set; 1: it has a value all the same */
LONGLONG wrt_listen(WO *o, const char *event, void *handler); void wrt_unlisten(WO *o, const char *event, LONGLONG token);
HRESULT wrt_compose(WF *fac, void *outer, void **inner, void *val, WO **made);          /* the same for a factory with parameters of its own */

/* ---- wrtcoll.c ---------------------------------------------------------------------- */
typedef struct { DWORD n, cap, stamp; BYTE *b; int z; WT t; WO *of; void (*changed)(WO *o, int what, DWORD at); void *ctx; } WVEC;       /* of: a view of that one; what: 0 reset, 1 inserted, 2 removed, 3 changed */
WO   *wv_newi(const MIF *i); WO *wmap_newi(const MIF *i); void (*wv_fin(void))(WO *);               /* by the interface; what ends a vector (to know one) */
WO   *wv_new(const char *elem);                              /* an IVector of that type ("String", "Object", "Windows.UI.Xaml.UIElement") */
WO   *wv_view(const char *elem);                             /* an IVectorView with items of its own (wv_add) */
HRESULT wv_init(WO *o);                                      /* a class that is a collection by its interfaces */
WVEC *wv_of(WO *v); int wv_add(WO *v, const void *item); DWORD wv_n(WO *v); void *wv_at(WO *v, DWORD i);              /* the item as pointer or number (no reference) */
void  wv_del(WO *v, DWORD i); void wv_clear(WO *v);
WO   *wmap_new(const char *k, const char *v, int kind);      /* kind: 0 IMap, 1 IObservableMap, 2 IMapView; keys and values up to 4 bytes, strings, objects */
HRESULT wmap_init(WO *o); void **wmap_lazy(WO *o, int **quiet);                 /* a dictionary whose values are made when they are asked for (wrtxbf.c): the place for that */
void *wo_weak(WO *o); WO *wo_weak_get(void *k); void wo_weak_end(void *k);
void  xb_lz_get(void *lz, const void *key); void xb_lz_all(void *lz); void xb_lz_drop(void *lz, const void *key); void xb_lz_free(void *lz);
int   wmap_put(WO *m, const void *key, const void *val); void wmap_del(WO *m, const void *key); void *wmap_find(WO *m, const void *key);           /* the place of the value; NULL */
enum { PT_EMPTY, PT_U1, PT_I2, PT_U2, PT_I4, PT_U4, PT_I8, PT_U8, PT_F4, PT_F8, PT_CHAR, PT_BOOL, PT_STRING, PT_OBJECT, PT_DATE, PT_SPAN, PT_GUID, PT_POINT, PT_SIZE, PT_RECT, PT_OTHER };        /* Windows.Foundation.PropertyType */
HRESULT wrt_box(int pt, const void *v, void *out);           /* an IInspectable with that value */
HRESULT wrt_box_s(HS s, void *out);
HRESULT wrt_box_t(const WT *t, const MIF *ref, const void *v, void *out); int wrt_unbox_t(void *u, const WT *t, void *v);            /* enumerations and structs; ref: IReference<it>, or NULL */
int   wrt_unbox(void *insp, int pt, void *v);                /* 1: it was one of that kind, or a number that can be made one; a string: a reference of its own */
int   wrt_box_items(void *insp, DWORD *n, const BYTE **items);                     /* an array of our own: its items, 0: none */
HRESULT wrt_box_array(int pt, const void *items, DWORD n, void *out);
int   wrt_box_kind(void *insp);                              /* PropertyType; -1: not a value */
WO   *wa_op(const char *result);                             /* an IAsyncOperation of that type (NULL: an IAsyncAction) that has not ended yet */
void  wa_done(WO *op, HRESULT hr, const void *result);       /* ends it (the operation takes a reference of its own) */
HRESULT wa_ready(const char *result, HRESULT hr, const void *v, void *out);                 /* one that is over already */
WO   *wa_opx(const MIF *i, const char *cls); HRESULT wa_readyx(const MIF *i, const char *cls, HRESULT hr, const void *v, void *out);         /* of any kind; cls: with a class of its own */
typedef void (*WAFN)(WO *op, void *ctx);
HRESULT wa_run(const char *result, WAFN fn, void *ctx, void *out);                          /* done by a thread of its own, which calls wa_done */

/* ---- wrtmain.c ---------------------------------------------------------------------- */
extern HINSTANCE wrt_inst; extern int wrt_tracing;
void wrt_log(const char *fmt, ...);
void wrt_once(const char *what, const char *detail);         /* a thing a program asked for and did not get: once per text */
void *wrt_alloc(DWORD n); void wrt_free(void *p);
FARPROC wrt_shim(const char *fn);                            /* a function of REXSHIM.DLL (or of the system) */
void *wrt_com(DWORD n);                                      /* CoTaskMemAlloc */
void wrt_lock(void); void wrt_unlock(void);
void wrt_ncpy(char *d, const char *s, int n);                /* lstrcpynA (Windows NT 3.1 has none) */

/* ---- wrtsys.c ------------------------------------------------------------------------- */
typedef REXAPPX WPK;
const WPK *wrt_package(void);
const WCHAR *wrt_datadirw(int which);                        /* 0 local, 1 roaming, 2 temporary, 3 local cache, 4 the settings; without a \ at the end */
WO  *wrt_user(void);                                         /* Windows.System.User; no reference */
WORD wrt_build(void); int wrt_contract(void);                /* the Windows 10 we say we are; the version of its UniversalApiContract */
void wrt_flush(void);                                        /* settings that are not written yet */
WO  *wrt_uri(HS s);                                          /* NULL: not one */
int  wrt_utf8(const BYTE *s, int n, WCHAR *w); int wrt_to8(const WCHAR *w, int n, BYTE *b);
void wrt_language(char *b);
HANDLE wrt_open(const char *path);                           /* to be read, by its long name also where the disk has short ones (NT 3.1's FAT); INVALID_HANDLE_VALUE */
/* ---- wrtstor.c, wrtpri.c ---------------------------------------------------------------- */
WO  *wrt_folder(HS path); WO *wrt_file(HS path);             /* StorageFolder, StorageFile */
HS   wrt_resource(const char *dir, const char *name, const char *map);        /* a text of resources.pri; NULL: none */
int  wrt_pri_file(const WCHAR *rel, const BYTE **data, DWORD *n, WCHAR *file);         /* a file as resources.pri has it: 1 its data, 2 its name (MAX_PATH), 0 nothing */
HS   wrt_uri_file(void *uri);                                /* ms-appx:, ms-appdata: the file; NULL: another scheme */

typedef struct { float x, y, w, h; } FRECT; typedef struct { float x, y; } FPOINT; typedef struct { float w, h; } FSIZE;
#define WE_CHANGED ((HRESULT)0x8000000CL)                    /* E_CHANGED_STATE */
#define WE_BOUNDS  ((HRESULT)0x8000000BL)
#define WE_ILLEGAL ((HRESULT)0x8000000EL)                    /* E_ILLEGAL_METHOD_CALL */
#endif
