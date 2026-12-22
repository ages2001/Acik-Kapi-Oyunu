/*
 * shimapi119.c - RetroExtender shim, batch 119: what WPF asks the system for
 * by ages2001
 *
 *   NtSecureConnectPort (Windows 2000)   connects to a local procedure call port
 *       and lets the kernel check who has made it: NtConnectPort, which every NT
 *       has, with one argument more, the SID the server's process must run under.
 *       Before Windows 2000 nobody can tell a client that.  So with a SID the
 *       answer is the one for "the server is somebody else" - no connection that
 *       was not checked is passed off as a checked one - and without a SID it is
 *       NtConnectPort.
 *       Measured on NT 3.1: every WPF program ended at its first text, "Unable to
 *       find an entry point named 'NtSecureConnectPort'" (its font cache asks the
 *       service FontCache3.0.0.0 for the shared cache, which must run as
 *       LocalService).  With this answer WPF makes the cache in its own process, as
 *       it does everywhere when the service cannot be had
 *       (MS.Internal.FontCache.CacheManager.GetServerCache, read in its IL).
 *   WTSRegisterSessionNotification WTSUnRegisterSessionNotification (Windows XP)
 *       WM_WTSSESSION_CHANGE for a window when its session is connected, taken away,
 *       locked.  The systems without them have one session that is always there: the
 *       window is noted and hears nothing, except that nobody tells it of a locked
 *       workstation (open).  WPF registers every window that is transparent for each
 *       pixel - its menus and tool tips.
 *   WindowFromPhysicalPoint (Windows Vista)   points are not scaled before Vista:
 *       WindowFromPoint.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#ifndef REXAPI
#define REXAPI
#endif

typedef LONG (WINAPI *NSCP119)(PHANDLE, PVOID, PVOID, PVOID, PSID, PVOID, PULONG, PVOID, PULONG);
typedef LONG (WINAPI *NCP119)(PHANDLE, PVOID, PVOID, PVOID, PVOID, PULONG, PVOID, PULONG);
REXAPI LONG WINAPI rex_NtSecureConnectPort(PHANDLE port, PVOID name, PVOID qos, PVOID view, PSID sid, PVOID sview, PULONG maxlen, PVOID info, PULONG infolen)
{
    NSCP119 f = (NSCP119)rexl_proc("NTDLL.DLL", "NtSecureConnectPort"); NCP119 c;
    if (f) return f(port, name, qos, view, sid, sview, maxlen, info, infolen);
    c = (GetVersion() & 0x80000000UL) ? NULL : (NCP119)rexl_proc("NTDLL.DLL", "NtConnectPort");
    if (!c) return (LONG)0xC0000002L;                                                 /* STATUS_NOT_IMPLEMENTED */
    if (sid) { rexsh_trace("NtSecureConnectPort: this system cannot say who the server is", "", 0, 0); return (LONG)0xC00002A0L; }        /* STATUS_SERVER_SID_MISMATCH */
    return c(port, name, qos, view, sview, maxlen, info, infolen);
}

/* ---- one session ------------------------------------------------------------- */
#define SESS_MAX119 256
static HWND g_sw119[SESS_MAX119]; static int g_ns119; static CRITICAL_SECTION g_scs119; static LONG g_sci119;
REXAPI BOOL WINAPI rex_WTSRegisterSessionNotification(HWND w, DWORD flags)
{
    typedef BOOL (WINAPI *P)(HWND, DWORD); P f = (P)rexl_proc("WTSAPI32.DLL", "WTSRegisterSessionNotification"); BOOL ok = FALSE;
    if (f) return f(w, flags);
    if (flags > 1) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (!IsWindow(w)) { SetLastError(ERROR_INVALID_WINDOW_HANDLE); return FALSE; }
    rexl_cs_once(&g_sci119, &g_scs119); EnterCriticalSection(&g_scs119);
    if (g_ns119 == SESS_MAX119) { int i, k = 0; for (i = 0; i < g_ns119; i++) if (IsWindow(g_sw119[i])) g_sw119[k++] = g_sw119[i]; g_ns119 = k; }
    if (g_ns119 < SESS_MAX119) { g_sw119[g_ns119++] = w; ok = TRUE; }
    LeaveCriticalSection(&g_scs119);
    if (!ok) SetLastError(ERROR_NOT_ENOUGH_MEMORY);
    return ok;
}
REXAPI BOOL WINAPI rex_WTSUnRegisterSessionNotification(HWND w)
{
    typedef BOOL (WINAPI *P)(HWND); P f = (P)rexl_proc("WTSAPI32.DLL", "WTSUnRegisterSessionNotification"); int i; BOOL ok = FALSE;
    if (f) return f(w);
    rexl_cs_once(&g_sci119, &g_scs119); EnterCriticalSection(&g_scs119);
    for (i = 0; i < g_ns119; i++) if (g_sw119[i] == w) { g_sw119[i] = g_sw119[--g_ns119]; ok = TRUE; break; }
    LeaveCriticalSection(&g_scs119);
    if (!ok) SetLastError(ERROR_INVALID_WINDOW_HANDLE);
    return ok;
}
REXAPI HWND WINAPI rex_WindowFromPhysicalPoint(POINT p)
{
    typedef HWND (WINAPI *P)(POINT); P f = (P)rexl_proc("USER32.DLL", "WindowFromPhysicalPoint");
    return f ? f(p) : WindowFromPoint(p);
}
