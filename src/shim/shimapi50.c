/*
 * shimapi50.c - RetroExtender shim: the shell's item identifiers, file
 *               information and folder browser for Windows NT 3.x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows NT 3.1, 3.5 and 3.51 have Program Manager and File Manager, not
 * the Windows 95 shell: their SHELL32 knows no item identifier lists
 * (PIDLs), no SHGetFileInfo, no SHBrowseForFolder.  Programs and their
 * installers (NSIS: the "Destination Folder" page, $PROGRAMFILES, $SMPROGRAMS;
 * Inno Setup; most setup programs and every "Browse..." button of the last
 * twenty-five years) use them.  Before this batch REXSHIM answered with
 * empty stubs.  Here they work, on the file system:
 *
 *   PIDLs - REX writes item identifier lists in the shell's own layout
 *   (SHITEMID: a USHORT size, then the data; an empty item ends the list),
 *   one item per path element: the root ("C:\" or "\\server\share") and
 *   then each folder or file name.  The data is 'R','X', a kind byte, a
 *   reserved byte and the name in UTF-16.  The empty list is the desktop
 *   (its folder: CSIDL_DESKTOPDIRECTORY), as in the shell.  They are
 *   allocated with the task allocator (CoTaskMemAlloc, SHGetMalloc), so
 *   ILFree, CoTaskMemFree and IMalloc::Free all release them;
 *   IL* functions walk any list in the shell's layout.
 *
 *   ILClone ILCloneFirst ILCombine ILGetNext ILGetSize ILFindLastID
 *   ILRemoveLastID ILIsEqual ILIsParent ILFindChild ILAppendID
 *   ILCreateFromPathA/W SHILCreateFromPath SHSimpleIDListFromPath
 *   SHParseDisplayName (shimapi4.c, when the system has no desktop folder)
 *   SHGetPathFromIDListA/W/Ex SHGetSpecialFolderLocation SHGetFolderLocation
 *   SHCloneSpecialIDList SHAlloc SHFree
 *   SHGetFolderPathA SHGetFolderPathAndSubDirA/W (over SHGetFolderPathW)
 *
 *   SHGetFileInfoW: attributes (SFGAO_*), display and type names (from the
 *   file associations in the registry, else "XYZ File"), icons (the
 *   program's own, the DefaultIcon of the file type, the icon of the
 *   program FindExecutable names, or REX's folder / document / drive
 *   icons), the executable type (SHGFI_EXETYPE), and SHGFI_SYSICONINDEX
 *   with a process-wide image list of those icons (COMCTL32 image lists).
 *
 *   SHBrowseForFolderW/A: a folder dialog - drive list, the folders of the
 *   current folder, the selected path (editable with BIF_EDITBOX), status
 *   text (BIF_STATUSTEXT), "Make New Folder" (BIF_NEWDIALOGSTYLE), the
 *   root of BROWSEINFO.pidlRoot, and the callback protocol (BFFM_INITIALIZED,
 *   BFFM_SELCHANGED, BFFM_VALIDATEFAILED; BFFM_SETSELECTION A/W,
 *   BFFM_SETSTATUSTEXT A/W, BFFM_ENABLEOK, BFFM_SETOKTEXT).
 *
 *   ShellExecuteExA (over ShellExecuteExW, shimapi11.c).
 *
 * Every function asks the system's SHELL32 first: Windows 95, NT 4.0 and
 * later use their own shell.
 */
#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#include "rexclass.h"

#define REXAPI
int rexsh_user_choice(const char *what, char *pid, DWORD cap);                /* shimapi192.c */
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);   /* shimapi25.c */
LPVOID WINAPI rex_CoTaskMemAlloc(SIZE_T n);                                  /* shimapi11.c */
void WINAPI rex_CoTaskMemFree(LPVOID p);
REXAPI HRESULT WINAPI rex_SHGetFolderPathW(HWND h, int csidl, HANDLE tok, DWORD fl, LPWSTR out);   /* shimapi10.c */

static FARPROC host50(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll), self = GetModuleHandleA("REXSHIM.DLL");
    FARPROC f; MEMORY_BASIC_INFORMATION mi; DWORD e = GetLastError();
    if (!m) m = rexsh_host_lib(dll);
    f = m ? GetProcAddress(m, fn) : NULL;
    SetLastError(e);
    if (f && self && VirtualQuery((LPCVOID)f, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) return NULL;
    return f;
}
#define SH50(fn) host50("SHELL32.DLL", fn)
static int is9x50(void) { return (GetVersion() & 0x80000000UL) != 0; }

static int wlen50(const WCHAR *s) { int n = 0; if (s) while (s[n]) n++; return n; }
static void wcpy50(WCHAR *d, const WCHAR *s, int cap)
{
    int k = 0;
    if (cap <= 0) return;
    if (s) for (; s[k] && k < cap - 1; k++) d[k] = s[k];
    d[k] = 0;
}
static WCHAR up50(WCHAR c) { return (c >= 'a' && c <= 'z') ? (WCHAR)(c - 32) : c; }
static int wieq50(const WCHAR *a, const WCHAR *b)
{
    while (*a && *b && up50(*a) == up50(*b)) { a++; b++; }
    return *a == 0 && *b == 0;
}
/* 0 when the first n characters match, case aside */
static int nieq50(const WCHAR *a, const WCHAR *b, int n)
{
    int k;
    for (k = 0; k < n; k++) if (!a[k] || up50(a[k]) != up50(b[k])) return 1;
    return 0;
}
static void a2w50(const char *a, WCHAR *w, int cap)
{
    if (!MultiByteToWideChar(CP_ACP, 0, a ? a : "", -1, w, cap)) w[0] = 0;
}
static void w2a50(const WCHAR *w, char *a, int cap)
{
    if (!WideCharToMultiByte(CP_ACP, 0, w ? w : L"", -1, a, cap, NULL, NULL)) a[0] = 0;
}

/* ---- file-system helpers that work on NT 3.x and Windows 9x alike -------- */
static DWORD attr50(const WCHAR *p)
{
    if (is9x50()) { char a[MAX_PATH]; w2a50(p, a, MAX_PATH); return GetFileAttributesA(a); }
    return GetFileAttributesW(p);
}

/* ======================================================================== */
/*  item identifier lists                                                   */
/* ======================================================================== */
#define K50_ROOT   0
#define K50_ITEM   1
#define K50_DRIVES 2                                   /* "My Computer": no path */
#define K50_NET    3                                   /* "Network", and what is in it: a provider, a domain, a server */
#define K50_NETC   4                                   /* (the byte behind the kind: its RESOURCEDISPLAYTYPE_*) */

static USHORT cb50(const BYTE *p) { return (USHORT)(p[0] | (p[1] << 8)); }

REXAPI UINT WINAPI rex_ILGetSize(const BYTE *p)
{
    typedef UINT (WINAPI *P)(const BYTE *);
    P h = (P)SH50("ILGetSize");
    UINT n = 0;
    if (h) return h(p);
    if (!p) return 0;
    while (cb50(p + n)) n += cb50(p + n);
    return n + 2;
}
REXAPI BYTE *WINAPI rex_ILGetNext(const BYTE *p)
{
    typedef BYTE *(WINAPI *P)(const BYTE *);
    P h = (P)SH50("ILGetNext");
    if (h) return h(p);
    if (!p || !cb50(p)) return NULL;
    /* (after the last item: its closing zero, not NULL - Office 2007 counts the
     * items until it meets that zero, and went on for ever before its Save As
     * dialog; NULL only for a list that has come to its end already) */
    return (BYTE *)p + cb50(p);
}
REXAPI BYTE *WINAPI rex_ILFindLastID(const BYTE *p)
{
    typedef BYTE *(WINAPI *P)(const BYTE *);
    P h = (P)SH50("ILFindLastID");
    const BYTE *last;
    if (h) return h(p);
    if (!p) return NULL;
    last = p;
    while (cb50(p)) { last = p; p += cb50(p); }
    return (BYTE *)last;
}
REXAPI BOOL WINAPI rex_ILRemoveLastID(BYTE *p)
{
    typedef BOOL (WINAPI *P)(BYTE *);
    P h = (P)SH50("ILRemoveLastID");
    BYTE *l;
    if (h) return h(p);
    if (!p || !cb50(p)) return FALSE;
    l = rex_ILFindLastID(p);
    l[0] = l[1] = 0;
    return TRUE;
}
static BYTE *alloc50(UINT n)
{
    BYTE *p = (BYTE *)rex_CoTaskMemAlloc(n);
    if (p) memset(p, 0, n);
    return p;
}
REXAPI BYTE *WINAPI rex_ILClone(const BYTE *p)
{
    typedef BYTE *(WINAPI *P)(const BYTE *);
    P h = (P)SH50("ILClone");
    UINT n; BYTE *r;
    if (h) return h(p);
    if (!p) return NULL;
    n = rex_ILGetSize(p);
    r = alloc50(n);
    if (r) memcpy(r, p, n);
    return r;
}
REXAPI BYTE *WINAPI rex_ILCloneFirst(const BYTE *p)
{
    typedef BYTE *(WINAPI *P)(const BYTE *);
    P h = (P)SH50("ILCloneFirst");
    UINT n; BYTE *r;
    if (h) return h(p);
    if (!p) return NULL;
    n = cb50(p);
    r = alloc50(n + 2);
    if (r) memcpy(r, p, n);
    return r;
}
REXAPI BYTE *WINAPI rex_ILCombine(const BYTE *a, const BYTE *b)
{
    typedef BYTE *(WINAPI *P)(const BYTE *, const BYTE *);
    P h = (P)SH50("ILCombine");
    UINT na, nb; BYTE *r;
    if (h) return h(a, b);
    if (!a) return b ? rex_ILClone(b) : NULL;
    if (!b) return rex_ILClone(a);
    na = rex_ILGetSize(a) - 2; nb = rex_ILGetSize(b);
    r = alloc50(na + nb);
    if (!r) return NULL;
    memcpy(r, a, na); memcpy(r + na, b, nb);
    return r;
}
REXAPI BYTE *WINAPI rex_ILAppendID(BYTE *p, const BYTE *item, BOOL end)
{
    typedef BYTE *(WINAPI *P)(BYTE *, const BYTE *, BOOL);
    P h = (P)SH50("ILAppendID");
    UINT n, ni; BYTE *r;
    if (h) return h(p, item, end);
    if (!item) return p;
    n = p ? rex_ILGetSize(p) - 2 : 0; ni = cb50(item);
    r = alloc50(n + ni + 2);
    if (!r) return NULL;
    if (end) { if (n) memcpy(r, p, n); memcpy(r + n, item, ni); }
    else { memcpy(r, item, ni); if (n) memcpy(r + ni, p, n); }
    if (p) rex_CoTaskMemFree(p);
    return r;
}
static int itemeq50(const BYTE *a, const BYTE *b)
{
    USHORT n = cb50(a);
    if (n != cb50(b)) return 0;
    if (n >= 6 && a[2] == 'R' && a[3] == 'X' && b[2] == 'R' && b[3] == 'X')    /* names: no case */
        return a[4] == b[4] && wieq50((const WCHAR *)(a + 6), (const WCHAR *)(b + 6));
    return !memcmp(a, b, n);
}
REXAPI BOOL WINAPI rex_ILIsEqual(const BYTE *a, const BYTE *b)
{
    typedef BOOL (WINAPI *P)(const BYTE *, const BYTE *);
    P h = (P)SH50("ILIsEqual");
    if (h) return h(a, b);
    if (!a || !b) return FALSE;
    while (cb50(a) && cb50(b)) {
        if (!itemeq50(a, b)) return FALSE;
        a += cb50(a); b += cb50(b);
    }
    return !cb50(a) && !cb50(b);
}
REXAPI BOOL WINAPI rex_ILIsParent(const BYTE *par, const BYTE *ch, BOOL immediate)
{
    typedef BOOL (WINAPI *P)(const BYTE *, const BYTE *, BOOL);
    P h = (P)SH50("ILIsParent");
    if (h) return h(par, ch, immediate);
    if (!par || !ch) return FALSE;
    while (cb50(par)) {
        if (!cb50(ch) || !itemeq50(par, ch)) return FALSE;
        par += cb50(par); ch += cb50(ch);
    }
    if (!cb50(ch)) return FALSE;                       /* the same list, not a child */
    return !immediate || !cb50(ch + cb50(ch));
}
REXAPI BYTE *WINAPI rex_ILFindChild(const BYTE *par, const BYTE *ch)
{
    typedef BYTE *(WINAPI *P)(const BYTE *, const BYTE *);
    P h = (P)SH50("ILFindChild");
    if (h) return h(par, ch);
    if (!par || !ch) return NULL;
    while (cb50(par)) {
        if (!cb50(ch) || !itemeq50(par, ch)) return NULL;
        par += cb50(par); ch += cb50(ch);
    }
    return (BYTE *)ch;
}

/* one REX item: size, 'R','X', kind, 0, UTF-16 name, NUL */
static UINT put50(BYTE *at, int kind, const WCHAR *name, int len)
{
    UINT n = (UINT)(6 + (len + 1) * 2);
    if (at) {
        at[0] = (BYTE)n; at[1] = (BYTE)(n >> 8);
        at[2] = 'R'; at[3] = 'X'; at[4] = (BYTE)kind; at[5] = 0;
        memcpy(at + 6, name, len * 2);
        at[6 + len * 2] = at[7 + len * 2] = 0;
    }
    return n;
}
static const WCHAR mycomp50[] = { 'M','y',' ','C','o','m','p','u','t','e','r',0 }, network50[] = { 'N','e','t','w','o','r','k',0 };
/* a list of one item (shimapi262.c) */
BYTE *rexsh_pidl_one(int kind, int sub, const WCHAR *name)
{
    int l = wlen50(name); BYTE *p;
    if (l > 30000) return NULL;
    p = alloc50(put50(NULL, kind, name, l) + 2);
    if (p) { put50(p, kind, name, l); p[5] = (BYTE)sub; }
    return p;
}
/* the root of a full path: "C:\" -> 3, "\\server\share\" -> its length */
static int root50(const WCHAR *p)
{
    int k;
    if (p[0] && p[1] == ':' && (p[2] == '\\' || p[2] == '/')) return 3;
    if (p[0] && p[1] == ':' && !p[2]) return 2;
    if ((p[0] == '\\' || p[0] == '/') && (p[1] == '\\' || p[1] == '/') && p[2]) {
        int slash = 0;
        for (k = 2; p[k]; k++)
            if (p[k] == '\\' || p[k] == '/') { if (++slash == 2) return k + 1; }
        return slash == 1 ? k : 0;
    }
    return 0;
}
/* The shell of Windows 95 and later has items of its own kind, a list made
 * here would mean nothing to it: the path in its form.  NULL: no such shell
 * (NT 3.x), or nothing there under this name. */
static BYTE *native50(const WCHAR *full)
{
    typedef HRESULT (WINAPI *PG)(void **);
    typedef HRESULT (WINAPI *PP)(void *, HWND, void *, LPWSTR, ULONG *, BYTE **, ULONG *);
    PG g = (PG)SH50("SHGetDesktopFolder"), ma = (PG)SH50("SHGetMalloc"); void *d = NULL, *m = NULL; BYTE *p = NULL, *r = NULL; ULONG n = 0, at = 0; WCHAR b[MAX_PATH]; HRESULT hr; UINT k;
    if (!g || g(&d) != S_OK || !d) return NULL;
    wcpy50(b, full, MAX_PATH);
    hr = ((PP)(*(void ***)d)[3])(d, NULL, NULL, b, &n, &p, &at);                /* IShellFolder::ParseDisplayName */
    ((ULONG (WINAPI *)(void *))(*(void ***)d)[2])(d);
    if (hr != S_OK || !p) return NULL;
    k = rex_ILGetSize(p);
    r = (BYTE *)rex_CoTaskMemAlloc(k);
    if (r) memcpy(r, p, k);
    if (ma && ma(&m) == S_OK && m) { ((void (WINAPI *)(void *, void *))(*(void ***)m)[5])(m, p); ((ULONG (WINAPI *)(void *))(*(void ***)m)[2])(m); }
    return r;
}
static BYTE *frompath50(const WCHAR *in)
{
    WCHAR full[MAX_PATH], *fp; int r, k, start; UINT need = 2, at = 0; BYTE *out;
    if (!in || !in[0]) return NULL;
    if (is9x50()) {
        char a[MAX_PATH], b[MAX_PATH], *f;
        w2a50(in, a, MAX_PATH);
        if (!GetFullPathNameA(a, MAX_PATH, b, &f)) return NULL;
        a2w50(b, full, MAX_PATH);
    } else if (!GetFullPathNameW(in, MAX_PATH, full, &fp)) return NULL;
    out = native50(full);
    if (out) return out;
    r = root50(full);
    if (!r) return NULL;
    /* sizes first; a drive is in My Computer, as in the shell */
    if (full[1] == ':') need += put50(NULL, K50_DRIVES, mycomp50, 11);
    need += put50(NULL, K50_ROOT, full, r);
    for (k = start = r; ; k++)
        if (!full[k] || full[k] == '\\' || full[k] == '/') {
            if (k > start) need += put50(NULL, K50_ITEM, full + start, k - start);
            if (!full[k]) break;
            start = k + 1;
        }
    out = alloc50(need);
    if (!out) return NULL;
    if (full[r - 1] == '/') full[r - 1] = '\\';
    if (full[1] == ':') at += put50(out, K50_DRIVES, mycomp50, 11);
    at += put50(out + at, K50_ROOT, full, r);
    for (k = start = r; ; k++)
        if (!full[k] || full[k] == '\\' || full[k] == '/') {
            if (k > start) at += put50(out + at, K50_ITEM, full + start, k - start);
            if (!full[k]) break;
            start = k + 1;
        }
    return out;
}
/* the path of a list (0: not a file-system object) */
static int topath50(const BYTE *p, WCHAR *out, int cap)
{
    int n = 0, first = 1;
    out[0] = 0;
    if (!p) return 0;
    if (!cb50(p))                                      /* the desktop */
        return rex_SHGetFolderPathW(NULL, 0x10, NULL, 0, out) == S_OK;
    if (cb50(p) < 8 || p[2] != 'R' || p[3] != 'X') {   /* the shell's own (Windows 95, NT 4.0) */
        if (is9x50()) {
            typedef BOOL (WINAPI *PA)(const BYTE *, char *); PA f = (PA)SH50("SHGetPathFromIDListA"); char a[MAX_PATH]; a[0] = 0;
            if (!f || !f(p, a) || !a[0]) return 0;
            a2w50(a, out, cap);
        } else {
            typedef BOOL (WINAPI *PW)(const BYTE *, WCHAR *); PW f = (PW)SH50("SHGetPathFromIDListW"); WCHAR w[MAX_PATH]; w[0] = 0;
            if (!f || !f(p, w) || !w[0]) return 0;
            wcpy50(out, w, cap);
        }
        return out[0] != 0;
    }
    while (cb50(p) >= 8 && p[2] == 'R' && p[3] == 'X' && (p[4] == K50_DRIVES || p[4] == K50_NET || p[4] == K50_NETC) && cb50(p + cb50(p))) p += cb50(p);     /* what the drive or the share is in */
    if (cb50(p) >= 8 && p[2] == 'R' && p[3] == 'X' && p[4] == K50_ITEM) {      /* a file on the desktop */
        if (rex_SHGetFolderPathW(NULL, 0x10, NULL, 0, out) != S_OK) return 0;
        n = wlen50(out); first = 0;
    }
    for (; cb50(p); p += cb50(p)) {
        const WCHAR *nm; int l;
        if (cb50(p) < 8 || p[2] != 'R' || p[3] != 'X' || p[4] >= K50_DRIVES) return 0;
        nm = (const WCHAR *)(p + 6); l = wlen50(nm);
        if (!first && n && out[n - 1] != '\\') { if (n + 1 >= cap) return 0; out[n++] = '\\'; }
        if (n + l >= cap) return 0;
        memcpy(out + n, nm, l * 2); n += l;
        if (first && p[4] == K50_ROOT && n == 2 && out[1] == ':') out[n++] = '\\';
        first = 0;
    }
    out[n] = 0;
    return 1;
}
void *rexsh_pidl_from_path(const WCHAR *p) { return frompath50(p); }   /* shimapi4.c, shimapi14.c */

REXAPI BYTE *WINAPI rex_ILCreateFromPathA(LPCSTR p)
{
    typedef BYTE *(WINAPI *P)(LPCSTR);
    P h = (P)SH50("ILCreateFromPathA");
    WCHAR w[MAX_PATH];
    if (h) return h(p);
    if (!p) return NULL;
    a2w50(p, w, MAX_PATH);
    return frompath50(w);
}
REXAPI HRESULT WINAPI rex_SHILCreateFromPath(LPCWSTR p, BYTE **out, DWORD *attr)
{
    typedef HRESULT (WINAPI *P)(LPCWSTR, BYTE **, DWORD *);
    P h = (P)SH50("SHILCreateFromPath");
    if (h) return h(p, out, attr);
    if (!out) return E_INVALIDARG;
    *out = frompath50(p);
    if (!*out) return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
    if (attr) {
        DWORD a = attr50(p);
        *attr = (a != 0xFFFFFFFFUL && (a & FILE_ATTRIBUTE_DIRECTORY)) ? (*attr & 0x20000000UL) : 0;
    }
    return S_OK;
}
REXAPI BYTE *WINAPI rex_SHSimpleIDListFromPath(LPCWSTR p)
{
    typedef BYTE *(WINAPI *P)(LPCWSTR);
    P h = (P)SH50("SHSimpleIDListFromPath");
    if (h) return h(p);
    return frompath50(p);
}
REXAPI BOOL WINAPI rex_SHGetPathFromIDListW(const BYTE *p, LPWSTR out)
{
    typedef BOOL (WINAPI *P)(const BYTE *, LPWSTR);
    P h = (P)SH50("SHGetPathFromIDListW");
    if (h) return h(p, out);
    if (!out) return FALSE;
    if (!topath50(p, out, MAX_PATH)) { out[0] = 0; return FALSE; }
    return TRUE;
}
REXAPI BOOL WINAPI rex_SHGetPathFromIDListA(const BYTE *p, LPSTR out)
{
    typedef BOOL (WINAPI *P)(const BYTE *, LPSTR);
    P h = (P)SH50("SHGetPathFromIDListA");
    WCHAR w[MAX_PATH];
    if (h) return h(p, out);
    if (!out) return FALSE;
    if (!topath50(p, w, MAX_PATH)) { out[0] = 0; return FALSE; }
    w2a50(w, out, MAX_PATH);
    return TRUE;
}
REXAPI BOOL WINAPI rex_SHGetPathFromIDListEx(const BYTE *p, LPWSTR out, DWORD cch, int opts)
{
    typedef BOOL (WINAPI *P)(const BYTE *, LPWSTR, DWORD, int);
    P h = (P)SH50("SHGetPathFromIDListEx");
    (void)opts;
    if (h) return h(p, out, cch, opts);
    if (!out || !cch) return FALSE;
    if (!topath50(p, out, (int)cch)) { out[0] = 0; return FALSE; }
    return TRUE;
}
REXAPI HRESULT WINAPI rex_SHGetFolderLocation(HWND w, int csidl, HANDLE t, DWORD r, BYTE **out)
{
    typedef HRESULT (WINAPI *P)(HWND, int, HANDLE, DWORD, BYTE **);
    P h = (P)SH50("SHGetFolderLocation");
    WCHAR path[MAX_PATH]; HRESULT hr;
    if (h) return h(w, csidl, t, r, out);
    if (!out) return E_INVALIDARG;
    *out = NULL;
    switch (csidl & 0xFF) {
    case 0x00:                                         /* CSIDL_DESKTOP: the empty list */
        *out = alloc50(2);
        return *out ? S_OK : E_OUTOFMEMORY;
    case 0x11: *out = rexsh_pidl_one(K50_DRIVES, 0, mycomp50); return *out ? S_OK : E_OUTOFMEMORY;      /* CSIDL_DRIVES: My Computer */
    case 0x12: *out = rexsh_pidl_one(K50_NET, 0, network50); return *out ? S_OK : E_OUTOFMEMORY;        /* CSIDL_NETWORK */
    }
    hr = rex_SHGetFolderPathW(w, csidl, t, 0, path);
    if (hr != S_OK) return hr == S_FALSE ? E_FAIL : hr;
    *out = frompath50(path);
    return *out ? S_OK : E_FAIL;
}
REXAPI HRESULT WINAPI rex_SHGetSpecialFolderLocation(HWND w, int csidl, BYTE **out)
{
    typedef HRESULT (WINAPI *P)(HWND, int, BYTE **);
    P h = (P)SH50("SHGetSpecialFolderLocation"); HRESULT hr;
    if (h) {
        hr = h(w, csidl, out);
        /* a number this shell does not know yet (Windows 95: CSIDL_APPDATA; 98 and NT 4.0: CSIDL_LOCAL_APPDATA):
         * the folder REXSHIM gives for it.  Firefox 13 on Windows 95: "Your Firefox profile cannot be loaded" */
        if (!out || (hr >= 0 && *out) || (GetVersion() & 0xFF) >= 5) return hr;
        return rex_SHGetFolderLocation(w, csidl, NULL, 0, out) == S_OK ? S_OK : hr;
    }
    return rex_SHGetFolderLocation(w, csidl, NULL, 0, out);
}
REXAPI BYTE *WINAPI rex_SHCloneSpecialIDList(HWND w, int csidl, BOOL create)
{
    typedef BYTE *(WINAPI *P)(HWND, int, BOOL);
    P h = (P)SH50("SHCloneSpecialIDList");
    BYTE *r = NULL;
    if (h) return h(w, csidl, create);
    return rex_SHGetFolderLocation(w, csidl | (create ? 0x8000 : 0), NULL, 0, &r) == S_OK ? r : NULL;
}
REXAPI LPVOID WINAPI rex_SHAlloc(SIZE_T n)
{
    typedef LPVOID (WINAPI *P)(SIZE_T);
    P h = (P)SH50("SHAlloc");
    if (h) return h(n);
    return rex_CoTaskMemAlloc(n);
}
REXAPI void WINAPI rex_SHFree(LPVOID p)
{
    typedef void (WINAPI *P)(LPVOID);
    P h = (P)SH50("SHFree");
    if (h) { h(p); return; }
    if (p) rex_CoTaskMemFree(p);
}

REXAPI HRESULT WINAPI rex_SHGetFolderPathA(HWND w, int csidl, HANDLE t, DWORD fl, LPSTR out)
{
    typedef HRESULT (WINAPI *P)(HWND, int, HANDLE, DWORD, LPSTR);
    P h = (P)SH50("SHGetFolderPathA");
    WCHAR p[MAX_PATH]; HRESULT hr;
    if (!h) h = (P)host50("SHFOLDER.DLL", "SHGetFolderPathA");
    if (h) return h(w, csidl, t, fl, out);
    if (!out) return E_INVALIDARG;
    hr = rex_SHGetFolderPathW(w, csidl, t, fl, p);
    if (hr == S_OK) w2a50(p, out, MAX_PATH); else out[0] = 0;
    return hr;
}
static HRESULT subdir50(WCHAR *p, const WCHAR *sub, int create)
{
    int n = wlen50(p), k, l = wlen50(sub);
    if (!l) return S_OK;
    if (n + 1 + l >= MAX_PATH) return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
    if (n && p[n - 1] != '\\') p[n++] = '\\';
    memcpy(p + n, sub, (l + 1) * 2);
    if (!create) return S_OK;
    for (k = n; ; k++)                                 /* each level of the sub-path */
        if (!p[k] || p[k] == '\\') {
            WCHAR c = p[k]; p[k] = 0;
            if (is9x50()) { char a[MAX_PATH]; w2a50(p, a, MAX_PATH); CreateDirectoryA(a, NULL); }
            else CreateDirectoryW(p, NULL);
            p[k] = c;
            if (!c) break;
        }
    return attr50(p) != 0xFFFFFFFFUL ? S_OK : HRESULT_FROM_WIN32(GetLastError());
}
REXAPI HRESULT WINAPI rex_SHGetFolderPathAndSubDirW(HWND w, int csidl, HANDLE t, DWORD fl, LPCWSTR sub, LPWSTR out)
{
    typedef HRESULT (WINAPI *P)(HWND, int, HANDLE, DWORD, LPCWSTR, LPWSTR);
    P h = (P)SH50("SHGetFolderPathAndSubDirW");
    HRESULT hr;
    if (h) return h(w, csidl, t, fl, sub, out);
    if (!out) return E_INVALIDARG;
    hr = rex_SHGetFolderPathW(w, csidl, t, fl, out);
    if (hr != S_OK) return hr;
    return subdir50(out, sub ? sub : L"", (csidl & 0x8000) != 0);
}
REXAPI HRESULT WINAPI rex_SHGetFolderPathAndSubDirA(HWND w, int csidl, HANDLE t, DWORD fl, LPCSTR sub, LPSTR out)
{
    typedef HRESULT (WINAPI *P)(HWND, int, HANDLE, DWORD, LPCSTR, LPSTR);
    P h = (P)SH50("SHGetFolderPathAndSubDirA");
    WCHAR ws[MAX_PATH], wo[MAX_PATH]; HRESULT hr;
    if (h) return h(w, csidl, t, fl, sub, out);
    if (!out) return E_INVALIDARG;
    a2w50(sub, ws, MAX_PATH);
    hr = rex_SHGetFolderPathAndSubDirW(w, csidl, t, fl, ws, wo);
    if (hr == S_OK) w2a50(wo, out, MAX_PATH); else out[0] = 0;
    return hr;
}

/* ======================================================================== */
/*  icons REX draws itself (nothing in NT 3.x's SHELL32 shows a folder)      */
/* ======================================================================== */
#define I50_FOLDER 0
#define I50_OPEN   1
#define I50_DOC    2
#define I50_EXE    3
#define I50_DRIVE  4
#define I50_FLOPPY 5
#define I50_CDROM  6
#define I50_COMP   7
#define I50_N      8
static const BYTE res50[I50_N] = { 1, 2, 3, 4, 5, 8, 9, 10 };       /* their numbers in res/rexshim.rc (tools/mkshellico.py) */
static HICON ic50[2][I50_N];
HANDLE WINAPI rex_LoadImageA(HINSTANCE hi, LPCSTR n, UINT t, int cx, int cy, UINT fl);       /* shimapi41.c */
static HICON draw50(int what, int sz)
{
    return (HICON)rex_LoadImageA((HINSTANCE)GetModuleHandleA("REXSHIM.DLL"), (LPCSTR)(ULONG_PTR)res50[what], IMAGE_ICON, sz, sz, 0);
}
static HICON stock50(int what, int sm)
{
    if (!ic50[sm][what]) ic50[sm][what] = draw50(what, sm ? 16 : 32);
    return ic50[sm][what];
}

/* the file type: HKCR\.ext -> ProgID -> its name and DefaultIcon */
static int progid50(const WCHAR *ext, char *pid, int cap)
{
    char e[64]; LONG n = cap; HKEY k;
    w2a50(ext, e, sizeof e);
    if (rexsh_user_choice(e, pid, (DWORD)cap)) return 1;     /* the user's default program (shimapi192.c) */
    if (rexl_class_key(e, KEY_READ, &k) != ERROR_SUCCESS) return 0;
    pid[0] = 0;
    if (RegQueryValueA(k, NULL, pid, &n) != ERROR_SUCCESS) pid[0] = 0;
    RegCloseKey(k);
    return pid[0] != 0;
}
static int classval50(const char *key, char *val, LONG *n)
{
    HKEY k; LONG e = rexl_class_key(key, KEY_READ, &k);
    if (e != ERROR_SUCCESS) return 0;
    e = RegQueryValueA(k, NULL, val, n); RegCloseKey(k);
    return e == ERROR_SUCCESS;
}
static const WCHAR *ext50(const WCHAR *p)
{
    const WCHAR *e = NULL;
    for (; *p; p++) { if (*p == '.') e = p; else if (*p == '\\' || *p == '/') e = NULL; }
    return e;
}
static void typename50(const WCHAR *path, DWORD a, WCHAR *out, int cap)
{
    const WCHAR *e = ext50(path); char pid[128], nm[128]; LONG n = sizeof nm; int k;
    if (a != 0xFFFFFFFFUL && (a & FILE_ATTRIBUTE_DIRECTORY)) {
        if (root50(path) == wlen50(path)) wcpy50(out, L"Local Disk", cap);
        else wcpy50(out, L"File Folder", cap);
        return;
    }
    if (e && progid50(e, pid, sizeof pid) && classval50(pid, nm, &n) && nm[0]) {
        a2w50(nm, out, cap); return;
    }
    if (e && (wieq50(e, L".exe") || wieq50(e, L".com"))) { wcpy50(out, L"Application", cap); return; }
    if (!e || !e[1]) { wcpy50(out, L"File", cap); return; }
    for (k = 0; e[k + 1] && k < cap - 7; k++) out[k] = up50(e[k + 1]);
    wcpy50(out + k, L" File", cap - k);
}
/* "file,index" of the type's DefaultIcon, else the icon of its program */
HICON rexsh_extract_icon(LPCWSTR file, int idx, int cx, int cy);          /* shimapi146.c: in the size asked for */
static HICON one50(const WCHAR *file, int idx, int sz)
{
    typedef HICON (WINAPI *XI)(HINSTANCE, LPCSTR, UINT);
    XI xi = (XI)host50("SHELL32.DLL", "ExtractIconA"); char a[MAX_PATH]; HICON ic = rexsh_extract_icon(file, idx, sz, sz);
    if (ic) return ic;
    if (!xi || idx < 0) return NULL;                   /* negative: a resource id, not for ExtractIcon */
    w2a50(file, a, MAX_PATH);
    ic = xi(GetModuleHandleA(NULL), a, (UINT)idx);
    return (UINT_PTR)ic > 1 ? ic : NULL;
}
static int defico50(const WCHAR *e, char *val, LONG n)       /* the DefaultIcon of a type */
{
    char pid[128], key[160];
    if (!e || !progid50(e, pid, sizeof pid)) return 0;
    wsprintfA(key, "%s\\DefaultIcon", pid);
    return classval50(key, val, &n) && val[0];
}
static int ownicon50(const WCHAR *path)                       /* does this file have a picture of its own? */
{
    const WCHAR *e = ext50(path); char val[MAX_PATH + 16];
    if (e && (wieq50(e, L".exe") || wieq50(e, L".dll") || wieq50(e, L".ico"))) return 1;
    return defico50(e, val, sizeof val) && (!lstrcmpA(val, "%1") || !lstrcmpA(val, "\"%1\""));
}
static HICON typeicon50(const WCHAR *path, int sz, int nofile)     /* nofile: only the name counts (SHGFI_USEFILEATTRIBUTES) */
{
    typedef HINSTANCE (WINAPI *FE)(LPCSTR, LPCSTR, LPSTR);
    FE fe = (FE)host50("SHELL32.DLL", "FindExecutableA");
    const WCHAR *e = ext50(path); char val[MAX_PATH + 16], a[MAX_PATH]; WCHAR w[MAX_PATH]; HICON ic;
    if (e && (wieq50(e, L".exe") || wieq50(e, L".dll") || wieq50(e, L".ico"))) return nofile ? NULL : one50(path, 0, sz);
    if (defico50(e, val, sizeof val)) {
        char *c = strrchr(val, ','); int idx = 0;
        if (c) { *c = 0; idx = atoi(c + 1); }
        if (val[0] == '"') { memmove(val, val + 1, strlen(val)); c = strchr(val, '"'); if (c) *c = 0; }
        if (lstrcmpA(val, "%1")) { a2w50(val, w, MAX_PATH); ic = one50(w, idx, sz); if (ic) return ic; }
        else if (!nofile) { ic = one50(path, idx, sz); if (ic) return ic; }
    }
    if (fe) {
        char exe[MAX_PATH];
        w2a50(path, a, MAX_PATH);
        exe[0] = 0;
        if ((UINT_PTR)fe(a, NULL, exe) > 32 && exe[0]) { a2w50(exe, w, MAX_PATH); ic = one50(w, 0, sz); if (ic) return ic; }
    }
    return NULL;
}

/* The process-wide "system" image lists on COMCTL32: 32, 16, 48 and 256
 * pixels.  A picture has the same number in all of them, as in the shell's own
 * (a program takes the number from SHGetFileInfo and the list from
 * SHGetImageList), and a file type or a program's file is in them once however
 * often it is asked for.  The two large ones are made when they are wanted. */
typedef HANDLE (WINAPI *IL_CREATE)(int, int, UINT, int, int);
typedef int (WINAPI *IL_REPLACE)(HANDLE, int, HICON);
typedef struct { int res; BYTE nofile; WCHAR *path; } IE50;            /* where a picture comes from: REXSHIM's own, or a file (type) */
typedef struct KY50 { struct KY50 *next; int idx; WCHAR key[1]; } KY50;
static const int ilsz50[4] = { 32, 16, 48, 256 };
static HANDLE il50[4]; static IE50 *ie50; static int nie50, cie50; static KY50 *ky50[64];
static CRITICAL_SECTION ilcs50; static LONG volatile ilci50;
static HICON pic50(const IE50 *e, int sz)
{
    HICON ic = !e->path ? NULL : e->nofile == 2 ? one50(e->path, e->res, sz) : typeicon50(e->path, sz, e->nofile);      /* 2: icon number res of the file */
    return ic ? ic : (HICON)rex_LoadImageA((HINSTANCE)GetModuleHandleA("REXSHIM.DLL"), (LPCSTR)(ULONG_PTR)(e->path ? res50[I50_DOC] : e->res), IMAGE_ICON, sz, sz, 0);
}
static int ilput50(int k, int i, HICON ic)               /* the next picture of list k is number i */
{
    const char *cc = GetModuleHandleA("RXCOMCTL.DLL") ? "RXCOMCTL.DLL" : "COMCTL32.DLL"; IL_REPLACE rp = (IL_REPLACE)host50(cc, "ImageList_ReplaceIcon");
    return rp && ic && rp(il50[k], -1, ic) == i;
}
static int ieadd50(int res, const WCHAR *path, int nofile, HICON have, int hsz)     /* -> its number */
{
    IE50 *t; int k, i = nie50;
    if (nie50 == cie50) {
        t = ie50 ? (IE50 *)HeapReAlloc(GetProcessHeap(), 0, ie50, (cie50 + 64) * sizeof *t) : (IE50 *)HeapAlloc(GetProcessHeap(), 0, 64 * sizeof *t);
        if (!t) return -1;
        ie50 = t; cie50 += 64;
    }
    ie50[i].res = res; ie50[i].nofile = (BYTE)nofile; ie50[i].path = NULL;
    if (path) { ie50[i].path = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (wlen50(path) + 1) * 2); if (!ie50[i].path) return -1; wcpy50(ie50[i].path, path, wlen50(path) + 1); }
    nie50++;
    for (k = 0; k < 4; k++) if (il50[k]) {
        HICON ic = have && hsz == ilsz50[k] ? have : pic50(&ie50[i], ilsz50[k]);
        if (!ilput50(k, i, ic)) rexsh_trace("the system image list: a picture could not be added", "", (DWORD)i, (DWORD)ilsz50[k]);
        if (ic && ic != have) DestroyIcon(ic);
    }
    return i;
}
static HANDLE ilget50(int k)                             /* (under the lock) */
{
    /* the COMCTL32 the program's controls come from: an image list of one
     * COMCTL32 means nothing to another.  Where the system's is old REX gives
     * programs ReactOS's under the alias RXCOMCTL.DLL (rexldr.c) - 7-Zip's
     * file list showed no icons with the system's image list on NT 3.51 */
    const char *cc = GetModuleHandleA("RXCOMCTL.DLL") ? "RXCOMCTL.DLL" : "COMCTL32.DLL";
    IL_CREATE cr = (IL_CREATE)host50(cc, "ImageList_Create"); int i;
    if (il50[k]) return il50[k];
    if (!cr) return NULL;
    /* (ReactOS's: 32 bits, so icons keep their colours and alpha) */
    il50[k] = cr(ilsz50[k], ilsz50[k], 0x0001 | (cc[0] == 'R' ? 0x0020 : 0x0004) /* ILC_MASK | ILC_COLOR32, ILC_COLOR4 */, k == 3 ? 1 : 8, k == 3 ? 4 : 8);
    if (!il50[k]) return NULL;
    if (!nie50) for (i = 0; i < I50_N; i++) ieadd50(res50[i], NULL, 0, NULL, 0);      /* the stock pictures are 0 .. I50_N - 1 */
    else for (i = 0; i < nie50; i++) { HICON ic = pic50(&ie50[i], ilsz50[k]); if (!ilput50(k, i, ic)) rexsh_trace("the system image list: a picture could not be added", "", (DWORD)i, (DWORD)ilsz50[k]); if (ic) DestroyIcon(ic); }
    return il50[k];
}
HANDLE rexsh_sys_list(int k)                             /* 0: 32, 1: 16, 2: 48, 3: 256 pixels */
{
    HANDLE h; rexl_cs_once(&ilci50, &ilcs50); EnterCriticalSection(&ilcs50); h = ilget50(k); LeaveCriticalSection(&ilcs50);
    return h;
}
/* a picture of REXSHIM's own (its resource number) in the system image list */
int rexsh_sys_icon(int res, int sm, HANDLE *il)
{
    int i, r = -1; HANDLE h;
    rexl_cs_once(&ilci50, &ilcs50); EnterCriticalSection(&ilcs50);
    h = ilget50(sm); if (il) *il = h;
    if (h && res >= 1) {
        for (i = 0; i < nie50 && r < 0; i++) if (!ie50[i].path && ie50[i].res == res) r = i;
        if (r < 0) r = ieadd50(res, NULL, 0, NULL, 0);
    }
    LeaveCriticalSection(&ilcs50);
    return r;
}
/* the number of a file's picture: programs, libraries and pictures have their own, the others their type's */
static int sysidx50(const WCHAR *path, int nofile, int sm)
{
    const WCHAR *e = ext50(path); int own = !nofile && ownicon50(path), i, r = -1, h = 0; KY50 *k; const WCHAR *key = own ? path : e && e[1] ? e : L".";
    WCHAR any[80]; HICON ic;
    for (i = 0; key[i]; i++) h = h * 31 + up50(key[i]);
    h &= 63;
    rexl_cs_once(&ilci50, &ilcs50); EnterCriticalSection(&ilcs50);
    if (ilget50(sm)) {
        for (k = ky50[h]; k && r < 0; k = k->next) if (wieq50(k->key, key)) r = k->idx;
        if (r < 0) {
            if (!own && wlen50(key) < 70) { wcpy50(any, L"x", 80); if (key[1]) wcpy50(any + 1, key, 79); path = any; }       /* the type, not this very file */
            ic = typeicon50(path, sm ? 16 : 32, !own);
            if (ic) { r = ieadd50(0, path, !own, ic, sm ? 16 : 32); DestroyIcon(ic); }
            else r = e && (wieq50(e, L".exe") || wieq50(e, L".com")) ? I50_EXE : I50_DOC;
            if (r >= 0 && (k = (KY50 *)HeapAlloc(GetProcessHeap(), 0, sizeof *k + wlen50(key) * 2)) != NULL) { wcpy50(k->key, key, wlen50(key) + 1); k->idx = r; k->next = ky50[h]; ky50[h] = k; }
        }
    }
    LeaveCriticalSection(&ilcs50);
    return r;
}
/* shell32 #71, #72, #660: the lists themselves, and the number of one icon of a file */
REXAPI BOOL WINAPI rex_FileIconInit(BOOL all) { (void)all; return rexsh_sys_list(0) != NULL && rexsh_sys_list(1) != NULL; }
REXAPI BOOL WINAPI rex_Shell_GetImageLists(HANDLE *big, HANDLE *sm)
{
    HANDLE b = rexsh_sys_list(0), s = rexsh_sys_list(1);
    if (big) *big = b;
    if (sm) *sm = s;
    return b && s;
}
REXAPI int WINAPI rex_Shell_GetCachedImageIndexW(LPCWSTR file, int idx, UINT doc)
{
    int i, r = -1; HICON ic; (void)doc;
    if (!file) return -1;
    rexl_cs_once(&ilci50, &ilcs50); EnterCriticalSection(&ilcs50);
    if (ilget50(0)) {
        for (i = 0; i < nie50 && r < 0; i++) if (ie50[i].path && ie50[i].nofile == 2 && ie50[i].res == idx && wieq50(ie50[i].path, file)) r = i;
        if (r < 0 && (ic = one50(file, idx, 32)) != NULL) { r = ieadd50(idx, file, 2, ic, 32); DestroyIcon(ic); }
    }
    LeaveCriticalSection(&ilcs50);
    return r;
}
REXAPI int WINAPI rex_Shell_GetCachedImageIndexA(LPCSTR file, int idx, UINT doc) { WCHAR w[MAX_PATH]; if (!file) return -1; a2w50(file, w, MAX_PATH); return rex_Shell_GetCachedImageIndexW(w, idx, doc); }
REXAPI int WINAPI rex_Shell_GetCachedImageIndex(LPCVOID file, int idx, UINT doc)       /* #72: the character set of the system */
{ return GetVersion() & 0x80000000UL ? rex_Shell_GetCachedImageIndexA((LPCSTR)file, idx, doc) : rex_Shell_GetCachedImageIndexW((LPCWSTR)file, idx, doc); }
void rexsh_sys_stale(void)                               /* the file types have changed: their pictures are looked up anew */
{
    int i; KY50 *k, *n;
    rexl_cs_once(&ilci50, &ilcs50); EnterCriticalSection(&ilcs50);
    for (i = 0; i < 64; i++) { for (k = ky50[i]; k; k = n) { n = k->next; HeapFree(GetProcessHeap(), 0, k); } ky50[i] = NULL; }
    LeaveCriticalSection(&ilcs50);
}
static int drive50t(const WCHAR *p)                      /* the picture of a drive */
{
    char r[4]; UINT t; r[0] = (char)p[0]; r[1] = ':'; r[2] = '\\'; r[3] = 0;
    if (p[1] != ':') return I50_DRIVE;
    t = GetDriveTypeA(r);
    return t == DRIVE_REMOVABLE ? I50_FLOPPY : t == DRIVE_CDROM ? I50_CDROM : I50_DRIVE;
}
typedef struct { HICON hIcon; int iIcon; DWORD dwAttributes; WCHAR szDisplayName[MAX_PATH]; WCHAR szTypeName[80]; } S50_SFIW;
#define F50_ICON      0x100
#define F50_DISPNAME  0x200
#define F50_TYPENAME  0x400
#define F50_ATTRS     0x800
#define F50_ICONLOC   0x1000
#define F50_EXETYPE   0x2000
#define F50_SYSINDEX  0x4000
#define F50_SELECTED  0x10000
#define F50_SMALL     0x1
#define F50_OPEN      0x2
#define F50_PIDL      0x8
#define F50_USEATTR   0x10

static DWORD_PTR exetype50(const WCHAR *path)
{
    char a[MAX_PATH]; HANDLE f; BYTE h[0x200]; DWORD got = 0, pe;
    w2a50(path, a, MAX_PATH);
    f = CreateFileA(a, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    if (!ReadFile(f, h, sizeof h, &got, NULL)) got = 0;
    if (got >= 0x40 && h[0] == 'M' && h[1] == 'Z') {
        pe = *(DWORD *)(h + 0x3C);
        if (pe + 0x60 > got) {                         /* the header lies further in */
            SetFilePointer(f, (LONG)pe, NULL, FILE_BEGIN);
            if (!ReadFile(f, h, 0x60, &got, NULL) || got < 0x60) got = 0;
            pe = 0;
        }
        CloseHandle(f);
        if (got && h[pe] == 'P' && h[pe + 1] == 'E') {
            WORD sub = *(WORD *)(h + pe + 0x5C), maj = *(WORD *)(h + pe + 0x48), min = *(WORD *)(h + pe + 0x4A);
            if (sub == 3) return 0x4550;               /* console: 'PE', no version */
            return 0x4550 | ((DWORD_PTR)((maj << 8) | (min & 0xFF)) << 16);
        }
        if (got && h[pe] == 'N' && h[pe + 1] == 'E') return 0x454E | ((DWORD_PTR)0x0300 << 16);
        return 0x5A4D;
    }
    CloseHandle(f);
    return 0;
}

HANDLE rexsh_il_mirror(HANDLE sys, int idx);                          /* shimapi241.c */
/* "C:\\" with SHGFI_USEFILEATTRIBUTES: later systems know a drive by its name
 * alone, Windows 95 takes it for a file without a type (measured: 7-Zip's
 * drives had the picture of an unknown file) - it is asked about the drive
 * itself there */
int rexsh_drive_root(LPCWSTR w, LPCSTR a, UINT fl)
{
    static int old = -1; int c0, c1, c2, c3;
    if (old < 0) { DWORD v = GetVersion(); old = (v & 0x80000000UL) || LOBYTE(LOWORD(v)) == 4; }
    if (!old || !(fl & F50_USEATTR) || (fl & F50_PIDL)) return 0;
    c0 = w ? w[0] : (BYTE)a[0]; if (!c0) return 0;
    c1 = w ? w[1] : (BYTE)a[1]; if (c1 != ':') return 0;
    c2 = w ? w[2] : (BYTE)a[2]; if (!c2) return 1;
    c3 = w ? w[3] : (BYTE)a[3];
    return c2 == '\\' && !c3;
}
REXAPI DWORD_PTR WINAPI rex_SHGetFileInfoW(LPCWSTR in, DWORD fattr, S50_SFIW *sfi, UINT cb, UINT fl)
{
    typedef DWORD_PTR (WINAPI *P)(LPCWSTR, DWORD, S50_SFIW *, UINT, UINT);
    P h = (P)SH50("SHGetFileInfoW");
    WCHAR path[MAX_PATH]; const WCHAR *nm; DWORD a; int sm = (fl & F50_SMALL) != 0, isdir, isroot;
    int stock = -1; HICON ic = NULL; DWORD_PTR ret = 1;
    { static int nt; char a[200]; a[0] = 0;
      if (nt++ < 40) { if (in && !(fl & F50_PIDL)) WideCharToMultiByte(CP_ACP, 0, in, -1, a, sizeof a, NULL, NULL); rexsh_trace("SHGetFileInfoW", a, fl, fattr); } }
    if (h) {
        ret = h(in, fattr, sfi, cb, in && rexsh_drive_root(in, NULL, fl) ? fl & ~(UINT)F50_USEATTR : fl);
        if (ret && (fl & F50_SYSINDEX)) ret = (DWORD_PTR)rexsh_il_mirror((HANDLE)ret, sfi ? sfi->iIcon : 0);
        return ret;
    }
    if (!in) return 0;
    if (fl & F50_PIDL) {
        const BYTE *p = (const BYTE *)in; int res = !cb50(p) ? 11 : 0;       /* the desktop; My Computer, the network and what is in it */
        if (!res) { p = rex_ILFindLastID(p); if (cb50(p) >= 8 && p[2] == 'R' && p[3] == 'X') res = p[4] == K50_DRIVES ? 10 : p[4] == K50_NET || (p[4] == K50_NETC && p[5] != 2) ? 13 : p[4] == K50_NETC ? 10 : 0; }
        if (res) {
            if (sfi && cb >= sizeof *sfi) {
                if (fl & F50_DISPNAME) { const WCHAR *t = res == 11 ? L"Desktop" : (const WCHAR *)(p + 6); if (t[0] == '\\' && t[1] == '\\') t += 2; wcpy50(sfi->szDisplayName, t, MAX_PATH); }
                if (fl & F50_TYPENAME) wcpy50(sfi->szTypeName, L"System Folder", 80);
                if (fl & F50_ATTRS) sfi->dwAttributes = 0xB0000000UL;       /* FOLDER | HASSUBFOLDER | FILESYSANCESTOR */
                if (fl & F50_ICON) sfi->hIcon = (HICON)rex_LoadImageA((HINSTANCE)GetModuleHandleA("REXSHIM.DLL"), (LPCSTR)(ULONG_PTR)res, IMAGE_ICON, sm ? 16 : 32, sm ? 16 : 32, 0);
                if (fl & F50_ICONLOC) { char mp[MAX_PATH]; sfi->szDisplayName[0] = 0; if (GetModuleFileNameA(GetModuleHandleA("REXSHIM.DLL"), mp, MAX_PATH)) a2w50(mp, sfi->szDisplayName, MAX_PATH); }
                sfi->iIcon = fl & F50_ICONLOC ? res - 1 : 0;
            }
            if (fl & (F50_SYSINDEX | F50_ICON)) { HANDLE il = NULL; int i = rexsh_sys_icon(res, sm, &il); if (sfi && cb >= sizeof *sfi && !(fl & F50_ICONLOC)) sfi->iIcon = i < 0 ? 0 : i; if (fl & F50_SYSINDEX) return (DWORD_PTR)il; }
            return 1;
        }
        if (!topath50((const BYTE *)in, path, MAX_PATH)) {
            return 0;
        }
    } else {
        /* NT object paths, as programs get them from the process list
         * (measured: Process Explorer on NT 3.1 asked for
         * "\DosDevices\C:\WINNT31\system32\csrss.exe") */
        static const WCHAR *const pre[] = { L"\\DosDevices\\", L"\\??\\", L"\\\\?\\", NULL };
        int k, n;
        for (k = 0; pre[k]; k++) {
            n = wlen50(pre[k]);
            if (wlen50(in) > n && !nieq50(in, pre[k], n)) { in += n; break; }
        }
        if (!nieq50(in, L"\\SystemRoot\\", 12)) {
            WCHAR w[MAX_PATH]; UINT m = GetWindowsDirectoryW(w, MAX_PATH);
            if (m && m < MAX_PATH - 2) { wcpy50(path, w, MAX_PATH); wcpy50(path + m, in + 11, MAX_PATH - m); }
            else wcpy50(path, in, MAX_PATH);
        } else wcpy50(path, in, MAX_PATH);
    }
    if (fl & F50_USEATTR) a = fattr;
    else {
        a = attr50(path);
        if (a == 0xFFFFFFFFUL && !(fl & F50_EXETYPE)) return 0;   /* as SHELL32: no such file */
    }
    isdir = a != 0xFFFFFFFFUL && (a & FILE_ATTRIBUTE_DIRECTORY);
    isroot = root50(path) == wlen50(path) && wlen50(path) > 0;
    if (isroot) { isdir = 1; if (a == 0xFFFFFFFFUL) a = FILE_ATTRIBUTE_DIRECTORY; }
    if (fl & F50_EXETYPE) return isdir ? 0 : exetype50(path);
    nm = path + wlen50(path);
    while (nm > path && nm[-1] != '\\' && nm[-1] != '/') nm--;
    if (!sfi && !(fl & F50_SYSINDEX)) return 1;
    if (sfi && cb < sizeof *sfi) return 0;
    if (fl & (F50_ICON | F50_SYSINDEX | F50_ICONLOC)) {
        if (isroot) stock = drive50t(path);
        else if (isdir) stock = (fl & F50_OPEN) ? I50_OPEN : I50_FOLDER;
        else if (fl & (F50_ICON | F50_ICONLOC)) ic = typeicon50(path, sm ? 16 : 32, (fl & F50_USEATTR) != 0);
        if (stock < 0 && !ic) {
            const WCHAR *e = ext50(path);
            stock = (e && (wieq50(e, L".exe") || wieq50(e, L".com"))) ? I50_EXE : I50_DOC;
        }
    }
    if (sfi) {
        if (fl & F50_DISPNAME) {
            if (isroot) {
                char root[8], label[64]; DWORD sn, ml, ff;
                root[0] = (char)path[0]; root[1] = ':'; root[2] = '\\'; root[3] = 0;
                label[0] = 0;
                if (path[1] == ':' && GetVolumeInformationA(root, label, sizeof label, &sn, &ml, &ff, NULL, 0) && label[0]) {
                    char t[96]; wsprintfA(t, "%s (%c:)", label, root[0]); a2w50(t, sfi->szDisplayName, MAX_PATH);
                } else if (path[1] == ':') {
                    WCHAR t[8]; t[0] = '('; t[1] = up50(path[0]); t[2] = ':'; t[3] = ')'; t[4] = 0;
                    wcpy50(sfi->szDisplayName, t, MAX_PATH);
                } else wcpy50(sfi->szDisplayName, path, MAX_PATH);
            } else wcpy50(sfi->szDisplayName, *nm ? nm : path, MAX_PATH);
        }
        if (fl & F50_TYPENAME) typename50(path, a, sfi->szTypeName, 80);
        if (fl & F50_ATTRS) {
            DWORD in_mask = sfi->dwAttributes, s = 0x40000000UL | 0x1 | 0x2 | 0x4 | 0x10 | 0x20 | 0x40;
            if (isdir) s |= 0x20000000UL | 0x10000000UL | 0x80000000UL | 0x100;   /* FOLDER FILESYSANCESTOR HASSUBFOLDER DROPTARGET */
            if (a != 0xFFFFFFFFUL && (a & FILE_ATTRIBUTE_READONLY)) s |= 0x40000;
            if (a != 0xFFFFFFFFUL && (a & FILE_ATTRIBUTE_HIDDEN)) s |= 0x80000;
            if (isroot) s &= ~(0x2UL | 0x10 | 0x20);
            sfi->dwAttributes = (fl & 0x20000 /* SHGFI_ATTR_SPECIFIED */) ? (s & in_mask) : s;
        }
        if (fl & F50_ICONLOC) {                        /* the file the icon comes from */
            sfi->iIcon = 0;
            if (!isdir && ic) wcpy50(sfi->szDisplayName, path, MAX_PATH);
            else {
                /* REX's own icon: REXSHIM.DLL carries the pictures as
                 * resources (res/rexshim.rc) - Inno Setup takes
                 * the location and calls ExtractIcon */
                HMODULE me = GetModuleHandleA("REXSHIM.DLL"); char mp[MAX_PATH];
                sfi->szDisplayName[0] = 0;
                if (me && stock >= 0 && GetModuleFileNameA(me, mp, MAX_PATH)) { a2w50(mp, sfi->szDisplayName, MAX_PATH); sfi->iIcon = res50[stock] - 1; }
            }
        }
        sfi->hIcon = NULL;
    }
    if (fl & (F50_SYSINDEX | F50_ICON)) {                  /* (the number comes with the icon as well: Explorer++ asks for nothing else) */
        int idx = isroot || isdir ? stock : sysidx50(path, (fl & F50_USEATTR) != 0, sm);
        if (sfi && !(fl & F50_ICONLOC)) sfi->iIcon = idx < 0 ? 0 : idx;
        if (fl & F50_SYSINDEX) ret = (DWORD_PTR)rexsh_sys_list(sm);
    }
    if (sfi && (fl & F50_ICON)) sfi->hIcon = ic ? ic : CopyIcon(stock50(stock, sm));
    else if (ic) DestroyIcon(ic);
    return ret;
}

/* ======================================================================== */
/*  SHBrowseForFolder                                                       */
/* ======================================================================== */
typedef int (CALLBACK *B50_CB)(HWND, UINT, LPARAM, LPARAM);
typedef struct {
    HWND hwndOwner; const BYTE *pidlRoot; LPWSTR pszDisplayName; LPCWSTR lpszTitle;
    UINT ulFlags; B50_CB lpfn; LPARAM lParam; int iImage;
} B50_INFOW;
typedef struct {
    HWND hwndOwner; const BYTE *pidlRoot; LPSTR pszDisplayName; LPCSTR lpszTitle;
    UINT ulFlags; B50_CB lpfn; LPARAM lParam; int iImage;
} B50_INFOA;

#define B50_ONLYFS     0x0001
#define B50_STATUS     0x0004
#define B50_EDIT       0x0010
#define B50_VALIDATE   0x0020
#define B50_NEWSTYLE   0x0040
#define B50_NONEW      0x0200
#define BFFM_INIT      1
#define BFFM_SEL       2
#define BFFM_VFAILA    3
#define BFFM_VFAILW    4
#define BFFM_ENABLEOK  (WM_USER + 101)
#define BFFM_SETSELA   (WM_USER + 102)
#define BFFM_SETSELW   (WM_USER + 103)
#define BFFM_STATUSA   (WM_USER + 100)
#define BFFM_STATUSW   (WM_USER + 104)
#define BFFM_OKTEXT    (WM_USER + 105)

#define ID50_TITLE  100
#define ID50_STATUS 101
#define ID50_DRIVES 102
#define ID50_LIST   103
#define ID50_PATH   104
#define ID50_NEW    105
#define ID50_HERE   106

typedef struct {
    B50_INFOW *bi;
    int ansi;                                          /* the caller used SHBrowseForFolderA */
    WCHAR cur[MAX_PATH];                               /* the folder whose folders are listed */
    WCHAR sel[MAX_PATH];                               /* the selected folder */
    WCHAR root[MAX_PATH];                              /* pidlRoot as a path ("" = none) */
    BYTE *result;
} B50_STATE;

static void setw50(HWND d, int id, const WCHAR *s)
{
    if (is9x50()) { char a[MAX_PATH + 64]; w2a50(s, a, sizeof a); SetDlgItemTextA(d, id, a); }
    else SetDlgItemTextW(d, id, s);
}
static void getw50(HWND d, int id, WCHAR *s, int cap)
{
    if (is9x50()) { char a[MAX_PATH]; GetDlgItemTextA(d, id, a, sizeof a); a2w50(a, s, cap); }
    else { s[0] = 0; GetDlgItemTextW(d, id, s, cap); }
}
static void join50(WCHAR *out, const WCHAR *dir, const WCHAR *name)
{
    int n;
    wcpy50(out, dir, MAX_PATH);
    n = wlen50(out);
    if (wieq50(name, L"..")) {                         /* up one level, never above the root */
        int r = root50(out);
        if (n > r) {
            while (n > r && out[n - 1] != '\\') n--;
            if (n > r) n--;
            out[n] = 0;
        }
        return;
    }
    if (n && out[n - 1] != '\\' && n < MAX_PATH - 1) out[n++] = '\\';
    wcpy50(out + n, name, MAX_PATH - n);
}
static int under50(const WCHAR *p, const WCHAR *root)
{
    int k;
    if (!root[0]) return 1;
    for (k = 0; root[k]; k++) if (up50(p[k]) != up50(root[k])) return 0;
    return p[k] == 0 || p[k] == '\\' || root[k - 1] == '\\';
}
static void callback50(B50_STATE *st, HWND d, UINT msg, LPARAM lp)
{
    if (st->bi->lpfn) st->bi->lpfn(d, msg, lp, st->bi->lParam);
}
static void selchange50(B50_STATE *st, HWND d)
{
    BYTE *p;
    setw50(d, ID50_PATH, st->sel);
    p = frompath50(st->sel);
    callback50(st, d, BFFM_SEL, (LPARAM)p);
    if (p) rex_CoTaskMemFree(p);
}
static void fill50(B50_STATE *st, HWND d)
{
    HWND lb = GetDlgItem(d, ID50_LIST), cb = GetDlgItem(d, ID50_DRIVES);
    WCHAR spec[MAX_PATH]; DWORD drives; int k, n;
    SendMessageA(lb, LB_RESETCONTENT, 0, 0);
    if (wlen50(st->cur) > root50(st->cur) && (!st->root[0] || !wieq50(st->cur, st->root)))
        SendMessageA(lb, LB_ADDSTRING, 0, (LPARAM)"..");
    join50(spec, st->cur, L"*");
    if (is9x50()) {
        WIN32_FIND_DATAA fd; HANDLE f; char a[MAX_PATH];
        w2a50(spec, a, MAX_PATH);
        f = FindFirstFileA(a, &fd);
        if (f != INVALID_HANDLE_VALUE) {
            do if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && strcmp(fd.cFileName, ".") && strcmp(fd.cFileName, ".."))
                SendMessageA(lb, LB_ADDSTRING, 0, (LPARAM)fd.cFileName);
            while (FindNextFileA(f, &fd));
            FindClose(f);
        }
    } else {
        WIN32_FIND_DATAW fd; HANDLE f;
        f = FindFirstFileW(spec, &fd);
        if (f != INVALID_HANDLE_VALUE) {
            do if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                   !(fd.cFileName[0] == '.' && (!fd.cFileName[1] || (fd.cFileName[1] == '.' && !fd.cFileName[2]))))
                SendMessageW(lb, LB_ADDSTRING, 0, (LPARAM)fd.cFileName);
            while (FindNextFileW(f, &fd));
            FindClose(f);
        }
    }
    /* the drive list: every drive when there is no root, else the root's */
    SendMessageA(cb, CB_RESETCONTENT, 0, 0);
    drives = GetLogicalDrives();
    for (k = 0, n = 0; k < 26; k++) {
        char nm[8];
        if (!(drives & (1UL << k))) continue;
        nm[0] = (char)('A' + k); nm[1] = ':'; nm[2] = 0;
        if (st->root[0] && up50(st->root[0]) != (WCHAR)('A' + k)) continue;
        SendMessageA(cb, CB_ADDSTRING, 0, (LPARAM)nm);
        if (up50(st->cur[0]) == (WCHAR)('A' + k)) SendMessageA(cb, CB_SETCURSEL, (WPARAM)n, 0);
        n++;
    }
    if (st->cur[1] != ':') {                           /* a UNC folder */
        char a[MAX_PATH]; int r = root50(st->cur);
        w2a50(st->cur, a, MAX_PATH);
        if (r > 0 && r < MAX_PATH) a[r] = 0;
        SendMessageA(cb, CB_SETCURSEL, (WPARAM)SendMessageA(cb, CB_ADDSTRING, 0, (LPARAM)a), 0);
    }
    setw50(d, ID50_HERE, st->cur);
}
static int setsel50(B50_STATE *st, HWND d, const WCHAR *p)
{
    WCHAR full[MAX_PATH]; DWORD a; int n;
    if (is9x50()) { char x[MAX_PATH], y[MAX_PATH], *f; w2a50(p, x, MAX_PATH); if (!GetFullPathNameA(x, MAX_PATH, y, &f)) return 0; a2w50(y, full, MAX_PATH); }
    else { WCHAR *f; if (!GetFullPathNameW(p, MAX_PATH, full, &f)) return 0; }
    n = wlen50(full);
    if (n > root50(full) && full[n - 1] == '\\') full[n - 1] = 0;
    a = attr50(full);
    if (a == 0xFFFFFFFFUL || !(a & FILE_ATTRIBUTE_DIRECTORY) || !under50(full, st->root)) return 0;
    wcpy50(st->sel, full, MAX_PATH);
    /* list the parent, the selection highlighted in it */
    wcpy50(st->cur, full, MAX_PATH);
    if (wlen50(st->cur) > root50(st->cur) && (!st->root[0] || !wieq50(st->cur, st->root))) join50(st->cur, full, L"..");
    fill50(st, d);
    if (!wieq50(st->cur, st->sel)) {
        const WCHAR *nm = st->sel + wlen50(st->sel);
        char a8[MAX_PATH]; LRESULT i;
        while (nm > st->sel && nm[-1] != '\\') nm--;
        if (is9x50()) { w2a50(nm, a8, MAX_PATH); i = SendDlgItemMessageA(d, ID50_LIST, LB_FINDSTRINGEXACT, (WPARAM)-1, (LPARAM)a8); }
        else i = SendDlgItemMessageW(d, ID50_LIST, LB_FINDSTRINGEXACT, (WPARAM)-1, (LPARAM)nm);
        if (i >= 0) SendDlgItemMessageA(d, ID50_LIST, LB_SETCURSEL, (WPARAM)i, 0);
    }
    selchange50(st, d);
    return 1;
}
static void listname50(HWND d, int i, WCHAR *out, int cap)
{
    out[0] = 0;
    if (is9x50()) { char a[MAX_PATH]; if (SendDlgItemMessageA(d, ID50_LIST, LB_GETTEXT, (WPARAM)i, (LPARAM)a) >= 0) a2w50(a, out, cap); }
    else if (SendDlgItemMessageW(d, ID50_LIST, LB_GETTEXTLEN, (WPARAM)i, 0) < cap)
        SendDlgItemMessageW(d, ID50_LIST, LB_GETTEXT, (WPARAM)i, (LPARAM)out);
}

static void list50(B50_STATE *st, HWND d, WPARAM wp)
{
    if (HIWORD(wp) == LBN_SELCHANGE || HIWORD(wp) == LBN_DBLCLK) {
        int i = (int)SendDlgItemMessageA(d, ID50_LIST, LB_GETCURSEL, 0, 0);
        WCHAR nm[MAX_PATH], p[MAX_PATH];
        if (i < 0) return;
        listname50(d, i, nm, MAX_PATH);
        join50(p, st->cur, nm);
        if (HIWORD(wp) == LBN_DBLCLK) {        /* go into it */
            wcpy50(st->cur, p, MAX_PATH); wcpy50(st->sel, p, MAX_PATH);
            fill50(st, d); selchange50(st, d);
        } else if (!wieq50(nm, L"..")) { wcpy50(st->sel, p, MAX_PATH); selchange50(st, d); }
    }
}
static void drive50(B50_STATE *st, HWND d, WPARAM wp)
{
    if (HIWORD(wp) == CBN_SELCHANGE) {
        char a[MAX_PATH + 4]; int i = (int)SendDlgItemMessageA(d, ID50_DRIVES, CB_GETCURSEL, 0, 0);
        WCHAR p[MAX_PATH];
        if (i < 0) return;
        SendDlgItemMessageA(d, ID50_DRIVES, CB_GETLBTEXT, (WPARAM)i, (LPARAM)a);
        if (a[1] == ':' && !a[2]) {
            UINT em = SetErrorMode(SEM_FAILCRITICALERRORS);
            char cwd[4]; DWORD at;
            cwd[0] = a[0]; cwd[1] = ':'; cwd[2] = '\\'; cwd[3] = 0;
            at = GetFileAttributesA(cwd);
            SetErrorMode(em);
            if (at == 0xFFFFFFFFUL) { MessageBeep(MB_ICONEXCLAMATION); fill50(st, d); return; }
            a[2] = '\\'; a[3] = 0;
        }
        a2w50(a, p, MAX_PATH);
        wcpy50(st->cur, p, MAX_PATH); wcpy50(st->sel, p, MAX_PATH);
        fill50(st, d); selchange50(st, d);
    }
    return;
}
static void new50(B50_STATE *st, HWND d, WPARAM wp)
{
    WCHAR p[MAX_PATH], nm[32]; int k;
    (void)wp;
    for (k = 1; k < 100; k++) {
        if (k == 1) wcpy50(nm, L"New Folder", 32);
        else { char t[32]; wsprintfA(t, "New Folder (%d)", k); a2w50(t, nm, 32); }
        join50(p, st->cur, nm);
        if (attr50(p) == 0xFFFFFFFFUL) break;
    }
    if (is9x50()) { char a[MAX_PATH]; w2a50(p, a, MAX_PATH); k = CreateDirectoryA(a, NULL); }
    else k = CreateDirectoryW(p, NULL);
    if (!k) { MessageBeep(MB_ICONEXCLAMATION); return; }
    setsel50(st, d, p);
}
static void ok50(B50_STATE *st, HWND d, WPARAM wp)
{
    WCHAR p[MAX_PATH]; const WCHAR *nm;
    (void)wp;
    getw50(d, ID50_PATH, p, MAX_PATH);
    if (!p[0]) wcpy50(p, st->sel, MAX_PATH);
    if (!wieq50(p, st->sel) && !setsel50(st, d, p)) {
        /* typed (BIF_EDITBOX): not an existing folder */
        if (st->bi->ulFlags & B50_VALIDATE) {
            if (st->ansi) {
                char a[MAX_PATH]; w2a50(p, a, MAX_PATH);
                if (st->bi->lpfn && st->bi->lpfn(d, BFFM_VFAILA, (LPARAM)a, st->bi->lParam)) return;
            } else if (st->bi->lpfn && st->bi->lpfn(d, BFFM_VFAILW, (LPARAM)p, st->bi->lParam)) return;
            EndDialog(d, IDCANCEL);
        } else MessageBeep(MB_ICONEXCLAMATION);
        return;
    }
    st->result = frompath50(st->sel);
    if (st->bi->pszDisplayName) {
        nm = st->sel + wlen50(st->sel);
        while (nm > st->sel && nm[-1] != '\\') nm--;
        if (!*nm) nm = st->sel;
        if (st->ansi) w2a50(nm, (LPSTR)st->bi->pszDisplayName, MAX_PATH);
        else wcpy50(st->bi->pszDisplayName, nm, MAX_PATH);
    }
    EndDialog(d, IDOK);
}
#ifdef _WIN64
static void *getst50(HWND d) { return (void *)GetWindowLongPtrW(d, DWLP_USER); }
static void setst50(HWND d, LPARAM v) { SetWindowLongPtrW(d, DWLP_USER, (LONG_PTR)v); }
#else
static void *getst50(HWND d) { return (void *)GetWindowLongA(d, DWL_USER); }
static void setst50(HWND d, LPARAM v) { SetWindowLongA(d, DWL_USER, (LONG)v); }
#endif
static BOOL CALLBACK dlg50(HWND d, UINT m, WPARAM wp, LPARAM lp)
{
    B50_STATE *st = (B50_STATE *)getst50(d);
    switch (m) {
    case WM_INITDIALOG: {
        WCHAR start[MAX_PATH];
        st = (B50_STATE *)lp;
        setst50(d, lp);
        if (st->bi->lpszTitle) {
            if (st->ansi) SetDlgItemTextA(d, ID50_TITLE, (LPCSTR)st->bi->lpszTitle);
            else setw50(d, ID50_TITLE, st->bi->lpszTitle);
        }
        if (!(st->bi->ulFlags & B50_STATUS)) ShowWindow(GetDlgItem(d, ID50_STATUS), SW_HIDE);
        if (!(st->bi->ulFlags & B50_EDIT)) SendDlgItemMessageA(d, ID50_PATH, EM_SETREADONLY, TRUE, 0);
        if (!(st->bi->ulFlags & B50_NEWSTYLE) || (st->bi->ulFlags & B50_NONEW)) ShowWindow(GetDlgItem(d, ID50_NEW), SW_HIDE);
        if (st->root[0]) wcpy50(start, st->root, MAX_PATH);
        else if (is9x50()) { char a[MAX_PATH]; GetCurrentDirectoryA(MAX_PATH, a); a2w50(a, start, MAX_PATH); }
        else GetCurrentDirectoryW(MAX_PATH, start);
        if (!setsel50(st, d, start)) { wcpy50(st->cur, start, MAX_PATH); wcpy50(st->sel, start, MAX_PATH); fill50(st, d); }
        callback50(st, d, BFFM_INIT, 0);
        return TRUE; }
    case BFFM_SETSELA: case BFFM_SETSELW:
        if (!st || !lp) return TRUE;
        {
            WCHAR p[MAX_PATH];
            if (wp) { if (m == BFFM_SETSELA) a2w50((LPCSTR)lp, p, MAX_PATH); else wcpy50(p, (LPCWSTR)lp, MAX_PATH); }
            else if (!topath50((const BYTE *)lp, p, MAX_PATH)) return TRUE;
            setsel50(st, d, p);
        }
        return TRUE;
    case BFFM_STATUSA: if (lp) SetDlgItemTextA(d, ID50_STATUS, (LPCSTR)lp); return TRUE;
    case BFFM_STATUSW: if (lp) setw50(d, ID50_STATUS, (LPCWSTR)lp); return TRUE;
    case BFFM_ENABLEOK: EnableWindow(GetDlgItem(d, IDOK), lp != 0); return TRUE;
    case BFFM_OKTEXT: if (lp) setw50(d, IDOK, (LPCWSTR)lp); return TRUE;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case ID50_LIST: list50(st, d, wp); return TRUE;
        case ID50_DRIVES: drive50(st, d, wp); return TRUE;
        case ID50_NEW: new50(st, d, wp); return TRUE;
        case IDOK: ok50(st, d, wp); return TRUE;
        case IDCANCEL:
            EndDialog(d, IDCANCEL);
            return TRUE;
        }
        break;
    case WM_CLOSE:
        EndDialog(d, IDCANCEL);
        return TRUE;
    }
    return FALSE;
}

/* the dialog template, built in memory (DLGTEMPLATE + items, WORD aligned) */
typedef struct { WORD *p; } T50;
static void tw50(T50 *t, WORD w) { *t->p++ = w; }
static void ts50(T50 *t, const char *s) { do *t->p++ = (WORD)(unsigned char)*s; while (*s++); }
static void talign50(T50 *t) { if (((ULONG_PTR)t->p) & 2) *t->p++ = 0; }
static void titem50(T50 *t, DWORD style, int x, int y, int cx, int cy, WORD id, WORD cls, const char *text)
{
    talign50(t);
    tw50(t, LOWORD(style)); tw50(t, HIWORD(style));
    tw50(t, 0); tw50(t, 0);                           /* dwExtendedStyle */
    tw50(t, (WORD)x); tw50(t, (WORD)y); tw50(t, (WORD)cx); tw50(t, (WORD)cy);
    tw50(t, id);
    tw50(t, 0xFFFF); tw50(t, cls);
    ts50(t, text);
    tw50(t, 0);                                       /* no creation data */
}
static BYTE *template50(void)
{
    WORD *buf = (WORD *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 2048);
    T50 t; DWORD ds;
    if (!buf) return NULL;
    t.p = buf;
    ds = DS_MODALFRAME | DS_SETFONT | WS_POPUP | WS_CAPTION | WS_SYSMENU;
    tw50(&t, LOWORD(ds)); tw50(&t, HIWORD(ds));
    tw50(&t, 0); tw50(&t, 0);
    tw50(&t, 9);                                      /* items */
    tw50(&t, 0); tw50(&t, 0); tw50(&t, 228); tw50(&t, 210);
    tw50(&t, 0); tw50(&t, 0);                         /* no menu, default class */
    ts50(&t, "Browse for Folder");
    tw50(&t, 8); ts50(&t, "MS Sans Serif");
    titem50(&t, WS_CHILD | WS_VISIBLE | SS_LEFT, 7, 6, 214, 24, ID50_TITLE, 0x0082, "");
    titem50(&t, WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOPREFIX, 7, 32, 214, 10, ID50_STATUS, 0x0082, "");
    titem50(&t, WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOPREFIX, 7, 44, 214, 10, ID50_HERE, 0x0082, "");
    titem50(&t, WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, 7, 56, 214, 120, ID50_DRIVES, 0x0085, "");
    titem50(&t, WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER | WS_VSCROLL | LBS_NOTIFY | LBS_SORT | LBS_NOINTEGRALHEIGHT,
            7, 73, 214, 92, ID50_LIST, 0x0083, "");
    titem50(&t, WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER | ES_AUTOHSCROLL, 7, 169, 214, 12, ID50_PATH, 0x0081, "");
    titem50(&t, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 7, 188, 72, 14, ID50_NEW, 0x0080, "&Make New Folder");
    titem50(&t, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 115, 188, 50, 14, IDOK, 0x0080, "OK");
    titem50(&t, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 171, 188, 50, 14, IDCANCEL, 0x0080, "Cancel");
    return (BYTE *)buf;
}

int rexsh_browse_tree(void *bi, int ansi, BYTE **out);   /* shimapi157.c: the tree, where the common controls are there */
BYTE *rexsh_path_pidl(const WCHAR *path) { return frompath50(path); }
int rexsh_pidl_path(const BYTE *p, WCHAR *out, int cap) { return topath50(p, out, cap); }
static BYTE *browse50(B50_INFOW *bi, int ansi)
{
    B50_STATE *st; BYTE *tpl, *r = NULL; INT_PTR rc;
    if (!bi) return NULL;
    if (rexsh_browse_tree(bi, ansi, &r)) return r;
    st = (B50_STATE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *st);
    tpl = template50();
    if (!st || !tpl) { if (st) HeapFree(GetProcessHeap(), 0, st); if (tpl) HeapFree(GetProcessHeap(), 0, tpl); return NULL; }
    st->bi = bi; st->ansi = ansi;
    if (bi->pidlRoot && cb50(bi->pidlRoot)) topath50(bi->pidlRoot, st->root, MAX_PATH);
    if (is9x50()) rc = DialogBoxIndirectParamA(GetModuleHandleA(NULL), (LPCDLGTEMPLATEA)tpl, bi->hwndOwner, (DLGPROC)dlg50, (LPARAM)st);
    else rc = DialogBoxIndirectParamW(GetModuleHandleA(NULL), (LPCDLGTEMPLATEW)tpl, bi->hwndOwner, (DLGPROC)dlg50, (LPARAM)st);
    if (rc == -1) rexsh_trace("SHBrowseForFolder: dialog not created", "", GetLastError(), 0);
    if (rc == IDOK) r = st->result;
    else if (st->result) rex_CoTaskMemFree(st->result);
    if (r) bi->iImage = 0;
    HeapFree(GetProcessHeap(), 0, tpl);
    HeapFree(GetProcessHeap(), 0, st);
    return r;
}
/* a button for new folders, a box for the name: SHELL32 5.0 (Windows 2000, ME) */
static int newstyle50(const B50_INFOW *bi)
{
    typedef struct { DWORD cb, major, minor, build, platform; } DV; typedef HRESULT (WINAPI *PV)(DV *);
    static int old = -1;
    if (old < 0) { PV f = (PV)SH50("DllGetVersion"); DV v; memset(&v, 0, sizeof v); v.cb = sizeof v; old = !(f && f(&v) == S_OK && v.major >= 5); }
    return old && bi && (bi->ulFlags & (B50_NEWSTYLE | B50_EDIT)) != 0;
}
REXAPI BYTE *WINAPI rex_SHBrowseForFolderW(B50_INFOW *bi)
{
    typedef BYTE *(WINAPI *P)(B50_INFOW *);
    P h = (P)SH50("SHBrowseForFolderW");
    if (h && !is9x50() && !newstyle50(bi)) return h(bi);
    return browse50(bi, 0);
}
REXAPI BYTE *WINAPI rex_SHBrowseForFolderA(B50_INFOA *bi)
{
    typedef BYTE *(WINAPI *P)(B50_INFOA *);
    P h = (P)SH50("SHBrowseForFolderA");
    if (h && !newstyle50((const B50_INFOW *)bi)) return h(bi);
    return browse50((B50_INFOW *)bi, 1);               /* same layout; strings converted where used */
}

/* ======================================================================== */
/*  ShellExecuteExA                                                         */
/* ======================================================================== */
typedef struct {
    DWORD cbSize; ULONG fMask; HWND hwnd; LPCSTR lpVerb, lpFile, lpParameters, lpDirectory;
    int nShow; HINSTANCE hInstApp; void *lpIDList; LPCSTR lpClass; HKEY hkeyClass; DWORD dwHotKey;
    HANDLE hIcon; HANDLE hProcess;
} E50_SEIA;
typedef struct {
    DWORD cbSize; ULONG fMask; HWND hwnd; LPCWSTR lpVerb, lpFile, lpParameters, lpDirectory;
    int nShow; HINSTANCE hInstApp; void *lpIDList; LPCWSTR lpClass; HKEY hkeyClass; DWORD dwHotKey;
    HANDLE hIcon; HANDLE hProcess;
} E50_SEIW;
REXAPI BOOL WINAPI rex_ShellExecuteExW(E50_SEIW *e);  /* shimapi11.c */
REXAPI BOOL WINAPI rex_ShellExecuteExA(E50_SEIA *e)
{
    typedef BOOL (WINAPI *P)(E50_SEIA *);
    P h = (P)SH50("ShellExecuteExA");
    E50_SEIW w; WCHAR *buf; BOOL r;
    if (h) return h(e);
    if (!e) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    buf = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, 5 * 1024 * sizeof(WCHAR));
    if (!buf) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    memset(&w, 0, sizeof w);
    w.cbSize = sizeof w; w.fMask = e->fMask; w.hwnd = e->hwnd; w.nShow = e->nShow;
    w.lpIDList = e->lpIDList; w.hkeyClass = e->hkeyClass; w.dwHotKey = e->dwHotKey; w.hIcon = e->hIcon;
    if (e->lpVerb) { a2w50(e->lpVerb, buf, 64); w.lpVerb = buf; }
    if (e->lpFile) { a2w50(e->lpFile, buf + 64, 1024); w.lpFile = buf + 64; }
    if (e->lpParameters) { a2w50(e->lpParameters, buf + 1088, 2048); w.lpParameters = buf + 1088; }
    if (e->lpDirectory) { a2w50(e->lpDirectory, buf + 3136, MAX_PATH); w.lpDirectory = buf + 3136; }
    if (e->lpClass && (e->fMask & 1 /* SEE_MASK_CLASSNAME */)) { a2w50(e->lpClass, buf + 3500, 256); w.lpClass = buf + 3500; }
    r = rex_ShellExecuteExW(&w);
    e->hInstApp = w.hInstApp; e->hProcess = w.hProcess;
    HeapFree(GetProcessHeap(), 0, buf);
    return r;
}
