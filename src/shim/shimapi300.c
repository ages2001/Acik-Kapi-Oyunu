/*
 * shimapi300.c - RetroExtender shim, batch 300: thread local storage under an index the program was not given
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   TlsAlloc TlsSetValue
 *             Process Explorer 17 runs "idx = TlsAlloc(); TlsSetValue(0, idx)" in
 *             its worker threads.  On today's Windows index 0 is nobody's who
 *             would miss it.  On NT 4.0 (measured on SP1) it is the C runtime's of
 *             the system, MSVCRT.DLL, which SHELL32 and OLE32 bring into every
 *             process before any DLL of the program: at the end of such a thread
 *             the runtime took the number for the address of its thread data
 *             (access violation in MSVCRT+56B2h, reading 11h + 24h).
 *             A value for index 0 is dropped, and the call answers TRUE, unless
 *             this program (or a DLL of it) really got index 0 from TlsAlloc.
 *             On NT 3.1 the index is REXCORE's own (tls_off_zero, rexcore.c).
 *
 * On which systems: src/common/rexfix.h.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);   /* shimapi25.c */
static int volatile g_have0;                       /* index 0 was given to the program */

REXAPI DWORD WINAPI rex_TlsAlloc(void)
{
    DWORD i = TlsAlloc();
    if (i == 0) g_have0 = 1;
    return i;
}
REXAPI BOOL WINAPI rex_TlsSetValue(DWORD i, LPVOID v)
{
    static int told;
    if (i == 0 && !g_have0) {
        if (!told) { told = 1; rexsh_trace("TlsSetValue: index 0 is not this program's", "", (DWORD)(ULONG_PTR)v, 0); }
        SetLastError(0);
        return TRUE;
    }
    return TlsSetValue(i, v);
}
