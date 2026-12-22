/*
 * shimmain.c - REXSHIM.DLL entry point
 * by ages2001
 *
 * REXSHIM is a passive implementation library: it holds no global state of its
 * own beyond lazily-initialised synchronisation primitives; DllMain sees to the
 * end of threads (fibre-local storage, shimapi208.c) and, on hosts older than
 * Windows 2000, makes the fonts of the package's REXFONTS folder available
 * while the program runs (shimapi27.c).
 */
#include <windows.h>
#include "rex.h"
#include "rexlegacy.h"
#include "rexwide9.h"

void rexsh_apt_init(void);   /* shimapi11.c: COM apartment slot */
void rexsh_rng_init(void);   /* shimapi9.c: software random generator lock */
void rexsh_fonts_attach(HINSTANCE self);   /* shimapi27.c: the package's REXFONTS folder */
void rexsh_fonts_detach(void);
void rexsh_start_init(void);  /* shimapi24.c: process start time for GetProcessTimes on 9x */
void rexsh_job_exit(void);    /* shimapi40.c: kill-on-close jobs end with their maker */
void rexsh_tray_exit(void);   /* shimapi46.c: the notification area moves to another program */
void rexsh_fls_thread(void);  /* shimapi208.c: what a thread kept in fibre-local storage goes to its callbacks */
void rexsh_desc_thread(void); /* ... and its name */
void rexsh_stack_thread(void);                          /* ... and the end of its stack (shimapi234.c) */
void rexsh_raw_thread(void);                            /* ... and the hook for raw input (shimapi235.c) */

void rexsh_apc_thread(void);              /* shimapi217.c */
BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
#ifndef _WIN64
        rexw9_bind(inst);                 /* Windows 9x: working *W functions */
#endif
        rexsh_apt_init();
        rexsh_rng_init();
        rexsh_start_init();
        rexsh_fonts_attach(inst);
    } else if (reason == DLL_THREAD_DETACH) {
        rexsh_fls_thread();
        rexsh_desc_thread(); rexsh_stack_thread(); rexsh_raw_thread();
        rexsh_apc_thread();
    } else if (reason == DLL_PROCESS_DETACH) {
        rexsh_job_exit();
        rexsh_tray_exit();
        rexsh_fonts_detach();
    }
    return TRUE;
}

/* Lets a host confirm the shim version it bound to. Exported as
 * RexShimVersion via REXSHIM.def. */
long WINAPI rex_ShimVersion(void)
{
    return REX_VER_NUM;
}
