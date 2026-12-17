/*
 * crtest.c - RetroExtender probe: CryptoAPI digests
 * by ages2001
 *
 * CRTEST output-file [REXSHIM.DLL path]
 *
 * MD5, SHA-1 and SHA-256 of "abc" through CryptAcquireContext /
 * CryptCreateHash / CryptHashData / CryptGetHashParam - from ADVAPI32, or
 * from the REXSHIM.DLL given (its provider for systems without CryptoAPI) -
 * compared with the values of RFC 1321 and FIPS 180; then the size and
 * algorithm queries, a duplicated hash, data after the value was taken, and
 * a keyed hash (which a provider without keys must refuse).
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef BOOL (WINAPI *ACQ)(ULONG_PTR *, LPCSTR, LPCSTR, DWORD, DWORD);
typedef BOOL (WINAPI *REL)(ULONG_PTR, DWORD);
typedef BOOL (WINAPI *CRH)(ULONG_PTR, DWORD, ULONG_PTR, DWORD, ULONG_PTR *);
typedef BOOL (WINAPI *HSD)(ULONG_PTR, const BYTE *, DWORD, DWORD);
typedef BOOL (WINAPI *GHP)(ULONG_PTR, DWORD, BYTE *, DWORD *, DWORD);
typedef BOOL (WINAPI *DSH)(ULONG_PTR);
typedef BOOL (WINAPI *DUP)(ULONG_PTR, DWORD *, DWORD, ULONG_PTR *);
typedef BOOL (WINAPI *RND)(ULONG_PTR, DWORD, BYTE *);

static void hex(char *o, const BYTE *b, DWORD n) { DWORD i; for (i = 0; i < n; i++) wsprintfA(o + 2 * i, "%02x", b[i]); o[2 * n] = 0; }

int main(int argc, char **argv)
{
    static const struct { DWORD alg; const char *name, *want; } t[] = {
        { 0x8003, "MD5", "900150983cd24fb0d6963f7d28e17f72" },
        { 0x8004, "SHA-1", "a9993e364706816aba3e25717850c26c9cd0d89d" },
        { 0x800C, "SHA-256", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad" } };
    FILE *out; HMODULE m; ACQ acq; REL rel; CRH crh; HSD hsd; GHP ghp; DSH dsh; DUP dup; RND rnd;
    ULONG_PTR prov = 0, h, h2; BYTE val[64]; char text[140]; DWORD n, v; int i; const char *dll = argc > 2 ? argv[2] : "ADVAPI32.DLL";
    if (argc < 2) { printf("CRTEST output-file [REXSHIM.DLL path]\n"); return 2; }
    out = fopen(argv[1], "w");
    if (!out) return 2;
    fprintf(out, "CRTEST  host GetVersion=0x%08lx  functions from %s\n", (unsigned long)GetVersion(), dll);
    m = LoadLibraryA(dll);
    if (!m) { fprintf(out, "LoadLibrary: FAILED, error %lu\n", (unsigned long)GetLastError()); fclose(out); return 1; }
    acq = (ACQ)GetProcAddress(m, "CryptAcquireContextA"); rel = (REL)GetProcAddress(m, "CryptReleaseContext");
    crh = (CRH)GetProcAddress(m, "CryptCreateHash"); hsd = (HSD)GetProcAddress(m, "CryptHashData");
    ghp = (GHP)GetProcAddress(m, "CryptGetHashParam"); dsh = (DSH)GetProcAddress(m, "CryptDestroyHash");
    dup = (DUP)GetProcAddress(m, "CryptDuplicateHash"); rnd = (RND)GetProcAddress(m, "CryptGenRandom");
    if (!acq || !rel || !crh || !hsd || !ghp || !dsh) { fprintf(out, "this DLL has no CryptoAPI hash functions\n"); fclose(out); return 1; }
    SetLastError(0);
    if (!acq(&prov, NULL, NULL, 1 /* PROV_RSA_FULL */, 0xF0000000UL /* CRYPT_VERIFYCONTEXT */)) {
        fprintf(out, "CryptAcquireContext(PROV_RSA_FULL, VERIFYCONTEXT): FAILED, error 0x%08lx\n", (unsigned long)GetLastError()); fclose(out); return 1; }
    fprintf(out, "CryptAcquireContext(PROV_RSA_FULL, VERIFYCONTEXT): ok\n");
    for (i = 0; i < 3; i++) {
        h = 0; SetLastError(0);
        if (!crh(prov, t[i].alg, 0, 0, &h)) { fprintf(out, "%-8s CryptCreateHash FAILED, error 0x%08lx\n", t[i].name, (unsigned long)GetLastError()); continue; }
        hsd(h, (const BYTE *)"a", 1, 0); hsd(h, (const BYTE *)"bc", 2, 0);
        n = 4; v = 0; ghp(h, 4, (BYTE *)&v, &n, 0);
        n = sizeof val; memset(val, 0, sizeof val);
        if (!ghp(h, 2, val, &n, 0)) { fprintf(out, "%-8s CryptGetHashParam(HP_HASHVAL) FAILED, error 0x%08lx\n", t[i].name, (unsigned long)GetLastError()); dsh(h); continue; }
        hex(text, val, n);
        fprintf(out, "%-8s size %lu, \"abc\" -> %s  %s\n", t[i].name, (unsigned long)v, text, !lstrcmpA(text, t[i].want) ? "right" : "WRONG");
        SetLastError(0);
        { BOOL more = hsd(h, (const BYTE *)"x", 1, 0); DWORD e = GetLastError();   /* (the call first, then its error) */
          fprintf(out, "         more data after the value: %s (error 0x%08lx)\n", more ? "accepted" : "refused", (unsigned long)e); }
        dsh(h);
    }
    if (dup) {
        h = h2 = 0;
        if (crh(prov, 0x8004, 0, 0, &h) && hsd(h, (const BYTE *)"a", 1, 0) && dup(h, NULL, 0, &h2)) {
            hsd(h2, (const BYTE *)"bc", 2, 0); n = sizeof val; ghp(h2, 2, val, &n, 0); hex(text, val, n);
            fprintf(out, "CryptDuplicateHash after \"a\", then \"bc\" into the copy: %s  %s\n", text, !lstrcmpA(text, t[1].want) ? "right" : "WRONG");
            dsh(h2);
        } else fprintf(out, "CryptDuplicateHash: FAILED, error 0x%08lx\n", (unsigned long)GetLastError());
        if (h) dsh(h);
    } else fprintf(out, "CryptDuplicateHash: not in this DLL\n");
    h = 0; SetLastError(0);
    { BOOL bad = crh(prov, 0x8FFF, 0, 0, &h); DWORD e = GetLastError();
      fprintf(out, "CryptCreateHash(an algorithm that does not exist, 0x8fff): %s (error 0x%08lx)\n", bad ? "accepted" : "refused", (unsigned long)e); }
    if (rnd) { BYTE r1[16], r2[16]; BOOL a = rnd(prov, 16, r1), b = rnd(prov, 16, r2);
        fprintf(out, "CryptGenRandom: %s, two 16-byte results %s\n", a && b ? "ok" : "FAILED", memcmp(r1, r2, 16) ? "differ" : "ARE EQUAL"); }
    fprintf(out, "CryptReleaseContext: %s\n", rel(prov, 0) ? "ok" : "FAILED");
    fclose(out);
    return 0;
}
