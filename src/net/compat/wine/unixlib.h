/*
 * wine/unixlib.h - REXNET.DLL: the "Unix library" of a Wine module is mbed TLS here
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * In Wine these calls leave Windows code for a library of the host system
 * (GnuTLS).  In REXNET each module's table of functions is written on
 * mbed TLS (rnschan.c, rnbcrypt.c, rncrypt.c) and called directly.
 * RN_UNIX_TABLE is the module's table (tools/mknet.sh).
 */
#ifndef RN_WINE_UNIXLIB_H
#define RN_WINE_UNIXLIB_H
#include <winternl.h>
typedef UINT64 unixlib_handle_t;
typedef unixlib_handle_t unixlib_module_t;
typedef NTSTATUS (*unixlib_entry_t)( void *args );
#ifdef RN_UNIX_TABLE
extern const unixlib_entry_t RN_UNIX_TABLE[];
static unixlib_handle_t __wine_unixlib_handle __attribute__((unused)) = 1;
#define __wine_init_unix_call() ((NTSTATUS)0)
#define WINE_UNIX_CALL( code, args ) (RN_UNIX_TABLE[(code)]( args ))
#endif
#endif
