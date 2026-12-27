/*
 * shimapi67.c - RetroExtender shim, batch 67: the heaps of a process and what is in them (Windows NT 3.1)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * exports: GetProcessHeaps HeapWalk
 *
 * Every other system has them; NT 3.1 only has the forms its debugger uses.
 * RtlQueryProcessHeapInformation lists the heaps.  RtlSnapShotHeap copies a
 * heap's blocks without their addresses, which HeapWalk wants; so the walk is
 * done here, over the same structures (read from RtlSnapShotHeap and
 * RtlSizeHeap of NTDLL, build 528):
 *
 *   heap     +10h EEFFEEFFh, +14h flags, +48h up to 16 segments
 *   segment  +24h pages, +28h first block, +2Ch end, +30h pages not committed,
 *            +38h list of those: next, address, size
 *   block    +0 size in units of 16 bytes, +2 size of the one before, +5 flags
 *            (1 in use, 8 the last one before a gap), +8 bytes left over;
 *            its 16 bytes stand before the data
 *
 * Blocks too large for a segment (allocated from the system directly) are not
 * in the segments and are left out, as RtlSnapShotHeap leaves them out.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
typedef struct { PVOID data; DWORD cb; BYTE over, region; WORD flags; union { struct { HANDLE mem; DWORD res[3]; } b; struct { DWORD com, uncom; PVOID first, last; } r; } u; } PHE67;       /* PROCESS_HEAP_ENTRY */
#define REGION67 1
#define GAP67    2
#define BUSY67   4
static int nt31_67(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3 && HIBYTE(LOWORD(v)) < 50; }

REXAPI DWORD WINAPI rex_GetProcessHeaps(DWORD n, PHANDLE h)
{
    typedef DWORD (WINAPI *P)(DWORD, PHANDLE); typedef LONG (NTAPI *PQ)(DWORD *, ULONG, PULONG); P f = (P)rexl_proc("KERNEL32.DLL", "GetProcessHeaps"); PQ q; DWORD b[258], i; ULONG got;
    if (f) return f(n, h);
    q = (PQ)rexl_proc("NTDLL.DLL", "RtlQueryProcessHeapInformation");
    if (!q || q(b, sizeof b, &got) < 0) { if (n && h) h[0] = GetProcessHeap(); return 1; }
    for (i = 0; i < b[0] && i < n && h; i++) h[i] = (HANDLE)(ULONG_PTR)b[1 + i];
    return b[0];
}
#if !defined(_WIN64)
#define D67(p, o) (*(DWORD *)((BYTE *)(p) + (o)))
static BOOL region67(BYTE *heap, int k, PHE67 *e)                       /* segment k or the next there is */
{
    BYTE *s = NULL;
    for (; k < 16 && (s = (BYTE *)(ULONG_PTR)D67(heap, 0x48 + 4 * k)) == NULL; k++) ;
    if (k >= 16) { SetLastError(ERROR_NO_MORE_ITEMS); return FALSE; }
    memset(e, 0, sizeof *e);
    e->data = s; e->region = (BYTE)k; e->flags = REGION67; e->over = 0;
    e->u.r.com = (D67(s, 0x24) - D67(s, 0x30)) << 12; e->u.r.uncom = D67(s, 0x30) << 12; e->u.r.first = (PVOID)(ULONG_PTR)D67(s, 0x28); e->u.r.last = (PVOID)(ULONG_PTR)D67(s, 0x2C);
    e->cb = (DWORD)((BYTE *)e->u.r.first - s);
    return TRUE;
}
static void block67(BYTE *b, int k, PHE67 *e)
{
    DWORD all = (DWORD)*(WORD *)b << 4;
    memset(e, 0, sizeof *e);
    e->data = b + 16; e->region = (BYTE)k; e->flags = b[5] & 1 ? BUSY67 : 0; e->over = 16;
    e->cb = all - 16; if ((b[5] & 1) && e->cb >= b[8]) { e->cb -= b[8]; e->over = (BYTE)(16 + (b[8] < 240 ? b[8] : 239)); }
}
static BOOL walk67(BYTE *heap, PHE67 *e)
{
    BYTE *s, *b, *end; DWORD *u; int k = e->region;
    if (!e->data) return region67(heap, 0, e);
    if (k >= 16 || (s = (BYTE *)(ULONG_PTR)D67(heap, 0x48 + 4 * k)) == NULL) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    end = (BYTE *)(ULONG_PTR)D67(s, 0x2C);
    if (e->flags & REGION67) b = (BYTE *)(ULONG_PTR)D67(s, 0x28);
    else if (e->flags & GAP67) b = (BYTE *)e->data + e->cb;
    else {
        b = (BYTE *)e->data - 16;
        if (b < s || b >= end || !*(WORD *)b) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
        if (b[5] & 8) {                                                 /* the last one before a gap: memory that is only reserved */
            b += (DWORD)*(WORD *)b << 4;
            for (u = (DWORD *)(ULONG_PTR)D67(s, 0x38); u; u = (DWORD *)(ULONG_PTR)u[0])
                if ((BYTE *)(ULONG_PTR)u[1] == b) { memset(e, 0, sizeof *e); e->data = b; e->cb = u[2]; e->region = (BYTE)k; e->flags = GAP67; return TRUE; }
            return region67(heap, k + 1, e);
        }
        b += (DWORD)*(WORD *)b << 4;
    }
    if (b >= end) return region67(heap, k + 1, e);
    block67(b, k, e);
    return TRUE;
}
#endif
REXAPI BOOL WINAPI rex_HeapWalk(HANDLE h, PVOID e)
{
    typedef BOOL (WINAPI *P)(HANDLE, PVOID); P f = (P)rexl_proc("KERNEL32.DLL", "HeapWalk");
    if (f) return f(h, e);
#if !defined(_WIN64)
    if (!e) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (nt31_67()) {
        typedef LONG (NTAPI *PL)(HANDLE); PL lock = (PL)rexl_proc("NTDLL.DLL", "RtlLockHeap"), unlock = (PL)rexl_proc("NTDLL.DLL", "RtlUnlockHeap"); BOOL r; DWORD err; int own;
        if (!h || ((ULONG_PTR)h & 0xFFFF) || IsBadReadPtr(h, 0x88) || D67(h, 0x10) != 0xEEFFEEFFUL) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
        own = lock && unlock && !(D67(h, 0x14) & HEAP_NO_SERIALIZE);
        if (own) lock(h);
        r = walk67((BYTE *)h, (PHE67 *)e); err = GetLastError();
        if (own) unlock(h);
        SetLastError(err);
        return r;
    }
#endif
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}
