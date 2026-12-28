/*
 * RetroExtender - REXSHIM: the end of a process on Windows NT 3.x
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
 *   kernel32  ExitProcess (Windows NT 3.1, 3.5 and 3.51)
 *
 * ExitProcess ends the other threads of the process where they are, tells the
 * DLLs, and ends the process.  Windows NT 3.x does it without looking: a thread
 * that was ended inside a DLL's start or end, or while it had the heap, keeps
 * its lock, and the DLLs' code that comes after waits for it for ever.
 * Measured on NT 3.1 without RetroExtender (probe src/test/endtst.c): of 60
 * processes that end while their threads come and go, 5 stayed.  And a thread
 * that was just being made is the last one to go: the process's result is then
 * that thread's, C000004Bh instead of the number given to ExitProcess, and
 * the console window it was in stayed open with nobody in it.
 *
 * From Windows Vista on the loader and the heap of the process are taken
 * first, and the others are ended after that; the same is done here.  Then the
 * others are waited for: NtTerminateProcess is asked until it says that there
 * is none left (STATUS_NOTHING_TO_TERMINATE; NT 3.1 says 0 then, and
 * 40000001h while there are some: measured).  The rest is the system's
 * ExitProcess.  (Not all of it is cured: in one of about 300 of the probe's
 * processes the console window still stays open; every one of them ends, with
 * the right result.)
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#define REXAPI

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

void rexsh_delmark_all(void);
REXAPI void WINAPI rex_ExitProcess(UINT code)
{
#ifndef _WIN64
    static LONG ending; DWORD v = GetVersion();
    if (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3 && !InterlockedExchange(&ending, 1)) {
        typedef LONG (WINAPI *WM)(void); typedef LONG (WINAPI *TP)(HANDLE, LONG); typedef BOOL (WINAPI *LH)(HANDLE);
        WM wait = (WM)rexl_proc("NTDLL.DLL", "NtWaitForProcessMutant"); TP term = (TP)rexl_proc("NTDLL.DLL", "NtTerminateProcess");
        LH lock = (LH)rexl_proc("NTDLL.DLL", "RtlLockHeap"); LONG r = 0, none = HIBYTE(LOWORD(v)) < 50 ? 0 : 0x122; int i;
        rexsh_delmark_all();                               /* files that are marked for deletion (shimapi207.c) */
        if (term) {
            if (wait) wait();                              /* the loader: no thread is in a DLL's start or end */
            if (lock) lock(GetProcessHeap());
            for (i = 0; i < 60; i++) {                     /* (at most 60 ticks of the clock) */
                r = term(NULL, (LONG)code);
                if (r == none || r < 0) break;
                Sleep(i ? 1 : 0);
            }
            rexsh_trace("process end: the other threads are gone", "", (DWORD)i, (DWORD)r);
        }
    }
#endif
    ExitProcess(code);                                     /* (this thread has both locks and gets them again) */
}
