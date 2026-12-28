/*
 * shimapi450.c - RetroExtender shim, batch 450: a function every Windows NT has and Windows 95 has not
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   kernel32  VerifyConsoleIoHandle    is this a handle of the console?
 *
 * MSVCRT.DLL of Wine 11 imports it (reading from a handle, _isatty).  Without it the
 * loader of Windows 95 refuses that DLL (error 31), and with it the common controls,
 * GDI+, Uniscribe and most prepared programs (measured on Windows 95 RTM).
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#define REXAPI

REXAPI BOOL WINAPI rex_VerifyConsoleIoHandle(HANDLE h)
{
    typedef BOOL (WINAPI *P)(HANDLE); P f = (P)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "VerifyConsoleIoHandle"); DWORD m, e = GetLastError(); BOOL r;
    if (f) return f(h);
    r = h && h != INVALID_HANDLE_VALUE && GetConsoleMode(h, &m);          /* (input and output of a console have a mode, files, pipes and NUL have none) */
    SetLastError(e); return r != 0;
}
