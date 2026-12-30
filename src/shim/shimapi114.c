/*
 * shimapi114.c - RetroExtender shim: work items and timer queues; ends of ntdll, shlwapi and tracing
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Work items and timer queues came with Windows 2000.  Until now REXSHIM made
 * a new thread for every work item and for every timer.  A new thread is dear
 * in a big program - the system calls the entry point of every DLL for it -
 * so this is a pool as on Windows:
 *
 *   work items     threads wait 30 seconds for the next item before they end;
 *                  an item that finds no waiting thread gets a new one, up to
 *                  the limit (500, or WT_SET_MAX_THREADPOOL_THREADS).  Items
 *                  for the I/O or the persistent thread (flags 1 and 80h) go
 *                  to one thread that never ends and waits alertably.
 *   timer queues   one thread per queue keeps the time; the callbacks run in
 *                  the pool, or in that thread when the timer says so (20h).
 *                  A periodic timer keeps its rhythm; when the machine was
 *                  too slow for it, it goes on from now instead of catching
 *                  up in a burst.
 *
 * Deleting: with no event the caller gets ERROR_IO_PENDING when a callback
 * is still running and the timer goes when it is over; with
 * INVALID_HANDLE_VALUE the call waits for it; with an event of the caller's,
 * that is set.
 *
 * The rest are small functions that .NET 3.0 / 4.0 and Windows' own update
 * installer import:
 *
 *   ntdll     DbgPrintEx vDbgPrintEx RtlInitializeSListHead
 *             RtlInterlockedPushEntrySList RtlInterlockedPopEntrySList
 *             RtlInterlockedFlushSList RtlQueryDepthSList RtlFirstEntrySList
 *             NtYieldExecution NtSetSystemInformation
 *   kernel32  DelayLoadFailureHook
 *   advapi32  TraceMessage TraceMessageVa (no trace session can exist here)
 *   gdi32     GdiEntry13 (DirectDraw's "have the display settings changed")
 *   shlwapi   UrlIsA/W UrlIsOpaqueA/W UrlIsNoHistoryA/W
 */
#include <windows.h>
#include <string.h>
#include <stdarg.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif

#define IOTHREAD114    0x00000001UL
#define ONLYONCE114    0x00000008UL
#define INTIMER114     0x00000020UL
#define PERSIST114     0x00000080UL

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);        /* shimapi25.c */
static void *new114(DWORD n) { return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n); }
static void free114(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
static FARPROC k32_114(const char *fn) { return GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), fn); }

/* ---- the pool ---------------------------------------------------------------- */
typedef struct WI114 { struct WI114 *next; LPTHREAD_START_ROUTINE fn; PVOID ctx; } WI114;
typedef struct { WI114 *head, *tail; int queued; } Q114;
static CRITICAL_SECTION g_cs; static LONG g_csi;
static Q114 g_work, g_io; static HANDLE g_sem, g_iosem, g_ioth;
static int g_threads, g_idle, g_max = 500;
static void lock114(void) { rexl_cs_once(&g_csi, &g_cs); EnterCriticalSection(&g_cs); }
#define unlock114() LeaveCriticalSection(&g_cs)

static void put114(Q114 *q, WI114 *w) { w->next = NULL; if (q->tail) q->tail->next = w; else q->head = w; q->tail = w; q->queued++; }
static WI114 *get114(Q114 *q) { WI114 *w = q->head; if (w) { q->head = w->next; if (!q->head) q->tail = NULL; q->queued--; } return w; }

static DWORD WINAPI worker114(LPVOID p)
{
    WI114 *w; (void)p;
    for (;;) {
        DWORD r = WaitForSingleObject(g_sem, 30000);
        lock114();
        w = get114(&g_work);
        if (w) g_idle--;
        else if (r != WAIT_OBJECT_0) { g_idle--; g_threads--; unlock114(); return 0; }
        unlock114();
        if (!w) continue;                               /* another thread was quicker */
        { LPTHREAD_START_ROUTINE fn = w->fn; PVOID ctx = w->ctx; free114(w); fn(ctx); }
        lock114(); g_idle++; unlock114();
    }
}
static DWORD WINAPI iothread114(LPVOID p)
{
    WI114 *w; (void)p;
    for (;;) {
        if (WaitForSingleObjectEx(g_iosem, INFINITE, TRUE) != WAIT_OBJECT_0) continue;       /* an APC ran */
        lock114(); w = get114(&g_io); unlock114();
        if (w) { LPTHREAD_START_ROUTINE fn = w->fn; PVOID ctx = w->ctx; free114(w); fn(ctx); }
    }
}
static BOOL post114(LPTHREAD_START_ROUTINE fn, PVOID ctx, ULONG fl)
{
    WI114 *w = (WI114 *)new114(sizeof *w); HANDLE t = NULL; DWORD id; BOOL ok = TRUE;
    if (!w) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    w->fn = fn; w->ctx = ctx;
    lock114();
    if (fl & (IOTHREAD114 | PERSIST114)) {
        if (!g_iosem) g_iosem = CreateSemaphoreA(NULL, 0, 0x7FFFFFFF, NULL);
        if (!g_ioth && g_iosem) g_ioth = CreateThread(NULL, 0, iothread114, NULL, 0, &id);
        if (g_ioth) { put114(&g_io, w); ReleaseSemaphore(g_iosem, 1, NULL); } else ok = FALSE;
    } else {
        int max = (int)(fl >> 16);
        if (max > 0) g_max = max;
        if (!g_sem) g_sem = CreateSemaphoreA(NULL, 0, 0x7FFFFFFF, NULL);
        if (g_sem) {
            put114(&g_work, w);
            if (g_idle < g_work.queued && g_threads < g_max) {
                g_threads++; g_idle++;                   /* (counted here: the next item must not count on it too) */
                t = CreateThread(NULL, 0, worker114, NULL, 0, &id);
                if (t) CloseHandle(t);
                else {
                    g_threads--; g_idle--;
                    if (!g_threads) {                    /* nobody would ever run it */
                        WI114 **pp; for (pp = &g_work.head; *pp && *pp != w; pp = &(*pp)->next) ;
                        if (*pp) *pp = w->next;
                        for (g_work.tail = g_work.head; g_work.tail && g_work.tail->next; g_work.tail = g_work.tail->next) ;
                        g_work.queued--; ok = FALSE;
                    }
                }
            }
            if (ok) ReleaseSemaphore(g_sem, 1, NULL);
        } else ok = FALSE;
    }
    unlock114();
    if (!ok) { free114(w); SetLastError(ERROR_NOT_ENOUGH_MEMORY); }
    return ok;
}
REXAPI BOOL WINAPI rex_QueueUserWorkItem(LPTHREAD_START_ROUTINE fn, PVOID ctx, ULONG fl)
{
    typedef BOOL (WINAPI *P)(LPTHREAD_START_ROUTINE, PVOID, ULONG); static P h; static int asked;
    if (!asked) { h = (P)k32_114("QueueUserWorkItem"); asked = 1; }
    if (h) return h(fn, ctx, fl);
    if (!fn) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    return post114(fn, ctx, fl);
}

/* ---- timer queues -------------------------------------------------------------- */
typedef VOID (CALLBACK *TCB114)(PVOID, BOOLEAN);
typedef struct TM114 {
    DWORD magic; struct TM114 *next; struct TQ114 *q; TCB114 cb; PVOID ctx;
    DWORD due, period; ULONG fl; int armed, running, dead, spent; HANDLE done; int waited;
} TM114;
typedef struct TQ114 { DWORD magic; TM114 *list; HANDLE wake; DWORD tid; int dead; HANDLE done; int waited; } TQ114;
#define TMAGIC 0x314D5452UL        /* "RTM1" */
#define QMAGIC 0x31515452UL        /* "RTQ1" */
static TQ114 *g_defq;

/* the caller holds the lock: a dead timer nobody runs any more goes */
static void reap114(TM114 *t)
{
    TM114 **pp; TQ114 *q = t->q; HANDLE ev = t->done;
    if (!t->dead || t->running) return;
    for (pp = &q->list; *pp && *pp != t; pp = &(*pp)->next) ;
    if (*pp) *pp = t->next;
    t->magic = 0; free114(t);
    if (ev) SetEvent(ev);
    if (q->dead && !q->list) SetEvent(q->wake);          /* the queue's thread ends it */
}
static void run114(TM114 *t)
{
    t->cb(t->ctx, TRUE);
    lock114(); t->running--; reap114(t); unlock114();
}
static DWORD WINAPI fire114(LPVOID p) { run114((TM114 *)p); return 0; }

static DWORD WINAPI queue114(LPVOID p)
{
    TQ114 *q = (TQ114 *)p; TM114 *t; HANDLE ev;
    for (;;) {
        DWORD now, wait = INFINITE; TM114 *hit = NULL;
        lock114();
        if (q->dead && !q->list) break;
        now = GetTickCount();
        for (t = q->list; t; t = t->next) {
            LONG d;
            if (t->dead || !t->armed) continue;
            d = (LONG)(t->due - now);
            if (d <= 0) { if (!hit || (LONG)(t->due - hit->due) < 0) hit = t; }
            else if ((DWORD)d < wait) wait = (DWORD)d;
        }
        if (hit) {
            hit->running++;
            if (hit->period && !(hit->fl & ONLYONCE114)) { hit->due += hit->period; if ((LONG)(hit->due - now) <= 0) hit->due = now + hit->period; }
            else { hit->armed = 0; hit->spent = 1; }
            unlock114();
            if (hit->fl & INTIMER114) run114(hit);
            else if (!post114(fire114, hit, hit->fl & 0xFFFFUL)) run114(hit);
            continue;
        }
        unlock114();
        WaitForSingleObject(q->wake, wait);
    }
    ev = q->done;                                        /* (still locked) */
    CloseHandle(q->wake); q->magic = 0; free114(q);
    unlock114();
    if (ev) SetEvent(ev);
    return 0;
}
static TQ114 *newq114(void)
{
    TQ114 *q = (TQ114 *)new114(sizeof *q); HANDLE t;
    if (!q) return NULL;
    q->magic = QMAGIC; q->wake = CreateEventA(NULL, FALSE, FALSE, NULL);
    t = q->wake ? CreateThread(NULL, 0, queue114, q, 0, &q->tid) : NULL;
    if (!t) { if (q->wake) CloseHandle(q->wake); free114(q); return NULL; }
    CloseHandle(t);
    return q;
}
REXAPI HANDLE WINAPI rex_CreateTimerQueue(void)
{
    typedef HANDLE (WINAPI *P)(void); P h = (P)k32_114("CreateTimerQueue");
    TQ114 *q;
    if (h) return h();
    if ((q = newq114()) == NULL) SetLastError(ERROR_NOT_ENOUGH_MEMORY);
    return (HANDLE)q;
}
REXAPI BOOL WINAPI rex_CreateTimerQueueTimer(PHANDLE out, HANDLE qh, TCB114 cb, PVOID ctx, DWORD due, DWORD per, ULONG fl)
{
    typedef BOOL (WINAPI *P)(PHANDLE, HANDLE, TCB114, PVOID, DWORD, DWORD, ULONG); P h = (P)k32_114("CreateTimerQueueTimer");
    TQ114 *q = (TQ114 *)qh; TM114 *t;
    if (h) return h(out, qh, cb, ctx, due, per, fl);
    if (!out || !cb) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    t = (TM114 *)new114(sizeof *t);
    if (!t) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    lock114();
    if (!q) { if (!g_defq) g_defq = newq114(); q = g_defq; }
    if (!q || q->magic != QMAGIC || q->dead) { unlock114(); free114(t); SetLastError(q ? ERROR_INVALID_HANDLE : ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    t->magic = TMAGIC; t->q = q; t->cb = cb; t->ctx = ctx; t->period = per; t->fl = fl;
    t->due = GetTickCount() + due; t->armed = due != INFINITE;
    t->next = q->list; q->list = t;
    *out = (HANDLE)t;                                    /* before the first callback can run */
    SetEvent(q->wake);
    unlock114();
    return TRUE;
}
REXAPI BOOL WINAPI rex_ChangeTimerQueueTimer(HANDLE qh, HANDLE tm, ULONG due, ULONG per)
{
    typedef BOOL (WINAPI *P)(HANDLE, HANDLE, ULONG, ULONG); P h = (P)k32_114("ChangeTimerQueueTimer");
    TM114 *t = (TM114 *)tm;
    if (h) return h(qh, tm, due, per);
    if (!t || t->magic != TMAGIC) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    lock114();
    if (!t->dead && !t->spent) {                         /* one that ran its only time (no period) stays as it is, also from its own callback (Wine's sync test) */
        t->period = per; t->due = GetTickCount() + due; t->armed = due != INFINITE;
        SetEvent(t->q->wake);
    }
    unlock114();
    return TRUE;
}
REXAPI BOOL WINAPI rex_DeleteTimerQueueTimer(HANDLE qh, HANDLE tm, HANDLE ev)
{
    typedef BOOL (WINAPI *P)(HANDLE, HANDLE, HANDLE); P h = (P)k32_114("DeleteTimerQueueTimer");
    TM114 *t = (TM114 *)tm; HANDLE w = NULL; int busy;
    if (h) return h(qh, tm, ev);
    if (!t || t->magic != TMAGIC) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (ev == INVALID_HANDLE_VALUE) { w = CreateEventA(NULL, TRUE, FALSE, NULL); if (!w) return FALSE; ev = w; }
    lock114();
    if (t->dead) { unlock114(); if (w) CloseHandle(w); SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    t->dead = 1; t->armed = 0; t->done = ev; busy = t->running;
    reap114(t);
    unlock114();
    if (w) { WaitForSingleObject(w, INFINITE); CloseHandle(w); return TRUE; }
    if (busy) { SetLastError(ERROR_IO_PENDING); return FALSE; }
    return TRUE;
}
REXAPI BOOL WINAPI rex_CancelTimerQueueTimer(HANDLE qh, HANDLE tm) { return rex_DeleteTimerQueueTimer(qh, tm, NULL); }
REXAPI BOOL WINAPI rex_DeleteTimerQueueEx(HANDLE qh, HANDLE ev)
{
    typedef BOOL (WINAPI *P)(HANDLE, HANDLE); P h = (P)k32_114("DeleteTimerQueueEx");
    TQ114 *q = (TQ114 *)qh; TM114 *t, *n; HANDLE w = NULL; int busy = 0;
    if (h) return h(qh, ev);
    if (!q || q->magic != QMAGIC) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (ev == INVALID_HANDLE_VALUE) { w = CreateEventA(NULL, TRUE, FALSE, NULL); if (!w) return FALSE; ev = w; }
    lock114();
    if (q->dead) { unlock114(); if (w) CloseHandle(w); SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    q->dead = 1; q->done = ev;
    for (t = q->list; t; t = n) { n = t->next; if (t->running) busy = 1; if (!t->dead) { t->dead = 1; t->armed = 0; } reap114(t); }
    SetEvent(q->wake);
    unlock114();
    if (w) { WaitForSingleObject(w, INFINITE); CloseHandle(w); return TRUE; }
    if (busy) { SetLastError(ERROR_IO_PENDING); return FALSE; }
    return TRUE;
}
REXAPI BOOL WINAPI rex_DeleteTimerQueue(HANDLE qh) { return rex_DeleteTimerQueueEx(qh, NULL); }

/* ---- ntdll --------------------------------------------------------------------- */
/* (DbgPrintEx prints for the components a debugger has switched on: none is) */
REXAPI ULONG __cdecl rex_DbgPrintEx(ULONG comp, ULONG level, const char *fmt, ...) { (void)comp; (void)level; (void)fmt; return 0; }
REXAPI ULONG WINAPI rex_vDbgPrintEx(ULONG comp, ULONG level, const char *fmt, va_list a) { (void)comp; (void)level; (void)fmt; (void)a; return 0; }
REXAPI void WINAPI rex_InitializeSListHead(void *h); REXAPI void *WINAPI rex_InterlockedPushEntrySList(void *h, void *e);        /* shimapi4.c */
REXAPI void *WINAPI rex_InterlockedPopEntrySList(void *h); REXAPI void *WINAPI rex_InterlockedFlushSList(void *h); REXAPI USHORT WINAPI rex_QueryDepthSList(void *h);
REXAPI void WINAPI rex_RtlInitializeSListHead(PVOID h) { rex_InitializeSListHead(h); }
REXAPI PVOID WINAPI rex_RtlInterlockedPushEntrySList(PVOID h, PVOID e) { return rex_InterlockedPushEntrySList(h, e); }
REXAPI PVOID WINAPI rex_RtlInterlockedPopEntrySList(PVOID h) { return rex_InterlockedPopEntrySList(h); }
REXAPI PVOID WINAPI rex_RtlInterlockedFlushSList(PVOID h) { return rex_InterlockedFlushSList(h); }
REXAPI USHORT WINAPI rex_RtlQueryDepthSList(PVOID h) { return rex_QueryDepthSList(h); }
REXAPI PVOID WINAPI rex_RtlFirstEntrySList(const PVOID *h) { return h ? *h : NULL; }          /* 32-bit header: the first link */
REXAPI LONG WINAPI rex_NtYieldExecution(void) { Sleep(0); return 0x40000024L /* STATUS_NO_YIELD_PERFORMED */; }
REXAPI LONG WINAPI rex_NtSetSystemInformation(int cls, PVOID p, ULONG n)
{
    typedef LONG (WINAPI *P)(int, PVOID, ULONG); P f = (P)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtSetSystemInformation");
    return f ? f(cls, p, n) : (LONG)0xC0000003L /* STATUS_INVALID_INFO_CLASS */;
}

/* what the delay-load helper of the system's own DLLs calls when a DLL or a
 * function is missing: a function that raises ERROR_DELAY_LOAD_FAILED (1285).
 * That number is what Microsoft's own code waits for: .NET Native's runtime
 * (mrt100_app.dll) catches it and nothing else, and takes its own collector
 * then.  (Visual C++'s helper in the program itself raises C06D007E / 7F.) */
static DWORD WINAPI delayfail114(void) { RaiseException(1285, 0, 0, NULL); return 0; }
FARPROC rexsh_nofn(const char *dll, const char *fn);      /* shimapi523.c */
REXAPI FARPROC WINAPI rex_DelayLoadFailureHook(LPCSTR dll, LPCSTR fn)
{
    rexsh_trace("delay load failed", ((ULONG_PTR)fn >> 16) ? fn : dll ? dll : "", (DWORD)(ULONG_PTR)fn, 0);
    { FARPROC f = rexsh_nofn(dll, fn); if (f) return f; }
    return (FARPROC)delayfail114;
}

/* ---- tracing --------------------------------------------------------------------- */
REXAPI ULONG __cdecl rex_TraceMessage(ULONGLONG h, ULONG fl, const GUID *g, USHORT n, ...) { (void)h; (void)fl; (void)g; (void)n; return ERROR_INVALID_HANDLE; }
REXAPI ULONG WINAPI rex_TraceMessageVa(ULONGLONG h, ULONG fl, const GUID *g, USHORT n, va_list a) { (void)h; (void)fl; (void)g; (void)n; (void)a; return ERROR_INVALID_HANDLE; }

/* ---- gdi32 ------------------------------------------------------------------------ */
/* DdQueryDisplaySettingsUniqueness: a number that is another one after the
 * display settings changed.  WPF's renderer compares it before each frame. */
REXAPI ULONG WINAPI rex_GdiEntry13(void)
{
    static ULONG last, count = 1; ULONG now; HDC dc = GetDC(NULL);
    now = (ULONG)GetSystemMetrics(SM_CXSCREEN) * 0x9E3779B1UL ^ (ULONG)GetSystemMetrics(SM_CYSCREEN) * 0x85EBCA6BUL;
    if (dc) { now ^= (ULONG)(GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES)) << 3; ReleaseDC(NULL, dc); }
    if (last && last != now) count++;
    last = now;
    return count;
}

/* ---- shlwapi --------------------------------------------------------------------- */
static int scheme114(LPCWSTR u, char *s, int cap)       /* length of the scheme (without ':'), 0: none */
{
    int i;
    for (i = 0; u[i] && u[i] != ':'; i++) {
        WCHAR c = u[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (i && ((c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.')))) return 0;
        if (i < cap - 1) s[i] = (char)(c >= 'A' && c <= 'Z' ? c + 32 : c);
    }
    if (u[i] != ':' || i < 2) return 0;                  /* (one letter: a drive) */
    s[i < cap - 1 ? i : cap - 1] = 0;
    return i;
}
static int one114(const char *s, const char *const *l) { for (; *l; l++) if (!rexl_ncmp(s, *l)) return 1; return 0; }
REXAPI BOOL WINAPI rex_UrlIsW(LPCWSTR u, int what)
{
    static const char *const opaque[] = { "mailto", "shell", "javascript", "jscript", "livescript", "vbscript", "about", 0 };
    static const char *const nohist[] = { "mailto", "javascript", "jscript", "livescript", "vbscript", "about", 0 };
    char s[32]; int k, n;
    if (!u) return FALSE;
    s[0] = 0; k = scheme114(u, s, sizeof s); n = lstrlenW(u);
    switch (what) {
    case 0: return k != 0;                                                          /* URLIS_URL */
    case 1: return k && one114(s, opaque);                                          /* URLIS_OPAQUE */
    case 2: return k && one114(s, nohist);                                          /* URLIS_NOHISTORY */
    case 3: return k && !rexl_ncmp(s, "file");                                      /* URLIS_FILEURL */
    case 4:                                                                         /* URLIS_APPLIABLE: a scheme can be guessed */
        if (k) return TRUE;
        return (((u[0] | 32) >= 'a' && (u[0] | 32) <= 'z') && u[1] == ':') || (u[0] == '\\' && u[1] == '\\') ||
               (((u[0] | 32) == 'w') && ((u[1] | 32) == 'w') && ((u[2] | 32) == 'w') && u[3] == '.') ||
               (((u[0] | 32) == 'f') && ((u[1] | 32) == 't') && ((u[2] | 32) == 'p') && u[3] == '.');
    case 5: return n && (u[n - 1] == '/' || (u[n - 1] == '\\' && (!k || !rexl_ncmp(s, "file"))));       /* URLIS_DIRECTORY */
    case 6: { int i; for (i = k ? k + 1 : 0; u[i]; i++) { if (u[i] == '#') return FALSE; if (u[i] == '?') return TRUE; } return FALSE; }     /* URLIS_HASQUERY */
    }
    return FALSE;
}
REXAPI BOOL WINAPI rex_UrlIsA(LPCSTR u, int what)
{
    WCHAR b[2084]; if (!u || !MultiByteToWideChar(CP_ACP, 0, u, -1, b, 2084)) return FALSE;
    return rex_UrlIsW(b, what);
}
REXAPI BOOL WINAPI rex_UrlIsOpaqueW(LPCWSTR u) { return rex_UrlIsW(u, 1); }
REXAPI BOOL WINAPI rex_UrlIsOpaqueA(LPCSTR u) { return rex_UrlIsA(u, 1); }
REXAPI BOOL WINAPI rex_UrlIsNoHistoryW(LPCWSTR u) { return rex_UrlIsW(u, 2); }
REXAPI BOOL WINAPI rex_UrlIsNoHistoryA(LPCSTR u) { return rex_UrlIsA(u, 2); }
