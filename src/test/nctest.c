/*
 * nctest.c - guest probe: certificates, SChannel, URLMON and cryptography the way programs call them
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   NCTEST OUT [-d DLL] [-p HOST:PORT] [-s HOST]... [-u URL]... [-v FILE]... [-l]
 *
 *     OUT           report file
 *     -d DLL        take every function from this DLL (REXNET.DLL) instead of CRYPT32, SECUR32, ...
 *     -p HOST:PORT  the proxy for -s (a CONNECT of the probe's own)
 *     -s HOST       TLS to HOST:443 through SSPI: the handshake with SChannel's own certificate
 *                   check, one page, what the connection is
 *     -u URL        URLDownloadToFile, URLOpenBlockingStream (the user's proxy settings)
 *     -v FILE       WinVerifyTrust: is the file's signature good?
 *     -l            the local checks: root store, PFX files, signatures, messages, CryptoAPI,
 *                   CNG, CryptProtectData, base64
 *
 * Functions are found at run time, so the probe loads on every system.
 */
#define SECURITY_WIN32
#include <winsock2.h>
#include <windows.h>
#include <wincrypt.h>
#include <security.h>
#include <schannel.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ncpfx.h"

static FILE *out; static int bad, good; static const char *g_dll;
static void say(const char *f, ...)
{
    char b[2200]; va_list a;
    va_start(a, f); vsprintf(b, f, a); va_end(a);
    fputs(b, stdout); if (out) { fputs(b, out); fflush(out); }
}
static void check(int ok, const char *f, ...)
{
    char b[1000]; DWORD e = GetLastError(); va_list a;
    va_start(a, f); vsprintf(b, f, a); va_end(a);
    if (ok) good++; else bad++;
    if (ok) say("ok     %s\n", b); else say("FAILED %s (error %lu, %08lx)\n", b, e, e);
}
static FARPROC fn(const char *dll, const char *name)
{
    HMODULE m = LoadLibraryA(g_dll ? g_dll : dll); FARPROC f = m ? GetProcAddress(m, name) : NULL;
    if (!f) say("  (%s!%s not found, error %lu)\n", g_dll ? g_dll : dll, name, GetLastError());
    return f;
}
#define C32(ret, name, args) typedef ret (WINAPI *P_##name) args; static P_##name p_##name;
#define GET(dll, name) (p_##name = (P_##name)fn(dll, #name))

/* ---- certificates --------------------------------------------------------- */
C32(HCERTSTORE, CertOpenSystemStoreA, (ULONG_PTR, LPCSTR))
C32(PCCERT_CONTEXT, CertEnumCertificatesInStore, (HCERTSTORE, PCCERT_CONTEXT))
C32(BOOL, CertCloseStore, (HCERTSTORE, DWORD))
C32(DWORD, CertGetNameStringA, (PCCERT_CONTEXT, DWORD, DWORD, void *, LPSTR, DWORD))
C32(HCERTSTORE, PFXImportCertStore, (CRYPT_DATA_BLOB *, LPCWSTR, DWORD))
C32(BOOL, CryptAcquireCertificatePrivateKey, (PCCERT_CONTEXT, DWORD, void *, HCRYPTPROV *, DWORD *, BOOL *))
C32(BOOL, CryptImportPublicKeyInfo, (HCRYPTPROV, DWORD, void *, HCRYPTKEY *))
C32(BOOL, CertFreeCertificateContext, (PCCERT_CONTEXT))
C32(BOOL, CryptStringToBinaryA, (LPCSTR, DWORD, DWORD, BYTE *, DWORD *, DWORD *, DWORD *))
C32(BOOL, CryptBinaryToStringA, (const BYTE *, DWORD, DWORD, LPSTR, DWORD *))
C32(BOOL, CryptProtectData, (DATA_BLOB *, LPCWSTR, DATA_BLOB *, PVOID, void *, DWORD, DATA_BLOB *))
C32(BOOL, CryptUnprotectData, (DATA_BLOB *, LPWSTR *, DATA_BLOB *, PVOID, void *, DWORD, DATA_BLOB *))
C32(BOOL, CryptSignMessage, (void *, BOOL, DWORD, const BYTE **, DWORD *, BYTE *, DWORD *))
C32(BOOL, CryptVerifyMessageSignature, (void *, DWORD, const BYTE *, DWORD, BYTE *, DWORD *, PCCERT_CONTEXT *))
C32(BOOL, CertGetCertificateChain, (void *, PCCERT_CONTEXT, LPFILETIME, HCERTSTORE, void *, DWORD, LPVOID, void **))
C32(void, CertFreeCertificateChain, (void *))
/* CryptoAPI */
C32(BOOL, CryptAcquireContextA, (HCRYPTPROV *, LPCSTR, LPCSTR, DWORD, DWORD))
C32(BOOL, CryptReleaseContext, (HCRYPTPROV, DWORD))
C32(BOOL, CryptGenKey, (HCRYPTPROV, DWORD, DWORD, HCRYPTKEY *))
C32(BOOL, CryptCreateHash, (HCRYPTPROV, DWORD, HCRYPTKEY, DWORD, HCRYPTHASH *))
C32(BOOL, CryptHashData, (HCRYPTHASH, const BYTE *, DWORD, DWORD))
C32(BOOL, CryptDestroyHash, (HCRYPTHASH))
C32(BOOL, CryptSignHashA, (HCRYPTHASH, DWORD, LPCSTR, DWORD, BYTE *, DWORD *))
C32(BOOL, CryptVerifySignatureA, (HCRYPTHASH, const BYTE *, DWORD, HCRYPTKEY, LPCSTR, DWORD))
C32(BOOL, CryptDeriveKey, (HCRYPTPROV, DWORD, HCRYPTHASH, DWORD, HCRYPTKEY *))
C32(BOOL, CryptEncrypt, (HCRYPTKEY, HCRYPTHASH, BOOL, DWORD, BYTE *, DWORD *, DWORD))
C32(BOOL, CryptDecrypt, (HCRYPTKEY, HCRYPTHASH, BOOL, DWORD, BYTE *, DWORD *))
C32(BOOL, CryptDestroyKey, (HCRYPTKEY))
/* CNG */
C32(LONG, BCryptOpenAlgorithmProvider, (PVOID *, LPCWSTR, LPCWSTR, DWORD))
C32(LONG, BCryptCloseAlgorithmProvider, (PVOID, DWORD))
C32(LONG, BCryptSetProperty, (PVOID, LPCWSTR, BYTE *, DWORD, DWORD))
C32(LONG, BCryptGenerateSymmetricKey, (PVOID, PVOID *, BYTE *, DWORD, BYTE *, DWORD, DWORD))
C32(LONG, BCryptEncrypt, (PVOID, BYTE *, DWORD, void *, BYTE *, DWORD, BYTE *, DWORD, DWORD *, DWORD))
C32(LONG, BCryptDecrypt, (PVOID, BYTE *, DWORD, void *, BYTE *, DWORD, BYTE *, DWORD, DWORD *, DWORD))
C32(LONG, BCryptCreateHash, (PVOID, PVOID *, BYTE *, DWORD, BYTE *, DWORD, DWORD))
C32(LONG, BCryptHashData, (PVOID, BYTE *, DWORD, DWORD))
C32(LONG, BCryptFinishHash, (PVOID, BYTE *, DWORD, DWORD))
C32(LONG, BCryptDestroyHash, (PVOID))
C32(LONG, BCryptGenerateKeyPair, (PVOID, PVOID *, DWORD, DWORD))
C32(LONG, BCryptFinalizeKeyPair, (PVOID, DWORD))
C32(LONG, BCryptSignHash, (PVOID, void *, BYTE *, DWORD, BYTE *, DWORD, DWORD *, DWORD))
C32(LONG, BCryptVerifySignature, (PVOID, void *, BYTE *, DWORD, BYTE *, DWORD, DWORD))
C32(LONG, BCryptDestroyKey, (PVOID))

static void hex(char *o, const BYTE *b, DWORD n) { DWORD i; for (i = 0; i < n; i++) sprintf(o + 2 * i, "%02x", b[i]); o[2 * n] = 0; }
static WCHAR *wide(const char *a) { static WCHAR w[8][400]; static int i; WCHAR *p = w[i = (i + 1) & 7]; MultiByteToWideChar(CP_ACP, 0, a, -1, p, 400); return p; }

static void pfx(const char *what, const BYTE *d, DWORD n)
{
    CRYPT_DATA_BLOB b; HCERTSTORE s; PCCERT_CONTEXT c; HCRYPTPROV p = 0; HCRYPTKEY k = 0; HCRYPTHASH h = 0; DWORD spec = 0, sl = 512; BOOL fr = FALSE, r; char name[200]; BYTE sig[512];
    b.cbData = n; b.pbData = (BYTE *)d;
    s = p_PFXImportCertStore(&b, L"wrong", 0); check(!s, "%s: a wrong password is refused, error %lu", what, GetLastError());
    s = p_PFXImportCertStore(&b, L"rex", 1 /* CRYPT_EXPORTABLE */); check(s != NULL, "%s: PFXImportCertStore", what);
    if (!s) return;
    c = p_CertEnumCertificatesInStore(s, NULL); name[0] = 0;
    if (c) p_CertGetNameStringA(c, 4 /* SIMPLE_DISPLAY */, 0, NULL, name, sizeof name);
    check(c && !strcmp(name, "REX test"), "%s: its certificate is \"%s\"", what, name);
    if (!c) return;
    r = p_CryptAcquireCertificatePrivateKey(c, 0, NULL, &p, &spec, &fr); check(r, "%s: the private key, spec %lu", what, spec);
    if (r) {
        p_CryptCreateHash(p, 0x8004, 0, 0, &h); p_CryptHashData(h, (const BYTE *)"abc", 3, 0);
        r = p_CryptSignHashA(h, spec, NULL, 0, sig, &sl); check(r && sl == 256, "%s: signs a SHA-1 hash, %lu bytes", what, sl);
        r = p_CryptImportPublicKeyInfo(p, 1, &c->pCertInfo->SubjectPublicKeyInfo, &k); check(r, "%s: the public key of the certificate", what);
        r = p_CryptVerifySignatureA(h, sig, sl, k, NULL, 0); check(r, "%s: the signature is good", what);
        sig[9] ^= 1; r = p_CryptVerifySignatureA(h, sig, sl, k, NULL, 0); check(!r && GetLastError() == 0x80090006UL, "%s: a changed signature is not: %08lx", what, GetLastError());
        p_CryptDestroyHash(h); if (k) p_CryptDestroyKey(k);
        if (GET("CRYPT32.DLL", CryptSignMessage) && GET("CRYPT32.DLL", CryptVerifyMessageSignature)) {     /* a PKCS #7 message */
            CRYPT_SIGN_MESSAGE_PARA sp; CRYPT_VERIFY_MESSAGE_PARA vp; const BYTE *pp[1]; DWORD ll[1], ml = 0, ol = 100; BYTE *m, o[100];
            memset(&sp, 0, sizeof sp); sp.cbSize = sizeof sp; sp.dwMsgEncodingType = 0x10001; sp.pSigningCert = c; sp.HashAlgorithm.pszObjId = "2.16.840.1.101.3.4.2.1"; sp.cMsgCert = 1; sp.rgpMsgCert = &c;
            pp[0] = (const BYTE *)"The message"; ll[0] = 11;
            r = p_CryptSignMessage(&sp, FALSE, 1, pp, ll, NULL, &ml); m = (BYTE *)calloc(1, ml + 10);
            if (r) r = p_CryptSignMessage(&sp, FALSE, 1, pp, ll, m, &ml);
            check(r, "%s: CryptSignMessage with SHA-256, %lu bytes", what, ml);
            if (r) {
                memset(&vp, 0, sizeof vp); vp.cbSize = sizeof vp; vp.dwMsgAndCertEncodingType = 0x10001; memset(o, 0, sizeof o);
                r = p_CryptVerifyMessageSignature(&vp, 0, m, ml, o, &ol, NULL); check(r && ol == 11 && !memcmp(o, "The message", 11), "%s: CryptVerifyMessageSignature: \"%s\"", what, o);
            }
            free(m);
        }
        if (fr) p_CryptReleaseContext(p, 0);
    }
    if (GET("CRYPT32.DLL", CertGetCertificateChain) && GET("CRYPT32.DLL", CertFreeCertificateChain)) {
        struct { DWORD cb; DWORD use[4]; } para; void *ch = NULL;
        memset(&para, 0, sizeof para); para.cb = 16;
        r = p_CertGetCertificateChain(NULL, c, NULL, NULL, &para, 0, NULL, &ch);
        check(r && ch && (((DWORD *)ch)[1] & 0x20), "%s: its chain ends at an unknown root: status %08lx", what, ch ? ((DWORD *)ch)[1] : 0);
        if (ch) p_CertFreeCertificateChain(ch);
    }
    p_CertFreeCertificateContext(c); p_CertCloseStore(s, 0);
}

static void local(void)
{
    HCERTSTORE s; PCCERT_CONTEXT c = NULL; int n = 0; DWORD t, k, l; char name[200], b64[200]; BYTE bin[100]; HCRYPTPROV p = 0; HCRYPTKEY key; HCRYPTHASH h; BOOL r; BYTE buf[128]; DATA_BLOB a, b, d; LONG st; PVOID al, bk; char hx[200];
    say("- certificate stores\n");
    if (!GET("CRYPT32.DLL", CertOpenSystemStoreA) || !GET("CRYPT32.DLL", CertEnumCertificatesInStore) || !GET("CRYPT32.DLL", CertGetNameStringA) || !GET("CRYPT32.DLL", CertCloseStore) || !GET("CRYPT32.DLL", CertFreeCertificateContext)) { bad++; return; }
    t = GetTickCount(); s = p_CertOpenSystemStoreA(0, "ROOT"); check(s != NULL, "CertOpenSystemStore(\"ROOT\"), %lu ms", GetTickCount() - t);
    t = GetTickCount(); while (s && (c = p_CertEnumCertificatesInStore(s, c)) != NULL) { if (!n) p_CertGetNameStringA(c, 4, 0, NULL, name, sizeof name); n++; }
    check(n > 100, "%d root certificates (%lu ms), the first is \"%s\"", n, GetTickCount() - t, n ? name : "");
    if (s) p_CertCloseStore(s, 0);
    say("- CryptoAPI\n");
    if (!GET("ADVAPI32.DLL", CryptAcquireContextA) || !GET("ADVAPI32.DLL", CryptReleaseContext) || !GET("ADVAPI32.DLL", CryptGenKey) || !GET("ADVAPI32.DLL", CryptCreateHash) || !GET("ADVAPI32.DLL", CryptHashData) ||
        !GET("ADVAPI32.DLL", CryptDestroyHash) || !GET("ADVAPI32.DLL", CryptSignHashA) || !GET("ADVAPI32.DLL", CryptVerifySignatureA) || !GET("ADVAPI32.DLL", CryptDeriveKey) || !GET("ADVAPI32.DLL", CryptEncrypt) ||
        !GET("ADVAPI32.DLL", CryptDecrypt) || !GET("ADVAPI32.DLL", CryptDestroyKey)) { bad++; return; }
    r = p_CryptAcquireContextA(&p, NULL, NULL, 24 /* PROV_RSA_AES */, 0xF0000000UL); check(r, "CryptAcquireContext(PROV_RSA_AES)");
    if (r) {
        r = p_CryptCreateHash(p, 0x800C, 0, 0, &h) && p_CryptHashData(h, (const BYTE *)"password", 8, 0) && p_CryptDeriveKey(p, 0x6610 /* AES-256 */, h, 0, &key); check(r, "an AES-256 key from a password");
        memset(buf, 0, sizeof buf); strcpy((char *)buf, "sixteen byte text and some more"); l = 32;
        r = p_CryptEncrypt(key, 0, TRUE, 0, buf, &l, sizeof buf); hex(hx, buf, 16); check(r && l == 48, "CryptEncrypt: %lu bytes, %s", l, hx);
        r = p_CryptDecrypt(key, 0, TRUE, 0, buf, &l); check(r && l == 32 && !strcmp((char *)buf, "sixteen byte text and some more"), "CryptDecrypt gives the text back");
        p_CryptDestroyKey(key); p_CryptDestroyHash(h); p_CryptReleaseContext(p, 0);
    }
    say("- PFX files, signatures, messages\n");
    if (GET("CRYPT32.DLL", PFXImportCertStore) && GET("CRYPT32.DLL", CryptAcquireCertificatePrivateKey) && GET("CRYPT32.DLL", CryptImportPublicKeyInfo)) { pfx("new", g_pfxnew, sizeof g_pfxnew); pfx("old", g_pfxold, sizeof g_pfxold); } else bad++;
    say("- base64, protected data\n");
    if (GET("CRYPT32.DLL", CryptBinaryToStringA) && GET("CRYPT32.DLL", CryptStringToBinaryA)) {
        k = sizeof b64; r = p_CryptBinaryToStringA((const BYTE *)"RetroExtender", 13, 1 | 0x40000000UL, b64, &k); check(r && !strcmp(b64, "UmV0cm9FeHRlbmRlcg=="), "CryptBinaryToString: %s", b64);
        k = sizeof bin; r = p_CryptStringToBinaryA("UmV0cm9FeHRlbmRlcg==", 0, 1, bin, &k, NULL, NULL); check(r && k == 13 && !memcmp(bin, "RetroExtender", 13), "CryptStringToBinary: %lu bytes", k);
    } else bad++;
    if (GET("CRYPT32.DLL", CryptProtectData) && GET("CRYPT32.DLL", CryptUnprotectData)) {
        a.cbData = 6; a.pbData = (BYTE *)"secret"; memset(&b, 0, sizeof b); memset(&d, 0, sizeof d);
        r = p_CryptProtectData(&a, L"test", NULL, NULL, NULL, 1, &b); check(r && b.cbData > 6, "CryptProtectData: %lu bytes", b.cbData);
        if (r) { r = p_CryptUnprotectData(&b, NULL, NULL, NULL, NULL, 1, &d); check(r && d.cbData == 6 && !memcmp(d.pbData, "secret", 6), "CryptUnprotectData gives it back"); }
    } else bad++;
    say("- CNG\n");
    if (!GET("BCRYPT.DLL", BCryptOpenAlgorithmProvider) || !GET("BCRYPT.DLL", BCryptCloseAlgorithmProvider) || !GET("BCRYPT.DLL", BCryptSetProperty) || !GET("BCRYPT.DLL", BCryptGenerateSymmetricKey) || !GET("BCRYPT.DLL", BCryptEncrypt) ||
        !GET("BCRYPT.DLL", BCryptDecrypt) || !GET("BCRYPT.DLL", BCryptCreateHash) || !GET("BCRYPT.DLL", BCryptHashData) || !GET("BCRYPT.DLL", BCryptFinishHash) || !GET("BCRYPT.DLL", BCryptDestroyHash) ||
        !GET("BCRYPT.DLL", BCryptGenerateKeyPair) || !GET("BCRYPT.DLL", BCryptFinalizeKeyPair) || !GET("BCRYPT.DLL", BCryptSignHash) || !GET("BCRYPT.DLL", BCryptVerifySignature) || !GET("BCRYPT.DLL", BCryptDestroyKey)) { bad++; return; }
    st = p_BCryptOpenAlgorithmProvider(&al, L"SHA256", NULL, 0);
    if (!st) st = p_BCryptCreateHash(al, &bk, NULL, 0, NULL, 0, 0);
    if (!st) { p_BCryptHashData(bk, (BYTE *)"abc", 3, 0); st = p_BCryptFinishHash(bk, buf, 32, 0); p_BCryptDestroyHash(bk); p_BCryptCloseAlgorithmProvider(al, 0); }
    hex(hx, buf, 32); check(!st && !strcmp(hx, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"), "SHA-256(\"abc\"): status %08lx, %s", st, hx);
    st = p_BCryptOpenAlgorithmProvider(&al, L"AES", NULL, 0);
    if (!st) st = p_BCryptSetProperty(al, L"ChainingMode", (BYTE *)L"ChainingModeGCM", 32, 0);
    if (!st) {      /* the GCM specification's test case 4 (AES-128) */
        static const BYTE K[16] = { 0xfe,0xff,0xe9,0x92,0x86,0x65,0x73,0x1c,0x6d,0x6a,0x8f,0x94,0x67,0x30,0x83,0x08 }, IV[12] = { 0xca,0xfe,0xba,0xbe,0xfa,0xce,0xdb,0xad,0xde,0xca,0xf8,0x88 },
            AD[20] = { 0xfe,0xed,0xfa,0xce,0xde,0xad,0xbe,0xef,0xfe,0xed,0xfa,0xce,0xde,0xad,0xbe,0xef,0xab,0xad,0xda,0xd2 },
            PT[60] = { 0xd9,0x31,0x32,0x25,0xf8,0x84,0x06,0xe5,0xa5,0x59,0x09,0xc5,0xaf,0xf5,0x26,0x9a,0x86,0xa7,0xa9,0x53,0x15,0x34,0xf7,0xda,0x2e,0x4c,0x30,0x3d,0x8a,0x31,0x8a,0x72,
                       0x1c,0x3c,0x0c,0x95,0x95,0x68,0x09,0x53,0x2f,0xcf,0x0e,0x24,0x49,0xa6,0xb5,0x25,0xb1,0x6a,0xed,0xf5,0xaa,0x0d,0xe6,0x57,0xba,0x63,0x7b,0x39 };
        struct { DWORD cb, ver; BYTE *nonce; DWORD nn; BYTE *ad; DWORD nad; BYTE *tag; DWORD ntag; BYTE *mac; DWORD nmac, naad; ULONGLONG cbd; DWORD fl; } gi; BYTE tag[16], ct[60];
        st = p_BCryptGenerateSymmetricKey(al, &bk, NULL, 0, (BYTE *)K, 16, 0);
        memset(&gi, 0, sizeof gi); gi.cb = sizeof gi; gi.ver = 1; gi.nonce = (BYTE *)IV; gi.nn = 12; gi.ad = (BYTE *)AD; gi.nad = 20; gi.tag = tag; gi.ntag = 16;
        if (!st) st = p_BCryptEncrypt(bk, (BYTE *)PT, 60, &gi, NULL, 0, ct, 60, &k, 0);
        hex(hx, tag, 16); check(!st && !strcmp(hx, "5bc94fbc3221a5db94fae95ae7121a47") && ct[0] == 0x42 && ct[59] == 0x91, "AES-128-GCM: status %08lx, tag %s", st, hx);
        if (!st) { memset(buf, 0, 60); st = p_BCryptDecrypt(bk, ct, 60, &gi, NULL, 0, buf, 60, &k, 0); check(!st && !memcmp(buf, PT, 60), "... and back: %08lx", st);
                   tag[3] ^= 1; st = p_BCryptDecrypt(bk, ct, 60, &gi, NULL, 0, buf, 60, &k, 0); check(st == (LONG)0xC000A002L, "a changed tag is refused: %08lx", st); }
        p_BCryptDestroyKey(bk); p_BCryptCloseAlgorithmProvider(al, 0);
    } else check(0, "AES provider: %08lx", st);
    st = p_BCryptOpenAlgorithmProvider(&al, L"ECDSA_P256", NULL, 0);
    if (!st) st = p_BCryptGenerateKeyPair(al, &bk, 256, 0);
    if (!st) st = p_BCryptFinalizeKeyPair(bk, 0);
    if (!st) { BYTE sg[64]; k = 0; st = p_BCryptSignHash(bk, NULL, buf, 32, sg, 64, &k, 0); check(!st && k == 64, "an ECDSA P-256 signature: %08lx, %lu bytes", st, k);
               st = p_BCryptVerifySignature(bk, NULL, buf, 32, sg, 64, 0); check(!st, "... is good: %08lx", st); buf[0] ^= 1; st = p_BCryptVerifySignature(bk, NULL, buf, 32, sg, 64, 0); check(st == (LONG)0xC000A000L, "... not for another hash: %08lx", st); p_BCryptDestroyKey(bk); p_BCryptCloseAlgorithmProvider(al, 0); }
    else check(0, "ECDSA key: %08lx", st);
}

/* ---- SChannel ------------------------------------------------------------- */
static SOCKET dial(const char *proxy, const char *host)
{
    SOCKET s; struct sockaddr_in a; char h[200], b[600]; char *c; int n, r;
    strncpy(h, proxy, sizeof h - 1); h[sizeof h - 1] = 0; c = strchr(h, ':'); if (!c) return INVALID_SOCKET; *c++ = 0;
    memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons((u_short)atoi(c)); a.sin_addr.s_addr = inet_addr(h);
    s = socket(AF_INET, SOCK_STREAM, 0);
    if (s == INVALID_SOCKET || connect(s, (struct sockaddr *)&a, sizeof a)) { say("  no connection to the proxy: %d\n", WSAGetLastError()); return INVALID_SOCKET; }
    sprintf(b, "CONNECT %s:443 HTTP/1.1\r\nHost: %s:443\r\nUser-Agent: RetroExtender-NCTEST/1.0\r\n\r\n", host, host); send(s, b, (int)strlen(b), 0);
    for (n = 0; n < (int)sizeof b - 1; ) { r = recv(s, b + n, 1, 0); if (r <= 0) break; n += r; b[n] = 0; if (n > 3 && !strcmp(b + n - 4, "\r\n\r\n")) break; }
    if (strncmp(b, "HTTP/1.1 200", 12) && strncmp(b, "HTTP/1.0 200", 12)) { b[60] = 0; say("  the proxy says: %s\n", b); closesocket(s); return INVALID_SOCKET; }
    return s;
}
static void schan(const char *proxy, const char *host)
{
    typedef PSecurityFunctionTableA (WINAPI *PI)(void);
    PI init = (PI)fn("SECUR32.DLL", "InitSecurityInterfaceA"); PSecurityFunctionTableA f; SCHANNEL_CRED sc; CredHandle cr; CtxtHandle cx; TimeStamp ts; SECURITY_STATUS st;
    SecBuffer ob[1], ib[2], db[4]; SecBufferDesc od, id, dd; DWORD fl, got = 0, tot = 0; char *b = (char *)malloc(70000), *rq = (char *)malloc(20000); SOCKET s; int r, first = 1; DWORD t0 = GetTickCount(); SecPkgContext_StreamSizes sz;
    say("SChannel %s\n", host);
    f = init ? init() : NULL; if (!f) { bad++; return; }
    s = dial(proxy, host); if (s == INVALID_SOCKET) { bad++; return; }
    memset(&sc, 0, sizeof sc); sc.dwVersion = 4; sc.dwFlags = 0x20 | 8 * 0;      /* SCH_CRED_AUTO_CRED_VALIDATION */
    st = f->AcquireCredentialsHandleA(NULL, "Microsoft Unified Security Protocol Provider", 2 /* OUTBOUND */, NULL, &sc, NULL, NULL, &cr, &ts);
    if (st) { say("  AcquireCredentialsHandle: %08lx\n", st); bad++; return; }
    fl = 0x4 | 0x8 | 0x10 | 0x100 | 0x8000;                 /* replay, sequence, confidentiality, allocate, stream */
    for (;;) {
        ob[0].BufferType = 2; ob[0].cbBuffer = 0; ob[0].pvBuffer = NULL; od.ulVersion = 0; od.cBuffers = 1; od.pBuffers = ob;
        if (first) st = f->InitializeSecurityContextA(&cr, NULL, (char *)host, fl, 0, 0, NULL, 0, &cx, &od, &fl, &ts);
        else {
            ib[0].BufferType = 2; ib[0].cbBuffer = got; ib[0].pvBuffer = b; ib[1].BufferType = 0; ib[1].cbBuffer = 0; ib[1].pvBuffer = NULL; id.ulVersion = 0; id.cBuffers = 2; id.pBuffers = ib;
            fl = 0x4 | 0x8 | 0x10 | 0x100 | 0x8000;
            st = f->InitializeSecurityContextA(&cr, &cx, (char *)host, fl, 0, 0, &id, 0, NULL, &od, &fl, &ts);
        }
        if ((st == 0 || st == 0x90312L) && ob[0].cbBuffer) { send(s, (char *)ob[0].pvBuffer, (int)ob[0].cbBuffer, 0); f->FreeContextBuffer(ob[0].pvBuffer); }
        if (!first && st != (SECURITY_STATUS)0x80090318L) { if (ib[1].BufferType == 5) { memmove(b, b + got - ib[1].cbBuffer, ib[1].cbBuffer); got = ib[1].cbBuffer; } else got = 0; }
        first = 0;
        if (st == 0) break;
        if (st != 0x90312L && st != (SECURITY_STATUS)0x80090318L) break;
        if (st == 0x90312L && got) continue;
        r = recv(s, b + got, 65000 - (int)got, 0); if (r <= 0) { say("  the connection ended in the handshake\n"); break; }
        got += r;
    }
    say("  handshake: %08lx after %lu ms\n", st, GetTickCount() - t0);
    if (st == 0) {
        struct { DWORD dwProtocol; UINT aiCipher; DWORD dwCipherStrength; UINT aiHash; DWORD dwHashStrength; UINT aiExch; DWORD dwExchStrength; } ci; PCCERT_CONTEXT cc = NULL; char n1[200], n2[200];
        good++;
        memset(&ci, 0, sizeof ci); f->QueryContextAttributesA(&cx, 0x5A, &ci);
        say("  protocol %lx, cipher %x (%lu bits), hash %x (%lu), key exchange %x (%lu bits)\n", ci.dwProtocol, ci.aiCipher, ci.dwCipherStrength, ci.aiHash, ci.dwHashStrength, ci.aiExch, ci.dwExchStrength);
        if (f->QueryContextAttributesA(&cx, 0x53, &cc) == 0 && cc && GET("CRYPT32.DLL", CertGetNameStringA)) {
            p_CertGetNameStringA(cc, 4, 0, NULL, n1, 200); p_CertGetNameStringA(cc, 4, 1 /* issuer */, NULL, n2, 200); say("  certificate of \"%s\" from \"%s\"\n", n1, n2); if (GET("CRYPT32.DLL", CertFreeCertificateContext)) p_CertFreeCertificateContext(cc);
        }
        st = f->QueryContextAttributesA(&cx, 4, &sz);
        sprintf(rq + sz.cbHeader, "GET / HTTP/1.1\r\nHost: %s\r\nUser-Agent: RetroExtender-NCTEST/1.0\r\nConnection: close\r\n\r\n", host); r = (int)strlen(rq + sz.cbHeader);
        db[0].BufferType = 7; db[0].cbBuffer = sz.cbHeader; db[0].pvBuffer = rq; db[1].BufferType = 1; db[1].cbBuffer = r; db[1].pvBuffer = rq + sz.cbHeader;
        db[2].BufferType = 6; db[2].cbBuffer = sz.cbTrailer; db[2].pvBuffer = rq + sz.cbHeader + r; db[3].BufferType = 0; db[3].cbBuffer = 0; db[3].pvBuffer = NULL; dd.ulVersion = 0; dd.cBuffers = 4; dd.pBuffers = db;
        st = f->EncryptMessage(&cx, 0, &dd, 0); if (st) say("  EncryptMessage: %08lx\n", st);
        send(s, rq, (int)(db[0].cbBuffer + db[1].cbBuffer + db[2].cbBuffer), 0);
        n1[0] = 0;
        for (;;) {
            if (got) {
                int i; char *x = NULL; DWORD xl = 0;
                memset(db, 0, sizeof db); db[0].BufferType = 1; db[0].cbBuffer = got; db[0].pvBuffer = b;
                st = f->DecryptMessage(&cx, &dd, 0, NULL);
                if (st == 0 || st == 0x90321L || st == 0x90317L) {
                    for (i = 0; i < 4; i++) { if (db[i].BufferType == 1 && db[i].cbBuffer) { if (!n1[0]) { DWORD c = db[i].cbBuffer < 60 ? db[i].cbBuffer : 60, j; memcpy(n1, db[i].pvBuffer, c); for (j = 0; j < c; j++) if (n1[j] < 32) { n1[j] = 0; break; } n1[c] = 0; } tot += db[i].cbBuffer; }
                                              if (db[i].BufferType == 5) { x = (char *)db[i].pvBuffer; xl = db[i].cbBuffer; } }
                    if (x) { memmove(b, x, xl); got = xl; } else got = 0;
                    if (st == 0x90317L) break;              /* the server says good-bye */
                    if (st == 0x90321L) { say("  DecryptMessage asks for a new handshake\n"); break; }
                    if (got) continue;
                } else if (st != (SECURITY_STATUS)0x80090318L) { say("  DecryptMessage: %08lx\n", st); break; }
            }
            r = recv(s, b + got, 65000 - (int)got, 0); if (r <= 0) break;
            got += r;
        }
        say("  \"%s\", %lu bytes in all\n", n1, tot);
        if (tot) good++; else bad++;
    }
    f->DeleteSecurityContext(&cx); f->FreeCredentialsHandle(&cr); closesocket(s); free(b); free(rq);
}

/* ---- URLMON --------------------------------------------------------------- */
typedef struct { struct { HRESULT (WINAPI *qi)(void *, void *, void **); ULONG (WINAPI *add)(void *); ULONG (WINAPI *rel)(void *); HRESULT (WINAPI *read)(void *, void *, ULONG, ULONG *); } *v; } STRM;
static void urlmon(const char *url)
{
    typedef HRESULT (WINAPI *PD)(void *, LPCSTR, LPCSTR, DWORD, void *); typedef HRESULT (WINAPI *PS)(void *, LPCSTR, STRM **, DWORD, void *);
    PD d = (PD)fn("URLMON.DLL", "URLDownloadToFileA"); PS o = (PS)fn("URLMON.DLL", "URLOpenBlockingStreamA"); HRESULT h; STRM *s = NULL; char b[4096]; ULONG n; DWORD tot = 0, t = GetTickCount(); HANDLE f;
    say("URLMON   %s\n", url);
    if (!d || !o) { bad++; return; }
    DeleteFileA("NCDL.TMP"); h = d(NULL, url, "NCDL.TMP", 0, NULL); f = CreateFileA("NCDL.TMP", GENERIC_READ, 1, NULL, OPEN_EXISTING, 0, NULL); n = f == INVALID_HANDLE_VALUE ? 0 : GetFileSize(f, NULL); if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
    say("  URLDownloadToFile: %08lx, %lu bytes, %lu ms\n", h, n, GetTickCount() - t); if (h) bad++; else good++;
    t = GetTickCount(); h = o(NULL, url, &s, 0, NULL);
    if (!h && s) { while (s->v->read(s, b, sizeof b, &n) >= 0 && n) tot += n; s->v->rel(s); }
    say("  URLOpenBlockingStream: %08lx, %lu bytes, %lu ms\n", h, tot, GetTickCount() - t); if (h) bad++; else good++;
}
static void trust(const char *file)
{
    typedef LONG (WINAPI *PV)(HWND, GUID *, void *); PV v = (PV)fn("WINTRUST.DLL", "WinVerifyTrust"); LONG r; DWORD t = GetTickCount();
    static GUID act = { 0xaac56b, 0xcd44, 0x11d0, { 0x8c, 0xc2, 0x00, 0xc0, 0x4f, 0xc2, 0x95, 0xee } };
    struct { DWORD cb; LPCWSTR path; HANDLE h; GUID *g; } fi; struct { DWORD cb; void *a, *b; DWORD ui, rev, choice; void *f; DWORD act; HANDLE st; WCHAR *u; DWORD fl, ctx; } d;
    if (!v) { bad++; return; }
    memset(&fi, 0, sizeof fi); fi.cb = sizeof fi; fi.path = wide(file); memset(&d, 0, sizeof d); d.cb = sizeof d; d.ui = 2; d.choice = 1; d.f = &fi; d.act = 1;
    r = v((HWND)INVALID_HANDLE_VALUE, &act, &d); say("Signature of %s: %08lx (%lu ms)\n", file, r, GetTickCount() - t); d.act = 2; v((HWND)INVALID_HANDLE_VALUE, &act, &d);
}

int main(int argc, char **argv)
{
    int i; const char *proxy = NULL; WSADATA w;
    if (argc < 3) { printf("usage: NCTEST OUT [-d DLL] [-p HOST:PORT] [-s HOST] [-u URL] [-v FILE] [-l]\n"); return 2; }
    out = fopen(argv[1], "w"); WSAStartup(0x0101, &w);
    for (i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "-p") && i + 1 < argc) proxy = argv[++i];
        else if (!strcmp(argv[i], "-d") && i + 1 < argc) g_dll = argv[++i];
        else if (!strcmp(argv[i], "-s") && i + 1 < argc && proxy) schan(proxy, argv[++i]);
        else if (!strcmp(argv[i], "-u") && i + 1 < argc) urlmon(argv[++i]);
        else if (!strcmp(argv[i], "-v") && i + 1 < argc) trust(argv[++i]);
        else if (!strcmp(argv[i], "-l")) local();
    }
    say("%d ok, %d failed\n", good, bad);
    return 0;
}
