/*
 * shimapi48.c - RetroExtender shim: trustee helpers of the access-control
 *               API, and RegSaveKeyEx
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The ACLAPI helpers below arrived with Windows NT 4.0 (BuildExplicitAccess-
 * WithName, the trustee builders and readers); RegSaveKeyEx with Windows XP.
 * Programs that set the security of a registry key or a file they create
 * (BOOTICE's BCD and registry functions, installers) call them before they
 * call SetEntriesInAcl (shimapi24.c), which REX already supplies for NT 3.x.
 *
 * The helpers only fill structures: EXPLICIT_ACCESS and TRUSTEE have the
 * same layout in their A and W forms (the name is a pointer), so one body
 * serves both, exactly as in ADVAPI32.
 *
 * RegSaveKeyEx(key, file, sa, flags) is RegSaveKey with a choice of hive
 * format.  REG_STANDARD_FORMAT (1) is the format RegSaveKey of every older
 * system writes; REG_LATEST_FORMAT (2) asks for the newest format the system
 * knows, which on these systems is again what RegSaveKey writes;
 * REG_NO_COMPRESSION (4) only concerns XP's compression of the hive, which
 * these systems never do.  Any other bit is rejected as ADVAPI32 does.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#define REXAPI

/* TRUSTEE: pMultipleTrustee, MultipleTrusteeOperation, TrusteeForm, TrusteeType, ptstrName */
typedef struct { PVOID multi; int multiop, form, type; PVOID name; } RX_TRUSTEE48;
/* EXPLICIT_ACCESS: grfAccessPermissions, grfAccessMode, grfInheritance, Trustee */
typedef struct { DWORD perms, mode, inherit; RX_TRUSTEE48 t; } RX_EA48;

#define TRUSTEE_IS_SID48      0
#define TRUSTEE_IS_NAME48     1
#define NO_MULTIPLE_TRUSTEE48 0
#define TRUSTEE_IS_UNKNOWN48  0

static void trustee_name(RX_TRUSTEE48 *t, PVOID name)
{
    if (!t) return;
    t->multi = NULL; t->multiop = NO_MULTIPLE_TRUSTEE48;
    t->form = TRUSTEE_IS_NAME48; t->type = TRUSTEE_IS_UNKNOWN48;
    t->name = name;
}

REXAPI VOID WINAPI rex_BuildTrusteeWithNameA(PVOID t, LPSTR name)  { trustee_name((RX_TRUSTEE48 *)t, name); }
REXAPI VOID WINAPI rex_BuildTrusteeWithNameW(PVOID t, LPWSTR name) { trustee_name((RX_TRUSTEE48 *)t, name); }

REXAPI VOID WINAPI rex_BuildTrusteeWithSidA(PVOID tp, PSID sid)
{
    RX_TRUSTEE48 *t = (RX_TRUSTEE48 *)tp;
    if (!t) return;
    t->multi = NULL; t->multiop = NO_MULTIPLE_TRUSTEE48;
    t->form = TRUSTEE_IS_SID48; t->type = TRUSTEE_IS_UNKNOWN48;
    t->name = sid;
}

static void explicit_name(RX_EA48 *ea, PVOID name, DWORD perms, DWORD mode, DWORD inherit)
{
    if (!ea) return;
    ea->perms = perms; ea->mode = mode; ea->inherit = inherit;
    trustee_name(&ea->t, name);
}
REXAPI VOID WINAPI rex_BuildExplicitAccessWithNameA(PVOID ea, LPSTR name, DWORD perms, DWORD mode, DWORD inherit)
{ explicit_name((RX_EA48 *)ea, name, perms, mode, inherit); }
REXAPI VOID WINAPI rex_BuildExplicitAccessWithNameW(PVOID ea, LPWSTR name, DWORD perms, DWORD mode, DWORD inherit)
{ explicit_name((RX_EA48 *)ea, name, perms, mode, inherit); }

REXAPI LPSTR  WINAPI rex_GetTrusteeNameA(PVOID t) { return t ? (LPSTR)((RX_TRUSTEE48 *)t)->name : NULL; }
REXAPI LPWSTR WINAPI rex_GetTrusteeNameW(PVOID t) { return t ? (LPWSTR)((RX_TRUSTEE48 *)t)->name : NULL; }
REXAPI int WINAPI rex_GetTrusteeFormA(PVOID t) { return t ? ((RX_TRUSTEE48 *)t)->form : 0; }
REXAPI int WINAPI rex_GetTrusteeFormW(PVOID t) { return t ? ((RX_TRUSTEE48 *)t)->form : 0; }
REXAPI int WINAPI rex_GetTrusteeTypeA(PVOID t) { return t ? ((RX_TRUSTEE48 *)t)->type : 0; }
REXAPI int WINAPI rex_GetTrusteeTypeW(PVOID t) { return t ? ((RX_TRUSTEE48 *)t)->type : 0; }

/* ---- RegSaveKeyEx ------------------------------------------------------- */
#define REG_FORMAT_BITS48 (1 | 2 | 4)

REXAPI LONG WINAPI rex_RegSaveKeyExA(HKEY key, LPCSTR file, LPSECURITY_ATTRIBUTES sa, DWORD flags)
{
    if (flags & ~(DWORD)REG_FORMAT_BITS48) return ERROR_INVALID_PARAMETER;
    if ((flags & 3) == 3) return ERROR_INVALID_PARAMETER;      /* standard and latest at once */
    return RegSaveKeyA(key, file, sa);
}

REXAPI LONG WINAPI rex_RegSaveKeyExW(HKEY key, LPCWSTR file, LPSECURITY_ATTRIBUTES sa, DWORD flags)
{
    char a[MAX_PATH];
    if (flags & ~(DWORD)REG_FORMAT_BITS48) return ERROR_INVALID_PARAMETER;
    if ((flags & 3) == 3) return ERROR_INVALID_PARAMETER;
    if (!file) return ERROR_INVALID_PARAMETER;
    if (!(GetVersion() & 0x80000000UL)) return RegSaveKeyW(key, file, sa);
    /* Windows 9x: the ANSI function is the real one */
    if (!WideCharToMultiByte(CP_ACP, 0, file, -1, a, sizeof a, NULL, NULL)) return ERROR_FILENAME_EXCED_RANGE;
    return RegSaveKeyA(key, a, sa);
}

/* ---- OpenProcessToken / OpenThreadToken before Windows 2000 ---------------
 * Windows 2000 added TOKEN_ADJUST_SESSIONID (0x100) to the token's rights and
 * to TOKEN_ALL_ACCESS (0xF01FF; before: 0xF00FF).  A program built with
 * today's headers that asks for TOKEN_ALL_ACCESS asks NT 3.x / 4.0 for a
 * right the token's security does not grant there, and the call fails with
 * "Access is denied" (BOOTICE: "OpenProcessToken failed", measured on NT 3.1).
 * The right only matters to terminal-server sessions, which these systems do
 * not have, so it is dropped from the request; everything else is the
 * system's own call.  RexWantsOverride / rexh_lacks bind the two functions
 * on NT before 5.0 only; the exported functions are shimapi60.c's, which
 * call these on Windows NT. */
#define TOKEN_ADJUST_SESSIONID48 0x0100UL

static int token_old48(void)
{
    DWORD v = GetVersion();
    return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 5;
}
int rexsh_token_override(const char *name)
{
    { DWORD v = GetVersion(); if (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 6 && !rexl_ncmp(name, "GetTokenInformation")) return 1; }      /* (elevated? - shimapi60.c) */
    if (!token_old48()) return 0;
    return !rexl_ncmp(name, "OpenProcessToken") || !rexl_ncmp(name, "OpenThreadToken");
}
static FARPROC adv48(const char *fn)
{
    static HMODULE m = NULL;
    if (!m) m = GetModuleHandleA("ADVAPI32.DLL");
    if (!m) m = LoadLibraryA("ADVAPI32.DLL");
    return m ? GetProcAddress(m, fn) : NULL;
}
BOOL WINAPI rexsh48_OpenProcessToken(HANDLE proc, DWORD access, PHANDLE tok)
{
    typedef BOOL (WINAPI *P)(HANDLE, DWORD, PHANDLE);
    P p = (P)adv48("OpenProcessToken");
    if (!p) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    if (token_old48()) access &= ~TOKEN_ADJUST_SESSIONID48;
    return p(proc, access, tok);
}
BOOL WINAPI rexsh48_OpenThreadToken(HANDLE thr, DWORD access, BOOL self, PHANDLE tok)
{
    typedef BOOL (WINAPI *P)(HANDLE, DWORD, BOOL, PHANDLE);
    P p = (P)adv48("OpenThreadToken");
    if (!p) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    if (token_old48()) access &= ~TOKEN_ADJUST_SESSIONID48;
    return p(thr, access, self, tok);
}

/* ---- LookupPrivilegeValue for privileges newer than the system ------------
 * The privileges are numbered: NT 3.1 - 4.0 end with SeRemoteShutdownPrivilege
 * (24), 2000 added SeUndock (25), SeSyncAgent (26) and SeEnableDelegation
 * (27), XP SeManageVolume (28), Server 2003 SeImpersonate (29) and
 * SeCreateGlobal (30), Vista 31-35, Windows 10 36.  On an older system the
 * name is unknown and LookupPrivilegeValue fails with ERROR_NO_SUCH_PRIVILEGE;
 * a program that enables the privilege "just in case" stops there (BOOTICE:
 * "LookupPrivilegeValue failed - A specified privilege does not exist", for
 * SeManageVolumePrivilege on NT 3.1).  The system does not check these
 * privileges for anything it has, so the name gets its LUID of the later
 * systems: the token does not hold it, and AdjustTokenPrivileges reports
 * ERROR_NOT_ALL_ASSIGNED for it, exactly as for any privilege the user lacks. */
static const struct { const char *name; DWORD luid; } g_priv48[] = {
    { "SeUndockPrivilege", 25 }, { "SeSyncAgentPrivilege", 26 }, { "SeEnableDelegationPrivilege", 27 },
    { "SeManageVolumePrivilege", 28 }, { "SeImpersonatePrivilege", 29 }, { "SeCreateGlobalPrivilege", 30 },
    { "SeTrustedCredManAccessPrivilege", 31 }, { "SeRelabelPrivilege", 32 },
    { "SeIncreaseWorkingSetPrivilege", 33 }, { "SeTimeZonePrivilege", 34 },
    { "SeCreateSymbolicLinkPrivilege", 35 }, { "SeDelegateSessionUserImpersonatePrivilege", 36 }
};
int rexsh_priv_override(const char *name)
{
    DWORD v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 10) return 0;
    return !rexl_ncmp(name, "LookupPrivilegeValueA") || !rexl_ncmp(name, "LookupPrivilegeValueW");
}
static BOOL later_priv48(const char *nm, PLUID luid)
{
    int i;
    for (i = 0; i < (int)(sizeof g_priv48 / sizeof g_priv48[0]); i++)
        if (!lstrcmpiA(nm, g_priv48[i].name)) {
            luid->LowPart = g_priv48[i].luid; luid->HighPart = 0;
            SetLastError(ERROR_SUCCESS);
            return TRUE;
        }
    return FALSE;
}
BOOL WINAPI rexsh48_LookupPrivilegeValueA(LPCSTR sys, LPCSTR name, PLUID luid)
{
    typedef BOOL (WINAPI *P)(LPCSTR, LPCSTR, PLUID);
    P p = (P)adv48("LookupPrivilegeValueA");
    DWORD e;
    if (p && p(sys, name, luid)) return TRUE;
    e = p ? GetLastError() : ERROR_NO_SUCH_PRIVILEGE;
    if (e == ERROR_NO_SUCH_PRIVILEGE && name && luid && later_priv48(name, luid)) return TRUE;
    SetLastError(e);
    return FALSE;
}
BOOL WINAPI rexsh48_LookupPrivilegeValueW(LPCWSTR sys, LPCWSTR name, PLUID luid)
{
    typedef BOOL (WINAPI *P)(LPCWSTR, LPCWSTR, PLUID);
    P p = (P)adv48("LookupPrivilegeValueW");
    char a[64]; int i; DWORD e;
    if (p && p(sys, name, luid)) return TRUE;
    e = p ? GetLastError() : ERROR_NO_SUCH_PRIVILEGE;
    if (e == ERROR_NO_SUCH_PRIVILEGE && name && luid) {
        for (i = 0; i < 63 && name[i] && name[i] < 128; i++) a[i] = (char)name[i];
        a[i] = 0;
        if (!name[i] && later_priv48(a, luid)) return TRUE;
    }
    SetLastError(e);
    return FALSE;
}
