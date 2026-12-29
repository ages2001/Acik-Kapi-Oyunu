/*
 * shimapi66.c - RetroExtender shim, batch 66: who is at the other end of a named pipe
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * exports: GetNamedPipeClientProcessId GetNamedPipeServerProcessId
 *          GetNamedPipeClientSessionId GetNamedPipeServerSessionId
 *          GetNamedPipeClientComputerNameA/W
 *
 * The pipe driver keeps the two processes since Windows Vista; before, nobody
 * can say who opened a pipe.  A crash handler asks it of every program that
 * calls it and hangs up when there is no answer (Chrome, everything made with
 * Electron), and so do the servers of sandboxes.
 *
 * Programs that run with RetroExtender write it down themselves, in a section
 * all of them share: a server its instances (process, handle, name), a client
 * the instance it got.  With one instance of the name there is no question
 * which that is; with several the client looks at them before and after its
 * open - it borrows the server's handles for that - and the one that has
 * become "connected" is it.  One client at a time (a mutex).  Instances that
 * wait without FILE_FLAG_OVERLAPPED cannot be looked at, the question itself
 * would wait; with several of those the answer stays "not known".
 *
 * A partner without RetroExtender - a service of the system - is not known
 * either: ERROR_NOT_SUPPORTED, not a guess.  Windows 9x: shimapi30.c's own
 * pipes know their ends.
 */
#include <windows.h>
#include "rexshare.h"
#include <string.h>
#include "rex.h"
#define REXSH_NO_DEVPATH                                                /* the system's own CreateFile, not REXSHIM's: it calls this */
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
BOOL rexsh_pipe30_pids(HANDLE h, DWORD *srv, DWORD *cli);               /* shimapi30.c: Windows 9x */
static int nt66(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 6; }

#define N66 1024
typedef struct { DWORD pid, h, hash, cli, async, off; } E66;            /* off: the server has hung up */
static E66 *tab66(void)
{
    static E66 *t; static HANDLE m;
    if (t) return t;
    if (!m) m = rexl_share_map("REX_PIPES", N66 * sizeof(E66));
    if (m) t = (E66 *)MapViewOfFile(m, FILE_MAP_READ | FILE_MAP_WRITE, 0, 0, 0);
    return t;
}
static HANDLE lock66(void)
{
    static HANDLE m;
    if (!m) m = rexl_share_mutex("REX_PIPES_M");
    if (!m) return NULL;
    return WaitForSingleObject(m, 5000) == WAIT_TIMEOUT ? NULL : m;
}
static DWORD hash66(LPCWSTR n)                                          /* the name behind "\\.\pipe\" */
{
    DWORD h = 2166136261UL; WCHAR c;
    for (n += 9; *n; n++) { c = *n; if (c >= 'a' && c <= 'z') c -= 32; if (c == '/') c = '\\'; h = (h ^ c) * 16777619UL; }
    return h ? h : 1;
}
static int name66(LPCWSTR n)
{ return n && n[0] == '\\' && n[1] == '\\' && (n[2] == '.' || n[2] == '?') && n[3] == '\\' && (n[4] | 32) == 'p' && (n[5] | 32) == 'i' && (n[6] | 32) == 'p' && (n[7] | 32) == 'e' && (n[8] == '\\' || n[8] == '/') && n[9]; }

/* ---- the server's side ---------------------------------------------------- */
static HANDLE g_mine66[N66]; static LONG g_nmine66;                     /* instances of this process: a look at every CloseHandle, no lock */
static int alive66(DWORD pid)
{
    HANDLE p = OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, pid); DWORD c = 0; int r;
    if (!p) return GetLastError() == ERROR_ACCESS_DENIED;
    r = !GetExitCodeProcess(p, &c) || c == STILL_ACTIVE; CloseHandle(p);
    return r;
}
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
void rexsh_pipe66_made(HANDLE h, LPCWSTR name, DWORD openmode)          /* CreateNamedPipe (shimapi194.c) */
{
    E66 *t; HANDLE m; DWORD e = GetLastError(), me = GetCurrentProcessId(); int i, k, sweep;
    if (h == INVALID_HANDLE_VALUE || !nt66() || !name66(name) || (t = tab66()) == NULL || (m = lock66()) == NULL) { SetLastError(e); return; }
    for (k = -1, sweep = 0; k < 0 && sweep < 2; sweep++)
        for (i = 0; i < N66 && k < 0; i++) {
            if (t[i].pid == me && t[i].h == (DWORD)(ULONG_PTR)h) t[i].pid = 0;                       /* (closed behind our back, the value came again) */
            if (sweep && t[i].pid && t[i].pid != me && !alive66(t[i].pid)) t[i].pid = 0;
            if (!t[i].pid) k = i;
        }
    if (k >= 0) {
        t[k].h = (DWORD)(ULONG_PTR)h; t[k].hash = hash66(name); t[k].cli = 0; t[k].off = 0; t[k].async = (openmode & FILE_FLAG_OVERLAPPED) != 0; t[k].pid = me;
        for (i = 0; i < N66; i++) if (!g_mine66[i]) { g_mine66[i] = h; InterlockedIncrement(&g_nmine66); break; }
    }
    ReleaseMutex(m); SetLastError(e);
}
static E66 *find66(E66 *t, DWORD pid, HANDLE h) { int i; for (i = 0; i < N66; i++) if (t[i].pid == pid && t[i].h == (DWORD)(ULONG_PTR)h) return &t[i]; return NULL; }
void rexsh_pipe66_off(HANDLE h)                                         /* DisconnectNamedPipe */
{
    E66 *t, *x; HANDLE m; DWORD e = GetLastError();
    if (g_nmine66 && (t = tab66()) != NULL && (m = lock66()) != NULL) { x = find66(t, GetCurrentProcessId(), h); if (x) { x->cli = 0; x->off = 1; } ReleaseMutex(m); }
    SetLastError(e);
}

/* ---- the client's side ---------------------------------------------------- */
static struct { HANDLE h; DWORD srv; } g_end66[64]; static LONG g_nend66; static int g_at66;        /* what the last pipes opened here are connected to */
static CRITICAL_SECTION g_cs66; static LONG g_i66;
void rexsh_pipe66_closed(HANDLE h)                                      /* CloseHandle */
{
    int i; E66 *t, *x; HANDLE m;
    if (!h || h == INVALID_HANDLE_VALUE) return;
    if (g_nmine66) for (i = 0; i < N66; i++) if (g_mine66[i] == h) {
        g_mine66[i] = NULL; InterlockedDecrement(&g_nmine66); rexsh_trace("the server's end of a pipe closed", "", (DWORD)(ULONG_PTR)h, 0);
        if ((t = tab66()) != NULL && (m = lock66()) != NULL) { x = find66(t, GetCurrentProcessId(), h); if (x) x->pid = 0; ReleaseMutex(m); }
        break;
    }
    if (g_nend66) for (i = 0; i < 64; i++) if (g_end66[i].h == h) { g_end66[i].h = NULL; InterlockedDecrement(&g_nend66); }
}
typedef LONG (NTAPI *QF66)(HANDLE, PVOID, PVOID, ULONG, int);
#define GONE66 9
static DWORD state66(const E66 *x)                                      /* FILE_PIPE_LOCAL_INFORMATION.NamedPipeState of a server's end: 2 listening, 3 connected; 0 it cannot be asked, 9 there is no such handle any more */
{
    static QF66 q; HANDLE p, d = NULL; ULONG b[10]; ULONG_PTR io[2]; DWORD r = 0;
    if (!x->async) return 0;
    if (!q) q = (QF66)rexl_proc("NTDLL.DLL", "NtQueryInformationFile");
    if (!q) return 0;
    if (x->pid == GetCurrentProcessId()) return q((HANDLE)(ULONG_PTR)x->h, io, b, sizeof b, 24) >= 0 ? b[8] : GONE66;
    p = OpenProcess(PROCESS_DUP_HANDLE, FALSE, x->pid); if (!p) return GetLastError() == ERROR_ACCESS_DENIED ? 0 : GONE66;
    if (DuplicateHandle(p, (HANDLE)(ULONG_PTR)x->h, GetCurrentProcess(), &d, 0, FALSE, DUPLICATE_SAME_ACCESS)) { r = q(d, io, b, sizeof b, 24) >= 0 ? b[8] : GONE66; CloseHandle(d); } else r = GONE66;
    CloseHandle(p);
    return r;
}
/* CreateFile of a pipe's name (shimapi26.c) */
HANDLE rexsh_pipe66_open(LPCWSTR name, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl, HANDLE tmpl)
{
    E66 *t; HANDLE m = NULL, h; DWORD e, hash, was[64]; int at[64], n = 0, i, k = -1, near_ = 0;
    if (!nt66() || !name66(name) || (t = tab66()) == NULL || (m = lock66()) == NULL) return CreateFileW(name, acc, share, sa, disp, fl, tmpl);
    hash = hash66(name);
    for (i = 0; i < N66 && n < 64; i++) if (t[i].pid && t[i].hash == hash) at[n++] = i;
    if (n > 1) for (i = 0; i < n; i++) was[i] = state66(&t[at[i]]);
    h = CreateFileW(name, acc, share, sa, disp, fl, tmpl); e = GetLastError();
    if (h != INVALID_HANDLE_VALUE) {
        if (n == 1) k = at[0];
        else for (i = 0; i < n; i++) {
            if (!was[i]) { near_ = 1; continue; }                       /* one that cannot be looked at */
            if (was[i] != 3 && was[i] != GONE66 && state66(&t[at[i]]) == 3) { k = at[i]; near_ = 0; break; }
        }
        if (near_) k = -1;
        if (k >= 0) {
            t[k].cli = GetCurrentProcessId(); t[k].off = 0;
            rexl_cs_once(&g_i66, &g_cs66); EnterCriticalSection(&g_cs66);
            i = g_at66++ & 63; if (!g_end66[i].h) InterlockedIncrement(&g_nend66); g_end66[i].h = h; g_end66[i].srv = t[k].pid;
            LeaveCriticalSection(&g_cs66);
        }
    }
    ReleaseMutex(m); SetLastError(e);
    return h;
}

/* ---- the questions -------------------------------------------------------- */
static BOOL who66(const char *fn, HANDLE h, PULONG out, int client, int session)
{
    typedef BOOL (WINAPI *P)(HANDLE, PULONG); P f = (P)rexl_proc("KERNEL32.DLL", fn); DWORD s = 0, c = 0; E66 *t, *x; HANDLE m; int i;
    if (f) return f(h, out);
    if (!out) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    if (GetVersion() & 0x80000000UL) {
        if (!rexsh_pipe30_pids(h, &s, &c)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
        if (client && !c) { SetLastError(ERROR_PIPE_NOT_CONNECTED); return FALSE; }
        *out = session ? 0 : client ? c : s; return TRUE;
    }
    if (GetFileType(h) != FILE_TYPE_PIPE) { SetLastError(GetFileType(h) == FILE_TYPE_UNKNOWN && GetLastError() == ERROR_INVALID_HANDLE ? ERROR_INVALID_HANDLE : ERROR_INVALID_PARAMETER); return FALSE; }
    for (i = 0; i < 64; i++) if (g_end66[i].h == h) { *out = session ? 0 : client ? GetCurrentProcessId() : g_end66[i].srv; return TRUE; }      /* an end opened here */
    if ((t = tab66()) != NULL && (m = lock66()) != NULL) {
        x = find66(t, GetCurrentProcessId(), h); if (x) { s = x->pid; c = x->cli; i = (int)x->off; }
        ReleaseMutex(m);
        if (x) {
            if (!client) { *out = session ? 0 : s; return TRUE; }
            if (c) { *out = session ? 0 : c; return TRUE; }
            SetLastError(i ? ERROR_NOT_FOUND : ERROR_NOT_SUPPORTED); return FALSE;
        }
    }
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}
REXAPI BOOL WINAPI rex_GetNamedPipeClientProcessId(HANDLE h, PULONG pid) { return who66("GetNamedPipeClientProcessId", h, pid, 1, 0); }
REXAPI BOOL WINAPI rex_GetNamedPipeServerProcessId(HANDLE h, PULONG pid) { return who66("GetNamedPipeServerProcessId", h, pid, 0, 0); }
REXAPI BOOL WINAPI rex_GetNamedPipeClientSessionId(HANDLE h, PULONG id) { return who66("GetNamedPipeClientSessionId", h, id, 1, 1); }
REXAPI BOOL WINAPI rex_GetNamedPipeServerSessionId(HANDLE h, PULONG id) { return who66("GetNamedPipeServerSessionId", h, id, 0, 1); }
/* the computer of a client: none is told for this one */
static BOOL comp66(HANDLE h, PVOID b, ULONG n)
{
    ULONG id;
    if (!b || !n) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (!who66("GetNamedPipeClientProcessId", h, &id, 1, 0)) return FALSE;
    SetLastError(ERROR_PIPE_LOCAL);
    return FALSE;
}
REXAPI BOOL WINAPI rex_GetNamedPipeClientComputerNameW(HANDLE h, LPWSTR b, ULONG n) { typedef BOOL (WINAPI *P)(HANDLE, LPWSTR, ULONG); P f = (P)rexl_proc("KERNEL32.DLL", "GetNamedPipeClientComputerNameW"); return f ? f(h, b, n) : comp66(h, b, n); }
REXAPI BOOL WINAPI rex_GetNamedPipeClientComputerNameA(HANDLE h, LPSTR b, ULONG n) { typedef BOOL (WINAPI *P)(HANDLE, LPSTR, ULONG); P f = (P)rexl_proc("KERNEL32.DLL", "GetNamedPipeClientComputerNameA"); return f ? f(h, b, n) : comp66(h, b, n); }
