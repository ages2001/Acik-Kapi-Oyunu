/*
 * shimapi322.c - RetroExtender shim, batch 322: the devices of a computer with
 *                Windows 95 / 98 / ME, as Windows 2000 lists them (rexdevs.h)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Those systems have a tree of devices, Configuration Manager's, but no names
 * for disks and no interfaces: a disk tool that lists the interfaces of the
 * class "disk" finds nothing (BOOTICE 1.3.4 and Rufus 4.16 on Windows 95).
 * What is there, read from the registry (measured on Windows 95 RTM):
 *
 *   HKEY_DYN_DATA\Config Manager\Enum\C29...     one key for each device that is
 *       present; HardWareKey is the name of its entry in the next one
 *   HKLM\Enum\ENUMERATOR\DEVICE\INSTANCE          Class, DeviceDesc, Mfg, Driver,
 *       HardwareID and CompatibleIDs (lists with commas), and for a disk
 *       Manufacturer, ProductId, RevisionLevel, Removable, Int13, SCSITargetID,
 *       SCSILUN and CurrentDriveLetterAssignment ("C", "CD", "")
 *   the instance of a child begins with its parent's whole name, '\' as '&':
 *       ESDI\GENERIC_IDE__DISK_TYPE95_\MF&CHILD0000&PCI&VEN_8086&DEV_7010&BUS_00&DEV_01&FUNC_0100
 *       is a child of MF\CHILD0000\PCI&VEN_8086&DEV_7010&BUS_00&DEV_01&FUNC_01
 *
 * The number of a disk, that of \\.\PhysicalDriveN (shimapi245.c), is the one
 * its drive letter answers with; a disk without a letter gets the number that
 * is left, when only one is.  Nothing is made up: what no entry says is not
 * there.
 *
 * USB: with the WINUSB driver the registry has "WINUSB\VID_46F4&PID_0001\B00D03F0P1"
 * of the class DiskDrive and no maker, product or letter; the driver itself knows
 * them (shimapi323.c).  Its devices are listed as Windows 2000 lists USB devices,
 * a stick as "USBSTOR\DISK&VEN_...&PROD_...\<serial number>&0" below its device:
 * what programs look at to tell a stick from a hard disk.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#include "rexdevs.h"

#ifdef _WIN64
void dv9x_scan(void) { }
int dv9x_pci(int bus, int dev, int fn) { (void)bus; (void)dev; (void)fn; return -1; }
int dv9x_fact(int disk, DVFACT *f) { (void)disk; (void)f; return 0; }
int dv9x_bus(int disk) { (void)disk; return 0; }
#else
HANDLE WINAPI rex_CreateFileA(LPCSTR n, DWORD a, DWORD sh, LPSECURITY_ATTRIBUTES sa, DWORD c, DWORD f, HANDLE t);
BOOL WINAPI rex_DeviceIoControl(HANDLE h, DWORD c, LPVOID in, DWORD ni, LPVOID out, DWORD no, LPDWORD r, LPOVERLAPPED o);
BOOL WINAPI rex_CloseHandle(HANDLE h);
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

#define MAX322 160
#define DYN322 ((HKEY)(ULONG_PTR)0x80000006UL)                            /* HKEY_DYN_DATA */
#define RW322 (FILE_SHARE_READ | FILE_SHARE_WRITE)
typedef struct { char id[260], up[260]; int node; } PR322;                 /* its name, and the same as a child's instance begins with */
static PR322 *g_p; static int g_np;
static struct { char name[100]; } g_wu[24]; static int g_nwu;            /* entries of WINUSB's */

static int str322(HKEY k, const char *name, char *out, DWORD cap)
{
    DWORD n = cap - 1, t = 0; int i;
    out[0] = 0;
    if (RegQueryValueExA(k, name, NULL, &t, (BYTE *)out, &n) != ERROR_SUCCESS || t != REG_SZ) { out[0] = 0; return 0; }
    out[n < cap ? n : cap - 1] = 0;
    for (i = lstrlenA(out); i > 0 && out[i - 1] == ' '; i--) out[i - 1] = 0;
    return out[0] != 0;
}
static int byte322(HKEY k, const char *name)                               /* -1: no such value */
{ BYTE b[4]; DWORD n = sizeof b, t = 0; b[0] = 0; return RegQueryValueExA(k, name, NULL, &t, b, &n) == ERROR_SUCCESS && n ? b[0] : -1; }
static int begins322(const char *s, const char *with) { while (*with) { char a = *s++, b = *with++; if (a >= 'a' && a <= 'z') a -= 32; if (b >= 'a' && b <= 'z') b -= 32; if (a != b) return 0; } return 1; }
static DWORD hex322(const char *s, int *n) { DWORD v = 0; for (*n = 0; ; s++, (*n)++) { char c = *s; if (c >= '0' && c <= '9') v = v << 4 | (DWORD)(c - '0'); else if ((c | 32) >= 'a' && (c | 32) <= 'f') v = v << 4 | (DWORD)((c | 32) - 'a' + 10); else return v; } }
static void list322(int i, int t, char *s)                                 /* "a,b,c" */
{
    char *e;
    dv_set(i, t, NULL);
    for (; *s; s = e) { for (e = s; *e && *e != ','; e++) ; if (*e) *e++ = 0; if (*s) dv_more(i, t, s); }
}
static const struct { const char *name; DWORD guid; } CL322[] = {
    { "DiskDrive", 0x4D36E967UL }, { "CDROM", 0x4D36E965UL }, { "hdc", 0x4D36E96AUL }, { "SCSIAdapter", 0x4D36E97BUL }, { "fdc", 0x4D36E969UL }, { "System", 0x4D36E97DUL },
    { "Display", 0x4D36E968UL }, { "Keyboard", 0x4D36E96BUL }, { "Mouse", 0x4D36E96FUL }, { "Net", 0x4D36E972UL }, { "Ports", 0x4D36E978UL }, { "MEDIA", 0x4D36E96CUL }, { "Modem", 0x4D36E96DUL },
    { "Monitor", 0x4D36E96EUL }, { "Printer", 0x4D36E979UL }, { "USB", DVC_USB }, { "HID", DVC_HID }, { "Unknown", 0x4D36E97EUL }
};
/* which disk has this drive letter, and which partition of it is it?  -1: none that is known */
static int disk322(int letter, int *part)
{
    char p[8]; HANDLE h; DWORD b[3], got = 0; int d = -1;
    *part = 0; lstrcpyA(p, "\\\\.\\?:"); p[4] = (char)('A' + letter);
    h = rex_CreateFileA(p, 0, RW322, NULL, OPEN_EXISTING, 0, NULL); if (h == INVALID_HANDLE_VALUE) return -1;
    if (rex_DeviceIoControl(h, 0x002D1080UL /* IOCTL_STORAGE_GET_DEVICE_NUMBER */, NULL, 0, b, sizeof b, &got, NULL) && got >= 12 && b[0] == 7) { d = (int)b[1]; *part = (int)b[2]; }
    rex_CloseHandle(h);
    return d;
}
static int inst322(const char *id, const char *w) { int i, k = 0; for (i = 0; id[i]; i++) if (id[i] == '\\') k = i + 1; return begins322(id + k, w); }
/* one present device: its entry NAME in HKLM\Enum */
static void one322(const char *name, int usb)
{
    HKEY k; char b[600], cl[40], man[40], prod[60], let[40]; int i, neu, kind = DV_OTHER, n, c, floppy = begins322(name, "FLOP\\"); DVNODE *d; PR322 *p;
    if (g_np == MAX322 || lstrlenA(name) >= 250) return;
    if (!usb && (begins322(name, "WINUSB\\") || inst322(name, "WINUSB&"))) { if (g_nwu < 24 && lstrlenA(name) < 100) lstrcpyA(g_wu[g_nwu++].name, name); return; }
    wsprintfA(b, "Enum\\%s", name);
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, b, 0, KEY_READ, &k) != ERROR_SUCCESS) return;
    str322(k, "Class", cl, sizeof cl); str322(k, "CurrentDriveLetterAssignment", let, sizeof let);
    if (!lstrcmpiA(cl, "DiskDrive")) kind = floppy ? DV_FLOPPY : DV_DISK;
    else if (!lstrcmpiA(cl, "CDROM")) kind = DV_CDROM;
    else if (begins322(name, "PCI\\")) kind = DV_PCI;
    else if (begins322(name, "USB\\VID_")) kind = DV_USB;                   /* (a hub is no interface here: nothing answers for it) */
    i = dv_add(kind, -1, name, &neu);
    if (i >= 0) {
        d = dv_any(i); p = &g_p[g_np++]; p->node = i; lstrcpyA(p->id, name); lstrcpyA(p->up, name);
        for (c = 0; p->up[c]; c++) if (p->up[c] == '\\') p->up[c] = '&';
        if (kind == DV_FLOPPY || kind == DV_CDROM) {
            d->num = -1; dv_set(i, DVT_DOS, NULL);
            if (let[0]) { d->num = kind == DV_FLOPPY ? (let[0] | 32) - 'a' : 0; wsprintfA(b, "\\\\.\\%c:", let[0]); dv_set(i, DVT_DOS, b); }
        }
        if (neu) {
            rexsh_trace("devices: new", name, (DWORD)i, (DWORD)kind);
            if (str322(k, "DeviceDesc", b, 200)) dv_set(i, DVT_DESC, b);
            if (str322(k, "Mfg", b, 200)) dv_set(i, DVT_MFG, b);
            if (str322(k, "Driver", b, 200)) dv_set(i, DVT_DRIVER, b);
            if (str322(k, "HardwareID", b, sizeof b)) list322(i, DVT_HW, b);
            if (str322(k, "CompatibleIDs", b, sizeof b)) {
                char *q = b; for (; *q; q++) if (begins322(q, "CC_")) { DWORD v = hex322(q + 3, &n); if (n == 4) v <<= 8; if (n == 4 || n == 6) d->cls32 = v; break; }      /* PCI\CC_0101, CC_010180 */
                list322(i, DVT_COMPAT, b);
            }
            for (n = 0; n < (int)(sizeof CL322 / sizeof CL322[0]); n++) if (!lstrcmpiA(cl, CL322[n].name)) { dv_class(i, CL322[n].guid, CL322[n].name); break; }
            if (kind == DV_FLOPPY) dv_class(i, 0x4D36E980UL, "FloppyDisk");
            str322(k, "Manufacturer", man, sizeof man); str322(k, "ProductId", prod, sizeof prod);
            if (kind == DV_DISK || kind == DV_CDROM || kind == DV_FLOPPY) {
                wsprintfA(b, "%s%s%s", man, man[0] && prod[0] ? " " : "", prod); if (b[0]) dv_set(i, DVT_FRIENDLY, b);
                dv_set(i, DVT_SERVICE, kind == DV_DISK ? "disk" : kind == DV_CDROM ? "cdrom" : "flpydisk");
                d->removal = begins322(name, "USB") ? 3 : 1; d->caps = 0; d->has |= DVH_CAPS | DVH_REMOVAL;
                if (str322(k, "SCSITargetID", b, 16)) { int t = b[0] - '0', l = str322(k, "SCSILUN", man, 16) ? man[0] - '0' : 0; wsprintfA(b, "Bus Number 0, Target Id %d, LUN %d", t, l); dv_set(i, DVT_LOCATION, b); d->address = (DWORD)t << 16 | (DWORD)l; d->has |= DVH_ADDRESS; }
            }
            if (kind == DV_PCI) {                                          /* ...\BUS_00&DEV_01&FUNC_01 */
                const char *q; DWORD bus = 0, dev = 0, fn = 0; int last = 0; for (n = 0; name[n]; n++) if (name[n] == '\\') last = n + 1;
                for (q = name + last; *q; q++) { if (begins322(q, "BUS_")) bus = hex322(q + 4, &n); if (begins322(q, "DEV_")) dev = hex322(q + 4, &n); if (begins322(q, "FUNC_")) fn = hex322(q + 5, &n); }
                d->use = (int)(bus << 8 | dev << 3 | fn); d->address = dev << 16 | fn; d->busno = bus; d->has |= DVH_ADDRESS | DVH_BUSNO;
                wsprintfA(b, "PCI bus %lu, device %lu, function %lu", bus, dev, fn); dv_set(i, DVT_LOCATION, b);
            }
        }
    }
    RegCloseKey(k);
}
static void parents322(void)
{
    int i, j, best, len; const char *inst; char *q;
    for (i = 0; i < g_np; i++) {
        for (inst = g_p[i].id, q = g_p[i].id; *q; q++) if (*q == '\\') inst = q + 1;
        best = -1; len = 0;
        for (j = 0; j < g_np; j++) { int L = lstrlenA(g_p[j].up); if (j != i && L > len && begins322(inst, g_p[j].up)) { best = g_p[j].node; len = L; } }
        dv_any(g_p[i].node)->parent = best;
    }
}
int dv9x_pci(int bus, int dev, int fn) { int i; DVNODE *n; for (i = 0; i < dv_count(); i++) if ((n = dv_node(i)) != NULL && n->kind == DV_PCI && n->use == (bus << 8 | dev << 3 | fn)) return i; return -1; }
static void padded322(char *o, const char *s, int n) { int i; for (i = 0; i < n; i++) o[i] = s[0] ? *s++ : '_'; o[n] = 0; for (i = 0; i < n; i++) if (o[i] == ' ' || o[i] == ',') o[i] = '_'; }
/* a disk on USB, place N of the driver's list: named by the stick's serial number, below its USB device */
static void stick322(DUTREE *u, int n)
{
    DUSLOT *t = &u->s[n]; DUDEV *v = &u->d[t->dev]; char id[300], a[12], b[20], c[8], w[80]; int i, neu; DVNODE *d;
    dv_clean(a, t->vendor, 8, 0); dv_clean(b, t->product, 16, 0); dv_clean(c, t->rev, 4, 0);
    if (v->serial[0]) { char s[44]; dv_clean(s, v->serial, 39, 0); wsprintfA(id, "USBSTOR\\DISK&VEN_%s&PROD_%s&REV_%s\\%s&%d", a, b, c, s, t->lun); }
    else wsprintfA(id, "USBSTOR\\DISK&VEN_%s&PROD_%s&REV_%s\\6&%lX&0&%d", a, b, c, dv_hash(dv_any(v->node)->t[DVT_ID]), t->lun);
    i = dv_add(DV_DISK, v->node, id, &neu); if (i < 0) return;
    d = dv_any(i); d->kind = DV_DISK; d->num = -1; d->use = n; dv_set(i, DVT_DOS, NULL); g_p[g_np].node = i; lstrcpyA(g_p[g_np].id, id); g_p[g_np].up[0] = 0; g_np++;
    if (!neu) return;
    rexsh_trace("devices: new", id, (DWORD)i, 7);
    dv_set(i, DVT_DESC, "Disk drive"); dv_set(i, DVT_MFG, "(Standard disk drives)"); dv_set(i, DVT_SERVICE, "disk"); dv_class(i, 0x4D36E967UL, "DiskDrive");
    wsprintfA(w, "%s%s%s USB Device", t->vendor, t->vendor[0] ? " " : "", t->product); dv_set(i, DVT_FRIENDLY, w);
    padded322(a, t->vendor, 8); padded322(b, t->product, 16); padded322(c, t->rev, 4);
    dv_set(i, DVT_HW, NULL); wsprintfA(id, "USBSTOR\\Disk%s%s%s", a, b, c); dv_more(i, DVT_HW, id); wsprintfA(id, "USBSTOR\\Disk%s%s", a, b); dv_more(i, DVT_HW, id); wsprintfA(id, "USBSTOR\\Disk%s", a); dv_more(i, DVT_HW, id); dv_more(i, DVT_HW, "USBSTOR\\GenDisk"); dv_more(i, DVT_HW, "GenDisk");
    dv_set(i, DVT_COMPAT, NULL); dv_more(i, DVT_COMPAT, "USBSTOR\\Disk"); dv_more(i, DVT_COMPAT, "USBSTOR\\RAW");
    d->caps = v->serial[0] ? 0x10 : 0; d->removal = 3; d->has = DVH_CAPS | DVH_REMOVAL;                    /* CM_REMOVAL_POLICY_EXPECT_SURPRISE_REMOVAL */
}
/* what \\.\PhysicalDriveN is, where a USB driver has told (shimapi245.c asks: the registry has nothing of it) */
int dv9x_fact(int disk, DVFACT *f)
{
    int i, r = 0; DVNODE *n; DUTREE *u; char q[4]; const char *l;
    dv_fresh(3000); dv_lock();
    for (i = 0; i < dv_count() && !r; i++) if ((n = dv_node(i)) != NULL && n->kind == DV_DISK && n->num == disk && n->use >= 0 && (u = du_tree())->ok && n->use < u->nslot && u->s[n->use].dev >= 0) {
        DUSLOT *t = &u->s[n->use];
        memset(f, 0, sizeof *f); f->bus = 7; f->type = 0; f->port = f->path = f->target = f->lun = f->ctl = -1; f->slot = n->use; f->removable = 0;
        l = du_letters(n->use); if (l[0]) { q[0] = l[0]; q[1] = ':'; q[2] = '\\'; q[3] = 0; f->removable = GetDriveTypeA(q) == DRIVE_REMOVABLE; }       /* (as the system has it) */
        lstrcpyA(f->vendor, t->vendor); lstrcpyA(f->product, t->product); lstrcpyA(f->rev, t->rev); lstrcpyA(f->serial, u->d[t->dev].serial);
        r = 1;
    }
    dv_unlock();
    return r;
}
/* the bus \\.\PhysicalDriveN is on, as STORAGE_BUS_TYPE: by the branch of the registry its device stands in (0: not known) */
int dv9x_bus(int disk)
{
    int i, k, r = 0; DVNODE *n;
    dv_fresh(3000); dv_lock();
    for (i = 0; i < dv_count() && !r; i++) if ((n = dv_node(i)) != NULL && n->kind == DV_DISK && n->num == disk) {
        if (n->use >= 0) { r = 7; break; }
        for (k = 0; k < g_np; k++) if (g_p[k].node == i) r = begins322(g_p[k].id, "SCSI\\") ? 1 : begins322(g_p[k].id, "ESDI\\") ? 3 : begins322(g_p[k].id, "USB") ? 7 : 0;
    }
    dv_unlock();
    return r;
}
void dv9x_scan(void)
{
    HKEY dyn, k; char sub[64], hw[260], p[40], id[300], r[4]; DWORD i, m; HANDLE h[16]; int n, L, part, left = 0, lone = -1, lonen = -1, neu; DVNODE *d; DUTREE *u;
    if (!g_p) g_p = (PR322 *)HeapAlloc(GetProcessHeap(), 0, sizeof(PR322) * MAX322);
    if (!g_p) return;
    g_np = g_nwu = 0;
    if (RegOpenKeyExA(DYN322, "Config Manager\\Enum", 0, KEY_READ, &dyn) == ERROR_SUCCESS) {
        for (i = 0; RegEnumKeyA(dyn, i, sub, sizeof sub) == ERROR_SUCCESS; i++) {
            if (RegOpenKeyExA(dyn, sub, 0, KEY_READ, &k) != ERROR_SUCCESS) continue;
            if (str322(k, "HardWareKey", hw, sizeof hw)) one322(hw, 0);
            RegCloseKey(k);
        }
        RegCloseKey(dyn);
    }
    parents322();
    du_scan(); u = du_tree();
    for (n = 0; n < g_nwu; n++) {
        L = u->ok ? du_byname(g_wu[n].name) : -1; if (L < 0) { one322(g_wu[n].name, 1); continue; }
        wsprintfA(id, "Enum\\%s", g_wu[n].name); if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, id, 0, KEY_READ, &k) == ERROR_SUCCESS) { if (str322(k, "CurrentDriveLetterAssignment", p, sizeof p)) du_hasletters(L, p); RegCloseKey(k); }
    }      /* (the driver says nothing of it: as the registry has it) */
    if (g_nwu) parents322();
    /* the disks that answer, and whose they are; held open so that the memory for the disk services is asked for once */
    for (n = 0; n < 16; n++) { wsprintfA(p, "\\\\.\\PhysicalDrive%d", n); h[n] = rex_CreateFileA(p, 0, RW322, NULL, OPEN_EXISTING, 0, NULL); if (h[n] == INVALID_HANDLE_VALUE) h[n] = NULL; }
    for (n = 0; n < g_np; n++) { d = dv_any(g_p[n].node); if (d->cls.Data1 == 0x4D36E967UL) { d->kind = DV_DISK; d->num = -1; dv_set(g_p[n].node, DVT_DOS, NULL); } }
    for (n = 0; u->ok && n < u->nslot && g_np < MAX322; n++) if (u->s[n].on && u->s[n].dev >= 0 && u->d[u->s[n].dev].node >= 0) stick322(u, n);
    m = GetLogicalDrives(); r[1] = ':'; r[2] = '\\'; r[3] = 0;
    for (n = 0; n < g_np; n++) if ((d = dv_any(g_p[n].node))->kind == DV_DISK) {      /* by the letters */
        char let[40], *q; let[0] = 0;
        if (d->use >= 0) lstrcpyA(let, du_letters(d->use));
        else { wsprintfA(id, "Enum\\%s", g_p[n].id); if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, id, 0, KEY_READ, &k) == ERROR_SUCCESS) { str322(k, "CurrentDriveLetterAssignment", let, sizeof let); RegCloseKey(k); } }
        for (q = let; *q && d->num < 0; q++) if ((*q | 32) >= 'c' && (*q | 32) <= 'z' && ((m >> ((*q | 32) - 'a')) & 1)) d->num = disk322((*q | 32) - 'a', &part);
    }
    /* a disk without a letter, and a number nobody has */
    for (n = 0; n < g_np; n++) { d = dv_any(g_p[n].node); if (d->kind == DV_DISK && d->num < 0) { left++; lone = g_p[n].node; } }
    for (n = 0; n < 16; n++) if (h[n]) { int have = 0; for (i = 0; i < (DWORD)g_np; i++) { d = dv_any(g_p[i].node); if (d->kind == DV_DISK && d->num == n) have = 1; } if (!have) { if (lonen >= 0) lonen = 99; else lonen = n; } }
    if (left == 1 && lonen >= 0 && lonen < 16) dv_any(lone)->num = lonen;
    for (n = 0; n < 16; n++) if (h[n]) {
        int have = -1;
        for (i = 0; i < (DWORD)g_np; i++) { d = dv_any(g_p[i].node); if (d->kind == DV_DISK && d->num == n) have = g_p[i].node; }
        wsprintfA(p, "\\\\.\\PhysicalDrive%d", n);
        if (have < 0) {                                                    /* a disk of the BIOS that Configuration Manager has no entry for (its driver is one of DOS) */
            wsprintfA(id, "ROOT\\DISK\\%04d", n); have = dv_add(DV_DISK, -1, id, &neu);
            if (have >= 0 && neu) { dv_set(have, DVT_DESC, "Disk drive"); dv_set(have, DVT_FRIENDLY, "Disk drive"); dv_set(have, DVT_SERVICE, "disk"); dv_class(have, 0x4D36E967UL, "DiskDrive"); dv_set(have, DVT_HW, NULL); dv_more(have, DVT_HW, "GenDisk"); dv_any(have)->num = n; dv_any(have)->has = DVH_CAPS | DVH_REMOVAL; dv_any(have)->removal = 1; }
        }
        if (have >= 0) dv_set(have, DVT_DOS, p);
    }
    m = GetLogicalDrives();
    for (L = 2; L < 26; L++) {
        int t, dk, par = -1; if (!((m >> L) & 1)) continue;
        r[0] = (char)('A' + L); t = (int)GetDriveTypeA(r); if (t != DRIVE_FIXED && t != DRIVE_REMOVABLE) continue;
        dk = disk322(L, &part); if (dk < 0) continue;
        for (n = 0; n < dv_count() && par < 0; n++) if ((d = dv_node(n)) != NULL && d->kind == DV_DISK && d->num == dk) par = n;
        /* its volume, named by the disk's signature and its place as on Windows XP */
        { BYTE b[8 + 32 * 32]; DWORD got = 0, sig = 0, *q = (DWORD *)b; char o[20], l[20]; HANDLE v;
          if (dk < 16 && h[dk] && rex_DeviceIoControl(h[dk], 0x0007400CUL /* IOCTL_DISK_GET_DRIVE_LAYOUT */, NULL, 0, b, sizeof b, &got, NULL)) sig = q[1];
          wsprintfA(p, "\\\\.\\%c:", 'A' + L); v = rex_CreateFileA(p, 0, RW322, NULL, OPEN_EXISTING, 0, NULL); o[0] = l[0] = '0'; o[1] = l[1] = 0;
          if (v != INVALID_HANDLE_VALUE) {
              if (rex_DeviceIoControl(v, 0x00074004UL /* IOCTL_DISK_GET_PARTITION_INFO */, NULL, 0, b, 64, &got, NULL) && got >= 24) { if (q[1]) wsprintfA(o, "%lX%08lX", q[1], q[0]); else wsprintfA(o, "%lX", q[0]); if (q[3]) wsprintfA(l, "%lX%08lX", q[3], q[2]); else wsprintfA(l, "%lX", q[2]); }
              rex_CloseHandle(v);
          }
          if (t == DRIVE_FIXED) wsprintfA(id, "STORAGE\\VOLUME\\1&30A96598&0&SIGNATURE%lXOFFSET%sLENGTH%s", sig, o, l);
          else { l[0] = 0; if (part > 1) wsprintfA(l, "&%d", part); wsprintfA(id, "STORAGE\\REMOVABLEMEDIA\\7&%lX&0&RM%s", dv_hash(par >= 0 ? dv_any(par)->t[DVT_ID] : p), l); } }
        n = dv_add(DV_VOLUME, par, id, &neu); if (n < 0) continue;
        d = dv_any(n); d->num = L; d->use = dk; d->use2 = part; dv_set(n, DVT_DOS, p); if (!neu) continue;
        dv_set(n, DVT_DESC, "Generic volume"); dv_set(n, DVT_MFG, "Microsoft"); dv_class(n, DVC_VOLUME, "Volume"); dv_set(n, DVT_HW, NULL); dv_more(n, DVT_HW, t == DRIVE_FIXED ? "STORAGE\\Volume" : "STORAGE\\RemovableMedia");
        d->caps = 0; d->removal = t == DRIVE_FIXED ? 1 : 3; d->has = DVH_CAPS | DVH_REMOVAL;
    }
    for (n = 0; n < 16; n++) if (h[n]) rex_CloseHandle(h[n]);
    /* a disk nobody can open has no interface: it stays in the tree, as a device */
    for (n = 0; n < g_np; n++) { d = dv_any(g_p[n].node); if (d->kind == DV_DISK && !d->t[DVT_DOS]) { d->kind = DV_OTHER; rexsh_trace("devices: a disk without a number", g_p[n].id, 0, 0); } }
}
#endif
