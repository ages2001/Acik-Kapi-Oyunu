/*
 * shimapi195.c - RetroExtender shim: rights for processes and threads that
 * came with Windows Vista; the list of unloaded DLLs
 * by ages2001
 *
 * OpenProcess, OpenThread, DuplicateHandle, NtOpenProcess, NtOpenThread and
 * NtDuplicateObject on every Windows NT before Vista:
 *
 *   PROCESS_QUERY_LIMITED_INFORMATION (1000h), THREAD_QUERY_LIMITED_-
 *   INFORMATION (0800h), THREAD_SET_LIMITED_INFORMATION (0400h) and what
 *   Windows 8 added are not known there, and neither are PROCESS_ALL_ACCESS
 *   and THREAD_ALL_ACCESS as today's headers have them (1FFFFFh).  Measured
 *   on NT 3.1: OpenProcess fails with ERROR_ACCESS_DENIED; DuplicateHandle
 *   succeeds with a handle that has no rights at all, so what it was made for
 *   fails (Chrome 159 duplicates its own handle this way, asks for its times
 *   and ended itself).  The wish is put in the older system's words: a
 *   "limited" right becomes the full one it was taken from, bits without a
 *   meaning go.  A process the full right is refused for stays closed.
 *
 * RtlGetUnloadEventTrace (Windows XP), RtlGetUnloadEventTraceEx (Vista):
 *   where NTDLL keeps no record of unloaded DLLs the list is an empty one -
 *   the form it has in a process that has unloaded nothing.  XP has the first
 *   of the two only: the second gives its list then, 16 entries of 84 bytes.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "rexlegacy.h"

#define REXAPI
HANDLE WINAPI rex_OpenProcess(DWORD access, BOOL inherit, DWORD pid);           /* shimapi.c */

typedef struct { WORD len, max; WCHAR *s; } USTR195;
typedef struct { HANDLE proc, thread; } CID195;
static FARPROC nt195(const char *n) { HMODULE m = GetModuleHandleA("NTDLL.DLL"); return m ? GetProcAddress(m, n) : NULL; }
static int old195(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 6; }

/* the rights asked for in the words of this system (process: thread = 0) */
DWORD rexsh_rights195(DWORD a, int thread)
{
    if (!(a & 0xFC00) || !old195()) return a;
    if (thread) {
        if (a & 0x0800) a |= THREAD_QUERY_INFORMATION;
        if (a & 0x0400) a |= THREAD_SET_INFORMATION;
        if (a & 0x1000) a |= THREAD_SUSPEND_RESUME;                     /* THREAD_RESUME */
        return a & ~0xFC00UL;
    }
    if (a & 0x1000) a |= PROCESS_QUERY_INFORMATION;
    if (a & 0x2000) a |= PROCESS_SET_INFORMATION;                       /* PROCESS_SET_LIMITED_INFORMATION */
    return a & ~0xF000UL;
}
/* what is behind a handle of this process: 'P', 'T' or 0 */
static int kind195(HANDLE h)
{
    static LONG (WINAPI *q)(HANDLE, ULONG, PVOID, ULONG, PULONG); ULONG b[80], n = 0; USTR195 *u = (USTR195 *)b;
    if (h == GetCurrentProcess()) return 'P';
    if (h == GetCurrentThread()) return 'T';
    if (!q && (*(FARPROC *)&q = nt195("NtQueryObject")) == NULL) return 0;
    if (q(h, 2 /* ObjectTypeInformation */, b, sizeof b, &n) < 0 || !u->s) return 0;
    if (u->len == 14 && !memcmp(u->s, L"Process", 14)) return 'P';
    return u->len == 12 && !memcmp(u->s, L"Thread", 12) ? 'T' : 0;
}
/* the same for a handle h of process sp that is about to be duplicated */
DWORD rexsh_duprights195(HANDLE sp, HANDLE h, DWORD acc, DWORD opt)
{
    HANDLE x; int k;
    if ((opt & DUPLICATE_SAME_ACCESS) || !(acc & 0xFC00) || !old195()) return acc;         /* (no other object has rights up there) */
    if (sp == GetCurrentProcess() || h == GetCurrentProcess() || h == GetCurrentThread()) k = kind195(h);
    else {
        DWORD e = GetLastError(); k = 0;
        if (DuplicateHandle(sp, h, GetCurrentProcess(), &x, 0, FALSE, DUPLICATE_SAME_ACCESS)) { k = kind195(x); CloseHandle(x); }
        SetLastError(e);
    }
    return k ? rexsh_rights195(acc, k == 'T') : acc;
}
REXAPI BOOL WINAPI rex_DuplicateHandle(HANDLE sp, HANDLE h, HANDLE tp, LPHANDLE out, DWORD acc, BOOL inh, DWORD opt)
{
    return DuplicateHandle(sp, h, tp, out, rexsh_duprights195(sp, h, acc, opt), inh, opt);
}
REXAPI LONG WINAPI rex_NtOpenProcess(PHANDLE out, DWORD acc, PVOID oa, CID195 *cid)
{
    LONG (WINAPI *f)(PHANDLE, DWORD, PVOID, CID195 *); HANDLE h;
    *(FARPROC *)&f = nt195("NtOpenProcess");
    if (f) return f(out, rexsh_rights195(acc, 0), oa, cid);
    if (!out || !cid) return (LONG)0xC000000DL;                         /* STATUS_INVALID_PARAMETER */
    h = rex_OpenProcess(acc, oa && (((const ULONG *)oa)[3] & 2) != 0, (DWORD)(ULONG_PTR)cid->proc);
    if (!h) return GetLastError() == ERROR_ACCESS_DENIED ? (LONG)0xC0000022L : (LONG)0xC000000BL;          /* STATUS_INVALID_CID */
    *out = h;
    return 0;
}
int rexsh_rights195_override(const char *n)
{
    if ((n[0] != 'O' && n[0] != 'D' && n[0] != 'N') || !old195()) return 0;
    return !rexl_ncmp(n, "OpenProcess") || !rexl_ncmp(n, "OpenThread") || !rexl_ncmp(n, "DuplicateHandle") ||
           !rexl_ncmp(n, "NtOpenProcess") || !rexl_ncmp(n, "NtOpenThread") || !rexl_ncmp(n, "NtDuplicateObject");
}

/* ---- unloaded DLLs --------------------------------------------------------- */
typedef struct { PVOID base; SIZE_T size; ULONG seq, stamp, sum; WCHAR name[32]; ULONG ver[2]; } UNL195;     /* RTL_UNLOAD_EVENT_TRACE since Vista */
static UNL195 g_unl195[16]; static PVOID g_unlat195;
REXAPI PVOID WINAPI rex_RtlGetUnloadEventTrace(void)
{
    PVOID (WINAPI *f)(void);
    *(FARPROC *)&f = nt195("RtlGetUnloadEventTrace");
    return f ? f() : (PVOID)g_unl195;
}
REXAPI void WINAPI rex_RtlGetUnloadEventTraceEx(PULONG *size, PULONG *count, PVOID *trace)
{
    static ULONG sz = sizeof(UNL195), n = 16; void (WINAPI *f)(PULONG *, PULONG *, PVOID *);
    *(FARPROC *)&f = nt195("RtlGetUnloadEventTraceEx");
    if (f) { f(size, count, trace); return; }
    if (nt195("RtlGetUnloadEventTrace")) { g_unlat195 = rex_RtlGetUnloadEventTrace(); sz = 84; }
    /* (the address of the variable that has the list's address; NULL in it: nothing was unloaded) */
    *size = &sz; *count = &n; *trace = (PVOID)&g_unlat195;
}
