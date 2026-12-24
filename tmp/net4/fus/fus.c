#include <windows.h>
#include <stdio.h>
typedef HRESULT (WINAPI *PCAC)(void **, DWORD);
int main(int c, char **v)
{
    WCHAR w[300]; HMODULE m; PCAC f; void *p = NULL; HRESULT hr;
    GetCurrentDirectoryW(260, w); lstrcatW(w, L"\\fusion.dll");
    m = LoadLibraryW(w); printf("LoadLibraryW %p error %lu\n", m, GetLastError()); fflush(stdout);
    if (!m) return 1;
    f = (PCAC)(void *)GetProcAddress(m, "CreateAssemblyCache"); printf("GetProcAddress %p error %lu\n", f, GetLastError()); fflush(stdout);
    if (!f) return 2;
    SetLastError(0); hr = f(&p, 0); printf("CreateAssemblyCache %08lX %p error %lu\n", hr, p, GetLastError()); fflush(stdout);
    printf("clr.dll %p, runtime %p\n", GetModuleHandleA("clr.dll"), GetModuleHandleA("msvcr100_clr0400.dll"));
    return 0;
}
