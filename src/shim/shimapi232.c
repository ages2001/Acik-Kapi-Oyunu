/*
 * shimapi232.c - RetroExtender shim, batch 232: what is asked about a thread, memory of any process
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   ntdll     NtQueryInformationThread NtSetInformationThread: the information classes of Windows
 *             NT 3.5 up to 10 the running system does not know
 *   kernel32  VirtualAllocEx VirtualFreeEx (Windows NT 4.0) for every process: the system calls
 *             take a process since the first Windows NT
 *             ReadProcessMemory: "only part of it", the error of Windows 2000 and later
 *
 * The rule for a class: a question gets the true answer; a wish that is
 * fulfilled anyway, or is only a hint, succeeds; every other one fails with
 * what an older Windows says.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
#define S_CLASS232   ((LONG)0xC0000003L)          /* STATUS_INVALID_INFO_CLASS       */
#define S_LEN232     ((LONG)0xC0000004L)          /* STATUS_INFO_LENGTH_MISMATCH     */
#define S_AV232      ((LONG)0xC0000005L)          /* STATUS_ACCESS_VIOLATION         */
#define S_PARAM232   ((LONG)0xC000000DL)          /* STATUS_INVALID_PARAMETER        */
#define S_SMALL232   ((LONG)0xC0000023L)          /* STATUS_BUFFER_TOO_SMALL         */
#define S_PRIV232    ((LONG)0xC0000061L)          /* STATUS_PRIVILEGE_NOT_HELD       */
#define S_NOT232     ((LONG)0xC00000BBL)          /* STATUS_NOT_SUPPORTED            */
typedef LONG (WINAPI *QT232)(HANDLE, int, PVOID, ULONG, PULONG);
typedef LONG (WINAPI *PST232)(HANDLE, int, PVOID, ULONG);
typedef struct { LONG status; PVOID teb; HANDLE pid, tid; ULONG_PTR mask; LONG prio, base; } TB232;                 /* THREAD_BASIC_INFORMATION */
typedef struct { USHORT len, max; PWSTR s; } US232;
int rexsh_desc_get(DWORD tid, WCHAR *out, int cch); LONG rexsh_desc_put(DWORD tid, const WCHAR *s, int n);         /* shimapi208.c */
DWORD WINAPI rex_SetThreadIdealProcessor(HANDLE h, DWORD n); BOOL WINAPI rex_QueryThreadCycleTime(HANDLE h, PULONGLONG t);
static BOOL no232(DWORD e) { SetLastError(e); return FALSE; }
static DWORD nterr232(LONG st) { typedef ULONG (WINAPI *P)(LONG); P f = (P)rexl_proc("NTDLL.DLL", "RtlNtStatusToDosError"); return f ? f(st) : ERROR_GEN_FAILURE; }

/* what was wished for a thread and is only a hint, by its number */
#define KEEP232 64
static struct { DWORD tid; BYTE hidden, io, page; } g_k232[KEEP232]; static int g_n232; static CRITICAL_SECTION g_cs232; static LONG g_i232;
static void keep232(DWORD tid, int hidden, int io, int page)                           /* -1: leave */
{
    int i;
    rexl_cs_once(&g_i232, &g_cs232); EnterCriticalSection(&g_cs232);
    for (i = 0; i < KEEP232 && g_k232[i].tid != tid; i++) ;
    if (i == KEEP232) { i = g_n232++ % KEEP232; g_k232[i].tid = tid; g_k232[i].hidden = 0; g_k232[i].io = 2; g_k232[i].page = 5; }
    if (hidden >= 0) g_k232[i].hidden = (BYTE)hidden;
    if (io >= 0) g_k232[i].io = (BYTE)io;
    if (page >= 0) g_k232[i].page = (BYTE)page;
    LeaveCriticalSection(&g_cs232);
}
static int kept232(DWORD tid, int what)
{
    int i, r = what == 0 ? 0 : what == 1 ? 2 : 5;
    rexl_cs_once(&g_i232, &g_cs232); EnterCriticalSection(&g_cs232);
    for (i = 0; i < KEEP232; i++) if (g_k232[i].tid == tid) { r = what == 0 ? g_k232[i].hidden : what == 1 ? g_k232[i].io : g_k232[i].page; break; }
    LeaveCriticalSection(&g_cs232);
    return r;
}
/* The function a thread of this process began with.  CreateThread puts it at
 * the top of the new stack: [top - 0Ch] on NT 3.1 (seen in the stacks of a
 * dozen threads); the first thread has nothing there, it began at the
 * program's entry point. */
static LONG start232(const TB232 *b, ULONG_PTR *out)
{
#ifdef _WIN64
    (void)b; (void)out; return S_CLASS232;
#else
    DWORD top, v; const BYTE *m = (const BYTE *)GetModuleHandleA(NULL); MEMORY_BASIC_INFORMATION mi;
    if ((DWORD)(ULONG_PTR)b->pid != GetCurrentProcessId() || !b->teb || IsBadReadPtr(b->teb, 16)) return S_CLASS232;
    top = ((DWORD *)b->teb)[1]; if (!top || IsBadReadPtr((void *)(top - 16), 16)) return S_CLASS232;
    v = *(DWORD *)(top - 12);
    if (v && VirtualQuery((void *)v, &mi, sizeof mi) && mi.State == MEM_COMMIT && (mi.Protect & 0xF0)) { *out = v; return 0; }
    if (v) return S_CLASS232;
    *out = (ULONG_PTR)(m + ((const IMAGE_NT_HEADERS *)(m + ((const IMAGE_DOS_HEADER *)m)->e_lfanew))->OptionalHeader.AddressOfEntryPoint);
    return 0;
#endif
}
#define NEED232(n) do { if (len != (ULONG)(n)) return S_LEN232; if (!buf) return S_AV232; if (ret) *ret = (ULONG)(n); } while (0)
REXAPI LONG WINAPI rex_NtQueryInformationThread(HANDLE h, int cls, PVOID buf, ULONG len, PULONG ret)
{
    QT232 f = (QT232)rexl_proc("NTDLL.DLL", "NtQueryInformationThread"); TB232 b; LONG st; ULONG n; DWORD tid;
    if (!f) return (LONG)0xC0000002L;
    st = f(h, cls, buf, len, ret); if (st != S_CLASS232 || cls < 8) return st;
    memset(&b, 0, sizeof b); st = f(h, 0, &b, sizeof b, &n); if (st < 0) return st;
    tid = (DWORD)(ULONG_PTR)b.tid;
    switch (cls) {
    case 9: { ULONG_PTR s = 0; st = start232(&b, &s); if (st < 0) return st; NEED232(sizeof s); *(ULONG_PTR *)buf = s; return 0; }                 /* ThreadQuerySetWin32StartAddress */
    case 14: NEED232(4); *(ULONG *)buf = 0; return 0;                                  /* ThreadPriorityBoost: "off" is no */
    case 17: NEED232(1); *(BYTE *)buf = (BYTE)kept232(tid, 0); return 0;               /* ThreadHideFromDebugger */
    case 18: NEED232(4); *(ULONG *)buf = 0; return 0;                                  /* ThreadBreakOnTermination */
    case 20: NEED232(4); *(ULONG *)buf = b.status != STILL_ACTIVE; return 0;           /* ThreadIsTerminated */
    case 22: NEED232(4); *(ULONG *)buf = (ULONG)kept232(tid, 1); return 0;             /* ThreadIoPriority */
    case 23: { ULONGLONG t = 0; NEED232(16); rex_QueryThreadCycleTime(h, &t); ((ULONGLONG *)buf)[0] = t; ((ULONGLONG *)buf)[1] = 0; return 0; }          /* ThreadCycleTime */
    case 24: NEED232(4); *(ULONG *)buf = (ULONG)kept232(tid, 2); return 0;             /* ThreadPagePriority */
    case 25: NEED232(4); *(LONG *)buf = b.base; return 0;                              /* ThreadActualBasePriority */
    case 30: case 41: { typedef struct { ULONG_PTR m; WORD g, r[3]; } GA; NEED232(sizeof(GA)); memset(buf, 0, sizeof(GA)); ((GA *)buf)->m = b.mask; return 0; }              /* ThreadGroupInformation */
    case 33: { DWORD i = rex_SetThreadIdealProcessor(h, sizeof(void *) == 8 ? 64 : 32); NEED232(4); if (i == 0xFFFFFFFFUL) i = 0; ((BYTE *)buf)[0] = ((BYTE *)buf)[1] = 0; ((BYTE *)buf)[2] = (BYTE)i; ((BYTE *)buf)[3] = 0; return 0; }      /* ThreadIdealProcessorEx */
    case 35: { DWORD c = 0; NEED232(4); if (tid != GetCurrentThreadId()) { c = SuspendThread(h); if (c == 0xFFFFFFFFUL) return (LONG)0xC0000022L; ResumeThread(h); } *(ULONG *)buf = c; return 0; }       /* ThreadSuspendCount */
    case 38: {                                                                         /* ThreadNameInformation */
        int k = rexsh_desc_get(tid, NULL, 0); US232 *u = (US232 *)buf;
        n = (ULONG)sizeof *u + (ULONG)k * sizeof(WCHAR); if (ret) *ret = n;
        if (len < n) return S_SMALL232;
        if (!buf) return S_AV232;
        u->s = (PWSTR)(u + 1); if (k) rexsh_desc_get(tid, u->s, k); u->len = u->max = (USHORT)(k * sizeof(WCHAR));
        return 0;
    }
    case 42: NEED232(4); *(ULONG *)buf = 0; return 0;                                  /* ThreadDynamicCodePolicyInfo: every thread may make code */
    }
    return S_CLASS232;
}
LONG rexsh_ntsetthread244(HANDLE t, ULONG cls, PVOID b, ULONG n);                     /* the systems based on DOS */
HANDLE rexsh_low_use(HANDLE t, HANDLE *mine); void rexsh_low_done(HANDLE mine);
REXAPI LONG WINAPI rex_NtSetInformationThread(HANDLE h, int cls, PVOID buf, ULONG len)
{
    PST232 f = (PST232)rexl_proc("NTDLL.DLL", "NtSetInformationThread"); QT232 q = (QT232)rexl_proc("NTDLL.DLL", "NtQueryInformationThread"); TB232 b; LONG st; ULONG n, v; DWORD tid;
    if (!f && (GetVersion() & 0x80000000UL)) return rexsh_ntsetthread244(h, (ULONG)cls, buf, len);
    if (!f || !q) return (LONG)0xC0000002L;
    if (cls == 5 && buf && len == sizeof(HANDLE)) {                                    /* ThreadImpersonationToken: a sandbox's low one (shimapi463.c) */
        HANDLE m, u = rexsh_low_use(*(HANDLE *)buf, &m); if (!u && m) return (LONG)0xC0000022L; st = f(h, cls, &u, len); rexsh_low_done(m); return st;
    }
    st = f(h, cls, buf, len); if (st != S_CLASS232 || cls < 8) return st;
    memset(&b, 0, sizeof b); st = q(h, 0, &b, sizeof b, &n); if (st < 0) return st;
    tid = (DWORD)(ULONG_PTR)b.tid;
    if (cls == 17) {                                                                   /* ThreadHideFromDebugger: nobody is looking, or it cannot be hidden */
        typedef LONG (WINAPI *QP)(HANDLE, int, PVOID, ULONG, PULONG); QP p = (QP)rexl_proc("NTDLL.DLL", "NtQueryInformationProcess"); ULONG_PTR port = 0;
        if (len) return S_LEN232;
        if (p && p(GetCurrentProcess(), 7, &port, sizeof port, &n) >= 0 && port) return S_NOT232;
        keep232(tid, 1, -1, -1);
        return 0;
    }
    if (cls == 38) {
        US232 *u = (US232 *)buf;
        if (len != sizeof *u) return S_LEN232;
        if (!u || (u->len && !u->s)) return S_AV232;
        return rexsh_desc_put(tid, u->s, u->len / (int)sizeof(WCHAR));
    }
    if (cls == 30) {
        typedef struct { ULONG_PTR m; WORD g, r[3]; } GA; GA *g = (GA *)buf;
        if (len != sizeof *g) return S_LEN232;
        if (!g) return S_AV232;
        return g->g || !g->m ? S_PARAM232 : f(h, 4, &g->m, sizeof g->m);               /* ThreadAffinityMask */
    }
    if (cls != 13 && cls != 14 && cls != 18 && cls != 22 && cls != 24 && cls != 33) return S_CLASS232;
    if (len != 4) return S_LEN232;
    if (!buf) return S_AV232;
    v = *(ULONG *)buf;
    switch (cls) {
    case 13: v = rex_SetThreadIdealProcessor(h, v); return v == 0xFFFFFFFFUL ? S_PARAM232 : (LONG)v;
    case 33: v = rex_SetThreadIdealProcessor(h, ((BYTE *)buf)[2]); return v == 0xFFFFFFFFUL || *(WORD *)buf ? S_PARAM232 : 0;
    case 14: return v ? S_NOT232 : 0;                                                  /* the boost cannot be turned off here */
    case 18: return v ? S_PRIV232 : 0;
    case 22: if (v > 4) return S_PARAM232; if (v > 2) return S_PRIV232; keep232(tid, -1, (int)v, -1); return 0;
    case 24: if (!v || v > 5) return S_PARAM232; keep232(tid, -1, -1, (int)v); return 0;
    }
    return S_CLASS232;
}

/* ======================================================================== */
/*  Memory of any process                                                   */
/* ======================================================================== */
typedef LONG (WINAPI *PAV232)(HANDLE, PVOID *, ULONG_PTR, SIZE_T *, ULONG, ULONG); typedef LONG (WINAPI *PFV232)(HANDLE, PVOID *, SIZE_T *, ULONG);
REXAPI LPVOID WINAPI rex_VirtualAllocEx(HANDLE p, LPVOID a, SIZE_T n, DWORD type, DWORD prot)
{
    typedef LPVOID (WINAPI *P)(HANDLE, LPVOID, SIZE_T, DWORD, DWORD); P h = (P)rexl_proc("KERNEL32.DLL", "VirtualAllocEx"); PAV232 f; PVOID b = a; SIZE_T k = n; LONG st; SYSTEM_INFO si; DWORD v = GetVersion(), old;
    if (h) return h(p, a, n, type, prot);
    if (v & 0x80000000UL) { if (p == GetCurrentProcess()) return VirtualAlloc(a, n, type, prot); SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return NULL; }
    f = (PAV232)rexl_proc("NTDLL.DLL", "NtAllocateVirtualMemory"); if (!f) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return NULL; }
    GetSystemInfo(&si); if ((prot & 0x40000000UL) && (prot & 0xF0)) prot &= ~0x40000000UL;       /* PAGE_TARGETS_INVALID: see REXCORE's VirtualAlloc */
    if (!n || (a && (ULONG_PTR)a < (ULONG_PTR)si.lpMinimumApplicationAddress)) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    st = f(p, &b, 0, &k, type, prot);
    if (st < 0 && (type & 0x00300000UL)) { b = a; k = n; st = f(p, &b, 0, &k, type & ~0x00300000UL, prot); }           /* MEM_WRITE_WATCH, MEM_TOP_DOWN: as REXCORE's VirtualAlloc */
    if (st < 0 && a && type == 0x00080000UL) {                                         /* MEM_RESET: the contents may go, and may stay */
        MEMORY_BASIC_INFORMATION mi; BYTE *q = (BYTE *)((ULONG_PTR)a & ~(ULONG_PTR)(si.dwPageSize - 1)), *end = (BYTE *)a + n; PVOID all = NULL; b = q;
        while (q < end && VirtualQueryEx(p, q, &mi, sizeof mi) && mi.State != MEM_FREE && (!all || mi.AllocationBase == all)) { all = mi.AllocationBase; q = (BYTE *)mi.BaseAddress + mi.RegionSize; }
        if (q >= end) return b;
        SetLastError(ERROR_INVALID_ADDRESS); return NULL;
    }
    if (st < 0) { SetLastError(nterr232(st)); return NULL; }
    if (a && (type & MEM_COMMIT) && LOBYTE(LOWORD(v)) == 3) VirtualProtectEx(p, b, k, prot, &old);                      /* pages committed before get the new protection too */
    return b;
}
REXAPI BOOL WINAPI rex_VirtualFreeEx(HANDLE p, LPVOID a, SIZE_T n, DWORD type)
{
    typedef BOOL (WINAPI *P)(HANDLE, LPVOID, SIZE_T, DWORD); P h = (P)rexl_proc("KERNEL32.DLL", "VirtualFreeEx"); PFV232 f; PVOID b = a; SIZE_T k = n; LONG st;
    if (h) return h(p, a, n, type);
    if (GetVersion() & 0x80000000UL) return p == GetCurrentProcess() ? VirtualFree(a, n, type) : no232(ERROR_CALL_NOT_IMPLEMENTED);
    f = (PFV232)rexl_proc("NTDLL.DLL", "NtFreeVirtualMemory"); if (!f) return no232(ERROR_CALL_NOT_IMPLEMENTED);
    if ((type != MEM_DECOMMIT && type != MEM_RELEASE) || (type == MEM_RELEASE && n)) return no232(ERROR_INVALID_PARAMETER);
    st = f(p, &b, &k, type);
    return st < 0 ? no232(nterr232(st)) : TRUE;
}
/* memory that is not there, or not all of it: Windows 2000 and later say "only
 * part of it was read" and mean both; NT 3.1 says "invalid access" (Wine's
 * virtual memory test) */
REXAPI BOOL WINAPI rex_ReadProcessMemory(HANDLE p, LPCVOID a, LPVOID b, SIZE_T n, SIZE_T *got)
{
    BOOL r = ReadProcessMemory(p, a, b, n, got); DWORD e;
    if (r) return TRUE;
    e = GetLastError(); if (e == ERROR_NOACCESS && b && !IsBadWritePtr(b, n)) { e = ERROR_PARTIAL_COPY; if (got) *got = 0; }
    return no232(e);
}
