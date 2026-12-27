/*
 * sxstest.c - SXSTEST.EXE: installs side-by-side assemblies the way Windows
 *             Installer does (IAssemblyCache of SXS.DLL)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   SXSTEST MANIFEST...    each manifest with the files beside it; says what
 *                          InstallAssembly answers and whether the store,
 *                          <Windows>\winsxs, has the manifest or the policy
 */
#define COBJMACROS
#include <windows.h>
#include <ole2.h>
#include <stdio.h>

typedef struct AC AC;                                  /* IAssemblyCache */
typedef struct { HRESULT (STDMETHODCALLTYPE *QueryInterface)(AC *, REFIID, void **); ULONG (STDMETHODCALLTYPE *AddRef)(AC *); ULONG (STDMETHODCALLTYPE *Release)(AC *);
    HRESULT (STDMETHODCALLTYPE *Uninstall)(AC *, DWORD, LPCWSTR, const void *, ULONG *); HRESULT (STDMETHODCALLTYPE *Query)(AC *, DWORD, LPCWSTR, void *);
    HRESULT (STDMETHODCALLTYPE *CreateItem)(AC *, DWORD, void *, void **, LPCWSTR); HRESULT (STDMETHODCALLTYPE *Reserved)(AC *, IUnknown **); HRESULT (STDMETHODCALLTYPE *Install)(AC *, DWORD, LPCWSTR, const void *); } ACV;
struct AC { const ACV *v; };

static void list(const char *dir, int depth)
{
    WIN32_FIND_DATAA f; char p[MAX_PATH * 2]; HANDLE h;
    sprintf(p, "%s\\*.*", dir); h = FindFirstFileA(p, &f);
    if (h == INVALID_HANDLE_VALUE) { printf("%*s(nothing in %s)\n", depth * 2, "", dir); return; }
    do {
        if (f.cFileName[0] == '.') continue;
        printf("%*s%s%s %lu\n", depth * 2, "", f.cFileName, f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ? "\\" : "", f.nFileSizeLow);
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY && depth < 4) { sprintf(p, "%s\\%s", dir, f.cFileName); list(p, depth + 1); }
    } while (FindNextFileA(h, &f));
    FindClose(h);
}
int main(int c, char **v)
{
    HMODULE m = LoadLibraryA("SXS.DLL"); HRESULT (WINAPI *cac)(AC **, DWORD), hr; AC *a = NULL; int i, bad = 0; char w[MAX_PATH];
    if (!m || (cac = (HRESULT (WINAPI *)(AC **, DWORD))GetProcAddress(m, "CreateAssemblyCache")) == NULL) { printf("no SXS.DLL, error %lu\n", GetLastError()); return 1; }
    hr = cac(&a, 0); printf("CreateAssemblyCache %08lx\n", hr); if (hr) return 1;
    for (i = 1; i < c; i++) { WCHAR f[MAX_PATH]; MultiByteToWideChar(CP_ACP, 0, v[i], -1, f, MAX_PATH); hr = a->v->Install(a, 0, f, NULL); printf("%s: %08lx\n", v[i], hr); if (hr) bad++; }
    a->v->Release(a);
    GetWindowsDirectoryA(w, MAX_PATH); lstrcatA(w, "\\winsxs"); printf("%s\n", w); list(w, 1);
    printf("%d of %d installed\n", c - 1 - bad, c - 1);
    return bad;
}
