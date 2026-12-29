/*
 * heaphot.c - does a window's thread get on while a thread of the background uses the process heap?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   HEAPHOT [FILE]    two threads of normal priority count all the time, one of the lowest priority takes and gives back memory of the
 *                     process heap without end; the window's thread, one step above all of them, asks for messages and window sizes.
 *                     How many rounds in 8 seconds, and the longest round.  Through REXLDR (Google Chrome on NT 3.1: minutes).
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
static volatile LONG stop; static volatile DWORD n[3];
static DWORD WINAPI hog(LPVOID x) { while (!stop) n[(int)x]++; return 0; }
static DWORD WINAPI heap(LPVOID x) { (void)x; while (!stop) { void *p = HeapAlloc(GetProcessHeap(), 0, 200), *q = HeapAlloc(GetProcessHeap(), 0, 3000); HeapFree(GetProcessHeap(), 0, p); HeapFree(GetProcessHeap(), 0, q); n[2]++; } return 0; }
int main(int argc, char **argv)
{
    FILE *o = argc > 1 ? fopen(argv[1], "w") : stdout; HWND h; MSG m; RECT r; DWORD id, t0, t, w = 0, k = 0, v = GetVersion(); HANDLE a[3]; int i, bad;
    if (!o) return 99;
    h = CreateWindowExA(0, "STATIC", "HEAPHOT", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40, 300, 120, NULL, NULL, GetModuleHandleA(NULL), NULL);
    for (i = 0; i < 2; i++) a[i] = CreateThread(NULL, 0, hog, (LPVOID)i, 0, &id);
    a[2] = CreateThread(NULL, 0, heap, NULL, 0, &id); SetThreadPriority(a[2], THREAD_PRIORITY_LOWEST); SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    for (t0 = GetTickCount(); GetTickCount() - t0 < 8000; k++) { t = GetTickCount(); if (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m); GetClientRect(h, &r); GetForegroundWindow(); t = GetTickCount() - t; if (t > w) w = t; if (k % 4 == 3) Sleep(10); }
    stop = 1; for (i = 0; i < 3; i++) WaitForSingleObject(a[i], 20000); bad = k < 200 || w > 400;
    fprintf(o, "Windows %d.%d: %lu rounds, the longest %lu ms; the background used the heap %lu times  %s\n%d wrong\n", LOBYTE(LOWORD(v)), HIBYTE(LOWORD(v)), k, w, n[2], bad ? "WRONG" : "right", bad); if (o != stdout) fclose(o); return bad;
}
