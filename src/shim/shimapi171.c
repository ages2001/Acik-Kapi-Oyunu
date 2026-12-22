/*
 * shimapi171.c - RetroExtender shim, batch 171: what the programs of Office
 *                2007 ask of DLLs the older systems lack
 * by ages2001
 *
 * What can be done with the means of the system is done: the icon of a kind
 * of file (SHELL32), the default printer, the domain or workgroup of the
 * computer, service principal names, memory of ACTIVEDS and SNMPAPI.  What
 * needs a service that is not there says so with the error the function
 * documents: directory services, dial-up networking's dialogs, embedding of
 * fonts, tracing, protected system files.
 *
 * A program is bound to a function here only where the system lacks it.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

#ifndef REXAPI
#define REXAPI
#endif

#define HR171(e)  ((HRESULT)(0x80070000UL | (e)))
#define NOTIMPL171 ((HRESULT)0x80004001L)
#define POINTER171 ((HRESULT)0x80004003L)
#define NOIFACE171 ((HRESULT)0x80004002L)
#define NOMEM171   ((HRESULT)0x8007000EL)

typedef struct { HICON hIcon; int iIcon; DWORD dwAttributes; WCHAR szDisplayName[MAX_PATH]; WCHAR szTypeName[80]; } SFI171;
REXAPI DWORD_PTR WINAPI rex_SHGetFileInfoW(LPCWSTR p, DWORD attr, SFI171 *sfi, UINT cb, UINT fl);
REXAPI UINT WINAPI rex_ExtractIconExW(LPCWSTR file, int idx, HICON *large, HICON *sm, UINT n);
REXAPI HRESULT WINAPI rex_SHCreateItemFromParsingName(LPCWSTR path, void *bc, const GUID *iid, void **out);
BOOL WINAPI rex_SHGetPathFromIDListW(const BYTE *p, LPWSTR out);

static void *get171(DWORD n) { return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n); }
static void put171(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
static WCHAR *wide171(const char *a)
{
    int n; WCHAR *w;
    if (!a) return NULL;
    n = MultiByteToWideChar(CP_ACP, 0, a, -1, NULL, 0); w = (WCHAR *)get171((n + 1) * sizeof(WCHAR));
    if (w) MultiByteToWideChar(CP_ACP, 0, a, -1, w, n);
    return w;
}
static int len171(const WCHAR *w) { int n = 0; while (w && w[n]) n++; return n; }

/* ======================================================================== */
/*  SHELL32: the icon of a file by its name and attributes alone             */
/* ======================================================================== */
static const GUID IID_U171  = { 0x00000000, 0, 0, { 0xC0,0,0,0,0,0,0,0x46 } };
static const GUID IID_XW171 = { 0x000214FA, 0, 0, { 0xC0,0,0,0,0,0,0,0x46 } };       /* IExtractIconW */
static const GUID IID_XA171 = { 0x000214EB, 0, 0, { 0xC0,0,0,0,0,0,0,0x46 } };       /* IExtractIconA */
typedef struct { void *const *w; void *const *a; LONG ref; DWORD attr; WCHAR path[MAX_PATH]; } XI171;
#define FROMA171(p) ((XI171 *)((BYTE *)(p) - offsetof(XI171, a)))
#ifndef offsetof
#define offsetof(t, m) ((size_t)&((t *)0)->m)
#endif
#define USEATTR171  0x10
#define ICONLOC171  0x1000
#define ICON171     0x100
#define SMALL171    0x1
#define OPEN171     0x2

static HRESULT WINAPI xi_qi(XI171 *t, const GUID *iid, void **out)
{
    if (!out) return POINTER171;
    *out = !memcmp(iid, &IID_XA171, 16) ? (void *)&t->a : !memcmp(iid, &IID_XW171, 16) || !memcmp(iid, &IID_U171, 16) ? (void *)t : NULL;
    if (!*out) return NOIFACE171;
    InterlockedIncrement(&t->ref);
    return S_OK;
}
static ULONG WINAPI xi_add(XI171 *t) { InterlockedIncrement(&t->ref); return (ULONG)t->ref; }
static ULONG WINAPI xi_rel(XI171 *t) { LONG n = t->ref - 1; if (!InterlockedDecrement(&t->ref)) { put171(t); return 0; } return (ULONG)(n > 0 ? n : 1); }
static HRESULT WINAPI xi_loc(XI171 *t, UINT fl, LPWSTR file, UINT cch, int *idx, UINT *out)
{
    SFI171 s; int n;
    if (!file || !cch || !idx || !out) return POINTER171;
    memset(&s, 0, sizeof s);
    if (rex_SHGetFileInfoW(t->path, t->attr, &s, sizeof s, USEATTR171 | ICONLOC171 | (fl & 1 /* GIL_OPENICON */ ? OPEN171 : 0)) &&
        (n = len171(s.szDisplayName)) > 0 && (UINT)n < cch) {
        memcpy(file, s.szDisplayName, (n + 1) * sizeof(WCHAR)); *idx = s.iIcon; *out = 4;               /* GIL_PERCLASS */
        return S_OK;
    }
    file[0] = '*'; file[cch > 1 ? 1 : 0] = 0; *idx = (int)t->attr; *out = 4 | 8;                         /* GIL_NOTFILENAME: ask Extract */
    return S_OK;
}
static HRESULT WINAPI xi_ext(XI171 *t, LPCWSTR file, UINT idx, HICON *large, HICON *sml, UINT size)
{
    SFI171 s; (void)size;
    if (large) *large = NULL;
    if (sml) *sml = NULL;
    if (file && file[0] && file[0] != '*') {
        UINT n = rex_ExtractIconExW(file, (int)idx, large, sml, 1);
        if (n && n != 0xFFFFFFFFUL && (!large || *large) && (!sml || *sml)) return S_OK;
    }
    if (large && !*large) { memset(&s, 0, sizeof s); if (rex_SHGetFileInfoW(t->path, t->attr, &s, sizeof s, USEATTR171 | ICON171)) *large = s.hIcon; }
    if (sml && !*sml) { memset(&s, 0, sizeof s); if (rex_SHGetFileInfoW(t->path, t->attr, &s, sizeof s, USEATTR171 | ICON171 | SMALL171)) *sml = s.hIcon; }
    return (large && !*large) || (sml && !*sml) ? S_FALSE : S_OK;
}
static HRESULT WINAPI xa_qi(void *p, const GUID *iid, void **out) { return xi_qi(FROMA171(p), iid, out); }
static ULONG WINAPI xa_add(void *p) { return xi_add(FROMA171(p)); }
static ULONG WINAPI xa_rel(void *p) { return xi_rel(FROMA171(p)); }
static HRESULT WINAPI xa_loc(void *p, UINT fl, LPSTR file, UINT cch, int *idx, UINT *out)
{
    WCHAR w[MAX_PATH]; HRESULT hr;
    if (!file || !cch) return POINTER171;
    hr = xi_loc(FROMA171(p), fl, w, MAX_PATH, idx, out);
    if (hr == S_OK && !WideCharToMultiByte(CP_ACP, 0, w, -1, file, (int)cch, NULL, NULL)) return HR171(ERROR_INSUFFICIENT_BUFFER);
    return hr;
}
static HRESULT WINAPI xa_ext(void *p, LPCSTR file, UINT idx, HICON *large, HICON *sml, UINT size)
{
    WCHAR w[MAX_PATH]; w[0] = 0;
    if (file) MultiByteToWideChar(CP_ACP, 0, file, -1, w, MAX_PATH);
    return xi_ext(FROMA171(p), w, idx, large, sml, size);
}
static void *const xw171[] = { (void *)xi_qi, (void *)xi_add, (void *)xi_rel, (void *)xi_loc, (void *)xi_ext };
static void *const xa171[] = { (void *)xa_qi, (void *)xa_add, (void *)xa_rel, (void *)xa_loc, (void *)xa_ext };

REXAPI HRESULT WINAPI rex_SHCreateFileExtractIconW(LPCWSTR file, DWORD attr, const GUID *iid, void **out)
{
    XI171 *t; HRESULT hr; int n = len171(file);
    if (!out) return POINTER171;
    *out = NULL;
    if (!file || !iid || n >= MAX_PATH) return HR171(ERROR_INVALID_PARAMETER);
    t = (XI171 *)get171(sizeof *t);
    if (!t) return NOMEM171;
    t->w = xw171; t->a = xa171; t->ref = 1; t->attr = attr; memcpy(t->path, file, (n + 1) * sizeof(WCHAR));
    hr = xi_qi(t, iid, out);
    xi_rel(t);
    return hr;
}

/* An IShellItem from item id lists: the folder's list and the item's below it,
 * or one whole list.  Items with a path only (REXSHIM's IShellItem is one). */
REXAPI HRESULT WINAPI rex_SHCreateShellItem(const BYTE *parent, void *folder, const BYTE *item, void **out)
{
    static const GUID SI = { 0x43826D1E, 0xE718, 0x42EE, { 0xBC,0x55,0xA1,0xE2,0x61,0xC3,0x7B,0xFE } };
    static const GUID PF2 = { 0x1AC3D9F0, 0x175C, 0x11D1, { 0x95,0xBE,0x00,0x60,0x97,0x97,0xEA,0x4F } };
    WCHAR path[MAX_PATH]; BYTE *all = NULL, *own = NULL; const BYTE *p; DWORD a = 0, b = 0; HRESULT hr = S_OK;
    if (!out) return POINTER171;
    *out = NULL;
    if (!item) return HR171(ERROR_INVALID_PARAMETER);
    if (!parent && folder) {                              /* the folder knows its own list: IPersistFolder2::GetCurFolder */
        void *pf = NULL;
        hr = (*(HRESULT (WINAPI ***)(void *, const GUID *, void **))folder)[0](folder, &PF2, &pf);
        if (hr != S_OK || !pf) return HR171(ERROR_INVALID_PARAMETER);
        hr = (*(HRESULT (WINAPI ***)(void *, BYTE **))pf)[5](pf, &own);
        (*(ULONG (WINAPI ***)(void *))pf)[2](pf);
        if (hr != S_OK || !own) return HR171(ERROR_INVALID_PARAMETER);
        parent = own;
    }
    for (p = parent; p && *(const WORD *)p; p += *(const WORD *)p) a += *(const WORD *)p;
    for (p = item; *(const WORD *)p; p += *(const WORD *)p) b += *(const WORD *)p;
    all = (BYTE *)get171(a + b + 2);
    if (!all) hr = NOMEM171;
    else {
        if (a) memcpy(all, parent, a);
        memcpy(all + a, item, b);
        hr = rex_SHGetPathFromIDListW(all, path) && path[0] ? rex_SHCreateItemFromParsingName(path, NULL, &SI, out) : NOTIMPL171;
        put171(all);
    }
    if (own) { FARPROC f = GetProcAddress(GetModuleHandleA("OLE32.DLL") ? GetModuleHandleA("OLE32.DLL") : GetModuleHandleA("REXSHIM.DLL"), "CoTaskMemFree"); if (f) ((void (WINAPI *)(void *))f)(own); }
    return hr;
}

/* ======================================================================== */
/*  WINSPOOL: the default printer (Windows 2000), kept in [windows] device=  */
/* ======================================================================== */
REXAPI BOOL WINAPI rex_SetDefaultPrinterA(LPCSTR name)
{
    char first[2 * MAX_PATH], val[MAX_PATH], dev[3 * MAX_PATH]; DWORD_PTR r = 0;
    if (!name || !*name) {                                /* keep the present one, or take the first there is */
        if (GetProfileStringA("windows", "device", "", val, sizeof val) && val[0] && val[0] != ',') return TRUE;
        memset(first, 0, sizeof first);
        if (!GetProfileStringA("devices", NULL, "", first, sizeof first - 2) || !first[0]) { SetLastError(1801 /* ERROR_INVALID_PRINTER_NAME */); return FALSE; }
        name = first;
    }
    if (lstrlenA(name) >= MAX_PATH || !GetProfileStringA("devices", name, "", val, sizeof val) || !val[0]) { SetLastError(1801); return FALSE; }
    wsprintfA(dev, "%s,%s", name, val);
    if (!WriteProfileStringA("windows", "device", dev)) return FALSE;
    SendMessageTimeoutA(HWND_BROADCAST, WM_WININICHANGE, 0, (LPARAM)(LPCSTR)"windows", 0, 1000, (void *)&r);
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetDefaultPrinterW(LPCWSTR name)
{
    char a[2 * MAX_PATH];
    a[0] = 0;
    if (name && *name && !WideCharToMultiByte(CP_ACP, 0, name, -1, a, sizeof a, NULL, NULL)) return FALSE;
    return rex_SetDefaultPrinterA(a);
}

/* ======================================================================== */
/*  T2EMBED: fonts inside documents.  Nothing here packs or unpacks one; the */
/*  rights a font gives are read from the font.                              */
/* ======================================================================== */
#define T2_NONE        0x0000
#define T2_NOTIMPL     0x0001
#define T2_HDC         0x0006
#define T2_NOTTRUETYPE 0x000A
#define T2_FACENAME    0x0113
#define T2_PERMISSIONS 0x0117
#define T2_PBENABLED   0x0118
REXAPI LONG WINAPI rex_TTGetEmbeddingType(HDC dc, ULONG *status)
{
    OUTLINETEXTMETRICA *o; UINT n, fs;
    if (!dc) return T2_HDC;
    if (!status) return T2_PERMISSIONS;
    n = GetOutlineTextMetricsA(dc, 0, NULL);
    if (!n) return T2_NOTTRUETYPE;
    o = (OUTLINETEXTMETRICA *)get171(n + 16);
    if (!o) return 0x0007;                                /* E_NOFREEMEMORY */
    o->otmSize = n;
    if (!GetOutlineTextMetricsA(dc, n, o)) { put171(o); return 0x000C; }          /* E_ERRORACCESSINGFONTDATA */
    fs = o->otmfsType; put171(o);
    *status = (fs & 8) ? 2 /* EDITABLE */ : (fs & 4) ? 1 /* PREVIEWPRINT */ : (fs & 2) ? 4 /* NOEMBEDDING */ : 3 /* INSTALLABLE */;
    return T2_NONE;
}
REXAPI LONG WINAPI rex_TTIsEmbeddingEnabled(HDC dc, BOOL *on)
{ if (!dc) return T2_HDC; if (!on) return T2_PBENABLED; *on = FALSE; return T2_NONE; }
REXAPI LONG WINAPI rex_TTIsEmbeddingEnabledForFacename(LPCSTR face, BOOL *on)
{ if (!face || !*face) return T2_FACENAME; if (!on) return T2_PBENABLED; *on = FALSE; return T2_NONE; }
REXAPI LONG WINAPI rex_TTEnableEmbeddingForFacename(LPCSTR face, BOOL on) { (void)face; (void)on; return T2_NOTIMPL; }
REXAPI LONG WINAPI rex_TTEmbedFont(HDC dc, ULONG fl, ULONG cs, ULONG *priv, ULONG *status, void *wr, void *st, USHORT *set, USHORT n, USHORT lang, void *info)
{ (void)dc; (void)fl; (void)cs; (void)priv; (void)status; (void)wr; (void)st; (void)set; (void)n; (void)lang; (void)info; return T2_NOTIMPL; }
REXAPI LONG WINAPI rex_TTEmbedFontEx(HDC dc, ULONG fl, ULONG cs, ULONG *priv, ULONG *status, void *wr, void *st, ULONG *set, USHORT n, USHORT lang, void *info)
{ (void)dc; (void)fl; (void)cs; (void)priv; (void)status; (void)wr; (void)st; (void)set; (void)n; (void)lang; (void)info; return T2_NOTIMPL; }
REXAPI LONG WINAPI rex_TTEmbedFontFromFileA(HDC dc, LPCSTR file, USHORT ttc, ULONG fl, ULONG cs, ULONG *priv, ULONG *status, void *wr, void *st, USHORT *set, USHORT n, USHORT lang, void *info)
{ (void)dc; (void)file; (void)ttc; (void)fl; (void)cs; (void)priv; (void)status; (void)wr; (void)st; (void)set; (void)n; (void)lang; (void)info; return T2_NOTIMPL; }
REXAPI LONG WINAPI rex_TTLoadEmbeddedFont(HANDLE *h, ULONG fl, ULONG *priv, ULONG want, ULONG *status, void *rd, void *st, LPWSTR winname, LPSTR macname, void *info)
{ (void)fl; (void)priv; (void)want; (void)status; (void)rd; (void)st; (void)winname; (void)macname; (void)info; if (h) *h = NULL; return T2_NOTIMPL; }
REXAPI LONG WINAPI rex_TTDeleteEmbeddedFont(HANDLE h, ULONG fl, ULONG *status) { (void)h; (void)fl; (void)status; return T2_NOTIMPL; }
REXAPI LONG WINAPI rex_TTGetEmbeddedFontInfo(ULONG fl, ULONG *priv, ULONG want, ULONG *status, void *rd, void *st, void *info)
{ (void)fl; (void)priv; (void)want; (void)status; (void)rd; (void)st; (void)info; return T2_NOTIMPL; }

/* ======================================================================== */
/*  Directory services: none here.  A Windows NT domain is found.            */
/* ======================================================================== */
static FARPROC net171(const char *n) { HMODULE m = GetModuleHandleA("NETAPI32.DLL"); if (!m) m = LoadLibraryA("NETAPI32.DLL"); return m ? GetProcAddress(m, n) : NULL; }
/* memory NetApiBufferFree takes: the system's, else the process heap (shimapi10.c) */
static void *nbuf171(DWORD n)
{
    typedef DWORD (WINAPI *P)(DWORD, void **); P f = net171("NetApiBufferFree") ? (P)net171("NetApiBufferAllocate") : NULL; void *p = NULL;
    if (!net171("NetApiBufferFree")) return get171(n);
    if (!f || f(n, &p)) return NULL;
    if (p) memset(p, 0, n);
    return p;
}

REXAPI DWORD WINAPI rex_DsMakeSpnW(LPCWSTR cls, LPCWSTR name, LPCWSTR inst, USHORT port, LPCWSTR ref, DWORD *len, LPWSTR spn)
{
    WCHAR num[12]; int c, i, n, need, dots = 0, other = 0;
    if (!cls || !name || !len || (*len && !spn)) return ERROR_INVALID_PARAMETER;
    c = len171(cls); i = inst ? len171(inst) : len171(name); n = len171(name); num[0] = 0;
    if (port) wsprintfW(num, L":%u", (UINT)port);
    /* class/host[:port][/name]: the host is the instance's, or the name itself then */
    need = c + 1 + i + len171(num) + (inst ? 1 + n : 0) + 1;
    if (ref) {                                            /* the referring host counts when the name is an address of IP 4 */
        const WCHAR *p; for (p = name; *p; p++) if (*p == '.') dots++; else if (*p < '0' || *p > '9') other = 1;
        if (dots == 3 && !other) need += 1 + len171(ref); else ref = NULL;
    }
    if (*len < (DWORD)need) { *len = need; return ERROR_BUFFER_OVERFLOW; }
    *len = need;
    lstrcpyW(spn, cls); spn[c] = '/'; lstrcpyW(spn + c + 1, inst ? inst : name); lstrcatW(spn, num);
    if (inst) { lstrcatW(spn, L"/"); lstrcatW(spn, name); }
    if (ref) { lstrcatW(spn, L"/"); lstrcatW(spn, ref); }
    return ERROR_SUCCESS;
}
REXAPI DWORD WINAPI rex_DsMakeSpnA(LPCSTR cls, LPCSTR name, LPCSTR inst, USHORT port, LPCSTR ref, DWORD *len, LPSTR spn)
{
    WCHAR *c = wide171(cls), *n = wide171(name), *i = wide171(inst), *r = wide171(ref), *s; DWORD k = 0, e, a;
    if (!len) e = ERROR_INVALID_PARAMETER;
    else if ((e = rex_DsMakeSpnW(c, n, i, port, r, &k, NULL)) == ERROR_BUFFER_OVERFLOW) {
        s = (WCHAR *)get171(k * sizeof(WCHAR));
        if (!s) e = ERROR_NOT_ENOUGH_MEMORY;
        else if ((e = rex_DsMakeSpnW(c, n, i, port, r, &k, s)) == 0) {
            a = (DWORD)WideCharToMultiByte(CP_ACP, 0, s, -1, NULL, 0, NULL, NULL);
            if (a > *len || !spn) e = ERROR_BUFFER_OVERFLOW; else WideCharToMultiByte(CP_ACP, 0, s, -1, spn, (int)*len, NULL, NULL);
            *len = a;
        }
        put171(s);
    }
    put171(c); put171(n); put171(i); put171(r);
    return e;
}
#define NODOMAIN171 1355                                  /* ERROR_NO_SUCH_DOMAIN */
#define DS2_171(name, d, u) REXAPI DWORD WINAPI rex_##name##W d { u return NODOMAIN171; } REXAPI DWORD WINAPI rex_##name##A d { u return NODOMAIN171; }
DS2_171(DsBind, (const void *dc, const void *dom, HANDLE *h), (void)dc; (void)dom; if (h) *h = NULL;)
DS2_171(DsBindWithCred, (const void *dc, const void *dom, void *cr, HANDLE *h), (void)dc; (void)dom; (void)cr; if (h) *h = NULL;)
DS2_171(DsUnBind, (HANDLE *h), if (h) *h = NULL;)
DS2_171(DsCrackNames, (HANDLE h, DWORD fl, DWORD in, DWORD out, DWORD n, const void *names, void **res), (void)h; (void)fl; (void)in; (void)out; (void)n; (void)names; if (res) *res = NULL;)
DS2_171(DsServerRegisterSpn, (DWORD op, const void *cls, const void *user), (void)op; (void)cls; (void)user;)
REXAPI void WINAPI rex_DsFreeNameResultW(void *p) { (void)p; }
REXAPI void WINAPI rex_DsFreeNameResultA(void *p) { (void)p; }

typedef struct { DWORD platform; LPWSTR computer, langroup; DWORD major, minor; } WKSTA171;                            /* WKSTA_INFO_100 */
typedef struct { ULONG len; HANDLE root; void *name; ULONG attr; void *sd, *qos; } LSAOA171;                              /* LSA_OBJECT_ATTRIBUTES */
typedef struct { USHORT len, max; LPWSTR buf; PSID sid; } LSAPD171;                                                       /* POLICY_PRIMARY_DOMAIN_INFO */
/* NETAPI32: a domain controller of Windows NT, as Windows 2000 describes one */
typedef struct { void *dc, *addr; ULONG kind; GUID guid; void *dom, *forest; ULONG flags; void *dcsite, *mysite; } DCI171;
static DWORD dc171(const WCHAR *computer, const WCHAR *dom, int wide, void **out)
{
    typedef DWORD (WINAPI *P)(LPCWSTR, LPCWSTR, LPBYTE *); typedef DWORD (WINAPI *PF)(void *);
    P f = (P)net171("NetGetDCName"); PF fr = (PF)net171("NetApiBufferFree"); WCHAR *w = NULL, d[260]; DCI171 *r; int a, b, k = wide ? 2 : 1; DWORD e; BYTE *p;
    if (!out) return ERROR_INVALID_PARAMETER;
    *out = NULL;
    if (!f || (e = f(computer, dom, (LPBYTE *)&w)) != 0 || !w) return NODOMAIN171;
    d[0] = 0;
    if (dom && len171(dom) < 256) lstrcpyW(d, dom);
    else {                                                /* the computer's own */
        typedef DWORD (WINAPI *PW)(LPWSTR, DWORD, LPBYTE *); PW g = (PW)net171("NetWkstaGetInfo"); WKSTA171 *i = NULL;
        if (g && !g(NULL, 100, (LPBYTE *)&i) && i) { if (i->langroup && len171(i->langroup) < 256) lstrcpyW(d, i->langroup); if (fr) fr(i); }
    }
    a = (len171(w) + 1) * 2; b = (len171(d) + 1) * 2;
    r = (DCI171 *)nbuf171(sizeof *r + 2 * a + b);
    if (r) {
        p = (BYTE *)(r + 1); r->dc = p; r->addr = p + a; r->dom = p + 2 * a; r->kind = 2 /* DS_NETBIOS_ADDRESS */; r->flags = 1 | 0x100 /* DS_PDC_FLAG, DS_WRITABLE_FLAG */;
        if (k == 2) { memcpy(r->dc, w, a); memcpy(r->addr, w, a); memcpy(r->dom, d, b); }
        else { WideCharToMultiByte(CP_ACP, 0, w, -1, (char *)r->dc, a, NULL, NULL); WideCharToMultiByte(CP_ACP, 0, w, -1, (char *)r->addr, a, NULL, NULL); WideCharToMultiByte(CP_ACP, 0, d, -1, (char *)r->dom, b, NULL, NULL); }
        *out = r;
    }
    if (fr) fr(w);
    return r ? 0 : ERROR_NOT_ENOUGH_MEMORY;
}
REXAPI DWORD WINAPI rex_DsGetDcNameW(LPCWSTR computer, LPCWSTR dom, const GUID *g, LPCWSTR site, ULONG fl, void **out) { (void)g; (void)site; (void)fl; return dc171(computer, dom, 1, out); }
REXAPI DWORD WINAPI rex_DsGetDcNameA(LPCSTR computer, LPCSTR dom, const GUID *g, LPCSTR site, ULONG fl, void **out)
{ WCHAR *c = wide171(computer), *d = wide171(dom); DWORD e = dc171(c, d, 0, out); (void)g; (void)site; (void)fl; put171(c); put171(d); return e; }
REXAPI DWORD WINAPI rex_DsGetSiteNameW(LPCWSTR computer, LPWSTR *site) { (void)computer; if (site) *site = NULL; return 1919; /* ERROR_NO_SITENAME */ }
REXAPI DWORD WINAPI rex_DsGetSiteNameA(LPCSTR computer, LPSTR *site) { (void)computer; if (site) *site = NULL; return 1919; }

/* NetGetJoinInformation (Windows 2000): the computer's domain or workgroup.  A
 * domain is one when the local security authority has a SID for it. */
REXAPI DWORD WINAPI rex_NetGetJoinInformation(LPCWSTR server, LPWSTR *name, int *status)
{
    typedef LONG (WINAPI *PO)(void *, void *, DWORD, HANDLE *); typedef LONG (WINAPI *PQ)(HANDLE, int, void **); typedef LONG (WINAPI *P1)(void *);
    HMODULE m = GetModuleHandleA("ADVAPI32.DLL"); PO o; PQ q; P1 fr, cl; WCHAR w[260]; int st = 2 /* NetSetupWorkgroupName */; LSAOA171 attr; HANDLE h = NULL; LSAPD171 *inf = NULL;
    if (!name || !status) return ERROR_INVALID_PARAMETER;
    *name = NULL; *status = 0; w[0] = 0;
    if (server && *server) return ERROR_NOT_SUPPORTED;                     /* (another computer's) */
    if (!(GetVersion() & 0x80000000UL)) {
        o = (PO)GetProcAddress(m, "LsaOpenPolicy"); q = (PQ)GetProcAddress(m, "LsaQueryInformationPolicy"); fr = (P1)GetProcAddress(m, "LsaFreeMemory"); cl = (P1)GetProcAddress(m, "LsaClose");
        memset(&attr, 0, sizeof attr); attr.len = sizeof attr;
        if (o && q && fr && cl && o(NULL, &attr, 1 /* POLICY_VIEW_LOCAL_INFORMATION */, &h) >= 0) {
            if (q(h, 3 /* PolicyPrimaryDomainInformation */, (void **)&inf) >= 0 && inf) {
                int n = inf->len / 2; if (n > 255) n = 255;
                if (inf->buf) memcpy(w, inf->buf, n * sizeof(WCHAR)); else n = 0;
                w[n] = 0; if (inf->sid) st = 3;            /* NetSetupDomainName */
                fr(inf);
            }
            cl(h);
        }
    } else {
        HKEY k; char a[64]; DWORD n = sizeof a; a[0] = 0;
        if (!RegOpenKeyExA(HKEY_LOCAL_MACHINE, "System\\CurrentControlSet\\Services\\VxD\\VNETSUP", 0, KEY_READ, &k)) {
            if (RegQueryValueExA(k, "Workgroup", NULL, NULL, (BYTE *)a, &n)) a[0] = 0;
            RegCloseKey(k);
        }
        MultiByteToWideChar(CP_ACP, 0, a, -1, w, 64);
    }
    if (!w[0]) st = 1;                                    /* NetSetupUnjoined */
    *name = (LPWSTR)nbuf171((len171(w) + 1) * sizeof(WCHAR));
    if (!*name) return ERROR_NOT_ENOUGH_MEMORY;
    lstrcpyW(*name, w); *status = st;
    return 0;
}

/* ======================================================================== */
/*  RASDLG: the dialogs of dial-up networking.  FALSE, and why in dwError    */
/* ======================================================================== */
#ifdef _WIN64
#define P171 4                                            /* (one pointer more or larger before it; packed to 4) */
#else
#define P171 0
#endif
static BOOL dlg171(void *i, int at) { if (i && *(DWORD *)i >= (DWORD)at + 4) *(DWORD *)((BYTE *)i + at) = ERROR_CALL_NOT_IMPLEMENTED; SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
REXAPI BOOL WINAPI rex_RasDialDlgW(LPWSTR book, LPWSTR entry, LPWSTR phone, void *i) { (void)book; (void)entry; (void)phone; return dlg171(i, 24 + P171); }
REXAPI BOOL WINAPI rex_RasDialDlgA(LPSTR book, LPSTR entry, LPSTR phone, void *i) { (void)book; (void)entry; (void)phone; return dlg171(i, 24 + P171); }
REXAPI BOOL WINAPI rex_RasPhonebookDlgW(LPWSTR book, LPWSTR entry, void *i) { (void)book; (void)entry; return dlg171(i, 28 + 3 * P171); }
REXAPI BOOL WINAPI rex_RasPhonebookDlgA(LPSTR book, LPSTR entry, void *i) { (void)book; (void)entry; return dlg171(i, 28 + 3 * P171); }
REXAPI BOOL WINAPI rex_RasEntryDlgW(LPWSTR book, LPWSTR entry, void *i) { (void)book; (void)entry; return dlg171(i, 536 + P171); }
REXAPI BOOL WINAPI rex_RasEntryDlgA(LPSTR book, LPSTR entry, void *i) { (void)book; (void)entry; return dlg171(i, 280 + P171); }

/* ======================================================================== */
/*  RTUTILS: tracing of the network services.  No client can be registered   */
/* ======================================================================== */
REXAPI DWORD WINAPI rex_TraceRegisterExW(LPCWSTR n, DWORD fl) { (void)n; (void)fl; return 0xFFFFFFFFUL; }            /* INVALID_TRACEID */
REXAPI DWORD WINAPI rex_TraceRegisterExA(LPCSTR n, DWORD fl) { (void)n; (void)fl; return 0xFFFFFFFFUL; }
REXAPI DWORD WINAPI rex_TraceDeregisterW(DWORD id) { (void)id; return ERROR_INVALID_HANDLE; }
REXAPI DWORD WINAPI rex_TraceDeregisterA(DWORD id) { (void)id; return ERROR_INVALID_HANDLE; }
REXAPI DWORD WINAPI rex_TraceDeregisterExW(DWORD id, DWORD fl) { (void)id; (void)fl; return ERROR_INVALID_HANDLE; }
REXAPI DWORD WINAPI rex_TraceDeregisterExA(DWORD id, DWORD fl) { (void)id; (void)fl; return ERROR_INVALID_HANDLE; }
REXAPI DWORD WINAPI rex_TraceGetConsoleW(DWORD id, HANDLE *h) { (void)id; if (h) *h = NULL; return ERROR_INVALID_HANDLE; }
REXAPI DWORD WINAPI rex_TraceGetConsoleA(DWORD id, HANDLE *h) { (void)id; if (h) *h = NULL; return ERROR_INVALID_HANDLE; }
REXAPI DWORD __cdecl rex_TracePrintfW(DWORD id, LPCWSTR f, ...) { (void)id; (void)f; return 0; }                     /* characters written */
REXAPI DWORD __cdecl rex_TracePrintfA(DWORD id, LPCSTR f, ...) { (void)id; (void)f; return 0; }
REXAPI DWORD __cdecl rex_TracePrintfExW(DWORD id, DWORD fl, LPCWSTR f, ...) { (void)id; (void)fl; (void)f; return 0; }
REXAPI DWORD __cdecl rex_TracePrintfExA(DWORD id, DWORD fl, LPCSTR f, ...) { (void)id; (void)fl; (void)f; return 0; }
REXAPI DWORD WINAPI rex_TraceVprintfExW(DWORD id, DWORD fl, LPCWSTR f, void *v) { (void)id; (void)fl; (void)f; (void)v; return 0; }
REXAPI DWORD WINAPI rex_TraceVprintfExA(DWORD id, DWORD fl, LPCSTR f, void *v) { (void)id; (void)fl; (void)f; (void)v; return 0; }
REXAPI DWORD WINAPI rex_TracePutsExW(DWORD id, DWORD fl, LPCWSTR s) { (void)id; (void)fl; (void)s; return 0; }
REXAPI DWORD WINAPI rex_TracePutsExA(DWORD id, DWORD fl, LPCSTR s) { (void)id; (void)fl; (void)s; return 0; }
REXAPI DWORD WINAPI rex_TraceDumpExW(DWORD id, DWORD fl, BYTE *b, DWORD n, DWORD grp, BOOL adr, LPCWSTR pre) { (void)id; (void)fl; (void)b; (void)n; (void)grp; (void)adr; (void)pre; return 0; }
REXAPI DWORD WINAPI rex_TraceDumpExA(DWORD id, DWORD fl, BYTE *b, DWORD n, DWORD grp, BOOL adr, LPCSTR pre) { (void)id; (void)fl; (void)b; (void)n; (void)grp; (void)adr; (void)pre; return 0; }

/* ======================================================================== */
/*  SNMPAPI's memory, SFC, HID                                               */
/* ======================================================================== */
REXAPI void *WINAPI rex_SnmpUtilMemAlloc(UINT n) { return GlobalAlloc(GMEM_FIXED | GMEM_ZEROINIT, n); }
REXAPI void *WINAPI rex_SnmpUtilMemReAlloc(void *p, UINT n) { return p ? GlobalReAlloc((HGLOBAL)p, n, GMEM_MOVEABLE | GMEM_ZEROINIT) : GlobalAlloc(GMEM_FIXED | GMEM_ZEROINIT, n); }
REXAPI void WINAPI rex_SnmpUtilMemFree(void *p) { if (p) GlobalFree((HGLOBAL)p); }

/* no file is protected by a system without Windows File Protection */
REXAPI BOOL WINAPI rex_SfcIsFileProtected(HANDLE rpc, LPCWSTR file) { (void)rpc; SetLastError(file ? ERROR_FILE_NOT_FOUND : ERROR_INVALID_PARAMETER); return FALSE; }
REXAPI BOOL WINAPI rex_SfcGetNextProtectedFile(HANDLE rpc, void *d) { (void)rpc; SetLastError(d ? ERROR_NO_MORE_FILES : ERROR_INVALID_PARAMETER); return FALSE; }
REXAPI BOOL WINAPI rex_SfcIsKeyProtected(HKEY k, LPCWSTR sub, REGSAM sam) { (void)k; (void)sub; (void)sam; SetLastError(ERROR_FILE_NOT_FOUND); return FALSE; }

REXAPI void WINAPI rex_HidD_GetHidGuid(GUID *g)
{ static const GUID H = { 0x4D1E55B2, 0xF16F, 0x11CF, { 0x88,0xCB,0x00,0x11,0x11,0x00,0x00,0x30 } }; if (g) *g = H; }
REXAPI ULONG WINAPI rex_HidP_MaxUsageListLength(int type, USHORT page, void *data) { (void)type; (void)page; (void)data; return 0; }

/* ======================================================================== */
/*  ACTIVEDS: its helpers work; there is no directory to open an object of   */
/* ======================================================================== */
static DWORD ads171; static WCHAR adstext171[256], adsprov171[64];
REXAPI HRESULT WINAPI rex_ADsOpenObject(LPCWSTR path, LPCWSTR user, LPCWSTR word, DWORD fl, const GUID *iid, void **out)
{ (void)path; (void)user; (void)word; (void)fl; (void)iid; if (!out) return POINTER171; *out = NULL; return path ? HR171(NODOMAIN171) : HR171(ERROR_INVALID_PARAMETER); }
REXAPI HRESULT WINAPI rex_ADsGetObject(LPCWSTR path, const GUID *iid, void **out) { return rex_ADsOpenObject(path, NULL, NULL, 1, iid, out); }
REXAPI void WINAPI rex_ADsSetLastError(DWORD e, LPCWSTR text, LPCWSTR prov)
{
    int n = len171(text), k = len171(prov); if (n > 255) n = 255; if (k > 63) k = 63;
    ads171 = e; if (n) memcpy(adstext171, text, n * sizeof(WCHAR)); adstext171[n] = 0; if (k) memcpy(adsprov171, prov, k * sizeof(WCHAR)); adsprov171[k] = 0;
}
REXAPI HRESULT WINAPI rex_ADsGetLastError(DWORD *e, LPWSTR text, DWORD n, LPWSTR prov, DWORD k)
{
    DWORD i;
    if (!e || !text || !prov) return POINTER171;
    *e = ads171;
    if (n) { for (i = 0; i + 1 < n && adstext171[i]; i++) text[i] = adstext171[i]; text[i] = 0; }
    if (k) { for (i = 0; i + 1 < k && adsprov171[i]; i++) prov[i] = adsprov171[i]; prov[i] = 0; }
    return S_OK;
}
REXAPI void *WINAPI rex_AllocADsMem(DWORD n) { return get171(n ? n : 1); }
REXAPI BOOL WINAPI rex_FreeADsMem(void *p) { put171(p); return TRUE; }
REXAPI void *WINAPI rex_ReallocADsMem(void *p, DWORD old, DWORD n)
{ void *q = get171(n ? n : 1); if (q && p) memcpy(q, p, old < n ? old : n); if (q) put171(p); return q; }
REXAPI LPWSTR WINAPI rex_AllocADsStr(LPCWSTR s)
{ int n = len171(s); WCHAR *q; if (!s) return NULL; q = (WCHAR *)get171((n + 1) * sizeof(WCHAR)); if (q) memcpy(q, s, n * sizeof(WCHAR)); return q; }
REXAPI BOOL WINAPI rex_FreeADsStr(LPWSTR s) { put171(s); return TRUE; }
REXAPI BOOL WINAPI rex_ReallocADsStr(LPWSTR *pp, LPWSTR s)
{ WCHAR *q = rex_AllocADsStr(s); if (!pp || (s && !q)) return FALSE; put171(*pp); *pp = q; return TRUE; }
/* arrays of VARIANTs for the methods of directory objects */
static HRESULT array171(LPWSTR *names, DWORD *nums, DWORD n, void *var)
{
    typedef void *(WINAPI *PC)(WORD, LONG, ULONG); typedef HRESULT (WINAPI *PP)(void *, LONG *, void *); typedef void *(WINAPI *PS)(LPCWSTR); typedef HRESULT (WINAPI *PD)(void *); typedef void (WINAPI *PF)(void *);
    HMODULE m = GetModuleHandleA("OLEAUT32.DLL"); PC cr; PP pt; PS st; PD de; PF fs; void *a; struct { WORD vt, r[3]; union { void *p; LONG l; ULONG_PTR room[2]; } u; } v; LONG i; HRESULT hr = S_OK;
    if (!var) return POINTER171;
    if (!m) m = LoadLibraryA("OLEAUT32.DLL");
    if (!m) return NOTIMPL171;
    cr = (PC)GetProcAddress(m, "SafeArrayCreateVector"); pt = (PP)GetProcAddress(m, "SafeArrayPutElement"); st = (PS)GetProcAddress(m, "SysAllocString"); de = (PD)GetProcAddress(m, "SafeArrayDestroy"); fs = (PF)GetProcAddress(m, "SysFreeString");
    if (!cr || !pt || !st || !de || !fs) return NOTIMPL171;
    a = cr(12 /* VT_VARIANT */, 0, n);
    if (!a) return NOMEM171;
    for (i = 0; (DWORD)i < n && hr == S_OK; i++) {
        memset(&v, 0, sizeof v);
        if (names) { v.vt = 8 /* VT_BSTR */; v.u.p = st(names[i]); if (!v.u.p) hr = NOMEM171; } else { v.vt = 3 /* VT_I4 */; v.u.l = (LONG)nums[i]; }
        if (hr == S_OK) hr = pt(a, &i, &v);
        if (names && v.u.p) fs(v.u.p);
    }
    if (hr != S_OK) { de(a); return hr; }
    memset(&v, 0, sizeof v); v.vt = 0x2000 | 12; v.u.p = a; memcpy(var, &v, sizeof v);
    return S_OK;
}
REXAPI HRESULT WINAPI rex_ADsBuildVarArrayStr(LPWSTR *names, DWORD n, void *var) { return names ? array171(names, NULL, n, var) : POINTER171; }
REXAPI HRESULT WINAPI rex_ADsBuildVarArrayInt(DWORD *nums, DWORD n, void *var) { return nums ? array171(NULL, nums, n, var) : POINTER171; }
