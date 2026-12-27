/* setdw.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0: SETDW KEY NAME NUMBER - a DWORD under HKEY_LOCAL_MACHINE (test machines) */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
int main(int c, char **v)
{
    HKEY k; DWORD d, t = 0, n = sizeof d; LONG e;
    if (c < 3) return 1;
    if ((e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, v[1], 0, KEY_ALL_ACCESS, &k)) != 0) { printf("open %ld\n", e); return 1; }
    if (c > 3) { d = (DWORD)strtoul(v[3], 0, 0); e = RegSetValueExA(k, v[2], 0, REG_DWORD, (BYTE *)&d, sizeof d); printf("set %ld\n", e); }
    e = RegQueryValueExA(k, v[2], 0, &t, (BYTE *)&d, &n); printf("%s = %lu (%ld)\n", v[2], d, e);
    return 0;
}
