#include <windows.h>
#include <stdio.h>
int main(int c, char **v)
{   /* DELSVC NAME [SHOW] : (my test VM) take a service's entry away */
    SC_HANDLE m = OpenSCManagerA(NULL, NULL, SC_MANAGER_ALL_ACCESS), s; BYTE b[2048]; DWORD n; SERVICE_STATUS st;
    if (c < 2) return 1;
    if (!m) { printf("no service manager: %lu\n", GetLastError()); return 1; }
    s = OpenServiceA(m, v[1], SERVICE_ALL_ACCESS);
    if (!s) { printf("%s: %lu\n", v[1], GetLastError()); return 1; }
    if (QueryServiceConfigA(s, (QUERY_SERVICE_CONFIGA *)b, sizeof b, &n)) printf("%s: %s\n", v[1], ((QUERY_SERVICE_CONFIGA *)b)->lpBinaryPathName);
    if (c > 2) return 0;
    ControlService(s, SERVICE_CONTROL_STOP, &st);
    printf("deleted: %d (%lu)\n", DeleteService(s), GetLastError());
    return 0;
}
