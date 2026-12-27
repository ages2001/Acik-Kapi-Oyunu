/* lentest.c by the Retro Driver Consortium (initial development: ages2001): what the functions that fill a buffer answer when it is too small, exact or missing */
#include <windows.h>
#include <stdio.h>
static FILE *o; static char a[600]; static WCHAR w[600];
#define T(nm, needA, callA, callW) { DWORD k, L = (needA), S[5], r; int i; S[0]=0; S[1]=1; S[2]=L-1; S[3]=L; S[4]=L+1; \
 fprintf(o, "%-26s len %lu\n", nm, L); \
 for (i = 0; i < 5; i++) { DWORD n = S[i]; memset(a, 0x7E, sizeof a); SetLastError(77); r = callA; k = GetLastError(); a[599]=0; fprintf(o, "  A n=%-3lu %-4lu err %-4lu [%.4s|%.6s] ", n, r, k, a, n ? a + n - 1 : ""); \
  memset(w, 0x7E, sizeof w); SetLastError(77); r = callW; k = GetLastError(); fprintf(o, " W %-4lu err %-4lu [%04x %04x]\n", r, k, w[0], n ? w[n-1] : 0); fflush(o); } }
int main(int c, char **v)
{
 o = fopen(c > 1 ? v[1] : "A:\\LN.TXT", "w"); SetEnvironmentVariableA("QQ", "abcdef"); fprintf(o, "version %lx\n", GetVersion());
 T("GetTempPath", GetTempPathA(500, a), GetTempPathA(n, n ? a : NULL), GetTempPathW(n, n ? w : NULL))
 T("GetCurrentDirectory", GetCurrentDirectoryA(500, a), GetCurrentDirectoryA(n, n ? a : NULL), GetCurrentDirectoryW(n, n ? w : NULL))
 T("GetWindowsDirectory", GetWindowsDirectoryA(a, 500), GetWindowsDirectoryA(n ? a : NULL, n), GetWindowsDirectoryW(n ? w : NULL, n))
 T("GetSystemDirectory", GetSystemDirectoryA(a, 500), GetSystemDirectoryA(n ? a : NULL, n), GetSystemDirectoryW(n ? w : NULL, n))
 T("GetEnvironmentVariable", GetEnvironmentVariableA("QQ", a, 500), GetEnvironmentVariableA("QQ", n ? a : NULL, n), GetEnvironmentVariableW(L"QQ", n ? w : NULL, n))
 T("ExpandEnvironmentStrings", ExpandEnvironmentStringsA("x%QQ%y", a, 500) - 1, ExpandEnvironmentStringsA("x%QQ%y", n ? a : NULL, n), ExpandEnvironmentStringsW(L"x%QQ%y", n ? w : NULL, n))
 T("GetFullPathName", GetFullPathNameA("C:\\abc\\..\\de", 500, a, NULL), GetFullPathNameA("C:\\abc\\..\\de", n, n ? a : NULL, NULL), GetFullPathNameW(L"C:\\abc\\..\\de", n, n ? w : NULL, NULL))
 T("SearchPath", SearchPathA(NULL, "kernel32.dll", NULL, 500, a, NULL), SearchPathA(NULL, "kernel32.dll", NULL, n, n ? a : NULL, NULL), SearchPathW(NULL, L"kernel32.dll", NULL, n, n ? w : NULL, NULL))
 T("GetModuleFileName", GetModuleFileNameA(GetModuleHandleA("KERNEL32.DLL"), a, 500), GetModuleFileNameA(GetModuleHandleA("KERNEL32.DLL"), a, n), GetModuleFileNameW(GetModuleHandleA("KERNEL32.DLL"), w, n))
 { DWORD z; T("GetComputerName", (z = 500, GetComputerNameA(a, &z), z), (z = n, GetComputerNameA(a, &z) * 1000 + z), (z = n, GetComputerNameW(w, &z) * 1000 + z)) }
 { DWORD z; T("GetUserName", (z = 500, GetUserNameA(a, &z), z), (z = n, GetUserNameA(a, &z) * 1000 + z), (z = n, GetUserNameW(w, &z) * 1000 + z)) }
 T("GetDriveStrings", GetLogicalDriveStringsA(500, a), GetLogicalDriveStringsA(n, n ? a : NULL), GetLogicalDriveStringsW(n, n ? w : NULL))
 T("GetPrivateProfileString", GetPrivateProfileStringA("QQ", "RR", "default", a, 500, "zz.ini"), GetPrivateProfileStringA("QQ", "RR", "default", a, n, "zz.ini"), GetPrivateProfileStringW(L"QQ", L"RR", L"default", w, n, L"zz.ini"))
 fclose(o); return 0; }
