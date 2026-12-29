/*
 * shimapi190.c - RetroExtender shim: ICMP echo (ping) and TransmitFile
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * IPHLPAPI's IcmpCreateFile, IcmpSendEcho, IcmpSendEcho2, IcmpSendEcho2Ex,
 * IcmpParseReplies and IcmpCloseHandle (.NET's Ping, tracing programs) on
 *
 *   - ICMP.DLL where it has them (Windows NT 3.5 to 2000, Windows 9x),
 *   - Windows NT 3.1's own TCP/IP, whose ICMP.DLL has three functions of
 *     another kind for its PING.EXE.  They talk to the stream
 *     \Device\Streams\ip through WINSTRM.DLL and drop the sender's address and
 *     the code of an answer; so the stream is used directly here.  Measured on
 *     NT 3.1 (an echo to the gateway): 9, protocol 1 opens ICMP, a stream has
 *     it alone (answer 1: in use); request: 13, type, code, address at 12,
 *     flags at 27h, time to live at 28h, option length at 2Ah, type of service
 *     at 2Bh, options from 2Ch, the data as data part; answer: 12, code and
 *     type at 8 and 9 (type as NT's ICMP.DLL takes it, code from the request's
 *     order - no error answer could be provoked in the test network), sender
 *     at 12, a number that counts the requests at 18h (the driver's: it does
 *     not begin again when the stream is opened anew), time to live at 2Ch,
 *     option length at 2Eh, type of service at 2Fh, options from 30h.
 *
 * WINSTRM.DLL's own poll, getmsg and putmsg are not used: they wait on the
 * stream's handle, which the end of any request on it sets.  With two threads
 * one of them came back while its request was still under way, and the kernel
 * wrote the request's status over the caller's stack later (measured: a saved
 * register became 10h, the length of poll's answer).  The same requests are
 * made here with an event for each.
 *
 * All pings of a process share one stream; it is open only while one is under
 * way, so other programs can ping as well.  Not there: IPv6 (the Icmp6
 * functions say so), and completion routines where the system cannot queue
 * one (NT 3.1).
 *
 * MSWSOCK's TransmitFile: head, file, tail through the socket, in the calling
 * thread or, with an OVERLAPPED, in one of its own, completed like every
 * overlapped operation of shimapi183.c.  Not there: TF_REUSE_SOCKET.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "shimovl.h"
#include "rexlegacy.h"

#define REXAPI
typedef UINT_PTR SOCK;
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
int  rexsh_port_find(HANDLE h, void **port, ULONG_PTR *key);                                 /* shimapi11.c */
void rexsh_port_queue(void *port, DWORD bytes, ULONG_PTR key, LPOVERLAPPED ov, DWORD err);
DWORD WINAPI rex_QueueUserAPC(PAPCFUNC fn, HANDLE th, ULONG_PTR data);                       /* shimapi12.c */
int WINAPI rex_send(SOCK s, const char *b, int n, int fl);                                   /* shimapi183.c */
int WINAPI rex_shutdown(SOCK s, int n);
int rexsh_sock_wait_write(SOCK s, DWORD ms);
#undef GetTickCount

/* ---- structures ------------------------------------------------------------- */
typedef struct { BYTE ttl, tos, flags, optlen; BYTE *opt; } IPOPT;
typedef struct { DWORD addr, status, rtt; WORD len, resv; void *data; IPOPT o; } REPLY;
typedef void (WINAPI *IOAPC)(void *ctx, void *iosb, DWORD resv);
#define IP_OK           0
#define IP_SMALL        11001
#define IP_NET          11002
#define IP_HOST         11003
#define IP_TOOBIG       11009
#define IP_TIMEOUT      11010
#define IP_TTLEXP       11013
#define IP_REASM        11014
#define IP_PARAM        11015
#define IP_QUENCH       11016
#define IP_FAIL         11050

/* ---- NT 3.1: the stream ------------------------------------------------------- */
typedef struct { int maxlen, len; char *buf; } SB;
typedef struct { int fd; short ev, rev; } PF;
typedef int (WINAPI *P_OS)(const char *);
typedef LONG (WINAPI *P_DEV)(HANDLE, HANDLE, void *, void *, void *, ULONG, void *, ULONG, void *, ULONG);
static P_OS os190; static P_DEV dev190;
/* one request to the stream driver, buffer in and out; its answer (-1: failed) */
static int strm190(int fd, DWORD code, DWORD *b, DWORD n)
{
    ULONG_PTR io[2]; LONG s; HANDLE ev = CreateEventA(NULL, TRUE, FALSE, NULL);
    if (!ev) return -1;
    io[0] = io[1] = 0;
    s = dev190((HANDLE)(ULONG_PTR)fd, ev, NULL, NULL, io, code, b, n, b, n);
    if (s == 0x103) { WaitForSingleObject(ev, INFINITE); s = (LONG)io[0]; }     /* STATUS_PENDING */
    CloseHandle(ev);
    return s < 0 ? -1 : (int)b[0];
}
static int pl190(PF *p, int ms)                             /* poll for one stream: 1 something is there, 0 time is over */
{
    DWORD b[4]; int r;
    b[0] = 1; b[1] = (DWORD)ms; memcpy(b + 2, p, sizeof *p);
    r = strm190(p->fd, 0x1E0008, b, sizeof b);
    if (r > 0) memcpy(p, b + 2, sizeof *p);
    return r;
}
static int pm190(int fd, SB *c, SB *d)                      /* putmsg: control part, data part (or NULL) */
{
    int r; DWORD dn = d ? (DWORD)d->len : 0, n = 0x2B + (DWORD)c->len + dn, *b = (DWORD *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n);
    if (!b) return -1;
    b[3] = (DWORD)c->len; b[6] = d ? dn : 0xFFFFFFFFUL; b[8] = 0xFFFFFFFFUL;
    memcpy(b + 10, c->buf, (size_t)c->len);
    if (dn) memcpy((char *)(b + 10) + c->len, d->buf, dn);
    r = strm190(fd, 0x1E800C, b, n);
    HeapFree(GetProcessHeap(), 0, b);
    return r;
}
static int gm190(int fd, SB *c, SB *d)                      /* getmsg: maxlen says how much there is room for */
{
    int r; DWORD dn = d ? (DWORD)d->maxlen : 0, n = 0x23 + (DWORD)c->maxlen + dn, *b = (DWORD *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n);
    if (!b) return -1;
    b[2] = (DWORD)c->maxlen; b[5] = dn;
    r = strm190(fd, 0x1E4000, b, n);
    if (r >= 0) {
        c->len = (int)b[3]; if (c->len > c->maxlen) c->len = c->maxlen;
        if (c->len > 0) memcpy(c->buf, b + 8, (size_t)c->len);
        if (d) {
            d->len = (int)b[6]; if (d->len > d->maxlen) d->len = d->maxlen;
            if (d->len > 0) memcpy(d->buf, (char *)(b + 8) + (c->len > 0 ? c->len : 0), (size_t)d->len);
        }
    }
    HeapFree(GetProcessHeap(), 0, b);
    return r;
}
typedef struct WAITER {
    struct WAITER *next; DWORD seq, dst; HANDLE ev; volatile int done; const char *req; int rn;
    BYTE ctl[0x80]; int cl; char *data; int dl, dmax;
} WAITER;
static CRITICAL_SECTION cs190; static LONG cs190i;
static int fd190 = -1, users190, reader190, based190; static DWORD seq190, base190; static WAITER *list190;      /* seq: requests on this stream; base: the driver's number of the first */
static void lock190(void) { rexl_cs_once(&cs190i, &cs190); EnterCriticalSection(&cs190); }
static void unlock190(void) { LeaveCriticalSection(&cs190); }

/* 1: NT 3.1's streams, 2: the system's ICMP.DLL, 0: neither */
static HANDLE (WINAPI *hcreate)(void); static BOOL (WINAPI *hclose)(HANDLE);
static DWORD (WINAPI *hecho)(HANDLE, DWORD, void *, WORD, IPOPT *, void *, DWORD, DWORD);
static int kind190(void)
{
    static int k = -1; HMODULE m;
    if (k >= 0) return k;
    m = LoadLibraryA("ICMP.DLL");
    if (m) {
        *(FARPROC *)&hcreate = GetProcAddress(m, "IcmpCreateFile"); *(FARPROC *)&hclose = GetProcAddress(m, "IcmpCloseHandle");
        *(FARPROC *)&hecho = GetProcAddress(m, "IcmpSendEcho");
        if (hcreate && hclose && hecho) return k = 2;
    }
    if (m && GetProcAddress(m, "register_icmp") && (m = LoadLibraryA("WINSTRM.DLL")) != NULL) {
        os190 = (P_OS)GetProcAddress(m, "OpenStream"); m = GetModuleHandleA("NTDLL.DLL");
        if (m) dev190 = (P_DEV)GetProcAddress(m, "NtDeviceIoControlFile");
        if (os190 && dev190) return k = 1;
    }
    return k = 0;
}
/* the stream, opened for ICMP; 0 or a Windows error (ERROR_BUSY: another program has it) */
static DWORD open190(void)
{
    BYTE b[64]; SB c; int fd;
    fd = os190("\\Device\\Streams\\ip");
    if (fd == -1) return ERROR_FILE_NOT_FOUND;
    memset(b, 0, sizeof b); *(DWORD *)b = 9; b[4] = 1;
    c.maxlen = 0; c.len = 8; c.buf = (char *)b;
    if (pm190(fd, &c, NULL) < 0) { CloseHandle((HANDLE)(ULONG_PTR)fd); return ERROR_GEN_FAILURE; }
    c.maxlen = sizeof b; c.len = 0;
    if (gm190(fd, &c, NULL) < 0) { CloseHandle((HANDLE)(ULONG_PTR)fd); return ERROR_GEN_FAILURE; }
    if (b[4]) { CloseHandle((HANDLE)(ULONG_PTR)fd); return b[4] == 1 ? ERROR_BUSY : ERROR_GEN_FAILURE; }
    fd190 = fd; seq190 = 0; based190 = 0;
    return 0;
}
/* one answer from the stream to the ping it belongs to (lock held) */
static void take190(void)
{
    BYTE c[0x80]; char *d; SB cb, db; WAITER *w, *one = NULL; int n = 0;
    d = (char *)HeapAlloc(GetProcessHeap(), 0, 0x10000);
    if (!d) return;
    memset(c, 0, sizeof c);
    cb.maxlen = sizeof c; cb.len = 0; cb.buf = (char *)c; db.maxlen = 0x10000; db.len = 0; db.buf = d;
    if (gm190(fd190, &cb, &db) >= 0 && *(DWORD *)c == 12 && cb.len >= 0x30) {
        WAITER *f = NULL; DWORD num = *(DWORD *)(c + 0x18);
        for (w = list190; w; w = w->next) {                 /* (the newest is first: the last match is the oldest) */
            if (w->done) continue;
            n++; one = w;
            if (c[9] == 0 ? w->dst == *(DWORD *)(c + 12) && (based190 ? w->seq == num - base190 : w->rn == db.len && !memcmp(w->req, d, (size_t)w->rn))
                          : w->dst == *(DWORD *)(c + 0x10) || w->dst == *(DWORD *)(c + 0x1C) || w->dst == *(DWORD *)(c + 0x20)) f = w;
        }
        w = f;
        if (w && c[9] == 0 && !based190) { based190 = 1; base190 = num - w->seq; }
        if (!w && n == 1 && c[9] != 0 && c[9] != 8) w = one;
        if (w) {
            memcpy(w->ctl, c, sizeof c); w->cl = cb.len;
            w->dl = db.len < 0 ? 0 : db.len > w->dmax ? w->dmax : db.len;
            memcpy(w->data, d, (size_t)w->dl);
            w->done = 1; SetEvent(w->ev);
        }
    }
    HeapFree(GetProcessHeap(), 0, d);
}
static DWORD status190(int type, int code)
{
    switch (type) {
    case 0: return IP_OK;
    case 3: return code == 4 ? IP_TOOBIG : code < 4 ? IP_NET + (DWORD)code : IP_HOST;
    case 4: return IP_QUENCH;
    case 11: return code == 1 ? IP_REASM : IP_TTLEXP;
    case 12: return IP_PARAM;
    }
    return IP_FAIL;
}
static DWORD usec190(LARGE_INTEGER *a)
{
    LARGE_INTEGER b, f;
    if (!QueryPerformanceFrequency(&f) || !f.QuadPart || !QueryPerformanceCounter(&b)) return 0;
    return (DWORD)((b.QuadPart - a->QuadPart) * 1000 / f.QuadPart);
}
static DWORD echo31(DWORD dst, void *req, WORD rn, IPOPT *o, void *rep, DWORD rs, DWORD ms)
{
    WAITER w, **pp; REPLY *r = (REPLY *)rep; BYTE c[0x80]; SB cb, db; DWORD e = 0, t0 = GetTickCount(), left, got = 0; LARGE_INTEGER q; int ol = 0; PF p;
    memset(&w, 0, sizeof w);
    w.dst = dst; w.dmax = rn > 64 ? rn : 64; w.req = (const char *)req; w.rn = rn;
    w.ev = CreateEventA(NULL, TRUE, FALSE, NULL); w.data = (char *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)w.dmax);
    if (!w.ev || !w.data) { e = ERROR_NOT_ENOUGH_MEMORY; goto out; }
    memset(c, 0, sizeof c);
    *(DWORD *)c = 13; c[4] = 8; *(DWORD *)(c + 12) = dst; c[0x28] = o && o->ttl ? o->ttl : 128;
    if (o) {
        ol = o->opt ? o->optlen & ~3 : 0; if (ol > 40) ol = 40;
        c[0x27] = (BYTE)((o->flags & 2) != 0); c[0x2B] = o->tos; c[0x2A] = (BYTE)ol;
        if (ol) memcpy(c + 0x2C, o->opt, (size_t)ol);
    }
    for (;;) {                                              /* the stream: ours already, or free, or wait for it */
        lock190();
        if (users190 || (e = open190()) == 0) break;
        unlock190();
        if (e != ERROR_BUSY || GetTickCount() - t0 >= ms) { if (e == ERROR_BUSY) e = IP_TIMEOUT; goto out; }
        Sleep(50);
    }
    users190++; w.seq = seq190; w.next = list190; list190 = &w;
    cb.maxlen = 0; cb.len = 0x30 + ol; cb.buf = (char *)c; db.maxlen = 0; db.len = rn; db.buf = (char *)req;
    QueryPerformanceCounter(&q); t0 = GetTickCount();
    if (pm190(fd190, &cb, &db) < 0) e = IP_FAIL; else seq190++;
    unlock190();
    while (!e && !w.done) {
        left = GetTickCount() - t0;
        if (left >= ms) { e = IP_TIMEOUT; break; }
        left = ms - left; if (left > 100) left = 100;
        lock190();
        if (w.done) { unlock190(); break; }
        ResetEvent(w.ev);
        if (reader190) { unlock190(); WaitForSingleObject(w.ev, left); continue; }
        reader190 = 1; p.fd = fd190; p.ev = 1; p.rev = 0;   /* one thread waits for the stream, for all */
        unlock190();
        ol = pl190(&p, (int)left);
        lock190(); if (ol > 0) take190(); reader190 = 0; unlock190();
    }
    left = usec190(&q);
    lock190();
    for (pp = &list190; *pp && *pp != &w; pp = &(*pp)->next) ;
    if (*pp) *pp = w.next;
    if (w.done) e = 0;
    if (!reader190) for (pp = &list190; *pp; pp = &(*pp)->next) if (!(*pp)->done) { SetEvent((*pp)->ev); break; }      /* the next one waits for the stream now */
    if (!--users190) { CloseHandle((HANDLE)(ULONG_PTR)fd190); fd190 = -1; }
    unlock190();
    if (w.done) {
        DWORD n = (DWORD)w.dl, on = w.ctl[0x2E] > 40 ? 0 : w.ctl[0x2E]; BYTE *at = (BYTE *)(r + 1);
        r->addr = *(DWORD *)(w.ctl + 12); r->status = status190(w.ctl[9], w.ctl[8]); r->rtt = left; r->resv = 1;
        if (r->status != IP_OK) n = on = 0;
        if (sizeof(REPLY) + on + n > rs) { r->status = IP_SMALL; n = rs - sizeof(REPLY) > on ? rs - sizeof(REPLY) - on : 0; }
        r->o.ttl = w.ctl[0x2C]; r->o.tos = w.ctl[0x2F]; r->o.flags = 0; r->o.optlen = (BYTE)on; r->o.opt = on ? at : NULL;
        if (on) memcpy(at, w.ctl + 0x30, on);
        r->len = (WORD)n; r->data = at + on; if (n) memcpy(at + on, w.data, n);
        got = 1;
    }
out:
    if (w.ev) CloseHandle(w.ev);
    if (w.data) HeapFree(GetProcessHeap(), 0, w.data);
    SetLastError(e);
    return got;
}

/* ---- the functions -------------------------------------------------------------- */
#define MARK190 0x504D4349UL                                /* our handle on NT 3.1 */
REXAPI HANDLE WINAPI rex_IcmpCreateFile(void)
{
    DWORD *h; int k = kind190();
    if (k == 2) return hcreate();
    if (!k) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return INVALID_HANDLE_VALUE; }
    h = (DWORD *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 16);
    if (!h) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return INVALID_HANDLE_VALUE; }
    *h = MARK190;
    return (HANDLE)h;
}
static int ours190(HANDLE h) { return h && h != INVALID_HANDLE_VALUE && !IsBadReadPtr(h, 16) && *(DWORD *)h == MARK190; }
REXAPI BOOL WINAPI rex_IcmpCloseHandle(HANDLE h)
{
    if (kind190() == 2) return hclose(h);
    if (!ours190(h)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    *(DWORD *)h = 0; HeapFree(GetProcessHeap(), 0, h);
    return TRUE;
}
REXAPI DWORD WINAPI rex_IcmpSendEcho(HANDLE h, DWORD dst, void *req, WORD rn, IPOPT *o, void *rep, DWORD rs, DWORD ms)
{
    int k = kind190();
    if (k == 2) return hecho(h, dst, req, rn, o, rep, rs, ms);
    if (!ours190(h)) { SetLastError(ERROR_INVALID_HANDLE); return 0; }
    if (!rep || rs < sizeof(REPLY) || (rn && !req)) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    memset(rep, 0, sizeof(REPLY));
    return echo31(dst, req, rn, o, rep, rs, ms);
}
typedef struct { HANDLE h, ev, th; IOAPC apc; void *ctx, *rep, *req; DWORD dst, rs, ms, iosb[2]; WORD rn; int has; IPOPT o; BYTE opt[40]; } JOB;
static void CALLBACK done190(ULONG_PTR p) { JOB *j = (JOB *)p; j->apc(j->ctx, j->iosb, 0); HeapFree(GetProcessHeap(), 0, j); }
static DWORD WINAPI work190(LPVOID p)
{
    JOB *j = (JOB *)p; DWORD n = rex_IcmpSendEcho(j->h, j->dst, j->req, j->rn, j->has ? &j->o : NULL, j->rep, j->rs, j->ms), e = GetLastError();
    if (!n) { REPLY *r = (REPLY *)j->rep; memset(r, 0, sizeof *r); r->addr = j->dst; r->status = e ? e : IP_FAIL; }      /* what IcmpParseReplies looks at */
    j->iosb[0] = 0; j->iosb[1] = n ? sizeof(REPLY) + ((REPLY *)j->rep)->len : 0;
    if (j->req) HeapFree(GetProcessHeap(), 0, j->req);
    j->req = NULL;
    if (j->ev) SetEvent(j->ev);
    if (j->apc) { if (!rex_QueueUserAPC(done190, j->th, (ULONG_PTR)j)) { CloseHandle(j->th); HeapFree(GetProcessHeap(), 0, j); } else CloseHandle(j->th); }
    else HeapFree(GetProcessHeap(), 0, j);
    return 0;
}
static int canapc190(void) { static int c = -1; if (c < 0) c = (GetVersion() & 0x80000000UL) || GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQueueApcThread") != NULL; return c; }
REXAPI DWORD WINAPI rex_IcmpSendEcho2(HANDLE h, HANDLE ev, IOAPC apc, void *ctx, DWORD dst, void *req, WORD rn, IPOPT *o, void *rep, DWORD rs, DWORD ms)
{
    JOB *j; HANDLE t; DWORD id;
    if (!ev && !apc) return rex_IcmpSendEcho(h, dst, req, rn, o, rep, rs, ms);
    if (kind190() != 2 && !ours190(h)) { SetLastError(ERROR_INVALID_HANDLE); return 0; }
    if (!rep || rs < sizeof(REPLY) || (rn && !req)) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    if (apc && !canapc190()) { SetLastError(ERROR_NOT_SUPPORTED); return 0; }
    j = (JOB *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *j);
    if (!j) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return 0; }
    j->h = h; j->ev = ev; j->apc = apc; j->ctx = ctx; j->dst = dst; j->rep = rep; j->rs = rs; j->ms = ms; j->rn = rn;
    if (rn) { j->req = HeapAlloc(GetProcessHeap(), 0, rn); if (!j->req) { HeapFree(GetProcessHeap(), 0, j); SetLastError(ERROR_NOT_ENOUGH_MEMORY); return 0; } memcpy(j->req, req, rn); }
    if (o) { j->has = 1; j->o = *o; if (o->opt && o->optlen) { j->o.optlen = o->optlen > 40 ? 40 : o->optlen; memcpy(j->opt, o->opt, j->o.optlen); j->o.opt = j->opt; } }
    if (apc) DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &j->th, 0, FALSE, DUPLICATE_SAME_ACCESS);
    if (ev) ResetEvent(ev);
    t = CreateThread(NULL, 0, work190, j, 0, &id);
    if (!t) { DWORD e = GetLastError(); if (j->th) CloseHandle(j->th); if (j->req) HeapFree(GetProcessHeap(), 0, j->req); HeapFree(GetProcessHeap(), 0, j); SetLastError(e); return 0; }
    CloseHandle(t);
    SetLastError(ERROR_IO_PENDING);
    return 0;
}
REXAPI DWORD WINAPI rex_IcmpSendEcho2Ex(HANDLE h, HANDLE ev, IOAPC apc, void *ctx, DWORD src, DWORD dst, void *req, WORD rn, IPOPT *o, void *rep, DWORD rs, DWORD ms)
{
    if (src) rexsh_trace("IcmpSendEcho2Ex: the system chooses the source address", "", src, 0);
    return rex_IcmpSendEcho2(h, ev, apc, ctx, dst, req, rn, o, rep, rs, ms);
}
REXAPI DWORD WINAPI rex_IcmpParseReplies(void *rep, DWORD rs)
{
    REPLY *r = (REPLY *)rep;
    if (!r || rs < sizeof *r) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    if (r->status == IP_TIMEOUT || r->status == IP_FAIL || (r->status && r->status < IP_SMALL)) { SetLastError(r->status); return 0; }
    return 1;
}
/* no IPv6 here */
REXAPI HANDLE WINAPI rex_Icmp6CreateFile(void) { SetLastError(ERROR_NOT_SUPPORTED); return INVALID_HANDLE_VALUE; }
REXAPI DWORD WINAPI rex_Icmp6SendEcho2(HANDLE h, HANDLE ev, IOAPC apc, void *ctx, void *src, void *dst, void *req, WORD rn, IPOPT *o, void *rep, DWORD rs, DWORD ms)
{ (void)h; (void)ev; (void)apc; (void)ctx; (void)src; (void)dst; (void)req; (void)rn; (void)o; (void)rep; (void)rs; (void)ms; SetLastError(ERROR_NOT_SUPPORTED); return 0; }
REXAPI DWORD WINAPI rex_Icmp6ParseReplies(void *rep, DWORD rs) { (void)rep; (void)rs; SetLastError(ERROR_NOT_SUPPORTED); return 0; }

/* ---- TransmitFile ------------------------------------------------------------------ */
typedef struct { void *head; DWORD hn; void *tail; DWORD tn; } TFBUF;
typedef struct { SOCK s; HANDLE f; DWORD n, per, fl; DWORD off, offh; int at; TFBUF b; LPOVERLAPPED ov; } TF;
static int sendall190(SOCK s, const char *p, DWORD n, DWORD *sum)
{
    while (n) {
        int k = rex_send(s, p, n > 0x8000 ? 0x8000 : (int)n, 0);
        if (k <= 0) {
            DWORD e = GetLastError();
            if (k < 0 && e == 10035 && rexsh_sock_wait_write(s, INFINITE) > 0) continue;      /* a non-blocking socket */
            return e ? (int)e : ERROR_NETNAME_DELETED;
        }
        p += k; n -= (DWORD)k; *sum += (DWORD)k;
    }
    return 0;
}
static DWORD tf190(TF *t, DWORD *sum)
{
    char *b; DWORD left = t->n, k, got, e = 0; int nt = !(GetVersion() & 0x80000000UL); OVERLAPPED o; HANDLE ev = NULL;
    *sum = 0;
    if (t->b.head && t->b.hn && (e = (DWORD)sendall190(t->s, (const char *)t->b.head, t->b.hn, sum)) != 0) return e;
    if (t->f && t->f != INVALID_HANDLE_VALUE) {
        b = (char *)VirtualAlloc(NULL, 0x10000, MEM_COMMIT, PAGE_READWRITE);
        if (!b) return ERROR_NOT_ENOUGH_MEMORY;
        if (t->at && nt) ev = CreateEventA(NULL, TRUE, FALSE, NULL);
        if (t->at && !nt) { LONG hi = (LONG)t->offh; SetFilePointer(t->f, (LONG)t->off, &hi, FILE_BEGIN); }
        while (!e) {
            k = t->per && t->per < 0x10000 ? t->per : 0x10000;
            if (t->n && left < k) k = left;
            if (t->n && !left) break;
            got = 0;
            if (t->at && nt) {                              /* from the OVERLAPPED's position; the file may be an overlapped one */
                memset(&o, 0, sizeof o); o.Offset = t->off; o.OffsetHigh = t->offh; o.hEvent = ev;
                if (!ReadFile(t->f, b, k, &got, &o)) {
                    e = GetLastError();
                    if (e == ERROR_IO_PENDING) e = GetOverlappedResult(t->f, &o, &got, TRUE) ? 0 : GetLastError();
                    if (e == ERROR_HANDLE_EOF) { e = 0; got = 0; }
                }
                if (t->off + got < t->off) t->offh++;
                t->off += got;
            } else if (!ReadFile(t->f, b, k, &got, NULL)) e = GetLastError();
            if (e || !got) break;
            left -= got;
            e = (DWORD)sendall190(t->s, b, got, sum);
        }
        if (ev) CloseHandle(ev);
        VirtualFree(b, 0, MEM_RELEASE);
    }
    if (!e && t->b.tail && t->b.tn) e = (DWORD)sendall190(t->s, (const char *)t->b.tail, t->b.tn, sum);
    if (!e && (t->fl & 1)) rex_shutdown(t->s, 1);           /* TF_DISCONNECT */
    return e;
}
static DWORD WINAPI tfwork190(LPVOID p)
{
    TF *t = (TF *)p; DWORD sum, e = tf190(t, &sum); LPOVERLAPPED ov = t->ov; void *port; ULONG_PTR key; HANDLE ev = ov->hEvent;
    int hp = !rexovl_noport((HANDLE)t->s, ev) && rexsh_port_find((HANDLE)t->s, &port, &key);
    ov->InternalHigh = sum;
    ov->Internal = !e ? 0 : e == 10053 || e == 995 ? 0xC0000120UL : e == 10054 ? 0xC000020DUL : 0xC0000001UL;       /* STATUS_CANCELLED, CONNECTION_RESET, UNSUCCESSFUL */
    if (hp) rexsh_port_queue(port, sum, key, ov, e == 10053 ? 995 : e == 10054 ? ERROR_NETNAME_DELETED : e);
    ev = rexovl_event((HANDLE)t->s, ev);
    if (ev) SetEvent(ev);
    HeapFree(GetProcessHeap(), 0, t);
    return 0;
}
REXAPI BOOL WINAPI rex_TransmitFile(SOCK s, HANDLE f, DWORD n, DWORD per, LPOVERLAPPED ov, TFBUF *b, DWORD fl)
{
    TF t, *p; DWORD sum, e, id; HANDLE th; HMODULE m;
    typedef BOOL (WINAPI *P)(SOCK, HANDLE, DWORD, DWORD, LPOVERLAPPED, TFBUF *, DWORD);
    static P h; static int asked;
    if (!asked) { m = GetModuleHandleA("WS2_32.DLL") || LoadLibraryA("WS2_32.DLL") ? LoadLibraryA("MSWSOCK.DLL") : NULL; if (m) h = (P)GetProcAddress(m, "TransmitFile"); asked = 1; }
    if (h) return h(s, f, n, per, ov, b, fl);
    if (fl & 2) { SetLastError(10045); return FALSE; }      /* TF_REUSE_SOCKET */
    memset(&t, 0, sizeof t);
    t.s = s; t.f = f; t.n = n; t.per = per; t.fl = fl; t.ov = ov;
    if (b) t.b = *b;
    if (!ov) { e = tf190(&t, &sum); if (e) SetLastError(e); return e == 0; }
    t.at = 1; t.off = ov->Offset; t.offh = ov->OffsetHigh;
    p = (TF *)HeapAlloc(GetProcessHeap(), 0, sizeof *p);
    if (!p) { SetLastError(10055); return FALSE; }
    *p = t;
    ov->Internal = 0x103; ov->InternalHigh = 0;             /* STATUS_PENDING */
    if (ov->hEvent) ResetEvent(rexovl_event((HANDLE)s, ov->hEvent));
    th = CreateThread(NULL, 0, tfwork190, p, 0, &id);
    if (!th) { HeapFree(GetProcessHeap(), 0, p); SetLastError(10055); return FALSE; }
    CloseHandle(th);
    SetLastError(ERROR_IO_PENDING);
    return FALSE;
}
