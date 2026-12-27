/*
 * cabinet_late.c - CABINET.DLL from Wine: its version
 * by the Retro Driver Consortium (initial development: ages2001) - GPL-2.0
 *
 * Wine's DllGetVersion asks SHLWAPI's helper, which reads the version of the
 * DLL's own resource.  Told here: that of Windows 2000's CABINET.DLL.
 */
#include <windows.h>
#include <shlwapi.h>

HRESULT WINAPI DllGetVersion(DLLVERSIONINFO *v)
{
    if (!v || v->cbSize < sizeof(*v)) return E_INVALIDARG;
    v->dwMajorVersion = 5; v->dwMinorVersion = 0; v->dwBuildNumber = 2147; v->dwPlatformID = DLLVER_PLATFORM_NT;
    if (v->cbSize >= sizeof(DLLVERSIONINFO2)) { ((DLLVERSIONINFO2 *)v)->dwFlags = 0; ((DLLVERSIONINFO2 *)v)->ullVersion = MAKEDLLVERULL(5, 0, 2147, 1); }
    return S_OK;
}
