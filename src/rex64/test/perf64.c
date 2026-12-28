/* RetroExtender - REX64: what a call into 32-bit Windows costs   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0 */
#include <windows.h>
static char b[200]; static HANDLE o;
static void say(const char *n, DWORD t, int k) { DWORD w; int l = 0, i; char q[12]; while (n[l]) b[l] = n[l], l++; while (l < 26) b[l++] = ' '; i = 0; t = t * 1000 / k; do q[i++] = '0' + t % 10; while (t /= 10); while (i) b[l++] = q[--i]; for (n = " microseconds each per 1000 calls ms\r\n"; *n; n++) b[l++] = *n; WriteFile(o, b, l, &w, 0); }
void start(void)
{
    int i; DWORD t; void *p; WCHAR w[4]; unsigned long long x = 1; o = GetStdHandle(STD_OUTPUT_HANDLE);
    t = GetTickCount(); for (i = 0; i < 20000; i++) GetCurrentDirectoryA(0, 0); say("GetCurrentDirectory", GetTickCount() - t, 20000);
    t = GetTickCount(); for (i = 0; i < 20000; i++) { p = HeapAlloc(GetProcessHeap(), 0, 64); HeapFree(GetProcessHeap(), 0, p); } say("HeapAlloc + HeapFree", GetTickCount() - t, 20000);
    t = GetTickCount(); for (i = 0; i < 20000; i++) MultiByteToWideChar(CP_ACP, 0, "a", 1, w, 4); say("MultiByteToWideChar", GetTickCount() - t, 20000);
    t = GetTickCount(); for (i = 0; i < 100000000; i++) x = x * 0x5851F42D4C957F2Dull + 1; say(x ? "100 million multiplications" : "", GetTickCount() - t, 1000);
    ExitProcess(0);
}
