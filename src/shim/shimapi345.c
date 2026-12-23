/*
 * shimapi345.c - RetroExtender shim, batch 345: the next window of a program comes to the front on Windows NT 3.x
 * by ages2001
 *
 * A program closes one window and shows the next: a set-up's list of
 * warnings, then its wizard; a log-in, then the main window.  Later systems
 * let the program that had the foreground when its window went take it back.
 * Windows NT 3.x gives the foreground to the next window of whatever
 * program at once, and the new one opens behind that (seen on Windows NT 3.1:
 * the wizard of .NET 4.8's set-up behind Program Manager, after "Continue").
 *
 * So REXSHIM notes when a program's own window goes while it is in front, and
 * which window the system put there instead.  If the program shows a window
 * within the next 15 seconds and the user has not gone on to something else
 * by then - that same window is still in front -, it gets the foreground.
 * Windows: DestroyWindow, ShowWindow, SetWindowPlacement, SetWindowPos, the dialogs of shimapi25.c, and those
 * made with WS_VISIBLE (RexCtlFix, shimapi143.c).
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#define REXAPI

static DWORD volatile g_left345; static HWND volatile g_next345;
static int nt3x345(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3; }
static int ours345(HWND w) { DWORD pid = 0; if (w) GetWindowThreadProcessId(w, &pid); return w && pid == GetCurrentProcessId(); }

/* before a window goes: 1 when it is the one in front (rexsh_front_gone is to be called after it) */
int rexsh_front_left(HWND h)
{
    if (!nt3x345() || !h || (GetWindowLongA(h, GWL_STYLE) & WS_CHILD)) return 0;
    return GetForegroundWindow() == h;
}
void rexsh_front_gone(void)
{
    HWND w = GetForegroundWindow();
    if (ours345(w)) return;                                                   /* another one of this program: all is well */
    g_next345 = w; g_left345 = GetTickCount() | 1;                             /* (none yet: the server is still at it) */
}
/* A window of REXSHIM's own (the notification area) got the foreground that NT 3.x gives to the first window a new program shows,
 * SWP_NOACTIVATE or not: back to the one that had it, and the program's next window may still take it (Task Manager puts its
 * icon there before it shows itself, and stood there with a grey title). */
void rexsh_front_lent(HWND had, HWND got)
{
    if (!nt3x345() || !had || had == got || GetForegroundWindow() != got || !IsWindow(had)) return;
    SetForegroundWindow(had);
    if (!ours345(had)) { g_next345 = had; g_left345 = GetTickCount() | 1; }
}
/* a window was shown */
void rexsh_front_new(HWND h)
{
    typedef BOOL (WINAPI *P)(HWND); P f; HWND w;
    if (!g_left345 || !h) return;
    if ((GetWindowLongA(h, GWL_STYLE) & (WS_CHILD | WS_VISIBLE)) != WS_VISIBLE || !IsWindowEnabled(h)) return;
    w = GetForegroundWindow();
    if (GetTickCount() - g_left345 > 15000UL || (w && g_next345 && w != g_next345 && !ours345(w))) { g_left345 = 0; return; }        /* too late, or the user is somewhere else */
    if (ours345(w)) return;
    f = (P)rexl_proc("USER32.DLL", "SetForegroundWindow");
    if (f) f(h);
    if (GetForegroundWindow() != h) BringWindowToTop(h);
    rexsh_trace("the program's next window to the front", "", (DWORD)(ULONG_PTR)h, (DWORD)(ULONG_PTR)w);
    g_left345 = 0;
}
REXAPI BOOL WINAPI rex_DestroyWindow(HWND h)
{
    int was = rexsh_front_left(h); BOOL r = DestroyWindow(h); DWORD e = GetLastError();
    if (was && r) { rexsh_front_gone(); SetLastError(e); }
    return r;
}
/* (a wizard whose sheet is kept hidden until its first page is ready: .NET's Setup) */
REXAPI BOOL WINAPI rex_SetWindowPlacement(HWND h, const WINDOWPLACEMENT *p)
{
    BOOL r = SetWindowPlacement(h, p); DWORD e = GetLastError();
    if (r) { rexsh_front_new(h); SetLastError(e); }
    return r;
}
