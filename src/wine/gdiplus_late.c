/*
 * gdiplus_late.c - WINDOWSCODECS.DLL loaded when GDI+ first reads or writes a picture file
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Wine's GDIPLUS imports the two functions "delayed".  Here they are found at
 * the first call: most programs only draw, and the codecs with their
 * libraries are 2 MB.  Where Windows has no WINDOWSCODECS.DLL REXCORE takes
 * RetroExtender's.
 */
#include <stdarg.h>
#include <windef.h>
#include <winbase.h>
#include <objbase.h>
#include <wincodec.h>

static FARPROC late(const char *name)
{
    static HMODULE m;
    if (!m) m = LoadLibraryW(L"windowscodecs.dll");
    return m ? GetProcAddress(m, name) : NULL;
}
HRESULT WINAPI WICCreateImagingFactory_Proxy(UINT version, IWICImagingFactory **factory)
{
    static HRESULT (WINAPI *f)(UINT, IWICImagingFactory **);
    if (!f) f = (void *)late("WICCreateImagingFactory_Proxy");
    if (f) return f(version, factory);
    if (factory) *factory = NULL;
    return HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND);
}
HRESULT WINAPI WICConvertBitmapSource(REFWICPixelFormatGUID format, IWICBitmapSource *source, IWICBitmapSource **out)
{
    static HRESULT (WINAPI *f)(REFWICPixelFormatGUID, IWICBitmapSource *, IWICBitmapSource **);
    if (!f) f = (void *)late("WICConvertBitmapSource");
    if (f) return f(format, source, out);
    if (out) *out = NULL;
    return HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND);
}
