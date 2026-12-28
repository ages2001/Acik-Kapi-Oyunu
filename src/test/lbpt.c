/*
 * lbpt.c - guest probe: LB_ITEMFROMPOINT
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   LBPT LOG
 *
 * A list box of 20 lines, one without lines, one with columns; every line is
 * asked for in its middle, places beside the lines, and a scrolled list.
 * Windows 95 and NT 4.0 and later answer "right" everywhere by themselves.
 */
#include <windows.h>
#include <stdio.h>
#ifndef LB_ITEMFROMPOINT
#define LB_ITEMFROMPOINT 0x01A9
#endif
static FILE *f; static int bad;
static void ask(HWND l, const char *w, int x, int y, long want)
{
    long r = (long)SendMessageA(l, LB_ITEMFROMPOINT, 0, MAKELPARAM(x, y));
    if (r != want) bad++;
    fprintf(f, "%-34s %4d,%4d  %05lX %s\n", w, x, y, r, r == want ? "right" : "WRONG");
}
static void lines(HWND l, const char *w)
{
    int i, n = (int)SendMessageA(l, LB_GETCOUNT, 0, 0), ok = 0, all = 0; RECT c, t; GetClientRect(l, &c);
    for (i = 0; i < n; i++) {
        POINT p; SendMessageA(l, LB_GETITEMRECT, i, (LPARAM)&t); p.x = (t.left + t.right) / 2; p.y = (t.top + t.bottom) / 2;
        if (!PtInRect(&c, p)) continue;
        all++; if ((long)SendMessageA(l, LB_ITEMFROMPOINT, 0, MAKELPARAM(p.x, p.y)) == i) ok++;
    }
    if (ok != all || !all) bad++;
    fprintf(f, "%-34s %d of %d lines in sight\n", w, ok, all);
}
int main(int argc, char **argv)
{
    HWND t, a, b, c; int i, h; char s[20];
    f = argc > 1 ? fopen(argv[1], "w") : stdout; if (!f) f = stdout;
    t = CreateWindowA("STATIC", "LBPT", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 500, 300, NULL, NULL, GetModuleHandleA(NULL), NULL);
    a = CreateWindowA("LISTBOX", "", WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOINTEGRALHEIGHT, 0, 0, 120, 200, t, (HMENU)1, GetModuleHandleA(NULL), NULL);
    b = CreateWindowA("LISTBOX", "", WS_CHILD | WS_VISIBLE | LBS_NOINTEGRALHEIGHT, 130, 0, 120, 200, t, (HMENU)2, GetModuleHandleA(NULL), NULL);
    c = CreateWindowA("LISTBOX", "", WS_CHILD | WS_VISIBLE | WS_HSCROLL | LBS_NOINTEGRALHEIGHT | LBS_MULTICOLUMN, 260, 0, 200, 100, t, (HMENU)3, GetModuleHandleA(NULL), NULL);
    SendMessageA(c, LB_SETCOLUMNWIDTH, 60, 0);
    ask(b, "no lines", 5, 5, 0x1FFFF);
    for (i = 0; i < 20; i++) { sprintf(s, "line %d", i); SendMessageA(a, LB_ADDSTRING, 0, (LPARAM)s); SendMessageA(c, LB_ADDSTRING, 0, (LPARAM)s); if (i < 3) SendMessageA(b, LB_ADDSTRING, 0, (LPARAM)s); }
    h = (int)SendMessageA(a, LB_GETITEMHEIGHT, 0, 0); fprintf(f, "a line is %d high\n", h);
    lines(a, "one column"); lines(b, "three lines"); lines(c, "columns");
    ask(a, "above", 5, -20, 0x10000); ask(a, "left of line 2", -5, 2 * h + 2, 0x10002); ask(b, "below the last line", 5, 3 * h + 5, 0x10002);
    SendMessageA(a, LB_SETTOPINDEX, 6, 0); lines(a, "scrolled to line 6"); ask(a, "scrolled, second line in sight", 5, h + 2, 7);
    ask(t, "not a list box", 5, 5, 0);
    { long r = (long)SendDlgItemMessageA(t, 1, LB_ITEMFROMPOINT, 0, MAKELPARAM(5, 2)); if (r != 6) bad++; fprintf(f, "SendDlgItemMessage %05lX %s\n", r, r == 6 ? "right" : "WRONG"); }
    fprintf(f, "%s\n", bad ? "NOT all right" : "all right"); if (f != stdout) fclose(f);
    return bad;
}
