/*
 * shimapi204.c - RetroExtender shim, batch 204: the basics of the Windows Runtime
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Programs of the last years are bound to these functions (api-ms-win-core-
 * winrt-string, -winrt-error and their kin) although most of them use the
 * Windows Runtime only where there is one.  The strings, the apartments and
 * the error objects do not depend on it; they work here as on Windows 8.  The
 * classes "Windows.*" are the system's: on a system without them the answer
 * is the documented one, REGDB_E_CLASSNOTREG.
 *
 *   strings   WindowsCreateString(Reference) WindowsDeleteString
 *             WindowsDuplicateString WindowsGetStringLen
 *             WindowsGetStringRawBuffer WindowsIsStringEmpty
 *             WindowsStringHasEmbeddedNull WindowsCompareStringOrdinal
 *             WindowsConcatString WindowsReplaceString WindowsSubstring
 *             WindowsSubstringWithSpecifiedLength WindowsTrimStringStart / End
 *             WindowsPreallocateStringBuffer WindowsPromoteStringBuffer
 *             WindowsDeleteStringBuffer WindowsInspectString
 *             HSTRING_UserSize / Marshal / Unmarshal / Free
 *   classes   RoInitialize RoUninitialize RoActivateInstance
 *             RoGetActivationFactory RoRegisterActivationFactories
 *             RoRevokeActivationFactories RoGetApartmentIdentifier
 *             RoRegisterForApartmentShutdown RoUnregister... RoGetAgileReference
 *             RoGetServerActivatableClasses CoIncrementMTAUsage
 *             CoDecrementMTAUsage
 *   errors    RoOriginateError(W) RoOriginateLanguageException RoTransformError(W)
 *             RoCaptureErrorContext RoFailFastWithErrorContext RoClearError
 *             GetRestrictedErrorInfo SetRestrictedErrorInfo
 *             RoGetMatchingRestrictedErrorInfo RoReportUnhandledError
 *             RoReportFailedDelegate RoGet- RoSetErrorReportingFlags
 *             IsErrorPropagationEnabled SetErrorInfo GetErrorInfo CreateErrorInfo
 *
 * The strings have the layout of the system's own: C++/WinRT builds some of
 * them itself and reads the others directly.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);         /* shimapi25.c */
void WINAPI rex_RaiseFailFastException(PEXCEPTION_RECORD rec, PCONTEXT ctx, DWORD flags);      /* shimapi200.c */
HRESULT WINAPI rex_CoInitializeEx(LPVOID r, DWORD m); void WINAPI rex_CoUninitialize(void); LPVOID WINAPI rex_CoTaskMemAlloc(SIZE_T n);   /* shimapi11.c */
typedef OLECHAR *BS204;
BS204 WINAPI rex_SysAllocStringLen(const OLECHAR *s, UINT n); void WINAPI rex_SysFreeString(BS204 s);
int WINAPI rex_CompareStringOrdinal(LPCWSTR a, int na, LPCWSTR b, int nb, BOOL ic);
int rexsh_pkg_class(LPCWSTR cls, WCHAR *dll); HRESULT rexsh_wrt_factory(PVOID name, PVOID *out);              /* shimapi420.c */

#define E204_NOTIMPL ((HRESULT)0x80004001L)
#define E204_NOIF    ((HRESULT)0x80004002L)
#define E204_POINTER ((HRESULT)0x80004003L)
#define E204_BOUNDS  ((HRESULT)0x8000000BL)
#define E204_INVALID ((HRESULT)0x80070057L)
#define E204_NOMEM   ((HRESULT)0x8007000EL)
#define E204_NOCLASS ((HRESULT)0x80040154L)

/* of the DLL the program has loaded: the system's, or the copy RetroExtender put beside it (RXOLE32.DLL) */
static FARPROC sys204(const char *dll, const char *fn)
{
    char al[16]; int i; HMODULE m;
    al[0] = 'R'; al[1] = 'X'; for (i = 0; i < 6 && dll[i] != '.'; i++) al[2 + i] = dll[i];
    lstrcpyA(al + 2 + i, ".DLL");
    m = GetModuleHandleA(al); if (!m) m = GetModuleHandleA(dll);
    return m ? GetProcAddress(m, fn) : NULL;
}

/* ---- strings --------------------------------------------------------------------- */
typedef struct {                                         /* the system's layout (as C++/WinRT has it in its headers) */
    UINT flags, len, pad1, pad2; const WCHAR *s;
} HH204;                                                 /* 20 bytes, 24 on x64: HSTRING_HEADER */
typedef struct { HH204 h; LONG ref; WCHAR buf[1]; } HS204;
#define REF204 1                                         /* a "fast pass" string in the caller's own memory */
static const WCHAR g_empty[1] = { 0 };
#define HOF(b) ((HS204 *)((BYTE *)(b) - (size_t)((HS204 *)0)->buf))

static HS204 *hs_new(UINT n)
{
    HS204 *h;
    if (n > 0x3FFFFFF0UL) return NULL;
    h = (HS204 *)HeapAlloc(GetProcessHeap(), 0, sizeof *h + (SIZE_T)n * sizeof(WCHAR));
    if (!h) return NULL;
    h->h.flags = 0; h->h.len = n; h->h.pad1 = h->h.pad2 = 0; h->h.s = h->buf; h->ref = 1; h->buf[n] = 0;
    return h;
}
REXAPI HRESULT WINAPI rex_WindowsCreateString(LPCWSTR s, UINT n, PVOID *out)
{
    HS204 *h;
    if (!out) return E204_INVALID;
    *out = NULL;
    if (!n) return S_OK;
    if (!s) return E204_POINTER;
    if ((h = hs_new(n)) == NULL) return E204_NOMEM;
    memcpy(h->buf, s, n * sizeof(WCHAR));
    *out = h;
    return S_OK;
}
REXAPI HRESULT WINAPI rex_WindowsCreateStringReference(LPCWSTR s, UINT n, PVOID hdr, PVOID *out)
{
    HH204 *h = (HH204 *)hdr;
    if (!out || !hdr) return E204_INVALID;
    if (s && s[n]) return E204_INVALID;                  /* it has to end there */
    *out = NULL;
    if (!n) return S_OK;
    if (!s) return E204_POINTER;
    h->flags = REF204; h->len = n; h->pad1 = h->pad2 = 0; h->s = s;
    *out = h;
    return S_OK;
}
REXAPI HRESULT WINAPI rex_WindowsDeleteString(PVOID str)
{
    HS204 *h = (HS204 *)str;
    if (h && !(h->h.flags & REF204) && rexl_add(&h->ref, -1) == 0) HeapFree(GetProcessHeap(), 0, h);
    return S_OK;
}
REXAPI HRESULT WINAPI rex_WindowsDuplicateString(PVOID str, PVOID *out)
{
    HS204 *h = (HS204 *)str;
    if (!out) return E204_INVALID;
    if (h && (h->h.flags & REF204)) return rex_WindowsCreateString(h->h.s, h->h.len, out);
    if (h) rexl_add(&h->ref, 1);
    *out = h;
    return S_OK;
}
REXAPI UINT WINAPI rex_WindowsGetStringLen(PVOID str) { return str ? ((HS204 *)str)->h.len : 0; }
REXAPI LPCWSTR WINAPI rex_WindowsGetStringRawBuffer(PVOID str, UINT *n)
{
    if (n) *n = str ? ((HS204 *)str)->h.len : 0;
    return str ? ((HS204 *)str)->h.s : g_empty;
}
REXAPI BOOL WINAPI rex_WindowsIsStringEmpty(PVOID str) { return !str || !((HS204 *)str)->h.len; }
REXAPI HRESULT WINAPI rex_WindowsStringHasEmbeddedNull(PVOID str, BOOL *out)
{
    HS204 *h = (HS204 *)str; UINT i;
    if (!out) return E204_INVALID;
    *out = FALSE;
    if (h) for (i = 0; i < h->h.len; i++) if (!h->h.s[i]) { *out = TRUE; break; }
    return S_OK;
}
REXAPI HRESULT WINAPI rex_WindowsCompareStringOrdinal(PVOID a, PVOID b, INT *r)
{
    UINT na, nb, i; LPCWSTR x, y;
    if (!r) return E204_INVALID;
    x = rex_WindowsGetStringRawBuffer(a, &na); y = rex_WindowsGetStringRawBuffer(b, &nb);
    *r = 0;
    for (i = 0; i < na && i < nb; i++) if (x[i] != y[i]) { *r = x[i] < y[i] ? -1 : 1; return S_OK; }
    if (na != nb) *r = na < nb ? -1 : 1;
    return S_OK;
}
REXAPI HRESULT WINAPI rex_WindowsSubstringWithSpecifiedLength(PVOID str, UINT at, UINT n, PVOID *out)
{
    UINT len = rex_WindowsGetStringLen(str);
    if (!out) return E204_INVALID;
    if (at + n < at || at + n > len) return E204_BOUNDS;
    if (!n) { *out = NULL; return S_OK; }
    return rex_WindowsCreateString(((HS204 *)str)->h.s + at, n, out);
}
REXAPI HRESULT WINAPI rex_WindowsSubstring(PVOID str, UINT at, PVOID *out)
{
    UINT len = rex_WindowsGetStringLen(str);
    if (!out) return E204_INVALID;
    if (at > len) return E204_BOUNDS;
    return rex_WindowsSubstringWithSpecifiedLength(str, at, len - at, out);
}
REXAPI HRESULT WINAPI rex_WindowsConcatString(PVOID a, PVOID b, PVOID *out)
{
    UINT na, nb; LPCWSTR x, y; HS204 *h;
    if (!out) return E204_INVALID;
    if (!a) return rex_WindowsDuplicateString(b, out);
    if (!b) return rex_WindowsDuplicateString(a, out);
    x = rex_WindowsGetStringRawBuffer(a, &na); y = rex_WindowsGetStringRawBuffer(b, &nb);
    if (!na && !nb) { *out = NULL; return S_OK; }
    if (na + nb < na || (h = hs_new(na + nb)) == NULL) return E204_NOMEM;
    memcpy(h->buf, x, na * sizeof(WCHAR)); memcpy(h->buf + na, y, nb * sizeof(WCHAR));
    *out = h;
    return S_OK;
}
static UINT find204(LPCWSTR s, UINT n, UINT from, LPCWSTR p, UINT np)    /* n: not there */
{
    for (; from + np <= n; from++) if (!memcmp(s + from, p, np * sizeof(WCHAR))) return from;
    return n;
}
REXAPI HRESULT WINAPI rex_WindowsReplaceString(PVOID str, PVOID what, PVOID with, PVOID *out)
{
    UINT n, np, nr, i, k, hits = 0; LPCWSTR s, p, r; WCHAR *d; HS204 *h; ULONGLONG len;
    if (!out || rex_WindowsIsStringEmpty(what)) return E204_INVALID;
    s = rex_WindowsGetStringRawBuffer(str, &n); p = rex_WindowsGetStringRawBuffer(what, &np); r = rex_WindowsGetStringRawBuffer(with, &nr);
    for (i = 0; (k = find204(s, n, i, p, np)) < n; i = k + np) hits++;
    if (!hits) return rex_WindowsDuplicateString(str, out);
    len = (ULONGLONG)(n - hits * np) + (ULONGLONG)hits * nr;
    if (len > 0x3FFFFFF0UL) return E204_NOMEM;
    if (!len) { *out = NULL; return S_OK; }
    if ((h = hs_new((UINT)len)) == NULL) return E204_NOMEM;
    for (d = h->buf, i = 0; (k = find204(s, n, i, p, np)) < n; i = k + np) {
        memcpy(d, s + i, (k - i) * sizeof(WCHAR)); d += k - i;
        memcpy(d, r, nr * sizeof(WCHAR)); d += nr;
    }
    memcpy(d, s + i, (n - i) * sizeof(WCHAR));
    *out = h;
    return S_OK;
}
static int among204(WCHAR c, LPCWSTR set, UINT n) { UINT i; for (i = 0; i < n; i++) if (set[i] == c) return 1; return 0; }
static HRESULT trim204(PVOID str, PVOID chars, PVOID *out, int end)
{
    UINT n, nc, a = 0, b; LPCWSTR s, c;
    if (!out || rex_WindowsIsStringEmpty(chars)) return E204_INVALID;
    s = rex_WindowsGetStringRawBuffer(str, &n); c = rex_WindowsGetStringRawBuffer(chars, &nc);
    b = n;
    if (end) while (b > 0 && among204(s[b - 1], c, nc)) b--;
    else while (a < n && among204(s[a], c, nc)) a++;
    if (b - a == n) return rex_WindowsDuplicateString(str, out);
    return rex_WindowsCreateString(s + a, b - a, out);
}
REXAPI HRESULT WINAPI rex_WindowsTrimStringStart(PVOID str, PVOID chars, PVOID *out) { return trim204(str, chars, out, 0); }
REXAPI HRESULT WINAPI rex_WindowsTrimStringEnd(PVOID str, PVOID chars, PVOID *out) { return trim204(str, chars, out, 1); }
REXAPI HRESULT WINAPI rex_WindowsPreallocateStringBuffer(UINT n, WCHAR **chars, PVOID *buf)
{
    HS204 *h;
    if (!chars || !buf) return E204_POINTER;
    if (!n) { *chars = (WCHAR *)g_empty; *buf = NULL; return S_OK; }
    if ((h = hs_new(n)) == NULL) return n > 0x3FFFFFF0UL ? (HRESULT)0x80080011L /* MEM_E_INVALID_SIZE */ : E204_NOMEM;
    *chars = h->buf; *buf = h->buf;
    return S_OK;
}
REXAPI HRESULT WINAPI rex_WindowsDeleteStringBuffer(PVOID buf) { return buf ? rex_WindowsDeleteString(HOF(buf)) : S_OK; }
REXAPI HRESULT WINAPI rex_WindowsPromoteStringBuffer(PVOID buf, PVOID *out)
{
    HS204 *h;
    if (!out) return E204_POINTER;
    if (!buf) { *out = NULL; return S_OK; }
    h = HOF(buf);
    if (h->buf[h->h.len] || (h->h.flags & REF204) || h->ref != 1) return E204_INVALID;
    *out = h;
    return S_OK;
}
/* a debugger looks at a string of another process through the callback */
typedef HRESULT (CALLBACK *RD204)(PVOID ctx, UINT_PTR at, UINT n, BYTE *buf);
REXAPI HRESULT WINAPI rex_WindowsInspectString(UINT_PTR str, USHORT machine, RD204 rd, PVOID ctx, UINT *n, UINT_PTR *at)
{
    HH204 h; HRESULT r;
    if (!rd || !n || !at) return E204_INVALID;
    *n = 0; *at = 0;
    if (machine != (sizeof(void *) == 8 ? 0x8664 : 0x14C)) return E204_INVALID;
    if (!str) return S_OK;
    r = rd(ctx, str, sizeof h, (BYTE *)&h);
    if (FAILED(r)) return r;
    *n = h.len; *at = (UINT_PTR)h.s;
    return S_OK;
}
/* As an argument of a call to another apartment: inside the process (context 3,
 * MSHCTX_INPROC) the string itself with one more reference, else its bytes; at
 * a multiple of eight, a mark in front.  (The layouts Wine's conformance test
 * combase:string expects of Windows.) */
#define ALIGN204(p) (((p) + 7) & ~(ULONG_PTR)7)
#define MARK204 (sizeof(void *) == 8 ? 0x50746457UL : 0x48746457UL)                  /* WDT_INPROC64_CALL, WDT_INPROC_CALL */
typedef struct { ULONG mark; PVOID str; } HWI204; typedef struct { ULONG mark, cb; WCHAR s[1]; } HWL204;
REXAPI ULONG WINAPI rex_HSTRING_UserSize(ULONG *f, ULONG at, PVOID *str)
{
    at = (ULONG)ALIGN204((ULONG_PTR)at);
    return at + ((*f & 0xFFFF) == 3 ? sizeof(HWI204) : 8 + rex_WindowsGetStringLen(*str) * sizeof(WCHAR));
}
REXAPI BYTE *WINAPI rex_HSTRING_UserMarshal(ULONG *f, BYTE *p, PVOID *str)
{
    UINT n; LPCWSTR s;
    p = (BYTE *)ALIGN204((ULONG_PTR)p);
    if ((*f & 0xFFFF) == 3) {
        HWI204 *w = (HWI204 *)p;
        w->mark = MARK204; w->str = NULL; rex_WindowsDuplicateString(*str, &w->str);
        return p + sizeof *w;
    }
    s = rex_WindowsGetStringRawBuffer(*str, &n);
    ((HWL204 *)p)->mark = MARK204; ((HWL204 *)p)->cb = n * sizeof(WCHAR); memcpy(((HWL204 *)p)->s, s, n * sizeof(WCHAR));
    return p + 8 + n * sizeof(WCHAR);
}
REXAPI BYTE *WINAPI rex_HSTRING_UserUnmarshal(ULONG *f, BYTE *p, PVOID *str)
{
    p = (BYTE *)ALIGN204((ULONG_PTR)p);
    rex_WindowsDeleteString(*str); *str = NULL;
    if ((*f & 0xFFFF) == 3) { *str = ((HWI204 *)p)->str; return p + sizeof(HWI204); }
    if (((HWL204 *)p)->cb) rex_WindowsCreateString(((HWL204 *)p)->s, ((HWL204 *)p)->cb / sizeof(WCHAR), str);
    return p + 8 + ((HWL204 *)p)->cb;
}
REXAPI void WINAPI rex_HSTRING_UserFree(ULONG *f, PVOID *str) { (void)f; rex_WindowsDeleteString(*str); *str = NULL; }

/* ---- interfaces, by hand ------------------------------------------------------------ */
typedef struct { const void *const *v; } IF204;
#define CALL_QI(o, iid, out)  ((HRESULT (WINAPI *)(PVOID, const GUID *, PVOID *))((*(void ***)(o))[0]))((o), (iid), (out))
#define CALL_ADD(o)           ((ULONG (WINAPI *)(PVOID))((*(void ***)(o))[1]))(o)
#define CALL_REL(o)           ((ULONG (WINAPI *)(PVOID))((*(void ***)(o))[2]))(o)
static const GUID I_UNKNOWN = { 0x00000000, 0x0000, 0x0000, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID I_ERRORINFO = { 0x1CF2B120, 0x547D, 0x101B, { 0x8E, 0x65, 0x08, 0x00, 0x2B, 0x2B, 0xD1, 0x19 } };
static const GUID I_CREATEERRORINFO = { 0x22F03340, 0x547D, 0x101B, { 0x8E, 0x65, 0x08, 0x00, 0x2B, 0x2B, 0xD1, 0x19 } };
static const GUID I_RESTRICTED = { 0x82BA7092, 0x4C88, 0x427D, { 0xA7, 0xBC, 0x16, 0xDD, 0x93, 0xFE, 0xB6, 0x7E } };
static const GUID I_LANGEXC = { 0x04A2DBF3, 0xDF83, 0x116C, { 0x09, 0x46, 0x08, 0x12, 0xAB, 0xF6, 0xE0, 0x7D } };
static const GUID I_AGILEREF = { 0xC03F6A43, 0x65A4, 0x9818, { 0x98, 0x7E, 0xE0, 0xB8, 0x10, 0xD2, 0xA6, 0xF2 } };
static const GUID I_AGILEOBJ = { 0x94EA2B94, 0xE9CC, 0x49E0, { 0xC0, 0xFF, 0xEE, 0x64, 0xCA, 0x8F, 0x5B, 0x90 } };
static const GUID I_FACTORY = { 0x00000035, 0x0000, 0x0000, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static int same204(const GUID *a, const GUID *b) { return !memcmp(a, b, sizeof *a); }

/* ---- the error object of a thread ------------------------------------------------------ */
/* One object with the three faces: IErrorInfo (what COM's GetErrorInfo gives),
 * ICreateErrorInfo and IRestrictedErrorInfo.  The thread's current one is kept
 * by OLEAUT32's SetErrorInfo where the system has it, else here. */
typedef struct {
    IF204 ei, ce, re, le; LONG ref; HRESULT hr; BS204 desc, source, help, rdesc; GUID iid; DWORD helpctx; PVOID lang;
} EI204;
#define EOF204(p, f) ((EI204 *)((BYTE *)(p) - (size_t)&((EI204 *)0)->f))
static DWORD g_eslot = 0xFFFFFFFFUL; static CRITICAL_SECTION g_ecs; static LONG g_eini;

static HRESULT ei_qi(EI204 *e, const GUID *r, PVOID *out)
{
    if (!out) return E204_POINTER;
    if (same204(r, &I_UNKNOWN) || same204(r, &I_ERRORINFO)) *out = &e->ei;
    else if (same204(r, &I_CREATEERRORINFO)) *out = &e->ce;
    else if (same204(r, &I_RESTRICTED)) *out = &e->re;
    else if (same204(r, &I_LANGEXC) && e->lang) *out = &e->le;
    else if (same204(r, &I_AGILEOBJ)) *out = &e->ei;
    else { *out = NULL; return E204_NOIF; }
    rexl_add(&e->ref, 1);
    return S_OK;
}
static ULONG ei_rel(EI204 *e)
{
    LONG n = rexl_add(&e->ref, -1);
    if (n) return (ULONG)n;
    rex_SysFreeString(e->desc); rex_SysFreeString(e->source); rex_SysFreeString(e->help); rex_SysFreeString(e->rdesc);
    if (e->lang) CALL_REL(e->lang);
    HeapFree(GetProcessHeap(), 0, e);
    return 0;
}
static BS204 dup204(BS204 s) { return s ? rex_SysAllocStringLen(s, (UINT)lstrlenW(s)) : NULL; }
static HRESULT put204(BS204 *d, LPCWSTR s) { rex_SysFreeString(*d); *d = s ? rex_SysAllocStringLen(s, (UINT)lstrlenW(s)) : NULL; return s && !*d ? E204_NOMEM : S_OK; }
static HRESULT WINAPI ei0_qi(PVOID t, const GUID *r, PVOID *o) { return ei_qi(EOF204(t, ei), r, o); }
static ULONG WINAPI ei0_add(PVOID t) { return (ULONG)rexl_add(&EOF204(t, ei)->ref, 1); }
static ULONG WINAPI ei0_rel(PVOID t) { return ei_rel(EOF204(t, ei)); }
static HRESULT WINAPI ei0_guid(PVOID t, GUID *g) { if (!g) return E204_INVALID; *g = EOF204(t, ei)->iid; return S_OK; }
static HRESULT WINAPI ei0_source(PVOID t, BS204 *s) { if (!s) return E204_INVALID; *s = dup204(EOF204(t, ei)->source); return S_OK; }
static HRESULT WINAPI ei0_desc(PVOID t, BS204 *s) { if (!s) return E204_INVALID; *s = dup204(EOF204(t, ei)->desc); return S_OK; }
static HRESULT WINAPI ei0_help(PVOID t, BS204 *s) { if (!s) return E204_INVALID; *s = dup204(EOF204(t, ei)->help); return S_OK; }
static HRESULT WINAPI ei0_ctx(PVOID t, DWORD *d) { if (!d) return E204_INVALID; *d = EOF204(t, ei)->helpctx; return S_OK; }
static HRESULT WINAPI ei1_qi(PVOID t, const GUID *r, PVOID *o) { return ei_qi(EOF204(t, ce), r, o); }
static ULONG WINAPI ei1_add(PVOID t) { return (ULONG)rexl_add(&EOF204(t, ce)->ref, 1); }
static ULONG WINAPI ei1_rel(PVOID t) { return ei_rel(EOF204(t, ce)); }
static HRESULT WINAPI ei1_guid(PVOID t, const GUID *g) { EOF204(t, ce)->iid = *g; return S_OK; }
static HRESULT WINAPI ei1_source(PVOID t, LPCWSTR s) { return put204(&EOF204(t, ce)->source, s); }
static HRESULT WINAPI ei1_desc(PVOID t, LPCWSTR s) { return put204(&EOF204(t, ce)->desc, s); }
static HRESULT WINAPI ei1_help(PVOID t, LPCWSTR s) { return put204(&EOF204(t, ce)->help, s); }
static HRESULT WINAPI ei1_ctx(PVOID t, DWORD d) { EOF204(t, ce)->helpctx = d; return S_OK; }
static HRESULT WINAPI ei2_qi(PVOID t, const GUID *r, PVOID *o) { return ei_qi(EOF204(t, re), r, o); }
static ULONG WINAPI ei2_add(PVOID t) { return (ULONG)rexl_add(&EOF204(t, re)->ref, 1); }
static ULONG WINAPI ei2_rel(PVOID t) { return ei_rel(EOF204(t, re)); }
static HRESULT WINAPI ei2_details(PVOID t, BS204 *desc, HRESULT *hr, BS204 *rdesc, BS204 *sid)
{
    EI204 *e = EOF204(t, re);
    if (!desc || !hr || !rdesc || !sid) return E204_INVALID;
    *desc = dup204(e->desc); *hr = e->hr; *rdesc = dup204(e->rdesc); *sid = NULL;
    return S_OK;
}
static HRESULT WINAPI ei2_ref(PVOID t, BS204 *s) { (void)t; if (!s) return E204_INVALID; *s = NULL; return S_OK; }
static HRESULT WINAPI ei3_qi(PVOID t, const GUID *r, PVOID *o) { return ei_qi(EOF204(t, le), r, o); }
static ULONG WINAPI ei3_add(PVOID t) { return (ULONG)rexl_add(&EOF204(t, le)->ref, 1); }
static ULONG WINAPI ei3_rel(PVOID t) { return ei_rel(EOF204(t, le)); }
static HRESULT WINAPI ei3_get(PVOID t, PVOID *o) { EI204 *e = EOF204(t, le); if (!o) return E204_INVALID; *o = e->lang; if (e->lang) CALL_ADD(e->lang); return S_OK; }
static const void *const V_EI[] = { (void *)ei0_qi, (void *)ei0_add, (void *)ei0_rel, (void *)ei0_guid, (void *)ei0_source, (void *)ei0_desc, (void *)ei0_help, (void *)ei0_ctx };
static const void *const V_CE[] = { (void *)ei1_qi, (void *)ei1_add, (void *)ei1_rel, (void *)ei1_guid, (void *)ei1_source, (void *)ei1_desc, (void *)ei1_help, (void *)ei1_ctx };
static const void *const V_RE[] = { (void *)ei2_qi, (void *)ei2_add, (void *)ei2_rel, (void *)ei2_details, (void *)ei2_ref };
static const void *const V_LE[] = { (void *)ei3_qi, (void *)ei3_add, (void *)ei3_rel, (void *)ei3_get };

static EI204 *ei_new(HRESULT hr, LPCWSTR msg, UINT n, PVOID lang)
{
    EI204 *e = (EI204 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *e); LPWSTR t = NULL; DWORD k;
    if (!e) return NULL;
    e->ei.v = V_EI; e->ce.v = V_CE; e->re.v = V_RE; e->le.v = V_LE; e->ref = 1; e->hr = hr;
    if (hr) {
        k = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, (hr & 0xFFFF0000L) == (HRESULT)0x80070000L ? (DWORD)hr & 0xFFFF : (DWORD)hr, 0, (LPWSTR)&t, 0, NULL);
        while (k && (t[k - 1] == '\r' || t[k - 1] == '\n' || t[k - 1] == ' ')) k--;
        e->desc = k ? rex_SysAllocStringLen(t, k) : NULL;
        if (t) LocalFree(t);
    }
    if (msg && n) e->rdesc = rex_SysAllocStringLen(msg, n);
    else e->rdesc = dup204(e->desc);
    if (lang) { e->lang = lang; CALL_ADD(lang); }
    return e;
}
static DWORD slot204(void)
{
    if (g_eslot == 0xFFFFFFFFUL) {
        rexl_cs_once(&g_eini, &g_ecs);
        EnterCriticalSection(&g_ecs); if (g_eslot == 0xFFFFFFFFUL) g_eslot = TlsAlloc(); LeaveCriticalSection(&g_ecs);
    }
    return g_eslot;
}
REXAPI HRESULT WINAPI rex_SetErrorInfo(ULONG res, PVOID ei)
{
    typedef HRESULT (WINAPI *P)(ULONG, PVOID); P f = (P)sys204("OLEAUT32.DLL", "SetErrorInfo"); PVOID old; DWORD s;
    if (f) return f(res, ei);
    if (res) return E204_INVALID;
    s = slot204(); old = TlsGetValue(s);
    if (ei) CALL_ADD(ei);
    TlsSetValue(s, ei);
    if (old) CALL_REL(old);
    return S_OK;
}
REXAPI HRESULT WINAPI rex_GetErrorInfo(ULONG res, PVOID *ei)     /* gives it away: the thread has none afterwards */
{
    typedef HRESULT (WINAPI *P)(ULONG, PVOID *); P f = (P)sys204("OLEAUT32.DLL", "GetErrorInfo"); DWORD s;
    if (f) return f(res, ei);
    if (!ei || res) return E204_INVALID;
    s = slot204(); *ei = TlsGetValue(s);
    if (!*ei) return S_FALSE;
    TlsSetValue(s, NULL);
    return S_OK;
}
REXAPI HRESULT WINAPI rex_CreateErrorInfo(PVOID *out)
{
    typedef HRESULT (WINAPI *P)(PVOID *); P f = (P)sys204("OLEAUT32.DLL", "CreateErrorInfo"); EI204 *e;
    if (f) return f(out);
    if (!out) return E204_INVALID;
    e = ei_new(0, NULL, 0, NULL); *out = e ? (PVOID)&e->ce : NULL;
    return e ? S_OK : E204_NOMEM;
}

static UINT g_eflags = 4;                                /* RO_ERROR_REPORTING_USESETERRORINFO */
static BOOL originate204(HRESULT hr, LPCWSTR msg, UINT n, PVOID lang)
{
    EI204 *e;
    if (!FAILED(hr)) return FALSE;
    if (g_eflags & 1) return FALSE;                      /* RO_ERROR_REPORTING_SUPPRESSEXCEPTIONS and nothing set */
    e = ei_new(hr, msg, n, lang);
    if (!e) return FALSE;
    rex_SetErrorInfo(0, &e->ei);
    ei_rel(e);
    return TRUE;
}
REXAPI BOOL WINAPI rex_RoOriginateLanguageException(HRESULT hr, PVOID str, PVOID lang)
{ UINT n; LPCWSTR s = rex_WindowsGetStringRawBuffer(str, &n); return originate204(hr, s, n, lang); }
REXAPI BOOL WINAPI rex_RoOriginateError(HRESULT hr, PVOID str) { return rex_RoOriginateLanguageException(hr, str, NULL); }
REXAPI BOOL WINAPI rex_RoOriginateErrorW(HRESULT hr, UINT max, LPCWSTR s)
{
    UINT n = 0;
    if (s) while ((!max || n < max) && n < 512 && s[n]) n++;
    return originate204(hr, s, n, NULL);
}
REXAPI BOOL WINAPI rex_RoTransformError(HRESULT old, HRESULT hr, PVOID str)
{ if (old == hr || (!FAILED(old) && !FAILED(hr))) return FALSE; return rex_RoOriginateError(FAILED(hr) ? hr : old, str); }
REXAPI BOOL WINAPI rex_RoTransformErrorW(HRESULT old, HRESULT hr, UINT max, LPCWSTR s)
{ if (old == hr || (!FAILED(old) && !FAILED(hr))) return FALSE; return rex_RoOriginateErrorW(FAILED(hr) ? hr : old, max, s); }
REXAPI HRESULT WINAPI rex_SetRestrictedErrorInfo(PVOID re)
{
    PVOID ei = NULL; HRESULT r;
    if (!re) return rex_SetErrorInfo(0, NULL);
    r = CALL_QI(re, &I_ERRORINFO, &ei);
    if (FAILED(r)) return r;
    r = rex_SetErrorInfo(0, ei);
    CALL_REL(ei);
    return r;
}
REXAPI HRESULT WINAPI rex_GetRestrictedErrorInfo(PVOID *out)
{
    PVOID ei = NULL; HRESULT r;
    if (!out) return E204_INVALID;
    *out = NULL;
    r = rex_GetErrorInfo(0, &ei);
    if (r != S_OK || !ei) return S_FALSE;
    if (FAILED(CALL_QI(ei, &I_RESTRICTED, out))) { rex_SetErrorInfo(0, ei); CALL_REL(ei); *out = NULL; return S_FALSE; }        /* COM's plain one stays */
    CALL_REL(ei);
    return S_OK;
}
REXAPI HRESULT WINAPI rex_RoGetMatchingRestrictedErrorInfo(HRESULT hr, PVOID *out)
{
    HRESULT r = rex_GetRestrictedErrorInfo(out), h = 0; BS204 a = NULL, b = NULL, c = NULL; EI204 *e;
    if (FAILED(r)) return r;
    if (r == S_OK) {
        ((HRESULT (WINAPI *)(PVOID, BS204 *, HRESULT *, BS204 *, BS204 *))((*(void ***)*out)[3]))(*out, &a, &h, &b, &c);
        rex_SysFreeString(a); rex_SysFreeString(b); rex_SysFreeString(c);
        if (h == hr) return S_OK;
        CALL_REL(*out);
    }
    e = ei_new(hr, NULL, 0, NULL);
    *out = e ? (PVOID)&e->re : NULL;
    return e ? S_OK : E204_NOMEM;
}
REXAPI HRESULT WINAPI rex_RoCaptureErrorContext(HRESULT hr) { (void)hr; return S_OK; }        /* (the call stack goes into the report of a failure: none is kept) */
REXAPI void WINAPI rex_RoFailFastWithErrorContext(HRESULT hr)
{
    EXCEPTION_RECORD r;
    memset(&r, 0, sizeof r); r.ExceptionCode = 0xC000027BUL;     /* STATUS_STOWED_EXCEPTION */
    r.NumberParameters = 1; r.ExceptionInformation[0] = (ULONG_PTR)hr;
    rexsh_trace("RoFailFastWithErrorContext", "", (DWORD)hr, 0);
    rex_RaiseFailFastException(&r, NULL, 1);
}
REXAPI void WINAPI rex_RoFailFastWithErrorContextInternal2(HRESULT hr, ULONG n, PVOID info) { (void)n; (void)info; rex_RoFailFastWithErrorContext(hr); }
REXAPI void WINAPI rex_RoClearError(void) { rex_SetErrorInfo(0, NULL); }
REXAPI HRESULT WINAPI rex_RoReportUnhandledError(PVOID re) { rexsh_trace("RoReportUnhandledError", "", 0, 0); return re ? S_OK : E204_INVALID; }
REXAPI HRESULT WINAPI rex_RoReportFailedDelegate(PVOID deleg, PVOID re) { rexsh_trace("RoReportFailedDelegate", "", 0, 0); return deleg && re ? S_OK : E204_INVALID; }
REXAPI HRESULT WINAPI rex_RoGetErrorReportingFlags(UINT *f) { if (!f) return E204_POINTER; *f = g_eflags; return S_OK; }
REXAPI HRESULT WINAPI rex_RoSetErrorReportingFlags(UINT f) { if (f & ~7U) return E204_INVALID; g_eflags = f; return S_OK; }
REXAPI BOOL WINAPI rex_IsErrorPropagationEnabled(void) { return (g_eflags & 4) != 0; }

/* ---- apartments --------------------------------------------------------------------------- */
/* one way for all: shimapi11.c finds the program's OLE32 and keeps what later
 * systems keep of a thread's apartment (Chrome's thread pool is initialised
 * with RoInitialize and looks for it in the thread block) */
static HRESULT coinit204(DWORD m) { return rex_CoInitializeEx(NULL, m); }
static void couninit204(void) { rex_CoUninitialize(); }
static int g_mta204;                                     /* there was a multithreaded apartment: threads without one of their own belong to it */
REXAPI HRESULT WINAPI rex_RoInitialize(int type)
{
    HRESULT hr;
    if (type != 0 && type != 1) return E204_INVALID;
    hr = coinit204(type == 1 ? 0 : 2 | 4);               /* multithreaded; else a single-threaded one without the old DDE */
    if (type == 1 && SUCCEEDED(hr)) g_mta204 = 1;
    return hr;
}
REXAPI void WINAPI rex_RoUninitialize(void) { couninit204(); }
/* keeping the multithreaded apartment: a thread of its own sits in it, the
 * way it was done before Windows 8 */
typedef struct { HANDLE stop, ready; HRESULT hr; } MTA204;
static DWORD WINAPI mta204(LPVOID p)
{
    MTA204 *m = (MTA204 *)p; HANDLE stop = m->stop; HRESULT hr = coinit204(0);
    m->hr = hr; SetEvent(m->ready);
    if (FAILED(hr)) return 0;                            /* (its maker clears up) */
    WaitForSingleObject(stop, INFINITE);
    couninit204();
    CloseHandle(stop);
    return 0;
}
REXAPI HRESULT WINAPI rex_CoIncrementMTAUsage(PVOID *cookie)
{
    MTA204 m; HANDLE t; DWORD id;
    if (!cookie) return E204_INVALID;
    *cookie = NULL;
    m.stop = CreateEventA(NULL, TRUE, FALSE, NULL); m.ready = CreateEventA(NULL, TRUE, FALSE, NULL); m.hr = E204_NOMEM;
    t = m.stop && m.ready ? CreateThread(NULL, 0, mta204, &m, 0, &id) : NULL;
    if (t) { WaitForSingleObject(m.ready, INFINITE); CloseHandle(t); }
    if (m.ready) CloseHandle(m.ready);
    if (FAILED(m.hr)) { if (m.stop) CloseHandle(m.stop); return m.hr; }
    *cookie = (PVOID)m.stop; g_mta204 = 1;
    return S_OK;
}
REXAPI HRESULT WINAPI rex_CoDecrementMTAUsage(PVOID cookie) { if (!cookie) return E204_INVALID; return SetEvent((HANDLE)cookie) ? S_OK : E204_INVALID; }

int rexsh_apt_get(void);                                 /* shimapi11.c: 1 = single-threaded, 2 = multithreaded */
REXAPI HRESULT WINAPI rex_CoGetApartmentType(int *type, int *qual);         /* shimapi9.c */
static HRESULT apt204(ULONGLONG *id)                     /* the thread's number for a single-threaded apartment, 1 for the multithreaded one */
{
    int t = 0, q = 0; HRESULT hr = rex_CoGetApartmentType(&t, &q);
    if (FAILED(hr)) return hr;
    *id = t == 1 ? 1 : 0x100000000ULL | GetCurrentThreadId();
    return S_OK;
}
REXAPI HRESULT WINAPI rex_RoGetApartmentIdentifier(ULONGLONG *id) { if (!id) return E204_INVALID; return apt204(id); }
/* the callback at the end of an apartment: told when the program ends it with RoUninitialize ... which it does at its own end */
typedef struct AS204 { struct AS204 *next; PVOID cb; ULONGLONG id; } AS204;
static AS204 *g_ashut;
REXAPI HRESULT WINAPI rex_RoRegisterForApartmentShutdown(PVOID cb, ULONGLONG *id, PVOID *cookie)
{
    AS204 *a; HRESULT hr;
    if (!cb || !id || !cookie) return E204_INVALID;
    if (FAILED(hr = apt204(id))) return hr;
    a = (AS204 *)HeapAlloc(GetProcessHeap(), 0, sizeof *a);
    if (!a) return E204_NOMEM;
    CALL_ADD(cb); a->cb = cb; a->id = *id;
    rexl_cs_once(&g_eini, &g_ecs); EnterCriticalSection(&g_ecs); a->next = g_ashut; g_ashut = a; LeaveCriticalSection(&g_ecs);
    *cookie = a;
    return S_OK;
}
REXAPI HRESULT WINAPI rex_RoUnregisterForApartmentShutdown(PVOID cookie)
{
    AS204 **pp, *a = NULL;
    rexl_cs_once(&g_eini, &g_ecs); EnterCriticalSection(&g_ecs);
    for (pp = &g_ashut; *pp; pp = &(*pp)->next) if (*pp == (AS204 *)cookie) { a = *pp; *pp = a->next; break; }
    LeaveCriticalSection(&g_ecs);
    if (!a) return E204_INVALID;
    CALL_REL(a->cb); HeapFree(GetProcessHeap(), 0, a);
    return S_OK;
}

/* ---- classes -------------------------------------------------------------------------------------- */
typedef HRESULT (WINAPI *GF204)(PVOID name, PVOID *factory);
typedef struct RF204 { struct RF204 *next; PVOID name; GF204 get; PVOID cookie; } RF204;
static RF204 *g_rf; static LONG g_rfc;
static int samestr204(PVOID a, PVOID b) { INT r = 1; rex_WindowsCompareStringOrdinal(a, b, &r); return r == 0; }
REXAPI HRESULT WINAPI rex_RoRegisterActivationFactories(PVOID *names, GF204 *get, UINT n, PVOID *cookie)
{
    UINT i; PVOID c;
    if (!names || !get || !cookie) return E204_INVALID;
    c = (PVOID)(ULONG_PTR)rexl_add(&g_rfc, 1);
    rexl_cs_once(&g_eini, &g_ecs); EnterCriticalSection(&g_ecs);
    for (i = 0; i < n; i++) {
        RF204 *r = (RF204 *)HeapAlloc(GetProcessHeap(), 0, sizeof *r);
        if (!r) break;
        rex_WindowsDuplicateString(names[i], &r->name); r->get = get[i]; r->cookie = c; r->next = g_rf; g_rf = r;
    }
    LeaveCriticalSection(&g_ecs);
    *cookie = c;
    return S_OK;
}
REXAPI void WINAPI rex_RoRevokeActivationFactories(PVOID cookie)
{
    RF204 **pp, *r;
    rexl_cs_once(&g_eini, &g_ecs); EnterCriticalSection(&g_ecs);
    for (pp = &g_rf; (r = *pp) != NULL; ) if (r->cookie == cookie) { *pp = r->next; rex_WindowsDeleteString(r->name); HeapFree(GetProcessHeap(), 0, r); } else pp = &r->next;
    LeaveCriticalSection(&g_ecs);
}
REXAPI HRESULT WINAPI rex_RoGetServerActivatableClasses(PVOID server, PVOID **list, DWORD *n)
{ (void)server; if (!list || !n) return E204_INVALID; *list = NULL; *n = 0; return E204_NOCLASS; }

/* the DLL of a class: one of the program's package (shimapi420.c), else HKLM\Software\Microsoft\WindowsRuntime\ActivatableClassId\<class>, DllPath */
static HRESULT dll204(LPCWSTR name, WCHAR *out)
{
    static const char root[] = "Software\\Microsoft\\WindowsRuntime\\ActivatableClassId\\"; char key[400]; HKEY k; DWORD ty = 0, cb = (MAX_PATH - 1) * sizeof(WCHAR); int L = sizeof root - 1; LONG r; WCHAR t[MAX_PATH];
    if (rexsh_pkg_class(name, out)) return S_OK;
    lstrcpyA(key, root);
    if (!WideCharToMultiByte(CP_ACP, 0, name, -1, key + L, (int)sizeof key - L, NULL, NULL)) return E204_NOCLASS;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, key, 0, KEY_READ, &k) != ERROR_SUCCESS) return E204_NOCLASS;
    memset(t, 0, sizeof t);
    r = RegQueryValueExW(k, L"DllPath", NULL, &ty, (BYTE *)t, &cb);
    RegCloseKey(k);
    if (r != ERROR_SUCCESS || (ty != REG_SZ && ty != REG_EXPAND_SZ)) return (HRESULT)0x80040150L;       /* REGDB_E_READREGDB */
    if (ty == REG_EXPAND_SZ) ExpandEnvironmentStringsW(t, out, MAX_PATH); else lstrcpyW(out, t);
    return S_OK;
}
/* by way of REXCORE, which prepares the DLL and knows its long name on a disk with short ones; its folder first for what it needs */
static HMODULE load204(LPCWSTR dll)
{
    typedef HMODULE (WINAPI *P)(LPCWSTR, HANDLE, DWORD); HMODULE c = GetModuleHandleA("REXCORE.DLL"), m; P f = c ? (P)GetProcAddress(c, "LoadLibraryExW") : NULL; int i, path = 0; char a[MAX_PATH];
    for (i = 0; dll[i]; i++) if (dll[i] == '\\') path = 1;
    m = f ? f(dll, NULL, path ? 8 : 0) : LoadLibraryW(dll);   /* LOAD_WITH_ALTERED_SEARCH_PATH */
    if (!m) { DWORD e = GetLastError(); a[0] = 0; WideCharToMultiByte(CP_ACP, 0, dll, -1, a, sizeof a, NULL, NULL); a[sizeof a - 1] = 0; rexsh_trace("the DLL of a class is not loaded", a, e, 0); SetLastError(e); }
    return m;
}
REXAPI HRESULT WINAPI rex_RoGetActivationFactory(PVOID name, const GUID *iid, PVOID *out)
{
    RF204 *r; GF204 get = NULL; PVOID f = NULL; HRESULT hr; WCHAR dll[MAX_PATH]; HMODULE m = NULL; char a[120];
    if (!iid || !out) return E204_INVALID;
    *out = NULL;
    if (rex_WindowsIsStringEmpty(name)) return E204_NOCLASS;
    {   ULONGLONG id;
        if (!g_mta204 && FAILED(apt204(&id))) return (HRESULT)0x800401F0L;           /* CO_E_NOTINITIALIZED */
    }
    rexl_cs_once(&g_eini, &g_ecs); EnterCriticalSection(&g_ecs);
    for (r = g_rf; r; r = r->next) if (samestr204(r->name, name)) { get = r->get; break; }
    LeaveCriticalSection(&g_ecs);
    if (!get) {
        hr = dll204(rex_WindowsGetStringRawBuffer(name, NULL), dll);
        if (FAILED(hr) && SUCCEEDED(rexsh_wrt_factory(name, &f))) { hr = CALL_QI(f, iid, out); CALL_REL(f); return hr; }       /* one of the system's: REXWRT.DLL */
        if (FAILED(hr)) {
            a[0] = 0; WideCharToMultiByte(CP_ACP, 0, rex_WindowsGetStringRawBuffer(name, NULL), -1, a, sizeof a, NULL, NULL); a[sizeof a - 1] = 0;
            rexsh_trace("no such Windows Runtime class here", a, (DWORD)hr, 0);
            return hr;
        }
        m = load204(dll);
        if (!m) return (HRESULT)(GetLastError() | 0x80070000UL);
        get = (GF204)GetProcAddress(m, "DllGetActivationFactory");
        if (!get) { FreeLibrary(m); return (HRESULT)0x80004005L; }
    }
    hr = get(name, &f);
    if (SUCCEEDED(hr)) { hr = CALL_QI(f, iid, out); CALL_REL(f); }
    if (FAILED(hr) && m) FreeLibrary(m);                 /* (else its objects need it) */
    return hr;
}
REXAPI HRESULT WINAPI rex_RoActivateInstance(PVOID name, PVOID *out)
{
    PVOID f = NULL; HRESULT hr;
    if (!out) return E204_INVALID;
    *out = NULL;
    hr = rex_RoGetActivationFactory(name, &I_FACTORY, &f);
    if (FAILED(hr)) return hr;
    hr = ((HRESULT (WINAPI *)(PVOID, PVOID *))((*(void ***)f)[6]))(f, out);     /* IActivationFactory::ActivateInstance, behind IInspectable's three */
    CALL_REL(f);
    return hr;
}

/* ---- a reference for other apartments ------------------------------------------------------------------ */
typedef struct { const void *const *v; LONG ref; PVOID obj, stm; int agile; ULONGLONG home; GUID iid; CRITICAL_SECTION cs; } AR204;
static HRESULT WINAPI ar_qi(PVOID t, const GUID *r, PVOID *o)
{
    if (!o) return E204_POINTER;
    if (same204(r, &I_UNKNOWN) || same204(r, &I_AGILEREF) || same204(r, &I_AGILEOBJ)) { rexl_add(&((AR204 *)t)->ref, 1); *o = t; return S_OK; }
    *o = NULL; return E204_NOIF;
}
static ULONG WINAPI ar_add(PVOID t) { return (ULONG)rexl_add(&((AR204 *)t)->ref, 1); }
static HRESULT rewind204(PVOID stm)
{ LARGE_INTEGER z; z.QuadPart = 0; return ((HRESULT (WINAPI *)(PVOID, LARGE_INTEGER, DWORD, PVOID))((*(void ***)stm)[5]))(stm, z, 0, NULL); }
static ULONG WINAPI ar_rel(PVOID t)
{
    AR204 *a = (AR204 *)t; LONG n = rexl_add(&a->ref, -1);
    if (n) return (ULONG)n;
    if (a->stm) {
        typedef HRESULT (WINAPI *P)(PVOID); P f = (P)sys204("OLE32.DLL", "CoReleaseMarshalData");
        if (SUCCEEDED(rewind204(a->stm)) && f) f(a->stm);
        CALL_REL(a->stm);
    }
    if (a->obj) CALL_REL(a->obj);
    DeleteCriticalSection(&a->cs);
    HeapFree(GetProcessHeap(), 0, a);
    return 0;
}
static HRESULT WINAPI ar_resolve(PVOID t, const GUID *r, PVOID *o)
{
    AR204 *a = (AR204 *)t; ULONGLONG here = 0; typedef HRESULT (WINAPI *P)(PVOID, const GUID *, PVOID *); P f; HRESULT hr;
    if (!o) return E204_POINTER;
    *o = NULL;
    if (a->agile || (SUCCEEDED(apt204(&here)) && here == a->home)) return CALL_QI(a->obj, r, o);
    f = (P)sys204("OLE32.DLL", "CoUnmarshalInterface");
    if (!a->stm || !f) return (HRESULT)0x8001010EL;      /* RPC_E_WRONG_THREAD */
    EnterCriticalSection(&a->cs);
    hr = rewind204(a->stm); if (SUCCEEDED(hr)) hr = f(a->stm, r, o);
    LeaveCriticalSection(&a->cs);
    return hr;
}
static const void *const V_AR[] = { (void *)ar_qi, (void *)ar_add, (void *)ar_rel, (void *)ar_resolve };
REXAPI HRESULT WINAPI rex_RoGetAgileReference(int opt, const GUID *iid, PVOID obj, PVOID *out)
{
    AR204 *a; PVOID x = NULL; HRESULT hr; ULONGLONG home = 0;
    static const GUID nomarshal = { 0xECC8691B, 0xC1DB, 0x4DC0, { 0x85, 0x5E, 0x65, 0xF6, 0xC5, 0x51, 0xAF, 0x49 } };
    if ((opt != 0 && opt != 1) || !iid || !obj || !out) return E204_INVALID;
    *out = NULL;
    if (FAILED(apt204(&home))) return (HRESULT)0x800401F0L;                    /* CO_E_NOTINITIALIZED */
    if (FAILED(CALL_QI(obj, &nomarshal, &x)) == 0) { CALL_REL(x); return (HRESULT)0x80004021L; }       /* CO_E_NOT_SUPPORTED */
    if (FAILED(hr = CALL_QI(obj, iid, &x))) return hr;
    a = (AR204 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *a);
    if (!a) { CALL_REL(x); return E204_NOMEM; }
    a->v = V_AR; a->ref = 1; a->obj = x; a->home = home; a->iid = *iid; InitializeCriticalSection(&a->cs);
    if (SUCCEEDED(CALL_QI(obj, &I_AGILEOBJ, &x))) { CALL_REL(x); a->agile = 1; }
    else {                                               /* for the others: marshalled once, for as often as it is asked for */
        typedef HRESULT (WINAPI *PC)(HGLOBAL, BOOL, PVOID *); typedef HRESULT (WINAPI *PM)(PVOID, const GUID *, PVOID, DWORD, PVOID, DWORD);
        PC mk = (PC)sys204("OLE32.DLL", "CreateStreamOnHGlobal"); PM ma = (PM)sys204("OLE32.DLL", "CoMarshalInterface");
        if (mk && ma && SUCCEEDED(mk(NULL, TRUE, &a->stm)) && FAILED(ma(a->stm, iid, a->obj, 3, NULL, 1))) { CALL_REL(a->stm); a->stm = NULL; }     /* in process, "table strong" */
    }
    *out = a;
    return S_OK;
}
