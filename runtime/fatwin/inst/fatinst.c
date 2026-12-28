/*
 * FATWIN - fatinst: install or remove the FATWIN file system driver.
 *
 * FATWIN runs on Windows NT 3.1, 3.5, 3.51, 4.0, 2000 and XP (x86), and on
 * XP x64 / Server 2003 x64 (the amd64 build of fatwin.sys and of this program).
 *
 *   Windows 2000 and later: the default install copies fatwin.sys to
 *                      System32\drivers and points the Fastfat service's
 *                      ImagePath at it. No system file is overwritten, so
 *                      Windows File Protection has nothing to restore; the OS
 *                      loader (which loads the boot file system by the service
 *                      name Fastfat) and the file system recognizer (which
 *                      loads Fastfat on demand) both get FATWIN. /U puts the
 *                      original ImagePath back. /DISABLE means the same there;
 *                      /SYSTEM or /KEEPFAT install FATWIN as a separate
 *                      system-start service for data volumes beside Fastfat.
 *
 *   NT 3.1 - 4.0:
 *   fatinst            Install (default): back up the system Fastfat.sys to
 *                      Fastfat.sav and put FATWIN in its place, so FATWIN becomes
 *                      the FAT file system for every FAT volume, the boot volume
 *                      included. This "replace" method is uniform across NT 3.1
 *                      - 4.0: the NT 3.1 OS loader loads the boot file system by
 *                      the fixed name Fastfat.sys, and on NT 3.5+ the Fastfat
 *                      service loads that same file, so standing in for it is
 *                      what hands the boot volume to FATWIN everywhere.
 *   fatinst /DISABLE   NT 3.5+ alternative that overwrites no file: install
 *                      FATWIN as a separate boot-start "fatwin" service and set
 *                      the Fastfat service to disabled. (Not effective for the
 *                      NT 3.1 boot volume - see the README.)
 *   fatinst /SYSTEM    With /DISABLE: system-start instead of boot-start, so it
 *                      does not touch the boot volume (data volumes only).
 *   fatinst /KEEPFAT   With /DISABLE: leave the Fastfat service enabled too.
 *   fatinst /U         Uninstall: restore Fastfat.sav, and undo a /DISABLE
 *                      install (disable fatwin, re-enable Fastfat).
 *
 * Everything is done with a file copy and the registry; the original Fastfat.sys
 * is preserved as Fastfat.sav and restored by /U. fatinst links against no C
 * runtime, so it needs no msvcrt/crtdll on NT 3.1. A restart applies it.
 */

#include <windows.h>
#include <stdio.h>
#include <string.h>

/*
 * CopyFileA, then the copy is written to the disk before anything points at
 * it: the registry change that follows a driver copy is flushed at once
 * (RegFlushKey), while the copied file could still sit in the cache. A power
 * loss or reset in between left a service whose driver file was not (all)
 * on the disk, and the next start crashed loading it.
 */
static BOOL CopyAndFlush(LPCSTR Src, LPCSTR Dst, BOOL FailIfExists)
{
    HANDLE H;

    if (!(CopyFileA)(Src, Dst, FailIfExists)) {
        return FALSE;
    }
    H = CreateFileA(Dst, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (H != INVALID_HANDLE_VALUE) {
        FlushFileBuffers(H);
        CloseHandle(H);
    }
    return TRUE;
}
#define CopyFileA(Src, Dst, Fail) CopyAndFlush((Src), (Dst), (Fail))

#define SVC_FATWIN   "SYSTEM\\CurrentControlSet\\Services\\fatwin"
#define SVC_FATNT    "SYSTEM\\CurrentControlSet\\Services\\fatnt"   /* the earlier name */

/*
 * An install made under the driver's earlier name (FATNT): its settings
 * (drive letters and the like) are copied to the service key of the new name
 * when NewKey is given and does not hold them yet, the old service is
 * disabled and the old driver file removed (at the next restart if it is in
 * use). Nothing happens when there is no such install.
 */
static void MigrateOldName(const char *OldKey, const char *NewKey, const char *OldSys)
{
    static const char *Skip[] = { "Type", "Start", "ErrorControl", "Group", "ImagePath", "Tag",
                                  "DependOnGroup", "DependOnService", "DisplayName", "ObjectName", NULL };
    HKEY Old, New;
    DWORD I, J, NameLen, DataLen, Type, Disabled = 4;
    char Name[256], Path[MAX_PATH];
    static BYTE Data[4096];       /* static: these tools have no stack probe */

    if (OldKey != NULL && RegOpenKeyExA(HKEY_LOCAL_MACHINE, OldKey, 0, KEY_ALL_ACCESS, &Old) == ERROR_SUCCESS) {
        if (NewKey != NULL && RegCreateKeyExA(HKEY_LOCAL_MACHINE, NewKey, 0, NULL, REG_OPTION_NON_VOLATILE,
                                              KEY_ALL_ACCESS, NULL, &New, NULL) == ERROR_SUCCESS) {
            for (I = 0; ; I++) {
                NameLen = sizeof(Name);
                DataLen = sizeof(Data);
                if (RegEnumValueA(Old, I, Name, &NameLen, NULL, &Type, Data, &DataLen) != ERROR_SUCCESS) break;
                for (J = 0; Skip[J] != NULL && lstrcmpiA(Skip[J], Name) != 0; J++) ;
                if (Skip[J] != NULL) continue;
                if (RegQueryValueExA(New, Name, NULL, NULL, NULL, NULL) == ERROR_SUCCESS) continue;
                RegSetValueExA(New, Name, 0, Type, Data, DataLen);
            }
            RegFlushKey(New);
            RegCloseKey(New);
        }
        RegSetValueExA(Old, "Start", 0, REG_DWORD, (const BYTE *)&Disabled, sizeof(Disabled));
        RegFlushKey(Old);
        RegCloseKey(Old);
        printf("  the FATNT install (the earlier name) was disabled%s.\n",
               NewKey != NULL ? "; its settings were kept" : "");
    }
    if (OldSys != NULL && GetSystemDirectoryA(Path, MAX_PATH - 32) != 0) {
        lstrcatA(Path, "\\drivers\\");
        lstrcatA(Path, OldSys);
        if (GetFileAttributesA(Path) != 0xFFFFFFFF) {
            if (DeleteFileA(Path)) {
                printf("  removed %s\n", Path);
            } else if (MoveFileExA(Path, NULL, MOVEFILE_DELAY_UNTIL_REBOOT)) {
                printf("  %s goes at the next restart.\n", Path);
            }
        }
    }
}
#define SVC_FASTFAT "SYSTEM\\CurrentControlSet\\Services\\Fastfat"

#ifdef FATINST_LOG
static void LOGs(const char *s)
{
    HANDLE h = CreateFileA("C:\\FATINST.LOG", GENERIC_WRITE, 0, 0, OPEN_ALWAYS, 0, 0);
    if (h != INVALID_HANDLE_VALUE) {
        DWORD w; SetFilePointer(h, 0, 0, FILE_END);
        WriteFile(h, s, lstrlenA(s), &w, 0);
        CloseHandle(h);
    }
}
#define LOG(s) LOGs(s)
#else
#define LOG(s) ((void)0)
#endif

#define SAVED_IMAGEPATH "FatwinSavedImagePath"
#define SAVED_IMAGEPATH_OLD "FatntSavedImagePath"   /* FATNT, the earlier name */
#define SAVED_NONE      "-"

#define SERVICE_BOOT_START      0
#define SERVICE_SYSTEM_START    1
#define SERVICE_DISABLED        4
#define SERVICE_FILE_SYSTEM     2

static LONG SetDword(HKEY key, const char *name, DWORD val)
{
    return RegSetValueExA(key, name, 0, REG_DWORD, (const BYTE *)&val, sizeof(val));
}

static LONG SetSz(HKEY key, const char *name, const char *val)
{
    return RegSetValueExA(key, name, 0, REG_SZ, (const BYTE *)val, (DWORD)(strlen(val) + 1));
}

static int SetServiceStart(const char *path, DWORD start)
{
    HKEY key;
    LONG r = RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_SET_VALUE, &key);
    if (r != ERROR_SUCCESS) {
        return 0;       /* not present */
    }
    r = SetDword(key, "Start", start);
    RegFlushKey(key);
    RegCloseKey(key);
    return r == ERROR_SUCCESS;
}

/* Set EnableWriteSupport=1 on an existing service key (ignored if absent). */
static void SetEnableWrite(const char *path)
{
    HKEY key;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_SET_VALUE, &key) == ERROR_SUCCESS) {
        SetDword(key, "EnableWriteSupport", 1);
        RegFlushKey(key);
        RegCloseKey(key);
    }
}

static void DriversPath(const char *leaf, char *out, DWORD cb)
{
    char sysdir[MAX_PATH];
    UINT n = GetWindowsDirectoryA(sysdir, sizeof(sysdir));
    if (n == 0 || n >= sizeof(sysdir)) {
        out[0] = 0;
        return;
    }
    sprintf(out, "%s\\System32\\drivers\\%s", sysdir, leaf);
    (void)cb;
}

/* ------------------------------------------------------------------ */
/* Default install: FATWIN replaces Fastfat.sys (original kept as .sav) */
/* ------------------------------------------------------------------ */

/* fatwin.sys next to this program, else in the current folder (the
   installer is often run from another folder, a floppy or a CD) */
static void SourcePath(char *Out)
{
    char *Slash = NULL, *P;
    DWORD N = GetModuleFileNameA(NULL, Out, MAX_PATH);
    if (N != 0 && N < MAX_PATH) {
        for (P = Out; *P; P++) if (*P == '\\') Slash = P;
    }
    if (N == 0 || N >= MAX_PATH || Slash == NULL) {
        lstrcpyA(Out, "fatwin.sys");
        return;
    }
    lstrcpyA(Slash + 1, "fatwin.sys");
    if (GetFileAttributesA(Out) == 0xFFFFFFFF) lstrcpyA(Out, "fatwin.sys");
}

static int ReplaceInstall(void)
{
    char ff[MAX_PATH], sav[MAX_PATH], src[MAX_PATH];

    LOG("replace install\r\n");
    SourcePath(src);

    DriversPath("fastfat.sys", ff, sizeof(ff));
    DriversPath("fastfat.sav", sav, sizeof(sav));
    if (ff[0] == 0) {
        printf("  cannot find the system directory.\n");
        return 1;
    }

    /* Keep the original Fastfat.sys once, as Fastfat.sav */
    if (GetFileAttributesA(sav) == 0xFFFFFFFF && GetFileAttributesA(ff) != 0xFFFFFFFF) {
        if (CopyFileA(ff, sav, TRUE)) {
            printf("  backed up Fastfat.sys to Fastfat.sav\n");
        } else {
            printf("  warning: could not back up Fastfat.sys (error %lu).\n", GetLastError());
        }
    }
    LOG("backed up\r\n");

    if (!CopyFileA(src, ff, FALSE)) {
        printf("  error: could not install FATWIN as %s (error %lu).\n", ff, GetLastError());
        printf("  put fatwin.sys next to fatinst.exe and run it again.\n");
        return 1;
    }
    LOG("copied fatwin over fastfat\r\n");
    MigrateOldName(SVC_FATNT, NULL, "fatnt.sys");

    /* FATWIN loads under the Fastfat service name, so its settings live there */
    SetEnableWrite(SVC_FASTFAT);
    LOG("enablewrite set\r\n");

    printf("  installed FATWIN as the FAT file system (Fastfat.sys; original saved as Fastfat.sav).\n");
    printf("Done. Restart to load FATWIN.\n");
    LOG("done\r\n");
    return 0;
}

/* ------------------------------------------------------------------ */
/* /DISABLE: FATWIN as its own service, Fastfat service disabled        */
/* (NT 3.5+; overwrites no file)                                       */
/* ------------------------------------------------------------------ */

static int DisableInstall(DWORD start, int disableFastfat)
{
    HKEY key;
    DWORD disp;
    char dst[MAX_PATH], src[MAX_PATH];
    LONG r;
    int fastfatDone = 0;

    LOG("disable install\r\n");

    r = RegCreateKeyExA(HKEY_LOCAL_MACHINE, SVC_FATWIN, 0, NULL, REG_OPTION_NON_VOLATILE,
                        KEY_ALL_ACCESS, NULL, &key, &disp);
    if (r != ERROR_SUCCESS) {
        printf("  cannot create the fatwin service key (error %ld).\n", r);
        return 1;
    }
    SetDword(key, "Type", SERVICE_FILE_SYSTEM);
    SetDword(key, "Start", start);
    SetDword(key, "ErrorControl", 1);
    SetSz(key, "Group", "Boot file system");
    SetSz(key, "ImagePath", "System32\\DRIVERS\\fatwin.sys");
    SetDword(key, "EnableWriteSupport", 1);
    RegFlushKey(key);
    RegCloseKey(key);

    if (disableFastfat) {
        fastfatDone = SetServiceStart(SVC_FASTFAT, SERVICE_DISABLED);
    }

    DriversPath("fatwin.sys", dst, sizeof(dst));
    SourcePath(src);
    if (dst[0] && !CopyFileA(src, dst, FALSE)) {
        printf("  warning: could not copy fatwin.sys to %s (error %lu).\n", dst, GetLastError());
        printf("  copy it there yourself, then restart.\n");
    } else if (dst[0]) {
        printf("  fatwin.sys copied to System32\\drivers.\n");
    }

    MigrateOldName(SVC_FATNT, SVC_FATWIN, "fatnt.sys");
    printf("  fatwin service created (%s start).\n",
           start == SERVICE_BOOT_START ? "boot" : "system");
    if (!disableFastfat) {
        printf("  Fastfat left enabled.\n");
    } else if (fastfatDone) {
        printf("  Fastfat service disabled.\n");
    } else {
        printf("  note: Fastfat service not found (nothing to disable).\n");
    }
    printf("Done. Restart to load FATWIN.\n");
    LOG("done\r\n");
    return 0;
}

/* ------------------------------------------------------------------ */
/* Windows 2000+: Fastfat's ImagePath pointed at fatwin.sys              */
/* ------------------------------------------------------------------ */

static int IsWin2kPlus(void)
{
    return (GetVersion() & 0xFF) >= 5;
}

/*
 * Windows Vista and later (NT 6): 64-bit versions load signed drivers only. The amd64
 * driver of this package carries a test signature, which Windows takes in test mode.
 */
static int IsNt6(void)
{
    DWORD V = GetVersion();
    return !(V & 0x80000000UL) && (V & 0xFF) >= 6;
}

static void SigningNote(void)
{
#ifdef _WIN64
    if (IsNt6()) {
        printf("  This 64-bit Windows loads the driver in test mode only (Secure Boot off):\n"
               "      bcdedit /set testsigning on\n");
    }
#endif
}

static int RedirectInstall(void)
{
    HKEY key;
    char dst[MAX_PATH], src[MAX_PATH];
    char old[MAX_PATH];
    DWORD type, cb;
    LONG r;
    static const char path[] = "System32\\DRIVERS\\fatwin.sys";

    DriversPath("fatwin.sys", dst, sizeof(dst));
    SourcePath(src);
    if (dst[0] == 0 || !CopyFileA(src, dst, FALSE)) {
        printf("  error: could not copy fatwin.sys to System32\\drivers (error %lu).\n", GetLastError());
        printf("  put fatwin.sys next to fatinst.exe and run it again.\n");
        return 1;
    }
    printf("  fatwin.sys copied to System32\\drivers.\n");

    r = RegOpenKeyExA(HKEY_LOCAL_MACHINE, SVC_FASTFAT, 0, KEY_QUERY_VALUE | KEY_SET_VALUE, &key);
    if (r != ERROR_SUCCESS) {
        printf("  error: the Fastfat service key is missing (error %ld).\n", r);
        return 1;
    }

    /* Keep the original ImagePath once (most systems have none: "-") */
    cb = sizeof(old);
    if (RegQueryValueExA(key, SAVED_IMAGEPATH, NULL, &type, (BYTE *)old, &cb) != ERROR_SUCCESS) {
        /* saved by FATNT (the earlier name): keep that one */
        cb = sizeof(old);
        if (RegQueryValueExA(key, SAVED_IMAGEPATH_OLD, NULL, &type, (BYTE *)old, &cb) == ERROR_SUCCESS) {
            SetSz(key, SAVED_IMAGEPATH, old);
            RegDeleteValueA(key, SAVED_IMAGEPATH_OLD);
        } else {
        cb = sizeof(old);
        if (RegQueryValueExA(key, "ImagePath", NULL, &type, (BYTE *)old, &cb) != ERROR_SUCCESS ||
            (type != REG_SZ && type != REG_EXPAND_SZ) || cb <= 1) {
            lstrcpyA(old, SAVED_NONE);
        }
        SetSz(key, SAVED_IMAGEPATH, old);
        }
    }

    r = RegSetValueExA(key, "ImagePath", 0, REG_EXPAND_SZ, (const BYTE *)path, sizeof(path));
    SetDword(key, "EnableWriteSupport", 1);
    RegFlushKey(key);
    RegCloseKey(key);
    if (r != ERROR_SUCCESS) {
        printf("  error: could not set the Fastfat ImagePath (error %ld).\n", r);
        return 1;
    }

    MigrateOldName(SVC_FATNT, NULL, "fatnt.sys");
    printf("  Fastfat service now loads FATWIN (System32\\DRIVERS\\fatwin.sys);\n");
    printf("  the original fastfat.sys is left in place.\n");
    printf("Done. Restart to load FATWIN.\n");
    return 0;
}

static void RedirectUninstall(void)
{
    HKEY key;
    char old[MAX_PATH];
    DWORD type, cb = sizeof(old);

    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, SVC_FASTFAT, 0, KEY_QUERY_VALUE | KEY_SET_VALUE, &key) != ERROR_SUCCESS) {
        return;
    }
    if (RegQueryValueExA(key, SAVED_IMAGEPATH, NULL, &type, (BYTE *)old, &cb) != ERROR_SUCCESS) {
        cb = sizeof(old);   /* an install made by FATNT (the earlier name) */
        if (RegQueryValueExA(key, SAVED_IMAGEPATH_OLD, NULL, &type, (BYTE *)old, &cb) == ERROR_SUCCESS) {
            SetSz(key, SAVED_IMAGEPATH, old);
            RegDeleteValueA(key, SAVED_IMAGEPATH_OLD);
        }
        cb = sizeof(old);
    }
    if (RegQueryValueExA(key, SAVED_IMAGEPATH, NULL, &type, (BYTE *)old, &cb) == ERROR_SUCCESS) {
        if (lstrcmpA(old, SAVED_NONE) == 0) {
            RegDeleteValueA(key, "ImagePath");
        } else {
            RegSetValueExA(key, "ImagePath", 0, REG_EXPAND_SZ, (const BYTE *)old, (DWORD)(strlen(old) + 1));
        }
        RegDeleteValueA(key, SAVED_IMAGEPATH);
        printf("  Fastfat service loads fastfat.sys again.\n");
    }
    RegFlushKey(key);
    RegCloseKey(key);
}

/* ------------------------------------------------------------------ */

static int Uninstall(void)
{
    char ff[MAX_PATH], sav[MAX_PATH];

    MigrateOldName(SVC_FATNT, NULL, "fatnt.sys");

    /* Undo a Windows 2000+ install */
    if (IsWin2kPlus()) {
        RedirectUninstall();
        if (SetServiceStart(SVC_FATWIN, SERVICE_DISABLED)) {
            printf("  fatwin service disabled.\n");
        }
        printf("Done. Restart to apply.\n");
        return 0;
    }

    /* Undo a /DISABLE install */
    if (SetServiceStart(SVC_FATWIN, SERVICE_DISABLED)) {
        printf("  fatwin service disabled.\n");
    }
    SetServiceStart(SVC_FASTFAT, SERVICE_SYSTEM_START);

    /* Undo a replace install: restore the original Fastfat.sys */
    DriversPath("fastfat.sys", ff, sizeof(ff));
    DriversPath("fastfat.sav", sav, sizeof(sav));
    if (ff[0] && GetFileAttributesA(sav) != 0xFFFFFFFF) {
        if (CopyFileA(sav, ff, FALSE)) {
            printf("  restored the original Fastfat.sys from Fastfat.sav.\n");
        } else {
            printf("  warning: could not restore Fastfat.sys (error %lu).\n", GetLastError());
        }
    }
    printf("Done. Restart to apply.\n");
    return 0;
}

int main(int argc, char **argv)
{
    DWORD start = SERVICE_BOOT_START;
    int disableMode = 0;
    int disableFastfat = 1;
    int i;

    for (i = 1; i < argc; i++) {
        if (!_stricmp(argv[i], "/U") || !_stricmp(argv[i], "-U")) {
            return Uninstall();
        } else if (!_stricmp(argv[i], "/DISABLE")) {
            disableMode = 1;
        } else if (!_stricmp(argv[i], "/KEEPFAT")) {
            disableMode = 1;
            disableFastfat = 0;
        } else if (!_stricmp(argv[i], "/SYSTEM")) {
            disableMode = 1;
            start = SERVICE_SYSTEM_START;
            disableFastfat = 0;     /* a system-start driver never owns the boot volume */
        } else {
            printf("usage: fatinst [/DISABLE [/SYSTEM] [/KEEPFAT]] [/U]\n");
            return 2;
        }
    }

    printf("FATWIN installer\n");

#ifndef _WIN64
    {
        /* The x86 installer under WOW64 would be redirected to SysWOW64 */
        typedef BOOL (WINAPI *PISWOW64)(HANDLE, PBOOL);
        PISWOW64 IsWow64 = (PISWOW64)GetProcAddress(GetModuleHandleA("kernel32.dll"), "IsWow64Process");
        BOOL Wow = FALSE;
        if (IsWow64 != NULL && IsWow64(GetCurrentProcess(), &Wow) && Wow) {
            printf("  this is 64-bit Windows: run the amd64 fatinst.exe (with the amd64 fatwin.sys).\n");
            return 1;
        }
    }
#endif

    if (IsNt6()) {
        /* Vista and later: beside fastfat.sys, which keeps the EFI system partition
           and what else the start of Windows needs */
        SigningNote();
        return DisableInstall(SERVICE_SYSTEM_START, 0);
    }
    if (IsWin2kPlus()) {
        /* Fastfat is already Start=4 there (loaded as the boot file system by
           name, and on demand by the recognizer), so disabling it would not
           keep it off the boot volume: redirect the service instead */
        if (disableMode && start == SERVICE_SYSTEM_START) {
            return DisableInstall(start, 0);
        }
        if (disableMode && !disableFastfat) {
            return DisableInstall(SERVICE_SYSTEM_START, 0);
        }
        return RedirectInstall();
    }

    if (disableMode) {
        return DisableInstall(start, disableFastfat);
    }
    return ReplaceInstall();
}
