/*
 * mfplat_late.c - functions of later Windows versions MFPLAT.DLL asks for
 *                 only now and then (a temporary file, a path from a URL)
 * by ages2001
 */
#include <stdarg.h>
#include <windef.h>
#include <winbase.h>
#include <winerror.h>

LONG WINAPI BCryptGenRandom(void *alg, UCHAR *buf, ULONG n, ULONG flags)
{
    static LONG (WINAPI *f)(void *, UCHAR *, ULONG, ULONG);
    if (!f) { HMODULE m = LoadLibraryA("bcrypt.dll"); if (m) f = (void *)GetProcAddress(m, "BCryptGenRandom"); }
    return f ? f(alg, buf, n, flags) : 0xC0000002L;               /* STATUS_NOT_IMPLEMENTED */
}
HRESULT WINAPI PathCreateFromUrlW(LPCWSTR url, LPWSTR path, DWORD *n, DWORD flags)
{
    static HRESULT (WINAPI *f)(LPCWSTR, LPWSTR, DWORD *, DWORD);
    if (!f) { HMODULE m = LoadLibraryA("shlwapi.dll"); if (m) f = (void *)GetProcAddress(m, "PathCreateFromUrlW"); }
    return f ? f(url, path, n, flags) : E_NOTIMPL;
}
/* (Windows 8's; for a file name behind a folder) */
HRESULT WINAPI PathCchAppend(WCHAR *path, SIZE_T cch, const WCHAR *more)
{
    int n, m;
    if (!path || !more) return E_INVALIDARG;
    n = lstrlenW(path); m = lstrlenW(more);
    while (m && *more == '\\') { more++; m--; }
    if (n + 1 + m + 1 > (int)cch) return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    if (n && path[n - 1] != '\\') path[n++] = '\\';
    lstrcpyW(path + n, more);
    return S_OK;
}
