/*
 * btntest.c - guest probe: Windows 95's buttons with pictures and BS_PUSHLIKE
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   BTNTEST            a window with every kind; Esc ends it
 *
 * Left column: enabled, right column: the same disabled.  From the top: push
 * button, default push button, radio button and check box with a bitmap; a
 * push button and a radio button with an icon; a button that gets its picture
 * and the style after it was made; check box, checked check box and radio
 * button that look like push buttons; one of them with a bitmap.  On NT 3.x
 * the program has to be started through REXLDR (shimapi85.c draws them).
 */
#include <windows.h>
#include <stdio.h>
#ifndef BM_SETIMAGE
#define BM_GETIMAGE 0x00F6
#define BM_SETIMAGE 0x00F7
#endif
#define B_ICON 0x40L
#define B_BITMAP 0x80L
#define B_LIKE 0x1000L

static HBITMAP picture(void)                                      /* 40 x 24: three stripes and a frame */
{
    HDC s = GetDC(NULL), d = CreateCompatibleDC(s); HBITMAP b = CreateCompatibleBitmap(s, 40, 24), o = (HBITMAP)SelectObject(d, b); int i; RECT r;
    static const COLORREF c[3] = { RGB(0, 0, 255), RGB(255, 255, 255), RGB(255, 0, 0) };
    for (i = 0; i < 3; i++) { HBRUSH h = CreateSolidBrush(c[i]); SetRect(&r, 0, i * 8, 40, i * 8 + 8); FillRect(d, &r, h); DeleteObject(h); }
    SetRect(&r, 0, 0, 40, 24); FrameRect(d, &r, (HBRUSH)GetStockObject(BLACK_BRUSH));
    SelectObject(d, o); DeleteDC(d); ReleaseDC(NULL, s); return b;
}
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcA(h, m, w, l);
}
int main(void)
{
    static const struct { DWORD st; int pic, chk; const char *t; } k[] = {
        { BS_PUSHBUTTON | B_BITMAP, 1, 0, "push" }, { BS_DEFPUSHBUTTON | B_BITMAP, 1, 0, "default" }, { BS_AUTORADIOBUTTON | B_BITMAP, 1, 1, "radio" }, { BS_AUTOCHECKBOX | B_BITMAP, 1, 1, "check" },
        { BS_PUSHBUTTON | B_ICON, 2, 0, "icon" }, { BS_AUTORADIOBUTTON | B_ICON, 2, 0, "icon radio" }, { BS_PUSHBUTTON, 3, 0, "later" },
        { BS_AUTOCHECKBOX | B_LIKE, 0, 0, "like, off" }, { BS_AUTOCHECKBOX | B_LIKE, 0, 1, "like, on" }, { BS_AUTORADIOBUTTON | B_LIKE, 0, 0, "like radio" }, { BS_AUTOCHECKBOX | B_LIKE | B_BITMAP, 1, 1, "like bitmap" } };
    WNDCLASSA c; HWND w, b; MSG m; int i, j; HBITMAP p = picture(); HICON ic = LoadIconA(NULL, IDI_EXCLAMATION); HFONT f;
    memset(&c, 0, sizeof c); c.lpfnWndProc = wp; c.hInstance = GetModuleHandleA(NULL); c.lpszClassName = "BtnTest"; c.hbrBackground = CreateSolidBrush(GetSysColor(COLOR_BTNFACE)); c.hCursor = LoadCursorA(NULL, IDC_ARROW);
    RegisterClassA(&c);
    w = CreateWindowA("BtnTest", "BTNTEST", WS_OVERLAPPEDWINDOW, 20, 10, 320, 450, NULL, NULL, c.hInstance, NULL);
    f = CreateFontA(-11, 0, 0, 0, FW_NORMAL, 0, 0, 0, ANSI_CHARSET, 0, 0, 0, 0, "MS Sans Serif");
    for (i = 0; i < sizeof k / sizeof k[0]; i++) for (j = 0; j < 2; j++) {
        b = CreateWindowA("BUTTON", k[i].t, WS_CHILD | WS_VISIBLE | WS_TABSTOP | k[i].st | (j ? WS_DISABLED : 0), 10 + j * 150, 8 + i * 37, 140, 34, w, (HMENU)(ULONG_PTR)(100 + i * 2 + j), c.hInstance, NULL);
        SendMessageA(b, WM_SETFONT, (WPARAM)f, 0);
        if (k[i].pic == 3) { SetWindowLongA(b, GWL_STYLE, GetWindowLongA(b, GWL_STYLE) | B_BITMAP); SendMessageA(b, BM_SETIMAGE, 0, (LPARAM)p); }
        else if (k[i].pic) SendMessageA(b, BM_SETIMAGE, (WPARAM)(k[i].pic == 2), k[i].pic == 2 ? (LPARAM)ic : (LPARAM)p);
        if (k[i].chk) SendMessageA(b, BM_SETCHECK, 1, 0);
        if (k[i].pic) printf("%s %s: picture kept %s\n", k[i].t, j ? "disabled" : "enabled", SendMessageA(b, BM_GETIMAGE, (WPARAM)(k[i].pic == 2), 0) == (k[i].pic == 2 ? (LRESULT)ic : (LRESULT)p) ? "yes" : "NO");
    }
    ShowWindow(w, SW_SHOW); SetForegroundWindow(w); SetFocus(GetDlgItem(w, 100));
    while (GetMessageA(&m, NULL, 0, 0) > 0) {
        if (m.message == WM_KEYDOWN && m.wParam == VK_ESCAPE) break;
        if (!IsDialogMessageA(w, &m)) { TranslateMessage(&m); DispatchMessageA(&m); }
    }
    return 0;
}
