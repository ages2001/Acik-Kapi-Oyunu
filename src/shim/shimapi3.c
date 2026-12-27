/*
 * shimapi3.c - RetroExtender missing-API implementations, batch 3
 * by the Retro Driver Consortium (initial development: ages2001)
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



/* ---- UxTheme additions missing on XP ------------------------------------ */
/* DrawThemeTextEx, GetThemeTransitionDuration, the buffers and Begin-/EndBufferedAnimation: shimapi238.c */
REXAPI BOOL WINAPI
rex_BufferedPaintRenderAnimation(HWND h, HDC dc)
{ (void)h;(void)dc; return FALSE; }
REXAPI LONG WINAPI
rex_BufferedPaintStopAllAnimations(HWND h)
{ (void)h; return S_OK; }
REXAPI LONG WINAPI rex_BufferedPaintInit(void)   { return S_OK; }
REXAPI LONG WINAPI rex_BufferedPaintUnInit(void) { return S_OK; }
