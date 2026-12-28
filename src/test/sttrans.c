/*
 * sttrans.c - the text of a transparent field changes: the old text must not stay below the new one
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The dialog paints a picture as its background (WM_ERASEBKGND) and answers WM_CTLCOLORSTATIC with the hollow brush, as the
 * updater of Google Chrome does.  With common controls 6 (the manifest) a field has its parent paint what is behind it first.
 * Run it through REXLDR.
 */
#include <windows.h>
#include <stdio.h>
static int bad; static HWND top, st;
static BOOL CALLBACK dp(HWND h, UINT m, WPARAM w, LPARAM l)
{
    (void)l;
    if (m == WM_ERASEBKGND) { RECT r; HBRUSH b = CreateSolidBrush(RGB(255, 255, 0)); GetClientRect(h, &r); FillRect((HDC)w, &r, b); DeleteObject(b); SetWindowLongA(h, 0, 1); return TRUE; }
    if (m == WM_CTLCOLORSTATIC) { SetBkMode((HDC)w, TRANSPARENT); SetTextColor((HDC)w, 0); return (BOOL)GetStockObject(NULL_BRUSH); }
    return m == WM_INITDIALOG;
}
static void pump(DWORD ms) { DWORD t = GetTickCount(); MSG m; while (GetTickCount() - t < ms) if (PeekMessageA(&m, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageA(&m); } else Sleep(10); }
static int black(void) { HDC d = GetDC(st); RECT r; int x, y, n = 0; GetClientRect(st, &r); for (y = 0; y < r.bottom; y++) for (x = 0; x < r.right; x++) if (GetPixel(d, x, y) == 0) n++; ReleaseDC(st, d); return n; }
static void is(const char *t, int a, int b) { if (a != b) bad++; printf("  %-56s %d (%d)  %s\n", t, a, b, a == b ? "right" : "WRONG"); fflush(stdout); }
int main(void)
{
    static WORD t[60]; DLGTEMPLATE *d = (DLGTEMPLATE *)t; int alone; DWORD i;
    static const DWORD ty[] = { SS_LEFT, SS_CENTER }; static const char *const n[] = { "left", "centred" };
    d->style = WS_POPUP | WS_VISIBLE; d->dwExtendedStyle = WS_EX_TOPMOST; d->x = 20; d->y = 20; d->cx = 200; d->cy = 80;
    for (i = 0; i < 2; i++) {
        top = CreateDialogIndirectParamA(GetModuleHandleA(NULL), d, NULL, dp, 0); st = CreateWindowA("STATIC", "WWWWW", WS_CHILD | WS_VISIBLE | ty[i], 20, 20, 150, 20, top, NULL, GetModuleHandleA(NULL), NULL); pump(500); alone = black();
        printf("%s\n", n[i]); SetWindowTextA(st, "iiiiiiii"); pump(300); SetWindowTextA(st, "MM"); pump(300); SetWindowTextA(st, "WWWWW"); pump(300); is("points of the text after three changes", black(), alone);
        SetWindowTextW(st, L""); pump(300); is("... after the empty text", black(), 0); DestroyWindow(top);
    }
    printf("%d wrong\n", bad); return bad;
}
