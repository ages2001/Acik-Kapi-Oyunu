/* bigmem.c - RetroExtender (REX) by the Retro Driver Consortium, GPL-2.0
 * One block of 512 MB (or argv[1] MB), first reserved, then committed as
 * Chrome's installer does, written and read again: more than memory and paging
 * file give together on many machines.  Run it through REXLDR. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
static void mem(const char *w) { MEMORYSTATUS m; m.dwLength = sizeof m; GlobalMemoryStatus(&m); printf("%s: memory %lu MB, limit %lu MB, left %lu MB\n", w, (DWORD)(m.dwTotalPhys >> 20), (DWORD)(m.dwTotalPageFile >> 20), (DWORD)(m.dwAvailPageFile >> 20)); fflush(stdout); }
int main(int c, char **v)
{
    DWORD mb = c > 1 ? (DWORD)atoi(v[1]) : 512, n = mb << 20, i, bad = 0; BYTE *p, *q;
    mem("before"); p = (BYTE *)VirtualAlloc(NULL, n + 0x10000, MEM_RESERVE, PAGE_READWRITE); if (!p) { printf("no addresses: %lu\n", GetLastError()); return 1; }
    q = (BYTE *)VirtualAlloc(p + 0x4000, n, MEM_COMMIT, PAGE_READWRITE); printf("%lu MB: %s (%lu)\n", mb, q ? "there" : "REFUSED", q ? 0 : GetLastError()); mem("with it"); if (!q) return 1;
    for (i = 0; i < n; i += 4096) *(DWORD *)(q + i) = i ^ 0x5A5A5A5AUL;
    for (i = 0; i < n; i += 4096) if (*(DWORD *)(q + i) != (i ^ 0x5A5A5A5AUL)) bad++;
    printf("%lu pages wrong\n", bad); VirtualFree(p, 0, MEM_RELEASE); mem("after"); return bad != 0;
}
