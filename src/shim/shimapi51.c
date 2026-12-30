/*
 * shimapi51.c - RetroExtender shim: shell links (CLSID_ShellLink) for the
 *               systems whose shell has none, with Program Manager items
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Setup programs make their Start Menu entries with the shell link object:
 * CoCreateInstance(CLSID_ShellLink, IID_IShellLinkW), SetPath / SetArguments
 * / SetWorkingDirectory / SetIconLocation / SetDescription / SetShowCmd,
 * then IPersistFile::Save("...\Programs\Group\Name.lnk").  Windows NT 3.x
 * has no such class (and NT 3.1 no OLE32): the installers stopped there or
 * went on without any way for the user to start the program.
 *
 * REXSHIM's shell link (offered by CoCreateInstance only where the system's
 * OLE32 has no CLSID_ShellLink, shimapi16.c):
 *
 *   IPropertyStore (Windows 7): setup programs give a link the program's
 *   AppUserModelID there (VS Code's: "Interface not supported" without it).
 *   The values are kept in the link file as Windows keeps them, in a block
 *   behind its strings (MS-SHLLINK PropertyStoreDataBlock, MS-PROPSTORE);
 *
 *   IShellLinkW, IShellLinkA, IPersistFile (IPersist), with every method;
 *   Save writes a real shell link file (MS-SHLLINK: header, LinkInfo with
 *   the local base path, and the name / relative path / working directory
 *   / arguments / icon strings in UTF-16), which Windows NT 4.0 and later
 *   read as they read their own; Load reads such files (also those Windows
 *   wrote: the LinkInfo local path, or the relative path);
 *
 *   and a link saved in the Programs or Startup folder of the start menu
 *   REX keeps for these systems (SHGetFolderPath CSIDL_PROGRAMS /
 *   CSIDL_COMMON_PROGRAMS / CSIDL_STARTUP / CSIDL_COMMON_STARTUP) also
 *   becomes a Program Manager item, through DDE as Program Manager expects:
 *   the group is the folder below Programs ("Mozilla Firefox"; a link
 *   directly in Programs goes to the group "Programs"; Startup links to the
 *   group "Startup"), the item gets the link's name, command line, working
 *   directory, icon and "run minimized".  Saving the same link again
 *   replaces the item.
 *
 * Windows 95 / 98 / ME have the class, but its object knows the ANSI interface
 * only: IID_IShellLinkW is E_NOINTERFACE, and an installer of today that asks
 * for it made no entry at all (measured on Windows 95: 7-Zip 26.06 left nothing
 * in the Start menu).  There this object stands in front of the shell's own:
 * it keeps the data in both forms, the link file is written and read by the
 * shell's object (sys51), and the target is prepared, as on NT 3.x.
 */
#include <windows.h>
#include <ddeml.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);   /* shimapi25.c */
int rexsh_safe_icon(char *path, int cap, int *idx);
const char *rexsh_lfn_a(const char *in, char *out, int cap, int create);           /* shimapi90.c */                          /* shimapi92.c */
REXAPI HRESULT WINAPI rex_SHGetFolderPathW(HWND h, int csidl, HANDLE tok, DWORD fl, LPWSTR out);   /* shimapi10.c */
LPVOID WINAPI rex_CoTaskMemAlloc(SIZE_T n);                                  /* shimapi11.c */

#define REXICON_ONLY2
#define REXICON_WHOLE
#include "../setup/rexicon.h"
int rexsh_home(char *out);                               /* shimapi140.c */
static const GUID clsid51_link = { 0x00021401, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID iid51_unk    = { 0x00000000, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID iid51_linkw  = { 0x000214F9, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID iid51_linka  = { 0x000214EE, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID iid51_pfile  = { 0x0000010B, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID iid51_store  = { 0x886D8EEBUL, 0x8CF2, 0x4446, { 0x8D, 0x02, 0xCD, 0xBA, 0x1D, 0xBD, 0xCF, 0x99 } };
static const GUID iid51_persist= { 0x0000010C, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };

#define L51_ARGS 1024
typedef struct {
    void **vtw, **vta, **vtf, **vts;                   /* IShellLinkW, IShellLinkA, IPersistFile, IPropertyStore */
    void *ps;                                          /* the properties, in memory (shimapi239.c), once there are any */
    LONG refs;
    WCHAR path[MAX_PATH], dir[MAX_PATH], icon[MAX_PATH], desc[MAX_PATH], rel[MAX_PATH], file[MAX_PATH];
    WCHAR args[L51_ARGS];
    int iconidx, show; WORD hotkey; int dirty;
    BYTE *idl;                                         /* Windows 9x: a target given as an item list (a folder of the shell) */
} L51;

#define FROMW(p) ((L51 *)(p))
#define FROMA(p) ((L51 *)((BYTE *)(p) - sizeof(void *)))
#define FROMF(p) ((L51 *)((BYTE *)(p) - 2 * sizeof(void *)))
#define FROMS(p) ((L51 *)((BYTE *)(p) - 3 * sizeof(void *)))

static int is9x51(void) { return (GetVersion() & 0x80000000UL) != 0; }
static int wlen51(const WCHAR *s) { int n = 0; if (s) while (s[n]) n++; return n; }
static void wcpy51(WCHAR *d, const WCHAR *s, int cap)
{
    int k = 0;
    if (cap <= 0) return;
    if (s) for (; s[k] && k < cap - 1; k++) d[k] = s[k];
    d[k] = 0;
}
static void a2w51(const char *a, WCHAR *w, int cap) { if (!MultiByteToWideChar(CP_ACP, 0, a ? a : "", -1, w, cap)) w[0] = 0; }
static void w2a51(const WCHAR *w, char *a, int cap) { if (!WideCharToMultiByte(CP_ACP, 0, w ? w : L"", -1, a, cap, NULL, NULL)) a[0] = 0; }
static int guideq51(const GUID *a, const GUID *b) { return !memcmp(a, b, sizeof(GUID)); }
static HRESULT outw51(WCHAR *d, int cap, const WCHAR *s)
{
    if (!d || cap <= 0) return E_INVALIDARG;
    wcpy51(d, s, cap);
    return S_OK;
}
static HRESULT outa51(char *d, int cap, const WCHAR *s)
{
    if (!d || cap <= 0) return E_INVALIDARG;
    w2a51(s, d, cap);
    return S_OK;
}

/* ---- IUnknown -------------------------------------------------------------- */
static HRESULT qi51(L51 *o, const GUID *i, void **out)
{
    if (!out) return E_POINTER;
    if (guideq51(i, &iid51_unk) || guideq51(i, &iid51_linkw)) *out = &o->vtw;
    else if (guideq51(i, &iid51_linka)) *out = &o->vta;
    else if (guideq51(i, &iid51_pfile) || guideq51(i, &iid51_persist)) *out = &o->vtf;
    else if (guideq51(i, &iid51_store)) *out = &o->vts;
    else { *out = NULL; return E_NOINTERFACE; }
    InterlockedIncrement(&o->refs);
    return S_OK;
}
static ULONG add51(L51 *o) { return (ULONG)InterlockedIncrement(&o->refs); }
static ULONG rel51(L51 *o)
{
    LONG n = InterlockedDecrement(&o->refs);
    if (!n) { if (o->ps) ((ULONG (WINAPI *)(void *))(*(void ***)o->ps)[2])(o->ps); if (o->idl) HeapFree(GetProcessHeap(), 0, o->idl); HeapFree(GetProcessHeap(), 0, o); }
    return (ULONG)n;
}
static HRESULT WINAPI w_qi(void *t, const GUID *i, void **o) { return qi51(FROMW(t), i, o); }
static ULONG WINAPI w_add(void *t) { return add51(FROMW(t)); }
static ULONG WINAPI w_rel(void *t) { return rel51(FROMW(t)); }
static HRESULT WINAPI a_qi(void *t, const GUID *i, void **o) { return qi51(FROMA(t), i, o); }
static ULONG WINAPI a_add(void *t) { return add51(FROMA(t)); }
static ULONG WINAPI a_rel(void *t) { return rel51(FROMA(t)); }
static HRESULT WINAPI f_qi(void *t, const GUID *i, void **o) { return qi51(FROMF(t), i, o); }
static ULONG WINAPI f_add(void *t) { return add51(FROMF(t)); }
static ULONG WINAPI f_rel(void *t) { return rel51(FROMF(t)); }

/* ---- IPropertyStore: a store in memory does the work -------------------------- */
HRESULT WINAPI rex_PSCreateMemoryPropertyStore(const void *iid, void **out);        /* shimapi239.c */
HRESULT WINAPI rex_PropVariantClear(void *v);
typedef struct { GUID f; DWORD pid; } KEY51;
typedef struct { USHORT vt, r1, r2, r3; union { WCHAR *s; DWORD d; LONG l; SHORT b; ULONGLONG q; GUID *g; void *two[2]; } u; } PV51;   /* PROPVARIANT */
static void **store51(L51 *o) { if (!o->ps && rex_PSCreateMemoryPropertyStore(&iid51_store, &o->ps) != S_OK) o->ps = NULL; return o->ps ? *(void ***)o->ps : NULL; }
static HRESULT WINAPI s_qi(void *t, const GUID *i, void **o) { return qi51(FROMS(t), i, o); }
static ULONG WINAPI s_add(void *t) { return add51(FROMS(t)); }
static ULONG WINAPI s_rel(void *t) { return rel51(FROMS(t)); }
static HRESULT WINAPI s_count(void *t, DWORD *n) { void **v = store51(FROMS(t)); return v ? ((HRESULT (WINAPI *)(void *, DWORD *))v[3])(FROMS(t)->ps, n) : E_OUTOFMEMORY; }
static HRESULT WINAPI s_at(void *t, DWORD i, KEY51 *k) { void **v = store51(FROMS(t)); return v ? ((HRESULT (WINAPI *)(void *, DWORD, KEY51 *))v[4])(FROMS(t)->ps, i, k) : E_OUTOFMEMORY; }
static HRESULT WINAPI s_get(void *t, const KEY51 *k, PV51 *p) { void **v = store51(FROMS(t)); return v ? ((HRESULT (WINAPI *)(void *, const KEY51 *, PV51 *))v[5])(FROMS(t)->ps, k, p) : E_OUTOFMEMORY; }
static HRESULT WINAPI s_set(void *t, const KEY51 *k, const PV51 *p)
{
    void **v = store51(FROMS(t)); HRESULT hr = v ? ((HRESULT (WINAPI *)(void *, const KEY51 *, const PV51 *))v[6])(FROMS(t)->ps, k, p) : E_OUTOFMEMORY;
    if (SUCCEEDED(hr)) FROMS(t)->dirty = 1;
    return hr;
}
static HRESULT WINAPI s_commit(void *t) { (void)t; return S_OK; }                    /* (they go into the file with IPersistFile::Save) */
static void *vts51[] = { (void *)s_qi, (void *)s_add, (void *)s_rel, (void *)s_count, (void *)s_at, (void *)s_get, (void *)s_set, (void *)s_commit };

/* ---- the link's data, shared by both string forms ----------------------- */
static HRESULT getpath51(L51 *o, WIN32_FIND_DATAW *fdw, WIN32_FIND_DATAA *fda)
{
    if (fdw) memset(fdw, 0, sizeof *fdw);
    if (fda) memset(fda, 0, sizeof *fda);
    if (!o->path[0]) return S_FALSE;
    if (fdw && !is9x51()) {
        HANDLE f = FindFirstFileW(o->path, fdw);
        if (f != INVALID_HANDLE_VALUE) FindClose(f); else memset(fdw, 0, sizeof *fdw);
    }
    if (fda) {
        char a[MAX_PATH]; HANDLE f;
        w2a51(o->path, a, MAX_PATH);
        f = FindFirstFileA(a, fda);
        if (f != INVALID_HANDLE_VALUE) FindClose(f); else memset(fda, 0, sizeof *fda);
    }
    return S_OK;
}
static void setpath51(L51 *o, const WCHAR *p)
{
    WCHAR full[MAX_PATH], q[MAX_PATH];
    o->dirty = 1;
    if (!p || !p[0]) { o->path[0] = 0; return; }
    /* a quoted path loses its quotes, as the shell's SetPath does - before it is made a full one (GoldWave 5.70's set-up:
     * "C:\users\default\"C:\Program Files\...""; Program Manager's group stayed empty) */
    if (p[0] == '"') { int n; wcpy51(q, p + 1, MAX_PATH); n = wlen51(q); if (n > 0 && q[n - 1] == '"') q[n - 1] = 0; p = q; }
    full[0] = 0;
    if (is9x51()) {
        char a[MAX_PATH], b[MAX_PATH], *f;
        w2a51(p, a, MAX_PATH);
        if (GetFullPathNameA(a, MAX_PATH, b, &f)) a2w51(b, full, MAX_PATH);
    } else {
        WCHAR *f;
        if (!GetFullPathNameW(p, MAX_PATH, full, &f)) full[0] = 0;
    }
    if (!full[0]) wcpy51(full, p, MAX_PATH);
    wcpy51(o->path, full, MAX_PATH);
}

/* ---- Windows 9x: the shell's own object ---------------------------------- */
typedef HRESULT (WINAPI *M1_51)(void *, void *);
typedef HRESULT (WINAPI *M2_51)(void *, void *, int);
#define VT51(p, i) ((*(void ***)(p))[i])
static ULONG rls51(void *p) { typedef ULONG (WINAPI *P)(void *); return ((P)VT51(p, 2))(p); }
/* an IShellLinkA of SHELL32, made without OLE32: which of two OLE32 the
 * program has started COM in does not matter then */
static void *shell51(void)
{
    static const GUID iid_cf = { 0x00000001, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
    typedef HRESULT (WINAPI *GCO)(const GUID *, const GUID *, void **);
    typedef HRESULT (WINAPI *CI)(void *, void *, const GUID *, void **);
    HMODULE m = GetModuleHandleA("SHELL32.DLL"); GCO g; void *cf = NULL, *l = NULL;
    if (!m) m = LoadLibraryA("SHELL32.DLL");
    g = m ? (GCO)GetProcAddress(m, "DllGetClassObject") : NULL;
    if (!g || g(&clsid51_link, &iid_cf, &cf) != S_OK || !cf) return NULL;
    if (((CI)VT51(cf, 3))(cf, NULL, &iid51_linka, &l) != S_OK) l = NULL;
    rls51(cf);
    return l;
}
static BYTE *idl51(const BYTE *p)
{
    const BYTE *q = p; DWORD n; BYTE *r;
    if (!p) return NULL;
    while (*(const WORD *)q) q += *(const WORD *)q;
    n = (DWORD)(q - p) + 2;
    r = (BYTE *)HeapAlloc(GetProcessHeap(), 0, n);
    if (r) memcpy(r, p, n);
    return r;
}
/* the link file through that object: load = 0 writes o's data to it, 1 reads it into o */
static HRESULT sys51(L51 *o, const WCHAR *file, int load)
{
    void *l = shell51(), *f = NULL; char a[L51_ARGS]; HRESULT hr;
    if (!l) return E_NOINTERFACE;
    hr = ((HRESULT (WINAPI *)(void *, const GUID *, void **))VT51(l, 0))(l, &iid51_pfile, &f);
    if (hr != S_OK || !f) { rls51(l); return hr < 0 ? hr : E_NOINTERFACE; }
    if (load) {
        hr = ((HRESULT (WINAPI *)(void *, LPCWSTR, DWORD))VT51(f, 5))(f, file, 0);
        if (hr >= 0) {
            WORD hk = 0; int sh = 0, ix = 0; BYTE *pidl = NULL;
            a[0] = 0; ((HRESULT (WINAPI *)(void *, LPSTR, int, void *, DWORD))VT51(l, 3))(l, a, MAX_PATH, NULL, 0); a2w51(a, o->path, MAX_PATH);
            a[0] = 0; ((M2_51)VT51(l, 6))(l, a, MAX_PATH); a2w51(a, o->desc, MAX_PATH);
            a[0] = 0; ((M2_51)VT51(l, 8))(l, a, MAX_PATH); a2w51(a, o->dir, MAX_PATH);
            a[0] = 0; ((M2_51)VT51(l, 10))(l, a, L51_ARGS); a2w51(a, o->args, L51_ARGS);
            ((M1_51)VT51(l, 12))(l, &hk); o->hotkey = hk;
            ((M1_51)VT51(l, 14))(l, &sh); o->show = sh;
            a[0] = 0; ((HRESULT (WINAPI *)(void *, LPSTR, int, int *))VT51(l, 16))(l, a, MAX_PATH, &ix); a2w51(a, o->icon, MAX_PATH); o->iconidx = ix;
            if (o->idl) { HeapFree(GetProcessHeap(), 0, o->idl); o->idl = NULL; }
            if (!o->path[0] && ((M1_51)VT51(l, 4))(l, &pidl) == S_OK) o->idl = idl51(pidl);     /* (the list itself is the shell's allocator's) */
            o->rel[0] = 0; o->dirty = 0; hr = S_OK;
        }
    } else {
        if (o->path[0]) { w2a51(o->path, a, MAX_PATH); hr = ((M1_51)VT51(l, 20))(l, a); }
        else if (o->idl) hr = ((M1_51)VT51(l, 5))(l, o->idl);
        if (o->desc[0]) { w2a51(o->desc, a, MAX_PATH); ((M1_51)VT51(l, 7))(l, a); }
        if (o->dir[0])  { w2a51(o->dir, a, MAX_PATH); ((M1_51)VT51(l, 9))(l, a); }
        if (o->args[0]) { w2a51(o->args, a, L51_ARGS); ((M1_51)VT51(l, 11))(l, a); }
        if (o->icon[0]) { w2a51(o->icon, a, MAX_PATH); ((M2_51)VT51(l, 17))(l, a, o->iconidx); }
        if (o->hotkey) ((HRESULT (WINAPI *)(void *, WORD))VT51(l, 13))(l, o->hotkey);
        if (o->show) ((HRESULT (WINAPI *)(void *, int))VT51(l, 15))(l, o->show);
        hr = ((HRESULT (WINAPI *)(void *, LPCWSTR, BOOL))VT51(f, 6))(f, file, TRUE);
    }
    rls51(f); rls51(l);
    return hr;
}

/* the PIDL of the target: shimapi50.c's file-system lists */
void *rexsh_pidl_from_path(const WCHAR *p);
REXAPI BOOL WINAPI rex_SHGetPathFromIDListW(const BYTE *p, LPWSTR out);       /* shimapi50.c */

/* ---- IShellLinkW ------------------------------------------------------------ */
static HRESULT WINAPI w_getpath(void *t, LPWSTR p, int n, WIN32_FIND_DATAW *fd, DWORD fl)
{ L51 *o = FROMW(t); (void)fl; if (!p || n <= 0) return E_INVALIDARG; wcpy51(p, o->path, n); return getpath51(o, fd, NULL); }
static HRESULT WINAPI w_getidl(void *t, void **pidl)
{ L51 *o = FROMW(t); if (!pidl) return E_INVALIDARG; *pidl = o->path[0] ? rexsh_pidl_from_path(o->path) : NULL; return *pidl ? S_OK : S_FALSE; }
static HRESULT WINAPI w_setidl(void *t, const BYTE *pidl)
{
    L51 *o = FROMW(t); WCHAR p[MAX_PATH];
    if (!pidl) return E_INVALIDARG;
    if (is9x51()) {                                    /* the shell's own lists: a file by its path, everything else as it is */
        typedef BOOL (WINAPI *PF)(const BYTE *, LPSTR); char a[MAX_PATH];
        PF f = (PF)GetProcAddress(GetModuleHandleA("SHELL32.DLL"), "SHGetPathFromIDListA");
        if (!f) f = (PF)GetProcAddress(GetModuleHandleA("SHELL32.DLL"), "SHGetPathFromIDList");
        if (o->idl) HeapFree(GetProcessHeap(), 0, o->idl);
        o->idl = idl51(pidl); o->path[0] = 0; o->dirty = 1;
        if (f && f(pidl, a) && a[0]) { a2w51(a, p, MAX_PATH); setpath51(o, p); }
        return S_OK;
    }
    if (!rex_SHGetPathFromIDListW(pidl, p)) return E_INVALIDARG;
    setpath51(o, p); return S_OK;
}
static HRESULT WINAPI w_getdesc(void *t, LPWSTR p, int n) { return outw51(p, n, FROMW(t)->desc); }
static HRESULT WINAPI w_setdesc(void *t, LPCWSTR p) { L51 *o = FROMW(t); wcpy51(o->desc, p, MAX_PATH); o->dirty = 1; return S_OK; }
static HRESULT WINAPI w_getdir(void *t, LPWSTR p, int n) { return outw51(p, n, FROMW(t)->dir); }
static HRESULT WINAPI w_setdir(void *t, LPCWSTR p) { L51 *o = FROMW(t); wcpy51(o->dir, p, MAX_PATH); o->dirty = 1; return S_OK; }
static HRESULT WINAPI w_getargs(void *t, LPWSTR p, int n) { return outw51(p, n, FROMW(t)->args); }
static HRESULT WINAPI w_setargs(void *t, LPCWSTR p) { L51 *o = FROMW(t); wcpy51(o->args, p, L51_ARGS); o->dirty = 1; return S_OK; }
static HRESULT WINAPI w_gethot(void *t, WORD *h) { if (!h) return E_INVALIDARG; *h = FROMW(t)->hotkey; return S_OK; }
static HRESULT WINAPI w_sethot(void *t, WORD h) { FROMW(t)->hotkey = h; FROMW(t)->dirty = 1; return S_OK; }
static HRESULT WINAPI w_getshow(void *t, int *s) { if (!s) return E_INVALIDARG; *s = FROMW(t)->show; return S_OK; }
static HRESULT WINAPI w_setshow(void *t, int s) { FROMW(t)->show = s; FROMW(t)->dirty = 1; return S_OK; }
static HRESULT WINAPI w_geticon(void *t, LPWSTR p, int n, int *i)
{ L51 *o = FROMW(t); if (i) *i = o->iconidx; return outw51(p, n, o->icon); }
static HRESULT WINAPI w_seticon(void *t, LPCWSTR p, int i) { L51 *o = FROMW(t); wcpy51(o->icon, p, MAX_PATH); o->iconidx = i; o->dirty = 1; return S_OK; }
static HRESULT WINAPI w_setrel(void *t, LPCWSTR p, DWORD r) { L51 *o = FROMW(t); (void)r; wcpy51(o->rel, p, MAX_PATH); o->dirty = 1; return S_OK; }
static HRESULT WINAPI w_resolve(void *t, HWND h, DWORD f)
{
    L51 *o = FROMW(t); (void)h; (void)f;
    if (!o->path[0]) return S_FALSE;
    if (is9x51()) { char a[MAX_PATH]; w2a51(o->path, a, MAX_PATH); return GetFileAttributesA(a) != 0xFFFFFFFFUL ? S_OK : S_FALSE; }
    return GetFileAttributesW(o->path) != 0xFFFFFFFFUL ? S_OK : S_FALSE;
}
static HRESULT WINAPI w_setpath(void *t, LPCWSTR p) { setpath51(FROMW(t), p); return S_OK; }
static void *vtw51[] = { (void *)w_qi, (void *)w_add, (void *)w_rel, (void *)w_getpath, (void *)w_getidl, (void *)w_setidl,
    (void *)w_getdesc, (void *)w_setdesc, (void *)w_getdir, (void *)w_setdir, (void *)w_getargs, (void *)w_setargs,
    (void *)w_gethot, (void *)w_sethot, (void *)w_getshow, (void *)w_setshow, (void *)w_geticon, (void *)w_seticon,
    (void *)w_setrel, (void *)w_resolve, (void *)w_setpath };

/* ---- IShellLinkA ------------------------------------------------------------ */
static HRESULT WINAPI a_getpath(void *t, LPSTR p, int n, WIN32_FIND_DATAA *fd, DWORD fl)
{ L51 *o = FROMA(t); (void)fl; if (!p || n <= 0) return E_INVALIDARG; w2a51(o->path, p, n); return getpath51(o, NULL, fd); }
static HRESULT WINAPI a_getidl(void *t, void **pidl) { return w_getidl(&FROMA(t)->vtw, pidl); }
static HRESULT WINAPI a_setidl(void *t, const BYTE *pidl) { return w_setidl(&FROMA(t)->vtw, pidl); }
static HRESULT WINAPI a_getdesc(void *t, LPSTR p, int n) { return outa51(p, n, FROMA(t)->desc); }
static HRESULT WINAPI a_setdesc(void *t, LPCSTR p) { L51 *o = FROMA(t); a2w51(p, o->desc, MAX_PATH); o->dirty = 1; return S_OK; }
static HRESULT WINAPI a_getdir(void *t, LPSTR p, int n) { return outa51(p, n, FROMA(t)->dir); }
static HRESULT WINAPI a_setdir(void *t, LPCSTR p) { L51 *o = FROMA(t); a2w51(p, o->dir, MAX_PATH); o->dirty = 1; return S_OK; }
static HRESULT WINAPI a_getargs(void *t, LPSTR p, int n) { return outa51(p, n, FROMA(t)->args); }
static HRESULT WINAPI a_setargs(void *t, LPCSTR p) { L51 *o = FROMA(t); a2w51(p, o->args, L51_ARGS); o->dirty = 1; return S_OK; }
static HRESULT WINAPI a_gethot(void *t, WORD *h) { return w_gethot(&FROMA(t)->vtw, h); }
static HRESULT WINAPI a_sethot(void *t, WORD h) { return w_sethot(&FROMA(t)->vtw, h); }
static HRESULT WINAPI a_getshow(void *t, int *s) { return w_getshow(&FROMA(t)->vtw, s); }
static HRESULT WINAPI a_setshow(void *t, int s) { return w_setshow(&FROMA(t)->vtw, s); }
static HRESULT WINAPI a_geticon(void *t, LPSTR p, int n, int *i)
{ L51 *o = FROMA(t); if (i) *i = o->iconidx; return outa51(p, n, o->icon); }
static HRESULT WINAPI a_seticon(void *t, LPCSTR p, int i) { L51 *o = FROMA(t); a2w51(p, o->icon, MAX_PATH); o->iconidx = i; o->dirty = 1; return S_OK; }
static HRESULT WINAPI a_setrel(void *t, LPCSTR p, DWORD r) { L51 *o = FROMA(t); (void)r; a2w51(p, o->rel, MAX_PATH); o->dirty = 1; return S_OK; }
static HRESULT WINAPI a_resolve(void *t, HWND h, DWORD f) { return w_resolve(&FROMA(t)->vtw, h, f); }
static HRESULT WINAPI a_setpath(void *t, LPCSTR p) { WCHAR w[MAX_PATH]; a2w51(p, w, MAX_PATH); setpath51(FROMA(t), w); return S_OK; }
static void *vta51[] = { (void *)a_qi, (void *)a_add, (void *)a_rel, (void *)a_getpath, (void *)a_getidl, (void *)a_setidl,
    (void *)a_getdesc, (void *)a_setdesc, (void *)a_getdir, (void *)a_setdir, (void *)a_getargs, (void *)a_setargs,
    (void *)a_gethot, (void *)a_sethot, (void *)a_getshow, (void *)a_setshow, (void *)a_geticon, (void *)a_seticon,
    (void *)a_setrel, (void *)a_resolve, (void *)a_setpath };

/* ---- the file (MS-SHLLINK) ---------------------------------------------- */
#define LF_LINKINFO  0x02
#define LF_NAME      0x04
#define LF_RELPATH   0x08
#define LF_WORKDIR   0x10
#define LF_ARGS      0x20
#define LF_ICON      0x40
#define LF_UNICODE   0x80
#define LF_IDLIST    0x01

typedef struct { BYTE *b; DWORD n, cap; int bad; } B51;
static void put51(B51 *b, const void *p, DWORD n)
{
    if (b->bad) return;
    if (b->n + n > b->cap) {
        DWORD c = (b->cap ? b->cap * 2 : 1024); BYTE *nb;
        while (c < b->n + n) c *= 2;
        nb = b->b ? (BYTE *)HeapReAlloc(GetProcessHeap(), 0, b->b, c) : (BYTE *)HeapAlloc(GetProcessHeap(), 0, c);
        if (!nb) { b->bad = 1; return; }
        b->b = nb; b->cap = c;
    }
    memcpy(b->b + b->n, p, n); b->n += n;
}
static void put32(B51 *b, DWORD v) { put51(b, &v, 4); }
static void put16(B51 *b, WORD v) { put51(b, &v, 2); }
static void putstr51(B51 *b, const WCHAR *s)
{
    int n = wlen51(s);
    put16(b, (WORD)n); put51(b, s, (DWORD)n * 2);
}

/* the properties as a block of the link file: per format identifier a storage
 * ("1SPS", the identifier, the values, 0), and 0 behind the last one */
static void props51(L51 *o, B51 *b)
{
    DWORD n = 0, i, j, at = b->n, st, sz; KEY51 k, q; PV51 v; int len;
    if (!o->ps || s_count(&o->vts, &n) != S_OK || !n) return;
    put32(b, 0); put32(b, 0xA0000009UL);
    for (i = 0; i < n; i++) {
        if (s_at(&o->vts, i, &k) != S_OK) continue;
        for (j = 0; j < i; j++) if (s_at(&o->vts, j, &q) == S_OK && guideq51(&q.f, &k.f)) break;
        if (j < i) continue;                           /* this identifier's storage is written already */
        st = b->n; put32(b, 0); put32(b, 0x53505331UL); put51(b, &k.f, 16);
        for (j = i; j < n; j++) {
            if (s_at(&o->vts, j, &q) != S_OK || !guideq51(&q.f, &k.f)) continue;
            memset(&v, 0, sizeof v); if (s_get(&o->vts, &q, &v) != S_OK) continue;
            sz = b->n; put32(b, 0); put32(b, q.pid); put51(b, "", 1);
            if ((v.vt == 31 /* VT_LPWSTR */ || v.vt == 8 /* VT_BSTR */) && v.u.s) {
                len = wlen51(v.u.s) + 1; put32(b, 31); put32(b, (DWORD)len); put51(b, v.u.s, (DWORD)len * 2); if (len & 1) put16(b, 0);
            } else if (v.vt == 11 /* VT_BOOL */) { put32(b, 11); put16(b, (WORD)v.u.b); put16(b, 0); }
            else if (v.vt == 19 || v.vt == 3) { put32(b, v.vt); put32(b, v.u.d); }       /* VT_UI4, VT_I4 */
            else if (v.vt == 64 || v.vt == 21) { put32(b, v.vt); put51(b, &v.u.q, 8); }  /* VT_FILETIME, VT_UI8 */
            else if (v.vt == 72 /* VT_CLSID */ && v.u.g) { put32(b, 72); put51(b, v.u.g, 16); }
            else { if (v.vt) rexsh_trace("shell link: a property of a kind that is not written", "", v.vt, q.pid); b->n = sz; rex_PropVariantClear(&v); continue; }
            rex_PropVariantClear(&v);
            if (!b->bad) *(DWORD *)(b->b + sz) = b->n - sz;
        }
        put32(b, 0); if (!b->bad) *(DWORD *)(b->b + st) = b->n - st;
    }
    put32(b, 0); if (!b->bad) *(DWORD *)(b->b + at) = b->n - at;
}
static void getprops51(L51 *o, const BYTE *d, DWORD n)  /* d: behind the signature */
{
    DWORD p = 0, st, e, z; KEY51 k; PV51 v; WORD vt;
    while (p + 28 <= n && (st = *(const DWORD *)(d + p)) >= 28 && st <= n - p && *(const DWORD *)(d + p + 4) == 0x53505331UL) {
        memcpy(&k.f, d + p + 8, 16); e = p + st; p += 24;
        while (p + 13 <= e && (z = *(const DWORD *)(d + p)) >= 13 && z <= e - p) {
            const BYTE *q = d + p + 13; DWORD r = z - 13;
            k.pid = *(const DWORD *)(d + p + 4); vt = *(const WORD *)(d + p + 9); memset(&v, 0, sizeof v); v.vt = vt;
            if (vt == 31 && r >= 6) { DWORD c = *(const DWORD *)q; WCHAR *w; if (c && c <= (r - 4) / 2 && (w = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (c + 1) * 2)) != NULL) { memcpy(w, q + 4, c * 2); w[c] = 0; v.u.s = w; s_set(&o->vts, &k, &v); HeapFree(GetProcessHeap(), 0, w); } }
            else if (vt == 11 && r >= 2) { v.u.b = *(const SHORT *)q; s_set(&o->vts, &k, &v); }
            else if ((vt == 19 || vt == 3) && r >= 4) { v.u.d = *(const DWORD *)q; s_set(&o->vts, &k, &v); }
            else if ((vt == 64 || vt == 21) && r >= 8) { memcpy(&v.u.q, q, 8); s_set(&o->vts, &k, &v); }
            else if (vt == 72 && r >= 16) { GUID g; memcpy(&g, q, 16); v.u.g = &g; s_set(&o->vts, &k, &v); }
            p += z;
        }
        p = e;
    }
}

/* A volume without long names (FAT under Windows NT 3.x's own driver, which
 * answers ERROR_INVALID_NAME for "Mozilla Firefox.lnk"): the link file goes
 * under an 8.3 alias of every long component instead - the first four letters
 * or digits and four hex digits of a hash of the long name, the extension's
 * first three - the same for Save and Load, so a link saved there loads again
 * by its long name.  The Program Manager item keeps the long name.  (With
 * FATWIN, or on NTFS, the long name itself is used.)  Measured on NT 3.1 / FAT:
 * SHTEST's IPersistFile::Save of "SHTEST probe.lnk" failed with 0x8007007B. */
static int is83c51(const WCHAR *c, int n)
{
    int i, dot = -1;
    for (i = 0; i < n; i++) {
        WCHAR x = c[i];
        if (x == '.') { if (dot >= 0 || i == 0) return 0; dot = i; continue; }
        if (x <= ' ' || x > 0x7E || x == '"' || x == '*' || x == '+' || x == ',' || x == '/' || x == ':' ||
            x == ';' || x == '<' || x == '=' || x == '>' || x == '?' || x == '[' || x == ']' || x == '|') return 0;
    }
    if (dot < 0) return n >= 1 && n <= 8;
    return dot <= 8 && n - dot - 1 <= 3;
}
static int short51(const WCHAR *in, WCHAR *out, int cap)
{
    int i = 0, o = 0, changed = 0;
    if (!in || !in[0]) return 0;
    if (in[0] && in[1] == ':') { if (cap < 4) return 0; out[o++] = in[i++]; out[o++] = in[i++]; }
    while (in[i]) {
        int st, n, k, dot = -1; DWORD hs = 2166136261UL;
        if (in[i] == '\\' || in[i] == '/') { if (o >= cap - 1) return 0; out[o++] = '\\'; i++; continue; }
        st = i; while (in[i] && in[i] != '\\' && in[i] != '/') i++;
        n = i - st;
        if (is83c51(in + st, n) || (n <= 2 && in[st] == '.')) {
            if (o + n >= cap) return 0;
            for (k = 0; k < n; k++) out[o++] = in[st + k];
            continue;
        }
        for (k = 0; k < n; k++) {
            WCHAR x = in[st + k]; if (x >= 'a' && x <= 'z') x = (WCHAR)(x - 32);
            hs = (hs ^ x) * 16777619UL; if (x == '.') dot = k;
        }
        if (o + 13 >= cap) return 0;
        { int m = 0;
          for (k = 0; k < (dot >= 0 ? dot : n) && m < 4; k++) {
              WCHAR x = in[st + k];
              if (x >= 'a' && x <= 'z') x = (WCHAR)(x - 32);
              if ((x >= 'A' && x <= 'Z') || (x >= '0' && x <= '9')) { out[o++] = x; m++; }
          }
          if (!m) out[o++] = 'L';
          for (k = 3; k >= 0; k--) out[o++] = (WCHAR)("0123456789ABCDEF"[(hs >> (k * 4 + 16)) & 15]);
          if (dot >= 0) {
              int e = 0; out[o++] = '.';
              for (k = dot + 1; k < n && e < 3; k++) {
                  WCHAR x = in[st + k];
                  if (x >= 'a' && x <= 'z') x = (WCHAR)(x - 32);
                  if ((x >= 'A' && x <= 'Z') || (x >= '0' && x <= '9')) { out[o++] = x; e++; }
              }
              if (!e) o--;
          }
        }
        changed = 1;
    }
    out[o] = 0;
    return changed;
}
static int nolfn51(const WCHAR *file)
{
    char root[4]; DWORD ml = 255, fl = 0, sn = 0;
    if (!file || !file[0] || file[1] != ':') return 0;
    root[0] = (char)file[0]; root[1] = ':'; root[2] = '\\'; root[3] = 0;
    if (!GetVolumeInformationA(root, NULL, 0, &sn, &ml, &fl, NULL, 0)) return 0;
    return ml < 255;
}
static void mkdirs51(const WCHAR *path)          /* the folders above a file */
{
    WCHAR d[MAX_PATH]; int i;
    wcpy51(d, path, MAX_PATH);
    for (i = 3; d[i]; i++)
        if (d[i] == '\\') { d[i] = 0; CreateDirectoryW(d, NULL); d[i] = '\\'; }
}

static HRESULT save51(L51 *o, const WCHAR *file)
{
    B51 b; DWORD flags = LF_UNICODE, attrs = 0, size = 0, w; FILETIME ft[3]; HANDLE h; char base[MAX_PATH];
    memset(&b, 0, sizeof b); memset(ft, 0, sizeof ft);
    if (o->path[0]) {
        WIN32_FIND_DATAW fd; WIN32_FIND_DATAA fa;
        flags |= LF_LINKINFO;
        if (!is9x51() && getpath51(o, &fd, NULL) == S_OK && fd.cFileName[0]) {
            attrs = fd.dwFileAttributes; size = fd.nFileSizeLow;
            ft[0] = fd.ftCreationTime; ft[1] = fd.ftLastAccessTime; ft[2] = fd.ftLastWriteTime;
        } else if (getpath51(o, NULL, &fa) == S_OK && fa.cFileName[0]) {
            attrs = fa.dwFileAttributes; size = fa.nFileSizeLow;
            ft[0] = fa.ftCreationTime; ft[1] = fa.ftLastAccessTime; ft[2] = fa.ftLastWriteTime;
        }
    }
    if (o->desc[0]) flags |= LF_NAME;
    if (o->rel[0] || o->path[0]) flags |= LF_RELPATH;
    if (o->dir[0]) flags |= LF_WORKDIR;
    if (o->args[0]) flags |= LF_ARGS;
    if (o->icon[0]) flags |= LF_ICON;
    put32(&b, 0x4C); put51(&b, &clsid51_link, 16); put32(&b, flags); put32(&b, attrs);
    put51(&b, ft, sizeof ft); put32(&b, size); put32(&b, (DWORD)o->iconidx);
    put32(&b, (DWORD)(o->show ? o->show : SW_SHOWNORMAL)); put16(&b, o->hotkey); put16(&b, 0); put32(&b, 0); put32(&b, 0);
    if (flags & LF_LINKINFO) {                         /* VolumeID + LocalBasePath */
        char root[4]; DWORD serial = 0, ml, ff, type, volsize, total, pathlen;
        w2a51(o->path, base, MAX_PATH);
        pathlen = (DWORD)strlen(base) + 1;
        root[0] = base[0]; root[1] = ':'; root[2] = '\\'; root[3] = 0;
        type = base[1] == ':' ? GetDriveTypeA(root) : 4;
        if (base[1] == ':') GetVolumeInformationA(root, NULL, 0, &serial, &ml, &ff, NULL, 0);
        volsize = 0x10 + 1;
        total = 0x1C + volsize + pathlen + 1;
        put32(&b, total); put32(&b, 0x1C); put32(&b, 1 /* VolumeIDAndLocalBasePath */);
        put32(&b, 0x1C); put32(&b, 0x1C + volsize); put32(&b, 0); put32(&b, 0x1C + volsize + pathlen);
        put32(&b, volsize); put32(&b, type); put32(&b, serial); put32(&b, 0x10); put51(&b, "", 1);
        put51(&b, base, pathlen);
        put51(&b, "", 1);                              /* CommonPathSuffix */
    }
    if (flags & LF_NAME) putstr51(&b, o->desc);
    if (flags & LF_RELPATH) putstr51(&b, o->rel[0] ? o->rel : o->path);
    if (flags & LF_WORKDIR) putstr51(&b, o->dir);
    if (flags & LF_ARGS) putstr51(&b, o->args);
    if (flags & LF_ICON) putstr51(&b, o->icon);
    props51(o, &b);
    put32(&b, 0);                                      /* terminal block */
    if (b.bad) { if (b.b) HeapFree(GetProcessHeap(), 0, b.b); return E_OUTOFMEMORY; }
    if (is9x51()) { char a[MAX_PATH]; w2a51(file, a, MAX_PATH); h = CreateFileA(a, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL); }
    else h = CreateFileW(file, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) { DWORD e = GetLastError(); HeapFree(GetProcessHeap(), 0, b.b); return HRESULT_FROM_WIN32(e); }
    w = 0;
    if (!WriteFile(h, b.b, b.n, &w, NULL) || w != b.n) {
        DWORD e = GetLastError(); CloseHandle(h); HeapFree(GetProcessHeap(), 0, b.b); return HRESULT_FROM_WIN32(e);
    }
    CloseHandle(h);
    HeapFree(GetProcessHeap(), 0, b.b);
    return S_OK;
}

static int getstr51(const BYTE *d, DWORD n, DWORD *at, int uni, WCHAR *out, int cap)
{
    WORD cc; DWORD bytes;
    if (*at + 2 > n) return 0;
    cc = (WORD)(d[*at] | (d[*at + 1] << 8)); *at += 2;
    bytes = uni ? (DWORD)cc * 2 : cc;
    if (*at + bytes > n) return 0;
    if (out) {
        int k, m = cc < cap - 1 ? cc : cap - 1;
        if (uni) { for (k = 0; k < m; k++) out[k] = (WCHAR)(d[*at + 2 * k] | (d[*at + 2 * k + 1] << 8)); out[m] = 0; }
        else {
            char a[MAX_PATH + 1]; int l = cc < MAX_PATH ? cc : MAX_PATH;
            memcpy(a, d + *at, l); a[l] = 0; a2w51(a, out, cap);
        }
    }
    *at += bytes;
    return 1;
}
static HRESULT load51(L51 *o, const WCHAR *file)
{
    HANDLE h; DWORD n = 0, got = 0, flags, at; BYTE *d; int uni;
    if (is9x51()) { char a[MAX_PATH]; w2a51(file, a, MAX_PATH); h = CreateFileA(a, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); }
    else h = CreateFileW(file, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return HRESULT_FROM_WIN32(GetLastError());
    n = GetFileSize(h, NULL);
    if (n < 0x4C || n > 1024 * 1024) { CloseHandle(h); return E_FAIL; }
    d = (BYTE *)HeapAlloc(GetProcessHeap(), 0, n);
    if (!d) { CloseHandle(h); return E_OUTOFMEMORY; }
    if (!ReadFile(h, d, n, &got, NULL) || got != n || *(DWORD *)d != 0x4C || memcmp(d + 4, &clsid51_link, 16)) {
        CloseHandle(h); HeapFree(GetProcessHeap(), 0, d); return E_FAIL;
    }
    CloseHandle(h);
    flags = *(DWORD *)(d + 0x14); uni = (flags & LF_UNICODE) != 0;
    o->path[0] = o->dir[0] = o->icon[0] = o->desc[0] = o->rel[0] = o->args[0] = 0;
    o->iconidx = *(int *)(d + 0x38); o->show = *(int *)(d + 0x3C); o->hotkey = *(WORD *)(d + 0x40);
    at = 0x4C;
    if (flags & LF_IDLIST) {
        WORD sz;
        if (at + 2 > n) goto bad;
        sz = (WORD)(d[at] | (d[at + 1] << 8)); at += 2 + sz;
    }
    if (flags & LF_LINKINFO) {
        DWORD li, lflags, lbase;
        if (at + 0x1C > n) goto bad;
        li = *(DWORD *)(d + at); lflags = *(DWORD *)(d + at + 8); lbase = *(DWORD *)(d + at + 0x10);
        if ((lflags & 1) && lbase && at + lbase < n) {
            char a[MAX_PATH + 1]; DWORD k;
            for (k = 0; k < MAX_PATH && at + lbase + k < n && d[at + lbase + k]; k++) a[k] = (char)d[at + lbase + k];
            a[k] = 0;
            a2w51(a, o->path, MAX_PATH);
        }
        at += li;
    }
    if ((flags & LF_NAME) && !getstr51(d, n, &at, uni, o->desc, MAX_PATH)) goto bad;
    if ((flags & LF_RELPATH) && !getstr51(d, n, &at, uni, o->rel, MAX_PATH)) goto bad;
    if ((flags & LF_WORKDIR) && !getstr51(d, n, &at, uni, o->dir, MAX_PATH)) goto bad;
    if ((flags & LF_ARGS) && !getstr51(d, n, &at, uni, o->args, L51_ARGS)) goto bad;
    if ((flags & LF_ICON) && !getstr51(d, n, &at, uni, o->icon, MAX_PATH)) goto bad;
    if (o->ps) { ((ULONG (WINAPI *)(void *))(*(void ***)o->ps)[2])(o->ps); o->ps = NULL; }     /* (those of the file before) */
    while (at + 8 <= n) {                              /* what stands behind the strings */
        DWORD z = *(DWORD *)(d + at);
        if (z < 8 || z > n - at) break;
        if (*(DWORD *)(d + at + 4) == 0xA0000009UL) getprops51(o, d + at + 8, z - 8);
        at += z;
    }
    if (!o->path[0] && o->rel[0]) {                    /* relative to the link's own folder */
        WCHAR p[MAX_PATH]; int k = wlen51(file);
        wcpy51(p, file, MAX_PATH);
        while (k > 0 && p[k - 1] != '\\') k--;
        p[k] = 0;
        if (k + wlen51(o->rel) < MAX_PATH) { wcpy51(p + k, o->rel, MAX_PATH - k); setpath51(o, p); }
    }
    HeapFree(GetProcessHeap(), 0, d);
    o->dirty = 0;
    return S_OK;
bad:
    HeapFree(GetProcessHeap(), 0, d);
    return E_FAIL;
}

/* ---- Program Manager ------------------------------------------------------ */
#include "rexpmdde.h"
/* "under" = the part of p below dir ("" when p is directly in it), or NULL */
static const WCHAR *below51(const WCHAR *p, const WCHAR *dir)
{
    int k;
    if (!dir[0]) return NULL;
    for (k = 0; dir[k]; k++) {
        WCHAR a = p[k], b = dir[k];
        if (a >= 'a' && a <= 'z') a = (WCHAR)(a - 32);
        if (b >= 'a' && b <= 'z') b = (WCHAR)(b - 32);
        if (a != b) return NULL;
    }
    if (p[k] != '\\') return NULL;
    return p + k + 1;
}
/* a ProgMan argument: quoted when it holds a comma or a bracket (and no
 * quote of its own, which Program Manager cannot nest) */
static void arg51(char *out, int cap, const char *a)
{
    int k, q = 0, o = 0;
    for (k = 0; a[k]; k++) if (a[k] == ',' || a[k] == '(' || a[k] == ')' || a[k] == '[' || a[k] == ']') q = 1;
    if (k && a[k - 1] == ' ') q = 1;                         /* (a long name cut behind a word: the blank belongs to it) */
    if (strchr(a, '"')) q = 0;
    if (q && o < cap - 1) out[o++] = '"';
    for (k = 0; a[k] && o < cap - 2; k++) out[o++] = a[k];
    if (q && o < cap - 1) out[o++] = '"';
    out[o] = 0;
}
typedef struct {
    WCHAR d[MAX_PATH], group[MAX_PATH], name[MAX_PATH];
    char g[MAX_PATH + 2], nm[MAX_PATH + 2], icon[MAX_PATH + 2], wd[MAX_PATH + 2], tgt[MAX_PATH + 2];
    char tmp[MAX_PATH * 2], ar[L51_ARGS * 2], cmdraw[L51_ARGS * 2 + MAX_PATH + 4], cmd[L51_ARGS * 2 + MAX_PATH + 8];
    char c2[L51_ARGS * 2 + MAX_PATH * 4 + 64];
} P51;
REXAPI DWORD WINAPI rex_GetShortPathNameA(LPCSTR l, LPSTR s, DWORD n);
/* The item will be started by Program Manager, outside REXLDR: when this
 * program runs under REXLDR (REX_LDR set), its target is prepared now -
 * "REXLDR /PREP <file>", patched in place with the original kept in _REX\
 * (src/loader/rexldr.c) - as REXCORE does for a program started by one that
 * runs under REXLDR.  (Notepad++'s installer on NT 3.51: the item gave
 * "Unexpected DOS error: 11", the installed program not being prepared.) */
/* Program Manager comes to the front when a group is shown (measured on NT
 * 3.1: it covered the last page of Winamp's and of Pale Moon's setup).  What
 * was in front before - the setup program - goes there again. */
static HWND g_front51; static DWORD g_front51t;
static int isprogman51(HWND h) { char c[40]; return h && GetClassNameA(h, c, sizeof c) && !lstrcmpiA(c, "Progman"); }
static HWND front51(void)            /* several items one after the other: Program Manager may still be in front from the one before */
{
    HWND h = GetForegroundWindow();
    if (isprogman51(h) && g_front51 && GetTickCount() - g_front51t < 10000 && IsWindow(g_front51)) return g_front51;
    return h;
}
static void back51(HWND was)         /* it comes to the front by itself, sometimes only after its answer (Python's uninstaller on NT 3.51 went on behind it) */
{
    HWND now; int i;
    if (!was || isprogman51(was) || !IsWindow(was) || !IsWindowVisible(was)) return;
    g_front51 = was; g_front51t = GetTickCount();
    for (i = 0; i < 8; i++, Sleep(25)) {
        now = GetForegroundWindow();
        if (now != was && isprogman51(now)) { SetForegroundWindow(was); break; }
    }
}
int rexsh_x64_file(const char *f);                       /* shimapi530.c: an x64 program on a 32-bit Windows */
static int x64_51(const WCHAR *w) { char f[MAX_PATH]; return w && WideCharToMultiByte(CP_ACP, 0, w, -1, f, MAX_PATH, NULL, NULL) && rexsh_x64_file(f); }
static void prep51(const WCHAR *path)
{
    char ldr[MAX_PATH], f[MAX_PATH], cmd[2 * MAX_PATH + 16], win[MAX_PATH];
    STARTUPINFOA si; PROCESS_INFORMATION pi; int n, hm; DWORD e = GetLastError();
    if (!path || !GetEnvironmentVariableA("REX_LDR", ldr, MAX_PATH)) return;
    if (!WideCharToMultiByte(CP_ACP, 0, path, -1, f, MAX_PATH, NULL, NULL)) return;
    n = lstrlenA(f);
    if (n < 5 || lstrcmpiA(f + n - 4, ".exe") || GetFileAttributesA(f) == 0xFFFFFFFFUL || rexsh_x64_file(f)) return;      /* (an x64 program is not prepared, REX64 runs it) */
    n = (int)GetWindowsDirectoryA(win, MAX_PATH);
    if (n > 0 && lstrlenA(f) > n) { char c = f[n]; int same; f[n] = 0; same = !lstrcmpiA(f, win); f[n] = c; if (same) return; }
    {   /* REXLDR works with the system's names: the 8.3 form on NT 3.1's FAT (shimapi90.c) */
        char sh[MAX_PATH]; const char *m = rexsh_lfn_a(f, sh, MAX_PATH, 0);
        if (m == sh) lstrcpyA(f, sh);
    }
    wsprintfA(cmd, "\"%s\" /PREP \"%s\"", ldr, f);
    memset(&si, 0, sizeof si); si.cb = sizeof si;
    /* the program is for itself: not this set-up's Windows Installer (rexcore.c run_ldr says so for what is loaded here) */
    hm = GetEnvironmentVariableA("REX_MSI", win, 8) > 0; if (hm) SetEnvironmentVariableA("REX_MSI", NULL);
    if (CreateProcessA(ldr, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        /* as long as it takes (rexcore.c run_ldr); this thread's windows are painted meanwhile, nothing else is fetched: the page of
         * Node.js 22's set-up stood there empty for the minutes node.exe took */
        while (MsgWaitForMultipleObjects(1, &pi.hProcess, FALSE, INFINITE, QS_PAINT) == WAIT_OBJECT_0 + 1) {
            MSG m; int k;
            for (k = 0; k < 64 && PeekMessageA(&m, NULL, WM_PAINT, WM_PAINT, PM_REMOVE); k++) DispatchMessageA(&m);
        }
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    }
    if (hm) SetEnvironmentVariableA("REX_MSI", "1");
    rexsh_trace("shell link: target prepared", f, 0, 0);
    SetLastError(e);
}
/* Windows NT 4.0 and later have shell links of their own, and the program a set-up made one for was not prepared: started from its
 * icon it is not REXLDR's.  (Measured on Windows 2000 SP4: Office 2007 "has been successfully installed", then Word's icon gave
 * "The procedure entry point TzSpecificLocalTimeToSystemTime could not be located".)  The system's object goes on doing the work; its
 * IPersistFile::Save, in this process alone, is followed by a look at the link's target.  A target that is not there yet (a set-up
 * that makes its links first) waits for the next link.  Only in programs of RetroExtender's: Explorer saves links too. */
typedef HRESULT (WINAPI *WSAVE51)(void *, LPCOLESTR, BOOL); static WSAVE51 g_wsave51; static void **g_wsavevt51;
static WCHAR *g_wlate51[32]; static int g_nwlate51;
/* A link of ours that starts an x64 program: "REXLDR "program" arguments" (relink51).  The program that made it, or its uninstaller, looks for its own
 * program in it: the target and the arguments are told as they were given (Mozilla's uninstaller left the icon on the desktop: the link was not its) */
typedef HRESULT (WINAPI *GPW51)(void *, LPWSTR, int, void *, DWORD); typedef HRESULT (WINAPI *GPA51)(void *, LPSTR, int, void *, DWORD); typedef HRESULT (WINAPI *GAW51)(void *, LPWSTR, int); typedef HRESULT (WINAPI *GAA51)(void *, LPSTR, int);
static GPW51 g_gpw51; static GPA51 g_gpa51; static GAW51 g_gaw51; static GAA51 g_gaa51;
static int ours51(const char *path, const char *args, char *prog, const char **rest)      /* PROG: MAX_PATH */
{
    char ldr[MAX_PATH], sh[MAX_PATH]; int n;
    if (!GetEnvironmentVariableA("REX_LDR", ldr, MAX_PATH) || args[0] != '"') return 0;
    if (lstrcmpiA(ldr, path) && (!rex_GetShortPathNameA(ldr, sh, MAX_PATH) || lstrcmpiA(sh, path)) && (!rex_GetShortPathNameA(path, sh, MAX_PATH) || lstrcmpiA(sh, ldr))) return 0;
    for (n = 0; args[n + 1] && args[n + 1] != '"' && n < MAX_PATH - 1; n++) prog[n] = args[n + 1]; prog[n] = 0;
    if (n < 7 || args[n + 1] != '"' || lstrcmpiA(prog + n - 4, ".exe")) return 0;
    args += n + 2; if (*args == ' ') args++; *rest = args; return 1;
}
static HRESULT WINAPI gpa51(void *l, LPSTR b, int n, void *fd, DWORD fl)
{
    char p[MAX_PATH], a[L51_ARGS], g[MAX_PATH]; const char *r; HRESULT hr = g_gpa51(l, b, n, fd, fl);
    p[0] = a[0] = 0; if (b && n > 0 && g_gpa51(l, p, MAX_PATH, NULL, 0) >= 0 && p[0] && g_gaa51(l, a, L51_ARGS) >= 0 && ours51(p, a, g, &r) && lstrlenA(g) < n) { lstrcpyA(b, g); if (fd) memset(fd, 0, sizeof(WIN32_FIND_DATAA)); return S_OK; }
    return hr;
}
static HRESULT WINAPI gaa51(void *l, LPSTR b, int n)
{
    char p[MAX_PATH], a[L51_ARGS], g[MAX_PATH]; const char *r;
    p[0] = a[0] = 0; if (b && n > 0 && g_gpa51(l, p, MAX_PATH, NULL, 0) >= 0 && p[0] && g_gaa51(l, a, L51_ARGS) >= 0 && ours51(p, a, g, &r)) { rexl_strcpyn(b, r, n); return S_OK; }
    return g_gaa51(l, b, n);
}
static HRESULT WINAPI gpw51(void *l, LPWSTR b, int n, void *fd, DWORD fl)
{
    WCHAR pw[MAX_PATH], aw[L51_ARGS]; char p[MAX_PATH], a[L51_ARGS * 2], g[MAX_PATH]; const char *r; HRESULT hr = g_gpw51(l, b, n, fd, fl);
    pw[0] = aw[0] = 0; if (b && n > 0 && g_gpw51(l, pw, MAX_PATH, NULL, 0) >= 0 && pw[0] && g_gaw51(l, aw, L51_ARGS) >= 0) { w2a51(pw, p, sizeof p); w2a51(aw, a, sizeof a);
        if (ours51(p, a, g, &r)) { WCHAR gw[MAX_PATH]; int k; for (k = 0; aw[k + 1] && aw[k + 1] != '"' && k < MAX_PATH - 1; k++) gw[k] = aw[k + 1]; gw[k] = 0; if (k < n) { lstrcpyW(b, gw); if (fd) memset(fd, 0, sizeof(WIN32_FIND_DATAW)); return S_OK; } } }
    return hr;
}
static HRESULT WINAPI gaw51(void *l, LPWSTR b, int n)
{
    WCHAR pw[MAX_PATH], aw[L51_ARGS]; char p[MAX_PATH], a[L51_ARGS * 2], g[MAX_PATH]; const char *r;
    pw[0] = aw[0] = 0; if (b && n > 0 && g_gpw51(l, pw, MAX_PATH, NULL, 0) >= 0 && pw[0] && g_gaw51(l, aw, L51_ARGS) >= 0) { w2a51(pw, p, sizeof p); w2a51(aw, a, sizeof a);
        if (ours51(p, a, g, &r)) { int k, j = 0; for (k = 1; aw[k] && aw[k] != '"'; k++) ; if (aw[k]) k++; if (aw[k] == ' ') k++; for (; aw[k] && j < n - 1; k++) b[j++] = aw[k]; b[j] = 0; return S_OK; } }
    return g_gaw51(l, b, n);
}
static void patch51(void **vt, int i, void *f, void **was) { DWORD o; if (vt[i] != f && VirtualProtect(&vt[i], sizeof(void *), PAGE_READWRITE, &o)) { *was = vt[i]; vt[i] = f; VirtualProtect(&vt[i], sizeof(void *), o, &o); } }
/* An x64 program: Windows cannot start it from its icon.  The link starts REXLDR with it (which gives it to REX64), with the program's icon; the set-up's
 * own object keeps what the set-up wrote into it.  L: the IShellLinkW, T: its IPersistFile */
static HRESULT relink51(void *l, void *t, LPCOLESTR file, BOOL keep, const WCHAR *w)
{
    typedef HRESULT (WINAPI *GS)(void *, LPWSTR, int); typedef HRESULT (WINAPI *SS)(void *, LPCWSTR); typedef HRESULT (WINAPI *GI)(void *, LPWSTR, int, int *); typedef HRESULT (WINAPI *SI)(void *, LPCWSTR, int);
    void **v = *(void ***)l; WCHAR ldr[MAX_PATH], ico[MAX_PATH], *a, *b; char la[MAX_PATH]; int n = 0; HRESULT hr = E_FAIL;
    if (!GetEnvironmentVariableA("REX_LDR", la, MAX_PATH) || !MultiByteToWideChar(CP_ACP, 0, la, -1, ldr, MAX_PATH)) return hr;
    a = (WCHAR *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 2 * (2 * L51_ARGS + MAX_PATH + 8)); if (!a) return hr; b = a + L51_ARGS; ico[0] = 0;
    ((GS)v[10])(l, a, L51_ARGS - 1); ((GI)v[16])(l, ico, MAX_PATH, &n);
    b[0] = '"'; lstrcpyW(b + 1, w); lstrcatW(b, L"\""); if (a[0]) { lstrcatW(b, L" "); lstrcatW(b, a); }
    if (((SS)v[20])(l, ldr) >= 0 && ((SS)v[11])(l, b) >= 0) {
        const WCHAR *src = ico[0] ? ico : w; char f[MAX_PATH], home[MAX_PATH], ic[MAX_PATH + 24]; WCHAR wi[MAX_PATH + 24]; int k;
        if (x64_51(src) && WideCharToMultiByte(CP_ACP, 0, src, -1, f, MAX_PATH, NULL, NULL) && rexsh_home(home) && (k = lstrlenA(home)) > 1 && k < MAX_PATH - 24) {      /* Explorer reads no icon out of an x64 file */
            if (home[k - 1] == '\\') home[k - 1] = 0;
            rex_icon_name(home, f, n + 0x10000, ic); if (rex_icon_whole(f, n, ic) && MultiByteToWideChar(CP_ACP, 0, ic, -1, wi, MAX_PATH)) ((SI)v[17])(l, wi, 0); else if (!ico[0]) ((SI)v[17])(l, w, 0);
        } else if (!ico[0]) ((SI)v[17])(l, w, 0);
        hr = g_wsave51(t, file, keep);
    }
    ((SS)v[20])(l, w); ((SS)v[11])(l, a); ((SI)v[17])(l, ico, n);
    { char f[MAX_PATH]; if (WideCharToMultiByte(CP_ACP, 0, w, -1, f, MAX_PATH, NULL, NULL)) rexsh_trace("shell link: an x64 program, started through REXLDR", f, (DWORD)hr, 0); }
    HeapFree(GetProcessHeap(), 0, a); return hr;
}
/* the program came after its link: the link is read again */
static void latelink51(const WCHAR *w, const WCHAR *file)
{
    static const GUID linkw = { 0x000214F9, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }, pfile = { 0x0000010B, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
    typedef HRESULT (WINAPI *CCI)(const GUID *, void *, DWORD, const GUID *, void **); typedef HRESULT (WINAPI *QI)(void *, const GUID *, void **); typedef HRESULT (WINAPI *LD)(void *, LPCOLESTR, DWORD); typedef ULONG (WINAPI *RL)(void *);
    HMODULE m = GetModuleHandleA("OLE32.DLL"); CCI f = m ? (CCI)GetProcAddress(m, "CoCreateInstance") : NULL; void *l = NULL, *t = NULL; if (!f || !file[0]) return;
    if (f(&clsid51_link, NULL, 1, &linkw, &l) < 0 || !l) return;
    if (((QI)(*(void ***)l)[0])(l, &pfile, &t) >= 0 && t) { if (((LD)(*(void ***)t)[5])(t, file, 2 /* STGM_READWRITE */) >= 0) relink51(l, t, file, TRUE, w); ((RL)(*(void ***)t)[2])(t); }
    ((RL)(*(void ***)l)[2])(l);
}
static void wlater51(const WCHAR *w, const WCHAR *file)                  /* NULL: those that waited.  Kept: the program, then the link */
{
    int i; WCHAR *p;
    if (w) {
        for (i = 0; i < g_nwlate51; i++) if (!lstrcmpiW(g_wlate51[i], w) && !lstrcmpiW(g_wlate51[i] + lstrlenW(g_wlate51[i]) + 1, file)) return;
        if (g_nwlate51 < 32 && (p = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (DWORD)(lstrlenW(w) + lstrlenW(file) + 2) * sizeof(WCHAR))) != NULL) { lstrcpyW(p, w); lstrcpyW(p + lstrlenW(p) + 1, file); g_wlate51[g_nwlate51++] = p; }
        return;
    }
    for (i = 0; i < g_nwlate51; i++) if (GetFileAttributesW(g_wlate51[i]) != 0xFFFFFFFFUL) { p = g_wlate51[i]; g_wlate51[i--] = g_wlate51[--g_nwlate51]; if (x64_51(p)) latelink51(p, p + lstrlenW(p) + 1); else prep51(p); HeapFree(GetProcessHeap(), 0, p); }
}
static HRESULT WINAPI wsave51(void *t, LPCOLESTR file, BOOL keep)
{
    static const GUID linkw = { 0x000214F9, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }; void *l = NULL; WCHAR w[MAX_PATH]; int n;
    HRESULT hr = g_wsave51(t, file, keep);
    if (hr < 0) return hr;
    if (((HRESULT (WINAPI *)(void *, const GUID *, void **))(*(void ***)t)[0])(t, &linkw, &l) >= 0 && l) {
        w[0] = 0;
        if (((HRESULT (WINAPI *)(void *, LPWSTR, int, void *, DWORD))(*(void ***)l)[3])(l, w, MAX_PATH, NULL, 0) == 0 && (n = lstrlenW(w)) > 4 && !lstrcmpiW(w + n - 4, L".exe")) {
            if (GetFileAttributesW(w) == 0xFFFFFFFFUL) wlater51(w, file ? file : L""); else if (x64_51(w)) { if (file) relink51(l, t, file, keep, w); } else prep51(w);
        }
        ((ULONG (WINAPI *)(void *))(*(void ***)l)[2])(l);
    }
    wlater51(NULL, NULL);
    return hr;
}
void rexsh_link_watch(const GUID *clsid, void *obj)     /* a shell link of the system's, just made (shimapi11.c, rexcore.c) */
{
    static const GUID pfile = { 0x0000010B, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }; static int mine = -1; void *p = NULL; void **vt; DWORD v = GetVersion(), o;
    if (!obj || !clsid || memcmp(clsid, &clsid51_link, sizeof(GUID)) || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) < 4) return;
    if (mine < 0) { char a[8]; mine = GetEnvironmentVariableA("REX_LDR", a, sizeof a) > 0 && GetEnvironmentVariableA("REX_HOST", a, sizeof a) == 0; }
    if (!mine || ((HRESULT (WINAPI *)(void *, const GUID *, void **))(*(void ***)obj)[0])(obj, &pfile, &p) < 0 || !p) return;
    vt = *(void ***)p;
    if (!g_wsavevt51 && vt[6] != (void *)wsave51 && VirtualProtect(&vt[6], sizeof(void *), PAGE_READWRITE, &o)) {
        g_wsave51 = (WSAVE51)vt[6]; g_wsavevt51 = vt; vt[6] = (void *)wsave51; VirtualProtect(&vt[6], sizeof(void *), o, &o);
        rexsh_trace("the targets of shell links saved here are prepared", NULL, 0, 0);
        {   static const GUID w = { 0x000214F9, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }, a = { 0x000214EE, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }; void *l = NULL; typedef HRESULT (WINAPI *QI)(void *, const GUID *, void **); typedef ULONG (WINAPI *RL)(void *);
            if (((QI)(*(void ***)obj)[0])(obj, &w, &l) >= 0 && l) { patch51(*(void ***)l, 10, (void *)gaw51, (void **)&g_gaw51); patch51(*(void ***)l, 3, (void *)gpw51, (void **)&g_gpw51); ((RL)(*(void ***)l)[2])(l); } l = NULL;
            if (((QI)(*(void ***)obj)[0])(obj, &a, &l) >= 0 && l) { patch51(*(void ***)l, 10, (void *)gaa51, (void **)&g_gaa51); patch51(*(void ***)l, 3, (void *)gpa51, (void **)&g_gpa51); ((RL)(*(void ***)l)[2])(l); }
        }
    }
    ((ULONG (WINAPI *)(void *))(*(void ***)p)[2])(p);
}
REXAPI void WINAPI rex_RexLinkWatch(const GUID *clsid, void *obj) { rexsh_link_watch(clsid, obj); }
/* A link file of those folders deleted (a setup program taking a component
 * away deletes its .lnk): its Program Manager item goes too.  Measured: ImDisk
 * Toolkit's setup removed MountImg.exe and "Mount Image File.lnk", the item
 * stayed in Program Manager and gave "Cannot find file". */
static void link_deleted_here(const WCHAR *file)
{
    static const int dirs[] = { 0x02, 0x17, 0x07, 0x18 };
    WCHAR d[MAX_PATH], group[MAX_PATH], name[MAX_PATH]; const WCHAR *sub = NULL;
    char g[MAX_PATH + 2], nm[MAX_PATH + 2], gr[MAX_PATH * 2], tmp[MAX_PATH * 2], c2[MAX_PATH * 2 + 32];
    int k, kind = -1; PMDDE dd; HWND fg;
    if (!file || is9x51() || GetProcAddress(GetModuleHandleA("SHELL32.DLL"), "SHGetDesktopFolder")) return;
    k = wlen51(file);
    if (k < 5 || file[k - 4] != '.' || (file[k - 3] | 32) != 'l' || (file[k - 2] | 32) != 'n' || (file[k - 1] | 32) != 'k') return;
    for (k = 0; k < 4 && !sub; k++)
        if (rex_SHGetFolderPathW(NULL, dirs[k], NULL, 0, d) == S_OK && (sub = below51(file, d)) != NULL) kind = k;
    if (!sub) return;
    wcpy51(group, sub, MAX_PATH);
    for (k = 0; group[k] && group[k] != '\\'; k++) ;
    if (group[k]) group[k] = 0; else wcpy51(group, L"Programs", MAX_PATH);
    if (kind >= 2) wcpy51(group, L"Startup", MAX_PATH);
    k = wlen51(file);
    while (k > 0 && file[k - 1] != '\\') k--;
    wcpy51(name, file + k, MAX_PATH);
    k = wlen51(name);
    if (k > 4) name[k - 4] = 0;
    w2a51(group, gr, sizeof gr); arg51(g, sizeof g, gr);
    w2a51(name, tmp, sizeof tmp);
    fg = front51();
    if (pmdde_open(&dd)) {
        wsprintfA(c2, "[ShowGroup(%s,1)]", g);
        if (pmdde_exec(&dd, c2)) {
            arg51(nm, sizeof nm, pmdde_stored(&dd, gr, tmp));
            wsprintfA(c2, "[DeleteItem(%s)]", nm);
            if (pmdde_exec(&dd, c2)) rexsh_trace("shell link: Program Manager item removed", c2, 0, 0);
        }
        pmdde_close(&dd);
        back51(fg);
    }
}
/* ... and the folder deleted: its group goes when nothing is left in it (the uninstaller of Inside Out Networks' drivers on NT 3.51 left
 * an empty "Inside Out Networks Utilities").  Items of the user's own keep it. */
static void group_deleted_here(const WCHAR *dir)
{
    static const int dirs[] = { 0x02, 0x17 };
    WCHAR d[MAX_PATH], group[MAX_PATH]; const WCHAR *sub = NULL; char g[MAX_PATH + 2], tmp[MAX_PATH * 2], c2[MAX_PATH + 32]; int k; PMDDE dd; HWND fg;
    if (!dir || is9x51() || GetProcAddress(GetModuleHandleA("SHELL32.DLL"), "SHGetDesktopFolder")) return;
    for (k = 0; k < 2 && !sub; k++) if (rex_SHGetFolderPathW(NULL, dirs[k], NULL, 0, d) == S_OK) sub = below51(dir, d);
    if (!sub || !sub[0]) return;
    wcpy51(group, sub, MAX_PATH);
    for (k = 0; group[k]; k++) if (group[k] == '\\') { if (group[k + 1]) return; group[k] = 0; break; }
    w2a51(group, tmp, sizeof tmp); arg51(g, sizeof g, tmp);
    fg = front51();
    if (pmdde_open(&dd)) {
        k = pmdde_items(&dd, tmp);
        if (!k) { wsprintfA(c2, "[DeleteGroup(%s)]", g); k = pmdde_exec(&dd, c2) ? 0 : -2; }
        rexsh_trace("shell link: folder of a Program Manager group deleted (items left; 0: the group too)", g, (DWORD)k, 0);
        pmdde_close(&dd);
        back51(fg);
    }
}
int rexsh_foreign_win(const char *f);                    /* shimapi95.c */
int rexsh_home(char *out);                               /* shimapi140.c: RetroExtender's folder, with the backslash */
static void progman51_here(L51 *o, const WCHAR *file)
{
    static const int dirs[] = { 0x02, 0x17, 0x07, 0x18 };    /* PROGRAMS, COMMON_PROGRAMS, STARTUP, COMMON_STARTUP */
    const WCHAR *sub = NULL; int k, kind = -1, r, ix;
    PMDDE dd; P51 *v; HWND fg;
    if (!is9x51() && GetProcAddress(GetModuleHandleA("SHELL32.DLL"), "SHGetDesktopFolder")) return;   /* a real shell */
    if (is9x51()) return;                              /* Windows 9x always has its shell */
    v = (P51 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *v);
    if (!v) return;
    for (k = 0; k < 4 && !sub; k++)
        if (rex_SHGetFolderPathW(NULL, dirs[k], NULL, 0, v->d) == S_OK && (sub = below51(file, v->d)) != NULL) kind = k;
    if (!sub) { HeapFree(GetProcessHeap(), 0, v); return; }
    /* the group: the first folder below Programs; the item: the file's name */
    wcpy51(v->group, sub, MAX_PATH);
    for (k = 0; v->group[k] && v->group[k] != '\\'; k++) ;
    if (v->group[k]) v->group[k] = 0; else wcpy51(v->group, L"Programs", MAX_PATH);
    if (kind >= 2) wcpy51(v->group, L"Startup", MAX_PATH);
    k = wlen51(file);
    while (k > 0 && file[k - 1] != '\\') k--;
    wcpy51(v->name, file + k, MAX_PATH);
    k = wlen51(v->name);
    if (k > 4 && v->name[k - 4] == '.') v->name[k - 4] = 0;
    w2a51(v->group, v->tmp, sizeof v->tmp); arg51(v->g, sizeof v->g, v->tmp);
    w2a51(v->name, v->tmp, sizeof v->tmp); arg51(v->nm, sizeof v->nm, v->tmp);
    prep51(o->path);
    /* the command line: the target as Program Manager can start it (the
     * short name where the system has one, else quoted when it has spaces) */
    w2a51(o->path, v->tmp, MAX_PATH);
    if (rex_GetShortPathNameA(v->tmp, v->tgt, MAX_PATH) && v->tgt[0]) strcpy(v->tmp, v->tgt);
    if (strchr(v->tmp, ' ')) wsprintfA(v->tgt, "\"%s\"", v->tmp); else strcpy(v->tgt, v->tmp);
    /* a product's program in the Windows folder is not prepared there: through REXLDR, which runs its own copy (UsbTray.exe of
     * Inside Out Networks in SYSTEM32: Windows NT 3.51 runs it as it is, but has no place for its only surface, the tray icon) */
    if ((rexsh_foreign_win(v->tmp) || rexsh_x64_file(v->tmp)) && GetEnvironmentVariableA("REX_LDR", v->ar, MAX_PATH) && rex_GetShortPathNameA(v->ar, v->cmdraw, MAX_PATH) && v->cmdraw[0]
        && !strchr(v->cmdraw, ' ') && lstrlenA(v->cmdraw) + lstrlenA(v->tgt) + 2 < MAX_PATH) { lstrcatA(v->cmdraw, " "); lstrcatA(v->cmdraw, v->tgt); lstrcpyA(v->tgt, v->cmdraw); }
    w2a51(o->args, v->ar, sizeof v->ar);
    if (v->ar[0]) wsprintfA(v->cmdraw, "%s %s", v->tgt, v->ar); else strcpy(v->cmdraw, v->tgt);
    arg51(v->cmd, sizeof v->cmd, v->cmdraw);
    /* the icon file: without blanks too; and when the program has been
     * prepared already, the original kept in _REX\ beside it - NT 3.1's
     * Program Manager finds no icons in the prepared file ("There are no
     * icons available for the file specified", generic icon - measured with
     * Firefox after an upgrade install; the original in _REX\ shows them) */
    w2a51(o->icon[0] ? o->icon : o->path, v->tmp, sizeof v->tmp);
    {
        int n = lstrlenA(v->tmp), k2 = n;
        while (k2 > 0 && v->tmp[k2 - 1] != '\\') k2--;
        if (k2 > 0 && n + 6 < MAX_PATH) {
            char org[MAX_PATH];
            memcpy(org, v->tmp, (size_t)k2); lstrcpyA(org + k2, "_REX\\"); lstrcatA(org, v->tmp + k2);
            if (GetFileAttributesA(org) != 0xFFFFFFFFUL) lstrcpyA(v->tmp, org);
        }
    }
    {   /* Program Manager takes the smallest picture and stretches it, and gives transparent corners a colour (seen: Firefox 115's
         * own items on NT 3.51): the icon as an .ICO of 32 x 32 in 16 colours (rexicon.h) */
        char home[MAX_PATH], ic[MAX_PATH + 24]; int n;
        if (rexsh_home(home) && (n = lstrlenA(home)) > 1 && n < MAX_PATH - 24) {
            if (home[n - 1] == '\\') home[n - 1] = 0;
            rex_icon_name(home, v->tmp, o->iconidx, ic);
            if (rex_icon_file2(v->tmp, o->iconidx, ic) && lstrlenA(ic) < (int)sizeof v->tmp) { lstrcpyA(v->tmp, ic); ix = 0; goto have_icon; }
        }
    }
    ix = o->iconidx < 0 ? 0 : o->iconidx;
    rexsh_safe_icon(v->tmp, (int)sizeof v->tmp, &ix);   /* NT 3.1: no 24/32-bit or PNG icon (shimapi92.c) */
have_icon:
    if (rex_GetShortPathNameA(v->tmp, v->tgt, MAX_PATH) && v->tgt[0]) strcpy(v->tmp, v->tgt);
    arg51(v->icon, sizeof v->icon, v->tmp);
    /* the working directory too: Program Manager refuses one with a blank in
     * it ("The working directory is invalid" - measured on NT 3.1 with the
     * item Mozilla's installer makes for "...\Mozilla Firefox") */
    w2a51(o->dir, v->tmp, sizeof v->tmp);
    if (v->tmp[0] && rex_GetShortPathNameA(v->tmp, v->tgt, MAX_PATH) && v->tgt[0]) strcpy(v->tmp, v->tgt);
    arg51(v->wd, sizeof v->wd, v->tmp);
    fg = front51();
    if (!pmdde_open(&dd)) {
        rexsh_trace("shell link: Program Manager not reached (DDE)", v->g, (DWORD)(ULONG_PTR)FindWindowA("Progman", NULL), 0);
        HeapFree(GetProcessHeap(), 0, v); return;
    }
    wsprintfA(v->c2, "[CreateGroup(%s)]", v->g); pmdde_exec(&dd, v->c2);
    wsprintfA(v->c2, "[ShowGroup(%s,1)]", v->g); pmdde_exec(&dd, v->c2);
    w2a51(v->group, v->tmp, sizeof v->tmp); w2a51(v->name, v->cmdraw, MAX_PATH); arg51(v->tgt, sizeof v->tgt, pmdde_stored(&dd, v->tmp, v->cmdraw));
    wsprintfA(v->c2, "[ReplaceItem(%s)]", v->tgt);
    if (!pmdde_exec(&dd, v->c2)) { wsprintfA(v->c2, "[DeleteItem(%s)]", v->tgt); for (r = 0; r < 8 && pmdde_exec(&dd, v->c2); r++) ; }
    wsprintfA(v->c2, "[AddItem(%s,%s,%s,%d,-1,-1,%s,0,%d)]", v->cmd, v->nm, v->icon, ix, v->wd,
              (o->show == SW_SHOWMINNOACTIVE || o->show == SW_SHOWMINIMIZED) ? 1 : 0);
    if (!pmdde_exec(&dd, v->c2)) rexsh_trace("shell link: Program Manager AddItem failed", v->c2, (DWORD)dd.answer, 0);
    pmdde_close(&dd);
    back51(fg);
    HeapFree(GetProcessHeap(), 0, v);
}
/* A set-up that a service runs (Google Chrome's, by its updater) is in a window station of its own from Windows NT 3.5 on: Program Manager
 * is not to be seen from there, and the icon was never made ("Program Manager not reached").  A thread goes over to the user's window
 * station for it and back, as Windows' own samples of services do; that needs the rights of the system's account, which services have.
 * With nobody logged on there is no Program Manager, and nothing is made. */
typedef struct { int what; L51 *o; const WCHAR *f; int went; } GO51;
static void do51(GO51 *g) { if (g->what == 0) progman51_here(g->o, g->f); else if (g->what == 1) link_deleted_here(g->f); else group_deleted_here(g->f); }
static DWORD WINAPI over51(LPVOID p)
{
    typedef HANDLE (WINAPI *OW)(LPCSTR, BOOL, DWORD); typedef HANDLE (WINAPI *OD)(LPCSTR, DWORD, BOOL, DWORD); typedef HANDLE (WINAPI *GP)(void); typedef BOOL (WINAPI *S1)(HANDLE);
    OW ow = (OW)rexl_proc("USER32.DLL", "OpenWindowStationA"); OD od = (OD)rexl_proc("USER32.DLL", "OpenDesktopA"); GP gp = (GP)rexl_proc("USER32.DLL", "GetProcessWindowStation"); S1 sp = (S1)rexl_proc("USER32.DLL", "SetProcessWindowStation"), st = (S1)rexl_proc("USER32.DLL", "SetThreadDesktop"), cs = (S1)rexl_proc("USER32.DLL", "CloseWindowStation");
    HANDLE was, sta, dt; GO51 *g = (GO51 *)p;
    if (!ow || !od || !gp || !sp || !st || !(was = gp()) || !(sta = ow("WinSta0", FALSE, 0x02000000UL /* MAXIMUM_ALLOWED */))) return 0;
    if (sp(sta)) {
        dt = od("Default", 0, FALSE, 0x02000000UL);
        if (dt && st(dt)) { g->went = 1; do51(g); }                       /* (the desktop's handle goes with this program: a thread's own cannot be closed) */
        else rexsh_trace("shell link: no way to the user's desktop", NULL, GetLastError(), 0);
        sp(was);
    }
    if (cs) cs(sta);
    return 0;
}
static void go51(GO51 *g)
{
    typedef HANDLE (WINAPI *GP)(void); typedef BOOL (WINAPI *GU)(HANDLE, int, void *, DWORD, DWORD *); GP gp = (GP)rexl_proc("USER32.DLL", "GetProcessWindowStation"); GU gu = (GU)rexl_proc("USER32.DLL", "GetUserObjectInformationA");
    char n[80]; DWORD got = 0, id; HANDLE t;
    n[0] = 0; g->went = 0;
    if (gp && gu && gu(gp(), 2 /* UOI_NAME */, n, sizeof n, &got) && n[0] && lstrcmpiA(n, "WinSta0")) {
        t = CreateThread(NULL, 0, over51, g, 0, &id);
        if (t) { WaitForSingleObject(t, INFINITE); CloseHandle(t); }
        rexsh_trace(g->went ? "shell link: Program Manager by way of the user's window station" : "shell link: the user's window station is not to be reached from", n, 0, 0);
        if (g->went) return;
    }
    do51(g);
}
static void progman51(L51 *o, const WCHAR *file) { GO51 g; g.what = 0; g.o = o; g.f = file; go51(&g); }
void rexsh_link_deleted_w(const WCHAR *file) { GO51 g; int k = file ? wlen51(file) : 0; if (k < 5 || file[k - 4] != '.' || (file[k - 3] | 32) != 'l' || (file[k - 2] | 32) != 'n' || (file[k - 1] | 32) != 'k') return; g.what = 1; g.o = NULL; g.f = file; go51(&g); }
void rexsh_group_deleted_w(const WCHAR *dir) { GO51 g; WCHAR d[MAX_PATH]; if (!dir || is9x51() || ((rex_SHGetFolderPathW(NULL, 0x02, NULL, 0, d) != S_OK || !below51(dir, d)) && (rex_SHGetFolderPathW(NULL, 0x17, NULL, 0, d) != S_OK || !below51(dir, d)))) return; g.what = 2; g.o = NULL; g.f = dir; go51(&g); }

/* ---- IPersistFile ---------------------------------------------------------- */
static HRESULT WINAPI f_class(void *t, GUID *c) { (void)t; if (!c) return E_POINTER; *c = clsid51_link; return S_OK; }
static HRESULT WINAPI f_dirty(void *t) { return FROMF(t)->dirty ? S_OK : S_FALSE; }
static HRESULT WINAPI f_load(void *t, LPCWSTR file, DWORD mode)
{
    L51 *o = FROMF(t); HRESULT hr; (void)mode;
    if (!file) return E_INVALIDARG;
    if (is9x51()) { hr = sys51(o, file, 1); if (hr == S_OK) { wcpy51(o->file, file, MAX_PATH); return hr; } }
    hr = load51(o, file);
    if (hr != S_OK && !is9x51() && nolfn51(file)) {
        WCHAR sh[MAX_PATH];
        if (short51(file, sh, MAX_PATH)) hr = load51(o, sh);
    }
    if (hr == S_OK) wcpy51(o->file, file, MAX_PATH);
    return hr;
}
/* A setup may make its links before it copies the programs: Program Manager takes the picture when the item is made and kept a general one
 * (Inside Out Networks' drivers 4.04 / 4.06 on NT 3.51; Explorer reads the icon when it shows it).  A thread waits for the file and makes
 * the item once more. */
typedef struct { L51 o; WCHAR file[MAX_PATH]; const WCHAR *want; } LATE51;
static volatile LONG g_late51;
static DWORD WINAPI late51(LPVOID v)
{
    LATE51 *l = (LATE51 *)v; int i, stable = 0;
    for (i = 0; i < 600 && stable < 3; i++) { Sleep(1000); stable = rex_GetFileAttributesW(l->want) != 0xFFFFFFFFUL ? stable + 1 : 0; }
    if (stable >= 3 && rex_GetFileAttributesW(l->file) != 0xFFFFFFFFUL) progman51(&l->o, l->file);       /* (the link may be gone again) */
    HeapFree(GetProcessHeap(), 0, l); InterlockedDecrement((LONG *)&g_late51);
    return 0;
}
static void later51(const L51 *o, const WCHAR *file)
{
    LATE51 *l; HANDLE t; DWORD id; const WCHAR *w = o->icon[0] ? o->icon : o->path; DWORD e = GetLastError();
    if (is9x51() || !w[0] || w[1] != ':' || rex_GetFileAttributesW(w) != 0xFFFFFFFFUL || GetProcAddress(GetModuleHandleA("SHELL32.DLL"), "SHGetDesktopFolder") || g_late51 >= 16) { SetLastError(e); return; }
    l = (LATE51 *)HeapAlloc(GetProcessHeap(), 0, sizeof *l); if (!l) return;
    l->o = *o; l->want = l->o.icon[0] ? l->o.icon : l->o.path; wcpy51(l->file, file, MAX_PATH);
    InterlockedIncrement((LONG *)&g_late51);
    t = CreateThread(NULL, 65536, late51, l, 0, &id);
    if (t) CloseHandle(t); else { InterlockedDecrement((LONG *)&g_late51); HeapFree(GetProcessHeap(), 0, l); }
    rexsh_trace("shell link: its file is not there yet, the item is made again when it is", "", 0, 0);
    SetLastError(e);
}
static HRESULT WINAPI f_save(void *t, LPCWSTR file, BOOL remember)
{
    L51 *o = FROMF(t); HRESULT hr;
    if (!file) file = o->file;
    if (!file || !file[0]) return E_INVALIDARG;
    if (is9x51()) {
        hr = sys51(o, file, 0);
        if (hr == S_OK) {
            if (remember) { wcpy51(o->file, file, MAX_PATH); o->dirty = 0; }
            rexsh_trace("shell link saved by the shell", "", 0, 0);
            prep51(o->path);                           /* Explorer starts it, not REXLDR */
            return hr;
        }
        rexsh_trace("shell link: not by the shell's object", "", (DWORD)hr, 0);
    }
    hr = save51(o, file);
    if (hr != S_OK && !is9x51() && nolfn51(file)) {
        WCHAR sh[MAX_PATH];
        if (short51(file, sh, MAX_PATH)) { mkdirs51(sh); hr = save51(o, sh); }
    }
    if (hr != S_OK) { rexsh_trace("shell link: save failed", "", (DWORD)hr, 0); return hr; }
    if (remember) { wcpy51(o->file, file, MAX_PATH); o->dirty = 0; }
    progman51(o, file); later51(o, file);
    return S_OK;
}
static HRESULT WINAPI f_done(void *t, LPCWSTR file) { (void)t; (void)file; return S_OK; }
static HRESULT WINAPI f_cur(void *t, LPWSTR *out)
{
    L51 *o = FROMF(t); int n;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!o->file[0]) return S_FALSE;
    n = wlen51(o->file) + 1;
    *out = (LPWSTR)rex_CoTaskMemAlloc((SIZE_T)n * sizeof(WCHAR));
    if (!*out) return E_OUTOFMEMORY;
    memcpy(*out, o->file, (SIZE_T)n * sizeof(WCHAR));
    return S_OK;
}
static void *vtf51[] = { (void *)f_qi, (void *)f_add, (void *)f_rel, (void *)f_class, (void *)f_dirty,
                         (void *)f_load, (void *)f_save, (void *)f_done, (void *)f_cur };

/* CoCreateInstance(CLSID_ShellLink) where the system has none (shimapi16.c) */
HRESULT rexsh_link_create(const GUID *clsid, const GUID *iid, void **out)
{
    L51 *o; HRESULT hr;
    if (!guideq51(clsid, &clsid51_link)) return (HRESULT)0x80040154L;   /* REGDB_E_CLASSNOTREG */
    o = (L51 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *o);
    if (!o) return E_OUTOFMEMORY;
    o->vtw = vtw51; o->vta = vta51; o->vtf = vtf51; o->vts = vts51; o->refs = 1; o->show = SW_SHOWNORMAL;
    hr = qi51(o, iid, out);
    rel51(o);
    return hr;
}
