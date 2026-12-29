/* cmpflg.c - CompareString with the flags and languages Visual Basic 6 uses
 * by the Retro Driver Consortium (initial development: ages2001) (RetroExtender test):  CMPFLG [FILE] */
#include <windows.h>
#include <stdio.h>
int main(int c, char **a)
{
    static const LCID L[] = { 0x409, 1, 9, 0x401, 0, 0x400, 0x800, 0x7F, 0x41F }; static const DWORD F[] = { 0, 1, 0x10000, 0x20000, 0x30001, 0x1001, 0x7 }; int i, k, x, y, z;
    typedef int (WINAPI *PA)(LCID, DWORD, LPCSTR, int, LPCSTR, int); PA A = (PA)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "CompareStringA");      /* (NT 3.1 has none: 9) */
    if (c > 1) freopen(a[1], "w", stdout);
    printf("lcid   "); for (k = 0; k < 7; k++) printf("  %8lX", F[k]); printf("\n");
    for (i = 0; i < 9; i++) {
        printf("%05lX  ", L[i]);
        for (k = 0; k < 7; k++) {
            SetLastError(0); x = CompareStringW(L[i], F[k], L"ftp://", -1, L"D:\\KAR", -1); y = CompareStringW(L[i], F[k], L"Abc", 3, L"aBC", 3);
            z = A ? A(L[i], F[k], "Abc", 3, "aBC", 3) : 9; printf("  %d%d%d %4lu", x, y, z, x ? 0 : GetLastError());
        }
        printf("\n");
    }
    return 0;
}
