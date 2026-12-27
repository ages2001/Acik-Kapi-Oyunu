/*
 * shimapi117.c - RetroExtender shim: is a printer's DEVMODE whole?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * IsValidDevmodeA/W (WINSPOOL.DRV, Windows XP SP2 / Server 2003 SP1): a
 * DEVMODE that came from a file or another program is only passed on when it
 * is as long as it says, and holds every field its dmFields says it has.
 * System.Printing of the .NET Framework 3.0 and PRNTVPT.DLL ask before each
 * use.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

#ifndef REXAPI
#define REXAPI
#endif

/* where the field of each flag ends, behind dmDeviceName; from the form name
 * on its own length (that of the device name again) comes on top */
static const struct { DWORD flag; BYTE end; } g_f117[] = {
    { 0x00000001, 14 }, { 0x00000002, 16 }, { 0x00000004, 18 }, { 0x00000008, 20 }, { 0x00000010, 22 }, { 0x00000100, 24 }, { 0x00000200, 26 },
    { 0x00000400, 28 }, { 0x00000800, 30 }, { 0x00001000, 32 }, { 0x00002000, 34 }, { 0x00004000, 36 }, { 0x00008000, 38 },
    { 0x00010000, 38 | 0x80 }, { 0x00020000, 40 | 0x80 }, { 0x00040000, 44 | 0x80 }, { 0x00080000, 48 | 0x80 }, { 0x00100000, 52 | 0x80 },
    { 0x00200000, 56 | 0x80 }, { 0x00400000, 60 | 0x80 }, { 0x00800000, 64 | 0x80 }, { 0x01000000, 68 | 0x80 }, { 0x02000000, 72 | 0x80 },
    { 0x04000000, 76 | 0x80 }, { 0x08000000, 88 | 0x80 }, { 0x10000000, 92 | 0x80 } };

static BOOL valid117(const BYTE *dm, SIZE_T size, DWORD name)
{
    DWORD fields, own; WORD w[2]; int i;
    if (!dm || size < name + 12) return FALSE;
    memcpy(w, dm + name + 4, 4); memcpy(&fields, dm + name + 8, 4);
    own = w[0];
    if (own < name + 12 || (SIZE_T)own + w[1] > size) return FALSE;
    for (i = 0; i < (int)(sizeof g_f117 / sizeof g_f117[0]); i++)
        if ((fields & g_f117[i].flag) && own < name + (g_f117[i].end & 0x7F) + (g_f117[i].end & 0x80 ? name : 0)) return FALSE;
    return TRUE;
}
REXAPI BOOL WINAPI rex_IsValidDevmodeA(const void *dm, SIZE_T size) { return valid117((const BYTE *)dm, size, 32); }
REXAPI BOOL WINAPI rex_IsValidDevmodeW(const void *dm, SIZE_T size) { return valid117((const BYTE *)dm, size, 64); }
