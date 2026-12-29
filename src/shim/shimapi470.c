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
 * So: a thread of the program in front that spends more than three quarters of a second in WM_TIMER and WM_PAINT goes one
 * step down (THREAD_PRIORITY_BELOW_NORMAL) and takes turns with the others (probe tickhog: one step is enough).  When there is less to do, or another program is in
 * front, it has its own priority again.  It never waits: alone it is as fast as before.  One thread of a program at a time;
 * a thread with a priority that the program chose is left alone.  (shimapi365.c looks after threads inside one program.)
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

static volatile LONG g_tid;                                  /* the thread that is looked at */
static DWORD g_from, g_busy; static int g_in, g_low;
static int in_front470(void) { DWORD p = 0; HWND h = GetForegroundWindow(); if (h) GetWindowThreadProcessId(h, &p); return p == GetCurrentProcessId(); }
static void back470(void) { HANDLE me = GetCurrentThread(); if (GetThreadPriority(me) == THREAD_PRIORITY_BELOW_NORMAL) SetThreadPriority(me, THREAD_PRIORITY_NORMAL); g_low = 0; }
/* before a message is dispatched; 1: rexsh_turn_out has to follow */
int rexsh_turn_in(UINT msg, DWORD *t)
{
    static int nt3 = -1; DWORD me, now; LONG was;
    if (g_low && !g_in && (DWORD)g_tid == GetCurrentThreadId() && GetTickCount() - g_from >= 2000) back470();     /* (the timer is gone) */
    if (msg != WM_TIMER && msg != WM_PAINT) return 0;
    if (nt3 < 0) { DWORD v = GetVersion(); nt3 = !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3; }
    if (!nt3) return 0;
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
    hog = g_busy >= span / 4 * 3 && in_front470();
    if (hog && !g_low) { if (GetThreadPriority(me) == THREAD_PRIORITY_NORMAL && SetThreadPriority(me, THREAD_PRIORITY_BELOW_NORMAL)) { static int told; g_low = 1; if (told < 10) { told++; rexsh_trace("a window busy with its timer takes turns with the others", NULL, g_busy, span); } } }
    else if (!hog && g_low) back470();
    g_from = now; g_busy = 0;
}
