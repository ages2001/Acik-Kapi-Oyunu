/*
 * msi_space.c - is there room on the disks for what a package installs? (additions to Wine's msi)
 * by ages2001
 *
 * Wine's Windows Installer sets OutOfDiskSpace to 0 whatever the disk has left,
 * so a set-up went on and ended in the middle with a code nobody could read
 * (Java 1.4.2 on a full drive C:, "not enough memory").  Windows Installer
 * counts what each disk needs, sets OutOfDiskSpace and OutOfNoRbDiskSpace -
 * the pages of a package ask for them and show the one about the disk - and
 * says error 1601 with the disk's name when the installation itself begins.
 *
 * LGPL 2.1 or later (part of a build of Wine's dlls/msi).
 */
#include <stdarg.h>
#include "windef.h"
#include "winbase.h"
#include "winreg.h"
#include "winuser.h"
#include "wine/debug.h"
#include "msipriv.h"

WINE_DEFAULT_DEBUG_CHANNEL(msi);

/* what each disk needs, in KB (letters A to Z) */
static void needed( MSIPACKAGE *package, ULONGLONG *need )
{
    MSICOMPONENT *comp;
    MSIFOLDER *folder;
    WCHAR c, win[MAX_PATH];
    WIN32_FILE_ATTRIBUTE_DATA a;

    memset( need, 0, 26 * sizeof(*need) );
    LIST_FOR_EACH_ENTRY( comp, &package->components, MSICOMPONENT, entry )
    {
        if (!comp->Enabled || comp->Action != INSTALLSTATE_LOCAL || comp->Installed == INSTALLSTATE_LOCAL) continue;
        if (!comp->Directory || !(folder = msi_get_loaded_folder( package, comp->Directory )) || !folder->ResolvedTarget) continue;
        c = folder->ResolvedTarget[0] & ~0x20;
        if (c >= 'A' && c <= 'Z' && folder->ResolvedTarget[1] == ':') need[c - 'A'] += (comp->cost + 1) / 2;      /* (512 bytes each) */
    }
    /* the copy of the package Windows keeps */
    if (GetWindowsDirectoryW( win, MAX_PATH ) && package->PackagePath && GetFileAttributesExW( package->PackagePath, GetFileExInfoStandard, &a ))
    {
        c = win[0] & ~0x20;
        if (c >= 'A' && c <= 'Z') need[c - 'A'] += (a.nFileSizeLow + 1023) / 1024;
    }
}

/* sets the two properties; FALSE: a disk has too little room (and which, in KB) */
BOOL msi_space_check( MSIPACKAGE *package, WCHAR *disk, ULONGLONG *want, ULONGLONG *have )
{
    ULONGLONG need[26];
    ULARGE_INTEGER left;
    WCHAR root[4] = L"A:\\";
    BOOL ok = TRUE;
    int i;

    needed( package, need );
    for (i = 0; i < 26 && ok; i++)
    {
        root[0] = 'A' + i;
        if (!need[i] || !GetDiskFreeSpaceExW( root, &left, NULL, NULL )) continue;
        if (left.QuadPart / 1024 >= need[i]) continue;
        ok = FALSE;
        if (disk) *disk = root[0];
        if (want) *want = need[i];
        if (have) *have = left.QuadPart / 1024;
    }
    msi_set_property( package->db, L"OutOfDiskSpace", ok ? L"0" : L"1", -1 );
    msi_set_property( package->db, L"OutOfNoRbDiskSpace", ok ? L"0" : L"1", -1 );
    return ok;
}

/* at the beginning of the installation: error 1601 until there is room or the user gives up */
UINT msi_space_validate( MSIPACKAGE *package )
{
    ULONGLONG want, have;
    MSIRECORD *record;
    WCHAR disk[3] = L"?:", *text;
    INT r;

    while (!msi_space_check( package, disk, &want, &have ))
    {
        if (!(record = MSI_CreateRecord( 4 ))) return ERROR_OUTOFMEMORY;
        text = msi_get_error_message( package->db, 1601 );
        MSI_RecordSetStringW( record, 0, text ? text :
            L"Out of disk space -- Volume: '[2]'; required space: [3] KB; available space: [4] KB.  Free some disk space and retry." );
        MSI_RecordSetInteger( record, 1, 1601 );
        MSI_RecordSetStringW( record, 2, disk );
        MSI_RecordSetInteger( record, 3, (int)want );
        MSI_RecordSetInteger( record, 4, (int)have );
        r = MSI_ProcessMessage( package, INSTALLMESSAGE_ERROR | MB_RETRYCANCEL, record );
        msiobj_release( &record->hdr );
        free( text );
        if (r != IDRETRY) return ERROR_INSTALL_FAILURE;
    }
    return ERROR_SUCCESS;
}
