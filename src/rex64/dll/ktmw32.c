/*
 * RetroExtender - REX64: KTMW32.DLL for x64 programs on 32-bit Windows: there are no transactions
 * of files here, and every function says so.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
#include "rex.h"
#define NO(v) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return v; }
EXP HANDLE WINAPI CreateTransaction(void *s, GUID *u, DWORD o, DWORD l, DWORD f, DWORD ms, WCHAR *d) NO(INVALID_HANDLE_VALUE)
EXP HANDLE WINAPI OpenTransaction(DWORD a, GUID *u) NO(INVALID_HANDLE_VALUE)
EXP BOOL WINAPI CommitTransaction(HANDLE t) NO(0)
EXP BOOL WINAPI RollbackTransaction(HANDLE t) NO(0)
int WINAPI DllMain(void *h, unsigned why, void *r) { return 1; }
