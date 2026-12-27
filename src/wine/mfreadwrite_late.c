/*
 * mfreadwrite_late.c - functions MFREADWRITE.DLL asks for only when it writes
 * by the Retro Driver Consortium (initial development: ages2001)
 */
#include <stdarg.h>
#include <windef.h>
#include <winbase.h>
#include <winerror.h>
#include <objbase.h>

HRESULT WINAPI MFCreatePresentationClock(void **clock)
{
    static HRESULT (WINAPI *f)(void **);
    if (!f) { HMODULE m = LoadLibraryA("mf.dll"); if (m) f = (void *)GetProcAddress(m, "MFCreatePresentationClock"); }
    if (f) return f(clock);
    if (clock) *clock = NULL;
    return E_NOTIMPL;
}
/* (Windows 8's: the last dot behind the last backslash, else the end) */
HRESULT WINAPI PathCchFindExtension(const WCHAR *path, SIZE_T cch, const WCHAR **ext)
{
    const WCHAR *dot = NULL;
    if (!ext) return E_INVALIDARG;
    *ext = NULL;
    if (!path || !cch) return E_INVALIDARG;
    for (; *path; path++) { if (*path == '\\' || *path == ' ') dot = NULL; else if (*path == '.') dot = path; }
    *ext = dot ? dot : path;
    return S_OK;
}
