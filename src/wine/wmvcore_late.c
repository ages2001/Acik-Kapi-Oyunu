/*
 * wmvcore_late.c - the reader behind WMVCORE.DLL: REXMEDIA.DLL's, loaded when
 *                  a program makes the first one
 * by the Retro Driver Consortium (initial development: ages2001)
 */
#include <stdarg.h>
#include <windef.h>
#include <winbase.h>
#include <unknwn.h>

HRESULT WINAPI winegstreamer_create_wm_sync_reader(IUnknown *outer, void **out)
{
    typedef HRESULT (WINAPI *P)(IUnknown *, void **);
    static P f;
    if (!f) { HMODULE m = LoadLibraryA("rexmedia.dll"); if (m) f = (P)GetProcAddress(m, "winegstreamer_create_wm_sync_reader"); }
    if (f) return f(outer, out);
    if (out) *out = NULL;
    return HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND);
}
