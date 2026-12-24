/* TGT: does timeGetTime go on?  by ages2001 */
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
int main(void)
{
    FILE *o = fopen("TGT.TXT", "w"); int i; LARGE_INTEGER q, f; TIMECAPS c; if (!o) return 1;
    timeGetDevCaps(&c, sizeof c); QueryPerformanceFrequency(&f); fprintf(o, "period %u - %u, QPF %lu\n", c.wPeriodMin, c.wPeriodMax, f.LowPart);
    for (i = 0; i < 6; i++) { if (i == 3) { timeBeginPeriod(1); fprintf(o, "timeBeginPeriod(1)\n"); } QueryPerformanceCounter(&q); fprintf(o, "timeGetTime %lu GetTickCount %lu QPC %lu:%lu\n", timeGetTime(), GetTickCount(), q.HighPart, q.LowPart); Sleep(300); }
    timeEndPeriod(1); fclose(o); return 0;
}
