/*
 * rexksp.c - RetroExtender REXK.SYS: a SCSI port for miniports without
 *            hardware, on Windows NT 3.1
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * USB and other storage drivers of the Windows NT 4.0 time are SCSI miniports
 * that have no adapter: SCSIPORT.SYS gives their disk to the class drivers,
 * and when a device is plugged in they ask it to look at the bus again
 * (IOCTL_SCSI_RESCAN_BUS).  NT 3.1's SCSIPORT.SYS looks once, while it is
 * started, and does not know that request; USBMS.SYS of Inside Out Networks
 * then waits for the answer for ever (measured).  A miniport without an
 * interrupt routine gets this port instead (rexkx.c, sp_init):
 *   - \Device\ScsiPortN and \DosDevices\ScsiN:
 *   - one request at a time, given to the miniport when it says NextRequest
 *   - the bus is looked at when the miniport starts and when it asks for it
 *   - claim and release, inquiry data, capabilities, rescan; REQUEST SENSE
 *     after a check condition; the time limit of a request
 * Not here: memory, ports, DMA and interrupts of an adapter, pass-through,
 * tagged queues.  Such miniports go to the system's SCSIPORT.SYS.
 */
#include <ddk/ntddk.h>
#include <stdarg.h>

/* SCSI_REQUEST_BLOCK, as every Windows NT has it (40h bytes) */
typedef struct SRB {
    USHORT Length; UCHAR Function, SrbStatus, ScsiStatus, PathId, TargetId, Lun, QueueTag, QueueAction, CdbLength, SenseInfoBufferLength;
    ULONG SrbFlags, DataTransferLength, TimeOutValue; PVOID DataBuffer, SenseInfoBuffer; struct SRB *NextSrb; PVOID OriginalRequest, SrbExtension; ULONG InternalStatus; UCHAR Cdb[16];
} SRB;
#define F_EXECUTE 0
#define F_CLAIM 1
#define F_IO_CONTROL 2
#define F_RELEASE_QUEUE 4
#define F_RELEASE 6
#define F_SHUTDOWN 7
#define F_FLUSH 8
#define F_RESET_BUS 0x12
#define S_SUCCESS 1
#define S_ERROR 4
#define S_BUSY 5
#define S_BADFN 0x22
#define S_NODEV 8
#define S_TIMEOUT 9
#define S_SELTIMEOUT 0x0A
#define S_RESET 0x0E
#define S_OVERRUN 0x12
#define S_SENSE 0x80
#define FL_IN 0x40

#define MAXT 8
#define MAXL 8
typedef ULONG (NTAPI *MP_FIND)(PVOID, PVOID, PVOID, PCHAR, PULONG, PBOOLEAN);
typedef BOOLEAN (NTAPI *MP_INIT)(PVOID);
typedef BOOLEAN (NTAPI *MP_START)(PVOID, SRB *);
typedef BOOLEAN (NTAPI *MP_RESET)(PVOID, ULONG);
typedef VOID (NTAPI *MP_TIMER)(PVOID);
typedef struct REQ { LIST_ENTRY l; SRB *srb; PIRP irp; PKEVENT ev; PVOID data; UCHAR done; } REQ;
typedef struct { UCHAR there, claimed, inq[36]; } LUNIT;
typedef struct PORT {
    ULONG magic; PDEVICE_OBJECT dev; MP_START start; MP_RESET reset; MP_TIMER timer; ULONG srbext; UCHAR map, sense, targets, buses, ready, pumping, again;
    KSPIN_LOCK lock; LIST_ENTRY wait; REQ *cur; LONG left;                         /* left: seconds of the request at work */
    KDPC dpc; KTIMER tm; KDPC tmdpc; PVOID ext; LUNIT lu[MAXT][MAXL];
    ULONG caps[6]; REQ sreq, *orig; SRB ssrb;                                                 /* REQUEST SENSE for the request orig */
} PORT;
typedef struct { ULONG magic; PORT *p; ULONG pad[2]; } EXTHEAD;                /* before the miniport's own extension */
#define MAGIC 0x50534B52UL

static PVOID (*host)(const char *);
#define H(ret, name, args) static ret (NTAPI *f_##name) args
H(PVOID, ExAllocatePool, (POOL_TYPE, SIZE_T)); H(VOID, ExFreePool, (PVOID)); H(VOID, KeAcquireSpinLock, (PKSPIN_LOCK, PKIRQL)); H(VOID, KeReleaseSpinLock, (PKSPIN_LOCK, KIRQL));
H(VOID, KeInitializeSpinLock, (PKSPIN_LOCK)); H(VOID, KeInitializeDpc, (PRKDPC, PKDEFERRED_ROUTINE, PVOID)); H(BOOLEAN, KeInsertQueueDpc, (PRKDPC, PVOID, PVOID));
H(VOID, KeInitializeTimer, (PKTIMER)); H(BOOLEAN, KeSetTimer, (PKTIMER, LARGE_INTEGER, PKDPC)); H(BOOLEAN, KeCancelTimer, (PKTIMER));
H(VOID, KeInitializeEvent, (PRKEVENT, EVENT_TYPE, BOOLEAN)); H(LONG, KeSetEvent, (PRKEVENT, KPRIORITY, BOOLEAN)); H(NTSTATUS, KeWaitForSingleObject, (PVOID, KWAIT_REASON, KPROCESSOR_MODE, BOOLEAN, PLARGE_INTEGER));
H(VOID, KeRaiseIrql, (KIRQL, PKIRQL)); H(VOID, KeLowerIrql, (KIRQL)); H(KIRQL, KeGetCurrentIrql, (VOID));
H(NTSTATUS, IoCreateDevice, (PDRIVER_OBJECT, ULONG, PUNICODE_STRING, DEVICE_TYPE, ULONG, BOOLEAN, PDEVICE_OBJECT *)); H(VOID, IoDeleteDevice, (PDEVICE_OBJECT));
H(NTSTATUS, IoCreateSymbolicLink, (PUNICODE_STRING, PUNICODE_STRING)); H(NTSTATUS, IoDeleteSymbolicLink, (PUNICODE_STRING)); H(VOID, IoCompleteRequest, (PIRP, CCHAR));
H(NTSTATUS, IoInitializeTimer, (PDEVICE_OBJECT, PIO_TIMER_ROUTINE, PVOID)); H(VOID, IoStartTimer, (PDEVICE_OBJECT)); H(PVOID, MmMapLockedPages, (PMDL, KPROCESSOR_MODE));
H(PCONFIGURATION_INFORMATION, IoGetConfigurationInformation, (VOID));

static void zero(PVOID p, ULONG n) { PUCHAR b = (PUCHAR)p; while (n--) *b++ = 0; }
static void copy(PVOID d, const void *s, ULONG n) { PUCHAR b = (PUCHAR)d; const UCHAR *a = (const UCHAR *)s; while (n--) *b++ = *a++; }

int rksp_ready(PVOID (*h)(const char *))
{
    static int r = -1;
    if (r >= 0) return r;
    host = h; r = 1;
#define G(n) if ((*(PVOID *)&f_##n = h(#n)) == NULL) r = 0
    G(ExAllocatePool); G(ExFreePool); G(KeAcquireSpinLock); G(KeReleaseSpinLock); G(KeInitializeSpinLock); G(KeInitializeDpc); G(KeInsertQueueDpc); G(KeInitializeTimer); G(KeSetTimer); G(KeCancelTimer);
    G(KeInitializeEvent); G(KeSetEvent); G(KeWaitForSingleObject); G(KeRaiseIrql); G(KeLowerIrql); G(KeGetCurrentIrql); G(IoCreateDevice); G(IoDeleteDevice); G(IoCreateSymbolicLink); G(IoDeleteSymbolicLink);
    G(IoCompleteRequest); G(IoInitializeTimer); G(IoStartTimer); G(MmMapLockedPages); G(IoGetConfigurationInformation);
#undef G
    return r;
}
int rksp_ours(PVOID ext) { return ext && ((EXTHEAD *)ext - 1)->magic == MAGIC; }
static PORT *port_of(PVOID ext) { return ((EXTHEAD *)ext - 1)->p; }

/* ---- requests ---- */
static NTSTATUS status_of(UCHAR s)
{
    switch (s & 0x3F) {
        case S_SUCCESS: return STATUS_SUCCESS;
        case S_OVERRUN: return STATUS_BUFFER_OVERFLOW;
        case S_TIMEOUT: case 0x0B: return STATUS_IO_TIMEOUT;
        case S_NODEV: case S_SELTIMEOUT: case 0x11: case 0x20: case 0x21: case 0x10: return STATUS_DEVICE_DOES_NOT_EXIST;
        case S_BUSY: return STATUS_DEVICE_BUSY;
        case 6: case 0x22: return STATUS_INVALID_DEVICE_REQUEST;
        default: return STATUS_IO_DEVICE_ERROR;
    }
}
static VOID NTAPI port_dpc(PKDPC d, PVOID ctx, PVOID a, PVOID b);
static void finish(PORT *p, REQ *r)                              /* DISPATCH_LEVEL, no lock held */
{
    SRB *s = r->srb;
    s->DataBuffer = r->data; if (s->SrbExtension) { f_ExFreePool(s->SrbExtension); s->SrbExtension = NULL; }
    s->SrbStatus &= ~0x40;                                      /* (the queue never stands still here) */
    if (r->irp) {
        PIRP irp = r->irp;
        irp->IoStatus.Status = status_of(s->SrbStatus);
        irp->IoStatus.Information = (s->SrbStatus & 0x3F) == S_SUCCESS || (s->SrbStatus & 0x3F) == S_OVERRUN ? s->DataTransferLength : 0;
        f_ExFreePool(r); f_IoCompleteRequest(irp, IO_DISK_INCREMENT);
    } else f_KeSetEvent(r->ev, 0, FALSE);                       /* (r is the waiting thread's) */
    (void)p;
}
/* a request that is done (lock held).  A check condition whose sense data
 * somebody wants: REQUEST SENSE goes first, the request ends after it.
 * What to finish now, NULL: nothing yet */
static REQ *ended(PORT *p, REQ *r)
{
    SRB *s = r->srb, *q = &p->ssrb; UCHAR st = s->SrbStatus & 0x3F;
    if (r == &p->sreq) { r = p->orig; p->orig = NULL; if (st == S_SUCCESS || st == S_OVERRUN) r->srb->SrbStatus |= S_SENSE; return r; }
    if (st != S_ERROR || s->ScsiStatus != 2 || (s->SrbStatus & S_SENSE) || p->sense || !s->SenseInfoBuffer || !s->SenseInfoBufferLength || p->orig) return r;
    zero(q, sizeof *q); q->Length = sizeof *q; q->PathId = s->PathId; q->TargetId = s->TargetId; q->Lun = s->Lun; q->CdbLength = 6; q->SrbFlags = FL_IN | 8; q->TimeOutValue = 4;
    q->DataTransferLength = s->SenseInfoBufferLength; q->DataBuffer = s->SenseInfoBuffer; q->Cdb[0] = 3; q->Cdb[1] = (UCHAR)(s->Lun << 5); q->Cdb[4] = s->SenseInfoBufferLength;
    p->orig = r; p->sreq.srb = q; p->sreq.irp = NULL; p->sreq.done = 0; p->sreq.data = q->DataBuffer;
    p->sreq.l.Flink = p->wait.Flink; p->sreq.l.Blink = &p->wait; p->wait.Flink->Blink = &p->sreq.l; p->wait.Flink = &p->sreq.l;
    return NULL;
}
static void run(PORT *p)                                        /* DISPATCH_LEVEL: ends what is done, starts what waits */
{
    KIRQL o; REQ *r; int go;
    f_KeAcquireSpinLock(&p->lock, &o);
    if (p->pumping) { p->again = 1; f_KeReleaseSpinLock(&p->lock, o); return; }
    p->pumping = 1;
    do {
        p->again = 0; go = 0; r = p->cur;
        if (r && r->done) {
            p->cur = NULL; r = ended(p, r);
            f_KeReleaseSpinLock(&p->lock, o);
            if (r) finish(p, r);
            f_KeAcquireSpinLock(&p->lock, &o); go = 1;
        } else if (!r && p->ready && p->wait.Flink != &p->wait) {
            r = (REQ *)p->wait.Flink; p->wait.Flink = r->l.Flink; r->l.Flink->Blink = &p->wait;
            p->cur = r; p->ready = 0; p->left = r->srb->TimeOutValue ? (LONG)r->srb->TimeOutValue + 1 : 0;
            f_KeReleaseSpinLock(&p->lock, o);
            if (!p->start(p->ext, r->srb)) { f_KeAcquireSpinLock(&p->lock, &o); if (p->cur == r && !r->done) { r->srb->SrbStatus = S_BUSY; r->done = 1; p->ready = 1; } }
            else f_KeAcquireSpinLock(&p->lock, &o);
            go = 1;
        }
    } while (go || p->again);
    p->pumping = 0;
    f_KeReleaseSpinLock(&p->lock, o);
}
static VOID NTAPI port_dpc(PKDPC d, PVOID ctx, PVOID a, PVOID b) { (void)d; (void)a; (void)b; run((PORT *)ctx); }
static VOID NTAPI timer_dpc(PKDPC d, PVOID ctx, PVOID a, PVOID b)
{
    PORT *p = (PORT *)ctx; MP_TIMER t = p->timer; (void)d; (void)a; (void)b;
    p->timer = NULL; if (t) t(p->ext);
    run(p);
}
static VOID NTAPI tick(PDEVICE_OBJECT dev, PVOID ctx)           /* once a second */
{
    PORT *p = (PORT *)ctx; KIRQL o; int late = 0; (void)dev;
    f_KeAcquireSpinLock(&p->lock, &o);
    if (p->cur && !p->cur->done && p->left > 0 && --p->left == 0) late = 1;
    f_KeReleaseSpinLock(&p->lock, o);
    if (!late) return;
    if (p->reset) p->reset(p->ext, p->cur ? p->cur->srb->PathId : 0);
    f_KeAcquireSpinLock(&p->lock, &o);
    if (p->cur && !p->cur->done) { p->cur->srb->SrbStatus = S_TIMEOUT; p->cur->done = 1; }
    p->ready = 1;
    f_KeReleaseSpinLock(&p->lock, o);
    f_KeInsertQueueDpc(&p->dpc, NULL, NULL);
}
static void queue(PORT *p, REQ *r)
{
    KIRQL o; SRB *s = r->srb;
    r->done = 0; r->data = s->DataBuffer; s->OriginalRequest = r->irp; s->SrbStatus = 0; s->ScsiStatus = 0; s->SrbExtension = NULL;
    if (p->srbext && (s->SrbExtension = f_ExAllocatePool(NonPagedPool, p->srbext)) != NULL) zero(s->SrbExtension, p->srbext);
    if (r->irp && p->map && r->irp->MdlAddress && s->DataTransferLength) {     /* the buffer as the system sees it: the miniport runs in any process.  (Address 0 is one: the page writer's lists begin there) */
        PMDL m = r->irp->MdlAddress; PUCHAR va = (PUCHAR)m->StartVa + m->ByteOffset, sy = (PUCHAR)(m->MdlFlags & (MDL_MAPPED_TO_SYSTEM_VA | MDL_SOURCE_IS_NONPAGED_POOL) ? m->MappedSystemVa : f_MmMapLockedPages(m, KernelMode));
        if (sy) s->DataBuffer = sy + ((PUCHAR)s->DataBuffer - va);
    }
    f_KeAcquireSpinLock(&p->lock, &o);
    r->l.Flink = &p->wait; r->l.Blink = p->wait.Blink; p->wait.Blink->Flink = &r->l; p->wait.Blink = &r->l;
    f_KeReleaseSpinLock(&p->lock, o);
    f_KeRaiseIrql(DISPATCH_LEVEL, &o); run(p); f_KeLowerIrql(o);
}
/* one of our own requests, waited for (PASSIVE_LEVEL).  buf: nonpaged */
static UCHAR ask(PORT *p, UCHAR fn, int t, int lun, const UCHAR *cdb, int ncdb, PVOID buf, ULONG len, ULONG secs)
{
    struct { REQ r; SRB s; KEVENT e; } *q = f_ExAllocatePool(NonPagedPool, sizeof *q); UCHAR st;
    if (!q) return S_ERROR;
    zero(q, sizeof *q); f_KeInitializeEvent(&q->e, NotificationEvent, FALSE);
    q->r.srb = &q->s; q->r.ev = &q->e; q->s.Length = sizeof(SRB); q->s.Function = fn; q->s.TargetId = (UCHAR)t; q->s.Lun = (UCHAR)lun; q->s.CdbLength = (UCHAR)ncdb;
    if (ncdb) { copy(q->s.Cdb, cdb, (ULONG)ncdb); q->s.Cdb[1] |= (UCHAR)(lun << 5); } q->s.SrbFlags = FL_IN | 8 /* no disconnect */; q->s.DataTransferLength = len; q->s.DataBuffer = buf; q->s.TimeOutValue = secs;
    queue(p, &q->r);
    f_KeWaitForSingleObject(&q->e, Executive, KernelMode, FALSE, NULL);
    st = q->s.SrbStatus; if ((st & 0x3F) == S_ERROR && q->s.ScsiStatus == 0) st = S_ERROR;
    f_ExFreePool(q);
    return st;
}
static void scan(PORT *p)
{
    static const UCHAR inq[6] = { 0x12, 0, 0, 0, 36, 0 }; UCHAR *b = f_ExAllocatePool(NonPagedPool, 64); int t, l, i;
    if (!b) return;
    for (t = 0; t < p->targets; t++) for (l = 0; l < MAXL; l++) {
        UCHAR st = 0; int there;
        for (i = 0; i < 2; i++) { zero(b, 64); st = ask(p, F_EXECUTE, t, l, inq, 6, b, 36, 4) & 0x3F; if (st != S_BUSY && st != S_RESET) break; }
        there = (st == S_SUCCESS || st == S_OVERRUN) && !(b[0] >> 5);
        if (there) { copy(p->lu[t][l].inq, b, 36); p->lu[t][l].there = 1; }
        else { if (!p->lu[t][l].claimed) p->lu[t][l].there = 0; break; }
    }
    f_ExFreePool(b);
}

/* ---- what the class drivers ask ---- */
static NTSTATUS end(PIRP irp, NTSTATUS st, ULONG n) { irp->IoStatus.Status = st; irp->IoStatus.Information = n; f_IoCompleteRequest(irp, 0); return st; }
static NTSTATUS NTAPI d_open(PDEVICE_OBJECT dev, PIRP irp) { (void)dev; return end(irp, STATUS_SUCCESS, 0); }
static NTSTATUS NTAPI d_scsi(PDEVICE_OBJECT dev, PIRP irp)
{
    PORT *p = (PORT *)dev->DeviceExtension; SRB *s = *(SRB **)((PUCHAR)irp->Tail.Overlay.CurrentStackLocation + 4); LUNIT *u; REQ *r; KIRQL o; NTSTATUS st = STATUS_SUCCESS;
    if (!s) return end(irp, STATUS_INVALID_PARAMETER, 0);
    u = s->TargetId < MAXT && s->Lun < MAXL && !s->PathId ? &p->lu[s->TargetId][s->Lun] : NULL;
    switch (s->Function) {
        case F_CLAIM:
            f_KeAcquireSpinLock(&p->lock, &o);
            if (!u || !u->there) { s->SrbStatus = S_NODEV; st = STATUS_DEVICE_DOES_NOT_EXIST; }
            else if (u->claimed) { s->SrbStatus = S_BUSY; st = STATUS_DEVICE_BUSY; }
            else { u->claimed = 1; s->DataBuffer = dev; s->SrbStatus = S_SUCCESS; }
            f_KeReleaseSpinLock(&p->lock, o);
            return end(irp, st, 0);
        case F_RELEASE: if (u) u->claimed = 0; /* and */
        case F_RELEASE_QUEUE: case F_SHUTDOWN: case F_FLUSH: case 0x13: s->SrbStatus = S_SUCCESS; return end(irp, STATUS_SUCCESS, 0);
        case F_RESET_BUS: if (p->reset) p->reset(p->ext, s->PathId); s->SrbStatus = S_SUCCESS; return end(irp, STATUS_SUCCESS, 0);
        case F_EXECUTE: break;
        default: s->SrbStatus = S_BADFN; return end(irp, STATUS_INVALID_DEVICE_REQUEST, 0);
    }
    if (!u || !u->there) { s->SrbStatus = S_NODEV; return end(irp, STATUS_DEVICE_DOES_NOT_EXIST, 0); }
    r = f_ExAllocatePool(NonPagedPool, sizeof *r);
    if (!r) { s->SrbStatus = S_ERROR; return end(irp, STATUS_INSUFFICIENT_RESOURCES, 0); }
    zero(r, sizeof *r); r->srb = s; r->irp = irp;
    irp->Tail.Overlay.CurrentStackLocation->Control |= SL_PENDING_RETURNED;
    queue(p, r);
    return STATUS_PENDING;
}
static NTSTATUS NTAPI d_control(PDEVICE_OBJECT dev, PIRP irp)
{
    PORT *p = (PORT *)dev->DeviceExtension; PULONG sl = (PULONG)irp->Tail.Overlay.CurrentStackLocation; ULONG room = sl[1], code = sl[3]; PUCHAR b = (PUCHAR)irp->AssociatedIrp.SystemBuffer; int t, l, n = 0; ULONG at;
    switch (code) {
        case 0x4101C: scan(p); return end(irp, STATUS_SUCCESS, 0);                     /* IOCTL_SCSI_RESCAN_BUS */
        case 0x4100C:                                                                 /* IOCTL_SCSI_GET_INQUIRY_DATA */
            for (t = 0; t < MAXT; t++) for (l = 0; l < MAXL; l++) n += p->lu[t][l].there;
            if (!b || room < 12 + (ULONG)n * 48) return end(irp, STATUS_BUFFER_TOO_SMALL, 0);
            zero(b, 12 + (ULONG)n * 48); b[0] = 1; b[4] = (UCHAR)n; b[5] = 7; *(PULONG)(b + 8) = n ? 12 : 0; at = 12;
            for (t = 0; t < MAXT; t++) for (l = 0; l < MAXL; l++) if (p->lu[t][l].there) {
                PUCHAR e = b + at; e[1] = (UCHAR)t; e[2] = (UCHAR)l; e[3] = p->lu[t][l].claimed; *(PULONG)(e + 4) = 36; at += 48; *(PULONG)(e + 8) = --n ? at : 0; copy(e + 12, p->lu[t][l].inq, 36);
            }
            return end(irp, STATUS_SUCCESS, at);
        case 0x41010:                                                                 /* IOCTL_SCSI_GET_CAPABILITIES */
            /* (up to NT 4.0 the class drivers have room for a pointer to the structure, since 2000 for the structure) */
            p->caps[0] = 24; p->caps[1] = 0x10000; p->caps[2] = 17;
            if (b && room >= 4 && room < 24) { *(PULONG *)b = p->caps; return end(irp, STATUS_SUCCESS, 4); }
            if (!b || room < 24) return end(irp, STATUS_BUFFER_TOO_SMALL, 0);
            copy(b, p->caps, 24);
            return end(irp, STATUS_SUCCESS, 24);
        case 0x4D008:                                                                 /* IOCTL_SCSI_MINIPORT: SRB_IO_CONTROL (header length first, data length at 18h) */
            if (!b || sl[2] < 0x1C || *(PULONG)b != 0x1C || *(PULONG)(b + 0x18) > 0x100000 || (at = 0x1C + *(PULONG)(b + 0x18)) > (sl[2] > room ? sl[2] : room)) return end(irp, STATUS_INVALID_PARAMETER, 0);
            {
                ULONG secs = *(PULONG)(b + 0x0C); UCHAR st = ask(p, F_IO_CONTROL, 0, 0, NULL, 0, b, at, secs && secs < 600 ? secs : 10);
                return end(irp, status_of(st), (st & 0x3F) == S_SUCCESS ? (at < room ? at : room) : 0);
            }
        default: return end(irp, STATUS_INVALID_DEVICE_REQUEST, 0);
    }
}

/* ---- what the miniport calls ---- */
static void ustr(UNICODE_STRING *u, PWCHAR b, const char *s, int n) { int i = 0, k; for (; s[i]; i++) b[i] = (UCHAR)s[i]; if (n > 9) b[i++] = (WCHAR)('0' + n / 10); b[i++] = (WCHAR)('0' + n % 10); k = i; b[k] = 0; u->Buffer = b; u->Length = (USHORT)(k * 2); u->MaximumLength = (USHORT)(k * 2 + 2); }
ULONG rksp_init(PDRIVER_OBJECT drv, PULONG hw, PVOID ctx)
{
    WCHAR b1[40], b2[40]; UNICODE_STRING dn, ln; PDEVICE_OBJECT dev = NULL; PORT *p; EXTHEAD *h; ULONG cfg[0x20], st = 0, i; int n; BOOLEAN again = FALSE; PUCHAR hb = (PUCHAR)hw, cb = (PUCHAR)cfg; UCHAR arg[4];
    for (n = 0; n < 32; n++) {
        ustr(&dn, b1, "\\Device\\ScsiPort", n);
        st = (ULONG)f_IoCreateDevice(drv, sizeof(PORT) + sizeof(EXTHEAD) + hw[9] + 32, &dn, FILE_DEVICE_CONTROLLER, 0, FALSE, &dev);
        if (st != (ULONG)STATUS_OBJECT_NAME_COLLISION && st != (ULONG)STATUS_OBJECT_NAME_EXISTS) break;
    }
    if (!NT_SUCCESS((NTSTATUS)st) || n == 32) return st ? st : (ULONG)STATUS_NO_SUCH_DEVICE;
    p = (PORT *)dev->DeviceExtension; zero(p, sizeof(PORT) + sizeof(EXTHEAD) + hw[9] + 32); h = (EXTHEAD *)(((ULONG_PTR)(p + 1) + 15) & ~(ULONG_PTR)15);
    h->magic = MAGIC; h->p = p; p->ext = h + 1; p->magic = MAGIC; p->dev = dev; p->start = (MP_START)hw[3]; p->reset = (MP_RESET)hw[6]; p->srbext = hw[11]; p->map = hb[0x38]; p->sense = hb[0x3B]; p->ready = 1;
    p->wait.Flink = p->wait.Blink = &p->wait; f_KeInitializeSpinLock(&p->lock); f_KeInitializeDpc(&p->dpc, port_dpc, p); f_KeInitializeTimer(&p->tm); f_KeInitializeDpc(&p->tmdpc, timer_dpc, p);
    dev->Flags |= DO_DIRECT_IO; dev->AlignmentRequirement = 0;
    for (i = 0; i < 0x20; i++) cfg[i] = 0;                       /* PORT_CONFIGURATION_INFORMATION of NT 4.0 */
    cfg[0] = 0x7C; cfg[2] = hw[1]; cfg[6] = 0xFFFFFFFFUL; cfg[7] = 17; cfg[8] = 0xFFFFFFFFUL; cfg[27] = 0xFFFFFFFFUL; cb[0x40] = 1; for (i = 0x41; i < 0x49; i++) cb[i] = 0xFF;
    copy(cb + 0x51, hb + 0x38, 6); cb[0x59] = MAXT; arg[0] = 0;
    st = ((MP_FIND)hw[5])(p->ext, ctx, NULL, (PCHAR)arg, cfg, &again);
    if (st != 1 /* SP_RETURN_FOUND */) { f_IoDeleteDevice(dev); return (ULONG)STATUS_NO_SUCH_DEVICE; }
    p->targets = cb[0x59] && cb[0x59] < MAXT ? cb[0x59] : MAXT; p->buses = 1; p->map = cb[0x51];
    drv->MajorFunction[IRP_MJ_CREATE] = drv->MajorFunction[IRP_MJ_CLOSE] = d_open; drv->MajorFunction[IRP_MJ_DEVICE_CONTROL] = d_control; drv->MajorFunction[IRP_MJ_INTERNAL_DEVICE_CONTROL] = d_scsi;
    dev->Flags &= ~DO_DEVICE_INITIALIZING;
    if (hw[2] && !((MP_INIT)hw[2])(p->ext)) { f_IoDeleteDevice(dev); return (ULONG)STATUS_ADAPTER_HARDWARE_ERROR; }
    f_IoInitializeTimer(dev, tick, p); f_IoStartTimer(dev);
    ustr(&ln, b2, "\\DosDevices\\Scsi", n); for (i = ln.Length / 2; i; ) { b2[i] = ':'; b2[i + 1] = 0; ln.Length += 2; ln.MaximumLength += 2; break; }
    f_IoDeleteSymbolicLink(&ln); f_IoCreateSymbolicLink(&ln, &dn);
    f_IoGetConfigurationInformation()->ScsiPortCount++;
    scan(p);
    return STATUS_SUCCESS;
}
/* ScsiPortNotification; a: the argument words behind the extension */
void rksp_notify(ULONG type, PVOID ext, PULONG a)
{
    PORT *p = port_of(ext); KIRQL o; LARGE_INTEGER t; SRB *s;
    switch (type) {
        case 0:                                                /* RequestComplete */
            s = (SRB *)a[0];
            f_KeAcquireSpinLock(&p->lock, &o);
            if (p->cur && p->cur->srb == s) p->cur->done = 1;
            f_KeReleaseSpinLock(&p->lock, o); break;
        case 1: case 2: p->ready = 1; break;                   /* NextRequest, NextLuRequest */
        case 3: return;                                        /* ResetDetected */
        case 4: case 5: if (a[0]) ((MP_TIMER)a[0])(ext); return;      /* CallDisableInterrupts, CallEnableInterrupts: there are none */
        case 6:                                                /* RequestTimerCall: function, microseconds */
            f_KeCancelTimer(&p->tm); p->timer = a[1] ? (MP_TIMER)a[0] : NULL;
            if (a[1]) { t.QuadPart = -(LONGLONG)a[1] * 10; f_KeSetTimer(&p->tm, t, &p->tmdpc); }
            return;
        default: return;
    }
    if (p->pumping) p->again = 1;
    f_KeInsertQueueDpc(&p->dpc, NULL, NULL);
}
void rksp_complete(PVOID ext, UCHAR path, UCHAR target, UCHAR lun, UCHAR status)
{
    PORT *p = port_of(ext); KIRQL o; SRB *s;
    f_KeAcquireSpinLock(&p->lock, &o);
    if (p->cur && !p->cur->done) {
        s = p->cur->srb;
        if ((path == 0xFF || path == s->PathId) && (target == 0xFF || target == s->TargetId) && (lun == 0xFF || lun == s->Lun)) { s->SrbStatus = status; p->cur->done = 1; }
    }
    f_KeReleaseSpinLock(&p->lock, o);
    f_KeInsertQueueDpc(&p->dpc, NULL, NULL);
}
