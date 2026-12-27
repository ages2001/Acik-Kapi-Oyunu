/*
 * runwait.c - RetroExtender probe: start a program, wait, write its exit code
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * RUNWAIT output-file command line...
 *
 * The exit code tells a program that ended by itself (0, or its own code)
 * from one that died of an exception (the exception code, 0xC0000005 and
 * the like) or of a fast-fail / CHECK (0xC0000409, 0x80000003).
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    char cmd[4096] = ""; int i; STARTUPINFOA si; PROCESS_INFORMATION pi; DWORD code = 0, t0; FILE *o;
    if (argc < 3) { printf("RUNWAIT output-file command line...\n"); return 2; }
    for (i = 2; i < argc; i++) {
        if (strlen(cmd) + strlen(argv[i]) + 4 >= sizeof cmd) break;
        if (i > 2) strcat(cmd, " ");
        if (strchr(argv[i], ' ')) { strcat(cmd, "\""); strcat(cmd, argv[i]); strcat(cmd, "\""); } else strcat(cmd, argv[i]);
    }
    o = fopen(argv[1], "w");
    if (!o) return 2;
    memset(&si, 0, sizeof si); si.cb = sizeof si;
    t0 = GetTickCount();
    if (!CreateProcessA(NULL, cmd, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) {
        fprintf(o, "CreateProcess failed, error %lu: %s\n", GetLastError(), cmd); fclose(o); return 1;
    }
    fprintf(o, "started: %s\n", cmd); fflush(o);
    WaitForSingleObject(pi.hProcess, INFINITE);
    GetExitCodeProcess(pi.hProcess, &code);
    fprintf(o, "exit code 0x%08lx after %lu ms\n", code, GetTickCount() - t0);
    fclose(o);
    return 0;
}
