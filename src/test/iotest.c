/*
 * iotest.c - RetroExtender guest probe: transfers on a completion port, cancelling them (batch 57)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *     IOTEST.EXE OUT [REXSHIM.DLL]
 */
#include "rxt.h"
#define F(ret, name, args) typedef ret (WINAPI *P##name) args; static P##name p##name
#define G(name) p##name = (P##name)t_fn(#name)
#define ERR() SetLastError(0xDEADBEEF)
#define LE() GetLastError()
F(HANDLE, CreateIoCompletionPort, (HANDLE, HANDLE, ULONG_PTR, DWORD)); F(BOOL, GetQueuedCompletionStatus, (HANDLE, LPDWORD, PULONG_PTR, LPOVERLAPPED *, DWORD)); F(BOOL, PostQueuedCompletionStatus, (HANDLE, DWORD, ULONG_PTR, LPOVERLAPPED));
F(BOOL, CancelIo, (HANDLE)); F(BOOL, CancelIoEx, (HANDLE, LPOVERLAPPED)); F(BOOL, ReadFile, (HANDLE, LPVOID, DWORD, LPDWORD, LPOVERLAPPED)); F(BOOL, WriteFile, (HANDLE, LPCVOID, DWORD, LPDWORD, LPOVERLAPPED)); F(BOOL, ConnectNamedPipe, (HANDLE, LPOVERLAPPED)); F(BOOL, CloseHandle, (HANDLE)); F(BOOL, DeviceIoControl, (HANDLE, DWORD, LPVOID, DWORD, LPVOID, DWORD, LPDWORD, LPOVERLAPPED)); F(BOOL, TransactNamedPipe, (HANDLE, LPVOID, DWORD, LPVOID, DWORD, LPDWORD, LPOVERLAPPED)); F(DWORD, SleepEx, (DWORD, BOOL)); F(BOOL, GetOverlappedResult, (HANDLE, LPOVERLAPPED, LPDWORD, BOOL));
#define PN "\\\\.\\pipe\\rxiotest"
static HANDLE g_port, g_srv, g_cli;
static int pair(DWORD mode)
{
    g_srv = CreateNamedPipeA(PN, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED, mode, 4, 65536, 65536, 1000, NULL); if (g_srv == INVALID_HANDLE_VALUE) return 0;
    g_cli = CreateFileA(PN, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL); if (g_cli == INVALID_HANDLE_VALUE) return 0;
    if (mode & PIPE_READMODE_MESSAGE) { DWORD m = PIPE_READMODE_MESSAGE; SetNamedPipeHandleState(g_cli, &m, NULL, NULL); }
    return pCreateIoCompletionPort(g_srv, g_port, 1, 0) == g_port && pCreateIoCompletionPort(g_cli, g_port, 2, 0) == g_port;
}
static void unpair(void) { pCloseHandle(g_srv); pCloseHandle(g_cli); }
/* the next packet: 1 = one came; its error, bytes, key, OVERLAPPED */
static LPOVERLAPPED g_ov; static DWORD g_n, g_e; static ULONG_PTR g_k;
static int next(DWORD ms) { BOOL r; g_ov = NULL; g_n = 77; g_k = 0; ERR(); r = pGetQueuedCompletionStatus(g_port, &g_n, &g_k, &g_ov, ms); g_e = r ? 0 : LE(); return r || g_ov; }
static BOOL rd(HANDLE h, void *b, DWORD n, LPOVERLAPPED o) { BOOL r; memset(o, 0, sizeof *o); r = pReadFile(h, b, n, NULL, o); return r || LE() == ERROR_IO_PENDING; }
static BOOL wr(HANDLE h, const void *b, DWORD n, LPOVERLAPPED o) { BOOL r; memset(o, 0, sizeof *o); r = pWriteFile(h, b, n, NULL, o); return r || LE() == ERROR_IO_PENDING; }

static void t_plain(void)
{
    char a[16], b[16]; OVERLAPPED o1, o2; HANDLE ev = CreateEventA(NULL, TRUE, TRUE, NULL); DWORD n; int i;
    if (!OK2(pair(PIPE_TYPE_BYTE), "a pipe with both ends on the port: %lu", LE())) return;
    memset(&o1, 0, sizeof o1); ERR(); i = pConnectNamedPipe(g_srv, &o1); OK3(!i && LE() == ERROR_PIPE_CONNECTED, "connected already: %d, %lu", i, LE()); OK2(!next(100), "and no packet: %lu", g_n);
    OK2(rd(g_srv, a, 16, &o1), "a read: %lu", LE()); OK2(!next(50), "nothing yet: %lu", g_e); OK2(wr(g_cli, "hello", 5, &o2), "a write: %lu", LE());
    for (i = 0; i < 2; i++) { OK2(next(5000), "a packet: %lu", g_e); if (g_ov == &o1) OK4(!g_e && g_n == 5 && g_k == 1 && !memcmp(a, "hello", 5), "the read: %lu, %lu bytes, key %lu", g_e, g_n, (DWORD)g_k); else OK4(!g_e && g_ov == &o2 && g_n == 5 && g_k == 2, "the write: %lu, %lu bytes, key %lu", g_e, g_n, (DWORD)g_k); }
    memset(&o1, 0, sizeof o1); o1.hEvent = ev; i = pReadFile(g_srv, a, 16, NULL, &o1); OK3(!i && LE() == ERROR_IO_PENDING, "with an event: %d, %lu", i, LE()); OK2(WaitForSingleObject(ev, 50) == WAIT_TIMEOUT, "it is not set: %d", 0); wr(g_cli, "abc", 3, &o2); OK2(WaitForSingleObject(ev, 5000) == 0, "now it is: %d", 0); n = 0; i = pGetOverlappedResult(g_srv, &o1, &n, TRUE); OK3(i && n == 3, "its result: %d, %lu", i, n);
    next(5000); next(5000); memset(&o1, 0, sizeof o1); o1.hEvent = (HANDLE)((ULONG_PTR)ev | 1); pReadFile(g_srv, a, 16, NULL, &o1); wr(g_cli, "xy", 2, &o2); OK2(next(5000) && g_ov == &o2, "a read kept off the port: %lu", g_e); OK2(!next(100), "no packet of it: %lu", g_n); OK2(WaitForSingleObject(ev, 1000) == 0, "its event: %d", 0);
    /* the end of the pipe */
    rd(g_srv, a, 16, &o1); pCloseHandle(g_cli); OK3(next(5000) && g_ov == &o1 && g_e == ERROR_BROKEN_PIPE, "the other end is gone: %lu, %p", g_e, g_ov); pCloseHandle(g_srv); OK2(!next(100), "nothing left: %lu", g_n); (void)b;
    CloseHandle(ev);
}
static DWORD WINAPI th_cancel(LPVOID p) { Sleep(100); ERR(); if (!pCancelIoEx(g_srv, (LPOVERLAPPED)p)) return LE(); return 0; }
static DWORD WINAPI th_read(LPVOID p) { static char b[16]; return !rd(g_srv, b, 16, (LPOVERLAPPED)p); }
static void t_cancel(void)
{
    static OVERLAPPED o1, o2, o3, m[100]; static char a[16], b[16], c[100][4], big[300000]; HANDLE t; DWORD x, id; int i, k, ok;
    if (!OK2(pair(PIPE_TYPE_BYTE), "a pipe: %lu", LE())) return;
    ERR(); i = pCancelIoEx(g_srv, NULL); OK3(!i && LE() == ERROR_NOT_FOUND, "nothing to cancel: %d, %lu", i, LE()); i = pCancelIo(g_srv); OK3(i, "CancelIo does not mind: %d, %lu", i, LE());
    rd(g_srv, a, 16, &o1); i = pCancelIo(g_srv); OK3(i, "CancelIo: %d, %lu", i, LE()); OK3(next(5000) && g_ov == &o1 && g_e == ERROR_OPERATION_ABORTED, "the read is aborted: %lu, %p", g_e, g_ov);
    /* another thread cancels */
    rd(g_srv, a, 16, &o1); t = CreateThread(NULL, 0, th_cancel, NULL, 0, &id); OK3(next(5000) && g_ov == &o1 && g_e == ERROR_OPERATION_ABORTED, "cancelled by another thread: %lu, %p", g_e, g_ov); WaitForSingleObject(t, 5000); GetExitCodeThread(t, &x); OK2(!x, "which was told so: %lu", x); CloseHandle(t);
    /* one of two: the other goes on */
    rd(g_srv, a, 16, &o1); rd(g_srv, b, 16, &o2); Sleep(50); i = pCancelIoEx(g_srv, &o1); OK3(i, "one of two reads: %d, %lu", i, LE()); OK3(next(5000) && g_ov == &o1 && g_e == ERROR_OPERATION_ABORTED, "is aborted: %lu, %p", g_e, g_ov); OK3(!next(200), "the other is not: %lu, %p", g_e, g_ov); wr(g_cli, "go", 2, &o3);
    for (ok = i = 0; i < 2; i++) if (next(5000) && !g_e && g_ov == &o2 && g_n == 2 && !memcmp(b, "go", 2)) ok = 1; OK1(ok, "and gets what is written");
    ERR(); i = pCancelIoEx(g_srv, &o1); OK3(!i && LE() == ERROR_NOT_FOUND, "one that is over: %d, %lu", i, LE());
    /* a hundred at once */
    for (k = i = 0; i < 100; i++) k += rd(g_srv, c[i], 4, &m[i]) != 0; OK2(k == 100, "a hundred reads: %d", k); for (i = 0; i < 50; i++) { wr(g_cli, "1234", 4, &o3); if (!next(5000) || !next(5000)) break; if (i < 50 && ((LONG *)c[i])[0] != 0x34333231) break; } OK2(i == 50, "fifty of them filled in order: %d", i);
    i = pCancelIoEx(g_srv, NULL); for (k = 0; k < 50 && next(5000) && g_e == ERROR_OPERATION_ABORTED; k++) ; OK3(i && k == 50, "the rest cancelled: %d, %d", i, k);
    /* the thread that began it ends */
    t = CreateThread(NULL, 0, th_read, &o1, 0, &id); WaitForSingleObject(t, 5000); CloseHandle(t); OK3(!next(200), "its thread is gone, the read is not: %lu, %p", g_e, g_ov); wr(g_cli, "late", 4, &o3); for (ok = i = 0; i < 2; i++) if (next(5000) && g_ov == &o1 && !g_e && g_n == 4) ok = 1; OK1(ok, "it is answered");
    /* a write nobody reads */
    k = wr(g_cli, big, sizeof big, &o3); OK2(k && !next(200), "a write too big for the pipe: %lu", LE()); i = pCancelIoEx(g_cli, &o3); OK3(i, "cancelled: %d, %lu", i, LE()); OK3(next(5000) && g_ov == &o3 && g_e == ERROR_OPERATION_ABORTED, "is aborted: %lu, %p", g_e, g_ov);
    rd(g_srv, a, 16, &o1); if (next(1000)) { DWORD n = g_n; while (n) { rd(g_srv, big, sizeof big, &o1); if (!next(200)) break; n = g_n; } }
    pCancelIoEx(g_srv, NULL); while (next(200)) ;
    /* closing it */
    rd(g_srv, a, 16, &o1); pCloseHandle(g_srv); OK4(next(5000) && g_ov == &o1 && g_e, "closed under a read: %lu, %p, %lu bytes", g_e, g_ov, g_n); pCloseHandle(g_cli); OK2(!next(100), "nothing more: %lu", g_n);
}
static void t_more(void)
{
    static OVERLAPPED o1, o2, o3; static char a[64]; int i, k; HANDLE f, e; DWORD n, x; char p[MAX_PATH]; static BYTE d[8192], g[8192];
    /* waiting for a caller, then not */
    g_srv = CreateNamedPipeA(PN, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED, PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE, 4, 4096, 4096, 1000, NULL); pCreateIoCompletionPort(g_srv, g_port, 7, 0); memset(&o1, 0, sizeof o1); i = pConnectNamedPipe(g_srv, &o1); OK3(!i && LE() == ERROR_IO_PENDING, "waiting for a caller: %d, %lu", i, LE());
    i = pCancelIoEx(g_srv, &o1); OK3(i, "no more: %d, %lu", i, LE()); OK3(next(5000) && g_ov == &o1 && g_e == ERROR_OPERATION_ABORTED, "aborted: %lu, %p", g_e, g_ov);
    memset(&o1, 0, sizeof o1); pConnectNamedPipe(g_srv, &o1); g_cli = CreateFileA(PN, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL); OK3(g_cli != INVALID_HANDLE_VALUE && next(5000) && g_ov == &o1 && !g_e && g_k == 7, "a caller: %lu, key %lu", g_e, (DWORD)g_k);
    n = PIPE_READMODE_MESSAGE; SetNamedPipeHandleState(g_cli, &n, NULL, NULL); pCreateIoCompletionPort(g_cli, g_port, 8, 0);
    /* one message, answered in one call; a message longer than the buffer */
    rd(g_srv, a, 64, &o1); memset(&o2, 0, sizeof o2); i = pTransactNamedPipe(g_cli, "question", 8, d, 16, &n, &o2); OK3(!i && LE() == ERROR_IO_PENDING, "question and answer: %d, %lu", i, LE()); OK3(next(5000) && g_ov == &o1 && g_n == 8, "the question: %lu, %lu", g_e, g_n); wr(g_srv, "an answer", 9, &o3); for (k = i = 0; i < 2; i++) if (next(5000) && g_ov == &o2 && !g_e && g_n == 9 && !memcmp(d, "an answer", 9)) k = 1; OK2(k, "the answer: %lu", g_e);
    wr(g_cli, "0123456789", 10, &o2); next(5000); rd(g_srv, a, 4, &o1); OK3(next(5000) && g_ov == &o1 && g_e == ERROR_MORE_DATA && g_n == 4, "a part of a message: %lu, %lu", g_e, g_n); unpair();
    /* a file */
    GetTempPathA(MAX_PATH, p); lstrcatA(p, "RXIO.TMP"); f = CreateFileA(p, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_FLAG_OVERLAPPED | FILE_FLAG_DELETE_ON_CLOSE, NULL); OK2(f != INVALID_HANDLE_VALUE && pCreateIoCompletionPort(f, g_port, 9, 0) == g_port, "a file on the port: %lu", LE());
    for (i = 0; i < 8192; i++) d[i] = (BYTE)(i * 7); wr(f, d, 8192, &o1); OK3(next(10000) && g_ov == &o1 && !g_e && g_n == 8192, "written: %lu, %lu", g_e, g_n); memset(&o1, 0, sizeof o1); o1.Offset = 4096; pReadFile(f, g, 8192, NULL, &o1); OK3(next(10000) && g_ov == &o1 && !g_e && g_n == 4096 && !memcmp(g, d + 4096, 4096), "read from the middle: %lu, %lu", g_e, g_n);
    memset(&o1, 0, sizeof o1); o1.Offset = 8192; i = pReadFile(f, g, 16, NULL, &o1); x = LE(); if (i || x == ERROR_IO_PENDING) { next(10000); x = g_e; } OK2(x == ERROR_HANDLE_EOF, "behind its end: %lu", x); pCloseHandle(f);
    /* without a port: an event */
    e = CreateEventA(NULL, TRUE, FALSE, NULL); g_srv = CreateNamedPipeA(PN, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED, PIPE_TYPE_BYTE, 4, 4096, 4096, 1000, NULL); g_cli = CreateFileA(PN, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    memset(&o1, 0, sizeof o1); o1.hEvent = e; i = pReadFile(g_srv, a, 16, NULL, &o1); OK3(!i && LE() == ERROR_IO_PENDING, "a read with an event only: %d, %lu", i, LE()); i = pCancelIoEx(g_srv, &o1); OK3(i, "cancelled: %d, %lu", i, LE()); OK2(WaitForSingleObject(e, 5000) == 0 && (DWORD)o1.Internal == 0xC0000120UL, "it is over: %lx", (DWORD)o1.Internal); ERR(); i = pGetOverlappedResult(g_srv, &o1, &n, FALSE); OK3(!i && LE() == ERROR_OPERATION_ABORTED, "with that error: %d, %lu", i, LE());
    { HANDLE t; DWORD id, w; memset(&o1, 0, sizeof o1); ResetEvent(e); o1.hEvent = e; pReadFile(g_srv, a, 16, NULL, &o1); t = CreateThread(NULL, 0, th_cancel, &o1, 0, &id); for (k = 0; k < 100 && WaitForSingleObject(e, 0); k++) pSleepEx(20, TRUE); WaitForSingleObject(t, 10000); GetExitCodeThread(t, &w); OK3(k < 100 && !w, "by another thread while this one waits alertably: %lu, %d", w, k); CloseHandle(t); }
    CloseHandle(e); unpair();
}
static void t_speed(void)
{
    static OVERLAPPED o1, o2; char a[64]; DWORD t; int i;
    if (!pair(PIPE_TYPE_BYTE)) return;
    t = GetTickCount(); for (i = 0; i < 1000; i++) { if (!rd(g_srv, a, 64, &o1) || !wr(g_cli, "0123456789012345678901234567890123456789", 40, &o2) || !next(5000) || !next(5000)) break; } t = GetTickCount() - t; OK2(i == 1000, "a thousand times there: %d", i); t_say("a thousand messages of 40 bytes: %lu ms", t);
    unpair();
}
int main(int argc, char **argv)
{
    if (t_begin(argc, argv)) return 2;
    G(CreateIoCompletionPort); G(GetQueuedCompletionStatus); G(PostQueuedCompletionStatus); G(CancelIo); G(CancelIoEx); G(ReadFile); G(WriteFile); G(ConnectNamedPipe); G(CloseHandle); G(DeviceIoControl); G(TransactNamedPipe); G(SleepEx); G(GetOverlappedResult);
    if (t_missing) return t_end("IOTEST");
    g_port = pCreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0, 0); if (!OK2(g_port != NULL, "a port: %lu", LE())) return t_end("IOTEST");
    t_plain(); t_cancel(); t_more(); t_speed();
    OK2(pCloseHandle(g_port), "closed: %lu", LE());
    return t_end("IOTEST");
}
