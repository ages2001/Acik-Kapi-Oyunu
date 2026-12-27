/*
 * cwtest.c - RetroExtender guest probe: is a program whole that is started right after it was written?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *     CWTEST.EXE OUT FILE [ROUNDS]      FILE: a large EXE or DLL to make copies of
 *
 * A copy is written, closed and mapped as an image at once; every page is
 * compared with what was written.  The second half of the rounds flushes the
 * file before it is closed.
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc, char **argv)
{
    FILE *o; HANDLE f, m; BYTE *b, *v; DWORD n, k, t; int i, r, half, s, bad[2], zero[2], runs[2]; char p[MAX_PATH]; IMAGE_NT_HEADERS *nt; IMAGE_SECTION_HEADER *h;
    if (argc < 3 || !(o = fopen(argv[1], "w"))) return 2;
    r = argc > 3 ? atoi(argv[3]) : 60; f = CreateFileA(argv[2], GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); if (f == INVALID_HANDLE_VALUE) { fprintf(o, "no %s\n", argv[2]); return 2; }
    n = GetFileSize(f, NULL); b = malloc(n); ReadFile(f, b, n, &k, NULL); CloseHandle(f); nt = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew); h = (IMAGE_SECTION_HEADER *)((BYTE *)&nt->OptionalHeader + nt->FileHeader.SizeOfOptionalHeader);
    memset(bad, 0, sizeof bad); memset(zero, 0, sizeof zero); memset(runs, 0, sizeof runs); t = GetTickCount();
    for (i = 0; i < 2 * r; i++) {
        half = i >= r; sprintf(p, "CW%d.TMP", i % 7);
        f = CreateFileA(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); if (f == INVALID_HANDLE_VALUE) { fprintf(o, "round %d: %lu\n", i, GetLastError()); continue; }
        for (k = 0; k < n; ) { DWORD w = n - k > 4096 ? 4096 : n - k; WriteFile(f, b + k, w, &w, NULL); k += w; } if (half) FlushFileBuffers(f); CloseHandle(f);
        f = CreateFileA(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); m = CreateFileMappingA(f, NULL, PAGE_READONLY | 0x1000000 /* SEC_IMAGE */, 0, 0, NULL); v = m ? (BYTE *)MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0) : NULL;
        if (!v) { fprintf(o, "round %d: no image, %lu\n", i, GetLastError()); if (m) CloseHandle(m); CloseHandle(f); continue; }
        runs[half]++;
        for (s = 0; s < nt->FileHeader.NumberOfSections; s++) for (k = 0; k + 4096 <= h[s].SizeOfRawData && k + 4096 <= h[s].Misc.VirtualSize; k += 4096) if (memcmp(v + h[s].VirtualAddress + k, b + h[s].PointerToRawData + k, 4096)) {
            DWORD z; const BYTE *q = v + h[s].VirtualAddress + k; for (z = 0; z < 4096 && !q[z]; z++) ; bad[half]++; if (z == 4096) zero[half]++; fprintf(o, "round %d: page %lx %s\n", i, h[s].VirtualAddress + k, z == 4096 ? "is empty" : "differs");
        }
        UnmapViewOfFile(v); CloseHandle(m); CloseHandle(f); fflush(o);
    }
    for (i = 0; i < 7; i++) { sprintf(p, "CW%d.TMP", i); DeleteFileA(p); }
    fprintf(o, "%lu bytes; closed only: %d rounds, %d wrong pages, %d of them empty; flushed: %d rounds, %d wrong, %d empty; %lu ms\n", n, runs[0], bad[0], zero[0], runs[1], bad[1], zero[1], GetTickCount() - t);
    fclose(o); return 0;
}
