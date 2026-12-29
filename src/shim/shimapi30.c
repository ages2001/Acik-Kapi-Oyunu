/*
 * shimapi30.c - RetroExtender shim: local named pipes on Windows 9x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows 95 / 98 / ME can open a named pipe that a Windows NT machine
 * offers, but cannot offer one: CreateNamedPipe fails with
 * ERROR_CALL_NOT_IMPLEMENTED and "\\.\pipe\name" cannot be opened.  Programs
 * made of several processes talk through local named pipes - every child
 * process of Firefox or a Chromium browser is wired to its parent that way,
 * with overlapped I/O on a completion port - so on these systems REXSHIM
 * provides the pipes itself.  On Windows NT nothing here is used; every
 * function passes straight on.
 *
 * What a pipe is made of (kernel objects Windows 9x has, all named, so every
 * process finds them):
 *
 *   one section of 64 KB per END of the pipe ("RexP9E.<key>"): a header and
 *       the ring buffer with the data on its way TO that end.  The handle
 *       the program gets from CreateNamedPipe / CreateFile is the handle of
 *       its end's section.  That makes DuplicateHandle, handle inheritance
 *       and SetHandleInformation work as they are - the system does them -
 *       and it gives the pipe the life time of a real one: an end exists as
 *       long as any process holds a handle to it, also a process that only
 *       inherited the handle and has not touched it yet, and it is gone the
 *       moment the last one is closed or its process dies.  Nothing else
 *       keeps a section open (it is mapped for the length of one call), so
 *       "can the other end's section still be opened by name?" is the test
 *       for a broken pipe.
 *   one mutex per pipe instance ("RexP9M.<server key>"): held for every
 *       change to either end.
 *   two events per end: "RexP9R.<key>" - there is something to read at that
 *       end, or its state changed; "RexP9W.<key>" - there is room again for
 *       data sent to that end.  Both manual-reset and set / reset under the
 *       mutex, so they always say what the ring says.
 *
 *   server key "S<hash of the pipe name>.<instance>": a client finds the
 *       listening instances of a name by trying the instance numbers; the
 *       full name is in the header and compared.
 *   client key "C<process id><tick><counter>".
 *
 * A message-type pipe stores each write as records (length, "message goes
 * on" bit, data); a byte-type pipe stores plain bytes.
 *
 * Overlapped I/O: an operation that cannot finish at once is put on a list;
 * one thread per process (started with the first such operation) waits for
 * the events of the listed operations and completes them - Internal /
 * InternalHigh of the OVERLAPPED, its event, and a packet to the completion
 * port the handle is associated with (the user-mode ports of shimapi11.c),
 * as a real pipe does it, also for an operation that finished at once.
 * A process that died is noticed within a quarter of a second (the waits
 * time out and look), a closed handle at once (the last CloseHandle of an
 * end sets the other end's events).
 *
 *   kernel32  CreateNamedPipeA  CreateFileA (a "\\.\pipe\" name; shimapi26.c)
 *             ReadFile WriteFile ConnectNamedPipe CloseHandle (shimapi26.c)
 *             DisconnectNamedPipe PeekNamedPipe WaitNamedPipeA
 *             SetNamedPipeHandleState GetNamedPipeHandleStateA
 *             GetNamedPipeInfo TransactNamedPipe CallNamedPipeA
 *             FlushFileBuffers GetFileType GetOverlappedResult
 *             CancelIo (shimapi11.c) CancelIoEx (shimapi9.c)
 *             GetNamedPipeClientProcessId GetNamedPipeServerProcessId
 *   The wide forms come from REXUNI, which converts the name and calls these.
 *
 * Not provided: pipes across machines from a 9x server (the redirector knows
 * nothing of them), impersonation and security descriptors (Windows 9x has
 * no security), ReadFileEx / WriteFileEx completion routines on a pipe.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "shimovl.h"
#include "rexlegacy.h"
#include "rexpid.h"

#define REXAPI

#define P9_MAGIC  0x39505852UL          /* "RXP9" */
#define P9_SIZE   0x10000UL             /* one end's section */
#define P9_HDR    512
#define P9_KEY    32
#define P9_NAME   260
#define P9_INST   64                    /* instances of one name that can exist at a time */
#define P9_LISTEN 0
#define P9_CONN   1
#define P9_GONE   2                     /* the client closed; DisconnectNamedPipe makes the instance free again */
#define K_READ    0
#define K_WRITE   1
#define K_CONN    2

#define ST_PENDING   0x00000103UL
#define ST_OVERFLOW  0x80000005UL
#define ST_CANCELLED 0xC0000120UL

typedef struct {
    DWORD magic, size;
    DWORD end;                          /* 0 = server end, 1 = client end */
    DWORD type;                         /* 1 = a message-type pipe */
    DWORD rmode;                        /* 1 = this end reads message by message */
    DWORD nowait;                       /* PIPE_NOWAIT on this end */
    DWORD ovl;                          /* this end was opened with FILE_FLAG_OVERLAPPED */
    DWORD access;                       /* bit 0: may read, bit 1: may write */
    DWORD state;                        /* server end: P9_LISTEN / P9_CONN / P9_GONE */
    DWORD peer_closed;                  /* client end: 1 = the server end is closed, 2 = it disconnected us */
    DWORD pid_srv, pid_cli;             /* as programs see process ids */
    DWORD maxinst, timeout, outbuf, inbuf;
    DWORD cap, head, used, data;        /* the ring: used bytes from head; data = payload bytes among them */
    DWORD cur_open, cur_left, cur_more; /* message type: the record being read */
    char  self[P9_KEY], peer[P9_KEY];
    char  name[P9_NAME];                /* server end: the name behind "\\.\pipe\", lower case */
} P9;
typedef struct { DWORD head, used, data, cur_open, cur_left, cur_more; } P9_RS;

static int is9x30(void) { return (GetVersion() & 0x80000000UL) != 0; }
static BYTE *ring30(P9 *p) { return (BYTE *)p + P9_HDR; }
static void nm30(char *out, char kind, const char *key) { wsprintfA(out, "RexP9%c.%s", kind, key); }
static const char *skey30(const P9 *p) { return p->end ? p->peer : p->self; }

int rexsh_port_find(HANDLE h, void **port, ULONG_PTR *key);                       /* shimapi11.c */
void rexsh_port_queue(void *port, DWORD bytes, ULONG_PTR key, LPOVERLAPPED ov, DWORD err);

static DWORD status30(DWORD e)
{
    switch (e) {
    case 0:                        return 0;
    case ERROR_MORE_DATA:          return ST_OVERFLOW;
    case ERROR_BROKEN_PIPE:        return 0xC000014BUL;
    case ERROR_NO_DATA:            return 0xC00000B1UL;
    case ERROR_PIPE_NOT_CONNECTED: return 0xC00000B0UL;
    case ERROR_PIPE_LISTENING:     return 0xC00000B3UL;
    case ERROR_OPERATION_ABORTED:  return ST_CANCELLED;
    case ERROR_INVALID_HANDLE:     return 0xC0000008UL;
    case ERROR_ACCESS_DENIED:      return 0xC0000022UL;
    }
    return 0xC0000001UL;
}

static DWORD error30(DWORD st)                   /* and back, for GetOverlappedResult */
{
    switch (st) {
    case 0:            return 0;
    case ST_OVERFLOW:  return ERROR_MORE_DATA;
    case 0xC000014BUL: return ERROR_BROKEN_PIPE;
    case 0xC00000B1UL: return ERROR_NO_DATA;
    case 0xC00000B0UL: return ERROR_PIPE_NOT_CONNECTED;
    case 0xC00000B3UL: return ERROR_PIPE_LISTENING;
    case ST_CANCELLED: return ERROR_OPERATION_ABORTED;
    case 0xC0000008UL: return ERROR_INVALID_HANDLE;
    case 0xC0000022UL: return ERROR_ACCESS_DENIED;
    case 0xC000009AUL: return ERROR_NOT_ENOUGH_MEMORY;
    }
    return ERROR_GEN_FAILURE;
}

/* ---- the handles of this process known to be pipe ends (a hint only: every
 *      call maps the section and looks at it again) ------------------------ */
#define P9_TAB 256
static HANDLE volatile g_tab[P9_TAB];
#define P9_FREE ((HANDLE)(ULONG_PTR)1)
static unsigned slot30(HANDLE h) { ULONG_PTR v = (ULONG_PTR)h; return (unsigned)((v >> 2) ^ (v >> 9) ^ v) & (P9_TAB - 1); }
int rexsh_p9_known(HANDLE h)
{
    unsigned i = slot30(h), k;
    for (k = 0; k < 16; k++) {
        HANDLE v = g_tab[(i + k) & (P9_TAB - 1)];
        if (v == h) return 1;
        if (!v) return 0;
    }
    return 0;
}
static void note30(HANDLE h)
{
    unsigned i = slot30(h), k;
    if (rexsh_p9_known(h)) return;
    for (k = 0; k < 16; k++) {
        HANDLE volatile *s = &g_tab[(i + k) & (P9_TAB - 1)];
        if (!*s || *s == P9_FREE) { *s = h; return; }
    }
}
static void forget30(HANDLE h)
{
    unsigned i = slot30(h), k;
    for (k = 0; k < 16; k++) {
        HANDLE volatile *s = &g_tab[(i + k) & (P9_TAB - 1)];
        if (*s == h) { *s = P9_FREE; return; }
        if (!*s) return;
    }
}

/* ---- sections, lock, events ---------------------------------------------- */
static P9 *view_h30(HANDLE h)                    /* the end behind a handle of the program, NULL if it is none */
{
    P9 *p;
    if (!h || h == INVALID_HANDLE_VALUE) return NULL;
    p = (P9 *)MapViewOfFile(h, FILE_MAP_WRITE, 0, 0, P9_SIZE);
    if (!p) return NULL;
    if (p->magic != P9_MAGIC || p->size != P9_SIZE || p->cap != P9_SIZE - P9_HDR) { UnmapViewOfFile(p); return NULL; }
    return p;
}
static P9 *view_k30(const char *key, HANDLE *ph) /* an end by its key, NULL when no handle to it is left anywhere */
{
    char n[64]; HANDLE h; P9 *p;
    *ph = NULL;
    if (!key[0]) return NULL;
    nm30(n, 'E', key);
    h = OpenFileMappingA(FILE_MAP_WRITE, FALSE, n);
    if (!h) return NULL;
    p = (P9 *)MapViewOfFile(h, FILE_MAP_WRITE, 0, 0, P9_SIZE);
    if (p && (p->magic != P9_MAGIC || p->size != P9_SIZE)) { UnmapViewOfFile(p); p = NULL; }
    if (!p) { CloseHandle(h); return NULL; }
    *ph = h;
    return p;
}
static void unview30(P9 *p, HANDLE h) { if (p) UnmapViewOfFile(p); if (h) CloseHandle(h); }
static int alive30(const char *key)
{
    char n[64]; HANDLE h;
    if (!key[0]) return 0;
    nm30(n, 'E', key);
    h = OpenFileMappingA(FILE_MAP_WRITE, FALSE, n);
    if (h) CloseHandle(h);
    return h != NULL;
}
static HANDLE lock30(const char *sk)
{
    char n[64]; HANDLE m;
    nm30(n, 'M', sk);
    m = CreateMutexA(NULL, FALSE, n);
    if (m) WaitForSingleObject(m, INFINITE);     /* an abandoned mutex is ours as well */
    return m;
}
static void unlock30(HANDLE m) { if (m) { ReleaseMutex(m); CloseHandle(m); } }
static HANDLE ev30(char kind, const char *key)   /* the event to wait on */
{
    char n[64];
    nm30(n, kind, key);
    return CreateEventA(NULL, TRUE, FALSE, n);
}
static void sig30(char kind, const char *key)    /* wake whoever waits on it (if nobody does, it does not exist) */
{
    char n[64]; HANDLE e;
    if (!key[0]) return;
    nm30(n, kind, key);
    e = OpenEventA(EVENT_MODIFY_STATE, FALSE, n);
    if (e) { SetEvent(e); CloseHandle(e); }
}

/* ---- the ring ------------------------------------------------------------- */
static void ring_in30(P9 *p, const void *src, DWORD n)
{
    const BYTE *s = (const BYTE *)src; DWORD at = (p->head + p->used) % p->cap, k = p->cap - at;
    if (k > n) k = n;
    memcpy(ring30(p) + at, s, k);
    if (n > k) memcpy(ring30(p), s + k, n - k);
    p->used += n;
}
static void ring_out30(P9 *p, P9_RS *s, void *dst, DWORD n)
{
    BYTE *d = (BYTE *)dst; DWORD k = p->cap - s->head;
    if (k > n) k = n;
    if (d) { memcpy(d, ring30(p) + s->head, k); if (n > k) memcpy(d + k, ring30(p), n - k); }
    s->head = (s->head + n) % p->cap;
    s->used -= n;
}
/* take data out of an end's ring (peek: only look).  0 = there is nothing;
 * 1 = *got bytes delivered, *more set when a message read stopped inside a
 * message, *left = bytes of the current record still in the ring */
static int ring_get30(P9 *p, BYTE *buf, DWORD n, int msgmode, int peek, DWORD *got, DWORD *more, DWORD *left)
{
    P9_RS s; DWORD g = 0, k; int any = 0;
    s.head = p->head; s.used = p->used; s.data = p->data;
    s.cur_open = p->cur_open; s.cur_left = p->cur_left; s.cur_more = p->cur_more;
    *got = 0; *more = 0; *left = 0;
    if (!p->type) {
        if (!s.used) return 0;
        g = n < s.used ? n : s.used;
        ring_out30(p, &s, buf, g);
        s.data -= g;
    } else {
        int goes_on = 0;                          /* the last record taken says "the message goes on" */
        for (;;) {
            if (!s.cur_open) {
                DWORD hd;
                if (s.used < 4) { if (!any) return 0; if (msgmode && goes_on) *more = 1; break; }
                ring_out30(p, &s, &hd, 4);
                s.cur_left = hd & 0x7FFFFFFFUL; s.cur_more = hd >> 31; s.cur_open = 1;
            }
            any = 1;
            k = n - g < s.cur_left ? n - g : s.cur_left;
            ring_out30(p, &s, buf ? buf + g : NULL, k);
            g += k; s.cur_left -= k; s.data -= k;
            if (s.cur_left) { if (msgmode) *more = 1; break; }      /* the caller's buffer is full */
            s.cur_open = 0;
            goes_on = (int)s.cur_more;
            if (msgmode && !goes_on) break;                          /* one message */
            if (g == n) { if (msgmode) *more = 1; break; }
        }
    }
    *got = g; *left = s.cur_open ? s.cur_left : 0;
    if (!peek) {
        p->head = s.head; p->used = s.used; p->data = s.data;
        p->cur_open = s.cur_open; p->cur_left = s.cur_left; p->cur_more = s.cur_more;
    }
    return 1;
}

/* ---- the state of the connection, pipe lock held --------------------------
 * 0 = connected; otherwise the error a read (forwrite 0) or a write gets */
static DWORD gone30(P9 *me, int forwrite)
{
    HANDLE hs; P9 *s; DWORD e = 0;
    if (me->end == 0) {
        if (me->state == P9_LISTEN) return ERROR_PIPE_LISTENING;
        if (me->state == P9_CONN && !alive30(me->peer)) me->state = P9_GONE;
        if (me->state == P9_GONE) return forwrite ? ERROR_NO_DATA : ERROR_BROKEN_PIPE;
        return 0;
    }
    if (!me->peer_closed) {
        s = view_k30(me->peer, &hs);
        if (!s) me->peer_closed = 1;
        else {
            if (s->state != P9_CONN || lstrcmpA(s->peer, me->self)) me->peer_closed = 2;
            unview30(s, hs);
        }
    }
    if (me->peer_closed == 2) e = ERROR_PIPE_NOT_CONNECTED;
    else if (me->peer_closed) e = forwrite ? ERROR_NO_DATA : ERROR_BROKEN_PIPE;
    return e;
}

/* One attempt, pipe lock held.  1 = finished (*err 0, or ERROR_MORE_DATA with
 * data), 0 = has to wait (the event was reset), -1 = failed with *err */
static int try_read30(P9 *me, BYTE *buf, DWORD n, DWORD *got, DWORD *err, HANDLE ev)
{
    DWORD more = 0, left = 0;
    *err = 0; *got = 0;
    if (ring_get30(me, buf, n, me->rmode != 0, 0, got, &more, &left)) {
        if (!me->used && ev) ResetEvent(ev);
        sig30('W', me->self);
        if (more) *err = ERROR_MORE_DATA;
        return 1;
    }
    *err = gone30(me, 0);
    if (*err) return -1;
    if (ev) ResetEvent(ev);
    return 0;
}
static int try_write30(P9 *me, const BYTE *buf, DWORD n, DWORD *done, DWORD *err, HANDLE ev)
{
    HANDLE hp; P9 *p; DWORD k, room; int fin = 0, put = 0;
    *err = gone30(me, 1);
    if (*err) return -1;
    p = view_k30(me->peer, &hp);
    if (!p) { *err = ERROR_NO_DATA; return -1; }
    if (!p->type) {
        room = p->cap - p->used;
        k = n - *done < room ? n - *done : room;
        if (k) { ring_in30(p, buf + *done, k); p->data += k; *done += k; put = 1; }
        fin = *done >= n;
    } else {
        for (;;) {
            DWORD hd;
            room = p->cap - p->used;
            if (room < 4 || (room < 5 && *done < n)) break;
            k = n - *done < room - 4 ? n - *done : room - 4;
            hd = k | ((*done + k < n) ? 0x80000000UL : 0);
            ring_in30(p, &hd, 4);
            if (k) ring_in30(p, buf + *done, k);
            p->data += k; *done += k; put = 1;
            if (*done >= n) { fin = 1; break; }
        }
    }
    if (put) sig30('R', me->peer);
    if (!fin && ev) ResetEvent(ev);
    unview30(p, hp);
    return fin;
}
static int try_conn30(P9 *me, int waited, DWORD *err, HANDLE ev)
{
    *err = 0;
    if (me->end) { *err = ERROR_INVALID_FUNCTION; return -1; }
    if (me->state == P9_CONN) {
        if (waited) return 1;                      /* the client came while we waited */
        *err = ERROR_PIPE_CONNECTED; return -1;
    }
    if (me->state == P9_GONE) { *err = ERROR_NO_DATA; return -1; }
    if (ev && !me->used) ResetEvent(ev);
    return 0;
}

/* a blocking operation on handle h.  TRUE / FALSE with *err, *done bytes */
static BOOL sync30(HANDLE h, int kind, BYTE *buf, DWORD n, DWORD *done, DWORD *err)
{
    HANDLE ev = NULL; int r = 0, waited = 0, nowait = 0;
    *done = 0; *err = 0;
    for (;;) {
        P9 *me = view_h30(h); HANDLE lk;
        if (!me) { *err = ERROR_INVALID_HANDLE; r = -1; break; }
        if (!ev) ev = (kind == K_WRITE) ? ev30('W', me->peer) : ev30('R', me->self);
        lk = lock30(skey30(me));
        if (kind == K_READ) r = try_read30(me, buf, n, done, err, ev);
        else if (kind == K_WRITE) r = try_write30(me, buf, n, done, err, ev);
        else r = try_conn30(me, waited, err, ev);
        nowait = (int)me->nowait;
        unlock30(lk);
        UnmapViewOfFile(me);
        if (r || nowait) break;
        WaitForSingleObject(ev, 250);              /* the time-out: the other side may have died */
        waited = 1;
    }
    if (ev) CloseHandle(ev);
    if (!r) {                                      /* PIPE_NOWAIT and nothing could be done */
        if (kind == K_WRITE) return TRUE;
        *err = (kind == K_READ) ? ERROR_NO_DATA : ERROR_PIPE_LISTENING;
        return FALSE;
    }
    return r > 0 && !*err;
}

/* ---- pending overlapped operations ---------------------------------------- */
/* io: an operation of the native functions (NtFsControlFile): the result goes there, ov is ours */
typedef struct { LONG Status; ULONG_PTR Information; } IOSB30;
typedef struct p9_op {
    struct p9_op *next;
    int kind, cancel;
    HANDLE h; DWORD tid;
    BYTE *buf; DWORD n, done;
    LPOVERLAPPED ov; HANDLE appev; IOSB30 *io;
    void *port; ULONG_PTR key; int has_port;
    HANDLE ev;
    char self[P9_KEY];
} P9_OP;
static P9_OP *g_ops;
static CRITICAL_SECTION g_ocs; static LONG g_ocsi;
static HANDLE g_wake, g_pump;
static void olock30(void) { rexl_cs_once(&g_ocsi, &g_ocs); EnterCriticalSection(&g_ocs); }
#define ounlock30() LeaveCriticalSection(&g_ocs)

static void complete30(LPOVERLAPPED ov, IOSB30 *io, HANDLE appev, int has_port, void *port, ULONG_PTR key, DWORD err, DWORD bytes)
{
    if (io) { io->Information = bytes; io->Status = (LONG)status30(err); }
    ov->InternalHigh = bytes;
    ov->Internal = status30(err);
    if (appev) SetEvent(appev);
    if (has_port) rexsh_port_queue(port, bytes, key, ov, err);
    if (io) HeapFree(GetProcessHeap(), 0, ov);
}
static void finish30(P9_OP *o, DWORD err)        /* list lock held: off the list, reported, freed */
{
    P9_OP **pp;
    for (pp = &g_ops; *pp && *pp != o; pp = &(*pp)->next) ;
    if (*pp) *pp = o->next;
    complete30(o->ov, o->io, o->appev, o->has_port, o->port, o->key, err, o->done);
    if (o->ev) CloseHandle(o->ev);
    HeapFree(GetProcessHeap(), 0, o);
}
static int first30(const P9_OP *o)               /* operations of one kind on one end finish in the order they came */
{
    const P9_OP *q;
    for (q = g_ops; q && q != o; q = q->next)
        if (q->kind == o->kind && !lstrcmpA(q->self, o->self)) return 0;
    return 1;
}
static void step30(P9_OP *o)                     /* list lock held */
{
    P9 *me; HANDLE lk; DWORD err = 0; int r;
    if (o->cancel) { finish30(o, ERROR_OPERATION_ABORTED); return; }
    me = view_h30(o->h);
    if (!me || lstrcmpA(me->self, o->self)) {      /* the handle was closed under the operation */
        if (me) UnmapViewOfFile(me);
        finish30(o, ERROR_OPERATION_ABORTED);
        return;
    }
    lk = lock30(skey30(me));
    if (o->kind == K_READ) r = try_read30(me, o->buf, o->n, &o->done, &err, o->ev);
    else if (o->kind == K_WRITE) r = try_write30(me, o->buf, o->n, &o->done, &err, o->ev);
    else r = try_conn30(me, 1, &err, o->ev);
    unlock30(lk);
    UnmapViewOfFile(me);
    if (r) finish30(o, err);
}
static DWORD WINAPI pump30(LPVOID arg)
{
    (void)arg;
    for (;;) {
        HANDLE hs[MAXIMUM_WAIT_OBJECTS]; P9_OP *os[MAXIMUM_WAIT_OBJECTS], *o, *nx; DWORD n = 1, r; int more = 0;
        olock30();
        hs[0] = g_wake; os[0] = NULL;
        for (o = g_ops; o; o = o->next) {
            if (o->cancel || !first30(o)) continue;
            if (n == MAXIMUM_WAIT_OBJECTS) { more = 1; break; }
            hs[n] = o->ev; os[n] = o; n++;
        }
        ounlock30();
        r = WaitForMultipleObjects(n, hs, FALSE, more ? 30 : 250);
        olock30();
        if (r > WAIT_OBJECT_0 && r < WAIT_OBJECT_0 + n) {
            for (o = g_ops; o && o != os[r - WAIT_OBJECT_0]; o = o->next) ;
            if (o) step30(o);
        } else {                                   /* woken, or time to look at everything */
            for (o = g_ops; o; o = nx) {
                nx = o->next;
                if (o->cancel || first30(o)) step30(o);
            }
        }
        ounlock30();
        if (r == WAIT_FAILED) Sleep(20);
    }
}
static int pump_start30(void)                    /* list lock held */
{
    DWORD tid;
    if (g_pump) return 1;
    if (!g_wake) g_wake = CreateEventA(NULL, FALSE, FALSE, NULL);
    if (!g_wake) return 0;
    g_pump = CreateThread(NULL, 0, pump30, NULL, 0, &tid);
    return g_pump != NULL;
}
/* CancelIo (thread = this one) / CancelIoEx (ov given or NULL, any thread) /
 * CloseHandle (all of the handle): the operations are marked, the pump
 * reports them as aborted.  Returns how many. */
int rexsh_p9_cancel(HANDLE h, LPOVERLAPPED ov, int anythread)
{
    P9_OP *o; int n = 0; DWORD tid = GetCurrentThreadId();
    if (!g_ops) return 0;
    olock30();
    for (o = g_ops; o; o = o->next)
        if (o->h == h && !o->cancel && (anythread || o->tid == tid) && (!ov || o->ov == ov)) { o->cancel = 1; n++; }
    if (n && g_wake) SetEvent(g_wake);
    ounlock30();
    return n;
}

static BOOL async30(HANDLE h, const char *self, int kind, BYTE *buf, DWORD n, LPDWORD xfer, LPOVERLAPPED ov, IOSB30 *io)
{
    void *port = NULL; ULONG_PTR key = 0; HANDLE appev = io ? ov->hEvent : rexovl_event(h, ov->hEvent), ev = NULL, lk; P9 *me;
    int has_port, r = 0, queued = 0, nowait = 0; DWORD done = 0, err = 0; P9_OP *o, **pp;
    has_port = !io && rexsh_port_find(h, &port, &key) && appev == ov->hEvent;
    ov->Internal = ST_PENDING; ov->InternalHigh = 0;
    if (appev) ResetEvent(appev);
    olock30();
    for (o = g_ops; o; o = o->next) if (o->kind == kind && !lstrcmpA(o->self, self)) { queued = 1; break; }
    me = view_h30(h);
    if (!me) { ounlock30(); ov->Internal = status30(ERROR_INVALID_HANDLE); SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    ev = (kind == K_WRITE) ? ev30('W', me->peer) : ev30('R', me->self);
    nowait = (int)me->nowait;
    if (!queued) {
        lk = lock30(skey30(me));
        if (kind == K_READ) r = try_read30(me, buf, n, &done, &err, ev);
        else if (kind == K_WRITE) r = try_write30(me, buf, n, &done, &err, ev);
        else r = try_conn30(me, 0, &err, ev);
        unlock30(lk);
    }
    UnmapViewOfFile(me);
    if (r > 0) {                                   /* done at once: reported like a completed operation */
        if (ev) CloseHandle(ev);
        complete30(ov, io, appev, has_port, port, key, err, done);
        ounlock30();
        if (xfer) *xfer = done;
        if (err) { SetLastError(err); return FALSE; }
        return TRUE;
    }
    if (r < 0 || (nowait && !queued)) {            /* failed outright: no packet, as on a real port */
        if (ev) CloseHandle(ev);
        ounlock30();
        if (!r) { if (kind == K_WRITE) { ov->Internal = 0; if (xfer) *xfer = done; return TRUE; }
                  err = (kind == K_READ) ? ERROR_NO_DATA : ERROR_PIPE_LISTENING; }
        ov->Internal = status30(err);
        if (xfer) *xfer = 0;
        SetLastError(err);
        return FALSE;
    }
    o = (P9_OP *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *o);
    if (!o || !ev || !pump_start30()) {
        if (o) HeapFree(GetProcessHeap(), 0, o);
        if (ev) CloseHandle(ev);
        ounlock30();
        ov->Internal = 0xC000009AUL;
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }
    o->kind = kind; o->h = h; o->tid = GetCurrentThreadId(); o->buf = buf; o->n = n; o->done = done;
    o->ov = ov; o->io = io; o->appev = appev; o->port = port; o->key = key; o->has_port = has_port; o->ev = ev;
    lstrcpyA(o->self, self);
    for (pp = &g_ops; *pp; pp = &(*pp)->next) ;
    *pp = o;
    SetEvent(g_wake);
    ounlock30();
    if (xfer) *xfer = 0;
    SetLastError(ERROR_IO_PENDING);
    return FALSE;
}

/* ---- for the I/O wrappers of the other batches ---------------------------- */
/* is h a pipe end of ours? */
int rexsh_p9_is(HANDLE h)
{
    P9 *p;
    if (!is9x30()) return 0;
    p = view_h30(h);
    if (!p) { if (rexsh_p9_known(h)) forget30(h); return 0; }
    UnmapViewOfFile(p);
    note30(h);
    return 1;
}
/* ReadFile / WriteFile / ConnectNamedPipe: 0 = not a pipe of ours (the caller
 * goes on with the system's function), 1 = *ret and the last error are the
 * result */
static int io30(HANDLE h, int kind, LPVOID buf, DWORD n, LPDWORD xfer, LPOVERLAPPED ov, BOOL *ret)
{
    P9 *me = view_h30(h); char self[P9_KEY]; DWORD ovl, acc, done = 0, err = 0; BOOL ok;
    if (!me) { if (rexsh_p9_known(h)) forget30(h); return 0; }
    note30(h);
    lstrcpyA(self, me->self); ovl = me->ovl; acc = me->access;
    UnmapViewOfFile(me);
    if ((kind == K_READ && !(acc & 1)) || (kind == K_WRITE && !(acc & 2))) {
        SetLastError(ERROR_ACCESS_DENIED); *ret = FALSE; return 1;
    }
    if (ov && ovl) { *ret = async30(h, self, kind, (BYTE *)buf, n, xfer, ov, NULL); return 1; }
    ok = sync30(h, kind, (BYTE *)buf, n, &done, &err);
    if (xfer) *xfer = done;
    if (ov) {
        ov->Internal = status30(err); ov->InternalHigh = done;
        if (ov->hEvent) SetEvent(rexovl_event(h, ov->hEvent));
    }
    SetLastError(err);
    *ret = ok;
    return 1;
}
int rexsh_p9_rw(HANDLE h, LPVOID buf, DWORD n, LPDWORD xfer, LPOVERLAPPED ov, int write, BOOL *ret)
{ return io30(h, write ? K_WRITE : K_READ, buf, n, xfer, ov, ret); }
int rexsh_p9_connect(HANDLE h, LPOVERLAPPED ov, BOOL *ret)
{
    DWORD dummy = 0;
    if (!is9x30()) return 0;
    return io30(h, K_CONN, NULL, 0, &dummy, ov, ret);
}
/* NtFsControlFile(FSCTL_PIPE_LISTEN) with an event: the thread does not wait for the client (it did, and the RPC server's thread
 * never told that it was ready: Firefox stood still on Windows 95 as soon as it took part in dragging).  0 = not a pipe of ours */
int rexsh_p9_listen(HANDLE h, HANDLE ev, void *io, DWORD *err)
{
    P9 *me; char self[P9_KEY]; LPOVERLAPPED ov; DWORD dummy = 0;
    if (!is9x30() || (me = view_h30(h)) == NULL) return 0;
    lstrcpyA(self, me->self); UnmapViewOfFile(me); note30(h);
    ov = (LPOVERLAPPED)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *ov);
    if (!ov) { *err = ERROR_NOT_ENOUGH_MEMORY; return 1; }
    ov->hEvent = ev; ((IOSB30 *)io)->Status = (LONG)ST_PENDING; ((IOSB30 *)io)->Information = 0;
    if (async30(h, self, K_CONN, NULL, 0, &dummy, ov, (IOSB30 *)io)) *err = 0;       /* (ov is gone already) */
    else if ((*err = GetLastError()) != ERROR_IO_PENDING) HeapFree(GetProcessHeap(), 0, ov);
    return 1;
}
/* CloseHandle: 0 = not ours; 1 = closed, *ret is the result */
int rexsh_p9_close(HANDLE h, BOOL *ret)
{
    P9 *me; char self[P9_KEY], peer[P9_KEY], sk[P9_KEY]; DWORD end; HANDLE lk, hp; P9 *p;
    if (!rexsh_p9_known(h)) return 0;
    forget30(h);
    me = view_h30(h);
    if (!me) return 0;                             /* the value belongs to something else by now */
    lstrcpyA(self, me->self); lstrcpyA(peer, me->peer); lstrcpyA(sk, skey30(me)); end = me->end;
    UnmapViewOfFile(me);
    rexsh_p9_cancel(h, NULL, 1);
    *ret = (CloseHandle)(h);
    if (*ret && !alive30(self)) {                  /* that was the last handle of this end: tell the other one */
        lk = lock30(sk);
        p = view_k30(peer, &hp);
        if (p) {
            if (end) { if (!lstrcmpA(p->peer, self) && p->state == P9_CONN) p->state = P9_GONE; }
            else if (!lstrcmpA(p->peer, self) && !p->peer_closed) p->peer_closed = 1;
            unview30(p, hp);
        }
        sig30('R', peer);                          /* its readers find the pipe broken */
        sig30('W', self);                          /* its writers too */
        unlock30(lk);
    }
    return 1;
}

/* ---- names ----------------------------------------------------------------- */
/* "\\.\pipe\Name" -> "name"; 0 when it is not a local pipe name */
static int pname30(const char *full, char *low)
{
    static const char pre[] = "\\\\.\\pipe\\"; int i;
    if (!full) return 0;
    for (i = 0; pre[i]; i++) {
        char c = full[i];
        if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        if (c == '/') c = '\\';
        if (c != pre[i]) return 0;
    }
    full += i;
    if (!*full) return 0;
    for (i = 0; full[i] && i < P9_NAME - 1; i++) {
        char c = full[i];
        if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        low[i] = c;
    }
    low[i] = 0;
    return !full[i];
}
int rexsh_p9_name(const char *full) { char low[P9_NAME]; return is9x30() && pname30(full, low); }
static DWORD hash30(const char *s)
{
    DWORD h = 0x811C9DC5UL;
    for (; *s; s++) { h ^= (BYTE)*s; h *= 0x01000193UL; }
    return h;
}
static DWORD mypid30(void) { return rexpid_flip(GetCurrentProcessId()); }

HANDLE rexsh_pipe194_a(LPCSTR name, DWORD om, DWORD pm, DWORD maxi, DWORD ob, DWORD ib, DWORD tmo, LPSECURITY_ATTRIBUTES sa);
REXAPI HANDLE WINAPI rex_CreateNamedPipeA(LPCSTR name, DWORD om, DWORD pm, DWORD maxi, DWORD ob, DWORD ib, DWORD tmo,
                                          LPSECURITY_ATTRIBUTES sa)
{
    char low[P9_NAME], key[P9_KEY], n[64]; DWORD hash, count = 0, max0 = 0, type0 = 0, e = 0; int i, slot = -1;
    HANDLE gl, h = NULL, hh; P9 *p;
    if (!is9x30()) return rexsh_pipe194_a(name, om, pm, maxi, ob, ib, tmo, sa);       /* shimapi194.c */
    if (!pname30(name, low)) { SetLastError(ERROR_INVALID_NAME); return INVALID_HANDLE_VALUE; }
    if (!(om & 3) || !maxi || maxi > 255) { SetLastError(ERROR_INVALID_PARAMETER); return INVALID_HANDLE_VALUE; }
    if ((pm & PIPE_READMODE_MESSAGE) && !(pm & PIPE_TYPE_MESSAGE)) { SetLastError(ERROR_INVALID_PARAMETER); return INVALID_HANDLE_VALUE; }
    hash = hash30(low);
    gl = lock30("names");
    for (i = 0; i < P9_INST; i++) {
        wsprintfA(key, "S%08lX.%02d", hash, i);
        p = view_k30(key, &hh);
        if (!p) { if (slot < 0) slot = i; continue; }
        if (!lstrcmpA(p->name, low)) { if (!count++) { max0 = p->maxinst; type0 = p->type; } }
        unview30(p, hh);
    }
    if (count && (om & 0x00080000UL)) e = ERROR_ACCESS_DENIED;              /* FILE_FLAG_FIRST_PIPE_INSTANCE */
    else if (count && type0 != (DWORD)((pm & PIPE_TYPE_MESSAGE) != 0)) e = ERROR_ACCESS_DENIED;
    else if ((count && count >= max0) || slot < 0) e = ERROR_PIPE_BUSY;
    if (!e) {
        wsprintfA(key, "S%08lX.%02d", hash, slot);
        nm30(n, 'E', key);
        h = CreateFileMappingA(INVALID_HANDLE_VALUE, sa, PAGE_READWRITE, 0, P9_SIZE, n);
        if (h && GetLastError() == ERROR_ALREADY_EXISTS) { CloseHandle(h); h = NULL; e = ERROR_PIPE_BUSY; }
        else if (!h) e = GetLastError();
    }
    if (h) {
        p = (P9 *)MapViewOfFile(h, FILE_MAP_WRITE, 0, 0, P9_SIZE);
        if (!p) { e = GetLastError(); CloseHandle(h); h = NULL; }
        else {
            memset(p, 0, P9_HDR);
            p->size = P9_SIZE; p->end = 0; p->type = (pm & PIPE_TYPE_MESSAGE) != 0; p->rmode = (pm & PIPE_READMODE_MESSAGE) != 0;
            p->nowait = (pm & PIPE_NOWAIT) != 0; p->ovl = (om & FILE_FLAG_OVERLAPPED) != 0; p->access = om & 3;
            p->state = P9_LISTEN; p->pid_srv = mypid30(); p->maxinst = maxi; p->timeout = tmo ? tmo : 50;
            p->outbuf = ob; p->inbuf = ib; p->cap = P9_SIZE - P9_HDR;
            lstrcpyA(p->self, key); lstrcpyA(p->name, low);
            p->magic = P9_MAGIC;
            UnmapViewOfFile(p);
        }
    }
    unlock30(gl);
    if (!h) { SetLastError(e); return INVALID_HANDLE_VALUE; }
    note30(h);
    SetLastError(0);
    return h;
}

/* CreateFile on "\\.\pipe\name" (called by rex_CreateFileA, shimapi26.c) */
HANDLE rexsh_p9_open(LPCSTR name, DWORD acc, LPSECURITY_ATTRIBUTES sa, DWORD fl)
{
    static LONG ctr;
    char low[P9_NAME], key[P9_KEY], ck[P9_KEY], n[64]; DWORD hash, want; int i, any = 0, denied = 0;
    if (!pname30(name, low)) { SetLastError(ERROR_INVALID_NAME); return INVALID_HANDLE_VALUE; }
    hash = hash30(low);
    want = ((acc & (GENERIC_READ | 1)) ? 1 : 0) | ((acc & (GENERIC_WRITE | 2)) ? 2 : 0);
    if (acc & GENERIC_ALL) want = 3;
    for (i = 0; i < P9_INST; i++) {
        HANDLE hs, lk, h = NULL; P9 *s, *c;
        wsprintfA(key, "S%08lX.%02d", hash, i);
        s = view_k30(key, &hs);
        if (!s) continue;
        if (lstrcmpA(s->name, low)) { unview30(s, hs); continue; }
        any = 1;
        /* the client reads what the server may write, and the other way round */
        if (((want & 1) && !(s->access & 2)) || ((want & 2) && !(s->access & 1))) { denied = 1; unview30(s, hs); continue; }
        lk = lock30(key);
        if (s->state == P9_LISTEN) {
            int tries;
            for (tries = 0; tries < 64 && !h; tries++) {
                wsprintfA(ck, "C%08lX%08lX%04lX", GetCurrentProcessId(), GetTickCount(), (DWORD)(rexl_add(&ctr, 1) & 0xFFFF));
                nm30(n, 'E', ck);
                h = CreateFileMappingA(INVALID_HANDLE_VALUE, sa, PAGE_READWRITE, 0, P9_SIZE, n);
                if (h && GetLastError() == ERROR_ALREADY_EXISTS) { CloseHandle(h); h = NULL; }
                else if (!h) break;
            }
            c = h ? (P9 *)MapViewOfFile(h, FILE_MAP_WRITE, 0, 0, P9_SIZE) : NULL;
            if (h && !c) { CloseHandle(h); h = NULL; }
            if (c) {
                memset(c, 0, P9_HDR);
                c->size = P9_SIZE; c->end = 1; c->type = s->type; c->ovl = (fl & FILE_FLAG_OVERLAPPED) != 0; c->access = want;
                c->pid_srv = s->pid_srv; c->pid_cli = mypid30(); c->maxinst = s->maxinst; c->timeout = s->timeout;
                c->outbuf = s->inbuf; c->inbuf = s->outbuf; c->cap = P9_SIZE - P9_HDR;
                lstrcpyA(c->self, ck); lstrcpyA(c->peer, key);
                c->magic = P9_MAGIC;
                UnmapViewOfFile(c);
                s->head = s->used = s->data = 0; s->cur_open = s->cur_left = s->cur_more = 0;
                lstrcpyA(s->peer, ck); s->pid_cli = mypid30(); s->state = P9_CONN;
                sig30('R', key);                   /* a ConnectNamedPipe that waits */
            }
        }
        unlock30(lk);
        unview30(s, hs);
        if (h) { note30(h); SetLastError(0); return h; }
    }
    SetLastError(any ? (denied ? ERROR_ACCESS_DENIED : ERROR_PIPE_BUSY) : ERROR_FILE_NOT_FOUND);
    return INVALID_HANDLE_VALUE;
}

BOOL rexsh_pipe_wait(LPCSTR name, DWORD tmo);          /* shimapi161.c: Windows NT 3.1's */
REXAPI BOOL WINAPI rex_WaitNamedPipeA(LPCSTR name, DWORD tmo)
{
    char low[P9_NAME], key[P9_KEY]; DWORD hash, t0 = GetTickCount(), def = 50; int i;
    if (!is9x30()) return rexsh_pipe_wait(name, tmo);
    if (!pname30(name, low)) return (WaitNamedPipeA)(name, tmo);
    hash = hash30(low);
    for (;;) {
        int any = 0, ready = 0;
        for (i = 0; i < P9_INST && !ready; i++) {
            HANDLE hs; P9 *s;
            wsprintfA(key, "S%08lX.%02d", hash, i);
            s = view_k30(key, &hs);
            if (!s) continue;
            if (!lstrcmpA(s->name, low)) { any = 1; def = s->timeout; if (s->state == P9_LISTEN) ready = 1; }
            unview30(s, hs);
        }
        if (ready) return TRUE;
        if (!any) { SetLastError(ERROR_FILE_NOT_FOUND); return FALSE; }
        if (tmo != NMPWAIT_WAIT_FOREVER && GetTickCount() - t0 >= (tmo == NMPWAIT_USE_DEFAULT_WAIT ? def : tmo)) {
            SetLastError(ERROR_SEM_TIMEOUT); return FALSE;
        }
        Sleep(20);
    }
}

void rexsh_pipe66_off(HANDLE h);                                                  /* shimapi66.c */
REXAPI BOOL WINAPI rex_DisconnectNamedPipe(HANDLE h)
{
    P9 *me, *c; HANDLE lk, hc; char peer[P9_KEY];
    if (!is9x30()) { BOOL r = (DisconnectNamedPipe)(h); if (r) rexsh_pipe66_off(h); return r; }
    if (!(me = view_h30(h))) return (DisconnectNamedPipe)(h);
    note30(h);
    if (me->end) { UnmapViewOfFile(me); SetLastError(ERROR_INVALID_FUNCTION); return FALSE; }
    lk = lock30(me->self);
    if (me->state == P9_LISTEN) { unlock30(lk); UnmapViewOfFile(me); SetLastError(ERROR_PIPE_NOT_CONNECTED); return FALSE; }
    lstrcpyA(peer, me->peer);
    c = view_k30(peer, &hc);
    if (c) { if (!lstrcmpA(c->peer, me->self)) c->peer_closed = 2; unview30(c, hc); }
    me->peer[0] = 0; me->state = P9_LISTEN; me->pid_cli = 0;
    me->head = me->used = me->data = 0; me->cur_open = me->cur_left = me->cur_more = 0;
    sig30('R', peer); sig30('W', me->self);
    unlock30(lk);
    UnmapViewOfFile(me);
    return TRUE;
}

REXAPI BOOL WINAPI rex_PeekNamedPipe(HANDLE h, LPVOID buf, DWORD n, LPDWORD got, LPDWORD avail, LPDWORD left)
{
    P9 *me; HANDLE lk; DWORD g = 0, more = 0, l = 0, e = 0; int r;
    if (!is9x30() || !(me = view_h30(h))) return (PeekNamedPipe)(h, buf, n, got, avail, left);
    note30(h);
    lk = lock30(skey30(me));
    r = ring_get30(me, (BYTE *)buf, buf ? n : 0, me->rmode != 0, 1, &g, &more, &l);
    if (avail) *avail = me->data;
    if (!r) {
        e = gone30(me, 0);
        if (e == ERROR_PIPE_LISTENING) e = ERROR_BAD_PIPE;
    }
    unlock30(lk);
    UnmapViewOfFile(me);
    if (got) *got = g;
    if (left) *left = l;
    if (e) { SetLastError(e); return FALSE; }
    return TRUE;
}

REXAPI BOOL WINAPI rex_SetNamedPipeHandleState(HANDLE h, LPDWORD mode, LPDWORD maxc, LPDWORD tmo)
{
    P9 *me;
    if (!is9x30() || !(me = view_h30(h))) return (SetNamedPipeHandleState)(h, mode, maxc, tmo);
    note30(h);
    if (mode) {
        if ((*mode & ~3UL) || ((*mode & PIPE_READMODE_MESSAGE) && !me->type)) {
            UnmapViewOfFile(me); SetLastError(ERROR_INVALID_PARAMETER); return FALSE;
        }
        me->rmode = (*mode & PIPE_READMODE_MESSAGE) != 0;
        me->nowait = (*mode & PIPE_NOWAIT) != 0;
    }
    UnmapViewOfFile(me);
    (void)maxc; (void)tmo;                         /* collection of data for a remote server: there is none */
    return TRUE;
}
static DWORD instances30(const char *low)
{
    char key[P9_KEY]; DWORD hash = hash30(low), c = 0; int i;
    for (i = 0; i < P9_INST; i++) {
        HANDLE hs; P9 *s;
        wsprintfA(key, "S%08lX.%02d", hash, i);
        s = view_k30(key, &hs);
        if (!s) continue;
        if (!lstrcmpA(s->name, low)) c++;
        unview30(s, hs);
    }
    return c;
}
REXAPI BOOL WINAPI rex_GetNamedPipeHandleStateA(HANDLE h, LPDWORD state, LPDWORD inst, LPDWORD maxc, LPDWORD tmo, LPSTR user, DWORD nuser)
{
    P9 *me, *s; HANDLE hs = NULL; DWORD c = 1;
    if (!is9x30() || !(me = view_h30(h))) return (GetNamedPipeHandleStateA)(h, state, inst, maxc, tmo, user, nuser);
    note30(h);
    if (state) *state = (me->rmode ? PIPE_READMODE_MESSAGE : 0) | (me->nowait ? PIPE_NOWAIT : 0);
    if (inst) {
        s = me->end ? view_k30(me->peer, &hs) : me;
        if (s) c = instances30(s->name);
        if (me->end) unview30(s, hs);
        *inst = c ? c : 1;
    }
    if (maxc) *maxc = 0;
    if (tmo) *tmo = 0;
    if (user && nuser) user[0] = 0;
    UnmapViewOfFile(me);
    return TRUE;
}
DWORD rexsh_pipe194_told(DWORD q);
REXAPI BOOL WINAPI rex_GetNamedPipeInfo(HANDLE h, LPDWORD flags, LPDWORD ob, LPDWORD ib, LPDWORD maxi)
{
    P9 *me;
    if (!is9x30() || !(me = view_h30(h))) {                      /* Windows NT: CreatePipe and CreateNamedPipe make the buffers somewhat larger (shimapi194.c) */
        BOOL r = (GetNamedPipeInfo)(h, flags, ob, ib, maxi);
        if (r && !is9x30()) { if (ob) *ob = rexsh_pipe194_told(*ob); if (ib) *ib = rexsh_pipe194_told(*ib); }
        return r;
    }
    note30(h);
    if (flags) *flags = (me->end ? 0 : PIPE_SERVER_END) | (me->type ? PIPE_TYPE_MESSAGE : 0);
    if (ob) *ob = me->outbuf;
    if (ib) *ib = me->inbuf;
    if (maxi) *maxi = me->maxinst;
    UnmapViewOfFile(me);
    return TRUE;
}
static BOOL pids30(HANDLE h, DWORD *srv, DWORD *cli)
{
    P9 *me, *s; HANDLE hs;
    if (!is9x30() || !(me = view_h30(h))) return FALSE;
    note30(h);
    *srv = me->pid_srv; *cli = me->pid_cli;
    if (me->end == 0 && me->state == P9_LISTEN) *cli = 0;
    if (me->end && (s = view_k30(me->peer, &hs)) != NULL) { *srv = s->pid_srv; unview30(s, hs); }
    UnmapViewOfFile(me);
    return TRUE;
}
BOOL rexsh_pipe30_pids(HANDLE h, DWORD *srv, DWORD *cli) { return pids30(h, srv, cli); }          /* GetNamedPipeClientProcessId ...: shimapi66.c */

int rexsh_port_io(int kind, HANDLE h, void *in, DWORD nin, void *out, DWORD nout, DWORD code, LPOVERLAPPED ov, DWORD *got, BOOL *ret);      /* shimapi57.c */
void rexsh_io_going(HANDLE h, LPOVERLAPPED ov);
REXAPI BOOL WINAPI rex_TransactNamedPipe(HANDLE h, LPVOID in, DWORD nin, LPVOID out, DWORD nout, LPDWORD got, LPOVERLAPPED ov)
{
    P9 *me; DWORD rmode, done = 0, err = 0; BOOL r;
    if (!is9x30() && ov && rexsh_port_io(4 /* a control code of the pipe's file system */, h, in, nin, out, nout, 0x0011C017UL /* FSCTL_PIPE_TRANSCEIVE */, ov, got, &r)) return r;
    if (!is9x30() || !(me = view_h30(h))) {
        if (ov && !is9x30() && LOBYTE(LOWORD(GetVersion())) < 4) ov->Internal = 0x103;       /* (see BEGIN26 in shimapi26.c) */
        r = (TransactNamedPipe)(h, in, nin, out, nout, got, ov);
        if (!r && ov && !is9x30() && GetLastError() == ERROR_IO_PENDING) rexsh_io_going(h, ov);
        return r;
    }
    note30(h);
    rmode = me->rmode;
    UnmapViewOfFile(me);
    if (!rmode) { SetLastError(ERROR_BAD_PIPE); return FALSE; }
    if (!sync30(h, K_WRITE, (BYTE *)in, nin, &done, &err)) { SetLastError(err); return FALSE; }
    if (!io30(h, K_READ, out, nout, got, ov, &r)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    return r;
}
HANDLE rexsh_p9_open(LPCSTR name, DWORD acc, LPSECURITY_ATTRIBUTES sa, DWORD fl);
const char *rexsh_pipename_a(const char *n, char *buf);          /* shimapi194.c */
REXAPI BOOL WINAPI rex_CallNamedPipeA(LPCSTR name, LPVOID in, DWORD nin, LPVOID out, DWORD nout, LPDWORD got, DWORD tmo)
{
    char low[P9_NAME]; HANDLE h; DWORD mode = PIPE_READMODE_MESSAGE, e; BOOL r; int again = 0;
    if (!is9x30()) { char pb[MAX_PATH]; return (CallNamedPipeA)(rexsh_pipename_a(name, pb), in, nin, out, nout, got, tmo); }
    if (!pname30(name, low)) return (CallNamedPipeA)(name, in, nin, out, nout, got, tmo);
    for (;;) {
        h = rexsh_p9_open(name, GENERIC_READ | GENERIC_WRITE, NULL, 0);
        if (h != INVALID_HANDLE_VALUE) break;
        if (GetLastError() != ERROR_PIPE_BUSY || again++) return FALSE;
        if (!rex_WaitNamedPipeA(name, tmo)) return FALSE;
    }
    r = rex_SetNamedPipeHandleState(h, &mode, NULL, NULL) && rex_TransactNamedPipe(h, in, nin, out, nout, got, NULL);
    e = GetLastError();
    { BOOL c; if (!rexsh_p9_close(h, &c)) (CloseHandle)(h); }
    SetLastError(e);
    return r;
}

int rexsh_d9_is(HANDLE h);                                                       /* shimapi26.c: a directory's handle */
int rexsh_vol_lazy(HANDLE h); HANDLE rexsh_vol_real(HANDLE h);                 /* shimapi492.c */
REXAPI BOOL WINAPI rex_FlushFileBuffers(HANDLE h)
{
    P9 *me, *p; HANDLE hp, lk; DWORD e; int empty;
    if ((empty = rexsh_vol_lazy(h)) != 0) return empty == 1 ? TRUE : (FlushFileBuffers)(rexsh_vol_real(h));      /* (1: nothing was written with it) */
    if (is9x30() && rexsh_d9_is(h)) return TRUE;                /* a directory: nothing to write */
    if (!is9x30() || (!rexsh_p9_known(h) && (FlushFileBuffers)(h))) return is9x30() ? TRUE : (FlushFileBuffers)(h);
    e = GetLastError();
    for (;;) {                                     /* until the other end has read everything, or is gone */
        me = view_h30(h);
        if (!me) { SetLastError(e); return FALSE; }
        note30(h);
        lk = lock30(skey30(me));
        empty = 1;
        if (!gone30(me, 1) && (p = view_k30(me->peer, &hp)) != NULL) { empty = !p->used; unview30(p, hp); }
        unlock30(lk);
        UnmapViewOfFile(me);
        if (empty) return TRUE;
        Sleep(10);
    }
}

int rexsh_d9_is(HANDLE h);                                      /* shimapi32.c: directories on 9x */
REXAPI DWORD WINAPI rex_GetFileType(HANDLE h)
{
    DWORD t, e;
    if (is9x30() && rexsh_d9_is(h)) { SetLastError(0); return FILE_TYPE_DISK; }
    if (is9x30() && rexsh_p9_known(h) && rexsh_p9_is(h)) { SetLastError(0); return FILE_TYPE_PIPE; }
    t = (GetFileType)(h);
    if (t != FILE_TYPE_UNKNOWN || !is9x30()) return t;
    e = GetLastError();
    if (rexsh_p9_is(h)) { SetLastError(0); return FILE_TYPE_PIPE; }
    SetLastError(e);
    return t;
}

BOOL WINAPI rex9_GetOverlappedResult(HANDLE h, LPOVERLAPPED ov, LPDWORD n, BOOL wait)
{
    if (!is9x30() || !ov || !rexsh_p9_is(h)) return (GetOverlappedResult)(h, ov, n, wait);
    while (ov->Internal == ST_PENDING) {
        HANDLE ev = rexovl_event(h, ov->hEvent);
        if (!wait) { SetLastError(ERROR_IO_INCOMPLETE); return FALSE; }
        if (ev) WaitForSingleObject(ev, 100); else Sleep(5);
    }
    if (n) *n = (DWORD)ov->InternalHigh;
    if (ov->Internal) { SetLastError(error30((DWORD)ov->Internal)); return FALSE; }
    return TRUE;
}

/* asked by RexWantsOverride (shimapi17.c): on Windows 9x these names are
 * REXSHIM's, whatever KERNEL32 exports under them */
int rexsh_pipe9x_override(const char *name)
{
    static const char *const names[] = {
        "CreateNamedPipeA", "CreateFileA", "ConnectNamedPipe", "DisconnectNamedPipe", "CloseHandle", "PeekNamedPipe",
        "WaitNamedPipeA", "SetNamedPipeHandleState", "GetNamedPipeHandleStateA", "GetNamedPipeInfo", "TransactNamedPipe",
        "CallNamedPipeA", "FlushFileBuffers", "GetFileType", "GetOverlappedResult", "CancelIo", "CancelIoEx",
        "CreateIoCompletionPort", "GetQueuedCompletionStatus", "PostQueuedCompletionStatus",
        "GetNamedPipeClientProcessId", "GetNamedPipeServerProcessId" };
    int i;
    if (!is9x30()) return 0;
    for (i = 0; i < (int)(sizeof names / sizeof names[0]); i++) if (!rexl_ncmp(name, names[i])) return 1;
    return 0;
}
