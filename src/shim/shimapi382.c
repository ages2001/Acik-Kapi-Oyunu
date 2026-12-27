/*
 * shimapi382.c - RetroExtender shim, batch 382: the one window station and the
 *                one desktop of Windows 95, 98 and ME
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * USER32 of these systems exports the window station functions of Windows NT
 * without code: they say "not implemented" (error 120).  Programs go through
 * the stations and desktops to find the windows, though - Task Manager of
 * Windows XP listed no program at all.  There is one of each, they are called
 * WinSta0 and Default as on every Windows, and all windows are on it.  Two
 * functions have an answer of the system's own: GetThreadDesktop gives
 * 12345678h, which is therefore the desktop's handle here, and SetThreadDesktop
 * says yes to anything.  A name that is not there is refused (2), and so is
 * making a second station or desktop (50): that stays impossible.
 *
 * Asked by the functions of shimapi13.c, 14.c, 142.c and 233.c.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

#ifndef REXAPI
#define REXAPI
#endif
#define DESK382 ((HANDLE)(ULONG_PTR)0x12345678UL)
#define STA382  ((HANDLE)(ULONG_PTR)0x12345674UL)

int rexsh_nine382(void) { return (GetVersion() & 0x80000000UL) != 0; }
/* OpenDesktop (sta = 0), OpenWindowStation (1) */
HANDLE rexsh_open382(const char *name, int sta)
{
    if (!name) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    if (lstrcmpiA(name, sta ? "WinSta0" : "Default")) { SetLastError(ERROR_FILE_NOT_FOUND); return NULL; }
    return sta ? STA382 : DESK382;
}
static BOOL is382(HANDLE h, HANDLE want) { if (h == want) return TRUE; SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
BOOL rexsh_closesta382(HANDLE h) { return is382(h, STA382); }
/* GetUserObjectInformationW: UOI_FLAGS, UOI_NAME, UOI_TYPE (there are no users, so no UOI_USER_SID: length 0) */
BOOL rexsh_objinfo382(HANDLE o, int idx, PVOID out, DWORD len, LPDWORD need)
{
    USEROBJECTFLAGS f; const WCHAR *s; const void *p; DWORD n;
    if (o != DESK382 && o != STA382) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    switch (idx) {
    case 1: memset(&f, 0, sizeof f); f.dwFlags = o == STA382 ? 1 /* WSF_VISIBLE */ : 0; p = &f; n = sizeof f; break;
    case 2: s = o == STA382 ? L"WinSta0" : L"Default"; p = s; n = 16; break;
    case 3: if (o == STA382) { p = L"WindowStation"; n = 28; } else { p = L"Desktop"; n = 16; } break;
    case 4: if (need) *need = 0; return TRUE;
    default: SetLastError(ERROR_INVALID_PARAMETER); return FALSE;
    }
    if (need) *need = n;
    if (!out || len < n) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    memcpy(out, p, n);
    return TRUE;
}

#define H382(P, n) P f = (P)GetProcAddress(GetModuleHandleA("USER32.DLL"), n)
REXAPI HANDLE WINAPI rex_GetProcessWindowStation(void)
{ typedef HANDLE (WINAPI *P)(void); H382(P, "GetProcessWindowStation"); if (f) return f(); if (rexsh_nine382()) return STA382; SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return NULL; }
REXAPI BOOL WINAPI rex_SetProcessWindowStation(HANDLE h)
{ typedef BOOL (WINAPI *P)(HANDLE); H382(P, "SetProcessWindowStation"); if (f) return f(h); if (rexsh_nine382()) return is382(h, STA382); SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
REXAPI BOOL WINAPI rex_CloseDesktop(HANDLE h)
{ typedef BOOL (WINAPI *P)(HANDLE); H382(P, "CloseDesktop"); if (f) return f(h); if (rexsh_nine382()) return is382(h, DESK382); SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
REXAPI BOOL WINAPI rex_SwitchDesktop(HANDLE h)
{ typedef BOOL (WINAPI *P)(HANDLE); H382(P, "SwitchDesktop"); if (f) return f(h); if (rexsh_nine382()) return is382(h, DESK382); SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
