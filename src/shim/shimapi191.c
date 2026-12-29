/*
 * shimapi191.c - RetroExtender shim: which part this computer has in a domain
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * NETAPI32's DsRoleGetPrimaryDomainInformation and DsRoleFreeMemory (Windows
 * 2000) and NetGetAadJoinInformation (Windows 10 1607).  Chromium browsers ask
 * them at their start: is this computer looked after by an administrator?
 *
 *   workstation or server   ProductOptions\ProductType (all of Windows NT)
 *   in a domain             NetGetJoinInformation (shimapi171.c)
 *   primary or backup       the local security authority's own role
 *
 * There is no Active Directory below Windows 2000: a domain has its flat name
 * only, and no computer belongs to Azure AD - Windows says the same of one that
 * was not joined (success, and no information).
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
int rexsh_cmpia(LPCSTR a, LPCSTR b);            /* shimhost.h */
#define lstrcmpiA(a, b) rexsh_cmpia(a, b)

#define REXAPI
typedef struct { DWORD role, flags; LPWSTR flat, dns, forest; GUID guid; } ROLE191;       /* DSROLE_PRIMARY_DOMAIN_INFO_BASIC */
typedef struct { ULONG len; HANDLE root; void *name; ULONG attr; void *sd, *qos; } LSAOA191;
DWORD WINAPI rex_NetGetJoinInformation(LPCWSTR server, LPWSTR *name, int *status);         /* shimapi171.c */
DWORD WINAPI rex_NetApiBufferFree(PVOID b);                                                /* shimapi10.c */

/* 0 workstation, 1 server, 2 domain controller */
static int kind191(void)
{
    HKEY k; char t[32]; DWORD n = sizeof t; int r = 0;
    if (GetVersion() & 0x80000000UL) return 0;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Control\\ProductOptions", 0, KEY_READ, &k)) return 0;
    if (!RegQueryValueExA(k, "ProductType", NULL, NULL, (BYTE *)t, &n)) {
        t[sizeof t - 1] = 0;
        if (!lstrcmpiA(t, "LanmanNT")) r = 2; else if (!lstrcmpiA(t, "ServerNT")) r = 1;
    }
    RegCloseKey(k);
    return r;
}
/* the domain controller's role: 5 primary, 4 backup */
static DWORD dc191(void)
{
    typedef LONG (WINAPI *PO)(void *, void *, DWORD, HANDLE *); typedef LONG (WINAPI *PQ)(HANDLE, int, void **); typedef LONG (WINAPI *P1)(void *);
    HMODULE m = GetModuleHandleA("ADVAPI32.DLL"); PO o = (PO)GetProcAddress(m, "LsaOpenPolicy"); PQ q = (PQ)GetProcAddress(m, "LsaQueryInformationPolicy");
    P1 fr = (P1)GetProcAddress(m, "LsaFreeMemory"), cl = (P1)GetProcAddress(m, "LsaClose"); LSAOA191 a; HANDLE h = NULL; int *role = NULL; DWORD r = 5;
    memset(&a, 0, sizeof a); a.len = sizeof a;
    if (o && q && fr && cl && o(NULL, &a, 1 /* POLICY_VIEW_LOCAL_INFORMATION */, &h) >= 0) {
        if (q(h, 6 /* PolicyLsaServerRoleInformation */, (void **)&role) >= 0 && role) { if (*role == 2) r = 4; fr(role); }
        cl(h);
    }
    return r;
}
REXAPI DWORD WINAPI rex_DsRoleGetPrimaryDomainInformation(LPCWSTR server, int level, BYTE **out)
{
    ROLE191 *r; LPWSTR name = NULL; int st = 0, k, n; DWORD e;
    if (!out) return ERROR_INVALID_PARAMETER;
    *out = NULL;
    if (server && *server) return ERROR_NOT_SUPPORTED;                  /* (another computer's) */
    if (level == 2 || level == 3) {                         /* no upgrade and no change of the role is under way */
        *out = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 8);
        return *out ? ERROR_SUCCESS : ERROR_NOT_ENOUGH_MEMORY;
    }
    if (level != 1) return ERROR_INVALID_PARAMETER;
    e = rex_NetGetJoinInformation(NULL, &name, &st);
    if (e) return e;
    for (n = 0; name && name[n]; n++) ;
    r = (ROLE191 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *r + (n + 1) * sizeof(WCHAR));
    if (r) {
        k = kind191();
        r->role = k == 2 ? dc191() : (DWORD)(k * 2 + (st == 3));        /* 0 / 1 workstation alone / in a domain, 2 / 3 server */
        if (n) { r->flat = (LPWSTR)(r + 1); memcpy(r->flat, name, (n + 1) * sizeof(WCHAR)); }
        *out = (BYTE *)r;
    }
    if (name) {                                             /* (memory of the system's NetApiBufferAllocate, or ours) */
        typedef DWORD (WINAPI *PF)(void *); HMODULE m = GetModuleHandleA("NETAPI32.DLL"); PF f = m ? (PF)GetProcAddress(m, "NetApiBufferFree") : NULL;
        if (f) f(name); else rex_NetApiBufferFree(name);
    }
    return r ? ERROR_SUCCESS : ERROR_NOT_ENOUGH_MEMORY;
}
REXAPI void WINAPI rex_DsRoleFreeMemory(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }

REXAPI LONG WINAPI rex_NetGetAadJoinInformation(LPCWSTR tenant, void **info) { (void)tenant; if (!info) return (LONG)0x80070057L; *info = NULL; return 0; }
REXAPI void WINAPI rex_NetFreeAadJoinInformation(void *info) { (void)info; }
