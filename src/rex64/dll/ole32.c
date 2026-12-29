/*
 * RetroExtender - REX64: OLE32.DLL for x64 programs on 32-bit Windows: the
 * part within one process.  Classes of 32-bit Windows cannot be handed to
 * 64-bit code: CoCreateInstance has the program's own, those of DLLs with
 * 64-bit code, and says "not registered" - and drag and drop "not
 * implemented" - instead of giving out something that crashes.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
#include "rex.h"
#include <ole2.h>
static DWORD tls = ~0u;
static u64 cnt(void) { return (u64)TlsGetValue(tls); }
/* The threads that asked for COM: 2 in the upper half = an apartment of its own, below how often.  Threads that never asked belong to the process's
 * common apartment as soon as it exists - by one thread that asked for it or by CoIncrementMTAUsage - and may use COM (Firefox's child processes check that) */
static volatile LONG mta; static volatile DWORD sta1;
static u64 apt(void) { u64 n = cnt(); return n ? n : mta > 0; }
EXP HRESULT WINAPI CoInitializeEx(LPVOID r, DWORD f)
{
    u64 n = cnt(); (void)r; if (n && ((n >> 32) != (f & 2))) return RPC_E_CHANGED_MODE;
    if (!n) { if (f & 2) InterlockedCompareExchange((volatile LONG*)&sta1, (LONG)GetCurrentThreadId(), 0); else InterlockedIncrement(&mta); }
    TlsSetValue(tls, (void*)((u64)(f & 2) << 32 | ((u32)n + 1))); return n ? S_FALSE : S_OK;
}
EXP HRESULT WINAPI CoInitialize(LPVOID r) { return CoInitializeEx(r, 2); }
static void leave(u64 n) { if (n >> 32) InterlockedCompareExchange((volatile LONG*)&sta1, 0, (LONG)GetCurrentThreadId()); else InterlockedDecrement(&mta); TlsSetValue(tls, 0); }
EXP void WINAPI CoUninitialize(void) { u64 n = cnt(); if ((u32)n == 1) leave(n); else if ((u32)n) TlsSetValue(tls, (void*)(n - 1)); }
EXP HRESULT WINAPI OleInitialize(LPVOID r) { return CoInitializeEx(r, 2); }
EXP void WINAPI OleUninitialize(void) { CoUninitialize(); }
EXP LPVOID WINAPI CoTaskMemAlloc(SIZE_T n) { return HeapAlloc(GetProcessHeap(), 0, n); }
EXP void WINAPI CoTaskMemFree(LPVOID p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
EXP LPVOID WINAPI CoTaskMemRealloc(LPVOID p, SIZE_T n) { if (!p) return CoTaskMemAlloc(n); if (!n) { CoTaskMemFree(p); return 0; } return HeapReAlloc(GetProcessHeap(), 0, p, n); }
EXP int WINAPI StringFromGUID2(REFGUID g, LPOLESTR s, int n);
/* ---- classes: objects in the program's own process, from a DLL of 64-bit code ----
 * The program's own (CoRegisterClassObject), those of SYSTEM64, those that are registered with an x64 DLL.  32-bit servers and
 * servers in other processes would need a proxy: "not registered" is the answer Windows gives for a class without one. */
static int same(REFGUID a, REFGUID b) { return ((u64*)a)[0] == ((u64*)b)[0] && ((u64*)a)[1] == ((u64*)b)[1]; }
typedef struct CLS { struct CLS *next; GUID c; IUnknown *u; DWORD id, flags; } CLS; static CLS *cls; static volatile LONG clsl; static DWORD clsn;
static void cl(void) { while (InterlockedCompareExchange(&clsl, 1, 0)) Sleep(0); } static void cu(void) { InterlockedExchange(&clsl, 0); }
#undef IsEqualGUID
EXP BOOL WINAPI IsEqualGUID(REFGUID a, REFGUID b) { return same(a, b); }
static HMODULE server(REFCLSID c)                               /* the DLL with this class */
{
    /* WINDOWSCODECS.DLL: the first part of the numbers of its classes (its own table decides) */
    static const u32 wic[] = { 0x0131be10, 0x0ce7a4a6, 0x114f5598, 0x1767b93a, 0x1a34f5c1, 0x1a3f11dc, 0x1ab78400, 0x27949969, 0x317d06e8, 0x32557d3b, 0x3692ca39, 0x3697790b, 0x381dda3c, 0x389ea17b, 0x41070793, 0x4b59afcc, 0x68e3f2fd, 0x699745c2, 0x69be8bb4, 0x6b462062, 0x7447a267, 0x877a0bb7, 0x8f914656, 0x9053699f, 0x9456a480, 0xa09cca86, 0xa61dde94, 0xb1ebfc28, 0xb54e85d9, 0xb92e345d, 0xc61bfcdf, 0xc9a14cda, 0xcacaf262, 0xcb8c13e4, 0xd9403860, 0xd94edf02, 0xdde33513, 0xe018945b, 0xee366069, 0xf90b5f36 };
    WCHAR k[100], v[300]; HKEY h; DWORD n = sizeof v - 2, t; u32 i, j = 0; const WCHAR *p; HMODULE m; static const WCHAR a[] = L"CLSID\\", b[] = L"\\InprocServer32";
    for (i = 0; i < sizeof wic / sizeof *wic; i++) if (*(u32*)c == wic[i]) return LoadLibraryA("WINDOWSCODECS.DLL");
    /* DirectSound, DirectSound 8, DirectDraw, DirectDraw 7, DirectInput, DirectInput 8 */
    { static const u32 dx[] = { 0x47d4d946, 0x3901cc3f, 0xd7b70ee0, 0x3c305196, 0x25e609e0, 0x25e609e4 }; for (i = 0; i < 6; i++) if (*(u32*)c == dx[i]) return LoadLibraryA("REXDX.DLL"); }
    for (p = a; *p; ) k[j++] = *p++; StringFromGUID2(c, k + j, 40); j += 38; for (p = b; *p; ) k[j++] = *p++; k[j] = 0;
    if (RegOpenKeyExW(HKEY_CLASSES_ROOT, k, 0, KEY_READ, &h)) return 0; i = RegQueryValueExW(h, 0, 0, &t, (BYTE*)v, &n); RegCloseKey(h); if (i || (t != REG_SZ && t != REG_EXPAND_SZ)) return 0; v[n / 2] = 0;
    if (t == REG_EXPAND_SZ) { WCHAR w[300]; if (!ExpandEnvironmentStringsW(v, w, 300)) return 0; m = LoadLibraryW(w); } else m = LoadLibraryW(v); return m;        /* (an x86 DLL is refused there) */
}
static HRESULT factory(REFCLSID c, DWORD x, REFIID i, void **p)
{
    CLS *e; HMODULE m; HRESULT r; HRESULT (WINAPI *f)(REFCLSID, REFIID, void**); IUnknown *u = 0; if (!p) return E_POINTER; *p = 0; if (!c || !i) return E_INVALIDARG;
    cl(); for (e = cls; e; e = e->next) if (same(&e->c, c)) { u = e->u; u->lpVtbl->AddRef(u); break; } cu(); if (u) { r = u->lpVtbl->QueryInterface(u, i, p); u->lpVtbl->Release(u); return r; }
    if (x & (CLSCTX_INPROC_SERVER | CLSCTX_INPROC_HANDLER) && (m = server(c)) != 0 && (f = (void*)GetProcAddress(m, "DllGetClassObject")) != 0) { r = f(c, i, p); if (r != CLASS_E_CLASSNOTAVAILABLE) return r; }
    RexTrace("COM: class not offered to x64 programs", *(u32*)c); return REGDB_E_CLASSNOTREG;
}
static const GUID ifac = { 1, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
EXP HRESULT WINAPI CoGetClassObject(REFCLSID c, DWORD x, LPVOID r, REFIID i, LPVOID *p) { if (p) *p = 0; if (r) return E_NOTIMPL; return factory(c, x, i, p); }        /* (r: another computer) */
EXP HRESULT WINAPI CoCreateInstance(REFCLSID c, LPUNKNOWN o, DWORD x, REFIID i, LPVOID *p)
{
    IClassFactory *f; HRESULT r; if (!p) return E_POINTER; *p = 0; r = factory(c, x, &ifac, (void**)&f); if (r) return r;
    r = f->lpVtbl->CreateInstance(f, o, i, p); f->lpVtbl->Release(f); return r;
}
EXP HRESULT WINAPI CoCreateInstanceEx(REFCLSID c, IUnknown *o, DWORD x, COSERVERINFO *s, DWORD n, MULTI_QI *q)
{
    static const GUID iu = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }; IUnknown *u; DWORD i, k = 0; HRESULT r; if (!n || !q) return E_INVALIDARG; for (i = 0; i < n; i++) { q[i].pItf = 0; q[i].hr = E_NOINTERFACE; }
    if (s && s->pwszName) return E_NOTIMPL; r = CoCreateInstance(c, o, x, n == 1 ? q[0].pIID : &iu, (void**)&u); if (r) { for (i = 0; i < n; i++) q[i].hr = r; return r; }
    if (n == 1) { q[0].pItf = u; q[0].hr = S_OK; return S_OK; } for (i = 0; i < n; i++) { q[i].hr = u->lpVtbl->QueryInterface(u, q[i].pIID, (void**)&q[i].pItf); if (!q[i].hr) k++; }
    u->lpVtbl->Release(u); return !k ? E_NOINTERFACE : k < n ? CO_S_NOTALLINTERFACES : S_OK;
}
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
static BOOL IsEqualGUID_(REFGUID a, REFGUID b) { return ((u64*)a)[0] == ((u64*)b)[0] && ((u64*)a)[1] == ((u64*)b)[1]; }
/* Who may call this program's objects from other processes, and how it shows itself when it calls others.  Neither happens here: no object can be reached
 * from outside, no server of another process is given out (CoCreateInstance above).  So whatever is asked for holds, and the answer is Windows' own:
 * once for each process, with COM started, too late for a second time */
EXP HRESULT WINAPI CoInitializeSecurity(PSECURITY_DESCRIPTOR s, LONG n, SOLE_AUTHENTICATION_SERVICE *a, void *r, DWORD l, DWORD i, void *q, DWORD c, void *t)
{
    static volatile LONG done; if (r || t || n < -1 || l > 6 || i > 4 || (s && !(c & 0xC) && *(u8*)s != 1)) return E_INVALIDARG; if (!apt()) return CO_E_NOTINITIALIZED; return InterlockedExchange(&done, 1) ? RPC_E_TOO_LATE : S_OK;
}
EXP HRESULT WINAPI CoSetProxyBlanket(IUnknown *p, DWORD a, DWORD z, OLECHAR *n, DWORD l, DWORD i, void *q, DWORD c) { return E_NOTIMPL; }
EXP void WINAPI CoFreeUnusedLibraries(void) { }
EXP HRESULT WINAPI CoRevokeClassObject(DWORD d) { CLS **q, *e; cl(); for (q = &cls; (e = *q) != 0; q = &e->next) if (e->id == d) { *q = e->next; break; } cu(); if (!e) return CO_E_OBJNOTREG; e->u->lpVtbl->Release(e->u); CoTaskMemFree(e); return S_OK; }
/* (for this process only: other processes are not told, so a class meant for them alone is refused) */
EXP HRESULT WINAPI CoRegisterClassObject(REFCLSID c, IUnknown *u, DWORD x, DWORD f, DWORD *r)
{
    CLS *e; if (!r || !u || !c) return E_INVALIDARG; *r = 0; if (!(x & CLSCTX_INPROC_SERVER) && !(f & REGCLS_MULTIPLEUSE)) { RexTrace("CoRegisterClassObject: a server for other processes", *(u32*)c); return E_NOTIMPL; }
    if (!(x & CLSCTX_INPROC_SERVER)) RexTrace("CoRegisterClassObject: other processes do not see this class", *(u32*)c);
    e = CoTaskMemAlloc(sizeof *e); if (!e) return E_OUTOFMEMORY; e->c = *c; e->u = u; e->flags = x; u->lpVtbl->AddRef(u); cl(); e->id = *r = ++clsn; e->next = cls; cls = e; cu(); return S_OK;
}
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
static u32 esize(VARTYPE t) { switch (t) { case VT_I1: case VT_UI1: return 1; case VT_I2: case VT_UI2: case VT_BOOL: return 2; case VT_I4: case VT_UI4: case VT_INT: case VT_UINT: case VT_R4: case VT_ERROR: return 4;
    case VT_I8: case VT_UI8: case VT_R8: case VT_CY: case VT_DATE: case VT_FILETIME: return 8; case VT_CLSID: return 16; } return 0; }
static void *dup(const void *p, u64 n) { void *q = CoTaskMemAlloc(n ? n : 1); if (q) RtlMoveMemory(q, p, n); return q; }
static u64 zlen(const void *p, int w) { u64 n = 0; if (w) { while (((WCHAR*)p)[n]) n++; return 2 * n + 2; } while (((char*)p)[n]) n++; return n + 1; }
static BSTR bdup(BSTR b) { BSTR (WINAPI *f)(const char*, UINT); HMODULE m; return (m = LoadLibraryA("OLEAUT32.DLL")) != 0 && (f = (void*)GetProcAddress(m, "SysAllocStringByteLen")) != 0 ? f((char*)b, ((u32*)b)[-1]) : 0; }
EXP HRESULT WINAPI PropVariantCopy(PROPVARIANT *d, const PROPVARIANT *s)
{
    PROPVARIANT v; u32 z, i; if (!d || !s) return STG_E_INVALIDPARAMETER; v = *s;
    if (s->vt & (VT_BYREF | VT_ARRAY)) return STG_E_INVALIDPARAMETER;
    if (s->vt & VT_VECTOR) {
        VARTYPE t = s->vt & VT_TYPEMASK; u32 n = s->caul.cElems; void **o = 0; if ((z = esize(t)) != 0) { v.caul.pElems = dup(s->caul.pElems, (u64)n * z); if (!v.caul.pElems) return E_OUTOFMEMORY; }
        else if (t == VT_LPSTR || t == VT_LPWSTR || t == VT_BSTR) { v.calpwstr.pElems = (void*)(o = CoTaskMemAlloc(8 * (u64)n + 8)); if (!o) return E_OUTOFMEMORY; for (i = 0; i < n; i++) { void *e = s->calpwstr.pElems[i]; o[i] = !e ? 0 : t == VT_BSTR ? (void*)bdup(e) : dup(e, zlen(e, t == VT_LPWSTR)); } }
        else return STG_E_INVALIDPARAMETER;
        *d = v; return S_OK; }
    switch (s->vt) {
    case VT_LPWSTR: if (s->pwszVal && !(v.pwszVal = dup(s->pwszVal, zlen(s->pwszVal, 1)))) return E_OUTOFMEMORY; break; case VT_LPSTR: if (s->pszVal && !(v.pszVal = dup(s->pszVal, zlen(s->pszVal, 0)))) return E_OUTOFMEMORY; break;
    case VT_CLSID: if (s->puuid && !(v.puuid = dup(s->puuid, 16))) return E_OUTOFMEMORY; break; case VT_BSTR: if (s->bstrVal && !(v.bstrVal = bdup(s->bstrVal))) return E_OUTOFMEMORY; break;
    case VT_BLOB: case VT_BLOB_OBJECT: if (s->blob.pBlobData && !(v.blob.pBlobData = dup(s->blob.pBlobData, s->blob.cbSize))) return E_OUTOFMEMORY; break;
    case VT_UNKNOWN: case VT_DISPATCH: case VT_STREAM: case VT_STORAGE: case VT_STREAMED_OBJECT: case VT_STORED_OBJECT: if (s->punkVal) s->punkVal->lpVtbl->AddRef(s->punkVal); break;
    case VT_EMPTY: case VT_NULL: case VT_DECIMAL: break; default: if (!esize(s->vt)) return STG_E_INVALIDPARAMETER; }
    *d = v; return S_OK;
}
EXP HRESULT WINAPI FreePropVariantArray(ULONG n, PROPVARIANT *v) { ULONG i; for (i = 0; i < n; i++) PropVariantClear(&v[i]); return S_OK; }
/* ==== the part of COMBASE.DLL ==== */
/* a number for the apartment: the thread's for one of its own, one for all others */
EXP HRESULT WINAPI CoGetContextToken(ULONG_PTR *t) { u64 n = apt(); if (!t) return E_POINTER; if (!n) { *t = 0; return CO_E_NOTINITIALIZED; } *t = n >> 32 ? (ULONG_PTR)TEBP : (ULONG_PTR)&tls; return S_OK; }
EXP HRESULT WINAPI CoGetApartmentType(APTTYPE *t, APTTYPEQUALIFIER *q)
{
    u64 n = apt(); if (!t || !q) return E_INVALIDARG; *q = 0; if (!n) { *t = APTTYPE_CURRENT; return CO_E_NOTINITIALIZED; }
    if (n >> 32) *t = sta1 == GetCurrentThreadId() ? APTTYPE_MAINSTA : APTTYPE_STA; else { *t = APTTYPE_MTA; if (!cnt()) *q = 1; }      /* 1 = without having asked for it */
    return S_OK;
}
/* (a cookie is not looked at a second time: each one is given back once) */
EXP HRESULT WINAPI CoIncrementMTAUsage(CO_MTA_USAGE_COOKIE *k) { static LONG n; if (!k) return E_INVALIDARG; InterlockedIncrement(&mta); *k = (CO_MTA_USAGE_COOKIE)(u64)(u32)InterlockedIncrement(&n); return S_OK; }
EXP HRESULT WINAPI CoDecrementMTAUsage(CO_MTA_USAGE_COOKIE k) { if (!k) return E_INVALIDARG; InterlockedDecrement(&mta); return S_OK; }
EXP HRESULT WINAPI RoInitialize(int t) { return CoInitializeEx(0, t ? 0 : 2); }
EXP void WINAPI RoUninitialize(void) { CoUninitialize(); }
typedef struct { u32 fl, len; void *pad; WCHAR *buf; } HSTX;    /* what a program keeps itself for a "reference": HSTRING_HEADER, 24 bytes */
#define HS(h) ((HSTX*)(h))
EXP HRESULT WINAPI WindowsCreateStringReference(const WCHAR *s, u32 n, void *hd, void **o) { HSTX *h = hd; if (!o || !hd) return E_INVALIDARG; *o = 0; if (!s && n) return E_POINTER; if (n && s[n]) return E_INVALIDARG; h->fl = 1; h->len = n; h->pad = 0; h->buf = (WCHAR*)s; if (n) *o = h; return S_OK; }
typedef struct { HSTX h; LONG refs; WCHAR t[1]; } HREAL;
EXP HRESULT WINAPI WindowsCreateString(const WCHAR *s, u32 n, void **o)
{
    HREAL *r; if (!o) return E_INVALIDARG; *o = 0; if (!n) return S_OK; if (!s) return E_POINTER; if (n > 0x3ffffff0) return E_OUTOFMEMORY; r = CoTaskMemAlloc(sizeof *r + 2 * n); if (!r) return E_OUTOFMEMORY;
    r->h.fl = 0; r->h.len = n; r->h.pad = 0; r->h.buf = r->t; r->refs = 1; RtlMoveMemory(r->t, s, 2 * n); r->t[n] = 0; *o = r; return S_OK;
}
EXP HRESULT WINAPI WindowsDeleteString(void *h) { if (h && !HS(h)->fl && !InterlockedDecrement(&((HREAL*)h)->refs)) CoTaskMemFree(h); return S_OK; }
EXP HRESULT WINAPI WindowsDuplicateString(void *h, void **o) { if (!o) return E_INVALIDARG; if (!h) { *o = 0; return S_OK; } if (HS(h)->fl) return WindowsCreateString(HS(h)->buf, HS(h)->len, o); InterlockedIncrement(&((HREAL*)h)->refs); *o = h; return S_OK; }
EXP u32 WINAPI WindowsGetStringLen(void *h) { return h ? HS(h)->len : 0; }
EXP const WCHAR *WINAPI WindowsGetStringRawBuffer(void *h, u32 *n) { if (n) *n = h ? HS(h)->len : 0; return h ? HS(h)->buf : L""; }
EXP BOOL WINAPI WindowsIsStringEmpty(void *h) { return !h || !HS(h)->len; }
EXP HRESULT WINAPI WindowsStringHasEmbeddedNull(void *h, BOOL *b) { u32 i; if (!b) return E_INVALIDARG; *b = 0; if (h) for (i = 0; i < HS(h)->len; i++) if (!HS(h)->buf[i]) *b = 1; return S_OK; }
EXP HRESULT WINAPI WindowsCompareStringOrdinal(void *a, void *b, INT *r) { u32 i, x, y; const WCHAR *p = WindowsGetStringRawBuffer(a, &x), *q = WindowsGetStringRawBuffer(b, &y); if (!r) return E_INVALIDARG; for (i = 0; i < x && i < y && p[i] == q[i]; i++) ; *r = i < x && i < y ? (p[i] < q[i] ? -1 : 1) : x == y ? 0 : x < y ? -1 : 1; return S_OK; }
/* classes of WinRT: no Windows this is for has any */
static void noclass(const char *f, void *n) { char b[90]; u32 i, l; const WCHAR *w = WindowsGetStringRawBuffer(n, &l); for (i = 0; f[i]; i++) b[i] = f[i]; { u32 k = 0; for (; k < l && i < 88; k++) b[i++] = (char)w[k]; } b[i] = 0; RexTrace(b, 0); }
EXP HRESULT WINAPI RoGetActivationFactory(void *n, REFIID i, void **o) { noclass("RoGetActivationFactory: not there: ", n); if (o) *o = 0; return o ? REGDB_E_CLASSNOTREG : E_INVALIDARG; }
EXP HRESULT WINAPI RoActivateInstance(void *n, void **o) { noclass("RoActivateInstance: not there: ", n); if (o) *o = 0; return o ? REGDB_E_CLASSNOTREG : E_INVALIDARG; }
/* the marshaler of objects that may be used by every thread: within this process the pointer itself is handed over */
static const GUID iunk = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }, imar = { 3, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }, ifree = { 0x33a, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }, iagile = { 0x94ea2b94, 0xe9cc, 0x49e0, { 0xc0, 0xff, 0xee, 0x64, 0xca, 0x8f, 0x5b, 0x90 } }, iaref = { 0xc03f6a43, 0x65a4, 0x9818, { 0x98, 0x7e, 0xe0, 0xb8, 0x10, 0xd2, 0xa6, 0xf2 } };
typedef struct { const IUnknownVtbl *v; const IMarshalVtbl *m; LONG refs; IUnknown *outer; } FTM;
#define F_(p) ((FTM*)((u8*)(p) - 8))
static HRESULT WINAPI fi_qi(IUnknown *t, REFIID i, void **o) { FTM *f = (FTM*)t; if (!o) return E_POINTER; if (IsEqualGUID_(i, &iunk)) { *o = t; InterlockedIncrement(&f->refs); return S_OK; } if (IsEqualGUID_(i, &imar)) { *o = &f->m; f->outer->lpVtbl->AddRef(f->outer); return S_OK; } *o = 0; return E_NOINTERFACE; }
static ULONG WINAPI fi_add(IUnknown *t) { return InterlockedIncrement(&((FTM*)t)->refs); }
static ULONG WINAPI fi_rel(IUnknown *t) { ULONG r = InterlockedDecrement(&((FTM*)t)->refs); if (!r) CoTaskMemFree(t); return r; }
static const IUnknownVtbl fi = { fi_qi, fi_add, fi_rel };
static HRESULT WINAPI fm_qi(IMarshal *t, REFIID i, void **o) { return F_(t)->outer->lpVtbl->QueryInterface(F_(t)->outer, i, o); }
static ULONG WINAPI fm_add(IMarshal *t) { return F_(t)->outer->lpVtbl->AddRef(F_(t)->outer); }
static ULONG WINAPI fm_rel(IMarshal *t) { return F_(t)->outer->lpVtbl->Release(F_(t)->outer); }
static HRESULT WINAPI fm_cls(IMarshal *t, REFIID i, void *p, DWORD x, void *y, DWORD fl, CLSID *c) { if (!c) return E_POINTER; if (x != MSHCTX_INPROC && x != MSHCTX_CROSSCTX) return E_NOTIMPL; *c = ifree; return S_OK; }
static HRESULT WINAPI fm_max(IMarshal *t, REFIID i, void *p, DWORD x, void *y, DWORD fl, DWORD *n) { if (!n) return E_POINTER; if (x != MSHCTX_INPROC && x != MSHCTX_CROSSCTX) return E_NOTIMPL; *n = 16; return S_OK; }
static HRESULT WINAPI fm_mar(IMarshal *t, IStream *s, REFIID i, void *p, DWORD x, void *y, DWORD fl) { u64 d[2]; HRESULT r; IUnknown *u = p; if (!s) return E_POINTER; if (x != MSHCTX_INPROC && x != MSHCTX_CROSSCTX) return E_NOTIMPL; r = u ? u->lpVtbl->QueryInterface(u, i, (void**)&d[0]) : fm_qi(t, i, (void**)&d[0]); if (r) return r; d[1] = fl; r = s->lpVtbl->Write(s, d, 16, 0); if (r) ((IUnknown*)d[0])->lpVtbl->Release((IUnknown*)d[0]); return r; }
static HRESULT WINAPI fm_un(IMarshal *t, IStream *s, REFIID i, void **o) { u64 d[2]; ULONG n = 0; HRESULT r; IUnknown *u; if (!o || !s) return E_POINTER; *o = 0; r = s->lpVtbl->Read(s, d, 16, &n); if (r || n != 16) return r < 0 ? r : STG_E_READFAULT; u = (IUnknown*)d[0]; r = u->lpVtbl->QueryInterface(u, i, o); if (d[1] == MSHLFLAGS_NORMAL) u->lpVtbl->Release(u); return r; }
static HRESULT WINAPI fm_drop(IMarshal *t, IStream *s) { u64 d[2]; ULONG n = 0; HRESULT r; if (!s) return E_POINTER; r = s->lpVtbl->Read(s, d, 16, &n); if (r || n != 16) return r < 0 ? r : STG_E_READFAULT; ((IUnknown*)d[0])->lpVtbl->Release((IUnknown*)d[0]); return S_OK; }
static HRESULT WINAPI fm_dis(IMarshal *t, DWORD x) { return S_OK; }
static const IMarshalVtbl fm = { fm_qi, fm_add, fm_rel, fm_cls, fm_max, fm_mar, fm_un, fm_drop, fm_dis };
EXP HRESULT WINAPI CoCreateFreeThreadedMarshaler(IUnknown *outer, IUnknown **o) { FTM *f; if (!o) return E_POINTER; *o = 0; f = CoTaskMemAlloc(sizeof *f); if (!f) return E_OUTOFMEMORY; f->v = &fi; f->m = &fm; f->refs = 1; f->outer = outer ? outer : (IUnknown*)f; *o = (IUnknown*)f; return S_OK; }
/* an "agile reference": only for objects that say that every thread may use them (IAgileObject); the others would need a proxy: refused */
typedef struct { const void **v; LONG refs; IUnknown *u; } AGR;
static HRESULT WINAPI ar_qi(AGR *t, REFIID i, void **o) { if (!o) return E_POINTER; if (IsEqualGUID_(i, &iunk) || IsEqualGUID_(i, &iaref) || IsEqualGUID_(i, &iagile)) { *o = t; InterlockedIncrement(&t->refs); return S_OK; } *o = 0; return E_NOINTERFACE; }
static ULONG WINAPI ar_add(AGR *t) { return InterlockedIncrement(&t->refs); }
static ULONG WINAPI ar_rel(AGR *t) { ULONG r = InterlockedDecrement(&t->refs); if (!r) { t->u->lpVtbl->Release(t->u); CoTaskMemFree(t); } return r; }
static HRESULT WINAPI ar_get(AGR *t, REFIID i, void **o) { return t->u->lpVtbl->QueryInterface(t->u, i, o); }
static const void *av[] = { ar_qi, ar_add, ar_rel, ar_get };
EXP HRESULT WINAPI RoGetAgileReference(int opt, REFIID i, IUnknown *u, void **o)
{
    AGR *a; IUnknown *x; HRESULT r; if (!o || !u) return E_INVALIDARG; *o = 0; if (u->lpVtbl->QueryInterface(u, &iagile, (void**)&x)) { RexTrace("RoGetAgileReference: an object of one thread only: refused", *(u32*)i); return E_NOTIMPL; } x->lpVtbl->Release(x);
    if ((r = u->lpVtbl->QueryInterface(u, i, (void**)&x)) != 0) return r; a = CoTaskMemAlloc(sizeof *a); if (!a) { x->lpVtbl->Release(x); return E_OUTOFMEMORY; } a->v = av; a->refs = 1; a->u = x; *o = a; return S_OK;
}
EXP HRESULT WINAPI CoAllowSetForegroundWindow(IUnknown *u, void *r) { return E_NOTIMPL; }
EXP HRESULT WINAPI CoGetCallerTID(DWORD *t) { if (t) *t = 0; return E_NOTIMPL; }
EXP HRESULT WINAPI CoRegisterChannelHook(REFGUID g, IChannelHook *h) { return E_NOTIMPL; }
EXP HRESULT WINAPI StgCreateStorageEx(const WCHAR *n, DWORD m, DWORD f, DWORD a, STGOPTIONS *o, PSECURITY_DESCRIPTOR s, REFIID i, void **r) { if (r) *r = 0; return E_NOTIMPL; }
EXP HRESULT WINAPI OleQueryLinkFromData(IDataObject *d) { return S_FALSE; }
EXP HANDLE WINAPI OleDuplicateData(HANDLE h, CLIPFORMAT f, UINT fl) { SIZE_T n; HGLOBAL g; void *p, *q; if (f == CF_BITMAP || f == CF_PALETTE || f == CF_METAFILEPICT || f == CF_ENHMETAFILE) return 0; if (!h || !(n = GlobalSize(h)) || !(g = GlobalAlloc(fl ? fl : GMEM_MOVEABLE, n))) return 0; p = GlobalLock(h); q = GlobalLock(g); if (p && q) RtlMoveMemory(q, p, n); if (p) GlobalUnlock(h); if (q) GlobalUnlock(g); if (!p || !q) { GlobalFree(g); return 0; } return g; }
/* a stream in global memory */
typedef struct { LONG refs; HGLOBAL g; int del; u64 size; CRITICAL_SECTION cs; } GM; typedef struct { const IStreamVtbl *v; LONG refs; GM *m; u64 pos; } GS;
static const GUID istm = { 0xC, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }, iseq = { 0x0c733a30, 0x2a1c, 0x11ce, { 0xad, 0xe5, 0, 0xaa, 0, 0x44, 0x77, 0x3d } };
static HRESULT WINAPI g_qi(IStream *t, REFIID i, void **o) { if (!o) return E_POINTER; if (IsEqualGUID_(i, &iunk) || IsEqualGUID_(i, &istm) || IsEqualGUID_(i, &iseq)) { *o = t; InterlockedIncrement(&((GS*)t)->refs); return S_OK; } *o = 0; return E_NOINTERFACE; }
static ULONG WINAPI g_add(IStream *t) { return InterlockedIncrement(&((GS*)t)->refs); }
static ULONG WINAPI g_rel(IStream *t) { GS *s = (GS*)t; GM *m = s->m; ULONG r = InterlockedDecrement(&s->refs); if (!r) { if (!InterlockedDecrement(&m->refs)) { if (m->del) GlobalFree(m->g); DeleteCriticalSection(&m->cs); CoTaskMemFree(m); } CoTaskMemFree(s); } return r; }
static HRESULT WINAPI g_read(IStream *t, void *p, ULONG n, ULONG *got) { GS *s = (GS*)t; u8 *b; if (got) *got = 0; if (!p) return STG_E_INVALIDPOINTER; EnterCriticalSection(&s->m->cs); if (s->pos >= s->m->size) n = 0; else if (n > s->m->size - s->pos) n = (ULONG)(s->m->size - s->pos); if (n) { b = GlobalLock(s->m->g); if (!b) { LeaveCriticalSection(&s->m->cs); return STG_E_READFAULT; } RtlMoveMemory(p, b + s->pos, n); GlobalUnlock(s->m->g); s->pos += n; } LeaveCriticalSection(&s->m->cs); if (got) *got = n; return S_OK; }
static HRESULT g_grow(GM *m, u64 z) { HGLOBAL g; if (z > 0x7fff0000) return STG_E_MEDIUMFULL; if (z > GlobalSize(m->g)) { g = GlobalReAlloc(m->g, z + z / 4, GMEM_MOVEABLE | GMEM_ZEROINIT); if (!g) return STG_E_MEDIUMFULL; m->g = g; } m->size = z; return S_OK; }
static HRESULT WINAPI g_write(IStream *t, const void *p, ULONG n, ULONG *got) { GS *s = (GS*)t; u8 *b; HRESULT r = S_OK; if (got) *got = 0; if (!p) return STG_E_INVALIDPOINTER; EnterCriticalSection(&s->m->cs); if (n && s->pos + n > s->m->size) r = g_grow(s->m, s->pos + n); if (!r && n) { b = GlobalLock(s->m->g); if (b) { RtlMoveMemory(b + s->pos, p, n); GlobalUnlock(s->m->g); s->pos += n; if (got) *got = n; } else r = STG_E_WRITEFAULT; } LeaveCriticalSection(&s->m->cs); return r; }
static HRESULT WINAPI g_seek(IStream *t, LARGE_INTEGER d, DWORD w, ULARGE_INTEGER *o) { GS *s = (GS*)t; long long x; if (w > 2) return STG_E_INVALIDFUNCTION; x = (w == 0 ? 0 : w == 1 ? (long long)s->pos : (long long)s->m->size) + d.QuadPart; if (x < 0) return STG_E_INVALIDFUNCTION; s->pos = x; if (o) o->QuadPart = x; return S_OK; }
static HRESULT WINAPI g_size(IStream *t, ULARGE_INTEGER z) { GS *s = (GS*)t; HRESULT r; EnterCriticalSection(&s->m->cs); r = g_grow(s->m, z.QuadPart); LeaveCriticalSection(&s->m->cs); return r; }
static HRESULT WINAPI g_copy(IStream *t, IStream *d, ULARGE_INTEGER n, ULARGE_INTEGER *a, ULARGE_INTEGER *b) { u8 x[1024]; u64 i = 0, k = 0; HRESULT r = S_OK; if (!d) return STG_E_INVALIDPOINTER; while (i < n.QuadPart) { ULONG g, w = 0, z = n.QuadPart - i > sizeof x ? sizeof x : (ULONG)(n.QuadPart - i); if ((r = g_read(t, x, z, &g)) || !g) break; i += g; r = d->lpVtbl->Write(d, x, g, &w); k += w; if (r || w != g) break; } if (a) a->QuadPart = i; if (b) b->QuadPart = k; return r; }
static HRESULT WINAPI g_com(IStream *t, DWORD f) { return S_OK; } static HRESULT WINAPI g_rev(IStream *t) { return S_OK; }
static HRESULT WINAPI g_lock(IStream *t, ULARGE_INTEGER a, ULARGE_INTEGER b, DWORD k) { return STG_E_INVALIDFUNCTION; }
static HRESULT WINAPI g_stat(IStream *t, STATSTG *s, DWORD f) { if (!s) return STG_E_INVALIDPOINTER; RtlZeroMemory(s, sizeof *s); s->type = STGTY_STREAM; s->cbSize.QuadPart = ((GS*)t)->m->size; return S_OK; }
static HRESULT WINAPI g_clone(IStream *t, IStream **o);
static const IStreamVtbl gv = { g_qi, g_add, g_rel, g_read, g_write, g_seek, g_size, g_copy, g_com, g_rev, g_lock, g_lock, g_stat, g_clone };
static HRESULT WINAPI g_clone(IStream *t, IStream **o) { GS *s; if (!o) return STG_E_INVALIDPOINTER; *o = 0; s = CoTaskMemAlloc(sizeof *s); if (!s) return E_OUTOFMEMORY; *s = *(GS*)t; s->refs = 1; InterlockedIncrement(&s->m->refs); *o = (IStream*)s; return S_OK; }
EXP HRESULT WINAPI CreateStreamOnHGlobal(HGLOBAL g, BOOL del, IStream **o)
{
    GS *s; GM *m; if (!o) return E_INVALIDARG; *o = 0; s = CoTaskMemAlloc(sizeof *s); m = CoTaskMemAlloc(sizeof *m); if (!s || !m) { CoTaskMemFree(s); CoTaskMemFree(m); return E_OUTOFMEMORY; }
    m->refs = 1; m->del = del; m->size = g ? GlobalSize(g) : 0; m->g = g ? g : GlobalAlloc(GMEM_MOVEABLE | GMEM_SHARE, 16); if (!m->g) { CoTaskMemFree(s); CoTaskMemFree(m); return E_OUTOFMEMORY; } InitializeCriticalSectionAndSpinCount(&m->cs, 0); s->v = &gv; s->refs = 1; s->m = m; s->pos = 0; *o = (IStream*)s; return S_OK;
}
EXP HRESULT WINAPI GetHGlobalFromStream(IStream *t, HGLOBAL *g) { if (!t || !g || (const void*)t->lpVtbl != &gv) return E_INVALIDARG; *g = ((GS*)t)->m->g; return S_OK; }
/* the process's allocator as an object: CoTaskMemAlloc and so on */
static HRESULT WINAPI ma_qi(IMalloc *t, REFIID i, void **o) { static const GUID im = { 2, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }; if (!o) return E_POINTER; if (same(i, &iunk) || same(i, &im)) { *o = t; return S_OK; } *o = 0; return E_NOINTERFACE; }
static ULONG WINAPI ma_add(IMalloc *t) { return 2; } static ULONG WINAPI ma_rel(IMalloc *t) { return 1; }
static void *WINAPI ma_a(IMalloc *t, SIZE_T n) { return CoTaskMemAlloc(n); } static void *WINAPI ma_r(IMalloc *t, void *p, SIZE_T n) { return CoTaskMemRealloc(p, n); } static void WINAPI ma_f(IMalloc *t, void *p) { CoTaskMemFree(p); }
static SIZE_T WINAPI ma_z(IMalloc *t, void *p) { return p ? HeapSize(GetProcessHeap(), 0, p) : (SIZE_T)-1; } static int WINAPI ma_d(IMalloc *t, void *p) { return p ? HeapValidate(GetProcessHeap(), 0, p) != 0 : -1; } static void WINAPI ma_m(IMalloc *t) { }
static IMallocVtbl mav = { ma_qi, ma_add, ma_rel, ma_a, ma_r, ma_f, ma_z, ma_d, ma_m }; static IMalloc mao = { &mav };
EXP HRESULT WINAPI CoGetMalloc(DWORD c, LPMALLOC *m) { if (!m) return E_INVALIDARG; *m = c == 1 ? &mao : 0; return c == 1 ? S_OK : E_INVALIDARG; }
/* objects stay in their process: a lock is a reference */
EXP HRESULT WINAPI CoLockObjectExternal(IUnknown *u, WINBOOL lock, WINBOOL last) { if (!u) return E_INVALIDARG; if (lock) u->lpVtbl->AddRef(u); else u->lpVtbl->Release(u); return S_OK; }
static void *oa(const char *n) { HMODULE m = LoadLibraryA("OLEAUT32.DLL"); return m ? (void*)GetProcAddress(m, n) : 0; }
EXP HRESULT WINAPI SetErrorInfo(ULONG r, IErrorInfo *e) { HRESULT (WINAPI *f)(ULONG, IErrorInfo*) = oa("SetErrorInfo"); return f ? f(r, e) : E_NOTIMPL; }
EXP HRESULT WINAPI GetErrorInfo(ULONG r, IErrorInfo **e) { HRESULT (WINAPI *f)(ULONG, IErrorInfo**) = oa("GetErrorInfo"); return f ? f(r, e) : E_NOTIMPL; }
EXP HRESULT WINAPI CreateErrorInfo(ICreateErrorInfo **e) { HRESULT (WINAPI *f)(ICreateErrorInfo**) = oa("CreateErrorInfo"); if (e) *e = 0; return f ? f(e) : E_NOTIMPL; }
EXP HRESULT WINAPI ProgIDFromCLSID(REFCLSID c, LPOLESTR *s)
{
    WCHAR k[80] = L"CLSID\\", v[200]; static const WCHAR t[] = L"\\ProgID"; HKEY h; DWORD n = sizeof v - 2, ty; int i; LONG r; if (!s || !c) return E_INVALIDARG; *s = 0; StringFromGUID2(c, k + 6, 40); for (i = 0; i < 8; i++) k[44 + i] = t[i];
    if (RegOpenKeyExW(HKEY_CLASSES_ROOT, k, 0, KEY_READ, &h)) return REGDB_E_CLASSNOTREG; r = RegQueryValueExW(h, 0, 0, &ty, (BYTE*)v, &n); RegCloseKey(h); if (r || ty != REG_SZ) return REGDB_E_CLASSNOTREG; v[n / 2] = 0; *s = dup(v, zlen(v, 1)); return *s ? S_OK : E_OUTOFMEMORY;
}
EXP HRESULT WINAPI OleDraw(LPUNKNOWN u, DWORD a, HDC dc, LPCRECT r) { static const GUID iv = { 0x10d, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }; IViewObject *v; HRESULT h; RECTL l; if (!u) return E_INVALIDARG; h = u->lpVtbl->QueryInterface(u, &iv, (void**)&v); if (h) return DV_E_NOIVIEWOBJECT; l = *(RECTL*)r; h = v->lpVtbl->Draw(v, a, -1, 0, 0, 0, dc, &l, 0, 0, 0); v->lpVtbl->Release(v); return h; }
EXP BOOL WINAPI IsAccelerator(HACCEL h, int n, LPMSG m, WORD *cmd)
{
    ACCEL a[256]; int i, k; WORD key; if (!m || (m->message != WM_KEYDOWN && m->message != WM_SYSKEYDOWN && m->message != WM_CHAR && m->message != WM_SYSCHAR)) return 0; k = CopyAcceleratorTableW(h, a, n > 256 || n <= 0 ? 256 : n); key = (WORD)m->wParam;
    for (i = 0; i < k; i++) { int f = a[i].fVirt; if (a[i].key != key) continue; if (m->message == WM_CHAR || m->message == WM_SYSCHAR) { if (f & FVIRTKEY || !!(f & FALT) != (m->message == WM_SYSCHAR)) continue; }
        else if (!(f & FVIRTKEY) || !!(f & FSHIFT) != (GetKeyState(VK_SHIFT) < 0) || !!(f & FCONTROL) != (GetKeyState(VK_CONTROL) < 0) || !!(f & FALT) != (GetKeyState(VK_MENU) < 0)) continue; if (cmd) *cmd = a[i].cmd; return 1; }
    return 0;
}
EXP HRESULT WINAPI OleRegEnumVerbs(REFCLSID c, LPENUMOLEVERB *e) { if (!e) return E_INVALIDARG; *e = 0; return E_NOTIMPL; }
EXP HRESULT WINAPI OleSetMenuDescriptor(HOLEMENU m, HWND f, HWND o, LPOLEINPLACEFRAME a, LPOLEINPLACEACTIVEOBJECT b) { return m ? E_NOTIMPL : S_OK; }
/* monikers, the table of running objects, embedded documents: not here, and said so */
EXP HRESULT WINAPI CreateGenericComposite(LPMONIKER a, LPMONIKER b, LPMONIKER *o) { if (!o) return E_POINTER; *o = 0; return E_NOTIMPL; }
EXP HRESULT WINAPI GetRunningObjectTable(DWORD r, LPRUNNINGOBJECTTABLE *o) { if (!o) return E_POINTER; *o = 0; return E_NOTIMPL; }
EXP HRESULT WINAPI MkParseDisplayName(LPBC bc, LPCOLESTR n, ULONG *k, LPMONIKER *o) { if (k) *k = 0; if (!o) return E_POINTER; *o = 0; return E_NOTIMPL; }
EXP HRESULT WINAPI OleCreateDefaultHandler(REFCLSID c, LPUNKNOWN u, REFIID i, LPVOID *o) { if (!o) return E_POINTER; *o = 0; return E_NOTIMPL; }
int WINAPI DllMain(void *h, unsigned why, void *r) { (void)h; (void)r; if (why == 1) tls = TlsAlloc(); else if (why == 3 && cnt()) leave(cnt()); return 1; }
