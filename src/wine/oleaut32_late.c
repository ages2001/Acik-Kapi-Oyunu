/*
 * oleaut32_late.c - functions OLEAUT32.DLL (Wine) needs seldom, found at the first call
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Pictures in PNG, GIF and JPEG (WINDOWSCODECS), pictures from an address
 * (URLMON) and property pages (COMCTL32): a program that only wants strings
 * and VARIANTs does not bring these three DLLs in.
 */
#define COBJMACROS
#include <stdarg.h>
#include <windef.h>
#include <winbase.h>
#include <winuser.h>
#include <objbase.h>
#include <urlmon.h>
#include <commctrl.h>
#include <wincodec.h>

static FARPROC late(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll);
    if (!m) m = LoadLibraryA(dll);
    return m ? GetProcAddress(m, fn) : NULL;
}
HRESULT WINAPI WICCreateImagingFactory_Proxy(UINT version, IWICImagingFactory **factory)
{
    HRESULT (WINAPI *f)(UINT, IWICImagingFactory **) = (void *)late("WINDOWSCODECS.DLL", "WICCreateImagingFactory_Proxy");
    *factory = NULL;
    return f ? f(version, factory) : CO_E_DLLNOTFOUND;
}
HRESULT WINAPI WICConvertBitmapSource(REFWICPixelFormatGUID format, IWICBitmapSource *source, IWICBitmapSource **out)
{
    HRESULT (WINAPI *f)(REFWICPixelFormatGUID, IWICBitmapSource *, IWICBitmapSource **) = (void *)late("WINDOWSCODECS.DLL", "WICConvertBitmapSource");
    *out = NULL;
    return f ? f(format, source, out) : CO_E_DLLNOTFOUND;
}
HRESULT WINAPI CreateURLMoniker(IMoniker *base, const WCHAR *url, IMoniker **out)
{
    HRESULT (WINAPI *f)(IMoniker *, const WCHAR *, IMoniker **) = (void *)late("URLMON.DLL", "CreateURLMoniker");
    if (out) *out = NULL;
    return f ? f(base, url, out) : CO_E_DLLNOTFOUND;
}
HRESULT WINAPI CoInternetParseUrl(const WCHAR *url, PARSEACTION act, DWORD flags, WCHAR *res, DWORD size, DWORD *need, DWORD reserved)
{
    HRESULT (WINAPI *f)(const WCHAR *, PARSEACTION, DWORD, WCHAR *, DWORD, DWORD *, DWORD) = (void *)late("URLMON.DLL", "CoInternetParseUrl");
    return f ? f(url, act, flags, res, size, need, reserved) : CO_E_DLLNOTFOUND;
}
HPROPSHEETPAGE WINAPI CreatePropertySheetPageW(const PROPSHEETPAGEW *p)
{
    HPROPSHEETPAGE (WINAPI *f)(const PROPSHEETPAGEW *) = (void *)late("COMCTL32.DLL", "CreatePropertySheetPageW");
    return f ? f(p) : NULL;
}
INT_PTR WINAPI PropertySheetW(const PROPSHEETHEADERW *h)
{
    INT_PTR (WINAPI *f)(const PROPSHEETHEADERW *) = (void *)late("COMCTL32.DLL", "PropertySheetW");
    return f ? f(h) : -1;
}
