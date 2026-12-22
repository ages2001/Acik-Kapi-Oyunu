/*
 * quartz_late.c - DDRAW.DLL loaded when a program asks QUARTZ.DLL for a
 *                 video mixing renderer
 * by ages2001
 */
#include <stdarg.h>
#include <windef.h>
#include <winbase.h>
#include <wingdi.h>
#include <winuser.h>
#include <ddraw.h>

HRESULT WINAPI DirectDrawCreateEx(GUID *driver, void **out, REFIID iid, IUnknown *outer)
{
    typedef HRESULT (WINAPI *P)(GUID *, void **, REFIID, IUnknown *);
    static P f;
    if (!f) { HMODULE m = LoadLibraryA("ddraw.dll"); if (m) f = (P)GetProcAddress(m, "DirectDrawCreateEx"); }
    if (f) return f(driver, out, iid, outer);
    if (out) *out = NULL;
    return DDERR_NODIRECTDRAWSUPPORT;
}
