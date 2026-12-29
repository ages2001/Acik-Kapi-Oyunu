/*
 * lctest.c - load counts of all DLLs while one is loaded and freed again and again
 * by the Retro Driver Consortium (initial development: ages2001) - GPL-2.0
 *
 *   LCTEST FILE.DLL [TIMES]      result: LCTEST.TXT in the current folder
 *   LCTEST /D KEEP.DLL OTHER.DLL NEED.DLL   KEEP and OTHER both need NEED: is it still there for KEEP after OTHER came and went, in each order,
 *                                and after somebody loaded and freed NEED itself?  (Chrome on NT 3.51: VERSION,
 *                                api-ms-win-downlevel-shell32-l1-1-0, SHELL32, through REXLDR)
 *
 * The count of the DLLs the program was started with must not go down from
 * one round to the next: on Windows NT 3.1 KERNEL32's did, by five each time
 * (src/core/rexcore.c, nt31_pin).  -1 = loaded for good.
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { USHORT L, M; WCHAR *B; } US;
typedef struct E { struct E *n, *p; LIST_ENTRY mem, init; void *base; void *entry; ULONG size; US full, name; ULONG flags; USHORT lc, tls; } E;
typedef LONG (WINAPI *NQIP)(HANDLE, ULONG, PVOID, ULONG, PULONG);
static int cnt[400]; static void *bas[400]; static int nm;
static char *peb;

static void look(FILE *f, const char *what)
{
    E *h = (E *)(*(char **)(peb + 0xc) + 0xc), *e; int i;
    fprintf(f, "%s\n", what);
    for (e = h->n; e != h; e = e->n) {
        for (i = 0; i < nm; i++) if (bas[i] == e->base) break;
        if (i == nm) { if (nm == 400) break; bas[nm] = e->base; cnt[nm++] = -9999; }
        if (cnt[i] != (short)e->lc) { fprintf(f, "   %-16ls %p  %d -> %d\n", e->name.B, e->base, cnt[i], (short)e->lc); cnt[i] = (short)e->lc; }
    }
    fflush(f);
}
static int count(HMODULE m) { E *h = (E *)(*(char **)(peb + 0xc) + 0xc), *e; for (e = h->n; m && e != h; e = e->n) if (e->base == (void *)m) return (short)e->lc; return -9999; }
static int needs(FILE *f, char **v)
{
    int k, i, bad = 0; static const char *const t[] = { "KEEP, then OTHER comes and goes", "OTHER, then KEEP, OTHER goes", "NEED, then KEEP, NEED goes", "KEEP, then NEED comes and goes" };
    for (k = 0; k < 4; k++) {
        HMODULE a = NULL, b, n; int c1, ok;
        fprintf(f, "%s:", t[k]);
        for (i = 0; i < 3; i++) {
            if (k == 0) { if (!a) a = LoadLibraryA(v[2]); fprintf(f, " %d", count(GetModuleHandleA(v[4]))); b = LoadLibraryA(v[3]); c1 = count(GetModuleHandleA(v[4])); FreeLibrary(b); }
            else if (k == 3) { if (!a) a = LoadLibraryA(v[2]); fprintf(f, " %d", count(GetModuleHandleA(v[4]))); b = LoadLibraryA(v[4]); c1 = count(b); FreeLibrary(b); }
            else { b = LoadLibraryA(v[k == 1 ? 3 : 4]); fprintf(f, " %d", count(GetModuleHandleA(v[4]))); a = LoadLibraryA(v[2]); c1 = count(GetModuleHandleA(v[4])); FreeLibrary(b); }
            n = GetModuleHandleA(v[4]); ok = a && b && n; fprintf(f, " %d %d%s;", c1, count(n), ok ? "" : " GONE"); if (!ok) { bad++; break; }
            if (k == 1 || k == 2) { FreeLibrary(a); a = NULL; }
        }
        if (a) FreeLibrary(a); n = GetModuleHandleA(v[4]); fprintf(f, "  left %d\n", count(n)); fflush(f);
    }
    fprintf(f, "%d of 4 orders WRONG\n", bad); return bad;
}
int main(int c, char **v)
{
    FILE *f = fopen("LCTEST.TXT", "w"); int i, n = c > 2 ? atoi(v[2]) : 4, k0 = 0, down = 0; HMODULE m; char b[300]; DWORD pbi[6]; ULONG r = 0;
    NQIP q = (NQIP)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQueryInformationProcess");
    if (!f || c < 2 || !q) return 1;
    memset(pbi, 0, sizeof pbi); q((HANDLE)-1, 0, pbi, sizeof pbi, &r); peb = (char *)pbi[1];
    if (!peb) { fprintf(f, "no PEB\n"); fclose(f); return 1; }
    if (!strcmp(v[1], "/D")) { i = c > 4 ? needs(f, v) : 1; fclose(f); return i; }
    look(f, "start");
    for (i = 0; i < n; i++) {
        int j;
        m = LoadLibraryA(v[1]); sprintf(b, "load %d: %p (%lu)", i, (void *)m, GetLastError()); look(f, b);
        FreeLibrary(m); sprintf(b, "free %d", i); look(f, b);
        for (j = 0; j < nm; j++) if (bas[j] == (void *)GetModuleHandleA("KERNEL32.DLL")) { if (i && cnt[j] < k0) down++; k0 = cnt[j]; }
    }
    fprintf(f, "KERNEL32's count went down in %d rounds: %s\n", down, down ? "WRONG" : "right");
    fclose(f); return down != 0;
}
