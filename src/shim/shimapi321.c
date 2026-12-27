/*
 * shimapi321.c - RetroExtender shim, batch 321: the devices of Windows NT 3.x / 4.0, and what a disk is
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Where the facts come from (rexdevs.h says what is made of them):
 *   PCI functions            REXK.SYS reads them (IOCTL_REXK_PCILIST)
 *   a disk behind a port     IOCTL_SCSI_GET_ADDRESS through its handle, then the port's own
 *                            IOCTL_SCSI_GET_INQUIRY_DATA: what the device answered to INQUIRY.  Drivers
 *                            that make their port themselves (USBNT) write nothing into the registry's
 *                            device map; the port answers all the same
 *   its controller           the port's I/O address or interrupt in HARDWARE\DEVICEMAP\Scsi, looked
 *                            up in the PCI functions' address registers; the function's class code says
 *                            what kind of bus it is (SCSI, ATA, SATA, NVMe, ...)
 *   a disk of ATDISK         HARDWARE\DEVICEMAP\AtDisk (shimapi151.c)
 *   USB                      the USB driver's list of devices (shimapi323.c)
 *   drive letters            their device names: "\Device\Harddisk2\Partition1"
 *
 * A disk driver for USB keeps places for disks that may come; Windows NT has a
 * "PhysicalDrive" for each.  A place without a stick is no device and not in the
 * tree (measured: USBNT has four of them).
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#include "rexdevs.h"

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
int rexsh_devname(HANDLE h, WCHAR *name, int *kind, DWORD *num, DWORD *part);         /* shimapi151.c */
HANDLE rexsh_reopen(WCHAR *name, DWORD acc);
int rexsh_atdisk(HANDLE h, char *model, char *fw, char *serial);

#define IOCTL_REXK_PCILIST321 0x00222408UL
#define CALL321(h, code, out, n, got) (DeviceIoControl)(h, code, NULL, 0, out, n, got, NULL)
#define RW321 (FILE_SHARE_READ | FILE_SHARE_WRITE)

/* ---- PCI functions ------------------------------------------------------------- */
typedef struct { BYTE bus, dev, fn, pad; DWORD cfg[16]; } PCI321;
static PCI321 *g_pci; static int g_npci = -1; static short g_pcinode[256];
/* the names Windows gives a PCI function without a driver of its own */
static const char *desc321(DWORD c)
{
    switch (c >> 8) {
    case 0x0101: return "Standard Dual Channel PCI IDE Controller"; case 0x0106: return "Standard SATA AHCI Controller"; case 0x0108: return "Standard NVM Express Controller"; case 0x0100: return "SCSI Controller"; case 0x0104: return "RAID Controller";
    case 0x0200: return "Ethernet Controller"; case 0x0300: return "Video Controller (VGA Compatible)"; case 0x0401: return "Multimedia Audio Controller"; case 0x0403: return "High Definition Audio Controller";
    case 0x0600: return "PCI standard host CPU bridge"; case 0x0601: return "PCI standard ISA bridge"; case 0x0604: return "PCI standard PCI-to-PCI bridge"; case 0x0C00: return "IEEE 1394 Host Controller"; case 0x0C05: return "SM Bus Controller";
    case 0x0C03: switch (c & 0xFF) { case 0x00: return "Standard Universal PCI to USB Host Controller"; case 0x10: return "Standard OpenHCD USB Host Controller"; case 0x20: return "Standard Enhanced PCI to USB Host Controller"; case 0x30: return "Standard USB 3.0 eXtensible Host Controller"; }
        return "Universal Serial Bus (USB) Controller";
    }
    switch (c >> 16) {
    case 0x00: return (c >> 8) == 1 ? "Video Controller (VGA Compatible)" : "PCI Device"; case 0x01: return "Mass Storage Controller"; case 0x02: return "Network Controller"; case 0x03: return "Video Controller"; case 0x04: return "Multimedia Controller";
    case 0x05: return "PCI standard RAM Controller"; case 0x06: return "PCI standard bridge"; case 0x07: return "PCI Simple Communications Controller"; case 0x08: return "Base System Device"; case 0x0C: return "PCI Serial Bus Controller"; case 0x0D: return "Wireless Controller";
    }
    return "PCI Device";
}
static const char *vendor321(WORD v)
{
    static const struct { WORD v; const char *n; } T[] = { { 0x8086, "Intel Corporation" }, { 0x1022, "Advanced Micro Devices, Inc." }, { 0x1002, "Advanced Micro Devices, Inc." }, { 0x10DE, "NVIDIA" }, { 0x15AD, "VMware, Inc." }, { 0x1234, "QEMU" },
        { 0x1B36, "Red Hat, Inc." }, { 0x1AF4, "Red Hat, Inc." }, { 0x80EE, "Oracle Corporation" }, { 0x10EC, "Realtek" }, { 0x1106, "VIA Technologies, Inc." }, { 0x1039, "Silicon Integrated Systems" }, { 0x102B, "Matrox" }, { 0x5333, "S3" },
        { 0x1013, "Cirrus Logic" }, { 0x1414, "Microsoft" }, { 0x14E4, "Broadcom" }, { 0x168C, "Qualcomm Atheros" }, { 0x1B21, "ASMedia" }, { 0x1912, "Renesas" }, { 0x1033, "NEC" }, { 0x104C, "Texas Instruments" }, { 0x121A, "3dfx Interactive" } }; int i;
    for (i = 0; i < (int)(sizeof T / sizeof T[0]); i++) if (T[i].v == v) return T[i].n;
    return "(Standard system devices)";
}
static void class321(int i, DWORD c)
{
    switch (c >> 16) {
    case 0x03: dv_class(i, 0x4D36E968UL, "Display"); return;
    case 0x05: case 0x06: case 0x08: dv_class(i, 0x4D36E97DUL, "System"); return;
    case 0x01: if ((c >> 8) == 0x0101) dv_class(i, 0x4D36E96AUL, "hdc"); else dv_class(i, 0x4D36E97BUL, "SCSIAdapter"); return;
    case 0x02: dv_class(i, 0x4D36E972UL, "Net"); return;
    case 0x04: dv_class(i, 0x4D36E96CUL, "MEDIA"); return;
    case 0x0C: if ((c >> 8) == 0x0C03) dv_class(i, DVC_USB, "USB"); else dv_class(i, 0x4D36E97DUL, "System"); return;
    }
    dv_class(i, 0x4D36E97EUL, "Unknown");
}
static void pciload321(void)
{
    HANDLE h; DWORD got = 0, cap = 4 + 512 * sizeof(PCI321), n; BYTE *b;
    g_npci = 0;
    b = (BYTE *)HeapAlloc(GetProcessHeap(), 0, cap); if (!b) return;
    h = CreateFileA("\\\\.\\RexK", GENERIC_READ, RW321, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) { rexsh_trace("devices: no REXK.SYS - no PCI functions", NULL, GetLastError(), 0); HeapFree(GetProcessHeap(), 0, b); return; }
    if (!CALL321(h, IOCTL_REXK_PCILIST321, b, cap, &got) && GetLastError() != ERROR_MORE_DATA) got = 0;
    CloseHandle(h);
    if (got >= 4) {
        n = *(DWORD *)b; if (n > (got - 4) / sizeof(PCI321)) n = (got - 4) / sizeof(PCI321); if (n > 256) n = 256;
        g_pci = (PCI321 *)HeapAlloc(GetProcessHeap(), 0, n * sizeof(PCI321) + 4); if (g_pci) { memcpy(g_pci, b + 4, n * sizeof(PCI321)); g_npci = (int)n; }
    }
    HeapFree(GetProcessHeap(), 0, b);
    rexsh_trace("devices: PCI functions from REXK.SYS", NULL, (DWORD)g_npci, 0);
}
static int bridge321(int bus)                                                          /* the PCI-to-PCI bridge that leads to this bus */
{ int j; if (bus) for (j = 0; j < g_npci; j++) if ((g_pci[j].cfg[2] >> 16) == 0x0604 && (BYTE)(g_pci[j].cfg[6] >> 8) == bus) return j; return -1; }
static void pciscan321(void)
{
    int k, i, neu, j, pass; char id[200], a[80]; DVNODE *n;
    if (g_npci < 0) pciload321();
    for (k = 0; k < 256; k++) g_pcinode[k] = -1;
    for (pass = 0; pass < 2; pass++) for (k = 0; k < g_npci; k++) {                    /* (what is behind a bridge comes after it) */
        PCI321 *e = &g_pci[k]; WORD ven = (WORD)e->cfg[0], did = (WORD)(e->cfg[0] >> 16), sv = 0, sd = 0; DWORD c = e->cfg[2] >> 8; BYTE rev = (BYTE)e->cfg[2];
        j = bridge321(e->bus); if (pass != (j >= 0)) continue;
        if (((e->cfg[3] >> 16) & 0x7F) == 0) { sv = (WORD)e->cfg[11]; sd = (WORD)(e->cfg[11] >> 16); }
        wsprintfA(id, "PCI\\VEN_%04X&DEV_%04X&SUBSYS_%04X%04X&REV_%02X\\3&267A616A&%X&%02X", ven, did, sd, sv, rev, e->bus, (e->dev << 3) | e->fn);
        i = dv_add(DV_PCI, j >= 0 ? g_pcinode[j] : -1, id, &neu); if (i < 0) continue;
        g_pcinode[k] = (short)i; n = dv_any(i); n->use = e->bus << 8 | e->dev << 3 | e->fn; n->use2 = -1; n->cls32 = c;
        if (!neu) continue;
        dv_set(i, DVT_DESC, desc321(c)); dv_set(i, DVT_MFG, vendor321(ven)); class321(i, c);
        wsprintfA(a, "PCI bus %u, device %u, function %u", e->bus, e->dev, e->fn); dv_set(i, DVT_LOCATION, a);
        wsprintfA(id, "PCI\\VEN_%04X&DEV_%04X&SUBSYS_%04X%04X&REV_%02X", ven, did, sd, sv, rev); dv_set(i, DVT_HW, NULL); dv_more(i, DVT_HW, id);
        wsprintfA(id, "PCI\\VEN_%04X&DEV_%04X&SUBSYS_%04X%04X", ven, did, sd, sv); dv_more(i, DVT_HW, id);
        wsprintfA(id, "PCI\\VEN_%04X&DEV_%04X&CC_%06X", ven, did, c); dv_more(i, DVT_HW, id);
        wsprintfA(id, "PCI\\VEN_%04X&DEV_%04X&CC_%04X", ven, did, c >> 8); dv_more(i, DVT_HW, id);
        wsprintfA(id, "PCI\\VEN_%04X&DEV_%04X&REV_%02X", ven, did, rev); dv_set(i, DVT_COMPAT, NULL); dv_more(i, DVT_COMPAT, id);
        wsprintfA(id, "PCI\\VEN_%04X&DEV_%04X", ven, did); dv_more(i, DVT_COMPAT, id);
        wsprintfA(id, "PCI\\VEN_%04X&CC_%06X", ven, c); dv_more(i, DVT_COMPAT, id); wsprintfA(id, "PCI\\VEN_%04X&CC_%04X", ven, c >> 8); dv_more(i, DVT_COMPAT, id);
        wsprintfA(id, "PCI\\VEN_%04X", ven); dv_more(i, DVT_COMPAT, id);
        wsprintfA(id, "PCI\\CC_%06X", c); dv_more(i, DVT_COMPAT, id); wsprintfA(id, "PCI\\CC_%04X", c >> 8); dv_more(i, DVT_COMPAT, id);
        n->caps = 0x20; n->address = (DWORD)e->dev << 16 | e->fn; n->busno = e->bus; n->has = DVH_CAPS | DVH_ADDRESS | DVH_BUSNO;
        if (j < 0) wsprintfA(a, "PCIROOT(0)#PCI(%02X%02X)", e->dev, e->fn); else wsprintfA(a, "%s#PCI(%02X%02X)", dv_any(g_pcinode[j])->t[DVT_PATHS] ? dv_any(g_pcinode[j])->t[DVT_PATHS] : "PCIROOT(0)", e->dev, e->fn);
        dv_set(i, DVT_PATHS, NULL); dv_more(i, DVT_PATHS, a);
    }
}
int dvnt_pci(int bus, int dev, int fn) { int k; for (k = 0; k < g_npci; k++) if (g_pci[k].bus == bus && g_pci[k].dev == dev && g_pci[k].fn == fn) return g_pcinode[k]; return -1; }

/* ---- the controller of a port ---------------------------------------------------- */
static int regdw321(HKEY k, const char *n, DWORD *v) { DWORD cb = 4, t = 0; return RegQueryValueExA(k, n, NULL, &t, (BYTE *)v, &cb) == ERROR_SUCCESS && t == REG_DWORD; }
static int regsz321(HKEY k, const char *n, char *o, DWORD cap)
{ DWORD cb = cap - 1, t = 0; memset(o, 0, cap); if (RegQueryValueExA(k, n, NULL, &t, (BYTE *)o, &cb) != ERROR_SUCCESS || t != REG_SZ) { o[0] = 0; return 0; } return 1; }
static int busof321(DWORD c)                                                           /* a mass storage controller's class code as STORAGE_BUS_TYPE */
{ switch (c >> 8) { case 0x0100: return 1; case 0x0101: case 0x0105: return 3; case 0x0104: return 8; case 0x0106: return 11; case 0x0107: return 10; case 0x0108: return 17; } return (c >> 16) == 1 ? 1 : 0; }
/* which PCI function has this I/O or memory address (0x1F0 and 0x170 are those of an IDE controller in its old mode) */
static int byaddr321(DWORD a)
{
    int k, r; DWORD v;
    if (!a) return -1;
    for (k = 0; k < g_npci; k++) if ((g_pci[k].cfg[2] >> 24) == 1) {
        DWORD c = g_pci[k].cfg[2] >> 8;
        if ((c >> 8) == 0x0101 && ((a == 0x1F0 && !(c & 1)) || (a == 0x170 && !(c & 4)))) return k;
        for (r = 4; r < 10; r++) { v = g_pci[k].cfg[r]; v = v & 1 ? v & ~3UL : v & ~15UL; if (v && v == a) return k; }
    }
    return -1;
}
static int port321(int port, int *bus)                                                 /* a SCSI port's controller: its node, -1; *bus: what is known about its kind */
{
    char p[80], drv[40]; HKEY k; DWORD a = 0, irq = 0; int i = -1, j, n = 0, hit = -1;
    *bus = 1;                                                                          /* a SCSI port driver: SCSI, as long as nothing better is known */
    wsprintfA(p, "HARDWARE\\DEVICEMAP\\Scsi\\Scsi Port %d", port);
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, p, 0, KEY_READ, &k) != ERROR_SUCCESS) return -1;
    if (regdw321(k, "IOAddress", &a)) i = byaddr321(a);
    if (i < 0 && regdw321(k, "Interrupt", &irq) && irq) for (j = 0; j < g_npci; j++) if ((g_pci[j].cfg[2] >> 24) == 1 && (g_pci[j].cfg[15] & 0xFF) == irq) { hit = j; n++; }
    if (i < 0 && n == 1) i = hit;
    regsz321(k, "Driver", drv, sizeof drv); RegCloseKey(k);
    if (i >= 0) { *bus = busof321(g_pci[i].cfg[2] >> 8); return g_pcinode[i]; }
    if (!lstrcmpiA(drv, "atapi")) *bus = 3;                                            /* (NT's own IDE driver without a PCI controller) */
    return -1;
}

/* ---- what a disk is ----------------------------------------------------------------- */
static void take321(char *o, const BYTE *s, int n)                                     /* a field of an INQUIRY answer: blanks around it off */
{ int i = 0, j = 0; while (i < n && (s[i] == ' ' || !s[i])) i++; for (; i < n && s[i]; i++) o[j++] = (char)(s[i] < ' ' || s[i] > 0x7E ? ' ' : s[i]); while (j && o[j - 1] == ' ') j--; o[j] = 0; }
static int inquiry321(DVFACT *f)                                                       /* what the port knows of the device: 1 = there */
{
    char p[24]; HANDLE h; BYTE *b; DWORD got = 0, o; int r = 0;
    wsprintfA(p, "\\\\.\\Scsi%d:", f->port);
    h = CreateFileA(p, GENERIC_READ | GENERIC_WRITE, RW321, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) h = CreateFileA(p, 0, RW321, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    b = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 8192);
    if (b && CALL321(h, 0x0004100CUL /* IOCTL_SCSI_GET_INQUIRY_DATA */, b, 8192, &got) && got > 12 && f->path < b[0] && 4 + 8 * (DWORD)(f->path + 1) <= got) {
        for (o = *(DWORD *)(b + 4 + 8 * f->path + 4); o && o + 12 + 36 <= got; o = *(DWORD *)(b + o + 8))
            if (b[o + 1] == f->target && b[o + 2] == f->lun) {
                const BYTE *q = b + o + 12; f->type = q[0] & 31; f->removable = q[1] >> 7; take321(f->vendor, q + 8, 8); take321(f->product, q + 16, 16); take321(f->rev, q + 32, 4); r = 1; break;
            }
    }
    if (b) HeapFree(GetProcessHeap(), 0, b);
    CloseHandle(h);
    if (!r) {                                                                          /* a port that does not say: the device map */
        char key[160], id[64], ty[32]; HKEY k;
        wsprintfA(key, "HARDWARE\\DEVICEMAP\\Scsi\\Scsi Port %d\\Scsi Bus %d\\Target Id %d\\Logical Unit Id %d", f->port, f->path, f->target, f->lun);
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, key, 0, KEY_READ, &k) == ERROR_SUCCESS) {
            if (regsz321(k, "Identifier", id, sizeof id)) { if (lstrlenA(id) >= 24) { take321(f->vendor, (BYTE *)id, 8); take321(f->product, (BYTE *)id + 8, 16); take321(f->rev, (BYTE *)id + 24, 4); } else take321(f->product, (BYTE *)id, 40); r = 1; }
            if (regsz321(k, "Type", ty, sizeof ty)) f->type = !lstrcmpiA(ty, "CdRomPeripheral") ? 5 : !lstrcmpiA(ty, "TapePeripheral") ? 1 : 0;
            RegCloseKey(k);
        }
    }
    return r;
}
static void vpd321(HANDLE h, DVFACT *f)                                                /* INQUIRY page 80h: the serial number, from the device */
{
    WCHAR n[300]; int k; DWORD a, b, got = 0; HANDLE g; BYTE q[80 + 96];
    if (!rexsh_devname(h, n, &k, &a, &b) || (g = rexsh_reopen(n, GENERIC_READ | GENERIC_WRITE)) == NULL) return;
    memset(q, 0, sizeof q); *(WORD *)q = 44; q[3] = (BYTE)f->path; q[4] = (BYTE)f->target; q[5] = (BYTE)f->lun; q[6] = 6; q[7] = 24; q[8] = 1; *(DWORD *)(q + 12) = 96; *(DWORD *)(q + 16) = 5; *(DWORD *)(q + 20) = 80; *(DWORD *)(q + 24) = 48;
    q[28] = 0x12; q[29] = 1; q[30] = 0x80; q[32] = 96;
    if ((DeviceIoControl)(g, 0x0004D004UL, q, sizeof q, q, sizeof q, &got, NULL) && !q[2] && q[81] == 0x80 && q[83] && q[83] <= 60) take321(f->serial, q + 84, q[83]);
    CloseHandle(g);
}
int dv_facts(HANDLE h, DVFACT *f)
{
    BYTE geo[24], ad[8]; DWORD got = 0; int g; DUTREE *u;
    memset(f, 0, sizeof *f); f->type = f->removable = f->port = f->path = f->target = f->lun = f->ctl = f->slot = -1;
    g = CALL321(h, 0x00070000UL /* IOCTL_DISK_GET_DRIVE_GEOMETRY */, geo, sizeof geo, &got) && got >= 12;
    if (g) { f->removable = *(DWORD *)(geo + 8) != 12 /* FixedMedia */; f->type = 0; }
    if (CALL321(h, 0x00041018UL /* IOCTL_SCSI_GET_ADDRESS */, ad, sizeof ad, &got) && got >= 8) {
        f->port = ad[4]; f->path = ad[5]; f->target = ad[6]; f->lun = ad[7];
        du_scan(); u = du_tree();
        if (u->ok && u->scsiport == f->port) {                                         /* the USB driver's port: the target is a place for a disk */
            f->bus = 7; f->slot = f->target;
            if (f->target >= u->nslot || !u->s[f->target].on) { f->empty = 1; return 1; }
            inquiry321(f);
            { DUSLOT *s = &u->s[f->target]; if (!f->product[0] && !f->vendor[0]) { lstrcpyA(f->vendor, s->vendor); lstrcpyA(f->product, s->product); lstrcpyA(f->rev, s->rev); f->type = s->type; } if (s->dev >= 0) { lstrcpyA(f->serial, u->d[s->dev].serial); f->ctl = u->d[s->dev].node; } }
            return 1;
        }
        dv_lock(); if (g_npci < 0) pciload321(); f->ctl = port321(f->port, &f->bus); dv_unlock();
        inquiry321(f); vpd321(h, f);
        return 1;
    }
    if (!g) return 0;
    if (rexsh_atdisk(h, f->product, f->rev, f->serial)) { f->bus = 3; dv_lock(); if (g_npci < 0) pciload321(); { int k = byaddr321(0x1F0); f->ctl = k >= 0 ? g_pcinode[k] : -1; } dv_unlock(); }
    return 1;
}

/* ---- the look round ------------------------------------------------------------------ */
static char *pad321(char *d, const char *s, int n) { dv_clean(d, s, n, 1); return d; }
static void drive321(int kind, int num, HANDLE h, const char *dos)                     /* a disk or a CD drive */
{
    DVFACT f; char id[300], v[12], p[44], r[12], w[80]; int i, neu, cd = kind == DV_CDROM, k; DVNODE *n; const char *what = cd ? "CDROM" : "DISK", *w2 = cd ? "CdRom" : "Disk";
    if (!dv_facts(h, &f) || f.empty) return;
    if (f.bus == 7) {                                                                  /* USB: named by the stick's serial number */
        DUTREE *u = du_tree(); DUDEV *d = u->s[f.slot].dev >= 0 ? &u->d[u->s[f.slot].dev] : NULL;
        dv_clean(v, f.vendor, 8, 0); dv_clean(p, f.product, 16, 0); dv_clean(r, f.rev, 4, 0);
        if (f.serial[0]) { char s[64]; dv_clean(s, f.serial, 60, 0); wsprintfA(id, "USBSTOR\\%s&VEN_%s&PROD_%s&REV_%s\\%s&%u", what, v, p, r, s, u->s[f.slot].lun); }
        else wsprintfA(id, "USBSTOR\\%s&VEN_%s&PROD_%s&REV_%s\\6&%X&0&%u", what, v, p, r, dv_hash(d && dv_any(d->node) ? dv_any(d->node)->t[DVT_ID] : "USB"), u->s[f.slot].lun);
    } else if (f.port >= 0) {
        dv_clean(v, f.vendor, 8, 0); dv_clean(p, f.product, 16, 0); dv_clean(r, f.rev, 4, 0);
        wsprintfA(id, "SCSI\\%s&VEN_%s&PROD_%s&REV_%s\\4&%X&%X&%02X%02X%02X", what, v, p, r, dv_hash(dv_any(f.ctl) ? dv_any(f.ctl)->t[DVT_ID] : "SCSI"), f.port, f.path, f.target, f.lun);
    } else {                                                                           /* ATDISK: the serial number as the disk keeps it, two letters turned round, in hexadecimal */
        char mo[44], fw[12], se[44], hx[44]; int j, L = lstrlenA(f.serial); pad321(mo, f.product, 40); pad321(fw, f.rev, 8);
        for (j = 0; j < 20; j++) se[j] = (char)(j < L ? f.serial[j] : ' ');
        for (j = 0; j < 20; j++) wsprintfA(hx + 2 * j, "%02X", (BYTE)se[j ^ 1]);
        if (f.product[0]) wsprintfA(id, "IDE\\%s%s%s\\%s", what, mo, fw, f.serial[0] ? hx : ""); else wsprintfA(id, "ROOT\\%s\\%04d", what, num);
        if (f.product[0] && !f.serial[0]) wsprintfA(id + lstrlenA(id), "5&%X&0&%d.0.0", dv_hash("IDE"), num);
    }
    i = dv_add(kind, f.ctl, id, &neu); if (i < 0) return;
    n = dv_any(i); n->num = num; dv_set(i, DVT_DOS, dos);
    { WCHAR nw[300]; char na[300]; int kd; DWORD a, b; if (rexsh_devname(h, nw, &kd, &a, &b)) { WideCharToMultiByte(CP_ACP, 0, nw, -1, na, sizeof na, NULL, NULL); dv_set(i, DVT_NT, na); } }
    if (!neu) return;
    rexsh_trace("devices: new", id, (DWORD)i, (DWORD)f.bus);
    dv_set(i, DVT_DESC, cd ? "CD-ROM Drive" : "Disk drive"); dv_set(i, DVT_MFG, cd ? "(Standard CD-ROM drives)" : "(Standard disk drives)"); dv_set(i, DVT_SERVICE, cd ? "cdrom" : "disk");
    dv_class(i, cd ? 0x4D36E965UL : 0x4D36E967UL, cd ? "CDROM" : "DiskDrive");
    if (f.bus == 7) wsprintfA(w, "%s%s%s USB Device", f.vendor, f.vendor[0] ? " " : "", f.product); else if (f.port >= 0) wsprintfA(w, "%s%s%s SCSI %s Device", f.vendor, f.vendor[0] ? " " : "", f.product, cd ? "CdRom" : "Disk"); else lstrcpyA(w, f.product);
    dv_set(i, DVT_FRIENDLY, w[0] ? w : cd ? "CD-ROM Drive" : "Disk drive");
    dv_set(i, DVT_HW, NULL); dv_set(i, DVT_COMPAT, NULL);
    if (f.bus == 7 || f.port >= 0) {
        const char *en = f.bus == 7 ? "USBSTOR" : "SCSI"; char pv[12], pp[20], pr[8]; pad321(pv, f.vendor, 8); pad321(pp, f.product, 16); pad321(pr, f.rev, 4);
        wsprintfA(id, "%s\\%s%s%s%s", en, w2, pv, pp, pr); dv_more(i, DVT_HW, id); wsprintfA(id, "%s\\%s%s%s", en, w2, pv, pp); dv_more(i, DVT_HW, id); wsprintfA(id, "%s\\%s%s", en, w2, pv); dv_more(i, DVT_HW, id);
        pr[1] = 0; wsprintfA(id, "%s\\%s%s%s", en, pv, pp, pr); dv_more(i, DVT_HW, id); dv_more(i, DVT_HW, id + lstrlenA(en) + 1);
        if (f.bus == 7) dv_more(i, DVT_HW, cd ? "USBSTOR\\GenCdRom" : "USBSTOR\\GenDisk"); dv_more(i, DVT_HW, cd ? "GenCdRom" : "GenDisk");
        wsprintfA(id, "%s\\%s", en, w2); dv_more(i, DVT_COMPAT, id); wsprintfA(id, "%s\\RAW", en); dv_more(i, DVT_COMPAT, id);
    } else {
        char mo[44], fw[12]; pad321(mo, f.product, 40); pad321(fw, f.rev, 8);
        wsprintfA(id, "IDE\\%s%s%s", w2, mo, fw); dv_more(i, DVT_HW, id); wsprintfA(id, "IDE\\%s%s", mo, fw); dv_more(i, DVT_HW, id); wsprintfA(id, "IDE\\%s%s", w2, mo); dv_more(i, DVT_HW, id); wsprintfA(id, "%s%s", mo, fw); dv_more(i, DVT_HW, id); dv_more(i, DVT_HW, cd ? "GenCdRom" : "GenDisk");
    }
    n->caps = f.serial[0] && f.bus == 7 ? 0x10 : 0; n->has = DVH_CAPS | DVH_REMOVAL; n->removal = f.bus == 7 ? 3 : 1;                                     /* CM_REMOVAL_POLICY_EXPECT_SURPRISE_REMOVAL, _NO_REMOVAL */
    if (f.port >= 0 && f.bus != 7) { wsprintfA(w, "Bus Number %d, Target Id %d, LUN %d", f.path, f.target, f.lun); dv_set(i, DVT_LOCATION, w); n->address = (DWORD)f.target << 16 | (DWORD)f.lun; n->busno = (DWORD)f.path; n->has |= DVH_ADDRESS | DVH_BUSNO; }
    for (k = f.ctl; k >= 0 && !dv_any(k)->t[DVT_PATHS]; k = dv_any(k)->parent) ;
    if (k >= 0 && f.port >= 0 && f.bus != 7) { wsprintfA(id, "%s#SCSI(P%02XT%02XL%02X)", dv_any(k)->t[DVT_PATHS], f.path, f.target, f.lun); dv_set(i, DVT_PATHS, NULL); dv_more(i, DVT_PATHS, id); }
}
static int ofdisk321(int kind, int num) { int i; DVNODE *n; for (i = 0; i < dv_count(); i++) if ((n = dv_node(i)) != NULL && n->kind == kind && n->num == num) return i; return -1; }
/* a fixed disk's volume is named by the disk's signature and its place, as on Windows XP; asked once for each */
static void volid321(int letter, int disk, int part, char *id)
{
    static struct { int disk, part; char id[100]; } had[26]; char p[24]; HANDLE h; BYTE b[8 + 32 * 32]; DWORD got = 0, sig = 0; int ok = 0;
    if (had[letter].id[0] && had[letter].disk == disk && had[letter].part == part) { lstrcpyA(id, had[letter].id); return; }
    wsprintfA(p, "\\\\.\\PhysicalDrive%d", disk); h = CreateFileA(p, GENERIC_READ, RW321, NULL, OPEN_EXISTING, 0, NULL);
    if (h != INVALID_HANDLE_VALUE) { if (CALL321(h, 0x0007400CUL /* IOCTL_DISK_GET_DRIVE_LAYOUT */, b, sizeof b, &got)) sig = *(DWORD *)(b + 4); CloseHandle(h); }
    wsprintfA(p, "\\\\.\\%c:", 'A' + letter); h = CreateFileA(p, GENERIC_READ, RW321, NULL, OPEN_EXISTING, 0, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        if (CALL321(h, 0x00074004UL /* IOCTL_DISK_GET_PARTITION_INFO */, b, 64, &got) && got >= 24) {
            DWORD *q = (DWORD *)b; char o[20], l[20]; if (q[1]) wsprintfA(o, "%lX%08lX", q[1], q[0]); else wsprintfA(o, "%lX", q[0]); if (q[3]) wsprintfA(l, "%lX%08lX", q[3], q[2]); else wsprintfA(l, "%lX", q[2]);
            wsprintfA(id, "STORAGE\\VOLUME\\1&30A96598&0&SIGNATURE%lXOFFSET%sLENGTH%s", sig, o, l); ok = 1;
        }
        CloseHandle(h);
    }
    if (!ok) wsprintfA(id, "STORAGE\\VOLUME\\1&30A96598&0&HARDDISK%dPARTITION%d", disk, part);
    had[letter].disk = disk; had[letter].part = part; lstrcpyA(had[letter].id, id);
}
static void volumes321(void)
{
    static const char HD[] = "\\device\\harddisk", PT[] = "\\partition"; int L, i, neu, par, ft = -1; DWORD m = GetLogicalDrives(); char r[4], t[MAX_PATH], id[300], dos[8]; DVNODE *n;
    r[1] = ':'; r[3] = 0;
    for (L = 0; L < 26; L++) {
        int disk = -1, part = 0, k, fixed;
        if (!((m >> L) & 1)) continue;
        r[0] = (char)('A' + L); r[2] = '\\'; k = (int)GetDriveTypeA(r); if (k != DRIVE_FIXED && k != DRIVE_REMOVABLE && k != DRIVE_CDROM) continue;
        fixed = k == DRIVE_FIXED; r[2] = 0; if (!QueryDosDeviceA(r, t, sizeof t)) continue;
        CharLowerA(t); wsprintfA(dos, "\\\\.\\%c:", 'A' + L);
        if (!memcmp(t, "\\device\\floppy", 14)) {
            int nf = t[14] - '0'; wsprintfA(id, "FDC\\GENERIC_FLOPPY_DRIVE\\5&%X&0&%d", dv_hash("FDC"), nf); i = dv_add(DV_FLOPPY, -1, id, &neu); if (i < 0) continue;
            n = dv_any(i); n->num = L; dv_set(i, DVT_DOS, dos); dv_set(i, DVT_NT, t); if (!neu) continue;
            dv_set(i, DVT_DESC, "Floppy disk drive"); dv_set(i, DVT_MFG, "(Standard floppy disk drives)"); dv_set(i, DVT_SERVICE, "flpydisk"); dv_class(i, 0x4D36E980UL, "FloppyDisk"); dv_set(i, DVT_HW, NULL); dv_more(i, DVT_HW, "FDC\\GENERIC_FLOPPY_DRIVE"); dv_set(i, DVT_COMPAT, NULL); dv_more(i, DVT_COMPAT, "GenFloppyDisk");
            n->removal = 1; n->caps = 0; n->has = DVH_CAPS | DVH_REMOVAL;
            continue;
        }
        if (!memcmp(t, "\\device\\cdrom", 13)) { i = ofdisk321(DV_CDROM, t[13] - '0'); if (i >= 0) dv_set(i, DVT_DOS, dos); continue; }        /* its volume is the drive's own interface */
        if (!memcmp(t, HD, 16)) { for (k = 16, disk = 0; t[k] >= '0' && t[k] <= '9'; k++) disk = disk * 10 + t[k] - '0'; if (!memcmp(t + k, PT, 10)) for (k += 10; t[k] >= '0' && t[k] <= '9'; k++) part = part * 10 + t[k] - '0'; }
        par = disk >= 0 ? ofdisk321(DV_DISK, disk) : -1;
        if (!fixed) {                                                                  /* a stick's volume belongs to the stick */
            if (par < 0) continue;                                                     /* (a letter of a place without one) */
            if (part > 1) wsprintfA(id, "STORAGE\\REMOVABLEMEDIA\\7&%X&0&RM&%d", dv_hash(dv_any(par)->t[DVT_ID]), part); else wsprintfA(id, "STORAGE\\REMOVABLEMEDIA\\7&%X&0&RM", dv_hash(dv_any(par)->t[DVT_ID]));
        } else {
            if (ft < 0) { ft = dv_add(DV_FTDISK, -1, "ROOT\\FTDISK\\0000", &neu); if (neu) { dv_set(ft, DVT_DESC, "Volume Manager"); dv_set(ft, DVT_MFG, "(Standard system devices)"); dv_set(ft, DVT_SERVICE, "ftdisk"); dv_class(ft, 0x4D36E97DUL, "System"); dv_set(ft, DVT_HW, NULL); dv_more(ft, DVT_HW, "ROOT\\FTDISK"); } }
            if (disk >= 0) volid321(L, disk, part, id); else { char c[60]; dv_clean(c, t, 58, 0); for (k = 0; c[k]; k++) if (c[k] == '\\') c[k] = '_'; wsprintfA(id, "STORAGE\\VOLUME\\1&30A96598&0&%s", c); }
        }
        i = dv_add(DV_VOLUME, fixed ? ft : par, id, &neu); if (i < 0) continue;
        n = dv_any(i); n->num = L; n->use = disk; n->use2 = part; dv_set(i, DVT_DOS, dos); r[2] = 0; if (QueryDosDeviceA(r, t, sizeof t)) dv_set(i, DVT_NT, t);
        if (!neu) continue;
        dv_set(i, DVT_DESC, "Generic volume"); dv_set(i, DVT_MFG, "Microsoft"); dv_class(i, DVC_VOLUME, "Volume"); dv_set(i, DVT_HW, NULL); dv_more(i, DVT_HW, fixed ? "STORAGE\\Volume" : "STORAGE\\RemovableMedia");
        n->caps = 0; n->removal = fixed ? 1 : 3; n->has = DVH_CAPS | DVH_REMOVAL;
    }
}
void dvnt_scan(void)
{
    int i; char p[32]; HANDLE h;
    pciscan321(); du_scan();
    for (i = 0; i < 32; i++) {
        wsprintfA(p, "\\\\.\\PhysicalDrive%d", i); h = CreateFileA(p, 0, RW321, NULL, OPEN_EXISTING, 0, NULL);
        if (h == INVALID_HANDLE_VALUE) continue;
        drive321(DV_DISK, i, h, p); CloseHandle(h);
    }
    for (i = 0; i < 10; i++) {
        wsprintfA(p, "\\\\.\\CdRom%d", i); h = CreateFileA(p, 0, RW321, NULL, OPEN_EXISTING, 0, NULL);
        if (h == INVALID_HANDLE_VALUE) break;
        drive321(DV_CDROM, i, h, p); CloseHandle(h);
    }
    volumes321();
}
