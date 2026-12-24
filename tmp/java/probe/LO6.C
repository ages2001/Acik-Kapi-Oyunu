#include <windows.h>
#include <winsock.h>
#include <stdio.h>
/* how does this Winsock 1.1 treat 127.0.0.6? */
static FILE *f;
static SOCKET lis(unsigned long a, unsigned short p, const char *t)
{
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0); struct sockaddr_in i; int n = sizeof i, r;
    memset(&i, 0, sizeof i); i.sin_family = AF_INET; i.sin_addr.s_addr = htonl(a); i.sin_port = htons(p);
    r = bind(s, (struct sockaddr *)&i, sizeof i); fprintf(f, "%s bind %08lx:%u -> %d err %d", t, a, p, r, r ? WSAGetLastError() : 0);
    r = listen(s, 5); fprintf(f, " listen %d err %d", r, r ? WSAGetLastError() : 0);
    getsockname(s, (struct sockaddr *)&i, &n); fprintf(f, " name %s:%u\n", inet_ntoa(i.sin_addr), ntohs(i.sin_port)); fflush(f);
    return s;
}
static unsigned short port(SOCKET s) { struct sockaddr_in i; int n = sizeof i; getsockname(s, (struct sockaddr *)&i, &n); return ntohs(i.sin_port); }
static void con(SOCKET l, unsigned long a, unsigned short p, const char *t)
{
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0), c; struct sockaddr_in i; int n = sizeof i, r; fd_set fs; struct timeval tv;
    memset(&i, 0, sizeof i); i.sin_family = AF_INET; i.sin_addr.s_addr = htonl(a); i.sin_port = htons(p);
    r = connect(s, (struct sockaddr *)&i, sizeof i); fprintf(f, "%s connect %08lx:%u -> %d err %d", t, a, p, r, r ? WSAGetLastError() : 0);
    if (!r) {
        FD_ZERO(&fs); FD_SET(l, &fs); tv.tv_sec = 2; tv.tv_usec = 0; r = select(0, &fs, NULL, NULL, &tv); fprintf(f, " select %d", r);
        if (r > 0) { n = sizeof i; c = accept(l, (struct sockaddr *)&i, &n); fprintf(f, " accepted from %s:%u", inet_ntoa(i.sin_addr), ntohs(i.sin_port)); n = sizeof i; getsockname(c, (struct sockaddr *)&i, &n); fprintf(f, " at %s:%u", inet_ntoa(i.sin_addr), ntohs(i.sin_port)); closesocket(c); }
        n = sizeof i; getpeername(s, (struct sockaddr *)&i, &n); fprintf(f, " peer %s", inet_ntoa(i.sin_addr)); n = sizeof i; getsockname(s, (struct sockaddr *)&i, &n); fprintf(f, " self %s:%u", inet_ntoa(i.sin_addr), ntohs(i.sin_port));
    }
    fprintf(f, "\n"); fflush(f); closesocket(s);
}
int main(void)
{
    WSADATA w; SOCKET a, b, c, d; f = fopen("D:\\JT\\LO6.TXT", "w"); fprintf(f, "startup %d\n", WSAStartup(0x101, &w)); fprintf(f, "%s | %s\n", w.szDescription, w.szSystemStatus);
    a = lis(0, 0, "any"); con(a, 0x7f000001, port(a), "any<-.1"); con(a, 0x7f000006, port(a), "any<-.6"); con(a, 0x0a00020f, port(a), "any<-own");
    b = lis(0x7f000006, port(a), "loop6 same port"); if (port(b)) con(b, 0x7f000006, port(b), "loop6<-.6");
    c = lis(0x7f000001, port(a), "loop1 same port"); if (port(c)) con(c, 0x7f000001, port(c), "loop1<-.1");
    d = lis(0x7f000006, 0, "loop6"); con(d, 0x7f000006, port(d), "loop6<-.6"); con(d, 0x7f000001, port(d), "loop6<-.1");
    fclose(f); return 0;
}
