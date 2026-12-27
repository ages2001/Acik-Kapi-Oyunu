/*
 * wrtvis.c - RetroExtender's Windows Runtime: Windows.UI.Composition, as far as XAML programs use it
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Visuals, brushes and property sets are kept as they are asked for, but there
 * is no engine of moving layers behind them: an animation is at its end at
 * once (what an expression says: wrtvexp.c).  Of the visual of an element (ElementCompositionPreview) its opacity,
 * its Translation and whether it is seen are followed; visuals of its own that
 * are of one colour are drawn.  Effects are said not to be there
 * (CompositionCapabilities), so programs take their plain colours.
 */
#include "wrtxaml.h"
#include "wrtcore.h"
#include <math.h>
#define WUX "Windows.UI.Xaml."
#define WUV "Windows.UI.Composition."
#define RAW(name) static HRESULT WINAPI name(const WTH *h, DWORD *a)
#define SELF (((WF *)a[0])->o)
#define MN NM(h->m->name)

/* ---- "Completed", a little later --------------------------------------------------------------- */
typedef struct { void *const *v; LONG ref; WO *o; const char *ev; } LATE;
static HRESULT WINAPI la_qi(LATE *t, const GUID *iid, void **out) { static const GUID U = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }; if (!out) return E_POINTER; if (!memcmp(iid, &U, 16)) { *out = t; InterlockedIncrement(&t->ref); return S_OK; } *out = NULL; return E_NOINTERFACE; }
static ULONG WINAPI la_add(LATE *t) { InterlockedIncrement(&t->ref); return 2; }
static ULONG WINAPI la_rel(LATE *t) { if (InterlockedDecrement(&t->ref) > 0) return 1; wo_rel(t->o); wrt_free(t); return 0; }
static HRESULT WINAPI la_go(LATE *t) { WO *a = wo_new(WUX "RoutedEventArgs"); wrt_fire(t->o, t->ev, t->o->outer ? (void *)t->o->outer : wo_def(t->o), a ? wo_def(a) : NULL); wo_rel(a); return S_OK; }
static void *const V_LA[] = { (void *)la_qi, (void *)la_add, (void *)la_rel, (void *)la_go };
void wc_later(WO *o, const char *ev) { CVIEW *v = wc_view(); LATE *t; if (!v || !wrt_has(o, ev) || (t = (LATE *)wrt_alloc(sizeof *t)) == NULL) return; t->v = V_LA; t->ref = 1; t->o = o; wo_ref(o); t->ev = ev; wc_post(v, 0, t); la_rel(t); }

/* ---- all methods that are more than a property ----------------------------------------------------- */
static WO *g_comp;                                           /* one Compositor for all */
static WO *compositor(void) { if (!g_comp) g_comp = wo_new(WUV "Compositor"); return g_comp; }
static void seen(void) { XW *w; for (w = xw_list; w; w = w->next) if (w->shown) xw_redraw(w); }
static int args(const WTH *h, WT *t, int *at)                /* the parameters: their kinds and where they are; how many */
{ int n = 0, k = 1, c; for (; n < 12 && (c = wm_args(h->m, h->inst, n, &t[n])) != 0; n++) { t[n].code = (BYTE)c; at[n] = k; k += c & 0x80 ? 1 : (t[n].size + 3) / 4; } return n; }
static const char *key(HS s, char *b) { char n[80]; hs_to_a(s, n, sizeof n); wsprintfA(b, "ps.%s", n); return xa_key(NULL, b); }
static void set_last(WO *o, HS name, WO *an)                 /* an animation starts: its last value */
{
    WP *p = wrt_prop(an, "*last"); char n[80], b[100], *d; if (!p) return; hs_to_a(name, n, sizeof n); if ((d = strchr(n, '.')) != NULL) { static const char C[] = "XYZW"; const char *q = strchr(C, d[1]); float v[4]; WP *w; *d = 0; memset(v, 0, sizeof v); w = wrt_prop(o, n); if (w && w->size <= 16) memcpy(v, &w->v, w->size); if (!q || p->size != 4) return; memcpy(&v[q - C], &p->v, 4); wrt_put(o, xa_key(NULL, n), 'v', v, w ? w->size : 12); return; }
    if (!strcmp(n, "Translation")) { wsprintfA(b, "ps.%s", n); wrt_put(o, xa_key(NULL, b), 'v', p->size > 16 ? p->v.p : (void *)&p->v, p->size); return; }
    wrt_put(o, xa_key(NULL, n), p->size == 4 && p->code == 'f' ? 'f' : 'v', p->size > 16 ? p->v.p : (void *)&p->v, p->size);
}
RAW(any)
{
    const char *n = MN; WT t[12]; int at[12], c, o = -1, i; WO *r; char b[120];
    if (!strncmp(n, "put_", 4)) { seen(); return WRT_PASS; } if (!strncmp(n, "add_", 4) || !strncmp(n, "remove_", 7)) return WRT_PASS;
    if (!strcmp(n, "get_Compositor")) { if (!a[1]) return E_POINTER; return wo_give(compositor(), (void *)a[1]); }
    if (!strcmp(n, "get_Properties")) { if (!a[1]) return E_POINTER; if (!wrt_prop(SELF, "Properties")) wrt_put_own(SELF, "Properties", wo_new(WUV "CompositionPropertySet")); return wo_give(wo_of(wrt_get_o(SELF, "Properties")), (void *)a[1]); }
    if (!strcmp(n, "get_InteractionSources")) { if (!a[1]) return E_POINTER; if (!wrt_prop(SELF, "InteractionSources")) wrt_put_own(SELF, "InteractionSources", wo_new(WUV "Interactions.CompositionInteractionSourceCollection")); return wo_give(wo_of(wrt_get_o(SELF, "InteractionSources")), (void *)a[1]); }
    if (!strcmp(n, "get_Children")) { if (!a[1]) return E_POINTER; if (!wrt_prop(SELF, "Children")) wrt_put_own(SELF, "Children", wo_new(WUV "VisualCollection")); return wo_give(wo_of(wrt_get_o(SELF, "Children")), (void *)a[1]); }
    if (!strncmp(n, "get_", 4) && (c = args(h, t, at)) == 1 && a[1] && (t[0].code & 0x7F) == 'o') {        /* the lists an object has of its own: Shapes, ColorStops, StrokeDashArray */
        const char *cls = NM(wm_ty[t[0].type].name); i = lstrlenA(cls); if (((i > 10 && !strcmp(cls + i - 10, "Collection")) || (i > 9 && !strcmp(cls + i - 9, "DashArray"))) && !wrt_prop(SELF, n + 4)) { WO *l = wo_new(cls); if (l) { if (!wv_of(l)) wv_init(l); wrt_put_own(SELF, xa_key(NULL, n + 4), l); } }
        return WRT_PASS;
    }
    if (!strncmp(n, "get_", 4)) {
        static const float one[4] = { 1, 1, 1, 1 }; const char *p = n + 4; c = args(h, t, at); if (wrt_prop(SELF, p) || c != 1 || !a[1]) return WRT_PASS;
        if (!strcmp(p, "Opacity")) { *(float *)a[1] = 1; return S_OK; } if (!strcmp(p, "Scale")) { memcpy((void *)a[1], one, 12); return S_OK; } if (!strcmp(p, "IsVisible")) { *(BYTE *)a[1] = 1; return S_OK; } return WRT_PASS;
    }
    c = args(h, t, at); if (c && t[c - 1].code & 0x80) o = c - 1;
    if (!strncmp(n, "Are", 3)) { if (!a[1]) return E_POINTER; *(BYTE *)a[1] = 0; return S_OK; }          /* effects: not there */
    if (!strcmp(n, "StartAnimation")) { WO *an = wo_of((void *)a[2]); if (an) { vx_start(SELF, (HS)a[1], an); set_last(SELF, (HS)a[1], an); } seen(); return S_OK; }
    if (!strcmp(n, "StopAnimation")) { vx_stop(SELF, (HS)a[1]); return S_OK; }
    if (!strcmp(n, "TryGetAnimationController")) { void *q; if (!a[2]) return E_POINTER; *(void **)a[2] = q = vx_ctl(SELF, (HS)a[1]); if (q) ADDREF(q); return S_OK; }
    if (!strncmp(n, "Set", 3) && strstr(n, "Parameter") && c == 2) { char w[80]; hs_to_a((HS)a[1], w, sizeof w); wsprintfA(b, "par.%s", w); if (t[1].code == 'o') wrt_put_o(SELF, xa_key(NULL, b), (void *)a[at[1]]); else wrt_put(SELF, xa_key(NULL, b), 'v', a + at[1], t[1].size); return S_OK; }        /* what an expression refers to */
    if (!strcmp(n, "StartAnimationGroup")) { WO *g = wo_of((void *)a[1]), *l = g ? wo_of(wrt_get_o(g, "*list")) : NULL, *an; DWORD k; if (g && !l && wrt_get_s(g, "Target")) set_last(SELF, wrt_get_s(g, "Target"), g); for (k = 0; l && k < wv_n(l); k++) if ((an = wo_of(wv_at(l, k))) != NULL && wrt_get_s(an, "Target")) set_last(SELF, wrt_get_s(an, "Target"), an); seen(); return S_OK; }
    if (!strcmp(n, "InsertKeyFrame")) { float p; memcpy(&p, &a[1], 4); if (t[1].size <= 16) { int k = wrt_get_i(SELF, "*kn", 0); DWORD f[5]; f[0] = a[1]; if (t[1].size == 4 && t[1].code != 'f') { int j; for (j = 0; j < 4; j++) { float q = ((BYTE *)(a + at[1]))[j]; memcpy(&f[1 + j], &q, 4); } } else if (t[1].size == 1) { float q = (BYTE)a[at[1]]; memcpy(f + 1, &q, 4); } else memcpy(f + 1, a + at[1], t[1].size); wsprintfA(b, "*kf.%d", k); wrt_put(SELF, xa_key(NULL, b), 'v', f, 4 + (t[1].size == 4 && t[1].code != 'f' ? 16 : t[1].size == 1 ? 4 : t[1].size)); wrt_put_i(SELF, "*kn", k + 1); if (c > 2 && t[2].code == 'o') { wsprintfA(b, "*ke.%d", k); wrt_put_o(SELF, xa_key(NULL, b), (void *)a[at[2]]); } } if (!wrt_prop(SELF, "*last") || p >= (float)wrt_get_d(SELF, "*lp", 0)) { wrt_put_d(SELF, "*lp", p); wrt_put(SELF, "*last", (BYTE)(t[1].code == 'f' ? 'f' : 'v'), a + at[1], t[1].size); } return S_OK; }
    if (!strcmp(n, "End")) { wrt_put_i(SELF, "IsActive", 0); wrt_put_i(SELF, "IsEnded", 1); wc_later(SELF, "Completed"); return S_OK; }
    if (!strncmp(n, "Insert", 6) && c == 2 && t[0].code == 's' && !(t[1].code & 0x80)) { WO *q = SELF, *v; wrt_put(q, key((HS)a[1], b), t[1].code == 'f' ? 'f' : 'v', a + at[1], t[1].size); if ((v = (WO *)wrt_get_i(q, "*of", 0)) != NULL) wrt_put(v, key((HS)a[1], b), t[1].code == 'f' ? 'f' : 'v', a + at[1], t[1].size); seen(); return S_OK; }
    if (!strncmp(n, "TryGet", 6) && c == 3) { WP *p = wrt_prop(SELF, key((HS)a[1], b)); if (!a[2] || !a[3]) return E_POINTER; if (!p) { memset((void *)a[2], 0, t[1].size); *(int *)a[3] = 2; return S_OK; } if (p->size != t[1].size) { *(int *)a[3] = 1; return S_OK; } memcpy((void *)a[2], p->size > 16 ? p->v.p : (void *)&p->v, p->size); *(int *)a[3] = 0; return S_OK; }
    if (o >= 0 && (t[o].code & 0x7F) == 'o') {               /* Create..., GetCommitBatch ... */
        const char *cls = NM(wm_ty[t[o].type].name); if (!a[at[o]]) return E_POINTER; *(void **)a[at[o]] = NULL; if (!cls[0] || (r = wo_new(cls)) == NULL) { wrt_once("Windows.UI.Composition does not make:", n); return E_NOTIMPL; }
        for (i = 0; i < o; i++) { if (!strcmp(n, "CreateColorBrush")) wrt_put(r, "Color", 'v', a + at[i], 4); else if (!strcmp(n, "Create")) wrt_put_o(r, "*src", (void *)a[at[i]]); else if (!strcmp(n, "CreateCubicBezierEasingFunction")) wrt_put(r, i ? "ControlPoint2" : "ControlPoint1", 'v', a + at[i], 8); else if (!strcmp(n, "CreatePathGeometry")) wrt_put_o(r, "Path", (void *)a[at[i]]); else if (!strcmp(n, "CreateSpriteShape")) wrt_put_o(r, "Geometry", (void *)a[at[i]]); else if (!strcmp(n, "CreateSurfaceBrush")) wrt_put_o(r, "Surface", (void *)a[at[i]]); else if (!strcmp(n, "CreateExpressionAnimation")) wrt_put_s(r, "Expression", (HS)a[at[i]]); } if (strstr(n, "Batch")) wrt_put_i(r, "IsActive", 1);
        return wo_out(r, (void *)a[at[o]]);
    }
    if (o >= 0 && !strncmp(n, "Try", 3) && t[o].size <= 4) { if (!a[at[o]]) return E_POINTER; if (t[o].size == 1) *(BYTE *)a[at[o]] = 0; else *(DWORD *)a[at[o]] = 0; return S_OK; }        /* InteractionTracker: nothing is moved by a finger here */
    if (o < 0) return S_OK;                                  /* Set...Parameter, Stop..., Suspend ...: nothing here to do them to */
    return wrt_missing(h, a);
}
RAW(coll)                                                    /* VisualCollection: the last one is on top */
{
    WO *l = wo_of(wrt_get_o(SELF, "*list")); const char *n = MN; void *p = (void *)a[1]; DWORD i; WVEC *v; if (!l) { l = wv_new("Object"); wrt_put_own(SELF, "*list", l); } if (!l || (v = wv_of(l)) == NULL) return E_FAIL;
    if (!strcmp(n, "get_Count")) { if (!a[1]) return E_POINTER; *(int *)a[1] = (int)wv_n(l); return S_OK; } if (!strcmp(n, "RemoveAll")) { wv_clear(l); seen(); return S_OK; }
    if (!strcmp(n, "Remove")) { for (i = 0; i < wv_n(l); i++) if (wo_of(wv_at(l, i)) == wo_of(p)) { wv_del(l, i); break; } seen(); return S_OK; }
    if (!p) return E_INVALIDARG; wv_add(l, &p); { void **q = (void **)v->b; DWORD at = wv_n(l) - 1, to = at; if (!strcmp(n, "InsertAtBottom")) to = 0; else if (strcmp(n, "InsertAtTop")) for (i = 0; i < at; i++) if (wo_of(q[i]) == wo_of((void *)a[2])) { to = !strcmp(n, "InsertAbove") ? i + 1 : i; break; } if (to < at) { void *x = q[at]; memmove(q + to + 1, q + to, (at - to) * 4); q[to] = x; } } seen(); return S_OK;
}
RAW(group) { WO *l = wo_of(wrt_get_o(SELF, "*list")); void *p = (void *)a[1]; if (!strcmp(MN, "get_Count")) { if (!a[1]) return E_POINTER; *(int *)a[1] = l ? (int)wv_n(l) : 0; return S_OK; } if (!l) { l = wv_new("Object"); wrt_put_own(SELF, "*list", l); } if (!strcmp(MN, "Add") && p) wv_add(l, &p); else if (!strcmp(MN, "RemoveAll")) wv_clear(l); return S_OK; }
RAW(cap) { static WO *c; if (!a[1]) return E_POINTER; (void)h; if (!c) c = wo_new(WUV "CompositionCapabilities"); return c ? wo_give(c, (void *)a[1]) : E_FAIL; }

/* ---- the visual of an element ----------------------------------------------------------------------------- */
static WO *visual(WO *o)
{
    WO *v = wo_of(wrt_get_o(o, "*visual")), *p; float q[3]; XE *e = xe_of(o); if (!v) { if ((v = wo_new(WUV "ContainerVisual")) == NULL) return NULL; if ((p = wo_new(WUV "CompositionPropertySet")) != NULL) { wrt_put_i(p, "*of", (int)v); wrt_put_own(v, "Properties", p); } wrt_put_own(o, "*visual", v); v = wo_of(wrt_get_o(o, "*visual")); }
    if (v && e) { q[0] = e->w; q[1] = e->h; wrt_put(v, "Size", 'v', q, 8); q[0] = e->x; q[1] = e->y; q[2] = 0; wrt_put(v, "Offset", 'v', q, 12); } return v;
}
RAW(ecp)
{
    const char *n = MN; WO *o = wo_inner((void *)a[1]), *v; if (!strcmp(n, "GetElementVisual")) { if (!a[2]) return E_POINTER; *(void **)a[2] = NULL; if (!o || (v = visual(o)) == NULL) return E_INVALIDARG; return QI(wo_def(v), wrt_iid(WUV "IVisual"), (void *)a[2]); }
    if (!strcmp(n, "SetElementChildVisual")) { if (o) { wrt_put_o(o, "*childv", (void *)a[2]); seen(); } return S_OK; } if (!strcmp(n, "GetElementChildVisual")) { void *p; if (!a[2]) return E_POINTER; *(void **)a[2] = p = o ? wrt_get_o(o, "*childv") : NULL; if (p) ADDREF(p); return S_OK; }
    if (strstr(n, "PropertySet")) { if (!a[2]) return E_POINTER; *(void **)a[2] = NULL; if (!o) return E_INVALIDARG; { char k[60]; float z[3]; HS s; char b[100]; wsprintfA(k, "*%.50s", n); if (!wrt_prop(o, k)) { v = wo_new(WUV "CompositionPropertySet"); if (!v) return E_OUTOFMEMORY; z[0] = z[1] = z[2] = 0; s = hs_a(strstr(n, "Scroll") ? "Translation" : "Position"); wrt_put(v, key(s, b), 'v', z, 12); hs_del(s); wrt_put_own(o, k, v); } return wo_give(wo_of(wrt_get_o(o, k)), (void *)a[2]); } }
    return S_OK;                                             /* SetIsTranslationEnabled, SetImplicit...Animation */
}
int vis_of(XE *e, float *x, float *y, double *op)            /* what the program has done to an element's visual; 0: it is not seen */
{
    WO *v = wo_of(wrt_get_o(e->o, "*visual")); float t[6]; if (!v) return 1; if (vx_val(v, "IsVisible", t, 0) == 1 && t[0] == 0) return 0; if (vx_val(v, "Opacity", t, 0) == 1) *op *= t[0];
    if (vx_val(v, "Translation", t, 0) >= 2) { *x += t[0]; *y += t[1]; } return 1;
}
void vis_draw(XE *e, HDC dc, float x, float y, COLORREF under, float z, double op) { WO *v = wo_of(wrt_get_o(e->o, "*childv")); if (v) vx_draw(dc, v, x, y, under, z, op); }

static const WM M_ANY[] = { { "*", (void *)any }, { NULL, NULL } }, M_COLL[] = { { "*", (void *)coll }, { NULL, NULL } }, M_GRP[] = { { "*", (void *)group }, { NULL, NULL } }, M_CAP[] = { { "*", (void *)cap }, { NULL, NULL } }, M_ECP[] = { { "*", (void *)ecp }, { NULL, NULL } };
const WI wrt_i_vis[] = { { WUV "ICompositionCapabilitiesStatics", M_CAP, 1 }, { WUV "IVisualCollection", M_COLL, 1 }, { WUV "ICompositionAnimationGroup", M_GRP, 1 }, { WUV "Interactions.ICompositionInteractionSourceCollection", M_GRP, 1 }, { WUX "Hosting.IElementCompositionPreviewStatics*", M_ECP, 1 }, { WUV "*", M_ANY, 1 }, { WUX "IWindow3", M_ANY, 1 }, { NULL, NULL, 0 } };
const WC wrt_c_vis[] = { { WUV "ImplicitAnimationCollection", wmap_init, 0 }, { WUV "*", NULL, 1 }, { NULL, NULL, 0 } };

/* ---- Windows.Foundation.Diagnostics: records for the system's event tracing; nobody listens here ------------- */
#define WFD "Windows.Foundation.Diagnostics."
RAW(logm)
{
    const char *n = MN; WT t[12]; int at[12], c; WO *r; if (!strncmp(n, "put_", 4) || !strncmp(n, "get_", 4) || !strncmp(n, "add_", 4) || !strncmp(n, "remove_", 7)) return WRT_PASS; c = args(h, t, at);
    if (!c || !(t[c - 1].code & 0x80)) return S_OK; if (!a[at[c - 1]]) return E_POINTER;
    if ((t[c - 1].code & 0x7F) == 'b') { *(BYTE *)a[at[c - 1]] = 0; return S_OK; }                /* IsEnabled: no */
    if ((t[c - 1].code & 0x7F) == 'o') { const char *cls = NM(wm_ty[t[c - 1].type].name); *(void **)a[at[c - 1]] = NULL; if (!cls[0] || (r = wo_new(cls)) == NULL) return wrt_missing(h, a); if (c > 1 && t[0].code == 's') wrt_put_s(r, "Name", (HS)a[1]); return wo_out(r, (void *)a[at[c - 1]]); }
    return wrt_missing(h, a);
}
/* ---- automation (screen readers): nobody listens ----------------------------------------------------------------- */
RAW(peer)
{
    const char *n = MN; WT t[12]; int at[12], c; if (!strncmp(n, "put_", 4) || !strncmp(n, "add_", 4) || !strncmp(n, "remove_", 7)) return WRT_PASS; c = args(h, t, at); if (!c || !(t[c - 1].code & 0x80)) return S_OK; if (!strcmp(n, "FromElement") || !strcmp(n, "ListenerExists")) { if (!a[at[c - 1]]) return E_POINTER; if (n[0] == 'L') *(BYTE *)a[at[c - 1]] = 0; else *(void **)a[at[c - 1]] = NULL; return S_OK; }
    return WRT_PASS;
}
static const WM M_PEER[] = { { "*", (void *)peer }, { NULL, NULL } };
/* ---- the jump list of a program's button: these systems have none ----------------------------------------------- */
#define WSS "Windows.UI.StartScreen."
static HRESULT jl_init(WO *o) { WO *v = wv_new(WSS "JumpListItem"); if (!v) return E_OUTOFMEMORY; o->bag = 1; wrt_put_own(o, "Items", v); return S_OK; }
RAW(jls) { WO *o; void *u; HRESULT hr; if (!a[1]) return E_POINTER; if (SLOT(h) == 7) { *(BYTE *)a[1] = 0; return S_OK; } *(void **)a[1] = NULL; if ((o = wo_new(WSS "JumpList")) == NULL) return E_OUTOFMEMORY; u = wo_def(o); hr = wa_ready(WSS "JumpList", S_OK, &u, (void *)a[1]); wo_rel(o); return hr; }
RAW(jl) { (void)h; return wa_ready(NULL, S_OK, NULL, (void *)a[1]); }
RAW(jli) { WO *o; int k = SLOT(h) == 6; if (!a[k ? 3 : 1]) return E_POINTER; *(void **)a[k ? 3 : 1] = NULL; if ((o = wo_new(WSS "JumpListItem")) == NULL) return E_OUTOFMEMORY; wrt_put_i(o, "Kind", !k); if (k) { wrt_put_s(o, "Arguments", (HS)a[1]); wrt_put_s(o, "DisplayName", (HS)a[2]); } return wo_out(o, (void *)a[k ? 3 : 1]); }
static const WM M_JLS[] = { { "*", (void *)jls }, { NULL, NULL } }, M_JL[] = { { "SaveAsync", (void *)jl }, { NULL, NULL } }, M_JLI[] = { { "*", (void *)jli }, { NULL, NULL } };
/* ---- Windows.System.User: whoever is logged on ------------------------------------------------------------------------ */
#define WSY "Windows.System."
static WO *g_user;
WO *wrt_user(void)                                           /* no reference */
{ if (!g_user && (g_user = wo_new(WSY "User")) != NULL) { HS s = hs_a("1"); g_user->bag = 1; wrt_put_s(g_user, "NonRoamableId", s); hs_del(s); wrt_put_i(g_user, "AuthenticationStatus", 1); wrt_put_i(g_user, "Type", 0); } return g_user; }
static void property(HS name, void **out)                    /* only what this computer knows: the name of the account */
{ char b[80]; DWORD n = sizeof b; HS s; b[0] = 0; if (hs_isa(name, "DisplayName") || hs_isa(name, "AccountName")) { if (!GetUserNameA(b, &n)) b[0] = 0; } s = hs_a(b); wrt_box_s(s, out); hs_del(s); }
RAW(us)
{
    void *u = NULL, *v; HRESULT hr; int s = SLOT(h); if (s < 9) return WRT_PASS; if (s == 9) { if (!a[2]) return E_POINTER; property((HS)a[1], &u); hr = wa_ready("Object", S_OK, &u, (void *)a[2]); if (u) RELEASE(u); return hr; }
    if (s == 10) { WO *m = wo_new("Windows.Foundation.Collections.PropertySet"); if (!a[2]) return E_POINTER; if (!m) return E_OUTOFMEMORY; v = wo_def(m); hr = wa_ready("Windows.Foundation.Collections.IPropertySet", S_OK, &v, (void *)a[2]); wo_rel(m); return hr; }
    if (!a[2]) return E_POINTER; return wa_ready("Windows.Storage.Streams.IRandomAccessStreamReference", S_OK, &u, (void *)a[2]);          /* no picture */
}
static const MIF *result_of(const WTH *h, int k) { WT t; return wm_args(h->m, h->inst, k, &t) ? wm_if + wm_ty[t.type].num : NULL; }
RAW(uss)
{
    int s = SLOT(h), at = s == 7 ? 1 : s == 8 ? 2 : 3; WO *l; void *u; HRESULT hr; if (s == 6) return wrt_missing(h, a); if (s == 10) { if (!a[2]) return E_POINTER; return wo_give(wrt_user(), (void *)a[2]); }
    if (!a[at]) return E_POINTER; if ((l = wv_view(WSY "User")) == NULL) return E_OUTOFMEMORY; u = wo_def(wrt_user()); if (s == 7 || a[1] == 0) wv_add(l, &u); u = wo_def(l); hr = wa_readyx(result_of(h, at - 1), NULL, S_OK, &u, (void *)a[at]); wo_rel(l); return hr;
}
RAW(kup) { static const char *const N[] = { "DisplayName", "FirstName", "LastName", "ProviderName", "AccountName", "GuestHost", "PrincipalName", "DomainName", "SessionInitiationProtocolUri" }; int s = SLOT(h) - 6; if (s < 0 || s > 8) return wrt_missing(h, a); if (!a[1]) return E_POINTER; *(HS *)a[1] = hs_a(N[s]); return S_OK; }
static const WM M_US[] = { { "*", (void *)us }, { NULL, NULL } }, M_USS[] = { { "*", (void *)uss }, { NULL, NULL } }, M_KUP[] = { { "*", (void *)kup }, { NULL, NULL } };
/* ---- policies of an organisation: there are none; what is called Allow... is allowed ----------------------------------- */
#define WMP "Windows.Management.Policies."
RAW(pol) { WO *o; int u = SLOT(h) == 7, at = u ? 4 : 3; if (!a[at]) return E_POINTER; *(void **)a[at] = NULL; if ((o = wo_new(WMP "NamedPolicyData")) == NULL) return E_OUTOFMEMORY; wrt_put_s(o, "Area", (HS)a[u ? 2 : 1]); wrt_put_s(o, "Name", (HS)a[u ? 3 : 2]); return wo_out(o, (void *)a[at]); }
RAW(pold) { char b[12]; const char *n = MN; if (strncmp(n, "Get", 3)) return WRT_PASS; if (!a[1]) return E_POINTER; if (!strcmp(n, "GetBoolean")) { hs_to_a(wrt_get_s(SELF, "Name"), b, sizeof b); *(BYTE *)a[1] = (BYTE)!strncmp(b, "Allow", 5); return S_OK; } if (!strcmp(n, "GetInt32")) { *(int *)a[1] = 0; return S_OK; } if (!strcmp(n, "GetInt64")) { memset((void *)a[1], 0, 8); return S_OK; } if (!strcmp(n, "GetString")) { *(HS *)a[1] = NULL; return S_OK; } return wrt_missing(h, a); }
static const WM M_POL[] = { { "*", (void *)pol }, { NULL, NULL } }, M_POLD[] = { { "*", (void *)pold }, { NULL, NULL } };
/* ---- the activities of the time line (Windows 10 1709 to 21H2): nobody asks for them here ----------------------------- */
#define WUA "Windows.ApplicationModel.UserActivities."
RAW(uar) { static WO *o; (void)h; if (!a[1]) return E_POINTER; if (!o) o = wo_new(WUA "UserActivityRequestManager"); return o ? wo_give(o, (void *)a[1]) : E_OUTOFMEMORY; }
static const WM M_UAR[] = { { "*", (void *)uar }, { NULL, NULL } };
static const WM M_LOG[] = { { "*", (void *)logm }, { NULL, NULL } };
const WI wrt_i_log[] = { { WFD "*", M_LOG, 1 }, { WUX "Automation.Peers.*", M_PEER, 1 }, { WSY "IUser", M_US, 1 }, { WSY "IUserStatics", M_USS, 1 }, { WSY "IKnownUserPropertiesStatics", M_KUP, 1 }, { WMP "INamedPolicyStatics", M_POL, 1 }, { WMP "INamedPolicyData", M_POLD, 1 }, { WUA "IUserActivityRequestManagerStatics", M_UAR, 1 }, { WSS "IJumpListStatics", M_JLS, 1 }, { WSS "IJumpList", M_JL, 1 }, { WSS "IJumpListItemStatics", M_JLI, 1 }, { NULL, NULL, 0 } };
const WC wrt_c_log[] = { { WFD "*", NULL, 1 }, { WSS "JumpList", jl_init, 1 }, { WSS "JumpListItem", NULL, 1 }, { WMP "NamedPolicyData", NULL, 1 }, { NULL, NULL, 0 } };
