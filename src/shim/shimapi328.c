/*
 * shimapi328.c - RetroExtender shim, batch 328: the CryptoAPI provider with AES and SHA-256 beside the system's
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * PROV_RSA_AES (24), the provider with AES and SHA-256, came with Windows XP.
 * Windows 98, ME, NT 4.0 and 2000 have a CryptoAPI and answer "provider type
 * not defined"; today's programs - and the check of today's signatures -
 * ask for nothing else.  Where the system has no such provider, REXNET's
 * (Wine's RSAENH) is opened.  Its handles go on to REXNET's functions, all
 * others to the system's: REXNET's can be told by the mark at their beginning.
 *
 * What the system's own provider does not know stays unknown: a program that
 * asks PROV_RSA_FULL for SHA-256 is refused, as on Windows XP.
 *
 * Windows 98's CryptAcquireContextW and the other wide functions are empty:
 * the names are made ANSI and its other function is asked.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
typedef ULONG_PTR A_;
HMODULE rexsh_net_module(void);                                       /* shimapi182.c */
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
static FARPROC net328(A_ h, const char *fn)                           /* REXNET's function, when the provider, hash or key is REXNET's */
{
    HMODULE m; FARPROC f; DWORD e = GetLastError(), t;
    if (h < 0x10000 || IsBadReadPtr((const void *)h, 4)) { SetLastError(e); return NULL; }
    t = *(const DWORD *)h; if (t < 0xA39E741DUL || t > 0xA39E741FUL) return NULL;      /* MAGIC_CRYPTHASH, _CRYPTKEY, _CRYPTPROV */
    m = GetModuleHandleA("REXNET.DLL"); f = m ? GetProcAddress(m, fn) : NULL; SetLastError(e);
    return f;
}
A_ WINAPI rexn_CryptContextAddRef(A_ a0, A_ a1, A_ a2); REXAPI A_ WINAPI rexa_CryptContextAddRef(A_ a0, A_ a1, A_ a2) { typedef A_ (WINAPI *P)(A_, A_, A_); P f = (P)net328(a0, "CryptContextAddRef"); return f ? f(a0, a1, a2) : rexn_CryptContextAddRef(a0, a1, a2); }
A_ WINAPI rexn_CryptCreateHash(A_ a0, A_ a1, A_ a2, A_ a3, A_ a4); REXAPI A_ WINAPI rexa_CryptCreateHash(A_ a0, A_ a1, A_ a2, A_ a3, A_ a4) { typedef A_ (WINAPI *P)(A_, A_, A_, A_, A_); P f = (P)net328(a0, "CryptCreateHash"); return f ? f(a0, a1, a2, a3, a4) : rexn_CryptCreateHash(a0, a1, a2, a3, a4); }
A_ WINAPI rexn_CryptDecrypt(A_ a0, A_ a1, A_ a2, A_ a3, A_ a4, A_ a5); REXAPI A_ WINAPI rexa_CryptDecrypt(A_ a0, A_ a1, A_ a2, A_ a3, A_ a4, A_ a5) { typedef A_ (WINAPI *P)(A_, A_, A_, A_, A_, A_); P f = (P)net328(a0, "CryptDecrypt"); return f ? f(a0, a1, a2, a3, a4, a5) : rexn_CryptDecrypt(a0, a1, a2, a3, a4, a5); }
A_ WINAPI rexn_CryptDeriveKey(A_ a0, A_ a1, A_ a2, A_ a3, A_ a4); REXAPI A_ WINAPI rexa_CryptDeriveKey(A_ a0, A_ a1, A_ a2, A_ a3, A_ a4) { typedef A_ (WINAPI *P)(A_, A_, A_, A_, A_); P f = (P)net328(a0, "CryptDeriveKey"); return f ? f(a0, a1, a2, a3, a4) : rexn_CryptDeriveKey(a0, a1, a2, a3, a4); }
A_ WINAPI rexn_CryptDestroyHash(A_ a0); REXAPI A_ WINAPI rexa_CryptDestroyHash(A_ a0) { typedef A_ (WINAPI *P)(A_); P f = (P)net328(a0, "CryptDestroyHash"); return f ? f(a0) : rexn_CryptDestroyHash(a0); }
A_ WINAPI rexn_CryptDestroyKey(A_ a0); REXAPI A_ WINAPI rexa_CryptDestroyKey(A_ a0) { typedef A_ (WINAPI *P)(A_); P f = (P)net328(a0, "CryptDestroyKey"); return f ? f(a0) : rexn_CryptDestroyKey(a0); }
A_ WINAPI rexn_CryptDuplicateHash(A_ a0, A_ a1, A_ a2, A_ a3); REXAPI A_ WINAPI rexa_CryptDuplicateHash(A_ a0, A_ a1, A_ a2, A_ a3) { typedef A_ (WINAPI *P)(A_, A_, A_, A_); P f = (P)net328(a0, "CryptDuplicateHash"); return f ? f(a0, a1, a2, a3) : rexn_CryptDuplicateHash(a0, a1, a2, a3); }
A_ WINAPI rexn_CryptDuplicateKey(A_ a0, A_ a1, A_ a2, A_ a3); REXAPI A_ WINAPI rexa_CryptDuplicateKey(A_ a0, A_ a1, A_ a2, A_ a3) { typedef A_ (WINAPI *P)(A_, A_, A_, A_); P f = (P)net328(a0, "CryptDuplicateKey"); return f ? f(a0, a1, a2, a3) : rexn_CryptDuplicateKey(a0, a1, a2, a3); }
A_ WINAPI rexn_CryptEncrypt(A_ a0, A_ a1, A_ a2, A_ a3, A_ a4, A_ a5, A_ a6); REXAPI A_ WINAPI rexa_CryptEncrypt(A_ a0, A_ a1, A_ a2, A_ a3, A_ a4, A_ a5, A_ a6) { typedef A_ (WINAPI *P)(A_, A_, A_, A_, A_, A_, A_); P f = (P)net328(a0, "CryptEncrypt"); return f ? f(a0, a1, a2, a3, a4, a5, a6) : rexn_CryptEncrypt(a0, a1, a2, a3, a4, a5, a6); }
A_ WINAPI rexn_CryptExportKey(A_ a0, A_ a1, A_ a2, A_ a3, A_ a4, A_ a5); REXAPI A_ WINAPI rexa_CryptExportKey(A_ a0, A_ a1, A_ a2, A_ a3, A_ a4, A_ a5) { typedef A_ (WINAPI *P)(A_, A_, A_, A_, A_, A_); P f = (P)net328(a0, "CryptExportKey"); return f ? f(a0, a1, a2, a3, a4, a5) : rexn_CryptExportKey(a0, a1, a2, a3, a4, a5); }
A_ WINAPI rexn_CryptGenKey(A_ a0, A_ a1, A_ a2, A_ a3); REXAPI A_ WINAPI rexa_CryptGenKey(A_ a0, A_ a1, A_ a2, A_ a3) { typedef A_ (WINAPI *P)(A_, A_, A_, A_); P f = (P)net328(a0, "CryptGenKey"); return f ? f(a0, a1, a2, a3) : rexn_CryptGenKey(a0, a1, a2, a3); }
A_ WINAPI rexn_CryptGenRandom(A_ a0, A_ a1, A_ a2); REXAPI A_ WINAPI rexa_CryptGenRandom(A_ a0, A_ a1, A_ a2) { typedef A_ (WINAPI *P)(A_, A_, A_); P f = (P)net328(a0, "CryptGenRandom"); return f ? f(a0, a1, a2) : rexn_CryptGenRandom(a0, a1, a2); }
A_ WINAPI rexn_CryptGetHashParam(A_ a0, A_ a1, A_ a2, A_ a3, A_ a4); REXAPI A_ WINAPI rexa_CryptGetHashParam(A_ a0, A_ a1, A_ a2, A_ a3, A_ a4) { typedef A_ (WINAPI *P)(A_, A_, A_, A_, A_); P f = (P)net328(a0, "CryptGetHashParam"); return f ? f(a0, a1, a2, a3, a4) : rexn_CryptGetHashParam(a0, a1, a2, a3, a4); }
A_ WINAPI rexn_CryptGetKeyParam(A_ a0, A_ a1, A_ a2, A_ a3, A_ a4); REXAPI A_ WINAPI rexa_CryptGetKeyParam(A_ a0, A_ a1, A_ a2, A_ a3, A_ a4) { typedef A_ (WINAPI *P)(A_, A_, A_, A_, A_); P f = (P)net328(a0, "CryptGetKeyParam"); return f ? f(a0, a1, a2, a3, a4) : rexn_CryptGetKeyParam(a0, a1, a2, a3, a4); }
A_ WINAPI rexn_CryptGetProvParam(A_ a0, A_ a1, A_ a2, A_ a3, A_ a4); REXAPI A_ WINAPI rexa_CryptGetProvParam(A_ a0, A_ a1, A_ a2, A_ a3, A_ a4) { typedef A_ (WINAPI *P)(A_, A_, A_, A_, A_); P f = (P)net328(a0, "CryptGetProvParam"); return f ? f(a0, a1, a2, a3, a4) : rexn_CryptGetProvParam(a0, a1, a2, a3, a4); }
A_ WINAPI rexn_CryptGetUserKey(A_ a0, A_ a1, A_ a2); REXAPI A_ WINAPI rexa_CryptGetUserKey(A_ a0, A_ a1, A_ a2) { typedef A_ (WINAPI *P)(A_, A_, A_); P f = (P)net328(a0, "CryptGetUserKey"); return f ? f(a0, a1, a2) : rexn_CryptGetUserKey(a0, a1, a2); }
A_ WINAPI rexn_CryptHashData(A_ a0, A_ a1, A_ a2, A_ a3); REXAPI A_ WINAPI rexa_CryptHashData(A_ a0, A_ a1, A_ a2, A_ a3) { typedef A_ (WINAPI *P)(A_, A_, A_, A_); P f = (P)net328(a0, "CryptHashData"); return f ? f(a0, a1, a2, a3) : rexn_CryptHashData(a0, a1, a2, a3); }
A_ WINAPI rexn_CryptHashSessionKey(A_ a0, A_ a1, A_ a2); REXAPI A_ WINAPI rexa_CryptHashSessionKey(A_ a0, A_ a1, A_ a2) { typedef A_ (WINAPI *P)(A_, A_, A_); P f = (P)net328(a0, "CryptHashSessionKey"); return f ? f(a0, a1, a2) : rexn_CryptHashSessionKey(a0, a1, a2); }
A_ WINAPI rexn_CryptImportKey(A_ a0, A_ a1, A_ a2, A_ a3, A_ a4, A_ a5); REXAPI A_ WINAPI rexa_CryptImportKey(A_ a0, A_ a1, A_ a2, A_ a3, A_ a4, A_ a5) { typedef A_ (WINAPI *P)(A_, A_, A_, A_, A_, A_); P f = (P)net328(a0, "CryptImportKey"); return f ? f(a0, a1, a2, a3, a4, a5) : rexn_CryptImportKey(a0, a1, a2, a3, a4, a5); }
A_ WINAPI rexn_CryptReleaseContext(A_ a0, A_ a1); REXAPI A_ WINAPI rexa_CryptReleaseContext(A_ a0, A_ a1) { typedef A_ (WINAPI *P)(A_, A_); P f = (P)net328(a0, "CryptReleaseContext"); return f ? f(a0, a1) : rexn_CryptReleaseContext(a0, a1); }
A_ WINAPI rexn_CryptSetHashParam(A_ a0, A_ a1, A_ a2, A_ a3); REXAPI A_ WINAPI rexa_CryptSetHashParam(A_ a0, A_ a1, A_ a2, A_ a3) { typedef A_ (WINAPI *P)(A_, A_, A_, A_); P f = (P)net328(a0, "CryptSetHashParam"); return f ? f(a0, a1, a2, a3) : rexn_CryptSetHashParam(a0, a1, a2, a3); }
A_ WINAPI rexn_CryptSetKeyParam(A_ a0, A_ a1, A_ a2, A_ a3); REXAPI A_ WINAPI rexa_CryptSetKeyParam(A_ a0, A_ a1, A_ a2, A_ a3) { typedef A_ (WINAPI *P)(A_, A_, A_, A_); P f = (P)net328(a0, "CryptSetKeyParam"); return f ? f(a0, a1, a2, a3) : rexn_CryptSetKeyParam(a0, a1, a2, a3); }
A_ WINAPI rexn_CryptSetProvParam(A_ a0, A_ a1, A_ a2, A_ a3); REXAPI A_ WINAPI rexa_CryptSetProvParam(A_ a0, A_ a1, A_ a2, A_ a3) { typedef A_ (WINAPI *P)(A_, A_, A_, A_); P f = (P)net328(a0, "CryptSetProvParam"); return f ? f(a0, a1, a2, a3) : rexn_CryptSetProvParam(a0, a1, a2, a3); }
A_ WINAPI rexn_CryptSignHashA(A_ a0, A_ a1, A_ a2, A_ a3, A_ a4, A_ a5); REXAPI A_ WINAPI rexa_CryptSignHashA(A_ a0, A_ a1, A_ a2, A_ a3, A_ a4, A_ a5) { typedef A_ (WINAPI *P)(A_, A_, A_, A_, A_, A_); P f = (P)net328(a0, "CryptSignHashA"); return f ? f(a0, a1, a2, a3, a4, a5) : rexn_CryptSignHashA(a0, a1, a2, a3, a4, a5); }
A_ WINAPI rexn_CryptSignHashW(A_ a0, A_ a1, A_ a2, A_ a3, A_ a4, A_ a5); REXAPI A_ WINAPI rexa_CryptSignHashW(A_ a0, A_ a1, A_ a2, A_ a3, A_ a4, A_ a5) { typedef A_ (WINAPI *P)(A_, A_, A_, A_, A_, A_); P f = (P)net328(a0, "CryptSignHashW"); return f ? f(a0, a1, a2, a3, a4, a5) : rexn_CryptSignHashW(a0, a1, a2, a3, a4, a5); }
A_ WINAPI rexn_CryptVerifySignatureA(A_ a0, A_ a1, A_ a2, A_ a3, A_ a4, A_ a5); REXAPI A_ WINAPI rexa_CryptVerifySignatureA(A_ a0, A_ a1, A_ a2, A_ a3, A_ a4, A_ a5) { typedef A_ (WINAPI *P)(A_, A_, A_, A_, A_, A_); P f = (P)net328(a0, "CryptVerifySignatureA"); return f ? f(a0, a1, a2, a3, a4, a5) : rexn_CryptVerifySignatureA(a0, a1, a2, a3, a4, a5); }
A_ WINAPI rexn_CryptVerifySignatureW(A_ a0, A_ a1, A_ a2, A_ a3, A_ a4, A_ a5); REXAPI A_ WINAPI rexa_CryptVerifySignatureW(A_ a0, A_ a1, A_ a2, A_ a3, A_ a4, A_ a5) { typedef A_ (WINAPI *P)(A_, A_, A_, A_, A_, A_); P f = (P)net328(a0, "CryptVerifySignatureW"); return f ? f(a0, a1, a2, a3, a4, a5) : rexn_CryptVerifySignatureW(a0, a1, a2, a3, a4, a5); }

static int nine328(void) { return (GetVersion() & 0x80000000UL) != 0; }
static const char *ansi328(LPCWSTR w, char *b, int n) { if (!w) return NULL; b[0] = 0; WideCharToMultiByte(CP_ACP, 0, w, -1, b, n, NULL, NULL); b[n - 1] = 0; return b; }
A_ WINAPI rexn_CryptAcquireContextA(A_ out, A_ name, A_ prov, A_ type, A_ fl); A_ WINAPI rexn_CryptAcquireContextW(A_ out, A_ name, A_ prov, A_ type, A_ fl);
/* the system said no: because it has no provider of the type or name? */
static A_ again328(int wide, A_ out, A_ name, A_ prov, A_ type, A_ fl)
{
    typedef A_ (WINAPI *P)(A_, A_, A_, A_, A_); DWORD e = GetLastError(); HMODULE m; P f; A_ r;
    if ((type & 0xFFFFFFFFUL) != 24 || (e != 0x80090017UL /* NTE_PROV_TYPE_NOT_DEF */ && e != 0x80090019UL /* NTE_KEYSET_NOT_DEF */ && e != 0x8009001BUL /* NTE_PROV_TYPE_NO_MATCH */ && e != ERROR_CALL_NOT_IMPLEMENTED)) return 0;
    m = rexsh_net_module(); f = m ? (P)GetProcAddress(m, wide ? "CryptAcquireContextW" : "CryptAcquireContextA") : NULL;
    if (!f) { SetLastError(e); return 0; }
    r = f(out, name, prov, type, fl); rexsh_trace("CryptAcquireContext: the provider with AES is REXNET's", NULL, (DWORD)r, r ? 0 : GetLastError());
    return r;
}
/* a provider without a container of keys, for a program that has CRYPT32 from REXNET.DLL (shimapi385.c): the two are handed each other's handles */
int rexsh_net_own(void);
static A_ first328(int wide, A_ out, A_ name, A_ prov, A_ type, A_ fl)
{
    typedef A_ (WINAPI *P)(A_, A_, A_, A_, A_); HMODULE m; P f; DWORD e = GetLastError(); A_ r;
    if ((fl & 0xFFFFFFFFUL) != 0xF0000000UL /* CRYPT_VERIFYCONTEXT */ || !rexsh_net_own()) return 0;
    m = rexsh_net_module(); f = m ? (P)GetProcAddress(m, wide ? "CryptAcquireContextW" : "CryptAcquireContextA") : NULL;
    r = f ? f(out, name, prov, type, fl) : 0; SetLastError(e);
    return r;                                                         /* (a provider it does not know - a card reader's - is the system's) */
}
/* CRYPT_SILENT ("no questions to the user") is Windows 2000's; before, any flag not known is NTE_BAD_FLAGS (measured on NT 4.0 SP6a: Office
 * 2007's source engine could add up no file, deleted every one and asked for the CD).  The providers of those systems ask nothing. */
static A_ flags328(A_ fl) { DWORD v = GetVersion(); return (v & 0x80000000UL) || LOBYTE(LOWORD(v)) < 5 ? fl & ~(A_)0x40 : fl; }
REXAPI A_ WINAPI rexa_CryptAcquireContextA(A_ out, A_ name, A_ prov, A_ type, A_ fl) { A_ r; fl = flags328(fl); r = first328(0, out, name, prov, type, fl); if (r) return r; r = rexn_CryptAcquireContextA(out, name, prov, type, fl); return r ? r : again328(0, out, name, prov, type, fl); }
REXAPI A_ WINAPI rexa_CryptAcquireContextW(A_ out, A_ name, A_ prov, A_ type, A_ fl)
{
    char a[260], b[260]; A_ r; fl = flags328(fl); r = first328(1, out, name, prov, type, fl);
    if (r) return r;
    if (nine328()) { r = rexn_CryptAcquireContextA(out, (A_)ansi328((LPCWSTR)name, a, 260), (A_)ansi328((LPCWSTR)prov, b, 260), type, fl); }
    else r = rexn_CryptAcquireContextW(out, name, prov, type, fl);
    return r ? r : again328(1, out, name, prov, type, fl);
}
