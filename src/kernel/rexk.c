/*
 * RetroExtender - REXK.SYS: the kernel-mode layer.
 *
 * Copyright (C) 2026 ages2001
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
extern const unsigned char rk_kind[];          /* 'F' function, 'D' data */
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
    (void)m; (void)force;
    if (!in || !out) return STATUS_INVALID_PARAMETER;
    n = nt_RtlLengthSecurityDescriptor(in);
    c = nt_ExAllocatePool(t, n);
    if (!c) return STATUS_INSUFFICIENT_RESOURCES;
    rk_memcpy(c, in, n);
    *out = c;
    return STATUS_SUCCESS;
}
VOID NTAPI rk_impl_SeReleaseSecurityDescriptor(PSECURITY_DESCRIPTOR sd, KPROCESSOR_MODE m, BOOLEAN force)
{ (void)m; (void)force; if (sd) nt_ExFreePool(sd); }
NTSTATUS NTAPI rk_impl_RtlGetSaclSecurityDescriptor(PSECURITY_DESCRIPTOR sd, PBOOLEAN present, PACL *acl, PBOOLEAN def)
{ (void)sd; if (present) *present = FALSE; if (acl) *acl = NULL; if (def) *def = FALSE; return STATUS_SUCCESS; }
BOOLEAN NTAPI rk_impl_IoIsWdmVersionAvailable(UCHAR major, UCHAR minor) { (void)major; (void)minor; return FALSE; }
BOOLEAN NTAPI rk_impl_PsGetVersion(PULONG maj, PULONG min, PULONG build, PUNICODE_STRING csd)
{
    PULONG nb = (PULONG)host_of("NtBuildNumber");
    if (maj) *maj = 3;
    if (min) *min = 10;
    if (build) *build = nb ? (*nb & 0x3FFF) : 528;
    if (csd) csd->Length = 0;
    return FALSE;                                            /* a free build */
}

/* PsGetCurrentProcessId: the process id field of the current EPROCESS.  Its
 * place differs between versions; REXLDR tells REXK a process id of its own
 * (IOCTL_REXK_CALIBRATE) and REXK finds that number in its EPROCESS. */
static LONG g_pidoff = -1;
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
        if (!rk_strcmp(a, rk_name[k])) return rk_kind[k] == 'D' ? (PVOID)rk_data[k] : rk_slot[k];
    return host_of(a);
}

/* _snwprintf: %s %ls %ws (wide), %S %hs (narrow), %c %d %i %u %x %X %p %%,
 * flags '-' '0', width, precision for strings, 'l' / 'h' / 'I64' sizes */
static int put_w(PWCHAR o, size_t cap, size_t *at, WCHAR c) { if (*at < cap) o[*at] = c; (*at)++; return 0; }
int __cdecl rk_impl__snwprintf(PWCHAR o, size_t cap, PCWSTR f, ...)
{
    va_list ap; size_t at = 0;
    va_start(ap, f);
    while (*f) {
        int left = 0, zero = 0, width = 0, prec = -1, longs = 0, narrow = 0, q64 = 0;
        if (*f != '%') { put_w(o, cap, &at, *f++); continue; }
        f++;
        if (*f == '%') { put_w(o, cap, &at, *f++); continue; }
        for (;; f++) { if (*f == '-') left = 1; else if (*f == '0') zero = 1; else break; }
        if (*f == '*') { width = va_arg(ap, int); f++; } else while (*f >= '0' && *f <= '9') width = width * 10 + (*f++ - '0');
        if (*f == '.') { f++; prec = 0; if (*f == '*') { prec = va_arg(ap, int); f++; } else while (*f >= '0' && *f <= '9') prec = prec * 10 + (*f++ - '0'); }
        for (;;) {
            if (*f == 'l' || *f == 'w') { longs = 1; f++; }
            else if (*f == 'h') { narrow = 1; f++; }
            else if (f[0] == 'I' && f[1] == '6' && f[2] == '4') { q64 = 1; f += 3; }
            else break;
        }
        if (*f == 's' || *f == 'S') {
            int wide = (*f == 's') ? !narrow : longs;
            const void *s = va_arg(ap, const void *); int n = 0, i;
            if (!s) { s = L"(null)"; wide = 1; }
            if (wide) { const WCHAR *w = s; while (w[n] && (prec < 0 || n < prec)) n++; }
            else { const char *c = s; while (c[n] && (prec < 0 || n < prec)) n++; }
            if (!left) for (i = n; i < width; i++) put_w(o, cap, &at, L' ');
            for (i = 0; i < n; i++) put_w(o, cap, &at, wide ? ((const WCHAR *)s)[i] : (WCHAR)(UCHAR)((const char *)s)[i]);
            if (left) for (i = n; i < width; i++) put_w(o, cap, &at, L' ');
            f++;
        } else if (*f == 'c') {
            put_w(o, cap, &at, (WCHAR)va_arg(ap, int)); f++;
        } else if (*f == 'd' || *f == 'i' || *f == 'u' || *f == 'x' || *f == 'X' || *f == 'p') {
            unsigned long long v; int neg = 0, base = (*f == 'x' || *f == 'X' || *f == 'p') ? 16 : 10, n = 0, i;
            WCHAR d[24]; const char *dig = (*f == 'X' || *f == 'p') ? "0123456789ABCDEF" : "0123456789abcdef";
            if (q64) v = va_arg(ap, unsigned long long); else v = va_arg(ap, unsigned int);
            if ((*f == 'd' || *f == 'i')) {
                if (q64 && (long long)v < 0) { neg = 1; v = (unsigned long long)(-(long long)v); }
                else if (!q64 && (int)v < 0) { neg = 1; v = (unsigned int)(-(int)v); }
            }
            if (*f == 'p') { width = 8; zero = 1; }
            do { d[n++] = (WCHAR)dig[v % base]; v /= base; } while (v && n < 22);
            if (neg) width--;
            if (!left && !zero) for (i = n; i < width; i++) put_w(o, cap, &at, L' ');
            if (neg) put_w(o, cap, &at, L'-');
            if (!left && zero) for (i = n; i < width; i++) put_w(o, cap, &at, L'0');
            while (n) put_w(o, cap, &at, d[--n]);
            f++;
        } else if (*f) {
            put_w(o, cap, &at, *f++);
        }
    }
    va_end(ap);
    if (at < cap) { o[at] = 0; return (int)at; }
    return -1;                                               /* truncated: no terminating zero, as msvcrt */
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
    { "_snwprintf", (PVOID)rk_impl__snwprintf },
};
/* a name REXK neither has nor finds: REXLDR /PREPSYS does not point a driver
 * at REXK when one of its imports would end here (REXK's export list says
 * what is implemented; the system's table is read at load time) */
static VOID NTAPI rk_absent(VOID) { nt_KeBugCheckEx(0x52455800 /* 'REX' */, 0, 0, 0, 0); }

static void fill_table(void)
{
    int k, i;
    for (k = 0; k < rk_count; k++) {
        PVOID p = NULL;
        for (i = 0; i < (int)(sizeof g_impl / sizeof g_impl[0]); i++)
            if (!rk_strcmp(rk_name[k], g_impl[i].n)) { p = g_impl[i].f; break; }
        if (rk_kind[k] == 'D') {
            PVOID h = host_of(rk_name[k]);
            if (h) rk_memcpy(rk_data[k], h, 16);
            if (!rk_strcmp(rk_name[k], "KeTickCount")) g_tick_slot = k;
            continue;
        }
        if (!p) p = host_of(rk_name[k]);
        rk_slot[k] = p ? p : (PVOID)rk_absent;
    }
}

/* ---- the device: REXLDR's calibration of PsGetCurrentProcessId ---- */
#define IOCTL_REXK_CALIBRATE CTL_CODE(FILE_DEVICE_UNKNOWN, 0x900, METHOD_BUFFERED, FILE_ANY_ACCESS)
#define IOCTL_REXK_VERSION   CTL_CODE(FILE_DEVICE_UNKNOWN, 0x901, METHOD_BUFFERED, FILE_ANY_ACCESS)
static UCHAR g_cand[0x100];                                  /* offsets / 4 still possible */
static int g_calls;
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
            if (s->Parameters.DeviceIoControl.OutputBufferLength >= 4) { buf[0] = (ULONG)g_pidoff; info = 4; }
        } else if (code == IOCTL_REXK_VERSION && buf && s->Parameters.DeviceIoControl.OutputBufferLength >= 4) {
            buf[0] = 0x00010000UL; info = 4;
        } else st = STATUS_INVALID_DEVICE_REQUEST;
    }
    irp->IoStatus.Status = st;
    irp->IoStatus.Information = info;
    nt_IoCompleteRequest(irp, IO_NO_INCREMENT);
    return st;
}

NTSTATUS NTAPI DriverEntry(PDRIVER_OBJECT drv, PUNICODE_STRING reg)
{
    UNICODE_STRING dn, ln; PDEVICE_OBJECT dev; LARGE_INTEGER due; int i;
    (void)reg;
    g_ntos = image_of((PVOID)nt_ExAllocatePool);
    g_hal = image_of((PVOID)rk_READ_PORT_ULONG);
    if (!g_ntos || !g_hal) return STATUS_UNSUCCESSFUL;
    fill_table();
    nt_KeInitializeTimer(&g_tick_timer);
    nt_KeInitializeDpc(&g_tick_dpc, tick_dpc, NULL);
    due.QuadPart = -100000;
    tick_dpc(NULL, NULL, NULL, NULL);
    (void)due;
    nt_RtlInitUnicodeString(&dn, L"\\Device\\RexK");
    nt_RtlInitUnicodeString(&ln, L"\\DosDevices\\RexK");
    if (NT_SUCCESS(nt_IoCreateDevice(drv, 0, &dn, FILE_DEVICE_UNKNOWN, 0, FALSE, &dev))) nt_IoCreateSymbolicLink(&ln, &dn);
    for (i = 0; i <= IRP_MJ_MAXIMUM_FUNCTION; i++) drv->MajorFunction[i] = rk_dispatch;
    /* no DriverUnload: drivers bound to REXK may still run */
    return STATUS_SUCCESS;
}
