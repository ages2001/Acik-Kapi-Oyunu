/* RetroExtender - REX64: do the clocks run forwards on every processor?  The same source as a 32-bit and an x64 program.
   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0 */
#include <windows.h>
typedef unsigned long long Q; typedef long long S;
static void say(const char *t) { DWORD w; WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), t, lstrlenA(t), &w, 0); }
static Q qpc(void) { LARGE_INTEGER l; l.QuadPart = 0; QueryPerformanceCounter(&l); return l.QuadPart; }
static Q sysf(void) { SYSTEMTIME s; FILETIME f; GetSystemTime(&s); SystemTimeToFileTime(&s, &f); return (Q)f.dwHighDateTime << 32 | f.dwLowDateTime; }
static Q tick(void) { return GetTickCount(); }
static Q tsc(void) { unsigned a, d; __asm__ __volatile__("rdtsc" : "=a"(a), "=d"(d)); return (Q)d << 32 | a; }
static DWORD WINAPI busy(void *p) { DWORD t = GetTickCount(); (void)p; while (GetTickCount() - t < 9000) { volatile int k; for (k = 0; k < 1000; k++) ; } return 0; }
void start(void)
{
    static Q (*const f[4])(void) = { qpc, sysf, tick, tsc }; static const char *const nm[4] = { "QueryPerformanceCounter", "GetSystemTime", "GetTickCount", "RDTSC" }; int i, k; char s[300]; DWORD id, t0; LARGE_INTEGER fr; HANDLE h;
    fr.QuadPart = 0; QueryPerformanceFrequency(&fr); wsprintfA(s, "%d-bit: frequency %lu\r\n", (int)sizeof(void*) * 8, fr.LowPart); say(s);
    h = CreateThread(0, 0, busy, 0, 0, &id);
    for (i = 0; i < 4; i++) {
        Q a = f[i](), b, first = a; S worst = 0, jump = 0; int back = 0; t0 = GetTickCount(); k = 0;
        while (GetTickCount() - t0 < 2500) { b = f[i](); if ((S)(b - a) < 0) { back++; if ((S)(b - a) < worst) worst = (S)(b - a); } else if ((S)(b - a) > jump) jump = (S)(b - a); a = b; if (++k % 200 == 0) Sleep(0); }
        wsprintfA(s, "  %-24s %d times backwards, by at most %lx%08lx, longest step %lx%08lx, whole %lu\r\n", nm[i], back, (DWORD)(-worst >> 32), (DWORD)-worst, (DWORD)(jump >> 32), (DWORD)jump, (DWORD)(a - first)); say(s);
    }
    WaitForSingleObject(h, INFINITE); ExitProcess(0);
}
