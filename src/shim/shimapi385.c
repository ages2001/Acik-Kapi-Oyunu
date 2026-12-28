/*
 * shimapi385.c - RetroExtender shim, batch 385: whose WININET, WINHTTP,
 *                CRYPT32 and SChannel a program gets - the system's or REXNET.DLL's
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Every Windows from NT 4.0 and 98 to Server 2003 has these DLLs, and none of
 * them reaches the servers of today: no TLS 1.2, no signatures with elliptic
 * curves, roots of 2001; Internet Explorer 3's WININET answers every newer
 * flag with "invalid parameter".  REXNET.DLL can do all of it.  But handles,
 * certificates and sessions of the two do not mix, and an old program is best
 * served by what it was made for (NTLM proxies, scripts for proxies, servers
 * of its time, Internet Explorer's cache).  So a process gets all of them from
 * one side, asked once (rexsh_net_own):
 *
 *   Network=rex | system in the program's profile (.RXP) - the program that
 *   started it hands its profile on - or else by itself: REXNET.DLL's for
 *     - a program whose file asks for a newer Windows than this one, and
 *     - a program linked with Visual C++ 2015 or later (LLVM's linker says
 *       the same) or in 2016 or later.
 *     - every program on a system whose web browser control is
 *       RetroExtender's (COM\IEFRAME.DLL, MSHTML.DLL): it has no Internet
 *       Explorer or one before 4.0, whose URLMON and WININET cannot serve that
 *       control (measured on NT 3.51 with Internet Explorer 3: no
 *       CoInternetCreateSecurityManager, the page stayed white).
 *   Windows Vista and later keep their own always.
 *
 * What does not follow the rest, because it belongs to the system:
 *   - SSPI: NTLM, Kerberos and Negotiate are the system's packages, SChannel
 *     is REXNET's; every handle goes back to where it came from.
 *   - URLMON: the functions that download are REXNET's; monikers, zones,
 *     protocols of its own and the user agent are Internet Explorer's, which a
 *     program can have as a control in its window (MSHTML).  What the
 *     system's URLMON lacks comes from REXNET.  Where the control is
 *     RetroExtender's, all of URLMON is REXNET's.
 *   - cookies and settings for all connections are set on both sides: that
 *     control sees them too.
 *   - ADVAPI32's CryptoAPI: containers of keys stay the system's, a provider
 *     without one (CRYPT_VERIFYCONTEXT) is REXNET's, since CRYPT32 is handed
 *     it (shimapi328.c finds the owner of each handle).
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#include "rexnetgrp.h"

#define REXAPI
typedef ULONG_PTR A;
HMODULE rexsh_net_module(void); FARPROC rexsh_net_host(int dll, const char *name);          /* shimapi182.c */
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

/* asked by RexWantsOverride and, for imports, rexh_netgrp in rexhost.h */
int rexsh_netgrp_override(const char *name)
{
    int a = 0, b = REX_NETGRP_COUNT, m, c;
    if (LOBYTE(LOWORD(GetVersion())) >= 6) return 0;
    while (a < b) { m = (a + b) / 2; c = strcmp(name, REX_NETGRP[m]); if (!c) return 1; if (c < 0) b = m; else a = m + 1; }
    return 0;
}

/* was the program made for something newer than this Windows? */
static int young385(void)
{
    const BYTE *b = (const BYTE *)GetModuleHandleA(NULL); const IMAGE_NT_HEADERS *n; DWORD v = GetVersion(), host = LOBYTE(LOWORD(v)) << 16 | HIBYTE(LOWORD(v)), os, sub, t;
    if (!b || *(const WORD *)b != IMAGE_DOS_SIGNATURE) return 0;
    n = (const IMAGE_NT_HEADERS *)(b + ((const IMAGE_DOS_HEADER *)b)->e_lfanew);
    /* (REXLDR lowers the version of the subsystem; the linkers write the same one as that of the operating system, which stays) */
    os  = (DWORD)n->OptionalHeader.MajorOperatingSystemVersion << 16 | n->OptionalHeader.MinorOperatingSystemVersion;
    sub = (DWORD)n->OptionalHeader.MajorSubsystemVersion << 16 | n->OptionalHeader.MinorSubsystemVersion;
    if (os > host && os < 0x00100000UL) return 1;
    if (sub > host && sub < 0x00100000UL) return 1;
    if (n->OptionalHeader.MajorLinkerVersion >= 14 && n->OptionalHeader.MajorLinkerVersion < 48) return 1;
    t = n->FileHeader.TimeDateStamp;
    return t >= 0x5685C180UL /* 1 January 2016 */ && t < 0x80000000UL;
}
/* is the web browser control registered here RetroExtender's own? (REXLDR, com_servers: only where the system has none) */
int rexsh_net_control(void)
{
    static int r = -1; HKEY k; char p[MAX_PATH]; DWORD n = sizeof p - 1, ty = 0, e; int i;
    static const char tail[] = "\\COM\\IEFRAME.DLL";
    if (r >= 0) return r;
    if (LOBYTE(LOWORD(GetVersion())) >= 6) return r = 0;
    e = GetLastError(); p[0] = 0;
    if (RegOpenKeyExA(HKEY_CLASSES_ROOT, "CLSID\\{8856F961-340A-11D0-A96B-00C04FD705A2}\\InprocServer32", 0, KEY_READ, &k) == ERROR_SUCCESS) {
        if (RegQueryValueExA(k, NULL, NULL, &ty, (BYTE *)p, &n) != ERROR_SUCCESS) n = 0;
        p[n < sizeof p ? n : sizeof p - 1] = 0; RegCloseKey(k);
    }
    i = lstrlenA(p) - (int)(sizeof tail - 1); SetLastError(e);
    return r = i > 0 && !lstrcmpiA(p + i, tail);
}
int rexsh_net_own(void)
{
    static int own = -1; char p[MAX_PATH], v[32]; DWORD e, n;
    if (own >= 0) return own;
    if (LOBYTE(LOWORD(GetVersion())) >= 6) return own = 0;
    e = GetLastError(); v[0] = 0;
    /* (the program's own profile first; REXCORE has put its path into the environment, or left there the one of the program before) */
    n = GetEnvironmentVariableA("REX_PROFILE", p, MAX_PATH);
    if (n && n < MAX_PATH) GetPrivateProfileStringA(REX_PROFILE_SECTION, "Network", "", v, sizeof v, p);
    n = !lstrcmpiA(v, "rex") ? 1 : !lstrcmpiA(v, "system") ? 0 : (DWORD)(rexsh_net_control() || young385());
    if (n && !rexsh_net_module()) n = 0;                                    /* (a package without REXNET.DLL) */
    rexsh_trace(n ? "network functions: REXNET.DLL's" : "network functions: the system's", v, n, 0);
    SetLastError(e);
    return own = (int)n;
}

/* ---- SSPI: every package at its owner -------------------------------------------------- */
typedef struct { A lo, hi; } SH;
#define NSH 512
static SH g_sh[NSH]; static LONG g_lk;                                  /* REXNET's credentials and contexts */
static void lk385(void) { while (InterlockedExchange(&g_lk, 1)) Sleep(1); }
static void ul385(void) { InterlockedExchange(&g_lk, 0); }
static int mine385(const SH *h) { int i, r = 0; if (!h || !(h->lo | h->hi)) return 0; lk385(); for (i = 0; i < NSH && !r; i++) r = g_sh[i].lo == h->lo && g_sh[i].hi == h->hi; ul385(); return r; }
static void put385(const SH *h) { int i; if (!h || !(h->lo | h->hi) || mine385(h)) return; lk385(); for (i = 0; i < NSH; i++) if (!(g_sh[i].lo | g_sh[i].hi)) { g_sh[i] = *h; break; } ul385(); if (i == NSH) rexsh_trace("SSPI: more handles than there is room for", NULL, NSH, 0); }
static void out385(const SH *h) { SH k = *h; int i; lk385(); for (i = 0; i < NSH; i++) if (g_sh[i].lo == k.lo && g_sh[i].hi == k.hi) g_sh[i].lo = g_sh[i].hi = 0; ul385(); }
static FARPROC net385(const char *n) { HMODULE m = rexsh_net_module(); return m ? GetProcAddress(m, n) : NULL; }
/* the function of the side a handle or package belongs to; without SSPI in the system all of it is REXNET's, as ever */
static FARPROC side385(int net, const char *n) { FARPROC f; DWORD e = GetLastError(); f = net ? net385(n) : rexsh_net_host(7, n); if (!net && !f && !rexsh_net_host(7, NULL)) f = net385(n); SetLastError(e); return f; }
#define NOFN ((LONG)0x80090302L)        /* SEC_E_UNSUPPORTED_FUNCTION */
static int tls385(const void *name, int wide)
{
    static const char *const N[] = { "Microsoft Unified Security Protocol Provider", "Schannel", "Default TLS SSP", "Microsoft TLS 1.0", "Microsoft SSL 3.0" }; char a[64]; int i;
    if (!name || !rexsh_net_own()) return 0;
    if (wide) { a[0] = 0; WideCharToMultiByte(CP_ACP, 0, (LPCWSTR)name, -1, a, sizeof a, NULL, NULL); a[63] = 0; name = a; }
    for (i = 0; i < (int)(sizeof N / sizeof N[0]); i++) if (!lstrcmpiA((const char *)name, N[i])) return 1;
    return 0;
}
static LONG acq385(int wide, const char *fn, void *prin, void *pkg, A use, void *luid, void *auth, void *kf, void *ka, SH *cred, void *exp)
{
    typedef LONG (WINAPI *P)(void *, void *, A, void *, void *, void *, void *, SH *, void *); int net = tls385(pkg, wide); P f = (P)side385(net, fn); LONG r;
    if (!f) return NOFN;
    if (net) pkg = wide ? (void *)L"Microsoft Unified Security Protocol Provider" : (void *)"Microsoft Unified Security Protocol Provider";
    r = f(prin, pkg, use, luid, auth, kf, ka, cred, exp);
    if (net) rexsh_trace("SChannel: credentials of REXNET.DLL", NULL, (DWORD)r, 0);
    if (net && r >= 0) put385(cred);
    return r;
}
REXAPI LONG WINAPI rexd_AcquireCredentialsHandleA(void *a, void *b, A c, void *d, void *e, void *f, void *g, SH *h, void *i) { return acq385(0, "AcquireCredentialsHandleA", a, b, c, d, e, f, g, h, i); }
REXAPI LONG WINAPI rexd_AcquireCredentialsHandleW(void *a, void *b, A c, void *d, void *e, void *f, void *g, SH *h, void *i) { return acq385(1, "AcquireCredentialsHandleW", a, b, c, d, e, f, g, h, i); }
static LONG isc385(const char *fn, SH *cred, SH *ctx, void *target, A req, A r1, A rep, void *in, A r2, SH *nctx, void *out, void *attr, void *exp)
{
    typedef LONG (WINAPI *P)(SH *, SH *, void *, A, A, A, void *, A, SH *, void *, void *, void *); int net = mine385(cred) || mine385(ctx); P f = (P)side385(net, fn); LONG r;
    if (!f) return NOFN;
    r = f(cred, ctx, target, req, r1, rep, in, r2, nctx, out, attr, exp);
    if (net && r >= 0) put385(nctx ? nctx : ctx);
    return r;
}
REXAPI LONG WINAPI rexd_InitializeSecurityContextA(SH *a, SH *b, void *c, A d, A e, A f, void *g, A h, SH *i, void *j, void *k, void *l) { return isc385("InitializeSecurityContextA", a, b, c, d, e, f, g, h, i, j, k, l); }
REXAPI LONG WINAPI rexd_InitializeSecurityContextW(SH *a, SH *b, void *c, A d, A e, A f, void *g, A h, SH *i, void *j, void *k, void *l) { return isc385("InitializeSecurityContextW", a, b, c, d, e, f, g, h, i, j, k, l); }
REXAPI LONG WINAPI rexd_AcceptSecurityContext(SH *cred, SH *ctx, void *in, A req, A rep, SH *nctx, void *out, void *attr, void *exp)
{
    typedef LONG (WINAPI *P)(SH *, SH *, void *, A, A, SH *, void *, void *, void *); int net = mine385(cred) || mine385(ctx); P f = (P)side385(net, "AcceptSecurityContext"); LONG r;
    if (!f) return NOFN;
    r = f(cred, ctx, in, req, rep, nctx, out, attr, exp);
    if (net && r >= 0) put385(nctx ? nctx : ctx);
    return r;
}
static LONG end385(const char *fn, SH *h) { typedef LONG (WINAPI *P)(SH *); int net = mine385(h); P f = (P)side385(net, fn); SH k; LONG r; if (!f) return NOFN; if (h) k = *h; r = f(h); if (net) out385(&k); return r; }
REXAPI LONG WINAPI rexd_FreeCredentialsHandle(SH *h) { return end385("FreeCredentialsHandle", h); }
REXAPI LONG WINAPI rexd_DeleteSecurityContext(SH *h) { return end385("DeleteSecurityContext", h); }
#define H1(n) REXAPI LONG WINAPI rexd_##n(SH *h) { typedef LONG (WINAPI *P)(SH *); P f = (P)side385(mine385(h), #n); return f ? f(h) : NOFN; }
#define H2(n) REXAPI LONG WINAPI rexd_##n(SH *h, A a) { typedef LONG (WINAPI *P)(SH *, A); P f = (P)side385(mine385(h), #n); return f ? f(h, a) : NOFN; }
#define H3(n) REXAPI LONG WINAPI rexd_##n(SH *h, A a, A b) { typedef LONG (WINAPI *P)(SH *, A, A); P f = (P)side385(mine385(h), #n); return f ? f(h, a, b) : NOFN; }
#define H4(n) REXAPI LONG WINAPI rexd_##n(SH *h, A a, A b, A c) { typedef LONG (WINAPI *P)(SH *, A, A, A); P f = (P)side385(mine385(h), #n); return f ? f(h, a, b, c) : NOFN; }
H1(ImpersonateSecurityContext)
H1(RevertSecurityContext)
H2(ApplyControlToken)
H2(CompleteAuthToken)
H2(QuerySecurityContextToken)
H3(QueryContextAttributesA)
H3(QueryContextAttributesW)
H3(QueryCredentialsAttributesA)
H3(QueryCredentialsAttributesW)
H4(EncryptMessage)
H4(DecryptMessage)
H4(SealMessage)
H4(UnsealMessage)
H4(MakeSignature)
H4(VerifySignature)
H4(ExportSecurityContext)
H4(SetContextAttributesA)
H4(SetContextAttributesW)
static LONG info385(int wide, const char *fn, void *name, void *out) { typedef LONG (WINAPI *P)(void *, void *); P f = (P)side385(tls385(name, wide), fn); return f ? f(name, out) : NOFN; }
REXAPI LONG WINAPI rexd_QuerySecurityPackageInfoA(void *name, void *out) { return info385(0, "QuerySecurityPackageInfoA", name, out); }
REXAPI LONG WINAPI rexd_QuerySecurityPackageInfoW(void *name, void *out) { return info385(1, "QuerySecurityPackageInfoW", name, out); }
/* memory of either side: REXNET's is from the process' heap; the system's may be pages of its own, which only it can free */
REXAPI LONG WINAPI rexd_FreeContextBuffer(void *p)
{
    typedef LONG (WINAPI *P)(void *); typedef BOOL (WINAPI *HV)(HANDLE, DWORD, LPCVOID); FARPROC sys = rexsh_net_host(7, "FreeContextBuffer"); P f;
    HV hv = (HV)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "HeapValidate");      /* (not on NT 3.1, which has no SSPI either) */
    f = (P)(sys && !(rexsh_net_own() && p && hv && hv(GetProcessHeap(), 0, p)) ? sys : net385("FreeContextBuffer"));
    if (!f) f = (P)sys;
    return f ? f(p) : NOFN;
}
A WINAPI rexn_EnumerateSecurityPackagesA(A, A); A WINAPI rexn_EnumerateSecurityPackagesW(A, A); A WINAPI rexn_AddCredentialsA(A, A, A, A, A, A, A, A); A WINAPI rexn_AddCredentialsW(A, A, A, A, A, A, A, A);
A WINAPI rexn_ImportSecurityContextA(A, A, A, A); A WINAPI rexn_ImportSecurityContextW(A, A, A, A); A WINAPI rexn_InitSecurityInterfaceA(void); A WINAPI rexn_InitSecurityInterfaceW(void);
extern DWORD rexsh_net_binds;           /* shimapi182.c: REXNET.DLL asks for its own table */
static void *self385(const char *n) { typedef void *(WINAPI *P)(void); HMODULE m = GetModuleHandleA("REXNET.DLL"); P f = m ? (P)GetProcAddress(m, n) : NULL; return f ? f() : NULL; }
/* the table of all of them, which most programs work with */
#define T385(n) (void *)rexd_##n
#define TABLE(x) { (void *)1, (void *)rexn_EnumerateSecurityPackages##x, T385(QueryCredentialsAttributes##x), T385(AcquireCredentialsHandle##x), T385(FreeCredentialsHandle), NULL, T385(InitializeSecurityContext##x), \
    T385(AcceptSecurityContext), T385(CompleteAuthToken), T385(DeleteSecurityContext), T385(ApplyControlToken), T385(QueryContextAttributes##x), T385(ImpersonateSecurityContext), T385(RevertSecurityContext), \
    T385(MakeSignature), T385(VerifySignature), T385(FreeContextBuffer), T385(QuerySecurityPackageInfo##x), T385(EncryptMessage), T385(DecryptMessage), T385(ExportSecurityContext), (void *)rexn_ImportSecurityContext##x, \
    (void *)rexn_AddCredentials##x, NULL, T385(QuerySecurityContextToken), T385(EncryptMessage), T385(DecryptMessage), NULL }
REXAPI void *WINAPI rexd_InitSecurityInterfaceA(void) { static void *t[28] = TABLE(A); if (rexsh_net_binds == GetCurrentThreadId()) return self385("InitSecurityInterfaceA"); return rexsh_net_own() ? (void *)t : (void *)rexn_InitSecurityInterfaceA(); }
REXAPI void *WINAPI rexd_InitSecurityInterfaceW(void) { static void *t[28] = TABLE(W); if (rexsh_net_binds == GetCurrentThreadId()) return self385("InitSecurityInterfaceW"); return rexsh_net_own() ? (void *)t : (void *)rexn_InitSecurityInterfaceW(); }

/* ---- WININET: what a control of Internet Explorer in the program's window has to know too -- */
#define BOTH(n, decl, use, when) A WINAPI rexn_##n decl; REXAPI A WINAPI rexd_##n decl { A r = rexn_##n use; \
    if ((when) && rexsh_net_own()) { typedef A (WINAPI *P) decl; P f = (P)rexsh_net_host(0, #n); DWORD e = GetLastError(); if (f) f use; SetLastError(e); } return r; }
BOTH(InternetSetCookieA, (A a, A b, A c), (a, b, c), 1)
BOTH(InternetSetCookieW, (A a, A b, A c), (a, b, c), 1)
BOTH(InternetSetCookieExA, (A a, A b, A c, A d, A e5), (a, b, c, d, e5), 1)
BOTH(InternetSetCookieExW, (A a, A b, A c, A d, A e5), (a, b, c, d, e5), 1)
BOTH(InternetSetOptionA, (A a, A b, A c, A d), (a, b, c, d), !a)
BOTH(InternetSetOptionW, (A a, A b, A c, A d), (a, b, c, d), !a)

/* ---- WINHTTP: the user's settings for connections ------------------------------------------
 * They are the system's, and no handle goes with them: its own function is asked, if it has one.  REXNET's knows the form
 * Internet Explorer 5 and later keep (Connections\DefaultConnectionSettings); without that the older one counts,
 * ProxyEnable and ProxyServer (measured on XP: "no proxy, find one yourself" with a proxy entered there). */
typedef struct { BOOL detect; LPWSTR url, proxy, bypass; } IEPROXY;
static LPWSTR wide385(HKEY k, const char *n)
{
    char a[1024]; DWORD cb = sizeof a - 1, ty = 0; int c; LPWSTR w;
    if (RegQueryValueExA(k, n, NULL, &ty, (BYTE *)a, &cb) != ERROR_SUCCESS || (ty != REG_SZ && ty != REG_EXPAND_SZ) || cb >= sizeof a) return NULL;
    a[cb] = 0; if (!a[0]) return NULL;
    c = MultiByteToWideChar(CP_ACP, 0, a, -1, NULL, 0); w = (LPWSTR)GlobalAlloc(GMEM_FIXED, (SIZE_T)c * 2); if (w) MultiByteToWideChar(CP_ACP, 0, a, -1, w, c);
    return w;
}
A WINAPI rexn_WinHttpGetIEProxyConfigForCurrentUser(A);
REXAPI BOOL WINAPI rexd_WinHttpGetIEProxyConfigForCurrentUser(IEPROXY *c)
{
    typedef BOOL (WINAPI *P)(IEPROXY *); P f = (P)rexsh_net_host(1, "WinHttpGetIEProxyConfigForCurrentUser"); BOOL r; HKEY k, s; DWORD on = 0, cb = sizeof on, ty = 0; LONG has = 1;
    if (f) return f(c);
    r = (BOOL)rexn_WinHttpGetIEProxyConfigForCurrentUser((A)c);
    if (!r || !c || c->proxy || c->url) return r;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Microsoft\\Windows\\CurrentVersion\\Internet Settings", 0, KEY_READ, &k) != ERROR_SUCCESS) return r;
    if (RegOpenKeyExA(k, "Connections", 0, KEY_READ, &s) == ERROR_SUCCESS) { has = RegQueryValueExA(s, "DefaultConnectionSettings", NULL, NULL, NULL, NULL); RegCloseKey(s); }
    if (has != ERROR_SUCCESS) {
        if (RegQueryValueExA(k, "ProxyEnable", NULL, &ty, (BYTE *)&on, &cb) == ERROR_SUCCESS && cb >= 1 && on) {
            c->proxy = wide385(k, "ProxyServer"); if (c->proxy) { c->bypass = wide385(k, "ProxyOverride"); c->detect = FALSE; }
        }
        if (!c->proxy) c->url = wide385(k, "AutoConfigURL");
    }
    RegCloseKey(k);
    return r;
}
