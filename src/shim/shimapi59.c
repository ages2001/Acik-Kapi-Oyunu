/*
 * shimapi59.c - RetroExtender shim, batch 59: small differences of processes
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   kernel32  GetStartupInfoA GetStartupInfoW   Windows NT 3.x says "the standard handles are given"
 *             (STARTF_USESTDHANDLES) and leaves the three fields as they were - whatever the program's
 *             memory held (measured on NT 3.1 with Wine's process test)
 *             GetSystemRegistryQuota            Windows XP
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
#ifndef STARTF_USESTDHANDLES
#define STARTF_USESTDHANDLES 0x100
#endif

/* the handles CreateProcess was given: in the process's parameters, where the
 * system keeps them for GetStdHandle */
static int std59(HANDLE *h)
{
    typedef LONG (NTAPI *Q)(HANDLE, int, PVOID, ULONG, PULONG); Q q; struct { LONG st; BYTE *peb; ULONG_PTR x[4]; } b; BYTE *pp; int k = sizeof(void *) == 8 ? 0x20 : 0x18;
    if (GetVersion() & 0x80000000UL) return 0;
    q = (Q)rexl_proc("NTDLL.DLL", "NtQueryInformationProcess");
    if (!q || q(GetCurrentProcess(), 0, &b, sizeof b, NULL) < 0 || !b.peb) return 0;
    pp = *(BYTE **)(b.peb + (sizeof(void *) == 8 ? 0x20 : 0x10));
    if (!pp) return 0;
    memcpy(h, pp + k, 3 * sizeof *h);
    return 1;
}
REXAPI void WINAPI rex_GetStartupInfoA(LPSTARTUPINFOA s)
{
    HANDLE h[3];
    GetStartupInfoA(s);
    if (!(s->dwFlags & STARTF_USESTDHANDLES)) s->hStdInput = s->hStdOutput = s->hStdError = INVALID_HANDLE_VALUE;       /* (the narrow form says so; the wide one leaves them) */
    else if (std59(h)) { s->hStdInput = h[0]; s->hStdOutput = h[1]; s->hStdError = h[2]; }
}
REXAPI void WINAPI rex_GetStartupInfoW(LPSTARTUPINFOW s)
{
    HANDLE h[3];
    GetStartupInfoW(s);
    if ((s->dwFlags & STARTF_USESTDHANDLES) && std59(h)) { s->hStdInput = h[0]; s->hStdOutput = h[1]; s->hStdError = h[2]; }
}

/* How large the registry may grow and how large it is.  The limit is a value of
 * the registry itself (Control\RegistrySizeLimit; without one a quarter of the
 * paged pool); what is used, the hives as they lie on the disk. */
REXAPI BOOL WINAPI rex_GetSystemRegistryQuota(PDWORD allowed, PDWORD used)
{
    typedef BOOL (WINAPI *P)(PDWORD, PDWORD); P f = (P)rexl_proc("KERNEL32.DLL", "GetSystemRegistryQuota"); HKEY k; DWORD lim = 0, t, n = 4, sum = 0; char d[MAX_PATH]; WIN32_FIND_DATAA fd; HANDLE h; int l;
    if (f) return f(allowed, used);
    if (GetVersion() & 0x80000000UL) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Control", 0, KEY_READ, &k) == ERROR_SUCCESS) {
        if (RegQueryValueExA(k, "RegistrySizeLimit", NULL, &t, (BYTE *)&lim, &n) != ERROR_SUCCESS || t != REG_DWORD || n != 4) lim = 0;
        RegCloseKey(k);
    }
    if (lim < 4UL << 20) lim = 8UL << 20;                                      /* (a quarter of the 32 MB the oldest ones have for the pool; less than 4 MB counts as 4) */
    if (GetSystemDirectoryA(d, MAX_PATH - 20)) {
        lstrcatA(d, "\\CONFIG\\*.*"); h = FindFirstFileA(d, &fd);
        if (h != INVALID_HANDLE_VALUE) {
            do {                                                                /* a hive is a file without a type; its log and the event logs are none */
                for (l = 0; fd.cFileName[l] && fd.cFileName[l] != '.'; l++) ;
                if (!fd.cFileName[l] && !(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) sum += fd.nFileSizeLow;
            } while (FindNextFileA(h, &fd));
            FindClose(h);
        }
    }
    if (allowed) *allowed = lim;
    if (used) *used = sum;
    return TRUE;
}
