/*
 * shimlook.c - RetroExtender shim: the system's functions are looked up once
 * by ages2001
 *
 * Most functions of REXSHIM ask first whether the system has them:
 * GetModuleHandle and GetProcAddress.  Both take the loader's lock (on Windows
 * NT 3.1 a kernel object, NtWaitForProcessMutant), and a program may call from
 * a place where that must not happen.  Measured on NT 3.1 with Chrome 159: the
 * main thread held the lock of its memory allocator and gave pages back
 * (DiscardVirtualMemory, looked up here at every call); another thread was
 * ending, inside LdrShutdownThread with the loader's lock, and freed memory.
 * Each waited for the other for ever.
 *
 * So the lookups of REXSHIM's own code come here (rex.h turns GetProcAddress
 * and GetModuleHandleA into these, for the sources of src/shim only).  For the
 * DLLs that stay as long as REXSHIM - it is bound to them - an answer is kept,
 * "none" as well, and the functions allocators and locks call are asked for
 * when REXSHIM is loaded.  Every other DLL may go and come back: asked each
 * time, as before.
 */
#include <windows.h>
#include "rex.h"
#include "rexlegacy.h"
#undef GetProcAddress
#undef GetModuleHandleA

static struct { const char *n; int len; HMODULE h; } g_stay[] = { { "KERNEL32.DLL", 12, 0 }, { "NTDLL.DLL", 9, 0 }, { "USER32.DLL", 10, 0 }, { "GDI32.DLL", 9, 0 }, { "ADVAPI32.DLL", 12, 0 } };
#define STAY (int)(sizeof g_stay / sizeof g_stay[0])
#define LOOKN 4096                                       /* (REXSHIM knows some 900 names) */
static struct { volatile LONG st; DWORD h1, h2; HMODULE m; FARPROC f; } g_look[LOOKN];     /* st: 0 free, 1 being written, 2 valid */

static int same_dll(const char *a, const char *b, int n)  /* b: in capitals, with ".DLL"; a may be without */
{
    int i;
    for (i = 0; i < n && a[i]; i++) if ((a[i] >= 'a' && a[i] <= 'z' ? a[i] - 32 : a[i]) != b[i]) return 0;
    return i == n ? !a[n] : i == n - 4;
}
HMODULE rexsh_gmh(const char *n)
{
    int i;
    if (n) for (i = 0; i < STAY; i++) if (g_stay[i].h && same_dll(n, g_stay[i].n, g_stay[i].len)) return g_stay[i].h;
    return GetModuleHandleA(n);
}
FARPROC rexsh_gpa(HMODULE m, const char *fn)
{
    DWORD h1 = 2166136261UL, h2 = 5381, i, k, at; const unsigned char *p; FARPROC f; int s;
    if ((ULONG_PTR)fn < 0x10000) return GetProcAddress(m, fn);                              /* by number */
    for (s = 0; s < STAY && g_stay[s].h != m; s++) ;
    if (s == STAY || !m) return GetProcAddress(m, fn);
    for (p = (const unsigned char *)fn; *p; p++) { h1 = (h1 ^ *p) * 16777619UL; h2 = h2 * 33 + *p; }
    at = h1 + (DWORD)s * 97;
    for (i = 0; i < 64; i++) {
        k = (at + i) & (LOOKN - 1);
        if (g_look[k].st == 2) {
            if (g_look[k].h1 != h1 || g_look[k].h2 != h2 || g_look[k].m != m) continue;
            if (!g_look[k].f) SetLastError(ERROR_PROC_NOT_FOUND);
            return g_look[k].f;
        }
        if (g_look[k].st == 0) break;
    }
    f = GetProcAddress(m, fn);
    for (; i < 64; i++) {
        k = (at + i) & (LOOKN - 1);
        if (g_look[k].st == 0 && rexl_cas((long volatile *)&g_look[k].st, 1, 0) == 0) { g_look[k].h1 = h1; g_look[k].h2 = h2; g_look[k].m = m; g_look[k].f = f; g_look[k].st = 2; break; }
    }
    if (!f) SetLastError(ERROR_PROC_NOT_FOUND);
    return f;
}
/* DllMain, before anything else: the loader's lock is this thread's here */
void rexsh_look_init(void)
{
    static const char *const now[] = {
        "DiscardVirtualMemory", "OfferVirtualMemory", "ReclaimVirtualMemory", "PrefetchVirtualMemory", "VirtualAlloc2", "MapViewOfFile3", "UnmapViewOfFile2",
        "GetTickCount64", "QueryUnbiasedInterruptTime", "GetSystemTimePreciseAsFileTime", "GetSystemTimeAsFileTime", "FlsAlloc", "FlsFree", "FlsGetValue", "FlsSetValue",
        "TryEnterCriticalSection", "InitializeCriticalSectionEx", "InitializeCriticalSectionAndSpinCount", "SetCriticalSectionSpinCount", "SwitchToThread", "GetCurrentProcessorNumber",
        "HeapSetInformation", "HeapQueryInformation", "GetProcessMitigationPolicy", "IsProcessorFeaturePresent", "QueryThreadCycleTime", "GetThreadId", "GetProcessId", NULL };
    int i; DWORD e = GetLastError();
    for (i = 0; i < STAY; i++) g_stay[i].h = GetModuleHandleA(g_stay[i].n);
    for (i = 0; now[i]; i++) rexsh_gpa(g_stay[0].h, now[i]);
    SetLastError(e);
}
