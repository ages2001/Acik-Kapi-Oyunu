/* vidw.c - size of the screen for WINVBE on NT 3.1: VIDW X Y BPP; VIDW 0 0 0 = the VGA driver again (test tool of the games worker) */
#include <windows.h>
#include <stdlib.h>
static void dw(const char *k, const char *n, DWORD v) { HKEY h; char p[160]; lstrcpyA(p, "SYSTEM\\CurrentControlSet\\Services\\"); lstrcatA(p, k); if (!RegOpenKeyExA(HKEY_LOCAL_MACHINE, p, 0, KEY_ALL_ACCESS, &h)) { RegSetValueExA(h, n, 0, REG_DWORD, (BYTE *)&v, 4); RegFlushKey(h); RegCloseKey(h); } else MessageBoxA(0, p, "no such key", 0); }
int WINAPI WinMain(HINSTANCE h, HINSTANCE p, LPSTR c, int s)
{
    char *q = c; DWORD x = strtoul(q, &q, 10), y = strtoul(q, &q, 10), b = strtoul(q, &q, 10);
    if (!x) { dw("winvbe", "Start", 4); MessageBoxA(0, "WINVBE is off", "VIDW", 0); return 0; }
    dw("winvbe", "Start", 1); dw("winvbe\\Device0", "DefaultSettings.XResolution", x); dw("winvbe\\Device0", "DefaultSettings.YResolution", y); dw("winvbe\\Device0", "DefaultSettings.BitsPerPel", b);
    MessageBoxA(0, "set", "VIDW", 0); return 0;
}
