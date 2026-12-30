/*
 * shimapi40.c - RetroExtender shim: job objects where the system has none
 *               (Windows NT 3.x / 4.0, Windows 9x)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Job objects came with Windows 2000.  Chromium puts its unsandboxed utility
 * processes (the network service among them) into a job that kills them when
 * the browser goes; when CreateJobObject fails, the launch fails, and on NT
 * 3.1 Electron restarted its network service in an endless loop without one
 * process being created.
 *
 * Here a job is an event object of its own (so the handle is a real handle:
 * waits, duplication and CloseHandle work; a named job is the event
 * "RexJob.<name>") with REXSHIM's record of it:
 *
 *   AssignProcessToJobObject   the process is kept (a duplicate of the
 *       handle); JOB_OBJECT_LIMIT_ACTIVE_PROCESS is enforced;
 *   JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE  the processes are terminated when the
 *       job handle is closed (CloseHandle is REXSHIM's on these systems) and
 *       when the process that made the job ends;
 *   TerminateJobObject, IsProcessInJob, OpenJobObject;
 *   QueryInformationJobObject  basic accounting (process counts; times from
 *       GetProcessTimes), the limits as set, the process id list;
 *   SetInformationJobObject  "one process at most", "ends with its last
 *       handle" and the flags that allow something; the completion port:
 *       JOB_OBJECT_MSG_EXIT_PROCESS and JOB_OBJECT_MSG_ACTIVE_PROCESS_ZERO are
 *       posted to it by a watcher thread.  Everything else that a job can
 *       limit (time, memory, more than one process, priority, the user
 *       interface) is refused with ERROR_NOT_SUPPORTED: nobody would keep to it.
 *
 * Windows 2000 has jobs, but not the one that ends with its last handle:
 * src/common/rexjob.h.
 */
#include <windows.h>
#define RJB_OWNER
#define RJB_ONE
#include "../common/rexjob.h"
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI

REXAPI DWORD WINAPI rex_GetProcessId(HANDLE h);                         /* shimapi.c */
BOOL WINAPI rex_PostQueuedCompletionStatus(HANDLE p, DWORD n, ULONG_PTR k, LPOVERLAPPED o);   /* shimapi11.c */

static FARPROC host40(const char *fn)
{
    HMODULE m = GetModuleHandleA("KERNEL32.DLL"), self = GetModuleHandleA("REXSHIM.DLL");
    FARPROC f; MEMORY_BASIC_INFORMATION mi; DWORD e = GetLastError();
    f = m ? GetProcAddress(m, fn) : NULL;
    SetLastError(e);
    if (f && self && VirtualQuery((LPCVOID)f, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) return NULL;
    return f;
}

int rexsh_ldrpath(char *out);                           /* shimapi95.c */
void rexsh_trace(const char *what, const char *name, DWORD a, DWORD b);

/* JOBOBJECT_BASIC_LIMIT_INFORMATION and the extended form, natural alignment as Windows' */
typedef struct { LARGE_INTEGER usr, jobusr; DWORD flags; SIZE_T minws, maxws; DWORD active; ULONG_PTR aff; DWORD prio, sched; } RX_JBLI;
typedef struct { RX_JBLI b; BYTE io[48]; SIZE_T procmem, jobmem, peakproc, peakjob; } RX_JELI;
#define JOBS_MAX 64
#define JOBPROCS_MAX 64
typedef struct {
    HANDLE h;                                   /* the event that is the job's handle */
    int helped;                                 /* a helper sees to its end (rexjob.h) */
    HANDLE dups[8]; int ndup;                   /* other handles to the same job, in this process */
    int out;                                    /* another process has one too: the helper (rexjob.h) sees to the job's end */
    RX_JELI limits;                             /* as set */
    char name[64];
    DWORD ui;
    HANDLE port; ULONG_PTR key;
    HANDLE proc[JOBPROCS_MAX]; DWORD pid[JOBPROCS_MAX]; int nproc;
    DWORD total, terminated;
    int zero_sent;
} RX_JOB;
static RX_JOB *g_jobs[JOBS_MAX];
static CRITICAL_SECTION g_jcs; static LONG volatile g_jcs_st;
static HANDLE g_jwake; static HANDLE g_jthread;
static void jlock(void) { rexl_cs_once(&g_jcs_st, &g_jcs); EnterCriticalSection(&g_jcs); }
#define junlock() LeaveCriticalSection(&g_jcs)

static DWORD jflags(RX_JOB *j) { return j->limits.b.flags; }
static RX_JOB *jfind(HANDLE h)
{
    int i, k;
    if (!h) return NULL;
    for (i = 0; i < JOBS_MAX; i++) if (g_jobs[i]) {
        if (g_jobs[i]->h == h) return g_jobs[i];
        for (k = 0; k < g_jobs[i]->ndup; k++) if (g_jobs[i]->dups[k] == h) return g_jobs[i];
    }
    return NULL;
}
static void jpost(RX_JOB *j, DWORD msg, DWORD pid)
{
    if (j->port) rex_PostQueuedCompletionStatus(j->port, msg, j->key, (LPOVERLAPPED)(ULONG_PTR)pid);
}
/* processes that ended since the last look; the caller holds the lock */
static void jreap(RX_JOB *j)
{
    int i;
    for (i = 0; i < j->nproc; ) {
        if (WaitForSingleObject(j->proc[i], 0) == WAIT_OBJECT_0) {
            DWORD pid = j->pid[i];
            CloseHandle(j->proc[i]);
            j->proc[i] = j->proc[j->nproc - 1]; j->pid[i] = j->pid[j->nproc - 1]; j->nproc--;
            j->terminated++;
            jpost(j, 7 /* JOB_OBJECT_MSG_EXIT_PROCESS */, pid);
            continue;
        }
        i++;
    }
    if (!j->nproc && j->total && !j->zero_sent) { jpost(j, 4 /* JOB_OBJECT_MSG_ACTIVE_PROCESS_ZERO */, 0); j->zero_sent = 1; }
}
/* the watcher: waits on every job process, posts the exit messages */
static DWORD WINAPI jwatch(LPVOID unused)
{
    (void)unused;
    for (;;) {
        HANDLE hs[MAXIMUM_WAIT_OBJECTS]; int n = 1, i, k;
        hs[0] = g_jwake;
        jlock();
        for (i = 0; i < JOBS_MAX; i++) if (g_jobs[i])
            for (k = 0; k < g_jobs[i]->nproc && n < MAXIMUM_WAIT_OBJECTS; k++) hs[n++] = g_jobs[i]->proc[k];
        junlock();
        if (WaitForMultipleObjects((DWORD)n, hs, FALSE, INFINITE) == WAIT_FAILED) Sleep(50);
        jlock();
        for (i = 0; i < JOBS_MAX; i++) if (g_jobs[i]) jreap(g_jobs[i]);
        junlock();
    }
}
static void jkill(RX_JOB *j, UINT code)
{
    int i;
    for (i = 0; i < j->nproc; i++) TerminateProcess(j->proc[i], code);
}

static HANDLE jcreate(const WCHAR *wname, const char *aname)
{
    char ev[300]; HANDLE h; RX_JOB *j; int i, slot = -1;
    if (wname || aname) {
        lstrcpyA(ev, "RexJob.");
        if (wname) WideCharToMultiByte(CP_ACP, 0, wname, -1, ev + 7, sizeof ev - 8, NULL, NULL);
        else rexl_strcpyn(ev + 7, aname, sizeof ev - 8);
        h = CreateEventA(NULL, TRUE, FALSE, ev);
    } else h = CreateEventA(NULL, TRUE, FALSE, NULL);
    if (!h) return NULL;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {       /* a job of that name: ours if made here */
        SetLastError(ERROR_ALREADY_EXISTS);
    }
    j = (RX_JOB *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *j);
    if (!j) { CloseHandle(h); SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    j->h = h;
    if (wname || aname) rexl_strcpyn(j->name, ev + 7, sizeof j->name);
    jlock();
    for (i = 0; i < JOBS_MAX; i++) if (!g_jobs[i]) { slot = i; break; }
    if (slot >= 0) g_jobs[slot] = j;
    if (!g_jwake) {
        DWORD tid;
        g_jwake = CreateEventA(NULL, FALSE, FALSE, NULL);
        if (g_jwake) g_jthread = CreateThread(NULL, 0, jwatch, NULL, 0, &tid);
    }
    junlock();
    if (slot < 0) { CloseHandle(h); HeapFree(GetProcessHeap(), 0, j); SetLastError(ERROR_NO_SYSTEM_RESOURCES); return NULL; }
    return h;
}
REXAPI HANDLE WINAPI rex_CreateJobObjectW(LPSECURITY_ATTRIBUTES sa, LPCWSTR name)
{
    typedef HANDLE (WINAPI *P)(LPSECURITY_ATTRIBUTES, LPCWSTR);
    P f = (P)host40("CreateJobObjectW");
    if (f) return f(sa, name);
    return jcreate(name, NULL);
}
REXAPI HANDLE WINAPI rex_CreateJobObjectA(LPSECURITY_ATTRIBUTES sa, LPCSTR name)
{
    typedef HANDLE (WINAPI *P)(LPSECURITY_ATTRIBUTES, LPCSTR);
    P f = (P)host40("CreateJobObjectA");
    if (f) return f(sa, name);
    return jcreate(NULL, name);
}
REXAPI HANDLE WINAPI rex_OpenJobObjectA(DWORD acc, BOOL inh, LPCSTR name)
{
    typedef HANDLE (WINAPI *P)(DWORD, BOOL, LPCSTR);
    P f = (P)host40("OpenJobObjectA");
    char ev[300]; HANDLE h; int i;
    if (f) return f(acc, inh, name);
    if (!name) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    lstrcpyA(ev, "RexJob."); rexl_strcpyn(ev + 7, name, sizeof ev - 8);
    h = OpenEventA(EVENT_ALL_ACCESS, inh, ev);
    if (!h) return NULL;
    jlock();                                            /* a job of this process: the new handle names it too */
    for (i = 0; i < JOBS_MAX; i++)
        if (g_jobs[i] && !lstrcmpiA(g_jobs[i]->name, name) && g_jobs[i]->ndup < 8) { g_jobs[i]->dups[g_jobs[i]->ndup++] = h; break; }
    junlock();
    return h;
}
REXAPI HANDLE WINAPI rex_OpenJobObjectW(DWORD acc, BOOL inh, LPCWSTR name)
{
    typedef HANDLE (WINAPI *P)(DWORD, BOOL, LPCWSTR);
    P f = (P)host40("OpenJobObjectW");
    char a[260];
    if (f) return f(acc, inh, name);
    if (!name) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    WideCharToMultiByte(CP_ACP, 0, name, -1, a, sizeof a, NULL, NULL);
    return rex_OpenJobObjectA(acc, inh, a);
}
REXAPI BOOL WINAPI rex_AssignProcessToJobObject(HANDLE job, HANDLE proc)
{
    typedef BOOL (WINAPI *P)(HANDLE, HANDLE);
    P f = (P)host40("AssignProcessToJobObject");
    RX_JOB *j; HANDLE d; DWORD lim, pid;
    if (f) return f(job, proc);
    jlock();
    j = jfind(job);
    if (!j) { junlock(); SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    jreap(j);
    lim = jflags(j);
    if ((lim & 0x00000008) && (DWORD)j->nproc >= j->limits.b.active) {   /* JOB_OBJECT_LIMIT_ACTIVE_PROCESS */
        junlock(); SetLastError(ERROR_NOT_ENOUGH_QUOTA); return FALSE;
    }
    if (j->nproc >= JOBPROCS_MAX) { junlock(); SetLastError(ERROR_NOT_ENOUGH_QUOTA); return FALSE; }
    if (!DuplicateHandle(GetCurrentProcess(), proc, GetCurrentProcess(), &d, 0, FALSE, DUPLICATE_SAME_ACCESS)) {
        junlock(); return FALSE;
    }
    pid = rex_GetProcessId(proc);
    if ((lim & 8) && !rjb_one(d, pid)) { DWORD e = GetLastError(); junlock(); CloseHandle(d); SetLastError(e); return FALSE; }     /* it starts no other */
    if ((lim & RJB_KILL) && !rjb_add((HANDLE)j, d)) { junlock(); CloseHandle(d); SetLastError(ERROR_NOT_ENOUGH_QUOTA); return FALSE; }
    j->proc[j->nproc] = d; j->pid[j->nproc] = pid; j->nproc++;
    j->total++; j->zero_sent = 0;
    jpost(j, 6 /* JOB_OBJECT_MSG_NEW_PROCESS */, pid);
    junlock();
    if (g_jwake) SetEvent(g_jwake);
    return TRUE;
}
REXAPI BOOL WINAPI rex_TerminateJobObject(HANDLE job, UINT code)
{
    typedef BOOL (WINAPI *P)(HANDLE, UINT);
    P f = (P)host40("TerminateJobObject");
    RX_JOB *j;
    if (f) return f(job, code);
    jlock();
    j = jfind(job);
    if (!j) { junlock(); SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    jkill(j, code);
    junlock();
    return TRUE;
}
REXAPI BOOL WINAPI rex_IsProcessInJob(HANDLE proc, HANDLE job, PBOOL res)
{
    typedef BOOL (WINAPI *P)(HANDLE, HANDLE, PBOOL);
    P f = (P)host40("IsProcessInJob");
    DWORD pid; int i, k;
    if (f) return f(proc, job, res);
    if (!res) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    *res = FALSE;
    pid = rex_GetProcessId(proc);
    jlock();
    for (i = 0; i < JOBS_MAX; i++) {
        RX_JOB *j = g_jobs[i];
        if (!j || (job && jfind(job) != j)) continue;
        jreap(j);
        for (k = 0; k < j->nproc; k++) if (j->pid[k] == pid) *res = TRUE;
    }
    junlock();
    return TRUE;
}
/* Windows 2000: a job that ends with its last handle (rexjob.h) */
static BOOL nt5set(BOOL (WINAPI *f)(HANDLE, int, LPVOID, DWORD), HANDLE job, int cls, LPVOID info, DWORD n)
{
    BYTE b[256]; DWORD e, v = GetVersion(), fl; char ldr[MAX_PATH + 16]; BOOL r = f(job, cls, info, n);
    if (sizeof(void *) != 4 || LOWORD(v) != 5 || (cls != 2 && cls != 9) || !info || n < 20 || n > sizeof b) return r;
    e = GetLastError(); memcpy(b, info, n); fl = *(DWORD *)(b + 16);
    if (r) { jlock(); rjb_free(job); junlock(); SetLastError(e); return r; }                          /* set without it: it does not end by itself any more */
    if (e != ERROR_INVALID_PARAMETER || !(fl & RJB_KILL)) { SetLastError(e); return FALSE; }
    *(DWORD *)(b + 16) = fl & ~RJB_KILL;
    if (!f(job, cls, b, n)) return FALSE;
    jlock(); r = rexsh_ldrpath(ldr) && rjb_guard(job, ldr, NULL); junlock();
    rexsh_trace(r ? "a job that ends with its last handle: by a helper" : "a job that ends with its last handle: refused, no helper", "", (DWORD)(ULONG_PTR)job, r ? 0 : GetLastError());
    if (!r) SetLastError(e);
    return r;
}
static BOOL nt5get(BOOL (WINAPI *f)(HANDLE, int, LPVOID, DWORD, LPDWORD), HANDLE job, int cls, LPVOID info, DWORD n, LPDWORD ret)
{
    BOOL r = f(job, cls, info, n, ret); DWORD e;
    if (!r || sizeof(void *) != 4 || LOWORD(GetVersion()) != 5 || (cls != 2 && cls != 9) || !job) return r;
    e = GetLastError(); jlock(); if (rjb_find(job) >= 0) *(DWORD *)((BYTE *)info + 16) |= RJB_KILL; junlock(); SetLastError(e);
    return r;
}
REXAPI BOOL WINAPI rex_SetInformationJobObject(HANDLE job, int cls, LPVOID info, DWORD n)
{
    typedef BOOL (WINAPI *P)(HANDLE, int, LPVOID, DWORD);
    P f = (P)host40("SetInformationJobObject");
    RX_JOB *j; BOOL ok = TRUE;
    if (f) return nt5set(f, job, cls, info, n);
    if (!info) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if ((cls == 2 && n == sizeof(RX_JBLI)) || (cls == 9 && n == sizeof(RX_JELI))) {
        const RX_JBLI *b = (const RX_JBLI *)info;
        if ((b->flags & ~0x3C08u) || ((b->flags & 8) && b->active > 1)) { rexsh_trace("job limits: this Windows has no jobs, refused", "", b->flags, b->active); SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }
    }
    if ((cls == 4 && n >= 4 && *(DWORD *)info) || cls == 5) { rexsh_trace("job limits on the user interface or security: refused", "", (DWORD)cls, *(DWORD *)info); SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }
    jlock();
    j = jfind(job);
    if (!j) { junlock(); SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if ((cls == 2 && n == sizeof(RX_JBLI)) || (cls == 9 && n == sizeof(RX_JELI))) {
        if (!(((const RX_JBLI *)info)->flags & RJB_KILL)) { if (j->helped) rjb_free((HANDLE)j); j->helped = 0; }
        else if (!j->helped) {                            /* ends with its last handle, and when this program is ended by force: a helper */
            char ldr[MAX_PATH + 16]; int i;
            if (!rexsh_ldrpath(ldr) || !rjb_guard(job, ldr, j)) { junlock(); rexsh_trace("a job that ends with its last handle: refused, no helper", "", (DWORD)(ULONG_PTR)job, 0); SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }
            j->helped = 1; for (i = 0; i < j->nproc; i++) rjb_add((HANDLE)j, j->proc[i]);
        }
    }
    switch (cls) {
    case 2:                                             /* JobObjectBasicLimitInformation */
        if (n != sizeof(RX_JBLI)) { ok = FALSE; break; }
        memcpy(&j->limits.b, info, sizeof(RX_JBLI));
        break;
    case 9:                                             /* JobObjectExtendedLimitInformation */
        if (n != sizeof(RX_JELI)) { ok = FALSE; break; }
        memcpy(&j->limits, info, sizeof(RX_JELI));
        break;
    case 4:                                             /* JobObjectBasicUIRestrictions */
        if (n < 4) { ok = FALSE; break; }
        memcpy(&j->ui, info, 4);
        break;
    case 7:                                             /* JobObjectAssociateCompletionPortInformation */
        if (n < 2 * sizeof(PVOID)) { ok = FALSE; break; }
        j->key = (ULONG_PTR)((PVOID *)info)[0];
        j->port = (HANDLE)((PVOID *)info)[1];
        break;
    case 6:                                             /* JobObjectEndOfJobTimeInformation */
        break;
    default:
        junlock(); SetLastError(ERROR_INVALID_PARAMETER); return FALSE;
    }
    if (ok && (cls == 2 || cls == 9) && (jflags(j) & 8)) { int i; for (i = 0; i < j->nproc; i++) rjb_one(j->proc[i], j->pid[i]); }
    junlock();
    if (!ok) SetLastError(ERROR_BAD_LENGTH);
    return ok;
}
REXAPI BOOL WINAPI rex_QueryInformationJobObject(HANDLE job, int cls, LPVOID info, DWORD n, LPDWORD ret)
{
    typedef BOOL (WINAPI *P)(HANDLE, int, LPVOID, DWORD, LPDWORD);
    P f = (P)host40("QueryInformationJobObject");
    RX_JOB *j; DWORD need = 0; BYTE *o = (BYTE *)info; int i;
    if (f) return nt5get(f, job, cls, info, n, ret);
    jlock();
    if (!job) {                                         /* the job of the calling process: none */
        junlock(); SetLastError(ERROR_INVALID_HANDLE); return FALSE;
    }
    j = jfind(job);
    if (!j) { junlock(); SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    jreap(j);
    switch (cls) {
    case 1: {                                           /* JobObjectBasicAccountingInformation (48 bytes) */
        LARGE_INTEGER u, k; DWORD cnt[4];
        need = 48;
        if (!info || n < need) break;
        u.QuadPart = k.QuadPart = 0;
        for (i = 0; i < j->nproc; i++) {
            FILETIME c, e, kt, ut;
            if (GetProcessTimes(j->proc[i], &c, &e, &kt, &ut)) {
                u.QuadPart += ((LONGLONG)ut.dwHighDateTime << 32) | ut.dwLowDateTime;
                k.QuadPart += ((LONGLONG)kt.dwHighDateTime << 32) | kt.dwLowDateTime;
            }
        }
        memset(o, 0, 48);
        memcpy(o, &u, 8); memcpy(o + 8, &k, 8); memcpy(o + 16, &u, 8); memcpy(o + 24, &k, 8);
        cnt[0] = 0; cnt[1] = j->total; cnt[2] = (DWORD)j->nproc; cnt[3] = j->terminated;
        memcpy(o + 32, cnt, 16);                        /* page faults, total, active, terminated */
        break;
    }
    case 2: need = sizeof(RX_JBLI); if (info && n >= need) memcpy(o, &j->limits.b, need); break;
    case 9: need = sizeof(RX_JELI); if (info && n >= need) memcpy(o, &j->limits, need); break;
    case 4: need = 4; if (info && n >= 4) memcpy(o, &j->ui, 4); break;
    case 3: {                                           /* JobObjectBasicProcessIdList */
        DWORD fit, m = (DWORD)j->nproc;
        need = 8 + m * sizeof(ULONG_PTR);
        if (!info || n < 8) { need = 8; break; }
        fit = (n - 8) / sizeof(ULONG_PTR);
        memcpy(o, &m, 4);
        if (fit > m) fit = m;
        memcpy(o + 4, &fit, 4);
        for (i = 0; i < (int)fit; i++) { ULONG_PTR p = j->pid[i]; memcpy(o + 8 + i * sizeof p, &p, sizeof p); }
        if (fit < m) { junlock(); if (ret) *ret = 8 + fit * sizeof(ULONG_PTR); SetLastError(ERROR_MORE_DATA); return FALSE; }
        need = 8 + fit * sizeof(ULONG_PTR);
        break;
    }
    default: junlock(); SetLastError(ERROR_INVALID_PARAMETER); return FALSE;
    }
    junlock();
    if (ret) *ret = need;
    if (!info || n < need) { SetLastError(ERROR_BAD_LENGTH); return FALSE; }
    return TRUE;
}

/* CloseHandle (shimapi26.c) asks here first: a job's last handle closed */
int rexsh_job_close(HANDLE h)
{
    int i, k; RX_JOB *j = NULL;
    if (!g_jcs_st) return 0;                            /* no job was ever made */
    jlock();
    for (i = 0; i < JOBS_MAX && !j; i++) if (g_jobs[i]) {
        if (g_jobs[i]->h == h) j = g_jobs[i];
        else for (k = 0; k < g_jobs[i]->ndup; k++)
            if (g_jobs[i]->dups[k] == h) { g_jobs[i]->dups[k] = g_jobs[i]->dups[--g_jobs[i]->ndup]; junlock(); return 0; }
    }
    if (!j) { junlock(); return 0; }
    if (j->ndup) { j->h = j->dups[--j->ndup]; junlock(); return 0; }   /* another handle still names it */
    if ((jflags(j) & RJB_KILL) && !j->out) jkill(j, 0); /* JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE */
    if (j->helped) { if (j->out) rjb_leave((HANDLE)j); else rjb_free((HANDLE)j); }
    for (k = 0; k < j->nproc; k++) CloseHandle(j->proc[k]);
    g_jobs[i - 1] = NULL;
    junlock();
    HeapFree(GetProcessHeap(), 0, j);
    return 0;                                           /* the event itself is closed by the caller */
}
/* DuplicateHandle (shimapi222.c) tells: th is another handle of what sh is; own: in this process */
void rexsh_job_dup(HANDLE sh, HANDLE th, int own)
{
    RX_JOB *j;
    if (!g_jcs_st) return;                              /* no job was ever made */
    jlock(); j = jfind(sh);
    if (j) { if (own && th && j->ndup < 8) j->dups[j->ndup++] = th; else j->out = 1; }
    junlock();
}
/* the process that made the jobs ends: its handles close, kill-on-close applies */
void rexsh_job_exit(void)
{
    int i;
    if (!g_jcs_st) return;
    for (i = 0; i < JOBS_MAX; i++)
        if (g_jobs[i] && (jflags(g_jobs[i]) & RJB_KILL) && !g_jobs[i]->out) jkill(g_jobs[i], 0);
}
/* asked by RexWantsOverride (shimapi17.c): Windows 2000 has these, without the job that ends with its last handle */
int rexsh_job40_override(const char *name)
{
    DWORD v = GetVersion();
    return sizeof(void *) == 4 && !(v & 0x80000000UL) && LOWORD(v) == 5 && (!rexl_ncmp(name, "SetInformationJobObject") || !rexl_ncmp(name, "QueryInformationJobObject"));
}
