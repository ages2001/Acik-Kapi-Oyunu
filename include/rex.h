/*
 * rex.h - RetroExtender public definitions
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * RetroExtender (REX) is a compatibility-extension framework that lets modern
 * applications run on legacy Windows (NT 3.1 - XP x64, and the Win9x family)
 * by supplying the Win32 APIs those applications expect but the host OS lacks,
 * together with per-application compatibility profiles, an OS-aware installer,
 * and a compatibility property sheet.
 *
 * This header is shared by every REX component and is kept strictly C89 so it
 * builds under Open Watcom (for the NT 3.x tier) as well as mingw-w64.
 */
#ifndef REX_H
#define REX_H

/* ------------------------------------------------------------------------- */
/* Version                                                                   */
/* ------------------------------------------------------------------------- */
#define REX_VER_MAJOR   1
#define REX_VER_MINOR   0
#define REX_VER_PATCH   0
#define REX_VER_STR     "1.0-prerelease2"
#define REX_VER_NUM     0x010000L   /* 0x00MMmmpp */

#define REX_NAME        "RetroExtender"
#define REX_SHORTNAME   "REX"
#define REX_AUTHOR      "Retro Driver Consortium"
#define REX_COPYRIGHT   "Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001"

/* ------------------------------------------------------------------------- */
/* Target OS tiers                                                           */
/*                                                                           */
/* A "tier" is a family of host systems that share a compatibility strategy. */
/* REX_tier values are ordered by increasing capability so that code can do  */
/* range checks (e.g. "tier >= REX_TIER_NT4").                               */
/* ------------------------------------------------------------------------- */
typedef enum {
    REX_TIER_UNKNOWN = 0,
    REX_TIER_WIN32S  = 1,   /* Win32s on Windows 3.1x (16-bit host)          */
    REX_TIER_NT31    = 2,   /* Windows NT 3.1                                */
    REX_TIER_NT35    = 3,   /* Windows NT 3.5 / 3.51                         */
    REX_TIER_WIN9X   = 4,   /* Windows 95 / 98 / ME (Program Manager absent) */
    REX_TIER_NT4     = 5,   /* Windows NT 4.0                                */
    REX_TIER_NT5     = 6,   /* Windows 2000                                  */
    REX_TIER_NT51    = 7,   /* Windows XP / Server 2003 (x86)                */
    REX_TIER_NT52_X64= 8    /* Windows XP x64 / Server 2003 x64             */
} rex_tier_t;

/* Shell personality: how the user launches and manages programs.            */
typedef enum {
    REX_SHELL_UNKNOWN = 0,
    REX_SHELL_PROGMAN = 1,  /* Program Manager (NT 3.x, Win32s)              */
    REX_SHELL_EXPLORER= 2   /* Explorer desktop (NT4, Win9x and later)       */
} rex_shell_t;

/* ------------------------------------------------------------------------- */
/* Profile (.RXP) well-known keys - see docs/PROFILE-FORMAT.md               */
/* ------------------------------------------------------------------------- */
#define REX_PROFILE_EXT     ".RXP"
#define REX_PROFILE_SECTION "RetroExtender"

/* Compatibility flags (bitmask, stored as REX_KEY_FLAGS in a profile).      */
#define REX_FLAG_SPOOFVER   0x00000001L /* force a fake GetVersion result     */
#define REX_FLAG_FORWARD    0x00000002L /* enable missing-API forwarding      */
#define REX_FLAG_SINGLECPU  0x00000004L /* hide extra CPUs (affinity=1)       */
#define REX_FLAG_NOSEH      0x00000008L /* disable SEH hardening shims        */
#define REX_FLAG_HEAPTUNE   0x00000010L /* apply low-fragmentation heap shim  */
#define REX_FLAG_DISABLEDEP 0x00000020L /* request NX/DEP opt-out on launch   */
#define REX_FLAG_WINSXS     0x00000040L /* synthesize side-by-side manifest   */
#define REX_FLAG_HIDPI      0x00000080L /* DPI-unaware marking                */

/* ------------------------------------------------------------------------- */
/* Shared helpers exported by the common library (rexcommon)                 */
/* ------------------------------------------------------------------------- */
#ifdef __cplusplus
extern "C" {
#endif

/* Detect the host tier / shell. Implemented in src/common/rexos.c.          */
rex_tier_t  rex_detect_tier(void);
rex_shell_t rex_detect_shell(rex_tier_t tier);
const char *rex_tier_name(rex_tier_t tier);

#ifdef __cplusplus
}
#endif

/* Names of functions are compared with this, not with lstrcmpA: Windows NT
 * 3.1's lstrcmpA converts both strings to Unicode through the process heap,
 * and one GetProcAddress looks at several hundred names (measured: 0.3 s for
 * every new thread of Visual Studio's setup engine, whose forty DLLs each ask
 * for FlsGetValue and its kin when a thread starts). */
#if defined(__GNUC__) || defined(__WATCOMC__) || defined(_MSC_VER)
static __inline int rexl_ncmp(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}
#endif

/* REXSHIM's own sources (build.sh defines this): each of the system's functions
 * is looked up once - the lookup takes the loader's lock (src/shim/shimlook.c) */
#ifdef REXSHIM_SRC
#ifdef __cplusplus
extern "C" {
#endif
FARPROC rexsh_gpn(HMODULE m, const char *fn);
HMODULE rexsh_gmh(const char *dll);
DWORD rexsh_gmfa(HMODULE m, LPSTR f, DWORD cb);           /* (the module's file name, without the loader's lock) */
DWORD rexsh_gmfw(HMODULE m, LPWSTR f, DWORD cch);
#ifdef __cplusplus
}
#endif
#ifndef GetProcAddress                 /* (shimhost.h has a stricter one) */
#define GetProcAddress(m, fn) rexsh_gpn((m), (fn))
#endif
#define GetModuleHandleA(n)   rexsh_gmh(n)
#undef  GetModuleFileNameA
#define GetModuleFileNameA(m, f, n) rexsh_gmfa((m), (f), (n))
#undef  GetModuleFileNameW
#define GetModuleFileNameW(m, f, n) rexsh_gmfw((m), (f), (n))
#endif

#endif /* REX_H */
