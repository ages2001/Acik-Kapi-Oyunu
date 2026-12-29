/*
 * shimapi470.c - REXSHIM batch 470: a window that is busy with its own timer leaves the processor to others on Windows NT 3.x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * NT 3.x gives the program in front a priority two higher than the ones behind it, and the processor to the highest that can run.
 * A window that draws itself anew at each tick of a timer, and needs longer for it than the timer's interval, can always run:
 * nobody else gets on.  Later systems draw the same in a millisecond.  Measured on NT 3.51 with Google Chrome's set-up: the
 * updater's window with its moving bar had 95 of 100 parts of the time, the installer it waits for 5, and after 15 minutes
 * the updater gave that up ("Installer timed out").  With another window in front the installer had 80.
 *
 * So: a thread of the program in front that spends more than two fifths of a second in WM_TIMER and WM_PAINT goes one
 * step down (THREAD_PRIORITY_BELOW_NORMAL) and takes turns with the others, and a second one when that does not help.  When there is less to do, or another program is in
 * front, it has its own priority again.  It never waits: alone it is as fast as before.  One thread of a program at a time;
 * a thread with a priority that the program chose is left alone.  (Three quarters at first: on NT 3.1 the same window had 46 of 100, what Windows
 * draws for it 15 more, and the unpacker 15.)  (shimapi365.c looks after threads inside one program.)
 *
 * The same for a thread that puts large pictures on the screen all the time (BitBlt), in front or not: on a display of few colours
 * Windows needs a tenth of a second for a window, and Chrome 159 shows its whole window again for each step of its waiting wheel; its
 * threads for the network came too late for the server.  Four tenths of a second in a second: one step down, until it is less than two.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

static volatile LONG g_tid;                                  /* the thread that is looked at */
static DWORD g_from, g_busy; static int g_in, g_low;
static int in_front470(void) { DWORD p = 0; HWND h = GetForegroundWindow(); if (h) GetWindowThreadProcessId(h, &p); return p == GetCurrentProcessId(); }
/* what NT 3.x has added to this process for being in front: 2, or nothing (on NT 3.1 not every program in front has it: measured with tickhog,
 * where a step down without it left the window 12 of 82 ticks).  Only that is taken back, never more */
static int boost470(void)
{
    typedef LONG (WINAPI *Q)(HANDLE, int, void *, ULONG, ULONG *); static Q q; LONG b[6]; ULONG n; int k;
    if (!q) q = (Q)rexl_proc("NTDLL.DLL", "NtQueryInformationProcess");
    if (!q || q(GetCurrentProcess(), 0 /* ProcessBasicInformation */, b, sizeof b, &n) < 0) return 0;
    k = (int)b[3] - 7; return k <= 0 || b[3] > 9 ? 0 : k;
}
static void back470(void) { HANDLE me = GetCurrentThread(); if (GetThreadPriority(me) == (g_low == 2 ? THREAD_PRIORITY_LOWEST : THREAD_PRIORITY_BELOW_NORMAL)) SetThreadPriority(me, THREAD_PRIORITY_NORMAL); g_low = 0; }
/* ---- every window of a thread is painted some time ----
 * WM_PAINT comes for the first window in the order of the tree that has something to be painted.  One that is to be painted again before
 * it is ready (a bar with a timer of 30 ms that needs 60) is always the first, and those behind it never get their turn: of "Installing..."
 * in the window of Google's updater only the row that had been there before was seen, for minutes, and of the picture after it, too
 * (NT 3.1; probe staleclip /S).  After eight WM_PAINT of a thread and half a second, all its windows that wait are painted once. */
typedef struct { HWND skip; int n; } SW470;
static void sweep470(HWND h, SW470 *s, int depth)
{
    HWND c; RECT r;
    if (s->n >= 32 || !IsWindowVisible(h) || IsIconic(h) || GetWindowThreadProcessId(h, NULL) != GetCurrentThreadId()) return;
    if (h != s->skip && GetUpdateRect(h, &r, FALSE)) { s->n++; UpdateWindow(h); if (!IsWindow(h)) return; }
    if (depth < 12) for (c = GetWindow(h, GW_CHILD); c && IsWindow(c); c = GetWindow(c, GW_HWNDNEXT)) sweep470(c, s, depth + 1);
}
static BOOL CALLBACK root470(HWND h, LPARAM l) { sweep470(h, (SW470 *)l, 0); return ((SW470 *)l)->n < 32; }
static void paints470(HWND h)
{
    static struct { DWORD tid, at; int n, busy; } g[8]; DWORD me = GetCurrentThreadId(), now = GetTickCount(); int i, k = 0; SW470 s;
    for (i = 0; i < 8 && g[i].tid != me; i++) if (now - g[i].at > now - g[k].at) k = i;         /* (else the one that was quiet the longest) */
    if (i == 8) { i = k; if (g[i].busy) return; g[i].tid = me; g[i].at = now; g[i].n = 0; }
    if (g[i].busy || ++g[i].n < 8 || now - g[i].at < 500) return;
    g[i].busy = 1; s.skip = h; s.n = 0; EnumThreadWindows(me, root470, (LPARAM)&s); g[i].busy = 0; g[i].n = 0; g[i].at = GetTickCount();
    if (s.n) { static int told; if (told < 10) { told++; rexsh_trace("windows that were not reached are painted", NULL, (DWORD)s.n, (DWORD)(ULONG_PTR)h); } }
}
/* before a message is dispatched; 1: rexsh_turn_out has to follow */
int rexsh_turn_in(const MSG *m, DWORD *t)
{
    UINT msg = m->message;
    static int nt3 = -1; DWORD me, now; LONG was;
    if (g_low && !g_in && (DWORD)g_tid == GetCurrentThreadId() && GetTickCount() - g_from >= 2000) back470();     /* (the timer is gone) */
    if (msg != WM_TIMER && msg != WM_PAINT) return 0;
    if (nt3 < 0) { DWORD v = GetVersion(); nt3 = !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3; }
    if (!nt3) return 0;
    if (msg == WM_PAINT) paints470(m->hwnd);
    me = GetCurrentThreadId(); now = GetTickCount(); was = g_tid;
    if ((DWORD)was != me) {                                  /* another one, that has had no such message for ten seconds: this one's turn */
        if (was && now - g_from < 10000) return 0;
        if (InterlockedExchange((LONG *)&g_tid, (LONG)me) != was) return 0;
        g_from = now; g_busy = 0; g_in = g_low = 0;
    } else if (g_in && now - g_from < 10000) return 0;       /* (a loop inside the window procedure: the outer one counts) */
    g_in = 1; *t = now;
    return 1;
}
void rexsh_turn_out(DWORD t)
{
    DWORD now = GetTickCount(), span; HANDLE me = GetCurrentThread(); int hog;
    if ((DWORD)g_tid != GetCurrentThreadId()) return;
    g_in = 0; g_busy += now - t; span = now - g_from;
    if (span < 1000) return;
    hog = g_busy >= span / 5 * 2 && in_front470(); if (hog && boost470() <= g_low) hog = g_low && boost470() == g_low ? 2 : 0;
    if (hog == 2) ;                                          /* (on equal terms with the others: stays so) */
    else if (hog && !g_low) { if (GetThreadPriority(me) == THREAD_PRIORITY_NORMAL && SetThreadPriority(me, THREAD_PRIORITY_BELOW_NORMAL)) { static int told; g_low = 1; if (told < 10) { told++; rexsh_trace("a window busy with its timer takes turns with the others", NULL, g_busy, span); } } }
    /* busy still: the second step.  On equal terms the window's share is half, and what Windows does for its drawing - in a process of its
     * own, above all others - comes on top (Chrome's updater, unpacking what it has loaded, had 16 of 100 beside its bar) */
    else if (hog && g_low == 1 && GetThreadPriority(me) == THREAD_PRIORITY_BELOW_NORMAL && SetThreadPriority(me, THREAD_PRIORITY_LOWEST)) g_low = 2;
    else if (!hog && g_low) back470();
    g_from = now; g_busy = 0;
}
/* ---- who puts pictures on the screen all the time ---- */
static volatile LONG g_shows, g_watch; static DWORD g_since, g_who; static HANDLE g_shower;
static DWORD WINAPI watch470(LPVOID p)
{
    (void)p; InterlockedExchange((LONG *)&g_shows, 0);
    do Sleep(1000); while (InterlockedExchange((LONG *)&g_shows, 0) >= 200);
    if (GetThreadPriority(g_shower) == THREAD_PRIORITY_BELOW_NORMAL) SetThreadPriority(g_shower, THREAD_PRIORITY_NORMAL);
    CloseHandle(g_shower); g_shower = NULL; g_since = GetTickCount(); InterlockedExchange((LONG *)&g_watch, 0);
    return 0;
}
int rexsh_show_in(int w, int h, DWORD *t)
{
    static int nt3 = -1;
    if (nt3 < 0) { DWORD v = GetVersion(); nt3 = !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3; }
    if (!nt3 || w <= 0 || h <= 0 || w > 16384 || h > 16384 || w * h < 40000) return 0;
    *t = GetTickCount(); return 1;
}
void rexsh_show_out(DWORD t)
{
    DWORD now = GetTickCount(), me = GetCurrentThreadId(), id; HANDLE h;
    if (g_who != me) { if (g_watch) return; g_who = me; g_since = now; InterlockedExchange((LONG *)&g_shows, 0); }        /* (one thread of a program) */
    rexl_add((LONG *)&g_shows, (LONG)(now - t));
    if (g_watch || now - g_since < 1000) return;
    if (InterlockedExchange((LONG *)&g_shows, 0) >= (LONG)((now - g_since) / 10 * 4) && now - g_since < 3000 && GetThreadPriority(GetCurrentThread()) == THREAD_PRIORITY_NORMAL &&
        !InterlockedExchange((LONG *)&g_watch, 1)) {
        if (DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &g_shower, 0, FALSE, DUPLICATE_SAME_ACCESS) && (h = CreateThread(NULL, 0, watch470, NULL, 0, &id)) != NULL) {
            static int told; SetThreadPriority(h, THREAD_PRIORITY_ABOVE_NORMAL); CloseHandle(h); SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
            if (told < 5) { told++; rexsh_trace("a thread that draws all the time takes turns with the others", NULL, me, now - g_since); }
        } else { if (g_shower) { CloseHandle(g_shower); g_shower = NULL; } InterlockedExchange((LONG *)&g_watch, 0); }
    }
    g_since = now;
}
