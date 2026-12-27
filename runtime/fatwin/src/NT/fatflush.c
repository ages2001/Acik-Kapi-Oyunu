/*
 * FATWIN - IRP_MJ_FLUSH_BUFFERS, IRP_MJ_SHUTDOWN and the dirty flag
 *
 * The volume is marked dirty before the first change to it and clean again
 * once everything cached has been written: on a volume flush, lock,
 * dismount or shutdown, and on removable media when its last writer closes.
 * A volume that was dirty when mounted stays dirty for the check tool.
 *
 * Where the mark goes follows the system's own FASTFAT, because its chkdsk
 * and autochk read it:
 *   - Windows 2000 and later, and FAT32 everywhere: the clean-shutdown bit
 *     in the second reserved FAT entry (FAT[1]), as Windows 95 does it.
 *     FAT12 has no such bit.
 *   - FAT12/16 on NT 3.1 - 4.0: bit 0 of the boot sector's CurrentHead byte
 *     (offset 25h), and FAT[1] keeps its clean bit. Their chkdsk (UFAT.DLL)
 *     does not know the FAT[1] bit: a FAT16 volume whose FAT[1] lacks it is
 *     taken for a "Probable non-Windows NT disk" and the check stops to ask
 *     "Continue (Y/N)?" - on the boot volume, which is always being written
 *     to, every time.
 */

#include "fat.h"

/* ------------------------------------------------------------------ */
/* The dirty marks                                                     */
/* ------------------------------------------------------------------ */

/* TRUE: this volume is marked in the boot sector, not in FAT[1] */
BOOLEAN
FatUsesBootDirtyBit (
    PFAT_VCB Vcb
    )
{
    return (BOOLEAN)(FatNtBuild < 2195 && Vcb->FatType != FAT_TYPE_32);
}

/*
 * The boot sector's dirty bit (FAT12/16: bit 0 of the byte at 25h). Only
 * when the boot sector has an extended BPB (signature 28h/29h at 26h):
 * without one that byte is not a BPB field. Reads it into *Dirty when Dirty
 * is not NULL; otherwise sets (Set) or clears it on the disk.
 */
NTSTATUS
FatBootDirtyBit (
    PFAT_VCB Vcb,
    PBOOLEAN Dirty,
    BOOLEAN Set
    )
{
    PUCHAR Sector;
    UCHAR Old;
    NTSTATUS Status;

    if (Dirty != NULL) {
        *Dirty = FALSE;
    }
    if (Vcb->FatType == FAT_TYPE_32) {
        return STATUS_SUCCESS;
    }

    Sector = (PUCHAR)ExAllocatePoolWithTag(NonPagedPool, Vcb->SectorSize, FAT_TAG_BUFFER);
    if (Sector == NULL) {
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    Status = FatReadSectors(Vcb->TargetDeviceObject, 0, Vcb->SectorSize, Sector, FALSE);

    if (NT_SUCCESS(Status) && (Sector[0x26] == 0x28 || Sector[0x26] == 0x29)) {
        Old = Sector[0x25];
        if (Dirty != NULL) {
            *Dirty = (BOOLEAN)((Old & 0x01) != 0);
        } else {
            Sector[0x25] = (UCHAR)(Set ? (Old | 0x01) : (Old & ~0x01));
            if (Sector[0x25] != Old) {
                Status = FatWriteSectors(Vcb->TargetDeviceObject, 0, Vcb->SectorSize, Sector, FALSE);
            }
        }
    }

    ExFreePool(Sector);

    if (!NT_SUCCESS(Status)) {
        FAT_DBG((FAT_PFX "boot sector dirty bit update failed %lX\n", Status));
    }

    return Status;
}

/*
 * Reads, changes and writes the first sector of every FAT copy so FAT[1]
 * carries (or loses) the clean-shutdown bit; a sector that already says so
 * is not written. FAT12 has no such bit. Where the boot sector carries the
 * mark, that bit is set or cleared instead and FAT[1] is only ever made
 * clean (which also repairs a FAT[1] left dirty by an earlier driver).
 */
static NTSTATUS
FatSetCleanBitDisk (
    PFAT_VCB Vcb,
    BOOLEAN Clean
    )
{
    PUCHAR Sector;
    LONGLONG Lbo;
    ULONG Fat;
    ULONG Value, Old;
    NTSTATUS Status = STATUS_SUCCESS;

    if (FatUsesBootDirtyBit(Vcb)) {
        Status = FatBootDirtyBit(Vcb, NULL, (BOOLEAN)!Clean);
        Clean = TRUE;
    }

    if (Vcb->FatType == FAT_TYPE_12) {
        return Status;
    }

    Sector = (PUCHAR)ExAllocatePoolWithTag(NonPagedPool, Vcb->SectorSize, FAT_TAG_BUFFER);
    if (Sector == NULL) {
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    for (Fat = 0; Fat < Vcb->NumberOfFats; Fat++) {

        NTSTATUS FatStatus;

        Lbo = (LONGLONG)(Vcb->ReservedSectors + Fat * Vcb->FatSectors) << Vcb->SectorShift;

        FatStatus = FatReadSectors(Vcb->TargetDeviceObject, Lbo, Vcb->SectorSize, Sector, FALSE);
        if (!NT_SUCCESS(FatStatus)) {
            Status = FatStatus;
            break;
        }

        if (Vcb->FatType == FAT_TYPE_16) {

            Old = Value = (ULONG)Sector[2] | ((ULONG)Sector[3] << 8);
            if (Clean) {
                Value |= FAT16_CLEAN_SHUTDOWN;
            } else {
                Value &= ~FAT16_CLEAN_SHUTDOWN;
            }
            Sector[2] = (UCHAR)(Value & 0xFF);
            Sector[3] = (UCHAR)((Value >> 8) & 0xFF);

        } else {

            Old = Value = (ULONG)Sector[4] | ((ULONG)Sector[5] << 8) |
                          ((ULONG)Sector[6] << 16) | ((ULONG)Sector[7] << 24);
            if (Clean) {
                Value |= FAT32_CLEAN_SHUTDOWN;
            } else {
                Value &= ~FAT32_CLEAN_SHUTDOWN;
            }
            Sector[4] = (UCHAR)(Value & 0xFF);
            Sector[5] = (UCHAR)((Value >> 8) & 0xFF);
            Sector[6] = (UCHAR)((Value >> 16) & 0xFF);
            Sector[7] = (UCHAR)((Value >> 24) & 0xFF);
        }

        if (Value == Old) {
            continue;
        }

        FatStatus = FatWriteSectors(Vcb->TargetDeviceObject, Lbo, Vcb->SectorSize, Sector, FALSE);
        if (!NT_SUCCESS(FatStatus)) {
            Status = FatStatus;
            break;
        }
    }

    ExFreePool(Sector);

    if (!NT_SUCCESS(Status)) {
        FAT_DBG((FAT_PFX "FAT[1] clean bit update failed %lX\n", Status));
    }

    return Status;
}

/*
 * Keeps the cached FAT's FAT[1] in step with the disk, so a later
 * writeback of the first FAT page does not revert the clean bit. An entry
 * that already says so is left alone (no needless FAT page writeback).
 */
static VOID
FatSetCleanBitCached (
    PFAT_VCB Vcb,
    BOOLEAN Clean
    )
{
    FAT_MAP Map;
    ULONG Value, Old;

    if (Vcb->FatType == FAT_TYPE_12 || Vcb->FatFcb->StreamFile == NULL) {
        return;
    }
    if (FatUsesBootDirtyBit(Vcb)) {
        Clean = TRUE;                   /* the mark is in the boot sector */
    }

    RtlZeroMemory(&Map, sizeof(Map));

    __try {

        Old = Value = FatGetFatEntry(Vcb, &Map, 1);

        if (Vcb->FatType == FAT_TYPE_16) {
            Value = Clean ? (Value | FAT16_CLEAN_SHUTDOWN) : (Value & ~FAT16_CLEAN_SHUTDOWN);
        } else {
            Value = Clean ? (Value | FAT32_CLEAN_SHUTDOWN) : (Value & ~FAT32_CLEAN_SHUTDOWN);
        }

        if (Value != Old) {
            FatSetFatEntry(Vcb, &Map, 1, Value);
        }

    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ;
    }

    FatUnmap(&Map);
}

/* Before the first change: callers hold Vcb->Resource */
VOID
FatMarkVolumeDirty (
    PFAT_VCB Vcb
    )
{
    if (Vcb->DirtyMarked) {
        return;
    }

    (VOID)ExAcquireResourceExclusiveLite(&Vcb->AllocResource, TRUE);

    if (!Vcb->DirtyMarked) {

        /* Set the flag before touching the FAT: writing FAT[1] pins the FAT,
           which calls back here, and the guard must already be in place */
        Vcb->DirtyMarked = TRUE;
        FatSetCleanBitCached(Vcb, FALSE);
        (VOID)FatSetCleanBitDisk(Vcb, FALSE);
    }

    FatRelease(&Vcb->AllocResource);
}

/* Once everything is on the disk: called with Vcb->Resource exclusive */
NTSTATUS
FatMarkVolumeClean (
    PFAT_VCB Vcb
    )
{
    NTSTATUS Status = STATUS_SUCCESS;

    (VOID)ExAcquireResourceExclusiveLite(&Vcb->AllocResource, TRUE);

    if (Vcb->DirtyMarked && !(Vcb->VcbState & VCB_STATE_KEEP_DIRTY)) {

        FatSetCleanBitCached(Vcb, TRUE);
        Status = FatSetCleanBitDisk(Vcb, TRUE);

        if (NT_SUCCESS(Status)) {
            Vcb->DirtyMarked = FALSE;
        }
    }

    FatRelease(&Vcb->AllocResource);

    return Status;
}

/* ------------------------------------------------------------------ */
/* Flushing                                                            */
/* ------------------------------------------------------------------ */

/* Data and entry set of one file; Vcb->Resource exclusive */
NTSTATUS
FatFlushFile (
    PFAT_VCB Vcb,
    PFAT_FCB Fcb
    )
{
    IO_STATUS_BLOCK Iosb;
    NTSTATUS Status = STATUS_SUCCESS;

    (VOID)ExAcquireResourceExclusiveLite(&Fcb->Resource, TRUE);

    __try {

        if (Fcb->SectionObjectPointers.DataSectionObject != NULL) {

            CcFlushCache(&Fcb->SectionObjectPointers, NULL, 0, &Iosb);
            Status = Iosb.Status;

            /* Let a lazy write in progress finish */
            (VOID)ExAcquireResourceExclusiveLite(&Fcb->PagingIoResource, TRUE);
            FatRelease(&Fcb->PagingIoResource);
        }

        /*
         * FAT keeps no valid-data length on disk, so any clusters allocated
         * past the last byte written must be zeroed before the larger size
         * reaches the directory entry, or stale data would show through on
         * the next mount.
         */
        if (FatIsFcb(Fcb) && !(Fcb->FcbState & FCB_STATE_DELETED) &&
            Fcb->Header.ValidDataLength.QuadPart < Fcb->Header.FileSize.QuadPart) {

            NTSTATUS Zero = FatZeroDisk(Vcb, Fcb, Fcb->Header.ValidDataLength.QuadPart,
                                        Fcb->Header.FileSize.QuadPart);

            if (NT_SUCCESS(Zero)) {
                Fcb->Header.ValidDataLength = Fcb->Header.FileSize;
            } else if (NT_SUCCESS(Status)) {
                Status = Zero;
            }
        }

        if ((Fcb->FcbState & FCB_STATE_DIRENT_DIRTY) && !(Fcb->FcbState & FCB_STATE_DELETED)) {

            if (NT_SUCCESS(Status)) {
                Status = FatUpdateDirent(Vcb, Fcb);
            } else {
                (VOID)FatUpdateDirent(Vcb, Fcb);
            }
        }

    } __finally {

        FatRelease(&Fcb->Resource);
    }

    return Status;
}

static NTSTATUS
FatFlushStream (
    PFAT_FCB Fcb
    )
{
    IO_STATUS_BLOCK Iosb;

    if (Fcb == NULL || Fcb->StreamFile == NULL) {
        return STATUS_SUCCESS;
    }

    CcFlushCache(&Fcb->SectionObjectPointers, NULL, 0, &Iosb);

    return Iosb.Status;
}

/* Directories, FAT and bitmap; Vcb->Resource exclusive */
NTSTATUS
FatFlushMetadata (
    PFAT_VCB Vcb
    )
{
    PLIST_ENTRY Entry;
    PFAT_FCB Fcb;
    NTSTATUS Status = STATUS_SUCCESS;
    NTSTATUS Result;

    for (Entry = Vcb->FcbList.Flink; Entry != &Vcb->FcbList; Entry = Entry->Flink) {

        Fcb = CONTAINING_RECORD(Entry, FAT_FCB, FcbLinks);

        if (FatIsDcb(Fcb)) {
            Result = FatFlushStream(Fcb);
            if (NT_SUCCESS(Status)) {
                Status = Result;
            }
        }
    }

    /* Writing the FAT stream back also writes every other FAT copy (see
       FatWriteStream), so the copies are in step once this returns */
    Result = FatFlushStream(Vcb->FatFcb);
    if (NT_SUCCESS(Status)) {
        Status = Result;
    }

    /* Record the free count in the FAT32 FSInfo sector */
    (VOID)FatWriteFsInfo(Vcb);

    return Status;
}

/*
 * What FlushFileBuffers on one file needs on the disk besides the file's own
 * data and directory entry: the directory that holds that entry and the FAT
 * (its cluster chain). Other directories are written by the lazy writer as
 * usual; flushing every directory the volume has ever opened at each file
 * flush (Windows flushes often - every registry hive and log update) made
 * each flush cost as much as the number of directories kept open.
 * Vcb->Resource exclusive.
 */
static NTSTATUS
FatFlushFileMetadata (
    PFAT_VCB Vcb,
    PFAT_FCB Fcb
    )
{
    NTSTATUS Status = STATUS_SUCCESS;
    NTSTATUS Result;

    if (Fcb->ParentDcb != NULL) {
        Status = FatFlushStream(Fcb->ParentDcb);
    }

    Result = FatFlushStream(Vcb->FatFcb);
    if (NT_SUCCESS(Status)) {
        Status = Result;
    }

    (VOID)FatWriteFsInfo(Vcb);

    return Status;
}

/*
 * Writes everything cached for the volume, and with MarkClean clears
 * VolumeDirty afterwards. Vcb->Resource exclusive.
 */
NTSTATUS
FatFlushVolume (
    PFAT_VCB Vcb,
    BOOLEAN MarkClean
    )
{
    PLIST_ENTRY Entry;
    PFAT_FCB Fcb;
    PFAT_FCB Next;
    NTSTATUS Status = STATUS_SUCCESS;
    NTSTATUS Result;

    if (Vcb->VcbState & (VCB_STATE_READ_ONLY | VCB_STATE_DISMOUNTED)) {
        return STATUS_SUCCESS;
    }

    /*
     * A flush can close file objects and so tear FCBs down (and, through
     * FatDereferenceFcb, their parent directories). Walk the list once: the
     * FCB being flushed is referenced, so it stays linked while the next file
     * FCB is found and referenced in turn; only then is the current one let
     * go. The old walk restarted from the head after every file, which is
     * quadratic in the number of FCBs - and with closed files kept warm that
     * number grows without bound.
     */
    Fcb = NULL;
    for (Entry = Vcb->FcbList.Flink; Entry != &Vcb->FcbList; Entry = Entry->Flink) {
        PFAT_FCB F = CONTAINING_RECORD(Entry, FAT_FCB, FcbLinks);
        if (FatIsFcb(F)) {
            Fcb = F;
            FatReferenceFcb(Vcb, Fcb);
            break;
        }
    }

    while (Fcb != NULL) {

        Fcb->FcbState |= FCB_STATE_VISITED;     /* each file once, whatever the list does */

        Result = FatFlushFile(Vcb, Fcb);
        if (NT_SUCCESS(Status)) {
            Status = Result;
        }

        Next = NULL;
        for (Entry = Fcb->FcbLinks.Flink; Entry != &Vcb->FcbList; Entry = Entry->Flink) {
            PFAT_FCB F = CONTAINING_RECORD(Entry, FAT_FCB, FcbLinks);
            if (FatIsFcb(F) && !(F->FcbState & FCB_STATE_VISITED)) {
                Next = F;
                FatReferenceFcb(Vcb, Next);
                break;
            }
        }

        FatDereferenceFcb(Vcb, Fcb);
        Fcb = Next;
    }

    for (Entry = Vcb->FcbList.Flink; Entry != &Vcb->FcbList; Entry = Entry->Flink) {
        Fcb = CONTAINING_RECORD(Entry, FAT_FCB, FcbLinks);
        Fcb->FcbState &= ~FCB_STATE_VISITED;
    }

    Result = FatFlushMetadata(Vcb);
    if (NT_SUCCESS(Status)) {
        Status = Result;
    }

    if (MarkClean && NT_SUCCESS(Status)) {
        Status = FatMarkVolumeClean(Vcb);
    }

    /* The disk hardware cache-flush is skipped during shutdown (see
     * FatCommonShutdown): there it can wait forever on a disk stack that is
     * already going down. */
    if (!FatData.ShuttingDown) {
        (VOID)FatFlushDevice(Vcb);
    }

    return Status;
}

/* ------------------------------------------------------------------ */
/* Requests                                                            */
/* ------------------------------------------------------------------ */

NTSTATUS
FatCommonFlushBuffers (
    PFAT_IRP_CONTEXT Ctx
    )
{
    PFILE_OBJECT FileObject = Ctx->IrpSp->FileObject;
    PFAT_FCB Fcb = (PFAT_FCB)FileObject->FsContext;
    PFAT_VCB Vcb = Ctx->Vcb;
    NTSTATUS Status;

    if (Fcb == NULL) {
        return STATUS_INVALID_PARAMETER;
    }

    (VOID)ExAcquireResourceExclusiveLite(&Vcb->Resource, TRUE);

    __try {

        Status = FatVerifyVcb(Ctx, Vcb);
        if (!NT_SUCCESS(Status) || (Vcb->VcbState & VCB_STATE_READ_ONLY)) {
            __leave;
        }

        if (FatIsVfcb(Fcb)) {

            Status = FatFlushVolume(Vcb, TRUE);

        } else {

            if (FatIsFcb(Fcb)) {
                Status = FatFlushFile(Vcb, Fcb);
                if (NT_SUCCESS(Status)) {
                    Status = FatFlushFileMetadata(Vcb, Fcb);
                } else {
                    (VOID)FatFlushFileMetadata(Vcb, Fcb);
                }
            } else {
                /* A directory handle: its own stream, its parent and the FAT */
                Status = FatFlushStream(Fcb);
                (VOID)FatFlushFileMetadata(Vcb, Fcb);
            }

            (VOID)FatFlushDevice(Vcb);
        }

    } __finally {

        FatRelease(&Vcb->Resource);
    }

    return Status;
}

/* Sent to the file system device: leave every volume clean */
NTSTATUS
FatCommonShutdown (
    PFAT_IRP_CONTEXT Ctx
    )
{
    PLIST_ENTRY Entry;
    PFAT_VCB Vcb;

    UNREFERENCED_PARAMETER(Ctx);

    /* From here on skip the disk cache-flush (IRP_MJ_FLUSH_BUFFERS to the disk):
     * at shutdown the disk stack may already be stopping, and that flush waits
     * on the disk with no timeout - the classic "Shutdown in progress" hang with
     * the disk light stuck on. Data and metadata are written through, and the
     * disk class driver flushes the hardware cache with its own shutdown
     * request, so the metadata flush + clean mark below is all we need. */
    FatData.ShuttingDown = TRUE;

    (VOID)ExAcquireResourceSharedLite(&FatData.Resource, TRUE);

    __try {

        for (Entry = FatData.VcbList.Flink; Entry != &FatData.VcbList; Entry = Entry->Flink) {

            Vcb = CONTAINING_RECORD(Entry, FAT_VCB, VcbLinks);

            (VOID)ExAcquireResourceExclusiveLite(&Vcb->Resource, TRUE);

            /*
             * The first shutdown request (all NT versions) comes before the
             * registry hives and the paging file are flushed; on Windows 2000
             * and later the last-chance one comes after them. Those late
             * writes mark the volume dirty again (the boot volume of XP was
             * left dirty by every clean shutdown), so the last-chance pass
             * flushes and marks clean once more whatever was written since.
             */
            if ((Vcb->VcbState & VCB_STATE_MOUNTED) &&
                (!(Vcb->VcbState & VCB_STATE_SHUTDOWN) || Vcb->DirtyMarked)) {
                (VOID)FatFlushVolume(Vcb, TRUE);
                Vcb->VcbState |= VCB_STATE_SHUTDOWN;
            }

            FatRelease(&Vcb->Resource);
        }

    } __finally {

        FatRelease(&FatData.Resource);
    }

    return STATUS_SUCCESS;
}
