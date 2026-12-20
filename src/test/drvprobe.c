/*
 * drvprobe.c - RetroExtender probe: DRVPROBE.SYS, a kernel driver built the
 * way modern drivers are (XP-era imports) that uses what Windows NT 3.1's
 * NTOSKRNL/HAL lack.  REXLDR /PREPSYS binds it to REXK.SYS; DRVTEST loads
 * it, opens \\.\RexProbe and asks for the result of each check.
 * by ages2001
 *
 * IOCTL 0x222000 (in: caller's process id, out: text) runs the checks in
 * the caller's context and returns one line per check.
 */
#include <ntddk.h>

#define IOCTL_REXT_RUN CTL_CODE(FILE_DEVICE_UNKNOWN, 0x800, METHOD_BUFFERED, FILE_ANY_ACCESS)

typedef PVOID (NTAPI *rt_alloc)(POOL_TYPE, SIZE_T, ULONG);

static char *put(char *p, char *end, const char *s)
{
    while (*s && p < end - 1) *p++ = *s++;
    *p = 0;
    return p;
}

static char *hex(char *p, char *end, ULONG v)
{
    char t[11]; int i;
    t[0] = '0'; t[1] = 'x';
    for (i = 0; i < 8; i++) t[2 + i] = "0123456789ABCDEF"[(v >> (28 - 4 * i)) & 15];
    t[10] = 0;
    return put(p, end, t);
}

static char *line(char *p, char *end, const char *name, ULONG v, int ok)
{
    p = put(p, end, name);
    p = put(p, end, " = ");
    p = hex(p, end, v);
    return put(p, end, ok ? " ok\r\n" : " FAIL\r\n");
}

static ULONG run(char *out, ULONG cap, ULONG pid)
{
    char *p = out, *end = out + cap;
    PVOID a; KIRQL old, now; ULONG t0, t1, id = 0, n; UNICODE_STRING nm; rt_alloc fn;

    a = ExAllocatePoolWithTag(NonPagedPool, 64, 'tXeR');
    p = line(p, end, "ExAllocatePoolWithTag", (ULONG)(ULONG_PTR)a, a != NULL);
    if (a) { RtlFillMemory(a, 64, 0x5A); ExFreePoolWithTag(a, 'tXeR'); }

    old = KfRaiseIrql(DISPATCH_LEVEL);
    now = KeGetCurrentIrql();
    KfLowerIrql(old);
    p = line(p, end, "KfRaiseIrql/KeGetCurrentIrql", now, now == DISPATCH_LEVEL && KeGetCurrentIrql() == old);

    n = (ULONG)(ULONG_PTR)PsGetCurrentProcessId();
    p = line(p, end, "PsGetCurrentProcessId", n, n == pid);

    t0 = KeTickCount.LowPart;
    KeStallExecutionProcessor(50000); KeStallExecutionProcessor(50000);
    t1 = KeTickCount.LowPart;
    p = line(p, end, "KeTickCount advance", t1 - t0, t1 != t0);

    n = HalGetBusDataByOffset(PCIConfiguration, 0, 0, &id, 0, 4);
    p = line(p, end, "HalGetBusDataByOffset(PCI 0:0.0)", id, n == 4 && (id & 0xFFFF) != 0xFFFF && id != 0);

    {   /* CPU-Z's clock: MSR 0x10 and the performance counter across 5 ms at HIGH_LEVEL */
        LARGE_INTEGER f, q0, q1; ULONG lo0, hi0, lo1, hi1; KIRQL o2;
        o2 = KfRaiseIrql(HIGH_LEVEL);
        __asm__ volatile ("rdmsr" : "=a"(lo0), "=d"(hi0) : "c"(0x10));
        q0 = KeQueryPerformanceCounter(&f);
        do q1 = KeQueryPerformanceCounter(NULL); while (q1.QuadPart - q0.QuadPart < f.QuadPart / 200);
        __asm__ volatile ("rdmsr" : "=a"(lo1), "=d"(hi1) : "c"(0x10));
        KfLowerIrql(o2);
        p = line(p, end, "KeQueryPerformanceCounter frequency", f.LowPart, f.QuadPart > 0);
        p = line(p, end, "  counter over 5 ms", (ULONG)(q1.QuadPart - q0.QuadPart), q1.QuadPart > q0.QuadPart);
        p = line(p, end, "  MSR 0x10 over 5 ms", lo1 - lo0, lo1 != lo0);
    }
    RtlInitUnicodeString(&nm, L"ExAllocatePoolWithTag");
    fn = (rt_alloc)MmGetSystemRoutineAddress(&nm);
    p = line(p, end, "MmGetSystemRoutineAddress", (ULONG)(ULONG_PTR)fn, fn != NULL);
    if (fn) {
        a = fn(PagedPool, 32, 'tXeR');
        p = line(p, end, "  ... call through it", (ULONG)(ULONG_PTR)a, a != NULL);
        if (a) ExFreePoolWithTag(a, 'tXeR');
    }
    return (ULONG)(p - out) + 1;
}

static NTSTATUS NTAPI dispatch(PDEVICE_OBJECT dev, PIRP irp)
{
    PIO_STACK_LOCATION s = IoGetCurrentIrpStackLocation(irp);
    NTSTATUS r = STATUS_SUCCESS; ULONG info = 0;
    (void)dev;
    if (s->MajorFunction == IRP_MJ_DEVICE_CONTROL) {
        char *buf = irp->AssociatedIrp.SystemBuffer;
        ULONG in = s->Parameters.DeviceIoControl.InputBufferLength;
        ULONG outl = s->Parameters.DeviceIoControl.OutputBufferLength;
        if (s->Parameters.DeviceIoControl.IoControlCode == IOCTL_REXT_RUN && buf && in >= 4 && outl >= 64)
            info = run(buf, outl, *(ULONG *)buf);
        else r = STATUS_INVALID_PARAMETER;
    }
    irp->IoStatus.Status = r;
    irp->IoStatus.Information = info;
    IofCompleteRequest(irp, IO_NO_INCREMENT);
    return r;
}

static void NTAPI unload(PDRIVER_OBJECT drv)
{
    UNICODE_STRING l;
    RtlInitUnicodeString(&l, L"\\DosDevices\\RexProbe");
    IoDeleteSymbolicLink(&l);
    if (drv->DeviceObject) IoDeleteDevice(drv->DeviceObject);
}

NTSTATUS NTAPI DriverEntry(PDRIVER_OBJECT drv, PUNICODE_STRING reg)
{
    UNICODE_STRING n, l; PDEVICE_OBJECT d; NTSTATUS r;
    (void)reg;
    RtlInitUnicodeString(&n, L"\\Device\\RexProbe");
    RtlInitUnicodeString(&l, L"\\DosDevices\\RexProbe");
    r = IoCreateDevice(drv, 0, &n, FILE_DEVICE_UNKNOWN, 0, FALSE, &d);
    if (!NT_SUCCESS(r)) return r;
    r = IoCreateSymbolicLink(&l, &n);
    if (!NT_SUCCESS(r)) { IoDeleteDevice(d); return r; }
    drv->MajorFunction[IRP_MJ_CREATE] = dispatch;
    drv->MajorFunction[IRP_MJ_CLOSE] = dispatch;
    drv->MajorFunction[IRP_MJ_DEVICE_CONTROL] = dispatch;
    drv->DriverUnload = unload;
    return STATUS_SUCCESS;
}
