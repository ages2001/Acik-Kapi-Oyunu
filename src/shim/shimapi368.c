/*
 * shimapi368.c - REXSHIM batch 368: a window with a title bar of its own does
 *                not show what was on the screen before, on Windows NT 3.x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001.  GPL-2.0, see the file COPYING.
 *
 * Chrome, Electron (Visual Studio Code) and others make their title bar a part
 * of the client area (WM_NCCALCSIZE), answer WM_ERASEBKGND without erasing and
 * paint when their first picture is ready, which takes seconds.  Until then a
 * system that composes the screen shows an empty window in the colour of the
 * class.  Without composition nobody paints there: the window of VS Code
 * showed Program Manager's icons, and above them the title bar that NT 3.1 had
 * drawn before the window took that room (seen on NT 3.1).
 *
 * So when such a window has become visible, or has just changed its frame, what
 * still waits to be painted is filled with the brush of its class (black when
 * it has none): the whole client area once for each window, a part of it - the
 * room of the title bar, taken in later - whenever there is one.  The region
 * counts, not its rectangle: a ring round an area that stays valid has the
 * same rectangle as the whole (measured on NT 3.1).
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#define P_BASE368 "RexBase"

static int nt3x368(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3; }
void rexsh_firstbase(HWND h)
{
    LONG st, br; RECT w, c; POINT o; HDC dc; HBRUSH b; HRGN u, a; int k, all; DWORD e = GetLastError();
    if (!nt3x368() || !IsWindow(h)) return;
    st = GetWindowLongA(h, GWL_STYLE);
    if ((st & (WS_CAPTION | WS_VISIBLE | WS_CHILD | WS_MINIMIZE)) != (WS_CAPTION | WS_VISIBLE)) { SetLastError(e); return; }
    if (GetWindowThreadProcessId(h, NULL) != GetCurrentThreadId() || !GetWindowRect(h, &w) || !GetClientRect(h, &c)) { SetLastError(e); return; }
    o.x = o.y = 0; ClientToScreen(h, &o);
    if (o.y - w.top >= GetSystemMetrics(SM_CYFRAME) + GetSystemMetrics(SM_CYCAPTION) / 2) { SetLastError(e); return; }       /* (as in shimapi80.c, owncap80) */
    u = CreateRectRgn(0, 0, 0, 0); a = CreateRectRgnIndirect(&c); k = u && a ? GetUpdateRgn(h, u, FALSE) : ERROR;
    all = k != ERROR && k != NULLREGION && CombineRgn(a, a, u, RGN_DIFF) == NULLREGION;
    if (a) DeleteObject(a);
    if (k == ERROR || k == NULLREGION || (all && GetPropA(h, P_BASE368))) { if (u) DeleteObject(u); SetLastError(e); return; }      /* nothing waits, or it had its colour already */
    if (all) SetPropA(h, P_BASE368, (HANDLE)1);
    br = (LONG)GetClassLongA(h, -10 /* GCL_HBRBACKGROUND */);
    b = br > 0 && br <= 32 ? CreateSolidBrush(GetSysColor((int)br - 1)) : (HBRUSH)br;
    dc = GetDC(h);
    if (dc) { SelectClipRgn(dc, u); FillRect(dc, &c, b ? b : (HBRUSH)GetStockObject(BLACK_BRUSH)); SelectClipRgn(dc, NULL); ReleaseDC(h, dc); }
    DeleteObject(u);
    if (b && b != (HBRUSH)br) DeleteObject(b);
    SetLastError(e);
}
