/*
 * regset.c - guest helper: write registry values from a batch file (NT 3.1 has no REG.EXE)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   REGSET KEY NAME VALUE [KEY NAME VALUE ...]
 *
 * KEY starts with HKCU\ or HKLM\; VALUE is text, or a number when it starts with "#".
 * The proxy for WinINet and URLMON, for example:
 *   REGSET "HKCU\Software\Microsoft\Windows\CurrentVersion\Internet Settings" ProxyEnable #1
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int c, char **v)
{
    int i;
    for (i = 1; i + 2 < c; i += 3) {
        HKEY r = !strncmp(v[i], "HKCU\\", 5) ? HKEY_CURRENT_USER : HKEY_LOCAL_MACHINE, h; DWORD d, n; LONG e;
        e = RegCreateKeyExA(r, v[i] + 5, 0, NULL, 0, KEY_WRITE, NULL, &h, &d);
        if (!e) { if (v[i + 2][0] == '#') { n = strtoul(v[i + 2] + 1, NULL, 0); e = RegSetValueExA(h, v[i + 1], 0, REG_DWORD, (BYTE *)&n, 4); } else e = RegSetValueExA(h, v[i + 1], 0, REG_SZ, (BYTE *)v[i + 2], lstrlenA(v[i + 2]) + 1); RegCloseKey(h); }
        printf("%s %s = %s: %ld\n", v[i], v[i + 1], v[i + 2], e);
    }
    return 0;
}
