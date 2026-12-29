/* kdll.c - which MSVCRT.DLL does Windows load when another lies beside the program?  KDLL out.txt    GPL-2.0 */
#include <windows.h>
#include <stdio.h>
int main(int c, char **a)
{
    char n[MAX_PATH] = "", me[MAX_PATH]; HMODULE m = LoadLibraryA("MSVCRT.DLL"); if (c > 1) freopen(a[1], "w", stdout);
    GetModuleFileNameA(m, n, MAX_PATH); GetModuleFileNameA(NULL, me, MAX_PATH); printf("program %s\nMSVCRT.DLL %s\nwcstok_s %s\n", me, n, GetProcAddress(m, "wcstok_s") ? "there" : "not there"); return 0;
}
