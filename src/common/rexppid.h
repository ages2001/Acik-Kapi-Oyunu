/*
 * rexppid.h - which process started which, for Windows NT 3.1
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows NT 3.1 does not tell a process's parent: neither the process list
 * (NtQuerySystemInformation class 5, +48h) nor NtQueryInformationProcess
 * (InheritedFromUniqueProcessId) has a number there, both say 0 (measured
 * with src/test/tltest.c).  Programs ask for it.  Microsoft's .NET Framework
 * 3.5 SP1 setup looks in the folder of the program that started it for the
 * packages it is to install; without a parent it wants to download them.
 *
 * REXCORE and REXLDR therefore write down every process they start: its id,
 * its parent's and the time of its creation, in a section that all programs
 * of a session share.  An id is given out again as soon as its process has
 * ended, so a line only counts for a process created at that very time.
 * The new process gets a handle to the section, whether RetroExtender runs
 * in it or not: the section stays as long as one of them lives.  It is
 * created suspended and goes on when its line is written - it could ask
 * before CreateProcess has come back (seen on NT 3.1):
 *
 *     DWORD f = rexpp_flags(flags);
 *     ok = CreateProcess(..., f, ..., pi);
 *     if (ok) { rexpp_note(pi, GetCurrentProcessId()); rexpp_go(pi, flags); }
 *
 * A process whose start nobody wrote down (one that Program Manager started)
 * has the parent 0, as before.  On every other Windows nothing is done here.
 */
#ifndef REXPPID_H
#define REXPPID_H
#include <windows.h>

#define REXPP_N 2048                                     /* (NT 3.1's ids are small numbers, given out from the lowest free one) */
typedef struct { DWORD pid, ppid, lo, hi; } REXPP_E;
static HANDLE g_rexpp_h;

static REXPP_E *rexpp_tab(int make)
{
    static REXPP_E *t; DWORD v = GetVersion();
    if (t) return t;
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 || HIBYTE(LOWORD(v)) >= 50) return NULL;
    if (!g_rexpp_h) g_rexpp_h = make ? CreateFileMappingA((HANDLE)(LONG_PTR)-1, NULL, PAGE_READWRITE, 0, REXPP_N * sizeof(REXPP_E), "REX_PPIDS")
                                     : OpenFileMappingA(FILE_MAP_READ | FILE_MAP_WRITE, FALSE, "REX_PPIDS");
    if (g_rexpp_h) t = (REXPP_E *)MapViewOfFile(g_rexpp_h, FILE_MAP_READ | FILE_MAP_WRITE, 0, 0, 0);
    return t;
}
/* the time a process was created (KERNEL_USER_TIMES.CreateTime) */
static int rexpp_born(HANDLE h, DWORD *lo, DWORD *hi)
{
    typedef LONG (WINAPI *QIP)(HANDLE, ULONG, PVOID, ULONG, PULONG);
    QIP q = (QIP)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQueryInformationProcess"); DWORD t[8]; ULONG n = 0;
    if (!q || q(h, 4 /* ProcessTimes */, t, sizeof t, &n) < 0) return 0;
    *lo = t[0]; *hi = t[1];
    return 1;
}
/* the parent of a process created at that time, 0: not known */
static DWORD rexpp_of(DWORD pid, DWORD lo, DWORD hi)
{
    REXPP_E *t = rexpp_tab(0), *e;
    if (!t || !pid) return 0;
    e = &t[pid % REXPP_N];
    return e->pid == pid && e->lo == lo && e->hi == hi ? e->ppid : 0;
}
static void rexpp_note(const PROCESS_INFORMATION *pi, DWORD ppid)
{
    REXPP_E *t, *e; DWORD lo, hi, le = GetLastError(); HANDLE x;
    if (pi && pi->hProcess && pi->dwProcessId && (t = rexpp_tab(1)) != NULL && rexpp_born(pi->hProcess, &lo, &hi)) {
        e = &t[pi->dwProcessId % REXPP_N];
        e->pid = 0; e->ppid = ppid; e->lo = lo; e->hi = hi; e->pid = pi->dwProcessId;
        DuplicateHandle(GetCurrentProcess(), g_rexpp_h, pi->hProcess, &x, 0, FALSE, DUPLICATE_SAME_ACCESS);
    }
    SetLastError(le);
}
/* the flags for CreateProcess, and the end of the pause they make */
static DWORD rexpp_flags(DWORD flags) { return rexpp_tab(1) ? flags | CREATE_SUSPENDED : flags; }
static void rexpp_go(const PROCESS_INFORMATION *pi, DWORD flags)
{
    DWORD le = GetLastError();
    if (rexpp_tab(1) && !(flags & CREATE_SUSPENDED) && pi) ResumeThread(pi->hThread);
    SetLastError(le);
}
#endif
