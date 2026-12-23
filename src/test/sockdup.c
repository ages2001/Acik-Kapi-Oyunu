/* sockdup.c - RetroExtender (REX) by ages2001, GPL-2.0
 * A socket for another process.  "sockdup ADDRESS PORT raw": the handle is
 * duplicated for a child, which uses it with WSOCK32 as it is (can the system
 * do that at all?).  "sockdup ADDRESS PORT": WSADuplicateSocket and WSASocket,
 * as Chrome's browser gives its network process its sockets; the source is
 * closed before the child connects.  "... conn": the parent has connected it
 * already, the child goes on with it.  Run that one through REXLDR on NT 3.1. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <winsock.h>
typedef int (WINAPI *DUP)(SOCKET, DWORD, void *); typedef SOCKET (WINAPI *MKS)(int, int, int, void *, UINT, DWORD);
static int con;
static int talk(SOCKET s, const char *ip, int port)
{
    struct sockaddr_in a; char b[200]; int n, t = 0, l = sizeof t;
    n = getsockopt(s, SOL_SOCKET, SO_TYPE, (char *)&t, &l); printf("  child: getsockopt %d (%d), type %d\n", n, n ? WSAGetLastError() : 0, t);
    memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons((u_short)port); a.sin_addr.s_addr = inet_addr(ip);
    if (con) { n = sizeof a; n = getpeername(s, (struct sockaddr *)&a, &n); printf("  child: getpeername %d, port %d\n", n, ntohs(a.sin_port)); }
    else n = connect(s, (struct sockaddr *)&a, sizeof a); if (!con) printf("  child: connect %d (%d)\n", n, n ? WSAGetLastError() : 0); if (n) return 1;
    lstrcpyA(b, "GET http://example.com/ HTTP/1.0\r\n\r\n"); n = send(s, b, lstrlenA(b), 0); printf("  child: send %d\n", n);
    n = recv(s, b, sizeof b - 1, 0); b[n > 0 ? n : 0] = 0; if (strchr(b, '\r')) *strchr(b, '\r') = 0; printf("  child: recv %d \"%s\"\n", n, b);
    closesocket(s); return n > 0 ? 0 : 1;
}
int main(int argc, char **argv)
{
    WSADATA w; char me[MAX_PATH], c[MAX_PATH + 100]; STARTUPINFOA si; PROCESS_INFORMATION pi; SOCKET s; HANDLE h = NULL, m; BYTE *v; DWORD e = 9; int raw = argc > 3 && !strcmp(argv[3], "raw"), k;
    HMODULE ws = LoadLibraryA("WS2_32.DLL"); DUP dup = ws ? (DUP)GetProcAddress(ws, "WSADuplicateSocketA") : NULL; MKS mk = ws ? (MKS)GetProcAddress(ws, "WSASocketA") : NULL;
    if (argc < 3) return 1;
    k = WSAStartup(0x0101, &w); if (k) { printf("WSAStartup %d\n", k); return 1; }
    if (argc > 4 && !strcmp(argv[3], "child")) {
        if (argv[4][0] == 'r') return talk((SOCKET)strtoul(argv[4] + 1, NULL, 16), argv[1], atoi(argv[2]));
        m = OpenFileMappingA(FILE_MAP_READ, FALSE, "SockDupMap"); v = m ? (BYTE *)MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0) : NULL; if (!v || !mk) { printf("  child: no map or no WSASocket\n"); return 1; }
        con = argv[4][1] == 'c'; while (!v[0]) Sleep(50);                                 /* the parent has closed its own */
        memcpy(c, v + 16, 372); s = mk(-1, -1, -1, c, 0, 1); printf("  child: WSASocket %lx (%d)\n", (DWORD)s, s == INVALID_SOCKET ? WSAGetLastError() : 0);
        return s == INVALID_SOCKET ? 1 : talk(s, argv[1], atoi(argv[2]));
    }
    s = socket(AF_INET, SOCK_STREAM, 0); printf("socket %lx\n", (DWORD)s);
    memset(&si, 0, sizeof si); si.cb = sizeof si; si.dwFlags = STARTF_USESTDHANDLES; si.hStdOutput = si.hStdError = GetStdHandle(STD_OUTPUT_HANDLE); si.hStdInput = GetStdHandle(STD_INPUT_HANDLE); GetModuleFileNameA(NULL, me, sizeof me);
    if (raw) { if (!DuplicateHandle(GetCurrentProcess(), (HANDLE)s, GetCurrentProcess(), &h, 0, TRUE, DUPLICATE_SAME_ACCESS)) { printf("DuplicateHandle: %lu\n", GetLastError()); return 1; } sprintf(c, "\"%s\" %s %s child r%lx", me, argv[1], argv[2], (DWORD)h); closesocket(s); v = NULL; }
    else { if (!dup) { printf("no WSADuplicateSocket\n"); return 1; } m = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 4096, "SockDupMap"); v = (BYTE *)MapViewOfFile(m, FILE_MAP_WRITE, 0, 0, 0); sprintf(c, "\"%s\" %s %s child m%s", me, argv[1], argv[2], argc > 3 ? "c" : ""); }
    if (argc > 3 && !raw) { struct sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons((u_short)atoi(argv[2])); a.sin_addr.s_addr = inet_addr(argv[1]); k = connect(s, (struct sockaddr *)&a, sizeof a); printf("parent: connect %d\n", k); }
    fflush(stdout); if (!CreateProcessA(me, c, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) { printf("no child: %lu\n", GetLastError()); return 1; }
    if (!raw) { k = dup(s, pi.dwProcessId, v + 16); printf("WSADuplicateSocket %d (%d)\n", k, k ? WSAGetLastError() : 0); closesocket(s); fflush(stdout); if (k) { TerminateProcess(pi.hProcess, 1); return 1; } v[0] = 1; }
    WaitForSingleObject(pi.hProcess, 60000); GetExitCodeProcess(pi.hProcess, &e); printf("%s\n", e ? "NOT handed over" : "handed over"); return (int)e;
}
