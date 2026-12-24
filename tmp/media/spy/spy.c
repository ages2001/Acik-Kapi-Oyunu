#include <windows.h>
#include <stdlib.h>
#include <stdio.h>
int main(int argc, char **argv)
{
    HMODULE m = LoadLibraryA("SPYDLL.DLL"); HOOKPROC p = m ? (HOOKPROC)GetProcAddress(m, "SpyProc") : NULL; HWND w = FindWindowA(argv[1], NULL); DWORD t = w ? GetWindowThreadProcessId(w, NULL) : 0; HHOOK h;
    if (!p) p = m ? (HOOKPROC)GetProcAddress(m, "_SpyProc@12") : NULL;
    if (!p || !t) { printf("dll %p proc %p window %p\n", m, p, w); return 1; }
    h = SetWindowsHookExA(WH_CALLWNDPROC, p, m, t); if (!h) { printf("no hook %lu\n", GetLastError()); return 1; }
    Sleep(1000 * (argc > 2 ? atoi(argv[2]) : 20)); UnhookWindowsHookEx(h); Sleep(500);
    return 0;
}
