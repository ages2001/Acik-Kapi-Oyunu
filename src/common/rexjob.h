/*
 * RetroExtender - a job that ends with its last handle, on Windows 2000; and a
 * process that may start no other, where the kernel has no jobs.
 * Shared by REXSHIM, REXCORE, REXLDR and REX64.EXE.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 *
 * JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE came with Windows XP; 2000 refuses it
 * with error 87 (measured, SP4).  A small helper of ours (REXLDR /JOBEND) has
 * the second handle of the job and looks how many there are, as the kernel
 * counts them: when its own is the only one left, it ends the job's processes.
 * So duplicates, handles given to children, NtClose and a program that crashes
 * or is ended by force count as they do on XP.  It looks four times a second.
 * Without jobs in the kernel (NT 3.x, 4.0, Windows 9x) the job is an event of
 * REXSHIM's (shimapi40.c): the helper gets a handle of every process in it and
 * ends them itself.  Windows 9x does not tell how many handles there are; there
 * the job ends when the program does that made it.
 *
 * "One process": the owner of the job marks a process with an event that lives
 * as long as that process; CreateProcess of REXCORE there asks for it.  Only
 * programs that RetroExtender runs are kept from it.
 */
#ifndef REXJOB_H
#define REXJOB_H
#include <windows.h>
#define RJB_KILL 0x2000u
#define RJB_PROCS 64
/* open handles of an object in the whole system; 0: not known */
static DWORD rjb_handles(HANDLE h)
{
    typedef LONG (WINAPI *Q)(HANDLE, int, void *, ULONG, ULONG *);
    Q q = (Q)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQueryObject"); DWORD b[14], n;       /* OBJECT_BASIC_INFORMATION: attributes, access, handles, pointers, ... */
    memset(b, 0, sizeof b);
    return q && q(h, 0, b, sizeof b, &n) >= 0 ? b[2] : 0;
}
#ifdef RJB_HELPER
/* REXLDR /JOBEND <program> <its handle of the job> <ready> <stop> <list of processes, or 0: the kernel knows them> */
static int rjb_main(const char *p)
{
    DWORD v[5], *l = NULL; HANDLE o, h[4]; int i, k, w9 = GetVersion() >> 31, gone; HMODULE m = GetModuleHandleA("KERNEL32.DLL");
    BOOL (WINAPI *end)(HANDLE, UINT) = (void *)GetProcAddress(m, "TerminateJobObject"), (WINAPI *less)(HANDLE, SIZE_T, SIZE_T) = (void *)GetProcAddress(m, "SetProcessWorkingSetSize");      /* (NT 3.1 has neither, and REXLDR starts there) */
    for (i = 0; i < 5; i++) { while (*p == ' ') p++; for (v[i] = 0; *p && *p != ' '; p++) v[i] = v[i] << 4 | (DWORD)(*p <= '9' ? *p - '0' : (*p | 32) - 'a' + 10); }
    if (!(o = OpenProcess(PROCESS_DUP_HANDLE | SYNCHRONIZE, FALSE, v[0]))) return 1;
    for (i = 0; i < (v[4] ? 4 : 3); i++) if (!DuplicateHandle(o, (HANDLE)(ULONG_PTR)v[i + 1], GetCurrentProcess(), &h[i], 0, FALSE, DUPLICATE_SAME_ACCESS)) return 2;
    if (v[4] ? !(l = (DWORD *)MapViewOfFile(h[3], FILE_MAP_WRITE, 0, 0, 0)) : !end) return 4;
    if (!w9 && !rjb_handles(h[0])) return 3;
    SetEvent(h[1]); CloseHandle(h[1]); if (less) less(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
    while (WaitForSingleObject(h[2], 250) == WAIT_TIMEOUT) {
        gone = w9 ? WaitForSingleObject(o, 0) == WAIT_OBJECT_0 : rjb_handles(h[0]) == 1;
        if (gone && !l) { end(h[0], 0); return 0; }
        for (k = 0; l && k < RJB_PROCS; k++) if (l[k]) {
            HANDLE q = (HANDLE)(ULONG_PTR)l[k]; if (gone) TerminateProcess(q, 0); else if (WaitForSingleObject(q, 0) != WAIT_OBJECT_0) continue;
            CloseHandle(q); l[k] = 0;                                  /* (only the program fills a place, only the helper empties one) */
        }
        if (gone) return 0;
    }
    return 0;
}
#endif
#ifdef RJB_OWNER
/* what object a handle of this process is: its address in the kernel, from the list of all handles (NT; 0: not known) */
static DWORD rjb_object(HANDLE h)
{
    typedef LONG (WINAPI *Q)(int, void *, ULONG, ULONG *);
    Q q = (Q)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQuerySystemInformation"); DWORD n = 0x10000, r = 0, i, me = GetCurrentProcessId() & 0xffff; LONG s; BYTE *b;
    if (!q) return 0;
    for (;;) {
        if (n > 0x4000000 || !(b = (BYTE *)HeapAlloc(GetProcessHeap(), 0, n))) return 0;
        if ((s = q(16 /* SystemHandleInformation */, b, n, NULL)) != (LONG)0xC0000004) break;
        HeapFree(GetProcessHeap(), 0, b); n *= 2;
    }
    if (s >= 0) for (i = 0; i < *(DWORD *)b && 20 + 16 * i <= n; i++) {
        BYTE *e = b + 4 + 16 * i;                                      /* process, -, type, flags, handle, object, access */
        if (*(WORD *)e == me && *(WORD *)(e + 6) == (WORD)(ULONG_PTR)h) { r = *(DWORD *)(e + 8); break; }
    }
    HeapFree(GetProcessHeap(), 0, b); return r;
}
/* the jobs of this program that a helper looks after.  job: the handle, or REXSHIM's record of it where the kernel has no jobs.  A closed handle's number can
 * come again for another job while the helper of the first still runs (it has other handles): so the object counts, not the number */
static struct { HANDLE job, stop, helper; DWORD *procs, obj; } rjb_t[64];
static void rjb_drop(int i) { CloseHandle(rjb_t[i].stop); CloseHandle(rjb_t[i].helper); if (rjb_t[i].procs) UnmapViewOfFile(rjb_t[i].procs); rjb_t[i].procs = NULL; rjb_t[i].helper = NULL; }
static int rjb_find(HANDLE job)
{
    int i;
    for (i = 0; i < 64; i++) if (rjb_t[i].helper) {
        if (WaitForSingleObject(rjb_t[i].helper, 0) == WAIT_OBJECT_0) rjb_drop(i);
        else if (rjb_t[i].job == job && job && (rjb_t[i].procs || rjb_object(job) == rjb_t[i].obj)) return i;
    }
    return -1;
}
/* the job no longer ends with its handles */
static void rjb_free(HANDLE job) { int i = rjb_find(job); if (i >= 0) { SetEvent(rjb_t[i].stop); rjb_drop(i); } }
/* the record of the job goes, the helper stays (another process has a handle) */
static void rjb_leave(HANDLE job) { int i = rjb_find(job); if (i >= 0) rjb_t[i].job = NULL; }
/* a process comes into a job that is an event (no jobs in the kernel) */
static BOOL rjb_add(HANDLE job, HANDLE proc)
{
    int i = rjb_find(job), k; HANDLE q;
    if (i < 0 || !rjb_t[i].procs) return FALSE;
    for (k = 0; k < RJB_PROCS; k++) if (!rjb_t[i].procs[k]) {
        if (!DuplicateHandle(GetCurrentProcess(), proc, rjb_t[i].helper, &q, 0, FALSE, DUPLICATE_SAME_ACCESS)) return FALSE;
        rjb_t[i].procs[k] = (DWORD)(ULONG_PTR)q; return TRUE;
    }
    return FALSE;
}
/* ldr: the whole path of REXLDR.EXE; rec: the record of the job where the kernel has none.  The caller holds a lock of its own */
static BOOL rjb_guard(HANDLE job, const char *ldr, void *rec)
{
    HANDLE w[2], stop; STARTUPINFOA si; PROCESS_INFORMATION pi; char c[MAX_PATH + 80], d[MAX_PATH]; int i, k; BOOL ok; HANDLE map = NULL; DWORD *l = NULL;
    int list = rec != NULL; DWORD obj = 0;
    if (rjb_find(list ? (HANDLE)rec : job) >= 0) return TRUE;
    if (!list && !(obj = rjb_object(job))) return FALSE;
    for (i = 0; i < 64 && rjb_t[i].helper; i++) ;
    if (i == 64 || lstrlenA(ldr) >= MAX_PATH) return FALSE;
    w[0] = CreateEventA(NULL, TRUE, FALSE, NULL); stop = CreateEventA(NULL, TRUE, FALSE, NULL);
    if (list) { map = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, RJB_PROCS * sizeof *l, NULL); l = map ? (DWORD *)MapViewOfFile(map, FILE_MAP_WRITE, 0, 0, 0) : NULL; }
    memset(&si, 0, sizeof si); si.cb = sizeof si; si.dwFlags = 0x80 /* no hourglass */;
    wsprintfA(c, "\"%s\" /JOBEND %x %x %x %x %x", ldr, GetCurrentProcessId(), (UINT)(ULONG_PTR)job, (UINT)(ULONG_PTR)w[0], (UINT)(ULONG_PTR)stop, (UINT)(ULONG_PTR)map);
    lstrcpyA(d, ldr); for (k = lstrlenA(d); k > 3 && d[k - 1] != '\\'; k--) ; d[k] = 0;
    /* (outside of the job this program is in itself, where that job allows it) */
    ok = w[0] && stop && (l || !list) && (CreateProcessA(ldr, c, NULL, NULL, FALSE, 0x01000000 /* CREATE_BREAKAWAY_FROM_JOB */, NULL, d, &si, &pi) || CreateProcessA(ldr, c, NULL, NULL, FALSE, 0, NULL, d, &si, &pi));
    if (ok) {
        CloseHandle(pi.hThread); w[1] = pi.hProcess;
        if (WaitForMultipleObjects(2, w, FALSE, 60000) == WAIT_OBJECT_0) { rjb_t[i].job = list ? (HANDLE)rec : job; rjb_t[i].obj = obj; rjb_t[i].stop = stop; rjb_t[i].helper = pi.hProcess; rjb_t[i].procs = l; CloseHandle(w[0]); if (map) CloseHandle(map); return TRUE; }
        TerminateProcess(pi.hProcess, 1); CloseHandle(pi.hProcess);
    }
    if (l) UnmapViewOfFile(l);
    if (map) CloseHandle(map);
    if (w[0]) CloseHandle(w[0]);
    if (stop) CloseHandle(stop);
    return FALSE;
}
#endif
#ifdef RJB_ONE
static void rjb_name(char *b, DWORD pid) { wsprintfA(b, "RexJob1/%lu", pid >> 31 ? ~pid : pid); }      /* (Windows 9x: the system's id or the one programs get, rexpid.h) */
/* the process pid (handle p) starts no other from now on */
static BOOL rjb_one(HANDLE p, DWORD pid)
{
    char b[32]; HANDLE e, q; BOOL ok;
    rjb_name(b, pid); e = CreateEventA(NULL, TRUE, FALSE, b); if (!e) return FALSE;
    ok = DuplicateHandle(GetCurrentProcess(), e, p, &q, 0, FALSE, DUPLICATE_SAME_ACCESS);
    CloseHandle(e); return ok;
}
#endif
#ifdef RJB_CHILD
/* may this process start another?  (asked before each: the mark can come at any moment) */
static BOOL rjb_may(void)
{
    char b[32]; HANDLE e; DWORD v = GetVersion(), le;
    if (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) >= 5) return TRUE;                 /* the kernel has jobs */
    le = GetLastError(); { DWORD id = GetCurrentProcessId(); wsprintfA(b, "RexJob1/%lu", id >> 31 ? ~id : id); }
    e = OpenEventA(SYNCHRONIZE, FALSE, b); SetLastError(le);
    if (!e) return TRUE;
    CloseHandle(e); SetLastError(1816 /* ERROR_NOT_ENOUGH_QUOTA, as Windows */); return FALSE;
}
#endif
#endif
