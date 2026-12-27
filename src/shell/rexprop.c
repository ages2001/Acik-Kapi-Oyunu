/*
 * rexprop.c - REXPROP.DLL : RetroExtender shell property-sheet handler
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Adds a "RetroExtender" tab to the right-click Properties of an .EXE (and of
 * a .RXP profile) on Explorer shells (NT4 / 9x / 2000 / XP), hosting the shared
 * compatibility dialog (rexcompat.c).  Self-registering via regsvr32.
 *
 *   regsvr32 REXPROP.DLL        install the Properties tab
 *   regsvr32 /u REXPROP.DLL     remove it
 *
 * Implemented in C with COBJMACROS: one object exposes IShellExtInit (to learn
 * the selected file) and IShellPropSheetExt (to add the page).
 */
#define COBJMACROS
#define INITGUID
#include <windows.h>
#include <shlobj.h>
#include <prsht.h>
#include <stdio.h>
#include <string.h>
#include "rex.h"
#include "rexlegacy.h"
#include "rexstr.h"
#include "rexcompat.h"

/* {B7A3F1E2-9C4D-4E5A-8B6F-1D2E3A4B5C6D} */
DEFINE_GUID(CLSID_RexProp,
    0xb7a3f1e2, 0x9c4d, 0x4e5a, 0x8b, 0x6f, 0x1d, 0x2e, 0x3a, 0x4b, 0x5c, 0x6d);
#define CLSID_REXPROP_STR "{B7A3F1E2-9C4D-4E5A-8B6F-1D2E3A4B5C6D}"

static HINSTANCE g_hInst = NULL;
static LONG      g_cRef  = 0;

/* ---- the handler object: two vtables on one allocation ------------------ */
typedef struct {
    IShellExtInitVtbl      *vInit;
    IShellPropSheetExtVtbl *vProp;
    LONG ref;
    char profile[MAX_PATH];   /* the .RXP to edit for the selected file       */
} RexProp;

#define FROM_INIT(p) ((RexProp*)(p))
#define FROM_PROP(p) ((RexProp*)((char*)(p) - sizeof(void*)))

/* ---- the property page --------------------------------------------------- */
static UINT CALLBACK PageCallback(HWND h, UINT msg, LPPROPSHEETPAGE psp)
{
    (void)h;
    if (msg == PSPCB_RELEASE) {
        if (psp->lParam) { free((void*)psp->lParam); psp->lParam = 0; }
        InterlockedDecrement(&g_cRef);
    }
    return 1;
}

static INT_PTR CALLBACK PageProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_INITDIALOG: {
        LPPROPSHEETPAGE psp = (LPPROPSHEETPAGE)lp;
        char *profile = (char *)psp->lParam;
        SetWindowLongPtr(dlg, GWLP_USERDATA, (LONG_PTR)profile);
        rex_compat_load(dlg, profile);
        return TRUE;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == IDC_GLOBAL) { rex_compat_global(g_hInst, dlg); return TRUE; }
        /* any edit enables the sheet's Apply button */
        if (HIWORD(wp) == BN_CLICKED || HIWORD(wp) == CBN_SELCHANGE)
            SendMessage(GetParent(dlg), PSM_CHANGED, (WPARAM)dlg, 0);
        return TRUE;
    case WM_NOTIFY: {
        LPNMHDR nm = (LPNMHDR)lp;
        if (nm->code == PSN_APPLY) {
            char *profile = (char *)GetWindowLongPtr(dlg, GWLP_USERDATA);
            rex_compat_save(dlg, profile);
            SetWindowLongPtr(dlg, DWLP_MSGRESULT, PSNRET_NOERROR);
            return TRUE;
        }
        break;
    }
    }
    return FALSE;
}

/* ---- IShellPropSheetExt -------------------------------------------------- */
static HRESULT STDMETHODCALLTYPE Prop_QI(IShellPropSheetExt *t, REFIID r, void **o);
static ULONG   STDMETHODCALLTYPE Prop_AddRef(IShellPropSheetExt *t);
static ULONG   STDMETHODCALLTYPE Prop_Release(IShellPropSheetExt *t);

static HRESULT STDMETHODCALLTYPE Prop_AddPages(IShellPropSheetExt *t,
                                   LPFNSVADDPROPSHEETPAGE addPage, LPARAM lp)
{
    RexProp *o = FROM_PROP(t);
    PROPSHEETPAGE psp;
    HPROPSHEETPAGE hp;
    char *profile = (char *)malloc(MAX_PATH);
    if (!profile) return E_OUTOFMEMORY;
    rex_strlcpy(profile, o->profile, MAX_PATH);

    ZeroMemory(&psp, sizeof(psp));
    psp.dwSize      = sizeof(psp);
    psp.dwFlags     = PSP_USETITLE | PSP_USECALLBACK;
    psp.hInstance   = g_hInst;
    psp.pszTemplate = MAKEINTRESOURCE(IDD_CFG);
    psp.pfnDlgProc  = PageProc;
    psp.pszTitle    = "RetroExtender";
    psp.lParam      = (LPARAM)profile;
    psp.pfnCallback = PageCallback;

    hp = CreatePropertySheetPage(&psp);
    if (!hp) { free(profile); return E_FAIL; }
    if (!addPage(hp, lp)) { DestroyPropertySheetPage(hp); free(profile); return E_FAIL; }
    InterlockedIncrement(&g_cRef);     /* keep DLL alive until PSPCB_RELEASE  */
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE Prop_ReplacePage(IShellPropSheetExt *t, UINT u,
                                   LPFNSVADDPROPSHEETPAGE a, LPARAM l)
{ (void)t;(void)u;(void)a;(void)l; return E_NOTIMPL; }

static IShellPropSheetExtVtbl g_vProp = {
    Prop_QI, Prop_AddRef, Prop_Release, Prop_AddPages, Prop_ReplacePage
};

/* ---- IShellExtInit ------------------------------------------------------- */
static HRESULT STDMETHODCALLTYPE Init_QI(IShellExtInit *t, REFIID r, void **o)
{ return Prop_QI((IShellPropSheetExt*)&FROM_INIT(t)->vProp, r, o); }
static ULONG STDMETHODCALLTYPE Init_AddRef(IShellExtInit *t)
{ return Prop_AddRef((IShellPropSheetExt*)&FROM_INIT(t)->vProp); }
static ULONG STDMETHODCALLTYPE Init_Release(IShellExtInit *t)
{ return Prop_Release((IShellPropSheetExt*)&FROM_INIT(t)->vProp); }

static HRESULT STDMETHODCALLTYPE Init_Initialize(IShellExtInit *t,
                    LPCITEMIDLIST pidl, IDataObject *pdo, HKEY hkey)
{
    RexProp *o = FROM_INIT(t);
    FORMATETC fe; STGMEDIUM sm; char file[MAX_PATH];
    (void)pidl; (void)hkey;
    if (!pdo) return E_INVALIDARG;
    fe.cfFormat = CF_HDROP; fe.ptd = NULL; fe.dwAspect = DVASPECT_CONTENT;
    fe.lindex = -1; fe.tymed = TYMED_HGLOBAL;
    if (IDataObject_GetData(pdo, &fe, &sm) != S_OK) return E_FAIL;
    if (DragQueryFileA((HDROP)sm.hGlobal, 0, file, MAX_PATH) == 0)
        { ReleaseStgMedium(&sm); return E_FAIL; }
    ReleaseStgMedium(&sm);

    if (rex_ends_with(file, REX_PROFILE_EXT))
        rex_strlcpy(o->profile, file, MAX_PATH);          /* edit the .RXP      */
    else
        rex_replace_ext(file, REX_PROFILE_EXT, o->profile, MAX_PATH); /* <exe>.RXP */
    return S_OK;
}

/* SDK headers disagree on the constness of Initialize's pidl (mingw vs
 * Open Watcom typedefs); the ABI is identical, so cast to the header's type. */
#ifdef __WATCOMC__
#define REX_INIT_FN(f) ((HRESULT (STDMETHODCALLTYPE *)(IShellExtInit *, const ITEMIDLIST *, IDataObject *, HKEY))(f))
#else
#define REX_INIT_FN(f) (f)
#endif
static IShellExtInitVtbl g_vInit = {
    Init_QI, Init_AddRef, Init_Release, REX_INIT_FN(Init_Initialize)
};

/* ---- shared IUnknown over the object ------------------------------------ */
static HRESULT STDMETHODCALLTYPE Prop_QI(IShellPropSheetExt *t, REFIID r, void **o)
{
    RexProp *x = FROM_PROP(t);
    if (!o) return E_POINTER;
    if (IsEqualIID(r, &IID_IUnknown) || IsEqualIID(r, &IID_IShellExtInit)) {
        *o = &x->vInit; InterlockedIncrement(&x->ref); return S_OK;
    }
    if (IsEqualIID(r, &IID_IShellPropSheetExt)) {
        *o = &x->vProp; InterlockedIncrement(&x->ref); return S_OK;
    }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE Prop_AddRef(IShellPropSheetExt *t)
{ return (ULONG)InterlockedIncrement(&FROM_PROP(t)->ref); }
static ULONG STDMETHODCALLTYPE Prop_Release(IShellPropSheetExt *t)
{
    RexProp *x = FROM_PROP(t);
    LONG n = InterlockedDecrement(&x->ref);
    if (n == 0) { free(x); InterlockedDecrement(&g_cRef); }
    return (ULONG)n;
}

static RexProp *rexprop_new(void)
{
    RexProp *x = (RexProp *)calloc(1, sizeof(RexProp));
    if (!x) return NULL;
    x->vInit = &g_vInit;
    x->vProp = &g_vProp;
    x->ref   = 1;
    InterlockedIncrement(&g_cRef);
    return x;
}

/* ---- class factory ------------------------------------------------------- */
static HRESULT STDMETHODCALLTYPE CF_QI(IClassFactory *t, REFIID r, void **o)
{
    if (IsEqualIID(r,&IID_IUnknown) || IsEqualIID(r,&IID_IClassFactory))
        { *o = t; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE CF_AddRef(IClassFactory *t){ (void)t; return 2; }
static ULONG STDMETHODCALLTYPE CF_Release(IClassFactory *t){ (void)t; return 1; }
static HRESULT STDMETHODCALLTYPE CF_CreateInstance(IClassFactory *t, IUnknown *outer,
                                                   REFIID r, void **o)
{
    RexProp *x; HRESULT hr;
    (void)t;
    if (outer) return CLASS_E_NOAGGREGATION;
    x = rexprop_new();
    if (!x) return E_OUTOFMEMORY;
    hr = Prop_QI((IShellPropSheetExt*)&x->vProp, r, o);
    Prop_Release((IShellPropSheetExt*)&x->vProp);  /* release the creation ref */
    return hr;
}
static HRESULT STDMETHODCALLTYPE CF_LockServer(IClassFactory *t, BOOL f)
{ (void)t; if (f) InterlockedIncrement(&g_cRef); else InterlockedDecrement(&g_cRef); return S_OK; }

static IClassFactoryVtbl g_vCF = {
    CF_QI, CF_AddRef, CF_Release, CF_CreateInstance, CF_LockServer
};
static IClassFactory g_factory = { &g_vCF };

/* ---- exports ------------------------------------------------------------- */
BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID res)
{
    (void)res;
    if (reason == DLL_PROCESS_ATTACH) { g_hInst = h; rexl_disable_thread_calls(h); }
    return TRUE;
}

__declspec(dllexport) HRESULT WINAPI DllGetClassObject(REFCLSID cls, REFIID iid, void **ppv)
{
    if (IsEqualCLSID(cls, &CLSID_RexProp))
        return CF_QI(&g_factory, iid, ppv);
    *ppv = NULL; return CLASS_E_CLASSNOTAVAILABLE;
}
__declspec(dllexport) HRESULT WINAPI DllCanUnloadNow(void)
{ return g_cRef == 0 ? S_OK : S_FALSE; }

/* ---- (un)registration ---------------------------------------------------- */
static void setkey(HKEY root, const char *sub, const char *val, const char *data)
{
    HKEY k;
    if (RegCreateKeyExA(root, sub, 0, NULL, 0, KEY_WRITE, NULL, &k, NULL) == ERROR_SUCCESS) {
        if (data) RegSetValueExA(k, val, 0, REG_SZ, (const BYTE*)data, lstrlenA(data)+1);
        RegCloseKey(k);
    }
}

__declspec(dllexport) HRESULT WINAPI DllRegisterServer(void)
{
    char mod[MAX_PATH];
    GetModuleFileNameA(g_hInst, mod, MAX_PATH);

    setkey(HKEY_CLASSES_ROOT, "CLSID\\" CLSID_REXPROP_STR, NULL, "RetroExtender Property Page");
    setkey(HKEY_CLASSES_ROOT, "CLSID\\" CLSID_REXPROP_STR "\\InprocServer32", NULL, mod);
    setkey(HKEY_CLASSES_ROOT, "CLSID\\" CLSID_REXPROP_STR "\\InprocServer32", "ThreadingModel", "Apartment");
    /* add the page to executables */
    setkey(HKEY_CLASSES_ROOT, "exefile\\shellex\\PropertySheetHandlers\\RetroExtender", NULL, CLSID_REXPROP_STR);
    /* and to .RXP profiles */
    setkey(HKEY_CLASSES_ROOT, ".RXP", NULL, "RetroExtender.Profile");
    setkey(HKEY_CLASSES_ROOT, "RetroExtender.Profile", NULL, "RetroExtender application profile");
    setkey(HKEY_CLASSES_ROOT, "RetroExtender.Profile\\shellex\\PropertySheetHandlers\\RetroExtender", NULL, CLSID_REXPROP_STR);
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
    return S_OK;
}
__declspec(dllexport) HRESULT WINAPI DllUnregisterServer(void)
{
    RegDeleteKeyA(HKEY_CLASSES_ROOT, "exefile\\shellex\\PropertySheetHandlers\\RetroExtender");
    RegDeleteKeyA(HKEY_CLASSES_ROOT, "RetroExtender.Profile\\shellex\\PropertySheetHandlers\\RetroExtender");
    RegDeleteKeyA(HKEY_CLASSES_ROOT, "CLSID\\" CLSID_REXPROP_STR "\\InprocServer32");
    RegDeleteKeyA(HKEY_CLASSES_ROOT, "CLSID\\" CLSID_REXPROP_STR);
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
    return S_OK;
}
