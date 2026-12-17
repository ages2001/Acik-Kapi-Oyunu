/*
 * shimapi36.c - RetroExtender shim: SHLWAPI path helpers, QISearch and
 *               memory streams
 * by ages2001
 *
 * SHLWAPI.DLL came with Internet Explorer 4 / Windows 98 / NT 4.0 + IE; NT
 * 3.x and Windows 95 RTM have none.  Chromium's file enumerator calls
 * PathMatchSpecW for every name it finds (a delay import: its absence ended
 * Electron on NT 3.1 - the delay helper's "procedure not found" crash).
 * Here, after Wine's behaviour where the documentation is silent:
 *
 *   PathFindExtension, PathRemoveExtension, PathAddExtension,
 *   PathRenameExtension, PathMatchSpec (several patterns separated by ';',
 *   '*' and '?', case-insensitive, "*.*" matches every name),
 *   PathMatchSpecEx (PMSF_NORMAL / PMSF_MULTIPLE / PMSF_DONT_STRIP_SPACES),
 *   PathFileExists, PathIsDirectory, PathAddBackslash, PathRemoveBackslash,
 *   PathIsRoot, PathSkipRoot, PathFindNextComponent - ANSI and wide;
 *   QISearch (SHLWAPI ordinal 219) - QueryInterface from a table;
 *   SHCreateMemStream (ordinal 12), CreateStreamOnHGlobal,
 *   GetHGlobalFromStream - one IStream on movable global memory: Read,
 *   Write, Seek, SetSize, CopyTo, Commit, Revert, Stat, Clone; LockRegion /
 *   UnlockRegion answer STG_E_INVALIDFUNCTION as the system's do.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI

static WCHAR lw36(WCHAR c) { return (c >= 'A' && c <= 'Z') ? (WCHAR)(c + 32) : c; }
static int wl36(LPCWSTR s) { int n = 0; if (s) while (s[n]) n++; return n; }

/* ---- extensions ---------------------------------------------------------- */
REXAPI LPWSTR WINAPI rex_PathFindExtensionW(LPCWSTR p)
{
    LPCWSTR ext = NULL;
    if (!p) return NULL;
    for (; *p; p++) {
        if (*p == '\\' || *p == ' ') ext = NULL;
        else if (*p == '.') ext = p;
    }
    return (LPWSTR)(ext ? ext : p);
}
REXAPI LPSTR WINAPI rex_PathFindExtensionA(LPCSTR p)
{
    LPCSTR ext = NULL;
    if (!p) return NULL;
    while (*p) {
        if (*p == '\\' || *p == ' ') ext = NULL;
        else if (*p == '.') ext = p;
        p = CharNextA(p);
    }
    return (LPSTR)(ext ? ext : p);
}
REXAPI void WINAPI rex_PathRemoveExtensionW(LPWSTR p) { if (p) *rex_PathFindExtensionW(p) = 0; }
REXAPI void WINAPI rex_PathRemoveExtensionA(LPSTR p)  { if (p) *rex_PathFindExtensionA(p) = 0; }
REXAPI BOOL WINAPI rex_PathAddExtensionW(LPWSTR p, LPCWSTR ext)
{
    int n, e;
    if (!p) return FALSE;
    if (*rex_PathFindExtensionW(p)) return FALSE;       /* already has one */
    if (!ext || !*ext) ext = L".exe";
    n = wl36(p); e = wl36(ext);
    if (n + e >= MAX_PATH) return FALSE;
    memcpy(p + n, ext, (e + 1) * sizeof(WCHAR));
    return TRUE;
}
REXAPI BOOL WINAPI rex_PathAddExtensionA(LPSTR p, LPCSTR ext)
{
    int n;
    if (!p) return FALSE;
    if (*rex_PathFindExtensionA(p)) return FALSE;
    if (!ext || !*ext) ext = ".exe";
    n = lstrlenA(p);
    if (n + lstrlenA(ext) >= MAX_PATH) return FALSE;
    lstrcpyA(p + n, ext);
    return TRUE;
}
REXAPI BOOL WINAPI rex_PathRenameExtensionW(LPWSTR p, LPCWSTR ext)
{
    LPWSTR e;
    if (!p || !ext) return FALSE;
    e = rex_PathFindExtensionW(p);
    if ((int)(e - p) + wl36(ext) >= MAX_PATH) return FALSE;
    memcpy(e, ext, (wl36(ext) + 1) * sizeof(WCHAR));
    return TRUE;
}
REXAPI BOOL WINAPI rex_PathRenameExtensionA(LPSTR p, LPCSTR ext)
{
    LPSTR e;
    if (!p || !ext) return FALSE;
    e = rex_PathFindExtensionA(p);
    if ((int)(e - p) + lstrlenA(ext) >= MAX_PATH) return FALSE;
    lstrcpyA(e, ext);
    return TRUE;
}

/* ---- PathMatchSpec ------------------------------------------------------- */
/* one pattern [m, me) against the whole name */
static int match36(LPCWSTR s, LPCWSTR m, LPCWSTR me)
{
    while (m < me) {
        if (*m == '*') {
            m++;
            while (m < me && *m == '*') m++;
            if (m == me) return 1;
            for (; *s; s++) if (match36(s, m, me)) return 1;
            return match36(s, m, me);
        }
        if (!*s) return 0;
        if (*m != '?' && lw36(*m) != lw36(*s)) return 0;
        m++; s++;
    }
    return *s == 0;
}
static int spec36(LPCWSTR name, LPCWSTR spec, int multiple, int strip)
{
    if (!name || !spec) return 0;
    if (!lstrcmpW(spec, L"*.*")) return 1;              /* every name, with or without a dot */
    for (;;) {
        LPCWSTR a = spec, b;
        if (strip) while (*a == ' ') a++;
        for (b = a; *b && (!multiple || *b != ';'); b++) ;
        {
            LPCWSTR e = b;
            if (strip) while (e > a && e[-1] == ' ') e--;
            if (e == a + 3 && a[0] == '*' && a[1] == '.' && a[2] == '*') return 1;
            if (e > a && match36(name, a, e)) return 1;
        }
        if (!*b) return 0;
        spec = b + 1;
    }
}
REXAPI BOOL WINAPI rex_PathMatchSpecW(LPCWSTR name, LPCWSTR spec) { return spec36(name, spec, 1, 1); }
REXAPI HRESULT WINAPI rex_PathMatchSpecExW(LPCWSTR name, LPCWSTR spec, DWORD fl)
{
    if (!name || !spec) return E_INVALIDARG;
    if (fl & ~(DWORD)0x10001) return E_INVALIDARG;
    return spec36(name, spec, (fl & 1) != 0, !(fl & 0x10000)) ? S_OK : S_FALSE;
}
static WCHAR *a2w36(LPCSTR a, WCHAR *w, int n)
{
    if (!a) return NULL;
    if (!MultiByteToWideChar(CP_ACP, 0, a, -1, w, n)) w[0] = 0;
    return w;
}
REXAPI BOOL WINAPI rex_PathMatchSpecA(LPCSTR name, LPCSTR spec)
{
    WCHAR n[MAX_PATH * 2], s[MAX_PATH * 2];
    return spec36(a2w36(name, n, MAX_PATH * 2), a2w36(spec, s, MAX_PATH * 2), 1, 1);
}
REXAPI HRESULT WINAPI rex_PathMatchSpecExA(LPCSTR name, LPCSTR spec, DWORD fl)
{
    WCHAR n[MAX_PATH * 2], s[MAX_PATH * 2];
    return rex_PathMatchSpecExW(a2w36(name, n, MAX_PATH * 2), a2w36(spec, s, MAX_PATH * 2), fl);
}

/* ---- existence ----------------------------------------------------------- */
static DWORD attrs36(LPCWSTR p)
{
    typedef DWORD (WINAPI *P)(LPCWSTR);
    char a[MAX_PATH * 2]; UINT em; DWORD r;
    em = SetErrorMode(SEM_FAILCRITICALERRORS);          /* no "drive not ready" box, as SHLWAPI does */
    if (GetVersion() & 0x80000000UL) {                  /* Windows 9x: the ANSI call */
        if (!WideCharToMultiByte(CP_ACP, 0, p, -1, a, sizeof a, NULL, NULL)) a[0] = 0;
        r = GetFileAttributesA(a);
    } else r = GetFileAttributesW(p);
    SetErrorMode(em);
    return r;
}
REXAPI BOOL WINAPI rex_PathFileExistsW(LPCWSTR p) { return p && attrs36(p) != 0xFFFFFFFFUL; }
REXAPI BOOL WINAPI rex_PathFileExistsA(LPCSTR p)
{
    UINT em; DWORD r;
    if (!p) return FALSE;
    em = SetErrorMode(SEM_FAILCRITICALERRORS); r = GetFileAttributesA(p); SetErrorMode(em);
    return r != 0xFFFFFFFFUL;
}
REXAPI BOOL WINAPI rex_PathIsDirectoryW(LPCWSTR p)
{
    DWORD r;
    if (!p) return FALSE;
    r = attrs36(p);
    return r != 0xFFFFFFFFUL ? (BOOL)(r & FILE_ATTRIBUTE_DIRECTORY) : FALSE;
}
REXAPI BOOL WINAPI rex_PathIsDirectoryA(LPCSTR p)
{
    UINT em; DWORD r;
    if (!p) return FALSE;
    em = SetErrorMode(SEM_FAILCRITICALERRORS); r = GetFileAttributesA(p); SetErrorMode(em);
    return r != 0xFFFFFFFFUL ? (BOOL)(r & FILE_ATTRIBUTE_DIRECTORY) : FALSE;
}

/* ---- backslashes and roots ----------------------------------------------- */
REXAPI LPWSTR WINAPI rex_PathAddBackslashW(LPWSTR p)
{
    int n;
    if (!p) return NULL;
    n = wl36(p);
    if (n >= MAX_PATH) return NULL;
    if (n && p[n - 1] != '\\') {
        if (n + 1 >= MAX_PATH) return NULL;
        p[n++] = '\\'; p[n] = 0;
    }
    return p + n;
}
REXAPI LPSTR WINAPI rex_PathAddBackslashA(LPSTR p)
{
    int n; LPSTR last = NULL, q;
    if (!p) return NULL;
    n = lstrlenA(p);
    if (n >= MAX_PATH) return NULL;
    for (q = p; *q; q = CharNextA(q)) last = q;
    if (n && !(last && *last == '\\')) {
        if (n + 1 >= MAX_PATH) return NULL;
        p[n++] = '\\'; p[n] = 0;
    }
    return p + n;
}
REXAPI BOOL WINAPI rex_PathIsRootW(LPCWSTR p)
{
    if (!p || !*p) return FALSE;
    if (p[0] == '\\') {
        int seen = 0;
        if (!p[1]) return TRUE;                         /* "\" */
        if (p[1] != '\\') return FALSE;
        for (p += 2; *p; p++)                           /* "\\server" or "\\server\share" */
            if (*p == '\\') { if (seen) return FALSE; seen = 1; }
        return TRUE;
    }
    return p[1] == ':' && p[2] == '\\' && !p[3];        /* "X:\" */
}
REXAPI BOOL WINAPI rex_PathIsRootA(LPCSTR p)
{
    WCHAR w[MAX_PATH * 2];
    return p ? rex_PathIsRootW(a2w36(p, w, MAX_PATH * 2)) : FALSE;
}
REXAPI LPWSTR WINAPI rex_PathRemoveBackslashW(LPWSTR p)
{
    int n;
    if (!p) return NULL;
    n = wl36(p);
    if (n && p[n - 1] == '\\') {
        if (!rex_PathIsRootW(p)) { p[n - 1] = 0; return p + n - 1; }
        return p + n - 1;
    }
    return p + n;
}
REXAPI LPSTR WINAPI rex_PathRemoveBackslashA(LPSTR p)
{
    LPSTR q, last = NULL;
    if (!p) return NULL;
    for (q = p; *q; q = CharNextA(q)) last = q;
    if (last && *last == '\\') {
        if (!rex_PathIsRootA(p)) *last = 0;
        return last;
    }
    return q;
}
REXAPI LPWSTR WINAPI rex_PathSkipRootW(LPCWSTR p)
{
    if (!p || !*p) return NULL;
    if (p[0] == '\\' && p[1] == '\\') {                 /* UNC: past "\\server\share\" */
        LPCWSTR q = p + 2; int k = 0;
        while (*q && k < 2) { if (*q == '\\') k++; q++; }
        return (LPWSTR)q;
    }
    if (p[0] && p[1] == ':' && p[2] == '\\') return (LPWSTR)(p + 3);
    return NULL;
}
REXAPI LPSTR WINAPI rex_PathSkipRootA(LPCSTR p)
{
    if (!p || !*p) return NULL;
    if (p[0] == '\\' && p[1] == '\\') {
        LPCSTR q = p + 2; int k = 0;
        while (*q && k < 2) { if (*q == '\\') k++; q = CharNextA(q); }
        return (LPSTR)q;
    }
    if (p[0] && p[1] == ':' && p[2] == '\\') return (LPSTR)(p + 3);
    return NULL;
}
REXAPI LPWSTR WINAPI rex_PathFindNextComponentW(LPCWSTR p)
{
    if (!p || !*p) return NULL;
    while (*p && *p != '\\') p++;
    if (*p == '\\') p++;
    return (LPWSTR)p;
}
REXAPI LPSTR WINAPI rex_PathFindNextComponentA(LPCSTR p)
{
    if (!p || !*p) return NULL;
    while (*p && *p != '\\') p = CharNextA(p);
    if (*p == '\\') p++;
    return (LPSTR)p;
}

/* ---- QISearch ------------------------------------------------------------ */
typedef struct { const GUID *piid; DWORD off; } RX_QITAB;
static const GUID IID_IUnknown36 = { 0x00000000, 0x0000, 0x0000, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
REXAPI HRESULT WINAPI rex_QISearch(void *that, const RX_QITAB *tab, REFIID riid, void **ppv)
{
    const RX_QITAB *t;
    IUnknown *u;
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (!that || !tab || !riid) return E_INVALIDARG;
    for (t = tab; t->piid; t++)
        if (!memcmp(t->piid, riid, sizeof(GUID))) break;
    if (!t->piid) {
        if (memcmp(riid, &IID_IUnknown36, sizeof(GUID))) return E_NOINTERFACE;
        t = tab;                                        /* IUnknown: the first interface of the table */
    }
    u = (IUnknown *)((BYTE *)that + t->off);
    u->lpVtbl->AddRef(u);
    *ppv = u;
    return S_OK;
}

/* ---- the memory stream --------------------------------------------------- */
typedef struct rx_ms {
    const void *vtbl;
    LONG ref;
    HGLOBAL mem;            /* the bytes (movable) */
    LONG *share;            /* clones share mem; count of streams on it */
    ULONG size;             /* logical size */
    ULONG pos;
    BOOL freeonrelease;
} RX_MS;
typedef struct { DWORD lo, hi; } RX_U64;

static HRESULT ms_grow(RX_MS *m, ULONG need)
{
    SIZE_T have = GlobalSize(m->mem);
    if (need > have) {
        SIZE_T want = need < 256 ? 256 : need + need / 2;
        HGLOBAL n = GlobalReAlloc(m->mem, want, GMEM_MOVEABLE);
        if (!n) return STG_E_MEDIUMFULL;
        m->mem = n;
    }
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE ms_QI(RX_MS *m, REFIID riid, void **ppv);
static ULONG STDMETHODCALLTYPE ms_AddRef(RX_MS *m) { return (ULONG)InterlockedIncrement(&m->ref); }
static ULONG STDMETHODCALLTYPE ms_Release(RX_MS *m)
{
    LONG r = InterlockedDecrement(&m->ref);
    if (!r) {
        if (InterlockedDecrement(m->share) == 0) {
            if (m->freeonrelease && m->mem) GlobalFree(m->mem);
            HeapFree(GetProcessHeap(), 0, m->share);
        }
        HeapFree(GetProcessHeap(), 0, m);
    }
    return (ULONG)r;
}
static HRESULT STDMETHODCALLTYPE ms_Read(RX_MS *m, void *buf, ULONG cb, ULONG *got)
{
    ULONG n = 0; BYTE *p;
    if (!buf) return STG_E_INVALIDPOINTER;
    if (m->pos < m->size) {
        n = m->size - m->pos;
        if (n > cb) n = cb;
        p = (BYTE *)GlobalLock(m->mem);
        if (!p) return E_OUTOFMEMORY;
        memcpy(buf, p + m->pos, n);
        GlobalUnlock(m->mem);
        m->pos += n;
    }
    if (got) *got = n;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE ms_Write(RX_MS *m, const void *buf, ULONG cb, ULONG *put)
{
    BYTE *p; HRESULT hr;
    if (put) *put = 0;
    if (!buf) return STG_E_INVALIDPOINTER;
    if (!cb) return S_OK;
    if (m->pos + cb < m->pos) return STG_E_MEDIUMFULL;
    if ((hr = ms_grow(m, m->pos + cb)) != S_OK) return hr;
    p = (BYTE *)GlobalLock(m->mem);
    if (!p) return E_OUTOFMEMORY;
    if (m->pos > m->size) memset(p + m->size, 0, m->pos - m->size);
    memcpy(p + m->pos, buf, cb);
    GlobalUnlock(m->mem);
    m->pos += cb;
    if (m->pos > m->size) m->size = m->pos;
    if (put) *put = cb;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE ms_Seek(RX_MS *m, LARGE_INTEGER mv, DWORD origin, ULARGE_INTEGER *np)
{
    LONGLONG base, to;
    switch (origin) {
    case 0: base = 0; break;                            /* STREAM_SEEK_SET */
    case 1: base = m->pos; break;                       /* STREAM_SEEK_CUR */
    case 2: base = m->size; break;                      /* STREAM_SEEK_END */
    default: return STG_E_INVALIDFUNCTION;
    }
    to = base + mv.QuadPart;
    if (to < 0 || to > 0xFFFFFFFFLL) return STG_E_INVALIDFUNCTION;
    m->pos = (ULONG)to;
    if (np) np->QuadPart = (ULONGLONG)m->pos;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE ms_SetSize(RX_MS *m, ULARGE_INTEGER sz)
{
    HRESULT hr; BYTE *p;
    if (sz.HighPart) return STG_E_MEDIUMFULL;
    if (sz.LowPart > m->size) {
        if ((hr = ms_grow(m, sz.LowPart)) != S_OK) return hr;
        p = (BYTE *)GlobalLock(m->mem);
        if (p) { memset(p + m->size, 0, sz.LowPart - m->size); GlobalUnlock(m->mem); }
    }
    m->size = sz.LowPart;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE ms_CopyTo(RX_MS *m, IStream *to, ULARGE_INTEGER cb, ULARGE_INTEGER *rd, ULARGE_INTEGER *wr)
{
    ULONGLONG left = cb.QuadPart, r = 0, w = 0; BYTE buf[4096]; HRESULT hr = S_OK;
    if (!to) return STG_E_INVALIDPOINTER;
    while (left) {
        ULONG n = left > sizeof buf ? (ULONG)sizeof buf : (ULONG)left, got = 0, put = 0;
        ms_Read(m, buf, n, &got);
        if (!got) break;
        r += got;
        hr = to->lpVtbl->Write(to, buf, got, &put);
        w += put;
        if (FAILED(hr) || put < got) break;
        left -= got;
    }
    if (rd) rd->QuadPart = r;
    if (wr) wr->QuadPart = w;
    return FAILED(hr) ? hr : S_OK;
}
static HRESULT STDMETHODCALLTYPE ms_Commit(RX_MS *m, DWORD fl) { (void)m; (void)fl; return S_OK; }
static HRESULT STDMETHODCALLTYPE ms_Revert(RX_MS *m) { (void)m; return S_OK; }
static HRESULT STDMETHODCALLTYPE ms_Lock(RX_MS *m, ULARGE_INTEGER o, ULARGE_INTEGER c, DWORD t)
{ (void)m; (void)o; (void)c; (void)t; return STG_E_INVALIDFUNCTION; }
static HRESULT STDMETHODCALLTYPE ms_Stat(RX_MS *m, STATSTG *st, DWORD fl)
{
    if (!st) return STG_E_INVALIDPOINTER;
    memset(st, 0, sizeof *st);
    (void)fl;
    st->type = 2;                                       /* STGTY_STREAM */
    st->cbSize.QuadPart = m->size;
    st->grfMode = STGM_READWRITE;
    return S_OK;
}
static RX_MS *ms_new(HGLOBAL mem, ULONG size, BOOL freeit, LONG *share);
static HRESULT STDMETHODCALLTYPE ms_Clone(RX_MS *m, IStream **out)
{
    RX_MS *c;
    if (!out) return STG_E_INVALIDPOINTER;
    c = ms_new(m->mem, m->size, m->freeonrelease, m->share);
    if (!c) { *out = NULL; return E_OUTOFMEMORY; }
    c->pos = m->pos;
    *out = (IStream *)c;
    return S_OK;
}
static const void *g_msvt[] = {
    (void *)ms_QI, (void *)ms_AddRef, (void *)ms_Release, (void *)ms_Read, (void *)ms_Write,
    (void *)ms_Seek, (void *)ms_SetSize, (void *)ms_CopyTo, (void *)ms_Commit, (void *)ms_Revert,
    (void *)ms_Lock, (void *)ms_Lock, (void *)ms_Stat, (void *)ms_Clone
};
static const GUID IID_ISequentialStream36 = { 0x0c733a30, 0x2a1c, 0x11ce, { 0xad, 0xe5, 0x00, 0xaa, 0x00, 0x44, 0x77, 0x3d } };
static const GUID IID_IStream36 = { 0x0000000c, 0x0000, 0x0000, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static HRESULT STDMETHODCALLTYPE ms_QI(RX_MS *m, REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    if (!memcmp(riid, &IID_IUnknown36, sizeof(GUID)) || !memcmp(riid, &IID_IStream36, sizeof(GUID)) ||
        !memcmp(riid, &IID_ISequentialStream36, sizeof(GUID))) {
        ms_AddRef(m); *ppv = m; return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}
static RX_MS *ms_new(HGLOBAL mem, ULONG size, BOOL freeit, LONG *share)
{
    RX_MS *m = (RX_MS *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *m);
    if (!m) return NULL;
    if (!share) {
        share = (LONG *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(LONG));
        if (!share) { HeapFree(GetProcessHeap(), 0, m); return NULL; }
    }
    InterlockedIncrement(share);
    m->vtbl = g_msvt; m->ref = 1; m->mem = mem; m->size = size; m->freeonrelease = freeit; m->share = share;
    return m;
}

REXAPI HRESULT WINAPI rex_CreateStreamOnHGlobal(HGLOBAL mem, BOOL freeit, IStream **out)
{
    typedef HRESULT (WINAPI *P)(HGLOBAL, BOOL, IStream **);
    HMODULE o = GetModuleHandleA("OLE32.DLL"), self = GetModuleHandleA("REXSHIM.DLL");
    P f = o && o != self ? (P)GetProcAddress(o, "CreateStreamOnHGlobal") : NULL;
    RX_MS *m;
    if (f) return f(mem, freeit, out);
    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!mem) { mem = GlobalAlloc(GMEM_MOVEABLE | GMEM_NODISCARD, 0); if (!mem) return E_OUTOFMEMORY; }
    m = ms_new(mem, (ULONG)GlobalSize(mem), freeit, NULL);
    if (!m) return E_OUTOFMEMORY;
    *out = (IStream *)m;
    return S_OK;
}
REXAPI HRESULT WINAPI rex_GetHGlobalFromStream(IStream *s, HGLOBAL *mem)
{
    typedef HRESULT (WINAPI *P)(IStream *, HGLOBAL *);
    HMODULE o = GetModuleHandleA("OLE32.DLL"), self = GetModuleHandleA("REXSHIM.DLL");
    P f = o && o != self ? (P)GetProcAddress(o, "GetHGlobalFromStream") : NULL;
    if (!mem) return E_INVALIDARG;
    *mem = NULL;
    if (s && ((RX_MS *)s)->vtbl == g_msvt) { *mem = ((RX_MS *)s)->mem; return S_OK; }
    if (f) return f(s, mem);
    return E_INVALIDARG;
}
REXAPI IStream *WINAPI rex_SHCreateMemStream(const BYTE *init, UINT cb)
{
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, cb ? cb : 1);
    RX_MS *m; BYTE *p;
    if (!mem) return NULL;
    if (init && cb) { p = (BYTE *)GlobalLock(mem); if (p) { memcpy(p, init, cb); GlobalUnlock(mem); } }
    m = ms_new(mem, init ? cb : 0, TRUE, NULL);
    if (!m) { GlobalFree(mem); return NULL; }
    return (IStream *)m;
}
