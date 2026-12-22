/*
 * shimapi202.c - RetroExtender shim, batch 202: functions of the kernel a system has but answers otherwise
 * by ages2001
 *
 * The table of which function is taken over on which system: src/common/rexfix.h.
 *
 *   WaitForMultipleObjects(Ex) MsgWaitForMultipleObjects
 *             A wait for all objects that had to wait answers 0 on every later
 *             Windows.  NT 3.1 answers with the number of the object that was
 *             signalled last (measured with TPTEST: 2 or 3 for four threads), and
 *             a program that asks "== WAIT_OBJECT_0" takes that for a failure.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#include "rexfix.h"

#ifndef REXAPI
#define REXAPI
#endif

int rexsh_fix_override(const char *fn) { return rexfix(fn); }        /* shimapi17.c, RexWantsOverride */

static DWORD all202(DWORD r, DWORD n)
{
    if (r > WAIT_OBJECT_0 && r < WAIT_OBJECT_0 + n) return WAIT_OBJECT_0;
    if (r > WAIT_ABANDONED_0 && r < WAIT_ABANDONED_0 + n) return WAIT_ABANDONED_0;
    return r;
}
/* A list to wait for takes no pseudo handles (this process, this thread, their
 * tokens: -1 .. -6): every Windows since XP says "invalid handle", NT 3.1 takes
 * them and then waits for the program that waits (measured, Wine's sync test) */
int rexsh_pseudo(DWORD n, const HANDLE *h)
{ DWORD i; if (n <= MAXIMUM_WAIT_OBJECTS && h) for (i = 0; i < n; i++) if ((ULONG_PTR)h[i] >= (ULONG_PTR)-6) return 1; return 0; }
REXAPI DWORD WINAPI rex_WaitForMultipleObjects(DWORD n, const HANDLE *h, BOOL all, DWORD ms)
{ DWORD r; if (rexsh_pseudo(n, h)) { SetLastError(ERROR_INVALID_HANDLE); return WAIT_FAILED; } r = WaitForMultipleObjects(n, h, all, ms); return all ? all202(r, n) : r; }
REXAPI DWORD WINAPI rex_MsgWaitForMultipleObjects(DWORD n, LPHANDLE h, BOOL all, DWORD ms, DWORD mask)
{ DWORD r = MsgWaitForMultipleObjects(n, h, all, ms, mask); return all ? all202(r, n + 1) : r; }        /* (n: the message queue) */
