/* RetroExtender - REX64: how long does a thread wait for another?  The same source as a 32-bit and an x64 program.
   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
   Two threads hand each other an event (auto reset) N times, then a critical section; the worst waits are told. */
#include <windows.h>
static HANDLE a, b; static volatile LONG n; static int N = 3000; static CRITICAL_SECTION cs; static volatile int count;
static void say(const char *t) { DWORD w; WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), t, lstrlenA(t), &w, 0); }
static DWORD WINAPI other(void *p) { int i; (void)p; for (i = 0; i < N; i++) { WaitForSingleObject(a, INFINITE); n++; SetEvent(b); } return 0; }
static DWORD WINAPI locker(void *p) { int i; volatile int k; (void)p; for (i = 0; i < 20000; i++) { EnterCriticalSection(&cs); count++; for (k = 0; k < 20; k++) ; LeaveCriticalSection(&cs); } return 0; }
void start(void)
{
    DWORD id, t0, t, w, worst = 0, late = 0; HANDLE h[2]; int i; char s[200];
    a = CreateEventA(0, 0, 0, 0); b = CreateEventA(0, 0, 0, 0); InitializeCriticalSection(&cs);
    h[0] = CreateThread(0, 0, other, 0, 0, &id); t0 = GetTickCount();
    for (i = 0; i < N; i++) { t = GetTickCount(); SetEvent(a); WaitForSingleObject(b, INFINITE); w = GetTickCount() - t; if (w > worst) worst = w; if (w > 100) late++; }
    wsprintfA(s, "%d-bit: %d events there and back: %lu ms, longest %lu ms, %lu over 100 ms\r\n", (int)sizeof(void*) * 8, N, GetTickCount() - t0, worst, late); say(s);
    t0 = GetTickCount(); h[0] = CreateThread(0, 0, locker, 0, 0, &id); h[1] = CreateThread(0, 0, locker, 0, 0, &id); WaitForMultipleObjects(2, h, TRUE, INFINITE);
    wsprintfA(s, "%d-bit: 2 threads, 20000 times each a critical section: %lu ms, %d counted\r\n", (int)sizeof(void*) * 8, GetTickCount() - t0, count); say(s);
    ExitProcess(0);
}
