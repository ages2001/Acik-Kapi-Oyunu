/*
 * shimapi151.c - RetroExtender shim, batch 151: the disk control codes of
 *                Windows 2000 and XP on Windows NT 3.x / 4.0
 * by ages2001
 *
 * Disk tools ask DeviceIoControl for what the first NT has under other codes
 * or not at all.  Measured with BOOTICE 1.3.4 on NT 3.1: it opens each disk
 * and drops the ones that do not answer IOCTL_STORAGE_GET_DEVICE_NUMBER.
 *
 * When the system refuses one of these codes, the answer is put together
 * from what it does have, through the caller's handle:
 *
 *   STORAGE_QUERY_PROPERTY           an ATDISK disk's model, firmware, serial
 *       number (rexsh_atdisk, for shimapi26.c)
 *   STORAGE_GET_DEVICE_NUMBER        the device's name (NtQueryObject:
 *       "\Device\Harddisk0\Partition1", "\Device\CdRom0")
 *   DISK_GET_DRIVE_GEOMETRY_EX       DISK_GET_DRIVE_GEOMETRY and the size
 *   DISK_GET_LENGTH_INFO             DISK_GET_PARTITION_INFO, else cylinders x
 *       heads x sectors
 *   DISK_GET_DRIVE_LAYOUT_EX, DISK_GET_PARTITION_INFO_EX     the codes without
 *       _EX; every disk is an MBR disk for these systems
 *   VOLUME_GET_VOLUME_DISK_EXTENTS   name and partition: one extent
 *   STORAGE_GET_HOTPLUG_INFO         removable medium or not, from the geometry
 *   STORAGE_CHECK_VERIFY(2), _MEDIA_REMOVAL, _EJECT_MEDIA, _LOAD_MEDIA   the
 *       same functions under FILE_DEVICE_DISK
 *
 * The old codes want a handle with read access where the new ones take any:
 * the device is opened again by its name then.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#define REXSH_NO_DEVPATH
#include "shimhost.h"

#define C_DEVNUM   0x002D1080UL
#define C_GEOEX    0x000700A0UL
#define C_LEN      0x0007405CUL
#define C_LAYEX    0x00070050UL
#define C_PARTEX   0x00070048UL
#define C_EXTENTS  0x00560000UL
#define C_HOTPLUG  0x002D0C14UL
#define O_GEO      0x00070000UL
#define O_PART     0x00074004UL
#define O_LAYOUT   0x0007400CUL

typedef struct { USHORT n, max; WCHAR *s; } US151;
typedef struct { ULONG len; HANDLE root; US151 *name; ULONG attr; PVOID sd, qos; } OA151;
typedef struct { LONG st; ULONG info; } IOSB151;

static FARPROC nt151(const char *fn) { HMODULE m = GetModuleHandleA("NTDLL.DLL"); return m ? GetProcAddress(m, fn) : NULL; }
/* the device behind a handle: kind 7 disk, 2 CD-ROM (DEVICE_TYPE), number, partition; name: 260 characters */
static int name151(HANDLE h, WCHAR *name, int *kind, DWORD *num, DWORD *part)
{
    typedef LONG (WINAPI *Q)(HANDLE, int, PVOID, ULONG, PULONG); Q q = (Q)nt151("NtQueryObject");
    struct { US151 u; WCHAR b[300]; } n; ULONG got = 0; int i, k = 0; const WCHAR *p; char a[300];
    /* NT 3.1 answers with an error for a device (C0000010h, C000000Dh: the part
     * behind the device name) but has put the name there (measured) */
    memset(&n, 0, sizeof n);
    if (!q) return 0;
    q(h, 1 /* ObjectNameInformation */, &n, sizeof n, &got);
    if (!n.u.n || (BYTE *)n.u.s < (BYTE *)&n || (BYTE *)n.u.s + n.u.n > (BYTE *)&n + sizeof n) return 0;
    k = n.u.n / (int)sizeof(WCHAR); if (k > 258) return 0;
    for (i = 0; i < k; i++) { name[i] = n.u.s[i]; a[i] = (char)(n.u.s[i] < 128 ? n.u.s[i] : '?'); }
    name[k] = 0; a[k] = 0;
    *kind = 0; *num = 0; *part = 0xFFFFFFFFUL; p = name;
#define NUM151(o, v) for (i = (o), v = 0; a[i] >= '0' && a[i] <= '9'; i++) v = v * 10 + (DWORD)(a[i] - '0');
    CharLowerA(a);
    if (!memcmp(a, "\\device\\harddisk", 16)) {
        *kind = 7; NUM151(16, *num)
        if (!memcmp(a + i, "\\partition", 10)) { k = i + 10; NUM151(k, *part) }
    } else if (!memcmp(a, "\\device\\cdrom", 13)) { *kind = 2; NUM151(13, *num) }
    else return 0;                                                                /* (a floppy drive has no device number up to Windows XP) */
    if (a[i] == '\\') name[i] = 0;                                                /* (a volume: "...\Partition1\") */
    (void)p;
    return 1;
}
/* the device opened again with read access (0: not) */
static HANDLE again151(WCHAR *name)
{
    typedef LONG (WINAPI *O)(HANDLE *, DWORD, OA151 *, IOSB151 *, ULONG, ULONG); O o = (O)nt151("NtOpenFile");
    OA151 a; US151 u; IOSB151 s; HANDLE h = NULL;
    if (!o) return NULL;
    u.s = name; u.n = (USHORT)(lstrlenW(name) * sizeof(WCHAR)); u.max = (USHORT)(u.n + 2);
    memset(&a, 0, sizeof a); a.len = sizeof a; a.name = &u; a.attr = 0x40 /* OBJ_CASE_INSENSITIVE */;
    return o(&h, GENERIC_READ | SYNCHRONIZE, &a, &s, FILE_SHARE_READ | FILE_SHARE_WRITE, 0x20 /* FILE_SYNCHRONOUS_IO_NONALERT */) >= 0 ? h : NULL;
}
static BOOL old151(HANDLE h, DWORD code, void *out, DWORD cap, DWORD *got)
{
    WCHAR n[300]; int k; DWORD a, b; HANDLE g; BOOL ok;
    if ((DeviceIoControl)(h, code, NULL, 0, out, cap, got, NULL)) return TRUE;
    if (GetLastError() != ERROR_ACCESS_DENIED || !name151(h, n, &k, &a, &b) || (g = again151(n)) == NULL) return FALSE;
    ok = (DeviceIoControl)(g, code, NULL, 0, out, cap, got, NULL);
    CloseHandle(g);
    return ok;
}
typedef struct { LARGE_INTEGER cyl; DWORD type, heads, secs, bps; } GEO151;
typedef struct { LARGE_INTEGER start, len; DWORD hidden, num; BYTE type, boot, rec, rewrite; DWORD pad; } PI151;
static int size151(HANDLE h, LARGE_INTEGER *s)
{
    PI151 p; GEO151 g; DWORD got = 0;
    if (old151(h, O_PART, &p, sizeof p, &got) && got >= 24 && (p.len.LowPart || p.len.HighPart)) { *s = p.len; return 1; }
    if (!old151(h, O_GEO, &g, sizeof g, &got) || got < sizeof g) return 0;
    s->QuadPart = g.cyl.QuadPart * (LONGLONG)g.heads * (LONGLONG)g.secs * (LONGLONG)g.bps;
    return 1;
}
static void partex151(BYTE *o, const PI151 *p)                                    /* PARTITION_INFORMATION_EX, 144 bytes */
{
    memset(o, 0, 144);                                                             /* PARTITION_STYLE_MBR 0 */
    memcpy(o + 8, &p->start, 8); memcpy(o + 16, &p->len, 8);
    *(DWORD *)(o + 24) = p->num; o[28] = p->rewrite;
    o[32] = p->type; o[33] = p->boot; o[34] = p->rec; *(DWORD *)(o + 36) = p->hidden;
}
#define NEED151(n) if (!out || outlen < (DWORD)(n)) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return -1; } if (ret) *ret = (DWORD)(n);
/* 1 answered, 0 not one of these (the system's failure stands), -1 failed, the error is set */
int rexsh_diskctl(HANDLE h, DWORD code, BYTE *out, DWORD outlen, LPDWORD ret)
{
    WCHAR n[300]; int kind; DWORD num, part, got = 0; LARGE_INTEGER sz; GEO151 g; PI151 p;
    switch (code) {
    case C_DEVNUM:
        if (!name151(h, n, &kind, &num, &part)) return 0;
        NEED151(12)
        ((DWORD *)out)[0] = (DWORD)kind; ((DWORD *)out)[1] = num; ((DWORD *)out)[2] = part;
        return 1;
    case C_GEOEX:
        if (!old151(h, O_GEO, &g, sizeof g, &got) || got < sizeof g || !size151(h, &sz)) return 0;
        NEED151(32)
        memcpy(out, &g, 24); memcpy(out + 24, &sz, 8);
        return 1;
    case C_LEN:
        if (!size151(h, &sz)) return 0;
        NEED151(8)
        memcpy(out, &sz, 8);
        return 1;
    case C_PARTEX:
        if (!old151(h, O_PART, &p, sizeof p, &got) || got < 28) return 0;
        NEED151(144)
        partex151(out, &p);
        return 1;
    case C_LAYEX: {
        DWORD cap = 8 + 128 * 32, i, k; BYTE *b = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, cap); DWORD need;
        if (!b) return 0;
        if (!old151(h, O_LAYOUT, b, cap, &got) || got < 8) { HeapFree(GetProcessHeap(), 0, b); return 0; }
        k = *(DWORD *)b; if (k > 128) k = 128;
        need = 48 + 144 * (k ? k : 1);
        if (!out || outlen < need) { HeapFree(GetProcessHeap(), 0, b); SetLastError(ERROR_INSUFFICIENT_BUFFER); return -1; }
        memset(out, 0, need);
        *(DWORD *)(out + 4) = k; *(DWORD *)(out + 8) = *(DWORD *)(b + 4);          /* style MBR, count, signature */
        for (i = 0; i < k; i++) partex151(out + 48 + 144 * i, (const PI151 *)(b + 8 + 32 * i));
        HeapFree(GetProcessHeap(), 0, b);
        if (ret) *ret = need;
        return 1; }
    case C_EXTENTS:
        if (outlen < 32) { SetLastError(ERROR_INVALID_PARAMETER); return -1; }                /* (measured on later systems: Wine's volume test) */
        if (!name151(h, n, &kind, &num, &part) || kind != 7 || part == 0xFFFFFFFFUL || !old151(h, O_PART, &p, sizeof p, &got)) return 0;
        NEED151(32)
        memset(out, 0, 32);
        *(DWORD *)out = 1; *(DWORD *)(out + 8) = num; memcpy(out + 16, &p.start, 8); memcpy(out + 24, &p.len, 8);
        return 1;
    case C_HOTPLUG:
        if (!old151(h, O_GEO, &g, sizeof g, &got) || got < sizeof g) return 0;
        NEED151(8)
        memset(out, 0, 8); *(DWORD *)out = 8; out[4] = (BYTE)(g.type != 12 /* FixedMedia */);
        return 1;
    case 0x002D4800UL: case 0x002D0800UL: case 0x002D4804UL: case 0x002D4808UL: case 0x002D480CUL:
        if (!old151(h, code == 0x002D0800UL ? 0x00074800UL : (code & 0xFFFFUL) | 0x00070000UL, out, outlen, &got)) return 0;
        if (ret) *ret = got;
        return 1;
    }
    return 0;
}

/* An ATDISK disk's strings: HARDWARE\DEVICEMAP\AtDisk\Controller c\Disk d,
 * in the order the driver found them.  Which of the disks this is: its number
 * less the disks before it that hang on a SCSI port driver.  model: 48, fw:
 * 12, serial: 24 characters; blanks around them removed.  0: none. */
static void str151(HKEY k, const char *n, char *out, int cap)
{
    BYTE b[80]; DWORD cb = sizeof b - 1, ty = 0; int i, j = 0, o = 0;
    out[0] = 0;
    memset(b, 0, sizeof b);
    if (RegQueryValueExA(k, n, NULL, &ty, b, &cb) != ERROR_SUCCESS || ty != REG_SZ) return;
    while (b[j] == ' ') j++;
    for (i = j; b[i] && o < cap - 1; i++) out[o++] = (char)b[i];
    while (o && out[o - 1] == ' ') o--;
    out[o] = 0;
}
int rexsh_atdisk(HANDLE h, char *model, char *fw, char *serial)
{
    WCHAR n[300]; int kind, c, d, at; DWORD num, part, got, i; char p[80]; HKEY k; BYTE addr[8];
    if (!name151(h, n, &kind, &num, &part) || kind != 7 || (n[8] != 'H' && n[8] != 'h')) return 0;
    at = (int)num;
    for (i = 0; i < num; i++) {
        HANDLE q; wsprintfA(p, "\\\\.\\PhysicalDrive%lu", i);
        q = CreateFileA(p, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        if (q == INVALID_HANDLE_VALUE) continue;
        if ((DeviceIoControl)(q, 0x00041018UL /* IOCTL_SCSI_GET_ADDRESS */, NULL, 0, addr, sizeof addr, &got, NULL)) at--;
        CloseHandle(q);
    }
    for (c = 0; c < 8; c++) for (d = 0; d < 4; d++) {
        wsprintfA(p, "HARDWARE\\DEVICEMAP\\AtDisk\\Controller %d\\Disk %d", c, d);
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, p, 0, KEY_READ, &k) != ERROR_SUCCESS) continue;
        if (at-- == 0) {
            str151(k, "Identifier", model, 48); str151(k, "Firmware revision", fw, 12); str151(k, "Serial number", serial, 24);
            RegCloseKey(k);
            return model[0] != 0;
        }
        RegCloseKey(k);
    }
    return 0;
}
