/*
 * shimapi345.c - RetroExtender shim, batch 345: the next window of a program comes to the front on Windows NT 3.x
 * by the Retro Driver Consortium (initial development: ages2001)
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

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
DWORD rexsh_parent(void);                                /* shimapi63.c */
#define SW_SHOWDEFAULT345 10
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
/* A new program comes up in front of the one it was started from.  NT 3.x gives the foreground to the first visible window a process
 * makes and to no other: Windows XP's Calculator makes an edit field for itself first, and stood behind Program Manager with a
 * grey title, as Character Map did.  Later systems give it to whatever window comes, as long as the user stays where he was.  So
 * the first window that is shown while the program that started this one (or Program Manager, File Manager, a command window) is
 * still in front gets the foreground. */
static int start345(HWND h)
{
    static int st; typedef BOOL (WINAPI *P)(HWND); P f; HWND w; DWORD pid = 0; char c[24]; STARTUPINFOA si;
    if (st) return 0;
    st = 1; w = GetForegroundWindow(); c[0] = 0;
    memset(&si, 0, sizeof si); GetStartupInfoA(&si);
    if ((si.dwFlags & STARTF_USESHOWWINDOW) && si.wShowWindow != SW_SHOWNORMAL && si.wShowWindow != SW_SHOWMAXIMIZED && si.wShowWindow != SW_SHOW && si.wShowWindow != SW_SHOWDEFAULT345) { rexsh_trace("the first window is not to be in front", "", (DWORD)(ULONG_PTR)h, si.wShowWindow); return 0; }      /* (it was asked to stay behind) */
    if (w == h) { rexsh_trace("the first window is in front", "", (DWORD)(ULONG_PTR)h, 0); return 0; }
    if (w && !ours345(w)) {
        GetWindowThreadProcessId(w, &pid); GetClassNameA(w, c, sizeof c);
        if (pid != rexsh_parent() && lstrcmpiA(c, "Progman") && lstrcmpiA(c, "WFS_Frame") && lstrcmpiA(c, "ConsoleWindowClass")) { rexsh_trace("the first window stays behind", c, (DWORD)(ULONG_PTR)h, (DWORD)(ULONG_PTR)w); return 0; }
    }
    f = (P)rexl_proc("USER32.DLL", "SetForegroundWindow");
    if (f) f(h);
    rexsh_trace("the program's first window to the front", c, (DWORD)(ULONG_PTR)h, (DWORD)(ULONG_PTR)w);
    return 1;
}
/* a window was shown; act: in a way that activates it */
void rexsh_front_shown(HWND h, int act)
{
    typedef BOOL (WINAPI *P)(HWND); P f; HWND w;
    if (!nt3x345() || !h) return;
    if (act && (GetWindowLongA(h, GWL_STYLE) & (WS_CHILD | WS_VISIBLE)) == WS_VISIBLE && IsWindowEnabled(h) && !(GetWindowLongA(h, GWL_EXSTYLE) & 0x80 /* WS_EX_TOOLWINDOW */) && start345(h)) return;
    if (!g_left345) return;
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
void rexsh_front_new(HWND h) { rexsh_front_shown(h, 1); }
/* A game asks its first question while its window is still coming up.  NT 3.x hands the foreground to a new program a moment
 * later than it asks for it, and to its first window: the main one, disabled as it is, and the dialog stands there with a grey
 * title and hears no key (Spider and Hearts of Windows XP on NT 3.1).  For twenty seconds after a dialog came up the thread
 * looks whether its active window is a disabled one with a dialog in front, and makes that active. */
static DWORD volatile g_dlg345;
typedef struct { HWND own, hit; } OV345;
static BOOL CALLBACK ov345(HWND w, LPARAM l)
{
    OV345 *o = (OV345 *)l; HWND q = w;
    if (!IsWindowVisible(w) || !IsWindowEnabled(w)) return TRUE;
    while ((q = GetWindow(q, GW_OWNER)) != NULL) if (q == o->own) { o->hit = w; return FALSE; }
    return TRUE;
}
/* the dialog that waits in front of this disabled window (GetLastActivePopup names the window itself once it was active after the dialog) */
static HWND over345(HWND a)
{
    OV345 o;
    if (!a || !ours345(a) || IsWindowEnabled(a)) return NULL;
    o.hit = GetLastActivePopup(a); if (o.hit && o.hit != a && IsWindowVisible(o.hit) && IsWindowEnabled(o.hit)) return o.hit;
    o.own = a; o.hit = NULL; EnumThreadWindows(GetCurrentThreadId(), ov345, (LPARAM)&o);
    return o.hit;
}
static void CALLBACK timer345(HWND w, UINT m, UINT_PTR id, DWORD t)
{
    HWND p; (void)w; (void)m; (void)t;
    if ((p = over345(GetForegroundWindow())) != NULL) {      /* (Hearts: the thread took its dialog for the active window, the system the main one - both titles were grey) */
        typedef BOOL (WINAPI *P)(HWND); static P f;
        if (!f) f = (P)rexl_proc("USER32.DLL", "SetForegroundWindow");
        if (f) f(p);
        if (GetActiveWindow() != p) SetActiveWindow(p);
        rexsh_trace("the dialog in front of a disabled window is active again", "", (DWORD)(ULONG_PTR)p, (DWORD)(ULONG_PTR)GetForegroundWindow());
    } else if ((p = over345(GetActiveWindow())) != NULL) SetActiveWindow(p);
    if (GetTickCount() - g_dlg345 > 20000) KillTimer(NULL, id);
}
void rexsh_front_dialog(HWND h)
{
    if (!nt3x345() || !h || (GetWindowLongA(h, GWL_STYLE) & WS_CHILD) || !GetWindow(h, GW_OWNER)) return;
    g_dlg345 = GetTickCount(); SetTimer(NULL, 0, 250, (TIMERPROC)timer345);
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
