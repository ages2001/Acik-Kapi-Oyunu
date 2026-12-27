/*
 * rn_pre.h - REXNET.DLL: included before every Wine source file
 * by the Retro Driver Consortium (initial development: ages2001)
 */
#ifndef RN_PRE_H
#define RN_PRE_H
#include <stdarg.h>
#include <stddef.h>
#include <windef.h>
#include <winbase.h>
/* one DLL, one DllMain: each module's is called by rnmain.c under its own
 * name; none of them may switch the thread messages off for the others */
#define DllMain RN_DLLMAIN
#define DisableThreadLibraryCalls(h) ((void)(h), TRUE)
/* the DLLs this one stands for are this one (rnmain.c) */
HMODULE WINAPI rn_LoadLibraryW(const WCHAR *name);
#define LoadLibraryW rn_LoadLibraryW
FARPROC WINAPI rn_GetProcAddress(HMODULE m, LPCSTR name);
#define GetProcAddress rn_GetProcAddress
#endif
