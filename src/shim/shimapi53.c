/*
 * shimapi53.c - RetroExtender shim: a WinHTTP transport over the system's
 *               WinINet, for systems without WINHTTP.DLL
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * WinHTTP came with Windows 2000 SP3 and XP.  Windows 98 / ME, NT 4.0 and
 * Windows 2000 before SP3 have WinINet (Internet Explorer's HTTP client,
 * with its TLS through SChannel) but no WinHTTP: programs that use WinHTTP -
 * update checks, license and download clients, the engines of disc tools,
 * .NET-less installers - had no network at all (until now REXSHIM answered
 * ERROR_NOT_SUPPORTED from WinHttpConnect on).  This batch carries the
 * WinHTTP calls to WinINet:
 *
 *   WinHttpOpen -> InternetOpen (access types: default/automatic proxy ->
 *     the user's Internet settings, no proxy, named proxy), WinHttpConnect
 *     -> InternetConnect, WinHttpOpenRequest -> HttpOpenRequest
 *     (WINHTTP_FLAG_SECURE, BYPASS_PROXY_CACHE; never Internet Explorer's
 *     cache, cookies or dialogs - WinHTTP has none of them; redirects as
 *     the redirect policy / WINHTTP_DISABLE_REDIRECTS say),
 *   WinHttpAddRequestHeaders, WinHttpSendRequest (HttpSendRequest, or
 *     HttpSendRequestEx when more data follows by WinHttpWriteData),
 *     WinHttpWriteData, WinHttpReceiveResponse (HttpEndRequest after
 *     streamed data), WinHttpQueryHeaders (every level and modifier:
 *     numbers, SYSTEMTIME, custom names, indexes; UTF-16 as WinHTTP gives
 *     them), WinHttpQueryDataAvailable, WinHttpReadData,
 *   WinHttpSetCredentials (server and proxy), WinHttpQueryAuthSchemes,
 *   WinHttpSetOption / WinHttpQueryOption (context value, handle type,
 *     the four timeouts, URL, user agent, proxy, security flags - passed
 *     as the program sets them, REX changes none - redirect policy,
 *     disable/enable features, connection counts), WinHttpSetTimeouts,
 *   WINHTTP_FLAG_ASYNC sessions: the call returns at once and the work runs
 *     on a thread of REX's; the status callback (WinHttpSetStatusCallback)
 *     gets SENDREQUEST_COMPLETE, HEADERS_AVAILABLE, DATA_AVAILABLE,
 *     READ_COMPLETE, WRITE_COMPLETE, REQUEST_ERROR and HANDLE_CLOSING with
 *     the request's context value, filtered by its notification flags,
 *   WinHttpCheckPlatform (TRUE where WinINet is there), WinHttpCreateUrl,
 *   WinHttpTimeFromSystemTime / WinHttpTimeToSystemTime,
 *   WinHttpDetectAutoProxyConfigUrl (no WPAD here: AUTODETECTION_FAILED).
 *
 * Where the system has neither WinHTTP nor WinINet (Windows NT 3.x, Windows
 * 95 without Internet Explorer) WinHttpOpen still makes a session (the proxy
 * functions of shimapi35.c work on it), and WinHttpConnect fails with
 * ERROR_WINHTTP_... as before: there is no HTTP stack of the system's to use.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);   /* shimapi25.c */

static FARPROC host53(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll), self = GetModuleHandleA("REXSHIM.DLL");
    FARPROC f; MEMORY_BASIC_INFORMATION mi; DWORD e = GetLastError();
    if (!m) m = rexsh_host_lib(dll);
    f = m ? GetProcAddress(m, fn) : NULL;
    SetLastError(e);
    if (f && self && VirtualQuery((LPCVOID)f, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) return NULL;
    return f;
}
#define WH(fn) host53("WINHTTP.DLL", fn)
#define WI(fn) host53("WININET.DLL", fn)

/* WinINet, the ANSI calls (Windows 9x has no working W ones before IE 5) */
typedef void *HI;
typedef HI   (WINAPI *I_OPEN)(LPCSTR, DWORD, LPCSTR, LPCSTR, DWORD);
typedef HI   (WINAPI *I_CONNECT)(HI, LPCSTR, WORD, LPCSTR, LPCSTR, DWORD, DWORD, DWORD_PTR);
typedef HI   (WINAPI *I_OPENREQ)(HI, LPCSTR, LPCSTR, LPCSTR, LPCSTR, LPCSTR *, DWORD, DWORD_PTR);
typedef BOOL (WINAPI *I_ADDHDR)(HI, LPCSTR, DWORD, DWORD);
typedef BOOL (WINAPI *I_SEND)(HI, LPCSTR, DWORD, LPVOID, DWORD);
typedef BOOL (WINAPI *I_SENDEX)(HI, void *, void *, DWORD, DWORD_PTR);
typedef BOOL (WINAPI *I_END)(HI, void *, DWORD, DWORD_PTR);
typedef BOOL (WINAPI *I_QUERY)(HI, DWORD, LPVOID, LPDWORD, LPDWORD);
typedef BOOL (WINAPI *I_AVAIL)(HI, LPDWORD, DWORD, DWORD_PTR);
typedef BOOL (WINAPI *I_READ)(HI, LPVOID, DWORD, LPDWORD);
typedef BOOL (WINAPI *I_WRITE)(HI, LPCVOID, DWORD, LPDWORD);
typedef BOOL (WINAPI *I_CLOSE)(HI);
typedef BOOL (WINAPI *I_SETOPT)(HI, DWORD, LPVOID, DWORD);
typedef BOOL (WINAPI *I_QUERYOPT)(HI, DWORD, LPVOID, LPDWORD);

#define E53_INVALID_OPTION      12009
#define E53_INCORRECT_HANDLE    12018
#define E53_INCORRECT_STATE     12019
#define E53_CANNOT_CONNECT      12029
#define E53_HEADER_NOT_FOUND    12150
#define E53_AUTODETECT_FAILED   12180
#define E53_NOT_INITIALIZED     12172
#define E53_OPERATION_CANCELLED 12017
#define E53_INTERNAL            12004

#define K53_SESSION 1
#define K53_CONNECT 2
#define K53_REQUEST 3
#define M53 0x52584854UL                               /* 'RXHT': shimapi35.c knows the layout's first two fields */

typedef void (CALLBACK *W53_CB)(HANDLE, DWORD_PTR, DWORD, LPVOID, DWORD);
typedef struct H53 {
    DWORD magic, kind;
    DWORD tresolve, tconnect, tsend, treceive;
    DWORD_PTR ctx;
    struct H53 *parent;
    HI inet;                                           /* WinINet handle (NULL: no transport) */
    DWORD flags;                                       /* session: WinHttpOpen flags */
    W53_CB cb; DWORD cbmask;
    DWORD redirect;                                    /* 0 never, 1 disallow https->http, 2 always */
    DWORD features;                                    /* WINHTTP_DISABLE_* given */
    int streaming;                                     /* HttpSendRequestEx used: HttpEndRequest pending */
    LONG busy;                                         /* an async operation runs */
    HANDLE thread;
} H53;

H53 *rexsh_wh_valid(HANDLE h)                           /* shimapi35.c: the proxy functions' session check */
{
    H53 *w = (H53 *)h;
    if (!w || IsBadReadPtr(w, 8) || w->magic != M53) return NULL;
    return w;
}
static H53 *hv53(HANDLE h, DWORD kind)
{
    H53 *w = rexsh_wh_valid(h);
    if (!w) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    if (kind && w->kind != kind) { SetLastError(E53_INCORRECT_HANDLE); return NULL; }
    return w;
}
static H53 *session53(H53 *w) { while (w && w->kind != K53_SESSION) w = w->parent; return w; }
static int async53(H53 *w) { H53 *s = session53(w); return s && (s->flags & 0x10000000UL); }

static char *w2a53(LPCWSTR w, int n)
{
    int need; char *a;
    if (!w) return NULL;
    need = WideCharToMultiByte(CP_ACP, 0, w, n, NULL, 0, NULL, NULL);
    a = (char *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)need + 2);
    if (!a) return NULL;
    WideCharToMultiByte(CP_ACP, 0, w, n, a, need, NULL, NULL);
    a[need] = 0;
    return a;
}
static void free53(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
static void zero53(char *p, size_t n) { volatile char *v = p; while (n--) *v++ = 0; }

/* ---- the status callback -------------------------------------------------- */
static void notify53(H53 *h, DWORD status, LPVOID info, DWORD len)
{
    W53_CB cb = h->cb; DWORD mask = h->cbmask; H53 *p;
    for (p = h; !cb && p; p = p->parent) { cb = p->cb; mask = p->cbmask; }   /* inherited from the parent */
    if (cb && (mask & status)) cb((HANDLE)h, h->ctx, status, info, len);
}
typedef struct { DWORD_PTR api; DWORD err; } A53_RESULT;
static void fail53(H53 *h, DWORD api, DWORD err)
{
    A53_RESULT r; r.api = api; r.err = err;
    notify53(h, 0x00200000UL /* REQUEST_ERROR */, &r, sizeof r);
}

REXAPI W53_CB WINAPI rex_WinHttpSetStatusCallback(HANDLE h, W53_CB cb, DWORD flags, DWORD_PTR res)
{
    typedef W53_CB (WINAPI *P)(HANDLE, W53_CB, DWORD, DWORD_PTR);
    P f = (P)WH("WinHttpSetStatusCallback");
    H53 *w; W53_CB old;
    if (f) return f(h, cb, flags, res);
    w = hv53(h, 0);
    if (!w) return (W53_CB)(LONG_PTR)-1;                /* WINHTTP_INVALID_STATUS_CALLBACK */
    old = w->cb; w->cb = cb; w->cbmask = flags;
    return old;
}

/* ---- handles -------------------------------------------------------------- */
static H53 *new53(DWORD kind, H53 *parent)
{
    H53 *w = (H53 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *w);
    if (!w) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    w->magic = M53; w->kind = kind; w->parent = parent;
    if (parent) {
        w->tresolve = parent->tresolve; w->tconnect = parent->tconnect;
        w->tsend = parent->tsend; w->treceive = parent->treceive;
        w->redirect = parent->redirect; w->features = parent->features;
    } else { w->tresolve = 0; w->tconnect = 60000; w->tsend = 30000; w->treceive = 30000; w->redirect = 1; }
    return w;
}
static void timeouts53(H53 *w)
{
    I_SETOPT so = (I_SETOPT)WI("InternetSetOptionA");
    DWORD v;
    if (!so || !w->inet) return;
    v = w->tconnect; so(w->inet, 2 /* CONNECT_TIMEOUT */, &v, sizeof v);
    v = w->tsend; so(w->inet, 5 /* SEND_TIMEOUT */, &v, sizeof v);
    v = w->treceive; so(w->inet, 6 /* RECEIVE_TIMEOUT */, &v, sizeof v);
    v = w->tsend; so(w->inet, 7 /* DATA_SEND_TIMEOUT */, &v, sizeof v);
    v = w->treceive; so(w->inet, 8 /* DATA_RECEIVE_TIMEOUT */, &v, sizeof v);
}

REXAPI HANDLE WINAPI rex_WinHttpOpen(LPCWSTR agent, DWORD access, LPCWSTR proxy, LPCWSTR bypass, DWORD flags)
{
    typedef HANDLE (WINAPI *P)(LPCWSTR, DWORD, LPCWSTR, LPCWSTR, DWORD);
    P f = (P)WH("WinHttpOpen");
    I_OPEN io = (I_OPEN)WI("InternetOpenA");
    H53 *w; char *a, *px, *bp; DWORD ia;
    if (f) return f(agent, access, proxy, bypass, flags);
    w = new53(K53_SESSION, NULL);
    if (!w) return NULL;
    w->flags = flags;
    if (io) {
        ia = access == 1 ? 1 : access == 3 ? 3 : 0;   /* NO_PROXY -> DIRECT, NAMED -> PROXY, else PRECONFIG */
        a = w2a53(agent, -1); px = w2a53(proxy, -1); bp = w2a53(bypass, -1);
        w->inet = io(a ? a : "", ia, ia == 3 ? px : NULL, ia == 3 ? bp : NULL, 0);
        if (!w->inet) rexsh_trace("WinHttpOpen: InternetOpen failed", a ? a : "", GetLastError(), 0);
        free53(a); free53(px); free53(bp);
        timeouts53(w);
    }
    return (HANDLE)w;
}

REXAPI BOOL WINAPI rex_WinHttpCloseHandle(HANDLE h)
{
    typedef BOOL (WINAPI *P)(HANDLE);
    P f = (P)WH("WinHttpCloseHandle");
    I_CLOSE ic = (I_CLOSE)WI("InternetCloseHandle");
    H53 *w; HANDLE th;
    if (f) return f(h);
    w = hv53(h, 0);
    if (!w) return FALSE;
    if (w->inet && ic) ic(w->inet);                    /* also ends a pending WinINet call */
    th = w->thread;
    if (th) { WaitForSingleObject(th, 30000); CloseHandle(th); }
    notify53(w, 0x00000800UL /* HANDLE_CLOSING */, &h, sizeof h);
    w->magic = 0;
    HeapFree(GetProcessHeap(), 0, w);
    return TRUE;
}

REXAPI BOOL WINAPI rex_WinHttpCheckPlatform(void)
{
    typedef BOOL (WINAPI *P)(void);
    P f = (P)WH("WinHttpCheckPlatform");
    if (f) return f();
    return WI("InternetOpenA") != NULL;
}

REXAPI HANDLE WINAPI rex_WinHttpConnect(HANDLE s, LPCWSTR server, WORD port, DWORD res)
{
    typedef HANDLE (WINAPI *P)(HANDLE, LPCWSTR, WORD, DWORD);
    P f = (P)WH("WinHttpConnect");
    I_CONNECT ic = (I_CONNECT)WI("InternetConnectA");
    H53 *ss, *w; char *a;
    if (f) return f(s, server, port, res);
    ss = hv53(s, K53_SESSION);
    if (!ss) return NULL;
    if (!server || !server[0]) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    if (!ss->inet || !ic) { SetLastError(E53_NOT_INITIALIZED); return NULL; }   /* no WinINet on this system */
    w = new53(K53_CONNECT, ss);
    if (!w) return NULL;
    a = w2a53(server, -1);
    w->inet = ic(ss->inet, a, port, NULL, NULL, 3 /* INTERNET_SERVICE_HTTP */, 0, 0);
    free53(a);
    if (!w->inet) { DWORD e = GetLastError(); HeapFree(GetProcessHeap(), 0, w); SetLastError(e); return NULL; }
    timeouts53(w);
    return (HANDLE)w;
}

REXAPI HANDLE WINAPI rex_WinHttpOpenRequest(HANDLE c, LPCWSTR verb, LPCWSTR obj, LPCWSTR ver, LPCWSTR ref, LPCWSTR *types, DWORD fl)
{
    typedef HANDLE (WINAPI *P)(HANDLE, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR *, DWORD);
    P f = (P)WH("WinHttpOpenRequest");
    I_OPENREQ io = (I_OPENREQ)WI("HttpOpenRequestA");
    H53 *cn, *w; char *v, *o, *vr, *rf, *at[33]; DWORD ifl; int k;
    if (f) return f(c, verb, obj, ver, ref, types, fl);
    cn = hv53(c, K53_CONNECT);
    if (!cn) return NULL;
    if (!io) { SetLastError(E53_NOT_INITIALIZED); return NULL; }
    w = new53(K53_REQUEST, cn);
    if (!w) return NULL;
    /* WinHTTP keeps no cache, no cookies of Internet Explorer and shows no UI;
     * it keeps connections alive */
    ifl = 0x04000000UL /* NO_CACHE_WRITE */ | 0x00080000UL /* NO_COOKIES */ | 0x00000200UL /* NO_UI */ |
          0x00000100UL /* PRAGMA_NOCACHE */ | 0x80000000UL /* RELOAD */ | 0x00400000UL /* KEEP_CONNECTION */;
    if (fl & 0x00800000UL) ifl |= 0x00800000UL;        /* WINHTTP_FLAG_SECURE = INTERNET_FLAG_SECURE */
    if (w->redirect == 0 || (w->features & 2 /* WINHTTP_DISABLE_REDIRECTS */)) ifl |= 0x00200000UL;   /* NO_AUTO_REDIRECT */
    else if (w->redirect == 2) ifl |= 0x00008000UL | 0x00004000UL;   /* ALWAYS: also https -> http */
    v = w2a53(verb, -1); o = w2a53(obj, -1); vr = w2a53(ver, -1); rf = w2a53(ref, -1);
    for (k = 0; types && types[k] && k < 32; k++) at[k] = w2a53(types[k], -1);
    at[k] = NULL;
    w->inet = io(cn->inet, v ? v : "GET", o ? o : "/", vr, rf, (LPCSTR *)(types ? at : NULL), ifl, 0);
    { DWORD e = GetLastError();
      free53(v); free53(o); free53(vr); free53(rf);
      for (k = 0; at[k]; k++) free53(at[k]);
      if (!w->inet) { HeapFree(GetProcessHeap(), 0, w); SetLastError(e); return NULL; } }
    timeouts53(w);
    return (HANDLE)w;
}

/* ---- request operations (run inline, or on REX's thread for async) -------- */
#define API53_RECEIVE 1
#define API53_AVAIL   2
#define API53_READ    3
#define API53_WRITE   4
#define API53_SEND    5
typedef struct {
    H53 *h; int api;
    char *hdrs; DWORD hlen; LPVOID opt; DWORD optlen, total;
    LPVOID buf; DWORD n; LPDWORD out;
} O53;
typedef struct { DWORD size; void *next; LPCSTR hdr; DWORD hlen, htotal; LPVOID buf; DWORD blen, btotal, lo, hi; } IB53;

static BOOL send53(H53 *w, const char *hdrs, DWORD hlen, LPVOID opt, DWORD optlen, DWORD total)
{
    I_SEND hs = (I_SEND)WI("HttpSendRequestA");
    I_SENDEX hx = (I_SENDEX)WI("HttpSendRequestExA");
    I_WRITE iw = (I_WRITE)WI("InternetWriteFile");
    if (total > optlen && hx && iw) {                  /* more data follows by WinHttpWriteData */
        IB53 b; DWORD wr;
        memset(&b, 0, sizeof b);
        b.size = sizeof b; b.hdr = hdrs; b.hlen = hdrs ? hlen : 0; b.htotal = b.hlen; b.btotal = total;
        if (!hx(w->inet, &b, NULL, 0, 0)) return FALSE;
        w->streaming = 1;
        if (opt && optlen && (!iw(w->inet, opt, optlen, &wr) || wr != optlen)) return FALSE;
        return TRUE;
    }
    if (!hs) { SetLastError(E53_NOT_INITIALIZED); return FALSE; }
    w->streaming = 0;
    return hs(w->inet, hdrs, hdrs ? hlen : 0, opt, optlen);
}
static BOOL recv53(H53 *w)
{
    I_END he = (I_END)WI("HttpEndRequestA");
    if (!w->streaming) return TRUE;
    w->streaming = 0;
    return he ? he(w->inet, NULL, 0, 0) : FALSE;
}
static BOOL run53(O53 *o)
{
    H53 *w = o->h; BOOL ok = FALSE; DWORD v = 0;
    switch (o->api) {
    case API53_SEND: ok = send53(w, o->hdrs, o->hlen, o->opt, o->optlen, o->total); break;
    case API53_RECEIVE: ok = recv53(w); break;
    case API53_AVAIL: {
        I_AVAIL qa = (I_AVAIL)WI("InternetQueryDataAvailable");
        ok = qa ? qa(w->inet, &v, 0, 0) : FALSE;
        if (ok && o->out) *o->out = v;
        break; }
    case API53_READ: {
        I_READ rd = (I_READ)WI("InternetReadFile");
        ok = rd ? rd(w->inet, o->buf, o->n, &v) : FALSE;
        if (ok && o->out) *o->out = v;
        break; }
    case API53_WRITE: {
        I_WRITE wr = (I_WRITE)WI("InternetWriteFile");
        ok = wr ? wr(w->inet, o->buf, o->n, &v) : FALSE;
        if (ok && o->out) *o->out = v;
        break; }
    }
    o->n = v;
    return ok;
}
static DWORD WINAPI thread53(LPVOID p)
{
    O53 *o = (O53 *)p; H53 *w = o->h; DWORD e = 0, v;
    BOOL ok = run53(o);
    if (!ok) e = GetLastError();
    InterlockedExchange(&w->busy, 0);
    if (!ok) fail53(w, (DWORD)o->api, e ? e : E53_INTERNAL);
    else switch (o->api) {
    case API53_SEND: notify53(w, 0x00400000UL /* SENDREQUEST_COMPLETE */, NULL, 0); break;
    case API53_RECEIVE: notify53(w, 0x00020000UL /* HEADERS_AVAILABLE */, NULL, 0); break;
    case API53_AVAIL: v = o->n; notify53(w, 0x00040000UL /* DATA_AVAILABLE */, &v, sizeof v); break;
    case API53_READ: notify53(w, 0x00080000UL /* READ_COMPLETE */, o->buf, o->n); break;
    case API53_WRITE: v = o->n; notify53(w, 0x00100000UL /* WRITE_COMPLETE */, &v, sizeof v); break;
    }
    free53(o->hdrs);
    HeapFree(GetProcessHeap(), 0, o);
    return 0;
}
/* inline for a synchronous session, on a thread for an asynchronous one */
static BOOL go53(H53 *w, O53 *tmpl)
{
    O53 *o; DWORD tid;
    if (!w->inet) { SetLastError(E53_INCORRECT_STATE); free53(tmpl->hdrs); return FALSE; }
    if (!async53(w)) { BOOL ok = run53(tmpl); DWORD e = GetLastError(); free53(tmpl->hdrs); SetLastError(e); return ok; }
    if (InterlockedExchange(&w->busy, 1)) { free53(tmpl->hdrs); SetLastError(E53_INCORRECT_STATE); return FALSE; }
    o = (O53 *)HeapAlloc(GetProcessHeap(), 0, sizeof *o);
    if (!o) { w->busy = 0; free53(tmpl->hdrs); SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    *o = *tmpl;
    if (o->out) *o->out = 0;
    o->out = NULL;                                      /* async: results come with the callback */
    if (w->thread) { WaitForSingleObject(w->thread, INFINITE); CloseHandle(w->thread); w->thread = NULL; }
    w->thread = CreateThread(NULL, 0, thread53, o, 0, &tid);
    if (!w->thread) { DWORD e = GetLastError(); w->busy = 0; free53(o->hdrs); HeapFree(GetProcessHeap(), 0, o); SetLastError(e); return FALSE; }
    return TRUE;
}

REXAPI BOOL WINAPI rex_WinHttpAddRequestHeaders(HANDLE h, LPCWSTR hd, DWORD n, DWORD mod)
{
    typedef BOOL (WINAPI *P)(HANDLE, LPCWSTR, DWORD, DWORD);
    P f = (P)WH("WinHttpAddRequestHeaders");
    I_ADDHDR ah = (I_ADDHDR)WI("HttpAddRequestHeadersA");
    H53 *w; char *a; BOOL ok; DWORD e;
    if (f) return f(h, hd, n, mod);
    w = hv53(h, K53_REQUEST);
    if (!w) return FALSE;
    if (!hd) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (!ah || !w->inet) { SetLastError(E53_INCORRECT_STATE); return FALSE; }
    a = w2a53(hd, n == 0xFFFFFFFFUL ? -1 : (int)n);
    if (!a) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    ok = ah(w->inet, a, (DWORD)-1, mod);              /* the ADDREQ flags are WinINet's */
    e = GetLastError(); free53(a); SetLastError(e);
    return ok;
}
REXAPI BOOL WINAPI rex_WinHttpSendRequest(HANDLE h, LPCWSTR hd, DWORD n, LPVOID opt, DWORD optlen, DWORD total, DWORD_PTR ctx)
{
    typedef BOOL (WINAPI *P)(HANDLE, LPCWSTR, DWORD, LPVOID, DWORD, DWORD, DWORD_PTR);
    P f = (P)WH("WinHttpSendRequest");
    H53 *w; O53 o;
    if (f) return f(h, hd, n, opt, optlen, total, ctx);
    w = hv53(h, K53_REQUEST);
    if (!w) return FALSE;
    w->ctx = ctx;
    memset(&o, 0, sizeof o);
    o.h = w; o.api = API53_SEND; o.opt = opt; o.optlen = optlen; o.total = total;
    if (hd && n) { o.hdrs = w2a53(hd, n == 0xFFFFFFFFUL ? -1 : (int)n); o.hlen = o.hdrs ? (DWORD)strlen(o.hdrs) : 0; }
    return go53(w, &o);
}
REXAPI BOOL WINAPI rex_WinHttpWriteData(HANDLE h, LPCVOID b, DWORD n, LPDWORD wr)
{
    typedef BOOL (WINAPI *P)(HANDLE, LPCVOID, DWORD, LPDWORD);
    P f = (P)WH("WinHttpWriteData");
    H53 *w; O53 o;
    if (f) return f(h, b, n, wr);
    w = hv53(h, K53_REQUEST);
    if (!w) return FALSE;
    memset(&o, 0, sizeof o);
    o.h = w; o.api = API53_WRITE; o.buf = (LPVOID)b; o.n = n; o.out = wr;
    return go53(w, &o);
}
REXAPI BOOL WINAPI rex_WinHttpReceiveResponse(HANDLE h, LPVOID res)
{
    typedef BOOL (WINAPI *P)(HANDLE, LPVOID);
    P f = (P)WH("WinHttpReceiveResponse");
    H53 *w; O53 o;
    if (f) return f(h, res);
    w = hv53(h, K53_REQUEST);
    if (!w) return FALSE;
    memset(&o, 0, sizeof o);
    o.h = w; o.api = API53_RECEIVE;
    return go53(w, &o);
}
REXAPI BOOL WINAPI rex_WinHttpQueryDataAvailable(HANDLE h, LPDWORD n)
{
    typedef BOOL (WINAPI *P)(HANDLE, LPDWORD);
    P f = (P)WH("WinHttpQueryDataAvailable");
    H53 *w; O53 o;
    if (f) return f(h, n);
    w = hv53(h, K53_REQUEST);
    if (!w) return FALSE;
    memset(&o, 0, sizeof o);
    o.h = w; o.api = API53_AVAIL; o.out = n;
    return go53(w, &o);
}
REXAPI BOOL WINAPI rex_WinHttpReadData(HANDLE h, LPVOID b, DWORD n, LPDWORD rd)
{
    typedef BOOL (WINAPI *P)(HANDLE, LPVOID, DWORD, LPDWORD);
    P f = (P)WH("WinHttpReadData");
    H53 *w; O53 o;
    if (f) return f(h, b, n, rd);
    w = hv53(h, K53_REQUEST);
    if (!w) return FALSE;
    memset(&o, 0, sizeof o);
    o.h = w; o.api = API53_READ; o.buf = b; o.n = n; o.out = rd;
    return go53(w, &o);
}

/* ---- headers ------------------------------------------------------------- */
static BOOL hq53(H53 *w, DWORD lvl, char **out, DWORD *len, LPDWORD idx, const char *custom)
{
    I_QUERY q = (I_QUERY)WI("HttpQueryInfoA");
    DWORD cap = 1024, n; char *b;
    if (!q) { SetLastError(E53_INCORRECT_STATE); return FALSE; }
    for (;;) {
        DWORD i0 = idx ? *idx : 0;
        b = (char *)HeapAlloc(GetProcessHeap(), 0, cap + 2);
        if (!b) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
        if (custom) { size_t l = strlen(custom); if (l >= cap) l = cap - 1; memcpy(b, custom, l); b[l] = 0; }
        n = cap;
        if (q(w->inet, lvl, b, &n, idx)) { b[n] = b[n + 1] = 0; *out = b; *len = n; return TRUE; }
        HeapFree(GetProcessHeap(), 0, b);
        if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || n <= cap) return FALSE;
        cap = n + 16;
        if (idx) *idx = i0;
    }
}
REXAPI BOOL WINAPI rex_WinHttpQueryHeaders(HANDLE h, DWORD lvl, LPCWSTR name, LPVOID buf, LPDWORD blen, LPDWORD idx)
{
    typedef BOOL (WINAPI *P)(HANDLE, DWORD, LPCWSTR, LPVOID, LPDWORD, LPDWORD);
    P f = (P)WH("WinHttpQueryHeaders");
    I_QUERY q = (I_QUERY)WI("HttpQueryInfoA");
    H53 *w; DWORD mod = lvl & 0xF0000000UL, base = lvl & 0xFFFF;
    if (f) return f(h, lvl, name, buf, blen, idx);
    w = hv53(h, K53_REQUEST);
    if (!w) return FALSE;
    if (!blen) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (!w->inet || !q) { SetLastError(E53_INCORRECT_STATE); return FALSE; }
    if (mod & 0x60000000UL) {                           /* NUMBER / SYSTEMTIME: binary */
        BYTE tmp[32]; DWORD n = sizeof tmp, need = (mod & 0x20000000UL) ? 4 : sizeof(SYSTEMTIME);
        char *c = NULL;
        if (base == 65535) { c = w2a53(name, -1); if (c) { size_t l = strlen(c); if (l >= sizeof tmp) l = sizeof tmp - 1; memcpy(tmp, c, l); tmp[l] = 0; } }
        if (!buf || *blen < need) {
            free53(c);
            *blen = need; SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE;
        }
        if (!q(w->inet, lvl, tmp, &n, idx)) { DWORD e = GetLastError(); free53(c); SetLastError(e); return FALSE; }
        free53(c);
        memcpy(buf, tmp, need); *blen = need;
        return TRUE;
    }
    {
        char *a, *c = NULL; DWORD n, need; int wl;
        DWORD i0 = idx ? *idx : 0;
        if (base == 65535) { c = w2a53(name, -1); if (!c) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; } }
        if (!hq53(w, lvl, &a, &n, idx, c)) { DWORD e = GetLastError(); free53(c); SetLastError(e); return FALSE; }
        free53(c);
        /* RAW_HEADERS (21) is NUL separated with a double NUL: convert all of it */
        if (base == 21) { while (n < 0xFFFF && (a[n] || a[n + 1])) n++; n += 2; }
        wl = MultiByteToWideChar(CP_ACP, 0, a, (int)n, NULL, 0);
        need = (DWORD)(wl + (base == 21 ? 0 : 1)) * 2;
        if (!buf || *blen < need) {
            HeapFree(GetProcessHeap(), 0, a);
            if (idx) *idx = i0;                          /* the index advances only on success */
            *blen = need; SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE;
        }
        MultiByteToWideChar(CP_ACP, 0, a, (int)n, (LPWSTR)buf, wl);
        if (base != 21) ((LPWSTR)buf)[wl] = 0;
        HeapFree(GetProcessHeap(), 0, a);
        *blen = need - 2;                               /* without the terminating NUL, in bytes */
        return TRUE;
    }
}

/* ---- authentication ------------------------------------------------------ */
REXAPI BOOL WINAPI rex_WinHttpSetCredentials(HANDLE h, DWORD target, DWORD scheme, LPCWSTR user, LPCWSTR pass, LPVOID res)
{
    typedef BOOL (WINAPI *P)(HANDLE, DWORD, DWORD, LPCWSTR, LPCWSTR, LPVOID);
    P f = (P)WH("WinHttpSetCredentials");
    I_SETOPT so = (I_SETOPT)WI("InternetSetOptionA");
    H53 *w; char *u, *p; BOOL ok;
    (void)scheme;
    if (f) return f(h, target, scheme, user, pass, res);
    w = hv53(h, K53_REQUEST);
    if (!w) return FALSE;
    if (!so || !w->inet) { SetLastError(E53_INCORRECT_STATE); return FALSE; }
    u = w2a53(user ? user : L"", -1); p = w2a53(pass ? pass : L"", -1);
    ok = u && p &&
         so(w->inet, target ? 43 : 28, u, (DWORD)strlen(u) + 1) &&     /* (PROXY_)USERNAME */
         so(w->inet, target ? 44 : 29, p, (DWORD)strlen(p) + 1);       /* (PROXY_)PASSWORD */
    if (p) zero53(p, strlen(p));
    free53(u); free53(p);
    return ok;
}
static DWORD scheme53(const char *s)
{
    while (*s == ' ') s++;
    if (!rexl_strnicmp(s, "Basic", 5)) return 1;
    if (!rexl_strnicmp(s, "NTLM", 4)) return 2;
    if (!rexl_strnicmp(s, "Passport", 8)) return 4;
    if (!rexl_strnicmp(s, "Digest", 6)) return 8;
    if (!rexl_strnicmp(s, "Negotiate", 9)) return 16;
    return 0;
}
REXAPI BOOL WINAPI rex_WinHttpQueryAuthSchemes(HANDLE h, LPDWORD supp, LPDWORD first, LPDWORD target)
{
    typedef BOOL (WINAPI *P)(HANDLE, LPDWORD, LPDWORD, LPDWORD);
    P f = (P)WH("WinHttpQueryAuthSchemes");
    I_QUERY q = (I_QUERY)WI("HttpQueryInfoA");
    H53 *w; DWORD status = 0, n = sizeof status, lvl, idx = 0, all = 0, one = 0;
    if (f) return f(h, supp, first, target);
    w = hv53(h, K53_REQUEST);
    if (!w) return FALSE;
    if (!supp || !first || !target) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (!q || !w->inet || !q(w->inet, 19 | 0x20000000UL /* STATUS_CODE | NUMBER */, &status, &n, NULL)) { SetLastError(E53_INCORRECT_STATE); return FALSE; }
    lvl = status == 407 ? 41 /* PROXY_AUTHENTICATE */ : 40 /* WWW_AUTHENTICATE */;
    for (;;) {
        char *a; DWORD l, s;
        if (!hq53(w, lvl, &a, &l, &idx, NULL)) break;
        s = scheme53(a);
        HeapFree(GetProcessHeap(), 0, a);
        if (s && !one) one = s;
        all |= s;
        if (idx >= 64) break;
    }
    if (!all) { SetLastError(E53_HEADER_NOT_FOUND); return FALSE; }
    *supp = all; *first = one; *target = status == 407 ? 1 : 0;
    return TRUE;
}

/* ---- options ---------------------------------------------------------------- */
typedef struct { DWORD access; LPWSTR proxy, bypass; } W53_PROXY;
typedef struct { DWORD access; LPCSTR proxy, bypass; } I53_PROXY;
REXAPI BOOL WINAPI rex_WinHttpSetTimeouts(HANDLE h, int res, int con, int snd, int rcv)
{
    typedef BOOL (WINAPI *P)(HANDLE, int, int, int, int);
    P f = (P)WH("WinHttpSetTimeouts");
    H53 *w;
    if (f) return f(h, res, con, snd, rcv);
    w = hv53(h, 0);
    if (!w) return FALSE;
    if (res < -1 || con < -1 || snd < -1 || rcv < -1) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    w->tresolve = (DWORD)res; w->tconnect = (DWORD)con; w->tsend = (DWORD)snd; w->treceive = (DWORD)rcv;
    timeouts53(w);
    return TRUE;
}
REXAPI BOOL WINAPI rex_WinHttpSetOption(HANDLE h, DWORD opt, LPVOID buf, DWORD len)
{
    typedef BOOL (WINAPI *P)(HANDLE, DWORD, LPVOID, DWORD);
    P f = (P)WH("WinHttpSetOption");
    I_SETOPT so = (I_SETOPT)WI("InternetSetOptionA");
    H53 *w; DWORD v;
    if (f) return f(h, opt, buf, len);
    /* process-wide options take a NULL handle */
    if (!h && (opt == 73 || opt == 74)) {               /* MAX_CONNS_PER_SERVER / PER_1_0_SERVER: WinINet's numbers */
        if (!buf || len < 4) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
        return so ? so(NULL, opt, buf, 4) : TRUE;
    }
    w = hv53(h, 0);
    if (!w) return FALSE;
    if (opt == 45) {                                    /* CONTEXT_VALUE */
        if (!buf || len < sizeof(DWORD_PTR)) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
        w->ctx = *(DWORD_PTR *)buf; return TRUE;
    }
    if (opt == 38) {                                    /* PROXY */
        W53_PROXY *pi = (W53_PROXY *)buf; I53_PROXY ip; char *p, *b; BOOL ok;
        if (!buf || len < sizeof *pi) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
        if (!so || !w->inet) { SetLastError(E53_INCORRECT_STATE); return FALSE; }
        p = w2a53(pi->proxy, -1); b = w2a53(pi->bypass, -1);
        ip.access = pi->access == 3 ? 3 : 1; ip.proxy = p; ip.bypass = b;
        ok = so(w->inet, 38, &ip, sizeof ip);
        free53(p); free53(b);
        return ok;
    }
    if (opt == 41) {                                    /* USER_AGENT */
        char *a; BOOL ok;
        if (!buf || !so || !w->inet) { SetLastError(buf ? E53_INCORRECT_STATE : ERROR_INVALID_PARAMETER); return FALSE; }
        a = w2a53((LPCWSTR)buf, (int)len);
        ok = a && so(w->inet, 41, a, (DWORD)strlen(a));
        free53(a);
        return ok;
    }
    if (opt >= 0x1000 && opt <= 0x1003) {              /* USERNAME / PASSWORD / PROXY_USERNAME / PROXY_PASSWORD */
        static const DWORD map[4] = { 28, 29, 43, 44 };
        char *a; BOOL ok;
        if (!buf || !so || !w->inet) { SetLastError(buf ? E53_INCORRECT_STATE : ERROR_INVALID_PARAMETER); return FALSE; }
        a = w2a53((LPCWSTR)buf, (int)len);
        ok = a && so(w->inet, map[opt - 0x1000], a, (DWORD)strlen(a) + 1);
        if (a) zero53(a, strlen(a));
        free53(a);
        return ok;
    }
    if (!buf || len < 4) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    v = *(DWORD *)buf;
    switch (opt) {
    case 2: w->tresolve = v; return TRUE;
    case 3: w->tconnect = v; timeouts53(w); return TRUE;
    case 4: return so && w->inet ? so(w->inet, 3 /* CONNECT_RETRIES */, &v, 4) : TRUE;
    case 5: w->tsend = v; timeouts53(w); return TRUE;
    case 6: case 7: w->treceive = v; timeouts53(w); return TRUE;
    case 88: if (v > 2) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; } w->redirect = v; return TRUE;
    case 63: w->features |= v; return TRUE;            /* DISABLE_FEATURE: applied when requests open */
    case 31:                                            /* SECURITY_FLAGS: the program's choice, passed on */
        if (w->kind != K53_REQUEST) { SetLastError(E53_INCORRECT_HANDLE); return FALSE; }
        return so && w->inet ? so(w->inet, 31, &v, 4) : FALSE;
    }
    SetLastError(E53_INVALID_OPTION);
    return FALSE;
}
static BOOL outw53(LPVOID buf, LPDWORD len, const char *a)
{
    int wl = MultiByteToWideChar(CP_ACP, 0, a, -1, NULL, 0);
    DWORD need = (DWORD)wl * 2;
    if (!buf || *len < need) { *len = need; SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    MultiByteToWideChar(CP_ACP, 0, a, -1, (LPWSTR)buf, wl);
    *len = need - 2;
    return TRUE;
}
REXAPI BOOL WINAPI rex_WinHttpQueryOption(HANDLE h, DWORD opt, LPVOID buf, LPDWORD len)
{
    typedef BOOL (WINAPI *P)(HANDLE, DWORD, LPVOID, LPDWORD);
    P f = (P)WH("WinHttpQueryOption");
    I_QUERYOPT qo = (I_QUERYOPT)WI("InternetQueryOptionA");
    H53 *w; DWORD v;
    if (f) return f(h, opt, buf, len);
    w = hv53(h, 0);
    if (!w) return FALSE;
    if (!len) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (opt == 45 || opt == 21) {                       /* CONTEXT_VALUE, PARENT_HANDLE */
        DWORD_PTR x = opt == 45 ? w->ctx : (DWORD_PTR)w->parent;
        if (!buf || *len < sizeof x) { *len = sizeof x; SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
        *(DWORD_PTR *)buf = x; *len = sizeof x; return TRUE;
    }
    if (opt == 34 || opt == 41) {                       /* URL, USER_AGENT */
        char a[2048]; DWORD n = sizeof a;
        if (!qo || !w->inet || !qo(w->inet, opt, a, &n)) { SetLastError(qo ? GetLastError() : E53_INCORRECT_STATE); return FALSE; }
        a[n < sizeof a ? n : sizeof a - 1] = 0;
        return outw53(buf, len, a);
    }
    switch (opt) {
    case 9: v = w->kind; break;                        /* HANDLE_TYPE */
    case 2: v = w->tresolve; break;
    case 3: v = w->tconnect; break;
    case 5: v = w->tsend; break;
    case 6: case 7: v = w->treceive; break;
    case 88: v = w->redirect; break;
    case 31: {
        DWORD n = 4;
        if (w->kind != K53_REQUEST) { SetLastError(E53_INCORRECT_HANDLE); return FALSE; }
        if (!qo || !w->inet || !qo(w->inet, 31, &v, &n)) { SetLastError(qo ? GetLastError() : E53_INCORRECT_STATE); return FALSE; }
        break; }
    default: SetLastError(E53_INVALID_OPTION); return FALSE;
    }
    if (!buf || *len < 4) { *len = 4; SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    *(DWORD *)buf = v; *len = 4;
    return TRUE;
}

/* ---- URL and time helpers ----------------------------------------------- */
typedef struct {
    DWORD size; LPWSTR scheme; DWORD schemelen; int nscheme; LPWSTR host; DWORD hostlen; WORD port;
    LPWSTR user; DWORD userlen; LPWSTR pass; DWORD passlen; LPWSTR path; DWORD pathlen; LPWSTR extra; DWORD extralen;
} UC53;
static DWORD plen53(LPCWSTR p, DWORD n) { DWORD k = 0; if (!p) return 0; if (n) return n; while (p[k]) k++; return k; }
static void cat53(LPWSTR out, DWORD *at, DWORD cap, LPCWSTR s, DWORD n)
{
    DWORD k;
    for (k = 0; k < n; k++) { if (out && *at + 1 < cap) out[*at] = s[k]; (*at)++; }
}
REXAPI BOOL WINAPI rex_WinHttpCreateUrl(UC53 *uc, DWORD fl, LPWSTR out, LPDWORD len)
{
    typedef BOOL (WINAPI *P)(UC53 *, DWORD, LPWSTR, LPDWORD);
    P f = (P)WH("WinHttpCreateUrl");
    DWORD at = 0, cap, n; WCHAR num[8]; int defport;
    static const WCHAR http[] = { 'h','t','t','p',0 }, https[] = { 'h','t','t','p','s',0 };
    (void)fl;
    if (f) return f(uc, fl, out, len);
    if (!uc || !len || uc->size != sizeof *uc || !uc->host) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    cap = out ? *len : 0;
    if (uc->scheme) cat53(out, &at, cap, uc->scheme, plen53(uc->scheme, uc->schemelen));
    else if (uc->nscheme == 2) cat53(out, &at, cap, https, 5); else cat53(out, &at, cap, http, 4);
    cat53(out, &at, cap, L"://", 3);
    if (uc->user && plen53(uc->user, uc->userlen)) {
        cat53(out, &at, cap, uc->user, plen53(uc->user, uc->userlen));
        if (uc->pass && plen53(uc->pass, uc->passlen)) { cat53(out, &at, cap, L":", 1); cat53(out, &at, cap, uc->pass, plen53(uc->pass, uc->passlen)); }
        cat53(out, &at, cap, L"@", 1);
    }
    cat53(out, &at, cap, uc->host, plen53(uc->host, uc->hostlen));
    defport = uc->nscheme == 2 ? 443 : 80;
    if (uc->port && uc->port != defport) {
        int k = 0, p = uc->port; WCHAR t[8];
        do { t[k++] = (WCHAR)('0' + p % 10); p /= 10; } while (p && k < 6);
        for (n = 0; n < (DWORD)k; n++) num[n] = t[k - 1 - n];
        cat53(out, &at, cap, L":", 1); cat53(out, &at, cap, num, (DWORD)k);
    }
    if (uc->path) cat53(out, &at, cap, uc->path, plen53(uc->path, uc->pathlen));
    if (uc->extra) cat53(out, &at, cap, uc->extra, plen53(uc->extra, uc->extralen));
    if (!out || at + 1 > *len) { *len = (at + 1) * 2; SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    out[at] = 0;
    *len = at;
    return TRUE;
}

static const char wd53[7][4] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
static const char mo53[12][4] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
REXAPI BOOL WINAPI rex_WinHttpTimeFromSystemTime(const SYSTEMTIME *st, LPWSTR out)
{
    typedef BOOL (WINAPI *P)(const SYSTEMTIME *, LPWSTR);
    P f = (P)WH("WinHttpTimeFromSystemTime");
    char a[64];
    if (f) return f(st, out);
    if (!st || !out || st->wMonth < 1 || st->wMonth > 12 || st->wDayOfWeek > 6) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    wsprintfA(a, "%s, %02u %s %04u %02u:%02u:%02u GMT", wd53[st->wDayOfWeek], st->wDay, mo53[st->wMonth - 1],
              st->wYear, st->wHour, st->wMinute, st->wSecond);
    MultiByteToWideChar(CP_ACP, 0, a, -1, out, 62);
    return TRUE;
}
REXAPI BOOL WINAPI rex_WinHttpTimeToSystemTime(LPCWSTR s, SYSTEMTIME *st)
{
    typedef BOOL (WINAPI *P)(LPCWSTR, SYSTEMTIME *);
    P f = (P)WH("WinHttpTimeToSystemTime");
    char a[80], *p; int k, num[6], nn = 0, mon = -1; FILETIME ft;
    if (f) return f(s, st);
    if (!s || !st) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    WideCharToMultiByte(CP_ACP, 0, s, -1, a, sizeof a, NULL, NULL);
    /* RFC 1123, RFC 850 and asctime forms: the numbers in order of their kind */
    memset(num, 0, sizeof num);
    for (p = a; *p; ) {
        if (*p >= '0' && *p <= '9') {
            int v = 0; while (*p >= '0' && *p <= '9') v = v * 10 + (*p++ - '0');
            if (nn < 6) num[nn++] = v;
        } else if ((*p | 32) >= 'a' && (*p | 32) <= 'z') {
            for (k = 0; k < 12; k++) if (!rexl_strnicmp(p, mo53[k], 3)) mon = k;
            while ((*p | 32) >= 'a' && (*p | 32) <= 'z') p++;
        } else p++;
    }
    if (mon < 0 || nn < 5) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    memset(st, 0, sizeof *st);
    if (num[1] >= 100 || nn == 5) {                    /* "06 Nov 1994 08:49:37" / "06-Nov-94 08:49:37" */
        st->wDay = (WORD)num[0]; st->wYear = (WORD)num[1]; st->wHour = (WORD)num[2]; st->wMinute = (WORD)num[3]; st->wSecond = (WORD)num[4];
    } else {                                           /* asctime: "Nov  6 08:49:37 1994" */
        st->wDay = (WORD)num[0]; st->wHour = (WORD)num[1]; st->wMinute = (WORD)num[2]; st->wSecond = (WORD)num[3]; st->wYear = (WORD)num[4];
    }
    if (st->wYear < 70) st->wYear = (WORD)(st->wYear + 2000); else if (st->wYear < 100) st->wYear = (WORD)(st->wYear + 1900);
    st->wMonth = (WORD)(mon + 1);
    if (SystemTimeToFileTime(st, &ft)) FileTimeToSystemTime(&ft, st);   /* fills the day of the week */
    return TRUE;
}
REXAPI BOOL WINAPI rex_WinHttpDetectAutoProxyConfigUrl(DWORD fl, LPWSTR *url)
{
    typedef BOOL (WINAPI *P)(DWORD, LPWSTR *);
    P f = (P)WH("WinHttpDetectAutoProxyConfigUrl");
    if (f) return f(fl, url);
    if (url) *url = NULL;
    SetLastError(E53_AUTODETECT_FAILED);               /* no WPAD (DHCP option 252 / DNS) client here */
    return FALSE;
}
