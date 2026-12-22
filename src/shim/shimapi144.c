/*
 * shimapi144.c - RetroExtender shim, batch 144: CryptoAPI with keys, where
 *                ADVAPI32 has none
 * by ages2001
 *
 * CryptoAPI came with Windows NT 4.0 and Windows 95 OSR2.  On NT 3.x and the
 * first Windows 95 REXSHIM's CryptAcquireContext gave a provider that hashes
 * and makes random bytes (rexhash.h, tested against the standard vectors);
 * everything with a key was refused.  Digital signatures need keys: Rufus
 * asks CRYPT32 who signed it and calls itself an "unofficial version" when
 * nobody can say.
 *
 * Now the provider has a second half: RSAENH.DLL, ReactOS's (Wine's) build
 * of Microsoft's enhanced RSA and AES provider, which RetroExtender carries
 * among its runtime DLLs.  It speaks CryptoSPI (CPAcquireContext, ...), the
 * interface below ADVAPI32, and this file is the ADVAPI32 side:
 *
 *   - plain hashes (MD5, SHA-1, SHA-2) stay in REXSHIM, so a program that
 *     only hashes loads nothing;
 *   - the first call that needs a key, a key container or another algorithm
 *     loads RSAENH.DLL (REXCORE's RexNeedDll puts it beside the program) and
 *     opens its context; a hash that is signed or verified is handed over
 *     with its value (CPSetHashParam HP_HASHVAL);
 *   - without RSAENH.DLL everything that needs a key fails with the
 *     provider's own error codes, as before.
 *
 * Also what the ReactOS CRYPT32, WINTRUST and RSAENH import from system DLLs
 * that older Windows do not have: IMAGEHLP's certificate functions,
 * RtlGUIDFromString, A_SHAInit / Update / Final, MD4Init / Update / Final.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#include "rexhash.h"

#define REXAPI
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
typedef ULONG_PTR H144;

#define E_BAD_UID        ((DWORD)0x80090001L)
#define E_BAD_HASH       ((DWORD)0x80090002L)
#define E_BAD_KEY        ((DWORD)0x80090003L)
#define E_BAD_ALGID      ((DWORD)0x80090008L)
#define E_BAD_FLAGS      ((DWORD)0x80090009L)
#define E_BAD_TYPE       ((DWORD)0x8009000AL)
#define E_BAD_HASH_STATE ((DWORD)0x8009000CL)
#define E_BAD_KEYSET     ((DWORD)0x80090016L)
#define E_PROV_TYPE      ((DWORD)0x80090017L)
#define E_BAD_PROVNAME   ((DWORD)0x80090019L)
#define F_VERIFYCONTEXT  0xF0000000UL
#define F_NEWKEYSET      0x8
#define F_DELETEKEYSET   0x10

static BOOL fail144(DWORD e) { SetLastError(e); return FALSE; }
static FARPROC adv144(const char *fn)
{
    HMODULE m = GetModuleHandleA("ADVAPI32.DLL");
    if (!m) m = LoadLibraryA("ADVAPI32.DLL");
    return m ? GetProcAddress(m, fn) : NULL;
}

/* ---- the provider DLL ---------------------------------------------------- */
typedef struct { DWORD ver; FARPROC verify, hwnd; DWORD type; BYTE *ctx; DWORD nctx; LPSTR name; } VTAB144;
static struct {
    int asked; HMODULE m;
    BOOL (WINAPI *AcquireContext)(H144 *, LPCSTR, DWORD, VTAB144 *);
    BOOL (WINAPI *ReleaseContext)(H144, DWORD);
    BOOL (WINAPI *CreateHash)(H144, DWORD, H144, DWORD, H144 *);
    BOOL (WINAPI *DestroyHash)(H144, H144);
    BOOL (WINAPI *DuplicateHash)(H144, H144, DWORD *, DWORD, H144 *);
    BOOL (WINAPI *HashData)(H144, H144, const BYTE *, DWORD, DWORD);
    BOOL (WINAPI *HashSessionKey)(H144, H144, H144, DWORD);
    BOOL (WINAPI *GetHashParam)(H144, H144, DWORD, BYTE *, DWORD *, DWORD);
    BOOL (WINAPI *SetHashParam)(H144, H144, DWORD, const BYTE *, DWORD);
    BOOL (WINAPI *SignHash)(H144, H144, DWORD, LPCWSTR, DWORD, BYTE *, DWORD *);
    BOOL (WINAPI *VerifySignature)(H144, H144, const BYTE *, DWORD, H144, LPCWSTR, DWORD);
    BOOL (WINAPI *GenKey)(H144, DWORD, DWORD, H144 *);
    BOOL (WINAPI *DeriveKey)(H144, DWORD, H144, DWORD, H144 *);
    BOOL (WINAPI *DestroyKey)(H144, H144);
    BOOL (WINAPI *DuplicateKey)(H144, H144, DWORD *, DWORD, H144 *);
    BOOL (WINAPI *ImportKey)(H144, const BYTE *, DWORD, H144, DWORD, H144 *);
    BOOL (WINAPI *ExportKey)(H144, H144, H144, DWORD, DWORD, BYTE *, DWORD *);
    BOOL (WINAPI *GetUserKey)(H144, DWORD, H144 *);
    BOOL (WINAPI *GetKeyParam)(H144, H144, DWORD, BYTE *, DWORD *, DWORD);
    BOOL (WINAPI *SetKeyParam)(H144, H144, DWORD, BYTE *, DWORD);
    BOOL (WINAPI *Encrypt)(H144, H144, H144, BOOL, DWORD, BYTE *, DWORD *, DWORD);
    BOOL (WINAPI *Decrypt)(H144, H144, H144, BOOL, DWORD, BYTE *, DWORD *);
    BOOL (WINAPI *GetProvParam)(H144, DWORD, BYTE *, DWORD *, DWORD);
    BOOL (WINAPI *SetProvParam)(H144, DWORD, BYTE *, DWORD);
} C144;
static CRITICAL_SECTION g_cs144; static LONG volatile g_csi144;
static void lock144(void) { rexl_cs_once((long *)&g_csi144, &g_cs144); EnterCriticalSection(&g_cs144); }
static BOOL WINAPI verimg144(LPCSTR f, const BYTE *sig) { (void)f; (void)sig; return TRUE; }     /* (the provider's own file) */
static void WINAPI hwnd144(HWND *w) { if (w) *w = NULL; }
static int csp144(void)
{
    static const char *const N[] = {
        "CPAcquireContext", "CPReleaseContext", "CPCreateHash", "CPDestroyHash", "CPDuplicateHash", "CPHashData", "CPHashSessionKey",
        "CPGetHashParam", "CPSetHashParam", "CPSignHash", "CPVerifySignature", "CPGenKey", "CPDeriveKey", "CPDestroyKey",
        "CPDuplicateKey", "CPImportKey", "CPExportKey", "CPGetUserKey", "CPGetKeyParam", "CPSetKeyParam", "CPEncrypt", "CPDecrypt",
        "CPGetProvParam", "CPSetProvParam" };
    lock144();
    if (!C144.asked) {
        typedef HMODULE (WINAPI *ND)(LPCSTR);
        HMODULE core = GetModuleHandleA("REXCORE.DLL"), m; ND nd = core ? (ND)(GetProcAddress)(core, "RexNeedDll") : NULL; int i; FARPROC *t = (FARPROC *)&C144.AcquireContext;
        C144.asked = 1;
        m = nd ? nd("RSAENH.DLL") : (LoadLibraryA)("RSAENH.DLL");
        for (i = 0; m && i < (int)(sizeof N / sizeof N[0]); i++) { t[i] = (GetProcAddress)(m, N[i]); if (!t[i]) { rexsh_trace("CryptoAPI: the provider lacks", N[i], 0, 0); m = NULL; } }
        C144.m = m;
        rexsh_trace("CryptoAPI: provider DLL RSAENH.DLL", m ? "loaded" : "not available", 0, 0);
    }
    LeaveCriticalSection(&g_cs144);
    return C144.m != NULL;
}

/* ---- handles -------------------------------------------------------------- */
typedef struct { DWORD magic; LONG refs; DWORD type, flags; H144 csp; char *cont; } PROV144;
typedef struct { DWORD magic; PROV144 *p; DWORD alg; int sw, done; RXH_CTX ctx; BYTE val[64]; H144 ch; } HASH144;
typedef struct { DWORD magic; PROV144 *p; H144 ck; } KEY144;
#define MP144 0x56505852UL       /* 'RXPV' */
#define MH144 0x48435852UL       /* 'RXCH' */
#define MK144 0x4B435852UL       /* 'RXCK' */
static PROV144 *prov144(H144 h) { PROV144 *p = (PROV144 *)h; return p && !IsBadReadPtr(p, sizeof *p) && p->magic == MP144 ? p : NULL; }
static HASH144 *hash144(H144 h) { HASH144 *p = (HASH144 *)h; return p && !IsBadWritePtr(p, sizeof *p) && p->magic == MH144 ? p : NULL; }
static KEY144 *key144(H144 h) { KEY144 *p = (KEY144 *)h; return p && !IsBadReadPtr(p, sizeof *p) && p->magic == MK144 ? p : NULL; }
static void *mem144(SIZE_T n) { return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n); }
static void free144(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }

/* the RSAENH half of a provider, opened when it is needed */
static BOOL open144(PROV144 *p)
{
    VTAB144 v; BOOL r;
    if (p->csp) return TRUE;
    if (!csp144()) return fail144(E_BAD_KEYSET);
    memset(&v, 0, sizeof v);
    v.ver = 3; v.verify = (FARPROC)verimg144; v.hwnd = (FARPROC)hwnd144; v.type = p->type;
    v.name = (LPSTR)(p->type == 24 ? "Microsoft Enhanced RSA and AES Cryptographic Provider" : p->type == 12 ? "Microsoft RSA SChannel Cryptographic Provider" : "Microsoft Enhanced Cryptographic Provider v1.0");
    r = C144.AcquireContext(&p->csp, p->cont, p->flags, &v);
    if (!r) p->csp = 0;
    return r;
}
static void unref144(PROV144 *p)
{
    if (rexl_add((long volatile *)&p->refs, -1) > 0) return;
    if (p->csp) C144.ReleaseContext(p->csp, 0);
    p->magic = 0; free144(p->cont); free144(p);
}
/* a hash as RSAENH's: a software one with its finished value */
static BOOL csphash144(HASH144 *h)
{
    if (h->ch) return TRUE;
    if (!open144(h->p)) return FALSE;
    if (!h->done) { rxh_final(&h->ctx, h->val); h->done = 1; }
    if (!C144.CreateHash(h->p->csp, h->alg, 0, 0, &h->ch)) { h->ch = 0; return FALSE; }
    if (!C144.SetHashParam(h->p->csp, h->ch, 2 /* HP_HASHVAL */, h->val, 0)) { C144.DestroyHash(h->p->csp, h->ch); h->ch = 0; return FALSE; }
    return TRUE;
}

/* ---- contexts -------------------------------------------------------------- */
REXAPI BOOL WINAPI rex_CryptAcquireContextA(H144 *h, LPCSTR cont, LPCSTR prov, DWORD type, DWORD flags)
{
    PROV144 *p;
    (void)prov;
    if (!h) return fail144(ERROR_INVALID_PARAMETER);
    *h = 0;
    if (type != 1 && type != 2 && type != 24 && type != 12 && type != 3 && type != 13) return fail144(E_PROV_TYPE);
    p = (PROV144 *)mem144(sizeof *p);
    if (!p) return fail144(ERROR_NOT_ENOUGH_MEMORY);
    p->magic = MP144; p->refs = 1; p->type = type; p->flags = flags;
    if (cont && *cont) { p->cont = (char *)mem144((SIZE_T)lstrlenA(cont) + 1); if (p->cont) lstrcpyA(p->cont, cont); }
    if (flags & F_DELETEKEYSET) {                              /* no handle comes back */
        BOOL r = open144(p); DWORD e = GetLastError();
        p->csp = 0; unref144(p);
        SetLastError(e);
        return r;
    }
    /* a key container: it must be there (or be made) now.  Without RSAENH a
     * context without a name still hashes, as before */
    if ((flags & F_NEWKEYSET) || (flags & F_VERIFYCONTEXT) != F_VERIFYCONTEXT) {
        if (!open144(p)) {
            DWORD e = GetLastError();
            if (C144.m || (flags & F_NEWKEYSET) || p->cont) { unref144(p); return fail144(e); }
        }
    }
    *h = (H144)p;
    return TRUE;
}
REXAPI BOOL WINAPI rex_CryptAcquireContextW(H144 *h, LPCWSTR c, LPCWSTR p, DWORD t, DWORD f)
{
    typedef BOOL (WINAPI *P)(H144 *, LPCSTR, LPCSTR, DWORD, DWORD);
    P a = (P)adv144("CryptAcquireContextA"); char x[260], y[260];
    x[0] = y[0] = 0;
    if (c) WideCharToMultiByte(CP_ACP, 0, c, -1, x, sizeof x, NULL, NULL);
    if (p) WideCharToMultiByte(CP_ACP, 0, p, -1, y, sizeof y, NULL, NULL);
    return (a ? a : rex_CryptAcquireContextA)(h, c ? x : NULL, p ? y : NULL, t, f);
}
REXAPI BOOL WINAPI rex_CryptReleaseContext(H144 h, DWORD flags)
{
    PROV144 *p = prov144(h);
    if (!p) return fail144(ERROR_INVALID_PARAMETER);
    unref144(p);
    return flags ? fail144(E_BAD_FLAGS) : TRUE;
}
REXAPI BOOL WINAPI rex_CryptContextAddRef(H144 h, DWORD *r, DWORD f)
{ PROV144 *p = prov144(h); if (!p) return fail144(ERROR_INVALID_PARAMETER); if (r || f) return fail144(ERROR_INVALID_PARAMETER); rexl_add((long volatile *)&p->refs, 1); return TRUE; }
REXAPI BOOL WINAPI rex_CryptGetProvParam(H144 h, DWORD param, BYTE *d, DWORD *n, DWORD flags)
{
    PROV144 *p = prov144(h); DWORD v, need; const char *s = NULL;
    if (!p) return fail144(ERROR_INVALID_PARAMETER);
    if (!n) return fail144(ERROR_INVALID_PARAMETER);
    if (param != 4 && param != 16 && param != 3 && param != 5) return open144(p) ? C144.GetProvParam(p->csp, param, d, n, flags) : FALSE;
    v = param == 16 ? p->type : param == 3 ? 2 /* CRYPT_IMPL_SOFTWARE */ : 0x0200;
    if (param == 4) s = p->type == 24 ? "Microsoft Enhanced RSA and AES Cryptographic Provider" : "Microsoft Enhanced Cryptographic Provider v1.0";
    need = s ? (DWORD)lstrlenA(s) + 1 : 4;
    if (!d) { *n = need; return TRUE; }
    if (*n < need) { *n = need; return fail144(ERROR_MORE_DATA); }
    memcpy(d, s ? (const void *)s : (const void *)&v, need); *n = need;
    return TRUE;
}
REXAPI BOOL WINAPI rex_CryptSetProvParam(H144 h, DWORD param, const BYTE *d, DWORD flags)
{ PROV144 *p = prov144(h); if (!p) return fail144(ERROR_INVALID_PARAMETER); return open144(p) ? C144.SetProvParam(p->csp, param, (BYTE *)d, flags) : FALSE; }

/* the providers there are */
static const struct { DWORD type; const char *name, *tname; } PR144[] = {
    { 1, "Microsoft Base Cryptographic Provider v1.0", "RSA Full (Signature and Key Exchange)" },
    { 1, "Microsoft Enhanced Cryptographic Provider v1.0", NULL },
    { 1, "Microsoft Strong Cryptographic Provider", NULL },
    { 12, "Microsoft RSA SChannel Cryptographic Provider", "RSA SChannel" },
    { 24, "Microsoft Enhanced RSA and AES Cryptographic Provider", "RSA Full and AES" }
};
static BOOL out144(const char *s, void *o, DWORD *n, int wide)
{
    DWORD k = (DWORD)(lstrlenA(s) + 1) * (wide ? 2 : 1);
    if (!n) return fail144(ERROR_INVALID_PARAMETER);
    if (!o) { *n = k; return TRUE; }
    if (*n < k) { *n = k; return fail144(ERROR_MORE_DATA); }
    if (wide) MultiByteToWideChar(CP_ACP, 0, s, -1, (LPWSTR)o, (int)(k / 2)); else lstrcpyA((LPSTR)o, s);
    *n = k;
    return TRUE;
}
static BOOL enum144(DWORD i, DWORD *type, void *o, DWORD *n, int wide, int types)
{
    DWORD k;
    for (k = 0; k < sizeof PR144 / sizeof PR144[0]; k++) {
        if (types && !PR144[k].tname) continue;
        if (i--) continue;
        if (type) *type = PR144[k].type;
        return out144(types ? PR144[k].tname : PR144[k].name, o, n, wide);
    }
    return fail144(ERROR_NO_MORE_ITEMS);
}
REXAPI BOOL WINAPI rex_CryptEnumProvidersA(DWORD i, DWORD *r, DWORD f, DWORD *t, LPSTR s, DWORD *n) { return r || f ? fail144(ERROR_INVALID_PARAMETER) : enum144(i, t, s, n, 0, 0); }
REXAPI BOOL WINAPI rex_CryptEnumProvidersW(DWORD i, DWORD *r, DWORD f, DWORD *t, LPWSTR s, DWORD *n) { return r || f ? fail144(ERROR_INVALID_PARAMETER) : enum144(i, t, s, n, 1, 0); }
REXAPI BOOL WINAPI rex_CryptEnumProviderTypesA(DWORD i, DWORD *r, DWORD f, DWORD *t, LPSTR s, DWORD *n) { return r || f ? fail144(ERROR_INVALID_PARAMETER) : enum144(i, t, s, n, 0, 1); }
REXAPI BOOL WINAPI rex_CryptEnumProviderTypesW(DWORD i, DWORD *r, DWORD f, DWORD *t, LPWSTR s, DWORD *n) { return r || f ? fail144(ERROR_INVALID_PARAMETER) : enum144(i, t, s, n, 1, 1); }
static BOOL def144(DWORD t, void *o, DWORD *n, int wide)
{ return t == 1 ? out144(PR144[2].name, o, n, wide) : t == 12 ? out144(PR144[3].name, o, n, wide) : t == 24 ? out144(PR144[4].name, o, n, wide) : fail144(E_PROV_TYPE); }
REXAPI BOOL WINAPI rex_CryptGetDefaultProviderA(DWORD t, DWORD *r, DWORD f, LPSTR s, DWORD *n) { (void)r; (void)f; return def144(t, s, n, 0); }
REXAPI BOOL WINAPI rex_CryptGetDefaultProviderW(DWORD t, DWORD *r, DWORD f, LPWSTR s, DWORD *n) { (void)r; (void)f; return def144(t, s, n, 1); }

/* ---- hashes ----------------------------------------------------------------- */
static HASH144 *newhash144(PROV144 *p, DWORD alg)
{
    HASH144 *h = (HASH144 *)mem144(sizeof *h);
    if (!h) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    h->magic = MH144; h->p = p; h->alg = alg; rexl_add((long volatile *)&p->refs, 1);
    return h;
}
REXAPI BOOL WINAPI rex_CryptCreateHash(H144 ph, DWORD alg, H144 key, DWORD flags, H144 *out)
{
    PROV144 *p = prov144(ph); KEY144 *k = NULL; HASH144 *h; int a;
    if (out) *out = 0;
    if (!p) return fail144(E_BAD_UID);
    if (!out) return fail144(ERROR_INVALID_PARAMETER);
    if (flags) return fail144(E_BAD_FLAGS);
    if (key && (k = key144(key)) == NULL) return fail144(E_BAD_KEY);
    switch (alg) {
    case 0x8003: a = RXH_MD5; break;    case 0x8004: a = RXH_SHA1; break;
    case 0x800C: a = RXH_SHA256; break; case 0x800D: a = RXH_SHA384; break;
    case 0x800E: a = RXH_SHA512; break; default: a = -1;
    }
    if (a >= 0 && !k) {
        h = newhash144(p, alg);
        if (!h) return FALSE;
        h->sw = 1; rxh_init(&h->ctx, a);
    } else {
        H144 ch;                                              /* MAC, HMAC, MD2, MD4, the TLS ones */
        if (!open144(p)) return fail144(k ? E_BAD_KEY : E_BAD_ALGID);
        if (!C144.CreateHash(p->csp, alg, k ? k->ck : 0, 0, &ch)) return FALSE;
        h = newhash144(p, alg);
        if (!h) { C144.DestroyHash(p->csp, ch); return FALSE; }
        h->ch = ch;
    }
    *out = (H144)h;
    return TRUE;
}
REXAPI BOOL WINAPI rex_CryptDestroyHash(H144 hh)
{
    HASH144 *h = hash144(hh);
    if (!h) return fail144(E_BAD_HASH);
    if (h->ch) C144.DestroyHash(h->p->csp, h->ch);
    h->magic = 0; unref144(h->p); free144(h);
    return TRUE;
}
REXAPI BOOL WINAPI rex_CryptDuplicateHash(H144 hh, DWORD *res, DWORD flags, H144 *out)
{
    HASH144 *h = hash144(hh), *d;
    if (!h) return fail144(E_BAD_HASH);
    if (!out) return fail144(ERROR_INVALID_PARAMETER);
    d = newhash144(h->p, h->alg);
    if (!d) return FALSE;
    d->sw = h->sw; d->done = h->done; d->ctx = h->ctx; memcpy(d->val, h->val, sizeof d->val);
    if (!h->sw && !C144.DuplicateHash(h->p->csp, h->ch, res, flags, &d->ch)) { DWORD e = GetLastError(); d->magic = 0; unref144(d->p); free144(d); return fail144(e); }
    *out = (H144)d;
    return TRUE;
}
REXAPI BOOL WINAPI rex_CryptHashData(H144 hh, const BYTE *d, DWORD n, DWORD flags)
{
    HASH144 *h = hash144(hh);
    if (!h) return fail144(E_BAD_HASH);
    if (!h->sw) return C144.HashData(h->p->csp, h->ch, d, n, flags);
    if (flags) return fail144(E_BAD_FLAGS);
    if (h->done) return fail144(E_BAD_HASH_STATE);             /* the value has been taken */
    if (n && !d) return fail144(ERROR_INVALID_PARAMETER);
    rxh_update(&h->ctx, d, n);
    return TRUE;
}
REXAPI BOOL WINAPI rex_CryptHashSessionKey(H144 hh, H144 kh, DWORD flags)
{
    HASH144 *h = hash144(hh); KEY144 *k = key144(kh);
    if (!h) return fail144(E_BAD_HASH);
    if (!k) return fail144(E_BAD_KEY);
    if (h->sw) {                                              /* the key's own bytes (little-endian, as CryptHashSessionKey does) */
        BYTE b[600]; DWORD n = sizeof b, l; BOOL r;
        if (!C144.ExportKey(k->p->csp, k->ck, 0, 8 /* PLAINTEXTKEYBLOB */, 0, b, &n)) return FALSE;
        l = *(DWORD *)(b + 8);
        r = l <= n - 12 && rex_CryptHashData(hh, b + 12, l, 0);
        memset(b, 0, sizeof b);
        return r;
    }
    return C144.HashSessionKey(h->p->csp, h->ch, k->ck, flags);
}
REXAPI BOOL WINAPI rex_CryptGetHashParam(H144 hh, DWORD param, BYTE *d, DWORD *n, DWORD flags)
{
    HASH144 *h = hash144(hh); DWORD size, need, v;
    if (!h) return fail144(E_BAD_HASH);
    if (!h->sw) return C144.GetHashParam(h->p->csp, h->ch, param, d, n, flags);
    if (!n) return fail144(ERROR_INVALID_PARAMETER);
    size = rxh_size(h->ctx.alg);
    switch (param) {
    case 1: need = 4; v = h->alg; break;                       /* HP_ALGID */
    case 4: need = 4; v = size; break;                         /* HP_HASHSIZE */
    case 2: need = size; v = 0; break;                         /* HP_HASHVAL */
    default: return fail144(E_BAD_TYPE);
    }
    if (!d) { *n = need; return TRUE; }
    if (*n < need) { *n = need; return fail144(ERROR_MORE_DATA); }
    if (param == 2) {
        if (!h->done) { rxh_final(&h->ctx, h->val); h->done = 1; }
        memcpy(d, h->val, size);
    } else memcpy(d, &v, 4);
    *n = need;
    return TRUE;
}
REXAPI BOOL WINAPI rex_CryptSetHashParam(H144 hh, DWORD param, const BYTE *d, DWORD flags)
{
    HASH144 *h = hash144(hh);
    if (!h) return fail144(E_BAD_HASH);
    if (!h->sw) return C144.SetHashParam(h->p->csp, h->ch, param, d, flags);
    if (param != 2 || !d) return fail144(E_BAD_TYPE);           /* HP_HASHVAL: a value computed elsewhere */
    memcpy(h->val, d, rxh_size(h->ctx.alg)); h->done = 1;
    if (h->ch) { C144.DestroyHash(h->p->csp, h->ch); h->ch = 0; }
    return TRUE;
}
static BOOL sign144(H144 hh, DWORD spec, LPCWSTR desc, DWORD flags, BYTE *sig, DWORD *n)
{
    HASH144 *h = hash144(hh);
    if (!h) return fail144(E_BAD_HASH);
    if (!n) return fail144(ERROR_INVALID_PARAMETER);
    return csphash144(h) ? C144.SignHash(h->p->csp, h->ch, spec, desc, flags, sig, n) : FALSE;
}
REXAPI BOOL WINAPI rex_CryptSignHashA(H144 h, DWORD spec, LPCSTR desc, DWORD flags, BYTE *sig, DWORD *n)
{
    WCHAR w[260]; w[0] = 0;
    if (desc) MultiByteToWideChar(CP_ACP, 0, desc, -1, w, 260);
    return sign144(h, spec, desc ? w : NULL, flags, sig, n);
}
REXAPI BOOL WINAPI rex_CryptSignHashW(H144 h, DWORD spec, LPCWSTR desc, DWORD flags, BYTE *sig, DWORD *n)
{
    typedef BOOL (WINAPI *P)(H144, DWORD, LPCSTR, DWORD, BYTE *, DWORD *);
    P a = (P)adv144("CryptSignHashA");
    if (a) { char s[260]; s[0] = 0; if (desc) WideCharToMultiByte(CP_ACP, 0, desc, -1, s, sizeof s, NULL, NULL); return a(h, spec, desc ? s : NULL, flags, sig, n); }
    return sign144(h, spec, desc, flags, sig, n);
}
static BOOL verify144(H144 hh, const BYTE *sig, DWORD n, H144 kh, LPCWSTR desc, DWORD flags)
{
    HASH144 *h = hash144(hh); KEY144 *k = key144(kh);
    if (!h) return fail144(E_BAD_HASH);
    if (!k) return fail144(E_BAD_KEY);
    /* key and hash of two contexts: the key's is as good as the hash's */
    if (h->sw && h->p != k->p) {
        HASH144 t = *h; BOOL r;
        t.p = k->p; t.ch = 0;
        if (!csphash144(&t)) return FALSE;
        r = C144.VerifySignature(k->p->csp, t.ch, sig, n, k->ck, desc, flags);
        { DWORD e = GetLastError(); C144.DestroyHash(k->p->csp, t.ch); SetLastError(e); }
        return r;
    }
    return csphash144(h) ? C144.VerifySignature(h->p->csp, h->ch, sig, n, k->ck, desc, flags) : FALSE;
}
REXAPI BOOL WINAPI rex_CryptVerifySignatureA(H144 h, const BYTE *sig, DWORD n, H144 k, LPCSTR desc, DWORD flags)
{
    WCHAR w[260]; w[0] = 0;
    if (desc) MultiByteToWideChar(CP_ACP, 0, desc, -1, w, 260);
    return verify144(h, sig, n, k, desc ? w : NULL, flags);
}
REXAPI BOOL WINAPI rex_CryptVerifySignatureW(H144 h, const BYTE *sig, DWORD n, H144 k, LPCWSTR desc, DWORD flags)
{
    typedef BOOL (WINAPI *P)(H144, const BYTE *, DWORD, H144, LPCSTR, DWORD);
    P a = (P)adv144("CryptVerifySignatureA");
    if (a) { char s[260]; s[0] = 0; if (desc) WideCharToMultiByte(CP_ACP, 0, desc, -1, s, sizeof s, NULL, NULL); return a(h, sig, n, k, desc ? s : NULL, flags); }
    return verify144(h, sig, n, k, desc, flags);
}

/* ---- keys -------------------------------------------------------------------- */
static BOOL newkey144(PROV144 *p, BOOL ok, H144 ck, H144 *out)
{
    KEY144 *k;
    if (!ok) return FALSE;
    k = (KEY144 *)mem144(sizeof *k);
    if (!k) { C144.DestroyKey(p->csp, ck); return fail144(ERROR_NOT_ENOUGH_MEMORY); }
    k->magic = MK144; k->p = p; k->ck = ck; rexl_add((long volatile *)&p->refs, 1);
    *out = (H144)k;
    return TRUE;
}
REXAPI BOOL WINAPI rex_CryptGenKey(H144 h, DWORD alg, DWORD flags, H144 *out)
{
    PROV144 *p = prov144(h); H144 ck = 0; BOOL r;
    if (!p) return fail144(E_BAD_UID);
    if (!out) return fail144(ERROR_INVALID_PARAMETER);
    if (!open144(p)) return FALSE;
    r = C144.GenKey(p->csp, alg, flags, &ck);
    return newkey144(p, r, ck, out);
}
REXAPI BOOL WINAPI rex_CryptDeriveKey(H144 h, DWORD alg, H144 hh, DWORD flags, H144 *out)
{
    PROV144 *p = prov144(h); HASH144 *b = hash144(hh); H144 ck = 0; BOOL r;
    if (!p) return fail144(E_BAD_UID);
    if (!b) return fail144(E_BAD_HASH);
    if (!out) return fail144(ERROR_INVALID_PARAMETER);
    if (!open144(p) || !csphash144(b)) return FALSE;
    r = C144.DeriveKey(p->csp, alg, b->ch, flags, &ck);
    return newkey144(p, r, ck, out);
}
REXAPI BOOL WINAPI rex_CryptImportKey(H144 h, const BYTE *d, DWORD n, H144 pub, DWORD flags, H144 *out)
{
    PROV144 *p = prov144(h); KEY144 *k = NULL; H144 ck = 0; BOOL r;
    if (!p) return fail144(E_BAD_UID);
    if (pub && (k = key144(pub)) == NULL) return fail144(E_BAD_KEY);
    if (!out) return fail144(ERROR_INVALID_PARAMETER);
    if (!open144(p)) return FALSE;
    r = C144.ImportKey(p->csp, d, n, k ? k->ck : 0, flags, &ck);
    return newkey144(p, r, ck, out);
}
REXAPI BOOL WINAPI rex_CryptExportKey(H144 kh, H144 ex, DWORD type, DWORD flags, BYTE *d, DWORD *n)
{
    KEY144 *k = key144(kh), *e = NULL;
    if (!k || (ex && (e = key144(ex)) == NULL)) return fail144(E_BAD_KEY);
    return C144.ExportKey(k->p->csp, k->ck, e ? e->ck : 0, type, flags, d, n);
}
REXAPI BOOL WINAPI rex_CryptGetUserKey(H144 h, DWORD spec, H144 *out)
{
    PROV144 *p = prov144(h); H144 ck = 0; BOOL r;
    if (!p) return fail144(E_BAD_UID);
    if (!out) return fail144(ERROR_INVALID_PARAMETER);
    if (!open144(p)) return FALSE;
    r = C144.GetUserKey(p->csp, spec, &ck);
    return newkey144(p, r, ck, out);
}
REXAPI BOOL WINAPI rex_CryptDuplicateKey(H144 kh, DWORD *res, DWORD flags, H144 *out)
{
    KEY144 *k = key144(kh); H144 ck = 0; BOOL r;
    if (!k) return fail144(E_BAD_KEY);
    if (!out) return fail144(ERROR_INVALID_PARAMETER);
    r = C144.DuplicateKey(k->p->csp, k->ck, res, flags, &ck);
    return newkey144(k->p, r, ck, out);
}
REXAPI BOOL WINAPI rex_CryptDestroyKey(H144 kh)
{
    KEY144 *k = key144(kh);
    if (!k) return fail144(ERROR_INVALID_HANDLE);
    C144.DestroyKey(k->p->csp, k->ck);
    k->magic = 0; unref144(k->p); free144(k);
    return TRUE;
}
REXAPI BOOL WINAPI rex_CryptGetKeyParam(H144 kh, DWORD param, BYTE *d, DWORD *n, DWORD flags)
{ KEY144 *k = key144(kh); return k ? C144.GetKeyParam(k->p->csp, k->ck, param, d, n, flags) : fail144(E_BAD_KEY); }
REXAPI BOOL WINAPI rex_CryptSetKeyParam(H144 kh, DWORD param, const BYTE *d, DWORD flags)
{ KEY144 *k = key144(kh); return k ? C144.SetKeyParam(k->p->csp, k->ck, param, (BYTE *)d, flags) : fail144(E_BAD_KEY); }
/* a hash given with the data covers the plain text: hashed here, before or after */
REXAPI BOOL WINAPI rex_CryptEncrypt(H144 kh, H144 hh, BOOL final, DWORD flags, BYTE *d, DWORD *n, DWORD cap)
{
    KEY144 *k = key144(kh);
    if (!k) return fail144(E_BAD_KEY);
    if (hh && d && n && !rex_CryptHashData(hh, d, *n, 0)) return FALSE;
    return C144.Encrypt(k->p->csp, k->ck, 0, final, flags, d, n, cap);
}
REXAPI BOOL WINAPI rex_CryptDecrypt(H144 kh, H144 hh, BOOL final, DWORD flags, BYTE *d, DWORD *n)
{
    KEY144 *k = key144(kh);
    if (!k) return fail144(E_BAD_KEY);
    if (!C144.Decrypt(k->p->csp, k->ck, 0, final, flags, d, n)) return FALSE;
    return hh ? rex_CryptHashData(hh, d, *n, 0) : TRUE;
}

/* ---- IMAGEHLP: the certificates at the end of an image ----------------------- */
typedef struct { DWORD len; WORD rev, type; } WCERT144;       /* WIN_CERTIFICATE without its data */
static BOOL rd144(HANDLE f, DWORD at, void *b, DWORD n)
{ DWORD g = 0; return SetFilePointer(f, (LONG)at, NULL, FILE_BEGIN) != 0xFFFFFFFFUL && ReadFile(f, b, n, &g, NULL) && g == n; }
/* the security directory: file offset and size (0: none) */
static int secdir144(HANDLE f, DWORD *at, DWORD *size)
{
    BYTE h[0x40], nt[0x18 + 0x70 + 5 * 8]; DWORD o, dd;
    *at = *size = 0;
    if (!rd144(f, 0, h, sizeof h) || h[0] != 'M' || h[1] != 'Z') { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    o = *(DWORD *)(h + 0x3C);
    if (!rd144(f, o, nt, sizeof nt) || memcmp(nt, "PE\0\0", 4)) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    dd = 0x18 + (*(WORD *)(nt + 0x18) == 0x20B ? 0x70 : 0x60) + 4 * 8;
    *at = *(DWORD *)(nt + dd); *size = *(DWORD *)(nt + dd + 4);
    return 1;
}
/* certificate number idx: its file offset and length */
static int cert144(HANDLE f, DWORD idx, DWORD *at, DWORD *len)
{
    DWORD o, size, end; WCERT144 c;
    if (!secdir144(f, &o, &size)) return 0;
    end = o + size;
    while (o && o + sizeof c <= end) {
        if (!rd144(f, o, &c, sizeof c) || c.len < sizeof c) break;
        if (!idx--) { *at = o; *len = c.len; return 1; }
        o += (c.len + 7) & ~7UL;
    }
    SetLastError(ERROR_INVALID_PARAMETER);
    return 0;
}
REXAPI BOOL WINAPI rex_ImageGetCertificateHeader(HANDLE f, DWORD idx, WCERT144 *c)
{ DWORD at, len; return c && cert144(f, idx, &at, &len) && rd144(f, at, c, sizeof *c); }
REXAPI BOOL WINAPI rex_ImageGetCertificateData(HANDLE f, DWORD idx, WCERT144 *c, DWORD *need)
{
    DWORD at, len;
    if (!need) return fail144(ERROR_INVALID_PARAMETER);
    if (!cert144(f, idx, &at, &len)) return FALSE;
    if (*need < len) { *need = len; return fail144(ERROR_INSUFFICIENT_BUFFER); }
    if (!c) return fail144(ERROR_INVALID_PARAMETER);
    *need = len;
    return rd144(f, at, c, len);
}
REXAPI BOOL WINAPI rex_ImageEnumerateCertificates(HANDLE f, WORD type, DWORD *count, DWORD *ids, DWORD n)
{
    DWORD i, k = 0, at, len; WCERT144 c;
    if (!count) return fail144(ERROR_INVALID_PARAMETER);
    *count = 0;
    if (!secdir144(f, &at, &len)) return FALSE;
    for (i = 0; cert144(f, i, &at, &len); i++) {
        if (!rd144(f, at, &c, sizeof c)) return FALSE;
        if (type != 0xFF && c.type != type) continue;                          /* CERT_SECTION_TYPE_ANY */
        if (ids && k < n) ids[k] = i;
        k++;
    }
    *count = k;
    return TRUE;
}
REXAPI BOOL WINAPI rex_ImageAddCertificate(HANDLE f, WCERT144 *c, DWORD *idx) { (void)f; (void)c; (void)idx; return fail144(ERROR_NOT_SUPPORTED); }
REXAPI BOOL WINAPI rex_ImageRemoveCertificate(HANDLE f, DWORD idx) { (void)f; (void)idx; return fail144(ERROR_NOT_SUPPORTED); }

/* ---- WINTRUST ---------------------------------------------------------------
 * WinVerifyTrust of the runtime DLL answers GetLastError() when it finds no
 * trust provider for the action - and nothing has set that: 0, "trusted"
 * (measured with CRTEST on NT 3.1 before the providers were registered: 0 for
 * a file nobody had looked at).  It is set beforehand here, so that a machine
 * without the providers says TRUST_E_PROVIDER_UNKNOWN.  Only where the system
 * has no WINTRUST.DLL of its own (rexhost.h rexh_trust is the same test). */
int rexsh_trust_override(const char *name)
{
    static int own = -1;
    if (lstrcmpA(name, "WinVerifyTrust")) return 0;
    if (own < 0) {
        char p[MAX_PATH + 16]; int n = (int)GetSystemDirectoryA(p, MAX_PATH);
        lstrcpyA(p + (n > 0 ? n : 0), "\\WINTRUST.DLL");
        own = GetFileAttributesA(p) != 0xFFFFFFFFUL;
    }
    return !own;
}
REXAPI LONG WINAPI rex_WinVerifyTrust(HWND w, const GUID *act, void *data)
{
    typedef HMODULE (WINAPI *ND)(LPCSTR);
    typedef LONG (WINAPI *WV)(HWND, const GUID *, void *);
    HMODULE m = GetModuleHandleA("WINTRUST.DLL"), core; WV f; LONG r;
    if (!m && (core = GetModuleHandleA("REXCORE.DLL")) != NULL) { ND nd = (ND)(GetProcAddress)(core, "RexNeedDll"); if (nd) m = nd("WINTRUST.DLL"); }
    f = m ? (WV)GetProcAddress(m, "WinVerifyTrust") : NULL;
    if (!f) { SetLastError(0x800B0001UL); return (LONG)0x800B0001L; }              /* TRUST_E_PROVIDER_UNKNOWN */
    SetLastError(0x800B0001UL);
    r = f(w, act, data);
    rexsh_trace("WinVerifyTrust", "", (DWORD)r, 0);
    return r;
}

/* ---- NTDLL, ADVAPI32: what the runtime DLLs import --------------------------- */
typedef struct { WORD n, max; LPWSTR s; } USTR144;
REXAPI LONG WINAPI rex_RtlGUIDFromString(const USTR144 *u, GUID *g)
{
    static const signed char at[16] = { 7, 5, 3, 1, 12, 10, 17, 15, 20, 22, 25, 27, 29, 31, 33, 35 }; int i; BYTE *b = (BYTE *)g;
    if (!u || !g || u->n < 76 || !u->s || u->s[0] != '{' || u->s[37] != '}' || u->s[9] != '-' || u->s[14] != '-' || u->s[19] != '-' || u->s[24] != '-') return (LONG)0xC000000DL;
    for (i = 0; i < 16; i++) {
        int k, v = 0;
        for (k = 0; k < 2; k++) {
            WCHAR c = u->s[at[i] + k]; int d = c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1;
            if (d < 0) return (LONG)0xC000000DL;
            v = v * 16 + d;
        }
        b[i] = (BYTE)v;
    }
    return 0;
}
/* SHA-1 in the caller's 116 bytes: { ULONG unknown[6]; state[5]; count[2]; BYTE buffer[64]; } */
typedef struct { DWORD x[6], st[5], cnt[2]; BYTE b[64]; } SHA144;
REXAPI void WINAPI rex_A_SHAInit(SHA144 *c)
{ c->st[0] = 0x67452301UL; c->st[1] = 0xEFCDAB89UL; c->st[2] = 0x98BADCFEUL; c->st[3] = 0x10325476UL; c->st[4] = 0xC3D2E1F0UL; c->cnt[0] = c->cnt[1] = 0; }
REXAPI void WINAPI rex_A_SHAUpdate(SHA144 *c, const BYTE *d, UINT n)
{
    UINT u = (c->cnt[1] >> 3) & 63, k; DWORD o = c->cnt[1];          /* the bit count: high part first */
    c->cnt[1] += n << 3; if (c->cnt[1] < o) c->cnt[0]++; c->cnt[0] += n >> 29;
    while (n) {
        k = 64 - u; if (k > n) k = n;
        memcpy(c->b + u, d, k); u += k; d += k; n -= k;
        if (u == 64) { rxh_sha1_block((rxh_u32 *)c->st, c->b); u = 0; }
    }
}
REXAPI void WINAPI rex_A_SHAFinal(SHA144 *c, DWORD *out)
{
    BYTE l[8], p = 0x80, z = 0; int i;
    for (i = 0; i < 4; i++) { l[i] = (BYTE)(c->cnt[0] >> (24 - 8 * i)); l[4 + i] = (BYTE)(c->cnt[1] >> (24 - 8 * i)); }
    rex_A_SHAUpdate(c, &p, 1);
    while (((c->cnt[1] >> 3) & 63) != 56) rex_A_SHAUpdate(c, &z, 1);
    rex_A_SHAUpdate(c, l, 8);
    for (i = 0; i < 20; i++) ((BYTE *)out)[i] = (BYTE)(c->st[i / 4] >> (24 - 8 * (i % 4)));
    rex_A_SHAInit(c);
}
/* MD4 (RFC 1320); the structure is NTDLL's: { DWORD i[2], buf[4]; BYTE in[64], digest[16]; } */
typedef struct { DWORD i[2], h[4]; BYTE b[64], dig[16]; } MD4144;
#define RL144(x, n) (((x) << (n)) | ((x) >> (32 - (n))))
static void md4blk144(DWORD *h, const BYTE *p)
{
    static const BYTE s1[4] = { 3, 7, 11, 19 }, s2[4] = { 3, 5, 9, 13 }, s3[4] = { 3, 9, 11, 15 };
    static const BYTE o3[16] = { 0, 8, 4, 12, 2, 10, 6, 14, 1, 9, 5, 13, 3, 11, 7, 15 };
    DWORD x[16], v[4]; int i, r;
    for (i = 0; i < 16; i++) x[i] = p[4 * i] | ((DWORD)p[4 * i + 1] << 8) | ((DWORD)p[4 * i + 2] << 16) | ((DWORD)p[4 * i + 3] << 24);
    memcpy(v, h, sizeof v);
    for (r = 0; r < 3; r++) for (i = 0; i < 16; i++) {
        int a = (16 - i) & 3, b = (a + 1) & 3, c = (a + 2) & 3, d = (a + 3) & 3; DWORD f, t;
        if (r == 0) { f = (v[b] & v[c]) | (~v[b] & v[d]); t = v[a] + f + x[i]; v[a] = RL144(t, s1[i & 3]); }
        else if (r == 1) { f = (v[b] & v[c]) | (v[b] & v[d]) | (v[c] & v[d]); t = v[a] + f + x[(i >> 2) + 4 * (i & 3)] + 0x5A827999UL; v[a] = RL144(t, s2[i & 3]); }
        else { f = v[b] ^ v[c] ^ v[d]; t = v[a] + f + x[o3[i]] + 0x6ED9EBA1UL; v[a] = RL144(t, s3[i & 3]); }
    }
    for (i = 0; i < 4; i++) h[i] += v[i];
}
REXAPI void WINAPI rex_MD4Init(MD4144 *c)
{ c->i[0] = c->i[1] = 0; c->h[0] = 0x67452301UL; c->h[1] = 0xEFCDAB89UL; c->h[2] = 0x98BADCFEUL; c->h[3] = 0x10325476UL; }
REXAPI void WINAPI rex_MD4Update(MD4144 *c, const BYTE *d, UINT n)
{
    UINT u = (c->i[0] >> 3) & 63, k; DWORD o = c->i[0];
    c->i[0] += n << 3; if (c->i[0] < o) c->i[1]++; c->i[1] += n >> 29;
    while (n) {
        k = 64 - u; if (k > n) k = n;
        memcpy(c->b + u, d, k); u += k; d += k; n -= k;
        if (u == 64) { md4blk144(c->h, c->b); u = 0; }
    }
}
REXAPI void WINAPI rex_MD4Final(MD4144 *c)
{
    BYTE l[8], p = 0x80, z = 0;
    memcpy(l, c->i, 8);
    rex_MD4Update(c, &p, 1);
    while (((c->i[0] >> 3) & 63) != 56) rex_MD4Update(c, &z, 1);
    rex_MD4Update(c, l, 8);
    memcpy(c->dig, c->h, 16);
}
