/*
 * shimapi453.c - REXSHIM batch 453: pop-up menus of its own for Windows NT 3.1
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * NT 3.1 follows the pointer in a pop-up menu only while a button is held down, for its programs open a menu when a button goes
 * down and take the item where it is let go.  Every program since Windows 95 opens its menu when the button has gone up.  Such a
 * menu is up on NT 3.1 and takes keys and clicks, but no item lights up under the pointer and no submenu opens by itself
 * (measured with src/test/ctxed.c, with and without RetroExtender).
 *
 * So TrackPopupMenu (shimapi150.c) shows the menu here: windows of its own in the looks of NT 3.1's, with the pointer, the
 * buttons, the keys, submenus, columns where the screen is not high enough, owner-drawn items and the messages the owner knows
 * (WM_INITMENU, WM_INITMENUPOPUP, WM_MENUSELECT, WM_MENUCHAR, WM_MEASUREITEM, WM_DRAWITEM, WM_ENTERIDLE, WM_COMMAND).  A menu
 * with a picture for an item (MF_BITMAP), which the system does not give back, stays with the system.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

int WINAPI rex_DrawTextW(HDC dc, LPCWSTR s, int n, LPRECT rc, UINT f);                                   /* shimapi22.c */
int rexsh_mi_get(HMENU m, int pos, UINT *rid, ULONG_PTR *data, int *own, WCHAR *text, int cap);      /* shimapi154.c */
#define MAXIT 512
#define DEEP 8
typedef struct { RECT r; UINT id, st; HMENU sub; ULONG_PTR data; BYTE own, sep; WCHAR *text; } ITEM;
typedef struct { HMENU m; HWND w; ITEM *it; int n, sel, cx, cy; } POP;
typedef struct { POP p[DEEP]; int depth, end, chosen, uni, quiet, idle, vert, waiting; UINT pick; HWND owner; DWORD since; POINT start; int moved; HFONT font; int ih, ck, ar; } TR;
static TR *g_tr;                                                       /* one menu at a time in a process, as Windows has it */
static const char CLS[] = "RexPopupMenu";

static LRESULT tell(TR *t, UINT m, WPARAM w, LPARAM l) { return t->owner ? (t->uni ? SendMessageW(t->owner, m, w, l) : SendMessageA(t->owner, m, w, l)) : 0; }
static void item_free(POP *p) { int i; for (i = 0; i < p->n; i++) if (p->it[i].text) HeapFree(GetProcessHeap(), 0, p->it[i].text); if (p->it) HeapFree(GetProcessHeap(), 0, p->it); p->it = NULL; p->n = 0; }

/* the items of a menu; 0: one of them only the system can draw */
static int read_items(HMENU m, POP *p, int strict)
{
    int n = GetMenuItemCount(m), i; WCHAR b[512];
    memset(p, 0, sizeof *p); p->m = m; p->sel = -1;
    if (n < 0) return 0;
    if (n > MAXIT) n = MAXIT;
    p->it = (ITEM *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (SIZE_T)(n + 1) * sizeof(ITEM)); if (!p->it) return 0;
    for (i = 0; i < n; i++) {
        ITEM *q = &p->it[i]; UINT st = GetMenuState(m, (UINT)i, MF_BYPOSITION); int own = 0, k;
        q->sub = GetSubMenu(m, i); if (q->sub) st &= 0xFF;                /* (the high byte counts the submenu's items) */
        q->id = q->sub ? (UINT)(UINT_PTR)q->sub : GetMenuItemID(m, i); q->st = st; q->sep = (st & MF_SEPARATOR) != 0; p->n = i + 1;
        if (!rexsh_mi_get(m, i, &q->id, &q->data, &own, NULL, 0) && (st & MF_OWNERDRAW) && strict) return 0;
        q->own = (BYTE)(own != 0);
        if (!q->own && !q->sep && ((st & MF_OWNERDRAW) || (!q->sub && (st & MF_BITMAP))) && strict) return 0;
        if (q->sep || q->own) continue;
        b[0] = 0; k = GetMenuStringW(m, (UINT)i, b, 511, MF_BYPOSITION); if (k < 0) k = 0; b[k] = 0;
        if ((q->text = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)(k + 1) * 2)) == NULL) return 0;
        lstrcpyW(q->text, b);
    }
    return 1;
}
static int all_ok(HMENU m, int deep)
{
    POP p; int i, ok = read_items(m, &p, 1);
    for (i = 0; ok && i < p.n && deep < DEEP; i++) if (p.it[i].sub) ok = all_ok(p.it[i].sub, deep + 1);
    item_free(&p);
    return ok;
}

/* the places of the items; columns where the screen ends or the item asks for one */
static void layout(TR *t, POP *p)
{
    HDC dc = GetDC(NULL); HGDIOBJ o = SelectObject(dc, t->font); int i, k, x = 1, y = 1, first = 0, w = 0, tab = 0, high = 0, limit = GetSystemMetrics(SM_CYSCREEN) - 4;
    for (i = 0; i <= p->n; i++) {
        ITEM *q = &p->it[i]; int h = 0, brk = i == p->n, iw = 0, it = 0;
        if (!brk) {
            if (q->own) {
                MEASUREITEMSTRUCT ms; memset(&ms, 0, sizeof ms); ms.CtlType = ODT_MENU; ms.itemID = q->id; ms.itemData = q->data; ms.itemHeight = (UINT)(q->sep ? t->ih / 2 : t->ih);
                tell(t, WM_MEASUREITEM, 0, (LPARAM)&ms); h = (int)ms.itemHeight; iw = (int)ms.itemWidth + t->ck;
            } else if (q->sep) h = t->ih / 2;
            else {
                RECT r; const WCHAR *b = q->text; h = t->ih;
                while (*b && *b != '\t') b++;
                SetRect(&r, 0, 0, 0, 0); if (b > q->text) rex_DrawTextW(dc, q->text, (int)(b - q->text), &r, DT_CALCRECT | DT_SINGLELINE); iw = t->ck + r.right + t->ar;
                if (*b) { SetRect(&r, 0, 0, 0, 0); if (b[1]) rex_DrawTextW(dc, b + 1, -1, &r, DT_CALCRECT | DT_SINGLELINE); it = r.right + 12; }
            }
            brk = i > first && (y + h + 1 > limit || (q->st & (MF_MENUBREAK | MF_MENUBARBREAK)));
        }
        if (brk) {                                                       /* a column is done */
            for (k = first; k < i; k++) { p->it[k].r.left = x; p->it[k].r.right = x + w + tab; }
            if (y > high) high = y;
            x += w + tab; w = tab = 0; y = 1; first = i;
            if (i == p->n) break;
        }
        q->r.top = y; y += h; q->r.bottom = y;
        if (iw > w) w = iw;
        if (it > tab) tab = it;
    }
    SelectObject(dc, o); ReleaseDC(NULL, dc);
    p->cx = x + 2; p->cy = high + 2;                                    /* (a line more on the right and below: the shadow of NT 3.1's menus) */
}

static void draw_item(TR *t, POP *p, HDC dc, int i)
{
    ITEM *q = &p->it[i]; int sel = i == p->sel && !q->sep, gray = (q->st & (MF_GRAYED | MF_DISABLED)) != 0; HBRUSH b; RECT r = q->r; HGDIOBJ o; const WCHAR *e;
    if (q->own) {
        DRAWITEMSTRUCT d; int s = SaveDC(dc); memset(&d, 0, sizeof d);
        b = CreateSolidBrush(GetSysColor(COLOR_MENU)); FillRect(dc, &r, b); DeleteObject(b);
        d.CtlType = ODT_MENU; d.itemID = q->id; d.itemAction = ODA_DRAWENTIRE; d.itemState = (sel ? ODS_SELECTED : 0) | ((q->st & MF_GRAYED) ? ODS_GRAYED : 0) | ((q->st & MF_DISABLED) ? ODS_DISABLED : 0) | ((q->st & MF_CHECKED) ? ODS_CHECKED : 0);
        d.hwndItem = (HWND)p->m; d.hDC = dc; d.rcItem = r; d.itemData = q->data;
        SelectObject(dc, t->font); tell(t, WM_DRAWITEM, 0, (LPARAM)&d); if (s) RestoreDC(dc, s);
        return;
    }
    b = CreateSolidBrush(GetSysColor(sel ? COLOR_HIGHLIGHT : COLOR_MENU)); FillRect(dc, &r, b); DeleteObject(b);
    if (q->sep) { b = CreateSolidBrush(GetSysColor(COLOR_WINDOWFRAME)); r.top = (r.top + r.bottom) / 2; r.bottom = r.top + 1; FillRect(dc, &r, b); DeleteObject(b); return; }
    SetBkMode(dc, TRANSPARENT); SetTextColor(dc, GetSysColor(gray ? COLOR_GRAYTEXT : sel ? COLOR_HIGHLIGHTTEXT : COLOR_MENUTEXT)); SetBkColor(dc, GetSysColor(sel ? COLOR_HIGHLIGHT : COLOR_MENU));
    o = SelectObject(dc, t->font);
    for (e = q->text; *e && *e != '\t'; e++) ;
    r.left += t->ck; r.right -= t->ar - 4; if (e > q->text) rex_DrawTextW(dc, q->text, (int)(e - q->text), &r, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    if (*e && e[1]) rex_DrawTextW(dc, e + 1, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
    SelectObject(dc, o);
    if ((q->st & MF_CHECKED) || q->sub) {                                /* the system's check mark and arrow */
        HBITMAP h = LoadBitmapA(NULL, MAKEINTRESOURCEA((q->st & MF_CHECKED) ? 32760 : 32739 /* OBM_MNARROW */)); HDC c = CreateCompatibleDC(dc); BITMAP bi;
        if (h && c && GetObjectA(h, sizeof bi, &bi)) {
            int y = (q->r.top + q->r.bottom - bi.bmHeight) / 2; o = SelectObject(c, h);
            if (q->st & MF_CHECKED) BitBlt(dc, q->r.left + (t->ck - bi.bmWidth) / 2, y, bi.bmWidth, bi.bmHeight, c, 0, 0, SRCCOPY);
            if ((q->st & MF_CHECKED) && q->sub) { HBITMAP a = LoadBitmapA(NULL, MAKEINTRESOURCEA(32739)); if (a) { SelectObject(c, a); GetObjectA(a, sizeof bi, &bi); DeleteObject(h); h = a; y = (q->r.top + q->r.bottom - bi.bmHeight) / 2; } }
            if (q->sub) BitBlt(dc, q->r.right - bi.bmWidth - 1, y, bi.bmWidth, bi.bmHeight, c, 0, 0, SRCCOPY);
            SelectObject(c, o);
        }
        if (c) DeleteDC(c);
        if (h) DeleteObject(h);
    }
}
static void paint(TR *t, POP *p, HDC to, int only)                       /* through a bitmap: nothing flickers */
{
    RECT r; HDC dc = CreateCompatibleDC(to); HBITMAP bm = CreateCompatibleBitmap(to, p->cx, p->cy); HGDIOBJ o; HBRUSH b; int i;
    if (!dc || !bm) { if (dc) DeleteDC(dc); if (bm) DeleteObject(bm); return; }
    o = SelectObject(dc, bm); SetRect(&r, 0, 0, p->cx, p->cy);
    b = CreateSolidBrush(GetSysColor(COLOR_MENU)); FillRect(dc, &r, b); DeleteObject(b); b = CreateSolidBrush(GetSysColor(COLOR_WINDOWFRAME)); FrameRect(dc, &r, b); InflateRect(&r, -1, -1); r.left = r.right - 1; FillRect(dc, &r, b); r.left = 1; r.top = r.bottom - 1; FillRect(dc, &r, b); SetRect(&r, 0, 0, p->cx, p->cy); DeleteObject(b);
    for (i = 0; i < p->n; i++) if (only < 0 || i == only) draw_item(t, p, dc, i);
    if (only >= 0) r = p->it[only].r;
    BitBlt(to, r.left, r.top, r.right - r.left, r.bottom - r.top, dc, r.left, r.top, SRCCOPY); GdiFlush();
    SelectObject(dc, o); DeleteObject(bm); DeleteDC(dc);
}
static POP *of(TR *t, HWND w) { int i; for (i = 0; t && i < t->depth; i++) if (t->p[i].w == w) return &t->p[i]; return NULL; }
static LRESULT CALLBACK proc453(HWND h, UINT m, WPARAM w, LPARAM l)
{
    TR *t = g_tr; POP *p = of(t, h);
    if (m == WM_PAINT && p) { PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); if (dc) paint(t, p, dc, -1); EndPaint(h, &ps); return 0; }
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_MOUSEACTIVATE) return 3;                                 /* MA_NOACTIVATE */
    if (m == WM_CANCELMODE && t) { t->end = 1; return 0; }
    return DefWindowProcA(h, m, w, l);
}

static UINT flags_of(const ITEM *q) { return (q->st & (MF_CHECKED | MF_GRAYED | MF_DISABLED | MF_SEPARATOR)) | (q->sub ? MF_POPUP : 0) | (q->own ? MF_OWNERDRAW : 0); }
static void select_item(TR *t, int d, int i)
{
    POP *p = &t->p[d]; int was = p->sel; HDC dc;
    if (i == was) return;
    p->sel = i;
    if ((dc = GetDC(p->w)) != NULL) { if (was >= 0) paint(t, p, dc, was); if (i >= 0) paint(t, p, dc, i); ReleaseDC(p->w, dc); }
    t->idle = 0;
    if (t->quiet) return;
    if (i >= 0) tell(t, WM_MENUSELECT, MAKEWPARAM(p->it[i].sub ? i : (int)p->it[i].id, flags_of(&p->it[i])), (LPARAM)p->m);
    else if (d > 0) { POP *o = &t->p[d - 1]; tell(t, WM_MENUSELECT, MAKEWPARAM(o->sel, o->sel >= 0 ? flags_of(&o->it[o->sel]) : 0), (LPARAM)o->m); }
}
static void close_to(TR *t, int depth) { while (t->depth > depth) { POP *p = &t->p[--t->depth]; HWND w = p->w; p->w = NULL; if (w) DestroyWindow(w); item_free(p); } }
/* opens a menu at a place; from: the rectangle on the screen it must leave free */
static int open_menu(TR *t, HMENU m, int pos, int x, int y, UINT f, const RECT *from)
{
    POP *p; int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    if (t->depth >= DEEP) return 0;
    if (!t->quiet || pos >= 0) tell(t, WM_INITMENUPOPUP, (WPARAM)m, MAKELONG(pos < 0 ? 0 : pos, 0));
    if (t->end || !IsMenu(m)) return 0;
    p = &t->p[t->depth];
    if (!read_items(m, p, 0) || !p->n) { item_free(p); return 0; }
    layout(t, p);
    if (pos >= 0) {                                                      /* a submenu: beside its item */
        if (x + p->cx > sw) x = from->left - p->cx + 3;
        if (y + p->cy > sh) y = sh - p->cy;
    } else {
        if (f & TPM_CENTERALIGN) x -= p->cx / 2; else if (f & TPM_RIGHTALIGN) x -= p->cx;
        if (f & 0x20 /* TPM_BOTTOMALIGN */) y -= p->cy; else if (f & 0x10 /* TPM_VCENTERALIGN */) y -= p->cy / 2;
        if (from && x < from->right && x + p->cx > from->left && y < from->bottom && y + p->cy > from->top) {
            if (f & 0x40 /* TPM_VERTICAL */) y = from->bottom + p->cy <= sh && !(f & 0x20) ? from->bottom : from->top - p->cy;
            else x = from->right + p->cx <= sw && !(f & TPM_RIGHTALIGN) ? from->right : from->left - p->cx;
        } else if (y + p->cy > sh && y - p->cy >= 0 && !(f & 0x30)) y -= p->cy;             /* above the place, as Windows 95 does */
        if (x + p->cx > sw) x = sw - p->cx;
        if (y + p->cy > sh) y = sh - p->cy;
    }
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    t->depth++;
    p->w = CreateWindowExA(WS_EX_TOPMOST | WS_EX_NOPARENTNOTIFY, CLS, "", WS_POPUP, x, y, p->cx, p->cy, NULL, NULL, GetModuleHandleA(NULL), NULL);
    if (!p->w) { t->depth--; item_free(p); return 0; }
    SetWindowPos(p->w, HWND_TOPMOST, x, y, p->cx, p->cy, SWP_NOACTIVATE | SWP_SHOWWINDOW); UpdateWindow(p->w);
    if (t->depth == 1) SetCapture(p->w);
    t->idle = 0;
    return 1;
}
static int next_item(POP *p, int i, int by) { int k; for (k = 0; k < p->n; k++) { i += by; if (i < 0) i = p->n - 1; if (i >= p->n) i = 0; if (!p->it[i].sep) return i; } return -1; }
/* the submenu of the item chosen in the last menu */
static int open_sub(TR *t, int first)
{
    int d = t->depth - 1; POP *p = &t->p[d]; ITEM *q; RECT w, r;
    if (p->sel < 0 || !(q = &p->it[p->sel])->sub || (q->st & (MF_GRAYED | MF_DISABLED))) return 0;
    GetWindowRect(p->w, &w); r = q->r; OffsetRect(&r, w.left, w.top);
    if (!open_menu(t, q->sub, p->sel, r.right - 2, r.top - 1, 0, &r)) return 0;
    if (first) select_item(t, t->depth - 1, next_item(&t->p[t->depth - 1], -1, 1));
    return 1;
}
static void choose(TR *t)
{
    POP *p = &t->p[t->depth - 1]; ITEM *q;
    if (p->sel < 0) return;
    q = &p->it[p->sel];
    if (q->sep || (q->st & (MF_GRAYED | MF_DISABLED))) return;
    if (q->sub) { open_sub(t, 1); return; }
    t->pick = q->id; t->chosen = 1; t->end = 1;
}
static int at_point(TR *t, POINT pt, int *item)                           /* the menu under the pointer, -1: none */
{
    int d, i; RECT w;
    *item = -1;
    for (d = t->depth - 1; d >= 0; d--) {
        POP *p = &t->p[d];
        GetWindowRect(p->w, &w); if (!PtInRect(&w, pt)) continue;
        pt.x -= w.left; pt.y -= w.top;
        for (i = 0; i < p->n; i++) if (PtInRect(&p->it[i].r, pt)) { *item = p->it[i].sep ? -1 : i; break; }
        return d;
    }
    return -1;
}
static void hover(TR *t, POINT pt)
{
    int i, d = at_point(t, pt, &i);
    if (d < 0) { if (!t->p[t->depth - 1].it[0].text || t->p[t->depth - 1].sel < 0 || !t->p[t->depth - 1].it[t->p[t->depth - 1].sel].sub) select_item(t, t->depth - 1, -1); return; }
    if (t->p[d].sel != i) {
        if (d < t->depth - 1) { if (i < 0) return; close_to(t, d + 1); }
        select_item(t, d, i); t->since = GetTickCount(); t->waiting = i >= 0 && t->p[d].it[i].sub != NULL;
    } else if (d < t->depth - 1 && t->p[d + 1].sel >= 0) select_item(t, d + 1, -1);
}
static void letter(TR *t, WCHAR c)
{
    POP *p = &t->p[t->depth - 1]; int i, k, hit = -1, n = 0; WCHAR u[2]; LRESULT r;
    u[0] = c; u[1] = 0; CharUpperW(u);
    for (k = 1; k <= p->n; k++) {
        const WCHAR *s; WCHAR b[2]; i = (p->sel + k + p->n) % p->n; b[0] = b[1] = 0;
        if (!p->it[i].text) continue;
        for (s = p->it[i].text; *s && *s != '\t'; s++) if (*s == '&') { if (s[1] == '&') { s++; continue; } b[0] = s[1]; break; }
        if (!b[0]) continue;
        CharUpperW(b); if (b[0] == u[0]) { if (hit < 0) hit = i; n++; }
    }
    if (hit < 0) for (k = 1; k <= p->n; k++) { WCHAR b[2]; i = (p->sel + k + p->n) % p->n; if (!p->it[i].text || wcschr(p->it[i].text, '&')) continue; b[0] = p->it[i].text[0]; b[1] = 0; CharUpperW(b); if (b[0] == u[0]) { if (hit < 0) hit = i; n++; } }
    if (hit >= 0) { select_item(t, t->depth - 1, hit); if (n == 1) choose(t); return; }
    r = tell(t, WM_MENUCHAR, MAKEWPARAM(c, MF_POPUP), (LPARAM)p->m);
    if (HIWORD(r) == 1) t->end = 1;
    else if ((HIWORD(r) == 2 || HIWORD(r) == 3) && (int)LOWORD(r) < p->n) { select_item(t, t->depth - 1, (int)LOWORD(r)); if (HIWORD(r) == 2) choose(t); }
    else MessageBeep(0);
}
static void key(TR *t, WPARAM v)
{
    int d = t->depth - 1; POP *p = &t->p[d];
    switch (v) {
    case VK_DOWN: select_item(t, d, next_item(p, p->sel, 1)); break;
    case VK_UP: select_item(t, d, next_item(p, p->sel < 0 ? 0 : p->sel, -1)); break;
    case VK_HOME: select_item(t, d, next_item(p, -1, 1)); break;
    case VK_END: select_item(t, d, next_item(p, 0, -1)); break;
    case VK_RIGHT: open_sub(t, 1); break;
    case VK_LEFT: if (d > 0) close_to(t, d); break;
    case VK_ESCAPE: if (d > 0) close_to(t, d); else t->end = 1; break;
    case VK_RETURN: choose(t); break;
    case VK_MENU: case VK_F10: t->end = 1; break;
    }
    t->waiting = 0;
}
void rexsh_popup_end(void) { if (g_tr) g_tr->end = 1; }                   /* EndMenu (shimapi142.c) */
int rexsh_popup_on(void) { return g_tr != NULL; }

/* 1: shown here, *r is what TrackPopupMenu answers; 0: the system may do it */
int rexsh_popup(HMENU m, UINT f, int x, int y, HWND w, const RECT *keep, BOOL *r)
{
    static int reg; TR *t; MSG q; int held, i; HGDIOBJ o; HDC dc; TEXTMETRICA tm; BITMAP bi; HBITMAP h; DWORD v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 || HIBYTE(LOWORD(v)) >= 50 || !IsMenu(m) || !w || !IsWindow(w)) return 0;
    *r = FALSE;
    if (g_tr) return 1;
    if (!reg) { WNDCLASSA c; memset(&c, 0, sizeof c); c.style = CS_SAVEBITS; c.lpfnWndProc = proc453; c.hInstance = GetModuleHandleA(NULL); c.hCursor = LoadCursorA(NULL, (LPCSTR)IDC_ARROW); c.lpszClassName = CLS; if (!RegisterClassA(&c)) return 0; reg = 1; }
    if (!all_ok(m, 0) || !(t = (TR *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *t))) return 0;
    t->owner = w; t->uni = IsWindowUnicode(w); t->quiet = (f & 0x80 /* TPM_NONOTIFY */) != 0; t->font = (HFONT)GetStockObject(SYSTEM_FONT);
    dc = GetDC(NULL); o = SelectObject(dc, t->font); GetTextMetricsA(dc, &tm); SelectObject(dc, o); ReleaseDC(NULL, dc);
    t->ih = tm.tmHeight + 2; t->ck = t->ar = 16;
    if ((h = LoadBitmapA(NULL, MAKEINTRESOURCEA(32760 /* OBM_CHECK */))) != NULL) { if (GetObjectA(h, sizeof bi, &bi)) t->ck = bi.bmWidth + 1; DeleteObject(h); }
    if ((h = LoadBitmapA(NULL, MAKEINTRESOURCEA(32739 /* OBM_MNARROW */))) != NULL) { if (GetObjectA(h, sizeof bi, &bi)) t->ar = bi.bmWidth + 4; DeleteObject(h); }
    held = GetAsyncKeyState(VK_LBUTTON) < 0 || GetAsyncKeyState(VK_RBUTTON) < 0; GetCursorPos(&t->start);
    g_tr = t;
    if (!t->quiet) { tell(t, 0x0211 /* WM_ENTERMENULOOP */, TRUE, 0); tell(t, WM_INITMENU, (WPARAM)m, 0); }
    if (open_menu(t, m, -1, x, y, f, keep)) {
        while (!t->end && IsWindow(w)) {
            HWND top = t->p[0].w;
            if (!(t->uni ? PeekMessageW(&q, NULL, 0, 0, PM_NOREMOVE) : PeekMessageA(&q, NULL, 0, 0, PM_NOREMOVE))) {
                if (GetCapture() != top) break;                          /* another window has the pointer now */
                if (t->waiting && GetTickCount() - t->since >= 250) { t->waiting = 0; open_sub(t, 0); continue; }
                if (!t->idle && !t->quiet) { t->idle = 1; tell(t, WM_ENTERIDLE, 2 /* MSGF_MENU */, (LPARAM)t->p[t->depth - 1].w); continue; }
                if (t->waiting) MsgWaitForMultipleObjects(0, NULL, FALSE, 50, QS_ALLINPUT); else WaitMessage();
                continue;
            }
            if (q.message == WM_QUIT) break;                             /* (stays in the queue) */
            if ((q.message == WM_LBUTTONDOWN || q.message == WM_RBUTTONDOWN || q.message == WM_NCLBUTTONDOWN || q.message == WM_NCRBUTTONDOWN) && at_point(t, q.pt, &i) < 0) break;      /* beside it: the click is for what lies there */
            if (!(t->uni ? PeekMessageW(&q, NULL, q.message, q.message, PM_REMOVE) : PeekMessageA(&q, NULL, q.message, q.message, PM_REMOVE))) continue;
            if (CallMsgFilterA(&q, 2 /* MSGF_MENU */)) continue;
            switch (q.message) {
            case WM_MOUSEMOVE: case WM_NCMOUSEMOVE:
                if (q.pt.x == t->start.x && q.pt.y == t->start.y) break;
                t->start = q.pt; t->moved = 1; hover(t, q.pt); break;
            case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_LBUTTONDBLCLK: case WM_RBUTTONDBLCLK: case WM_NCLBUTTONDOWN: case WM_NCRBUTTONDOWN:
                held = 1; t->moved = 1; hover(t, q.pt); if (t->waiting) { t->waiting = 0; open_sub(t, 0); } break;
            case WM_LBUTTONUP: case WM_RBUTTONUP: case WM_NCLBUTTONUP: case WM_NCRBUTTONUP:
                if (held && t->moved) { int d = at_point(t, q.pt, &i); if (d == t->depth - 1 && i >= 0) { select_item(t, d, i); if (!t->p[d].it[i].sub) choose(t); } }
                held = 0; break;
            case WM_KEYDOWN: case WM_SYSKEYDOWN:
                if (q.wParam == VK_DOWN || q.wParam == VK_UP || q.wParam == VK_LEFT || q.wParam == VK_RIGHT || q.wParam == VK_HOME || q.wParam == VK_END || q.wParam == VK_RETURN || q.wParam == VK_ESCAPE || q.wParam == VK_MENU || q.wParam == VK_F10) key(t, q.wParam);
                else TranslateMessage(&q);
                break;
            case WM_CHAR: case WM_SYSCHAR:
                { WCHAR c = (WCHAR)q.wParam; if (!t->uni) { char a = (char)q.wParam; MultiByteToWideChar(CP_ACP, 0, &a, 1, &c, 1); } if (c >= ' ') letter(t, c); }
                break;
            case WM_KEYUP: case WM_SYSKEYUP: break;
            default: if (t->uni) DispatchMessageW(&q); else DispatchMessageA(&q);
            }
        }
        if (GetCapture() == t->p[0].w) ReleaseCapture();
    }
    close_to(t, 0); g_tr = NULL;
    if (IsWindow(w) && !t->quiet) { tell(t, WM_MENUSELECT, MAKEWPARAM(0, 0xFFFF), 0); tell(t, 0x0212 /* WM_EXITMENULOOP */, TRUE, 0); }
    if (f & 0x100 /* TPM_RETURNCMD */) *r = t->chosen ? (BOOL)t->pick : 0;
    else { *r = TRUE; if (t->chosen && !t->quiet) { if (t->uni) PostMessageW(w, WM_COMMAND, LOWORD(t->pick), 0); else PostMessageA(w, WM_COMMAND, LOWORD(t->pick), 0); } }
    HeapFree(GetProcessHeap(), 0, t);
    return 1;
}
