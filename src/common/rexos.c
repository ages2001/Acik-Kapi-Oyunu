/*
 * rexos.c - host OS / tier / shell detection
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Kept C89 and dependency-free so it builds for Windows NT 3.1 (Open Watcom)
 * all the way up to Windows XP x64 (mingw-w64).  Anything newer than NT 3.1 is
 * probed through GetProcAddress so the binary still loads on NT 3.1 itself,
 * where those entry points are absent.
 */
#include <windows.h>
#include "rex.h"
#include "rexlegacy.h"

#ifndef VER_PLATFORM_WIN32s
#define VER_PLATFORM_WIN32s            0
#endif
#ifndef VER_PLATFORM_WIN32_WINDOWS
#define VER_PLATFORM_WIN32_WINDOWS     1
#endif
#ifndef VER_PLATFORM_WIN32_NT
#define VER_PLATFORM_WIN32_NT          2
#endif

#ifndef PROCESSOR_ARCHITECTURE_AMD64
#define PROCESSOR_ARCHITECTURE_AMD64   9
#endif

typedef void (WINAPI *PFN_GETNATIVESYSINFO)(LPSYSTEM_INFO);

/* Return non-zero if the host is a 64-bit Windows, regardless of whether this
 * particular REX binary is 32- or 64-bit.  Uses GetNativeSystemInfo when the
 * host provides it (XP+), and falls back to "no" on older systems. */
static int rex_is_host_x64(void)
{
    HMODULE k32;
    PFN_GETNATIVESYSINFO pfn;
    SYSTEM_INFO si;

    k32 = GetModuleHandleA("kernel32.dll");
    if (k32 == NULL)
        return 0;

    pfn = (PFN_GETNATIVESYSINFO)GetProcAddress(k32, "GetNativeSystemInfo");
    if (pfn == NULL)
        return 0;                       /* pre-XP: never x64 for our tiers   */

    memset(&si, 0, sizeof(si));
    pfn(&si);
    return si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64;
}

rex_tier_t rex_detect_tier(void)
{
    DWORD dw;
    unsigned major, minor;
    int    isnt;
    OSVERSIONINFOA ovi;
    DWORD  platform = 0xFFFFFFFFUL;

    dw    = GetVersion();
    major = (unsigned)(LOBYTE(LOWORD(dw)));
    minor = (unsigned)(HIBYTE(LOWORD(dw)));
    isnt  = (dw & 0x80000000UL) == 0;   /* high bit clear => Windows NT       */

    /* Refine the platform id when GetVersionEx is available (it is absent on
     * the very oldest systems, in which case the GetVersion() result stands). */
    memset(&ovi, 0, sizeof(ovi));
    ovi.dwOSVersionInfoSize = sizeof(ovi);
    if (rexl_get_version_ex(&ovi)) {
        platform = ovi.dwPlatformId;
        major    = (unsigned)ovi.dwMajorVersion;
        minor    = (unsigned)ovi.dwMinorVersion;
        isnt     = (platform == VER_PLATFORM_WIN32_NT);
    }

    if (!isnt) {
        /* Win32s reports the underlying Win16 version (3.1x); real 9x is 4.x. */
        if (platform == VER_PLATFORM_WIN32s || major < 4)
            return REX_TIER_WIN32S;
        return REX_TIER_WIN9X;          /* 95 / 98 / ME                       */
    }

    /* Windows NT family. */
    if (major == 3) {
        if (minor <= 10)
            return REX_TIER_NT31;
        return REX_TIER_NT35;           /* 3.50 and 3.51                      */
    }
    if (major == 4)
        return REX_TIER_NT4;
    if (major == 5) {
        if (minor == 0)
            return REX_TIER_NT5;        /* Windows 2000                       */
        if (minor == 1)
            return REX_TIER_NT51;       /* Windows XP (x86)                   */
        /* 5.2 : Server 2003 or XP x64 */
        return rex_is_host_x64() ? REX_TIER_NT52_X64 : REX_TIER_NT51;
    }
    /* Vista or newer is out of scope but must not crash tools run there. */
    return rex_is_host_x64() ? REX_TIER_NT52_X64 : REX_TIER_NT51;
}

rex_shell_t rex_detect_shell(rex_tier_t tier)
{
    switch (tier) {
    case REX_TIER_WIN32S:
    case REX_TIER_NT31:
    case REX_TIER_NT35:
        return REX_SHELL_PROGMAN;
    default:
        return REX_SHELL_EXPLORER;
    }
}

const char *rex_tier_name(rex_tier_t tier)
{
    switch (tier) {
    case REX_TIER_WIN32S:   return "Win32s (Windows 3.1x)";
    case REX_TIER_NT31:     return "Windows NT 3.1";
    case REX_TIER_NT35:     return "Windows NT 3.5/3.51";
    case REX_TIER_WIN9X:    return "Windows 95/98/ME";
    case REX_TIER_NT4:      return "Windows NT 4.0";
    case REX_TIER_NT5:      return "Windows 2000";
    case REX_TIER_NT51:     return "Windows XP / 2003";
    case REX_TIER_NT52_X64: return "Windows XP x64 / 2003 x64";
    default:                return "Unknown";
    }
}
