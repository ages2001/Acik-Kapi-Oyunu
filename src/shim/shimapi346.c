/*
 * shimapi346.c - RetroExtender shim, batch 346: DPI awareness of processes, threads and windows
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows 10 keeps for every thread how its windows look at the resolution of
 * a monitor.  Here nothing is ever scaled, so the answer changes no picture;
 * but programs go through all kinds, one after the other, and read back which
 * one the thread has now.  .NET 4.8's WPF keeps the monitors' places once for
 * each kind: when every kind said the same, it took the second one for a
 * change of the display mode, began again without end and drew nothing.
 *
 * The handles are the ones Windows 10 gives (awareness, version, DPI, flags).
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#define REXAPI

UINT WINAPI rex_GetDpiForSystem(void);
#define GDISC346 0x40000000UL                                                        /* unaware, but GDI's text and lines sharp */
#define PROC346  0x80000000UL                                                        /* the process's own */
static DWORD volatile g_proc346, g_slot346 = 0xFFFFFFFFUL;                           /* 0: not set yet */
static LONG volatile g_once346;

static BOOL no346(DWORD e) { SetLastError(e); return FALSE; }
static DWORD sys346(void) { return 0x11 | (rex_GetDpiForSystem() << 8); }
static DWORD ctx346(HANDLE c)                                                        /* 0: none */
{
    LONG_PTR v = (LONG_PTR)c; DWORD x, a, ver, dpi, fl;
    switch (v) {
    case -1: return 0x6010;
    case -2: return sys346();
    case -3: return 0x12;
    case -4: return 0x22;
    case -5: return 0x6010 | GDISC346;
    }
    x = (DWORD)(ULONG_PTR)c; a = x & 15; ver = (x >> 4) & 15; dpi = (x >> 8) & 0x1FF; fl = x & 0xFFFE0000UL;
    if (fl & ~(GDISC346 | PROC346)) return 0;
    if (a == 0) return ver == 1 && dpi == 96 ? x : 0;
    if (fl & GDISC346) return 0;
    if (a == 1) return ver == 1 && dpi == rex_GetDpiForSystem() ? x : 0;
    if (a == 2) return (ver == 1 || ver == 2) && !dpi ? x : 0;
    return 0;
}
static DWORD slot346(void)
{
    if (g_slot346 == 0xFFFFFFFFUL) {
        if (InterlockedExchange((LONG *)&g_once346, 1) == 0) g_slot346 = TlsAlloc();
        else while (g_slot346 == 0xFFFFFFFFUL && g_once346 != 2) { static int n; if (++n > 2000) break; Sleep(1); }
    }
    return g_slot346;
}
static DWORD ofproc346(void) { return g_proc346 ? g_proc346 : sys346(); }            /* (a program sees the screen as it is: aware) */

REXAPI HANDLE WINAPI rex_GetThreadDpiAwarenessContext(void)
{
    typedef HANDLE (WINAPI *P)(void); P f = (P)rexl_proc("USER32.DLL", "GetThreadDpiAwarenessContext"); DWORD v = 0, e;
    if (f) return f();
    if (g_slot346 != 0xFFFFFFFFUL) { e = GetLastError(); v = (DWORD)(ULONG_PTR)TlsGetValue(g_slot346); SetLastError(e); }
    return (HANDLE)(ULONG_PTR)(v ? v : ofproc346());
}
REXAPI HANDLE WINAPI rex_SetThreadDpiAwarenessContext(HANDLE c)
{
    typedef HANDLE (WINAPI *P)(HANDLE); P f = (P)rexl_proc("USER32.DLL", "SetThreadDpiAwarenessContext"); DWORD x, was, s;
    if (f) return f(c);
    x = ctx346(c);
    if (!x) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    s = slot346(); if (s == 0xFFFFFFFFUL) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    was = (DWORD)(ULONG_PTR)TlsGetValue(s);
    TlsSetValue(s, (LPVOID)(ULONG_PTR)(x & PROC346 ? 0 : x));
    return (HANDLE)(ULONG_PTR)(was ? was : ofproc346() | PROC346);
}
REXAPI BOOL WINAPI rex_SetProcessDpiAwarenessContext(HANDLE c)
{
    typedef BOOL (WINAPI *P)(HANDLE); P f = (P)rexl_proc("USER32.DLL", "SetProcessDpiAwarenessContext"); DWORD x;
    if (f) return f(c);
    x = ctx346(c);
    if (!x) return no346(ERROR_INVALID_PARAMETER);
    if (InterlockedExchange((LONG *)&g_proc346, (LONG)(g_proc346 ? g_proc346 : x)) != 0) return no346(ERROR_ACCESS_DENIED);      /* once for a process */
    return TRUE;
}
REXAPI HANDLE WINAPI rex_GetDpiAwarenessContextForProcess(HANDLE h)
{
    typedef HANDLE (WINAPI *P)(HANDLE); P f = (P)rexl_proc("USER32.DLL", "GetDpiAwarenessContextForProcess");
    if (f) return f(h);
    return (HANDLE)(ULONG_PTR)(!h || h == GetCurrentProcess() ? ofproc346() : sys346());
}
/* a window has the kind of the thread that made it; which one that was is not kept: the process's */
REXAPI HANDLE WINAPI rex_GetWindowDpiAwarenessContext(HWND h)
{
    typedef HANDLE (WINAPI *P)(HWND); P f = (P)rexl_proc("USER32.DLL", "GetWindowDpiAwarenessContext"); DWORD pid = 0;
    if (f) return f(h);
    if (!IsWindow(h)) { SetLastError(ERROR_INVALID_WINDOW_HANDLE); return NULL; }
    GetWindowThreadProcessId(h, &pid);
    return (HANDLE)(ULONG_PTR)(pid == GetCurrentProcessId() ? ofproc346() : sys346());
}
REXAPI BOOL WINAPI rex_AreDpiAwarenessContextsEqual(HANDLE a, HANDLE b)
{
    typedef BOOL (WINAPI *P)(HANDLE, HANDLE); P f = (P)rexl_proc("USER32.DLL", "AreDpiAwarenessContextsEqual"); DWORD x, y;
    if (f) return f(a, b);
    x = ctx346(a); y = ctx346(b);
    return x && y && (x & ~PROC346) == (y & ~PROC346);
}
REXAPI BOOL WINAPI rex_IsValidDpiAwarenessContext(HANDLE c)
{
    typedef BOOL (WINAPI *P)(HANDLE); P f = (P)rexl_proc("USER32.DLL", "IsValidDpiAwarenessContext");
    return f ? f(c) : ctx346(c) != 0;
}
REXAPI int WINAPI rex_GetAwarenessFromDpiAwarenessContext(HANDLE c)
{
    typedef int (WINAPI *P)(HANDLE); P f = (P)rexl_proc("USER32.DLL", "GetAwarenessFromDpiAwarenessContext"); DWORD x;
    if (f) return f(c);
    x = ctx346(c);
    return x ? (int)(x & 15) : -1;                                                   /* DPI_AWARENESS_INVALID */
}
REXAPI UINT WINAPI rex_GetDpiFromDpiAwarenessContext(HANDLE c)
{
    typedef UINT (WINAPI *P)(HANDLE); P f = (P)rexl_proc("USER32.DLL", "GetDpiFromDpiAwarenessContext");
    return f ? f(c) : (ctx346(c) >> 8) & 0x1FF;                                      /* (each monitor's: 0) */
}
REXAPI BOOL WINAPI rex_SetProcessDPIAware(void)
{
    typedef BOOL (WINAPI *P)(void); P f = (P)rexl_proc("USER32.DLL", "SetProcessDPIAware");
    if (f) return f();
    if (!g_proc346) g_proc346 = sys346();
    return TRUE;
}
REXAPI BOOL WINAPI rex_IsProcessDPIAware(void)
{
    typedef BOOL (WINAPI *P)(void); P f = (P)rexl_proc("USER32.DLL", "IsProcessDPIAware");
    return f ? f() : g_proc346 && (g_proc346 & 15);                                  /* (has it said so) */
}
/* SHCORE's way (shimapi205.c): v < 0 asks, -1: nobody has said */
int rexsh_dpi_process(int v)
{
    if (v < 0) return g_proc346 ? (int)(g_proc346 & 15) : -1;
    if (g_proc346) return 0;
    g_proc346 = ctx346((HANDLE)(LONG_PTR)(-1 - v));
    return 1;
}

/* May windows of another kind be put into one?  The setting is kept for the
 * thread, as Windows does; nothing is scaled, so nothing else depends on it. */
static DWORD volatile g_host346 = 0xFFFFFFFFUL;
REXAPI int WINAPI rex_SetThreadDpiHostingBehavior(int v)
{
    typedef int (WINAPI *P)(int); P f = (P)rexl_proc("USER32.DLL", "SetThreadDpiHostingBehavior"); int was;
    if (f) return f(v);
    if (v < 0 || v > 1) { SetLastError(ERROR_INVALID_PARAMETER); return -1; }        /* DPI_HOSTING_BEHAVIOR_INVALID */
    if (g_host346 == 0xFFFFFFFFUL) { DWORD t = TlsAlloc(); if (InterlockedExchange((LONG *)&g_host346, (LONG)(g_host346 == 0xFFFFFFFFUL ? t : g_host346)) != -1) TlsFree(t); }
    was = (int)(LONG_PTR)TlsGetValue(g_host346);
    TlsSetValue(g_host346, (LPVOID)(LONG_PTR)v);
    return was;
}
REXAPI int WINAPI rex_GetThreadDpiHostingBehavior(void)
{
    typedef int (WINAPI *P)(void); P f = (P)rexl_proc("USER32.DLL", "GetThreadDpiHostingBehavior"); int v = 0; DWORD e = GetLastError();
    if (f) return f();
    if (g_host346 != 0xFFFFFFFFUL) v = (int)(LONG_PTR)TlsGetValue(g_host346);
    SetLastError(e);
    return v;
}
REXAPI int WINAPI rex_GetWindowDpiHostingBehavior(HWND h)
{
    typedef int (WINAPI *P)(HWND); P f = (P)rexl_proc("USER32.DLL", "GetWindowDpiHostingBehavior");
    if (f) return f(h);
    if (!IsWindow(h)) { SetLastError(ERROR_INVALID_WINDOW_HANDLE); return -1; }
    return 0;                                                                        /* DPI_HOSTING_BEHAVIOR_DEFAULT */
}
/* What a dialog and its controls do at a change of the resolution: kept as window
 * properties and read back; there is no such change here. */
static BOOL setb346(HWND h, const char *n, DWORD mask, DWORD v)
{
    DWORD w;
    if (!IsWindow(h)) return no346(ERROR_INVALID_WINDOW_HANDLE);
    if ((mask | v) & ~7UL) return no346(ERROR_INVALID_PARAMETER);
    w = ((DWORD)(ULONG_PTR)GetPropA(h, n) & ~mask) | (v & mask);
    if (w) return SetPropA(h, n, (HANDLE)(ULONG_PTR)w);
    RemovePropA(h, n); return TRUE;
}
REXAPI BOOL WINAPI rex_SetDialogDpiChangeBehavior(HWND h, DWORD m, DWORD v)
{ typedef BOOL (WINAPI *P)(HWND, DWORD, DWORD); P f = (P)rexl_proc("USER32.DLL", "SetDialogDpiChangeBehavior"); return f ? f(h, m, v) : setb346(h, "RexDlgDpi", m, v); }
REXAPI DWORD WINAPI rex_GetDialogDpiChangeBehavior(HWND h)
{ typedef DWORD (WINAPI *P)(HWND); P f = (P)rexl_proc("USER32.DLL", "GetDialogDpiChangeBehavior"); if (f) return f(h); if (!IsWindow(h)) { SetLastError(ERROR_INVALID_WINDOW_HANDLE); return 0; } return (DWORD)(ULONG_PTR)GetPropA(h, "RexDlgDpi"); }
REXAPI BOOL WINAPI rex_SetDialogControlDpiChangeBehavior(HWND h, DWORD m, DWORD v)
{ typedef BOOL (WINAPI *P)(HWND, DWORD, DWORD); P f = (P)rexl_proc("USER32.DLL", "SetDialogControlDpiChangeBehavior"); return f ? f(h, m, v) : setb346(h, "RexCtlDpi", m, v); }
REXAPI DWORD WINAPI rex_GetDialogControlDpiChangeBehavior(HWND h)
{ typedef DWORD (WINAPI *P)(HWND); P f = (P)rexl_proc("USER32.DLL", "GetDialogControlDpiChangeBehavior"); if (f) return f(h); if (!IsWindow(h)) { SetLastError(ERROR_INVALID_WINDOW_HANDLE); return 0; } return (DWORD)(ULONG_PTR)GetPropA(h, "RexCtlDpi"); }
