/*
 * RetroExtender - REX64: OLEAUT32.DLL for x64 programs on 32-bit Windows:
 * strings and variants (their layout differs from the 32-bit one, so this
 * is 64-bit code).
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
#include "rex.h"
#include <ole2.h>
#undef CopyMemory
static void mv(void *d, const void *s, u64 n) { __asm__ __volatile__("rep; movsb" : "+D"(d), "+S"(s), "+c"(n) : : "memory"); }
EXP BSTR WINAPI SysAllocStringByteLen(LPCSTR s, UINT n) { u32 *p = HeapAlloc(GetProcessHeap(), 0, (u64)n + 16 + 2); if (!p) return 0; p[3] = n; if (s) mv(p + 4, s, n); ((u8*)(p + 4))[n] = ((u8*)(p + 4))[n + 1] = 0; return (BSTR)(p + 4); }
EXP BSTR WINAPI SysAllocStringLen(const OLECHAR *s, UINT n) { return n >= 0x7ffffff0 ? 0 : SysAllocStringByteLen((LPCSTR)s, n * 2); }
EXP BSTR WINAPI SysAllocString(const OLECHAR *s) { u32 n = 0; if (!s) return 0; while (s[n]) n++; return SysAllocStringLen(s, n); }
EXP void WINAPI SysFreeString(BSTR s) { if (s) HeapFree(GetProcessHeap(), 0, (u8*)s - 16); }
EXP UINT WINAPI SysStringByteLen(BSTR s) { return s ? ((u32*)s)[-1] : 0; }
EXP UINT WINAPI SysStringLen(BSTR s) { return s ? ((u32*)s)[-1] / 2 : 0; }
EXP INT WINAPI SysReAllocString(LPBSTR p, LPCOLESTR s) { BSTR o = *p; *p = SysAllocString(s); SysFreeString(o); return 1; }
EXP INT WINAPI SysReAllocStringLen(BSTR *p, const OLECHAR *s, unsigned int n) { BSTR o = *p, b = SysAllocStringLen(s, n); if (!b) return 0; *p = b; SysFreeString(o); return 1; }
EXP void WINAPI VariantInit(VARIANTARG *v) { v->vt = 0; v->wReserved1 = v->wReserved2 = v->wReserved3 = 0; }
EXP HRESULT WINAPI VariantClear(VARIANTARG *v)
{
    if (!(v->vt & VT_BYREF)) {
        if (v->vt & VT_ARRAY) { HRESULT r = v->parray ? SafeArrayDestroy(v->parray) : 0; if (r < 0) return r; }
        else if (v->vt == VT_BSTR) SysFreeString(v->bstrVal);
        else if ((v->vt == VT_DISPATCH || v->vt == VT_UNKNOWN) && v->punkVal) v->punkVal->lpVtbl->Release(v->punkVal);
    }
    v->vt = 0; return 0;
}
EXP HRESULT WINAPI VariantCopy(VARIANTARG *d, VARIANTARG *s)
{
    VARIANT t; HRESULT r; if (d == s) return 0;
    r = VariantClear(d); if (r < 0) return r; t = *s;
    if ((t.vt & (VT_ARRAY | VT_BYREF)) == VT_ARRAY) { r = SafeArrayCopy(s->parray, &t.parray); if (r < 0) return r; }
    else if (t.vt == VT_BSTR) { if (t.bstrVal) { t.bstrVal = SysAllocStringByteLen((LPCSTR)s->bstrVal, SysStringByteLen(s->bstrVal)); if (!t.bstrVal) return E_OUTOFMEMORY; } }
    else if ((t.vt == VT_DISPATCH || t.vt == VT_UNKNOWN) && t.punkVal) t.punkVal->lpVtbl->AddRef(t.punkVal);
    *d = t; return 0;
}

/* ==== arrays: 16 bytes before the descriptor belong to it, the last 4 of them are the type of the elements ==== */
static void clr(void *d, u64 n) { __asm__ __volatile__("rep; stosb" : "+D"(d), "+c"(n) : "a"(0) : "memory"); }
static u32 vsize(VARTYPE t) { switch (t) { case VT_I1: case VT_UI1: return 1; case VT_I2: case VT_UI2: case VT_BOOL: return 2; case VT_I4: case VT_UI4: case VT_R4: case VT_ERROR: case VT_INT: case VT_UINT: return 4; case VT_I8: case VT_UI8: case VT_R8: case VT_CY: case VT_DATE: case VT_BSTR: case VT_DISPATCH: case VT_UNKNOWN: return 8; case VT_VARIANT: return 24; case VT_DECIMAL: return 16; } return 0; }
#define VTOF(a) (((u32*)(a))[-1])
static u64 cells(SAFEARRAY *a) { u64 n = 1; u32 i; for (i = 0; i < a->cDims; i++) { n *= a->rgsabound[i].cElements; if (n >> 31) return ~0ull; } return n; }
EXP HRESULT WINAPI SafeArrayAllocDescriptor(UINT n, SAFEARRAY **o) { u64 z = 16 + sizeof(SAFEARRAY) + 8 * (u64)n; u8 *p; if (!o) return E_POINTER; *o = 0; if (!n || n > 65535) return E_INVALIDARG; if (!(p = HeapAlloc(GetProcessHeap(), 8, z))) return E_OUTOFMEMORY; *o = (SAFEARRAY*)(p + 16); (*o)->cDims = (USHORT)n; return 0; }
EXP HRESULT WINAPI SafeArrayAllocDescriptorEx(VARTYPE t, UINT n, SAFEARRAY **o) { HRESULT r = SafeArrayAllocDescriptor(n, o); if (r < 0) return r; (*o)->cbElements = vsize(t); VTOF(*o) = t; (*o)->fFeatures = FADF_HAVEVARTYPE | (t == VT_BSTR ? FADF_BSTR : t == VT_VARIANT ? FADF_VARIANT : t == VT_DISPATCH ? FADF_DISPATCH : t == VT_UNKNOWN ? FADF_UNKNOWN : 0); return 0; }
EXP HRESULT WINAPI SafeArrayAllocData(SAFEARRAY *a) { u64 n; if (!a) return E_INVALIDARG; n = cells(a); if (n == ~0ull || n * a->cbElements >> 31) return E_OUTOFMEMORY; a->pvData = HeapAlloc(GetProcessHeap(), 8, n * a->cbElements); return a->pvData ? 0 : E_OUTOFMEMORY; }
EXP SAFEARRAY *WINAPI SafeArrayCreate(VARTYPE t, UINT n, SAFEARRAYBOUND *b) { SAFEARRAY *a; u32 i; if (!vsize(t) || !b || SafeArrayAllocDescriptorEx(t, n, &a) < 0) return 0; for (i = 0; i < n; i++) a->rgsabound[i] = b[n - 1 - i]; if (SafeArrayAllocData(a) < 0) { SafeArrayDestroyDescriptor(a); return 0; } return a; }
EXP SAFEARRAY *WINAPI SafeArrayCreateEx(VARTYPE t, UINT n, SAFEARRAYBOUND *b, PVOID x) { (void)x; return SafeArrayCreate(t, n, b); }
EXP SAFEARRAY *WINAPI SafeArrayCreateVector(VARTYPE t, LONG lo, ULONG n) { SAFEARRAYBOUND b; b.cElements = n; b.lLbound = lo; return SafeArrayCreate(t, 1, &b); }
EXP HRESULT WINAPI SafeArrayDestroyDescriptor(SAFEARRAY *a) { if (a) { if (a->cLocks) return DISP_E_ARRAYISLOCKED; HeapFree(GetProcessHeap(), 0, (u8*)a - 16); } return 0; }
static HRESULT el_free(SAFEARRAY *a, u8 *p, u64 n)
{
    for (; n; n--, p += a->cbElements) if (a->fFeatures & FADF_BSTR) { SysFreeString(*(BSTR*)p); *(BSTR*)p = 0; } else if (a->fFeatures & FADF_VARIANT) VariantClear((VARIANT*)p); else if (a->fFeatures & (FADF_DISPATCH | FADF_UNKNOWN)) { IUnknown *u = *(IUnknown**)p; *(void**)p = 0; if (u) u->lpVtbl->Release(u); } else break; return 0;
}
static HRESULT el_copy(SAFEARRAY *a, u8 *d, const u8 *s, u64 n)  /* into empty places */
{
    HRESULT r; if (!(a->fFeatures & (FADF_BSTR | FADF_VARIANT | FADF_DISPATCH | FADF_UNKNOWN))) { mv(d, s, n * a->cbElements); return 0; }
    for (; n; n--, d += a->cbElements, s += a->cbElements) if (a->fFeatures & FADF_BSTR) { BSTR b = *(BSTR*)s; *(BSTR*)d = b ? SysAllocStringByteLen((LPCSTR)b, SysStringByteLen(b)) : 0; if (b && !*(BSTR*)d) return E_OUTOFMEMORY; } else if (a->fFeatures & FADF_VARIANT) { VariantInit((VARIANT*)d); r = VariantCopy((VARIANT*)d, (VARIANT*)s); if (r < 0) return r; } else { IUnknown *u = *(IUnknown**)s; if (u) u->lpVtbl->AddRef(u); *(void**)d = u; } return 0;
}
EXP HRESULT WINAPI SafeArrayDestroyData(SAFEARRAY *a) { if (!a) return E_INVALIDARG; if (a->cLocks) return DISP_E_ARRAYISLOCKED; if (a->pvData) { el_free(a, a->pvData, cells(a)); if (a->fFeatures & FADF_STATIC) clr(a->pvData, cells(a) * a->cbElements); else { HeapFree(GetProcessHeap(), 0, a->pvData); a->pvData = 0; } } return 0; }
EXP HRESULT WINAPI SafeArrayDestroy(SAFEARRAY *a) { HRESULT r; if (!a) return 0; r = SafeArrayDestroyData(a); return r < 0 ? r : SafeArrayDestroyDescriptor(a); }
EXP HRESULT WINAPI SafeArrayLock(SAFEARRAY *a) { if (!a) return E_INVALIDARG; InterlockedIncrement((LONG*)&a->cLocks); return 0; }
EXP HRESULT WINAPI SafeArrayUnlock(SAFEARRAY *a) { if (!a) return E_INVALIDARG; if (InterlockedDecrement((LONG*)&a->cLocks) < 0) { InterlockedIncrement((LONG*)&a->cLocks); return E_UNEXPECTED; } return 0; }
EXP HRESULT WINAPI SafeArrayAccessData(SAFEARRAY *a, void **p) { if (!a || !p) return E_INVALIDARG; SafeArrayLock(a); *p = a->pvData; return 0; }
EXP HRESULT WINAPI SafeArrayUnaccessData(SAFEARRAY *a) { return SafeArrayUnlock(a); }
EXP UINT WINAPI SafeArrayGetDim(SAFEARRAY *a) { return a ? a->cDims : 0; }
EXP UINT WINAPI SafeArrayGetElemsize(SAFEARRAY *a) { return a ? a->cbElements : 0; }
EXP HRESULT WINAPI SafeArrayGetLBound(SAFEARRAY *a, UINT d, LONG *o) { if (!a || !o) return E_INVALIDARG; if (!d || d > a->cDims) return DISP_E_BADINDEX; *o = a->rgsabound[a->cDims - d].lLbound; return 0; }
EXP HRESULT WINAPI SafeArrayGetUBound(SAFEARRAY *a, UINT d, LONG *o) { SAFEARRAYBOUND *b; if (!a || !o) return E_INVALIDARG; if (!d || d > a->cDims) return DISP_E_BADINDEX; b = &a->rgsabound[a->cDims - d]; *o = b->lLbound + (LONG)b->cElements - 1; return 0; }
EXP HRESULT WINAPI SafeArrayGetVartype(SAFEARRAY *a, VARTYPE *t) { if (!a || !t) return E_INVALIDARG; if (a->fFeatures & FADF_HAVEVARTYPE) *t = (VARTYPE)VTOF(a); else if (a->fFeatures & FADF_BSTR) *t = VT_BSTR; else if (a->fFeatures & FADF_VARIANT) *t = VT_VARIANT; else if (a->fFeatures & FADF_DISPATCH) *t = VT_DISPATCH; else if (a->fFeatures & FADF_UNKNOWN) *t = VT_UNKNOWN; else return E_INVALIDARG; return 0; }
EXP HRESULT WINAPI SafeArrayPtrOfIndex(SAFEARRAY *a, LONG *ix, void **o) { u64 at = 0, m = 1; u32 i; if (!a || !ix || !o) return E_INVALIDARG; for (i = 0; i < a->cDims; i++) { SAFEARRAYBOUND *b = &a->rgsabound[a->cDims - 1 - i]; u32 k = (u32)(ix[i] - b->lLbound); if (ix[i] < b->lLbound || k >= b->cElements) return DISP_E_BADINDEX; at += k * m; m *= b->cElements; } *o = (u8*)a->pvData + at * a->cbElements; return 0; }
EXP HRESULT WINAPI SafeArrayGetElement(SAFEARRAY *a, LONG *ix, void *o) { void *p; HRESULT r = SafeArrayPtrOfIndex(a, ix, &p); if (r < 0) return r; if (!o) return E_INVALIDARG; return el_copy(a, o, p, 1); }
EXP HRESULT WINAPI SafeArrayPutElement(SAFEARRAY *a, LONG *ix, void *v) { void *p; HRESULT r = SafeArrayPtrOfIndex(a, ix, &p); if (r < 0) return r; el_free(a, p, 1); if (a->fFeatures & (FADF_BSTR | FADF_DISPATCH | FADF_UNKNOWN)) return el_copy(a, p, (u8*)&v, 1); if (!v) return E_INVALIDARG; return el_copy(a, p, v, 1); }       /* (these three are handed over themselves, not by address) */
EXP HRESULT WINAPI SafeArrayCopy(SAFEARRAY *a, SAFEARRAY **o) { HRESULT r; if (!o) return E_INVALIDARG; *o = 0; if (!a) return 0; r = SafeArrayAllocDescriptor(a->cDims, o); if (r < 0) return r; mv((u8*)*o - 16, (u8*)a - 16, 16 + sizeof *a + 8 * (u64)a->cDims); (*o)->cLocks = 0; (*o)->pvData = 0; (*o)->fFeatures &= ~(FADF_AUTO | FADF_STATIC | FADF_EMBEDDED | FADF_FIXEDSIZE); r = SafeArrayAllocData(*o); if (r >= 0 && a->pvData) r = el_copy(a, (*o)->pvData, a->pvData, cells(a)); if (r < 0) { SafeArrayDestroy(*o); *o = 0; } return r; }

/* ==== times: days since 30 December 1899; before it the part of the day still counts forward ==== */
static int to_days(int y, int m, int d) { int e, yo, dy; y -= m <= 2; e = (y >= 0 ? y : y - 399) / 400; yo = y - e * 400; dy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1; return e * 146097 + yo * 365 + yo / 4 - yo / 100 + dy - 693899; }
EXP INT WINAPI SystemTimeToVariantTime(LPSYSTEMTIME t, double *o) { double f; int d; if (!t || !o || t->wMonth < 1 || t->wMonth > 12 || t->wDay < 1 || t->wDay > 31 || t->wHour > 23 || t->wMinute > 59 || t->wSecond > 59 || t->wYear > 9999) return 0; d = to_days(t->wYear < 30 ? 2000 + t->wYear : t->wYear < 100 ? 1900 + t->wYear : t->wYear, t->wMonth, t->wDay); f = (t->wHour * 3600 + t->wMinute * 60 + t->wSecond) / 86400.0; *o = d < 0 ? d - f : d + f; return 1; }
EXP INT WINAPI VariantTimeToSystemTime(double v, LPSYSTEMTIME t)
{
    int d, z, e, o, y, dy, m; long long s; double f; if (!t || v <= -657435.0 || v >= 2958466.0) return 0; d = (int)v; f = v - d; if (f < 0) f = -f; s = (long long)(f * 86400.0 + 0.5); if (s >= 86400) { s = 0; d++; }
    z = d + 693899; e = (z >= 0 ? z : z - 146096) / 146097; o = z - e * 146097; y = (o - o / 1460 + o / 36524 - o / 146096) / 365; dy = o - (365 * y + y / 4 - y / 100); m = (5 * dy + 2) / 153;
    t->wDay = (WORD)(dy - (153 * m + 2) / 5 + 1); m = m < 10 ? m + 3 : m - 9; t->wMonth = (WORD)m; t->wYear = (WORD)(y + e * 400 + (m <= 2)); t->wDayOfWeek = (WORD)(((d % 7) + 13) % 7); t->wHour = (WORD)(s / 3600); t->wMinute = (WORD)(s / 60 % 60); t->wSecond = (WORD)(s % 60); t->wMilliseconds = 0; return 1;
}

/* ==== from one kind of variant to another: numbers, dates and strings by the 32-bit OLEAUT32 (r64k32.c) ==== */
u64 WINAPI RexVarChange(void *d, void *s, u64 how, void *str);   /* d, s: type and 8 (decimal: 16) bytes; str: { u32 bytes in, u32 bytes out, pointer in, room for 1000 characters } */
EXP HRESULT WINAPI VariantChangeTypeEx(VARIANTARG *d, VARIANTARG *s0, LCID lc, USHORT fl, VARTYPE t)
{
    VARIANT v, r; HRESULT e; struct { u32 in, out; const void *p; u8 room[2004]; } st; VARIANTARG *s = (VARIANTARG*)s0; VARIANT a; if (!d || !s) return E_INVALIDARG;
    if ((s->vt & VT_BYREF) && !(s->vt & VT_ARRAY)) { VARTYPE b = s->vt & 0xfff; u32 n = vsize(b); if (!n) return DISP_E_TYPEMISMATCH; if (b == VT_VARIANT) return VariantChangeTypeEx(d, s->pvarVal, lc, fl, t); a.vt = b; a.wReserved1 = a.wReserved2 = a.wReserved3 = 0; if (b == VT_DECIMAL) { mv(&a, s->byref, 16); a.vt = b; } else { a.llVal = 0; mv(&a.llVal, s->byref, n); } s = &a; }
    if (s->vt == t) { VariantInit(&v); e = VariantCopy(&v, s); if (e >= 0) { e = VariantClear(d); *d = v; } return e; }
    if ((s->vt | t) & (VT_ARRAY | VT_BYREF)) return DISP_E_TYPEMISMATCH;
    if ((s->vt == VT_UNKNOWN || s->vt == VT_DISPATCH) || t == VT_UNKNOWN || t == VT_DISPATCH) { static const GUID di = { 0x20400, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }, un = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }; void *q = 0; if ((s->vt != VT_UNKNOWN && s->vt != VT_DISPATCH) || (t != VT_UNKNOWN && t != VT_DISPATCH)) return DISP_E_TYPEMISMATCH; if (s->punkVal && s->punkVal->lpVtbl->QueryInterface(s->punkVal, t == VT_DISPATCH ? &di : &un, &q) < 0) return DISP_E_TYPEMISMATCH; VariantClear(d); d->vt = t; d->punkVal = q; return 0; }
    v = *s; st.in = s->vt == VT_BSTR ? SysStringByteLen(s->bstrVal) : 0; st.p = s->vt == VT_BSTR ? s->bstrVal : 0; st.out = 0; e = (HRESULT)RexVarChange(&r, &v, (u64)lc << 32 | (u32)fl << 16 | t, &st); if (e < 0) return e;
    if (t == VT_BSTR) { r.bstrVal = SysAllocStringByteLen((LPCSTR)st.room, st.out); if (!r.bstrVal) return E_OUTOFMEMORY; } r.vt = t; VariantClear(d); *d = r; return 0;
}
EXP HRESULT WINAPI VariantChangeType(VARIANTARG *d, VARIANTARG *s, USHORT fl, VARTYPE t) { return VariantChangeTypeEx(d, s, 0x400, fl, t); }

/* ==== a call by description: every argument is 8 bytes, the first four also in the XMM registers ==== */
u64 oa_call(void *f, u64 *a, u64 n, double *x) __asm__("oa_call");
__asm__(".text\n.globl oa_call\n.def oa_call; .scl 2; .type 32; .endef\n.seh_proc oa_call\noa_call:\n pushq %rbp\n .seh_pushreg %rbp\n pushq %rsi\n .seh_pushreg %rsi\n pushq %rdi\n .seh_pushreg %rdi\n pushq %rbx\n .seh_pushreg %rbx\n movq %rsp,%rbp\n .seh_setframe %rbp,0\n .seh_endprologue\n"
    " movq %rcx,%rax\n movq %r9,%rbx\n movq %rdx,%rsi\n movq %r8,%rcx\n leaq 5(%r8),%rdx\n andq $-2,%rdx\n shlq $3,%rdx\n subq %rdx,%rsp\n subq $8,%rsp\n andq $-16,%rsp\n movq %rsp,%rdi\n rep; movsq\n"
    " movq (%rsp),%rcx\n movq 8(%rsp),%rdx\n movq 16(%rsp),%r8\n movq 24(%rsp),%r9\n movq %rcx,%xmm0\n movq %rdx,%xmm1\n movq %r8,%xmm2\n movq %r9,%xmm3\n call *%rax\n movsd %xmm0,(%rbx)\n leaq (%rbp),%rsp\n popq %rbx\n popq %rdi\n popq %rsi\n popq %rbp\n ret\n.seh_endproc\n");
EXP HRESULT WINAPI DispCallFunc(void *o, ULONG_PTR at, CALLCONV cc, VARTYPE rt, UINT n, VARTYPE *t, VARIANTARG **v, VARIANT *r)
{
    u64 a[34], x; u32 i, k = 0; double f; VARIANT cp[32]; void *fn = o ? *(void**)(*(u8**)o + at) : (void*)at; (void)cc; if (n > 32 || !r) return E_INVALIDARG; if (rt == VT_VARIANT || rt == VT_DECIMAL) return E_NOTIMPL;
    if (o) a[k++] = (u64)o; for (i = 0; i < n; i++) if (t[i] == VT_VARIANT || t[i] == VT_DECIMAL) { cp[i] = *v[i]; a[k++] = (u64)&cp[i]; } else a[k++] = v[i]->ullVal; while (k < 4) a[k++] = 0;
    x = oa_call(fn, a, k, &f); VariantInit(r); if (rt == VT_EMPTY) { r->vt = VT_EMPTY; return 0; } r->vt = rt == VT_HRESULT ? VT_ERROR : rt; if (rt == VT_R4 || rt == VT_R8 || rt == VT_DATE) mv(&r->dblVal, &f, 8); else r->ullVal = x; return 0;
}
/* type libraries and the standard font are servers: not offered */
EXP HRESULT WINAPI LoadRegTypeLib(REFGUID g, WORD a, WORD b, LCID l, ITypeLib **o) { (void)g; (void)a; (void)b; (void)l; if (o) *o = 0; return TYPE_E_LIBNOTREGISTERED; }
EXP HRESULT WINAPI LoadTypeLib(const OLECHAR *f, ITypeLib **o) { (void)f; if (o) *o = 0; return TYPE_E_CANTLOADLIBRARY; }
EXP HRESULT WINAPI OleCreateFontIndirect(void *d, REFIID i, void **o) { (void)d; (void)i; if (o) *o = 0; return E_NOTIMPL; }
EXP void WINAPI SetOaNoCache(void) { }
EXP HRESULT WINAPI CreateStdDispatch(IUnknown *u, void *p, ITypeInfo *i, IUnknown **o) { if (o) *o = 0; return E_NOTIMPL; }
EXP HRESULT WINAPI DispGetIDsOfNames(ITypeInfo *i, OLECHAR **n, UINT c, DISPID *d) { return i ? i->lpVtbl->GetIDsOfNames(i, n, c, d) : E_INVALIDARG; }
EXP HRESULT WINAPI OleCreatePropertyFrame(HWND w, UINT x, UINT y, LPCOLESTR c, ULONG n, IUnknown **u, ULONG k, CLSID *q, LCID l, DWORD r, void *v) { return E_NOTIMPL; }
/* the error object of a thread */
static DWORD etls = ~0u;
EXP HRESULT WINAPI SetErrorInfo(ULONG r, IErrorInfo *e) { IErrorInfo *o; if (etls == ~0u) return E_UNEXPECTED; o = TlsGetValue(etls); if (e) e->lpVtbl->AddRef(e); TlsSetValue(etls, e); if (o) o->lpVtbl->Release(o); return S_OK; }
EXP HRESULT WINAPI GetErrorInfo(ULONG r, IErrorInfo **e) { if (!e || r) return E_INVALIDARG; *e = etls == ~0u ? 0 : TlsGetValue(etls); if (!*e) return S_FALSE; TlsSetValue(etls, 0); return S_OK; }
EXP HRESULT WINAPI VariantCopyInd(VARIANT *d, VARIANTARG *s)   /* the value itself, not the pointer to it */
{
    VARIANT t; HRESULT r; u32 n; int k; if (!(s->vt & VT_BYREF)) return VariantCopy(d, s); if (!s->byref) return E_INVALIDARG;
    if ((s->vt & VT_TYPEMASK) == VT_VARIANT && !(s->vt & VT_ARRAY)) { VARIANT *v = s->pvarVal; if ((v->vt & VT_TYPEMASK) == VT_VARIANT && (v->vt & VT_BYREF)) return E_INVALIDARG; if (v->vt & VT_BYREF) return VariantCopyInd(d, v); return VariantCopy(d, v); }
    VariantInit(&t); t.vt = s->vt & ~VT_BYREF; if (t.vt & VT_ARRAY) n = 8; else n = vsize(t.vt); if (!n || (n > 8 && t.vt != VT_DECIMAL)) return DISP_E_BADVARTYPE;
    if (t.vt == VT_DECIMAL) { t.decVal = *s->pdecVal; t.vt = VT_DECIMAL; } else for (k = 0; k < (int)n; k++) ((u8*)&t.llVal)[k] = ((u8*)s->byref)[k];
    if (d == (VARIANT*)s) { VARIANT o; VariantInit(&o); r = VariantCopy(&o, &t); if (r >= 0) *d = o; return r; } return VariantCopy(d, &t);      /* (copies what it refers to) */
}
EXP HRESULT WINAPI DispGetParam(DISPPARAMS *p, UINT at, VARTYPE t, VARIANT *o, UINT *bad)
{
    UINT i, pos; HRESULT r; if (!p || !o) return E_INVALIDARG;
    if (at < p->cArgs - p->cNamedArgs) pos = p->cArgs - at - 1; else { for (i = 0; i < p->cNamedArgs && p->rgdispidNamedArgs[i] != (DISPID)at; i++) ; if (i == p->cNamedArgs) return DISP_E_PARAMNOTFOUND; pos = i; }
    if (bad) *bad = pos; if (!p->rgvarg) return E_INVALIDARG; VariantInit(o); r = VariantChangeType(o, &p->rgvarg[pos], 0, t); if (r >= 0 && bad) *bad = 0; return r;
}
EXP HRESULT WINAPI OleTranslateColor(DWORD c, HPALETTE p, COLORREF *o) { COLORREF r; if (c & 0x80000000u) { if ((c & 0x7fffffffu) > 30) return E_INVALIDARG; r = GetSysColor(c & 0xff); } else if (c >> 24 == 1) { if (p) { PALETTEENTRY e; if (!GetPaletteEntries(p, c & 0xffff, 1, &e)) return E_INVALIDARG; } r = c; } else if (!(c >> 24) || c >> 24 == 2) r = p && !(c >> 24) ? c | 0x2000000u : c; else return E_INVALIDARG; if (o) *o = r; return S_OK; }
EXP HRESULT WINAPI GetActiveObject(REFCLSID c, void *r, IUnknown **u) { if (!u) return E_POINTER; *u = 0; return MK_E_UNAVAILABLE; }      /* (no table of running objects) */
int WINAPI DllMain(void *h, unsigned why, void *r) { (void)h; (void)r; if (why == 1) etls = TlsAlloc(); return 1; }
