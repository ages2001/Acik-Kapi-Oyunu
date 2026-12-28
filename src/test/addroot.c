/* addroot.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * Puts a certificate (DER file) into this user's store of trusted roots, the
 * way "Install certificate" does, and looks whether it is there afterwards.
 * For test systems whose only way out is a proxy with a root of its own.
 * "addroot FILE.CER"; "addroot -d FILE.CER" takes it out again.  Run it
 * through REXLDR on systems without CRYPT32.  "addroot -m FILE.CER": into the
 * computer's store, which services (SYSTEM) read, too. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef void *HS; typedef struct { DWORD enc; BYTE *p; DWORD n; void *info; HS st; } CTX;
typedef HS (WINAPI *OPN)(ULONG_PTR, LPCSTR); typedef BOOL (WINAPI *ADD)(HS, DWORD, const BYTE *, DWORD, DWORD, const CTX **);
typedef const CTX *(WINAPI *ENU)(HS, const CTX *); typedef BOOL (WINAPI *DEL)(const CTX *); typedef BOOL (WINAPI *CLO)(HS, DWORD);
typedef DWORD (WINAPI *NAM)(const CTX *, DWORD, DWORD, void *, LPSTR, DWORD);
static int g_m;
static HS WINAPI openroot(HMODULE c)
{
    typedef HS (WINAPI *OS)(LPCSTR, DWORD, ULONG_PTR, DWORD, const void *); OS s = (OS)GetProcAddress(c, "CertOpenStore"); OPN o = (OPN)GetProcAddress(c, "CertOpenSystemStoreA");
    if (g_m) return s ? s((LPCSTR)9 /* CERT_STORE_PROV_SYSTEM_A */, 0, 0, 0x20000 /* CERT_SYSTEM_STORE_LOCAL_MACHINE */, "Root") : NULL;
    return o ? o(0, "ROOT") : NULL;
}
static int look(HMODULE c, const BYTE *b, DWORD n, int del)
{
    ENU e = (ENU)GetProcAddress(c, "CertEnumCertificatesInStore"); CLO x = (CLO)GetProcAddress(c, "CertCloseStore"); DEL d = (DEL)GetProcAddress(c, "CertDeleteCertificateFromStore");
    NAM f = (NAM)GetProcAddress(c, "CertGetNameStringA"); HS s = openroot(c); const CTX *p = NULL; int all = 0, hit = 0; char t[200];
    if (!s || !e || !x) { printf("store not opened: %lu\n", GetLastError()); return 0; }
    while ((p = e(s, p)) != NULL) {
        all++;
        if (p->n == n && !memcmp(p->p, b, n)) {
            hit++; t[0] = 0; if (f) f(p, 4 /* CERT_NAME_SIMPLE_DISPLAY_TYPE */, 0, NULL, t, sizeof t); printf("in the store: %s\n", t);
            if (del && d) { printf("taken out: %d\n", d(p)); p = NULL; break; }                      /* (the call frees it) */
        }
    }
    x(s, 0); printf("%d roots, this one %d times\n", all, hit); return hit;
}
int main(int argc, char **argv)
{
    static BYTE b[16384]; DWORD n = 0; HANDLE h; HMODULE c; ADD a; CLO x; HS s; int del = argc > 2 && !strcmp(argv[1], "-d"); if (argc > 2 && !strcmp(argv[1], "-m")) { g_m = 1; argv++; argc--; }
    if (argc < 2) { printf("addroot [-d] FILE.CER\n"); return 1; }
    h = CreateFileA(argv[1 + del], GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE || !ReadFile(h, b, sizeof b, &n, NULL) || !n) { printf("cannot read %s: %lu\n", argv[1 + del], GetLastError()); return 1; }
    if (!(c = LoadLibraryA("CRYPT32.DLL"))) { printf("no CRYPT32: %lu\n", GetLastError()); return 1; }
    if (del) { look(c, b, n, 1); return look(c, b, n, 0) ? 1 : 0; }
    a = (ADD)GetProcAddress(c, "CertAddEncodedCertificateToStore"); x = (CLO)GetProcAddress(c, "CertCloseStore");
    if (!a || !x || !(s = openroot(c))) { printf("no store: %lu\n", GetLastError()); return 1; }
    printf("added: %d", a(s, 1 /* X509_ASN_ENCODING */, b, n, 3 /* CERT_STORE_ADD_REPLACE_EXISTING */, NULL)); printf(" (%lu)\n", GetLastError()); x(s, 0);
    return look(c, b, n, 0) ? 0 : 1;
}
