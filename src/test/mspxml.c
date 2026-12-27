/*
 * mspxml.c - RetroExtender: MsiExtractPatchXMLData (src/shim/shimapi172.c)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   MSPXML REXSHIM.DLL FILE.MSP      prints what the patch applies to
 *   MSPXML REXSHIM.DLL FILE.MSP[;FILE.MSP] {PRODUCT}
 *                                    the files of an installed product it brings
 *                                    (MsiGetPatchFileList)
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
int main(int c, char **v)
{
    HMODULE m; UINT (WINAPI *f)(LPCSTR, DWORD, LPSTR, DWORD *), r; DWORD n = 0, k; char *b, *p, few[20];
    if (c < 3) { printf("MSPXML REXSHIM.DLL FILE.MSP\n"); return 2; }
    if (c > 3) {
        typedef unsigned long MH; UINT (WINAPI *g)(LPCSTR, LPCSTR, DWORD *, MH **); UINT (WINAPI *str)(MH, UINT, LPSTR, DWORD *), (WINAPI *cl)(MH); MH *h = NULL; HMODULE q = LoadLibraryA("MSI.DLL");
        m = LoadLibraryA(v[1]); g = m ? (UINT (WINAPI *)(LPCSTR, LPCSTR, DWORD *, MH **))GetProcAddress(m, "MsiGetPatchFileListA") : NULL; str = (UINT (WINAPI *)(MH, UINT, LPSTR, DWORD *))GetProcAddress(q, "MsiRecordGetStringA"); cl = (UINT (WINAPI *)(MH))GetProcAddress(q, "MsiCloseHandle");
        if (!g || !str || !cl) { printf("no function in %s, error %lu\n", v[1], GetLastError()); return 1; }
        k = GetTickCount(); r = g(v[3], v[2], &n, &h); printf("%u, %lu files, %lu ms\n", r, n, GetTickCount() - k);
        for (k = 0; k < n; k++) { char t[600]; DWORD z = sizeof t; t[0] = 0; str(h[k], 0, t, &z); if (k < 40 || k + 5 > n) printf("  %s%s\n", t, GetFileAttributesA(t) == 0xFFFFFFFFUL ? "   (not there)" : ""); cl(h[k]); }
        if (h) LocalFree(h);
        return r != 0;
    }
    m = LoadLibraryA(v[1]); f = m ? (UINT (WINAPI *)(LPCSTR, DWORD, LPSTR, DWORD *))GetProcAddress(m, "MsiExtractPatchXMLDataA") : NULL;
    if (!f) { printf("no function in %s, error %lu\n", v[1], GetLastError()); return 1; }
    r = f(v[2], 0, NULL, &n); printf("asked for its length: %u, %lu characters\n", r, n); if (r) return 1;
    k = sizeof few; r = f(v[2], 0, few, &k); printf("too small a buffer: %u (234 is right), %lu wanted, \"%s\"\n", r, k, few);
    b = (char *)GlobalAlloc(GMEM_FIXED, n + 1); k = n + 1; r = f(v[2], 0, b, &k); printf("the text: %u, %lu characters\n", r, k);
    for (p = b; *p; p++) { putchar(*p); if (*p == '>' && p[1] == '<' && (p[2] != '/' || !strncmp(p + 2, "/TargetProduct>", 15))) putchar('\n'); }
    putchar('\n'); return r != 0;
}
