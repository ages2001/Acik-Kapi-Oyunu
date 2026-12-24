#include <windows.h>
#include <winsock.h>
#include <stdio.h>
/* recv / recvfrom on a datagram socket that is not connected (Winsock 1.1 of NT 3.1) */
int main(void)
{
    WSADATA w; SOCKET u, v; struct sockaddr_in i, f; int n, r, k; char b[100]; fd_set s; struct timeval t; FILE *o = fopen("D:\\JT\\UDPR.TXT", "w"); WSAStartup(0x101, &w);
    for (k = 0; k < 3; k++) {
        u = socket(AF_INET, SOCK_DGRAM, 0); v = socket(AF_INET, SOCK_DGRAM, 0); memset(&i, 0, sizeof i); i.sin_family = AF_INET; bind(u, (struct sockaddr *)&i, sizeof i); n = sizeof i; getsockname(u, (struct sockaddr *)&i, &n); i.sin_addr.s_addr = inet_addr("127.0.0.1");
        r = sendto(v, "ab", 2, 0, (struct sockaddr *)&i, sizeof i); n = sizeof f; r = recvfrom(u, b, 100, 0, (struct sockaddr *)&f, &n); fprintf(o, "%d: got %d from %s:%u; ", k, r, inet_ntoa(f.sin_addr), ntohs(f.sin_port));
        r = sendto(u, "xyz", 3, 0, (struct sockaddr *)&f, sizeof f); FD_ZERO(&s); FD_SET(v, &s); t.tv_sec = 3; t.tv_usec = 0; n = select(0, &s, NULL, NULL, &t); fprintf(o, "answer %d select %d ", r, n);
        if (n == 1) { n = sizeof f; r = k == 0 ? recv(v, b, 100, 0) : k == 1 ? recvfrom(v, b, 100, 0, NULL, NULL) : recvfrom(v, b, 100, 0, (struct sockaddr *)&f, &n); fprintf(o, "%s %d error %d", k == 0 ? "recv" : k == 1 ? "recvfrom without an address" : "recvfrom", r, r < 0 ? WSAGetLastError() : 0); }
        fprintf(o, "\n"); closesocket(u); closesocket(v);
    }
    fclose(o); return 0;
}
