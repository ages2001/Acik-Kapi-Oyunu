/*
 * shimapi246.c - RetroExtender shim, batch 246: the signature of a file REX
 *                prepared is that of its original
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * A program REXLDR prepared in place is another file to whoever checks its
 * signature, and programs check their own: Rufus 4.16 asks "This version of
 * Rufus was not produced by its official developer(s)" (seen on Windows 95; on
 * NT 3.x every file function is REXSHIM's and shows the original anyway).  The
 * checks open the file themselves, by its path, out of the reach of REXCORE's
 * hook for a program's own file:
 *   CryptQueryObject                    the certificate in a file
 *   WinVerifyTrust, WinVerifyTrustEx    whether the file is what was signed
 * get the path of the original (shimapi167.c, rexsh_orig_w), on every system,
 * and then go on to the system's functions or REXNET.DLL's.  Nothing else is
 * changed: what those say about the original is the answer.  A file that is
 * not REX's work is passed on as it is.
 *
 * On Windows XP the messages signed with SHA-256, which its functions refuse,
 * are read as well (below; CryptMsgOpenToDecode is bound there for it).
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI
#define CAP246 (MAX_PATH * 2)
const WCHAR *rexsh_orig_w(const WCHAR *p, WCHAR *out);          /* shimapi167.c */
ULONG_PTR WINAPI rexn_CryptQueryObject(ULONG_PTR, ULONG_PTR, ULONG_PTR, ULONG_PTR, ULONG_PTR, ULONG_PTR, ULONG_PTR, ULONG_PTR, ULONG_PTR, ULONG_PTR, ULONG_PTR);     /* shimapi180.c */
ULONG_PTR WINAPI rexn_WinVerifyTrust(ULONG_PTR, ULONG_PTR, ULONG_PTR);
ULONG_PTR WINAPI rexn_WinVerifyTrustEx(ULONG_PTR, ULONG_PTR, ULONG_PTR);

typedef struct { DWORD cb; LPCWSTR path; HANDLE file; void *subject; } FILEINFO246;                                             /* WINTRUST_FILE_INFO */
typedef struct { DWORD cb; void *policy, *sip; DWORD ui, revoke, choice; void *what; DWORD action; HANDLE state; } TRUST246;       /* the first fields of WINTRUST_DATA */
#define BY_FILE 1       /* CERT_QUERY_OBJECT_FILE, WTD_CHOICE_FILE */
#define CLOSE246 2      /* WTD_STATEACTION_CLOSE */

/* ---- Windows XP and Server 2003 -------------------------------------------------
 * Their CRYPT32 hashes the message with a provider of type PROV_RSA_FULL, and
 * that has no SHA-256: every program signed today was "not signed" (measured
 * on XP SP3: CryptMsgUpdate 80090008, CryptQueryObject 80092009,
 * WinVerifyTrust 8009200d; Rufus asked whether it was a copy of somebody
 * else).  The provider of type PROV_RSA_AES has it, and the same functions
 * read and check the message with it: it is handed to them.  So everything a
 * program gets - message, store, certificates - stays the system's own. */
ULONG_PTR WINAPI rexn_CryptMsgOpenToDecode(ULONG_PTR, ULONG_PTR, ULONG_PTR, ULONG_PTR, ULONG_PTR, ULONG_PTR);
int rexsh_oldcrypt(const char *fn); HMODULE rexsh_net_module(void); void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
#define MSG_BADALG 0x80090008UL /* NTE_BAD_ALGID */
#define MSG_BAD    0x8009200DUL /* CRYPT_E_BAD_MSG */
#define ENC246     0x10001UL    /* X509_ASN_ENCODING | PKCS_7_ASN_ENCODING */
static int xp246(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 5 && HIBYTE(LOWORD(v)) >= 1 && !rexsh_oldcrypt("CryptQueryObject"); }
static FARPROC f246(const char *dll, const char *fn) { HMODULE m = GetModuleHandleA(dll); if (!m) m = rexsh_host_lib(dll); return m ? GetProcAddress(m, fn) : NULL; }
static ULONG_PTR aes246(void)                                   /* (one for the process, as the system keeps its own) */
{
    typedef BOOL (WINAPI *P)(ULONG_PTR *, LPCSTR, LPCSTR, DWORD, DWORD); static ULONG_PTR volatile prov; static int tried; ULONG_PTR h = 0; P p; DWORD e = GetLastError();
    if (!tried) {
        p = (P)f246("ADVAPI32.DLL", "CryptAcquireContextA");
        if (p && p(&h, NULL, NULL, 24 /* PROV_RSA_AES */, 0xF0000000UL /* CRYPT_VERIFYCONTEXT */)) prov = h;       /* (two threads at once: one provider more stays open, both are good) */
        tried = 1;
    }
    SetLastError(e);
    return prov;
}
REXAPI HANDLE WINAPI rexo_CryptMsgOpenToDecode(DWORD enc, DWORD fl, DWORD type, ULONG_PTR prov, void *rcpt, void *stream)
{
    if (!prov && xp246()) prov = aes246();
    return (HANDLE)rexn_CryptMsgOpenToDecode(enc, fl, type, prov, (ULONG_PTR)rcpt, (ULONG_PTR)stream);
}
/* the signed message of a file, as the system's own part for this kind of file (programs, cabinets, installer packages, catalogs) finds it */
static BYTE *message246(const WCHAR *file, DWORD *n)
{
    typedef BOOL (WINAPI *RS)(LPCWSTR, HANDLE, GUID *); typedef BOOL (WINAPI *SL)(const GUID *, DWORD, void *);
    typedef struct { DWORD cb; GUID *g; HANDLE f; LPCWSTR path, name; DWORD r1, ver; ULONG_PTR prov; struct { LPSTR oid; DWORD n; BYTE *p; } alg; DWORD fl, enc, r2, capi, sec, idx, un; void *client; } SUBJ;    /* SIP_SUBJECTINFO */
    typedef struct { DWORD cb; HANDLE sip; BOOL (WINAPI *get)(SUBJ *, DWORD *, DWORD, DWORD *, BYTE *); void *put, *make, *verify, *remove; } SIP;                               /* SIP_DISPATCH_INFO */
    RS rs = (RS)f246("CRYPT32.DLL", "CryptSIPRetrieveSubjectGuid"); SL sl = (SL)f246("CRYPT32.DLL", "CryptSIPLoad"); GUID g; SIP sip; SUBJ s; DWORD enc = 0; BYTE *b;
    memset(&sip, 0, sizeof sip); sip.cb = sizeof sip; memset(&s, 0, sizeof s); s.cb = sizeof s; s.g = &g; s.path = s.name = file; *n = 0;
    if (!rs || !sl || !rs(file, NULL, &g) || !sl(&g, 0, &sip) || !sip.get) return NULL;
    if (!sip.get(&s, &enc, 0, n, NULL) || !*n || !(b = (BYTE *)HeapAlloc(GetProcessHeap(), 0, *n))) return NULL;
    if (sip.get(&s, &enc, 0, n, b)) return b;
    HeapFree(GetProcessHeap(), 0, b);
    return NULL;
}
static BYTE *whole246(const WCHAR *file, DWORD *n)
{
    HANDLE h = CreateFileW(file, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); DWORD k, got = 0; BYTE *b = NULL;
    if (h == INVALID_HANDLE_VALUE) return NULL;
    k = GetFileSize(h, NULL);
    if (k && k < 0x4000000UL && (b = (BYTE *)HeapAlloc(GetProcessHeap(), 0, k)) != NULL && (!ReadFile(h, b, k, &got, NULL) || got != k)) { HeapFree(GetProcessHeap(), 0, b); b = NULL; }
    CloseHandle(h);
    *n = k;
    return b;
}
#define C_SIGNED 8      /* CERT_QUERY_CONTENT_PKCS7_SIGNED */
#define C_EMBED  10     /* CERT_QUERY_CONTENT_PKCS7_SIGNED_EMBED */
typedef struct { DWORD n; BYTE *p; } BLOB246;
static BOOL query246(DWORD t, const void *o, DWORD ct, DWORD *enc, DWORD *con, DWORD *fmt, HANDLE *store, HANDLE *msg, void **ctx)
{
    typedef BOOL (WINAPI *MU)(HANDLE, const BYTE *, DWORD, BOOL); typedef BOOL (WINAPI *MG)(HANDLE, DWORD, DWORD, void *, DWORD *); typedef BOOL (WINAPI *MC)(HANDLE);
    typedef HANDLE (WINAPI *OS)(LPCSTR, DWORD, ULONG_PTR, DWORD, const void *);
    MU mu = (MU)f246("CRYPT32.DLL", "CryptMsgUpdate"); MG mg = (MG)f246("CRYPT32.DLL", "CryptMsgGetParam"); MC mc = (MC)f246("CRYPT32.DLL", "CryptMsgClose"); OS os = (OS)f246("CRYPT32.DLL", "CertOpenStore");
    HANDLE m = NULL, st = NULL; int pass, good = 0; DWORD what = 0, k; ULONG_PTR prov = aes246();
    if (!mu || !mg || !mc || !os || !prov) return FALSE;
    for (pass = 0; !good && pass < 2; pass++) {
        BYTE *b, *own = NULL; DWORD n = 0;
        what = pass ? C_SIGNED : C_EMBED;
        if (!(ct & (1UL << what)) || (!pass && t != BY_FILE)) continue;
        if (t == BY_FILE) b = own = pass ? whole246((const WCHAR *)o, &n) : message246((const WCHAR *)o, &n);
        else { b = ((const BLOB246 *)o)->p; n = ((const BLOB246 *)o)->n; }
        if (b && (m = (HANDLE)rexn_CryptMsgOpenToDecode(ENC246, 0, 0, prov, 0, 0)) != NULL) {
            DWORD type = 0; k = sizeof type;
            good = mu(m, b, n, TRUE) && mg(m, 1 /* CMSG_TYPE_PARAM */, 0, &type, &k) && type == 2 /* CMSG_SIGNED */;
            if (!good) { mc(m); m = NULL; }
        }
        if (own) HeapFree(GetProcessHeap(), 0, own);
    }
    if (!good) return FALSE;
    if (store && !(st = os((LPCSTR)1 /* CERT_STORE_PROV_MSG */, ENC246, 0, 0, m))) { mc(m); return FALSE; }
    if (enc) *enc = ENC246;
    if (con) *con = what;
    if (fmt) *fmt = 1;          /* CERT_QUERY_FORMAT_BINARY */
    if (ctx) *ctx = NULL;
    if (store) *store = st;
    if (msg) *msg = m; else mc(m);
    return TRUE;
}

/* WinVerifyTrust: what the system's cannot read, REXNET's checks (file, certificates and their roots).  A program may ask for the details
 * (WTD_STATEACTION_VERIFY, then WTHelperProvDataFromStateData): the certificates in them are copies made by the system's own CRYPT32, as the
 * program goes on with the system's functions; REXNET's come back before REXNET closes its record. */
typedef struct { DWORD cb; const struct CTX246 { DWORD enc; BYTE *p; DWORD n; void *info; HANDLE store; } *cert; } CHAIN246;                                            /* the first fields of CRYPT_PROVIDER_CERT */
typedef struct SG246 { DWORD cb; FILETIME asof; DWORD nchain; CHAIN246 *chain; DWORD type; void *signer; DWORD err, ncount; struct SG246 *counter; void *ctx; } SG246;   /* CRYPT_PROVIDER_SGNR */
typedef struct { DWORD cb; void *wd; BOOL opened; HWND w; GUID *g; ULONG_PTR prov; DWORD err, reg, pol; void *fn; DWORD nsteps, *steps, nstores; HANDLE *stores; DWORD enc; HANDLE msg; DWORD nsigners; SG246 *signers; } PD246;       /* CRYPT_PROVIDER_DATA */
#define MAXST 32
#define MAXCT 24
static struct { HANDLE state; int n; struct { const struct CTX246 **at, *was; } c[MAXCT]; } g_st246[MAXST];
static CRITICAL_SECTION g_cs246; static LONG volatile g_ci246;
static int swap246(HANDLE state, int i)
{
    typedef const struct CTX246 *(WINAPI *CC)(DWORD, const BYTE *, DWORD); CC cc = (CC)f246("CRYPT32.DLL", "CertCreateCertificateContext");
    PD246 *d = (PD246 *)state; DWORD s, j, k, size; int n = 0;
    if (!cc) return 0;
    for (s = 0; s < d->nsigners; s++) for (j = 0; j <= d->signers[s].ncount; j++) {
        SG246 *g = j ? &d->signers[s].counter[j - 1] : &d->signers[s];
        for (k = 0; k < g->nchain; k++) {
            CHAIN246 *c; const struct CTX246 *x;
            size = g->chain[0].cb ? g->chain[0].cb : 0; if (size < sizeof(CHAIN246)) break;
            c = (CHAIN246 *)((BYTE *)g->chain + k * size);
            if (!c->cert || n >= MAXCT || !(x = cc(c->cert->enc, c->cert->p, c->cert->n))) { c->cert = NULL; continue; }    /* (none rather than one the system's functions would take for theirs) */
            g_st246[i].c[n].at = &c->cert; g_st246[i].c[n].was = c->cert; n++; c->cert = x;
        }
    }
    return n;
}
static void unswap246(int i)
{
    typedef BOOL (WINAPI *CF)(const struct CTX246 *); CF cf = (CF)f246("CRYPT32.DLL", "CertFreeCertificateContext"); int k;
    for (k = 0; k < g_st246[i].n; k++) { if (cf && *g_st246[i].c[k].at) cf(*g_st246[i].c[k].at); *g_st246[i].c[k].at = g_st246[i].c[k].was; }
    g_st246[i].n = 0;
}
typedef LONG (WINAPI *WVT246)(HWND, const GUID *, void *);
static int find246(HANDLE st) { int i; for (i = 0; i < MAXST; i++) if (g_st246[i].state == st) return i; return -1; }

REXAPI BOOL WINAPI rexo_CryptQueryObject(DWORD t, const void *o, DWORD ct, DWORD ft, DWORD f, DWORD *enc, DWORD *con, DWORD *fmt, void *store, void *msg, void *ctx)
{
    WCHAR b[CAP246]; DWORD e; BOOL r;
    if (t == BY_FILE && o) o = rexsh_orig_w((const WCHAR *)o, b);
    r = (BOOL)rexn_CryptQueryObject(t, (ULONG_PTR)o, ct, ft, f, (ULONG_PTR)enc, (ULONG_PTR)con, (ULONG_PTR)fmt, (ULONG_PTR)store, (ULONG_PTR)msg, (ULONG_PTR)ctx);
    if (r || !o || !(ct & (1UL << C_SIGNED | 1UL << C_EMBED)) || !(ft & 2 /* CERT_QUERY_FORMAT_FLAG_BINARY */) || !xp246()) return r;
    e = GetLastError();
    r = query246(t, o, ct, enc, con, fmt, (HANDLE *)store, (HANDLE *)msg, (void **)ctx);
    SetLastError(r ? 0 : e);
    return r;
}
static LONG trust246(HWND w, const GUID *g, void *data, int ex)
{
    TRUST246 *d = (TRUST246 *)data; FILEINFO246 *f = NULL, c; WCHAR b[CAP246]; const WCHAR *p; LONG r;
    if (d && d->cb >= sizeof *d && d->choice == BY_FILE && d->what && d->action != CLOSE246) {
        f = (FILEINFO246 *)d->what; p = f->path && f->cb >= sizeof c - sizeof(void *) ? rexsh_orig_w(f->path, b) : f->path;
        if (p != f->path) { memset(&c, 0, sizeof c); memcpy(&c, f, f->cb < sizeof c ? f->cb : sizeof c); if (c.cb > sizeof c) c.cb = sizeof c; c.path = p; c.file = NULL; d->what = &c; }      /* (the handle is that of the prepared file) */
        else f = NULL;
    }
    if (d && d->cb >= sizeof *d && d->action == CLOSE246 && d->state) {                    /* REXNET's own record? */
        WVT246 v; int i;
        rexl_cs_once(&g_ci246, &g_cs246); EnterCriticalSection(&g_cs246);
        i = find246(d->state); if (i >= 0) { unswap246(i); g_st246[i].state = NULL; }
        LeaveCriticalSection(&g_cs246);
        if (i >= 0) return rexsh_net_module() && (v = (WVT246)GetProcAddress(rexsh_net_module(), "WinVerifyTrust")) != NULL ? v(w, g, data) : 0;
    }
    r = (LONG)(ex ? rexn_WinVerifyTrustEx((ULONG_PTR)w, (ULONG_PTR)g, (ULONG_PTR)data) : rexn_WinVerifyTrust((ULONG_PTR)w, (ULONG_PTR)g, (ULONG_PTR)data));
    if (((DWORD)r == MSG_BAD || (DWORD)r == MSG_BADALG) && d && d->cb >= sizeof *d && d->ui == 2 /* WTD_UI_NONE */ && d->action <= 1 && xp246()) {
        WVT246 v = rexsh_net_module() ? (WVT246)GetProcAddress(rexsh_net_module(), "WinVerifyTrust") : NULL; int i = 0;
        rexl_cs_once(&g_ci246, &g_cs246); EnterCriticalSection(&g_cs246);
        if (v && d->action == 1) {                                                          /* the system's record of its failure goes first */
            i = find246(NULL);
            if (i >= 0) { d->action = CLOSE246; rexn_WinVerifyTrust((ULONG_PTR)w, (ULONG_PTR)g, (ULONG_PTR)data); d->action = 1; d->state = NULL; }
        }
        if (v && i >= 0) {
            r = v(w, g, data); rexsh_trace("a signature this system cannot read: checked by REXNET", NULL, (DWORD)r, 0);
            if (d->action == 1 && d->state) { g_st246[i].state = d->state; g_st246[i].n = swap246(d->state, i); }
        }
        LeaveCriticalSection(&g_cs246);
    }
    if (f) d->what = f;
    return r;
}
REXAPI LONG WINAPI rexo_WinVerifyTrust(HWND w, const GUID *g, void *data) { return trust246(w, g, data, 0); }
REXAPI LONG WINAPI rexo_WinVerifyTrustEx(HWND w, const GUID *g, void *data) { return trust246(w, g, data, 1); }

/* bound on every system: rexh_signed() in rexhost.h */
int rexsh_signed_override(const char *name)
{ return !rexl_ncmp(name, "CryptQueryObject") || (xp246() && !rexl_ncmp(name, "CryptMsgOpenToDecode")) || !rexl_ncmp(name, "WinVerifyTrust") || !rexl_ncmp(name, "WinVerifyTrustEx"); }
