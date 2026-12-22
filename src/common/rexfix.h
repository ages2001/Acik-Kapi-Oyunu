/*
 * rexfix.h - functions a system has but answers otherwise than the later ones
 * by ages2001
 *
 * One table for both sides: REXLDR / REXSETUP bind a program's import of such a
 * function to REXSHIM on the systems named (rexhost.h, rexh_lacks), and
 * REXCORE's GetProcAddress gives REXSHIM's there (RexWantsOverride,
 * shimapi17.c).  Each entry was measured, by Wine's conformance tests or by a
 * probe of src/test (docs/WINETEST.md says what differs).
 */
#ifndef REXFIX_H
#define REXFIX_H

#define FX_NT31  0x01
#define FX_NT35  0x02
#define FX_NT351 0x04
#define FX_NT4   0x08
#define FX_W95   0x10
#define FX_W98   0x20                                    /* 98 and ME */
#define FX_W2K   0x40
#define FX_XP    0x80
#define FX_NT3   (FX_NT31 | FX_NT35 | FX_NT351)
#define FX_OLDNT (FX_NT3 | FX_NT4)
#define FX_9X    (FX_W95 | FX_W98)
#define FX_PRE2K (FX_OLDNT | FX_9X)
#define FX_ALLNT (FX_OLDNT | FX_W2K | FX_XP)

static const struct { const char *fn; unsigned char on; } REX_FIXES[] = {
    /* all of them signalled: the number of the last one instead of 0 (shimapi202.c) */
    { "WaitForMultipleObjects", FX_NT31 }, { "MsgWaitForMultipleObjects", FX_NT31 },
    /* Windows Installer 3.0's; what is there before Windows 2000 (2.0, or RetroExtender's MSI.DLL) has
     * no such function or a name without code (shimapi172.c) */
    { "MsiExtractPatchXMLDataW", FX_PRE2K }, { "MsiExtractPatchXMLDataA", FX_PRE2K },
    { "MsiGetPatchFileListW", FX_PRE2K }, { "MsiGetPatchFileListA", FX_PRE2K },
    /* "\\??\\" names, options of later file systems, pipes without a name (shimapi206.c) */
    { "NtCreateFile", FX_ALLNT }, { "NtOpenFile", FX_ALLNT }, { "NtCreateNamedPipeFile", FX_ALLNT },
    { "NtQueryAttributesFile", FX_NT3 }, { "NtQueryFullAttributesFile", FX_NT3 }, { "NtDeleteFile", FX_NT3 },
    /* the current folder last, when the program asks for it (SetSearchPathMode, shimapi211.c) */
    { "SearchPathW", FX_ALLNT }, { "SearchPathA", FX_ALLNT },
    /* names too long, buffers too small (shimapi212.c) */
    { "AddAtomA", FX_NT31 | FX_NT35 }, { "AddAtomW", FX_NT31 | FX_NT35 }, { "FindAtomA", FX_NT31 | FX_NT35 }, { "FindAtomW", FX_NT31 | FX_NT35 },
    { "GlobalAddAtomA", FX_NT31 | FX_NT35 }, { "GlobalAddAtomW", FX_NT31 | FX_NT35 }, { "GlobalFindAtomA", FX_NT31 | FX_NT35 }, { "GlobalFindAtomW", FX_NT31 | FX_NT35 },
    { "GetAtomNameA", FX_NT31 | FX_NT35 }, { "GetAtomNameW", FX_NT31 | FX_NT35 }, { "GlobalGetAtomNameA", FX_NT31 | FX_NT35 }, { "GlobalGetAtomNameW", FX_NT31 | FX_NT35 },
    /* the names of devices are in "\\??\\", not in "\\DosDevices\\" (shimapi213.c) */
    { "QueryDosDeviceA", FX_NT3 }, { "QueryDosDeviceW", FX_NT3 }, { "DefineDosDeviceA", FX_NT3 }, { "DefineDosDeviceW", FX_NT3 },
    /* no time before 1601 (shimapi214.c) */
    { "FileTimeToSystemTime", FX_OLDNT },
    /* asynchronous procedure calls (shimapi217.c); what is known about the end of a transfer */
    { "SleepEx", FX_NT3 }, { "WaitForSingleObjectEx", FX_NT3 }, { "WaitForMultipleObjectsEx", FX_NT3 }, { "NtDelayExecution", FX_NT3 }, { "NtWaitForSingleObject", FX_NT3 },
    { "NtWaitForMultipleObjects", FX_NT3 }, { "NtTestAlert", FX_NT3 }, { "GetOverlappedResult", FX_NT3 },
    /* buffers of 64 KB and more (shimapi219.c) */
    { "GetCurrentDirectoryA", FX_OLDNT }, { "GetCurrentDirectoryW", FX_OLDNT },
    /* folders and files asked about natively: long names on NT 3.1's FAT, classes of later systems (shimapi220.c) */
    { "NtQueryDirectoryFile", FX_ALLNT }, { "NtQueryInformationFile", FX_ALLNT },
    /* access rights of Windows Vista (shimapi222.c) */
    { "OpenProcess", FX_ALLNT }, { "OpenThread", FX_ALLNT }, { "NtOpenProcess", FX_ALLNT }, { "NtOpenThread", FX_ALLNT }, { "DuplicateHandle", FX_ALLNT }, { "DebugActiveProcess", FX_ALLNT },
    { "NtDuplicateObject", FX_ALLNT },
    /* an access list of a section without a name is not kept to (shimapi96.c) */
    { "CreateFileMappingW", FX_ALLNT }, { "CreateFileMappingA", FX_ALLNT },
    /* a watch on a key that is no thread's (REG_NOTIFY_THREAD_AGNOSTIC, shimapi196.c) */
    { "RegNotifyChangeKeyValue", FX_ALLNT | FX_9X },
    /* a buffer that is too small says so; long names on NT 3.1's FAT (shimapi227.c) */
    { "GetModuleFileNameA", FX_ALLNT | FX_9X }, { "GetModuleFileNameW", FX_ALLNT },
    /* index 0 is a system DLL's, and programs write to it by mistake (shimapi300.c) */
    { "TlsAlloc", FX_NT35 | FX_NT351 | FX_NT4 | FX_W2K | FX_XP }, { "TlsSetValue", FX_NT35 | FX_NT351 | FX_NT4 | FX_W2K | FX_XP },
    /* answers a program does not want (NULL) are written all the same (shimapi26.c; NT 3.x: rexh_devpath) */
    { "GetDiskFreeSpaceA", FX_NT4 }, { "GetDiskFreeSpaceW", FX_NT4 },
    /* a missing variable is no error, an empty value removes the variable (shimapi221.c) */
    { "GetEnvironmentVariableA", FX_NT3 }, { "GetEnvironmentVariableW", FX_NT3 }, { "SetEnvironmentVariableA", FX_NT3 }, { "SetEnvironmentVariableW", FX_NT3 },
    /* a failure leaves garbage in "how much is needed" (shimapi174.c) */
    { "EnumPrinterDriversW", FX_NT3 }, { "EnumPrinterDriversA", FX_NT3 }, { "EnumPrintersW", FX_NT3 }, { "EnumPrintersA", FX_NT3 },
    { "EnumPortsW", FX_NT3 }, { "EnumPortsA", FX_NT3 }, { "EnumMonitorsW", FX_NT3 }, { "EnumMonitorsA", FX_NT3 },
    { "EnumPrintProcessorsW", FX_NT3 }, { "EnumPrintProcessorsA", FX_NT3 }, { "EnumFormsW", FX_NT3 }, { "EnumFormsA", FX_NT3 },
    { "GetPrinterW", FX_NT3 }, { "GetPrinterA", FX_NT3 }, { "GetPrinterDriverW", FX_NT3 }, { "GetPrinterDriverA", FX_NT3 },
    { "GetPrinterDriverDirectoryW", FX_NT3 }, { "GetPrinterDriverDirectoryA", FX_NT3 }, { "GetPrintProcessorDirectoryW", FX_NT3 }, { "GetPrintProcessorDirectoryA", FX_NT3 },
    { 0, 0 }
};
static int rexfix_system(void)
{
    static int me = 0; DWORD v; int a, b;
    if (me) return me;
    v = GetVersion(); a = LOBYTE(LOWORD(v)); b = HIBYTE(LOWORD(v));
    if (v & 0x80000000UL) me = a == 4 && b < 10 ? FX_W95 : FX_W98;
    else if (a == 3) me = b < 50 ? FX_NT31 : b < 51 ? FX_NT35 : FX_NT351;
    else if (a == 4) me = FX_NT4;
    else if (a == 5 && b == 0) me = FX_W2K;
    else me = FX_XP;
    return me;
}
static int rexfix(const char *fn)
{
    int i, me = rexfix_system();
    for (i = 0; REX_FIXES[i].fn; i++) if ((REX_FIXES[i].on & me) && !rexl_ncmp(fn, REX_FIXES[i].fn)) return 1;
    return 0;
}
#endif
