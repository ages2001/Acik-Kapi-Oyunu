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
        if (v->vt & VT_ARRAY) return DISP_E_BADVARTYPE;          /* arrays: not here yet */
        if (v->vt == VT_BSTR) SysFreeString(v->bstrVal);
        else if ((v->vt == VT_DISPATCH || v->vt == VT_UNKNOWN) && v->punkVal) v->punkVal->lpVtbl->Release(v->punkVal);
    }
    v->vt = 0; return 0;
}
EXP HRESULT WINAPI VariantCopy(VARIANTARG *d, VARIANTARG *s)
{
    VARIANT t; HRESULT r; if (d == s) return 0; if (s->vt & VT_ARRAY && !(s->vt & VT_BYREF)) return DISP_E_BADVARTYPE;
    r = VariantClear(d); if (r < 0) return r; t = *s;
    if (t.vt == VT_BSTR) { if (t.bstrVal) { t.bstrVal = SysAllocStringByteLen((LPCSTR)s->bstrVal, SysStringByteLen(s->bstrVal)); if (!t.bstrVal) return E_OUTOFMEMORY; } }
    else if ((t.vt == VT_DISPATCH || t.vt == VT_UNKNOWN) && t.punkVal) t.punkVal->lpVtbl->AddRef(t.punkVal);
    *d = t; return 0;
}
int WINAPI DllMain(void *h, unsigned why, void *r) { (void)h; (void)why; (void)r; return 1; }
