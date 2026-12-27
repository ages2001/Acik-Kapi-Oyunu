/*
 * mf_late.c - functions MF.DLL asks for only now and then: a film from the
 *             network
 * by the Retro Driver Consortium (initial development: ages2001)
 */
#include <stdarg.h>
#include <windef.h>
#include <winbase.h>
#include <winerror.h>
#include <objbase.h>

HRESULT WINAPI URLOpenBlockingStreamW(IUnknown *caller, LPCWSTR url, IStream **out, DWORD res, void *cb)
{
    static HRESULT (WINAPI *f)(IUnknown *, LPCWSTR, IStream **, DWORD, void *);
    if (!f) { HMODULE m = LoadLibraryA("urlmon.dll"); if (m) f = (void *)GetProcAddress(m, "URLOpenBlockingStreamW"); }
    if (f) return f(caller, url, out, res, cb);
    if (out) *out = NULL;
    return E_NOTIMPL;
}
/* (the enhanced video renderer's) */
HRESULT WINAPI MFCreateVideoSampleAllocator(REFIID iid, void **out)
{
    static HRESULT (WINAPI *f)(REFIID, void **);
    if (!f) { HMODULE m = LoadLibraryA("evr.dll"); if (m) f = (void *)GetProcAddress(m, "MFCreateVideoSampleAllocator"); }
    if (f) return f(iid, out);
    if (out) *out = NULL;
    return E_NOTIMPL;
}
