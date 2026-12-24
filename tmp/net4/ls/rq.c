#include <windows.h>
#include <stdio.h>
int main(int c, char **v)
{
    HKEY k, s; char n[40]; static BYTE b[2000]; int i; LONG e = 0; FILE *f = fopen("D:\\RQ.TXT", "w"); DWORD d, t, z = 4, lim = 0;
    if (!RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Control", 0, KEY_READ, &k)) { RegQueryValueExA(k, "RegistrySizeLimit", 0, &t, (BYTE *)&lim, &z); RegCloseKey(k); }
    fprintf(f, "limit in the registry %lX\n", lim);
    RegCreateKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\RQTEST", 0, NULL, 0, KEY_ALL_ACCESS, NULL, &k, &d);
    for (i = 0; i < 12000; i++) {
        wsprintfA(n, "v%d", i); SetLastError(122); e = RegSetValueExA(k, n, 0, REG_BINARY, b, sizeof b);
        if (e) { fprintf(f, "value %d: %ld, last error %lu\n", i, e, GetLastError()); break; }
    }
    SetLastError(122); e = RegCreateKeyExA(k, "sub", 0, NULL, 0, KEY_ALL_ACCESS, NULL, &s, &d); fprintf(f, "%d values of 2000 bytes; a key: %ld, last error %lu\n", i, e, GetLastError());
    if (!e) { RegCloseKey(s); RegDeleteKeyA(k, "sub"); }
    while (--i >= 0) { wsprintfA(n, "v%d", i); RegDeleteValueA(k, n); }
    RegCloseKey(k); RegDeleteKeyA(HKEY_LOCAL_MACHINE, "SOFTWARE\\RQTEST");
    if (c > 1) { DWORD x = strtoul(v[1], 0, 16); if (!RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Control", 0, KEY_SET_VALUE, &k)) { e = RegSetValueExA(k, "RegistrySizeLimit", 0, REG_DWORD, (BYTE *)&x, 4); RegFlushKey(k); RegCloseKey(k); fprintf(f, "set %lX: %ld\n", x, e); } }
    fclose(f); return 0;
}
