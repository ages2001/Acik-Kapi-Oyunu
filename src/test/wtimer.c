/*
 * wtimer.c - waitable timers: made in every way, set in both, do they come and in time?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows 98 has CreateWaitableTimerW in KERNEL32 with nothing behind it; Firefox 162 stops where SetWaitableTimerEx says no.
 * WTIMER OUT.TXT
 */
#include <windows.h>
#include <stdio.h>
typedef HANDLE (WINAPI *CA)(LPSECURITY_ATTRIBUTES, BOOL, LPCSTR); typedef HANDLE (WINAPI *CW)(LPSECURITY_ATTRIBUTES, BOOL, LPCWSTR); typedef HANDLE (WINAPI *XW)(LPSECURITY_ATTRIBUTES, LPCWSTR, DWORD, DWORD);
typedef HANDLE (WINAPI *XA)(LPSECURITY_ATTRIBUTES, LPCSTR, DWORD, DWORD); typedef BOOL (WINAPI *ST)(HANDLE, const LARGE_INTEGER *, LONG, PVOID, PVOID, BOOL); typedef BOOL (WINAPI *SX)(HANDLE, const LARGE_INTEGER *, LONG, PVOID, PVOID, PVOID, ULONG);
typedef HANDLE (WINAPI *OW)(DWORD, BOOL, LPCWSTR);
static FILE *o; static int bad; static ST st; static SX sx;
static void one(const char *what, HANDLE h, int ex)
{
    LARGE_INTEGER d; DWORD t, w = 0; BOOL r = FALSE; DWORD e = GetLastError(); int ok;
    d.QuadPart = -2000000;                       /* 0.2 s from now */
    t = GetTickCount(); if (h) { r = ex ? (sx ? sx(h, &d, 0, NULL, NULL, NULL, 0) : FALSE) : (st ? st(h, &d, 0, NULL, NULL, FALSE) : FALSE); e = r ? 0 : GetLastError(); w = WaitForSingleObject(h, 3000); }
    t = GetTickCount() - t; ok = h && r && w == WAIT_OBJECT_0 && t >= 150 && t < 1500; if (!ok) bad++;
    fprintf(o, "  %-34s handle %08lx, set %d (error %lu), wait %lx after %lu ms  %s\n", what, (DWORD)(ULONG_PTR)h, r, e, w, t, ok ? "right" : "WRONG"); fflush(o); if (h) CloseHandle(h);
}
int main(int c, char **v)
{
    HMODULE k = GetModuleHandleA("KERNEL32.DLL"); CA ca = (CA)GetProcAddress(k, "CreateWaitableTimerA"); CW cw = (CW)GetProcAddress(k, "CreateWaitableTimerW"); XW xw = (XW)GetProcAddress(k, "CreateWaitableTimerExW");
    XA xa = (XA)GetProcAddress(k, "CreateWaitableTimerExA"); OW ow = (OW)GetProcAddress(k, "OpenWaitableTimerW"); HANDLE h, h2;
    if (c < 2 || !(o = fopen(v[1], "w"))) return 2;
    st = (ST)GetProcAddress(k, "SetWaitableTimer"); sx = (SX)GetProcAddress(k, "SetWaitableTimerEx");
    one("CreateWaitableTimerA", ca ? ca(NULL, FALSE, NULL) : NULL, 0); one("CreateWaitableTimerW", cw ? cw(NULL, FALSE, NULL) : NULL, 0); one("CreateWaitableTimerW with a name", cw ? cw(NULL, TRUE, L"REXWT1") : NULL, 0);
    one("CreateWaitableTimerExA", xa ? xa(NULL, NULL, 0, 0x1F0003) : NULL, 0); one("CreateWaitableTimerExW", xw ? xw(NULL, NULL, 0, 0x1F0003) : NULL, 0);
    one("CreateWaitableTimerExW, ...TimerEx", xw ? xw(NULL, NULL, 1, 0x1F0003) : NULL, 1); one("CreateWaitableTimerExW, high res.", xw ? xw(NULL, NULL, 2, 0x1F0003) : NULL, 1);
    h = cw ? cw(NULL, TRUE, L"REXWT2") : NULL; h2 = ow && h ? ow(0x1F0003, FALSE, L"REXWT2") : NULL; one("OpenWaitableTimerW", h2, 0); if (h) CloseHandle(h);
    fprintf(o, "%d wrong\n", bad); fclose(o);
    return bad != 0;
}
