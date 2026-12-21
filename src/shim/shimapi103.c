/*
 * RetroExtender - REXSHIM: FormatMessage for HRESULTs of Win32 errors
 * before Windows 2000.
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
 * A Win32 error carried as an HRESULT (0x8007xxxx, HRESULT_FROM_WIN32) has
 * its text in the system's message table from Windows 2000 on; NT 3.x / 4.0
 * find no message for it (measured on NT 3.1: 7-Zip showed "Error
 * #80070003" where Windows shows "The system cannot find the path
 * specified.").  The system's text of the Win32 error is given then.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI

static DWORD win32of103(DWORD fl, DWORD id)
{
    if (!(fl & FORMAT_MESSAGE_FROM_SYSTEM) || (fl & FORMAT_MESSAGE_FROM_STRING)) return 0;
    if ((id & 0xFFFF0000UL) != 0x80070000UL) return 0;
    return id & 0xFFFF;
}
REXAPI DWORD WINAPI rex_FormatMessageW(DWORD fl, LPCVOID src, DWORD id, DWORD lang, LPWSTR buf, DWORD n, va_list *args)
{
    DWORD r = FormatMessageW(fl, src, id, lang, buf, n, args), w;
    if (!r && (w = win32of103(fl, id)) != 0) {
        DWORD e = GetLastError();
        r = FormatMessageW(fl & ~FORMAT_MESSAGE_FROM_HMODULE, NULL, w, lang, buf, n, args);
        if (!r) SetLastError(e);
    }
    return r;
}
REXAPI DWORD WINAPI rex_FormatMessageA(DWORD fl, LPCVOID src, DWORD id, DWORD lang, LPSTR buf, DWORD n, va_list *args)
{
    DWORD r = FormatMessageA(fl, src, id, lang, buf, n, args), w;
    if (!r && (w = win32of103(fl, id)) != 0) {
        DWORD e = GetLastError();
        r = FormatMessageA(fl & ~FORMAT_MESSAGE_FROM_HMODULE, NULL, w, lang, buf, n, args);
        if (!r) SetLastError(e);
    }
    return r;
}
