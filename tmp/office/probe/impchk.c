/* impchk.c - IMPCHK FILE : maps a DLL without binding it (DONT_RESOLVE_DLL_REFERENCES) and looks every import up as the loader would */
#include <windows.h>
#include <stdio.h>
#include <string.h>
int main(int c, char **v)
{
    HMODULE m; BYTE *b; DWORD *nt; DWORD rva; int bad = 0, n = 0; char old[MAX_PATH], dir[MAX_PATH], *p;
    if (c < 2) return 2;
    lstrcpyA(dir, v[1]); for (p = dir + lstrlenA(dir); p > dir && *p != '\\'; p--) ; *p = 0; GetCurrentDirectoryA(MAX_PATH, old); SetCurrentDirectoryA(dir);
    m = LoadLibraryExA(v[1], NULL, 1); printf("%s mapped at %lx error %lu\n", v[1], (DWORD)m, m ? 0 : GetLastError()); if (!m) return 1;
    b = (BYTE *)m; nt = (DWORD *)(b + *(DWORD *)(b + 0x3C)); rva = nt[0x80 / 4];
    for (; rva && *(DWORD *)(b + rva + 12); rva += 20) {
        char *dll = (char *)b + *(DWORD *)(b + rva + 12); DWORD *t = (DWORD *)(b + *(DWORD *)(b + rva + 16)); HMODULE d = GetModuleHandleA(dll);
        if (!d) d = LoadLibraryA(dll);
        printf("%s at %lx (thunks %lx)\n", dll, (DWORD)d, (DWORD)((BYTE *)t - b));
        for (; *t; t++) { FARPROC f; n++;
            if (*t & 0x80000000UL) { f = GetProcAddress(d, (LPCSTR)(*t & 0xFFFF)); if (!f) { printf("   no ordinal %lu\n", *t & 0xFFFF); bad++; } }
            else { char *nm = (char *)b + *t + 2; if (*t > 0x10000000UL || IsBadReadPtr(nm, 1)) { printf("   bad thunk %lx\n", *t); bad++; continue; } f = GetProcAddress(d, nm); if (!f) { printf("   not found: %s (hint %u, error %lu)\n", nm, *(WORD *)(nm - 2), GetLastError()); bad++; } } }
    }
    printf("%d imports, %d not found\n", n, bad);
    return bad;
}
