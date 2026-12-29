/*
 * shimapi82.c - RetroExtender shim, batch 82: the UTF-8 code page in the
 *               code-page queries
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * CP_UTF8 (65001) came with Windows NT 4.0 and Windows 98.  REXCORE
 * converts UTF-8 itself where the system cannot (MultiByteToWideChar /
 * WideCharToMultiByte, rexcore.c), but IsValidCodePage, GetCPInfo and
 * GetCPInfoEx still said the code page did not exist: Inno Setup's
 * installers (HxD's) stopped with "Invalid code page" on NT 3.51.
 * REXSHIM answers them for CP_UTF8 (MaxCharSize 4, the default characters
 * '?' and U+FFFD, as later Windows) and for CP_UTF7 (65000, which came with
 * it; 5), and for the one-byte code pages REXCORE has tables of (rexsbcs.h);
 * every other code page is the system's.
 *
 * Bound where IsValidCodePage(CP_UTF8) is FALSE (rexh_utf8, rexsh_utf8_override).
 */
#define REXAPI
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

#define REXSBCS_NAMES
#include "../common/rexsbcs.h"
#include "../common/rexdbcs.h"
#define RX_CP_UTF8 65001
#define RX_CP_UTF7 65000
#define OURS82(cp) (((cp) == RX_CP_UTF8 || (cp) == RX_CP_UTF7) && !host_utf8_82())

static int host_utf8_82(void)
{
    static int r = -1;
    if (r < 0) r = IsValidCodePage(RX_CP_UTF8) ? 1 : 0;
    return r;
}

/* a two-byte page (rexdbcs.h) REXCORE converts: its tables are there */
int rexsh_home(char *p);
static int dbcs82(UINT cp)
{
    static int f = -1; char p[MAX_PATH]; int i = cp >= 932 ? rexdb_find(cp) : -1; DWORD e;
    if (i < 0 || IsValidCodePage(cp)) return -1;
    if (f < 0) { e = GetLastError(); f = rexsh_home(p) && lstrlenA(p) < MAX_PATH - 20 && GetFileAttributesA(lstrcatA(p, "ROSRT\\REXDBCS.DAT")) != 0xFFFFFFFFUL; SetLastError(e); }
    return f ? i : -1;
}
REXAPI BOOL WINAPI rex_IsValidCodePage(UINT cp)
{
    if (OURS82(cp) || dbcs82(cp) >= 0) return TRUE;
    return IsValidCodePage(cp) || (cp >= 400 && rexsb_find(cp) >= 0);         /* (REXCORE converts those as well: own_page) */
}

static void cpinfo82(UINT cp, CPINFO *ci)
{
    memset(ci, 0, sizeof *ci);
    ci->MaxCharSize = cp == RX_CP_UTF7 ? 5 : 4;
    ci->DefaultChar[0] = '?';
}

/* CP_ACP, CP_OEMCP, CP_MACCP, CP_THREAD_ACP (Windows 2000: the ANSI code page
 * of the thread's locale, the system's where that locale has none) */
int WINAPI rex_GetLocaleInfoW(LCID lc, LCTYPE t, LPWSTR out, int cch);          /* shimapi33.c */
static UINT page82(UINT cp)
{
    DWORD v = 0, e;
    switch (cp) {
    case 0: return GetACP();
    case 1: return GetOEMCP();
    case 2: return 10000;
    case 3: e = GetLastError(); if (!rex_GetLocaleInfoW(GetThreadLocale(), 0x20001004UL, (LPWSTR)&v, 2)) v = 0; SetLastError(e); return v ? v : GetACP();
    }
    return cp;
}
REXAPI BOOL WINAPI rex_GetCPInfo(UINT cp, LPCPINFO ci)
{
    if (OURS82(cp)) {
        if (!ci) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
        cpinfo82(cp, ci);
        return TRUE;
    }
    if (GetCPInfo(cp, ci)) return TRUE;
    if (ci && dbcs82(cp) >= 0) {
        int i = dbcs82(cp); memset(ci, 0, sizeof *ci); ci->MaxCharSize = 2; ci->DefaultChar[0] = (BYTE)rexdb_cp[i].dfl;
        memcpy(ci->LeadByte, rexdb_cp[i].lead, 12); return TRUE;
    }
    if (cp >= 400 && ci && rexsb_find(cp) >= 0) { memset(ci, 0, sizeof *ci); ci->MaxCharSize = 1; ci->DefaultChar[0] = '?'; return TRUE; }
    return cp <= 3 && GetCPInfo(page82(cp), ci);
}

/* CPINFOEXA: MaxCharSize, DefaultChar[2], LeadByte[12], UnicodeDefaultChar,
 * CodePage, CodePageName[MAX_PATH] */
typedef struct { UINT MaxCharSize; BYTE DefaultChar[2]; BYTE LeadByte[12]; WCHAR UnicodeDefaultChar; UINT CodePage; char CodePageName[MAX_PATH]; } CPXA82;
typedef struct { UINT MaxCharSize; BYTE DefaultChar[2]; BYTE LeadByte[12]; WCHAR UnicodeDefaultChar; UINT CodePage; WCHAR CodePageName[MAX_PATH]; } CPXW82;

REXAPI BOOL WINAPI rex_GetCPInfoExA(UINT cp, DWORD fl, CPXA82 *x)
{
    typedef BOOL (WINAPI *P)(UINT, DWORD, CPXA82 *);
    HMODULE k = GetModuleHandleA("KERNEL32.DLL"); P h = k ? (P)GetProcAddress(k, "GetCPInfoExA") : NULL;
    CPINFO ci;
    if (h && !OURS82(cp) && dbcs82(cp) < 0) return h(cp, fl, x);
    if (!x) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    cp = page82(cp);
    if (!rex_GetCPInfo(cp, &ci)) return FALSE;
    memset(x, 0, sizeof *x);
    x->MaxCharSize = ci.MaxCharSize; memcpy(x->DefaultChar, ci.DefaultChar, 2); memcpy(x->LeadByte, ci.LeadByte, 12);
    x->UnicodeDefaultChar = cp == RX_CP_UTF8 || cp == RX_CP_UTF7 ? 0xFFFD : '?';
    x->CodePage = cp;
    if (cp == RX_CP_UTF8) lstrcpyA(x->CodePageName, "65001 (UTF-8)");
    else if (cp == RX_CP_UTF7) lstrcpyA(x->CodePageName, "65000 (UTF-7)");
    else wsprintfA(x->CodePageName, "%u", cp);
    return TRUE;
}

REXAPI BOOL WINAPI rex_GetCPInfoExW(UINT cp, DWORD fl, CPXW82 *x)
{
    typedef BOOL (WINAPI *P)(UINT, DWORD, CPXW82 *);
    HMODULE k = GetModuleHandleA("KERNEL32.DLL"); P h = k ? (P)GetProcAddress(k, "GetCPInfoExW") : NULL;
    CPXA82 a; int i;
    if (h && !OURS82(cp) && dbcs82(cp) < 0 && !(GetVersion() & 0x80000000UL)) return h(cp, fl, x);
    if (!x) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (!rex_GetCPInfoExA(cp, fl, &a)) return FALSE;
    x->MaxCharSize = a.MaxCharSize; memcpy(x->DefaultChar, a.DefaultChar, 2); memcpy(x->LeadByte, a.LeadByte, 12);
    x->UnicodeDefaultChar = a.UnicodeDefaultChar; x->CodePage = a.CodePage;
    for (i = 0; i < MAX_PATH - 1 && a.CodePageName[i]; i++) x->CodePageName[i] = (WCHAR)(BYTE)a.CodePageName[i];
    x->CodePageName[i] = 0;
    return TRUE;
}

int rexsh_utf8_override(const char *name)
{
    if (host_utf8_82()) return 0;
    return !rexl_ncmp(name, "IsValidCodePage") || !rexl_ncmp(name, "GetCPInfo") ||
           !rexl_ncmp(name, "GetCPInfoExA") || !rexl_ncmp(name, "GetCPInfoExW") ||
           (!(GetVersion() & 0x80000000UL) && (!rexl_ncmp(name, "SetConsoleOutputCP") || !rexl_ncmp(name, "GetConsoleOutputCP") || !rexl_ncmp(name, "WriteConsoleA")));      /* shimapi513.c */
}
