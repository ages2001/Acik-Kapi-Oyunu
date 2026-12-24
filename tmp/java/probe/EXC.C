/* EXC: how NT 3.1's select tells of a connection that failed: once or as long as it is so? */
#include <winsock.h>
#include <windows.h>
#include <stdio.h>
static FILE *o; static DWORD t0;
static void sel(const char *w, SOCKET s, int ms)
{
    fd_set r, wr, e; struct timeval t; int n, err, l = sizeof err; struct sockaddr_in p; int pl = sizeof p, g;
    FD_ZERO(&r); FD_ZERO(&wr); FD_ZERO(&e); FD_SET(s, &r); FD_SET(s, &wr); FD_SET(s, &e); t.tv_sec = ms / 1000; t.tv_usec = ms % 1000 * 1000;
    n = select(0, &r, &wr, &e, &t); fprintf(o, "%6lu %-28s select %d  read %d write %d except %d", GetTickCount() - t0, w, n, FD_ISSET(s, &r) != 0, FD_ISSET(s, &wr) != 0, FD_ISSET(s, &e) != 0);
    fprintf(o, "\n"); fflush(o); (void)err; (void)l; (void)p; (void)pl; (void)g;
}
static void ask(SOCKET s) { int err = -1, l = sizeof err, g; struct sockaddr_in p; int pl = sizeof p; g = getsockopt(s, SOL_SOCKET, SO_ERROR, (char *)&err, &l); fprintf(o, "       SO_ERROR %d (%d, last %d)", err, g, WSAGetLastError()); g = getpeername(s, (struct sockaddr *)&p, &pl); fprintf(o, "  getpeername %d (last %d)\n", g, WSAGetLastError()); fflush(o); }
int main(int c, char **v)
{
    WSADATA w; SOCKET s; struct sockaddr_in a; u_long on = 1; int i;
    o = fopen(v[1], "w"); WSAStartup(0x101, &w); memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_addr.s_addr = inet_addr("127.0.0.1"); a.sin_port = htons(9977);
    s = socket(AF_INET, SOCK_STREAM, 0); ioctlsocket(s, FIONBIO, &on); t0 = GetTickCount(); i = connect(s, (struct sockaddr *)&a, sizeof a); fprintf(o, "connect %d, %d\n", i, WSAGetLastError()); ask(s);
    sel("at once", s, 0); sel("up to 25 s", s, 25000); sel("again", s, 0); ask(s); sel("again after SO_ERROR", s, 0); sel("again, 2 s", s, 2000); i = connect(s, (struct sockaddr *)&a, sizeof a); fprintf(o, "connect again %d, %d\n", i, WSAGetLastError());
    closesocket(s);
    /* the same with a wait that only asks for write and except, and a second look with except alone */
    s = socket(AF_INET, SOCK_STREAM, 0); ioctlsocket(s, FIONBIO, &on); t0 = GetTickCount(); connect(s, (struct sockaddr *)&a, sizeof a);
    { fd_set e; struct timeval t; int n; FD_ZERO(&e); FD_SET(s, &e); t.tv_sec = 25; t.tv_usec = 0; n = select(0, NULL, NULL, &e, &t); fprintf(o, "%6lu except alone: %d, set %d\n", GetTickCount() - t0, n, FD_ISSET(s, &e) != 0); t.tv_sec = 0; FD_ZERO(&e); FD_SET(s, &e); n = select(0, NULL, NULL, &e, &t); fprintf(o, "%6lu again: %d, set %d\n", GetTickCount() - t0, n, FD_ISSET(s, &e) != 0); ask(s); }
    fprintf(o, "end\n"); fclose(o); WSACleanup(); return 0;
}
