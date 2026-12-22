/*
 * shimapi196.c - RetroExtender shim: watching a registry key, for programs
 * that do not care which thread began it
 * by ages2001
 *
 * RegNotifyChangeKeyValue
 *   REG_NOTIFY_THREAD_AGNOSTIC (10000000h) came with Windows 8.  Every system
 *   before takes it for a mistake (ERROR_INVALID_PARAMETER) - Chrome's name
 *   resolver said "DNS registry watch failed to start".  What it asks for:
 *   the event is set by a change of the key, not by the end of the thread
 *   that called.  So such a call is made by a thread of REXSHIM's own that
 *   lives as long as the process.
 *   Windows 95 cannot watch keys at all; its answer stays as it is.
 */
#include <windows.h>
#include "rex.h"
#include "rexlegacy.h"

#define REXAPI
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

#define AGNOSTIC196 0x10000000UL
static struct { HKEY k; BOOL sub; DWORD filter; HANDLE ev; LONG r; } g_ask196;
static CRITICAL_SECTION g_cs196; static LONG g_once196;
static HANDLE g_go196, g_done196, g_thr196; static int g_late196;

static DWORD WINAPI watch196(LPVOID p)
{
    (void)p;
    while (WaitForSingleObject(g_go196, INFINITE) == WAIT_OBJECT_0) {
        g_ask196.r = RegNotifyChangeKeyValue(g_ask196.k, g_ask196.sub, g_ask196.filter, g_ask196.ev, TRUE);
        SetEvent(g_done196);
    }
    return 0;
}
REXAPI LONG WINAPI rex_RegNotifyChangeKeyValue(HKEY k, BOOL sub, DWORD filter, HANDLE ev, BOOL async)
{
    DWORD v = GetVersion(), id; LONG r = -1; int nt = !(v & 0x80000000UL);
    if (!(filter & AGNOSTIC196) || (nt && (LOBYTE(LOWORD(v)) > 6 || (LOBYTE(LOWORD(v)) == 6 && HIBYTE(LOWORD(v)) >= 2)))) return RegNotifyChangeKeyValue(k, sub, filter, ev, async);
    filter &= ~AGNOSTIC196;
    if (!async || !nt) return RegNotifyChangeKeyValue(k, sub, filter, ev, async);          /* (it comes back when something changed: no thread to outlive) */
    rexl_cs_once(&g_once196, &g_cs196);
    EnterCriticalSection(&g_cs196);
    if (!g_thr196 && !g_late196) {
        if (!g_go196) g_go196 = CreateEventA(NULL, FALSE, FALSE, NULL);
        if (!g_done196) g_done196 = CreateEventA(NULL, FALSE, FALSE, NULL);
        if (g_go196 && g_done196) g_thr196 = CreateThread(NULL, 0x10000, watch196, NULL, 0, &id);
        rexsh_trace("RegNotifyChangeKeyValue: a thread for watches", "", (DWORD)(g_thr196 != NULL), GetLastError());
    }
    if (g_thr196 && !g_late196) {
        g_ask196.k = k; g_ask196.sub = sub; g_ask196.filter = filter; g_ask196.ev = ev; g_ask196.r = -1;
        SetEvent(g_go196);
        /* (a new thread cannot begin while its creator holds the loader's lock, in a DLL's entry point: then the caller's own is good enough) */
        if (WaitForSingleObject(g_done196, 10000) == WAIT_OBJECT_0) r = g_ask196.r;
        else { g_late196 = 1; rexsh_trace("RegNotifyChangeKeyValue: the thread did not answer", "", 0, 0); }          /* (its answer to this one may still come: not asked again) */
    }
    LeaveCriticalSection(&g_cs196);
    return r == -1 ? RegNotifyChangeKeyValue(k, sub, filter, ev, TRUE) : r;
}
int rexsh_regwatch_override(const char *n)
{
    DWORD v = GetVersion();
    return n[0] == 'R' && ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) < 6 || (LOBYTE(LOWORD(v)) == 6 && HIBYTE(LOWORD(v)) < 2)) && !rexl_ncmp(n, "RegNotifyChangeKeyValue");
}
