#include <windows.h>
#include <stdio.h>
typedef HRESULT (WINAPI *PCAC_)(void **, DWORD);
typedef HRESULT (WINAPI *PINST)(void *, DWORD, LPCWSTR, void *);
int main(int c, char **v)
{
    WCHAR w[300], d[300]; HMODULE m; PCAC_ f; void *p = NULL; HRESULT hr; int i;
    GetCurrentDirectoryW(260, d); lstrcpyW(w, d); lstrcatW(w, L"\\fusion.dll");
    m = LoadLibraryW(w); if (!m) { printf("LoadLibraryW error %lu\n", GetLastError()); return 1; }
    f = (PCAC_)(void *)GetProcAddress(m, "CreateAssemblyCache");
    hr = f(&p, 0); printf("CreateAssemblyCache %08lX\n", hr); fflush(stdout);
    if (hr) return 2;
    for (i = 1; i < c; i++) {
        lstrcpyW(w, d); lstrcatW(w, L"\\"); MultiByteToWideChar(0, 0, v[i], -1, w + lstrlenW(w), 60);
        hr = ((PINST)(*(void ***)p)[7])(p, 2, w, NULL); printf("InstallAssembly %s %08lX\n", v[i], hr); fflush(stdout);
    }
    return 0;
}
