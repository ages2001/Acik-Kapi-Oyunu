/*
 * shimapi512.c - RetroExtender shim, batch 512: which line of a list box is
 *                under a point
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * LB_ITEMFROMPOINT is Windows 95's and NT 4.0's.  The list box of Windows
 * NT 3.51 does not know it and answers 0, which means "line 0, and the point is
 * on it": every click into a list of Java's AWT marked the first line (seen
 * with Java 21); .NET's ListBox.IndexFromPoint asks the same.
 *
 * The answer comes from the list box's own lines (LB_GETTOPINDEX and
 * LB_GETITEMRECT).  Low word: the line, the nearest one when the point is on
 * none; high word: 1 when it is on none.  A list without lines: 0x1FFFF, as
 * Windows NT answers.  The system's own list box is asked once whether it has
 * the message, so a later one keeps its own answers.
 */
#include <windows.h>
#include "rex.h"

#define RX_LB_ITEMFROMPOINT 0x01A9

static int has512(void)
{
    static int st = -1;
    if (st < 0) {
        HWND l = CreateWindowA("LISTBOX", "", WS_POPUP | LBS_NOINTEGRALHEIGHT, 0, 0, 100, 200, NULL, NULL, GetModuleHandleA(NULL), NULL); int h;
        if (!l) return 1;                                       /* not known: leave the system's answer */
        SendMessageA(l, LB_ADDSTRING, 0, (LPARAM)"a"); SendMessageA(l, LB_ADDSTRING, 0, (LPARAM)"b");
        h = (int)SendMessageA(l, LB_GETITEMHEIGHT, 0, 0);
        st = SendMessageA(l, RX_LB_ITEMFROMPOINT, 0, MAKELPARAM(2, h + h / 2)) == 1;
        DestroyWindow(l);
    }
    return st;
}
/* a list box, a combo box's list, or a class made from one ("WindowsForms10.LISTBOX.app...", "TListBox", "ThunderRT6ListBox") */
static int list512(HWND h)
{
    char c[80]; int i;
    c[0] = 0; if (!GetClassNameA(h, c, sizeof c)) return 0;
    CharUpperA(c);
    for (i = 0; c[i]; i++) if (c[i] == 'L' && ((c[i + 1] == 'I' && c[i + 2] == 'S' && c[i + 3] == 'T' && c[i + 4] == 'B' && c[i + 5] == 'O' && c[i + 6] == 'X') || (i >= 5 && c[i + 1] == 'B' && c[i + 2] == 'O' && c[i + 3] == 'X' && c[i - 1] == 'O'))) return 1;
    return 0;
}
/* called for LB_ITEMFROMPOINT (shimapi22.c, Windows below 4.0); 1: answered */
int rexsh_listpoint(HWND h, LPARAM l, LRESULT *r)
{
    POINT p; RECT c, t; int i, n, on = 1, multi;
    if (has512() || !list512(h) || !GetClientRect(h, &c)) return 0;
    n = (int)SendMessageA(h, LB_GETCOUNT, 0, 0);
    if (n <= 0) { *r = 0x1FFFF; return 1; }
    p.x = (short)LOWORD(l); p.y = (short)HIWORD(l);
    if (!PtInRect(&c, p)) {                                     /* outside: the nearest place inside */
        on = 0;
        if (p.x >= c.right) p.x = c.right - 1;
        if (p.x < 0) p.x = 0;
        if (p.y >= c.bottom) p.y = c.bottom - 1;
        if (p.y < 0) p.y = 0;
    }
    multi = (GetWindowLongA(h, GWL_STYLE) & LBS_MULTICOLUMN) != 0;
    i = (int)SendMessageA(h, LB_GETTOPINDEX, 0, 0); if (i < 0) i = 0;
    for (; i < n; i++) {
        if (SendMessageA(h, LB_GETITEMRECT, (WPARAM)i, (LPARAM)&t) == LB_ERR) break;
        if (!multi) { t.left = c.left; t.right = c.right; }     /* (a wide line that is scrolled) */
        if (PtInRect(&t, p)) { *r = MAKELONG(i, on ? 0 : 1); return 1; }
        if (multi ? t.left >= c.right : t.top >= c.bottom) break;
    }
    *r = MAKELONG(n - 1, 1);
    return 1;
}
