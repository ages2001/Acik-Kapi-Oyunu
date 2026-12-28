/*
 * shimapi56.c - RetroExtender shim: Windows 8 package / app-container
 *               queries, GetSystemTimes, AcquireCredentialsHandleA
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Asked by Electron 25 programs (Visual Studio Code 1.83, the last 32-bit
 * VS Code) and their helpers:
 *   GetPackageFamilyName / GetPackageFullName / GetCurrentPackageFullName /
 *   GetCurrentPackageFamilyName / GetCurrentPackageId /
 *   GetCurrentApplicationUserModelId: what the program's package says
 *   (shimapi420.c), APPMODEL_ERROR_NO_PACKAGE for a program without one,
 *   as on Windows 8 and later;
 *   CreateAppContainerProfile / DeriveAppContainerSidFromAppContainerName /
 *   DeleteAppContainerProfile / GetAppContainerFolderPath: there are no app
 *   containers before Windows 8: HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
 *   GetSystemTimes (XP SP1): idle, kernel and user time of all processors
 *   from NtQuerySystemInformation(SystemProcessorPerformanceInformation) on
 *   Windows NT; Windows 9x keeps no such times (ERROR_NOT_SUPPORTED);
 *   AcquireCredentialsHandleA: the system's, else SEC_E_SECPKG_NOT_FOUND
 *   (no security packages on NT 3.1), as AcquireCredentialsHandleW.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI
static FARPROC host56(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll), self = GetModuleHandleA("REXSHIM.DLL");
    FARPROC f; MEMORY_BASIC_INFORMATION mi; DWORD e = GetLastError();
    if (!m) m = rexsh_host_lib(dll);
    f = m ? GetProcAddress(m, fn) : NULL;
    SetLastError(e);
    if (f && self && VirtualQuery((LPCVOID)f, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) return NULL;
    return f;
}
#define NOPKG56 15700L                                 /* APPMODEL_ERROR_NO_PACKAGE */
const void *rexsh_package(void);
LONG rexsh_pkg_text(int what, UINT32 *len, PWSTR out); LONG rexsh_pkg_id(UINT32 *len, BYTE *buf);          /* shimapi420.c: this program's package */
static int me56(HANDLE p) { return p == GetCurrentProcess(); }

REXAPI LONG WINAPI rex_GetPackageFamilyName(HANDLE proc, UINT32 *len, PWSTR name)
{
    typedef LONG (WINAPI *P)(HANDLE, UINT32 *, PWSTR);
    P h = (P)host56("KERNEL32.DLL", "GetPackageFamilyName");
    if (h) return h(proc, len, name);
    if (!len) return ERROR_INVALID_PARAMETER;
    if (me56(proc)) return rexsh_pkg_text(1, len, name);
    *len = 0;
    return NOPKG56;
}
REXAPI LONG WINAPI rex_GetPackageFullName(HANDLE proc, UINT32 *len, PWSTR name)
{
    typedef LONG (WINAPI *P)(HANDLE, UINT32 *, PWSTR);
    P h = (P)host56("KERNEL32.DLL", "GetPackageFullName");
    if (h) return h(proc, len, name);
    if (!len) return ERROR_INVALID_PARAMETER;
    if (me56(proc)) return rexsh_pkg_text(0, len, name);
    *len = 0;
    return NOPKG56;
}
REXAPI LONG WINAPI rex_GetCurrentPackageFullName(UINT32 *len, PWSTR name)
{
    typedef LONG (WINAPI *P)(UINT32 *, PWSTR);
    P h = rexsh_package() ? NULL : (P)host56("KERNEL32.DLL", "GetCurrentPackageFullName");
    if (h) return h(len, name);
    if (!len) return ERROR_INVALID_PARAMETER;
    return rexsh_pkg_text(0, len, name);
}
REXAPI LONG WINAPI rex_GetCurrentPackageFamilyName(UINT32 *len, PWSTR name)
{
    typedef LONG (WINAPI *P)(UINT32 *, PWSTR);
    P h = rexsh_package() ? NULL : (P)host56("KERNEL32.DLL", "GetCurrentPackageFamilyName");
    if (h) return h(len, name);
    if (!len) return ERROR_INVALID_PARAMETER;
    return rexsh_pkg_text(1, len, name);
}
REXAPI LONG WINAPI rex_GetCurrentPackageId(UINT32 *len, BYTE *buf)
{
    typedef LONG (WINAPI *P)(UINT32 *, BYTE *);
    P h = rexsh_package() ? NULL : (P)host56("KERNEL32.DLL", "GetCurrentPackageId");
    if (h) return h(len, buf);
    if (!len) return ERROR_INVALID_PARAMETER;
    return rexsh_pkg_id(len, buf);
}
REXAPI LONG WINAPI rex_GetCurrentApplicationUserModelId(UINT32 *len, PWSTR id)
{
    typedef LONG (WINAPI *P)(UINT32 *, PWSTR);
    P h = rexsh_package() ? NULL : (P)host56("KERNEL32.DLL", "GetCurrentApplicationUserModelId");
    if (h) return h(len, id);
    if (!len) return ERROR_INVALID_PARAMETER;
    return rexsh_pkg_text(2, len, id);
}

#define NOAC56 ((HRESULT)0x80070032L)                  /* HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED) */
REXAPI HRESULT WINAPI rex_CreateAppContainerProfile(PCWSTR name, PCWSTR disp, PCWSTR desc, void *caps, DWORD n, PSID *sid)
{
    typedef HRESULT (WINAPI *P)(PCWSTR, PCWSTR, PCWSTR, void *, DWORD, PSID *);
    P h = (P)host56("USERENV.DLL", "CreateAppContainerProfile");
    if (h) return h(name, disp, desc, caps, n, sid);
    if (sid) *sid = NULL;
    return NOAC56;
}
REXAPI HRESULT WINAPI rex_DeriveAppContainerSidFromAppContainerName(PCWSTR name, PSID *sid)
{
    typedef HRESULT (WINAPI *P)(PCWSTR, PSID *);
    P h = (P)host56("USERENV.DLL", "DeriveAppContainerSidFromAppContainerName");
    if (h) return h(name, sid);
    if (sid) *sid = NULL;
    return NOAC56;
}
REXAPI HRESULT WINAPI rex_DeleteAppContainerProfile(PCWSTR name)
{
    typedef HRESULT (WINAPI *P)(PCWSTR);
    P h = (P)host56("USERENV.DLL", "DeleteAppContainerProfile");
    if (h) return h(name);
    return NOAC56;
}
REXAPI HRESULT WINAPI rex_GetAppContainerFolderPath(PCWSTR sid, PWSTR *path)
{
    typedef HRESULT (WINAPI *P)(PCWSTR, PWSTR *);
    P h = (P)host56("USERENV.DLL", "GetAppContainerFolderPath");
    if (h) return h(sid, path);
    if (path) *path = NULL;
    return NOAC56;
}

typedef struct { LARGE_INTEGER idle, kernel, user, dpc, intr; ULONG count; } P56;   /* SYSTEM_PROCESSOR_PERFORMANCE_INFORMATION */
LONG WINAPI rex_NtQuerySystemInformation(int cls, PVOID buf, ULONG len, PULONG ret);      /* shimapi29.c */
REXAPI BOOL WINAPI rex_GetSystemTimes(FILETIME *idle, FILETIME *kern, FILETIME *user)
{
    typedef BOOL (WINAPI *P)(FILETIME *, FILETIME *, FILETIME *);
    typedef LONG (WINAPI *Q)(int, PVOID, ULONG, PULONG);
    P h = (P)host56("KERNEL32.DLL", "GetSystemTimes");
    Q q; P56 buf[32]; ULONG got = 0, n, k; ULONGLONG ti = 0, tk = 0, tu = 0;
    if (h) return h(idle, kern, user);
    if (GetVersion() & 0x80000000UL) { SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }
    q = (Q)rex_NtQuerySystemInformation;                   /* (the class came with NT 3.5: shimapi216.c) */
    if (!q || q(8 /* SystemProcessorPerformanceInformation */, buf, sizeof(P56) * 32, &got) < 0 || got < sizeof(LARGE_INTEGER) * 3) {
        SetLastError(ERROR_NOT_SUPPORTED); return FALSE;
    }
    /* NT 3.x returns the shorter form (idle, kernel, user): take its own record size */
    n = got / sizeof(P56) ? got / sizeof(P56) : 1;
    for (k = 0; k < n && k < 32; k++) {
        ti += (ULONGLONG)buf[k].idle.QuadPart;
        tk += (ULONGLONG)buf[k].kernel.QuadPart;       /* kernel time includes idle time, as GetSystemTimes reports it */
        tu += (ULONGLONG)buf[k].user.QuadPart;
    }
    if (idle) { idle->dwLowDateTime = (DWORD)ti; idle->dwHighDateTime = (DWORD)(ti >> 32); }
    if (kern) { kern->dwLowDateTime = (DWORD)tk; kern->dwHighDateTime = (DWORD)(tk >> 32); }
    if (user) { user->dwLowDateTime = (DWORD)tu; user->dwHighDateTime = (DWORD)(tu >> 32); }
    return TRUE;
}

REXAPI LONG WINAPI rex_AcquireCredentialsHandleA(LPSTR pr, LPSTR pkg, ULONG use, PVOID luid, PVOID auth,
                                                  PVOID getkey, PVOID arg, PVOID cred, PVOID exp)
{
    typedef LONG (WINAPI *P)(LPSTR, LPSTR, ULONG, PVOID, PVOID, PVOID, PVOID, PVOID, PVOID);
    P h = (P)host56("SECUR32.DLL", "AcquireCredentialsHandleA");
    if (!h) h = (P)host56("SECURITY.DLL", "AcquireCredentialsHandleA");
    if (h) return h(pr, pkg, use, luid, auth, getkey, arg, cred, exp);
    return (LONG)0x80090305L;                          /* SEC_E_SECPKG_NOT_FOUND */
}
