/*
 * ole32_late.c - OLE32.DLL made of three of Wine's modules, and functions it needs seldom
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Wine 11 keeps COM itself in COMBASE.DLL and structured storage in COML2.DLL,
 * and OLE32.DLL forwards to them, as Windows does since 8 and 10.  Windows NT
 * 3.1's loader follows no forwarders and no program for the systems RetroExtender
 * is for asks for those two: here they are one DLL (tools/mkwine.sh ole32), with
 * one start and one DllGetClassObject for all of it.
 */
#define COBJMACROS
#include <stdarg.h>
#include <windef.h>
#include <winbase.h>
#include <objbase.h>
#include <oleauto.h>
#include <pathcch.h>

BOOL WINAPI ole32_DllMain(HINSTANCE, DWORD, LPVOID);
BOOL WINAPI combase_DllMain(HINSTANCE, DWORD, LPVOID);
HRESULT WINAPI ole32_DllGetClassObject(REFCLSID, REFIID, void **);
HRESULT WINAPI combase_DllGetClassObject(REFCLSID, REFIID, void **);

BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID r)
{
    if (why != DLL_PROCESS_ATTACH) return ole32_DllMain(h, why, r) && combase_DllMain(h, why, r);        /* (the clipboard needs the apartment) */
    return combase_DllMain(h, why, r) && ole32_DllMain(h, why, r);
}
HRESULT WINAPI DllGetClassObject(REFCLSID c, REFIID i, void **p)
{
    HRESULT r = ole32_DllGetClassObject(c, i, p);
    return r == CLASS_E_CLASSNOTAVAILABLE ? combase_DllGetClassObject(c, i, p) : r;
}
HRESULT WINAPI StringFromIID(REFIID i, LPOLESTR *s) { return StringFromCLSID(i, s); }

static FARPROC late(const char *fn)
{
    HMODULE m = GetModuleHandleA("OLEAUT32.DLL");
    if (!m) m = LoadLibraryA("OLEAUT32.DLL");
    return m ? GetProcAddress(m, fn) : NULL;
}
#define L(ret, name, fail, par, arg) \
    ret WINAPI name par { static ret (WINAPI *f) par; if (!f) f = (void *)late(#name); return f ? f arg : (fail); }
L(BSTR, SysAllocString, NULL, (const OLECHAR *s), (s))
L(BSTR, SysAllocStringLen, NULL, (const OLECHAR *s, UINT n), (s, n))
L(BSTR, SysAllocStringByteLen, NULL, (LPCSTR s, UINT n), (s, n))
L(UINT, SysStringLen, 0, (BSTR s), (s))
L(UINT, SysStringByteLen, 0, (BSTR s), (s))
void WINAPI SysFreeString(BSTR s) { void (WINAPI *f)(BSTR); if (s && (f = (void *)late("SysFreeString")) != NULL) f(s); }
L(HRESULT, SafeArrayDestroy, CO_E_DLLNOTFOUND, (SAFEARRAY *a), (a))
L(HRESULT, SafeArrayCopy, CO_E_DLLNOTFOUND, (SAFEARRAY *a, SAFEARRAY **b), (a, b))

/* KERNELBASE's: where the ending of a file's name begins; its end when there is none */
HRESULT WINAPI PathCchFindExtension(const WCHAR *path, SIZE_T size, const WCHAR **ext)
{
    const WCHAR *last = NULL; SIZE_T n;
    if (!path || !size || size > PATHCCH_MAX_CCH) { *ext = NULL; return E_INVALIDARG; }
    for (n = 0; path[n]; n++) {
        if (n + 1 >= size) { *ext = NULL; return E_INVALIDARG; }
        if (path[n] == '\\' || path[n] == ' ') last = NULL; else if (path[n] == '.') last = path + n;
    }
    *ext = last ? last : path + n;
    return S_OK;
}
