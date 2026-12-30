/*
 * shimapi222.c - RetroExtender shim, batch 222: access rights to processes and threads that came with Windows Vista
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   kernel32  OpenProcess OpenThread DuplicateHandle QueryFullProcessImageNameA/W DebugActiveProcess
 *   ntdll     NtOpenProcess NtOpenThread NtDuplicateObject (shimapi206.c)
 *
 * PROCESS_QUERY_LIMITED_INFORMATION (1000h), THREAD_QUERY_LIMITED_INFORMATION
 * (800h), THREAD_SET_LIMITED_INFORMATION (400h) and THREAD_RESUME (1000h) are
 * bits no object of an older Windows NT has: asked for one of them it answers
 * "access is denied" (measured on NT 3.1), and so it does for the
 * PROCESS_ALL_ACCESS and THREAD_ALL_ACCESS of today's headers (1FFFFFh).
 * Every browser asks that way for the processes around it.  The older right
 * that contains the new one is asked for instead.
 *
 * Windows 95, 98 and ME: a registry key is no object of the kernel there, and
 * DuplicateHandle answers "invalid handle" (measured on 98; Wine's and with it
 * many programs' certificate stores copy their key so).  RegOpenKeyEx without
 * a name gives the key once more, to be closed on its own.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#include "rexpid.h"

#ifndef REXAPI
#define REXAPI
#endif

/* 1: Windows NT before 6.0 */
static int old222(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 6; }
#define COMMON222 0xF31F0000UL                                               /* generic, MAXIMUM_ALLOWED, ACCESS_SYSTEM_SECURITY, standard rights */
static DWORD process222(DWORD a)
{
    if (!old222() || !(a & 0xF000)) return a;
    if (a & 0x1000) a |= PROCESS_QUERY_INFORMATION;
    if (a & 0x2000) a |= PROCESS_SET_INFORMATION;                            /* PROCESS_SET_LIMITED_INFORMATION (Windows 8.1) */
    return a & (COMMON222 | 0xFFF);
}
static DWORD thread222(DWORD a)
{
    if (!old222() || !(a & 0xFC00)) return a;
    if (a & 0x0800) a |= THREAD_QUERY_INFORMATION;
    if (a & 0x0400) a |= THREAD_SET_INFORMATION | THREAD_QUERY_INFORMATION;     /* (a name is kept by the number of the thread: shimapi208.c) */
    if (a & 0x1000) a |= THREAD_SUSPEND_RESUME;
    return a & (COMMON222 | 0x3FF);
}
REXAPI HANDLE WINAPI rex_OpenProcess(DWORD access, BOOL inherit, DWORD pid) { return (OpenProcess)(process222(access), inherit, rexpid_flip(pid)); }

typedef struct { HANDLE Process, Thread; } CID222;
typedef struct { ULONG Length; HANDLE Root; PVOID Name; ULONG Attributes; PVOID Sd, Qos; } OA222;
typedef LONG (WINAPI *PNO222)(PHANDLE, ULONG, PVOID, CID222 *);
LONG WINAPI rex_NtOpenThread9x(PHANDLE out, DWORD access, PVOID oa, void *cid);         /* shimapi78.c: Windows 9x */
/* OpenThread (Windows ME, 2000).  Windows NT has had the native call from the
 * start.  Windows 95 / 98 have no way from a thread's number to a handle: there
 * only the calling thread can be opened, by duplicating its handle. */
REXAPI HANDLE WINAPI rex_OpenThread(DWORD access, BOOL inh, DWORD tid)
{
    typedef HANDLE (WINAPI *P)(DWORD, BOOL, DWORD); P host = (P)rexl_proc("KERNEL32.DLL", "OpenThread");
    access = thread222(access);
    if (host) return host(access, inh, tid);
    if (!(GetVersion() & 0x80000000UL)) {
        PNO222 nt = (PNO222)rexl_proc("NTDLL.DLL", "NtOpenThread"); OA222 oa; CID222 cid; HANDLE h = NULL; LONG st;
        if (nt) {
            memset(&oa, 0, sizeof oa); oa.Length = sizeof oa; oa.Attributes = inh ? 2 /* OBJ_INHERIT */ : 0;
            cid.Process = NULL; cid.Thread = (HANDLE)(ULONG_PTR)tid;
            st = nt(&h, access, &oa, &cid);
            if (st >= 0 && h) return h;
            SetLastError(st == (LONG)0xC0000022L ? ERROR_ACCESS_DENIED : ERROR_INVALID_PARAMETER);
            return NULL;
        }
    }
    if (tid == GetCurrentThreadId()) {
        HANDLE h = NULL;
        if ((DuplicateHandle)(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &h, access, inh, 0)) return h;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}
REXAPI LONG WINAPI rex_NtOpenThread(PHANDLE out, DWORD access, PVOID oa, void *cid)
{
    PNO222 f = (PNO222)rexl_proc("NTDLL.DLL", "NtOpenThread");
    return f ? f(out, thread222(access), oa, (CID222 *)cid) : rex_NtOpenThread9x(out, access, oa, cid);
}
REXAPI LONG WINAPI rex_NtOpenProcess(PHANDLE out, DWORD access, PVOID oa, void *cid)
{
    PNO222 f = (PNO222)rexl_proc("NTDLL.DLL", "NtOpenProcess"); HANDLE h; DWORD e;
    if (f) return f(out, process222(access), oa, (CID222 *)cid);
    if (!out || !cid) return (LONG)0xC000000DL;
    h = (OpenProcess)(access, oa && (((OA222 *)oa)->Attributes & 2), rexpid_flip((DWORD)(ULONG_PTR)((CID222 *)cid)->Process));      /* (the number as NtQuerySystemInformation gives it) */
    if (!h) { e = GetLastError(); return e == ERROR_ACCESS_DENIED ? (LONG)0xC0000022L : (LONG)0xC000000BL; }              /* STATUS_INVALID_CID */
    *out = h;
    return 0;
}
/* what is behind a handle of this process: 'P', 'T' or 0 */
static int kind222(HANDLE h)
{
    typedef LONG (WINAPI *P)(HANDLE, ULONG, PVOID, ULONG, PULONG); P q; ULONG b[80], n = 0; struct { WORD len, max; WCHAR *s; } *u = (void *)b;
    if (h == GetCurrentProcess()) return 'P';
    if (h == GetCurrentThread()) return 'T';
    q = (P)rexl_proc("NTDLL.DLL", "NtQueryObject");
    if (!q || q(h, 2 /* ObjectTypeInformation */, b, sizeof b, &n) < 0 || !u->s) return 0;
    if (u->len == 14 && !memcmp(u->s, L"Process", 14)) return 'P';
    return u->len == 12 && !memcmp(u->s, L"Thread", 12) ? 'T' : 0;
}
/* Keys the system itself has open.  Closing any handle of a registry key ends
 * the "tell me when it changes" that waits on that key, also a copy in another
 * process (read in NT 4.0's NTOSKRNL: its close routine completes the waiting
 * call with STATUS_NOTIFY_CLEANUP).  The kernel waits so on the key with its
 * product type and takes the end for a change: "The system has detected
 * tampering with your registered product type".  Seen with Rufus, which copies
 * every handle there is to find out who keeps a drive open, those of the
 * System process too.  Before Windows 2000 a copy of a key of that process is
 * refused with "access denied"; all its other handles are copied. */
#ifndef _WIN64
LONG WINAPI rex_NtQuerySystemInformation(int cls, PVOID buf, ULONG len, PULONG need);
typedef struct { ULONG pid; BYTE type, fl; USHORT h; PVOID obj; ULONG acc; } HE222;           /* class 16, as REXSHIM gives it (shimapi29.c) */
static BYTE *g_h222; static DWORD g_t222; static int g_key222 = -1; static CRITICAL_SECTION g_cs222; static LONG g_ci222;
static void list222(void)                                                    /* the handles of the system, not older than a second */
{
    ULONG len = 0x10000, need; LONG st; BYTE *p;
    if (g_h222 && GetTickCount() - g_t222 < 1000) return;
    if (g_h222) { HeapFree(GetProcessHeap(), 0, g_h222); g_h222 = NULL; }
    for (;;) {
        if ((p = (BYTE *)HeapAlloc(GetProcessHeap(), 0, len)) == NULL) return;
        need = 0; st = rex_NtQuerySystemInformation(16, p, len, &need);
        if (st >= 0) break;
        HeapFree(GetProcessHeap(), 0, p); len *= 2;
        if (st != (LONG)0xC0000004L || len > 0x2000000) return;                  /* STATUS_INFO_LENGTH_MISMATCH */
    }
    g_h222 = p; g_t222 = GetTickCount();
}
static int type222(ULONG pid, HANDLE h)
{
    const HE222 *e; ULONG i, n;
    if (!g_h222) return -1;
    n = *(ULONG *)g_h222; e = (const HE222 *)(g_h222 + 4);
    for (i = 0; i < n; i++) if (e[i].pid == pid && e[i].h == (USHORT)(ULONG_PTR)h) return e[i].type;
    return -1;
}
int rexsh_syskey(HANDLE sp, HANDLE h)
{
    typedef LONG (WINAPI *P)(HANDLE, int, PVOID, ULONG, PULONG); P q; ULONG b[6], n = 0; DWORD v = GetVersion(), e; HKEY k; int r = 0;
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 5 || sp == GetCurrentProcess()) return 0;
    q = (P)rexl_proc("NTDLL.DLL", "NtQueryInformationProcess");
    if (!q || q(sp, 0 /* ProcessBasicInformation */, b, sizeof b, &n) < 0 || b[1]) return 0;      /* the System process alone has no environment block */
    e = GetLastError(); rexl_cs_once(&g_ci222, &g_cs222); EnterCriticalSection(&g_cs222);
    if (g_key222 < 0 && RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE", 0, KEY_READ, &k) == ERROR_SUCCESS) {      /* the number of the type "Key": that of one of our own */
        g_t222 -= 2000; list222(); g_key222 = type222(GetCurrentProcessId(), (HANDLE)k); RegCloseKey(k);
    }
    list222(); if (g_key222 >= 0) r = type222(b[4], h) == g_key222;
    LeaveCriticalSection(&g_cs222); SetLastError(e);
    return r;
}
#else
int rexsh_syskey(HANDLE sp, HANDLE h) { (void)sp; (void)h; return 0; }
#endif
/* Rights for a copy.  NT 3.1 does not refuse a copy with 1000h alone: it
 * hands out a handle without any rights, and what it was made for fails later
 * (measured; Chrome 159 copies its own handle so, asks for its times and ended
 * itself).  So the kind of object decides, before the system is asked. */
DWORD rexsh_duprights222(HANDLE sp, HANDLE h, DWORD acc, DWORD opt)
{
    HANDLE x; int k; DWORD e;
    if ((opt & DUPLICATE_SAME_ACCESS) || !(acc & 0xFC00) || !old222()) return acc;         /* (no other object has rights up there) */
    if (sp == GetCurrentProcess() || h == GetCurrentProcess() || h == GetCurrentThread()) k = kind222(h);
    else {
        e = GetLastError(); k = 0;
        if ((DuplicateHandle)(sp, h, GetCurrentProcess(), &x, 0, FALSE, DUPLICATE_SAME_ACCESS)) { k = kind222(x); CloseHandle(x); }
        SetLastError(e);
    }
    return k == 'P' ? process222(acc) : k == 'T' ? thread222(acc) : acc;
}
void rexsh_append_dup(HANDLE from, HANDLE to);
/* a job where the kernel has none is REXSHIM's (shimapi40.c): it knows its handles */
void rexsh_job_dup(HANDLE sh, HANDLE th, int own); int rexsh_job_close(HANDLE h);
static void jobdup222(HANDLE sp, HANDLE sh, HANDLE tp, LPHANDLE th, DWORD opt)
{
    DWORD e = GetLastError();
    if (sp != GetCurrentProcess()) return;
    if (th) rexsh_job_dup(sh, *th, tp == sp);
    if (opt & DUPLICATE_CLOSE_SOURCE) rexsh_job_close(sh);
    SetLastError(e);
}
REXAPI BOOL WINAPI rex_DuplicateHandle(HANDLE sp, HANDLE sh, HANDLE tp, LPHANDLE th, DWORD access, BOOL inh, DWORD opt)
{
    if (GetVersion() & 0x80000000UL) {
        HKEY k = NULL; DWORD e = GetLastError();
        if (sp == (HANDLE)-1) sp = GetCurrentProcess();             /* (NT's number for it; 9x has 7FFFFFFFh) */
        if (tp == (HANDLE)-1) tp = GetCurrentProcess();
        if ((DuplicateHandle)(sp, sh, tp, th, access, inh, opt)) { jobdup222(sp, sh, tp, th, opt); return TRUE; }
        if (GetLastError() != ERROR_INVALID_HANDLE || (DWORD)(ULONG_PTR)sh < 0x80000000UL || (DWORD)(ULONG_PTR)sh >= 0xFFFF0000UL || sp != tp || sp != GetCurrentProcess() || !th) return FALSE;
        if (RegOpenKeyExA((HKEY)sh, NULL, 0, KEY_READ, &k) != ERROR_SUCCESS) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
        if (opt & DUPLICATE_CLOSE_SOURCE) RegCloseKey((HKEY)sh);
        *th = (HANDLE)k; SetLastError(e); return TRUE;
    }
    if (rexsh_syskey(sp, sh)) { SetLastError(ERROR_ACCESS_DENIED); return FALSE; }
    if (!(DuplicateHandle)(sp, sh, tp, th, rexsh_duprights222(sp, sh, access, opt), inh, opt)) return FALSE;
    jobdup222(sp, sh, tp, th, opt);
    if (th && sp == GetCurrentProcess() && tp == sp) rexsh_append_dup(sh, *th);          /* (a file that is written at its end only: shimapi26.c) */
    return TRUE;
}
/* a process that waits for itself as its debugger stands still for ever: refused, as later systems do */
REXAPI BOOL WINAPI rex_DebugActiveProcess(DWORD pid)
{
    if (rexpid_flip(pid) == GetCurrentProcessId()) { SetLastError(ERROR_ACCESS_DENIED); return FALSE; }
    return (DebugActiveProcess)(rexpid_flip(pid));
}

/* ---- the program a process runs --------------------------------------------------------- */
DWORD rexps_module_name(HANDLE p, HMODULE m, WCHAR *buf, DWORD n, int base_only);       /* shimapi29.c */
DWORD rexsh_real_pid(HANDLE h);                                                         /* shimapi.c */
REXAPI BOOL WINAPI rex_QueryFullProcessImageNameW(HANDLE p, DWORD flags, LPWSTR buf, PDWORD size)
{
    typedef BOOL (WINAPI *PQ)(HANDLE, DWORD, LPWSTR, PDWORD); typedef DWORD (WINAPI *P)(HANDLE, HMODULE, LPWSTR, DWORD);
    PQ host = (PQ)rexl_proc("KERNEL32.DLL", "QueryFullProcessImageNameW"); P f; WCHAR w[MAX_PATH * 2], d[4], t[MAX_PATH]; DWORD n = 0, pid; HANDLE h;
    if (host) return host(p, flags, buf, size);
    if (!size || flags > 1) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    pid = rexsh_real_pid(p);
    if (p == GetCurrentProcess() || (pid && pid == GetCurrentProcessId())) n = GetModuleFileNameW(NULL, w, MAX_PATH);
    else {
        f = (P)rexl_proc("PSAPI.DLL", "GetModuleFileNameExW");
        n = f ? f(p, NULL, w, MAX_PATH) : rexps_module_name(p, NULL, w, MAX_PATH, 0);
        if (!n && pid && (h = (OpenProcess)(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid)) != NULL) {      /* (the handle may only be asked, not read with) */
            n = f ? f(h, NULL, w, MAX_PATH) : rexps_module_name(h, NULL, w, MAX_PATH, 0);
            CloseHandle(h);
        }
    }
    if (!n) return FALSE;
    w[n] = 0;
    if ((flags & 1) && w[1] == ':') {                                                    /* PROCESS_NAME_NATIVE: \Device\Harddisk0\Partition1\dir\file.exe */
        d[0] = w[0]; d[1] = ':'; d[2] = 0;
        if ((GetVersion() & 0x80000000UL) || !QueryDosDeviceW(d, t, MAX_PATH) || (DWORD)lstrlenW(t) + n > MAX_PATH * 2) { SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }
        lstrcatW(t, w + 2); lstrcpyW(w, t); n = (DWORD)lstrlenW(w);
    }
    if (n >= *size || !buf) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    memcpy(buf, w, (n + 1) * sizeof(WCHAR)); *size = n;
    return TRUE;
}
REXAPI BOOL WINAPI rex_QueryFullProcessImageNameA(HANDLE p, DWORD flags, LPSTR buf, PDWORD size)
{
    typedef BOOL (WINAPI *PQ)(HANDLE, DWORD, LPSTR, PDWORD); PQ host = (PQ)rexl_proc("KERNEL32.DLL", "QueryFullProcessImageNameA"); WCHAR w[MAX_PATH * 2]; DWORD n = MAX_PATH * 2; int k;
    if (host) return host(p, flags, buf, size);
    if (!size) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (!rex_QueryFullProcessImageNameW(p, flags, w, &n)) return FALSE;
    k = WideCharToMultiByte(CP_ACP, 0, w, (int)n, NULL, 0, NULL, NULL);
    if ((DWORD)k >= *size) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    if (!buf) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }          /* (the W form writes through it) */
    WideCharToMultiByte(CP_ACP, 0, w, (int)n, buf, k, NULL, NULL); buf[k] = 0; *size = (DWORD)k;
    return TRUE;
}
