/* devtwo.c - two disks opened at once through a tool's own names: does each handle stay with its disk, does one survive the
 * closing of the other?  Reads only.  DEVTWO nameA nameB plainA plainB out.txt    GPL-2.0 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
static HANDLE op(const char *n, DWORD acc) { return CreateFileA(n, acc, 3, NULL, OPEN_EXISTING, 0, NULL); }
static void rd(const char *t, HANDLE h, BYTE *b, const BYTE *want) { DWORD g = 0, e; BOOL ok; memset(b, 0xEE, 512); SetFilePointer(h, 0, NULL, FILE_BEGIN); ok = ReadFile(h, b, 512, &g, NULL); e = GetLastError(); printf("%-34s read %d err %lu %s\n", t, ok, ok ? 0 : e, !ok ? "" : !want ? "" : memcmp(b, want, 512) ? "OTHER DATA" : "right"); fflush(stdout); }
int main(int c, char **a)
{
    BYTE *p = VirtualAlloc(NULL, 4096, MEM_COMMIT, PAGE_READWRITE), *A = p, *B = p + 512, *x = p + 1024; HANDLE h, k, m;
    if (c < 6) return 1; freopen(a[5], "w", stdout);
    h = op(a[3], GENERIC_READ); rd("plain A", h, A, NULL); CloseHandle(h); h = op(a[4], GENERIC_READ); rd("plain B", h, B, NULL); CloseHandle(h);
    h = op(a[1], GENERIC_READ | GENERIC_WRITE); rd("A alone", h, x, A);
    k = op(a[2], GENERIC_READ | GENERIC_WRITE); rd("B, A open", k, x, B); rd("A, B open", h, x, A);
    m = op(a[1], GENERIC_READ | GENERIC_WRITE); rd("A second handle", m, x, A); CloseHandle(m);
    rd("A after its second was closed", h, x, A); rd("B after A's second was closed", k, x, B);
    CloseHandle(k); rd("A after B was closed", h, x, A); CloseHandle(h);
    h = op(a[2], GENERIC_READ | GENERIC_WRITE); rd("B opened again", h, x, B); CloseHandle(h);
    return 0;
}
