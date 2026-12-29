/*
 * shimapi360.c - REXSHIM batch 360: the service RpcSs on Windows NT 3.1
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * OLE32 and RPCRT4 of ReactOS ask the service controller for "RpcSs", start it
 * and wait until it runs, when nobody answers at their endpoints "irot" (the
 * running object table) and "epmapper".  NT 3.1 has no such service (error
 * 1060; with its networking installed there is one, which knows no objects).
 *
 * The answer here is RetroExtender's own server, an ordinary process of the
 * user: RXRPCSS.DLL in REXRUND.EXE (src/wine/rxrpcss.c).  OpenService gives a
 * handle for it, StartService starts it, QueryServiceStatusEx says "starting"
 * until its event is set and "running" as long as the event is there.  Nothing
 * else is answered: a control code goes to the service controller and fails.
 * The same on NT 3.5 and 3.51 for a program that has REX's OLE32 beside it: their own RpcSs answers at neither endpoint.
 * And on Windows 9x for such a program: there are no services at all (REXUNI's functions ask here for this one), and a
 * class one program offered was not found by another (COMSRV on 95: 80040154).
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#define REXAPI

int rexsh_ldrpath(char *out);                                   /* shimapi95.c */
static SC_HANDLE g_h[8]; static int g_n; static HANDLE g_proc; static DWORD g_t0;

static int nt31_360(void) { DWORD v = GetVersion(); int own = GetModuleHandleA("RXOLE32.DLL") != NULL || GetModuleHandleA("RXRPCRT4.DLL") != NULL; return v & 0x80000000UL ? own : LOBYTE(LOWORD(v)) == 3 && (HIBYTE(LOWORD(v)) < 50 || own); }
static int running(void)
{
    HANDLE e = OpenEventA(SYNCHRONIZE, FALSE, "RexRpcssReady"); int r = e && WaitForSingleObject(e, 0) == WAIT_OBJECT_0;
    if (e) CloseHandle(e);
    return r;
}
static int is_rpcss(const WCHAR *n) { static const char w[] = "rpcss"; int i; for (i = 0; i < 5; i++) if ((n[i] | 32) != w[i]) return 0; return !n[5]; }      /* (lstrcmpiW does nothing on 9x) */
/* a handle OpenService gave (m: its result, the last error is OpenService's) */
SC_HANDLE rexsh_rpcss_open(SC_HANDLE h, const WCHAR *n)
{
    int i; DWORD e = GetLastError();
    if (!nt31_360()) return h;
    for (i = 0; i < 8; i++) if (h && g_h[i] == h) g_h[i] = NULL;             /* (a closed one's number, given again) */
    if (n && is_rpcss(n)) {
        /* (a handle of the controller itself: CloseServiceHandle takes it) */
        if (!h) h = GetVersion() & 0x80000000UL ? (SC_HANDLE)&g_h[0] /* (no controller there; REXUNI closes it) */ : OpenSCManagerA(NULL, NULL, SC_MANAGER_CONNECT);
        if (h) { g_h[g_n++ & 7] = h; e = 0; rexsh_trace("RpcSs: RetroExtender's own", NULL, 0, 0); }
    }
    SetLastError(e);
    return h;
}
static int ours(SC_HANDLE h) { int i; if (h) for (i = 0; i < 8; i++) if (g_h[i] == h) return 1; return 0; }

/* After an update of RetroExtender REXRUND.EXE is prepared first, longer than the 30 seconds OLE32 waits for its service
 * (NT 3.51, Chrome's updater: it asked three times, 30 seconds each, "failed to start", and three servers came at last).  So
 * StartService comes back when the server can be asked, as long as REXLDR works on it - or 30 seconds after REXLDR has ended,
 * three minutes at most.  It is not started a second time while one is coming (mutex RexRpcssOne, or this process' own). */
static int coming(void)
{
    HANDLE m = OpenMutexA(SYNCHRONIZE, FALSE, "RexRpcssOne");
    if (m) { CloseHandle(m); return 1; }
    return g_proc && (WaitForSingleObject(g_proc, 0) == WAIT_TIMEOUT || GetTickCount() - g_t0 < 5000);
}
static void wait_up(void)
{
    DWORD t0 = GetTickCount(), t1 = t0;
    while (!running() && GetTickCount() - t0 < 180000) {
        if (g_proc && WaitForSingleObject(g_proc, 0) == WAIT_TIMEOUT) t1 = GetTickCount();
        if (GetTickCount() - t1 > 30000) break;
        Sleep(100);
    }
    rexsh_trace(running() ? "RpcSs: can be asked" : "RpcSs: does not answer", NULL, GetTickCount() - t0, 0);
}
/* 1: done, *r is the answer */
int rexsh_rpcss_start(SC_HANDLE h, BOOL *r)
{
    char ldr[MAX_PATH], dir[MAX_PATH], cmd[3 * MAX_PATH + 64]; STARTUPINFOA si; PROCESS_INFORMATION pi; int k;
    if (!ours(h)) return 0;
    *r = FALSE;
    if (running()) { SetLastError(1056 /* ERROR_SERVICE_ALREADY_RUNNING */); return 1; }
    if (coming()) { wait_up(); if (running()) { SetLastError(1056); return 1; } }
    if (!rexsh_ldrpath(ldr)) { SetLastError(ERROR_FILE_NOT_FOUND); return 1; }
    for (k = lstrlenA(ldr); k > 0 && ldr[k - 1] != '\\'; k--) ;
    ldr[k] = 0;
    wsprintfA(cmd, "%sREXLDR.EXE \"%sREXRUND.EXE\" rxrpcss.dll,RpcssMain", ldr, ldr);      /* (REXCORE finds it among the runtime DLLs) */
    ZeroMemory(&si, sizeof si); si.cb = sizeof si; si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE;
    /* It stays when this program is gone, so not in its current folder: that could not be removed any more ("in use" - Chrome's
     * uninstaller ended with 20, "Failed to delete folder", because Chrome had been the first to ask for the table) */
    lstrcpyA(dir, ldr); lstrcatA(ldr, "REXLDR.EXE");
    if (!CreateProcessA(ldr, cmd, NULL, NULL, FALSE, 0, NULL, dir, &si, &pi)) { rexsh_trace("RpcSs: not started", cmd, 0, GetLastError()); return 1; }
    CloseHandle(pi.hThread);
    if (g_proc) CloseHandle(g_proc);
    g_proc = pi.hProcess; g_t0 = GetTickCount();
    rexsh_trace("RpcSs: started", cmd, pi.dwProcessId, 0);
    wait_up();
    *r = TRUE;
    return 1;
}
int rexsh_rpcss_state(SC_HANDLE h, SERVICE_STATUS *s)
{
    if (!ours(h)) return 0;
    ZeroMemory(s, sizeof *s);
    s->dwServiceType = SERVICE_WIN32_OWN_PROCESS;
    /* REXLDR ends when it has started the server: what counts is the event, and for a minute the start */
    s->dwCurrentState = running() ? SERVICE_RUNNING : g_proc && GetTickCount() - g_t0 < 60000 ? SERVICE_START_PENDING : SERVICE_STOPPED;
    if (s->dwCurrentState == SERVICE_START_PENDING) s->dwWaitHint = 60000;
    return 1;
}
