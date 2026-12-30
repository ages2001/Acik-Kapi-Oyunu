/*
 * shimapi406.c - RetroExtender shim, batch 406: DragDetect on Windows NT 3.x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * NT 3.1's DragDetect waits in the window server: as long as no message of
 * the mouse is there it calls the server's own WaitMessage, and that one
 * returns at once when anything else is waiting for the thread - a paint, a
 * timer.  It never lets go of the server's lock then, so the button that is
 * let go cannot come in, and the keyboard and the mouse of the whole system
 * stand still until a restart (measured with Eclipse, which calls it for
 * every press of a button: the thread of CSRSS in winsrv.dll, 100 % busy).
 *
 * Here the wait is one of the program itself, which leaves the server free.
 */
#include <windows.h>
#include "rex.h"
int WINAPI rex_GetSystemMetrics(int i);                       /* shimapi19.c: NT 3.1 reads past its table */

#ifndef SM_CXDRAG
#define SM_CXDRAG 68
#define SM_CYDRAG 69
#endif

BOOL WINAPI rex406_DragDetect(HWND h, POINT at)
{
    MSG m; RECT r; int cx = rex_GetSystemMetrics(SM_CXDRAG), cy = rex_GetSystemMetrics(SM_CYDRAG), idle = 0;
    if (!IsWindow(h)) { SetLastError(ERROR_INVALID_WINDOW_HANDLE); return FALSE; }
    if (cx <= 0) cx = 4;                                       /* (Windows 95's; NT 3.x has no such value) */
    if (cy <= 0) cy = 4;
    SetRect(&r, at.x - cx, at.y - cy, at.x + cx + 1, at.y + cy + 1);
    SetCapture(h);
    for (;;) {
        while (PeekMessageW(&m, NULL, WM_MOUSEFIRST, WM_MOUSELAST, PM_REMOVE)) {
            idle = 0;
            if (m.message == WM_LBUTTONUP || m.message == WM_RBUTTONUP || m.message == WM_MBUTTONUP) { ReleaseCapture(); return FALSE; }
            if (m.message == WM_MOUSEMOVE && !PtInRect(&r, m.pt)) { ReleaseCapture(); return TRUE; }
        }
        if (PeekMessageW(&m, NULL, WM_KEYDOWN, WM_KEYDOWN, PM_NOREMOVE) && m.wParam == VK_ESCAPE) {
            PeekMessageW(&m, NULL, WM_KEYDOWN, WM_KEYDOWN, PM_REMOVE); ReleaseCapture(); return FALSE;
        }
        if (GetCapture() != h) return FALSE;                    /* taken away: no drag */
        /* the button is up, and no message says so (it went to another window) */
        if (!((GetAsyncKeyState(VK_LBUTTON) | GetAsyncKeyState(VK_RBUTTON) | GetAsyncKeyState(VK_MBUTTON)) & 0x8000)) { if (++idle > 5) { ReleaseCapture(); return FALSE; } } else idle = 0;
        MsgWaitForMultipleObjects(0, NULL, FALSE, 20, QS_MOUSE);
    }
}
