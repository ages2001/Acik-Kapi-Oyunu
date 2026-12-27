/*
 * shimapi380.c - RetroExtender shim, batch 380: what Task Manager of Windows
 *                2000 / XP asks NTDLL for, on the systems based on DOS
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   RtlLargeIntegerToChar        a 64-bit number as text
 *   RtlTimeToElapsedTimeFields   a length of time in days, hours, minutes ...
 *   NtShutdownSystem             the system goes down: ExitWindowsEx without asking the programs
 *
 * Every Windows NT has them itself.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#ifndef REXAPI
#define REXAPI
#endif

/* n / d (d below 65536), the remainder in *r */
static void div380(DWORD *hi, DWORD *lo, DWORD d, DWORD *r)
{
    DWORD p[4], k = 0; int i;
    p[0] = *hi >> 16; p[1] = *hi & 0xFFFF; p[2] = *lo >> 16; p[3] = *lo & 0xFFFF;
    for (i = 0; i < 4; i++) { k = (k << 16) | p[i]; p[i] = k / d; k %= d; }
    *hi = (p[0] << 16) | p[1]; *lo = (p[2] << 16) | p[3]; *r = k;
}
REXAPI LONG WINAPI rex_RtlLargeIntegerToChar(const LARGE_INTEGER *v, ULONG base, LONG len, char *out)
{
    char t[66]; int i = 65, n; DWORD hi, lo, r;
    if (!base) base = 10;
    if (base != 2 && base != 8 && base != 10 && base != 16) return (LONG)0xC000000DUL;            /* STATUS_INVALID_PARAMETER */
    if (!v || !out) return (LONG)0xC0000005UL;
    hi = ((const DWORD *)v)[1]; lo = ((const DWORD *)v)[0]; t[65] = 0;
    do { div380(&hi, &lo, base, &r); t[--i] = "0123456789ABCDEF"[r]; } while (hi | lo);
    n = 65 - i;
    if (len < 0) { len = -len; memset(out, '0', (size_t)len); if (n > len) return (LONG)0x80000005UL; memcpy(out + len - n, t + i, (size_t)n); return 0; }      /* filled up from the left */
    if (n > len) return (LONG)0x80000005UL;                                                        /* STATUS_BUFFER_OVERFLOW */
    memcpy(out, t + i, (size_t)n); if (n < len) out[n] = 0;
    return 0;
}
REXAPI void WINAPI rex_RtlTimeToElapsedTimeFields(const LARGE_INTEGER *t, SHORT *f)               /* TIME_FIELDS: year, month, day, hour, minute, second, ms, weekday */
{
    DWORD hi = ((const DWORD *)t)[1], lo = ((const DWORD *)t)[0], r;
    div380(&hi, &lo, 10000, &r);                                                                   /* milliseconds */
    div380(&hi, &lo, 1000, &r); f[6] = (SHORT)r;
    div380(&hi, &lo, 60, &r); f[5] = (SHORT)r;
    div380(&hi, &lo, 60, &r); f[4] = (SHORT)r;
    div380(&hi, &lo, 24, &r); f[3] = (SHORT)r;
    f[0] = f[1] = 0; f[2] = (SHORT)lo; f[7] = 0;
}
REXAPI LONG WINAPI rex_NtShutdownSystem(ULONG what)                                               /* 0 halt, 1 start again, 2 switch off */
{
    if (what > 2) return (LONG)0xC000000DUL;
    return ExitWindowsEx(EWX_FORCE | (what == 1 ? EWX_REBOOT : what == 2 ? 8 /* EWX_POWEROFF */ : EWX_SHUTDOWN), 0) ? 0 : (LONG)0xC0000001UL;
}
