/*
 * RetroExtender - the entry of REX's own DLLs built with Open Watcom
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
 * When a process ends, Windows ends its other threads where they are and then
 * tells the DLLs.  Open Watcom's library gives its memory and its files back
 * there, under its own locks - and a thread that was ended while it was coming
 * or going holds one of them for ever: the program never ends.  Measured on
 * Windows NT 3.1: git.exe, started again and again by Visual Studio Code, stood
 * in REXCORE's __AccessSemaphore, the lock's owner a thread that was no more.
 * Windows gives everything back by itself then, so the library is not asked:
 * only the DLL's own DllMain.  (A DLL that is unloaded while the process goes
 * on - "end" is NULL - goes the whole way.)
 */
#include <windows.h>

BOOL WINAPI DllMainCRTStartup(HINSTANCE h, DWORD why, LPVOID end);
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID end);

BOOL WINAPI RexDllStart(HINSTANCE h, DWORD why, LPVOID end)
{
    if (why == DLL_PROCESS_DETACH && end) return DllMain(h, why, end);
    return DllMainCRTStartup(h, why, end);
}
