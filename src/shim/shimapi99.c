/*
 * RetroExtender - REXSHIM: PathIsDirectoryEmpty, NtSignalAndWaitForSingleObject.
 *
 * Copyright (C) 2026 ages2001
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
 * Measured with ImDisk Toolkit on Windows NT 3.1: MountImg.exe and
 * RamDiskUI.exe import SHLWAPI's PathIsDirectoryEmptyW (NT 3.1 has no
 * SHLWAPI.DLL; "Entry Point Not Found"), RamDyn32.exe imports NTDLL's
 * NtSignalAndWaitForSingleObject (not in NT 3.1's NTDLL).
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI

/* a folder with nothing in it but "." and ".."; FALSE for a file or a
 * missing folder, as SHLWAPI answers */
REXAPI BOOL WINAPI rex_PathIsDirectoryEmptyW(LPCWSTR p)
{
    WCHAR m[MAX_PATH + 4]; WIN32_FIND_DATAW fd; HANDLE h; int n; BOOL empty = TRUE;
    DWORD a;
    if (!p || (n = lstrlenW(p)) == 0 || n > MAX_PATH - 3) return FALSE;
    a = GetFileAttributesW(p);
    if (a == 0xFFFFFFFFUL || !(a & FILE_ATTRIBUTE_DIRECTORY)) return FALSE;
    lstrcpyW(m, p);
    if (m[n - 1] != '\\' && m[n - 1] != '/') m[n++] = '\\';
    m[n++] = '*'; m[n++] = '.'; m[n++] = '*'; m[n] = 0;
    h = FindFirstFileW(m, &fd);
    if (h == INVALID_HANDLE_VALUE) return TRUE;
    do {
        if (fd.cFileName[0] == '.' && (!fd.cFileName[1] || (fd.cFileName[1] == '.' && !fd.cFileName[2]))) continue;
        empty = FALSE;
        break;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return empty;
}
REXAPI BOOL WINAPI rex_PathIsDirectoryEmptyA(LPCSTR p)
{
    WCHAR w[MAX_PATH];
    if (!p || !MultiByteToWideChar(CP_ACP, 0, p, -1, w, MAX_PATH)) return FALSE;
    return rex_PathIsDirectoryEmptyW(w);
}

/* NtSignalAndWaitForSingleObject: signal (event, mutex or semaphore), then
 * wait - the two steps apart, not as one, where the kernel cannot do it.
 * The time-out is NT's: 100 ns units, negative = relative, NULL = none. */
REXAPI LONG WINAPI rex_NtSignalAndWaitForSingleObject(HANDLE sig, HANDLE w, BOOLEAN alertable, PLARGE_INTEGER t)
{
    DWORD ms = INFINITE, r;
    if (t) {
        if (t->QuadPart < 0) {
            LONGLONG v = -t->QuadPart / 10000;
            ms = v >= 0xFFFFFFFELL ? 0xFFFFFFFEUL : (DWORD)v;
        } else ms = 0;   /* an absolute time already reached or not: checked once */
    }
    if (!SetEvent(sig) && !ReleaseMutex(sig) && !ReleaseSemaphore(sig, 1, NULL))
        return (LONG)0xC0000008L;                                    /* STATUS_INVALID_HANDLE */
    r = WaitForSingleObjectEx(w, ms, alertable);
    if (r == WAIT_OBJECT_0) return 0;
    if (r == WAIT_ABANDONED) return 0x80L;                           /* STATUS_ABANDONED_WAIT_0 */
    if (r == WAIT_TIMEOUT) return 0x102L;                            /* STATUS_TIMEOUT */
    if (r == WAIT_IO_COMPLETION) return 0xC0L;                       /* STATUS_USER_APC */
    return (LONG)0xC0000008L;
}
