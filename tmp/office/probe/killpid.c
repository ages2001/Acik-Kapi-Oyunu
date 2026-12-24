/* killpid.c PID... - ends processes of the test guest (office worker's scratch tool) */
#include <windows.h>
#include <stdlib.h>
int main(int argc, char **argv)
{
    int i;
    for (i = 1; i < argc; i++) { HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, (DWORD)atol(argv[i])); if (h) { TerminateProcess(h, 9); CloseHandle(h); } }
    return 0;
}
