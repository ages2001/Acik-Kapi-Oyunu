/* RetroExtender - REXWRT.DLL: keyboard accelerators of XAML
 * SPDX-License-Identifier: GPL-2.0
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * An element can have KeyboardAccelerators (Ctrl+S on the entry "Save" of a
 * menu that is not even open).  A key goes first to those of the element that
 * has the keyboard and of all around it, then to those of the whole page and of
 * the flyouts that hang on it: the event Invoked; and if nobody has handled that,
 * the element does what a click on it does.
 *
 * A menu writes the keys at the right of an entry: what the program says
 * (KeyboardAcceleratorTextOverride), else the first accelerator in words.
 */
#include "wrtxaml.h"
#define WUX "Windows.UI.Xaml."
#define WUC WUX "Controls."

static WO *accs(WO *o) { WO *v = wo_of(wrt_get_o(o, "KeyboardAccelerators")); return v && wv_n(v) ? v : NULL; }
static int mods(void) { return (GetKeyState(VK_CONTROL) < 0 ? 1 : 0) | (GetKeyState(VK_MENU) < 0 ? 2 : 0) | (GetKeyState(VK_SHIFT) < 0 ? 4 : 0) | (GetKeyState(VK_LWIN) < 0 || GetKeyState(VK_RWIN) < 0 ? 8 : 0); }
static int enabled(XE *e) { for (; e; e = e->up) if (!xe_b(e, "IsEnabled", 1)) return 0; return 1; }
static int seen(XE *e) { for (; e; e = e->up) if (!xe_seen(e)) return 0; return 1; }
static int inside(XE *e, void *owner) { XE *o = xe_from(owner); for (; e; e = e->up) if (e == o) return 1; return 0; }
static int owns(XE *e, XE *focus, int vk, int md)            /* e's own; 1: it was one of them and something came of it */
{
    WO *v = accs(e->o), *a, *k; DWORD i; int done, t; void *so; if (!v) return 0;
    for (i = 0; i < wv_n(v); i++) {
        if ((k = wo_of(wv_at(v, i))) == NULL || wrt_get_i(k, "Key", 0) != vk || wrt_get_i(k, "Modifiers", 0) != md || !wrt_get_i(k, "IsEnabled", 1)) continue;
        if ((so = wrt_get_o(k, "ScopeOwner")) != NULL && !inside(focus, so)) continue;
        if (!enabled(e)) continue;
        if ((a = xa_args(WUX "Input.KeyboardAcceleratorInvokedEventArgs", NULL)) == NULL) return 0;
        wrt_put_o(a, "Element", wo_def(e->o)); wrt_put_o(a, "KeyboardAccelerator", wo_def(k)); wo_ref(e->o);
        wrt_fire(k, "Invoked", wo_def(k), wo_def(a)); done = wrt_get_i(a, "Handled", 0); wo_rel(a);
        if (wrt_tracing) wrt_log("accelerator %d+%d of %s: %s", md, vk, e->o->c ? NM(e->o->c->name) : "?", done ? "handled" : "a click");
        if (!done) { t = xe_type_of(e); if ((t >= ET_BUTTON && t <= ET_ITEM && !wo_is(e->o, WUC "Primitives.SelectorItem")) || wo_is(e->o, WUC "MenuFlyoutItemBase")) { xe_click(e); done = 1; } }
        wo_rel(e->o); if (done) return 1;
    }
    return 0;
}
static int within(WO *o, XE *focus, int vk, int md, int deep) /* the entries of a menu, open or not */
{
    WO *v = o ? wo_of(wrt_get_o(o, "Items")) : NULL, *k; DWORD i; XE *e; if (!v || deep > 6) return 0;
    for (i = 0; i < wv_n(v); i++) if ((k = wo_inner(wv_at(v, i))) != NULL && (e = xe_of(k)) != NULL) { if (owns(e, focus, vk, md)) return 1; if (wo_is(k, WUC "MenuFlyoutSubItem") && within(k, focus, vk, md, deep + 1)) return 1; }
    return 0;
}
static int below(XE *e, XE *focus, int vk, int md)
{
    XE *k, *n; static const char *const F[] = { "Flyout", "ContextFlyout", "FlyoutBase.AttachedFlyout" }; int i; if (!xe_seen(e)) return 0;
    if (owns(e, focus, vk, md)) return 1;
    for (i = 0; i < 3; i++) if (within(wo_inner(wrt_get_o(e->o, F[i])), focus, vk, md, 0)) return 1;
    if (e->type != ET_ITEMS && wrt_prop(e->o, "Items") && within(e->o, focus, vk, md, 0)) return 1;          /* (MenuBarItem) */
    for (k = e->kid; k; k = n) { n = k->next; if (below(k, focus, vk, md)) return 1; }
    return 0;
}
int acc_key(XW *w, XE *focus, int vk)                        /* a key goes down; 1: it was an accelerator */
{
    XE *e; int md; if (vk == VK_CONTROL || vk == VK_SHIFT || vk == VK_MENU || !w->root) return 0; md = mods();
    if (focus && focus->type == ET_BOX && md == 1 && (vk == 'C' || vk == 'V' || vk == 'X' || vk == 'A' || vk == 'Z' || vk == 'Y')) return 0;          /* (a text box needs these itself) */
    if (!(md & 11) && !(vk >= VK_F1 && vk <= VK_F24) && focus && focus->type == ET_BOX) return 0;
    for (e = focus; e; e = e->up) if (seen(e) && owns(e, focus, vk, md)) return 1;
    return below(w->root, focus, vk, md);
}
static int words(WO *k, char *b)                             /* "Ctrl+Shift+S" */
{
    static const struct { int vk; const char *t; } N[] = { { VK_DELETE, "Del" }, { VK_INSERT, "Insert" }, { VK_HOME, "Home" }, { VK_END, "End" }, { VK_PRIOR, "PgUp" }, { VK_NEXT, "PgDn" }, { VK_LEFT, "Left" }, { VK_RIGHT, "Right" }, { VK_UP, "Up" }, { VK_DOWN, "Down" }, { VK_RETURN, "Enter" }, { VK_ESCAPE, "Esc" }, { VK_SPACE, "Space" }, { VK_TAB, "Tab" }, { VK_BACK, "Backspace" }, { VK_ADD, "Plus" }, { VK_SUBTRACT, "Minus" }, { VK_MULTIPLY, "Multiply" }, { VK_DIVIDE, "Divide" }, { 0xBB, "Plus" }, { 0xBD, "Minus" }, { 0xBC, "," }, { 0xBE, "." } };
    int m = wrt_get_i(k, "Modifiers", 0), v = wrt_get_i(k, "Key", 0), i; char *p = b;
    if (m & 1) p += wsprintfA(p, "Ctrl+"); if (m & 2) p += wsprintfA(p, "Alt+"); if (m & 8) p += wsprintfA(p, "Windows+"); if (m & 4) p += wsprintfA(p, "Shift+");
    if ((v >= '0' && v <= '9') || (v >= 'A' && v <= 'Z')) { wsprintfA(p, "%c", v); return 1; } if (v >= VK_F1 && v <= VK_F24) { wsprintfA(p, "F%d", v - VK_F1 + 1); return 1; }
    if (v >= VK_NUMPAD0 && v <= VK_NUMPAD9) { wsprintfA(p, "%c", '0' + v - VK_NUMPAD0); return 1; }
    for (i = 0; i < (int)(sizeof N / sizeof N[0]); i++) if (N[i].vk == v) { lstrcpyA(p, N[i].t); return 1; } return 0;
}
void acc_text(WO *o)                                         /* before the template: it binds to this property */
{
    char b[80]; WO *v; HS s; if (wrt_get_s(o, "KeyboardAcceleratorTextOverride") || (v = accs(o)) == NULL || wrt_get_i(wo_of(wv_at(v, 0)), "Key", 0) == 0 || wrt_get_i(o, "KeyboardAcceleratorPlacementMode", 0) == 1 || !words(wo_of(wv_at(v, 0)), b)) return;
    s = hs_a(b); wrt_put_s(o, "KeyboardAcceleratorTextOverride", s); hs_del(s); if (o->chg) o->chg(o, "KeyboardAcceleratorTextOverride");
}
void acc_show(XE *e) { if (wrt_get_s(e->o, "KeyboardAcceleratorTextOverride")) xt_goto_a(e, "KeyboardAcceleratorTextVisible"); }          /* after it */
void acc_wide(WO *menu)                                      /* the keys of a menu begin below each other */
{
    WO *v = wo_of(wrt_get_o(menu, "Items")), *k, *t; DWORD i, n; int w = 0, c, any = 0; char face[LF_FACESIZE + 32]; TXF *f; int wt = 400; const WCHAR *s; UINT L; if (!v) return; n = wv_n(v);
    lstrcpyA(face, "Segoe UI"); tx_family("Segoe UI", 12, &wt, face); f = tx_font(face, 12, wt, 0);
    for (i = 0; i < n; i++) if ((k = wo_inner(wv_at(v, i))) != NULL && wo_is(k, WUC "MenuFlyoutItem")) { HS h; acc_text(k); if ((h = wrt_get_s(k, "KeyboardAcceleratorTextOverride")) != NULL && (s = hs_raw(h, &L)) != NULL && L) { any = 1; if ((c = tx_wide(f, s, (int)L)) > w) w = c; } }
    if (!any) return;
    for (i = 0; i < n; i++) if ((k = wo_inner(wv_at(v, i))) != NULL && wo_is(k, WUC "MenuFlyoutItem")) {
        if ((t = wo_of(wrt_get_o(k, "TemplateSettings"))) == NULL) { if ((t = wo_new(WUC "Primitives.MenuFlyoutItemTemplateSettings")) == NULL) return; wrt_put_own(k, "TemplateSettings", t); t = wo_of(wrt_get_o(k, "TemplateSettings")); }
        if (t && wrt_get_d(t, "KeyboardAcceleratorTextMinWidth", -1) != w) { wrt_put_d(t, "KeyboardAcceleratorTextMinWidth", w); if (t->chg) t->chg(t, "KeyboardAcceleratorTextMinWidth"); }
    }
}
