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
REXAPI DWORD WINAPI rex_WaitForMultipleObjects(DWORD n, const HANDLE *h, BOOL all, DWORD ms)
{ DWORD r = WaitForMultipleObjects(n, h, all, ms); return all ? all202(r, n) : r; }
int rexsh_apc_wait(DWORD n, const HANDLE *h, BOOL all, DWORD ms, DWORD *r);        /* shimapi153.c: calls queued to this thread */
REXAPI DWORD WINAPI rex_WaitForMultipleObjectsEx(DWORD n, const HANDLE *h, BOOL all, DWORD ms, BOOL alert)
{ DWORD r; if (alert && rexsh_apc_wait(n, h, all, ms, &r)) return r; r = WaitForMultipleObjectsEx(n, h, all, ms, alert); return all ? all202(r, n) : r; }
REXAPI DWORD WINAPI rex_MsgWaitForMultipleObjects(DWORD n, LPHANDLE h, BOOL all, DWORD ms, DWORD mask)
{ DWORD r = MsgWaitForMultipleObjects(n, h, all, ms, mask); return all ? all202(r, n + 1) : r; }        /* (n: the message queue) */
