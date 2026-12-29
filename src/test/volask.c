/* volask.c - what a volume's handle answers, opened for reading and writing and without rights.  VOLASK X: out.txt   Reads only.  GPL-2.0 */
#include <windows.h>
#include <stdio.h>
static void q(HANDLE h, DWORD c, DWORD n) { BYTE b[256]; DWORD g = 0, i; BOOL ok; memset(b, 0, 256); SetLastError(0); ok = DeviceIoControl(h, c, NULL, 0, b, n, &g, NULL); printf("  %06lX %d err %lu got %lu:", c, ok, ok ? 0 : GetLastError(), g); for (i = 0; ok && i < g && i < 40; i++) printf(" %02X", b[i]); printf("\n"); }
int main(int c, char **a)
{
    char n[16]; int k; if (c > 2) freopen(a[2], "w", stdout); wsprintfA(n, "\\\\.\\%c:", a[1][0]);
    for (k = 0; k < 2; k++) {
        HANDLE h = CreateFileA(n, k ? 0 : GENERIC_READ | GENERIC_WRITE, 3, NULL, OPEN_EXISTING, 0, NULL); BYTE b[1024]; DWORD g = 0, p; BOOL ok;
        printf("%s: %d\n", k ? "without rights" : "read and write", h != INVALID_HANDLE_VALUE); q(h, 0x70000, 24); q(h, 0x74004, 32); q(h, 0x7405C, 8); q(h, 0x560000, 32); q(h, 0x2D1080, 12); q(h, 0x70048, 144);
        SetFilePointer(h, 512, NULL, FILE_BEGIN); ok = ReadFile(h, b, 512, &g, NULL); printf("  read at 512: %d err %lu got %lu", ok, ok ? 0 : GetLastError(), g); p = SetFilePointer(h, 0, NULL, FILE_CURRENT); printf(", place now %lu", p);
        SetFilePointer(h, 0, NULL, FILE_BEGIN); ok = ReadFile(h, b, 512, &g, NULL); printf("; read at 0: %d sig %02X%02X\n", ok, b[510], b[511]); printf("  flush %d\n", FlushFileBuffers(h)); CloseHandle(h);
    }
    return 0;
}
