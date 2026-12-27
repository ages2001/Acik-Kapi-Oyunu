/*
 * iptest.c - RetroExtender probe: IP Helper and NLA
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * IPTEST output-file [DLL]
 *
 * Calls, from the DLL named (REXSHIM.DLL) or else IPHLPAPI.DLL / WS2_32.DLL /
 * KERNEL32.DLL, and writes what comes back:
 *   GetAdaptersAddresses (AF_UNSPEC, with prefixes and gateways),
 *   GetAdaptersInfo, GetNetworkParams, GetIpAddrTable, GetBestInterface,
 *   GetBestRoute2, ConvertInterfaceLuidToNameW, if_indextoname,
 *   GetComputerNameExW (types 0-7),
 *   WSALookupServiceBeginW / NextW / End with NS_NLA,
 *   NotifyAddrChange (overlapped: must answer ERROR_IO_PENDING) and
 *   CancelIPChangeNotify;
 * and the registry values the TCP/IP settings are read from.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static FILE *out;
static HMODULE dll;
static FARPROC fn(const char *lib, const char *name)
{
    FARPROC f = dll ? GetProcAddress(dll, name) : NULL;
    if (!f) { HMODULE m = LoadLibraryA(lib); if (m) f = GetProcAddress(m, name); }
    if (!f) fprintf(out, "%s: missing\n", name);
    return f;
}
static void sa(const BYTE *p, int len)
{
    if (!p) { fprintf(out, "(null)"); return; }
    if (p[0] == 2 && len >= 16) fprintf(out, "%u.%u.%u.%u", p[4], p[5], p[6], p[7]);
    else if (p[0] == 23 && len >= 28) {
        int i;
        for (i = 0; i < 16; i += 2) fprintf(out, "%s%x", i ? ":" : "", (p[8 + i] << 8) | p[9 + i]);
    } else fprintf(out, "(family %u len %d)", p[0], len);
}
static void ws(const WCHAR *s)
{
    if (!s) { fprintf(out, "(null)"); return; }
    fputc('"', out);
    while (*s) { fputc(*s < 128 ? (char)*s : '?', out); s++; }
    fputc('"', out);
}
static void reg(const char *path, const char *val)
{
    HKEY k; BYTE b[1024]; DWORD t, n = sizeof b - 2, i;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &k)) { fprintf(out, "  reg %s: no key\n", path); return; }
    if (RegQueryValueExA(k, val, NULL, &t, b, &n)) { fprintf(out, "  reg %s\\%s: none\n", path, val); RegCloseKey(k); return; }
    RegCloseKey(k);
    fprintf(out, "  reg %s\\%s type %lu: ", path, val, t);
    if (t == REG_DWORD) fprintf(out, "%lu", *(DWORD *)b);
    else if (t == REG_BINARY) for (i = 0; i < n && i < 32; i++) fprintf(out, "%02x ", b[i]);
    else for (i = 0; i < n; i++) fputc(b[i] ? b[i] : '|', out);
    fputc('\n', out);
}

typedef struct { void *p; INT len; } SA;
typedef struct UNI { ULONG Length; DWORD Flags; struct UNI *Next; SA a; int po, so, dad; ULONG vl, pl, ll; BYTE onlink; } UNI;
typedef struct GEN { ULONG Length; DWORD r; struct GEN *Next; SA a; ULONG plen; } GEN;
typedef struct AA {
    ULONG Length; DWORD IfIndex; struct AA *Next; char *AdapterName;
    UNI *uni; void *any, *multi; GEN *dns; WCHAR *suffix, *desc, *fname;
    BYTE mac[8]; ULONG maclen, flags, mtu; DWORD type; int oper; DWORD ip6idx; ULONG zone[16]; GEN *pfx;
    ULONGLONG tx, rx; GEN *wins, *gw; ULONG m4, m6; ULONGLONG luid;
} AA;

int main(int argc, char **argv)
{
    static BYTE buf[65536];
    ULONG len; DWORD r;
    if (argc < 2) { printf("IPTEST output-file [DLL]\n"); return 2; }
    out = fopen(argv[1], "w");
    if (!out) return 2;
    dll = argc > 2 ? LoadLibraryA(argv[2]) : NULL;
    fprintf(out, "IPTEST host 0x%08lx DLL %s %s\n", (unsigned long)GetVersion(), argc > 2 ? argv[2] : "-", dll ? "loaded" : "-");

    fprintf(out, "-- registry\n");
    reg("SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Linkage", "Bind");
    reg("SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters", "Hostname");
    reg("SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters", "Domain");
    reg("SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters", "NameServer");
    reg("SYSTEM\\CurrentControlSet\\Services\\NetBIOS\\Linkage", "Bind");
    reg("SYSTEM\\CurrentControlSet\\Services\\NetBIOS\\Linkage", "LanaMap");
    reg("System\\CurrentControlSet\\Services\\VxD\\MSTCP", "NameServer");

    {   /* GetAdaptersAddresses */
        typedef ULONG (WINAPI *P)(ULONG, ULONG, PVOID, PVOID, PULONG);
        P f = (P)fn("IPHLPAPI.DLL", "GetAdaptersAddresses");
        if (f) {
            AA *a; len = 0;
            r = f(0, 0x90, NULL, NULL, &len);
            fprintf(out, "-- GetAdaptersAddresses size query: %lu, %lu bytes\n", r, len);
            len = sizeof buf;
            r = f(0, 0x90 /* INCLUDE_PREFIX | INCLUDE_GATEWAYS */, NULL, buf, &len);
            fprintf(out, "GetAdaptersAddresses: %lu\n", r);
            for (a = r ? NULL : (AA *)buf; a; a = a->Next) {
                UNI *u; GEN *g; ULONG i;
                fprintf(out, " [%lu] len %lu name %s type %lu oper %d mtu %lu flags 0x%lx ip6idx %lu speed %lu luid %08lx%08lx\n",
                        a->IfIndex, a->Length, a->AdapterName, a->type, a->oper, a->mtu, a->flags, a->ip6idx,
                        (unsigned long)a->tx, (unsigned long)(a->luid >> 32), (unsigned long)a->luid);
                fprintf(out, "     desc "); ws(a->desc); fprintf(out, " friendly "); ws(a->fname); fprintf(out, " suffix "); ws(a->suffix);
                fprintf(out, "\n     mac");
                for (i = 0; i < a->maclen; i++) fprintf(out, "%c%02x", i ? '-' : ' ', a->mac[i]);
                fprintf(out, "\n");
                for (u = a->uni; u; u = u->Next) { fprintf(out, "     unicast "); sa((BYTE *)u->a.p, u->a.len); fprintf(out, "/%u dad %d\n", u->onlink, u->dad); }
                for (g = a->dns; g; g = g->Next) { fprintf(out, "     dns "); sa((BYTE *)g->a.p, g->a.len); fprintf(out, "\n"); }
                for (g = a->pfx; g; g = g->Next) { fprintf(out, "     prefix "); sa((BYTE *)g->a.p, g->a.len); fprintf(out, "/%lu\n", g->plen); }
                if (a->Length >= 376) for (g = a->gw; g; g = g->Next) { fprintf(out, "     gateway "); sa((BYTE *)g->a.p, g->a.len); fprintf(out, "\n"); }
                {   /* ConvertInterfaceLuidToNameW */
                    typedef DWORD (WINAPI *PL)(const ULONGLONG *, LPWSTR, SIZE_T);
                    PL l = (PL)fn("IPHLPAPI.DLL", "ConvertInterfaceLuidToNameW");
                    WCHAR nm[64];
                    if (l && a->Length >= 376) { DWORD e = l(&a->luid, nm, 64); fprintf(out, "     luid name %lu ", e); if (!e) ws(nm); fprintf(out, "\n"); }
                }
                {
                    typedef char *(WINAPI *PI)(ULONG, char *);
                    PI ix = (PI)fn("IPHLPAPI.DLL", "if_indextoname");
                    char nm[256];
                    if (ix) { char *s = ix(a->IfIndex, nm); fprintf(out, "     if_indextoname %s\n", s ? s : "(null)"); }
                }
            }
        }
    }
    {   /* GetAdaptersInfo */
        typedef DWORD (WINAPI *P)(PVOID, PULONG);
        P f = (P)fn("IPHLPAPI.DLL", "GetAdaptersInfo");
        if (f) {
            len = sizeof buf;
            r = f(buf, &len);
            fprintf(out, "-- GetAdaptersInfo: %lu\n", r);
            if (!r) {
                BYTE *p = buf;
                while (p) {
                    fprintf(out, " [%lu] %s \"%s\" type %u dhcp %u ip %s mask %s gw %s\n",
                            *(DWORD *)(p + 412), (char *)(p + 8), (char *)(p + 268), *(UINT *)(p + 416), *(UINT *)(p + 420),
                            (char *)(p + 432), (char *)(p + 448), (char *)(p + 472));
                    p = *(BYTE **)p;
                }
            }
        }
    }
    {   /* GetNetworkParams */
        typedef DWORD (WINAPI *P)(PVOID, PULONG);
        P f = (P)fn("IPHLPAPI.DLL", "GetNetworkParams");
        if (f) {
            len = sizeof buf;
            r = f(buf, &len);
            fprintf(out, "-- GetNetworkParams: %lu", r);
            if (!r) {
                BYTE *s = buf + 268;
                fprintf(out, " host \"%s\" domain \"%s\" dns", (char *)buf, (char *)buf + 132);
                while (s) { fprintf(out, " %s", (char *)(s + 4)); s = *(BYTE **)s; }
            }
            fprintf(out, "\n");
        }
    }
    {   /* GetIpAddrTable / GetBestInterface */
        typedef DWORD (WINAPI *P)(PVOID, PULONG, BOOL);
        typedef DWORD (WINAPI *PB)(DWORD, PDWORD);
        P f = (P)fn("IPHLPAPI.DLL", "GetIpAddrTable");
        PB b = (PB)fn("IPHLPAPI.DLL", "GetBestInterface");
        if (f) {
            len = sizeof buf;
            r = f(buf, &len, TRUE);
            fprintf(out, "-- GetIpAddrTable: %lu\n", r);
            if (!r) {
                DWORD i, *t = (DWORD *)buf;
                for (i = 0; i < t[0]; i++) {
                    BYTE *row = (BYTE *)(t + 1) + i * 24;
                    fprintf(out, "  %u.%u.%u.%u idx %lu mask %u.%u.%u.%u\n", row[0], row[1], row[2], row[3], *(DWORD *)(row + 4), row[8], row[9], row[10], row[11]);
                }
            }
        }
        if (b) {
            DWORD idx = 0;
            r = b(0x08080808UL, &idx); fprintf(out, "GetBestInterface(8.8.8.8): %lu idx %lu\n", r, idx);
            r = b(0x0100007FUL, &idx); fprintf(out, "GetBestInterface(127.0.0.1): %lu idx %lu\n", r, idx);
        }
    }
    {   /* GetBestRoute2 */
        typedef DWORD (WINAPI *P)(PVOID, DWORD, PVOID, PVOID, ULONG, PVOID, PVOID);
        P f = (P)fn("IPHLPAPI.DLL", "GetBestRoute2");
        if (f) {
            BYTE dst[28], row[104], src[28];
            memset(dst, 0, sizeof dst); dst[0] = 2; dst[4] = 8; dst[5] = 8; dst[6] = 8; dst[7] = 8;
            r = f(NULL, 0, NULL, dst, 0, row, src);
            fprintf(out, "-- GetBestRoute2(8.8.8.8): %lu", r);
            if (!r) { fprintf(out, " if %lu next ", *(DWORD *)(row + 8)); sa(row + 44, 28); fprintf(out, " src "); sa(src, 28); }
            fprintf(out, "\n");
        }
    }
    {   /* GetComputerNameExW */
        typedef BOOL (WINAPI *P)(int, LPWSTR, LPDWORD);
        P f = (P)fn("KERNEL32.DLL", "GetComputerNameExW");
        int t;
        if (f) for (t = 0; t < 8; t++) {
            WCHAR nm[300]; DWORD n = 300;
            BOOL ok = f(t, nm, &n);
            fprintf(out, "GetComputerNameExW(%d): %d n %lu ", t, ok, n);
            if (ok) ws(nm); else fprintf(out, "error %lu", GetLastError());
            fprintf(out, "\n");
        }
    }
    {   /* NLA */
        typedef int (WINAPI *PS)(WORD, void *);
        typedef int (WINAPI *PB)(void *, DWORD, HANDLE *);
        typedef int (WINAPI *PN)(HANDLE, DWORD, LPDWORD, void *);
        typedef int (WINAPI *PE)(HANDLE);
        typedef int (WINAPI *PG)(void);
        PS st = (PS)fn("WSOCK32.DLL", "WSAStartup");
        PB b = (PB)fn("WS2_32.DLL", "WSALookupServiceBeginW");
        PN n = (PN)fn("WS2_32.DLL", "WSALookupServiceNextW");
        PE e = (PE)fn("WS2_32.DLL", "WSALookupServiceEnd");
        PG ge = (PG)fn("WSOCK32.DLL", "WSAGetLastError");
        BYTE wsd[512];
        if (st) st(0x0101, wsd);
        if (b && n && e) {
            DWORD q[16 * 2]; HANDLE h = NULL; int rr, k;
            memset(q, 0, sizeof q);
            q[0] = sizeof(DWORD) * 7 + sizeof(void *) * 8;     /* sizeof(WSAQUERYSETW) on x86: 60 */
            q[0] = 60;
            q[5] = 15;                                           /* dwNameSpace = NS_NLA */
            rr = b(q, 0x0FF0, &h);
            fprintf(out, "-- WSALookupServiceBeginW(NS_NLA): %d error %d\n", rr, rr ? (ge ? ge() : -1) : 0);
            for (k = 0; !rr && k < 8; k++) {
                DWORD l = 16;
                int x = n(h, 0x0FF0, &l, buf);
                if (x) {
                    int err = ge ? ge() : -1;
                    fprintf(out, "Next (16 bytes): %d error %d need %lu\n", x, err, l);
                    if (err != 10014) break;
                    l = sizeof buf;
                    x = n(h, 0x0FF0, &l, buf);
                    if (x) { fprintf(out, "Next: %d error %d\n", x, ge ? ge() : -1); break; }
                }
                {
                    DWORD *qs = (DWORD *)buf;
                    fprintf(out, "Next: name "); ws((WCHAR *)qs[1]); fprintf(out, " ns %lu", qs[5]);
                    if (qs[14]) {
                        BYTE *d = *(BYTE **)(qs[14] + 4); ULONG cb = *(ULONG *)qs[14], off = 0;
                        fprintf(out, " blob %lu:", cb);
                        for (;;) {
                            DWORD ty = *(DWORD *)(d + off), sz = *(DWORD *)(d + off + 4), nx = *(DWORD *)(d + off + 8);
                            fprintf(out, " [type %lu size %lu", ty, sz);
                            if (ty == 1) fprintf(out, " if %lu speed %lu \"%s\"", *(DWORD *)(d + off + 12), *(DWORD *)(d + off + 16), (char *)(d + off + 20));
                            if (ty == 3) fprintf(out, " net %lu inet %lu", *(DWORD *)(d + off + 12), *(DWORD *)(d + off + 16));
                            fprintf(out, "]");
                            if (!nx) break;
                            off += nx;
                        }
                    }
                    fprintf(out, "\n");
                }
            }
            if (!rr) fprintf(out, "End: %d\n", e(h));
        }
    }
    {   /* NotifyAddrChange / CancelIPChangeNotify */
        typedef DWORD (WINAPI *P)(HANDLE *, LPOVERLAPPED);
        typedef BOOL (WINAPI *PC)(LPOVERLAPPED);
        P f = (P)fn("IPHLPAPI.DLL", "NotifyAddrChange");
        PC c = (PC)fn("IPHLPAPI.DLL", "CancelIPChangeNotify");
        if (f && c) {
            OVERLAPPED ov; HANDLE h = NULL; DWORD w;
            memset(&ov, 0, sizeof ov);
            ov.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
            r = f(&h, &ov);
            fprintf(out, "-- NotifyAddrChange: %lu handle %s\n", r, h ? "set" : "null");
            w = WaitForSingleObject(ov.hEvent, 3000);
            fprintf(out, "wait 3 s: %lu (258 = no change)\n", w);
            fprintf(out, "CancelIPChangeNotify: %d\n", c(&ov));
            w = WaitForSingleObject(ov.hEvent, 0);
            fprintf(out, "event after cancel: %lu status 0x%lx\n", w, (unsigned long)ov.Internal);
        }
    }
    fprintf(out, "done\n");
    fclose(out);
    return 0;
}
