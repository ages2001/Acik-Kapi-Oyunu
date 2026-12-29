/*
 * shimapi454.c - REXSHIM batch 454: the texts of list boxes and combo boxes in any script on Windows NT 3.x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The list box, the list of a combo box and the field of one without an edit line are drawn by the system itself, with a font of
 * NT 3.x that has the letters of one code page.  A list of languages with their own names (Total Commander's set-up) had bars for
 * the Russian one.  REXSHIM's text functions take such letters from another font (shimapi148.c), but are not asked here.
 *
 * So a box that is given such a text is watched from then on: when the system has drawn, the lines with such texts are drawn once
 * more, by REXSHIM's DrawText, in the colours the line has.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
int WINAPI rex_DrawTextW(HDC dc, LPCWSTR s, int n, LPRECT rc, UINT f);          /* shimapi22.c */
int rexsh_fb_needed(HDC dc, const WCHAR *s, int n);                            /* shimapi148.c */
static const char P_OLD[] = "RexListOld", P_COMBO[] = "RexListOf";

static int nt3_454(void) { static int is = -1; if (is < 0) { DWORD v = GetVersion(); is = !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3; } return is; }
static int needs(HWND h, const WCHAR *s)
{
    HDC dc; HFONT f; HGDIOBJ o = NULL; int i, r = 0;
    for (i = 0; s[i] && s[i] < 0x80; i++) ;
    if (!s[i] || (dc = GetDC(h)) == NULL) return 0;
    f = (HFONT)SendMessageA(h, WM_GETFONT, 0, 0); if (f) o = SelectObject(dc, f);
    r = rexsh_fb_needed(dc, s, lstrlenW(s)); if (o) SelectObject(dc, o); ReleaseDC(h, dc);
    return r;
}
/* one line: ground and text */
static void line454(HWND h, HDC dc, HWND box, int combo, int i, RECT r, int sel, int focus)
{
    WCHAR b[400]; int n; HBRUSH g;
    n = (int)SendMessageW(box, combo ? CB_GETLBTEXTLEN : LB_GETTEXTLEN, i, 0); if (n <= 0 || n >= 400) return;
    if (SendMessageW(box, combo ? CB_GETLBTEXT : LB_GETTEXT, i, (LPARAM)b) <= 0) return;
    if (!rexsh_fb_needed(dc, b, n)) return;
    g = CreateSolidBrush(GetSysColor(sel ? COLOR_HIGHLIGHT : COLOR_WINDOW)); FillRect(dc, &r, g); DeleteObject(g);
    SetTextColor(dc, GetSysColor(!IsWindowEnabled(h) ? COLOR_GRAYTEXT : sel ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT)); SetBkMode(dc, TRANSPARENT);
    if (focus) DrawFocusRect(dc, &r);
    r.left += 2; rex_DrawTextW(dc, b, n, &r, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_EXPANDTABS);
}
/* the visible lines of a list; box: the combo box it belongs to (its own messages give the texts), or the list itself */
static void again454(HWND h)
{
    HWND of = (HWND)GetPropA(h, P_COMBO), box = of ? of : h; HDC dc; HFONT f; HGDIOBJ o = NULL; RECT c, r; int i, n, top, cur; LONG st = GetWindowLongA(h, GWL_STYLE); int many = !of && (st & (LBS_MULTIPLESEL | LBS_EXTENDEDSEL));
    if (!IsWindowVisible(h) || (dc = GetDC(h)) == NULL) return;
    f = (HFONT)SendMessageA(box, WM_GETFONT, 0, 0); if (f) o = SelectObject(dc, f);
    GetClientRect(h, &c); n = (int)SendMessageA(h, LB_GETCOUNT, 0, 0); top = (int)SendMessageA(h, LB_GETTOPINDEX, 0, 0); cur = (int)SendMessageA(h, LB_GETCURSEL, 0, 0);
    for (i = top < 0 ? 0 : top; i < n; i++) {
        if (SendMessageA(h, LB_GETITEMRECT, i, (LPARAM)&r) == LB_ERR || r.top >= c.bottom || r.left >= c.right) break;
        line454(h, dc, box, of != NULL, i, r, many ? SendMessageA(h, LB_GETSEL, i, 0) > 0 : i == cur, !many && i == cur && GetFocus() == h);
    }
    if (o) SelectObject(dc, o);
    ReleaseDC(h, dc);
}
/* the field of a combo box with a list only */
static void field454(HWND h)
{
    RECT r; HDC dc; HFONT f; HGDIOBJ o = NULL; int cur = (int)SendMessageA(h, CB_GETCURSEL, 0, 0), bw = GetSystemMetrics(SM_CXVSCROLL), hot; 
    if (cur < 0 || (GetWindowLongA(h, GWL_STYLE) & 3) != CBS_DROPDOWNLIST || !IsWindowVisible(h) || (dc = GetDC(h)) == NULL) return;
    f = (HFONT)SendMessageA(h, WM_GETFONT, 0, 0); if (f) o = SelectObject(dc, f);
    GetClientRect(h, &r); r.right -= bw; InflateRect(&r, -2, -2); hot = GetFocus() == h && !SendMessageA(h, CB_GETDROPPEDSTATE, 0, 0);
    line454(h, dc, h, 1, cur, r, hot, hot); if (o) SelectObject(dc, o); ReleaseDC(h, dc);
}
static LRESULT CALLBACK proc454(HWND h, UINT m, WPARAM w, LPARAM l)
{
    WNDPROC old = (WNDPROC)GetPropA(h, P_OLD); int uni = IsWindowUnicode(h); LRESULT r; char c[12]; int list;
    if (!old) return uni ? DefWindowProcW(h, m, w, l) : DefWindowProcA(h, m, w, l);
    list = GetClassNameA(h, c, sizeof c) && lstrcmpiA(c, "ComboBox");
    if (m == WM_NCDESTROY) { RemovePropA(h, P_OLD); RemovePropA(h, P_COMBO); if (uni) SetWindowLongPtrW(h, -4 /* GWLP_WNDPROC */, (LONG_PTR)old); else SetWindowLongPtrA(h, -4, (LONG_PTR)old); }
    r = uni ? CallWindowProcW(old, h, m, w, l) : CallWindowProcA(old, h, m, w, l);
    if (m == WM_NCDESTROY || m == WM_NCHITTEST || m == WM_SETCURSOR || m == WM_GETFONT || m == WM_ERASEBKGND || (m == WM_MOUSEMOVE && !(w & MK_LBUTTON) && !GetPropA(h, P_COMBO))) return r;
    if (list) {
        if (m == WM_PAINT || m == WM_KEYDOWN || m == WM_CHAR || (m >= WM_MOUSEMOVE && m <= WM_MBUTTONDBLCLK) || m == WM_VSCROLL || m == WM_HSCROLL || m == WM_SETFOCUS || m == WM_KILLFOCUS || m == WM_TIMER || m == 0x0118 || m == WM_ENABLE ||
            m == LB_SETSEL || m == LB_SETCURSEL || m == LB_SELECTSTRING || m == LB_SETTOPINDEX || m == LB_SELITEMRANGE || m == LB_SETCARETINDEX) again454(h);
    } else if (m == WM_PAINT || m == WM_SETFOCUS || m == WM_KILLFOCUS || m == WM_KEYDOWN || m == WM_CHAR || m == WM_ENABLE || m == CB_SETCURSEL || m == CB_SELECTSTRING || m == CB_SHOWDROPDOWN || m == WM_COMMAND || (m >= WM_LBUTTONDOWN && m <= WM_LBUTTONDBLCLK)) field454(h);
    return r;
}
static void watch454(HWND h, HWND of)
{
    WNDPROC o; int uni = IsWindowUnicode(h);
    if (GetPropA(h, P_OLD)) return;
    o = (WNDPROC)(ULONG_PTR)(uni ? GetWindowLongPtrW(h, -4) : GetWindowLongPtrA(h, -4));
    if (!o || !SetPropA(h, P_OLD, (HANDLE)o)) return;
    if (of) SetPropA(h, P_COMBO, (HANDLE)of);
    if (uni) SetWindowLongPtrW(h, -4 /* GWLP_WNDPROC */, (LONG_PTR)proc454); else SetWindowLongPtrA(h, -4, (LONG_PTR)proc454);
    InvalidateRect(h, NULL, FALSE);
}
/* the list of a combo box: a window of its own, over the place the box tells */
typedef struct { RECT r; HWND w; int child; } SEEK;
static BOOL CALLBACK seek454(HWND h, LPARAM l) { SEEK *s = (SEEK *)l; char c[12]; RECT r; if (GetClassNameA(h, c, sizeof c) && !lstrcmpiA(c, "ComboLBox") && GetWindowRect(h, &r) && r.left == s->r.left && r.right == s->r.right) { s->w = h; return FALSE; } return TRUE; }
/* a text on its way into a box (rex_SendMessage) */
void rexsh_list_text(HWND h, UINT m, LPARAM l, int wide)
{
    char c[12]; int combo; WCHAR b[400]; const WCHAR *s = (const WCHAR *)l; LONG st;
    if (!nt3_454() || !l || !h) return;
    combo = m == CB_ADDSTRING || m == CB_INSERTSTRING;
    if (!GetClassNameA(h, c, sizeof c) || lstrcmpiA(c, combo ? "ComboBox" : "ListBox")) return;
    st = GetWindowLongA(h, GWL_STYLE); if (combo ? st & (CBS_OWNERDRAWFIXED | CBS_OWNERDRAWVARIABLE) : st & (LBS_OWNERDRAWFIXED | LBS_OWNERDRAWVARIABLE | LBS_USETABSTOPS)) return;
    if (GetPropA(h, P_OLD)) return;
    if (!wide) { const unsigned char *a = (const unsigned char *)l; while (*a && *a < 0x80) a++; if (!*a || !MultiByteToWideChar(CP_ACP, 0, (LPCSTR)l, -1, b, 400)) return; s = b; }
    if (!needs(h, s)) return;
    watch454(h, NULL);
    if (combo) { SEEK k; k.w = NULL; SendMessageA(h, CB_GETDROPPEDCONTROLRECT, 0, (LPARAM)&k.r); EnumThreadWindows(GetCurrentThreadId(), seek454, (LPARAM)&k); if (!k.w) EnumWindows(seek454, (LPARAM)&k); if (!k.w) EnumChildWindows(h, seek454, (LPARAM)&k); if (k.w) watch454(k.w, h); }
}
