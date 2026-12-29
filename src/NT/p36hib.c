/*
 * p36hib.c - PSE36NT: hibernation on Windows 2000 / XP (included by pse36nt.c with P36_2KXP).
 *
 * The memory above 4 GB is not in Windows' hibernation file, and it loses its contents while
 * the computer is off. So the driver keeps what X: holds in save files of its own and puts it
 * back at resume:
 *
 * - Every write to X: marks its 128 KB blocks (bitmap hb_w; hb_s: block saved and unchanged).
 * - A power device of its own, Root\PSE36NT\0000 (IoReportDetectedDevice at the first start,
 *   AddDevice later; the driver gives it the System class and clears "finish install", as there
 *   is no INF), receives the system power IRPs. If it is removed, hibernation is turned off. At IRP_MN_QUERY_POWER for hibernation, with every device
 *   still on, the driver
 *     1. starts the journal: from now on each write to X: is also copied into non-paged pool,
 *        which is memory below 4 GB and so goes into Windows' hibernation file;
 *     2. writes a new token to X: (reserved sector 9 of its FAT32 volume);
 *     3. makes the save files (PSE36HIB.000, .001, ... of up to 2 GB, in HiberPath, default
 *        %SystemRoot%) large enough, checking the free space; without enough the hibernation
 *        is refused (the IRP fails) and Hibernation says why;
 *     4. writes every written block that changed since it was last saved into its slot in the
 *        files, straight to the volume below the file system (sectors from
 *        FSCTL_GET_RETRIEVAL_POINTERS), and flushes the volume.
 * - At IRP_MN_SET_POWER for the working state, and at the first request to X: after a
 *   resume, the token is read back from X:. Still there: the memory kept its contents (stand
 *   by, or a hibernation that did not happen), the journal is dropped. Gone: requests to X:
 *   wait while a thread of the driver reads the blocks back from the files and replays the
 *   journal; then they run.
 * - A journal larger than HiberJournalMB (default 64) makes further writes to X: fail until
 *   the end of the transition; the memory manager keeps such pages in memory, which is saved.
 *
 * Not covered: a hibernation without the query first (critical battery), and a stand-by after
 * which the memory above 4 GB did not keep its contents (then requests to X: fail).
 */

static NTSTATUS NTAPI p36_rw(PDEVICE_OBJECT dev, PIRP irp);

#ifdef P36_2KXP
NTSTATUS NTAPI p_IoReportDetectedDevice(PDRIVER_OBJECT, INTERFACE_TYPE, ULONG, ULONG, PCM_RESOURCE_LIST,
                                        PIO_RESOURCE_REQUIREMENTS_LIST, BOOLEAN, PDEVICE_OBJECT *)
                                                                 __asm__("_IoReportDetectedDevice@32");
PDEVICE_OBJECT NTAPI p_IoAttachDeviceToDeviceStack(PDEVICE_OBJECT, PDEVICE_OBJECT)
                                                                 __asm__("_IoAttachDeviceToDeviceStack@8");
VOID     NTAPI p_IoDetachDevice(PDEVICE_OBJECT)                  __asm__("_IoDetachDevice@4");
VOID     NTAPI p_IoDeleteDevice(PDEVICE_OBJECT)                  __asm__("_IoDeleteDevice@4");
VOID     NTAPI p_PoStartNextPowerIrp(PIRP)                       __asm__("_PoStartNextPowerIrp@4");
NTSTATUS NTAPI p_PoCallDriver(PDEVICE_OBJECT, PIRP)              __asm__("_PoCallDriver@8");
NTSTATUS NTAPI p_ZwSetInformationFile(HANDLE, PIO_STATUS_BLOCK, PVOID, ULONG, FILE_INFORMATION_CLASS)
                                                                 __asm__("_ZwSetInformationFile@20");
NTSTATUS NTAPI p_ZwFsControlFile(HANDLE, HANDLE, PIO_APC_ROUTINE, PVOID, PIO_STATUS_BLOCK, ULONG, PVOID, ULONG,
                                 PVOID, ULONG)                   __asm__("_ZwFsControlFile@40");
PDEVICE_OBJECT NTAPI p_IoGetAttachedDeviceReference(PDEVICE_OBJECT) __asm__("_IoGetAttachedDeviceReference@4");
PVOID    NTAPI p_MmGetSystemRoutineAddress(PUNICODE_STRING)      __asm__("_MmGetSystemRoutineAddress@4");
VOID     NTAPI p_ExQueueWorkItem(PWORK_QUEUE_ITEM, WORK_QUEUE_TYPE) __asm__("_ExQueueWorkItem@8");
#else
/* NT 3.1 exports no ZwFsControlFile: the Nt entry, called from the driver's own system thread
   (previous mode kernel) */
NTSTATUS NTAPI p_ZwFsControlFile(HANDLE, HANDLE, PIO_APC_ROUTINE, PVOID, PIO_STATUS_BLOCK, ULONG, PVOID, ULONG,
                                 PVOID, ULONG)                   __asm__("_NtFsControlFile@40");
NTSTATUS NTAPI p_IoGetDeviceObjectPointer(PUNICODE_STRING, ACCESS_MASK, PFILE_OBJECT *, PDEVICE_OBJECT *)
                                                                 __asm__("_IoGetDeviceObjectPointer@16");
PDEVICE_OBJECT NTAPI p_IoGetRelatedDeviceObject(PFILE_OBJECT)    __asm__("_IoGetRelatedDeviceObject@4");
#endif
NTSTATUS NTAPI p_IoCallDriver(PDEVICE_OBJECT, PIRP)              __asm__("_IoCallDriver@8");
NTSTATUS NTAPI p_ZwCreateFile(PHANDLE, ACCESS_MASK, POBJECT_ATTRIBUTES, PIO_STATUS_BLOCK, PLARGE_INTEGER,
                              ULONG, ULONG, ULONG, ULONG, PVOID, ULONG) __asm__("_ZwCreateFile@44");
NTSTATUS NTAPI p_ZwQueryInformationFile(HANDLE, PIO_STATUS_BLOCK, PVOID, ULONG, FILE_INFORMATION_CLASS)
                                                                 __asm__("_ZwQueryInformationFile@20");
NTSTATUS NTAPI p_ZwQueryVolumeInformationFile(HANDLE, PIO_STATUS_BLOCK, PVOID, ULONG, FS_INFORMATION_CLASS)
                                                                 __asm__("_ZwQueryVolumeInformationFile@20");
NTSTATUS NTAPI p_ZwWriteFile(HANDLE, HANDLE, PIO_APC_ROUTINE, PVOID, PIO_STATUS_BLOCK, PVOID, ULONG,
                             PLARGE_INTEGER, PULONG)             __asm__("_ZwWriteFile@36");
NTSTATUS NTAPI p_ObReferenceObjectByHandle(HANDLE, ACCESS_MASK, POBJECT_TYPE, KPROCESSOR_MODE, PVOID *,
                                           POBJECT_HANDLE_INFORMATION) __asm__("_ObReferenceObjectByHandle@24");
VOID     NTAPI p_ObDereferenceObject(PVOID)                      __asm__("_ObDereferenceObject@4");
PIRP     NTAPI p_IoBuildSynchronousFsdRequest(ULONG, PDEVICE_OBJECT, PVOID, ULONG, PLARGE_INTEGER, PKEVENT,
                                              PIO_STATUS_BLOCK) __asm__("_IoBuildSynchronousFsdRequest@28");
VOID     NTAPI p_KeInitializeEvent(PRKEVENT, EVENT_TYPE, BOOLEAN) __asm__("_KeInitializeEvent@12");
LONG     NTAPI p_KeSetEvent(PRKEVENT, KPRIORITY, BOOLEAN)        __asm__("_KeSetEvent@12");
NTSTATUS NTAPI p_KeWaitForSingleObject(PVOID, KWAIT_REASON, KPROCESSOR_MODE, BOOLEAN, PLARGE_INTEGER)
                                                                 __asm__("_KeWaitForSingleObject@20");
NTSTATUS NTAPI p_PsCreateSystemThread(PHANDLE, ULONG, POBJECT_ATTRIBUTES, HANDLE, PCLIENT_ID, PKSTART_ROUTINE,
                                      PVOID)                     __asm__("_PsCreateSystemThread@28");

#ifdef P36_2KXP
#define HB_OBJK      OBJ_KERNEL_HANDLE
#else
#define HB_OBJK      0                       /* NT 3.x / 4.0 refuse OBJ_KERNEL_HANDLE; our handles are
                                                opened in the System process's thread anyway */
#endif
#define HB_FILEMAX   (2048ull << 20)        /* bytes per save file (FAT32 takes 4 GB - 1) */
#define HB_MAXF      512
#define HB_GROW      (256ull << 20)          /* files grow in steps of this */
#define HB_RESERVE   (64ull << 20)           /* left free on the volume */
#define HB_TOKOFF    (9 * 512)               /* token: reserved sector 9 of X:'s FAT32 volume */

#define HB_FSCTL_GET_RETRIEVAL_POINTERS 0x00090073u
typedef struct { LARGE_INTEGER StartingVcn; } HB_VCNIN;
typedef struct { ULONG ExtentCount; LARGE_INTEGER StartingVcn; struct { LARGE_INTEGER NextVcn, Lcn; } Extents[1]; } HB_RPB;
typedef struct { ULONGLONG vcn, lcn, n; } HB_RUN;           /* clusters [vcn, vcn+n) at lcn */
typedef struct { HANDLE h; ULONGLONG size, mk; ULONG nrun; HB_RUN *run; } HB_FILE;   /* mk: marked up to */
typedef struct HB_REC { struct HB_REC *next; ULONGLONG off; ULONG len; UCHAR data[4]; } HB_REC;

static ULONG      hb_on;                     /* hibernation supported (single volume, Hibernate != 0) */
static ULONG      hb_blk, hb_bsh, hb_nblk;   /* block size, its shift, blocks of X: */
static volatile ULONG *hb_w, *hb_s;          /* written / saved bitmaps */
static ULONG    **hb_slotc;                  /* slot + 1 per block, 0: none; in pieces of 1024 blocks
                                                (4 KB of non-paged memory each), made when first used:
                                                X: of 64 GB would take 2 MB of it at once, which NT
                                                3.x's small non-paged pool can ill spare */
#define HB_SLOT(b)   (hb_slotc[(b) >> 10] ? hb_slotc[(b) >> 10][(b) & 1023] : 0)
static ULONG      hb_nslot;
static volatile LONG hb_trans, hb_snap, hb_gate, hb_busy;
static UCHAR      hb_tok[16];
static volatile LONG hb_lk;
static HB_REC    *hb_jh, **hb_jt = &hb_jh;
static ULONG      hb_jbytes, hb_jcap, hb_jn, hb_jfail;
static LIST_ENTRY hb_q;
static HB_FILE    hb_f[HB_MAXF];
static ULONG      hb_nf;
static ULONGLONG  hb_cap;                    /* bytes of all save files */
static PDEVICE_OBJECT hb_vol;                /* top of the volume stack below the file system */
static LONGLONG   hb_base = -1;              /* volume byte offset of LCN 0 */
static ULONG      hb_cb, hb_csh;             /* bytes per cluster, its shift */
static WCHAR      hb_dir[160];               /* NT path of the folder, ending in '\' */
static UCHAR     *hb_buf;                    /* hb_blk bytes, non-paged */
static KEVENT     hb_kick;
#ifdef P36_2KXP
static PDEVICE_OBJECT hb_fdo, hb_low;        /* the power device */
#endif
static WCHAR      hb_parpath[200];           /* the service's Parameters key */
#ifndef P36_2KXP
static char       hb_why[160];               /* why X: cannot be saved: WPSLP3's hibernation is refused */
static char       hb_ready[260];
#endif

static void hb_lock(ULONG *fl)
{
    __asm__ __volatile__("pushfl; popl %0; cli" : "=r"(*fl) :: "memory");
    while (__sync_lock_test_and_set(&hb_lk, 1)) __asm__ __volatile__("pause");
}
static void hb_unlock(ULONG fl)
{
    __sync_lock_release(&hb_lk);
    __asm__ __volatile__("pushl %0; popfl" :: "r"(fl) : "memory", "cc");
}

static void hb_note2(const WCHAR *name, const char *s)
{
    OBJECT_ATTRIBUTES oa; UNICODE_STRING kn, vn; HANDLE h; WCHAR w[300]; ULONG i;
    for (i = 0; s[i] && i < 299; i++) w[i] = (WCHAR)(UCHAR)s[i];
    w[i] = 0;
    RtlInitUnicodeString(&kn, hb_parpath);
    InitializeObjectAttributes(&oa, &kn, OBJ_CASE_INSENSITIVE | HB_OBJK, NULL, NULL);
    if (p_ZwOpenKey(&h, KEY_SET_VALUE, &oa) < 0) return;
    RtlInitUnicodeString(&vn, name);
    p_ZwSetValueKey(h, &vn, 0, REG_SZ, w, (i + 1) * 2);
    p_ZwClose(h);
    p_DbgPrint("PSE36NT: %s\n", s);
}
/* Parameters\Hibernation: the state, then the last resume; HiberSave: the last save */
static void hb_note(const char *s) { hb_note2(L"Hibernation", s); }

static ULONG hb_secs(LARGE_INTEGER *t0)
{
    LARGE_INTEGER t; p_KeQuerySystemTime(&t);
    return (ULONG)((ULONGLONG)(t.QuadPart - t0->QuadPart) >> 7) / 78125;
}

/* ---------------------------------------------------------------- the request path ------ */
static void hb_mark(ULONGLONG off, ULONG len)            /* a write to X: */
{
    ULONG b = (ULONG)(off >> hb_bsh), e = (ULONG)((off + len - 1) >> hb_bsh);
    for (; b <= e && b < hb_nblk; b++) {
        __sync_fetch_and_or(&hb_w[b >> 5], 1u << (b & 31));
        __sync_fetch_and_and(&hb_s[b >> 5], ~(1u << (b & 31)));
    }
}

static int hb_tokok(void)
{
    UCHAR t[16]; ULONG i;
    disk_io(&g_disk[0], HB_TOKOFF, t, 16, 0);
    for (i = 0; i < 16; i++) if (t[i] != hb_tok[i]) return 0;
    return 1;
}

static void hb_jfree(void)
{
    HB_REC *r = hb_jh, *n; ULONG fl;
    hb_lock(&fl);
    hb_jh = 0; hb_jt = &hb_jh; hb_jbytes = 0; hb_jn = 0;
    hb_unlock(fl);
    for (; r; r = n) { n = r->next; p_ExFreePool(r); }
}

/* Called by p36_rw for X: before the transfer. 1: go on; 0: the IRP was queued (pending);
   -1: it was completed (failed). */
static int hb_request(PIRP irp, ULONGLONG off, ULONG len, UCHAR *buf, int write)
{
    ULONG fl;
    if (hb_busy) {
        irp->IoStatus.Status = STATUS_DEVICE_DATA_ERROR; irp->IoStatus.Information = 0;
        p_IoCompleteRequest(irp, IO_NO_INCREMENT);
        return -1;
    }
    if (!hb_trans) { if (write) hb_mark(off, len); return 1; }
    if (hb_gate || !hb_tokok()) {                       /* contents gone: wait for the restore */
        hb_lock(&fl);
        if (!hb_trans) { hb_unlock(fl); if (write) hb_mark(off, len); return 1; }
        IoMarkIrpPending(irp);
        InsertTailList(&hb_q, &irp->Tail.Overlay.ListEntry);
        hb_gate = 1;
        hb_unlock(fl);
        p_KeSetEvent(&hb_kick, 0, FALSE);
        return 0;
    }
#ifndef P36_2KXP
    /* NT 3.x / 4.0: a write waits in the queue until WPSLP3 is back - its page stays in the
       memory below 4 GB, which the image holds - instead of a copy in a journal: on a machine
       with little memory the journal took the non-paged memory WPSLP3 needs. A read of what a
       queued write covers waits behind it. */
    hb_lock(&fl);
    if (!hb_trans) { hb_unlock(fl); if (write) hb_mark(off, len); return 1; }
    if (!write) {
        LIST_ENTRY *e; int hit = 0;
        for (e = hb_q.Flink; e != &hb_q && !hit; e = e->Flink) {
            PIO_STACK_LOCATION s = IoGetCurrentIrpStackLocation(CONTAINING_RECORD(e, IRP, Tail.Overlay.ListEntry));
            ULONGLONG o = (ULONGLONG)s->Parameters.Write.ByteOffset.QuadPart;
            if (o < off + len && off < o + s->Parameters.Write.Length) hit = 1;
        }
        if (!hit) { hb_unlock(fl); return 1; }
    } else hb_jn++;
    IoMarkIrpPending(irp);
    InsertTailList(&hb_q, &irp->Tail.Overlay.ListEntry);
    hb_unlock(fl);
    (void)buf;
    return 0;
#endif
    if (write) {                                        /* journal */
        HB_REC *r = 0;
        if (hb_jbytes + len <= hb_jcap) r = p_ExAllocatePool(NonPagedPool, sizeof(HB_REC) + len);
        if (!r) {
            hb_jfail++;
            irp->IoStatus.Status = STATUS_DEVICE_BUSY; irp->IoStatus.Information = 0;
            p_IoCompleteRequest(irp, IO_NO_INCREMENT);
            return -1;
        }
        r->next = 0; r->off = off; r->len = len; m_copy(r->data, buf, len);
        hb_lock(&fl);
        *hb_jt = r; hb_jt = &r->next; hb_jbytes += len; hb_jn++;
        hb_unlock(fl);
        hb_mark(off, len);
    }
    return 1;
}

#ifndef P36_2KXP
/* the queued requests, in order, then the end of the transition; requests that come in
   meanwhile queue behind them */
static void hb_drain(void)
{
    for (;;) {
        ULONG fl; PIRP irp; PIO_STACK_LOCATION sp; P36_DISK *d; ULONGLONG off; ULONG len; UCHAR *buf;
        hb_lock(&fl);
        if (IsListEmpty(&hb_q)) { hb_trans = 0; hb_gate = 0; hb_unlock(fl); return; }
        irp = CONTAINING_RECORD(RemoveHeadList(&hb_q), IRP, Tail.Overlay.ListEntry);
        hb_unlock(fl);
        sp = IoGetCurrentIrpStackLocation(irp);
        d = ((P36_EXT *)sp->DeviceObject->DeviceExtension)->disk;
        off = (ULONGLONG)sp->Parameters.Read.ByteOffset.QuadPart; len = sp->Parameters.Read.Length;
        buf = (irp->MdlAddress->MdlFlags & (MDL_MAPPED_TO_SYSTEM_VA | MDL_SOURCE_IS_NONPAGED_POOL))
              ? irp->MdlAddress->MappedSystemVa : p_MmMapLockedPages(irp->MdlAddress, KernelMode);
        if (!buf) { done(irp, STATUS_INSUFFICIENT_RESOURCES, 0); continue; }
        if (hb_busy) { done(irp, STATUS_DEVICE_DATA_ERROR, 0); continue; }
        if (sp->MajorFunction == IRP_MJ_WRITE) hb_mark(off, len);
        disk_io(d, off, buf, len, sp->MajorFunction == IRP_MJ_WRITE);
        done(irp, STATUS_SUCCESS, len);
    }
}
#endif

/* ---------------------------------------------------------------- the save files -------- */
static NTSTATUS hb_volio(int write, ULONGLONG off, void *buf, ULONG len)
{
    KEVENT ev; IO_STATUS_BLOCK io; LARGE_INTEGER o; PIRP irp; NTSTATUS st;
    p_KeInitializeEvent(&ev, NotificationEvent, FALSE);
    o.QuadPart = (LONGLONG)off;
    irp = p_IoBuildSynchronousFsdRequest(write ? IRP_MJ_WRITE : IRP_MJ_READ, hb_vol, buf, len, &o, &ev, &io);
    if (!irp) return STATUS_INSUFFICIENT_RESOURCES;
    IoGetNextIrpStackLocation(irp)->Flags |= SL_OVERRIDE_VERIFY_VOLUME;
    st = p_IoCallDriver(hb_vol, irp);
    if (st == STATUS_PENDING) { p_KeWaitForSingleObject(&ev, Executive, KernelMode, FALSE, NULL); st = io.Status; }
    return st;
}

/* len bytes at byte pos of the save area, through the extents of the files */
static NTSTATUS hb_slotio(int write, ULONGLONG pos, UCHAR *buf, ULONG len)
{
    while (len) {
        ULONG f = (ULONG)(pos >> 31), i, n;               /* HB_FILEMAX = 2^31 */
        ULONGLONG fo = pos & (HB_FILEMAX - 1), vcn, end;
        HB_FILE *h;
        NTSTATUS st;
        if (f >= hb_nf) return STATUS_END_OF_FILE;
        h = &hb_f[f]; vcn = fo >> hb_csh;
        for (i = 0; i < h->nrun; i++) if (vcn >= h->run[i].vcn && vcn < h->run[i].vcn + h->run[i].n) break;
        if (i == h->nrun) return STATUS_END_OF_FILE;
        end = (h->run[i].vcn + h->run[i].n) << hb_csh;   /* file byte where this run ends */
        n = end - fo < len ? (ULONG)(end - fo) : len;
        st = hb_volio(write, (ULONGLONG)hb_base + ((h->run[i].lcn + (vcn - h->run[i].vcn)) << hb_csh) + (fo & (hb_cb - 1)), buf, n);
        if (st < 0) return st;
        pos += n; buf += n; len -= n;
    }
    return STATUS_SUCCESS;
}

static NTSTATUS hb_extents(HB_FILE *h)
{
    HB_VCNIN in; IO_STATUS_BLOCK io; NTSTATUS st;
    ULONG cap = 64, sz, i; HB_RPB *rp; ULONGLONG prev;
    if (h->run) { p_ExFreePool(h->run); h->run = 0; }
    h->nrun = 0;
    for (;;) {
        sz = sizeof(HB_RPB) + cap * 16;
        rp = p_ExAllocatePool(NonPagedPool, sz);
        if (!rp) return STATUS_INSUFFICIENT_RESOURCES;
        in.StartingVcn.QuadPart = 0;
        st = p_ZwFsControlFile(h->h, NULL, NULL, NULL, &io, HB_FSCTL_GET_RETRIEVAL_POINTERS, &in, sizeof(in), rp, sz);
        if (st == STATUS_BUFFER_OVERFLOW && cap < 65536) { p_ExFreePool(rp); cap *= 8; continue; }
        break;
    }
    if (st < 0) { p_ExFreePool(rp); return st; }
    h->run = p_ExAllocatePool(NonPagedPool, (rp->ExtentCount + 1) * sizeof(HB_RUN));
    if (!h->run) { p_ExFreePool(rp); return STATUS_INSUFFICIENT_RESOURCES; }
    prev = (ULONGLONG)rp->StartingVcn.QuadPart;
    for (i = 0; i < rp->ExtentCount; i++) {
        ULONGLONG nx = (ULONGLONG)rp->Extents[i].NextVcn.QuadPart;
        if (rp->Extents[i].Lcn.QuadPart == -1) { p_ExFreePool(rp); return STATUS_FILE_INVALID; }
        h->run[h->nrun].vcn = prev; h->run[h->nrun].lcn = (ULONGLONG)rp->Extents[i].Lcn.QuadPart;
        h->run[h->nrun].n = nx - prev; h->nrun++;
        prev = nx;
    }
    p_ExFreePool(rp);
    return STATUS_SUCCESS;
}

static void hb_name(WCHAR *p, ULONG i)
{
    ULONG n = 0;
    while (hb_dir[n]) { p[n] = hb_dir[n]; n++; }
    m_copy(p + n, L"PSE36HIB.000", 13 * 2);
    p[n + 9] = (WCHAR)(L'0' + i / 100); p[n + 10] = (WCHAR)(L'0' + i / 10 % 10); p[n + 11] = (WCHAR)(L'0' + i % 10);
}

static void hb_setvol(PFILE_OBJECT fo)
{
#ifdef P36_2KXP
    hb_vol = p_IoGetAttachedDeviceReference(fo->DeviceObject);
#else
    PDEVICE_OBJECT d = fo->DeviceObject;                /* the top of its stack (no export for it) */
    while (d->AttachedDevice) d = d->AttachedDevice;
    hb_vol = d;
#endif
}

/* The volume below the files, and where its clusters start: a marker written through the
   file system must read back at LCN * cluster size (NTFS) or at the data area (FAT). */
static NTSTATUS hb_volume(HB_FILE *h)
{
    PFILE_OBJECT fo; NTSTATUS st; IO_STATUS_BLOCK io; LARGE_INTEGER o;
    FILE_FS_SIZE_INFORMATION fs; ULONG i, k; LONGLONG cand[2];
    st = p_ObReferenceObjectByHandle(h->h, 0, NULL, KernelMode, (PVOID *)&fo, NULL);
    if (st < 0) return st;
    hb_setvol(fo);
    p_ObDereferenceObject(fo);
    st = p_ZwQueryVolumeInformationFile(h->h, &io, &fs, sizeof(fs), FileFsSizeInformation);
    if (st < 0) return st;
    hb_cb = fs.SectorsPerAllocationUnit * fs.BytesPerSector;
    for (hb_csh = 9; hb_csh < 24 && (1u << hb_csh) != hb_cb; hb_csh++) ;
    if ((1u << hb_csh) != hb_cb) return STATUS_INVALID_PARAMETER;
    /* candidates: 0 (NTFS); the FAT data area (FAT counts LCN 0 from cluster 2) */
    cand[0] = 0; cand[1] = -1;
    if (hb_volio(0, 0, hb_buf, 512) >= 0) {
        UCHAR *b = hb_buf; ULONG bps = *(USHORT *)(b + 11), rsv = *(USHORT *)(b + 14), nf = b[16];
        ULONG root = *(USHORT *)(b + 17), fsz = *(USHORT *)(b + 22) ? *(USHORT *)(b + 22) : *(ULONG *)(b + 36);
        if (bps >= 512 && nf && b[510] == 0x55 && !(b[3] == 'N' && b[4] == 'T' && b[5] == 'F' && b[6] == 'S'))
            cand[1] = (LONGLONG)(rsv + nf * fsz + (root * 32 + bps - 1) / bps) * bps;
    }
    m_zero(hb_buf, 512);
    m_copy(hb_buf, "PSE36HIB marker ", 16); m_copy(hb_buf + 16, hb_tok, 16);
    o.QuadPart = 0;
    st = p_ZwWriteFile(h->h, NULL, NULL, NULL, &io, hb_buf, 512, &o, NULL);
    if (st < 0) return st;
    st = hb_extents(h);
    if (st < 0 || !h->nrun) return st < 0 ? st : STATUS_FILE_INVALID;
    for (k = 0; k < 2; k++) {
        if (cand[k] < 0) continue;
        m_zero(hb_buf, 512);
        if (hb_volio(0, (ULONGLONG)cand[k] + (h->run[0].lcn << hb_csh), hb_buf, 512) < 0) continue;
        for (i = 0; i < 16 && hb_buf[i] == (UCHAR)"PSE36HIB marker "[i]; i++) ;
        if (i == 16) {
            for (i = 0; i < 16 && hb_buf[16 + i] == hb_tok[i]; i++) ;
            if (i == 16) { hb_base = cand[k]; return STATUS_SUCCESS; }
        }
    }
    return STATUS_DISK_CORRUPT_ERROR;
}

#ifndef P36_2KXP
/* The file system writes a grown file's directory entry and the FAT now, not later: NT 3.x
   exports no ZwFlushBuffersFile, so the flush goes to it as NtFlushBuffersFile sends it.
   WPSLP3 writes its image past the file system with the machine stopped, and an entry left
   in the cache would say the file is empty (NT 3.51's FASTFAT; CHKDSK then makes the clusters
   FOUND.000\FILE0000.CHK). */
static void hb_fflush(HANDLE fh)
{
    PFILE_OBJECT fo; PDEVICE_OBJECT d; KEVENT ev; IO_STATUS_BLOCK io; PIRP irp;
    if (p_ObReferenceObjectByHandle(fh, 0, NULL, KernelMode, (PVOID *)&fo, NULL) < 0) return;
    d = p_IoGetRelatedDeviceObject(fo);
    p_KeInitializeEvent(&ev, NotificationEvent, FALSE);
    irp = p_IoBuildSynchronousFsdRequest(IRP_MJ_FLUSH_BUFFERS, d, NULL, 0, NULL, &ev, &io);
    if (irp) {
        IoGetNextIrpStackLocation(irp)->FileObject = fo;
        if (p_IoCallDriver(d, irp) == STATUS_PENDING)
            p_KeWaitForSingleObject(&ev, Executive, KernelMode, FALSE, NULL);
    }
    p_ObDereferenceObject(fo);
}

/* NT 3.1 - 3.51 have no FSCTL_GET_RETRIEVAL_POINTERS: every sector of a save file gets a marker
   (written through the file system), and the volume is read raw until all are found, as
   WINPOWER's WPSLP3 does for \hiberfil.sys. Sector units then (hb_base 0, hb_csh 9). */
static int   hb_scanmode;
static ULONG hb_sess;
static NTSTATUS hb_markfile(HB_FILE *h, ULONG idx, ULONGLONG from, ULONGLONG to)
{
    IO_STATUS_BLOCK io; LARGE_INTEGER o; NTSTATUS st;
    while (from < to) {
        ULONG n = to - from < hb_blk ? (ULONG)(to - from) : hb_blk, i;
        for (i = 0; i < n; i += 512) {
            ULONG *q = (ULONG *)(hb_buf + i), sec = (ULONG)((from + i) >> 9);
            m_zero(q, 512);
            m_copy(q, "P36HIBMK", 8); q[2] = hb_sess; q[3] = idx; q[4] = sec; q[5] = ~sec;
        }
        o.QuadPart = (LONGLONG)from;
        st = p_ZwWriteFile(h->h, NULL, NULL, NULL, &io, hb_buf, n, &o, NULL);
        if (st < 0) return st;
        from += n;
        if (h->mk + n >= from) h->mk = from;
    }
    return STATUS_SUCCESS;
}
static NTSTATUS hb_scan(HB_FILE *h, ULONG idx)
{
    ULONG total = (ULONG)(h->size >> 9), found = 0, cap = 1024, i;
    ULONGLONG pos;
    HB_RUN *r;
    if (h->run) { p_ExFreePool(h->run); h->run = 0; }
    h->nrun = 0;
    r = p_ExAllocatePool(NonPagedPool, cap * sizeof(HB_RUN));
    if (!r) return STATUS_INSUFFICIENT_RESOURCES;
    for (pos = 0; found < total; pos += hb_blk) {
        if (hb_volio(0, pos, hb_buf, hb_blk) < 0) break;              /* the end of the volume */
        for (i = 0; i < hb_blk; i += 512) {
            ULONG *q = (ULONG *)(hb_buf + i), sec, lcn = (ULONG)((pos + i) >> 9);
            HB_RUN *l;
            if (q[0] != 0x48363350u || q[1] != 0x4B4D4249u || q[2] != hb_sess || q[3] != idx || q[5] != ~q[4]) continue;
            sec = q[4];
            if (sec >= total) continue;
            l = h->nrun ? &r[h->nrun - 1] : 0;
            if (l && l->vcn + l->n == sec && l->lcn + l->n == lcn) l->n++;
            else {
                if (h->nrun == cap) {
                    HB_RUN *nr = p_ExAllocatePool(NonPagedPool, cap * 2 * sizeof(HB_RUN));
                    if (!nr) { p_ExFreePool(r); return STATUS_INSUFFICIENT_RESOURCES; }
                    m_copy(nr, r, cap * sizeof(HB_RUN)); p_ExFreePool(r); r = nr; cap *= 2;
                }
                r[h->nrun].vcn = sec; r[h->nrun].lcn = lcn; r[h->nrun].n = 1; h->nrun++;
            }
            found++;
        }
    }
    if (found != total) { p_ExFreePool(r); h->nrun = 0; return STATUS_FILE_INVALID; }
    for (i = 1; i < h->nrun; i++) {                     /* file order */
        HB_RUN x = r[i]; ULONG j = i;
        while (j && r[j - 1].vcn > x.vcn) { r[j] = r[j - 1]; j--; }
        r[j] = x;
    }
    h->run = r;
    return STATUS_SUCCESS;
}
/* where the sectors of file idx are: FSCTL_GET_RETRIEVAL_POINTERS (NT 4.0), else the scan */
static NTSTATUS hb_map(HB_FILE *h, ULONG idx)
{
    if (!hb_scanmode) {
        PFILE_OBJECT fo;
        if (p_ObReferenceObjectByHandle(h->h, 0, NULL, KernelMode, (PVOID *)&fo, NULL) >= 0) {
            hb_setvol(fo); p_ObDereferenceObject(fo);
        }
        if (hb_extents(h) >= 0) {
            if (hb_base >= 0) return STATUS_SUCCESS;
            h->mk = 0;                                  /* hb_volume writes its own marker */
            if (hb_volume(h) >= 0) return STATUS_SUCCESS;
        }
        hb_scanmode = 1; hb_base = 0; hb_cb = 512; hb_csh = 9;
    }
    if (h->mk < h->size) {
        NTSTATUS st;
        h->mk = 0;
        st = hb_markfile(h, idx, 0, h->size);
        if (st < 0) return st;
    }
    return hb_scan(h, idx);
}
#endif

/* files large enough for need bytes; 0 or the reason. File i is full (HB_FILEMAX) before
   file i + 1 is used; files of an earlier start are reused with their size. */
static const char *hb_grow(ULONGLONG need)
{
    ULONGLONG target = (need + HB_GROW - 1) & ~(HB_GROW - 1);
    ULONG i;
    for (i = 0; i < HB_MAXF; i++) {
        HB_FILE *h = &hb_f[i];
        IO_STATUS_BLOCK io;
        if (hb_cap >= target && (i >= hb_nf || h->h)) return 0;
        if (!h->h) {                                    /* open or create */
            WCHAR p[200]; UNICODE_STRING us; OBJECT_ATTRIBUTES oa; NTSTATUS st;
            FILE_STANDARD_INFORMATION si;
            hb_name(p, i);
            RtlInitUnicodeString(&us, p);
            InitializeObjectAttributes(&oa, &us, OBJ_CASE_INSENSITIVE | HB_OBJK, NULL, NULL);
            st = p_ZwCreateFile(&h->h, GENERIC_READ | GENERIC_WRITE | SYNCHRONIZE, &oa, &io, NULL,
                                FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM, 0, FILE_OPEN_IF,
                                FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT |
                                FILE_NO_INTERMEDIATE_BUFFERING | FILE_WRITE_THROUGH, NULL, 0);
            if (st < 0) { h->h = 0; return "the save file cannot be created (HiberPath)"; }
            h->size = 0;
            if (p_ZwQueryInformationFile(h->h, &io, &si, sizeof(si), FileStandardInformation) >= 0) {
                ULONGLONG sz = (ULONGLONG)si.EndOfFile.QuadPart & ~(ULONGLONG)(HB_GROW - 1);
                h->size = sz > HB_FILEMAX ? HB_FILEMAX : sz;
            }
            if (hb_nf <= i) hb_nf = i + 1;
            h->mk = 0;
            if (h->size) {
                hb_cap += h->size;
#ifdef P36_2KXP
                if (hb_base < 0 && hb_volume(h) < 0) return "the save file's sectors cannot be found";
                if (hb_extents(h) < 0) return "the save file's sectors cannot be found";
#else
                if (hb_map(h, i) < 0) return "the save file's sectors cannot be found";
#endif
            }
        }
        if (h->size < HB_FILEMAX && hb_cap < target) {
            FILE_END_OF_FILE_INFORMATION eof; FILE_FS_SIZE_INFORMATION fs;
            ULONGLONG want = h->size + (target - hb_cap);
            if (want > HB_FILEMAX) want = HB_FILEMAX;
            if (p_ZwQueryVolumeInformationFile(h->h, &io, &fs, sizeof(fs), FileFsSizeInformation) >= 0) {
                ULONGLONG fr = (ULONGLONG)fs.AvailableAllocationUnits.QuadPart * fs.SectorsPerAllocationUnit * fs.BytesPerSector;
                if (fr < (want - h->size) + HB_RESERVE) return "not enough free space for the save files";
            }
#ifdef P36_2KXP
            eof.EndOfFile.QuadPart = (LONGLONG)want;
            if (p_ZwSetInformationFile(h->h, &io, &eof, sizeof(eof), FileEndOfFileInformation) < 0)
                return "not enough free space for the save files";
            hb_cap += want - h->size; h->size = want;
            if (hb_base < 0 && hb_volume(h) < 0) return "the save file's sectors cannot be found";
            if (hb_extents(h) < 0) return "the save file's sectors cannot be found";
#else
            (void)eof;                                  /* NT 3.1: no ZwSetInformationFile; written */
            if (hb_markfile(h, i, h->size, want) < 0) return "not enough free space for the save files";
            hb_cap += want - h->size; h->size = want;
            if (hb_map(h, i) < 0) return "the save file's sectors cannot be found";
            hb_fflush(h->h);
            {   /* closed and opened again: the file system writes the file's directory entry (its
                   size) at the close; a handle held from the start until shut-down left it out
                   (FATWIN on NT 3.x / 4.0), and the clusters were lost at the next start */
                WCHAR p[200]; UNICODE_STRING us; OBJECT_ATTRIBUTES oa;
                p_ZwClose(h->h); h->h = 0;
                hb_name(p, i);
                RtlInitUnicodeString(&us, p);
                InitializeObjectAttributes(&oa, &us, OBJ_CASE_INSENSITIVE | HB_OBJK, NULL, NULL);
                if (p_ZwCreateFile(&h->h, GENERIC_READ | GENERIC_WRITE | SYNCHRONIZE, &oa, &io, NULL, 0, 0, FILE_OPEN,
                                   FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT |
                                   FILE_NO_INTERMEDIATE_BUFFERING | FILE_WRITE_THROUGH, NULL, 0) < 0)
                    { h->h = 0; return "the save file cannot be opened again"; }
            }
#endif
        }
    }
    return hb_cap >= target ? 0 : "too many save files";
}

/* ---------------------------------------------------------------- hibernation ----------- */
static NTSTATUS hb_save(void)
{
    LARGE_INTEGER t0, now; ULONG b, need = 0, wrote = 0, i;
    const char *why; char m[200];
    p_KeQuerySystemTime(&t0);
    hb_snap = 0;
    hb_jfree(); hb_jfail = 0;
    hb_trans = 1;                                       /* journal from here on */
    /* a new token */
    {
        ULONG lo, hi; __asm__ __volatile__("rdtsc" : "=a"(lo), "=d"(hi));
        m_copy(hb_tok, "PSE36NT token   ", 8);
        *(ULONG *)(hb_tok + 8) = lo ^ t0.LowPart; *(ULONG *)(hb_tok + 12) = hi ^ t0.HighPart;
        disk_io(&g_disk[0], HB_TOKOFF, hb_tok, 16, 1);
        hb_mark(HB_TOKOFF, 16);
    }
    for (b = 0; b < hb_nblk; b++) if ((hb_w[b >> 5] >> (b & 31) & 1) && !HB_SLOT(b)) need++;
    why = hb_grow((ULONGLONG)(hb_nslot + need) * hb_blk);
    if (why) goto refuse;
    for (b = 0; b < hb_nblk; b++) {
        ULONG len;
        if (!(hb_w[b >> 5] >> (b & 31) & 1)) continue;
        if (!hb_slotc[b >> 10]) {
            hb_slotc[b >> 10] = p_ExAllocatePool(NonPagedPool, 4096);
            if (!hb_slotc[b >> 10]) { why = "no memory for the slot table"; goto refuse; }
            m_zero(hb_slotc[b >> 10], 4096);
        }
        if (!hb_slotc[b >> 10][b & 1023]) hb_slotc[b >> 10][b & 1023] = ++hb_nslot;
        if (hb_s[b >> 5] >> (b & 31) & 1) continue;    /* saved and unchanged */
        __sync_fetch_and_or(&hb_s[b >> 5], 1u << (b & 31));   /* before the copy: a write clears it */
        len = ((ULONGLONG)(b + 1) << hb_bsh) > g_disk[0].bytes ? (ULONG)(g_disk[0].bytes - ((ULONGLONG)b << hb_bsh)) : hb_blk;
        disk_io(&g_disk[0], ((ULONGLONG)b << hb_bsh), hb_buf, len, 0);
        if (hb_slotio(1, (ULONGLONG)(HB_SLOT(b) - 1) * hb_blk, hb_buf, (len + 511) & ~511u) < 0) {
            __sync_fetch_and_and(&hb_s[b >> 5], ~(1u << (b & 31)));
            why = "a write to the save files failed"; goto refuse;
        }
        wrote++;
    }
    {   /* the volume's write cache */
        KEVENT ev; IO_STATUS_BLOCK io; PIRP irp;
        p_KeInitializeEvent(&ev, NotificationEvent, FALSE);
        irp = p_IoBuildSynchronousFsdRequest(IRP_MJ_FLUSH_BUFFERS, hb_vol, NULL, 0, NULL, &ev, &io);
        if (irp && p_IoCallDriver(hb_vol, irp) == STATUS_PENDING)
            p_KeWaitForSingleObject(&ev, Executive, KernelMode, FALSE, NULL);
    }
    hb_snap = 1;
    p_KeQuerySystemTime(&now);
    m[0] = 0;
    m_scat(m, "saved: "); m_sdec(m, (ULONG)(((ULONGLONG)wrote << hb_bsh) >> 20)); m_scat(m, " MB written in ");
    m_sdec(m, hb_secs(&t0)); m_scat(m, " s; X: holds "); m_sdec(m, (ULONG)(((ULONGLONG)hb_nslot * hb_blk) >> 20));
    m_scat(m, " MB of data; save files ");
    m_sdec(m, (ULONG)(hb_cap >> 20)); m_scat(m, " MB in "); m_sdec(m, hb_nf); m_scat(m, " file(s)");
    hb_note2(L"HiberSave", m);
    (void)i;
    return STATUS_SUCCESS;
refuse:
#ifdef P36_2KXP
    hb_trans = 0;
#else
    hb_drain();
#endif
    hb_jfree();
    m[0] = 0; m_scat(m, "hibernation refused: "); m_scat(m, why); m_scat(m, " (needed ");
    m_sdec(m, (ULONG)(((ULONGLONG)(hb_nslot + need) * hb_blk) >> 20)); m_scat(m, " MB)");
    hb_note2(L"HiberSave", m);
#ifndef P36_2KXP
    hb_why[0] = 0; m_scat(hb_why, m + 21);              /* without "hibernation refused: " */
#endif
    return STATUS_UNSUCCESSFUL;
}

/* the restore thread: blocks back from the save files, then the journal, then the queue */
#ifdef P36_2KXP
static VOID NTAPI hb_hiberoff(PVOID ctx);
#else
static void hb_hook(void);
static PDRIVER_OBJECT hb_wpdrv;              /* WINPOWER's WPSLP3, once found */
static volatile LONG hb_req;                 /* 1: save now (for WPSLP3) */
static NTSTATUS   hb_reqst;
static KEVENT     hb_done;
#endif
static VOID NTAPI hb_thread(PVOID ctx)
{
    int first = 1;
    (void)ctx;
    for (;;) {
        LARGE_INTEGER t0; ULONG b, n = 0, fl, ok = 1; HB_REC *r; LIST_ENTRY q; char m[200];
#ifndef P36_2KXP
        /* NT 3.x / 4.0: look for WPSLP3 every 5 s until it is there; then save on request */
        (void)first;
        if (!hb_wpdrv) {
            LARGE_INTEGER to; to.QuadPart = -50000000LL;
            p_KeWaitForSingleObject(&hb_kick, Executive, KernelMode, FALSE, &to);
            hb_hook();
        } else
            p_KeWaitForSingleObject(&hb_kick, Executive, KernelMode, FALSE, NULL);
        if (hb_req) {
            hb_reqst = hb_save();
            hb_req = 0;
            p_KeSetEvent(&hb_done, 0, FALSE);
            continue;
        }
#else
        if (first) {
            /* the power device must be there within 90 s of the start, or nothing refuses
               (or saves X: for) a hibernation: then hibernation is turned off */
            LARGE_INTEGER to; NTSTATUS w;
            to.QuadPart = -900000000LL;
            w = p_KeWaitForSingleObject(&hb_kick, Executive, KernelMode, FALSE, &to);
            first = 0;
            if (!hb_fdo) hb_hiberoff((PVOID)1);
            if (!hb_on) return;
            if (w == STATUS_TIMEOUT) continue;
        } else
            p_KeWaitForSingleObject(&hb_kick, Executive, KernelMode, FALSE, NULL);
#endif
        if (!hb_gate) continue;
        p_KeQuerySystemTime(&t0);
        if (!hb_snap) ok = 0;
        for (b = 0; ok && b < hb_nblk; b++) {
            ULONG len;
            if (!(hb_w[b >> 5] >> (b & 31) & 1) || !HB_SLOT(b)) continue;
            len = ((ULONGLONG)(b + 1) << hb_bsh) > g_disk[0].bytes ? (ULONG)(g_disk[0].bytes - ((ULONGLONG)b << hb_bsh)) : hb_blk;
            if (hb_slotio(0, (ULONGLONG)(HB_SLOT(b) - 1) * hb_blk, hb_buf, (len + 511) & ~511u) < 0) { ok = 0; break; }
            disk_io(&g_disk[0], ((ULONGLONG)b << hb_bsh), hb_buf, len, 1);
            n++;
        }
        if (ok) for (r = hb_jh; r; r = r->next) disk_io(&g_disk[0], r->off, r->data, r->len, 1);
        m[0] = 0;
        if (ok) {
            m_scat(m, "resumed: "); m_sdec(m, (ULONG)(((ULONGLONG)n * hb_blk) >> 20));
#ifdef P36_2KXP
            m_scat(m, " MB restored and "); m_sdec(m, hb_jn); m_scat(m, " journal write(s) replayed in ");
#else
            m_scat(m, " MB restored, then "); m_sdec(m, hb_jn); m_scat(m, " queued write(s) carried out; in ");
#endif
            m_sdec(m, hb_secs(&t0)); m_scat(m, " s");
        } else m_scat(m, hb_snap ? "resume: reading the save files failed; X: is lost"
                                 : "resume: the memory above 4 GB lost its contents without a saved copy; X: is lost");
        hb_jfree();
#ifndef P36_2KXP
        hb_lock(&fl);
        if (!ok) hb_busy = 1;                           /* X: fails from now on */
        hb_gate = 0;
        hb_unlock(fl);
        hb_drain();
        (void)q;
        hb_note(m);
        continue;
#endif
        hb_lock(&fl);
        q = hb_q;
        if (IsListEmpty(&hb_q)) InitializeListHead(&q);
        else { q.Flink->Blink = &q; q.Blink->Flink = &q; }
        InitializeListHead(&hb_q);
        hb_trans = 0; hb_gate = 0;
        if (!ok) hb_busy = 1;                           /* X: fails from now on */
        hb_unlock(fl);
        while (!IsListEmpty(&q)) {
            PIRP irp = CONTAINING_RECORD(RemoveHeadList(&q), IRP, Tail.Overlay.ListEntry);
            if (ok) p36_rw(irp->Tail.Overlay.CurrentStackLocation->DeviceObject, irp);
            else { irp->IoStatus.Status = STATUS_DEVICE_DATA_ERROR; irp->IoStatus.Information = 0; p_IoCompleteRequest(irp, IO_NO_INCREMENT); }
        }
        hb_note(m);
    }
}

static void hb_wake(void)                               /* back in the working state */
{
    char m[120];
    if (!hb_trans || hb_gate) return;
    if (hb_tokok()) {
        ULONG n = hb_jn, f = hb_jfail;
#ifdef P36_2KXP
        hb_trans = 0; hb_jfree();
        m[0] = 0; m_scat(m, "resumed: the memory above 4 GB kept its contents (");
        m_sdec(m, n); m_scat(m, " journal write(s) dropped, "); m_sdec(m, f); m_scat(m, " refused)");
#else
        hb_drain();
        (void)f;
        m[0] = 0; m_scat(m, "back: the memory above 4 GB kept its contents (");
        m_sdec(m, n); m_scat(m, " queued write(s) carried out)");
#endif
        hb_note(m);
    } else {
        ULONG fl; hb_lock(&fl); hb_gate = 1; hb_unlock(fl);
        p_KeSetEvent(&hb_kick, 0, FALSE);
    }
}

#ifndef P36_2KXP
/* ---------------------------------------------------------------- WINPOWER's WPSLP3 ------ */
/* NT 3.x / 4.0 have no power management: WINPOWER's WPSLP3.SYS hibernates them, writing the
   memory below 4 GB to \hiberfil.sys (RLDR 1.1 resumes it). PSE36NT puts itself in front of
   WPSLP3's IRP_MJ_DEVICE_CONTROL: before a hibernation it saves X: (or refuses the hibernation
   with the reason, in WPSLP3's own result); after WPSLP3 returns - resumed, or the machine did
   not switch off - the token decides as on 2000 / XP. Stand-by and suspend keep the memory. */
#define WPS3_IOCTL_SLEEP 0x002224C4UL
#define WPS3_HIBERNATE   3
#define WPS3_E_FILE      6
static PDRIVER_DISPATCH hb_wpold;
static PFILE_OBJECT     hb_wpfo;

static NTSTATUS NTAPI hb_wpctl(PDEVICE_OBJECT dev, PIRP irp)
{
    PIO_STACK_LOCATION sp = IoGetCurrentIrpStackLocation(irp);
    ULONG *b = (ULONG *)irp->AssociatedIrp.SystemBuffer;
    NTSTATUS st;
    if (sp->MajorFunction != IRP_MJ_DEVICE_CONTROL || sp->Parameters.DeviceIoControl.IoControlCode != WPS3_IOCTL_SLEEP ||
        sp->Parameters.DeviceIoControl.InputBufferLength < 12 || sp->Parameters.DeviceIoControl.OutputBufferLength < 120 ||
        !b || b[0] != 1 || b[1] != WPS3_HIBERNATE)
        return hb_wpold(dev, irp);
    if (hb_on) {
        p_KeInitializeEvent(&hb_done, NotificationEvent, FALSE);
        hb_req = 1;
        p_KeSetEvent(&hb_kick, 0, FALSE);
        p_KeWaitForSingleObject(&hb_done, Executive, KernelMode, FALSE, NULL);
        st = hb_reqst;
    } else st = STATUS_UNSUCCESSFUL;
    if (st < 0) {                                       /* refused: WPSLP3's result, its layout */
        UCHAR *r = (UCHAR *)b; ULONG i, k;
        const char *why = hb_why;
        m_zero(r, 120);
        ((ULONG *)r)[0] = 1; ((ULONG *)r)[1] = WPS3_E_FILE;
        k = 24;
        for (i = 0; "PSE36NT: "[i]; i++) r[k++] = (UCHAR)"PSE36NT: "[i];
        for (i = 0; why[i] && k < 119; i++) r[k++] = (UCHAR)why[i];
        return done(irp, STATUS_SUCCESS, 120);
    }
    st = hb_wpold(dev, irp);                            /* back: resumed, or not switched off */
    hb_wake();
    return st;
}

static void hb_hook(void)
{
    UNICODE_STRING n; PFILE_OBJECT fo; PDEVICE_OBJECT d;
    RtlInitUnicodeString(&n, L"\\Device\\WpSleep3");
    if (p_IoGetDeviceObjectPointer(&n, FILE_READ_ATTRIBUTES, &fo, &d) < 0) return;
    hb_wpfo = fo;                                       /* kept: WPSLP3 stays while we point at it */
    hb_wpold = d->DriverObject->MajorFunction[IRP_MJ_DEVICE_CONTROL];
    __sync_lock_test_and_set((LONG *)&d->DriverObject->MajorFunction[IRP_MJ_DEVICE_CONTROL], (LONG)hb_wpctl);
    hb_wpdrv = d->DriverObject;
    if (hb_on) {
        m_scat(hb_ready, "; WINPOWER's WPSLP3 found: its hibernation saves X: first");
        hb_note(hb_ready);
    } else {
        char m[200]; m[0] = 0; m_scat(m, "WINPOWER's WPSLP3 found: its hibernation is refused (");
        m_scat(m, hb_why); m_scat(m, ")"); hb_note(m);
    }
}
#else
/* ---------------------------------------------------------------- the power device ------ */
#define HB_ENUMKEY L"\\Registry\\Machine\\System\\CurrentControlSet\\Enum\\Root\\PSE36NT\\0000"

/* Our devnode has no INF: give it a class and a name and clear "finish install", so Windows
   does not offer the Found New Hardware wizard for it at every start */
static void hb_devkey(void)
{
    static const struct { const WCHAR *n, *v; } sz[] = {
        { L"DeviceDesc", L"PSE36NT hibernation helper" }, { L"Mfg", L"ages2001" },
        { L"Class", L"System" }, { L"ClassGUID", L"{4D36E97D-E325-11CE-BFC1-08002BE10318}" } };
    OBJECT_ATTRIBUTES oa; UNICODE_STRING kn, vn; HANDLE h; ULONG i, n, cf = 0;
    RtlInitUnicodeString(&kn, HB_ENUMKEY);
    InitializeObjectAttributes(&oa, &kn, OBJ_CASE_INSENSITIVE | HB_OBJK, NULL, NULL);
    if (p_ZwOpenKey(&h, KEY_READ | KEY_SET_VALUE, &oa) < 0) return;
    for (i = 0; i < sizeof(sz) / sizeof(sz[0]); i++) {
        for (n = 0; sz[i].v[n]; n++) ;
        RtlInitUnicodeString(&vn, sz[i].n);
        p_ZwSetValueKey(h, &vn, 0, REG_SZ, (PVOID)sz[i].v, (n + 1) * 2);
    }
    {
        UCHAR b[sizeof(KEY_VALUE_PARTIAL_INFORMATION) + 8]; ULONG got;
        KEY_VALUE_PARTIAL_INFORMATION *pi = (KEY_VALUE_PARTIAL_INFORMATION *)b;
        RtlInitUnicodeString(&vn, L"ConfigFlags");
        if (p_ZwQueryValueKey(h, &vn, KeyValuePartialInformation, pi, sizeof(b), &got) >= 0 && pi->DataLength == 4)
            cf = *(ULONG *)pi->Data;
        cf &= ~0x460u;                                  /* REINSTALL, FAILEDINSTALL, FINISH_INSTALL */
        p_ZwSetValueKey(h, &vn, 0, REG_DWORD, &cf, 4);
    }
    p_ZwClose(h);
}

/* The device was removed (PSE36UNI, or someone in Device Manager): nothing vetoes a hibernation
   now, and X: would come back empty, so turn hibernation off (as powercfg /hibernate off) */
static WORK_QUEUE_ITEM hb_wi;
static VOID NTAPI hb_hiberoff(PVOID ctx)
{
    typedef NTSTATUS (NTAPI *PI)(ULONG, PVOID, ULONG, PVOID, ULONG);
    UNICODE_STRING fn; PI pi; BOOLEAN off = FALSE;
    RtlInitUnicodeString(&fn, L"ZwPowerInformation");
    pi = (PI)p_MmGetSystemRoutineAddress(&fn);
    if (pi && pi(10 /* SystemReserveHiberFile */, &off, sizeof(off), NULL, 0) >= 0)
        hb_note(ctx ? "off: the helper device Root\\PSE36NT\\0000 did not start, so hibernation has been turned off"
                    : "off: the helper device was removed, so hibernation has been turned off until the restart");
    else
        hb_note(ctx ? "off: the helper device Root\\PSE36NT\\0000 did not start; turn hibernation off, X: is not saved"
                    : "off: the helper device was removed; turn hibernation off, X: is not saved until the restart");
}

static NTSTATUS NTAPI hb_add(PDRIVER_OBJECT drv, PDEVICE_OBJECT pdo)
{
    PDEVICE_OBJECT d; NTSTATUS st;
    if (hb_fdo) return STATUS_SUCCESS;
    st = p_IoCreateDevice(drv, 0, NULL, FILE_DEVICE_UNKNOWN, 0, FALSE, &d);
    if (st < 0) return st;
    hb_low = p_IoAttachDeviceToDeviceStack(d, pdo);
    if (!hb_low) { p_IoDeleteDevice(d); return STATUS_NO_SUCH_DEVICE; }
    d->Flags |= DO_POWER_PAGABLE;
    d->Flags &= ~DO_DEVICE_INITIALIZING;
    hb_fdo = d;
    return STATUS_SUCCESS;
}

static NTSTATUS hb_pass(PIRP irp)
{
    IoSkipCurrentIrpStackLocation(irp);
    return p_IoCallDriver(hb_low, irp);
}

/* IRP_MJ_PNP for the power device; 0: not ours */
static int hb_pnp(PDEVICE_OBJECT dev, PIRP irp, NTSTATUS *ret)
{
    PIO_STACK_LOCATION sp = IoGetCurrentIrpStackLocation(irp);
    if (!dev || dev != hb_fdo) return 0;
    switch (sp->MinorFunction) {
    case IRP_MN_START_DEVICE: case IRP_MN_QUERY_STOP_DEVICE: case IRP_MN_CANCEL_STOP_DEVICE:
    case IRP_MN_STOP_DEVICE: case IRP_MN_CANCEL_REMOVE_DEVICE: case IRP_MN_SURPRISE_REMOVAL:
        irp->IoStatus.Status = STATUS_SUCCESS;
        break;
    case IRP_MN_QUERY_REMOVE_DEVICE:                    /* PSE36UNI removes it (and turns hibernation off) */
        irp->IoStatus.Status = STATUS_SUCCESS;
        break;
    case IRP_MN_QUERY_PNP_DEVICE_STATE:
        irp->IoStatus.Information |= PNP_DEVICE_DONT_DISPLAY_IN_UI;
        irp->IoStatus.Status = STATUS_SUCCESS;
        break;
    case IRP_MN_REMOVE_DEVICE: {
        PDEVICE_OBJECT low = hb_low;
        irp->IoStatus.Status = STATUS_SUCCESS;
        *ret = hb_pass(irp);
        p_IoDetachDevice(low); p_IoDeleteDevice(dev);
        hb_fdo = 0; hb_low = 0;
        ExInitializeWorkItem(&hb_wi, hb_hiberoff, NULL);
        p_ExQueueWorkItem(&hb_wi, DelayedWorkQueue);
        return 1;
    }
    }
    *ret = hb_pass(irp);
    return 1;
}

static NTSTATUS NTAPI hb_power(PDEVICE_OBJECT dev, PIRP irp)
{
    PIO_STACK_LOCATION sp = IoGetCurrentIrpStackLocation(irp);
    if (dev != hb_fdo || !hb_fdo) {                     /* X: itself: nothing to do */
        p_PoStartNextPowerIrp(irp);
        return done(irp, STATUS_SUCCESS, 0);
    }
    if (sp->Parameters.Power.Type == SystemPowerState) {
        SYSTEM_POWER_STATE s = sp->Parameters.Power.State.SystemState;
        if (sp->MinorFunction == IRP_MN_QUERY_POWER && s == PowerSystemHibernate) {
            NTSTATUS st = hb_on ? hb_save() : STATUS_UNSUCCESSFUL;
            if (!hb_on) hb_note2(L"HiberSave", "hibernation refused: not supported in this mode (Hibernate = 0, or FAT16 disks)");
            if (st < 0) {
                p_PoStartNextPowerIrp(irp);
                return done(irp, st, 0);
            }
        } else if (sp->MinorFunction == IRP_MN_SET_POWER && s == PowerSystemWorking && hb_on) {
            hb_wake();
        }
    }
    p_PoStartNextPowerIrp(irp);
    IoSkipCurrentIrpStackLocation(irp);
    return p_PoCallDriver(hb_low, irp);
}

#endif

/* at the start, after X: exists; single: the single-volume mode */
static void hb_init(PDRIVER_OBJECT drv, PUNICODE_STRING regpath, int single, ULONGLONG meta)
{
    ULONG i, n;
    HANDLE th;
#ifdef P36_2KXP
    drv->DriverExtension->AddDevice = hb_add;
    drv->MajorFunction[IRP_MJ_POWER] = hb_power;
#endif
    n = regpath->Length / 2;
    if (n > 180) n = 180;
    for (i = 0; i < n; i++) hb_parpath[i] = regpath->Buffer[i];
    m_copy(hb_parpath + n, L"\\Parameters", 12 * 2);
#ifdef P36_2KXP
    {   /* our root device: reported once; when it exists (Enum\Root\PSE36NT\0000) the PnP
           manager calls hb_add for it after DriverEntry */
        OBJECT_ATTRIBUTES oa; UNICODE_STRING kn; HANDLE h;
        RtlInitUnicodeString(&kn, HB_ENUMKEY);
        InitializeObjectAttributes(&oa, &kn, OBJ_CASE_INSENSITIVE | HB_OBJK, NULL, NULL);
        if (p_ZwOpenKey(&h, KEY_READ, &oa) >= 0) p_ZwClose(h);
        else {
            PDEVICE_OBJECT pdo = NULL;
            if (p_IoReportDetectedDevice(drv, InterfaceTypeUndefined, (ULONG)-1, (ULONG)-1, NULL, NULL, FALSE, &pdo) >= 0)
                hb_add(drv, pdo);
        }
        hb_devkey();
    }
#endif
    p_KeInitializeEvent(&hb_kick, SynchronizationEvent, FALSE);
    if (!single || !reg_dword(L"Hibernate", 1)) {
        hb_note(single ? "not supported: Hibernate = 0 (hibernation is refused)"
                       : "not supported with FAT16 disks (hibernation is refused)");
#ifndef P36_2KXP
        m_scat(hb_why, single ? "Hibernate = 0" : "not supported with FAT16 disks");
#endif
        if (p_PsCreateSystemThread(&th, 0, NULL, NULL, NULL, hb_thread, NULL) >= 0) p_ZwClose(th);
        return;
    }
    hb_bsh = 17;                                        /* 128 KB, at most 2^20 blocks */
    while ((g_disk[0].bytes >> hb_bsh) > (1u << 20)) hb_bsh++;
    hb_blk = 1u << hb_bsh;
    hb_nblk = (ULONG)((g_disk[0].bytes + hb_blk - 1) >> hb_bsh);
    hb_w = p_ExAllocatePool(NonPagedPool, (hb_nblk + 31) / 32 * 4);
    hb_s = p_ExAllocatePool(NonPagedPool, (hb_nblk + 31) / 32 * 4);
    hb_slotc = p_ExAllocatePool(NonPagedPool, ((hb_nblk >> 10) + 1) * sizeof(ULONG *));
    hb_buf = p_ExAllocatePool(NonPagedPool, hb_blk);
    if (!hb_w || !hb_s || !hb_slotc || !hb_buf) {
        hb_note("not supported: no memory for the tables");
#ifndef P36_2KXP
        m_scat(hb_why, "no memory for its tables");
        if (p_PsCreateSystemThread(&th, 0, NULL, NULL, NULL, hb_thread, NULL) >= 0) p_ZwClose(th);
#endif
        return;
    }
    m_zero((void *)hb_w, (hb_nblk + 31) / 32 * 4); m_zero((void *)hb_s, (hb_nblk + 31) / 32 * 4);
    m_zero(hb_slotc, ((hb_nblk >> 10) + 1) * sizeof(ULONG *));
    hb_jcap = reg_dword(L"HiberJournalMB", 64) << 20;
    InitializeListHead(&hb_q);
    {   /* HiberPath: "D:\dir\" or an NT path; default \SystemRoot\ */
        UNICODE_STRING vn; ULONG got; UCHAR kb[sizeof(KEY_VALUE_PARTIAL_INFORMATION) + 300];
        KEY_VALUE_PARTIAL_INFORMATION *pi = (KEY_VALUE_PARTIAL_INFORMATION *)kb;
        WCHAR *d = hb_dir; const WCHAR *s;
        m_copy(hb_dir, L"\\SystemRoot\\", 13 * 2);
        RtlInitUnicodeString(&vn, L"HiberPath");
        if (g_par && p_ZwQueryValueKey(g_par, &vn, KeyValuePartialInformation, pi, sizeof(kb) - 2, &got) >= 0 &&
            (pi->Type == REG_SZ || pi->Type == REG_EXPAND_SZ) && pi->DataLength >= 6) {
            s = (const WCHAR *)pi->Data; n = pi->DataLength / 2;
            ((WCHAR *)pi->Data)[n < 140 ? n : 140] = 0;
#ifdef P36_2KXP
            if (s[1] == L':') { m_copy(d, L"\\??\\", 8); d += 4; }
#else
            if (s[1] == L':') { m_copy(d, L"\\DosDevices\\", 24); d += 12; }   /* NT 3.x: no \?? */
#endif
            while (*s && d < hb_dir + 150) *d++ = *s++;
            if (d[-1] != L'\\') *d++ = L'\\';
            *d = 0;
        }
    }
    hb_mark(0, (ULONG)meta);                            /* the format's metadata */
    {
        ULONG lo, hi; __asm__ __volatile__("rdtsc" : "=a"(lo), "=d"(hi));
        m_copy(hb_tok, "PSE36NT token   ", 8); *(ULONG *)(hb_tok + 8) = lo; *(ULONG *)(hb_tok + 12) = hi;
        disk_io(&g_disk[0], HB_TOKOFF, hb_tok, 16, 1);
#ifndef P36_2KXP
        hb_sess = lo ^ hi ^ 0x50333648u;
#endif
    }
    if (p_PsCreateSystemThread(&th, 0, NULL, NULL, NULL, hb_thread, NULL) < 0) { hb_note("not supported: no thread"); return; }
    p_ZwClose(th);
    hb_on = 1;
    {
        char m[260]; ULONG k = 0;
        m[0] = 0; m_scat(m, "ready: save files PSE36HIB.* in ");
        while (m[k]) k++;
        for (i = 0; hb_dir[i] && k < 250; i++) m[k++] = (char)hb_dir[i];
        m[k] = 0;
        m_scat(m, " are made or grown at a hibernation (blocks of "); m_sdec(m, hb_blk >> 10); m_scat(m, " KB)");
#ifndef P36_2KXP
        m_scat(hb_ready, m);
        m_scat(m, "; waiting for WINPOWER's WPSLP3");
#endif
        hb_note(m);
    }
#ifndef P36_2KXP
    p_KeInitializeEvent(&hb_done, NotificationEvent, FALSE);
#endif
}
