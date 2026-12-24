/* rdel.c: rdel OUT KEY...: what is in HKCU\Software\KEY goes to OUT, then the key is deleted (my own test machine) */
#include <windows.h>
#include <stdio.h>
static FILE *o;
static void del(HKEY p, const char *n, int d)
{
    HKEY k; char s[260]; DWORD i, c, t, l; BYTE v[600];
    if (RegOpenKeyExA(p, n, 0, KEY_ALL_ACCESS, &k)) { fprintf(o, "%s: not there\n", n); return; }
    fprintf(o, "[%s]\n", n);
    for (i = 0; ; i++) { c = 260; l = 599; if (RegEnumValueA(k, i, s, &c, NULL, &t, v, &l)) break; v[l] = 0; if (t == 1) fprintf(o, "  %s = %s\n", s, v); else fprintf(o, "  %s = (%lu) %08lx\n", s, t, *(DWORD *)v); }
    while (c = 260, !RegEnumKeyExA(k, 0, s, &c, NULL, NULL, NULL, NULL)) { del(k, s, d + 1); if (++d > 500) break; }
    RegCloseKey(k); fprintf(o, "deleted: %ld\n", RegDeleteKeyA(p, n));
}
int main(int c, char **v) { HKEY k; o = fopen(v[1], "w"); if (!RegOpenKeyExA(HKEY_CURRENT_USER, "Software", 0, KEY_ALL_ACCESS, &k)) del(k, v[2], 0); fclose(o); return 0; }
