/*
 * pitest.c - RetroExtender probe: local named pipes, the way multi-process
 *            programs use them
 * by ages2001
 *
 * PITEST output-file [REXSHIM.DLL]
 *
 * Runs one fixed sequence on a named pipe and writes down what every call
 * answered: overlapped byte pipe with both ends on a completion port (what a
 * Chromium / Firefox channel does), a write larger than the pipe's buffer,
 * CancelIo, a closed and a disconnected client, a message pipe with
 * TransactNamedPipe and CallNamedPipe, a child process that inherits one end
 * and gets another one by DuplicateHandle, and the death of that child.
 *
 * With a DLL named, every function it exports is taken from there (REXSHIM:
 * its pipes on Windows 9x, its completion ports on NT 3.1); the rest from
 * KERNEL32.  The output has no times and no handle values in it, so the
 * file from Windows 95 can be compared line by line with the one from a
 * Windows NT, whose pipes are the real ones.
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static FILE *out;
static HMODULE g_src;
static char g_dll[MAX_PATH];

static FARPROC fn(const char *name)
{
    FARPROC p = g_src ? GetProcAddress(g_src, name) : NULL;
    if (!p) p = GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), name);
    return p;
}
typedef HANDLE (WINAPI *T_CNP)(LPCSTR, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, LPSECURITY_ATTRIBUTES);
typedef HANDLE (WINAPI *T_CF)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
typedef BOOL (WINAPI *T_RW)(HANDLE, LPVOID, DWORD, LPDWORD, LPOVERLAPPED);
typedef BOOL (WINAPI *T_HO)(HANDLE, LPOVERLAPPED);
typedef BOOL (WINAPI *T_H)(HANDLE);
typedef DWORD (WINAPI *T_GFT)(HANDLE);
typedef BOOL (WINAPI *T_PEEK)(HANDLE, LPVOID, DWORD, LPDWORD, LPDWORD, LPDWORD);
typedef BOOL (WINAPI *T_WNP)(LPCSTR, DWORD);
typedef BOOL (WINAPI *T_SNPHS)(HANDLE, LPDWORD, LPDWORD, LPDWORD);
typedef BOOL (WINAPI *T_GNPHS)(HANDLE, LPDWORD, LPDWORD, LPDWORD, LPDWORD, LPSTR, DWORD);
typedef BOOL (WINAPI *T_GNPI)(HANDLE, LPDWORD, LPDWORD, LPDWORD, LPDWORD);
typedef BOOL (WINAPI *T_TNP)(HANDLE, LPVOID, DWORD, LPVOID, DWORD, LPDWORD, LPOVERLAPPED);
typedef BOOL (WINAPI *T_CALL)(LPCSTR, LPVOID, DWORD, LPVOID, DWORD, LPDWORD, DWORD);
typedef BOOL (WINAPI *T_GOR)(HANDLE, LPOVERLAPPED, LPDWORD, BOOL);
typedef HANDLE (WINAPI *T_CICP)(HANDLE, HANDLE, ULONG_PTR, DWORD);
typedef BOOL (WINAPI *T_GQCS)(HANDLE, LPDWORD, PULONG_PTR, LPOVERLAPPED *, DWORD);
typedef BOOL (WINAPI *T_SHI)(HANDLE, DWORD, DWORD);

static T_CNP pCreateNamedPipe; static T_CF pCreateFile; static T_RW pReadFile, pWriteFile; static T_HO pConnect;
static T_H pDisconnect, pClose, pFlush, pCancelIo; static T_GFT pGetFileType; static T_PEEK pPeek; static T_WNP pWaitNamedPipe;
static T_SNPHS pSetState; static T_GNPHS pGetState; static T_GNPI pGetInfo; static T_TNP pTransact; static T_CALL pCall;
static T_GOR pGetOverlappedResult; static T_CICP pCreatePort; static T_GQCS pGetPacket; static T_SHI pSetHandleInfo;

static void bind_all(void)
{
    pCreateNamedPipe = (T_CNP)fn("CreateNamedPipeA"); pCreateFile = (T_CF)fn("CreateFileA");
    pReadFile = (T_RW)fn("ReadFile"); pWriteFile = (T_RW)fn("WriteFile"); pConnect = (T_HO)fn("ConnectNamedPipe");
    pDisconnect = (T_H)fn("DisconnectNamedPipe"); pClose = (T_H)fn("CloseHandle"); pFlush = (T_H)fn("FlushFileBuffers");
    pCancelIo = (T_H)fn("CancelIo"); pGetFileType = (T_GFT)fn("GetFileType"); pPeek = (T_PEEK)fn("PeekNamedPipe");
    pWaitNamedPipe = (T_WNP)fn("WaitNamedPipeA"); pSetState = (T_SNPHS)fn("SetNamedPipeHandleState");
    pGetState = (T_GNPHS)fn("GetNamedPipeHandleStateA"); pGetInfo = (T_GNPI)fn("GetNamedPipeInfo");
    pTransact = (T_TNP)fn("TransactNamedPipe"); pCall = (T_CALL)fn("CallNamedPipeA");
    pGetOverlappedResult = (T_GOR)fn("GetOverlappedResult"); pCreatePort = (T_CICP)fn("CreateIoCompletionPort");
    pGetPacket = (T_GQCS)fn("GetQueuedCompletionStatus"); pSetHandleInfo = (T_SHI)fn("SetHandleInformation");
}

#define P(...) do { fprintf(out, __VA_ARGS__); fflush(out); } while (0)
static DWORD E(void) { return GetLastError(); }
static const char *okerr(BOOL r, DWORD e, char *b) { if (r) lstrcpyA(b, "ok"); else wsprintfA(b, "error %lu", e); return b; }

/* one packet from the port: 1 with what it carries (err 0 = the operation succeeded), 0 = none within ms */
static int packet(HANDLE port, DWORD ms, DWORD *bytes, ULONG_PTR *key, OVERLAPPED **ov, DWORD *err)
{
    BOOL r;
    *bytes = 0; *key = 0; *ov = NULL; *err = 0;
    SetLastError(0);
    r = pGetPacket(port, bytes, key, ov, ms);
    if (!r) { *err = E(); if (!*ov) return 0; }
    return 1;
}
static const char *NAME = "\\\\.\\pipe\\RexPitest.Main";
static const char *NAME2 = "\\\\.\\pipe\\RexPitest.Msg";
static const char *NAME3 = "\\\\.\\pipe\\RexPitest.Dup";

/* ---- 1: overlapped byte pipe on a completion port --------------------------- */
static void t_overlapped(void)
{
    HANDLE s, s2, c, c2, port; OVERLAPPED os, oc, ow; char buf[256], b1[32], b2[32]; BOOL r; DWORD n, e, bytes, err; ULONG_PTR key;
    OVERLAPPED *ov; int i, got_w = 0, got_r = 0; BYTE *big, *rd; DWORD total, sum_w = 0, sum_r = 0, wbytes = 0, werr = 0; int wdone = 0, rpend = 0;
    P("--- overlapped byte pipe on a completion port ---\n");
    s = pCreateNamedPipe(NAME, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | 0x00080000, PIPE_TYPE_BYTE | PIPE_READMODE_BYTE, 1, 4096, 4096, 5000, NULL);
    e = E(); P("CreateNamedPipe (first instance flag)         %s\n", okerr(s != INVALID_HANDLE_VALUE, e, b1));
    if (s == INVALID_HANDLE_VALUE) return;
    s2 = pCreateNamedPipe(NAME, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | 0x00080000, PIPE_TYPE_BYTE, 1, 4096, 4096, 5000, NULL);
    e = E(); P("the same again                                %s\n", okerr(s2 != INVALID_HANDLE_VALUE, e, b1));
    if (s2 != INVALID_HANDLE_VALUE) pClose(s2);
    c = pCreateFile("\\\\.\\pipe\\RexPitest.Nobody", GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);
    e = E(); P("CreateFile on a name nobody offers            %s\n", okerr(c != INVALID_HANDLE_VALUE, e, b1));
    c = pCreateFile(NAME, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT | SECURITY_ANONYMOUS, NULL);
    e = E(); P("CreateFile (client)                           %s\n", okerr(c != INVALID_HANDLE_VALUE, e, b1));
    if (c == INVALID_HANDLE_VALUE) { pClose(s); return; }
    c2 = pCreateFile(NAME, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    e = E(); P("a second client on the one instance           %s\n", okerr(c2 != INVALID_HANDLE_VALUE, e, b1));
    if (c2 != INVALID_HANDLE_VALUE) pClose(c2);
    P("GetFileType server / client                   %lu / %lu\n", pGetFileType(s), pGetFileType(c));
    memset(&os, 0, sizeof os); memset(&oc, 0, sizeof oc); memset(&ow, 0, sizeof ow);
    r = pConnect(s, &os); e = E();
    P("ConnectNamedPipe, client already there        %s\n", okerr(r, e, b1));
    port = pCreatePort(INVALID_HANDLE_VALUE, NULL, 0, 1);
    e = E(); P("CreateIoCompletionPort                        %s\n", okerr(port != NULL, e, b1));
    if (!port) { pClose(c); pClose(s); return; }
    r = pCreatePort(s, port, 1, 1) != NULL; e = E(); P("associate the server end (key 1)              %s\n", okerr(r, e, b1));
    r = pCreatePort(c, port, 2, 1) != NULL; e = E(); P("associate the client end (key 2)              %s\n", okerr(r, e, b1));

    memset(buf, 0, sizeof buf);
    r = pReadFile(c, buf, 100, &n, &oc); e = E();
    P("ReadFile client, nothing there                %s\n", okerr(r, e, b1));
    r = pWriteFile(s, "hello", 5, &n, &ow); e = E();
    P("WriteFile server 5 bytes                      %s\n", (r || e == ERROR_IO_PENDING) ? "accepted" : okerr(r, e, b1));
    for (i = 0; i < 2 && packet(port, 5000, &bytes, &key, &ov, &err); i++) {
        if (ov == &ow) { got_w = 1; P("  packet: the write, key %lu, %lu bytes, error %lu\n", (DWORD)key, bytes, err); }
        else if (ov == &oc) { got_r = 1; P("  packet: the read, key %lu, %lu bytes, error %lu, data \"%.5s\"\n", (DWORD)key, bytes, err, buf); }
        else P("  packet: unknown\n");
    }
    P("packets for both operations                   %s\n", got_w && got_r ? "yes" : "NO");

    pWriteFile(s, "abc", 3, &n, &ow); packet(port, 5000, &bytes, &key, &ov, &err);
    pWriteFile(s, "defg", 4, &n, &ow); packet(port, 5000, &bytes, &key, &ov, &err);
    n = 0; r = pPeek(c, NULL, 0, NULL, &n, NULL); e = E();
    P("PeekNamedPipe after writes of 3 and 4 bytes   %s, %lu bytes there\n", okerr(r, e, b1), n);
    memset(buf, 0, sizeof buf);
    r = pReadFile(c, buf, 100, &n, &oc); e = E();
    if (packet(port, 5000, &bytes, &key, &ov, &err)) P("ReadFile client, 100 bytes asked              %lu bytes, error %lu, data \"%s\"\n", bytes, err, buf);
    else P("ReadFile client, 100 bytes asked              NO PACKET (%s)\n", okerr(r, e, b1));

    /* a write far larger than the pipe's buffer: it has to wait for the reader */
    total = 200000; big = (BYTE *)malloc(total); rd = (BYTE *)malloc(65536);
    for (n = 0; n < total; n++) { big[n] = (BYTE)(n * 7 + (n >> 8)); sum_w += big[n]; }
    r = pWriteFile(s, big, total, &n, &ow); e = E();
    P("WriteFile server 200000 bytes                 %s\n", (r || e == ERROR_IO_PENDING) ? "accepted" : okerr(r, e, b1));
    n = 0;
    while ((n < total || !wdone) ) {
        if (!rpend && n < total) {
            DWORD k = 0; r = pReadFile(c, rd, 65536, &k, &oc); e = E();
            if (!r && e != ERROR_IO_PENDING) { P("  read failed, error %lu\n", e); break; }
            rpend = 1;
        }
        if (!packet(port, 10000, &bytes, &key, &ov, &err)) { P("  NO PACKET after %lu bytes read\n", n); break; }
        if (ov == &ow) { wdone = 1; wbytes = bytes; werr = err; }
        else if (ov == &oc) { DWORD k; rpend = 0; for (k = 0; k < bytes; k++) sum_r += rd[k]; n += bytes; if (err) { P("  read error %lu\n", err); break; } }
    }
    P("the write's packet                            %lu bytes, error %lu\n", wbytes, werr);
    P("read in all                                   %lu bytes, checksum %s\n", n, sum_r == sum_w ? "right" : "WRONG");
    free(big); free(rd);

    r = pReadFile(c, buf, 100, &n, &oc); e = E();
    P("ReadFile client, nothing there                %s\n", okerr(r, e, b1));
    r = pCancelIo(c); e = E();
    P("CancelIo client                               %s\n", okerr(r, e, b1));
    if (packet(port, 5000, &bytes, &key, &ov, &err)) P("  packet: key %lu, %lu bytes, error %lu\n", (DWORD)key, bytes, err);
    else P("  NO PACKET for the cancelled read\n");

    r = pReadFile(s, buf, 100, &n, &os); e = E();
    P("ReadFile server, nothing there                %s\n", okerr(r, e, b1));
    pClose(c);
    if (packet(port, 5000, &bytes, &key, &ov, &err)) P("client closed: the server's read ends         key %lu, %lu bytes, error %lu\n", (DWORD)key, bytes, err);
    else P("client closed: the server's read ends         NO PACKET\n");
    r = pReadFile(s, buf, 100, &n, &os); e = E();
    P("ReadFile server after that                    %s\n", okerr(r, e, b1));
    r = pWriteFile(s, "x", 1, &n, &ow); e = E();
    P("WriteFile server after that                   %s\n", okerr(r, e, b1));
    r = pConnect(s, &os); e = E();
    P("ConnectNamedPipe before DisconnectNamedPipe   %s\n", okerr(r, e, b1));
    r = pDisconnect(s); e = E();
    P("DisconnectNamedPipe                           %s\n", okerr(r, e, b1));
    r = pReadFile(s, buf, 100, &n, &os); e = E();
    P("ReadFile server, disconnected                 %s\n", okerr(r, e, b1));
    r = pConnect(s, &os); e = E();
    P("ConnectNamedPipe, nobody there                %s\n", okerr(r, e, b1));
    c = pCreateFile(NAME, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    e = E(); P("CreateFile (a new client, not overlapped)     %s\n", okerr(c != INVALID_HANDLE_VALUE, e, b1));
    if (packet(port, 5000, &bytes, &key, &ov, &err)) P("  packet: the connect, key %lu, %lu bytes, error %lu\n", (DWORD)key, bytes, err);
    else P("  NO PACKET for the connect\n");
    r = pWriteFile(c, "sync", 4, &n, NULL); e = E();
    P("WriteFile client, no OVERLAPPED               %s, %lu bytes\n", okerr(r, e, b1), n);
    memset(buf, 0, sizeof buf);
    r = pReadFile(s, buf, 100, &n, &os); e = E();
    if (packet(port, 5000, &bytes, &key, &ov, &err)) P("ReadFile server                               %lu bytes, error %lu, data \"%s\"\n", bytes, err, buf);
    else P("ReadFile server                               NO PACKET (%s)\n", okerr(r, e, b2));
    r = pDisconnect(s); e = E();
    P("DisconnectNamedPipe with the client connected %s\n", okerr(r, e, b1));
    r = pWriteFile(c, "x", 1, &n, NULL); e = E();
    P("WriteFile client, disconnected                %s\n", okerr(r, e, b1));
    r = pReadFile(c, buf, 1, &n, NULL); e = E();
    P("ReadFile client, disconnected                 %s\n", okerr(r, e, b1));
    pClose(c); pClose(s); pClose(port);
    c = pCreateFile(NAME, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    e = E(); P("CreateFile after the server closed            %s\n", okerr(c != INVALID_HANDLE_VALUE, e, b1));
    if (c != INVALID_HANDLE_VALUE) pClose(c);
}

/* ---- 2: message pipe, blocking calls ---------------------------------------- */
static DWORD WINAPI echo_thread(LPVOID arg)      /* answers every message in capitals; one client after another */
{
    HANDLE s = (HANDLE)arg; char b[128]; DWORD n, k, i; int round;
    for (round = 0; round < 2; round++) {
        if (!pConnect(s, NULL) && E() != ERROR_PIPE_CONNECTED) return 1;
        while (pReadFile(s, b, sizeof b, &n, NULL)) {
            for (i = 0; i < n; i++) if (b[i] >= 'a' && b[i] <= 'z') b[i] = (char)(b[i] - 32);
            if (!pWriteFile(s, b, n, &k, NULL)) break;
        }
        pFlush(s);
        pDisconnect(s);
    }
    return 0;
}
static void t_message(void)
{
    HANDLE s, c, th; char buf[128], b1[32]; BOOL r; DWORD n, e, mode, a, l, fl, ob, ib, mi, st, inst, tid;
    P("--- message pipe, blocking calls ---\n");
    s = pCreateNamedPipe(NAME2, PIPE_ACCESS_DUPLEX, PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT, 2, 1024, 2048, 0, NULL);
    e = E(); P("CreateNamedPipe (message type, 2 instances)   %s\n", okerr(s != INVALID_HANDLE_VALUE, e, b1));
    if (s == INVALID_HANDLE_VALUE) return;
    r = pWaitNamedPipe(NAME2, 100); e = E();
    P("WaitNamedPipe, an instance listens            %s\n", okerr(r, e, b1));
    r = pWaitNamedPipe("\\\\.\\pipe\\RexPitest.Nobody", 100); e = E();
    P("WaitNamedPipe on a name nobody offers         %s\n", okerr(r, e, b1));
    c = pCreateFile(NAME2, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    e = E(); P("CreateFile (client)                           %s\n", okerr(c != INVALID_HANDLE_VALUE, e, b1));
    if (c == INVALID_HANDLE_VALUE) { pClose(s); return; }
    r = pWaitNamedPipe(NAME2, 100); e = E();
    P("WaitNamedPipe, the one instance is taken      %s\n", okerr(r, e, b1));
    fl = ob = ib = mi = 99; r = pGetInfo(s, &fl, &ob, &ib, &mi); e = E();
    P("GetNamedPipeInfo server                       %s, flags %lu, out %lu, in %lu, instances %lu\n", okerr(r, e, b1), fl, ob, ib, mi);
    fl = mi = 99; r = pGetInfo(c, &fl, NULL, NULL, &mi); e = E();
    P("GetNamedPipeInfo client                       %s, flags %lu, instances %lu\n", okerr(r, e, b1), fl, mi);
    st = inst = 99; r = pGetState(c, &st, &inst, NULL, NULL, NULL, 0); e = E();
    P("GetNamedPipeHandleState client                %s, state %lu, instances %lu\n", okerr(r, e, b1), st, inst);
    r = pTransact(c, "x", 1, buf, sizeof buf, &n, NULL); e = E();
    P("TransactNamedPipe in byte read mode           %s\n", okerr(r, e, b1));
    mode = PIPE_READMODE_MESSAGE; r = pSetState(c, &mode, NULL, NULL); e = E();
    P("SetNamedPipeHandleState message read mode     %s\n", okerr(r, e, b1));
    st = 99; pGetState(c, &st, NULL, NULL, NULL, NULL, 0);
    P("GetNamedPipeHandleState client                state %lu\n", st);
    r = pWriteFile(s, "first", 5, &n, NULL) && pWriteFile(s, "second!", 7, &n, NULL) && pWriteFile(s, "", 0, &n, NULL) && pWriteFile(s, "last", 4, &n, NULL);
    e = E(); P("four messages to the client (5, 7, 0, 4)      %s\n", okerr(r, e, b1));
    a = l = n = 99; memset(buf, 0, sizeof buf); r = pPeek(c, buf, 3, &n, &a, &l); e = E();
    P("PeekNamedPipe, 3 bytes asked                  %s, got %lu \"%s\", there %lu, left of the message %lu\n", okerr(r, e, b1), n, buf, a, l);
    memset(buf, 0, sizeof buf); n = 99; r = pReadFile(c, buf, 100, &n, NULL); e = E();
    P("ReadFile, 100 bytes asked                     %s, %lu bytes \"%s\"\n", okerr(r, e, b1), n, buf);
    memset(buf, 0, sizeof buf); n = 99; r = pReadFile(c, buf, 3, &n, NULL); e = E();
    P("ReadFile, 3 bytes asked                       %s, %lu bytes \"%s\"\n", okerr(r, e, b1), n, buf);
    memset(buf, 0, sizeof buf); n = 99; r = pReadFile(c, buf, 100, &n, NULL); e = E();
    P("ReadFile, 100 bytes asked                     %s, %lu bytes \"%s\"\n", okerr(r, e, b1), n, buf);
    memset(buf, 0, sizeof buf); n = 99; r = pReadFile(c, buf, 100, &n, NULL); e = E();
    P("ReadFile, 100 bytes asked                     %s, %lu bytes \"%s\"\n", okerr(r, e, b1), n, buf);
    mode = PIPE_READMODE_BYTE; pSetState(c, &mode, NULL, NULL);
    pWriteFile(s, "tail", 4, &n, NULL);
    memset(buf, 0, sizeof buf); n = 99; r = pReadFile(c, buf, 100, &n, NULL); e = E();
    P("ReadFile in byte read mode, 100 asked         %s, %lu bytes \"%s\"\n", okerr(r, e, b1), n, buf);
    mode = PIPE_READMODE_BYTE | PIPE_NOWAIT; r = pSetState(c, &mode, NULL, NULL); e = E();
    P("SetNamedPipeHandleState PIPE_NOWAIT           %s\n", okerr(r, e, b1));
    n = 99; r = pReadFile(c, buf, 100, &n, NULL); e = E();
    P("ReadFile, nothing there, PIPE_NOWAIT          %s, %lu bytes\n", okerr(r, e, b1), n);
    mode = PIPE_READMODE_MESSAGE | PIPE_WAIT; pSetState(c, &mode, NULL, NULL);
    pClose(c);
    r = pDisconnect(s); e = E();
    P("DisconnectNamedPipe after the client closed   %s\n", okerr(r, e, b1));

    th = CreateThread(NULL, 0, echo_thread, (LPVOID)s, 0, &tid);
    c = INVALID_HANDLE_VALUE;
    for (n = 0; n < 100 && c == INVALID_HANDLE_VALUE; n++) {
        c = pCreateFile(NAME2, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
        if (c == INVALID_HANDLE_VALUE) Sleep(20);
    }
    e = E(); P("CreateFile (client of the answering thread)   %s\n", okerr(c != INVALID_HANDLE_VALUE, e, b1));
    if (c != INVALID_HANDLE_VALUE) {
        mode = PIPE_READMODE_MESSAGE; pSetState(c, &mode, NULL, NULL);
        memset(buf, 0, sizeof buf); n = 99; r = pTransact(c, "transact me", 11, buf, sizeof buf, &n, NULL); e = E();
        P("TransactNamedPipe                             %s, %lu bytes \"%s\"\n", okerr(r, e, b1), n, buf);
        pClose(c);
    }
    memset(buf, 0, sizeof buf); n = 99; r = pCall(NAME2, "call me", 7, buf, sizeof buf, &n, 5000); e = E();
    P("CallNamedPipe                                 %s, %lu bytes \"%s\"\n", okerr(r, e, b1), n, buf);
    P("the answering thread ended                    %s\n", WaitForSingleObject(th, 5000) == WAIT_OBJECT_0 ? "yes" : "NO");
    CloseHandle(th);
    pClose(s);
}

/* ---- 3: a child process ------------------------------------------------------ */
static BOOL ov_read(HANDLE h, void *buf, DWORD cap, DWORD *n)      /* overlapped handle, waited for */
{
    OVERLAPPED o; BOOL r;
    memset(&o, 0, sizeof o); o.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
    *n = 0;
    r = pReadFile(h, buf, cap, n, &o);
    if (!r && E() == ERROR_IO_PENDING) r = pGetOverlappedResult(h, &o, n, TRUE);
    { DWORD e = E(); CloseHandle(o.hEvent); SetLastError(e); }
    return r;
}
static BOOL ov_write(HANDLE h, const void *buf, DWORD len, DWORD *n)
{
    OVERLAPPED o; BOOL r;
    memset(&o, 0, sizeof o); o.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
    *n = 0;
    r = pWriteFile(h, (LPVOID)buf, len, n, &o);
    if (!r && E() == ERROR_IO_PENDING) r = pGetOverlappedResult(h, &o, n, TRUE);
    { DWORD e = E(); CloseHandle(o.hEvent); SetLastError(e); }
    return r;
}
static int child_main(const char *hv)
{
    HANDLE h = (HANDLE)(ULONG_PTR)strtoul(hv, NULL, 16), h2; char buf[128], msg[128]; DWORD n, t;
    t = pGetFileType(h);
    wsprintfA(msg, "child here, file type %lu", t);
    if (!ov_write(h, msg, (DWORD)lstrlenA(msg), &n)) return 11;
    if (!ov_read(h, buf, sizeof buf - 1, &n)) return 12;       /* "dup <hex>": a second pipe end put into this process */
    buf[n] = 0;
    if (strncmp(buf, "dup ", 4)) return 13;
    h2 = (HANDLE)(ULONG_PTR)strtoul(buf + 4, NULL, 16);
    if (!pWriteFile(h2, "through the duplicated end", 26, &n, NULL)) return 14;
    if (!ov_read(h, buf, sizeof buf - 1, &n)) return 15;       /* "die" */
    return 42;                                                 /* no handle is closed: the process just ends */
}
static void t_child(const char *self)
{
    SECURITY_ATTRIBUTES sa; HANDLE s, c, s3, c3, remote = NULL; STARTUPINFOA si; PROCESS_INFORMATION pi; char cmd[2 * MAX_PATH + 64], buf[128], b1[32];
    BOOL r; DWORD n, e, t0, code = 0;
    P("--- a child process ---\n");
    s = pCreateNamedPipe(NAME, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED, PIPE_TYPE_BYTE, 1, 4096, 4096, 0, NULL);
    sa.nLength = sizeof sa; sa.lpSecurityDescriptor = NULL; sa.bInheritHandle = FALSE;
    c = pCreateFile(NAME, GENERIC_READ | GENERIC_WRITE, 0, &sa, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);
    e = E(); P("pipe for the child                            %s\n", okerr(s != INVALID_HANDLE_VALUE && c != INVALID_HANDLE_VALUE, e, b1));
    if (s == INVALID_HANDLE_VALUE || c == INVALID_HANDLE_VALUE) return;
    r = pSetHandleInfo ? pSetHandleInfo(c, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT) : FALSE; e = E();
    P("SetHandleInformation: client end inheritable  %s\n", okerr(r, e, b1));
    wsprintfA(cmd, "\"%s\" /child %lx \"%s\"", self, (DWORD)(ULONG_PTR)c, g_dll);
    memset(&si, 0, sizeof si); si.cb = sizeof si;
    r = CreateProcessA(self, cmd, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi); e = E();
    P("CreateProcess with handle inheritance         %s\n", okerr(r, e, b1));
    if (!r) { pClose(c); pClose(s); return; }
    pClose(c);                                     /* the child's copy is the only one now */
    memset(buf, 0, sizeof buf); r = ov_read(s, buf, sizeof buf - 1, &n); e = E();
    P("the child's first words                       %s, \"%s\"\n", okerr(r, e, b1), buf);

    s3 = pCreateNamedPipe(NAME3, PIPE_ACCESS_INBOUND, PIPE_TYPE_BYTE, 1, 4096, 4096, 0, NULL);
    c3 = pCreateFile(NAME3, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    e = E(); P("a second pipe (server reads only)             %s\n", okerr(s3 != INVALID_HANDLE_VALUE && c3 != INVALID_HANDLE_VALUE, e, b1));
    r = pReadFile(c3, buf, 1, &n, NULL); e = E();
    P("ReadFile on its write-only client end         %s\n", okerr(r, e, b1));
    r = DuplicateHandle(GetCurrentProcess(), c3, pi.hProcess, &remote, 0, FALSE, DUPLICATE_SAME_ACCESS | DUPLICATE_CLOSE_SOURCE); e = E();
    P("DuplicateHandle into the child, source closed %s\n", okerr(r, e, b1));
    wsprintfA(buf, "dup %lx", (DWORD)(ULONG_PTR)remote);
    ov_write(s, buf, (DWORD)lstrlenA(buf), &n);
    memset(buf, 0, sizeof buf); n = 0; r = pReadFile(s3, buf, sizeof buf - 1, &n, NULL); e = E();
    P("what came through the duplicated end          %s, \"%s\"\n", okerr(r, e, b1), buf);

    ov_write(s, "die", 3, &n);
    t0 = GetTickCount();
    r = ov_read(s, buf, sizeof buf - 1, &n); e = E();
    P("ReadFile after the child ended                %s, noticed within 3 s: %s\n", okerr(r, e, b1), GetTickCount() - t0 < 3000 ? "yes" : "NO");
    r = pReadFile(s3, buf, sizeof buf - 1, &n, NULL); e = E();
    P("ReadFile on the second pipe                   %s\n", okerr(r, e, b1));
    WaitForSingleObject(pi.hProcess, 5000); GetExitCodeProcess(pi.hProcess, &code);
    P("the child's exit code                         %lu\n", code);
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    pClose(s3); pClose(s);
}

int main(int argc, char **argv)
{
    char self[MAX_PATH];
    if (argc >= 3 && !strcmp(argv[1], "/child")) {
        if (argc >= 4 && argv[3][0]) { strncpy(g_dll, argv[3], MAX_PATH - 1); g_src = LoadLibraryA(g_dll); }
        bind_all();
        return child_main(argv[2]);
    }
    if (argc < 2) { printf("PITEST output-file [REXSHIM.DLL]\n"); return 2; }
    out = fopen(argv[1], "w");
    if (!out) return 2;
    if (argc >= 3) { strncpy(g_dll, argv[2], MAX_PATH - 1); g_src = LoadLibraryA(g_dll); }
    P("PITEST  host GetVersion=0x%08lx  functions from %s\n", (unsigned long)GetVersion(), g_src ? "the DLL given, else KERNEL32" : (argc >= 3 ? "KERNEL32 (THE DLL DID NOT LOAD)" : "KERNEL32"));
    bind_all();
    if (!pCreatePort || !pGetPacket) { P("no completion ports here: run it with REXSHIM.DLL\n"); fclose(out); return 1; }
    GetModuleFileNameA(NULL, self, sizeof self);
    t_overlapped();
    t_message();
    t_child(self);
    P("done\n");
    fclose(out);
    return 0;
}
