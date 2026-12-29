/* shexerr.c - ShellExecuteEx for a file nothing is registered for, and for one that is not there
 * by the Retro Driver Consortium (initial development: ages2001) (RetroExtender test):  SHEXERR [FILE] */
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
static void one(const char *f)
{
    typedef BOOL (WINAPI *P)(SHELLEXECUTEINFOA *); P p = (P)GetProcAddress(LoadLibraryA("SHELL32.DLL"), "ShellExecuteExA"); SHELLEXECUTEINFOA e; BOOL r;
    if (!p) { printf("no ShellExecuteExA\n"); return; }
    memset(&e, 0, sizeof e); e.cbSize = sizeof e; e.fMask = 0x400 /* SEE_MASK_FLAG_NO_UI */; e.lpFile = f; e.nShow = 1; SetLastError(0); r = p(&e);
    printf("%s: %d error %lu hInstApp %d\n", f, r, GetLastError(), (int)(ULONG_PTR)e.hInstApp);
}
int main(int c, char **a)
{
    FILE *f = fopen("SHEXERR.QQQ", "w"); if (f) { fputs("x", f); fclose(f); }
    if (c > 1) freopen(a[1], "w", stdout);
    one("SHEXERR.QQQ"); one("NOTHERE.TXT"); one("C:\\NODIR\\X.EXE"); remove("SHEXERR.QQQ");
    return 0;
}
