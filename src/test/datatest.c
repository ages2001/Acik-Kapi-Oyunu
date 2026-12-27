/*
 * datatest.c - RetroExtender: DLLs loaded as data files, and loads that fail
 *              (src/core/rexdata.h).  Windows NT 3.1
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   DATATEST REXCORE.DLL FOLDER FILE...
 *
 * Each FILE is loaded with LOAD_LIBRARY_AS_DATAFILE, its resources are looked
 * at and it is freed again (on NT 3.1's FAT give one by its long name, too:
 * D:\O12\Office.en-us\osetupui.dll).  Then a DLL that imports a function nobody has is
 * made in FOLDER (VERSION.DLL of the system with one import's name changed),
 * loaded - which fails - and looked for: it must not stay in the process, a
 * thread started after it must run, and the right file under the same name
 * must load.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static int ok, bad, types, res;
static void is(const char *what, long got, long want) { if (got == want) { ok++; printf("ok   %s\n", what); } else { bad++; printf("FAIL %s: %ld, not %ld\n", what, got, want); } }
static BOOL CALLBACK rn(HMODULE m, LPCSTR t, LPSTR n, LONG l) { HRSRC r = FindResourceA(m, n, t); HGLOBAL g; const BYTE *p; (void)l;
    if (r && (g = LoadResource(m, r)) != NULL && (p = (const BYTE *)LockResource(g)) != NULL) { DWORD s = SizeofResource(m, r); volatile BYTE x = p[0]; x = p[s ? s - 1 : 0]; res++; } else printf("     not found: type %lx name %lx error %lu\n", (DWORD)t, (DWORD)n, GetLastError()); return TRUE; }
static BOOL CALLBACK ty(HMODULE m, LPSTR t, LONG l) { types++; EnumResourceNamesA(m, t, (ENUMRESNAMEPROC)rn, l); return TRUE; }
static DWORD WINAPI th(LPVOID p) { *(int *)p = 1; return 7; }
static int thread(void) { int v = 0; DWORD t, c = 0; HANDLE h = CreateThread(NULL, 0, th, &v, 0, &t); if (!h) return 0; WaitForSingleObject(h, 5000); GetExitCodeThread(h, &c); CloseHandle(h); return v && c == 7; }

int main(int c, char **v)
{
    HMODULE core, m; HMODULE (WINAPI *lx)(LPCSTR, HANDLE, DWORD), (WINAPI *ll)(LPCSTR); BOOL (WINAPI *fr)(HMODULE); int i; char f[MAX_PATH], s[MAX_PATH]; BYTE *b; HANDLE h; DWORD n, k, t;
    if (c < 3) { printf("DATATEST REXCORE.DLL FOLDER FILE...\n"); return 2; }
    core = LoadLibraryA(v[1]); if (!core) { printf("no %s\n", v[1]); return 1; }
    lx = (void *)GetProcAddress(core, "LoadLibraryExA"); ll = (void *)GetProcAddress(core, "LoadLibraryA"); fr = (void *)GetProcAddress(core, "FreeLibrary");
    if (!lx || !ll || !fr) { printf("not REXCORE\n"); return 1; }
    for (i = 3; i < c; i++) {
        types = res = 0; t = GetTickCount(); m = lx(v[i], NULL, 2 /* LOAD_LIBRARY_AS_DATAFILE */);
        printf("%s: %lx, error %lu, %lu ms\n", v[i], (DWORD)m, m ? 0 : GetLastError(), GetTickCount() - t);
        if (!m) { bad++; continue; }
        EnumResourceTypesA(m, (ENUMRESTYPEPROC)ty, 0); printf("     %d types, %d resources\n", types, res);
        is("resources there", res > 0, 1);
        is("freed", fr(m) != 0, 1); is("freed once", fr(m) != 0, 0);
    }
    wsprintfA(f, "%s\\VT.DLL", v[2]); GetSystemDirectoryA(s, MAX_PATH - 14); lstrcatA(s, "\\VERSION.DLL");
    h = CreateFileA(s, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); n = GetFileSize(h, NULL); b = (BYTE *)GlobalAlloc(GMEM_FIXED, n + 1); ReadFile(h, b, n, &k, NULL); CloseHandle(h);
    for (k = 0; k + 12 < n; k++) if (!memcmp(b + k, "CloseHandle", 12)) { b[k] = 'q'; break; }
    is("an import to spoil", k + 12 < n, 1);
    h = CreateFileA(f, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); { DWORD w; WriteFile(h, b, n, &w, NULL); } CloseHandle(h);
    m = ll(f); is("the spoilt DLL does not load", m != NULL, 0);
    is("it is not in the process", GetModuleHandleA("VT.DLL") != NULL, 0);
    is("a thread starts", thread(), 1);
    b[k] = 'C'; if (!DeleteFileA(f)) printf("     DeleteFile: error %lu\n", GetLastError());
    h = CreateFileA(f, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); if (h == INVALID_HANDLE_VALUE) printf("     CreateFile: error %lu\n", GetLastError()); is("its file can be written", h != INVALID_HANDLE_VALUE, 1); { DWORD w; WriteFile(h, b, n, &w, NULL); } CloseHandle(h);
    m = ll(f); is("the right one loads", m != NULL, 1); is("and has its functions", m && GetProcAddress(m, "VerQueryValueA") != NULL, 1); is("a thread starts", thread(), 1);
    if (m) fr(m);
    is("gone", GetModuleHandleA("VT.DLL") != NULL, 0); DeleteFileA(f);
    printf("%d right, %d wrong\n", ok, bad);
    return bad != 0;
}
