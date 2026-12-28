/*
 * shimapi363.c - REXSHIM batch 363: the first ShowWindow of a window that was
 *                created maximized or minimized, on Windows NT 3.1
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * A window made without WS_VISIBLE is owed one WM_SIZE and one WM_MOVE: they
 * come at the end of its first ShowWindow.  NT 3.1 forgets them when that
 * call is SW_SHOWMAXIMIZED for a window that is maximized already (or
 * minimizes one that is minimized) and sends them at the next SW_HIDE instead
 * (src/test/sh1test.c, NT 3.1 beside Wine 10).
 *
 * Excel 2007 makes its main window that way and puts ribbon, sheet and status
 * bar in their places at that WM_SIZE: its window stayed white, everything in
 * it 0 pixels wide.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#define REXAPI
#define P_SHOWN363 "RexShown"
int rexsh_front_left(HWND h); void rexsh_front_gone(void), rexsh_front_shown(HWND h, int act);      /* shimapi345.c: the next window comes to the front */
void rexsh_firstbase(HWND h);                                                            /* shimapi368.c: nothing of the old screen in it */
void rexsh_prebase(HWND h);

REXAPI BOOL WINAPI rex_ShowWindow(HWND h, int cmd)
{
    BOOL was; int owed = 0, left = 0; RECT c; POINT o; DWORD v = GetVersion();
    if (cmd == SW_HIDE) left = rexsh_front_left(h);
    if (cmd != SW_HIDE && LOWORD(v) == 0x0A03 && IsWindow(h) && !(GetWindowLongA(h, GWL_STYLE) & (WS_CHILD | WS_VISIBLE)) && !GetPropA(h, P_SHOWN363)) {
        if (cmd == SW_SHOWMAXIMIZED && IsZoomed(h)) owed = 1 + SIZE_MAXIMIZED;
        else if ((cmd == SW_SHOWMINIMIZED || cmd == SW_MINIMIZE || cmd == SW_SHOWMINNOACTIVE) && IsIconic(h)) owed = 1 + SIZE_MINIMIZED;
    }
    if (cmd != SW_HIDE) rexsh_prebase(h);
    was = ShowWindow(h, cmd);
    if (cmd != SW_HIDE) rexsh_firstbase(h);
    if (left) rexsh_front_gone(); else if (cmd != SW_HIDE) rexsh_front_shown(h, cmd != SW_SHOWNOACTIVATE && cmd != SW_SHOWNA && cmd != SW_SHOWMINNOACTIVE && cmd != SW_MINIMIZE && cmd != SW_SHOWMINIMIZED);
    if (cmd != SW_HIDE && !(GetWindowLongA(h, GWL_STYLE) & WS_CHILD) && IsWindow(h) && !GetPropA(h, P_SHOWN363)) SetPropA(h, P_SHOWN363, (HANDLE)1);
    if (owed && IsWindow(h) && GetClientRect(h, &c)) {
        o.x = o.y = 0; ClientToScreen(h, &o);
        SendMessageA(h, WM_SIZE, (WPARAM)(owed - 1), MAKELPARAM((WORD)c.right, (WORD)c.bottom));
        if (IsWindow(h)) SendMessageA(h, WM_MOVE, 0, MAKELPARAM((WORD)o.x, (WORD)o.y));
    }
    return was;
}
