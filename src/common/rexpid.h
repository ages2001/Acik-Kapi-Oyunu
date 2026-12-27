/*
 * rexpid.h - process ids on Windows 9x as programs for Windows NT expect them
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * A Windows 95 / 98 / ME process id is an obfuscated pointer: 0xFFFxxxxx.
 * Programs written for Windows NT keep process ids in signed 32-bit
 * variables and check the conversion - Firefox stops with
 * MOZ_RELEASE_ASSERT(IsInBounds) in ContentParent::LaunchSubprocessResolve
 * as soon as it learns the id of a process it started.
 *
 * On Windows 9x, RetroExtender therefore hands a program the complement of
 * the system's id (a small positive number) and takes the complement back
 * wherever the program passes an id in: GetCurrentProcessId, GetProcessId,
 * OpenProcess, CreateProcess (PROCESS_INFORMATION), GetWindowThreadProcessId,
 * the Toolhelp lists, EnumProcesses, NtQuerySystemInformation.  The mapping
 * is the same in every process, so an id one program passes to another on
 * its command line still names the right process.  0 and 0xFFFFFFFF stay as
 * they are ("this process" / "none" in several calls).
 *
 * REX_REALPIDS=1 in the environment (a profile's Env=) turns this off for a
 * program that needs the system's own ids.  Nothing is changed on Windows NT.
 */
#ifndef REXPID_H
#define REXPID_H
#include <windows.h>

static int rexpid_on(void)
{
    static int on = -1;
    if (on < 0) {
        char v[8];
        on = (GetVersion() & 0x80000000UL) != 0 &&
             !(GetEnvironmentVariableA("REX_REALPIDS", v, sizeof v) && v[0] == '1');
    }
    return on;
}
/* the program's id for the system's, and back (the same operation) */
static DWORD rexpid_flip(DWORD pid)
{
    if (pid == 0 || pid == 0xFFFFFFFFUL || !rexpid_on()) return pid;
    return ~pid;
}
#endif
