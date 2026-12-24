#include <windows.h>
#include <winsock.h>
#include <stdio.h>
/* how long does a refused connection take on this Winsock 1.1? */
int main(void)
{
    WSADATA w; SOCKET s, l; struct sockaddr_in i; int n, r, k; DWORD t; unsigned short p; FILE *o = fopen("D:\\JT\\REFU.TXT", "w"); u_long one = 1; fd_set wf, xf; struct timeval tv; WSAStartup(0x101, &w);
    l = socket(AF_INET, SOCK_STREAM, 0); memset(&i, 0, sizeof i); i.sin_family = AF_INET; bind(l, (struct sockaddr *)&i, sizeof i); n = sizeof i; getsockname(l, (struct sockaddr *)&i, &n); p = i.sin_port; closesocket(l);
    for (k = 0; k < 4; k++) {
        s = socket(AF_INET, SOCK_STREAM, 0); memset(&i, 0, sizeof i); i.sin_family = AF_INET; i.sin_port = k == 3 ? htons(9) : p; i.sin_addr.s_addr = inet_addr(k == 1 ? "10.0.2.15" : "127.0.0.1");
        if (k == 2) ioctlsocket(s, FIONBIO, &one);
        t = GetTickCount(); r = connect(s, (struct sockaddr *)&i, sizeof i); n = r ? WSAGetLastError() : 0;
        fprintf(o, "%s port %u%s: %d error %d after %lu ms", inet_ntoa(i.sin_addr), ntohs(i.sin_port), k == 2 ? ", non-blocking" : "", r, n, GetTickCount() - t);
        if (k == 2) { FD_ZERO(&wf); FD_ZERO(&xf); FD_SET(s, &wf); FD_SET(s, &xf); tv.tv_sec = 20; tv.tv_usec = 0; r = select(0, NULL, &wf, &xf, &tv); fprintf(o, "; select %d (write %d, except %d) after %lu ms", r, FD_ISSET(s, &wf), FD_ISSET(s, &xf), GetTickCount() - t); n = 4; getsockopt(s, SOL_SOCKET, SO_ERROR, (char *)&r, &n); fprintf(o, " SO_ERROR %d", r); }
        fprintf(o, "\n"); fflush(o); closesocket(s);
    }
    fclose(o); return 0;
}
