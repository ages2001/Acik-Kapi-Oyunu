/*
 * shimapi335.c - RetroExtender shim, batch 335: what Windows XP's own programs ask for
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   SHRegGetValueA / W          (SHLWAPI) RegGetValue under its other name (WordPad)
 *   PrivCopyFileExW             (KERNEL32) CopyFileEx, as ULIB.DLL calls it (Registry Editor)
 *   SHTestTokenMembership       (SHELL32, 245) is the user in this group of the computer's own?
 *   SHTestTokenPrivilegeW       (SHELL32, 236) does the user have this right?
 *   SHGetUserDisplayName        (SHELL32, 241) the user's full name, else the account's
 *   CachedGetUserFromSid, CurrentDateTimeString      (UTILDLL) the columns of Task Manager's lists
 *   NtInitiatePowerAction       (NTDLL) sleep and power off through the power manager: there is none before Windows 2000,
 *                               refused
 *   NhGetInterfaceNameFromDeviceGuid   (IPHLPAPI) a connection's name in the Network folder: there is no such folder, refused;
 *                               the program shows the card's own name
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#ifndef REXAPI
#define REXAPI
#endif

LONG WINAPI rex_RegGetValueW(HKEY key, LPCWSTR sub, LPCWSTR val, DWORD flags, LPDWORD ptype, PVOID data, LPDWORD pcb);
LONG WINAPI rex_RegGetValueA(HKEY key, LPCSTR sub, LPCSTR val, DWORD flags, LPDWORD ptype, PVOID data, LPDWORD pcb);
BOOL WINAPI rex_CopyFileExW(LPCWSTR s, LPCWSTR d, PVOID prog, LPVOID data, LPBOOL cancel, DWORD fl);
BOOL WINAPI rex_CheckTokenMembership(HANDLE t, PSID sid, PBOOL is);

REXAPI LONG WINAPI rex_SHRegGetValueW(HKEY k, LPCWSTR sub, LPCWSTR val, DWORD fl, LPDWORD type, PVOID data, LPDWORD cb) { return rex_RegGetValueW(k, sub, val, fl, type, data, cb); }
REXAPI LONG WINAPI rex_SHRegGetValueA(HKEY k, LPCSTR sub, LPCSTR val, DWORD fl, LPDWORD type, PVOID data, LPDWORD cb) { return rex_RegGetValueA(k, sub, val, fl, type, data, cb); }
/* (its flags of its own say which attributes of the file go along) */
REXAPI BOOL WINAPI rex_PrivCopyFileExW(LPCWSTR s, LPCWSTR d, PVOID prog, LPVOID data, LPBOOL cancel, DWORD fl) { return rex_CopyFileExW(s, d, prog, data, cancel, fl & 0x0F); }

REXAPI BOOL WINAPI rex_SHTestTokenMembership(HANDLE tok, ULONG rid)
{
    SID_IDENTIFIER_AUTHORITY nt = { { 0, 0, 0, 0, 0, 5 } }; PSID s = NULL; BOOL is = FALSE;
    if (GetVersion() & 0x80000000UL) return TRUE;                                       /* Windows 9x has no groups: whoever is there may do everything */
    if (!AllocateAndInitializeSid(&nt, 2, 32 /* SECURITY_BUILTIN_DOMAIN_RID */, rid, 0, 0, 0, 0, 0, 0, &s)) return FALSE;
    if (!rex_CheckTokenMembership(tok, s, &is)) is = FALSE;
    FreeSid(s);
    return is;
}
static HANDLE token335(void)
{
    HANDLE t = NULL;
    if (!OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &t) && !OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t)) return NULL;
    return t;
}
REXAPI BOOL WINAPI rex_SHTestTokenPrivilegeW(HANDLE tok, LPCWSTR name)
{
    LUID id; HANDLE t = tok; DWORD n = 0, i; TOKEN_PRIVILEGES *p; BOOL has = FALSE;
    if (GetVersion() & 0x80000000UL) return TRUE;
    if (!name || !LookupPrivilegeValueW(NULL, name, &id) || (!t && !(t = token335()))) return FALSE;
    GetTokenInformation(t, TokenPrivileges, NULL, 0, &n);
    p = n ? (TOKEN_PRIVILEGES *)HeapAlloc(GetProcessHeap(), 0, n) : NULL;
    if (p && GetTokenInformation(t, TokenPrivileges, p, n, &n)) for (i = 0; i < p->PrivilegeCount && !has; i++) has = !memcmp(&p->Privileges[i].Luid, &id, sizeof id);
    if (p) HeapFree(GetProcessHeap(), 0, p);
    if (t != tok) CloseHandle(t);
    return has;
}
REXAPI HRESULT WINAPI rex_SHGetUserDisplayName(LPWSTR out, PULONG cch)
{
    typedef BOOL (WINAPI *P)(int, LPWSTR, PULONG); P f = (P)rexl_proc("SECUR32.DLL", "GetUserNameExW"); WCHAR b[260]; DWORD n = 260, k;
    if (!out || !cch) return (HRESULT)0x80070057L;
    b[0] = 0;
    if (!f || !f(3 /* NameDisplay */, b, &n) || !b[0]) {
        n = 260; if (GetVersion() & 0x80000000UL) { char a[260]; k = 260; a[0] = 0; GetUserNameA(a, &k); MultiByteToWideChar(CP_ACP, 0, a, -1, b, 260); } else if (!GetUserNameW(b, &n)) return HRESULT_FROM_WIN32(GetLastError());
    }
    k = (DWORD)lstrlenW(b) + 1; if (*cch < k) { *cch = k; return HRESULT_FROM_WIN32(ERROR_MORE_DATA); }
    memcpy(out, b, k * sizeof(WCHAR)); *cch = k; return S_OK;
}
/* the account's name behind a SID; asking a domain takes its time, and Task Manager asks for every process once a second */
REXAPI void WINAPI rex_CachedGetUserFromSid(PSID sid, PWCHAR out, PULONG cch)
{
    static struct { BYTE sid[68]; WCHAR name[40]; } c[16]; static LONG n; WCHAR nm[260], dom[260]; DWORD a = 260, b = 260, len; SID_NAME_USE use; int i, k;
    if (!out || !cch || !*cch) return;
    out[0] = 0; if (!sid || !IsValidSid(sid)) { *cch = 0; return; }
    len = GetLengthSid(sid);
    for (i = 0; i < (n < 16 ? n : 16); i++) if (len <= 68 && EqualSid(sid, c[i].sid)) { lstrcpyW(nm, c[i].name); break; }
    if (i == (n < 16 ? n : 16)) {
        nm[0] = 0; if (!LookupAccountSidW(NULL, sid, nm, &a, dom, &b, &use)) { nm[0] = '?'; nm[1] = 0; }
        if (len <= 68 && lstrlenW(nm) < 40 && (k = (int)InterlockedIncrement(&n) - 1) < 16) { lstrcpyW(c[k].name, nm); CopySid(68, c[k].sid, sid); }
    }
    k = lstrlenW(nm); if (k >= (int)*cch) k = (int)*cch - 1;
    memcpy(out, nm, (size_t)k * sizeof(WCHAR)); out[k] = 0; *cch = (ULONG)k;
}
REXAPI void WINAPI rex_CurrentDateTimeString(LPWSTR out)                                  /* (the date and the time, short forms) */
{
    SYSTEMTIME t; WCHAR a[80]; if (!out) return;
    GetLocalTime(&t); a[0] = 0; GetDateFormatW(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &t, NULL, a, 80); lstrcpyW(out, a); lstrcatW(out, L" ");
    a[0] = 0; GetTimeFormatW(LOCALE_USER_DEFAULT, TIME_NOSECONDS, &t, NULL, a, 80); lstrcatW(out, a);
}
REXAPI LONG WINAPI rex_NtInitiatePowerAction(int act, int min, ULONG fl, BOOLEAN async)
{
    typedef LONG (WINAPI *P)(int, int, ULONG, BOOLEAN); P f = (GetVersion() & 0x80000000UL) ? NULL : (P)rexl_proc("NTDLL.DLL", "NtInitiatePowerAction");
    return f ? f(act, min, fl, async) : (LONG)0xC00000BBL /* STATUS_NOT_SUPPORTED */;
}
REXAPI DWORD WINAPI rex_NhGetInterfaceNameFromDeviceGuid(const GUID *g, PWCHAR name, PULONG cb, BOOL cache, BOOL fresh)
{
    typedef DWORD (WINAPI *P)(const GUID *, PWCHAR, PULONG, BOOL, BOOL); P f = (P)rexl_proc("IPHLPAPI.DLL", "NhGetInterfaceNameFromDeviceGuid");
    return f ? f(g, name, cb, cache, fresh) : ERROR_NOT_SUPPORTED;
}
