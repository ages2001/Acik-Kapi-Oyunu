/*
 * shimapi247.c - RetroExtender shim, batch 247: small answers of Windows 95 / 98
 *                / ME that programs for Windows NT do not expect
 * by ages2001
 *
 *   GetUserNameA                nobody logged on: src/common/rexuser.h
 *   GetLogicalDriveStringsA     Windows 95 answers "c:\", Windows NT "C:\": disk
 *                               tools show it as they get it (BOOTICE's list of
 *                               disks said "1.0 GB, c:")
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#include "rexuser.h"

#define REXAPI
REXAPI BOOL WINAPI rex_GetUserNameA(LPSTR out, LPDWORD n) { return rexl_user_name(out, n); }

REXAPI DWORD WINAPI rex_GetLogicalDriveStringsA(DWORD n, LPSTR out)
{
    DWORD r = GetLogicalDriveStringsA(n, out), i;
    if (out && r && r < n) for (i = 0; i < r; i++) if (out[i] >= 'a' && out[i] <= 'z') out[i] = (char)(out[i] - 32);
    return r;
}

int rexsh_user9x_override(const char *name) { return (GetVersion() & 0x80000000UL) && (!rexl_ncmp(name, "GetUserNameA") || !rexl_ncmp(name, "GetLogicalDriveStringsA")); }
