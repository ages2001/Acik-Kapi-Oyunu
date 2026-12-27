/*
 * shimapi195.c - RetroExtender shim: the list of unloaded DLLs
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * RtlGetUnloadEventTrace (Windows XP), RtlGetUnloadEventTraceEx (Vista):
 *   where NTDLL keeps no record of unloaded DLLs the list is an empty one -
 *   the form it has in a process that has unloaded nothing.  XP has the first
 *   of the two only: the second gives its list then, 16 entries of 84 bytes.
 *   Chromium's crash handler looks the second one up and calls it without
 *   asking whether it was found (seen on NT 3.1: a call through NULL, and the
 *   report of the program that had crashed was never written).
 */
#include <windows.h>
#include "rex.h"
#include "rexlegacy.h"

#define REXAPI
typedef struct { PVOID base; SIZE_T size; ULONG seq, stamp, sum; WCHAR name[32]; ULONG ver[2]; } UNL195;     /* RTL_UNLOAD_EVENT_TRACE since Vista */
static UNL195 g_unl195[16]; static PVOID g_unlat195;
REXAPI PVOID WINAPI rex_RtlGetUnloadEventTrace(void)
{
    PVOID (WINAPI *f)(void);
    *(FARPROC *)&f = rexl_proc("NTDLL.DLL", "RtlGetUnloadEventTrace");
    return f ? f() : (PVOID)g_unl195;
}
REXAPI void WINAPI rex_RtlGetUnloadEventTraceEx(PULONG *size, PULONG *count, PVOID *trace)
{
    static ULONG sz = sizeof(UNL195), n = 16; void (WINAPI *f)(PULONG *, PULONG *, PVOID *);
    *(FARPROC *)&f = rexl_proc("NTDLL.DLL", "RtlGetUnloadEventTraceEx");
    if (f) { f(size, count, trace); return; }
    if (rexl_proc("NTDLL.DLL", "RtlGetUnloadEventTrace")) { g_unlat195 = rex_RtlGetUnloadEventTrace(); sz = 84; }
    /* (the address of the variable that has the list's address; NULL in it: nothing was unloaded) */
    *size = &sz; *count = &n; *trace = (PVOID)&g_unlat195;
}
