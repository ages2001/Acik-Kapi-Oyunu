/* memst.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0: the machine's memory and page file, in KB */
#include <windows.h>
#include <stdio.h>
int main(void)
{
    MEMORYSTATUS m; m.dwLength = sizeof m; GlobalMemoryStatus(&m);
    printf("load %lu%%  ram %lu of %lu  commit left %lu of %lu\n", m.dwMemoryLoad, (DWORD)(m.dwAvailPhys >> 10), (DWORD)(m.dwTotalPhys >> 10), (DWORD)(m.dwAvailPageFile >> 10), (DWORD)(m.dwTotalPageFile >> 10));
    return 0;
}
