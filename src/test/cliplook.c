/*
 * cliplook.c - may the controls of another program's dialog draw everywhere, and is something of them still to be drawn?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   CLIPLOOK FILE SECONDS TITLE-PART      started minimised before that program; looks every ten seconds, says what it does not like
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static const char *part; static HWND hit;
static BOOL CALLBACK top(HWND h, LPARAM l) { char t[200]; (void)l; if (IsWindowVisible(h) && GetWindowTextA(h, t, sizeof t) && strstr(t, part)) { hit = h; return FALSE; } return TRUE; }
static void one(FILE *o, HWND h, DWORD t)
{
    HDC dc; RECT a, u, b; int x, y, no = 0, all = 0, y0 = 9999, y1 = -1, up; char c[40], s[60]; POINT p; HWND w;
    GetClientRect(h, &a); up = GetUpdateRect(h, &u, FALSE); if (!up) SetRectEmpty(&u); dc = GetDC(h); if (!dc) return; GetClipBox(dc, &b);
    for (y = 1; y < a.bottom; y += 2) for (x = 1; x < a.right; x += 8) { p.x = x; p.y = y; ClientToScreen(h, &p); if (p.x < 0 || p.y < 0 || p.x >= GetSystemMetrics(SM_CXSCREEN) || p.y >= GetSystemMetrics(SM_CYSCREEN)) continue; w = WindowFromPoint(p); if (w != h && w != GetParent(h) && !IsChild(h, w) && GetParent(w) != GetParent(h)) continue; all++; if (!PtVisible(dc, x, y)) { no++; if (y < y0) y0 = y; if (y > y1) y1 = y; } }
    ReleaseDC(h, dc); c[0] = s[0] = 0; GetClassNameA(h, c, sizeof c); GetWindowTextA(h, s, sizeof s); GetWindowRect(h, &a);
    if (no || up) fprintf(o, "%lu %08lx [%s] \"%s\" at %ld,%ld-%ld,%ld: may not draw at %d of %d points (rows %d-%d), clip box %ld,%ld-%ld,%ld, still to be drawn %d: %ld,%ld-%ld,%ld\n", t, (DWORD)h, c, s, a.left, a.top, a.right, a.bottom, no, all, y0, y1, b.left, b.top, b.right, b.bottom, up, u.left, u.top, u.right, u.bottom);
}
static void kids(FILE *o, HWND h, DWORD t) { HWND c; for (c = GetWindow(h, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT)) if (IsWindowVisible(c)) { one(o, c, t); kids(o, c, t); } }
int main(int argc, char **argv)
{
    DWORD t0 = GetTickCount(), t; FILE *o; if (argc < 4) return 2; part = argv[3];
    while ((t = (GetTickCount() - t0) / 1000) < (DWORD)atoi(argv[2])) { hit = NULL; EnumWindows(top, 0); if ((o = fopen(argv[1], "a")) != NULL) { if (hit) { fprintf(o, "%lu dialog %08lx\n", t, (DWORD)hit); one(o, hit, t); kids(o, hit, t); } fclose(o); } Sleep(10000); }
    return 0;
}
