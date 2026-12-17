/*
 * rexordmap.h - functions programs import by ordinal: the name REXSHIM
 * exports each under.  Used by rexpe (install-time binding; the host check
 * is asked with "#<ordinal>") and by REXCORE's GetProcAddress (a program
 * asking a DLL for an ordinal the system's copy does not have).
 * by ages2001
 */
#ifndef REXORDMAP_H
#define REXORDMAP_H
static const struct { const char *dll; unsigned long ord; const char *name; } g_ordmap[] = {
    { "comctl32.dll", 344, "TaskDialog" },
    { "comctl32.dll", 345, "TaskDialogIndirect" },
    { "comctl32.dll", 380, "LoadIconMetric" },
    { "comctl32.dll", 410, "SetWindowSubclass" },
    { "comctl32.dll", 411, "GetWindowSubclass" },
    { "comctl32.dll", 412, "RemoveWindowSubclass" },
    { "comctl32.dll", 413, "DefSubclassProc" },
    { "shell32.dll", 165, "SHCreateDirectory" },
    { "shlwapi.dll",  12, "SHCreateMemStream" },     /* documented as exported by ordinal 12 */
    { "shlwapi.dll", 219, "QISearch" },
    { "mmdevapi.dll", 17, "ActivateAudioInterfaceAsync" },   /* ordinal as in Wine's mmdevapi */              /* documented as exported by ordinal 219 */
    { "dsound.dll", 1, "DirectSoundCreate" },
    { "dsound.dll", 2, "DirectSoundEnumerateA" },
    { "dsound.dll", 3, "DirectSoundEnumerateW" },
    { "dsound.dll", 6, "DirectSoundCaptureCreate" },
    { "dsound.dll", 7, "DirectSoundCaptureEnumerateA" },
    { "dsound.dll", 8, "DirectSoundCaptureEnumerateW" },
    { "dsound.dll", 11, "DirectSoundCreate8" },
    { "dsound.dll", 12, "DirectSoundCaptureCreate8" },
    { "comctl32.dll", 381, "LoadIconWithScaleDown" },
    { "shell32.dll",  100, "SHRestricted" },
    { "shell32.dll",  155, "ILFree" },
    { "shell32.dll",  190, "ILCreateFromPathW" },
    { "shlwapi.dll",  437, "IsOS" },
    { "winspool.drv", 203, "GetDefaultPrinterW" },
    { "msi.dll",        8, "MsiCloseHandle" },
    { "msi.dll",       32, "MsiDatabaseOpenViewW" },
    { "msi.dll",       70, "MsiGetProductInfoW" },
    { "msi.dll",       92, "MsiOpenDatabaseW" },
    { "msi.dll",      118, "MsiRecordGetStringW" },
    { "msi.dll",      159, "MsiViewExecute" },
    { "msi.dll",      160, "MsiViewFetch" },
#include "rexords.h"       /* oleaut32, oledlg, shlwapi, olepro32: from real export tables (tools/mkords.py) */
};

#define REX_ORDMAP_COUNT (int)(sizeof g_ordmap / sizeof g_ordmap[0])
#endif /* REXORDMAP_H */
