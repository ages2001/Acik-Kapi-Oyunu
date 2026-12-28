/*
 * uncover.c - the frame of a control that a message box has covered
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * A window with controls that have a border (WS_BORDER), above them a window like a message box; with /P the controls are drawn
 * anew while they are covered (a progress bar goes on).  When the cover is gone the whole frame must be there.
 *   UNCOVER /H     the cover is a message of the system itself (NtRaiseHardError, as "low on virtual memory"): press Enter.
 */
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <string.h>
static int bad; static HWND w, c[4]; static int ncp[4]; static WNDPROC old[4];
static LRESULT CALLBACK sub(HWND h, UINT m, WPARAM wp, LPARAM lp) { int i; for (i = 0; i < 4 && c[i] != h; i++) ; if (i < 4 && m == WM_NCPAINT) ncp[i]++; return CallWindowProcA(old[i & 3], h, m, wp, lp); }
static LRESULT CALLBACK own(HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    if (m == WM_PAINT) { PAINTSTRUCT ps; RECT r; HDC dc = BeginPaint(h, &ps); GetClientRect(h, &r); FillRect(dc, &r, (HBRUSH)GetStockObject(WHITE_BRUSH)); r.right = r.right / 3; FillRect(dc, &r, (HBRUSH)GetStockObject(GRAY_BRUSH)); EndPaint(h, &ps); return 0; }
    return DefWindowProcA(h, m, wp, lp);
}
static void pump(int ms) { MSG m; DWORD t = GetTickCount(); do { while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageA(&m); } Sleep(10); } while ((int)(GetTickCount() - t) < ms); }
static int holes(int i) { RECT r; int x, n = 0; HDC dc = GetDC(NULL); GetWindowRect(c[i], &r); for (x = r.left; x < r.right; x++) { if (GetPixel(dc, x, r.top) != 0) n++; if (GetPixel(dc, x, r.bottom - 1) != 0) n++; } ReleaseDC(NULL, dc); return n; }
static volatile LONG hard; static DWORD WINAPI raise(LPVOID x)
{
    typedef LONG (WINAPI *P)(LONG, ULONG, ULONG, void *, ULONG, ULONG *); P f = (P)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtRaiseHardError"); ULONG a = 0; LONG r = f ? f((LONG)0xC000012DUL, 0, 0, NULL, 1, &a) : -1;
    (void)x; printf("  NtRaiseHardError: %08lx, answer %lu\n", r, a); hard = 2; return 0;
}
int main(int argc, char **argv)
{
    static const char *const nm[4] = { "a control of the program's own", "STATIC", "progress bar", "progress bar, subclassed" }; WNDCLASSA k; HWND o; int i, pass, cc = 0; HMODULE m; typedef void (WINAPI *IC)(void); IC ic;
    memset(&k, 0, sizeof k); k.hInstance = GetModuleHandleA(NULL); k.hCursor = LoadCursorA(NULL, (LPCSTR)IDC_ARROW); k.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH);
    k.lpfnWndProc = DefWindowProcA; k.lpszClassName = "UNCMAIN"; RegisterClassA(&k); k.lpfnWndProc = own; k.lpszClassName = "UNCOWN"; RegisterClassA(&k); k.lpfnWndProc = DefWindowProcA; k.style = CS_SAVEBITS; k.lpszClassName = "UNCCOVER"; RegisterClassA(&k);
    m = LoadLibraryA("COMCTL32.DLL"); ic = m ? (IC)GetProcAddress(m, "InitCommonControls") : NULL; if (ic) { ic(); cc = 1; }
    w = CreateWindowExA(0, "UNCMAIN", "Uncover", WS_POPUP | WS_VISIBLE, 0, 60, 640, 350, NULL, NULL, k.hInstance, NULL);
    for (i = 0; i < 4; i++) {
        c[i] = CreateWindowExA(0, i == 0 ? "UNCOWN" : i == 1 ? "STATIC" : "msctls_progress32", "", WS_CHILD | WS_VISIBLE | WS_BORDER, 40, 40 + i * 60, 560, 16, w, NULL, k.hInstance, NULL);
        if (c[i] && i > 1) { SendMessageA(c[i], PBM_SETPOS, 33, 0); }
        if (c[i]) old[i] = (WNDPROC)SetWindowLongA(c[i], GWL_WNDPROC, (LONG)sub);
    }
    UpdateWindow(w); pump(300);
    for (i = 0; i < 4; i++) if (c[i]) { int n = holes(i); if (n) bad++; printf("  %-32s before: %d points missing%s\n", nm[i], n, n ? "  WRONG" : ""); } else printf("  %-32s not there (%d)\n", nm[i], cc);
    if (argc > 1 && !strcmp(argv[1], "/H")) {
        DWORD id, t = GetTickCount(); CloseHandle(CreateThread(NULL, 0, raise, NULL, 0, &id)); hard = 1;
        while (hard == 1 && GetTickCount() - t < 60000UL) { pump(400); for (i = 0; i < 4; i++) if (c[i]) InvalidateRect(c[i], NULL, TRUE); }
        pump(1500); for (i = 0; i < 4; i++) if (c[i]) { int n = holes(i); if (n) bad++; printf("  %-32s after the system's message: %d points missing, WM_NCPAINT %d%s\n", nm[i], n, ncp[i], n ? "  WRONG" : ""); }
        printf("%d wrong\n", bad); return bad;
    }
    for (pass = 0; pass < 2; pass++) {
        memset(ncp, 0, sizeof ncp);
        o = CreateWindowExA(0, "UNCCOVER", "Cover", WS_POPUP | WS_CAPTION | WS_VISIBLE, 120, 80, 400, 300, w, NULL, k.hInstance, NULL); UpdateWindow(o); pump(300);
        if (pass) { for (i = 0; i < 4; i++) if (c[i]) { InvalidateRect(c[i], NULL, TRUE); UpdateWindow(c[i]); } pump(200); }
        DestroyWindow(o); pump(500);
        for (i = 0; i < 4; i++) if (c[i]) { int n = holes(i); if (n) bad++; printf("  %-32s %s: %d points missing, WM_NCPAINT %d%s\n", nm[i], pass ? "covered and drawn anew" : "covered", n, ncp[i], n ? "  WRONG" : ""); }
    }
    printf("%d wrong\n", bad); return bad;
}
