/*
 * shimapi172.c - RetroExtender shim, batch 172: what a Windows Installer patch
 *                applies to (MsiExtractPatchXMLData) and which files of an
 *                installed product it brings (MsiGetPatchFileList)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows Installer 3.0's MsiExtractPatchXMLData describes a patch file (.msp)
 * as XML after the schema patch_applicability.xsd; installers of service packs
 * ask it for every patch they bring and give up when it fails (Service Pack 3
 * of Office 2007).  RetroExtender's MSI.DLL, ReactOS's, has no such function,
 * only the name.
 *
 * All of it stands in the patch: the summary information of the file names the
 * products it is for, its own number and the patches it replaces; each
 * transform in it (a storage; those with a # before the name belong to the
 * patch engine) says in its summary which product and version it changes into
 * which, and what has to agree for that.  The table MsiPatchSequence, for
 * patches that have one, is not given: the order of several patches for one
 * product is then the order they are named in.
 */
#define COBJMACROS
#include <windows.h>
#include <ole2.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
#define BADPATCH172 1636                                  /* ERROR_PATCH_PACKAGE_INVALID */
#define NOPATCH172  1635                                  /* ERROR_PATCH_PACKAGE_OPEN_FAILED */

/* ---- text that grows ---- */
typedef struct { WCHAR *p; int n, cap; } TX172;
static void add172(TX172 *t, const char *s, int n)
{
    int i;
    if (n < 0) n = lstrlenA(s);
    if (t->n + n + 1 > t->cap) {
        int c = (t->cap + n + 1024) * 2; WCHAR *q = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, c * sizeof(WCHAR));
        if (!q) return;
        if (t->p) { memcpy(q, t->p, t->n * sizeof(WCHAR)); HeapFree(GetProcessHeap(), 0, t->p); }
        t->p = q; t->cap = c;
    }
    for (i = 0; i < n; i++) t->p[t->n++] = (WCHAR)(BYTE)s[i];
    t->p[t->n] = 0;
}
#define PUT172(s) add172(t, s, -1)

/* ---- the summary information of a storage ---- */
typedef struct { char *s[20]; LONG n[20]; BYTE *raw; } SUM172;          /* by property number: 7 template, 8 last author, 9 revision, 15 word count, 16 flags */
static int sum172(IStorage *st, SUM172 *u)
{
    IStream *sm = NULL; STATSTG q; ULONG got = 0; BYTE *b; DWORD n, sec, cnt, i;
    memset(u, 0, sizeof *u);
    if (IStorage_OpenStream(st, L"\005SummaryInformation", NULL, STGM_READ | STGM_SHARE_EXCLUSIVE, 0, &sm) != S_OK || !sm) return 0;
    memset(&q, 0, sizeof q);
    if (IStream_Stat(sm, &q, STATFLAG_NONAME) != S_OK) q.cbSize.LowPart = 0;
    n = q.cbSize.LowPart; b = n >= 56 && n < 0x100000UL ? (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n + 4) : NULL;
    if (b && (IStream_Read(sm, b, n, &got) != S_OK || got != n)) { HeapFree(GetProcessHeap(), 0, b); b = NULL; }
    IStream_Release(sm);
    if (!b) return 0;
    u->raw = b; sec = *(DWORD *)(b + 44);
    if (*(WORD *)b != 0xFFFE || sec > n - 8) return 0;
    cnt = *(DWORD *)(b + sec + 4);
    for (i = 0; i < cnt && sec + 16 + 8 * i <= n; i++) {
        DWORD id = *(DWORD *)(b + sec + 8 + 8 * i), at = sec + *(DWORD *)(b + sec + 12 + 8 * i), ty, len;
        if (id >= 20 || at > n - 8) continue;
        ty = *(DWORD *)(b + at) & 0xFFFF;
        if (ty == 30 /* VT_LPSTR */) { len = *(DWORD *)(b + at + 4); if (len && len <= n - at - 8 + 1) { u->s[id] = (char *)(b + at + 8); if (at + 8 + len <= n) b[at + 8 + len - 1] = 0; } }
        else if (ty == 3 /* VT_I4 */) u->n[id] = *(LONG *)(b + at + 4);
        else if (ty == 2 /* VT_I2 */) u->n[id] = *(SHORT *)(b + at + 4);
    }
    return 1;
}
static void sumfree172(SUM172 *u) { if (u->raw) HeapFree(GetProcessHeap(), 0, u->raw); memset(u, 0, sizeof *u); }

/* "{number}version;{number}version;{upgrade code}" of a transform: the k-th number, its version */
static const char *guid172(const char *s, int k, int *n, const char **ver, int *vn)
{
    const char *e;
    *n = 0; if (ver) { *ver = ""; *vn = 0; }
    while (s && k-- > 0) { s = strchr(s, ';'); if (s) s++; }
    if (!s || !(s = strchr(s, '{')) || !(e = strchr(s, '}'))) return NULL;
    *n = (int)(e + 1 - s);
    if (*n != 38) { *n = 0; return NULL; }
    if (ver) { *ver = e + 1; for (e = *ver; *e && *e != ';'; e++) ; *vn = (int)(e - *ver); }
    return s;
}
static void target172(TX172 *t, const SUM172 *u)
{
    /* what has to agree (the flags of the transform): 1 language, 2 product, 8 / 10h / 20h major, minor, update version, 40h .. 400h how the versions compare, 800h upgrade code */
    DWORD f = (DWORD)u->n[16] >> 16; const char *g, *v, *w; int n, vn; char a[80];
    g = guid172(u->s[9], 0, &n, &v, &vn);
    if (!g) return;
    PUT172("<TargetProduct MinMsiVersion=\""); wsprintfA(a, "%ld", u->n[14] ? u->n[14] : 200L); PUT172(a);
    PUT172("\"><TargetProductCode Validate=\""); PUT172(f & 2 ? "true" : "false"); PUT172("\">"); add172(t, g, n); PUT172("</TargetProductCode>");
    PUT172("<TargetVersion Validate=\""); PUT172(f & 0x38 ? "true" : "false");
    if (f & 0x38) {
        PUT172("\" ComparisonType=\""); PUT172(f & 0x40 ? "LessThan" : f & 0x80 ? "LessThanOrEqual" : f & 0x200 ? "GreaterThanOrEqual" : f & 0x400 ? "GreaterThan" : "Equal");
        PUT172("\" ComparisonFilter=\""); PUT172(f & 0x20 ? "MajorMinorUpdate" : f & 0x10 ? "MajorMinor" : "Major");
    }
    PUT172("\">"); add172(t, v, vn); PUT172("</TargetVersion>");
    g = guid172(u->s[9], 1, &n, &v, &vn);
    if (g && vn) { PUT172("<UpdatedVersion>"); add172(t, v, vn); PUT172("</UpdatedVersion>"); }
    w = u->s[7] ? strchr(u->s[7], ';') : NULL;
    if (w && w[1]) {
        PUT172("<TargetLanguage Validate=\""); PUT172(f & 1 ? "true" : "false"); PUT172("\">"); PUT172(w + 1); PUT172("</TargetLanguage><UpdatedLanguages>"); PUT172(w + 1); PUT172("</UpdatedLanguages>");
    }
    g = guid172(u->s[9], 2, &n, NULL, NULL);
    if (g) { PUT172("<UpgradeCode Validate=\""); PUT172(f & 0x800 ? "true" : "false"); PUT172("\">"); add172(t, g, n); PUT172("</UpgradeCode>"); }
    PUT172("</TargetProduct>");
}
static UINT xml172(LPCWSTR file, TX172 *t)
{
    typedef HRESULT (WINAPI *PO)(const WCHAR *, IStorage *, DWORD, void *, DWORD, IStorage **); typedef void (WINAPI *PF)(void *);
    HMODULE m = LoadLibraryA("OLE32.DLL"); PO op = m ? (PO)GetProcAddress(m, "StgOpenStorage") : NULL; PF fr = m ? (PF)GetProcAddress(m, "CoTaskMemFree") : NULL;
    IStorage *st = NULL, *sub; IEnumSTATSTG *e = NULL; STATSTG q; ULONG got; SUM172 u, v; const char *p; int n, k; char a[16]; UINT r = ERROR_SUCCESS;
    if (!op || !fr) return ERROR_CALL_NOT_IMPLEMENTED;
    if (GetFileAttributesW(file) == 0xFFFFFFFFUL) return ERROR_FILE_NOT_FOUND;
    if (op(file, NULL, STGM_READ | STGM_SHARE_DENY_WRITE, NULL, 0, &st) != S_OK || !st) return NOPATCH172;
    if (!sum172(st, &u) || !(p = guid172(u.s[9], 0, &n, NULL, NULL))) { sumfree172(&u); IStorage_Release(st); return BADPATCH172; }
    PUT172("<?xml version=\"1.0\"?>\r\n<MsiPatch xmlns=\"http://www.microsoft.com/msi/patch_applicability.xsd\" SchemaVersion=\"1.0.0.0\" PatchGUID=\""); add172(t, p, n);
    PUT172("\" MinMsiVersion=\""); wsprintfA(a, "%ld", u.n[15] > 0 ? u.n[15] : 1L); PUT172(a); PUT172("\">");
    if (IStorage_EnumElements(st, 0, NULL, 0, &e) == S_OK && e) {
        for (;;) {
            memset(&q, 0, sizeof q); got = 0;
            if (IEnumSTATSTG_Next(e, 1, &q, &got) != S_OK || got != 1) break;
            sub = NULL;
            if (q.type == STGTY_STORAGE && q.pwcsName && q.pwcsName[0] != '#' && IStorage_OpenStorage(st, q.pwcsName, NULL, STGM_READ | STGM_SHARE_EXCLUSIVE, NULL, 0, &sub) == S_OK && sub) {
                if (sum172(sub, &v)) target172(t, &v);
                sumfree172(&v); IStorage_Release(sub);
            }
            if (q.pwcsName) fr(q.pwcsName);
        }
        IEnumSTATSTG_Release(e);
    } else r = BADPATCH172;
    for (k = 0; (p = guid172(u.s[7], k, &n, NULL, NULL)) != NULL; k++) { PUT172("<TargetProductCode>"); add172(t, p, n); PUT172("</TargetProductCode>"); }
    /* the patches it replaces follow its own number without anything between */
    for (p = u.s[9] ? strchr(u.s[9], '}') : NULL; p && (p = strchr(p, '{')) != NULL && strchr(p, '}') == p + 37; p += 37) { PUT172("<ObsoletedPatch>"); add172(t, p, 38); PUT172("</ObsoletedPatch>"); }
    PUT172("</MsiPatch>");
    sumfree172(&u); IStorage_Release(st);
    return t->p ? r : ERROR_NOT_ENOUGH_MEMORY;
}
static void say172(LPCWSTR file, UINT r, int n) { char a[MAX_PATH]; a[0] = 0; if (file) WideCharToMultiByte(CP_ACP, 0, file, -1, a, sizeof a, NULL, NULL); rexsh_trace("MsiExtractPatchXMLData", a, r, (DWORD)n); }
REXAPI UINT WINAPI rex_MsiExtractPatchXMLDataW(LPCWSTR file, DWORD reserved, LPWSTR xml, DWORD *cch)
{
    TX172 t; UINT r; DWORD cap;
    if (!file || !*file || reserved || (xml && !cch)) return ERROR_INVALID_PARAMETER;
    memset(&t, 0, sizeof t); cap = cch ? *cch : 0;
    r = xml172(file, &t);
    if (r == ERROR_SUCCESS) {
        if (xml) { if ((DWORD)t.n < cap) memcpy(xml, t.p, (t.n + 1) * sizeof(WCHAR)); else { r = ERROR_MORE_DATA; if (cap) { memcpy(xml, t.p, (cap - 1) * sizeof(WCHAR)); xml[cap - 1] = 0; } } }
        if (cch) *cch = (DWORD)t.n;                         /* without the end */
    }
    say172(file, r, t.n);
    if (t.p) HeapFree(GetProcessHeap(), 0, t.p);
    return r;
}
REXAPI UINT WINAPI rex_MsiExtractPatchXMLDataA(LPCSTR file, DWORD reserved, LPSTR xml, DWORD *cch)
{
    WCHAR w[2 * MAX_PATH]; TX172 t; UINT r; DWORD cap, i;
    if (!file || !*file || reserved || (xml && !cch) || !MultiByteToWideChar(CP_ACP, 0, file, -1, w, 2 * MAX_PATH)) return ERROR_INVALID_PARAMETER;
    memset(&t, 0, sizeof t); cap = cch ? *cch : 0;
    r = xml172(w, &t);
    if (r == ERROR_SUCCESS) {                               /* (every character of it is one of ASCII) */
        if (xml && cap) { for (i = 0; i + 1 < cap && i < (DWORD)t.n; i++) xml[i] = (char)t.p[i]; xml[i] = 0; }
        if (xml && (DWORD)t.n >= cap) r = ERROR_MORE_DATA;
        if (cch) *cch = (DWORD)t.n;
    }
    say172(w, r, t.n);
    if (t.p) HeapFree(GetProcessHeap(), 0, t.p);
    return r;
}

/* ---- MsiGetPatchFileList ------------------------------------------------
 * The files of an installed product that patches bring anew; a service pack
 * asks before it looks who uses them (the Restart Manager, shimapi173.c).  A
 * patch carries its files in cabinets, streams of the .msp, under the names
 * they have in the product's table File.  Files the patch adds are not there
 * yet and are left out. */
typedef struct { WCHAR **p; UINT n, cap; } SET172;                       /* names, by hash; no case */
static UINT hash172(const WCHAR *w) { UINT h = 5381; for (; *w; w++) h = h * 33 ^ (UINT)(*w >= 'a' && *w <= 'z' ? *w - 32 : *w); return h; }
static int same172(const WCHAR *a, const WCHAR *b) { for (; *a; a++, b++) { WCHAR x = *a, y = *b; if (x >= 'a' && x <= 'z') x -= 32; if (y >= 'a' && y <= 'z') y -= 32; if (x != y) return 0; } return !*b; }
static int find172(const SET172 *s, const WCHAR *w) { UINT i; if (!s->cap) return 0; for (i = hash172(w) % s->cap; s->p[i]; i = (i + 1) % s->cap) if (same172(s->p[i], w)) return 1; return 0; }
static void put172(SET172 *s, const WCHAR *w)
{
    UINT i; WCHAR *c;
    if (find172(s, w)) return;
    if ((s->n + 1) * 2 > s->cap) {
        SET172 t; t.cap = s->cap ? s->cap * 2 : 1024; t.n = s->n; t.p = (WCHAR **)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, t.cap * sizeof(WCHAR *));
        if (!t.p) return;
        for (i = 0; i < s->cap; i++) if (s->p[i]) { UINT k = hash172(s->p[i]) % t.cap; while (t.p[k]) k = (k + 1) % t.cap; t.p[k] = s->p[i]; }
        if (s->p) HeapFree(GetProcessHeap(), 0, s->p);
        *s = t;
    }
    if ((c = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (lstrlenW(w) + 1) * sizeof(WCHAR))) == NULL) return;
    lstrcpyW(c, w); for (i = hash172(w) % s->cap; s->p[i]; i = (i + 1) % s->cap) ;
    s->p[i] = c; s->n++;
}
static void setfree172(SET172 *s) { UINT i; for (i = 0; i < s->cap; i++) if (s->p[i]) HeapFree(GetProcessHeap(), 0, s->p[i]); if (s->p) HeapFree(GetProcessHeap(), 0, s->p); memset(s, 0, sizeof *s); }
/* the names in one cabinet: its directory only, nothing is unpacked */
static void cab172(IStream *sm, SET172 *names)
{
    BYTE h[36], b[4096]; ULONG got = 0; LARGE_INTEGER at; DWORD n, k = 0, have = 0; WCHAR w[260];
    if (IStream_Read(sm, h, 36, &got) != S_OK || got != 36 || memcmp(h, "MSCF", 4)) return;
    n = *(WORD *)(h + 28); at.QuadPart = *(DWORD *)(h + 16);
    if (IStream_Seek(sm, at, STREAM_SEEK_SET, NULL) != S_OK) return;
    while (n) {
        DWORD e, i;
        if (have - k < 16 + 257) {                       /* the next entry whole */
            memmove(b, b + k, have - k); have -= k; k = 0; got = 0;
            IStream_Read(sm, b + have, sizeof b - have, &got); have += got;
        }
        for (e = k + 16; e < have && b[e]; e++) ;
        if (e >= have) return;                           /* (cut off) */
        for (i = 0; i < 259 && b[k + 16 + i]; i++) w[i] = (WCHAR)b[k + 16 + i];
        w[i] = 0; put172(names, w); k = e + 1; n--;
    }
}
static UINT patch172(const WCHAR *file, const char *product, SET172 *names)
{
    typedef HRESULT (WINAPI *PO)(const WCHAR *, IStorage *, DWORD, void *, DWORD, IStorage **); typedef void (WINAPI *PF)(void *);
    HMODULE m = LoadLibraryA("OLE32.DLL"); PO op = m ? (PO)GetProcAddress(m, "StgOpenStorage") : NULL; PF fr = m ? (PF)GetProcAddress(m, "CoTaskMemFree") : NULL;
    IStorage *st = NULL; IEnumSTATSTG *e = NULL; STATSTG q; ULONG got; IStream *sm; SUM172 u; int mine = 0; const char *p; int n, k;
    if (!op || !fr) return ERROR_CALL_NOT_IMPLEMENTED;
    if (op(file, NULL, STGM_READ | STGM_SHARE_DENY_WRITE, NULL, 0, &st) != S_OK || !st) return NOPATCH172;
    if (sum172(st, &u)) for (k = 0; (p = guid172(u.s[7], k, &n, NULL, NULL)) != NULL; k++) if (!rexl_strnicmp(p, product, 38)) mine = 1;
    sumfree172(&u);
    if (mine && IStorage_EnumElements(st, 0, NULL, 0, &e) == S_OK && e) {
        for (;;) {
            memset(&q, 0, sizeof q); got = 0;
            if (IEnumSTATSTG_Next(e, 1, &q, &got) != S_OK || got != 1) break;
            sm = NULL;
            if (q.type == STGTY_STREAM && q.pwcsName && q.cbSize.LowPart > 60 && IStorage_OpenStream(st, q.pwcsName, NULL, STGM_READ | STGM_SHARE_EXCLUSIVE, 0, &sm) == S_OK && sm) { cab172(sm, names); IStream_Release(sm); }
            if (q.pwcsName) fr(q.pwcsName);
        }
        IEnumSTATSTG_Release(e);
    }
    IStorage_Release(st);
    return ERROR_SUCCESS;
}
typedef unsigned long MH172;                             /* MSIHANDLE */
typedef struct { WCHAR comp[80], key[80], name[MAX_PATH]; } FR172;
static struct {
    UINT (WINAPI *info)(LPCWSTR, LPCWSTR, LPWSTR, LPDWORD), (WINAPI *open)(LPCWSTR, LPCWSTR, MH172 *), (WINAPI *view)(MH172, LPCWSTR, MH172 *), (WINAPI *exec)(MH172, MH172), (WINAPI *fetch)(MH172, MH172 *),
         (WINAPI *str)(MH172, UINT, LPWSTR, LPDWORD), (WINAPI *close)(MH172), (WINAPI *set)(MH172, UINT, LPCWSTR);
    int (WINAPI *path)(LPCWSTR, LPCWSTR, LPWSTR, LPDWORD); MH172 (WINAPI *make)(UINT);
} M172;
static int msi172(void)
{
    HMODULE m = GetModuleHandleA("MSI.DLL"); FARPROC *f = (FARPROC *)&M172; int i;
    static const char *const n[] = { "MsiGetProductInfoW", "MsiOpenDatabaseW", "MsiDatabaseOpenViewW", "MsiViewExecute", "MsiViewFetch", "MsiRecordGetStringW", "MsiCloseHandle", "MsiRecordSetStringW", "MsiGetComponentPathW", "MsiCreateRecord" };
    if (!m) m = LoadLibraryA("MSI.DLL");
    for (i = 0; i < 10; i++) if (!m || (f[i] = GetProcAddress(m, n[i])) == NULL) return 0;
    return 1;
}
static void field172(MH172 r, UINT i, WCHAR *o, DWORD n) { o[0] = 0; if (M172.str(r, i, o, &n)) o[0] = 0; }
/* the rows of a query of three columns, one after the other */
static int row172(MH172 db, const WCHAR *sql, MH172 *v, FR172 *o)
{
    MH172 r = 0;
    if (!*v && (M172.view(db, sql, v) || M172.exec(*v, 0))) return 0;
    if (M172.fetch(*v, &r)) { M172.close(*v); return 0; }
    field172(r, 1, o->key, 80); field172(r, 2, o->comp, 80); field172(r, 3, o->name, MAX_PATH); M172.close(r);
    return 1;
}
static UINT files172(LPCWSTR product, LPCWSTR patches, DWORD *cnt, MH172 **out)
{
    static const WCHAR LP[] = { 'L','o','c','a','l','P','a','c','k','a','g','e',0 };
    WCHAR one[MAX_PATH], pkg[MAX_PATH], dir[MAX_PATH]; const WCHAR *p = patches; char pc[40]; SET172 names; UINT r = 0, i, k, nf = 0, cap = 0, n = 0; DWORD c = MAX_PATH; MH172 db = 0, v = 0, *a = NULL; FR172 *f = NULL, *g;
    *cnt = 0; *out = NULL; memset(&names, 0, sizeof names); g = (FR172 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *g);
    for (i = 0; i < 38 && product[i]; i++) pc[i] = (char)product[i];
    pc[i] = 0;
    if (!g || !msi172()) { if (g) HeapFree(GetProcessHeap(), 0, g); return ERROR_CALL_NOT_IMPLEMENTED; }
    if (M172.info(product, LP, pkg, &c)) { HeapFree(GetProcessHeap(), 0, g); return ERROR_UNKNOWN_PRODUCT; }
    while (*p && !r) {
        for (i = 0; p[i] && p[i] != ';' && i < MAX_PATH - 1; i++) one[i] = p[i];
        one[i] = 0; p += i; while (*p && *p != ';') p++;
        if (*p) p++;
        if (one[0]) r = patch172(one, pc, &names);
    }
    if (!r && names.n) r = M172.open(pkg, NULL, &db);
    if (!r && db) {
        while (row172(db, L"SELECT `File`, `Component_`, `FileName` FROM `File`", &v, g)) {
            if (!find172(&names, g->key)) continue;
            if (nf == cap) { FR172 *q = (FR172 *)HeapAlloc(GetProcessHeap(), 0, (cap + 256) * sizeof *q); if (!q) { r = ERROR_NOT_ENOUGH_MEMORY; break; } if (f) { memcpy(q, f, nf * sizeof *q); HeapFree(GetProcessHeap(), 0, f); } f = q; cap += 256; }
            for (i = 0; g->name[i] && g->name[i] != '|'; i++) ;          /* "SHORT.EXT|Long name" */
            if (g->name[i]) memmove(g->name, g->name + i + 1, (lstrlenW(g->name + i + 1) + 1) * sizeof(WCHAR));
            f[nf++] = *g;
        }
        v = 0; a = nf ? (MH172 *)LocalAlloc(LPTR, nf * sizeof *a) : NULL;
        /* each component's own file says where the component lies */
        while (a && row172(db, L"SELECT `Component`, `ComponentId`, `KeyPath` FROM `Component`", &v, g)) {
            for (i = k = 0; i < nf && !k; i++) k = same172(f[i].comp, g->key);
            if (!k) continue;
            c = MAX_PATH; dir[0] = 0;
            if (M172.path(product, g->comp, dir, &c) < 3 /* INSTALLSTATE_LOCAL */ || (dir[0] >= '0' && dir[0] <= '9')) continue;      /* (not there; a registry value) */
            for (i = 0; i < nf; i++) if (same172(f[i].comp, g->key)) {
                WCHAR full[MAX_PATH * 2]; int z; lstrcpyW(full, dir);
                if (!same172(f[i].key, g->name)) { for (z = lstrlenW(full); z > 0 && full[z - 1] != '\\'; z--) ; if (dir[lstrlenW(dir) - 1] == '\\') z = lstrlenW(full); lstrcpyW(full + z, f[i].name); }
                if ((a[n] = M172.make(1)) != 0) { M172.set(a[n], 0, full); n++; }
            }
        }
        M172.close(db);
    }
    setfree172(&names); if (f) HeapFree(GetProcessHeap(), 0, f); HeapFree(GetProcessHeap(), 0, g);
    if (r) { if (a) LocalFree(a); return r; }
    *cnt = n; *out = a;
    return ERROR_SUCCESS;
}
REXAPI UINT WINAPI rex_MsiGetPatchFileListW(LPCWSTR product, LPCWSTR patches, DWORD *cnt, MH172 **out)
{
    char a[64]; int i; UINT r;
    if (!product || !patches || !*patches || !cnt || !out) return ERROR_INVALID_PARAMETER;
    r = files172(product, patches, cnt, out);
    for (i = 0; i < 63 && product[i]; i++) a[i] = (char)product[i];
    a[i] = 0; rexsh_trace("MsiGetPatchFileList", a, r, *cnt);
    return r;
}
REXAPI UINT WINAPI rex_MsiGetPatchFileListA(LPCSTR product, LPCSTR patches, DWORD *cnt, MH172 **out)
{
    WCHAR p[64], *w; int n; UINT r;
    if (!product || !patches || !*patches || !MultiByteToWideChar(CP_ACP, 0, product, -1, p, 64)) return ERROR_INVALID_PARAMETER;
    n = MultiByteToWideChar(CP_ACP, 0, patches, -1, NULL, 0); w = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (n + 1) * sizeof(WCHAR));
    if (!w) return ERROR_NOT_ENOUGH_MEMORY;
    MultiByteToWideChar(CP_ACP, 0, patches, -1, w, n); r = rex_MsiGetPatchFileListW(p, w, cnt, out); HeapFree(GetProcessHeap(), 0, w);
    return r;
}
