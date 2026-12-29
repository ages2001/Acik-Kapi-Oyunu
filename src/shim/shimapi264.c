/*
 * shimapi264.c - RetroExtender shim, batch 264: \Device\Afd, the way newer
 *                programs wait for many sockets
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Programs that wait for sockets through a completion port do it, since about
 * 2015, by asking the driver below Winsock itself: NtCreateFile on
 * "\Device\Afd\<anything>", then NtDeviceIoControlFile with IOCTL_AFD_POLL for
 * a socket and the events wanted; the answer comes to the port.  Java 17 and
 * later (wepoll inside NIO.DLL: every Selector), Rust (mio), ZeroMQ and others
 * do so and have no second way.
 *
 * Windows NT 3.1 has no such driver - its Winsock talks to \Device\Streams -
 * and Java's selectors never reported anything (measured with JCON2: accept,
 * connect and read all stayed at 0, without an error).  Here the device is a
 * handle of NUL, and a poll is answered with select():
 *
 *   at once    when a socket is ready already
 *   later      by one thread, which waits in select() for the sockets of all
 *              open polls together with a datagram socket of its own; one byte
 *              sent to that wakes it when a poll is added
 *
 * The events are told apart as the driver does: data, a connection to accept,
 * an end in good order, an end by an error, room to send (which also says that
 * a connection was made), a connection that failed.  A poll ends as cancelled
 * with NtCancelIoFileEx, and with "closed here" when its socket is closed.
 *
 * On Windows NT 3.5 and later the driver has all of this; nothing here is used.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

typedef UINT_PTR SOCK; typedef struct { UINT n; SOCK s[1]; } FDS; typedef struct { long sec, usec; } TVAL;
int WINAPI rex_select(int n, FDS *r, FDS *w, FDS *x, const TVAL *t); int WINAPI rex_ioctlsocket(SOCK s, long c, ULONG *p);      /* shimapi183.c */
int WINAPI rex_recv(SOCK s, char *b, int n, int fl); int WINAPI rex_getpeername(SOCK s, void *a, int *n); int WINAPI rex_getsockopt(SOCK s, int lv, int o, char *v, int *n);
int rexsh_port_find(HANDLE h, void **port, ULONG_PTR *key); void rexsh_port_queue(void *port, DWORD bytes, ULONG_PTR key, LPOVERLAPPED ov, DWORD err);      /* shimapi11.c */
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

#define AFD_POLL 0x12024UL
enum { RECV_ = 1, URGENT_ = 2, SEND_ = 4, END_ = 8, ABORT_ = 0x10, CLOSED_ = 0x20, ACCEPT_ = 0x80, FAILED_ = 0x100 };
#define PENDING_ ((LONG)0x103)
typedef struct { HANDLE h; ULONG ev; LONG st; } PH;
typedef struct { LARGE_INTEGER due; ULONG n, exclusive; PH h[1]; } PINFO;
typedef struct RQ { struct RQ *next; HANDLE dev, event; ULONG_PTR *io; void *ctx; PINFO *out; DWORD id, t0, wait; int forever; UINT n; struct { SOCK s; ULONG want; } h[1]; } RQ;

static CRITICAL_SECTION g_cs; static LONG g_csi; static RQ *g_rq; static DWORD g_id; static HANDLE g_dev[64], g_more; static SOCK g_wake = (SOCK)-1; static int g_ndev, g_thread;
static void lk(void) { rexl_cs_once(&g_csi, &g_cs); EnterCriticalSection(&g_cs); }
#define ulk() LeaveCriticalSection(&g_cs)

int rexsh_sock_init(void); int rexsh_lo_on(HMODULE m);                        /* shimapi183.c, shimapi510.c */
/* 1: no such driver - Windows NT 3.1, and 3.5x whose sockets are REXSHIM's own (no TCP/IP) */
int rexsh_afd_none(void)
{
    static int n = -1; DWORD v;
    if (n < 0) { v = GetVersion(); n = (v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 ? 0 : HIBYTE(LOWORD(v)) < 50 ? 1 : 2; }
    return n == 2 ? rexsh_sock_init() == 1 && rexsh_lo_on(NULL) : n;
}
static int isdev(HANDLE h) { int i; for (i = 0; i < g_ndev; i++) if (g_dev[i] == h && h) return 1; return 0; }

int rexsh_afd_isdev(HANDLE h) { return g_ndev && isdev(h); }                            /* shimapi11.c */

/* NtCreateFile: is it the device?  name: counted, UTF-16 */
int rexsh_afd_open(const WCHAR *name, int len, HANDLE *h, LONG *st)
{
    static const WCHAR d[] = { '\\', 'D', 'e', 'v', 'i', 'c', 'e', '\\', 'A', 'f', 'd' }; int i; HANDLE f;
    if (!name || len < 11 || (len > 11 && name[11] != '\\')) return 0;
    for (i = 0; i < 11; i++) if ((name[i] | 0x20) != (d[i] | 0x20)) return 0;
    if (!rexsh_afd_none()) return 0;
    f = CreateFileA("NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    lk();
    for (i = 0; i < g_ndev && g_dev[i]; i++) ;
    if (i < 64) { g_dev[i] = f; if (i == g_ndev) g_ndev++; }
    ulk();
    if (i == 64) { CloseHandle(f); *st = (LONG)0xC000009AUL; return 1; }               /* STATUS_INSUFFICIENT_RESOURCES */
    *h = f; *st = 0;
    return 1;
}

/* ---- what is there for a socket? ---- */
static int one(SOCK s, int which)                       /* 0 readable, 1 writable, 2 exception: 1 yes, 0 no, -1 not a socket */
{
    FDS a; TVAL t; int r;
    a.n = 1; a.s[0] = s; t.sec = t.usec = 0;
    r = rex_select(0, which == 0 ? &a : NULL, which == 1 ? &a : NULL, which == 2 ? &a : NULL, &t);
    return r < 0 ? -1 : r > 0;
}
static ULONG events(SOCK s, ULONG want)
{
    ULONG e = 0, n = 0; int r, l, v; char c;
    if (want & (RECV_ | ACCEPT_ | END_ | ABORT_)) {
        if ((r = one(s, 0)) < 0) return want & CLOSED_ ? CLOSED_ : ABORT_;
        if (r) {
            v = 0; l = sizeof v;
            if (!rex_getsockopt(s, 0xFFFF, 2 /* SO_ACCEPTCONN */, (char *)&v, &l) && v) e |= ACCEPT_;
            else if (!rex_ioctlsocket(s, 0x4004667FL /* FIONREAD */, &n) && n) e |= RECV_;
            else {                                       /* nothing to read and still readable: the end, an error - or an empty datagram */
                r = rex_recv(s, &c, 1, 2 /* MSG_PEEK */);
                v = 0; l = sizeof v;
                if (r > 0) e |= RECV_;
                else if (r == 0) e |= !rex_getsockopt(s, 0xFFFF, 0x1008 /* SO_TYPE */, (char *)&v, &l) && v == 2 ? RECV_ : END_;
                else if ((v = (int)GetLastError()) == 10040 /* the datagram is longer */) e |= RECV_;
                else if (v != 10035 && v != 10057) e |= ABORT_;
            }
        }
    }
    if (want & SEND_) { if ((r = one(s, 1)) < 0) return want & CLOSED_ ? CLOSED_ : ABORT_; if (r) e |= SEND_; }
    if (want & (URGENT_ | FAILED_ | ABORT_)) {
        if ((r = one(s, 2)) < 0) return want & CLOSED_ ? CLOSED_ : ABORT_;
        if (r) { char a[32]; l = sizeof a; e |= rex_getpeername(s, a, &l) ? FAILED_ : URGENT_; }          /* (SO_ERROR stays 0 on NT 3.1, and reading it would take it from the program) */
    }
    return e & (want | ABORT_ | CLOSED_);
}
/* the answer: into the program's memory, its event, its port */
static void done(RQ *q, LONG st, UINT nready)
{
    void *port; ULONG_PTR key; DWORD bytes = st < 0 ? 0 : (DWORD)((BYTE *)&q->out->h[nready] - (BYTE *)q->out);
    if (st >= 0) q->out->n = nready;
    q->io[1] = bytes; *(LONG *)&q->io[0] = st;
    if (q->event) SetEvent(q->event);
    if (q->ctx && rexsh_port_find(q->dev, &port, &key))
        rexsh_port_queue(port, bytes, key, (LPOVERLAPPED)q->ctx, st < 0 ? (st == (LONG)0xC0000120UL ? ERROR_OPERATION_ABORTED : ERROR_GEN_FAILURE) : 0);
}
static UINT look(RQ *q)                                  /* fills the answer; how many of its sockets have something */
{
    UINT i, k = 0; ULONG e;
    for (i = 0; i < q->n; i++) if ((e = events(q->h[i].s, q->h[i].want)) != 0) { q->out->h[k].h = (HANDLE)q->h[i].s; q->out->h[k].ev = e; q->out->h[k].st = 0; k++; }
    return k;
}

static int named(const RQ *q, FDS *const *f)              /* did select() leave one of its sockets in a set? */
{
    UINT i, k, j;
    for (j = 0; j < 3; j++) for (k = 0; k < f[j]->n; k++) for (i = 0; i < q->n; i++) if (f[j]->s[k] == q->h[i].s) return 1;
    return 0;
}

/* ---- the thread ---- */
typedef struct { USHORT fam; USHORT port; ULONG addr; char zero[8]; } SIN;
FARPROC rexsh_lo_proc(const char *n);                   /* shimapi510.c */
static void *ws(const char *n) { FARPROC f = rexsh_lo_proc(n); HMODULE m = GetModuleHandleA("WSOCK32.DLL"); return f ? (void *)f : m ? (void *)GetProcAddress(m, n) : NULL; }
static int wake_socket(void)
{
    SOCK (WINAPI *mk)(int, int, int) = (SOCK (WINAPI *)(int, int, int))ws("socket"); int (WINAPI *bd)(SOCK, SIN *, int) = (int (WINAPI *)(SOCK, SIN *, int))ws("bind");
    int (WINAPI *gn)(SOCK, SIN *, int *) = (int (WINAPI *)(SOCK, SIN *, int *))ws("getsockname"); int (WINAPI *cn)(SOCK, SIN *, int) = (int (WINAPI *)(SOCK, SIN *, int))ws("connect"); int (WINAPI *cl)(SOCK) = (int (WINAPI *)(SOCK))ws("closesocket");
    SIN a; int n = sizeof a; SOCK s;
    if (!mk || !bd || !gn || !cn || !cl || (s = mk(2, 2, 0)) == (SOCK)-1) return 0;
    memset(&a, 0, sizeof a); a.fam = 2; a.addr = 0x0100007FUL;
    if (bd(s, &a, sizeof a) || gn(s, &a, &n) || (a.addr = 0x0100007FUL, cn(s, &a, sizeof a))) { cl(s); return 0; }       /* (to itself) */
    g_wake = s;
    return 1;
}
static void wake(void)
{
    int (WINAPI *sd)(SOCK, const char *, int, int) = (int (WINAPI *)(SOCK, const char *, int, int))ws("send");
    if (g_wake != (SOCK)-1 && sd) sd(g_wake, "x", 1, 0);
    if (g_more) SetEvent(g_more);
}
static DWORD WINAPI poller(LPVOID unused)
{
    FDS *f[3] = { NULL, NULL, NULL }; UINT cap = 0; int (WINAPI *rc)(SOCK, char *, int, int) = (int (WINAPI *)(SOCK, char *, int, int))ws("recv");
    (void)unused;
    for (;;) {
        RQ *q, **pp; UINT i, k, need = 1; DWORD left = INFINITE, now; TVAL t; int r, some = 0; char b[64];
        lk();
        for (q = g_rq; q; q = q->next) need += q->n;
        if (need > cap) for (k = 0; k < 3; k++) { if (f[k]) HeapFree(GetProcessHeap(), 0, f[k]); cap = need + 64; f[k] = (FDS *)HeapAlloc(GetProcessHeap(), 0, sizeof(FDS) + cap * sizeof(SOCK)); }
        if (!f[0] || !f[1] || !f[2]) { cap = 0; ulk(); Sleep(50); continue; }
        f[0]->n = 1; f[0]->s[0] = g_wake; f[1]->n = f[2]->n = 0; now = GetTickCount();
        for (q = g_rq; q; q = q->next) {
            for (i = 0; i < q->n; i++) {
                if (q->h[i].want & (RECV_ | ACCEPT_ | END_ | ABORT_)) f[0]->s[f[0]->n++] = q->h[i].s;
                if (q->h[i].want & SEND_) f[1]->s[f[1]->n++] = q->h[i].s;
                if (q->h[i].want & (URGENT_ | FAILED_ | ABORT_)) f[2]->s[f[2]->n++] = q->h[i].s;
            }
            if (!q->forever) { DWORD w = now - q->t0 >= q->wait ? 0 : q->wait - (now - q->t0); if (w < left) left = w; }
        }
        r = g_rq != NULL;
        ulk();
        if (!r) { WaitForSingleObject(g_more, INFINITE); continue; }
        if (left != INFINITE) { t.sec = (long)(left / 1000); t.usec = (long)(left % 1000 * 1000); }
        r = rex_select(0, f[0], f[1]->n ? f[1] : NULL, f[2]->n ? f[2] : NULL, left == INFINITE ? NULL : &t);
        if (r > 0) for (i = 0; i < f[0]->n; i++) if (f[0]->s[i] == g_wake) { if (rc) rc(g_wake, b, sizeof b, 0); some = 1; break; }
        lk();                                            /* (an error of select: a socket in it is gone; look() finds out which.  A poll added meanwhile comes with the next round) */
        now = GetTickCount();
        for (pp = &g_rq; (q = *pp) != NULL; ) {
            k = r < 0 || (r > 0 && named(q, f)) ? look(q) : 0;
            if (!k && (q->forever || now - q->t0 < q->wait)) { pp = &q->next; continue; }
            *pp = q->next; done(q, k ? 0 : 0x102 /* STATUS_TIMEOUT */, k); HeapFree(GetProcessHeap(), 0, q); some = 1;
        }
        ulk();
        if (r && !some) Sleep(15);                       /* something nobody asked for (urgent data): it stays so until it is read */
    }
}
/* NtDeviceIoControlFile: 1 it was a poll, *st the answer */
int rexsh_afd_ioctl(HANDLE h, HANDLE ev, void *apc, void *ctx, void *io, ULONG code, const void *in, ULONG nin, void *out, ULONG nout, LONG *st)
{
    const PINFO *p = (const PINFO *)in; RQ *q; UINT i, k; DWORD id; HANDLE t;
    if (code != AFD_POLL || !rexsh_afd_none()) return 0;
    if (!isdev(h) && !(p && nin >= sizeof *p && p->n == 1 && p->h[0].h == h)) return 0;             /* (a program may ask the socket itself) */
    if (!p || !io || !out || nin < sizeof *p || !p->n || p->n > 4096 || nin < sizeof *p + (p->n - 1) * sizeof(PH) || nout < nin || apc) { *st = (LONG)0xC000000DUL; return 1; }       /* STATUS_INVALID_PARAMETER */
    q = (RQ *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *q + (p->n - 1) * sizeof q->h[0]);
    if (!q) { *st = (LONG)0xC000009AUL; return 1; }
    q->dev = h; q->event = ev; q->io = (ULONG_PTR *)io; q->ctx = ctx; q->out = (PINFO *)out; q->n = p->n; q->t0 = GetTickCount();
    for (i = 0; i < p->n; i++) { q->h[i].s = (SOCK)p->h[i].h; q->h[i].want = p->h[i].ev; }
    if (p->due.HighPart == 0x7FFFFFFFL) q->forever = 1;
    else {                                              /* 100 ns: negative from now on, otherwise a date */
        LONGLONG d = p->due.QuadPart; FILETIME ft; LARGE_INTEGER n2;
        if (d > 0) { { SYSTEMTIME sy; GetSystemTime(&sy); SystemTimeToFileTime(&sy, &ft); } n2.LowPart = ft.dwLowDateTime; n2.HighPart = (LONG)ft.dwHighDateTime; d = d > n2.QuadPart ? n2.QuadPart - d : 0; }
        d = -d / 10000; q->wait = d > 0x7FFFFFFF ? 0x7FFFFFFF : (DWORD)d;
    }
    if (ev) ResetEvent(ev);
    *(LONG *)&q->io[0] = PENDING_; q->io[1] = 0;
    k = look(q);
    if (k || (!q->forever && !q->wait)) { done(q, k ? 0 : 0x102, k); HeapFree(GetProcessHeap(), 0, q); *st = PENDING_; return 1; }
    lk();
    if (!g_more) g_more = CreateEventA(NULL, FALSE, FALSE, NULL);
    if (g_wake == (SOCK)-1 && !wake_socket()) { ulk(); HeapFree(GetProcessHeap(), 0, q); *st = (LONG)0xC000009AUL; return 1; }
    if (((const PINFO *)in)->exclusive) {                /* the newest of these for a socket is the one that counts */
        RQ **pp, *o;
        for (pp = &g_rq; (o = *pp) != NULL; ) if (o->n == 1 && o->h[0].s == q->h[0].s && o->dev == h) { *pp = o->next; done(o, 0, 0); HeapFree(GetProcessHeap(), 0, o); } else pp = &o->next;
    }
    q->id = ++g_id; q->next = g_rq; g_rq = q;
    if (!g_thread) { t = CreateThread(NULL, 0, poller, NULL, 0, &id); if (t) { g_thread = 1; CloseHandle(t); } }
    ulk();
    wake();
    *st = PENDING_;
    return 1;
}
/* NtCancelIoFileEx, NtCancelIoFile (io NULL): 1 it was one of these handles */
int rexsh_afd_cancel(HANDLE h, void *io, LONG *st)
{
    RQ **pp, *q; int n = 0;
    if (!g_ndev || !isdev(h)) return 0;
    lk();
    for (pp = &g_rq; (q = *pp) != NULL; ) if (q->dev == h && (!io || q->io == (ULONG_PTR *)io)) { *pp = q->next; done(q, (LONG)0xC0000120UL, 0); HeapFree(GetProcessHeap(), 0, q); n++; } else pp = &q->next;
    ulk();
    *st = n || !io ? 0 : (LONG)0xC0000225UL;                                                             /* STATUS_NOT_FOUND */
    return 1;
}
/* CloseHandle: the device's handle goes, its polls with it */
void rexsh_afd_close(HANDLE h)
{
    RQ **pp, *q; int i;
    if (!g_ndev || !isdev(h)) return;
    lk();
    for (i = 0; i < g_ndev; i++) if (g_dev[i] == h) g_dev[i] = NULL;
    for (pp = &g_rq; (q = *pp) != NULL; ) if (q->dev == h) { *pp = q->next; HeapFree(GetProcessHeap(), 0, q); } else pp = &q->next;
    ulk();
}
/* closesocket, before the socket goes */
void rexsh_afd_gone(UINT_PTR s)
{
    RQ **pp, *q; UINT i; int n = 0;
    if (!g_rq) return;
    lk();
    for (pp = &g_rq; (q = *pp) != NULL; ) {
        for (i = 0; i < q->n && q->h[i].s != s; i++) ;
        if (i == q->n) { pp = &q->next; continue; }
        *pp = q->next; q->out->h[0].h = (HANDLE)s; q->out->h[0].ev = CLOSED_; q->out->h[0].st = 0; done(q, 0, 1); HeapFree(GetProcessHeap(), 0, q); n++;
    }
    ulk();
    if (n) wake();
}
int rexsh_afd_override(const char *name)                 /* (the name first: on NT 3.5x the answer needs a look at the sockets) */
{
    if (rexl_ncmp(name, "NtDeviceIoControlFile") && rexl_ncmp(name, "NtCreateFile") && rexl_ncmp(name, "NtCancelIoFile") && rexl_ncmp(name, "NtCancelIoFileEx")) return 0;
    return rexsh_afd_none();
}
