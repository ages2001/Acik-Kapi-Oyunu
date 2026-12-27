/* cfgtst.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * Executable memory with PAGE_TARGETS_INVALID (Windows 10, for Control Flow
 * Guard), as V8 asks for it when it is told Windows 10 (Node.js: "Fatal
 * javascript OOM").  Run it through REXLDR. */
#include <windows.h>
#include <stdio.h>
#define TI 0x40000000UL
static int bad;
static void is(const char *w, int ok, DWORD v) { if (!ok) bad++; printf("  %-58s %8lx  %s\n", w, v, ok ? "right" : "WRONG"); fflush(stdout); }
int main(void)
{
    BYTE *p; DWORD old = 0; MEMORY_BASIC_INFORMATION i; int (*f)(void);
    p = VirtualAlloc(NULL, 0x40000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE | TI); is("VirtualAlloc, executable, with the flag", p != NULL, p ? 0 : GetLastError());
    if (p) { p[0] = 0xB8; *(DWORD *)(p + 1) = 42; p[5] = 0xC3; f = (int (*)(void))p; is("code in it runs", f() == 42, 0); VirtualQuery(p, &i, sizeof i); is("its protection is PAGE_EXECUTE_READWRITE", i.Protect == PAGE_EXECUTE_READWRITE, i.Protect);
        { BOOL r = VirtualProtect(p, 0x1000, PAGE_EXECUTE_READ | TI, &old); DWORD e = GetLastError(); is("VirtualProtect with the flag", r && (old == PAGE_EXECUTE_READWRITE), r ? old : e); } VirtualQuery(p, &i, sizeof i); is("... done", i.Protect == PAGE_EXECUTE_READ, i.Protect); VirtualFree(p, 0, MEM_RELEASE); }
    SetLastError(0); p = VirtualAlloc(NULL, 0x1000, MEM_COMMIT, PAGE_READWRITE | TI); is("not executable: refused, ERROR_INVALID_PARAMETER", !p && GetLastError() == 87, p ? 0 : GetLastError());
    SetLastError(0); p = VirtualAlloc(NULL, 0x1000, MEM_COMMIT, 0x20000000UL | PAGE_READWRITE); is("a flag nobody knows: refused as before", !p && GetLastError() == 87, p ? 0 : GetLastError());
    p = VirtualAlloc(NULL, 0x1000, MEM_COMMIT, PAGE_READWRITE); is("without it: as always", p != NULL, 0); printf("%d wrong\n", bad); fflush(stdout); return bad;
}
