/* BD.DLL: its start registers thread data with a callback, then faults */
#include <windows.h>
typedef DWORD (WINAPI *FA)(PVOID); typedef BOOL (WINAPI *FS)(DWORD, PVOID);
static void WINAPI gone(PVOID v) { (void)v; Beep(400, 10); }
BOOL WINAPI LibMain(HINSTANCE h, DWORD why, LPVOID r)
{
    (void)h; (void)r;
    if (why == DLL_PROCESS_ATTACH) {
        HMODULE k = GetModuleHandleA("KERNEL32.DLL"); FA a = (FA)GetProcAddress(k, "FlsAlloc"); FS s = (FS)GetProcAddress(k, "FlsSetValue");
        if (a && s) { DWORD i = a((PVOID)gone); s(i, (PVOID)1); }
        *(volatile int *)16 = 1;
    }
    return TRUE;
}
