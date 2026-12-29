/*
 * shimapi365.c - REXSHIM batch 365: no thread starves on Windows NT 3.x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * NT 3.x gives the processor to the thread of the highest priority and to no
 * other as long as that one can run.  Later systems look for threads that
 * wait for the processor for seconds and lift them.  Programs of today count
 * on it: Chrome 159's page process spins without a pause ("while (state !=
 * done);") until another thread has loaded DirectWrite, and its spinning
 * thread has the higher priority - LoadLibrary took the other one 270
 * seconds (seen), the browser stood still.
 *
 * From the first SetThreadPriority of a program on, a thread looks twice a
 * second at what the system tells about all threads and does two things:
 *
 *   - threads that could run for a second and a half and did not once are lifted
 *     to 12 for a moment, eight at a time, as the "balance set manager" of later
 *     systems does it (there: after about four seconds).  However many others
 *     fill the processor, every thread gets on.  (Chrome 159: two threads of the
 *     background had two switches in 16 seconds, measured with thrtop.c.)
 *   - a thread that has more than half of the time while another thread of the
 *     same program starves is most likely waiting for that one without a pause.
 *     It goes down to the level of the other for three seconds at most, so that
 *     they take turns; it comes back at once when it starves itself or needs
 *     less.
 *
 * The first version only lowered the busiest thread, for any other in the
 * system, until it had less to do: under load it held down the main thread of
 * Chrome's browser at the level of its background threads.
 *
 *   - the same for programs of several processes, where no single thread has half of the time.  NT 3.x puts the program in front two higher,
 *     and Chrome its own window's thread and the one that draws one higher: 10, 8, and 7 for the page.  With the wheel turning on the tab the
 *     first two and what Windows does for their drawing had 90 of 100 parts, the page 1 to 8: white for minutes, then "Page Unresponsive"
 *     (NT 3.1 and 3.51; probe kidshare).  When a thread that its program did not put below the normal priority starves and threads above it, of processes of the same program, have
 *     two fifths of the time together, each of these that has a tenth, or wants the processor right now, goes down to its level, for three
 *     seconds at most (not one below them that starves as well).  All at the same time: one after the other, the one still above kept it all and the lowered one starved itself.
 *
 * Threads that only do a little often (sound) are never touched.  One process
 * does this for all (mutex RexStarve).
 */
#include <windows.h>
#include "rexshare.h"
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#define REXAPI

/* NtQuerySystemInformation(5) of NT 3.x: shimapi29.c has the measured layout */
#define P_NEXT   0x00
#define P_NTHR   0x04
#define P_THR    0x88
#define P_BASE   0x40                                        /* the priority of the process */
#define P_NAME   0x38                                        /* the program, a UNICODE_STRING */
#define T_SIZE   0x40
#define T_KERNEL 0x00
#define T_USER   0x08
#define T_PID    0x20
#define T_TID    0x24
#define T_BASE   0x2C
#define T_SWITCH 0x30
#define T_STATE  0x34                                       /* 1: could run, 2: runs */
#define RD365(p, o) (*(const DWORD *)((const BYTE *)(p) + (o)))
typedef struct { DWORD tid, pid, sw, cpu, prog, ms, st; int base, wait, own; } T365;       /* own: the priority of its process */       /* wait: how often it was seen waiting for the processor without having had it */
typedef struct { DWORD tid; HANDLE h; int was, now, calm, age; } L365;
#define LIFT365 8                                           /* threads lifted at a time */
#define MAX365 2048
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

static HANDLE thread365(DWORD pid, DWORD tid)               /* NT 3.x has no OpenThread, its kernel has */
{
    typedef LONG (WINAPI *P)(HANDLE *, DWORD, void *, void *); static P f;
    struct { DWORD len; HANDLE root; void *name; DWORD attr; void *sd, *qos; } oa; DWORD cid[2]; HANDLE h = NULL;
    if (!f) f = (P)rexl_proc("NTDLL.DLL", "NtOpenThread");
    memset(&oa, 0, sizeof oa); oa.len = sizeof oa; cid[0] = pid; cid[1] = tid;
    return f && f(&h, 0x60 /* THREAD_SET_INFORMATION | THREAD_QUERY_INFORMATION */, &oa, cid) >= 0 ? h : NULL;
}
/* Up for a moment: the priority the thread has now, not the one it is given (KeSetPriorityThread): the system takes it down
 * again by one with every slice of time, as after an event.  The first version gave THREAD_PRIORITY_TIME_CRITICAL and
 * took it back 60 ms later - if it came to that: NT 3.1 puts all threads of a program two lower when another window
 * comes to the front, this one too.  So it was at 13, the lifted one at 15 and waiting in a loop: nobody else had the
 * processor any more, for good (Chrome's new tab page, measured).  UP365 is below what is left to this thread then. */
#define UP365 12
static int up365(HANDLE h)
{
    typedef LONG (WINAPI *P)(HANDLE, ULONG, void *, ULONG); static P f; LONG pri = UP365;
    if (!f) f = (P)rexl_proc("NTDLL.DLL", "NtSetInformationThread");
    return f && f(h, 2 /* ThreadPriority */, &pri, sizeof pri) >= 0;
}
static DWORD prog365(const BYTE *p, const BYTE *buf, DWORD size)      /* a number for the program's name, 0: none */
{
    WORD n = (WORD)(*(const WORD *)(p + P_NAME) / 2), i; const BYTE *w = *(const BYTE *const *)(p + P_NAME + 4); DWORD h = 2166136261UL;
    if (!n || w < buf || w + n * 2 > buf + size) return 0;
    for (i = 0; i < n; i++) { WCHAR c = ((const WCHAR *)w)[i]; if (c >= 'a' && c <= 'z') c -= 32; h = (h ^ c) * 16777619UL; }
    return h ? h : 1;
}
/* a thread down to `level'; `was - now' is what it is lowered by */
static void lower365(L365 *low, int *nlow, DWORD pid, DWORD tid, int base, int level, const char *say)
{
    HANDLE h; int k, was, now;
    if (*nlow >= 8 || (h = thread365(pid, tid)) == NULL) return;
    was = GetThreadPriority(h);
    for (k = 0; k < *nlow && low[k].tid != tid; k++) ;
    if (was <= 2 && was > -2) {                              /* (-15 and 15 are what they say) */
        now = was - (base - level); if (now < -2) now = -2;
        if (now < was && SetThreadPriority(h, now)) {
            static int told;
            if (k < *nlow) { CloseHandle(h); low[k].now = now; low[k].calm = low[k].age = 0; }
            else { low[k].tid = tid; low[k].h = h; low[k].was = was; low[k].now = now; low[k].calm = low[k].age = 0; ++*nlow; if (told < 40) { told++; rexsh_trace(say, NULL, tid, (DWORD)((base << 16) | level)); } }
            return;
        }
    }
    CloseHandle(h);
}
static DWORD WINAPI watch365(LPVOID x)
{
    typedef LONG (WINAPI *Q)(ULONG, void *, ULONG, ULONG *); Q q = (Q)rexl_proc("NTDLL.DLL", "NtQuerySystemInformation");
    HANDLE one = rexl_share_mutex("RexStarve"); BYTE *buf = NULL; DWORD size = 0x10000, t0, t1, off, i; T365 *a, *b, *s; L365 low[8]; int na = 0, nb, nlow = 0, turn = 0, k, m;
    (void)x;
    a = (T365 *)VirtualAlloc(NULL, 2 * MAX365 * sizeof(T365), MEM_COMMIT, PAGE_READWRITE);
    if (!q || !one || !a) return 0;
    b = a + MAX365;
    WaitForSingleObject(one, INFINITE);                      /* (the process that did it is gone: it is ours) */
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    t0 = GetTickCount();
    for (;;) {
        ULONG need = 0; LONG st; DWORD span, hogcpu = 0, hogpid = 0, hogtid = 0; int hogbase = 0, hungry = -100;
        Sleep(500);
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);               /* (see up365) */
        if (!buf && (buf = (BYTE *)VirtualAlloc(NULL, size, MEM_COMMIT, PAGE_READWRITE)) == NULL) return 0;
        st = q(5, buf, size, &need);
        if (st == (LONG)0xC0000004UL && size < 0x400000UL) { VirtualFree(buf, 0, MEM_RELEASE); buf = NULL; size *= 2; continue; }
        if (st < 0) continue;
        t1 = GetTickCount(); span = t1 - t0; t0 = t1; if (!span) continue;
        nb = 0; m = 0;
        for (off = 0; off + P_THR <= size; ) {
            const BYTE *p = buf + off; DWORD n = RD365(p, P_NTHR), prog = prog365(p, buf, size);
            for (i = 0; i < n && off + P_THR + (i + 1) * T_SIZE <= size && nb < MAX365; i++) {
                const BYTE *t = p + P_THR + i * T_SIZE; DWORD d, tid = RD365(t, T_TID); T365 *o = NULL;
                if (!RD365(t, T_PID)) continue;              /* the idle thread */
                s = &b[nb++]; s->tid = tid; s->pid = RD365(t, T_PID); s->sw = RD365(t, T_SWITCH); s->cpu = RD365(t, T_KERNEL) + RD365(t, T_USER); s->base = (int)RD365(t, T_BASE); s->wait = 0; s->prog = prog; s->ms = 0; s->st = RD365(t, T_STATE); s->own = (int)RD365(p, P_BASE);
                for (k = 0; k < na && !o; k++, m = m + 1 < na ? m + 1 : 0) if (a[m].tid == tid) o = &a[m];     /* (the order hardly changes) */
                if (!o) continue;
                d = (s->cpu - o->cpu) / 10000;               /* 100 ns -> ms */
                s->ms = d <= span * 2 ? d : 0;               /* (a number used again for a new thread) */
                if (RD365(t, T_STATE) == 1 && s->sw == o->sw && !d) s->wait = o->wait + 1;
                if (d > hogcpu) { hogcpu = d; hogpid = RD365(t, T_PID); hogtid = tid; hogbase = s->base; }
                for (k = 0; k < nlow; k++) if (low[k].tid == tid) {
                    DWORD z = RD365(t, T_STATE);             /* 1 to 3: it has the processor or wants it - a third of the time is all it got then, not all it needs */
                    low[k].calm = d * 10 < span * 3 && (z < 1 || z > 3) ? low[k].calm + 1 : 0;
                    if (low[k].calm >= 2 || s->wait >= 2 || ++low[k].age >= 6) {
                        if (GetThreadPriority(low[k].h) == low[k].now) SetThreadPriority(low[k].h, low[k].was);
                        CloseHandle(low[k].h); low[k] = low[--nlow];
                    }
                    break;
                }
            }
            if (!RD365(p, P_NEXT)) break;
            off += RD365(p, P_NEXT);
        }
        for (k = 0; k < nb; k++) if (b[k].pid == hogpid && b[k].wait >= 2 && b[k].base < hogbase && b[k].base > hungry) hungry = b[k].base;
        if (hungry > 0 && hogcpu * 2 > span && hogbase < 16 && nlow < 8) {
            lower365(low, &nlow, hogpid, hogtid, hogbase, hungry, "a thread that starves others takes turns");
        }
        /* a program of several processes: together */
        for (k = 0; k < nb; k++) if (b[k].wait >= 2 && b[k].prog && b[k].base >= 7 && b[k].base >= b[k].own && b[k].base < 10) {
            DWORD sum = 0; int j, lev = b[k].base, from = 16;      /* from: the lowest level of those that have a tenth */
            for (j = 0; j < nb; j++) if (b[j].prog == b[k].prog && b[j].base > lev && b[j].base < 16) { sum += b[j].ms; if (b[j].ms * 10 >= span && b[j].base < from) from = b[j].base; }
            if (sum * 5 <= span * 2) continue;
            for (j = 0; j < nb; j++) if (b[j].prog == b[k].prog && b[j].base >= from && b[j].base < 16 && (b[j].ms * 10 >= span || ((b[j].st == 1 || b[j].st == 2) && b[j].ms * 50 >= span) || b[j].wait))
                lower365(low, &nlow, b[j].pid, b[j].tid, b[j].base, lev, "threads of a program that starve one of its own take turns");
            break;
        }
        {   /* who has waited for three looks: up for a moment */
            int n = 0;
            for (k = 0; k < nb && n < LIFT365; k++) {
                HANDLE h;
                i = (DWORD)((k + turn) % nb);
                if (b[i].wait < 3 || !b[i].base || b[i].base >= UP365) continue;                /* (0: the thread that clears pages) */
                if ((h = thread365(b[i].pid, b[i].tid)) == NULL) continue;
                b[i].wait = 0; if (up365(h)) n++;
                CloseHandle(h);
            }
            turn = nb ? (turn + k) % nb : 0;
            if (n) {
                static int told; if (told < 20) { told++; rexsh_trace("starving threads get a turn", NULL, (DWORD)n, 0); }
                Sleep(60);
            }
        }
        s = a; a = b; b = s; na = nb;
    }
}
REXAPI BOOL WINAPI rex_SetThreadPriority(HANDLE t, int n)
{
    static LONG on; BOOL r = SetThreadPriority(t, n);
    if (r && n && !on && !InterlockedExchange(&on, 1)) {
        DWORD id; HANDLE h = CreateThread(NULL, 16384, watch365, NULL, 0, &id);
        if (h) CloseHandle(h);
    }
    return r;
}
