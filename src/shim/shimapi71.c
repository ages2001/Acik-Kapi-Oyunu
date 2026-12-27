/*
 * shimapi71.c - RetroExtender shim: the RPC run time's proxy/stub DLL
 *               helpers for systems that lack them
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * A COM proxy/stub DLL built by MIDL (dlldata.c with REGISTER_PROXY_DLL)
 * exports DllRegisterServer, DllUnregisterServer, DllGetClassObject and
 * DllCanUnloadNow that only call RPCRT4's NdrDll* helpers, and its stub
 * vtables point at RPCRT4's CStdStubBuffer_* functions.  Measured: the
 * Firefox 115 installer registers AccessibleMarshal.dll (RegDLL); on Windows
 * NT 3.1 RPCRT4 has none of these functions (NT 3.5's lacks
 * NdrDllRegisterProxy and NdrDllUnregisterProxy), NT 3.1's loader left
 * their import slots unbound and setup.exe died at the address of the
 * import's name (0x2f72, Dr. Watson).
 *
 *   NdrDllRegisterProxy / NdrDllUnregisterProxy   what RPCRT4 writes and
 *       removes: HKCR\Interface\{iid} (the interface name, ProxyStubClsid32,
 *       NumMethods) for every interface of every ProxyFileInfo, and
 *       HKCR\CLSID\{clsid} ("PSFactoryBuffer", InprocServer32 = the DLL,
 *       ThreadingModel Both); the CLSID is the one given or the first
 *       interface's IID, as MIDL's dlldata.c expects.
 *   NdrDllGetClassObject   the system's where RPCRT4 has it; else there is
 *       no NDR marshalling engine (no OLE RPC on NT 3.1), so the proxy/stub
 *       factory is not available: CLASS_E_CLASSNOTAVAILABLE, *ppv = NULL.
 *   NdrDllCanUnloadNow     S_OK when the factory buffer has no references.
 *   NdrOleAllocate / NdrOleFree   CoTaskMemAlloc / CoTaskMemFree.
 *   CStdStubBuffer_*, NdrCStdStubBuffer_Release   the stub buffer's
 *       IRpcStubBuffer methods on RPCRT4's CStdStubBuffer layout (vtable,
 *       reference count, server object; the CInterfaceStubHeader right
 *       before the vtable gives the IID); Invoke needs the NDR engine and
 *       answers E_NOTIMPL.
 *   IUnknown_AddRef_Proxy / IUnknown_Release_Proxy   a proxy object is
 *       RPCRT4's own; without RPCRT4's there is none: 0, and
 *       ERROR_CALL_NOT_IMPLEMENTED.
 *
 * Every function first asks the system's RPCRT4 and uses it when present.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI
#ifndef SELFREG_E_CLASS
#define SELFREG_E_CLASS ((HRESULT)0x80040201L)
#endif
#ifndef CLASS_E_CLASSNOTAVAILABLE
#define CLASS_E_CLASSNOTAVAILABLE ((HRESULT)0x80040111L)
#endif
static FARPROC host71(const char *fn)
{
    HMODULE m = GetModuleHandleA("RPCRT4.DLL"), self = GetModuleHandleA("REXSHIM.DLL");
    FARPROC f; MEMORY_BASIC_INFORMATION mi; DWORD e = GetLastError();
    if (!m) m = LoadLibraryA("RPCRT4.DLL");
    f = m ? GetProcAddress(m, fn) : NULL;
    SetLastError(e);
    if (f && self && VirtualQuery((LPCVOID)f, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) return NULL;
    return f;
}

LPVOID WINAPI rex_CoTaskMemAlloc(SIZE_T n);
VOID WINAPI rex_CoTaskMemFree(LPVOID p);

/* ---- the MIDL structures (rpcproxy.h) ------------------------------------ */
typedef struct {                       /* CInterfaceStubHeader */
    const IID *piid;
    const void *pServerInfo;
    unsigned long DispatchTableCount;
    const void *pDispatchTable;
} RX71_STUBHDR;
typedef struct {                       /* CInterfaceStubVtbl: the header, then the vtable */
    RX71_STUBHDR header;
    void *Vtbl[10];
} RX71_STUBVTBL;
typedef struct {                       /* ProxyFileInfo */
    const void *const *pProxyVtblList;
    const RX71_STUBVTBL *const *pStubVtblList;
    const char *const *pNamesArray;
    const IID **pDelegatedIIDs;
    const void *pIIDLookupRtn;
    unsigned short TableSize;
    unsigned short TableVersion;
    const IID **pAsyncIIDLookup;
    LONG_PTR Filler2, Filler3, Filler4;
} RX71_PFI;
typedef struct RX71_UNKV {             /* IUnknown, without the OLE headers */
    HRESULT (WINAPI *QueryInterface)(void *, const IID *, void **);
    ULONG (WINAPI *AddRef)(void *);
    ULONG (WINAPI *Release)(void *);
} RX71_UNKV;
typedef struct { const RX71_UNKV *lpVtbl; } RX71_UNK;
typedef struct {                       /* CStdStubBuffer */
    const void *lpVtbl;
    LONG RefCount;
    RX71_UNK *pvServerObject;
} RX71_STUB;
typedef struct {                       /* CStdPSFactoryBuffer */
    const void *lpVtbl;
    LONG RefCount;
} RX71_PSF;

static void guidstr71(const GUID *g, char *s)
{
    wsprintfA(s, "{%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}",
              (unsigned long)g->Data1, g->Data2, g->Data3, g->Data4[0], g->Data4[1],
              g->Data4[2], g->Data4[3], g->Data4[4], g->Data4[5], g->Data4[6], g->Data4[7]);
}

static LONG setsz71(HKEY root, const char *key, const char *name, const char *val)
{
    HKEY k; LONG r = RegCreateKeyA(root, key, &k);
    if (r != ERROR_SUCCESS) return r;
    r = RegSetValueExA(k, name, 0, REG_SZ, (const BYTE *)val, (DWORD)lstrlenA(val) + 1);
    RegCloseKey(k);
    return r;
}

/* delete a key and its subkeys (RegDeleteKey on NT wants it empty) */
static void delkey71(HKEY root, const char *key)
{
    HKEY k; char sub[260];
    if (RegOpenKeyExA(root, key, 0, KEY_ALL_ACCESS, &k) == ERROR_SUCCESS) {
        while (RegEnumKeyA(k, 0, sub, sizeof sub) == ERROR_SUCCESS) {
            char full[600];
            if (lstrlenA(key) + lstrlenA(sub) + 2 > (int)sizeof full) break;
            wsprintfA(full, "%s\\%s", key, sub);
            delkey71(root, full);
            {   /* still there: give up rather than loop */
                HKEY t;
                if (RegOpenKeyExA(root, full, 0, KEY_READ, &t) == ERROR_SUCCESS) { RegCloseKey(t); break; }
            }
        }
        RegCloseKey(k);
    }
    RegDeleteKeyA(root, key);
}

static const CLSID *clsid71(const RX71_PFI **list, const CLSID *pclsid)
{
    if (pclsid) return pclsid;
    if (list && list[0] && list[0]->TableSize && list[0]->pStubVtblList[0]) return list[0]->pStubVtblList[0]->header.piid;
    return NULL;
}

REXAPI HRESULT WINAPI rex_NdrDllRegisterProxy(HMODULE dll, const RX71_PFI **list, const CLSID *pclsid)
{
    typedef HRESULT (WINAPI *P)(HMODULE, const RX71_PFI **, const CLSID *);
    P h = (P)host71("NdrDllRegisterProxy");
    const CLSID *cl; char cs[40], is[40], key[120], path[MAX_PATH], num[16];
    int f, i;
    if (h) return h(dll, list, pclsid);
    cl = clsid71(list, pclsid);
    if (!list || !cl) return E_INVALIDARG;
    guidstr71(cl, cs);
    for (f = 0; list[f]; f++)
        for (i = 0; i < list[f]->TableSize; i++) {
            const RX71_STUBVTBL *sv = list[f]->pStubVtblList[i];
            const char *nm = list[f]->pNamesArray ? list[f]->pNamesArray[i] : NULL;
            if (!sv || !sv->header.piid) continue;
            guidstr71(sv->header.piid, is);
            wsprintfA(key, "Interface\\%s", is);
            if (setsz71(HKEY_CLASSES_ROOT, key, NULL, nm ? nm : "") != ERROR_SUCCESS) return SELFREG_E_CLASS;
            wsprintfA(key, "Interface\\%s\\ProxyStubClsid32", is);
            if (setsz71(HKEY_CLASSES_ROOT, key, NULL, cs) != ERROR_SUCCESS) return SELFREG_E_CLASS;
            wsprintfA(key, "Interface\\%s\\NumMethods", is);
            wsprintfA(num, "%lu", (unsigned long)sv->header.DispatchTableCount);
            if (setsz71(HKEY_CLASSES_ROOT, key, NULL, num) != ERROR_SUCCESS) return SELFREG_E_CLASS;
        }
    if (!GetModuleFileNameA(dll, path, MAX_PATH)) return HRESULT_FROM_WIN32(GetLastError());
    wsprintfA(key, "CLSID\\%s", cs);
    if (setsz71(HKEY_CLASSES_ROOT, key, NULL, "PSFactoryBuffer") != ERROR_SUCCESS) return SELFREG_E_CLASS;
    wsprintfA(key, "CLSID\\%s\\InprocServer32", cs);
    if (setsz71(HKEY_CLASSES_ROOT, key, NULL, path) != ERROR_SUCCESS) return SELFREG_E_CLASS;
    if (setsz71(HKEY_CLASSES_ROOT, key, "ThreadingModel", "Both") != ERROR_SUCCESS) return SELFREG_E_CLASS;
    rexsh_trace("NdrDllRegisterProxy", path, 0, 0);
    return S_OK;
}

REXAPI HRESULT WINAPI rex_NdrDllUnregisterProxy(HMODULE dll, const RX71_PFI **list, const CLSID *pclsid)
{
    typedef HRESULT (WINAPI *P)(HMODULE, const RX71_PFI **, const CLSID *);
    P h = (P)host71("NdrDllUnregisterProxy");
    const CLSID *cl; char cs[40], is[40], key[120];
    int f, i;
    if (h) return h(dll, list, pclsid);
    cl = clsid71(list, pclsid);
    if (!list || !cl) return E_INVALIDARG;
    for (f = 0; list[f]; f++)
        for (i = 0; i < list[f]->TableSize; i++) {
            const RX71_STUBVTBL *sv = list[f]->pStubVtblList[i];
            if (!sv || !sv->header.piid) continue;
            guidstr71(sv->header.piid, is);
            wsprintfA(key, "Interface\\%s", is);
            delkey71(HKEY_CLASSES_ROOT, key);
        }
    guidstr71(cl, cs);
    wsprintfA(key, "CLSID\\%s", cs);
    delkey71(HKEY_CLASSES_ROOT, key);
    return S_OK;
}

REXAPI HRESULT WINAPI rex_NdrDllGetClassObject(const CLSID * rclsid, const IID * riid, void **ppv,
                                               const RX71_PFI **list, const CLSID *pclsid, RX71_PSF *psf)
{
    typedef HRESULT (WINAPI *P)(const CLSID *, const IID *, void **, const RX71_PFI **, const CLSID *, RX71_PSF *);
    P h = (P)host71("NdrDllGetClassObject");
    if (h) return h(rclsid, riid, ppv, list, pclsid, psf);
    if (ppv) *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;          /* no NDR engine: no proxy/stub factory */
}

REXAPI HRESULT WINAPI rex_NdrDllCanUnloadNow(RX71_PSF *psf)
{
    typedef HRESULT (WINAPI *P)(RX71_PSF *);
    P h = (P)host71("NdrDllCanUnloadNow");
    if (h) return h(psf);
    return (!psf || psf->RefCount == 0) ? S_OK : S_FALSE;
}

REXAPI void *WINAPI rex_NdrOleAllocate(SIZE_T n)
{
    typedef void *(WINAPI *P)(SIZE_T);
    P h = (P)host71("NdrOleAllocate");
    if (h) return h(n);
    return rex_CoTaskMemAlloc(n);
}

REXAPI void WINAPI rex_NdrOleFree(void *p)
{
    typedef void (WINAPI *P)(void *);
    P h = (P)host71("NdrOleFree");
    if (h) { h(p); return; }
    rex_CoTaskMemFree(p);
}

/* ---- CStdStubBuffer ------------------------------------------------------- */
static const IID iid_unk71 = { 0x00000000, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const IID iid_rsb71 = { 0xD5F56AFC, 0x593B, 0x101A, { 0xB5, 0x69, 0x08, 0x00, 0x2B, 0x2D, 0xBF, 0x7A } };

static const IID *stubiid71(RX71_STUB *s)
{
    const RX71_STUBHDR *hd = (const RX71_STUBHDR *)s->lpVtbl - 1;
    return hd->piid;
}

REXAPI HRESULT WINAPI rex_CStdStubBuffer_QueryInterface(RX71_STUB *s, const IID * riid, void **ppv)
{
    typedef HRESULT (WINAPI *P)(RX71_STUB *, const IID *, void **);
    P h = (P)host71("CStdStubBuffer_QueryInterface");
    if (h) return h(s, riid, ppv);
    if (!ppv) return E_POINTER;
    if (!memcmp(riid, &iid_unk71, sizeof(IID)) || !memcmp(riid, &iid_rsb71, sizeof(IID))) {
        InterlockedIncrement(&s->RefCount);
        *ppv = s;
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

REXAPI ULONG WINAPI rex_CStdStubBuffer_AddRef(RX71_STUB *s)
{
    typedef ULONG (WINAPI *P)(RX71_STUB *);
    P h = (P)host71("CStdStubBuffer_AddRef");
    if (h) return h(s);
    return (ULONG)InterlockedIncrement(&s->RefCount);
}

REXAPI HRESULT WINAPI rex_CStdStubBuffer_Connect(RX71_STUB *s, RX71_UNK *server)
{
    typedef HRESULT (WINAPI *P)(RX71_STUB *, RX71_UNK *);
    P h = (P)host71("CStdStubBuffer_Connect");
    RX71_UNK *obj = NULL, *old; HRESULT r;
    if (h) return h(s, server);
    if (!server) return E_INVALIDARG;
    r = server->lpVtbl->QueryInterface(server, stubiid71(s), (void **)&obj);
    if (FAILED(r)) return r;
    old = (RX71_UNK *)InterlockedExchange((LONG *)&s->pvServerObject, (LONG)obj);
    if (old) old->lpVtbl->Release(old);
    return S_OK;
}

REXAPI void WINAPI rex_CStdStubBuffer_Disconnect(RX71_STUB *s)
{
    typedef void (WINAPI *P)(RX71_STUB *);
    P h = (P)host71("CStdStubBuffer_Disconnect");
    RX71_UNK *old;
    if (h) { h(s); return; }
    old = (RX71_UNK *)InterlockedExchange((LONG *)&s->pvServerObject, 0);
    if (old) old->lpVtbl->Release(old);
}

REXAPI HRESULT WINAPI rex_CStdStubBuffer_Invoke(RX71_STUB *s, void *msg, void *chan)
{
    typedef HRESULT (WINAPI *P)(RX71_STUB *, void *, void *);
    P h = (P)host71("CStdStubBuffer_Invoke");
    if (h) return h(s, msg, chan);
    return E_NOTIMPL;                          /* the NDR engine is RPCRT4's */
}

REXAPI void *WINAPI rex_CStdStubBuffer_IsIIDSupported(RX71_STUB *s, const IID * riid)
{
    typedef void *(WINAPI *P)(RX71_STUB *, const IID *);
    P h = (P)host71("CStdStubBuffer_IsIIDSupported");
    if (h) return h(s, riid);
    return !memcmp(riid, stubiid71(s), sizeof(IID)) ? (void *)s : NULL;
}

REXAPI ULONG WINAPI rex_CStdStubBuffer_CountRefs(RX71_STUB *s)
{
    typedef ULONG (WINAPI *P)(RX71_STUB *);
    P h = (P)host71("CStdStubBuffer_CountRefs");
    if (h) return h(s);
    return s->pvServerObject ? 1 : 0;
}

REXAPI HRESULT WINAPI rex_CStdStubBuffer_DebugServerQueryInterface(RX71_STUB *s, void **ppv)
{
    typedef HRESULT (WINAPI *P)(RX71_STUB *, void **);
    P h = (P)host71("CStdStubBuffer_DebugServerQueryInterface");
    if (h) return h(s, ppv);
    if (!ppv) return E_POINTER;
    *ppv = s->pvServerObject;
    return s->pvServerObject ? S_OK : E_UNEXPECTED;
}

REXAPI void WINAPI rex_CStdStubBuffer_DebugServerRelease(RX71_STUB *s, void *pv)
{
    typedef void (WINAPI *P)(RX71_STUB *, void *);
    P h = (P)host71("CStdStubBuffer_DebugServerRelease");
    if (h) h(s, pv);
}

REXAPI ULONG WINAPI rex_NdrCStdStubBuffer_Release(RX71_STUB *s, RX71_UNK *psf)
{
    typedef ULONG (WINAPI *P)(RX71_STUB *, RX71_UNK *);
    P h = (P)host71("NdrCStdStubBuffer_Release");
    LONG n;
    if (h) return h(s, psf);
    n = InterlockedDecrement(&s->RefCount);
    if (n == 0) {
        /* the stub buffer was made by an RPCRT4 (none here makes one): it
         * is disconnected and its factory released; its memory is that
         * RPCRT4's to free */
        rex_CStdStubBuffer_Disconnect(s);
        if (psf) psf->lpVtbl->Release(psf);
    }
    return (ULONG)(n < 0 ? 0 : n);
}

/* ---- proxies ---------------------------------------------------------------- */
REXAPI ULONG WINAPI rex_IUnknown_AddRef_Proxy(RX71_UNK *p)
{
    typedef ULONG (WINAPI *P)(RX71_UNK *);
    P h = (P)host71("IUnknown_AddRef_Proxy");
    if (h) return h(p);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);  /* proxy objects are RPCRT4's own */
    return 0;
}

REXAPI ULONG WINAPI rex_IUnknown_Release_Proxy(RX71_UNK *p)
{
    typedef ULONG (WINAPI *P)(RX71_UNK *);
    P h = (P)host71("IUnknown_Release_Proxy");
    if (h) return h(p);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return 0;
}
