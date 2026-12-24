/* memt.c - does memory keep what was written into it?
 *     MEMT.EXE MEGABYTES SECONDS [OUT.TXT]
 * Fills so much memory with numbers made from the address, reads it back again and
 * again, and writes a file beside it (the system's own cache wants pages, too).
 * by ages2001 (RetroExtender test) */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
int main(int ac, char **av)
{
    int mb = atoi(av[1]), i, k, n = 0, bad = 0; DWORD t0 = GetTickCount(), s = (DWORD)atoi(av[2]) * 1000, *p[4096], r = 0, zero = 0; FILE *f = ac > 3 ? fopen(av[3], "w") : stdout, *g; static char b[65536]; MEMORYSTATUS m;
    m.dwLength = sizeof m; GlobalMemoryStatus(&m); fprintf(f, "memory %lu MB, free %lu MB, page file and memory free %lu MB\n", m.dwTotalPhys >> 20, m.dwAvailPhys >> 20, m.dwAvailPageFile >> 20);
    for (i = 0; i < mb; i++) { p[i] = (DWORD *)VirtualAlloc(NULL, 1 << 20, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); if (!p[i]) break; for (k = 0; k < 262144; k++) p[i][k] = (DWORD)&p[i][k] * 2654435761U + 1; n = i + 1; }
    fprintf(f, "%d MB filled after %lu ms\n", n, GetTickCount() - t0); fflush(f);
    while (GetTickCount() - t0 < s) {
        r++; g = fopen("MEMT.TMP", "wb"); if (g) { for (i = 0; i < 160; i++) fwrite(b, 1, sizeof b, g); fclose(g); remove("MEMT.TMP"); }
        for (i = 0; i < n; i++) for (k = 0; k < 262144; k++) if (p[i][k] != (DWORD)&p[i][k] * 2654435761U + 1) { if (bad++ < 40) { fprintf(f, "round %lu: at %08lX there is %08lX instead of %08lX\n", r, (DWORD)&p[i][k], p[i][k], (DWORD)&p[i][k] * 2654435761U + 1); fflush(f); } if (!p[i][k]) zero++; p[i][k] = (DWORD)&p[i][k] * 2654435761U + 1; }
    }
    fprintf(f, "%lu rounds, %d wrong (%lu of them 0)\n", r, bad, zero); fclose(f); return bad != 0;
}
