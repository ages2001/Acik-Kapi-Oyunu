/*
 * mspxml.c - RetroExtender: MsiExtractPatchXMLData (src/shim/shimapi172.c)
 * by ages2001
 *
 *   MSPXML REXSHIM.DLL FILE.MSP      prints what the patch applies to
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
int main(int c, char **v)
{
    HMODULE m; UINT (WINAPI *f)(LPCSTR, DWORD, LPSTR, DWORD *), r; DWORD n = 0, k; char *b, *p, few[20];
    if (c < 3) { printf("MSPXML REXSHIM.DLL FILE.MSP\n"); return 2; }
    m = LoadLibraryA(v[1]); f = m ? (UINT (WINAPI *)(LPCSTR, DWORD, LPSTR, DWORD *))GetProcAddress(m, "MsiExtractPatchXMLDataA") : NULL;
    if (!f) { printf("no function in %s, error %lu\n", v[1], GetLastError()); return 1; }
    r = f(v[2], 0, NULL, &n); printf("asked for its length: %u, %lu characters\n", r, n); if (r) return 1;
    k = sizeof few; r = f(v[2], 0, few, &k); printf("too small a buffer: %u (234 is right), %lu wanted, \"%s\"\n", r, k, few);
    b = (char *)GlobalAlloc(GMEM_FIXED, n + 1); k = n + 1; r = f(v[2], 0, b, &k); printf("the text: %u, %lu characters\n", r, k);
    for (p = b; *p; p++) { putchar(*p); if (*p == '>' && p[1] == '<' && (p[2] != '/' || !strncmp(p + 2, "/TargetProduct>", 15))) putchar('\n'); }
    putchar('\n'); return r != 0;
}
