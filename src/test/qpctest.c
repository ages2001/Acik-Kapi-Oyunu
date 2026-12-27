/*
 * qpctest.c - RetroExtender probe: does the performance counter go back?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * QPCTEST output-file [raw]
 *
 * 20 seconds of calls from two threads, REXSHIM's function or ("raw") the
 * system's: how often a thread got a smaller number than before, and whether
 * the counter goes at the clock's speed.
 */
#include <windows.h>
#include <stdio.h>

static BOOL (WINAPI *q)(LARGE_INTEGER *); static LARGE_INTEGER f; static DWORD start;
static struct { long calls, back; __int64 most; } r[2];
static DWORD WINAPI run(LPVOID p)
{
    int me = (int)p; LARGE_INTEGER a, b;
    q(&a);
    while (GetTickCount() - start < 20000) { q(&b); r[me].calls++; if (b.QuadPart < a.QuadPart) { r[me].back++; if (a.QuadPart - b.QuadPart > r[me].most) r[me].most = a.QuadPart - b.QuadPart; } a = b; }
    return 0;
}
int main(int c, char **v)
{
    LARGE_INTEGER a, b; FILE *o; HMODULE m; HANDLE t; DWORD id, ms; long part; int bad;
    if (c < 2 || !(o = fopen(v[1], "w"))) return 1;
    m = c > 2 ? GetModuleHandleA("KERNEL32.DLL") : LoadLibraryA("REXSHIM.DLL");
    if (!m || (*(FARPROC *)&q = GetProcAddress(m, "QueryPerformanceCounter")) == NULL) { fprintf(o, "not there\n"); return 1; }
    QueryPerformanceFrequency(&f); start = GetTickCount(); q(&a);
    t = CreateThread(NULL, 0, run, (LPVOID)1, 0, &id); run((LPVOID)0); WaitForSingleObject(t, 5000);
    q(&b); ms = GetTickCount() - start; part = (long)((b.QuadPart - a.QuadPart) * 1000 / f.QuadPart);
    fprintf(o, "frequency %lu; thread 1: %ld calls, back %ld times, at most %ld us; thread 2: %ld, %ld, %ld us\n", f.LowPart, r[0].calls, r[0].back, (long)(r[0].most * 1000000 / f.QuadPart), r[1].calls, r[1].back, (long)(r[1].most * 1000000 / f.QuadPart));
    fprintf(o, "%lu ms by the clock, %ld ms by the counter\n", ms, part);
    bad = (r[0].back || r[1].back) + (part - (long)ms > 100 || (long)ms - part > 100);
    fprintf(o, "%d wrong\n", bad); fclose(o);
    return bad;
}
