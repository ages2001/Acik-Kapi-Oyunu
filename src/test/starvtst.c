/* starvtst.c - RetroExtender (REX) by the Retro Driver Consortium, GPL-2.0
 * A thread that never gives the processor away and threads below it: every one gets a turn, and nobody keeps more than it was
 * given (batch 365).  Through REXLDR; without it the lower ones stand still on NT 3.x. */
#include <windows.h>
#include <stdio.h>
#define N 6
static volatile DWORD n[N]; static volatile LONG stop, done;
static DWORD WINAPI low(LPVOID x) { while (!stop) n[(int)x]++; return 0; }
static DWORD WINAPI hog(LPVOID x) { DWORD t = GetTickCount(); (void)x; while (GetTickCount() - t < 15000) ; done = 1; return 0; }
int main(void)
{
    HANDLE t[N], h; DWORD id; int i, bad = 0;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    for (i = 0; i < N; i++) { t[i] = CreateThread(NULL, 0, low, (LPVOID)i, CREATE_SUSPENDED, &id); SetThreadPriority(t[i], i & 1 ? THREAD_PRIORITY_LOWEST : THREAD_PRIORITY_BELOW_NORMAL); }
    h = CreateThread(NULL, 0, hog, NULL, CREATE_SUSPENDED, &id); SetThreadPriority(h, THREAD_PRIORITY_HIGHEST); ResumeThread(h); for (i = 0; i < N; i++) ResumeThread(t[i]);
    Sleep(12000); for (i = 0; i < N; i++) { int w = GetThreadPriority(t[i]), ok = n[i] != 0 && w == (i & 1 ? -2 : -1); if (!ok) bad++; printf("  thread %d: %10lu steps, priority %d  %s\n", i, n[i], w, ok ? "right" : "WRONG"); }
    WaitForSingleObject(h, 30000); if (!done) { bad++; printf("  the first thread did not end\n"); } stop = 1; printf("%d wrong\n", bad); fflush(stdout); return bad;
}
