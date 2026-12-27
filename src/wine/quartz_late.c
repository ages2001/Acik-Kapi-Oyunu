/*
 * quartz_late.c - DDRAW.DLL and DSOUND.DLL loaded when QUARTZ.DLL needs them:
 *                 for a video mixing renderer, for the first sound
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Most films need neither, and on a system without DirectX they are
 * RetroExtender's REXDX.DLL, which is not beside every DLL.
 */
#include <stdarg.h>
#include <windef.h>
#include <winbase.h>
#include <wingdi.h>
#include <winuser.h>
#include <mmsystem.h>
#include <ddraw.h>
#include <dsound.h>

HRESULT WINAPI DirectDrawCreateEx(GUID *driver, void **out, REFIID iid, IUnknown *outer)
{
    typedef HRESULT (WINAPI *P)(GUID *, void **, REFIID, IUnknown *);
    static P f;
    if (!f) { HMODULE m = LoadLibraryA("ddraw.dll"); if (m) f = (P)GetProcAddress(m, "DirectDrawCreateEx"); }
    if (f) return f(driver, out, iid, outer);
    if (out) *out = NULL;
    return DDERR_NODIRECTDRAWSUPPORT;
}
/* (DirectX 8's function; the one of all versions makes the same object for what the renderer does) */
HRESULT WINAPI DirectSoundCreate8(const GUID *dev, IDirectSound8 **out, IUnknown *outer)
{
    typedef HRESULT (WINAPI *P)(const GUID *, IDirectSound8 **, IUnknown *);
    static P f;
    if (!f) {
        HMODULE m = LoadLibraryA("dsound.dll");
        if (m && !(f = (P)GetProcAddress(m, "DirectSoundCreate8"))) f = (P)GetProcAddress(m, "DirectSoundCreate");
    }
    if (f) return f(dev, out, outer);
    if (out) *out = NULL;
    return DSERR_NODRIVER;
}
