/*
 * shimapi175.c - RetroExtender shim, batch 175: vectored exception handlers
 *                that are really called
 * by ages2001
 *
 *   kernel32  AddVectoredExceptionHandler RemoveVectoredExceptionHandler
 *             AddVectoredContinueHandler RemoveVectoredContinueHandler
 *   ntdll     the same with "Rtl" in front
 *
 * Windows XP calls the handlers a program has registered before it looks for
 * the frame-based ones.  Older systems have nothing of the kind, and until now
 * RetroExtender only kept the list.  NT hands every exception to the program at
 * one place, NTDLL's KiUserExceptionDispatcher, with the exception record and
 * the context on the stack.  With the first handler that is registered this
 * place gets a jump, in this process only: the handlers run in their order; one
 * that returns EXCEPTION_CONTINUE_EXECUTION sends the thread on with the
 * context as the handler left it (NtContinue), otherwise NTDLL goes on as ever.
 *
 * Continue handlers are called when a vectored handler let the thread go on;
 * a frame-based filter that does so is NTDLL's own business and not seen.
 *
 * Windows 95, 98 and Me have no such place: there the list is kept and never
 * used, as before, and the trace says so.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);        /* shimapi25.c */

#define VEH_MAX 48
typedef LONG (WINAPI *PVEH175)(EXCEPTION_POINTERS *);
typedef struct { PVEH175 fn; int next; } VEH175;            /* next: number of the following one + 1, 0: the last */
static VEH175 g_v175[2][VEH_MAX]; static int g_first175[2];
static CRITICAL_SECTION g_vcs175; static LONG g_vci175;

static int copy175(int kind, PVEH175 *o)                    /* the handlers as they are now, in their order */
{
    int k, n = 0;
    EnterCriticalSection(&g_vcs175);
    for (k = g_first175[kind]; k && n < VEH_MAX; k = g_v175[kind][k - 1].next) o[n++] = g_v175[kind][k - 1].fn;
    LeaveCriticalSection(&g_vcs175);
    return n;
}

#if !defined(_WIN64)
/* called for every exception of the process, on the thread's own stack.  1: go on with the context */
static int __cdecl run175(EXCEPTION_RECORD *r, CONTEXT *c)
{
    PVEH175 h[VEH_MAX]; EXCEPTION_POINTERS ep; int i, n = copy175(0, h);
    ep.ExceptionRecord = r; ep.ContextRecord = c;
    for (i = 0; i < n; i++) if (h[i](&ep) == EXCEPTION_CONTINUE_EXECUTION) {
        n = copy175(1, h);
        for (i = 0; i < n; i++) if (h[i](&ep) == EXCEPTION_CONTINUE_EXECUTION) break;
        return 1;
    }
    return 0;
}
static BYTE g_code175[80];
static BYTE *rel175(BYTE *g, BYTE op, const void *to)        /* call or jump to a place */
{
    *g++ = op; *(DWORD *)g = (DWORD)(ULONG_PTR)to - (DWORD)(ULONG_PTR)(g + 4); return g + 4;
}
static int hook175(void)
{
    static const BYTE known[7] = { 0x8B, 0x4C, 0x24, 0x04, 0x8B, 0x1C, 0x24 };          /* mov ecx,[esp+4]; mov ebx,[esp]: NT 3.1 ... Windows 2000 */
    static const BYTE args[9] = { 0x60, 0xFF, 0x74, 0x24, 36, 0xFF, 0x74, 0x24, 36 };   /* pushad; push the context; push the record */
    static int done; HMODULE nt; BYTE *p, *g = g_code175, *jz; FARPROC cont; DWORD old;
    if (done) return done > 0;
    done = -1;
    if (GetVersion() & 0x80000000UL) return 0;
    nt = GetModuleHandleA("NTDLL.DLL"); p = nt ? (BYTE *)GetProcAddress(nt, "KiUserExceptionDispatcher") : NULL; cont = nt ? GetProcAddress(nt, "NtContinue") : NULL;
    if (!p || !cont || IsBadReadPtr(p, 7) || (memcmp(p, known, 7) && p[0] != 0xE9)) return 0;
    memcpy(g, args, 9); g = rel175(g + 9, 0xE8, (const void *)run175);
    *g++ = 0x83; *g++ = 0xC4; *g++ = 8;                      /* add esp,8 */
    *g++ = 0x85; *g++ = 0xC0;                                /* test eax,eax */
    *g++ = 0x61;                                             /* popad (the flags stay) */
    *g++ = 0x74; jz = g++;                                   /* jz: nobody wanted it */
    *g++ = 0x8B; *g++ = 0x44; *g++ = 0x24; *g++ = 4;         /* mov eax,[esp+4] */
    *g++ = 0x6A; *g++ = 0; *g++ = 0x50;                      /* push 0; push eax */
    g = rel175(g, 0xE8, (const void *)cont);                 /* NtContinue(context, FALSE): comes back only when it refuses the context */
    *jz = (BYTE)(g - (jz + 1));
    if (p[0] == 0xE9) g = rel175(g, 0xE9, p + 5 + *(LONG *)(p + 1));      /* somebody was here before (REXCORE's trace): go on there */
    else { memcpy(g, known, 7); g = rel175(g + 7, 0xE9, p + 7); }
    if (!VirtualProtect(g_code175, sizeof g_code175, PAGE_EXECUTE_READWRITE, &old) || !VirtualProtect(p, 7, PAGE_EXECUTE_READWRITE, &old)) return 0;
    rel175(p, 0xE9, g_code175);
    VirtualProtect(p, 7, old, &old); FlushInstructionCache(GetCurrentProcess(), p, 7);
    done = 1;
    return 1;
}
#else
static int hook175(void) { return 0; }                       /* (every 64-bit Windows has them) */
#endif

static PVOID add175(int kind, ULONG first, PVOID fn)
{
    int i, *l; PVOID r = NULL;
    if (!fn) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    rexl_cs_once(&g_vci175, &g_vcs175);
    EnterCriticalSection(&g_vcs175);
    for (i = 0; i < VEH_MAX && g_v175[kind][i].fn; i++) ;
    if (i < VEH_MAX) {
        g_v175[kind][i].fn = (PVEH175)fn;
        l = &g_first175[kind];
        if (!first) while (*l) l = &g_v175[kind][*l - 1].next;
        g_v175[kind][i].next = *l; *l = i + 1;
        r = &g_v175[kind][i];
        if (!hook175()) rexsh_trace("vectored exception handler: kept, but this system calls none", NULL, (DWORD)(ULONG_PTR)fn, 0);
    } else SetLastError(ERROR_NOT_ENOUGH_MEMORY);
    LeaveCriticalSection(&g_vcs175);
    return r;
}
static ULONG del175(int kind, PVOID cookie)
{
    int *l; ULONG r = 0;
    rexl_cs_once(&g_vci175, &g_vcs175);
    EnterCriticalSection(&g_vcs175);
    for (l = &g_first175[kind]; *l; l = &g_v175[kind][*l - 1].next)
        if (&g_v175[kind][*l - 1] == (VEH175 *)cookie) { VEH175 *v = (VEH175 *)cookie; *l = v->next; v->fn = NULL; v->next = 0; r = 1; break; }
    LeaveCriticalSection(&g_vcs175);
    if (!r) SetLastError(ERROR_INVALID_PARAMETER);
    return r;
}
REXAPI PVOID WINAPI rex_AddVectoredExceptionHandler(ULONG first, PVOID fn) { return add175(0, first, fn); }
REXAPI PVOID WINAPI rex_AddVectoredContinueHandler(ULONG first, PVOID fn) { return add175(1, first, fn); }
REXAPI ULONG WINAPI rex_RemoveVectoredExceptionHandler(PVOID c) { return del175(0, c); }
REXAPI ULONG WINAPI rex_RemoveVectoredContinueHandler(PVOID c) { return del175(1, c); }
