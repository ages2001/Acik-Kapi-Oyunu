/*
 * hstest.c - guest probe: HTTP and HTTPS through WinINet and WinHTTP, and what each says about a certificate
 * by ages2001
 *
 *   HSTEST OUT [-p HOST:PORT] [-d DLL] [-w | -h] [-n BYTES] URL [URL ...]
 *
 *     OUT           report file
 *     -p HOST:PORT  through this proxy (default: the user's Internet settings)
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
static int show = 60;
static void text(const char *b, DWORD n)
{
    char t[600]; DWORD i; int k = 0;
    for (i = 0; i < n && k < show && k < 590; i++) t[k++] = b[i] >= 32 && b[i] < 127 ? b[i] : ' ';
    t[k] = 0; say("  \"%s\"\n", t);
}

typedef void *HI;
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
    h = u(s, url, NULL, 0, 0x80000000UL | 0x04000000UL, 0);        /* RELOAD, NO_CACHE_WRITE */
    if (!h) { e = GetLastError(); say("  failed: %lu %s (%lu ms)\n", e, ename(e), GetTickCount() - t0); c(s); return; }
    q(h, 19 | 0x20000000UL, &st, &n, NULL);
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
    r = h ? rq(h, wide("GET"), wide(path), NULL, NULL, NULL, sec ? 0x00800000UL : 0) : NULL;
    if (!r) { say("  open failed: %lu\n", GetLastError()); return; }
    if (!sr(r, NULL, 0, NULL, 0, 0, 0) || !rr(r, NULL)) { er = GetLastError(); say("  failed: %lu %s (%lu ms)\n", er, ename(er), GetTickCount() - t0); c(r); c(h); c(s); return; }
    n = 4; qh(r, 19 | 0x20000000UL, NULL, &st, &n, NULL);
    while (rd(r, b, sizeof b, &n) && n) { if (tot < sizeof first) memcpy(first + tot, b, n < sizeof first - tot ? n : sizeof first - tot); tot += n; }
    say("  status %lu, %lu bytes, %lu ms\n", st, tot, GetTickCount() - t0);
    text(first, tot < sizeof first ? tot : sizeof first);
    c(r); c(h); c(s);
}

int main(int argc, char **argv)
{
    int i, wi = 1, wh = 1; const char *proxy = NULL;
    if (argc < 3) { printf("usage: HSTEST OUT [-p HOST:PORT] [-d DLL] [-w | -h] [-n BYTES] URL ...\n"); return 2; }
    out = fopen(argv[1], "w");
    for (i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "-p") && i + 1 < argc) proxy = argv[++i];
        else if (!strcmp(argv[i], "-d") && i + 1 < argc) g_dll = argv[++i];
        else if (!strcmp(argv[i], "-n") && i + 1 < argc) show = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-w")) wh = 0;
        else if (!strcmp(argv[i], "-h")) wi = 0;
        else { if (wi) wininet(argv[i], proxy); if (wh) winhttp(argv[i], proxy); }
    }
    say("done\n");
    return 0;
}
