/*
 * shimapi200.c - RetroExtender shim, batch 200: waiting on an address, synchronisation
 * barriers, interrupt times, failing fast
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Found by tools/apiscan.py over the program corpus (docs/CORPUS.md).  Rust's
 * standard library, Go, .NET and the C++ library of Visual C++ 2019 and later
 * build their locks on WaitOnAddress; programs made with them are bound to it
 * (api-ms-win-core-synch-l1-2-0) and did not start.
 *
 *   kernel32  WaitOnAddress WakeByAddressSingle WakeByAddressAll
 *             InitializeSynchronizationBarrier EnterSynchronizationBarrier
 *             DeleteSynchronizationBarrier
 *             QueryInterruptTime QueryInterruptTimePrecise
 *             QueryUnbiasedInterruptTime QueryUnbiasedInterruptTimePrecise
 *             GetOverlappedResultEx CompareObjectHandles RaiseFailFastException
 *   ntdll     RtlWaitOnAddress RtlWakeAddressSingle RtlWakeAddressAll
 *             RtlQueryUnbiasedInterruptTime RtlQueryInterruptTime...
 *
 * The threads that wait are kept in the wait queues of the slim locks
 * (shimapi2.c): each has an event of its own, so a wake-up goes to a thread
 * that waited before it.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif

int rexsh_park(const void *addr, int (*still)(void *), void *ctx, DWORD ms);      /* shimapi2.c */
int rexsh_unpark(const void *addr, int max);
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);         /* shimapi25.c */
REXAPI ULONGLONG WINAPI rex_GetTickCount64(void);

/* ---- WaitOnAddress ------------------------------------------------------------- */
typedef struct { volatile const void *addr; const void *cmp; DWORD_PTR size; } WA200;

/* is the value still the one the caller saw?  (read in one piece, as the
 * writer's interlocked operation makes it) */
static int same200(void *p)
{
    WA200 *w = (WA200 *)p;
    switch (w->size) {
    case 1: return *(volatile const BYTE *)w->addr == *(const BYTE *)w->cmp;
    case 2: return *(volatile const WORD *)w->addr == *(const WORD *)w->cmp;
    case 4: return *(volatile const DWORD *)w->addr == *(const DWORD *)w->cmp;
    default:
#ifdef _WIN64
        return *(volatile const ULONGLONG *)w->addr == *(const ULONGLONG *)w->cmp;
#else
        {   /* 8 bytes on a 32-bit system: two halves, until they belong together */
            volatile const DWORD *a = (volatile const DWORD *)w->addr; const DWORD *c = (const DWORD *)w->cmp; DWORD lo, hi;
            do { hi = a[1]; lo = a[0]; } while (hi != a[1]);
            return lo == c[0] && hi == c[1];
        }
#endif
    }
}
/* 0 = the value is another one or a wake-up came, 1 = the time is over, -1 = wrong size */
static int wait200(volatile const void *addr, const void *cmp, DWORD_PTR size, DWORD ms)
{
    WA200 w; int r;
    if (size != 1 && size != 2 && size != 4 && size != 8) return -1;
    w.addr = addr; w.cmp = cmp; w.size = size;
    if (!same200(&w)) return 0;                          /* (without the queue's lock: the usual case) */
    r = rexsh_park((const void *)addr, same200, &w, ms);
    if (r == 3) { Sleep(1); return 0; }                  /* no event to be had: a wake-up without a cause, which callers expect */
    return r == 2;
}
REXAPI BOOL WINAPI rex_WaitOnAddress(volatile VOID *addr, PVOID cmp, SIZE_T size, DWORD ms)
{
    int r = wait200(addr, cmp, size, ms);
    if (r < 0) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (r) { SetLastError(ERROR_TIMEOUT); return FALSE; }
    return TRUE;
}
REXAPI void WINAPI rex_WakeByAddressSingle(PVOID addr) { if (addr) rexsh_unpark(addr, 1); }
REXAPI void WINAPI rex_WakeByAddressAll(PVOID addr) { if (addr) rexsh_unpark(addr, 0x7FFFFFFF); }

/* the system's time as 100 ns units since 1601 */
static ULONGLONG now200(void)
{
    SYSTEMTIME st; FILETIME ft;
    GetSystemTime(&st); SystemTimeToFileTime(&st, &ft);          /* (NT 3.1 has no GetSystemTimeAsFileTime) */
    return ((ULONGLONG)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
}
/* an NT time-out (NULL = for ever, negative = from now, else a point in time) in milliseconds */
static DWORD ntms200(const LARGE_INTEGER *t)
{
    LONGLONG v; ULONGLONG n;
    if (!t) return INFINITE;
    v = t->QuadPart;
    if (v == (LONGLONG)((ULONGLONG)0x7FFFFFFF << 32 | 0xFFFFFFFFUL)) return INFINITE;
    if (v < 0) v = -v;
    else { n = now200(); if ((ULONGLONG)v <= n) return 0; v = (LONGLONG)((ULONGLONG)v - n); }
    v = (v + 9999) / 10000;
    return v >= (LONGLONG)0xFFFFFFFEUL ? 0xFFFFFFFEUL : (DWORD)v;
}
REXAPI LONG WINAPI rex_RtlWaitOnAddress(const void *addr, const void *cmp, SIZE_T size, const LARGE_INTEGER *timeout)
{
    int r = wait200(addr, cmp, size, ntms200(timeout));
    return r < 0 ? (LONG)0xC000000DL /* STATUS_INVALID_PARAMETER */ : r ? 0x102L /* STATUS_TIMEOUT */ : 0;
}
REXAPI void WINAPI rex_RtlWakeAddressSingle(const void *addr) { if (addr) rexsh_unpark(addr, 1); }
REXAPI void WINAPI rex_RtlWakeAddressAll(const void *addr) { if (addr) rexsh_unpark(addr, 0x7FFFFFFF); }

/* ---- synchronisation barriers (Windows 8) ---------------------------------------- */
typedef struct {                                         /* the system's structure: 24 bytes, 32 on x64 */
    volatile LONG  left;                                 /* threads that have not come yet */
    LONG           total;
    ULONG_PTR      spare[2];
    volatile LONG  round;                                /* counts up when all have come */
    volatile LONG  inside;                               /* threads on their way out: Delete waits for them */
} BAR200;
#define BARRIER_NO_DELETE 0x4                            /* SYNCHRONIZATION_BARRIER_FLAGS_NO_DELETE */
typedef struct { volatile LONG *p; LONG v; } EQ200;
static int eq200(void *c) { EQ200 *e = (EQ200 *)c; return *e->p == e->v; }

REXAPI BOOL WINAPI rex_InitializeSynchronizationBarrier(LPVOID bar, LONG total, LONG spin)
{
    BAR200 *b = (BAR200 *)bar;
    if (!b || total <= 0 || spin < -1) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    memset(b, 0, sizeof *b);
    b->left = b->total = total;
    return TRUE;
}
REXAPI BOOL WINAPI rex_EnterSynchronizationBarrier(LPVOID bar, DWORD flags)
{
    BAR200 *b = (BAR200 *)bar; LONG round; EQ200 e;
    if (flags & ~7UL) RaiseException((DWORD)0xC000000DL, 0, 0, NULL);        /* (a wrong flag is STATUS_INVALID_PARAMETER as an exception) */
    round = b->round;
    rexl_add(&b->inside, 1);
    if (rexl_add(&b->left, -1) == 0) {                   /* the last one: the next round begins */
        b->left = b->total;
        rexl_add(&b->round, 1);
        rexsh_unpark((const void *)&b->round, 0x7FFFFFFF);
        if (rexl_add(&b->inside, -1) == 0 && !(flags & BARRIER_NO_DELETE)) rexsh_unpark((const void *)&b->inside, 0x7FFFFFFF);
        return TRUE;
    }
    e.p = &b->round; e.v = round;
    while (b->round == round) if (rexsh_park((const void *)&b->round, eq200, &e, INFINITE) == 3) Sleep(1);
    if (rexl_add(&b->inside, -1) == 0 && !(flags & BARRIER_NO_DELETE)) rexsh_unpark((const void *)&b->inside, 0x7FFFFFFF);
    return FALSE;
}
REXAPI BOOL WINAPI rex_DeleteSynchronizationBarrier(LPVOID bar)
{
    BAR200 *b = (BAR200 *)bar; LONG n;
    if (!b) return TRUE;
    while ((n = b->inside) > 0) {                        /* threads that are still leaving it */
        EQ200 e; e.p = &b->inside; e.v = n;
        if (rexsh_park((const void *)&b->inside, eq200, &e, 10) == 3) Sleep(1);
    }
    return TRUE;
}

/* ---- time since the start of the system -------------------------------------------- */
/* 100 ns units, with the resolution of the clock interrupt: from the page the
 * kernel shares with programs (Windows NT 3.5 and later), else from the tick
 * counter.  (Windows NT 3.1 has no such page: 0x7FFE0000 is free memory
 * there - reading it ended the program.) */
static int shared200(void)
{
    static int have = -1;
    if (have < 0) {
        DWORD v = GetVersion();
        have = !(v & 0x80000000UL) && !(LOBYTE(LOWORD(v)) == 3 && HIBYTE(LOWORD(v)) < 50) && !IsBadReadPtr((void *)0x7FFE0008, 12);
    }
    return have;
}
static ULONGLONG coarse200(void)
{
    if (shared200()) {
        volatile LONG *k = (volatile LONG *)0x7FFE0008; LONG hi, lo;            /* low, high, high again */
        do { hi = k[1]; lo = k[0]; } while (hi != k[2]);
        return ((ULONGLONG)(ULONG)hi << 32) | (ULONG)lo;
    }
    return rex_GetTickCount64() * 10000;
}
/* the same with the performance counter's resolution; never behind the coarse
 * one and never going back */
static ULONGLONG fine200(void)
{
    static ULONGLONG base, last; static LARGE_INTEGER c0, fq; static CRITICAL_SECTION cs; static LONG ini;
    LARGE_INTEGER c; ULONGLONG t, k = coarse200();
    rexl_cs_once(&ini, &cs);
    EnterCriticalSection(&cs);
    if (!fq.QuadPart) { if (!QueryPerformanceFrequency(&fq) || !fq.QuadPart) fq.QuadPart = -1; QueryPerformanceCounter(&c0); base = k; }
    t = k;
    if (fq.QuadPart > 0 && QueryPerformanceCounter(&c)) {
        ULONGLONG d = (ULONGLONG)(c.QuadPart - c0.QuadPart), f = (ULONGLONG)fq.QuadPart;
        t = base + d / f * 10000000 + d % f * 10000000 / f;
        if (t < k || t > k + 1000000) { base = k; c0 = c; t = k; }             /* the two have come apart (0.1 s): start again */
    }
    if (t < last) t = last; else last = t;
    LeaveCriticalSection(&cs);
    return t;
}
REXAPI void WINAPI rex_QueryInterruptTime(PULONGLONG t) { *t = coarse200(); }
REXAPI void WINAPI rex_QueryInterruptTimePrecise(PULONGLONG t) { *t = fine200(); }
/* "unbiased" leaves the time out that the machine slept: the systems before
 * Windows 7 do not say how long that was, and Windows NT 3.x / 4.0 never sleep */
REXAPI BOOL WINAPI rex_QueryUnbiasedInterruptTime(PULONGLONG t)
{
    if (!t) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    *t = coarse200();
    return TRUE;
}
REXAPI void WINAPI rex_QueryUnbiasedInterruptTimePrecise(PULONGLONG t) { *t = fine200(); }
REXAPI BOOL WINAPI rex_RtlQueryUnbiasedInterruptTime(PULONGLONG t) { if (!t) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; } *t = coarse200(); return TRUE; }

/* ---- overlapped results with a time limit (Windows 8) ------------------------------- */
#define PEND200 0x103UL                                  /* STATUS_PENDING */
BOOL WINAPI rex_GetOverlappedResult(HANDLE h, LPOVERLAPPED ov, LPDWORD n, BOOL wait);       /* shimapi30.c */
BOOL rexsh_result_ex(HANDLE h, LPOVERLAPPED ov, LPDWORD n, DWORD ms, BOOL alert);       /* shimapi217.c */
REXAPI BOOL WINAPI rex_GetOverlappedResultEx(HANDLE h, LPOVERLAPPED ov, LPDWORD n, DWORD ms, BOOL alertable)
{
    typedef BOOL (WINAPI *P)(HANDLE, LPOVERLAPPED, LPDWORD, DWORD, BOOL); P f = (P)rexl_proc("KERNEL32.DLL", "GetOverlappedResultEx");
    return f ? f(h, ov, n, ms, alertable) : rexsh_result_ex(h, ov, n, ms, alertable);
}

/* ---- are two handles handles of the same object? (Windows 10) ------------------------ */
typedef struct { ULONG pid; BYTE type, fl; USHORT h; PVOID obj; ULONG acc; } HE200;           /* class 16, as REXSHIM gives it (shimapi29.c) */
LONG WINAPI rex_NtQuerySystemInformation(int cls, PVOID buf, ULONG len, PULONG need);
DWORD rexsh_9x_object(HANDLE h);                         /* shimapi11.c */
#ifndef _WIN64
static int nthandles200(HANDLE a, HANDLE b)              /* 1 same, 0 not, -1 the system does not tell */
{
    ULONG len = 0x10000, need, i, n, me = GetCurrentProcessId(); BYTE *p; LONG st; PVOID oa = NULL, ob = NULL;
    for (;;) {
        p = (BYTE *)HeapAlloc(GetProcessHeap(), 0, len);
        if (!p) return -1;
        need = 0; st = rex_NtQuerySystemInformation(16, p, len, &need);
        if (st != (LONG)0xC0000004L) break;              /* STATUS_INFO_LENGTH_MISMATCH */
        HeapFree(GetProcessHeap(), 0, p); len *= 2;
        if (len > 0x4000000) return -1;
    }
    if (st >= 0) {
        HE200 *e = (HE200 *)(p + 4);
        n = *(ULONG *)p;
        for (i = 0; i < n; i++) if (e[i].pid == me) {
            if (e[i].h == (USHORT)(ULONG_PTR)a) oa = e[i].obj;
            if (e[i].h == (USHORT)(ULONG_PTR)b) ob = e[i].obj;
        }
    }
    HeapFree(GetProcessHeap(), 0, p);
    if (st < 0 || !oa || !ob) return -1;
    return oa == ob;
}
#endif
REXAPI BOOL WINAPI rex_CompareObjectHandles(HANDLE a, HANDLE b)
{
    HANDLE da = NULL, db = NULL, me = GetCurrentProcess(); BOOL r = FALSE;
    if (a == b) return a != NULL;
    /* the handles that are only numbers for "this process", "this thread" */
    if ((LONG_PTR)a < 0 && (LONG_PTR)a >= -6) { if (!DuplicateHandle(me, a, me, &da, 0, FALSE, DUPLICATE_SAME_ACCESS)) return FALSE; a = da; }
    if ((LONG_PTR)b < 0 && (LONG_PTR)b >= -6) { if (!DuplicateHandle(me, b, me, &db, 0, FALSE, DUPLICATE_SAME_ACCESS)) { if (da) CloseHandle(da); return FALSE; } b = db; }
#ifndef _WIN64
    if (GetVersion() & 0x80000000UL) { DWORD x = rexsh_9x_object(a); r = x && x == rexsh_9x_object(b); }
    else r = nthandles200(a, b) == 1;
#endif
    if (da) CloseHandle(da);
    if (db) CloseHandle(db);
    if (!r) SetLastError(1656);                                                      /* ERROR_NOT_SAME_OBJECT */
    return r;
}

/* ---- failing fast (Windows 7) ---------------------------------------------------------- */
/* No handler of the program's is asked: the system's own report ("application
 * error", Dr. Watson) and the end of the process. */
/* for the trace: what the record says, and which code of which file is on the stack */
static void failwhy(const EXCEPTION_RECORD *r)
{
    char b[160], f[MAX_PATH]; DWORD i, n = 0; DWORD_PTR here, *sp = (DWORD_PTR *)&here; MEMORY_BASIC_INFORMATION m;
    for (i = 0; i < r->NumberParameters && i < 15; i++) { wsprintfA(b, "  information %lu: %08lX", i, (DWORD)r->ExceptionInformation[i]); rexsh_trace(b, "", 0, 0); }
    if (!VirtualQuery(sp, &m, sizeof m)) return;
    for (i = 0; i < 4096 && n < 60 && (BYTE *)(sp + i + 1) <= (BYTE *)m.BaseAddress + m.RegionSize; i++) {
        MEMORY_BASIC_INFORMATION q; const char *p; int k;
        if (sp[i] < 0x10000 || !VirtualQuery((LPCVOID)sp[i], &q, sizeof q) || q.State != MEM_COMMIT || !q.AllocationBase || !(q.Protect & 0xF0)) continue;                /* executable */
        if (!GetModuleFileNameA((HMODULE)q.AllocationBase, f, MAX_PATH)) continue;
        for (p = f, k = 0; f[k]; k++) if (f[k] == '\\') p = f + k + 1;
        wsprintfA(b, "  stack+%lx: %.60s+%lx", i * (DWORD)sizeof *sp, p, (DWORD)(sp[i] - (DWORD_PTR)q.AllocationBase)); rexsh_trace(b, "", 0, 0); n++;
    }
}
REXAPI void WINAPI rex_RaiseFailFastException(PEXCEPTION_RECORD rec, PCONTEXT ctx, DWORD flags)
{
    EXCEPTION_RECORD r; CONTEXT c; EXCEPTION_POINTERS ep; DWORD code;
    if (rec) r = *rec;
    else { memset(&r, 0, sizeof r); r.ExceptionCode = 0xC0000602UL; }          /* STATUS_FAIL_FAST_EXCEPTION */
    if (!rec || (flags & 1)) {                                                  /* FAIL_FAST_GENERATE_EXCEPTION_ADDRESS */
#ifdef __GNUC__
        r.ExceptionAddress = __builtin_return_address(0);
#else
        r.ExceptionAddress = (PVOID)rex_RaiseFailFastException;
#endif
    }
    r.ExceptionFlags |= EXCEPTION_NONCONTINUABLE;
    if (ctx) c = *ctx;
    else {
        memset(&c, 0, sizeof c); c.ContextFlags = CONTEXT_FULL;
        GetThreadContext(GetCurrentThread(), &c);
    }
    ep.ExceptionRecord = &r; ep.ContextRecord = &c;
    code = r.ExceptionCode;
    rexsh_trace("RaiseFailFastException", "", code, (DWORD)(ULONG_PTR)r.ExceptionAddress);
    failwhy(&r);
    if (!(flags & 2)) {                                                         /* FAIL_FAST_NO_HARD_ERROR_DLG */
        SetUnhandledExceptionFilter(NULL);
        UnhandledExceptionFilter(&ep);
    }
    TerminateProcess(GetCurrentProcess(), code);
    for (;;) Sleep(INFINITE);
}
