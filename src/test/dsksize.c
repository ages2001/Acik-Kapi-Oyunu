/* dsksize.c - the size of each disk as a program of Windows XP asks for it, and the end of its last partition.  GPL-2.0 */
#include <windows.h>
#include <stdio.h>
int main(int c, char **a)
{
    int i; if (c > 1) freopen(a[1], "w", stdout);
    for (i = 0; i < 4; i++) {
        char n[40]; HANDLE h; LARGE_INTEGER s; BYTE b[4096]; DWORD g = 0; int k; double e = 0; BOOL ok;
        wsprintfA(n, "\\\\.\\PhysicalDrive%d", i); h = CreateFileA(n, GENERIC_READ, 3, NULL, OPEN_EXISTING, 0, NULL); if (h == INVALID_HANDLE_VALUE) continue;
        s.QuadPart = 0; ok = DeviceIoControl(h, 0x7405C, NULL, 0, &s, sizeof s, &g, NULL); printf("disk %d: length info %d, %.0f sectors", i, ok, (double)s.QuadPart / 512);
        ok = DeviceIoControl(h, 0x700A0, NULL, 0, b, sizeof b, &g, NULL); printf("; geometry_ex %d, %.0f sectors", ok, ok ? (double)*(LONGLONG *)(b + 24) / 512 : 0.0);
        if (DeviceIoControl(h, 0x7400C, NULL, 0, b, sizeof b, &g, NULL)) for (k = 0; k < *(int *)b; k++) { LONGLONG *p = (LONGLONG *)(b + 8 + 32 * k); if (b[8 + 32 * k + 24] && (double)(p[0] + p[1]) > e) e = (double)(p[0] + p[1]); }
        printf("; last partition ends at %.0f\n", e / 512); CloseHandle(h);
    }
    return 0;
}
