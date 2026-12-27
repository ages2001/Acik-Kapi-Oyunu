/*
 * shimapi338.c - RetroExtender shim, batch 338: centred and right-aligned
 *                edit fields of one line
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * ES_CENTER and ES_RIGHT work for a field of one line since Windows 98 and
 * Windows 2000.  Windows NT up to 4.0 and Windows 95 know them for fields of
 * several lines only and put the text at the left: the figures of Windows
 * XP's Calculator, of every field with arrows beside it.
 *
 * Such a field is made as one of several lines (REXCORE for the ones a
 * program creates, rexdlg_align for a dialog's template), and here it behaves
 * like one of one line: Enter, Tab and Esc are the dialog's, no line breaks,
 * and WM_SETTEXT is told to the window as it is for one line (EN_CHANGE).
 * Style bit 8000h, which means nothing to an edit field, marks it.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"

typedef LRESULT (CALLBACK *SUB338)(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
BOOL WINAPI rex_SetWindowSubclass(HWND w, SUB338 fn, UINT_PTR id, DWORD_PTR ref);     /* shimapi19.c */
BOOL WINAPI rex_RemoveWindowSubclass(HWND w, SUB338 fn, UINT_PTR id);
LRESULT WINAPI rex_DefSubclassProc(HWND w, UINT m, WPARAM wp, LPARAM lp);

int rexsh_alignwant(void)
{
    DWORD v = GetVersion();
    return v & 0x80000000UL ? LOBYTE(LOWORD(v)) == 4 && HIBYTE(LOWORD(v)) == 0 : LOBYTE(LOWORD(v)) < 5;
}
static LRESULT CALLBACK one338(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR ref)
{
    LRESULT r; HWND p;
    (void)id; (void)ref;
    if ((m == WM_CHAR && (w == 13 || w == 10 || w == 9)) || (m == WM_KEYDOWN && (w == VK_RETURN || w == VK_UP || w == VK_DOWN))) {
        if (m == WM_CHAR) return 0;
        if (w == VK_RETURN) return 0;
        w = w == VK_UP ? VK_LEFT : VK_RIGHT;                     /* as in a field of one line */
    }
    r = rex_DefSubclassProc(h, m, w, l);
    switch (m) {
    case WM_GETDLGCODE: r &= ~(LRESULT)(DLGC_WANTALLKEYS | DLGC_WANTTAB); break;
    case WM_SETTEXT:
        if ((p = GetParent(h)) != NULL && r) {
            SendMessageA(p, WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(h), EN_UPDATE), (LPARAM)h);
            if (IsWindow(h)) SendMessageA(p, WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(h), EN_CHANGE), (LPARAM)h);
        }
        break;
    case WM_NCDESTROY: rex_RemoveWindowSubclass(h, one338, 338); break;
    }
    return r;
}
void rexsh_alignedit(HWND h)
{
    char c[8];
    if ((GetWindowLongA(h, GWL_STYLE) & (0x8000L | ES_MULTILINE | WS_CHILD)) != (0x8000L | ES_MULTILINE | WS_CHILD)) return;
    if (GetClassNameA(h, c, sizeof c) == 4 && !lstrcmpiA(c, "Edit")) rex_SetWindowSubclass(h, one338, 338, 0);
}
static BOOL CALLBACK each338(HWND h, LPARAM l) { (void)l; rexsh_alignedit(h); return TRUE; }
void rexsh_alignedits(HWND dlg) { if (rexsh_alignwant()) EnumChildWindows(dlg, each338, 0); }
