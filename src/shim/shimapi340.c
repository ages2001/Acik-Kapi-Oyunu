/*
 * shimapi340.c - RetroExtender shim, batch 340: what WPF's drawing asks for
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   winmm   timeBeginPeriod timeEndPeriod
 *       NT 3.1's clock ticks every 10 or 15 ms and cannot be made faster; its
 *       timeBeginPeriod only compares the number with the shortest and the
 *       longest it knows and refuses the others (read in its WINMM.DLL).  On
 *       every later system 1 ms is a valid wish, and programs ask for it without
 *       looking at timeGetDevCaps: WPF's render thread ends when it is refused
 *       (E_FAIL, "An unspecified error occurred on the render thread", an empty
 *       window).  A wish for less than the shortest period is one for the
 *       shortest here, one for more than the longest one for the longest.
 *       timeGetDevCaps goes on telling what the clock can do.
 *   d3d9    Direct3DCreate9Ex (Windows Vista)
 *       "Not available" is the documented answer of a system without display
 *       drivers of the Vista model; callers go on with Direct3DCreate9 then
 *       (WPF compares with exactly this code).
 */
#include <windows.h>
#include <mmsystem.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#ifndef REXAPI
#define REXAPI
#endif

static MMRESULT period340(const char *fn, UINT p)
{
    typedef MMRESULT (WINAPI *P)(UINT); typedef MMRESULT (WINAPI *PC)(LPTIMECAPS, UINT);
    P f = (P)rexl_proc("WINMM.DLL", fn); PC c = (PC)rexl_proc("WINMM.DLL", "timeGetDevCaps"); MMRESULT r; TIMECAPS t;
    if (!f) return MMSYSERR_NODRIVER;
    r = f(p);
    if (r != TIMERR_NOCANDO || !p || !c || c(&t, sizeof t)) return r;
    if (p < t.wPeriodMin) { static int told; if (!told) { told = 1; rexsh_trace(fn, "shorter than this clock can: its shortest", p, t.wPeriodMin); } return f(t.wPeriodMin); }
    return p > t.wPeriodMax ? f(t.wPeriodMax) : r;
}
REXAPI MMRESULT WINAPI rex_timeBeginPeriod(UINT p) { return period340("timeBeginPeriod", p); }
REXAPI MMRESULT WINAPI rex_timeEndPeriod(UINT p) { return period340("timeEndPeriod", p); }

REXAPI HRESULT WINAPI rex_Direct3DCreate9Ex(UINT sdk, void **out)
{
    (void)sdk; if (!out) return (HRESULT)0x8876086CL;         /* D3DERR_INVALIDCALL */
    *out = NULL;
    return (HRESULT)0x8876086AL;                                /* D3DERR_NOTAVAILABLE */
}
