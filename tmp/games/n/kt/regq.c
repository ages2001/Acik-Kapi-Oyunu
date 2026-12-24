/* regq.c: regq OUT ROOT KEY : a key with its values, one level below too (ROOT: HKCU, HKLM, HKU) */
#include <windows.h>
#include <stdio.h>
static FILE *o;
static void show(HKEY p, const char *n, int d)
{
    HKEY k; char s[260]; DWORD i, c, t, l; BYTE v[1100]; LONG r = RegOpenKeyExA(p, n, 0, KEY_READ, &k);
    if (r) { fprintf(o, "%*s[%s]: error %ld\n", d * 2, "", n, r); return; }
    fprintf(o, "%*s[%s]\n", d * 2, "", n);
    for (i = 0; ; i++) { c = 260; l = 1099; if (RegEnumValueA(k, i, s, &c, NULL, &t, v, &l)) break; v[l] = 0; if (t == 1 || t == 2) fprintf(o, "%*s  %s = %s\n", d * 2, "", s, v); else fprintf(o, "%*s  %s = (%lu) %08lx\n", d * 2, "", s, t, *(DWORD *)v); }
    if (d < 2) for (i = 0; c = 260, !RegEnumKeyExA(k, i, s, &c, NULL, NULL, NULL, NULL); i++) show(k, s, d + 1);
    RegCloseKey(k);
}
int main(int c, char **v) { int i; o = fopen(v[1], "w"); for (i = 2; i + 1 < c; i += 2) show(!lstrcmpiA(v[i], "HKCU") ? HKEY_CURRENT_USER : !lstrcmpiA(v[i], "HKU") ? HKEY_USERS : HKEY_LOCAL_MACHINE, v[i + 1], 0); fclose(o); return 0; }
