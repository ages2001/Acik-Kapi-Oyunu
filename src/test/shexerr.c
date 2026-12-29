/* shexerr.c - ShellExecute and ShellExecuteEx for a file nothing is registered for, and for ones that are not there
 * by the Retro Driver Consortium (initial development: ages2001) (RetroExtender test):  SHEXERR [FILE]
 * Windows 95 and later: 0 error 1155 (no program), 0 error 2, 0 error 3 or 2; the last line opens a text that is there: 1 */
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
static void one(const char *f)
{
    typedef BOOL (WINAPI *P)(SHELLEXECUTEINFOA *); HMODULE m = LoadLibraryA("SHELL32.DLL"); P p = (P)GetProcAddress(m, "ShellExecuteExA"); SHELLEXECUTEINFOA e; BOOL r; HINSTANCE i; WCHAR w[260];
    if (p) {
        memset(&e, 0, sizeof e); e.cbSize = sizeof e; e.fMask = 0x400 /* SEE_MASK_FLAG_NO_UI */; e.lpFile = f; e.nShow = 1; SetLastError(0); r = p(&e);
        printf("%-22s Ex %d error %lu hInstApp %d", f, r, r ? 0 : GetLastError(), (int)(ULONG_PTR)e.hInstApp > 32 ? 42 : (int)(ULONG_PTR)e.hInstApp);
    } else printf("%-22s no ShellExecuteExA", f);
    i = ShellExecuteA(NULL, NULL, f, NULL, NULL, 1); printf("  A %d", (int)(ULONG_PTR)i > 32 ? 42 : (int)(ULONG_PTR)i);
    MultiByteToWideChar(CP_ACP, 0, f, -1, w, 260); i = ShellExecuteW(NULL, NULL, w, NULL, NULL, 1); printf("  W %d\n", (int)(ULONG_PTR)i > 32 ? 42 : (int)(ULONG_PTR)i); fflush(stdout);
}
int main(int c, char **a)
{
    FILE *f = fopen("SHEXERR.QQQ", "w"); if (f) { fputs("x", f); fclose(f); } f = fopen("SHEXERR.TXT", "w"); if (f) { fputs("SHEXERR: this text is there", f); fclose(f); }
    if (c > 1) freopen(a[1], "w", stdout);
    one("SHEXERR.QQQ"); one("NOTHERE.TXT"); one("C:\\NODIR\\X.TXT"); one("C:\\NODIR\\X.EXE"); one("SHEXERR.TXT"); remove("SHEXERR.QQQ"); printf("end\n");
    return 0;
}
