/* rc.c: RegConnectRegistry to this machine, by several names and keys */
#include <windows.h>
#include <stdio.h>
int main(void)
{
    FILE *o = fopen("D:\\RC.TXT", "w"); char me[40] = "\\\\"; DWORD n = 30; int i, j; static const HKEY k[4] = { HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE, HKEY_USERS, HKEY_CLASSES_ROOT }; static const char *kn[4] = { "HKCU", "HKLM", "HKU", "HKCR" };
    const char *m[4]; GetComputerNameA(me + 2, &n); m[0] = NULL; m[1] = ""; m[2] = me; m[3] = "\\\\NOSUCHPC";
    if (!o) o = stdout;
    for (i = 0; i < 3; i++) for (j = 0; j < 4; j++) { HKEY h = (HKEY)0x55, s = NULL; LONG r = RegConnectRegistryA(m[i], k[j], &h), q = r ? -1 : RegOpenKeyExA(h, j == 1 ? "SOFTWARE" : j == 0 ? "Software" : NULL, 0, KEY_READ, &s); fprintf(o, "%s %s: %ld, a key below: %ld, close %ld\n", i == 2 ? "own name" : m[i] ? "empty" : "NULL", kn[j], r, q, r ? -1L : RegCloseKey(h)); fflush(o); }
    fclose(o); return 0;
}
