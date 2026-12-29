/*
 * shimapi150.c - RetroExtender shim, batch 150: pop-up menus on Windows NT 3.x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * TrackPopupMenu(Ex) of NT 3.x against what programs since Windows 95 expect:
 *
 *   TPM_RETURNCMD, TPM_NONOTIFY  the chosen command is the result; NT 3.x posts
 *       WM_COMMAND to the owner whatever the flags say.  The message is taken
 *       back from the queue.
 *   TPM_BOTTOMALIGN, TPM_VCENTERALIGN and the rectangle to keep free
 *       (TPMPARAMS) are not known: the place is worked out here from the
 *       menu's height.
 *   A menu higher than the screen (measured on NT 3.1: Rufus's 38 languages)
 *       goes on below the screen's edge where nobody reaches it; Windows 95
 *       and NT 4.0 break it into columns: the items that begin one get
 *       MF_MENUBREAK while the menu is up.
 *   Text with characters the menu font (System: the ANSI code page) lacks was
 *       a row of bars.  Such an item becomes owner-drawn while the menu is up:
 *       the owner window is subclassed for that time, WM_MEASUREITEM and
 *       WM_DRAWITEM of these items are answered here with REXSHIM's DrawText,
 *       which takes such characters from another font (shimapi148.c).
 * Afterwards every item is what it was.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI
int WINAPI rex_DrawTextW(HDC dc, LPCWSTR s, int n, LPRECT rc, UINT f);          /* shimapi22.c */
int rexsh_fb_needed(HDC dc, const WCHAR *s, int n);                            /* shimapi148.c */
HBITMAP rexsh_compat_bitmap(HDC dc, int w, int h);                             /* shimapi17.c */

#define MAGIC150 0x4D585231UL
typedef struct { DWORD magic; UINT st; WCHAR text[1]; } IT150;
typedef struct { HMENU m; int pos; UINT st; UINT_PTR id; WCHAR *text; IT150 *it; } REC150;
typedef struct { REC150 *r; int n, cap; HDC dc; int limit; } SET150;

int rexsh_od_item(WNDPROC old, int uni, HWND h, UINT m, WPARAM w, LPARAM l, LRESULT *r);     /* shimapi154.c */
int rexsh_mi_get(HMENU m, int pos, UINT *rid, ULONG_PTR *data, int *own, WCHAR *text, int cap);
static int nt3_150(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3; }
#define KEEP150 (MF_GRAYED | MF_DISABLED | MF_CHECKED | MF_MENUBREAK | MF_MENUBARBREAK)

static void put150(HMENU m, int pos, UINT st, UINT_PTR id, const void *what, int popup)
{
    /* ModifyMenu destroys the submenu of the item it replaces, RemoveMenu does not */
    if (popup) { RemoveMenu(m, (UINT)pos, MF_BYPOSITION); InsertMenuW(m, (UINT)pos, MF_BYPOSITION | st | MF_POPUP, id, (LPCWSTR)what); }
    else ModifyMenuW(m, (UINT)pos, MF_BYPOSITION | st, id, (LPCWSTR)what);
}
static void walk150(HMENU m, SET150 *s, int deep)
{
    int n = GetMenuItemCount(m), i, h = 0, cy = GetSystemMetrics(SM_CYMENU); WCHAR t[512];
    if (n <= 0 || deep > 8) return;
    for (i = 0; i < n; i++) {
        HMENU sub = GetSubMenu(m, i); UINT st = GetMenuState(m, (UINT)i, MF_BYPOSITION), brk = 0; int len, own = 0; REC150 *r; UINT_PTR id;
        if (st == 0xFFFFFFFFUL) continue;
        if (sub) { int od = 0; walk150(sub, s, deep + 1); st &= 0xFF; if (rexsh_mi_get(m, i, NULL, NULL, &od, NULL, 0) && od) st |= MF_OWNERDRAW; }   /* (the high byte counts the submenu's items) */
        if ((st & MF_SEPARATOR) || (!sub && (st & MF_BITMAP)) || (st & MF_OWNERDRAW)) { h += (st & MF_SEPARATOR) ? cy / 2 : cy; continue; }
        t[0] = 0; len = GetMenuStringW(m, (UINT)i, t, 511, MF_BYPOSITION);
        if (len > 0) own = rexsh_fb_needed(s->dc, t, len);
        if (h && h + cy > s->limit) { brk = MF_MENUBREAK; h = 0; }
        h += cy;
        if (!own && !brk) continue;
        if (s->n == s->cap) {
            REC150 *q = (REC150 *)(s->r ? HeapReAlloc(GetProcessHeap(), 0, s->r, (SIZE_T)(s->cap + 64) * sizeof *q) : HeapAlloc(GetProcessHeap(), 0, 64 * sizeof *q));
            if (!q) return;
            s->r = q; s->cap += 64;
        }
        r = &s->r[s->n];
        id = sub ? (UINT_PTR)sub : GetMenuItemID(m, i);
        r->m = m; r->pos = i; r->st = st & KEEP150; r->id = id; r->it = NULL;
        r->text = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)(len + 1) * sizeof(WCHAR));
        if (!r->text) return;
        memcpy(r->text, t, (SIZE_T)len * sizeof(WCHAR)); r->text[len] = 0;
        if (own && (r->it = (IT150 *)HeapAlloc(GetProcessHeap(), 0, sizeof(IT150) + (SIZE_T)len * sizeof(WCHAR))) != NULL) {
            r->it->magic = MAGIC150; r->it->st = r->st; lstrcpyW(r->it->text, r->text);
        }
        s->n++;
        put150(m, i, r->st | brk | (r->it ? MF_OWNERDRAW : MF_STRING), id, r->it ? (const void *)r->it : (const void *)r->text, sub != NULL);
    }
}
static void back150(SET150 *s)
{
    int k;
    for (k = 0; k < s->n; k++) {
        REC150 *r = &s->r[k]; UINT st = IsMenu(r->m) ? GetMenuState(r->m, (UINT)r->pos, MF_BYPOSITION) : 0xFFFFFFFFUL;
        if (st != 0xFFFFFFFFUL) put150(r->m, r->pos, (st & KEEP150 & ~(UINT)(MF_MENUBREAK | MF_MENUBARBREAK)) | (r->st & (MF_MENUBREAK | MF_MENUBARBREAK)) | MF_STRING, r->id, r->text, GetSubMenu(r->m, r->pos) != NULL);
        HeapFree(GetProcessHeap(), 0, r->text);
        if (r->it) HeapFree(GetProcessHeap(), 0, r->it);
    }
    if (s->r) HeapFree(GetProcessHeap(), 0, s->r);
}

/* The same for a menu that opens from a menu bar, once the program has filled
 * it (WM_INITMENUPOPUP, shimapi154.c): one higher than the screen runs off its
 * lower edge on NT 3.x and the last items cannot be reached (IrfanView's
 * File, Edit and Image menus at 640 x 480).  *set keeps what is to be put
 * back when the menus are closed, or when the same menu is filled again. */
void rexsh_menu_unfit(void **set, HMENU m)
{
    SET150 *s = (SET150 *)*set; int i, k = 0;
    if (!s) return;
    if (!m) { back150(s); HeapFree(GetProcessHeap(), 0, s); *set = NULL; return; }
    for (i = 0; i < s->n; i++) {
        SET150 one;
        if (s->r[i].m != m) { s->r[k++] = s->r[i]; continue; }
        memset(&one, 0, sizeof one);
        one.r = (REC150 *)HeapAlloc(GetProcessHeap(), 0, sizeof(REC150)); one.n = 1;
        if (one.r) { one.r[0] = s->r[i]; back150(&one); }
    }
    s->n = k;
}
void rexsh_menu_fit(void **set, HMENU m)
{
    SET150 *s = (SET150 *)*set; HGDIOBJ o;
    if (!nt3_150() || !m) return;
    if (!s) { s = (SET150 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *s); if (!s) return; *set = s; }
    s->limit = GetSystemMetrics(SM_CYSCREEN) - 4; s->dc = CreateCompatibleDC(NULL);
    o = SelectObject(s->dc, GetStockObject(SYSTEM_FONT));
    walk150(m, s, 8);                                     /* (not into its submenus: they come with a message of their own) */
    SelectObject(s->dc, o); DeleteDC(s->dc); s->dc = NULL;
}
int rexsh_menu_ours(HWND h, UINT m, LPARAM l);

/* ---- the owner window while such a menu is up ---- */
static WNDPROC g_old150; static HWND g_own150; static int g_uni150;
static int ours150(ULONG_PTR d) { return d > 0xFFFF && !IsBadReadPtr((const void *)d, sizeof(IT150)) && ((const IT150 *)d)->magic == MAGIC150; }
/* 1 = the message was for one of the items above, and is done */
int rexsh_menu_ours(HWND h, UINT m, LPARAM l)
{
    (void)h;
    if (m == WM_MEASUREITEM && l) {
        MEASUREITEMSTRUCT *q = (MEASUREITEMSTRUCT *)l;
        if (q->CtlType == ODT_MENU && ours150(q->itemData)) {
            HDC dc = GetDC(NULL); HGDIOBJ o = SelectObject(dc, GetStockObject(SYSTEM_FONT)); RECT r; const WCHAR *t = ((IT150 *)q->itemData)->text, *b; int tab = 0;
            for (b = t; *b && *b != '\t'; b++) ;
            SetRect(&r, 0, 0, 0, 0); rex_DrawTextW(dc, t, (int)(b - t), &r, DT_CALCRECT | DT_SINGLELINE);
            if (*b) { RECT k; SetRect(&k, 0, 0, 0, 0); rex_DrawTextW(dc, b + 1, -1, &k, DT_CALCRECT | DT_SINGLELINE); tab = k.right + 16; }
            q->itemWidth = (UINT)(r.right + tab + 8); q->itemHeight = (UINT)GetSystemMetrics(SM_CYMENU);
            SelectObject(dc, o); ReleaseDC(NULL, dc);
            return TRUE;
        }
    }
    if (m == WM_DRAWITEM && l) {
        DRAWITEMSTRUCT *d = (DRAWITEMSTRUCT *)l;
        if (d->CtlType == ODT_MENU && ours150(d->itemData)) {
            /* into a bitmap of our own first: text drawn straight into the DC
             * the menu gives did not appear (measured on NT 3.1, with
             * ExtTextOut and with DrawText; FillRect did) */
            const WCHAR *t = ((IT150 *)d->itemData)->text, *b; RECT r; HDC dc = CreateCompatibleDC(d->hDC), mem; HBITMAP bm, c; HGDIOBJ o, of, ob; BITMAP bi; HBRUSH br;
            int w0 = d->rcItem.right - d->rcItem.left, h0 = d->rcItem.bottom - d->rcItem.top, sel = (d->itemState & ODS_SELECTED) != 0, gray = (d->itemState & (ODS_GRAYED | ODS_DISABLED)) != 0, cx = LOWORD(GetMenuCheckMarkDimensions());
            bm = dc ? rexsh_compat_bitmap(d->hDC, w0, h0) : NULL;
            if (!bm) { if (dc) DeleteDC(dc); return TRUE; }
            ob = SelectObject(dc, bm);
            SetRect(&r, 0, 0, w0, h0);
            br = CreateSolidBrush(GetSysColor(sel ? COLOR_HIGHLIGHT : COLOR_MENU)); FillRect(dc, &r, br); DeleteObject(br);
            SetTextColor(dc, GetSysColor(gray ? COLOR_GRAYTEXT : sel ? COLOR_HIGHLIGHTTEXT : COLOR_MENUTEXT)); SetBkColor(dc, GetSysColor(sel ? COLOR_HIGHLIGHT : COLOR_MENU));
            if (d->itemState & ODS_CHECKED) {
                c = LoadBitmapA(NULL, MAKEINTRESOURCEA(32760 /* OBM_CHECK */)); mem = CreateCompatibleDC(dc);
                if (c && mem && GetObjectA(c, sizeof bi, &bi)) { o = SelectObject(mem, c); BitBlt(dc, (cx - bi.bmWidth) / 2, (h0 - bi.bmHeight) / 2, bi.bmWidth, bi.bmHeight, mem, 0, 0, SRCCOPY); SelectObject(mem, o); }
                if (mem) DeleteDC(mem);
                if (c) DeleteObject(c);
            }
            SetBkMode(dc, TRANSPARENT);
            of = SelectObject(dc, GetStockObject(SYSTEM_FONT));
            r.left += cx + 1; r.right -= 8;
            for (b = t; *b && *b != '\t'; b++) ;
            rex_DrawTextW(dc, t, (int)(b - t), &r, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
            if (*b) rex_DrawTextW(dc, b + 1, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
            SelectObject(dc, of);
            BitBlt(d->hDC, d->rcItem.left, d->rcItem.top, w0 - 1, h0, dc, 0, 0, SRCCOPY);        /* (the last column is the menu's frame) */
            GdiFlush();
            SelectObject(dc, ob); DeleteObject(bm); DeleteDC(dc);
            return TRUE;
        }
    }
    return 0;
}
static LRESULT CALLBACK proc150(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (rexsh_menu_ours(h, m, l)) return TRUE;
    {   /* items the program draws itself: shimapi154.c */
        LRESULT r;
        if (rexsh_od_item(g_old150, g_uni150, h, m, w, l, &r)) return r;
    }
    return g_uni150 ? CallWindowProcW(g_old150, h, m, w, l) : CallWindowProcA(g_old150, h, m, w, l);
}

/* how high the menu will be; an owner-drawn item is as high as its owner says (the Start menu of Windows NT 4.0's Explorer
 * lay over the Start button with a guess, and the button let go chose what was under it) */
static int height150(HMENU m, HWND w)
{
    int n = GetMenuItemCount(m), i, h = 0, best = 0, cy = GetSystemMetrics(SM_CYMENU);
    for (i = 0; i < n; i++) {
        UINT st = GetMenuState(m, (UINT)i, MF_BYPOSITION), id; ULONG_PTR d = 0; int own = 0; HMENU sub = GetSubMenu(m, i);
        if (st == 0xFFFFFFFFUL) continue;
        if (sub) st &= 0xFF;
        if (st & (MF_MENUBREAK | MF_MENUBARBREAK)) { if (h > best) best = h; h = 0; }
        id = sub ? (UINT)(UINT_PTR)sub : GetMenuItemID(m, i);
        if (w && rexsh_mi_get(m, i, &id, &d, &own, NULL, 0) && own) {
            MEASUREITEMSTRUCT q; memset(&q, 0, sizeof q); q.CtlType = ODT_MENU; q.itemID = id; q.itemHeight = (UINT)((st & MF_SEPARATOR) ? cy / 2 : cy); q.itemData = d;
            SendMessageA(w, WM_MEASUREITEM, 0, (LPARAM)&q); h += (int)q.itemHeight; continue;
        }
        h += (st & MF_SEPARATOR) ? cy / 2 : cy;
    }
    return (h > best ? h : best) + 2 * GetSystemMetrics(SM_CYBORDER) + 2;
}
int rexsh_popup(HMENU m, UINT f, int x, int y, HWND w, const RECT *keep, BOOL *r);     /* shimapi453.c: NT 3.1, where a menu of today would not answer */
static BOOL track150(HMENU m, UINT f, int x, int y, int res, HWND w, const RECT *keep, const RECT *free_)
{
    SET150 s; BOOL r; MSG msg; int sub = 1, scr = GetSystemMetrics(SM_CYSCREEN), mh; HGDIOBJ o; UINT low = f & (TPM_CENTERALIGN | TPM_RIGHTALIGN | TPM_RIGHTBUTTON);
    if (rexsh_popup(m, f, x, y, w, keep, &r)) return r;
    memset(&s, 0, sizeof s);
    s.limit = scr - 4; s.dc = CreateCompatibleDC(NULL);
    o = SelectObject(s.dc, GetStockObject(SYSTEM_FONT));
    walk150(m, &s, 0);
    SelectObject(s.dc, o); DeleteDC(s.dc);
    mh = height150(m, w);
    if (f & 0x20 /* TPM_BOTTOMALIGN */) y -= mh; else if (f & 0x10 /* TPM_VCENTERALIGN */) y -= mh / 2;
    if (keep && y + mh > keep->top && y < keep->bottom && (y + mh > scr || (f & 0x40 /* TPM_VERTICAL */))) {     /* above the rectangle, or below it */
        if ((f & 0x20) || keep->bottom + mh > scr) y = keep->top - mh; else y = keep->bottom;
    }
    if (y + mh > scr) y = scr - mh;
    if (y < 0) y = 0;
    if (sub && w && !g_own150) {
        g_own150 = w; g_uni150 = IsWindowUnicode(w);
        g_old150 = (WNDPROC)(g_uni150 ? SetWindowLongPtrW(w, -4 /* GWLP_WNDPROC */, (LONG_PTR)proc150) : SetWindowLongPtrA(w, -4, (LONG_PTR)proc150));
    } else sub = 0;
    r = TrackPopupMenu(m, low, x, y, res, w, free_);
    if (sub) {
        if (g_uni150) SetWindowLongPtrW(w, -4 /* GWLP_WNDPROC */, (LONG_PTR)g_old150); else SetWindowLongPtrA(w, -4, (LONG_PTR)g_old150);
        g_own150 = NULL;
    }
    back150(&s);
    if (f & (0x100 /* TPM_RETURNCMD */ | 0x80 /* TPM_NONOTIFY */)) {
        int id = 0;
        if (r && w && (IsWindowUnicode(w) ? PeekMessageW(&msg, w, WM_COMMAND, WM_COMMAND, PM_REMOVE) : PeekMessageA(&msg, w, WM_COMMAND, WM_COMMAND, PM_REMOVE))) {
            if (!msg.lParam && !HIWORD(msg.wParam)) id = LOWORD(msg.wParam);
            else PostMessageA(w, msg.message, msg.wParam, msg.lParam);
        }
        if (f & 0x100) return id;
    }
    return r;
}
REXAPI BOOL WINAPI rex_TrackPopupMenu(HMENU m, UINT f, int x, int y, int res, HWND w, const RECT *rc)
{
    if (!nt3_150() || !m) return TrackPopupMenu(m, f, x, y, res, w, rc);
    return track150(m, f, x, y, res, w, NULL, rc);
}
typedef struct { UINT cb; RECT rc; } TPMP150;
REXAPI BOOL WINAPI rex_TrackPopupMenuEx(HMENU m, UINT f, int x, int y, HWND w, const TPMP150 *t)
{
    typedef BOOL (WINAPI *P)(HMENU, UINT, int, int, HWND, const TPMP150 *);
    HMODULE u = GetModuleHandleA("USER32.DLL"); P n = u ? (P)GetProcAddress(u, "TrackPopupMenuEx") : NULL;
    if (!nt3_150() || !m) return n ? n(m, f, x, y, w, t) : TrackPopupMenu(m, f & 0x0FFF, x, y, 0, w, NULL);
    return track150(m, f, x, y, 0, w, t && t->cb >= sizeof *t ? &t->rc : NULL, NULL);
}
