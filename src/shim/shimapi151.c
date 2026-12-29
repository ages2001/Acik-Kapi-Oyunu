/*
 * shimapi151.c - RetroExtender shim, batch 151: which device is behind a handle,
 *                and the disks of ATDISK, on Windows NT 3.x / 4.0
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   rexsh_devname   the device's name (NtQueryObject: "\Device\Harddisk0\Partition1",
 *                   "\Device\CdRom0"), its kind, number and partition
 *   rexsh_reopen    the same device with other rights: the old disk codes want a
 *                   handle with read access where the new ones take any
 *   rexsh_atdisk    an ATDISK disk's model, firmware and serial number
 * The disk control codes made of these: shimapi324.c.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#define REXSH_NO_DEVPATH
#include "shimhost.h"

typedef struct { USHORT n, max; WCHAR *s; } US151;
typedef struct { ULONG len; HANDLE root; US151 *name; ULONG attr; PVOID sd, qos; } OA151;
typedef struct { LONG st; ULONG info; } IOSB151;

static FARPROC nt151(const char *fn) { HMODULE m = GetModuleHandleA("NTDLL.DLL"); return m ? GetProcAddress(m, fn) : NULL; }
/* the device behind a handle: kind 7 disk, 2 CD-ROM (DEVICE_TYPE), number, partition; name: 260 characters */
LONG rexsh_objname(HANDLE h, int cls, PVOID buf, ULONG len, PULONG ret);
int rexsh_devname(HANDLE h, WCHAR *name, int *kind, DWORD *num, DWORD *part)
{
    typedef LONG (WINAPI *Q)(HANDLE, int, PVOID, ULONG, PULONG); Q q = (Q)nt151("NtQueryObject");
    struct { US151 u; WCHAR b[300]; } n; ULONG got = 0; int i, k = 0; const WCHAR *p; char a[300];
    /* NT 3.1 answers with an error for a device (C0000010h, C000000Dh: the part
     * behind the device name) but has put the name there (measured) */
    memset(&n, 0, sizeof n);
    if (!q) return 0;
    rexsh_objname(h, 1 /* ObjectNameInformation */, &n, sizeof n, &got);        /* (shimapi492.c: safe on NT 3.1) */
    if (!n.u.n || (BYTE *)n.u.s < (BYTE *)&n || (BYTE *)n.u.s + n.u.n > (BYTE *)&n + sizeof n) return 0;
    k = n.u.n / (int)sizeof(WCHAR); if (k > 258) return 0;
    for (i = 0; i < k; i++) { name[i] = n.u.s[i]; a[i] = (char)(n.u.s[i] < 128 ? n.u.s[i] : '?'); }
    name[k] = 0; a[k] = 0;
    *kind = 0; *num = 0; *part = 0xFFFFFFFFUL; p = name;
    if (!(GetVersion() & 0x80000000UL) && LOBYTE(LOWORD(GetVersion())) >= 5) {        /* "\\Device\\HarddiskVolume2", "\\Device\\Harddisk1\\DR3": the system says itself which disk that is */
        DWORD b[3], g = 0;
        if (memcmp(a, "\\Device\\", 8) || !(DeviceIoControl)(h, 0x002D1080UL, NULL, 0, b, sizeof b, &g, NULL) || g < 12 || (b[0] != 7 && b[0] != 2)) return 0;
        *kind = (int)b[0]; *num = b[1]; *part = b[2]; return 1;
    }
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
/* the device opened again with these rights (0: not) */
HANDLE rexsh_reopen(WCHAR *name, DWORD acc)
{
    typedef LONG (WINAPI *O)(HANDLE *, DWORD, OA151 *, IOSB151 *, ULONG, ULONG); O o = (O)nt151("NtOpenFile");
    OA151 a; US151 u; IOSB151 s; HANDLE h = NULL;
    if (!o) return NULL;
    u.s = name; u.n = (USHORT)(lstrlenW(name) * sizeof(WCHAR)); u.max = (USHORT)(u.n + 2);
    memset(&a, 0, sizeof a); a.len = sizeof a; a.name = &u; a.attr = 0x40 /* OBJ_CASE_INSENSITIVE */;
    return o(&h, acc | SYNCHRONIZE, &a, &s, FILE_SHARE_READ | FILE_SHARE_WRITE, 0x20 /* FILE_SYNCHRONOUS_IO_NONALERT */) >= 0 ? h : NULL;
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
    if (!rexsh_devname(h, n, &kind, &num, &part) || kind != 7 || (n[8] != 'H' && n[8] != 'h')) return 0;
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
