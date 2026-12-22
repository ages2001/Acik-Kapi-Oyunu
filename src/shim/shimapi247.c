/*
 * shimapi247.c - RetroExtender shim, batch 247: small answers of Windows 95 / 98
 *                / ME that programs for Windows NT do not expect
 * by ages2001
 *
 *   GetUserNameA    nobody logged on: src/common/rexuser.h
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#include "rexuser.h"

#define REXAPI
REXAPI BOOL WINAPI rex_GetUserNameA(LPSTR out, LPDWORD n) { return rexl_user_name(out, n); }

int rexsh_user9x_override(const char *name) { return (GetVersion() & 0x80000000UL) && !rexl_ncmp(name, "GetUserNameA"); }
