/*
 * rexdoor.c - REXDOOR.DLL: the MCI devices of RetroExtender, as the system's
 *             own multimedia DLL sees them
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001.  This program is free software; you can
 * redistribute it and/or modify it under the terms of the GNU General Public
 * License version 2 as published by the Free Software Foundation.
 *
 * MCI's drivers are DLLs the registry names ("MPEGVideo = ..." in MCI32), and
 * WINMM.DLL loads them into the program that opens a film - any program, also
 * one that RetroExtender has not started (NT's own Media Player).  The driver
 * itself (Wine's MCIQTZ32, on DirectShow) needs DLLs that only RetroExtender
 * can bring in; if the registry named it, Windows would show a message box
 * about a missing DLL.  This one needs nothing but the system: it asks
 * REXCORE.DLL for the driver - the one of the running program, or the one in
 * RetroExtender's folder - and leads on to it.
 *
 * The registry names the copy in <RetroExtender>\ROSRT\ (REXSHIM, batch 281).
 * The word "avi" behind the file name makes the device an AVIVideo one.
 */
#include <windows.h>
#include <mmsystem.h>

typedef LRESULT (CALLBACK *DRV)(DWORD_PTR id, HDRVR h, UINT msg, LPARAM a, LPARAM b);
static HINSTANCE g_me;
static DRV g_drv;

static DRV driver(void)
{
    typedef HMODULE (WINAPI *NEED)(LPCSTR);
    HMODULE core, m; NEED need; char own[MAX_PATH]; int k, n = 0; UINT em;
    if (g_drv) return g_drv;
    core = GetModuleHandleA("REXCORE.DLL");
    if (!core && (k = (int)GetModuleFileNameA(g_me, own, MAX_PATH - 16)) > 0) {       /* <REX>\ROSRT\REXDOOR.DLL */
        while (k > 0 && n < 2) if (own[--k] == '\\') n++;
        if (n == 2) {
            lstrcpyA(own + k, "\\REXCORE.DLL"); em = SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
            core = LoadLibraryA(own); SetErrorMode(em);
        }
    }
    need = core ? (NEED)(void *)GetProcAddress(core, "RexNeedDll") : NULL;
    m = need ? need("mciqtz32.dll") : NULL;
    if (m && (g_drv = (DRV)(void *)GetProcAddress(m, "DriverProc")) != NULL) { g_drv(0, 0, DRV_LOAD, 0, 0); g_drv(0, 0, DRV_ENABLE, 0, 0); }
    return g_drv;
}
LRESULT CALLBACK DriverProc(DWORD_PTR id, HDRVR h, UINT msg, LPARAM a, LPARAM b)
{
    DRV p;
    switch (msg)
    {
    case DRV_LOAD: case DRV_FREE: case DRV_ENABLE: case DRV_DISABLE: return 1;
    case DRV_QUERYCONFIGURE: case DRV_CONFIGURE: return 0;
    case DRV_INSTALL: case DRV_REMOVE: return DRVCNF_OK;
    case DRV_OPEN:
        if (!b) return -1;                              /* (the session: before any device) */
        p = driver();
        return p ? p(id, h, msg, a, b) : 0;
    }
    if (g_drv && id && id != (DWORD_PTR)-1) return g_drv(id, h, msg, a, b);
    return msg == DRV_CLOSE ? 1 : msg >= DRV_USER ? MCIERR_UNSUPPORTED_FUNCTION : 0;
}
BOOL WINAPI DllMain(HINSTANCE i, DWORD why, LPVOID r) { if (why == DLL_PROCESS_ATTACH) g_me = i; return TRUE; }
