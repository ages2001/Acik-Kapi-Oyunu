#include <windows.h>
#include <stdio.h>
typedef struct { DWORD cb, fl; GUID g; LPCWSTR id, non; } FIR;
typedef HRESULT (WINAPI *PCAC_)(void **, DWORD);
typedef HRESULT (WINAPI *PINST)(void *, DWORD, LPCWSTR, void *);
int main(int c, char **v)
{
    WCHAR w[300], d[300]; HMODULE m; PCAC_ f; void *p = NULL; HRESULT hr; int i; FIR r = { sizeof r, 0, {0x2ec93463,0xb0c3,0x45e1,{0x83,0x64,0x32,0x7e,0x96,0xae,0xa8,0x56}}, L"{3C3901C5-3455-3E0A-A214-0B093A5070A6}", L".NET Framework Redist Setup" };
    GetCurrentDirectoryW(260, d); lstrcpyW(w, d); lstrcatW(w, L"\\fusion.dll");
    m = LoadLibraryW(w); if (!m) { printf("LoadLibraryW error %lu\n", GetLastError()); return 1; }
    f = (PCAC_)(void *)GetProcAddress(m, "CreateAssemblyCache");
    hr = f(&p, 0); printf("CreateAssemblyCache %08lX\n", hr); fflush(stdout);
    if (hr) return 2;
    for (i = 1; i < c; i++) {
        lstrcpyW(w, d); lstrcatW(w, L"\\"); MultiByteToWideChar(0, 0, v[i], -1, w + lstrlenW(w), 60);
        hr = ((PINST)(*(void ***)p)[7])(p, 2, w, &r); printf("InstallAssembly %s %08lX\n", v[i], hr); fflush(stdout);
    }
    return 0;
}
