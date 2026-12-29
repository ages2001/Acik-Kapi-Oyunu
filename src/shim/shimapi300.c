/*
 * shimapi300.c - RetroExtender shim, batch 300: thread local storage under an index the program was not given
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   TlsAlloc TlsSetValue TlsGetValue TlsFree
 *             Process Explorer 17 runs "idx = TlsAlloc(); TlsSetValue(0, idx)" in
 *             its worker threads.  On today's Windows index 0 is nobody's who
 *             would miss it.  On NT 4.0 (measured on SP1) it is the C runtime's of
 *             the system, MSVCRT.DLL, which SHELL32 and OLE32 bring into every
 *             process before any DLL of the program: at the end of such a thread
 *             the runtime took the number for the address of its thread data
 *             (access violation in MSVCRT+56B2h, reading 11h + 24h).
 *             A value for index 0 goes to an index of REXSHIM's own, and is read
 *             from there, unless this program (or a DLL of it) really got index 0
 *             from TlsAlloc.  (It was only dropped at first.  Groove 2007's DLL,
 *             part of Office's extension of Explorer, keeps an object under index
 *             0 that it never asked for and looks for it again: on Windows 2000
 *             it made another one, and another, until the stack was used up;
 *             Explorer, and every program with a shell dialog, ended without a
 *             word, and after Office's set-up there was no desktop any more.)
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
static DWORD volatile g_mine = 0xFFFFFFFFUL;       /* what stands for it when it was not */

REXAPI DWORD WINAPI rex_TlsAlloc(void)
{
    DWORD i = TlsAlloc();
    if (i == 0) g_have0 = 1;
    return i;
}
REXAPI BOOL WINAPI rex_TlsSetValue(DWORD i, LPVOID v)
{
    static int told; static LONG volatile busy;
    if (i == 0 && !g_have0) {
        if (!told) { told = 1; rexsh_trace("TlsSetValue: index 0 is not this program's: kept apart", NULL, (DWORD)(ULONG_PTR)v, 0); }
        if (g_mine == 0xFFFFFFFFUL) {
            DWORD k = TlsAlloc();
            if (k == 0) { g_have0 = 1; return TlsSetValue(0, v); }                 /* free until now: it is the program's */
            if (k == 0xFFFFFFFFUL) return FALSE;
            while (InterlockedExchange((LONG *)&busy, 1)) Sleep(0);
            if (g_mine == 0xFFFFFFFFUL) g_mine = k; else TlsFree(k);                /* two threads at once */
            InterlockedExchange((LONG *)&busy, 0);
        }
        return TlsSetValue(g_mine, v);
    }
    return TlsSetValue(i, v);
}
REXAPI LPVOID WINAPI rex_TlsGetValue(DWORD i)
{
    return TlsGetValue(i == 0 && !g_have0 && g_mine != 0xFFFFFFFFUL ? g_mine : i);
}
REXAPI BOOL WINAPI rex_TlsFree(DWORD i)
{
    if (i == 0 && !g_have0) {                      /* never somebody else's */
        DWORD k = g_mine; g_mine = 0xFFFFFFFFUL; if (k != 0xFFFFFFFFUL) TlsFree(k);
        SetLastError(0); return TRUE;
    }
    if (i == 0) g_have0 = 0;
    return TlsFree(i);
}
void rexsh_tls0_end(void) { if (g_mine != 0xFFFFFFFFUL) { TlsFree(g_mine); g_mine = 0xFFFFFFFFUL; } }     /* REXSHIM goes (a shell extension that is unloaded) */
