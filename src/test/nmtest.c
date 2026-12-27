/*
 * nmtest.c - RetroExtender probe: the last error after creating a named
 *            object that did not exist yet
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * NMTEST output-file
 *
 * Sets the last error to ERROR_ALREADY_EXISTS (183), creates a new named
 * mutex, event, semaphore and file mapping, and prints GetLastError after
 * each, then creates each a second time (now it exists).  Programs that
 * allow one instance test GetLastError() == ERROR_ALREADY_EXISTS after
 * CreateMutex; a system that leaves a stale 183 for a new object makes
 * them believe another instance runs.
 */
#include <windows.h>
#include <stdio.h>

int main(int argc, char **argv)
{
    FILE *o; HANDLE h, h2; char n[64];
    if (argc < 2 || (o = fopen(argv[1], "w")) == NULL) return 2;
    fprintf(o, "NMTEST version %08lx\n", GetVersion());
    wsprintfA(n, "RexNmTestM%lu", GetCurrentProcessId());
    SetLastError(183); h = CreateMutexA(NULL, FALSE, n); fprintf(o, "mutex new: %p err=%lu\n", (void *)h, GetLastError());
    SetLastError(0); h2 = CreateMutexA(NULL, FALSE, n); fprintf(o, "mutex again: %p err=%lu\n", (void *)h2, GetLastError());
    wsprintfA(n, "RexNmTestE%lu", GetCurrentProcessId());
    SetLastError(183); h = CreateEventA(NULL, FALSE, FALSE, n); fprintf(o, "event new: %p err=%lu\n", (void *)h, GetLastError());
    SetLastError(0); h2 = CreateEventA(NULL, FALSE, FALSE, n); fprintf(o, "event again: %p err=%lu\n", (void *)h2, GetLastError());
    wsprintfA(n, "RexNmTestS%lu", GetCurrentProcessId());
    SetLastError(183); h = CreateSemaphoreA(NULL, 0, 1, n); fprintf(o, "semaphore new: %p err=%lu\n", (void *)h, GetLastError());
    SetLastError(0); h2 = CreateSemaphoreA(NULL, 0, 1, n); fprintf(o, "semaphore again: %p err=%lu\n", (void *)h2, GetLastError());
    wsprintfA(n, "RexNmTestF%lu", GetCurrentProcessId());
    SetLastError(183); h = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 4096, n); fprintf(o, "mapping new: %p err=%lu\n", (void *)h, GetLastError());
    SetLastError(0); h2 = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 4096, n); fprintf(o, "mapping again: %p err=%lu\n", (void *)h2, GetLastError());
    { WCHAR w[64]; int i; for (i = 0; n[i]; i++) w[i] = n[i]; w[i] = 'W'; w[i + 1] = 0;
      SetLastError(183); h = CreateMutexW(NULL, FALSE, w); fprintf(o, "mutexW new: %p err=%lu\n", (void *)h, GetLastError()); }
    fclose(o);
    return 0;
}
