/*
 * ldtest.c - RetroExtender probe: does the system loader take these images?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * LDTEST output-file [-l] program...
 *
 * Starts each program with CreateProcessA and writes the result: the error
 * code when the loader refuses it, else its exit code (a program still
 * running after 10 seconds is ended).  Also LoadLibraryExA(..., DONT_RESOLVE_
 * DLL_REFERENCES) on the same file, which reports what the loader thinks of
 * the image without starting it.  With -l only that is done (images that
 * are not meant to run: bisecting what the loader refuses).
 */
#include <windows.h>
#include <stdio.h>

int main(int argc, char **argv)
{
    FILE *out; int i, first = 2, loadonly = 0;
    if (argc < 2 || (out = fopen(argv[1], "w")) == NULL) return 2;
    fprintf(out, "GetVersion=%08lX\n", GetVersion());
    if (argc > 2 && !lstrcmpA(argv[2], "-l")) { loadonly = 1; first = 3; }
    for (i = first; i < argc; i++) {
        STARTUPINFOA si; PROCESS_INFORMATION pi; char cmd[MAX_PATH + 4]; HMODULE m; DWORD rc = 0;
        ZeroMemory(&si, sizeof si); si.cb = sizeof si;
        wsprintfA(cmd, "\"%s\"", argv[i]);
        SetLastError(0);
        if (loadonly) fprintf(out, "%s:\n", argv[i]);
        else if (CreateProcessA(argv[i], cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
            if (WaitForSingleObject(pi.hProcess, 10000) == WAIT_TIMEOUT) { TerminateProcess(pi.hProcess, 99); fprintf(out, "%s: started, still running after 10 s\n", argv[i]); }
            else { GetExitCodeProcess(pi.hProcess, &rc); fprintf(out, "%s: started, exit code %lu\n", argv[i], rc); }
            CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
        } else fprintf(out, "%s: CreateProcess error %lu\n", argv[i], GetLastError());
        SetLastError(0);
        m = LoadLibraryExA(argv[i], NULL, DONT_RESOLVE_DLL_REFERENCES);
        fprintf(out, "  LoadLibraryEx: %p error %lu\n", m, m ? 0UL : GetLastError());
        if (m) FreeLibrary(m);
        fflush(out);
    }
    fclose(out);
    return 0;
}
