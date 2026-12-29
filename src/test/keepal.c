/* keepal.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * Keep-alive of TCP sockets: TCP_KEEPIDLE, TCP_KEEPINTVL and TCP_KEEPCNT
 * (Windows 10 1709), SIO_KEEPALIVE_VALS (Windows 2000), SO_KEEPALIVE.  Shows
 * what each answers and the values that hold afterwards; right or wrong is
 * only what no system may do.  Run it through REXLDR. */
#include <winsock2.h>
#include <windows.h>
#include <stdio.h>
static int bad;
static void is(const char *w, int ok, int v) { if (!ok) bad++; printf("  %-52s %d  %s\n", w, v, ok ? "right" : "WRONG"); fflush(stdout); }
static int get(SOCKET s, int lv, int o) { int v = -1, n = 4; return getsockopt(s, lv, o, (char *)&v, &n) ? -WSAGetLastError() : v; }
static int set(SOCKET s, int lv, int o, int v) { return setsockopt(s, lv, o, (char *)&v, 4) ? WSAGetLastError() : 0; }
int main(void)
{
    static const struct { int o, v; const char *n; } T[] = { { 3, 60, "TCP_KEEPIDLE 60" }, { 17, 2, "TCP_KEEPINTVL 2" }, { 16, 10, "TCP_KEEPCNT 10" } };
    WSADATA d; SOCKET s, u; int i, e, a; DWORD k[3], n = 0;
    WSAStartup(0x202, &d); s = WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP, NULL, 0, 1); u = WSASocketW(AF_INET, SOCK_DGRAM, IPPROTO_UDP, NULL, 0, 1);
    is("a TCP and a UDP socket", s != INVALID_SOCKET && u != INVALID_SOCKET, WSAGetLastError());
    is("SO_KEEPALIVE is off at first", get(s, 0xFFFF, 8) == 0, get(s, 0xFFFF, 8)); e = set(s, 0xFFFF, 8, 1); is("SO_KEEPALIVE on", !e && get(s, 0xFFFF, 8) != 0, e);
    for (i = 0; i < 3; i++) { a = get(s, 6, T[i].o); e = set(s, 6, T[i].o, T[i].v); printf("  %-20s before %d, answer %d, then %d\n", T[i].n, a, e, get(s, 6, T[i].o)); is("  its value can be read when it was taken", e || get(s, 6, T[i].o) > 0, e); }
    e = set(s, 6, 3, 0); is("a time of 0 is refused", e != 0, e); e = set(u, 6, 3, 60); is("a UDP socket refuses it", e != 0, e); e = set((SOCKET)0x7FF0, 6, 3, 60); is("no socket: WSAENOTSOCK", e == 10038, e);
    k[0] = 0; k[1] = k[2] = 0; e = WSAIoctl(s, 0x98000004UL, k, 12, NULL, 0, &n, NULL, NULL) ? WSAGetLastError() : 0; is("SIO_KEEPALIVE_VALS off", e || get(s, 0xFFFF, 8) == 0, e);
    k[0] = 1; k[1] = 60000; k[2] = 1000; e = WSAIoctl(s, 0x98000004UL, k, 12, NULL, 0, &n, NULL, NULL) ? WSAGetLastError() : 0; is("SIO_KEEPALIVE_VALS on, 60 s, 1 s", !e, e);
    closesocket(s); closesocket(u); printf("%d wrong\n", bad); WSACleanup(); return bad;
}
