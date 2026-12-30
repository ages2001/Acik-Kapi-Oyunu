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
static int remove60(HANDLE tok, BOOL all, PTOKEN_PRIVILEGES ns, DWORD len, PTOKEN_PRIVILEGES prev, PDWORD ret);
BOOL rexsh_adjust490(HANDLE tok, BOOL all, PTOKEN_PRIVILEGES ns, DWORD len, PTOKEN_PRIVILEGES prev, PDWORD ret);
REXAPI BOOL WINAPI rex_AdjustTokenPrivileges(HANDLE tok, BOOL all, PTOKEN_PRIVILEGES ns, DWORD len, PTOKEN_PRIVILEGES prev, PDWORD ret)
{
    if (!is9x60()) { int r = remove60(tok, all, ns, len, prev, ret); return r >= 0 ? r : rexsh_adjust490(tok, all, ns, len, prev, ret); }       /* shimapi490.c */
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
/* SE_PRIVILEGE_REMOVED came with XP SP2 and 2003 SP1.  Systems before say yes and leave the privilege in the token, where the
 * program can switch it on again (measured on 2000 SP4).  Here the privilege is switched off, and this process keeps in mind that
 * it is gone from that token: it is not listed and not switched on any more.  Who is started with
 * the token, or gets it for a thread, has one that never had the privilege (Windows 2000, XP: rexsh_low_use, shimapi463.c). */
#define GONE60 256
static struct { LUID tok, priv; } g_gone60[GONE60]; static LONG volatile g_ngone60;
static CRITICAL_SECTION g_gcs60; static LONG volatile g_gcs60_st;
static int old_removed60(void)
{
    static int o = -1; OSVERSIONINFOEXA v; DWORD g = GetVersion();
    BOOL (WINAPI *gv)(void *) = (BOOL (WINAPI *)(void *))GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "GetVersionExA");      /* (NT 3.1 has none) */
    if (o < 0) {
        if ((g & 0x80000000UL) || LOBYTE(LOWORD(g)) >= 6) o = 0;
        else if (LOBYTE(LOWORD(g)) < 5 || HIBYTE(LOWORD(g)) == 0) o = 1;
        else { memset(&v, 0, sizeof v); v.dwOSVersionInfoSize = sizeof v; o = gv && gv(&v) && v.wServicePackMajor < (HIBYTE(LOWORD(g)) == 1 ? 2 : 1); }
    }
    return o;
}
static BOOL tokid60(HANDLE tok, LUID *id)
{
    TOKEN_STATISTICS ts; DWORD n; HANDLE q; BOOL r = GetTokenInformation(tok, TokenStatistics, &ts, sizeof ts, &n);
    if (!r && DuplicateHandle(GetCurrentProcess(), tok, GetCurrentProcess(), &q, TOKEN_QUERY, FALSE, 0)) { r = GetTokenInformation(q, TokenStatistics, &ts, sizeof ts, &n); CloseHandle(q); }
    if (r) *id = ts.TokenId;
    return r;
}
static int gone60(const LUID *t, const LUID *p)
{
    LONG i, n = g_ngone60;
    for (i = 0; i < n; i++) if (!memcmp(&g_gone60[i].tok, t, sizeof *t) && !memcmp(&g_gone60[i].priv, p, sizeof *p)) return 1;
    return 0;
}
/* the privileges that were taken from this token here: how many, the first max of them in out */
int rexsh_gone60(HANDLE tok, LUID *out, int max)
{
    LONG i, n = g_ngone60; int k = 0; LUID id;
    if (!n || !tokid60(tok, &id)) return 0;
    for (i = 0; i < n; i++) if (!memcmp(&g_gone60[i].tok, &id, sizeof id)) { if (k < max) out[k] = g_gone60[i].priv; k++; }
    return k;
}
/* AdjustTokenPrivileges on such a system; -1: nothing here to do, the caller asks Windows */
static int remove60(HANDLE tok, BOOL all, PTOKEN_PRIVILEGES ns, DWORD len, PTOKEN_PRIVILEGES prev, PDWORD ret)
{
    DWORD i, k = 0, gone = 0, kept = 0, e; TOKEN_PRIVILEGES *q; LUID id; BOOL r;
    if (all || !ns || !old_removed60()) return -1;
    for (i = 0; i < ns->PrivilegeCount; i++) if (ns->Privileges[i].Attributes & 4) gone++;
    if (!gone && !g_ngone60) return -1;
    if (!tokid60(tok, &id)) { if (!gone) return -1; SetLastError(ERROR_NOT_SUPPORTED); return 0; }        /* which token?  Then it could not be kept to */
    if (ns->PrivilegeCount > 1024 || !(q = (TOKEN_PRIVILEGES *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *q + ns->PrivilegeCount * sizeof q->Privileges[0]))) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return 0; }
    rexl_cs_once(&g_gcs60_st, &g_gcs60); EnterCriticalSection(&g_gcs60);
    if (gone && g_ngone60 + (LONG)gone > GONE60) { LeaveCriticalSection(&g_gcs60); HeapFree(GetProcessHeap(), 0, q); SetLastError(ERROR_NOT_ENOUGH_MEMORY); return 0; }
    for (i = 0; i < ns->PrivilegeCount; i++) {
        LUID_AND_ATTRIBUTES x; memcpy(&x, &ns->Privileges[i], sizeof x);
        if (gone60(&id, &x.Luid)) { if (!(x.Attributes & 4)) kept++; continue; }                         /* the token does not have it any more */
        if (x.Attributes & 4) x.Attributes = 0;
        memcpy(&q->Privileges[k++], &x, sizeof x);
    }
    q->PrivilegeCount = k;
    r = AdjustTokenPrivileges(tok, FALSE, q, len, prev, ret); e = GetLastError();
    if (r) for (i = 0; i < ns->PrivilegeCount; i++) {
        LUID l; memcpy(&l, &ns->Privileges[i].Luid, sizeof l);
        if ((ns->Privileges[i].Attributes & 4) && !gone60(&id, &l)) { g_gone60[g_ngone60].tok = id; g_gone60[g_ngone60].priv = l; g_ngone60++; }
    }
    LeaveCriticalSection(&g_gcs60);
    HeapFree(GetProcessHeap(), 0, q);
    if (r && kept) e = ERROR_NOT_ALL_ASSIGNED;
    SetLastError(e);
    return r != 0;
}
static BOOL nt5tok60(HANDLE tok, int cls, LPVOID buf, DWORD len, PDWORD ret)
{
    static const BYTE SID_MEDIUM[12] = { 1, 1, 0, 0, 0, 0, 0, 16, 0, 0x20, 0, 0 };      /* S-1-16-8192 */
    BOOL adm = FALSE; DWORD v = 0, e, n; TOKEN_STATISTICS ts;
    if (GetTokenInformation(tok, (TOKEN_INFORMATION_CLASS)cls, buf, len, ret)) {
        if (cls == 3 && g_ngone60 && buf) {                                                       /* TokenPrivileges: without those taken away */
            TOKEN_PRIVILEGES *p = (TOKEN_PRIVILEGES *)buf; LUID id; DWORD i, k = 0;
            if (tokid60(tok, &id)) {
                for (i = 0; i < p->PrivilegeCount; i++) { LUID_AND_ATTRIBUTES x; memcpy(&x, &p->Privileges[i], sizeof x); if (!gone60(&id, &x.Luid)) memcpy(&p->Privileges[k++], &x, sizeof x); }
                p->PrivilegeCount = k; if (ret) *ret = 4 + k * sizeof(LUID_AND_ATTRIBUTES);
            }
        }
        return TRUE;
    }
    e = GetLastError();
    if (cls == 25 && LOBYTE(LOWORD(GetVersion())) == 5 && (v = rexsh_low_level(tok)) != 0) { BYTE s[12]; memcpy(s, SID_MEDIUM, 12); *(DWORD *)(s + 8) = v == 1 ? 0 : v; return put_sid(buf, len, ret, s, 12, 0x20, 1); }      /* a sandbox's: low (shimapi463.c) */
    if (cls == 28 && LOBYTE(LOWORD(GetVersion())) < 6) {                                          /* TokenLogonSid: the group that names the logon session */
        TOKEN_GROUPS *g, *o = (TOKEN_GROUPS *)buf; DWORD i, sl; BOOL r = FALSE;
        if (GetTokenInformation(tok, TokenGroups, NULL, 0, &n) || GetLastError() != ERROR_INSUFFICIENT_BUFFER) return FALSE;
        if (!(g = (TOKEN_GROUPS *)HeapAlloc(GetProcessHeap(), 0, n))) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
        if (GetTokenInformation(tok, TokenGroups, g, n, &n)) {
            for (i = 0; i < g->GroupCount && (g->Groups[i].Attributes & 0xC0000000UL) != 0xC0000000UL; i++) ;
            if (i == g->GroupCount) e = 1168 /* ERROR_NOT_FOUND: a service, for example */;
            else {
                sl = GetLengthSid(g->Groups[i].Sid); if (ret) *ret = sizeof *o + sl;
                if (!o || len < sizeof *o + sl) e = ERROR_INSUFFICIENT_BUFFER;
                else { o->GroupCount = 1; o->Groups[0].Sid = (PSID)(o + 1); o->Groups[0].Attributes = g->Groups[i].Attributes; memcpy(o + 1, g->Groups[i].Sid, sl); r = TRUE; }
            }
        } else e = GetLastError();
        HeapFree(GetProcessHeap(), 0, g); SetLastError(e); return r;
    }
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
    if (!is9x60()) return LOBYTE(LOWORD(GetVersion())) < 6 && (!rexl_ncmp(name, "GetTokenInformation") || !rexl_ncmp(name, "AdjustTokenPrivileges"));
    for (i = 0; i < (int)(sizeof names / sizeof names[0]); i++) if (!rexl_ncmp(name, names[i])) return 1;
    return 0;
}
