/*
 * winlist.c - guest probe: every top-level window on the desktop
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   WINLIST [-N] [CLASS-PART]      writes WINLIST.TXT to the current directory
 *
 * -N: N lists, one a second, to see what changes while a program starts (start
 * it minimized before that program).
 * One line per top-level window (EnumWindows): handle, owner, visible /
 * enabled / minimised, style and extended style, rectangle, class, title -
 * and, for windows whose class name contains CLASS-PART (default: all), the
 * children, to any depth.  Answers "was that dialog created, where is it, and why
 * can it not be seen?" without a debugger.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static FILE *out; static int film;
static const char *want = "";

static void say(const char *fmt, ...)
{
    char b[700]; va_list a;
    va_start(a, fmt); vsprintf(b, fmt, a); va_end(a);
    if (!film) fputs(b, stdout);
    if (out) fputs(b, out);
}
static void line(HWND h, int depth)
{
    char cls[80], title[120]; RECT r; DWORD pid = 0;
    cls[0] = title[0] = 0;
    GetClassNameA(h, cls, sizeof cls); GetWindowTextA(h, title, sizeof title);
    GetWindowRect(h, &r); GetWindowThreadProcessId(h, &pid);
    say("%*s%08lX own=%08lX pid=%lX %c%c%c st=%08lX ex=%08lX (%ld,%ld)-(%ld,%ld) %ldx%ld [%s] \"%.60s\"\n", depth * 2, "",
        (DWORD)h, (DWORD)GetWindow(h, GW_OWNER), pid, IsWindowVisible(h) ? 'V' : '-', IsWindowEnabled(h) ? 'E' : '-',
        IsIconic(h) ? 'I' : '-', (DWORD)GetWindowLongA(h, GWL_STYLE), (DWORD)GetWindowLongA(h, GWL_EXSTYLE),
        r.left, r.top, r.right, r.bottom, r.right - r.left, r.bottom - r.top, cls, title);
    if (film && !depth && IsWindowVisible(h)) {                  /* what the windows above it leave of it */
        HDC dc = GetWindowDC(h); RECT c; int k = dc ? GetClipBox(dc, &c) : 0; if (dc) ReleaseDC(h, dc);
        say("      seen: %s (%ld,%ld)-(%ld,%ld)\n", k == NULLREGION ? "nothing" : k == SIMPLEREGION ? "a rectangle" : "in parts", c.left + r.left, c.top + r.top, c.right + r.left, c.bottom + r.top);
    }
}
/* the children of one window, and theirs (a wizard's pages are dialogs inside a dialog) */
static void kids(HWND parent, int depth)
{
    HWND c;
    if (depth > 5) return;
    for (c = GetWindow(parent, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT)) { line(c, depth); kids(c, depth + 1); }
}
static BOOL CALLBACK top(HWND h, LPARAM lp)
{
    char cls[80]; (void)lp;
    cls[0] = 0; GetClassNameA(h, cls, sizeof cls);
    line(h, 0);
    if (!want[0] || strstr(cls, want)) kids(h, 1);
    return TRUE;
}
int main(int argc, char **argv)
{
    if (argc > 1 && argv[1][0] == '-') { film = atoi(argv[1] + 1); argc--; argv++; }
    if (argc > 1) want = argv[1];
    out = fopen("WINLIST.TXT", "w");
    for (; film; film--) {
        say("\n--- %lu  foreground %08lX\n", GetTickCount(), (DWORD)GetForegroundWindow());
        EnumWindows(top, 0); if (out) fflush(out);
        Sleep(1000);
        if (film == 1) return 0;
    }
    say("screen %dx%d  foreground %08lX  active-focus n/a\n", GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN),
        (DWORD)GetForegroundWindow());
    EnumWindows(top, 0);
    if (out) fclose(out);
    return 0;
}
