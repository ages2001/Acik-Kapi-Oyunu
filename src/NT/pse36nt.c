/*
 * pse36nt.c - PSE36NT: the RAM above 4 GB as a disk with paging files on Windows NT 3.1 - 4.0, 2000 and XP (x86)
 *
 * Copyright (C) 2026 Retro Driver Consortium
 * Initial development by ages2001
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * Windows NT 3.1 - 4.0, and Windows 2000 / XP with their standard (non-PAE) kernel, use at
 * most the first 4 GB of physical memory. On a machine with more RAM the rest (remapped above
 * 4 GB by the chipset) stays unused.
 * PSE36NT turns it into a RAM disk, formatted at every start, that holds the paging files:
 *   - by default one FAT32 volume X: over all of that memory (also across holes between
 *     ranges), with a folder PF01, PF02, ... per paging file. Each paging file is at most
 *     4095 MB (the x86 limit of NT 3.1 - XP), at most 16 in all; the driver writes them into
 *     Session Manager's PagingFiles list at every start, before Session Manager reads it,
 *     sized to the volume it has just made. NT 3.1 - 4.0 need a FAT32 file system driver for
 *     this volume (FATWIN, which PSE36SET installs there); Windows 2000 / XP have their own.
 *   - with SingleVolume = 0, the earlier layout: up to 8 FAT16 disks of up to 2047 MB from
 *     R: on, which need no FAT32 driver; PagingFiles is not touched then.
 * This source is built twice by tools/mkdrv.sh: from src/NT as a 3.10 image for NT 3.1 - 4.0,
 * and from src/2KXP32 (which includes it) as a 5.0 image for Windows 2000 / XP.
 *
 * How the memory is reached
 *   PSE-36 (CPUID.1:EDX[17]): with CR4.PSE = 1 and CR4.PAE = 0 a page-directory entry with
 *   PS = 1 maps a 4 MB page, and its bits 13..(M-20) carry physical address bits 32..(M-1)
 *   (M = MAXPHYADDR, at most 40). One page-directory entry of a 4 MB-aligned piece of system
 *   address space that this driver owns (inside an allocation of its own) is the window.
 *   For each piece of a transfer (at most 64 KB, never across a 4 MB page) the driver, with
 *   interrupts off and holding its window lock:
 *     - sets CR4.PSE on this processor if it is clear (NT 3.x does not use large pages);
 *       a kernel running with PAE (ntkrnlpa.exe / ntkrpamp.exe) is refused at start-up;
 *     - saves the window's PDE in the current address space (self-map C0300000h), writes
 *       the large-page PDE for the target 4 MB page (present, writable, accessed, dirty,
 *       write-back, not global) and runs INVLPG;
 *     - copies;
 *     - restores the saved PDE and runs INVLPG again.
 *   Nothing else ever touches the window's addresses, the PDE is back to its own value as
 *   soon as the piece is done, and no other processor sees the large page, so this works in
 *   any thread and process context and needs no worker thread, affinity or IRQL calls.
 *
 * Where the memory is (first source that has any, clipped to MAXPHYADDR, 4 MB pages)
 *   1. the registry values BaseMB / SizeMB under Parameters;
 *   2. the BIOS E820 map that NTDETECT.COM of Windows 2000 and later (also the NTCPUPAE
 *      loader pair) stores under HARDWARE\DESCRIPTION\System\MultifunctionAdapter\<n>,
 *      Identifier "ACPI BIOS": the usable (type 1) ranges at and above 4 GB;
 *   3. SMBIOS type 19 (Memory Array Mapped Address) ranges at and above 4 GB.
 *   Every 4 MB page is then checked (two dwords written to each page, then read back), and a
 *   range ends at the first page that does not keep them. Memory that NT itself uses (below
 *   4 GB) is never touched.
 *
 * Registry (HKLM\System\CurrentControlSet\Services\PSE36NT\Parameters, all optional)
 *   BaseMB       REG_DWORD  physical start in MB (>= 4096); default: from E820 / SMBIOS
 *   SizeMB       REG_DWORD  how much to use in MB; default: all of it
 *   SingleVolume REG_DWORD  1 (default): one FAT32 volume; 0: FAT16 disks as below
 *   PagingFiles  REG_DWORD  1 (default): put paging files on the FAT32 volume; 0: leave the
 *                           paging-file list alone
 *   DriveLetter  REG_DWORD  drive letter, 'X' = 0x58 by default ('R' with SingleVolume = 0);
 *                           a letter in use is skipped
 *   DiskSizeMB   REG_DWORD  SingleVolume = 0: size of each disk in MB (16 - 2047, default 2047)
 *   MaxDisks     REG_DWORD  SingleVolume = 0: at most this many disks (1 - 8, default 8)
 *   Status       REG_SZ     written by the driver: what it found and made
 *   TotalMB      REG_DWORD  written by the driver: MB in the disks (0 if it did not start);
 *                           PSE36UI shows it next to the RAM size in System Properties
 */

#include <ntddk.h>
#include <ntdddisk.h>
#include <ntddstor.h>

/* ---- the exports used, by their NT 3.1 names (no 3.5+ fastcall or tagged variants) ------ */
VOID     NTAPI p_IoCompleteRequest(PIRP, CCHAR)                  __asm__("_IoCompleteRequest@8");
PVOID    NTAPI p_ExAllocatePool(POOL_TYPE, ULONG)                __asm__("_ExAllocatePool@8");
VOID     NTAPI p_ExFreePool(PVOID)                               __asm__("_ExFreePool@4");
PVOID    NTAPI p_MmAllocateNonCachedMemory(ULONG)                __asm__("_MmAllocateNonCachedMemory@4");
PVOID    NTAPI p_MmMapIoSpace(PHYSICAL_ADDRESS, ULONG, ULONG)    __asm__("_MmMapIoSpace@16");
VOID     NTAPI p_MmUnmapIoSpace(PVOID, ULONG)                    __asm__("_MmUnmapIoSpace@8");
PVOID    NTAPI p_MmMapLockedPages(PMDL, KPROCESSOR_MODE)         __asm__("_MmMapLockedPages@8");
NTSTATUS NTAPI p_IoCreateDevice(PDRIVER_OBJECT, ULONG, PUNICODE_STRING, ULONG, ULONG, BOOLEAN, PDEVICE_OBJECT*)
                                                                 __asm__("_IoCreateDevice@28");
NTSTATUS NTAPI p_IoCreateSymbolicLink(PUNICODE_STRING, PUNICODE_STRING) __asm__("_IoCreateSymbolicLink@8");
NTSTATUS NTAPI p_ZwOpenKey(PHANDLE, ACCESS_MASK, POBJECT_ATTRIBUTES) __asm__("_ZwOpenKey@12");
NTSTATUS NTAPI p_ZwCreateKey(PHANDLE, ACCESS_MASK, POBJECT_ATTRIBUTES, ULONG, PUNICODE_STRING, ULONG, PULONG)
                                                                 __asm__("_ZwCreateKey@28");
NTSTATUS NTAPI p_ZwQueryValueKey(HANDLE, PUNICODE_STRING, KEY_VALUE_INFORMATION_CLASS, PVOID, ULONG, PULONG)
                                                                 __asm__("_ZwQueryValueKey@24");
NTSTATUS NTAPI p_ZwSetValueKey(HANDLE, PUNICODE_STRING, ULONG, ULONG, PVOID, ULONG) __asm__("_ZwSetValueKey@24");
NTSTATUS NTAPI p_ZwClose(HANDLE)                                 __asm__("_ZwClose@4");
VOID     NTAPI p_KeQuerySystemTime(PLARGE_INTEGER)               __asm__("_KeQuerySystemTime@4");
VOID     NTAPI p_ExSystemTimeToLocalTime(PLARGE_INTEGER, PLARGE_INTEGER) __asm__("_ExSystemTimeToLocalTime@8");
VOID     NTAPI p_RtlTimeToTimeFields(PLARGE_INTEGER, PTIME_FIELDS) __asm__("_RtlTimeToTimeFields@8");
ULONG    __cdecl p_DbgPrint(PCSTR, ...)                          __asm__("_DbgPrint");

#define P36_MAXDISKS   8
#define P36_PIECE      0x10000u          /* bytes copied per window mapping (interrupts off) */
#define P36_4M         0x400000u
#define FOUR_GB        0x100000000ull

typedef struct { ULONGLONG off, len, phys; } P36_SEG;   /* disk bytes [off, off+len) at phys */
#define P36_MAXSEG 32
#define P36_MAXPF  16

typedef struct _P36_DISK {
    ULONGLONG bytes;
    ULONG     sizeMB;
    ULONG     fat32;
    ULONG     nseg;
    P36_SEG   seg[P36_MAXSEG];
    WCHAR     letter;
} P36_DISK;

typedef struct _P36_EXT {                /* device extension */
    P36_DISK *disk;
} P36_EXT;

static P36_DISK  g_disk[P36_MAXDISKS];
static ULONG     g_ndisk;
static ULONG     g_win;                  /* 4 MB-aligned window address */
static volatile ULONG *g_pde;            /* its PDE through the self-map */
static ULONG     g_himask;               /* PDE bits 13.. for address bits 32..(M-1) */
static volatile LONG g_lock;
static char      g_status[768];
static ULONGLONG g_meta;                 /* end of the FAT32 format's metadata on X: */

typedef struct { ULONGLONG lo, hi; } P36_RANGE;
#define P36_MAXRNG 32
static P36_RANGE g_rng[P36_MAXRNG];
static ULONG     g_nrng;
static ULONGLONG g_lim;                  /* 1 << MAXPHYADDR */

/* ---------------------------------------------------------------- small C runtime ------- */
static void m_copy(void *d, const void *s, ULONG n)
{
    if (!(n & 3)) { n >>= 2; __asm__ __volatile__("cld; rep movsl" : "+D"(d), "+S"(s), "+c"(n) :: "memory"); }
    else          __asm__ __volatile__("cld; rep movsb" : "+D"(d), "+S"(s), "+c"(n) :: "memory");
}
static void m_zero(void *d, ULONG n)
{
    unsigned char *p = d; while (n--) *p++ = 0;
}
static void m_scat(char *d, const char *s) { while (*d) d++; while ((*d++ = *s++)) ; }
static void m_sdec(char *d, ULONG v)
{
    char t[12]; int i = 0; do { t[i++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (*d) d++;
    while (i) *d++ = t[--i];
    *d = 0;
}
static void m_shex(char *d, ULONGLONG v)
{
    static const char hx[] = "0123456789ABCDEF"; int i;
    while (*d) d++;
    *d++ = '0'; *d++ = 'x';
    for (i = 36; i >= 0; i -= 4) *d++ = hx[(v >> i) & 15];
    *d = 0;
}

/* ---------------------------------------------------------------- CPU ------------------- */
static void cpuid(ULONG leaf, ULONG *a, ULONG *b, ULONG *c, ULONG *d)
{
    __asm__ __volatile__("cpuid" : "=a"(*a), "=b"(*b), "=c"(*c), "=d"(*d) : "a"(leaf), "c"(0));
}
static int has_cpuid(void)
{
    ULONG f1, f2;
    __asm__ __volatile__("pushfl; popl %0; movl %0,%1; xorl $0x200000,%0; pushl %0; popfl;"
                         "pushfl; popl %0; pushl %1; popfl" : "=&r"(f1), "=&r"(f2));
    return ((f1 ^ f2) & 0x200000) != 0;
}

/* Copy between a buffer and physical memory above 4 GB through the PSE-36 window. */
static void p36_xfer(ULONGLONG phys, UCHAR *buf, ULONG len, int to_phys)
{
    while (len) {
        ULONGLONG page = phys & ~(ULONGLONG)(P36_4M - 1);
        ULONG off = (ULONG)(phys - page);
        ULONG n = P36_PIECE - (off & (P36_PIECE - 1));
        ULONG pde, save, fl, cr4;
        if (n > len) n = len;
        pde = (ULONG)page | (ULONG)(((page >> 32) << 13) & g_himask) | 0xE3; /* P RW A D PS */
        __asm__ __volatile__("pushfl; popl %0; cli" : "=r"(fl) :: "memory");
        while (__sync_lock_test_and_set(&g_lock, 1)) __asm__ __volatile__("pause");
        __asm__ __volatile__("movl %%cr4,%0" : "=r"(cr4));
        if (!(cr4 & 0x10)) __asm__ __volatile__("movl %0,%%cr4" :: "r"(cr4 | 0x10) : "memory");
        save = *g_pde;
        *g_pde = pde;
        __asm__ __volatile__("invlpg (%0)" :: "r"(g_win) : "memory");
        if (to_phys) m_copy((void *)(g_win + off), buf, n);
        else         m_copy(buf, (void *)(g_win + off), n);
        *g_pde = save;
        __asm__ __volatile__("invlpg (%0)" :: "r"(g_win) : "memory");
        __asm__ __volatile__("invlpg (%0)" :: "r"(g_win + off) : "memory");
        __sync_lock_release(&g_lock);
        __asm__ __volatile__("pushl %0; popfl" :: "r"(fl) : "memory", "cc");
        phys += n; buf += n; len -= n;
    }
}

/* bytes of a disk to or from buf, through its segments */
static void disk_io(P36_DISK *d, ULONGLONG off, UCHAR *buf, ULONG len, int write)
{
    ULONG i = 0;
    while (len) {
        ULONG n;
        while (i < d->nseg && off >= d->seg[i].off + d->seg[i].len) i++;
        if (i >= d->nseg) return;
        n = (ULONG)(d->seg[i].off + d->seg[i].len - off < len ? d->seg[i].off + d->seg[i].len - off : len);
        p36_xfer(d->seg[i].phys + (off - d->seg[i].off), buf, n, write);
        off += n; buf += n; len -= n;
    }
}

static const UCHAR g_zero[4096];
static void disk_zero(P36_DISK *d, ULONGLONG off, ULONGLONG len)
{
    while (len) {
        ULONG n = len < sizeof(g_zero) ? (ULONG)len : sizeof(g_zero);
        disk_io(d, off, (UCHAR *)g_zero, n, 1);
        off += n; len -= n;
    }
}

/* ---------------------------------------------------------------- memory ranges --------- */
static void rng_add(ULONGLONG lo, ULONGLONG hi)          /* [lo, hi), kept above 4 GB, 4 MB pages */
{
    if (lo < FOUR_GB) lo = FOUR_GB;
    if (hi > g_lim) hi = g_lim;
    lo = (lo + P36_4M - 1) & ~(ULONGLONG)(P36_4M - 1);
    hi &= ~(ULONGLONG)(P36_4M - 1);
    if (hi > lo && g_nrng < P36_MAXRNG) { g_rng[g_nrng].lo = lo; g_rng[g_nrng].hi = hi; g_nrng++; }
}

static void rng_sort_merge(void)
{
    ULONG i, j, n = 0;
    for (i = 1; i < g_nrng; i++)                          /* insertion sort by start */
        for (j = i; j && g_rng[j].lo < g_rng[j - 1].lo; j--) {
            P36_RANGE x = g_rng[j]; g_rng[j] = g_rng[j - 1]; g_rng[j - 1] = x;
        }
    for (i = 0; i < g_nrng; i++) {
        if (n && g_rng[i].lo <= g_rng[n - 1].hi) {
            if (g_rng[i].hi > g_rng[n - 1].hi) g_rng[n - 1].hi = g_rng[i].hi;
        } else g_rng[n++] = g_rng[i];
    }
    g_nrng = n;
}

/* SMBIOS type 19; the structure table may itself lie above 4 GB (SMBIOS 3 entry point) */
static ULONG smbios_ranges(void)
{
    PHYSICAL_ADDRESS pa; UCHAR *f, *t, *p, *e; ULONG i, n = 0, tlen = 0, pool = 0;
    ULONGLONG taddr = 0;
    pa.QuadPart = 0xF0000;
    f = p_MmMapIoSpace(pa, 0x10000, 1);
    if (!f) return 0;
    for (i = 0; i + 32 <= 0x10000; i += 16) {
        if (f[i] == '_' && f[i+1] == 'S' && f[i+2] == 'M' && f[i+3] == '3' && f[i+4] == '_') {
            tlen = *(ULONG *)(f + i + 12); taddr = *(ULONGLONG *)(f + i + 16); break;   /* SMBIOS 3 */
        }
        if (f[i] == '_' && f[i+1] == 'S' && f[i+2] == 'M' && f[i+3] == '_' &&
            f[i+16] == '_' && f[i+17] == 'D' && f[i+18] == 'M' && f[i+19] == 'I') {
            tlen = *(USHORT *)(f + i + 22); taddr = *(ULONG *)(f + i + 24); break;      /* SMBIOS 2 */
        }
    }
    p_MmUnmapIoSpace(f, 0x10000);
    if (!taddr || !tlen || tlen > 0x100000 || taddr + tlen > g_lim) return 0;
    if (taddr + tlen <= FOUR_GB) {
        pa.QuadPart = (LONGLONG)taddr;
        t = p_MmMapIoSpace(pa, tlen, 1);
    } else {
        t = p_ExAllocatePool(NonPagedPool, tlen); pool = 1;
        if (t) p36_xfer(taddr, t, tlen, 0);
    }
    if (!t) return 0;
    p = t; e = t + tlen;
    while (p + 4 <= e && p[0] != 127) {
        UCHAR type = p[0], len = p[1]; UCHAR *q;
        if (len < 4 || p + len > e) break;
        if (type == 19 && len >= 15) {
            ULONGLONG lo = *(ULONG *)(p + 4), hi = *(ULONG *)(p + 8);
            if (lo == 0xFFFFFFFFu && len >= 31) {
                lo = *(ULONGLONG *)(p + 15); hi = *(ULONGLONG *)(p + 23) + 1;
            } else { lo <<= 10; hi = (hi + 1) << 10; }
            if (hi > lo) { rng_add(lo, hi); n++; }
        }
        q = p + len;                                    /* skip the string set (ends 00 00) */
        while (q + 1 < e && (q[0] || q[1])) q++;
        p = q + 2;
    }
    if (pool) p_ExFreePool(t); else p_MmUnmapIoSpace(t, tlen);
    return n;
}

/* ---------------------------------------------------------------- registry -------------- */
static HANDLE g_par;

static ULONG reg_dword(const WCHAR *name, ULONG def)
{
    UNICODE_STRING n; UCHAR b[sizeof(KEY_VALUE_PARTIAL_INFORMATION) + 8]; ULONG got;
    KEY_VALUE_PARTIAL_INFORMATION *v = (KEY_VALUE_PARTIAL_INFORMATION *)b;
    if (!g_par) return def;
    RtlInitUnicodeString(&n, name);
    if (p_ZwQueryValueKey(g_par, &n, KeyValuePartialInformation, b, sizeof(b), &got) < 0) return def;
    if (v->Type != REG_DWORD || v->DataLength != 4) return def;
    return *(ULONG *)v->Data;
}
static void reg_status(void)
{
    UNICODE_STRING n; WCHAR w[512]; ULONG i;
    if (!g_par) return;
    for (i = 0; g_status[i] && i < 511; i++) w[i] = (WCHAR)(UCHAR)g_status[i];
    w[i] = 0;
    RtlInitUnicodeString(&n, L"Status");
    p_ZwSetValueKey(g_par, &n, 0, REG_SZ, w, (i + 1) * sizeof(WCHAR));
}
static void reg_set_dword(const WCHAR *name, ULONG v)
{
    UNICODE_STRING n;
    if (!g_par) return;
    RtlInitUnicodeString(&n, name);
    p_ZwSetValueKey(g_par, &n, 0, REG_DWORD, &v, 4);
}

/* E820 map stored by NTDETECT.COM (Windows 2000 and later, and the NTCPUPAE loader pair):
   HARDWARE\DESCRIPTION\System\MultifunctionAdapter\<n>, Identifier "ACPI BIOS",
   Configuration Data = CM_FULL_RESOURCE_DESCRIPTOR (32 bytes) + ACPI_BIOS_MULTI_NODE
   { RsdtAddress (8), Count (8), { Base (8), Length (8), Type (4), Reserved (4) } [Count] } */
static ULONG e820_ranges(void)
{
    WCHAR path[] = L"\\Registry\\Machine\\HARDWARE\\DESCRIPTION\\System\\MultifunctionAdapter\\00";
    ULONG plen = sizeof(path) / sizeof(WCHAR) - 3, k, got, found = 0;
    UCHAR *b = p_ExAllocatePool(PagedPool, 16384);
    KEY_VALUE_PARTIAL_INFORMATION *v = (KEY_VALUE_PARTIAL_INFORMATION *)b;
    if (!b) return 0;
    for (k = 0; k < 32 && !found; k++) {
        UNICODE_STRING us, vn; OBJECT_ATTRIBUTES oa; HANDLE h; WCHAR *id; ULONG j;
        static const WCHAR want[] = L"ACPI BIOS";
        if (k < 10) { path[plen] = (WCHAR)(L'0' + k); path[plen + 1] = 0; }
        else { path[plen] = (WCHAR)(L'0' + k / 10); path[plen + 1] = (WCHAR)(L'0' + k % 10); }
        RtlInitUnicodeString(&us, path);
        InitializeObjectAttributes(&oa, &us, OBJ_CASE_INSENSITIVE, NULL, NULL);
        if (p_ZwOpenKey(&h, KEY_READ, &oa) < 0) continue;
        RtlInitUnicodeString(&vn, L"Identifier");
        if (p_ZwQueryValueKey(h, &vn, KeyValuePartialInformation, b, 16384, &got) >= 0 &&
            v->Type == REG_SZ && v->DataLength >= sizeof(want) - 2) {
            id = (WCHAR *)v->Data;
            for (j = 0; want[j] && id[j] == want[j]; j++) ;
            if (!want[j]) {
                RtlInitUnicodeString(&vn, L"Configuration Data");
                if (p_ZwQueryValueKey(h, &vn, KeyValuePartialInformation, b, 16384, &got) >= 0 &&
                    v->DataLength >= 32 + 16) {
                    UCHAR *d = v->Data + 32;
                    ULONG cnt = *(ULONG *)(d + 8), i;
                    if (*(ULONG *)(d + 12) == 0 && cnt <= (v->DataLength - 32 - 16) / 24) {
                        for (i = 0; i < cnt; i++) {
                            UCHAR *e = d + 16 + 24 * i;
                            ULONGLONG base = *(ULONGLONG *)e, len = *(ULONGLONG *)(e + 8);
                            if (*(ULONG *)(e + 16) == 1 && len) rng_add(base, base + len);
                        }
                        found = 1 + cnt;
                    }
                }
            }
        }
        p_ZwClose(h);
    }
    p_ExFreePool(b);
    return found;
}

/* Two dwords in each 4 MB page: written everywhere first, then read back, so a page that
   does not exist, does not keep data or shows another page's data ends its range. */
static ULONGLONG p36_probe(void)
{
    ULONG i, v[2], w[2]; ULONGLONG pg, cut = 0;
    for (i = 0; i < g_nrng; i++)
        for (pg = g_rng[i].lo; pg < g_rng[i].hi; pg += P36_4M) {
            v[0] = (ULONG)(pg >> 22) ^ 0x5A3CC3A5u; v[1] = ~v[0];
            p36_xfer(pg, (UCHAR *)&v[0], 4, 1);
            p36_xfer(pg + P36_4M - 4, (UCHAR *)&v[1], 4, 1);
        }
    for (i = 0; i < g_nrng; i++)
        for (pg = g_rng[i].lo; pg < g_rng[i].hi; pg += P36_4M) {
            v[0] = (ULONG)(pg >> 22) ^ 0x5A3CC3A5u; v[1] = ~v[0];
            p36_xfer(pg, (UCHAR *)&w[0], 4, 0);
            p36_xfer(pg + P36_4M - 4, (UCHAR *)&w[1], 4, 0);
            if (w[0] != v[0] || w[1] != v[1]) {
                cut += g_rng[i].hi - pg;
                g_rng[i].hi = pg;
                break;
            }
        }
    return cut;
}

/* ---------------------------------------------------------------- formats --------------- */
/* FAT16, no partition table (SingleVolume = 0), at most 2047 MB */
static void fat16_format(P36_DISK *d, ULONG serial)
{
    UCHAR s[512]; ULONG tot = (ULONG)(d->bytes / 512), spc, fat, clus;
    for (spc = 1; spc < 64; spc <<= 1)                  /* fewest sectors per cluster */
        if ((tot - 1 - 32) / spc < 65525 - 8) break;
    for (;;) {                                          /* FAT size for that cluster count */
        clus = (tot - 1 - 32) / spc;
        fat = (clus + 2) * 2 / 512 + 1;
        if ((tot - 1 - 32 - 2 * fat) / spc < 65525) break;
        spc <<= 1;
    }
    m_zero(s, 512);
    s[0] = 0xEB; s[1] = 0x3C; s[2] = 0x90;
    m_copy(s + 3, "PSE36NT ", 8);
    *(USHORT *)(s + 11) = 512;  s[13] = (UCHAR)spc;  *(USHORT *)(s + 14) = 1;  s[16] = 2;
    *(USHORT *)(s + 17) = 512;                          /* root entries (32 sectors) */
    if (tot < 65536) *(USHORT *)(s + 19) = (USHORT)tot; else *(ULONG *)(s + 32) = tot;
    s[21] = 0xF8; *(USHORT *)(s + 22) = (USHORT)fat;
    *(USHORT *)(s + 24) = 32; *(USHORT *)(s + 26) = 64; /* geometry: 64 heads x 32 sectors */
    s[36] = 0x80; s[38] = 0x29; *(ULONG *)(s + 39) = serial;
    m_copy(s + 43, "PSE36 DISK ", 11); m_copy(s + 54, "FAT16   ", 8);
    s[62] = 0xF4; s[63] = 0xEB; s[64] = 0xFD;           /* boot code: hlt ; jmp $-1 */
    s[510] = 0x55; s[511] = 0xAA;
    disk_io(d, 0, s, 512, 1);
    disk_zero(d, 512, (ULONGLONG)(2 * fat + 32) * 512); /* both FATs and the root directory */
    m_zero(s, 512);
    s[0] = 0xF8; s[1] = 0xFF; s[2] = 0xFF; s[3] = 0xFF;
    disk_io(d, 512, s, 4, 1);
    disk_io(d, (ULONGLONG)(1 + fat) * 512, s, 4, 1);
    m_copy(s, "PSE36 DISK ", 11); s[11] = 0x08;         /* volume label entry */
    disk_io(d, (ULONGLONG)(1 + 2 * fat) * 512, s, 32, 1);
}

/* FAT32, no partition table, any size up to 2 TB (cluster size as Windows' FORMAT picks it:
   4 KB up to 8 GB, 8 KB to 16 GB, 16 KB to 32 GB, 32 KB above). The root directory holds the
   label and the folders PF01 .. PFnn (npf), one cluster each, for the paging files.
   Returns the bytes free for files. */
static USHORT g_fdate = 0x5C21, g_ftime;               /* FAT date and time of the folders */
static void fat_stamp(UCHAR *e)                         /* creation, access and write times */
{
    *(USHORT *)(e + 14) = g_ftime; *(USHORT *)(e + 16) = g_fdate; *(USHORT *)(e + 18) = g_fdate;
    *(USHORT *)(e + 22) = g_ftime; *(USHORT *)(e + 24) = g_fdate;
}

static ULONGLONG fat32_format(P36_DISK *d, ULONG serial, ULONG npf)
{
    UCHAR s[1024]; ULONG tot = (ULONG)(d->bytes / 512), spc, fat, clus, data, i, cb;
    ULONGLONG fat0;
    /* 32 KB clusters, the largest every FAT32 driver takes: the disk holds a few huge paging
       files, which a FAT driver allocates one FAT entry at a time at every start, so 32 KB
       clusters mean an eighth of the FAT entries of 4 KB ones (a 4 GB paging file: 131,072
       instead of 1,048,576) and a FAT of an eighth of the size. Smaller only while FAT32's
       minimum of 65,525 clusters (with a margin) is not reached. */
    for (spc = 64; ; spc >>= 1) {
        fat = (((tot - 32) / spc + 2) * 4 + 511) / 512; /* a little more than needed */
        data = 32 + 2 * fat;
        clus = (tot - data) / spc;
        if (spc == 1 || clus >= 65525 + 64) break;
    }
    cb = spc * 512;

    disk_zero(d, 0, 32 * 512);                          /* reserved area */
    m_zero(s, 512);
    s[0] = 0xEB; s[1] = 0x58; s[2] = 0x90;
    m_copy(s + 3, "PSE36NT ", 8);
    *(USHORT *)(s + 11) = 512; s[13] = (UCHAR)spc; *(USHORT *)(s + 14) = 32; s[16] = 2;
    s[21] = 0xF8;
    *(USHORT *)(s + 24) = 32; *(USHORT *)(s + 26) = 64;
    *(ULONG *)(s + 32) = tot;
    *(ULONG *)(s + 36) = fat;                           /* BPB_FATSz32 */
    *(ULONG *)(s + 44) = 2;                             /* root directory cluster */
    *(USHORT *)(s + 48) = 1;                            /* FSInfo sector */
    *(USHORT *)(s + 50) = 6;                            /* backup boot sector */
    s[64] = 0x80; s[66] = 0x29; *(ULONG *)(s + 67) = serial;
    m_copy(s + 71, "PSE36 DISK ", 11); m_copy(s + 82, "FAT32   ", 8);
    s[90] = 0xF4; s[91] = 0xEB; s[92] = 0xFD;           /* boot code: hlt ; jmp $-1 */
    s[510] = 0x55; s[511] = 0xAA;
    disk_io(d, 0, s, 512, 1);
    disk_io(d, 6 * 512, s, 512, 1);
    m_zero(s, 512);                                     /* FSInfo */
    *(ULONG *)(s + 0) = 0x41615252u; *(ULONG *)(s + 484) = 0x61417272u;
    *(ULONG *)(s + 488) = clus - 1 - npf; *(ULONG *)(s + 492) = 3 + npf;
    *(ULONG *)(s + 508) = 0xAA550000u;
    disk_io(d, 1 * 512, s, 512, 1);
    disk_io(d, 7 * 512, s, 512, 1);
    m_zero(s, 512);
    *(ULONG *)(s + 508) = 0xAA550000u;                  /* sectors 2 and 8: signature only */
    disk_io(d, 2 * 512, s, 512, 1);
    disk_io(d, 8 * 512, s, 512, 1);

    disk_zero(d, 32 * 512, (ULONGLONG)2 * fat * 512);   /* both FATs */
    m_zero(s, 512);                                     /* entries 0, 1, root, folders */
    *(ULONG *)(s + 0) = 0x0FFFFFF8u; *(ULONG *)(s + 4) = 0x0FFFFFFFu; *(ULONG *)(s + 8) = 0x0FFFFFFFu;
    for (i = 0; i < npf; i++) *(ULONG *)(s + 12 + 4 * i) = 0x0FFFFFFFu;
    fat0 = 32 * 512;
    disk_io(d, fat0, s, 12 + 4 * npf, 1);
    disk_io(d, fat0 + (ULONGLONG)fat * 512, s, 12 + 4 * npf, 1);

    disk_zero(d, (ULONGLONG)data * 512, (ULONGLONG)(1 + npf) * cb);  /* root and folders */
    g_meta = (ULONGLONG)data * 512 + (ULONGLONG)(1 + npf) * cb;
    m_zero(s, sizeof(s));
    m_copy(s, "PSE36 DISK ", 11); s[11] = 0x08; fat_stamp(s);   /* volume label */
    for (i = 0; i < npf; i++) {                         /* PFnn, cluster 3 + i */
        UCHAR *e = s + 32 + 32 * i;
        m_copy(e, "PF00       ", 11); e[2] = (UCHAR)('0' + (i + 1) / 10); e[3] = (UCHAR)('0' + (i + 1) % 10);
        e[11] = 0x10; fat_stamp(e);
        *(USHORT *)(e + 20) = (USHORT)((3 + i) >> 16); *(USHORT *)(e + 26) = (USHORT)(3 + i);
    }
    disk_io(d, (ULONGLONG)data * 512, s, 32 + 32 * npf, 1);
    for (i = 0; i < npf; i++) {                         /* "." and ".." */
        m_zero(s, 64);
        m_copy(s, ".          ", 11); s[11] = 0x10; fat_stamp(s); fat_stamp(s + 32);
        *(USHORT *)(s + 20) = (USHORT)((3 + i) >> 16); *(USHORT *)(s + 26) = (USHORT)(3 + i);
        m_copy(s + 32, "..         ", 11); s[43] = 0x10;   /* parent = root: cluster 0 */
        disk_io(d, (ULONGLONG)data * 512 + (ULONGLONG)(1 + i) * cb, s, 64, 1);
    }
    return (ULONGLONG)(clus - 1 - npf) * cb;
}

/* ---------------------------------------------------------------- paging files ---------- */
/* Session Manager's PagingFiles (REG_MULTI_SZ, "path [min [max]]" per string) is read after
   the system drivers have started. Entries of earlier starts ("?:\PFnn\pagefile.sys") are
   taken out, the others kept; then one entry per folder is added (npf may be 0). */
#define MMKEY L"\\Registry\\Machine\\System\\CurrentControlSet\\Control\\Session Manager\\Memory Management"
static int pf_ours(const WCHAR *e)
{
    static const WCHAR t[] = L"\\pagefile.sys";
    ULONG j;
    if (!e[0] || e[1] != L':' || e[2] != L'\\' || (e[3] | 32) != L'p' || (e[4] | 32) != L'f' ||
        e[5] < L'0' || e[5] > L'9' || e[6] < L'0' || e[6] > L'9') return 0;
    for (j = 0; t[j]; j++) {
        WCHAR c = e[7 + j];
        if (c >= L'A' && c <= L'Z') c |= 32;
        if (c != t[j]) return 0;
    }
    return e[7 + j] == 0 || e[7 + j] == L' ';
}

static ULONG pf_others(void)                            /* paging files that are not ours */
{
    OBJECT_ATTRIBUTES oa; UNICODE_STRING us, vn; HANDLE h; ULONG got, n = 0, i;
    UCHAR *b = p_ExAllocatePool(PagedPool, 8192);
    KEY_VALUE_PARTIAL_INFORMATION *v = (KEY_VALUE_PARTIAL_INFORMATION *)b;
    if (!b) return 0;
    RtlInitUnicodeString(&us, MMKEY);
    InitializeObjectAttributes(&oa, &us, OBJ_CASE_INSENSITIVE, NULL, NULL);
    if (p_ZwOpenKey(&h, KEY_READ, &oa) >= 0) {
        RtlInitUnicodeString(&vn, L"PagingFiles");
        if (p_ZwQueryValueKey(h, &vn, KeyValuePartialInformation, b, 8192 - 4, &got) >= 0 && v->Type == REG_MULTI_SZ) {
            WCHAR *w = (WCHAR *)v->Data; ULONG cnt = v->DataLength / 2;
            for (i = 0; i < cnt && w[i]; ) {
                if (!pf_ours(w + i)) n++;
                while (i < cnt && w[i]) i++;
                i++;
            }
        }
        p_ZwClose(h);
    }
    p_ExFreePool(b);
    return n;
}

static void w_dec(WCHAR *d, ULONG v)
{
    WCHAR t[12]; int i = 0; do { t[i++] = (WCHAR)(L'0' + v % 10); v /= 10; } while (v);
    while (*d) d++;
    while (i) *d++ = t[--i];
    *d = 0;
}

static NTSTATUS pf_write(WCHAR letter, ULONG npf, const ULONG *mb)
{
    OBJECT_ATTRIBUTES oa; UNICODE_STRING us, vn; HANDLE h; ULONG got, i, o = 0, cnt; NTSTATUS st;
    UCHAR *b = p_ExAllocatePool(PagedPool, 16384);
    KEY_VALUE_PARTIAL_INFORMATION *v = (KEY_VALUE_PARTIAL_INFORMATION *)b;
    WCHAR *out;
    if (!b) return STATUS_INSUFFICIENT_RESOURCES;
    out = (WCHAR *)(b + 8192);
    RtlInitUnicodeString(&us, MMKEY);
    InitializeObjectAttributes(&oa, &us, OBJ_CASE_INSENSITIVE, NULL, NULL);
    st = p_ZwOpenKey(&h, KEY_READ | KEY_WRITE, &oa);
    if (st < 0) { p_ExFreePool(b); return st; }
    RtlInitUnicodeString(&vn, L"PagingFiles");
    if (p_ZwQueryValueKey(h, &vn, KeyValuePartialInformation, b, 8192 - 4, &got) >= 0 && v->Type == REG_MULTI_SZ) {
        WCHAR *w = (WCHAR *)v->Data;
        cnt = v->DataLength / 2;
        for (i = 0; i < cnt && w[i]; ) {                /* keep the others */
            ULONG s0 = i;
            while (i < cnt && w[i]) i++;
            if (!pf_ours(w + s0) && o + (i - s0) + 1 < 3000) { m_copy(out + o, w + s0, (i - s0) * 2); o += i - s0; out[o++] = 0; }
            i++;
        }
    }
    for (i = 0; i < npf; i++) {                         /* X:\PFnn\pagefile.sys size size */
        WCHAR *e = out + o; ULONG k;
        e[0] = letter;
        m_copy(e + 1, L":\\PF00\\pagefile.sys ", 21 * 2);      /* 20 characters and the 0 */
        e[5] = (WCHAR)(L'0' + (i + 1) / 10); e[6] = (WCHAR)(L'0' + (i + 1) % 10);
        w_dec(e, mb[i]);
        for (k = 0; e[k]; k++) ;
        e[k++] = L' '; e[k] = 0;
        w_dec(e, mb[i]);
        while (out[o]) o++;
        o++;
    }
    out[o++] = 0;
    if (o == 1) out[o++] = 0;                           /* empty list: two terminators */
    st = p_ZwSetValueKey(h, &vn, 0, REG_MULTI_SZ, out, o * 2);
    p_ZwClose(h);
    p_ExFreePool(b);
    return st;
}

/* ---------------------------------------------------------------- IRPs ------------------ */
static NTSTATUS done(PIRP irp, NTSTATUS st, ULONG info)
{
    irp->IoStatus.Status = st; irp->IoStatus.Information = info;
    p_IoCompleteRequest(irp, IO_NO_INCREMENT);
    return st;
}

#include "p36hib.c"

static NTSTATUS NTAPI p36_createclose(PDEVICE_OBJECT dev, PIRP irp)
{
    (void)dev; return done(irp, STATUS_SUCCESS, 0);
}

static NTSTATUS NTAPI p36_rw(PDEVICE_OBJECT dev, PIRP irp)
{
    P36_DISK *d = ((P36_EXT *)dev->DeviceExtension)->disk;
    PIO_STACK_LOCATION sp = IoGetCurrentIrpStackLocation(irp);
    ULONGLONG off = (ULONGLONG)sp->Parameters.Read.ByteOffset.QuadPart;
    ULONG len = sp->Parameters.Read.Length;
    UCHAR *buf;
    if ((off | len) & 511 || off + len > d->bytes) return done(irp, STATUS_INVALID_PARAMETER, 0);
    if (!len) return done(irp, STATUS_SUCCESS, 0);
    if (!irp->MdlAddress) return done(irp, STATUS_INVALID_PARAMETER, 0);
    buf = (irp->MdlAddress->MdlFlags & (MDL_MAPPED_TO_SYSTEM_VA | MDL_SOURCE_IS_NONPAGED_POOL))
          ? irp->MdlAddress->MappedSystemVa : p_MmMapLockedPages(irp->MdlAddress, KernelMode);
    if (!buf) return done(irp, STATUS_INSUFFICIENT_RESOURCES, 0);
    if (hb_on && d == &g_disk[0]) {
        int r = hb_request(irp, off, len, buf, sp->MajorFunction == IRP_MJ_WRITE);
        if (r <= 0) return r ? irp->IoStatus.Status : STATUS_PENDING;
    }
    disk_io(d, off, buf, len, sp->MajorFunction == IRP_MJ_WRITE);
    return done(irp, STATUS_SUCCESS, len);
}

static NTSTATUS NTAPI p36_ioctl(PDEVICE_OBJECT dev, PIRP irp)
{
    P36_DISK *d = ((P36_EXT *)dev->DeviceExtension)->disk;
    PIO_STACK_LOCATION sp = IoGetCurrentIrpStackLocation(irp);
    ULONG out = sp->Parameters.DeviceIoControl.OutputBufferLength;
    PVOID b = irp->AssociatedIrp.SystemBuffer;
    switch (sp->Parameters.DeviceIoControl.IoControlCode) {
    case IOCTL_DISK_GET_DRIVE_GEOMETRY: {
        DISK_GEOMETRY *g = b;
        if (out < sizeof(*g)) return done(irp, STATUS_BUFFER_TOO_SMALL, 0);
        g->Cylinders.QuadPart = (LONGLONG)(d->bytes / (64 * 32 * 512));
        g->MediaType = FixedMedia; g->TracksPerCylinder = 64;
        g->SectorsPerTrack = 32; g->BytesPerSector = 512;
        return done(irp, STATUS_SUCCESS, sizeof(*g));
    }
    case IOCTL_DISK_GET_PARTITION_INFO: {
        PARTITION_INFORMATION *p = b;
        if (out < sizeof(*p)) return done(irp, STATUS_BUFFER_TOO_SMALL, 0);
        m_zero(p, sizeof(*p));
        p->PartitionLength.QuadPart = (LONGLONG)d->bytes;
        p->PartitionType = d->fat32 ? PARTITION_FAT32_XINT13 : d->bytes >= 32u * 1024 * 1024 ? PARTITION_HUGE : PARTITION_FAT_16;
        p->PartitionNumber = 1; p->RecognizedPartition = TRUE;
        return done(irp, STATUS_SUCCESS, sizeof(*p));
    }
    case IOCTL_DISK_GET_PARTITION_INFO_EX: {            /* Windows 2000 / XP */
        PARTITION_INFORMATION_EX *p = b;
        if (out < sizeof(*p)) return done(irp, STATUS_BUFFER_TOO_SMALL, 0);
        m_zero(p, sizeof(*p));
        p->PartitionStyle = PARTITION_STYLE_MBR;
        p->PartitionLength.QuadPart = (LONGLONG)d->bytes;
        p->PartitionNumber = 1;
        p->Mbr.PartitionType = d->fat32 ? PARTITION_FAT32_XINT13 : d->bytes >= 32u * 1024 * 1024 ? PARTITION_HUGE : PARTITION_FAT_16;
        p->Mbr.RecognizedPartition = TRUE;
        return done(irp, STATUS_SUCCESS, sizeof(*p));
    }
    case IOCTL_DISK_GET_LENGTH_INFO: {
        GET_LENGTH_INFORMATION *l = b;
        if (out < sizeof(*l)) return done(irp, STATUS_BUFFER_TOO_SMALL, 0);
        l->Length.QuadPart = (LONGLONG)d->bytes;
        return done(irp, STATUS_SUCCESS, sizeof(*l));
    }
    case IOCTL_DISK_GET_DRIVE_GEOMETRY_EX: {
        DISK_GEOMETRY_EX *g = b;
        ULONG sz = (ULONG)(sizeof(DISK_GEOMETRY) + sizeof(LARGE_INTEGER));
        if (out < sz) return done(irp, STATUS_BUFFER_TOO_SMALL, 0);
        g->Geometry.Cylinders.QuadPart = (LONGLONG)(d->bytes / (64 * 32 * 512));
        g->Geometry.MediaType = FixedMedia; g->Geometry.TracksPerCylinder = 64;
        g->Geometry.SectorsPerTrack = 32; g->Geometry.BytesPerSector = 512;
        g->DiskSize.QuadPart = (LONGLONG)d->bytes;
        return done(irp, STATUS_SUCCESS, sz);
    }
    case IOCTL_STORAGE_GET_HOTPLUG_INFO: {
        STORAGE_HOTPLUG_INFO *h = b;
        if (out < sizeof(*h)) return done(irp, STATUS_BUFFER_TOO_SMALL, 0);
        m_zero(h, sizeof(*h)); h->Size = sizeof(*h);
        return done(irp, STATUS_SUCCESS, sizeof(*h));
    }
    case IOCTL_DISK_CHECK_VERIFY:
    case IOCTL_STORAGE_CHECK_VERIFY:
    case IOCTL_STORAGE_CHECK_VERIFY2:
    case IOCTL_DISK_IS_WRITABLE:
    case IOCTL_DISK_VERIFY:
        return done(irp, STATUS_SUCCESS, 0);
    }
    return done(irp, STATUS_INVALID_DEVICE_REQUEST, 0);
}

static NTSTATUS NTAPI p36_ok(PDEVICE_OBJECT dev, PIRP irp)   /* flush, shutdown */
{
    (void)dev; return done(irp, STATUS_SUCCESS, 0);
}

#ifdef P36_2KXP
/* Windows 2000 / XP: a paging file is only created after its disk agreed to carry one
   (IRP_MN_DEVICE_USAGE_NOTIFICATION, DeviceUsageTypePaging, passed down by the file system);
   an unhandled PnP IRP would fail with STATUS_INVALID_DEVICE_REQUEST and NtCreatePagingFile
   with it. Every other PnP IRP keeps the status it came with (STATUS_NOT_SUPPORTED). */
static NTSTATUS NTAPI p36_pnp(PDEVICE_OBJECT dev, PIRP irp)
{
    PIO_STACK_LOCATION sp = IoGetCurrentIrpStackLocation(irp);
    NTSTATUS st = irp->IoStatus.Status;
    if (hb_pnp(dev, irp, &st)) return st;
    if (sp->MinorFunction == IRP_MN_DEVICE_USAGE_NOTIFICATION &&
        sp->Parameters.UsageNotification.Type == DeviceUsageTypePaging) st = STATUS_SUCCESS;
    irp->IoStatus.Status = st;
    p_IoCompleteRequest(irp, IO_NO_INCREMENT);
    return st;
}
#endif

/* ---------------------------------------------------------------- set-up ---------------- */
static NTSTATUS p36_device(PDRIVER_OBJECT drv, ULONG i, WCHAR *first)
{
    WCHAR dn[24] = L"\\Device\\PSE36Disk0", ln[16] = L"\\DosDevices\\X:";
    UNICODE_STRING dname, lname; PDEVICE_OBJECT dev; NTSTATUS st;
    dn[17] = (WCHAR)(L'0' + i);
    RtlInitUnicodeString(&dname, dn);
    st = p_IoCreateDevice(drv, sizeof(P36_EXT), &dname, FILE_DEVICE_DISK, 0, FALSE, &dev);
    if (st < 0) return st;
    ((P36_EXT *)dev->DeviceExtension)->disk = &g_disk[i];
    dev->Flags |= DO_DIRECT_IO;
    dev->AlignmentRequirement = 0;
    dev->Flags &= ~DO_DEVICE_INITIALIZING;
    RtlInitUnicodeString(&lname, ln);
    for (; *first <= L'Z'; (*first)++) {                /* first free drive letter */
        ln[12] = *first;
        if (p_IoCreateSymbolicLink(&lname, &dname) >= 0) { g_disk[i].letter = (*first)++; break; }
    }
    return STATUS_SUCCESS;
}

static void st_range(const char *what)
{
    ULONG i;
    m_scat(g_status, what);
    for (i = 0; i < g_nrng; i++) {
        m_scat(g_status, i ? ", " : " ");
        m_shex(g_status, g_rng[i].lo); m_scat(g_status, "-"); m_shex(g_status, g_rng[i].hi);
    }
}

NTSTATUS NTAPI DriverEntry(PDRIVER_OBJECT drv, PUNICODE_STRING regpath)
{
    ULONG a, b, c, d, maxphy = 36, i, disksz, maxd, total, cr4, cap, single, pagefiles = 0;
    ULONG pfmb[P36_MAXPF];
    ULONGLONG base, cut;
    OBJECT_ATTRIBUTES oa; UNICODE_STRING pn; HANDLE svc = 0; ULONG disp;
    WCHAR letter;
    LARGE_INTEGER now;
    UCHAR *win;
    const char *src;

    g_status[0] = 0;
    InitializeObjectAttributes(&oa, regpath, OBJ_CASE_INSENSITIVE, NULL, NULL);
    if (p_ZwOpenKey(&svc, KEY_READ, &oa) >= 0) {
        RtlInitUnicodeString(&pn, L"Parameters");
        InitializeObjectAttributes(&oa, &pn, OBJ_CASE_INSENSITIVE, svc, NULL);
        if (p_ZwCreateKey(&g_par, KEY_READ | KEY_WRITE, &oa, 0, NULL, 0, &disp) < 0) g_par = 0;
    }
    reg_set_dword(L"TotalMB", 0);

    /* CPU: CPUID, PSE (EDX bit 3) and PSE-36 (EDX bit 17); MAXPHYADDR from 80000008h */
    if (!has_cpuid()) { m_scat(g_status, "no CPUID"); goto fail; }
    cpuid(0, &a, &b, &c, &d);
    if (a < 1) { m_scat(g_status, "no CPUID leaf 1"); goto fail; }
    cpuid(1, &a, &b, &c, &d);
    if (!(d & (1u << 3)) || !(d & (1u << 17))) { m_scat(g_status, "CPU without PSE-36"); goto fail; }
    __asm__ __volatile__("movl %%cr4,%0" : "=r"(cr4));
    if (cr4 & 0x20) {
        m_scat(g_status, "Windows runs the PAE kernel; start it without PAE (boot.ini /NOPAE)");
        goto fail;
    }
    cpuid(0x80000000u, &a, &b, &c, &d);
    if (a >= 0x80000008u && a < 0x80000100u) { cpuid(0x80000008u, &a, &b, &c, &d); maxphy = a & 0xFF; }
    if (maxphy > 40) maxphy = 40;                       /* PSE-36 carries bits 32..39 at most */
    if (maxphy < 33) { m_scat(g_status, "MAXPHYADDR below 33"); goto fail; }
    g_himask = ((1u << (maxphy - 32)) - 1) << 13;
    g_lim = 1ull << maxphy;

    /* the window: a 4 MB-aligned piece of an 8 MB allocation of our own */
    win = p_MmAllocateNonCachedMemory(2 * P36_4M);
    if (!win) { m_scat(g_status, "no system address space for the window"); goto fail; }
    g_win = ((ULONG)win + P36_4M - 1) & ~(P36_4M - 1);
    g_pde = (volatile ULONG *)(0xC0300000u + (g_win >> 22) * 4);

    /* memory above 4 GB: registry, else the E820 map, else SMBIOS type 19 */
    base = (ULONGLONG)reg_dword(L"BaseMB", 0) << 20;
    cap = reg_dword(L"SizeMB", 0);
    if (base) {
        if (base < FOUR_GB || !cap) { m_scat(g_status, "BaseMB below 4096 or SizeMB missing"); goto fail; }
        rng_add(base, base + ((ULONGLONG)cap << 20));
        src = "registry";
    } else if (e820_ranges() && g_nrng) {
        src = "E820";
    } else {
        g_nrng = 0;
        smbios_ranges();
        src = "SMBIOS";
    }
    rng_sort_merge();
    if (!g_nrng) {
        m_scat(g_status, "no memory above 4 GB below 2^"); m_sdec(g_status, maxphy);
        m_scat(g_status, " (E820, SMBIOS type 19); set BaseMB / SizeMB"); goto fail;
    }
    if (cap && !reg_dword(L"BaseMB", 0)) {              /* SizeMB alone: use at most that much */
        ULONGLONG left = (ULONGLONG)cap << 20;
        for (i = 0; i < g_nrng; i++) {
            ULONGLONG sz = g_rng[i].hi - g_rng[i].lo;
            if (sz > left) { g_rng[i].hi = g_rng[i].lo + (left & ~(ULONGLONG)(P36_4M - 1)); sz = g_rng[i].hi - g_rng[i].lo; }
            left -= sz;
        }
    }
    cut = p36_probe();

    /* disks */
    single = reg_dword(L"SingleVolume", 1) != 0;
    letter = (WCHAR)reg_dword(L"DriveLetter", single ? 'X' : 'R');
    if (letter >= L'a' && letter <= L'z') letter -= 32;
    if (letter < L'C' || letter > L'Z') letter = single ? L'X' : L'R';
    p_KeQuerySystemTime(&now);
    {   /* local date and time for the FAT entries (default 2026-01-01 00:00) */
        LARGE_INTEGER lt; TIME_FIELDS tf;
        p_ExSystemTimeToLocalTime(&now, &lt);
        p_RtlTimeToTimeFields(&lt, &tf);
        if (tf.Year >= 1980 && tf.Year <= 2107) {
            g_fdate = (USHORT)(((tf.Year - 1980) << 9) | (tf.Month << 5) | tf.Day);
            g_ftime = (USHORT)((tf.Hour << 11) | (tf.Minute << 5) | (tf.Second / 2));
        }
    }
    drv->MajorFunction[IRP_MJ_CREATE] = p36_createclose;
    drv->MajorFunction[IRP_MJ_CLOSE] = p36_createclose;
    drv->MajorFunction[IRP_MJ_READ] = p36_rw;
    drv->MajorFunction[IRP_MJ_WRITE] = p36_rw;
    drv->MajorFunction[IRP_MJ_DEVICE_CONTROL] = p36_ioctl;
    drv->MajorFunction[IRP_MJ_FLUSH_BUFFERS] = p36_ok;
    drv->MajorFunction[IRP_MJ_SHUTDOWN] = p36_ok;
#ifdef P36_2KXP
    drv->MajorFunction[IRP_MJ_PNP] = p36_pnp;          /* 0x1B: past the end of NT 3.x's table */
#endif

    total = 0; g_ndisk = 0;
    if (single) {
        /* one FAT32 volume over every range, in address order */
        P36_DISK *k = &g_disk[0];
        ULONGLONG off = 0, freeb;
        ULONG npf = 0, others = 0, left;
        for (i = 0; i < g_nrng && k->nseg < P36_MAXSEG; i++) {
            ULONGLONG len = g_rng[i].hi - g_rng[i].lo;
            if (off + len > 0x1FFFFFC00000ull) len = 0x1FFFFFC00000ull - off;   /* < 2 TB */
            if (!len) break;
            k->seg[k->nseg].off = off; k->seg[k->nseg].len = len; k->seg[k->nseg].phys = g_rng[i].lo;
            k->nseg++; off += len;
        }
        k->bytes = off;
        k->sizeMB = (ULONG)(off >> 20);
        if (k->sizeMB < 64) { m_scat(g_status, "less than 64 MB above 4 GB"); goto fail; }
        k->fat32 = 1;
        pagefiles = reg_dword(L"PagingFiles", 1) != 0;
        if (pagefiles) {                                /* how many folders: 4095 MB each */
            others = pf_others();
            npf = (k->sizeMB + 4094) / 4095;
            if (npf > P36_MAXPF - (others < P36_MAXPF ? others : P36_MAXPF)) npf = P36_MAXPF - (others < P36_MAXPF ? others : P36_MAXPF);
        }
        freeb = fat32_format(k, now.LowPart, npf);
        if (p36_device(drv, 0, &letter) < 0) { m_scat(g_status, "device not created"); goto fail; }
        g_ndisk = 1;
        total = k->sizeMB;
        /* the paging files: what is free on the volume, less 2 MB, in pieces of at most
           4095 MB; a piece under 16 MB is left out */
        left = (ULONG)(freeb >> 20);
        left = left > 2 ? left - 2 : 0;
        for (i = 0; i < npf; i++) {
            pfmb[i] = left > 4095 ? 4095 : left;
            left -= pfmb[i];
            if (pfmb[i] < 16) break;
        }
        npf = i;
        if (pagefiles) pf_write(g_disk[0].letter, npf, pfmb);
        hb_init(drv, regpath, 1, g_meta);

        m_scat(g_status, "PSE36NT 1.0: ");
        { char l[2]; l[0] = (char)g_disk[0].letter; l[1] = 0; m_scat(g_status, l); }
        m_scat(g_status, ": "); m_sdec(g_status, total); m_scat(g_status, " MB FAT32, ");
        if (pagefiles) {
            ULONG sum = 0; for (i = 0; i < npf; i++) sum += pfmb[i];
            m_sdec(g_status, npf); m_scat(g_status, " paging file(s), ");
            m_sdec(g_status, sum); m_scat(g_status, " MB");
            if (others) { m_scat(g_status, " (+"); m_sdec(g_status, others); m_scat(g_status, " elsewhere)"); }
        } else m_scat(g_status, "paging files not managed");
        m_scat(g_status, ", MAXPHYADDR "); m_sdec(g_status, maxphy); m_scat(g_status, ";");
    } else {
        /* FAT16 disks of at most 2047 MB, each inside one range */
        disksz = reg_dword(L"DiskSizeMB", 2047);
        if (disksz < 16) disksz = 16;
        if (disksz > 2047) disksz = 2047;
        maxd = reg_dword(L"MaxDisks", P36_MAXDISKS);
        if (maxd < 1) maxd = 1;
        if (maxd > P36_MAXDISKS) maxd = P36_MAXDISKS;
        for (i = 0; i < g_nrng && g_ndisk < maxd; i++) {
            base = g_rng[i].lo;
            while (g_ndisk < maxd && base + (16u << 20) <= g_rng[i].hi) {
                P36_DISK *k = &g_disk[g_ndisk];
                ULONGLONG left = (g_rng[i].hi - base) >> 20;
                k->sizeMB = left < disksz ? (ULONG)left : disksz;
                k->sizeMB &= ~3u;                           /* whole 4 MB pages */
                k->bytes = (ULONGLONG)k->sizeMB << 20;
                k->nseg = 1; k->seg[0].off = 0; k->seg[0].len = k->bytes; k->seg[0].phys = base;
                fat16_format(k, now.LowPart + g_ndisk);
                if (p36_device(drv, g_ndisk, &letter) < 0) { i = g_nrng; break; }
                base += k->bytes;
                total += k->sizeMB;
                g_ndisk++;
            }
        }
        if (g_ndisk) hb_init(drv, regpath, 0, 0);
        m_scat(g_status, "PSE36NT 1.0: ");
        m_sdec(g_status, g_ndisk); m_scat(g_status, " FAT16 disk(s), ");
        m_sdec(g_status, total); m_scat(g_status, " MB, MAXPHYADDR ");
        m_sdec(g_status, maxphy); m_scat(g_status, ";");
        for (i = 0; i < g_ndisk; i++) {
            char l[2]; l[0] = (char)g_disk[i].letter; l[1] = 0;
            m_scat(g_status, " ");
            m_scat(g_status, g_disk[i].letter ? l : "-"); m_scat(g_status, ": ");
            m_sdec(g_status, g_disk[i].sizeMB); m_scat(g_status, " MB at ");
            m_shex(g_status, g_disk[i].seg[0].phys); m_scat(g_status, ";");
        }
    }
    m_scat(g_status, " memory from "); st_range(src);
    if (cut) { m_scat(g_status, "; "); m_sdec(g_status, (ULONG)(cut >> 20)); m_scat(g_status, " MB failed the check"); }
    p_DbgPrint("%s\n", g_status);
    reg_status();
    reg_set_dword(L"TotalMB", total);
    if (g_par) p_ZwClose(g_par);
    if (svc) p_ZwClose(svc);
    return g_ndisk ? STATUS_SUCCESS : STATUS_NO_SUCH_DEVICE;

fail:
    if (reg_dword(L"SingleVolume", 1) && reg_dword(L"PagingFiles", 1))
        pf_write(0, 0, pfmb);                           /* no volume: none of ours in the list */
    {
        char t[300]; t[0] = 0;
        m_scat(t, "PSE36NT 1.0: not started: "); m_scat(t, g_status);
        m_copy(g_status, t, 300);
    }
    p_DbgPrint("%s\n", g_status);
    reg_status();
    if (g_par) p_ZwClose(g_par);
    if (svc) p_ZwClose(svc);
    return STATUS_NO_SUCH_DEVICE;
}
