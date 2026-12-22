/*
 * shimapi322.c - RetroExtender shim, batch 322: the devices of a computer with
 *                Windows 95 / 98 / ME, as Windows 2000 lists them (rexdevs.h)
 * by ages2001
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
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#include "rexdevs.h"

#ifdef _WIN64
void dv9x_scan(void) { }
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
/* one present device: its entry NAME in HKLM\Enum */
static void one322(const char *name)
{
    HKEY k; char b[600], cl[40], man[40], prod[60], let[40]; int i, neu, kind = DV_OTHER, n, c, floppy = begins322(name, "FLOP\\"); DVNODE *d; PR322 *p;
    if (g_np == MAX322 || lstrlenA(name) >= 250) return;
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
void dv9x_scan(void)
{
    HKEY dyn, k; char sub[64], hw[260], p[40], id[300], r[4]; DWORD i, m; HANDLE h[16]; int n, L, part, left = 0, lone = -1, lonen = -1, neu; DVNODE *d;
    if (!g_p) g_p = (PR322 *)HeapAlloc(GetProcessHeap(), 0, sizeof(PR322) * MAX322);
    if (!g_p) return;
    g_np = 0;
    if (RegOpenKeyExA(DYN322, "Config Manager\\Enum", 0, KEY_READ, &dyn) == ERROR_SUCCESS) {
        for (i = 0; RegEnumKeyA(dyn, i, sub, sizeof sub) == ERROR_SUCCESS; i++) {
            if (RegOpenKeyExA(dyn, sub, 0, KEY_READ, &k) != ERROR_SUCCESS) continue;
            if (str322(k, "HardWareKey", hw, sizeof hw)) one322(hw);
            RegCloseKey(k);
        }
        RegCloseKey(dyn);
    }
    parents322();
    /* the disks that answer, and whose they are; held open so that the memory for the disk services is asked for once */
    for (n = 0; n < 16; n++) { wsprintfA(p, "\\\\.\\PhysicalDrive%d", n); h[n] = rex_CreateFileA(p, 0, RW322, NULL, OPEN_EXISTING, 0, NULL); if (h[n] == INVALID_HANDLE_VALUE) h[n] = NULL; }
    for (n = 0; n < g_np; n++) { d = dv_any(g_p[n].node); if (d->cls.Data1 == 0x4D36E967UL) { d->kind = DV_DISK; d->num = -1; dv_set(g_p[n].node, DVT_DOS, NULL); } }
    m = GetLogicalDrives(); r[1] = ':'; r[2] = '\\'; r[3] = 0;
    for (L = 2; L < 26; L++) {
        int t, dk, par = -1; char let[40]; if (!((m >> L) & 1)) continue;
        r[0] = (char)('A' + L); t = (int)GetDriveTypeA(r); if (t != DRIVE_FIXED && t != DRIVE_REMOVABLE) continue;
        dk = disk322(L, &part); if (dk < 0) continue;
        for (n = 0; n < g_np && par < 0; n++) if ((d = dv_any(g_p[n].node))->kind == DV_DISK) {
            char *q; wsprintfA(id, "Enum\\%s", g_p[n].id); if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, id, 0, KEY_READ, &k) != ERROR_SUCCESS) continue;
            if (str322(k, "CurrentDriveLetterAssignment", let, sizeof let)) for (q = let; *q; q++) if ((*q | 32) == 'a' + L) par = g_p[n].node;
            RegCloseKey(k);
        }
        if (par >= 0) dv_any(par)->num = dk;
        /* its volume, named by the disk's signature and its place as on Windows XP */
        { BYTE b[8 + 32 * 32]; DWORD got = 0, sig = 0, *q = (DWORD *)b; char o[20], l[20]; HANDLE v;
          if (dk < 16 && h[dk] && rex_DeviceIoControl(h[dk], 0x0007400CUL /* IOCTL_DISK_GET_DRIVE_LAYOUT */, NULL, 0, b, sizeof b, &got, NULL)) sig = q[1];
          wsprintfA(p, "\\\\.\\%c:", 'A' + L); v = rex_CreateFileA(p, 0, RW322, NULL, OPEN_EXISTING, 0, NULL); o[0] = l[0] = '0'; o[1] = l[1] = 0;
          if (v != INVALID_HANDLE_VALUE) {
              if (rex_DeviceIoControl(v, 0x00074004UL /* IOCTL_DISK_GET_PARTITION_INFO */, NULL, 0, b, 64, &got, NULL) && got >= 24) { if (q[1]) wsprintfA(o, "%lX%08lX", q[1], q[0]); else wsprintfA(o, "%lX", q[0]); if (q[3]) wsprintfA(l, "%lX%08lX", q[3], q[2]); else wsprintfA(l, "%lX", q[2]); }
              rex_CloseHandle(v);
          }
          if (t == DRIVE_FIXED) wsprintfA(id, "STORAGE\\VOLUME\\1&30A96598&0&SIGNATURE%lXOFFSET%sLENGTH%s", sig, o, l);
          else wsprintfA(id, "STORAGE\\REMOVABLEMEDIA\\7&%lX&0&RM%s%s", dv_hash(par >= 0 ? dv_any(par)->t[DVT_ID] : p), part > 1 ? "&" : "", part > 1 ? (wsprintfA(l, "%d", part), l) : ""); }
        n = dv_add(DV_VOLUME, par, id, &neu); if (n < 0) continue;
        d = dv_any(n); d->num = L; d->use = dk; d->use2 = part; dv_set(n, DVT_DOS, p); if (!neu) continue;
        dv_set(n, DVT_DESC, "Generic volume"); dv_set(n, DVT_MFG, "Microsoft"); dv_class(n, DVC_VOLUME, "Volume"); dv_set(n, DVT_HW, NULL); dv_more(n, DVT_HW, t == DRIVE_FIXED ? "STORAGE\\Volume" : "STORAGE\\RemovableMedia");
        d->caps = 0; d->removal = t == DRIVE_FIXED ? 1 : 3; d->has = DVH_CAPS | DVH_REMOVAL;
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
        rex_CloseHandle(h[n]);
    }
    /* a disk nobody can open has no interface: it stays in the tree, as a device */
    for (n = 0; n < g_np; n++) { d = dv_any(g_p[n].node); if (d->kind == DV_DISK && !d->t[DVT_DOS]) { d->kind = DV_OTHER; rexsh_trace("devices: a disk without a number", g_p[n].id, 0, 0); } }
}
#endif
