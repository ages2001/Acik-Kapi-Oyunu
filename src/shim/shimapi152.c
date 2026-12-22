/*
 * shimapi152.c - RetroExtender shim, batch 152: the list of a combo box is
 *                as high as its items need (Windows NT 3.x)
 * by ages2001
 *
 * The height in a dialog template or in CreateWindow is the height of an
 * opened combo box.  With common controls 6 (Windows XP) nobody has to give
 * it any more: the list opens with up to 30 items by itself.  Programs since
 * then make their combo boxes as high as the closed control - and on NT 3.1
 * the list opened with no height at all, a line under the control (seen with
 * Rufus 4.16's boot selection).  A list higher than the room on the screen
 * below and above the control went off the screen.
 *
 * On NT 3.x every drop-down combo box a program makes, in a dialog or by
 * itself, is subclassed: before the list opens the control gets the height
 * for its items - at most 30, and no more than the larger free part of the
 * screen holds.  A list the program made higher stays so if it fits.
 *
 * CB_SETITEMHEIGHT and CB_GETITEMHEIGHT for the selection field (item -1):
 * since Windows 95 the height is that of the item in the field, the frame and
 * the margins come on top (6 lines).  On NT 3.1 it is the height of the whole
 * control (measured, CBH: 15 set, the control is 15 high and the item 9; an
 * owner-drawn one whose owner answered 15 to WM_MEASUREITEM is 21 high).  A
 * Java Choice sets the height of its text: the text lay over the frame.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"

typedef LRESULT (CALLBACK *SUB152)(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
BOOL WINAPI rex_SetWindowSubclass(HWND w, SUB152 fn, UINT_PTR id, DWORD_PTR ref);     /* shimapi19.c */
BOOL WINAPI rex_RemoveWindowSubclass(HWND w, SUB152 fn, UINT_PTR id);
LRESULT WINAPI rex_DefSubclassProc(HWND w, UINT m, WPARAM wp, LPARAM lp);

static void fit152(HWND h)
{
    RECT r, d; int n, ih, room, rows, want, cur, sh = GetSystemMetrics(SM_CYSCREEN), ch;
    if ((GetWindowLongA(h, GWL_STYLE) & 3) == CBS_SIMPLE || SendMessageA(h, 0x0157 /* CB_GETDROPPEDSTATE */, 0, 0)) return;
    n = (int)SendMessageA(h, CB_GETCOUNT, 0, 0); ih = (int)SendMessageA(h, 0x0154 /* CB_GETITEMHEIGHT */, 0, 0);
    if (ih <= 0 || !GetWindowRect(h, &r)) return;
    SetRect(&d, 0, 0, 0, 0); SendMessageA(h, 0x0152 /* CB_GETDROPPEDCONTROLRECT */, 0, (LPARAM)&d);
    ch = r.bottom - r.top; cur = d.bottom - d.top > ch ? d.bottom - d.top - ch : 0;
    room = sh - r.bottom > r.top ? sh - r.bottom : r.top;
    rows = n < 1 ? 1 : n > 30 ? 30 : n;
    want = rows * ih + 2;
    if (cur >= want && cur <= room) return;
    if (want > room) want = ((room - 2) / ih) * ih + 2;
    if (want < ih + 2) want = ih + 2;
    if (want == cur) return;
    SetWindowPos(h, NULL, 0, 0, r.right - r.left, ch + want, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}
#define EXTRA152 6
static int whole152(void)                               /* does the height of item -1 mean the whole control here? */
{
    static int st = -1; HWND c; RECT r;
    if (st < 0) {
        c = CreateWindowA("COMBOBOX", "", WS_POPUP | CBS_DROPDOWNLIST, 0, 0, 60, 60, NULL, NULL, GetModuleHandleA(NULL), NULL);
        if (!c) return 1;
        SendMessageA(c, 0x0153, (WPARAM)-1, 15);
        st = GetWindowRect(c, &r) && r.bottom - r.top == 15;
        DestroyWindow(c);
    }
    return st;
}
static LRESULT CALLBACK combo152(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR ref)
{
    (void)id; (void)ref;
    if ((m == 0x0153 /* CB_SETITEMHEIGHT */ || m == 0x0154 /* CB_GETITEMHEIGHT */) && (int)w == -1 && whole152()) {
        LRESULT r;
        if (m == 0x0153 && LOWORD(l) && LOWORD(l) < 0xFF) l += EXTRA152;
        r = rex_DefSubclassProc(h, m, w, l);
        return m == 0x0154 && r > EXTRA152 ? r - EXTRA152 : r;
    }
    if (m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK || m == WM_SYSKEYDOWN || (m == WM_KEYDOWN && w == VK_F4) || (m == 0x014F /* CB_SHOWDROPDOWN */ && w)) fit152(h);
    else if (m == WM_NCDESTROY) rex_RemoveWindowSubclass(h, combo152, 152);
    return rex_DefSubclassProc(h, m, w, l);
}
void rexsh_combo_fix(HWND h)
{
    char c[16]; DWORD v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 || !GetClassNameA(h, c, sizeof c) || lstrcmpiA(c, "ComboBox")) return;
    rex_SetWindowSubclass(h, combo152, 152, 0);           /* (fit152 leaves a CBS_SIMPLE one alone) */
}
static BOOL CALLBACK each152(HWND h, LPARAM dlg) { if (GetParent(h) == (HWND)dlg) rexsh_combo_fix(h); return TRUE; }
/* the ones of a dialog template (shimapi25.c, before the program's WM_INITDIALOG) */
void rexsh_dlgcombos(HWND dlg) { DWORD v = GetVersion(); if (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3) EnumChildWindows(dlg, each152, (LPARAM)dlg); }
