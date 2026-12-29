/* devstress.c - opens a raw disk again and again through two names and compares what is read.  Reads only.
 * DEVSTRESS name1 name2 rounds out.txt      GPL-2.0 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define N 8
static DWORD bad[4], nerr, changed;
static void err(int kind, int round, DWORD e, DWORD got) { bad[kind]++; if (nerr < 12) { printf("round %d %s: err %lu got %lu\n", round, kind == 0 ? "open" : kind == 1 ? "geometry" : kind == 2 ? "read" : "data differ", e, got); fflush(stdout); nerr++; } }
int main(int c, char **a)
{
    static const DWORD S[N] = { 0, 63, 64, 1000, 5000, 1850688, 1850689, 1850704 }; BYTE *b1 = VirtualAlloc(NULL, 65536, MEM_COMMIT, PAGE_READWRITE), *b2 = VirtualAlloc(NULL, 65536, MEM_COMMIT, PAGE_READWRITE); int i, k, rounds; DWORD t = GetTickCount(), reads = 0;
    if (c < 5) return 1; freopen(a[4], "w", stdout); rounds = atoi(a[3]);
    for (i = 0; i < rounds; i++) {
        HANDLE h = CreateFileA(a[1], GENERIC_READ | GENERIC_WRITE, 3, NULL, OPEN_EXISTING, 0, NULL), g; BYTE geo[24]; DWORD got;
        if (h == INVALID_HANDLE_VALUE) { err(0, i, GetLastError(), 0); continue; }
        if (!DeviceIoControl(h, 0x70000, NULL, 0, geo, 24, &got, NULL)) err(1, i, GetLastError(), got);
        g = CreateFileA(a[2], GENERIC_READ, 3, NULL, OPEN_EXISTING, 0, NULL);
        for (k = 0; k < N; k++) {
            DWORD len = k & 1 ? 512 : k == 4 ? 65536 : 16384; LARGE_INTEGER at; at.QuadPart = (LONGLONG)S[k] * 512; memset(b1, 0xEE, len); memset(b2, 0xDD, len); reads++;
            SetFilePointer(h, at.LowPart, &at.HighPart, FILE_BEGIN); if (!ReadFile(h, b1, len, &got, NULL)) { err(2, i, GetLastError(), got); continue; }
            at.QuadPart = (LONGLONG)S[k] * 512; SetFilePointer(g, at.LowPart, &at.HighPart, FILE_BEGIN); if (!ReadFile(g, b2, len, &got, NULL)) { printf("other name: err %lu\n", GetLastError()); continue; }
            if (memcmp(b1, b2, len)) {                          /* a disk in use changes between the two: a true difference stays */
                int z, eq = 0; for (z = 0; z < 6 && !eq; z++) { at.QuadPart = (LONGLONG)S[k] * 512; SetFilePointer(h, at.LowPart, &at.HighPart, FILE_BEGIN); ReadFile(h, b1, len, &got, NULL); at.QuadPart = (LONGLONG)S[k] * 512; SetFilePointer(g, at.LowPart, &at.HighPart, FILE_BEGIN); ReadFile(g, b2, len, &got, NULL); eq = !memcmp(b1, b2, len); }
                if (!eq) err(3, i, S[k], len); else changed++;
            }
        }
        CloseHandle(g); CloseHandle(h);
    }
    printf("%d rounds, %lu reads, failed: open %lu, geometry %lu, read %lu, data %lu (changed in between %lu); %lu ms\n", rounds, reads, bad[0], bad[1], bad[2], bad[3], changed, GetTickCount() - t); return 0;
}
