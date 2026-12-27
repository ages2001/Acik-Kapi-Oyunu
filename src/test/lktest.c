/*
 * lktest.c - LKTEST.EXE: what the installer-side host checks see (test tool, not shipped)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *     LKTEST <dll> <name> [<name> ...]   GetModuleHandle / system-folder load of
 *                                         <dll>, then GetProcAddress of each name:
 *                                         the address and the module it lies in
 *     LKTEST /RW <file>                   open <file> "rb", then again "r+b" while
 *                                         the first stays open (rexpe's lazy reader
 *                                         and its in-place writers do that)
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    int i;
    if (argc >= 3 && !strcmp(argv[1], "/RW")) {
        FILE *a = fopen(argv[2], "rb"), *b;
        printf("rb: %p (err %lu)\n", (void *)a, GetLastError());
        b = fopen(argv[2], "r+b");
        printf("r+b while open: %p (err %lu)\n", (void *)b, GetLastError());
        if (b) fclose(b);
        if (a) fclose(a);
        b = fopen(argv[2], "r+b");
        printf("r+b alone: %p (err %lu)\n", (void *)b, GetLastError());
        if (b) fclose(b);
        return 0;
    }
    if (argc < 3) { printf("LKTEST <dll> <name>... | LKTEST /RW <file>\n"); return 1; }
    {
        HMODULE g = GetModuleHandleA(argv[1]), m = g;
        char sys[MAX_PATH], p[MAX_PATH], mf[MAX_PATH];
        if (!m) {
            UINT n = GetSystemDirectoryA(sys, MAX_PATH);
            sprintf(p, "%.*s\\%s", (int)n, sys, argv[1]);
            m = LoadLibraryA(p);
            printf("LoadLibrary(%s) = %p (err %lu)\n", p, (void *)m, GetLastError());
        } else printf("GetModuleHandle(%s) = %p\n", argv[1], (void *)g);
        if (!m) return 2;
        mf[0] = 0; GetModuleFileNameA(m, mf, MAX_PATH);
        printf("module file: %s\n", mf);
        for (i = 2; i < argc; i++) {
            FARPROC f; MEMORY_BASIC_INFORMATION mi; char owner[MAX_PATH];
            SetLastError(0);
            f = GetProcAddress(m, argv[i]);
            owner[0] = 0;
            if (f && VirtualQuery((LPCVOID)f, &mi, sizeof mi)) GetModuleFileNameA((HMODULE)mi.AllocationBase, owner, MAX_PATH);
            printf("%-32s %p err %lu %s\n", argv[i], (void *)f, GetLastError(), owner);
        }
    }
    return 0;
}
