/* vid.c - switch NT 3.1's own Cirrus display driver on: VID X Y BPP (test tool of the games worker) */
#include <windows.h>
#include <stdlib.h>
#include <string.h>
static void dw(HKEY k, const char *n, DWORD v) { RegSetValueExA(k, n, 0, REG_DWORD, (BYTE *)&v, 4); }
int WINAPI WinMain(HINSTANCE h, HINSTANCE p, LPSTR c, int s)
{
    HKEY k; char t[200]; LONG e; DWORD v = 0, n = 4, x, y, b; char *q = c;
    x = strtoul(q, &q, 10); y = strtoul(q, &q, 10); b = strtoul(q, &q, 10);
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Services\\cirrus", 0, KEY_ALL_ACCESS, &k);
    if (e) { wsprintfA(t, "key: error %ld", e); MessageBoxA(0, t, "VID", 0); return 1; }
    RegQueryValueExA(k, "Start", 0, 0, (BYTE *)&v, &n);
    dw(k, "Start", 1); dw(k, "Type", 1); dw(k, "ErrorControl", 0); RegCloseKey(k);
    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Services\\cirrus\\Device0", 0, KEY_ALL_ACCESS, &k);
    if (e) { wsprintfA(t, "device key: error %ld", e); MessageBoxA(0, t, "VID", 0); return 1; }
    dw(k, "DefaultSettings.BitsPerPel", b); dw(k, "DefaultSettings.XResolution", x); dw(k, "DefaultSettings.YResolution", y); RegFlushKey(k); RegCloseKey(k);
    wsprintfA(t, "Start was %lu, is 1. %lux%lux%lu", v, x, y, b); MessageBoxA(0, t, "VID", 0); return 0;
}
