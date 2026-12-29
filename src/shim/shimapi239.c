/*
 * shimapi239.c - RetroExtender shim, batch 239: the shell's items and property stores
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows Vista gave the shell's tree of folders a second face: every file,
 * drive and folder is an IShellItem, several of them an IShellItemArray, and
 * what is known about one (its size, its dates, the version of a program)
 * stands in an IPropertyStore.  File dialogs give items back, "Open with",
 * jump lists and file lists take them.
 *
 * Here they stand on the older face: the system's own IShellFolder from
 * Windows 95 on, the folders of shimapi262.c on Windows NT 3.x.
 *
 *   IShellItem2          with IPersistIDList, IParentAndItem, IShellItemImageFactory
 *                        BindToHandler: the folder, its view, IContextMenu / IDataObject / IExtractIcon ...
 *                        (what the folder's GetUIObjectOf has), a stream, the items in it, the property store
 *   IShellItemArray      with IEnumShellItems
 *   IPropertyStore       in memory; of a file: name, path, kind, size, dates, version; of a shortcut: its link's
 *                        own where the system has one (Windows 7); of a window
 *
 *   shell32   SHCreateItemFromParsingName SHCreateItemFromIDList SHCreateItemWithParent
 *             SHCreateItemFromRelativeName SHCreateItemInKnownFolder SHGetKnownFolderItem
 *             SHCreateShellItem SHGetIDListFromObject SHGetItemFromObject SHGetItemFromDataObject
 *             SHGetNameFromIDList SHCreateShellItemArray SHCreateShellItemArrayFromDataObject
 *             SHCreateShellItemArrayFromIDLists SHCreateShellItemArrayFromShellItem
 *             SHGetPropertyStoreFromParsingName SHGetPropertyStoreFromIDList SHGetPropertyStoreForWindow
 *             SHBindToFolderIDListParent(Ex) SHDefExtractIconA/W SHCreateStdEnumFmtEtc
 *             SHQueryRecycleBinA/W SHEmptyRecycleBinA/W SHDoDragDrop SHGetFolderPathEx
 *   propsys   PSCreateMemoryPropertyStore
 *   shlwapi   IStream_Read IStream_Write IStream_Reset IStream_Size
 */
#define REXAPI
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "../common/rexlegacy.h"

typedef struct { DWORD a; WORD b, c; BYTE d[8]; } G239;
#define SHG(n) { n, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }
static const G239 I_UNK = SHG(0), I_SF = SHG(0x000214E6UL), I_XIW = SHG(0x000214FAUL), I_DATA = SHG(0x0000010EUL), I_PFILE = SHG(0x0000010BUL), I_LINKW = SHG(0x000214F9UL), C_LINK = SHG(0x00021401UL),
    I_ITEM = { 0x43826D1EUL, 0xE718, 0x42EE, { 0xBC, 0x55, 0xA1, 0xE2, 0x61, 0xC3, 0x7B, 0xFE } }, I_ITEM2 = { 0x7E9FB0D3UL, 0x919F, 0x4307, { 0xAB, 0x2E, 0x9B, 0x18, 0x60, 0x31, 0x0C, 0x93 } },
    I_ARR = { 0xB63EA76DUL, 0x1F85, 0x456F, { 0xA1, 0x9C, 0x48, 0x15, 0x9E, 0xFA, 0x85, 0x8B } }, I_ENUM = { 0x70629033UL, 0xE363, 0x4A28, { 0xA5, 0x67, 0x0D, 0xB7, 0x80, 0x06, 0xE6, 0xD7 } },
    I_PIDL = { 0x1079ACFCUL, 0x29BD, 0x11D3, { 0x8E, 0x0D, 0x00, 0xC0, 0x4F, 0x68, 0x37, 0xD5 } }, I_PF2 = { 0x1AC3D9F0UL, 0x175C, 0x11D1, { 0x95, 0xBE, 0x00, 0x60, 0x97, 0x97, 0xEA, 0x4F } },
    I_PAI = { 0xB3A4B685UL, 0xB685, 0x4805, { 0x99, 0xD9, 0x5D, 0xEA, 0xD2, 0x87, 0x32, 0x36 } }, I_IMG = { 0xBCC18B79UL, 0xBA16, 0x442F, { 0x80, 0xC4, 0x8A, 0x59, 0xC3, 0x0C, 0x46, 0x3B } },
    I_STORE = { 0x886D8EEBUL, 0x8CF2, 0x4446, { 0x8D, 0x02, 0xCD, 0xBA, 0x1D, 0xBD, 0xCF, 0x99 } }, I_CACHE = { 0x3017056DUL, 0x9A91, 0x4E90, { 0x93, 0x7D, 0x74, 0x6C, 0x72, 0xAB, 0xBF, 0x4F } }, I_CAPS = { 0xC8E2D566UL, 0x186E, 0x4D49, { 0xBF, 0x41, 0x69, 0x09, 0xEA, 0xD5, 0x6A, 0xCC } },
    B_FOLDER = { 0x3981E224UL, 0xF559, 0x11D3, { 0x8E, 0x3A, 0x00, 0xC0, 0x4F, 0x68, 0x37, 0xD5 } }, B_UI = { 0x3981E225UL, 0xF559, 0x11D3, { 0x8E, 0x3A, 0x00, 0xC0, 0x4F, 0x68, 0x37, 0xD5 } },
    B_VIEW = { 0x3981E226UL, 0xF559, 0x11D3, { 0x8E, 0x3A, 0x00, 0xC0, 0x4F, 0x68, 0x37, 0xD5 } }, B_STG = { 0x3981E227UL, 0xF559, 0x11D3, { 0x8E, 0x3A, 0x00, 0xC0, 0x4F, 0x68, 0x37, 0xD5 } },
    B_TARGET = { 0x3981E228UL, 0xF559, 0x11D3, { 0x8E, 0x3A, 0x00, 0xC0, 0x4F, 0x68, 0x37, 0xD5 } }, B_STREAM = { 0x1CEBB3ABUL, 0x7C10, 0x499A, { 0xA4, 0x17, 0x92, 0xCA, 0x16, 0xC4, 0xCB, 0x83 } },
    B_ENUM = { 0x94F60519UL, 0x2850, 0x4924, { 0xAA, 0x5A, 0xD1, 0x5E, 0x84, 0x86, 0x80, 0x39 } }, B_STORE = { 0x0384E1A4UL, 0x1523, 0x439C, { 0xA4, 0xC8, 0xAB, 0x91, 0x10, 0x52, 0xF5, 0x86 } },
    B_DATA = { 0xB8C0BD9FUL, 0xED24, 0x455C, { 0x83, 0xE6, 0xD5, 0x39, 0x0C, 0x4F, 0xE8, 0xC4 } },
    F_STG = { 0xB725F130UL, 0x47EF, 0x101A, { 0xA5, 0xF1, 0x02, 0x60, 0x8C, 0x9E, 0xEB, 0xAC } }, F_PATH = { 0xE3E0584CUL, 0xB788, 0x4A5A, { 0xBB, 0x20, 0x7F, 0x5A, 0x44, 0xC9, 0xAC, 0xDD } },
    F_SHELL = { 0x28636AA6UL, 0x953D, 0x11D2, { 0xB5, 0xD6, 0x00, 0xC0, 0x4F, 0xD9, 0x18, 0xD0 } }, F_EXT = { 0xE4F10A3CUL, 0x49E6, 0x405D, { 0x82, 0x88, 0xA2, 0x3B, 0xD4, 0xEE, 0xAA, 0x6C } },
    F_FNAME = { 0x41CF5AE0UL, 0xF75A, 0x4806, { 0xBD, 0x87, 0x59, 0xC7, 0xD9, 0x24, 0x8E, 0xB9 } }, F_VER = { 0x0CEF7D53UL, 0xFA64, 0x11D1, { 0xA2, 0x03, 0x00, 0x00, 0xF8, 0x1F, 0xED, 0xEE } },
    F_DOC = { 0xD5CDD502UL, 0x2E9C, 0x101B, { 0x93, 0x97, 0x08, 0x00, 0x2B, 0x2C, 0xF9, 0xAE } }, F_COPY = { 0x64440492UL, 0x4C8B, 0x11D1, { 0x8B, 0x70, 0x08, 0x00, 0x36, 0xB1, 0x1A, 0x03 } },
    F_LINK = { 0xB9B4B3FCUL, 0x2B51, 0x4A42, { 0xB5, 0xD8, 0x32, 0x41, 0x46, 0xAF, 0xCF, 0x25 } };
static int is(const void *r, const G239 *g) { return !memcmp(r, g, 16); }

#define EFAIL ((HRESULT)0x80004005L)
#define EPTR ((HRESULT)0x80004003L)
#define EARG ((HRESULT)0x80070057L)
#define EMEM ((HRESULT)0x8007000EL)
#define ENOI ((HRESULT)0x80004002L)
#define ENOIMP ((HRESULT)0x80004001L)
#define EUNEXP ((HRESULT)0x8000FFFFL)
#define EDENIED ((HRESULT)0x80030005L)                                  /* STG_E_ACCESSDENIED */
#define W32(e) ((HRESULT)(0x80070000UL | (e)))
#define VT(p) (*(void *const **)(p))
#define REL(p) (((ULONG (WINAPI *)(void *))VT(p)[2])(p))
#define ADD(p) (((ULONG (WINAPI *)(void *))VT(p)[1])(p))
#define QI(p, i, o) (((HRESULT (WINAPI *)(void *, const void *, void **))VT(p)[0])(p, i, (void **)(o)))
#define FAIL(hr) ((hr) < 0)

/* what other parts of REXSHIM have: each asks the system first */
void *WINAPI rex_CoTaskMemAlloc(SIZE_T n); void WINAPI rex_CoTaskMemFree(void *p);
void *WINAPI rex_ILClone(const void *p); void *WINAPI rex_ILCombine(const void *a, const void *b); void *WINAPI rex_ILFindLastID(const void *p); BOOL WINAPI rex_ILRemoveLastID(void *p); void WINAPI rex_ILFree(void *p);
HRESULT WINAPI rex_SHGetDesktopFolder(void **out); HRESULT WINAPI rex_SHBindToParent(const void *pidl, const void *iid, void **out, const void **last); LONG WINAPI rex_SHParseDisplayName(LPCWSTR name, void *bc, void **pidl, ULONG in, ULONG *out);
BYTE *WINAPI rex_SHSimpleIDListFromPath(LPCWSTR p); HRESULT WINAPI rex_SHGetKnownFolderPath(const void *id, DWORD fl, HANDLE tok, LPWSTR *path);
HRESULT WINAPI rex_PropVariantCopy(void *d, const void *s); HRESULT WINAPI rex_PropVariantClear(void *v);
HRESULT WINAPI rex_SHCreateStreamOnFileW(LPCWSTR f, DWORD mode, void **out); HRESULT WINAPI rex_CoCreateInstance(const void *cls, void *outer, DWORD ctx, const void *iid, void **out);
HANDLE WINAPI rex_FindFirstFileW(LPCWSTR p, WIN32_FIND_DATAW *d); BOOL WINAPI rex_FindClose(HANDLE h); DWORD WINAPI rex_GetFileAttributesW(LPCWSTR p);
DWORD WINAPI rex_GetFileVersionInfoSizeW(LPCWSTR f, LPDWORD z); BOOL WINAPI rex_GetFileVersionInfoW(LPCWSTR f, DWORD z, DWORD n, LPVOID b); BOOL WINAPI rex_VerQueryValueW(LPCVOID b, LPCWSTR k, LPVOID *v, UINT *n);
typedef struct { HICON icon; int iicon; DWORD attr; WCHAR name[MAX_PATH]; WCHAR type[80]; } SFI239; DWORD_PTR WINAPI rex_SHGetFileInfoW(LPCWSTR p, DWORD a, SFI239 *s, UINT cb, UINT fl);
HICON rexsh_extract_icon(LPCWSTR file, int idx, int cx, int cy);
HBITMAP WINAPI rex_CreateDIBSection(HDC dc, const BITMAPINFO *bi, UINT use, void **bits, HANDLE sec, DWORD off); HGDIOBJ WINAPI rex_SelectObject(HDC dc, HGDIOBJ o); BOOL WINAPI rex_DeleteObject(HGDIOBJ o); BOOL WINAPI rex_DeleteDC(HDC dc); BOOL WINAPI rex_GdiFlush(void);
BOOL WINAPI rex_DrawIconEx(HDC dc, int x, int y, HICON ic, int cx, int cy, UINT step, HBRUSH bg, UINT fl);

static int len(const WCHAR *s) { int n = 0; while (s && s[n]) n++; return n; }
static WCHAR *dup(const WCHAR *s) { int n = (len(s) + 1) * (int)sizeof(WCHAR); WCHAR *d = (WCHAR *)rex_CoTaskMemAlloc(n); if (d) { if (s) memcpy(d, s, n); else d[0] = 0; } return d; }
static void *get(DWORD n) { return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n); }
static void put(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
static UINT cbil(const void *p) { UINT n = 2; const BYTE *b = (const BYTE *)p; while (*(const WORD *)b) { n += *(const WORD *)b; b += *(const WORD *)b; } return n; }
static FARPROC sys(const char *fn) { return rexl_proc("SHELL32.DLL", fn); }
static CRITICAL_SECTION g_cs; static LONG g_csi;
static void lock(void) { rexl_cs_once(&g_csi, &g_cs); EnterCriticalSection(&g_cs); }
static void unlock(void) { LeaveCriticalSection(&g_cs); }

/* ======================================================================== */
/*  Property stores                                                         */
/* ======================================================================== */
typedef struct { G239 f; DWORD pid; } KEY;
typedef struct { USHORT vt, r1, r2, r3; union { ULONGLONG q; void *p; DWORD d; struct { ULONG n; void *p; } a; } u; } PV;                                                /* PROPVARIANT */
typedef struct { KEY k; PV v; int state; } PROP;
typedef struct { const void *const *v; const void *const *caps; LONG ref; int n, max, ro; PROP *p; void *link; WCHAR *file; } PS;                                        /* link: a shortcut that stands behind it, IPropertyStore of its own */
#define PSC(t) ((PS *)((BYTE *)(t) - (size_t)&((PS *)0)->caps))
static ULONG WINAPI ps_ar(PS *t) { return (ULONG)rexl_add(&t->ref, 1); }
static ULONG WINAPI ps_rl(PS *t)
{
    LONG r = rexl_add(&t->ref, -1); int i;
    if (!r) { for (i = 0; i < t->n; i++) rex_PropVariantClear(&t->p[i].v); put(t->p); put(t->file); put(t); }
    return (ULONG)r;
}
static HRESULT WINAPI ps_qi(PS *t, const void *iid, void **out)
{
    if (!out) return EPTR;
    *out = NULL;
    if (is(iid, &I_UNK) || is(iid, &I_STORE) || is(iid, &I_CACHE)) *out = &t->v; else if (is(iid, &I_CAPS)) *out = &t->caps; else return ENOI;
    ps_ar(t);
    return S_OK;
}
static PROP *find(PS *t, const KEY *k) { int i; for (i = 0; i < t->n; i++) if (!memcmp(&t->p[i].k, k, sizeof *k)) return &t->p[i]; return NULL; }
static PROP *slot(PS *t, const KEY *k)
{
    PROP *p = find(t, k);
    if (p) return p;
    if (t->n == t->max) { PROP *q = (PROP *)get((DWORD)(t->max + 16) * sizeof *q); if (!q) return NULL; if (t->n) memcpy(q, t->p, t->n * sizeof *q); put(t->p); t->p = q; t->max += 16; }
    p = &t->p[t->n++]; memset(p, 0, sizeof *p); p->k = *k;
    return p;
}
static HRESULT WINAPI ps_count(PS *t, DWORD *n) { if (!n) return EPTR; lock(); *n = (DWORD)t->n; unlock(); return S_OK; }
static HRESULT WINAPI ps_at(PS *t, DWORD i, KEY *k) { HRESULT hr = EARG; if (!k) return EPTR; lock(); if (i < (DWORD)t->n) { *k = t->p[i].k; hr = S_OK; } unlock(); return hr; }
static HRESULT WINAPI ps_get(PS *t, const KEY *k, PV *v)
{
    PROP *p; HRESULT hr = S_OK;
    if (!k || !v) return EPTR;
    memset(v, 0, sizeof *v); lock(); p = find(t, k); if (p) hr = rex_PropVariantCopy(v, &p->v); unlock();                                                                /* (not there: VT_EMPTY, and that is a success) */
    return hr;
}
static HRESULT setv(PS *t, const KEY *k, const PV *v, int state)
{
    PROP *p; PV c; HRESULT hr;
    memset(&c, 0, sizeof c); hr = rex_PropVariantCopy(&c, v); if (FAIL(hr)) return hr;
    lock(); p = slot(t, k); if (p) { rex_PropVariantClear(&p->v); p->v = c; p->state = state; } unlock();
    if (!p) rex_PropVariantClear(&c);
    return p ? S_OK : EMEM;
}
static HRESULT WINAPI ps_set(PS *t, const KEY *k, const PV *v) { if (!k || !v) return EPTR; if (t->ro) return EDENIED; return setv(t, k, v, 1 /* PSC_DIRTY */); }
static HRESULT WINAPI ps_commit(PS *t) { return t->ro ? EDENIED : S_OK; }
static HRESULT WINAPI ps_state(PS *t, const KEY *k, int *s) { PROP *p; if (!k || !s) return EPTR; lock(); p = find(t, k); *s = p ? p->state : 0; unlock(); return p ? S_OK : W32(ERROR_NOT_FOUND); }
static HRESULT WINAPI ps_getst(PS *t, const KEY *k, PV *v, int *s) { if (!s) return EPTR; if (ps_state(t, k, s) != S_OK) *s = 0; return ps_get(t, k, v); }
static HRESULT WINAPI ps_setst(PS *t, const KEY *k, int s) { PROP *p; if (!k) return EPTR; if (t->ro) return EDENIED; lock(); p = find(t, k); if (p) p->state = s; unlock(); return p ? S_OK : W32(ERROR_NOT_FOUND); }
static HRESULT WINAPI ps_setvs(PS *t, const KEY *k, const PV *v, int s) { if (!k || !v) return EPTR; if (t->ro) return EDENIED; return setv(t, k, v, s); }
static const void *const v_ps[] = { ps_qi, ps_ar, ps_rl, ps_count, ps_at, ps_get, ps_set, ps_commit, ps_state, ps_getst, ps_setst, ps_setvs };                          /* IPropertyStoreCache: IPropertyStore and four more */
static HRESULT WINAPI pc_qi(void *t, const void *iid, void **out) { return ps_qi(PSC(t), iid, out); }
static ULONG WINAPI pc_ar(void *t) { return ps_ar(PSC(t)); }
static ULONG WINAPI pc_rl(void *t) { return ps_rl(PSC(t)); }
static HRESULT WINAPI pc_writable(void *t, const KEY *k) { (void)k; return PSC(t)->ro ? S_FALSE : S_OK; }
static const void *const v_pc[] = { pc_qi, pc_ar, pc_rl, pc_writable };
static PS *ps_new(void) { PS *t = (PS *)get(sizeof *t); if (t) { t->v = v_ps; t->caps = v_pc; t->ref = 1; } return t; }
static void s_str(PS *t, const G239 *f, DWORD pid, const WCHAR *s) { KEY k; PV v; if (!s || !s[0]) return; k.f = *f; k.pid = pid; memset(&v, 0, sizeof v); v.vt = 31 /* VT_LPWSTR */; v.u.p = (void *)s; setv(t, &k, &v, 0); }
static void s_num(PS *t, const G239 *f, DWORD pid, USHORT vt, ULONGLONG n) { KEY k; PV v; k.f = *f; k.pid = pid; memset(&v, 0, sizeof v); v.vt = vt; v.u.q = n; setv(t, &k, &v, 0); }
static ULONGLONG ft64(const FILETIME *f) { return (ULONGLONG)f->dwHighDateTime << 32 | f->dwLowDateTime; }
REXAPI HRESULT WINAPI rex_PSCreateMemoryPropertyStore(const void *iid, void **out)
{
    PS *t; HRESULT hr;
    if (!out) return EPTR;
    *out = NULL; t = ps_new(); if (!t) return EMEM;
    hr = ps_qi(t, iid, out); ps_rl(t);
    return hr;
}
/* ---- the names of the properties: "System.Size" is {B725F130-...} 12 --------- */
#include "propkeys.h"
#define NOPROP ((HRESULT)0x8002802BL)                                   /* TYPE_E_ELEMENTNOTFOUND */
static int same(const char *a, int n, const WCHAR *w) { int i; for (i = 0; i < n; i++) if ((a[i] | 32) != (w[i] < 128 ? (w[i] | 32) : 0)) return 0; return !w[n]; }
static int ends(const char *n, int k, const char *t) { int l = lstrlenA(t); return k >= l && !memcmp(n + k - l, t, l); }
/* the kind of value a property holds, by its name: the ones a program is likely to coerce */
static USHORT kindof(const char *n, int k)
{
    int d; for (d = k; d > 0 && n[d - 1] != '.'; d--) ; n += d; k -= d;
    if ((k > 2 && n[0] == 'I' && n[1] == 's' && n[2] < 'a') || (k > 3 && !memcmp(n, "Has", 3) && n[3] < 'a')) return 11;                                            /* VT_BOOL */
    if (!memcmp(n, "Date", 4) && k > 4 && n[4] < 'a') return 64;                                                                                                     /* VT_FILETIME */
    if (ends(n, k, "Keywords") || ends(n, k, "Author") || ends(n, k, "Artist") || ends(n, k, "Genre") || ends(n, k, "Kind") || ends(n, k, "Contributors")) return 0x1000 | 31;      /* VT_VECTOR | VT_LPWSTR */
    if ((k == 4 && !memcmp(n, "Size", 4)) || ends(n, k, "Duration") || ends(n, k, "Capacity") || ends(n, k, "FreeSpace") || ends(n, k, "FileAllocationSize")) return 21;            /* VT_UI8 */
    if (ends(n, k, "Attributes") || ends(n, k, "Count") || ends(n, k, "Rating") || ends(n, k, "Width") || ends(n, k, "Height") || ends(n, k, "Rate") || ends(n, k, "Bitrate") || ends(n, k, "Year") || ends(n, k, "TrackNumber") || ends(n, k, "BitDepth") || ends(n, k, "Quality")) return 19;      /* VT_UI4 */
    return 31;
}
/* the entry after p: its name, the length of that and its number; NULL at the end */
static const char *entry(const char *p, int *k, DWORD *pid) { const char *q = p; if (!*p) return NULL; while (*q != '=') q++; *k = (int)(q - p); for (*pid = 0, q++; *q != ';'; q++) *pid = *pid * 10 + *q - '0'; return q + 1; }
static const char *byname(const WCHAR *w, KEY *key, int *len_)
{
    int i, k; const char *p, *q; DWORD pid;
    static const char sy[] = "system.";
    for (i = 0; i < 7; i++) if (!w[i] || (w[i] | 32) != (sy[i] | 32)) return NULL;
    for (i = 0; i < (int)(sizeof PROPKEYS / sizeof PROPKEYS[0]); i++) for (p = PROPKEYS[i].n; (q = entry(p, &k, &pid)) != NULL; p = q) if (same(p, k, w + 7)) { key->f = PROPKEYS[i].f; key->pid = pid; if (len_) *len_ = k; return p; }
    return NULL;
}
static const char *bykey(const KEY *key, int *len_)
{
    int i, k; const char *p, *q; DWORD pid;
    for (i = 0; i < (int)(sizeof PROPKEYS / sizeof PROPKEYS[0]); i++) if (is(&key->f, &PROPKEYS[i].f)) for (p = PROPKEYS[i].n; (q = entry(p, &k, &pid)) != NULL; p = q) if (pid == key->pid) { *len_ = k; return p; }
    return NULL;
}
USHORT rexsh_prop_vt(const void *key) { int k; const char *p = bykey((const KEY *)key, &k); return p ? kindof(p, k) : 31; }      /* shimapi455.c */
static FARPROC psys(const char *fn) { return rexl_proc("PROPSYS.DLL", fn); }
REXAPI HRESULT WINAPI rex_PSGetPropertyKeyFromName(LPCWSTR n, KEY *key)
{ typedef HRESULT (WINAPI *P)(LPCWSTR, KEY *); P f = (P)psys("PSGetPropertyKeyFromName"); if (f) return f(n, key); if (!n || !key) return EARG; memset(key, 0, sizeof *key); return byname(n, key, NULL) ? S_OK : NOPROP; }
REXAPI HRESULT WINAPI rex_PSGetNameFromPropertyKey(const KEY *key, WCHAR **out)
{
    typedef HRESULT (WINAPI *P)(const KEY *, WCHAR **); P f = (P)psys("PSGetNameFromPropertyKey"); const char *p; int k, i; WCHAR *w;
    if (f) return f(key, out);
    if (!out) return EPTR;
    *out = NULL; if (!key) return EARG;
    p = bykey(key, &k); if (!p) return NOPROP;
    w = (WCHAR *)rex_CoTaskMemAlloc((k + 8) * sizeof(WCHAR)); if (!w) return EMEM;
    memcpy(w, L"System.", 14); for (i = 0; i < k; i++) w[7 + i] = (WCHAR)p[i]; w[7 + k] = 0; *out = w;
    return S_OK;
}
/* "{B725F130-47EF-101A-A5F1-02608C9EEBAC} 12" */
REXAPI HRESULT WINAPI rex_PSStringFromPropertyKey(const KEY *k, LPWSTR out, UINT cch)
{
    typedef HRESULT (WINAPI *P)(const KEY *, LPWSTR, UINT); P f = (P)psys("PSStringFromPropertyKey"); WCHAR w[64]; const BYTE *d; int n;
    if (f) return f(k, out, cch);
    if (!out) return EPTR;
    if (cch) out[0] = 0;
    if (!k) return W32(ERROR_INSUFFICIENT_BUFFER);
    d = k->f.d; wsprintfW(w, L"{%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X} %lu", k->f.a, k->f.b, k->f.c, d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7], k->pid);
    n = lstrlenW(w) + 1; if ((UINT)n > cch) return W32(ERROR_INSUFFICIENT_BUFFER);
    memcpy(out, w, n * sizeof(WCHAR));
    return S_OK;
}
static int hexn(const WCHAR **s, int n, DWORD *v) { for (*v = 0; n > 0; n--, (*s)++) { WCHAR c = **s; int h = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; if (h < 0) return 0; *v = *v << 4 | (DWORD)h; } return 1; }
REXAPI HRESULT WINAPI rex_PSPropertyKeyFromString(LPCWSTR s, KEY *k)
{
    typedef HRESULT (WINAPI *P)(LPCWSTR, KEY *); P f = (P)psys("PSPropertyKeyFromString"); DWORD v; int i, neg = 0;
    if (f) return f(s, k);
    if (!s || !k) return EPTR;
    memset(k, 0, sizeof *k);
    if (*s++ != '{' || !hexn(&s, 8, &k->f.a) || *s++ != '-' || !hexn(&s, 4, &v) || *s++ != '-') return EARG;
    k->f.b = (WORD)v; if (!hexn(&s, 4, &v) || *s++ != '-') return EARG;
    k->f.c = (WORD)v; for (i = 0; i < 8; i++) { if (i == 2 && *s++ != '-') return EARG; if (!hexn(&s, 2, &v)) return EARG; k->f.d[i] = (BYTE)v; }
    if (*s++ != '}') return EARG;
    while (*s == ' ' || *s == ',') s++;
    if (*s == '-') { neg = 1; s++; }
    if (*s < '0' || *s > '9') return EARG;
    while (*s >= '0' && *s <= '9') k->pid = k->pid * 10 + *s++ - '0';
    if (neg) k->pid = 0 - k->pid;
    return S_OK;
}
HRESULT WINAPI rex_PropVariantChangeType(void *d, const void *s, int fl, USHORT vt);
/* a value in the form the property has: text becomes a number, one text a list of one */
REXAPI HRESULT WINAPI rex_PSCoerceToCanonicalValue(const KEY *key, PV *v)
{
    typedef HRESULT (WINAPI *P)(const KEY *, PV *); P f = (P)psys("PSCoerceToCanonicalValue"); const char *p; int k; USHORT t; PV n; HRESULT hr;
    if (f) return f(key, v);
    if (!key || !v) return EARG;
    if (!v->vt) return S_OK;
    p = bykey(key, &k); if (!p) return NOPROP;
    t = kindof(p, k); if (v->vt == t || (t == 31 && v->vt == 8)) { if (v->vt != 8) return S_OK; }
    memset(&n, 0, sizeof n);
    if (t == (0x1000 | 31)) {
        WCHAR **l; if (v->vt != 31 && v->vt != 8) return (HRESULT)0x80020005L;
        l = (WCHAR **)rex_CoTaskMemAlloc(sizeof *l); if (!l) return EMEM;
        l[0] = dup((WCHAR *)v->u.p); n.vt = t; n.u.a.n = 1; n.u.a.p = l; hr = S_OK;
    } else hr = rex_PropVariantChangeType(&n, v, 0, t);
    if (FAIL(hr)) return hr;
    rex_PropVariantClear(v); *v = n;
    return S_OK;
}
REXAPI HRESULT WINAPI rex_InitPropVariantFromFileTime(const FILETIME *t, PV *v)
{ typedef HRESULT (WINAPI *P)(const FILETIME *, PV *); P f = (P)psys("InitPropVariantFromFileTime"); if (f) return f(t, v); if (!v) return EPTR; memset(v, 0, sizeof *v); if (!t) return EARG; v->vt = 64; v->u.q = ft64(t); return S_OK; }
/* the values of a file: what the shell's columns know of it, and the strings of its version */
static void version(PS *t, const WCHAR *path)
{
    static const struct { const WCHAR *n; const G239 *f; DWORD pid; } v[] = { { L"FileDescription", &F_VER, 3 }, { L"InternalName", &F_VER, 5 }, { L"OriginalFilename", &F_VER, 6 }, { L"ProductName", &F_VER, 7 }, { L"ProductVersion", &F_VER, 8 }, { L"CompanyName", &F_DOC, 15 }, { L"LegalCopyright", &F_COPY, 11 } };
    DWORD z = 0, n = rex_GetFileVersionInfoSizeW(path, &z), *tr; BYTE *b; UINT k; int i; WCHAR key[80], num[40]; void *s;
    if (!n || n > 0x100000UL) return;
    b = (BYTE *)get(n + 16); if (!b) return;
    if (rex_GetFileVersionInfoW(path, 0, n, b)) {
        if (rex_VerQueryValueW(b, L"\\", &s, &k) && k >= 52) { DWORD *q = (DWORD *)s; wsprintfW(num, L"%u.%u.%u.%u", HIWORD(q[2]), LOWORD(q[2]), HIWORD(q[3]), LOWORD(q[3])); s_str(t, &F_VER, 4, num); }
        if (rex_VerQueryValueW(b, L"\\VarFileInfo\\Translation", (void **)&tr, &k) && k >= 4)
            for (i = 0; i < 7; i++) { wsprintfW(key, L"\\StringFileInfo\\%04x%04x\\", LOWORD(*tr), HIWORD(*tr)); lstrcatW(key, v[i].n); if (rex_VerQueryValueW(b, key, &s, &k) && k) s_str(t, v[i].f, v[i].pid, (const WCHAR *)s); }
    }
    put(b);
}
static void filevalues(PS *t, const WCHAR *path)
{
    WIN32_FIND_DATAW d; HANDLE h; const WCHAR *leaf = path, *q, *dot = NULL; int dir = 0; SFI239 sfi;
    for (q = path; *q; q++) if (*q == '\\' && q[1]) leaf = q + 1;
    for (q = leaf; *q; q++) if (*q == '.') dot = q;
    s_str(t, &F_STG, 10, leaf); s_str(t, &F_FNAME, 100, leaf); s_str(t, &F_PATH, 6, path); s_str(t, &F_SHELL, 30, path); s_str(t, &F_SHELL, 24, leaf);
    h = rex_FindFirstFileW(path, &d);
    if (h != INVALID_HANDLE_VALUE) {
        rex_FindClose(h); dir = (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        if (!dir) s_num(t, &F_STG, 12, 21 /* VT_UI8 */, (ULONGLONG)d.nFileSizeHigh << 32 | d.nFileSizeLow);
        s_num(t, &F_STG, 13, 19 /* VT_UI4 */, d.dwFileAttributes);
        s_num(t, &F_STG, 14, 64 /* VT_FILETIME */, ft64(&d.ftLastWriteTime)); if (ft64(&d.ftCreationTime)) s_num(t, &F_STG, 15, 64, ft64(&d.ftCreationTime)); if (ft64(&d.ftLastAccessTime)) s_num(t, &F_STG, 16, 64, ft64(&d.ftLastAccessTime));
    }
    if (dot && !dir) { s_str(t, &F_EXT, 100, dot); s_str(t, &F_SHELL, 11, dot); } else if (dir) s_str(t, &F_SHELL, 11, L"Directory");
    memset(&sfi, 0, sizeof sfi); if (rex_SHGetFileInfoW(path, 0, &sfi, sizeof sfi, 0x400 /* SHGFI_TYPENAME */)) s_str(t, &F_STG, 4, sfi.type);
    if (dot && !dir && (!lstrcmpiW(dot, L".exe") || !lstrcmpiW(dot, L".dll") || !lstrcmpiW(dot, L".sys") || !lstrcmpiW(dot, L".ocx") || !lstrcmpiW(dot, L".cpl"))) version(t, path);
}
static int is_link(const WCHAR *p) { int n = len(p); return n > 4 && !lstrcmpiW(p + n - 4, L".lnk"); }
/* a shortcut: its own store where there is one, else where it points to among the values of the file */
static HRESULT open_link(const WCHAR *path, DWORD mode, void **link)
{
    void *pf; HRESULT hr;
    *link = NULL; hr = rex_CoCreateInstance(&C_LINK, NULL, 1, &I_LINKW, link); if (FAIL(hr)) return hr;
    hr = QI(*link, &I_PFILE, &pf); if (!FAIL(hr)) { hr = ((HRESULT (WINAPI *)(void *, const WCHAR *, DWORD))VT(pf)[5])(pf, path, mode); REL(pf); }
    if (FAIL(hr)) { REL(*link); *link = NULL; }
    return hr;
}
#define GPS_RW 2
static HRESULT filestore(const WCHAR *path, DWORD fl, const void *iid, void **out)
{
    PS *t; HRESULT hr; void *l = NULL;
    *out = NULL;
    if (rex_GetFileAttributesW(path) == 0xFFFFFFFFUL) return W32(ERROR_FILE_NOT_FOUND);
    if (is_link(path) && !FAIL(open_link(path, (fl & GPS_RW) ? 2 : 0, &l))) {
        hr = QI(l, iid, out);                                                                                                                                          /* (IPropertyStore of the shortcut: Windows 7's, REXSHIM's) */
        if (!FAIL(hr)) { REL(l); return hr; }
    }
    if (fl & GPS_RW) { if (l) REL(l); return EDENIED; }                                                                                                                /* no property handler that could write this kind of file */
    t = ps_new(); if (!t) { if (l) REL(l); return EMEM; }
    if (!(fl & 1 /* GPS_HANDLERPROPERTIESONLY */)) filevalues(t, path);
    if (l) { WCHAR w[MAX_PATH]; if (((HRESULT (WINAPI *)(void *, WCHAR *, int, void *, DWORD))VT(l)[3])(l, w, MAX_PATH, NULL, 0) == S_OK) s_str(t, &F_LINK, 2, w); REL(l); }
    t->ro = 1; hr = ps_qi(t, iid, out); ps_rl(t);
    return hr;
}
/* The store of a window: what the task bar of Windows 7 reads (the program's
 * identity).  Kept with the window until it goes. */
REXAPI HRESULT WINAPI rex_SHGetPropertyStoreForWindow(HWND w, const void *iid, void **out)
{
    typedef HRESULT (WINAPI *P)(HWND, const void *, void **); P f = (P)sys("SHGetPropertyStoreForWindow"); static struct { HWND w; PS *s; } *tab; static int n; int i, k = -1; PS *t = NULL; HRESULT hr;
    if (f) return f(w, iid, out);
    if (!out) return EPTR;
    *out = NULL; if (!IsWindow(w)) return W32(ERROR_INVALID_WINDOW_HANDLE);
    lock();
    for (i = 0; i < n; i++) { if (tab[i].w && !IsWindow(tab[i].w)) { ps_rl(tab[i].s); tab[i].w = NULL; } if (tab[i].w == w) t = tab[i].s; else if (!tab[i].w) k = i; }
    if (!t && (t = ps_new()) != NULL) {
        if (k < 0) { void *q = get((DWORD)(n + 16) * sizeof *tab); if (q) { if (n) memcpy(q, tab, n * sizeof *tab); put(tab); *(void **)&tab = q; k = n; n += 16; } }
        if (k >= 0) { tab[k].w = w; tab[k].s = t; ps_ar(t); }
    } else if (t) ps_ar(t);
    unlock();
    if (!t) return EMEM;
    hr = ps_qi(t, iid, out); ps_rl(t);
    return hr;
}

/* ======================================================================== */
/*  An item                                                                 */
/* ======================================================================== */
typedef struct { const void *const *v; const void *const *pid; const void *const *pai; const void *const *img; LONG ref; void *il; WCHAR *path; PS *vals; } IT;       /* path: the one it was made of, when it need not be there (a file to be saved) */
#define ITM(t, m) ((IT *)((BYTE *)(t) - (size_t)&((IT *)0)->m))
extern const void *const v239_item[], *const v239_ipid[], *const v239_ipai[], *const v239_iimg[];
static IT *it_new(void *il, const WCHAR *path)                         /* il is taken over */
{
    IT *t;
    if (!il) return NULL;
    t = (IT *)get(sizeof *t); if (!t) { rex_ILFree(il); return NULL; }
    t->v = v239_item; t->pid = v239_ipid; t->pai = v239_ipai; t->img = v239_iimg; t->ref = 1; t->il = il;
    if (path) { DWORD n = (DWORD)(len(path) + 1) * sizeof(WCHAR); t->path = (WCHAR *)get(n); if (t->path) memcpy(t->path, path, n); }
    return t;
}
static ULONG WINAPI it_ar(IT *t) { return (ULONG)rexl_add(&t->ref, 1); }
static ULONG WINAPI it_rl(IT *t) { LONG r = rexl_add(&t->ref, -1); if (!r) { rex_ILFree(t->il); put(t->path); if (t->vals) ps_rl(t->vals); put(t); } return (ULONG)r; }
static HRESULT WINAPI it_qi(IT *t, const void *iid, void **out)
{
    if (!out) return EPTR;
    *out = NULL;
    if (is(iid, &I_UNK) || is(iid, &I_ITEM) || is(iid, &I_ITEM2)) *out = &t->v; else if (is(iid, &I_PIDL)) *out = &t->pid; else if (is(iid, &I_PAI)) *out = &t->pai; else if (is(iid, &I_IMG)) *out = &t->img; else return ENOI;
    it_ar(t);
    return S_OK;
}
typedef struct { UINT type; union { WCHAR *w; UINT off; char c[MAX_PATH]; } u; } STR;                                                                                 /* STRRET */
static HRESULT strret(const STR *s, const void *child, WCHAR **out)
{
    const char *a; int n;
    *out = NULL;
    if (s->type == 0) { *out = s->u.w; return s->u.w ? S_OK : EFAIL; }                                                                                               /* (task memory, as the caller frees it) */
    a = s->type == 1 ? (const char *)child + s->u.off : s->u.c; n = MultiByteToWideChar(CP_ACP, 0, a, -1, NULL, 0);
    *out = (WCHAR *)rex_CoTaskMemAlloc(n * sizeof(WCHAR)); if (!*out) return EMEM;
    MultiByteToWideChar(CP_ACP, 0, a, -1, *out, n);
    return S_OK;
}
static HRESULT parent(const void *il, void **sf, const void **child) { return rex_SHBindToParent(il, &I_SF, sf, child); }
static DWORD attrs(const void *il, DWORD mask, HRESULT *phr)
{
    void *sf; const void *c; DWORD a = mask; HRESULT hr = parent(il, &sf, &c);
    if (!FAIL(hr)) { hr = ((HRESULT (WINAPI *)(void *, UINT, const void **, DWORD *))VT(sf)[9])(sf, 1, &c, &a); REL(sf); }
    if (phr) *phr = hr;
    return FAIL(hr) ? 0 : a;
}
#define A_FS 0x40000000UL
#define A_FOLDER 0x20000000UL
static HRESULT name(const void *il, const WCHAR *path, DWORD kind, WCHAR **out)
{
    void *sf; const void *c; STR s; HRESULT hr; WCHAR *p;
    *out = NULL;
    if (kind == 0x80058000UL /* SIGDN_FILESYSPATH */ || kind == 0x80068000UL /* SIGDN_URL */) {
        if (path) *out = dup(path);
        else {
            if (kind == 0x80058000UL && !(attrs(il, A_FS, NULL) & A_FS)) return EARG;
            hr = name(il, NULL, 0x80028000UL, out); if (FAIL(hr)) return hr;
        }
        if (!*out) return EMEM;
        if (kind == 0x80068000UL) {
            typedef HRESULT (WINAPI *P)(LPCWSTR, LPWSTR, DWORD *, DWORD); HRESULT WINAPI rex_UrlCreateFromPathW(LPCWSTR, LPWSTR, DWORD *, DWORD); DWORD n = 2100; WCHAR *u = (WCHAR *)rex_CoTaskMemAlloc(n * sizeof(WCHAR));
            if (!u) { rex_CoTaskMemFree(*out); *out = NULL; return EMEM; }
            hr = ((P)rex_UrlCreateFromPathW)(*out, u, &n, 0); rex_CoTaskMemFree(*out); *out = u; if (FAIL(hr)) { rex_CoTaskMemFree(u); *out = NULL; return hr; }
        }
        return S_OK;
    }
    if (path) {                                                          /* its name can be told without asking whether it is there */
        const WCHAR *q, *l = path; for (q = path; *q; q++) if (*q == '\\' && q[1]) l = q + 1;
        *out = dup(kind == 0x80028000UL || kind == 0x8004C000UL ? path : l); return *out ? S_OK : EMEM;
    }
    hr = parent(il, &sf, &c); if (FAIL(hr)) return hr;
    memset(&s, 0, sizeof s); hr = ((HRESULT (WINAPI *)(void *, const void *, DWORD, STR *))VT(sf)[11])(sf, c, kind & 0xFFFF, &s);                                       /* the low half of a SIGDN is the SHGDN */
    REL(sf);
    if (hr != S_OK) return FAIL(hr) ? hr : EFAIL;
    hr = strret(&s, c, &p); if (!FAIL(hr)) *out = p;
    return hr;
}
static HRESULT item_of(void *il, const WCHAR *path, const void *iid, void **out) { IT *t = it_new(il, path); HRESULT hr; *out = NULL; if (!t) return EMEM; hr = it_qi(t, iid, out); it_rl(t); return hr; }
static HRESULT bindto(const void *il, void *bc, const void *iid, void **out)       /* the object of a list: the desktop itself for the empty one */
{
    void *d; HRESULT hr = rex_SHGetDesktopFolder(&d);
    if (FAIL(hr)) return hr;
    hr = *(const WORD *)il ? ((HRESULT (WINAPI *)(void *, const void *, void *, const void *, void **))VT(d)[5])(d, il, bc, iid, out) : QI(d, iid, out);
    REL(d);
    return hr;
}
static HRESULT kids(const void *il, const void *iid, void **out); static HRESULT ui(void *sf, UINT n, const void **c, const void *iid, void **out);
static HRESULT WINAPI it_store(IT *t, DWORD fl, const void *iid, void **out);
static HRESULT ui(void *sf, UINT n, const void **c, const void *iid, void **out) { return ((HRESULT (WINAPI *)(void *, HWND, UINT, const void **, const void *, UINT *, void **))VT(sf)[10])(sf, NULL, n, c, iid, NULL, out); }
static HRESULT WINAPI it_bind(IT *t, void *bc, const void *bh, const void *iid, void **out)
{
    void *sf; const void *c; HRESULT hr; WCHAR *p;
    if (!out || !bh || !iid) return EPTR;
    *out = NULL;
    if (is(bh, &B_FOLDER)) return bindto(t->il, bc, iid, out);
    if (is(bh, &B_UI) || is(bh, &B_DATA)) { hr = parent(t->il, &sf, &c); if (FAIL(hr)) return hr; hr = ui(sf, 1, &c, iid, out); REL(sf); return hr; }
    if (is(bh, &B_VIEW)) { hr = bindto(t->il, bc, &I_SF, &sf); if (FAIL(hr)) return hr; hr = ((HRESULT (WINAPI *)(void *, HWND, const void *, void **))VT(sf)[8])(sf, NULL, iid, out); REL(sf); return hr; }
    if (is(bh, &B_STREAM) || is(bh, &B_STG)) {
        hr = parent(t->il, &sf, &c); if (!FAIL(hr)) { hr = ((HRESULT (WINAPI *)(void *, const void *, void *, const void *, void **))VT(sf)[6])(sf, c, bc, iid, out); REL(sf); if (!FAIL(hr)) return hr; }
        if (is(bh, &B_STG)) return hr;
        if (FAIL(name(t->il, t->path, 0x80058000UL, &p))) return hr;                                                                                                 /* (the shells before Windows Me have no stream for a file) */
        hr = rex_SHCreateStreamOnFileW(p, 0x20 /* STGM_READ | STGM_SHARE_DENY_WRITE */, &sf); rex_CoTaskMemFree(p); if (FAIL(hr)) return hr;
        hr = QI(sf, iid, out); REL(sf); return hr;
    }
    if (is(bh, &B_ENUM)) return kids(t->il, iid, out);
    if (is(bh, &B_STORE)) return it_store(t, 0, iid, out);
    if (is(bh, &B_TARGET)) {
        void *l, *il = NULL;
        if (FAIL(name(t->il, t->path, 0x80058000UL, &p))) return ENOI;
        hr = is_link(p) ? open_link(p, 0, &l) : ENOI; rex_CoTaskMemFree(p); if (FAIL(hr)) return hr;
        hr = ((HRESULT (WINAPI *)(void *, void **))VT(l)[4])(l, &il); REL(l);                                                                                        /* IShellLink::GetIDList */
        return FAIL(hr) || !il ? EFAIL : item_of(il, NULL, iid, out);
    }
    return ENOI;
}
static HRESULT WINAPI it_parent(IT *t, void **out)
{
    void *il;
    if (!out) return EPTR;
    *out = NULL; if (!*(const WORD *)t->il) return (HRESULT)0x800401E5L;                                                                                             /* MK_E_NOOBJECT: above the desktop there is nothing */
    il = rex_ILClone(t->il); if (!il) return EMEM;
    rex_ILRemoveLastID(il);
    return item_of(il, NULL, &I_ITEM, out);
}
static HRESULT WINAPI it_name(IT *t, DWORD kind, WCHAR **out) { if (!out) return EPTR; return name(t->il, t->path, kind, out); }
static HRESULT WINAPI it_attr(IT *t, DWORD mask, DWORD *out)
{
    DWORD a; HRESULT hr;
    if (!out) return EPTR;
    a = attrs(t->il, mask, &hr);
    if (FAIL(hr) && t->path) { a = A_FS & mask; hr = S_OK; }                                                                                                         /* a file still to be written */
    *out = a & mask;
    return FAIL(hr) ? hr : *out == mask ? S_OK : S_FALSE;
}
static HRESULT WINAPI it_cmp(IT *t, void *o, DWORD hint, int *order)
{
    void *a = NULL, *q, *d; HRESULT hr; int r = 0;
    if (!order) return EPTR;
    *order = 0; if (!o) return EPTR;
    hr = QI(o, &I_PIDL, &q);
    if (!FAIL(hr)) { hr = ((HRESULT (WINAPI *)(void *, void **))VT(q)[5])(q, &a); REL(q); }
    if (FAIL(hr)) return hr;
    hr = rex_SHGetDesktopFolder(&d);
    if (!FAIL(hr)) { hr = ((HRESULT (WINAPI *)(void *, LPARAM, const void *, const void *))VT(d)[7])(d, (LPARAM)(hint & 0xF0000000UL & ~0x20000000UL), t->il, a); REL(d); if (!FAIL(hr)) { r = (short)HRESULT_CODE(hr); hr = S_OK; } }
    rex_ILFree(a);
    if (r && (hint & 0x20000000UL /* SICHINT_TEST_FILESYSPATH_IF_NOT_EQUAL */)) {
        WCHAR *x, *y;
        if (!FAIL(name(t->il, t->path, 0x80058000UL, &x))) { if (!FAIL(((HRESULT (WINAPI *)(void *, DWORD, WCHAR **))VT(o)[5])(o, 0x80058000UL, &y))) { if (!lstrcmpiW(x, y)) r = 0; rex_CoTaskMemFree(y); } rex_CoTaskMemFree(x); }
    }
    *order = r < 0 ? -1 : r > 0;
    return FAIL(hr) ? hr : r ? S_FALSE : S_OK;
}
/* IShellItem2: the values */
static HRESULT WINAPI it_store(IT *t, DWORD fl, const void *iid, void **out)
{
    WCHAR *p; HRESULT hr; PS *s;
    if (!out) return EPTR;
    *out = NULL; hr = name(t->il, t->path, 0x80058000UL, &p);
    if (!FAIL(hr)) { hr = filestore(p, fl, iid, out); rex_CoTaskMemFree(p); return hr; }
    if (fl & GPS_RW) return EDENIED;
    s = ps_new(); if (!s) return EMEM;                                                                                                                               /* My Computer and the like: it has a name */
    if (!FAIL(name(t->il, NULL, 0, &p))) { s_str(s, &F_STG, 10, p); rex_CoTaskMemFree(p); } if (!FAIL(name(t->il, NULL, 0x80028000UL, &p))) { s_str(s, &F_SHELL, 30, p); rex_CoTaskMemFree(p); }
    s->ro = 1; hr = ps_qi(s, iid, out); ps_rl(s);
    return hr;
}
static HRESULT WINAPI it_store2(IT *t, DWORD fl, void *make, const void *iid, void **out) { (void)make; return it_store(t, fl, iid, out); }
static HRESULT WINAPI it_storek(IT *t, const KEY *k, UINT n, DWORD fl, const void *iid, void **out) { (void)k; (void)n; return it_store(t, fl, iid, out); }
static HRESULT WINAPI it_desc(IT *t, const KEY *k, const void *iid, void **out) { (void)t; (void)k; (void)iid; if (out) *out = NULL; return ENOIMP; }                 /* (lists of property descriptions: the property system's, PROPSYS.DLL) */
static HRESULT WINAPI it_update(IT *t, void *bc) { PS *s; (void)bc; lock(); s = t->vals; t->vals = NULL; unlock(); if (s) ps_rl(s); return S_OK; }
static HRESULT value(IT *t, const KEY *k, PV *v)
{
    HRESULT hr = S_OK; void *s = NULL; PS *was;
    memset(v, 0, sizeof *v); if (!k) return EPTR;
    if (!t->vals) { hr = it_store(t, 0, &I_STORE, &s); if (!FAIL(hr)) { lock(); was = t->vals; if (!was) { t->vals = (PS *)s; s = NULL; } unlock(); if (s) REL(s); } }
    if (FAIL(hr)) return hr;
    hr = ((HRESULT (WINAPI *)(void *, const KEY *, PV *))VT(t->vals)[5])(t->vals, k, v);
    return FAIL(hr) ? hr : v->vt ? S_OK : W32(ERROR_NOT_FOUND);
}
static HRESULT WINAPI it_prop(IT *t, const KEY *k, PV *v) { if (!v) return EPTR; return value(t, k, v); }
static HRESULT numv(IT *t, const KEY *k, ULONGLONG *n, USHORT only)
{
    PV v; HRESULT hr = value(t, k, &v);
    *n = 0; if (FAIL(hr)) return hr;
    switch (v.vt) {
    case 64: if (only != 64) hr = W32(ERROR_INVALID_DATA); else *n = v.u.q; break;
    case 21: case 20: *n = v.u.q; break;
    case 19: case 23: *n = v.u.d; break;
    case 3: case 22: *n = (ULONGLONG)(LONGLONG)(LONG)v.u.d; break;
    case 11: *n = (short)v.u.d ? 1 : 0; break;
    case 2: *n = (ULONGLONG)(LONGLONG)(short)v.u.d; break;
    case 18: *n = (USHORT)v.u.d; break;
    default: hr = (HRESULT)0x80020005L;                                                                                                                              /* DISP_E_TYPEMISMATCH */
    }
    if (only == 64 && v.vt != 64) hr = (HRESULT)0x80020005L;
    rex_PropVariantClear(&v);
    return hr;
}
static HRESULT WINAPI it_clsid(IT *t, const KEY *k, void *o) { PV v; HRESULT hr; if (!o) return EPTR; hr = value(t, k, &v); if (FAIL(hr)) return hr; if (v.vt == 72 && v.u.p) memcpy(o, v.u.p, 16); else hr = (HRESULT)0x80020005L; rex_PropVariantClear(&v); return hr; }
static HRESULT WINAPI it_time(IT *t, const KEY *k, FILETIME *o) { ULONGLONG n; HRESULT hr; if (!o) return EPTR; hr = numv(t, k, &n, 64); o->dwLowDateTime = (DWORD)n; o->dwHighDateTime = (DWORD)(n >> 32); return hr; }
static HRESULT WINAPI it_i4(IT *t, const KEY *k, int *o) { ULONGLONG n; HRESULT hr; if (!o) return EPTR; hr = numv(t, k, &n, 0); *o = (int)n; return hr; }
static HRESULT WINAPI it_u4(IT *t, const KEY *k, DWORD *o) { ULONGLONG n; HRESULT hr; if (!o) return EPTR; hr = numv(t, k, &n, 0); *o = (DWORD)n; if (!FAIL(hr) && n >> 32) return W32(ERROR_ARITHMETIC_OVERFLOW); return hr; }
static HRESULT WINAPI it_u8(IT *t, const KEY *k, ULONGLONG *o) { if (!o) return EPTR; return numv(t, k, o, 0); }
static HRESULT WINAPI it_bool(IT *t, const KEY *k, BOOL *o) { ULONGLONG n; HRESULT hr; if (!o) return EPTR; hr = numv(t, k, &n, 0); *o = n != 0; return hr; }
static HRESULT WINAPI it_str(IT *t, const KEY *k, WCHAR **o)
{
    PV v; HRESULT hr; WCHAR w[32];
    if (!o) return EPTR;
    *o = NULL; hr = value(t, k, &v); if (FAIL(hr)) return hr;
    if (v.vt == 31 || v.vt == 8) *o = dup((WCHAR *)v.u.p);
    else if (v.vt == 19 || v.vt == 3) { wsprintfW(w, v.vt == 19 ? L"%lu" : L"%ld", v.u.d); *o = dup(w); }
    else if (v.vt == 21 && !(v.u.q >> 32)) { wsprintfW(w, L"%lu", (DWORD)v.u.q); *o = dup(w); }
    else hr = (HRESULT)0x80020005L;
    if (!FAIL(hr) && !*o) hr = EMEM;
    rex_PropVariantClear(&v);
    return hr;
}
const void *const v239_item[] = { it_qi, it_ar, it_rl, it_bind, it_parent, it_name, it_attr, it_cmp, it_store, it_store2, it_storek, it_desc, it_update, it_prop, it_clsid, it_time, it_i4, it_str, it_u4, it_u8, it_bool };
/* IPersistIDList */
static HRESULT WINAPI ip_qi(void *t, const void *iid, void **o) { return it_qi(ITM(t, pid), iid, o); }
static ULONG WINAPI ip_ar(void *t) { return it_ar(ITM(t, pid)); }
static ULONG WINAPI ip_rl(void *t) { return it_rl(ITM(t, pid)); }
static HRESULT WINAPI ip_cls(void *t, void *o) { static const G239 C = { 0x9AC9FBE1UL, 0xE0A2, 0x4AD6, { 0xB4, 0xEE, 0xE2, 0x12, 0x01, 0x3E, 0xA9, 0x17 } }; (void)t; if (!o) return EPTR; memcpy(o, &C, 16); return S_OK; }      /* CLSID_ShellItem */
static HRESULT WINAPI ip_set(void *t, const void *il) { IT *i = ITM(t, pid); void *n; if (!il) return EARG; n = rex_ILClone(il); if (!n) return EMEM; it_update(i, NULL); rex_ILFree(i->il); i->il = n; put(i->path); i->path = NULL; return S_OK; }
static HRESULT WINAPI ip_get(void *t, void **out) { if (!out) return EPTR; *out = rex_ILClone(ITM(t, pid)->il); return *out ? S_OK : EMEM; }
const void *const v239_ipid[] = { ip_qi, ip_ar, ip_rl, ip_cls, ip_set, ip_get };
/* IParentAndItem */
static HRESULT WINAPI ia_qi(void *t, const void *iid, void **o) { return it_qi(ITM(t, pai), iid, o); }
static ULONG WINAPI ia_ar(void *t) { return it_ar(ITM(t, pai)); }
static ULONG WINAPI ia_rl(void *t) { return it_rl(ITM(t, pai)); }
static HRESULT WINAPI ia_set(void *t, const void *par, void *sf, const void *child) { void *n; HRESULT hr; (void)sf; if (!par || !child) return EARG; n = rex_ILCombine(par, child); if (!n) return EMEM; hr = ip_set(&ITM(t, pai)->pid, n); rex_ILFree(n); return hr; }
static HRESULT WINAPI ia_get(void *t, void **par, void **sf, void **child)
{
    IT *i = ITM(t, pai); void *f = NULL; const void *c; HRESULT hr = parent(i->il, &f, &c);
    if (par) *par = NULL; if (sf) *sf = NULL; if (child) *child = NULL;
    if (FAIL(hr)) return hr;
    if (par) { *par = rex_ILClone(i->il); if (*par) rex_ILRemoveLastID(*par); } if (child) *child = rex_ILClone(c);
    if (sf) *sf = f; else REL(f);
    return S_OK;
}
const void *const v239_ipai[] = { ia_qi, ia_ar, ia_rl, ia_set, ia_get };
/* IShellItemImageFactory: the icon in the size asked for, as a picture with transparency.  A thumbnail nobody can make here. */
static HRESULT WINAPI im_qi(void *t, const void *iid, void **o) { return it_qi(ITM(t, img), iid, o); }
static ULONG WINAPI im_ar(void *t) { return it_ar(ITM(t, img)); }
static ULONG WINAPI im_rl(void *t) { return it_rl(ITM(t, img)); }
static HBITMAP picture(HICON ic, int cx, int cy)
{   /* drawn on black and on white: what differs is how much shines through */
    BITMAPINFOHEADER h; HDC dc = CreateCompatibleDC(NULL); HBITMAP b[2]; DWORD *p[2]; int i, n = cx * cy, k; HGDIOBJ old;
    memset(&h, 0, sizeof h); h.biSize = sizeof h; h.biWidth = cx; h.biHeight = -cy; h.biPlanes = 1; h.biBitCount = 32; b[0] = b[1] = NULL;
    for (i = 0; i < 2 && dc; i++) {
        b[i] = rex_CreateDIBSection(dc, (const BITMAPINFO *)&h, DIB_RGB_COLORS, (void **)&p[i], NULL, 0); if (!b[i]) break;
        for (k = 0; k < n; k++) p[i][k] = i ? 0xFFFFFFUL : 0;
        old = rex_SelectObject(dc, b[i]); rex_DrawIconEx(dc, 0, 0, ic, cx, cy, 0, NULL, 3 /* DI_NORMAL */); rex_GdiFlush(); rex_SelectObject(dc, old);
    }
    if (b[0] && b[1]) for (k = 0; k < n; k++) { DWORD x = p[0][k] & 0xFFFFFFUL, y = p[1][k] & 0xFFFFFFUL; int a = 255 - ((int)(y >> 8 & 255) - (int)(x >> 8 & 255)); if (a < 0) a = 0; if (a > 255) a = 255; p[0][k] = (DWORD)a << 24 | (a ? x : 0); }
    if (b[1]) rex_DeleteObject(b[1]); if (b[0] && !b[1]) { rex_DeleteObject(b[0]); b[0] = NULL; }
    if (dc) rex_DeleteDC(dc);
    return b[0];
}
static HRESULT WINAPI im_get(void *t, SIZE z, DWORD fl, HBITMAP *out)
{
    IT *i = ITM(t, img); void *sf, *x = NULL; const void *c; HRESULT hr; WCHAR f[MAX_PATH]; int idx = 0; UINT k = 0; HICON ic = NULL, s2 = NULL;
    if (!out) return EPTR;
    *out = NULL; if (z.cx <= 0 || z.cy <= 0 || z.cx > 1024 || z.cy > 1024) return EARG;
    if (fl & 8 /* SIIGBF_THUMBNAILONLY */) return (HRESULT)0x8004B200L;                                                                                              /* WTS_E_FAILEDEXTRACTION */
    hr = parent(i->il, &sf, &c); if (FAIL(hr)) return hr;
    hr = ui(sf, 1, &c, &I_XIW, &x); REL(sf);
    if (!FAIL(hr) && x) {
        f[0] = 0; hr = ((HRESULT (WINAPI *)(void *, UINT, WCHAR *, UINT, int *, UINT *))VT(x)[3])(x, 2 /* GIL_FORSHELL */, f, MAX_PATH, &idx, &k);
        if (!FAIL(hr)) { if (!(k & 8 /* GIL_NOTFILENAME */)) ic = rexsh_extract_icon(f, idx, z.cx, z.cy);
            if (!ic) { ((HRESULT (WINAPI *)(void *, const WCHAR *, UINT, HICON *, HICON *, UINT))VT(x)[4])(x, f, (UINT)idx, &ic, &s2, (UINT)MAKELONG(z.cx, 16)); if (s2) DestroyIcon(s2); } }
        REL(x);
    }
    if (!ic) { SFI239 s; WCHAR *p; memset(&s, 0, sizeof s); if (!FAIL(name(i->il, i->path, 0x80058000UL, &p))) { if (rex_SHGetFileInfoW(p, 0, &s, sizeof s, 0x100 | (z.cx <= 16 ? 1 : 0))) ic = s.icon; rex_CoTaskMemFree(p); } }
    if (!ic) return EFAIL;
    *out = picture(ic, z.cx, z.cy); DestroyIcon(ic);
    return *out ? S_OK : EMEM;
}
const void *const v239_iimg[] = { im_qi, im_ar, im_rl, im_get };

/* ======================================================================== */
/*  Several items                                                           */
/* ======================================================================== */
typedef struct { const void *const *v; LONG ref; DWORD n; void **it; } AR;
typedef struct { const void *const *v; LONG ref; DWORD at; AR *a; } EN;
extern const void *const v239_arr[], *const v239_en[];
static AR *ar_new(DWORD n) { AR *a = (AR *)get(sizeof *a); if (!a) return NULL; a->v = v239_arr; a->ref = 1; a->it = (void **)get((n ? n : 1) * sizeof(void *)); if (!a->it) { put(a); return NULL; } return a; }
static ULONG WINAPI ar_ar(AR *t) { return (ULONG)rexl_add(&t->ref, 1); }
static ULONG WINAPI ar_rl(AR *t) { LONG r = rexl_add(&t->ref, -1); DWORD i; if (!r) { for (i = 0; i < t->n; i++) if (t->it[i]) REL(t->it[i]); put(t->it); put(t); } return (ULONG)r; }
static HRESULT WINAPI ar_qi(AR *t, const void *iid, void **o) { if (!o) return EPTR; *o = NULL; if (!is(iid, &I_UNK) && !is(iid, &I_ARR)) return ENOI; *o = t; ar_ar(t); return S_OK; }
static HRESULT WINAPI ar_bind(AR *t, void *bc, const void *bh, const void *iid, void **out)
{   /* what the parent folder makes of all of them together: a data object, a menu */
    void *sf = NULL, **il; const void **c; DWORD i; HRESULT hr = S_OK;
    if (!out || !bh) return EPTR;
    *out = NULL; if (!t->n) return EFAIL;
    if (!is(bh, &B_UI) && !is(bh, &B_DATA)) return ((HRESULT (WINAPI *)(void *, void *, const void *, const void *, void **))VT(t->it[0])[3])(t->it[0], bc, bh, iid, out);
    il = (void **)get(t->n * sizeof(void *)); c = (const void **)get(t->n * sizeof(void *)); if (!il || !c) { put(il); put((void *)c); return EMEM; }
    for (i = 0; i < t->n && !FAIL(hr); i++) { void *q, *f = NULL; hr = QI(t->it[i], &I_PIDL, &q); if (FAIL(hr)) break; hr = ((HRESULT (WINAPI *)(void *, void **))VT(q)[5])(q, &il[i]); REL(q); if (FAIL(hr)) break; if (!i) hr = parent(il[0], &sf, &c[0]); else c[i] = rex_ILFindLastID(il[i]); (void)f; }
    if (!FAIL(hr)) hr = ui(sf, t->n, c, iid, out);
    if (sf) REL(sf);
    for (i = 0; i < t->n; i++) if (il[i]) rex_ILFree(il[i]);
    put(il); put((void *)c);
    return hr;
}
static HRESULT WINAPI ar_store(AR *t, DWORD fl, const void *iid, void **out) { if (out) *out = NULL; if (!out) return EPTR; if (!t->n) return EFAIL; return t->n == 1 ? ((HRESULT (WINAPI *)(void *, DWORD, const void *, void **))VT(t->it[0])[8])(t->it[0], fl, iid, out) : ENOIMP; }
static HRESULT WINAPI ar_desc(AR *t, const KEY *k, const void *iid, void **out) { (void)t; (void)k; (void)iid; if (out) *out = NULL; return ENOIMP; }
static HRESULT WINAPI ar_attr(AR *t, DWORD how, DWORD mask, DWORD *out)
{
    DWORD i, a, all = 0xFFFFFFFFUL, any = 0; HRESULT hr;
    if (!out) return EPTR;
    *out = 0; if (!t->n) return EFAIL;
    for (i = 0; i < t->n; i++) { a = 0; hr = ((HRESULT (WINAPI *)(void *, DWORD, DWORD *))VT(t->it[i])[6])(t->it[i], mask, &a); if (FAIL(hr)) return hr; all &= a; any |= a; }
    *out = ((how & 3) == 2 /* SIATTRIBFLAGS_OR */ ? any : all) & mask;
    return *out == mask ? S_OK : S_FALSE;
}
static HRESULT WINAPI ar_count(AR *t, DWORD *n) { if (!n) return EPTR; *n = t->n; return S_OK; }
static HRESULT WINAPI ar_at(AR *t, DWORD i, void **out) { if (!out) return EPTR; *out = NULL; if (i >= t->n) return EFAIL; ADD(t->it[i]); *out = t->it[i]; return S_OK; }
static HRESULT enum_of(AR *a, DWORD at, const void *iid, void **out);
static HRESULT WINAPI ar_enum(AR *t, void **out) { if (!out) return EPTR; return enum_of(t, 0, &I_ENUM, out); }
const void *const v239_arr[] = { ar_qi, ar_ar, ar_rl, ar_bind, ar_store, ar_desc, ar_attr, ar_count, ar_at, ar_enum };
static ULONG WINAPI en_ar(EN *t) { return (ULONG)rexl_add(&t->ref, 1); }
static ULONG WINAPI en_rl(EN *t) { LONG r = rexl_add(&t->ref, -1); if (!r) { ar_rl(t->a); put(t); } return (ULONG)r; }
static HRESULT WINAPI en_qi(EN *t, const void *iid, void **o) { if (!o) return EPTR; *o = NULL; if (!is(iid, &I_UNK) && !is(iid, &I_ENUM)) return ENOI; *o = t; en_ar(t); return S_OK; }
static HRESULT WINAPI en_next(EN *t, ULONG n, void **o, ULONG *got) { ULONG k = 0; if (!o || (!got && n != 1)) return EARG; while (k < n && t->at < t->a->n) { ADD(t->a->it[t->at]); o[k++] = t->a->it[t->at++]; } if (got) *got = k; return k == n ? S_OK : S_FALSE; }
static HRESULT WINAPI en_skip(EN *t, ULONG n) { if (n > t->a->n - t->at) { t->at = t->a->n; return S_FALSE; } t->at += n; return S_OK; }
static HRESULT WINAPI en_reset(EN *t) { t->at = 0; return S_OK; }
static HRESULT WINAPI en_clone(EN *t, void **o) { if (!o) return EPTR; return enum_of(t->a, t->at, &I_ENUM, o); }
const void *const v239_en[] = { en_qi, en_ar, en_rl, en_next, en_skip, en_reset, en_clone };
static HRESULT enum_of(AR *a, DWORD at, const void *iid, void **out)
{
    EN *e = (EN *)get(sizeof *e); HRESULT hr;
    *out = NULL; if (!e) return EMEM;
    e->v = v239_en; e->ref = 1; e->at = at; e->a = a; ar_ar(a);
    hr = en_qi(e, iid, out); en_rl(e);
    return hr;
}
static HRESULT kids(const void *il, const void *iid, void **out)       /* the items in a folder */
{
    void *sf, *e = NULL, *c; HRESULT hr = bindto(il, NULL, &I_SF, &sf); AR *a; ULONG k; DWORD max = 0;
    if (FAIL(hr)) return hr;
    a = ar_new(0); if (!a) { REL(sf); return EMEM; }
    hr = ((HRESULT (WINAPI *)(void *, HWND, DWORD, void **))VT(sf)[4])(sf, NULL, 0x60 /* SHCONTF_FOLDERS | SHCONTF_NONFOLDERS */, &e);
    if (hr == S_OK && e) {
        while (((HRESULT (WINAPI *)(void *, ULONG, void **, ULONG *))VT(e)[3])(e, 1, &c, &k) == S_OK) {
            void *full = rex_ILCombine(il, c); IT *t = it_new(full, NULL);
            rex_ILFree(c); if (!t) break;
            if (a->n >= max) { void **q = (void **)get((max + 64) * sizeof *q); if (!q) { it_rl(t); break; } memcpy(q, a->it, a->n * sizeof *q); put(a->it); a->it = q; max += 64; }
            a->it[a->n++] = t;
        }
        REL(e);
    }
    REL(sf);
    if (!FAIL(hr)) hr = enum_of(a, 0, iid, out);
    ar_rl(a);
    return hr;
}

/* ======================================================================== */
/*  The functions                                                           */
/* ======================================================================== */
#define OUT0 if (!out) return EPTR; *out = NULL
REXAPI HRESULT WINAPI rex_SHCreateItemFromIDList(const void *il, const void *iid, void **out)
{
    typedef HRESULT (WINAPI *P)(const void *, const void *, void **); P f = (P)sys("SHCreateItemFromIDList"); void *c;
    if (f) return f(il, iid, out);
    OUT0; if (!il) return EARG;
    c = rex_ILClone(il); if (!c) return EMEM;
    return item_of(c, NULL, iid, out);
}
REXAPI HRESULT WINAPI rex_SHCreateItemFromParsingName(LPCWSTR n, void *bc, const void *iid, void **out)
{
    typedef HRESULT (WINAPI *P)(LPCWSTR, void *, const void *, void **); P f = (P)sys("SHCreateItemFromParsingName"); void *il = NULL; HRESULT hr;
    if (f) return f(n, bc, iid, out);
    OUT0; if (!n || !n[0]) return EARG;
    hr = rex_SHParseDisplayName(n, bc, &il, 0, NULL); if (FAIL(hr)) return hr;
    return il ? item_of(il, NULL, iid, out) : EFAIL;
}
/* for the file dialogs (shimapi16.c): the item of a path, whether the file is there or not */
void *rexsh_shell_item(LPCWSTR path)
{
    void *il = NULL, *o = NULL;
    if (!path || !path[0]) return NULL;
    if (!FAIL(rex_SHParseDisplayName(path, NULL, &il, 0, NULL)) && il) { item_of(il, NULL, &I_ITEM, &o); return o; }
    il = rex_SHSimpleIDListFromPath(path); if (!il) { BYTE *e = (BYTE *)rex_CoTaskMemAlloc(2); if (e) e[0] = e[1] = 0; il = e; }
    if (il) item_of(il, path, &I_ITEM, &o);
    return o;
}
void *rexsh_shell_items(void **it, DWORD n)                             /* their references are taken over */
{ AR *a = ar_new(n); DWORD i; if (!a) { for (i = 0; i < n; i++) if (it[i]) REL(it[i]); return NULL; } for (i = 0; i < n; i++) if (it[i]) a->it[a->n++] = it[i]; return a; }
static HRESULT folder_il(void *sf, void **il)                          /* the list of a folder: IPersistFolder2::GetCurFolder */
{ void *pf; HRESULT hr; *il = NULL; hr = QI(sf, &I_PF2, &pf); if (FAIL(hr)) return hr; hr = ((HRESULT (WINAPI *)(void *, void **))VT(pf)[5])(pf, il); REL(pf); return FAIL(hr) ? hr : *il ? S_OK : EFAIL; }
REXAPI HRESULT WINAPI rex_SHCreateItemWithParent(const void *par, void *sf, const void *child, const void *iid, void **out)
{
    typedef HRESULT (WINAPI *P)(const void *, void *, const void *, const void *, void **); P f = (P)sys("SHCreateItemWithParent"); void *own = NULL, *il; HRESULT hr;
    if (f) return f(par, sf, child, iid, out);
    OUT0; if (!child || (!par && !sf)) return EARG;
    if (!par) { hr = folder_il(sf, &own); if (FAIL(hr)) return hr; par = own; }
    il = rex_ILCombine(par, child); if (own) rex_ILFree(own);
    return il ? item_of(il, NULL, iid, out) : EMEM;
}
REXAPI HRESULT WINAPI rex_SHCreateShellItem(const void *par, void *sf, const void *item, void **out)
{
    typedef HRESULT (WINAPI *P)(const void *, void *, const void *, void **); P f = (P)sys("SHCreateShellItem"); void *c;
    if (f) return f(par, sf, item, out);
    OUT0; if (!item) return EARG;
    if (par || sf) return rex_SHCreateItemWithParent(par, sf, item, &I_ITEM, out);
    c = rex_ILClone(item); if (!c) return EMEM;
    return item_of(c, NULL, &I_ITEM, out);
}
REXAPI HRESULT WINAPI rex_SHGetIDListFromObject(void *o, void **out)
{
    typedef HRESULT (WINAPI *P)(void *, void **); P f = (P)sys("SHGetIDListFromObject"); void *q; HRESULT hr;
    if (f) return f(o, out);
    OUT0; if (!o) return ENOI;
    if (!FAIL(QI(o, &I_PIDL, &q))) { hr = ((HRESULT (WINAPI *)(void *, void **))VT(q)[5])(q, out); REL(q); return hr; }
    if (!FAIL(folder_il(o, out))) return S_OK;
    if (!FAIL(QI(o, &I_DATA, &q))) { void *it = NULL; HRESULT WINAPI rex_SHGetItemFromDataObject(void *, DWORD, const void *, void **); hr = rex_SHGetItemFromDataObject(q, 0x4 /* DOGIF_ONLY_IF_ONE */, &I_PIDL, &it); REL(q); if (!FAIL(hr)) { hr = ((HRESULT (WINAPI *)(void *, void **))VT(it)[5])(it, out); REL(it); } return hr; }
    return ENOI;
}
REXAPI HRESULT WINAPI rex_SHGetItemFromObject(void *o, const void *iid, void **out)
{
    typedef HRESULT (WINAPI *P)(void *, const void *, void **); P f = (P)sys("SHGetItemFromObject"); void *il; HRESULT hr;
    if (f) return f(o, iid, out);
    OUT0; hr = rex_SHGetIDListFromObject(o, &il);
    return FAIL(hr) ? hr : item_of(il, NULL, iid, out);
}
REXAPI HRESULT WINAPI rex_SHCreateItemFromRelativeName(void *par, LPCWSTR n, void *bc, const void *iid, void **out)
{
    typedef HRESULT (WINAPI *P)(void *, LPCWSTR, void *, const void *, void **); P f = (P)sys("SHCreateItemFromRelativeName"); void *il, *sf, *c = NULL, *all; HRESULT hr; ULONG eaten = 0;
    if (f) return f(par, n, bc, iid, out);
    OUT0; if (!par || !n) return EARG;
    hr = rex_SHGetIDListFromObject(par, &il); if (FAIL(hr)) return hr;
    hr = bindto(il, NULL, &I_SF, &sf);
    if (!FAIL(hr)) { hr = ((HRESULT (WINAPI *)(void *, HWND, void *, LPCWSTR, ULONG *, void **, ULONG *))VT(sf)[3])(sf, NULL, bc, n, &eaten, &c, NULL); REL(sf); }
    if (FAIL(hr) || !c) { rex_ILFree(il); return FAIL(hr) ? hr : EFAIL; }
    all = rex_ILCombine(il, c); rex_ILFree(il); rex_ILFree(c);
    return all ? item_of(all, NULL, iid, out) : EMEM;
}
/* My Computer, the network, the recycle bin and the Control Panel are folders of
 * the shell without a path: their class numbers are their names */
REXAPI HRESULT WINAPI rex_SHGetKnownFolderIDList(const void *id, DWORD fl, HANDLE tok, void **out)
{
    static const struct { G239 id; const WCHAR *n; } v[] = {
        { { 0x0AC0837CUL, 0xBBF8, 0x452A, { 0x85, 0x0D, 0x79, 0xD0, 0x8E, 0x66, 0x7C, 0xA7 } }, L"::{20D04FE0-3AEA-1069-A2D8-08002B30309D}" },
        { { 0xD20BEEC4UL, 0x5CA8, 0x4905, { 0xAE, 0x3B, 0xBF, 0x25, 0x1E, 0xA0, 0x9B, 0x53 } }, L"::{208D2C60-3AEA-1069-A2D7-08002B30309D}" },
        { { 0xB7534046UL, 0x3ECB, 0x4C18, { 0xBE, 0x4E, 0x64, 0xCD, 0x4C, 0xB7, 0xD6, 0xAC } }, L"::{645FF040-5081-101B-9F08-00AA002F954E}" },
        { { 0x82A74AEBUL, 0xAEB4, 0x465C, { 0xA0, 0x14, 0xD0, 0x97, 0xEE, 0x34, 0x6D, 0x63 } }, L"::{20D04FE0-3AEA-1069-A2D8-08002B30309D}\\::{21EC2020-3AEA-1069-A2DD-08002B30309D}" } };
    typedef HRESULT (WINAPI *P)(const void *, DWORD, HANDLE, void **); P f = (P)sys("SHGetKnownFolderIDList"); WCHAR *p = NULL; HRESULT hr; int i;
    if (f) return f(id, fl, tok, out);
    OUT0; if (!id) return EARG;
    for (i = 0; i < 4; i++) if (is(id, &v[i].id)) return rex_SHParseDisplayName(v[i].n, NULL, out, 0, NULL);
    hr = rex_SHGetKnownFolderPath(id, fl, tok, &p); if (FAIL(hr)) return hr;
    hr = rex_SHParseDisplayName(p, NULL, out, 0, NULL); rex_CoTaskMemFree(p);
    return hr;
}
REXAPI HRESULT WINAPI rex_SHGetKnownFolderItem(const void *id, DWORD fl, HANDLE tok, const void *iid, void **out)
{
    typedef HRESULT (WINAPI *P)(const void *, DWORD, HANDLE, const void *, void **); P f = (P)sys("SHGetKnownFolderItem"); void *il = NULL; HRESULT hr;
    if (f) return f(id, fl, tok, iid, out);
    OUT0; hr = rex_SHGetKnownFolderIDList(id, fl, tok, &il); if (FAIL(hr)) return hr;
    return il ? item_of(il, NULL, iid, out) : EFAIL;
}
REXAPI HRESULT WINAPI rex_SHCreateItemInKnownFolder(const void *id, DWORD fl, LPCWSTR n, const void *iid, void **out)
{
    typedef HRESULT (WINAPI *P)(const void *, DWORD, LPCWSTR, const void *, void **); P f = (P)sys("SHCreateItemInKnownFolder"); void *it; HRESULT hr;
    if (f) return f(id, fl, n, iid, out);
    OUT0; hr = rex_SHGetKnownFolderItem(id, fl, NULL, &I_ITEM, &it); if (FAIL(hr)) return hr;
    hr = n && n[0] ? rex_SHCreateItemFromRelativeName(it, n, NULL, iid, out) : QI(it, iid, out);
    REL(it);
    return hr;
}
REXAPI HRESULT WINAPI rex_SHGetNameFromIDList(const void *il, DWORD kind, WCHAR **out)
{ typedef HRESULT (WINAPI *P)(const void *, DWORD, WCHAR **); P f = (P)sys("SHGetNameFromIDList"); if (f) return f(il, kind, out); OUT0; if (!il) return EARG; return name(il, NULL, kind, out); }
REXAPI HRESULT WINAPI rex_SHGetPropertyStoreFromIDList(const void *il, DWORD fl, const void *iid, void **out)
{
    typedef HRESULT (WINAPI *P)(const void *, DWORD, const void *, void **); P f = (P)sys("SHGetPropertyStoreFromIDList"); void *it; HRESULT hr;
    if (f) return f(il, fl, iid, out);
    OUT0; hr = rex_SHCreateItemFromIDList(il, &I_ITEM2, &it); if (FAIL(hr)) return hr;
    hr = it_store((IT *)it, fl, iid, out); REL(it);
    return hr;
}
REXAPI HRESULT WINAPI rex_SHGetPropertyStoreFromParsingName(LPCWSTR n, void *bc, DWORD fl, const void *iid, void **out)
{
    typedef HRESULT (WINAPI *P)(LPCWSTR, void *, DWORD, const void *, void **); P f = (P)sys("SHGetPropertyStoreFromParsingName"); void *il = NULL; HRESULT hr;
    if (f) return f(n, bc, fl, iid, out);
    OUT0; if (!n) return EARG;
    hr = rex_SHParseDisplayName(n, bc, &il, 0, NULL); if (FAIL(hr)) return hr;
    hr = rex_SHGetPropertyStoreFromIDList(il, fl, iid, out); rex_ILFree(il);
    return hr;
}
REXAPI HRESULT WINAPI rex_SHCreateShellItemArrayFromShellItem(void *it, const void *iid, void **out)
{
    typedef HRESULT (WINAPI *P)(void *, const void *, void **); P f = (P)sys("SHCreateShellItemArrayFromShellItem"); AR *a; HRESULT hr;
    if (f) return f(it, iid, out);
    OUT0; if (!it) return EARG;
    a = ar_new(1); if (!a) return EMEM;
    ADD(it); a->it[0] = it; a->n = 1; hr = ar_qi(a, iid, out); ar_rl(a);
    return hr;
}
static HRESULT array(const void *par, UINT n, const void *const *c, AR **out)
{
    AR *a = ar_new(n); UINT i;
    *out = NULL; if (!a) return EMEM;
    for (i = 0; i < n; i++) { void *il = par ? rex_ILCombine(par, c[i]) : rex_ILClone(c[i]); IT *t = it_new(il, NULL); if (!t) { ar_rl(a); return EMEM; } a->it[a->n++] = t; }
    *out = a;
    return S_OK;
}
REXAPI HRESULT WINAPI rex_SHCreateShellItemArrayFromIDLists(UINT n, const void *const *il, void **out)
{ typedef HRESULT (WINAPI *P)(UINT, const void *const *, void **); P f = (P)sys("SHCreateShellItemArrayFromIDLists"); if (f) return f(n, il, out); OUT0; if (!n || !il) return EARG; return array(NULL, n, il, (AR **)out); }
REXAPI HRESULT WINAPI rex_SHCreateShellItemArray(const void *par, void *sf, UINT n, const void *const *c, void **out)
{
    typedef HRESULT (WINAPI *P)(const void *, void *, UINT, const void *const *, void **); P f = (P)sys("SHCreateShellItemArray"); void *own = NULL; HRESULT hr;
    if (f) return f(par, sf, n, c, out);
    OUT0; if ((!par && !sf) || !n || !c) return EARG;
    if (!par) { hr = folder_il(sf, &own); if (FAIL(hr)) return hr; par = own; }
    hr = array(par, n, c, (AR **)out); if (own) rex_ILFree(own);
    return hr;
}
/* A data object: the shell's own format with the item lists, or plain file names. */
typedef struct { CLIPFORMAT cf; void *td; DWORD aspect; LONG lindex; DWORD tymed; } FE;
typedef struct { DWORD tymed; HGLOBAL h; void *rel; } SM;
void WINAPI rex_ReleaseStgMedium(void *m); UINT WINAPI rex_DragQueryFileW(HANDLE h, UINT i, LPWSTR b, UINT n);
static HRESULT from_data(void *d, AR **out)
{
    static UINT cf; FE f; SM m; HRESULT hr; AR *a = NULL; UINT i, n;
    *out = NULL; if (!cf) cf = RegisterClipboardFormatA("Shell IDList Array");
    memset(&f, 0, sizeof f); memset(&m, 0, sizeof m); f.cf = (CLIPFORMAT)cf; f.aspect = 1; f.lindex = -1; f.tymed = 1 /* TYMED_HGLOBAL */;
    hr = ((HRESULT (WINAPI *)(void *, FE *, SM *))VT(d)[3])(d, &f, &m);
    if (!FAIL(hr) && m.tymed == 1 && m.h) {
        const UINT *c = (const UINT *)GlobalLock(m.h);                                                                                                               /* CIDA: count, offset of the folder, offsets of the items */
        if (c) { a = ar_new(c[0]); if (!a) hr = EMEM; for (i = 0; a && i < c[0]; i++) { IT *t = it_new(rex_ILCombine((const BYTE *)c + c[1], (const BYTE *)c + c[2 + i]), NULL); if (t) a->it[a->n++] = t; } GlobalUnlock(m.h); }
        rex_ReleaseStgMedium(&m);
    } else {
        memset(&m, 0, sizeof m); f.cf = CF_HDROP; hr = ((HRESULT (WINAPI *)(void *, FE *, SM *))VT(d)[3])(d, &f, &m); if (FAIL(hr)) return hr;
        if (m.tymed == 1 && m.h) { WCHAR w[MAX_PATH]; n = rex_DragQueryFileW(m.h, 0xFFFFFFFFUL, NULL, 0); a = ar_new(n); if (!a) hr = EMEM; for (i = 0; a && i < n; i++) if (rex_DragQueryFileW(m.h, i, w, MAX_PATH)) { void *t = rexsh_shell_item(w); if (t) a->it[a->n++] = t; } }
        rex_ReleaseStgMedium(&m);
    }
    if (a && !a->n) { ar_rl(a); a = NULL; hr = EFAIL; }
    *out = a;
    return FAIL(hr) ? hr : a ? S_OK : EFAIL;
}
REXAPI HRESULT WINAPI rex_SHCreateShellItemArrayFromDataObject(void *d, const void *iid, void **out)
{ typedef HRESULT (WINAPI *P)(void *, const void *, void **); P f = (P)sys("SHCreateShellItemArrayFromDataObject"); AR *a; HRESULT hr; if (f) return f(d, iid, out); OUT0; if (!d) return EARG; hr = from_data(d, &a); if (FAIL(hr)) return hr; hr = ar_qi(a, iid, out); ar_rl(a); return hr; }
REXAPI HRESULT WINAPI rex_SHGetItemFromDataObject(void *d, DWORD fl, const void *iid, void **out)
{
    typedef HRESULT (WINAPI *P)(void *, DWORD, const void *, void **); P f = (P)sys("SHGetItemFromDataObject"); AR *a; HRESULT hr;
    if (f) return f(d, fl, iid, out);
    OUT0; if (!d) return EARG;
    hr = from_data(d, &a); if (FAIL(hr)) return hr;
    if ((fl & 4 /* DOGIF_ONLY_IF_ONE */) && a->n != 1) hr = EFAIL;
    else if ((fl & 1 /* DOGIF_TRAVERSE_LINK */)) { hr = ((HRESULT (WINAPI *)(void *, void *, const void *, const void *, void **))VT(a->it[0])[3])(a->it[0], NULL, &B_TARGET, iid, out); if (FAIL(hr)) hr = QI(a->it[0], iid, out); }
    else hr = QI(a->it[0], iid, out);
    ar_rl(a);
    return hr;
}
REXAPI HRESULT WINAPI rex_SHBindToFolderIDListParentEx(void *root, const void *il, void *bc, const void *iid, void **out, const void **last)
{
    typedef HRESULT (WINAPI *P)(void *, const void *, void *, const void *, void **, const void **); P f = (P)sys("SHBindToFolderIDListParentEx"); void *d = root, *c; HRESULT hr; const void *l;
    if (f) return f(root, il, bc, iid, out, last);
    OUT0; if (!il) return EARG;
    if (!d) { hr = rex_SHGetDesktopFolder(&d); if (FAIL(hr)) return hr; }
    l = rex_ILFindLastID(il); if (last) *last = l;
    if (l == il) hr = QI(d, iid, out);
    else { c = rex_ILClone(il); if (!c) hr = EMEM; else { rex_ILRemoveLastID(c); hr = ((HRESULT (WINAPI *)(void *, const void *, void *, const void *, void **))VT(d)[5])(d, c, bc, iid, out); rex_ILFree(c); } }
    if (!root) REL(d);
    return hr;
}
REXAPI HRESULT WINAPI rex_SHBindToFolderIDListParent(void *root, const void *il, const void *iid, void **out, const void **last)
{ typedef HRESULT (WINAPI *P)(void *, const void *, const void *, void **, const void **); P f = (P)sys("SHBindToFolderIDListParent"); return f ? f(root, il, iid, out, last) : rex_SHBindToFolderIDListParentEx(root, il, NULL, iid, out, last); }
REXAPI HRESULT WINAPI rex_SHGetFolderPathEx(const void *id, DWORD fl, HANDLE tok, LPWSTR out, UINT cch)
{
    typedef HRESULT (WINAPI *P)(const void *, DWORD, HANDLE, LPWSTR, UINT); P f = (P)sys("SHGetFolderPathEx"); WCHAR *p = NULL; HRESULT hr; int n;
    if (f) return f(id, fl, tok, out, cch);
    if (!out || !cch) return EARG;
    out[0] = 0; hr = rex_SHGetKnownFolderPath(id, fl, tok, &p); if (FAIL(hr)) return hr;
    n = len(p); if ((UINT)n < cch) memcpy(out, p, (n + 1) * sizeof(WCHAR)); else hr = W32(ERROR_INSUFFICIENT_BUFFER);
    rex_CoTaskMemFree(p);
    return hr;
}

/* ---- icons of a file, by size -------------------------------------------- */
REXAPI HRESULT WINAPI rex_SHDefExtractIconW(LPCWSTR file, int idx, UINT fl, HICON *big, HICON *sml, UINT size)
{
    typedef HRESULT (WINAPI *P)(LPCWSTR, int, UINT, HICON *, HICON *, UINT); P f = (P)sys("SHDefExtractIconW"); WCHAR p[MAX_PATH]; int b = LOWORD(size), s = HIWORD(size);
    if (f) return f(file, idx, fl, big, sml, size);
    if (big) *big = NULL; if (sml) *sml = NULL;
    if (!file || !ExpandEnvironmentStringsW(file, p, MAX_PATH)) return EARG;
    if (rex_GetFileAttributesW(p) == 0xFFFFFFFFUL && !SearchPathW(NULL, p, NULL, MAX_PATH, p, NULL)) return EFAIL;                                                       /* cannot be read */
    if (!b) b = GetSystemMetrics(SM_CXICON); if (!s) s = 16;
    if (big) *big = rexsh_extract_icon(p, idx, b, b); if (sml) *sml = rexsh_extract_icon(p, idx, s, s);
    return (big && *big) || (sml && *sml) ? S_OK : S_FALSE;
}
REXAPI HRESULT WINAPI rex_SHDefExtractIconA(LPCSTR file, int idx, UINT fl, HICON *big, HICON *sml, UINT size)
{ typedef HRESULT (WINAPI *P)(LPCSTR, int, UINT, HICON *, HICON *, UINT); P f = (P)sys("SHDefExtractIconA"); WCHAR p[MAX_PATH]; if (f) return f(file, idx, fl, big, sml, size); if (!file || !MultiByteToWideChar(CP_ACP, 0, file, -1, p, MAX_PATH)) return EARG; return rex_SHDefExtractIconW(p, idx, fl, big, sml, size); }

/* ---- a list of formats --------------------------------------------------- */
typedef struct { const void *const *v; LONG ref; UINT n, at; FE *f; } EF;
extern const void *const v239_ef[];
static void *target(const void *t) { DWORD n; void *d; if (!t) return NULL; n = *(const DWORD *)t; d = rex_CoTaskMemAlloc(n); if (d) memcpy(d, t, n); return d; }                 /* DVTARGETDEVICE begins with its size */
static EF *ef_new(UINT n, const FE *f, UINT at)
{
    static const G239 none = SHG(0); EF *e = (EF *)get(sizeof *e); UINT i; (void)none;
    if (!e) return NULL;
    e->v = v239_ef; e->ref = 1; e->n = n; e->at = at; e->f = (FE *)get((n ? n : 1) * sizeof *f); if (!e->f) { put(e); return NULL; }
    for (i = 0; i < n; i++) { e->f[i] = f[i]; e->f[i].td = target(f[i].td); }
    return e;
}
static HRESULT WINAPI ef_qi(EF *t, const void *iid, void **o) { static const G239 I = SHG(0x00000103UL); if (!o) return EPTR; *o = NULL; if (!is(iid, &I_UNK) && !is(iid, &I)) return ENOI; *o = t; rexl_add(&t->ref, 1); return S_OK; }
static ULONG WINAPI ef_ar(EF *t) { return (ULONG)rexl_add(&t->ref, 1); }
static ULONG WINAPI ef_rl(EF *t) { LONG r = rexl_add(&t->ref, -1); UINT i; if (!r) { for (i = 0; i < t->n; i++) if (t->f[i].td) rex_CoTaskMemFree(t->f[i].td); put(t->f); put(t); } return (ULONG)r; }
static HRESULT WINAPI ef_next(EF *t, ULONG n, FE *o, ULONG *got) { ULONG k = 0; if (!o || (!got && n != 1)) return EARG; while (k < n && t->at < t->n) { o[k] = t->f[t->at]; o[k].td = target(t->f[t->at].td); k++; t->at++; } if (got) *got = k; return k == n ? S_OK : S_FALSE; }
static HRESULT WINAPI ef_skip(EF *t, ULONG n) { if (n > t->n - t->at) { t->at = t->n; return S_FALSE; } t->at += n; return S_OK; }
static HRESULT WINAPI ef_reset(EF *t) { t->at = 0; return S_OK; }
static HRESULT WINAPI ef_clone(EF *t, void **o) { if (!o) return EPTR; *o = ef_new(t->n, t->f, t->at); return *o ? S_OK : EMEM; }
const void *const v239_ef[] = { ef_qi, ef_ar, ef_rl, ef_next, ef_skip, ef_reset, ef_clone };
REXAPI HRESULT WINAPI rex_SHCreateStdEnumFmtEtc(UINT n, const FE *a, void **out)
{ typedef HRESULT (WINAPI *P)(UINT, const FE *, void **); P f = (P)sys("SHCreateStdEnumFmtEtc"); if (f) return f(n, a, out); OUT0; if (n && !a) return EARG; *out = ef_new(n, a, 0); return *out ? S_OK : EMEM; }

/* ---- the recycle bin ------------------------------------------------------ */
/* Windows NT 3.x has none: nothing is in it, and emptying it leaves it so.
 * Windows 95 and NT 4.0 have one and no function for it. */
typedef struct { DWORD cb; LONG a[2], b[2]; } RB239;                                                                                                                  /* SHQUERYRBINFO: two 64-bit numbers, at 4 (32-bit) */
static int nobin(void) { return !(GetVersion() & 0x80000000UL) && LOBYTE(LOWORD(GetVersion())) < 4; }
static HRESULT binq(DWORD *q) { DWORD cb; if (!q) return EARG; cb = q[0]; if (cb < 20) return EARG; if (!nobin()) return ENOIMP; memset(q + 1, 0, cb - 4); return S_OK; }
REXAPI HRESULT WINAPI rex_SHQueryRecycleBinW(LPCWSTR root, DWORD *q) { typedef HRESULT (WINAPI *P)(LPCWSTR, DWORD *); P f = (P)sys("SHQueryRecycleBinW"); return f ? f(root, q) : binq(q); }
REXAPI HRESULT WINAPI rex_SHQueryRecycleBinA(LPCSTR root, DWORD *q) { typedef HRESULT (WINAPI *P)(LPCSTR, DWORD *); P f = (P)sys("SHQueryRecycleBinA"); return f ? f(root, q) : binq(q); }
REXAPI HRESULT WINAPI rex_SHEmptyRecycleBinW(HWND w, LPCWSTR root, DWORD fl) { typedef HRESULT (WINAPI *P)(HWND, LPCWSTR, DWORD); P f = (P)sys("SHEmptyRecycleBinW"); return f ? f(w, root, fl) : nobin() ? S_OK : ENOIMP; }
REXAPI HRESULT WINAPI rex_SHEmptyRecycleBinA(HWND w, LPCSTR root, DWORD fl) { typedef HRESULT (WINAPI *P)(HWND, LPCSTR, DWORD); P f = (P)sys("SHEmptyRecycleBinA"); return f ? f(w, root, fl) : nobin() ? S_OK : ENOIMP; }

/* ---- dragging -------------------------------------------------------------- */
/* a source of its own when the caller has none: the button lets go, Escape or a second button ends it */
typedef struct { const void *const *v; LONG ref; DWORD btn; } DS;
static HRESULT WINAPI ds_qi(DS *t, const void *iid, void **o) { static const G239 I = SHG(0x00000121UL); if (!o) return EPTR; *o = NULL; if (!is(iid, &I_UNK) && !is(iid, &I)) return ENOI; *o = t; rexl_add(&t->ref, 1); return S_OK; }
static ULONG WINAPI ds_ar(DS *t) { return (ULONG)rexl_add(&t->ref, 1); }
static ULONG WINAPI ds_rl(DS *t) { LONG r = rexl_add(&t->ref, -1); if (!r) put(t); return (ULONG)r; }
static HRESULT WINAPI ds_go(DS *t, BOOL esc, DWORD keys) { DWORD b = keys & (MK_LBUTTON | MK_RBUTTON | MK_MBUTTON); if (!t->btn) t->btn = b; if (esc || (b & ~t->btn)) return 0x00040101L; /* DRAGDROP_S_CANCEL */ return b & t->btn ? S_OK : 0x00040100L; /* DRAGDROP_S_DROP */ }
static HRESULT WINAPI ds_fb(DS *t, DWORD e) { (void)t; (void)e; return 0x00040102L; }                                                                               /* DRAGDROP_S_USEDEFAULTCURSORS */
static const void *const v_ds[] = { ds_qi, ds_ar, ds_rl, ds_go, ds_fb };
REXAPI HRESULT WINAPI rex_SHDoDragDrop(HWND w, void *data, void *src, DWORD ok, DWORD *eff)
{
    typedef HRESULT (WINAPI *P)(HWND, void *, void *, DWORD, DWORD *); P f = (P)sys("SHDoDragDrop"); typedef HRESULT (WINAPI *D)(void *, void *, DWORD, DWORD *); D d = (D)rexl_proc("OLE32.DLL", "DoDragDrop"); DS *s = NULL; HRESULT hr;
    if (f) return f(w, data, src, ok, eff);
    if (!data || !eff) return EARG;
    if (!d) return ENOIMP;
    if (!src) { s = (DS *)get(sizeof *s); if (!s) return EMEM; s->v = v_ds; s->ref = 1; src = s; }
    hr = d(data, src, ok, eff); if (s) ds_rl(s);
    return hr;
}

/* ======================================================================== */
/*  SHLWAPI: a stream in one call                                           */
/* ======================================================================== */
REXAPI HRESULT WINAPI rex_IStream_Read(void *s, void *b, ULONG n) { ULONG k = 0; HRESULT hr = ((HRESULT (WINAPI *)(void *, void *, ULONG, ULONG *))VT(s)[3])(s, b, n, &k); return FAIL(hr) ? hr : k == n ? S_OK : EFAIL; }
REXAPI HRESULT WINAPI rex_IStream_Write(void *s, const void *b, ULONG n) { ULONG k = 0; HRESULT hr = ((HRESULT (WINAPI *)(void *, const void *, ULONG, ULONG *))VT(s)[4])(s, b, n, &k); return FAIL(hr) ? hr : k == n ? S_OK : EFAIL; }
REXAPI HRESULT WINAPI rex_IStream_Reset(void *s) { LARGE_INTEGER z; z.LowPart = 0; z.HighPart = 0; return ((HRESULT (WINAPI *)(void *, LARGE_INTEGER, DWORD, void *))VT(s)[5])(s, z, 0, NULL); }
typedef struct { void *name; DWORD type; ULONGLONG size; FILETIME t[3]; DWORD mode, locks; G239 cls; DWORD st, res; } ST239;                                                 /* STATSTG */
REXAPI HRESULT WINAPI rex_IStream_Size(void *s, ULONGLONG *n) { ST239 t; HRESULT hr; if (!n) return EPTR; memset(&t, 0, sizeof t); hr = ((HRESULT (WINAPI *)(void *, void *, DWORD))VT(s)[12])(s, &t, 1 /* STATFLAG_NONAME */); *n = FAIL(hr) ? 0 : t.size; return hr; }
