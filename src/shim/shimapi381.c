/*
 * shimapi381.c - RetroExtender shim, batch 381: NtQuerySystemInformation on
 *                Windows 95, 98 and ME, for the numbers of the whole computer
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Task Manager of Windows 2000 / XP ends without a word when it is not told
 * the size of a page, the number of processors, how long each was idle and
 * how much memory is in use.  These systems know most of it:
 *
 *   class 0   the computer       GetSystemInfo, GlobalMemoryStatus
 *   class 2   memory             GlobalMemoryStatus; VMM\cpgCommit, cPageFaults,
 *                                cpgLockedNoncache (the kernel's locked memory)
 *   class 3   time               the clock and GetTickCount
 *   class 8   the processor      KERNEL\CPUUsage of the performance numbers
 *                                (HKEY_DYN_DATA\PerfStats, what System Monitor
 *                                shows), added up over the time between two
 *                                questions
 *   class 21  the cache          VMM\cpgDiskcache of the same
 *
 * The process list (class 5) is in shimapi29.c.  What is not known here - the
 * time a single process used, its handles, the kernel's two pools - stays 0.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

#define LEN381  ((LONG)0xC0000004UL)                              /* STATUS_INFO_LENGTH_MISMATCH */
#define DYN381  ((HKEY)(ULONG_PTR)0x80000006UL)                  /* HKEY_DYN_DATA */

/* a number of the performance data; it has to be started once */
static int stat381(const char *name, DWORD *v)
{
    HKEY k; DWORD n = 4, t; LONG r; static char on[8][40]; static int non; int i;
    for (i = 0; i < non && lstrcmpA(on[i], name); i++) ;
    if (i == non) {
        if (RegOpenKeyExA(DYN381, "PerfStats\\StartStat", 0, KEY_READ, &k)) return 0;
        r = RegQueryValueExA(k, name, NULL, &t, (LPBYTE)v, &n); RegCloseKey(k);
        if (r) return 0;
        if (non < 8 && lstrlenA(name) < 40) lstrcpyA(on[non++], name);
    }
    if (RegOpenKeyExA(DYN381, "PerfStats\\StatData", 0, KEY_READ, &k)) return 0;
    n = 4; r = RegQueryValueExA(k, name, NULL, &t, (LPBYTE)v, &n); RegCloseKey(k);
    return !r && n == 4;
}
static void add381(DWORD *q, DWORD ms) { DWORD lo = ms * 10000UL, c = q[0]; q[0] += lo; q[1] += (q[0] < c); }      /* (ms below 400000) */
static void ms381(DWORD ms, DWORD *q)                              /* ms * 10000 in 64 bits */
{
    DWORD a = (ms & 0xFFFF) * 10000UL, b = (ms >> 16) * 10000UL;
    q[0] = a + (b << 16); q[1] = (b >> 16) + (q[0] < a);
}
/* idle time, kernel time (with it), user time since the start, in 100 ns */
static void cpu381(DWORD *idle, DWORD *kern, DWORD *user)
{
    static DWORD last, id[2], bu[2]; static int run; DWORD now = GetTickCount(), use = 0, d;
    if (!run) { run = 1; stat381("KERNEL\\CPUUsage", &use); last = now; ms381(now, id); }      /* (what was before the first question counts as idle) */
    d = now - last;
    if (d) {
        if (d > 60000UL) d = 60000UL;                             /* (nobody asked for a long time) */
        if (!stat381("KERNEL\\CPUUsage", &use)) use = 0;
        if (use > 100) use = 100;
        add381(id, d - d * use / 100); add381(bu, d * use / 100); last = now;
    }
    idle[0] = kern[0] = id[0]; idle[1] = kern[1] = id[1]; user[0] = bu[0]; user[1] = bu[1];
}
/* 1: answered, the status in *st */
int rexsh_sys9x(int cls, BYTE *b, ULONG len, PULONG ret, LONG *st)
{
    DWORD o[78]; ULONG n = 0; SYSTEM_INFO si; MEMORYSTATUS ms; DWORD v, pg;
    if (!(GetVersion() & 0x80000000UL)) return 0;
    memset(o, 0, sizeof o); GetSystemInfo(&si); pg = si.dwPageSize ? si.dwPageSize : 4096; ms.dwLength = sizeof ms; GlobalMemoryStatus(&ms);
    switch (cls) {
    case 0:
        n = 44; o[1] = 549254UL /* the clock ticks every 55 ms */; o[2] = pg; o[3] = (DWORD)(ms.dwTotalPhys / pg); o[4] = 1; o[5] = o[3]; o[6] = si.dwAllocationGranularity;
        o[7] = (DWORD)(ULONG_PTR)si.lpMinimumApplicationAddress; o[8] = (DWORD)(ULONG_PTR)si.lpMaximumApplicationAddress; o[9] = (DWORD)si.dwActiveProcessorMask; o[10] = si.dwNumberOfProcessors;
        break;
    case 2: {
        DWORD k[2], u[2];
        n = 312; cpu381(o, k, u);
        o[0x2C / 4] = (DWORD)(ms.dwAvailPhys / pg); o[0x34 / 4] = (DWORD)(ms.dwTotalPageFile / pg); o[0x30 / 4] = o[0x34 / 4] - (DWORD)(ms.dwAvailPageFile / pg);
        /* (these numbers are bytes for all their names, "locked and not the cache" alone is pages) */
        if (stat381("VMM\\cpgCommit", &v) && v) { o[0x30 / 4] = v / pg; o[0x34 / 4] += (DWORD)(ms.dwTotalPhys / pg); }
        if (stat381("VMM\\cPageFaults", &v)) o[0x3C / 4] = v;
        if (stat381("VMM\\cpgLockedNoncache", &v)) o[0x74 / 4] = v;
        { static DWORD peak; if (o[0x30 / 4] > peak) peak = o[0x30 / 4]; o[0x38 / 4] = peak; }
        break; }
    case 3: {
        FILETIME f; TIME_ZONE_INFORMATION tz; DWORD up[2], z; LONG bias;
        n = 32; { SYSTEMTIME s; GetSystemTime(&s); SystemTimeToFileTime(&s, &f); } ms381(GetTickCount(), up);
        o[2] = f.dwLowDateTime; o[3] = f.dwHighDateTime; o[0] = o[2] - up[0]; o[1] = o[3] - up[1] - (o[2] < up[0]);
        z = GetTimeZoneInformation(&tz); bias = tz.Bias + (z == TIME_ZONE_ID_DAYLIGHT ? tz.DaylightBias : tz.StandardBias);
        ms381((DWORD)(bias < 0 ? -bias : bias) * 60000UL, up); if (bias < 0) { up[0] = ~up[0] + 1; up[1] = ~up[1] + !up[0]; }
        o[4] = up[0]; o[5] = up[1]; o[6] = z;
        break; }
    case 8:
        n = 48; cpu381(o, o + 2, o + 4);
        break;
    case 21:
        n = 36; if (stat381("VMM\\cpgDiskcache", &v)) { o[0] = v; o[5] = o[6] = v / pg; }
        { static DWORD top; if (o[0] > top) top = o[0]; o[1] = top; }
        break;
    default: return 0;
    }
    if (ret) *ret = n;
    if (cls == 0 || cls == 2 ? len != n && !(cls == 2 && len >= 312) : cls == 8 ? len < n : len < (cls == 21 ? 12UL : 8UL)) { *st = LEN381; return 1; }
    if (b) memcpy(b, o, len < n ? len : n);
    if (ret && len < n) *ret = len;
    *st = 0;
    return 1;
}
