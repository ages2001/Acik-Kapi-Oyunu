/*
 * farres.c - resources of a program too large for the kernel (Google Chrome's downloaded installer), as a data file and by itself
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   FARRES FILE TYPE NAME     the file has been prepared by REXLDR.  Run it through REXLDR (Windows NT 3.1 to 2000).
 */
#include <windows.h>
#include <stdio.h>
int main(int n, char **a)
{
    static const DWORD fl[] = { 0x2, 0x22, 0x60, 0x1 }; int i, bad = 0;
    if (n < 4) return 1;
    for (i = 0; i < 4; i++) {
        HMODULE m = LoadLibraryExA(a[1], NULL, fl[i]); HRSRC r; HGLOBAL g; const BYTE *p; DWORD s, e; char f[MAX_PATH] = "-"; volatile BYTE b;
        printf("flags %02lx: module %08lx (%lu)", fl[i], (long)m, m ? 0 : GetLastError()); if (!m) { printf("\n"); bad++; continue; }
        SetLastError(0); s = GetModuleFileNameA(m, f, MAX_PATH); printf(" name %lu %s (%lu)", s, f, GetLastError());
        r = FindResourceA(m, a[3], a[2]); s = r ? SizeofResource(m, r) : 0; SetLastError(0); g = r ? LoadResource(m, r) : NULL; e = GetLastError(); p = g ? (const BYTE *)LockResource(g) : NULL;
        printf(" resource %08lx size %lu data %08lx (%lu)", (long)r, s, (long)p, e);
        if (p) { b = p[s - 1]; printf(" begins %02x%02x%02x%02x, last %02x", p[0], p[1], p[2], p[3], b); } else bad++;
        printf("\n"); FreeLibrary(m);
    }
    printf("%d wrong\n", bad); return bad;
}
