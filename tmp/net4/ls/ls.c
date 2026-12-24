#include <windows.h>
#include <stdio.h>
int main(void)
{
    HINSTANCE m = GetModuleHandleA(NULL); LPWSTR p = NULL; WCHAR b[40]; char a[40]; int n; char *pa = NULL; FILE *f = fopen("D:\\LS.TXT", "w");
    SetLastError(0); n = LoadStringW(m, 7, (LPWSTR)&p, 0); fprintf(f, "W, 0: %d ptr %p err %lu first %x\n", n, p, GetLastError(), p && n > 0 ? p[0] : 0);
    n = LoadStringW(m, 7, b, 40); fprintf(f, "W, 40: %d\n", n);
    n = LoadStringW(m, 7, b, 4); fprintf(f, "W, 4: %d last %x\n", n, b[3]);
    n = LoadStringA(m, 7, a, 40); fprintf(f, "A, 40: %d %s\n", n, a);
    memset(a, 'x', 40); n = LoadStringA(m, 7, a, 4); a[8] = 0; fprintf(f, "A, 4: %d %s\n", n, a);
    n = LoadStringA(m, 7, (LPSTR)&pa, 0); fprintf(f, "A, 0: %d\n", n);
    n = LoadStringW(m, 99, b, 40); fprintf(f, "missing: %d err %lu\n", n, GetLastError());
    fclose(f); return 0;
}
