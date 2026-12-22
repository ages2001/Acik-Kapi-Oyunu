/*
 * shimapi170.c - RetroExtender shim, batch 170: what components of Windows 7
 *                ask of the system
 * by ages2001
 *
 * The script engines of Internet Explorer 9 - 11, the common libraries of
 * Windows 7 and collectors of memory in general:
 *
 *   VirtualAlloc with MEM_WRITE_WATCH   (Windows XP) "tell me later which
 *            pages were written".  A system that does not know the flag
 *            refuses the whole call; it gets it without the flag.
 *   GetWriteWatch, ResetWriteWatch      without the system's help every page
 *            may have been written, and that is the answer: all of them.  The
 *            callers look at each reported page again, so a page too many
 *            costs time and one too few would lose objects.
 *   GetFileVersionInfo(Size)Ex          the flags choose between a file and
 *            its language file; older systems have one file only
 *   RegDeleteKeyExA, EncodeSystemPointer, DecodeSystemPointer
 *   GetTimeZoneInformationForYear       the zone's present rules: older
 *            systems keep no others
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

#ifndef REXAPI
#define REXAPI
#endif
#define WATCH170   0x00200000UL                             /* MEM_WRITE_WATCH */
#define TOPDOWN170 0x00100000UL                             /* MEM_TOP_DOWN */
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

static FARPROC k170(const char *n) { return GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), n); }

REXAPI LPVOID WINAPI rex_VirtualAlloc(LPVOID a, SIZE_T n, DWORD type, DWORD prot)
{
    LPVOID p = VirtualAlloc(a, n, type, prot); DWORD e;
    if (p || !(type & (WATCH170 | TOPDOWN170)) || ((e = GetLastError()) != ERROR_INVALID_PARAMETER && e != ERROR_NOT_SUPPORTED)) return p;
    return VirtualAlloc(a, n, type & ~(WATCH170 | TOPDOWN170), prot);
}
REXAPI UINT WINAPI rex_GetWriteWatch(DWORD fl, PVOID base, SIZE_T size, PVOID *addr, ULONG_PTR *cnt, DWORD *gran)
{
    typedef UINT (WINAPI *P)(DWORD, PVOID, SIZE_T, PVOID *, ULONG_PTR *, DWORD *); static P f; static int seen; static DWORD page; ULONG_PTR k = 0, p, end;
    if (!seen) { SYSTEM_INFO si; GetSystemInfo(&si); page = si.dwPageSize; f = (P)k170("GetWriteWatch"); seen = 1; }
    if (f) return f(fl, base, size, addr, cnt, gran);
    if (!base || !size || !addr || !cnt || !gran || (fl & ~1UL)) { SetLastError(ERROR_INVALID_PARAMETER); return ERROR_INVALID_PARAMETER; }
    p = (ULONG_PTR)base & ~(ULONG_PTR)(page - 1); end = (ULONG_PTR)base + size;
    for (; p < end && k < *cnt; p += page) addr[k++] = (PVOID)p;
    *cnt = k; *gran = page;
    return 0;
}
REXAPI UINT WINAPI rex_ResetWriteWatch(LPVOID base, SIZE_T size)
{
    typedef UINT (WINAPI *P)(LPVOID, SIZE_T); static P f; static int seen;
    if (!seen) { f = (P)k170("ResetWriteWatch"); seen = 1; }
    if (f) return f(base, size);
    if (!base || !size) { SetLastError(ERROR_INVALID_PARAMETER); return ERROR_INVALID_PARAMETER; }
    return 0;                                               /* (the next question is answered with "all" again) */
}
/* installed over the system's VirtualAlloc before Windows XP (rexhost.h, shimapi17.c) */
int rexsh_watch_override(const char *n)
{
    static int old = -1;
    if (rexl_ncmp(n, "VirtualAlloc")) return 0;
    if (old < 0) old = k170("GetWriteWatch") == NULL;
    return old;
}

/* ---- version resources ---- */
BOOL WINAPI rex_GetFileVersionInfoW(LPCWSTR f, DWORD h, DWORD n, LPVOID b);
DWORD WINAPI rex_GetFileVersionInfoSizeW(LPCWSTR f, LPDWORD h);
BOOL WINAPI rex_GetFileVersionInfoA(LPCSTR f, DWORD h, DWORD n, LPVOID b);
DWORD WINAPI rex_GetFileVersionInfoSizeA(LPCSTR f, LPDWORD h);
REXAPI BOOL WINAPI rex_GetFileVersionInfoExW(DWORD fl, LPCWSTR f, DWORD h, DWORD n, LPVOID b) { (void)fl; return rex_GetFileVersionInfoW(f, h, n, b); }
REXAPI BOOL WINAPI rex_GetFileVersionInfoExA(DWORD fl, LPCSTR f, DWORD h, DWORD n, LPVOID b) { (void)fl; return rex_GetFileVersionInfoA(f, h, n, b); }
REXAPI DWORD WINAPI rex_GetFileVersionInfoSizeExW(DWORD fl, LPCWSTR f, LPDWORD h) { (void)fl; return rex_GetFileVersionInfoSizeW(f, h); }
REXAPI DWORD WINAPI rex_GetFileVersionInfoSizeExA(DWORD fl, LPCSTR f, LPDWORD h) { (void)fl; return rex_GetFileVersionInfoSizeA(f, h); }

/* ---- registry: one view of it on a 32-bit system ---- */
REXAPI LONG WINAPI rex_RegDeleteKeyExA(HKEY k, LPCSTR sub, REGSAM sam, DWORD res)
{
    typedef LONG (WINAPI *P)(HKEY, LPCSTR, REGSAM, DWORD); static P f; static int seen;
    if (!seen) { HMODULE m = GetModuleHandleA("ADVAPI32.DLL"); f = m ? (P)GetProcAddress(m, "RegDeleteKeyExA") : NULL; seen = 1; }
    if (f) return f(k, sub, sam, res);
    return res ? ERROR_INVALID_PARAMETER : RegDeleteKeyA(k, sub);
}

/* ---- pointers kept in memory several processes share: the same rule for all ---- */
#define COOKIE170 ((ULONG_PTR)0x6B8FD2A3UL)
REXAPI PVOID WINAPI rex_EncodeSystemPointer(PVOID p) { ULONG_PTR v = (ULONG_PTR)p ^ COOKIE170; return (PVOID)((v >> 7) | (v << (sizeof v * 8 - 7))); }
REXAPI PVOID WINAPI rex_DecodeSystemPointer(PVOID p) { ULONG_PTR v = (ULONG_PTR)p; return (PVOID)(((v << 7) | (v >> (sizeof v * 8 - 7))) ^ COOKIE170); }

/* ---- the time zone in a given year ---- */
REXAPI BOOL WINAPI rex_GetTimeZoneInformationForYear(USHORT year, PVOID dyn, LPTIME_ZONE_INFORMATION tz)
{
    typedef BOOL (WINAPI *P)(USHORT, PVOID, LPTIME_ZONE_INFORMATION); static P f; static int seen; DWORD r;
    if (!seen) { f = (P)k170("GetTimeZoneInformationForYear"); seen = 1; }
    if (f) return f(year, dyn, tz);
    if (!tz) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (dyn) { memcpy(tz, dyn, sizeof *tz); return TRUE; }   /* (a DYNAMIC_TIME_ZONE_INFORMATION begins as the older one) */
    r = GetTimeZoneInformation(tz);
    return r != 0xFFFFFFFFUL;
}
