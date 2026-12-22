/*
 * shimapi16.c - REXSHIM batch 16: COM classes of newer Windows versions
 * by ages2001
 *
 * Programs built for Windows Vista / 7 create a few shell COM objects with
 * CoCreateInstance that older systems have no class for.  The call does not
 * fail at load time (CoCreateInstance itself is there), it fails at run time
 * with REGDB_E_CLASSNOTREG - and the program loses the feature, or stops:
 * Firefox 115 builds its URI fix-up service (address bar, command-line URLs)
 * on IApplicationAssociationRegistration.
 *
 * RexCoCreateInstance() makes the objects REX implements itself.  REXCORE's
 * CoCreateInstance calls it when the system's CoCreateInstance has no such
 * class; REXSHIM's own CoCreateInstance (hosts without OLE32) does the same.
 *
 *   CLSID_ApplicationAssociationRegistration  (Vista)
 *       IApplicationAssociationRegistration over HKEY_CLASSES_ROOT: the
 *       current default of a file extension (its ProgID) or URL protocol
 *       (a key with a "URL Protocol" value); nothing is ever "the default
 *       application" in the Vista sense and nothing can be set.
 *   CLSID_FileOpenDialog / CLSID_FileSaveDialog  (Vista)
 *       IFileOpenDialog / IFileSaveDialog shown as the host's classic common
 *       dialog (GetOpenFileName / GetSaveFileName), with IShellItem and
 *       IShellItemArray objects over plain paths for the folder and results.
 *       FOS_PICKFOLDERS: a save dialog with a placeholder name - the folder
 *       it is in when OK is pressed is the answer.
 *
 *   CLSID_TaskScheduler  (Vista)
 *       ITaskService of a system without Task Scheduler 2.0: connected, an
 *       empty root folder, nothing can be scheduled (see below).
 *
 * SHCreateItemFromParsingName (Vista) makes the same IShellItem.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);         /* shimapi25.c */

#define REXAPI
LPVOID WINAPI rex_CoTaskMemAlloc(SIZE_T n);                    /* shimapi11.c */
void WINAPI rex_CoTaskMemFree(LPVOID p);

#define RX_NOASSOC   ((HRESULT)0x80070483L)   /* HRESULT_FROM_WIN32(ERROR_NO_ASSOCIATION) */
#define RX_NOCLASS   ((HRESULT)0x80040154L)   /* REGDB_E_CLASSNOTREG */
#define RX_NOIFACE   ((HRESULT)0x80004002L)   /* E_NOINTERFACE */
#define RX_NOTIMPL   ((HRESULT)0x80004001L)
#define RX_POINTER   ((HRESULT)0x80004003L)
#define RX_INVALID   ((HRESULT)0x80070057L)
#define RX_OOM       ((HRESULT)0x8007000EL)

static const GUID RX_IID_IUnknown = { 0x00000000, 0x0000, 0x0000, { 0xC0,0,0,0,0,0,0,0x46 } };
static int guid_eq(const GUID *a, const GUID *b) { return memcmp(a, b, sizeof(GUID)) == 0; }
static int wl16(LPCWSTR s) { int n = 0; if (s) while (s[n]) n++; return n; }

static LPWSTR dup_aw(const char *a)
{
    int n = lstrlenA(a) + 1, i;
    LPWSTR w = (LPWSTR)rex_CoTaskMemAlloc(n * sizeof(WCHAR));
    if (w) for (i = 0; i < n; i++) w[i] = (WCHAR)(unsigned char)a[i];
    return w;
}
/* registry names are ASCII here: a narrow copy, '?' for anything else */
static void narrow(LPCWSTR w, char *a, int cb)
{
    int i;
    for (i = 0; i < cb - 1 && w && w[i]; i++) a[i] = (w[i] < 0x80) ? (char)w[i] : '?';
    a[i] = 0;
}

/* ======================================================================== */
/*  IApplicationAssociationRegistration                                     */
/* ======================================================================== */
static const GUID RX_CLSID_AppAssoc = { 0x591209c7, 0x767b, 0x42b2, { 0x9f,0xba,0x44,0xee,0x46,0x15,0xf2,0xc7 } };
static const GUID RX_IID_AppAssoc   = { 0x4e530b0a, 0xe611, 0x4c77, { 0xa3,0xac,0x90,0x31,0xd0,0x22,0x28,0x1b } };

struct rx_aar;
typedef struct {
    HRESULT (WINAPI *QueryInterface)(struct rx_aar *, const GUID *, void **);
    ULONG   (WINAPI *AddRef)(struct rx_aar *);
    ULONG   (WINAPI *Release)(struct rx_aar *);
    HRESULT (WINAPI *QueryCurrentDefault)(struct rx_aar *, LPCWSTR, int, int, LPWSTR *);
    HRESULT (WINAPI *QueryAppIsDefault)(struct rx_aar *, LPCWSTR, int, int, LPCWSTR, BOOL *);
    HRESULT (WINAPI *QueryAppIsDefaultAll)(struct rx_aar *, int, LPCWSTR, BOOL *);
    HRESULT (WINAPI *SetAppAsDefault)(struct rx_aar *, LPCWSTR, LPCWSTR, int);
    HRESULT (WINAPI *SetAppAsDefaultAll)(struct rx_aar *, LPCWSTR);
    HRESULT (WINAPI *ClearUserAssociations)(struct rx_aar *);
} rx_aar_vtbl;
typedef struct rx_aar { const rx_aar_vtbl *v; LONG ref; } rx_aar;

static HRESULT WINAPI aar_QI(rx_aar *t, const GUID *iid, void **out)
{
    if (!out) return RX_POINTER;
    if (iid && (guid_eq(iid, &RX_IID_IUnknown) || guid_eq(iid, &RX_IID_AppAssoc))) {
        InterlockedIncrement(&t->ref); *out = t; return S_OK;
    }
    *out = NULL;
    return RX_NOIFACE;
}
static ULONG WINAPI aar_AddRef(rx_aar *t) { return (ULONG)InterlockedIncrement(&t->ref); }
static ULONG WINAPI aar_Release(rx_aar *t)
{
    LONG r = InterlockedDecrement(&t->ref);
    if (r == 0) HeapFree(GetProcessHeap(), 0, t);
    return (ULONG)r;
}
static HRESULT WINAPI aar_QueryCurrentDefault(rx_aar *t, LPCWSTR q, int type, int level, LPWSTR *out)
{
    char key[128], val[260]; HKEY k; LONG cb; DWORD ty, n;
    (void)t; (void)level;
    if (!out) return RX_POINTER;
    *out = NULL;
    if (!q || !q[0] || wl16(q) >= (int)sizeof key) return RX_INVALID;
    narrow(q, key, sizeof key);
    if (type == 0) {                          /* AT_FILEEXTENSION: ".ext" -> ProgID */
        cb = sizeof val; val[0] = 0;
        if (key[0] != '.' || RegQueryValueA(HKEY_CLASSES_ROOT, key, val, &cb) != ERROR_SUCCESS || !val[0])
            return RX_NOASSOC;
    } else if (type == 1) {                   /* AT_URLPROTOCOL: a key with "URL Protocol" */
        if (RegOpenKeyA(HKEY_CLASSES_ROOT, key, &k) != ERROR_SUCCESS) return RX_NOASSOC;
        n = 0; ty = 0;
        cb = RegQueryValueExA(k, "URL Protocol", NULL, &ty, NULL, &n);
        RegCloseKey(k);
        if (cb != ERROR_SUCCESS && cb != ERROR_MORE_DATA) return RX_NOASSOC;
        lstrcpyA(val, key);
    } else return RX_NOASSOC;                 /* Start-menu clients, MIME types */
    *out = dup_aw(val);
    return *out ? S_OK : RX_OOM;
}
static HRESULT WINAPI aar_QueryAppIsDefault(rx_aar *t, LPCWSTR q, int type, int level, LPCWSTR app, BOOL *is)
{ (void)t; (void)q; (void)type; (void)level; (void)app; if (!is) return RX_POINTER; *is = FALSE; return S_OK; }
static HRESULT WINAPI aar_QueryAppIsDefaultAll(rx_aar *t, int level, LPCWSTR app, BOOL *is)
{ (void)t; (void)level; (void)app; if (!is) return RX_POINTER; *is = FALSE; return S_OK; }
static HRESULT WINAPI aar_SetAppAsDefault(rx_aar *t, LPCWSTR app, LPCWSTR set, int type)
{ (void)t; (void)app; (void)set; (void)type; return RX_NOTIMPL; }
static HRESULT WINAPI aar_SetAppAsDefaultAll(rx_aar *t, LPCWSTR app) { (void)t; (void)app; return RX_NOTIMPL; }
static HRESULT WINAPI aar_Clear(rx_aar *t) { (void)t; return S_OK; }
static const rx_aar_vtbl g_aar_vtbl = {
    aar_QI, aar_AddRef, aar_Release, aar_QueryCurrentDefault, aar_QueryAppIsDefault,
    aar_QueryAppIsDefaultAll, aar_SetAppAsDefault, aar_SetAppAsDefaultAll, aar_Clear
};
static HRESULT make_aar(const GUID *iid, void **out)
{
    rx_aar *t = (rx_aar *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *t);
    HRESULT hr;
    if (!t) return RX_OOM;
    t->v = &g_aar_vtbl; t->ref = 1;
    hr = aar_QI(t, iid, out);
    aar_Release(t);
    return hr;
}

/* ======================================================================== */
/*  IShellItem / IShellItemArray over plain paths                           */
/* ======================================================================== */
static const GUID RX_IID_IShellItem      = { 0x43826d1e, 0xe718, 0x42ee, { 0xbc,0x55,0xa1,0xe2,0x61,0xc3,0x7b,0xfe } };
static const GUID RX_IID_IShellItemArray = { 0xb63ea76d, 0x1f85, 0x456f, { 0xa1,0x9c,0x48,0x15,0x9e,0xfa,0x85,0x8b } };

static LPWSTR hdup(LPCWSTR s)
{
    int n = wl16(s) + 1;
    LPWSTR d = (LPWSTR)HeapAlloc(GetProcessHeap(), 0, n * sizeof(WCHAR));
    if (d) memcpy(d, s ? s : L"", n * sizeof(WCHAR));
    if (d && !s) d[0] = 0;
    return d;
}
static LPWSTR cdup(LPCWSTR s)
{
    int n = wl16(s) + 1;
    LPWSTR d = (LPWSTR)rex_CoTaskMemAlloc(n * sizeof(WCHAR));
    if (d) { if (s) memcpy(d, s, n * sizeof(WCHAR)); else d[0] = 0; }
    return d;
}
static LPCWSTR leaf16(LPCWSTR p)
{
    LPCWSTR l = p;
    for (; p && *p; p++) if ((*p == '\\' || *p == '/') && p[1]) l = p + 1;
    return l;
}

typedef struct rx_item { void *const *v; LONG ref; LPWSTR path; } rx_item;
static HRESULT WINAPI it_QI(rx_item *t, const GUID *iid, void **out)
{
    if (!out) return RX_POINTER;
    if (iid && (guid_eq(iid, &RX_IID_IUnknown) || guid_eq(iid, &RX_IID_IShellItem))) {
        InterlockedIncrement(&t->ref); *out = t; return S_OK;
    }
    *out = NULL; return RX_NOIFACE;
}
static ULONG WINAPI it_AddRef(rx_item *t) { return (ULONG)InterlockedIncrement(&t->ref); }
static ULONG WINAPI it_Release(rx_item *t)
{
    LONG r = InterlockedDecrement(&t->ref);
    if (r == 0) { HeapFree(GetProcessHeap(), 0, t->path); HeapFree(GetProcessHeap(), 0, t); }
    return (ULONG)r;
}
static HRESULT WINAPI it_Bind(rx_item *t, void *bc, const GUID *bhid, const GUID *iid, void **out)
{ (void)t; (void)bc; (void)bhid; (void)iid; if (out) *out = NULL; return RX_NOTIMPL; }
static rx_item *item_new(LPCWSTR path);
static HRESULT WINAPI it_GetParent(rx_item *t, rx_item **out)
{
    LPWSTR p; int n; rx_item *r;
    if (!out) return RX_POINTER;
    *out = NULL;
    p = hdup(t->path);
    if (!p) return RX_OOM;
    n = (int)(leaf16(p) - p);
    if (n <= 0) { HeapFree(GetProcessHeap(), 0, p); return (HRESULT)0x80004005L; }
    if (n > 3) n--;                             /* keep "C:\" whole */
    p[n] = 0;
    r = item_new(p);
    HeapFree(GetProcessHeap(), 0, p);
    if (!r) return RX_OOM;
    *out = r;
    return S_OK;
}
static HRESULT WINAPI it_GetDisplayName(rx_item *t, DWORD sigdn, LPWSTR *out)
{
    if (!out) return RX_POINTER;
    /* SIGDN_NORMALDISPLAY / PARENTRELATIVE*: the last component; else the path */
    if (sigdn == 0 || sigdn == 0x80018001UL || sigdn == 0x80031001UL || sigdn == 0x8007c001UL)
        *out = cdup(leaf16(t->path));
    else
        *out = cdup(t->path);
    return *out ? S_OK : RX_OOM;
}
static HRESULT WINAPI it_GetAttributes(rx_item *t, DWORD mask, DWORD *out)
{
    DWORD a = GetFileAttributesW(t->path), r = 0x40000000UL;       /* SFGAO_FILESYSTEM */
    if (!out) return RX_POINTER;
    if (a != 0xFFFFFFFFUL && (a & FILE_ATTRIBUTE_DIRECTORY)) r |= 0x20000000UL;   /* SFGAO_FOLDER */
    *out = r & mask;
    return S_OK;
}
static HRESULT WINAPI it_Compare(rx_item *t, rx_item *o, DWORD hint, int *order)
{
    HRESULT hr; LPWSTR op = NULL;
    (void)hint;
    if (!o || !order) return RX_POINTER;
    hr = ((HRESULT (WINAPI *)(void *, DWORD, LPWSTR *))o->v[5])(o, 0x80058000UL, &op);
    if (hr < 0 || !op) return (HRESULT)0x80004005L;
    *order = lstrcmpiW(t->path, op);
    rex_CoTaskMemFree(op);
    return *order ? S_FALSE : S_OK;
}
static void *const g_item_vtbl[] = {
    (void *)it_QI, (void *)it_AddRef, (void *)it_Release, (void *)it_Bind, (void *)it_GetParent,
    (void *)it_GetDisplayName, (void *)it_GetAttributes, (void *)it_Compare
};
static rx_item *item_new(LPCWSTR path)
{
    rx_item *t = (rx_item *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *t);
    if (!t) return NULL;
    t->v = g_item_vtbl; t->ref = 1; t->path = hdup(path);
    if (!t->path) { HeapFree(GetProcessHeap(), 0, t); return NULL; }
    return t;
}
/* the file-system path of any IShellItem (ours directly, a foreign one by asking) */
static LPWSTR item_path(void *item)
{
    rx_item *t = (rx_item *)item; LPWSTR p = NULL, r;
    if (!t) return NULL;
    if (t->v == g_item_vtbl) return hdup(t->path);
    if (((HRESULT (WINAPI *)(void *, DWORD, LPWSTR *))t->v[5])(t, 0x80058000UL, &p) < 0 || !p) return NULL;
    r = hdup(p);
    rex_CoTaskMemFree(p);
    return r;
}

typedef struct rx_arr { void *const *v; LONG ref; DWORD n; rx_item **it; } rx_arr;
static HRESULT WINAPI ar_QI(rx_arr *t, const GUID *iid, void **out)
{
    if (!out) return RX_POINTER;
    if (iid && (guid_eq(iid, &RX_IID_IUnknown) || guid_eq(iid, &RX_IID_IShellItemArray))) {
        InterlockedIncrement(&t->ref); *out = t; return S_OK;
    }
    *out = NULL; return RX_NOIFACE;
}
static ULONG WINAPI ar_AddRef(rx_arr *t) { return (ULONG)InterlockedIncrement(&t->ref); }
static ULONG WINAPI ar_Release(rx_arr *t)
{
    LONG r = InterlockedDecrement(&t->ref); DWORD i;
    if (r == 0) {
        for (i = 0; i < t->n; i++) if (t->it[i]) it_Release(t->it[i]);
        HeapFree(GetProcessHeap(), 0, t->it); HeapFree(GetProcessHeap(), 0, t);
    }
    return (ULONG)r;
}
static HRESULT WINAPI ar_NotImpl4(rx_arr *t, void *a, const GUID *b, const GUID *c, void **out)
{ (void)t; (void)a; (void)b; (void)c; if (out) *out = NULL; return RX_NOTIMPL; }
static HRESULT WINAPI ar_NotImpl3(rx_arr *t, DWORD a, const GUID *c, void **out)
{ (void)t; (void)a; (void)c; if (out) *out = NULL; return RX_NOTIMPL; }
static HRESULT WINAPI ar_GetAttributes(rx_arr *t, DWORD flags, DWORD mask, DWORD *out)
{ (void)t; (void)flags; if (!out) return RX_POINTER; *out = 0x40000000UL & mask; return S_OK; }
static HRESULT WINAPI ar_GetCount(rx_arr *t, DWORD *n) { if (!n) return RX_POINTER; *n = t->n; return S_OK; }
static HRESULT WINAPI ar_GetItemAt(rx_arr *t, DWORD i, rx_item **out)
{
    if (!out) return RX_POINTER;
    *out = NULL;
    if (i >= t->n) return RX_INVALID;
    it_AddRef(t->it[i]); *out = t->it[i];
    return S_OK;
}
static HRESULT WINAPI ar_Enum(rx_arr *t, void **out) { (void)t; if (out) *out = NULL; return RX_NOTIMPL; }
static void *const g_arr_vtbl[] = {
    (void *)ar_QI, (void *)ar_AddRef, (void *)ar_Release, (void *)ar_NotImpl4, (void *)ar_NotImpl3,
    (void *)ar_NotImpl3, (void *)ar_GetAttributes, (void *)ar_GetCount, (void *)ar_GetItemAt, (void *)ar_Enum
};

/* SHCreateItemFromParsingName for hosts without it (before Vista) */
REXAPI HRESULT WINAPI rex_SHCreateItemFromParsingName(LPCWSTR path, void *bc, const GUID *iid, void **out)
{
    typedef HRESULT (WINAPI *P)(LPCWSTR, void *, const GUID *, void **);
    HMODULE sh = GetModuleHandleA("SHELL32.DLL");
    P h = sh ? (P)GetProcAddress(sh, "SHCreateItemFromParsingName") : NULL;
    rx_item *t; HRESULT hr;
    if (h) return h(path, bc, iid, out);
    if (!out) return RX_POINTER;
    *out = NULL;
    if (!path || !path[0] || !iid) return RX_INVALID;
    t = item_new(path);
    if (!t) return RX_OOM;
    hr = it_QI(t, iid, out);
    it_Release(t);
    return hr;
}

/* ======================================================================== */
/*  IFileOpenDialog / IFileSaveDialog over GetOpenFileName / GetSaveFileName */
/*                                                                          */
/*  The Vista "common item dialog".  Programs that use it exclusively       */
/*  (Firefox 115: File > Open, Save As, uploads, choosing a download        */
/*  folder) get the classic common dialog of the host instead.              */
/* ======================================================================== */
static const GUID RX_CLSID_FileOpen = { 0xdc1c5a9c, 0xe88a, 0x4dde, { 0xa5,0xa1,0x60,0xf8,0x2a,0x20,0xae,0xf7 } };
static const GUID RX_CLSID_FileSave = { 0xc0b4e2f3, 0xba21, 0x4773, { 0x8d,0xba,0x33,0x5e,0xc9,0x46,0xeb,0x8b } };
static const GUID RX_IID_IModalWindow    = { 0xb4db1657, 0x70d7, 0x485e, { 0x8e,0x3e,0x6f,0xcb,0x5a,0x5c,0x18,0x02 } };
static const GUID RX_IID_IFileDialog     = { 0x42f85136, 0xdb7e, 0x439c, { 0x85,0xf1,0xe4,0x07,0x5d,0x13,0x5f,0xc8 } };
static const GUID RX_IID_IFileOpenDialog = { 0xd57c7288, 0xd4ad, 0x4768, { 0xbe,0x02,0x9d,0x96,0x95,0x32,0xd9,0x60 } };
static const GUID RX_IID_IFileSaveDialog = { 0x84bccd23, 0x5fde, 0x4cdb, { 0xae,0xa4,0xaf,0x64,0xb8,0x3d,0x78,0xab } };

#define RX_FBUF 16384
typedef struct { LPCWSTR name, spec; } RX_FILTERSPEC;
typedef struct rx_fd {
    void *const *v; LONG ref; int save;
    DWORD opts; UINT typeidx;
    LPWSTR filter; int filterlen;              /* "name\0spec\0...\0\0" */
    LPWSTR folder, name, title, defext;
    rx_arr *res;
} rx_fd;

static void set_str(LPWSTR *d, LPCWSTR s)
{
    if (*d) HeapFree(GetProcessHeap(), 0, *d);
    *d = (s && s[0]) ? hdup(s) : NULL;
}
static HRESULT WINAPI fd_QI(rx_fd *t, const GUID *iid, void **out)
{
    if (!out) return RX_POINTER;
    if (iid && (guid_eq(iid, &RX_IID_IUnknown) || guid_eq(iid, &RX_IID_IModalWindow) ||
                guid_eq(iid, &RX_IID_IFileDialog) ||
                guid_eq(iid, t->save ? &RX_IID_IFileSaveDialog : &RX_IID_IFileOpenDialog))) {
        InterlockedIncrement(&t->ref); *out = t; return S_OK;
    }
    *out = NULL; return RX_NOIFACE;
}
static ULONG WINAPI fd_AddRef(rx_fd *t) { return (ULONG)InterlockedIncrement(&t->ref); }
static ULONG WINAPI fd_Release(rx_fd *t)
{
    LONG r = InterlockedDecrement(&t->ref);
    if (r == 0) {
        HANDLE h = GetProcessHeap();
        if (t->res) ar_Release(t->res);
        if (t->filter) HeapFree(h, 0, t->filter);
        if (t->folder) HeapFree(h, 0, t->folder);
        if (t->name) HeapFree(h, 0, t->name);
        if (t->title) HeapFree(h, 0, t->title);
        if (t->defext) HeapFree(h, 0, t->defext);
        HeapFree(h, 0, t);
    }
    return (ULONG)r;
}
static void wtoa16(LPCWSTR w, int wn, char *a, int an)
{
    /* wn < 0: NUL-terminated; else exactly wn characters (embedded NULs kept) */
    int n = WideCharToMultiByte(CP_ACP, 0, w ? w : L"", wn, a, an, NULL, NULL);
    if (n <= 0 && an > 0) a[0] = 0;
    if (wn >= 0 && n < an) a[n] = 0;
}
static rx_arr *arr_from(LPCWSTR buf, int multi)
{
    /* buf: one path, or (Explorer multi-select) dir\0name\0name\0\0 */
    rx_arr *a = (rx_arr *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *a);
    LPCWSTR p; DWORD n = 0, i = 0; int dl = wl16(buf);
    if (!a) return NULL;
    a->v = g_arr_vtbl; a->ref = 1;
    if (multi && buf[dl + 1]) { for (p = buf + dl + 1; *p; p += wl16(p) + 1) n++; }
    else { multi = 0; n = 1; }
    a->it = (rx_item **)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n * sizeof *a->it);
    if (!a->it) { HeapFree(GetProcessHeap(), 0, a); return NULL; }
    if (!multi) { a->it[0] = item_new(buf); a->n = a->it[0] ? 1 : 0; return a; }
    for (p = buf + dl + 1; *p && i < n; p += wl16(p) + 1) {
        WCHAR full[MAX_PATH * 2]; int k = dl;
        if (dl + wl16(p) + 2 >= (int)(sizeof full / sizeof full[0])) continue;
        memcpy(full, buf, dl * sizeof(WCHAR));
        if (k && full[k - 1] != '\\') full[k++] = '\\';
        lstrcpyW(full + k, p);
        a->it[i] = item_new(full);
        if (a->it[i]) i++;
    }
    a->n = i;
    return a;
}
static HRESULT WINAPI fd_Show(rx_fd *t, HWND owner)
{
    typedef BOOL (WINAPI *PW)(void *);
    HMODULE cd = GetModuleHandleA("COMDLG32.DLL");
    int is9x = (GetVersion() & 0x80000000UL) != 0, nt3 = !is9x && LOBYTE(LOWORD(GetVersion())) < 4;
    int folders = (t->opts & 0x20) != 0, multi = (t->opts & 0x200) && !t->save && !nt3 && !folders;
    DWORD fl = 0x00000004UL | 0x00000008UL;            /* OFN_HIDEREADONLY | OFN_NOCHANGEDIR */
    WCHAR *wbuf; BOOL ok; HRESULT hr = S_OK;
    if (!cd) cd = LoadLibraryA("COMDLG32.DLL");
    if (!cd) return RX_NOTIMPL;
    if (t->res) { ar_Release(t->res); t->res = NULL; }
    wbuf = (WCHAR *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, RX_FBUF * sizeof(WCHAR));
    if (!wbuf) return RX_OOM;
    if (!nt3) fl |= 0x00080000UL;                       /* OFN_EXPLORER (95 / NT 4.0 and later) */
    if (multi) fl |= 0x00000200UL;
    if (t->opts & 0x2) fl |= 0x00000002UL;              /* overwrite prompt */
    if (t->opts & 0x800) fl |= 0x00000800UL;            /* path must exist */
    if ((t->opts & 0x1000) && !folders) fl |= 0x00001000UL;   /* file must exist */
    if (t->opts & 0x2000) fl |= 0x00002000UL;           /* create prompt */
    if (t->opts & 0x100000UL) fl |= 0x00100000UL;       /* no dereference links */
    if (folders) {
        /* no folder picker in the classic dialog: a save dialog whose file
         * name is a placeholder - the folder shown when OK is pressed is it */
        lstrcpyW(wbuf, L"(folder)");
        fl |= 0x00000100UL;                             /* OFN_NOVALIDATE */
    } else if (t->name && wl16(t->name) < RX_FBUF - 1) lstrcpyW(wbuf, t->name);

    if (!is9x) {
        OPENFILENAMEW o;
        PW f = (PW)GetProcAddress(cd, (t->save || folders) ? "GetSaveFileNameW" : "GetOpenFileNameW");
        if (!f) { HeapFree(GetProcessHeap(), 0, wbuf); return RX_NOTIMPL; }
        memset(&o, 0, sizeof o);
        o.lStructSize = 76;                             /* the NT 3.1 / 95 size, accepted everywhere */
        o.hwndOwner = owner; o.lpstrFilter = folders ? NULL : t->filter; o.nFilterIndex = t->typeidx;
        o.lpstrFile = wbuf; o.nMaxFile = RX_FBUF; o.lpstrInitialDir = t->folder;
        o.lpstrTitle = t->title; o.lpstrDefExt = folders ? NULL : t->defext; o.Flags = fl;
        ok = f(&o);
        if (ok) t->typeidx = o.nFilterIndex;
    } else {
        typedef BOOL (WINAPI *PA)(void *);
        OPENFILENAMEA o; char *abuf, *afil = NULL, dir[MAX_PATH], tit[256], ext[32];
        PA f = (PA)GetProcAddress(cd, (t->save || folders) ? "GetSaveFileNameA" : "GetOpenFileNameA");
        abuf = (char *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, RX_FBUF);
        if (!f || !abuf) { if (abuf) HeapFree(GetProcessHeap(), 0, abuf); HeapFree(GetProcessHeap(), 0, wbuf); return RX_NOTIMPL; }
        wtoa16(wbuf, -1, abuf, RX_FBUF);
        if (t->filter && !folders) {
            afil = (char *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, t->filterlen * 2 + 2);
            if (afil) wtoa16(t->filter, t->filterlen, afil, t->filterlen * 2 + 1);
        }
        memset(&o, 0, sizeof o);
        o.lStructSize = 76; o.hwndOwner = owner; o.lpstrFilter = afil; o.nFilterIndex = t->typeidx;
        o.lpstrFile = abuf; o.nMaxFile = RX_FBUF; o.Flags = fl;
        if (t->folder) { wtoa16(t->folder, -1, dir, sizeof dir); o.lpstrInitialDir = dir; }
        if (t->title) { wtoa16(t->title, -1, tit, sizeof tit); o.lpstrTitle = tit; }
        if (t->defext && !folders) { wtoa16(t->defext, -1, ext, sizeof ext); o.lpstrDefExt = ext; }
        ok = f(&o);
        if (ok) {
            int n = 0;
            t->typeidx = o.nFilterIndex;
            if (multi) { while (n < RX_FBUF - 2 && (abuf[n] || abuf[n + 1])) n++; n += 2; } else n = lstrlenA(abuf) + 1;
            memset(wbuf, 0, RX_FBUF * sizeof(WCHAR));
            MultiByteToWideChar(CP_ACP, 0, abuf, n, wbuf, RX_FBUF - 2);
        }
        if (afil) HeapFree(GetProcessHeap(), 0, afil);
        HeapFree(GetProcessHeap(), 0, abuf);
    }
    if (!ok) {
        typedef DWORD (WINAPI *PE)(void); PE er = (PE)GetProcAddress(cd, "CommDlgExtendedError"); DWORD e = er ? er() : 0;
        if (e) rexsh_trace("the file dialog did not come up (CommDlgExtendedError)", "", e, GetLastError());
        hr = (HRESULT)0x800704C7L;                      /* HRESULT_FROM_WIN32(ERROR_CANCELLED) */
    }
    else {
        if (folders) {                                  /* drop the placeholder name */
            int n = (int)(leaf16(wbuf) - wbuf);
            if (n > 3) n--;
            if (n > 0) wbuf[n] = 0;
        }
        t->res = arr_from(wbuf, multi);
        if (!t->res || !t->res->n) hr = RX_OOM;
    }
    HeapFree(GetProcessHeap(), 0, wbuf);
    return hr;
}
static HRESULT WINAPI fd_SetFileTypes(rx_fd *t, UINT n, const RX_FILTERSPEC *fs)
{
    UINT i; int len = 1; LPWSTR b, p;
    if (n && !fs) return RX_POINTER;
    for (i = 0; i < n; i++) len += wl16(fs[i].name) + 1 + wl16(fs[i].spec) + 1;
    b = (LPWSTR)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (len + 1) * sizeof(WCHAR));
    if (!b) return RX_OOM;
    for (p = b, i = 0; i < n; i++) {
        int a = wl16(fs[i].name), c = wl16(fs[i].spec);
        if (a) memcpy(p, fs[i].name, a * sizeof(WCHAR));
        p += a + 1;
        if (c) memcpy(p, fs[i].spec, c * sizeof(WCHAR));
        p += c + 1;
    }
    if (t->filter) HeapFree(GetProcessHeap(), 0, t->filter);
    t->filter = n ? b : NULL; t->filterlen = len;
    if (!n) HeapFree(GetProcessHeap(), 0, b);
    if (!t->typeidx && n) t->typeidx = 1;
    return S_OK;
}
static HRESULT WINAPI fd_SetFileTypeIndex(rx_fd *t, UINT i) { t->typeidx = i; return S_OK; }
static HRESULT WINAPI fd_GetFileTypeIndex(rx_fd *t, UINT *i) { if (!i) return RX_POINTER; *i = t->typeidx; return S_OK; }
static HRESULT WINAPI fd_Advise(rx_fd *t, void *ev, DWORD *cookie) { (void)t; (void)ev; if (cookie) *cookie = 1; return S_OK; }
static HRESULT WINAPI fd_Unadvise(rx_fd *t, DWORD cookie) { (void)t; (void)cookie; return S_OK; }
static HRESULT WINAPI fd_SetOptions(rx_fd *t, DWORD o) { t->opts = o; return S_OK; }
static HRESULT WINAPI fd_GetOptions(rx_fd *t, DWORD *o) { if (!o) return RX_POINTER; *o = t->opts; return S_OK; }
static HRESULT WINAPI fd_SetFolder(rx_fd *t, void *item)
{
    LPWSTR p = item_path(item);
    if (!p) return RX_INVALID;
    if (t->folder) HeapFree(GetProcessHeap(), 0, t->folder);
    t->folder = p;
    return S_OK;
}
static HRESULT WINAPI fd_SetDefaultFolder(rx_fd *t, void *item) { return t->folder ? S_OK : fd_SetFolder(t, item); }
static HRESULT WINAPI fd_GetFolder(rx_fd *t, rx_item **out)
{
    WCHAR cur[MAX_PATH];
    if (!out) return RX_POINTER;
    if (!t->folder) { cur[0] = 0; GetCurrentDirectoryW(MAX_PATH, cur); }
    *out = item_new(t->folder ? t->folder : cur);
    return *out ? S_OK : RX_OOM;
}
static HRESULT WINAPI fd_GetCurrentSelection(rx_fd *t, rx_item **out) { (void)t; if (out) *out = NULL; return (HRESULT)0x80004005L; }
static HRESULT WINAPI fd_SetFileName(rx_fd *t, LPCWSTR s) { set_str(&t->name, s); return S_OK; }
static HRESULT WINAPI fd_GetFileName(rx_fd *t, LPWSTR *out)
{
    if (!out) return RX_POINTER;
    if (t->res && t->res->n) *out = cdup(leaf16(t->res->it[0]->path));
    else *out = cdup(t->name);
    return *out ? S_OK : RX_OOM;
}
static HRESULT WINAPI fd_SetTitle(rx_fd *t, LPCWSTR s) { set_str(&t->title, s); return S_OK; }
static HRESULT WINAPI fd_SetLabel(rx_fd *t, LPCWSTR s) { (void)t; (void)s; return S_OK; }
static HRESULT WINAPI fd_GetResult(rx_fd *t, rx_item **out)
{
    if (!out) return RX_POINTER;
    *out = NULL;
    if (!t->res || !t->res->n) return (HRESULT)0x8000FFFFL;         /* E_UNEXPECTED */
    it_AddRef(t->res->it[0]); *out = t->res->it[0];
    return S_OK;
}
static HRESULT WINAPI fd_AddPlace(rx_fd *t, void *item, int where) { (void)t; (void)item; (void)where; return S_OK; }
static HRESULT WINAPI fd_SetDefaultExtension(rx_fd *t, LPCWSTR s) { set_str(&t->defext, s); return S_OK; }
static HRESULT WINAPI fd_Close(rx_fd *t, HRESULT hr) { (void)t; (void)hr; return RX_NOTIMPL; }
static HRESULT WINAPI fd_SetClientGuid(rx_fd *t, const GUID *g) { (void)t; (void)g; return S_OK; }
static HRESULT WINAPI fd_ClearClientData(rx_fd *t) { (void)t; return S_OK; }
static HRESULT WINAPI fd_SetFilter(rx_fd *t, void *f) { (void)t; (void)f; return S_OK; }
/* IFileOpenDialog */
static HRESULT WINAPI fd_GetResults(rx_fd *t, rx_arr **out)
{
    if (!out) return RX_POINTER;
    *out = NULL;
    if (!t->res) return (HRESULT)0x8000FFFFL;
    ar_AddRef(t->res); *out = t->res;
    return S_OK;
}
static HRESULT WINAPI fd_GetSelectedItems(rx_fd *t, rx_arr **out) { return fd_GetResults(t, out); }
/* IFileSaveDialog */
static HRESULT WINAPI fd_SetSaveAsItem(rx_fd *t, void *item)
{
    LPWSTR p = item_path(item); LPCWSTR l; int n;
    if (!p) return RX_INVALID;
    l = leaf16(p);
    set_str(&t->name, l);
    n = (int)(l - p);
    if (n > 3) n--;
    if (n > 0) { p[n] = 0; if (t->folder) HeapFree(GetProcessHeap(), 0, t->folder); t->folder = p; }
    else HeapFree(GetProcessHeap(), 0, p);
    return S_OK;
}
static HRESULT WINAPI fd_SetProperties(rx_fd *t, void *store) { (void)t; (void)store; return S_OK; }
static HRESULT WINAPI fd_SetCollectedProperties(rx_fd *t, void *list, BOOL more) { (void)t; (void)list; (void)more; return S_OK; }
static HRESULT WINAPI fd_GetProperties(rx_fd *t, void **store) { (void)t; if (store) *store = NULL; return RX_NOTIMPL; }
static HRESULT WINAPI fd_ApplyProperties(rx_fd *t, void *item, void *store, HWND w, void *sink)
{ (void)t; (void)item; (void)store; (void)w; (void)sink; return RX_NOTIMPL; }

#define RX_FD_COMMON \
    (void *)fd_QI, (void *)fd_AddRef, (void *)fd_Release, (void *)fd_Show, \
    (void *)fd_SetFileTypes, (void *)fd_SetFileTypeIndex, (void *)fd_GetFileTypeIndex, \
    (void *)fd_Advise, (void *)fd_Unadvise, (void *)fd_SetOptions, (void *)fd_GetOptions, \
    (void *)fd_SetDefaultFolder, (void *)fd_SetFolder, (void *)fd_GetFolder, (void *)fd_GetCurrentSelection, \
    (void *)fd_SetFileName, (void *)fd_GetFileName, (void *)fd_SetTitle, (void *)fd_SetLabel, (void *)fd_SetLabel, \
    (void *)fd_GetResult, (void *)fd_AddPlace, (void *)fd_SetDefaultExtension, (void *)fd_Close, \
    (void *)fd_SetClientGuid, (void *)fd_ClearClientData, (void *)fd_SetFilter
static void *const g_open_vtbl[] = { RX_FD_COMMON, (void *)fd_GetResults, (void *)fd_GetSelectedItems };
static void *const g_save_vtbl[] = { RX_FD_COMMON, (void *)fd_SetSaveAsItem, (void *)fd_SetProperties,
    (void *)fd_SetCollectedProperties, (void *)fd_GetProperties, (void *)fd_ApplyProperties };

static HRESULT filedlg_create(const GUID *clsid, const GUID *iid, void **out)
{
    rx_fd *t; HRESULT hr; int save;
    if (guid_eq(clsid, &RX_CLSID_FileOpen)) save = 0;
    else if (guid_eq(clsid, &RX_CLSID_FileSave)) save = 1;
    else return RX_NOCLASS;
    t = (rx_fd *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *t);
    if (!t) return RX_OOM;
    t->v = save ? g_save_vtbl : g_open_vtbl; t->ref = 1; t->save = save;
    t->opts = save ? (0x2 | 0x8 | 0x800 | 0x8000) : (0x800 | 0x1000 | 0x8);   /* the documented defaults */
    hr = fd_QI(t, iid, out);
    fd_Release(t);
    return hr;
}

/* ======================================================================== */
/*  CLSID_TaskScheduler (Task Scheduler 2.0, Vista)                         */
/* ======================================================================== */
/*
 * Systems before Vista have no Task Scheduler 2.0 (NT 3.x and Windows 9x none
 * at all).  ITaskService here is the scheduler of such a system as it is: it
 * connects, its root folder "\" exists and holds no task and no subfolder, a
 * folder or task asked for by name does not exist
 * (HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)), and anything that would create,
 * run or change a task is refused with SCHED_E_SERVICE_NOT_RUNNING - there is
 * no service that could run it.  Firefox asks whether its background-update
 * task exists at every start, and gets "no".
 */
static const GUID RX_CLSID_TaskSched = { 0x0f87369f, 0xa4e5, 0x4cfc, { 0xbd,0x3e,0x73,0xe6,0x15,0x45,0x72,0xdd } };
static const GUID RX_IID_ITaskService = { 0x2faba4c7, 0x4da9, 0x4013, { 0x96,0x97,0x20,0xcc,0x3f,0xd4,0x0f,0x85 } };
static const GUID RX_IID_ITaskFolder = { 0x8cfac062, 0xa080, 0x4c15, { 0x9a,0x88,0xaa,0x7c,0x2a,0xf8,0x0d,0xfc } };
static const GUID RX_IID_IRegTaskColl = { 0x86627eb4, 0x42a7, 0x41e4, { 0xa4,0xd9,0xac,0x33,0xa7,0x2f,0x2d,0x52 } };
static const GUID RX_IID_ITaskFolderColl = { 0x79184a66, 0x8664, 0x423f, { 0x97,0xf1,0x63,0x73,0x56,0xa5,0xd8,0x12 } };
static const GUID RX_IID_IDispatch = { 0x00020400, 0x0000, 0x0000, { 0xc0,0x00,0x00,0x00,0x00,0x00,0x00,0x46 } };
#define RX_NOTFOUND   ((HRESULT)0x80070002L)   /* HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND) */
#define RX_NOSERVICE  ((HRESULT)0x80041315L)   /* SCHED_E_SERVICE_NOT_RUNNING */
#define RX_NOTIMPL    ((HRESULT)0x80004001L)
typedef struct { WORD vt, r1, r2, r3; DWORD a, b; } RX_VARIANT;           /* 16 bytes, passed by value */
BSTR WINAPI rex_SysAllocString(const OLECHAR *s);                          /* shimapi11.c */

/* one object for all four interfaces: the method tables differ, the
 * reference count and the IDispatch part are shared */
typedef struct rx_ts { const void *v; LONG ref; int kind; } rx_ts;   /* kind 0 service, 1 root folder, 2 task list, 3 folder list */
static HRESULT ts_make(int kind, void **out);
static HRESULT WINAPI ts_QI(rx_ts *t, const GUID *iid, void **out)
{
    static const GUID *const ifs[] = { &RX_IID_ITaskService, &RX_IID_ITaskFolder, &RX_IID_IRegTaskColl, &RX_IID_ITaskFolderColl };
    if (!out) return RX_POINTER;
    if (iid && (guid_eq(iid, &RX_IID_IUnknown) || guid_eq(iid, &RX_IID_IDispatch) || guid_eq(iid, ifs[t->kind]))) {
        InterlockedIncrement(&t->ref); *out = t; return S_OK;
    }
    *out = NULL;
    return RX_NOIFACE;
}
static ULONG WINAPI ts_AddRef(rx_ts *t) { return (ULONG)InterlockedIncrement(&t->ref); }
static ULONG WINAPI ts_Release(rx_ts *t) { LONG r = InterlockedDecrement(&t->ref); if (!r) HeapFree(GetProcessHeap(), 0, t); return (ULONG)r; }
static HRESULT WINAPI ts_GetTypeInfoCount(rx_ts *t, UINT *n) { (void)t; if (n) *n = 0; return S_OK; }
static HRESULT WINAPI ts_GetTypeInfo(rx_ts *t, UINT i, DWORD l, void **p) { (void)t; (void)i; (void)l; if (p) *p = NULL; return RX_NOTIMPL; }
static HRESULT WINAPI ts_GetIDsOfNames(rx_ts *t, const GUID *r, LPOLESTR *n, UINT c, DWORD l, LONG *id)
{ (void)t; (void)r; (void)n; (void)c; (void)l; (void)id; return (HRESULT)0x80020006L; /* DISP_E_UNKNOWNNAME */ }
static HRESULT WINAPI ts_Invoke(rx_ts *t, LONG id, const GUID *r, DWORD l, WORD f, void *p, void *res, void *ex, UINT *ae)
{ (void)t; (void)id; (void)r; (void)l; (void)f; (void)p; (void)res; (void)ex; (void)ae; return (HRESULT)0x80020003L; /* DISP_E_MEMBERNOTFOUND */ }
static int root_path(const OLECHAR *p)               /* "\" or "" or NULL: the root folder */
{
    if (!p || !p[0]) return 1;
    return (p[0] == '\\' || p[0] == '/') && !p[1];
}
/* ITaskService */
static HRESULT WINAPI svc_GetFolder(rx_ts *t, BSTR path, void **f)
{ (void)t; if (!f) return RX_POINTER; *f = NULL; return root_path(path) ? ts_make(1, f) : RX_NOTFOUND; }
static HRESULT WINAPI svc_GetRunningTasks(rx_ts *t, LONG fl, void **c) { (void)t; (void)fl; if (c) *c = NULL; return RX_NOSERVICE; }
static HRESULT WINAPI svc_NewTask(rx_ts *t, DWORD fl, void **d) { (void)t; (void)fl; if (d) *d = NULL; return RX_NOSERVICE; }
static HRESULT WINAPI svc_Connect(rx_ts *t, RX_VARIANT a, RX_VARIANT b, RX_VARIANT c, RX_VARIANT d)
{   /* a server name: only the local machine is reachable */
    (void)t; (void)b; (void)c; (void)d;
    if (a.vt == 8 /* VT_BSTR */ && a.a && ((OLECHAR *)(ULONG_PTR)a.a)[0]) return (HRESULT)0x800706BAL;   /* RPC_S_SERVER_UNAVAILABLE */
    return S_OK;
}
static HRESULT WINAPI svc_get_Connected(rx_ts *t, short *b) { (void)t; if (!b) return RX_POINTER; *b = -1; return S_OK; }
static HRESULT WINAPI svc_get_TargetServer(rx_ts *t, BSTR *s)
{
    char n[64]; WCHAR w[64]; DWORD k = sizeof n; (void)t;
    if (!s) return RX_POINTER;
    if (!GetComputerNameA(n, &k)) n[0] = 0;
    MultiByteToWideChar(CP_ACP, 0, n, -1, w, 64);
    *s = rex_SysAllocString(w);
    return *s ? S_OK : RX_OOM;
}
static HRESULT WINAPI svc_get_ConnectedUser(rx_ts *t, BSTR *s)
{
    char n[128]; WCHAR w[128]; DWORD k = sizeof n; (void)t;
    if (!s) return RX_POINTER;
    if (!GetUserNameA(n, &k)) n[0] = 0;
    MultiByteToWideChar(CP_ACP, 0, n, -1, w, 128);
    *s = rex_SysAllocString(w);
    return *s ? S_OK : RX_OOM;
}
static HRESULT WINAPI svc_get_ConnectedDomain(rx_ts *t, BSTR *s) { return svc_get_TargetServer(t, s); }
static HRESULT WINAPI svc_get_HighestVersion(rx_ts *t, DWORD *v) { (void)t; if (!v) return RX_POINTER; *v = 0x00010002UL; return S_OK; }
static const void *const g_svc_vtbl[] = {
    (void *)ts_QI, (void *)ts_AddRef, (void *)ts_Release, (void *)ts_GetTypeInfoCount, (void *)ts_GetTypeInfo,
    (void *)ts_GetIDsOfNames, (void *)ts_Invoke, (void *)svc_GetFolder, (void *)svc_GetRunningTasks, (void *)svc_NewTask,
    (void *)svc_Connect, (void *)svc_get_Connected, (void *)svc_get_TargetServer, (void *)svc_get_ConnectedUser,
    (void *)svc_get_ConnectedDomain, (void *)svc_get_HighestVersion };
/* ITaskFolder (the root) */
static HRESULT WINAPI fld_get_Name(rx_ts *t, BSTR *s) { (void)t; if (!s) return RX_POINTER; *s = rex_SysAllocString(L"\\"); return *s ? S_OK : RX_OOM; }
static HRESULT WINAPI fld_GetFolder(rx_ts *t, BSTR path, void **f) { return svc_GetFolder(t, path, f); }
static HRESULT WINAPI fld_GetFolders(rx_ts *t, LONG fl, void **c) { (void)t; (void)fl; if (!c) return RX_POINTER; return ts_make(3, c); }
static HRESULT WINAPI fld_CreateFolder(rx_ts *t, BSTR n, RX_VARIANT sd, void **f) { (void)t; (void)n; (void)sd; if (f) *f = NULL; return RX_NOSERVICE; }
static HRESULT WINAPI fld_DeleteFolder(rx_ts *t, BSTR n, LONG fl) { (void)t; (void)n; (void)fl; return RX_NOTFOUND; }
static HRESULT WINAPI fld_GetTask(rx_ts *t, BSTR n, void **r) { (void)t; (void)n; if (r) *r = NULL; return RX_NOTFOUND; }
static HRESULT WINAPI fld_GetTasks(rx_ts *t, LONG fl, void **c) { (void)t; (void)fl; if (!c) return RX_POINTER; return ts_make(2, c); }
static HRESULT WINAPI fld_DeleteTask(rx_ts *t, BSTR n, LONG fl) { (void)t; (void)n; (void)fl; return RX_NOTFOUND; }
static HRESULT WINAPI fld_RegisterTask(rx_ts *t, BSTR p, BSTR x, LONG fl, RX_VARIANT u, RX_VARIANT pw, LONG lt, RX_VARIANT sd, void **r)
{ (void)t; (void)p; (void)x; (void)fl; (void)u; (void)pw; (void)lt; (void)sd; if (r) *r = NULL; return RX_NOSERVICE; }
static HRESULT WINAPI fld_RegisterTaskDefinition(rx_ts *t, BSTR p, void *d, LONG fl, RX_VARIANT u, RX_VARIANT pw, LONG lt, RX_VARIANT sd, void **r)
{ (void)t; (void)p; (void)d; (void)fl; (void)u; (void)pw; (void)lt; (void)sd; if (r) *r = NULL; return RX_NOSERVICE; }
static HRESULT WINAPI fld_GetSecurityDescriptor(rx_ts *t, LONG i, BSTR *s) { (void)t; (void)i; if (s) *s = NULL; return RX_NOTIMPL; }
static HRESULT WINAPI fld_SetSecurityDescriptor(rx_ts *t, BSTR s, LONG fl) { (void)t; (void)s; (void)fl; return RX_NOSERVICE; }
static const void *const g_fld_vtbl[] = {
    (void *)ts_QI, (void *)ts_AddRef, (void *)ts_Release, (void *)ts_GetTypeInfoCount, (void *)ts_GetTypeInfo,
    (void *)ts_GetIDsOfNames, (void *)ts_Invoke, (void *)fld_get_Name, (void *)fld_get_Name /* get_Path: "\" too */,
    (void *)fld_GetFolder, (void *)fld_GetFolders, (void *)fld_CreateFolder, (void *)fld_DeleteFolder, (void *)fld_GetTask,
    (void *)fld_GetTasks, (void *)fld_DeleteTask, (void *)fld_RegisterTask, (void *)fld_RegisterTaskDefinition,
    (void *)fld_GetSecurityDescriptor, (void *)fld_SetSecurityDescriptor };
/* the empty IRegisteredTaskCollection / ITaskFolderCollection */
static HRESULT WINAPI col_get_Count(rx_ts *t, LONG *n) { (void)t; if (!n) return RX_POINTER; *n = 0; return S_OK; }
static HRESULT WINAPI col_get_Item(rx_ts *t, RX_VARIANT i, void **p) { (void)t; (void)i; if (p) *p = NULL; return (HRESULT)0x8002000BL; /* DISP_E_BADINDEX */ }
static HRESULT WINAPI col_get__NewEnum(rx_ts *t, void **p) { (void)t; if (p) *p = NULL; return RX_NOTIMPL; }
static const void *const g_col_vtbl[] = {
    (void *)ts_QI, (void *)ts_AddRef, (void *)ts_Release, (void *)ts_GetTypeInfoCount, (void *)ts_GetTypeInfo,
    (void *)ts_GetIDsOfNames, (void *)ts_Invoke, (void *)col_get_Count, (void *)col_get_Item, (void *)col_get__NewEnum };
static HRESULT ts_make(int kind, void **out)
{
    rx_ts *t = (rx_ts *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *t);
    if (!t) return RX_OOM;
    t->v = kind == 0 ? (const void *)g_svc_vtbl : kind == 1 ? (const void *)g_fld_vtbl : (const void *)g_col_vtbl;
    t->ref = 1; t->kind = kind;
    *out = t;
    return S_OK;
}
static HRESULT make_ts(const GUID *iid, void **out)
{
    rx_ts *t; HRESULT hr = ts_make(0, (void **)&t);
    if (hr < 0) return hr;
    hr = ts_QI(t, iid, out);
    ts_Release(t);
    return hr;
}

/* ======================================================================== */
/*  the class table                                                         */
/* ======================================================================== */

HRESULT rexsh_audio_create(const GUID *clsid, const GUID *iid, void **out);   /* shimapi44.c */
HRESULT rexsh_nlm_create(const GUID *clsid, const GUID *iid, void **out);    /* shimapi147.c */
HRESULT rexsh_link_create(const GUID *clsid, const GUID *iid, void **out);   /* shimapi51.c */
HRESULT rexsh_netcfg_create(const GUID *clsid, const GUID *iid, void **out);   /* shimapi168.c */
HRESULT rexsh_dx_create(const GUID *clsid, const GUID *iid, void **out);     /* shimapi120.c */
HRESULT rexsh_dshow_create(const GUID *clsid, const GUID *iid, void **out);  /* shimapi280.c */
HRESULT rexsh_class_object(const GUID *clsid, const GUID *iid, void **out);
REXAPI HRESULT WINAPI rex_RexCoCreateInstance(const GUID *clsid, const GUID *iid, void **out)
{
    HRESULT hr;
    if (!out) return RX_POINTER;
    *out = NULL;
    if (!clsid || !iid) return RX_INVALID;
    if (guid_eq(clsid, &RX_CLSID_AppAssoc)) return make_aar(iid, out);
    if (guid_eq(clsid, &RX_CLSID_TaskSched)) return make_ts(iid, out);
    hr = filedlg_create(clsid, iid, out);
    if (hr != RX_NOCLASS) return hr;
    hr = rexsh_audio_create(clsid, iid, out);                    /* CLSID_MMDeviceEnumerator */
    if (hr != RX_NOCLASS) return hr;
    hr = rexsh_link_create(clsid, iid, out);                     /* CLSID_ShellLink (shimapi51.c) */
    if (hr != RX_NOCLASS) return hr;
    hr = rexsh_netcfg_create(clsid, iid, out);                   /* CLSID_CNetCfg (shimapi168.c) */
    if (hr != RX_NOCLASS) return hr;
    hr = rexsh_dx_create(clsid, iid, out);                       /* DirectDraw, DirectSound, DirectInput (shimapi120.c) */
    if (hr != RX_NOCLASS) return hr;
    hr = rexsh_dshow_create(clsid, iid, out);                    /* DirectShow (shimapi280.c) */
    if (hr != RX_NOCLASS) return hr;
    return rexsh_nlm_create(clsid, iid, out);                    /* CLSID_NetworkListManager (shimapi147.c) */
}

/* A class factory for the same classes: .NET's runtime, ATL and others ask
 * CoGetClassObject and create the object through it (measured on NT 3.1:
 * Windows Forms' OpenFileDialog, "Retrieving the COM class factory for
 * component with CLSID {DC1C5A9C-...} failed", 80040154). */
static const GUID RX_IID_IClassFactory = { 0x00000001, 0x0000, 0x0000, { 0xC0,0,0,0,0,0,0,0x46 } };
typedef struct rx_fac { const void *v; LONG ref; GUID cls; } rx_fac;
static HRESULT WINAPI fac_QI(rx_fac *t, const GUID *iid, void **out)
{
    if (!out) return RX_POINTER;
    if (iid && (guid_eq(iid, &RX_IID_IUnknown) || guid_eq(iid, &RX_IID_IClassFactory))) { InterlockedIncrement(&t->ref); *out = t; return S_OK; }
    *out = NULL;
    return RX_NOIFACE;
}
static ULONG WINAPI fac_AddRef(rx_fac *t) { return (ULONG)InterlockedIncrement(&t->ref); }
static ULONG WINAPI fac_Release(rx_fac *t) { LONG r = InterlockedDecrement(&t->ref); if (!r) HeapFree(GetProcessHeap(), 0, t); return (ULONG)r; }
static HRESULT WINAPI fac_Create(rx_fac *t, void *outer, const GUID *iid, void **out)
{
    if (!out) return RX_POINTER;
    *out = NULL;
    if (outer) return (HRESULT)0x80040110L;                      /* CLASS_E_NOAGGREGATION */
    return rex_RexCoCreateInstance(&t->cls, iid, out);
}
static HRESULT WINAPI fac_Lock(rx_fac *t, BOOL on) { (void)t; (void)on; return S_OK; }
static const void *const g_fac_vtbl[] = { (void *)fac_QI, (void *)fac_AddRef, (void *)fac_Release, (void *)fac_Create, (void *)fac_Lock };
REXAPI HRESULT WINAPI rex_RexGetClassObject(const GUID *clsid, const GUID *iid, void **out)
{
    void *o = NULL; rx_fac *f; HRESULT hr;
    if (!out) return RX_POINTER;
    *out = NULL;
    if (!clsid || !iid) return RX_INVALID;
    hr = rexsh_class_object(clsid, iid, out);                    /* DirectX's, DirectShow's own (shimapi280.c) */
    if (hr != RX_NOCLASS) return hr;
    *out = NULL;
    hr = rex_RexCoCreateInstance(clsid, &RX_IID_IUnknown, &o);   /* one of ours? */
    if (hr < 0 || !o) return RX_NOCLASS;
    (*(ULONG (WINAPI ***)(void *))o)[2](o);
    f = (rx_fac *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *f);
    if (!f) return RX_OOM;
    f->v = g_fac_vtbl; f->ref = 1; f->cls = *clsid;
    hr = fac_QI(f, iid, out);
    fac_Release(f);
    return hr;
}
