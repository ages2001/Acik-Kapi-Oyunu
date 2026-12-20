/*
 * shimapi6.c - RetroExtender missing-API implementations, batch 6
 * by ages2001
 *
 * The Vista / Windows 7 kernel32 surface that current VC++ 2019-2022 runtimes
 * (msvcp140 14.2x+) and current Java 8 builds import, rebuilt on primitives
 * that Windows 2000 and XP already have:
 *
 *   Thread pool (Vista)   CreateThreadpoolWork/Timer/Wait, Submit/Set/Wait-
 *                         For/Close*, the *WhenCallbackReturns family
 *                         -> QueueUserWorkItem, CreateTimerQueueTimer,
 *                            RegisterWaitForSingleObject (all NT 5.0)
 *   Synchronisation       CreateEventExW/A, CreateSemaphoreExW, CreateMutexExW,
 *                         InitializeCriticalSectionEx, FlushProcessWriteBuffers
 *   Files                 GetFileInformationByHandleEx, SetFileInformationByHandle
 *                         -> NtQueryInformationFile / NtSetInformationFile
 *                         CreateSymbolicLinkW/A (no symbolic links: fails)
 *   psapi aliases (Win7)  K32EnumProcessModules, K32GetModuleFileNameExA/W, ...
 *                         -> psapi.dll
 *   advapi32 (XP)         SaferiIsExecutableFileType
 *   ncrypt.dll (Vista)    CNG key storage: whole-DLL redirect target; every
 *                         call reports NTE_NOT_SUPPORTED (no CNG providers)
 *
 * All non-core DLLs are resolved at run time.
 */
#define _WIN32_WINNT 0x0600
#define WINVER       0x0600
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI
#ifndef ERROR_NOT_SUPPORTED
#define ERROR_NOT_SUPPORTED 50L
#endif

static FARPROC proc6(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll);
    if (!m) m = LoadLibraryA(dll);
    return m ? GetProcAddress(m, fn) : NULL;
}

/* ======================================================================== */
/*  Thread pool                                                             */
/* ======================================================================== */
typedef struct rex_tpinst {         /* PTP_CALLBACK_INSTANCE */
    HMODULE freelib; HANDLE setevent; HANDLE relsem; LONG relcount;
    HANDLE relmutex; CRITICAL_SECTION *leavecs;
} REX_TPI;

typedef void (CALLBACK *REX_WORKCB)(REX_TPI *, PVOID, void *);
typedef void (CALLBACK *REX_SIMPLECB)(void *inst, PVOID ctx);   /* PTP_SIMPLE_CALLBACK */
typedef void (CALLBACK *REX_WAITCB)(REX_TPI *, PVOID, void *, DWORD);

typedef struct rex_tp {
    int kind;                   /* 1 work, 2 timer, 3 wait, 4 simple callback */
    void *cb; PVOID ctx;
    LONG pending;               /* queued or running callbacks */
    LONG closing;
    HANDLE idle;                /* signalled while pending == 0 */
    HANDLE timer;               /* timer-queue timer / RegisterWait handle */
    HANDLE cancel;              /* thread fallback: cancels the armed wait */
    HANDLE obj;                 /* thread fallback: object waited for */
    DWORD due, period;          /* thread fallback: timer arming */
    CRITICAL_SECTION lock;
} REX_TP;

/* NT 5.0 thread-pool primitives, used when the host has them; NT 3.x/4.0
 * and 9x get a dedicated thread per armed timer/wait and per work item */
typedef BOOL (WINAPI *P_QUWI)(LPTHREAD_START_ROUTINE, PVOID, ULONG);
typedef BOOL (WINAPI *P_CTQT)(PHANDLE, HANDLE, WAITORTIMERCALLBACK, PVOID, DWORD, DWORD, ULONG);
typedef BOOL (WINAPI *P_DTQT)(HANDLE, HANDLE, HANDLE);
typedef BOOL (WINAPI *P_RWSO)(PHANDLE, HANDLE, WAITORTIMERCALLBACK, PVOID, ULONG, ULONG);
typedef BOOL (WINAPI *P_UWE)(HANDLE, HANDLE);
#define K32P(T, n) ((T)proc6("KERNEL32.DLL", n))

static REX_TP *tp_new(int kind, void *cb, PVOID ctx)
{
    REX_TP *t = (REX_TP *)LocalAlloc(LPTR, sizeof *t);
    if (!t) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    t->kind = kind; t->cb = cb; t->ctx = ctx;
    t->idle = CreateEventA(NULL, TRUE, TRUE, NULL);
    InitializeCriticalSection(&t->lock);
    return t;
}

static void tp_free(REX_TP *t)
{
    CloseHandle(t->idle);
    DeleteCriticalSection(&t->lock);
    LocalFree(t);
}

static void tp_begin(REX_TP *t)
{
    if (rexl_add((long volatile *)&t->pending, 1) == 1) ResetEvent(t->idle);
}

static void tp_end(REX_TP *t)
{
    if (InterlockedDecrement(&t->pending) == 0) {
        SetEvent(t->idle);
        if (t->closing) tp_free(t);          /* Close* deferred the free */
    }
}

static void tpi_finish(REX_TPI *i)
{
    if (i->leavecs) LeaveCriticalSection(i->leavecs);
    if (i->relmutex) ReleaseMutex(i->relmutex);
    if (i->relsem) ReleaseSemaphore(i->relsem, i->relcount, NULL);
    if (i->setevent) SetEvent(i->setevent);
    if (i->freelib) FreeLibrary(i->freelib);
}

static void tp_fire(REX_TP *t, DWORD waitres)
{
    REX_TPI i;
    memset(&i, 0, sizeof i);
    if (t->kind == 3) ((REX_WAITCB)t->cb)(&i, t->ctx, t, waitres);
    else if (t->kind == 4) ((REX_SIMPLECB)t->cb)(&i, t->ctx);
    else              ((REX_WORKCB)t->cb)(&i, t->ctx, t);
    tpi_finish(&i);
}

static DWORD WINAPI work_thunk(PVOID p)
{
    REX_TP *t = (REX_TP *)p;
    tp_fire(t, 0);
    tp_end(t);
    return 0;
}

static BOOL queue_work(REX_TP *t)
{
    P_QUWI q = K32P(P_QUWI, "QueueUserWorkItem");
    if (q) return q(work_thunk, t, 0x10 /* WT_EXECUTELONGFUNCTION */);
    {
        DWORD id; HANDLE th = CreateThread(NULL, 0, work_thunk, t, 0, &id);
        if (!th) return FALSE;
        CloseHandle(th);
        return TRUE;
    }
}

static void CALLBACK tq_thunk(PVOID p, BOOLEAN timedout)
{
    REX_TP *t = (REX_TP *)p;
    if (t->closing) return;
    tp_begin(t);
    tp_fire(t, timedout ? WAIT_TIMEOUT : WAIT_OBJECT_0);
    tp_end(t);
}

/* thread fallback for one armed timer or wait: what the thread needs is
 * given to it when it is made (a disarm can come before the thread runs and
 * clears t->cancel; the thread waits on its own copy) */
typedef struct { REX_TP *t; HANDLE cancel, obj; DWORD due, period; } REX_ARM;
static DWORD WINAPI arm_thread(PVOID p)
{
    REX_ARM a = *(REX_ARM *)p;
    REX_TP *t = a.t;
    DWORD wait = a.due;                      /* (tp_arm counted this thread already) */
    LocalFree(p);
    for (;;) {
        DWORD r;
        if (t->kind == 3) {
            HANDLE hs[2]; hs[0] = a.cancel; hs[1] = a.obj;
            r = WaitForMultipleObjects(2, hs, FALSE, wait);
            if (r == WAIT_OBJECT_0 || r == WAIT_FAILED) break;
            if (!t->closing) tp_fire(t, r == WAIT_TIMEOUT ? WAIT_TIMEOUT : WAIT_OBJECT_0);
            break;                           /* waits are one-shot */
        }
        r = WaitForSingleObject(a.cancel, wait);
        if (r != WAIT_TIMEOUT) break;
        if (!t->closing) tp_fire(t, 0);
        if (!a.period) break;
        wait = a.period;
    }
    CloseHandle(a.cancel);
    tp_end(t);
    return 0;
}

/* arm (due != NULL) or disarm a timer/wait; caller holds t->lock */
static void tp_disarm(REX_TP *t)
{
    if (t->timer) {
        if (t->kind == 2) { P_DTQT d = K32P(P_DTQT, "DeleteTimerQueueTimer"); if (d) d(NULL, t->timer, NULL); }
        else              { P_UWE u = K32P(P_UWE, "UnregisterWaitEx"); if (u) u(t->timer, NULL); }
        t->timer = NULL;
    }
    if (t->cancel) { SetEvent(t->cancel); t->cancel = NULL; }   /* thread closes it */
}

static void tp_arm(REX_TP *t, DWORD due, DWORD period, HANDLE obj)
{
    P_CTQT ct = K32P(P_CTQT, "CreateTimerQueueTimer");
    P_RWSO rw = K32P(P_RWSO, "RegisterWaitForSingleObject");
    if (t->kind == 2 && ct && ct(&t->timer, NULL, tq_thunk, t, due, period, 0x10)) return;
    if (t->kind == 3 && rw && rw(&t->timer, obj, tq_thunk, t, due, 0x08 | 0x10)) return;
    {   /* WT_EXECUTEONLYONCE | WT_EXECUTELONGFUNCTION above; thread here */
        DWORD id; HANDLE th; REX_ARM *a = (REX_ARM *)LocalAlloc(LPTR, sizeof *a);
        if (!a) return;
        t->cancel = CreateEventA(NULL, TRUE, FALSE, NULL);
        t->due = due; t->period = period; t->obj = obj;
        a->t = t; a->cancel = t->cancel; a->obj = obj; a->due = due; a->period = period;
        /* the armed thread counts from here: a Close* before the thread runs
         * must not free what it is about to read */
        tp_begin(t);
        th = CreateThread(NULL, 0, arm_thread, a, 0, &id);
        if (th) CloseHandle(th); else { CloseHandle(t->cancel); t->cancel = NULL; LocalFree(a); tp_end(t); }
    }
}

/* FILETIME due time -> milliseconds from now (negative = relative) */
static DWORD due_ms(const FILETIME *ft)
{
    LONGLONG v = ((LONGLONG)ft->dwHighDateTime << 32) | ft->dwLowDateTime;
    if (v < 0) return (DWORD)((-v + 9999) / 10000);
    if (v == 0) return 0;
    {
        SYSTEMTIME st; FILETIME now; LONGLONG n;
        GetSystemTime(&st); SystemTimeToFileTime(&st, &now);   /* NT 3.1-safe */
        n = ((LONGLONG)now.dwHighDateTime << 32) | now.dwLowDateTime;
        return v > n ? (DWORD)((v - n + 9999) / 10000) : 0;
    }
}

/* -- work -- */
REXAPI void *WINAPI rex_CreateThreadpoolWork(void *cb, PVOID ctx, void *env)
{ (void)env; return tp_new(1, cb, ctx); }

REXAPI void WINAPI rex_SubmitThreadpoolWork(void *w)
{
    REX_TP *t = (REX_TP *)w;
    tp_begin(t);
    if (!queue_work(t)) tp_end(t);
}

REXAPI BOOL WINAPI rex_TrySubmitThreadpoolCallback(void *cb, PVOID ctx, void *env)
{   /* a one-shot work item that frees itself; the simple callback takes
     * (instance, context) and, being CALLBACK (stdcall), removes two
     * arguments only - it is called with two (kind 4).  Measured: a third one
     * left the stack 4 bytes off, and Process Explorer's work thread on NT 3.1
     * returned into a heap address */
    REX_TP *t = tp_new(4, cb, ctx);
    (void)env;
    if (!t) return FALSE;
    t->closing = 1;
    tp_begin(t);
    if (!queue_work(t)) { tp_end(t); return FALSE; }
    return TRUE;
}

REXAPI void WINAPI rex_WaitForThreadpoolWorkCallbacks(void *w, BOOL cancel)
{ (void)cancel; WaitForSingleObject(((REX_TP *)w)->idle, INFINITE); }

static void tp_close(REX_TP *t)
{
    if (!t) return;
    InterlockedIncrement(&t->pending);       /* hold off a racing tp_end */
    t->closing = 1;
    EnterCriticalSection(&t->lock);
    tp_disarm(t);
    LeaveCriticalSection(&t->lock);
    tp_end(t);                               /* frees now, or after the last */
}

REXAPI void WINAPI rex_CloseThreadpoolWork(void *w) { tp_close((REX_TP *)w); }

/* -- timer -- */
REXAPI void *WINAPI rex_CreateThreadpoolTimer(void *cb, PVOID ctx, void *env)
{ (void)env; return tp_new(2, cb, ctx); }

REXAPI void WINAPI rex_SetThreadpoolTimer(void *tm, FILETIME *due, DWORD period, DWORD window)
{
    REX_TP *t = (REX_TP *)tm;
    (void)window;
    EnterCriticalSection(&t->lock);
    tp_disarm(t);
    if (due) tp_arm(t, due_ms(due), period, NULL);
    LeaveCriticalSection(&t->lock);
}

REXAPI BOOL WINAPI rex_IsThreadpoolTimerSet(void *tm)
{ REX_TP *t = (REX_TP *)tm; return t->timer != NULL || t->cancel != NULL; }

REXAPI void WINAPI rex_WaitForThreadpoolTimerCallbacks(void *tm, BOOL cancel)
{
    REX_TP *t = (REX_TP *)tm;
    if (cancel) { EnterCriticalSection(&t->lock); tp_disarm(t); LeaveCriticalSection(&t->lock); }
    WaitForSingleObject(t->idle, INFINITE);
}

REXAPI void WINAPI rex_CloseThreadpoolTimer(void *tm) { tp_close((REX_TP *)tm); }

/* -- wait -- */
REXAPI void *WINAPI rex_CreateThreadpoolWait(void *cb, PVOID ctx, void *env)
{ (void)env; return tp_new(3, cb, ctx); }

REXAPI void WINAPI rex_SetThreadpoolWait(void *wt, HANDLE h, FILETIME *timeout)
{
    REX_TP *t = (REX_TP *)wt;
    EnterCriticalSection(&t->lock);
    tp_disarm(t);
    if (h) tp_arm(t, timeout ? due_ms(timeout) : INFINITE, 0, h);
    LeaveCriticalSection(&t->lock);
}

REXAPI void WINAPI rex_WaitForThreadpoolWaitCallbacks(void *wt, BOOL cancel)
{
    REX_TP *t = (REX_TP *)wt;
    if (cancel) { EnterCriticalSection(&t->lock); tp_disarm(t); LeaveCriticalSection(&t->lock); }
    WaitForSingleObject(t->idle, INFINITE);
}

REXAPI void WINAPI rex_CloseThreadpoolWait(void *wt) { tp_close((REX_TP *)wt); }

/* -- callback-instance helpers -- */
REXAPI void WINAPI rex_FreeLibraryWhenCallbackReturns(void *inst, HMODULE m)
{ if (inst) ((REX_TPI *)inst)->freelib = m; }
REXAPI void WINAPI rex_SetEventWhenCallbackReturns(void *inst, HANDLE e)
{ if (inst) ((REX_TPI *)inst)->setevent = e; }
REXAPI void WINAPI rex_ReleaseSemaphoreWhenCallbackReturns(void *inst, HANDLE s, DWORD n)
{ if (inst) { ((REX_TPI *)inst)->relsem = s; ((REX_TPI *)inst)->relcount = (LONG)n; } }
REXAPI void WINAPI rex_ReleaseMutexWhenCallbackReturns(void *inst, HANDLE m)
{ if (inst) ((REX_TPI *)inst)->relmutex = m; }
REXAPI void WINAPI rex_LeaveCriticalSectionWhenCallbackReturns(void *inst, CRITICAL_SECTION *cs)
{ if (inst) ((REX_TPI *)inst)->leavecs = cs; }
REXAPI BOOL WINAPI rex_CallbackMayRunLong(void *inst) { (void)inst; return TRUE; }
REXAPI void WINAPI rex_DisassociateCurrentThreadFromCallback(void *inst) { (void)inst; }

/* ======================================================================== */
/*  Synchronisation                                                         */
/* ======================================================================== */
LPCWSTR rexsh_objname_w(LPCWSTR n);                   /* shimapi96.c: no "Global\\" before Windows 2000 */
LPCSTR rexsh_objname_a(LPCSTR n);
REXAPI HANDLE WINAPI rex_CreateEventExW(LPSECURITY_ATTRIBUTES sa, LPCWSTR name, DWORD flags, DWORD acc)
{ (void)acc; return CreateEventW(sa, (flags & 1) != 0, (flags & 2) != 0, rexsh_objname_w(name)); }
REXAPI HANDLE WINAPI rex_CreateEventExA(LPSECURITY_ATTRIBUTES sa, LPCSTR name, DWORD flags, DWORD acc)
{ (void)acc; return CreateEventA(sa, (flags & 1) != 0, (flags & 2) != 0, rexsh_objname_a(name)); }
REXAPI HANDLE WINAPI rex_CreateSemaphoreExW(LPSECURITY_ATTRIBUTES sa, LONG init, LONG max,
                                            LPCWSTR name, DWORD flags, DWORD acc)
{ (void)flags; (void)acc; return CreateSemaphoreW(sa, init, max, rexsh_objname_w(name)); }
REXAPI HANDLE WINAPI rex_CreateMutexExW(LPSECURITY_ATTRIBUTES sa, LPCWSTR name, DWORD flags, DWORD acc)
{ (void)acc; return CreateMutexW(sa, (flags & 1) != 0, rexsh_objname_w(name)); }

REXAPI BOOL WINAPI rex_InitializeCriticalSectionEx(CRITICAL_SECTION *cs, DWORD spin, DWORD flags)
{
    typedef BOOL (WINAPI *P)(CRITICAL_SECTION *, DWORD);
    P f = (P)proc6("KERNEL32.DLL", "InitializeCriticalSectionAndSpinCount");
    (void)flags;
    if (f) return f(cs, spin);
    InitializeCriticalSection(cs);
    return TRUE;
}

/* Every processor that runs this process serialises its stores: changing
 * the protection of a touched page makes the kernel shoot down the TLB entry
 * on all of them (an inter-processor interrupt), the classic portable way to
 * get the effect of the Vista call. */
REXAPI void WINAPI rex_FlushProcessWriteBuffers(void)
{
    static volatile LONG *page;
    static CRITICAL_SECTION cs; static LONG init;
    DWORD old;
    if (rexl_cas((long volatile *)&init, 2, 0) == 0) { InitializeCriticalSection(&cs); init = 1; }
    while (init != 1) Sleep(0);
    EnterCriticalSection(&cs);
    if (!page) page = (volatile LONG *)VirtualAlloc(NULL, 4096, MEM_COMMIT, PAGE_READWRITE);
    if (page) {
        VirtualProtect((LPVOID)page, 4096, PAGE_READWRITE, &old);
        InterlockedIncrement((LONG *)page);
        VirtualProtect((LPVOID)page, 4096, PAGE_NOACCESS, &old);
    }
    LeaveCriticalSection(&cs);
}

/* ======================================================================== */
/*  Files                                                                   */
/* ======================================================================== */
typedef struct { LONG Status; ULONG_PTR Information; } REX_IOSB;
typedef LONG (WINAPI *NTQIF)(HANDLE, REX_IOSB *, PVOID, ULONG, int);
typedef LONG (WINAPI *NTQDF)(HANDLE, HANDLE, PVOID, PVOID, REX_IOSB *, PVOID, ULONG, int,
                             BOOLEAN, PVOID, BOOLEAN);
typedef ULONG (WINAPI *RTLERR)(LONG);

static BOOL nt_fail(LONG st)
{
    RTLERR e = (RTLERR)proc6("ntdll.dll", "RtlNtStatusToDosError");
    SetLastError(e ? e(st) : ERROR_GEN_FAILURE);
    return FALSE;
}

/* FILE_INFO_BY_HANDLE_CLASS -> FILE_INFORMATION_CLASS (identical layouts) */
static int map_query(int c)
{
    switch (c) {
    case 0:  return 4;     /* FileBasicInfo         -> FileBasicInformation      */
    case 1:  return 5;     /* FileStandardInfo      -> FileStandardInformation   */
    case 2:  return 9;     /* FileNameInfo          -> FileNameInformation       */
    case 7:  return 22;    /* FileStreamInfo        -> FileStreamInformation     */
    case 8:  return 28;    /* FileCompressionInfo   -> FileCompressionInformation*/
    case 9:  return 35;    /* FileAttributeTagInfo  -> FileAttributeTagInformation */
    default: return -1;
    }
}

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);   /* shimapi25.c: REX_TRACE=file */
LONG WINAPI rex_NtQueryInformationFile(HANDLE h, void *io, PVOID buf, ULONG len, int cls);
REXAPI BOOL WINAPI rex_GetFileInformationByHandleEx(HANDLE h, int cls, LPVOID buf, DWORD size)
{
    REX_IOSB io; LONG st; int c;
    if (cls == 10 || cls == 11) {          /* FileIdBothDirectory(Restart)Info */
        NTQDF q = (NTQDF)proc6("ntdll.dll", "NtQueryDirectoryFile");
        if (!q) { SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }
        st = q(h, NULL, NULL, NULL, &io, buf, size, 37 /* FileIdBothDirectoryInformation */,
               FALSE, NULL, (BOOLEAN)(cls == 11));
        return st >= 0 ? TRUE : nt_fail(st);
    }
    c = map_query(cls);
    if (c < 0) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    {
        NTQIF q = (NTQIF)proc6("ntdll.dll", "NtQueryInformationFile");
        if (!q) q = (NTQIF)rex_NtQueryInformationFile;    /* Windows 9x: shimapi31.c */
        if (!q) { SetLastError(ERROR_NOT_SUPPORTED); rexsh_trace("GetFileInformationByHandleEx", "no NtQueryInformationFile", (DWORD)cls, size); return FALSE; }
        st = q(h, &io, buf, size, c);
        if (st < 0) rexsh_trace("GetFileInformationByHandleEx", "status", (DWORD)cls, (DWORD)st);
        return st >= 0 ? TRUE : nt_fail(st);
    }
}

REXAPI BOOL WINAPI rex_SetFileInformationByHandle(HANDLE h, int cls, LPVOID buf, DWORD size)
{
    typedef LONG (WINAPI *NTSIF)(HANDLE, REX_IOSB *, PVOID, ULONG, int);
    NTSIF s = (NTSIF)proc6("ntdll.dll", "NtSetInformationFile");
    REX_IOSB io; LONG st; int c;
    if (!s) { SetLastError(ERROR_NOT_SUPPORTED); rexsh_trace("SetFileInformationByHandle", "no NtSetInformationFile", (DWORD)cls, size); return FALSE; }
    switch (cls) {
    case 0: c = 4;  break;     /* FileBasicInfo       -> FileBasicInformation       */
    case 4: c = 13; break;     /* FileDispositionInfo -> FileDispositionInformation */
    case 5: c = 19; break;     /* FileAllocationInfo  -> FileAllocationInformation  */
    case 6: c = 20; break;     /* FileEndOfFileInfo   -> FileEndOfFileInformation   */
    case 3: {                  /* FileRenameInfo: DOS path -> NT path */
        typedef BOOLEAN (WINAPI *DOS2NT)(LPCWSTR, void *, PWSTR *, void *);
        typedef struct { USHORT Length, MaximumLength; PWSTR Buffer; } USTR;
        typedef void (WINAPI *FREEUS)(USTR *);
        DOS2NT d2n = (DOS2NT)proc6("ntdll.dll", "RtlDosPathNameToNtPathName_U");
        FREEUS fus = (FREEUS)proc6("ntdll.dll", "RtlFreeUnicodeString");
        const BYTE *in = (const BYTE *)buf;
        const DWORD off = (DWORD)(2 * sizeof(HANDLE));      /* after Replace+Root */
        DWORD nlen = *(const DWORD *)(in + off);
        WCHAR name[MAX_PATH + 1]; USTR nt; BYTE *ri;
        if (!d2n || nlen / 2 >= MAX_PATH) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
        memcpy(name, in + off + 4, nlen); name[nlen / 2] = 0;
        if (*(HANDLE const *)(in + sizeof(HANDLE)) != NULL || name[0] == '\\' && name[1] == '?') {
            c = 10; break;     /* relative to a root handle or already NT: as is */
        }
        if (!d2n(name, &nt, NULL, NULL)) { SetLastError(ERROR_PATH_NOT_FOUND); return FALSE; }
        ri = (BYTE *)LocalAlloc(LPTR, off + 4 + nt.Length + 2);
        if (!ri) { if (fus) fus(&nt); SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
        memcpy(ri, in, off);
        *(DWORD *)(ri + off) = nt.Length;
        memcpy(ri + off + 4, nt.Buffer, nt.Length);
        st = s(h, &io, ri, off + 4 + nt.Length, 10 /* FileRenameInformation */);
        LocalFree(ri);
        if (fus) fus(&nt);
        return st >= 0 ? TRUE : nt_fail(st);
    }
    default: SetLastError(ERROR_INVALID_PARAMETER); return FALSE;
    }
    st = s(h, &io, buf, size, c);
    return st >= 0 ? TRUE : nt_fail(st);
}

/* no symbolic links before Vista */
REXAPI BOOLEAN WINAPI rex_CreateSymbolicLinkW(LPCWSTR l, LPCWSTR t, DWORD f)
{ (void)l;(void)t;(void)f; SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }
REXAPI BOOLEAN WINAPI rex_CreateSymbolicLinkA(LPCSTR l, LPCSTR t, DWORD f)
{ (void)l;(void)t;(void)f; SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }

/* ======================================================================== */
/*  psapi aliases exported by Windows 7's kernel32                          */
/* ======================================================================== */
/* PSAPI.DLL's function where the system has that DLL (Windows 2000 and
 * later, NT 4.0 with the redistributable); REXSHIM's own otherwise
 * (rexps_*, shimapi29.c). */
BOOL  rexps_enum_processes(DWORD *ids, DWORD cb, DWORD *ret);
BOOL  rexps_enum_modules(HANDLE p, HMODULE *m, DWORD cb, DWORD *need);
DWORD rexps_module_name(HANDLE p, HMODULE m, WCHAR *buf, DWORD n, int base_only);
BOOL  rexps_module_info(HANDLE p, HMODULE m, void *mi, DWORD cb);
BOOL  rexps_memory_info(HANDLE p, DWORD *pmc, DWORD cb);
DWORD rexps_image_name(HANDLE p, WCHAR *buf, DWORD n);
DWORD rexps_mapped_name(HANDLE p, void *addr, WCHAR *buf, DWORD n);
BOOL  rexps_empty_ws(HANDLE p);
/* the ANSI forms of the name functions: through a wide buffer */
static DWORD ps_name_a(DWORD k, const WCHAR *w, LPSTR b, DWORD n)
{
    int r;
    if (!k) return 0;
    if (!b || !n) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; }
    r = WideCharToMultiByte(CP_ACP, 0, w, -1, b, (int)n, NULL, NULL);
    if (!r) { b[n - 1] = 0; return n - 1; }             /* did not fit: cut, as the system cuts */
    return (DWORD)(r - 1);
}
static DWORD ps_modname_a(HANDLE p, HMODULE m, LPSTR b, DWORD n, int base)
{ WCHAR w[MAX_PATH]; return ps_name_a(rexps_module_name(p, m, w, MAX_PATH, base), w, b, n); }
static DWORD ps_mapped_a(HANDLE p, LPVOID a, LPSTR b, DWORD n)
{ WCHAR w[MAX_PATH + 32]; return ps_name_a(rexps_mapped_name(p, a, w, MAX_PATH + 32), w, b, n); }
static DWORD ps_image_a(HANDLE p, LPSTR b, DWORD n)
{ WCHAR w[MAX_PATH + 32]; return ps_name_a(rexps_image_name(p, w, MAX_PATH + 32), w, b, n); }

#define PSAPI_FWD(name, real, ret, params, args, own) \
    REXAPI ret WINAPI rex_##name params \
    { typedef ret (WINAPI *P) params; P f = (P)proc6("PSAPI.DLL", real); \
      if (f) return f args; return own; }
PSAPI_FWD(K32EnumProcessModules, "EnumProcessModules", BOOL,
          (HANDLE p, HMODULE *m, DWORD cb, LPDWORD need), (p, m, cb, need), rexps_enum_modules(p, m, cb, need))
PSAPI_FWD(K32EnumProcesses, "EnumProcesses", BOOL, (DWORD *ids, DWORD cb, LPDWORD ret), (ids, cb, ret),
          rexps_enum_processes(ids, cb, ret))
PSAPI_FWD(K32GetModuleFileNameExA, "GetModuleFileNameExA", DWORD,
          (HANDLE p, HMODULE m, LPSTR b, DWORD n), (p, m, b, n), ps_modname_a(p, m, b, n, 0))
PSAPI_FWD(K32GetModuleFileNameExW, "GetModuleFileNameExW", DWORD,
          (HANDLE p, HMODULE m, LPWSTR b, DWORD n), (p, m, b, n), rexps_module_name(p, m, b, n, 0))
PSAPI_FWD(K32GetModuleBaseNameA, "GetModuleBaseNameA", DWORD,
          (HANDLE p, HMODULE m, LPSTR b, DWORD n), (p, m, b, n), ps_modname_a(p, m, b, n, 1))
PSAPI_FWD(K32GetModuleBaseNameW, "GetModuleBaseNameW", DWORD,
          (HANDLE p, HMODULE m, LPWSTR b, DWORD n), (p, m, b, n), rexps_module_name(p, m, b, n, 1))
PSAPI_FWD(K32GetModuleInformation, "GetModuleInformation", BOOL,
          (HANDLE p, HMODULE m, PVOID i, DWORD cb), (p, m, i, cb), rexps_module_info(p, m, i, cb))
PSAPI_FWD(K32GetProcessMemoryInfo, "GetProcessMemoryInfo", BOOL,
          (HANDLE p, PVOID c, DWORD cb), (p, c, cb), rexps_memory_info(p, (DWORD *)c, cb))
PSAPI_FWD(K32GetMappedFileNameA, "GetMappedFileNameA", DWORD,
          (HANDLE p, LPVOID a, LPSTR b, DWORD n), (p, a, b, n), ps_mapped_a(p, a, b, n))
PSAPI_FWD(K32GetMappedFileNameW, "GetMappedFileNameW", DWORD,
          (HANDLE p, LPVOID a, LPWSTR b, DWORD n), (p, a, b, n), rexps_mapped_name(p, a, b, n))
PSAPI_FWD(K32EmptyWorkingSet, "EmptyWorkingSet", BOOL, (HANDLE p), (p), rexps_empty_ws(p))
PSAPI_FWD(K32GetProcessImageFileNameA, "GetProcessImageFileNameA", DWORD,
          (HANDLE p, LPSTR b, DWORD n), (p, b, n), ps_image_a(p, b, n))
PSAPI_FWD(K32GetProcessImageFileNameW, "GetProcessImageFileNameW", DWORD,
          (HANDLE p, LPWSTR b, DWORD n), (p, b, n), rexps_image_name(p, b, n))
/* the Ex form adds a filter by 32 / 64-bit modules; a process here has one kind */
REXAPI BOOL WINAPI rex_K32EnumProcessModulesEx(HANDLE p, HMODULE *m, DWORD cb, LPDWORD need, DWORD filter)
{
    typedef BOOL (WINAPI *P)(HANDLE, HMODULE *, DWORD, LPDWORD, DWORD);
    P f = (P)proc6("PSAPI.DLL", "EnumProcessModulesEx");
    if (f) return f(p, m, cb, need, filter);
    return rex_K32EnumProcessModules(p, m, cb, need);
}

/* ======================================================================== */
/*  advapi32: SAFER executable-type test (XP)                               */
/* ======================================================================== */
REXAPI BOOL WINAPI rex_SaferiIsExecutableFileType(LPCWSTR path, BOOLEAN scripts)
{
    static const char *const bin[] = { "EXE", "COM", "BAT", "CMD", "PIF", "SCR", "MSI",
                                       "CPL", "DLL", "OCX", "HTA", "LNK", "REG", NULL };
    static const char *const scr[] = { "VBS", "VBE", "JS", "JSE", "WSF", "WSH", NULL };
    const WCHAR *dot = NULL, *p;
    char ext[8]; int i, n = 0;
    if (!path) return FALSE;
    for (p = path; *p; p++) if (*p == '.') dot = p; else if (*p == '\\') dot = NULL;
    if (!dot) return FALSE;
    for (p = dot + 1; *p && n < 7; p++) ext[n++] = (char)((*p >= 'a' && *p <= 'z') ? *p - 32 : *p);
    ext[n] = 0;
    for (i = 0; bin[i]; i++) if (!strcmp(ext, bin[i])) return TRUE;
    if (scripts) for (i = 0; scr[i]; i++) if (!strcmp(ext, scr[i])) return TRUE;
    return FALSE;
}

/* ======================================================================== */
/*  ncrypt.dll (CNG key storage, Vista): no providers on this host          */
/* ======================================================================== */
#define NTE_NOT_SUPPORTED_ ((LONG)0x80090029L)
#define NTE_INVALID_HANDLE_ ((LONG)0x80090026L)
REXAPI LONG WINAPI rex_NCryptOpenStorageProvider(ULONG_PTR *ph, LPCWSTR n, DWORD f)
{ (void)n;(void)f; if (ph) *ph = 0; return NTE_NOT_SUPPORTED_; }
REXAPI LONG WINAPI rex_NCryptOpenKey(ULONG_PTR p, ULONG_PTR *k, LPCWSTR n, DWORD s, DWORD f)
{ (void)p;(void)n;(void)s;(void)f; if (k) *k = 0; return NTE_INVALID_HANDLE_; }
REXAPI LONG WINAPI rex_NCryptFreeObject(ULONG_PTR o) { (void)o; return NTE_INVALID_HANDLE_; }
REXAPI LONG WINAPI rex_NCryptFreeBuffer(PVOID b) { (void)b; return 0; }
REXAPI LONG WINAPI rex_NCryptIsKeyHandle(ULONG_PTR k) { (void)k; return FALSE; }
REXAPI LONG WINAPI rex_NCryptTranslateHandle(ULONG_PTR *p, ULONG_PTR *k, ULONG_PTR l, ULONG_PTR x,
                                             DWORD spec, DWORD f)
{ (void)l;(void)x;(void)spec;(void)f; if (p) *p = 0; if (k) *k = 0; return NTE_NOT_SUPPORTED_; }
#define NCRYPT_NOSUP(name, params, use) \
    REXAPI LONG WINAPI rex_##name params { use; return NTE_INVALID_HANDLE_; }
NCRYPT_NOSUP(NCryptGetProperty, (ULONG_PTR o, LPCWSTR p, PBYTE b, DWORD c, DWORD *r, DWORD f),
             (void)o;(void)p;(void)b;(void)c;(void)f; if (r) *r = 0)
NCRYPT_NOSUP(NCryptSetProperty, (ULONG_PTR o, LPCWSTR p, PBYTE b, DWORD c, DWORD f),
             (void)o;(void)p;(void)b;(void)c;(void)f)
NCRYPT_NOSUP(NCryptExportKey, (ULONG_PTR k, ULONG_PTR e, LPCWSTR t, PVOID pl, PBYTE b, DWORD c, DWORD *r, DWORD f),
             (void)k;(void)e;(void)t;(void)pl;(void)b;(void)c;(void)f; if (r) *r = 0)
NCRYPT_NOSUP(NCryptImportKey, (ULONG_PTR p, ULONG_PTR i, LPCWSTR t, PVOID pl, ULONG_PTR *k, PBYTE b, DWORD c, DWORD f),
             (void)p;(void)i;(void)t;(void)pl;(void)b;(void)c;(void)f; if (k) *k = 0)
NCRYPT_NOSUP(NCryptSignHash, (ULONG_PTR k, PVOID pi, PBYTE h, DWORD hc, PBYTE s, DWORD sc, DWORD *r, DWORD f),
             (void)k;(void)pi;(void)h;(void)hc;(void)s;(void)sc;(void)f; if (r) *r = 0)
NCRYPT_NOSUP(NCryptVerifySignature, (ULONG_PTR k, PVOID pi, PBYTE h, DWORD hc, PBYTE s, DWORD sc, DWORD f),
             (void)k;(void)pi;(void)h;(void)hc;(void)s;(void)sc;(void)f)
NCRYPT_NOSUP(NCryptEncrypt, (ULONG_PTR k, PBYTE i, DWORD ic, PVOID pi, PBYTE o, DWORD oc, DWORD *r, DWORD f),
             (void)k;(void)i;(void)ic;(void)pi;(void)o;(void)oc;(void)f; if (r) *r = 0)
NCRYPT_NOSUP(NCryptDecrypt, (ULONG_PTR k, PBYTE i, DWORD ic, PVOID pi, PBYTE o, DWORD oc, DWORD *r, DWORD f),
             (void)k;(void)i;(void)ic;(void)pi;(void)o;(void)oc;(void)f; if (r) *r = 0)
NCRYPT_NOSUP(NCryptEnumKeys, (ULONG_PTR p, LPCWSTR s, PVOID *k, PVOID *st, DWORD f),
             (void)p;(void)s;(void)st;(void)f; if (k) *k = NULL)
NCRYPT_NOSUP(NCryptDeleteKey, (ULONG_PTR k, DWORD f), (void)k;(void)f)
NCRYPT_NOSUP(NCryptFinalizeKey, (ULONG_PTR k, DWORD f), (void)k;(void)f)
NCRYPT_NOSUP(NCryptCreatePersistedKey, (ULONG_PTR p, ULONG_PTR *k, LPCWSTR a, LPCWSTR n, DWORD s, DWORD f),
             (void)p;(void)a;(void)n;(void)s;(void)f; if (k) *k = 0)
