/*
 * stdinh.c - guest probe: the standard handles of a child process that is made without handing down handles
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   STDINH LOG > FILE      (run it with its output going to a file)
 *
 * A console program made with CreateProcess, bInheritHandles FALSE and no
 * STARTF_USESTDHANDLES, writes to the same place as its parent on current
 * Windows: the three standard handles are copied for it.  The log says what
 * the child found, and FILE must hold both lines.
 */
#include <windows.h>
#include <stdio.h>
int main(int argc, char **argv)
{
    char b[600]; STARTUPINFOA si; PROCESS_INFORMATION pi; HANDLE o = GetStdHandle(STD_OUTPUT_HANDLE); DWORD n, e; BOOL w; FILE *f; int inh;
    if (argc < 2) return 1;
    if (argc > 2) {
        SetLastError(0); w = WriteFile(o, "child\r\n", 7, &n, NULL); e = GetLastError();
        if ((f = fopen(argv[1], "a")) != NULL) { fprintf(f, "%s: output %p type %lu, written %d error %lu\n", argv[2], o, GetFileType(o), w, e); fclose(f); }
        return 0;
    }
    WriteFile(o, "parent\r\n", 8, &n, NULL);
    for (inh = 0; inh < 2; inh++) {
        memset(&si, 0, sizeof si); si.cb = sizeof si;
        sprintf(b, "%s %s inherit=%d", argv[0], argv[1], inh);
        if (!CreateProcessA(NULL, b, NULL, NULL, inh, 0, NULL, NULL, &si, &pi)) return 2;
        WaitForSingleObject(pi.hProcess, INFINITE); CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    }
    return 0;
}
