/* KILL PID : ends a process of the test machine */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
int main(int c, char **v)
{
    HANDLE p; DWORD pid = c > 1 ? (DWORD)atol(v[1]) : 0; FILE *f = fopen("D:\\T1\\KILL.TXT", "w");
    p = pid ? OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pid) : NULL;
    if (!p) { if (f) { fprintf(f, "no process %lu, error %lu\n", pid, GetLastError()); fclose(f); } return 1; }
    if (f) fprintf(f, "%lu: %s\n", pid, TerminateProcess(p, 1602) && WaitForSingleObject(p, 20000) == WAIT_OBJECT_0 ? "ended" : "NOT ended");
    if (f) fclose(f);
    return 0;
}
