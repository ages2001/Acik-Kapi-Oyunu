/* npdead: a pipe whose server end is closed while a client still has its end open */
#include <windows.h>
#include <stdio.h>
typedef struct { LONG st; ULONG info; } IOS;
typedef LONG (NTAPI *NQI)(HANDLE, IOS *, void *, ULONG, ULONG);
#define N "\\\\.\\pipe\\lrpc\\RexDead"
static void tryopen(const char *w)
{
    HANDLE h; DWORD t; BOOL r;
    h = CreateFileA(N, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);
    printf("%s: open %p err %lu\n", w, h, h == INVALID_HANDLE_VALUE ? GetLastError() : 0); if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    t = GetTickCount(); r = WaitNamedPipeA(N, 700); printf("%s: wait 700: %d err %lu, %lu ms\n", w, r, r ? 0 : GetLastError(), GetTickCount() - t);
}
int main(void)
{
    HANDLE s, c, s2; ULONG b[16]; IOS io; NQI q = (NQI)GetProcAddress(GetModuleHandleA("NTDLL"), "NtQueryInformationFile"); LONG r; DWORD n; char x[4];
    tryopen("before");
    s = CreateNamedPipeA(N, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED, PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE, PIPE_UNLIMITED_INSTANCES, 512, 512, 5000, NULL); printf("server %p\n", s);
    c = CreateFileA(N, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL); printf("client %p err %lu\n", c, GetLastError());
    tryopen("connected");
    CloseHandle(s);
    tryopen("server closed");
    r = q(c, &io, b, 40, 24); printf("client state: %08lx type %lu config %lu max %ld cur %ld ... state %lu end %lu\n", r, b[0], b[1], b[2], b[3], b[8], b[9]);
    r = ReadFile(c, x, 1, &n, NULL); printf("read %ld err %lu\n", r, GetLastError());
    tryopen("server closed, client saw it");
    s2 = CreateNamedPipeA(N, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED, PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE, PIPE_UNLIMITED_INSTANCES, 512, 512, 5000, NULL); printf("new server %p err %lu\n", s2, GetLastError());
    tryopen("new server");
    CloseHandle(s2); CloseHandle(c); tryopen("all closed");
    fflush(stdout); ExitProcess(0); return 0;
}
