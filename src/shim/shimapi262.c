/*
 * shimapi262.c - RetroExtender shim, batch 262: the shell's namespace for
 *                Windows NT 3.x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Since Windows 95 the shell shows everything as one tree of folders - the
 * desktop, My Computer with the drives, the network, the files - and hands it
 * to programs as objects: SHGetDesktopFolder, IShellFolder, IEnumIDList.
 * Windows NT 3.1, 3.5 and 3.51 have no such tree, and REXSHIM answered
 * E_NOTIMPL.  Java's file chooser (Swing, any look) starts with the desktop
 * folder and ended with "Could not get desktop shell folder" (measured on
 * NT 3.1 with Java 8); so do many file lists and "Open" windows of programs
 * that draw them themselves.
 *
 * Here is the tree, over the item lists of shimapi50.c:
 *
 *   (empty list)                 the desktop: My Computer, the network, the
 *                                files of the desktop's folder
 *   [My Computer][C:\][dir]..    a drive and what is on it
 *   [Network][..][\\srv\share\]  what WNetEnumResource finds
 *   [\\server\share\][dir]..     a path on a server given by name
 *
 *   IShellFolder     ParseDisplayName, EnumObjects, BindToObject (folders;
 *                    IStream for files), CompareIDs, GetAttributesOf,
 *                    GetUIObjectOf (IExtractIconA / W), GetDisplayNameOf,
 *                    SetNameOf (renames)
 *   IShellFolder2    the columns Name, Size, Type, Date Modified; for My
 *                    Computer Name, Type, Total Size, Free Space
 *   IPersistFolder2  the folder's own list
 *   IShellIcon       the place in the system image list
 *
 *   SHGetDesktopFolder (shimapi12.c), SHBindToObject, SHGetDataFromIDListA /
 *   W, SHGetRealIDL
 *
 * The view object (IShellView), the menus and the data object are Wine's, in
 * RXSHVIEW.DLL (src/wine/rxshview.c); without that file E_NOINTERFACE says so.
 * A system with a shell of its own uses that.
 */
#define REXAPI
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "../common/rexlegacy.h"

typedef struct { DWORD a; WORD b, c; BYTE d[8]; } G262;
#define SHG(n) { n, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }
static const G262 I_UNK = SHG(0), I_SF = SHG(0x000214E6UL), I_ENUM = SHG(0x000214F2UL), I_XIA = SHG(0x000214EBUL), I_XIW = SHG(0x000214FAUL), I_PER = SHG(0x0000010CUL),
    I_PF = SHG(0x000214EAUL), I_ICON = SHG(0x000214E5UL), I_STM = SHG(0x0000000CUL),
    I_SF2 = { 0x93F2F68CUL, 0x1D1B, 0x11D3, { 0xA3, 0x0E, 0, 0xC0, 0x4F, 0x79, 0xAB, 0xD1 } }, I_PF2 = { 0x1AC3D9F0UL, 0x175C, 0x11D1, { 0x95, 0xBE, 0, 0x60, 0x97, 0x97, 0xEA, 0x4F } },
    C_DESK = { 0x00021400UL, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }, C_COMP = { 0x20D04FE0UL, 0x3AEA, 0x1069, { 0xA2, 0xD8, 8, 0, 0x2B, 0x30, 0x30, 0x9D } },
    C_NET = { 0x208D2C60UL, 0x3AEA, 0x1069, { 0xA2, 0xD7, 8, 0, 0x2B, 0x30, 0x30, 0x9D } }, C_FSF = { 0xF3364BA0UL, 0x65B9, 0x11CE, { 0xA9, 0xBA, 0, 0xAA, 0, 0x4A, 0xE8, 0x37 } },
    F_STG = { 0xB725F130UL, 0x47EF, 0x101A, { 0xA5, 0xF1, 2, 0x60, 0x8C, 0x9E, 0xEB, 0xAC } };
static int is(const void *r, const G262 *g) { return !memcmp(r, g, 16); }

/* the kinds of items (shimapi50.c) */
enum { K_ROOT = 0, K_ITEM = 1, K_COMP = 2, K_NET = 3, K_NETC = 4 };
#define CB(p) ((UINT)((const BYTE *)(p))[0] | (UINT)((const BYTE *)(p))[1] << 8)
#define OURS(p) (CB(p) >= 8 && ((const BYTE *)(p))[2] == 'R' && ((const BYTE *)(p))[3] == 'X')
#define KIND(p) (((const BYTE *)(p))[4])
#define NAME(p) ((const WCHAR *)((const BYTE *)(p) + 6))
BYTE *rexsh_pidl_one(int kind, int sub, const WCHAR *name);         /* shimapi50.c */
BYTE *rexsh_path_pidl(const WCHAR *path);
int rexsh_pidl_path(const BYTE *p, WCHAR *out, int cap);
BYTE *WINAPI rex_ILClone(const BYTE *p); BYTE *WINAPI rex_ILCombine(const BYTE *a, const BYTE *b); BYTE *WINAPI rex_ILFindLastID(const BYTE *p);
LPVOID WINAPI rex_CoTaskMemAlloc(SIZE_T n); void WINAPI rex_CoTaskMemFree(LPVOID p);
HANDLE WINAPI rex_FindFirstFileW(LPCWSTR p, WIN32_FIND_DATAW *d); BOOL WINAPI rex_FindNextFileW(HANDLE h, WIN32_FIND_DATAW *d); BOOL WINAPI rex_FindClose(HANDLE h);
DWORD WINAPI rex_GetFileAttributesW(LPCWSTR p); BOOL WINAPI rex_MoveFileW(LPCWSTR a, LPCWSTR b);
typedef struct { HICON hIcon; int iIcon; DWORD dwAttributes; WCHAR szDisplayName[MAX_PATH]; WCHAR szTypeName[80]; } SFI262;
DWORD_PTR WINAPI rex_SHGetFileInfoW(LPCWSTR in, DWORD a, SFI262 *s, UINT cb, UINT fl);
HICON rexsh_extract_icon(LPCWSTR file, int idx, int cx, int cy);
HRESULT WINAPI rex_SHCreateStreamOnFileW(LPCWSTR f, DWORD mode, void **out);
BSTR WINAPI rex_SysAllocString(const OLECHAR *s);
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

#define FA_FOLDER   0x20000000UL
#define FA_FS       0x40000000UL
#define FA_FSANC    0x10000000UL
#define FA_SUB      0x80000000UL
#define FA_REMOV    0x02000000UL
#define FA_VALIDATE 0x01000000UL

static int len(const WCHAR *s) { int n = 0; while (s[n]) n++; return n; }
static void cpy(WCHAR *d, const WCHAR *s, int cap) { int i; for (i = 0; s[i] && i < cap - 1; i++) d[i] = s[i]; d[i] = 0; }
static int ieq(const WCHAR *a, const WCHAR *b) { return !lstrcmpiW(a, b); }
static WCHAR *dup(const WCHAR *s) { int n = (len(s) + 1) * 2; WCHAR *d = (WCHAR *)rex_CoTaskMemAlloc(n); if (d) memcpy(d, s, n); return d; }
static int join(WCHAR *o, const WCHAR *d, const WCHAR *n)
{
    int l = len(d);
    if (l + len(n) + 2 > MAX_PATH) { o[0] = 0; return 0; }
    if (o != d) memcpy(o, d, (l + 1) * 2);
    if (l && o[l - 1] != '\\') o[l++] = '\\';
    memcpy(o + l, n, (len(n) + 1) * 2);
    return 1;
}

/* ---- a folder ----------------------------------------------------------- */
typedef struct { const void *const *sf; const void *const *pf; const void *const *si; LONG ref; BYTE *pidl; int kind; WCHAR path[MAX_PATH]; } FO;
enum { F_DESK, F_COMP, F_NET, F_DIR };                               /* kind */
#define FROM(t, m) ((FO *)((BYTE *)(t) - (size_t)&((FO *)0)->m))
extern const void *const v_sf[], *const v_pf[], *const v_si[];
static HRESULT mk_folder(const BYTE *abs, FO **out)
{
    const BYTE *l = rex_ILFindLastID(abs); FO *f = (FO *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *f);
    *out = NULL;
    if (!f) return E_OUTOFMEMORY;
    f->sf = v_sf; f->pf = v_pf; f->si = v_si; f->ref = 1;
    if (!CB(abs)) { f->kind = F_DESK; rexsh_pidl_path(abs, f->path, MAX_PATH); }
    else if (!OURS(l)) { HeapFree(GetProcessHeap(), 0, f); return E_INVALIDARG; }
    else if (KIND(l) == K_COMP) f->kind = F_COMP;
    else if (KIND(l) == K_NET || KIND(l) == K_NETC) f->kind = F_NET;
    else {
        DWORD a; f->kind = F_DIR;
        if (!rexsh_pidl_path(abs, f->path, MAX_PATH)) { HeapFree(GetProcessHeap(), 0, f); return E_INVALIDARG; }
        a = KIND(l) == K_ROOT ? FILE_ATTRIBUTE_DIRECTORY : rex_GetFileAttributesW(f->path);        /* (a drive without a disk shows that when it is read) */
        if (a == 0xFFFFFFFFUL || !(a & FILE_ATTRIBUTE_DIRECTORY)) { HeapFree(GetProcessHeap(), 0, f); return HRESULT_FROM_WIN32(a == 0xFFFFFFFFUL ? ERROR_PATH_NOT_FOUND : ERROR_DIRECTORY); }
    }
    f->pidl = rex_ILClone(abs);
    if (!f->pidl) { HeapFree(GetProcessHeap(), 0, f); return E_OUTOFMEMORY; }
    *out = f;
    return S_OK;
}
static FO *g_desk;
HRESULT rexsh_desktop_folder(void **out)
{
    static const BYTE none[2] = { 0, 0 }; FO *f; HRESULT hr;
    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!g_desk) {
        hr = mk_folder(none, &f);
        if (hr != S_OK) return hr;
        if (rexl_casp((void *volatile *)&g_desk, f, NULL)) { rex_CoTaskMemFree(f->pidl); HeapFree(GetProcessHeap(), 0, f); }
    }
    InterlockedIncrement(&g_desk->ref);
    *out = &g_desk->sf;
    return S_OK;
}
static HRESULT qi(FO *f, const void *r, void **o)
{
    if (!o) return E_POINTER;
    *o = NULL;
    if (is(r, &I_UNK) || is(r, &I_SF) || is(r, &I_SF2)) *o = &f->sf;
    else if (is(r, &I_PER) || is(r, &I_PF) || is(r, &I_PF2)) *o = &f->pf;
    else if (is(r, &I_ICON)) *o = &f->si;
    else return E_NOINTERFACE;
    InterlockedIncrement(&f->ref);
    return S_OK;
}
static ULONG rel(FO *f)
{
    LONG n = rexl_add(&f->ref, -1);
    if (n <= 0) { rex_CoTaskMemFree(f->pidl); HeapFree(GetProcessHeap(), 0, f); return 0; }
    return (ULONG)n;
}
static HRESULT WINAPI sf_qi(void *t, const void *r, void **o) { return qi(FROM(t, sf), r, o); }
static ULONG WINAPI sf_ar(void *t) { FO *f = FROM(t, sf); return (ULONG)rexl_add(&f->ref, 1); }
static ULONG WINAPI sf_rl(void *t) { return rel(FROM(t, sf)); }
static HRESULT WINAPI pf_qi(void *t, const void *r, void **o) { return qi(FROM(t, pf), r, o); }
static ULONG WINAPI pf_ar(void *t) { FO *f = FROM(t, pf); return (ULONG)rexl_add(&f->ref, 1); }
static ULONG WINAPI pf_rl(void *t) { return rel(FROM(t, pf)); }
static HRESULT WINAPI si_qi(void *t, const void *r, void **o) { return qi(FROM(t, si), r, o); }
static ULONG WINAPI si_ar(void *t) { FO *f = FROM(t, si); return (ULONG)rexl_add(&f->ref, 1); }
static ULONG WINAPI si_rl(void *t) { return rel(FROM(t, si)); }

/* the path of an item of this folder; 0 = it has none */
static int itempath(FO *f, const BYTE *p, WCHAR *out)
{
    BYTE *a; int ok;
    out[0] = 0;
    if (!p || !CB(p)) { cpy(out, f->path, MAX_PATH); return out[0] != 0; }
    if (!OURS(p)) return 0;
    if (!CB(p + CB(p)) && KIND(p) == K_ROOT) { cpy(out, NAME(p), MAX_PATH); return 1; }
    if (!CB(p + CB(p)) && KIND(p) == K_ITEM && f->path[0]) return join(out, f->path, NAME(p));
    a = rex_ILCombine(f->pidl, p);
    if (!a) return 0;
    ok = rexsh_pidl_path(a, out, MAX_PATH);
    rex_CoTaskMemFree(a);
    return ok;
}
static UINT dtype(const WCHAR *root)
{
    char a[4];
    if (root[1] != ':') return DRIVE_REMOTE;
    a[0] = (char)root[0]; a[1] = ':'; a[2] = '\\'; a[3] = 0;
    return GetDriveTypeA(a);
}
static int hassub(const WCHAR *dir)                                   /* is there a folder in it? */
{
    WCHAR p[MAX_PATH]; WIN32_FIND_DATAW d; HANDLE h; int r = 0;
    if (!join(p, dir, L"*")) return 0;
    h = rex_FindFirstFileW(p, &d);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do if ((d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(d.cFileName[0] == '.' && (!d.cFileName[1] || (d.cFileName[1] == '.' && !d.cFileName[2])))) { r = 1; break; } while (rex_FindNextFileW(h, &d));
    rex_FindClose(h);
    return r;
}
static HRESULT attrs(FO *f, const BYTE *p, DWORD want, DWORD *out)
{
    const BYTE *l = p; WCHAR path[MAX_PATH]; DWORD a, s; int n;
    *out = 0;
    if (!p || !CB(p)) l = CB(f->pidl) ? rex_ILFindLastID(f->pidl) : NULL; else l = rex_ILFindLastID(p);
    if (!l) { *out = FA_FOLDER | FA_FS | FA_FSANC | FA_SUB | 0x100 | 8; return S_OK; }            /* the desktop */
    if (!OURS(l)) return E_INVALIDARG;
    if (KIND(l) == K_COMP || KIND(l) == K_NET || KIND(l) == K_NETC) { *out = FA_FOLDER | FA_FSANC | FA_SUB | 4; return S_OK; }
    if (KIND(l) == K_ROOT) {
        UINT t = dtype(NAME(l));
        *out = FA_FOLDER | FA_FS | FA_FSANC | FA_SUB | 0x100 | 0x40 | 8 | 4 | (t == DRIVE_REMOVABLE || t == DRIVE_CDROM ? FA_REMOV : 0);
        return S_OK;
    }
    if (!itempath(f, p, path)) return E_INVALIDARG;
    a = rex_GetFileAttributesW(path);
    if (a == 0xFFFFFFFFUL) return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
    s = FA_FS | 1 | 2 | 4 | 0x10 | 0x20 | 0x40;                         /* copy, move, link, rename, delete, properties */
    if (a & FILE_ATTRIBUTE_DIRECTORY) { s |= FA_FOLDER | FA_FSANC | 0x100 | 8; if ((want & FA_SUB) && hassub(path)) s |= FA_SUB; } else s |= 0x400000UL;
    if (a & FILE_ATTRIBUTE_READONLY) s |= 0x40000UL;
    if (a & FILE_ATTRIBUTE_HIDDEN) s |= 0x80000UL;
    n = len(path);
    if (n > 4 && ieq(path + n - 4, L".lnk")) s |= 0x10000UL;
    *out = s;
    return S_OK;
}

/* ---- names -------------------------------------------------------------- */
typedef struct { UINT t; union { LPWSTR w; UINT off; char c[MAX_PATH]; } u; } STRRET262;
static HRESULT ret(STRRET262 *s, const WCHAR *w) { s->t = 0; s->u.w = dup(w); return s->u.w ? S_OK : E_OUTOFMEMORY; }
static void guidtext(const G262 *g, WCHAR *o)
{
    char a[48]; int i;
    wsprintfA(a, "::{%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}", g->a, g->b, g->c, g->d[0], g->d[1], g->d[2], g->d[3], g->d[4], g->d[5], g->d[6], g->d[7]);
    for (i = 0; a[i]; i++) o[i] = (WCHAR)a[i];
    o[i] = 0;
}
static void drivename(const WCHAR *root, WCHAR *o)                     /* "Label (C:)" */
{
    char r[4], lab[64], t[96]; DWORD a, b, c; UINT k = dtype(root), em;
    if (root[1] != ':') { cpy(o, root, MAX_PATH); if (len(o) && o[len(o) - 1] == '\\') o[len(o) - 1] = 0; return; }
    r[0] = (char)root[0]; r[1] = ':'; r[2] = '\\'; r[3] = 0; lab[0] = 0;
    if (k == DRIVE_REMOVABLE) lstrcpyA(lab, "Floppy");                    /* (the drive is not touched) */
    else {
        em = SetErrorMode(SEM_FAILCRITICALERRORS); if (!GetVolumeInformationA(r, lab, sizeof lab, &a, &b, &c, NULL, 0)) lab[0] = 0; SetErrorMode(em);
        if (!lab[0]) lstrcpyA(lab, k == DRIVE_CDROM ? "CD Drive" : k == DRIVE_REMOTE ? "Network Drive" : k == DRIVE_RAMDISK ? "RAM Disk" : "Local Disk");
    }
    wsprintfA(t, "%s (%c:)", lab, r[0] >= 'a' ? r[0] - 32 : r[0]);
    MultiByteToWideChar(CP_ACP, 0, t, -1, o, MAX_PATH);
}
static HRESULT WINAPI sf_name(void *t, const BYTE *p, DWORD fl, STRRET262 *s)
{
    FO *f = FROM(t, sf); const BYTE *l; WCHAR w[MAX_PATH]; int parse = (fl & 0x8000) != 0, infolder = (fl & 1) != 0;
    if (!s) return E_INVALIDARG;
    memset(s, 0, sizeof *s);
    if (!p || !CB(p)) {                                                  /* the folder itself */
        if (f->kind == F_DESK) { if (parse) return ret(s, f->path); return ret(s, L"Desktop"); }
        l = rex_ILFindLastID(f->pidl);
    } else l = rex_ILFindLastID(p);
    if (!OURS(l)) return E_INVALIDARG;
    switch (KIND(l)) {
    case K_COMP: case K_NET:
        if (!parse) return ret(s, NAME(l));
        guidtext(KIND(l) == K_COMP ? &C_COMP : &C_NET, w); return ret(s, w);
    case K_NETC: return ret(s, parse || NAME(l)[0] != '\\' ? NAME(l) : NAME(l) + 2);
    case K_ROOT:
        if (parse) return ret(s, NAME(l));
        drivename(NAME(l), w); return ret(s, w);
    }
    if (!parse || infolder) return ret(s, NAME(l));
    if (!itempath(f, p, w)) return E_INVALIDARG;
    return ret(s, w);
}
static HRESULT WINAPI sf_rename(void *t, HWND h, const BYTE *p, LPCWSTR n, DWORD fl, BYTE **out)
{
    FO *f = FROM(t, sf); WCHAR a[MAX_PATH], b[MAX_PATH]; (void)h; (void)fl;
    if (out) *out = NULL;
    if (!p || !OURS(p) || KIND(p) != K_ITEM || CB(p + CB(p)) || !n || !n[0]) return E_INVALIDARG;
    if (!itempath(f, p, a) || !join(b, f->path, n)) return E_INVALIDARG;
    if (!rex_MoveFileW(a, b)) return HRESULT_FROM_WIN32(GetLastError());
    if (out) { *out = rexsh_pidl_one(K_ITEM, 0, n); if (!*out) return E_OUTOFMEMORY; }
    return S_OK;
}
static HRESULT WINAPI sf_parse(void *t, HWND h, void *bc, LPWSTR n, ULONG *eaten, BYTE **out, DWORD *at)
{
    FO *f = FROM(t, sf); WCHAR p[MAX_PATH], g[48], *fp; BYTE *abs = NULL; int full, k; UINT skip = 0; DWORD a; HRESULT hr;
    (void)h; (void)bc;
    if (eaten) *eaten = 0;
    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!n || !n[0]) return E_INVALIDARG;
    if (n[0] == ':' && n[1] == ':' && f->kind == F_DESK) {
        for (k = 0; k < 2; k++) {
            guidtext(k ? &C_NET : &C_COMP, g);
            if (len(n) >= 40) { cpy(p, n, 41); if (ieq(p, g)) {
                abs = rexsh_pidl_one(k ? K_NET : K_COMP, 0, k ? L"Network" : L"My Computer");
                if (!abs) return E_OUTOFMEMORY;
                if (!n[40]) { *out = abs; if (at) { hr = attrs(f, abs, *at, &a); *at &= a; } if (eaten) *eaten = 40; return S_OK; }
                rex_CoTaskMemFree(abs); abs = NULL;
                if (n[40] != '\\' || k) return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
                n += 41;                                                 /* ::{..}\C:\.. */
                break; } }
        }
    }
    full = (n[0] && n[1] == ':') || (n[0] == '\\' && n[1] == '\\');
    if (full) {
        if (f->kind != F_DESK && f->kind != F_COMP) return E_INVALIDARG;
        if (!GetFullPathNameW(n, MAX_PATH, p, &fp)) return HRESULT_FROM_WIN32(GetLastError());
        if (f->kind == F_COMP && p[1] != ':') return E_INVALIDARG;
    } else {
        if (!f->path[0]) return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
        if (!join(p, f->path, n)) return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
    }
    k = len(p); if (k == 2 && p[1] == ':') { p[2] = '\\'; p[3] = 0; }
    if (!(k <= 3 && p[1] == ':')) {
        a = rex_GetFileAttributesW(p);
        if (a == 0xFFFFFFFFUL) return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
    }
    abs = rexsh_path_pidl(p);
    if (!abs) return E_INVALIDARG;
    if (full) skip = f->kind == F_COMP ? CB(abs) : 0;                      /* without [My Computer] */
    else {                                                                /* what follows the folder itself */
        BYTE *d = rexsh_path_pidl(f->path), *q = abs, *e = d;
        while (d && CB(e) && CB(q)) { e += CB(e); q += CB(q); }
        skip = (UINT)(q - abs);
        if (d) rex_CoTaskMemFree(d);
    }
    *out = rex_ILClone(abs + skip);
    rex_CoTaskMemFree(abs);
    if (!*out) return E_OUTOFMEMORY;
    if (at) { hr = attrs(f, *out, *at, &a); if (hr < 0) { rex_CoTaskMemFree(*out); *out = NULL; return hr; } *at &= a; }
    if (eaten) *eaten = (ULONG)len(n);
    return S_OK;
}

/* ---- the contents ------------------------------------------------------- */
typedef struct { const void *const *v; LONG ref; UINT n, cap, at; BYTE **p; } EN;
extern const void *const v_en[];
static int add(EN *e, BYTE *p)
{
    if (!p) return 0;
    if (e->n == e->cap) {
        UINT c = e->cap ? e->cap * 2 : 64; BYTE **q = (BYTE **)(e->p ? HeapReAlloc(GetProcessHeap(), 0, e->p, c * sizeof *q) : HeapAlloc(GetProcessHeap(), 0, c * sizeof *q));
        if (!q) { rex_CoTaskMemFree(p); return 0; }
        e->p = q; e->cap = c;
    }
    e->p[e->n++] = p;
    return 1;
}
static ULONG WINAPI en_rl(EN *e)
{
    UINT i; LONG n = rexl_add(&e->ref, -1);
    if (n > 0) return (ULONG)n;
    for (i = 0; i < e->n; i++) rex_CoTaskMemFree(e->p[i]);
    if (e->p) HeapFree(GetProcessHeap(), 0, e->p);
    HeapFree(GetProcessHeap(), 0, e);
    return 0;
}
static HRESULT WINAPI en_qi(EN *e, const void *r, void **o)
{
    if (!o) return E_POINTER;
    *o = NULL;
    if (!is(r, &I_UNK) && !is(r, &I_ENUM)) return E_NOINTERFACE;
    InterlockedIncrement(&e->ref); *o = e; return S_OK;
}
static ULONG WINAPI en_ar(EN *e) { return (ULONG)rexl_add(&e->ref, 1); }
static HRESULT WINAPI en_next(EN *e, ULONG n, BYTE **o, ULONG *got)
{
    ULONG k = 0;
    if (!o || (n > 1 && !got)) return E_INVALIDARG;
    while (k < n && e->at < e->n) { o[k] = rex_ILClone(e->p[e->at]); if (!o[k]) break; e->at++; k++; }
    if (got) *got = k;
    { ULONG i; for (i = k; i < n; i++) o[i] = NULL; }
    return k == n ? S_OK : S_FALSE;
}
static HRESULT WINAPI en_skip(EN *e, ULONG n) { if (e->n - e->at < n) { e->at = e->n; return S_FALSE; } e->at += n; return S_OK; }
static HRESULT WINAPI en_reset(EN *e) { e->at = 0; return S_OK; }
static HRESULT WINAPI en_clone(EN *e, EN **o)
{
    EN *c; UINT i;
    if (!o) return E_POINTER;
    c = *o = (EN *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *c);
    if (!c) return E_OUTOFMEMORY;
    c->v = e->v; c->ref = 1;
    for (i = 0; i < e->n; i++) if (!add(c, rex_ILClone(e->p[i]))) { en_rl(c); *o = NULL; return E_OUTOFMEMORY; }
    c->at = e->at;
    return S_OK;
}
const void *const v_en[] = { (const void *)en_qi, (const void *)en_ar, (const void *)en_rl, (const void *)en_next, (const void *)en_skip, (const void *)en_reset, (const void *)en_clone };

/* one level of the network: the provider, its domains, a domain's servers, a server's shares */
static DWORD netlevel(EN *e, FO *f)
{
    typedef DWORD (WINAPI *OE)(DWORD, DWORD, DWORD, NETRESOURCEW *, HANDLE *); typedef DWORD (WINAPI *ER)(HANDLE, DWORD *, void *, DWORD *); typedef DWORD (WINAPI *CE)(HANDLE);
    HMODULE m = LoadLibraryA("MPR.DLL"); OE oe = m ? (OE)GetProcAddress(m, "WNetOpenEnumW") : NULL; ER er = m ? (ER)GetProcAddress(m, "WNetEnumResourceW") : NULL; CE ce = m ? (CE)GetProcAddress(m, "WNetCloseEnum") : NULL;
    const BYTE *l = rex_ILFindLastID(f->pidl); NETRESOURCEW r, *q; HANDLE h; DWORD rc, n, cb, i; void *b; WCHAR w[MAX_PATH];
    if (!oe || !er || !ce) return ERROR_CALL_NOT_IMPLEMENTED;
    memset(&r, 0, sizeof r); r.dwScope = RESOURCE_GLOBALNET; r.dwUsage = RESOURCEUSAGE_CONTAINER;
    if (KIND(l) == K_NETC) { r.dwDisplayType = l[5]; if (l[5] == 6 /* RESOURCEDISPLAYTYPE_NETWORK */) r.lpProvider = (LPWSTR)NAME(l); else r.lpRemoteName = (LPWSTR)NAME(l); }
    rc = oe(RESOURCE_GLOBALNET, RESOURCETYPE_DISK, 0, KIND(l) == K_NETC ? &r : NULL, &h);
    if (rc) return rc;
    b = VirtualAlloc(NULL, 65536, MEM_COMMIT, PAGE_READWRITE);
    while (b) {
        n = 0xFFFFFFFFUL; cb = 65536; rc = er(h, &n, b, &cb);
        if (rc) break;
        for (q = (NETRESOURCEW *)b, i = 0; i < n; i++, q++) {
            if (q->dwDisplayType == RESOURCEDISPLAYTYPE_SHARE) { if (!q->lpRemoteName) continue; cpy(w, q->lpRemoteName, MAX_PATH - 1); lstrcatW(w, L"\\"); add(e, rexsh_pidl_one(K_ROOT, 0, w)); }
            else if (q->lpRemoteName) add(e, rexsh_pidl_one(K_NETC, (int)q->dwDisplayType, q->lpRemoteName));
            else if (q->lpProvider) add(e, rexsh_pidl_one(K_NETC, 6, q->lpProvider));
        }
    }
    if (b) VirtualFree(b, 0, MEM_RELEASE);
    ce(h);
    return rc == ERROR_NO_MORE_ITEMS ? 0 : rc;
}
static HRESULT WINAPI sf_enum(void *t, HWND h, DWORD fl, EN **out)
{
    FO *f = FROM(t, sf); EN *e; WCHAR p[MAX_PATH]; WIN32_FIND_DATAW d; HANDLE hf; DWORD m, err; int i; (void)h;
    if (!out) return E_INVALIDARG;
    *out = NULL;
    e = (EN *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *e);
    if (!e) return E_OUTOFMEMORY;
    e->v = v_en; e->ref = 1;
    if (f->kind == F_DESK && (fl & 0x20)) { add(e, rexsh_pidl_one(K_COMP, 0, L"My Computer")); add(e, rexsh_pidl_one(K_NET, 0, L"Network")); }
    if (f->kind == F_COMP) {
        if (fl & 0x20) for (m = GetLogicalDrives(), i = 0; i < 26; i++) if (m & 1UL << i) { WCHAR r[4]; r[0] = (WCHAR)('A' + i); r[1] = ':'; r[2] = '\\'; r[3] = 0; add(e, rexsh_pidl_one(K_ROOT, 0, r)); }
    } else if (f->kind == F_NET) {
        if ((fl & 0x20) && (err = netlevel(e, f)) != 0) { en_rl(e); return HRESULT_FROM_WIN32(err); }
    } else if (f->path[0] && join(p, f->path, L"*")) {
        UINT em = SetErrorMode(SEM_FAILCRITICALERRORS);
        hf = rex_FindFirstFileW(p, &d); err = hf == INVALID_HANDLE_VALUE ? GetLastError() : 0;
        SetErrorMode(em);
        if (hf != INVALID_HANDLE_VALUE) {
            do {
                int dir = (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
                if (d.cFileName[0] == '.' && (!d.cFileName[1] || (d.cFileName[1] == '.' && !d.cFileName[2]))) continue;
                if ((d.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) && !(fl & 0x80)) continue;
                if (fl & (dir ? 0x20 : 0x40)) add(e, rexsh_pidl_one(K_ITEM, 0, d.cFileName));
            } while (rex_FindNextFileW(hf, &d));
            rex_FindClose(hf);
        } else if (err != ERROR_FILE_NOT_FOUND && err != ERROR_NO_MORE_FILES && f->kind != F_DESK) { en_rl(e); return HRESULT_FROM_WIN32(err); }
    }
    *out = e;
    return S_OK;
}
static HRESULT WINAPI sf_bind(void *t, const BYTE *p, void *bc, const void *iid, void **out)
{
    FO *f = FROM(t, sf), *n; BYTE *a; HRESULT hr; (void)bc;
    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!p || !CB(p)) return E_INVALIDARG;
    if (is(iid, &I_STM)) { WCHAR w[MAX_PATH]; if (!itempath(f, p, w)) return E_NOINTERFACE; return rex_SHCreateStreamOnFileW(w, 0, out); }
    a = rex_ILCombine(f->pidl, p);
    if (!a) return E_OUTOFMEMORY;
    hr = mk_folder(a, &n);
    rex_CoTaskMemFree(a);
    if (hr != S_OK) return hr;
    hr = qi(n, iid, out);
    rel(n);
    return hr;
}
static HRESULT WINAPI sf_bindstg(void *t, const BYTE *p, void *bc, const void *iid, void **out) { return sf_bind(t, p, bc, iid, out); }

/* ---- the order ---------------------------------------------------------- */
static ULONGLONG ftime(const WIN32_FIND_DATAW *d) { return (ULONGLONG)d->ftLastWriteTime.dwHighDateTime << 32 | d->ftLastWriteTime.dwLowDateTime; }
static int find1(const WCHAR *p, WIN32_FIND_DATAW *d)
{
    HANDLE h = rex_FindFirstFileW(p, d);
    if (h == INVALID_HANDLE_VALUE) return 0;
    rex_FindClose(h);
    return 1;
}
#define RESULT(n) ((HRESULT)(ULONG)(USHORT)(short)(n))
static HRESULT WINAPI sf_cmp(void *t, LPARAM lp, const BYTE *a, const BYTE *b)
{
    FO *f = FROM(t, sf); WCHAR x[MAX_PATH], y[MAX_PATH]; int c, first = 1, col = (int)(lp & 0xFFFF);
    static const BYTE rank[5] = { 1, 3, 0, 2, 2 };
    if (!a || !b) return E_INVALIDARG;
    for (; CB(a) && CB(b); a += CB(a), b += CB(b), first = 0) {
        if (!OURS(a) || !OURS(b)) return E_INVALIDARG;
        if (KIND(a) != KIND(b)) return RESULT(rank[KIND(a) < 5 ? KIND(a) : 4] < rank[KIND(b) < 5 ? KIND(b) : 4] ? -1 : 1);
        c = lstrcmpiW(NAME(a), NAME(b));
        if (!c) continue;
        if (first && KIND(a) == K_ITEM && !CB(a + CB(a)) && !CB(b + CB(b)) && itempath(f, a, x) && itempath(f, b, y)) {
            DWORD p = rex_GetFileAttributesW(x), q = rex_GetFileAttributesW(y);         /* folders first */
            if (p != 0xFFFFFFFFUL && q != 0xFFFFFFFFUL && ((p ^ q) & FILE_ATTRIBUTE_DIRECTORY)) return RESULT(p & FILE_ATTRIBUTE_DIRECTORY ? -1 : 1);
            if (col >= 1 && col <= 3) {
                WIN32_FIND_DATAW d, e; SFI262 s, u;
                if (col == 2) { if (rex_SHGetFileInfoW(x, 0, &s, sizeof s, 0x400) && rex_SHGetFileInfoW(y, 0, &u, sizeof u, 0x400)) { int k = lstrcmpiW(s.szTypeName, u.szTypeName); if (k) return RESULT(k < 0 ? -1 : 1); } }
                else if (find1(x, &d) && find1(y, &e)) {
                    ULONGLONG m = col == 1 ? (ULONGLONG)d.nFileSizeHigh << 32 | d.nFileSizeLow : ftime(&d), n = col == 1 ? (ULONGLONG)e.nFileSizeHigh << 32 | e.nFileSizeLow : ftime(&e);
                    if (m != n) return RESULT(m < n ? -1 : 1);
                }
            }
        }
        if (KIND(a) == K_ROOT && NAME(a)[1] == ':' && NAME(b)[1] == ':') c = (NAME(a)[0] | 32) - (NAME(b)[0] | 32);
        return RESULT(c < 0 ? -1 : 1);
    }
    return RESULT(CB(a) ? 1 : CB(b) ? -1 : 0);
}
/* the view, the menus and the data object: RXSHVIEW.DLL (Wine's, src/wine/rxshview.c), loaded when one is asked for */
static FARPROC view262(const char *name)
{
    static HMODULE h; static int tried; DWORD e = GetLastError(); FARPROC f;
    if (!tried) {
        typedef HMODULE (WINAPI *ND)(LPCSTR); HMODULE core = GetModuleHandleA("REXCORE.DLL"); ND nd = core ? (ND)GetProcAddress(core, "RexNeedDll") : NULL;
        if (nd) h = nd("RXSHVIEW.DLL");
        rexsh_trace("the view of a folder: RXSHVIEW.DLL", name, (DWORD)(ULONG_PTR)h, 0); tried = 1;
    }
    f = h ? GetProcAddress(h, name) : NULL; SetLastError(e);
    return f;
}
static int menu262(const void *r)                                       /* IContextMenu, 2 or 3 */
{
    static const G262 m[3] = { { 0x000214E4, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }, { 0x000214F4, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }, { 0xBCFCE0A0, 0xEC17, 0x11D0, { 0x8D, 0x10, 0, 0xA0, 0xC9, 0x0F, 0x27, 0x19 } } };
    return is(r, &m[0]) || is(r, &m[1]) || is(r, &m[2]);
}
static HRESULT WINAPI sf_view(void *t, HWND h, const void *iid, void **out)
{
    typedef HRESULT (WINAPI *V)(void *, const void *, void **); typedef HRESULT (WINAPI *B)(void *, BOOL, const void *, void **); FO *f = FROM(t, sf); int m; FARPROC p;
    static const G262 drop = { 0x00000122, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }; (void)h;
    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!iid || is(iid, &drop)) return E_NOINTERFACE;
    m = menu262(iid); p = view262(m ? "RexBackgroundMenu" : "RexFolderView");
    if (!p) return E_NOINTERFACE;
    return m ? ((B)p)(t, f->kind == F_DESK, iid, out) : ((V)p)(t, iid, out);
}
static HRESULT WINAPI sf_attr(void *t, UINT n, const BYTE *const *p, DWORD *fl)
{
    FO *f = FROM(t, sf); DWORD a, all = 0xFFFFFFFFUL; UINT i; HRESULT hr;
    if (!fl || (n && !p)) return E_INVALIDARG;
    if (!n) { hr = attrs(f, NULL, *fl, &a); if (hr < 0) return hr; *fl = *fl ? *fl & a : a; return S_OK; }
    for (i = 0; i < n; i++) { hr = attrs(f, p[i], *fl ? *fl : 0xFFFFFFFFUL, &a); if (hr < 0) return hr; all &= a; }
    *fl = *fl ? *fl & all : all;
    return S_OK;
}

/* ---- the icon of an item ------------------------------------------------- */
typedef struct { const void *const *w; const void *const *a; LONG ref; BYTE *pidl; WCHAR key[MAX_PATH]; } XI;
extern const void *const v_xw[], *const v_xa[];
#define XW(t) ((XI *)(t))
#define XA(t) ((XI *)((BYTE *)(t) - sizeof(void *)))
static HRESULT xqi(XI *x, const void *r, void **o)
{
    if (!o) return E_POINTER;
    *o = is(r, &I_UNK) || is(r, &I_XIW) ? (void *)&x->w : is(r, &I_XIA) ? (void *)&x->a : NULL;
    if (!*o) return E_NOINTERFACE;
    InterlockedIncrement(&x->ref); return S_OK;
}
static ULONG xrl(XI *x) { LONG n = rexl_add(&x->ref, -1); if (n > 0) return (ULONG)n; rex_CoTaskMemFree(x->pidl); HeapFree(GetProcessHeap(), 0, x); return 0; }
static HRESULT WINAPI xw_qi(void *t, const void *r, void **o) { return xqi(XW(t), r, o); }
static ULONG WINAPI xw_ar(void *t) { return (ULONG)rexl_add(&XW(t)->ref, 1); }
static ULONG WINAPI xw_rl(void *t) { return xrl(XW(t)); }
static HRESULT WINAPI xa_qi(void *t, const void *r, void **o) { return xqi(XA(t), r, o); }
static ULONG WINAPI xa_ar(void *t) { return (ULONG)rexl_add(&XA(t)->ref, 1); }
static ULONG WINAPI xa_rl(void *t) { return xrl(XA(t)); }
/* A name that stands for the item, not a file with icons (GIL_NOTFILENAME):
 * Extract knows the item and asks SHGetFileInfo, which knows them all */
static HRESULT WINAPI xw_loc(void *t, UINT fl, LPWSTR f, UINT n, int *i, UINT *o)
{
    XI *x = XW(t); SFI262 s; UINT q = 0x1000 /* SHGFI_ICONLOCATION */ | 8 /* SHGFI_PIDL */ | (fl & 1 ? 2 : 0);
    if (!f || !n || !i) return E_INVALIDARG;
    memset(&s, 0, sizeof s);
    if (rex_SHGetFileInfoW((LPCWSTR)x->pidl, 0, &s, sizeof s, q) && s.szDisplayName[0]) { cpy(f, s.szDisplayName, (int)n); *i = s.iIcon; if (o) *o = 0; return S_OK; }
    cpy(f, x->key, (int)n); *i = 0; if (o) *o = 8 | 2;                       /* GIL_NOTFILENAME | GIL_PERINSTANCE */
    return S_OK;
}
static HRESULT xget(XI *x, HICON *l, HICON *s, UINT size)
{
    SFI262 i; int big = (int)LOWORD(size), sm = (int)HIWORD(size);
    if (l) { *l = NULL; memset(&i, 0, sizeof i); if (big && rex_SHGetFileInfoW((LPCWSTR)x->pidl, 0, &i, sizeof i, 0x108 | (big <= 16 ? 1 : 0))) *l = i.hIcon; }
    if (s) { *s = NULL; memset(&i, 0, sizeof i); if (sm && rex_SHGetFileInfoW((LPCWSTR)x->pidl, 0, &i, sizeof i, 0x108 | (sm <= 16 ? 1 : 0))) *s = i.hIcon; }
    return (l && *l) || (s && *s) ? S_OK : S_FALSE;
}
static HRESULT WINAPI xw_ext(void *t, LPCWSTR f, UINT n, HICON *l, HICON *s, UINT size) { (void)f; (void)n; return xget(XW(t), l, s, size); }
static HRESULT WINAPI xa_loc(void *t, UINT fl, LPSTR f, UINT n, int *i, UINT *o)
{
    WCHAR w[MAX_PATH]; HRESULT hr = xw_loc(&XA(t)->w, fl, w, MAX_PATH, i, o);
    if (hr == S_OK && !WideCharToMultiByte(CP_ACP, 0, w, -1, f, (int)n, NULL, NULL)) hr = E_FAIL;
    return hr;
}
static HRESULT WINAPI xa_ext(void *t, LPCSTR f, UINT n, HICON *l, HICON *s, UINT size) { (void)f; (void)n; return xget(XA(t), l, s, size); }
const void *const v_xw[] = { (const void *)xw_qi, (const void *)xw_ar, (const void *)xw_rl, (const void *)xw_loc, (const void *)xw_ext };
const void *const v_xa[] = { (const void *)xa_qi, (const void *)xa_ar, (const void *)xa_rl, (const void *)xa_loc, (const void *)xa_ext };
static HRESULT WINAPI sf_ui(void *t, HWND h, UINT n, const BYTE *const *p, const void *iid, UINT *res, void **out)
{
    FO *f = FROM(t, sf); XI *x; HRESULT hr; (void)res;
    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!n || !p || !p[0]) return E_INVALIDARG;
    {
        static const G262 data = { 0x0000010E, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
        typedef HRESULT (WINAPI *M)(void *, const BYTE *, UINT, const BYTE *const *, const void *, void **); typedef HRESULT (WINAPI *D)(HWND, const BYTE *, UINT, const BYTE *const *, void **); FARPROC q;
        if (menu262(iid)) { q = view262("RexItemMenu"); return q ? ((M)q)(t, f->pidl, n, p, iid, out) : E_NOINTERFACE; }
        if (is(iid, &data)) { q = view262("RexDataObject"); return q ? ((D)q)(h, f->pidl, n, p, out) : E_NOINTERFACE; }
    }
    if (!is(iid, &I_XIW) && !is(iid, &I_XIA)) return E_NOINTERFACE;
    if (n != 1) return E_INVALIDARG;
    x = (XI *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *x);
    if (!x) return E_OUTOFMEMORY;
    x->w = v_xw; x->a = v_xa; x->ref = 1; x->pidl = rex_ILCombine(f->pidl, p[0]);
    if (!x->pidl) { HeapFree(GetProcessHeap(), 0, x); return E_OUTOFMEMORY; }
    if (!itempath(f, p[0], x->key)) cpy(x->key, NAME(p[0]), MAX_PATH);
    hr = xqi(x, iid, out);
    xrl(x);
    return hr;
}
static HRESULT WINAPI si_icon(void *t, const BYTE *p, UINT fl, int *i)
{
    FO *f = FROM(t, si); BYTE *a; SFI262 s; DWORD_PTR r;
    if (!i || !p) return E_INVALIDARG;
    a = rex_ILCombine(f->pidl, p);
    if (!a) return E_OUTOFMEMORY;
    memset(&s, 0, sizeof s);
    r = rex_SHGetFileInfoW((LPCWSTR)a, 0, &s, sizeof s, 0x4000 | 8 | 1 | (fl & 1 ? 2 : 0));
    rex_CoTaskMemFree(a);
    if (!r) return S_FALSE;
    *i = s.iIcon;
    return S_OK;
}
static HRESULT WINAPI pf_class(void *t, G262 *g) { FO *f = FROM(t, pf); if (!g) return E_POINTER; *g = f->kind == F_DESK ? C_DESK : f->kind == F_COMP ? C_COMP : f->kind == F_NET ? C_NET : C_FSF; return S_OK; }
static HRESULT WINAPI pf_init(void *t, const BYTE *p) { (void)t; (void)p; return E_NOTIMPL; }        /* (made with its place already) */
static HRESULT WINAPI pf_cur(void *t, BYTE **o) { FO *f = FROM(t, pf); if (!o) return E_POINTER; *o = rex_ILClone(f->pidl); return *o ? S_OK : E_OUTOFMEMORY; }

/* ---- the columns -------------------------------------------------------- */
typedef struct { int fmt, cx; STRRET262 s; } DET;
static void num(ULONGLONG v, WCHAR *o)                                  /* 1,234,567 */
{
    WCHAR b[40], sep[8]; int n = 0, k = 0, i;
    if (!GetLocaleInfoW(LOCALE_USER_DEFAULT, LOCALE_STHOUSAND, sep, 8)) { sep[0] = ','; sep[1] = 0; }
    do { if (n && n % 3 == 0) b[k++] = sep[0]; b[k++] = (WCHAR)('0' + (int)(v % 10)); v /= 10; n++; } while (v);
    for (i = 0; i < k; i++) o[i] = b[k - 1 - i];
    o[k] = 0;
}
static void when(const FILETIME *ft, WCHAR *o)
{
    FILETIME l; SYSTEMTIME s; int n;
    o[0] = 0;
    if (!FileTimeToLocalFileTime(ft, &l) || !FileTimeToSystemTime(&l, &s)) return;
    n = GetDateFormatW(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &s, NULL, o, 40);
    if (n > 0) { o[n - 1] = ' '; if (!GetTimeFormatW(LOCALE_USER_DEFAULT, TIME_NOSECONDS, &s, NULL, o + n, 40)) o[n - 1] = 0; }
}
static HRESULT WINAPI sf_defcol(void *t, DWORD r, ULONG *s, ULONG *d) { (void)t; (void)r; if (s) *s = 0; if (d) *d = 0; return S_OK; }
static HRESULT WINAPI sf_colstate(void *t, UINT c, DWORD *s) { FO *f = FROM(t, sf); if (!s) return E_INVALIDARG; if (c > 3) return E_INVALIDARG; *s = (f->kind == F_COMP ? c >= 2 : c == 1) ? 0x12 : f->kind != F_COMP && c == 3 ? 0x13 : 0x11; return S_OK; }
static HRESULT WINAPI sf_det(void *t, const BYTE *p, UINT c, DET *d)
{
    static const WCHAR *const nf[4] = { L"Name", L"Size", L"Type", L"Date Modified" }, *const nc[4] = { L"Name", L"Type", L"Total Size", L"Free Space" }; static const BYTE wf[4] = { 30, 10, 20, 20 };
    FO *f = FROM(t, sf); int comp = f->kind == F_COMP; WCHAR w[MAX_PATH], b[120]; WIN32_FIND_DATAW fd; SFI262 s; BYTE *a;
    if (!d) return E_INVALIDARG;
    if (c > 3) return E_FAIL;
    d->fmt = (comp ? c >= 2 : c == 1) ? 1 : 0; d->cx = wf[c]; b[0] = 0;
    if (!p) return ret(&d->s, comp ? nc[c] : nf[c]);
    if (!CB(p) || !OURS(p)) return E_INVALIDARG;
    if (c == 0) return sf_name(t, p, 1, &d->s);
    if (c == (comp ? 1U : 2U)) {
        a = rex_ILCombine(f->pidl, p);
        if (!a) return E_OUTOFMEMORY;
        memset(&s, 0, sizeof s);
        if (KIND(p) == K_ROOT && NAME(p)[1] == ':') { UINT k = dtype(NAME(p)); cpy(s.szTypeName, k == DRIVE_REMOVABLE ? L"Floppy Disk" : k == DRIVE_CDROM ? L"CD Drive" : k == DRIVE_REMOTE ? L"Network Drive" : k == DRIVE_RAMDISK ? L"RAM Disk" : L"Local Disk", 80); }
        else rex_SHGetFileInfoW((LPCWSTR)a, 0, &s, sizeof s, 0x400 | 8);
        rex_CoTaskMemFree(a);
        return ret(&d->s, s.szTypeName);
    }
    if (comp) {
        DWORD sc, bs, fc, tc; UINT k = dtype(NAME(p)); char r[4]; ULONGLONG v;
        r[0] = (char)NAME(p)[0]; r[1] = ':'; r[2] = '\\'; r[3] = 0;
        if (k != DRIVE_REMOVABLE && k != DRIVE_CDROM && GetDiskFreeSpaceA(r, &sc, &bs, &fc, &tc)) { v = (ULONGLONG)(c == 2 ? tc : fc) * sc * bs / 1048576UL; num(v, b); lstrcatW(b, L" MB"); }
        return ret(&d->s, b);
    }
    if (KIND(p) == K_ITEM && itempath(f, p, w) && find1(w, &fd)) {
        if (c == 3) when(&fd.ftLastWriteTime, b);
        else if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) { num((((ULONGLONG)fd.nFileSizeHigh << 32 | fd.nFileSizeLow) + 1023) / 1024, b); lstrcatW(b, L" KB"); }
    }
    return ret(&d->s, b);
}
typedef struct { G262 f; DWORD pid; } SCID;
typedef struct { WORD vt, r1, r2, r3; union { BSTR s; ULONGLONG u; double d; LONG l; } v; } VAR;
static HRESULT WINAPI sf_scid(void *t, UINT c, SCID *s) { FO *f = FROM(t, sf); static const BYTE pd[4] = { 10, 12, 4, 14 }; if (!s || c > 3 || (f->kind == F_COMP && c)) return E_INVALIDARG; s->f = F_STG; s->pid = pd[c]; return S_OK; }
static HRESULT WINAPI sf_detx(void *t, const BYTE *p, const SCID *s, VAR *v)
{
    FO *f = FROM(t, sf); WCHAR w[MAX_PATH]; WIN32_FIND_DATAW d; STRRET262 r; HRESULT hr; FILETIME *ft, l; SFI262 i; BYTE *a;
    if (!p || !s || !v) return E_INVALIDARG;
    memset(v, 0, sizeof *v);
    if (!is(&s->f, &F_STG)) return E_FAIL;
    if (s->pid == 10) { hr = sf_name(t, p, 1, &r); if (hr != S_OK) return hr; v->vt = 8; v->v.s = rex_SysAllocString(r.u.w); rex_CoTaskMemFree(r.u.w); return v->v.s ? S_OK : E_OUTOFMEMORY; }
    if (s->pid == 4) { a = rex_ILCombine(f->pidl, p); if (!a) return E_OUTOFMEMORY; memset(&i, 0, sizeof i); rex_SHGetFileInfoW((LPCWSTR)a, 0, &i, sizeof i, 0x408); rex_CoTaskMemFree(a); v->vt = 8; v->v.s = rex_SysAllocString(i.szTypeName); return v->v.s ? S_OK : E_OUTOFMEMORY; }
    if (s->pid < 12 || s->pid > 16 || KIND(p) != K_ITEM) return E_FAIL;
    if (!itempath(f, p, w) || !find1(w, &d)) return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
    if (s->pid == 12) { v->vt = 21; v->v.u = (ULONGLONG)d.nFileSizeHigh << 32 | d.nFileSizeLow; return S_OK; }
    if (s->pid == 13) { v->vt = 19; v->v.l = (LONG)d.dwFileAttributes; return S_OK; }
    ft = s->pid == 14 ? &d.ftLastWriteTime : s->pid == 15 ? &d.ftCreationTime : &d.ftLastAccessTime;
    FileTimeToLocalFileTime(ft, &l);
    v->vt = 7; v->v.d = ((double)l.dwHighDateTime * 4294967296.0 + (double)l.dwLowDateTime) / 864000000000.0 - 109205.0;      /* days since 30 December 1899 */
    return S_OK;
}
static HRESULT WINAPI sf_no1(void *t, void *a) { (void)t; (void)a; return E_NOTIMPL; }                  /* a search GUID, a list of searches */

const void *const v_sf[] = { (const void *)sf_qi, (const void *)sf_ar, (const void *)sf_rl, (const void *)sf_parse, (const void *)sf_enum, (const void *)sf_bind, (const void *)sf_bindstg, (const void *)sf_cmp,
    (const void *)sf_view, (const void *)sf_attr, (const void *)sf_ui, (const void *)sf_name, (const void *)sf_rename,
    (const void *)sf_no1, (const void *)sf_no1, (const void *)sf_defcol, (const void *)sf_colstate, (const void *)sf_detx, (const void *)sf_det, (const void *)sf_scid };
const void *const v_pf[] = { (const void *)pf_qi, (const void *)pf_ar, (const void *)pf_rl, (const void *)pf_class, (const void *)pf_init, (const void *)pf_cur };
const void *const v_si[] = { (const void *)si_qi, (const void *)si_ar, (const void *)si_rl, (const void *)si_icon };

/* ---- functions over it --------------------------------------------------- */
static FARPROC h262(const char *fn) { HMODULE m = GetModuleHandleA("SHELL32.DLL"); if (!m) m = LoadLibraryA("SHELL32.DLL"); return m ? GetProcAddress(m, fn) : NULL; }
HRESULT WINAPI rex_SHGetDesktopFolder(void **f);
typedef struct { const void *const *v; } ANY;
REXAPI HRESULT WINAPI rex_SHBindToObject(void *sf, const BYTE *p, void *bc, const void *iid, void **out)
{
    typedef HRESULT (WINAPI *P)(void *, const BYTE *, void *, const void *, void **); typedef HRESULT (WINAPI *Q)(void *, const void *, void **); typedef ULONG (WINAPI *R)(void *);
    P h = (P)h262("SHBindToObject"); void *d = NULL; HRESULT hr;
    if (h) return h(sf, p, bc, iid, out);
    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!sf) { hr = rex_SHGetDesktopFolder(&d); if (hr < 0) return hr; sf = d; }
    hr = p && CB(p) ? ((P)((ANY *)sf)->v[5])(sf, p, bc, iid, out) : ((Q)((ANY *)sf)->v[0])(sf, iid, out);
    if (d) ((R)((ANY *)d)->v[2])(d);
    return hr;
}
REXAPI HRESULT WINAPI rex_SHGetRealIDL(void *sf, const BYTE *p, BYTE **out)
{
    typedef HRESULT (WINAPI *P)(void *, const BYTE *, BYTE **); P h = (P)h262("SHGetRealIDL");
    if (h) return h(sf, p, out);
    if (!out || !p) return E_INVALIDARG;
    *out = rex_ILClone(p);                                                  /* the lists here are always the real ones */
    return *out ? S_OK : E_OUTOFMEMORY;
}
REXAPI HRESULT WINAPI rex_SHGetDataFromIDListW(void *sf, const BYTE *p, int fmt, void *buf, int cb)
{
    typedef HRESULT (WINAPI *P)(void *, const BYTE *, int, void *, int); P h = (P)h262("SHGetDataFromIDListW"); WCHAR w[MAX_PATH]; FO *f; WIN32_FIND_DATAW d;
    if (h) return h(sf, p, fmt, buf, cb);
    if (!sf || !p || !buf) return E_INVALIDARG;
    f = FROM(sf, sf);
    if (((ANY *)sf)->v != v_sf || !OURS(p) || fmt != 1 /* SHGDFIL_FINDDATA */ || cb < (int)sizeof d) return E_INVALIDARG;
    if (KIND(p) != K_ITEM || !itempath(f, p, w) || !find1(w, &d)) return E_INVALIDARG;
    memcpy(buf, &d, sizeof d);
    return S_OK;
}
REXAPI HRESULT WINAPI rex_SHGetDataFromIDListA(void *sf, const BYTE *p, int fmt, void *buf, int cb)
{
    typedef HRESULT (WINAPI *P)(void *, const BYTE *, int, void *, int); P h = (P)h262("SHGetDataFromIDListA"); WIN32_FIND_DATAW d; WIN32_FIND_DATAA *a = (WIN32_FIND_DATAA *)buf; HRESULT hr;
    if (h) return h(sf, p, fmt, buf, cb);
    if (!buf || cb < (int)sizeof *a) return E_INVALIDARG;
    hr = rex_SHGetDataFromIDListW(sf, p, fmt, &d, sizeof d);
    if (hr != S_OK) return hr;
    memset(a, 0, sizeof *a); memcpy(a, &d, (size_t)((BYTE *)d.cFileName - (BYTE *)&d));
    WideCharToMultiByte(CP_ACP, 0, d.cFileName, -1, a->cFileName, MAX_PATH, NULL, NULL); WideCharToMultiByte(CP_ACP, 0, d.cAlternateFileName, -1, a->cAlternateFileName, 14, NULL, NULL);
    return S_OK;
}
