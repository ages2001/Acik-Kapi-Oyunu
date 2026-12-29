/* rxshview.c - RXSHVIEW.DLL: the view of a folder for systems without a shell of their own, and the ExplorerBrowser control
 *              (Windows Vista) for all older ones
 * RetroExtender - a project of the Retro Driver Consortium; initial development by ages2001.  GNU GPL version 2.
 *
 * The view (IShellView, IFolderView2), its menus, the data object and IExplorerBrowser are Wine 11's: dlls/shell32, ebrowser.c,
 * shlview.c, shlview_cmenu.c and dataobject.c; the tree of folders (NamespaceTreeControl) is dlls/explorerframe, nstc.c; LGPL
 * 2.1 or later (rxshview.patch says what is changed).  Wine reads its own item
 * lists there; here every question goes to the folder object: the system's shell, or the one REXSHIM has for Windows NT 3.x
 * (src/shim/shimapi262.c), which also asks this DLL for the views and menus of its folders. */
#define COBJMACROS
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include "windef.h"
#include "winbase.h"
#include "wingdi.h"
#include "winuser.h"
#include "winreg.h"
#include "initguid.h"
#include "shlobj.h"
#include "shlwapi.h"
#include "shell32_main.h"
#include "pidl.h"
#include "rxshview.h"

HINSTANCE shell32_hInstance;
static LONG g_count; LONG EFRAME_refCount;

/* ---- a folder's items ---------------------------------------------------- */
static ULONG attributes(IShellFolder *folder, const ITEMIDLIST *item, ULONG mask)
{
    ULONG a = mask;
    if (!folder || FAILED(IShellFolder_GetAttributesOf(folder, 1, &item, &a))) return 0;
    return a & mask;
}
BOOL rxv_folder(IShellFolder *folder, const ITEMIDLIST *item) { return attributes(folder, item, SFGAO_FOLDER) != 0; }
static HRESULT folder_of(const ITEMIDLIST *at, IShellFolder **out)
{
    IShellFolder *desk; HRESULT hr = SHGetDesktopFolder(&desk);
    *out = NULL;
    if (FAILED(hr)) return hr;
    if (!at || !at->mkid.cb) { *out = desk; return S_OK; }
    hr = IShellFolder_BindToObject(desk, at, NULL, &IID_IShellFolder, (void **)out); IShellFolder_Release(desk);
    return hr;
}
BOOL rxv_browses(const ITEMIDLIST *at, const ITEMIDLIST *item)
{
    IShellFolder *f; BOOL r;
    if (FAILED(folder_of(at, &f))) return FALSE;
    r = rxv_folder(f, item); IShellFolder_Release(f);
    return r;
}
static BOOL name_of(IShellFolder *folder, const ITEMIDLIST *item, DWORD how, WCHAR *out, UINT cap)
{
    STRRET s;
    out[0] = 0;
    return folder && SUCCEEDED(IShellFolder_GetDisplayNameOf(folder, item, how, &s)) && SUCCEEDED(StrRetToBufW(&s, item, out, cap));
}
void rxv_filetype(IShellFolder *folder, const ITEMIDLIST *item, WCHAR *type)
{
    WCHAR n[MAX_PATH]; const WCHAR *e; LONG size = MAX_PATH * sizeof(WCHAR); ULONG a = attributes(folder, item, SFGAO_FOLDER | SFGAO_FILESYSTEM);
    type[0] = 0;
    if (a & SFGAO_FOLDER) {
        BOOL drive = a & SFGAO_FILESYSTEM && name_of(folder, item, SHGDN_FORPARSING, n, MAX_PATH) && n[0] && n[1] == ':' && n[2] == '\\' && !n[3];
        wcscpy(type, drive ? L"Drive" : a & SFGAO_FILESYSTEM ? L"Directory" : L"Folder"); return;
    }
    if (!name_of(folder, item, SHGDN_FORPARSING | SHGDN_INFOLDER, n, MAX_PATH) || !(e = wcsrchr(n, '.'))) return;
    if (RegQueryValueW(HKEY_CLASSES_ROOT, e, type, &size) || !type[0]) wcscpy(type, e);
}

/* what is in a folder: at most four seconds of looking, the page waits for it */
typedef struct { ULONGLONG bytes; DWORD files, dirs, start; BOOL cut; } SUM;
static void sum_up(const WCHAR *dir, SUM *t, int deep)
{
    WCHAR p[MAX_PATH]; WIN32_FIND_DATAW d; HANDLE h; int l = lstrlenW(dir);
    if (deep > 40 || l + 3 >= MAX_PATH || t->cut) return;
    lstrcpyW(p, dir); if (l && p[l - 1] != '\\') p[l++] = '\\';
    lstrcpyW(p + l, L"*");
    if ((h = FindFirstFileW(p, &d)) == INVALID_HANDLE_VALUE) return;
    do {
        if (d.cFileName[0] == '.' && (!d.cFileName[1] || (d.cFileName[1] == '.' && !d.cFileName[2]))) continue;
        if (GetTickCount() - t->start > 4000) { t->cut = TRUE; break; }
        if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { t->dirs++; if (!(d.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && l + lstrlenW(d.cFileName) < MAX_PATH) { lstrcpyW(p + l, d.cFileName); sum_up(p, t, deep + 1); } }
        else { t->files++; t->bytes += (ULONGLONG)d.nFileSizeHigh << 32 | d.nFileSizeLow; }
    } while (FindNextFileW(h, &d));
    FindClose(h);
}
void rxv_dirsize(const WCHAR *path, WCHAR *out, UINT cap)
{
    SUM t; WCHAR n[64], b[160];
    memset(&t, 0, sizeof t); t.start = GetTickCount(); sum_up(path, &t, 0);
    StrFormatByteSizeW(t.bytes, n, 64);
    wsprintfW(b, L"%s%s, %lu file%s, %lu folder%s", t.cut ? L"more than " : L"", n, t.files, t.files == 1 ? L"" : L"s", t.dirs, t.dirs == 1 ? L"" : L"s");
    lstrcpynW(out, b, cap);
}

/* ---- item lists, as Wine names them ---------------------------------------- */
BOOL _ILIsPidlSimple(LPCITEMIDLIST p) { return !p || !p->mkid.cb || !((LPCITEMIDLIST)((const BYTE *)p + p->mkid.cb))->mkid.cb; }
LPITEMIDLIST _ILCreateDesktop(void) { LPITEMIDLIST p = SHAlloc(2); if (p) p->mkid.cb = 0; return p; }
void _ILFreeaPidl(LPITEMIDLIST *a, UINT n) { UINT i; if (!a) return; for (i = 0; i < n; i++) SHFree(a[i]); free(a); }
LPITEMIDLIST *_ILCopyaPidl(const LPCITEMIDLIST *a, UINT n)
{
    UINT i; LPITEMIDLIST *r = a ? malloc((n + 1) * sizeof *r) : NULL;
    if (r) for (i = 0; i < n; i++) r[i] = ILClone(a[i]);
    return r;
}
LPITEMIDLIST *_ILCopyCidaToaPidl(LPITEMIDLIST *root, const CIDA *c)
{
    UINT i; LPITEMIDLIST *r = malloc((c->cidl + 1) * sizeof *r);
    if (!r) return NULL;
    if (root) *root = ILClone((LPCITEMIDLIST)((const BYTE *)c + c->aoffset[0]));
    for (i = 0; i < c->cidl; i++) r[i] = ILClone((LPCITEMIDLIST)((const BYTE *)c + c->aoffset[i + 1]));
    return r;
}
/* the plain name of an item: REXSHIM's item lists have it behind their sign (shimapi50.c), the system's shell is asked by a
 * list with one item, which it reads as an item of any folder of files */
DWORD _ILSimpleGetTextW(LPCITEMIDLIST p, LPWSTR out, UINT cap)
{
    const BYTE *b = (const BYTE *)p; SHFILEINFOW s; UINT i = 0;
    if (out && cap) out[0] = 0;
    if (!p || !p->mkid.cb || !out || !cap) return 0;
    if (p->mkid.cb >= 8 && b[2] == 'R' && b[3] == 'X') { const WCHAR *n = (const WCHAR *)(b + 6); for (; n[i] && i + 1 < cap; i++) out[i] = n[i]; out[i] = 0; return i; }
    if (!SHGetFileInfoW((LPCWSTR)p, 0, &s, sizeof s, SHGFI_PIDL | SHGFI_DISPLAYNAME)) return 0;
    lstrcpynW(out, s.szDisplayName, cap);
    return lstrlenW(out);
}

/* ---- the forms of a data object ------------------------------------------ */
HGLOBAL RenderSHELLIDLIST(LPCITEMIDLIST root, LPCITEMIDLIST *a, UINT n)
{
    SIZE_T size = sizeof(CIDA) + n * sizeof(UINT) + ILGetSize(root); UINT i, at; HGLOBAL h; CIDA *c;
    for (i = 0; i < n; i++) size += ILGetSize(a[i]);
    if (!(h = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT | GMEM_SHARE, size))) return NULL;
    c = GlobalLock(h); c->cidl = n; at = sizeof(CIDA) + n * sizeof(UINT); c->aoffset[0] = at; memcpy((BYTE *)c + at, root, ILGetSize(root)); at += ILGetSize(root);
    for (i = 0; i < n; i++) { c->aoffset[i + 1] = at; memcpy((BYTE *)c + at, a[i], ILGetSize(a[i])); at += ILGetSize(a[i]); }
    GlobalUnlock(h);
    return h;
}
static BOOL path_of(LPCITEMIDLIST root, LPCITEMIDLIST item, WCHAR *out)
{
    LPITEMIDLIST p = ILCombine(root, item); BOOL r = p && SHGetPathFromIDListW(p, out);
    if (p) ILFree(p);
    if (!r) out[0] = 0;
    return r;
}
HGLOBAL RenderHDROP(LPCITEMIDLIST root, LPCITEMIDLIST *a, UINT n)
{
    WCHAR *all = malloc((n * MAX_PATH + 1) * sizeof(WCHAR)); SIZE_T k = 0; UINT i; HGLOBAL h; DROPFILES *d;
    if (!all) return NULL;
    for (i = 0; i < n; i++) if (path_of(root, a[i], all + k)) k += lstrlenW(all + k) + 1;
    all[k++] = 0;
    if (k > 1 && (h = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT | GMEM_SHARE, sizeof *d + k * sizeof(WCHAR)))) { d = GlobalLock(h); d->pFiles = sizeof *d; d->fWide = TRUE; memcpy(d + 1, all, k * sizeof(WCHAR)); GlobalUnlock(h); } else h = NULL;
    free(all);
    return h;
}
HGLOBAL RenderFILENAMEW(LPCITEMIDLIST root, LPCITEMIDLIST *a, UINT n)
{
    WCHAR p[MAX_PATH]; HGLOBAL h;
    if (!n || !path_of(root, a[0], p) || !(h = GlobalAlloc(GMEM_MOVEABLE | GMEM_SHARE, (lstrlenW(p) + 1) * sizeof(WCHAR)))) return NULL;
    memcpy(GlobalLock(h), p, (lstrlenW(p) + 1) * sizeof(WCHAR)); GlobalUnlock(h);
    return h;
}
HGLOBAL RenderFILENAMEA(LPCITEMIDLIST root, LPCITEMIDLIST *a, UINT n)
{
    WCHAR p[MAX_PATH]; HGLOBAL h; int k;
    if (!n || !path_of(root, a[0], p) || !(k = WideCharToMultiByte(CP_ACP, 0, p, -1, NULL, 0, NULL, NULL)) || !(h = GlobalAlloc(GMEM_MOVEABLE | GMEM_SHARE, k))) return NULL;
    WideCharToMultiByte(CP_ACP, 0, p, -1, GlobalLock(h), k, NULL, NULL); GlobalUnlock(h);
    return h;
}

/* ---- new folder, delete --------------------------------------------------- */
typedef struct { ISFHelper ISFHelper_iface; LONG ref; IShellFolder *folder; } HELP;
#define HELPER(i) CONTAINING_RECORD(i, HELP, ISFHelper_iface)
static HRESULT WINAPI h_qi(ISFHelper *i, REFIID r, void **o) { if (!IsEqualIID(r, &IID_IUnknown) && !IsEqualIID(r, &IID_ISFHelper)) { *o = NULL; return E_NOINTERFACE; } InterlockedIncrement(&HELPER(i)->ref); *o = i; return S_OK; }
static ULONG WINAPI h_add(ISFHelper *i) { return InterlockedIncrement(&HELPER(i)->ref); }
static ULONG WINAPI h_rel(ISFHelper *i) { HELP *h = HELPER(i); LONG n = InterlockedDecrement(&h->ref); if (!n) { IShellFolder_Release(h->folder); free(h); } return n; }
static BOOL h_path(HELP *h, WCHAR *out)
{
    IPersistFolder2 *p; LPITEMIDLIST l = NULL; BOOL r = FALSE;
    if (SUCCEEDED(IShellFolder_QueryInterface(h->folder, &IID_IPersistFolder2, (void **)&p))) { if (SUCCEEDED(IPersistFolder2_GetCurFolder(p, &l)) && l) { r = SHGetPathFromIDListW(l, out); ILFree(l); } IPersistFolder2_Release(p); }
    return r && out[0];
}
static HRESULT WINAPI h_unique(ISFHelper *i, LPWSTR name, UINT cap)
{
    WCHAR dir[MAX_PATH], p[MAX_PATH * 2], n[32]; int k, l;
    if (cap < 32 || !h_path(HELPER(i), dir)) return E_FAIL;
    l = lstrlenW(dir); if (l && dir[l - 1] == '\\') dir[l - 1] = 0;
    for (k = 1; k < 1000; k++) {
        if (k == 1) lstrcpyW(n, L"New Folder"); else wsprintfW(n, L"New Folder (%d)", k);
        lstrcpyW(p, dir); lstrcatW(p, L"\\"); lstrcatW(p, n);
        if (GetFileAttributesW(p) == INVALID_FILE_ATTRIBUTES) { lstrcpyW(name, n); return S_OK; }
    }
    return E_FAIL;
}
static HRESULT WINAPI h_new(ISFHelper *i, HWND w, LPCWSTR name, LPITEMIDLIST *out)
{
    WCHAR dir[MAX_PATH], p[MAX_PATH * 2]; int l; DWORD e;
    if (out) *out = NULL;
    if (!h_path(HELPER(i), dir)) return E_FAIL;
    l = lstrlenW(dir); lstrcpyW(p, dir); if (l && dir[l - 1] != '\\') lstrcatW(p, L"\\");
    lstrcatW(p, name);
    if (!CreateDirectoryW(p, NULL)) { e = GetLastError(); MessageBoxW(w, L"The folder could not be made.", name, MB_OK | MB_ICONEXCLAMATION); return HRESULT_FROM_WIN32(e); }
    SHChangeNotify(SHCNE_MKDIR, SHCNF_PATHW, p, NULL);
    return out ? IShellFolder_ParseDisplayName(HELPER(i)->folder, w, NULL, (LPWSTR)name, NULL, out, NULL) : S_OK;
}
static HRESULT WINAPI h_delete(ISFHelper *i, UINT n, LPCITEMIDLIST *a)
{
    WCHAR *all = malloc((n * MAX_PATH + 1) * sizeof(WCHAR)); SIZE_T k = 0; UINT j; SHFILEOPSTRUCTW op; int r;
    if (!all) return E_OUTOFMEMORY;
    for (j = 0; j < n; j++) if (name_of(HELPER(i)->folder, a[j], SHGDN_FORPARSING, all + k, MAX_PATH) && all[k] && all[k] != ':') k += lstrlenW(all + k) + 1;
    all[k] = 0;
    if (!k) { free(all); return E_FAIL; }
    memset(&op, 0, sizeof op); op.hwnd = GetActiveWindow(); op.wFunc = FO_DELETE; op.pFrom = all; op.fFlags = FOF_ALLOWUNDO;
    r = SHFileOperationW(&op);
    if (!r && !op.fAnyOperationsAborted) for (k = 0; all[k]; k += lstrlenW(all + k) + 1) SHChangeNotify(SHCNE_DELETE, SHCNF_PATHW, all + k, NULL);
    free(all);
    return r ? E_FAIL : S_OK;
}
static const ISFHelperVtbl h_vt = { h_qi, h_add, h_rel, h_unique, h_new, h_delete };
HRESULT rxv_helper(IShellFolder *folder, ISFHelper **out)
{
    HELP *h;
    *out = NULL;
    if (!folder) return E_INVALIDARG;
    if (!(h = malloc(sizeof *h))) return E_OUTOFMEMORY;
    h->ISFHelper_iface.lpVtbl = &h_vt; h->ref = 1; h->folder = folder; IShellFolder_AddRef(folder); *out = &h->ISFHelper_iface;
    return S_OK;
}

/* ---- what of Wine's SHELL32 is not here ------------------------------------- */
/* extra pages of the properties window: the system's shell has them, REXSHIM has none */
static FARPROC shell(UINT ordinal, const char *name) { HMODULE m = GetModuleHandleA("SHELL32.DLL"); FARPROC f = GetProcAddress(m, name); return f ? f : GetProcAddress(m, (LPCSTR)(ULONG_PTR)ordinal); }
HPSXA WINAPI SHCreatePropSheetExtArrayEx(HKEY k, LPCWSTR sub, UINT max, IDataObject *o)
{
    typedef HPSXA (WINAPI *P)(HKEY, LPCWSTR, UINT, IDataObject *); P f = (P)shell(194, "SHCreatePropSheetExtArrayEx");
    return f ? f(k, sub, max, o) : NULL;
}
UINT WINAPI SHAddFromPropSheetExtArray(HPSXA a, LPFNADDPROPSHEETPAGE add, LPARAM l) { typedef UINT (WINAPI *P)(HPSXA, LPFNADDPROPSHEETPAGE, LPARAM); P f = (P)shell(167, "SHAddFromPropSheetExtArray"); return f ? f(a, add, l) : 0; }
void WINAPI SHDestroyPropSheetExtArray(HPSXA a) { typedef void (WINAPI *P)(HPSXA); P f = (P)shell(169, "SHDestroyPropSheetExtArray"); if (f) f(a); }
/* the picture of an item in the system image list */
int WINAPI SHMapPIDLToSystemImageListIndex(IShellFolder *folder, LPCITEMIDLIST item, int *open)
{
    IPersistFolder2 *p; LPITEMIDLIST at = NULL, all; SHFILEINFOW s; int r = 0;
    if (open) *open = 0;
    if (!folder || FAILED(IShellFolder_QueryInterface(folder, &IID_IPersistFolder2, (void **)&p))) {      /* (Windows 95's folders) */
        typedef int (WINAPI *P)(IShellFolder *, LPCITEMIDLIST, int *); P f = (P)shell(77, "SHMapPIDLToSystemImageListIndex");
        return f ? f(folder, item, open) : 0;
    }
    if (SUCCEEDED(IPersistFolder2_GetCurFolder(p, &at)) && at && (all = ILCombine(at, item))) {
        if (SHGetFileInfoW((LPCWSTR)all, 0, &s, sizeof s, SHGFI_PIDL | SHGFI_SYSICONINDEX | SHGFI_SMALLICON)) r = s.iIcon;
        if (open && SHGetFileInfoW((LPCWSTR)all, 0, &s, sizeof s, SHGFI_PIDL | SHGFI_SYSICONINDEX | SHGFI_SMALLICON | SHGFI_OPENICON)) *open = s.iIcon;
        ILFree(all);
    }
    if (at) ILFree(at);
    IPersistFolder2_Release(p);
    return r;
}
WCHAR *shell_get_resource_string(UINT id) { WCHAR b[256]; return LoadStringW(shell32_hInstance, id, b, 256) ? _wcsdup(b) : NULL; }
HRESULT WINAPI IShellDispatch_Constructor(IUnknown *outer, REFIID r, void **o) { (void)outer; (void)r; *o = NULL; return E_NOTIMPL; }      /* (scripts) */
HRESULT get_typeinfo(enum tid_t t, ITypeInfo **i) { (void)t; *i = NULL; return E_NOTIMPL; }

HRESULT NamespaceTreeControl_Constructor(IUnknown *outer, REFIID r, void **o);        /* explorerframe, nstc.c */

/* ---- the DLL ------------------------------------------------------------------ */
typedef struct { IClassFactory IClassFactory_iface; HRESULT (WINAPI *make)(IUnknown *, REFIID, void **); } CF;
static HRESULT WINAPI cf_qi(IClassFactory *i, REFIID r, void **o) { if (!IsEqualIID(r, &IID_IUnknown) && !IsEqualIID(r, &IID_IClassFactory)) { *o = NULL; return E_NOINTERFACE; } IClassFactory_AddRef(i); *o = i; return S_OK; }
static ULONG WINAPI cf_add(IClassFactory *i) { (void)i; return 2; }
static ULONG WINAPI cf_rel(IClassFactory *i) { (void)i; return 1; }
static HRESULT WINAPI cf_new(IClassFactory *i, IUnknown *outer, REFIID r, void **o) { *o = NULL; return CONTAINING_RECORD(i, CF, IClassFactory_iface)->make(outer, r, o); }
static HRESULT WINAPI cf_lock(IClassFactory *i, BOOL l) { (void)i; if (l) InterlockedIncrement(&g_count); else InterlockedDecrement(&g_count); return S_OK; }
static const IClassFactoryVtbl cf_vt = { cf_qi, cf_add, cf_rel, cf_new, cf_lock };
static HRESULT WINAPI tree(IUnknown *outer, REFIID r, void **o) { return NamespaceTreeControl_Constructor(outer, r, o); }
static CF g_eb = { { &cf_vt }, ExplorerBrowser_Constructor }, g_nt = { { &cf_vt }, tree };
HRESULT WINAPI DllGetClassObject(REFCLSID c, REFIID r, void **o)
{
    if (!o) return E_POINTER;
    *o = NULL;
    if (IsEqualCLSID(c, &CLSID_ExplorerBrowser)) return IClassFactory_QueryInterface(&g_eb.IClassFactory_iface, r, o);
    if (IsEqualCLSID(c, &CLSID_NamespaceTreeControl)) return IClassFactory_QueryInterface(&g_nt.IClassFactory_iface, r, o);
    return CLASS_E_CLASSNOTAVAILABLE;
}
HRESULT WINAPI DllCanUnloadNow(void) { return S_FALSE; }
/* for REXSHIM's folders (shimapi262.c) */
HRESULT WINAPI RexFolderView(IShellFolder *f, REFIID r, void **o)
{
    IShellView *v; HRESULT hr;
    *o = NULL;
    if (!(v = IShellView_Constructor(f))) return E_OUTOFMEMORY;
    hr = IShellView_QueryInterface(v, r, o); IShellView_Release(v);
    return hr;
}
HRESULT WINAPI RexBackgroundMenu(IShellFolder *f, BOOL desktop, REFIID r, void **o) { return BackgroundMenu_Constructor(f, desktop, r, o); }
HRESULT WINAPI RexItemMenu(IShellFolder *f, LPCITEMIDLIST at, UINT n, LPCITEMIDLIST *a, REFIID r, void **o) { return ItemMenu_Constructor(f, at, a, n, r, o); }
HRESULT WINAPI RexDataObject(HWND w, LPCITEMIDLIST at, UINT n, LPCITEMIDLIST *a, void **o) { *o = IDataObject_Constructor(w, at, a, n); return *o ? S_OK : E_OUTOFMEMORY; }
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID r) { (void)r; if (why == DLL_PROCESS_ATTACH) { shell32_hInstance = h; DisableThreadLibraryCalls(h); } return TRUE; }
