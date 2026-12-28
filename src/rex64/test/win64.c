/* RetroExtender - REX64: test program for x64: a window with a menu, a button, an edit field, a list box, drawing
   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0 */
#include <windows.h>
static HINSTANCE in; static HWND ed, lb, bt; static int clicks; static WNDPROC oldedit; static int keys;
static LRESULT CALLBACK sub(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_CHAR) keys++; return CallWindowProcA(oldedit, h, m, w, l); }
static INT_PTR CALLBACK dlg(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_INITDIALOG) { SetWindowLongPtrA(h, DWLP_USER, l); SetWindowTextA(h, l == 0x1234 ? "Dialog: parameter right" : "Dialog: parameter WRONG"); return TRUE; } if (m == WM_COMMAND) { EndDialog(h, GetWindowLongPtrA(h, DWLP_USER)); return TRUE; } return FALSE; }
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    char b[200]; static char *cp;
    switch (m) {
    case WM_NCCREATE: cp = ((CREATESTRUCTA*)l)->lpCreateParams; break;
    case WM_CREATE:
        bt = CreateWindowExA(0, "BUTTON", "Click here", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON, 20, 90, 110, 28, h, (HMENU)1, in, 0);
        ed = CreateWindowExA(0, "EDIT", "text field", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL, 150, 92, 200, 24, h, (HMENU)2, in, 0); oldedit = (WNDPROC)SetWindowLongPtrA(ed, GWLP_WNDPROC, (LONG_PTR)sub);
        lb = CreateWindowExA(0, "LISTBOX", 0, WS_CHILD | WS_VISIBLE | WS_BORDER | LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS, 20, 130, 330, 90, h, (HMENU)3, in, 0);
        SendMessageA(lb, LB_ADDSTRING, 0, (LPARAM)"drawn by the program itself (WM_DRAWITEM)"); SendMessageA(lb, LB_ADDSTRING, 0, (LPARAM)cp); SendMessageA(lb, LB_ADDSTRING, 0, (LPARAM)(sizeof(void*) == 8 ? "pointers of 8 bytes" : "no x64 program")); return 0;
    case WM_DRAWITEM: { DRAWITEMSTRUCT *d = (DRAWITEMSTRUCT*)l; HBRUSH br = CreateSolidBrush(d->itemState & ODS_SELECTED ? RGB(0, 0, 128) : d->itemID & 1 ? RGB(255, 255, 0) : RGB(0, 255, 255)); FillRect(d->hDC, &d->rcItem, br); DeleteObject(br); SendMessageA(d->hwndItem, LB_GETTEXT, d->itemID, (LPARAM)b); SetBkMode(d->hDC, TRANSPARENT); SetTextColor(d->hDC, d->itemState & ODS_SELECTED ? 0xffffff : 0); TextOutA(d->hDC, d->rcItem.left + 4, d->rcItem.top, b, lstrlenA(b)); return TRUE; }
    case WM_COMMAND:
        if (LOWORD(w) == 1) { clicks++; wsprintfA(b, "%d clicks, %d keys, %s, %p", clicks, keys, "x64", (void*)proc); SetWindowTextA(ed, b); InvalidateRect(h, 0, TRUE); }
        if (LOWORD(w) == 10) DestroyWindow(h);
        if (LOWORD(w) == 11) { static WORD t[64] __attribute__((aligned(4))); DLGTEMPLATE *d = (void*)t; WORD *p; const char *s; INT_PTR r; d->style = WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME; d->cdit = 1; d->x = 20; d->y = 20; d->cx = 160; d->cy = 50; p = (WORD*)(d + 1); *p++ = 0; *p++ = 0; *p++ = 0; if ((ULONG_PTR)p & 2) p++; { DLGITEMTEMPLATE *i = (void*)p; i->style = WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON; i->dwExtendedStyle = 0; i->x = 50; i->y = 25; i->cx = 60; i->cy = 14; i->id = 1; p = (WORD*)(i + 1); } *p++ = 0xffff; *p++ = 0x80; for (s = "Close it"; *s; ) *p++ = *s++; *p++ = 0; *p++ = 0; r = DialogBoxIndirectParamA(in, d, h, dlg, 0x1234); wsprintfA(b, "dialog gave %lx", (long)r); SetWindowTextA(ed, b); }
        return 0;
    case WM_PAINT: { PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); RECT r; HFONT f = CreateFontA(-24, 0, 0, 0, 700, 0, 0, 0, 0, 0, 0, 0, 0, "Arial"), o = SelectObject(dc, f); BITMAP bm; HBITMAP hb = CreateBitmap(17, 9, 1, 1, 0);
        SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(128, 0, 0)); TextOutA(dc, 20, 10, "x64 window on 32-bit Windows", 28); DeleteObject(SelectObject(dc, o)); GetObjectA(hb, sizeof bm, &bm); DeleteObject(hb);
        SetRect(&r, 20, 50, 380, 80); wsprintfA(b, "button pressed %d times; bitmap %d x %d (17 x 9 is right)", clicks, bm.bmWidth, bm.bmHeight); SetTextColor(dc, 0); DrawTextA(dc, b, -1, &r, DT_SINGLELINE); EndPaint(h, &ps); return 0; }
    case WM_DESTROY: PostQuitMessage(7); return 0;
    }
    return DefWindowProcA(h, m, w, l);
}
void start(void)
{
    WNDCLASSA wc; MSG m; HMENU mb = CreateMenu(), p = CreatePopupMenu(); HWND h; in = GetModuleHandleA(0);
    AppendMenuA(p, 0, 11, "&Dialog"); AppendMenuA(p, 0, 10, "E&xit"); AppendMenuA(mb, MF_POPUP, (UINT_PTR)p, "&File");
    { char *q = (char*)&wc; int i; for (i = 0; i < sizeof wc; i++) q[i] = 0; } wc.lpfnWndProc = proc; wc.hInstance = in; wc.hCursor = LoadCursorA(0, IDC_ARROW); wc.hIcon = LoadIconA(0, IDI_APPLICATION); wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); wc.lpszClassName = "RexX64Test"; RegisterClassA(&wc);
    h = CreateWindowExA(0, "RexX64Test", "RetroExtender REX64: x64 window", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40, 420, 300, 0, mb, in, "string from WM_NCCREATE");
    while (GetMessageA(&m, 0, 0, 0) > 0) { if (!IsDialogMessageA(h, &m)) { TranslateMessage(&m); DispatchMessageA(&m); } }
    ExitProcess((UINT)m.wParam);
}
