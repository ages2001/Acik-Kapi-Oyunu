/*
 * RetroExtender - REXSHIM: SetupDi / Configuration Manager device lists on
 * systems without Plug and Play (Windows NT 3.x, where REXLDR names REXSHIM
 * for SETUPAPI.DLL and CFGMGR32.DLL).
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
 * Measured with GPU-Z 2.72 on NT 3.1: "Could not enumerate PNP devices. Did
 * you disable the Plug and Play service?" - it finds the graphics card by
 * SetupDiGetClassDevs and the device's properties.
 *
 * The devices are the machine's PCI functions, as REXK.SYS reads them
 * (IOCTL_REXK_PCILIST, configuration mechanism #1), under a root devnode
 * "HTREE\ROOT\0"; a function behind a PCI-to-PCI bridge has the bridge as
 * its parent.  Each device answers as Windows answers for a PCI device that
 * has no driver installed: hardware and compatible ids made from its
 * configuration header, the class and class GUID by its class code, the
 * generic description Windows gives such a device, the vendor's name for
 * the manufacturer, "PCI bus b, device d, function f" as location, bus
 * number and address.  Driver keys and hardware keys do not exist on these
 * systems: the calls answer ERROR_INVALID_DATA / ERROR_KEY_DOES_NOT_EXIST, as
 * Windows does for a device without them.  Without REXK.SYS the list is empty.
 *
 * Device interfaces: disks, CD-ROM drives, floppy drives and volumes (measured:
 * BOOTICE 1.3.4 lists the disks by GUID_DEVINTERFACE_DISK and showed drive A:
 * only).  The interface path is the name the system has for the device -
 * "\\.\PhysicalDrive0", "\\.\D:" - which CreateFile opens as it opens the
 * long names of later systems.  Other interface classes are empty.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI
#ifndef ERROR_INVALID_MACHINENAME
#define ERROR_INVALID_MACHINENAME 0xE0000220UL
#endif
#ifndef ERROR_KEY_DOES_NOT_EXIST
#define ERROR_KEY_DOES_NOT_EXIST 0xE0000204UL
#endif
#ifndef ERROR_NO_SUCH_DEVINST
#define ERROR_NO_SUCH_DEVINST 0xE000020BUL
#endif

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

#define IOCTL_REXK_PCILIST 0x00222408UL   /* CTL_CODE(FILE_DEVICE_UNKNOWN 0x22, 0x902, METHOD_BUFFERED, FILE_ANY_ACCESS) */

typedef struct { BYTE bus, dev, fn, pad; DWORD cfg[16]; } RX102_PCI;
typedef struct {
    WORD ven, did, sven, sdid; BYTE rev, cls, sub, pif; BYTE bus, dev, fn, sec;   /* sec: a bridge's secondary bus */
    int parent;                                                                     /* index, -1: the root */
} RX102_DEV;

#define MAXDEV 256
static RX102_DEV g_dev[MAXDEV]; static int g_ndev = -1;
static CRITICAL_SECTION g_cs; static long volatile g_csinit;

static const GUID G_DISPLAY = { 0x4d36e968, 0xe325, 0x11ce, { 0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18 } };
static const GUID G_SYSTEM  = { 0x4d36e97d, 0xe325, 0x11ce, { 0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18 } };
static const GUID G_HDC     = { 0x4d36e96a, 0xe325, 0x11ce, { 0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18 } };
static const GUID G_SCSI    = { 0x4d36e97b, 0xe325, 0x11ce, { 0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18 } };
static const GUID G_NET     = { 0x4d36e972, 0xe325, 0x11ce, { 0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18 } };
static const GUID G_MEDIA   = { 0x4d36e96c, 0xe325, 0x11ce, { 0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18 } };
static const GUID G_USB     = { 0x36fc9e60, 0xc465, 0x11cf, { 0x80, 0x56, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00 } };
static const GUID G_UNKNOWN = { 0x4d36e97e, 0xe325, 0x11ce, { 0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18 } };   /* "Other devices" */
static const GUID G_BUS_PCI = { 0xc8ebdfb0, 0xb510, 0x11d0, { 0x80, 0xe5, 0x00, 0xa0, 0xc9, 0x25, 0x42, 0xe3 } };

/* ---- the list ---------------------------------------------------------- */
static void load102(void)
{
    HANDLE h; DWORD got = 0, cap = 4 + 512 * sizeof(RX102_PCI); BYTE *b; int i, j;
    g_ndev = 0;
    b = (BYTE *)HeapAlloc(GetProcessHeap(), 0, cap);
    if (!b) return;
    h = CreateFileA("\\\\.\\RexK", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) { rexsh_trace("SetupDi: no REXK.SYS - no devices", NULL, GetLastError(), 0); HeapFree(GetProcessHeap(), 0, b); return; }
    if (!DeviceIoControl(h, IOCTL_REXK_PCILIST, NULL, 0, b, cap, &got, NULL) && GetLastError() != ERROR_MORE_DATA) got = 0;
    CloseHandle(h);
    if (got >= 4) {
        DWORD n = *(DWORD *)b; RX102_PCI *e = (RX102_PCI *)(b + 4);
        if (n > (got - 4) / sizeof(RX102_PCI)) n = (got - 4) / sizeof(RX102_PCI);
        for (i = 0; i < (int)n && g_ndev < MAXDEV; i++) {
            RX102_DEV *d = &g_dev[g_ndev++]; DWORD c = e[i].cfg[2], hdr = (e[i].cfg[3] >> 16) & 0x7F;
            memset(d, 0, sizeof *d);
            d->ven = (WORD)e[i].cfg[0]; d->did = (WORD)(e[i].cfg[0] >> 16);
            d->rev = (BYTE)c; d->pif = (BYTE)(c >> 8); d->sub = (BYTE)(c >> 16); d->cls = (BYTE)(c >> 24);
            if (hdr == 0) { d->sven = (WORD)e[i].cfg[11]; d->sdid = (WORD)(e[i].cfg[11] >> 16); }
            if (hdr == 1) d->sec = (BYTE)(e[i].cfg[6] >> 8);
            d->bus = e[i].bus; d->dev = e[i].dev; d->fn = e[i].fn;
        }
    }
    HeapFree(GetProcessHeap(), 0, b);
    for (i = 0; i < g_ndev; i++) {                          /* parents: the bridge to its bus */
        g_dev[i].parent = -1;
        if (g_dev[i].bus)
            for (j = 0; j < g_ndev; j++)
                if (j != i && g_dev[j].cls == 6 && g_dev[j].sub == 4 && g_dev[j].sec == g_dev[i].bus) { g_dev[i].parent = j; break; }
    }
    rexsh_trace("SetupDi: PCI functions from REXK.SYS", NULL, (DWORD)g_ndev, 0);
}
static void lock102(void)
{
    rexl_cs_once_(&g_csinit, &g_cs);
    EnterCriticalSection(&g_cs);
    if (g_ndev < 0) load102();
}
static void unlock102(void) { LeaveCriticalSection(&g_cs); }

static const GUID *cguid102(const RX102_DEV *d)
{
    switch (d->cls) {
    case 0x03: return &G_DISPLAY;
    case 0x06: case 0x05: case 0x08: return &G_SYSTEM;
    case 0x01: return d->sub == 0x01 ? &G_HDC : &G_SCSI;
    case 0x02: return &G_NET;
    case 0x04: return &G_MEDIA;
    case 0x0C: return d->sub == 0x03 ? &G_USB : &G_SYSTEM;
    }
    return &G_UNKNOWN;
}
static const char *cname102(const RX102_DEV *d)
{
    const GUID *g = cguid102(d);
    if (g == &G_DISPLAY) return "Display";
    if (g == &G_SYSTEM) return "System";
    if (g == &G_HDC) return "hdc";
    if (g == &G_SCSI) return "SCSIAdapter";
    if (g == &G_NET) return "Net";
    if (g == &G_MEDIA) return "MEDIA";
    if (g == &G_USB) return "USB";
    return "Unknown";
}
/* the names Windows gives a PCI function without its own driver */
static const char *desc102(const RX102_DEV *d)
{
    switch (d->cls) {
    case 0x00: return d->sub == 1 ? "Video Controller (VGA Compatible)" : "PCI Device";
    case 0x01:
        switch (d->sub) { case 0x01: return "Standard Dual Channel PCI IDE Controller"; case 0x06: return "Standard SATA AHCI Controller";
                          case 0x08: return "Standard NVM Express Controller"; case 0x00: return "SCSI Controller"; }
        return "Mass Storage Controller";
    case 0x02: return d->sub == 0 ? "Ethernet Controller" : "Network Controller";
    case 0x03: return d->sub == 0 ? "Video Controller (VGA Compatible)" : "Video Controller";
    case 0x04: return d->sub == 3 ? "High Definition Audio Controller" : d->sub == 1 ? "Multimedia Audio Controller" : "Multimedia Controller";
    case 0x05: return "PCI standard RAM Controller";
    case 0x06:
        switch (d->sub) { case 0x00: return "PCI standard host CPU bridge"; case 0x01: return "PCI standard ISA bridge";
                          case 0x04: return "PCI standard PCI-to-PCI bridge"; case 0x80: return "PCI standard bridge"; }
        return "PCI standard bridge";
    case 0x07: return "PCI Simple Communications Controller";
    case 0x08: return "Base System Device";
    case 0x0C:
        switch (d->sub) { case 0x03: return "Universal Serial Bus (USB) Controller"; case 0x05: return "SM Bus Controller";
                          case 0x00: return "IEEE 1394 Host Controller"; }
        return "PCI Serial Bus Controller";
    case 0x0D: return "Wireless Controller";
    }
    return "PCI Device";
}
static const char *vendor102(WORD v)
{
    switch (v) {
    case 0x8086: return "Intel Corporation"; case 0x1022: return "Advanced Micro Devices, Inc."; case 0x1002: return "Advanced Micro Devices, Inc.";
    case 0x10DE: return "NVIDIA"; case 0x15AD: return "VMware, Inc."; case 0x1234: return "QEMU"; case 0x1B36: return "Red Hat, Inc.";
    case 0x1AF4: return "Red Hat, Inc."; case 0x80EE: return "Oracle Corporation"; case 0x10EC: return "Realtek"; case 0x1106: return "VIA Technologies, Inc.";
    case 0x1039: return "Silicon Integrated Systems"; case 0x102B: return "Matrox"; case 0x5333: return "S3"; case 0x1013: return "Cirrus Logic";
    case 0x1414: return "Microsoft"; case 0x14E4: return "Broadcom"; case 0x168C: return "Qualcomm Atheros"; case 0x1B21: return "ASMedia";
    case 0x1912: return "Renesas"; case 0x1033: return "NEC"; case 0x104C: return "Texas Instruments"; case 0x121A: return "3dfx Interactive";
    }
    return "(Standard system devices)";
}

/* ---- disks, drives, volumes: the devices MAXDEV + n -------------------------- */
#define MAXIF 48
enum { IF_NONE, IF_DISK, IF_CDROM, IF_FLOPPY, IF_VOLUME };
typedef struct { int kind, num; char path[24]; } RX102_IF;
static RX102_IF g_if[MAXIF]; static int g_nif;
static const GUID G_DISKDRIVE = { 0x4d36e967, 0xe325, 0x11ce, { 0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18 } };
static const GUID G_CDCLASS   = { 0x4d36e965, 0xe325, 0x11ce, { 0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18 } };
static const GUID G_FDCLASS   = { 0x4d36e980, 0xe325, 0x11ce, { 0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18 } };
static const GUID G_VOLCLASS  = { 0x71a27cdd, 0x812a, 0x11d0, { 0xbe, 0xc7, 0x08, 0x00, 0x2b, 0xe2, 0x09, 0x2f } };
static const BYTE G_IFTAIL[12] = { 0xBF, 0xB6, 0xD0, 0x11, 0x94, 0xF2, 0x00, 0xA0, 0xC9, 0x1E, 0xFB, 0x8B };         /* 53f563xx-b6bf-11d0-94f2-00a0c91efb8b */
static int ifkind102(const GUID *g)
{
    if (!g || memcmp((const BYTE *)g + 4, G_IFTAIL, 12)) return IF_NONE;
    switch (g->Data1) {
    case 0x53f56307UL: return IF_DISK;  case 0x53f56308UL: return IF_CDROM;
    case 0x53f56311UL: return IF_FLOPPY; case 0x53f5630dUL: return IF_VOLUME;
    }
    return IF_NONE;
}
static const GUID *ifclass102(int k) { return k == IF_DISK ? &G_DISKDRIVE : k == IF_CDROM ? &G_CDCLASS : k == IF_FLOPPY ? &G_FDCLASS : &G_VOLCLASS; }
static int addif102(int kind, int num, const char *path)
{
    int i;
    for (i = 0; i < g_nif; i++) if (g_if[i].kind == kind && !lstrcmpiA(g_if[i].path, path)) return i;
    if (g_nif == MAXIF) return -1;
    g_if[g_nif].kind = kind; g_if[g_nif].num = num; lstrcpyA(g_if[g_nif].path, path);
    return g_nif++;
}
/* ---- ids ------------------------------------------------------------------ */
static int instid102(int i, char *b)
{
    RX102_DEV *d;
    if (i < 0) return wsprintfA(b, "HTREE\\ROOT\\0");
    if (i >= MAXDEV) {
        RX102_IF *f = &g_if[i - MAXDEV];
        if (f->kind == IF_VOLUME) return wsprintfA(b, "STORAGE\\VOLUME\\%c", 'A' + f->num);
        return wsprintfA(b, "%s\\%s\\%d", f->kind == IF_FLOPPY ? "FDC" : "IDE", f->kind == IF_DISK ? "DISKDRIVE" : f->kind == IF_CDROM ? "CDROMDRIVE" : "GENERIC_FLOPPY_DRIVE", f->num);
    }
    d = &g_dev[i];
    return wsprintfA(b, "PCI\\VEN_%04X&DEV_%04X&SUBSYS_%04X%04X&REV_%02X\\3&267A616A&0&%02X",
                     d->ven, d->did, d->sdid, d->sven, d->rev, (d->dev << 3) | d->fn);
}
/* a multi-sz list into b; its length in characters with both NULs */
static int hwids102(const RX102_DEV *d, char *b, int compat)
{
    int n = 0;
    if (!compat) {
        n += wsprintfA(b + n, "PCI\\VEN_%04X&DEV_%04X&SUBSYS_%04X%04X&REV_%02X", d->ven, d->did, d->sdid, d->sven, d->rev) + 1;
        n += wsprintfA(b + n, "PCI\\VEN_%04X&DEV_%04X&SUBSYS_%04X%04X", d->ven, d->did, d->sdid, d->sven) + 1;
        n += wsprintfA(b + n, "PCI\\VEN_%04X&DEV_%04X&CC_%02X%02X%02X", d->ven, d->did, d->cls, d->sub, d->pif) + 1;
        n += wsprintfA(b + n, "PCI\\VEN_%04X&DEV_%04X&CC_%02X%02X", d->ven, d->did, d->cls, d->sub) + 1;
    } else {
        n += wsprintfA(b + n, "PCI\\VEN_%04X&DEV_%04X&REV_%02X", d->ven, d->did, d->rev) + 1;
        n += wsprintfA(b + n, "PCI\\VEN_%04X&DEV_%04X", d->ven, d->did) + 1;
        n += wsprintfA(b + n, "PCI\\VEN_%04X&CC_%02X%02X%02X", d->ven, d->cls, d->sub, d->pif) + 1;
        n += wsprintfA(b + n, "PCI\\VEN_%04X&CC_%02X%02X", d->ven, d->cls, d->sub) + 1;
        n += wsprintfA(b + n, "PCI\\VEN_%04X", d->ven) + 1;
        n += wsprintfA(b + n, "PCI\\CC_%02X%02X%02X", d->cls, d->sub, d->pif) + 1;
        n += wsprintfA(b + n, "PCI\\CC_%02X%02X", d->cls, d->sub) + 1;
    }
    b[n++] = 0;
    return n;
}
static int guidstr102(const GUID *g, char *b)
{
    return wsprintfA(b, "{%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}", (unsigned long)g->Data1, g->Data2, g->Data3,
                     g->Data4[0], g->Data4[1], g->Data4[2], g->Data4[3], g->Data4[4], g->Data4[5], g->Data4[6], g->Data4[7]);
}

/* ---- device information sets ------------------------------------------ */
#define SETMAGIC 0x53444552UL   /* "REDS" */
typedef struct { DWORD magic; GUID cls; int hascls; int n; int idx[MAXDEV]; int isif; } RX102_SET;       /* isif: a set of interfaces, one per device */
typedef struct { DWORD cbSize; GUID ClassGuid; DWORD DevInst; ULONG_PTR Reserved; } RX102_DID;

#define DIGCF_DEFAULT_ 0x01
#define DIGCF_PRESENT_ 0x02
#define DIGCF_ALLCLASSES_ 0x04
#define DIGCF_PROFILE_ 0x08
#define DIGCF_DEVICEINTERFACE_ 0x10
/* devnode handles: index + 2 (1: the root) */
#define DN_OF(i) ((DWORD)((i) + 2))
#define IX_OF(dn) ((int)(dn) - 2)

static RX102_SET *set102(HANDLE h)
{
    RX102_SET *s = (RX102_SET *)h;
    if (!s || s == (RX102_SET *)INVALID_HANDLE_VALUE || IsBadReadPtr(s, sizeof(DWORD)) || s->magic != SETMAGIC) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    return s;
}
static RX102_SET *newset102(const GUID *g)
{
    RX102_SET *s = (RX102_SET *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *s);
    if (!s) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    s->magic = SETMAGIC;
    if (g) { s->cls = *g; s->hascls = 1; }
    return s;
}
/* the disks, CD-ROM and floppy drives or volumes that are there, into the set (the caller holds the lock) */
static void drives102(int kind, RX102_SET *s)
{
    int i, k; char pth[24], root[4]; DWORD dr = GetLogicalDrives();
    if (kind == IF_DISK) for (i = 0; i < 16; i++) {
        HANDLE h;
        wsprintfA(pth, "\\\\.\\PhysicalDrive%d", i);
        h = CreateFileA(pth, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        if (h == INVALID_HANDLE_VALUE) { if (GetLastError() == ERROR_ACCESS_DENIED || GetLastError() == ERROR_SHARING_VIOLATION) ; else break; }
        else CloseHandle(h);
        if ((k = addif102(kind, i, pth)) >= 0 && s->n < MAXDEV) s->idx[s->n++] = MAXDEV + k;
    }
    else if (kind) for (i = 0; i < 26; i++) {
        UINT t;
        if (!((dr >> i) & 1)) continue;
        root[0] = (char)('A' + i); root[1] = ':'; root[2] = '\\'; root[3] = 0; t = GetDriveTypeA(root);
        if (kind == IF_CDROM ? t != DRIVE_CDROM : kind == IF_FLOPPY ? (t != DRIVE_REMOVABLE || i > 1) : t != DRIVE_FIXED && !(t == DRIVE_REMOVABLE && i > 1)) continue;
        wsprintfA(pth, "\\\\.\\%c:", 'A' + i);
        if ((k = addif102(kind, i, pth)) >= 0 && s->n < MAXDEV) s->idx[s->n++] = MAXDEV + k;
    }
}
static HANDLE classdevs102(const GUID *g, const char *enumr, DWORD fl)
{
    static const char *const from[5] = { "", "IDE", "IDE", "FDC", "STORAGE" };         /* (as in instid102) */
    RX102_SET *s; int i, any = !enumr || !enumr[0];
    if (!(fl & DIGCF_ALLCLASSES_) && !g) { SetLastError(ERROR_INVALID_PARAMETER); return INVALID_HANDLE_VALUE; }
    s = newset102((fl & DIGCF_ALLCLASSES_) ? NULL : g);
    if (!s) return INVALID_HANDLE_VALUE;
    if (fl & DIGCF_DEVICEINTERFACE_) {
        s->isif = 1;
        lock102(); drives102(ifkind102(g), s); unlock102();
        rexsh_trace("SetupDiGetClassDevs: interfaces of class (Data1); found", NULL, g ? g->Data1 : 0, (DWORD)s->n);
        SetLastError(0);
        return (HANDLE)s;
    }
    lock102();
    if (any || !lstrcmpiA(enumr, "PCI")) for (i = 0; i < g_ndev; i++)
        if ((fl & DIGCF_ALLCLASSES_) || !memcmp(cguid102(&g_dev[i]), g, sizeof(GUID))) s->idx[s->n++] = i;
    for (i = IF_DISK; i <= IF_VOLUME; i++)                                             /* the drives are devices too, of the classes DiskDrive, CDROM, ... */
        if ((any || !lstrcmpiA(enumr, from[i])) && ((fl & DIGCF_ALLCLASSES_) || !memcmp(ifclass102(i), g, sizeof(GUID)))) drives102(i, s);
    unlock102();
    rexsh_trace("SetupDiGetClassDevs: class (Data1), flags; devices", NULL, g ? g->Data1 : 0, ((DWORD)s->n << 16) | fl);
    SetLastError(0);
    return (HANDLE)s;
}
REXAPI HANDLE WINAPI rex_SetupDiGetClassDevsA(const GUID *g, LPCSTR e, HWND w, DWORD fl) { (void)w; return classdevs102(g, e, fl); }
REXAPI HANDLE WINAPI rex_SetupDiGetClassDevsW(const GUID *g, LPCWSTR e, HWND w, DWORD fl)
{
    char a[64]; (void)w;
    a[0] = 0; if (e) WideCharToMultiByte(CP_ACP, 0, e, -1, a, sizeof a, NULL, NULL);
    return classdevs102(g, a, fl);
}
REXAPI HANDLE WINAPI rex_SetupDiGetClassDevsExA(const GUID *g, LPCSTR e, HWND w, DWORD fl, HANDLE set, LPCSTR m, PVOID r)
{
    (void)w; (void)r;
    if (m && m[0]) { SetLastError(ERROR_INVALID_MACHINENAME); return INVALID_HANDLE_VALUE; }
    if (set && set != INVALID_HANDLE_VALUE) {
        RX102_SET *s = set102(set), *t; int i;
        if (!s) return INVALID_HANDLE_VALUE;
        t = (RX102_SET *)classdevs102(g, e, fl);
        if (t == (RX102_SET *)INVALID_HANDLE_VALUE) return INVALID_HANDLE_VALUE;
        for (i = 0; i < t->n && s->n < MAXDEV; i++) s->idx[s->n++] = t->idx[i];
        t->magic = 0; HeapFree(GetProcessHeap(), 0, t);
        return set;
    }
    return classdevs102(g, e, fl);
}
REXAPI HANDLE WINAPI rex_SetupDiGetClassDevsExW(const GUID *g, LPCWSTR e, HWND w, DWORD fl, HANDLE set, LPCWSTR m, PVOID r)
{
    char a[64], ma[8];
    a[0] = 0; if (e) WideCharToMultiByte(CP_ACP, 0, e, -1, a, sizeof a, NULL, NULL);
    ma[0] = 0; if (m && m[0]) { ma[0] = 'x'; ma[1] = 0; }
    return rex_SetupDiGetClassDevsExA(g, a, w, fl, set, ma, r);
}
REXAPI HANDLE WINAPI rex_SetupDiCreateDeviceInfoList(const GUID *g, HWND w)
{
    RX102_SET *s; (void)w;
    s = newset102(g);
    return s ? (HANDLE)s : INVALID_HANDLE_VALUE;
}
REXAPI HANDLE WINAPI rex_SetupDiCreateDeviceInfoListExW(const GUID *g, HWND w, LPCWSTR m, PVOID r)
{
    (void)r;
    if (m && m[0]) { SetLastError(ERROR_INVALID_MACHINENAME); return INVALID_HANDLE_VALUE; }
    return rex_SetupDiCreateDeviceInfoList(g, w);
}
REXAPI HANDLE WINAPI rex_SetupDiCreateDeviceInfoListExA(const GUID *g, HWND w, LPCSTR m, PVOID r)
{
    (void)r;
    if (m && m[0]) { SetLastError(ERROR_INVALID_MACHINENAME); return INVALID_HANDLE_VALUE; }
    return rex_SetupDiCreateDeviceInfoList(g, w);
}
REXAPI BOOL WINAPI rex_SetupDiDestroyDeviceInfoList(HANDLE h)
{
    RX102_SET *s = set102(h);
    if (!s) return FALSE;
    s->magic = 0;
    HeapFree(GetProcessHeap(), 0, s);
    return TRUE;
}
/* SP_DEVINFO_LIST_DETAIL_DATA_W: cbSize, ClassGuid, RemoteMachineHandle, RemoteMachineName[263] */
REXAPI BOOL WINAPI rex_SetupDiGetDeviceInfoListDetailW(HANDLE h, BYTE *det)
{
    RX102_SET *s = set102(h);
    if (!s) return FALSE;
    if (!det || *(DWORD *)det < 4 + sizeof(GUID) + sizeof(HANDLE) + 2) { SetLastError(ERROR_INVALID_USER_BUFFER); return FALSE; }
    memcpy(det + 4, &s->cls, sizeof(GUID));
    *(HANDLE *)(det + 4 + sizeof(GUID)) = NULL;
    *(WCHAR *)(det + 4 + sizeof(GUID) + sizeof(HANDLE)) = 0;
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetupDiGetDeviceInfoListDetailA(HANDLE h, BYTE *det)
{
    RX102_SET *s = set102(h);
    if (!s) return FALSE;
    if (!det || *(DWORD *)det < 4 + sizeof(GUID) + sizeof(HANDLE) + 1) { SetLastError(ERROR_INVALID_USER_BUFFER); return FALSE; }
    memcpy(det + 4, &s->cls, sizeof(GUID));
    *(HANDLE *)(det + 4 + sizeof(GUID)) = NULL;
    *(det + 4 + sizeof(GUID) + sizeof(HANDLE)) = 0;
    return TRUE;
}
static void fill102(RX102_DID *dd, int i)
{
    memcpy(&dd->ClassGuid, i >= MAXDEV ? ifclass102(g_if[i - MAXDEV].kind) : cguid102(&g_dev[i]), sizeof(GUID));
    dd->DevInst = DN_OF(i);
    dd->Reserved = (ULONG_PTR)(i + 1);
}
REXAPI BOOL WINAPI rex_SetupDiEnumDeviceInfo(HANDLE h, DWORD k, RX102_DID *dd)
{
    RX102_SET *s = set102(h);
    if (!s) return FALSE;
    if (!dd || dd->cbSize != sizeof(RX102_DID)) { SetLastError(ERROR_INVALID_USER_BUFFER); return FALSE; }
    if ((int)k >= s->n) { SetLastError(ERROR_NO_MORE_ITEMS); return FALSE; }
    lock102(); fill102(dd, s->idx[k]); unlock102();
    return TRUE;
}
/* the device of a SP_DEVINFO_DATA: index, -1 when it is not one of ours */
static int dev102(const RX102_DID *dd)
{
    int i;
    if (!dd || dd->cbSize != sizeof(RX102_DID)) { SetLastError(ERROR_INVALID_PARAMETER); return -1; }
    i = IX_OF(dd->DevInst);
    if (i >= MAXDEV && i < MAXDEV + g_nif) return i;
    if (i < 0 || i >= g_ndev) { SetLastError(ERROR_NO_SUCH_DEVINST); return -1; }
    return i;
}
static int byid102(const char *id)
{
    char b[200]; int i;
    for (i = 0; i < g_ndev; i++) { instid102(i, b); if (!lstrcmpiA(b, id)) return i; }
    for (i = 0; i < g_nif; i++) { instid102(MAXDEV + i, b); if (!lstrcmpiA(b, id)) return MAXDEV + i; }
    return -1;
}
REXAPI BOOL WINAPI rex_SetupDiOpenDeviceInfoA(HANDLE h, LPCSTR id, HWND w, DWORD fl, RX102_DID *dd)
{
    RX102_SET *s = set102(h); int i, k;
    (void)w; (void)fl;
    if (!s) return FALSE;
    if (!id) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    lock102();
    i = byid102(id);
    if (i < 0) { unlock102(); SetLastError(ERROR_NO_SUCH_DEVINST); return FALSE; }
    for (k = 0; k < s->n && s->idx[k] != i; k++) ;
    if (k == s->n && s->n < MAXDEV) s->idx[s->n++] = i;
    if (dd && dd->cbSize == sizeof(RX102_DID)) fill102(dd, i);
    unlock102();
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetupDiOpenDeviceInfoW(HANDLE h, LPCWSTR id, HWND w, DWORD fl, RX102_DID *dd)
{
    char a[200];
    a[0] = 0; if (id) WideCharToMultiByte(CP_ACP, 0, id, -1, a, sizeof a, NULL, NULL);
    return rex_SetupDiOpenDeviceInfoA(h, id ? a : NULL, w, fl, dd);
}
static BOOL outstr102(const char *v, int len, BYTE *buf, DWORD cap, DWORD *need, int wide)
{
    /* len: characters with the terminating NUL(s) */
    DWORD n = (DWORD)len * (wide ? 2 : 1);
    if (need) *need = n;
    if (!buf || cap < n) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    if (wide) MultiByteToWideChar(CP_ACP, 0, v, len, (LPWSTR)buf, len); else memcpy(buf, v, (size_t)len);
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetupDiGetDeviceInstanceIdA(HANDLE h, RX102_DID *dd, LPSTR b, DWORD n, LPDWORD need)
{
    char id[200]; int i, L;
    if (!set102(h)) return FALSE;
    lock102(); i = dev102(dd); if (i >= 0) L = instid102(i, id); unlock102();
    if (i < 0) return FALSE;
    return outstr102(id, L + 1, (BYTE *)b, n, need, 0);
}
REXAPI BOOL WINAPI rex_SetupDiGetDeviceInstanceIdW(HANDLE h, RX102_DID *dd, LPWSTR b, DWORD n, LPDWORD need)
{
    char id[200]; int i, L; BOOL r; DWORD nb = 0;
    if (!set102(h)) return FALSE;
    lock102(); i = dev102(dd); if (i >= 0) L = instid102(i, id); unlock102();
    if (i < 0) return FALSE;
    r = outstr102(id, L + 1, (BYTE *)b, n * 2, &nb, 1);
    if (need) *need = nb / 2;
    return r;
}
/* a device property: its type and value (bytes; text in ANSI, made wide below) */
static int prop102(int i, DWORD p, DWORD *type, char *b, int *istext)
{
    RX102_DEV *d = &g_dev[i]; int n;
    *istext = 1; *type = REG_SZ;
    if (i >= MAXDEV) {                                                                     /* a disk, a drive, a volume */
        RX102_IF *f = &g_if[i - MAXDEV]; int kd = f->kind;
        switch (p) {
        case 0x00: case 0x0C: return wsprintfA(b, "%s", kd == IF_DISK ? "Disk drive" : kd == IF_CDROM ? "CD-ROM Drive" : kd == IF_FLOPPY ? "Floppy disk drive" : "Generic volume") + 1;
        case 0x01: case 0x02: *type = REG_MULTI_SZ; n = wsprintfA(b, "%s", kd == IF_DISK ? "GenDisk" : kd == IF_CDROM ? "GenCdRom" : kd == IF_FLOPPY ? "GenFloppyDisk" : "STORAGE\\Volume") + 1; b[n++] = 0; return n;
        case 0x04: return wsprintfA(b, "%s", kd == IF_DISK ? "disk" : kd == IF_CDROM ? "cdrom" : kd == IF_FLOPPY ? "flpydisk" : "volsnap") + 1;
        case 0x07: return wsprintfA(b, "%s", kd == IF_DISK ? "DiskDrive" : kd == IF_CDROM ? "CDROM" : kd == IF_FLOPPY ? "FloppyDisk" : "Volume") + 1;
        case 0x08: return guidstr102(ifclass102(kd), b) + 1;
        case 0x0B: return wsprintfA(b, "(Standard disk drives)") + 1;
        case 0x16: return wsprintfA(b, "%s", kd == IF_VOLUME ? "STORAGE" : kd == IF_FLOPPY ? "FDC" : "IDE") + 1;
        }
        *istext = 0; *type = REG_DWORD;
        if (p == 0x0A || p == 0x22) { *(DWORD *)b = 0; return 4; }
        if (p == 0x0F) { *(DWORD *)b = kd == IF_FLOPPY ? 0x04 /* REMOVABLE */ : 0; return 4; }
        return -1;
    }
    switch (p) {
    case 0x00: n = wsprintfA(b, "%s", desc102(d)) + 1; return n;                          /* SPDRP_DEVICEDESC */
    case 0x01: *type = REG_MULTI_SZ; return hwids102(d, b, 0);                             /* HARDWAREID */
    case 0x02: *type = REG_MULTI_SZ; return hwids102(d, b, 1);                             /* COMPATIBLEIDS */
    case 0x07: return wsprintfA(b, "%s", cname102(d)) + 1;                                 /* CLASS */
    case 0x08: return guidstr102(cguid102(d), b) + 1;                                      /* CLASSGUID */
    case 0x0B: return wsprintfA(b, "%s", vendor102(d->ven)) + 1;                           /* MFG */
    case 0x0D: return wsprintfA(b, "PCI bus %u, device %u, function %u", d->bus, d->dev, d->fn) + 1;   /* LOCATION_INFORMATION */
    case 0x16: return wsprintfA(b, "PCI") + 1;                                             /* ENUMERATOR_NAME */
    }
    *istext = 0; *type = REG_DWORD;
    switch (p) {
    case 0x0A: *(DWORD *)b = 0; return 4;                                                  /* CONFIGFLAGS */
    case 0x0F: *(DWORD *)b = 0x20; return 4;                                               /* CAPABILITIES: CM_DEVCAP_UNIQUEID */
    case 0x10: *(DWORD *)b = d->dev; return 4;                                             /* UI_NUMBER */
    case 0x13: *type = REG_BINARY; memcpy(b, &G_BUS_PCI, sizeof(GUID)); return sizeof(GUID);   /* BUSTYPEGUID */
    case 0x14: *(DWORD *)b = 5; return 4;                                                  /* LEGACYBUSTYPE: PCIBus */
    case 0x15: *(DWORD *)b = d->bus; return 4;                                             /* BUSNUMBER */
    case 0x1C: *(DWORD *)b = ((DWORD)d->dev << 16) | d->fn; return 4;                      /* ADDRESS */
    case 0x22: *(DWORD *)b = 0; return 4;                                                  /* INSTALL_STATE: installed */
    }
    return -1;
}
static BOOL regprop102(HANDLE h, RX102_DID *dd, DWORD p, PDWORD type, BYTE *buf, DWORD cap, PDWORD need, int wide)
{
    char v[1024]; int i, n, tx; DWORD t = 0;
    if (!set102(h)) return FALSE;
    lock102();
    i = dev102(dd);
    n = i >= 0 ? prop102(i, p, &t, v, &tx) : -2;
    unlock102();
    rexsh_trace("SetupDiGetDeviceRegistryProperty: property, length", n > 0 && tx ? v : NULL, p, (DWORD)n);
    if (n == -2) return FALSE;
    if (n < 0) { SetLastError(ERROR_INVALID_DATA); return FALSE; }
    if (type) *type = t;
    if (tx) return outstr102(v, n, buf, cap, need, wide);
    if (need) *need = (DWORD)n;
    if (!buf || cap < (DWORD)n) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    memcpy(buf, v, (size_t)n);
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetupDiGetDeviceRegistryPropertyA(HANDLE h, RX102_DID *dd, DWORD p, PDWORD t, BYTE *b, DWORD n, PDWORD need)
{ return regprop102(h, dd, p, t, b, n, need, 0); }
REXAPI BOOL WINAPI rex_SetupDiGetDeviceRegistryPropertyW(HANDLE h, RX102_DID *dd, DWORD p, PDWORD t, BYTE *b, DWORD n, PDWORD need)
{ return regprop102(h, dd, p, t, b, n, need, 1); }
/* no hardware or driver keys without Plug and Play */
REXAPI HKEY WINAPI rex_SetupDiOpenDevRegKey(HANDLE h, RX102_DID *dd, DWORD scope, DWORD prof, DWORD kt, REGSAM sam)
{
    int i;
    (void)scope; (void)prof; (void)kt; (void)sam;
    if (!set102(h)) return (HKEY)INVALID_HANDLE_VALUE;
    lock102(); i = dev102(dd); unlock102();
    if (i < 0) return (HKEY)INVALID_HANDLE_VALUE;
    rexsh_trace("SetupDiOpenDevRegKey: no key (scope, key type)", NULL, scope, kt);
    SetLastError(ERROR_KEY_DOES_NOT_EXIST);
    return (HKEY)INVALID_HANDLE_VALUE;
}
/* SP_DEVICE_INTERFACE_DATA */
typedef struct { DWORD cbSize; GUID cls; DWORD flags; ULONG_PTR res; } RX102_DIF;
REXAPI BOOL WINAPI rex_SetupDiEnumDeviceInterfaces(HANDLE h, RX102_DID *dd, const GUID *g, DWORD k, RX102_DIF *out)
{
    RX102_SET *s = set102(h); int i, at = 0;
    if (!s) return FALSE;
    if (!out || out->cbSize != sizeof *out) { SetLastError(ERROR_INVALID_USER_BUFFER); return FALSE; }
    lock102();
    if (s->isif && g && ifkind102(g)) for (i = 0; i < s->n; i++) {
        if (s->idx[i] < MAXDEV || g_if[s->idx[i] - MAXDEV].kind != ifkind102(g) || (dd && dd->DevInst != DN_OF(s->idx[i]))) continue;
        if (at++ != (int)k) continue;
        out->cls = *g; out->flags = 1 /* SPINT_ACTIVE */; out->res = (ULONG_PTR)(s->idx[i] + 1);
        unlock102();
        return TRUE;
    }
    unlock102();
    if (!k) rexsh_trace("SetupDiEnumDeviceInterfaces: none (interface class Data1)", NULL, g ? g->Data1 : 0, 0);
    SetLastError(ERROR_NO_MORE_ITEMS);
    return FALSE;
}
/* SP_DEVICE_INTERFACE_DETAIL_DATA: cbSize (5 or 6), then the path */
static BOOL ifdetail102(HANDLE h, const RX102_DIF *id, BYTE *det, DWORD n, PDWORD need, RX102_DID *dd, int wide)
{
    int i; char pth[24]; DWORD want; int L;
    if (!set102(h)) return FALSE;
    if (!id || id->cbSize != sizeof *id) { SetLastError(ERROR_INVALID_USER_BUFFER); return FALSE; }
    lock102();
    i = (int)id->res - 1;
    if (i < MAXDEV || i >= MAXDEV + g_nif) { unlock102(); SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    lstrcpyA(pth, g_if[i - MAXDEV].path);
    if (dd && dd->cbSize == sizeof(RX102_DID)) fill102(dd, i);
    unlock102();
    L = lstrlenA(pth) + 1; want = 4 + (DWORD)L * (wide ? 2 : 1);
    if (want < (wide ? 6U : 5U)) want = wide ? 6 : 5;
    if (need) *need = want;
    if (!det || n < want) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    if (wide) MultiByteToWideChar(CP_ACP, 0, pth, L, (LPWSTR)(det + 4), L); else memcpy(det + 4, pth, (size_t)L);
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetupDiGetDeviceInterfaceDetailW(HANDLE h, PVOID id, PVOID det, DWORD n, PDWORD need, RX102_DID *dd)
{ return ifdetail102(h, (const RX102_DIF *)id, (BYTE *)det, n, need, dd, 1); }
REXAPI BOOL WINAPI rex_SetupDiGetDeviceInterfaceDetailA(HANDLE h, PVOID id, PVOID det, DWORD n, PDWORD need, RX102_DID *dd)
{ return ifdetail102(h, (const RX102_DIF *)id, (BYTE *)det, n, need, dd, 0); }

/* ---- Configuration Manager ---------------------------------------------- */
#define CR_SUCCESS_ 0
#define CR_INVALID_POINTER_ 3
#define CR_INVALID_DEVNODE_ 5
#define CR_BUFFER_SMALL_ 0x1A
#define CR_NO_SUCH_DEVNODE_ 0x0D
#define CR_NO_SUCH_VALUE_ 0x25

static int okdn102(DWORD dn) { return dn == 1 || (IX_OF(dn) >= 0 && IX_OF(dn) < g_ndev) || (IX_OF(dn) >= MAXDEV && IX_OF(dn) < MAXDEV + g_nif); }
REXAPI DWORD WINAPI rex_CM_Get_Parent(PDWORD out, DWORD dn, ULONG fl)
{
    (void)fl;
    if (!out) return CR_INVALID_POINTER_;
    lock102();
    if (!okdn102(dn)) { unlock102(); return CR_INVALID_DEVNODE_; }
    if (dn == 1) { unlock102(); return CR_NO_SUCH_DEVNODE_; }
    *out = IX_OF(dn) < MAXDEV && g_dev[IX_OF(dn)].parent >= 0 ? DN_OF(g_dev[IX_OF(dn)].parent) : 1;
    unlock102();
    return CR_SUCCESS_;
}
static int kids102(DWORD dn, int after)
{
    int i, par = dn == 1 ? -1 : IX_OF(dn);
    for (i = after + 1; i < g_ndev; i++) if (g_dev[i].parent == par) return i;
    return -1;
}
REXAPI DWORD WINAPI rex_CM_Get_Child(PDWORD out, DWORD dn, ULONG fl)
{
    int k;
    (void)fl;
    if (!out) return CR_INVALID_POINTER_;
    lock102();
    if (!okdn102(dn)) { unlock102(); return CR_INVALID_DEVNODE_; }
    k = kids102(dn, -1);
    unlock102();
    if (k < 0) return CR_NO_SUCH_DEVNODE_;
    *out = DN_OF(k);
    return CR_SUCCESS_;
}
REXAPI DWORD WINAPI rex_CM_Get_Sibling(PDWORD out, DWORD dn, ULONG fl)
{
    int k = -1, i;
    (void)fl;
    if (!out) return CR_INVALID_POINTER_;
    lock102();
    if (!okdn102(dn) || dn == 1) { unlock102(); return dn == 1 ? CR_NO_SUCH_DEVNODE_ : CR_INVALID_DEVNODE_; }
    i = IX_OF(dn);
    k = i >= MAXDEV ? -1 : kids102(g_dev[i].parent >= 0 ? DN_OF(g_dev[i].parent) : 1, i);
    unlock102();
    if (k < 0) return CR_NO_SUCH_DEVNODE_;
    *out = DN_OF(k);
    return CR_SUCCESS_;
}
REXAPI DWORD WINAPI rex_CM_Get_Device_ID_Size(PULONG len, DWORD dn, ULONG fl)
{
    char id[200];
    (void)fl;
    if (!len) return CR_INVALID_POINTER_;
    lock102();
    if (!okdn102(dn)) { unlock102(); return CR_INVALID_DEVNODE_; }
    *len = (ULONG)instid102(dn == 1 ? -1 : IX_OF(dn), id);
    unlock102();
    return CR_SUCCESS_;
}
static DWORD devid102(DWORD dn, BYTE *b, ULONG n, int wide)
{
    char id[200]; int L;
    if (!b) return CR_INVALID_POINTER_;
    lock102();
    if (!okdn102(dn)) { unlock102(); return CR_INVALID_DEVNODE_; }
    L = instid102(dn == 1 ? -1 : IX_OF(dn), id);
    unlock102();
    if ((ULONG)L > n) return CR_BUFFER_SMALL_;
    if (wide) { MultiByteToWideChar(CP_ACP, 0, id, L, (LPWSTR)b, L); if ((ULONG)L < n) ((LPWSTR)b)[L] = 0; }
    else { memcpy(b, id, (size_t)L); if ((ULONG)L < n) b[L] = 0; }
    return CR_SUCCESS_;
}
REXAPI DWORD WINAPI rex_CM_Get_Device_IDW(DWORD dn, LPWSTR b, ULONG n, ULONG fl) { (void)fl; return devid102(dn, (BYTE *)b, n, 1); }
REXAPI DWORD WINAPI rex_CM_Get_Device_IDA(DWORD dn, LPSTR b, ULONG n, ULONG fl) { (void)fl; return devid102(dn, (BYTE *)b, n, 0); }
static DWORD locate102(PDWORD out, const char *id)
{
    int i;
    if (!out) return CR_INVALID_POINTER_;
    if (!id || !id[0] || !lstrcmpiA(id, "HTREE\\ROOT\\0")) { *out = 1; return CR_SUCCESS_; }
    lock102(); i = byid102(id); unlock102();
    if (i < 0) return CR_NO_SUCH_DEVNODE_;
    *out = DN_OF(i);
    return CR_SUCCESS_;
}
REXAPI DWORD WINAPI rex_CM_Locate_DevNodeA(PDWORD out, LPSTR id, ULONG fl) { (void)fl; return locate102(out, id); }
REXAPI DWORD WINAPI rex_CM_Locate_DevNodeW(PDWORD out, LPWSTR id, ULONG fl)
{
    char a[200]; (void)fl;
    a[0] = 0; if (id) WideCharToMultiByte(CP_ACP, 0, id, -1, a, sizeof a, NULL, NULL);
    return locate102(out, a);
}
/* DN_HAS_PROBLEM is not set: a device without a driver that is there */
REXAPI DWORD WINAPI rex_CM_Get_DevNode_Status(PULONG st, PULONG prob, DWORD dn, ULONG fl)
{
    (void)fl;
    if (!st || !prob) return CR_INVALID_POINTER_;
    lock102();
    if (!okdn102(dn)) { unlock102(); return CR_INVALID_DEVNODE_; }
    unlock102();
    *st = 0x00000008UL /* DN_STARTED */ | 0x01800000UL /* DN_NT_ENUMERATOR | DN_NT_DRIVER */;
    *prob = 0;
    return CR_SUCCESS_;
}
REXAPI DWORD WINAPI rex_CM_Get_DevNode_Registry_PropertyW(DWORD dn, ULONG p, PULONG type, PVOID buf, PULONG len, ULONG fl)
{
    char v[1024]; int n, tx, i; DWORD t = 0;
    (void)fl;
    if (!len) return CR_INVALID_POINTER_;
    lock102();
    if (!okdn102(dn) || dn == 1) { unlock102(); return dn == 1 ? CR_NO_SUCH_VALUE_ : CR_INVALID_DEVNODE_; }
    i = IX_OF(dn);
    n = prop102(i, p - 1 /* CM_DRP_x = SPDRP_x + 1 */, &t, v, &tx);
    unlock102();
    if (n < 0) return CR_NO_SUCH_VALUE_;
    if (type) *type = t;
    if (tx) {
        ULONG need = (ULONG)n * 2;
        if (!buf || *len < need) { *len = need; return CR_BUFFER_SMALL_; }
        MultiByteToWideChar(CP_ACP, 0, v, n, (LPWSTR)buf, n); *len = need;
    } else {
        if (!buf || *len < (ULONG)n) { *len = (ULONG)n; return CR_BUFFER_SMALL_; }
        memcpy(buf, v, (size_t)n); *len = (ULONG)n;
    }
    return CR_SUCCESS_;
}

/* ---- for the other device functions (shimapi230.c) ---------------------------
 * A device is a number: 0 ... for PCI functions, MAXDEV ... for disks, drives
 * and volumes that a list of interfaces has named; -1 is the root. */
int rexsh_dev_next(int after)                                 /* the next device behind this one (-2: the first is the root), -3: none */
{
    int r;
    lock102();
    r = after < -1 ? -1 : after + 1;
    if (r >= g_ndev && r < MAXDEV) r = r >= 0 && r < MAXDEV ? (g_nif ? MAXDEV : -3) : r;
    if (r >= MAXDEV + g_nif) r = -3;
    unlock102();
    return r;
}
int rexsh_dev_id(int i, char *b) { int n; lock102(); n = instid102(i, b); unlock102(); return n; }          /* b: 200 */
int rexsh_dev_prop(int i, DWORD p, DWORD *type, char *b, int *istext) { int n; lock102(); n = i < 0 ? -1 : prop102(i, p, type, b, istext); unlock102(); return n; }        /* b: 1024 */
int rexsh_dev_of_node(DWORD dn) { int r; lock102(); r = !okdn102(dn) ? -3 : dn == 1 ? -1 : IX_OF(dn); unlock102(); return r; }
DWORD rexsh_dev_node(int i) { return i < 0 ? 1 : DN_OF(i); }
int rexsh_dev_parent(int i) { int r; lock102(); r = i < 0 ? -3 : i < MAXDEV && g_dev[i].parent >= 0 ? g_dev[i].parent : -1; unlock102(); return r; }
/* the device of a set's SP_DEVINFO_DATA; -3: the set or the device is none (last error) */
int rexsh_dev_of_set(HANDLE h, const void *dd) { int r; if (!set102(h)) return -3; lock102(); r = dev102((const RX102_DID *)dd); unlock102(); return r < 0 ? -3 : r; }
BOOL rexsh_dev_drop(HANDLE h, const void *dd)
{
    RX102_SET *s = set102(h); int i, k;
    if (!s) return FALSE;
    lock102(); i = dev102((const RX102_DID *)dd);
    if (i >= 0) for (k = 0; k < s->n; k++) if (s->idx[k] == i) { for (s->n--; k < s->n; k++) s->idx[k] = s->idx[k + 1]; break; }
    unlock102();
    return i >= 0;
}
/* the interface with this path goes into the set; its device, -3: none */
int rexsh_dev_open_if(HANDLE h, const char *path, void *out)
{
    static const GUID CLS[4] = { { 0x53f56307, 0xb6bf, 0x11d0, { 0x94, 0xf2, 0x00, 0xa0, 0xc9, 0x1e, 0xfb, 0x8b } }, { 0x53f56308, 0xb6bf, 0x11d0, { 0x94, 0xf2, 0x00, 0xa0, 0xc9, 0x1e, 0xfb, 0x8b } },
                                 { 0x53f56311, 0xb6bf, 0x11d0, { 0x94, 0xf2, 0x00, 0xa0, 0xc9, 0x1e, 0xfb, 0x8b } }, { 0x53f5630d, 0xb6bf, 0x11d0, { 0x94, 0xf2, 0x00, 0xa0, 0xc9, 0x1e, 0xfb, 0x8b } } };
    RX102_SET *s = set102(h), *t; RX102_DIF *d = (RX102_DIF *)out; int c, i, k, hit = -3;
    if (!s) return -3;
    for (c = 0; c < 4 && hit < 0; c++) {
        t = (RX102_SET *)classdevs102(&CLS[c], NULL, DIGCF_DEVICEINTERFACE_ | DIGCF_PRESENT_); if (t == (RX102_SET *)INVALID_HANDLE_VALUE) continue;
        lock102();
        for (i = 0; i < t->n; i++) if (!lstrcmpiA(g_if[t->idx[i] - MAXDEV].path + 4, path + 4)) { hit = t->idx[i]; break; }        /* ("\\\\.\\" and "\\\\?\\" alike) */
        if (hit >= 0) { for (k = 0; k < s->n && s->idx[k] != hit; k++) ; if (k == s->n && s->n < MAXDEV) s->idx[s->n++] = hit; s->isif = 1; }
        unlock102();
        t->magic = 0; HeapFree(GetProcessHeap(), 0, t);
        if (hit >= 0 && d) { d->cls = CLS[c]; d->flags = 1; d->res = (ULONG_PTR)(hit + 1); }
    }
    return hit;
}
