/*
 * shimapi510.c - RetroExtender shim, batch 510: sockets between the programs
 *                of one computer where no TCP/IP is installed
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows NT 3.x is set up without TCP/IP unless its owner asks for it.  Its
 * WSOCK32.DLL is there and WSAStartup succeeds, but no socket can be made
 * (measured on NT 3.51: socket() fails with error 2, every name with 11004).
 * Many programs of today use sockets inside one computer only, to talk to a
 * second process or to their own threads: Python's IDLE ("Port Binding
 * Error"), Java's selectors, development tools and their debuggers.
 *
 * Here are the calls of Winsock 1.1 for the addresses 127.x.x.x, in shared
 * memory.  They take the place of the system's in the table of shimapi183.c
 * (which adds Winsock 2, and shimapi260.c IPv6 sockets, on top) when, and
 * only when, the system itself cannot make a socket.  Nothing is pretended:
 *
 *   127.x.x.x        the programs of this computer that run under REX
 *   anything else    WSAENETUNREACH, as with TCP/IP and no network
 *   names            "localhost" and this computer's own; others
 *                    WSAHOST_NOT_FOUND
 *
 * How: a section holds the sockets and a store of 4 KB pieces for the data on
 * its way; a mutex guards both.  What a socket receives hangs at that socket,
 * a stream's sender waits when 64 KB are there.  Every process has a named
 * event; it is set when something happened to one of its sockets by another
 * process, and a thread here then wakes the calls that wait and posts the
 * window messages of WSAAsyncSelect.  A named mutex says that a process still
 * lives: the sockets of one that is gone are closed by the others.
 *
 * Not there: raw sockets, multicast, sockets inherited by a child process,
 * ReadFile / WriteFile on a socket, WSAAsyncGetXbyY.  Programs that import
 * WSOCK32 instead of WS2_32 are left to the system.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI
typedef UINT_PTR SOCK;
#define NOSOCK (~(SOCK)0)
typedef struct { UINT n; SOCK s[1]; } FDS;
typedef struct { long sec, usec; } TVAL;
typedef struct { short fam; WORD port; DWORD addr; char z[8]; } SIN;
typedef struct { char *name; char **al; short type, len; char **addr; } HOSTENT_;
typedef struct { char *name; char **al; short port; char *proto; } SERVENT_;
typedef struct { char *name; char **al; short proto; } PROTOENT_;
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
#undef GetTickCount

#define NSL 512                     /* sockets of the whole computer */
#define NCH 1024                    /* pieces of data on their way */
#define CHSZ 4096
#define WINDOW 65536UL              /* bytes that wait at one socket */
#define NOWN 4
enum { S_FREE, S_OPEN, S_LISTEN, S_CONN, S_FAILED };
#define F_READ    0x01
#define F_WRITE   0x02
#define F_OOB     0x04
#define F_ACCEPT  0x08
#define F_CONNECT 0x10
#define F_CLOSE   0x20

typedef struct {                    /* a socket.  Addresses and ports in the network's order */
    BYTE st, type, bound, reuse, excl, inl;
    BYTE eof, rst, shr, shw;        /* the other side sends no more; the connection was broken; shutdown() for reading, writing */
    BYTE oobf, oob, nbc, told;      /* an urgent byte; connect() was called without waiting, and its end was told */
    DWORD serial, addr, paddr; WORD port, pport;
    int peer; DWORD pserial;
    int head, tail, nch; DWORD bytes;
    int lsn, qnext, qhead, qtail, qn, qmax;     /* accept(): the listener of a connection nobody has taken yet; its queue */
    int err; WORD lon, ltime; DWORD sndbuf, rcvbuf; int opt[16];
    struct { DWORD pid, h; } own[NOWN];
} SL;
typedef struct { int next; DWORD off, len; DWORD addr; WORD port; } CH;
typedef struct { DWORD magic, serial; WORD eph, pad; int freech, nfree; SL s[NSL]; CH c[NCH]; BYTE d[NCH][CHSZ]; } MEM;
#define MAGIC 0x4F4C5852UL

typedef struct LK { struct LK *next; SOCK h; int i; DWORD serial; int nb; HWND w; UINT m; long ev, posted; } LK;       /* this process' view of a socket */
static MEM *g_m; static HANDLE g_mx, g_w, g_life; static int g_on = -1; static LK *g_t[64]; static int g_nlk; static DWORD g_pid;
static HANDLE g_wait[64]; static int g_nwait;
static struct { DWORD pid; HANDLE h; } g_peer[32];
static int  (WINAPI *g_geterr)(void); static void (WINAPI *g_seterr)(int);
#define TH(h) (((UINT)(h) >> 2) & 63)

static int fail(int e) { if (g_seterr) g_seterr(e); else SetLastError((DWORD)e); return -1; }
static void lk(void) { WaitForSingleObject(g_mx, INFINITE); }           /* (left by a dead process: taken over) */
#define ulk() ReleaseMutex(g_mx)
static WORD sw(WORD v) { return (WORD)(v >> 8 | v << 8); }
#define LOCAL(a) (((a) & 0xFF) == 127)
#define ME 0x0100007FUL             /* 127.0.0.1 */

/* ---- waking -------------------------------------------------------------- */
static void eval(LK *k);
static void wakeown(int i)          /* this process: the calls that wait, the window messages */
{
    int j; LK *k;
    for (j = 0; j < g_nwait; j++) SetEvent(g_wait[j]);
    for (j = 0; j < 64; j++) for (k = g_t[j]; k; k = k->next) if (k->w && (i < 0 || k->i == i)) eval(k);
}
static void wake(int i)
{
    SL *s = &g_m->s[i]; int j, n; char b[32]; HANDLE h;
    if (s->lsn >= 0) { if (s->lsn < NSL) wake(s->lsn); return; }
    for (j = 0; j < NOWN; j++) {
        if (!s->own[j].pid) continue;
        if (s->own[j].pid == g_pid) { wakeown(i); continue; }
        for (n = 0; n < 32 && g_peer[n].h && g_peer[n].pid != s->own[j].pid; n++) ;
        if (n == 32) { CloseHandle(g_peer[0].h); g_peer[0].h = NULL; n = 0; }
        if (!g_peer[n].h) {
            wsprintfA(b, "REXLO_W%08lX", s->own[j].pid);
            if ((h = OpenEventA(EVENT_MODIFY_STATE, FALSE, b)) == NULL) continue;      /* gone: reap() closes its sockets */
            g_peer[n].h = h; g_peer[n].pid = s->own[j].pid;
        }
        SetEvent(g_peer[n].h);
    }
}

/* ---- data ---------------------------------------------------------------- */
static int newch(void)
{
    int c = g_m->freech;
    if (c < 0) return -1;
    g_m->freech = g_m->c[c].next; g_m->nfree--;
    g_m->c[c].next = -1; g_m->c[c].off = g_m->c[c].len = 0;
    return c;
}
static void drophead(SL *s)
{
    int c = s->head;
    s->head = g_m->c[c].next; if (s->head < 0) s->tail = -1;
    s->nch--; g_m->c[c].next = g_m->freech; g_m->freech = c; g_m->nfree++;
}
static void drain(SL *s) { while (s->head >= 0) drophead(s); s->bytes = 0; }
static DWORD room(const SL *p)      /* how much a stream's sender may give it now */
{
    DWORD n = p->bytes >= WINDOW ? 0 : WINDOW - p->bytes, f;
    f = g_m->nfree > 8 ? (DWORD)(g_m->nfree - 8) * CHSZ : 0;        /* one socket must not take the last of the store */
    return n < f ? n : f;
}
static void put(SL *p, const char *b, DWORD n)
{
    CH *c; DWORD k; int i;
    while (n) {
        i = p->tail; c = i >= 0 ? &g_m->c[i] : NULL;
        if (!c || c->off + c->len >= CHSZ) {
            if ((i = newch()) < 0) return;                          /* (room() was asked before) */
            c = &g_m->c[i];
            if (p->tail >= 0) g_m->c[p->tail].next = i; else p->head = i;
            p->tail = i; p->nch++;
        }
        k = CHSZ - c->off - c->len; if (k > n) k = n;
        memcpy(g_m->d[i] + c->off + c->len, b, k);
        c->len += k; p->bytes += k; b += k; n -= k;
    }
}
static DWORD take(SL *s, char *b, DWORD n, int peek)
{
    DWORD got = 0, k; int i = s->head; CH *c;
    while (i >= 0 && got < n) {
        c = &g_m->c[i]; k = c->len < n - got ? c->len : n - got;
        memcpy(b + got, g_m->d[i] + c->off, k); got += k;
        if (peek) { i = c->next; continue; }
        c->off += k; c->len -= k; s->bytes -= k;
        if (!c->len) drophead(s);
        i = s->head;
        if (c->len) break;
    }
    return got;
}
/* a datagram: pieces of its own, the whole length in "off" of the first */
static int putdg(SL *p, const char *b, DWORD n, DWORD addr, WORD port)
{
    int need = n ? (int)((n + CHSZ - 1) / CHSZ) : 1, first = 1, i; DWORD k; CH *c;
    if (p->nch + need > 64 || g_m->nfree - 8 < need) return 0;      /* no room: lost, as datagrams are */
    p->bytes += n;
    do {
        i = newch(); c = &g_m->c[i]; k = n > CHSZ ? CHSZ : n;
        memcpy(g_m->d[i], b, k); c->len = k; c->off = first ? n | 0x80000000UL : 0; c->addr = addr; c->port = port; first = 0;
        if (p->tail >= 0) g_m->c[p->tail].next = i; else p->head = i;
        p->tail = i; p->nch++; b += k; n -= k;
    } while (n);
    return 1;
}
static DWORD dglen(const SL *s) { return s->head < 0 ? 0 : g_m->c[s->head].off & 0x7FFFFFFFUL; }

/* ---- making and closing -------------------------------------------------- */
static int newslot(int type)
{
    int i; SL *s;
    for (i = 0; i < NSL && g_m->s[i].st != S_FREE; i++) ;
    if (i == NSL) return -1;
    s = &g_m->s[i]; memset(s, 0, sizeof *s);
    s->st = S_OPEN; s->type = (BYTE)type; s->serial = ++g_m->serial;
    s->peer = s->head = s->tail = s->lsn = s->qnext = s->qhead = s->qtail = -1;
    s->sndbuf = s->rcvbuf = 8192;
    return i;
}
static SL *peerof(const SL *s)
{
    if (s->peer < 0 || g_m->s[s->peer].st == S_FREE || g_m->s[s->peer].serial != s->pserial) return NULL;
    return &g_m->s[s->peer];
}
static void endslot(int i, int hard)
{
    SL *s = &g_m->s[i], *p; int q, n;
    if (s->st == S_FREE) return;
    if (s->st == S_LISTEN) for (q = s->qhead; q >= 0; q = n) { n = g_m->s[q].qnext; g_m->s[q].lsn = NSL; endslot(q, 1); }
    if (s->type == 1 && (p = peerof(s)) != NULL) {
        if (hard || s->bytes || (s->lon && !s->ltime)) p->rst = 1;      /* what nobody has read is lost: the other side hears so */
        else p->eof = 1;
        p->peer = -1; wake(s->peer);
    }
    drain(s); s->st = S_FREE; s->serial = 0;
}
static int alive(DWORD pid)
{
    char b[32]; HANDLE h;
    if (pid == g_pid) return 1;
    wsprintfA(b, "REXLO_P%08lX", pid);
    h = OpenMutexA(SYNCHRONIZE, FALSE, b);
    if (h) CloseHandle(h);
    return h != NULL || GetLastError() == ERROR_ACCESS_DENIED;
}
static void leave(int i, DWORD pid)     /* one owner less; the last one closes the socket */
{
    SL *s = &g_m->s[i]; int j, n = 0;
    for (j = 0; j < NOWN; j++) { if (s->own[j].pid == pid) s->own[j].pid = 0; if (s->own[j].pid) n++; }
    if (!n) endslot(i, 0);
}
static void reap(int own)           /* the sockets of processes that are gone; own: also those an earlier process of this number left */
{
    DWORD seen[32]; BYTE ok[32]; int n = 0, i, j, k; DWORD p;
    for (i = 0; i < NSL; i++) {
        if (g_m->s[i].st == S_FREE || g_m->s[i].lsn >= 0) continue;
        for (j = 0; j < NOWN; j++) {
            if ((p = g_m->s[i].own[j].pid) == 0) continue;
            for (k = 0; k < n && seen[k] != p; k++) ;
            if (k == n) { if (n == 32) k = 0; else n++; seen[k] = p; ok[k] = (BYTE)(p == g_pid ? !own : alive(p)); }
            if (!ok[k]) { leave(i, p); if (g_m->s[i].st == S_FREE) break; }
        }
    }
    for (i = 0; i < 32; i++) if (g_peer[i].h) {         /* an event kept open would answer for a later process of that number */
        for (k = 0; k < n && !(seen[k] == g_peer[i].pid && ok[k]); k++) ;
        if (k == n) { CloseHandle(g_peer[i].h); g_peer[i].h = NULL; }
    }
}
static DWORD WINAPI watch(LPVOID x)
{
    (void)x;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    for (;;) {
        DWORD r = WaitForSingleObject(g_w, g_nlk ? 1000 : 30000);
        lk();
        if (r == WAIT_TIMEOUT && g_nlk) reap(0);
        wakeown(-1);
        ulk();
    }
}

/* ---- the program's numbers ------------------------------------------------ */
static LK *add(HANDLE h, int i)
{
    LK *k = (LK *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *k);
    if (!k) return NULL;
    k->h = (SOCK)h; k->i = i; k->serial = g_m->s[i].serial; k->next = g_t[TH(h)]; g_t[TH(h)] = k;
    if (!g_nlk++) SetEvent(g_w);
    return k;
}
static LK *find(SOCK h, SL **s)     /* locked; NULL: not a socket (the error is set) */
{
    LK *k; int i, j;
    for (k = g_t[TH(h)]; k && k->h != h; k = k->next) ;
    if (!k && h != NOSOCK)                                          /* copied into this process by another one (WSADuplicateSocket) */
        for (i = 0; i < NSL && !k; i++) if (g_m->s[i].st != S_FREE) for (j = 0; j < NOWN; j++)
            if (g_m->s[i].own[j].pid == g_pid && g_m->s[i].own[j].h == (DWORD)h) { k = add((HANDLE)h, i); break; }
    if (!k || g_m->s[k->i].serial != k->serial) { fail(10038); return NULL; }
    *s = &g_m->s[k->i];
    return k;
}
static int own(int i, DWORD pid, DWORD h)
{
    int j;
    for (j = 0; j < NOWN; j++) if (!g_m->s[i].own[j].pid) { g_m->s[i].own[j].pid = pid; g_m->s[i].own[j].h = h; return 1; }
    return 0;
}
static LK *give(int i)              /* a handle of the kernel stands for the socket: no number is used twice, and it can be copied */
{
    HANDLE h = CreateEventA(NULL, TRUE, FALSE, NULL); LK *k;
    if (!h) return NULL;
    if ((k = add(h, i)) == NULL) { CloseHandle(h); return NULL; }
    own(i, g_pid, (DWORD)(ULONG_PTR)h);
    return k;
}
/* WSADuplicateSocket: the handle h of process pid means this socket too */
int rexsh_lo_dup(SOCK s, DWORD pid, HANDLE h)
{
    SL *p; LK *k; int r = 0;
    if (g_on != 1) return 1;
    lk(); k = find(s, &p); if (k) r = own(k->i, pid, (DWORD)(ULONG_PTR)h); ulk();
    return r;
}

/* ---- what is ready ------------------------------------------------------- */
static int canread(const SL *s) { return s->st == S_LISTEN ? s->qn > 0 : s->type == 2 ? s->head >= 0 : s->st == S_CONN && (s->bytes || s->eof || s->rst || s->shr); }
static int canwrite(const SL *s)
{
    SL *p;
    if (s->type == 2) return 1;
    if (s->st != S_CONN) return 0;
    if (s->rst || s->shw || (p = peerof(s)) == NULL) return 1;      /* (the call fails at once) */
    return room(p) > 0;
}
static int canexc(const SL *s) { return (s->st == S_FAILED && s->nbc) || (s->oobf && !s->inl); }
static void tell(LK *k, long ev, int e)
{
    if (!(k->ev & ev) || (k->posted & ev)) return;
    if (PostMessageA(k->w, k->m, (WPARAM)k->h, (LPARAM)((DWORD)ev | (DWORD)e << 16))) k->posted |= ev;
}
static void eval(LK *k)             /* the messages of WSAAsyncSelect: each once, until the call that asks for it again */
{
    SL *s = &g_m->s[k->i];
    if (!k->w || s->serial != k->serial) return;
    if (s->st == S_LISTEN) { if (s->qn) tell(k, F_ACCEPT, 0); return; }
    if (s->type == 1 && s->nbc && !s->told) {
        if (s->st == S_FAILED) { s->told = 1; tell(k, F_CONNECT, s->err); return; }
        if (s->st == S_CONN) { s->told = 1; tell(k, F_CONNECT, 0); }
    }
    if (s->type == 2 ? s->bound : s->st == S_CONN && !s->shw && !s->rst && canwrite(s)) tell(k, F_WRITE, 0);
    if (s->oobf && !s->inl) tell(k, F_OOB, 0);
    if (s->type == 2 ? s->head >= 0 : s->bytes && !s->rst) tell(k, F_READ, 0);
    if (s->type == 1 && s->st == S_CONN && (s->rst || (s->eof && !s->bytes))) tell(k, F_CLOSE, s->rst ? 10054 : 0);
}

/* a call that waits: an event in the list first, then the question, then the wait - so nothing is missed.  The slices are for a wake that never came */
typedef struct { HANDLE e; int in; DWORD t0, ms; } W;
static void wbeg(W *w, DWORD ms) { w->e = NULL; w->in = 0; w->t0 = GetTickCount(); w->ms = ms; }
static int wgo(W *w)                /* locked, and locked again after it.  0: the time is over */
{
    DWORD t = GetTickCount() - w->t0, n = 100;
    if (w->ms != INFINITE) { if (t >= w->ms) return 0; if (w->ms - t < n) n = w->ms - t; }
    if (!w->e) w->e = CreateEventA(NULL, FALSE, FALSE, NULL);
    if (w->e && !w->in && g_nwait < 64) { g_wait[g_nwait++] = w->e; w->in = 1; }
    if (!w->in && n > 10) n = 10;
    ulk();
    if (w->e) WaitForSingleObject(w->e, n); else Sleep(n);
    lk();
    return 1;
}
static void wend(W *w)              /* locked */
{
    int i;
    if (w->in) { for (i = 0; i < g_nwait && g_wait[i] != w->e; i++) ; if (i < g_nwait) g_wait[i] = g_wait[--g_nwait]; }
    if (w->e) CloseHandle(w->e);
}

/* ---- the calls ----------------------------------------------------------- */
static SOCK WINAPI l_socket(int af, int type, int proto)
{
    int i; LK *k; SOCK h = NOSOCK;
    if (af != 2) { fail(10047); return NOSOCK; }                    /* WSAEAFNOSUPPORT */
    if (type != 1 && type != 2) { fail(10044); return NOSOCK; }     /* WSAESOCKTNOSUPPORT */
    if (proto && proto != (type == 1 ? 6 : 17)) { fail(proto == 6 || proto == 17 ? 10041 : 10043); return NOSOCK; }
    lk();
    if ((i = newslot(type)) < 0) { reap(0); i = newslot(type); }
    if (i >= 0) { k = give(i); if (k) h = k->h; else g_m->s[i].st = S_FREE; }
    ulk();
    if (h == NOSOCK) fail(i < 0 ? 10024 : 10055);
    return h;
}
static int WINAPI l_close(SOCK h)
{
    LK *k, **q; SL *s;
    lk();
    if ((k = find(h, &s)) == NULL) { ulk(); return -1; }
    for (q = &g_t[TH(h)]; *q != k; q = &(*q)->next) ;
    *q = k->next; g_nlk--;
    leave(k->i, g_pid);
    wakeown(-2);                                                    /* a call of another thread that waits on it ends with WSAENOTSOCK */
    ulk();
    CloseHandle((HANDLE)h); HeapFree(GetProcessHeap(), 0, k);
    return 0;
}
static int sinok(const void *a, int n) { return a && n >= 16 && !IsBadReadPtr(a, 16); }
static int taken(int type, DWORD addr, WORD port, const SL *me)
{
    int i; const SL *s;
    for (i = 0; i < NSL; i++) {
        s = &g_m->s[i];
        if (s->st == S_FREE || s == me || !s->bound || s->type != type || s->port != port || s->lsn >= 0) continue;
        if (s->excl || me->excl) { if (s->addr == addr || !s->addr || !addr) return 1; continue; }
        if (s->addr == addr && !me->reuse) return 1;
    }
    return 0;
}
static int autoport(SL *s, DWORD addr)
{
    int n; WORD p;
    for (n = 0; n < 16000; n++) {
        if (g_m->eph < 49152 || g_m->eph > 65000) g_m->eph = 49152;
        p = sw(g_m->eph++);
        if (!taken(s->type, addr, p, s) && !taken(s->type, 0, p, s)) { s->addr = addr; s->port = p; s->bound = 1; return 1; }
    }
    return 0;
}
static int WINAPI l_bind(SOCK h, const void *a, int n)
{
    SL *s; const SIN *p = (const SIN *)a; int e = 0;
    if (!sinok(a, n)) return fail(10014);
    lk();
    if (!find(h, &s)) { ulk(); return -1; }
    if (p->fam != 2) e = 10047;
    else if (s->bound || s->st != S_OPEN) e = 10022;
    else if (p->addr && !LOCAL(p->addr)) e = 10049;                 /* WSAEADDRNOTAVAIL: not an address of this computer */
    else if (!p->port) { if (!autoport(s, p->addr)) e = 10048; }
    else if (taken(s->type, p->addr, p->port, s)) e = 10048;
    else { s->addr = p->addr; s->port = p->port; s->bound = 1; }
    if (!e) wake((int)(s - g_m->s));                                /* (FD_WRITE of a datagram socket) */
    ulk();
    return e ? fail(e) : 0;
}
static int WINAPI l_listen(SOCK h, int n)
{
    SL *s; int e = 0;
    lk();
    if (!find(h, &s)) { ulk(); return -1; }
    if (s->type != 1) e = 10045; else if (s->st == S_CONN) e = 10056; else if (!s->bound) e = 10022;
    else { s->st = S_LISTEN; s->qmax = n < 1 ? 1 : n < 5 ? 5 : n > 200 ? 200 : n; }
    ulk();
    return e ? fail(e) : 0;
}
static SL *listener(DWORD addr, WORD port)
{
    int i; SL *s, *any = NULL;
    for (i = 0; i < NSL; i++) {
        s = &g_m->s[i];
        if (s->st != S_LISTEN || s->port != port) continue;
        if (s->addr == addr) return s;
        if (!s->addr) any = s;
    }
    return any;
}
static int WINAPI l_connect(SOCK h, const void *a, int n)
{
    SL *s, *l, *c; LK *k; const SIN *p = (const SIN *)a; int e = 0, i, me;
    if (!sinok(a, n)) return fail(10014);
    lk();
    if ((k = find(h, &s)) == NULL) { ulk(); return -1; }
    me = k->i;
    if (s->type == 2) {                                             /* only a filter and a default address; AF_UNSPEC or no address takes it away */
        if (p->fam == 0 || (!p->addr && !p->port)) { s->paddr = 0; s->pport = 0; s->st = S_OPEN; }
        else if (p->fam != 2) e = 10047;
        else if (!LOCAL(p->addr)) e = 10051;
        else if (!s->bound && !autoport(s, ME)) e = 10048;
        else { s->paddr = p->addr; s->pport = p->port; s->st = S_CONN; }
        ulk();
        return e ? fail(e) : 0;
    }
    if (p->fam != 2) e = 10047;
    else if (s->st == S_CONN) e = 10056;
    else if (s->st == S_LISTEN) e = 10022;
    else if (!p->addr || !p->port) e = 10049;
    else if (!LOCAL(p->addr)) e = 10051;
    if (!e && !s->bound && !autoport(s, ME)) e = 10048;
    if (e) { ulk(); return fail(e); }
    if (!s->addr) s->addr = ME;
    s->nbc = (BYTE)(k->nb != 0); s->told = 0; s->err = 0; k->posted &= ~(long)(F_CONNECT | F_WRITE);
    l = listener(p->addr, p->port);
    if (l && l->qn < l->qmax && (i = newslot(1)) >= 0) {            /* the other end waits in the listener's queue */
        c = &g_m->s[i];
        c->st = S_CONN; c->bound = 1; c->addr = p->addr; c->port = p->port; c->paddr = s->addr; c->pport = s->port;
        c->peer = me; c->pserial = s->serial; c->lsn = (int)(l - g_m->s); c->inl = l->inl;
        if (l->qtail >= 0) g_m->s[l->qtail].qnext = i; else l->qhead = i;
        l->qtail = i; l->qn++;
        s->st = S_CONN; s->paddr = p->addr; s->pport = p->port; s->peer = i; s->pserial = c->serial; s->eof = s->rst = 0;
        wake(c->lsn);
    } else { s->st = S_FAILED; s->err = 10061; e = 10061; }
    if (k->nb) { e = 10035; wake(me); }                             /* the answer comes as an event, as over a network */
    else if (e) s->st = S_OPEN;
    ulk();
    return e ? fail(e) : 0;
}
static void sin_out(void *a, int *n, DWORD addr, WORD port)
{
    SIN x;
    if (!a || !n || *n < 1) return;
    memset(&x, 0, sizeof x); x.fam = 2; x.addr = addr; x.port = port;
    memcpy(a, &x, *n < 16 ? (size_t)*n : 16); if (*n > 16) *n = 16;
}
static SOCK WINAPI l_accept(SOCK h, void *a, int *n)
{
    SL *s, *c = NULL; LK *k, *q; int e = 0, i = -1; W w; SOCK r = NOSOCK;
    if ((a && (!n || IsBadWritePtr(n, 4))) || (a && *n < 16)) { fail(10014); return NOSOCK; }
    lk(); wbeg(&w, INFINITE);
    for (;;) {
        if ((k = find(h, &s)) == NULL) { e = -1; break; }
        if (s->st != S_LISTEN) { e = s->type == 2 ? 10045 : 10022; break; }
        k->posted &= ~(long)F_ACCEPT;
        if ((i = s->qhead) >= 0) {
            c = &g_m->s[i]; s->qhead = c->qnext; if (s->qhead < 0) s->qtail = -1; s->qn--; c->qnext = c->lsn = -1;
            if ((q = give(i)) == NULL) { endslot(i, 1); e = 10055; break; }
            q->nb = k->nb; q->w = k->w; q->m = k->m; q->ev = k->ev; r = q->h;       /* the listener's selection is the new socket's */
            sin_out(a, n, c->paddr, c->pport);
            eval(q); eval(k);
            break;
        }
        if (k->nb) { e = 10035; break; }
        wgo(&w);
    }
    wend(&w); ulk();
    if (e > 0) fail(e);
    return r;
}
static int WINAPI l_name(SOCK h, void *a, int *n)
{
    SL *s; int e = 0;
    if (!a || !n || IsBadWritePtr(n, 4) || *n < 16) return fail(10014);
    lk();
    if (!find(h, &s)) { ulk(); return -1; }
    if (!s->bound) e = 10022; else sin_out(a, n, s->addr, s->port);
    ulk();
    return e ? fail(e) : 0;
}
static int WINAPI l_peer(SOCK h, void *a, int *n)
{
    SL *s; int e = 0;
    if (!a || !n || IsBadWritePtr(n, 4) || *n < 16) return fail(10014);
    lk();
    if (!find(h, &s)) { ulk(); return -1; }
    if (s->st != S_CONN) e = 10057; else sin_out(a, n, s->paddr, s->pport);
    ulk();
    return e ? fail(e) : 0;
}
static int rcv(SOCK h, char *b, int n, int fl, void *a, int *al)
{
    SL *s, *p; LK *k; int e = 0, r = -1, i; DWORD t; W w; CH *c;
    if (n < 0 || (n && IsBadWritePtr(b, (UINT)n))) return fail(10014);
    if (a && (!al || IsBadWritePtr(al, 4) || *al < 16)) return fail(10014);
    lk(); wbeg(&w, INFINITE);
    for (;;) {
        if ((k = find(h, &s)) == NULL) { e = -1; break; }
        if (s->type == 2 ? !s->bound : s->st != S_CONN) { e = s->type == 2 ? 10022 : 10057; break; }
        if (s->shr) { e = 10058; break; }
        if (fl & 1) {                                               /* MSG_OOB */
            if (!s->oobf || s->inl) { e = 10022; break; }
            if (n) b[0] = (char)s->oob; r = n ? 1 : 0; if (!(fl & 2)) { s->oobf = 0; k->posted &= ~(long)F_OOB; }
            break;
        }
        if (s->type == 2) {
            if (s->head >= 0) {
                t = dglen(s); c = &g_m->c[s->head]; r = (int)(t < (DWORD)n ? t : (DWORD)n);
                if (a) sin_out(a, al, c->addr, c->port);
                { DWORD o = 0, m; i = s->head; while (o < (DWORD)r) { m = g_m->c[i].len; if (m > (DWORD)r - o) m = (DWORD)r - o; memcpy(b + o, g_m->d[i], m); o += m; i = g_m->c[i].next; } }
                if (!(fl & 2)) { DWORD o = 0; do { o += g_m->c[s->head].len; drophead(s); } while (o < t); s->bytes -= t; }
                k->posted &= ~(long)F_READ; eval(k);
                if (t > (DWORD)n) { r = -1; e = 10040; }            /* WSAEMSGSIZE: the rest is gone */
                break;
            }
        } else {
            if (s->rst) { drain(s); e = 10054; break; }
            if (s->bytes) {
                r = (int)take(s, b, (DWORD)n, fl & 2);
                if (a) sin_out(a, al, s->paddr, s->pport);
                k->posted &= ~(long)F_READ; eval(k);
                if (!(fl & 2) && (p = peerof(s)) != NULL) wake(s->peer);        /* there is room again */
                break;
            }
            if (s->eof || !n) { r = 0; break; }
        }
        k->posted &= ~(long)F_READ;
        if (k->nb) { e = 10035; break; }
        wgo(&w);
    }
    wend(&w); ulk();
    return e > 0 ? fail(e) : e ? -1 : r;
}
static int WINAPI l_recv(SOCK h, char *b, int n, int fl) { return rcv(h, b, n, fl, NULL, NULL); }
static int WINAPI l_recvfrom(SOCK h, char *b, int n, int fl, void *a, int *al) { return rcv(h, b, n, fl, a, al); }
static int WINAPI l_sendto(SOCK h, const char *b, int n, int fl, const void *a, int al)
{
    SL *s, *p, *any; LK *k; int e = 0, r = -1, done = 0, i; DWORD m, addr; WORD port; W w; const SIN *to = (const SIN *)a;
    if (n < 0 || (n && IsBadReadPtr(b, (UINT)n))) return fail(10014);
    if (a && !sinok(a, al)) return fail(10014);
    lk(); wbeg(&w, INFINITE);
    for (;;) {
        if ((k = find(h, &s)) == NULL) { e = -1; break; }
        if (s->shw) { e = 10058; break; }
        if (s->type == 2) {
            if (fl & 1) { e = 10045; break; }
            if (to) { addr = to->addr; port = to->port; } else if (s->st == S_CONN) { addr = s->paddr; port = s->pport; } else { e = 10057; break; }
            if (n > 65467) { e = 10040; break; }
            if (!addr || !port) { e = 10049; break; }
            if (!LOCAL(addr)) { e = 10051; break; }
            if (!s->bound && !autoport(s, 0)) { e = 10055; break; }
            for (any = NULL, p = NULL, i = 0; i < NSL && !p; i++) {
                SL *q = &g_m->s[i];
                if (q->st == S_FREE || q->type != 2 || !q->bound || q->port != port || (q->addr && q->addr != addr) || q->shr) continue;
                if (q->st == S_CONN && (q->paddr != (s->addr ? s->addr : ME) || q->pport != s->port)) continue;
                if (q->addr) p = q; else if (!any) any = q;
            }
            if (!p) p = any;
            if (p && putdg(p, b, (DWORD)n, s->addr ? s->addr : ME, s->port)) wake((int)(p - g_m->s));
            r = n; break;                                           /* nobody there, or no room: lost without a word */
        }
        if (s->st != S_CONN) { e = 10057; break; }
        if (s->rst || (p = peerof(s)) == NULL) { e = 10054; s->rst = 1; break; }
        if ((fl & 1) && n) {                                        /* MSG_OOB: the last byte is the urgent one */
            if (p->inl) put(p, b + n - 1, 1); else { p->oob = (BYTE)b[n - 1]; p->oobf = 1; }
            if (n > 1 && room(p)) put(p, b, (DWORD)(n - 1) < room(p) ? (DWORD)(n - 1) : room(p));
            wake(s->peer); r = n; break;
        }
        if (!n) { r = 0; break; }
        m = room(p); if (m > (DWORD)(n - done)) m = (DWORD)(n - done);
        if (m) { if (p->shr) ; else { put(p, b + done, m); wake(s->peer); } done += (int)m; if (done == n) { r = n; break; } }
        if (k->nb) { k->posted &= ~(long)F_WRITE; if (done) r = done; else e = 10035; break; }
        wgo(&w);
    }
    wend(&w); ulk();
    if (e && done) return done;
    return e > 0 ? fail(e) : e ? -1 : r;
}
static int WINAPI l_send(SOCK h, const char *b, int n, int fl) { return l_sendto(h, b, n, fl, NULL, 0); }
static int WINAPI l_shutdown(SOCK h, int how)
{
    SL *s, *p; int e = 0;
    if (how < 0 || how > 2) return fail(10022);
    lk();
    if (!find(h, &s)) { ulk(); return -1; }
    if (s->type == 1 && s->st != S_CONN) e = 10057;
    else {
        if (how != 1) s->shr = 1;
        if (how != 0 && !s->shw) { s->shw = 1; if (s->type == 1 && (p = peerof(s)) != NULL) { p->eof = 1; wake(s->peer); } }
        wake((int)(s - g_m->s));
    }
    ulk();
    return e ? fail(e) : 0;
}
static int WINAPI l_ioctl(SOCK h, long c, ULONG *v)
{
    SL *s; LK *k; int e = 0;
    if (!v || IsBadWritePtr(v, 4)) return fail(10014);
    lk();
    if ((k = find(h, &s)) == NULL) { ulk(); return -1; }
    if (c == (long)0x8004667E) { if (k->w && k->ev && !*v) e = 10022; else k->nb = *v != 0; }       /* FIONBIO */
    else if (c == 0x4004667F) *v = s->type == 2 ? dglen(s) : s->bytes;                              /* FIONREAD */
    else if (c == 0x40047307) *v = s->oobf ? 0 : 1;                                                 /* SIOCATMARK: TRUE when no urgent byte is on its way */
    else e = 10022;
    ulk();
    return e ? fail(e) : 0;
}
/* (6, 3 / 17 / 16: TCP_KEEPIDLE, TCP_KEEPINTVL, TCP_KEEPCNT of Windows 10 1709.  They say how soon a peer that has gone without a
 * word is noticed; here it is noticed at once, whatever they say.  libuv sets them before it connects: Node.js 22's fetch.) */
static const struct { int lv, o, d; } OPT[] = { { 0xFFFF, 8, 0 }, { 0xFFFF, 0x10, 0 }, { 0xFFFF, 0x20, 0 }, { 6, 1, 0 }, { 0, 8, 0 }, { 0, 7, 128 }, { 0, 9, 0 }, { 0, 2, 0 }, { 0, 3, 1 }, { 0, 4, 1 },
    { 6, 3, 7200 }, { 6, 17, 1 }, { 6, 16, 10 } };
static int WINAPI l_setopt(SOCK h, int lv, int o, const char *v, int n)
{
    SL *s; LK *k; int e = 0, i, x;
    if (lv == 0xFFFF && o == 0x7008) return 0;                      /* SO_OPENTYPE: every socket here can do both */
    if (!v || n < 1 || IsBadReadPtr(v, (UINT)n)) return fail(10014);
    x = n >= 4 ? *(const int *)v : n >= 2 ? *(const short *)v : *v;
    lk();
    if ((k = find(h, &s)) == NULL) { ulk(); return -1; }
    if (lv == 0xFFFF && o == 4) s->reuse = x != 0;
    else if (lv == 0xFFFF && o == -5) s->excl = x != 0;             /* SO_EXCLUSIVEADDRUSE */
    else if (lv == 0xFFFF && o == 0x100) s->inl = x != 0;
    else if (lv == 0xFFFF && o == 0x1001) s->sndbuf = (DWORD)x;
    else if (lv == 0xFFFF && o == 0x1002) s->rcvbuf = (DWORD)x;
    else if (lv == 0xFFFF && o == 0x80) { if (n < 4) e = 10014; else { s->lon = ((const WORD *)v)[0]; s->ltime = ((const WORD *)v)[1]; } }
    else if (lv == 0xFFFF && o == ~0x80) s->lon = (WORD)(x == 0);
    else if (lv == 0 && (o == 5 || o == 6)) e = 10049;              /* multicast groups: no interface that has any */
    else {
        for (i = 0; i < (int)(sizeof OPT / sizeof OPT[0]) && (OPT[i].lv != lv || OPT[i].o != o); i++) ;
        if (i == (int)(sizeof OPT / sizeof OPT[0])) e = 10042; else if (lv == 6 && o != 1 && x < 1) e = 10022; else s->opt[i] = x ^ OPT[i].d;
    }
    ulk();
    return e ? fail(e) : 0;
}
static int WINAPI l_getopt(SOCK h, int lv, int o, char *v, int *n)
{
    SL *s; LK *k; int e = 0, i, x = 0;
    if (!v || !n || IsBadWritePtr(n, 4) || *n < 1 || IsBadWritePtr(v, (UINT)*n)) return fail(10014);
    if (lv == 0xFFFF && o == 0x7008) { memset(v, 0, (size_t)*n); return 0; }
    lk();
    if ((k = find(h, &s)) == NULL) { ulk(); return -1; }
    if (lv == 0xFFFF && o == 2) x = s->st == S_LISTEN;
    else if (lv == 0xFFFF && o == 4) x = s->reuse;
    else if (lv == 0xFFFF && o == -5) x = s->excl;
    else if (lv == 0xFFFF && o == 0x80) { if (*n < 4) e = 10014; x = (int)((DWORD)s->ltime << 16 | s->lon); }
    else if (lv == 0xFFFF && o == ~0x80) x = !s->lon;
    else if (lv == 0xFFFF && o == 0x100) x = s->inl;
    else if (lv == 0xFFFF && o == 0x1001) x = (int)s->sndbuf;
    else if (lv == 0xFFFF && o == 0x1002) x = (int)s->rcvbuf;
    else if (lv == 0xFFFF && o == 0x1007) { x = s->err; s->err = 0; }
    else if (lv == 0xFFFF && o == 0x1008) x = s->type;
    else {
        for (i = 0; i < (int)(sizeof OPT / sizeof OPT[0]) && (OPT[i].lv != lv || OPT[i].o != o); i++) ;
        if (i == (int)(sizeof OPT / sizeof OPT[0])) e = 10042; else x = s->opt[i] ^ OPT[i].d;
    }
    ulk();
    if (e) return fail(e);
    if (*n > 4) *n = 4;
    memcpy(v, &x, (size_t)*n);
    return 0;
}
static int sweep(FDS *f, FDS *o, int (*is)(const SL *), int *bad)
{
    UINT i; int c = 0; SL *s;
    if (!f) return 0;
    for (i = 0; i < f->n; i++) { if (!find(f->s[i], &s)) { *bad = 1; return 0; } if (is(s)) { if (o) o->s[c] = f->s[i]; c++; } }
    if (o) o->n = (UINT)c;
    return c;
}
static int WINAPI l_select(int nfd, FDS *r, FDS *w, FDS *x, const TVAL *t)
{
    W q; int n, bad = 0; DWORD ms = INFINITE;
    (void)nfd;
    if (!(r && r->n) && !(w && w->n) && !(x && x->n)) return fail(10022);
    if (t) { if (t->sec < 0 || t->usec < 0) return fail(10022); ms = t->sec > 4000000L ? INFINITE - 1 : (DWORD)t->sec * 1000 + (DWORD)(t->usec + 999) / 1000; }
    lk(); wbeg(&q, ms);
    for (;;) {
        n = sweep(r, NULL, canread, &bad) + sweep(w, NULL, canwrite, &bad) + sweep(x, NULL, canexc, &bad);
        if (n || bad || !wgo(&q)) break;
    }
    if (!bad) { sweep(r, r, canread, &bad); sweep(w, w, canwrite, &bad); sweep(x, x, canexc, &bad); }     /* (written in place: the place never passes the one read) */
    wend(&q); ulk();
    return bad ? fail(10038) : n;
}
static int WINAPI l_async(SOCK h, HWND wnd, UINT m, long ev)
{
    SL *s; LK *k;
    if (ev && !IsWindow(wnd)) return fail(10022);
    lk();
    if ((k = find(h, &s)) == NULL) { ulk(); return -1; }
    k->w = ev ? wnd : NULL; k->m = m; k->ev = ev; k->posted = 0;
    if (ev) { k->nb = 1; eval(k); }
    ulk();
    return 0;
}

/* ---- names --------------------------------------------------------------- */
typedef struct { HOSTENT_ h; char *none, *list[2]; DWORD a; char name[260]; } HB;
static DWORD g_tls = 0xFFFFFFFFUL;
static void *mine(void)             /* the answer lies in memory of the thread, as Winsock's */
{
    void *p;
    if (g_tls == 0xFFFFFFFFUL) return NULL;
    p = TlsGetValue(g_tls);
    if (!p && (p = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(HB))) != NULL) TlsSetValue(g_tls, p);
    return p;
}
static HOSTENT_ *host(const char *name, DWORD a)
{
    HB *b = (HB *)mine();
    if (!b) { fail(10055); return NULL; }
    rexl_strcpyn(b->name, name, sizeof b->name); b->none = NULL; b->a = a; b->list[0] = (char *)&b->a; b->list[1] = NULL;
    b->h.name = b->name; b->h.al = &b->none; b->h.type = 2; b->h.len = 4; b->h.addr = b->list;
    return &b->h;
}
static int dotted(const char *s, DWORD *a)
{
    DWORD v, r = 0; int i, d;
    for (i = 0; i < 4; i++) {
        for (v = 0, d = 0; *s >= '0' && *s <= '9' && d < 4; s++, d++) v = v * 10 + (DWORD)(*s - '0');
        if (!d || v > 255 || *s != (i < 3 ? '.' : 0)) return 0;
        r |= v << 8 * i; s++;
    }
    *a = r;
    return 1;
}
static int WINAPI l_hostname(char *b, int n)
{
    char c[MAX_COMPUTERNAME_LENGTH + 1]; DWORD k = sizeof c;
    if (!b || n < 1 || !GetComputerNameA(c, &k) || lstrlenA(c) >= n) return fail(10014);
    lstrcpyA(b, c);
    return 0;
}
static HOSTENT_ *WINAPI l_byname(const char *n)
{
    char me[64]; DWORD a; int l;
    if (l_hostname(me, sizeof me)) me[0] = 0;
    if (!n || !n[0]) return host(me[0] ? me : "localhost", ME);
    if (dotted(n, &a)) return host(n, a);
    l = lstrlenA(n);
    if (!lstrcmpiA(n, "localhost") || !lstrcmpiA(n, me) || (l > 10 && !lstrcmpiA(n + l - 10, ".localhost"))) return host(n, ME);
    fail(11001);                                                    /* WSAHOST_NOT_FOUND */
    return NULL;
}
static HOSTENT_ *WINAPI l_byaddr(const char *p, int n, int af)
{
    DWORD a; char me[64];
    if (!p || n != 4 || af != 2) { fail(af != 2 ? 10047 : 10014); return NULL; }
    memcpy(&a, p, 4);
    if (!LOCAL(a)) { fail(11001); return NULL; }
    return host(a == ME || l_hostname(me, sizeof me) ? "localhost" : me, a);
}
static const struct { const char *n; WORD p; BYTE k; } SV[] = {     /* the well known ones (IANA); k: 1 tcp, 2 udp */
    { "echo", 7, 3 }, { "discard", 9, 3 }, { "daytime", 13, 3 }, { "ftp-data", 20, 1 }, { "ftp", 21, 1 }, { "ssh", 22, 1 }, { "telnet", 23, 1 }, { "smtp", 25, 1 }, { "time", 37, 3 },
    { "domain", 53, 3 }, { "tftp", 69, 2 }, { "gopher", 70, 1 }, { "finger", 79, 1 }, { "http", 80, 1 }, { "pop3", 110, 1 }, { "nntp", 119, 1 }, { "ntp", 123, 2 }, { "imap", 143, 1 },
    { "snmp", 161, 2 }, { "irc", 194, 1 }, { "ldap", 389, 1 }, { "https", 443, 1 }, { "syslog", 514, 2 }, { "imaps", 993, 1 }, { "pop3s", 995, 1 } };
typedef struct { SERVENT_ s; char *none; char name[24], proto[8]; } SB;
static SERVENT_ *serv(int i, const char *proto)
{
    SB *b = (SB *)mine();
    if (!b) { fail(10055); return NULL; }
    lstrcpyA(b->name, SV[i].n); lstrcpyA(b->proto, proto ? proto : SV[i].k & 1 ? "tcp" : "udp");
    b->none = NULL; b->s.name = b->name; b->s.al = &b->none; b->s.port = (short)sw(SV[i].p); b->s.proto = b->proto;
    return &b->s;
}
static int kind(const char *p) { return !p ? 3 : !lstrcmpiA(p, "tcp") ? 1 : !lstrcmpiA(p, "udp") ? 2 : 0; }
static SERVENT_ *WINAPI l_svname(const char *n, const char *p)
{
    int i;
    for (i = 0; n && i < (int)(sizeof SV / sizeof SV[0]); i++) if (!lstrcmpiA(n, SV[i].n) && (SV[i].k & kind(p))) return serv(i, p);
    fail(11004); return NULL;                                       /* WSANO_DATA */
}
static SERVENT_ *WINAPI l_svport(int port, const char *p)
{
    int i;
    for (i = 0; i < (int)(sizeof SV / sizeof SV[0]); i++) if (sw((WORD)port) == SV[i].p && (SV[i].k & kind(p))) return serv(i, p);
    fail(11004); return NULL;
}
static const struct { const char *n; short p; } PR[] = { { "ip", 0 }, { "icmp", 1 }, { "tcp", 6 }, { "udp", 17 }, { "ipv6", 41 }, { "ipv6-icmp", 58 } };
typedef struct { PROTOENT_ p; char *none; char name[16]; } PB;
static PROTOENT_ *prot(int i)
{
    PB *b;
    if (i == (int)(sizeof PR / sizeof PR[0])) { fail(11004); return NULL; }
    if ((b = (PB *)mine()) == NULL) { fail(10055); return NULL; }
    lstrcpyA(b->name, PR[i].n); b->none = NULL; b->p.name = b->name; b->p.al = &b->none; b->p.proto = PR[i].p;
    return &b->p;
}
static PROTOENT_ *WINAPI l_prname(const char *n) { int i; for (i = 0; i < (int)(sizeof PR / sizeof PR[0]) && (!n || lstrcmpiA(n, PR[i].n)); i++) ; return prot(i); }
static PROTOENT_ *WINAPI l_prnum(int n) { int i; for (i = 0; i < (int)(sizeof PR / sizeof PR[0]) && n != PR[i].p; i++) ; return prot(i); }

/* ---- is it needed?  --------------------------------------------------------- */
static int start(void)
{
    SECURITY_DESCRIPTOR sd; SECURITY_ATTRIBUTES sa, *p = NULL; HANDLE m, t; char b[32]; DWORD id; int i;
    if (InitializeSecurityDescriptor(&sd, SECURITY_DESCRIPTOR_REVISION) && SetSecurityDescriptorDacl(&sd, TRUE, NULL, FALSE)) { sa.nLength = sizeof sa; sa.lpSecurityDescriptor = &sd; sa.bInheritHandle = FALSE; p = &sa; }
    g_pid = GetCurrentProcessId();
    g_mx = CreateMutexA(p, FALSE, "REXLO_M1");
    m = CreateFileMappingA(INVALID_HANDLE_VALUE, p, PAGE_READWRITE, 0, sizeof(MEM), "REXLO_S1");
    g_m = m ? (MEM *)MapViewOfFile(m, FILE_MAP_WRITE, 0, 0, 0) : NULL;
    wsprintfA(b, "REXLO_W%08lX", g_pid); g_w = CreateEventA(p, FALSE, FALSE, b);
    wsprintfA(b, "REXLO_P%08lX", g_pid); g_life = CreateMutexA(p, FALSE, b);
    if (!g_mx || !g_m || !g_w || !g_life) { rexsh_trace("sockets inside the computer: no shared memory", NULL, GetLastError(), 0); return 0; }
    lk();
    if (g_m->magic != MAGIC) {
        for (i = 0; i < NCH; i++) g_m->c[i].next = i + 1 < NCH ? i + 1 : -1;
        g_m->freech = 0; g_m->nfree = NCH; g_m->serial = GetTickCount(); g_m->eph = (WORD)(49152 + GetTickCount() % 8000); g_m->magic = MAGIC;
    }
    reap(1);
    ulk();
    g_tls = TlsAlloc();
    if ((t = CreateThread(NULL, 0, watch, NULL, 0, &id)) != NULL) CloseHandle(t);
    return t != NULL;
}
/* Called by shimapi183.c with the WSOCK32 of a system without WS2_32, at the first call of any kind: 1 = the calls here are to be used */
int rexsh_lo_on(HMODULE m)
{
    typedef int (WINAPI *PU)(WORD, void *); typedef int (WINAPI *PV)(void); typedef SOCK (WINAPI *PS)(int, int, int); typedef int (WINAPI *PC)(SOCK);
    PU up; PV down, err; PS so; PC cl; BYTE d[512]; SOCK s; int e;
    if (g_on >= 0) return g_on;
    if (!m) return 0;
    up = (PU)GetProcAddress(m, "WSAStartup"); down = (PV)GetProcAddress(m, "WSACleanup"); err = (PV)GetProcAddress(m, "WSAGetLastError");
    so = (PS)GetProcAddress(m, "socket"); cl = (PC)GetProcAddress(m, "closesocket");
    if (!up || !down || !err || !so || !cl) return g_on = 0;
    if (up(0x0101, d)) return g_on = 0;
    s = so(2, 1, 0); e = s == NOSOCK ? err() : 0;
    if (s != NOSOCK) cl(s);
    down();
    if (s != NOSOCK || e == 10024 || e == 10055 || e == 8 || e == 5) return g_on = 0;     /* TCP/IP is there (or there is no room, no right) */
    g_geterr = err; g_seterr = (void (WINAPI *)(int))GetProcAddress(m, "WSASetLastError");
    g_on = start();
    rexsh_trace("no TCP/IP: sockets inside this computer by RetroExtender", NULL, (DWORD)e, (DWORD)g_on);
    return g_on;
}
/* a function of Winsock 1.1 by its name, NULL: the system's */
FARPROC rexsh_lo_proc(const char *n)
{
    static const struct { const char *n; FARPROC f; } T[] = {
        { "accept", (FARPROC)l_accept }, { "bind", (FARPROC)l_bind }, { "closesocket", (FARPROC)l_close }, { "connect", (FARPROC)l_connect }, { "getpeername", (FARPROC)l_peer },
        { "getsockname", (FARPROC)l_name }, { "getsockopt", (FARPROC)l_getopt }, { "ioctlsocket", (FARPROC)l_ioctl }, { "listen", (FARPROC)l_listen }, { "recv", (FARPROC)l_recv },
        { "recvfrom", (FARPROC)l_recvfrom }, { "select", (FARPROC)l_select }, { "send", (FARPROC)l_send }, { "sendto", (FARPROC)l_sendto }, { "setsockopt", (FARPROC)l_setopt },
        { "shutdown", (FARPROC)l_shutdown }, { "socket", (FARPROC)l_socket }, { "WSAAsyncSelect", (FARPROC)l_async },
        { "gethostbyname", (FARPROC)l_byname }, { "gethostbyaddr", (FARPROC)l_byaddr }, { "gethostname", (FARPROC)l_hostname }, { "getservbyname", (FARPROC)l_svname },
        { "getservbyport", (FARPROC)l_svport }, { "getprotobyname", (FARPROC)l_prname }, { "getprotobynumber", (FARPROC)l_prnum } };
    int i;
    if (g_on != 1) return NULL;
    for (i = 0; i < (int)(sizeof T / sizeof T[0]); i++) if (!rexl_ncmp(n, T[i].n)) return T[i].f;
    return NULL;
}
void rexsh_lo_exit(void)            /* the process ends: its sockets now, not when the others notice */
{
    int i, j;
    if (g_on != 1 || WaitForSingleObject(g_mx, 200) == WAIT_TIMEOUT) return;
    g_nwait = 0;
    for (i = 0; i < 64; i++) g_t[i] = NULL;
    for (i = 0; i < NSL; i++) if (g_m->s[i].st != S_FREE && g_m->s[i].lsn < 0) for (j = 0; j < NOWN; j++) if (g_m->s[i].own[j].pid == g_pid) { leave(i, g_pid); break; }
    ulk();
}

/* ---- the names for programs of WS2_32 (rexh_sock11 in rexhost.h) ------------ */
int rexsh_sock_init(void);          /* shimapi183.c */
static FARPROC sys(const char *n)
{
    FARPROC f; HMODULE m;
    rexsh_sock_init();
    if ((f = rexsh_lo_proc(n)) != NULL) return f;
    m = GetModuleHandleA("WS2_32.DLL"); if (!m) m = GetModuleHandleA("WSOCK32.DLL");
    f = m ? GetProcAddress(m, n) : NULL;
    if (!f) SetLastError(10091);                                    /* WSASYSNOTREADY */
    return f;
}
REXAPI HOSTENT_ *WINAPI rex_gethostbyname(const char *n) { typedef HOSTENT_ *(WINAPI *P)(const char *); P f = (P)sys("gethostbyname"); return f ? f(n) : NULL; }
REXAPI HOSTENT_ *WINAPI rex_gethostbyaddr(const char *a, int n, int t) { typedef HOSTENT_ *(WINAPI *P)(const char *, int, int); P f = (P)sys("gethostbyaddr"); return f ? f(a, n, t) : NULL; }
REXAPI int WINAPI rex_gethostname(char *b, int n) { typedef int (WINAPI *P)(char *, int); P f = (P)sys("gethostname"); return f ? f(b, n) : -1; }
REXAPI SERVENT_ *WINAPI rex_getservbyname(const char *n, const char *p) { typedef SERVENT_ *(WINAPI *P)(const char *, const char *); P f = (P)sys("getservbyname"); return f ? f(n, p) : NULL; }
REXAPI SERVENT_ *WINAPI rex_getservbyport(int n, const char *p) { typedef SERVENT_ *(WINAPI *P)(int, const char *); P f = (P)sys("getservbyport"); return f ? f(n, p) : NULL; }
REXAPI PROTOENT_ *WINAPI rex_getprotobyname(const char *n) { typedef PROTOENT_ *(WINAPI *P)(const char *); P f = (P)sys("getprotobyname"); return f ? f(n) : NULL; }
REXAPI PROTOENT_ *WINAPI rex_getprotobynumber(int n) { typedef PROTOENT_ *(WINAPI *P)(int); P f = (P)sys("getprotobynumber"); return f ? f(n) : NULL; }
