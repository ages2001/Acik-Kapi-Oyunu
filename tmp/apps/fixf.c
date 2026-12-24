#include <windows.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    HKEY k; char n[128], v[260], o[260]; DWORD i, a, b, t; int c = 0, f = 0;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Fonts", 0, KEY_ALL_ACCESS, &k)) { printf("no key\n"); return 1; }
    for (i = 0; ; i++) { char *p; a = 128; b = 260; if (RegEnumValueA(k, i, n, &a, NULL, &t, (LPBYTE)v, &b)) break; if ((p = strstr(v, "\\FONTS\\")) == NULL) continue;
        *p = 0; sprintf(o, "%s\\SYSTEM\\%s", v, p + 7); if (GetFileAttributesA(o) == 0xFFFFFFFF) { f++; continue; } RegSetValueExA(k, n, 0, REG_SZ, (LPBYTE)o, strlen(o) + 1); c++; }
    RegCloseKey(k); printf("%d corrected, %d without a file, of %lu\n", c, f, i); return 0;
}
