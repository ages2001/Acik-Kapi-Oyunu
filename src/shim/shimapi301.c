/*
 * shimapi301.c - RetroExtender shim, batch 301: handles on their way to another process, before Windows 2000
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   HICON_ HDC_ HRGN_ HFONT_ HMONITOR_ HWND_ HMENU_ HACCEL_ HBRUSH_ UserSize UserMarshal UserUnmarshal UserFree
 *             What a proxy made by MIDL calls for a handle among the arguments
 *             of a COM method.  The OLE32 of NT 4.0 SP1 has them for windows,
 *             menus, accelerator tables and brushes, not for the others: a
 *             library that imports one did not load at all ("entry point not
 *             found" - WINDOWSCODECS.DLL, so GDI+ read no PNG picture, and
 *             WinRAR's toolbar was empty; ACTXPRXY.DLL).
 *             On the wire a handle is a RemotableHandle, eight bytes: the
 *             word "WdtR" and the handle's number.  USER and GDI handles are
 *             numbers the whole session knows; to another machine none goes.
 *   I_RpcExceptionFilter
 *             The question in RpcExcept(): is this exception one of the
 *             call (1: handle it), or a fault of the program itself (0: look
 *             further)?  Measured: MSI.DLL did not load on NT 4.0 SP1 for want
 *             of it.
 */
#include <windows.h>
#include "rex.h"

#ifndef REXAPI
#define REXAPI
#endif

#define WDT_REMOTE301 0x52746457UL                         /* "WdtR": WDT_REMOTE_CALL */
#define ELSEWHERE301(f) (LOWORD(*(f)) == 2)                /* MSHCTX_DIFFERENTMACHINE */

static ULONG size301(ULONG *f, ULONG n)
{
    if (ELSEWHERE301(f)) RaiseException(1733UL /* RPC_S_INVALID_TAG */, 0, 0, NULL);
    return ((n + 3) & ~3UL) + 8;
}
static BYTE *marshal301(ULONG *f, BYTE *p, HANDLE *h)
{
    if (ELSEWHERE301(f)) RaiseException(1733UL, 0, 0, NULL);
    p = (BYTE *)(((ULONG_PTR)p + 3) & ~(ULONG_PTR)3);
    ((DWORD *)p)[0] = WDT_REMOTE301; ((DWORD *)p)[1] = (DWORD)(ULONG_PTR)*h;
    return p + 8;
}
static BYTE *unmarshal301(ULONG *f, BYTE *p, HANDLE *h)
{
    (void)f;
    p = (BYTE *)(((ULONG_PTR)p + 3) & ~(ULONG_PTR)3);
    if (((DWORD *)p)[0] != WDT_REMOTE301) RaiseException(1783UL /* RPC_X_BAD_STUB_DATA */, 0, 0, NULL);
    *h = (HANDLE)(LONG_PTR)(LONG)((DWORD *)p)[1];
    return p + 8;
}
#define H301(t) \
REXAPI ULONG WINAPI rex_##t##_UserSize(ULONG *f, ULONG n, HANDLE *h) { (void)h; return size301(f, n); } \
REXAPI BYTE *WINAPI rex_##t##_UserMarshal(ULONG *f, BYTE *p, HANDLE *h) { return marshal301(f, p, h); } \
REXAPI BYTE *WINAPI rex_##t##_UserUnmarshal(ULONG *f, BYTE *p, HANDLE *h) { return unmarshal301(f, p, h); } \
REXAPI void WINAPI rex_##t##_UserFree(ULONG *f, HANDLE *h) { (void)f; (void)h; }
H301(HICON)
H301(HDC)
H301(HRGN)
H301(HFONT)
H301(HMONITOR)
H301(HWND)
H301(HMENU)
H301(HACCEL)
H301(HBRUSH)

REXAPI int WINAPI rex_I_RpcExceptionFilter(ULONG code)
{
    switch (code) {
    case 0x80000002UL:              /* a wrong alignment */
    case 0x80000003UL:              /* a breakpoint */
    case 0xC0000005UL:              /* an access violation */
    case 0xC000001DUL:              /* an instruction that is none */
    case 0xC0000096UL:              /* a privileged one */
    case 0xC00000AAUL:              /* one at a wrong address */
    case 0xC00000FDUL:              /* the stack is full */
    case 0xC0000194UL:              /* a deadlock */
        return EXCEPTION_CONTINUE_SEARCH;
    }
    return EXCEPTION_EXECUTE_HANDLER;
}
