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
 * still waits to be painted is filled with the brush of its class (the window
 * colour when it has none): the whole client area once for each window, a part of it - the
 * room of the title bar, taken in later - whenever there is one.  The region
 * counts, not its rectangle: a ring round an area that stays valid has the
 * same rectangle as the whole (measured on NT 3.1).
 *
 * A window with the system's title bar may have drawn in WM_ERASEBKGND, so it
 * cannot be filled after it was shown.  Its colour comes before that message:
 * a hook of its thread, there for the first showing only, fills the DC the
 * program is about to be given (Chrome's first window showed Program Manager
 * for ten seconds).
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#define P_BASE368 "RexBase"

static int nt3x368(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3; }
static struct { DWORD tid; HWND h; HHOOK k; int seen; } g_sh368[8];
static LONG g_lk368;
static HBRUSH brush368(HWND h, LONG *br, HBRUSH none)       /* DeleteObject() it when it is not *br */
{
    *br = (LONG)GetClassLongA(h, -10 /* GCL_HBRBACKGROUND */);
    return *br > 0 && *br <= 32 ? CreateSolidBrush(GetSysColor((int)*br - 1)) : *br ? (HBRUSH)*br : none;
}
static void fill368(HWND h, HDC dc)
{
    RECT c; LONG br; HBRUSH w = CreateSolidBrush(GetSysColor(COLOR_WINDOW)), b = brush368(h, &br, w);
    if (b && GetClientRect(h, &c)) FillRect(dc, &c, b);
    if (b && b != w && b != (HBRUSH)br) DeleteObject(b);
    if (w) DeleteObject(w);
}
static int slot368(HWND h)
{
    int i; DWORD t = GetCurrentThreadId();
    for (i = 0; i < 8; i++) if (g_sh368[i].tid == t && (!h || g_sh368[i].h == h)) return i;
    return -1;
}
static int own368(HWND h)                                   /* the title bar's room belongs to its client area */
{
    RECT w; POINT o; o.x = o.y = 0;
    return GetWindowRect(h, &w) && ClientToScreen(h, &o) && o.y - w.top < GetSystemMetrics(SM_CYFRAME) + GetSystemMetrics(SM_CYCAPTION) / 2;       /* (as in shimapi80.c, owncap80) */
}
static LRESULT CALLBACK hook368(int code, WPARAM w, LPARAM l)
{
    const LONG *m = (const LONG *)l;                                     /* CWPSTRUCT: lParam, wParam, message, hwnd */
    int i = slot368(NULL);
    if (code >= 0 && i >= 0 && m && m[2] == WM_ERASEBKGND && (HWND)m[3] == g_sh368[i].h && m[1] && !g_sh368[i].seen && !IsIconic(g_sh368[i].h) && !own368(g_sh368[i].h)) {
        g_sh368[i].seen = 1;
        fill368(g_sh368[i].h, (HDC)m[1]);
    }
    return CallNextHookEx(i >= 0 ? g_sh368[i].k : NULL, code, w, l);
}
/* before a window is shown; rexsh_firstbase() after it ends this */
void rexsh_prebase(HWND h)
{
    int i; DWORD t = GetCurrentThreadId();
    if (!nt3x368() || !IsWindow(h) || (GetWindowLongA(h, GWL_STYLE) & (WS_CAPTION | WS_VISIBLE | WS_CHILD)) != WS_CAPTION
        || GetPropA(h, P_BASE368) || GetWindowThreadProcessId(h, NULL) != t || slot368(NULL) >= 0) return;
    while (InterlockedExchange(&g_lk368, 1)) Sleep(1);
    for (i = 0; i < 8 && g_sh368[i].tid; i++) ;
    if (i < 8) g_sh368[i].tid = t;
    InterlockedExchange(&g_lk368, 0);
    if (i == 8) return;
    g_sh368[i].h = h; g_sh368[i].seen = 0;
    g_sh368[i].k = SetWindowsHookExA(WH_CALLWNDPROC, (HOOKPROC)hook368, NULL, t);
}
static void postbase(HWND h, int own)
{
    int i = slot368(h), seen; RECT c, u; HDC dc;
    if (i < 0) return;
    seen = g_sh368[i].seen;
    if (g_sh368[i].k) UnhookWindowsHookEx(g_sh368[i].k);
    g_sh368[i].k = NULL; g_sh368[i].h = NULL; InterlockedExchange((LONG *)&g_sh368[i].tid, 0);
    if (own || !IsWindow(h) || !IsWindowVisible(h) || IsIconic(h)) return;
    /* not asked to erase yet, and all of it waits: the colour is there until it is */
    if (!seen && GetClientRect(h, &c) && GetUpdateRect(h, &u, FALSE) && EqualRect(&c, &u) && (dc = GetDC(h)) != NULL) { fill368(h, dc); ReleaseDC(h, dc); seen = 1; }
    if (seen) SetPropA(h, P_BASE368, (HANDLE)2);                      /* (2: with the system's title bar - one of its own may come later) */
}
void rexsh_firstbase(HWND h)
{
    LONG st; RECT c; HDC dc; HRGN u, a; int k, all; DWORD e = GetLastError();
    if (!nt3x368()) return;
    if (!IsWindow(h)) { postbase(h, 1); return; }
    k = own368(h); postbase(h, k);
    st = GetWindowLongA(h, GWL_STYLE);
    if ((st & (WS_CAPTION | WS_VISIBLE | WS_CHILD | WS_MINIMIZE)) != (WS_CAPTION | WS_VISIBLE)) { SetLastError(e); return; }
    if (GetWindowThreadProcessId(h, NULL) != GetCurrentThreadId() || !k || !GetClientRect(h, &c)) { SetLastError(e); return; }
    u = CreateRectRgn(0, 0, 0, 0); a = CreateRectRgnIndirect(&c); k = u && a ? GetUpdateRgn(h, u, FALSE) : ERROR;
    all = k != ERROR && k != NULLREGION && CombineRgn(a, a, u, RGN_DIFF) == NULLREGION;
    if (a) DeleteObject(a);
    if (k == ERROR || k == NULLREGION || (all && GetPropA(h, P_BASE368) == (HANDLE)1)) { if (u) DeleteObject(u); SetLastError(e); return; }      /* nothing waits, or it had its colour already */
    if (all) SetPropA(h, P_BASE368, (HANDLE)1);
    dc = GetDC(h);
    if (dc) { SelectClipRgn(dc, u); fill368(h, dc); SelectClipRgn(dc, NULL); ReleaseDC(h, dc); }
    DeleteObject(u);
    SetLastError(e);
}
