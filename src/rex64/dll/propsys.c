/*
 * RetroExtender - REX64: PROPSYS.DLL for x64 programs on 32-bit Windows: the store of properties
 * in memory and the small functions around it.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
#include "rex.h"
#include <ole2.h>
#include <propsys.h>
#define STRSAFE_E_INSUFFICIENT_BUFFER ((HRESULT)0x8007007A)
HRESULT WINAPI PropVariantClear(PROPVARIANT*);
static const GUID iunk = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }, istore = { 0x886d8eeb, 0x8cf2, 0x4446, { 0x8d, 0x02, 0xcd, 0xba, 0x1d, 0xbd, 0xcf, 0x99 } };
static int same(const void *a, const void *b) { return ((u64*)a)[0] == ((u64*)b)[0] && ((u64*)a)[1] == ((u64*)b)[1]; }
typedef struct { const IPropertyStoreVtbl *v; LONG refs; u32 n, cap; struct IT { PROPERTYKEY k; PROPVARIANT p; } *it; CRITICAL_SECTION cs; } ST;
/* the kinds that are copied here; others are refused */
static HRESULT copy(PROPVARIANT *d, const PROPVARIANT *s)
{
    u64 n = 0; const void *p = 0; void *q; *d = *s;
    switch (s->vt) {
    case VT_EMPTY: case VT_NULL: case VT_I1: case VT_UI1: case VT_I2: case VT_UI2: case VT_BOOL: case VT_I4: case VT_UI4: case VT_INT: case VT_UINT: case VT_R4: case VT_R8: case VT_I8: case VT_UI8: case VT_ERROR: case VT_FILETIME: case VT_DATE: case VT_CY: return S_OK;
    case VT_LPWSTR: p = s->pwszVal; if (p) { while (s->pwszVal[n]) n++; n = n * 2 + 2; } break;
    case VT_LPSTR: p = s->pszVal; if (p) { while (s->pszVal[n]) n++; n++; } break;
    case VT_CLSID: p = s->puuid; n = 16; break;
    case VT_UNKNOWN: if (s->punkVal) s->punkVal->lpVtbl->AddRef(s->punkVal); return S_OK;
    default: d->vt = VT_EMPTY; return E_NOTIMPL; }
    if (!p) return S_OK; q = CoTaskMemAlloc(n); if (!q) { d->vt = VT_EMPTY; return E_OUTOFMEMORY; } RtlMoveMemory(q, p, n); d->pwszVal = q; return S_OK;
}
static HRESULT WINAPI s_qi(IPropertyStore *t, REFIID i, void **o) { if (!o) return E_POINTER; if (same(i, &iunk) || same(i, &istore)) { *o = t; InterlockedIncrement(&((ST*)t)->refs); return S_OK; } *o = 0; return E_NOINTERFACE; }
static ULONG WINAPI s_add(IPropertyStore *t) { return InterlockedIncrement(&((ST*)t)->refs); }
static ULONG WINAPI s_rel(IPropertyStore *t) { ST *s = (ST*)t; u32 i, r = InterlockedDecrement(&s->refs); if (!r) { for (i = 0; i < s->n; i++) PropVariantClear(&s->it[i].p); if (s->it) HeapFree(GetProcessHeap(), 0, s->it); DeleteCriticalSection(&s->cs); HeapFree(GetProcessHeap(), 0, s); } return r; }
static HRESULT WINAPI s_cnt(IPropertyStore *t, DWORD *n) { if (!n) return E_POINTER; *n = ((ST*)t)->n; return S_OK; }
static HRESULT WINAPI s_at(IPropertyStore *t, DWORD i, PROPERTYKEY *k) { ST *s = (ST*)t; HRESULT r = E_INVALIDARG; if (!k) return E_POINTER; EnterCriticalSection(&s->cs); if (i < s->n) { *k = s->it[i].k; r = S_OK; } LeaveCriticalSection(&s->cs); return r; }
static struct IT *find(ST *s, const PROPERTYKEY *k) { u32 i; for (i = 0; i < s->n; i++) if (s->it[i].k.pid == k->pid && same(&s->it[i].k.fmtid, &k->fmtid)) return &s->it[i]; return 0; }
static HRESULT WINAPI s_get(IPropertyStore *t, REFPROPERTYKEY k, PROPVARIANT *p) { ST *s = (ST*)t; struct IT *i; HRESULT r = S_OK; if (!p || !k) return E_POINTER; RtlZeroMemory(p, sizeof *p); EnterCriticalSection(&s->cs); if ((i = find(s, k)) != 0) r = copy(p, &i->p); LeaveCriticalSection(&s->cs); return r; }
static HRESULT WINAPI s_set(IPropertyStore *t, REFPROPERTYKEY k, REFPROPVARIANT p)
{
    ST *s = (ST*)t; struct IT *i; PROPVARIANT v; HRESULT r; if (!p || !k) return E_POINTER; r = copy(&v, p); if (r) return r;
    EnterCriticalSection(&s->cs); i = find(s, k);
    if (!i && s->n == s->cap) { u32 c = s->cap ? s->cap * 2 : 8; struct IT *q = HeapAlloc(GetProcessHeap(), 0, c * sizeof *q); if (q) { RtlMoveMemory(q, s->it, s->n * sizeof *q); if (s->it) HeapFree(GetProcessHeap(), 0, s->it); s->it = q; s->cap = c; } else r = E_OUTOFMEMORY; }
    if (!r) { if (i) PropVariantClear(&i->p); else { i = &s->it[s->n++]; i->k = *k; } i->p = v; } else PropVariantClear(&v);
    LeaveCriticalSection(&s->cs); return r;
}
static HRESULT WINAPI s_com(IPropertyStore *t) { return S_OK; }
static const IPropertyStoreVtbl vt = { s_qi, s_add, s_rel, s_cnt, s_at, s_get, s_set, s_com };
EXP HRESULT WINAPI PSCreateMemoryPropertyStore(REFIID i, void **o)
{
    ST *s; HRESULT r; if (!o) return E_POINTER; *o = 0; s = HeapAlloc(GetProcessHeap(), 8, sizeof *s); if (!s) return E_OUTOFMEMORY; s->v = &vt; s->refs = 1; InitializeCriticalSectionAndSpinCount(&s->cs, 0); r = s_qi((IPropertyStore*)s, i, o); s_rel((IPropertyStore*)s); return r;
}
static u32 num(u64 v, int neg, WCHAR *w) { WCHAR t[24]; u32 n = 0, k = 0; do { t[n++] = '0' + (WCHAR)(v % 10); v /= 10; } while (v); if (neg) w[k++] = '-'; while (n) w[k++] = t[--n]; w[k] = 0; return k; }
static int whole(const PROPVARIANT *p, u64 *v)                  /* a whole number: 1; a negative one: -1 (v without the sign); none: 0 */
{
    long long x; switch (p->vt) {
    case VT_I1: x = p->cVal; break; case VT_UI1: x = p->bVal; break; case VT_I2: x = p->iVal; break; case VT_UI2: x = p->uiVal; break; case VT_BOOL: x = p->boolVal; break; case VT_I4: case VT_INT: x = p->lVal; break; case VT_UI4: case VT_UINT: x = p->ulVal; break;
    case VT_I8: x = p->hVal.QuadPart; break; case VT_UI8: *v = p->uhVal.QuadPart; return 1; default: return 0; }
    if (x < 0) { *v = 0 - (u64)x; return -1; } *v = x; return 1;
}
EXP HRESULT WINAPI PropVariantToString(REFPROPVARIANT p, PWSTR s, UINT n)
{
    WCHAR b[40]; const WCHAR *w = 0; u64 v; int k; UINT i; if (!s || !n || !p) return E_INVALIDARG; *s = 0;
    switch (p->vt) { case VT_EMPTY: case VT_NULL: return S_OK; case VT_LPWSTR: w = p->pwszVal; break; case VT_BSTR: w = p->bstrVal; break; case VT_BOOL: w = p->boolVal ? L"1" : L"0"; break;
    case VT_LPSTR: if (!p->pszVal) return S_OK; if (MultiByteToWideChar(CP_ACP, 0, p->pszVal, -1, s, n)) return S_OK; s[n - 1] = 0; return STRSAFE_E_INSUFFICIENT_BUFFER;
    case VT_CLSID: StringFromGUID2(p->puuid, b, 40); w = b; break;
    default: k = whole(p, &v); if (!k) return E_NOTIMPL; num(v, k < 0, b); w = b; }
    if (!w) return S_OK; for (i = 0; w[i] && i < n - 1; i++) s[i] = w[i]; s[i] = 0; return w[i] ? STRSAFE_E_INSUFFICIENT_BUFFER : S_OK;
}
/* there is no way to say "cannot be compared" here: kinds that are not known below are ordered by kind, equal ones by their 8 bytes */
EXP int WINAPI VariantCompare(REFVARIANT a, REFVARIANT b)
{
    const PROPVARIANT *p = (const PROPVARIANT*)a, *q = (const PROPVARIANT*)b; u64 x, y; int i = whole(p, &x), j = whole(q, &y);
    if (p->vt <= VT_NULL || q->vt <= VT_NULL) return p->vt == q->vt || (p->vt <= VT_NULL && q->vt <= VT_NULL) ? 0 : p->vt <= VT_NULL ? -1 : 1;
    if (i && j) { if (i != j) return i < j ? -1 : 1; return x == y ? 0 : (x < y) == (i > 0) ? -1 : 1; }
    if (p->vt == VT_BSTR && q->vt == VT_BSTR) { i = CompareStringW(LOCALE_USER_DEFAULT, 0, p->bstrVal ? p->bstrVal : L"", -1, q->bstrVal ? q->bstrVal : L"", -1); return i ? i - 2 : 0; }
    if ((p->vt == VT_R8 || p->vt == VT_DATE) && (q->vt == VT_R8 || q->vt == VT_DATE)) return p->dblVal < q->dblVal ? -1 : p->dblVal > q->dblVal;
    if (p->vt == VT_R4 && q->vt == VT_R4) return p->fltVal < q->fltVal ? -1 : p->fltVal > q->fltVal;
    if (p->vt != q->vt) return p->vt < q->vt ? -1 : 1; return p->uhVal.QuadPart == q->uhVal.QuadPart ? 0 : p->uhVal.QuadPart < q->uhVal.QuadPart ? -1 : 1;
}
int WINAPI DllMain(void *h, unsigned why, void *r) { return 1; }
