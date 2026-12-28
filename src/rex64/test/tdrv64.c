/* RetroExtender - REX64: TDRV64.SYS, an x64 driver for the test of the driver host   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
   Every request answers in 64-bit words; what must fault is tried with __try, the code of the exception is the answer. */
#include <ddk/ntddk.h>
#define IOC(n, m) CTL_CODE(0x8123, 0x900 + (n), m, FILE_ANY_ACCESS)
typedef unsigned long long u64; typedef unsigned int u32;
static KEVENT ev; static KDPC dpc; static KTIMER tm; static KDPC tdpc; static PIRP waiting; static volatile LONG opens;
static u64 rmsr(u32 n) { u32 a, d; __asm__ __volatile__("rdmsr" : "=a"(a), "=d"(d) : "c"(n)); return (u64)d << 32 | a; }
static void wmsr(u32 n, u64 v) { __asm__ __volatile__("wrmsr" : : "a"((u32)v), "d"((u32)(v >> 32)), "c"(n)); }
static u32 ind(u32 p) { u32 v; __asm__ __volatile__("inl %w1,%0" : "=a"(v) : "d"(p)); return v; }
static void outd(u32 p, u32 v) { __asm__ __volatile__("outl %0,%w1" : : "a"(v), "d"(p)); }
static void try_msr(u64 *r) { __try { wmsr(0xC0000082, 0x1234); *r = 1; } __except (EXCEPTION_EXECUTE_HANDLER) { *r = (u32)GetExceptionCode(); } }
static __attribute__((noinline)) void poke(volatile UCHAR *p) { p[16] = 1; }
static void try_ram(volatile UCHAR *p, u64 *r) { __try { poke(p); *r = 1; } __except (EXCEPTION_EXECUTE_HANDLER) { *r = (u32)GetExceptionCode(); } }
static __attribute__((noinline)) void dpc_body(u64 *c) { *c = 0x1000 + KeGetCurrentIrql(); KeSetEvent(&ev, 0, FALSE); }
static VOID NTAPI on_dpc(PKDPC d, PVOID c, PVOID a, PVOID b) { dpc_body(c); }
static __attribute__((noinline)) void o43(u32 v) { __asm__ __volatile__("outb %b0,%w1" : : "a"(v), "d"(0x43)); }
static void try_43(u32 v, u64 *r) { __try { o43(v); *r = 1; } __except (EXCEPTION_EXECUTE_HANDLER) { *r = (u32)GetExceptionCode(); } }
/* addresses of the program that stand inside a request: a block, single accesses, an MDL */
static u64 inside(u64 *b)
{
    UCHAR *p = (UCHAR*)b[0], *q = (UCHAR*)b[1]; u32 n = (u32)b[2], k; u64 r = 0; __try {
        ProbeForRead(p, n, 1); ProbeForWrite(q, n, 1); RtlCopyMemory(q, p, n); for (k = 0; k < 64; k++) q[k] ^= 0x33; *(u32*)(q + 64) += 5; r = MmIsAddressValid(p);
        { PMDL m = IoAllocateMdl(q + 100, 16, FALSE, FALSE, 0); u32 *a; MmProbeAndLockPages(m, UserMode, IoModifyAccess); a = MmGetSystemAddressForMdlSafe(m, NormalPagePriority); a[0] = 0x11223344; r |= (u64)a[1] << 32; MmUnlockPages(m); IoFreeMdl(m); }
    } __except (EXCEPTION_EXECUTE_HANDLER) { r = (u32)GetExceptionCode(); } return r;
}
static VOID NTAPI on_timer(PKDPC d, PVOID c, PVOID a, PVOID b) { PIRP i = InterlockedExchangePointer((void**)&waiting, 0); if (i) { *(u64*)i->AssociatedIrp.SystemBuffer = 0x7E57; i->IoStatus.Status = 0; i->IoStatus.Information = 8; IoCompleteRequest(i, 0); } }
static NTSTATUS NTAPI open(PDEVICE_OBJECT d, PIRP i) { PIO_STACK_LOCATION s = IoGetCurrentIrpStackLocation(i); if (s->MajorFunction == IRP_MJ_CREATE) InterlockedIncrement(&opens); else if (s->MajorFunction == IRP_MJ_CLOSE) InterlockedDecrement(&opens); i->IoStatus.Status = 0; i->IoStatus.Information = 0; IoCompleteRequest(i, 0); return 0; }
static NTSTATUS neither(PIO_STACK_LOCATION s, PIRP i, u32 in, u32 out)
{
    NTSTATUS st = 0; u32 k; __try { ProbeForRead(s->Parameters.DeviceIoControl.Type3InputBuffer, in, 1); ProbeForWrite(i->UserBuffer, out, 1); for (k = 0; k < in && k < out; k++) ((UCHAR*)i->UserBuffer)[k] = ((UCHAR*)s->Parameters.DeviceIoControl.Type3InputBuffer)[in - 1 - k]; i->IoStatus.Information = k; } __except (EXCEPTION_EXECUTE_HANDLER) { st = GetExceptionCode(); } return st;
}
static NTSTATUS NTAPI ioctl(PDEVICE_OBJECT d, PIRP i)
{
    PIO_STACK_LOCATION s = IoGetCurrentIrpStackLocation(i); u32 in = s->Parameters.DeviceIoControl.InputBufferLength, out = s->Parameters.DeviceIoControl.OutputBufferLength, k; u64 *b = i->AssociatedIrp.SystemBuffer, r = 0; NTSTATUS st = 0; PHYSICAL_ADDRESS pa; LARGE_INTEGER t;
    switch (s->Parameters.DeviceIoControl.IoControlCode) {
    case IOC(0, METHOD_BUFFERED): for (k = 0; k < in && k < out; k++) ((UCHAR*)b)[k] ^= 0x5A; i->IoStatus.Information = k; goto end;
    case IOC(1, METHOD_OUT_DIRECT): { UCHAR *o = MmGetSystemAddressForMdlSafe(i->MdlAddress, NormalPagePriority); for (k = 0; k < out; k++) o[k] = (UCHAR)(k + *(UCHAR*)b); i->IoStatus.Information = out; goto end; }
    case IOC(1, METHOD_IN_DIRECT): { UCHAR *o = MmGetSystemAddressForMdlSafe(i->MdlAddress, NormalPagePriority); for (k = 0; k < out; k++) r += o[k]; *(u32*)o = (u32)r; i->IoStatus.Information = 4; goto end; }
    case IOC(1, METHOD_NEITHER): st = neither(s, i, in, out); goto end;
    case IOC(2, METHOD_BUFFERED): r = rmsr(0x1B); break;
    case IOC(3, METHOD_BUFFERED): try_msr(&r); break;
    case IOC(4, METHOD_BUFFERED): outd(0xCF8, 0x80000000); r = ind(0xCFC); break;
    case IOC(5, METHOD_BUFFERED): { u32 v = 0; HalGetBusDataByOffset(PCIConfiguration, 0, 0, &v, 0, 4); r = v; break; }
    case IOC(6, METHOD_BUFFERED): { UCHAR *p; pa.QuadPart = 0xF0000; p = MmMapIoSpace(pa, 0x10000, MmNonCached); if (!p) { st = STATUS_UNSUCCESSFUL; break; } for (k = 0; k < 0x10000 - 8; k += 16) if (*(u32*)(p + k) == 0x5F4D535F || *(u32*)(p + k) == 0x494D445F) { r = 0xF0000 + k; break; } if (!r) r = p[0xFFF0]; MmUnmapIoSpace(p, 0x10000); break; }
    case IOC(7, METHOD_BUFFERED): { volatile u32 *p; pa.QuadPart = 0xFEE00000; p = MmMapIoSpace(pa, 0x1000, MmNonCached); if (!p) { st = STATUS_UNSUCCESSFUL; break; } r = p[0x30 / 4] & 0xff; MmUnmapIoSpace((void*)p, 0x1000); break; }
    case IOC(8, METHOD_BUFFERED): { volatile UCHAR *p; pa.QuadPart = 0x200000; p = MmMapIoSpace(pa, 0x1000, MmNonCached); if (!p) { st = STATUS_UNSUCCESSFUL; break; } try_ram(p, &r); MmUnmapIoSpace((void*)p, 0x1000); break; }
    case IOC(9, METHOD_BUFFERED): { static u64 got; got = 0; KeInitializeEvent(&ev, SynchronizationEvent, FALSE); KeInitializeDpc(&dpc, on_dpc, &got); KeInsertQueueDpc(&dpc, 0, 0); t.QuadPart = -50000000; st = KeWaitForSingleObject(&ev, Executive, KernelMode, FALSE, &t); r = got; break; }
    case IOC(10, METHOD_BUFFERED): { KIRQL o; KeRaiseIrql(DISPATCH_LEVEL, &o); r = KeGetCurrentIrql(); KeLowerIrql(o); r = r << 8 | KeGetCurrentIrql(); break; }
    case IOC(11, METHOD_BUFFERED): { u32 n = KeQueryActiveProcessors() == 1 ? 1 : 2, a, bx, c, dx; for (k = 0; k < n; k++) { KeSetSystemAffinityThread((KAFFINITY)1 << k); __asm__ __volatile__("cpuid" : "=a"(a), "=b"(bx), "=c"(c), "=d"(dx) : "a"(1)); r |= (u64)(bx >> 24) << (8 * k); } KeRevertToUserAffinityThread(); r |= (u64)n << 32; break; }
    case IOC(12, METHOD_BUFFERED): IoMarkIrpPending(i); waiting = i; t.QuadPart = -2000000; KeSetTimer(&tm, t, &tdpc); return STATUS_PENDING;
    case IOC(13, METHOD_BUFFERED): r = *(volatile u64*)0xFFFFF78000000014ull; break;
    case IOC(14, METHOD_BUFFERED): r = opens; break;
    case IOC(15, METHOD_BUFFERED): r = __readcr8(); r |= (u64)(__readcr0() & 1) << 8; break;
    case IOC(16, METHOD_BUFFERED): *(volatile u32*)0x10 = 1; break;                     /* the fault nobody catches */
    case IOC(17, METHOD_BUFFERED): if (in < 24) { st = STATUS_INVALID_PARAMETER; break; } r = inside(b); break;
    case IOC(18, METHOD_BUFFERED): { u64 a, c; try_43(0xB0, &a); try_43(0x34, &c); r = a | c << 32; break; }
    default: st = STATUS_INVALID_DEVICE_REQUEST; i->IoStatus.Information = 0; goto end;
    }
    if (st >= 0 && out >= 8) { *b = r; i->IoStatus.Information = 8; } else i->IoStatus.Information = 0;
end: i->IoStatus.Status = st; IoCompleteRequest(i, IO_NO_INCREMENT); return st;
}
static VOID NTAPI unload(PDRIVER_OBJECT d) { UNICODE_STRING l; RtlInitUnicodeString(&l, L"\\DosDevices\\TDrv64"); IoDeleteSymbolicLink(&l); IoDeleteDevice(d->DeviceObject); DbgPrint("TDRV64: unloaded, %d open\n", opens); }
NTSTATUS NTAPI DriverEntry(PDRIVER_OBJECT d, PUNICODE_STRING reg)
{
    UNICODE_STRING n, l; PDEVICE_OBJECT v; NTSTATUS st; DbgPrint("TDRV64: %wZ\n", reg); RtlInitUnicodeString(&n, L"\\Device\\TDrv64"); RtlInitUnicodeString(&l, L"\\DosDevices\\TDrv64");
    st = IoCreateDevice(d, 0, &n, 0x8123, 0, FALSE, &v); if (!NT_SUCCESS(st)) return st; st = IoCreateSymbolicLink(&l, &n); if (!NT_SUCCESS(st)) { IoDeleteDevice(v); return st; }
    KeInitializeTimer(&tm); KeInitializeDpc(&tdpc, on_timer, 0); d->MajorFunction[IRP_MJ_CREATE] = d->MajorFunction[IRP_MJ_CLOSE] = d->MajorFunction[IRP_MJ_CLEANUP] = open; d->MajorFunction[IRP_MJ_DEVICE_CONTROL] = ioctl; d->DriverUnload = unload; return 0;
}
