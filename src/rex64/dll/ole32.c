/*
 * RetroExtender - REX64: OLE32.DLL for x64 programs on 32-bit Windows: the
 * part without servers.  Classes of 32-bit Windows cannot be handed to
 * 64-bit code, so CoCreateInstance says "not registered" - and drag and
 * drop "not implemented" - instead of giving out something that crashes.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
#include "rex.h"
#include <ole2.h>
static DWORD tls = ~0u;
static u64 cnt(void) { return (u64)TlsGetValue(tls); }
EXP HRESULT WINAPI CoInitializeEx(LPVOID r, DWORD f) { u64 n = cnt(); (void)r; if (n && ((n >> 32) != (f & 2))) return RPC_E_CHANGED_MODE; TlsSetValue(tls, (void*)((u64)(f & 2) << 32 | ((u32)n + 1))); return n ? S_FALSE : S_OK; }
EXP HRESULT WINAPI CoInitialize(LPVOID r) { return CoInitializeEx(r, 2); }
EXP void WINAPI CoUninitialize(void) { u64 n = cnt(); if ((u32)n) TlsSetValue(tls, (u32)n == 1 ? 0 : (void*)(n - 1)); }
EXP HRESULT WINAPI OleInitialize(LPVOID r) { return CoInitializeEx(r, 2); }
EXP void WINAPI OleUninitialize(void) { CoUninitialize(); }
EXP LPVOID WINAPI CoTaskMemAlloc(SIZE_T n) { return HeapAlloc(GetProcessHeap(), 0, n); }
EXP void WINAPI CoTaskMemFree(LPVOID p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
EXP LPVOID WINAPI CoTaskMemRealloc(LPVOID p, SIZE_T n) { if (!p) return CoTaskMemAlloc(n); if (!n) { CoTaskMemFree(p); return 0; } return HeapReAlloc(GetProcessHeap(), 0, p, n); }
EXP HRESULT WINAPI CoCreateInstance(REFCLSID c, LPUNKNOWN o, DWORD x, REFIID i, LPVOID *p) { (void)o; (void)x; (void)i; RexTrace("CoCreateInstance: class not offered to x64 programs", *(u32*)c); if (!p) return E_POINTER; *p = 0; return REGDB_E_CLASSNOTREG; }
EXP HRESULT WINAPI CoGetClassObject(REFCLSID c, DWORD x, LPVOID r, REFIID i, LPVOID *p) { (void)x; (void)r; (void)i; RexTrace("CoGetClassObject: class not offered to x64 programs", *(u32*)c); if (!p) return E_POINTER; *p = 0; return REGDB_E_CLASSNOTREG; }
EXP HRESULT WINAPI RegisterDragDrop(HWND h, LPDROPTARGET t) { (void)h; (void)t; return E_NOTIMPL; }
EXP HRESULT WINAPI RevokeDragDrop(HWND h) { (void)h; return DRAGDROP_E_NOTREGISTERED; }
EXP HRESULT WINAPI DoDragDrop(LPDATAOBJECT d, LPDROPSOURCE s, DWORD e, LPDWORD r) { (void)d; (void)s; (void)e; if (r) *r = 0; return E_NOTIMPL; }
EXP void WINAPI ReleaseStgMedium(LPSTGMEDIUM m)
{
    switch (m->tymed) { case TYMED_HGLOBAL: if (!m->pUnkForRelease) GlobalFree(m->hGlobal); break; case TYMED_FILE: if (!m->pUnkForRelease) { DeleteFileW(m->lpszFileName); } CoTaskMemFree(m->lpszFileName); break; case TYMED_GDI: if (!m->pUnkForRelease) DeleteObject(m->hBitmap); break; case TYMED_ISTREAM: if (m->pstm) m->pstm->lpVtbl->Release(m->pstm); break; case TYMED_ISTORAGE: if (m->pstg) m->pstg->lpVtbl->Release(m->pstg); break; }
    m->tymed = 0; if (m->pUnkForRelease) { IUnknown *u = m->pUnkForRelease; m->pUnkForRelease = 0; u->lpVtbl->Release(u); }
}
static int hx(int c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; }
EXP HRESULT WINAPI CLSIDFromString(LPCOLESTR s, LPCLSID g)
{
    static const u8 at[36] = { 7, 6, 5, 4, 3, 2, 1, 0 }; u8 *b = (u8*)g; int i, k = 0; static const u8 o[16] = { 3, 2, 1, 0, 5, 4, 7, 6, 8, 9, 10, 11, 12, 13, 14, 15 }; (void)at;
    if (!s) { for (i = 0; i < 16; i++) b[i] = 0; return S_OK; } if (*s++ != '{') return CO_E_CLASSSTRING;
    for (i = 0; i < 36; ) { if (i == 8 || i == 13 || i == 18 || i == 23) { if (s[i++] != '-') return CO_E_CLASSSTRING; continue; } if (hx(s[i]) < 0 || hx(s[i + 1]) < 0) return CO_E_CLASSSTRING; b[o[k++]] = (u8)(hx(s[i]) << 4 | hx(s[i + 1])); i += 2; } return s[36] == '}' && !s[37] ? S_OK : CO_E_CLASSSTRING;
}
EXP HRESULT WINAPI IIDFromString(LPCOLESTR s, LPIID g) { return CLSIDFromString(s, g); }
EXP int WINAPI StringFromGUID2(REFGUID g, LPOLESTR s, int n) { static const u8 o[16] = { 3, 2, 1, 0, 5, 4, 7, 6, 8, 9, 10, 11, 12, 13, 14, 15 }; const u8 *b = (const u8*)g; int i, k = 0; if (n < 39) return 0; s[k++] = '{'; for (i = 0; i < 16; i++) { if (i == 4 || i == 6 || i == 8 || i == 10) s[k++] = '-'; s[k++] = "0123456789ABCDEF"[b[o[i]] >> 4]; s[k++] = "0123456789ABCDEF"[b[o[i]] & 15]; } s[k++] = '}'; s[k] = 0; return 39; }
EXP HRESULT WINAPI StringFromCLSID(REFCLSID g, LPOLESTR *s) { *s = CoTaskMemAlloc(80); if (!*s) return E_OUTOFMEMORY; StringFromGUID2(g, *s, 40); return S_OK; }
EXP HRESULT WINAPI StringFromIID(REFIID g, LPOLESTR *s) { return StringFromCLSID(g, s); }
EXP BOOL WINAPI IsEqualGUID_(REFGUID a, REFGUID b) { return ((u64*)a)[0] == ((u64*)b)[0] && ((u64*)a)[1] == ((u64*)b)[1]; }
EXP HRESULT WINAPI CoInitializeSecurity(PSECURITY_DESCRIPTOR s, LONG n, SOLE_AUTHENTICATION_SERVICE *a, void *r, DWORD l, DWORD i, void *q, DWORD c, void *t) { return E_NOTIMPL; }      /* (no servers: nothing that could be secured) */
EXP HRESULT WINAPI CoSetProxyBlanket(IUnknown *p, DWORD a, DWORD z, OLECHAR *n, DWORD l, DWORD i, void *q, DWORD c) { return E_NOTIMPL; }
EXP void WINAPI CoFreeUnusedLibraries(void) { }
EXP HRESULT WINAPI CoRevokeClassObject(DWORD c) { return CO_E_OBJNOTREG; }
EXP HRESULT WINAPI CoRegisterClassObject(REFCLSID c, IUnknown *u, DWORD x, DWORD f, DWORD *r) { if (r) *r = 0; return E_NOTIMPL; }
EXP HRESULT WINAPI OleFlushClipboard(void) { return S_OK; }                  /* (OleSetClipboard is refused: there is nothing of the program's to write) */
EXP HRESULT WINAPI OleIsCurrentClipboard(IDataObject *d) { return S_FALSE; }
EXP HRESULT WINAPI OleSetClipboard(IDataObject *d) { return d ? E_NOTIMPL : S_OK; }
EXP HRESULT WINAPI OleGetClipboard(IDataObject **d) { if (d) *d = 0; return E_NOTIMPL; }
static LPMESSAGEFILTER mf; EXP HRESULT WINAPI CoRegisterMessageFilter(LPMESSAGEFILTER f, LPMESSAGEFILTER *o) { if (o) *o = mf; mf = f; return S_OK; }
EXP HRESULT WINAPI CreateILockBytesOnHGlobal(HGLOBAL g, WINBOOL d, ILockBytes **o) { if (o) *o = 0; return E_NOTIMPL; }
EXP HRESULT WINAPI StgCreateDocfileOnILockBytes(ILockBytes *l, DWORD m, DWORD r, IStorage **o) { if (o) *o = 0; return E_NOTIMPL; }
EXP HRESULT WINAPI StgOpenStorageOnILockBytes(ILockBytes *l, IStorage *p, DWORD m, SNB e, DWORD r, IStorage **o) { if (o) *o = 0; return E_NOTIMPL; }
/* a random number of version 4; from the clock, the counters and this process */
EXP HRESULT WINAPI CoCreateGuid(GUID *g) { static volatile LONG n; FILETIME f; LARGE_INTEGER q; u64 a, b, *o = (u64*)g; int i; if (!g) return E_INVALIDARG; GetSystemTimeAsFileTime(&f); QueryPerformanceCounter(&q); a = ((u64)f.dwHighDateTime << 32 | f.dwLowDateTime) ^ (u64)GetCurrentThreadId() << 40; b = (u64)q.QuadPart ^ (u64)GetCurrentProcessId() << 32 ^ (u64)InterlockedIncrement(&n) << 17 ^ __builtin_ia32_rdtsc(); for (i = 0; i < 8; i++) { a = (a ^ b) * 0x9E3779B97F4A7C15ull; a ^= a >> 29; b = (b + a) * 0xBF58476D1CE4E5B9ull; b ^= b >> 32; } o[0] = a; o[1] = b; g->Data3 = (g->Data3 & 0xfff) | 0x4000; g->Data4[0] = (g->Data4[0] & 0x3f) | 0x80; return S_OK; }
EXP HRESULT WINAPI CLSIDFromProgID(LPCOLESTR s, LPCLSID g) { HKEY k; WCHAR w[200], v[60]; DWORD n = 0, z = sizeof v - 2, t; int i; static const WCHAR c[] = L"\\CLSID"; if (!s || !g) return E_INVALIDARG; while (s[n] && n < 180) { w[n] = s[n]; n++; } for (i = 0; i < 7; i++) w[n + i] = c[i]; if (RegOpenKeyExW(HKEY_CLASSES_ROOT, w, 0, KEY_READ, &k)) return CO_E_CLASSSTRING; v[0] = 0; i = RegQueryValueExW(k, 0, 0, &t, (void*)v, &z); RegCloseKey(k); return i ? CO_E_CLASSSTRING : CLSIDFromString(v, g); }
/* PROPVARIANT: what CoTaskMemAlloc gave is given back; SysFreeString by OLEAUT32, only when there is a BSTR */
static void bfree(BSTR b) { void (WINAPI *f)(BSTR); HMODULE m; if (b && (m = LoadLibraryA("OLEAUT32.DLL")) != 0 && (f = (void*)GetProcAddress(m, "SysFreeString")) != 0) f(b); }
EXP HRESULT WINAPI PropVariantClear(PROPVARIANT *v)
{
    u32 i; if (!v) return S_OK; if (v->vt & VT_BYREF) return STG_E_INVALIDPARAMETER; if (v->vt & VT_ARRAY) return STG_E_INVALIDPARAMETER;
    if (v->vt & VT_VECTOR) { switch (v->vt & VT_TYPEMASK) { case VT_BSTR: for (i = 0; i < v->cabstr.cElems; i++) bfree(v->cabstr.pElems[i]); break; case VT_LPSTR: case VT_LPWSTR: for (i = 0; i < v->calpwstr.cElems; i++) CoTaskMemFree(v->calpwstr.pElems[i]); break; case VT_VARIANT: for (i = 0; i < v->capropvar.cElems; i++) PropVariantClear(&v->capropvar.pElems[i]); break; } CoTaskMemFree(v->caub.pElems); }
    else switch (v->vt) { case VT_BSTR: bfree(v->bstrVal); break; case VT_LPSTR: case VT_LPWSTR: case VT_CLSID: CoTaskMemFree(v->pwszVal); break; case VT_BLOB: case VT_BLOB_OBJECT: CoTaskMemFree(v->blob.pBlobData); break; case VT_UNKNOWN: case VT_DISPATCH: case VT_STREAM: case VT_STORAGE: case VT_STREAMED_OBJECT: case VT_STORED_OBJECT: if (v->punkVal) v->punkVal->lpVtbl->Release(v->punkVal); break; }
    for (i = 0; i < sizeof *v; i++) ((u8*)v)[i] = 0; return S_OK;
}
EXP HRESULT WINAPI FreePropVariantArray(ULONG n, PROPVARIANT *v) { ULONG i; for (i = 0; i < n; i++) PropVariantClear(&v[i]); return S_OK; }
int WINAPI DllMain(void *h, unsigned why, void *r) { (void)h; (void)r; if (why == 1) tls = TlsAlloc(); return 1; }
