/*
 * RetroExtender - REXSHIM: SHELL32 helpers newer than the system's.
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
 * Measured on NT 3.1: Process Explorer 17 delay-loads SHELL32's IsNetDrive
 * (Windows 95 / NT 4.0 and later) and ended with exception c06d007f
 * (delay-load procedure not found) - no window.  IsNetDrive(drive) tells
 * whether drive number DRIVE (0 = A:) is a network drive: what the system's
 * GetDriveType says for its root.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI

REXAPI int WINAPI rex_IsNetDrive(int drive)
{
    typedef int (WINAPI *P)(int);
    HMODULE m = GetModuleHandleA("SHELL32.DLL"), self = GetModuleHandleA("REXSHIM.DLL");
    char root[4];
    if (m) {
        P h = (P)GetProcAddress(m, "IsNetDrive");
        MEMORY_BASIC_INFORMATION mi;
        if (h && !(self && VirtualQuery((LPCVOID)h, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self)) return h(drive);
    }
    if (drive < 0 || drive > 25) return 0;
    root[0] = (char)('A' + drive); root[1] = ':'; root[2] = '\\'; root[3] = 0;
    return GetDriveTypeA(root) == DRIVE_REMOTE;
}
