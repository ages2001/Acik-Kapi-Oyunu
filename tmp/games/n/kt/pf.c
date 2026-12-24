/* pf.c: the paging file of a test PC: pf "D:\\pagefile.sys 400" (after a restart), and what is committed now */
#include <windows.h>
#include <stdio.h>
#include <string.h>
int main(int c, char **v)
{
    HKEY k; char b[400]; DWORD n = sizeof b, ty = 0; LONG r = RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Memory Management", 0, KEY_ALL_ACCESS, &k); MEMORYSTATUS m;
    m.dwLength = sizeof m; GlobalMemoryStatus(&m); printf("memory %lu MB free %lu MB, commitment limit %lu MB, free %lu MB\n", m.dwTotalPhys >> 20, m.dwAvailPhys >> 20, m.dwTotalPageFile >> 20, m.dwAvailPageFile >> 20);
    if (r) { printf("key %ld\n", r); return 1; }
    r = RegQueryValueExA(k, "PagingFiles", NULL, &ty, (BYTE *)b, &n); printf("now (%ld, type %lu): %s\n", r, ty, b);
    if (c > 1) { memset(b, 0, sizeof b); strcpy(b, v[1]); r = RegSetValueExA(k, "PagingFiles", 0, REG_MULTI_SZ, (BYTE *)b, (DWORD)strlen(b) + 2); printf("set %ld: %s\n", r, b); }
    RegCloseKey(k); return 0;
}
