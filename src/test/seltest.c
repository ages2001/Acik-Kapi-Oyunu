/*
 * seltest.c - guest probe: how many sockets select() really watches
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   SELTEST        writes SELTEST.TXT to the current directory
 *
 * A browser's network thread hands select() every socket it has - far more
 * than the 64 of the classic FD_SETSIZE on a page with many hosts.  The probe
 * makes N bound UDP sockets (always writable), asks select() about all of
 * them in one write set and reports how many come back, for growing N; then
 * the same with one TCP connection to itself placed last in a read set of N
 * sockets, to see whether a socket beyond some position is noticed at all.
 */
#define FD_SETSIZE 1024
#include <winsock.h>
#include <windows.h>
#include <stdio.h>
#include <string.h>

static FILE *out;
static void say(const char *fmt, ...)
{
    char b[400]; va_list a;
    va_start(a, fmt); vsprintf(b, fmt, a); va_end(a);
    fputs(b, stdout); if (out) { fputs(b, out); fflush(out); }
}

int main(void)
{
    static SOCKET s[1024]; static fd_set ws, rs; WSADATA wd; int n, i, made = 0, r, e;
    static const int steps[] = { 1, 32, 63, 64, 65, 100, 128, 200, 256, 400, 512 };
    struct timeval tv; struct sockaddr_in a; SOCKET lis, cli, srv; int al;
    out = fopen("SELTEST.TXT", "w");
    if (WSAStartup(0x0101, &wd)) { say("WSAStartup failed\n"); return 1; }
    say("GetVersion %08lX  winsock %d.%d max sockets %u\n", GetVersion(), LOBYTE(wd.wVersion), HIBYTE(wd.wVersion), wd.iMaxSockets);
    for (n = 0; n < (int)(sizeof steps / sizeof steps[0]); n++) {
        DWORD t0;
        while (made < steps[n]) {
            s[made] = socket(AF_INET, SOCK_DGRAM, 0);
            if (s[made] == INVALID_SOCKET) { say("socket %d: error %d\n", made, WSAGetLastError()); break; }
            memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            bind(s[made], (struct sockaddr *)&a, sizeof a);
            made++;
        }
        if (made < steps[n]) break;
        FD_ZERO(&ws);
        for (i = 0; i < made; i++) FD_SET(s[i], &ws);
        tv.tv_sec = 2; tv.tv_usec = 0;
        t0 = GetTickCount();
        r = select(0, NULL, &ws, NULL, &tv); e = WSAGetLastError();
        say("write set of %4d sockets: select = %d (error %d), set now holds %u, %lu ms\n", made, r, r < 0 ? e : 0, ws.fd_count, GetTickCount() - t0);
    }
    /* one readable TCP socket at the end of a large read set */
    lis = socket(AF_INET, SOCK_STREAM, 0);
    memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    bind(lis, (struct sockaddr *)&a, sizeof a); listen(lis, 1);
    al = sizeof a; getsockname(lis, (struct sockaddr *)&a, &al);
    cli = socket(AF_INET, SOCK_STREAM, 0);
    r = connect(cli, (struct sockaddr *)&a, sizeof a);
    al = sizeof a; srv = accept(lis, (struct sockaddr *)&a, &al);
    say("loopback TCP pair: connect %d (error %d), accepted %s\n", r, r ? WSAGetLastError() : 0, srv == INVALID_SOCKET ? "no" : "yes");
    if (srv != INVALID_SOCKET) {
        static const int pos[] = { 1, 63, 64, 65, 100, 200, 400 };
        send(cli, "x", 1, 0);
        Sleep(200);
        for (n = 0; n < (int)(sizeof pos / sizeof pos[0]); n++) {
            DWORD t0;
            if (pos[n] - 1 > made) break;
            FD_ZERO(&rs);
            for (i = 0; i < pos[n] - 1; i++) FD_SET(s[i], &rs);      /* idle UDP sockets first */
            FD_SET(srv, &rs);                                        /* the readable one last */
            tv.tv_sec = 3; tv.tv_usec = 0;
            t0 = GetTickCount();
            r = select(0, &rs, NULL, NULL, &tv); e = WSAGetLastError();
            say("readable socket at position %3d of the read set: select = %d (error %d), found %s, %lu ms\n",
                pos[n], r, r < 0 ? e : 0, (r > 0 && FD_ISSET(srv, &rs)) ? "yes" : "NO", GetTickCount() - t0);
        }
    }
    WSACleanup();
    if (out) fclose(out);
    return 0;
}
