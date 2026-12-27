/*
 * nettest.c - guest probe: is TCP/IP up, and does the proxy answer?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   NETTEST HOST PORT [URL]      e.g.  NETTEST 10.0.2.100 3128 http://example.com/
 *
 * Opens a Windows Sockets 1.1 connection (so it runs from NT 3.1 on), sends one
 * HTTP/1.0 request for URL (default "http://example.com/") and prints the first
 * bytes of the answer.  The same text goes to NETTEST.TXT in the current directory.
 */
#include <windows.h>
#include <winsock.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static FILE *out;

static void say(const char *fmt, ...)
{
    char b[1200];
    va_list a;
    va_start(a, fmt);
    vsprintf(b, fmt, a);
    va_end(a);
    fputs(b, stdout);
    if (out) { fputs(b, out); fflush(out); }
}

int main(int argc, char **argv)
{
    WSADATA w;
    SOCKET s;
    struct sockaddr_in a;
    struct hostent *h;
    char req[600], buf[700], name[100];
    const char *url = argc > 3 ? argv[3] : "http://example.com/";
    int n, total = 0, r;

    out = fopen("NETTEST.TXT", "w");
    if (argc < 3) { say("usage: NETTEST HOST PORT [URL]\n"); return 2; }
    r = WSAStartup(0x0101, &w);
    if (r) { say("WSAStartup failed: %d\n", r); return 1; }
    say("winsock %d.%d \"%s\"\n", LOBYTE(w.wVersion), HIBYTE(w.wVersion), w.szDescription);
    if (!gethostname(name, sizeof name)) {
        say("host name %s\n", name);
        h = gethostbyname(name);
        if (h && h->h_addr_list[0]) say("own address %s\n", inet_ntoa(*(struct in_addr *)h->h_addr_list[0]));
    }
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_port = htons((unsigned short)atoi(argv[2]));
    a.sin_addr.s_addr = inet_addr(argv[1]);
    if (a.sin_addr.s_addr == INADDR_NONE) {
        h = gethostbyname(argv[1]);
        if (!h) { say("cannot resolve %s: %d\n", argv[1], WSAGetLastError()); return 1; }
        memcpy(&a.sin_addr, h->h_addr_list[0], 4);
    }
    s = socket(AF_INET, SOCK_STREAM, 0);
    if (s == INVALID_SOCKET) { say("socket failed: %d\n", WSAGetLastError()); return 1; }
    if (connect(s, (struct sockaddr *)&a, sizeof a)) { say("connect to %s:%s failed: %d\n", argv[1], argv[2], WSAGetLastError()); return 1; }
    say("connected to %s:%s\n", argv[1], argv[2]);
    sprintf(req, "GET %.400s HTTP/1.0\r\nUser-Agent: RetroExtender-NETTEST\r\nAccept: */*\r\n\r\n", url);
    if (send(s, req, strlen(req), 0) < 0) { say("send failed: %d\n", WSAGetLastError()); return 1; }
    while ((n = recv(s, buf, sizeof buf - 1, 0)) > 0) {
        if (total < 600) { buf[n] = 0; say("%s", buf); }
        total += n;
    }
    say("\n-- %d bytes received\n", total);
    closesocket(s);
    WSACleanup();
    return total ? 0 : 1;
}
