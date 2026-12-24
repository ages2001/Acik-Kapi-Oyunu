/* secsvc: a new service and its rights by name through REXSHIM (argument: which REXSHIM.DLL) */
#include <windows.h>
#include <winsvc.h>
#include <stdio.h>
typedef DWORD (WINAPI *GN)(LPCWSTR, int, DWORD, PSID *, PSID *, PACL *, PACL *, PVOID *);
int main(int ac, char **av)
{
    HMODULE m = LoadLibraryA(ac > 1 ? av[1] : "A:\\REXSHIM.DLL"); GN gn = (GN)GetProcAddress(m, "GetNamedSecurityInfoW"); SC_HANDLE sc, s; DWORD e, n; PACL d = NULL; PVOID sd = NULL; BYTE b[2000]; int i;
    printf("shim %p err %lu fn %p\n", m, m ? 0 : GetLastError(), gn);
    sc = OpenSCManagerW(NULL, NULL, SC_MANAGER_ALL_ACCESS); printf("scm %p err %lu\n", sc, sc ? 0 : GetLastError());
    s = CreateServiceW(sc, L"rexose", L"Rex Source Engine", SERVICE_ALL_ACCESS, SERVICE_WIN32_OWN_PROCESS, SERVICE_DEMAND_START, SERVICE_ERROR_NORMAL, L"C:\\WINNT31\\SYSTEM32\\CLIPSRV.EXE", NULL, NULL, NULL, NULL, NULL); printf("create %p err %lu\n", s, s ? 0 : GetLastError());
    SetLastError(777); n = 0; i = QueryServiceObjectSecurity(s, DACL_SECURITY_INFORMATION, (PSECURITY_DESCRIPTOR)b, 20, &n); printf("query with 20 bytes: %d err %lu need %lu\n", i, GetLastError(), n);
    SetLastError(777); n = 0; i = QueryServiceObjectSecurity(s, DACL_SECURITY_INFORMATION, (PSECURITY_DESCRIPTOR)b, 2000, &n); printf("query with 2000: %d err %lu need %lu\n", i, GetLastError(), n);
    if (s) CloseServiceHandle(s);
    for (i = 0; i < 2; i++) { SetLastError(778); e = gn(i ? L"ClipSrv" : L"rexose", 2, DACL_SECURITY_INFORMATION, NULL, NULL, &d, NULL, &sd); printf("%s: get %lu, acl %p, last error %lu\n", i ? "ClipSrv" : "rexose", e, d, GetLastError()); }
    s = OpenServiceW(sc, L"rexose", READ_CONTROL); printf("open READ_CONTROL %p err %lu\n", s, s ? 0 : GetLastError()); if (s) CloseServiceHandle(s);
    s = OpenServiceW(sc, L"rexose", DELETE); if (s) { printf("delete %d\n", DeleteService(s)); CloseServiceHandle(s); }
    { char p[MAX_PATH]; GetModuleFileNameA(m, p, MAX_PATH); printf("%s\n", p); }
    fflush(stdout); ExitProcess(0); return 0;
}
