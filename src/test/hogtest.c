/* hogtest.c - RetroExtender (REX) by ages2001, GPL-2.0
 * A thread of higher priority spins without a pause until a normal one has
 * finished a little work.  Later systems let the second one through, NT 3.1
 * never does (this test gives up after 60 s).  Run it through REXLDR.
 * "hogtest 2": two more threads are busy all the time, so that the spinning
 * one gets less than a third - and has to stay down all the same. */
#include <windows.h>
#include <stdio.h>
static volatile LONG done, steps;
static DWORD WINAPI work(LPVOID x) { int i; volatile double d = 1; (void)x; for (i = 0; i < 400; i++) { int k; for (k = 0; k < 200000; k++) d = d * 1.0000001 + 1; steps++; } done = 1; return 0; }
static DWORD WINAPI busy(LPVOID x) { volatile double d = 1; (void)x; while (!done) d = d * 1.0000001 + 1; return 0; }
int main(int argc, char **argv)
{
    int more = argc > 1 ? argv[1][0] - '0' : 0;
    DWORD id, t0; HANDLE h = CreateThread(NULL, 0, work, NULL, CREATE_SUSPENDED, &id); BOOL ok = SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    t0 = GetTickCount(); ResumeThread(h); while (more-- > 0) CreateThread(NULL, 0, busy, NULL, 0, &id);
    while (!done && GetTickCount() - t0 < 60000) ;
    t0 = GetTickCount() - t0;
    printf("priority set %d; the other thread %s after %lu ms, %ld of 400 steps\n", ok, done ? "finished" : "NEVER GOT THROUGH", t0, steps); fflush(stdout);
    Sleep(2500); printf("own priority afterwards %d (1 is right)\n", GetThreadPriority(GetCurrentThread()));
    return 0;
}
