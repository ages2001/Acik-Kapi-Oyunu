/*
 * viewtest.c - RetroExtender guest probe: the mouse and the sizes in a full-screen mode that is not the screen's (batch 401)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *     VIEWTEST.EXE OUT [WIDTH HEIGHT]        (800 600; to be started through REXLDR)
 *
 * Sets the mode with DirectDraw, puts the pointer to places of it and asks for it
 * again by GetCursorPos, by the mouse message and by GetMessagePos; asks for the
 * size of the screen and of the window; restores the mode and asks once more.
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <ddraw.h>
static FILE *f; static int bad, n; static POINT g_m; static int g_got;
static void ck(const char *what, long a, long b, long x, long y) { int ok = a == x && b == y; n++; if (!ok) bad++; fprintf(f, "%-34s %5ld,%-5ld %5ld,%-5ld %s\n", what, a, b, x, y, ok ? "ok" : "WRONG"); }
static LRESULT CALLBACK wp(HWND w, UINT m, WPARAM a, LPARAM l) { if (m == WM_MOUSEMOVE) { g_m.x = (short)LOWORD(l); g_m.y = (short)HIWORD(l); g_got = 1; } return DefWindowProcA(w, m, a, l); }
static void pump(DWORD ms) { MSG m; DWORD t = GetTickCount(); do { while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m); Sleep(5); } while (GetTickCount() - t < ms); }
int main(int c, char **v)
{
    typedef HRESULT (WINAPI *PC)(GUID *, LPDIRECTDRAW *, IUnknown *);
    WNDCLASSA k; HWND w; HMODULE d; PC mk; LPDIRECTDRAW dd = NULL; int W = c > 3 ? atoi(v[2]) : 800, H = c > 3 ? atoi(v[3]) : 600, sw, sh, i; RECT r; POINT p; DWORD q;
    static const int at[6][2] = { { 0, 0 }, { 1, 1 }, { 50, 50 }, { 33, 77 }, { 99, 98 }, { 100, 100 } };      /* percent */
    f = fopen(c > 1 ? v[1] : "VIEWTEST.TXT", "w"); if (!f) return 2;
    memset(&k, 0, sizeof k); k.lpfnWndProc = wp; k.hInstance = GetModuleHandleA(NULL); k.lpszClassName = "viewtest"; RegisterClassA(&k);
    sw = GetSystemMetrics(SM_CXSCREEN); sh = GetSystemMetrics(SM_CYSCREEN);
    fprintf(f, "VIEWTEST version %08lx, screen %d x %d, mode %d x %d\n", GetVersion(), sw, sh, W, H);
    w = CreateWindowExA(0, "viewtest", "viewtest", WS_POPUP | WS_VISIBLE, 0, 0, 200, 150, NULL, NULL, k.hInstance, NULL);
    d = LoadLibraryA("DDRAW.DLL"); mk = d ? (PC)GetProcAddress(d, "DirectDrawCreate") : NULL;
    if (!mk || mk(NULL, &dd, NULL)) { fprintf(f, "no DirectDraw\n"); fclose(f); return 3; }
    ck("SetCooperativeLevel", IDirectDraw_SetCooperativeLevel(dd, w, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN), 0, 0, 0);
    ck("SetDisplayMode", IDirectDraw_SetDisplayMode(dd, W, H, 16), 0, 0, 0);
    pump(300);
    ck("GetSystemMetrics", GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), W, H);
    GetClientRect(w, &r); ck("GetClientRect", r.right, r.bottom, W, H); GetWindowRect(w, &r); ck("GetWindowRect", r.right - r.left, r.bottom - r.top, W, H);
    for (i = 0; i < 6; i++) {
        int x = at[i][0] * (W - 1) / 100, y = at[i][1] * (H - 1) / 100; char s[40];
        g_got = 0; SetCursorPos(x, y); GetCursorPos(&p); sprintf(s, "SetCursorPos, GetCursorPos %d", i); ck(s, p.x, p.y, x, y);
        pump(150); GetCursorPos(&p); ck("  again, later", p.x, p.y, x, y);
        if (g_got) { ck("  WM_MOUSEMOVE", g_m.x, g_m.y, x, y); q = GetMessagePos(); ck("  GetMessagePos", (short)LOWORD(q), (short)HIWORD(q), x, y); } else fprintf(f, "  (no mouse message)\n");
        p.x = x; p.y = y; ck("  WindowFromPoint is the window", WindowFromPoint(p) == w, 0, 1, 0);
    }
    /* moved by the hand: never outside of the mode, and the last point can be reached */
    SetRect(&r, W / 2, H / 2, W, H); ClipCursor(&r); SetCursorPos(0, 0); pump(50); GetCursorPos(&p); fprintf(f, "ClipCursor to the lower right quarter, pointer sent to 0,0: %ld,%ld\n", p.x, p.y); n++; if (p.x < W / 2 - 2 || p.y < H / 2 - 2) { bad++; fprintf(f, "  WRONG\n"); }
    ClipCursor(NULL);
    ck("RestoreDisplayMode", IDirectDraw_RestoreDisplayMode(dd), 0, 0, 0); ck("SetCooperativeLevel normal", IDirectDraw_SetCooperativeLevel(dd, w, DDSCL_NORMAL), 0, 0, 0); pump(100);
    ck("GetSystemMetrics afterwards", GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), sw, sh);
    SetCursorPos(sw / 3, sh / 3); GetCursorPos(&p); ck("SetCursorPos afterwards", p.x, p.y, sw / 3, sh / 3);
    IDirectDraw_Release(dd);
    fprintf(f, "%d questions, %d wrong\n", n, bad); fclose(f); return bad != 0;
}
