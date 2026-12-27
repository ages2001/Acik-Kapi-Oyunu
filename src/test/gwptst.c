/*
 * gwptst.c - RetroExtender probe: GetWindowPlacement of a window that was never shown
 * by the Retro Driver Consortium (initial development: ages2001) - GPL-2.0
 *
 *   GWPTST output-file
 *
 * WordPad of Windows 2000 makes its frame, asks for its placement, puts the
 * show command in and sets it: on Windows NT 3.1 the window was as small as can be.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static FILE *g_f;
static void say(const char *what, HWND h)
{
    WINDOWPLACEMENT p; RECT r; BOOL ok; memset(&p, 0x55, sizeof p); p.length = sizeof p; SetRect(&r, 0, 0, 0, 0); GetWindowRect(h, &r); SetLastError(0);
    ok = GetWindowPlacement(h, &p);
    fprintf(g_f, "%-44s rect %ld,%ld - %ld,%ld  placement %d (error %lu) flags %u show %u min %ld,%ld max %ld,%ld normal %ld,%ld - %ld,%ld\n", what, (long)r.left, (long)r.top, (long)r.right, (long)r.bottom, ok, (unsigned long)GetLastError(),
            p.flags, p.showCmd, (long)p.ptMinPosition.x, (long)p.ptMinPosition.y, (long)p.ptMaxPosition.x, (long)p.ptMaxPosition.y, (long)p.rcNormalPosition.left, (long)p.rcNormalPosition.top, (long)p.rcNormalPosition.right, (long)p.rcNormalPosition.bottom);
}
static HWND make(int x, int cx, int unicode)
{
    return unicode ? CreateWindowExW(0, L"GwpW", L"w", WS_OVERLAPPEDWINDOW, x, x == CW_USEDEFAULT ? 0 : x, cx, cx == CW_USEDEFAULT ? 0 : cx, NULL, NULL, GetModuleHandleA(NULL), NULL)
                   : CreateWindowExA(0, "GwpA", "a", WS_OVERLAPPEDWINDOW, x, x == CW_USEDEFAULT ? 0 : x, cx, cx == CW_USEDEFAULT ? 0 : cx, NULL, NULL, GetModuleHandleA(NULL), NULL);
}
int main(int argc, char **argv)
{
    WNDCLASSA a; WNDCLASSW w; HWND h; WINDOWPLACEMENT p; int k;
    if (argc < 2 || !(g_f = fopen(argv[1], "w"))) return 2;
    fprintf(g_f, "GWPTST  host GetVersion=0x%08lx\n", (unsigned long)GetVersion());
    memset(&a, 0, sizeof a); a.lpfnWndProc = DefWindowProcA; a.hInstance = GetModuleHandleA(NULL); a.lpszClassName = "GwpA"; RegisterClassA(&a);
    memset(&w, 0, sizeof w); w.lpfnWndProc = DefWindowProcW; w.hInstance = GetModuleHandleA(NULL); w.lpszClassName = L"GwpW"; RegisterClassW(&w);
    for (k = 0; k < 4; k++) {
        h = make(k & 1 ? CW_USEDEFAULT : 40, k & 1 ? CW_USEDEFAULT : 300, k >> 1); if (!h) { fprintf(g_f, "no window, error %lu\n", (unsigned long)GetLastError()); continue; }
        say(k & 1 ? "never shown, default size" : "never shown, 40,40 300 x 300", h);
        p.length = sizeof p; GetWindowPlacement(h, &p); p.showCmd = k >= 2 ? 10 /* SW_SHOWDEFAULT */ : SW_SHOWNORMAL; SetLastError(0);
        fprintf(g_f, "  SetWindowPlacement with show %u: %d (error %lu)\n", p.showCmd, SetWindowPlacement(h, &p), (unsigned long)GetLastError());
        say("  after it", h); ShowWindow(h, SW_SHOWNORMAL); say("  shown", h); ShowWindow(h, SW_SHOWMAXIMIZED); ShowWindow(h, SW_SHOWNORMAL); say("  maximised and back", h);
        DestroyWindow(h);
        h = make(k & 1 ? CW_USEDEFAULT : 40, k & 1 ? CW_USEDEFAULT : 300, k >> 1); if (!h) continue;
        p.length = sizeof p; GetWindowPlacement(h, &p); SetRect(&p.rcNormalPosition, 0, 0, 0, 0); p.showCmd = k >= 2 ? 10 : SW_SHOWNORMAL;
        fprintf(g_f, "  with an empty rectangle, show %u: %d\n", p.showCmd, SetWindowPlacement(h, &p)); say("  after it", h); DestroyWindow(h);
    }
    fprintf(g_f, "end\n"); fclose(g_f); return 0;
}
