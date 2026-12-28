/*
 * spthtst.c - SearchPathW asked for the length first (no buffer), as Mozilla's DLL blocklist does,
 *             and what kernel32 gives ntdll!LdrLoadDll as the search path
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * SPTHTST OUT.TXT
 */
#include <windows.h>
#include <stdio.h>
static FILE *o; static int bad;
static void one(const char *what, LPCWSTR path, LPCWSTR file)
{
    WCHAR b[MAX_PATH]; DWORD a, r, e; SetLastError(0); a = SearchPathW(path, file, L".dll", 0, NULL, NULL); e = GetLastError(); b[0] = 0; r = SearchPathW(path, file, L".dll", MAX_PATH, b, NULL);
    if (!a || !r || a != r + 1) bad++;
    fprintf(o, "%s: asked for the length %lu (error %lu), found %lu %ls  %s\n", what, a, e, r, b, !a || !r || a != r + 1 ? "WRONG" : "ok");
}
static BYTE *at; static BYTE old[5]; static WCHAR seen[4096]; static WCHAR nm[260]; static DWORD fl; static int calls, isptr;
typedef struct { USHORT n, m; WCHAR *s; } US;
typedef LONG (WINAPI *LLD)(LPCWSTR, ULONG *, US *, HMODULE *);
static LONG WINAPI my(LPCWSTR path, ULONG *f, US *n, HMODULE *h)
{
    LONG r; DWORD w; HANDLE p = GetCurrentProcess(); BYTE nw[5];
    memcpy(nw, at, 5); WriteProcessMemory(p, at, old, 5, &w); FlushInstructionCache(p, at, 5);
    if (!calls++) { int i; isptr = !IsBadReadPtr(path, 2); if (isptr) for (i = 0; i < 4095 && path[i]; i++) seen[i] = path[i]; for (i = 0; i < 259 && i < n->n / 2; i++) nm[i] = n->s[i]; fl = f ? *f : 0xFFFFFFFF; }
    r = ((LLD)at)(path, f, n, h); WriteProcessMemory(p, at, nw, 5, &w); return r;
}
static void hooked(const char *what, LPCWSTR dll, DWORD flags)
{
    DWORD w; BYTE nw[5]; HMODULE h; DWORD e; at = (BYTE *)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "LdrLoadDll"); if (!at) { fprintf(o, "%s: no LdrLoadDll\n", what); return; }
    calls = 0; memset(seen, 0, sizeof seen); memset(nm, 0, sizeof nm); memcpy(old, at, 5); nw[0] = 0xE9; *(DWORD *)(nw + 1) = (DWORD)(ULONG_PTR)my - (DWORD)(ULONG_PTR)at - 5;
    WriteProcessMemory(GetCurrentProcess(), at, nw, 5, &w); SetLastError(0); h = LoadLibraryExW(dll, NULL, flags); e = GetLastError(); WriteProcessMemory(GetCurrentProcess(), at, old, 5, &w);
    fprintf(o, "%s: module %p error %lu, LdrLoadDll %d times, name \"%ls\", flags %lx, path %s\"%ls\"\n", what, (void *)h, e, calls, nm, fl, isptr ? "" : "(no pointer) ", seen);
    if (calls) one("  with that path", isptr ? seen : NULL, nm);
}
int main(int c, char **v)
{
    o = c > 1 ? fopen(v[1], "w") : stdout; if (!o) return 2;
    one("no path, USER32.dll", NULL, L"USER32.dll"); one("no path, USER32", NULL, L"USER32"); { WCHAR d[MAX_PATH + 8]; GetSystemDirectoryW(d, MAX_PATH); lstrcatW(d, L";C:\\"); one("system folder, USER32.dll", d, L"USER32.dll"); }
    hooked("LoadLibraryW(USER32.dll)", L"USER32.dll", 0); hooked("LoadLibraryExW(WINMM.dll, 0)", L"WINMM.dll", 0); hooked("LoadLibraryExW(WINMM.dll, system32 only)", L"WINMM.dll", 0x800);
    fprintf(o, "%d wrong\n", bad); if (o != stdout) fclose(o); return bad != 0;
}
