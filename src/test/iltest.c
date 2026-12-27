/*
 * iltest.c - RetroExtender probe: what InterlockedIncrement and
 *            InterlockedDecrement return
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * ILTEST output-file [s]
 *
 * Counts a variable up from -2 to 3 and down again and prints each returned
 * number beside the variable's value.  With "s" the functions come from
 * REXSHIM.DLL in the probe's folder, otherwise from KERNEL32.  Windows NT 4.0
 * and Windows 98 return the new value; the systems before them only its sign.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef LONG (WINAPI *P_IL)(LONG *);

int main(int argc, char **argv)
{
    FILE *out; HMODULE dll = NULL, k32 = GetModuleHandleA("KERNEL32.DLL"); P_IL inc, dec; LONG v = -2, r; int i, bad = 0; char *p;
    if (argc < 2 || (out = fopen(argv[1], "w")) == NULL) return 2;
    if (argc > 2 && argv[2][0] == 's') {
        char m[MAX_PATH];
        GetModuleFileNameA(NULL, m, sizeof m); p = strrchr(m, '\\'); if (p) lstrcpyA(p + 1, "REXSHIM.DLL");
        dll = LoadLibraryA(m);
    }
    inc = (P_IL)GetProcAddress(dll ? dll : k32, "InterlockedIncrement");
    dec = (P_IL)GetProcAddress(dll ? dll : k32, "InterlockedDecrement");
    fprintf(out, "ILTEST version %08lx %s\n", GetVersion(), dll ? "REXSHIM loaded" : "host KERNEL32");
    if (!inc || !dec) { fprintf(out, "functions not found\n"); fclose(out); return 1; }
    for (i = 0; i < 5; i++) { r = inc(&v); fprintf(out, "increment: variable %ld returned %ld%s\n", v, r, r == v ? "" : "  <- not the new value"); if (r != v) bad++; }
    v = 100000; r = inc(&v); fprintf(out, "increment: variable %ld returned %ld%s\n", v, r, r == v ? "" : "  <- not the new value"); if (r != v) bad++;
    v = 3;
    for (i = 0; i < 5; i++) { r = dec(&v); fprintf(out, "decrement: variable %ld returned %ld%s\n", v, r, r == v ? "" : "  <- not the new value"); if (r != v) bad++; }
    fprintf(out, "%d of 11 results are not the new value\ndone\n", bad);
    fclose(out);
    return 0;
}
