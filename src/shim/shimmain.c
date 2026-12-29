/*
 * shimmain.c - REXSHIM.DLL entry point
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * REXSHIM is a passive implementation library: it holds no global state of its
 * own beyond lazily-initialised synchronisation primitives; DllMain sees to the
 * end of threads (fibre-local storage, shimapi208.c) and, on hosts older than
 * Windows 2000, makes the fonts of the package's REXFONTS folder available
 * while the program runs (shimapi27.c).
 *
 * Also here: how REXSHIM looks up the system's functions (rexsh_export,
 * for shimlook.c).  GetModuleHandle and GetProcAddress take the
 * lock of the loader, on NT 3.x a kernel object for the whole process.  A
 * thread that begins has it while the DLLs hear of it, and waits there for
 * the locks of the C runtime - and a function REXSHIM stands in for may be
 * called with such a lock held.  Measured on NT 3.1 with Winamp (Visual C++'s
 * UCRTBASE.DLL): one thread in GetLocaleInfoEx with the runtime's lock waited
 * for the loader's, another that was just beginning the other way round, for
 * ever.  The modules REXSHIM itself is linked to never go away; their
 * handles are kept and their export tables read without asking anybody (those
 * of other DLLs as well before Windows XP).
 */
#include <windows.h>
#include "rex.h"
#include "rexlegacy.h"
#include "rexwide9.h"

void rexsh_look_init(HINSTANCE self);  /* shimlook.c: the system's functions, looked up once */
void rexsh_apt_init(void);   /* shimapi11.c: COM apartment slot */
void rexsh_rng_init(void);   /* shimapi9.c: software random generator lock */
void rexsh_fonts_attach(HINSTANCE self);   /* shimapi27.c: the package's REXFONTS folder */
void rexsh_fonts_detach(void);
void rexsh_dk9_exit(void);   /* shimapi245.c: the DOS memory of the disk layer on 9x */
void rexsh_start_init(void);  /* shimapi24.c: process start time for GetProcessTimes on 9x */
void rexsh_lo_exit(void);     /* shimapi510.c: this process' sockets inside the computer */
void rexsh_job_exit(void);    /* shimapi40.c: kill-on-close jobs end with their maker */
void rexsh_tray_exit(void);   /* shimapi46.c: the notification area moves to another program */
void rexsh_fls_thread(void);  /* shimapi208.c: what a thread kept in fibre-local storage goes to its callbacks */
void rexsh_desc_thread(void); /* ... and its name */
void rexsh_stack_thread(void);                          /* ... and the end of its stack (shimapi234.c) */
void rexsh_raw_thread(void);                            /* ... and the hook for raw input (shimapi235.c) */

void rexsh_apc_thread(void);              /* shimapi217.c */
void rexsh_selfdel_exit(void);            /* shimapi26.c: programs that delete themselves (NT 3.1) */
static const BYTE *g_self0, *g_self1;                    /* REXSHIM.DLL in memory */
static struct { const char *name; HMODULE h; } g_sys[] = { { "KERNEL32", 0 }, { "NTDLL", 0 }, { "USER32", 0 }, { "GDI32", 0 }, { "ADVAPI32", 0 } };
#define NSYS ((int)(sizeof g_sys / sizeof g_sys[0]))
static const IMAGE_NT_HEADERS *head(const void *m) { return (const IMAGE_NT_HEADERS *)((const BYTE *)m + ((const IMAGE_DOS_HEADER *)m)->e_lfanew); }
/* is this address in REXSHIM? */
int rexsh_own_code(const void *p) { return (const BYTE *)p >= g_self0 && (const BYTE *)p < g_self1; }
/* GetProcAddress for those modules: *known is set when the answer holds (it
 * is not for another module on Windows XP and later, for an export that points on to another DLL, and
 * on Windows 9x, where KERNEL32 is asked itself) */
FARPROC rexsh_export(HMODULE m, LPCSTR n, int *known)
{
    const BYTE *b = (const BYTE *)m; const IMAGE_DATA_DIRECTORY *d; const IMAGE_EXPORT_DIRECTORY *e; const DWORD *nm; DWORD rva; int i, lo, hi;
    *known = 0;
    if (!m || (GetVersion() & 0x80000000UL)) return NULL;
    for (i = 0; i < NSYS && g_sys[i].h != m; i++) ;
    if (i == NSYS) {
        /* Any other module, before Windows XP (whose compatibility layer hooks GetProcAddress): the caller has its handle, so
         * it is there.  InstallShield 6's engine on NT 3.1: one thread let go of a DLL, with the loader's lock, and waited
         * for a call to be answered by another; that one had just asked COMCTL32 for a function, with a message in hand. */
        DWORD v = GetVersion();
        if (LOBYTE(LOWORD(v)) > 5 || (LOBYTE(LOWORD(v)) == 5 && HIBYTE(LOWORD(v))) || ((ULONG_PTR)m & 0xFFFF)) return NULL;
        if (*(const WORD *)b != 0x5A4D || head(m)->Signature != 0x4550 || head(m)->OptionalHeader.Magic != (sizeof(void *) == 8 ? 0x20B : 0x10B)) return NULL;
    }
    d = &head(m)->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
    if (!d->VirtualAddress) return NULL;
    e = (const IMAGE_EXPORT_DIRECTORY *)(b + d->VirtualAddress);
    if (((ULONG_PTR)n >> 16) == 0) {
        DWORD k = (DWORD)(ULONG_PTR)n - e->Base;
        if (k >= e->NumberOfFunctions) return NULL;
        rva = ((const DWORD *)(b + (DWORD)(ULONG_PTR)e->AddressOfFunctions))[k];
    } else {
        nm = (const DWORD *)(b + (DWORD)(ULONG_PTR)e->AddressOfNames); rva = 0;
        for (lo = 0, hi = (int)e->NumberOfNames - 1; lo <= hi; ) {
            int c = (lo + hi) / 2, k; const BYTE *s = b + nm[c];
            for (k = 0; s[k] && s[k] == (BYTE)n[k]; k++) ;
            if (s[k] == (BYTE)n[k]) { rva = ((const DWORD *)(b + (DWORD)(ULONG_PTR)e->AddressOfFunctions))[((const WORD *)(b + (DWORD)(ULONG_PTR)e->AddressOfNameOrdinals))[c]]; break; }
            if (s[k] < (BYTE)n[k]) lo = c + 1; else hi = c - 1;
        }
    }
    if (rva >= d->VirtualAddress && rva < d->VirtualAddress + d->Size) return NULL;      /* "NTDLL.RtlAllocateHeap" */
    *known = 1;
    return rva ? (FARPROC)(b + rva) : NULL;
}

void rexsh_xmm_init(void);
void rexsh_park_init(void);              /* shimapi2.c */
void rexsh_line_start(void);
BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        g_self0 = (const BYTE *)inst; g_self1 = g_self0 + head(inst)->OptionalHeader.SizeOfImage;
        { int i; for (i = 0; i < NSYS; i++) g_sys[i].h = GetModuleHandleA(g_sys[i].name); }
        rexsh_look_init(inst);            /* first: where the system's functions are */
#ifndef _WIN64
        rexw9_bind(inst);                 /* Windows 9x: working *W functions */
#endif
        rexsh_park_init();
        rexsh_apt_init();
        rexsh_rng_init();
        rexsh_start_init();
        rexsh_xmm_init();                 /* shimapi229.c */
        rexsh_fonts_attach(inst);
        rexsh_line_start();               /* shimapi461.c */
    } else if (reason == DLL_THREAD_DETACH) {
        rexsh_fls_thread();
        rexsh_desc_thread(); rexsh_stack_thread(); rexsh_raw_thread();
        rexsh_apc_thread();
    } else if (reason == DLL_PROCESS_DETACH) {
        { void rexsh_tls0_end(void); rexsh_tls0_end(); }            /* shimapi300.c */
        rexsh_job_exit();
        rexsh_lo_exit();                  /* shimapi510.c */
        rexsh_tray_exit();
        rexsh_fonts_detach();
        rexsh_dk9_exit();
        rexsh_selfdel_exit();
    }
    return TRUE;
}

/* Lets a host confirm the shim version it bound to. Exported as
 * RexShimVersion via REXSHIM.def. */
long WINAPI rex_ShimVersion(void)
{
    return REX_VER_NUM;
}
