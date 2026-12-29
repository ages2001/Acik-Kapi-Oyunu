/*
 * RetroExtender - REXSHIM: Winsock 2 on systems that have Winsock 1.1 only
 * (Windows NT 3.x, Windows 95 without the Winsock 2 update).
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
 * A program that imports WS2_32 gets WSOCK32 there (rexdlls.h) and these
 * functions for what Winsock 1.1 lacks or does differently:
 *
 *   events      WSAEventSelect, WSAEnumNetworkEvents.  Winsock 1.1 reports
 *               the same events as window messages (WSAAsyncSelect), with the
 *               same rules for when one is reported again.  A thread of
 *               REXSHIM's owns a hidden window that takes them, records them
 *               and sets the program's event.
 *   overlapped  WSARecv, WSASend, WSARecvFrom, WSASendTo with an OVERLAPPED,
 *               ConnectEx, AcceptEx: the operation is tried at once; what
 *               would block is queued, and the thread above goes on with it
 *               when the socket reports that it can.  Completion as on
 *               Winsock 2: the status in the OVERLAPPED, its event, a packet
 *               on the completion port (shimapi11.c) - also for an operation
 *               that completes at once -, or the completion routine where
 *               the system can queue one.  CancelIo(Ex) and closesocket end
 *               pending operations as aborted.
 *   time-outs   SO_RCVTIMEO / SO_SNDTIMEO: Winsock 1.1 answers
 *               WSAENOPROTOOPT (measured on NT 3.1); the calls wait with
 *               select() first.
 *   WSAPoll     with select()
 *   options     MSG_WAITALL, SO_PROTOCOL_INFO, SO_CONNECT_TIME,
 *               SO_UPDATE_*_CONTEXT, the IP options under their Winsock 2
 *               numbers
 *
 * A socket on which the thread waits is non-blocking for the system
 * (WSAAsyncSelect makes it so).  Where the program expects a blocking one the
 * calls here wait with select().
 *
 * AcceptEx takes a connection into a socket that exists already, Winsock 1.1
 * only makes a new one: the program's socket then stands for the new one
 * (real), and every call of this file translates it.
 *
 * IPv6 sockets carry IPv4 (shimapi260.c, in front of the table below).
 *
 * Not there: an IPv6 network, IPv6 sockets shared between processes (WSADuplicateSocket),
 * keep-alive times per socket, DisconnectEx with TF_REUSE_SOCKET,
 * WSASendMsg / WSARecvMsg, quality of service.  (TransmitFile: shimapi190.c)
 *
 * On a system with WS2_32.DLL nothing here is bound (rexh_sock11() in
 * rexhost.h); the Winsock 2 names then lead to the system's.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "shimovl.h"
#include "rexlegacy.h"

#define REXAPI
typedef UINT_PTR SOCK;
#define NOSOCK (~(SOCK)0)

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
int  rexsh_port_find(HANDLE h, void **port, ULONG_PTR *key);                                 /* shimapi11.c */
void rexsh_port_queue(void *port, DWORD bytes, ULONG_PTR key, LPOVERLAPPED ov, DWORD err);
int  rexsh_port_mode(HANDLE h);                                                              /* 1: no packet for what is done at once (SetFileCompletionNotificationModes) */
int  rexsh_port_close(HANDLE h);
DWORD WINAPI rex_QueueUserAPC(PAPCFUNC fn, HANDLE th, ULONG_PTR data);                       /* shimapi12.c */
HANDLE WINAPI rex_OpenProcess(DWORD acc, BOOL inh, DWORD pid);
#undef GetTickCount

#define E_INTR        10004
#define E_BADF        10009
#define E_ACCES       10013
#define E_FAULT       10014
#define E_INVAL       10022
#define E_WOULDBLOCK  10035
#define E_INPROGRESS  10036
#define E_NOTSOCK     10038
#define E_MSGSIZE     10040
#define E_NOPROTOOPT  10042
#define E_OPNOTSUPP   10045
#define E_ADDRINUSE   10048
#define E_ADDRNOTAVAIL 10049
#define E_NETDOWN     10050
#define E_NETUNREACH  10051
#define E_NETRESET    10052
#define E_CONNABORTED 10053
#define E_CONNRESET   10054
#define E_NOBUFS      10055
#define E_ISCONN      10056
#define E_NOTCONN     10057
#define E_SHUTDOWN    10058
#define E_TIMEDOUT    10060
#define E_CONNREFUSED 10061
#define E_HOSTUNREACH 10065
#define E_ABORTED     995
#define E_INCOMPLETE  996
#define E_PENDING     997

#define F_READ    0x01
#define F_WRITE   0x02
#define F_OOB     0x04
#define F_ACCEPT  0x08
#define F_CONNECT 0x10
#define F_CLOSE   0x20
#define F_ALL     0x3F

typedef struct { ULONG len; char *buf; } WBUF;
typedef struct { UINT n; SOCK s[1]; } FDS;                      /* fd_set: a count and as many sockets */
typedef struct { long sec, usec; } TVAL;
typedef void (CALLBACK *CROUT)(DWORD err, DWORD bytes, LPOVERLAPPED ov, DWORD fl);

/* ---- the system's Winsock ------------------------------------------------ */
enum { H_accept, H_bind, H_closesocket, H_connect, H_getpeername, H_getsockname, H_getsockopt, H_ioctlsocket, H_listen,
       H_recv, H_recvfrom, H_select, H_send, H_sendto, H_setsockopt, H_shutdown, H_socket, H_async, H_startup,
       H_geterr, H_seterr, H_N };
static const char *const N183[H_N] = { "accept", "bind", "closesocket", "connect", "getpeername", "getsockname", "getsockopt",
       "ioctlsocket", "listen", "recv", "recvfrom", "select", "send", "sendto", "setsockopt", "shutdown", "socket",
       "WSAAsyncSelect", "WSAStartup", "WSAGetLastError", "WSASetLastError" };
static FARPROC h183[H_N];
static int up183;                   /* 1 = Winsock 1.1 only (this file does the work), 2 = the system has WS2_32, 3 = neither */

void rexsh_v6_hook(FARPROC *socket_, FARPROC *close_, FARPROC *bind_, FARPROC *connect_, FARPROC *accept_, FARPROC *name_, FARPROC *peer_,
                   FARPROC *recvfrom_, FARPROC *sendto_, FARPROC *set_, FARPROC *get_, FARPROC geterr_, FARPROC seterr_);       /* shimapi260.c */
int rexsh_v6_shown(void);
int rexsh_lo_on(HMODULE m); FARPROC rexsh_lo_proc(const char *n);       /* shimapi510.c: sockets inside the computer where no TCP/IP is */
int rexsh_lo_dup(SOCK s, DWORD pid, HANDLE h);
static int init183(void)
{
    HMODULE m = NULL; char p[MAX_PATH]; UINT n; int i, r = 2; DWORD e;
    if (up183) return up183;
    e = GetLastError();
    n = GetSystemDirectoryA(p, MAX_PATH - 14);
    if (n && n < MAX_PATH - 14) {
        lstrcpyA(p + n, "\\WS2_32.DLL");
        if (GetFileAttributesA(p) != 0xFFFFFFFFUL) m = (LoadLibraryA)(p);
        if (m && !GetProcAddress(m, "WSASocketW")) m = NULL;
        if (!m) { r = 1; lstrcpyA(p + n, "\\WSOCK32.DLL"); if (GetFileAttributesA(p) != 0xFFFFFFFFUL) m = (LoadLibraryA)(p); }
    }
    for (i = 0; m && i < H_N; i++) h183[i] = GetProcAddress(m, N183[i]);
    if (!m || !h183[H_socket]) r = 3;
    if (r == 1 && rexsh_lo_on(m)) for (i = 0; i < H_N; i++) { FARPROC f = rexsh_lo_proc(N183[i]); if (f) h183[i] = f; }
    if (r == 1) rexsh_v6_hook(&h183[H_socket], &h183[H_closesocket], &h183[H_bind], &h183[H_connect], &h183[H_accept], &h183[H_getsockname], &h183[H_getpeername],
                              &h183[H_recvfrom], &h183[H_sendto], &h183[H_setsockopt], &h183[H_getsockopt], h183[H_geterr], h183[H_seterr]);
    SetLastError(e);
    up183 = r;
    return r;
}
int rexsh_sock_init(void) { return init183(); }
static FARPROC ws2_183(const char *fn)      /* the system's Winsock 2 function, NULL on a Winsock 1.1 system */
{
    return init183() == 2 ? GetProcAddress(GetModuleHandleA("WS2_32.DLL"), fn) : NULL;
}
#define HF(t, i) ((t)h183[i])
typedef int  (WINAPI *PI_S)(SOCK);
typedef int  (WINAPI *PI_SAI)(SOCK, const void *, int);
typedef int  (WINAPI *PI_SAP)(SOCK, void *, int *);
typedef SOCK (WINAPI *PS_SAP)(SOCK, void *, int *);
typedef int  (WINAPI *PI_GSO)(SOCK, int, int, char *, int *);
typedef int  (WINAPI *PI_SSO)(SOCK, int, int, const char *, int);
typedef int  (WINAPI *PI_IOC)(SOCK, long, ULONG *);
typedef int  (WINAPI *PI_SI)(SOCK, int);
typedef int  (WINAPI *PI_RCV)(SOCK, char *, int, int);
typedef int  (WINAPI *PI_RCF)(SOCK, char *, int, int, void *, int *);
typedef int  (WINAPI *PI_SEL)(int, FDS *, FDS *, FDS *, const TVAL *);
typedef int  (WINAPI *PI_SND)(SOCK, const char *, int, int);
typedef int  (WINAPI *PI_SNT)(SOCK, const char *, int, int, const void *, int);
typedef SOCK (WINAPI *PS_III)(int, int, int);
typedef int  (WINAPI *PI_ASY)(SOCK, HWND, UINT, long);
typedef int  (WINAPI *PI_STA)(WORD, void *);
typedef int  (WINAPI *PI_V)(void);
typedef void (WINAPI *PV_I)(int);

static int gete183(void) { return h183[H_geterr] ? HF(PI_V, H_geterr)() : (int)GetLastError(); }
static void sete183(int e) { if (h183[H_seterr]) HF(PV_I, H_seterr)(e); else SetLastError((DWORD)e); }
static int err183(int e) { init183(); sete183(e); return -1; }
#define NEED(r) if (init183() == 3) { err183(E_NETDOWN); return r; }

/* ---- the sockets --------------------------------------------------------- */
enum { K_RECV, K_RECVFROM, K_ACCEPT, K_ACCDATA, K_SEND, K_SENDTO, K_CONNECT };
typedef struct op183 {
    struct op183 *next;
    int kind, sync;                 /* sync: still inside the call that started it */
    int *res;                       /* where that call wants the error number, -1 = pending */
    DWORD *resn;
    LPOVERLAPPED ov; HANDLE ev; int noport;
    CROUT cr; HANDLE th;
    WBUF *b; DWORD nb, i, off, done, fl; ULONG len;
    void *from; int *fromlen;
    BYTE to[32]; int tolen;
    SOCK as; char *ab; DWORD rl, ll, al;        /* AcceptEx */
    SOCK ps; int other;             /* it reports to this socket's completion port, not to that of the one it waits on */
    WBUF b1[1];
} OP;
typedef struct sk183 {
    struct sk183 *next;
    SOCK s, real;                   /* the program's number, the system's socket */
    int af, type, proto;
    BYTE nb, async, app, conn, isconnecting;    /* the program wants it non-blocking; our WSAAsyncSelect; the program's own; connected */
    DWORD rto, sto, tcon, tbeg;     /* time-outs; connected since; when a connection was begun without waiting (0: none, or its end was told) */
    HANDLE ev; long mask, pend; int err[10];
    UINT gen;
    OP *rq, *sq;
} SK;
#define NHASH 64
#define HASH(s) ((UINT)((s) ^ ((s) >> 6)) & (NHASH - 1))
static SK *tab183[NHASH];
static CRITICAL_SECTION cs183; static LONG cs183i;
static int nvirt183;                /* sockets whose number is not the system's */
static void lock(void) { rexl_cs_once(&cs183i, &cs183); EnterCriticalSection(&cs183); }
#define unlock() LeaveCriticalSection(&cs183)

static SK *find(SOCK s)
{
    SK *k;
    for (k = tab183[HASH(s)]; k && k->s != s; k = k->next) ;
    return k;
}
static SK *byreal(SOCK r)
{
    SK *k = find(r); int i;
    if (k && k->real == r) return k;
    if (nvirt183) for (i = 0; i < NHASH; i++) for (k = tab183[i]; k; k = k->next) if (k->real == r) return k;
    return NULL;
}
static void drop(SK *k)             /* out of the table; its operations are gone already */
{
    SK **p = &tab183[HASH(k->s)];
    while (*p && *p != k) p = &(*p)->next;
    if (*p) *p = k->next;
    if (k->real != k->s) nvirt183--;
    HeapFree(GetProcessHeap(), 0, k);
}
static void finish(SK *k, OP *o, int e, DWORD n);
static void cancelall(SK *k, LPOVERLAPPED ov, int *hit)
{
    OP **q[2], *o; int i;
    q[0] = &k->rq; q[1] = &k->sq;
    for (i = 0; i < 2; i++)
        while ((o = *q[i]) != NULL) {
            if (ov && o->ov != ov) { q[i] = &o->next; continue; }
            *q[i] = o->next;
            if (hit) (*hit)++;
            finish(k, o, E_ABORTED, o->done);
        }
}
static SK *fresh(SOCK s, int af, int type, int proto)       /* a new socket: whatever was known under this number is over */
{
    SK *k = find(s);
    if (k) { cancelall(k, NULL, NULL); drop(k); }
    k = (SK *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *k);
    if (!k) return NULL;
    k->s = k->real = s; k->af = af; k->type = type; k->proto = proto;
    k->next = tab183[HASH(s)]; tab183[HASH(s)] = k;
    return k;
}
static SK *get(SOCK s)              /* also one that was made without us */
{
    SK *k = find(s); int t = 0, n = sizeof t;
    if (k) return k;
    if (HF(PI_GSO, H_getsockopt)(s, 0xFFFF, 0x1008 /* SO_TYPE */, (char *)&t, &n)) return NULL;
    return fresh(s, 2, t, t == 1 ? 6 : t == 2 ? 17 : 0);
}
/* recv on a datagram socket that is not connected: Winsock 1.1 of NT 3.1
 * answers WSAENOTCONN (measured), Winsock 2 gives the next datagram */
static int recv183(SOCK r, char *b, int n, int fl)
{
    int k = HF(PI_RCV, H_recv)(r, b, n, fl), t = 0, l = sizeof t;
    if (k >= 0 || gete183() != E_NOTCONN) return k;
    if (HF(PI_GSO, H_getsockopt)(r, 0xFFFF, 0x1008 /* SO_TYPE */, (char *)&t, &l) || t != 2) return err183(E_NOTCONN);
    return HF(PI_RCF, H_recvfrom)(r, b, n, fl, NULL, NULL);
}
static int isconn(SK *k)            /* also when connect() finished behind our back */
{
    BYTE a[32]; int n = sizeof a;
    if (!k->conn && !HF(PI_SAP, H_getpeername)(k->real, a, &n)) { k->conn = 1; k->tcon = GetTickCount(); }
    return k->conn;
}
static SOCK real183(SOCK s)
{
    SK *k; SOCK r = s;
    if (!nvirt183) return s;
    lock(); k = find(s); if (k) r = k->real; unlock();
    return r;
}

/* 1 = ready, 0 = the time is over, -1 = error.  w: 0 reading, 1 writing, 2 a connection being made */
static int wait183(SOCK r, int w, DWORD ms)
{
    FDS a, x; TVAL t; int n;
    a.n = x.n = 1; a.s[0] = x.s[0] = r;
    t.sec = (long)(ms / 1000); t.usec = (long)(ms % 1000) * 1000;
    n = HF(PI_SEL, H_select)(0, w ? NULL : &a, w ? &a : NULL, w == 2 ? &x : NULL, ms == INFINITE ? NULL : &t);
    return n > 0 ? 1 : n;
}

int rexsh_sock_wait_write(SOCK s, DWORD ms) { init183(); return wait183(real183(s), 1, ms); }         /* shimapi190.c */

/* ---- the thread with the window ------------------------------------------ */
#define MSG0 (WM_USER + 0x200)
static HWND win183; static LONG win183i;
static void event183(SOCK r, UINT gen, int ev, int e);
static LRESULT CALLBACK proc183(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    if (m >= MSG0 && m < MSG0 + 256) { event183((SOCK)wp, m - MSG0, LOWORD(lp), HIWORD(lp)); return 0; }
    if (m == WM_QUERYENDSESSION) return TRUE;
    return DefWindowProcA(w, m, wp, lp);
}
static DWORD WINAPI loop183(LPVOID ready)
{
    WNDCLASSA c; MSG m; HWND w;
    memset(&c, 0, sizeof c);
    c.lpfnWndProc = proc183; c.hInstance = GetModuleHandleA("REXSHIM.DLL"); c.lpszClassName = "REXSock2";
    RegisterClassA(&c);
    w = CreateWindowA("REXSock2", "", WS_POPUP, 0, 0, 0, 0, NULL, NULL, c.hInstance, NULL);
    if (!w) rexsh_trace("Winsock 2: no window for the socket events", NULL, GetLastError(), 0);
    win183 = w;
    SetEvent((HANDLE)ready);
    if (!w) return 1;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    while (GetMessageA(&m, NULL, 0, 0) > 0) DispatchMessageA(&m);
    return 0;
}
static int engine183(void)
{
    HANDLE r, t; DWORD id;
    if (win183) return 1;
    if (win183i) return 0;                          /* it was tried */
    win183i = 1;
    r = CreateEventA(NULL, TRUE, FALSE, NULL);
    t = r ? CreateThread(NULL, 0, loop183, r, 0, &id) : NULL;
    if (t) { WaitForSingleObject(r, 15000); CloseHandle(t); }
    if (r && win183) CloseHandle(r);
    return win183 != NULL;
}
static int async_on(SK *k, int again)               /* events of this socket to our window */
{
    static UINT g;
    if (k->async && !again) return 1;
    if (k->app || !engine183()) return 0;
    g = (g + 1) & 255;
    if (HF(PI_ASY, H_async)(k->real, win183, MSG0 + g, F_ALL)) return 0;
    k->gen = g; k->async = 1;
    return 1;
}
static void async_off(SK *k)
{
    ULONG v = 0;
    if (!k->async) return;
    HF(PI_ASY, H_async)(k->real, win183, 0, 0);
    k->async = 0;
    if (!k->nb) HF(PI_IOC, H_ioctlsocket)(k->real, (long)0x8004667E, &v);
}

/* ---- finishing an operation ---------------------------------------------- */
static const struct { int e; DWORD st; DWORD w; } E183[] = {        /* Winsock's number, the NT status, KERNEL32's number */
    { E_ABORTED, 0xC0000120UL, 995 }, { E_CONNRESET, 0xC000020DUL, 64 }, { E_CONNABORTED, 0xC0000241UL, 1236 },
    { E_CONNREFUSED, 0xC0000236UL, 1225 }, { E_TIMEDOUT, 0xC00000B5UL, 121 }, { E_NETUNREACH, 0xC000023CUL, 1231 },
    { E_HOSTUNREACH, 0xC000023DUL, 1232 }, { E_NETRESET, 0xC000013CUL, 1236 }, { E_ADDRINUSE, 0xC000020AUL, 1227 },
    { E_ADDRNOTAVAIL, 0xC0000207UL, 1214 }, { E_NOTCONN, 0xC0000140UL, 1229 }, { E_SHUTDOWN, 0xC00000B0UL, 233 },
    { E_MSGSIZE, 0x80000005UL, 234 }, { E_NOBUFS, 0xC000009AUL, 1450 }, { E_ACCES, 0xC0000022UL, 5 },
    { E_INVAL, 0xC000000DUL, 87 }, { E_NOTSOCK, 0xC0000008UL, 6 }, { E_FAULT, 0xC0000005UL, 998 }, { 0, 0xC0000001UL, 31 } };
static int e183(int e) { int i; for (i = 0; E183[i].e && E183[i].e != e; i++) ; return i; }
#define ST_PENDING 0x103

typedef struct { CROUT f; DWORD e, n; LPOVERLAPPED ov; } AP183;
static void CALLBACK apc183(ULONG_PTR p) { AP183 a = *(AP183 *)p; HeapFree(GetProcessHeap(), 0, (LPVOID)p); a.f(a.e, a.n, a.ov, 0); }

static void finish(SK *k, OP *o, int e, DWORD n)
{
    void *port; ULONG_PTR key; int i = e ? e183(e) : 0; LPOVERLAPPED ov = o->ov;
    if (o->sync) { *o->res = e; *o->resn = n; }
    ov->InternalHigh = n;
    ov->Internal = e ? (ULONG_PTR)(LONG)E183[i].st : 0;     /* from here on the OVERLAPPED is the program's again */
    if (o->sync && e && e != E_MSGSIZE) goto out;   /* failed at once: the caller hears it, there is no completion */
    if (o->cr) {
        AP183 *a = (AP183 *)HeapAlloc(GetProcessHeap(), 0, sizeof *a);
        if (a) { a->f = o->cr; a->e = (DWORD)e; a->n = n; a->ov = ov; rex_QueueUserAPC(apc183, o->th, (ULONG_PTR)a); }
    }
    else if (!o->noport && !(o->sync && !e && (rexsh_port_mode((HANDLE)(o->other ? o->ps : k->s)) & 1)) &&
             rexsh_port_find((HANDLE)(o->other ? o->ps : k->s), &port, &key)) rexsh_port_queue(port, n, key, ov, e ? E183[i].w : 0);
    if (o->ev) SetEvent(o->ev);
out:
    if (o->th) CloseHandle(o->th);
    HeapFree(GetProcessHeap(), 0, o);
}

/* one step of the oldest operation of a queue; 1 = it is finished (and freed).  ev / e: what the socket reported, 0 = nothing new */
static int step183(SK *k, OP *o, int ev, int e)
{
    int r, n; char *t;
    switch (o->kind) {
    case K_RECV: case K_ACCDATA:
        if (!o->len) {                              /* no room: the caller only wants to know when something is there */
            r = wait183(k->real, 0, 0);
            if (!r && ev != F_CLOSE) {
                char c;                             /* Winsock 1.1 reports new data only after a recv(), and the last event can be for data the program
                                                     * has read by then: without the call here the next one never came (measured on NT 3.1 with
                                                     * Node.js: 7300 bytes in the socket, and the program waited for ever) */
                if (!k->async) return 0;
                r = recv183(k->real, &c, 1, 2 /* MSG_PEEK */);
                if (r < 0 && gete183() == E_WOULDBLOCK) return 0;
            }
            finish(k, o, ev == F_CLOSE && e ? e : 0, 0);
            return 1;
        }
        for (;;) {
            while (o->i < o->nb && o->off >= o->b[o->i].len) { o->i++; o->off = 0; }
            if (o->i >= o->nb) break;
            r = recv183(k->real, o->b[o->i].buf + o->off, (int)(o->b[o->i].len - o->off), (int)(o->fl & 7));
            if (r < 0) {
                n = gete183();
                if (n == E_WOULDBLOCK) {
                    if (ev == F_CLOSE && !o->done) { finish(k, o, e, 0); return 1; }
                    if (!o->done || (o->fl & 8)) return 0;
                    break;
                }
                if (o->done && n != E_MSGSIZE) break;
                finish(k, o, n, n == E_MSGSIZE ? o->len : 0);
                return 1;
            }
            if (!r) break;
            o->off += (DWORD)r; o->done += (DWORD)r;
            if ((o->fl & 2) || k->type != 1) break;                 /* a look ahead, or one message */
            if (o->off < o->b[o->i].len && !(o->fl & 8)) break;
        }
        finish(k, o, 0, o->done);
        return 1;
    case K_RECVFROM:
        t = o->nb == 1 ? o->b[0].buf : (char *)HeapAlloc(GetProcessHeap(), 0, o->len + 1);
        r = t ? HF(PI_RCF, H_recvfrom)(k->real, t, (int)o->len, (int)(o->fl & 7), o->from, o->fromlen) : -1;
        n = r < 0 ? (t ? gete183() : E_NOBUFS) : 0;
        if (n == E_MSGSIZE) r = (int)o->len;
        if (t && o->nb != 1) {
            DWORD i, a = 0, c;
            for (i = 0; i < o->nb && (int)a < r; i++) { c = min(o->b[i].len, (DWORD)r - a); memcpy(o->b[i].buf, t + a, c); a += c; }
            HeapFree(GetProcessHeap(), 0, t);
        }
        if (n == E_WOULDBLOCK) return 0;
        finish(k, o, n, r > 0 ? (DWORD)r : 0);
        return 1;
    case K_SEND:
        for (;;) {
            while (o->i < o->nb && o->off >= o->b[o->i].len) { o->i++; o->off = 0; }
            if (o->i >= o->nb) break;
            r = HF(PI_SND, H_send)(k->real, o->b[o->i].buf + o->off, (int)(o->b[o->i].len - o->off), (int)(o->fl & 5));
            if (r < 0) {
                n = gete183();
                if (n == E_WOULDBLOCK || n == E_NOBUFS) return 0;
                finish(k, o, n, 0);
                return 1;
            }
            o->off += (DWORD)r; o->done += (DWORD)r;
        }
        finish(k, o, 0, o->done);
        return 1;
    case K_SENDTO:
        t = o->nb == 1 ? o->b[0].buf : (char *)HeapAlloc(GetProcessHeap(), 0, o->len + 1);
        if (t && o->nb != 1) { DWORD i, a = 0; for (i = 0; i < o->nb; i++) { memcpy(t + a, o->b[i].buf, o->b[i].len); a += o->b[i].len; } }
        r = !t ? -1 : o->tolen ? HF(PI_SNT, H_sendto)(k->real, t, (int)o->len, (int)(o->fl & 5), o->to, o->tolen)
                               : HF(PI_SND, H_send)(k->real, t, (int)o->len, (int)(o->fl & 5));
        n = r < 0 ? (t ? gete183() : E_NOBUFS) : 0;
        if (t && o->nb != 1) HeapFree(GetProcessHeap(), 0, t);
        if (n == E_WOULDBLOCK) return 0;
        finish(k, o, n, r > 0 ? (DWORD)r : 0);
        return 1;
    case K_CONNECT:
        if (ev != F_CONNECT) return 0;
        k->isconnecting = 0;
        if (e) { finish(k, o, e, 0); return 1; }
        k->conn = 1; k->tcon = GetTickCount();
        if (!o->len) { finish(k, o, 0, 0); return 1; }
        o->kind = K_SEND;                           /* the first data goes with the connection */
        return step183(k, o, 0, 0);
    case K_ACCEPT: {
        BYTE pa[32], la[32]; int pl = sizeof pa, l2 = sizeof la; SOCK nw; SK *a;
        nw = HF(PS_SAP, H_accept)(k->real, pa, &pl);
        if (nw == NOSOCK) {
            n = gete183();
            if (n == E_WOULDBLOCK) return 0;
            finish(k, o, n, 0);
            return 1;
        }
        a = find(o->as);
        if (!a || a->real != a->s) {                /* the program closed the socket meant for it */
            HF(PI_S, H_closesocket)(nw);
            finish(k, o, a ? E_INVAL : E_NOTSOCK, 0);
            return 1;
        }
        HF(PI_ASY, H_async)(nw, win183, 0, 0);      /* an accepted socket has the listener's event selection */
        a->real = nw; nvirt183++;
        a->conn = 1; a->tcon = GetTickCount(); a->async = 0;
        if (!a->nb) { ULONG z = 0; HF(PI_IOC, H_ioctlsocket)(nw, (long)0x8004667E, &z); }
        memset(la, 0, sizeof la);
        HF(PI_SAP, H_getsockname)(nw, la, &l2);
        if (o->ll >= (DWORD)l2) { memset(o->ab + o->rl, 0, o->ll); memcpy(o->ab + o->rl, la, (size_t)l2); }       /* (28 bytes for IPv6) */
        if (o->al >= (DWORD)pl) { memset(o->ab + o->rl + o->ll, 0, o->al); memcpy(o->ab + o->rl + o->ll, pa, (size_t)pl); }
        if (!o->rl) { finish(k, o, 0, 0); return 1; }
        /* ... and it completes with the first data: from here on it waits on the new socket, but reports for the listener */
        {
            OP **q = &a->rq; OP *d;
            if (!async_on(a, 0)) { finish(k, o, 0, 0); return 1; }
            d = (OP *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *d);
            if (!d) { finish(k, o, 0, 0); return 1; }
            *d = *o; d->kind = K_ACCDATA; d->next = NULL; d->sync = 0; d->b = d->b1; d->b1[0].buf = o->ab; d->b1[0].len = o->rl;
            d->len = o->rl; d->nb = 1; d->i = d->off = d->done = 0;
            d->ps = k->s; d->other = 1;
            if (o->sync) { *o->res = -1; *o->resn = 0; }
            HeapFree(GetProcessHeap(), 0, o);
            while (*q) q = &(*q)->next;
            *q = d;
        }
        return 1;
    }
    }
    return 0;
}
static void pump183(SK *k, int ev, int e)
{
    OP *o, *nx;
    if (!ev || (ev & (F_READ | F_ACCEPT | F_CLOSE | F_OOB)))
        while ((o = k->rq) != NULL) { nx = o->next; k->rq = nx; if (!step183(k, o, ev, e)) { o->next = k->rq; k->rq = o; break; } }
    if (!ev || (ev & (F_WRITE | F_CONNECT | F_CLOSE)))
        while ((o = k->sq) != NULL) { nx = o->next; k->sq = nx; if (!step183(k, o, ev, e)) { o->next = k->sq; k->sq = o; break; } }
}
static void event183(SOCK r, UINT gen, int ev, int e)
{
    SK *k; int b;
    lock();
    k = byreal(r);
    if (k && k->async && k->gen == gen) {
        for (b = 0; b < 6 && !(ev & (1 << b)); b++) ;
        if (ev == F_CONNECT) { k->isconnecting = 0; if (!e) { k->conn = 1; k->tcon = GetTickCount(); } }
        if (k->mask & ev) { k->pend |= ev; k->err[b] = e; if (k->ev) SetEvent(k->ev); }
        pump183(k, ev, e);
    }
    unlock();
}

/* an operation begins: 0 = done, -1 with WSA_IO_PENDING or an error */
static OP *op183(HANDLE s, int kind, LPOVERLAPPED ov, const WBUF *b, DWORD nb, DWORD fl, CROUT cr)
{
    OP *o = (OP *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *o + nb * sizeof(WBUF)); DWORD i;
    if (!o) return NULL;
    o->kind = kind; o->ov = ov; o->fl = fl; o->nb = nb; o->b = o->b1;
    for (i = 0; i < nb; i++) { o->b1[i] = b[i]; o->len += b[i].len; }
    if (cr) {
        o->cr = cr;
        DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &o->th, 0, FALSE, DUPLICATE_SAME_ACCESS);
    } else {
        o->ev = rexovl_event(s, ov->hEvent);
        o->noport = o->ev != ov->hEvent;
    }
    return o;
}
static int start183(SK *k, OP *o, int snd, DWORD *n)          /* called with the lock held; gives it back */
{
    OP **q = snd ? &k->sq : &k->rq, *t; int e = -1; DWORD m = 0; LPOVERLAPPED ov = o->ov; int first = !*q;
    if (o->ev) ResetEvent(o->ev);
    ov->InternalHigh = 0; ov->Internal = ST_PENDING;
    while (*q) q = &(*q)->next;
    *q = o;
    if (first) {
        o->sync = 1; o->res = &e; o->resn = &m;
        pump183(k, 0, 0);
        for (t = snd ? k->sq : k->rq; t; t = t->next) if (t == o) t->sync = 0;      /* still waiting */
    }
    unlock();
    if (e == -1) return err183(E_PENDING);
    if (n) *n = m;
    return e ? err183(e) : 0;
}
int rexsh_apc_own(void);                                    /* shimapi217.c: NT 3.x has REXSHIM's own */
static int hasapc183(void)
{
    return rexsh_apc_own() || GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "QueueUserAPC") != NULL ||
           GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQueueApcThread") != NULL;
}
int rexsh_sock_is(HANDLE h, int *ours)                      /* a socket of a Winsock 1.1 system; ours: not one of the system's (shimapi510.c) */
{
    int r;
    if (up183 != 1) return 0;
    lock(); r = find((SOCK)h) != NULL; unlock();
    *ours = rexsh_lo_on(NULL);
    return r;
}
int rexsh_sock_cancel(HANDLE h, LPOVERLAPPED ov)            /* CancelIo, CancelIoEx: 1 = it is a socket and had something */
{
    SK *k; int hit = 0;
    if (up183 != 1) return 0;
    lock(); k = find((SOCK)h); if (k) cancelall(k, ov, &hit); unlock();
    return hit;
}

/* ---- the calls of Winsock 1.1 -------------------------------------------- */
REXAPI int WINAPI rex_WSAStartup(WORD ver, BYTE *d)
{
    int r;
    NEED(E_NETDOWN + 41 /* WSASYSNOTREADY */)
    if (up183 != 1) return HF(PI_STA, H_startup)(ver, d);
    if (LOBYTE(ver) < 2) return HF(PI_STA, H_startup)(ver, d);
    r = HF(PI_STA, H_startup)(0x0101, d);
    if (r) return r;
    /* WSADATA: what this file adds is Winsock 2.2's */
    *(WORD *)d = LOBYTE(ver) > 2 || HIBYTE(ver) > 2 ? 0x0202 : ver;
    *(WORD *)(d + 2) = 0x0202;
#ifndef _WIN64
    lstrcpyA((char *)d + 4, "WinSock 2.0");
    lstrcpyA((char *)d + 261, "Running");
#endif
    return 0;
}
REXAPI SOCK WINAPI rex_socket(int af, int type, int proto)
{
    SOCK s;
    NEED(NOSOCK)
    s = HF(PS_III, H_socket)(af, type, proto);
    if (s != NOSOCK && up183 == 1) { lock(); fresh(s, af, type, proto ? proto : type == 1 ? 6 : type == 2 ? 17 : 0); unlock(); }
    return s;
}
void rexsh_afd_gone(UINT_PTR s);
REXAPI int WINAPI rex_closesocket(SOCK s)
{
    SK *k; SOCK r = s;
    NEED(-1)
    rexsh_afd_gone(s);                              /* polls for it end with "closed here" (shimapi264.c) */
    if (up183 == 1) {
        lock();
        k = find(s);
        if (k) {
            r = k->real;
            if (k->async) HF(PI_ASY, H_async)(r, win183, 0, 0);
            cancelall(k, NULL, NULL);
            drop(k);
        }
        unlock();
        rexsh_port_close((HANDLE)s);
        if (r != s) HF(PI_S, H_closesocket)(s);
    }
    return HF(PI_S, H_closesocket)(r);
}
REXAPI int WINAPI rex_bind(SOCK s, const void *a, int n) { NEED(-1) return HF(PI_SAI, H_bind)(real183(s), a, n); }
REXAPI int WINAPI rex_getpeername(SOCK s, void *a, int *n) { NEED(-1) return HF(PI_SAP, H_getpeername)(real183(s), a, n); }
REXAPI int WINAPI rex_getsockname(SOCK s, void *a, int *n) { NEED(-1) return HF(PI_SAP, H_getsockname)(real183(s), a, n); }
REXAPI int WINAPI rex_listen(SOCK s, int n) { NEED(-1) return HF(PI_SI, H_listen)(real183(s), n); }
REXAPI int WINAPI rex_shutdown(SOCK s, int n) { NEED(-1) return HF(PI_SI, H_shutdown)(real183(s), n); }

/* what the program sees of a socket */
typedef struct { SOCK r; int nb, as; DWORD rto, sto; } VW;
static void view183(SOCK s, VW *v)
{
    SK *k;
    memset(v, 0, sizeof *v); v->r = s;
    if (up183 != 1) { v->nb = 1; return; }          /* the system does it all */
    lock();
    k = find(s);
    if (k) { v->r = k->real; v->nb = k->nb; v->as = k->async; v->rto = k->rto; v->sto = k->sto; }
    unlock();
}

REXAPI int WINAPI rex_connect(SOCK s, const void *a, int n)
{
    VW v; int r, e, l = sizeof e; SK *k;
    NEED(-1)
    view183(s, &v);
    r = HF(PI_SAI, H_connect)(v.r, a, n);
    if (up183 == 1) {
        if (r && !v.nb && v.as && gete183() == E_WOULDBLOCK) {          /* blocking for the program */
            r = wait183(v.r, 2, INFINITE);
            if (r > 0) {
                e = 0; HF(PI_GSO, H_getsockopt)(v.r, 0xFFFF, 0x1007 /* SO_ERROR */, (char *)&e, &l);
                if (!e && wait183(v.r, 1, 0) <= 0) e = E_CONNREFUSED;
                r = e ? err183(e) : 0;
            }
        }
        e = r ? gete183() : 0;
        lock(); k = find(s); if (k && !r) { k->conn = 1; k->tcon = GetTickCount(); } else if (k && v.nb && e == E_WOULDBLOCK) k->tbeg = GetTickCount() | 1; unlock();
        if (r) err183(e);
    }
    return r;
}
REXAPI SOCK WINAPI rex_accept(SOCK s, void *a, int *n)
{
    VW v; SOCK w; SK *k, *c;
    NEED(NOSOCK)
    view183(s, &v);
    if (up183 != 1) return HF(PS_SAP, H_accept)(s, a, n);
    for (;;) {
        if (v.as && !v.nb && wait183(v.r, 0, INFINITE) < 0) return NOSOCK;
        w = HF(PS_SAP, H_accept)(v.r, a, n);
        if (w != NOSOCK || v.nb || !v.as || gete183() != E_WOULDBLOCK) break;
    }
    if (w == NOSOCK) return w;
    lock();
    k = find(s);
    c = fresh(w, k ? k->af : 2, k ? k->type : 1, k ? k->proto : 6);
    if (c) {
        c->conn = 1; c->tcon = GetTickCount();
        if (k) { c->nb = k->nb; c->rto = k->rto; c->sto = k->sto; }
        if (k && k->async) {                        /* the system's socket has the listener's selection, to our window */
            HF(PI_ASY, H_async)(w, win183, 0, 0);
            if (!c->nb) { ULONG z = 0; HF(PI_IOC, H_ioctlsocket)(w, (long)0x8004667E, &z); }
            if (k->mask) { c->ev = k->ev; c->mask = k->mask; c->nb = 1; async_on(c, 1); }     /* the program's WSAEventSelect is inherited */
        }
    }
    unlock();
    return w;
}
REXAPI int WINAPI rex_ioctlsocket(SOCK s, long c, ULONG *p)
{
    SK *k; int r = 0; SOCK rs = s; int host = 1;
    NEED(-1)
    if (up183 == 1) {
        lock();
        k = c == (long)0x8004667E ? get(s) : find(s);
        if (k) rs = k->real;
        if (k && p && c == (long)0x8004667E) {                          /* FIONBIO */
            if (k->mask && !*p) { unlock(); return err183(E_INVAL); }   /* as documented for a socket with WSAEventSelect */
            if (k->async) { k->nb = *p != 0; host = 0; }
        }
        unlock();
    }
    if (host) {
        r = HF(PI_IOC, H_ioctlsocket)(rs, c, p);
        if (!r && up183 == 1 && c == (long)0x8004667E && p) { lock(); k = find(s); if (k) k->nb = *p != 0; unlock(); }
    }
    return r;
}

static int ipopt183(int o)          /* IPPROTO_IP options: Winsock 2's number -> Winsock 1.1's */
{
    switch (o) {
    case 1: return 1;                                       /* IP_OPTIONS */
    case 3: return 8; case 4: return 7;                     /* TOS, TTL */
    case 9: return 2; case 10: return 3; case 11: return 4; /* multicast interface, TTL, loop */
    case 12: return 5; case 13: return 6;                   /* membership */
    case 14: return 9;                                      /* don't fragment */
    }
    return 0;
}
/* TCP_KEEPIDLE, TCP_KEEPINTVL, TCP_KEEPCNT (Windows 10 1709) and SIO_KEEPALIVE_VALS (Windows 2000) say for one socket how soon a
 * peer that has gone without a word is noticed.  TCP/IP of the Winsock 1.1 systems has one set of times for all sockets, in the
 * registry.  Refused with 10042, as it was, libuv gives up the whole connection (measured on NT 3.51 with TCP/IP: Node.js 22's
 * fetch, "connect UNKNOWN").  So a TCP socket takes the wish; SO_KEEPALIVE itself is really switched, and getsockopt tells the
 * times in force, not the ones asked for (docs/NETWORK.md). */
static int keep183(int o)
{
    static const char *const nm[] = { "KeepAliveTime", "KeepAliveInterval", "TcpMaxDataRetransmissions" };
    int i = o == 3 ? 0 : o == 17 ? 1 : 2; DWORD v = 0, t = 0, n = 4, e = GetLastError(); HKEY h; int ok = 0;
    if (!RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters", 0, KEY_QUERY_VALUE, &h)) {
        ok = !RegQueryValueExA(h, nm[i], NULL, &t, (BYTE *)&v, &n) && t == REG_DWORD && n == 4 && v; RegCloseKey(h);
    }
    SetLastError(e);
    if (i == 2) return ok ? (int)v : 5;
    if (!ok) v = i ? 1000 : 7200000UL;
    return v < 1000 ? 1 : (int)(v / 1000);
}
static int keepsock183(SOCK s)                              /* 0: a TCP socket, else the error */
{
    int t = 0, n = 4;
    if (HF(PI_GSO, H_getsockopt)(real183(s), 0xFFFF, 0x1008, (char *)&t, &n)) return gete183();
    return t == 1 ? 0 : E_NOPROTOOPT;
}
REXAPI int WINAPI rex_setsockopt(SOCK s, int lv, int o, const char *v, int n)
{
    SK *k; int r;
    NEED(-1)
    if (up183 != 1) return HF(PI_SSO, H_setsockopt)(s, lv, o, v, n);
    if (lv == 0xFFFF && (o == 0x1005 || o == 0x1006)) {     /* SO_SNDTIMEO, SO_RCVTIMEO: milliseconds */
        if (!v || n < 4) return err183(E_FAULT);
        lock();
        k = get(s);
        if (k) { if (o == 0x1005) k->sto = *(const DWORD *)v; else k->rto = *(const DWORD *)v; }
        unlock();
        return k ? 0 : err183(E_NOTSOCK);
    }
    if (lv == 0xFFFF && (o == 0x700B || o == 0x7010)) {     /* SO_UPDATE_ACCEPT_CONTEXT, SO_UPDATE_CONNECT_CONTEXT */
        lock(); k = find(s); r = k && isconn(k); unlock();  /* AcceptEx and ConnectEx here make ordinary connected sockets */
        return r ? 0 : err183(E_NOTCONN);
    }
    if (lv == 0) { r = ipopt183(o); if (!r) return err183(E_NOPROTOOPT); o = r; }
    if (lv == 6 && (o == 3 || o == 16 || o == 17) && !rexsh_lo_on(NULL)) {
        if ((r = keepsock183(s)) != 0) return err183(r);
        if (!v || n < 4) return err183(E_FAULT);
        if (*(const int *)v < 1) return err183(E_INVAL);
        if (*(const int *)v != keep183(o)) rexsh_trace("keep-alive: this system has one time for all sockets (option, wish)", NULL, (DWORD)o, *(const DWORD *)v);
        return 0;
    }
    return HF(PI_SSO, H_setsockopt)(real183(s), lv, o, v, n);
}
typedef struct {                    /* WSAPROTOCOL_INFO, the part before the name */
    DWORD f1, f2, f3, f4, prov; GUID id; DWORD cat; int chain; DWORD e[7]; int ver, af, maxsa, minsa, type, proto, protomax, net, sec; DWORD msg, resv;
} PI183;
static void proto183(PI183 *p, void *name, int wide, int what)       /* what: 1 UDP, 2 IPv6 */
{
    static const GUID id6 = { 0xF9EAB0C0, 0x26D4, 0x11D0, { 0xBB, 0xBF, 0x00, 0xAA, 0x00, 0x6C, 0x34, 0xE4 } };     /* the TCP/IPv6 service provider */
    int udp = what & 1, v6 = what & 2;
    static const GUID id = { 0xE70F1AA0, 0xAB8B, 0x11CF, { 0x8C, 0xA3, 0x00, 0x80, 0x5F, 0x48, 0xA1, 0x92 } };      /* the TCP/IP service provider */
    const char *t = v6 ? (udp ? "MSAFD Tcpip [UDP/IPv6]" : "MSAFD Tcpip [TCP/IPv6]") : udp ? "MSAFD Tcpip [UDP/IP]" : "MSAFD Tcpip [TCP/IP]"; int i;
    memset(p, 0, sizeof *p);
    p->f1 = udp ? 0x20609 : 0x20066;                        /* XP1_*: IFS handles, connectionless ... / guaranteed delivery and order ... */
    p->prov = 8 /* PFL_MATCHES_PROTOCOL_ZERO */; p->id = id; p->cat = udp ? 1002 : 1001; p->chain = 1;
    p->ver = 2; p->af = 2; p->maxsa = p->minsa = 16; p->type = udp ? 2 : 1; p->proto = udp ? 17 : 6;
    p->msg = udp ? 65467 : 0;
    if (v6) { p->id = id6; p->cat += 3; p->af = 23; p->maxsa = p->minsa = 28; }
    for (i = 0; ; i++) { if (wide) ((WCHAR *)name)[i] = (WCHAR)t[i]; else ((char *)name)[i] = t[i]; if (!t[i]) break; }
}
#define PIWSZ (sizeof(PI183) + 512)
#define PIASZ (sizeof(PI183) + 256)
REXAPI int WINAPI rex_getsockopt(SOCK s, int lv, int o, char *v, int *n)
{
    SK *k; int r;
    NEED(-1)
    if (up183 != 1) return HF(PI_GSO, H_getsockopt)(s, lv, o, v, n);
    if (lv == 0xFFFF && (o == 0x1005 || o == 0x1006 || o == 0x700C || o == 0x2003 || o == 0x2004 || o == 0x2005)) {
        int need = o == 0x2005 ? (int)PIWSZ : o == 0x2004 ? (int)PIASZ : 4;
        if (!v || !n || *n < need) return err183(E_FAULT);
        lock();
        k = get(s);
        if (k) switch (o) {
        case 0x1005: *(DWORD *)v = k->sto; break;
        case 0x1006: *(DWORD *)v = k->rto; break;
        case 0x700C: *(DWORD *)v = isconn(k) ? (GetTickCount() - k->tcon) / 1000 : 0xFFFFFFFFUL; break;      /* SO_CONNECT_TIME */
        case 0x2003: *(DWORD *)v = k->type == 2 ? 65467 : 0; break;                                        /* SO_MAX_MSG_SIZE */
        default: memset(v, 0, (size_t)need); proto183((PI183 *)v, v + sizeof(PI183), o == 0x2005, (k->type == 2) | (k->af == 23 ? 2 : 0));    /* SO_PROTOCOL_INFO */
        }
        unlock();
        if (!k) return err183(E_NOTSOCK);
        *n = need;
        return 0;
    }
    if (lv == 0) { r = ipopt183(o); if (!r) return err183(E_NOPROTOOPT); o = r; }
    if (lv == 6 && (o == 3 || o == 16 || o == 17) && !rexsh_lo_on(NULL)) {
        if ((r = keepsock183(s)) != 0) return err183(r);
        if (!v || !n || *n < 4) return err183(E_FAULT);
        *(int *)v = keep183(o); *n = 4;
        return 0;
    }
    r = HF(PI_GSO, H_getsockopt)(real183(s), lv, o, v, n);
    if (!r && lv == 0xFFFF && o == 0x1007 && v && n && *n >= 4 && !*(int *)v) {
        /* SO_ERROR stays 0 on NT 3.1 when a connection begun without waiting has failed; only select() tells (measured: "except" from 10 s on, where
         * nobody listens).  The reason is not to be had: refused if it took no longer than the three tries for that, else no answer.  Read once, as documented */
        lock(); k = find(s);
        if (k && k->tbeg && k->type == 1 && !isconn(k)) {
            FDS x; TVAL t; x.n = 1; x.s[0] = k->real; t.sec = t.usec = 0;
            if (HF(PI_SEL, H_select)(0, NULL, NULL, &x, &t) > 0) { *(int *)v = GetTickCount() - k->tbeg < 25000 ? E_CONNREFUSED : 10060 /* WSAETIMEDOUT */; k->tbeg = 0; }
        }
        unlock();
    }
    return r;
}

REXAPI int WINAPI rex_recv(SOCK s, char *b, int n, int fl)
{
    VW v; int r, tot = 0, all;
    NEED(-1)
    if (up183 != 1) return HF(PI_RCV, H_recv)(s, b, n, fl);
    view183(s, &v);
    all = (fl & 8) && !(fl & 3) && !v.nb; fl &= 7;          /* MSG_WAITALL is Winsock 2's */
    for (;;) {
        if (!v.nb && !(fl & 1) && (v.as || v.rto)) {
            r = wait183(v.r, 0, v.rto ? v.rto : INFINITE);
            if (r <= 0) { if (tot) return tot; return r ? r : err183(E_TIMEDOUT); }
        }
        r = recv183(v.r, b + tot, n - tot, fl);
        if (r < 0) {
            if (!v.nb && v.as && gete183() == E_WOULDBLOCK) continue;
            return tot ? tot : r;
        }
        tot += r;
        if (!r || !all || tot >= n) return tot;
    }
}
REXAPI int WINAPI rex_recvfrom(SOCK s, char *b, int n, int fl, void *a, int *al)
{
    VW v; int r;
    NEED(-1)
    if (up183 != 1) return HF(PI_RCF, H_recvfrom)(s, b, n, fl, a, al);
    view183(s, &v);
    fl &= 7;
    for (;;) {
        if (!v.nb && !(fl & 1) && (v.as || v.rto)) {
            r = wait183(v.r, 0, v.rto ? v.rto : INFINITE);
            if (r <= 0) return r ? r : err183(E_TIMEDOUT);
        }
        r = HF(PI_RCF, H_recvfrom)(v.r, b, n, fl, a, al);
        if (r >= 0 || v.nb || !v.as || gete183() != E_WOULDBLOCK) return r;
    }
}
REXAPI int WINAPI rex_send(SOCK s, const char *b, int n, int fl)
{
    VW v; int r, tot = 0;
    NEED(-1)
    if (up183 != 1) return HF(PI_SND, H_send)(s, b, n, fl);
    view183(s, &v);
    fl &= 5;
    if (v.nb || (!v.as && !v.sto)) return HF(PI_SND, H_send)(v.r, b, n, fl);
    for (;;) {                                              /* blocking for the program: until all is on its way */
        r = wait183(v.r, 1, v.sto ? v.sto : INFINITE);
        if (r <= 0) { if (tot) return tot; return r ? r : err183(E_TIMEDOUT); }
        r = HF(PI_SND, H_send)(v.r, b + tot, n - tot, fl);
        if (r < 0) { if (gete183() == E_WOULDBLOCK) { Sleep(1); continue; } return tot ? tot : r; }
        tot += r;
        if (tot >= n) return tot;
    }
}
REXAPI int WINAPI rex_sendto(SOCK s, const char *b, int n, int fl, const void *a, int al)
{
    VW v; int r;
    NEED(-1)
    if (up183 != 1) return HF(PI_SNT, H_sendto)(s, b, n, fl, a, al);
    view183(s, &v);
    fl &= 5;
    for (;;) {
        r = HF(PI_SNT, H_sendto)(v.r, b, n, fl, a, al);
        if (r >= 0 || v.nb || !v.as || gete183() != E_WOULDBLOCK) return r;
        r = wait183(v.r, 1, v.sto ? v.sto : INFINITE);
        if (r <= 0) return r ? r : err183(E_TIMEDOUT);
    }
}
REXAPI int WINAPI rex_WSAAsyncSelect(SOCK s, HWND w, UINT m, long ev)
{
    SK *k; int r;
    NEED(-1)
    if (up183 != 1) return HF(PI_ASY, H_async)(s, w, m, ev);
    lock();
    k = get(s);
    if (!k) { unlock(); return err183(E_NOTSOCK); }
    if (k->rq || k->sq) { unlock(); return err183(E_INVAL); }       /* overlapped operations wait on our selection */
    k->ev = NULL; k->mask = k->pend = 0; k->async = 0;
    r = HF(PI_ASY, H_async)(k->real, w, m, ev);
    if (!r) { k->app = ev != 0; if (ev) k->nb = 1; }
    unlock();
    return r;
}

/* select: the program's numbers <-> the system's sockets */
static FDS *map183(const FDS *f, SK **ks)
{
    FDS *g; UINT i; SK *k;
    if (!f) return NULL;
    g = (FDS *)HeapAlloc(GetProcessHeap(), 0, sizeof(FDS) + f->n * sizeof(SOCK));
    if (!g) return NULL;
    g->n = f->n;
    for (i = 0; i < f->n; i++) { k = find(f->s[i]); g->s[i] = k ? k->real : f->s[i]; }
    (void)ks;
    return g;
}
static void back183(FDS *f, FDS *g, int r)
{
    UINT i, j, n = 0;
    if (!f || !g) return;
    if (r >= 0) {
        for (i = 0; i < f->n; i++) {
            SK *k = find(f->s[i]); SOCK q = k ? k->real : f->s[i];
            for (j = 0; j < g->n && g->s[j] != q; j++) ;
            if (j < g->n) f->s[n++] = f->s[i];
        }
        f->n = n;
    }
    HeapFree(GetProcessHeap(), 0, g);
}
REXAPI int WINAPI rex_select(int n, FDS *r, FDS *w, FDS *x, const TVAL *t)
{
    FDS *a, *b, *c; int k;
    NEED(-1)
    if (!nvirt183) return HF(PI_SEL, H_select)(n, r, w, x, t);
    lock(); a = map183(r, NULL); b = map183(w, NULL); c = map183(x, NULL); unlock();
    k = HF(PI_SEL, H_select)(n, a, b, c, t);
    lock(); back183(r, a, k); back183(w, b, k); back183(x, c, k); unlock();
    return k;
}

/* ---- Winsock 2: sockets --------------------------------------------------- */
/* A socket for another process.  Winsock 1.1's sockets are handles of the
 * kernel, and NT 3.1's WSOCK32 takes one it has not made itself (measured:
 * src/test/sockdup.c): the handle is copied into that process and its value
 * travels as dwProviderReserved.  What only REXSHIM knows of the socket goes
 * with it in dwServiceFlags4 - these numbers mean something to the two halves
 * here only.  (Chrome 159's browser makes the sockets of its network process:
 * without this no request ever got an answer.)  Not for REXSHIM's IPv6
 * sockets: their other half is a table of this process (shimapi260.c). */
#define DUPMARK183 0x52580000UL
#define AF6_183 23
static SOCK adopt183(const PI183 *p)
{
    SOCK r = (SOCK)p->resv; SK *k; int t = 0, n = sizeof t; ULONG one = 1;
    NEED(NOSOCK)
    if ((p->f4 & 0xFFFF0000UL) != DUPMARK183 || HF(PI_GSO, H_getsockopt)(r, 0xFFFF, 0x1008 /* SO_TYPE */, (char *)&t, &n)) { err183(E_INVAL); return NOSOCK; }
    if (p->f4 & 1) HF(PI_IOC, H_ioctlsocket)(r, (long)0x8004667E /* FIONBIO */, &one);
    lock();
    k = fresh(r, p->af, t, p->proto);
    if (k) { k->nb = (BYTE)(p->f4 & 1); if (p->f4 & 2) { k->conn = 1; k->tcon = GetTickCount(); } }
    unlock();
    rexsh_trace("WSASocket: from another process", NULL, (DWORD)r, p->f4);
    return r;
}
static int dup183(SOCK s, DWORD pid, void *info, int wide)
{
    HANDLE p, h = NULL; SK *k; SOCK r; int af, type, proto, i; DWORD fl; PI183 *o = (PI183 *)info;
    if (!info) return err183(E_FAULT);
    NEED(-1)
    if (up183 != 1) return err183(E_OPNOTSUPP);
    lock();
    k = get(s);
    if (!k) { unlock(); return err183(E_NOTSOCK); }
    r = k->real; af = k->af; type = k->type; proto = k->proto; fl = DUPMARK183 | (k->nb ? 1 : 0) | (isconn(k) ? 2 : 0);
    unlock();
    if (af == AF6_183) { rexsh_trace("WSADuplicateSocket: an IPv6 socket", NULL, (DWORD)s, pid); return err183(E_OPNOTSUPP); }
    if ((p = rex_OpenProcess(PROCESS_DUP_HANDLE, FALSE, pid)) == NULL) return err183(GetLastError() == ERROR_ACCESS_DENIED ? E_ACCES : E_INVAL);
    i = DuplicateHandle(GetCurrentProcess(), (HANDLE)r, p, &h, 0, FALSE, DUPLICATE_SAME_ACCESS); CloseHandle(p);
    if (!i) { rexsh_trace("WSADuplicateSocket: no copy of the handle", NULL, (DWORD)r, GetLastError()); return err183(E_NOBUFS); }
    if (!rexsh_lo_dup(r, pid, h)) return err183(E_NOBUFS);
    memset(o, 0, wide ? PIWSZ : PIASZ);
    proto183(o, (char *)info + sizeof(PI183), wide, type == 2);
    o->af = af; o->type = type; o->proto = proto; o->resv = (DWORD)(ULONG_PTR)h; o->f4 = fl;
    rexsh_trace("WSADuplicateSocket: for process", NULL, pid, o->resv);
    return 0;
}
/* WSA_FLAG_NO_HANDLE_INHERIT came with a service pack of Windows 7; before, the whole call is refused for it (measured on
 * XP: WSAEINVAL; Steam's client has no second try and never connected).  A child gets the socket all the same without it:
 * so it is taken from the handle afterwards */
typedef SOCK (WINAPI *PSOCK183)(int, int, int, void *, UINT, DWORD);
#define NOINHERIT183 0x80
static SOCK open183(PSOCK183 h, int af, int type, int proto, void *info, UINT g, DWORD fl)
{
    typedef int (WINAPI *PE)(void); SOCK s = h(af, type, proto, info, g, fl); PE le;
    if (s != (SOCK)~(ULONG_PTR)0 || !(fl & NOINHERIT183)) return s;
    le = (PE)ws2_183("WSAGetLastError"); if (!le || le() != 10022 /* WSAEINVAL */) return s;
    s = h(af, type, proto, info, g, fl & ~(DWORD)NOINHERIT183);
    if (s != (SOCK)~(ULONG_PTR)0 && !(GetVersion() & 0x80000000UL)) {
        typedef BOOL (WINAPI *PH)(HANDLE, DWORD, DWORD); PH f = (PH)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "SetHandleInformation");
        if (f) f((HANDLE)s, HANDLE_FLAG_INHERIT, 0);
    }
    return s;
}
REXAPI SOCK WINAPI rex_WSASocketW(int af, int type, int proto, void *info, UINT g, DWORD fl)
{
    typedef SOCK (WINAPI *P)(int, int, int, void *, UINT, DWORD);
    P h = (P)ws2_183("WSASocketW");
    if (h) return open183((PSOCK183)h, af, type, proto, info, g, fl);
    if (info) {
        const PI183 *p = (const PI183 *)info;
        if (p->resv) return adopt183(p);                            /* a socket of another process: WSADuplicateSocket made it ours */
        if (af == -1) af = p->af;
        if (type == -1) type = p->type;
        if (proto == -1) proto = p->proto;
    }
    (void)g; (void)fl;                                              /* every socket here takes overlapped operations */
    return rex_socket(af, type, proto);
}
REXAPI SOCK WINAPI rex_WSASocketA(int af, int type, int proto, void *info, UINT g, DWORD fl)
{
    typedef SOCK (WINAPI *P)(int, int, int, void *, UINT, DWORD);
    P h = (P)ws2_183("WSASocketA");
    return h ? open183((PSOCK183)h, af, type, proto, info, g, fl) : rex_WSASocketW(af, type, proto, info, g, fl);
}
REXAPI SOCK WINAPI rex_WSAAccept(SOCK s, void *a, int *n, void *cond, DWORD_PTR data)
{
    typedef SOCK (WINAPI *P)(SOCK, void *, int *, void *, DWORD_PTR);
    P h = (P)ws2_183("WSAAccept");
    if (h) return h(s, a, n, cond, data);
    if (cond) { err183(E_OPNOTSUPP); return NOSOCK; }               /* deciding before the connection is made: not in Winsock 1.1 */
    return rex_accept(s, a, n);
}
REXAPI int WINAPI rex_WSAConnect(SOCK s, const void *a, int n, void *cd, void *cr, void *q, void *gq)
{
    typedef int (WINAPI *P)(SOCK, const void *, int, void *, void *, void *, void *);
    P h = (P)ws2_183("WSAConnect");
    if (h) return h(s, a, n, cd, cr, q, gq);
    if (cd || cr) return err183(E_OPNOTSUPP);
    return rex_connect(s, a, n);
}
REXAPI int WINAPI rex_WSADuplicateSocketW(SOCK s, DWORD pid, void *info)
{
    typedef int (WINAPI *P)(SOCK, DWORD, void *);
    P h = (P)ws2_183("WSADuplicateSocketW");
    return h ? h(s, pid, info) : dup183(s, pid, info, 1);
}
REXAPI int WINAPI rex_WSADuplicateSocketA(SOCK s, DWORD pid, void *info)
{
    typedef int (WINAPI *P)(SOCK, DWORD, void *);
    P h = (P)ws2_183("WSADuplicateSocketA");
    return h ? h(s, pid, info) : dup183(s, pid, info, 0);
}
static int enum183(const char *fn, int *want, void *buf, DWORD *len, int wide)
{
    typedef int (WINAPI *P)(int *, void *, DWORD *);
    P h = (P)ws2_183(fn); DWORD one = wide ? (DWORD)PIWSZ : (DWORD)PIASZ; int i, n = 0, got = 0, take[4], np; char *b = (char *)buf;
    if (h) return h(want, buf, len);
    NEED(-1)
    if (!len) return err183(E_FAULT);
    np = rexsh_v6_shown() ? 4 : 2;                                  /* IPv6 sockets: shimapi260.c */
    for (i = 0; i < np; i++) {
        int pr = i & 1 ? 17 : 6, j;
        take[i] = !want;
        for (j = 0; want && want[j]; j++) if (want[j] == pr) take[i] = 1;
        n += take[i];
    }
    if (!buf || *len < n * one) { *len = n * one; return err183(E_NOBUFS); }
    memset(buf, 0, n * one);
    for (i = 0; i < np; i++) if (take[i]) { proto183((PI183 *)b, b + sizeof(PI183), wide, i); b += one; got++; }
    return got;
}
REXAPI int WINAPI rex_WSAEnumProtocolsW(int *want, void *b, DWORD *n) { return enum183("WSAEnumProtocolsW", want, b, n, 1); }
REXAPI int WINAPI rex_WSAEnumProtocolsA(int *want, void *b, DWORD *n) { return enum183("WSAEnumProtocolsA", want, b, n, 0); }

/* ---- Winsock 2: events --------------------------------------------------- */
REXAPI int WINAPI rex_WSAEventSelect(SOCK s, HANDLE e, long ev)
{
    typedef int (WINAPI *P)(SOCK, HANDLE, long);
    P h = (P)ws2_183("WSAEventSelect"); SK *k; int r = 0;
    if (h) return h(s, e, ev);
    NEED(-1)
    lock();
    k = get(s);
    if (!k) { unlock(); return err183(E_NOTSOCK); }
    k->pend = 0; memset(k->err, 0, sizeof k->err);
    if (!e || !ev) {
        k->ev = NULL; k->mask = 0;
        k->nb = 1;                                          /* it stays non-blocking until ioctlsocket says otherwise */
        if (!k->rq && !k->sq) { ULONG one = 1; async_off(k); HF(PI_IOC, H_ioctlsocket)(k->real, (long)0x8004667E, &one); }
    } else {
        k->ev = e; k->mask = ev; k->nb = 1; k->app = 0;
        if (!async_on(k, 1)) { r = gete183(); if (!r) r = E_NOBUFS; k->ev = NULL; k->mask = 0; }
    }
    unlock();
    return r ? err183(r) : 0;
}
REXAPI int WINAPI rex_WSAEnumNetworkEvents(SOCK s, HANDLE e, long *ne)
{
    typedef int (WINAPI *P)(SOCK, HANDLE, long *);
    P h = (P)ws2_183("WSAEnumNetworkEvents"); SK *k;
    if (h) return h(s, e, ne);
    NEED(-1)
    if (!ne) return err183(E_FAULT);
    lock();
    k = get(s);
    if (k) {
        ne[0] = k->pend; memcpy(ne + 1, k->err, sizeof k->err);
        k->pend = 0; memset(k->err, 0, sizeof k->err);
        if (e) ResetEvent(e);
    }
    unlock();
    return k ? 0 : err183(E_NOTSOCK);
}
REXAPI DWORD WINAPI rex_WSAWaitForMultipleEvents(DWORD n, const HANDLE *e, BOOL all, DWORD ms, BOOL alert)
{
    typedef DWORD (WINAPI *P)(DWORD, const HANDLE *, BOOL, DWORD, BOOL);
    typedef DWORD (WINAPI *PW)(DWORD, const HANDLE *, BOOL, DWORD, BOOL);
    P h = (P)ws2_183("WSAWaitForMultipleEvents"); PW w; DWORD r;
    if (h) return h(n, e, all, ms, alert);
    w = (PW)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "WaitForMultipleObjectsEx");
    r = alert && w ? w(n, e, all, ms, TRUE) : WaitForMultipleObjects(n, e, all, ms);
    if (r == WAIT_FAILED) err183(E_INVAL);
    return r;
}

/* ---- Winsock 2: data ------------------------------------------------------ */
static char *join183(const WBUF *b, DWORD n, ULONG *tot, int copy)      /* several buffers as one */
{
    char *t; DWORD i; ULONG a = 0;
    for (i = 0; i < n; i++) a += b[i].len;
    *tot = a;
    t = (char *)HeapAlloc(GetProcessHeap(), 0, a + 1);
    if (!t || !copy) return t;
    for (i = 0, a = 0; i < n; i++) { memcpy(t + a, b[i].buf, b[i].len); a += b[i].len; }
    return t;
}
static void split183(WBUF *b, DWORD n, const char *t, int got)
{
    DWORD i; ULONG c; int a = 0;
    for (i = 0; i < n && a < got; i++) { c = min(b[i].len, (ULONG)(got - a)); memcpy(b[i].buf, t + a, c); a += (int)c; }
}
#define OVL(k) \
    if (cr && !hasapc183()) return err183(E_OPNOTSUPP);     /* no way to run a completion routine (NT 3.1) */ \
    lock(); k = get(s); \
    if (!k) { unlock(); return err183(E_NOTSOCK); } \
    if (!async_on(k, 0)) { unlock(); return err183(k->app ? E_INVAL : E_NOBUFS); }

REXAPI int WINAPI rex_WSARecv(SOCK s, WBUF *b, DWORD n, DWORD *got, DWORD *fl, LPOVERLAPPED ov, CROUT cr)
{
    typedef int (WINAPI *P)(SOCK, WBUF *, DWORD, DWORD *, DWORD *, LPOVERLAPPED, CROUT);
    P h = (P)ws2_183("WSARecv"); SK *k; OP *o; int r; DWORD f = fl ? *fl : 0; char *t; ULONG tot;
    if (h) return h(s, b, n, got, fl, ov, cr);
    NEED(-1)
    if (!b || !n) return err183(E_INVAL);
    if (ov) {
        OVL(k)
        o = op183((HANDLE)k->s, k->type == 1 ? K_RECV : K_RECVFROM, ov, b, n, f, cr);
        if (!o) { unlock(); return err183(E_NOBUFS); }
        r = start183(k, o, 0, got);
        if (!r && fl) *fl = 0;
        return r;
    }
    if (n == 1) r = rex_recv(s, b[0].buf, (int)b[0].len, (int)f);
    else {
        t = join183(b, n, &tot, 0);
        if (!t) return err183(E_NOBUFS);
        r = rex_recv(s, t, (int)tot, (int)f);
        if (r > 0) split183(b, n, t, r);
        HeapFree(GetProcessHeap(), 0, t);
    }
    if (r < 0) return -1;
    if (got) *got = (DWORD)r;
    if (fl) *fl = 0;
    return 0;
}
REXAPI int WINAPI rex_WSARecvFrom(SOCK s, WBUF *b, DWORD n, DWORD *got, DWORD *fl, void *a, int *al, LPOVERLAPPED ov, CROUT cr)
{
    typedef int (WINAPI *P)(SOCK, WBUF *, DWORD, DWORD *, DWORD *, void *, int *, LPOVERLAPPED, CROUT);
    P h = (P)ws2_183("WSARecvFrom"); SK *k; OP *o; int r; DWORD f = fl ? *fl : 0; char *t; ULONG tot;
    if (h) return h(s, b, n, got, fl, a, al, ov, cr);
    NEED(-1)
    if (!b || !n) return err183(E_INVAL);
    if (ov) {
        OVL(k)
        o = op183((HANDLE)k->s, k->type == 1 ? K_RECV : K_RECVFROM, ov, b, n, f, cr);
        if (!o) { unlock(); return err183(E_NOBUFS); }
        o->from = a; o->fromlen = al;
        r = start183(k, o, 0, got);
        if (!r && fl) *fl = 0;
        return r;
    }
    if (n == 1) r = rex_recvfrom(s, b[0].buf, (int)b[0].len, (int)f, a, al);
    else {
        t = join183(b, n, &tot, 0);
        if (!t) return err183(E_NOBUFS);
        r = rex_recvfrom(s, t, (int)tot, (int)f, a, al);
        if (r > 0) split183(b, n, t, r);
        HeapFree(GetProcessHeap(), 0, t);
    }
    if (r < 0) return -1;
    if (got) *got = (DWORD)r;
    if (fl) *fl = 0;
    return 0;
}
REXAPI int WINAPI rex_WSASend(SOCK s, WBUF *b, DWORD n, DWORD *sent, DWORD fl, LPOVERLAPPED ov, CROUT cr)
{
    typedef int (WINAPI *P)(SOCK, WBUF *, DWORD, DWORD *, DWORD, LPOVERLAPPED, CROUT);
    P h = (P)ws2_183("WSASend"); SK *k; OP *o; int r; char *t; ULONG tot;
    if (h) return h(s, b, n, sent, fl, ov, cr);
    NEED(-1)
    if (!b || !n) return err183(E_INVAL);
    if (ov) {
        OVL(k)
        o = op183((HANDLE)k->s, k->type == 1 ? K_SEND : K_SENDTO, ov, b, n, fl, cr);
        if (!o) { unlock(); return err183(E_NOBUFS); }
        return start183(k, o, 1, sent);
    }
    if (n == 1) r = rex_send(s, b[0].buf, (int)b[0].len, (int)fl);
    else {
        t = join183(b, n, &tot, 1);
        if (!t) return err183(E_NOBUFS);
        r = rex_send(s, t, (int)tot, (int)fl);
        HeapFree(GetProcessHeap(), 0, t);
    }
    if (r < 0) return -1;
    if (sent) *sent = (DWORD)r;
    return 0;
}
REXAPI int WINAPI rex_WSASendTo(SOCK s, WBUF *b, DWORD n, DWORD *sent, DWORD fl, const void *a, int al, LPOVERLAPPED ov, CROUT cr)
{
    typedef int (WINAPI *P)(SOCK, WBUF *, DWORD, DWORD *, DWORD, const void *, int, LPOVERLAPPED, CROUT);
    P h = (P)ws2_183("WSASendTo"); SK *k; OP *o; int r; char *t; ULONG tot;
    if (h) return h(s, b, n, sent, fl, a, al, ov, cr);
    NEED(-1)
    if (!b || !n) return err183(E_INVAL);
    if (ov) {
        if (a && (al <= 0 || al > 32)) return err183(E_FAULT);
        OVL(k)
        o = op183((HANDLE)k->s, k->type == 1 ? K_SEND : K_SENDTO, ov, b, n, fl, cr);
        if (!o) { unlock(); return err183(E_NOBUFS); }
        if (a) { memcpy(o->to, a, (size_t)al); o->tolen = al; }
        return start183(k, o, 1, sent);
    }
    t = n == 1 ? b[0].buf : join183(b, n, &tot, 1);
    if (n == 1) tot = b[0].len;
    if (!t && n != 1) return err183(E_NOBUFS);
    r = a ? rex_sendto(s, t, (int)tot, (int)fl, a, al) : rex_send(s, t, (int)tot, (int)fl);
    if (n != 1) HeapFree(GetProcessHeap(), 0, t);
    if (r < 0) return -1;
    if (sent) *sent = (DWORD)r;
    return 0;
}
REXAPI BOOL WINAPI rex_WSAGetOverlappedResult(SOCK s, LPOVERLAPPED ov, DWORD *n, BOOL wait, DWORD *fl)
{
    typedef BOOL (WINAPI *P)(SOCK, LPOVERLAPPED, DWORD *, BOOL, DWORD *);
    P h = (P)ws2_183("WSAGetOverlappedResult"); HANDLE e; int i;
    if (h) return h(s, ov, n, wait, fl);
    if (!ov || !n) { err183(E_FAULT); return FALSE; }
    if ((DWORD)ov->Internal == ST_PENDING) {
        if (!wait) { err183(E_INCOMPLETE); return FALSE; }
        e = rexovl_event((HANDLE)s, ov->hEvent);
        while ((DWORD)*(volatile ULONG_PTR *)&ov->Internal == ST_PENDING) if (e) WaitForSingleObject(e, 200); else Sleep(5);
    }
    *n = (DWORD)ov->InternalHigh;
    if (fl) *fl = 0;
    if (!ov->Internal) return TRUE;
    for (i = 0; E183[i].e && E183[i].st != (DWORD)ov->Internal; i++) ;
    err183(E183[i].e ? E183[i].e : E_CONNRESET);
    return FALSE;
}
REXAPI int WINAPI rex_WSASendDisconnect(SOCK s, void *d)
{
    typedef int (WINAPI *P)(SOCK, void *);
    P h = (P)ws2_183("WSASendDisconnect");
    (void)d;
    return h ? h(s, d) : rex_shutdown(s, 1);
}
REXAPI int WINAPI rex_WSARecvDisconnect(SOCK s, void *d)
{
    typedef int (WINAPI *P)(SOCK, void *);
    P h = (P)ws2_183("WSARecvDisconnect");
    (void)d;
    return h ? h(s, d) : rex_shutdown(s, 0);
}

/* WSAPoll with select() */
typedef struct { SOCK s; short ev, rev; } PFD;
REXAPI int WINAPI rex_WSAPoll(PFD *p, ULONG n, int ms)
{
    typedef int (WINAPI *P)(PFD *, ULONG, int);
    P h = (P)ws2_183("WSAPoll"); FDS *f[3]; ULONG i; int r, q2, k, hit = 0, bad = 0; TVAL t; DWORD sz;
    if (h) return h(p, n, ms);
    NEED(-1)
    if (!p || !n) return err183(E_INVAL);
    sz = sizeof(FDS) + n * sizeof(SOCK);
    f[0] = (FDS *)HeapAlloc(GetProcessHeap(), 0, sz * 3);
    if (!f[0]) return err183(E_NOBUFS);
    f[1] = (FDS *)((char *)f[0] + sz); f[2] = (FDS *)((char *)f[1] + sz);
    f[0]->n = f[1]->n = f[2]->n = 0;
    for (i = 0; i < n; i++) {
        SOCK q; int ty, l = sizeof ty;
        p[i].rev = 0;
        if ((LONG_PTR)p[i].s < 0) continue;
        q = real183(p[i].s);
        if (HF(PI_GSO, H_getsockopt)(q, 0xFFFF, 0x1008, (char *)&ty, &l)) { p[i].rev = 4 /* POLLNVAL */; bad++; continue; }
        if (p[i].ev & 0x0300) f[0]->s[f[0]->n++] = q;
        if (p[i].ev & 0x0030) f[1]->s[f[1]->n++] = q;
        f[2]->s[f[2]->n++] = q;                             /* a connection that failed, out-of-band data */
    }
    if (bad) ms = 0;
    if (!f[2]->n) { r = 0; if (!bad && ms) Sleep(ms < 0 ? INFINITE : (DWORD)ms); }
    else {
        t.sec = ms / 1000; t.usec = (ms % 1000) * 1000;
        r = HF(PI_SEL, H_select)(0, f[0]->n ? f[0] : NULL, f[1]->n ? f[1] : NULL, f[2], ms < 0 ? NULL : &t);
    }
    if (r > 0) for (i = 0; i < n; i++) {
        SOCK q; UINT j; char c; int e = 0, l = sizeof e;
        if ((LONG_PTR)p[i].s < 0 || p[i].rev) continue;
        q = real183(p[i].s);
        for (k = 0; k < 3; k++) {
            FDS *g = f[k];
            if ((k == 0 && !(p[i].ev & 0x0300)) || (k == 1 && !(p[i].ev & 0x0030))) continue;
            for (j = 0; j < g->n && g->s[j] != q; j++) ;
            if (j == g->n) continue;
            if (k == 0) {
                q2 = HF(PI_RCV, H_recv)(q, &c, 1, 2 /* MSG_PEEK */);
                if (q2 > 0) p[i].rev |= (short)(p[i].ev & 0x0100);
                else if (q2 == 0) p[i].rev |= 2 /* POLLHUP */;
                else { e = gete183(); p[i].rev |= (short)(e == E_CONNRESET || e == E_CONNABORTED ? 3 : e == E_MSGSIZE || e == E_NOTCONN || e == E_WOULDBLOCK || e == E_OPNOTSUPP ? p[i].ev & 0x0100 : 1); }
            }
            else if (k == 1) p[i].rev |= (short)(p[i].ev & 0x0010);
            else {
                HF(PI_GSO, H_getsockopt)(q, 0xFFFF, 0x1007, (char *)&e, &l);
                if (e) p[i].rev |= 3; else if (p[i].ev & 0x0400) p[i].rev |= 0x0400;
                else { SK *sk; int cn; lock(); sk = find(p[i].s); cn = sk && sk->type == 1 && !isconn(sk); unlock(); if (cn) p[i].rev |= 3; }
            }
        }
    }
    HeapFree(GetProcessHeap(), 0, f[0]);
    if (r < 0 && !bad) return -1;
    for (i = 0; i < n; i++) if (p[i].rev) hit++;
    return hit;
}

/* ---- MSWSOCK: AcceptEx, ConnectEx, DisconnectEx --------------------------- */
REXAPI BOOL WINAPI rex_AcceptEx(SOCK l, SOCK a, void *buf, DWORD rl, DWORD ll, DWORD al, DWORD *got, LPOVERLAPPED ov)
{
    typedef BOOL (WINAPI *P)(SOCK, SOCK, void *, DWORD, DWORD, DWORD, DWORD *, LPOVERLAPPED);
    SK *k, *t; OP *o; int r;
    if (init183() == 2) {
        HMODULE m = LoadLibraryA("MSWSOCK.DLL"); P h = m ? (P)GetProcAddress(m, "AcceptEx") : NULL;
        if (h) return h(l, a, buf, rl, ll, al, got, ov);
        err183(E_OPNOTSUPP); return FALSE;
    }
    NEED(FALSE)
    if (!ov || !buf || ll < 32 || al < 32) { err183(E_INVAL); return FALSE; }
    lock();
    k = get(l); t = get(a);
    if (!k || !t) { unlock(); err183(E_NOTSOCK); return FALSE; }
    if (t->conn || t->real != t->s) { unlock(); err183(E_INVAL); return FALSE; }
    if (!async_on(k, 0)) { unlock(); err183(E_NOBUFS); return FALSE; }
    o = op183((HANDLE)k->s, K_ACCEPT, ov, NULL, 0, 0, NULL);
    if (!o) { unlock(); err183(E_NOBUFS); return FALSE; }
    o->as = a; o->ab = (char *)buf; o->rl = rl; o->ll = ll; o->al = al;
    r = start183(k, o, 0, got);
    return r == 0;
}
REXAPI void WINAPI rex_GetAcceptExSockaddrs(void *buf, DWORD rl, DWORD ll, DWORD al, void **la, int *lan, void **ra, int *ran)
{
    typedef void (WINAPI *P)(void *, DWORD, DWORD, DWORD, void **, int *, void **, int *);
    if (init183() == 2) {
        HMODULE m = LoadLibraryA("MSWSOCK.DLL"); P h = m ? (P)GetProcAddress(m, "GetAcceptExSockaddrs") : NULL;
        if (h) { h(buf, rl, ll, al, la, lan, ra, ran); return; }
    }
    (void)al;
    if (la) *la = (char *)buf + rl;
    if (lan) *lan = *(WORD *)((char *)buf + rl) == 23 ? 28 : 16;
    if (ra) *ra = (char *)buf + rl + ll;
    if (ran) *ran = *(WORD *)((char *)buf + rl + ll) == 23 ? 28 : 16;
}
static BOOL WINAPI connectex183(SOCK s, const void *a, int n, void *b, DWORD bl, DWORD *sent, LPOVERLAPPED ov)
{
    SK *k; OP *o; int r, e; WBUF w; CROUT cr = NULL;
    if (!ov) { err183(E_INVAL); return FALSE; }
    lock(); k = get(s);
    if (!k) { unlock(); err183(E_NOTSOCK); return FALSE; }
    if (k->conn) { unlock(); err183(E_ISCONN); return FALSE; }
    if (!async_on(k, 0)) { unlock(); err183(E_NOBUFS); return FALSE; }
    w.buf = (char *)b; w.len = b ? bl : 0;
    o = op183((HANDLE)k->s, K_CONNECT, ov, &w, 1, 0, cr);
    if (!o) { unlock(); err183(E_NOBUFS); return FALSE; }
    if (o->ev) ResetEvent(o->ev);
    ov->InternalHigh = 0; ov->Internal = ST_PENDING;
    k->isconnecting = 1;
    o->next = k->sq; k->sq = o;                             /* before the call: the message must find it */
    r = HF(PI_SAI, H_connect)(k->real, a, n);
    e = r ? gete183() : 0;
    if (!e) pump183(k, F_CONNECT, 0);                       /* connected already */
    else if (e != E_WOULDBLOCK) {                           /* it failed at once: no completion */
        k->sq = o->next; k->isconnecting = 0;
        HeapFree(GetProcessHeap(), 0, o);
        ov->Internal = (ULONG_PTR)(LONG)E183[e183(e)].st;
        unlock();
        err183(e);
        return FALSE;
    }
    unlock();
    if (sent) *sent = 0;
    err183(E_PENDING);
    return FALSE;
}
static BOOL WINAPI disconnectex183(SOCK s, LPOVERLAPPED ov, DWORD fl, DWORD resv)
{
    if (ov || (fl & 2) || resv) { err183(E_OPNOTSUPP); return FALSE; }      /* the socket again for another connection */
    return rex_shutdown(s, 1) == 0;
}

/* ---- WSAIoctl ------------------------------------------------------------- */
BOOL WINAPI rex_TransmitFile(SOCK s, HANDLE f, DWORD n, DWORD per, LPOVERLAPPED ov, void *b, DWORD fl);      /* shimapi190.c */
REXAPI int WINAPI rex_WSAIoctl(SOCK s, DWORD c, void *in, DWORD nin, void *out, DWORD nout, DWORD *ret, LPOVERLAPPED ov, CROUT cr)
{
    typedef int (WINAPI *P)(SOCK, DWORD, void *, DWORD, void *, DWORD, DWORD *, LPOVERLAPPED, CROUT);
    static const GUID gCon = { 0x25A207B9, 0xDDF3, 0x4660, { 0x8E, 0xE9, 0x76, 0xE5, 0x8C, 0x74, 0x06, 0x3E } };
    static const GUID gAcc = { 0xB5367DF1, 0xCBAC, 0x11CF, { 0x95, 0xCA, 0x00, 0x80, 0x5F, 0x48, 0xA1, 0x92 } };
    static const GUID gAdr = { 0xB5367DF2, 0xCBAC, 0x11CF, { 0x95, 0xCA, 0x00, 0x80, 0x5F, 0x48, 0xA1, 0x92 } };
    static const GUID gTrf = { 0xB5367DF0, 0xCBAC, 0x11CF, { 0x95, 0xCA, 0x00, 0x80, 0x5F, 0x48, 0xA1, 0x92 } };
    static const GUID gDis = { 0x7FDA2E11, 0x8630, 0x436F, { 0xA0, 0x31, 0xF5, 0x36, 0xA6, 0xEE, 0xC1, 0x57 } };
    P h = (P)ws2_183("WSAIoctl"); int e = 0; DWORD n = 0;
    if (h) return h(s, c, in, nin, out, nout, ret, ov, cr);
    NEED(-1)
    switch (c) {
    case 0x8004667EUL: case 0x4004667FUL: case 0x40047307UL: {      /* FIONBIO, FIONREAD, SIOCATMARK */
        ULONG v = 0;
        if (c == 0x8004667EUL) { if (!in || nin < 4) { e = E_FAULT; break; } v = *(ULONG *)in; }
        else if (!out || nout < 4) { e = E_FAULT; break; }
        if (rex_ioctlsocket(s, (long)c, &v)) e = gete183();
        else if (c != 0x8004667EUL) { *(ULONG *)out = v; n = 4; }
        break; }
    case 0xC8000006UL: {                                            /* SIO_GET_EXTENSION_FUNCTION_POINTER */
        FARPROC f = NULL;
        if (!in || nin < sizeof(GUID) || !out || nout < sizeof(FARPROC)) { e = E_FAULT; break; }
        if (!memcmp(in, &gCon, 16)) f = (FARPROC)connectex183;
        else if (!memcmp(in, &gAcc, 16)) f = (FARPROC)rex_AcceptEx;
        else if (!memcmp(in, &gAdr, 16)) f = (FARPROC)rex_GetAcceptExSockaddrs;
        else if (!memcmp(in, &gDis, 16)) f = (FARPROC)disconnectex183;
        else if (!memcmp(in, &gTrf, 16)) f = (FARPROC)rex_TransmitFile;
        if (!f) { e = E_INVAL; break; }
        *(FARPROC *)out = f; n = sizeof(FARPROC);
        break; }
    case 0x48000022UL:                                              /* SIO_BASE_HANDLE */
        if (!out || nout < sizeof(SOCK)) { e = E_FAULT; break; }
        *(SOCK *)out = s; n = sizeof(SOCK);
        break;
    case 0x9800000CUL:                                              /* SIO_UDP_CONNRESET: Winsock 1.1 never reports one */
        if (!in || nin < 4) e = E_FAULT; else if (*(DWORD *)in) e = E_OPNOTSUPP;
        break;
    case 0x98000004UL: {                                            /* SIO_KEEPALIVE_VALS: on or off, then two times in ms */
        const DWORD *k = (const DWORD *)in; int on, a, b;
        if (!in || nin < 12) { e = E_FAULT; break; }
        on = k[0] != 0; a = (int)(k[1] / 1000); b = (int)(k[2] / 1000);
        if (on && (!k[1] || !k[2])) { e = E_INVAL; break; }
        if (!a) a = 1; if (!b) b = 1;
        if (rex_setsockopt(s, 0xFFFF, 8, (const char *)&on, 4) || (on && (rex_setsockopt(s, 6, 3, (const char *)&a, 4) || rex_setsockopt(s, 6, 17, (const char *)&b, 4)))) e = gete183();
        break; }
    default: e = E_OPNOTSUPP;
    }
    if (ret) *ret = n;
    if (e) return err183(e);
    if (ov) {                                                       /* done at once, reported like every overlapped operation */
        void *port; ULONG_PTR key;
        ov->InternalHigh = n; ov->Internal = 0;
        if (!rexovl_noport((HANDLE)s, ov->hEvent) && !(rexsh_port_mode((HANDLE)s) & 1) && rexsh_port_find((HANDLE)s, &port, &key)) rexsh_port_queue(port, n, key, ov, 0);
        if (ov->hEvent) SetEvent(rexovl_event((HANDLE)s, ov->hEvent));
    }
    return 0;
}

/* ---- which calls of a Winsock 1.1 system lead here ------------------------- */
static const char *const L183[] = { "accept", "bind", "closesocket", "connect", "getpeername", "getsockname", "getsockopt", "ioctlsocket",
    "listen", "recv", "recvfrom", "select", "send", "sendto", "setsockopt", "shutdown", "socket", "WSAAsyncSelect", "WSAStartup",
    "gethostbyname", "gethostbyaddr", "gethostname", "getservbyname", "getservbyport", "getprotobyname", "getprotobynumber" };         /* (shimapi510.c) */
/* asked by REXCORE for GetProcAddress on the Winsock DLL (other DLLs may well export a "connect"); rexh_sock11() is the install-time twin */
REXAPI BOOL WINAPI rex_RexSock11(LPCSTR name)
{
    int i;
    if (init183() != 1) return FALSE;
    for (i = 0; i < (int)(sizeof L183 / sizeof L183[0]); i++) if (!rexl_ncmp(name, L183[i])) return TRUE;
    return FALSE;
}
