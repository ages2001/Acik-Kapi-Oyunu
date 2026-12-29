/* volopen.c - a volume is opened again and again while one of its files is read: does it stand still?
 * VOLOPEN \\.\D: D:\BIGFILE access(hex) seconds [ask [out.txt]]   (ask: its place on the disk each time)   prints to the screen (the volume may hang).  Reads only.   GPL-2.0 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
static volatile LONG reads, opens; static volatile int stop; static char *vol, *big; static DWORD acc; static int ask, bad;
static DWORD WINAPI rd(LPVOID p) { static char b[4][65536]; char *m = b[(int)(DWORD)p]; HANDLE f = CreateFileA(big, GENERIC_READ, 3, NULL, OPEN_EXISTING, 0, NULL); DWORD g; while (!stop) { if (!ReadFile(f, m, 65536, &g, NULL) || g < 65536) SetFilePointer(f, 0, NULL, FILE_BEGIN); reads++; } CloseHandle(f); return 0; }
static DWORD WINAPI op(LPVOID p) { (void)p; while (!stop) { HANDLE h = CreateFileA(vol, acc, 3, NULL, OPEN_EXISTING, 0, NULL); if (h == INVALID_HANDLE_VALUE) { printf("open: error %lu\n", GetLastError()); Sleep(500); } else { BYTE b[64]; DWORD g; if (ask && !DeviceIoControl(h, 0x560000, NULL, 0, b, 64, &g, NULL) && !bad++) printf("extents: error %lu\n", GetLastError()); CloseHandle(h); } opens++; Sleep(20); } return 0; }
int main(int c, char **a)
{
    int i, n, still = 0; LONG r = 0, o = 0; DWORD t; if (c < 5) return 1; vol = a[1]; big = a[2]; acc = strtoul(a[3], NULL, 16); n = atoi(a[4]); ask = c > 5;
    printf("access %08lX: ", acc); fflush(stdout); CreateThread(NULL, 0, rd, (LPVOID)0, 0, &t); CreateThread(NULL, 0, rd, (LPVOID)1, 0, &t); CreateThread(NULL, 0, op, NULL, 0, &t);
    for (i = 0; i < n && still < 20; i++) { Sleep(1000); if (reads == r || opens == o) still++; else still = 0; r = reads; o = opens; }
    printf("%d s, %ld reads, %ld opens: %s\n", i, reads, opens, still >= 20 ? "STANDS STILL" : "runs"); fflush(stdout); if (c > 6) { FILE *t2 = fopen(a[6], "w"); if (t2) { fprintf(t2, "access %08lX: %d s, %ld reads, %ld opens, %d questions failed: %s\n", acc, i, reads, opens, bad, still >= 20 ? "STANDS STILL" : "runs"); fclose(t2); } } stop = 1; Sleep(still >= 20 ? 1 : 1500); return still >= 20;
}
