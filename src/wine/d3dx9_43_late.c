/*
 * d3dx9_43_late.c - what D3DX9 takes from WINDOWSCODECS.DLL, found when a picture is read
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Wine loads WINDOWSCODECS.DLL at the first call (DELAYIMPORTS); so does this.
 */
#include <stdarg.h>
#include <windef.h>
#include <winbase.h>

HRESULT WINAPI WICCreateImagingFactory_Proxy(UINT v, void **o)
{
    static HMODULE m; HRESULT (WINAPI *f)(UINT, void **);
    if (!m) m = LoadLibraryA("windowscodecs.dll");
    f = m ? (void *)GetProcAddress(m, "WICCreateImagingFactory_Proxy") : NULL;
    *o = NULL;
    return f ? f(v, o) : HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND);
}
