/*
 * shimapi511.c - RetroExtender shim, batch 511: anycast addresses, network masks
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * GetAnycastIpAddressTable (Windows Vista): Java 21 asks for them with every
 * other address when a program lists the network interfaces
 * (NetworkInterface.getNetworkInterfaces ended with a SocketException on
 * Windows NT 3.51).  Before Windows Vista a computer can have no anycast
 * address: IPv4 has no way to set one, and the IPv6 of Windows XP does not tell
 * its own.  So the true answer is a table without entries.  MSDN names
 * ERROR_NOT_FOUND for that, but OpenJDK 21 (libnet/NetworkInterface.c) takes
 * every answer but NO_ERROR for a failure and runs on computers that have no
 * anycast address: Windows gives the empty table there.  (Multicast addresses do
 * exist; that table stays "not supported" until somebody reads the real ones.)
 *
 * ConvertLengthToIpv4Mask and ConvertIpv4MaskToLength (Windows Vista): how many
 * bits a network mask has, and back; the mask in the order of the network.  A
 * length above 32 and a mask with a hole are refused as MSDN says.  Java 21
 * asks for the mask of every IPv4 address.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#define REXAPI
REXAPI DWORD WINAPI rex_GetAnycastIpAddressTable(USHORT fam, PVOID *table)
{
    typedef DWORD (WINAPI *P)(USHORT, PVOID *); P f = (P)rexl_proc("IPHLPAPI.DLL", "GetAnycastIpAddressTable");
    if (f) return f(fam, table);
    if (!table || (fam != 0 && fam != 2 && fam != 23)) return ERROR_INVALID_PARAMETER;
    *table = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 8 + 80);         /* NumEntries = 0; FreeMibTable gives it back */
    return *table ? NO_ERROR : ERROR_NOT_ENOUGH_MEMORY;
}
REXAPI DWORD WINAPI rex_ConvertLengthToIpv4Mask(ULONG len, PULONG mask)
{
    ULONG m;
    if (!mask) return ERROR_INVALID_PARAMETER;
    if (len > 32) { *mask = 0xFFFFFFFFUL; return ERROR_INVALID_PARAMETER; }
    m = len ? (0xFFFFFFFFUL << (32 - len)) & 0xFFFFFFFFUL : 0;
    *mask = (m >> 24) | ((m >> 8) & 0xFF00UL) | ((m << 8) & 0xFF0000UL) | ((m & 0xFFUL) << 24);
    return NO_ERROR;
}
REXAPI DWORD WINAPI rex_ConvertIpv4MaskToLength(ULONG mask, BYTE *len)
{
    ULONG m = (mask >> 24) | ((mask >> 8) & 0xFF00UL) | ((mask << 8) & 0xFF0000UL) | ((mask & 0xFFUL) << 24); int n = 0;
    if (!len) return ERROR_INVALID_PARAMETER;
    while (n < 32 && (m & (0x80000000UL >> n))) n++;
    if (n < 32 && (m & (0xFFFFFFFFUL >> n))) return ERROR_INVALID_PARAMETER;
    *len = (BYTE)n;
    return NO_ERROR;
}
