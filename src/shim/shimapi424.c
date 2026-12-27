/*
 * shimapi424.c - RetroExtender shim, batch 424: names of Windows Runtime types taken apart
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   wintypes  RoParseTypeName (Windows 8): the parts of a name with types in
 *             it, "IMap`2<String, IReference`1<Int32>>" is "IMap`2", "String",
 *             "IReference`1", "Int32".  .NET Native's SharedLibrary.dll (2.x)
 *             imports it and did not load.
 *             RoGetMetaDataFile, RoResolveNamespace (Windows 8): where the
 *             metadata of the system's types lies; these systems have none.
 */
#include <windows.h>
#include "rex.h"

HRESULT WINAPI rex_WindowsCreateString(LPCWSTR s, UINT n, PVOID *out);
HRESULT WINAPI rex_WindowsDeleteString(PVOID h);
LPCWSTR WINAPI rex_WindowsGetStringRawBuffer(PVOID h, UINT *n);
LPVOID WINAPI rex_CoTaskMemAlloc(DWORD n); void WINAPI rex_CoTaskMemFree(LPVOID p);
#define BAD424 ((HRESULT)0x8000001BL)                        /* RO_E_INVALID_METADATA_FILE's neighbour: not a type's name */

HRESULT WINAPI rex_RoParseTypeName(PVOID name, DWORD *count, PVOID **parts)
{
    UINT n, i, k = 0, a, b, depth = 0; const WCHAR *w; PVOID *p; HRESULT hr;
    if (!count || !parts) return E_INVALIDARG;
    *count = 0; *parts = NULL; w = rex_WindowsGetStringRawBuffer(name, &n); if (!n) return E_INVALIDARG;
    for (i = 0; i < n; i++) if (w[i] == '<' || w[i] == ',') k++;
    if ((p = (PVOID *)rex_CoTaskMemAlloc((k + 1) * sizeof *p)) == NULL) return E_OUTOFMEMORY;
    for (i = k = 0; i <= n; ) {
        for (a = i; a < n && w[a] == ' '; a++) ;
        for (i = a; i < n && w[i] != '<' && w[i] != ',' && w[i] != '>'; i++) ;
        for (b = i; b > a && w[b - 1] == ' '; b--) ;
        if (b == a || FAILED(hr = rex_WindowsCreateString(w + a, b - a, &p[k]))) goto bad; k++;
        while (i < n && w[i] == '>') { if (!depth) goto bad; depth--; i++; while (i < n && w[i] == ' ') i++; }
        if (i >= n) break;
        if (w[i] == '<') depth++; else if (w[i] != ',' || !depth) goto bad;
        i++;
    }
    if (depth) goto bad;
    *count = k; *parts = p; return S_OK;
bad:
    while (k > 0) rex_WindowsDeleteString(p[--k]); rex_CoTaskMemFree(p); return E_INVALIDARG;
}
HRESULT WINAPI rex_RoGetMetaDataFile(PVOID name, PVOID disp, PVOID *file, PVOID *import, DWORD *token)
{ (void)disp; if (!name) return E_INVALIDARG; if (file) *file = NULL; if (import) *import = NULL; if (token) *token = 0; return (HRESULT)0x8000000FL; }         /* RO_E_METADATA_NAME_NOT_FOUND */
HRESULT WINAPI rex_RoResolveNamespace(PVOID name, PVOID winmd, DWORD nd, const PVOID *dirs, DWORD *nf, PVOID **files, DWORD *ns, PVOID **subs)
{ (void)name; (void)winmd; (void)nd; (void)dirs; if (nf) *nf = 0; if (files) *files = NULL; if (ns) *ns = 0; if (subs) *subs = NULL; return (HRESULT)0x8000000FL; }
