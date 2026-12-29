/*
 * whproxy.c - guest probe: a proxy that a program sets on its WinHTTP request or session (WINHTTP_OPTION_PROXY)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   WHPROXY [FILE]
 *
 * Two small HTTP servers in this program take the part of proxies; each answers with its number and a cookie.  The names
 * asked for (*.invalid) do not exist, so only a request that goes to a proxy gets an answer.  No network is needed.
 */
#include <windows.h>
#include <winsock.h>
#include <stdio.h>
#include <string.h>

typedef void *HI;
typedef struct { DWORD type; WCHAR *proxy, *bypass; } PI;
static HI   (WINAPI *Open)(LPCWSTR, DWORD, LPCWSTR, LPCWSTR, DWORD);
static HI   (WINAPI *Conn)(HI, LPCWSTR, WORD, DWORD);
static HI   (WINAPI *OpenReq)(HI, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR *, DWORD);
static BOOL (WINAPI *Send)(HI, LPCWSTR, DWORD, LPVOID, DWORD, DWORD, DWORD_PTR);
static BOOL (WINAPI *Recv)(HI, LPVOID);
static BOOL (WINAPI *Read)(HI, LPVOID, DWORD, LPDWORD);
static BOOL (WINAPI *SetO)(HI, DWORD, LPVOID, DWORD);
static BOOL (WINAPI *GetO)(HI, DWORD, LPVOID, LPDWORD);
static BOOL (WINAPI *Close)(HI);

static FILE *o; static int bad, port[2]; static SOCKET ls[2]; static char seen[2][1400]; static LONG hits[2]; static DWORD setErr;

static DWORD WINAPI server(LPVOID p)
{
    int k = (int)p;
    for (;;) {
        SOCKET s = accept(ls[k], NULL, NULL); char b[1400], a[300]; int n = 0, r;
        if (s == INVALID_SOCKET) return 0;
        while (n < (int)sizeof b - 1 && (r = recv(s, b + n, sizeof b - 1 - n, 0)) > 0) { n += r; b[n] = 0; if (strstr(b, "\r\n\r\n")) break; }
        b[n] = 0; strcpy(seen[k], b); InterlockedIncrement(&hits[k]);
        sprintf(a, "HTTP/1.1 200 OK\r\nContent-Length: 1\r\nSet-Cookie: from%d=1\r\nConnection: close\r\n\r\n%d", k + 1, k + 1);
        send(s, a, strlen(a), 0); closesocket(s);
    }
}
static void is(const char *what, long got, long want) { int ok = got == want; if (!ok) bad++; fprintf(o, "  %-66s %6ld  %s\n", what, got, ok ? "right" : "WRONG"); fflush(o); }

/* which proxy answers: 1, 2, or 0 for none.  how: NULL = as the session says */
static int ask(HI c, PI *how, HI *keep)
{
    char d = '0'; DWORD n = 0; HI r = OpenReq(c, L"GET", L"/x", NULL, NULL, NULL, 0); int a = -1;
    if (!r) return -2;
    if (how && !SetO(r, 38, how, sizeof *how)) { setErr = GetLastError(); a = -3; }
    else if (!Send(r, NULL, 0, NULL, 0, 0, 0) || !Recv(r, NULL)) a = 0;
    else if (Read(r, &d, 1, &n) && n == 1) a = d - '0';
    if (keep) *keep = r; else Close(r);
    return a;
}
#define G(v, n) if (!(*(FARPROC *)&v = GetProcAddress(m, n))) { fprintf(o, "no %s\n", n); return 1; }

int main(int argc, char **argv)
{
    WSADATA w; HMODULE m; HI s, c, c2, r; int k, n; DWORD t, len; PI p, q; WCHAR a[2][40], both[90], list[60]; struct sockaddr_in me; char b[90];
    o = argc > 1 ? fopen(argv[1], "w") : stdout; if (!o) return 2;
    if (!(m = LoadLibraryA("WINHTTP.DLL"))) { fprintf(o, "no WINHTTP.DLL (%lu)\n", GetLastError()); return 1; }
    G(Open, "WinHttpOpen") G(Conn, "WinHttpConnect") G(OpenReq, "WinHttpOpenRequest") G(Send, "WinHttpSendRequest") G(Recv, "WinHttpReceiveResponse")
    G(Read, "WinHttpReadData") G(SetO, "WinHttpSetOption") G(GetO, "WinHttpQueryOption") G(Close, "WinHttpCloseHandle")
    if (WSAStartup(0x101, &w)) { fprintf(o, "no sockets\n"); return 1; }
    for (k = 0; k < 2; k++) {
        memset(&me, 0, sizeof me); me.sin_family = AF_INET; me.sin_addr.s_addr = htonl(INADDR_LOOPBACK); n = sizeof me;
        ls[k] = socket(AF_INET, SOCK_STREAM, 0); bind(ls[k], (struct sockaddr *)&me, sizeof me); listen(ls[k], 5); getsockname(ls[k], (struct sockaddr *)&me, &n); port[k] = ntohs(me.sin_port);
        sprintf(b, "127.0.0.1:%d", port[k]); MultiByteToWideChar(CP_ACP, 0, b, -1, a[k], 40); CloseHandle(CreateThread(NULL, 0, server, (LPVOID)k, 0, &t));
    }
    sprintf(b, "https=127.0.0.1:%d;http=127.0.0.1:%d", port[0], port[1]); MultiByteToWideChar(CP_ACP, 0, b, -1, both, 90);

    s = Open(L"rex", 1, NULL, NULL, 0); c = Conn(s, L"one.invalid", 80, 0); c2 = Conn(s, L"two.invalid", 80, 0);
    is("no proxy: nobody answers", ask(c, NULL, NULL), 0);
    p.type = 3; p.proxy = a[0]; p.bypass = NULL;
    is("the request's proxy", ask(c, &p, &r), 1);
    is("  it is asked for the whole address", !strncmp(seen[0], "GET http://one.invalid/x ", 25) || !strncmp(seen[0], "GET http://one.invalid:80/x ", 28), 1); fprintf(o, "    (%.40s)\n", strtok(seen[0], "\r"));
    len = sizeof q; memset(&q, 0, sizeof q); k = GetO(r, 38, &q, &len); is("  WinHttpQueryOption names it", k && q.type == 3 && q.proxy && !lstrcmpiW(q.proxy, a[0]), 1);
    len = sizeof s; { HI par = NULL; k = GetO(r, 21, &par, &len); is("  the request's parent is still the connection", k && par == c, 1); } Close(r);
    is("the next request of the same connection has none", ask(c, NULL, NULL), 0);
    p.proxy = a[1]; is("another request, the second proxy", ask(c, &p, NULL), 2);
    p.proxy = both; is("a list: the one for http", ask(c, &p, NULL), 2);
    p.proxy = a[0]; p.bypass = L"*.invalid"; is("the server is on the list of exceptions: nobody answers", ask(c, &p, NULL), 0);
    p.bypass = NULL; seen[0][0] = 0; is("another server, the same proxy", ask(c2, &p, NULL), 1);
    is("  it does not get the first server's cookies", strstr(seen[0], "Cookie:") != NULL, 0);
    seen[0][0] = 0; is("the first server again", ask(c, &p, NULL), 1); is("  it gets its cookie", strstr(seen[0], "from1=1") != NULL, 1);
    p.proxy = NULL; is("a named proxy without a name is refused", ask(c, &p, NULL), -3); is("  the error", (long)setErr, 87);
    Close(c); Close(c2);
    p.type = 3; p.proxy = a[1]; is("the session's proxy, set later", SetO(s, 38, &p, sizeof p), 1);
    c = Conn(s, L"one.invalid", 80, 0); is("  it is used", ask(c, NULL, NULL), 2);
    p.type = 1; p.proxy = NULL; is("  a request without any proxy: nobody answers", ask(c, &p, NULL), 0); Close(c); Close(s);
    lstrcpyW(list, a[0]); lstrcatW(list, L";other:1"); s = Open(L"rex", 3, list, NULL, 0); c = Conn(s, L"one.invalid", 80, 0); is("WinHttpOpen with a list: the first", ask(c, NULL, NULL), 1); Close(c); Close(s);
    fprintf(o, "%d wrong\n", bad); if (o != stdout) fclose(o); return bad != 0;
}
