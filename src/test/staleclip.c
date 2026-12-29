/*
 * staleclip.c - a window of another program covers a dialog that goes on drawing, and goes: is all of the dialog drawn again?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   STALECLIP [FILE [N]]   a dialog with a text field, a picture field and a bar that is drawn all the time; N times (12) the same program, started
 *                      again, puts a window over the middle of them for a moment.  The text changes while it is covered.  Asked afterwards: may the
 *                      fields draw in their whole area (PtVisible), and is the text there?
 *   STALECLIP FILE N /S    the bar comes first in the order of the fields and is to be painted again as soon as it is ready (a slow computer): do the
 *                      others get their WM_PAINT at all?
 *   (Google Chrome's updater on NT 3.1: of "Installing..." only the row above RetroExtender's "Preparing" window was there, for minutes.)
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static HWND dlg, fld[3]; static int ticks, slow, still;
static BOOL CALLBACK dp(HWND h, UINT m, WPARAM w, LPARAM l)
{
    (void)l;
    if (m == WM_ERASEBKGND) { RECT r; GetClientRect(h, &r); FillRect((HDC)w, &r, (HBRUSH)GetStockObject(WHITE_BRUSH)); SetWindowLongA(h, 0, 1); return TRUE; }
    if (m == WM_CTLCOLORSTATIC) { SetBkMode((HDC)w, TRANSPARENT); return (BOOL)GetStockObject(NULL_BRUSH); }
    if (m == WM_TIMER) { if (!still) { ticks++; InvalidateRect(fld[2], NULL, FALSE); } return TRUE; }
    return m == WM_INITDIALOG;
}
static LRESULT CALLBACK bar(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_PAINT) { PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); RECT r; DWORD t = GetTickCount(); GetClientRect(h, &r); FillRect(dc, &r, (HBRUSH)GetStockObject(LTGRAY_BRUSH)); r.right = ticks * 7 % r.right; FillRect(dc, &r, (HBRUSH)GetStockObject(BLACK_BRUSH)); while (GetTickCount() - t < (slow ? 60U : 20U)) ; EndPaint(h, &ps); if (slow && !still) { ticks++; InvalidateRect(h, NULL, FALSE); } return 0; }
    return DefWindowProcA(h, m, w, l);
}
static void pump(DWORD ms) { MSG m; DWORD t = GetTickCount(); while (GetTickCount() - t < ms) if (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) { if (!IsDialogMessageA(dlg, &m)) { TranslateMessage(&m); DispatchMessageA(&m); } } else Sleep(5); }
static int cover(void)
{
    WNDCLASSA c; HWND h; MSG m; DWORD t; memset(&c, 0, sizeof c); c.lpfnWndProc = DefWindowProcA; c.hInstance = GetModuleHandleA(NULL); c.lpszClassName = "RexCover"; c.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); RegisterClassA(&c);
    h = CreateWindowExA(0, "RexCover", "Cover", WS_POPUP | WS_CAPTION | WS_DLGFRAME, 120, 130, 360, 120, NULL, NULL, c.hInstance, NULL); ShowWindow(h, SW_SHOWNOACTIVATE); UpdateWindow(h);
    for (t = GetTickCount(); GetTickCount() - t < 1200; Sleep(10)) while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m);
    DestroyWindow(h); while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m); return 0;
}
/* black points of the field's lower half on the screen */
static int points(HWND h) { HDC d = GetDC(NULL); RECT r; int x, y, n = 0; GetWindowRect(h, &r); for (y = (r.top + r.bottom) / 2; y < r.bottom; y++) for (x = r.left; x < r.right; x += 1) if (GetPixel(d, x, y) == 0) n++; ReleaseDC(NULL, d); return n; }
int main(int argc, char **argv)
{
    static WORD t[60]; DLGTEMPLATE *d = (DLGTEMPLATE *)t; FILE *o; WNDCLASSA c; char me[MAX_PATH], cl[MAX_PATH + 8]; STARTUPINFOA si; PROCESS_INFORMATION pi; int i, k, n, badc = 0, badt = 0, want, bad; HFONT f; DWORD v; HBITMAP bm; HDC mem, sd; RECT r;
    if (argc > 1 && !strcmp(argv[1], "/C")) return cover();
    o = argc > 1 ? fopen(argv[1], "w") : stdout; if (!o) return 99; n = argc > 2 ? atoi(argv[2]) : 12;
    memset(&c, 0, sizeof c); c.lpfnWndProc = bar; c.hInstance = GetModuleHandleA(NULL); c.lpszClassName = "RexBar"; RegisterClassA(&c);
    d->style = WS_POPUP | WS_VISIBLE | WS_CAPTION; d->cx = 280; d->cy = 170; d->x = 20; d->y = 20;
    dlg = CreateDialogIndirectA(c.hInstance, d, NULL, dp); f = CreateFontA(-28, 0, 0, 0, 700, 0, 0, 0, ANSI_CHARSET, 0, 0, 0, 0, "Arial");
    slow = argc > 3 && !strcmp(argv[3], "/S");
    if (slow) fld[2] = CreateWindowExA(0, "RexBar", "", WS_CHILD | WS_VISIBLE | WS_BORDER, 10, 220, 520, 16, dlg, NULL, c.hInstance, NULL);
    fld[0] = CreateWindowExA(0, "STATIC", "XXXXXXXXXX", WS_CHILD | WS_VISIBLE | SS_CENTER | SS_NOPREFIX, 10, 80, 520, 60, dlg, NULL, c.hInstance, NULL); SendMessageA(fld[0], WM_SETFONT, (WPARAM)f, 0);
    fld[1] = CreateWindowExA(0, "STATIC", NULL, WS_CHILD | WS_VISIBLE | SS_BITMAP, 60, 150, 100, 100, dlg, NULL, c.hInstance, NULL);
    sd = GetDC(NULL); bm = CreateCompatibleBitmap(sd, 100, 60); mem = CreateCompatibleDC(sd); SelectObject(mem, bm); SetRect(&r, 0, 0, 100, 60); FillRect(mem, &r, (HBRUSH)GetStockObject(BLACK_BRUSH)); DeleteDC(mem); ReleaseDC(NULL, sd);
    SendMessageA(fld[1], 0x0172 /* STM_SETIMAGE */, IMAGE_BITMAP, (LPARAM)bm);
    if (!slow) fld[2] = CreateWindowExA(0, "RexBar", "", WS_CHILD | WS_VISIBLE | WS_BORDER, 10, 220, 520, 16, dlg, NULL, c.hInstance, NULL);
    SetForegroundWindow(dlg); SetTimer(dlg, 1, 25, NULL); pump(1500); SetWindowPos(fld[0], NULL, 10, 84, 520, 30, SWP_NOZORDER); still = 1; pump(1500); want = points(fld[0]); still = 0; InvalidateRect(fld[2], NULL, FALSE);
    GetModuleFileNameA(NULL, me, MAX_PATH); wsprintfA(cl, strchr(me, 32) ? "\"%s\" /C" : "%s /C", me); v = GetVersion(); fprintf(o, "Windows %d.%d, %stext of %d points\n", LOBYTE(LOWORD(v)), HIBYTE(LOWORD(v)), slow ? "a slow bar in front, " : "", want);
    for (k = 0; k < n; k++) {
        int p, q[2] = { 0, 0 }; HANDLE w;
        memset(&si, 0, sizeof si); si.cb = sizeof si; if (!CreateProcessA(NULL, cl, NULL, NULL, FALSE, DETACHED_PROCESS, NULL, NULL, &si, &pi)) return 98; w = pi.hProcess;
        for (i = 0; i < 200 && !FindWindowA("RexCover", NULL); i++) pump(20);
        pump(300); SetWindowTextA(fld[0], ""); pump(100); SetWindowTextA(fld[0], "XXXXXXXXXX");
        while (WaitForSingleObject(w, 0) == WAIT_TIMEOUT) pump(50);
        CloseHandle(pi.hThread); CloseHandle(w); pump(1500);
        /* (a STATIC draws with its parent's area: more than its own is right, a hole in it is not) */
        for (i = 0; i < 2; i++) { HDC dc = GetDC(fld[i]); RECT a; int x, y; GetClientRect(fld[i], &a); for (y = 1; y < a.bottom; y += 4) for (x = 1; x < a.right; x += 8) if (!PtVisible(dc, x, y)) q[i]++; ReleaseDC(fld[i], dc); }
        p = points(fld[0]); if (q[0] || q[1]) badc++; if (p < want * 9 / 10 || p > want * 11 / 10) badt++;
        fprintf(o, "  %2d: points where it may not draw: field %d, picture %d; text %d points%s\n", k + 1, q[0], q[1], p, q[0] || q[1] || p < want * 9 / 10 || p > want * 11 / 10 ? "  WRONG" : ""); fflush(o);
    }
    bad = badc + badt; fprintf(o, "%d wrong\n", bad); if (o != stdout) fclose(o); return bad;
}
