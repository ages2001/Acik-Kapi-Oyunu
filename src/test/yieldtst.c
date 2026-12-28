/* yieldtst.c - RetroExtender (REX) by the Retro Driver Consortium, GPL-2.0
 * A thread waits with SwitchToThread for one of a lower priority: that one has to get the processor.  Through REXLDR. */
#include <windows.h>
#include <stdio.h>
static volatile LONG done;
static DWORD WINAPI low(LPVOID x) { volatile DWORD k; (void)x; for (k = 0; k < 3000000; k++) ; done = 1; return 0; }
int main(void)
{
    BOOL (WINAPI *y)(void) = (BOOL (WINAPI *)(void))GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "SwitchToThread"); DWORD id, t0; HANDLE h; int bad;
    if (!y) { printf("no SwitchToThread\n"); return 1; }
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST); h = CreateThread(NULL, 0, low, NULL, CREATE_SUSPENDED, &id); SetThreadPriority(h, THREAD_PRIORITY_LOWEST);
    t0 = GetTickCount(); ResumeThread(h); while (!done && GetTickCount() - t0 < 8000) y();
    t0 = GetTickCount() - t0; bad = !done; printf("  the lower thread was done after %lu ms  %s\n%d wrong\n", t0, bad ? "WRONG" : "right", bad); fflush(stdout); return bad;
}
