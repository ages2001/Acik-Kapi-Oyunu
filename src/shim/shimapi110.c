/*
 * shimapi110.c - RetroExtender shim, batch 110: waitable timers, context
 *                help ids, computer names of the directory
 * by ages2001
 *
 *   kernel32  CreateWaitableTimerA/W/ExA, OpenWaitableTimerA/W,
 *             SetWaitableTimer, CancelWaitableTimer (Windows NT 4.0 / 98)
 *   user32    Set/GetWindowContextHelpId, Set/GetMenuContextHelpId
 *             (Windows 95 / NT 4.0)
 *   kernel32  EnumUILanguagesA/W (Windows XP)
 *   secur32   GetComputerObjectNameA/W (Windows 2000)
 *
 * A timer here is an event object: every wait function takes it, a manual
 * reset timer is a manual reset event, a synchronization timer an auto reset
 * one, and the system closes it with CloseHandle.  One thread of the program
 * sets the events when their time has come, and queues the completion routine
 * to the thread that has set the timer (QueueUserAPC, shimapi153.c; where that
 * is not possible SetWaitableTimer answers FALSE with ERROR_NOT_SUPPORTED).
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif

static FARPROC k110(const char *n) { return GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), n); }
static FARPROC u110(const char *n) { return GetProcAddress(GetModuleHandleA("USER32.DLL"), n); }

/* ---- waitable timers ---- */
typedef struct T110 {
    struct T110 *next;
    HANDLE h;                /* the program's handle                                  */
    HANDLE ev;               /* our own handle of the same event                      */
    ULONGLONG due;           /* on clock110(), in 100 ns; 0 = not set                 */
    ULONGLONG period;
    PVOID fn, arg; HANDLE th; int queued;      /* completion routine, the thread it goes to, one is on its way */
} T110;
DWORD WINAPI rex_QueueUserAPC(PAPCFUNC fn, HANDLE th, ULONG_PTR data);                       /* shimapi12.c */
int rexsh_has_apc(void);                                                                     /* shimapi153.c */
static T110 *g_t110; static CRITICAL_SECTION g_cs110; static LONG g_csi110; static HANDLE g_wake110;
static void lock110(void) { rexl_cs_once(&g_csi110, &g_cs110); EnterCriticalSection(&g_cs110); }
#define unlock110() LeaveCriticalSection(&g_cs110)

/* time since the start of the system, in 100 ns, without the 49.7-day wrap */
static ULONGLONG clock110(void)
{
    static DWORD last, hi; DWORD t = GetTickCount();
    if (t < last) hi++;
    last = t;
    return (((ULONGLONG)hi << 32) | t) * 10000;
}
static T110 *find110(HANDLE h, int add);
typedef struct { HANDLE h; PVOID fn, arg; FILETIME at; } DONE110;
static void WINAPI done110(ULONG_PTR p)                /* in the thread that has set the timer */
{
    DONE110 d = *(DONE110 *)p; T110 *t;
    HeapFree(GetProcessHeap(), 0, (void *)p);
    lock110(); t = find110(d.h, 0); if (t) t->queued = 0; unlock110();
    ((void (WINAPI *)(LPVOID, DWORD, DWORD))d.fn)(d.arg, d.at.dwLowDateTime, d.at.dwHighDateTime);
}
static void routine110(T110 *t)                        /* (a periodic one that has not been made yet is not queued twice) */
{
    DONE110 *d; SYSTEMTIME st;
    if (!t->fn || !t->th || t->queued || (d = (DONE110 *)HeapAlloc(GetProcessHeap(), 0, sizeof *d)) == NULL) return;
    d->h = t->h; d->fn = t->fn; d->arg = t->arg; GetSystemTime(&st); SystemTimeToFileTime(&st, &d->at);
    if (rex_QueueUserAPC(done110, t->th, (ULONG_PTR)d)) t->queued = 1; else HeapFree(GetProcessHeap(), 0, d);
}
static DWORD WINAPI thread110(LPVOID p)
{
    (void)p;
    for (;;) {
        ULONGLONG now, best = 0; T110 *t; DWORD ms = INFINITE;
        lock110();
        now = clock110();
        for (t = g_t110; t; t = t->next) {
            if (t->due && t->due <= now) {
                SetEvent(t->ev); routine110(t);
                t->due = t->period ? t->due + ((now - t->due) / t->period + 1) * t->period : 0;
            }
            if (t->due && (!best || t->due < best)) best = t->due;
        }
        unlock110();
        if (best) { ULONGLONG d = (best - now + 9999) / 10000; ms = d > 0x7FFFFFFFUL ? 0x7FFFFFFFUL : (DWORD)d; }
        WaitForSingleObject(g_wake110, ms);
    }
    /* not reached */
}
static T110 *find110(HANDLE h, int add)
{
    T110 *t;
    for (t = g_t110; t; t = t->next) if (t->h == h) return t;
    if (!add) return NULL;
    if (!g_wake110) {
        DWORD id; HANDLE th;
        g_wake110 = CreateEventA(NULL, FALSE, FALSE, NULL);
        if (!g_wake110) return NULL;
        th = CreateThread(NULL, 0, thread110, NULL, 0, &id);
        if (!th) { CloseHandle(g_wake110); g_wake110 = NULL; return NULL; }
        SetThreadPriority(th, THREAD_PRIORITY_HIGHEST); CloseHandle(th);
    }
    t = (T110 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *t);
    if (!t) return NULL;
    if (!DuplicateHandle(GetCurrentProcess(), h, GetCurrentProcess(), &t->ev, 0, FALSE, DUPLICATE_SAME_ACCESS)) { HeapFree(GetProcessHeap(), 0, t); return NULL; }
    t->h = h; t->next = g_t110; g_t110 = t;
    return t;
}
/* a new timer: its handle value may have been an earlier one's, which the program has closed */
static HANDLE made110(HANDLE h)
{
    DWORD e = GetLastError(); T110 *t, **q;
    if (!h) return NULL;
    lock110();
    for (q = &g_t110; (t = *q) != NULL; q = &t->next)
        if (t->h == h) { *q = t->next; CloseHandle(t->ev); if (t->th) CloseHandle(t->th); HeapFree(GetProcessHeap(), 0, t); break; }
    unlock110();
    SetLastError(e);                                  /* ERROR_ALREADY_EXISTS of a named one */
    return h;
}
REXAPI HANDLE WINAPI rex_CreateWaitableTimerW(LPSECURITY_ATTRIBUTES sa, BOOL manual, LPCWSTR name)
{
    typedef HANDLE (WINAPI *P)(LPSECURITY_ATTRIBUTES, BOOL, LPCWSTR);
    P h = (P)k110("CreateWaitableTimerW");
    if (h && !(GetVersion() & 0x80000000UL)) return h(sa, manual, name);
    if (name && (GetVersion() & 0x80000000UL)) {
        char a[MAX_PATH]; typedef HANDLE (WINAPI *PA)(LPSECURITY_ATTRIBUTES, BOOL, LPCSTR); PA ha = (PA)k110("CreateWaitableTimerA");
        if (!WideCharToMultiByte(CP_ACP, 0, name, -1, a, sizeof a, NULL, NULL)) return NULL;
        return ha ? ha(sa, manual, a) : made110(CreateEventA(sa, manual, FALSE, a));
    }
    return made110((GetVersion() & 0x80000000UL) ? CreateEventA(sa, manual, FALSE, NULL) : CreateEventW(sa, manual, FALSE, name));
}
REXAPI HANDLE WINAPI rex_CreateWaitableTimerA(LPSECURITY_ATTRIBUTES sa, BOOL manual, LPCSTR name)
{
    typedef HANDLE (WINAPI *P)(LPSECURITY_ATTRIBUTES, BOOL, LPCSTR);
    P h = (P)k110("CreateWaitableTimerA");
    return h ? h(sa, manual, name) : made110(CreateEventA(sa, manual, FALSE, name));
}
REXAPI HANDLE WINAPI rex_CreateWaitableTimerExA(LPSECURITY_ATTRIBUTES sa, LPCSTR name, DWORD fl, DWORD acc)
{
    typedef HANDLE (WINAPI *P)(LPSECURITY_ATTRIBUTES, LPCSTR, DWORD, DWORD);
    P h = (P)k110("CreateWaitableTimerExA");
    return h ? h(sa, name, fl, acc) : rex_CreateWaitableTimerA(sa, (fl & 1) != 0, name);
}
REXAPI HANDLE WINAPI rex_OpenWaitableTimerW(DWORD acc, BOOL inh, LPCWSTR name)
{
    typedef HANDLE (WINAPI *P)(DWORD, BOOL, LPCWSTR);
    P h = (P)k110("OpenWaitableTimerW");
    if (h && !(GetVersion() & 0x80000000UL)) return h(acc, inh, name);
    return made110(OpenEventW(EVENT_ALL_ACCESS, inh, name));
}
REXAPI HANDLE WINAPI rex_OpenWaitableTimerA(DWORD acc, BOOL inh, LPCSTR name)
{
    typedef HANDLE (WINAPI *P)(DWORD, BOOL, LPCSTR);
    P h = (P)k110("OpenWaitableTimerA");
    return h ? h(acc, inh, name) : made110(OpenEventA(EVENT_ALL_ACCESS, inh, name));
}
REXAPI BOOL WINAPI rex_SetWaitableTimer(HANDLE h, const LARGE_INTEGER *due, LONG period, PVOID fn, PVOID arg, BOOL resume)
{
    typedef BOOL (WINAPI *P)(HANDLE, const LARGE_INTEGER *, LONG, PVOID, PVOID, BOOL);
    P r = (P)k110("SetWaitableTimer"); T110 *t; ULONGLONG at; BOOL ok = FALSE;
    if (r) return r(h, due, period, fn, arg, resume);
    if (!due || period < 0) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (fn && !rexsh_has_apc()) { SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }
    if (due->QuadPart < 0) at = (ULONGLONG)-due->QuadPart;
    else {
        SYSTEMTIME st; FILETIME ft; ULONGLONG now;                 /* an absolute time (UTC) */
        GetSystemTime(&st); SystemTimeToFileTime(&st, &ft);
        now = ((ULONGLONG)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
        at = (ULONGLONG)due->QuadPart > now ? (ULONGLONG)due->QuadPart - now : 0;
    }
    lock110();
    t = find110(h, 1);
    if (t) {
        ResetEvent(t->ev);
        t->due = clock110() + at; if (!t->due) t->due = 1;
        t->period = (ULONGLONG)period * 10000;
        if (t->th) { CloseHandle(t->th); t->th = NULL; }
        t->fn = fn; t->arg = arg; t->queued = 0;
        if (fn && !DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &t->th, 0, FALSE, DUPLICATE_SAME_ACCESS)) { t->th = NULL; t->fn = NULL; t->due = 0; }
        ok = !fn || t->th;
    }
    unlock110();
    if (ok) SetEvent(g_wake110);
    return ok;
}
REXAPI BOOL WINAPI rex_CancelWaitableTimer(HANDLE h)
{
    typedef BOOL (WINAPI *P)(HANDLE);
    P r = (P)k110("CancelWaitableTimer"); T110 *t;
    if (r) return r(h);
    lock110();
    t = find110(h, 0);
    if (t) { t->due = t->period = 0; t->fn = NULL; if (t->th) { CloseHandle(t->th); t->th = NULL; } }      /* (the signal state stays, as documented) */
    unlock110();
    return TRUE;
}

/* ---- context help ids ---- */
static const char *const PROP110 = "REXContextHelp";
REXAPI BOOL WINAPI rex_SetWindowContextHelpId(HWND w, DWORD id)
{
    typedef BOOL (WINAPI *P)(HWND, DWORD);
    P h = (P)u110("SetWindowContextHelpId");
    if (h) return h(w, id);
    if (!IsWindow(w)) { SetLastError(ERROR_INVALID_WINDOW_HANDLE); return FALSE; }
    if (!id) { RemovePropA(w, PROP110); return TRUE; }
    return SetPropA(w, PROP110, (HANDLE)(ULONG_PTR)id);
}
REXAPI DWORD WINAPI rex_GetWindowContextHelpId(HWND w)
{
    typedef DWORD (WINAPI *P)(HWND);
    P h = (P)u110("GetWindowContextHelpId");
    if (h) return h(w);
    while (w) {                                       /* a child without one answers its parent's */
        DWORD id = (DWORD)(ULONG_PTR)GetPropA(w, PROP110);
        if (id) return id;
        w = (GetWindowLongA(w, GWL_STYLE) & WS_CHILD) ? GetParent(w) : NULL;
    }
    return 0;
}
/* (a menu's: shimapi142.c, with MENUINFO) */

/* ---- user interface languages: the one the system is in ---- */
REXAPI BOOL WINAPI rex_EnumUILanguagesW(BOOL (CALLBACK *fn)(LPWSTR, LONG_PTR), DWORD fl, LONG_PTR lp)
{
    typedef BOOL (WINAPI *P)(BOOL (CALLBACK *)(LPWSTR, LONG_PTR), DWORD, LONG_PTR);
    P h = (P)k110("EnumUILanguagesW"); WCHAR s[16]; char a[16]; int i;
    if (h) return h(fn, fl, lp);
    if (!fn) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    wsprintfA(a, (fl & 8) ? "en-US" : "%04x", (unsigned)GetSystemDefaultLangID());
    if ((fl & 8) && GetSystemDefaultLangID() != 0x409) { SetLastError(ERROR_INVALID_FLAGS); return FALSE; }      /* MUI_LANGUAGE_NAME: Vista */
    for (i = 0; (s[i] = (WCHAR)a[i]) != 0; i++) ;
    fn(s, lp);
    return TRUE;
}
REXAPI BOOL WINAPI rex_EnumUILanguagesA(BOOL (CALLBACK *fn)(LPSTR, LONG_PTR), DWORD fl, LONG_PTR lp)
{
    typedef BOOL (WINAPI *P)(BOOL (CALLBACK *)(LPSTR, LONG_PTR), DWORD, LONG_PTR);
    P h = (P)k110("EnumUILanguagesA"); char a[16];
    if (h) return h(fn, fl, lp);
    if (!fn) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    wsprintfA(a, "%04x", (unsigned)GetSystemDefaultLangID());
    fn(a, lp);
    return TRUE;
}

/* ---- the computer's object in Active Directory: a machine of these systems has none ---- */
REXAPI BOOLEAN WINAPI rex_GetComputerObjectNameW(int fmt, LPWSTR buf, PULONG n)
{
    typedef BOOLEAN (WINAPI *P)(int, LPWSTR, PULONG);
    HMODULE m = GetModuleHandleA("SECUR32.DLL"); P h = m ? (P)GetProcAddress(m, "GetComputerObjectNameW") : NULL;
    if (h) return h(fmt, buf, n);
    SetLastError(1355 /* ERROR_NO_SUCH_DOMAIN */);
    return FALSE;
}
REXAPI BOOLEAN WINAPI rex_GetComputerObjectNameA(int fmt, LPSTR buf, PULONG n)
{
    typedef BOOLEAN (WINAPI *P)(int, LPSTR, PULONG);
    HMODULE m = GetModuleHandleA("SECUR32.DLL"); P h = m ? (P)GetProcAddress(m, "GetComputerObjectNameA") : NULL;
    if (h) return h(fmt, buf, n);
    SetLastError(1355);
    return FALSE;
}
