/*
 * shimapi421.c - RetroExtender shim, batch 421: what the C++/CX and .NET runtimes ask for besides the classes
 * by ages2001
 *
 *   kernel32  ResolveDelayLoadedAPI, ResolveDelayLoadsFromDll,
 *             QueryOptionalDelayLoadedAPI (Windows 8 and 10: the compiler's
 *             delay-load helper became a function of the system; Store
 *             programs are made with it, first seen with Microsoft's
 *             advertising library, whose import of it kept it from loading)
 *   combase   RoGetParameterizedTypeInstanceIID and its two companions: the
 *             number (IID) of a generic interface with its types,
 *             IVector<String>.  The caller tells what each name is through
 *             IRoMetaDataLocator; the number is a hash of the description
 *             ("The Windows Runtime (WinRT) type system", Guid generation for
 *             parameterized types).  .NET 4.8's CLR asks for them as soon as
 *             there is a RoInitialize.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexhash.h"
#define REXAPI

/* ---- delay-loaded functions ---------------------------------------------------------------- */
typedef struct { DWORD at, name, mod, iat, in, bound, unload, stamp; } DLD421;                 /* IMAGE_DELAYLOAD_DESCRIPTOR: all are RVAs */
typedef struct { ULONG size; const DLD421 *d; PVOID *thunk; LPCSTR dll; ULONG byname; union { LPCSTR name; ULONG ord; } api; PVOID base, unused; ULONG err; } DLI421;         /* DELAYLOAD_INFO */
typedef FARPROC (WINAPI *HOOK421)(ULONG why, DLI421 *i); typedef FARPROC (WINAPI *SYSH421)(LPCSTR dll, LPCSTR fn);
static HMODULE load421(LPCSTR n)                         /* by way of REXCORE, which knows the runtime DLLs and prepares the program's own */
{ typedef HMODULE (WINAPI *P)(LPCSTR, HANDLE, DWORD); HMODULE c = GetModuleHandleA("REXCORE.DLL"); P f = c ? (P)GetProcAddress(c, "LoadLibraryExA") : NULL; return f ? f(n, NULL, 0) : LoadLibraryA(n); }
static FARPROC proc421(HMODULE m, LPCSTR n) { typedef FARPROC (WINAPI *P)(HMODULE, LPCSTR); HMODULE c = GetModuleHandleA("REXCORE.DLL"); P f = c ? (P)GetProcAddress(c, "GetProcAddress") : NULL; return f ? f(m, n) : GetProcAddress(m, n); }
REXAPI PVOID WINAPI rex_ResolveDelayLoadedAPI(PVOID base, const DLD421 *d, PVOID hook, PVOID syshook, PVOID *thunk, ULONG flags)
{
    BYTE *b = (BYTE *)base; HMODULE *mod, m; LPCSTR dll, fn; ULONG_PTR t; FARPROC p = NULL; DWORD err = 0; DLI421 i; (void)flags;
    if (!b || !d || !thunk) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    dll = (LPCSTR)(b + d->name); mod = (HMODULE *)(b + d->mod); t = ((ULONG_PTR *)(b + d->in))[thunk - (PVOID *)(b + d->iat)];
#ifdef _WIN64
    fn = t & 0x8000000000000000ULL ? (LPCSTR)(t & 0xFFFF) : (LPCSTR)(b + t + 2);
#else
    fn = t & 0x80000000UL ? (LPCSTR)(t & 0xFFFF) : (LPCSTR)(b + t + 2);
#endif
    m = *mod; if (!m) { m = load421(dll); if (m) *mod = m; else err = GetLastError(); }
    if (m) { p = proc421(m, fn); if (!p) err = GetLastError(); }
    if (p) { DWORD old; if (IsBadWritePtr(thunk, sizeof *thunk)) { if (VirtualProtect(thunk, sizeof *thunk, PAGE_READWRITE, &old)) { *thunk = (PVOID)p; VirtualProtect(thunk, sizeof *thunk, old, &old); } } else *thunk = (PVOID)p; return (PVOID)p; }
    rexsh_trace("delay load: not there", ((ULONG_PTR)fn >> 16) ? fn : dll, err, m != NULL);
    if (hook) {
        memset(&i, 0, sizeof i); i.size = sizeof i; i.d = d; i.thunk = thunk; i.dll = dll; i.byname = ((ULONG_PTR)fn >> 16) != 0; if (i.byname) i.api.name = fn; else i.api.ord = (ULONG)(ULONG_PTR)fn; i.base = m; i.err = err ? err : ERROR_PROC_NOT_FOUND;
        p = ((HOOK421)hook)(m ? 4 : 3, &i);              /* DELAYLOAD_GPA_FAILURE is 4; 3: the DLL */
    }
    if (!p && syshook) p = ((SYSH421)syshook)(dll, fn);
    if (p) *thunk = (PVOID)p;
    return (PVOID)p;
}
REXAPI LONG WINAPI rex_ResolveDelayLoadsFromDll(PVOID base, LPCSTR dll, ULONG flags)
{
    BYTE *b = (BYTE *)base; const IMAGE_NT_HEADERS *h; const DLD421 *d; DWORD r; (void)flags;
    if (!b || !dll) return (LONG)0xC000000DL;
    h = (const IMAGE_NT_HEADERS *)(b + ((const IMAGE_DOS_HEADER *)b)->e_lfanew); r = h->OptionalHeader.DataDirectory[13].VirtualAddress; if (!r) return (LONG)0xC0000135L;
    for (d = (const DLD421 *)(b + r); d->name; d++) if (!lstrcmpiA((LPCSTR)(b + d->name), dll)) {
        PVOID *t; const ULONG_PTR *n = (const ULONG_PTR *)(b + d->in);
        for (t = (PVOID *)(b + d->iat); *n; n++, t++) if (!rex_ResolveDelayLoadedAPI(base, d, NULL, NULL, t, 0)) return (LONG)0xC0000139L;        /* STATUS_ENTRYPOINT_NOT_FOUND */
        return 0;
    }
    return (LONG)0xC0000135L;                            /* STATUS_DLL_NOT_FOUND */
}
REXAPI BOOL WINAPI rex_QueryOptionalDelayLoadedAPI(HMODULE from, LPCSTR dll, LPCSTR fn, DWORD z) { HMODULE m = load421(dll); (void)from; (void)z; if (m && proc421(m, fn)) return TRUE; if (m) SetLastError(ERROR_PROC_NOT_FOUND); return FALSE; }

/* ---- the numbers of generic interfaces --------------------------------------------------------- */
typedef struct { char *s; int n, cap; HRESULT hr; } SIG421;
typedef struct BLD421 { const void *const *v; SIG421 *g; PVOID loc; int args, told, depth; } BLD421;         /* IRoSimpleMetaDataBuilder; args: so many types follow */
static void add421(SIG421 *g, const char *t)
{
    int L = lstrlenA(t);
    if (g->n + L + 1 > g->cap) { int c = (g->cap ? g->cap * 2 : 512) + L; char *q = (char *)HeapAlloc(GetProcessHeap(), 0, c); if (!q) { g->hr = E_OUTOFMEMORY; return; } if (g->s) { memcpy(q, g->s, g->n); HeapFree(GetProcessHeap(), 0, g->s); } g->s = q; g->cap = c; }
    memcpy(g->s + g->n, t, L + 1); g->n += L;
}
static void addw421(SIG421 *g, LPCWSTR w) { char b[8]; for (; *w; w++) { WCHAR c = *w; if (c < 0x80) { b[0] = (char)c; b[1] = 0; } else if (c < 0x800) { b[0] = (char)(0xC0 | c >> 6); b[1] = (char)(0x80 | (c & 63)); b[2] = 0; } else { b[0] = (char)(0xE0 | c >> 12); b[1] = (char)(0x80 | (c >> 6 & 63)); b[2] = (char)(0x80 | (c & 63)); b[3] = 0; } add421(g, b); } }
static void addg421(SIG421 *g, const GUID *i) { char b[48]; wsprintfA(b, "{%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x}", i->Data1, i->Data2, i->Data3, i->Data4[0], i->Data4[1], i->Data4[2], i->Data4[3], i->Data4[4], i->Data4[5], i->Data4[6], i->Data4[7]); add421(g, b); }
static void type421(SIG421 *g, PVOID loc, const LPCWSTR *e, UINT n, UINT *at, int depth);
#define SAY(b) if ((b)->told++) return E_UNEXPECTED
static HRESULT STDMETHODCALLTYPE b_if(BLD421 *b, GUID i) { SAY(b); addg421(b->g, &i); return S_OK; }
static HRESULT STDMETHODCALLTYPE b_del(BLD421 *b, GUID i) { SAY(b); add421(b->g, "delegate("); addg421(b->g, &i); add421(b->g, ")"); return S_OK; }
static HRESULT named421(BLD421 *b, const char *how, LPCWSTR n, LPCWSTR dn, const GUID *i, UINT k, const LPCWSTR *e)
{
    UINT at = 0; SAY(b);
    add421(b->g, how); addw421(b->g, n); add421(b->g, ";");
    if (e) { type421(b->g, b->loc, e, k, &at, b->depth + 1); if (at != k) b->g->hr = E_INVALIDARG; } else if (i) addg421(b->g, i); else type421(b->g, b->loc, &dn, 1, &at, b->depth + 1);
    add421(b->g, ")"); return b->g->hr;
}
static HRESULT STDMETHODCALLTYPE b_ig(BLD421 *b, LPCWSTR n, LPCWSTR dn, const GUID *i) { return named421(b, "ig(", n, dn, i, 0, NULL); }
static HRESULT STDMETHODCALLTYPE b_igp(BLD421 *b, LPCWSTR n, UINT k, const LPCWSTR *e) { return named421(b, "ig(", n, NULL, NULL, k, e); }
static HRESULT STDMETHODCALLTYPE b_rc(BLD421 *b, LPCWSTR n, LPCWSTR dn, const GUID *i) { return named421(b, "rc(", n, dn, i, 0, NULL); }
static HRESULT STDMETHODCALLTYPE b_rcp(BLD421 *b, LPCWSTR n, UINT k, const LPCWSTR *e) { return named421(b, "rc(", n, NULL, NULL, k, e); }
static HRESULT STDMETHODCALLTYPE b_st(BLD421 *b, LPCWSTR n, UINT k, const LPCWSTR *f) { UINT i, at; SAY(b); add421(b->g, "struct("); addw421(b->g, n); for (i = 0; i < k; i++) { add421(b->g, ";"); at = 0; type421(b->g, b->loc, f + i, 1, &at, b->depth + 1); } add421(b->g, ")"); return b->g->hr; }
static HRESULT STDMETHODCALLTYPE b_en(BLD421 *b, LPCWSTR n, LPCWSTR base) { UINT at = 0; SAY(b); add421(b->g, "enum("); addw421(b->g, n); add421(b->g, ";"); type421(b->g, b->loc, &base, 1, &at, b->depth + 1); add421(b->g, ")"); return b->g->hr; }
static HRESULT STDMETHODCALLTYPE b_pi(BLD421 *b, GUID i, UINT n) { SAY(b); add421(b->g, "pinterface("); addg421(b->g, &i); b->args = (int)n; return S_OK; }
static HRESULT STDMETHODCALLTYPE b_pd(BLD421 *b, GUID i, UINT n) { return b_pi(b, i, n); }
static const void *const V421[] = { (void *)b_if, (void *)b_del, (void *)b_ig, (void *)b_igp, (void *)b_rc, (void *)b_rcp, (void *)b_st, (void *)b_en, (void *)b_pi, (void *)b_pd };
static int same421(LPCWSTR w, const char *s) { while (*w && *w == (WCHAR)(BYTE)*s) w++, s++; return !*w && !*s; }
static void type421(SIG421 *g, PVOID loc, const LPCWSTR *e, UINT n, UINT *at, int depth)
{
    static const struct { const char *n, *s; } S[] = { { "UInt8", "u1" }, { "Int16", "i2" }, { "UInt16", "u2" }, { "Int32", "i4" }, { "UInt32", "u4" }, { "Int64", "i8" }, { "UInt64", "u8" }, { "Single", "f4" }, { "Double", "f8" }, { "Boolean", "b1" }, { "Char16", "c2" }, { "String", "string" }, { "Guid", "g16" }, { "Object", "cinterface(IInspectable)" } };
    BLD421 b; int i; HRESULT hr; LPCWSTR w;
    if (g->hr) return;
    if (*at >= n || depth > 60 || (w = e[*at]) == NULL) { g->hr = E_INVALIDARG; return; }
    ++*at;
    for (i = 0; i < 14; i++) if (same421(w, S[i].n)) { add421(g, S[i].s); return; }
    b.v = V421; b.g = g; b.loc = loc; b.args = b.told = 0; b.depth = depth;
    hr = ((HRESULT (STDMETHODCALLTYPE *)(PVOID, LPCWSTR, BLD421 *))(*(PVOID **)loc)[0])(loc, w, &b);
    if (FAILED(hr)) { g->hr = hr; return; }
    if (!b.told) { g->hr = E_UNEXPECTED; return; }
    if (b.args) { for (i = 0; i < b.args; i++) { add421(g, ";"); type421(g, loc, e, n, at, depth + 1); } add421(g, ")"); }
}
REXAPI HRESULT WINAPI rex_RoGetParameterizedTypeInstanceIID(UINT n, const LPCWSTR *e, PVOID loc, GUID *iid, char **extra)
{
    static const BYTE ns[16] = { 0x11, 0xF4, 0x7A, 0xD5, 0x7B, 0x73, 0x42, 0xC0, 0xAB, 0xAE, 0x87, 0x8B, 0x1E, 0x16, 0xAD, 0xEE }; SIG421 g; UINT at = 0; RXH_CTX c; BYTE h[20];
    if (extra) *extra = NULL;
    if (!n || !e || !loc || !iid) return E_INVALIDARG;
    memset(iid, 0, sizeof *iid); memset(&g, 0, sizeof g); type421(&g, loc, e, n, &at, 0); if (!g.hr && at != n) g.hr = E_INVALIDARG;
    if (g.hr) { if (g.s) HeapFree(GetProcessHeap(), 0, g.s); return g.hr; }
    rxh_init(&c, RXH_SHA1); rxh_update(&c, ns, 16); rxh_update(&c, (const BYTE *)g.s, g.n); rxh_final(&c, h);
    h[6] = (BYTE)((h[6] & 15) | 0x50); h[8] = (BYTE)((h[8] & 0x3F) | 0x80);                  /* version 5, RFC 4122 */
    iid->Data1 = (DWORD)h[0] << 24 | (DWORD)h[1] << 16 | (DWORD)h[2] << 8 | h[3]; iid->Data2 = (WORD)(h[4] << 8 | h[5]); iid->Data3 = (WORD)(h[6] << 8 | h[7]); memcpy(iid->Data4, h + 8, 8);
    if (extra) *extra = g.s; else HeapFree(GetProcessHeap(), 0, g.s);
    return S_OK;
}
REXAPI LPCSTR WINAPI rex_RoParameterizedTypeExtraGetTypeSignature(const char *x) { return x; }
REXAPI void WINAPI rex_RoFreeParameterizedTypeExtra(char *x) { if (x) HeapFree(GetProcessHeap(), 0, x); }
