/*
 * RetroExtender - REXSHIM: WinINet's HTTP client over Winsock, for systems
 * without WININET.DLL (NT 3.x, Windows 95 / NT 4.0 without Internet
 * Explorer).
 *
 * Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 as published
 * by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
 * for more details.
 *
 * REXLDR names REXSHIM for WININET.DLL only where the system has none, so
 * everything here is the whole of WinINet for the program:
 *
 *   InternetOpen, InternetConnect, HttpOpenRequest, HttpAddRequestHeaders,
 *   HttpSendRequest, HttpSendRequestEx + InternetWriteFile + HttpEndRequest,
 *   InternetReadFile, InternetQueryDataAvailable, HttpQueryInfo,
 *   InternetOpenUrl, InternetCrackUrl, InternetCloseHandle,
 *   InternetSetStatusCallback, InternetSetOption / InternetQueryOption
 *   (timeouts), InternetGetConnectedState(Ex)  - A and W forms.
 *
 * Requests are HTTP/1.0 with a Host header and "Connection: close" (no
 * chunked replies; the body ends with the connection or Content-Length),
 * through the proxy of InternetOpen or of Internet Settings (PRECONFIG).
 * Redirects of GET / HEAD to http:// are followed (5 at most) unless
 * INTERNET_FLAG_NO_AUTO_REDIRECT.  Calls are synchronous: the status
 * callback is kept and returned as WinINet does, and called for
 * INTERNET_STATUS_HANDLE_CLOSING.
 *
 * Not here: TLS.  An https:// request (or INTERNET_FLAG_SECURE) fails with
 * ERROR_INTERNET_SECURITY_CHANNEL_ERROR, which programs treat as an
 * unreachable secure site.  FTP and Gopher stay "not available".
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
REXAPI BOOL WINAPI rex_InternetCloseHandle(HANDLE h);

#define E_TIMEOUT        12002
#define E_INTERNAL       12004
#define E_INVALID_URL    12005
#define E_SCHEME         12006
#define E_NAME           12007
#define E_OPTION         12009
#define E_HANDLE_TYPE    12018
#define E_HANDLE_STATE   12019
#define E_CANNOT_CONNECT 12029
#define E_RESET          12031
#define E_NOT_FOUND      12150
#define E_BAD_RESPONSE   12152
#define E_SECURE         12157

#define MAGIC101 0x52494E54UL   /* "TNIR" */
#define T_SESSION 1
#define T_CONNECT 2
#define T_REQUEST 3

typedef void (CALLBACK *RX101_CB)(HANDLE, DWORD_PTR, DWORD, LPVOID, DWORD);

typedef struct RX101 {
    DWORD magic; int type;
    struct RX101 *parent;
    RX101_CB cb; DWORD_PTR ctx;
    DWORD flags;
    /* session */
    char agent[256]; char proxy[256]; DWORD tconnect, trecv, tsend;
    /* connect */
    char host[256]; WORD port; char user[128], pass[128];
    /* request */
    char verb[24]; char path[2048]; char *reqhdr; int reqhdrlen;
    char *body; DWORD bodylen, bodycap;
    UINT_PTR s; int sent;
    char *resp; int resplen;          /* the response's header block, CRLF lines, ends "\r\n\r\n" */
    DWORD status; DWORD clen; int hasclen; DWORD got;
    char buf[4096]; int bpos, blen; int eof;
    int exmode;                       /* HttpSendRequestEx: body by InternetWriteFile */
} RX101;

/* ---- Winsock ----------------------------------------------------------- */
typedef struct { char *name; char **al; short type, len; char **addr; } RX101_HE;
typedef struct { short fam; WORD port; DWORD addr; char zero[8]; } RX101_SIN;
typedef struct { long sec, usec; } RX101_TV;
typedef struct { unsigned int n; UINT_PTR s[64]; } RX101_FDS;

static HMODULE ws101(void)
{
    static HMODULE m; static int tried;
    if (!tried) {
        tried = 1;
        m = LoadLibraryA("WSOCK32.DLL");
        if (m) {
            typedef int (WINAPI *PS)(WORD, void *);
            PS st = (PS)GetProcAddress(m, "WSAStartup");
            BYTE wsd[512];
            if (!st || st(0x0101, wsd) != 0) m = NULL;
        }
    }
    return m;
}
int rexsh_sock_init(void); FARPROC rexsh_lo_proc(const char *n);                /* shimapi183.c, shimapi510.c (no TCP/IP) */
static FARPROC wsf(const char *n) { HMODULE m = ws101(); FARPROC f; if (rexsh_sock_init() == 1 && (f = rexsh_lo_proc(n)) != NULL) return f; return m ? GetProcAddress(m, n) : NULL; }

static WORD hs101(WORD v) { return (WORD)((v >> 8) | (v << 8)); }

static int wserr(void)
{
    typedef int (WINAPI *P)(void);
    P f = (P)wsf("WSAGetLastError");
    return f ? f() : 0;
}

/* wait until s is readable (rd) or writable; 0 = timed out */
static int wait101(UINT_PTR s, int rd, DWORD ms)
{
    typedef int (WINAPI *P)(int, RX101_FDS *, RX101_FDS *, RX101_FDS *, const RX101_TV *);
    P sel = (P)wsf("select");
    RX101_FDS f; RX101_TV tv;
    if (!sel || !ms) return 1;
    f.n = 1; f.s[0] = s;
    tv.sec = (long)(ms / 1000); tv.usec = (long)(ms % 1000) * 1000;
    return sel(0, rd ? &f : NULL, rd ? NULL : &f, NULL, &tv) > 0;
}

static UINT_PTR connect101(const char *host, WORD port, DWORD *err)
{
    typedef UINT_PTR (WINAPI *PSO)(int, int, int);
    typedef int (WINAPI *PCO)(UINT_PTR, const void *, int);
    typedef RX101_HE *(WINAPI *PGH)(const char *);
    typedef DWORD (WINAPI *PIA)(const char *);
    typedef int (WINAPI *PCL)(UINT_PTR);
    PSO so = (PSO)wsf("socket"); PCO co = (PCO)wsf("connect"); PGH gh = (PGH)wsf("gethostbyname");
    PIA ia = (PIA)wsf("inet_addr"); PCL cl = (PCL)wsf("closesocket");
    RX101_SIN sa; UINT_PTR s; DWORD a;
    if (!so || !co || !gh || !ia || !cl) { *err = E_CANNOT_CONNECT; return (UINT_PTR)~0; }
    memset(&sa, 0, sizeof sa);
    sa.fam = 2; sa.port = hs101(port);
    a = ia(host);
    if (a == 0xFFFFFFFFUL) {
        RX101_HE *h = gh(host);
        if (!h || !h->addr || !h->addr[0] || h->len != 4) { *err = E_NAME; return (UINT_PTR)~0; }
        memcpy(&a, h->addr[0], 4);
    }
    sa.addr = a;
    s = so(2, 1, 6);
    if (s == (UINT_PTR)~0) { *err = E_CANNOT_CONNECT; return s; }
    if (co(s, &sa, sizeof sa) != 0) {
        int e = wserr();
        cl(s);
        *err = e == 10060 ? E_TIMEOUT : E_CANNOT_CONNECT;
        return (UINT_PTR)~0;
    }
    return s;
}
static void close101(RX101 *r)
{
    typedef int (WINAPI *PCL)(UINT_PTR);
    PCL cl = (PCL)wsf("closesocket");
    if (r->s != (UINT_PTR)~0 && r->s && cl) cl(r->s);
    r->s = (UINT_PTR)~0;
}
static int sendall(UINT_PTR s, const char *p, int n, DWORD ms)
{
    typedef int (WINAPI *PSE)(UINT_PTR, const char *, int, int);
    PSE se = (PSE)wsf("send");
    while (n > 0) {
        int k;
        if (!wait101(s, 0, ms)) return 0;
        k = se ? se(s, p, n, 0) : -1;
        if (k <= 0) return 0;
        p += k; n -= k;
    }
    return 1;
}
/* more bytes into r->buf; 0 = end of the connection (or an error, *err set) */
static int fill101(RX101 *r, DWORD *err)
{
    typedef int (WINAPI *PRE)(UINT_PTR, char *, int, int);
    PRE re = (PRE)wsf("recv");
    int k;
    if (r->eof) return 0;
    if (r->bpos > 0 && r->bpos < r->blen) { memmove(r->buf, r->buf + r->bpos, (size_t)(r->blen - r->bpos)); r->blen -= r->bpos; r->bpos = 0; }
    else if (r->bpos >= r->blen) r->bpos = r->blen = 0;
    if (r->blen >= (int)sizeof r->buf) return 1;
    if (!wait101(r->s, 1, r->parent && r->parent->parent ? r->parent->parent->trecv : 60000)) { *err = E_TIMEOUT; return 0; }
    k = re ? re(r->s, r->buf + r->blen, (int)sizeof r->buf - r->blen, 0) : -1;
    if (k < 0) { *err = E_RESET; r->eof = 1; return 0; }
    if (k == 0) { r->eof = 1; return 0; }
    r->blen += k;
    return 1;
}

/* ---- handles ------------------------------------------------------------ */
static RX101 *get101(HANDLE h, int type)
{
    RX101 *r = (RX101 *)h;
    if (!r || IsBadReadPtr(r, sizeof(DWORD)) || r->magic != MAGIC101) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    if (type && r->type != type) { SetLastError(E_HANDLE_TYPE); return NULL; }
    return r;
}
static RX101 *new101(int type, RX101 *parent)
{
    RX101 *r = (RX101 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *r);
    if (!r) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    r->magic = MAGIC101; r->type = type; r->parent = parent; r->s = (UINT_PTR)~0;
    r->tconnect = r->trecv = r->tsend = 60000;
    if (parent) { r->cb = parent->cb; r->ctx = parent->ctx; r->flags = parent->flags; }
    return r;
}
static void reset101(RX101 *r)
{
    close101(r);
    if (r->resp) HeapFree(GetProcessHeap(), 0, r->resp);
    r->resp = NULL; r->resplen = 0; r->status = 0; r->clen = 0; r->hasclen = 0; r->got = 0;
    r->bpos = r->blen = 0; r->eof = 0; r->sent = 0;
}

/* ---- strings ------------------------------------------------------------ */
static char *dupw101(LPCWSTR w)
{
    int n; char *a;
    if (!w) return NULL;
    n = WideCharToMultiByte(CP_ACP, 0, w, -1, NULL, 0, NULL, NULL);
    a = (char *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)(n > 0 ? n : 1));
    if (!a) return NULL;
    if (n <= 0 || !WideCharToMultiByte(CP_ACP, 0, w, -1, a, n, NULL, NULL)) a[0] = 0;
    return a;
}
static char *dupwn101(LPCWSTR w, DWORD len)
{
    int n; char *a;
    if (!w) return NULL;
    if (len == (DWORD)-1) return dupw101(w);
    n = WideCharToMultiByte(CP_ACP, 0, w, (int)len, NULL, 0, NULL, NULL);
    a = (char *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)n + 1);
    if (!a) return NULL;
    n = WideCharToMultiByte(CP_ACP, 0, w, (int)len, a, n, NULL, NULL);
    a[n > 0 ? n : 0] = 0;
    return a;
}
static void free101(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
static void cpy101(char *d, const char *s, int cap) { rexl_strcpyn(d, s ? s : "", cap); }
static int ieq101(const char *a, const char *b, int n) { return rexl_strnicmp(a, b, n) == 0; }

/* ---- the proxy of Internet Settings -------------------------------------- */
static void preconfig101(char *proxy, int cap)
{
    HKEY k; DWORD en = 0, n = sizeof en, t;
    proxy[0] = 0;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Microsoft\\Windows\\CurrentVersion\\Internet Settings", 0, KEY_READ, &k) != ERROR_SUCCESS)
        return;
    if (RegQueryValueExA(k, "ProxyEnable", NULL, &t, (BYTE *)&en, &n) == ERROR_SUCCESS && en) {
        char v[256]; DWORD vn = sizeof v - 1; char *p;
        if (RegQueryValueExA(k, "ProxyServer", NULL, &t, (BYTE *)v, &vn) == ERROR_SUCCESS) {
            v[vn] = 0;
            /* "http=host:port;https=..." or "host:port" */
            p = strstr(v, "http=");
            if (p) { char *e; p += 5; e = strchr(p, ';'); if (e) *e = 0; cpy101(proxy, p, cap); }
            else if (!strchr(v, '=')) cpy101(proxy, v, cap);
        }
    }
    RegCloseKey(k);
}

/* ---- InternetOpen / InternetConnect ------------------------------------- */
static HANDLE open101(const char *agent, DWORD access, const char *proxy, DWORD flags)
{
    RX101 *r = new101(T_SESSION, NULL);
    if (!r) return NULL;
    cpy101(r->agent, agent ? agent : "Mozilla/4.0 (compatible; RetroExtender)", sizeof r->agent);
    r->flags = flags;
    if (access == 3 /* INTERNET_OPEN_TYPE_PROXY */ && proxy) {
        const char *p = strstr(proxy, "http=");
        if (p) { char *e; cpy101(r->proxy, p + 5, sizeof r->proxy); e = strchr(r->proxy, ';'); if (e) *e = 0; e = strchr(r->proxy, ' '); if (e) *e = 0; }
        else if (!strchr(proxy, '=')) { char *e; cpy101(r->proxy, proxy, sizeof r->proxy); e = strchr(r->proxy, ' '); if (e) *e = 0; }
    } else if (access == 0 /* PRECONFIG */ || access == 4) preconfig101(r->proxy, sizeof r->proxy);
    if (strstr(r->proxy, "://")) memmove(r->proxy, strstr(r->proxy, "://") + 3, strlen(strstr(r->proxy, "://") + 3) + 1);
    if (!ws101()) rexsh_trace("WinINet: no Winsock (WSOCK32.DLL)", NULL, 0, 0);
    SetLastError(0);
    return (HANDLE)r;
}
REXAPI HANDLE WINAPI rex_InternetOpenA(LPCSTR agent, DWORD access, LPCSTR proxy, LPCSTR bypass, DWORD flags)
{
    (void)bypass;
    return open101(agent, access, proxy, flags);
}
REXAPI HANDLE WINAPI rex_InternetOpenW(LPCWSTR agent, DWORD access, LPCWSTR proxy, LPCWSTR bypass, DWORD flags)
{
    char *a = dupw101(agent), *p = dupw101(proxy); HANDLE h;
    (void)bypass;
    h = open101(a, access, p, flags);
    free101(a); free101(p);
    return h;
}

static HANDLE connect_h(HANDLE ses, const char *host, WORD port, const char *user, const char *pass, DWORD service, DWORD flags, DWORD_PTR ctx)
{
    RX101 *s = get101(ses, T_SESSION), *r;
    if (!s) return NULL;
    if (service != 3 /* INTERNET_SERVICE_HTTP */) { SetLastError(ERROR_NOT_SUPPORTED); return NULL; }
    if (!host || !host[0]) { SetLastError(E_INVALID_URL); return NULL; }
    r = new101(T_CONNECT, s);
    if (!r) return NULL;
    cpy101(r->host, host, sizeof r->host);
    r->port = port ? port : (WORD)((flags & 0x00800000UL) ? 443 : 80);
    cpy101(r->user, user, sizeof r->user); cpy101(r->pass, pass, sizeof r->pass);
    r->flags = flags | (s->flags & 0x10000000UL);
    r->ctx = ctx;
    SetLastError(0);
    return (HANDLE)r;
}
REXAPI HANDLE WINAPI rex_InternetConnectA(HANDLE ses, LPCSTR host, WORD port, LPCSTR user, LPCSTR pass, DWORD service, DWORD flags, DWORD_PTR ctx)
{
    return connect_h(ses, host, port, user, pass, service, flags, ctx);
}
REXAPI HANDLE WINAPI rex_InternetConnectW(HANDLE ses, LPCWSTR host, WORD port, LPCWSTR user, LPCWSTR pass, DWORD service, DWORD flags, DWORD_PTR ctx)
{
    char *h = dupw101(host), *u = dupw101(user), *p = dupw101(pass); HANDLE r;
    r = connect_h(ses, h, port, u, p, service, flags, ctx);
    free101(h); free101(u); free101(p);
    return r;
}

/* ---- HttpOpenRequest / HttpAddRequestHeaders ----------------------------- */
static int addhdr101(RX101 *r, const char *h, int len)
{
    char *n;
    if (!h) return 1;
    if (len < 0) len = (int)strlen(h);
    while (len > 0 && (h[len - 1] == '\r' || h[len - 1] == '\n' || h[len - 1] == 0)) len--;
    if (!len) return 1;
    n = (char *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)r->reqhdrlen + len + 3);
    if (!n) return 0;
    if (r->reqhdrlen) memcpy(n, r->reqhdr, (size_t)r->reqhdrlen);
    memcpy(n + r->reqhdrlen, h, (size_t)len);
    n[r->reqhdrlen + len] = '\r'; n[r->reqhdrlen + len + 1] = '\n'; n[r->reqhdrlen + len + 2] = 0;
    free101(r->reqhdr);
    r->reqhdr = n; r->reqhdrlen += len + 2;
    return 1;
}
static HANDLE request_h(HANDLE con, const char *verb, const char *obj, DWORD flags, DWORD_PTR ctx)
{
    RX101 *c = get101(con, T_CONNECT), *r;
    if (!c) return NULL;
    r = new101(T_REQUEST, c);
    if (!r) return NULL;
    cpy101(r->verb, verb && verb[0] ? verb : "GET", sizeof r->verb);
    cpy101(r->path, obj && obj[0] ? obj : "/", sizeof r->path);
    if (r->path[0] != '/' && !strstr(r->path, "://")) { memmove(r->path + 1, r->path, sizeof r->path - 2); r->path[0] = '/'; r->path[sizeof r->path - 1] = 0; }
    r->flags = flags | (c->flags & 0x00800000UL);
    r->ctx = ctx;
    SetLastError(0);
    return (HANDLE)r;
}
REXAPI HANDLE WINAPI rex_HttpOpenRequestA(HANDLE con, LPCSTR verb, LPCSTR obj, LPCSTR ver, LPCSTR ref, LPCSTR *acc, DWORD flags, DWORD_PTR ctx)
{
    HANDLE h = request_h(con, verb, obj, flags, ctx);
    (void)ver; (void)acc;
    if (h && ref && ref[0]) { char t[2100]; wsprintfA(t, "Referer: %.2040s", ref); addhdr101((RX101 *)h, t, -1); }
    return h;
}
REXAPI HANDLE WINAPI rex_HttpOpenRequestW(HANDLE con, LPCWSTR verb, LPCWSTR obj, LPCWSTR ver, LPCWSTR ref, LPCWSTR *acc, DWORD flags, DWORD_PTR ctx)
{
    char *v = dupw101(verb), *o = dupw101(obj), *rf = dupw101(ref); HANDLE h;
    (void)ver; (void)acc;
    h = request_h(con, v, o, flags, ctx);
    if (h && rf && rf[0]) { char t[2100]; wsprintfA(t, "Referer: %.2040s", rf); addhdr101((RX101 *)h, t, -1); }
    free101(v); free101(o); free101(rf);
    return h;
}
/* each line of a CRLF block of headers; HTTP_ADDREQ_FLAG_REPLACE (0x80000000) drops an older one of the name */
static BOOL addheaders101(RX101 *r, const char *h, int len, DWORD mod)
{
    const char *p, *e;
    if (!h) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (len < 0) len = (int)strlen(h);
    for (p = h; p < h + len; p = e) {
        const char *q; int ln;
        for (e = p; e < h + len && *e != '\r' && *e != '\n'; e++) ;
        ln = (int)(e - p);
        if (ln > 0) {
            if (mod & 0xA0000000UL) {           /* REPLACE / COALESCE: remove an older line of that name */
                const char *c = p; int nl;
                while (c < e && *c != ':') c++;
                nl = (int)(c - p);
                if (nl > 0 && r->reqhdr) {
                    char *l = r->reqhdr;
                    while (*l) {
                        char *le = strstr(l, "\r\n");
                        if (!le) break;
                        if (ieq101(l, p, nl) && l[nl] == ':') { memmove(l, le + 2, strlen(le + 2) + 1); r->reqhdrlen -= (int)(le + 2 - l); continue; }
                        l = le + 2;
                    }
                }
                if (c + 1 >= e || (c + 1 < e && c[1] == 0)) { while (e < h + len && (*e == '\r' || *e == '\n')) e++; continue; }
            }
            q = p;
            if (!addhdr101(r, q, ln)) return FALSE;
        }
        while (e < h + len && (*e == '\r' || *e == '\n')) e++;
    }
    return TRUE;
}
REXAPI BOOL WINAPI rex_HttpAddRequestHeadersA(HANDLE req, LPCSTR h, DWORD len, DWORD mod)
{
    RX101 *r = get101(req, T_REQUEST);
    if (!r) return FALSE;
    return addheaders101(r, h, len == (DWORD)-1 ? -1 : (int)len, mod);
}
REXAPI BOOL WINAPI rex_HttpAddRequestHeadersW(HANDLE req, LPCWSTR h, DWORD len, DWORD mod)
{
    RX101 *r = get101(req, T_REQUEST); char *a; BOOL ok;
    if (!r) return FALSE;
    a = dupwn101(h, len);
    ok = addheaders101(r, a, -1, mod);
    free101(a);
    return ok;
}

/* ---- sending and the response header --------------------------------- */
static const char *hdrval101(const char *blk, const char *name, int idx)
{
    int nl = (int)strlen(name); const char *l = blk;
    if (!blk) return NULL;
    l = strstr(blk, "\r\n");                    /* past the status line */
    while (l && l[0] == '\r' && l[1] == '\n') {
        l += 2;
        if (l[0] == '\r' || !l[0]) break;
        if (ieq101(l, name, nl) && l[nl] == ':') {
            if (idx-- == 0) { l += nl + 1; while (*l == ' ' || *l == '\t') l++; return l; }
        }
        l = strstr(l, "\r\n");
    }
    return NULL;
}
static DWORD num101(const char *v) { DWORD n = 0; while (v && *v >= '0' && *v <= '9') n = n * 10 + (DWORD)(*v++ - '0'); return n; }

/* read the status line and headers into r->resp */
static BOOL readhead101(RX101 *r)
{
    DWORD err = 0; int cap = 4096, n = 0;
    char *h = (char *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)cap);
    if (!h) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    for (;;) {
        char c;
        if (r->bpos >= r->blen && !fill101(r, &err)) break;
        c = r->buf[r->bpos++];
        if (n + 2 >= cap) {
            char *g;
            if (cap >= 0x40000) break;
            g = (char *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)cap * 2);
            if (!g) break;
            memcpy(g, h, (size_t)n); free101(h); h = g; cap *= 2;
        }
        if (c == '\n' && (n == 0 || h[n - 1] != '\r')) h[n++] = '\r';   /* bare LF lines */
        h[n++] = c;
        if (n >= 4 && !memcmp(h + n - 4, "\r\n\r\n", 4)) break;
    }
    h[n] = 0;
    if (n < 12 || !ieq101(h, "HTTP/", 5)) {
        free101(h);
        SetLastError(err ? err : E_BAD_RESPONSE);
        return FALSE;
    }
    if (n < 4 || memcmp(h + n - 4, "\r\n\r\n", 4)) {   /* the connection ended inside the header */
        char *g = (char *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)n + 5);
        if (g) { memcpy(g, h, (size_t)n); memcpy(g + n, "\r\n\r\n", 5); free101(h); h = g; n += 4; }
    }
    r->resp = h; r->resplen = n;
    {   const char *sp = strchr(h, ' '); r->status = sp ? num101(sp + 1) : 0; }
    {   const char *cl = hdrval101(h, "Content-Length", 0);
        if (cl) { r->clen = num101(cl); r->hasclen = 1; } }
    if (!lstrcmpiA(r->verb, "HEAD") || r->status == 204 || r->status == 304 || (r->status >= 100 && r->status < 200)) {
        r->hasclen = 1; r->clen = 0;
    }
    return TRUE;
}

static BOOL send101(RX101 *r, const char *extra, int exlen, const void *opt, DWORD optlen, int headers_only)
{
    RX101 *c = r->parent, *s = c->parent;
    char *q; int cap, n; DWORD err = 0;
    const char *host = c->host; WORD port = c->port;
    if ((r->flags & 0x00800000UL) || port == 443) {
        rexsh_trace("WinINet: https request - no TLS on this system", c->host, port, 0);
        SetLastError(E_SECURE);
        return FALSE;
    }
    reset101(r);
    if (s->proxy[0]) {
        static char ph[256]; char *colon;
        cpy101(ph, s->proxy, sizeof ph);
        colon = strrchr(ph, ':');
        port = 80;
        if (colon) { *colon = 0; port = (WORD)num101(colon + 1); }
        host = ph;
    }
    r->s = connect101(host, port, &err);
    if (r->s == (UINT_PTR)~0) { SetLastError(err); return FALSE; }
    cap = 1024 + (int)strlen(r->path) + r->reqhdrlen + (exlen > 0 ? exlen : 0) + (int)strlen(s->agent);
    q = (char *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)cap);
    if (!q) { close101(r); SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    if (s->proxy[0] && !strstr(r->path, "://"))
        n = wsprintfA(q, "%s http://%s:%u%s HTTP/1.0\r\n", r->verb, c->host, (unsigned)c->port, r->path);
    else
        n = wsprintfA(q, "%s %s HTTP/1.0\r\n", r->verb, r->path);
    if (!r->reqhdr || !strstr(r->reqhdr, "Host:")) {
        if (c->port == 80) n += wsprintfA(q + n, "Host: %s\r\n", c->host);
        else n += wsprintfA(q + n, "Host: %s:%u\r\n", c->host, (unsigned)c->port);
    }
    if (!r->reqhdr || !strstr(r->reqhdr, "User-Agent:")) n += wsprintfA(q + n, "User-Agent: %s\r\n", s->agent);
    if (!r->reqhdr || !strstr(r->reqhdr, "Accept:")) n += wsprintfA(q + n, "Accept: */*\r\n");
    n += wsprintfA(q + n, "Connection: close\r\n");
    if (r->flags & 0x80000000UL /* INTERNET_FLAG_RELOAD */) n += wsprintfA(q + n, "Pragma: no-cache\r\n");
    if (optlen || !lstrcmpiA(r->verb, "POST") || !lstrcmpiA(r->verb, "PUT"))
        if (!r->reqhdr || !strstr(r->reqhdr, "Content-Length:")) n += wsprintfA(q + n, "Content-Length: %lu\r\n", (unsigned long)optlen);
    if (r->reqhdrlen) { memcpy(q + n, r->reqhdr, (size_t)r->reqhdrlen); n += r->reqhdrlen; }
    if (extra && exlen > 0) {
        int k = exlen;
        while (k > 0 && (extra[k - 1] == '\r' || extra[k - 1] == '\n' || extra[k - 1] == 0)) k--;
        if (k > 0) { memcpy(q + n, extra, (size_t)k); n += k; q[n++] = '\r'; q[n++] = '\n'; }
    }
    q[n++] = '\r'; q[n++] = '\n';
    if (!sendall(r->s, q, n, s->tsend) || (optlen && opt && !sendall(r->s, (const char *)opt, (int)optlen, s->tsend))) {
        free101(q); close101(r); SetLastError(E_RESET); return FALSE;
    }
    free101(q);
    r->sent = 1;
    if (headers_only) return TRUE;
    return readhead101(r);
}

/* follow a redirect of GET / HEAD to http:// on the same request handle */
static BOOL follow101(RX101 *r, const char *extra, int exlen);

static BOOL sendreq101(RX101 *r, const char *extra, int exlen, const void *opt, DWORD optlen)
{
    if (!send101(r, extra, exlen, opt, optlen, 0)) return FALSE;
    if (!(r->flags & 0x00200000UL /* NO_AUTO_REDIRECT */) &&
        (r->status == 301 || r->status == 302 || r->status == 303 || r->status == 307 || r->status == 308) &&
        (!lstrcmpiA(r->verb, "GET") || !lstrcmpiA(r->verb, "HEAD")))
        return follow101(r, extra, exlen);
    return TRUE;
}
REXAPI BOOL WINAPI rex_HttpSendRequestA(HANDLE req, LPCSTR h, DWORD hl, LPVOID opt, DWORD ol)
{
    RX101 *r = get101(req, T_REQUEST);
    if (!r) return FALSE;
    return sendreq101(r, h, h ? (hl == (DWORD)-1 ? (int)strlen(h) : (int)hl) : 0, opt, ol);
}
REXAPI BOOL WINAPI rex_HttpSendRequestW(HANDLE req, LPCWSTR h, DWORD hl, LPVOID opt, DWORD ol)
{
    RX101 *r = get101(req, T_REQUEST); char *a; BOOL ok;
    if (!r) return FALSE;
    a = h ? dupwn101(h, hl) : NULL;
    ok = sendreq101(r, a, a ? (int)strlen(a) : 0, opt, ol);
    free101(a);
    return ok;
}

/* HttpSendRequestEx: the body comes by InternetWriteFile and goes at HttpEndRequest */
typedef struct { DWORD dwStructSize; void *Next; LPCSTR lpcszHeader; DWORD dwHeadersLength, dwHeadersTotal;
                 LPVOID lpvBuffer; DWORD dwBufferLength, dwBufferTotal, dwOffsetLow, dwOffsetHigh; } RX101_IB;
static BOOL sendex101(RX101 *r, const char *h, int hl, const void *b, DWORD bl)
{
    reset101(r);
    r->bodylen = 0; r->exmode = 1;
    if (h && hl && !addheaders101(r, h, hl, 0)) return FALSE;
    if (b && bl) {
        r->body = (char *)HeapAlloc(GetProcessHeap(), 0, bl);
        if (!r->body) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
        memcpy(r->body, b, bl); r->bodylen = r->bodycap = bl;
    }
    if ((r->flags & 0x00800000UL) || r->parent->port == 443) { SetLastError(E_SECURE); return FALSE; }
    return TRUE;
}
REXAPI BOOL WINAPI rex_HttpSendRequestExA(HANDLE req, const void *in, void *out, DWORD fl, DWORD_PTR ctx)
{
    RX101 *r = get101(req, T_REQUEST); const RX101_IB *ib = (const RX101_IB *)in;
    (void)out; (void)fl; (void)ctx;
    if (!r) return FALSE;
    return sendex101(r, ib ? ib->lpcszHeader : NULL, ib && ib->lpcszHeader ? (ib->dwHeadersLength == (DWORD)-1 ? -1 : (int)ib->dwHeadersLength) : 0,
                     ib ? ib->lpvBuffer : NULL, ib ? ib->dwBufferLength : 0);
}
REXAPI BOOL WINAPI rex_HttpSendRequestExW(HANDLE req, const void *in, void *out, DWORD fl, DWORD_PTR ctx)
{
    RX101 *r = get101(req, T_REQUEST); const RX101_IB *ib = (const RX101_IB *)in; char *a = NULL; BOOL ok;
    (void)out; (void)fl; (void)ctx;
    if (!r) return FALSE;
    if (ib && ib->lpcszHeader) a = dupwn101((LPCWSTR)ib->lpcszHeader, ib->dwHeadersLength);
    ok = sendex101(r, a, a ? -1 : 0, ib ? ib->lpvBuffer : NULL, ib ? ib->dwBufferLength : 0);
    free101(a);
    return ok;
}
REXAPI BOOL WINAPI rex_InternetWriteFile(HANDLE req, LPCVOID b, DWORD n, LPDWORD done)
{
    RX101 *r = get101(req, T_REQUEST);
    if (!r) return FALSE;
    if (!r->exmode || r->sent) { SetLastError(E_HANDLE_STATE); return FALSE; }
    if (r->bodylen + n > r->bodycap) {
        DWORD nc = r->bodycap ? r->bodycap : 4096; char *g;
        while (nc < r->bodylen + n) nc *= 2;
        g = (char *)HeapAlloc(GetProcessHeap(), 0, nc);
        if (!g) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
        if (r->bodylen) memcpy(g, r->body, r->bodylen);
        free101(r->body); r->body = g; r->bodycap = nc;
    }
    if (n) memcpy(r->body + r->bodylen, b, n);
    r->bodylen += n;
    if (done) *done = n;
    return TRUE;
}
static BOOL endreq101(HANDLE req)
{
    RX101 *r = get101(req, T_REQUEST); BOOL ok;
    if (!r) return FALSE;
    if (!r->exmode) { SetLastError(E_HANDLE_STATE); return FALSE; }
    ok = sendreq101(r, NULL, 0, r->body, r->bodylen);
    r->exmode = 0;
    return ok;
}
REXAPI BOOL WINAPI rex_HttpEndRequestA(HANDLE req, void *out, DWORD fl, DWORD_PTR ctx) { (void)out; (void)fl; (void)ctx; return endreq101(req); }
REXAPI BOOL WINAPI rex_HttpEndRequestW(HANDLE req, void *out, DWORD fl, DWORD_PTR ctx) { (void)out; (void)fl; (void)ctx; return endreq101(req); }

/* ---- reading the body ---------------------------------------------------- */
REXAPI BOOL WINAPI rex_InternetReadFile(HANDLE req, LPVOID b, DWORD n, LPDWORD done)
{
    RX101 *r = get101(req, T_REQUEST); DWORD k = 0, err = 0;
    if (!r || !done) { if (r) SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    *done = 0;
    if (!r->sent || !r->resp) { SetLastError(E_HANDLE_STATE); return FALSE; }
    while (k < n) {
        DWORD av, take;
        if (r->hasclen && r->got >= r->clen) break;
        if (r->bpos >= r->blen && !fill101(r, &err)) { if (err && !k) { SetLastError(err); return FALSE; } break; }
        av = (DWORD)(r->blen - r->bpos);
        take = n - k < av ? n - k : av;
        if (r->hasclen && take > r->clen - r->got) take = r->clen - r->got;
        memcpy((char *)b + k, r->buf + r->bpos, take);
        r->bpos += (int)take; k += take; r->got += take;
    }
    *done = k;
    return TRUE;
}
typedef struct { DWORD dwStructSize; void *Next; LPCWSTR lpcszHeader; DWORD dwHeadersLength, dwHeadersTotal;
                 LPVOID lpvBuffer; DWORD dwBufferLength, dwBufferTotal, dwOffsetLow, dwOffsetHigh; } RX101_IBW;
REXAPI BOOL WINAPI rex_InternetReadFileExA(HANDLE req, void *bo, DWORD fl, DWORD_PTR ctx)
{
    RX101_IBW *ib = (RX101_IBW *)bo; DWORD d = 0;
    (void)fl; (void)ctx;
    if (!ib) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (!rex_InternetReadFile(req, ib->lpvBuffer, ib->dwBufferLength, &d)) return FALSE;
    ib->dwBufferLength = d;
    return TRUE;
}
REXAPI BOOL WINAPI rex_InternetReadFileExW(HANDLE req, void *bo, DWORD fl, DWORD_PTR ctx) { return rex_InternetReadFileExA(req, bo, fl, ctx); }
REXAPI BOOL WINAPI rex_InternetQueryDataAvailable(HANDLE req, LPDWORD n, DWORD fl, DWORD_PTR ctx)
{
    RX101 *r = get101(req, T_REQUEST); DWORD err = 0, av;
    (void)fl; (void)ctx;
    if (!r) return FALSE;
    if (!r->sent || !r->resp) { SetLastError(E_HANDLE_STATE); return FALSE; }
    if (r->hasclen && r->got >= r->clen) { if (n) *n = 0; return TRUE; }
    if (r->bpos >= r->blen && !fill101(r, &err) && err) { SetLastError(err); return FALSE; }
    av = (DWORD)(r->blen - r->bpos);
    if (r->hasclen && av > r->clen - r->got) av = r->clen - r->got;
    if (n) *n = av;
    return TRUE;
}

/* ---- HttpQueryInfo ---------------------------------------------------- */
static const char *qname101(DWORD lvl)
{
    switch (lvl) {
    case 0: return "MIME-Version"; case 1: return "Content-Type"; case 2: return "Content-Transfer-Encoding";
    case 3: return "Content-ID"; case 4: return "Content-Description"; case 5: return "Content-Length";
    case 6: return "Content-Language"; case 7: return "Allow"; case 8: return "Public"; case 9: return "Date";
    case 10: return "Expires"; case 11: return "Last-Modified"; case 12: return "Message-ID"; case 13: return "URI";
    case 14: return "Derived-From"; case 15: return "Cost"; case 16: return "Link"; case 17: return "Pragma";
    case 23: return "Connection"; case 24: return "Accept"; case 25: return "Accept-Charset";
    case 26: return "Accept-Encoding"; case 27: return "Accept-Language"; case 28: return "Authorization";
    case 29: return "Content-Encoding"; case 30: return "Forwarded"; case 31: return "From";
    case 32: return "If-Modified-Since"; case 33: return "Location"; case 34: return "Orig-URI";
    case 35: return "Referer"; case 36: return "Retry-After"; case 37: return "Server"; case 38: return "Title";
    case 39: return "User-Agent"; case 40: return "WWW-Authenticate"; case 41: return "Proxy-Authenticate";
    case 42: return "Accept-Ranges"; case 43: return "Set-Cookie"; case 44: return "Cookie";
    case 46: return "Refresh"; case 47: return "Content-Disposition"; case 48: return "Age";
    case 49: return "Cache-Control"; case 50: return "Content-Base"; case 51: return "Content-Location";
    case 52: return "Content-MD5"; case 53: return "Content-Range"; case 54: return "ETag"; case 55: return "Host";
    case 56: return "If-Match"; case 57: return "If-None-Match"; case 58: return "If-Range";
    case 59: return "If-Unmodified-Since"; case 60: return "Max-Forwards"; case 61: return "Proxy-Authorization";
    case 62: return "Range"; case 63: return "Transfer-Encoding"; case 64: return "Upgrade"; case 65: return "Vary";
    case 66: return "Via"; case 67: return "Warning"; case 68: return "Expect"; case 69: return "Proxy-Connection";
    case 70: return "Unless-Modified-Since";
    }
    return NULL;
}
/* the answer as bytes (ANSI) in out, its length; -1 failed; -1000000-need: out too small */
static int query101(RX101 *r, DWORD info, const char *custom, DWORD *idx, char *out, int cap)
{
    DWORD lvl = info & 0xFFFF; int n = 0;
    const char *blk = (info & 0x80000000UL) ? NULL : r->resp;
    const char *v = NULL; int vl = 0;
    if (info & 0x80000000UL) {                  /* HTTP_QUERY_FLAG_REQUEST_HEADERS */
        static char rq[8192];
        int k = wsprintfA(rq, "%s %s HTTP/1.0\r\n", r->verb, r->path);
        if (r->reqhdrlen && k + r->reqhdrlen < (int)sizeof rq - 3) { memcpy(rq + k, r->reqhdr, (size_t)r->reqhdrlen); k += r->reqhdrlen; }
        memcpy(rq + k, "\r\n", 3);
        blk = rq;
    } else if (!r->resp) { SetLastError(E_HANDLE_STATE); return -1; }
    switch (lvl) {
    case 19: if (info & 0x80000000UL) { SetLastError(E_NOT_FOUND); return -1; }
             { const char *sp = strchr(blk, ' '); v = sp ? sp + 1 : ""; vl = 0; while (v[vl] >= '0' && v[vl] <= '9') vl++; } break;
    case 20: if (info & 0x80000000UL) { SetLastError(E_NOT_FOUND); return -1; }
             { const char *sp = strchr(blk, ' '); if (sp) sp = strchr(sp + 1, ' '); v = sp ? sp + 1 : ""; vl = (int)(strstr(v, "\r\n") ? strstr(v, "\r\n") - v : (int)strlen(v)); } break;
    case 18: v = (info & 0x80000000UL) ? "HTTP/1.0" : blk; vl = 8; if (!(info & 0x80000000UL)) { vl = 0; while (v[vl] && v[vl] != ' ') vl++; } break;
    case 45: v = r->verb; vl = (int)strlen(v); break;              /* HTTP_QUERY_REQUEST_METHOD */
    case 21: case 22: {                                            /* RAW_HEADERS(_CRLF) */
        int L = (int)strlen(blk), i;
        while (L >= 2 && blk[L - 1] == '\n' && blk[L - 2] == '\r') L -= 2;
        if (lvl == 22) {                        /* the block, ending in one empty line */
            if (L + 5 > cap) return -1000000 - (L + 5);
            memcpy(out, blk, (size_t)L); memcpy(out + L, "\r\n\r\n", 5);
            return L + 4;
        }
        for (i = 0, n = 0; i < L; i++) {        /* lines NUL-separated, ending in two NULs */
            if (n + 2 > cap) return -1000000 - (L + 2);
            if (blk[i] == '\r' && i + 1 < L && blk[i + 1] == '\n') { out[n++] = 0; i++; }
            else out[n++] = blk[i];
        }
        if (n + 2 > cap) return -1000000 - (n + 2);
        out[n++] = 0; out[n] = 0;
        return n;                               /* the size without the last NUL */
    }
    default: {
        const char *nm = lvl == 65535 ? custom : qname101(lvl);
        DWORD i = idx ? *idx : 0;
        if (!nm || !nm[0]) { SetLastError(lvl == 65535 ? E_NOT_FOUND : E_OPTION); return -1; }
        v = hdrval101(blk, nm, (int)i);
        if (!v) { SetLastError(E_NOT_FOUND); return -1; }
        vl = (int)(strstr(v, "\r\n") ? strstr(v, "\r\n") - v : (int)strlen(v));
        if (idx) (*idx)++;
    } }
    if (vl + 1 > cap) return -1000000 - (vl + 1);
    memcpy(out, v, (size_t)vl); out[vl] = 0;
    return vl;
}
static BOOL queryinfo101(HANDLE req, DWORD info, LPVOID buf, LPDWORD len, LPDWORD idx, int wide)
{
    RX101 *r = get101(req, T_REQUEST); static char tmp[65536]; char custom[256]; int n;
    if (!r) return FALSE;
    if (!len) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    custom[0] = 0;
    if ((info & 0xFFFF) == 65535 && buf) {
        if (wide) WideCharToMultiByte(CP_ACP, 0, (LPCWSTR)buf, -1, custom, sizeof custom, NULL, NULL);
        else cpy101(custom, (const char *)buf, sizeof custom);
    }
    n = query101(r, info, custom, idx, tmp, sizeof tmp);
    if (n == -1) return FALSE;
    if (n <= -1000000) { SetLastError(ERROR_INSUFFICIENT_BUFFER); *len = (DWORD)(-1000000 - n) * (wide ? 2 : 1); return FALSE; }
    if (info & 0x20000000UL) {                  /* HTTP_QUERY_FLAG_NUMBER */
        if (*len < sizeof(DWORD) || !buf) { *len = sizeof(DWORD); SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
        *(DWORD *)buf = num101(tmp); *len = sizeof(DWORD);
        return TRUE;
    }
    if (info & 0x40000000UL) { SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }   /* FLAG_SYSTEMTIME */
    if (wide) {
        int lvl = (int)(info & 0xFFFF);
        int nw = MultiByteToWideChar(CP_ACP, 0, tmp, n + 1, NULL, 0);
        (void)lvl;
        if (!buf || (DWORD)nw * 2 > *len) { *len = (DWORD)nw * 2; SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
        MultiByteToWideChar(CP_ACP, 0, tmp, n + 1, (LPWSTR)buf, nw);
        *len = (DWORD)(nw - 1) * 2;
    } else {
        int need = n + 1;
        if (!buf || (DWORD)need > *len) { *len = (DWORD)need; SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
        memcpy(buf, tmp, (size_t)need);
        *len = (DWORD)n;
    }
    return TRUE;
}
REXAPI BOOL WINAPI rex_HttpQueryInfoA(HANDLE req, DWORD info, LPVOID buf, LPDWORD len, LPDWORD idx) { return queryinfo101(req, info, buf, len, idx, 0); }
REXAPI BOOL WINAPI rex_HttpQueryInfoW(HANDLE req, DWORD info, LPVOID buf, LPDWORD len, LPDWORD idx) { return queryinfo101(req, info, buf, len, idx, 1); }

/* ---- InternetCrackUrl ----------------------------------------------- */
typedef struct {
    DWORD dwStructSize; LPSTR lpszScheme; DWORD dwSchemeLength; int nScheme;
    LPSTR lpszHostName; DWORD dwHostNameLength; WORD nPort;
    LPSTR lpszUserName; DWORD dwUserNameLength; LPSTR lpszPassword; DWORD dwPasswordLength;
    LPSTR lpszUrlPath; DWORD dwUrlPathLength; LPSTR lpszExtraInfo; DWORD dwExtraInfoLength;
} RX101_UC;

typedef struct { int off[6], len[6]; int scheme; WORD port; } RX101_PARTS;   /* scheme host user pass path extra */

static int crack101(const char *u, int L, RX101_PARTS *p)
{
    int i = 0, se, hs, he, ae;
    memset(p, 0, sizeof *p);
    while (i < L && u[i] != ':' && u[i] != '/') i++;
    if (i >= L || u[i] != ':') return 0;
    se = i;
    p->off[0] = 0; p->len[0] = se;
    if (se == 4 && ieq101(u, "http", 4)) { p->scheme = 3; p->port = 80; }
    else if (se == 5 && ieq101(u, "https", 5)) { p->scheme = 4; p->port = 443; }
    else if (se == 3 && ieq101(u, "ftp", 3)) { p->scheme = 1; p->port = 21; }
    else if (se == 4 && ieq101(u, "file", 4)) { p->scheme = 5; p->port = 0; }
    else { p->scheme = 0; p->port = 0; }
    i = se + 1;
    if (i + 1 < L && u[i] == '/' && u[i + 1] == '/') i += 2;
    hs = i;
    for (ae = hs; ae < L && u[ae] != '/' && u[ae] != '?' && u[ae] != '#'; ae++) ;
    /* user:pass@ */
    for (he = ae - 1; he >= hs && u[he] != '@'; he--) ;
    if (he >= hs) {
        int c;
        for (c = hs; c < he && u[c] != ':'; c++) ;
        p->off[2] = hs; p->len[2] = c - hs;
        if (c < he) { p->off[3] = c + 1; p->len[3] = he - c - 1; }
        hs = he + 1;
    }
    he = ae;
    {   int c = hs;
        if (c < he && u[c] == '[') { while (c < he && u[c] != ']') c++; }
        while (c < he && u[c] != ':') c++;
        p->off[1] = hs; p->len[1] = c - hs;
        if (c < he) p->port = (WORD)num101(u + c + 1); }
    i = ae;
    p->off[4] = i;
    while (i < L && u[i] != '?' && u[i] != '#') i++;
    p->len[4] = i - p->off[4];
    p->off[5] = i; p->len[5] = L - i;
    return 1;
}
static BOOL fill_uc_a(const char *u, int L, RX101_UC *uc)
{
    RX101_PARTS p; int k;
    LPSTR *f[6]; DWORD *l[6];
    if (!crack101(u, L, &p)) { SetLastError(E_SCHEME); return FALSE; }
    f[0] = &uc->lpszScheme; l[0] = &uc->dwSchemeLength; f[1] = &uc->lpszHostName; l[1] = &uc->dwHostNameLength;
    f[2] = &uc->lpszUserName; l[2] = &uc->dwUserNameLength; f[3] = &uc->lpszPassword; l[3] = &uc->dwPasswordLength;
    f[4] = &uc->lpszUrlPath; l[4] = &uc->dwUrlPathLength; f[5] = &uc->lpszExtraInfo; l[5] = &uc->dwExtraInfoLength;
    for (k = 0; k < 6; k++) {
        if (*f[k] && *l[k]) {
            if ((DWORD)p.len[k] + 1 > *l[k]) { *l[k] = (DWORD)p.len[k] + 1; SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
            memcpy(*f[k], u + p.off[k], (size_t)p.len[k]); (*f[k])[p.len[k]] = 0; *l[k] = (DWORD)p.len[k];
        } else if (*l[k]) {
            *f[k] = p.len[k] ? (LPSTR)(u + p.off[k]) : NULL; *l[k] = (DWORD)p.len[k];
        }
    }
    uc->nScheme = p.scheme; uc->nPort = p.port;
    return TRUE;
}
REXAPI BOOL WINAPI rex_InternetCrackUrlA(LPCSTR url, DWORD len, DWORD fl, void *ucp)
{
    (void)fl;
    if (!url || !ucp) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    return fill_uc_a(url, len ? (int)len : (int)strlen(url), (RX101_UC *)ucp);
}
/* the same structure with WCHAR pointers: parsed on the wide string itself */
REXAPI BOOL WINAPI rex_InternetCrackUrlW(LPCWSTR url, DWORD len, DWORD fl, void *ucp)
{
    RX101_UC *uc = (RX101_UC *)ucp; char *a; RX101_PARTS p; int L, k, ok;
    LPWSTR *f[6]; DWORD *l[6];
    (void)fl;
    if (!url || !uc) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    L = len ? (int)len : lstrlenW(url);
    a = (char *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)L + 1);
    if (!a) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    for (k = 0; k < L; k++) a[k] = url[k] < 128 ? (char)url[k] : 'x';   /* the delimiters are ASCII: offsets match */
    a[L] = 0;
    ok = crack101(a, L, &p);
    free101(a);
    if (!ok) { SetLastError(E_SCHEME); return FALSE; }
    f[0] = (LPWSTR *)&uc->lpszScheme; l[0] = &uc->dwSchemeLength; f[1] = (LPWSTR *)&uc->lpszHostName; l[1] = &uc->dwHostNameLength;
    f[2] = (LPWSTR *)&uc->lpszUserName; l[2] = &uc->dwUserNameLength; f[3] = (LPWSTR *)&uc->lpszPassword; l[3] = &uc->dwPasswordLength;
    f[4] = (LPWSTR *)&uc->lpszUrlPath; l[4] = &uc->dwUrlPathLength; f[5] = (LPWSTR *)&uc->lpszExtraInfo; l[5] = &uc->dwExtraInfoLength;
    for (k = 0; k < 6; k++) {
        if (*f[k] && *l[k]) {
            if ((DWORD)p.len[k] + 1 > *l[k]) { *l[k] = (DWORD)p.len[k] + 1; SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
            memcpy(*f[k], url + p.off[k], (size_t)p.len[k] * 2); (*f[k])[p.len[k]] = 0; *l[k] = (DWORD)p.len[k];
        } else if (*l[k]) {
            *f[k] = p.len[k] ? (LPWSTR)(url + p.off[k]) : NULL; *l[k] = (DWORD)p.len[k];
        }
    }
    uc->nScheme = p.scheme; uc->nPort = p.port;
    return TRUE;
}

/* ---- redirects and InternetOpenUrl ----------------------------------- */
static BOOL follow101(RX101 *r, const char *extra, int exlen)
{
    int hop;
    for (hop = 0; hop < 5; hop++) {
        const char *loc = hdrval101(r->resp, "Location", 0);
        char url[2048]; int L; RX101_PARTS p; RX101 *c = r->parent;
        if (!loc) return TRUE;
        L = (int)(strstr(loc, "\r\n") ? strstr(loc, "\r\n") - loc : (int)strlen(loc));
        if (L >= (int)sizeof url) return TRUE;
        memcpy(url, loc, (size_t)L); url[L] = 0;
        if (url[0] == '/') {                    /* same server */
            cpy101(r->path, url, sizeof r->path);
        } else {
            if (!crack101(url, L, &p) || p.scheme != 3 || p.len[1] <= 0 || p.len[1] >= (int)sizeof c->host) return TRUE;   /* https: the 30x is the answer */
            memcpy(c->host, url + p.off[1], (size_t)p.len[1]); c->host[p.len[1]] = 0;
            c->port = p.port ? p.port : 80;
            if (p.len[4] + p.len[5] <= 0) cpy101(r->path, "/", sizeof r->path);
            else { int pl = p.len[4] + p.len[5]; if (pl >= (int)sizeof r->path) return TRUE; memcpy(r->path, url + p.off[4], (size_t)pl); r->path[pl] = 0; if (r->path[0] != '/') { memmove(r->path + 1, r->path, (size_t)pl + 1); r->path[0] = '/'; } }
        }
        if (r->status == 303) cpy101(r->verb, "GET", sizeof r->verb);
        if (!send101(r, extra, exlen, NULL, 0, 0)) return FALSE;
        if (!(r->status == 301 || r->status == 302 || r->status == 303 || r->status == 307 || r->status == 308)) return TRUE;
    }
    return TRUE;
}
static HANDLE openurl101(HANDLE ses, const char *url, const char *hdr, int hl, DWORD flags, DWORD_PTR ctx)
{
    RX101 *s = get101(ses, T_SESSION), *c, *r;
    RX101_PARTS p; char host[256], path[2048]; int L;
    if (!s) return NULL;
    if (!url) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    L = (int)strlen(url);
    if (!crack101(url, L, &p)) { SetLastError(E_SCHEME); return NULL; }
    if (p.scheme == 4) { SetLastError(E_SECURE); return NULL; }
    if (p.scheme != 3) { SetLastError(E_SCHEME); return NULL; }
    if (p.len[1] <= 0 || p.len[1] >= (int)sizeof host) { SetLastError(E_INVALID_URL); return NULL; }
    memcpy(host, url + p.off[1], (size_t)p.len[1]); host[p.len[1]] = 0;
    if (p.len[4] + p.len[5] <= 0 || p.len[4] + p.len[5] >= (int)sizeof path) cpy101(path, "/", sizeof path);
    else { memcpy(path, url + p.off[4], (size_t)(p.len[4] + p.len[5])); path[p.len[4] + p.len[5]] = 0; }
    c = (RX101 *)connect_h(ses, host, p.port, NULL, NULL, 3, flags, ctx);
    if (!c) return NULL;
    r = (RX101 *)request_h((HANDLE)c, "GET", path, flags, ctx);
    if (!r) { rex_InternetCloseHandle((HANDLE)c); return NULL; }
    r->flags |= 0x40000000UL;                   /* this request owns its connect handle */
    if (!sendreq101(r, hdr, hl, NULL, 0)) {
        DWORD e = GetLastError();
        rex_InternetCloseHandle((HANDLE)r);
        SetLastError(e);
        return NULL;
    }
    return (HANDLE)r;
}
REXAPI HANDLE WINAPI rex_InternetOpenUrlA(HANDLE ses, LPCSTR url, LPCSTR hdr, DWORD hl, DWORD flags, DWORD_PTR ctx)
{
    return openurl101(ses, url, hdr, hdr ? (hl == (DWORD)-1 ? (int)strlen(hdr) : (int)hl) : 0, flags, ctx);
}
REXAPI HANDLE WINAPI rex_InternetOpenUrlW(HANDLE ses, LPCWSTR url, LPCWSTR hdr, DWORD hl, DWORD flags, DWORD_PTR ctx)
{
    char *u = dupw101(url), *h = hdr ? dupwn101(hdr, hl) : NULL; HANDLE r;
    r = openurl101(ses, u, h, h ? (int)strlen(h) : 0, flags, ctx);
    free101(u); free101(h);
    return r;
}

/* ---- closing, callbacks, options ------------------------------------- */
REXAPI BOOL WINAPI rex_InternetCloseHandle(HANDLE h)
{
    RX101 *r = get101(h, 0);
    if (!r) return FALSE;
    if (r->cb) { HANDLE hh = h; r->cb(h, r->ctx, 70 /* INTERNET_STATUS_HANDLE_CLOSING */, &hh, sizeof hh); }
    if (r->type == T_REQUEST) {
        RX101 *own = (r->flags & 0x40000000UL) ? r->parent : NULL;
        reset101(r);
        free101(r->reqhdr); free101(r->body);
        r->magic = 0;
        HeapFree(GetProcessHeap(), 0, r);
        if (own) { own->magic = 0; HeapFree(GetProcessHeap(), 0, own); }
        return TRUE;
    }
    r->magic = 0;
    HeapFree(GetProcessHeap(), 0, r);
    return TRUE;
}
static RX101_CB setcb101(HANDLE h, RX101_CB cb)
{
    RX101 *r = get101(h, 0); RX101_CB old;
    if (!r) return (RX101_CB)(LONG_PTR)-1;      /* INTERNET_INVALID_STATUS_CALLBACK */
    old = r->cb; r->cb = cb;
    return old;
}
REXAPI void *WINAPI rex_InternetSetStatusCallbackA(HANDLE h, void *cb) { return (void *)setcb101(h, (RX101_CB)cb); }
REXAPI void *WINAPI rex_InternetSetStatusCallbackW(HANDLE h, void *cb) { return (void *)setcb101(h, (RX101_CB)cb); }
REXAPI void *WINAPI rex_InternetSetStatusCallback(HANDLE h, void *cb) { return (void *)setcb101(h, (RX101_CB)cb); }

static RX101 *session101(HANDLE h)
{
    RX101 *r = get101(h, 0);
    while (r && r->parent) r = r->parent;
    return r;
}
static BOOL setopt101(HANDLE h, DWORD opt, LPVOID b, DWORD n)
{
    RX101 *s; DWORD v;
    if (!h) return TRUE;                        /* process-wide settings: accepted */
    s = session101(h);
    if (!s) return FALSE;
    if (!b || n < 4) return TRUE;
    v = *(DWORD *)b;
    switch (opt) {
    case 2: s->tconnect = v; break;             /* INTERNET_OPTION_CONNECT_TIMEOUT */
    case 5: case 7: s->tsend = v; break;        /* (CONTROL_)SEND_TIMEOUT, DATA_SEND_TIMEOUT */
    case 6: case 8: s->trecv = v; break;        /* (CONTROL_)RECEIVE_TIMEOUT, DATA_RECEIVE_TIMEOUT */
    }
    return TRUE;                                /* other options: no effect on a synchronous HTTP/1.0 client */
}
REXAPI BOOL WINAPI rex_InternetSetOptionA(HANDLE h, DWORD opt, LPVOID b, DWORD n) { return setopt101(h, opt, b, n); }
REXAPI BOOL WINAPI rex_InternetSetOptionW(HANDLE h, DWORD opt, LPVOID b, DWORD n) { return setopt101(h, opt, b, n); }
static BOOL qopt101(HANDLE h, DWORD opt, LPVOID b, LPDWORD n, int wide)
{
    RX101 *s = h ? session101(h) : NULL; DWORD v;
    if (!n) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    switch (opt) {
    case 2: v = s ? s->tconnect : 60000; break;
    case 5: case 7: v = s ? s->tsend : 60000; break;
    case 6: case 8: v = s ? s->trecv : 60000; break;
    case 31: v = 0; break;                      /* SECURITY_FLAGS */
    case 9: { RX101 *r = h ? get101(h, 0) : NULL;   /* HANDLE_TYPE: INTERNET, CONNECT_HTTP, HTTP_REQUEST */
              if (!r) return FALSE;
              v = r->type == T_SESSION ? 1 : r->type == T_CONNECT ? 3 : 13; break; }
    case 34: {                                  /* URL of a request */
        RX101 *r = h ? get101(h, T_REQUEST) : NULL; char u[2400]; int L;
        if (!r) { SetLastError(E_OPTION); return FALSE; }
        L = wsprintfA(u, "http://%s:%u%s", r->parent->host, (unsigned)r->parent->port, r->path);
        if (wide) {
            if (!b || *n < (DWORD)(L + 1) * 2) { *n = (DWORD)(L + 1) * 2; SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
            MultiByteToWideChar(CP_ACP, 0, u, -1, (LPWSTR)b, L + 1); *n = (DWORD)L * 2;
        } else {
            if (!b || *n < (DWORD)L + 1) { *n = (DWORD)L + 1; SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
            memcpy(b, u, (size_t)L + 1); *n = (DWORD)L;
        }
        return TRUE; }
    default: SetLastError(E_OPTION); return FALSE;
    }
    if (!b || *n < 4) { *n = 4; SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    *(DWORD *)b = v; *n = 4;
    return TRUE;
}
REXAPI BOOL WINAPI rex_InternetQueryOptionA(HANDLE h, DWORD opt, LPVOID b, LPDWORD n) { return qopt101(h, opt, b, n, 0); }
REXAPI BOOL WINAPI rex_InternetQueryOptionW(HANDLE h, DWORD opt, LPVOID b, LPDWORD n) { return qopt101(h, opt, b, n, 1); }

/* ---- connected state ------------------------------------------------- */
/* a LAN connection when this host has an address other than loopback */
static int online101(void)
{
    typedef int (WINAPI *PN)(char *, int);
    typedef RX101_HE *(WINAPI *PH)(const char *);
    PN gn = (PN)wsf("gethostname"); PH gh = (PH)wsf("gethostbyname");
    char nm[256]; RX101_HE *h; int i;
    if (!gn || !gh || gn(nm, sizeof nm) != 0) return 0;
    h = gh(nm);
    if (!h || h->len != 4 || !h->addr) return 0;
    for (i = 0; h->addr[i]; i++) if ((BYTE)h->addr[i][0] != 127) return 1;
    return 0;
}
REXAPI BOOL WINAPI rex_InternetGetConnectedState(LPDWORD fl, DWORD res)
{
    int on = online101();
    (void)res;
    if (fl) *fl = on ? 0x02 /* LAN */ | 0x20 /* CONFIGURED */ : 0x20;
    return on ? TRUE : FALSE;
}
REXAPI BOOL WINAPI rex_InternetGetConnectedStateExA(LPDWORD fl, LPSTR name, DWORD n, DWORD res)
{
    if (name && n) cpy101(name, "LAN Connection", (int)n);
    return rex_InternetGetConnectedState(fl, res);
}
REXAPI BOOL WINAPI rex_InternetGetConnectedStateExW(LPDWORD fl, LPWSTR name, DWORD n, DWORD res)
{
    if (name && n) MultiByteToWideChar(CP_ACP, 0, "LAN Connection", -1, name, (int)n);
    return rex_InternetGetConnectedState(fl, res);
}
REXAPI BOOL WINAPI rex_InternetCheckConnectionA(LPCSTR url, DWORD fl, DWORD res)
{
    (void)url; (void)fl; (void)res;
    if (!online101()) { SetLastError(E_CANNOT_CONNECT); return FALSE; }
    return TRUE;
}
REXAPI BOOL WINAPI rex_InternetCheckConnectionW(LPCWSTR url, DWORD fl, DWORD res) { (void)url; return rex_InternetCheckConnectionA(NULL, fl, res); }
