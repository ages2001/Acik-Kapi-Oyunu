/*
 * mspatcha_late.c - RtlComputeCrc32, which NTDLL.DLL has since Windows XP
 * by the Retro Driver Consortium (initial development: ages2001)
 */
#include <stdarg.h>
#include <windef.h>
#include <winbase.h>

DWORD WINAPI RtlComputeCrc32(DWORD start, const BYTE *p, INT n)
{
    static DWORD tab[256]; DWORD c, i, k;
    if (!tab[255]) for (i = 0; i < 256; i++) { for (c = i, k = 0; k < 8; k++) c = c & 1 ? (c >> 1) ^ 0xEDB88320UL : c >> 1; tab[i] = c; }
    for (c = start ^ 0xFFFFFFFFUL; n > 0; n--) c = (c >> 8) ^ tab[(BYTE)(c ^ *p++)];
    return c ^ 0xFFFFFFFFUL;
}
