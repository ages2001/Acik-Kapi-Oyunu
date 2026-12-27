/*
 * rexuser.h - the user's name on Windows 95 / 98 / ME when nobody has logged on
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Those systems start without a logon when no network and no user profiles are
 * set up, or when the logon box is closed with Esc.  GetUserName fails then,
 * with ERROR_NOT_LOGGED_ON (measured on Windows 95 RTM).  No program for
 * Windows NT expects that, and Wine's cryptography names its key containers
 * after the user: CryptAcquireContext failed, and with it every hash and every
 * signature (Rufus 4.16 took itself for a forged copy).  The name is that of
 * the profile Windows uses then: HKEY_USERS\.Default.
 */
#ifndef REXUSER_H
#define REXUSER_H
#include <windows.h>
static BOOL rexl_user_name(char *out, DWORD *n)
{
    static const char def[] = "Default"; DWORD had = n ? *n : 0, k;
    if (GetUserNameA(out, n)) return TRUE;
    if (!(GetVersion() & 0x80000000UL) || !n || GetLastError() != 1245 /* ERROR_NOT_LOGGED_ON */) return FALSE;
    *n = sizeof def;
    if (!out || had < sizeof def) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    for (k = 0; k < sizeof def; k++) out[k] = def[k];
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}
#endif
