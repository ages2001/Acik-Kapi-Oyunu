/*
 * p7test.c - RetroExtender probe: can this system's CRYPT32 read a signed message?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * P7TEST output-file message-file...
 *
 * Every file is a signed message (PKCS #7, DER) as it stands at the end of a
 * signed program.  It is opened with CryptMsgOpenToDecode / CryptMsgUpdate;
 * then the signer's record and the certificates in it are asked for, and the
 * signature is checked with the signer's certificate.  Each file twice: with
 * the provider the system takes by itself, and with PROV_RSA_AES (type 24).
 */
#include <windows.h>
#include <stdio.h>

typedef HANDLE (WINAPI *MOD)(DWORD, DWORD, DWORD, ULONG_PTR, void *, void *);
typedef BOOL (WINAPI *MUP)(HANDLE, const BYTE *, DWORD, BOOL);
typedef BOOL (WINAPI *MGP)(HANDLE, DWORD, DWORD, void *, DWORD *);
typedef BOOL (WINAPI *MCL)(HANDLE);
typedef BOOL (WINAPI *MCT)(HANDLE, DWORD, DWORD, const void *);
typedef BOOL (WINAPI *ACQ)(ULONG_PTR *, LPCSTR, LPCSTR, DWORD, DWORD);
typedef HANDLE (WINAPI *COS)(LPCSTR, DWORD, ULONG_PTR, DWORD, const void *);
typedef void *(WINAPI *CSS)(HANDLE, DWORD, void *);
typedef struct { DWORD enc; BYTE *p; DWORD n; void *info; HANDLE store; } CTX;

int main(int argc, char **argv)
{
    FILE *out, *f; HMODULE c = LoadLibraryA("CRYPT32.DLL"); MOD mo; MUP mu; MGP mg; MCL mc; MCT mt; ACQ acq; COS cs; CSS ss; static BYTE b[65536], q[65536]; int i, t; ULONG_PTR prov = 0;
    if (argc < 3 || !(out = fopen(argv[1], "w"))) { printf("P7TEST output-file message-file...\n"); return 2; }
    fprintf(out, "P7TEST  host GetVersion=0x%08lx  CRYPT32 %s\n", (unsigned long)GetVersion(), c ? "loaded" : "not there");
    mo = (MOD)GetProcAddress(c, "CryptMsgOpenToDecode"); mu = (MUP)GetProcAddress(c, "CryptMsgUpdate");
    mg = (MGP)GetProcAddress(c, "CryptMsgGetParam"); mc = (MCL)GetProcAddress(c, "CryptMsgClose");
    mt = (MCT)GetProcAddress(c, "CryptMsgControl"); cs = (COS)GetProcAddress(c, "CertOpenStore"); ss = (CSS)GetProcAddress(c, "CertGetSubjectCertificateFromStore");
    acq = (ACQ)GetProcAddress(LoadLibraryA("ADVAPI32.DLL"), "CryptAcquireContextA");
    if (!acq || !acq(&prov, NULL, NULL, 24, 0xF0000000UL)) { fprintf(out, "PROV_RSA_AES: error 0x%08lx\n", (unsigned long)GetLastError()); prov = 0; }
    if (!mo || !mu || !mg || !mc) { fprintf(out, "functions missing\n"); fclose(out); return 1; }
    for (t = 0; t < (prov ? 2 : 1); t++) for (i = 2; i < argc; i++) {
        size_t n; HANDLE m; DWORD s, k; BOOL r;
        if (!(f = fopen(argv[i], "rb"))) { fprintf(out, "%s: not there\n", argv[i]); continue; }
        n = fread(b, 1, sizeof b, f); fclose(f);
        fputs(t ? "AES  " : "own  ", out); SetLastError(0); m = mo(0x10001, 0, 0, t ? prov : 0, NULL, NULL);
        if (!m) { fprintf(out, "%s: CryptMsgOpenToDecode: error 0x%08lx\n", argv[i], (unsigned long)GetLastError()); continue; }
        SetLastError(0); r = mu(m, b, (DWORD)n, TRUE);
        if (!r) fprintf(out, "%s: CryptMsgUpdate: error 0x%08lx\n", argv[i], (unsigned long)GetLastError());
        else {
            s = 0; SetLastError(0); r = mg(m, 6 /* CMSG_SIGNER_INFO_PARAM */, 0, NULL, &s); fprintf(out, "%s: read; signer: ", argv[i]);
            if (r) fprintf(out, "%lu bytes", (unsigned long)s); else fprintf(out, "error 0x%08lx", (unsigned long)GetLastError());
            k = 0; s = 4; r = mg(m, 11 /* CMSG_CERT_COUNT_PARAM */, 0, &k, &s);
            if (r) fprintf(out, ", %lu certificates", (unsigned long)k); else fprintf(out, ", certificates: error 0x%08lx", (unsigned long)GetLastError());
            s = sizeof q;
            if (mt && cs && ss && mg(m, 7 /* CMSG_SIGNER_CERT_INFO_PARAM */, 0, q, &s)) {
                HANDLE st = cs((LPCSTR)1 /* CERT_STORE_PROV_MSG */, 0x10001, 0, 0, m); CTX *x = st ? (CTX *)ss(st, 0x10001, q) : NULL;
                SetLastError(0);
                if (!x) fprintf(out, ", no certificate of the signer (0x%08lx)", (unsigned long)GetLastError());
                else { r = mt(m, 0, 1 /* CMSG_CTRL_VERIFY_SIGNATURE */, x->info); fprintf(out, ", signature: %s 0x%08lx", r ? "right" : "refused", (unsigned long)(r ? 0 : GetLastError())); }
            }
            fputs("\n", out);
        }
        fflush(out); mc(m);
    }
    fclose(out);
    return 0;
}
