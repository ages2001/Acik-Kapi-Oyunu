/*
 * shimapi391.c - RetroExtender shim, batch 391: what 95, 98 and ME answer in another way
 *                than Windows NT: GetRandomRgn, VirtualQuery
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The system region of a window's DC (SYSRGN, 4: during WM_PAINT the part that has
 * to be drawn) counts from the corner of the screen on Windows NT and from the corner
 * of the DC on 95, 98 and ME (measured: src/test/rgntst.c).  Gecko and others move
 * it by the place of the window without asking what system they run on, so on 9x a
 * window painted another part than the one uncovered, and what had lain over it
 * stayed there (Java's set-up on 98, a window of the browser control).
 *
 * VirtualQuery names the memory of a loaded program or DLL MEM_IMAGE on Windows NT and
 * MEM_PRIVATE on 9x (measured: src/test/sehtst.c).  The C runtimes of Visual C++ 2005
 * and later ask before they call an exception's handler whether its table lies in an
 * image (_except_handler3, _ValidateEH3RN) and take the frame for a broken one if not:
 * no __try / __except of a DLL built with /GS- caught anything on 98 (Pale Moon's
 * MOZJS.DLL gives a thread its name so: "caused an exception 406D1388H").
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#define REXAPI

REXAPI int WINAPI rex_GetRandomRgn(HDC dc, HRGN rgn, INT which)
{
    typedef int (WINAPI *PGR)(HDC, HRGN, INT); static PGR sys;
    POINT o; int r;
    if (!sys) sys = (PGR)GetProcAddress(GetModuleHandleA("GDI32.DLL"), "GetRandomRgn");
    if (!sys) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return -1; }
    r = sys(dc, rgn, which);
    if (r == 1 && which == 4 && (GetVersion() & 0x80000000UL) && GetDCOrgEx(dc, &o)) OffsetRgn(rgn, o.x, o.y);
    return r;
}

static void image391(MEMORY_BASIC_INFORMATION *m)                       /* the memory of a module: MEM_IMAGE */
{
    MEMORY_BASIC_INFORMATION b; const BYTE *p; char f[MAX_PATH]; LONG o; DWORD e;
    if (m->State != MEM_COMMIT || m->Type == 0x01000000UL /* MEM_IMAGE */ || !m->AllocationBase) return;
    p = (const BYTE *)m->AllocationBase;
    if (VirtualQuery(p, &b, sizeof b) != sizeof b || b.State != MEM_COMMIT || !(b.Protect & 0xEE) || (b.Protect & PAGE_GUARD) || b.BaseAddress != (PVOID)p) return;
    if (p[0] != 'M' || p[1] != 'Z' || (o = *(const LONG *)(p + 0x3C)) < 0x40 || (DWORD)o + 0x60 > b.RegionSize) return;
    if (*(const DWORD *)(p + o) != 0x00004550UL || (DWORD)((const BYTE *)m->BaseAddress - p) >= *(const DWORD *)(p + o + 0x50)) return;
    e = GetLastError();
    if (GetModuleFileNameA((HMODULE)p, f, sizeof f)) m->Type = 0x01000000UL;    /* (a file read into memory is none) */
    SetLastError(e);
}
REXAPI SIZE_T WINAPI rex_VirtualQuery(LPCVOID a, PMEMORY_BASIC_INFORMATION m, SIZE_T n)
{
    SIZE_T r = VirtualQuery(a, m, n);
    if (r >= sizeof *m && (GetVersion() & 0x80000000UL)) image391(m);
    return r;
}
REXAPI SIZE_T WINAPI rex_VirtualQueryEx(HANDLE h, LPCVOID a, PMEMORY_BASIC_INFORMATION m, SIZE_T n)
{
    SIZE_T r = VirtualQueryEx(h, a, m, n);
    if (r >= sizeof *m && (GetVersion() & 0x80000000UL) && h == GetCurrentProcess()) image391(m);
    return r;
}
