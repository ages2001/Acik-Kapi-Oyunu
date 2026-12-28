/*
 * ucstat.c - stat() of the Universal C Runtime
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * UCSTAT UCRTBASE.DLL PATH... : what _stat64i32, _wstat64i32 and _access say of each path
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef int (__cdecl *ST)(const void *, void *); typedef int (__cdecl *AC)(const char *, int); typedef int *(__cdecl *ER)(void);
int main(int c, char **v)
{
    HMODULE m = c > 1 ? LoadLibraryA(v[1]) : NULL; ST a, w; AC ac; ER er; int i, bad = 0; unsigned char b[128]; WCHAR n[300];
    if (!m) { printf("%s: error %lu\n", c > 1 ? v[1] : "", GetLastError()); return 1; }
    a = (ST)GetProcAddress(m, "_stat64i32"); w = (ST)GetProcAddress(m, "_wstat64i32"); ac = (AC)GetProcAddress(m, "_access"); er = (ER)GetProcAddress(m, "_errno");
    if (!a || !w || !ac || !er) { printf("functions missing\n"); return 1; }
    for (i = 2; i < c; i++) {
        int r, q; unsigned short mode; DWORD e;
        memset(b, 0, sizeof b); SetLastError(0); r = a(v[i], b); e = GetLastError(); mode = *(unsigned short *)(b + 6); q = r ? *er() : 0;
        printf("%s: stat %d mode %o size %ld (errno %d, error %lu)", v[i], r, mode, *(long *)(b + 20), q, e); if (r) bad++;
        MultiByteToWideChar(CP_ACP, 0, v[i], -1, n, 300); memset(b, 0, sizeof b); SetLastError(0); r = w(n, b); printf(", wide %d (error %lu)", r, GetLastError()); if (r) bad++;
        r = ac(v[i], 0); printf(", access %d\n", r); if (r) bad++;
    }
    if (c > 2) {     /* a file that somebody holds for himself alone */
        HANDLE h = CreateFileA(v[c - 1], GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL); int r;
        memset(b, 0, sizeof b); SetLastError(0); r = a(v[c - 1], b);
        printf("%s, held (%s): stat %d size %ld (error %lu)\n", v[c - 1], h == INVALID_HANDLE_VALUE ? "NOT opened" : "opened", r, *(long *)(b + 20), GetLastError());     /* (Windows 9x has no way to open such a file: error 32 there) */
        if (h != INVALID_HANDLE_VALUE) CloseHandle(h); if (r && !(GetVersion() & 0x80000000UL)) bad++;
    }
    printf("%d wrong\n", bad); return bad;
}
