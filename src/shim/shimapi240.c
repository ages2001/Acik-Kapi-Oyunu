/*
 * shimapi240.c - RetroExtender shim, batch 240: critical sections on Windows
 *                95 / 98 / ME that were never initialised by a call
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Wine, ReactOS and many current C libraries fill a CRITICAL_SECTION in at
 * compile time ({ debug, -1, 0, 0, 0, 0 }): on Windows NT that is a free
 * section.  On Windows 9x the structure is something else (read from
 * KERNEL32 of Windows 95 RTM): the first word is 4 once InitializeCritical-
 * Section has been there, the fourth points to the lock itself, and
 * EnterCriticalSection raises an access violation when the first word is not
 * 4.  Measured: ReactOS's MSVCRT.DLL ended at its first locked file stream,
 * 7-Zip's installer before its window ("illegal operation", KERNEL32
 * 0137:bff9a07c, exception c0000005 from RaiseException).
 *
 *   kernel32  EnterCriticalSection     initialises such a section first
 *             DeleteCriticalSection    lets one that was never used alone
 *             TryEnterCriticalSection  real there (95 has none, 98 / ME a
 *                                      stub): on the lock of the section
 *             InitializeCriticalSectionAndSpinCount  98 and ME have it, and it
 *                                      returns what is left in EAX (read from
 *                                      98's KERNEL32: "call InitializeCritical-
 *                                      Section / ret 8"): today's C runtime took
 *                                      0 for a failure and ended the program
 *   (LeaveCriticalSection of 9x ignores what is not initialised.)
 *
 * On 98 the mark is the first byte only and the lock is behind the second
 * word, not the fourth: where it is, is looked for.
 *
 * On Windows NT all of them are the system's own, but for DeleteCriticalSection
 * before Vista (below).
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI

/* the lock behind a section of Windows 9x (95 RTM, KERNEL32 bff74340: enter,
 * bff7436d: leave): free = 1, taken = 0, less = threads waiting; the owner is
 * its thread's block, a fixed distance from its TIB */
typedef struct { DWORD type; LONG depth; BYTE *owner; DWORD r; LONG lock; } LOCK9;
static int g_at = 12;                    /* where a section has the address of its lock: 12 on 95, 4 on 98 */
#define LOCK_OF(c) (*(LOCK9 *volatile *)((BYTE *)(c) + g_at))
/* as NT's initialiser macro leaves it.  (Never true of one that is initialised: that has the lock's address in it.) */
#define RAW240(c) ((c)->LockCount == -1 && !(c)->RecursionCount && !(c)->OwningThread && !(c)->LockSemaphore)
#define MADE240(c) (*(BYTE volatile *)(c) == (BYTE)g_tag && !RAW240(c))

static int g_9x = -1;                    /* 1: Windows 9x, sections as described */
static DWORD g_tag;                      /* what an initialised one begins with  */
static int g_try;                        /* 1: the lock looks as described       */
static LONG g_tdb;                       /* owner - TIB                          */

#ifdef _WIN64
static BYTE *tib240(void) { return NULL; }
#elif defined(__WATCOMC__)
BYTE *tib240(void);
#pragma aux tib240 = "mov eax, fs:[18h]" value [eax] modify exact [eax];
#else
static __inline BYTE *tib240(void) { BYTE *r; __asm__("movl %%fs:0x18, %0" : "=r"(r)); return r; }
#endif

static int setup240(void)
{
    CRITICAL_SECTION t; LOCK9 *x;
    if (!(GetVersion() & 0x80000000UL)) return g_9x = 0;
    ZeroMemory(&t, sizeof t);
    InitializeCriticalSection(&t);
    g_tag = *(DWORD *)&t; x = LOCK_OF(&t);
    if (!x) { g_at = 4; x = LOCK_OF(&t); if (!x) g_at = 12; }
    if (g_tag && g_tag < 0x100 && x && !IsBadReadPtr(x, sizeof *x)) {
        LONG free0 = x->lock, d0 = x->depth, l1, d1, l2, d2; BYTE *o1;
        EnterCriticalSection(&t); l1 = x->lock; d1 = x->depth; o1 = x->owner;
        EnterCriticalSection(&t); l2 = x->lock; d2 = x->depth;
        LeaveCriticalSection(&t); LeaveCriticalSection(&t);
        g_tdb = (LONG)(o1 - tib240());
        g_try = free0 == 1 && d0 == 0 && l1 == 0 && d1 == 1 && l2 == -1 && d2 == 2 && x->lock == 1 && x->depth == 0 &&
                g_tdb > -0x1000 && g_tdb < 0x1000;
    }
    DeleteCriticalSection(&t);
    return g_9x = g_tag != 0 && g_tag < 0x100;
}
/* a section as NT's initialiser macro leaves it becomes a real one */
static void init240(LPCRITICAL_SECTION c)
{
    static LONG spin;
    while (InterlockedExchange(&spin, 1)) Sleep(0);
    if (RAW240(c)) InitializeCriticalSection(c);                          /* (writes the first word last) */
    InterlockedExchange(&spin, 0);
}
REXAPI VOID WINAPI rex_EnterCriticalSection(LPCRITICAL_SECTION c)
{
    if ((g_9x < 0 ? setup240() : g_9x) && RAW240(c)) init240(c);
    EnterCriticalSection(c);
}
/* Windows NT 3.x: deleting a section that was never initialised, or a second
 * time, reads through its NULL DebugInfo (measured on NT 3.1, NTDLL+a3fe:
 * Winamp ended at the last page of its setup, its download manager deletes a
 * static section it had not used).  Since Windows 2000 it is let pass. */
static int nt3x240(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3; }
/* A section filled in at compile time with debugging data of its own, as in every DLL of Wine and ReactOS:
 * NTDLL takes that data back as if it had handed it out.  NT 3.1 keeps it in a list for the next section; when the DLL
 * was unloaded, the next InitializeCriticalSection of the process read through it (.NET 4.8: OLE32 and RPCRT4 of the
 * runtime loaded and freed once, then an access violation inside the loader, and the CLR's exception handler, not ready
 * yet, fell over it again and again until the stack was used up).  Windows 2000 and XP give it to the heap.  Such a
 * section is taken apart here; NTDLL's list never sees it. */
static int own_debug240(const void *p)
{
    MEMORY_BASIC_INFORMATION m;
    if (!p || VirtualQuery(p, &m, sizeof m) != sizeof m || m.State != MEM_COMMIT || !m.AllocationBase || (const void *)m.AllocationBase == p) return 0;
    if (IsBadReadPtr(m.AllocationBase, 2) || *(const WORD *)m.AllocationBase != IMAGE_DOS_SIGNATURE) return 0;
    return (HMODULE)m.AllocationBase != GetModuleHandleA("NTDLL.DLL");           /* (NTDLL has some for the first ones itself) */
}
REXAPI VOID WINAPI rex_DeleteCriticalSection(LPCRITICAL_SECTION c)
{
    if (!(GetVersion() & 0x80000000UL) && (nt3x240() && !*(void *volatile *)c || own_debug240(*(void *volatile *)c))) {
        if (c->LockSemaphore) CloseHandle(c->LockSemaphore);
        ZeroMemory(c, sizeof *c);
        return;
    }
    if ((g_9x < 0 ? setup240() : g_9x) && !MADE240(c)) return;
    DeleteCriticalSection(c);
}
/* TryEnterCriticalSection of shimapi.c comes here first: 1 / 0 = its answer, -1 = not Windows 9x */
int try240(LPCRITICAL_SECTION c)
{
    LOCK9 *x; BYTE *me;
    if (!(g_9x < 0 ? setup240() : g_9x)) return -1;
    if (RAW240(c)) init240(c);
    if (!g_try || !MADE240(c)) { EnterCriticalSection(c); return 1; }      /* (a lock of another kind: wait for it) */
    x = LOCK_OF(c); me = tib240() + g_tdb;
    if (x->owner == me) { EnterCriticalSection(c); return 1; }
    if (rexl_cas(&x->lock, 0, 1) != 1) return 0;
    x->owner = me; x->depth++;
    return 1;
}
/* asked by RexWantsOverride (shimapi17.c), and by rexh_cs9x in rexhost.h for imports */
int rexsh_cs9x_override(const char *name)
{
    if (!(GetVersion() & 0x80000000UL)) return LOBYTE(LOWORD(GetVersion())) < 6 && !rexl_ncmp(name, "DeleteCriticalSection");
    return !rexl_ncmp(name, "EnterCriticalSection") || !rexl_ncmp(name, "DeleteCriticalSection") || !rexl_ncmp(name, "TryEnterCriticalSection") ||
           !rexl_ncmp(name, "InitializeCriticalSectionAndSpinCount");
}
