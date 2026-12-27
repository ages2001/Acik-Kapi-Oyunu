/* endtst.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * A process that ends while its threads come and go ends every time: 60 of
 * them one after the other, each with six threads that start and end others,
 * and ExitProcess in the middle of it.  Run it through REXLDR (before
 * src/common/dllend.c some stayed for ever, REXCORE's runtime library waiting
 * for a lock of a thread that was no more). */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static DWORD WINAPI leaf(LPVOID p) { (void)p; return 0; }
static DWORD WINAPI maker(LPVOID p) { DWORD id; (void)p; for (;;) { HANDLE h = CreateThread(NULL, 0, leaf, NULL, 0, &id); if (h) { WaitForSingleObject(h, 200); CloseHandle(h); } else Sleep(1); } return 0; }
int main(int argc, char **argv)
{
    char own[MAX_PATH], c[400]; STARTUPINFOA si; PROCESS_INFORMATION pi; int i, stuck = 0, wrong = 0; DWORD x, id, t0 = GetTickCount();
    if (argc > 1) { for (i = 0; i < 6; i++) CreateThread(NULL, 0, maker, NULL, 0, &id); Sleep(atoi(argv[1])); ExitProcess(5); }
    GetModuleFileNameA(NULL, own, sizeof own);
    for (i = 0; i < 60; i++) {
        sprintf(c, "\"%s\" %d", own, 20 + i * 7 % 90); memset(&si, 0, sizeof si); si.cb = sizeof si;
        if (!CreateProcessA(own, c, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { printf("not started: %lu\n", GetLastError()); wrong++; break; }
        if (WaitForSingleObject(pi.hProcess, 10000) != WAIT_OBJECT_0) { stuck++; printf("  number %d does not end\n", i); fflush(stdout); TerminateProcess(pi.hProcess, 9); } else if (GetExitCodeProcess(pi.hProcess, &x) && x != 5) { wrong++; printf("  number %d: result %lx\n", i, x); }
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    }
    printf("%d started, %d do not end, %d other results, %lu ms\n%d wrong\n", i, stuck, wrong, GetTickCount() - t0, stuck + wrong); fflush(stdout); return stuck + wrong;
}
