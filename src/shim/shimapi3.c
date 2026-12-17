/*
 * shimapi3.c - RetroExtender missing-API implementations, batch 3
 * by ages2001
 *
 * Theme / DWM entry points that modern applications import but that are absent
 * (dwmapi.dll as a whole is Vista+) or missing specific functions on Windows XP
 * (the UxTheme buffered-paint and *Ex additions).  Each degrades gracefully so
 * the application runs with plain (unthemed / uncomposited) drawing instead of
 * failing to load.  Types are kept minimal and calls are resolved dynamically
 * so this builds without the newer SDK theme headers, on both toolchains.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI
#ifndef S_OK
#define S_OK 0L
#endif

typedef void *REX_HTHEME;
typedef void *REX_HPAINTBUFFER;
typedef void *REX_HANIMBUFFER;

/* ---- DWM (whole dwmapi.dll is Vista+) ----------------------------------- */
REXAPI LONG WINAPI
rex_DwmSetWindowAttribute(HWND h, DWORD attr, LPCVOID pv, DWORD cb)
{ (void)h;(void)attr;(void)pv;(void)cb; return S_OK; }   /* accept, do nothing */

REXAPI LONG WINAPI
rex_DwmIsCompositionEnabled(BOOL *enabled)
{ if (enabled) *enabled = FALSE; return S_OK; }           /* no composition    */

REXAPI LONG WINAPI
rex_DwmExtendFrameIntoClientArea(HWND h, const void *margins)
{ (void)h;(void)margins; return S_OK; }

/* ---- UxTheme additions missing on XP ------------------------------------ */
typedef LONG (WINAPI *PFN_DTT)(REX_HTHEME, HDC, int, int, LPCWSTR, int, DWORD,
                               LPRECT, const void *);
REXAPI LONG WINAPI
rex_DrawThemeTextEx(REX_HTHEME th, HDC dc, int part, int state, LPCWSTR text,
                    int cch, DWORD flags, LPRECT rc, const void *opts)
{
    /* Fall back to the plain DrawThemeText present on XP. */
    HMODULE ux = GetModuleHandleA("uxtheme.dll");
    (void)opts;
    if (ux) {
        PFN_DTT p = (PFN_DTT)GetProcAddress(ux, "DrawThemeText");
        if (p) return p(th, dc, part, state, text, cch, flags, rc, NULL);
    }
    return S_OK;
}

REXAPI LONG WINAPI
rex_GetThemeTransitionDuration(REX_HTHEME th, int part, int s1, int s2,
                               int prop, DWORD *out)
{ (void)th;(void)part;(void)s1;(void)s2;(void)prop; if (out) *out = 0; return S_OK; }

/* Buffered-paint animation (Vista+) - report "nothing animating". */
REXAPI REX_HANIMBUFFER WINAPI
rex_BeginBufferedAnimation(HWND h, HDC dc, LPRECT target, int fmt,
                           void *paintp, void *animp, HDC *from, HDC *to)
{ (void)h;(void)dc;(void)target;(void)fmt;(void)paintp;(void)animp;
  if (from) *from = NULL; if (to) *to = NULL; return NULL; }
REXAPI LONG WINAPI
rex_EndBufferedAnimation(REX_HANIMBUFFER b, BOOL update)
{ (void)b;(void)update; return S_OK; }
REXAPI BOOL WINAPI
rex_BufferedPaintRenderAnimation(HWND h, HDC dc)
{ (void)h;(void)dc; return FALSE; }
REXAPI LONG WINAPI
rex_BufferedPaintStopAllAnimations(HWND h)
{ (void)h; return S_OK; }
REXAPI LONG WINAPI rex_BufferedPaintInit(void)   { return S_OK; }
REXAPI LONG WINAPI rex_BufferedPaintUnInit(void) { return S_OK; }
