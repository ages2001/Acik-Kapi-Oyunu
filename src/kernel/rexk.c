/*
 * RetroExtender - REXK.SYS: the kernel-mode layer.
 *
 * Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 as published
 * by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
 * for more details.
 *
 * Programs such as CPU-Z, GPU-Z and ImDisk bring a kernel driver of their
 * own, built for Windows XP or later.  On older Windows NT its imports of
 * NTOSKRNL.EXE and HAL.DLL name functions the system does not have (CPU-Z's
 * driver: 14 of NTOSKRNL and 4 of HAL on NT 3.1) and the system refuses to
 * load it.  REXLDR /PREPSYS then points the driver's imports at REXK.SYS
 * instead (src/loader/rexsys.c), and REXK.SYS - an export driver, loaded
 * first as the service "RexK" - gives every name:
 *
 *   - a function of the system's own NTOSKRNL / HAL: a jump to it, found by
 *     name in the system's export table when REXK starts;
 *   - a function the system lacks: REXK's own version below (rk_impl_...),
 *     built on what NT 3.1 has;
 *   - a data export (IoDeviceObjectType, SeExports, ...): a copy of the
 *     system's value; KeTickCount is kept up to date by a timer.
 *
 * The table of names (src/kernel/rexk_names.txt) is turned into the jumps,
 * the data and REXK.DEF by tools/mkrexk.py.
 */
#include <ddk/ntddk.h>
#include <stdarg.h>

/* ---- what REXK itself calls: present in NT 3.1 (imports from rexk_nt31k.def
 * and rexk_nt31h.def).  Their import cells are named here directly - ntddk.h
 * turns several of these names into newer ones by macros. */
#define IMP(ret, name, args, dec) extern ret (NTAPI *nt_##name) args __asm__("__imp__" #name "@" #dec)
IMP(PVOID, ExAllocatePool, (POOL_TYPE, SIZE_T), 8);
IMP(VOID, ExFreePool, (PVOID), 4);
IMP(VOID, IoCompleteRequest, (PIRP, CCHAR), 8);
IMP(KPROCESSOR_MODE, KeGetPreviousMode, (VOID), 0);
IMP(PVOID, MmAllocateContiguousMemory, (SIZE_T, PHYSICAL_ADDRESS), 12);
IMP(ULONG, RtlLengthSecurityDescriptor, (PSECURITY_DESCRIPTOR), 4);
IMP(VOID, KeQueryTickCount, (PLARGE_INTEGER), 4);
IMP(VOID, KeInitializeTimer, (PKTIMER), 4);
IMP(VOID, KeInitializeDpc, (PRKDPC, PKDEFERRED_ROUTINE, PVOID), 12);
IMP(BOOLEAN, KeSetTimer, (PKTIMER, LARGE_INTEGER, PKDPC), 16);
IMP(PEPROCESS, IoGetCurrentProcess, (VOID), 0);
IMP(VOID, KeBugCheckEx, (ULONG, ULONG_PTR, ULONG_PTR, ULONG_PTR, ULONG_PTR), 20);
IMP(NTSTATUS, IoCreateDevice, (PDRIVER_OBJECT, ULONG, PUNICODE_STRING, DEVICE_TYPE, ULONG, BOOLEAN, PDEVICE_OBJECT *), 28);
IMP(NTSTATUS, IoCreateSymbolicLink, (PUNICODE_STRING, PUNICODE_STRING), 8);
IMP(VOID, RtlInitUnicodeString, (PUNICODE_STRING, PCWSTR), 8);
/* HAL's: their import cells (the names differ from those in ntddk.h's macros) */
extern VOID (NTAPI *rk_KeRaiseIrql)(KIRQL, PKIRQL) __asm__("__imp__KeRaiseIrql@8");
extern VOID (NTAPI *rk_KeLowerIrql)(KIRQL) __asm__("__imp__KeLowerIrql@4");
extern ULONG (NTAPI *rk_HalGetBusData)(BUS_DATA_TYPE, ULONG, ULONG, PVOID, ULONG) __asm__("__imp__HalGetBusData@20");
extern ULONG (NTAPI *rk_READ_PORT_ULONG)(PULONG) __asm__("__imp__READ_PORT_ULONG@4");
extern VOID (NTAPI *rk_WRITE_PORT_ULONG)(PULONG, ULONG) __asm__("__imp__WRITE_PORT_ULONG@8");
#define CALL_IMP(f) (*f)

/* the table made by tools/mkrexk.py */
extern PVOID rk_slot[];
extern const char *const rk_name[];
extern const unsigned char rk_kind[];          /* 'F' function, 'D' data, 'Z' function or system service */
extern ULONG rk_svc[];                         /* 'Z': the service number from the system's NTDLL.DLL */
extern PVOID const rk_zstub[];                 /* 'Z': REXK's stub calling that service */
extern unsigned char rk_data[][16];
extern const int rk_count;

static void *rk_memcpy(void *d, const void *s, SIZE_T n) { unsigned char *p = d; const unsigned char *q = s; while (n--) *p++ = *q++; return d; }
static int rk_strcmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (unsigned char)*a - (unsigned char)*b; }

/* ---- the system's export tables ---- */
static PUCHAR g_ntos, g_hal;
static PUCHAR image_of(PVOID inside)
{
    ULONG_PTR p = (ULONG_PTR)inside & ~(ULONG_PTR)0xFFF;
    int i;
    for (i = 0; i < 8192; i++, p -= 0x1000) {                   /* at most 32 MB back */
        LONG e = *(PLONG)(p + 0x3C);
        if (*(PUSHORT)p == 0x5A4D && e > 0 && e < 0x1000 && *(PULONG)(p + e) == 0x00004550) return (PUCHAR)p;
    }
    return NULL;
}
static PVOID export_of(PUCHAR base, const char *name)
{
    PUCHAR nt; ULONG dir; PULONG e, names, funcs; PUSHORT ords; LONG lo, hi;
    if (!base) return NULL;
    nt = base + *(PLONG)(base + 0x3C);
    dir = *(PULONG)(nt + 0x78);                                /* optional header data directory 0 (PE32) */
    if (!dir) return NULL;
    e = (PULONG)(base + dir);                                  /* IMAGE_EXPORT_DIRECTORY as ULONGs */
    names = (PULONG)(base + e[8]); ords = (PUSHORT)(base + e[9]); funcs = (PULONG)(base + e[7]);
    lo = 0; hi = (LONG)e[6] - 1;
    while (lo <= hi) {
        LONG mid = (lo + hi) / 2; int c = rk_strcmp(name, (const char *)(base + names[mid]));
        if (!c) return base + funcs[ords[mid]];
        if (c < 0) hi = mid - 1; else lo = mid + 1;
    }
    return NULL;
}
static PVOID host_of(const char *name)
{
    PVOID p = export_of(g_ntos, name);
    return p ? p : export_of(g_hal, name);
}

/* ---- functions the old systems lack ---- */
PVOID NTAPI rk_impl_ExAllocatePoolWithTag(POOL_TYPE t, SIZE_T n, ULONG tag) { (void)tag; return nt_ExAllocatePool(t, n); }
PVOID NTAPI rk_impl_ExAllocatePoolWithQuotaTag(POOL_TYPE t, SIZE_T n, ULONG tag) { (void)tag; return nt_ExAllocatePool(t, n); }
VOID NTAPI rk_impl_ExFreePoolWithTag(PVOID p, ULONG tag) { (void)tag; nt_ExFreePool(p); }
PVOID NTAPI rk_impl_MmAllocateContiguousMemorySpecifyCache(SIZE_T n, PHYSICAL_ADDRESS lo, PHYSICAL_ADDRESS hi,
                                                           PHYSICAL_ADDRESS bound, MEMORY_CACHING_TYPE c)
{ (void)lo; (void)bound; (void)c; return nt_MmAllocateContiguousMemory(n, hi); }
VOID FASTCALL rk_impl_IofCompleteRequest(PIRP irp, CCHAR boost) { nt_IoCompleteRequest(irp, boost); }
KPROCESSOR_MODE NTAPI rk_impl_ExGetPreviousMode(VOID) { return nt_KeGetPreviousMode(); }
NTSTATUS NTAPI rk_impl_ZwSetSecurityObject(HANDLE h, SECURITY_INFORMATION i, PSECURITY_DESCRIPTOR sd)
{ (void)h; (void)i; (void)sd; return STATUS_SUCCESS; }       /* NT 3.x: the device keeps the system's default */
NTSTATUS NTAPI rk_impl_SeCaptureSecurityDescriptor(PSECURITY_DESCRIPTOR in, KPROCESSOR_MODE m, POOL_TYPE t,
                                                    BOOLEAN force, PSECURITY_DESCRIPTOR *out)
{
    ULONG n; PVOID c;
    if (!out) return STATUS_INVALID_PARAMETER;
    if (!in) { *out = NULL; return STATUS_SUCCESS; }
    if (m == KernelMode && !force) { *out = in; return STATUS_SUCCESS; }   /* as Windows: no copy */
    n = nt_RtlLengthSecurityDescriptor(in);
    c = nt_ExAllocatePool(t, n);
    if (!c) return STATUS_INSUFFICIENT_RESOURCES;
    rk_memcpy(c, in, n);
    *out = c;
    return STATUS_SUCCESS;
}
VOID NTAPI rk_impl_SeReleaseSecurityDescriptor(PSECURITY_DESCRIPTOR sd, KPROCESSOR_MODE m, BOOLEAN force)
{ if (sd && (m != KernelMode || force)) nt_ExFreePool(sd); }
NTSTATUS NTAPI rk_impl_RtlGetSaclSecurityDescriptor(PSECURITY_DESCRIPTOR sd, PBOOLEAN present, PACL *acl, PBOOLEAN def)
{ (void)sd; if (present) *present = FALSE; if (acl) *acl = NULL; if (def) *def = FALSE; return STATUS_SUCCESS; }
BOOLEAN NTAPI rk_impl_IoIsWdmVersionAvailable(UCHAR major, UCHAR minor) { (void)major; (void)minor; return FALSE; }
extern void rkx_version(PULONG, PULONG, PULONG);
BOOLEAN NTAPI rk_impl_PsGetVersion(PULONG maj, PULONG min, PULONG build, PUNICODE_STRING csd)
{
    ULONG a, b, c;
    rkx_version(&a, &b, &c);
    if (maj) *maj = a;
    if (min) *min = b;
    if (build) *build = c;
    if (csd) csd->Length = 0;
    return FALSE;                                            /* a free build */
}
PEPROCESS NTAPI rk_impl_PsGetCurrentProcess(VOID) { return nt_IoGetCurrentProcess(); }

/* PsGetCurrentProcessId: the process id field of the current EPROCESS.  Its
 * place differs between versions; REXLDR tells REXK a process id of its own
 * (IOCTL_REXK_CALIBRATE) and REXK finds that number in its EPROCESS. */
LONG rkx_pidoff = -1;                                         /* also used by rexkx.c */
#define g_pidoff rkx_pidoff
HANDLE NTAPI rk_impl_PsGetCurrentProcessId(VOID)
{
    PUCHAR ep = (PUCHAR)nt_IoGetCurrentProcess();
    if (g_pidoff >= 0) return *(HANDLE *)(ep + g_pidoff);
    return (HANDLE)((ULONG_PTR)ep >> 3);                     /* unique, not the system's number */
}

/* KeTickCount: a timer keeps REXK's copy current */
static KTIMER g_tick_timer;
static KDPC g_tick_dpc;
static int g_tick_slot = -1;
static VOID NTAPI tick_dpc(PKDPC d, PVOID ctx, PVOID a1, PVOID a2)
{
    LARGE_INTEGER t, due;
    (void)d; (void)ctx; (void)a1; (void)a2;
    nt_KeQueryTickCount(&t);
    if (g_tick_slot >= 0) {
        volatile ULONG *k = (volatile ULONG *)rk_data[g_tick_slot];
        k[2] = (ULONG)t.HighPart; k[0] = t.LowPart; k[1] = (ULONG)t.HighPart;     /* KSYSTEM_TIME order */
    }
    due.QuadPart = -100000;                                    /* 10 ms */
    nt_KeSetTimer(&g_tick_timer, due, &g_tick_dpc);
}

/* IRQL (HAL, fastcall) */
KIRQL FASTCALL rk_impl_KfRaiseIrql(KIRQL n) { KIRQL o; CALL_IMP(rk_KeRaiseIrql)(n, &o); return o; }
VOID FASTCALL rk_impl_KfLowerIrql(KIRQL n) { CALL_IMP(rk_KeLowerIrql)(n); }
KIRQL NTAPI rk_impl_KeRaiseIrqlToDpcLevel(VOID) { KIRQL o; CALL_IMP(rk_KeRaiseIrql)(DISPATCH_LEVEL, &o); return o; }

/* PCI configuration space by offset: configuration mechanism #1 (ports
 * 0xCF8 / 0xCFC), as every PCI system since the first has it; NT 3.1's HAL
 * has only HalGetBusData (whole header, no writes) */
#define PCI_ADDR 0xCF8
#define PCI_DATA 0xCFC
static ULONG pci_read32(ULONG bus, ULONG slot, ULONG reg)
{
    ULONG dev = slot & 0x1F, fn = (slot >> 5) & 7;
    CALL_IMP(rk_WRITE_PORT_ULONG)((PULONG)PCI_ADDR, 0x80000000UL | (bus << 16) | (dev << 11) | (fn << 8) | (reg & 0xFC));
    return CALL_IMP(rk_READ_PORT_ULONG)((PULONG)PCI_DATA);
}
static void pci_write32(ULONG bus, ULONG slot, ULONG reg, ULONG v)
{
    ULONG dev = slot & 0x1F, fn = (slot >> 5) & 7;
    CALL_IMP(rk_WRITE_PORT_ULONG)((PULONG)PCI_ADDR, 0x80000000UL | (bus << 16) | (dev << 11) | (fn << 8) | (reg & 0xFC));
    CALL_IMP(rk_WRITE_PORT_ULONG)((PULONG)PCI_DATA, v);
}
ULONG NTAPI rk_impl_HalGetBusDataByOffset(BUS_DATA_TYPE type, ULONG bus, ULONG slot, PVOID buf, ULONG off, ULONG len)
{
    if (type == PCIConfiguration) {
        KIRQL o; ULONG i, v; PUCHAR b = (PUCHAR)buf;
        if (bus > 255 || off >= 256) return 0;
        if (off + len > 256) len = 256 - off;
        CALL_IMP(rk_KeRaiseIrql)(HIGH_LEVEL, &o);
        v = pci_read32(bus, slot, 0);
        if ((v & 0xFFFF) == 0xFFFF) {                          /* no device: the vendor id 0xFFFF, 2 bytes */
            CALL_IMP(rk_KeLowerIrql)(o);
            if (len >= 2 && off == 0) { b[0] = b[1] = 0xFF; return 2; }
            return 0;
        }
        for (i = 0; i < len; i++) {
            ULONG r = off + i;
            if (i == 0 || (r & 3) == 0) v = pci_read32(bus, slot, r);
            b[i] = (UCHAR)(v >> ((r & 3) * 8));
        }
        CALL_IMP(rk_KeLowerIrql)(o);
        return len;
    } else {
        UCHAR tmp[256]; ULONG n;
        if (off >= sizeof tmp) return 0;
        n = CALL_IMP(rk_HalGetBusData)(type, bus, slot, tmp, sizeof tmp);
        if (n <= off) return 0;
        if (len > n - off) len = n - off;
        rk_memcpy(buf, tmp + off, len);
        return len;
    }
}
ULONG NTAPI rk_impl_HalSetBusDataByOffset(BUS_DATA_TYPE type, ULONG bus, ULONG slot, PVOID buf, ULONG off, ULONG len)
{
    KIRQL o; ULONG i, v = 0, cur = 0xFFFFFFFFUL; PUCHAR b = (PUCHAR)buf;
    if (type != PCIConfiguration || bus > 255 || off >= 256) return 0;
    if (off + len > 256) len = 256 - off;
    CALL_IMP(rk_KeRaiseIrql)(HIGH_LEVEL, &o);
    if ((pci_read32(bus, slot, 0) & 0xFFFF) == 0xFFFF) { CALL_IMP(rk_KeLowerIrql)(o); return 0; }
    for (i = 0; i < len; i++) {
        ULONG r = off + i, sh = (r & 3) * 8;
        if (cur != (r & ~3UL)) {
            if (cur != 0xFFFFFFFFUL) pci_write32(bus, slot, cur, v);
            cur = r & ~3UL; v = pci_read32(bus, slot, cur);
        }
        v = (v & ~(0xFFUL << sh)) | ((ULONG)b[i] << sh);
    }
    if (cur != 0xFFFFFFFFUL) pci_write32(bus, slot, cur, v);
    CALL_IMP(rk_KeLowerIrql)(o);
    return len;
}
ULONG NTAPI rk_impl_HalSetBusData(BUS_DATA_TYPE type, ULONG bus, ULONG slot, PVOID buf, ULONG len)
{ return rk_impl_HalSetBusDataByOffset(type, bus, slot, buf, 0, len); }

static VOID NTAPI rk_absent(VOID);
/* MmGetSystemRoutineAddress: REXK's table first (its own versions included) */
PVOID NTAPI rk_impl_MmGetSystemRoutineAddress(PUNICODE_STRING u)
{
    char a[128]; ULONG i, n; int k;
    if (!u || !u->Buffer) return NULL;
    n = u->Length / 2;
    if (n >= sizeof a) return NULL;
    for (i = 0; i < n; i++) a[i] = (char)u->Buffer[i];
    a[n] = 0;
    for (k = 0; k < rk_count; k++)
        if (!rk_strcmp(a, rk_name[k])) {
            if (rk_kind[k] == 'D') return (PVOID)rk_data[k];
            return rk_slot[k] == (PVOID)rk_absent ? NULL : rk_slot[k];   /* neither the system nor REXK has it */
        }
    return host_of(a);
}

/* ---- the table of names: own versions ---- */
typedef struct { const char *n; PVOID f; } IMPL;
static const IMPL g_impl[] = {
    { "ExAllocatePoolWithTag", (PVOID)rk_impl_ExAllocatePoolWithTag },
    { "ExAllocatePoolWithQuotaTag", (PVOID)rk_impl_ExAllocatePoolWithQuotaTag },
    { "ExFreePoolWithTag", (PVOID)rk_impl_ExFreePoolWithTag },
    { "MmAllocateContiguousMemorySpecifyCache", (PVOID)rk_impl_MmAllocateContiguousMemorySpecifyCache },
    { "IofCompleteRequest", (PVOID)rk_impl_IofCompleteRequest },
    { "ExGetPreviousMode", (PVOID)rk_impl_ExGetPreviousMode },
    { "ZwSetSecurityObject", (PVOID)rk_impl_ZwSetSecurityObject },
    { "SeCaptureSecurityDescriptor", (PVOID)rk_impl_SeCaptureSecurityDescriptor },
    { "SeReleaseSecurityDescriptor", (PVOID)rk_impl_SeReleaseSecurityDescriptor },
    { "RtlGetSaclSecurityDescriptor", (PVOID)rk_impl_RtlGetSaclSecurityDescriptor },
    { "IoIsWdmVersionAvailable", (PVOID)rk_impl_IoIsWdmVersionAvailable },
    { "PsGetVersion", (PVOID)rk_impl_PsGetVersion },
    { "PsGetCurrentProcessId", (PVOID)rk_impl_PsGetCurrentProcessId },
    { "KfRaiseIrql", (PVOID)rk_impl_KfRaiseIrql },
    { "KfLowerIrql", (PVOID)rk_impl_KfLowerIrql },
    { "KeRaiseIrqlToDpcLevel", (PVOID)rk_impl_KeRaiseIrqlToDpcLevel },
    { "HalGetBusDataByOffset", (PVOID)rk_impl_HalGetBusDataByOffset },
    { "HalSetBusDataByOffset", (PVOID)rk_impl_HalSetBusDataByOffset },
    { "HalSetBusData", (PVOID)rk_impl_HalSetBusData },
    { "MmGetSystemRoutineAddress", (PVOID)rk_impl_MmGetSystemRoutineAddress },
    { "PsGetCurrentProcess", (PVOID)rk_impl_PsGetCurrentProcess },
};
/* a name REXK neither has nor finds: REXLDR /PREPSYS does not point a driver
 * at REXK when one of its imports would end here (REXK's export list says
 * what is implemented; the system's table is read at load time) */
static VOID NTAPI rk_absent(VOID) { nt_KeBugCheckEx(0x52455800 /* 'REX' */, 0, 0, 0, 0); }

typedef struct { const char *n; PVOID f; } RX_IMPL;
extern const RX_IMPL rkx_impl[];
extern void rkx_init(PVOID (*)(const char *));
typedef struct { const char *n; PVOID w; PVOID *real; } RX_WRAP;
extern const RX_WRAP rkx_wrap[];
extern int rkx_old_objects(void);
extern PVOID rkx_seexports(void);
extern const struct rkx_over_t { const char *n; PVOID f; } rkx_over[];
extern int rkx_over_active(const char *);                             /* rexkx.c */
static UCHAR g_svcok[2048];                                  /* rk_svc[k] holds a number read from NTDLL.DLL */

/* data REXK keeps itself where the system has none */
static void data_default(int k)
{
    PULONG d = (PULONG)rk_data[k]; ULONG a, b, c;
    if (!rk_strcmp(rk_name[k], "MmSystemRangeStart")) d[0] = 0x80000000UL;
    else if (!rk_strcmp(rk_name[k], "MmHighestUserAddress")) d[0] = 0x7FFEFFFFUL;
    else if (!rk_strcmp(rk_name[k], "MmUserProbeAddress")) d[0] = 0x7FFF0000UL;
    else if (!rk_strcmp(rk_name[k], "NtBuildNumber")) { rkx_version(&a, &b, &c); d[0] = 0xF0000000UL | c; }
}

/* a name of REXK's table, for REXK's own versions (rexkx.c): what a driver
 * importing it would get, NULL where neither the system nor REXK has it */
PVOID rk_find(const char *name)
{
    int k;
    for (k = 0; k < rk_count; k++)
        if (!rk_strcmp(name, rk_name[k]))
            return rk_kind[k] == 'D' ? (PVOID)rk_data[k] : rk_slot[k] == (PVOID)rk_absent ? NULL : rk_slot[k];
    return NULL;
}
static void fill_table(void)
{
    int k, i;
    for (k = 0; k < rk_count; k++) {
        PVOID p = host_of(rk_name[k]);                       /* the system's own first */
        if (rk_kind[k] != 'D' && rkx_over_active(rk_name[k]))  /* ... unless REXK must answer (rexkx.c) */
            for (i = 0; rkx_over[i].n; i++) if (!rk_strcmp(rk_name[k], rkx_over[i].n)) { p = rkx_over[i].f; break; }
        if (rk_kind[k] == 'D') {
            if (!rk_strcmp(rk_name[k], "SeExports") && rkx_seexports()) { *(PVOID *)rk_data[k] = rkx_seexports(); continue; }
            if (p) rk_memcpy(rk_data[k], p, 16); else data_default(k);
            if (!rk_strcmp(rk_name[k], "KeTickCount")) g_tick_slot = k;
            continue;
        }
        if (!p) for (i = 0; i < (int)(sizeof g_impl / sizeof g_impl[0]); i++)
            if (!rk_strcmp(rk_name[k], g_impl[i].n)) { p = g_impl[i].f; break; }
        if (!p) for (i = 0; rkx_impl[i].n; i++)
            if (!rk_strcmp(rk_name[k], rkx_impl[i].n)) { p = rkx_impl[i].f; break; }
        if (!p && rk_kind[k] == 'Z' && k < (int)sizeof g_svcok && g_svcok[k]) p = rk_zstub[k];
        if (p && rkx_old_objects())                          /* object attributes the old way */
            for (i = 0; rkx_wrap[i].n; i++)
                if (!rk_strcmp(rk_name[k], rkx_wrap[i].n)) { *rkx_wrap[i].real = p; p = rkx_wrap[i].w; break; }
        rk_slot[k] = p ? p : (PVOID)rk_absent;
    }
}

/* data REXK can only make once the table works (it calls services) */
extern PVOID rkx_event_type(void);                                     /* rexkx.c */
static void late_data(void)
{
    int k;
    for (k = 0; k < rk_count; k++)
        if (rk_kind[k] == 'D' && !rk_strcmp(rk_name[k], "ExEventObjectType") && !host_of(rk_name[k]))
            *(PVOID *)rk_data[k] = rkx_event_type();
}

/* ---- system services the kernel does not export (ZwQuerySystemInformation,
 * ZwSetEvent, ... on NT 3.1): their numbers, from the "mov eax, n" that
 * begins each of the system's NTDLL.DLL stubs.  The file is read once. */
typedef NTSTATUS (NTAPI *t_ZwCreateFile)(PHANDLE, ACCESS_MASK, POBJECT_ATTRIBUTES, PIO_STATUS_BLOCK, PLARGE_INTEGER, ULONG, ULONG, ULONG, ULONG, PVOID, ULONG);
typedef NTSTATUS (NTAPI *t_ZwReadFile)(HANDLE, HANDLE, PVOID, PVOID, PIO_STATUS_BLOCK, PVOID, ULONG, PLARGE_INTEGER, PULONG);
typedef NTSTATUS (NTAPI *t_ZwQueryInformationFile)(HANDLE, PIO_STATUS_BLOCK, PVOID, ULONG, ULONG);
typedef NTSTATUS (NTAPI *t_ZwClose)(HANDLE);
static ULONG rva_off(PUCHAR f, ULONG size, ULONG rva)
{
    PUCHAR nt = f + *(PLONG)(f + 0x3C), sec; USHORT n = *(PUSHORT)(nt + 6), opt = *(PUSHORT)(nt + 20); ULONG i;
    sec = nt + 24 + opt;
    for (i = 0; i < n; i++, sec += 40) {
        ULONG va = *(PULONG)(sec + 12), raw = *(PULONG)(sec + 16), ptr = *(PULONG)(sec + 20);
        if (rva >= va && rva < va + raw && ptr + (rva - va) < size) return ptr + (rva - va);
    }
    return 0;
}
static void read_services(void)
{
    t_ZwCreateFile cf = (t_ZwCreateFile)host_of("ZwCreateFile"); t_ZwReadFile rf = (t_ZwReadFile)host_of("ZwReadFile");
    t_ZwQueryInformationFile qf = (t_ZwQueryInformationFile)host_of("ZwQueryInformationFile"); t_ZwClose cl = (t_ZwClose)host_of("ZwClose");
    UNICODE_STRING nm; OBJECT_ATTRIBUTES oa; IO_STATUS_BLOCK io; HANDLE h; ULONG std[6], size, ed, eo, *names, *funcs, nn, i;
    PUSHORT ords; PUCHAR f; LARGE_INTEGER at; PUCHAR nt; int k;
    if (!cf || !rf || !qf || !cl) return;
    nt_RtlInitUnicodeString(&nm, L"\\SystemRoot\\System32\\ntdll.dll");
    InitializeObjectAttributes(&oa, &nm, OBJ_CASE_INSENSITIVE, NULL, NULL);
    if (!NT_SUCCESS(cf(&h, GENERIC_READ | SYNCHRONIZE, &oa, &io, NULL, 0, FILE_SHARE_READ, FILE_OPEN,
                       FILE_SYNCHRONOUS_IO_NONALERT | FILE_NON_DIRECTORY_FILE, NULL, 0))) return;
    if (!NT_SUCCESS(qf(h, &io, std, sizeof std, 5 /* FileStandardInformation */)) || std[3] || std[2] > 0x400000) { cl(h); return; }
    size = std[2];                                            /* EndOfFile.LowPart */
    f = nt_ExAllocatePool(PagedPool, size);
    at.QuadPart = 0;
    if (!f || !NT_SUCCESS(rf(h, NULL, NULL, NULL, &io, f, size, &at, NULL))) { cl(h); if (f) nt_ExFreePool(f); return; }
    cl(h);
    nt = f + *(PLONG)(f + 0x3C);
    ed = rva_off(f, size, *(PULONG)(nt + 0x78));
    if (*(PUSHORT)f != 0x5A4D || !ed) { nt_ExFreePool(f); return; }
    nn = *(PULONG)(f + ed + 24);
    names = (PULONG)(f + rva_off(f, size, *(PULONG)(f + ed + 32)));
    ords = (PUSHORT)(f + rva_off(f, size, *(PULONG)(f + ed + 36)));
    funcs = (PULONG)(f + rva_off(f, size, *(PULONG)(f + ed + 28)));
    for (k = 0; k < rk_count && k < (int)sizeof g_svcok; k++) {
        const char *want = rk_name[k]; char alt[96]; int pass;
        if (rk_kind[k] != 'Z') continue;
        for (pass = 0; pass < 2 && !g_svcok[k]; pass++) {
            LONG lo = 0, hi = (LONG)nn - 1; const char *w = want;
            if (pass) {                                       /* ZwX -> NtX, NtX -> ZwX */
                int j = 0; alt[0] = want[0] == 'Z' ? 'N' : 'Z'; alt[1] = want[0] == 'Z' ? 't' : 'w';
                for (j = 2; want[j] && j < 95; j++) alt[j] = want[j];
                alt[j] = 0; w = alt;
            }
            while (lo <= hi) {
                LONG mid = (lo + hi) / 2; ULONG no = rva_off(f, size, names[mid]); int c;
                if (!no) break;
                c = rk_strcmp(w, (const char *)(f + no));
                if (!c) {
                    eo = rva_off(f, size, funcs[ords[mid]]);
                    if (eo && f[eo] == 0xB8) { rk_svc[k] = *(PULONG)(f + eo + 1); g_svcok[k] = 1; }
                    break;
                }
                if (c < 0) hi = mid - 1; else lo = mid + 1;
            }
        }
    }
    (void)i;
    nt_ExFreePool(f);
}

/* ---- the device: REXLDR's calibration of PsGetCurrentProcessId ---- */
#define IOCTL_REXK_CALIBRATE CTL_CODE(FILE_DEVICE_UNKNOWN, 0x900, METHOD_BUFFERED, FILE_ANY_ACCESS)
#define IOCTL_REXK_VERSION   CTL_CODE(FILE_DEVICE_UNKNOWN, 0x901, METHOD_BUFFERED, FILE_ANY_ACCESS)
/* the PCI functions of the machine, for REXSHIM's SetupDi on systems without
 * Plug and Play (NT 3.x / 4.0): out = ULONG count, then per function
 * { UCHAR bus, dev, fn, 0; ULONG cfg[16] } (the first 64 bytes of its
 * configuration space).  Reading only. */
#define IOCTL_REXK_PCILIST   CTL_CODE(FILE_DEVICE_UNKNOWN, 0x902, METHOD_BUFFERED, FILE_ANY_ACCESS)
/* REXCORE at the end of a process: process-notify routines are told (rexkx.c) */
#define IOCTL_REXK_PROCEXIT  CTL_CODE(FILE_DEVICE_UNKNOWN, 0x903, METHOD_BUFFERED, FILE_ANY_ACCESS)
/* REXSHIM: the user allowed this program its device driver (NT 3.1; in = ULONG 1,
 * 0 takes it back): rx_drvright, rexkx.c */
#define IOCTL_REXK_DRVRIGHT  CTL_CODE(FILE_DEVICE_UNKNOWN, 0x904, METHOD_BUFFERED, FILE_ANY_ACCESS)
extern NTSTATUS rkx_drvright(int on);
extern void rkx_pn_exit(void);
static ULONG pci_list(PULONG out, ULONG cap)
{
    ULONG n = 0, bus, dev, fn, i, nfn; KIRQL o;
    PUCHAR p = (PUCHAR)(out + 1);
    if (cap < 4) return 0;
    for (bus = 0; bus < 256; bus++)
        for (dev = 0; dev < 32; dev++) {
            CALL_IMP(rk_KeRaiseIrql)(HIGH_LEVEL, &o);
            nfn = 1;
            for (fn = 0; fn < nfn; fn++) {
                ULONG slot = dev | (fn << 5), id = pci_read32(bus, slot, 0);
                if ((id & 0xFFFF) == 0xFFFF || (id & 0xFFFF) == 0) { if (fn == 0) break; continue; }
                if (fn == 0 && (pci_read32(bus, slot, 0x0C) & 0x00800000UL)) nfn = 8;   /* multi-function */
                if (4 + (n + 1) * 68 <= cap) {
                    PUCHAR e = p + n * 68;
                    e[0] = (UCHAR)bus; e[1] = (UCHAR)dev; e[2] = (UCHAR)fn; e[3] = 0;
                    for (i = 0; i < 16; i++) ((PULONG)(e + 4))[i] = pci_read32(bus, slot, i * 4);
                }
                n++;
            }
            CALL_IMP(rk_KeLowerIrql)(o);
        }
    out[0] = n;
    return 4 + n * 68;
}
static UCHAR g_cand[0x100];                                  /* offsets / 4 still possible */
static int g_calls;
/* ETHREAD's Cid { UniqueProcess, UniqueThread }: the caller's ids side by side */
extern LONG rkx_tidoff;
typedef PVOID (NTAPI *t_KeGetCurrentThread)(VOID);
static void calibrate_tid(ULONG pid, ULONG tid)
{
    t_KeGetCurrentThread ct = (t_KeGetCurrentThread)host_of("KeGetCurrentThread");
    PULONG t; int i, n = 0, at = -1;
    if (!ct || rkx_tidoff >= 0) return;
    t = (PULONG)ct();
    for (i = 1; i < 0x180; i++) if (t[i] == tid && t[i - 1] == pid) { n++; at = i * 4; }
    if (n == 1) rkx_tidoff = at;
}
static NTSTATUS NTAPI rk_dispatch(PDEVICE_OBJECT d, PIRP irp)
{
    PIO_STACK_LOCATION s = IoGetCurrentIrpStackLocation(irp);
    NTSTATUS st = STATUS_SUCCESS; ULONG info = 0;
    (void)d;
    if (s->MajorFunction == IRP_MJ_DEVICE_CONTROL) {
        ULONG code = s->Parameters.DeviceIoControl.IoControlCode;
        PULONG buf = (PULONG)irp->AssociatedIrp.SystemBuffer;
        if (code == IOCTL_REXK_CALIBRATE && buf && s->Parameters.DeviceIoControl.InputBufferLength >= 4) {
            PUCHAR ep = (PUCHAR)nt_IoGetCurrentProcess(); ULONG pid = buf[0]; int i, n = 0, last = -1;
            for (i = 0; i < 0x100; i++) {
                int ok = *(PULONG)(ep + i * 4) == pid;
                if (g_calls == 0) g_cand[i] = (UCHAR)ok; else g_cand[i] = (UCHAR)(g_cand[i] && ok);
                if (g_cand[i]) { n++; last = i; }
            }
            g_calls++;
            if (n == 1) g_pidoff = last * 4;
            if (s->Parameters.DeviceIoControl.InputBufferLength >= 8) calibrate_tid(buf[0], buf[1]);
            if (s->Parameters.DeviceIoControl.OutputBufferLength >= 4) { buf[0] = (ULONG)g_pidoff; info = 4; }
        } else if (code == IOCTL_REXK_VERSION && buf && s->Parameters.DeviceIoControl.OutputBufferLength >= 4) {
            buf[0] = 0x00010000UL; info = 4;
        } else if (code == IOCTL_REXK_DRVRIGHT && buf && s->Parameters.DeviceIoControl.InputBufferLength >= 4) {
            st = rkx_drvright(buf[0] != 0);
        } else if (code == IOCTL_REXK_PROCEXIT) {
            rkx_drvright(0);
            rkx_pn_exit();
        } else if (code == IOCTL_REXK_PCILIST && buf && s->Parameters.DeviceIoControl.OutputBufferLength >= 4) {
            ULONG cap = s->Parameters.DeviceIoControl.OutputBufferLength, need = pci_list(buf, cap);
            info = need;
            if (need > cap) { info = 4 + ((cap - 4) / 68) * 68; st = STATUS_BUFFER_OVERFLOW; }
        } else st = STATUS_INVALID_DEVICE_REQUEST;
    }
    irp->IoStatus.Status = st;
    irp->IoStatus.Information = info;
    nt_IoCompleteRequest(irp, IO_NO_INCREMENT);
    return st;
}

/* ---- start: as the service "RexK" (DriverEntry) or, when the kernel loaded
 * REXK.SYS only as the import of a driver started before it (a driver started
 * at boot), at the first call through its table (rk_lazy, from the jump
 * table of tools/mkrexk.py) ---- */
static volatile LONG g_ready;                                 /* 0 not yet, 1 starting, 2 ready */
typedef KIRQL (NTAPI *t_irql)(VOID);
static void setup(void)
{
    LARGE_INTEGER due; t_irql irql;
    g_ntos = image_of((PVOID)nt_ExAllocatePool);
    g_hal = image_of((PVOID)rk_READ_PORT_ULONG);
    if (!g_ntos || !g_hal) {                                   /* nothing can be found: every call stops */
        int k;
        for (k = 0; k < rk_count; k++) if (rk_kind[k] != 'D') rk_slot[k] = (PVOID)rk_absent;
        return;
    }
    rkx_init(host_of);
    irql = (t_irql)host_of("KeGetCurrentIrql");
    if (!irql || irql() == PASSIVE_LEVEL) read_services();   /* reads a file: PASSIVE_LEVEL only */
    fill_table();
    late_data();
    nt_KeInitializeTimer(&g_tick_timer);
    nt_KeInitializeDpc(&g_tick_dpc, tick_dpc, NULL);
    due.QuadPart = -100000;
    tick_dpc(NULL, NULL, NULL, NULL);
    (void)due;
}
void __cdecl rk_lazy(void)
{
    if (g_ready == 2) return;
    if (__sync_val_compare_and_swap(&g_ready, 0, 1) == 0) { setup(); g_ready = 2; return; }
    while (g_ready != 2) ;                                     /* another processor is starting it */
}

NTSTATUS NTAPI DriverEntry(PDRIVER_OBJECT drv, PUNICODE_STRING reg)
{
    UNICODE_STRING dn, ln; PDEVICE_OBJECT dev; int i, n;
    (void)reg;
    rk_lazy();
    if (!g_ntos || !g_hal) return STATUS_UNSUCCESSFUL;
    nt_RtlInitUnicodeString(&dn, L"\\Device\\RexK");
    nt_RtlInitUnicodeString(&ln, L"\\DosDevices\\RexK");
    if (NT_SUCCESS(nt_IoCreateDevice(drv, 0, &dn, FILE_DEVICE_UNKNOWN, 0, FALSE, &dev))) nt_IoCreateSymbolicLink(&ln, &dn);
    /* As many entries as this system's DRIVER_OBJECT has, by its own Size: 28 since Windows 2000, 22 on NT 3.1.  The header's 28 there wrote six
     * addresses behind the object, over whatever lay next in the kernel's memory: STOP 1E or 0A at another time and place on every computer
     * (found by ages2001 with WINVBE 1.3 and 1.4 on NT 3.1, 256 MB). */
    n = ((int)*(PUSHORT)((PUCHAR)drv + 2) - (int)((PUCHAR)&drv->MajorFunction[0] - (PUCHAR)drv)) / (int)sizeof(drv->MajorFunction[0]);
    for (i = 0; i <= IRP_MJ_MAXIMUM_FUNCTION && i < n; i++) drv->MajorFunction[i] = rk_dispatch;
    /* no DriverUnload: drivers bound to REXK may still run */
    return STATUS_SUCCESS;
}
