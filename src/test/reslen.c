/*
 * reslen.c - is SizeofResource the size of the resource?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Every resource of the files named (loaded as programs and as data): the size
 * the function says and the one in the file.  Windows 95 and 98 round it up.
 * RESLEN FILE... > OUT.TXT
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
static int bad, all; static const BYTE *g_base; static HMODULE g_data;            /* the same file as data */
/* the entry of the file for (type, name, language 0 = first), or NULL */
static BOOL CALLBACK name1(HMODULE m, LPCSTR t, LPSTR n, LONG l)
{
    HRSRC r = FindResourceA(m, n, t); HGLOBAL g = r ? LoadResource(m, r) : NULL; const BYTE *d = g ? (const BYTE *)LockResource(g) : NULL; DWORD s = r ? SizeofResource(m, r) : 0;
    const IMAGE_NT_HEADERS *h = (const IMAGE_NT_HEADERS *)(g_base + ((const IMAGE_DOS_HEADER *)g_base)->e_lfanew);
    const DWORD *e = (const DWORD *)(g_base + h->OptionalHeader.DataDirectory[2].VirtualAddress), *z = e + h->OptionalHeader.DataDirectory[2].Size / 4; DWORD real = 0xFFFFFFFFUL;
    for (; e + 4 <= z; e++) if (d && g_base + e[0] == d && !e[3] && e[1] < 0x4000000UL) { real = e[1]; break; }
    all++; if (s != real) { bad++; if (bad < 12) printf("  type %lX name %lX: says %lu, is %lu (handle %p, entry %p)\n", (DWORD)t, (DWORD)n, s, real, (void *)r, (void *)e); }
    if (g_data) {
        HRSRC q = FindResourceA(g_data, n, t); HGLOBAL k = q ? LoadResource(g_data, q) : NULL; const BYTE *b = k ? (const BYTE *)LockResource(k) : NULL; DWORD z2 = q ? SizeofResource(g_data, q) : 0;
        if (!b || z2 != real || memcmp(b, d, real)) { bad++; if (bad < 12) printf("  as data: type %lX name %lX: says %lu, is %lu, %s (handle %p, module %p)\n", (DWORD)t, (DWORD)n, z2, real, !b ? "no bytes" : memcmp(b, d, real) ? "other bytes" : "right bytes", (void *)q, (void *)g_data); }
    }
    return TRUE;
}
static BOOL CALLBACK type1(HMODULE m, LPSTR t, LONG l) { EnumResourceNamesA(m, t, (ENUMRESNAMEPROCA)name1, 0); return TRUE; }
int main(int c, char **v)
{
    int i;
    for (i = 1; i < c; i++) {
        HMODULE m = LoadLibraryA(v[i]); if (!m) { printf("%s: error %lu\n", v[i], GetLastError()); continue; }
        g_data = LoadLibraryExA(v[i], NULL, LOAD_LIBRARY_AS_DATAFILE); g_base = (const BYTE *)m; bad = all = 0; EnumResourceTypesA(m, (ENUMRESTYPEPROCA)type1, 0); printf("%s: %d resources, %d wrong\n", v[i], all, bad);
    }
    return 0;
}
