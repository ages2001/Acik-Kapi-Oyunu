/*
 * shimapi197.c - RetroExtender shim: a performance counter that never goes back
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * QueryPerformanceCounter on Windows NT 3.x and 4.0
 *   The older HALs add what the timer chip has counted to the ticks seen so
 *   far, and the chip may have begun its next period before that tick is
 *   counted.  Measured on NT 3.1 (QPCTEST): of 1.68 million calls in 20
 *   seconds 558 gave a smaller number than the call before, by up to 15 ms.
 *   Programs take for granted that this cannot happen: Chrome 159's tracing
 *   ends the process ("PERFETTO_CHECK(perf_counter_now >=
 *   perf_counter_initial)", seen in a renderer), games and players compute
 *   negative times.  Here nothing smaller is given out than was before, in
 *   any thread of the process: the counter stands still until it has caught
 *   up.  A step back of more than a second is believed.
 */
#include <windows.h>
#include "rex.h"
#include "rexlegacy.h"

#define REXAPI
static volatile ULONGLONG g_last197; static ULONGLONG g_sec197; static int g_cx8197 = -1;
static CRITICAL_SECTION g_cs197; static LONG g_once197;

#ifdef _WIN64
#define CAS197(p, x, c) __sync_val_compare_and_swap((p), (ULONGLONG)(c), (ULONGLONG)(x))
static int cx8_197(void) { return 1; }
#elif defined(__WATCOMC__)
extern ULONGLONG cas197(volatile ULONGLONG *p, ULONG xlo, ULONG xhi, ULONG clo, ULONG chi);
#pragma aux cas197 = "lock cmpxchg8b [esi]" parm [esi] [ebx] [ecx] [eax] [edx] value [edx eax] modify exact [eax edx];
#define CAS197(p, x, c) cas197((p), (ULONG)(ULONGLONG)(x), (ULONG)((ULONGLONG)(x) >> 32), (ULONG)(ULONGLONG)(c), (ULONG)((ULONGLONG)(c) >> 32))
extern int cpuid_there197(void);
#pragma aux cpuid_there197 = "pushfd" "pop eax" "mov ecx, eax" "xor eax, 200000h" "push eax" "popfd" "pushfd" "pop eax" "push ecx" "popfd" "xor eax, ecx" "and eax, 200000h" value [eax] modify [ecx];
extern DWORD cpuid_edx197(void);
#pragma aux cpuid_edx197 = "push ebx" "mov eax, 1" 0x0f 0xa2 "pop ebx" value [edx] modify [eax ecx];
static int cx8_197(void) { return cpuid_there197() && (cpuid_edx197() & 0x100) != 0; }      /* CMPXCHG8B: not on a 386, not on most 486 */
#else
#define CAS197(p, x, c) __sync_val_compare_and_swap((p), (ULONGLONG)(c), (ULONGLONG)(x))
static int cx8_197(void) { return IsProcessorFeaturePresent(2 /* PF_COMPARE_EXCHANGE_DOUBLE */); }
#endif

REXAPI BOOL WINAPI rex_QueryPerformanceCounter(LARGE_INTEGER *out)
{
    LARGE_INTEGER n, f; ULONGLONG o;
    if (!QueryPerformanceCounter(&n)) return FALSE;
    if (g_cx8197 < 0) { f.QuadPart = 0; QueryPerformanceFrequency(&f); g_sec197 = (ULONGLONG)f.QuadPart; g_cx8197 = cx8_197(); }
    if (g_cx8197) for (;;) {
        o = CAS197(&g_last197, 0, 0);                                     /* (reads all 64 bits at once) */
        if ((ULONGLONG)n.QuadPart < o && o - (ULONGLONG)n.QuadPart < g_sec197) { n.QuadPart = (LONGLONG)o; break; }
        if ((ULONGLONG)n.QuadPart == o || CAS197(&g_last197, n.QuadPart, o) == o) break;
    } else {
        rexl_cs_once(&g_once197, &g_cs197); EnterCriticalSection(&g_cs197);
        o = g_last197;
        if ((ULONGLONG)n.QuadPart < o && o - (ULONGLONG)n.QuadPart < g_sec197) n.QuadPart = (LONGLONG)o; else g_last197 = (ULONGLONG)n.QuadPart;
        LeaveCriticalSection(&g_cs197);
    }
    *out = n;
    return TRUE;
}
