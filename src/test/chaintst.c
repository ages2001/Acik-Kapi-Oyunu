/* chaintst.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * Is a server's certificate good?  Asked as programs do that bring their own
 * TLS (Steam, Qt, Chromium): certificates into a store in memory,
 * CertGetCertificateChain, CertVerifyCertificateChainPolicy(SSL).
 *
 *     CHAINTST HOST LEAF.DER INTER1.DER ...      "-" as HOST: no policy
 *
 * The answers for a good chain: status 0, policy 0; for another host's name
 * policy 800b010f; with a changed byte in the leaf never 0. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <wincrypt.h>
#define G(n) p_##n = (void *)GetProcAddress(c32, #n); if (!p_##n) { printf("no " #n "\n"); return 1; }
static HMODULE c32;
static HCERTSTORE (WINAPI *p_CertOpenStore)(LPCSTR, DWORD, HCRYPTPROV, DWORD, const void *);
static BOOL (WINAPI *p_CertCloseStore)(HCERTSTORE, DWORD);
static PCCERT_CONTEXT (WINAPI *p_CertCreateCertificateContext)(DWORD, const BYTE *, DWORD);
static BOOL (WINAPI *p_CertFreeCertificateContext)(PCCERT_CONTEXT);
static BOOL (WINAPI *p_CertAddCertificateContextToStore)(HCERTSTORE, PCCERT_CONTEXT, DWORD, PCCERT_CONTEXT *);
static DWORD (WINAPI *p_CertGetNameStringA)(PCCERT_CONTEXT, DWORD, DWORD, void *, LPSTR, DWORD);
static BOOL (WINAPI *p_CertGetCertificateChain)(HANDLE, PCCERT_CONTEXT, LPFILETIME, HCERTSTORE, void *, DWORD, LPVOID, void **);
static void (WINAPI *p_CertFreeCertificateChain)(void *);
static BOOL (WINAPI *p_CertVerifyCertificateChainPolicy)(LPCSTR, void *, void *, void *);
typedef struct { DWORD err, info; } TS;
typedef struct { DWORD cb; PCCERT_CONTEXT c; TS t; void *rev, *iss, *app; LPCWSTR x; } EL;
typedef struct { DWORD cb; TS t; DWORD n; EL **e; void *l; BOOL fresh; DWORD secs; } SC;
typedef struct { DWORD cb; TS t; DWORD n; SC **c; DWORD nl; void *lo; BOOL fresh; DWORD secs; } CC;
static BYTE leaf[8192]; static DWORD nleaf;
static DWORD rd(const char *f, BYTE *b, DWORD n) { HANDLE h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); DWORD g = 0; if (h == INVALID_HANDLE_VALUE) { printf("cannot open %s\n", f); return 0; } ReadFile(h, b, n, &g, NULL); CloseHandle(h); return g; }
static void look(const char *what, const char *host, HCERTSTORE s)
{
    struct { DWORD cb; DWORD type; DWORD n; char **ids; DWORD more[8]; } para; CC *ch = NULL; PCCERT_CONTEXT c; DWORD i, t = GetTickCount(); BOOL r; char nm[200]; static WCHAR wh[300];
    struct { DWORD cb, a, f; LPCWSTR host; } ssl; struct { DWORD cb, fl; void *x; } pp; struct { DWORD cb, err; LONG ch, el; void *x; } ps; char *use = "1.3.6.1.5.5.7.3.1";
    printf("- %s\n", what); c = p_CertCreateCertificateContext(1, leaf, nleaf); if (!c) { printf("  no context, error %08lx\n", GetLastError()); return; }
    memset(&para, 0, sizeof para); para.cb = 16; para.n = 1; para.ids = &use;
    r = p_CertGetCertificateChain(NULL, c, NULL, s, &para, 0, NULL, (void **)&ch);
    if (!r || !ch) printf("  CertGetCertificateChain fails, error %08lx\n", GetLastError());
    else {
        printf("  chain status %08lx info %08lx, %lu ms\n", ch->t.err, ch->t.info, GetTickCount() - t);
        for (i = 0; ch->n && i < ch->c[0]->n; i++) { EL *e = ch->c[0]->e[i]; nm[0] = 0; p_CertGetNameStringA(e->c, 4, 0, NULL, nm, sizeof nm); printf("    %-34s status %08lx info %08lx\n", nm, e->t.err, e->t.info); }
        if (host[0] != '-') {
            MultiByteToWideChar(CP_ACP, 0, host, -1, wh, 300); memset(&ssl, 0, sizeof ssl); ssl.cb = sizeof ssl; ssl.a = 2; ssl.host = wh; memset(&pp, 0, sizeof pp); pp.cb = sizeof pp; pp.x = &ssl; memset(&ps, 0, sizeof ps); ps.cb = sizeof ps;
            r = p_CertVerifyCertificateChainPolicy((LPCSTR)4, ch, &pp, &ps); printf("  policy for %s: call %d, error %08lx\n", host, r, ps.err);
        }
        p_CertFreeCertificateChain(ch);
    }
    p_CertFreeCertificateContext(c); fflush(stdout);
}
int main(int ac, char **av)
{
    HCERTSTORE s; PCCERT_CONTEXT c; static BYTE b[8192]; int i; DWORD n;
    if (ac < 3) { printf("CHAINTST HOST LEAF.DER INTER.DER ...\n"); return 1; }
    c32 = LoadLibraryA("CRYPT32.DLL"); if (!c32) { printf("no CRYPT32.DLL\n"); return 1; }
    G(CertOpenStore) G(CertCloseStore) G(CertCreateCertificateContext) G(CertFreeCertificateContext) G(CertAddCertificateContextToStore) G(CertGetNameStringA) G(CertGetCertificateChain) G(CertFreeCertificateChain) G(CertVerifyCertificateChainPolicy)
    nleaf = rd(av[2], leaf, sizeof leaf); s = p_CertOpenStore((LPCSTR)2 /* MEMORY */, 0, 0, 0, NULL); if (!s) { printf("no store, error %08lx\n", GetLastError()); return 1; }
    for (i = 3; i < ac; i++) { n = rd(av[i], b, sizeof b); c = p_CertCreateCertificateContext(1, b, n); if (!c || !p_CertAddCertificateContextToStore(s, c, 4, NULL)) printf("%s not added, error %08lx\n", av[i], GetLastError()); if (c) p_CertFreeCertificateContext(c); }
    look("the chain as it came", av[1], s);
    if (av[1][0] != '-') look("asked for another host", "www.example.org", s);
    leaf[nleaf - 20] ^= 1; look("one byte of the signature changed", av[1], s); leaf[nleaf - 20] ^= 1;
    p_CertCloseStore(s, 0); s = p_CertOpenStore((LPCSTR)2, 0, 0, 0, NULL); look("without the certificates between", av[1], s); p_CertCloseStore(s, 0);
    return 0;
}
