/*
 * wine/unixlib.h - RetroExtender DirectWrite (REXDW): the "Unix call" is a plain call
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * In Wine the font back-end (freetype.c) lives on the Unix side and is
 * reached through __wine_unix_call().  In REXDW it is part of the same DLL.
 */
#ifndef REXDW_UNIXLIB_H
#define REXDW_UNIXLIB_H
#include <windef.h>
#include <winternl.h>
typedef NTSTATUS (*unixlib_entry_t)(void *args);
extern const unixlib_entry_t __wine_unix_call_funcs[];
static inline NTSTATUS __wine_init_unix_call(void) { return 0; }
NTSTATUS rexdw_backend_call(unsigned int code, void *args);      /* rexdw.c: the call, traced when REXDW_TRACE is set */
#define WINE_UNIX_CALL(code, args) rexdw_backend_call(code, args)
#endif
