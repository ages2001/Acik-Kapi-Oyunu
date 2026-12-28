/*
 * mshtml_late.c - RetroExtender: what Wine's MSHTML.DLL wants of other DLLs
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Functions the URLMON, SHLWAPI and INETCOMM of these systems do not have.
 * Pages saved as one file (.MHT, INETCOMM's part) are not shown.
 */
#include <windows.h>
#include <objbase.h>

HRESULT WINAPI ObtainUserAgentString(DWORD opt, LPSTR ua, DWORD *size);

HRESULT WINAPI MapBrowserEmulationModeToUserAgent(const void *arg, WCHAR **ret)
{
    char a[1024]; DWORD n = sizeof a; int k; HRESULT hr;
    (void)arg; *ret = NULL;
    hr = ObtainUserAgentString(0, a, &n); if (FAILED(hr)) return hr;
    k = MultiByteToWideChar(CP_ACP, 0, a, -1, NULL, 0);
    if (!(*ret = CoTaskMemAlloc(k * sizeof(WCHAR)))) return E_OUTOFMEMORY;
    MultiByteToWideChar(CP_ACP, 0, a, -1, *ret, k);
    return S_OK;
}
BOOL WINAPI GetMIMETypeSubKeyW(LPCWSTR type, LPWSTR buf, DWORD cap)
{
    static const WCHAR head[] = L"MIME\\Database\\Content Type\\";
    if ((DWORD)(lstrlenW(head) + lstrlenW(type)) >= cap) { if (cap) buf[0] = 0; return FALSE; }
    lstrcpyW(buf, head); lstrcatW(buf, type);
    return TRUE;
}
HRESULT WINAPI MimeOleObjectFromMoniker(void *bc, void *mon, void *mbc, REFIID iid, void **out, void **mk)
{
    (void)bc; (void)mon; (void)mbc; (void)iid; if (out) *out = NULL; if (mk) *mk = NULL;
    return E_NOTIMPL;
}
