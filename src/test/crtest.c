/*
 * crtest.c - RetroExtender probe: CryptoAPI digests
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * CRTEST output-file [REXSHIM.DLL path [signed-file]]
 *
 * MD5, SHA-1 and SHA-256 of "abc" through CryptAcquireContext /
 * CryptCreateHash / CryptHashData / CryptGetHashParam - from ADVAPI32, or
 * from the REXSHIM.DLL given (its provider for systems without CryptoAPI) -
 * compared with the values of RFC 1321 and FIPS 180; then the size and
 * algorithm queries, a duplicated hash, data after the value was taken, and
 * a keyed hash (which a provider without keys must refuse).
 *
 * Then keys: MD4 of "abc", AES-128 of FIPS-197's example, an RSA signature
 * made, exported key imported, verified, and refused when a byte is changed.
 * With a signed file: who signed it (CryptQueryObject, CryptMsgGetParam,
 * CertGetNameString) and what WinVerifyTrust says.  Run through REXLDR with
 * ADVAPI32.DLL as the second argument to see what a program gets there.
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

/* The text goes to the disk at once (a crash must not take it along); a damaged process heap is named where it is first seen. */
static void step(FILE *out, const char *what)
{
    typedef BOOL (WINAPI *HV)(HANDLE, DWORD, LPCVOID); HV hv = (HV)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "HeapValidate");      /* (NT 3.1 has none) */
    if (hv && !hv(GetProcessHeap(), 0, NULL)) fprintf(out, "!!! the process heap is DAMAGED after: %s\n", what);
    fflush(out);
}

static void hex(char *o, const BYTE *b, DWORD n) { DWORD i; for (i = 0; i < n; i++) wsprintfA(o + 2 * i, "%02x", b[i]); o[2 * n] = 0; }

/* ---- keys ---- */
typedef BOOL (WINAPI *IMP)(ULONG_PTR, const BYTE *, DWORD, ULONG_PTR, DWORD, ULONG_PTR *);
typedef BOOL (WINAPI *EXPK)(ULONG_PTR, ULONG_PTR, DWORD, DWORD, BYTE *, DWORD *);
typedef BOOL (WINAPI *GEN)(ULONG_PTR, DWORD, DWORD, ULONG_PTR *);
typedef BOOL (WINAPI *ENC)(ULONG_PTR, ULONG_PTR, BOOL, DWORD, BYTE *, DWORD *, DWORD);
typedef BOOL (WINAPI *SKP)(ULONG_PTR, DWORD, const BYTE *, DWORD);
typedef BOOL (WINAPI *SGN)(ULONG_PTR, DWORD, LPCSTR, DWORD, BYTE *, DWORD *);
typedef BOOL (WINAPI *VER)(ULONG_PTR, const BYTE *, DWORD, ULONG_PTR, LPCSTR, DWORD);
static void keys(FILE *out, HMODULE m, ACQ acq, CRH crh, HSD hsd, GHP ghp)
{
    IMP imp = (IMP)GetProcAddress(m, "CryptImportKey"); EXPK exk = (EXPK)GetProcAddress(m, "CryptExportKey"); GEN gen = (GEN)GetProcAddress(m, "CryptGenKey");
    ENC enc = (ENC)GetProcAddress(m, "CryptEncrypt"); SKP skp = (SKP)GetProcAddress(m, "CryptSetKeyParam");
    SGN sgn = (SGN)GetProcAddress(m, "CryptSignHashA"); VER ver = (VER)GetProcAddress(m, "CryptVerifySignatureA");
    ULONG_PTR p = 0, p2 = 0, k = 0, k2 = 0, h = 0; BYTE b[600], sig[300]; char t[260]; DWORD n, sn, mode = 2; int i;
    if (!imp || !exk || !gen || !enc || !skp || !sgn || !ver) { fprintf(out, "keys: functions missing\n"); return; }
    if (!acq(&p, NULL, NULL, 24, 0xF0000000UL)) { fprintf(out, "keys: PROV_RSA_AES: error 0x%08lx\n", (unsigned long)GetLastError()); return; }
    if (!crh(p, 0x8002, 0, 0, &h)) fprintf(out, "MD4      CryptCreateHash: error 0x%08lx\n", (unsigned long)GetLastError());
    else { hsd(h, (const BYTE *)"abc", 3, 0); n = 64; ghp(h, 2, b, &n, 0); hex(t, b, n); fprintf(out, "MD4      \"abc\" -> %s  %s\n", t, !strcmp(t, "a448017aaf21d8525fc10ae87aa6729d") ? "right" : "WRONG"); }
    memset(b, 0, sizeof b); b[0] = 8; b[1] = 2; *(DWORD *)(b + 4) = 0x660E; *(DWORD *)(b + 8) = 16;   /* PLAINTEXTKEYBLOB, CALG_AES_128 */
    for (i = 0; i < 16; i++) b[12 + i] = (BYTE)i;
    if (!imp(p, b, 28, 0, 0, &k)) fprintf(out, "AES-128  CryptImportKey: error 0x%08lx\n", (unsigned long)GetLastError());
    else {
        for (i = 0; i < 16; i++) b[i] = (BYTE)(i * 17);
        skp(k, 4 /* KP_MODE */, (BYTE *)&mode, 0); n = 16;                    /* ECB */
        if (!enc(k, 0, FALSE, 0, b, &n, sizeof b)) fprintf(out, "AES-128  CryptEncrypt: error 0x%08lx\n", (unsigned long)GetLastError());
        else { hex(t, b, 16); fprintf(out, "AES-128  FIPS-197 example -> %s  %s\n", t, !strcmp(t, "69c4e0d86a7b0430d8cdb78070b4c55a") ? "right" : "WRONG"); }
    }
    k = 0;
    if (!gen(p, 2 /* AT_SIGNATURE */, (512UL << 16) | 1, &k)) { fprintf(out, "RSA      CryptGenKey(512): error 0x%08lx\n", (unsigned long)GetLastError()); return; }
    crh(p, 0x8004, 0, 0, &h); hsd(h, (const BYTE *)"abc", 3, 0); sn = sizeof sig;
    if (!sgn(h, 2, NULL, 0, sig, &sn)) { fprintf(out, "RSA      CryptSignHash: error 0x%08lx\n", (unsigned long)GetLastError()); return; }
    n = sizeof b;
    if (!exk(k, 0, 6 /* PUBLICKEYBLOB */, 0, b, &n)) { fprintf(out, "RSA      CryptExportKey: error 0x%08lx\n", (unsigned long)GetLastError()); return; }
    acq(&p2, NULL, NULL, 1, 0xF0000000UL);
    if (!imp(p2, b, n, 0, 0, &k2)) { fprintf(out, "RSA      CryptImportKey(public): error 0x%08lx\n", (unsigned long)GetLastError()); return; }
    crh(p2, 0x8004, 0, 0, &h); hsd(h, (const BYTE *)"abc", 3, 0);
    { BOOL good = ver(h, sig, sn, k2, NULL, 0), bad; DWORD e;
      sig[5] ^= 1; SetLastError(0); bad = ver(h, sig, sn, k2, NULL, 0); e = GetLastError();
      fprintf(out, "RSA      signature of %lu bytes: %s; one bit changed: %s (error 0x%08lx)\n", (unsigned long)sn, good ? "verified" : "NOT VERIFIED", bad ? "ACCEPTED" : "refused", (unsigned long)e); }
}
/* ---- who signed the file? ---- */
typedef struct { DWORD cb; BYTE *pb; } BLOBX;
typedef struct { DWORD ver; BLOBX issuer, serial; } SIGNERX;                                 /* the start of CMSG_SIGNER_INFO */
typedef struct { DWORD ver; BLOBX serial; LPSTR oid; BLOBX par, issuer; DWORD rest[40]; } CERTINFOX;
static void signer(FILE *out, const char *file)
{
    typedef BOOL (WINAPI *QO)(DWORD, const void *, DWORD, DWORD, DWORD, DWORD *, DWORD *, DWORD *, HANDLE *, HANDLE *, const void **);
    typedef BOOL (WINAPI *MP)(HANDLE, DWORD, DWORD, void *, DWORD *);
    typedef void *(WINAPI *FC)(HANDLE, DWORD, DWORD, DWORD, const void *, void *);
    typedef DWORD (WINAPI *NS)(void *, DWORD, DWORD, void *, LPSTR, DWORD);
    typedef LONG (WINAPI *WV)(HWND, GUID *, void *);
    HMODULE c = LoadLibraryA("CRYPT32.DLL"), w = LoadLibraryA("WINTRUST.DLL"); QO qo = c ? (QO)GetProcAddress(c, "CryptQueryObject") : NULL; MP mp = c ? (MP)GetProcAddress(c, "CryptMsgGetParam") : NULL;
    FC fc = c ? (FC)GetProcAddress(c, "CertFindCertificateInStore") : NULL; NS ns = c ? (NS)GetProcAddress(c, "CertGetNameStringA") : NULL; WV wv = w ? (WV)GetProcAddress(w, "WinVerifyTrust") : NULL;
    WCHAR wf[MAX_PATH]; HANDLE store = NULL, msg = NULL; DWORD a = 0, b = 0, d = 0, n = 0; SIGNERX *si; CERTINFOX ci; void *cx; char name[200]; DWORD t0 = GetTickCount();
    MultiByteToWideChar(CP_ACP, 0, file, -1, wf, MAX_PATH);
    step(out, "loading CRYPT32 and WINTRUST");
    fprintf(out, "CRYPT32 %s, WINTRUST %s\n", c ? "loaded" : "NOT LOADED", w ? "loaded" : "NOT LOADED");
    if (!qo || !mp || !fc || !ns) return;
    if (!qo(1, wf, 1 << 10, 1 << 1, 0, &a, &b, &d, &store, &msg, NULL)) { fprintf(out, "CryptQueryObject(%s): error 0x%08lx\n", file, (unsigned long)GetLastError()); }
    else {
        mp(msg, 6 /* CMSG_SIGNER_INFO_PARAM */, 0, NULL, &n); si = (SIGNERX *)HeapAlloc(GetProcessHeap(), 0, n + 16);
        if (!mp(msg, 6, 0, si, &n)) fprintf(out, "CryptMsgGetParam: error 0x%08lx\n", (unsigned long)GetLastError());
        else {
            memset(&ci, 0, sizeof ci); ci.issuer = si->issuer; ci.serial = si->serial;
            cx = fc(store, 0x10001, 0, 11UL << 16, &ci, NULL); name[0] = 0;
            if (cx) ns(cx, 4, 0, NULL, name, sizeof name);
            fprintf(out, "signed by: %s   (%lu ms)\n", cx ? name : "certificate not found", (unsigned long)(GetTickCount() - t0));
        }
    }
    step(out, "CryptQueryObject and the signer's name");
    if (wv) {
        static GUID v2 = { 0x00AAC56B, 0xCD44, 0x11D0, { 0x8C, 0xC2, 0x00, 0xC0, 0x4F, 0xC2, 0x95, 0xEE } };
        struct { DWORD cb; WCHAR *path; HANDLE f; GUID *k; } fi; DWORD wd[12]; LONG r; DWORD e;
        fi.cb = sizeof fi; fi.path = wf; fi.f = NULL; fi.k = NULL;
        memset(wd, 0, sizeof wd); wd[0] = sizeof wd; wd[3] = 2; wd[5] = 1; wd[6] = (DWORD)(ULONG_PTR)&fi; t0 = GetTickCount(); SetLastError(0);
        r = wv(NULL, &v2, wd); e = GetLastError();
        fprintf(out, "WinVerifyTrust: 0x%08lx (last error 0x%08lx, %lu ms)   0 trusted, 800b0100 no signature, 80096010 changed, 800b0109 root not trusted\n",
                (unsigned long)r, (unsigned long)e, (unsigned long)(GetTickCount() - t0));
        {   /* the same with its details: who signed, by the record the check leaves; then the record is closed */
            typedef void *(WINAPI *PD)(HANDLE); typedef void *(WINAPI *GS)(void *, DWORD, BOOL, DWORD); typedef void *(WINAPI *GC)(void *, DWORD); typedef BOOL (WINAPI *FC)(void *); typedef void *(WINAPI *DC)(void *);
            HMODULE w = GetModuleHandleA("WINTRUST.DLL"), k = GetModuleHandleA("CRYPT32.DLL"); char name[200]; void *pd, *sg, **pc; int i;
            PD fpd = (PD)GetProcAddress(w, "WTHelperProvDataFromStateData"); GS fgs = (GS)GetProcAddress(w, "WTHelperGetProvSignerFromChain"); GC fgc = (GC)GetProcAddress(w, "WTHelperGetProvCertFromChain");
            FC ffc = (FC)GetProcAddress(k, "CertFreeCertificateContext"); DC fdc = (DC)GetProcAddress(k, "CertDuplicateCertificateContext");
            wd[7] = 1; wd[8] = 0; r = wv(NULL, &v2, wd); fprintf(out, "  with details: 0x%08lx, record %s", (unsigned long)r, wd[8] ? "there" : "none");
            pd = fpd && wd[8] ? fpd((HANDLE)(ULONG_PTR)wd[8]) : NULL; sg = fgs && pd ? fgs(pd, 0, FALSE, 0) : NULL;
            for (i = 0; fgc && sg && i < 6 && (pc = (void **)fgc(sg, i)) != NULL; i++) {
                name[0] = 0; if (pc[1] && ns) ns(pc[1], 5 /* CERT_NAME_FRIENDLY_DISPLAY_TYPE */, 0, NULL, name, sizeof name);
                if (pc[1] && fdc && ffc) ffc(fdc(pc[1]));
                fprintf(out, "%s %s", i ? " <-" : ", signed by", name[0] ? name : "?");
            }
            wd[7] = 2; r = wv(NULL, &v2, wd); fprintf(out, "; closed: 0x%08lx, record %s\n", (unsigned long)r, wd[8] ? "there" : "none");
        }
    }
}

int main(int argc, char **argv)
{
    static const struct { DWORD alg; const char *name, *want; } t[] = {
        { 0x8003, "MD5", "900150983cd24fb0d6963f7d28e17f72" },
        { 0x8004, "SHA-1", "a9993e364706816aba3e25717850c26c9cd0d89d" },
        { 0x800C, "SHA-256", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad" } };
    FILE *out; HMODULE m; ACQ acq; REL rel; CRH crh; HSD hsd; GHP ghp; DSH dsh; DUP dup; RND rnd;
    ULONG_PTR prov = 0, h, h2; BYTE val[64]; char text[140]; DWORD n, v; int i; const char *dll = argc > 2 ? argv[2] : "ADVAPI32.DLL";
    if (argc < 2) { printf("CRTEST output-file [REXSHIM.DLL path [signed-file]]\n"); return 2; }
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
    fprintf(out, "CryptAcquireContext(PROV_RSA_FULL, VERIFYCONTEXT): ok\n"); step(out, "CryptAcquireContext");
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
    step(out, "the digests");
    fprintf(out, "CryptReleaseContext: %s\n", rel(prov, 0) ? "ok" : "FAILED");
    keys(out, m, acq, crh, hsd, ghp); step(out, "the keys");
    if (argc > 3) signer(out, argv[3]);
    fclose(out);
    return 0;
}
