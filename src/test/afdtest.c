/*
 * afdtest.c - guest probe: waiting for sockets through \Device\Afd and a
 *             completion port, as wepoll (Java 17 and later), mio (Rust) and
 *             others do (on Windows NT 3.1: REXSHIM's, shimapi264.c)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   AFDTEST OUT
 *
 * Everything on this computer.  Run it with REXLDR (WS2_32 is imported).
 */
#include <winsock2.h>
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>

typedef struct { LONG st; ULONG_PTR info; } IOSB_; typedef struct { USHORT n, max; WCHAR *s; } US_; typedef struct { ULONG len; HANDLE root; US_ *name; ULONG attr; PVOID a, b; } OA_;
typedef struct { HANDLE h; ULONG ev; LONG st; } PH_; typedef struct { LARGE_INTEGER due; ULONG n, exclusive; PH_ h[1]; } PI_;
typedef struct { IOSB_ io; PI_ pi; SOCKET s; } POLL;
typedef LONG (WINAPI *P_CF)(HANDLE *, DWORD, OA_ *, IOSB_ *, PVOID, ULONG, ULONG, ULONG, ULONG, PVOID, ULONG); typedef LONG (WINAPI *P_IO)(HANDLE, HANDLE, PVOID, PVOID, IOSB_ *, ULONG, PVOID, ULONG, PVOID, ULONG); typedef LONG (WINAPI *P_CX)(HANDLE, IOSB_ *, IOSB_ *);
static P_CF p_cf; static P_IO p_io; static P_CX p_cx; static FILE *out; static int bad, good; static HANDLE dev, port;
static void check(int ok, const char *f, ...)
{
    char b[400]; va_list a; va_start(a, f); vsprintf(b, f, a); va_end(a);
    if (ok) good++; else bad++;
    printf("%-6s %s\n", ok ? "ok" : "FAILED", b); if (out) { fprintf(out, "%-6s %s\n", ok ? "ok" : "FAILED", b); fflush(out); }
}
static LONG ask(POLL *p, SOCKET s, ULONG ev, int ms)     /* ms < 0: for ever */
{
    memset(p, 0, sizeof *p); p->s = s; p->io.st = 0x103;
    if (ms < 0) p->pi.due.QuadPart = 0x7FFFFFFFFFFFFFFFLL; else p->pi.due.QuadPart = -(LONGLONG)ms * 10000;
    p->pi.n = 1; p->pi.h[0].h = (HANDLE)s; p->pi.h[0].ev = ev;
    return p_io(dev, NULL, NULL, &p->io, &p->io, 0x12024, &p->pi, sizeof p->pi, &p->pi, sizeof p->pi);
}
static POLL *got(int ms) { DWORD n; ULONG_PTR k; LPOVERLAPPED o = NULL; GetQueuedCompletionStatus(port, &n, &k, &o, ms); return (POLL *)o; }
static void want(const char *what, POLL *p, ULONG ev, int ms)
{
    POLL *g = got(ms);
    check(g == p && p->io.st == 0 && p->pi.n == 1 && p->pi.h[0].h == (HANDLE)p->s && p->pi.h[0].ev == ev, "%s: %s, status %lX, %lu ready, events %lX (expected %lX)", what, !g ? "nothing came" : g == p ? "this poll" : "another poll", (DWORD)p->io.st, p->pi.n, p->pi.h[0].ev, ev);
}
static SOCKET listener(struct sockaddr_in *a) { SOCKET s = socket(AF_INET, SOCK_STREAM, 0); int n = sizeof *a; memset(a, 0, sizeof *a); a->sin_family = AF_INET; a->sin_addr.s_addr = inet_addr("127.0.0.1"); bind(s, (struct sockaddr *)a, sizeof *a); getsockname(s, (struct sockaddr *)a, &n); listen(s, 5); return s; }
static SOCKET plain(void) { SOCKET s = socket(AF_INET, SOCK_STREAM, 0); u_long on = 1; ioctlsocket(s, FIONBIO, &on); return s; }
static POLL a, b, c, d, many[40]; static SOCKET lone;
static DWORD WINAPI later(LPVOID p) { struct sockaddr_in *t = (struct sockaddr_in *)p; Sleep(300); lone = socket(AF_INET, SOCK_STREAM, 0); connect(lone, (struct sockaddr *)t, sizeof *t); return 0; }
int main(int argc, char **argv)
{
    WSADATA w; HMODULE nt = GetModuleHandleA("ntdll.dll"); WCHAR nm[] = L"\\Device\\Afd\\AfdTest"; US_ u; OA_ oa; IOSB_ io; LONG st; struct sockaddr_in la, no; SOCKET l, s, t, x, m[40]; int i, n, k; DWORD t0, id; struct linger lg = { 1, 0 }; char buf[300]; u_long on = 1; HANDLE th;
    if (argc > 1) out = fopen(argv[1], "w");
    WSAStartup(MAKEWORD(2, 2), &w); p_cf = (P_CF)GetProcAddress(nt, "NtCreateFile"); p_io = (P_IO)GetProcAddress(nt, "NtDeviceIoControlFile"); p_cx = (P_CX)GetProcAddress(nt, "NtCancelIoFileEx");
    check(p_cf && p_io && p_cx, "functions of NTDLL");
    u.s = nm; u.n = (USHORT)(lstrlenW(nm) * 2); u.max = u.n + 2; memset(&oa, 0, sizeof oa); oa.len = sizeof oa; oa.name = &u; port = CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0, 0);
    st = p_cf(&dev, SYNCHRONIZE, &oa, &io, NULL, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, 1 /* FILE_OPEN */, 0, NULL, 0); check(st == 0, "the device opened: %lX", (DWORD)st); if (st) goto end;
    check(CreateIoCompletionPort(dev, port, 7, 0) == port, "its completion port: error %lu", GetLastError());
    { BOOL (WINAPI *sm)(HANDLE, UCHAR) = (BOOL (WINAPI *)(HANDLE, UCHAR))GetProcAddress(GetModuleHandleA("kernel32.dll"), "SetFileCompletionNotificationModes"); check(sm && sm(dev, 2 /* FILE_SKIP_SET_EVENT_ON_HANDLE */), "notification mode: error %lu", GetLastError()); }
    /* a connection to accept, made later */
    l = listener(&la); st = ask(&a, l, 0x1A9, -1); check(st == 0x103, "poll of a listener: %lX (expected 103)", (DWORD)st); check(!got(100), "nothing before there is a connection");
    th = CreateThread(NULL, 0, later, &la, 0, &id); t0 = GetTickCount(); want("a connection to accept", &a, 0x80, 5000); check(GetTickCount() - t0 < 2500, "after %lu ms (it was made after 300)", GetTickCount() - t0); WaitForSingleObject(th, 5000);
    s = accept(l, NULL, NULL); ioctlsocket(s, FIONBIO, &on); check(s != INVALID_SOCKET, "accepted");
    /* connecting without waiting */
    t = plain(); i = connect(t, (struct sockaddr *)&la, sizeof la); check(i && WSAGetLastError() == WSAEWOULDBLOCK, "connect without waiting: %d", WSAGetLastError()); ask(&a, t, 0x124, -1); want("connected", &a, 4, 5000); x = accept(l, NULL, NULL); ioctlsocket(x, FIONBIO, &on);
    /* data, twice (it stays readable), and room to send at once */
    ask(&a, x, 0x1, -1); ask(&b, x, 0x5, -1); want("room to send, asked with data", &b, 4, 2000); send(t, "hello", 5, 0); want("data", &a, 1, 3000); ask(&a, x, 0x1B9, 0); want("still data", &a, 1, 2000); n = recv(x, buf, sizeof buf, 0); check(n == 5, "%d bytes read", n);
    /* a time that runs out, and none */
    t0 = GetTickCount(); ask(&a, x, 1, 250); { POLL *g = got(3000); DWORD e = GetTickCount() - t0; check(g == &a && a.pi.n == 0 && e >= 150 && e < 2000, "time ran out: %s, status %lX, %lu ready, after %lu ms", g == &a ? "came" : "did not come", (DWORD)a.io.st, a.pi.n, e); }
    /* given up */
    ask(&a, x, 1, -1); memset(&io, 0, sizeof io); st = p_cx(dev, &a.io, &io); check(st == 0, "cancelled: %lX", (DWORD)st); { POLL *g = got(2000); check(g == &a && (DWORD)a.io.st == 0xC0000120UL, "the cancelled poll: %s, status %lX", g == &a ? "came" : "did not come", (DWORD)a.io.st); }
    st = p_cx(dev, &a.io, &io); check((DWORD)st == 0xC0000225UL, "cancelled once more: %lX (expected C0000225)", (DWORD)st);
    /* the other side ends in good order, then by force */
    ask(&a, x, 0x9, -1); closesocket(t); { POLL *g = got(3000); check(g == &a && (a.pi.h[0].ev & 8) && !(a.pi.h[0].ev & 0x10), "the end of a connection: %s, events %lX (8 expected among them)", g == &a ? "came" : "did not come", a.pi.h[0].ev); } closesocket(x);
    ask(&a, s, 0x19, -1); setsockopt(lone, SOL_SOCKET, SO_LINGER, (char *)&lg, sizeof lg); closesocket(lone); { POLL *g = got(3000); check(g == &a && (a.pi.h[0].ev & 0x10), "the end by force: %s, events %lX (10 expected among them)", g == &a ? "came" : "did not come", a.pi.h[0].ev); } closesocket(s);
    /* nobody there */
    no = la; closesocket(l); t = plain(); connect(t, (struct sockaddr *)&no, sizeof no); t0 = GetTickCount(); ask(&a, t, 0x124, -1); { POLL *g = got(60000); check(g == &a && (a.pi.h[0].ev & 0x100), "nobody there: %s after %lu ms, events %lX (100 expected among them)", g == &a ? "came" : "did not come", GetTickCount() - t0, a.pi.h[0].ev); } closesocket(t);
    /* datagrams, one of them empty */
    s = socket(AF_INET, SOCK_DGRAM, 0); memset(&no, 0, sizeof no); no.sin_family = AF_INET; no.sin_addr.s_addr = inet_addr("127.0.0.1"); bind(s, (struct sockaddr *)&no, sizeof no); n = sizeof no; getsockname(s, (struct sockaddr *)&no, &n); t = socket(AF_INET, SOCK_DGRAM, 0);
    ask(&a, s, 1, -1); sendto(t, "abc", 3, 0, (struct sockaddr *)&no, sizeof no); want("a datagram", &a, 1, 3000); recv(s, buf, sizeof buf, 0); ask(&a, s, 1, -1); sendto(t, "", 0, 0, (struct sockaddr *)&no, sizeof no); want("an empty datagram", &a, 1, 3000); recv(s, buf, sizeof buf, 0);
    /* the program closes the socket itself */
    ask(&a, s, 0x21, -1); closesocket(s); { POLL *g = got(3000); check(g == &a && (a.pi.h[0].ev & 0x20), "closed here: %s, events %lX (20 expected among them)", g == &a ? "came" : "did not come", a.pi.h[0].ev); }
    /* forty at once, every second one gets something */
    for (i = 0; i < 40; i++) { m[i] = socket(AF_INET, SOCK_DGRAM, 0); memset(&no, 0, sizeof no); no.sin_family = AF_INET; no.sin_addr.s_addr = inet_addr("127.0.0.1"); bind(m[i], (struct sockaddr *)&no, sizeof no); ask(&many[i], m[i], 1, -1); }
    for (i = 0; i < 40; i += 2) { n = sizeof no; getsockname(m[i], (struct sockaddr *)&no, &n); sendto(t, "x", 1, 0, (struct sockaddr *)&no, sizeof no); }
    for (k = n = 0; n < 40; n++) { POLL *g = got(1500); if (!g) break; i = (int)(g - many); if (i >= 0 && i < 40 && !(i & 1) && g->pi.h[0].ev == 1) k++; else k = -100; } check(k == 20 && n == 20, "forty sockets: %d polls came, %d of them right (20, 20)", n, k);
    for (i = 0; i < 40; i++) closesocket(m[i]); for (k = 0; k < 40 && got(300); k++) ; closesocket(t);
    check(CloseHandle(dev), "the device closed");
end:
    printf("%d ok, %d failed\n", good, bad); if (out) { fprintf(out, "%d ok, %d failed\n", good, bad); fclose(out); }
    WSACleanup(); return bad != 0;
}
