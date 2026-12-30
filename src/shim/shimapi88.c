
/*
 * shimapi88.c - RetroExtender shim, batch 88: menu item text on Windows
 *               NT 3.x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Two things the menus of NT 3.x cannot show:
 *
 *   symbols  the menu font of NT 3.x (System) has the characters of the
 *            ANSI code page only; programs put symbols in their menu bar
 *            (Notepad++ 8.9: "＋", "▼", "✕" at the right end) and NT 3.x
 *            drew a bar for each.  Such characters are written with the
 *            nearest ASCII ones ("+", "v", "x" ...).
 *   MFT_RIGHTJUSTIFY  (0x4000, Windows 95 / NT 4.0) puts an item and those
 *            after it at the right end of the menu bar.  NT 3.x ignores it
 *            (the items went on a second line).  NT 3.x right-aligns an
 *            item whose text begins with a backspace (the MF_HELP form of
 *            Windows 3.x): the flag becomes that prefix.  A tab and what
 *            follows it (a shortcut key) are left out of a menu bar item
 *            there.
 *
 * InsertMenu(Item), AppendMenu, ModifyMenu and SetMenuItemInfo, A and W,
 * pass the text through this on NT 3.x and call the system's.
 */
#define REXAPI
#include <string.h>
#include <windows.h>
#include "rex.h"
#include "shimhost.h"

BOOL rexsh_mii_put(FARPROC fn, HMENU h, UINT item, BOOL bypos, const void *m, int wide, int insert);           /* shimapi332.c */
#define RX_MFT_RIGHTJUSTIFY 0x4000
#define RX_MIIM_STRING 0x40
#define RX_MIIM_FTYPE  0x100
#define RX_MIIM_TYPE   0x10

static int nt3x88(void)
{
    DWORD v = GetVersion();
    return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 4;
}
static int nt40_88(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOWORD(v) == 4; }
const WCHAR *rexsh_menutext(const WCHAR *in, WCHAR *out, int cap);        /* shimapi187.c: dots, dashes, quotation marks */
/* NT 3.51 knows MF_RIGHTJUSTIFY (measured: Notepad++'s menu bar); NT 3.1 and 3.5 take the backspace form */
static int noright88(void)
{
    DWORD v = GetVersion();
    return nt3x88() && HIBYTE(LOWORD(v)) < 51;
}

static WCHAR sym88(WCHAR c)
{
    switch (c) {
    case 0xFF0B: case 0x2795: case 0x271A: case 0x2629: return '+';
    case 0x2212: case 0x2796: case 0xFF0D: return '-';
    case 0x25BC: case 0x25BE: case 0x25BF: case 0x2BC6: case 0x2B07: case 0x2193: case 0x2304: return 'v';
    case 0x25B2: case 0x25B4: case 0x25B5: case 0x2BC5: case 0x2B06: case 0x2191: return '^';
    case 0x25B6: case 0x25BA: case 0x25B8: case 0x2192: case 0x27A4: return '>';
    case 0x25C0: case 0x25C4: case 0x25C2: case 0x2190: return '<';
    case 0x2715: case 0x2716: case 0x2717: case 0x2718: case 0x274C: case 0x2A2F: return 'x';
    case 0x2713: case 0x2714: case 0x221A: return 'v';
    case 0x2026: return 0x2026;                          /* in the code page */
    case 0x2022: case 0x25CF: case 0x2219: return 0x00B7;
    case 0x2630: case 0x2261: return '=';
    }
    return c;
}

/* the text for NT 3.x; NULL: as given.  right: MFT_RIGHTJUSTIFY was asked */
static const WCHAR *text88(const WCHAR *in, WCHAR *out, int cap, int right)
{
    int i, o = 0, changed = right;
    if (!in || !((ULONG_PTR)in >> 16)) return NULL;
    if (right && o < cap - 1) out[o++] = 0x08;
    for (i = 0; in[i] && o < cap - 1; i++) {
        WCHAR c = in[i];
        if (right && c == '\t') { changed = 1; break; }
        if (c >= 0x2000) { WCHAR n = sym88(c); if (n != c) { c = n; changed = 1; } }
        out[o++] = c;
    }
    out[o] = 0;
    return changed ? out : NULL;
}
static const char *texta88(const char *in, char *out, int cap, int right)
{
    int i, o = 0;
    if (!right || !in || !((ULONG_PTR)in >> 16)) return NULL;
    out[o++] = 0x08;
    for (i = 0; in[i] && in[i] != '\t' && o < cap - 1; i++) out[o++] = in[i];
    out[o] = 0;
    return out;
}

typedef struct {
    UINT cbSize, fMask, fType, fState, wID; HMENU hSubMenu; HBITMAP hbmpChecked, hbmpUnchecked;
    ULONG_PTR dwItemData; LPWSTR dwTypeData; UINT cch; HBITMAP hbmpItem;
} RX88_MII;

/* MF_BYCOMMAND as Windows NT 4.0 and later resolve it: the items in order,
 * a popup's items before the items after it.  NT 3.x looks at the items of
 * the menu itself first - an id that a menu bar item shares with an item of
 * a popup (Notepad++: "+" and File > New) then named the menu bar item, and
 * Notepad++ wrote "New"'s shortcut into the menu bar.  Found: the menu
 * holding it and the position there. */
int rexsh_mi_subid(HMENU sub, UINT *id);                                        /* shimapi154.c: the identifier InsertMenuItem gave a submenu's item */
static int find88(HMENU h, UINT id, HMENU *in, UINT *pos, int depth)
{
    int i, n = GetMenuItemCount(h); UINT own;
    for (i = 0; i < n; i++) {
        HMENU sub = GetSubMenu(h, i);
        if (sub && depth < 8 && find88(sub, id, in, pos, depth + 1)) return 1;
        if (GetMenuItemID(h, i) == id || (sub && ((UINT_PTR)sub == (UINT_PTR)id || (rexsh_mi_subid(sub, &own) && own == id)))) { *in = h; *pos = (UINT)i; return 1; }
    }
    return 0;
}
/* MF_BYCOMMAND -> MF_BYPOSITION in the menu found (NT 3.x) */
static void bycmd88(HMENU *h, UINT *item, UINT *f)
{
    HMENU m; UINT p;
    if (!nt3x88() || (*f & MF_BYPOSITION) || !*h) return;
    if (find88(*h, *item, &m, &p, 0)) { *h = m; *item = p; *f |= MF_BYPOSITION; }
}

/* the same for the functions of shimapi12.c: *item becomes a position in *h; 0: no such item */
int rexsh_mi_find(HMENU *h, UINT *item)
{
    HMENU m; UINT p;
    if (!*h || !find88(*h, *item, &m, &p, 0)) return 0;
    *h = m; *item = p; return 1;
}

/* shimapi154.c: what NT 3.x does not keep of an item */
typedef struct { int pos, ord; HMENU sub; UINT id; } RX_MISIG;                  /* which item it is (shimapi154.c) */
void rexsh_mi_clear(HMENU m, HMENU sub);
void rexsh_mi_ins(HMENU m, int pos);
void rexsh_mi_sig(HMENU m, int pos, RX_MISIG *q);
void rexsh_mi_del(HMENU m, const RX_MISIG *q);
void rexsh_mi_moved(HMENU m, const RX_MISIG *q);
void rexsh_mi_note(HMENU m, int pos, const UINT *id, int own, const ULONG_PTR *data, const WCHAR *text);
int rexsh_mi_get(HMENU m, int pos, UINT *rid, ULONG_PTR *data, int *own, WCHAR *text, int cap);
/* before an item comes in: where it will stand, -1 where nothing is kept of it */
static int into88(HMENU *h, UINT *p, UINT *f, HMENU sub)
{
    int n;
    if (!nt3x88() || !*h) return -1;
    bycmd88(h, p, f); rexsh_mi_clear(*h, sub); n = GetMenuItemCount(*h);
    return !(*f & MF_BYPOSITION) || n < 0 ? -1 : *p >= (UINT)n ? n : (int)*p;
}
/* it is there */
static void in88(HMENU h, int at, UINT f, const void *data)
{
    ULONG_PTR d = (ULONG_PTR)data;
    if (at < 0) return;
    rexsh_mi_ins(h, at); if (f & MF_OWNERDRAW) rexsh_mi_note(h, at, NULL, 1, &d, NULL);
}
static int isstr88(UINT f) { return !(f & (MF_BITMAP | MF_OWNERDRAW | MF_SEPARATOR)); }
/* An item keeps its text when it becomes owner-drawn (Windows 98 / 2000), and
 * the program reads it back while it draws; on NT 3.x the item's data takes
 * the text's place.  Text and data go into the table (shimapi154.c) before.
 * Measured: Winamp gives its menus the look of the skin that way - they came
 * up with arrows and check marks and no words. */
static void owned88(HMENU h, int pos, const void *data)
{
    WCHAR t[256]; ULONG_PTR d = (ULONG_PTR)data; int own = 0;
    if (!nt3x88() || !h || pos < 0) return;
    t[0] = 0;
    if (!rexsh_mi_get(h, pos, NULL, NULL, &own, NULL, 0) || !own) GetMenuStringW(h, (UINT)pos, t, 256, MF_BYPOSITION);
    rexsh_mi_note(h, pos, NULL, 1, &d, t[0] ? t : NULL);
}

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
static void mtrace88(const char *what, UINT f, UINT_PTR id, const WCHAR *w)
{
    static int on = -1; char t[64]; int i;
    if (on < 0) { char v[4]; on = GetEnvironmentVariableA("REX_MSGTRACE", v, sizeof v) > 0; }
    if (!on) return;
    t[0] = 0;
    if (w && HIWORD((ULONG_PTR)w) && !(f & (MF_BITMAP | MF_OWNERDRAW))) for (i = 0; i < 63 && w[i]; i++) { t[i] = (char)(w[i] < 128 ? w[i] : '?'); t[i + 1] = 0; }
    rexsh_trace(what, t, f, (DWORD)id);
}
BOOL rexsh_ins88(HMENU h, UINT p, UINT f, UINT_PTR id, LPCWSTR s)        /* shimapi154.c: the item stays the one it was */
{
    WCHAR b[256]; const WCHAR *t;
    if (isstr88(f) && (t = text88(s, b, 256, (f & RX_MFT_RIGHTJUSTIFY) && noright88())) != NULL) s = t;
    if (noright88()) f &= ~RX_MFT_RIGHTJUSTIFY;
    return InsertMenuW(h, p, f, id, s);
}
REXAPI BOOL WINAPI rex88_InsertMenuW(HMENU h, UINT p, UINT f, UINT_PTR id, LPCWSTR s)
{
    WCHAR b[256], ty[256]; const WCHAR *t; int at;
    if (isstr88(f)) s = rexsh_menutext(s, ty, 256);
    if (nt40_88()) return InsertMenuW(h, p, f, id, s);
    mtrace88("menu InsertMenuW", f, id, s);
    if (nt3x88() && isstr88(f) && (t = text88(s, b, 256, (f & RX_MFT_RIGHTJUSTIFY) && noright88())) != NULL) s = t;
    if (noright88()) f &= ~RX_MFT_RIGHTJUSTIFY;
    at = into88(&h, &p, &f, (f & MF_POPUP) ? (HMENU)id : NULL);
    if (!InsertMenuW(h, p, f, id, s)) return FALSE;
    in88(h, at, f, s); return TRUE;
}
REXAPI BOOL WINAPI rex88_InsertMenuA(HMENU h, UINT p, UINT f, UINT_PTR id, LPCSTR s)
{
    char b[256]; const char *t; int at;
    if (nt3x88() && isstr88(f) && (t = texta88(s, b, 256, (f & RX_MFT_RIGHTJUSTIFY) && noright88())) != NULL) s = t;
    if (noright88()) f &= ~RX_MFT_RIGHTJUSTIFY;
    at = into88(&h, &p, &f, (f & MF_POPUP) ? (HMENU)id : NULL);
    if (!InsertMenuA(h, p, f, id, s)) return FALSE;
    in88(h, at, f, s); return TRUE;
}
REXAPI BOOL WINAPI rex88_AppendMenuW(HMENU h, UINT f, UINT_PTR id, LPCWSTR s)
{
    WCHAR b[256], ty[256]; const WCHAR *t; UINT p = 0xFFFFFFFFUL; int at;
    if (isstr88(f)) s = rexsh_menutext(s, ty, 256);
    if (nt40_88()) return AppendMenuW(h, f, id, s);
    if (nt3x88() && isstr88(f) && (t = text88(s, b, 256, (f & RX_MFT_RIGHTJUSTIFY) && noright88())) != NULL) s = t;
    if (noright88()) f &= ~RX_MFT_RIGHTJUSTIFY;
    f |= MF_BYPOSITION; at = into88(&h, &p, &f, (f & MF_POPUP) ? (HMENU)id : NULL); f &= ~MF_BYPOSITION;
    if (!AppendMenuW(h, f, id, s)) return FALSE;
    in88(h, at, f, s); return TRUE;
}
REXAPI BOOL WINAPI rex88_AppendMenuA(HMENU h, UINT f, UINT_PTR id, LPCSTR s)
{
    char b[256]; const char *t; UINT p = 0xFFFFFFFFUL; int at;
    if (nt3x88() && isstr88(f) && (t = texta88(s, b, 256, (f & RX_MFT_RIGHTJUSTIFY) && noright88())) != NULL) s = t;
    if (noright88()) f &= ~RX_MFT_RIGHTJUSTIFY;
    f |= MF_BYPOSITION; at = into88(&h, &p, &f, (f & MF_POPUP) ? (HMENU)id : NULL); f &= ~MF_BYPOSITION;
    if (!AppendMenuA(h, f, id, s)) return FALSE;
    in88(h, at, f, s); return TRUE;
}
/* Owner-drawn items in a menu bar: NT 3.x draws a submenu arrow in each and
 * wraps the bar into rows, and the program's drawing of the text does not
 * show (measured: Process Explorer 17.22's bar on NT 3.1 - three rows of
 * arrows, no names).  Programs draw their bar themselves for colour themes
 * only; on NT 3.x a bar item stays the text item it is, which NT 3.x draws.
 * A menu is a bar when it is the menu of a window of this thread. */
static BOOL CALLBACK isbar_cb88(HWND w, LPARAM l)
{
    HMENU *h = (HMENU *)l;
    if (GetMenu(w) == *h) { *h = NULL; return FALSE; }
    return TRUE;
}
static int isbar88(HMENU h)
{
    HMENU t = h;
    if (!h || !nt3x88()) return 0;
    EnumThreadWindows(GetCurrentThreadId(), isbar_cb88, (LPARAM)&t);
    return t == NULL;
}
/* ModifyMenu destroys the submenu of the item it changes, on NT 3.x also
 * when the item keeps it (measured, shimapi150.c); later systems leave it
 * then - programs write new texts into their menu bars that way.  It stays
 * there as well when the item is made a string and no word is said of the
 * submenu (measured on NT 4.0, probe MNUSUB; CrystalDiskInfo translates its
 * bar like this and then asks for the submenus) */
static int keepsub88(HMENU h, UINT *p, UINT *pf, UINT_PTR *pid)
{
    int i, n; UINT f = *pf; UINT_PTR id = *pid; HMENU s;
    if (!nt3x88()) return 0;
    if (!(f & MF_POPUP)) {
        if (!(f & MF_BYPOSITION) || (f & MF_SEPARATOR) || (s = GetSubMenu(h, (int)*p)) == NULL) return 0;
        *pf = f |= MF_POPUP; *pid = id = (UINT_PTR)s;
    }
    if (!id) return 0;
    if (f & MF_BYPOSITION) i = (int)*p;
    else { n = GetMenuItemCount(h); for (i = 0; i < n && GetSubMenu(h, i) != (HMENU)id; i++) ; if (i == n) return 0; }
    if (GetSubMenu(h, i) != (HMENU)id) return 0;
    *p = (UINT)i;
    return RemoveMenu(h, (UINT)i, MF_BYPOSITION);
}
/* ModifyMenu: the item becomes owner-drawn (its text is noted), or it is one no longer */
static void changed88(HMENU h, UINT p, UINT f, UINT_PTR id, const void *s)
{
    HMENU sub; UINT cur; int own = 0;
    if (!nt3x88() || !h || !(f & MF_BYPOSITION)) return;
    sub = GetSubMenu(h, (int)p); cur = sub ? 0 : GetMenuItemID(h, (int)p);
    if (f & MF_OWNERDRAW) {
        owned88(h, (int)p, s);
        if (!sub && !(f & MF_POPUP) && (UINT)id != cur) { UINT n = (UINT)id; rexsh_mi_note(h, (int)p, &n, 1, NULL, NULL); }
    } else if (rexsh_mi_get(h, (int)p, NULL, NULL, &own, NULL, 0) && own) rexsh_mi_note(h, (int)p, NULL, 0, NULL, NULL);
}
/* An item of a menu bar stays text on NT 3.x (it has no height there else and
 * gets a submenu's arrow, shimapi154.c).  What the program said of it is kept
 * all the same: the item's data - GetMenuItemInfo gave 0 back, and Free
 * Download Manager 3.9 reads its own object through it (null pointer at its
 * start) - and a new identifier, state or submenu.  *f and *s: what is to be
 * written instead; 0 = nothing, the item is as the program wants it */
static int barown88(HMENU h, UINT p, UINT *f, UINT_PTR id, const void **s, WCHAR *t, int cap)
{
    ULONG_PTR d = (ULONG_PTR)*s; HMENU sub; UINT st, want = *f & (MF_GRAYED | MF_DISABLED | MF_CHECKED | MF_MENUBREAK | MF_MENUBARBREAK);
    if (!(*f & MF_BYPOSITION) || (st = GetMenuState(h, p, MF_BYPOSITION)) == 0xFFFFFFFFUL) return -1;
    rexsh_mi_note(h, (int)p, NULL, 0, &d, NULL);
    sub = GetSubMenu(h, (int)p); st &= MF_GRAYED | MF_DISABLED | MF_CHECKED | MF_MENUBREAK | MF_MENUBARBREAK;
    if (st == want && ((*f & MF_POPUP) ? (UINT_PTR)sub == id : sub != NULL || GetMenuItemID(h, (int)p) == (UINT)id)) return 0;
    t[0] = 0; GetMenuStringW(h, p, t, cap, MF_BYPOSITION);
    *f &= ~(UINT)MF_OWNERDRAW; *s = t;
    return 1;
}
REXAPI BOOL WINAPI rex88_ModifyMenuW(HMENU h, UINT p, UINT f, UINT_PTR id, LPCWSTR s)
{
    WCHAR b[256], ty[256]; const WCHAR *t; RX_MISIG q; BOOL r;
    if (isstr88(f)) s = rexsh_menutext(s, ty, 256);
    if (nt40_88()) return ModifyMenuW(h, p, f, id, s);
    mtrace88("menu ModifyMenuW", f, id, s);
    bycmd88(&h, &p, &f);
    if ((f & MF_OWNERDRAW) && isbar88(h)) {
        const void *v = s; int k = barown88(h, p, &f, id, &v, ty, 256);
        mtrace88("menu bar item kept as text", f, id, NULL);
        if (k <= 0) { if (k < 0) SetLastError(ERROR_INVALID_PARAMETER); return k == 0; }
        s = (LPCWSTR)v;
    }
    if (nt3x88() && isstr88(f) && (t = text88(s, b, 256, (f & RX_MFT_RIGHTJUSTIFY) && noright88())) != NULL) s = t;
    if (noright88()) f &= ~RX_MFT_RIGHTJUSTIFY;
    changed88(h, p, f, id, s); q.pos = -1;
    if (nt3x88() && h && (f & MF_BYPOSITION)) rexsh_mi_sig(h, (int)p, &q);
    if (keepsub88(h, &p, &f, &id)) r = InsertMenuW(h, p, f | MF_BYPOSITION, id, s); else r = ModifyMenuW(h, p, f, id, s);
    if (r) rexsh_mi_moved(h, &q);
    return r;
}
REXAPI BOOL WINAPI rex88_ModifyMenuA(HMENU h, UINT p, UINT f, UINT_PTR id, LPCSTR s)
{
    char b[256]; const char *t; RX_MISIG q; BOOL r;
    bycmd88(&h, &p, &f);
    if (nt3x88() && (f & MF_OWNERDRAW) && isbar88(h)) {
        WCHAR w[256]; const void *v = s; int k = barown88(h, p, &f, id, &v, w, 256);
        if (k <= 0) { if (k < 0) SetLastError(ERROR_INVALID_PARAMETER); return k == 0; }
        return rex88_ModifyMenuW(h, p, f, id, w);
    }
    if (nt3x88() && isstr88(f) && (t = texta88(s, b, 256, (f & RX_MFT_RIGHTJUSTIFY) && noright88())) != NULL) s = t;
    if (noright88()) f &= ~RX_MFT_RIGHTJUSTIFY;
    changed88(h, p, f, id, s); q.pos = -1;
    if (nt3x88() && h && (f & MF_BYPOSITION)) rexsh_mi_sig(h, (int)p, &q);
    if (keepsub88(h, &p, &f, &id)) r = InsertMenuA(h, p, f | MF_BYPOSITION, id, s); else r = ModifyMenuA(h, p, f, id, s);
    if (r) rexsh_mi_moved(h, &q);
    return r;
}

/* MENUITEMINFO: a copy with the text changed (InsertMenuItem / SetMenuItemInfo) */
REXAPI BOOL WINAPI rex_InsertMenuItemW(HMENU h, UINT item, BOOL bypos, const void *m);   /* shimapi12.c */
REXAPI BOOL WINAPI rex_SetMenuItemInfoW(HMENU h, UINT item, BOOL bypos, const void *m);
static const RX88_MII *mii88(const RX88_MII *m, RX88_MII *c, WCHAR *b, int cap, int wide)
{
    const WCHAR *t = NULL; int right;
    if (!m || !nt3x88() || m->cbSize < 44) return m;
    if (!(m->fMask & (RX_MIIM_TYPE | RX_MIIM_FTYPE | RX_MIIM_STRING))) return m;
    right = (m->fMask & (RX_MIIM_TYPE | RX_MIIM_FTYPE)) && (m->fType & RX_MFT_RIGHTJUSTIFY) && noright88();
    memcpy(c, m, m->cbSize < sizeof *c ? m->cbSize : sizeof *c);
    if ((m->fMask & (RX_MIIM_TYPE | RX_MIIM_STRING)) && !(m->fType & (MF_BITMAP | MF_OWNERDRAW | MF_SEPARATOR)) && m->dwTypeData) {
        if (wide) t = text88(m->dwTypeData, b, cap, right);
        else t = (const WCHAR *)texta88((const char *)m->dwTypeData, (char *)b, cap * 2, right);
        if (t) { c->dwTypeData = (LPWSTR)t; c->cch = 0; }
    }
    if (noright88()) c->fType &= ~RX_MFT_RIGHTJUSTIFY;
    return c;
}
/* what the item is told goes into the table (shimapi154.c).  An owner-drawn
 * item that comes into a menu bar with its text is written as text there:
 * then *k is the item to insert and the result is 1.  set: SetMenuItemInfo.
 * InsertMenuItem asks twice: before (at < 0, nothing is noted) and when the
 * item stands at at */
static int note88(HMENU h, UINT item, BOOL bypos, const RX88_MII *m, RX88_MII *k, int wide, int set, int at)
{
    HMENU sub = NULL; UINT id = 0; int own = -1; WCHAR t[256]; const WCHAR *s = NULL; const RX88_MII *q = m;
    if (!nt3x88() || !m || m->cbSize < 44 || !h) return 0;
    if (set) {
        UINT f = bypos ? MF_BYPOSITION : 0, p = item; HMENU in = h;
        bycmd88(&in, &p, &f);
        if (!(f & MF_BYPOSITION)) return 0;
        h = in; item = p; at = (int)p; sub = GetSubMenu(h, (int)p); id = sub ? 0 : GetMenuItemID(h, (int)p);
        if ((m->fMask & 4 /* MIIM_SUBMENU */) && m->hSubMenu) sub = m->hSubMenu;
    } else {
        if (m->fMask & 4) sub = m->hSubMenu;
        if (!sub && (m->fMask & 2 /* MIIM_ID */)) id = m->wID;
        if (at >= 0) rexsh_mi_ins(h, at);
    }
    if (m->fMask & (RX_MIIM_TYPE | RX_MIIM_FTYPE)) own = (m->fType & MF_OWNERDRAW) != 0;
    if ((m->fMask & (RX_MIIM_TYPE | RX_MIIM_STRING)) && !(m->fType & (MF_BITMAP | MF_SEPARATOR)) && HIWORD((ULONG_PTR)m->dwTypeData)) {
        if (wide) s = m->dwTypeData;
        else { t[0] = 0; MultiByteToWideChar(CP_ACP, 0, (const char *)m->dwTypeData, -1, t, 255); t[255] = 0; s = t; }
        if (IsBadReadPtr(s, 2)) s = NULL;
    }
    if (own != 1 && !(m->fMask & (0x20 /* MIIM_DATA */)) && !((m->fMask & 2) && (sub || (set && m->wID != id)))) return 0;           /* nothing NT 3.x would lose */
    if (own == 1 && !s && set) {                                       /* (it was text until now: owned88) */
        int was = 0;
        if (!rexsh_mi_get(h, at, NULL, NULL, &was, NULL, 0) || !was) { t[0] = 0; if (GetMenuStringW(h, item, t, 256, MF_BYPOSITION) > 0) s = t; }
    }
    if (own == 1 && s && isbar88(h)) {
        memcpy(k, q, q->cbSize < sizeof *k ? q->cbSize : sizeof *k);
        k->fType &= ~MF_OWNERDRAW; own = 0;
        if (at >= 0) rexsh_mi_note(h, at, (m->fMask & 2) ? &m->wID : NULL, own, (m->fMask & 0x20) ? &m->dwItemData : NULL, s);
        return 1;
    }
    if (at >= 0) rexsh_mi_note(h, at, (m->fMask & 2) ? &m->wID : NULL, own, (m->fMask & 0x20) ? &m->dwItemData : NULL, s);
    return 0;
}
REXAPI BOOL WINAPI rex88_InsertMenuItemW(HMENU h, UINT item, BOOL bypos, const RX88_MII *m)
{
    RX88_MII c, k; WCHAR b[256];
    UINT f = bypos ? MF_BYPOSITION : 0; int at = -1; BOOL r; const RX88_MII *o = m;
    if (m && m->cbSize >= 44) at = into88(&h, &item, &f, (m->fMask & 4 /* MIIM_SUBMENU */) ? m->hSubMenu : NULL);
    if (note88(h, item, f != 0, m, &k, 1, 0, -1)) m = &k;
    r = rex_InsertMenuItemW(h, item, f != 0, mii88(m, &c, b, 256, 1));
    if (r && at >= 0) note88(h, item, TRUE, o, &k, 1, 0, at);
    return r;
}
REXAPI BOOL WINAPI rex88_SetMenuItemInfoW(HMENU h, UINT item, BOOL bypos, const RX88_MII *m)
{
    RX88_MII c, n; WCHAR b[256];
    if (m) mtrace88("menu SetMenuItemInfoW mask/type", m->fMask, m->fType, NULL);
    if (note88(h, item, bypos, m, &n, 1, 1, -1)) m = &n;
    if (m && m->cbSize >= 44 && (m->fMask & (RX_MIIM_TYPE | RX_MIIM_FTYPE)) && (m->fType & MF_OWNERDRAW) && isbar88(h)) {
        RX88_MII k;
        memcpy(&k, m, m->cbSize < sizeof k ? m->cbSize : sizeof k);
        k.fMask &= ~(RX_MIIM_TYPE | RX_MIIM_FTYPE);
        mtrace88("menu bar item kept as text", m->fType, item, NULL);
        if (!(k.fMask & ~0x20UL)) return TRUE;          /* nothing left (MIIM_DATA alone: for the drawing) */
        return rex_SetMenuItemInfoW(h, item, bypos, &k);
    }
    return rex_SetMenuItemInfoW(h, item, bypos, mii88(m, &c, b, 256, 1));
}
/* the ANSI forms where USER32 has none (NT 3.x): the same with the text converted */
static const RX88_MII *towide88(const RX88_MII *m, RX88_MII *c, WCHAR *b, int cap)
{
    if (!m || m->cbSize < 44) return m;
    memcpy(c, m, m->cbSize < sizeof *c ? m->cbSize : sizeof *c);
    if ((m->fMask & (RX_MIIM_TYPE | RX_MIIM_STRING)) && !(m->fType & (MF_BITMAP | MF_SEPARATOR)) && HIWORD((ULONG_PTR)m->dwTypeData)) {
        b[0] = 0;
        if (!IsBadStringPtrA((const char *)m->dwTypeData, 1)) MultiByteToWideChar(CP_ACP, 0, (const char *)m->dwTypeData, -1, b, cap - 1);
        b[cap - 1] = 0; c->dwTypeData = b; c->cch = 0;
    }
    return c;
}
REXAPI BOOL WINAPI rex88_InsertMenuItemA(HMENU h, UINT item, BOOL bypos, const RX88_MII *m)
{
    typedef BOOL (WINAPI *P)(HMENU, UINT, BOOL, const RX88_MII *);
    P f = (P)GetProcAddress(GetModuleHandleA("USER32.DLL"), "InsertMenuItemA");
    RX88_MII c, k; WCHAR b[256];
    if (!f) return rex88_InsertMenuItemW(h, item, bypos, towide88(m, &c, b, 256));
    if (note88(h, item, bypos, m, &k, 0, 0, -1)) m = &k;
    return rexsh_mii_put((FARPROC)f, h, item, bypos, mii88(m, &c, b, 256, 0), 0, 1);
}
REXAPI BOOL WINAPI rex88_SetMenuItemInfoA(HMENU h, UINT item, BOOL bypos, const RX88_MII *m)
{
    typedef BOOL (WINAPI *P)(HMENU, UINT, BOOL, const RX88_MII *);
    P f = (P)GetProcAddress(GetModuleHandleA("USER32.DLL"), "SetMenuItemInfoA");
    RX88_MII c, n; WCHAR b[256];
    if (!f) return rex88_SetMenuItemInfoW(h, item, bypos, towide88(m, &c, b, 256));
    if (note88(h, item, bypos, m, &n, 0, 1, -1)) m = &n;
    return rexsh_mii_put((FARPROC)f, h, item, bypos, mii88(m, &c, b, 256, 0), 0, 0);
}

static void cpyn88(WCHAR *d, const WCHAR *s, int n) { int i; for (i = 0; i < n - 1 && s[i]; i++) d[i] = s[i]; d[i] = 0; }
/* the text of an owner-drawn item, as Windows 98 / 2000 still know it; 0: another item, or none kept */
static int owntext88(HMENU h, UINT item, UINT f, WCHAR *t, int cap)
{
    int own = 0;
    if (!nt3x88() || !h || !(f & MF_BYPOSITION)) return 0;
    return rexsh_mi_get(h, (int)item, NULL, NULL, &own, t, cap) && own ? lstrlenW(t) : 0;
}
/* No buffer: how long is the text?  NT 3.x answers 0 (documented since
 * Windows 95; MFC's CMenu::GetMenuString(CString&) asks this way first -
 * measured: Media Player Classic wrote its menus anew with nothing but the
 * shortcuts in them). */
REXAPI int WINAPI rex88_GetMenuStringW(HMENU h, UINT item, LPWSTR s, int n, UINT f)
{
    WCHAR t[512]; int k;
    bycmd88(&h, &item, &f);
    if ((k = owntext88(h, item, f, t, 256)) != 0) { if (!s || n <= 0) return k; cpyn88(s, t, n); return k < n ? k : n - 1; }
    if ((!s || n <= 0) && nt3x88()) return GetMenuStringW(h, item, t, 512, f);
    return GetMenuStringW(h, item, s, n, f);
}
REXAPI int WINAPI rex88_GetMenuStringA(HMENU h, UINT item, LPSTR s, int n, UINT f)
{
    WCHAR t[256]; char a[512];
    bycmd88(&h, &item, &f);
    if (owntext88(h, item, f, t, 256) && WideCharToMultiByte(CP_ACP, 0, t, -1, a, sizeof a, NULL, NULL)) { int k = lstrlenA(a); if (!s || n <= 0) return k; { int i; for (i = 0; i < n - 1 && a[i]; i++) s[i] = a[i]; s[i] = 0; } return k < n ? k : n - 1; }
    if ((!s || n <= 0) && nt3x88()) return GetMenuStringA(h, item, a, sizeof a, f);
    return GetMenuStringA(h, item, s, n, f);
}
REXAPI UINT WINAPI rex88_GetMenuState(HMENU h, UINT item, UINT f)
{
    bycmd88(&h, &item, &f);
    return GetMenuState(h, item, f);
}
REXAPI DWORD WINAPI rex88_CheckMenuItem(HMENU h, UINT item, UINT f)
{
    bycmd88(&h, &item, &f);
    return CheckMenuItem(h, item, f);
}
REXAPI BOOL WINAPI rex88_EnableMenuItem(HMENU h, UINT item, UINT f)
{
    bycmd88(&h, &item, &f);
    return EnableMenuItem(h, item, f);
}

/* the same for an item that is taken out: NT 3.x knows an item that opens a
 * submenu by the submenu's handle only (Eclipse: "Item not removed", and it
 * ended; seen on NT 3.1).  What was noted of the item goes with it. */
static BOOL out88(HMENU h, UINT item, UINT f, int del)
{
    BOOL r; RX_MISIG q; q.pos = -1;
    bycmd88(&h, &item, &f);
    if (nt3x88() && h && (f & MF_BYPOSITION)) rexsh_mi_sig(h, (int)item, &q);
    r = del ? DeleteMenu(h, item, f) : RemoveMenu(h, item, f);
    if (r) rexsh_mi_del(h, &q);
    return r;
}
REXAPI BOOL WINAPI rex88_DeleteMenu(HMENU h, UINT item, UINT f) { return out88(h, item, f, 1); }
REXAPI BOOL WINAPI rex88_RemoveMenu(HMENU h, UINT item, UINT f) { return out88(h, item, f, 0); }
REXAPI BOOL WINAPI rex88_SetMenuItemBitmaps(HMENU h, UINT item, UINT f, HBITMAP no, HBITMAP yes)
{
    bycmd88(&h, &item, &f);
    return SetMenuItemBitmaps(h, item, f, no, yes);
}

/* A menu loaded from a resource (shimapi25.c's LoadMenu on NT 3.x): the
 * symbols of its items written as above, and the menu bar's first item with
 * MF_RIGHTJUSTIFY (classic template) and those after it at the right end. */
static void fixtree88(HMENU h, int depth, int right)
{
    int i, n = GetMenuItemCount(h);
    for (i = 0; i < n; i++) {
        WCHAR s[256], b[256]; const WCHAR *t; UINT st = GetMenuState(h, (UINT)i, MF_BYPOSITION); HMENU sub = GetSubMenu(h, i);
        if (sub && depth < 8) fixtree88(sub, depth + 1, -1);
        if (sub) st &= 0xFF;                               /* a popup: the high byte is its item count */
        if (st & (MF_BITMAP | MF_OWNERDRAW | MF_SEPARATOR)) continue;
        if (GetMenuStringW(h, (UINT)i, s, 256, MF_BYPOSITION) <= 0) continue;
        t = text88(s, b, 256, 0);
        if (t) ModifyMenuW(h, (UINT)i, MF_BYPOSITION | MF_STRING | (st & (MF_GRAYED | MF_DISABLED | MF_CHECKED | MF_MENUBARBREAK | MF_MENUBREAK | RX_MFT_RIGHTJUSTIFY)) | (sub ? MF_POPUP : 0) |
                           (right >= 0 && i >= right && !noright88() ? RX_MFT_RIGHTJUSTIFY : 0),
                           sub ? (UINT_PTR)sub : (UINT_PTR)GetMenuItemID(h, i), t);
    }
}
static const BYTE *str88(const BYTE *p) { while (*(const WCHAR *)p) p += 2; return p + 2; }
/* walk one level of a classic template; at the top level, report the first
 * item with MF_RIGHTJUSTIFY (its position in *right) */
static const BYTE *walk88(const BYTE *p, const BYTE *end, int level, int *right)
{
    int pos = 0;
    while (p + 2 <= end) {
        WORD fl = *(const WORD *)p; p += 2;
        if (level == 0 && (fl & RX_MFT_RIGHTJUSTIFY) && *right < 0) *right = pos;
        if (fl & MF_POPUP) { p = str88(p); if (level < 8) p = walk88(p, end, level + 1, right); }
        else { p += 2; p = str88(p); }
        pos++;
        if (fl & MF_END) break;
    }
    return p;
}
void rexsh_menu_fix(HMENU m, const void *tmpl, DWORD size)
{
    int right = -1;
    if (!m || !nt3x88()) return;
    if (tmpl && size >= 8 && *(const WORD *)tmpl == 0)   /* classic template: the first right-justified item */
        walk88((const BYTE *)tmpl + 4 + *(const WORD *)((const BYTE *)tmpl + 2), (const BYTE *)tmpl + size, 0, &right);
    fixtree88(m, 0, right);
    if (right >= 0 && noright88()) {
        WCHAR s[256], b[256]; UINT st = GetMenuState(m, (UINT)right, MF_BYPOSITION); HMENU sub = GetSubMenu(m, right);
        if (sub) st &= 0xFF;
        if (GetMenuStringW(m, (UINT)right, s, 255, MF_BYPOSITION) > 0) {
            const WCHAR *t = text88(s, b, 256, 1);
            if (t) ModifyMenuW(m, (UINT)right, MF_BYPOSITION | MF_STRING | (st & (MF_GRAYED | MF_DISABLED)) | (sub ? MF_POPUP : 0),
                               sub ? (UINT_PTR)sub : (UINT_PTR)GetMenuItemID(m, right), t);
        }
    }
}

int rexsh_menu_override(const char *name)
{
    if (nt40_88()) return !rexl_ncmp(name, "InsertMenuW") || !rexl_ncmp(name, "AppendMenuW") || !rexl_ncmp(name, "ModifyMenuW");
    if (!nt3x88()) return 0;
    return !rexl_ncmp(name, "InsertMenuW") || !rexl_ncmp(name, "InsertMenuA") || !rexl_ncmp(name, "AppendMenuW") ||
           !rexl_ncmp(name, "AppendMenuA") || !rexl_ncmp(name, "ModifyMenuW") || !rexl_ncmp(name, "ModifyMenuA") ||
           !rexl_ncmp(name, "InsertMenuItemW") || !rexl_ncmp(name, "InsertMenuItemA") ||
           !rexl_ncmp(name, "SetMenuItemInfoW") || !rexl_ncmp(name, "SetMenuItemInfoA") ||
           !rexl_ncmp(name, "GetMenuStringW") || !rexl_ncmp(name, "GetMenuStringA") || !rexl_ncmp(name, "GetMenuState") ||
           !rexl_ncmp(name, "CheckMenuItem") || !rexl_ncmp(name, "EnableMenuItem") ||
           !rexl_ncmp(name, "SetMenu") ||                                                                 /* shimapi154.c */
           !rexl_ncmp(name, "TrackPopupMenu") || !rexl_ncmp(name, "TrackPopupMenuEx");       /* shimapi150.c */
}
