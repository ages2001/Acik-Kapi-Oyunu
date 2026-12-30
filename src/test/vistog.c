/*
 * vistog.c - VISTOG.EXE: WS_VISIBLE taken off a window and put back with SetWindowLong: does what waits to be painted stay?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   VISTOG FILE
 *
 * A window W without WS_CLIPCHILDREN, in it A and in A a window B, both with it (as Word 2007's).  For each of the three: is an update region there?
 * Then the same with WM_SETREDRAW, and with WM_NCACTIVATE / lParam -1 ("draw nothing"), which must not be told as a change of the style.
 * Measured on Windows NT 4.0 SP6a: SetWindowLong keeps the regions, WM_SETREDRAW throws those of W and of all below it away.
 *   i686-w64-mingw32-gcc -Os -s -o VISTOG.EXE vistog.c -luser32 -lgdi32
 */
#include <windows.h>
#include <stdio.h>
static HWND w, a, b; static FILE *o; static int painted[3], told, own;
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM p, LPARAM l)
{
    if (m == WM_PAINT) { PAINTSTRUCT s; BeginPaint(h, &s); EndPaint(h, &s); painted[h == w ? 0 : h == a ? 1 : 2]++; return 0; }
    if (m == WM_NCCALCSIZE && own && h == w) return 0;
    if (m == 0x7C || m == 0x7D) told++;
    return DefWindowProcA(h, m, p, l);
}
static void pump(void) { MSG m; DWORD t = GetTickCount(); while (GetTickCount() - t < 700) { while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m); Sleep(10); } }
static void say(const char *s) { RECT r[3]; int k[3]; k[0] = GetUpdateRect(w, &r[0], FALSE); k[1] = GetUpdateRect(a, &r[1], FALSE); k[2] = GetUpdateRect(b, &r[2], FALSE); fprintf(o, "  %-52s waits: W %d A %d B %d\n", s, k[0], k[1], k[2]); fflush(o); }
static void done(void) { painted[0] = painted[1] = painted[2] = 0; pump(); fprintf(o, "  painted then: W %d A %d B %d\n", painted[0], painted[1], painted[2]); }
int main(int c, char **v)
{
    WNDCLASSA k; HWND t; LONG s; int i, uni; RECT r = { 10, 10, 60, 60 };
    if (c < 2 || !(o = fopen(v[1], "w"))) return 1;
    memset(&k, 0, sizeof k); k.lpfnWndProc = wp; k.lpszClassName = "VisTog"; k.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); RegisterClassA(&k);
    fprintf(o, "GetVersion %08lx\n", GetVersion());
    w = CreateWindowA("VisTog", "vistog", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 300, 250, NULL, NULL, NULL, NULL);
    a = CreateWindowA("VisTog", "", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, 0, 0, 250, 200, w, NULL, NULL, NULL);
    b = CreateWindowA("VisTog", "", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, 0, 0, 200, 150, a, NULL, NULL, NULL); pump();
    for (i = 0; i < 6; i++) {
        static const char *const n[] = { "all three asked to paint, nothing else", "W without WS_VISIBLE and with it again", "A so", "a window over them goes, W so", "W so, then InvalidateRect(W)", "W only without it for good, then ShowWindow" };
        fprintf(o, "%s\n", n[i]); pump(); uni = i & 1;
        if (i == 3) { t = CreateWindowExA(WS_EX_TOPMOST, "VisTog", "", WS_POPUP | WS_VISIBLE, 90, 90, 200, 200, w, NULL, NULL, NULL); pump(); DestroyWindow(t); }
        else RedrawWindow(w, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN);
        say("asked");
        t = i == 2 ? a : w; s = GetWindowLongA(t, GWL_STYLE);
        if (i) { if (uni) SetWindowLongW(t, GWL_STYLE, s & ~WS_VISIBLE); else SetWindowLongA(t, GWL_STYLE, s & ~WS_VISIBLE); say("WS_VISIBLE off"); if (i == 5) { ShowWindow(t, SW_SHOWNA); say("ShowWindow"); } else { if (uni) SetWindowLongW(t, GWL_STYLE, s); else SetWindowLongA(t, GWL_STYLE, s); say("WS_VISIBLE on"); } }
        if (i == 4) { InvalidateRect(w, NULL, FALSE); say("InvalidateRect(W)"); }
        done();
    }
    fprintf(o, "WM_SETREDRAW off and on\n"); pump(); RedrawWindow(w, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN); say("asked"); DefWindowProcA(w, WM_SETREDRAW, FALSE, 0); say("off"); DefWindowProcA(w, WM_SETREDRAW, TRUE, 0); say("on"); done();
    fprintf(o, "the window makes its title bar a part of its client area (as Office 2007)\n"); own = 1; SetWindowPos(w, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED); pump();
    for (i = 0; i < 2; i++) {
        fprintf(o, "DefWindowProc%c, WM_NCACTIVATE, lParam -1\n", i ? 'W' : 'A'); pump(); RedrawWindow(w, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN); say("asked"); told = 0;
        s = (LONG)(i ? DefWindowProcW : DefWindowProcA)(w, WM_NCACTIVATE, 1, -1L); say("after it"); fprintf(o, "  answer %ld, told of a change of the style %d times, visible %d\n", s, told, IsWindowVisible(w)); done();
    }
    RedrawWindow(w, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN); say("asked"); told = 0; SetWindowTextA(w, "another title"); say("SetWindowText"); fprintf(o, "  told %d times\n", told); done();
    /* something asked for while it is off */
    fprintf(o, "asked to paint while W is without it\n"); pump(); s = GetWindowLongA(w, GWL_STYLE); SetWindowLongA(w, GWL_STYLE, s & ~WS_VISIBLE); say("WS_VISIBLE off"); InvalidateRect(b, &r, FALSE); say("InvalidateRect(B)"); SetWindowLongA(w, GWL_STYLE, s); say("WS_VISIBLE on"); done();
    DestroyWindow(w); fprintf(o, "done\n"); fclose(o); return 0;
}
