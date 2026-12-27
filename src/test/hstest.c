/*
 * hstest.c - guest probe: HTTP and HTTPS through WinINet and WinHTTP, and what each says about a certificate
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   HSTEST OUT [-p HOST:PORT] [-u USER:PASSWORD] [-x TEXT] [-d DLL] [-w | -h] [-n BYTES] URL [URL ...]
 *
 *     OUT           report file
 *     -p HOST:PORT  through this proxy (default: the user's Internet settings)
 *     -u USER:PASS  the name and password the proxy wants
 *     -x TEXT       POST this text (WinINet: HttpSendRequestEx and InternetWriteFile)
 *     -d DLL        take every function from this DLL (REXNET.DLL, REXSHIM.DLL) instead of WININET / WINHTTP
 *     -w, -h        WinINet only, WinHTTP only
 *     -n BYTES      how much of the page to show (default 60)
 *
 * For each URL: status, length, the first bytes, the time it took, and - when
 * the request fails - the error number the program gets.  Functions are found
 * at run time, so the probe loads on every system.
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static FILE *out;
static void say(const char *f, ...)
{
    char b[2000]; va_list a;
    va_start(a, f); vsprintf(b, f, a); va_end(a);
    fputs(b, stdout); if (out) { fputs(b, out); fflush(out); }
}
static const char *g_dll;
static FARPROC fn(const char *dll, const char *name)
{
    HMODULE m = LoadLibraryA(g_dll ? g_dll : dll); FARPROC f = m ? GetProcAddress(m, name) : NULL;
    if (!f) say("  (%s!%s not found, error %lu)\n", g_dll ? g_dll : dll, name, GetLastError());
    return f;
}
static const char *ename(DWORD e)
{
    static const struct { DWORD e; const char *n; } E[] = {
        { 12002, "TIMEOUT" }, { 12004, "INTERNAL_ERROR" }, { 12005, "INVALID_URL" }, { 12006, "UNRECOGNIZED_SCHEME" }, { 12007, "NAME_NOT_RESOLVED" },
        { 12019, "INCORRECT_HANDLE_STATE" }, { 12029, "CANNOT_CONNECT" }, { 12030, "CONNECTION_ABORTED" }, { 12031, "CONNECTION_RESET" },
        { 12037, "SEC_CERT_DATE_INVALID" }, { 12038, "SEC_CERT_CN_INVALID" }, { 12044, "CLIENT_AUTH_CERT_NEEDED" }, { 12045, "INVALID_CA" },
        { 12057, "SEC_CERT_REV_FAILED" }, { 12152, "INVALID_SERVER_RESPONSE" }, { 12157, "SECURITY_CHANNEL_ERROR" }, { 12169, "SEC_INVALID_CERT" },
        { 12170, "SEC_CERT_REVOKED" }, { 12175, "SECURE_FAILURE" }, { 0, "" } };
    int i;
    for (i = 0; E[i].e && E[i].e != e; i++) ;
    return E[i].n;
}
static int show = 60; static const char *g_user, *g_post;
static DWORD g_flags;                       /* WINHTTP_CALLBACK_STATUS_SECURE_FAILURE said this */
static void CALLBACK wh_status(HANDLE h, DWORD_PTR c, DWORD st, LPVOID info, DWORD n) { (void)h; (void)c; if (st == 0x10000 && n >= 4) g_flags = *(DWORD *)info; }
static void text(const char *b, DWORD n)
{
    char t[600]; DWORD i; int k = 0;
    for (i = 0; i < n && k < show && k < 590; i++) t[k++] = b[i] >= 32 && b[i] < 127 ? b[i] : ' ';
    t[k] = 0; say("  \"%s\"\n", t);
}

typedef void *HI;
static int again(HI r)                      /* HttpSendRequestEx, InternetWriteFile, HttpEndRequest */
{
    typedef BOOL (WINAPI *PX)(HI, LPVOID, LPVOID, DWORD, DWORD_PTR); typedef BOOL (WINAPI *PW)(HI, LPCVOID, DWORD, LPDWORD); typedef BOOL (WINAPI *PE)(HI, LPVOID, DWORD, DWORD_PTR);
    PX sx = (PX)fn("WININET.DLL", "HttpSendRequestExA"); PW wr = (PW)fn("WININET.DLL", "InternetWriteFile"); PE en = (PE)fn("WININET.DLL", "HttpEndRequestA"); DWORD n;
    struct { DWORD cb; void *next; LPCSTR hd; DWORD hl, ht; LPVOID b; DWORD bl, bt, o, oh; } ib;
    if (!sx || !wr || !en) return 0;
    memset(&ib, 0, sizeof ib); ib.cb = sizeof ib; ib.hd = "Content-Type: application/x-www-form-urlencoded\r\n"; ib.hl = (DWORD)strlen(ib.hd); ib.bt = (DWORD)strlen(g_post);
    return sx(r, &ib, NULL, 0, 0) && wr(r, g_post, ib.bt, &n) && en(r, NULL, 0, 0);
}
/* POST the long way: InternetConnect, HttpOpenRequest, HttpSendRequestEx, InternetWriteFile, HttpEndRequest */
static HI post(HI s, const char *url)
{
    typedef HI (WINAPI *PC)(HI, LPCSTR, WORD, LPCSTR, LPCSTR, DWORD, DWORD, DWORD_PTR); typedef HI (WINAPI *PO)(HI, LPCSTR, LPCSTR, LPCSTR, LPCSTR, LPCSTR *, DWORD, DWORD_PTR);
    PC co = (PC)fn("WININET.DLL", "InternetConnectA"); PO op = (PO)fn("WININET.DLL", "HttpOpenRequestA");
    char host[260]; const char *p = strstr(url, "://") + 3, *e = p; HI c, r; int sec = !strncmp(url, "https:", 6);
    if (!co || !op) return NULL;
    while (*e && *e != '/') e++;
    memcpy(host, p, e - p); host[e - p] = 0;
    c = co(s, host, (WORD)(sec ? 443 : 80), NULL, NULL, 3, 0, 0); r = c ? op(c, "POST", *e ? e : "/", NULL, NULL, NULL, (sec ? 0x00800000UL : 0) | 0x80000000UL | 0x04000000UL, 0) : NULL;
    return r && again(r) ? r : NULL;
}
static void wininet(const char *url, const char *proxy)
{
    typedef HI (WINAPI *PO)(LPCSTR, DWORD, LPCSTR, LPCSTR, DWORD); typedef HI (WINAPI *PU)(HI, LPCSTR, LPCSTR, DWORD, DWORD, DWORD_PTR);
    typedef BOOL (WINAPI *PR)(HI, LPVOID, DWORD, LPDWORD); typedef BOOL (WINAPI *PC)(HI); typedef BOOL (WINAPI *PQ)(HI, DWORD, LPVOID, LPDWORD, LPDWORD);
    typedef BOOL (WINAPI *PG)(HI, DWORD, LPVOID, LPDWORD);
    PO o = (PO)fn("WININET.DLL", "InternetOpenA"); PU u = (PU)fn("WININET.DLL", "InternetOpenUrlA"); PR r = (PR)fn("WININET.DLL", "InternetReadFile");
    PC c = (PC)fn("WININET.DLL", "InternetCloseHandle"); PQ q = (PQ)fn("WININET.DLL", "HttpQueryInfoA"); PG g = (PG)fn("WININET.DLL", "InternetQueryOptionA");
    HI s, h; DWORD st = 0, n = 4, tot = 0, e, t0 = GetTickCount(), v; char b[2048], first[600]; DWORD fl = 0;
    say("WinINet  %s\n", url);
    if (!o || !u || !r || !c || !q || !g) return;
    s = o("RetroExtender-HSTEST/1.0", proxy ? 3 : 0, proxy, NULL, 0);
    if (!s) { say("  InternetOpen failed: %lu\n", GetLastError()); return; }
    if (g_post) h = post(s, url);
    else h = u(s, url, NULL, 0, 0x80000000UL | 0x04000000UL, 0);        /* RELOAD, NO_CACHE_WRITE */
    if (!h) { e = GetLastError(); say("  failed: %lu %s (%lu ms)\n", e, ename(e), GetTickCount() - t0); c(s); return; }
    q(h, 19 | 0x20000000UL, &st, &n, NULL);
    if (st == 407 && g_user) {              /* as the documentation shows it: read the answer, set name and password, send again */
        typedef BOOL (WINAPI *PSO)(HI, DWORD, LPVOID, DWORD); typedef BOOL (WINAPI *PSR)(HI, LPCSTR, DWORD, LPVOID, DWORD);
        PSO so = (PSO)fn("WININET.DLL", "InternetSetOptionA"); PSR sr = (PSR)fn("WININET.DLL", "HttpSendRequestA"); char un[100]; const char *c2 = strchr(g_user, ':');
        say("  407: the proxy asks\n");
        while (r(h, b, sizeof b, &n) && n) ;
        n = (DWORD)(c2 - g_user); memcpy(un, g_user, n); un[n] = 0;
        if (so) { so(h, 43, un, n); so(h, 44, (LPVOID)(c2 + 1), (DWORD)strlen(c2 + 1)); }
        if (g_post ? !again(h) : !sr || !sr(h, NULL, 0, NULL, 0)) { e = GetLastError(); say("  failed: %lu %s\n", e, ename(e)); c(h); c(s); return; }
        st = 0; n = 4; q(h, 19 | 0x20000000UL, &st, &n, NULL);
    }
    while (r(h, b, sizeof b, &n) && n) { if (tot < sizeof first) memcpy(first + tot, b, n < sizeof first - tot ? n : sizeof first - tot); tot += n; }
    say("  status %lu, %lu bytes, %lu ms\n", st, tot, GetTickCount() - t0);
    text(first, tot < sizeof first ? tot : sizeof first);
    n = 4; if (g(h, 31, &fl, &n)) say("  security flags %08lx\n", fl);
    n = 4; v = 0; if (g(h, 36, &v, &n)) say("  key size %lu bits\n", v);
    n = sizeof b; if (g(h, 35, b, &n)) { b[n < sizeof b ? n : sizeof b - 1] = 0; say("  certificate: %.300s\n", b); }
    c(h); c(s);
}

static WCHAR *wide(const char *a) { static WCHAR w[8][1100]; static int i; WCHAR *p = w[i = (i + 1) & 7]; MultiByteToWideChar(CP_ACP, 0, a, -1, p, 1100); return p; }
static void winhttp(const char *url, const char *proxy)
{
    typedef HI (WINAPI *PO)(LPCWSTR, DWORD, LPCWSTR, LPCWSTR, DWORD); typedef HI (WINAPI *PN)(HI, LPCWSTR, WORD, DWORD);
    typedef HI (WINAPI *PQ)(HI, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR *, DWORD); typedef BOOL (WINAPI *PS)(HI, LPCWSTR, DWORD, LPVOID, DWORD, DWORD, DWORD_PTR);
    typedef BOOL (WINAPI *PV)(HI, LPVOID); typedef BOOL (WINAPI *PH)(HI, DWORD, LPCWSTR, LPVOID, LPDWORD, LPDWORD); typedef BOOL (WINAPI *PR)(HI, LPVOID, DWORD, LPDWORD); typedef BOOL (WINAPI *PC)(HI);
    PO o = (PO)fn("WINHTTP.DLL", "WinHttpOpen"); PN cn = (PN)fn("WINHTTP.DLL", "WinHttpConnect"); PQ rq = (PQ)fn("WINHTTP.DLL", "WinHttpOpenRequest"); PS sr = (PS)fn("WINHTTP.DLL", "WinHttpSendRequest");
    PV rr = (PV)fn("WINHTTP.DLL", "WinHttpReceiveResponse"); PH qh = (PH)fn("WINHTTP.DLL", "WinHttpQueryHeaders"); PR rd = (PR)fn("WINHTTP.DLL", "WinHttpReadData"); PC c = (PC)fn("WINHTTP.DLL", "WinHttpCloseHandle");
    char host[260], path[1024]; const char *p, *e; int sec, port, k; HI s, h, r; DWORD st = 0, n, tot = 0, t0 = GetTickCount(), er; char b[2048], first[600];
    say("WinHTTP  %s\n", url);
    if (!o || !cn || !rq || !sr || !rr || !qh || !rd || !c) return;
    sec = !strncmp(url, "https:", 6); p = strstr(url, "://"); if (!p) return;
    p += 3; e = p; while (*e && *e != '/' && *e != ':') e++;
    k = (int)(e - p); memcpy(host, p, k); host[k] = 0; port = sec ? 443 : 80; if (*e == ':') { port = atoi(e + 1); while (*e && *e != '/') e++; }
    strcpy(path, *e ? e : "/");
    s = o(wide("RetroExtender-HSTEST/1.0"), proxy ? 3 : 0, proxy ? wide(proxy) : NULL, NULL, 0);
    h = s ? cn(s, wide(host), (WORD)port, 0) : NULL;
    r = h ? rq(h, wide(g_post ? "POST" : "GET"), wide(path), NULL, NULL, NULL, sec ? 0x00800000UL : 0) : NULL;
    if (!r) { say("  open failed: %lu\n", GetLastError()); return; }
    { typedef void *(WINAPI *PSC)(HI, void *, DWORD, DWORD_PTR); PSC sc = (PSC)fn("WINHTTP.DLL", "WinHttpSetStatusCallback"); g_flags = 0; if (sc) sc(r, (void *)wh_status, 0xFFFFFFFFUL, 0); }
    if (g_post) { LPCWSTR ct = wide("Content-Type: application/x-www-form-urlencoded\r\n"); k = (int)strlen(g_post); k = sr(r, ct, (DWORD)-1, (LPVOID)g_post, k, k, 0); }
    else k = sr(r, NULL, 0, NULL, 0, 0, 0);
    if (!k || !rr(r, NULL)) { er = GetLastError(); say("  failed: %lu %s, certificate flags %lx (%lu ms)\n", er, ename(er), g_flags, GetTickCount() - t0); c(r); c(h); c(s); return; }
    n = 4; qh(r, 19 | 0x20000000UL, NULL, &st, &n, NULL);
    if (st == 407 && g_user) {              /* as the documentation shows it: the proxy asks, the program answers */
        typedef BOOL (WINAPI *PCR)(HI, DWORD, DWORD, LPCWSTR, LPCWSTR, LPVOID); typedef BOOL (WINAPI *PQA)(HI, LPDWORD, LPDWORD, LPDWORD);
        PCR cr = (PCR)fn("WINHTTP.DLL", "WinHttpSetCredentials"); PQA qa = (PQA)fn("WINHTTP.DLL", "WinHttpQueryAuthSchemes"); DWORD su = 0, fs = 0, tg = 0; char un[100]; const char *c2 = strchr(g_user, ':');
        n = (DWORD)(c2 - g_user); memcpy(un, g_user, n); un[n] = 0;
        if (qa) qa(r, &su, &fs, &tg);
        say("  407: schemes %lx, first %lx, target %lx\n", su, fs, tg);
        if (cr) cr(r, 1 /* the proxy */, 1 /* Basic */, wide(un), wide(c2 + 1), NULL);
        if (!sr(r, NULL, 0, (LPVOID)g_post, g_post ? (DWORD)strlen(g_post) : 0, g_post ? (DWORD)strlen(g_post) : 0, 0) || !rr(r, NULL)) { er = GetLastError(); say("  failed: %lu %s\n", er, ename(er)); c(r); c(h); c(s); return; }
        n = 4; qh(r, 19 | 0x20000000UL, NULL, &st, &n, NULL);
    }
    while (rd(r, b, sizeof b, &n) && n) { if (tot < sizeof first) memcpy(first + tot, b, n < sizeof first - tot ? n : sizeof first - tot); tot += n; }
    say("  status %lu, %lu bytes, %lu ms\n", st, tot, GetTickCount() - t0);
    text(first, tot < sizeof first ? tot : sizeof first);
    c(r); c(h); c(s);
}

int main(int argc, char **argv)
{
    int i, wi = 1, wh = 1; const char *proxy = NULL;
    if (argc < 3) { printf("usage: HSTEST OUT [-p HOST:PORT] [-u USER:PASSWORD] [-x TEXT] [-d DLL] [-w | -h] [-n BYTES] URL ...\n"); return 2; }
    out = fopen(argv[1], "w");
    for (i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "-p") && i + 1 < argc) proxy = argv[++i];
        else if (!strcmp(argv[i], "-u") && i + 1 < argc) g_user = argv[++i];
        else if (!strcmp(argv[i], "-x") && i + 1 < argc) g_post = argv[++i];
        else if (!strcmp(argv[i], "-d") && i + 1 < argc) g_dll = argv[++i];
        else if (!strcmp(argv[i], "-n") && i + 1 < argc) show = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-w")) wh = 0;
        else if (!strcmp(argv[i], "-h")) wi = 0;
        else { if (wi) wininet(argv[i], proxy); if (wh) winhttp(argv[i], proxy); }
    }
    say("done\n");
    return 0;
}
