/* rgnbtn.c - RetroExtender (REX) by the Retro Driver Consortium, GPL-2.0
 * Round buttons (SetWindowRgn) on a dialog: their corners have to show the dialog's own background, however it tells it:
 * WM_CTLCOLORDLG, WM_ERASEBKGND, or painted in WM_PAINT (the updater of Google Chrome).  Run it through REXLDR. */
#include <windows.h>
#include <stdio.h>
static int bad, way; static HBRUSH br; static HWND dlg, btn;
static BOOL CALLBACK dp(HWND h, UINT m, WPARAM w, LPARAM l)
{
    RECT r;
    switch (m) {
    case WM_INITDIALOG: return TRUE;
    case WM_CTLCOLORDLG: if (way == 0) { SetBkColor((HDC)w, RGB(255, 255, 0)); return (BOOL)br; } return FALSE;
    case WM_ERASEBKGND: if (way == 1) { GetClientRect(h, &r); FillRect((HDC)w, &r, br); SetWindowLongA(h, 0, 1); return TRUE; } if (way == 2) { SetWindowLongA(h, 0, 1); return TRUE; } return FALSE;
    case WM_PAINT: if (way == 2) { PAINTSTRUCT p; BeginPaint(h, &p); GetClientRect(h, &r); FillRect(p.hdc, &r, br); EndPaint(h, &p); return TRUE; } return FALSE;
    case WM_DRAWITEM: { DRAWITEMSTRUCT *d = (DRAWITEMSTRUCT *)l; HBRUSH b = CreateSolidBrush(RGB(0, 0, 255)); FillRect(d->hDC, &d->rcItem, b); DeleteObject(b); return TRUE; }
    }
    return FALSE;
}
static void pump(DWORD ms) { DWORD t = GetTickCount(); MSG m; while (GetTickCount() - t < ms) if (PeekMessageA(&m, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageA(&m); } else Sleep(10); }
static void look(const char *what, int x, int y, COLORREF want)
{
    HDC d = GetDC(NULL); COLORREF c = GetPixel(d, x, y); ReleaseDC(NULL, d); if (c != want) bad++;
    printf("  %-44s %06lX  %s\n", what, c, c == want ? "right" : "WRONG"); fflush(stdout);
}
int main(void)
{
    static const char *const n[] = { "WM_CTLCOLORDLG", "WM_ERASEBKGND", "WM_PAINT" }; static WORD t[60]; DLGTEMPLATE *d = (DLGTEMPLATE *)t; RECT r; int (WINAPI *rgn)(HWND, HRGN, BOOL);
    rgn = (int (WINAPI *)(HWND, HRGN, BOOL))GetProcAddress(GetModuleHandleA("USER32.DLL"), "SetWindowRgn"); if (!rgn) { printf("no SetWindowRgn\n"); return 1; }
    br = CreateSolidBrush(RGB(255, 255, 0));
    for (way = 0; way < 3; way++) {
        d->style = WS_POPUP | WS_VISIBLE; d->dwExtendedStyle = WS_EX_TOPMOST; d->cdit = 0; d->x = 20; d->y = 20; d->cx = 200; d->cy = 100;
        dlg = CreateDialogIndirectParamA(GetModuleHandleA(NULL), d, NULL, dp, 0);
        btn = CreateWindowExA(0, "BUTTON", "", WS_CHILD | BS_OWNERDRAW, 40, 40, 120, 50, dlg, (HMENU)5, GetModuleHandleA(NULL), NULL);
        rgn(btn, CreateRoundRectRgn(0, 0, 121, 51, 50, 50), TRUE); ShowWindow(btn, SW_SHOW); UpdateWindow(dlg); pump(600); GetWindowRect(btn, &r);
        printf("%s\n", n[way]); look("dialog beside the button", r.left - 4, r.top - 4, RGB(255, 255, 0)); look("corner", r.left + 1, r.top + 1, RGB(255, 255, 0)); look("other corner", r.right - 2, r.bottom - 2, RGB(255, 255, 0)); look("middle", (r.left + r.right) / 2, r.top + 10, RGB(0, 0, 255));
        InvalidateRect(btn, NULL, TRUE); pump(300); look("corner, painted again", r.left + 1, r.top + 1, RGB(255, 255, 0)); DestroyWindow(dlg);
    }
    printf("%d wrong\n", bad); fflush(stdout); return bad;
}
