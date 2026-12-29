/* rtlexp.c - RtlExpandEnvironmentStrings: own environment, a given block, a name that is not there, a small buffer.  GPL-2.0 */
#include <windows.h>
#include <stdio.h>
typedef LONG (WINAPI *P)(PVOID, const WCHAR *, SIZE_T, WCHAR *, SIZE_T, SIZE_T *);
static P f; static void t(PVOID e, const WCHAR *s, SIZE_T cap) { WCHAR d[200]; SIZE_T n = 0; LONG st; memset(d, 0, sizeof d); st = f(e, s, (SIZE_T)lstrlenW(s), d, cap, &n); printf("%08lX %lu \"%ls\"\n", st, (unsigned long)n, st ? L"" : d); }
int main(int c, char **a)
{
    if (c > 1) freopen(a[1], "w", stdout);
    f = (P)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "RtlExpandEnvironmentStrings"); if (!f) f = (P)GetProcAddress(GetModuleHandleA("REXSHIM.DLL"), "RtlExpandEnvironmentStrings"); if (!f) { printf("not there\n"); return 1; }
    SetEnvironmentVariableA("RXT", "value"); t(NULL, L"a%RXT%b", 200); t(NULL, L"%rxt%", 6); t(NULL, L"%rxt%", 5); t(NULL, L"%NOTTHERE% 50%", 200); t((PVOID)L"ONE=1\0TWO=22\0", L"%two%-%ONE%-%RXT%", 200); t(NULL, L"", 1);
    return 0;
}
