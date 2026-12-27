/*
 * shimapi325.c - RetroExtender shim, batch 325: ATA commands for a disk - IDENTIFY and S.M.A.R.T.
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Programs that show a disk's health (CrystalDiskInfo, BOOTICE, HWiNFO) send
 * ATA commands to "\\.\PhysicalDriveN" in one of five wrappings, and a system
 * knows one, some or none of them:
 *
 *   SMART_GET_VERSION, SMART_SEND_DRIVE_COMMAND, SMART_RCV_DRIVE_DATA
 *                                      Windows 2000 and later, NT 4.0 from Service Pack 4 on
 *   IOCTL_IDE_PASS_THROUGH             Windows 2000, XP
 *   IOCTL_ATA_PASS_THROUGH(_DIRECT)    XP SP2, 2003 and later
 *
 * When the system has refused such a request it is unwrapped here and the
 * command goes to the disk by the first of these ways that takes it:
 *
 *   1  the ATA command inside a SCSI command (ATA PASS-THROUGH of the SAT
 *      standard), for a disk on a SCSI port driver: AHCINT and IDENT of the
 *      Retro-Driver-Consortium, NVMENT for IDENTIFY and SMART
 *   2  the port driver's own SMART requests ("SCSIDISK", NTDDSCSI.H):
 *      ATAPI.SYS of NT 4.0, and the same drivers
 *   3  the system's own SMART codes, for a request in one of the later wrappings
 *
 * What comes back is the disk's answer, never one made up here.  ATDISK.SYS of
 * NT 3.x and 4.0 has none of the three ways: such a disk is ERROR_NOT_SUPPORTED,
 * and a disk that refuses the command is ERROR_IO_DEVICE as on later systems.
 *
 * ATAPI.SYS of NT 4.0 keeps the first 60 words of a drive's IDENTIFY data and
 * hands out 256: what follows is the next drive's data and whatever comes after
 * it (measured on SP1).  CrystalDiskInfo found no disk in that.  Those words
 * are cleared, and what is known of them is put in: the size as the system
 * tells it, and S.M.A.R.T. (words 80, 82, 85) when the drive has just answered
 * a SMART command.  Drivers that keep all of the data are left alone.
 *
 * Windows 95 / 98 / ME: SMARTVSD.VXD, where the system has it (OSR2, 98) and the
 * disk is on the system's IDE driver (shimapi245.c); else way 1 through ASPI,
 * for the miniports of the Retro-Driver-Consortium (AHCINT9X, IDENT9X, NVMENT9X).
 * Which of ASPI's disks is meant is told by the first sector.
 */
#include <windows.h>
#include <string.h>
#include <stddef.h>
#include "rex.h"
#define REXSH_NO_DEVPATH
#include "shimhost.h"
#include "rexlegacy.h"
#include "rexdevs.h"

int rexsh_devname(HANDLE h, WCHAR *name, int *kind, DWORD *num, DWORD *part);         /* shimapi151.c */
HANDLE rexsh_reopen(WCHAR *name, DWORD acc);
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

#define C_VERSION   0x00074080UL        /* SMART_GET_VERSION */
#define C_SEND      0x0007C084UL        /* SMART_SEND_DRIVE_COMMAND */
#define C_RCV       0x0007C088UL        /* SMART_RCV_DRIVE_DATA */
#define C_IDEPASS   0x0004D028UL        /* IOCTL_IDE_PASS_THROUGH */
#define C_ATAPASS   0x0004D02CUL        /* IOCTL_ATA_PASS_THROUGH */
#define C_ATADIRECT 0x0004D030UL        /* IOCTL_ATA_PASS_THROUGH_DIRECT */
#define C_SCSIPASS  0x0004D004UL        /* IOCTL_SCSI_PASS_THROUGH */
#define C_MINIPORT  0x0004D008UL        /* IOCTL_SCSI_MINIPORT */
#define MAX325      0x20000UL           /* 256 sectors, what one command moves without LBA48 */

/* one command.  t: features (back: error), count, three bytes of the place, device, command (back: status);  hi: the same before them for LBA48 */
typedef struct { BYTE t[8], hi[8]; int ext, dir /* 0 no data, 1 from the disk, 2 to it */, dma; BYTE *data; DWORD len, secs; } CMD325;
enum { R_NONE, R_OK, R_BAD };           /* no such way; done; the disk has refused it (t has error and status) */

typedef struct { USHORT Length; UCHAR ScsiStatus, PathId, TargetId, Lun, CdbLength, SenseInfoLength, DataIn; ULONG DataTransferLength, TimeOutValue; ULONG_PTR DataBufferOffset; ULONG SenseInfoOffset; UCHAR Cdb[16]; } SPT325;
typedef struct { ULONG HeaderLength; UCHAR Signature[8]; ULONG Timeout, ControlCode, ReturnCode, Length; } SRBIO325;
#define IN325   32                      /* SENDCMDINPARAMS before its data */
#define OUT325  16                      /* SENDCMDOUTPARAMS before its data */

static HANDLE disk325(HANDLE h, DWORD acc)                       /* the whole disk behind h, with these rights */
{
    WCHAR n[300]; int kind; DWORD num, part; char p[40]; HANDLE d;
    if (!rexsh_devname(h, n, &kind, &num, &part)) return NULL;
    if ((d = rexsh_reopen(n, acc)) != NULL) return d;
    if (kind != 7 /* FILE_DEVICE_DISK */ || num == 0xFFFFFFFFUL) return NULL;
    wsprintfA(p, "\\\\.\\PhysicalDrive%lu", num);
    d = (CreateFileA)(p, acc, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    return d == INVALID_HANDLE_VALUE ? NULL : d;
}
static HANDLE port325(int port)
{
    char p[24]; HANDLE h; wsprintfA(p, "\\\\.\\Scsi%d:", port);
    h = (CreateFileA)(p, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    return h == INVALID_HANDLE_VALUE ? NULL : h;
}
static void regs325(CMD325 *c, const BYTE *s, DWORD n)          /* "ATA return" of the sense data: SAT's descriptor 09h, or its place in the old form */
{
    DWORD i;
    if (n >= 22 && (s[0] & 0x7F) == 0x72) for (i = 8; i + 14 <= n && i < 8U + s[7]; i += 2U + s[i + 1]) if (s[i] == 9 && s[i + 1] == 12) {
        const BYTE *d = s + i; c->t[0] = d[3]; c->hi[1] = d[4]; c->t[1] = d[5]; c->hi[2] = d[6]; c->t[2] = d[7]; c->hi[3] = d[8]; c->t[3] = d[9]; c->hi[4] = d[10]; c->t[4] = d[11]; c->t[5] = d[12]; c->t[6] = d[13]; return;
    }
    if (n >= 12 && (s[0] & 0x7F) == 0x70 && s[7] >= 4) { c->t[0] = s[3]; c->t[6] = s[4]; c->t[5] = s[5]; c->t[1] = s[6]; c->t[2] = s[9]; c->t[3] = s[10]; c->t[4] = s[11]; }
}
/* way 1.  want: the registers after the command are asked for */
static int sat325(HANDLE h, const DVFACT *f, CMD325 *c, int want)
{
    BYTE *b; SPT325 *q; DWORD size, dat, sen, got = 0; HANDLE d; int r = R_NONE, n; BOOL ok = FALSE; BYTE fl, pr;
    if (f->port < 0 || f->type > 0) return R_NONE;
    sen = (DWORD)((sizeof(SPT325) + 7) & ~7U); dat = sen + 32; size = dat + c->len;
    if (c->len > MAX325 || !(b = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size))) return R_NONE;
    q = (SPT325 *)b; q->Length = sizeof *q; q->PathId = (UCHAR)f->path; q->TargetId = (UCHAR)f->target; q->Lun = (UCHAR)f->lun; q->SenseInfoLength = 32; q->SenseInfoOffset = sen;
    q->DataIn = (UCHAR)(c->dir == 1 ? 1 : c->dir == 2 ? 0 : 2 /* SCSI_IOCTL_DATA_UNSPECIFIED */); q->DataTransferLength = c->len; q->DataBufferOffset = dat; q->TimeOutValue = c->secs;
    pr = (BYTE)((c->dma ? 6 : c->dir == 1 ? 4 : c->dir == 2 ? 5 : 3) << 1);
    fl = (BYTE)((want ? 0x20 : 0) | (c->dir ? 0x04 | 0x02 : 0) | (c->dir == 1 ? 0x08 : 0));      /* CK_COND; so many blocks as the count says; from the device */
    if (c->ext) {
        BYTE *k = q->Cdb; q->CdbLength = 16; k[0] = 0x85; k[1] = (BYTE)(pr | 1); k[2] = fl; k[3] = c->hi[0]; k[4] = c->t[0]; k[5] = c->hi[1]; k[6] = c->t[1];
        k[7] = c->hi[2]; k[8] = c->t[2]; k[9] = c->hi[3]; k[10] = c->t[3]; k[11] = c->hi[4]; k[12] = c->t[4]; k[13] = c->t[5]; k[14] = c->t[6];
    } else { BYTE *k = q->Cdb; q->CdbLength = 12; k[0] = 0xA1; k[1] = pr; k[2] = fl; memcpy(k + 3, c->t, 7); }
    if (c->dir == 2) memcpy(b + dat, c->data, c->len);
    for (n = 0; n < 2 && !ok; n++) {                               /* through the disk; NT 3.1's class driver may not pass it on: through the port */
        d = n ? port325(f->port) : disk325(h, GENERIC_READ | GENERIC_WRITE); if (!d) continue;
        ok = (DeviceIoControl)(d, C_SCSIPASS, b, c->dir == 2 ? size : dat, b, size, &got, NULL); CloseHandle(d);
    }
    if (ok) {
        const BYTE *s = b + sen; int key = (s[0] & 0x7F) >= 0x72 ? s[1] & 15 : s[2] & 15;
        if (!q->ScsiStatus) { r = want ? R_NONE : R_OK; if (r) { c->t[6] = 0x50; c->t[0] = 0; } }           /* (want, but no registers: another way may tell them) */
        else if (q->ScsiStatus == 2 && ((s[0] & 0x7F) == 0x72 || (s[0] & 0x7F) == 0x70)) {
            c->t[6] = 0; regs325(c, s, 32);
            if (key == 5 && !(c->t[6] & 1)) r = R_NONE;           /* "invalid command": a disk that is no ATA disk, a driver without it */
            else if (!c->t[6]) r = R_NONE; else r = c->t[6] & 0x21 ? R_BAD : R_OK;
        }
        if (r == R_OK && c->dir == 1) memcpy(c->data, b + dat, c->len);
    }
    HeapFree(GetProcessHeap(), 0, b);
    return r;
}
/* way 2 */
static DWORD function325(const CMD325 *c)
{
    if (c->ext) return 0;
    if ((c->t[6] == 0xEC || c->t[6] == 0xA1) && c->dir == 1) return 0x1B0501UL;
    if (c->t[6] == 0xB0) switch (c->t[0]) {
    case 0xD0: return 0x1B0502UL; case 0xD1: return 0x1B0503UL; case 0xD8: return 0x1B0504UL; case 0xD9: return 0x1B0505UL; case 0xDA: return 0x1B0506UL; case 0xD2: return 0x1B0507UL;
    case 0xD3: return 0x1B0508UL; case 0xD4: return 0x1B0509UL; case 0xDB: return 0x1B050AUL; case 0xD5: return 0x1B050BUL; case 0xD6: return 0x1B050CUL;
    }
    return 0;
}
static int mini325(const DVFACT *f, CMD325 *c, int want)
{
    BYTE *b, *p; SRBIO325 *q; DWORD fn = function325(c), size, got = 0; HANDLE d; int r = R_NONE; BOOL ok;
    if (!fn || f->port < 0 || f->type > 0 || c->len > MAX325 || !(d = port325(f->port))) return R_NONE;
    size = sizeof *q + IN325 + (c->len > 16 ? c->len : 16);
    if ((b = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size)) != NULL) {
        q = (SRBIO325 *)b; q->HeaderLength = sizeof *q; memcpy(q->Signature, "SCSIDISK", 8); q->Timeout = c->secs; q->ControlCode = fn; q->Length = size - sizeof *q;
        p = b + sizeof *q; *(DWORD *)p = c->len; memcpy(p + 4, c->t, 7); p[12] = (BYTE)(f->path * 2 + f->target); if (c->dir == 2) memcpy(p + IN325, c->data, c->len);
        ok = (DeviceIoControl)(d, C_MINIPORT, b, size, b, size, &got, NULL);
        if (ok && !q->ReturnCode) {
            if (p[4]) { r = R_BAD; c->t[0] = p[5]; c->t[6] = 0x51; }        /* DRIVERSTATUS: bDriverError, bIDEError */
            else {
                r = R_OK; if (c->dir == 1) memcpy(c->data, p + OUT325, c->len);
                if (want) { memcpy(c->t, p + OUT325, 7); if (c->t[6] == 0xB0) c->t[6] = 0x50; /* (ATAPI.SYS leaves the command there) */ } else { c->t[0] = 0; c->t[6] = 0x50; }
            }
        }
        HeapFree(GetProcessHeap(), 0, b);
    }
    CloseHandle(d);
    return r;
}
/* way 3 */
static int own325(HANDLE h, CMD325 *c, int want)
{
    BYTE *b, *o; DWORD got = 0, size; HANDLE d; int r = R_NONE, cyl = c->t[6] == 0xB0 && (c->t[0] == 0xD0 || c->t[0] == 0xD1 || c->t[0] == 0xD5), send = !cyl && c->t[6] != 0xEC && c->t[6] != 0xA1;
    if (!function325(c) || c->dir == 2 || !(d = disk325(h, GENERIC_READ | GENERIC_WRITE))) return R_NONE;
    size = OUT325 + (c->len > 16 ? c->len : 16);
    if ((b = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, IN325 + 8 + size)) != NULL) {
        o = b + IN325 + 8; *(DWORD *)b = c->len; memcpy(b + 4, c->t, 7);
        if ((DeviceIoControl)(d, send ? C_SEND : C_RCV, b, IN325 + 1, o, size, &got, NULL)) {
            if (o[4]) { r = R_BAD; c->t[0] = o[5]; c->t[6] = 0x51; }
            else { r = R_OK; if (c->dir == 1) memcpy(c->data, o + OUT325, c->len); if (want) { memcpy(c->t, o + OUT325, 7); if (c->t[6] == 0xB0) c->t[6] = 0x50; } else { c->t[0] = 0; c->t[6] = 0x50; } }
        }
        HeapFree(GetProcessHeap(), 0, b);
    }
    CloseHandle(d);
    return r;
}
/* ---- NT 4.0: the IDENTIFY data ATAPI.SYS cuts off */
static int nt4_325(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 4; }
static int cut325(const WORD *w)
{
    const BYTE *b = (const BYTE *)w; int i, sum = 0, name = 1;
    if (!(w[49] & 0x200) || !w[0]) return 0;                        /* (a drive without LBA: capacity 0 is right) */
    for (i = 0; i < 512; i++) sum += b[i];
    if (b[510] == 0xA5 && !(sum & 255)) return 0;                   /* complete: its checksum is right */
    for (i = 2 * 87; i < 2 * 107; i++) if (b[i] < 0x20 || b[i] > 0x7E) name = 0;       /* the next drive's name, 60 words on */
    return name || (!w[60] && !w[61]);
}
static void mend325(WORD *w, int smart, LONGLONG secs)
{
    DWORD n;
    memset(w + 60, 0, (256 - 60) * 2);
    if (secs <= 0 && (w[53] & 1)) secs = (LONGLONG)((DWORD)w[58] << 16 | w[57]);       /* the capacity in cylinders, heads and sectors */
    n = secs > 0x0FFFFFFFL ? 0x0FFFFFFFUL : (DWORD)secs; w[60] = LOWORD(n); w[61] = HIWORD(n);
    if (smart) { w[80] = 8; w[82] = w[85] = 1; }                      /* ATA-3 brought it */
}
static LONGLONG secs325(HANDLE h)
{
    struct { LARGE_INTEGER cyl; DWORD type, heads, secs, bps; } g; DWORD got = 0; memset(&g, 0, sizeof g);
    return (DeviceIoControl)(h, 0x00070000UL, NULL, 0, &g, sizeof g, &got, NULL) && got >= 24 ? g.cyl.QuadPart * (LONGLONG)g.heads * (LONGLONG)g.secs * (LONGLONG)(g.bps / 512) : 0;
}
/* the system has answered this request (rex_DeviceIoControl); in: a copy of its first 64 bytes */
void rexsh_atamend(HANDLE h, DWORD code, const void *in, DWORD inlen, void *outp, DWORD outlen)
{
    BYTE *out = (BYTE *)outp, q[80], a[64]; const BYTE *p = (const BYTE *)in; DWORD got = 0; int smart;
    if ((code != C_RCV && code != C_MINIPORT) || !out || !nt4_325()) return;
    if (code == C_RCV) {
        if (inlen < IN325 || p[10] != 0xEC || outlen < OUT325 + 512 || out[4] || !cut325((const WORD *)(out + OUT325))) return;
        memset(q, 0, sizeof q); q[4] = 0xDA; q[5] = q[6] = 1; q[7] = 0x4F; q[8] = 0xC2; q[9] = p[9]; q[10] = 0xB0; q[12] = p[12];
        smart = (DeviceIoControl)(h, C_SEND, q, IN325 + 1, a, OUT325 + 8, &got, NULL) && !a[4];
        mend325((WORD *)(out + OUT325), smart, secs325(h));
    } else {
        SRBIO325 *s = (SRBIO325 *)out, *k = (SRBIO325 *)q;
        if (inlen < sizeof *s + IN325 || outlen < sizeof *s + OUT325 + 512 || memcmp(s->Signature, "SCSIDISK", 8) || s->ControlCode != 0x1B0501UL || s->ReturnCode || s->HeaderLength != sizeof *s || out[sizeof *s + 4] || !cut325((const WORD *)(out + sizeof *s + OUT325))) return;
        {
            memset(q, 0, sizeof q); k->HeaderLength = sizeof *k; memcpy(k->Signature, "SCSIDISK", 8); k->Timeout = 10; k->ControlCode = 0x1B0506UL; k->Length = sizeof q - sizeof *k;
            memcpy(q + sizeof *k, p + sizeof *k, IN325); { BYTE *t = q + sizeof *k + 4; t[0] = 0xDA; t[1] = t[2] = 1; t[3] = 0x4F; t[4] = 0xC2; t[6] = 0xB0; }
            smart = (DeviceIoControl)(h, C_MINIPORT, q, sizeof q, q, sizeof q, &got, NULL) && !k->ReturnCode && !q[sizeof *k + 4];
        }
        mend325((WORD *)(out + sizeof *s + OUT325), smart, 0);
    }
    SetLastError(0);
}
static int run9_325(HANDLE h, CMD325 *c);
static int run325(HANDLE h, const DVFACT *f, CMD325 *c, int smart)        /* smart: the program used the system's own codes, and those were refused */
{
    int want = c->t[6] == 0xB0 && c->t[0] == 0xDA, r; DWORD e = GetLastError(); BYTE cmd = c->t[6];
    if (GetVersion() & 0x80000000UL) { r = run9_325(h, c); SetLastError(e); return r; }        /* RETURN STATUS: the answer is in the registers */
    if (!c->secs || c->secs > 3600) c->secs = 10;
    r = sat325(h, f, c, want);
    if (r == R_NONE) r = mini325(f, c, want);
    if (r == R_NONE && !smart) r = own325(h, c, want);
    if (r == R_OK && c->dir == 1 && c->len >= 512 && cmd == 0xEC && nt4_325() && cut325((const WORD *)c->data)) {
        CMD325 s; memset(&s, 0, sizeof s); s.t[0] = 0xDA; s.t[1] = s.t[2] = 1; s.t[3] = 0x4F; s.t[4] = 0xC2; s.t[6] = 0xB0;
        mend325((WORD *)c->data, run325(h, f, &s, smart) == R_OK, secs325(h));
    }
    SetLastError(e);
    return r;
}

/* ---- Windows 95 / 98 / ME ---- */
#ifndef _WIN64
#pragma pack(push, 1)
typedef struct { BYTE cmd, status, ha, flags; DWORD r0; BYTE target, lun; WORD r1; DWORD len; BYTE *buf; BYTE senselen, cdblen, hastat, tgstat; HANDLE post; BYTE r2[20], cdb[16], sense[34]; } ASPI325;      /* SRB_ExecSCSICmd */
typedef struct { BYTE cmd, status, ha, flags; DWORD r0; BYTE count, id, manager[16], identifier[16], unique[16]; WORD r1; } ASPIHA325;
typedef struct { BYTE cmd, status, ha, flags; DWORD r0; BYTE target, lun, type, r1; } ASPIDT325;
#pragma pack(pop)
typedef DWORD (__cdecl *SEND325)(void *);
static int cdb325(SEND325 f, int ha, int target, const BYTE *cdb, int n, int dir, BYTE *buf, DWORD len, BYTE *sense)       /* the target's status, -1: not done */
{
    ASPI325 s; HANDLE ev = CreateEventA(NULL, TRUE, FALSE, NULL); int r = -1;
    if (!ev) return -1;
    memset(&s, 0, sizeof s); s.cmd = 2; s.ha = (BYTE)ha; s.flags = (BYTE)(0x40 | (dir == 1 ? 0x08 : dir == 2 ? 0x10 : 0)); s.target = (BYTE)target; s.len = len; s.buf = buf; s.senselen = 32; s.cdblen = (BYTE)n; s.post = ev; memcpy(s.cdb, cdb, (size_t)n);
    f(&s); if (!s.status) WaitForSingleObject(ev, 15000);
    if (s.status == 1 || s.status == 4) { r = s.status == 1 ? 0 : s.tgstat; if (sense) memcpy(sense, s.sense, 32); }          /* done; done with an error */
    CloseHandle(ev);
    return r;
}
int rexsh_dk9_first(HANDLE h, BYTE *b);                                               /* shimapi245.c: sector 0 of the disk behind a handle */
static int aspi325(HANDLE h, CMD325 *c, int want)
{
    static HMODULE m; static int asked; SEND325 f; BYTE *b, *u, cdb[16], sense[34]; int ha, t, n, r = R_NONE, st; ASPIHA325 q; ASPIDT325 d;
    if (!asked) { asked = 1; m = LoadLibraryA("WNASPI32.DLL"); }
    f = m ? (SEND325)GetProcAddress(m, "SendASPI32Command") : NULL; if (!f || c->ext) return R_NONE;
    b = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 8192); if (!b) return R_NONE;
    u = b + 4096;
    if (rexsh_dk9_first(h, b)) {
        memset(&q, 0, sizeof q); f(&q); n = q.status == 1 ? q.count : 0;                 /* SC_HA_INQUIRY */
        for (ha = 0; ha < n && ha < 16 && r == R_NONE; ha++) for (t = 0; t < 32 && r == R_NONE; t++) {
            memset(&d, 0, sizeof d); d.cmd = 1; d.ha = (BYTE)ha; d.target = (BYTE)t; f(&d); if (d.status != 1 || d.type != 0) continue;      /* SC_GET_DEV_TYPE: a disk */
            memset(cdb, 0, sizeof cdb); cdb[0] = 0x28; cdb[8] = 1; memset(u, 0xEE, 4096);
            if (cdb325(f, ha, t, cdb, 10, 1, u, 512, NULL) != 0 || memcmp(u, b, 512)) continue;             /* (disks of 512-byte sectors) */
            memset(cdb, 0, sizeof cdb); memset(sense, 0, sizeof sense);
            cdb[0] = 0xA1; cdb[1] = (BYTE)((c->dma ? 6 : c->dir == 1 ? 4 : c->dir == 2 ? 5 : 3) << 1); cdb[2] = (BYTE)((want ? 0x20 : 0) | (c->dir ? 6 : 0) | (c->dir == 1 ? 8 : 0)); memcpy(cdb + 3, c->t, 7);
            st = cdb325(f, ha, t, cdb, 12, c->dir, c->data, c->len, sense);
            if (st == 0 && !want) { r = R_OK; c->t[6] = 0x50; c->t[0] = 0; }
            else if (st == 2 && ((sense[0] & 0x7F) == 0x72 || (sense[0] & 0x7F) == 0x70)) { c->t[6] = 0; regs325(c, sense, 32); if (c->t[6]) r = c->t[6] & 0x21 ? R_BAD : R_OK; }
            t = 32;                                                                          /* (this was the disk) */
        }
    }
    HeapFree(GetProcessHeap(), 0, b);
    return r;
}
#endif
int rexsh_dk9_ctl(HANDLE h, DWORD code, const void *in, DWORD ni, BYTE *out, DWORD no, DWORD *ret, BOOL *r);        /* shimapi245.c */
static int run9_325(HANDLE h, CMD325 *c)
{
    int want = c->t[6] == 0xB0 && c->t[0] == 0xDA, r = R_NONE, send = c->dir == 0; BYTE *b, *o; DWORD got = 0; BOOL ok = FALSE;
#ifndef _WIN64
    if (function325(c) && c->dir != 2 && c->len <= 512 && (b = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 640)) != NULL) {       /* SMARTVSD moves one sector */
        o = b + 64; *(DWORD *)b = c->len; memcpy(b + 4, c->t, 7);
        if (rexsh_dk9_ctl(h, send ? C_SEND : C_RCV, b, IN325 + 1, o, OUT325 + (c->len ? c->len : 16), &got, &ok) && ok) {
            if (o[4]) { r = R_BAD; c->t[0] = o[5]; c->t[6] = 0x51; }
            else { r = R_OK; if (c->dir == 1) memcpy(c->data, o + OUT325, c->len); if (want) { memcpy(c->t, o + OUT325, 7); if (c->t[6] == 0xB0 || !c->t[6]) c->t[6] = 0x50; } else { c->t[0] = 0; c->t[6] = 0x50; } }
        }
        HeapFree(GetProcessHeap(), 0, b);
    }
    if (r == R_NONE) r = aspi325(h, c, want);
#else
    (void)h; (void)want; (void)send; (void)b; (void)o; (void)got; (void)ok;
#endif
    return r;
}
/* SMARTVSD.VXD does not have this disk (or is not there): 1 answered, -1 failed (the error is set).  The caller holds no lock. */
int rexsh_smart9(HANDLE h, DWORD code, const void *in, DWORD inlen, void *outp, DWORD outlen, LPDWORD ret)
{
#ifndef _WIN64
    CMD325 c; const BYTE *p = (const BYTE *)in; BYTE *out = (BYTE *)outp; int r; DWORD n, want; BYTE *id = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 1024);
    if (!id) return 0;
    memset(&c, 0, sizeof c); r = R_NONE; n = 0;
    if (code == C_VERSION) {
        c.t[1] = 1; c.t[6] = 0xEC; c.dir = 1; c.data = id; c.len = 512;
        if (out && outlen >= 24 && (r = aspi325(h, &c, 0)) == R_OK) { memset(out, 0, 24); out[0] = out[1] = 1; out[3] = 1; *(DWORD *)(out + 4) = 1 | ((((const WORD *)id)[82] & 1) ? 4 : 0); if (ret) *ret = 24; }
    } else if (p && inlen >= IN325) {
        memcpy(c.t, p + 4, 7); c.dir = code == C_RCV; n = c.dir ? 512 : 0; if (c.dir) c.t[1] = 1; c.data = n ? id : NULL; c.len = n; want = OUT325 + (n ? n : c.t[0] == 0xDA ? 8 : 0);
        if (out && outlen >= want && !(code == C_SEND && c.t[0] == 0xD6) && (r = aspi325(h, &c, c.t[6] == 0xB0 && c.t[0] == 0xDA)) == R_OK) {
            memset(out, 0, want); *(DWORD *)out = want - OUT325; if (n) memcpy(out + OUT325, id, n); else if (want > OUT325) memcpy(out + OUT325, c.t, 7);
            if (ret) *ret = want;
        }
    }
    HeapFree(GetProcessHeap(), 0, id);
    if (r == R_OK) { SetLastError(0); return 1; }
    SetLastError(r == R_BAD ? ERROR_IO_DEVICE : ERROR_NOT_SUPPORTED);
    return -1;
#else
    (void)h; (void)code; (void)in; (void)inlen; (void)outp; (void)outlen; (void)ret; return 0;
#endif
}

/* the 512 bytes of IDENTIFY DEVICE (shimapi324.c); 0: cannot be read */
int rexsh_ataid(HANDLE h, const DVFACT *f, BYTE *id)
{
    CMD325 c; memset(&c, 0, sizeof c); c.t[1] = 1; c.t[6] = 0xEC; c.dir = 1; c.data = id; c.len = 512;
    return f->type <= 0 && run325(h, f, &c, 0) == R_OK && ((const WORD *)id)[0] != 0 && !(id[1] & 0x80);
}

#define FAIL325(x) { SetLastError(x); return -1; }
/* 1 answered, 0 not one of these (the system's failure stands), -1 failed, the error is set */
int rexsh_atactl(HANDLE h, DWORD code, const void *in, DWORD inlen, void *outp, DWORD outlen, LPDWORD ret)
{
    CMD325 c; DVFACT f; BYTE *out = (BYTE *)outp; const BYTE *p = (const BYTE *)in; int r; DWORD n;
    if (code != C_VERSION && code != C_SEND && code != C_RCV && code != C_IDEPASS && code != C_ATAPASS && code != C_ATADIRECT) return 0;
    if (GetVersion() & 0x80000000UL) { memset(&f, 0, sizeof f); f.port = -1; if (code == C_VERSION || code == C_SEND || code == C_RCV) return 0; }        /* (those: shimapi245.c) */
    else if (!dv_facts(h, &f) || f.type > 0 || f.empty) return 0;
    memset(&c, 0, sizeof c);
    if (code == C_VERSION) {
        BYTE *id; int num = 0, k; WCHAR w[300]; DWORD dn = 0, part;
        if (!out || outlen < 24) FAIL325(ERROR_INSUFFICIENT_BUFFER)
        if (!(id = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 512))) FAIL325(ERROR_NOT_ENOUGH_MEMORY)
        r = rexsh_ataid(h, &f, id); k = r && (((const WORD *)id)[82] & 1); HeapFree(GetProcessHeap(), 0, id);
        if (!r) { rexsh_trace("disk: its driver has no way for ATA commands (SMART)", f.product, (DWORD)f.port, (DWORD)f.bus); FAIL325(ERROR_NOT_SUPPORTED) }
        if (rexsh_devname(h, w, &num, &dn, &part)) dn &= 3; else dn = 0;
        memset(out, 0, 24); out[0] = out[1] = 1; out[3] = (BYTE)(1 << dn); *(DWORD *)(out + 4) = 1 | (k ? 4 : 0);       /* CAP_ATA_ID_CMD, CAP_SMART_CMD: what the disk has */
        if (ret) *ret = 24;
        return 1;
    }
    if (!p) FAIL325(ERROR_INVALID_PARAMETER)
    if (code == C_SEND || code == C_RCV) {                          /* SENDCMDINPARAMS -> SENDCMDOUTPARAMS */
        DWORD want;
        if (inlen < IN325) FAIL325(ERROR_INVALID_PARAMETER)
        memcpy(c.t, p + 4, 7);
        c.dir = code == C_RCV ? 1 : c.t[6] == 0xB0 && c.t[0] == 0xD6 ? 2 : 0;
        if (code == C_RCV && c.t[6] != 0xEC && c.t[6] != 0xA1 && c.t[6] != 0xB0) FAIL325(ERROR_INVALID_PARAMETER)
        if (code == C_SEND && c.t[6] != 0xB0) FAIL325(ERROR_INVALID_PARAMETER)
        n = c.dir ? (c.t[6] == 0xB0 && (c.t[0] == 0xD5 || c.t[0] == 0xD6) && c.t[1] ? c.t[1] : 1) * 512UL : 0;
        if (c.dir && !c.t[1]) c.t[1] = 1;
        want = OUT325 + (c.dir == 1 ? n : c.t[0] == 0xDA ? 8 : 0);
        if (!out || outlen < want || (c.dir == 2 && inlen < IN325 + n)) FAIL325(ERROR_INSUFFICIENT_BUFFER)
        if (n && !(c.data = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n))) FAIL325(ERROR_NOT_ENOUGH_MEMORY)
        c.len = n; if (c.dir == 2) memcpy(c.data, p + IN325, n);
        r = run325(h, &f, &c, 1);
        if (r == R_OK) {
            memset(out, 0, want); *(DWORD *)out = c.dir == 1 ? n : want - OUT325;
            if (c.dir == 1) memcpy(out + OUT325, c.data, n); else if (c.t[0] == 0xDA || want > OUT325) memcpy(out + OUT325, c.t, 7);
            if (ret) *ret = want;
        }
    } else if (code == C_IDEPASS) {                                 /* the registers, a length, the data */
        if (inlen < 12) FAIL325(ERROR_INVALID_PARAMETER)
        memcpy(c.t, p, 7); n = *(const DWORD *)(p + 8);
        if (n > MAX325) FAIL325(ERROR_INVALID_PARAMETER)
        if (!out || outlen < 12 + n) FAIL325(ERROR_INSUFFICIENT_BUFFER)
        if (n && !(c.data = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n))) FAIL325(ERROR_NOT_ENOUGH_MEMORY)
        c.len = n; c.dir = n ? 1 : 0;
        r = run325(h, &f, &c, 0);
        if (r != R_NONE) { memcpy(out, c.t, 7); out[7] = 0; *(DWORD *)(out + 8) = n; if (r == R_OK && n) memcpy(out + 12, c.data, n); if (ret) *ret = 12 + n; r = R_OK; }     /* (error and status tell a refusal) */
    } else {                                                        /* ATA_PASS_THROUGH_EX, _DIRECT */
        typedef struct { USHORT Length, AtaFlags; UCHAR PathId, TargetId, Lun, r1; ULONG DataTransferLength, TimeOutValue, r2; ULONG_PTR Data; UCHAR Prev[8], Cur[8]; } APT;
        const APT *q = (const APT *)in; APT *o = (APT *)outp; BYTE *user;
        if (inlen < sizeof *q || q->Length < sizeof *q || (q->AtaFlags & 6) == 6) FAIL325(ERROR_INVALID_PARAMETER)
        n = q->DataTransferLength; c.dir = q->AtaFlags & 2 ? 1 : q->AtaFlags & 4 ? 2 : 0; if (!c.dir) n = 0;
        if (n > MAX325 || (c.dir && !n)) FAIL325(ERROR_INVALID_PARAMETER)
        if (!out || outlen < sizeof *o) FAIL325(ERROR_INSUFFICIENT_BUFFER)
        if (code == C_ATAPASS && c.dir && (q->Data < sizeof *q || q->Data > 0x100000UL || (c.dir == 1 ? outlen : inlen) < q->Data + n)) FAIL325(ERROR_INVALID_PARAMETER)
        user = code == C_ATADIRECT ? (BYTE *)q->Data : c.dir == 1 ? out + q->Data : (BYTE *)in + q->Data;
        memcpy(c.t, q->Cur, 7); memcpy(c.hi, q->Prev, 7); c.ext = (q->AtaFlags & 8) != 0; c.dma = (q->AtaFlags & 16) != 0; c.secs = q->TimeOutValue; c.len = n;
        if (n) {
            if (c.dir == 1 ? IsBadWritePtr(user, n) : IsBadReadPtr(user, n)) FAIL325(ERROR_INVALID_PARAMETER)
            if (!(c.data = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n))) FAIL325(ERROR_NOT_ENOUGH_MEMORY)
            if (c.dir == 2) memcpy(c.data, user, n);
        }
        r = run325(h, &f, &c, 0);
        if (r != R_NONE) {
            ULONG_PTR at = q->Data;
            if (o != q) memmove(o, q, sizeof *o);
            memcpy(o->Cur, c.t, 7); if (c.ext) memcpy(o->Prev, c.hi, 7);
            if (r == R_BAD) o->DataTransferLength = 0; else if (c.dir == 1) memcpy(user, c.data, n);
            if (ret) *ret = code == C_ATAPASS && c.dir == 1 && r == R_OK ? (DWORD)at + n : (DWORD)sizeof *o;
            r = R_OK;                                               /* (error and status tell a refusal, as on later systems) */
        }
    }
    if (c.data) HeapFree(GetProcessHeap(), 0, c.data);
    if (r == R_OK) { SetLastError(0); return 1; }
    if (r == R_NONE) rexsh_trace("disk: its driver has no way for this ATA command", f.product, (DWORD)c.t[6] << 8 | c.t[0], (DWORD)f.port);
    SetLastError(r == R_BAD ? ERROR_IO_DEVICE : ERROR_NOT_SUPPORTED);
    return -1;
}
