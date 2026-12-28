/*
 * FATWIN - drive letters for FAT32 partitions on Windows NT 3.1 - 4.0
 *
 * NT 3.1 - 4.0 give drive letters only to the partition types they know:
 * FAT12/16 (01h, 04h, 06h) and IFS (07h). A FAT32 partition made by another
 * system (0Bh, 0Ch) or an LBA FAT16 one (0Eh) gets none, so nothing would
 * ever open it and offer it to FATWIN - and Disk Administrator shows it as
 * "Unknown". A system thread looks at every disk a few times after start,
 * reads each such partition's boot sector through the whole-disk device (so
 * nothing gets mounted on the way) and links a free letter to every FAT
 * partition that has none: \DosDevices\X: -> \Device\HarddiskN\PartitionM.
 * The letter is kept in the service key twice: by the volume's serial number
 * ("Letter.Serial.XXXX-XXXX" = "X", the number VOL shows) and by its place
 * ("Letter.HarddiskN.PartitionM" = "X"). Next time the volume takes the
 * letter of its serial number when free - so it keeps its letter when its
 * disk moves to another port or its partition to another slot - else the
 * letter of its place, else the first free one. Either can be set there by
 * hand too: the one changed by hand since the volume was last lettered wins
 * (see FatWantedLetter), and a letter asked for that is taken by something
 * else stays asked for. Windows 2000 and later letter these types themselves.
 *
 *   AssignDriveLetters (REG_DWORD)  1 or missing: on, 0: off
 */

#include "fat.h"

#define FAT_MAX_DISKS           32
#define FAT_LAYOUT_ENTRIES      128

/* Set by the I/O system on the partition device the machine booted from.
   Not in the NT 3.1 headers; the value is stable across every NT release. */
#ifndef DO_SYSTEM_BOOT_PARTITION
#define DO_SYSTEM_BOOT_PARTITION 0x00000100
#endif

static const char FatHex[] = "0123456789";

/* The partition types NT 3.1 - 4.0 give a drive letter to themselves (their
   IsRecognizedPartition): FAT12/16 (01h, 04h, 06h) and IFS (07h), also as a
   fault-tolerant set member (80h/C0h set). The system letters a boot volume
   of such a type itself; FATWIN must not take its letter first. */
static BOOLEAN
FatNtLettersType (
    UCHAR Type
    )
{
    Type &= (UCHAR)~0xC0;
    return (BOOLEAN)(Type == 0x01 || Type == 0x04 || Type == 0x06 || Type == 0x07);
}

/* The partition type of a partition device, 0 when it cannot be read */
static UCHAR
FatDevicePartitionType (
    PCWSTR PartitionName
    )
{
    UNICODE_STRING Name;
    PFILE_OBJECT FileObject;
    PDEVICE_OBJECT Device;
    PARTITION_INFORMATION Info;
    UCHAR Type = 0;

    RtlInitUnicodeString(&Name, PartitionName);
    if (NT_SUCCESS(IoGetDeviceObjectPointer(&Name, FILE_READ_ATTRIBUTES, &FileObject, &Device))) {
        /* ask the disk driver itself, not a file system mounted on it */
        if (FileObject->DeviceObject != NULL) {
            Device = FileObject->DeviceObject;
        }
        RtlZeroMemory(&Info, sizeof(Info));
        if (NT_SUCCESS(FatDeviceIoctl(Device, IOCTL_DISK_GET_PARTITION_INFO, NULL, 0,
                                      &Info, sizeof(Info), TRUE, NULL))) {
            Type = Info.PartitionType;
        }
        ObDereferenceObject(FileObject);
    }
    return Type;
}

/* "\Device\HarddiskN\PartitionM" */
static VOID
FatPartitionName (
    ULONG Disk,
    ULONG Partition,
    PWCHAR Out
    )
{
    static const WCHAR Head[] = L"\\Device\\Harddisk";
    static const WCHAR Mid[] = L"\\Partition";
    ULONG n = 0, i;
    WCHAR Digits[12];
    ULONG d;

    for (i = 0; Head[i]; i++) Out[n++] = Head[i];
    d = 0;
    do { Digits[d++] = (WCHAR)FatHex[Disk % 10]; Disk /= 10; } while (Disk);
    while (d) Out[n++] = Digits[--d];
    for (i = 0; Mid[i]; i++) Out[n++] = Mid[i];
    d = 0;
    do { Digits[d++] = (WCHAR)FatHex[Partition % 10]; Partition /= 10; } while (Partition);
    while (d) Out[n++] = Digits[--d];
    Out[n] = 0;
}

/* Target of a symbolic link object, or FALSE */
static BOOLEAN
FatLinkTarget (
    PCWSTR Name,
    PWCHAR Target,
    ULONG TargetChars
    )
{
    UNICODE_STRING N, T;
    OBJECT_ATTRIBUTES Oa;
    HANDLE H;
    NTSTATUS Status;

    RtlInitUnicodeString(&N, Name);
    InitializeObjectAttributes(&Oa, &N, OBJ_CASE_INSENSITIVE, NULL, NULL);
    Status = ZwOpenSymbolicLinkObject(&H, GENERIC_READ, &Oa);
    if (!NT_SUCCESS(Status)) {
        return FALSE;
    }
    T.Buffer = Target;
    T.Length = 0;
    T.MaximumLength = (USHORT)((TargetChars - 1) * sizeof(WCHAR));
    Status = ZwQuerySymbolicLinkObject(H, &T, NULL);
    ZwClose(H);
    if (!NT_SUCCESS(Status)) {
        return FALSE;
    }
    Target[T.Length / sizeof(WCHAR)] = 0;
    return TRUE;
}

static BOOLEAN
FatSameName (
    PCWSTR A,
    PCWSTR B
    )
{
    UNICODE_STRING Ua, Ub;
    RtlInitUnicodeString(&Ua, A);
    RtlInitUnicodeString(&Ub, B);
    return RtlEqualUnicodeString(&Ua, &Ub, TRUE);
}

/* Bit n set: letter 'A'+n is taken; Owner gets the letter linked to Name/Alias, or 0 */
static ULONG
FatUsedLetters (
    PCWSTR Name,
    PCWSTR Alias,
    PWCHAR Owner
    )
{
    WCHAR Link[] = L"\\DosDevices\\A:";
    WCHAR Target[260];
    ULONG Used = 0;
    ULONG i;

    *Owner = 0;
    for (i = 0; i < 26; i++) {
        Link[12] = (WCHAR)(L'A' + i);
        if (FatLinkTarget(Link, Target, 260)) {
            Used |= 1UL << i;
            if (FatSameName(Target, Name) || (Alias[0] != 0 && FatSameName(Target, Alias))) {
                *Owner = (WCHAR)(L'A' + i);
            }
        }
    }
    return Used;
}

/* The value name the letter of a partition is kept under */
static VOID
FatLetterValueName (
    ULONG Disk,
    ULONG Partition,
    PWCHAR Out
    )
{
    static const WCHAR A[] = L"Letter.Harddisk";
    static const WCHAR B[] = L".Partition";
    ULONG n = 0, i, d;
    WCHAR Digits[12];

    for (i = 0; A[i]; i++) Out[n++] = A[i];
    d = 0;
    do { Digits[d++] = (WCHAR)FatHex[Disk % 10]; Disk /= 10; } while (Disk);
    while (d) Out[n++] = Digits[--d];
    for (i = 0; B[i]; i++) Out[n++] = B[i];
    d = 0;
    do { Digits[d++] = (WCHAR)FatHex[Partition % 10]; Partition /= 10; } while (Partition);
    while (d) Out[n++] = Digits[--d];
    Out[n] = 0;
}

static WCHAR
FatSavedLetter (
    PCWSTR ValueName
    )
{
    RTL_QUERY_REGISTRY_TABLE Table[2];
    WCHAR Buffer[8];
    UNICODE_STRING Value;

    if (FatData.RegistryPath.Buffer == NULL) {
        return 0;
    }
    Buffer[0] = 0;
    Value.Buffer = Buffer;
    Value.Length = 0;
    Value.MaximumLength = sizeof(Buffer);
    RtlZeroMemory(Table, sizeof(Table));
    Table[0].Flags = RTL_QUERY_REGISTRY_DIRECT;
    Table[0].Name = (PWSTR)ValueName;
    Table[0].EntryContext = &Value;
    if (!NT_SUCCESS(RtlQueryRegistryValues(RTL_REGISTRY_ABSOLUTE, FatData.RegistryPath.Buffer,
                                           Table, NULL, NULL)) || Value.Length == 0) {
        return 0;
    }
    if (Buffer[0] >= L'a' && Buffer[0] <= L'z') {
        return (WCHAR)(Buffer[0] - 32);
    }
    return (Buffer[0] >= L'C' && Buffer[0] <= L'Z') ? Buffer[0] : 0;
}

static BOOLEAN
FatAutoLetters (
    VOID
    )
{
    RTL_QUERY_REGISTRY_TABLE Table[2];
    ULONG Value = 1, Default = 1;

    if (FatData.RegistryPath.Buffer == NULL) {
        return TRUE;
    }
    RtlZeroMemory(Table, sizeof(Table));
    Table[0].Flags = RTL_QUERY_REGISTRY_DIRECT;
    Table[0].Name = L"AssignDriveLetters";
    Table[0].EntryContext = &Value;
    Table[0].DefaultType = REG_DWORD;
    Table[0].DefaultData = &Default;
    Table[0].DefaultLength = sizeof(ULONG);
    (VOID)RtlQueryRegistryValues(RTL_REGISTRY_ABSOLUTE, FatData.RegistryPath.Buffer, Table, NULL, NULL);
    return (BOOLEAN)(Value != 0);
}

/* An object directory (\Windows, \KnownDlls) exists? */
static BOOLEAN
FatObjectDirExists (
    PCWSTR Path
    )
{
    UNICODE_STRING Name;
    OBJECT_ATTRIBUTES Oa;
    HANDLE Handle;

    RtlInitUnicodeString(&Name, Path);
    InitializeObjectAttributes(&Oa, &Name, OBJ_CASE_INSENSITIVE, NULL, NULL);
    if (!NT_SUCCESS(ZwOpenDirectoryObject(&Handle, DIRECTORY_QUERY, &Oa))) {
        return FALSE;
    }
    ZwClose(Handle);
    return TRUE;
}

/*
 * Has the system given out its own drive letters yet? NT 3.1 - 4.0 do it in
 * one step at the end of I/O initialization (IoAssignDriveLetters: floppies,
 * the partitions of the types they know, then CD-ROMs), in which they also
 * point \SystemRoot at the boot partition's device path (up to then an
 * \ArcName path). Session Manager, which creates the \Windows and
 * \KnownDlls directories, starts only after it.
 *
 * Not the appearance of the first drive letter: on a FAT32 boot volume that
 * is FATWIN's own C:, given when the volume is mounted - before the system's
 * step - and a pass started on it ran beside the system's step on another
 * processor (seen on fast multiprocessor machines): the CD-ROM was given D:
 * while FATWIN was lettering, FATWIN's partition missed its letter, and the
 * next pass, seconds later, moved the CD-ROM to make room - after the Win32
 * subsystem had cached D: as a CD-ROM drive, so File Manager showed the FAT
 * partition on D: with a CD-ROM icon.
 */
static BOOLEAN
FatSystemLettersDone (
    VOID
    )
{
    static const WCHAR Device[] = L"\\Device\\";
    WCHAR Target[270];
    ULONG i;

    if (FatLinkTarget(L"\\SystemRoot", Target, 270)) {
        for (i = 0; Device[i] != 0 && Target[i] == Device[i]; i++)
            ;
        if (Device[i] == 0) {
            return TRUE;
        }
    }
    return (BOOLEAN)(FatObjectDirExists(L"\\Windows") || FatObjectDirExists(L"\\KnownDlls"));
}

/*
 * How many CD-ROM devices (\Device\CdRom0, 1, ...) there are. Opened for
 * attributes only, a direct open of the device that mounts nothing; one that
 * exists but cannot be opened (no disc) still counts.
 */
static ULONG
FatCountCdRoms (
    VOID
    )
{
    WCHAR Path[] = L"\\Device\\CdRom0";
    UNICODE_STRING Name;
    OBJECT_ATTRIBUTES Oa;
    IO_STATUS_BLOCK Iosb;
    HANDLE Handle;
    NTSTATUS Status;
    ULONG n;

    for (n = 0; n < 8; n++) {
        Path[13] = (WCHAR)(L'0' + n);
        RtlInitUnicodeString(&Name, Path);
        InitializeObjectAttributes(&Oa, &Name, OBJ_CASE_INSENSITIVE, NULL, NULL);
        Status = ZwOpenFile(&Handle, FILE_READ_ATTRIBUTES | SYNCHRONIZE, &Oa, &Iosb,
                            FILE_SHARE_READ | FILE_SHARE_WRITE, FILE_SYNCHRONOUS_IO_NONALERT);
        if (NT_SUCCESS(Status)) {
            ZwClose(Handle);
        } else if (Status == STATUS_OBJECT_NAME_NOT_FOUND || Status == STATUS_OBJECT_PATH_NOT_FOUND ||
                   Status == STATUS_NO_SUCH_DEVICE) {
            break;
        }
    }
    return n;
}

/* How many drive letters lead to a CD-ROM device */
static ULONG
FatCountCdLetters (
    VOID
    )
{
    static const WCHAR Prefix[] = L"\\Device\\CdRom";
    WCHAR Link[] = L"\\DosDevices\\A:";
    WCHAR Target[64];
    ULONG Count = 0, i, k;

    for (i = 2; i < 26; i++) {
        Link[12] = (WCHAR)(L'A' + i);
        if (!FatLinkTarget(Link, Target, 64)) {
            continue;
        }
        for (k = 0; Prefix[k] != 0 && (Target[k] | 0x20) == (Prefix[k] | 0x20); k++)
            ;
        if (Prefix[k] == 0) {
            Count++;
        }
    }
    return Count;
}

/*
 * The system's step gives out the CD-ROM letters last, after \SystemRoot is
 * set: seen on a fast multiprocessor machine, a first pass started on
 * \SystemRoot alone ran while the CD-ROM was getting D:, found none to set
 * aside, and its own link to D: collided with the CD-ROM's - the partition
 * went to E:, the CD-ROM kept D:. So wait, at most 3 seconds, until every
 * CD-ROM has its letter (or there are no free letters left for it), and
 * then for the letters to stay the same for 100 ms.
 */
static VOID
FatWaitForCdLetters (
    VOID
    )
{
    LARGE_INTEGER Due;
    WCHAR Owner;
    ULONG CdRoms = FatCountCdRoms();
    ULONG Used, Last = 0xFFFFFFFF, Stable = 0, i;

    for (i = 0; i < 150; i++) {
        Used = FatUsedLetters(L"", L"", &Owner);
        if (Used == Last) {
            Stable++;
        } else {
            Stable = 0;
            Last = Used;
        }
        if (Stable >= 5 && (FatCountCdLetters() >= CdRoms || (Used | 3UL) == 0x03FFFFFFUL)) {
            break;
        }
        Due.QuadPart = -200000;
        KeDelayExecutionThread(KernelMode, FALSE, &Due);
    }
    FAT_DBG((FAT_PFX "system letters %08lX, %lu CD-ROM(s), %lu lettered\n", Last, CdRoms, FatCountCdLetters()));
}

/*
 * The Win32 subsystem caches the type of every drive letter: when its base
 * server (basesrv, in csrss) starts it lists \DosDevices and works out each
 * letter's type at once, and NT 3.x's GetDriveType answers from that cache,
 * which a letter moved in kernel mode does not update. So existing letters
 * are moved (the CD-ROMs set aside below) only before basesrv starts - it
 * creates \BaseNamedObjects just before it lists the letters. (Session
 * Manager's \KnownDlls, the mark used before, can come too soon after the
 * system's step on a fast machine: then the CD-ROMs stayed where they were.)
 */
static BOOLEAN
FatMayMoveLetters (
    VOID
    )
{
    return (BOOLEAN)!FatObjectDirExists(L"\\BaseNamedObjects");
}

/* The serial number of a FAT boot sector (0: none); FAT32 keeps it further on */
static ULONG
FatBootSerial (
    PUCHAR Boot
    )
{
    ULONG Off = (Boot[0x16] == 0 && Boot[0x17] == 0) ? 0x42 : 0x26;     /* FATSz16 0: FAT32 */

    if (Boot[Off] != 0x28 && Boot[Off] != 0x29) {
        return 0;
    }
    return (ULONG)Boot[Off + 1] | ((ULONG)Boot[Off + 2] << 8) |
           ((ULONG)Boot[Off + 3] << 16) | ((ULONG)Boot[Off + 4] << 24);
}

/* "Letter.Serial.XXXX-XXXX" (as VOL shows it) */
static VOID
FatSerialValueName (
    ULONG Serial,
    PWCHAR Out
    )
{
    static const WCHAR A[] = L"Letter.Serial.";
    static const char Hex[] = "0123456789ABCDEF";
    ULONG n = 0, i;

    for (i = 0; A[i]; i++) Out[n++] = A[i];
    for (i = 0; i < 8; i++) {
        if (i == 4) Out[n++] = L'-';
        Out[n++] = (WCHAR)Hex[(Serial >> (28 - 4 * i)) & 0xF];
    }
    Out[n] = 0;
}

static VOID
FatSaveLetter (
    PCWSTR ValueName,
    WCHAR Letter
    )
{
    WCHAR Value[2];

    if (FatData.RegistryPath.Buffer == NULL || ValueName[0] == 0) {
        return;
    }
    Value[0] = Letter;
    Value[1] = 0;
    (VOID)RtlWriteRegistryValue(RTL_REGISTRY_ABSOLUTE, FatData.RegistryPath.Buffer,
                                (PWSTR)ValueName, REG_SZ, Value, sizeof(Value));
}

/* A REG_SZ value of the service key into Out (Count characters); "" if none */
static VOID
FatReadString (
    PCWSTR ValueName,
    PWCHAR Out,
    USHORT Count
    )
{
    RTL_QUERY_REGISTRY_TABLE Table[2];
    UNICODE_STRING Value;

    Out[0] = 0;
    if (FatData.RegistryPath.Buffer == NULL) {
        return;
    }
    Value.Buffer = Out;
    Value.Length = 0;
    Value.MaximumLength = (USHORT)(Count * sizeof(WCHAR));
    RtlZeroMemory(Table, sizeof(Table));
    Table[0].Flags = RTL_QUERY_REGISTRY_DIRECT;
    Table[0].Name = (PWSTR)ValueName;
    Table[0].EntryContext = &Value;
    if (!NT_SUCCESS(RtlQueryRegistryValues(RTL_REGISTRY_ABSOLUTE, FatData.RegistryPath.Buffer,
                                           Table, NULL, NULL))) {
        Out[0] = 0;
        return;
    }
    Out[(Value.Length / sizeof(WCHAR) < Count) ? Value.Length / sizeof(WCHAR) : Count - 1] = 0;
}

/* "Letter.HarddiskN.PartitionM" -> "Assigned.HarddiskN.PartitionM" */
static VOID
FatAssignedValueName (
    PCWSTR ValueName,
    PWCHAR Out
    )
{
    static const WCHAR A[] = L"Assigned.";
    ULONG n = 0, i;

    for (i = 0; A[i]; i++) Out[n++] = A[i];
    for (i = 7; ValueName[i] != 0 && n < 63; i++) Out[n++] = ValueName[i];   /* past "Letter." */
    Out[n] = 0;
}

/*
 * The letter wanted for a volume. Two values may say it, both of which can be
 * set by hand: the one of its serial number and the one of its place. When
 * FATWIN letters a volume it sets both to the same letter and keeps, in
 * "Assigned.HarddiskN.PartitionM" = "X XXXX-XXXX", the letter and the serial
 * number of the volume it gave them for. So at the next start:
 *  - the same volume in the same place: a value that no longer says the kept
 *    letter was changed by hand and wins (the place value first);
 *  - another volume in that place (disks or partitions moved): the place value
 *    was the other volume's, and only the serial number's counts;
 *  - nothing kept (set by hand, or by an earlier version): the place value,
 *    else the serial number's.
 * Bound: TRUE when the letter is known to be this volume's own (taken in the
 * first round, before letters that may belong to a volume that moved).
 * Returns 0 when nothing is wanted.
 */
static WCHAR
FatWantedLetter (
    PCWSTR SerialName,
    PCWSTR PlaceName,
    PCWSTR AssignedName,
    PBOOLEAN Bound
    )
{
    PCWSTR SerialText = (SerialName[0] != 0) ? SerialName + 14 : L"";   /* past "Letter.Serial." */
    WCHAR Kept[24];
    WCHAR S, P, A;
    UNICODE_STRING U1, U2;

    S = (SerialName[0] != 0) ? FatSavedLetter(SerialName) : 0;
    P = FatSavedLetter(PlaceName);
    FatReadString(AssignedName, Kept, 24);
    A = Kept[0];
    if (A >= L'a' && A <= L'z') {
        A = (WCHAR)(A - 32);
    }
    if (A < L'C' || A > L'Z') {
        A = 0;
    }

    *Bound = FALSE;
    if (A != 0) {
        RtlInitUnicodeString(&U1, (Kept[1] == L' ') ? Kept + 2 : L"");
        RtlInitUnicodeString(&U2, SerialText);
        if (RtlEqualUnicodeString(&U1, &U2, TRUE)) {
            *Bound = TRUE;                          /* the same volume as last time */
            if (P != 0 && P != A) {
                return P;                           /* place value changed by hand */
            }
            if (S != 0 && S != A) {
                return S;                           /* serial value changed by hand */
            }
            return A;
        }
        if (S != 0) {
            *Bound = TRUE;
        }
        return S;                                   /* another volume was here */
    }
    if (P != 0) {
        *Bound = (BOOLEAN)(S == P);
        return P;
    }
    if (S != 0) {
        *Bound = TRUE;
    }
    return S;
}

/* Sets the values of a volume to the letter it keeps: by place, by serial
   number and the assigned record; each written only when it differs */
static VOID
FatKeepLetter (
    PCWSTR SerialName,
    PCWSTR PlaceName,
    PCWSTR AssignedName,
    WCHAR Letter
    )
{
    WCHAR Want[24], Kept[24];
    PCWSTR SerialText = (SerialName[0] != 0) ? SerialName + 14 : L"";
    ULONG n = 0, i;
    UNICODE_STRING U1, U2;

    if (FatSavedLetter(PlaceName) != Letter) {
        FatSaveLetter(PlaceName, Letter);
    }
    if (SerialName[0] != 0 && FatSavedLetter(SerialName) != Letter) {
        FatSaveLetter(SerialName, Letter);
    }
    Want[n++] = Letter;
    if (SerialText[0] != 0) {
        Want[n++] = L' ';
        for (i = 0; SerialText[i] != 0 && n < 23; i++) Want[n++] = SerialText[i];
    }
    Want[n] = 0;
    FatReadString(AssignedName, Kept, 24);
    RtlInitUnicodeString(&U1, Want);
    RtlInitUnicodeString(&U2, Kept);
    if (!RtlEqualUnicodeString(&U1, &U2, TRUE) && FatData.RegistryPath.Buffer != NULL) {
        (VOID)RtlWriteRegistryValue(RTL_REGISTRY_ABSOLUTE, FatData.RegistryPath.Buffer,
                                    (PWSTR)AssignedName, REG_SZ, Want, (n + 1) * sizeof(WCHAR));
    }
}

/* One partition: a FAT boot sector at its start? */
static BOOLEAN
FatPartitionIsFat (
    PDEVICE_OBJECT Disk,
    LONGLONG Start,
    PUCHAR Buffer
    )
{
    FAT_GEOMETRY Geo;

    if (!NT_SUCCESS(FatSyncIo(Disk, IRP_MJ_READ, Start, 512, Buffer, TRUE))) {
        return FALSE;
    }
    return (BOOLEAN)(FatCheckBootSector(Buffer, 512, 0, &Geo) == FAT_BOOT_OK);
}

/* The partition device the machine booted from? NT 3.1 - 4.0 do not give a
   drive letter to a FAT32 (0Bh/0Ch) or LBA FAT16 (0Eh) system partition, so
   when the system booted from one there is no boot letter and Session Manager
   cannot reach \SystemRoot by drive letter. The I/O system still marks that
   partition's device object DO_SYSTEM_BOOT_PARTITION, whatever the type. */
static BOOLEAN
FatIsBootPartition (
    PCWSTR PartitionName
    )
{
    UNICODE_STRING Name;
    PFILE_OBJECT FileObject;
    PDEVICE_OBJECT Device;
    BOOLEAN Boot = FALSE;

    RtlInitUnicodeString(&Name, PartitionName);
    if (NT_SUCCESS(IoGetDeviceObjectPointer(&Name, FILE_READ_ATTRIBUTES, &FileObject, &Device))) {
        if ((Device->Flags & DO_SYSTEM_BOOT_PARTITION) ||
            (FileObject->DeviceObject != NULL &&
             (FileObject->DeviceObject->Flags & DO_SYSTEM_BOOT_PARTITION))) {
            Boot = TRUE;
        }
        ObDereferenceObject(FileObject);
    }
    return Boot;
}

/* BootPass FALSE: give a free letter to every FAT32 / LBA-FAT16 data
   partition this NT does not letter itself - in phase 0 only to those whose
   serial number has a free letter kept for it, in phase 1 to the rest (the
   letter kept for the partition's place, else the first free from D: up) -
   so a volume bound to a letter by its serial number gets it even when
   another volume now sits where it used to be.
   BootPass TRUE: give the lowest free letter from C: up to the FAT system/boot
   partition only (the one the kernel booted from), so the boot volume is
   reachable by letter even though its partition type is one NT 3.1 - 4.0 do
   not recognise.  The partition type byte is never changed either way. */
static VOID
FatScanDisk (
    ULONG DiskNumber,
    PDRIVE_LAYOUT_INFORMATION Layout,
    ULONG LayoutSize,
    PUCHAR Buffer,
    BOOLEAN BootPass,
    PBOOLEAN BootFound,
    PULONG Missing,
    ULONG Phase
    )
{
    WCHAR Name[64];
    WCHAR Alias[260];
    WCHAR ValueName[64];
    WCHAR SerialName[40];
    WCHAR AssignedName[64];
    ULONG Serial;
    ULONG Attempt;
    WCHAR Want = 0;
    BOOLEAN Bound;
    WCHAR Link[] = L"\\DosDevices\\A:";
    UNICODE_STRING DiskName, LinkName, TargetName;
    PFILE_OBJECT FileObject;
    PDEVICE_OBJECT Device;
    WCHAR Owner, Letter;
    ULONG Used, i, Counted;
    NTSTATUS Status;

    FatPartitionName(DiskNumber, 0, Name);
    RtlInitUnicodeString(&DiskName, Name);
    Status = IoGetDeviceObjectPointer(&DiskName, FILE_READ_ATTRIBUTES, &FileObject, &Device);
    if (!NT_SUCCESS(Status)) {
        return;
    }
    /* IoGetDeviceObjectPointer returns the top of the stack - a file system
       volume device when one (RAW) got mounted on the open. Send the layout
       query and the boot sector reads to the disk driver's own device. */
    if (FileObject->DeviceObject != NULL) {
        Device = FileObject->DeviceObject;
    }

    RtlZeroMemory(Layout, LayoutSize);
    Status = FatDeviceIoctl(Device, IOCTL_DISK_GET_DRIVE_LAYOUT, NULL, 0, Layout, LayoutSize, TRUE, NULL);

    Counted = 0;
    for (i = 0; NT_SUCCESS(Status) && i < Layout->PartitionCount && i < FAT_LAYOUT_ENTRIES; i++) {

        PPARTITION_INFORMATION P = &Layout->PartitionEntry[i];
        ULONG Number;

        if (P->PartitionType == PARTITION_ENTRY_UNUSED || IsContainerPartition(P->PartitionType)) {
            continue;
        }
        /* NT 3.1 - 4.0 leave PartitionNumber 0 here: the disk driver numbers
           the used, non-container entries in this order */
        Number = P->PartitionNumber ? P->PartitionNumber : ++Counted;
        if (P->PartitionNumber) Counted = P->PartitionNumber;
        if (P->PartitionLength.QuadPart < 8192) {
            continue;
        }

        FatPartitionName(DiskNumber, Number, Name);

        if (BootPass) {
            /* the boot volume only */
            if (!FatIsBootPartition(Name)) {
                continue;
            }
            if (BootFound != NULL) {
                *BootFound = TRUE;                  /* dealt with: lettered below, or by NT */
            }
            /* A type this NT letters itself (01h, 04h, 06h, 07h, also as an
               FT set member): leave the letter to the system. Taking C: here
               first would race the system's own drive-letter assignment. */
            if (FatNtLettersType(P->PartitionType)) {
                FAT_DBG((FAT_PFX "boot: disk %lu partition %lu type %02lX, the system letters it\n",
                         DiskNumber, Number, (ULONG)P->PartitionType));
                continue;
            }
            FAT_DBG((FAT_PFX "boot: disk %lu partition %lu is DO_SYSTEM_BOOT_PARTITION\n",
                     DiskNumber, Number));
        } else {
            /* only the FAT types this NT does not give letters to itself:
               FAT32 (0Bh, 0Ch) and LBA FAT16 (0Eh) on NT 3.1 - 4.0 */
            if (P->PartitionType != 0x0B && P->PartitionType != 0x0C && P->PartitionType != 0x0E) {
                continue;
            }
        }
        if (!FatPartitionIsFat(Device, P->StartingOffset.QuadPart, Buffer)) {
            continue;
        }

        if (BootPass && BootFound != NULL) {
            *BootFound = TRUE;                      /* the boot volume is found and is FAT */
        }

        Serial = FatBootSerial(Buffer);
        SerialName[0] = 0;
        if (Serial != 0) {
            FatSerialValueName(Serial, SerialName);
        }

        Alias[0] = 0;
        (VOID)FatLinkTarget(Name, Alias, 260);      /* 2000/XP: \Device\HarddiskVolumeN */

        Used = FatUsedLetters(Name, Alias, &Owner);
        if (Owner != 0) {
            /* it has one; bind it to the serial number too if not yet
               (volumes lettered by an earlier version, or by hand) */
            if (!BootPass && Missing == NULL && SerialName[0] != 0 && FatSavedLetter(SerialName) == 0) {
                FatSaveLetter(SerialName, Owner);
            }
            continue;
        }
        if (Missing != NULL) {
            (*Missing)++;                           /* only counting */
            continue;
        }

        FatLetterValueName(DiskNumber, Number, ValueName);
        if (BootPass) {
            /* lowest free letter from C: up - normally C: for the boot volume */
            for (Letter = L'C'; Letter <= L'Z'; Letter++) {
                if (!(Used & (1UL << (Letter - L'A')))) {
                    break;
                }
            }
            if (Letter > L'Z') {
                break;
            }
        } else {
            /* phase 0: volumes whose wanted letter is known to be their own;
               phase 1: the rest - the wanted letter when free, else the first
               free one (then the wanted letter stays in the registry) */
            FatAssignedValueName(ValueName, AssignedName);
            Want = FatWantedLetter(SerialName, ValueName, AssignedName, &Bound);
            if ((Phase == 0) != (Want != 0 && Bound)) {
                continue;
            }
            Letter = Want;
            if (Letter == 0 || (Used & (1UL << (Letter - L'A')))) {
                for (Letter = L'D'; Letter <= L'Z'; Letter++) {
                    if (!(Used & (1UL << (Letter - L'A')))) {
                        break;
                    }
                }
                if (Letter > L'Z') {
                    break;
                }
            }
        }

        /* Someone else (the system, a CD-ROM) can link the letter between the
           look and the link: then take the next free one, at once */
        RtlInitUnicodeString(&TargetName, Name);
        for (Attempt = 0; Attempt < 26; Attempt++) {
            Link[12] = Letter;
            RtlInitUnicodeString(&LinkName, Link);
            Status = IoCreateSymbolicLink(&LinkName, &TargetName);
            if (Status != STATUS_OBJECT_NAME_COLLISION) {
                break;
            }
            Used |= 1UL << (Letter - L'A');
            for (Letter = BootPass ? L'C' : L'D'; Letter <= L'Z'; Letter++) {
                if (!(Used & (1UL << (Letter - L'A')))) {
                    break;
                }
            }
            if (Letter > L'Z') {
                break;
            }
        }
        if (NT_SUCCESS(Status)) {
            FAT_DBG((FAT_PFX "%c: is FAT (disk %lu partition %lu%s)\n",
                     (char)Letter, DiskNumber, Number, BootPass ? ", boot" : ""));
            if (BootPass) {
                FatSaveLetter(ValueName, Letter);
            } else {
                /* a letter asked for (by hand or kept) stays asked for even
                   when it was taken this time; else the one given is kept */
                FatKeepLetter(SerialName, ValueName, AssignedName, (Want != 0) ? Want : Letter);
                if (Want != 0 && Want != Letter) {
                    FAT_DBG((FAT_PFX "%c: wanted but taken, %c: given\n", (char)Want, (char)Letter));
                }
            }
        }
        Status = STATUS_SUCCESS;
        if (BootPass) {
            break;                                  /* one boot volume per disk */
        }
    }

    ObDereferenceObject(FileObject);
}

/*
 * CD-ROM letters. NT gives its letters in one pass at boot: floppies, then
 * disk partitions, then CD-ROMs, each taking the lowest free letter. FATWIN
 * letters its partitions after that pass (before it, it would take letters
 * the system means for its own partitions), so a CD-ROM would get D: and a
 * FAT32 data partition E:. When a FAT partition is still without a letter,
 * the first pass, made right after the system's step and before the Win32
 * subsystem starts (see FatProcessNotify and FatMayMoveLetters), therefore takes
 * the CD-ROM letters the system gave out by itself away for a moment, letters
 * its partitions, and gives each CD-ROM its letter back - or, if a partition
 * took it, the lowest free one - which is the order NT itself uses. A letter
 * chosen in Disk Administrator (a value named after the device under
 * HKLM\SYSTEM\DISK) is left where it is. Later passes never move a letter.
 */
#define FAT_MAX_CDROMS          8

typedef struct _FAT_CD_LETTER {
    WCHAR Letter;
    WCHAR Target[64];
} FAT_CD_LETTER, *PFAT_CD_LETTER;

/* TRUE: HKLM\SYSTEM\DISK holds a letter chosen for this device */
static BOOLEAN
FatStickyLetter (
    PCWSTR Device
    )
{
    UNICODE_STRING KeyName, ValueName;
    OBJECT_ATTRIBUTES Oa;
    HANDLE Key;
    UCHAR Info[sizeof(KEY_VALUE_PARTIAL_INFORMATION) + 32];
    ULONG Got;
    NTSTATUS Status;

    RtlInitUnicodeString(&KeyName, L"\\Registry\\Machine\\System\\DISK");
    InitializeObjectAttributes(&Oa, &KeyName, OBJ_CASE_INSENSITIVE, NULL, NULL);
    if (!NT_SUCCESS(ZwOpenKey(&Key, KEY_READ, &Oa))) {
        return FALSE;
    }
    RtlInitUnicodeString(&ValueName, Device);
    Status = ZwQueryValueKey(Key, &ValueName, KeyValuePartialInformation, Info, sizeof(Info), &Got);
    ZwClose(Key);
    return (BOOLEAN)(NT_SUCCESS(Status) || Status == STATUS_BUFFER_OVERFLOW);
}

/* Takes the system's own CD-ROM letters away; returns how many */
static ULONG
FatTakeCdLetters (
    PFAT_CD_LETTER Cd
    )
{
    static const WCHAR Prefix[] = L"\\Device\\CdRom";
    WCHAR Link[] = L"\\DosDevices\\A:";
    UNICODE_STRING LinkName, Head, Start;
    ULONG Count = 0, i;

    RtlInitUnicodeString(&Head, Prefix);
    for (i = 2; i < 26 && Count < FAT_MAX_CDROMS; i++) {
        PFAT_CD_LETTER C = &Cd[Count];
        Link[12] = (WCHAR)(L'A' + i);
        if (!FatLinkTarget(Link, C->Target, 64)) {
            continue;
        }
        RtlInitUnicodeString(&Start, C->Target);
        if (Start.Length < Head.Length) {
            continue;
        }
        Start.Length = Head.Length;
        if (!RtlEqualUnicodeString(&Start, &Head, TRUE) || FatStickyLetter(C->Target)) {
            continue;
        }
        RtlInitUnicodeString(&LinkName, Link);
        if (NT_SUCCESS(IoDeleteSymbolicLink(&LinkName))) {
            C->Letter = (WCHAR)(L'A' + i);
            FAT_DBG((FAT_PFX "%c: (%w) set aside\n", (char)C->Letter, &Start));
            Count++;
        }
    }
    return Count;
}

/* Gives each CD-ROM the lowest free letter again, in their old order */
static VOID
FatGiveBackCdLetters (
    PFAT_CD_LETTER Cd,
    ULONG Count
    )
{
    WCHAR Link[] = L"\\DosDevices\\A:";
    UNICODE_STRING LinkName, TargetName;
    WCHAR Owner, Letter;
    ULONG Used, i;

    for (i = 0; i < Count; i++) {
        Used = FatUsedLetters(L"", L"", &Owner);
        if (!(Used & (1UL << (Cd[i].Letter - L'A')))) {
            Letter = Cd[i].Letter;                  /* its own letter is still free: keep it */
        } else {
            for (Letter = L'C'; Letter <= L'Z'; Letter++) {
                if (!(Used & (1UL << (Letter - L'A')))) {
                    break;
                }
            }
            if (Letter > L'Z') {
                continue;
            }
        }
        Link[12] = Letter;
        RtlInitUnicodeString(&LinkName, Link);
        RtlInitUnicodeString(&TargetName, Cd[i].Target);
        if (NT_SUCCESS(IoCreateSymbolicLink(&LinkName, &TargetName))) {
            FAT_DBG((FAT_PFX "%c: is %w (was %c:)\n", (char)Letter, &TargetName, (char)Cd[i].Letter));
        }
    }
}

static VOID
FatAssignLetters (
    BOOLEAN MayMoveCd
    )
{
    FAT_CD_LETTER Cd[FAT_MAX_CDROMS];
    ULONG CdCount = 0, Missing = 0;
    ULONG LayoutSize = sizeof(DRIVE_LAYOUT_INFORMATION) + FAT_LAYOUT_ENTRIES * sizeof(PARTITION_INFORMATION);
    PDRIVE_LAYOUT_INFORMATION Layout;
    PUCHAR Buffer;
    ULONG Disk;

    Layout = (PDRIVE_LAYOUT_INFORMATION)ExAllocatePoolWithTag(NonPagedPool, LayoutSize, FAT_TAG_BUFFER);
    Buffer = (PUCHAR)ExAllocatePoolWithTag(NonPagedPool, 1024, FAT_TAG_BUFFER);
    if (Layout != NULL && Buffer != NULL) {
        for (Disk = 0; Disk < FAT_MAX_DISKS; Disk++) {
            FatScanDisk(Disk, Layout, LayoutSize, Buffer, FALSE, NULL, &Missing, 1);
        }
        if (Missing != 0) {
            ULONG Phase;
            /* partitions to letter: CD-ROMs step aside so they come after
               them - while letters may still be moved (FatMayMoveLetters) */
            if (MayMoveCd && FatMayMoveLetters()) {
                CdCount = FatTakeCdLetters(Cd);
            }
            for (Phase = 0; Phase < 2; Phase++) {
                for (Disk = 0; Disk < FAT_MAX_DISKS; Disk++) {
                    FatScanDisk(Disk, Layout, LayoutSize, Buffer, FALSE, NULL, NULL, Phase);
                }
            }
        }
    }
    FatGiveBackCdLetters(Cd, CdCount);
    if (Layout != NULL) ExFreePool(Layout);
    if (Buffer != NULL) ExFreePool(Buffer);
}

/* One attempt done, so the boot volume will not be looked at again */
static LONG FatBootLetterDone = 0;
static LONG FatBootLetterBusy = 0;

/* Give the boot volume its letter from \SystemRoot, which the kernel sets to
   the boot partition's device path (e.g. "\Device\Harddisk0\Partition1\WINNT")
   whatever the partition type - so this works for FAT32 (0Bh/0Ch) and LBA
   FAT16 (0Eh) the same as for the types NT knows.  The partition type byte is
   never touched.  Returns TRUE when the boot volume now has a drive letter
   (made here or already present), FALSE when \SystemRoot is not yet set or is
   not a harddisk/partition path (then the device scan is tried instead). */
static BOOLEAN
FatSystemRootLetter (
    VOID
    )
{
    static const WCHAR Prefix[] = L"\\Device\\Harddisk";
    WCHAR Target[270];
    WCHAR Device[270];
    WCHAR Link[] = L"\\DosDevices\\A:";
    UNICODE_STRING LinkName, TargetName, Dbg;
    WCHAR Owner, Letter;
    ULONG Used, i, Slashes, Len;

    if (!FatLinkTarget(L"\\SystemRoot", Target, 270) || Target[0] == 0) {
        FAT_DBG((FAT_PFX "boot: \\SystemRoot not set yet\n"));
        return FALSE;
    }
    RtlInitUnicodeString(&Dbg, Target);
    FAT_DBG((FAT_PFX "boot: \\SystemRoot -> %w\n", &Dbg));
    /* "\Device\HarddiskN\PartitionM\dir..." -> "\Device\HarddiskN\PartitionM" */
    Slashes = 0;
    Len = 0;
    for (i = 0; Target[i] != 0 && Len < 269; i++) {
        if (Target[i] == L'\\') {
            if (++Slashes == 4) {
                break;
            }
        }
        Device[Len++] = Target[i];
    }
    Device[Len] = 0;
    if (Slashes < 3) {
        return FALSE;                               /* too short to be a partition path */
    }
    for (i = 0; Prefix[i] != 0; i++) {
        if (Device[i] != Prefix[i]) {
            return FALSE;                           /* \ArcName\... or similar - let the scan try */
        }
    }

    if (FatNtLettersType(FatDevicePartitionType(Device))) {
        FAT_DBG((FAT_PFX "boot: type the system letters itself\n"));
        return TRUE;                                /* the system gives it its letter */
    }
    Used = FatUsedLetters(Device, L"", &Owner);
    if (Owner != 0) {
        FAT_DBG((FAT_PFX "boot: already %c:\n", (char)Owner));
        return TRUE;                                /* boot volume already has a letter */
    }
    for (Letter = L'C'; Letter <= L'Z'; Letter++) {
        if (!(Used & (1UL << (Letter - L'A')))) {
            break;
        }
    }
    if (Letter > L'Z') {
        return FALSE;
    }
    Link[12] = Letter;
    RtlInitUnicodeString(&LinkName, Link);
    RtlInitUnicodeString(&TargetName, Device);
    if (!NT_SUCCESS(IoCreateSymbolicLink(&LinkName, &TargetName))) {
        return FALSE;
    }
    RtlInitUnicodeString(&Dbg, Device);
    FAT_DBG((FAT_PFX "boot: %c: -> %w\n", (char)Letter, &Dbg));
    return TRUE;
}

/* Fallback when \SystemRoot gave no device path: find the partition the I/O
   system flagged DO_SYSTEM_BOOT_PARTITION and letter it from C: up. */
static BOOLEAN
FatScanBootDisks (
    VOID
    )
{
    ULONG LayoutSize = sizeof(DRIVE_LAYOUT_INFORMATION) + FAT_LAYOUT_ENTRIES * sizeof(PARTITION_INFORMATION);
    PDRIVE_LAYOUT_INFORMATION Layout;
    PUCHAR Buffer;
    ULONG Disk;
    BOOLEAN Found = FALSE;

    Layout = (PDRIVE_LAYOUT_INFORMATION)ExAllocatePoolWithTag(NonPagedPool, LayoutSize, FAT_TAG_BUFFER);
    Buffer = (PUCHAR)ExAllocatePoolWithTag(NonPagedPool, 1024, FAT_TAG_BUFFER);
    if (Layout != NULL && Buffer != NULL) {
        for (Disk = 0; Disk < FAT_MAX_DISKS; Disk++) {
            FatScanDisk(Disk, Layout, LayoutSize, Buffer, TRUE, &Found, NULL, 1);
        }
    }
    if (Layout != NULL) ExFreePool(Layout);
    if (Buffer != NULL) ExFreePool(Buffer);
    return Found;
}

/* Called from the mount path (the boot volume is mounted when the kernel
   resolves \SystemRoot - after drive letters and \SystemRoot are set, before
   Session Manager runs) and from the letter thread.  Runs its work once. */
VOID
FatTryBootLetter (
    VOID
    )
{
    if (FatBootLetterDone != 0) {
        return;
    }
    /* One at a time, and not again from inside itself: the partition opens of
       the scan can mount other FAT volumes, whose mount calls back in here. */
    if (InterlockedIncrement(&FatBootLetterBusy) != 1) {
        InterlockedDecrement(&FatBootLetterBusy);
        return;
    }
    if (!FatAutoLetters()) {
        FatBootLetterDone = 1;
    } else if (FatSystemRootLetter()) {
        FatBootLetterDone = 1;                       /* boot volume has its letter */
    } else if (FatScanBootDisks()) {                 /* \SystemRoot not a device path: use the flag */
        FatBootLetterDone = 1;
    }
    InterlockedDecrement(&FatBootLetterBusy);
}

/*
 * The first pass - the one that may set the CD-ROMs aside - is made when
 * Session Manager's process is created (NT 3.5 - 4.0). The kernel creates it
 * at the end of its initialization, after the system's own letter step
 * (CD-ROMs included) and before any code of the Win32 subsystem runs, and
 * calls the process creation callbacks there, in its own thread. This is
 * the same point on every machine, however fast: a pass timed by polling
 * from a thread of its own could be overtaken by Session Manager and the
 * Win32 subsystem on a fast machine, and the CD-ROM then kept D:.
 * NT 3.1 has no such callback: there the letter thread makes the first pass,
 * at a raised priority so Session Manager cannot get ahead of it.
 */
static LONG FatFirstPassClaim = 0;
static BOOLEAN FatNotifySet = FALSE;
static KEVENT FatFirstPassDone;

/* TRUE for the one caller that is to make the first pass */
static BOOLEAN
FatClaimFirstPass (
    VOID
    )
{
    if (FatFirstPassClaim != 0) {
        return FALSE;
    }
    return (BOOLEAN)(InterlockedIncrement(&FatFirstPassClaim) == 1);
}

static VOID
FatFirstPass (
    VOID
    )
{
    FatTryBootLetter();
    FatAssignLetters(TRUE);
    KeSetEvent(&FatFirstPassDone, 0, FALSE);
}

static VOID
NTAPI
FatProcessNotify (
    HANDLE ParentId,
    HANDLE ProcessId,
    BOOLEAN Create
    )
{
    UNREFERENCED_PARAMETER(ParentId);
    UNREFERENCED_PARAMETER(ProcessId);

    if (Create && FatClaimFirstPass()) {
        FAT_DBG((FAT_PFX "first pass on process creation\n"));
        FatFirstPass();
    }
}

static VOID
NTAPI
FatLetterThread (
    PVOID Context
    )
{
    static const LONG Delays[] = { 3, 5, 10, 20, 30 };
    LARGE_INTEGER Due;
    KPRIORITY Old;
    ULONG i;

    UNREFERENCED_PARAMETER(Context);

    /* Make sure the boot volume has its letter (the mount path normally does
       this first; this covers the case where it has not yet). */
    FatTryBootLetter();

    if (FatNotifySet) {
        /* the first pass comes with Session Manager; should it not (it is
           there already), make it here after at most 90 seconds */
        Due.QuadPart = -900000000;
        (VOID)KeWaitForSingleObject(&FatFirstPassDone, Executive, KernelMode, FALSE, &Due);
    } else {
        /* NT 3.1 (or loaded late). Wait for the system to give out its own
           letters (see FatSystemLettersDone), or ours would take the ones it
           means for its volumes, looking every 50 ms for at most 90 seconds,
           above the priority of Session Manager and the Win32 subsystem */
        Old = KeSetPriorityThread(KeGetCurrentThread(), LOW_REALTIME_PRIORITY + 1);
        for (i = 0; i < 1800 && !FatSystemLettersDone(); i++) {
            Due.QuadPart = -500000;
            KeDelayExecutionThread(KernelMode, FALSE, &Due);
        }
        FatWaitForCdLetters();
        if (FatClaimFirstPass()) {
            FatFirstPass();
        }
        (VOID)KeSetPriorityThread(KeGetCurrentThread(), Old);
    }
    if (FatClaimFirstPass()) {
        FatFirstPass();
    }

    /* the later passes, for disks that come late, only give out free letters */
    for (i = 0; i < sizeof(Delays) / sizeof(Delays[0]); i++) {
        Due.QuadPart = -(LONGLONG)Delays[i] * 10000000;
        KeDelayExecutionThread(KernelMode, FALSE, &Due);
        FatAssignLetters(FALSE);
    }
    PsTerminateSystemThread(STATUS_SUCCESS);
}

VOID
FatStartDriveLetters (
    VOID
    )
{
    HANDLE Thread;
    OBJECT_ATTRIBUTES Oa;

    if (!FatAutoLetters()) {
        return;
    }
    FAT_DBG((FAT_PFX "FatStartDriveLetters: build %lu\n", FatNtBuild));
    KeInitializeEvent(&FatFirstPassDone, NotificationEvent, FALSE);

    /* at boot - Session Manager has not run yet (it makes \KnownDlls) */
    if (!FatObjectDirExists(L"\\KnownDlls") && !FatObjectDirExists(L"\\Windows")) {
#ifdef FAT_NT31
        if (FatpProcNotify != NULL) {
            FatNotifySet = (BOOLEAN)NT_SUCCESS(FatpProcNotify((PVOID)FatProcessNotify, FALSE));
        }
#else
        FatNotifySet = (BOOLEAN)NT_SUCCESS(PsSetCreateProcessNotifyRoutine(FatProcessNotify, FALSE));
#endif
    }

    InitializeObjectAttributes(&Oa, NULL, 0, NULL, NULL);    /* NT 3.1 - 4.0 know no OBJ_KERNEL_HANDLE */
    if (NT_SUCCESS(PsCreateSystemThread(&Thread, THREAD_ALL_ACCESS, &Oa, NULL, NULL,
                                        FatLetterThread, NULL))) {
        ZwClose(Thread);
    }
}
