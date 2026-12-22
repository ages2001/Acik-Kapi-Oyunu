/*
 * shimapi109.c - RetroExtender shim, batch 109: ExpandEnvironmentStrings
 *                with a large buffer
 * by ages2001
 *
 * Before Windows 2000 the size a program gives for its buffer goes into a
 * UNICODE_STRING, whose 16-bit length counts bytes: 0x10000 characters are
 * 0x20000 bytes and become 0.  The call then answers a length and leaves the
 * buffer as it was (measured on NT 3.1: Microsoft's self-extracting packages
 * - the .NET Framework 2.0 SP1 installer - expand the command they start
 * into a 64 K buffer, started what the buffer held before, the system
 * folder's name, and said "Extraction Failed: Access is denied").  A larger
 * size than such a string can have is given as the largest one.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"

#ifndef REXAPI
#define REXAPI
#endif

#define MAX109 0x7FF0UL

REXAPI DWORD WINAPI rex_ExpandEnvironmentStringsA(LPCSTR s, LPSTR d, DWORD n) { return ExpandEnvironmentStringsA(s, d, n > MAX109 ? MAX109 : n); }
REXAPI DWORD WINAPI rex_ExpandEnvironmentStringsW(LPCWSTR s, LPWSTR d, DWORD n) { return ExpandEnvironmentStringsW(s, d, n > MAX109 ? MAX109 : n); }

/* asked by RexWantsOverride (shimapi17.c) and, for imports, rexh_env in rexhost.h */
int rexsh_env_override(const char *name)
{
    DWORD v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 5) return 0;
    return !rexl_ncmp(name, "ExpandEnvironmentStringsA") || !rexl_ncmp(name, "ExpandEnvironmentStringsW");
}
