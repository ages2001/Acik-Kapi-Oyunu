/*
 * shimapi60.c - RetroExtender shim: access tokens on Windows 9x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows 95 / 98 / ME have no security model: ADVAPI32 exports the token
 * functions, but they fail with ERROR_CALL_NOT_IMPLEMENTED ("This function
 * is only valid in Win32 mode").  Programs written for NT open their own
 * token at start-up - to enable a privilege (BOOTICE: SeBackupPrivilege,
 * SeRestorePrivilege before it loads a registry hive; disk tools:
 * SeManageVolumePrivilege) or to ask whether they run as an administrator -
 * and treat the failure as fatal ("OpenProcessToken failed", seen on
 * Windows 95 RTM).
 *
 * On Windows 9x every program can do everything an administrator can, so
 * that is what the token says here:
 *
 *   OpenProcessToken     a handle of an unnamed event stands for the token
 *                        (CloseHandle, DuplicateHandle and inheritance then
 *                        work as for any handle)
 *   OpenThreadToken      ERROR_NO_TOKEN: the thread does not impersonate,
 *                        as on NT
 *   AdjustTokenPrivileges succeeds; the previous state lists no privilege
 *                        (nothing was changed)
 *   LookupPrivilegeValueA/W  the LUIDs Windows NT gives the named privileges
 *   LookupPrivilegeNameA/W   and back
 *   GetTokenInformation  TokenUser (BUILTIN\Administrators), TokenGroups
 *                        (Everyone, BUILTIN\Administrators, BUILTIN\Users,
 *                        all enabled), TokenPrivileges (none), TokenOwner,
 *                        TokenPrimaryGroup, TokenType (primary),
 *                        TokenElevationType (default), TokenElevation
 *                        (elevated), TokenIntegrityLevel (high)
 *   CheckTokenMembership (shimapi10.c) answers TRUE for those groups here.
 *
 * On Windows NT the system's functions are called; GetTokenInformation answers
 * there what only Windows Vista and later know (nt5tok60).
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI

BOOL WINAPI rexsh48_OpenProcessToken(HANDLE, DWORD, PHANDLE);                  /* shimapi48.c: NT before 2000 */
BOOL WINAPI rexsh48_OpenThreadToken(HANDLE, DWORD, BOOL, PHANDLE);
BOOL WINAPI rexsh48_LookupPrivilegeValueA(LPCSTR, LPCSTR, PLUID);              /* shimapi48.c: later privileges */
BOOL WINAPI rexsh48_LookupPrivilegeValueW(LPCWSTR, LPCWSTR, PLUID);
static int is9x60(void) { return (GetVersion() & 0x80000000UL) != 0; }

/* a token is a handle of an unnamed event: closed, duplicated and inherited
 * like any handle; the token functions do not look at it */
static HANDLE tok_new(void) { return CreateEventA(NULL, TRUE, FALSE, NULL); }

REXAPI BOOL WINAPI rex_OpenProcessToken(HANDLE proc, DWORD acc, PHANDLE tok)
{
    HANDLE h;
    if (!is9x60()) return rexsh48_OpenProcessToken(proc, acc, tok);
    if (!tok) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    h = tok_new();
    *tok = h;
    if (!h) return FALSE;
    SetLastError(0);
    return TRUE;
}
REXAPI BOOL WINAPI rex_OpenThreadToken(HANDLE thr, DWORD acc, BOOL self, PHANDLE tok)
{
    if (!is9x60()) return rexsh48_OpenThreadToken(thr, acc, self, tok);
    if (tok) *tok = NULL;
    SetLastError(ERROR_NO_TOKEN);
    return FALSE;
}
BOOL rexsh_adjust490(HANDLE tok, BOOL all, PTOKEN_PRIVILEGES ns, DWORD len, PTOKEN_PRIVILEGES prev, PDWORD ret);
REXAPI BOOL WINAPI rex_AdjustTokenPrivileges(HANDLE tok, BOOL all, PTOKEN_PRIVILEGES ns, DWORD len, PTOKEN_PRIVILEGES prev, PDWORD ret)
{
    if (!is9x60()) return rexsh_adjust490(tok, all, ns, len, prev, ret);       /* shimapi490.c */
    if (prev) {
        if (len < sizeof(DWORD)) { if (ret) *ret = sizeof(DWORD); SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
        prev->PrivilegeCount = 0;
    }
    if (ret) *ret = prev ? sizeof(DWORD) : 0;
    (void)tok; (void)all; (void)ns;
    SetLastError(ERROR_SUCCESS);             /* "all assigned": callers test GetLastError() */
    return TRUE;
}

/* the LUIDs Windows NT assigns (winnt.h SE_*_PRIVILEGE values) */
static const char *const PRIV60[] = {
    NULL, NULL, "SeCreateTokenPrivilege", "SeAssignPrimaryTokenPrivilege", "SeLockMemoryPrivilege",
    "SeIncreaseQuotaPrivilege", "SeMachineAccountPrivilege", "SeTcbPrivilege", "SeSecurityPrivilege",
    "SeTakeOwnershipPrivilege", "SeLoadDriverPrivilege", "SeSystemProfilePrivilege", "SeSystemtimePrivilege",
    "SeProfileSingleProcessPrivilege", "SeIncreaseBasePriorityPrivilege", "SeCreatePagefilePrivilege",
    "SeCreatePermanentPrivilege", "SeBackupPrivilege", "SeRestorePrivilege", "SeShutdownPrivilege",
    "SeDebugPrivilege", "SeAuditPrivilege", "SeSystemEnvironmentPrivilege", "SeChangeNotifyPrivilege",
    "SeRemoteShutdownPrivilege", "SeUndockPrivilege", "SeSyncAgentPrivilege", "SeEnableDelegationPrivilege",
    "SeManageVolumePrivilege", "SeImpersonatePrivilege", "SeCreateGlobalPrivilege",
    "SeTrustedCredManAccessPrivilege", "SeRelabelPrivilege", "SeIncreaseWorkingSetPrivilege",
    "SeTimeZonePrivilege", "SeCreateSymbolicLinkPrivilege", "SeDelegateSessionUserImpersonatePrivilege" };
#define NPRIV60 ((int)(sizeof PRIV60 / sizeof PRIV60[0]))

static int priv_by_name(const char *n)
{
    int i;
    for (i = 2; i < NPRIV60; i++) if (!lstrcmpiA(n, PRIV60[i])) return i;
    return 0;
}
REXAPI BOOL WINAPI rex_LookupPrivilegeValueA(LPCSTR sys, LPCSTR name, PLUID luid)
{
    int v;
    if (!is9x60()) return rexsh48_LookupPrivilegeValueA(sys, name, luid);
    if (!name || !luid) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    v = priv_by_name(name);
    if (!v) { SetLastError(ERROR_NO_SUCH_PRIVILEGE); return FALSE; }
    luid->LowPart = (DWORD)v; luid->HighPart = 0;
    return TRUE;
}
REXAPI BOOL WINAPI rex_LookupPrivilegeValueW(LPCWSTR sys, LPCWSTR name, PLUID luid)
{
    char a[64]; int i;
    if (!is9x60()) return rexsh48_LookupPrivilegeValueW(sys, name, luid);
    if (!name || !luid) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    for (i = 0; i < 63 && name[i]; i++) a[i] = (char)(name[i] < 128 ? name[i] : '?');
    a[i] = 0;
    (void)sys;
    return rex_LookupPrivilegeValueA(NULL, a, luid);
}
REXAPI BOOL WINAPI rex_LookupPrivilegeNameA(LPCSTR sys, PLUID luid, LPSTR name, LPDWORD cch)
{
    const char *n; DWORD L;
    if (!is9x60()) return LookupPrivilegeNameA(sys, luid, name, cch);
    if (!luid || !cch || luid->HighPart || luid->LowPart < 2 || luid->LowPart >= (DWORD)NPRIV60)
        { SetLastError(ERROR_NO_SUCH_PRIVILEGE); return FALSE; }
    n = PRIV60[luid->LowPart]; L = (DWORD)lstrlenA(n);
    if (!name || *cch <= L) { *cch = L + 1; SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    lstrcpyA(name, n); *cch = L;
    return TRUE;
}
REXAPI BOOL WINAPI rex_LookupPrivilegeNameW(LPCWSTR sys, PLUID luid, LPWSTR name, LPDWORD cch)
{
    const char *n; DWORD L, i;
    if (!is9x60()) return LookupPrivilegeNameW(sys, luid, name, cch);
    if (!luid || !cch || luid->HighPart || luid->LowPart < 2 || luid->LowPart >= (DWORD)NPRIV60)
        { SetLastError(ERROR_NO_SUCH_PRIVILEGE); return FALSE; }
    n = PRIV60[luid->LowPart]; L = (DWORD)lstrlenA(n);
    if (!name || *cch <= L) { *cch = L + 1; SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    for (i = 0; i <= L; i++) name[i] = (WCHAR)(BYTE)n[i];
    *cch = L;
    return TRUE;
}

/* ---- GetTokenInformation ---------------------------------------------------- */
/* SIDs: revision 1, sub-authority count, 6-byte authority, sub-authorities */
static const BYTE SID_ADMINS[16]   = { 1, 2, 0, 0, 0, 0, 0, 5, 32, 0, 0, 0, 0x20, 0x02, 0, 0 };   /* S-1-5-32-544 */
static const BYTE SID_USERS[16]    = { 1, 2, 0, 0, 0, 0, 0, 5, 32, 0, 0, 0, 0x21, 0x02, 0, 0 };   /* S-1-5-32-545 */
static const BYTE SID_EVERYONE[12] = { 1, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0 };                      /* S-1-1-0 */
static const BYTE SID_HIGH[12]     = { 1, 1, 0, 0, 0, 0, 0, 16, 0, 0x30, 0, 0 };                  /* S-1-16-12288 */

/* one SID_AND_ATTRIBUTES (or TOKEN_OWNER / PRIMARY_GROUP: a pointer) followed by the SID */
static BOOL put_sid(void *buf, DWORD len, PDWORD ret, const BYTE *sid, DWORD sl, DWORD attr, int with_attr)
{
    DWORD need = (with_attr ? 8 : 4) + sl;
    if (ret) *ret = need;
    if (!buf || len < need) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    memcpy((BYTE *)buf + (with_attr ? 8 : 4), sid, sl);
    ((PVOID *)buf)[0] = (BYTE *)buf + (with_attr ? 8 : 4);
    if (with_attr) ((DWORD *)buf)[1] = attr;
    return TRUE;
}
/* Windows NT before 6.0 (Vista) knows no user account control: it refuses the
 * questions about it, and a program that takes the system for a later one
 * believes it runs without an administrator's rights (PopCap's installers on
 * NT 3.1: "This product must be installed using an administrator account").
 * The answers are those of a Vista with user account control switched off:
 * elevated is who belongs to the administrators. */
BOOL WINAPI rex_CheckTokenMembership(HANDLE t, PSID sid, PBOOL is); DWORD rexsh_low_level(HANDLE t);
static BOOL nt5tok60(HANDLE tok, int cls, LPVOID buf, DWORD len, PDWORD ret)
{
    static const BYTE SID_MEDIUM[12] = { 1, 1, 0, 0, 0, 0, 0, 16, 0, 0x20, 0, 0 };      /* S-1-16-8192 */
    BOOL adm = FALSE; DWORD v = 0, e, n; TOKEN_STATISTICS ts;
    if (GetTokenInformation(tok, (TOKEN_INFORMATION_CLASS)cls, buf, len, ret)) return TRUE;
    e = GetLastError();
    if (cls == 25 && LOBYTE(LOWORD(GetVersion())) == 5 && (v = rexsh_low_level(tok)) != 0) { BYTE s[12]; memcpy(s, SID_MEDIUM, 12); *(DWORD *)(s + 8) = v == 1 ? 0 : v; return put_sid(buf, len, ret, s, 12, 0x20, 1); }      /* a sandbox's: low (shimapi463.c) */
    if (LOBYTE(LOWORD(GetVersion())) >= 6 || cls < 18 || cls > 29 || cls == 22 || cls == 27 || cls == 28) { SetLastError(e); return FALSE; }
    if (!GetTokenInformation(tok, TokenStatistics, &ts, sizeof ts, &n)) return FALSE;              /* no token, or no right to ask */
    if (!rex_CheckTokenMembership(tok, (PSID)SID_ADMINS, &adm)) return FALSE;
    if (cls == 25) return put_sid(buf, len, ret, adm ? SID_HIGH : SID_MEDIUM, 12, 0x20, 1);        /* TokenIntegrityLevel */
    if (cls == 19) { SetLastError(1312 /* ERROR_NO_SUCH_LOGON_SESSION */); return FALSE; }         /* TokenLinkedToken: there is none */
    if (cls == 18) v = 1;                                                                         /* TokenElevationType: default */
    if (cls == 20) v = adm ? 1 : 0;                                                               /* TokenElevation; the others: no */
    if (ret) *ret = 4;
    if (!buf || len < 4) { SetLastError(ERROR_BAD_LENGTH); return FALSE; }
    *(DWORD *)buf = v;
    return TRUE;
}
/* GetCurrentProcessToken() and its like: no handles, but numbers that Windows 8 and later take for one (the process's, the
 * thread's, the one of both that counts) */
static BOOL pseudo60(HANDLE tok, int cls, LPVOID buf, DWORD len, PDWORD ret, BOOL *r)
{
    long w = (long)(LONG_PTR)tok; HANDLE h = NULL; DWORD v = GetVersion(), e; if (w > -4 || w < -6) return FALSE;
    if (LOBYTE(LOWORD(v)) > 6 || (LOBYTE(LOWORD(v)) == 6 && HIBYTE(LOWORD(v)) >= 2)) return FALSE;
    *r = FALSE; if (w != -4 && !OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &h)) { h = NULL; if (w == -5) return TRUE; }
    if (!h && !OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &h)) return TRUE;
    *r = nt5tok60(h, cls, buf, len, ret); e = GetLastError(); CloseHandle(h); if (!*r) SetLastError(e); return TRUE;
}
REXAPI BOOL WINAPI rex_GetTokenInformation(HANDLE tok, TOKEN_INFORMATION_CLASS cls, LPVOID buf, DWORD len, PDWORD ret)
{
    DWORD need; BOOL r;
    if (!is9x60() && pseudo60(tok, (int)cls, buf, len, ret, &r)) return r;
    if (!is9x60()) return nt5tok60(tok, (int)cls, buf, len, ret);
    (void)tok;
    switch ((int)cls) {
    case 1:  return put_sid(buf, len, ret, SID_ADMINS, 16, 0, 1);              /* TokenUser */
    case 4:  return put_sid(buf, len, ret, SID_ADMINS, 16, 0, 0);              /* TokenOwner */
    case 5:  return put_sid(buf, len, ret, SID_ADMINS, 16, 0, 0);              /* TokenPrimaryGroup */
    case 2: {                                                                  /* TokenGroups */
        BYTE *b = (BYTE *)buf; DWORD at = 4 + 3 * 8;
        need = at + 12 + 16 + 16;
        if (ret) *ret = need;
        if (!b || len < need) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
        *(DWORD *)b = 3;
        memcpy(b + at, SID_EVERYONE, 12);      *(PVOID *)(b + 4) = b + at;      *(DWORD *)(b + 8) = 7;    /* mandatory, default, enabled */
        memcpy(b + at + 12, SID_ADMINS, 16);   *(PVOID *)(b + 12) = b + at + 12; *(DWORD *)(b + 16) = 0xF; /* + owner */
        memcpy(b + at + 28, SID_USERS, 16);    *(PVOID *)(b + 20) = b + at + 28; *(DWORD *)(b + 24) = 7;
        return TRUE; }
    case 3:                                                                    /* TokenPrivileges: none */
        if (ret) *ret = 4;
        if (!buf || len < 4) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
        *(DWORD *)buf = 0;
        return TRUE;
    case 8: case 18: case 20:                  /* TokenType: primary; TokenElevationType: default; TokenElevation: yes */
        if (ret) *ret = 4;
        if (!buf || len < 4) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
        *(DWORD *)buf = 1;
        return TRUE;
    case 25: return put_sid(buf, len, ret, SID_HIGH, 12, 0x20, 1);             /* TokenIntegrityLevel: SE_GROUP_INTEGRITY */
    default:
        if (ret) *ret = 0;
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
}

/* CheckTokenMembership on Windows 9x: everyone is everything (shimapi10.c asks) */
int rexsh_tok9x_member(PSID sid)
{
    const BYTE *s = (const BYTE *)sid;
    if (!is9x60() || !sid) return -1;
    if (!memcmp(s, SID_ADMINS, 16) || !memcmp(s, SID_USERS, 16) || !memcmp(s, SID_EVERYONE, 12)) return 1;
    if (s[1] == 1 && !memcmp(s + 2, "\0\0\0\0\0\5", 6) && (*(DWORD *)(s + 8) == 4 || *(DWORD *)(s + 8) == 11))
        return 1;                          /* INTERACTIVE, Authenticated Users */
    return 0;
}

/* asked by RexWantsOverride (shimapi17.c): on Windows 9x these go through REXSHIM although the system has them */
int rexsh_tok9x_override(const char *name)
{
    static const char *const names[] = {
        "OpenProcessToken", "OpenThreadToken", "AdjustTokenPrivileges", "LookupPrivilegeValueA",
        "LookupPrivilegeValueW", "LookupPrivilegeNameA", "LookupPrivilegeNameW", "GetTokenInformation" };
    int i;
    if (!is9x60()) return 0;
    for (i = 0; i < (int)(sizeof names / sizeof names[0]); i++) if (!rexl_ncmp(name, names[i])) return 1;
    return 0;
}
