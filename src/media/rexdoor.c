/*
 * rexdoor.c - REXDOOR.DLL: the MCI devices of RetroExtender, as the system's
 *             own multimedia DLL sees them
 * by ages2001
 *
 * Copyright (C) 2026 ages2001.  This program is free software; you can
 * redistribute it and/or modify it under the terms of the GNU General Public
 * License version 2 as published by the Free Software Foundation.
 *
 * MCI's drivers are DLLs the registry names ("MPEGVideo = ..." in MCI32), and
 * WINMM.DLL loads them into the program that opens a film - any program, also
 * one that RetroExtender has not started.  The drivers themselves (Wine's
 * MCIAVI32 and MCIQTZ32) need DLLs that only RetroExtender can bring in; if
 * the registry named them, Windows would show a message box about a missing
 * DLL.  This one needs nothing but the system.  In a program that runs with
 * RetroExtender it leads on to the real driver, in others it says that the
 * device cannot be opened.
 *
 * The word behind the file name in the registry says which one: "avi", "mpeg".
 */
#include <windows.h>
#include <mmsystem.h>

typedef LRESULT (CALLBACK *DRV)(DWORD_PTR id, HDRVR h, UINT msg, LPARAM a, LPARAM b);
typedef struct { UINT id; LPCWSTR params; UINT table, type; } OPENP;           /* MCI_OPEN_DRIVER_PARMSW */
static const char *const g_dll[2] = {"mciavi32.dll", "mciqtz32.dll"};
static DRV g_drv[2];
static struct { DWORD_PTR id; DRV p; } g_open[64];

static DRV driver(int k)
{
    typedef HMODULE (WINAPI *NEED)(LPCSTR);
    HMODULE core, m; NEED need;
    if (g_drv[k]) return g_drv[k];
    core = GetModuleHandleA("REXCORE.DLL"); need = core ? (NEED)(void *)GetProcAddress(core, "RexNeedDll") : NULL;
    m = need ? need(g_dll[k]) : NULL;
    if (m && (g_drv[k] = (DRV)(void *)GetProcAddress(m, "DriverProc")) != NULL) { g_drv[k](0, 0, DRV_LOAD, 0, 0); g_drv[k](0, 0, DRV_ENABLE, 0, 0); }
    return g_drv[k];
}
LRESULT CALLBACK DriverProc(DWORD_PTR id, HDRVR h, UINT msg, LPARAM a, LPARAM b)
{
    int i; DRV p = NULL; LRESULT r; OPENP *o;
    switch (msg)
    {
    case DRV_LOAD: case DRV_FREE: case DRV_ENABLE: case DRV_DISABLE: return 1;
    case DRV_QUERYCONFIGURE: case DRV_CONFIGURE: return 0;
    case DRV_INSTALL: case DRV_REMOVE: return DRVCNF_OK;
    case DRV_OPEN:
        o = (OPENP *)b;
        if (!o) return -1;                              /* (the session: before any device) */
        p = driver(o->params && (o->params[0] | 32) == 'a' ? 0 : 1);
        r = p ? p(id, h, msg, a, b) : 0;
        for (i = 0; r && i < 64; i++) if (!g_open[i].p) { g_open[i].id = (DWORD_PTR)r; g_open[i].p = p; break; }
        return r;
    }
    for (i = 0; i < 64; i++) if (g_open[i].p && g_open[i].id == id) { p = g_open[i].p; break; }
    if (!p) return msg == DRV_CLOSE ? 1 : msg >= DRV_USER ? MCIERR_UNSUPPORTED_FUNCTION : 0;
    if (msg == DRV_CLOSE) g_open[i].p = NULL;
    return p(id, h, msg, a, b);
}
BOOL WINAPI DllMain(HINSTANCE i, DWORD why, LPVOID r) { return TRUE; }
