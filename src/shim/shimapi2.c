/*
 * shimapi2.c - RetroExtender missing-API implementations, batch 2
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Higher-level modern APIs that real applications commonly require on the
 * 2000/XP sweet spot: condition variables, the locale-name family, a few
 * process/module helpers, and wide module lookup.  Same rules as shimapi.c:
 * exact Win32 signatures, correct-by-fallback, C89, exports controlled by the
 * generated REXSHIM.def.
 */
#define _WIN32_WINNT 0x0600
#define WINVER       0x0600
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

/* CONDITION_VARIABLE and SRWLOCK are provided by both supported toolchains. */
#define REXAPI

/* ======================================================================== */
/*  Slim reader/writer locks, condition variables, one-time initialisation  */
/*  (Vista+)                                                                */
/*                                                                          */
/*  All three are pointer-sized objects that start as zero and are never    */
/*  destroyed, so nothing may be allocated per object.  The state lives in  */
/*  the object's own word; threads that have to wait are kept in a small    */
/*  table of wait queues keyed by the object's address, each waiter with    */
/*  an event of its own.  A wake-up is therefore handed to one particular   */
/*  waiting thread: a thread that starts waiting later can never take it.   */
/*  (A shared semaphore per condition variable cannot guarantee that - the  */
/*  count released for a thread that has not reached its wait yet is taken  */
/*  by whoever waits next, and the first thread then sleeps through its     */
/*  wake-up.  WebRender's software compositor deadlocked on exactly that.)  */
/* ======================================================================== */
typedef struct rx_park {
    const void     *addr;       /* the SRWLOCK / CONDITION_VARIABLE waited on */
    HANDLE          ev;         /* auto-reset, this wait only                  */
    int             woken;      /* set (under the bucket lock) by the waker    */
    int             kind;       /* 0 = a lock or condition variable, 1 = rexsh_park() */
    struct rx_park *next;
} RX_PARK;

#define RX_NB 61
static CRITICAL_SECTION g_pb[RX_NB];
static LONG             g_pbi[RX_NB];
static RX_PARK         *g_pq[RX_NB];

static int pk_bucket(const void *a) { return (int)((((ULONG_PTR)a) >> 2) % RX_NB); }
static void pk_lock(int b)   { rexl_cs_once(&g_pbi[b], &g_pb[b]); EnterCriticalSection(&g_pb[b]); }
static void pk_unlock(int b) { LeaveCriticalSection(&g_pb[b]); }

/* a few events are kept for reuse; an event is always unsignalled when it
 * comes back (its one SetEvent was consumed by the wait it was made for) */
#define RX_EVPOOL 64
static CRITICAL_SECTION g_evcs; static LONG g_evi;
static HANDLE g_evp[RX_EVPOOL]; static int g_nevp;

static HANDLE pk_ev_get(void)
{
    HANDLE h = NULL;
    rexl_cs_once(&g_evi, &g_evcs);
    EnterCriticalSection(&g_evcs);
    if (g_nevp > 0) h = g_evp[--g_nevp];
    LeaveCriticalSection(&g_evcs);
    if (!h) h = CreateEventA(NULL, FALSE, FALSE, NULL);
    return h;
}

static void pk_ev_put(HANDLE h)
{
    EnterCriticalSection(&g_evcs);
    if (g_nevp < RX_EVPOOL) { g_evp[g_nevp++] = h; h = NULL; }
    LeaveCriticalSection(&g_evcs);
    if (h) CloseHandle(h);
}

/* All of them are made when REXSHIM is loaded (shimmain.c): on Windows NT 3.1
 * making one waits for the loader's lock, and a program may release a lock
 * here that a thread needs which holds the loader's - Chrome's allocator is
 * asked for memory by every thread that starts. */
void rexsh_park_init(void)
{
    int b;
    for (b = 0; b < RX_NB; b++) rexl_cs_once(&g_pbi[b], &g_pb[b]);
    rexl_cs_once(&g_evi, &g_evcs);
}

/* the three below: bucket lock held */
static void pk_enqueue(int b, RX_PARK *n)
{
    RX_PARK **pp = &g_pq[b];
    while (*pp) pp = &(*pp)->next;               /* FIFO */
    n->next = NULL; *pp = n;
}

static void pk_remove(int b, RX_PARK *n)
{
    RX_PARK **pp;
    for (pp = &g_pq[b]; *pp; pp = &(*pp)->next)
        if (*pp == n) { *pp = n->next; return; }
}

/* wake up to max waiters on addr; a woken node must not be touched again
 * (it lives on the waiter's stack) */
static int pk_wake_kind(int b, const void *addr, int max, int kind)
{
    RX_PARK **pp = &g_pq[b], *n; int k = 0;
    while ((n = *pp) != NULL && k < max) {
        if (n->addr != addr || n->kind != kind) { pp = &n->next; continue; }
        *pp = n->next;
        n->woken = 1;
        SetEvent(n->ev);
        k++;
    }
    return k;
}

static int pk_wake(int b, const void *addr, int max) { return pk_wake_kind(b, addr, max, 0); }

/* The same queues for WaitOnAddress and what is built on it (shimapi200.c).
 * still(ctx) is asked with the queue locked, so a wake-up that follows the
 * change it looks for cannot be missed.  0: it said no, nothing to wait for;
 * 1: woken; 2: the time is over; 3: no event could be made. */
int rexsh_park(const void *addr, int (*still)(void *), void *ctx, DWORD ms)
{
    RX_PARK me; int b = pk_bucket(addr), r = 1;
    me.addr = addr; me.woken = 0; me.kind = 1; me.ev = NULL;
    if (ms) { me.ev = pk_ev_get(); if (!me.ev) return 3; }
    pk_lock(b);
    if (!still(ctx)) r = 0;
    else if (!ms) r = 2;
    else pk_enqueue(b, &me);
    pk_unlock(b);
    if (r == 1 && WaitForSingleObject(me.ev, ms) != WAIT_OBJECT_0) {
        pk_lock(b);
        if (!me.woken) { pk_remove(b, &me); r = 2; pk_unlock(b); }
        else { pk_unlock(b); WaitForSingleObject(me.ev, INFINITE); }   /* woken while timing out */
    }
    if (me.ev) pk_ev_put(me.ev);
    return r;
}
int rexsh_unpark(const void *addr, int max)
{
    int b = pk_bucket(addr), n;
    pk_lock(b); n = pk_wake_kind(b, addr, max, 1); pk_unlock(b);
    return n;
}

/* ---- SRW locks ----------------------------------------------------------
 * word: bit 0 = held exclusively, bit 1 = threads are waiting, the rest =
 * number of shared holders (in units of 4).  Not owned and not recursive,
 * like the real ones. */
#define SRW_X ((ULONG_PTR)1)
#define SRW_W ((ULONG_PTR)2)
#define SRW_S ((ULONG_PTR)4)

static int srw_cas(PSRWLOCK l, ULONG_PTR nv, ULONG_PTR ov)
{
    return (ULONG_PTR)rexl_casp((void *volatile *)&l->Ptr, (void *)nv, (void *)ov) == ov;
}

/* wait until someone releases the lock (bucket lock held on entry, released
 * here); the caller then tries again */
static void srw_wait(PSRWLOCK l, int b)
{
    RX_PARK me;
    me.addr = l; me.woken = 0; me.kind = 0; me.ev = pk_ev_get();
    if (!me.ev) { pk_unlock(b); Sleep(1); return; }           /* out of handles: poll */
    pk_enqueue(b, &me);
    pk_unlock(b);
    WaitForSingleObject(me.ev, INFINITE);
    pk_ev_put(me.ev);
}

REXAPI void WINAPI rex_InitializeSRWLock(PSRWLOCK l) { l->Ptr = NULL; }

REXAPI void WINAPI rex_AcquireSRWLockExclusive(PSRWLOCK l)
{
    int b;
    if (srw_cas(l, SRW_X, 0)) return;
    b = pk_bucket(l);
    for (;;) {
        ULONG_PTR v;
        pk_lock(b);
        v = (ULONG_PTR)l->Ptr;
        if ((v & ~SRW_W) == 0) {                             /* free */
            int ok = srw_cas(l, v | SRW_X, v);
            pk_unlock(b);
            if (ok) return;
            continue;
        }
        if (!(v & SRW_W) && !srw_cas(l, v | SRW_W, v)) { pk_unlock(b); continue; }
        srw_wait(l, b);
    }
}

REXAPI void WINAPI rex_ReleaseSRWLockExclusive(PSRWLOCK l)
{
    int b;
    if (srw_cas(l, 0, SRW_X)) return;                        /* nobody waiting */
    b = pk_bucket(l);
    pk_lock(b);
    for (;;) {
        ULONG_PTR v = (ULONG_PTR)l->Ptr;
        if (srw_cas(l, v & ~(SRW_X | SRW_W), v)) break;
    }
    pk_wake(b, l, 0x7fffffff);                               /* they compete again */
    pk_unlock(b);
}

REXAPI void WINAPI rex_AcquireSRWLockShared(PSRWLOCK l)
{
    int b;
    for (;;) {
        ULONG_PTR v = (ULONG_PTR)l->Ptr;
        if (v & (SRW_X | SRW_W)) break;                      /* let waiting writers in */
        if (srw_cas(l, v + SRW_S, v)) return;
    }
    b = pk_bucket(l);
    for (;;) {
        ULONG_PTR v;
        pk_lock(b);
        v = (ULONG_PTR)l->Ptr;
        if (!(v & SRW_X)) {
            int ok = srw_cas(l, v + SRW_S, v);
            pk_unlock(b);
            if (ok) return;
            continue;
        }
        if (!(v & SRW_W) && !srw_cas(l, v | SRW_W, v)) { pk_unlock(b); continue; }
        srw_wait(l, b);
    }
}

REXAPI void WINAPI rex_ReleaseSRWLockShared(PSRWLOCK l)
{
    int b;
    for (;;) {
        ULONG_PTR v = (ULONG_PTR)l->Ptr;
        if ((v & SRW_W) && (v >> 2) == 1) break;             /* last one out, waiters */
        if (srw_cas(l, v - SRW_S, v)) return;
    }
    b = pk_bucket(l);
    pk_lock(b);
    for (;;) {
        ULONG_PTR v = (ULONG_PTR)l->Ptr, nv = v - SRW_S;
        if ((nv >> 2) == 0) nv &= ~SRW_W;
        if (srw_cas(l, nv, v)) {
            if ((nv >> 2) == 0) pk_wake(b, l, 0x7fffffff);
            break;
        }
    }
    pk_unlock(b);
}

REXAPI BOOLEAN WINAPI rex_TryAcquireSRWLockExclusive(PSRWLOCK l)
{
    for (;;) {
        ULONG_PTR v = (ULONG_PTR)l->Ptr;
        if (v & ~SRW_W) return FALSE;
        if (srw_cas(l, v | SRW_X, v)) return TRUE;
    }
}

REXAPI BOOLEAN WINAPI rex_TryAcquireSRWLockShared(PSRWLOCK l)
{
    for (;;) {
        ULONG_PTR v = (ULONG_PTR)l->Ptr;
        if (v & SRW_X) return FALSE;
        if (srw_cas(l, v + SRW_S, v)) return TRUE;
    }
}

/* ---- condition variables ------------------------------------------------
 * The CONDITION_VARIABLE word is not used: its waiters are found by address. */
#define RX_CV_CS   0
#define RX_CV_SRWX 1
#define RX_CV_SRWS 2

static void cv_user_unlock(void *lock, int kind)
{
    if (kind == RX_CV_CS) LeaveCriticalSection((LPCRITICAL_SECTION)lock);
    else if (kind == RX_CV_SRWS) rex_ReleaseSRWLockShared((PSRWLOCK)lock);
    else rex_ReleaseSRWLockExclusive((PSRWLOCK)lock);
}

static void cv_user_lock(void *lock, int kind)
{
    if (kind == RX_CV_CS) EnterCriticalSection((LPCRITICAL_SECTION)lock);
    else if (kind == RX_CV_SRWS) rex_AcquireSRWLockShared((PSRWLOCK)lock);
    else rex_AcquireSRWLockExclusive((PSRWLOCK)lock);
}

static BOOL cv_sleep(PCONDITION_VARIABLE cv, void *lock, int kind, DWORD ms)
{
    RX_PARK me; int b = pk_bucket(cv); BOOL ok = TRUE; DWORD r;
    me.addr = cv; me.woken = 0; me.kind = 0; me.ev = pk_ev_get();
    if (!me.ev) {                    /* out of handles: a spurious wake-up, which callers must expect */
        cv_user_unlock(lock, kind); Sleep(1); cv_user_lock(lock, kind);
        return TRUE;
    }
    pk_lock(b);                      /* queued before the caller's lock is released: */
    pk_enqueue(b, &me);              /* a wake after that release finds this thread  */
    pk_unlock(b);
    cv_user_unlock(lock, kind);
    r = WaitForSingleObject(me.ev, ms);
    if (r != WAIT_OBJECT_0) {
        pk_lock(b);
        if (!me.woken) { pk_remove(b, &me); ok = FALSE; pk_unlock(b); }
        else { pk_unlock(b); WaitForSingleObject(me.ev, INFINITE); }   /* woken while timing out */
    }
    pk_ev_put(me.ev);
    cv_user_lock(lock, kind);
    if (!ok) SetLastError(ERROR_TIMEOUT);
    return ok;
}

REXAPI void WINAPI rex_InitializeConditionVariable(PCONDITION_VARIABLE cv)
{ cv->Ptr = NULL; }

REXAPI BOOL WINAPI
rex_SleepConditionVariableCS(PCONDITION_VARIABLE cv, PCRITICAL_SECTION cs, DWORD ms)
{ return cv_sleep(cv, cs, RX_CV_CS, ms); }

REXAPI BOOL WINAPI
rex_SleepConditionVariableSRW(PCONDITION_VARIABLE cv, PSRWLOCK srw, DWORD ms, ULONG flags)
{ return cv_sleep(cv, srw, (flags & 1) ? RX_CV_SRWS : RX_CV_SRWX, ms); }   /* 1 = CONDITION_VARIABLE_LOCKMODE_SHARED */

REXAPI void WINAPI rex_WakeConditionVariable(PCONDITION_VARIABLE cv)
{
    int b = pk_bucket(cv);
    pk_lock(b); pk_wake(b, cv, 1); pk_unlock(b);
}

REXAPI void WINAPI rex_WakeAllConditionVariable(PCONDITION_VARIABLE cv)
{
    int b = pk_bucket(cv);
    pk_lock(b); pk_wake(b, cv, 0x7fffffff); pk_unlock(b);
}

/* ---- one-time initialisation ---------------------------------------------
 * word: 0 = not started, 1 = one thread is initialising, 3 = asynchronous
 * initialisation running, (context | 2) = done.  The context's low two bits
 * are reserved, as on Windows.  Each object waits for itself only: holding
 * one global lock across the callback would tie unrelated objects together. */
#define ONCE_BUSY  ((ULONG_PTR)1)
#define ONCE_DONE  ((ULONG_PTR)2)
#define ONCE_ASYNC ((ULONG_PTR)3)
#ifndef INIT_ONCE_CHECK_ONLY
#define INIT_ONCE_CHECK_ONLY  0x00000001UL
#endif
#ifndef INIT_ONCE_ASYNC
#define INIT_ONCE_ASYNC       0x00000002UL
#endif
#ifndef INIT_ONCE_INIT_FAILED
#define INIT_ONCE_INIT_FAILED 0x00000004UL
#endif

static int once_cas(PINIT_ONCE io, ULONG_PTR nv, ULONG_PTR ov)
{
    return (ULONG_PTR)rexl_casp((void *volatile *)&io->Ptr, (void *)nv, (void *)ov) == ov;
}

static void once_set(PINIT_ONCE io, ULONG_PTR nv)
{
    for (;;) { ULONG_PTR v = (ULONG_PTR)io->Ptr; if (once_cas(io, nv, v)) return; }
}

static int once_is_done(ULONG_PTR v) { return v != ONCE_ASYNC && (v & ONCE_DONE); }

/* 1 = this thread initialises now, 0 = already done (*ctx set) */
static int once_begin(PINIT_ONCE io, LPVOID *ctx)
{
    int spins = 0;
    for (;;) {
        ULONG_PTR v = (ULONG_PTR)io->Ptr;
        if (once_is_done(v)) { if (ctx) *ctx = (LPVOID)(v & ~(ULONG_PTR)3); return 0; }
        if (v == 0 && once_cas(io, ONCE_BUSY, 0)) return 1;
        Sleep(spins++ < 16 ? 0 : 1);             /* another thread is at it */
    }
}

REXAPI void WINAPI rex_InitOnceInitialize(PINIT_ONCE io) { io->Ptr = NULL; }

REXAPI BOOL WINAPI
rex_InitOnceExecuteOnce(PINIT_ONCE io, PINIT_ONCE_FN fn, PVOID param, PVOID *ctx)
{
    PVOID local = ctx ? *ctx : NULL;             /* the function finds what the caller's variable holds, and may leave it so */
    if ((ULONG_PTR)io->Ptr == ONCE_ASYNC) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (!once_begin(io, ctx)) return TRUE;
    if (!fn(io, param, &local) || ((ULONG_PTR)local & 3)) {
        once_set(io, 0);                         /* failed: the next caller tries again */
        if ((ULONG_PTR)local & 3) SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    once_set(io, (ULONG_PTR)local | ONCE_DONE);
    if (ctx) *ctx = local;
    return TRUE;
}

REXAPI BOOL WINAPI
rex_InitOnceBeginInitialize(PINIT_ONCE io, DWORD flags, PBOOL pending, LPVOID *ctx)
{
    ULONG_PTR v = (ULONG_PTR)io->Ptr;
    if ((flags & (INIT_ONCE_CHECK_ONLY | INIT_ONCE_ASYNC)) == (INIT_ONCE_CHECK_ONLY | INIT_ONCE_ASYNC) || (!(flags & (INIT_ONCE_CHECK_ONLY | INIT_ONCE_ASYNC)) && v == ONCE_ASYNC)) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (flags & INIT_ONCE_CHECK_ONLY) {
        if (!once_is_done(v)) { SetLastError(ERROR_GEN_FAILURE); return FALSE; }
        if (pending) *pending = FALSE;
        if (ctx) *ctx = (LPVOID)(v & ~(ULONG_PTR)3);
        return TRUE;
    }
    if (flags & INIT_ONCE_ASYNC) {               /* several threads may initialise; one wins */
        for (;;) {
            v = (ULONG_PTR)io->Ptr;
            if (once_is_done(v)) {
                if (pending) *pending = FALSE;
                if (ctx) *ctx = (LPVOID)(v & ~(ULONG_PTR)3);
                return TRUE;
            }
            if (v == ONCE_BUSY) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
            if (v == ONCE_ASYNC || once_cas(io, ONCE_ASYNC, 0)) break;
        }
        if (pending) *pending = TRUE;
        return TRUE;
    }
    if (pending) *pending = once_begin(io, ctx) ? TRUE : FALSE;
    else once_begin(io, ctx);
    return TRUE;
}

REXAPI BOOL WINAPI
rex_InitOnceComplete(PINIT_ONCE io, DWORD flags, LPVOID ctx)
{
    if (((ULONG_PTR)ctx & 3) || ((flags & INIT_ONCE_INIT_FAILED) && (ctx || (flags & INIT_ONCE_ASYNC))) || (!(flags & INIT_ONCE_ASYNC) && (ULONG_PTR)io->Ptr == ONCE_ASYNC)) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (flags & INIT_ONCE_ASYNC) {
        if (once_cas(io, (ULONG_PTR)ctx | ONCE_DONE, ONCE_ASYNC)) return TRUE;
        SetLastError(ERROR_GEN_FAILURE);         /* another thread completed it first */
        return FALSE;
    }
    if ((ULONG_PTR)io->Ptr != ONCE_BUSY) { SetLastError(ERROR_GEN_FAILURE); return FALSE; }
    once_set(io, (flags & INIT_ONCE_INIT_FAILED) ? 0 : ((ULONG_PTR)ctx | ONCE_DONE));
    return TRUE;
}

/* The ntdll forms answer NTSTATUS, not BOOL (and RtlRunOnceBeginInitialize
 * has no "pending" argument: STATUS_PENDING says the caller initialises). */
#define RX_STATUS_SUCCESS     0L
#define RX_STATUS_PENDING     0x00000103L
#define RX_STATUS_UNSUCCESSFUL ((LONG)0xC0000001L)
#define RX_STATUS_INVALID_PARAMETER ((LONG)0xC000000DL)
static LONG once_status(void)
{
    DWORD e = GetLastError();
    return e == ERROR_INVALID_PARAMETER ? RX_STATUS_INVALID_PARAMETER : RX_STATUS_UNSUCCESSFUL;
}
REXAPI LONG WINAPI rex_RtlRunOnceBeginInitialize(PINIT_ONCE io, ULONG flags, PVOID *ctx)
{
    BOOL pending = FALSE;
    if (!rex_InitOnceBeginInitialize(io, flags, &pending, ctx)) return once_status();
    return pending ? RX_STATUS_PENDING : RX_STATUS_SUCCESS;
}
REXAPI LONG WINAPI rex_RtlRunOnceComplete(PINIT_ONCE io, ULONG flags, PVOID ctx)
{
    return rex_InitOnceComplete(io, flags, ctx) ? RX_STATUS_SUCCESS : once_status();
}
REXAPI LONG WINAPI rex_RtlRunOnceExecuteOnce(PINIT_ONCE io, PINIT_ONCE_FN fn, PVOID param, PVOID *ctx)
{
    return rex_InitOnceExecuteOnce(io, fn, param, ctx) ? RX_STATUS_SUCCESS : once_status();
}

/* ======================================================================== */
/*  Locale-name family  (Vista+).                                           */
/* ======================================================================== */
#include "rexlcid.h"     /* REX_LCIDS: every locale identifier Microsoft assigned, with its name (tools/mklcid.py) */
/* one after the other, 0 at the end: for hosts that cannot list their locales (shimapi19.c) */
LCID rexsh_locale_at(int i) { return i >= 0 && i < (int)(sizeof REX_LCIDS / sizeof REX_LCIDS[0]) ? REX_LCIDS[i].lcid : 0; }

/* The name of a locale: from the table - it has the script tags and the
 * names of locales this system has no data for (the language IDs in a
 * font's name table go through here: an unnamed Danish "fed" was taken for
 * an English face name by DirectWrite, and Arial Bold became a family of its
 * own) - else "ll-CC" from the locale's own ISO 639 / ISO 3166 names
 * (98 / NT 4 SP4+: custom locales). */
static int lcid_name_a(LCID lcid, char *out, int cch)
{
    char l[16], c[16]; int lo = 0, hi = REX_LCID_COUNT - 1;
    typedef int (WINAPI *PG)(LCID, LCTYPE, LPSTR, int);
    PG gli;
    if (lcid == 0x7F) { if (cch > 0) out[0] = 0; return 1; }          /* invariant */
    lcid &= 0xFFFF;                                                    /* without the sort order */
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (REX_LCIDS[mid].lcid == lcid) {
            if (lstrlenA(REX_LCIDS[mid].name) >= cch) return 0;
            lstrcpyA(out, REX_LCIDS[mid].name);
            return lstrlenA(out) + 1;
        }
        if (REX_LCIDS[mid].lcid < lcid) lo = mid + 1; else hi = mid - 1;
    }
    gli = (PG)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "GetLocaleInfoA");
    if (gli && gli(lcid, 0x59 /* LOCALE_SISO639LANGNAME */, l, sizeof l) > 1 &&
        gli(lcid, 0x5A /* LOCALE_SISO3166CTRYNAME */, c, sizeof c) > 1 &&
        lstrlenA(l) + lstrlenA(c) + 2 <= cch) {
        wsprintfA(out, "%s-%s", l, c);
        return lstrlenA(out) + 1;
    }
    return 0;
}

static const char *g_l2n_want; static LCID g_l2n_hit; static int g_l2n_prefix;
static BOOL CALLBACK l2n_cb(LPSTR s)
{
    LCID id = 0; char n[32]; const char *p = s; int L;
    while (*p) {
        int c = *p++, v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10
                 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (v < 0) break;
        id = id * 16 + (LCID)v;
    }
    if (!lcid_name_a(id, n, sizeof n)) return TRUE;
    if (lstrcmpiA(n, g_l2n_want) == 0) { g_l2n_hit = id; return FALSE; }
    L = lstrlenA(g_l2n_want);
    if (g_l2n_prefix && !g_l2n_hit && lstrlenA(n) > L && n[L] == '-') {
        char c = n[L]; n[L] = 0;
        if (lstrcmpiA(n, g_l2n_want) == 0) g_l2n_hit = id;   /* "en" -> first "en-XX" */
        n[L] = c;
    }
    return TRUE;
}

REXAPI LCID WINAPI rex_LocaleNameToLCID(LPCWSTR name, DWORD flags)
{
    char a[96]; int i;
    static CRITICAL_SECTION cs; static LONG volatile init;
    typedef BOOL (WINAPI *PE)(LOCALE_ENUMPROCA, DWORD);
    PE en;
    (void)flags;
    if (!name) return GetUserDefaultLCID();
    if (!name[0]) return 0x7F;                                     /* invariant */
    WideCharToMultiByte(CP_ACP, 0, name, -1, a, sizeof a, NULL, NULL);
    if (!lstrcmpiA(a, "!x-sys-default-locale")) return GetSystemDefaultLCID();
    for (i = 0; a[i]; i++) if (a[i] == '_') a[i] = '-';
    for (i = 0; i < REX_LCID_COUNT; i++)
        if (lstrcmpiA(a, REX_LCIDS[i].name) == 0) return REX_LCIDS[i].lcid;
    en = (PE)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "EnumSystemLocalesA");
    if (!en) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    rexl_cs_once(&init, &cs);
    EnterCriticalSection(&cs);
    g_l2n_want = a; g_l2n_hit = 0; g_l2n_prefix = 0;
    en(l2n_cb, 2 /* LCID_SUPPORTED */);
    if (!g_l2n_hit && !strchr(a, '-')) { g_l2n_prefix = 1; en(l2n_cb, 2); }
    i = (int)g_l2n_hit;
    LeaveCriticalSection(&cs);
    if (!i) SetLastError(ERROR_INVALID_PARAMETER);
    return (LCID)i;
}

REXAPI int WINAPI rex_LCIDToLocaleName(LCID lcid, LPWSTR out, int cch, DWORD flags)
{
    char n[96];
    (void)flags;
    if (lcid == 0x0400 /* LOCALE_USER_DEFAULT */ || lcid == 0) lcid = GetUserDefaultLCID();
    else if (lcid == 0x0800 /* LOCALE_SYSTEM_DEFAULT */) lcid = GetSystemDefaultLCID();
    if (!lcid_name_a(lcid, n, sizeof n)) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    if (!out || !cch) return lstrlenA(n) + 1;
    return MultiByteToWideChar(CP_ACP, 0, n, -1, out, cch);
}

REXAPI int WINAPI rex_GetUserDefaultLocaleName(LPWSTR out, int cch)
{
    return rex_LCIDToLocaleName(GetUserDefaultLCID(), out, cch, 0);
}

int WINAPI rex_GetLocaleInfoW(LCID lc, LCTYPE t, LPWSTR out, int cch);   /* shimapi33.c */
/* A language without a country ("en", "zh-Hans"): Windows 7 and later know it
 * as a locale of its own - its name, the language it belongs to, the names it
 * is shown by - and give the rest from the language's first country.  .NET
 * goes from "en-US" to "en" to "" for a text in the user's language; as long
 * as "en" was "en-US" again it never came to the end (F#'s compiler).  The
 * answers are those of Wine 9 and Windows 7.  -1: not one of them */
static int neutral2(LPCWSTR nm, LCID l, LCTYPE t, LPWSTR out, int cch)
{
    LCTYPE base = t & 0xFFFF; WCHAR b[200]; char a[32]; int i, k, sub = 0, dash = -1, n, script = 0;
    if (!nm || !nm[0]) return -1;
    for (i = 0; nm[i]; i = k + (nm[k] != 0), sub++) {
        for (k = i; nm[k] && nm[k] != '-' && nm[k] != '_'; k++) ;
        if (sub && (k - i == 2 || (k - i == 3 && nm[i] >= '0' && nm[i] <= '9'))) return -1;                 /* a country */
        if (sub && k - i != 4) return -1;                                                                    /* something else ("zh-CHS", "es-ES_tradnl") */
        if (sub) { script = 1; dash = i - 1; }
        if (sub > 1 || k > 30) return -1;
    }
    for (i = 0; i < REX_LCID_COUNT && REX_LCIDS[i].lcid != l; i++) ;
    if (i == REX_LCID_COUNT) return -1;
    if (lstrlenA(REX_LCIDS[i].name) >= (int)sizeof a) return -1;
    lstrcpyA(a, REX_LCIDS[i].name);
    switch (base) {
    case 0x71:                                                                       /* LOCALE_INEUTRAL */
        if (t & 0x20000000UL) { if (!cch) return 2; if (cch < 2) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; } out[0] = 1; out[1] = 0; return 2; }
        lstrcpyA(a, "1"); break;
    case 0x5C: break;                                                                /* LOCALE_SNAME */
    case 0x6D: a[script ? dash : 0] = 0; break;                                      /* LOCALE_SPARENT */
    case 0x02: case 0x04: case 0x72: case 0x73: case 0x6F: case 0x1001:              /* the names it is shown by, without the country */
        if ((script && (base == 0x04 || base == 0x6F || base == 0x1001)) || (n = rex_GetLocaleInfoW(l, base, b, 200)) <= 0) return -1;
        for (i = 0; b[i] && !(b[i] == ' ' && b[i + 1] == '('); i++) ;
        if (script && b[i]) { for (k = i; b[k] && b[k] != ','; k++) ; if (b[k]) { b[k++] = ')'; b[k] = 0; } i = lstrlenW(b); }      /* "Serbian (Latin, Serbia)" */
        b[i] = 0;
        if (cch && (!out || cch < i + 1)) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; }
        if (cch) lstrcpyW(out, b);
        return i + 1;
    default: return -1;
    }
    n = lstrlenA(a) + 1;
    if (!cch) return n;
    if (!out || cch < n) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; }
    return MultiByteToWideChar(CP_ACP, 0, a, -1, out, cch);
}
REXAPI int WINAPI
rex_GetLocaleInfoEx(LPCWSTR locale, LCTYPE type, LPWSTR data, int cch)
{
    LCID l = rex_LocaleNameToLCID(locale, 0);
    int r = neutral2(locale, l, type, data, cch);
    if (r >= 0) return r;
    return rex_GetLocaleInfoW(l, type, data, cch);      /* shimapi33.c: also the later LCTYPEs */
}

int WINAPI rex_CompareStringW(LCID, DWORD, LPCWSTR, int, LPCWSTR, int);
int WINAPI rex_LCMapStringW(LCID, DWORD, LPCWSTR, int, LPWSTR, int);
REXAPI int WINAPI
rex_CompareStringEx(LPCWSTR locale, DWORD flags, LPCWSTR s1, int c1,
                    LPCWSTR s2, int c2, void *v, void *r, LPARAM p)
{
    LCID l = rex_LocaleNameToLCID(locale, 0);
    (void)v; (void)r; (void)p;
    return rex_CompareStringW(l, flags, s1, c1, s2, c2);     /* shimapi73.c: knows LOCALE_INVARIANT */
}

REXAPI int WINAPI
rex_LCMapStringEx(LPCWSTR locale, DWORD flags, LPCWSTR src, int sc,
                  LPWSTR dst, int dc, void *v, void *r, LPARAM p)
{
    LCID l = rex_LocaleNameToLCID(locale, 0);
    (void)v; (void)r; (void)p;
    return rex_LCMapStringW(l, flags, src, sc, dst, dc);     /* shimapi83.c */
}

/* ======================================================================== */
/*  Process / module helpers                                                */
/* ======================================================================== */
/* QueryFullProcessImageNameA: shimapi222.c */
/* SetThreadErrorMode: shimapi229.c */

/* psapi's GetModuleFileNameExA / GetModuleBaseNameA: the K32 forms (shimapi6.c, shimapi29.c) */
DWORD WINAPI rex_K32GetModuleFileNameExA(HANDLE p, HMODULE m, LPSTR b, DWORD n);
DWORD WINAPI rex_K32GetModuleBaseNameA(HANDLE p, HMODULE m, LPSTR b, DWORD n);
REXAPI DWORD WINAPI
rex_GetModuleFileNameExA(HANDLE proc, HMODULE mod, LPSTR buf, DWORD sz)
{
    return rex_K32GetModuleFileNameExA(proc, mod, buf, sz);
}
REXAPI DWORD WINAPI
rex_GetModuleBaseNameA(HANDLE proc, HMODULE mod, LPSTR buf, DWORD sz)
{
    return rex_K32GetModuleBaseNameA(proc, mod, buf, sz);
}

/* ======================================================================== */
/*  GetFinalPathNameByHandle - Vista+ ; pre-Vista via GetMappedFileName      */
/* ======================================================================== */
typedef DWORD (WINAPI *PFN_GMFN)(HANDLE, LPVOID, LPSTR, DWORD);
/* the name of a file through a mapping of it (Windows 9x files; NT when the
 * object name cannot be had); GetFinalPathNameByHandle itself: shimapi32.c */
DWORD rexsh_final_mapped_a(HANDLE h, LPSTR buf, DWORD cch)
{
    HANDLE map; void *view; DWORD rc = 0; char name[MAX_PATH];
    HMODULE k32, psapi; PFN_GMFN gmfn;
    if (GetFileSize(h, NULL) == 0) return 0;     /* cannot map an empty file   */
    map = CreateFileMappingA(h, NULL, PAGE_READONLY, 0, 1, NULL);
    if (!map) return 0;
    view = MapViewOfFile(map, FILE_MAP_READ, 0, 0, 1);
    if (view) {
        k32 = GetModuleHandleA("kernel32.dll");
        gmfn = (PFN_GMFN)GetProcAddress(k32, "K32GetMappedFileNameA");
        if (!gmfn) { psapi = LoadLibraryA("psapi.dll");
            if (psapi) gmfn = (PFN_GMFN)GetProcAddress(psapi, "GetMappedFileNameA"); }
        if (gmfn && gmfn(GetCurrentProcess(), view, name, MAX_PATH)) {
            char drives[256], d[3], target[MAX_PATH]; char *p;
            GetLogicalDriveStringsA(sizeof drives, drives);
            for (p = drives; *p; p += lstrlenA(p) + 1) {
                d[0] = p[0]; d[1] = ':'; d[2] = 0;
                if (QueryDosDeviceA(d, target, MAX_PATH)) {
                    int tl = lstrlenA(target);
                    if (lstrlenA(name) >= tl &&
                        rexl_strnicmp(name, target, tl) == 0) {
                        wsprintfA(buf, "%s%s", d, name + tl);
                        rc = (DWORD)lstrlenA(buf);
                        break;
                    }
                }
            }
            if (!rc && cch) { rexl_strcpyn(buf, name, cch); rc = (DWORD)lstrlenA(buf); }
        }
        UnmapViewOfFile(view);
    }
    CloseHandle(map);
    return rc;
}
