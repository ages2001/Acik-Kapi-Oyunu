/* hosttst.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * GetHostNameW: the same name as gethostname, and its errors.  Run it through
 * REXLDR. */
#include <windows.h>
#include <winsock.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    WSADATA d; HMODULE m = LoadLibraryA("WS2_32.DLL"); int (WINAPI *g)(WCHAR *, int) = m ? (int (WINAPI *)(WCHAR *, int))GetProcAddress(m, "GetHostNameW") : NULL; WCHAR w[256]; char a[256], b[256]; int r, bad = 0, e;
    if (!g) { printf("no GetHostNameW\n"); return 1; }
#define IS(t, ok) (r = (ok), bad += !r, printf("  %-46s %s\n", t, r ? "right" : "WRONG"))
    r = g(w, 256); e = WSAGetLastError(); IS("before WSAStartup: -1, WSANOTINITIALISED", r == -1 && e == WSANOTINITIALISED);
    r = WSAStartup(0x0101, &d); printf("  WSAStartup: %d\n", r); if (r) return 1;
    a[0] = 0; r = gethostname(a, sizeof a); printf("  gethostname: %d \"%s\" (%d)\n", r, a, WSAGetLastError());
    w[0] = 0; r = g(w, 256); e = WSAGetLastError(); b[0] = 0; WideCharToMultiByte(CP_ACP, 0, w, -1, b, 256, NULL, NULL); printf("  GetHostNameW: %d \"%s\" (%d)\n", r, b, e); IS("the same name", r == 0 && !strcmp(a, b) && b[0]);
    r = g(w, (int)strlen(a)); e = WSAGetLastError(); IS("one character too short: WSAEFAULT", r == -1 && e == WSAEFAULT); r = g(w, (int)strlen(a) + 1); IS("just long enough", r == 0);
    r = g(NULL, 0); e = WSAGetLastError(); IS("no buffer: WSAEFAULT", r == -1 && e == WSAEFAULT);
    WSACleanup(); printf("%d wrong\n", bad); return bad;
}
