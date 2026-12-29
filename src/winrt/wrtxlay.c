/*
 * wrtxlay.c - RetroExtender's Windows Runtime: XAML - the tree of elements, layout, drawing
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * An element's size comes in two steps, as in Windows: each says how much
 * room it wants (measure), then gets a place (arrange).  Drawing is done with
 * GDI into a bitmap that is copied to the window.  A control without a
 * template (its style names none) is drawn here, the built-in way.
 *
 * A SwapChainPanel shows the pictures of a Direct3D 11 swap chain (src/dx/
 * dxgi.c); as long as nothing lies on it they go straight to the window, from
 * the thread that draws them.
 */
#include <math.h>
#include <stdlib.h>
#include "wrtxaml.h"
#include "../common/rexlegacy.h"
#define WUX "Windows.UI.Xaml."
#define WUC "Windows.UI.Xaml.Controls."
#define INF 1e30f
#define MINF(a, b) ((a) < (b) ? (a) : (b))
#define MAXF(a, b) ((a) > (b) ? (a) : (b))

/* ---- the tree ------------------------------------------------------------------------- */
XE *xe_of(WO *o) { return o && o->fin == (void (*)(WO *))xe_gone ? (XE *)o->d : NULL; }
XE *xe_from(void *p) { return xe_of(wo_inner(p)); }
XW *xe_win(XE *e) { XW *w; while (e->up) e = e->up; for (w = xw_list; w; w = w->next) if (w->root == e) return w; return NULL; }
double xe_d(XE *e, const char *k, double def) { return wrt_get_d(e->o, k, def); }
int xe_i(XE *e, const char *k, int def) { return wrt_get_i(e->o, k, def); }
int xe_b(XE *e, const char *k, int def) { return wrt_get_i(e->o, k, def); }
int xe_seen(XE *e) { return xe_i(e, "Visibility", 0) == 0; }
static int num(double d) { DWORD w[2]; memcpy(w, &d, 8); return (w[1] & 0x7FF00000UL) != 0x7FF00000UL; }           /* not NaN, not infinite */
static int kind(XE *e)
{
    static const struct { const char *c; int t; } K[] = { { WUC "ScrollContentPresenter", ET_SCROLL }, { WUC "Grid", ET_GRID }, { WUC "StackPanel", ET_STACK }, { WUC "ItemsStackPanel", ET_STACK }, { WUC "VirtualizingStackPanel", ET_STACK }, { WUC "Primitives.CarouselPanel", ET_STACK }, { WUC "Primitives.PivotHeaderPanel", ET_STACK }, { WUC "ItemsWrapGrid", ET_WRAP }, { WUC "WrapGrid", ET_WRAP }, { WUC "VariableSizedWrapGrid", ET_WRAP }, { WUC "ItemsPresenter", ET_IPRES }, { WUC "Primitives.Popup", ET_POPUP }, { WUC "SplitView", ET_SPLIT }, { WUC "Primitives.SelectorItem", ET_ITEM }, { WUC "Primitives.PivotHeaderItem", ET_ITEM }, { WUC "MenuFlyoutItemBase", ET_ITEM }, { WUC "Canvas", ET_CANVAS }, { WUC "RelativePanel", ET_REL }, { WUC "Panel", ET_PANEL }, { WUC "Border", ET_BORDER }, { WUC "ContentPresenter", ET_PRESENT }, { WUC "Viewbox", ET_VIEWBOX }, { WUC "CheckBox", ET_CHECK }, { WUC "RadioButton", ET_RADIO },
        { WUX "Controls.Primitives.ToggleButton", ET_TOGGLE }, { WUC "ToggleSwitch", ET_TOGGLE }, { WUX "Controls.Primitives.ButtonBase", ET_BUTTON }, { WUC "ScrollViewer", ET_SCROLL }, { WUC "ContentControl", ET_CONTENT }, { WUC "UserControl", ET_CONTENT }, { WUC "TextBlock", ET_TEXT }, { WUC "RichTextBlock", ET_TEXT }, { WUC "FontIcon", ET_TEXT }, { WUC "SymbolIcon", ET_TEXT }, { WUC "TextBox", ET_BOX }, { WUC "PasswordBox", ET_BOX }, { WUC "Image", ET_IMAGE },
        { WUX "Shapes.Rectangle", ET_RECT }, { WUX "Shapes.Ellipse", ET_ELLIPSE }, { WUX "Shapes.Line", ET_LINE }, { WUX "Shapes.Shape", ET_POLY }, { WUC "ItemsControl", ET_ITEMS }, { WUC "ProgressBar", ET_PROGRESS }, { WUC "Slider", ET_SLIDER }, { WUC "WebView", ET_WEB } };
    int i; if (e->type >= 0) return e->type;
    e->type = ET_ELEMENT; for (i = 0; i < (int)(sizeof K / sizeof K[0]); i++) if (wo_is(e->o, K[i].c)) { e->type = K[i].t; break; }
    if (e->type == ET_TEXT) e->icon = (BYTE)(wo_is(e->o, WUC "FontIcon") ? 1 : wo_is(e->o, WUC "SymbolIcon") ? 2 : 0);
    return e->type;
}
int xe_type_of(XE *e) { return kind(e); }
static WO *text_of(void *p)                                  /* what stands for an object that is no element: its text */
{
    HS s = NULL; WO *o; double d; void *q = NULL; WCHAR ch; BYTE yes; if (!p) return NULL;
    if (wrt_box_kind(p) == PT_STRING) wrt_unbox(p, PT_STRING, &s);
    else if (wrt_box_kind(p) == PT_CHAR && wrt_unbox(p, PT_CHAR, &ch) > 0) s = hs_new(&ch, 1);
    else if (wrt_box_kind(p) == PT_BOOL && wrt_unbox(p, PT_BOOL, &yes) > 0) s = hs_a(yes ? "True" : "False");
    else if (wrt_unbox(p, PT_F8, &d) > 0) { char b[40]; int i = (int)d; if ((double)i == d) wsprintfA(b, "%d", i); else wsprintfA(b, "%d.%02d", i, (int)(fabs(d - i) * 100)); s = hs_a(b); }
    else if (SUCCEEDED(QI(p, wrt_iid("Windows.Foundation.IStringable"), &q)) && q) { ((HRESULT (WINAPI *)(void *, HS *))VT(q)[6])(q, &s); RELEASE(q); }
    if ((o = wo_new(WUC "TextBlock")) != NULL) wrt_put_s(o, "Text", s);
    hs_del(s); return o;
}
static void *templated(XE *e, WO *t, void *data)             /* what a DataTemplate makes of it; made once for each content */
{
    void *r = wrt_get_o(e->o, "*made"); XTC c; XE *k; if (r && wrt_get_o(e->o, "*madeof") == data && wrt_get_o(e->o, "*madeby") == wo_def(t)) return r;
    c.tp = NULL; c.scope = e->o; r = NULL; if (FAILED(xb_template(t, &c, NULL, &r)) || !r) return NULL;
    wrt_put_o(e->o, "*made", r); wrt_put_o(e->o, "*madeof", data); wrt_put_o(e->o, "*madeby", wo_def(t)); RELEASE(r); r = wrt_get_o(e->o, "*made"); if ((k = xe_from(r)) != NULL) { wrt_put_o(k->o, "DataContext", data); k->ctxed = 0; }
    return r;
}
static void boxes(XE *e, WO *v, XE ***pp, int depth)         /* the elements that stand in a text */
{ DWORD i; WO *o; XE *k; if (v && depth < 6) for (i = 0; i < wv_n(v); i++) if ((o = wo_inner(wv_at(v, i))) != NULL) { if (wo_is(o, WUX "Documents.InlineUIContainer")) { if ((k = xe_from(wrt_get_o(o, "Child"))) != NULL && !k->up && k != e) { k->up = e; k->next = NULL; **pp = k; *pp = &k->next; } } else boxes(e, wo_of(wrt_get_o(o, "Inlines")), pp, depth + 1); } }
static void kids_of(XE *e)
{
    XE *k, *n, **pp = &e->kid; WO *v; DWORD i; void *p = NULL; int t = kind(e); XE *old = e->kid;
    for (k = old; k; k = n) { n = k->next; if (k->up == e) k->up = NULL; k->next = NULL; }
    e->kid = NULL;
    if (e->tpl) { if ((k = xe_from(wrt_get_o(e->o, "*troot"))) != NULL && !k->up && k != e) { k->up = e; k->next = NULL; e->kid = k; } return; }
    switch (t) {
    case ET_GRID: case ET_STACK: case ET_CANVAS: case ET_REL: case ET_PANEL:
        v = wo_of(wrt_get_o(e->o, "Children")); for (i = 0; v && i < wv_n(v); i++) if ((k = xe_from(wv_at(v, i))) != NULL && !k->up && k != e) { k->up = e; k->next = NULL; *pp = k; pp = &k->next; }
        return;
    case ET_IPRES: case ET_SPLIT: { static const char *const N[] = { "*hdr", "*panel", "*ftr", "Content", "Pane", NULL }; int j; for (j = t == ET_SPLIT ? 3 : 0; j < (t == ET_SPLIT ? 5 : 3); j++) if ((k = xe_from(wrt_get_o(e->o, N[j]))) != NULL && !k->up && k != e) { k->up = e; k->next = NULL; *pp = k; pp = &k->next; } return; }
    case ET_POPUP: if (!e->nx) return; p = wrt_get_o(e->o, "Child"); break;          /* (what is closed takes no part in anything) */
    case ET_BORDER: case ET_VIEWBOX: p = wrt_get_o(e->o, "Child"); break;
    case ET_TEXT: boxes(e, wo_of(wrt_get_o(e->o, "Inlines")), &pp, 0); boxes(e, wo_of(wrt_get_o(e->o, "Blocks")), &pp, 0); return;
    case ET_PRESENT: case ET_CONTENT: case ET_BUTTON: case ET_CHECK: case ET_RADIO: case ET_TOGGLE: case ET_SCROLL:
        p = wrt_get_o(e->o, "Content");
        if ((v = wo_inner(wrt_get_o(e->o, "ContentTemplate"))) != NULL && p && xb_has(v)) p = templated(e, v, p);
        else if (p && !xe_from(p)) { if ((v = text_of(p)) != NULL) { wrt_put_own(e->o, "*text", v); p = wrt_get_o(e->o, "*text"); } else p = NULL; }
        break;
    case ET_ITEMS:
        v = wo_of(wrt_get_o(e->o, "Items")); { WO *m = wv_new("Object"); for (i = 0; v && m && i < wv_n(v); i++) { void *it = wv_at(v, i); WO *x = NULL; if (!xe_from(it)) { x = text_of(it); it = x ? wo_def(x) : NULL; } if (it) wv_add(m, &it); wo_rel(x); } wrt_put_own(e->o, "*made", m); v = wo_of(wrt_get_o(e->o, "*made")); for (i = 0; v && i < wv_n(v); i++) if ((k = xe_from(wv_at(v, i))) != NULL && !k->up) { k->up = e; k->next = NULL; *pp = k; pp = &k->next; } }
        return;
    default: return;
    }
    if (p && (k = xe_from(p)) != NULL && k != e) {
        if (k->up && t == ET_PRESENT) { XE **q; for (q = &k->up->kid; *q; q = &(*q)->next) if (*q == k) { *q = k->next; break; } k->up = NULL; }          /* (the presenter of today takes it from the one of yesterday) */
        if (!k->up) { k->up = e; k->next = NULL; e->kid = k; }
    }
}
static void xe_all(XE *e);
void xe_kids(XE *e) { XE *k; kids_of(e); for (k = e->kid; k; k = k->next) if (k->was != e) { k->was = e; k->md = k->ad = 1; xe_all(k->kid); } }          /* (new here: other fonts, other data) */
void xe_gone(XE *x)                                          /* (the object is going: x is the WO, see xe_of) */
{
    WO *o = (WO *)x; XE *e = (XE *)o->d, *k, *n; XW *w; WP *p; void *c;
    if (!e) return;
    xt_unbind(e); pop_gone(e); if (e->type == ET_ITEMS) it_free(e);
    for (w = xw_list; w; w = w->next) { if (w->over == e) w->over = NULL; if (w->hold == e) w->hold = NULL; if (w->focus == e) w->focus = NULL; if (w->root == e) { EnterCriticalSection(&w->cs); w->root = NULL; LeaveCriticalSection(&w->cs); } }
    if ((c = wrt_get_o(o, "*chain")) != NULL && e->swap) { typedef int (WINAPI *P)(IUnknown *, HDC, const RECT *, void (__cdecl *)(void *), void *); HMODULE m = GetModuleHandleA("REXDX.DLL"); P f = m ? (P)GetProcAddress(m, "RexDxgiPicture") : NULL; e->swap = 0; if (f) f((IUnknown *)c, NULL, NULL, xp_present, NULL); }
    if (e->up) { XE **q; for (q = &e->up->kid; *q; q = &(*q)->next) if (*q == e) { *q = e->next; break; } }
    for (k = e->kid; k; k = n) { n = k->next; k->up = NULL; k->next = NULL; }
    for (p = o->p; p; p = p->next) if (p->code == 'o' && p->v.u) { WO *v = wo_of(p->v.u); if (v && v->fin == wv_fin() && v->d && ((WVEC *)v->d)->ctx == o) ((WVEC *)v->d)->ctx = NULL; }
    if (e->type == ET_IMAGE && e->x_) DeleteObject((HGDIOBJ)e->x_); else wrt_free(e->x_);
    wrt_free(e); o->d = NULL;
}
static int g_tree = -1; static DWORD g_did;                  /* how often something has really been measured or arranged */
static void xe_all(XE *e) { for (; e; e = e->next) { e->md = e->ad = 1; xe_all(e->kid); } }
void xe_mark(XE *e, int arr, int deep)                       /* what it is in is measured again with it (arr: only arranged); deep: and all that is in it */
{ if (deep && e) xe_all(e->kid); for (; e; e = e->up) { if (!arr) e->md = 1; e->ad = 1; } }
void xe_dirty(XE *e) { XW *w = e ? xe_win(e) : NULL; if (e) xe_mark(e, 0, 0); if (w) { if (g_tree > 0 && !w->dirty) wrt_log("T?layout for a %s", e->o->c ? NM(e->o->c->name) : "?"); xw_post(w); } }
static int xe_far(const char *k)                             /* 2: may matter anywhere below; 0: only its own room and that of what it is in; 1: also for what its template made */
{
    static const char *const own[] = { "Width", "Height", "MinWidth", "MinHeight", "MaxWidth", "MaxHeight", "Margin", "HorizontalAlignment", "VerticalAlignment", "Visibility", "Children", "Text", NULL }; int i;
    if (!strncmp(k, "Font", 4) || !strcmp(k, "FlowDirection") || !strcmp(k, "Language") || !strcmp(k, "Resources") || !strcmp(k, "Style") || !strncmp(k, "Character", 9) || !strncmp(k, "TextElement.", 12) || !strncmp(k, "IsTextScale", 11)) return 2;
    if (!strncmp(k, "Canvas.", 7) || !strncmp(k, "Grid.", 5) || !strncmp(k, "RelativePanel.", 14)) return 0; for (i = 0; own[i]; i++) if (!strcmp(k, own[i])) return 0; return 1;
}
void xe_changed(WO *o, const char *key)
{
    XE *e = xe_of(o); XW *w; char b[160]; static const char *const look[] = { "Background", "Foreground", "BorderBrush", "Fill", "Stroke", "Opacity", "IsChecked", "*caret", "Name", "Tag" }; int i;
    if (o->e) { wsprintfA(b, "*cb.%.140s", key); if (wrt_has(o, b) && o->c) { WO *d = xa_prop(NM(o->c->name), key); wrt_fire(o, b, o->outer ? (void *)o->outer : wo_def(o), d ? wo_def(d) : NULL); } }
    if (!strcmp(key, "RequestedTheme")) { xa_theme_of(o); return; }
    if (!e) {                                                /* a brush, a transform: only the picture; a row, a piece of text, a picture's source, an outline: whoever uses it; the rest is nobody's room */
        const char *n = o->c ? NM(o->c->name) : ""; int l = !strncmp(n, WUX "Controls.", 25) || !strncmp(n, WUX "Documents.", 26) || !strcmp(n, WUX "Setter") || !strcmp(n, WUX "Style"), m = !strncmp(n, WUX "Media.", 22);
        if (m && !strstr(n, "Brush") && !strstr(n, "Transform") && !strstr(n, "Animation.") && !strstr(n, "Projection") && !strstr(n, "Shadow")) l = 1; if (!l && !m) return;
        for (w = xw_list; w; w = w->next) if (l) xw_dirty(w); else xw_redraw(w); return;
    }
    if (!strcmp(key, "Children") || !strcmp(key, "Content") || !strcmp(key, "Child") || !strcmp(key, "Items") || !strcmp(key, "Header") || !strcmp(key, "ContentTemplate") || !strcmp(key, "Pane")) xe_kids(e);
    if (kind(e) == ET_ITEMS) it_prop(e, key); else if (e->type == ET_POPUP && !strcmp(key, "IsOpen")) pop_prop(e); else if (e->type == ET_SPLIT && (!strcmp(key, "IsPaneOpen") || !strcmp(key, "DisplayMode"))) split_prop(e); else if (e->type == ET_SPLIT && (!strcmp(key, "OpenPaneLength") || !strcmp(key, "CompactPaneLength"))) split_set(e);
    if (!strcmp(key, "Style")) { xa_redress(e); if (e->live && !e->waits) xt_apply(e); }
    if (!strcmp(key, "Template") && e->live && !e->waits) xt_apply(e);
    if (e->tpl && (!strcmp(key, "Header") || !strcmp(key, "HeaderTemplate"))) xt_header(e);
    if (e->live && (!strcmp(key, "UriSource") || (!strcmp(key, "Data") && e->type == ET_ELEMENT))) xt_icon(e);
    if (!strcmp(key, "IsEnabled") || !strcmp(key, "IsChecked") || !strcmp(key, "IsOn")) xt_looks(e, 1);
    if (e->type >= ET_CHECK && e->type <= ET_TOGGLE && (!strcmp(key, "IsChecked") || !strcmp(key, "IsOn"))) xe_toggled(e, key[2] == 'O');
    if (!strcmp(key, "DataContext") && e->up) { XE *q = e->up; void *c = NULL; for (; q && !c; q = q->up) c = wrt_get_o(q->o, "DataContext"); xt_sync(e, c); }
    if (e->type == ET_IMAGE && !strcmp(key, "Source") && e->x_) { DeleteObject((HGDIOBJ)e->x_); e->x_ = NULL; }
    w = xe_win(e);
    if (!strncmp(key, "Automation", 10) || !strncmp(key, "KeyTip", 6) || !strncmp(key, "AccessKey", 9)) return;         /* (nothing that can be seen) */
    if (!strncmp(key, "RenderTransform", 15) || !strcmp(key, "Clip") || !strcmp(key, "Projection") || !strcmp(key, "Canvas.ZIndex") || !strcmp(key, "Shadow")) { if (w) xw_redraw(w); return; }       /* (a program may do that while it is arranged) */
    for (i = 0; i < 10; i++) if (!strcmp(key, look[i])) { if (w) xw_redraw(w); return; }
    i = xe_far(key); if (i == 2) xw_gen++; xe_mark(e, 0, i); if (!w) return;
    if (g_tree > 0 && !w->dirty) wrt_log("T?layout for %s of %s", key, o->c ? NM(o->c->name) : "?");
    xw_post(w);
}
void xe_where(XE *e, float *x, float *y) { *x = *y = 0; for (; e; e = e->up) { *x += e->x; *y += e->y; if (e->up && e->up->type == ET_SCROLL) { *x -= e->up->sx; *y -= e->up->sy; } if (e->up && e->up->type == ET_VIEWBOX && e->up->z > 0) { *x *= e->up->z; *y *= e->up->z; } } }

/* ---- texts --------------------------------------------------------------------------------- */
static int g_own;                                            /* that font is one the program has brought along: its signs are its own */
static int g_em;                                             /* the size of the font asked for last */
static float g_z = 1; static double g_op = 1;               /* while something is drawn: how much larger (Viewbox), how much of it is seen (Opacity of those around it) */
static int g_fw, g_fi; static double g_fz;                   /* a part of the text has a weight, a slope, a size of its own (rich()) */
static TXF *font(XE *e, int *line)                           /* by the properties of the element or of those around it */
{
    double z = 0; int w = 0, it = 0, h; XE *q; TXF *t; WO *fam = NULL; char face[64], b[160]; HS src;
    if (e->icon) z = xe_d(e, "FontSize", 20); for (q = e; q && !z; q = q->up) z = xe_d(q, "FontSize", 0);
    for (q = e; q && !w; q = q->up) { WORD v = 0; if (wrt_get(q->o, "FontWeight", &v, 2)) w = v; }
    for (q = e; q && !fam; q = q->up) fam = wo_of(wrt_get_o(q->o, "FontFamily")); src = fam ? wrt_get_s(fam, "Source") : NULL;
    it = xe_i(e, "FontStyle", 0) == 2; if (!z) z = 14; if (!w) w = 400; if (g_fz > 0) z = g_fz; if (g_fw) w = g_fw; if (g_fi) it = g_fi > 0; h = (int)(z * g_z + 0.5); if (h < (g_z < 1 ? 1 : 6)) h = g_z < 1 ? 1 : 6; if (h > 400) h = 400; g_em = h;
    g_own = src && sy_font(src, face); if (!g_own) { b[0] = 0; if (src) hs_to_a(src, b, sizeof b); tx_family(src ? b : NULL, h, &w, face); }
    t = tx_font(face, h, w, it); if (line) *line = t->lh; return t;
}
static int put_text(WCHAR *b, int n, int max, HS s)          /* without the marks for the direction of writing; mathematical letters (U+1D400 ...) as plain ones: older fonts have neither */
{
    UINT L, i; const WCHAR *w = hs_raw(s, &L);
    for (i = 0; i < L && n < max; i++) {
        WCHAR c = w[i]; if (c == 0x200E || c == 0x200F || (c >= 0x202A && c <= 0x202E) || (c >= 0x2066 && c <= 0x2069) || c == 0xFE0E || c == 0xFE0F) continue;
        if (c >= 0xD83C && c <= 0xD83E) { if (i + 1 < L) i++; continue; }          /* small coloured pictures (emoji): no font of these systems has them */
        if (c == 0xD835 && i + 1 < L && w[i + 1] >= 0xDC00 && w[i + 1] < 0xDEA4) { int k = (w[++i] - 0xDC00) % 52; c = (WCHAR)(k < 26 ? 'A' + k : 'a' + k - 26); } else if (c == 0xD835 && i + 1 < L && w[i + 1] >= 0xDFCE && w[i + 1] <= 0xDFFF) c = (WCHAR)('0' + (w[++i] - 0xDFCE) % 10); else if (c == 0x2044) c = '/';
        b[n++] = c;
    }
    return n;
}
/* The parts of a text that look different (Run, Bold, Hyperlink ...), the innermost first; words() lists them. */
typedef struct { int a, z; WO *o; BYTE link; XE *box; } SPAN;          /* box: an element in the text (InlineUIContainer); one letter stands for it */ static SPAN g_sp[64]; static int g_nsp;
static void span(WO *o, int a, int z)
{
    int link = wo_is(o, WUX "Documents.Hyperlink"); if (z <= a || g_nsp >= 64) return;
    if (link || wo_is(o, WUX "Documents.Bold") || wo_is(o, WUX "Documents.Italic") || wo_is(o, WUX "Documents.Underline") || wrt_prop(o, "Foreground") || wrt_prop(o, "FontWeight") || wrt_prop(o, "FontStyle") || wrt_prop(o, "FontSize") || wrt_prop(o, "TextDecorations")) { g_sp[g_nsp].a = a; g_sp[g_nsp].z = z; g_sp[g_nsp].o = o; g_sp[g_nsp].box = NULL; g_sp[g_nsp++].link = (BYTE)link; }
}
static int inlines(WO *v, WCHAR *b, int n, int max, int depth)
{
    DWORD i; int n0; WO *o, *q; HS s; if (!v || depth > 6) return n;
    for (i = 0; i < wv_n(v); i++) { if ((o = wo_inner(wv_at(v, i))) == NULL) continue; if (wo_is(o, WUX "Documents.LineBreak")) { if (n < max) b[n++] = '\n'; continue; } if (wo_is(o, WUX "Documents.InlineUIContainer")) { XE *k = xe_from(wrt_get_o(o, "Child")); if (k && n < max && g_nsp < 64) { SPAN *p = &g_sp[g_nsp++]; p->a = n; p->z = n + 1; p->o = o; p->link = 0; p->box = k; b[n++] = 0xFFFC; } continue; } n0 = n; if ((s = wrt_get_s(o, "Text")) != NULL) n = put_text(b, n, max, s); if ((q = wo_of(wrt_get_o(o, "Inlines"))) != NULL) n = inlines(q, b, n, max, depth + 1); span(o, n0, n); if (wo_is(o, WUX "Documents.Paragraph") && i + 1 < wv_n(v) && n < max) b[n++] = '\n'; }
    return n;
}
static WCHAR *words(XE *e, int *n)                           /* the text of an element; to be freed */
{
    HS s = wrt_get_s(e->o, "Text"); UINT L; WO *v; WCHAR *b; g_nsp = 0; if (e->icon) { WCHAR c; if (e->icon == 1) s = wrt_get_s(e->o, "Glyph"); else { if ((b = (WCHAR *)wrt_alloc(4)) == NULL) return NULL; c = (WCHAR)xe_i(e, "Symbol", 0); b[0] = c; *n = c != 0; return b; } } hs_raw(s, &L);
    if (e->type == ET_BOX && wo_is(e->o, WUC "PasswordBox")) { s = wrt_get_s(e->o, "Password"); hs_raw(s, &L); if ((b = (WCHAR *)wrt_alloc((L + 1) * 2)) != NULL) for (*n = 0; *n < (int)L; ++*n) b[*n] = '*'; return b; }
    if (!L && ((v = wo_of(wrt_get_o(e->o, "Inlines"))) != NULL || (v = wo_of(wrt_get_o(e->o, "Blocks"))) != NULL)) { if ((b = (WCHAR *)wrt_alloc(8194)) == NULL) return NULL; *n = inlines(v, b, 0, 4096, 0); return b; }
    if ((b = (WCHAR *)wrt_alloc((L + 1) * 2)) == NULL) return NULL;
    *n = put_text(b, 0, (int)L, s); return b;
}
static int sign_(WCHAR c) { return !g_own && sy_is(c); }
static int width(TXF *t, const WCHAR *w, int n)              /* signs of the symbol fonts are as wide as they are high */
{ int i = 0, k, c = 0; while (i < n) { for (k = i; k < n && !sign_(w[k]); k++) ; if (k > i) c += tx_wide(t, w + i, k - i); for (i = k; i < n && sign_(w[i]); i++) c += g_em; } return c; }
/* a sign: Microsoft's font where it is installed; RexSym (runtime/fonts/REXSYM.TXT), whose lines want a smooth edge; the lines of wrtsym.c on displays of few colours */
typedef struct { WCHAR c; int em; } SGN; static void sign_in(HDC dc, void *p) { sy_draw(dc, ((SGN *)p)->c, 0, 0, ((SGN *)p)->em); }
static void sign_put(HDC dc, WCHAR c, int x, int y)
{
    static const char *const F[] = { "Segoe Fluent Icons", "Segoe MDL2 Assets", "RexSym" }; int i; TXF *t;
    for (i = 0; i < 3; i++) if (tx_there(F[i])) { if (i == 2 && !tx_soft() && sy_known(c)) break; t = tx_font(F[i], g_em, 400, 0); if (tx_has(t, c)) { tx_out(dc, t, x, y + (g_em - t->lh) / 2, &c, 1); return; } }
    { SGN s; s.c = c; s.em = g_em * 4; if (!sy_known(c) || !tx_draw(dc, x, y, g_em, g_em, sign_in, &s)) sy_draw(dc, c, x, y, g_em); }
}
static void put(HDC dc, TXF *t, int x, int y, const WCHAR *w, int n, int high)
{ int i = 0, k; while (i < n) { for (k = i; k < n && !sign_(w[k]); k++) ; if (k > i) { tx_out(dc, t, x, y + (high - t->lh) / 2, w + i, k - i); x += tx_wide(t, w + i, k - i); } for (i = k; i < n && sign_(w[i]); i++, x += g_em) sign_put(dc, w[i], x, y + (high - g_em) / 2); } }
/* one stretch of a line whose letters look alike: up to where, its font, its colour, underlined, the Hyperlink it is in */
typedef struct { int z; TXF *f; DWORD c; BYTE hc, under; WO *link; XE *box; } PART;
static void rich(XE *e, TXF *f, int at, int end, PART *p)
{
    int i, em = g_em, own = g_own, ln; DWORD c; BYTE q[4]; memset(p, 0, sizeof *p); p->z = end; g_fw = g_fi = 0; g_fz = 0;
    for (i = 0; i < g_nsp; i++) {
        WO *o = g_sp[i].o, *b; WORD w = 0; double z; if (g_sp[i].a > at && g_sp[i].a < p->z) p->z = g_sp[i].a; if (at < g_sp[i].a || at >= g_sp[i].z) continue; if (g_sp[i].z < p->z) p->z = g_sp[i].z; if (g_sp[i].box) { p->box = g_sp[i].box; continue; }
        if (!g_fw) { if (wrt_get(o, "FontWeight", &w, 2) && w) g_fw = w; else if (wo_is(o, WUX "Documents.Bold")) g_fw = 700; }
        if (!g_fi) { int k = wrt_get_i(o, "FontStyle", -1); if (k >= 0) g_fi = k == 2 ? 1 : -1; else if (wo_is(o, WUX "Documents.Italic")) g_fi = 1; }
        if (g_fz <= 0 && (z = wrt_get_d(o, "FontSize", 0)) > 0) g_fz = z;
        if (!p->hc && (b = wo_of(wrt_get_o(o, "Foreground"))) != NULL && wrt_get(b, "Color", q, 4)) { p->c = (DWORD)q[0] << 24 | (DWORD)q[1] << 16 | (DWORD)q[2] << 8 | q[3]; p->hc = 1; }
        if (wo_is(o, WUX "Documents.Underline") || (wrt_get_i(o, "TextDecorations", 0) & 1)) p->under = 1;
        if (g_sp[i].link && !p->link) { void *r; p->link = o; if (wrt_get_i(o, "UnderlineStyle", 1) == 1) p->under = 1; if (!p->hc && (r = xa_resource(e->o, "HyperlinkForeground")) != NULL) { if ((b = wo_of(r)) != NULL && wrt_get(b, "Color", q, 4)) { p->c = (DWORD)q[0] << 24 | (DWORD)q[1] << 16 | (DWORD)q[2] << 8 | q[3]; p->hc = 1; } RELEASE(r); } if (!p->hc) { p->c = xa_dark ? 0xFF99EBFFUL : 0xFF003E92UL; p->hc = 1; } }
    }
    (void)c; if (g_fw || g_fi || g_fz > 0) { p->f = font(e, &ln); g_fw = g_fi = 0; g_fz = 0; } else p->f = f; g_em = em; g_own = own;
}
static int rich_w(XE *e, TXF *f, const WCHAR *b, int i, int k) { int c = 0; PART p; if (!g_nsp) return width(f, b + i, k - i); while (i < k) { rich(e, f, i, k, &p); c += p.box ? (int)(p.box->dw * g_z + 0.5f) : width(p.f, b + i, p.z - i); i = p.z; } return c; }
static int g_px, g_py; static WO *g_plink;                   /* lines(on 2): the point asked for, and the link there */
static void rich_put(XE *e, HDC dc, TXF *f, int x, int y, const WCHAR *b, int i, int k, int ln, int on)
{
    PART p; if (!g_nsp) { if (on == 1) put(dc, f, x, y, b + i, k - i, ln); return; }
    while (i < k) {
        int w; rich(e, f, i, k, &p); if (p.box) { if (on == 3) xe_arrange(p.box, (float)x, (float)(y + (ln - f->lh) / 2 + f->base) - p.box->dh, p.box->dw, p.box->dh); x += (int)(p.box->dw * g_z + 0.5f); i = p.z; continue; } w = width(p.f, b + i, p.z - i); if (on == 3) { x += w; i = p.z; continue; }
        if (on == 2) { if (p.link && g_px >= x && g_px < x + w && g_py >= y && g_py < y + ln) g_plink = p.link; }
        else { COLORREF was = GetTextColor(dc); if (p.hc) SetTextColor(dc, RGB(p.c >> 16 & 255, p.c >> 8 & 255, p.c & 255)); put(dc, p.f, x, y, b + i, p.z - i, ln); if (p.under) { RECT r; COLORREF bk = SetBkColor(dc, GetTextColor(dc)); r.left = x; r.right = x + w; r.top = y + ln - (ln + 4) / 8 - 1; r.bottom = r.top + 1; ExtTextOutA(dc, 0, 0, ETO_OPAQUE, &r, "", 0, NULL); SetBkColor(dc, bk); } SetTextColor(dc, was); }
        x += w; i = p.z;
    }
}
/* goes through the lines: draws them (on 1), or finds the size (0), or what is at a point (2), or puts the elements in it to their places (3) */
static void lines(XE *e, HDC dc, float wide, int on, int x, int y, int w, SIZE *z)
{
    int up = 0, down = 0, n = 0, i, k, last, ln, wrap = xe_i(e, "TextWrapping", 1) != 1, al = xe_i(e, "TextAlignment", 1), max = xe_i(e, "MaxLines", 0), c = 0; WCHAR *b = words(e, &n); TXF *f = font(e, &ln); int lim = wide > 30000 ? 30000 : (int)(wide + 0.5f); double lh = xe_d(e, "LineHeight", 0);
    z->cx = z->cy = 0; if (!b) return;
    for (i = 0; i < n && sign_(b[i]); i++) ; if (n && i == n) ln = g_em;       /* (that font has no room above and below) */
    for (i = 0; i < g_nsp; i++) { PART p; rich(e, f, g_sp[i].a, n, &p); if (p.f != f && p.f->lh > ln) ln = p.f->lh; }
    for (i = 0; i < g_nsp; i++) if (g_sp[i].box) { int q = (int)(g_sp[i].box->dh * g_z + 0.5f) + f->lh - f->base; if (q > ln) ln = q; }
    if (lh > ln) ln = (int)lh; if (n && !sign_(b[0])) { int t = xe_i(e, "TextLineBounds", 0), feet = (ln - f->lh) / 2 + f->base; if (t & 1) up = feet - f->h * 7 / 10; if (t & 2) down = ln - feet; if (up < 0) up = 0; }          /* the first line from the top of its capitals, the last to the letters' feet */
    for (i = 0; i <= n; ) {
        for (k = i; k < n && b[k] != '\n' && b[k] != '\r'; k++) ;
        if (wrap && rich_w(e, f, b, i, k) > lim) {          /* as many words as fit */
            int a = i + 1, q = k, m; while (a < q) { m = (a + q + 1) / 2; if (rich_w(e, f, b, i, m) <= lim) a = m; else q = m - 1; }
            for (last = a; last > i && b[last] != ' '; last--) ; if (last <= i) last = a; k = last;
        }
        { int cx = rich_w(e, f, b, i, k), at = al == 0 ? (w - cx) / 2 : al == 2 ? w - cx : 0; if (cx > z->cx) z->cx = cx; if (on && k > i) rich_put(e, dc, f, x + (at > 0 ? at : 0), y - up + z->cy, b, i, k, ln, on); }
        z->cy += ln; if (max && ++c >= max) break;
        i = k; if (i < n && b[i] == '\r') i++; if (i < n && b[i] == '\n') i++; else if (i < n && b[i] == ' ') i++; else if (i >= n) break;
    }
    z->cy -= up + down; wrt_free(b);
}

/* the Hyperlink at a point of the window; NULL */
WO *xe_link(XE *e, float px, float py)
{
    float x, y, p[4], f = 1; XE *q; SIZE z; HDC dc; int i; if (!e || e->type != ET_TEXT || e->icon || (!wrt_prop(e->o, "Inlines") && !wrt_prop(e->o, "Blocks"))) return NULL; for (q = e->up; q; q = q->up) if (q->type == ET_VIEWBOX && q->z > 0) f *= q->z;
    xe_where(e, &x, &y); thick(e, "Padding", p); for (i = 0; i < 4; i++) p[i] *= f; g_px = (int)px; g_py = (int)py; g_plink = NULL; g_z = f; dc = GetDC(NULL); lines(e, dc, e->w * f - p[0] - p[2] + (f == 1 ? 0.6f : 1.6f), 2, (int)(x + p[0] + 0.5f), (int)(y + p[1] + 0.5f), (int)(e->w * f - p[0] - p[2]), &z); ReleaseDC(NULL, dc); g_z = 1; return g_plink;
}

/* ---- pictures -------------------------------------------------------------------------------- */
/* a file by way of the Windows Imaging Component (the system's or ReactOS's): 32-bit pixels, blue green red alpha */
static BYTE *png(const WCHAR *file, int *w, int *h)
{
    typedef BYTE *(WINAPI *P)(const BYTE *, DWORD, int *, int *); P f = (P)wrt_shim("RexPngBGRA"); HANDLE t; DWORD n, got = 0; BYTE *d, *p, *b = NULL; char a[MAX_PATH]; HS s = hs_new(file, -1); hs_to_a(s, a, sizeof a); hs_del(s);
    if (!f || (t = wrt_open(a)) == INVALID_HANDLE_VALUE) return NULL; n = GetFileSize(t, NULL);
    if (n > 40 && n < 0x2000000UL && (d = (BYTE *)wrt_alloc(n)) != NULL) { if (ReadFile(t, d, n, &got, NULL) && got == n && !memcmp(d + 1, "PNG\r\n", 5) && (p = f(d, n, w, h)) != NULL) { if ((b = (BYTE *)wrt_alloc((DWORD)*w * *h * 4)) != NULL) memcpy(b, p, (DWORD)*w * *h * 4); HeapFree(GetProcessHeap(), 0, p); } wrt_free(d); }
    CloseHandle(t); return b;
}
static BYTE *decode(const WCHAR *file, int *w, int *h)
{
    static const GUID CF = { 0xCACAF262, 0x9370, 0x4615, { 0xA1, 0x3B, 0x9F, 0x55, 0x39, 0xDA, 0x4C, 0x0A } }, IF = { 0xEC5EC8A9, 0xC395, 0x4314, { 0x9C, 0x77, 0x54, 0xD7, 0xA9, 0x35, 0xFF, 0x70 } }, BGRA = { 0x6FDDC324, 0x4E03, 0x4BFE, { 0xB1, 0x85, 0x3D, 0x77, 0x76, 0x8D, 0xC9, 0x0F } };
    typedef HRESULT (WINAPI *P)(const GUID *, void *, DWORD, const GUID *, void **); P mk = (P)wrt_shim("CoCreateInstance"); void *f = NULL, *d = NULL, *r = NULL, *c = NULL; BYTE *b = NULL; HMODULE ole; HRESULT hr;
    if ((b = png(file, w, h)) != NULL) return b;             /* (REX's own way: no other library has to be there for it) */
    if (!mk && (ole = LoadLibraryA("OLE32.DLL")) != NULL) mk = (P)GetProcAddress(ole, "CoCreateInstance");
    if (!mk || FAILED(hr = mk(&CF, NULL, 1, &IF, &f))) { wrt_once("no Windows Imaging Component:", "pictures are left out"); return NULL; }
#define M(p, n, t) ((HRESULT (WINAPI *) t)VT(p)[n])
    if (SUCCEEDED(M(f, 3, (void *, const WCHAR *, const GUID *, DWORD, int, void **))(f, file, NULL, 0x80000000UL, 0, &d)) && SUCCEEDED(M(d, 13, (void *, UINT, void **))(d, 0, &r)) && SUCCEEDED(M(f, 10, (void *, void **))(f, &c)) &&
        SUCCEEDED(M(c, 8, (void *, void *, const GUID *, int, void *, double, int))(c, r, &BGRA, 0, NULL, 0.0, 0)) && SUCCEEDED(M(c, 3, (void *, int *, int *))(c, w, h)) && *w > 0 && *h > 0 && *w < 20000 && *h < 20000 && (b = (BYTE *)wrt_alloc((DWORD)*w * *h * 4)) != NULL)
        if (FAILED(M(c, 7, (void *, const void *, UINT, UINT, BYTE *))(c, NULL, (UINT)*w * 4, (UINT)*w * *h * 4, b))) { wrt_free(b); b = NULL; }
    if (c) RELEASE(c); if (r) RELEASE(r); if (d) RELEASE(d); RELEASE(f);
    return b;
}
typedef struct { int w, h; BYTE *b; int bw, bh; char *svg; DWORD n; } PICT;           /* w, h: its size; bw, bh: that of the pixels b (an SVG is drawn anew for each size: svg, its text) */
static int svg(const WCHAR *file, PICT *p)
{
    char a[MAX_PATH]; HS s = hs_new(file, -1); HANDLE t; DWORD n, got = 0; char *d; int i, ok = 0; hs_to_a(s, a, sizeof a); hs_del(s); if ((t = wrt_open(a)) == INVALID_HANDLE_VALUE) return 0; n = GetFileSize(t, NULL);
    if (n > 10 && n < 0x800000UL && (d = (char *)wrt_alloc(n + 1)) != NULL) { if (ReadFile(t, d, n, &got, NULL) && got == n) { d[n] = 0; for (i = 0; i < 4 && (d[i] & 0x80 || d[i] == ' ' || d[i] == '\r' || d[i] == '\n'); i++) ; ok = d[i] == '<' && strstr(d, "<svg") && svg_size(d, n, &p->w, &p->h); } if (ok) { p->svg = d; p->n = n; } else wrt_free(d); } CloseHandle(t); return ok;
}
static void svg_as(PICT *p, int w, int h) { BYTE *b; if (!p->svg || (p->b && p->bw == w && p->bh == h) || (b = svg_draw(p->svg, p->n, w, h)) == NULL) return; wrt_free(p->b); p->b = b; p->bw = w; p->bh = h; }
void xp_give(WO *s, int w, int h, BYTE *px)
{ PICT p; WP *q = wrt_prop(s, "*pic"); XW *x; if (q) { PICT *old = (PICT *)(q->size > 16 ? q->v.p : (void *)&q->v); wrt_free(old->b); } memset(&p, 0, sizeof p); p.w = p.bw = w; p.h = p.bh = h; p.b = px; wrt_put(s, "*pic", 'v', &p, sizeof p); for (x = xw_list; x; x = x->next) xw_dirty(x); }
static PICT *picture(XE *e)                                  /* what an Image shows; kept with its source */
{
    WO *s = wo_inner(wrt_get_o(e->o, "Source")); HS f; PICT p, *r; void *u; WO *a;
    if (!s) return NULL;
    { WP *q = wrt_prop(s, "*pic"); if (q) return (PICT *)(q->size > 16 ? q->v.p : (void *)&q->v); }
    if (wo_is(s, WUX "Media.Imaging.SurfaceImageSource")) return NULL;          /* (nothing drawn yet: wrtsurf.c) */
    memset(&p, 0, sizeof p); u = wrt_get_o(s, "UriSource"); f = u ? wrt_uri_file(u) : NULL;
    if (f) { if (svg(hs_raw(f, NULL), &p)) svg_as(&p, p.w, p.h); else { p.b = decode(hs_raw(f, NULL), &p.w, &p.h); p.bw = p.w; p.bh = p.h; } if (!p.b) { char n[MAX_PATH]; hs_to_a(f, n, sizeof n); wrt_once("a picture cannot be read:", n); } hs_del(f); }
    wrt_put(s, "*pic", 'v', &p, sizeof p); wrt_put_i(s, "PixelWidth", p.w); wrt_put_i(s, "PixelHeight", p.h);
    if ((a = xa_args(WUX "RoutedEventArgs", NULL)) != NULL) { if (p.b) wrt_fire_own(e->o, "ImageOpened", wo_def(a)); wo_rel(a); }
    { WP *q = wrt_prop(s, "*pic"); r = q ? (PICT *)(q->size > 16 ? q->v.p : (void *)&q->v) : NULL; } return r;
}

/* ---- Path, Polygon, Polyline: lines and Bezier curves -------------------------------------------- */
void xg_add(GEO *g, float x, float y, int t)
{
    if (g->n == g->cap) { int c = g->cap * 2 + 64; float *p = (float *)wrt_alloc(c * 8); BYTE *q = (BYTE *)wrt_alloc(c); if (!p || !q) { wrt_free(p); wrt_free(q); return; } if (g->n) { memcpy(p, g->p, g->n * 8); memcpy(q, g->t, g->n); } wrt_free(g->p); wrt_free(g->t); g->p = p; g->t = q; g->cap = c; }
    if (!g->n) { g->x0 = g->x1 = x; g->y0 = g->y1 = y; } g->x0 = MINF(g->x0, x); g->y0 = MINF(g->y0, y); g->x1 = MAXF(g->x1, x); g->y1 = MAXF(g->y1, y); g->p[2 * g->n] = x; g->p[2 * g->n + 1] = y; g->t[g->n++] = (BYTE)t;
}
void xg_arc(GEO *g, double x0, double y0, double rx, double ry, double rot, int large, int sweep, double x, double y)       /* an elliptical arc as curves (SVG 1.1, F.6) */
{
    double c = cos(rot), s = sin(rot), dx = (x0 - x) / 2, dy = (y0 - y) / 2, a = c * dx + s * dy, b = -s * dx + c * dy, q, cx, cy, ux, uy, t0, dt, mx, my; int n, i; rx = fabs(rx); ry = fabs(ry);
    if (rx < 1e-6 || ry < 1e-6) { xg_add(g, (float)x, (float)y, 1); return; } q = a * a / (rx * rx) + b * b / (ry * ry); if (q > 1) { q = sqrt(q); rx *= q; ry *= q; }
    q = (rx * rx * ry * ry - rx * rx * b * b - ry * ry * a * a) / (rx * rx * b * b + ry * ry * a * a + 1e-30); q = q > 0 ? sqrt(q) : 0; if (large == sweep) q = -q; ux = q * rx * b / ry; uy = -q * ry * a / rx; cx = c * ux - s * uy + (x0 + x) / 2; cy = s * ux + c * uy + (y0 + y) / 2;
    t0 = atan2((b - uy) / ry, (a - ux) / rx); dt = atan2((-b - uy) / ry, (-a - ux) / rx) - t0; if (sweep && dt < 0) dt += 6.283185307179586; else if (!sweep && dt > 0) dt -= 6.283185307179586; n = (int)(fabs(dt) / 1.5707963) + 1; dt /= n; q = 4.0 / 3.0 * tan(dt / 4);
    for (i = 0; i < n; i++, t0 += dt) { double c0 = cos(t0), s0 = sin(t0), c1 = cos(t0 + dt), s1 = sin(t0 + dt), p[3][2]; int k; p[0][0] = c0 - q * s0; p[0][1] = s0 + q * c0; p[1][0] = c1 + q * s1; p[1][1] = s1 - q * c1; p[2][0] = c1; p[2][1] = s1; for (k = 0; k < 3; k++) { mx = p[k][0] * rx; my = p[k][1] * ry; xg_add(g, (float)(c * mx - s * my + cx), (float)(s * mx + c * my + cy), 2); } }
}
static void g_wide(GEO *g, const WCHAR *p, UINT n);
static void g_text(GEO *g, HS s) { UINT n; const WCHAR *p = hs_raw(s, &n); g_wide(g, p, n); }
void xg_svg(GEO *g, const char *t, int n) { WCHAR *w = (WCHAR *)wrt_alloc((n + 1) * 2); int i; if (!w) return; for (i = 0; i < n; i++) w[i] = (BYTE)t[i]; g_wide(g, w, (UINT)n); wrt_free(w); }
static void g_wide(GEO *g, const WCHAR *p, UINT n)           /* "M 0,0 L 10,5 C ... Z" */
{
    const WCHAR *e; char cmd = 0, was = 0; double v[7], x = 0, y = 0, sx = 0, sy = 0, cx = 0, cy = 0; char num[40]; int k, need, i, rel; if (!p) return; e = p + n;
    for (;;) {
        while (p < e && (*p == ' ' || *p == ',' || *p == '\n' || *p == '\r' || *p == '\t')) p++; if (p >= e) break;
        if ((*p | 32) >= 'a' && (*p | 32) <= 'z') { cmd = (char)*p++; if ((cmd | 32) == 'z') { if (g->n) g->t[g->n - 1] |= 8; x = sx; y = sy; was = cmd; continue; } if ((cmd | 32) == 'f') { while (p < e && *p == ' ') p++; p++; continue; } } else if (!cmd || (cmd | 32) == 'z') break;
        rel = cmd >= 'a'; switch (cmd | 32) { case 'm': case 'l': case 't': need = 2; break; case 'h': case 'v': need = 1; break; case 'c': need = 6; break; case 's': case 'q': need = 4; break; case 'a': need = 7; break; default: return; }
        for (k = 0; k < need; k++) { while (p < e && (*p == ' ' || *p == ',' || *p == '\n' || *p == '\r' || *p == '\t')) p++; i = 0; if (p < e && (*p == '-' || *p == '+')) num[i++] = (char)*p++; while (p < e && i < 38 && ((*p >= '0' && *p <= '9') || (*p == '.' && !memchr(num, '.', i)) || ((*p | 32) == 'e' && i) || ((*p == '-' || *p == '+') && i && (num[i - 1] | 32) == 'e'))) { num[i++] = (char)*p++; if ((cmd | 32) == 'a' && (k == 3 || k == 4)) break; } if (!i) return; num[i] = 0; v[k] = atof(num); }
        switch (cmd | 32) {
        case 'm': x = v[0] + (rel ? x : 0); y = v[1] + (rel ? y : 0); sx = x; sy = y; xg_add(g, (float)x, (float)y, 0); was = cmd; cmd = rel ? 'l' : 'L'; continue;
        case 'l': x = v[0] + (rel ? x : 0); y = v[1] + (rel ? y : 0); xg_add(g, (float)x, (float)y, 1); break;
        case 'h': x = v[0] + (rel ? x : 0); xg_add(g, (float)x, (float)y, 1); break; case 'v': y = v[0] + (rel ? y : 0); xg_add(g, (float)x, (float)y, 1); break;
        case 'c': case 's': { double a, b; if ((cmd | 32) == 's') { v[5] = v[3]; v[4] = v[2]; v[3] = v[1]; v[2] = v[0]; a = (was | 32) == 'c' || (was | 32) == 's' ? 2 * x - cx : x; b = (was | 32) == 'c' || (was | 32) == 's' ? 2 * y - cy : y; } else { a = v[0] + (rel ? x : 0); b = v[1] + (rel ? y : 0); } if (rel) for (k = 2; k < 6; k += 2) { v[k] += x; v[k + 1] += y; } xg_add(g, (float)a, (float)b, 2); xg_add(g, (float)v[2], (float)v[3], 2); xg_add(g, (float)v[4], (float)v[5], 2); cx = v[2]; cy = v[3]; x = v[4]; y = v[5]; break; }
        case 'q': case 't': { double a, b; if ((cmd | 32) == 't') { a = (was | 32) == 'q' || (was | 32) == 't' ? 2 * x - cx : x; b = (was | 32) == 'q' || (was | 32) == 't' ? 2 * y - cy : y; v[2] = v[0]; v[3] = v[1]; } else { a = v[0] + (rel ? x : 0); b = v[1] + (rel ? y : 0); } if (rel) { v[2] += x; v[3] += y; } xg_add(g, (float)(x + (a - x) * 2 / 3), (float)(y + (b - y) * 2 / 3), 2); xg_add(g, (float)(v[2] + (a - v[2]) * 2 / 3), (float)(v[3] + (b - v[3]) * 2 / 3), 2); xg_add(g, (float)v[2], (float)v[3], 2); cx = a; cy = b; x = v[2]; y = v[3]; break; }
        default: if (rel) { v[5] += x; v[6] += y; } xg_arc(g, x, y, v[0], v[1], v[2] * 0.017453292519943295, v[3] != 0, v[4] != 0, v[5], v[6]); x = v[5]; y = v[6]; break;
        }
        was = cmd;
    }
}
static void g_pts(GEO *g, WO *v, int t) { DWORD i; if (v) for (i = 0; i < wv_n(v); i++) { FPOINT *q = (FPOINT *)(wv_of(v)->b + i * wv_of(v)->z); xg_add(g, q->x, q->y, t < 0 ? i > 0 : t); } }
static void g_of(GEO *g, WO *d, int depth)                   /* a Geometry object */
{
    HS s; WO *v, *f, *w, *q; DWORD i, k; FPOINT p; float r[4]; if (!d || depth > 6) return;
    if ((s = wrt_get_s(d, "*path")) != NULL) { g_text(g, s); return; }
    if ((v = wo_of(wrt_get_o(d, "Children"))) != NULL) { for (i = 0; i < wv_n(v); i++) g_of(g, wo_inner(wv_at(v, i)), depth + 1); return; }
    if (wo_is(d, WUX "Media.RectangleGeometry")) { if (wrt_get(d, "Rect", r, 16)) { xg_add(g, r[0], r[1], 0); xg_add(g, r[0] + r[2], r[1], 1); xg_add(g, r[0] + r[2], r[1] + r[3], 1); xg_add(g, r[0], r[1] + r[3], 9); } return; }
    if (wo_is(d, WUX "Media.EllipseGeometry")) { double rx = wrt_get_d(d, "RadiusX", 0), ry = wrt_get_d(d, "RadiusY", 0); p.x = p.y = 0; wrt_get(d, "Center", &p, 8); xg_add(g, (float)(p.x - rx), p.y, 0); xg_arc(g, p.x - rx, p.y, rx, ry, 0, 0, 1, p.x + rx, p.y); xg_arc(g, p.x + rx, p.y, rx, ry, 0, 0, 1, p.x - rx, p.y); if (g->n) g->t[g->n - 1] |= 8; return; }
    if (wo_is(d, WUX "Media.LineGeometry")) { p.x = p.y = 0; wrt_get(d, "StartPoint", &p, 8); xg_add(g, p.x, p.y, 0); p.x = p.y = 0; wrt_get(d, "EndPoint", &p, 8); xg_add(g, p.x, p.y, 1); return; }
    if ((v = wo_of(wrt_get_o(d, "Figures"))) != NULL) for (i = 0; i < wv_n(v); i++) if ((f = wo_inner(wv_at(v, i))) != NULL) {
        p.x = p.y = 0; wrt_get(f, "StartPoint", &p, 8); xg_add(g, p.x, p.y, 0);
        if ((w = wo_of(wrt_get_o(f, "Segments"))) != NULL) for (k = 0; k < wv_n(w); k++) if ((q = wo_inner(wv_at(w, k))) != NULL) {
            FPOINT last; last.x = g->p[2 * g->n - 2]; last.y = g->p[2 * g->n - 1]; p.x = p.y = 0;
            if (wrt_get(q, "Point3", &p, 8)) { FPOINT a; memset(&a, 0, 8); wrt_get(q, "Point1", &a, 8); xg_add(g, a.x, a.y, 2); memset(&a, 0, 8); wrt_get(q, "Point2", &a, 8); xg_add(g, a.x, a.y, 2); xg_add(g, p.x, p.y, 2); }
            else if (wo_is(q, WUX "Media.ArcSegment")) { FSIZE z; z.w = z.h = 0; wrt_get(q, "Size", &z, 8); wrt_get(q, "Point", &p, 8); xg_arc(g, last.x, last.y, z.w, z.h, wrt_get_d(q, "RotationAngle", 0) * 0.017453292519943295, wrt_get_i(q, "IsLargeArc", 0), wrt_get_i(q, "SweepDirection", 0), p.x, p.y); }
            else if (wo_is(q, WUX "Media.PolyBezierSegment")) g_pts(g, wo_of(wrt_get_o(q, "Points")), 2); else if (wrt_get_o(q, "Points")) g_pts(g, wo_of(wrt_get_o(q, "Points")), 1); else if (wrt_get(q, "Point", &p, 8)) xg_add(g, p.x, p.y, 1);
        }
        if (wrt_get_i(f, "IsClosed", 0) && g->n) g->t[g->n - 1] |= 8;
    }
}
void xg_free(GEO *g) { wrt_free(g->p); wrt_free(g->t); memset(g, 0, sizeof *g); }
static void g_shape(XE *e, GEO *g) { memset(g, 0, sizeof *g); if (wo_is(e->o, WUX "Shapes.Path")) g_of(g, wo_inner(wrt_get_o(e->o, "Data")), 0); else { g_pts(g, wo_of(wrt_get_o(e->o, "Points")), -1); if (g->n && wo_is(e->o, WUX "Shapes.Polygon")) g->t[g->n - 1] |= 8; } }
static void g_scale(XE *e, const GEO *g, float w, float h, float *sx, float *sy, float *ox, float *oy)       /* Stretch: 0 as it is, 1 to fill, 2 as large as fits, 3 so that all is covered */
{
    int how = xe_i(e, "Stretch", 0); float gw = g->x1 - g->x0, gh = g->y1 - g->y0; *sx = *sy = 1; *ox = *oy = 0; if (!how || !g->n) return;
    *sx = gw > 0 && w < INF ? w / gw : 0; *sy = gh > 0 && h < INF ? h / gh : 0; if (!*sx) *sx = *sy ? *sy : 1; if (!*sy) *sy = *sx; if (how == 2) *sx = *sy = MINF(*sx, *sy); else if (how == 3) *sx = *sy = MAXF(*sx, *sy); *ox = -g->x0 * *sx; *oy = -g->y0 * *sy;
}

/* ---- how much room ------------------------------------------------------------------------------ */
typedef struct { float v, min, max, size, want; int type; } TRK;   /* a row or a column: type 0 by its content, 1 pixels, 2 its share of the rest */
typedef struct { int nr, nc; TRK *r, *c; } GRD;
static void thick(XE *e, const char *k, float *m) { double d[4]; int i; if (wrt_get(e->o, k, d, 32)) for (i = 0; i < 4; i++) m[i] = (float)d[i]; else m[0] = m[1] = m[2] = m[3] = 0; if (e->type == ET_PRESENT && k[0] == 'P' && wrt_get(e->o, "ContentMargin", d, 32)) for (i = 0; i < 4; i++) m[i] += (float)d[i]; }          /* (of a ListViewItemPresenter) */
static int tracks(XE *e, const char *k, const char *size, const char *mn, const char *mx, TRK **out)
{
    WO *v = wo_of(wrt_get_o(e->o, k)); int n = v ? (int)wv_n(v) : 0, i; TRK *t = (TRK *)wrt_alloc((n + 1) * sizeof *t); struct { double v; int t, z; } g;
    *out = t; if (!t) return 0;
    if (!n) { t->type = 2; t->v = 1; t->max = INF; return 1; }
    for (i = 0; i < n; i++) { WO *o = wo_inner(wv_at(v, i)); if (o && wrt_get(o, size, &g, 16)) { t[i].type = g.t; t[i].v = (float)g.v; } else { t[i].type = 2; t[i].v = 1; } t[i].min = o ? (float)wrt_get_d(o, mn, 0) : 0; { double d = o ? wrt_get_d(o, mx, 1e30) : 1e30; t[i].max = num(d) ? (float)d : INF; } }
    return n;
}
static float share(TRK *t, int n, float all)                 /* the rest among those with a star; the sum */
{
    int i, again; float rest, sum = 0, w;
    if (all < INF) do {                                      /* (added up anew each time: what is left of a difference would be a share as well) */
        again = 0; rest = all; w = 0; for (i = 0; i < n; i++) if (t[i].type != 2) rest -= t[i].size; else w += t[i].v; if (rest < 0) rest = 0; if (w <= 0) { for (i = 0; i < n; i++) if (t[i].type == 2) t[i].size = t[i].min; break; }          /* ("0*") */
        for (i = 0; i < n; i++) if (t[i].type == 2) { float s = rest * t[i].v / w; if (s < t[i].min || s > t[i].max) { t[i].size = s < t[i].min ? t[i].min : t[i].max; t[i].type = 3; again = 1; break; } t[i].size = s; }
    } while (again);
    for (i = 0; i < n; i++) { if (t[i].type == 3) t[i].type = 2; sum += t[i].size; }
    return sum;
}
static float sum(const TRK *t, int a, int n, int max) { float s = 0; for (; n > 0 && a < max; n--, a++) s += t[a].size; return s; }
static void cell(XE *k, const GRD *g, int *r, int *c, int *rs, int *cs)
{ *r = xe_i(k, "Grid.Row", 0); *c = xe_i(k, "Grid.Column", 0); *rs = xe_i(k, "Grid.RowSpan", 1); *cs = xe_i(k, "Grid.ColumnSpan", 1); if (*r >= g->nr) *r = g->nr - 1; if (*c >= g->nc) *c = g->nc - 1; if (*r < 0) *r = 0; if (*c < 0) *c = 0; if (*rs > g->nr - *r) *rs = g->nr - *r; if (*cs > g->nc - *c) *cs = g->nc - *c; }
static int has(const TRK *t, int a, int n, int type) { for (; n > 0; n--, a++) if (t[a].type == type) return 1; return 0; }
static void grid(XE *e, float w, float h)
{
    GRD *g = (GRD *)e->x_; XE *k; int i, r, c, rs, cs, pass; float pad[4], gx = (float)xe_d(e, "ColumnSpacing", 0), gy = (float)xe_d(e, "RowSpacing", 0);
    if (g) { wrt_free(g->r); wrt_free(g->c); wrt_free(g); }
    e->x_ = g = (GRD *)wrt_alloc(sizeof *g); if (!g) return;
    thick(e, "Padding", pad); w -= pad[0] + pad[2]; h -= pad[1] + pad[3];
    g->nr = tracks(e, "RowDefinitions", "Height", "MinHeight", "MaxHeight", &g->r); g->nc = tracks(e, "ColumnDefinitions", "Width", "MinWidth", "MaxWidth", &g->c); if (!g->r || !g->c) return;
    w -= gx * (g->nc - 1); h -= gy * (g->nr - 1);
    for (i = 0; i < g->nr; i++) if (g->r[i].type == 1) g->r[i].size = MINF(MAXF(g->r[i].v, g->r[i].min), g->r[i].max); else g->r[i].size = g->r[i].min;
    for (i = 0; i < g->nc; i++) if (g->c[i].type == 1) g->c[i].size = MINF(MAXF(g->c[i].v, g->c[i].min), g->c[i].max); else g->c[i].size = g->c[i].min;
    for (pass = 0; pass < 2; pass++) for (k = e->kid; k; k = k->next) {           /* columns: first what is in those that go by their content */
        int star; cell(k, g, &r, &c, &rs, &cs); star = has(g->c, c, cs, 2) && w < INF; if (star || (pass && w < INF)) continue; if (pass && !has(g->c, c, cs, 2)) continue;
        xe_measure(k, INF, has(g->r, r, rs, 1) && rs == 1 ? g->r[r].size : INF); if (cs == 1) { if (g->c[c].type != 1 && k->dw > g->c[c].size) g->c[c].size = MINF(k->dw, g->c[c].max); } else { float have = sum(g->c, c, cs, g->nc); if (k->dw > have) for (i = c + cs - 1; i >= c; i--) if (g->c[i].type != 1) { g->c[i].size += k->dw - have; break; } }
    }
    share(g->c, g->nc, w);
    for (pass = 0; pass < 2; pass++) { if (pass) share(g->r, g->nr, h); for (k = e->kid; k; k = k->next) {           /* rows, with the widths known */
        int star; float cw, ch; cell(k, g, &r, &c, &rs, &cs); star = has(g->r, r, rs, 2) && h < INF; if (star != pass) continue;
        cw = sum(g->c, c, cs, g->nc) + gx * (cs - 1); ch = star ? sum(g->r, r, rs, g->nr) + gy * (rs - 1) : has(g->r, r, rs, 1) && rs == 1 ? g->r[r].size : INF; xe_measure(k, cw, ch);
        if (!star) { if (rs == 1) { if (g->r[r].type != 1 && k->dh > g->r[r].size) g->r[r].size = MINF(k->dh, g->r[r].max); } else { float have = sum(g->r, r, rs, g->nr); if (k->dh > have) for (i = r + rs - 1; i >= r; i--) if (g->r[i].type != 1) { g->r[i].size += k->dh - have; break; } } }
    } }
    {   /* what it wants: stars count as much as what is in them */
        float sw = 0, sh = 0; for (i = 0; i < g->nc; i++) g->c[i].want = g->c[i].min; for (i = 0; i < g->nr; i++) g->r[i].want = g->r[i].min;          /* (a share itself is not kept from being smaller than what is in it: that is cut off) */
        for (k = e->kid; k; k = k->next) { cell(k, g, &r, &c, &rs, &cs); if (cs == 1 && g->c[c].type == 2 && w < INF && k->dw > g->c[c].want) g->c[c].want = MINF(k->dw, g->c[c].max); if (rs == 1 && g->r[r].type == 2 && h < INF && k->dh > g->r[r].want) g->r[r].want = MINF(k->dh, g->r[r].max); if (cs > 1 && k->dw > sw) sw = k->dw; if (rs > 1 && k->dh > sh) sh = k->dh; }
        e->uw = gx * (g->nc - 1); for (i = 0; i < g->nc; i++) { e->uw += g->c[i].type == 2 ? g->c[i].want : g->c[i].size; } e->uh = gy * (g->nr - 1); for (i = 0; i < g->nr; i++) e->uh += g->r[i].type == 2 ? g->r[i].want : g->r[i].size;
        if (w >= INF) { e->uw = gx * (g->nc - 1) + sum(g->c, 0, g->nc, g->nc); } if (h >= INF) e->uh = gy * (g->nr - 1) + sum(g->r, 0, g->nr, g->nr);
        e->uw = MAXF(e->uw, sw) + pad[0] + pad[2]; e->uh = MAXF(e->uh, sh) + pad[1] + pad[3];
    }
}
static int across(XE *e) { return wo_is(e->o, WUC "Primitives.PivotHeaderPanel") ? 1 : e->type == ET_ITEMS ? wo_is(e->o, WUC "FlipView") || wo_is(e->o, WUC "Pivot") : xe_i(e, "Orientation", 0) == 1; }
static void wrap(XE *e, float w, float h, int on)            /* ItemsWrapGrid, WrapGrid: all of one size, in rows (or columns); on: they get their places */
{
    XE *k; float cw = (float)xe_d(e, "ItemWidth", 0), ch = (float)xe_d(e, "ItemHeight", 0), p[4], x, y; int down = wrt_prop(e->o, "Orientation") && xe_i(e, "Orientation", 1) == 0, max = xe_i(e, "MaximumRowsOrColumns", 0), per, n = 0; thick(e, "Padding", p); w -= p[0] + p[2]; h -= p[1] + p[3];
    if (!(cw > 0)) cw = 0; if (!(ch > 0)) ch = 0; for (k = e->kid; k; k = k->next) { if (!on) xe_measure(k, cw > 0 ? cw : INF, ch > 0 ? ch : INF); n++; } if (!n) return;
    if (cw == 0) for (k = e->kid; k; k = k->next) cw = MAXF(cw, k->dw); if (ch == 0) for (k = e->kid; k; k = k->next) ch = MAXF(ch, k->dh); if (cw < 1) cw = 1; if (ch < 1) ch = 1;
    per = down ? (h < INF ? (int)((h + 0.5f) / ch) : n) : (w < INF ? (int)((w + 0.5f) / cw) : n); if (max > 0 && per > max) per = max; if (per < 1) per = 1;
    if (!on) { int lines = (n + per - 1) / per, a = per < n ? per : n; e->uw = (down ? lines : a) * cw + p[0] + p[2]; e->uh = (down ? a : lines) * ch + p[1] + p[3]; return; }
    for (n = 0, k = e->kid; k; k = k->next, n++) { x = (float)(down ? n / per : n % per); y = (float)(down ? n % per : n / per); xe_arrange(k, p[0] + x * cw, p[1] + y * ch, cw, ch); }
}
static float zoom(XE *e, float w, float h, float cw, float ch)                    /* Viewbox: how much larger what is in it gets */
{
    int how = xe_i(e, "Stretch", 2), dir = xe_i(e, "StretchDirection", 2); float a = w < INF && cw > 0 ? w / cw : 0, b = h < INF && ch > 0 ? h / ch : 0, z = a > 0 && b > 0 ? how == 3 ? MAXF(a, b) : MINF(a, b) : a > 0 ? a : b; if (z <= 0 || how == 0) return 1;
    if ((dir == 0 && z < 1) || (dir == 1 && z > 1)) z = 1; return z;
}
static void wants(XE *e, float w, float h)
{
    XE *k; float p[4], b[4], gap; SIZE z; HDC dc; int i;
    e->uw = e->uh = 0; kind(e);
    if (e->tpl) { if ((k = e->kid) != NULL) { xe_measure(k, w, h); e->uw = k->dw; e->uh = k->dh; } return; }
    switch (e->type) {
    case ET_GRID: grid(e, w, h); return;
    case ET_STACK: case ET_ITEMS:
        thick(e, "Padding", p); gap = (float)xe_d(e, "Spacing", 0); w -= p[0] + p[2]; h -= p[1] + p[3];
        for (k = e->kid; k; k = k->next) { if (across(e)) xe_measure(k, INF, h); else xe_measure(k, w, INF); if (across(e)) { e->uw += k->dw + (k != e->kid ? gap : 0); e->uh = MAXF(e->uh, k->dh); } else { e->uh += k->dh + (k != e->kid ? gap : 0); e->uw = MAXF(e->uw, k->dw); } }
        e->uw += p[0] + p[2]; e->uh += p[1] + p[3]; return;
    case ET_CANVAS: for (k = e->kid; k; k = k->next) xe_measure(k, INF, INF); return;
    case ET_WRAP: wrap(e, w, h, 0); return;
    case ET_IPRES: it_fresh(e); { int side = 0; for (k = e->kid; k; k = k->next) if (k->type == ET_STACK && across(k)) side = 1; thick(e, "Padding", p); w -= p[0] + p[2]; h -= p[1] + p[3]; for (k = e->kid; k; k = k->next) { xe_measure(k, w, h); if (side) { e->uw += k->dw; e->uh = MAXF(e->uh, k->dh); if (w < INF) w = MAXF(w - k->dw, 0); } else { e->uh += k->dh; e->uw = MAXF(e->uw, k->dw); if (h < INF) h = MAXF(h - k->dh, 0); } } e->uw += p[0] + p[2]; e->uh += p[1] + p[3]; return; }
    case ET_POPUP: return;
    case ET_SPLIT: { float pw, le; XE *c = xe_from(wrt_get_o(e->o, "Content")), *q = xe_from(wrt_get_o(e->o, "Pane")); split_room(e, w, &pw, &le); if (c) { xe_measure(c, w < INF ? MAXF(w - le, 0) : w, h); e->uw = c->dw + le; e->uh = c->dh; } if (q) { xe_measure(q, (float)xe_d(e, "OpenPaneLength", 320), h); if (q->dh > e->uh) e->uh = q->dh; if (pw > e->uw) e->uw = pw; } return; }
    case ET_REL: case ET_PANEL: for (k = e->kid; k; k = k->next) { xe_measure(k, w, h); e->uw = MAXF(e->uw, k->dw); e->uh = MAXF(e->uh, k->dh); } return;
    case ET_BORDER: case ET_PRESENT: case ET_CONTENT: case ET_BUTTON: case ET_CHECK: case ET_RADIO: case ET_TOGGLE: case ET_VIEWBOX:
        thick(e, "Padding", p); thick(e, "BorderThickness", b);
        if (e->type == ET_BUTTON || e->type == ET_TOGGLE) { if (!wrt_prop(e->o, "Padding")) { p[0] = p[2] = 8; p[1] = p[3] = 4; } if (!wrt_prop(e->o, "BorderThickness")) b[0] = b[1] = b[2] = b[3] = 2; if (wo_is(e->o, WUC "HyperlinkButton")) b[0] = b[1] = b[2] = b[3] = 0; } else if (e->type == ET_CHECK || e->type == ET_RADIO) { p[0] = 28; p[1] = p[3] = 5; }
        for (i = 0; i < 4; i++) p[i] += b[i];
        if ((k = e->kid) != NULL) { if (e->type == ET_VIEWBOX) { xe_measure(k, INF, INF); e->z = zoom(e, w, h, k->dw, k->dh); e->uw = k->dw * e->z; e->uh = k->dh * e->z; return; } xe_measure(k, w - p[0] - p[2], h - p[1] - p[3]); e->uw = k->dw; e->uh = k->dh; }
        if (e->type == ET_CHECK || e->type == ET_RADIO) e->uh = MAXF(e->uh, 22);
        e->uw += p[0] + p[2]; e->uh += p[1] + p[3]; return;
    case ET_SCROLL: if ((k = e->kid) != NULL) { XE *v = xe_viewer(e); if (v == e) { thick(e, "Padding", p); w -= p[0] + p[2]; h -= p[1] + p[3]; } else p[0] = p[1] = p[2] = p[3] = 0; xe_measure(k, xe_i(v, "HorizontalScrollMode", 1) && xe_i(v, "HorizontalScrollBarVisibility", 0) != 0 ? INF : w, xe_i(v, "VerticalScrollMode", 1) && xe_i(v, "VerticalScrollBarVisibility", 1) != 0 ? INF : h); e->uw = k->dw + p[0] + p[2]; e->uh = k->dh + p[1] + p[3]; } return;
    case ET_TEXT: if (wrt_prop(e->o, "Inlines") || wrt_prop(e->o, "Blocks")) xe_kids(e); for (k = e->kid; k; k = k->next) xe_measure(k, INF, INF); dc = GetDC(NULL); lines(e, dc, w, 0, 0, 0, 0, &z); ReleaseDC(NULL, dc); thick(e, "Padding", p); e->uw = (float)z.cx + p[0] + p[2]; e->uh = (float)z.cy + p[1] + p[3]; return;
    case ET_BOX: font(e, &i); e->uw = 64; e->uh = (float)i + 12; return;
    case ET_IMAGE: { PICT *q = picture(e); float s = 1; int how = xe_i(e, "Stretch", 2); if (!q || !q->b) return; e->uw = (float)q->w; e->uh = (float)q->h; if (how == 0) return; if (w < INF && h < INF) s = how == 3 ? MAXF(w / q->w, h / q->h) : MINF(w / q->w, h / q->h); else if (w < INF) s = w / q->w; else if (h < INF) s = h / q->h; if (how == 1 && w < INF && h < INF) { e->uw = w; e->uh = h; } else { e->uw = q->w * s; e->uh = q->h * s; } return; }
    case ET_POLY: { GEO g; float sx, sy, ox, oy, t2 = (float)xe_d(e, "StrokeThickness", 1); if (!wrt_get_o(e->o, "Stroke")) t2 = 0; g_shape(e, &g); if (g.n) { g_scale(e, &g, w - t2, h - t2, &sx, &sy, &ox, &oy); if (xe_i(e, "Stretch", 0)) { e->uw = (g.x1 - g.x0) * sx + t2; e->uh = (g.y1 - g.y0) * sy + t2; } else { e->uw = MAXF(g.x1, 0) + t2 / 2; e->uh = MAXF(g.y1, 0) + t2 / 2; } } xg_free(&g); return; }
    case ET_LINE: e->uw = (float)MAXF(xe_d(e, "X1", 0), xe_d(e, "X2", 0)); e->uh = (float)MAXF(xe_d(e, "Y1", 0), xe_d(e, "Y2", 0)); return;
    case ET_PROGRESS: e->uh = 6; return;
    case ET_SLIDER: e->uh = 32; e->uw = 60; return;
    default: return;
    }
}
static void retake(XE *e)                                    /* what a presenter lost to one that nobody sees any more comes back to it */
{
    XE *k = xe_from(wrt_get_o(e->o, "Content")), *u; if (!k || !k->up || k->up == e) return;
    for (u = k->up; u; u = u->up) if (u->type >= 0 && !xe_seen(u)) { for (u = e->up; u; u = u->up) if (u == k || !xe_seen(u)) return; xe_kids(e); return; }
}
static int measured(XE *e, float aw, float ah)
{
    float m[4], iw, ih, x, y; double w = xe_d(e, "Width", 1e300), h = xe_d(e, "Height", 1e300), a = xe_d(e, "MinWidth", 0), b = xe_d(e, "MinHeight", 0), c = xe_d(e, "MaxWidth", 1e300), d = xe_d(e, "MaxHeight", 1e300); int fw = w < 1e29 && num(w), fh = h < 1e29 && num(h);
    kind(e); if (!e->live) { e->live = 1; xa_dress(e, 1); if (e->tab || xe_seen(e)) xt_apply(e); else e->waits = 1; w = xe_d(e, "Width", 1e300); h = xe_d(e, "Height", 1e300); a = xe_d(e, "MinWidth", 0); b = xe_d(e, "MinHeight", 0); c = xe_d(e, "MaxWidth", 1e300); d = xe_d(e, "MaxHeight", 1e300); fw = w < 1e29 && num(w); fh = h < 1e29 && num(h); }
    if (e->tab) { wants(e, aw, ah); return 1; }
    if (!xe_seen(e)) { e->dw = e->dh = 0; return 0; } if (e->waits) { e->waits = 0; xt_apply(e); }          /* (what cannot be seen gets its template when it can) */
    if (e->type == ET_PRESENT && !e->kid && !e->tpl) retake(e);
    thick(e, "Margin", m); iw = fw ? (float)w : aw >= INF ? INF : MAXF(aw - m[0] - m[2], 0); ih = fh ? (float)h : ah >= INF ? INF : MAXF(ah - m[1] - m[3], 0);
    if (num(c) && c < 1e29 && iw > c) iw = (float)c; if (num(d) && d < 1e29 && ih > d) ih = (float)d; if (iw < a) iw = (float)a; if (ih < b) ih = (float)b;
    if (e->tpl && wo_is(e->o, WUC "TwoPaneView")) xt_panes(e, iw, ih);
    if (xe_custom(e, 0, iw, ih, &x, &y)) { e->uw = x; e->uh = y; } else wants(e, iw, ih);
    x = fw ? (float)w : e->uw; y = fh ? (float)h : e->uh; if (num(c) && c < 1e29 && x > c) x = (float)c; if (num(d) && d < 1e29 && y > d) y = (float)d; if (x < a) x = (float)a; if (y < b) y = (float)b;
    e->dw = MAXF(x + m[0] + m[2], 0); e->dh = MAXF(y + m[1] + m[3], 0); if (e->dw > aw) e->dw = aw; if (e->dh > ah) e->dh = ah;
    return 1;
}
static int below(XE *e, int arr) { XE *k; if (e->type == ET_POPUP) return 0; for (k = e->kid; k; k = k->next) if ((arr ? k->ad : k->md) && k->live && xe_seen(k)) return 1; return 0; }
int xe_measure(XE *e, float aw, float ah)                    /* what has not changed since and is asked the same again answers what it did: a program's own classes count on that */
{
    int i, r; float *c; if (e->tab) return measured(e, aw, ah);
    if (!e->md && e->live && !e->waits && e->gen == xw_gen) for (i = 0; i < 2; i++) if ((e->nm & (1 << i)) && e->mc[i][0] == aw && e->mc[i][1] == ah) { c = e->mc[i]; e->dw = c[2]; e->dh = c[3]; e->uw = c[4]; e->uh = c[5]; e->ca = aw; e->ch = ah; return xe_seen(e); }
    if (e->md || e->gen != xw_gen) e->nm = 0; e->gen = xw_gen; e->ad = 1; g_did++;
    r = measured(e, aw, ah); e->md = (BYTE)below(e, 0); e->ca = e->ra = aw; e->ch = e->rh = ah;
    i = (e->nm & 4) ? 1 : 0; c = e->mc[i]; c[0] = aw; c[1] = ah; c[2] = e->dw; c[3] = e->dh; c[4] = e->uw; c[5] = e->uh; e->nm = (BYTE)(((e->nm & 3) | (1 << i)) | (i ? 0 : 4));
    return r;
}
static float place(int al, float room, float want, float *size) { if (al == 3) { *size = room; return 0; } *size = MINF(want, room); return al == 1 ? (room - *size) / 2 : al == 2 ? room - *size : 0; }
static void inner(XE *e, float w, float h)                   /* its children get their places */
{
    XE *k; float p[4], b[4], at = 0, x, y, s, t; int i, r, c, rs, cs;
    if (e->tpl) { if (e->kid) xe_arrange(e->kid, 0, 0, w, h); return; }
    switch (e->type) {
    case ET_GRID: {
        GRD *g = (GRD *)e->x_; float gx = (float)xe_d(e, "ColumnSpacing", 0), gy = (float)xe_d(e, "RowSpacing", 0); if (!g || !g->r || !g->c) return;
        thick(e, "Padding", p); share(g->c, g->nc, w - p[0] - p[2] - gx * (g->nc - 1)); share(g->r, g->nr, h - p[1] - p[3] - gy * (g->nr - 1));
        for (k = e->kid; k; k = k->next) { cell(k, g, &r, &c, &rs, &cs); xe_arrange(k, p[0] + sum(g->c, 0, c, g->nc) + gx * c, p[1] + sum(g->r, 0, r, g->nr) + gy * r, sum(g->c, c, cs, g->nc) + gx * (cs - 1), sum(g->r, r, rs, g->nr) + gy * (rs - 1)); }
        return; }
    case ET_STACK: case ET_ITEMS: { float gap = (float)xe_d(e, "Spacing", 0); thick(e, "Padding", p); at = across(e) ? p[0] : p[1]; for (k = e->kid; k; k = k->next) { if (across(e)) { xe_arrange(k, at, p[1], k->dw, h - p[1] - p[3]); at += k->dw + gap; } else { xe_arrange(k, p[0], at, w - p[0] - p[2], k->dh); at += k->dh + gap; } } return; }
    case ET_WRAP: wrap(e, w, h, 1); return;
    case ET_IPRES: { int side = 0; for (k = e->kid; k; k = k->next) if (k->type == ET_STACK && across(k)) side = 1; thick(e, "Padding", p); x = p[0]; y = p[1]; w -= p[0] + p[2]; h -= p[1] + p[3]; for (k = e->kid; k; k = k->next) { int body = wrt_get_i(k->o, "*items", 0) != 0; if (side) { s = body && !k->next ? MAXF(w - (x - p[0]), k->dw) : k->dw; xe_arrange(k, x, y, s, h); x += s; } else { s = body && !k->next ? MAXF(h - (y - p[1]), k->dh) : k->dh; xe_arrange(k, x, y, w, s); y += s; } } return; }
    case ET_POPUP: return;
    case ET_SPLIT: { float pw, le; XE *z = xe_from(wrt_get_o(e->o, "Content")), *q = xe_from(wrt_get_o(e->o, "Pane")); int right = xe_i(e, "PanePlacement", 0); split_room(e, w, &pw, &le); if (z && z->up == e) xe_arrange(z, right ? 0 : le, 0, MAXF(w - le, 0), h); if (q && q->up == e) xe_arrange(q, right ? w - pw : 0, 0, pw > 0 ? (float)xe_d(e, "OpenPaneLength", 320) : 0, h); return; }
    case ET_TEXT: if (e->kid) { SIZE z; HDC dc = GetDC(NULL); float q[4]; thick(e, "Padding", q); lines(e, dc, w - q[0] - q[2] + 0.6f, 3, (int)q[0], (int)q[1], (int)(w - q[0] - q[2]), &z); ReleaseDC(NULL, dc); } return;
    case ET_CANVAS: for (k = e->kid; k; k = k->next) xe_arrange(k, (float)xe_d(k, "Canvas.Left", 0), (float)xe_d(k, "Canvas.Top", 0), k->dw, k->dh); return;
    case ET_REL: for (k = e->kid; k; k = k->next) { int bo = xe_b(k, "RelativePanel.AlignBottomWithPanel", 0), ri = xe_b(k, "RelativePanel.AlignRightWithPanel", 0), le = xe_b(k, "RelativePanel.AlignLeftWithPanel", 0), to = xe_b(k, "RelativePanel.AlignTopWithPanel", 0); s = le && ri ? w : k->dw; t = bo && to ? h : k->dh; x = ri && !le ? w - s : xe_b(k, "RelativePanel.AlignHorizontalCenterWithPanel", 0) ? (w - s) / 2 : 0; y = bo && !to ? h - t : xe_b(k, "RelativePanel.AlignVerticalCenterWithPanel", 0) ? (h - t) / 2 : 0; xe_arrange(k, x, y, s, t); } return;
    case ET_PANEL: if (!e->tab) for (k = e->kid; k; k = k->next) xe_arrange(k, 0, 0, w, h); return;          /* (its base method, called at the end of its own one, leaves alone what that has placed) */
    case ET_SCROLL: if ((k = e->kid) == NULL) return; if (xe_viewer(e) == e) thick(e, "Padding", p); else p[0] = p[1] = p[2] = p[3] = 0; w = MAXF(w - p[0] - p[2], 0); h = MAXF(h - p[1] - p[3], 0); e->mx = MAXF(k->dw - w, 0); e->my = MAXF(k->dh - h, 0); if (e->sx > e->mx) e->sx = e->mx; if (e->sy > e->my) e->sy = e->my; xe_arrange(k, p[0], p[1], MAXF(w, k->dw), MAXF(h, k->dh)); return;
    case ET_BORDER: case ET_PRESENT: case ET_CONTENT: case ET_BUTTON: case ET_CHECK: case ET_RADIO: case ET_TOGGLE: case ET_VIEWBOX:
        if ((k = e->kid) == NULL) return; if (e->type == ET_VIEWBOX) { e->z = zoom(e, w, h, k->dw, k->dh); xe_arrange(k, (w / e->z - k->dw) / 2, (h / e->z - k->dh) / 2, k->dw, k->dh); return; }
        thick(e, "Padding", p); thick(e, "BorderThickness", b);
        if (e->type == ET_BUTTON || e->type == ET_TOGGLE) { if (!wrt_prop(e->o, "Padding")) { p[0] = p[2] = 8; p[1] = p[3] = 4; } if (!wrt_prop(e->o, "BorderThickness")) b[0] = b[1] = b[2] = b[3] = 2; } else if (e->type == ET_CHECK || e->type == ET_RADIO) { p[0] = 28; p[1] = p[3] = 5; }
        for (i = 0; i < 4; i++) p[i] += b[i];
        w = MAXF(w - p[0] - p[2], 0); h = MAXF(h - p[1] - p[3], 0); s = w; t = h; x = y = 0;
        if (e->type != ET_BORDER) {
            int own = wo_is(e->o, WUC "UserControl") || wo_is(e->o, WUC "Frame"), bt = e->type == ET_BUTTON || e->type == ET_TOGGLE, ha = own ? 3 : xe_i(e, "HorizontalContentAlignment", bt ? 1 : 0), va = own ? 3 : xe_i(e, "VerticalContentAlignment", bt || e->type > ET_CONTENT ? 1 : 0); if (e->type == ET_PRESENT) { ha = xe_i(e, "HorizontalContentAlignment", 3); va = xe_i(e, "VerticalContentAlignment", 3); }
            x = place(ha, w, k->dw, &s); y = place(va, h, k->dh, &t);
        }
        xe_arrange(k, p[0] + x, p[1] + y, s, t); return;
    default: return;
    }
}
void xe_arrange(XE *e, float x, float y, float w, float h)
{
    float m[4], iw, ih, s, t, q, r; double a = xe_d(e, "Width", 1e300), b = xe_d(e, "Height", 1e300), c = xe_d(e, "MaxWidth", 1e300), d = xe_d(e, "MaxHeight", 1e300); int ha, va, fw = a < 1e29 && num(a), fh = b < 1e29 && num(b);
    if (e->tab) { inner(e, w, h); return; }
    if ((e->ca != e->ra || e->ch != e->rh) && e->gen == xw_gen && xe_seen(e)) { e->nm = 0; e->md = 1; xe_measure(e, e->ca, e->ch); }          /* its parts still stand as for the other room it was asked with */
    e->slot[0] = x; e->slot[1] = y; e->slot[2] = w; e->slot[3] = h; if (!xe_seen(e)) { e->w = e->h = 0; return; }
    thick(e, "Margin", m); iw = MAXF(w - m[0] - m[2], 0); ih = MAXF(h - m[1] - m[3], 0); ha = xe_i(e, "HorizontalAlignment", 3); va = xe_i(e, "VerticalAlignment", 3);
    s = fw ? (float)a : ha == 3 ? iw : MINF(e->dw - m[0] - m[2], iw); t = fh ? (float)b : va == 3 ? ih : MINF(e->dh - m[1] - m[3], ih);
    if (num(c) && c < 1e29 && s > c) s = (float)c; if (num(d) && d < 1e29 && t > d) t = (float)d; if (s < 0) s = 0; if (t < 0) t = 0;
    if ((e->type == ET_IMAGE || e->type == ET_VIEWBOX) && ha == 3 && !fw && e->uw < s && xe_i(e, "Stretch", 2) == 2) s = e->uw; if (e->type == ET_IMAGE && va == 3 && !fh && e->uh < t && xe_i(e, "Stretch", 2) == 2) t = e->uh;
    e->x = x + m[0] + (ha == 0 ? 0 : ha == 2 ? iw - s : (iw - s) / 2); e->y = y + m[1] + (va == 0 ? 0 : va == 2 ? ih - t : (ih - t) / 2);
    if (s == iw) e->x = x + m[0]; if (t == ih) e->y = y + m[1];
    if (e->w != s || e->h != t) { if (!e->stamp) { e->stamp = 1; e->ow = e->w; e->oh = e->h; } e->w = s; e->h = t; }
    if (!e->ad && !e->md && s == e->aw && t == e->ah && e->gen == xw_gen) return;
    e->aw = s; e->ah = t; g_did++;
    if (!xe_custom(e, 1, s, t, &q, &r)) inner(e, s, t);
    e->ad = (BYTE)below(e, 1);
}
static void viewport(XE *e)                                 /* EffectiveViewportChanged: what of it can be seen, in its own coordinates */
{
    XW *w = xe_win(e); XE *q; float v[4], x, y, was[4]; WO *a; static const char *const K = "*evp"; if (!w) return; v[0] = v[1] = 0; v[2] = w->w; v[3] = w->h;
    for (q = e->up; q; q = q->up) if (q->type == ET_SCROLL && !q->tpl) { xe_where(q, &x, &y); v[0] = MAXF(v[0], x); v[1] = MAXF(v[1], y); v[2] = MINF(v[2], x + q->w); v[3] = MINF(v[3], y + q->h); }
    xe_where(e, &x, &y); v[2] = MAXF(v[2] - v[0], 0); v[3] = MAXF(v[3] - v[1], 0); v[0] -= x; v[1] -= y; if (wrt_get(e->o, K, was, 16) && !memcmp(was, v, 16)) return; wrt_put(e->o, K, 'v', v, 16);
    if ((a = wo_new(WUX "EffectiveViewportChangedEventArgs")) == NULL) return; wrt_put(a, "EffectiveViewport", 'v', v, 16); wrt_put(a, "MaxViewport", 'v', v, 16); wrt_fire(e->o, "EffectiveViewportChanged", xe_me(e), wo_def(a)); wo_rel(a);
}
static void told(XE *e)                                      /* SizeChanged, for those whose size is another one now */
{
    XE *k, *n;
    if (e->live && wrt_has(e->o, "EffectiveViewportChanged") && xe_seen(e)) { WO *o = e->o; wo_ref(o); viewport(e); e = xe_of(o); wo_rel(o); if (!e) return; }
    if (e->stamp) { e->stamp = 0; if (e->ow != e->w || e->oh != e->h) xe_sized(e, e->ow, e->oh); }
    for (k = e->kid; k; k = n) { n = k->next; told(k); }
}
void xe_sized(XE *e, float ow, float oh)
{
    WO *a; FSIZE s; void *me = e->o->outer ? (void *)e->o->outer : wo_def(e->o); if (!wrt_has(e->o, "SizeChanged") || (a = xa_args(WUX "SizeChangedEventArgs", me)) == NULL) return;
    s.w = ow; s.h = oh; wrt_put(a, "PreviousSize", 'v', &s, 8); s.w = e->w; s.h = e->h; wrt_put(a, "NewSize", 'v', &s, 8); wrt_fire(e->o, "SizeChanged", me, wo_def(a)); wo_rel(a);
}
static int colour_of(XE *e, const char *k, DWORD *c);
static int draws(XE *e) { return (e->type >= ET_BUTTON && !e->tpl) || wrt_get_o(e->o, "Background") || wrt_get_o(e->o, "BorderBrush"); }
static int above(XE *e, XE *panel, int *seen) { XE *k; if (!xe_seen(e)) return 0; if (*seen && e != panel && draws(e) && e->w > 0 && e->h > 0) return 1; if (e == panel) *seen = 1; for (k = e->kid; k; k = k->next) if (above(k, panel, seen)) return 1; return 0; }
static void covers(XW *w, XE *e) { XE *k; int seen = 0; if (e->swap) e->swap = (BYTE)(above(w->root, e, &seen) ? 2 : 1); for (k = e->kid; k; k = k->next) covers(w, k); }
static void dump(XE *e, int depth)                           /* REX_XTREE=1: the tree of elements after each layout, into the trace */
{
    XE *k; char b[300], t[60]; int i; DWORD c = 0; HS s; HS cn = NULL; for (i = 0; i < depth * 2 && i < 80; i++) b[i] = ' '; b[i] = 0; if (e->o->outer) { cn = xa_name(e->o->outer); hs_to_a(cn, t, sizeof t); hs_del(cn); } else { const char *n = e->o->c ? NM(e->o->c->name) : "?", *p; for (p = n; *p; p++) if (*p == '.') n = p + 1; wrt_ncpy(t, n, sizeof t); }
    lstrcatA(b, t); if ((s = wrt_get_s(e->o, "Name")) != NULL) { hs_to_a(s, t, sizeof t); wsprintfA(b + lstrlenA(b), " \"%s\"", t); } wsprintfA(b + lstrlenA(b), " %d,%d %dx%d", (int)e->x, (int)e->y, (int)e->w, (int)e->h); if (!xe_seen(e)) lstrcatA(b, " collapsed"); if (e->tpl) lstrcatA(b, " T"); if (!xe_b(e, "IsHitTestVisible", 1)) lstrcatA(b, " nohit"); if (wo_is(e->o, WUC "Control") && !xe_b(e, "IsEnabled", 1)) lstrcatA(b, " off"); if (xe_i(e, "HorizontalAlignment", 3) != 3 || xe_i(e, "VerticalAlignment", 3) != 3) wsprintfA(b + lstrlenA(b), " al %d%d", xe_i(e, "HorizontalAlignment", 3), xe_i(e, "VerticalAlignment", 3)); if (e->type == ET_GRID && e->x_) { GRD *g = (GRD *)e->x_; int q; lstrcatA(b, " ["); for (q = 0; q < g->nc && q < 6; q++) wsprintfA(b + lstrlenA(b), "%d%c ", (int)g->c[q].size, "ap*"[g->c[q].type % 3]); lstrcatA(b, "]"); }
    { WORD v = 0; if (wrt_get(e->o, "FontWeight", &v, 2) && v != 400) wsprintfA(b + lstrlenA(b), " w%d", v); }
    if (colour_of(e, "Background", &c)) wsprintfA(b + lstrlenA(b), " bg %08lX", c); if (colour_of(e, "Foreground", &c)) wsprintfA(b + lstrlenA(b), " fg %08lX", c); if (colour_of(e, "Fill", &c)) wsprintfA(b + lstrlenA(b), " fill %08lX", c); if (xe_d(e, "Opacity", 1) != 1) wsprintfA(b + lstrlenA(b), " op %d%%", (int)(xe_d(e, "Opacity", 1) * 100)); if ((s = wrt_get_s(e->o, "Text")) != NULL) { UINT L; const WCHAR *q = hs_raw(s, &L); int j; hs_to_a(s, t, sizeof t); wsprintfA(b + lstrlenA(b), " '%s'", t); for (j = 0; j < (int)L && j < 6; j++) if (q[j] > 255) wsprintfA(b + lstrlenA(b), " %04X", q[j]); } wrt_log("T|%s", b);
    if (xe_seen(e)) for (k = e->kid; k; k = k->next) dump(k, depth + 1);
}
static void updated(XE *e, WO **l, int *n)                   /* everybody who listens is told, wherever it is */
{ XE *k; if (e->live && wrt_has(e->o, "LayoutUpdated") && *n < 200) { l[(*n)++] = e->o; wo_ref(e->o); } for (k = e->kid; k; k = k->next) updated(k, l, n); }
void xw_layout(XW *w)
{
    WO *a; XE *pa[16]; int np, i; DWORD did; if (!w->root) { w->dirty = 0; return; } if (w->busy) { w->dirty = 1; return; } w->busy = 1;          /* (never one inside the other: what a handler changes comes with the next one) */
    did = g_did; xt_adapt(w); xt_sync(w->root, NULL);
    EnterCriticalSection(&w->cs); w->dirty = 0; xe_measure(w->root, w->w, w->h); w->busy = 2; xe_arrange(w->root, 0, 0, w->w, w->h); np = pop_all(w, pa); for (i = 0; i < np; i++) { if (!pa[i]->up || pa[i]->ctx == NULL) xt_sync(pa[i], pa[i]->up ? pa[i]->up->ctx : NULL); pop_place(w, pa[i]); } covers(w, w->root); LeaveCriticalSection(&w->cs);
    { char q[8]; if (g_tree < 0) g_tree = wrt_tracing && GetEnvironmentVariableA("REX_XTREE", q, sizeof q); if (g_tree > 0) { wrt_log("T|--- %d x %d", (int)w->w, (int)w->h); dump(w->root, 0); for (i = 0; i < np; i++) dump(pa[i]->kid ? pa[i]->kid : pa[i], 0); } }
    w->busy = 3; told(w->root); for (i = 0; i < np; i++) if (pa[i]->kid) told(pa[i]->kid); (void)a;
    w->busy = 0; if (w->root && g_did != did) { WO *l[200]; int n = 0; updated(w->root, l, &n); for (i = 0; i < np; i++) if (pa[i]->kid && pa[i]->kid->up == pa[i]) updated(pa[i]->kid, l, &n); for (i = 0; i < n; i++) { wrt_fire(l[i], "LayoutUpdated", NULL, NULL); wo_rel(l[i]); } }
    if (w->v->prime) isle_popups(w);
}
static void load(XE *e)
{
    XE *k, *n; WO *a, *o = e->o; void *me = o->outer ? (void *)o->outer : wo_def(o);
    wo_ref(o); if (!e->loaded && wrt_has(o, "Loading")) wrt_fire(o, "Loading", me, NULL);
    if (!xe_seen(e) && !e->loaded) { HS nm = wrt_get_s(o, "Name"); XE *q; if (nm && hs_isa(nm, "PaneRoot")) { for (q = e->up; q && !q->tpl; q = q->up) ; if (q && q->type == ET_SPLIT) { wo_rel(o); return; } } }        /* what is in the pane of a SplitView is there when it opens for the first time */
    for (k = e->kid; k; k = n) { n = k->next; load(k); }
    if (!e->loaded) { e->loaded = 1; if (wrt_has(o, "Loaded") && (a = xa_args(WUX "RoutedEventArgs", me)) != NULL) { wrt_fire(o, "Loaded", me, wo_def(a)); wo_rel(a); } }
    wo_rel(o);
}
void xw_loaded(XW *w) { XE *a[16]; int n, i; if (w->root && !w->dirty) { xa_theme_in(w); load(w->root); n = pop_all(w, a); for (i = 0; i < n; i++) if (a[i]->kid && !a[i]->kid->loaded) load(a[i]->kid); } }
XE *xw_hit(XW *w, float x, float y)                          /* what is open lies over the page */
{ XE *a[16], *h; int n = pop_all(w, a); float px, py; while (n-- > 0) { if (!a[n]->kid) continue; xe_where(a[n], &px, &py); if ((h = xe_hit(a[n]->kid, x - px, y - py)) != NULL) return h; if (wrt_get_i(a[n]->o, "*full", 0)) return a[n]->kid; } return w->root ? xe_hit(w->root, x, y) : NULL; }
static int order(XE *e, XE **o)                              /* the children by their Canvas.ZIndex; 0: as they stand */
{ XE *k; int n = 0, any = 0, i, j, z[64], v; if (e->type < ET_GRID || e->type > ET_WRAP) return 0; for (k = e->kid; k; k = k->next) { v = xe_i(k, "Canvas.ZIndex", 0); if (v) any = 1; if (n < 64) { o[n] = k; z[n++] = v; } else return 0; } if (!any) return 0; for (i = 1; i < n; i++) for (j = i; j > 0 && z[j - 1] > z[j]; j--) { v = z[j]; z[j] = z[j - 1]; z[j - 1] = v; k = o[j]; o[j] = o[j - 1]; o[j - 1] = k; } return n; }
static int clip_of(XE *e, float *l, float *t, float *r, float *b)   /* UIElement.Clip, a rectangle that may be moved: 1, and where it is in the element */
{
    WO *g = wo_of(wrt_get_o(e->o, "Clip")), *m; float q[4], dx, dy; if (!g || !wo_is(g, WUX "Media.RectangleGeometry")) return 0;
    if (!wrt_get(g, "Rect", q, 16)) { HS n = wrt_get_s(g, "Name"); XE *p; float pw = e->w, le; if (!n || !hs_isa(n, "PaneClipRectangle")) return 0; for (p = e->up; p && p->type != ET_SPLIT; p = p->up) ; if (!p) return 0; split_room(p, p->w, &pw, &le); if (pw > e->w) pw = e->w; *l = xe_i(p, "PanePlacement", 0) ? e->w - pw : 0; *r = *l + pw; *t = 0; *b = e->h; return 1; }          /* a SplitView moves this one itself: as much of the pane as there is now */
    m = wo_of(wrt_get_o(g, "Transform")); dx = m ? (float)(wrt_get_d(m, "X", 0) + wrt_get_d(m, "TranslateX", 0)) : 0; dy = m ? (float)(wrt_get_d(m, "Y", 0) + wrt_get_d(m, "TranslateY", 0)) : 0;
    *l = q[0] + dx; *t = q[1] + dy; *r = *l + q[2]; *b = *t + q[3]; return 1;
}
static void moved(XE *e, float *x, float *y)                 /* where its RenderTransform draws it */
{ WO *t = wo_of(wrt_get_o(e->o, "RenderTransform")); if (t) { *x += (float)(wrt_get_d(t, "X", 0) + wrt_get_d(t, "TranslateX", 0)); *y += (float)(wrt_get_d(t, "Y", 0) + wrt_get_d(t, "TranslateY", 0)); } }
XE *xe_hit(XE *e, float x, float y)                          /* the last one drawn there that can be touched */
{
    XE *k, *h = NULL, *r; float mx = 0, my = 0, a, b, c[4]; int in; moved(e, &mx, &my); a = x - e->x - mx; b = y - e->y - my; in = a >= 0 && b >= 0 && a < e->w && b < e->h;
    if (!xe_seen(e) || e->type == ET_POPUP || !xe_b(e, "IsHitTestVisible", 1) || (!in && e->type != ET_CANVAS)) return NULL;
    if (clip_of(e, &c[0], &c[1], &c[2], &c[3]) && (a < c[0] || b < c[1] || a >= c[2] || b >= c[3])) return NULL;
    if (e->type == ET_SCROLL) { a += e->sx; b += e->sy; } if (e->type == ET_VIEWBOX && e->z > 0) { a /= e->z; b /= e->z; }
    if (e->type == ET_SPLIT && !e->tpl) { float pw, le; XE *q = xe_from(wrt_get_o(e->o, "Pane")), *z = xe_from(wrt_get_o(e->o, "Content")); split_room(e, e->w, &pw, &le); if (q && q->up == e && pw > 0 && (xe_i(e, "PanePlacement", 0) ? a >= e->w - pw : a < pw) && (h = xe_hit(q, a, b)) != NULL) return h; if (z && z->up == e && (h = xe_hit(z, a, b)) != NULL) return h; return in && wrt_get_o(e->o, "Background") ? e : NULL; }         /* the pane is on top, but only as much of it as is drawn */
    { XE *o[64]; int n = order(e, o), i; if (n) for (i = 0; i < n; i++) { if ((r = xe_hit(o[i], a, b)) != NULL) h = r; } else for (k = e->kid; k; k = k->next) if ((r = xe_hit(k, a, b)) != NULL) h = r; }
    if (h) return h;
    if (!in) return NULL;
    return e->swap || wrt_get_o(e->o, "*input") || e->type >= ET_BUTTON || wrt_get_o(e->o, "Background") ? e : NULL;         /* (a panel without a background lets it through) */
}

/* ---- drawing ------------------------------------------------------------------------------------------ */
#define VEIL(a) ((DWORD)(a) << 24 | (xa_dark ? 0xFFFFFFUL : 0UL))          /* so much of the text's colour over what is there */
#define PAPER (xa_dark ? RGB(32, 32, 32) : RGB(255, 255, 255))
static COLORREF mix(DWORD argb, COLORREF under) { DWORD a = g_op < 1 ? (DWORD)((argb >> 24) * g_op + 0.5) : argb >> 24, r = argb >> 16 & 255, g = argb >> 8 & 255, b = argb & 255; if (a == 255) return RGB(r, g, b); return RGB((r * a + GetRValue(under) * (255 - a)) / 255, (g * a + GetGValue(under) * (255 - a)) / 255, (b * a + GetBValue(under) * (255 - a)) / 255); }
static int colour_of(XE *e, const char *k, DWORD *c)         /* 1: a brush of one colour (or, of a gradient, the first) */
{
    WO *b = wo_of(wrt_get_o(e->o, k)), *v; BYTE q[4]; double op; if (!b) return 0;
    if (!wrt_get(b, "Color", q, 4)) { v = wo_of(wrt_get_o(b, "GradientStops")); if (!v || !wv_n(v) || !wrt_get(wo_inner(wv_at(v, 0)), "Color", q, 4)) { if (wo_is(b, WUX "Media.SolidColorBrush")) { *c = 0; return 1; } if (wrt_get(b, "FallbackColor", q, 4) || wrt_get(b, "TintColor", q, 4)) { *c = (DWORD)(q[0] * wrt_get_d(b, "Opacity", 1)) << 24 | (DWORD)q[1] << 16 | (DWORD)q[2] << 8 | q[3]; return 1; } if (wo_is(b, WUX "Media.XamlCompositionBrushBase")) return 0;          /* (Acrylic, Reveal: the plain colour they name for when there are no effects) */ wrt_once("a brush that is not drawn:", b->c ? NM(b->c->name) : ""); return 0; } }
    op = wrt_get_d(b, "Opacity", 1); *c = (DWORD)(q[0] * op) << 24 | (DWORD)q[1] << 16 | (DWORD)q[2] << 8 | q[3]; return 1;
}
static void fill(HDC dc, const RECT *r, COLORREF c) { COLORREF o = SetBkColor(dc, c); ExtTextOutA(dc, 0, 0, ETO_OPAQUE, r, "", 0, NULL); SetBkColor(dc, o); }
static COLORREF ink(XE *e, COLORREF under) { DWORD c; XE *q; for (q = e; q; q = q->up) if (colour_of(q, "Foreground", &c)) return mix(c, under); return xa_dark ? RGB(255, 255, 255) : RGB(0, 0, 0); }
static void frame(HDC dc, const RECT *r, const float *b, COLORREF c) { RECT q; q = *r; q.bottom = q.top + (int)(b[1] + 0.5f); if (b[1] > 0) fill(dc, &q, c); q = *r; q.top = q.bottom - (int)(b[3] + 0.5f); if (b[3] > 0) fill(dc, &q, c); q = *r; q.right = q.left + (int)(b[0] + 0.5f); if (b[0] > 0) fill(dc, &q, c); q = *r; q.left = q.right - (int)(b[2] + 0.5f); if (b[2] > 0) fill(dc, &q, c); }
/* a rectangle with round corners: their edges are mixed with what is beside them (NT's GDI has no smooth ones) */
static void corner(HDC dc, int x, int y, int sx, int sy, float rad, float bw, int hf, COLORREF f, int hb, COLORREF b, COLORREF back)       /* x, y: the outermost pixel; sx, sy: which way is inwards */
{
    int n = (int)ceil(rad), i, j, p, q; for (j = 0; j < n; j++) for (i = 0; i < n; i++) {
        int out = 0, in = 0, ed = 0; for (p = 0; p < 4; p++) for (q = 0; q < 4; q++) { float dx = rad - (i + (p + 0.5f) / 4), dy = rad - (j + (q + 0.5f) / 4), d; if (dx < 0) dx = 0; if (dy < 0) dy = 0; d = dx * dx + dy * dy; if (d > rad * rad) out++; else if (hb && (d > (rad - bw) * (rad - bw) || i + (p + 0.5f) / 4 < bw || j + (q + 0.5f) / 4 < bw)) ed++; else in++; }
        { COLORREF a = hf ? f : back, e = hb ? b : a; int k = 16; SetPixel(dc, x + sx * i, y + sy * j, RGB((GetRValue(back) * out + GetRValue(a) * in + GetRValue(e) * ed) / k, (GetGValue(back) * out + GetGValue(a) * in + GetGValue(e) * ed) / k, (GetBValue(back) * out + GetBValue(a) * in + GetBValue(e) * ed) / k)); }
    }
}
static void rounded(HDC dc, const RECT *r, const float *cr, const float *bt, int hf, COLORREF f, int hb, COLORREF b, COLORREF back)     /* cr: top left, top right, bottom right, bottom left */
{
    RECT q; float c[4], w = (float)(r->right - r->left), h = (float)(r->bottom - r->top); int i, n[4], t; for (i = 0; i < 4; i++) { c[i] = MINF(cr[i], MINF(w, h) / 2); n[i] = (int)ceil(c[i]); }
    if (hf) { q.left = r->left + n[0]; q.right = r->right - n[1]; q.top = r->top; q.bottom = r->top + (t = n[0] > n[1] ? n[0] : n[1]); fill(dc, &q, f); if (n[0] < t) { q.left = r->left; q.top = r->top + n[0]; q.right = r->left + n[0]; if (q.right > q.left) fill(dc, &q, f); } if (n[1] < t) { q.right = r->right; q.left = r->right - n[1]; q.top = r->top + n[1]; if (q.right > q.left) fill(dc, &q, f); }
        q = *r; q.top += t; q.bottom -= (t = n[2] > n[3] ? n[2] : n[3]); if (q.bottom > q.top) fill(dc, &q, f);
        q.left = r->left + n[3]; q.right = r->right - n[2]; q.top = r->bottom - t; q.bottom = r->bottom; fill(dc, &q, f); if (n[3] < t) { q.left = r->left; q.right = q.left + n[3]; q.bottom = r->bottom - n[3]; if (q.right > q.left) fill(dc, &q, f); } if (n[2] < t) { q.right = r->right; q.left = q.right - n[2]; q.bottom = r->bottom - n[2]; if (q.right > q.left) fill(dc, &q, f); } }
    if (hb) { int s[4]; for (i = 0; i < 4; i++) s[i] = (int)(bt[i] + 0.5f); if (s[1]) { q.left = r->left + n[0]; q.right = r->right - n[1]; q.top = r->top; q.bottom = q.top + s[1]; fill(dc, &q, b); } if (s[3]) { q.left = r->left + n[3]; q.right = r->right - n[2]; q.bottom = r->bottom; q.top = q.bottom - s[3]; fill(dc, &q, b); }
        if (s[0]) { q.left = r->left; q.right = q.left + s[0]; q.top = r->top + n[0]; q.bottom = r->bottom - n[3]; fill(dc, &q, b); } if (s[2]) { q.right = r->right; q.left = q.right - s[2]; q.top = r->top + n[1]; q.bottom = r->bottom - n[2]; fill(dc, &q, b); } }
    corner(dc, r->left, r->top, 1, 1, c[0], MAXF(bt[0], bt[1]), hf, f, hb, b, back); corner(dc, r->right - 1, r->top, -1, 1, c[1], MAXF(bt[2], bt[1]), hf, f, hb, b, back);
    corner(dc, r->right - 1, r->bottom - 1, -1, -1, c[2], MAXF(bt[2], bt[3]), hf, f, hb, b, back); corner(dc, r->left, r->bottom - 1, 1, -1, c[3], MAXF(bt[0], bt[3]), hf, f, hb, b, back);
}
static HBRUSH plain(HDC dc, const GEO *g, const float *m, HBRUSH b)        /* with 16 colours a mixed one is a pattern of dots: a line two or three wide shall be of one colour */
{
    LOGBRUSH l; float w, h; if (!b || GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES) > 4 || !GetObjectA(b, sizeof l, &l) || l.lbStyle != BS_SOLID) return NULL;
    w = (float)fabs(m[0]) * (g->x1 - g->x0) + (float)fabs(m[2]) * (g->y1 - g->y0); h = (float)fabs(m[1]) * (g->x1 - g->x0) + (float)fabs(m[3]) * (g->y1 - g->y0); if (w > 24 && h > 24) return NULL; return CreateSolidBrush(GetNearestColor(dc, l.lbColor));
}
/* where there are colours enough the edges are smooth: the shape four times as large in black and white, and what is covered of each pixel (wrttext.c) */
typedef struct { const GEO *g; float m[6], w; int wind; } SHP;
static void trace(HDC dc, const GEO *g, const float *m)
{
    int i; POINT q[3]; BeginPath(dc);
#define GX(i) ((int)floor(g->p[2 * (i)] * m[0] + g->p[2 * (i) + 1] * m[2] + m[4] + 0.5f))
#define GY(i) ((int)floor(g->p[2 * (i)] * m[1] + g->p[2 * (i) + 1] * m[3] + m[5] + 0.5f))
    for (i = 0; i < g->n; i++) { int k = g->t[i] & 7; if (k == 0) MoveToEx(dc, GX(i), GY(i), NULL); else if (k == 1) LineTo(dc, GX(i), GY(i)); else if (i + 2 < g->n) { int n; for (n = 0; n < 3; n++) { q[n].x = GX(i + n); q[n].y = GY(i + n); } PolyBezierTo(dc, q, 3); i += 2; } if (g->t[i] & 8) CloseFigure(dc); }
    EndPath(dc);
}
static void s_fill(HDC dc, void *v) { SHP *s = (SHP *)v; HGDIOBJ o = SelectObject(dc, GetStockObject(BLACK_BRUSH)); trace(dc, s->g, s->m); SetPolyFillMode(dc, s->wind ? WINDING : ALTERNATE); FillPath(dc); SelectObject(dc, o); }
static void s_line(HDC dc, void *v) { SHP *s = (SHP *)v; int w = (int)(s->w * 4 + 0.5f); HPEN p = CreatePen(PS_SOLID, w > 1 ? w : 1, 0); HGDIOBJ o = SelectObject(dc, p); trace(dc, s->g, s->m); StrokePath(dc); SelectObject(dc, o); DeleteObject(p); }
float xg_pen;                                                /* how wide the pen really is (a GDI pen has whole pixels); 0: as it says */
static int smooth(HDC dc, const GEO *g, const float *m, HBRUSH b, HPEN p, int wind)
{
    SHP s; LOGBRUSH l; LOGPEN n; RECT c; float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f; int i, X, Y, W, H, r = 1; COLORREF was; if (!tx_soft() || !g->n) return 0;
    if (b && (!GetObjectA(b, sizeof l, &l) || l.lbStyle != BS_SOLID)) return 0; if (p && !GetObjectA(p, sizeof n, &n)) return 0; s.w = p ? (xg_pen > 0 ? xg_pen : (float)(n.lopnWidth.x > 1 ? n.lopnWidth.x : 1)) : 0;
    for (i = 0; i < g->n; i++) { float x = g->p[2 * i] * m[0] + g->p[2 * i + 1] * m[2] + m[4], y = g->p[2 * i] * m[1] + g->p[2 * i + 1] * m[3] + m[5]; if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
    x0 -= s.w + 1; y0 -= s.w + 1; x1 += s.w + 1; y1 += s.w + 1; if (GetClipBox(dc, &c) != ERROR) { if (x0 < c.left - 1) x0 = (float)c.left - 1; if (y0 < c.top - 1) y0 = (float)c.top - 1; if (x1 > c.right + 1) x1 = (float)c.right + 1; if (y1 > c.bottom + 1) y1 = (float)c.bottom + 1; }
    X = (int)floor(x0); Y = (int)floor(y0); W = (int)ceil(x1) - X; H = (int)ceil(y1) - Y; if (W <= 0 || H <= 0) return 1;
    s.g = g; s.wind = wind; for (i = 0; i < 6; i++) s.m[i] = m[i] * 4; s.m[4] = (m[4] - X) * 4 - 0.5f; s.m[5] = (m[5] - Y) * 4 - 0.5f; was = GetTextColor(dc);
    if (b) { SetTextColor(dc, l.lbColor); r = tx_draw(dc, X, Y, W, H, s_fill, &s); } if (p && r) { SetTextColor(dc, n.lopnColor); r = tx_draw(dc, X, Y, W, H, s_line, &s); } SetTextColor(dc, was); return r;
}
void xg_draw(HDC dc, const GEO *g, const float *m, HBRUSH b, HPEN p, int wind)        /* m: x' = x m0 + y m2 + m4, y' = x m1 + y m3 + m5 */
{
    HGDIOBJ ob, op; HBRUSH b2; if ((b || p) && smooth(dc, g, m, b, p, wind)) return; b2 = plain(dc, g, m, b); if (b2) b = b2;
    if (!g->n || (!b && !p)) { if (b2) DeleteObject(b2); return; } trace(dc, g, m); ob = SelectObject(dc, b ? (HGDIOBJ)b : GetStockObject(NULL_BRUSH)); op = SelectObject(dc, p ? (HGDIOBJ)p : GetStockObject(NULL_PEN)); SetPolyFillMode(dc, wind ? WINDING : ALTERNATE);
    if (b && p) StrokeAndFillPath(dc); else if (b) FillPath(dc); else StrokePath(dc);
    SelectObject(dc, ob); SelectObject(dc, op); if (b2) DeleteObject(b2);
}
static void shape(HDC dc, XE *e, const RECT *r, COLORREF under)
{
    DWORD c; HBRUSH b = NULL, ob; HPEN p = NULL, op; double t = xe_d(e, "StrokeThickness", 1) * g_z;
    if (e->type == ET_RECT && xe_d(e, "RadiusX", 0) * g_z >= 1 && !wrt_get_o(e->o, "Stroke")) { float cr[4], no[4]; int i; for (i = 0; i < 4; i++) { cr[i] = (float)xe_d(e, "RadiusX", 0) * g_z; no[i] = 0; } if (colour_of(e, "Fill", &c) && c >> 24) rounded(dc, r, cr, no, 1, mix(c, under), 0, 0, under); return; }
    if (colour_of(e, "Fill", &c) && c >> 24) { under = mix(c, under); b = CreateSolidBrush(under); } if (colour_of(e, "Stroke", &c) && c >> 24 && t > 0) p = CreatePen(PS_INSIDEFRAME, (int)(t + 0.5), mix(c, under));
    if (!b && !p) return;
    if (e->type == ET_ELLIPSE && tx_soft()) {
        GEO g; float m[6], w = p ? (float)t / 2 : 0, x0 = r->left + w, y0 = r->top + w, x1 = r->right - w, y1 = r->bottom - w, cx = (x0 + x1) / 2, cy = (y0 + y1) / 2, kx = (x1 - x0) * 0.27614f, ky = (y1 - y0) * 0.27614f; memset(&g, 0, sizeof g); memset(m, 0, sizeof m); m[0] = m[3] = 1;
        xg_add(&g, x0, cy, 0); xg_add(&g, x0, cy - ky, 2); xg_add(&g, cx - kx, y0, 2); xg_add(&g, cx, y0, 2); xg_add(&g, cx + kx, y0, 2); xg_add(&g, x1, cy - ky, 2); xg_add(&g, x1, cy, 2); xg_add(&g, x1, cy + ky, 2); xg_add(&g, cx + kx, y1, 2); xg_add(&g, cx, y1, 2); xg_add(&g, cx - kx, y1, 2); xg_add(&g, x0, cy + ky, 2); xg_add(&g, x0, cy, 2 | 8);
        xg_pen = (float)t; xg_draw(dc, &g, m, b, p, 1); xg_pen = 0; xg_free(&g); if (b) DeleteObject(b); if (p) DeleteObject(p); return; }
    ob = SelectObject(dc, b ? b : GetStockObject(NULL_BRUSH)); op = SelectObject(dc, p ? p : GetStockObject(NULL_PEN));
    if (e->type == ET_ELLIPSE) Ellipse(dc, r->left, r->top, r->right + !p, r->bottom + !p);
    else if (e->type == ET_LINE) { MoveToEx(dc, r->left + (int)xe_d(e, "X1", 0), r->top + (int)xe_d(e, "Y1", 0), NULL); LineTo(dc, r->left + (int)xe_d(e, "X2", 0), r->top + (int)xe_d(e, "Y2", 0)); }
    else { int rx = (int)xe_d(e, "RadiusX", 0) * 2, ry = (int)xe_d(e, "RadiusY", 0) * 2; if (rx > 0 && ry > 0) RoundRect(dc, r->left, r->top, r->right + !p, r->bottom + !p, rx, ry); else Rectangle(dc, r->left, r->top, r->right + !p, r->bottom + !p); }
    SelectObject(dc, ob); SelectObject(dc, op); if (b) DeleteObject(b); if (p) DeleteObject(p);
}
static void poly(HDC dc, XE *e, float x, float y, COLORREF under)
{
    GEO g; float sx, sy, ox, oy, t = (float)xe_d(e, "StrokeThickness", 1); DWORD c; HBRUSH b = NULL; HPEN p = NULL; g_shape(e, &g); if (!g.n) return;
    if (colour_of(e, "Stroke", &c) && c >> 24 && t > 0) p = CreatePen(PS_SOLID, (int)(t + 0.5) > 1 ? (int)(t + 0.5) : 1, mix(c, under)); else t = 0; if (colour_of(e, "Fill", &c) && c >> 24) b = CreateSolidBrush(mix(c, under)); else if (wrt_get_i(e->o, "*ink", 0)) b = CreateSolidBrush(ink(e, under)); if (!b && !p) { xg_free(&g); return; }
    g_scale(e, &g, e->w - t, e->h - t, &sx, &sy, &ox, &oy); if (xe_i(e, "Stretch", 0)) { ox += t / 2; oy += t / 2; } sx *= g_z; sy *= g_z; ox = ox * g_z + x; oy = oy * g_z + y;
    { float m[6]; m[0] = sx; m[3] = sy; m[1] = m[2] = 0; m[4] = ox; m[5] = oy; xg_pen = t * g_z; xg_draw(dc, &g, m, b, p, 0); xg_pen = 0; }
    if (b) DeleteObject(b); if (p) DeleteObject(p); xg_free(&g);
}
static DWORD taken(const PICT *p, int x, int y, int w, int h)              /* a pixel of the picture made as large as w x h: the mean of what falls on it, or between its neighbours */
{
    const DWORD *s = (const DWORD *)p->b; DWORD c; int x0, x1, y0, y1, i, j; float a = 0, q[3], n = 0; if (p->bw == w && p->bh == h) return s[(DWORD)y * w + x]; q[0] = q[1] = q[2] = 0;
#define PX(c, f) { float t = (c >> 24) * (float)(f); a += t; q[0] += (c & 255) * t; q[1] += (c >> 8 & 255) * t; q[2] += (c >> 16 & 255) * t; n += (float)(f); }
    if (p->bw > w || p->bh > h) { x0 = x * p->bw / w; x1 = (x + 1) * p->bw / w; y0 = y * p->bh / h; y1 = (y + 1) * p->bh / h; if (x1 <= x0) x1 = x0 + 1; if (y1 <= y0) y1 = y0 + 1; for (j = y0; j < y1; j++) for (i = x0; i < x1; i++) { c = s[(DWORD)j * p->bw + i]; PX(c, 1) } }
    else { float fx = (x + 0.5f) * p->bw / w - 0.5f, fy = (y + 0.5f) * p->bh / h - 0.5f; x0 = (int)floor(fx); y0 = (int)floor(fy); fx -= x0; fy -= y0; x1 = x0 + 1; y1 = y0 + 1; if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 >= p->bw) x1 = p->bw - 1; if (y1 >= p->bh) y1 = p->bh - 1; c = s[(DWORD)y0 * p->bw + x0]; PX(c, (1 - fx) * (1 - fy)) c = s[(DWORD)y0 * p->bw + x1]; PX(c, fx * (1 - fy)) c = s[(DWORD)y1 * p->bw + x0]; PX(c, (1 - fx) * fy) c = s[(DWORD)y1 * p->bw + x1]; PX(c, fx * fy) }
#undef PX
    if (a < 0.5f || n <= 0) return 0; return (DWORD)(a / n + 0.5f) << 24 | (DWORD)(q[2] / a + 0.5f) << 16 | (DWORD)(q[1] / a + 0.5f) << 8 | (DWORD)(q[0] / a + 0.5f);
}
static void image(HDC dc, XE *e, const RECT *r, COLORREF under)
{
    DWORD mono = 0;
    PICT *p = picture(e); BITMAPINFOHEADER h; int w = r->right - r->left, k = r->bottom - r->top, x, y; DWORD *o; if (!p || !p->b || w <= 0 || k <= 0 || w > 8000 || k > 8000 || (o = (DWORD *)wrt_alloc((DWORD)w * k * 4)) == NULL) return;
    if (wrt_get_i(e->o, "*ink", 0)) { mono = ink(e, under); mono = 0x1000000UL | (DWORD)GetRValue(mono) << 16 | (DWORD)GetGValue(mono) << 8 | GetBValue(mono); }          /* only its form, in the colour of the text */
    svg_as(p, w, k);
    for (y = 0; y < k; y++) { for (x = 0; x < w; x++) { DWORD c = taken(p, x, y, w, k); COLORREF q; if (mono) c = (c & 0xFF000000UL) | (mono & 0xFFFFFFUL); q = mix(c, under); o[(k - 1 - y) * w + x] = (DWORD)GetRValue(q) << 16 | (DWORD)GetGValue(q) << 8 | GetBValue(q); } }
    memset(&h, 0, sizeof h); h.biSize = sizeof h; h.biWidth = w; h.biHeight = k; h.biPlanes = 1; h.biBitCount = 32;
    { BYTE *b3; int st = (w * 3 + 3) & ~3; if ((b3 = (BYTE *)wrt_alloc((DWORD)st * k)) != NULL) { for (y = 0; y < k; y++) for (x = 0; x < w; x++) { DWORD c = o[y * w + x]; BYTE *q = b3 + y * st + x * 3; q[0] = (BYTE)c; q[1] = (BYTE)(c >> 8); q[2] = (BYTE)(c >> 16); } h.biBitCount = 24; SetDIBitsToDevice(dc, r->left, r->top, w, k, 0, 0, 0, k, b3, (BITMAPINFO *)&h, DIB_RGB_COLORS); wrt_free(b3); } }          /* (24 bits: every driver of these systems knows them) */
    wrt_free(o);
}
typedef int (WINAPI *PICF)(IUnknown *, HDC, const RECT *, void (__cdecl *)(void *), void *);
static PICF picf(void) { static PICF f; HMODULE m; if (!f && (m = GetModuleHandleA("REXDX.DLL")) != NULL) f = (PICF)GetProcAddress(m, "RexDxgiPicture"); return f; }
static int look(XE *p, XE *b, DWORD *c)                      /* a ListViewItemPresenter shows by itself what the mouse does and what is selected */
{
    const char *k; if (!wo_is(p->o, WUC "Primitives.ListViewItemPresenter") && !wo_is(p->o, WUC "Primitives.GridViewItemPresenter")) return 0;
    k = b->sel ? b->down ? "SelectedPressedBackground" : b->hot ? "SelectedPointerOverBackground" : "SelectedBackground" : b->down ? "PressedBackground" : b->hot ? "PointerOverBackground" : NULL; return k && colour_of(p, k, c) && *c >> 24;
}
static void draw_it(XW *w, HDC dc, XE *e, float ox, float oy, COLORREF under);
static void draw(XW *w, HDC dc, XE *e, float ox, float oy, COLORREF under)
{
    double op; float c[4], mx = 0, my = 0; int s;
    if (!xe_seen(e)) return; op = xe_d(e, "Opacity", 1); if (!vis_of(e, &ox, &oy, &op) || op < 0.02) return;
    if ((s = clip_of(e, &c[0], &c[1], &c[2], &c[3])) != 0) { moved(e, &mx, &my); mx = ox + (e->x + mx) * g_z; my = oy + (e->y + my) * g_z; s = SaveDC(dc); IntersectClipRect(dc, (int)(mx + c[0] * g_z + 0.5f), (int)(my + c[1] * g_z + 0.5f), (int)(mx + c[2] * g_z + 0.5f), (int)(my + c[3] * g_z + 0.5f)); }
    if (op < 1) { double was = g_op; g_op *= op; draw_it(w, dc, e, ox, oy, under); g_op = was; } else draw_it(w, dc, e, ox, oy, under);
    if (s) RestoreDC(dc, s);
}
static XE *g_smoke;                                          /* the dialog that is being drawn: what it has over the whole page lets the page through */
static void veil(HDC dc, const RECT *q, DWORD c)             /* a half transparent colour over what is there already */
{
    RECT r = *q, b; int w, h, y, x, st, a = (int)(c >> 24); HDC m; HBITMAP bm; HGDIOBJ o; BITMAPINFOHEADER i; BYTE *d, t[3]; if (GetClipBox(dc, &b) == NULLREGION) return; IntersectRect(&r, &r, &b); w = r.right - r.left; h = r.bottom - r.top; if (w <= 0 || h <= 0) return;
    st = (w * 3 + 3) & ~3; d = (BYTE *)wrt_alloc((DWORD)st * h); m = CreateCompatibleDC(dc); bm = CreateCompatibleBitmap(dc, w, h); t[0] = (BYTE)c; t[1] = (BYTE)(c >> 8); t[2] = (BYTE)(c >> 16);
    if (d && m && bm) { o = SelectObject(m, bm); BitBlt(m, 0, 0, w, h, dc, r.left, r.top, SRCCOPY); SelectObject(m, o); memset(&i, 0, sizeof i); i.biSize = sizeof i; i.biWidth = w; i.biHeight = h; i.biPlanes = 1; i.biBitCount = 24;
        if (GetDIBits(dc, bm, 0, h, d, (BITMAPINFO *)&i, DIB_RGB_COLORS)) { for (y = 0; y < h; y++) { BYTE *p = d + (DWORD)y * st; for (x = 0; x < w * 3; x++) p[x] = (BYTE)((p[x] * (255 - a) + t[x % 3] * a + 127) / 255); } i.biSizeImage = 0; i.biCompression = 0; i.biBitCount = 24; i.biClrUsed = i.biClrImportant = 0; SetDIBitsToDevice(dc, r.left, r.top, w, h, 0, 0, 0, h, d, (BITMAPINFO *)&i, DIB_RGB_COLORS); } }
    if (bm) DeleteObject(bm); if (m) DeleteDC(m); wrt_free(d);
}
static void draw_it(XW *w, HDC dc, XE *e, float ox, float oy, COLORREF under)
{
    XE *k; RECT r; DWORD c; float b[4], cr[4]; int clip = 0, dis, i, rnd; COLORREF oc, back = under; void *ch;
    ox += e->x * g_z; oy += e->y * g_z; { float mx = 0, my = 0; moved(e, &mx, &my); ox += mx * g_z; oy += my * g_z; }
    r.left = (int)(ox + 0.5f); r.top = (int)(oy + 0.5f); r.right = (int)(ox + e->w * g_z + 0.5f); r.bottom = (int)(oy + e->h * g_z + 0.5f); if ((r.right <= r.left || r.bottom <= r.top) && e->type != ET_CANVAS) { vis_draw(e, dc, ox, oy, under, g_z, g_op); return; }
    if (e->type == ET_POPUP) return; if (e->tpl) { for (k = e->kid; k; k = k->next) draw(w, dc, k, ox, oy, under); return; }
    if (e->type == ET_PRESENT && e->up && e->up->type == ET_ITEM && look(e, e->up, &c)) { under = mix(c, under); fill(dc, &r, under); }
    if (e->type == ET_SPLIT) { float pw, le; XE *q = xe_from(wrt_get_o(e->o, "Pane")), *z = xe_from(wrt_get_o(e->o, "Content")); RECT s = r; if (colour_of(e, "Background", &c) && c >> 24) { under = mix(c, under); fill(dc, &r, under); } if (z && z->up == e) draw(w, dc, z, ox, oy, under); split_room(e, e->w, &pw, &le); if (!q || q->up != e || pw <= 0) return; if (xe_i(e, "PanePlacement", 0)) s.left = r.right - (int)(pw + 0.5f); else s.right = r.left + (int)(pw + 0.5f); clip = SaveDC(dc); IntersectClipRect(dc, s.left, s.top, s.right, s.bottom); if (colour_of(e, "PaneBackground", &c) && c >> 24) { under = mix(c, under); fill(dc, &s, under); } draw(w, dc, q, ox, oy, under); RestoreDC(dc, clip); return; }
    if (g_smoke && e->w >= g_smoke->w - 1 && e->h >= g_smoke->h - 1 && (e->type < ET_TEXT ? colour_of(e, "Background", &c) : e->type == ET_RECT && colour_of(e, "Fill", &c)) && c >> 24 < 255) { if (c >> 24) veil(dc, &r, c); if (e->type == ET_RECT) return; for (k = e->kid; k; k = k->next) draw(w, dc, k, ox, oy, under); return; }
    dis = !xe_b(e, "IsEnabled", 1); thick(e, "BorderThickness", b); thick(e, "CornerRadius", cr); for (i = rnd = 0; i < 4; i++) { b[i] *= g_z; cr[i] *= g_z; if (cr[i] > 0.6f) rnd = 1; }
    if (rnd && e->type < ET_TEXT) { DWORD f = 0, g = 0; int hf = colour_of(e, "Background", &f) && f >> 24, hb = (b[0] > 0 || b[1] > 0 || b[2] > 0 || b[3] > 0) && colour_of(e, "BorderBrush", &g) && g >> 24; if (hf) under = mix(f, under); if (hf || hb) rounded(dc, &r, cr, b, hf, under, hb, hb ? mix(g, under) : 0, back); }
    else if (e->type < ET_TEXT && colour_of(e, "Background", &c) && c >> 24) { under = mix(c, under); fill(dc, &r, under); } else if (e->type == ET_BUTTON || (e->type == ET_TOGGLE)) { if (!wo_is(e->o, WUC "HyperlinkButton")) { BYTE on = 0; if (e->type == ET_TOGGLE) wrt_unbox(wrt_get_o(e->o, "IsChecked"), PT_BOOL, &on); under = mix(on ? 0xFF0078D7UL : VEIL(0x33), under); fill(dc, &r, under); } }
    if ((e->type == ET_BUTTON || e->type == ET_TOGGLE) && !dis) { float bb[4]; int i; for (i = 0; i < 4; i++) bb[i] = wrt_prop(e->o, "BorderThickness") ? b[i] : 2; if (e->down) { under = mix(VEIL(0x33), under); fill(dc, &r, under); } else if (e->hot) frame(dc, &r, bb, mix(VEIL(0x66), under)); }
    if (!rnd && e->type < ET_TEXT && (b[0] > 0 || b[1] > 0 || b[2] > 0 || b[3] > 0) && colour_of(e, "BorderBrush", &c) && c >> 24) frame(dc, &r, b, mix(c, under));
    switch (e->type) {
    case ET_TEXT: { SIZE z; float p[4]; thick(e, "Padding", p); for (i = 0; i < 4; i++) p[i] *= g_z; oc = SetTextColor(dc, ink(e, under)); { XE *q; for (q = e; q; q = q->up) if (!xe_b(q, "IsEnabled", 1)) { SetTextColor(dc, mix(VEIL(0x66), under)); break; } } SetBkMode(dc, TRANSPARENT); lines(e, dc, e->w * g_z - p[0] - p[2] + (g_z == 1 ? 0.6f : 1.6f), 1, r.left + (int)p[0], r.top + (int)p[1] + (e->icon && e->h > e->uh ? (int)((e->h - e->uh) * g_z / 2) : 0), (int)(e->w * g_z - p[0] - p[2]), &z); SetTextColor(dc, oc); break; }
    case ET_BOX: { float two[4]; SIZE z; int n = 0, car; WCHAR *t; TXF *of; two[0] = two[1] = two[2] = two[3] = 2; under = colour_of(e, "Background", &c) ? mix(c, under) : PAPER; fill(dc, &r, under); frame(dc, &r, two, e->focus ? RGB(0, 120, 215) : RGB(122, 122, 122)); t = words(e, &n); of = font(e, &car); SetBkMode(dc, TRANSPARENT);
        IntersectClipRect(dc, r.left + 2, r.top + 2, r.right - 2, r.bottom - 2); oc = SetTextColor(dc, ink(e, under)); if (!n && !e->focus) { HS ph = wrt_get_s(e->o, "PlaceholderText"); UINT L; const WCHAR *q = hs_raw(ph, &L); SetTextColor(dc, (xa_dark ? RGB(160, 160, 160) : RGB(110, 110, 110))); if (L) tx_out(dc, of, r.left + 8, r.top + 5, q, (int)L); } if (t && n) tx_out(dc, of, r.left + 8, r.top + 5, t, n);
        if (e->focus) { RECT q; int at = xe_i(e, "SelectionStart", n); if (at > n) at = n; q.left = r.left + 8 + width(of, t, at); q.right = q.left + 1; q.top = r.top + 5; q.bottom = q.top + car - 2; fill(dc, &q, ink(e, under)); } SetTextColor(dc, oc); wrt_free(t); SelectClipRgn(dc, NULL); (void)z; break; }
    case ET_CHECK: case ET_RADIO: { RECT q; BYTE on = 0; HBRUSH br, obr; HPEN pn, opn; wrt_unbox(wrt_get_o(e->o, "IsChecked"), PT_BOOL, &on); q.left = r.left; q.top = (r.top + r.bottom) / 2 - 10; q.right = q.left + 20; q.bottom = q.top + 20; pn = CreatePen(PS_INSIDEFRAME, 2, e->hot != xa_dark ? (xa_dark ? RGB(160, 160, 160) : RGB(0, 0, 0)) : xa_dark ? RGB(255, 255, 255) : RGB(100, 100, 100)); br = CreateSolidBrush(on && e->type == ET_CHECK ? RGB(0, 120, 215) : PAPER); obr = SelectObject(dc, br); opn = SelectObject(dc, pn);
        if (e->type == ET_RADIO) Ellipse(dc, q.left, q.top, q.right, q.bottom); else Rectangle(dc, q.left, q.top, q.right, q.bottom); SelectObject(dc, opn); DeleteObject(pn); if (on) { if (e->type == ET_RADIO) { SelectObject(dc, GetStockObject(BLACK_BRUSH)); Ellipse(dc, q.left + 5, q.top + 5, q.right - 5, q.bottom - 5); } else { pn = CreatePen(PS_SOLID, 2, RGB(255, 255, 255)); opn = SelectObject(dc, pn); MoveToEx(dc, q.left + 4, q.top + 10, NULL); LineTo(dc, q.left + 8, q.top + 14); LineTo(dc, q.left + 16, q.top + 5); SelectObject(dc, opn); DeleteObject(pn); } } SelectObject(dc, obr); DeleteObject(br); break; }
    case ET_IMAGE: image(dc, e, &r, under); break;
    case ET_RECT: case ET_ELLIPSE: case ET_LINE: shape(dc, e, &r, under); break;
    case ET_POLY: poly(dc, e, ox, oy, under); break;
    case ET_PROGRESS: { double v = xe_d(e, "Value", 0), lo = xe_d(e, "Minimum", 0), hi = xe_d(e, "Maximum", 100); RECT q = r; fill(dc, &r, mix(VEIL(0x33), under)); if (hi > lo) { q.right = q.left + (int)((r.right - r.left) * (v - lo) / (hi - lo)); fill(dc, &q, RGB(0, 120, 215)); } break; }
    case ET_SLIDER: { double v = xe_d(e, "Value", 0), lo = xe_d(e, "Minimum", 0), hi = xe_d(e, "Maximum", 100); RECT q = r; int at = hi > lo ? (int)((r.right - r.left - 8) * (v - lo) / (hi - lo)) : 0; q.top = (r.top + r.bottom) / 2 - 1; q.bottom = q.top + 2; fill(dc, &q, RGB(150, 150, 150)); q.right = q.left + at; fill(dc, &q, RGB(0, 120, 215)); q.left = r.left + at; q.right = q.left + 8; q.top -= 11; q.bottom += 11; fill(dc, &q, RGB(0, 120, 215)); break; }
    case ET_WEB: wrt_once("not there:", "a web page inside the program (WebView)"); break;
    default: break;
    }
    if (e->swap && (ch = wrt_get_o(e->o, "*chain")) != NULL && picf()) picf()((IUnknown *)ch, dc, &r, NULL, NULL);
    if (e->type == ET_SCROLL) { ox -= e->sx * g_z; oy -= e->sy * g_z; clip = SaveDC(dc); if (xe_viewer(e) == e) thick(e, "Padding", b); else b[0] = b[1] = b[2] = b[3] = 0; IntersectClipRect(dc, r.left + (int)(b[0] * g_z), r.top + (int)(b[1] * g_z), r.right - (int)(b[2] * g_z), r.bottom - (int)(b[3] * g_z)); }
    if (e->type == ET_VIEWBOX && e->z > 0 && e->kid) { float was = g_z; g_z *= e->z; draw(w, dc, e->kid, ox, oy, under); g_z = was; }
    else { XE *o[64]; int n = order(e, o), i; if (n) for (i = 0; i < n; i++) draw(w, dc, o[i], ox, oy, under); else for (k = e->kid; k; k = k->next) draw(w, dc, k, ox, oy, under); }
    vis_draw(e, dc, ox, oy, under, g_z, g_op);
    if (clip) { RestoreDC(dc, clip); if (e->my > 0) { RECT q; float a = (float)(r.bottom - r.top); q.left = r.right - 6; q.right = r.right - 2; q.top = r.top + (int)(a * e->sy / (a + e->my)); q.bottom = q.top + (int)(a * a / (a + e->my)); fill(dc, &q, RGB(130, 130, 130)); } }
    if (w->focus == e && e->type >= ET_BUTTON && e->type <= ET_TOGGLE) { RECT q = r; InflateRect(&q, -1, -1); SetTextColor(dc, 0); SetBkColor(dc, RGB(255, 255, 255)); DrawFocusRect(dc, &q); }
}
void xw_paint_popup(XW *w, XE *pop, HDC dc, const RECT *r, int x, int y, int behind)        /* a popup of an island, in a window of its own whose corner is at x, y */
{ float px, py; if (w->dirty) xw_layout(w); if (!behind) fill(dc, r, PAPER); if (pop->kid) { xe_where(pop, &px, &py); g_smoke = behind ? pop->kid : NULL; draw(w, dc, pop->kid, px - x, py - y, PAPER); g_smoke = NULL; } }
/* what lies behind something open whose own colours let it through: the page's ground */
static COLORREF page_ground(XW *w) { XE *e; DWORD c; COLORREF g = isle_ground(w); for (e = w->root; e; e = e->kid && !e->kid->next ? e->kid : NULL) if (colour_of(e, "Background", &c) && c >> 24) g = mix(c, g); return g; }
void xw_paint(XW *w, HDC dc, const RECT *r)
{
    RECT c; HDC s; int cx, cy; GetClientRect(w->v->h, &c); cx = c.right; cy = c.bottom; (void)r; if (cx <= 0 || cy <= 0) return;
    if (w->dirty) xw_layout(w);
    if (w->root && w->root->kid && w->root->type >= 0) {      /* only a swap chain, over everything: no bitmap in between */
        XE *e = w->root; while (e && !e->swap && !draws(e) && e->kid && !e->kid->next) e = e->kid;
        if (e && e->swap == 1 && picf()) { float x, y; RECT q; void *ch = wrt_get_o(e->o, "*chain"); xe_where(e, &x, &y); q.left = (int)(x + 0.5f); q.top = (int)(y + 0.5f); q.right = (int)(x + e->w + 0.5f); q.bottom = (int)(y + e->h + 0.5f); if (ch && q.left <= 0 && q.top <= 0 && q.right >= cx && q.bottom >= cy && picf()((IUnknown *)ch, NULL, &q, NULL, w->v->h) == 2) return; }
    }
    if (!w->bm || w->bw != cx || w->bh != cy) { if (w->mem) { SelectObject(w->mem, w->old); DeleteObject(w->bm); DeleteDC(w->mem); } s = GetDC(w->v->h); w->mem = CreateCompatibleDC(s); w->bm = CreateCompatibleBitmap(s, cx, cy); ReleaseDC(w->v->h, s); w->old = SelectObject(w->mem, w->bm); w->bw = cx; w->bh = cy; }
    { COLORREF gr = isle_ground(w); fill(w->mem, &c, gr); if (w->root) draw(w, w->mem, w->root, 0, 0, gr); } { XE *a[16]; int isle = w->v->prime != NULL; int n = pop_all(w, a), i; float x, y; for (i = 0; i < n; i++) if (a[i]->kid && !isle) { xe_where(a[i], &x, &y); g_smoke = wrt_get_i(a[i]->o, "*full", 0) ? a[i]->kid : NULL; draw(w, w->mem, a[i]->kid, x, y, page_ground(w)); g_smoke = NULL; } }
    BitBlt(dc, 0, 0, cx, cy, w->mem, 0, 0, SRCCOPY);
}
void __cdecl xp_present(void *ctx)                           /* a new picture of a panel's swap chain, on the thread that drew it */
{
    XE *e = (XE *)ctx; XW *w; float x, y; RECT r; void *ch; if (!e) return;
    for (w = xw_list; w; w = w->next) {
        EnterCriticalSection(&w->cs);
        { XE *q = e; while (q->up) q = q->up; if (w->root != q) { LeaveCriticalSection(&w->cs); continue; } }
        if (e->swap && w->shown && e->w > 0 && (ch = wrt_get_o(e->o, "*chain")) != NULL) {
            xe_where(e, &x, &y); r.left = (int)(x + 0.5f); r.top = (int)(y + 0.5f); r.right = (int)(x + e->w + 0.5f); r.bottom = (int)(y + e->h + 0.5f);
            if (e->swap == 1) picf()((IUnknown *)ch, NULL, &r, NULL, w->v->h); else InvalidateRect(w->v->h, &r, FALSE);
        }
        LeaveCriticalSection(&w->cs); break;
    }
}

int xe_text(XE *e, char *b, int max)                         /* the first text found in an element */
{ XE *k; HS s; b[0] = 0; if (kind(e) == ET_TEXT && (s = wrt_get_s(e->o, "Text")) != NULL) return hs_to_a(s, b, max); { void *p = wrt_get_o(e->o, "Content"); if (p && wrt_box_kind(p) == PT_STRING) { s = NULL; wrt_unbox(p, PT_STRING, &s); hs_to_a(s, b, max); hs_del(s); return lstrlenA(b); } } if (!e->kid) xe_kids(e); for (k = e->kid; k; k = k->next) if (xe_text(k, b, max)) return lstrlenA(b); return 0; }

/* ---- typing -------------------------------------------------------------------------------------------------- */
int xe_type(XE *e, int ch, int vk)
{
    const char *k = wo_is(e->o, WUC "PasswordBox") ? "Password" : "Text"; HS s = wrt_get_s(e->o, k), n; UINT L; const WCHAR *w = hs_raw(s, &L); WCHAR *b; int at = xe_i(e, "SelectionStart", (int)L), max = xe_i(e, "MaxLength", 0); WO *a; void *me = e->o->outer ? (void *)e->o->outer : wo_def(e->o);
    if (at > (int)L) at = (int)L;
    if (xe_b(e, "IsReadOnly", 0)) return 0;
    if (vk) {
        switch (vk) { case VK_LEFT: if (at) at--; break; case VK_RIGHT: if (at < (int)L) at++; break; case VK_HOME: at = 0; break; case VK_END: at = (int)L; break; case VK_DELETE: if (at >= (int)L) return 1; break; case VK_BACK: if (!at) return 1; break; default: return vk >= VK_SPACE && vk != VK_UP && vk != VK_DOWN && vk < VK_F1; }
        if (vk != VK_DELETE && vk != VK_BACK) { wrt_put_i(e->o, "SelectionStart", at); return 1; }
        if (vk == VK_BACK) at--;
        if ((b = (WCHAR *)wrt_alloc((L + 1) * 2)) == NULL) return 1;
        memcpy(b, w, at * 2); memcpy(b + at, w + at + 1, (L - at - 1) * 2); n = hs_new(b, (int)L - 1); wrt_free(b);
    } else {
        if (ch == 13 && xe_b(e, "AcceptsReturn", 0)) ; else if (ch < 32) return ch == 8;
        if (max && (int)L >= max) return 1;
        if ((b = (WCHAR *)wrt_alloc((L + 2) * 2)) == NULL) return 1;
        memcpy(b, w, at * 2); b[at] = (WCHAR)ch; memcpy(b + at + 1, w + at, (L - at) * 2); at++; n = hs_new(b, (int)L + 1); wrt_free(b);
    }
    wrt_put_s(e->o, k, n); hs_del(n); wrt_put_i(e->o, "SelectionStart", at); xe_changed(e->o, k);
    if ((a = xa_args(k[0] == 'P' ? WUX "RoutedEventArgs" : WUC "TextChangedEventArgs", me)) != NULL) { wrt_fire(e->o, k[0] == 'P' ? "PasswordChanged" : "TextChanged", me, wo_def(a)); wo_rel(a); }
    return 1;
}

/* ---- ScrollViewer: where it stands, by the program -------------------------------------------------------------- */
static XE *xe_scroller_in(XE *e) { XE *k, *r; if (e->type == ET_SCROLL) return e->tpl ? NULL : e; for (k = e->kid; k; k = k->next) if ((r = xe_scroller_in(k)) != NULL) return r; return NULL; }
XE *xe_viewer(XE *e) { XE *q; if (!wo_is(e->o, WUC "ScrollContentPresenter")) return e; for (q = e->up; q; q = q->up) if (wo_is(q->o, WUC "ScrollViewer")) return q; return e; }          /* the ScrollViewer whose template it is in */
XE *xe_scroller(XE *e)                                       /* what moves in a ScrollViewer: itself, or the presenter in its template */
{ XE *k, *r; if (!e || !e->tpl) return e; for (k = e->kid; k; k = k->next) { if (k->type == ET_SCROLL && !k->tpl) return k; if (k->type != ET_SCROLL && (r = xe_scroller_in(k)) != NULL) return r; } return e; }
void sv_told(XE *e, int mid) { WO *a; double sx = e->sx, sy = e->sy; void *me; e = xe_viewer(e); me = xe_me(e); wrt_put_d(e->o, "HorizontalOffset", sx); wrt_put_d(e->o, "VerticalOffset", sy); if (wrt_has(e->o, "ViewChanged") && (a = xa_args(WUC "ScrollViewerViewChangedEventArgs", me)) != NULL) { BYTE y = (BYTE)mid; wrt_put(a, "IsIntermediate", 'b', &y, 1); wrt_fire(e->o, "ViewChanged", me, wo_def(a)); wo_rel(a); } }
static int sv_to(XE *e, double x, double y) { XW *w = xe_win(e); float a, b; if (w && w->dirty) xw_layout(w); a = MINF(MAXF((float)x, 0), e->mx); b = MINF(MAXF((float)y, 0), e->my); if (a == e->sx && b == e->sy) return 0; e->sx = a; e->sy = b; sv_told(e, 0); xe_dirty(e); return 1; }
static HRESULT WINAPI sv_change(WF *t, void *h, void *v, void *z, BYTE *ok) { XE *e = xe_scroller(xe_of(t->o)); double x, y; if (!ok) return E_POINTER; *ok = 0; (void)z; if (!e) return S_OK; x = e->sx; y = e->sy; if (h) wrt_unbox(h, PT_F8, &x); if (v) wrt_unbox(v, PT_F8, &y); *ok = (BYTE)sv_to(e, x, y); return S_OK; }
static HRESULT WINAPI sv_change2(WF *t, void *h, void *v, void *z, BYTE no, BYTE *ok) { (void)no; return sv_change(t, h, v, z, ok); }
static HRESULT WINAPI sv_x(WF *t, double d) { XE *e = xe_scroller(xe_of(t->o)); if (e) sv_to(e, d, e->sy); return S_OK; }
static HRESULT WINAPI sv_y(WF *t, double d) { XE *e = xe_scroller(xe_of(t->o)); if (e) sv_to(e, e->sx, d); return S_OK; }
#define SVG(n, x) static HRESULT WINAPI n(WF *t, double *d) { XE *e = xe_scroller(xe_of(t->o)); if (!d) return E_POINTER; *d = e ? (x) : 0; return S_OK; }
SVG(sv_ex, e->mx + e->w) SVG(sv_ey, e->my + e->h) SVG(sv_vw, e->w) SVG(sv_vh, e->h) SVG(sv_sw, e->mx) SVG(sv_sh, e->my) SVG(sv_hx, e->sx) SVG(sv_vy, e->sy)
static const WM M_SV2[] = { { "ChangeView#14", (void *)sv_change }, { "ChangeView#15", (void *)sv_change2 }, { NULL, NULL } };
static const WM M_SV[] = { { "ScrollToHorizontalOffset", (void *)sv_x }, { "ScrollToVerticalOffset", (void *)sv_y }, { "get_ExtentWidth", (void *)sv_ex }, { "get_ExtentHeight", (void *)sv_ey }, { "get_ViewportWidth", (void *)sv_vw }, { "get_ViewportHeight", (void *)sv_vh }, { "get_ScrollableWidth", (void *)sv_sw }, { "get_ScrollableHeight", (void *)sv_sh }, { "get_HorizontalOffset", (void *)sv_hx }, { "get_VerticalOffset", (void *)sv_vy }, { NULL, NULL } };
const WI wrt_i_xlay[] = { { WUC "IScrollViewer", M_SV, 0 }, { WUC "IScrollViewer2", M_SV2, 0 }, { NULL, NULL, 0 } };
