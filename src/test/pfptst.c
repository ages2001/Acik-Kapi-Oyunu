/* pfptst.c - IsProcessorFeaturePresent as a program gets it (import and GetProcAddress) and as CPUID says it.
 * PFPTST OUT.TXT; by the Retro Driver Consortium (initial development: ages2001) */
#include <windows.h>
#include <stdio.h>
typedef BOOL (WINAPI *P)(DWORD);
int main(int ac, char **av)
{
    static const struct { int n; const char *t; } F[] = { { 2, "CMPXCHG8B" }, { 3, "MMX" }, { 6, "SSE" }, { 8, "RDTSC" }, { 10, "SSE2" }, { 13, "SSE3" }, { 17, "XSAVE" }, { 23, "fastfail" }, { 36, "SSSE3" }, { 37, "SSE4.1" }, { 38, "SSE4.2" }, { 39, "AVX" }, { 40, "AVX2" } };
    FILE *o = fopen(ac > 1 ? av[1] : "C:\\PFP.TXT", "w"); P p = (P)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "IsProcessorFeaturePresent"); int i; DWORD v = GetVersion();
    if (!o) return 99;
    fprintf(o, "Windows %u.%u, function %s\n", LOBYTE(LOWORD(v)), HIBYTE(LOWORD(v)), p ? "there" : "missing");
    if (p) for (i = 0; i < (int)(sizeof F / sizeof F[0]); i++) fprintf(o, "%2d %-10s %s\n", F[i].n, F[i].t, p(F[i].n) ? "yes" : "no");
    fclose(o); return p && p(10) ? 0 : 1;
}
