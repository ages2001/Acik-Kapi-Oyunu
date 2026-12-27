/*
 * ws2test.c - guest probe: Winsock 2 (on NT 3.x and Windows 95: REXSHIM's layer on Winsock 1.1, shimapi183.c)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   WS2TEST OUT
 *
 * Everything over 127.0.0.1: versions and protocols, receive time-outs, network
 * events, overlapped receives and sends with events, completion ports (also
 * with zero-byte receives, as libuv does), AcceptEx / ConnectEx, WSAPoll, UDP,
 * cancelling, MSG_WAITALL, select() with many sockets.  One line per check,
 * "ok" or "FAILED"; the same program on a current Windows (or Wine) says what
 * is right.  WS2_32 is imported by the program like by any other.
 */
#include <winsock2.h>
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef SO_PROTOCOL_INFOW
#define SO_PROTOCOL_INFOW 0x2005
#endif
#define SO_UPDATE_CONNECT_CONTEXT_ 0x7010
#define SO_UPDATE_ACCEPT_CONTEXT_  0x700B
static FILE *out; static int bad, good;
static void say(const char *f, ...)
{
    char b[600]; va_list a;
    va_start(a, f); vsprintf(b, f, a); va_end(a);
    fputs(b, stdout); if (out) { fputs(b, out); fflush(out); }
}
static void check(int ok, const char *f, ...)
{
    char b[500]; va_list a;
    va_start(a, f); vsprintf(b, f, a); va_end(a);
    if (ok) good++; else bad++;
    say("%-6s %s\n", ok ? "ok" : "FAILED", b);
}
static struct sockaddr_in la;                   /* the listener's address */
static SOCKET tcp(void) { return WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP, NULL, 0, WSA_FLAG_OVERLAPPED); }
static SOCKET listener(void)
{
    SOCKET l = tcp(); int n = sizeof la;
    memset(&la, 0, sizeof la); la.sin_family = AF_INET; la.sin_addr.s_addr = inet_addr("127.0.0.1");
    if (bind(l, (struct sockaddr *)&la, sizeof la) || getsockname(l, (struct sockaddr *)&la, &n) || listen(l, 20)) say("listener: error %d\n", WSAGetLastError());
    return l;
}
static void pair(SOCKET l, SOCKET *a, SOCKET *b)
{
    *a = tcp();
    if (connect(*a, (struct sockaddr *)&la, sizeof la)) say("connect: error %d\n", WSAGetLastError());
    *b = accept(l, NULL, NULL);
    if (*b == INVALID_SOCKET) say("accept: error %d\n", WSAGetLastError());
    /* no waiting for the other side's delayed acknowledgement between small sends */
    { int one = 1; setsockopt(*a, IPPROTO_TCP, TCP_NODELAY, (char *)&one, 4); setsockopt(*b, IPPROTO_TCP, TCP_NODELAY, (char *)&one, 4); }
}
static long netev(SOCKET s, HANDLE e, long want, DWORD ms, int *err, int bit)      /* wait until all of want was reported */
{
    long got = 0; WSANETWORKEVENTS ne; DWORD t = GetTickCount();
    while ((got & want) != want && GetTickCount() - t < ms) {
        if (WSAWaitForMultipleEvents(1, &e, FALSE, 200, FALSE) != WSA_WAIT_EVENT_0) continue;
        if (WSAEnumNetworkEvents(s, e, &ne)) { say("WSAEnumNetworkEvents: error %d\n", WSAGetLastError()); break; }
        got |= ne.lNetworkEvents;
        if (err && (ne.lNetworkEvents & (1 << bit))) *err = ne.iErrorCode[bit];
    }
    return got;
}

typedef BOOL (WINAPI *PCE)(SOCKET, const struct sockaddr *, int, PVOID, DWORD, LPDWORD, LPOVERLAPPED);
typedef BOOL (WINAPI *PAE)(SOCKET, SOCKET, PVOID, DWORD, DWORD, DWORD, LPDWORD, LPOVERLAPPED);
typedef void (WINAPI *PGA)(PVOID, DWORD, DWORD, DWORD, struct sockaddr **, LPINT, struct sockaddr **, LPINT);
static void *ext(SOCKET s, DWORD a, WORD b, WORD c, BYTE d0, BYTE d1, BYTE d2, BYTE d3, BYTE d4, BYTE d5, BYTE d6, BYTE d7)
{
    GUID g; void *f = NULL; DWORD n = 0;
    g.Data1 = a; g.Data2 = b; g.Data3 = c; g.Data4[0] = d0; g.Data4[1] = d1; g.Data4[2] = d2; g.Data4[3] = d3; g.Data4[4] = d4; g.Data4[5] = d5; g.Data4[6] = d6; g.Data4[7] = d7;
    if (WSAIoctl(s, 0xC8000006UL, &g, sizeof g, &f, sizeof f, &n, NULL, NULL)) return NULL;
    return f;
}
typedef struct { SOCKET fd; SHORT events, revents; } PF;
typedef int (WINAPI *PPOLL)(PF *, ULONG, INT);

static void events(SOCKET l)
{
    SOCKET a, b; HANDLE ea = WSACreateEvent(), eb = WSACreateEvent(), el = WSACreateEvent(); int r, e = -1; long g; char buf[100]; u_long v;
    say("- network events\n");
    check(WSAEventSelect(l, el, FD_ACCEPT) == 0, "WSAEventSelect on the listener");
    a = tcp();
    check(WSAEventSelect(a, ea, FD_CONNECT | FD_READ | FD_WRITE | FD_CLOSE) == 0, "WSAEventSelect on the client");
    r = connect(a, (struct sockaddr *)&la, sizeof la);
    check(r == -1 && WSAGetLastError() == WSAEWOULDBLOCK, "connect does not block: %d, error %d", r, WSAGetLastError());
    g = netev(a, ea, FD_CONNECT | FD_WRITE, 5000, &e, FD_CONNECT_BIT);
    check((g & (FD_CONNECT | FD_WRITE)) == (FD_CONNECT | FD_WRITE) && e == 0, "FD_CONNECT and FD_WRITE: events %lx, connect error %d", g, e);
    g = netev(l, el, FD_ACCEPT, 5000, NULL, 0);
    b = accept(l, NULL, NULL);
    check((g & FD_ACCEPT) && b != INVALID_SOCKET, "FD_ACCEPT, accept: events %lx, error %d", g, b == INVALID_SOCKET ? WSAGetLastError() : 0);
    WSAEventSelect(l, NULL, 0); v = 0; check(ioctlsocket(l, FIONBIO, &v) == 0, "the listener blocks again");
    check(WSAEventSelect(b, eb, FD_READ | FD_CLOSE) == 0, "WSAEventSelect on the accepted socket");
    v = 0; check(ioctlsocket(b, FIONBIO, &v) == -1 && WSAGetLastError() == WSAEINVAL, "FIONBIO 0 is refused while events are selected");
    check(recv(b, buf, 10, 0) == -1 && WSAGetLastError() == WSAEWOULDBLOCK, "recv without data: error %d", WSAGetLastError());
    send(a, "0123456789", 10, 0);
    g = netev(b, eb, FD_READ, 5000, NULL, 0);
    r = recv(b, buf, 4, 0);
    check((g & FD_READ) && r == 4, "FD_READ, 4 of 10 bytes: events %lx, %d", g, r);
    g = netev(b, eb, FD_READ, 5000, NULL, 0);
    r = recv(b, buf + 4, 90, 0);
    check((g & FD_READ) && r == 6 && !memcmp(buf, "0123456789", 10), "FD_READ again for the rest: events %lx, %d", g, r);
    closesocket(a);
    g = netev(b, eb, FD_CLOSE, 5000, NULL, 0);
    check((g & FD_CLOSE) && recv(b, buf, 10, 0) == 0, "FD_CLOSE, then recv = 0: events %lx", g);
    closesocket(b);
    a = tcp(); WSAEventSelect(a, ea, FD_CONNECT);
    { struct sockaddr_in x = la; x.sin_port = htons(1); e = -1; connect(a, (struct sockaddr *)&x, sizeof x); }
    { DWORD t = GetTickCount(); g = netev(a, ea, FD_CONNECT, 30000, &e, FD_CONNECT_BIT); say("(%lu ms)\n", GetTickCount() - t); }
    check((g & FD_CONNECT) && e == WSAECONNREFUSED, "nobody listens: FD_CONNECT with error %d", e);
    closesocket(a);
    WSACloseEvent(ea); WSACloseEvent(eb); WSACloseEvent(el);
}

static void overlapped(SOCKET l)
{
    SOCKET a, b; WSAOVERLAPPED o, o2; WSABUF w[2]; DWORD n, fl; int r, e; char buf[100], b2[100]; char *big, *got; DWORD tot, i; BOOL k;
    say("- overlapped operations\n");
    pair(l, &a, &b);
    memset(&o, 0, sizeof o); o.hEvent = WSACreateEvent(); memset(&o2, 0, sizeof o2); o2.hEvent = WSACreateEvent();
    memset(buf, 0, sizeof buf); memset(b2, 0, sizeof b2);
    w[0].buf = buf; w[0].len = 3; w[1].buf = b2; w[1].len = 90; fl = 0; n = 99;
    r = WSARecv(b, w, 2, &n, &fl, &o, NULL); e = WSAGetLastError();
    check(r == -1 && e == WSA_IO_PENDING, "WSARecv waits: %d, error %d", r, e);
    k = WSAGetOverlappedResult(b, &o, &n, FALSE, &fl); e = WSAGetLastError();
    check(!k && e == WSA_IO_INCOMPLETE, "not finished yet: error %d", e);
    send(a, "abcdefg", 7, 0);
    r = (int)WaitForSingleObject(o.hEvent, 5000); n = 0;
    k = WSAGetOverlappedResult(b, &o, &n, FALSE, &fl);
    check(!r && k && n == 7 && !strcmp(buf, "abc") && !strcmp(b2, "defg"), "completed into two buffers: %lu bytes, \"%s\" \"%s\"", n, buf, b2);
    send(a, "xy", 2, 0); Sleep(200); fl = 0; n = 0; memset(buf, 0, 10); w[0].len = 50;
    r = WSARecv(b, w, 1, &n, &fl, &o, NULL);
    check(r == 0 && n == 2 && WaitForSingleObject(o.hEvent, 0) == 0, "data is there: done at once (%d), %lu bytes, event set", r, n);
    /* two receives in order */
    fl = 0; w[0].len = 5; WSARecv(b, w, 1, NULL, &fl, &o, NULL); fl = 0; WSARecv(b, w + 1, 1, NULL, &fl, &o2, NULL);
    memset(buf, 0, 20); memset(b2, 0, 20);
    send(a, "12345", 5, 0); Sleep(100); send(a, "67890", 5, 0);
    WaitForSingleObject(o2.hEvent, 5000);
    check(!memcmp(buf, "12345", 5) && !memcmp(b2, "67890", 5), "two receives finish in their order: %.5s %.5s", buf, b2);
    /* a large send, read slowly */
    big = (char *)malloc(1000000); got = (char *)malloc(1000000);
    for (i = 0; i < 1000000; i++) big[i] = (char)(i * 7 + (i >> 8));
    w[0].buf = big; w[0].len = 1000000;
    r = WSASend(a, w, 1, &n, 0, &o, NULL); e = r ? WSAGetLastError() : 0;
    for (tot = 0; tot < 1000000; ) { r = recv(b, got + tot, 1000000 - tot > 9000 ? 9000 : (int)(1000000 - tot), 0); if (r <= 0) break; tot += r; }
    WaitForSingleObject(o.hEvent, 5000); n = 0; k = WSAGetOverlappedResult(a, &o, &n, FALSE, &fl);
    check(k && n == 1000000 && tot == 1000000 && !memcmp(big, got, 1000000), "1000000 bytes sent (first answer %d), %lu read, the same bytes", e, tot);
    free(big); free(got);
    /* cancel, close */
    w[0].buf = buf; w[0].len = 50; fl = 0; WSARecv(b, w, 1, &n, &fl, &o, NULL);
    CancelIo((HANDLE)b); r = (int)WaitForSingleObject(o.hEvent, 3000);
    k = WSAGetOverlappedResult(b, &o, &n, FALSE, &fl); e = WSAGetLastError();
    check(!r && !k && e == WSA_OPERATION_ABORTED, "CancelIo: error %d", e);
    fl = 0; WSARecv(b, w, 1, &n, &fl, &o, NULL); closesocket(a); r = (int)WaitForSingleObject(o.hEvent, 3000);
    k = WSAGetOverlappedResult(b, &o, &n, FALSE, &fl);
    check(!r && k && n == 0, "the other side closes: 0 bytes");
    closesocket(b);
    WSACloseEvent(o.hEvent); WSACloseEvent(o2.hEvent);
}

static int packet(HANDLE p, DWORD ms, DWORD *n, ULONG_PTR *key, LPOVERLAPPED *o, DWORD *e)
{
    BOOL r; *n = 0; *key = 0; *o = NULL;
    r = GetQueuedCompletionStatus(p, n, key, o, ms);
    *e = r ? 0 : GetLastError();
    return *o != NULL || r;
}
static void port(SOCKET l)
{
    SOCKET a, b, c, d; HANDLE p; WSAOVERLAPPED o1, o2, o3; WSABUF w; DWORD n, fl, e; ULONG_PTR key; LPOVERLAPPED o; int r; char buf[300], ab[300]; u_long nb = 1;
    PCE con; PAE acc; PGA adr; struct sockaddr_in any, *x, *y; struct sockaddr *sx, *sy; int lx, ly;
    say("- completion port\n");
    p = CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0, 0);
    pair(l, &a, &b); ioctlsocket(b, FIONBIO, &nb);
    check(p && CreateIoCompletionPort((HANDLE)b, p, 77, 0) == p, "a socket on the port: error %lu", GetLastError());
    memset(&o1, 0, sizeof o1); memset(&o2, 0, sizeof o2); memset(&o3, 0, sizeof o3);
    w.buf = buf; w.len = 0; fl = 0; r = WSARecv(b, &w, 1, &n, &fl, &o1, NULL);
    check(r == -1 && WSAGetLastError() == WSA_IO_PENDING, "zero-byte receive waits: %d, error %d", r, WSAGetLastError());
    check(!packet(p, 100, &n, &key, &o, &e) && e == WAIT_TIMEOUT, "nothing on the port yet: error %lu", e);
    send(a, "hello", 5, 0);
    r = packet(p, 5000, &n, &key, &o, &e);
    check(r && o == (LPOVERLAPPED)&o1 && key == 77 && n == 0 && !e, "its packet: %lu bytes, key %lu, error %lu", n, (DWORD)key, e);
    w.len = 100; fl = 0; r = WSARecv(b, &w, 1, &n, &fl, NULL, NULL);
    check(!r && n == 5 && !memcmp(buf, "hello", 5), "then WSARecv without OVERLAPPED: %lu bytes", n);
    fl = 0; r = WSARecv(b, &w, 1, &n, &fl, NULL, NULL);
    check(r == -1 && WSAGetLastError() == WSAEWOULDBLOCK, "... and again: error %d", WSAGetLastError());
    w.buf = "answer"; w.len = 6; r = WSASend(b, &w, 1, &n, 0, &o2, NULL);
    check(packet(p, 5000, &n, &key, &o, &e) && o == (LPOVERLAPPED)&o2 && n == 6, "a send reports too: %lu bytes", n);
    r = recv(a, buf, 100, 0); check(r == 6 && !memcmp(buf, "answer", 6), "it arrived: %d bytes", r);
    w.buf = buf; w.len = 100; fl = 0; WSARecv(b, &w, 1, &n, &fl, &o1, NULL);
    closesocket(b);
    r = packet(p, 5000, &n, &key, &o, &e);
    check(r && o == (LPOVERLAPPED)&o1 && e == ERROR_OPERATION_ABORTED, "closing with a receive pending: error %lu", e);
    closesocket(a);

    con = (PCE)ext(l, 0x25a207b9, 0xddf3, 0x4660, 0x8e, 0xe9, 0x76, 0xe5, 0x8c, 0x74, 0x06, 0x3e);
    acc = (PAE)ext(l, 0xb5367df1, 0xcbac, 0x11cf, 0x95, 0xca, 0x00, 0x80, 0x5f, 0x48, 0xa1, 0x92);
    adr = (PGA)ext(l, 0xb5367df2, 0xcbac, 0x11cf, 0x95, 0xca, 0x00, 0x80, 0x5f, 0x48, 0xa1, 0x92);
    check(con && acc && adr, "ConnectEx, AcceptEx, GetAcceptExSockaddrs from WSAIoctl");
    if (!con || !acc || !adr) { CloseHandle(p); return; }
    l = listener();
    CreateIoCompletionPort((HANDLE)l, p, 5, 0);
    c = tcp(); memset(&o3, 0, sizeof o3); n = 0;
    r = acc(l, c, ab, 0, 32, 32, &n, &o3);
    check(!r && WSAGetLastError() == WSA_IO_PENDING, "AcceptEx waits: error %d", WSAGetLastError());
    d = tcp(); memset(&any, 0, sizeof any); any.sin_family = AF_INET; bind(d, (struct sockaddr *)&any, sizeof any);
    CreateIoCompletionPort((HANDLE)d, p, 6, 0); memset(&o1, 0, sizeof o1);
    r = con(d, (struct sockaddr *)&la, sizeof la, NULL, 0, &n, &o1); e = r ? 0 : WSAGetLastError();
    check(r || e == WSA_IO_PENDING, "ConnectEx: error %lu", e);
    { int i, sa = 0, sc = 0; for (i = 0; i < 2; i++) { r = packet(p, 5000, &n, &key, &o, &e); if (o == (LPOVERLAPPED)&o3 && key == 5 && !e) sa = 1; if (o == (LPOVERLAPPED)&o1 && key == 6 && !e) sc = 1; }
      check(sa && sc, "both report to the port: AcceptEx %d, ConnectEx %d", sa, sc); }
    r = setsockopt(c, SOL_SOCKET, SO_UPDATE_ACCEPT_CONTEXT_, (char *)&l, sizeof l); check(!r, "SO_UPDATE_ACCEPT_CONTEXT: %d", r ? WSAGetLastError() : 0);
    r = setsockopt(d, SOL_SOCKET, SO_UPDATE_CONNECT_CONTEXT_, NULL, 0); check(!r, "SO_UPDATE_CONNECT_CONTEXT: %d", r ? WSAGetLastError() : 0);
    adr(ab, 0, 32, 32, &sx, &lx, &sy, &ly); x = (struct sockaddr_in *)sx; y = (struct sockaddr_in *)sy;
    lx = sizeof any; getsockname(d, (struct sockaddr *)&any, &lx);
    check(x->sin_port == la.sin_port && y->sin_port == any.sin_port, "the addresses: local port %u, peer %u (its own: %u)", ntohs(x->sin_port), ntohs(y->sin_port), ntohs(any.sin_port));
    lx = sizeof any; r = getpeername(c, (struct sockaddr *)&any, &lx); check(!r && any.sin_port == y->sin_port, "getpeername of the accepted socket");
    send(d, "ping", 4, 0); memset(buf, 0, 10); r = recv(c, buf, 100, 0); check(r == 4 && !memcmp(buf, "ping", 4), "data to the accepted socket: %d", r);
    CreateIoCompletionPort((HANDLE)c, p, 8, 0); w.buf = buf; w.len = 100; fl = 0; memset(&o2, 0, sizeof o2); WSARecv(c, &w, 1, &n, &fl, &o2, NULL);
    send(d, "pong!", 5, 0); r = packet(p, 5000, &n, &key, &o, &e); check(r && o == (LPOVERLAPPED)&o2 && n == 5 && key == 8, "an overlapped receive on it: %lu bytes", n);
    { fd_set f; struct timeval t; FD_ZERO(&f); FD_SET(c, &f); FD_SET(l, &f); t.tv_sec = 0; t.tv_usec = 100000; r = select(0, &f, NULL, NULL, &t); check(r == 0, "select: nothing to read: %d", r);
      send(d, "z", 1, 0); FD_ZERO(&f); FD_SET(c, &f); FD_SET(l, &f); t.tv_sec = 3; r = select(0, &f, NULL, NULL, &t); check(r == 1 && FD_ISSET(c, &f) && !FD_ISSET(l, &f), "select: the accepted socket: %d", r); recv(c, buf, 10, 0); }
    closesocket(c); closesocket(d);
    /* AcceptEx that takes the first data too */
    c = tcp(); memset(&o3, 0, sizeof o3); memset(ab, 0, sizeof ab); acc(l, c, ab, 100, 32, 32, &n, &o3);
    d = tcp(); connect(d, (struct sockaddr *)&la, sizeof la);
    check(!packet(p, 300, &n, &key, &o, &e), "AcceptEx with room for data waits for it");
    send(d, "first", 5, 0); r = packet(p, 5000, &n, &key, &o, &e);
    check(r && o == (LPOVERLAPPED)&o3 && n == 5 && !memcmp(ab, "first", 5), "... and brings it: %lu bytes", n);
    closesocket(c); closesocket(d);
    memset(&o1, 0, sizeof o1); d = tcp(); memset(&any, 0, sizeof any); any.sin_family = AF_INET; bind(d, (struct sockaddr *)&any, sizeof any); CreateIoCompletionPort((HANDLE)d, p, 9, 0);
    { struct sockaddr_in z = la; z.sin_port = htons(1); r = con(d, (struct sockaddr *)&z, sizeof z, NULL, 0, &n, &o1); e = WSAGetLastError(); }
    if (!r && e == WSA_IO_PENDING) { DWORD t = GetTickCount(); packet(p, 40000, &n, &key, &o, &e); say("(%lu ms)\n", GetTickCount() - t); check(e == ERROR_CONNECTION_REFUSED && (DWORD)o1.Internal == 0xC0000236UL, "ConnectEx to nobody: error %lu, status %08lx", e, (DWORD)o1.Internal); }
    else check(e == WSAECONNREFUSED, "ConnectEx to nobody fails at once: %lu", e);
    closesocket(d); closesocket(l);
    CloseHandle(p);
}

static DWORD WINAPI later(LPVOID a) { Sleep(300); send((SOCKET)a, "56789", 5, 0); return 0; }
static void rest(SOCKET l)
{
    SOCKET a, b, u, v, m[200]; int r, n, i; DWORD t, id; char buf[100]; PPOLL poll; PF pf[2]; struct sockaddr_in ua, from; WSAOVERLAPPED o; WSABUF w; DWORD k, fl; WSAPROTOCOL_INFOW *pi; char *pb;
    say("- time-outs, options, polling, datagrams\n");
    pair(l, &a, &b);
    n = 700; r = setsockopt(b, SOL_SOCKET, SO_RCVTIMEO, (char *)&n, 4); check(!r, "SO_RCVTIMEO: error %d", r ? WSAGetLastError() : 0);
    n = 0; i = 4; getsockopt(b, SOL_SOCKET, SO_RCVTIMEO, (char *)&n, &i); check(n == 700, "read back: %d", n);
    t = GetTickCount(); r = recv(b, buf, 10, 0); i = WSAGetLastError(); t = GetTickCount() - t;
    check(r == -1 && i == WSAETIMEDOUT && t > 500 && t < 2500, "recv gives up: error %d after %lu ms", i, t);
    n = 0; setsockopt(b, SOL_SOCKET, SO_RCVTIMEO, (char *)&n, 4);
    send(a, "01234", 5, 0); CloseHandle(CreateThread(NULL, 0, later, (LPVOID)a, 0, &id));
    r = recv(b, buf, 10, 8 /* MSG_WAITALL */); check(r == 10 && !memcmp(buf, "0123456789", 10), "MSG_WAITALL: %d bytes", r);
    pb = (char *)malloc(2000); n = 2000; r = getsockopt(b, SOL_SOCKET, SO_PROTOCOL_INFOW, pb, &n); pi = (WSAPROTOCOL_INFOW *)pb;
    check(!r && pi->iAddressFamily == AF_INET && pi->iSocketType == SOCK_STREAM && pi->iProtocol == IPPROTO_TCP && (pi->dwServiceFlags1 & 0x20000), "SO_PROTOCOL_INFO: type %d, protocol %d, flags %lx, %d bytes", pi->iSocketType, pi->iProtocol, pi->dwServiceFlags1, n);
    k = 0; r = WSAEnumProtocolsW(NULL, NULL, &k); check(r == -1 && WSAGetLastError() == WSAENOBUFS && k >= 628, "WSAEnumProtocols wants %lu bytes", k);
    pb = (char *)realloc(pb, k + 10); r = WSAEnumProtocolsW(NULL, (WSAPROTOCOL_INFOW *)pb, &k); check(r >= 2, "%d protocols", r); free(pb);
    poll = (PPOLL)GetProcAddress(GetModuleHandleA("WS2_32.DLL") ? GetModuleHandleA("WS2_32.DLL") : LoadLibraryA("WS2_32.DLL"), "WSAPoll");
    check(poll != NULL, "WSAPoll found");
    if (poll) {
        pf[0].fd = b; pf[0].events = 0x100; pf[1].fd = a; pf[1].events = 0x110;
        r = poll(pf, 2, 0); check(r == 1 && pf[0].revents == 0 && pf[1].revents == 0x10, "WSAPoll: %d, %x %x", r, pf[0].revents, pf[1].revents);
        t = GetTickCount(); r = poll(pf, 1, 300); t = GetTickCount() - t; check(r == 0 && t >= 250, "waits %lu ms: %d", t, r);
        send(a, "q", 1, 0); r = poll(pf, 1, 3000); check(r == 1 && pf[0].revents == 0x100, "readable: %d, %x", r, pf[0].revents); recv(b, buf, 10, 0);
    }
    closesocket(a);
    if (poll) { pf[0].fd = b; pf[0].events = 0x100; r = poll(pf, 1, 3000); check(r == 1 && (pf[0].revents & 2), "the other side is gone: %d, %x", r, pf[0].revents); }
    closesocket(b);
    u = WSASocketW(AF_INET, SOCK_DGRAM, IPPROTO_UDP, NULL, 0, WSA_FLAG_OVERLAPPED); v = WSASocketW(AF_INET, SOCK_DGRAM, 0, NULL, 0, WSA_FLAG_OVERLAPPED);
    memset(&ua, 0, sizeof ua); ua.sin_family = AF_INET; ua.sin_addr.s_addr = inet_addr("127.0.0.1"); bind(u, (struct sockaddr *)&ua, sizeof ua); n = sizeof ua; getsockname(u, (struct sockaddr *)&ua, &n);
    memset(&o, 0, sizeof o); o.hEvent = WSACreateEvent(); w.buf = buf; w.len = 100; fl = 0; n = sizeof from; memset(&from, 0, sizeof from);
    r = WSARecvFrom(u, &w, 1, &k, &fl, (struct sockaddr *)&from, &n, &o, NULL); check(r == -1 && WSAGetLastError() == WSA_IO_PENDING, "WSARecvFrom waits: error %d", WSAGetLastError());
    r = sendto(v, "datagram", 8, 0, (struct sockaddr *)&ua, sizeof ua); check(r == 8, "sendto: %d", r);
    r = (int)WaitForSingleObject(o.hEvent, 5000); k = 0; WSAGetOverlappedResult(u, &o, &k, FALSE, &fl);
    check(!r && k == 8 && !memcmp(buf, "datagram", 8) && from.sin_family == AF_INET && from.sin_port, "a datagram: %lu bytes from port %u", k, ntohs(from.sin_port));
    closesocket(u); closesocket(v); WSACloseEvent(o.hEvent);
    /* many sockets in one select (FD_SETSIZE of the program is larger than Winsock's 64) */
    { struct { u_int n; SOCKET s[200]; } big; struct timeval tv; int made = 0;
      for (i = 0; i < 100; i++) { m[i] = socket(AF_INET, SOCK_DGRAM, 0); if (m[i] == INVALID_SOCKET) break; ua.sin_port = 0; bind(m[i], (struct sockaddr *)&ua, sizeof ua); made++; }
      big.n = 0; for (i = 0; i < made; i++) big.s[big.n++] = m[i];
      n = sizeof ua; getsockname(m[made - 1], (struct sockaddr *)&ua, &n); sendto(m[0], "x", 1, 0, (struct sockaddr *)&ua, sizeof ua);
      tv.tv_sec = 3; tv.tv_usec = 0; r = select(0, (fd_set *)&big, NULL, NULL, &tv);
      check(made == 100 && r == 1 && big.n == 1 && big.s[0] == m[made - 1], "select with %d sockets: %d (error %d)", made, r, r < 0 ? WSAGetLastError() : 0);
      for (i = 0; i < made; i++) closesocket(m[i]); }
}

int main(int argc, char **argv)
{
    WSADATA w; int r; SOCKET l;
    if (argc > 1) out = fopen(argv[1], "w");
    memset(&w, 0, sizeof w);
    r = WSAStartup(MAKEWORD(2, 2), &w);
    check(!r && w.wVersion == 0x0202 && w.wHighVersion == 0x0202, "WSAStartup 2.2: %d, version %d.%d (%s)", r, LOBYTE(w.wVersion), HIBYTE(w.wVersion), w.szDescription);
    if (r) return 1;
    l = listener();
    events(l); overlapped(l); port(l);
    closesocket(l); l = listener();
    rest(l);
    closesocket(l);
    say("%d ok, %d failed\n", good, bad);
    WSACleanup();
    return bad != 0;
}
