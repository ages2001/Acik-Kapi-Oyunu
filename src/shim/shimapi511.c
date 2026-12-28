/*
 * shimapi511.c - RetroExtender shim, batch 511: anycast addresses
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * GetAnycastIpAddressTable (Windows Vista): Java 21 asks for them with every
 * other address when a program lists the network interfaces, and takes any
 * answer but "there are none" for an error (NetworkInterface.getNetworkInterfaces
 * ended with a SocketException on Windows NT 3.51).  Before Windows Vista a
 * computer can have no anycast address: IPv4 has no way to set one, and the
 * IPv6 of Windows XP does not tell its own.  So the documented ERROR_NOT_FOUND
 * is the true answer.  (Multicast addresses do exist; that table stays "not
 * supported" until somebody reads the real ones.)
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
    *table = NULL;
    return ERROR_NOT_FOUND;
}
