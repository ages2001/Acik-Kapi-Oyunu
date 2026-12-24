#include <windows.h>
#include <richedit.h>
#include <stdio.h>
static DWORD CALLBACK rd(DWORD_PTR c, LPBYTE b, LONG n, LONG *g) { FILE *f = (FILE *)c; *g = (LONG)fread(b, 1, n, f); return 0; }
int main(int c, char **v) { HMODULE m = LoadLibraryA(v[2]); char p[260]; HWND h; EDITSTREAM s; static WCHAR t[200000]; static char u[400000]; FILE *f = fopen(v[1], "rb"); int n; GetModuleFileNameA(m, p, 260); h = CreateWindowExW(0, L"RichEdit20W", L"", WS_POPUP | ES_MULTILINE, 0, 0, 500, 300, 0, 0, 0, 0); printf("%s %p\n", p, (void *)h); SendMessageW(h, EM_LIMITTEXT, 10000000, 0);
 s.dwCookie = (DWORD_PTR)f; s.dwError = 0; s.pfnCallback = rd; n = SendMessageW(h, EM_STREAMIN, SF_RTF, (LPARAM)&s); GetWindowTextW(h, t, 200000); WideCharToMultiByte(CP_UTF8, 0, t, -1, u, 400000, 0, 0); printf("%d err %lu\n%.700s\n", n, s.dwError, u); return 0; }
