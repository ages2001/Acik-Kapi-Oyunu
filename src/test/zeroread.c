/* zeroread.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * A socket read the way libuv (Node.js, Electron) does it: a WSARecv of no
 * bytes on a completion port says that something is there, then plain reads
 * take it.  A second thread sends 24 MB over 127.0.0.1 in pieces of all sizes,
 * with and without pauses.  All of it has to arrive; a wait of eight seconds
 * with data in the socket is a lost wake-up. */
#include <winsock2.h>
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define ALL 24000000UL
static struct sockaddr_in la; static DWORD volatile sent;
static DWORD WINAPI sender(LPVOID p)
{
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0); static char b[20000]; DWORD x = 12345, n, i; (void)p;
    if (connect(s, (struct sockaddr *)&la, sizeof la)) { printf("connect: %d\n", WSAGetLastError()); return 1; }
    while (sent < ALL) {
        x = x * 1103515245UL + 12345; n = 1 + (x >> 8) % ((x >> 28) < 4 ? 20000 : (x >> 28) < 10 ? 1460 : 40); if (n > ALL - sent) n = ALL - sent;
        for (i = 0; i < n; i++) b[i] = (char)((sent + i) * 7 >> 3);
        for (i = 0; i < n; ) { int r = send(s, b + i, (int)(n - i), 0); if (r <= 0) { printf("send: %d\n", WSAGetLastError()); return 1; } i += (DWORD)r; }
        sent += n; if ((x >> 20 & 63) < 3) Sleep(x >> 24 & 15); else if ((x >> 20 & 63) < 12) Sleep(0);
    }
    closesocket(s); return 0;
}
int main(void)
{
    WSADATA w; SOCKET l, s; HANDLE port; DWORD id, got = 0, bad = 0, waits = 0, n, fl, t0; ULONG_PTR key; OVERLAPPED ov, *p; WSABUF e, d; static char b[65536]; int k = sizeof la, r, end = 0; ULONG one = 1, left;
    WSAStartup(0x202, &w); l = socket(AF_INET, SOCK_STREAM, 0); la.sin_family = AF_INET; la.sin_addr.s_addr = htonl(0x7F000001); bind(l, (struct sockaddr *)&la, sizeof la); listen(l, 1); getsockname(l, (struct sockaddr *)&la, &k);
    t0 = GetTickCount(); CloseHandle(CreateThread(NULL, 0, sender, NULL, 0, &id)); s = accept(l, NULL, NULL); ioctlsocket(s, FIONBIO, &one); port = CreateIoCompletionPort((HANDLE)s, NULL, 7, 0);
    while (!end) {
        memset(&ov, 0, sizeof ov); e.len = 0; e.buf = b; fl = 0; r = WSARecv(s, &e, 1, &n, &fl, &ov, NULL); if (r && WSAGetLastError() != WSA_IO_PENDING) { printf("WSARecv: %d\n", WSAGetLastError()); bad++; break; }
        waits++; p = NULL; if (!GetQueuedCompletionStatus(port, &n, &key, &p, 8000)) { left = 0; ioctlsocket(s, FIONREAD, &left); printf("  after %lu bytes: no answer in 8 s, %lu bytes in the socket, %lu sent, error %lu\n", got, left, sent, GetLastError()); bad++; break; }
        for (;;) {      /* (libuv: goes on while the buffer was filled) */
            DWORD i; d.len = sizeof b; d.buf = b; fl = 0; r = WSARecv(s, &d, 1, &n, &fl, NULL, NULL);
            if (r) { if (WSAGetLastError() != WSAEWOULDBLOCK) { printf("read: %d\n", WSAGetLastError()); bad++; end = 1; } break; }
            if (!n) { end = 1; break; }
            for (i = 0; i < n; i++) if (b[i] != (char)((got + i) * 7 >> 3)) { bad++; printf("  wrong byte at %lu\n", got + i); end = 1; break; }
            got += n; if (n < sizeof b) break;
        }
    }
    printf("%lu bytes of %lu, %lu waits, %lu ms\n", got, (DWORD)ALL, waits, GetTickCount() - t0); if (got != ALL) bad++; printf("%lu wrong\n", bad); fflush(stdout); return (int)bad;
}
