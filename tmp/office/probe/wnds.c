/* WNDS [all] : the windows of the test machine: handle, process, place, style, class, text -> D:\T1\WNDS.TXT */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static FILE *f; static int all;
static void one(HWND h, int d)
{
    char c[64], t[256], *p; RECT r; DWORD pid = 0, tid; c[0] = t[0] = 0;
    GetClassNameA(h, c, sizeof c); GetWindowRect(h, &r); tid = GetWindowThreadProcessId(h, &pid);
    if (!all && !IsWindowVisible(h) && !d && r.right - r.left <= 0) return;
    GetWindowTextA(h, t, sizeof t); for (p = t; *p; p++) if ((BYTE)*p < 32) *p = '|';
    fprintf(f, "%*s%08lx pid %lu tid %lu %s%s (%ld,%ld)-(%ld,%ld) st %08lx ex %08lx own %08lx id %ld [%s] \"%s\"\n", d * 2, "", (DWORD)h, pid, tid, IsWindowVisible(h) ? "V" : "-", IsWindowEnabled(h) ? "E" : "-",
            r.left, r.top, r.right, r.bottom, GetWindowLongA(h, GWL_STYLE), GetWindowLongA(h, GWL_EXSTYLE), (DWORD)GetWindow(h, GW_OWNER), GetWindowLongA(h, GWL_ID), c, t);
}
static void tree(HWND h, int d) { HWND k; one(h, d); if (d < 8) for (k = GetWindow(h, GW_CHILD); k; k = GetWindow(k, GW_HWNDNEXT)) tree(k, d + 1); }
static BOOL WINAPI top(HWND h, LPARAM l) { DWORD pid = 0; GetWindowThreadProcessId(h, &pid); if (l && pid != (DWORD)l) return TRUE; tree(h, 0); return TRUE; }
int main(int c, char **v)
{
    DWORD pid = 0; f = fopen("D:\\T1\\WNDS.TXT", "w"); if (!f) return 1;
    if (c > 1) { pid = atol(v[1]); all = 1; }
    fprintf(f, "foreground %08lx, screen %d x %d\n", (DWORD)GetForegroundWindow(), GetSystemMetrics(0), GetSystemMetrics(1));
    EnumWindows(top, (LPARAM)pid); fclose(f); return 0;
}
