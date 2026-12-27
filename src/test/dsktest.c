/*
 * dsktest.c - RetroExtender probe: disks, sticks and volumes as a program sees them
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * DSKTEST OUT [PART ...]            (no PART: setup disk vol hub)
 *
 *   raw      what the system keeps itself: HARDWARE\DEVICEMAP, \\.\ScsiN:, drive letters' device names
 *   setup    SETUPAPI and CFGMGR32: the interfaces of disks, CD drives, floppy drives, volumes, USB devices,
 *            hubs and controllers; each device with every property, its parents and children; ids by service
 *   disk     each \\.\PhysicalDriveN: the control codes disk tools use
 *   vol      volumes by name, drive letters, \\.\X:, labels
 *   hub      each USB hub: node information, ports, descriptors
 *   smart    SMART and the pass-through requests of each disk (only such that change nothing)
 *   watch=N  N seconds of WM_DEVICECHANGE and RegisterDeviceNotification
 *   fmt=X    what FMIFS.DLL has, and what it says about drive X: (nothing is formatted)
 *
 * It asks the way programs do - SETUPAPI and CFGMGR32 by GetProcAddress, KERNEL32
 * by import - so started through REXLDR it shows RetroExtender's answers and alone
 * the system's; on Windows 2000 and later the two files should say the same things.
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static FILE *out;
typedef LONG NTST_;
typedef struct { DWORD cb; GUID cls; DWORD dn; ULONG_PTR res; } DID;
typedef struct { DWORD cb; GUID cls; DWORD fl; ULONG_PTR res; } DIF;
typedef HANDLE (WINAPI *P_GCD)(const GUID *, LPCSTR, HWND, DWORD);
typedef BOOL (WINAPI *P_EDI)(HANDLE, DWORD, DID *);
typedef BOOL (WINAPI *P_EIF)(HANDLE, DID *, const GUID *, DWORD, DIF *);
typedef BOOL (WINAPI *P_IFD)(HANDLE, DIF *, void *, DWORD, DWORD *, DID *);
typedef BOOL (WINAPI *P_RP)(HANDLE, DID *, DWORD, DWORD *, BYTE *, DWORD, DWORD *);
typedef BOOL (WINAPI *P_IID)(HANDLE, DID *, LPSTR, DWORD, DWORD *);
typedef BOOL (WINAPI *P_DEL)(HANDLE);
typedef DWORD (WINAPI *P_REL)(DWORD *, DWORD, ULONG);
typedef DWORD (WINAPI *P_CID)(DWORD, LPSTR, ULONG, ULONG);
typedef DWORD (WINAPI *P_STA)(ULONG *, ULONG *, DWORD, ULONG);
typedef DWORD (WINAPI *P_LSZ)(ULONG *, LPCSTR, ULONG);
typedef DWORD (WINAPI *P_LST)(LPCSTR, char *, ULONG, ULONG);
typedef DWORD (WINAPI *P_LOC)(DWORD *, LPSTR, ULONG);
static P_GCD p_gcd; static P_EDI p_edi; static P_EIF p_eif; static P_IFD p_ifd; static P_RP p_rp; static P_IID p_iid; static P_DEL p_del;
static P_REL p_par, p_chi, p_sib; static P_CID p_cid; static P_STA p_sta; static P_LSZ p_lsz; static P_LST p_lst; static P_LOC p_loc;

static const struct { const char *n; GUID g; } IFS[] = {
    { "DISK",       { 0x53f56307, 0xb6bf, 0x11d0, { 0x94, 0xf2, 0x00, 0xa0, 0xc9, 0x1e, 0xfb, 0x8b } } },
    { "CDROM",      { 0x53f56308, 0xb6bf, 0x11d0, { 0x94, 0xf2, 0x00, 0xa0, 0xc9, 0x1e, 0xfb, 0x8b } } },
    { "PARTITION",  { 0x53f5630a, 0xb6bf, 0x11d0, { 0x94, 0xf2, 0x00, 0xa0, 0xc9, 0x1e, 0xfb, 0x8b } } },
    { "VOLUME",     { 0x53f5630d, 0xb6bf, 0x11d0, { 0x94, 0xf2, 0x00, 0xa0, 0xc9, 0x1e, 0xfb, 0x8b } } },
    { "FLOPPY",     { 0x53f56311, 0xb6bf, 0x11d0, { 0x94, 0xf2, 0x00, 0xa0, 0xc9, 0x1e, 0xfb, 0x8b } } },
    { "STORAGEPORT",{ 0x2accfe60, 0xc130, 0x11d2, { 0xb0, 0x82, 0x00, 0xa0, 0xc9, 0x1e, 0xfb, 0x8b } } },
    { "USB_DEVICE", { 0xa5dcbf10, 0x6530, 0x11d2, { 0x90, 0x1f, 0x00, 0xc0, 0x4f, 0xb9, 0x51, 0xed } } },
    { "USB_HUB",    { 0xf18a0e88, 0xc30c, 0x11d0, { 0x88, 0x15, 0x00, 0xa0, 0xc9, 0x06, 0xbe, 0xd8 } } },
    { "USB_HC",     { 0x3abf6f2d, 0x71c4, 0x462a, { 0x8a, 0x92, 0x1e, 0x68, 0x61, 0xe6, 0xaf, 0x27 } } }
};
static const struct { const char *n; GUID g; } CLS[] = {
    { "DiskDrive",  { 0x4d36e967, 0xe325, 0x11ce, { 0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18 } } },
    { "CDROM",      { 0x4d36e965, 0xe325, 0x11ce, { 0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18 } } },
    { "FloppyDisk", { 0x4d36e980, 0xe325, 0x11ce, { 0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18 } } },
    { "Volume",     { 0x71a27cdd, 0x812a, 0x11d0, { 0xbe, 0xc7, 0x08, 0x00, 0x2b, 0xe2, 0x09, 0x2f } } },
    { "USB",        { 0x36fc9e60, 0xc465, 0x11cf, { 0x80, 0x56, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00 } } },
    { "hdc",        { 0x4d36e96a, 0xe325, 0x11ce, { 0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18 } } },
    { "SCSIAdapter",{ 0x4d36e97b, 0xe325, 0x11ce, { 0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18 } } }
};
#define N(a) ((int)(sizeof (a) / sizeof (a)[0]))
#define SHARE_RW (FILE_SHARE_READ | FILE_SHARE_WRITE)

/* text for the file: a list's zeros as " | ", what is no letter as a dot */
static const char *txt(const char *b, int n, int list)
{
    static char t[4][1500]; static int k; char *o = t[k = (k + 1) & 3]; int i, j = 0;
    for (i = 0; i < n && j < 1490; i++) {
        BYTE c = (BYTE)b[i];
        if (!c) { if (!list || i + 1 >= n || !b[i + 1]) break; memcpy(o + j, " | ", 3); j += 3; continue; }
        o[j++] = (char)(c < 32 ? '.' : c);
    }
    o[j] = 0;
    return o;
}
static void hex(const char *what, const BYTE *b, int n) { int i; fprintf(out, "%s", what); for (i = 0; i < n; i++) fprintf(out, " %02X", b[i]); fprintf(out, "\n"); }
static const char *guid(const GUID *g)
{
    static char t[40]; const BYTE *b = g->Data4;
    sprintf(t, "{%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}", (unsigned long)g->Data1, g->Data2, g->Data3, b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7]);
    return t;
}
static const char *big(const void *p)                                                   /* a 64-bit number in decimal, for a run time without %I64 */
{
    static char t[4][24]; static int k; char *o = t[k = (k + 1) & 3] + 23; ULONGLONG v; int neg;
    memcpy(&v, p, 8); neg = (LONGLONG)v < 0; if (neg) v = 0 - v;
    *o = 0; do { *--o = (char)('0' + (int)(v % 10)); v /= 10; } while (v);
    if (neg) *--o = '-';
    return o;
}
static BOOL ask(HANDLE h, DWORD code, const void *in, DWORD ni, void *o, DWORD no, DWORD *got)
{ *got = 0; SetLastError(0); return DeviceIoControl(h, code, (LPVOID)in, ni, o, no, got, NULL); }

/* ---- SETUPAPI, CFGMGR32 ---------------------------------------------------------- */
static void devid(const char *what, DWORD dn)
{
    char id[400]; DWORD r; ULONG st = 0, pr = 0;
    id[0] = 0; r = p_cid ? p_cid(dn, id, sizeof id, 0) : 999;
    fprintf(out, "%s%s", what, r ? "(no id)" : id);
    if (p_sta && !(r = p_sta(&st, &pr, dn, 0))) fprintf(out, "  [status %08lX problem %lu]", st, pr);
    fprintf(out, "\n");
}
static void device(HANDLE s, DID *d)
{
    static const char *const NM[0x26] = { "DEVICEDESC", "HARDWAREID", "COMPATIBLEIDS", "UNUSED0", "SERVICE", "UNUSED1", "UNUSED2", "CLASS", "CLASSGUID", "DRIVER", "CONFIGFLAGS", "MFG",
        "FRIENDLYNAME", "LOCATION_INFORMATION", "PDO_NAME", "CAPABILITIES", "UI_NUMBER", "UPPERFILTERS", "LOWERFILTERS", "BUSTYPEGUID", "LEGACYBUSTYPE", "BUSNUMBER", "ENUMERATOR_NAME",
        "SECURITY", "SECURITY_SDS", "DEVTYPE", "EXCLUSIVE", "CHARACTERISTICS", "ADDRESS", "UI_NUMBER_DESC_FORMAT", "DEVICE_POWER_DATA", "REMOVAL_POLICY", "REMOVAL_POLICY_HW", "REMOVAL_POLICY_OVERRIDE", "INSTALL_STATE", "LOCATION_PATHS", "BASE_CONTAINERID" };
    BYTE b[2048]; DWORD t, n, p, dn; char id[400]; int k;
    id[0] = 0; if (p_iid && !p_iid(s, d, id, sizeof id, &n)) sprintf(id, "(SetupDiGetDeviceInstanceId: error %lu)", GetLastError());
    fprintf(out, "    device %s  class %s\n", id, guid(&d->cls));
    if (p_rp) for (p = 0; p < 0x25; p++) {
        t = n = 0; memset(b, 0, sizeof b); SetLastError(0);
        if (!p_rp(s, d, p, &t, b, sizeof b, &n)) { if (GetLastError() != ERROR_INVALID_DATA) fprintf(out, "      %-22s error %08lX\n", NM[p], GetLastError()); continue; }
        if (t == REG_SZ || t == REG_MULTI_SZ || t == REG_EXPAND_SZ) fprintf(out, "      %-22s %s\n", NM[p], txt((char *)b, (int)n, t == REG_MULTI_SZ));
        else if (t == REG_DWORD) fprintf(out, "      %-22s %08lX\n", NM[p], *(DWORD *)b);
        else fprintf(out, "      %-22s type %lu, %lu bytes %s\n", NM[p], t, n, n == 16 ? guid((GUID *)b) : "");
    }
    dn = d->dn;
    for (k = 0; k < 8 && p_par && !p_par(&dn, dn, 0); k++) devid("      parent ", dn);
    if (p_chi && !p_chi(&dn, d->dn, 0)) for (k = 0; k < 20; k++) { devid("      child  ", dn); if (!p_sib || p_sib(&dn, dn, 0)) break; }
}
static int paths(const GUID *g, char (*o)[260], int max)                                  /* the paths of an interface class */
{
    HANDLE s; DIF f; DWORD k, n; union { DWORD cb; char b[600]; } det; int c = 0;
    if (!p_gcd || !p_eif || !p_ifd) return 0;
    s = p_gcd(g, NULL, NULL, 0x12); if (s == INVALID_HANDLE_VALUE) return 0;
    for (k = 0; c < max; k++) {
        f.cb = sizeof f; if (!p_eif(s, NULL, g, k, &f)) break;
        det.cb = sizeof(void *) == 8 ? 8 : 5; if (p_ifd(s, &f, &det, sizeof det, &n, NULL)) { det.b[4 + 259] = 0; lstrcpyA(o[c++], det.b + 4); }
    }
    p_del(s);
    return c;
}
static void t_setup(void)
{
    static const char *const SV[] = { "USBSTOR", "UASPSTOR", "disk", "usbhub", "cdrom", "usbccgp" }, *const EN[] = { "USB", "USBSTOR", "STORAGE", "PCI" }; int i, j; HANDLE s; DID d, d2; DIF f; DWORD k, m, n, r, e; union { DWORD cb; char b[600]; } det;
    for (i = 0; i < N(IFS); i++) {
        s = p_gcd ? p_gcd(&IFS[i].g, NULL, NULL, 0x12) : INVALID_HANDLE_VALUE;            /* DIGCF_PRESENT | DIGCF_DEVICEINTERFACE */
        fprintf(out, "\n== interfaces %s: %s", IFS[i].n, s == INVALID_HANDLE_VALUE ? "no list" : "list"); if (s == INVALID_HANDLE_VALUE) { fprintf(out, ", error %08lX\n", GetLastError()); continue; }
        fprintf(out, "\n");
        for (k = 0; k < 64; k++) {
            d.cb = sizeof d; SetLastError(0);
            if (!p_edi(s, k, &d)) { fprintf(out, "  devices: %lu, then error %lu\n", k, GetLastError()); break; }
            fprintf(out, "  %lu:\n", k);
            for (m = 0; p_eif; m++) {
                f.cb = sizeof f; if (!p_eif(s, &d, &IFS[i].g, m, &f)) { e = GetLastError(); if (!m || e != ERROR_NO_MORE_ITEMS) fprintf(out, "    no interface %lu: error %lu\n", m, e); break; }
                n = 0; r = p_ifd(s, &f, NULL, 0, &n, NULL); e = GetLastError(); if (r || e != ERROR_INSUFFICIENT_BUFFER) fprintf(out, "    detail (size only): %lu, error %lu\n", r, e);
                det.cb = sizeof(void *) == 8 ? 8 : 5; d2.cb = sizeof d2; d2.dn = 0;
                if (!p_ifd(s, &f, &det, sizeof det, &n, &d2)) { fprintf(out, "    detail: error %lu\n", GetLastError()); continue; }
                fprintf(out, "    path %s  flags %lu%s\n", det.b + 4, f.fl, d2.dn == d.dn ? "" : "  (ANOTHER DEVICE)");
                { HANDLE h = CreateFileA(det.b + 4, 0, SHARE_RW, NULL, OPEN_EXISTING, 0, NULL); e = GetLastError();
                  if (h == INVALID_HANDLE_VALUE) fprintf(out, "    open (no access): error %lu\n", e); else { BYTE b[64]; if (ask(h, 0x002D1080UL, NULL, 0, b, sizeof b, &n)) fprintf(out, "    open: device type %lu number %lu partition %ld\n", ((DWORD *)b)[0], ((DWORD *)b)[1], ((LONG *)b)[2]); else fprintf(out, "    open; device number: error %lu\n", GetLastError()); CloseHandle(h); } }
            }
            device(s, &d);
        }
        p_del(s);
    }
    for (i = 0; i < N(CLS); i++) {
        s = p_gcd ? p_gcd(&CLS[i].g, NULL, NULL, 0x02) : INVALID_HANDLE_VALUE;
        fprintf(out, "\n== class %s: ", CLS[i].n); if (s == INVALID_HANDLE_VALUE) { fprintf(out, "no list, error %08lX\n", GetLastError()); continue; }
        fprintf(out, "\n");
        for (k = 0; k < 64; k++) { char id[400]; d.cb = sizeof d; if (!p_edi(s, k, &d)) break; id[0] = 0; if (p_iid) p_iid(s, &d, id, sizeof id, &n); fprintf(out, "  %s\n", id); }
        p_del(s);
    }
    for (j = 0; j < 2; j++) for (i = 0; i < (j ? N(EN) : N(SV)); i++) {
        const char *w = j ? EN[i] : SV[i]; ULONG fl = j ? 0x101 : 0x102, len = 0; char *b;        /* CM_GETIDLIST_FILTER_ENUMERATOR / _SERVICE, _PRESENT */
        if (!p_lsz || !p_lst) break;
        r = p_lsz(&len, w, fl); fprintf(out, "\n== ids %s %s: size %lu, length %lu", j ? "of enumerator" : "of service", w, r, len);
        if (r || !len) { fprintf(out, "\n"); continue; }
        b = (char *)calloc(1, len + 8); r = p_lst(w, b, len, fl); fprintf(out, ", list %lu: %s\n", r, txt(b, (int)len, 1)); free(b);
    }
}

/* ---- whole disks ------------------------------------------------------------------ */
static const char *str(const BYTE *b, DWORD off, DWORD n) { return off && off < n ? txt((const char *)b + off, (int)(n - off), 0) : "(none)"; }
static void part(const BYTE *p)                                                           /* PARTITION_INFORMATION_EX */
{
    fprintf(out, "    style %lu start %s length %s number %lu rewrite %u", *(DWORD *)p, big(p + 8), big(p + 16), *(DWORD *)(p + 24), p[28]);
    if (*(DWORD *)p == 0) fprintf(out, " type %02X boot %u recognized %u hidden %lu\n", p[32], p[33], p[34], *(DWORD *)(p + 36));
    else fprintf(out, " type %s\n", guid((GUID *)(p + 32)));
}
static void t_disk(void)
{
    static const struct { DWORD c; const char *n; } CK[] = { { 0x002D4800UL, "STORAGE_CHECK_VERIFY" }, { 0x002D0800UL, "STORAGE_CHECK_VERIFY2" }, { 0x00074800UL, "DISK_CHECK_VERIFY" }, { 0x00070024UL, "DISK_IS_WRITABLE" },
        { 0x00070140UL, "DISK_UPDATE_PROPERTIES" } }; int d, i; BYTE b[4096]; DWORD n, q[8];
    for (d = 0; d < 12; d++) {
        char nm[40]; HANDLE h, h0; DWORD e, e0;
        sprintf(nm, "\\\\.\\PhysicalDrive%d", d);
        h0 = CreateFileA(nm, 0, SHARE_RW, NULL, OPEN_EXISTING, 0, NULL); e0 = GetLastError();
        h = CreateFileA(nm, GENERIC_READ, SHARE_RW, NULL, OPEN_EXISTING, 0, NULL); e = GetLastError();
        fprintf(out, "\n== %s: without access %s, read %s\n", nm, h0 == INVALID_HANDLE_VALUE ? "no" : "yes", h == INVALID_HANDLE_VALUE ? "no" : "yes");
        if (h0 == INVALID_HANDLE_VALUE && h == INVALID_HANDLE_VALUE) { fprintf(out, "  errors %lu, %lu\n", e0, e); if (e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND) { if (d > 7) break; } continue; }
        if (h == INVALID_HANDLE_VALUE) { fprintf(out, "  read: error %lu\n", e); h = h0; h0 = INVALID_HANDLE_VALUE; }
        if (ask(h, 0x002D1080UL, NULL, 0, b, 12, &n)) fprintf(out, "  STORAGE_GET_DEVICE_NUMBER    type %lu number %lu partition %ld\n", ((DWORD *)b)[0], ((DWORD *)b)[1], ((LONG *)b)[2]); else fprintf(out, "  STORAGE_GET_DEVICE_NUMBER    error %lu\n", GetLastError());
        if (ask(h, 0x00560000UL, NULL, 0, b, 512, &n)) fprintf(out, "  VOLUME_DISK_EXTENTS          %lu: disk %lu start %s length %s\n", *(DWORD *)b, *(DWORD *)(b + 8), big(b + 16), big(b + 24)); else fprintf(out, "  VOLUME_DISK_EXTENTS          error %lu\n", GetLastError());
        if (h0 != INVALID_HANDLE_VALUE) fprintf(out, "  (a handle without access)    device number %d, geometry_ex %d", ask(h0, 0x002D1080UL, NULL, 0, b, 12, &n), ask(h0, 0x000700A0UL, NULL, 0, b, 256, &n)), fprintf(out, " (error %lu)\n", GetLastError());
        if (ask(h, 0x00070000UL, NULL, 0, b, 24, &n)) fprintf(out, "  DISK_GET_DRIVE_GEOMETRY      cylinders %s media %lu heads %lu sectors %lu bytes %lu\n", big(b), *(DWORD *)(b + 8), *(DWORD *)(b + 12), *(DWORD *)(b + 16), *(DWORD *)(b + 20)); else fprintf(out, "  DISK_GET_DRIVE_GEOMETRY      error %lu\n", GetLastError());
        if (ask(h, 0x000700A0UL, NULL, 0, b, 256, &n)) fprintf(out, "  DISK_GET_DRIVE_GEOMETRY_EX   media %lu size %s (%lu bytes)\n", *(DWORD *)(b + 8), big(b + 24), n); else fprintf(out, "  DISK_GET_DRIVE_GEOMETRY_EX   error %lu\n", GetLastError());
        if (ask(h, 0x0007405CUL, NULL, 0, b, 8, &n)) fprintf(out, "  DISK_GET_LENGTH_INFO         %s\n", big(b)); else fprintf(out, "  DISK_GET_LENGTH_INFO         error %lu\n", GetLastError());
        if (ask(h, 0x002D0C14UL, NULL, 0, b, 8, &n)) fprintf(out, "  STORAGE_GET_HOTPLUG_INFO     media removable %u media hotplug %u device hotplug %u write cache %u\n", b[4], b[5], b[6], b[7]); else fprintf(out, "  STORAGE_GET_HOTPLUG_INFO     error %lu\n", GetLastError());
        if (ask(h, 0x002D0C04UL, NULL, 0, b, 2048, &n)) {
            fprintf(out, "  STORAGE_GET_MEDIA_TYPES_EX   device type %lu, %lu media:", *(DWORD *)b, *(DWORD *)(b + 4));
            for (i = 0; i < (int)*(DWORD *)(b + 4) && i < 8; i++) fprintf(out, " [type %lu characteristics %08lX bytes %lu]", *(DWORD *)(b + 8 + 32 * i + 8 + 12 - 0), *(DWORD *)(b + 8 + 32 * i + 28), *(DWORD *)(b + 8 + 32 * i + 16)); fprintf(out, "\n");
        } else fprintf(out, "  STORAGE_GET_MEDIA_TYPES_EX   error %lu\n", GetLastError());
        for (i = 0; i < 9; i++) {                                                           /* STORAGE_PROPERTY_ID: device, adapter, id, write cache, miniport, alignment, seek penalty, TRIM */
            static const DWORD PID[9] = { 0, 1, 2, 3, 5, 6, 7, 8, 50 };
            memset(q, 0, sizeof q); q[0] = PID[i]; memset(b, 0, 1024);
            if (!ask(h, 0x002D1400UL, q, i == 8 ? 32 : 12, b, 1024, &n)) { fprintf(out, "  STORAGE_QUERY_PROPERTY %-2lu     error %lu\n", PID[i], GetLastError()); continue; }
            if (PID[i] == 0) {
                fprintf(out, "  STORAGE_QUERY_PROPERTY 0     bus %lu type %u removable %u queueing %u vendor '%s' product '%s' revision '%s' serial '%s' (%lu of %lu bytes)\n", *(DWORD *)(b + 28), b[8], b[10], b[11],
                        str(b, *(DWORD *)(b + 12), n), str(b, *(DWORD *)(b + 16), n), str(b, *(DWORD *)(b + 20), n), str(b, *(DWORD *)(b + 24), n), n, *(DWORD *)(b + 4));
                memset(b, 0, 1024); if (ask(h, 0x002D1400UL, q, 12, b, 8, &n)) fprintf(out, "    header only: version %lu size %lu (%lu bytes)\n", *(DWORD *)b, *(DWORD *)(b + 4), n);
            } else if (PID[i] == 1) fprintf(out, "  STORAGE_QUERY_PROPERTY 1     adapter: max transfer %lu pages %lu align %lu bus %u version %u.%u\n", *(DWORD *)(b + 8), *(DWORD *)(b + 12), *(DWORD *)(b + 16), b[24], *(WORD *)(b + 26), *(WORD *)(b + 28));
            else { fprintf(out, "  STORAGE_QUERY_PROPERTY %-2lu     %lu bytes", PID[i], n); hex(":", b, n > 32 ? 32 : (int)n); }
        }
        if (ask(h, 0x0007400CUL, NULL, 0, b, 4096, &n)) fprintf(out, "  DISK_GET_DRIVE_LAYOUT        %lu entries, signature %08lX\n", *(DWORD *)b, *(DWORD *)(b + 4)); else fprintf(out, "  DISK_GET_DRIVE_LAYOUT        error %lu\n", GetLastError());
        if (ask(h, 0x00070050UL, NULL, 0, b, 4096, &n)) {
            fprintf(out, "  DISK_GET_DRIVE_LAYOUT_EX     style %lu, %lu entries, signature %08lX (%lu bytes)\n", *(DWORD *)b, *(DWORD *)(b + 4), *(DWORD *)(b + 8), n);
            for (i = 0; i < (int)*(DWORD *)(b + 4) && 48 + 144 * (i + 1) <= (int)n; i++) if (b[48 + 144 * i + 32] || *(DWORD *)b) part(b + 48 + 144 * i);
        } else fprintf(out, "  DISK_GET_DRIVE_LAYOUT_EX     error %lu\n", GetLastError());
        if (ask(h, 0x00070048UL, NULL, 0, b, 144, &n)) { fprintf(out, "  DISK_GET_PARTITION_INFO_EX\n"); part(b); } else fprintf(out, "  DISK_GET_PARTITION_INFO_EX   error %lu\n", GetLastError());
        if (ask(h, 0x00041018UL, NULL, 0, b, 8, &n)) fprintf(out, "  SCSI_GET_ADDRESS             port %u bus %u target %u unit %u\n", b[4], b[5], b[6], b[7]); else fprintf(out, "  SCSI_GET_ADDRESS             error %lu\n", GetLastError());
        for (i = 0; i < N(CK); i++) if (ask(h, CK[i].c, NULL, 0, NULL, 0, &n)) fprintf(out, "  %-28s yes\n", CK[i].n); else fprintf(out, "  %-28s error %lu\n", CK[i].n, GetLastError());
        n = 0; if (ReadFile(h, b, 512, &n, NULL)) { fprintf(out, "  sector 0: %lu bytes,", n); hex(" signature, mark:", b + 440, 4); } else fprintf(out, "  sector 0: error %lu\n", GetLastError());
        CloseHandle(h); if (h0 != INVALID_HANDLE_VALUE) CloseHandle(h0);
    }
}

/* ---- volumes ------------------------------------------------------------------------ */
typedef HANDLE (WINAPI *P_FFV)(LPSTR, DWORD); typedef BOOL (WINAPI *P_FNV)(HANDLE, LPSTR, DWORD); typedef BOOL (WINAPI *P_VPN)(LPCSTR, LPSTR, DWORD, DWORD *);
typedef BOOL (WINAPI *P_VNM)(LPCSTR, LPSTR, DWORD); typedef BOOL (WINAPI *P_DFE)(LPCSTR, ULARGE_INTEGER *, ULARGE_INTEGER *, ULARGE_INTEGER *);
typedef LONG (WINAPI *P_QVI)(HANDLE, void *, void *, ULONG, int);
static void volume(const char *root, const char *dev)
{
    char lab[64], fs[32], t[400]; DWORD ser = 0, mx = 0, fl = 0, n; HANDLE h; BYTE b[512]; UINT ty = GetDriveTypeA(root); static const char *const TY[7] = { "unknown", "no root", "removable", "fixed", "remote", "cdrom", "ramdisk" };
    HMODULE k = GetModuleHandleA("KERNEL32.DLL"), nt = GetModuleHandleA("NTDLL.DLL"); P_DFE dfe = (P_DFE)GetProcAddress(k, "GetDiskFreeSpaceExA"); P_QVI qvi = nt ? (P_QVI)GetProcAddress(nt, "NtQueryVolumeInformationFile") : NULL; ULARGE_INTEGER a, c, f;
    fprintf(out, "  type %s", ty < 7 ? TY[ty] : "?");
    if (dev[4] != 0 && QueryDosDeviceA(dev + 4, t, sizeof t)) fprintf(out, "  device %s\n", t); else fprintf(out, "  device: error %lu\n", GetLastError());
    lab[0] = fs[0] = 0; SetLastError(0);
    if (GetVolumeInformationA(root, lab, sizeof lab, &ser, &mx, &fl, fs, sizeof fs)) fprintf(out, "  label '%s' serial %08lX names %lu flags %08lX file system %s\n", lab, ser, mx, fl, fs); else fprintf(out, "  volume information: error %lu\n", GetLastError());
    if (dfe && dfe(root, &a, &c, &f)) fprintf(out, "  size %s free %s\n", big(&c), big(&f)); else fprintf(out, "  free space: error %lu\n", GetLastError());
    h = CreateFileA(dev, GENERIC_READ, SHARE_RW, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) { fprintf(out, "  open for reading: error %lu\n", GetLastError()); h = CreateFileA(dev, 0, SHARE_RW, NULL, OPEN_EXISTING, 0, NULL); if (h == INVALID_HANDLE_VALUE) { fprintf(out, "  open: error %lu\n", GetLastError()); return; } }
    if (ask(h, 0x002D1080UL, NULL, 0, b, 12, &n)) fprintf(out, "  STORAGE_GET_DEVICE_NUMBER    type %lu number %lu partition %ld\n", ((DWORD *)b)[0], ((DWORD *)b)[1], ((LONG *)b)[2]); else fprintf(out, "  STORAGE_GET_DEVICE_NUMBER    error %lu\n", GetLastError());
    if (ask(h, 0x00560000UL, NULL, 0, b, 512, &n)) fprintf(out, "  VOLUME_DISK_EXTENTS          %lu: disk %lu start %s length %s\n", *(DWORD *)b, *(DWORD *)(b + 8), big(b + 16), big(b + 24)); else fprintf(out, "  VOLUME_DISK_EXTENTS          error %lu\n", GetLastError());
    if (ask(h, 0x00070048UL, NULL, 0, b, 144, &n)) { fprintf(out, "  DISK_GET_PARTITION_INFO_EX\n"); part(b); } else fprintf(out, "  DISK_GET_PARTITION_INFO_EX   error %lu\n", GetLastError());
    if (ask(h, 0x000700A0UL, NULL, 0, b, 256, &n)) fprintf(out, "  DISK_GET_DRIVE_GEOMETRY_EX   media %lu size %s\n", *(DWORD *)(b + 8), big(b + 24)); else fprintf(out, "  DISK_GET_DRIVE_GEOMETRY_EX   error %lu\n", GetLastError());
    { DWORD q[3]; q[0] = q[1] = q[2] = 0; memset(b, 0, sizeof b); if (ask(h, 0x002D1400UL, q, 12, b, 512, &n)) fprintf(out, "  STORAGE_QUERY_PROPERTY 0     bus %lu removable %u vendor '%s' product '%s'\n", *(DWORD *)(b + 28), b[10], str(b, *(DWORD *)(b + 12), n), str(b, *(DWORD *)(b + 16), n)); else fprintf(out, "  STORAGE_QUERY_PROPERTY 0     error %lu\n", GetLastError()); }
    { DWORD io[2], di[2]; LONG st; if (qvi) { st = qvi(h, io, di, 8, 4); fprintf(out, "  FileFsDeviceInformation      status %08lX type %lu characteristics %08lX\n", st, di[0], di[1]); } }
    if (ask(h, 0x00090060UL, NULL, 0, b, 128, &n)) fprintf(out, "  FSCTL_GET_NTFS_VOLUME_DATA?  %lu bytes\n", n);
    if (ask(h, 0x00090028UL, NULL, 0, NULL, 0, &n)) fprintf(out, "  FSCTL_IS_VOLUME_MOUNTED      yes\n"); else fprintf(out, "  FSCTL_IS_VOLUME_MOUNTED      error %lu\n", GetLastError());
    n = 0; if (ReadFile(h, b, 512, &n, NULL)) { fprintf(out, "  sector 0: %lu bytes, '%s'\n", n, txt((char *)b + 3, 8, 0)); } else fprintf(out, "  sector 0: error %lu\n", GetLastError());
    CloseHandle(h);
}
static void t_vol(void)
{
    HMODULE k = GetModuleHandleA("KERNEL32.DLL"); P_FFV ff = (P_FFV)GetProcAddress(k, "FindFirstVolumeA"); P_FNV fn = (P_FNV)GetProcAddress(k, "FindNextVolumeA"); P_DEL fc = (P_DEL)GetProcAddress(k, "FindVolumeClose");
    P_VPN pn = (P_VPN)GetProcAddress(k, "GetVolumePathNamesForVolumeNameA"); P_VNM vn = (P_VNM)GetProcAddress(k, "GetVolumeNameForVolumeMountPointA"); char v[200], t[400], d[200], ls[120], *p; HANDLE h; DWORD n; int i;
    fprintf(out, "\n== volumes by name\n");
    if (!ff || !fn || !fc) fprintf(out, "FindFirstVolume: not here\n");
    else if ((h = ff(v, sizeof v)) == INVALID_HANDLE_VALUE) fprintf(out, "FindFirstVolume: error %lu\n", GetLastError());
    else {
        for (i = 0; i < 40; i++) {
            fprintf(out, "%s", v); n = 0;
            if (pn && pn(v, t, sizeof t, &n)) fprintf(out, "  on %s\n", txt(t, (int)n, 1)); else fprintf(out, "  path names: error %lu\n", GetLastError());
            lstrcpyA(d, v); d[lstrlenA(d) - 1] = 0; volume(v, d);
            if (!fn(h, v, sizeof v)) { fprintf(out, "FindNextVolume: error %lu\n", GetLastError()); break; }
        }
        fc(h);
    }
    memset(ls, 0, sizeof ls); n = GetLogicalDriveStringsA(sizeof ls - 1, ls); fprintf(out, "\n== drive letters: mask %08lX, strings %lu: %s\n", GetLogicalDrives(), n, txt(ls, (int)n, 1));
    for (p = ls; *p; p += lstrlenA(p) + 1) {
        fprintf(out, "%s", p); if (vn && vn(p, t, sizeof t)) fprintf(out, "  %s\n", t); else fprintf(out, "  volume name: error %lu\n", GetLastError());
        sprintf(d, "\\\\.\\%c:", p[0]); if (GetDriveTypeA(p) != DRIVE_REMOVABLE || p[0] > 'B') volume(p, d); else fprintf(out, "  (a floppy drive: not read)\n");
    }
}

/* ---- hubs ------------------------------------------------------------------------------- */
#define USBCTL(f) (0x00220000UL | ((DWORD)(f) << 2))
static void descr(HANDLE h, ULONG port, int type, int idx, int lang, const char *what)
{
    BYTE b[12 + 256]; DWORD n; memset(b, 0, sizeof b);
    *(ULONG *)b = port; b[4] = 0x80; b[5] = 6; *(WORD *)(b + 6) = (WORD)(type << 8 | idx); *(WORD *)(b + 8) = (WORD)lang; *(WORD *)(b + 10) = 255;
    if (!ask(h, USBCTL(260), b, sizeof b, b, sizeof b, &n)) { fprintf(out, "      %s: error %lu\n", what, GetLastError()); return; }
    if (type == 3 && idx) { char t[130]; int i, L = b[12] / 2 - 1; for (i = 0; i < L && i < 126; i++) t[i] = (char)b[14 + 2 * i]; t[i > 0 ? i : 0] = 0; fprintf(out, "      %s: '%s'\n", what, t); }
    else { fprintf(out, "      %s: %lu bytes", what, n); hex(":", b + 12, n > 12 + 40 ? 40 : (int)n - 12); }
}
static void t_hub(void)
{
    static const GUID *g; char p[8][260]; int c, i, j, nk; BYTE b[1024]; DWORD n, ports;
    static const char *const ST[] = { "no device", "connected", "failed enumeration", "failure", "overcurrent", "not enough power", "not enough bandwidth", "hub nested too deeply", "in legacy hub" };
    g = &IFS[7].g; c = paths(g, p, 8); fprintf(out, "\n== hubs: %d\n", c);
    for (i = 0; i < c; i++) {
        HANDLE h = CreateFileA(p[i], GENERIC_WRITE, FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        fprintf(out, "%s: %s", p[i], h == INVALID_HANDLE_VALUE ? "not opened" : "open"); if (h == INVALID_HANDLE_VALUE) { fprintf(out, ", error %lu\n", GetLastError()); continue; }
        fprintf(out, "\n"); memset(b, 0, sizeof b);
        if (!ask(h, USBCTL(258), b, 76, b, 76, &n)) { fprintf(out, "  USB_GET_NODE_INFORMATION: error %lu\n", GetLastError()); CloseHandle(h); continue; }
        ports = b[4 + 2]; fprintf(out, "  node type %lu ports %lu characteristics %04X bus powered %u\n", *(DWORD *)b, ports, *(WORD *)(b + 4 + 3), b[4 + 71]);
        for (j = 1; j <= (int)ports && j <= 16; j++) {
            memset(b, 0, sizeof b); *(DWORD *)b = (DWORD)j;
            if (!ask(h, USBCTL(274), b, 512, b, 512, &n)) { DWORD e = GetLastError(); memset(b, 0, sizeof b); *(DWORD *)b = (DWORD)j; fprintf(out, "  port %d: CONNECTION_INFORMATION_EX error %lu", j, e); if (!ask(h, USBCTL(259), b, 512, b, 512, &n)) { fprintf(out, ", CONNECTION_INFORMATION error %lu\n", GetLastError()); continue; } fprintf(out, "\n"); }
            nk = *(int *)(b + 4 + 18 + 5 + 4);                                                 /* ConnectionStatus */
            fprintf(out, "  port %d: status %d (%s)", j, nk, nk >= 0 && nk < 9 ? ST[nk] : "?");
            if (nk != 1) { fprintf(out, "\n"); continue; }
            fprintf(out, " VID %04X PID %04X USB %X.%02X version %04X class %02X/%02X/%02X configuration %u speed %u hub %u address %u pipes %lu (%lu bytes)\n", *(WORD *)(b + 12), *(WORD *)(b + 14), b[7], b[6], *(WORD *)(b + 16), b[8], b[9], b[10], b[22], b[23], b[24], *(WORD *)(b + 25), *(DWORD *)(b + 27), n);
            { BYTE s[3]; s[0] = b[18]; s[1] = b[19]; s[2] = b[20]; descr(h, (ULONG)j, 1, 0, 0, "device descriptor"); descr(h, (ULONG)j, 2, 0, 0, "configuration"); descr(h, (ULONG)j, 3, 0, 0, "languages");
              if (s[0]) descr(h, (ULONG)j, 3, s[0], 0x409, "manufacturer"); if (s[1]) descr(h, (ULONG)j, 3, s[1], 0x409, "product"); if (s[2]) descr(h, (ULONG)j, 3, s[2], 0x409, "serial number"); }
            memset(b, 0, sizeof b); *(DWORD *)b = (DWORD)j; if (ask(h, USBCTL(264), b, 512, b, 512, &n)) { char t[200]; int q; WCHAR *w = (WCHAR *)(b + 8); for (q = 0; w[q] && q < 190; q++) t[q] = (char)w[q]; t[q] = 0; fprintf(out, "      driver key %s\n", t); } else fprintf(out, "      driver key: error %lu\n", GetLastError());
            memset(b, 0, sizeof b); ((DWORD *)b)[0] = (DWORD)j; ((DWORD *)b)[1] = 16; ((DWORD *)b)[2] = 7; if (ask(h, USBCTL(279), b, 16, b, 16, &n)) fprintf(out, "      EX_V2: protocols %lX flags %lX\n", ((DWORD *)b)[2], ((DWORD *)b)[3]); else fprintf(out, "      EX_V2: error %lu\n", GetLastError());
        }
        CloseHandle(h);
    }
}

/* ---- SMART and pass-through ------------------------------------------------------------------ */
static void idstr(const char *what, const BYTE *id, int w, int n) { char t[64]; int i; for (i = 0; i < n; i++) t[i] = (char)id[(w * 2 + i) ^ 1]; t[n] = 0; fprintf(out, "%s '%s'", what, txt(t, n, 0)); }
static void attrs(const BYTE *s)
{ int i; fprintf(out, "      revision %u:", *(WORD *)s); for (i = 0; i < 30; i++) { const BYTE *a = s + 2 + 12 * i; if (a[0]) fprintf(out, " %02X=%u/%u:%02X%02X%02X%02X%02X%02X", a[0], a[3], a[4], a[10], a[9], a[8], a[7], a[6], a[5]); } fprintf(out, "\n"); }
static void t_smart(void)
{
    int d, i; BYTE b[2048]; DWORD n;
    for (d = 0; d < 8; d++) {
        char nm[40]; HANDLE h; sprintf(nm, "\\\\.\\PhysicalDrive%d", d);
        h = CreateFileA(nm, GENERIC_READ | GENERIC_WRITE, SHARE_RW, NULL, OPEN_EXISTING, 0, NULL); if (h == INVALID_HANDLE_VALUE) continue;
        fprintf(out, "\n== %s\n", nm); memset(b, 0, sizeof b);
        if (ask(h, 0x00074080UL, NULL, 0, b, 24, &n)) fprintf(out, "  SMART_GET_VERSION            %u.%u map %02X capabilities %08lX (%lu bytes)\n", b[0], b[1], b[3], *(DWORD *)(b + 4), n); else fprintf(out, "  SMART_GET_VERSION            error %lu\n", GetLastError());
        for (i = 0; i < 3; i++) {                                                               /* SENDCMDINPARAMS: IDENTIFY, SMART READ DATA, READ THRESHOLDS */
            BYTE in[33]; memset(in, 0, sizeof in); *(DWORD *)in = 512; in[4] = (BYTE)(i == 0 ? 0 : i == 1 ? 0xD0 : 0xD1); in[5] = 1; in[6] = 1; if (i) { in[7] = 0x4F; in[8] = 0xC2; } in[9] = (BYTE)(0xA0 | (d & 1) << 4); in[10] = (BYTE)(i ? 0xB0 : 0xEC); in[12] = (BYTE)d;
            memset(b, 0, sizeof b);
            if (!ask(h, 0x0007C088UL, in, 32, b, 16 + 512, &n)) { fprintf(out, "  SMART_RCV_DRIVE_DATA %d       error %lu\n", i, GetLastError()); continue; }
            fprintf(out, "  SMART_RCV_DRIVE_DATA %d       %lu bytes, driver error %u ide error %u", i, n, b[4], b[5]); if (!i) { idstr(" model", b + 16, 27, 40); idstr(" serial", b + 16, 10, 20); idstr(" firmware", b + 16, 23, 8); fprintf(out, "\n"); } else { fprintf(out, "\n"); if (i == 1) attrs(b + 16); }
        }
        for (i = 0; i < 2; i++) {                                                               /* ATA_PASS_THROUGH_EX: IDENTIFY, SMART READ DATA */
            memset(b, 0, sizeof b); *(WORD *)b = 40; *(WORD *)(b + 2) = 3; *(DWORD *)(b + 8) = 512; *(DWORD *)(b + 12) = 10; *(DWORD *)(b + 20) = 40; b[32] = (BYTE)(i ? 0xD0 : 0); b[33] = 1; b[34] = (BYTE)(i ? 1 : 0); b[35] = (BYTE)(i ? 0x4F : 0); b[36] = (BYTE)(i ? 0xC2 : 0); b[37] = 0xA0; b[38] = (BYTE)(i ? 0xB0 : 0xEC);
            if (!ask(h, 0x0004D02CUL, b, 40 + 512, b, 40 + 512, &n)) { fprintf(out, "  ATA_PASS_THROUGH %d           error %lu\n", i, GetLastError()); continue; }
            fprintf(out, "  ATA_PASS_THROUGH %d           %lu bytes, status %02X error %02X", i, n, b[38], b[32]); if (!i) { idstr(" model", b + 40, 27, 40); fprintf(out, "\n"); } else { fprintf(out, "\n"); attrs(b + 40); }
        }
        for (i = 0; i < 3; i++) {                                                               /* SCSI_PASS_THROUGH: INQUIRY, INQUIRY page 80h, READ CAPACITY */
            memset(b, 0, sizeof b); *(WORD *)b = 44; b[6] = (BYTE)(i == 2 ? 10 : 6); b[7] = 24; b[8] = 1; *(DWORD *)(b + 12) = i == 2 ? 8 : i ? 64 : 36; *(DWORD *)(b + 16) = 5; *(DWORD *)(b + 20) = 80; *(DWORD *)(b + 24) = 48;
            if (i < 2) { b[28] = 0x12; b[29] = (BYTE)(i ? 1 : 0); b[30] = (BYTE)(i ? 0x80 : 0); b[32] = (BYTE)(i ? 64 : 36); } else b[28] = 0x25;
            if (!ask(h, 0x0004D004UL, b, 80 + 64, b, 80 + 64, &n)) { fprintf(out, "  SCSI_PASS_THROUGH %d          error %lu\n", i, GetLastError()); continue; }
            fprintf(out, "  SCSI_PASS_THROUGH %d          %lu bytes, scsi status %02X, data %lu:", i, n, b[2], *(DWORD *)(b + 12)); if (i == 0) fprintf(out, " type %02X removable %02X '%s'\n", b[80], b[81], txt((char *)b + 88, 28, 0)); else if (i == 1) fprintf(out, " '%s'\n", txt((char *)b + 84, b[83] > 60 ? 60 : b[83], 0)); else hex("", b + 80, 8);
        }
        CloseHandle(h);
    }
}

/* ---- arrivals and removals -------------------------------------------------------------------- */
static LRESULT CALLBACK watched(HWND w, UINT m, WPARAM a, LPARAM l)
{
    if (m == WM_COPYDATA || m == 0x0219 /* WM_DEVICECHANGE */) {
        const DWORD *d = (const DWORD *)l; SYSTEMTIME t; GetLocalTime(&t); fprintf(out, "%02u:%02u:%02u  WM_DEVICECHANGE %04X", t.wHour, t.wMinute, t.wSecond, (unsigned)a);
        if ((a & 0x8000) && l) { fprintf(out, " size %lu device type %lu", d[0], d[1]); if (d[1] == 2) fprintf(out, " units %08lX flags %04X", d[3], *(WORD *)(d + 4)); else if (d[1] == 5) fprintf(out, " class %s name %s", guid((GUID *)(d + 3)), (char *)(d + 7)); }
        fprintf(out, "  (drives %08lX)\n", GetLogicalDrives()); fflush(out);
        return TRUE;
    }
    if (m == WM_TIMER) { PostQuitMessage(0); return 0; }
    return DefWindowProcA(w, m, a, l);
}
static void t_watch(int secs)
{
    typedef HANDLE (WINAPI *P_RDN)(HANDLE, void *, DWORD); P_RDN rd = (P_RDN)GetProcAddress(GetModuleHandleA("USER32.DLL"), "RegisterDeviceNotificationA"); WNDCLASSA c; HWND w; MSG m; int i; static const int WHAT[2] = { 0, 6 };
    memset(&c, 0, sizeof c); c.lpfnWndProc = watched; c.hInstance = GetModuleHandleA(NULL); c.lpszClassName = "DSKWATCH"; RegisterClassA(&c);
    w = CreateWindowA("DSKWATCH", "Watching for disks", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 260, 60, NULL, NULL, c.hInstance, NULL);
    fprintf(out, "\n== watching %d s, window %p, drives %08lX\n", secs, (void *)w, GetLogicalDrives());
    for (i = 0; i < 2; i++) {
        struct { DWORD size, type, res; GUID g; char n[4]; } f; memset(&f, 0, sizeof f); f.size = 32; f.type = 5; f.g = IFS[WHAT[i]].g; SetLastError(0);
        if (rd) { HANDLE h = rd(w, &f, 0); fprintf(out, "RegisterDeviceNotification %s: %s, error %lu\n", IFS[WHAT[i]].n, h ? "yes" : "no", GetLastError()); } else fprintf(out, "RegisterDeviceNotification: not here\n");
    }
    fflush(out); SetTimer(w, 1, (UINT)secs * 1000, NULL);
    while (GetMessageA(&m, NULL, 0, 0)) { TranslateMessage(&m); DispatchMessageA(&m); }
    DestroyWindow(w);
}

/* ---- the system's own records ------------------------------------------------------------------- */
static void keys(HKEY root, const char *path, int depth)
{
    HKEY k; DWORD i, n, t, v; char nm[260], p[600]; BYTE b[512];
    if (depth > 8 || RegOpenKeyExA(root, path, 0, KEY_READ, &k) != ERROR_SUCCESS) return;
    fprintf(out, "[%s]\n", path);
    for (i = 0; ; i++) {
        n = sizeof nm; v = sizeof b - 1; t = 0; memset(b, 0, sizeof b); if (RegEnumValueA(k, i, nm, &n, NULL, &t, b, &v) != ERROR_SUCCESS) break;
        if (t == REG_SZ || t == REG_MULTI_SZ) fprintf(out, "  %s = '%s'\n", nm, txt((char *)b, (int)v, t == REG_MULTI_SZ)); else if (t == REG_DWORD) fprintf(out, "  %s = %08lX\n", nm, *(DWORD *)b); else { fprintf(out, "  %s (type %lu, %lu bytes)", nm, t, v); hex(":", b, v > 24 ? 24 : (int)v); }
    }
    for (i = 0; RegEnumKeyA(k, i, nm, sizeof nm) == ERROR_SUCCESS; i++) { sprintf(p, "%s\\%s", path, nm); keys(root, p, depth + 1); }
    RegCloseKey(k);
}
static void t_raw(void)
{
    char t[4000], nm[40], *p; int i; BYTE b[4096]; DWORD n; HANDLE h;
    fprintf(out, "\n== HARDWARE\\DEVICEMAP\n"); keys(HKEY_LOCAL_MACHINE, "HARDWARE\\DEVICEMAP\\Scsi", 0); keys(HKEY_LOCAL_MACHINE, "HARDWARE\\DEVICEMAP\\AtDisk", 0); keys(HKEY_LOCAL_MACHINE, "SYSTEM\\DISK", 0);
    fprintf(out, "\n== device names\n"); memset(t, 0, sizeof t);
    for (i = 0; i < 26; i++) { nm[0] = (char)('A' + i); nm[1] = ':'; nm[2] = 0; if (QueryDosDeviceA(nm, t, sizeof t)) fprintf(out, "%s %s\n", nm, txt(t, sizeof t, 1)); }
    { char *all = (char *)calloc(1, 32768); n = all ? QueryDosDeviceA(NULL, all, 32000) : 0; if (n) for (p = all; *p; p += lstrlenA(p) + 1) if (!memcmp(p, "Physical", 8) || !memcmp(p, "Scsi", 4) || !memcmp(p, "Usb", 3) || !memcmp(p, "USB", 3) || !memcmp(p, "Harddisk", 8) || !memcmp(p, "HCD", 3) || !memcmp(p, "Volume", 6)) { t[0] = 0; QueryDosDeviceA(p, t, sizeof t); fprintf(out, "%s = %s\n", p, t); } if (all) free(all); }
    for (i = 0; i < 8; i++) {
        sprintf(nm, "\\\\.\\Scsi%d:", i); h = CreateFileA(nm, GENERIC_READ | GENERIC_WRITE, SHARE_RW, NULL, OPEN_EXISTING, 0, NULL); if (h == INVALID_HANDLE_VALUE) { fprintf(out, "%s: error %lu\n", nm, GetLastError()); if (GetLastError() == ERROR_FILE_NOT_FOUND) break; continue; }
        fprintf(out, "%s\n", nm);
        if (ask(h, 0x00041010UL, NULL, 0, b, 24, &n)) fprintf(out, "  capabilities: length %lu max transfer %lu pages %lu\n", ((DWORD *)b)[0], ((DWORD *)b)[1], ((DWORD *)b)[2]); else fprintf(out, "  capabilities: error %lu\n", GetLastError());
        if (ask(h, 0x0004100CUL, NULL, 0, b, sizeof b, &n)) {
            int bus; for (bus = 0; bus < b[0]; bus++) { DWORD o = *(DWORD *)(b + 4 + 8 * bus + 4); while (o && o < n) { fprintf(out, "  %u:%u:%u claimed %u type %02X removable %02X '%s'\n", b[o], b[o + 1], b[o + 2], b[o + 3], b[o + 12], b[o + 13], txt((char *)b + o + 20, 28, 0)); o = *(DWORD *)(b + o + 8); } }
        } else fprintf(out, "  inquiry data: error %lu\n", GetLastError());
        CloseHandle(h);
    }
}

int main(int argc, char **argv)
{
    int i, a; HMODULE s, c; static const char *const DEF[] = { "setup", "disk", "vol", "hub" };
    if (argc < 2) { printf("DSKTEST OUT [raw] [setup] [disk] [vol] [hub] [smart] [watch=N]\n"); return 2; }
    out = fopen(argv[1], "w"); if (!out) return 3;
    SetErrorMode(SEM_FAILCRITICALERRORS | 0x8000);
    s = LoadLibraryA("SETUPAPI.DLL"); c = LoadLibraryA("CFGMGR32.DLL");
#define G(v, T, n) v = s ? (T)GetProcAddress(s, n) : NULL
#define C(v, T, n) v = c ? (T)GetProcAddress(c, n) : NULL; if (!v && s) v = (T)GetProcAddress(s, n)
    G(p_gcd, P_GCD, "SetupDiGetClassDevsA"); G(p_edi, P_EDI, "SetupDiEnumDeviceInfo"); G(p_eif, P_EIF, "SetupDiEnumDeviceInterfaces"); G(p_ifd, P_IFD, "SetupDiGetDeviceInterfaceDetailA");
    G(p_rp, P_RP, "SetupDiGetDeviceRegistryPropertyA"); G(p_iid, P_IID, "SetupDiGetDeviceInstanceIdA"); G(p_del, P_DEL, "SetupDiDestroyDeviceInfoList");
    C(p_par, P_REL, "CM_Get_Parent"); C(p_chi, P_REL, "CM_Get_Child"); C(p_sib, P_REL, "CM_Get_Sibling"); C(p_cid, P_CID, "CM_Get_Device_IDA"); C(p_sta, P_STA, "CM_Get_DevNode_Status");
    C(p_lsz, P_LSZ, "CM_Get_Device_ID_List_SizeA"); C(p_lst, P_LST, "CM_Get_Device_ID_ListA"); C(p_loc, P_LOC, "CM_Locate_DevNodeA");
    fprintf(out, "GetVersion %08lX  SETUPAPI %s  CFGMGR32 %s\n", GetVersion(), s ? "yes" : "no", c ? "yes" : "no");
    for (i = 2; i < (argc > 2 ? argc : 2 + N(DEF)); i++) {
        const char *p = argc > 2 ? argv[i] : DEF[i - 2]; fflush(out);
        if (!strcmp(p, "raw")) t_raw(); else if (!strcmp(p, "setup")) t_setup(); else if (!strcmp(p, "disk")) t_disk(); else if (!strcmp(p, "vol")) t_vol(); else if (!strcmp(p, "hub")) t_hub(); else if (!strcmp(p, "smart")) t_smart();
        else if (!strncmp(p, "watch=", 6)) { a = atoi(p + 6); t_watch(a > 0 ? a : 30); }
        else fprintf(out, "unknown part %s\n", p);
    }
    fprintf(out, "\nend\n"); fclose(out);
    return 0;
}
