/*
 * shimapi474.c - RetroExtender shim, batch 474: a class whose background
 *                brush its program deletes
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 as published
 * by the Free Software Foundation.
 *
 * Measured with the probe CLSBRUSH: on Windows 98 such a brush stays whatever
 * DeleteObject says; on XP it is gone and the windows of the class are
 * cleared white.  NT 3.x does not clear them at all then - what stood there
 * before stays - or, when a new brush gets the old one's number, clears them
 * with that one.  Neat Download Manager 1.4 gives its class a brush with
 * SetClassLong and deletes it with its first dialog: the dialogs' remains
 * stood in its window.  The class gets the white brush in that moment.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

static struct { ATOM a; HBRUSH b; } g_cb474[64]; static int g_n474, g_next474;
static CRITICAL_SECTION g_cs474; static LONG g_csi474;
static int nt3_474(void) { static int k = -1; if (k < 0) { DWORD v = GetVersion(); k = !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3; } return k; }
int rexsh_is_stock(HGDIOBJ o);                                   /* shimapi17.c */
/* the class a has the brush b now (a system colour's number, a stock brush or none: nothing to keep) */
void rexsh_class_brush(ATOM a, HBRUSH b)
{
    int i;
    if (!a || !nt3_474()) return;
    if ((ULONG_PTR)b <= 32 || rexsh_is_stock((HGDIOBJ)b)) b = NULL;
    if (!b && !g_n474) return;
    rexl_cs_once(&g_csi474, &g_cs474); EnterCriticalSection(&g_cs474);
    for (i = 0; i < g_n474 && g_cb474[i].a != a; i++) ;
    if (i == g_n474 && b) { if (g_n474 < 64) g_n474++; else { i = g_next474; g_next474 = (g_next474 + 1) & 63; } }
    if (i < g_n474) { g_cb474[i].a = a; g_cb474[i].b = b; }
    LeaveCriticalSection(&g_cs474);
}
void rexsh_class_brush_of(HWND h, HBRUSH b) { if (nt3_474()) rexsh_class_brush((ATOM)GetClassWord(h, -32 /* GCW_ATOM */), b); }
static BOOL CALLBACK white474(HWND h, LPARAM l)
{
    ATOM *a = (ATOM *)l; DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid); if (pid != GetCurrentProcessId()) return TRUE;
    if (*a && (ATOM)GetClassWord(h, -32 /* GCW_ATOM */) == *a) { SetClassLongA(h, -10 /* GCL_HBRBACKGROUND */, (LONG)(ULONG_PTR)GetStockObject(WHITE_BRUSH)); *a = 0; return FALSE; }
    if (!(GetWindowLongA(h, GWL_STYLE) & WS_CHILD)) EnumChildWindows(h, (WNDENUMPROC)white474, l);
    return *a != 0;
}
/* the object is about to be deleted (a brush without a window of its class yet: NT's own way, as before) */
void rexsh_brush_goes(HGDIOBJ o)
{
    ATOM a; int i;
    if (!g_n474 || !o) return;
    for (;;) {
        a = 0; EnterCriticalSection(&g_cs474);
        for (i = 0; i < g_n474; i++) if (g_cb474[i].b == (HBRUSH)o) { a = g_cb474[i].a; g_cb474[i].b = NULL; break; }
        LeaveCriticalSection(&g_cs474);
        if (!a) return;
        EnumWindows((WNDENUMPROC)white474, (LPARAM)&a);
    }
}
