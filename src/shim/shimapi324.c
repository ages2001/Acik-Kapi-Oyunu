/*
 * shimapi324.c - RetroExtender shim, batch 324: the disk control codes of Windows 2000 and later
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Disk tools ask DeviceIoControl for what Windows NT 3.x and 4.0 have under
 * other codes or not at all.  When the system refuses one of these codes, the
 * answer is put together from what it does have, through the caller's handle:
 *
 *   STORAGE_GET_DEVICE_NUMBER        the device's name: "\Device\Harddisk0\Partition1"
 *   STORAGE_QUERY_PROPERTY           the device's own words (dv_facts, shimapi321.c): device and
 *       adapter descriptor, sector sizes, turning or not, TRIM - the last ones only for disks whose
 *       IDENTIFY data can be read (shimapi325.c)
 *   DISK_GET_DRIVE_GEOMETRY_EX       the geometry and the size.  Of a volume's handle too: the disk's
 *   DISK_GET_LENGTH_INFO             the size of the disk or partition
 *   DISK_GET_DRIVE_LAYOUT_EX, DISK_GET_PARTITION_INFO_EX     the codes without _EX
 *   VOLUME_GET_VOLUME_DISK_EXTENTS   name and partition: one extent
 *   STORAGE_GET_HOTPLUG_INFO, _MEDIA_TYPES_EX, _READ_CAPACITY
 *   STORAGE_CHECK_VERIFY(2), _MEDIA_REMOVAL, _EJECT_MEDIA, _LOAD_MEDIA   the same under FILE_DEVICE_DISK
 *   DISK_IS_WRITABLE                 (ATDISK does not know the question: a fixed disk is)
 *   DISK_CREATE_DISK, _DELETE_DRIVE_LAYOUT      sector 0, read, changed and written back
 *   DISK_SET_DRIVE_LAYOUT_EX, _SET_PARTITION_INFO_EX         the codes without _EX
 *   DISK_UPDATE_PROPERTIES           the table is read from the disk and handed to the driver
 *       unchanged ("rewrite" set nowhere): it makes its partitions anew
 *
 * These systems know partition tables of the old kind only (MBR).  What asks for
 * a GUID partition table is refused with ERROR_NOT_SUPPORTED.
 *
 * Measured on NT 3.1 (build 528):
 *   - the partition numbers in a layout are all 0; they count the partitions as the
 *     device names do ("Partition1" is the first that is no container)
 *   - "hidden sectors" is the partition's place in bytes
 *   - ATDISK gives the cylinders the BIOS sees; a partition may reach further, and
 *     can be read there: the disk's size is what covers all of its partitions
 *   - DISK_GET_PARTITION_INFO of a whole disk: ERROR_INVALID_FUNCTION
 *
 * On Windows 95 / 98 / ME the same answers are made for the handles of shimapi329.c.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#define REXSH_NO_DEVPATH
#include "shimhost.h"
#include "rexlegacy.h"
#include "rexdevs.h"

int rexsh_devname(HANDLE h, WCHAR *name, int *kind, DWORD *num, DWORD *part);         /* shimapi151.c */
HANDLE rexsh_reopen(WCHAR *name, DWORD acc);
int rexsh_ataid(HANDLE h, const DVFACT *f, BYTE *id);                                 /* shimapi325.c: the 512 bytes of IDENTIFY DEVICE; 0: cannot be read */
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

#define O_GEO      0x00070000UL
#define O_PART     0x00074004UL
#define O_SETPART  0x0007C008UL
#define O_LAYOUT   0x0007400CUL
#define O_SETLAY   0x0007C010UL
typedef struct { LARGE_INTEGER cyl; DWORD type, heads, secs, bps; } GEO324;
typedef struct { LARGE_INTEGER start, len; DWORD hidden, num; BYTE type, boot, rec, rewrite; DWORD pad; } PI324;

static BOOL old324(HANDLE h, DWORD code, const void *in, DWORD ni, void *out, DWORD cap, DWORD *got)
{
    WCHAR n[300]; int k; DWORD a, b; HANDLE g; BOOL ok; DWORD d = 0;
    if (!got) got = &d;
    if ((DeviceIoControl)(h, code, (LPVOID)in, ni, out, cap, got, NULL)) return TRUE;
    if (GetLastError() != ERROR_ACCESS_DENIED || in || !rexsh_devname(h, n, &k, &a, &b) || (g = rexsh_reopen(n, GENERIC_READ)) == NULL) return FALSE;
    ok = (DeviceIoControl)(g, code, NULL, 0, out, cap, got, NULL);
    { DWORD e = GetLastError(); CloseHandle(g); SetLastError(e); }
    return ok;
}
static int container324(BYTE t) { return t == 5 || t == 15 || t == 0x85; }
/* the disk's layout in the system's own form; the partitions' numbers and hidden sectors as later systems give them.  b: 8 + 128 * 32 bytes; how many entries, -1: none */
#define LAY324 (8 + 128 * 32)
static int layout324(HANDLE h, BYTE *b, DWORD bps)
{
    DWORD got = 0; int i, k, n = 0; PI324 *p = (PI324 *)(b + 8);
    memset(b, 0, LAY324);
    if (!old324(h, O_LAYOUT, NULL, 0, b, LAY324, &got) || got < 8) return -1;
    k = *(int *)b; if (k > 128) k = 128;
    for (i = 0; i < k; i++) {
        if (p[i].type && !container324(p[i].type)) { n++; if (!p[i].num) p[i].num = (DWORD)n; } else p[i].num = 0;
        if (bps && p[i].hidden == p[i].start.LowPart && !p[i].start.HighPart) p[i].hidden /= bps;
    }
    return k;
}
/* DISK_GET_DRIVE_LAYOUT, _PARTITION_INFO that the system answered: the numbers NT 3.1 leaves at 0.  A program finds the volume of a
 * partition by them ("\\Device\\Harddisk1\\Partition2") and took the whole disk for each one (AOMEI Partition Assistant: no drive letters) */
void rexsh_partnum(HANDLE h, DWORD code, void *out, DWORD got)
{
    PI324 *p = (PI324 *)((BYTE *)out + 8); int i, k, n = 0; DWORD e = GetLastError(), num, part; WCHAR nm[300];
    if (LOBYTE(LOWORD(GetVersion())) >= 4) return;
    if (code == O_LAYOUT) {
        for (k = got >= 8 ? *(int *)out : 0, i = 0; i < k && 8 + 32 * (DWORD)(i + 1) <= got; i++) if (p[i].type && !container324(p[i].type)) { n++; if (!p[i].num) p[i].num = (DWORD)n; }
    } else if (got >= 28 && !((PI324 *)out)->num && rexsh_devname(h, nm, &k, &num, &part) && part != 0xFFFFFFFFUL) ((PI324 *)out)->num = part;
    SetLastError(e);
}
static int whole324(HANDLE h) { WCHAR n[300]; int k; DWORD num, part; return !rexsh_devname(h, n, &k, &num, &part) || k != 7 || !part || part == 0xFFFFFFFFUL; }        /* the handle of a whole disk (or of what has no partitions) */
/* can the sector that ends at END be read from the disk? */
static int read324(HANDLE h, LARGE_INTEGER at, BYTE *m, DWORD bps)
{ DWORD got = 0; SetLastError(0); return (SetFilePointer(h, (LONG)at.LowPart, &at.HighPart, FILE_BEGIN) != 0xFFFFFFFFUL || !GetLastError()) && ReadFile(h, m, bps, &got, NULL) && got >= bps; }                 /* (that driver says 262144 for 512) */
static int last324(HANDLE h, LONGLONG end, DWORD bps)
{   /* through the handle itself, whose place stays (a tool's own driver has names nobody else knows: "\\\\.\\wowrt\\DR1\\DISK1"), else through another one */
    WCHAR n[300]; int k, ok = 0; DWORD a, b, lo, e = GetLastError(); LONG hi = 0; HANDLE x; LARGE_INTEGER at; BYTE *m;
    at.QuadPart = end - bps;
    if (bps < 512 || bps > 65536 || at.QuadPart <= 0 || (m = (BYTE *)VirtualAlloc(NULL, bps, MEM_COMMIT, PAGE_READWRITE)) == NULL) return 0;
    SetLastError(0); lo = SetFilePointer(h, 0, &hi, FILE_CURRENT);
    if (lo != 0xFFFFFFFFUL || !GetLastError()) { ok = read324(h, at, m, bps); SetFilePointer(h, (LONG)lo, &hi, FILE_BEGIN); }
    if (!ok && rexsh_devname(h, n, &k, &a, &b) && (x = rexsh_reopen(n, GENERIC_READ)) != NULL) { ok = read324(x, at, m, bps); CloseHandle(x); }
    VirtualFree(m, 0, MEM_RELEASE); SetLastError(e);
    return ok;
}
/* the geometry of the disk, and its size */
static int size324(HANDLE h, GEO324 *g, LARGE_INTEGER *s)
{
    BYTE *b; DWORD got = 0; int i, k; PI324 *p; LONGLONG end; WCHAR n[300]; DWORD num, part; int kind; HANDLE d = NULL, w = h; char nm[32];
    if (!old324(h, O_GEO, NULL, 0, g, sizeof *g, &got) || got < sizeof *g) return 0;
    s->QuadPart = g->cyl.QuadPart * (LONGLONG)g->heads * (LONGLONG)g->secs * (LONGLONG)g->bps;
    if (!whole324(h) && rexsh_devname(h, n, &kind, &num, &part)) { wsprintfA(nm, "\\\\.\\PhysicalDrive%lu", num); d = CreateFileA(nm, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); if (d != INVALID_HANDLE_VALUE) w = d; else d = NULL; }
    if (LOBYTE(LOWORD(GetVersion())) >= 5) {                                       /* Windows 2000: the "partition" that is the whole disk has its size (a USB stick there has no SCSI address) */
        PI324 wp; memset(&wp, 0, sizeof wp);
        if (old324(w, O_PART, NULL, 0, &wp, sizeof wp, &got) && got >= 28 && !wp.start.QuadPart && wp.len.QuadPart > s->QuadPart) s->QuadPart = wp.len.QuadPart;
    }
    {   /* a SCSI disk's own word: READ CAPACITY (needs a handle that may write) */
        BYTE q[80 + 8]; HANDLE x; WCHAR nw[300]; BYTE ad[8];
        memset(ad, 0, 8);
        if (((DeviceIoControl)(w, 0x00041018UL, NULL, 0, ad, 8, &got, NULL) || LOBYTE(LOWORD(GetVersion())) >= 5) && rexsh_devname(w, nw, &kind, &num, &part) && (x = rexsh_reopen(nw, GENERIC_READ | GENERIC_WRITE)) != NULL) {
            memset(q, 0, sizeof q); *(WORD *)q = 44; q[3] = ad[5]; q[4] = ad[6]; q[5] = ad[7]; q[6] = 10; q[7] = 24; q[8] = 1; *(DWORD *)(q + 12) = 8; *(DWORD *)(q + 16) = 10; *(DWORD *)(q + 20) = 80; *(DWORD *)(q + 24) = 48; q[28] = 0x25;
            if ((DeviceIoControl)(x, 0x0004D004UL, q, sizeof q, q, sizeof q, &got, NULL) && !q[2] && *(DWORD *)(q + 12) == 8) {
                DWORD last = (DWORD)q[80] << 24 | (DWORD)q[81] << 16 | (DWORD)q[82] << 8 | q[83], bs = (DWORD)q[84] << 24 | (DWORD)q[85] << 16 | (DWORD)q[86] << 8 | q[87];
                if (last && last != 0xFFFFFFFFUL && bs == g->bps) s->QuadPart = ((LONGLONG)last + 1) * (LONGLONG)bs;
            }
            CloseHandle(x);
        }
    }
    b = (BYTE *)HeapAlloc(GetProcessHeap(), 0, LAY324);
    if (b) {
        /* a partition that begins beyond the size known so far is one if its last sector can be read (or the entry is rubbish).  Without that
         * the second partition of a disk of 1 GB lay "behind the end of the disk" (NT 3.1, AOMEI Partition Assistant) */
        k = layout324(w, b, 0); p = (PI324 *)(b + 8);
        for (i = 0; i < k; i++) if (p[i].type) { end = p[i].start.QuadPart + p[i].len.QuadPart; if (end > s->QuadPart && (p[i].start.QuadPart < s->QuadPart || (!container324(p[i].type) && last324(w, end, g->bps)))) s->QuadPart = end; }
        HeapFree(GetProcessHeap(), 0, b);
    }
    if (d) CloseHandle(d);
    return 1;
}
/* DISK_GET_DRIVE_GEOMETRY that the system answered: ATDISK of NT 3.x gives the BIOS's 1024 cylinders at most, later systems all
 * cylinders of the disk, and programs work out its size from them (AOMEI Partition Assistant).  Not less than the partitions need */
void rexsh_diskcyl(HANDLE h, void *geo)
{
    GEO324 *g = (GEO324 *)geo, x; LARGE_INTEGER s; LONGLONG c; DWORD e = GetLastError();
    if (LOBYTE(LOWORD(GetVersion())) < 4 && g->type == 12 /* FixedMedia */ && g->cyl.QuadPart <= 1024 && g->cyl.QuadPart >= 1023 && g->heads && g->secs && g->bps && size324(h, &x, &s)) {
        c = (LONGLONG)g->heads * g->secs * g->bps; c = (s.QuadPart + c - 1) / c; if (c > g->cyl.QuadPart) g->cyl.QuadPart = c;
    }
    SetLastError(e);
}
/* the partition behind a volume's handle */
/* ... from the disk's own table, for a handle without the right to read: opening the volume again for that empties its cache on NT 3.1 */
static int bydisk324(HANDLE h, PI324 *p)
{
    WCHAR n[300]; int k, i, c, ok = 0; DWORD num, part; char nm[32]; HANDLE d; BYTE *b; PI324 *q;
    if (!rexsh_devname(h, n, &k, &num, &part) || k != 7 || !part || part == 0xFFFFFFFFUL) return 0;
    wsprintfA(nm, "\\\\.\\PhysicalDrive%lu", num); d = CreateFileA(nm, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); if (d == INVALID_HANDLE_VALUE) return 0;
    if ((b = (BYTE *)HeapAlloc(GetProcessHeap(), 0, LAY324)) != NULL) {
        c = layout324(d, b, 512); q = (PI324 *)(b + 8);
        for (i = 0; i < c && !ok; i++) if (q[i].type && q[i].num == part) { *p = q[i]; ok = 1; }
        HeapFree(GetProcessHeap(), 0, b);
    }
    CloseHandle(d);
    return ok;
}
static int part324(HANDLE h, PI324 *p)
{
    DWORD got = 0; WCHAR n[300]; int k; DWORD num, part;
    memset(p, 0, sizeof *p);
    if ((DeviceIoControl)(h, O_PART, NULL, 0, p, sizeof *p, &got, NULL)) ; else if (GetLastError() == ERROR_ACCESS_DENIED && bydisk324(h, p)) return 1;
    if (!old324(h, O_PART, NULL, 0, p, sizeof *p, &got) || got < 28) return 0;
    if (!p->num && rexsh_devname(h, n, &k, &num, &part) && part != 0xFFFFFFFFUL) p->num = part;
    if (p->hidden == p->start.LowPart && !p->start.HighPart) p->hidden /= 512;
    return 1;
}
static void partex324(BYTE *o, const PI324 *p)                                    /* PARTITION_INFORMATION_EX, 144 bytes */
{
    memset(o, 0, 144);                                                             /* PARTITION_STYLE_MBR 0 */
    memcpy(o + 8, &p->start, 8); memcpy(o + 16, &p->len, 8);
    *(DWORD *)(o + 24) = p->num; o[28] = p->rewrite;
    o[32] = p->type; o[33] = p->boot; o[34] = p->rec; *(DWORD *)(o + 36) = p->hidden;
}

/* ---- IOCTL_STORAGE_QUERY_PROPERTY ------------------------------------------------- */
static DWORD str324(BYTE *d, DWORD at, int field, const char *s) { if (!s[0]) return at; lstrcpyA((char *)d + at, s); *(DWORD *)(d + field) = at; return at + (DWORD)lstrlenA(s) + 1; }
static int give324(const BYTE *d, DWORD size, void *out, DWORD outlen, LPDWORD ret)    /* as much as fits: programs ask for the header first */
{ if (!out || outlen < 8) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return -1; } if (outlen > size) outlen = size; memcpy(out, d, outlen); if (ret) *ret = outlen; return 1; }
/* vendor, product and revision filled up with blanks to their 8, 16 and 4 characters, as a disk answers INQUIRY and
 * Windows hands it on: BOOTICE puts them together ("QEMUQEMU HARDDISK").  A disk on ATA has one name of 40
 * characters and no vendor; ATAPI.SYS of NT 4.0 cut it after the eighth ("QEMU HAR", "DDISK"). */
static const char *pad324(char *o, const char *s, int n) { int i; if (!s[0]) { o[0] = 0; return o; } for (i = 0; i < n; i++) o[i] = *s ? *s++ : ' '; o[n] = 0; return o; }
static int property324(HANDLE h, const DWORD *in, DWORD inlen, void *out, DWORD outlen, LPDWORD ret)
{
    BYTE d[40 + 160], *id; DVFACT f; DWORD n, got = 0; int r;
    if (!in || inlen < 8 || in[1] > 1) return 0;
    if (in[0] != 0 && in[0] != 1 && in[0] != 6 && in[0] != 7 && in[0] != 8) return 0;
    if (!dv_facts(h, &f)) return 0;
    memset(d, 0, sizeof d);
    if (f.empty) { f.type = 0; f.removable = 1; }                                  /* (a place for a stick: the driver has it as a drive without a medium) */
    if (in[0] == 0) {                                                              /* STORAGE_DEVICE_DESCRIPTOR */
        if (in[1] == 1) { if (ret) *ret = 0; return 1; }
        *(DWORD *)d = 40; d[8] = (BYTE)(f.type > 0 ? f.type : 0); d[10] = (BYTE)(f.removable == 1 || f.type == 5); *(DWORD *)(d + 28) = (DWORD)f.bus;
        {   char pv[9], pp[17], pr[5], model[64]; int k;
            if (f.bus == 3 && f.vendor[0] && lstrlenA(f.vendor) <= 8 && lstrlenA(f.product) < 40) {
                pad324(model, f.vendor, 8); lstrcpyA(model + 8, f.product); for (k = lstrlenA(model); k > 0 && model[k - 1] == ' '; k--) ; model[k] = 0;
                n = str324(d, 40, 16, model); n = str324(d, n, 20, f.rev);
            } else if (f.bus == 3) { n = str324(d, 40, 12, f.vendor); n = str324(d, n, 16, f.product); n = str324(d, n, 20, f.rev); }
            else { n = str324(d, 40, 12, pad324(pv, f.vendor, 8)); n = str324(d, n, 16, pad324(pp, f.product, 16)); n = str324(d, n, 20, pad324(pr, f.rev, 4)); }
            n = str324(d, n, 24, f.serial); *(DWORD *)(d + 4) = n; }
        return give324(d, n, out, outlen, ret);
    }
    if (in[0] == 1) {                                                              /* STORAGE_ADAPTER_DESCRIPTOR */
        if (in[1] == 1) { if (ret) *ret = 0; return 1; }
        *(DWORD *)d = *(DWORD *)(d + 4) = 32; *(DWORD *)(d + 8) = 0x20000; *(DWORD *)(d + 12) = 33; *(DWORD *)(d + 16) = 1; d[20] = f.bus == 3; d[24] = (BYTE)f.bus;        /* an ATA command moves 256 sectors at most */
        if (f.port >= 0) {
            char p[24]; HANDLE q; DWORD c[6]; wsprintfA(p, "\\\\.\\Scsi%d:", f.port); q = CreateFileA(p, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); if (q == INVALID_HANDLE_VALUE) q = CreateFileA(p, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
            if (q != INVALID_HANDLE_VALUE) {
                if ((DeviceIoControl)(q, 0x00041010UL /* IOCTL_SCSI_GET_CAPABILITIES */, NULL, 0, c, sizeof c, &got, NULL) && got >= 23) { const BYTE *b = (const BYTE *)c; *(DWORD *)(d + 8) = c[1]; *(DWORD *)(d + 12) = c[2]; *(DWORD *)(d + 16) = c[4]; d[20] = b[22]; d[21] = b[21]; d[22] = b[20]; }
                CloseHandle(q);
            }
        }
        if (f.bus == 7) { DUTREE *u = du_tree(); int dv = f.slot >= 0 && f.slot < u->nslot ? u->s[f.slot].dev : -1; *(WORD *)(d + 26) = (WORD)(dv >= 0 && u->d[dv].ver >= 0x300 ? 3 : dv >= 0 && u->d[dv].speed < 2 ? 1 : 2); }
        else if (f.bus == 1) *(WORD *)(d + 26) = 2; else *(WORD *)(d + 26) = 1;
        return give324(d, 32, out, outlen, ret);
    }
    /* the rest is in the IDENTIFY data only */
    id = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 512); if (!id) return 0;
    r = 0;
    if (rexsh_ataid(h, &f, id)) {
        const WORD *w = (const WORD *)id;
        if (in[0] == 6) {                                                          /* STORAGE_ACCESS_ALIGNMENT_DESCRIPTOR: logical, physical sector */
            DWORD l = 512, k = 1, a = 0; if ((w[106] & 0xC000) == 0x4000) { if (w[106] & 0x1000) l = ((DWORD)w[118] << 16 | w[117]) * 2; if (w[106] & 0x2000) k = 1UL << (w[106] & 15); } if ((w[209] & 0xC000) == 0x4000) a = (w[209] & 0x3FFF) * l;
            *(DWORD *)d = *(DWORD *)(d + 4) = 28; *(DWORD *)(d + 16) = l; *(DWORD *)(d + 20) = l * k; *(DWORD *)(d + 24) = a; r = 28;
        } else if (in[0] == 7 && w[217] && w[217] != 0xFFFF) { *(DWORD *)d = *(DWORD *)(d + 4) = 12; d[8] = w[217] != 1; r = 12; }       /* DEVICE_SEEK_PENALTY_DESCRIPTOR: 1 = it does not turn */
        else if (in[0] == 8) { *(DWORD *)d = *(DWORD *)(d + 4) = 12; d[8] = (BYTE)(w[169] & 1); r = 12; }                               /* DEVICE_TRIM_DESCRIPTOR */
    }
    HeapFree(GetProcessHeap(), 0, id);
    if (!r) return 0;
    if (in[1] == 1) { if (ret) *ret = 0; return 1; }
    return give324(d, (DWORD)r, out, outlen, ret);
}

/* ---- writing --------------------------------------------------------------------------- */
/* sector 0 through the program's own handle, whose place stays where it is */
static int sector324(HANDLE h, BYTE *b, DWORD n, int write)
{
    LONG hi = 0, zero = 0; DWORD lo, got = 0, e; BOOL ok;
    SetLastError(0); lo = SetFilePointer(h, 0, &hi, FILE_CURRENT); if (lo == 0xFFFFFFFFUL && GetLastError()) return 0;
    if (SetFilePointer(h, 0, &zero, FILE_BEGIN) != 0) return 0;
    ok = write ? WriteFile(h, b, n, &got, NULL) : ReadFile(h, b, n, &got, NULL); e = GetLastError();
    SetFilePointer(h, (LONG)lo, &hi, FILE_BEGIN); SetLastError(e);
    return ok && got == n;
}
static int update324(HANDLE h)                                                      /* the driver looks at the table again */
{
    BYTE *b = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, LAY324); DWORD got = 0; int i, k, r = 0; PI324 *p;
    if (!b) return 0;
    if (old324(h, O_LAYOUT, NULL, 0, b, LAY324, &got) && got >= 8) {
        k = *(int *)b; p = (PI324 *)(b + 8); for (i = 0; i < k && i < 128; i++) p[i].rewrite = 0;
        r = (DeviceIoControl)(h, O_SETLAY, b, got, b, got, &got, NULL);
        if (!r) { DWORD e = GetLastError(); r = e == ERROR_INVALID_FUNCTION || e == ERROR_INVALID_PARAMETER; SetLastError(e); }       /* a table without entries, or a driver that looks by itself */
    }
    HeapFree(GetProcessHeap(), 0, b);
    return r;
}
static int newdisk324(HANDLE h, const DWORD *c, int raw)                              /* CREATE_DISK; raw: nothing is on it any more */
{
    GEO324 g; DWORD got = 0; BYTE *s; int r;
    if (!old324(h, O_GEO, NULL, 0, &g, sizeof g, &got) || got < sizeof g) return -1;
    if (g.bps < 512 || g.bps > 65536) { SetLastError(ERROR_INVALID_PARAMETER); return -1; }
    s = (BYTE *)HeapAlloc(GetProcessHeap(), 0, g.bps); if (!s) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return -1; }
    r = sector324(h, s, g.bps, 0);
    if (r) { if (raw) memset(s, 0, g.bps); else { memset(s + 446, 0, 64); *(DWORD *)(s + 440) = c[1]; s[510] = 0x55; s[511] = 0xAA; } r = sector324(h, s, g.bps, 1); }        /* (the start-up code stays) */
    { DWORD e = GetLastError(); HeapFree(GetProcessHeap(), 0, s); SetLastError(e); }
    if (!r) return -1;
    update324(h);
    return 1;
}
static int setlayout324(HANDLE h, const BYTE *in, DWORD n)                            /* DRIVE_LAYOUT_INFORMATION_EX */
{
    DWORD k = *(const DWORD *)(in + 4), i, got = 0, cb; BYTE *b; PI324 *p; BOOL ok;
    if (*(const DWORD *)in != 0) { SetLastError(ERROR_NOT_SUPPORTED); return -1; }     /* a GUID partition table */
    if (k > 128 || n < 48 + 144 * k) { SetLastError(ERROR_INVALID_PARAMETER); return -1; }
    cb = 8 + 32 * (k ? k : 1); b = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, cb); if (!b) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return -1; }
    *(DWORD *)b = k; *(DWORD *)(b + 4) = *(const DWORD *)(in + 8); p = (PI324 *)(b + 8);
    for (i = 0; i < k; i++) { const BYTE *e = in + 48 + 144 * i; memcpy(&p[i].start, e + 8, 8); memcpy(&p[i].len, e + 16, 8); p[i].num = *(const DWORD *)(e + 24); p[i].rewrite = e[28]; p[i].type = e[32]; p[i].boot = e[33]; p[i].rec = e[34]; p[i].hidden = *(const DWORD *)(e + 36); }
    ok = (DeviceIoControl)(h, O_SETLAY, b, cb, b, cb, &got, NULL);
    { DWORD e = GetLastError(); HeapFree(GetProcessHeap(), 0, b); SetLastError(e); }
    if (ok && *(const DWORD *)(in + 8)) {                                              /* the disk's signature: these systems leave it as it is */
        GEO324 g; BYTE *s; if (old324(h, O_GEO, NULL, 0, &g, sizeof g, &got) && got >= sizeof g && g.bps >= 512 && g.bps <= 65536 && (s = (BYTE *)HeapAlloc(GetProcessHeap(), 0, g.bps)) != NULL) {
            if (sector324(h, s, g.bps, 0) && *(DWORD *)(s + 440) != *(const DWORD *)(in + 8)) { *(DWORD *)(s + 440) = *(const DWORD *)(in + 8); sector324(h, s, g.bps, 1); } HeapFree(GetProcessHeap(), 0, s); }
    }
    return ok ? 1 : -1;
}

/* ---- all of them ---------------------------------------------------------------------------- */
#define NEED324(n) if (!out || outlen < (DWORD)(n)) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return -1; } if (ret) *ret = (DWORD)(n);
/* 1 answered, 0 not one of these (the system's failure stands), -1 failed, the error is set */
int rexsh_diskctl(HANDLE h, DWORD code, const void *in, DWORD inlen, void *outp, DWORD outlen, LPDWORD ret)
{
    WCHAR n[300]; int kind, k; DWORD num, part, got = 0; LARGE_INTEGER sz; GEO324 g; PI324 p; BYTE *out = (BYTE *)outp;
    switch (code) {
    case 0x002D1400UL: return property324(h, (const DWORD *)in, inlen, out, outlen, ret);
    case 0x002D1080UL:                                                              /* STORAGE_GET_DEVICE_NUMBER */
        if (!rexsh_devname(h, n, &kind, &num, &part)) return 0;
        NEED324(12)
        ((DWORD *)out)[0] = (DWORD)kind; ((DWORD *)out)[1] = num; ((DWORD *)out)[2] = part;
        return 1;
    case 0x000700A0UL:                                                              /* DISK_GET_DRIVE_GEOMETRY_EX */
        if (!size324(h, &g, &sz)) return 0;
        NEED324(32)
        memcpy(out, &g, 24); memcpy(out + 24, &sz, 8);
        return 1;
    case 0x0007405CUL:                                                              /* DISK_GET_LENGTH_INFO */
        if (whole324(h) ? !size324(h, &g, &sz) : !part324(h, &p)) return 0;
        if (!whole324(h)) sz = p.len;
        NEED324(8)
        memcpy(out, &sz, 8);
        return 1;
    case 0x002D5140UL:                                                              /* STORAGE_READ_CAPACITY */
        if (!size324(h, &g, &sz)) return 0;
        NEED324(32)
        memset(out, 0, 32); ((DWORD *)out)[0] = ((DWORD *)out)[1] = 32; ((DWORD *)out)[2] = g.bps; memcpy(out + 24, &sz, 8); sz.QuadPart /= g.bps; memcpy(out + 16, &sz, 8);
        return 1;
    case O_PART:                                                                    /* DISK_GET_PARTITION_INFO, the handle has no right to read */
        if (GetLastError() != ERROR_ACCESS_DENIED || whole324(h) || !bydisk324(h, &p)) return 0;
        NEED324(sizeof p)
        memcpy(out, &p, sizeof p);
        return 1;
    case 0x00070048UL:                                                              /* DISK_GET_PARTITION_INFO_EX */
        if (whole324(h)) { memset(&p, 0, sizeof p); if (!size324(h, &g, &p.len)) return 0; }
        else if (!part324(h, &p)) return 0;
        NEED324(144)
        partex324(out, &p);
        return 1;
    case 0x00070050UL: {                                                            /* DISK_GET_DRIVE_LAYOUT_EX */
        BYTE *b; int i; DWORD need;
        if (!old324(h, O_GEO, NULL, 0, &g, sizeof g, &got) || got < sizeof g) return 0;
        b = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, LAY324); if (!b) return 0;
        k = layout324(h, b, g.bps); if (k < 0) { DWORD e = GetLastError(); HeapFree(GetProcessHeap(), 0, b); SetLastError(e); return 0; }
        need = 48 + 144 * (DWORD)(k ? k : 1);
        if (!out || outlen < need) { HeapFree(GetProcessHeap(), 0, b); SetLastError(ERROR_INSUFFICIENT_BUFFER); return -1; }
        memset(out, 0, need);
        *(int *)(out + 4) = k; *(DWORD *)(out + 8) = *(DWORD *)(b + 4);             /* style MBR, count, signature */
        for (i = 0; i < k; i++) partex324(out + 48 + 144 * i, (const PI324 *)(b + 8 + 32 * i));
        HeapFree(GetProcessHeap(), 0, b);
        if (ret) *ret = need;
        return 1; }
    case 0x00560000UL:                                                              /* VOLUME_GET_VOLUME_DISK_EXTENTS */
        if (outlen < 32) { SetLastError(ERROR_INVALID_PARAMETER); return -1; }      /* (measured on later systems: Wine's volume test) */
        if (!rexsh_devname(h, n, &kind, &num, &part) || kind != 7 || part == 0xFFFFFFFFUL || !part || !part324(h, &p)) return 0;
        NEED324(32)
        memset(out, 0, 32);
        *(DWORD *)out = 1; *(DWORD *)(out + 8) = num; memcpy(out + 16, &p.start, 8); memcpy(out + 24, &p.len, 8);
        return 1;
    case 0x002D0C14UL: {                                                            /* STORAGE_GET_HOTPLUG_INFO */
        DVFACT f; if (!dv_facts(h, &f)) return 0;
        NEED324(8)
        memset(out, 0, 8); *(DWORD *)out = 8; out[4] = (BYTE)(f.removable == 1 || f.empty); out[6] = (BYTE)(f.bus == 7);
        return 1; }
    case 0x002D0C04UL: {                                                            /* STORAGE_GET_MEDIA_TYPES_EX: one entry, the medium that is in */
        DWORD *o = (DWORD *)out; if (!old324(h, O_GEO, NULL, 0, &g, sizeof g, &got) || got < sizeof g) return 0;
        kind = 7; rexsh_devname(h, n, &kind, &num, &part);
        NEED324(40)
        o[0] = (DWORD)kind; o[1] = 1; memcpy(o + 2, &g.cyl, 8); o[4] = g.type; o[5] = g.heads; o[6] = g.secs; o[7] = g.bps; o[8] = 1; o[9] = kind == 2 ? 0x80000004UL : 0x80000008UL;      /* one side; READ_ONLY or READ_WRITE, CURRENTLY_MOUNTED */
        return 1; }
    case 0x002D4800UL: case 0x002D0800UL: case 0x002D4804UL: case 0x002D4808UL: case 0x002D480CUL:        /* CHECK_VERIFY, CHECK_VERIFY2, MEDIA_REMOVAL, EJECT_MEDIA, LOAD_MEDIA */
        if (code == 0x002D4804UL ? !(DeviceIoControl)(h, 0x00074804UL, (LPVOID)in, inlen, out, outlen, &got, NULL) : !old324(h, code == 0x002D0800UL ? 0x00074800UL : (code & 0xFFFFUL) | 0x00070000UL, NULL, 0, out, outlen, &got)) {
            if ((code & 0xBFFFUL) != 0x0800 || GetLastError() != ERROR_INVALID_FUNCTION || !old324(h, O_GEO, NULL, 0, &g, sizeof g, &got) || g.type != 12) return 0;                   /* a fixed disk that knows its geometry is there */
            got = 0;
        }
        if (ret) *ret = got;
        return 1;
    case 0x00070024UL:                                                              /* DISK_IS_WRITABLE */
        if ((GetLastError() != ERROR_INVALID_FUNCTION && GetLastError() != ERROR_IO_DEVICE /* NT 4.0's ATAPI.SYS, to MODE SENSE: balenaEtcher called every hard disk read-only */) || !old324(h, O_GEO, NULL, 0, &g, sizeof g, &got) || g.type != 12) return 0;
        if (ret) *ret = 0;
        return 1;
    case 0x00090028UL:                                                              /* FSCTL_IS_VOLUME_MOUNTED: a handle to a volume is one to a mounted volume */
        if (GetLastError() != ERROR_INVALID_FUNCTION || !rexsh_devname(h, n, &kind, &num, &part) || whole324(h)) return 0;
        if (ret) *ret = 0;
        return 1;
    case 0x00070140UL:                                                              /* DISK_UPDATE_PROPERTIES */
        if (!whole324(h)) return 0;
        if (!update324(h)) return -1;
        if (ret) *ret = 0;
        return 1;
    case 0x0007C058UL:                                                              /* DISK_CREATE_DISK */
        if (!in || inlen < 8) { SetLastError(ERROR_INVALID_PARAMETER); return -1; }
        if (*(const DWORD *)in == 1) { SetLastError(ERROR_NOT_SUPPORTED); return -1; }
        if (ret) *ret = 0;
        return newdisk324(h, (const DWORD *)in, *(const DWORD *)in == 2);           /* PARTITION_STYLE_RAW */
    case 0x0007C100UL:                                                              /* DISK_DELETE_DRIVE_LAYOUT */
        if (ret) *ret = 0;
        return newdisk324(h, NULL, 1);
    case 0x0007C054UL:                                                              /* DISK_SET_DRIVE_LAYOUT_EX */
        if (!in || inlen < 48) { SetLastError(ERROR_INVALID_PARAMETER); return -1; }
        if (ret) *ret = 0;
        return setlayout324(h, (const BYTE *)in, inlen);
    case 0x0007C04CUL:                                                              /* DISK_SET_PARTITION_INFO_EX */
        if (!in || inlen < 16) { SetLastError(ERROR_INVALID_PARAMETER); return -1; }
        if (*(const DWORD *)in) { SetLastError(ERROR_NOT_SUPPORTED); return -1; }
        if (!(DeviceIoControl)(h, O_SETPART, (BYTE *)in + 8, 1, NULL, 0, &got, NULL)) return -1;
        if (ret) *ret = 0;
        return 1;
    }
    return 0;
}
