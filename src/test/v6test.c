/*
 * v6test.c - guest probe: IPv6 sockets (on systems without IPv6: REXSHIM's, shimapi260.c)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   V6TEST OUT
 *
 * Everything on this computer: the IPV6_V6ONLY switch, a dual-stack listener
 * reached from IPv4 and from IPv6, an IPv6-only and an IPv4 listener on one
 * port, datagrams, AcceptEx / ConnectEx, addresses as text, the errors for
 * addresses no network leads to.  The expected values are those of Windows 7
 * without an IPv6 network.  Run it with REXLDR (WS2_32 is imported).
 */
#include <winsock2.h>
#include <windows.h>
#include <stdio.h>
#include <string.h>

static FILE *out; static int bad, good;
static void check(int ok, const char *f, ...)
{
    char b[500]; va_list a;
    va_start(a, f); vsprintf(b, f, a); va_end(a);
    if (ok) good++; else bad++;
    printf("%-6s %s\n", ok ? "ok" : "FAILED", b);
    if (out) { fprintf(out, "%-6s %s\n", ok ? "ok" : "FAILED", b); fflush(out); }
}
typedef struct { short fam; unsigned short port; unsigned long flow; unsigned char a[16]; unsigned long scope; } S6;
typedef struct ai { int fl, fam, type, proto; size_t len; char *canon; struct sockaddr *a; struct ai *next; } AI;
typedef int (WINAPI *GAI)(const char *, const char *, const AI *, AI **);
typedef int (WINAPI *GNI)(const void *, int, char *, DWORD, char *, DWORD, int);
typedef BOOL (PASCAL *CEX)(SOCKET, const struct sockaddr *, int, PVOID, DWORD, LPDWORD, LPOVERLAPPED);
typedef BOOL (PASCAL *AEX)(SOCKET, SOCKET, PVOID, DWORD, DWORD, DWORD, LPDWORD, LPOVERLAPPED);
typedef void (PASCAL *GAS)(PVOID, DWORD, DWORD, DWORD, void **, int *, void **, int *);
static S6 mk(const char *t, unsigned short port)
{
    S6 s; unsigned a, b, c, d; memset(&s, 0, sizeof s); s.fam = 23; s.port = htons(port);
    if (!strcmp(t, "::1")) s.a[15] = 1;
    else if (sscanf(t, "::ffff:%u.%u.%u.%u", &a, &b, &c, &d) == 4) { s.a[10] = s.a[11] = 255; s.a[12] = (BYTE)a; s.a[13] = (BYTE)b; s.a[14] = (BYTE)c; s.a[15] = (BYTE)d; }
    else if (!strcmp(t, "2001:db8::1")) { s.a[0] = 0x20; s.a[1] = 1; s.a[2] = 0x0d; s.a[3] = 0xb8; s.a[15] = 1; }
    return s;
}
static const char *txt(const S6 *s)
{
    static char b[4][60]; static int k; char *o = b[k = (k + 1) & 3]; int i, z = 0;
    if (s->fam != 23) { wsprintfA(o, "family %d", s->fam); return o; }
    for (i = 0; i < 10; i++) z |= s->a[i];
    if (!z && s->a[10] == 255) wsprintfA(o, "::ffff:%u.%u.%u.%u", s->a[12], s->a[13], s->a[14], s->a[15]);
    else if (!z && !s->a[10] && !s->a[11] && !s->a[12] && !s->a[13] && !s->a[14]) lstrcpyA(o, s->a[15] == 1 ? "::1" : s->a[15] ? "?" : "::");
    else lstrcpyA(o, "?");
    return o;
}
static SOCKET s6(int type, int dual) { SOCKET s = WSASocketW(23, type, 0, NULL, 0, WSA_FLAG_OVERLAPPED); int v = 0; if (dual && s != INVALID_SOCKET) setsockopt(s, 41, 27, (char *)&v, 4); return s; }
static int nm(int (PASCAL *f)(SOCKET, struct sockaddr *, int *), SOCKET s, S6 *a) { int n = sizeof *a; memset(a, 0, sizeof *a); return f(s, (struct sockaddr *)a, &n) ? -1 : n; }
static unsigned short port6(SOCKET s) { S6 a; nm(getsockname, s, &a); return ntohs(a.port); }
static SOCKET to4s(unsigned short p, const char *ip) { SOCKET s = socket(AF_INET, SOCK_STREAM, 0); struct sockaddr_in i; memset(&i, 0, sizeof i); i.sin_family = AF_INET; i.sin_port = htons(p); i.sin_addr.s_addr = inet_addr(ip); if (connect(s, (struct sockaddr *)&i, sizeof i)) { closesocket(s); return INVALID_SOCKET; } return s; }
static int wait_r(SOCKET s, int sec) { fd_set f; struct timeval t; FD_ZERO(&f); FD_SET(s, &f); t.tv_sec = sec; t.tv_usec = 0; return select(0, &f, NULL, NULL, &t); }

int main(int argc, char **argv)
{
    WSADATA w; SOCKET l, c, a, l4, u, v; S6 x, y, z; int r, n, e; struct sockaddr_in i4; char b[200]; unsigned short p; HMODULE ws;
    if (argc > 1) out = fopen(argv[1], "w");
    r = WSAStartup(MAKEWORD(2, 2), &w); check(!r, "WSAStartup 2.2: %d", r);
    c = s6(SOCK_STREAM, 0); check(c != INVALID_SOCKET, "socket(AF_INET6, SOCK_STREAM): error %d", c == INVALID_SOCKET ? WSAGetLastError() : 0);
    if (c == INVALID_SOCKET) goto end;
    n = 4; e = -1; r = getsockopt(c, 41, 27, (char *)&e, &n); check(!r && e == 1, "IPV6_V6ONLY is on in a new socket: %d %d", r, e);
    e = 0; r = setsockopt(c, 41, 27, (char *)&e, 4); n = 4; e = -1; getsockopt(c, 41, 27, (char *)&e, &n); check(!r && e == 0, "IPV6_V6ONLY switched off: %d %d", r, e); closesocket(c);
    /* a dual-stack listener */
    l = s6(SOCK_STREAM, 1); x = mk("::", 0); r = bind(l, (struct sockaddr *)&x, sizeof x); e = r ? WSAGetLastError() : 0; n = nm(getsockname, l, &y); p = ntohs(y.port);
    check(!r && n == 28 && !strcmp(txt(&y), "::") && p, "dual stack: bind(::) error %d, name %s port %u, %d bytes", e, txt(&y), p, n);
    r = listen(l, 5); check(!r, "listen: %d", r);
    a = to4s(p, "127.0.0.1"); n = sizeof x; c = accept(l, (struct sockaddr *)&x, &n); nm(getsockname, c, &y); nm(getpeername, c, &z);
    check(c != INVALID_SOCKET && n == 28 && !strcmp(txt(&x), "::ffff:127.0.0.1") && !strcmp(txt(&y), "::ffff:127.0.0.1") && !strcmp(txt(&z), txt(&x)) && z.port == x.port, "an IPv4 client: from %s, own name %s, peer %s", txt(&x), txt(&y), txt(&z));
    send(a, "hello", 5, 0); n = recv(c, b, 100, 0); check(n == 5 && !memcmp(b, "hello", 5), "data: %d bytes", n); closesocket(a); closesocket(c);
    a = s6(SOCK_STREAM, 1); x = mk("::1", p); r = connect(a, (struct sockaddr *)&x, sizeof x); e = r ? WSAGetLastError() : 0; n = sizeof x; c = r ? INVALID_SOCKET : accept(l, (struct sockaddr *)&x, &n);
    if (c != INVALID_SOCKET) { S6 o; nm(getsockname, c, &y); nm(getpeername, a, &z); nm(getsockname, a, &o); check(!strcmp(txt(&x), "::1") && !strcmp(txt(&y), "::1") && !strcmp(txt(&z), "::1") && !strcmp(txt(&o), "::1") && o.port == x.port, "::1 to ::1: from %s, at %s; the client: peer %s, own %s", txt(&x), txt(&y), txt(&z), txt(&o)); closesocket(c); } else check(0, "connect(::1): error %d", e);
    closesocket(a);
    a = s6(SOCK_STREAM, 1); x = mk("::ffff:127.0.0.1", p); r = connect(a, (struct sockaddr *)&x, sizeof x); e = r ? WSAGetLastError() : 0; n = sizeof x; c = r ? INVALID_SOCKET : accept(l, (struct sockaddr *)&x, &n); check(c != INVALID_SOCKET && !strcmp(txt(&x), "::ffff:127.0.0.1"), "to the IPv4 form: error %d, from %s", e, txt(&x)); closesocket(c); closesocket(a);
    a = s6(SOCK_STREAM, 1); x = mk("::", p); r = bind(a, (struct sockaddr *)&x, sizeof x); e = r ? WSAGetLastError() : 0; check(r && e == WSAEADDRINUSE, "the same port again: error %d", e); closesocket(a); closesocket(l);
    /* no IPv6 network */
    a = s6(SOCK_STREAM, 0); x = mk("2001:db8::1", 80); r = connect(a, (struct sockaddr *)&x, sizeof x); e = r ? WSAGetLastError() : 0; check(r && e == WSAENETUNREACH, "connect to 2001:db8::1: error %d", e);
    x = mk("::ffff:127.0.0.1", 80); r = connect(a, (struct sockaddr *)&x, sizeof x); e = r ? WSAGetLastError() : 0; check(r && e == WSAENETUNREACH, "IPv6 only, to the IPv4 form: error %d", e); closesocket(a);
    a = s6(SOCK_STREAM, 0); x = mk("2001:db8::1", 0); r = bind(a, (struct sockaddr *)&x, sizeof x); e = r ? WSAGetLastError() : 0; check(r && e == WSAEADDRNOTAVAIL, "bind to 2001:db8::1: error %d", e);
    memset(&i4, 0, sizeof i4); i4.sin_family = AF_INET; r = connect(a, (struct sockaddr *)&i4, sizeof i4); e = r ? WSAGetLastError() : 0; check(r && (e == WSAEAFNOSUPPORT || e == WSAEFAULT), "an IPv4 address in an IPv6 socket: error %d", e); closesocket(a);
    /* IPv6 only and IPv4 on one port, in both orders */
    for (r = 0; r < 2; r++) {
        int r4, r6; l4 = socket(AF_INET, SOCK_STREAM, 0); l = s6(SOCK_STREAM, 0); p = (unsigned short)(23000 + r); memset(&i4, 0, sizeof i4); i4.sin_family = AF_INET; i4.sin_port = htons(p); x = mk("::", p);
        if (r) { r6 = bind(l, (struct sockaddr *)&x, sizeof x); r4 = bind(l4, (struct sockaddr *)&i4, sizeof i4); } else { r4 = bind(l4, (struct sockaddr *)&i4, sizeof i4); r6 = bind(l, (struct sockaddr *)&x, sizeof x); }
        nm(getsockname, l, &y); check(!r4 && !r6 && !strcmp(txt(&y), "::"), "one port, %s first: IPv4 %d, IPv6 only %d, name %s", r ? "IPv6" : "IPv4", r4, r6, txt(&y)); listen(l, 5); listen(l4, 5);
        a = to4s(p, "127.0.0.1"); e = wait_r(l4, 3); n = wait_r(l, 0); check(e == 1 && n == 0, "   an IPv4 client comes to the IPv4 one: %d %d", e, n); closesocket(accept(l4, NULL, NULL)); closesocket(a);
        a = s6(SOCK_STREAM, 0); x = mk("::1", p); connect(a, (struct sockaddr *)&x, sizeof x); e = wait_r(l, 3); n = wait_r(l4, 0); check(e == 1 && n == 0, "   an IPv6 client to the IPv6 one: %d %d", e, n);
        if (e == 1) { n = sizeof z; c = accept(l, (struct sockaddr *)&z, &n); check(!strcmp(txt(&z), "::1"), "   from %s", txt(&z)); closesocket(c); } closesocket(a); closesocket(l); closesocket(l4);
    }
    /* datagrams */
    u = s6(SOCK_DGRAM, 1); x = mk("::", 0); r = bind(u, (struct sockaddr *)&x, sizeof x); p = port6(u); v = socket(AF_INET, SOCK_DGRAM, 0); memset(&i4, 0, sizeof i4); i4.sin_family = AF_INET; i4.sin_port = htons(p); i4.sin_addr.s_addr = inet_addr("127.0.0.1");
    r = sendto(v, "dgram", 5, 0, (struct sockaddr *)&i4, sizeof i4); n = sizeof x; memset(&x, 0, sizeof x); e = wait_r(u, 3) == 1 ? recvfrom(u, b, 100, 0, (struct sockaddr *)&x, &n) : -1; check(r == 5 && e == 5 && n == 28 && !strcmp(txt(&x), "::ffff:127.0.0.1"), "datagram from IPv4: %d bytes from %s", e, txt(&x));
    r = sendto(u, "back", 4, 0, (struct sockaddr *)&x, n); e = wait_r(v, 3) == 1 ? recv(v, b, 100, 0) : -1; check(r == 4 && e == 4, "   and the answer: %d %d", r, e); closesocket(v);
    v = s6(SOCK_DGRAM, 0); x = mk("::1", p); r = sendto(v, "six", 3, 0, (struct sockaddr *)&x, sizeof x); n = sizeof x; memset(&x, 0, sizeof x); e = wait_r(u, 3) == 1 ? recvfrom(u, b, 100, 0, (struct sockaddr *)&x, &n) : -1; check(r == 3 && e == 3, "datagram to ::1: %d bytes from %s", e, txt(&x));
    r = sendto(u, "back6", 5, 0, (struct sockaddr *)&x, n); e = wait_r(v, 3) == 1 ? recv(v, b, 100, 0) : -1; check(r == 5 && e == 5, "   and the answer: %d %d", r, e); closesocket(v); closesocket(u);
    /* the overlapped way: AcceptEx, ConnectEx */
    {
        GUID gc = { 0x25a207b9, 0xddf3, 0x4660, { 0x8e, 0xe9, 0x76, 0xe5, 0x8c, 0x74, 0x06, 0x3e } }, ga = { 0xb5367df1, 0xcbac, 0x11cf, { 0x95, 0xca, 0x00, 0x80, 0x5f, 0x48, 0xa1, 0x92 } }, gg = { 0xb5367df2, 0xcbac, 0x11cf, { 0x95, 0xca, 0x00, 0x80, 0x5f, 0x48, 0xa1, 0x92 } };
        CEX ce = NULL; AEX ae = NULL; GAS gs = NULL; DWORD g = 0; OVERLAPPED o1, o2; static char ab[128]; S6 *la, *ra; int ln, rn;
        l = s6(SOCK_STREAM, 1); x = mk("::", 0); bind(l, (struct sockaddr *)&x, sizeof x); listen(l, 5); p = port6(l); a = s6(SOCK_STREAM, 1); x = mk("::", 0); bind(a, (struct sockaddr *)&x, sizeof x); c = s6(SOCK_STREAM, 1);
        WSAIoctl(a, 0xC8000006, &gc, 16, &ce, sizeof ce, &g, NULL, NULL); WSAIoctl(a, 0xC8000006, &ga, 16, &ae, sizeof ae, &g, NULL, NULL); WSAIoctl(a, 0xC8000006, &gg, 16, &gs, sizeof gs, &g, NULL, NULL);
        memset(&o1, 0, sizeof o1); memset(&o2, 0, sizeof o2); o1.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL); o2.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
        if (ce && ae && gs) {
            ae(l, c, ab, 0, 44, 44, &g, &o1); x = mk("::ffff:127.0.0.1", p); ce(a, (struct sockaddr *)&x, sizeof x, NULL, 0, &g, &o2);
            r = WaitForSingleObject(o2.hEvent, 5000); e = WaitForSingleObject(o1.hEvent, 5000); gs(ab, 0, 44, 44, (void **)&la, &ln, (void **)&ra, &rn);
            check(!r && !e && ln == 28 && rn == 28 && !strcmp(txt(la), "::ffff:127.0.0.1") && !strcmp(txt(ra), "::ffff:127.0.0.1"), "ConnectEx %d, AcceptEx %d: %s <- %s (%d, %d bytes)", r, e, txt(la), txt(ra), ln, rn);
        } else check(0, "extension functions %p %p %p", ce, ae, gs);
        closesocket(a); closesocket(c); closesocket(l);
    }
    ws = GetModuleHandleA("WS2_32.DLL"); if (!ws) ws = LoadLibraryA("WS2_32.DLL");
    {
        GAI gai = (GAI)GetProcAddress(ws, "getaddrinfo"); GNI gni = (GNI)GetProcAddress(ws, "getnameinfo"); AI h, *q = NULL; char hn[100], sv[20];
        if (gai && gni) {
            memset(&h, 0, sizeof h); h.type = SOCK_STREAM; r = gai("::1", "80", &h, &q); check(!r && q->fam == 23 && q->len == 28 && !strcmp(txt((S6 *)q->a), "::1") && ntohs(((S6 *)q->a)->port) == 80, "getaddrinfo(\"::1\"): %d", r); if (!r) { hn[0] = 0; e = gni(q->a, (int)q->len, hn, 100, sv, 20, 2 | 8); check(!e && !strcmp(hn, "::1") && !strcmp(sv, "80"), "getnameinfo: %d %s %s", e, hn, sv); }
            h.fam = 23; h.fl = 1; r = gai(NULL, "81", &h, &q); check(!r && !strcmp(txt((S6 *)q->a), "::"), "getaddrinfo(NULL, AI_PASSIVE, AF_INET6): %d", r);
            h.fl = 0x800; r = gai("127.0.0.1", "82", &h, &q); check(!r && !strcmp(txt((S6 *)q->a), "::ffff:127.0.0.1"), "getaddrinfo(AI_V4MAPPED): %d", r);
        } else check(0, "no getaddrinfo");
        {   /* text */
            typedef INT (WINAPI *SA)(LPSTR, INT, LPVOID, LPSOCKADDR, LPINT); typedef INT (WINAPI *AS)(LPSOCKADDR, DWORD, LPVOID, LPSTR, LPDWORD); SA sa = (SA)GetProcAddress(ws, "WSAStringToAddressA"); AS as = (AS)GetProcAddress(ws, "WSAAddressToStringA"); DWORD k = sizeof hn; char t[40]; strcpy(t, "[fe80::1%3]:8080");
            n = sizeof x; r = sa ? sa(t, 23, NULL, (LPSOCKADDR)&x, &n) : -2; e = as && !r ? as((LPSOCKADDR)&x, n, NULL, hn, &k) : -2; check(!r && !e && x.scope == 3 && ntohs(x.port) == 8080 && !strcmp(hn, t), "WSAStringToAddress, WSAAddressToString: %d %d %s", r, e, r || e ? "" : hn);
        }
    }
    { static char pi[8000]; DWORD k = sizeof pi; r = WSAEnumProtocolsA(NULL, (LPWSAPROTOCOL_INFOA)pi, &k); for (e = n = 0; n < r; n++) if (((LPWSAPROTOCOL_INFOA)pi)[n].iAddressFamily == 23) e++; check(e >= 2, "protocols: %d, %d of them IPv6", r, e); }
end:
    check(1, "%d ok, %d failed", good, bad); if (out) fclose(out);
    return bad;
}
