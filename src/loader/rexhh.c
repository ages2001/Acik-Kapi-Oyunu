/*
 * RetroExtender - HH\HH.EXE: opens a compiled HTML help file (.CHM) on a
 * Windows without Microsoft's HH.EXE.
 *
 * Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 as published
 * by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
 * for more details.
 *
 *   HH [-mapid N] file.chm[::/topic.htm][>window]
 *
 * The window, the contents, the index and the search are HHCTRL.OCX's (from
 * Wine, src/wine/hhctrl.ocx.patch), the pages MSHTML.DLL's.  REXCORE starts
 * this program for "hh.exe" (7-Zip's F1), REXLDR for a .CHM file.
 */
#include <windows.h>

typedef int (WINAPI *DOWINMAIN)(HINSTANCE, LPSTR);

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show)
{
    HMODULE m = LoadLibraryA("HHCTRL.OCX"); DOWINMAIN f = m ? (DOWINMAIN)GetProcAddress(m, (LPCSTR)13) : NULL; char t[200];
    (void)prev; (void)show;
    if (f) { while (*cmd == ' ') cmd++; if (*cmd) return f(inst, cmd); return 0; }
    wsprintfA(t, "The help window could not be made: HHCTRL.OCX was not loaded (error %lu).", GetLastError());
    MessageBoxA(NULL, t, "HTML Help", MB_OK | MB_ICONEXCLAMATION);
    return 1;
}
