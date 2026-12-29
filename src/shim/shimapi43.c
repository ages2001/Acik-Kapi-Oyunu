/*
 * shimapi43.c - RetroExtender shim: the IP Helper API and Network Location
 *               Awareness where the system has none or an older one
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * IPHLPAPI.DLL is Windows 98 / NT 4.0 SP4; GetAdaptersAddresses is XP, and
 * its Vista layout (IP_ADAPTER_ADDRESSES_LH: OnLinkPrefixLength, gateways,
 * LUIDs, metrics) is what programs built today read.  NLA (WSALookupService
 * with NS_NLA) is XP.  Chromium/Electron ask them at start-up: "Failed to
 * read DnsConfig", "WSALookupServiceBegin failed with: 120" on NT 3.1.
 *
 * REXSHIM takes one picture of the machine's IP configuration (n43_snap),
 * from the best source the system has:
 *
 *   A  the system's GetAdaptersAddresses (XP, 2003, XP x64): names, IPv4
 *      and IPv6 addresses, DNS servers, link state; the IPv4 masks,
 *      gateways and DHCP servers from its GetAdaptersInfo;
 *   B  the system's GetAdaptersInfo (98, ME, NT 4.0 SP4, 2000) with
 *      GetPerAdapterInfo / GetNetworkParams for the DNS servers and
 *      GetIfEntry for the link state, MTU and speed;
 *   C  the TCP/IP settings in the registry (NT 3.x, NT 4.0, Windows 95):
 *        NT  SYSTEM\CurrentControlSet\Services\Tcpip\Linkage  Bind
 *            ...\Services\<adapter>\Parameters\Tcpip  EnableDHCP, IPAddress,
 *            SubnetMask, DefaultGateway (Dhcp* when DHCP is on), NameServer
 *            ...\Services\Tcpip\Parameters  Hostname, Domain, NameServer
 *            SOFTWARE\Microsoft\Windows NT\CurrentVersion\NetworkCards
 *            (adapter descriptions); the adapter's hardware address from
 *            NetBIOS (NCBASTAT on the LANA that NetBIOS\Linkage LanaMap
 *            gives to that adapter)
 *        9x  System\CurrentControlSet\Services\Class\NetTrans\<n>  IPAddress,
 *            IPMask, DefaultGateway; VxD\MSTCP  HostName, Domain, NameServer;
 *            the adapter description through Enum\...\Bindings
 *      An address that DHCP gave on Windows 95 is not in the registry: it is
 *      taken from gethostbyname(<host name>), with the mask of its address
 *      class (the lease record has no documented layout).
 *
 * The loopback interface (index 1) is added where the source has none, as
 * Windows lists it.  From the picture REXSHIM answers:
 *
 *   GetAdaptersAddresses (Vista layout; also over the system's XP one, which
 *   lacks those fields - rexhost.h binds it here below Vista),
 *   GetAdaptersInfo, GetPerAdapterInfo, GetNetworkParams, GetIpAddrTable,
 *   GetIfTable, GetIfEntry, GetIpForwardTable, GetNumberOfInterfaces,
 *   GetBestInterface(Ex), GetBestRoute, GetBestRoute2, GetInterfaceInfo,
 *   GetAdapterIndex, GetUnicastIpAddressTable, GetIpInterfaceEntry,
 *   ConvertInterface* (index / LUID / name), if_indextoname, if_nametoindex,
 *   GetComputerNameEx's DNS names (shimapi13.c / shimapi10.c call n43_dnsname)
 *
 * Change notification: a watcher thread takes the picture again every two
 * seconds and, when it differs, completes NotifyAddrChange / NotifyRouteChange
 * (overlapped: Internal = 0 and the event set, as the system does; without
 * an OVERLAPPED the call waits) and calls the NotifyIpInterfaceChange /
 * NotifyUnicastIpAddressChange / NotifyRouteChange2 callbacks (added,
 * deleted or changed instance; MibInitialNotification on request).
 * CancelIPChangeNotify ends a wait with ERROR_OPERATION_ABORTED;
 * CancelMibChangeNotify2 returns when no callback of that registration runs.
 *
 * NLA: WSALookupServiceBegin with NS_NLA (or NS_ALL and the NLA class)
 * lists one network per interface that is up with an address, other than
 * loopback: its name (the DNS suffix, else the connection name), and as BLOB
 * an NLA_INTERFACE record (type, speed, adapter name) and an NLA_CONNECTIVITY
 * record (unknown network, Internet unknown - nothing on these systems
 * measures it).  WSALookupServiceNext answers WSAEFAULT with the size needed
 * when the buffer is short, WSA_E_NO_MORE at the end.  Other name spaces go
 * to the system's Winsock 2 when there is one.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI

/* ---- host functions ----------------------------------------------------- */
/* the DLLs asked for here, loaded once (a missing one is not searched for
 * again on every call: the watcher asks every two seconds) */
static HMODULE mod43(const char *dll)
{
    static const char *names[4] = { "IPHLPAPI.DLL", "WS2_32.DLL", "WSOCK32.DLL", "NETAPI32.DLL" };
    static HMODULE mods[4]; static int tried[4];
    int i;
    for (i = 0; i < 4; i++)
        if (!lstrcmpiA(names[i], dll)) {
            if (!tried[i]) { mods[i] = GetModuleHandleA(dll); if (!mods[i]) { UINT em = SetErrorMode(SEM_FAILCRITICALERRORS); mods[i] = LoadLibraryA(dll); SetErrorMode(em); }
                tried[i] = 1; }          /* (no box: NT 4.0 SP6a has IPHLPAPI.DLL also without TCP/IP, but not the ICMP.DLL it wants) */
            return mods[i];
        }
    return GetModuleHandleA(dll);
}
static FARPROC host43(const char *dll, const char *fn)
{
    HMODULE m, self;
    FARPROC f;
    MEMORY_BASIC_INFORMATION mi;
    DWORD e = GetLastError();
    m = mod43(dll);
    f = m ? GetProcAddress(m, fn) : NULL;
    self = GetModuleHandleA("REXSHIM.DLL");
    if (f && self && VirtualQuery((LPCVOID)f, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) f = NULL;
    SetLastError(e);
    return f;
}
static FARPROC sock43(const char *fn)
{
    int rexsh_sock_init(void); FARPROC rexsh_lo_proc(const char *n); FARPROC f;
    if (rexsh_sock_init() == 1 && (f = rexsh_lo_proc(fn)) != NULL) return f;      /* no TCP/IP: shimapi510.c */
    f = host43("WS2_32.DLL", fn);
    return f ? f : host43("WSOCK32.DLL", fn);
}
static void wsaerr43(int e)
{
    typedef void (WINAPI *P)(int);
    P s = (P)sock43("WSASetLastError");
    if (s) s(e);
    SetLastError((DWORD)e);
}

/* ---- the structures, as the SDK lays them out --------------------------- */
typedef struct { void *sa; INT len; } N43_SA;                    /* SOCKET_ADDRESS */
typedef union { ULONGLONG al; struct { ULONG Length; DWORD Flags; } s; } N43_HDR;
typedef struct N43_UNI {                                         /* IP_ADAPTER_UNICAST_ADDRESS_LH */
    N43_HDR h; struct N43_UNI *Next; N43_SA Address;
    int PrefixOrigin, SuffixOrigin, DadState;
    ULONG ValidLifetime, PreferredLifetime, LeaseLifetime;
    BYTE OnLinkPrefixLength;
} N43_UNI;
typedef struct N43_DNS {                                         /* ..._DNS_SERVER / _GATEWAY / _WINS */
    N43_HDR h; struct N43_DNS *Next; N43_SA Address;
} N43_DNS;
typedef struct N43_PFX {                                         /* IP_ADAPTER_PREFIX */
    N43_HDR h; struct N43_PFX *Next; N43_SA Address; ULONG PrefixLength;
} N43_PFX;
typedef struct N43_AA {                                          /* IP_ADAPTER_ADDRESSES_LH */
    N43_HDR h;                                                   /* Length, IfIndex */
    struct N43_AA *Next;
    char *AdapterName;
    N43_UNI *FirstUnicastAddress;
    void *FirstAnycastAddress, *FirstMulticastAddress;
    N43_DNS *FirstDnsServerAddress;
    WCHAR *DnsSuffix, *Description, *FriendlyName;
    BYTE PhysicalAddress[8];
    ULONG PhysicalAddressLength, Flags, Mtu;
    DWORD IfType;
    int OperStatus;
    DWORD Ipv6IfIndex;
    ULONG ZoneIndices[16];
    N43_PFX *FirstPrefix;
    ULONGLONG TransmitLinkSpeed, ReceiveLinkSpeed;
    N43_DNS *FirstWinsServerAddress, *FirstGatewayAddress;
    ULONG Ipv4Metric, Ipv6Metric;
    ULONGLONG Luid;
    N43_SA Dhcpv4Server;
    DWORD CompartmentId;
    GUID NetworkGuid;
    int ConnectionType, TunnelType;
    N43_SA Dhcpv6Server;
    BYTE Dhcpv6ClientDuid[130];
    ULONG Dhcpv6ClientDuidLength, Dhcpv6Iaid;
    void *FirstDnsSuffix;
} N43_AA;
#define N43_AA_XP_LEN ((ULONG)(ULONG_PTR)&((N43_AA *)0)->TransmitLinkSpeed)

typedef struct N43_IPS { struct N43_IPS *Next; char ip[16]; char mask[16]; DWORD ctx; } N43_IPS;   /* IP_ADDR_STRING */
#ifdef _WIN64
typedef __int64 N43_TIME;
#else
typedef long N43_TIME;            /* the system DLL's time_t: 32 bits on x86 */
#endif
typedef struct N43_AI {                                          /* IP_ADAPTER_INFO */
    struct N43_AI *Next; DWORD ComboIndex;
    char AdapterName[260]; char Description[132];
    UINT AddressLength; BYTE Address[8]; DWORD Index; UINT Type; UINT DhcpEnabled;
    N43_IPS *CurrentIpAddress; N43_IPS IpAddressList, GatewayList, DhcpServer;
    BOOL HaveWins; N43_IPS PrimaryWinsServer, SecondaryWinsServer;
    N43_TIME LeaseObtained, LeaseExpires;
} N43_AI;
typedef struct {                                                 /* FIXED_INFO */
    char HostName[132]; char DomainName[132];
    N43_IPS *CurrentDnsServer; N43_IPS DnsServerList;
    UINT NodeType; char ScopeId[260]; UINT EnableRouting, EnableProxy, EnableDns;
} N43_FI;
typedef struct { UINT AutoconfigEnabled, AutoconfigActive; N43_IPS *CurrentDnsServer; N43_IPS DnsServerList; } N43_PAI;
typedef struct { DWORD addr, index, mask, bcast, reasm; USHORT unused1, type; } N43_IPROW;   /* MIB_IPADDRROW */
typedef struct {                                                 /* MIB_IFROW */
    WCHAR wszName[256]; DWORD dwIndex, dwType, dwMtu, dwSpeed, dwPhysAddrLen; BYTE bPhysAddr[8];
    DWORD dwAdminStatus, dwOperStatus, dwLastChange;
    DWORD cnt[12];                                               /* In/Out octets ... OutQLen */
    DWORD dwDescrLen; BYTE bDescr[256];
} N43_IFROW;
typedef struct {                                                 /* MIB_IPFORWARDROW */
    DWORD dest, mask, policy, nexthop, ifindex, type, proto, age, nexthopas, m1, m2, m3, m4, m5;
} N43_FWROW;
typedef struct { USHORT family; USHORT port; BYTE a[24]; } N43_SINET;   /* SOCKADDR_INET (28 bytes) */

/* ---- the picture --------------------------------------------------------- */
#define N43_MAXA  10
#define N43_MAXIP 8
typedef struct { BYTE sa[28]; int len; BYTE plen; } N43_ADDR;   /* sockaddr_in (16) / sockaddr_in6 (28) */
typedef struct {
    char name[260];
    WCHAR desc[132], fname[132], suffix[64];
    BYTE mac[8]; DWORD maclen;
    DWORD idx, ip6idx, type, mtu;
    int up, dhcp, loop;
    ULONGLONG speed;
    int nuni; N43_ADDR uni[N43_MAXIP];
    int ngw;  N43_ADDR gw[4];
    int ndns; N43_ADDR dns[4];
    DWORD dhcpsrv;
} N43_AD;
typedef struct {
    int n; N43_AD a[N43_MAXA];
    char host[132], domain[132];
    int ndns; DWORD dns[4];
    DWORD sig;
} N43_NET;

static long volatile g43_st; static CRITICAL_SECTION g43_cs;
static N43_NET *g43_net; static DWORD g43_tick;

static void lock43(void) { rexl_cs_once(&g43_st, &g43_cs); EnterCriticalSection(&g43_cs); }
static void unlock43(void) { LeaveCriticalSection(&g43_cs); }

static void a2w43(WCHAR *d, const char *s, int cap)
{
    int i;
    if (!s) s = "";
    if (MultiByteToWideChar(CP_ACP, 0, s, -1, d, cap) > 0) return;
    for (i = 0; s[i] && i < cap - 1; i++) d[i] = (WCHAR)(BYTE)s[i];
    d[i] = 0;
}
static int wlen43(const WCHAR *s) { int n = 0; if (s) while (s[n]) n++; return n; }
static void wcpy43(WCHAR *d, const WCHAR *s, int cap)
{
    int i;
    if (cap <= 0) return;
    for (i = 0; s && s[i] && i < cap - 1; i++) d[i] = s[i];
    d[i] = 0;
}

/* "a.b.c.d" -> address in network order (bytes as in memory); 0 = none */
static const char *ip4p43(const char *s, DWORD *out)
{
    unsigned part[4] = { 0, 0, 0, 0 }; int i = 0, dig = 0;
    BYTE b[4];
    for (; *s; s++) {
        if (*s >= '0' && *s <= '9') { part[i] = part[i] * 10 + (unsigned)(*s - '0'); dig = 1; if (part[i] > 255) return NULL; }
        else if (*s == '.' && dig && i < 3) { i++; dig = 0; }
        else break;
    }
    if (i != 3 || !dig) return NULL;
    b[0] = (BYTE)part[0]; b[1] = (BYTE)part[1]; b[2] = (BYTE)part[2]; b[3] = (BYTE)part[3];
    memcpy(out, b, 4);
    return s;
}
/* a list of addresses separated by NULs (REG_MULTI_SZ), spaces, commas or
 * semicolons in buf[0..len) */
static int ip4list43(const char *buf, int len, DWORD *out, int max)
{
    int i = 0, n = 0;
    while (i < len && n < max) {
        DWORD a; const char *e;
        while (i < len && (buf[i] == 0 || buf[i] == ' ' || buf[i] == ',' || buf[i] == ';' || buf[i] == '\t')) i++;
        if (i >= len) break;
        e = ip4p43(buf + i, &a);
        if (e && a) out[n++] = a;
        while (i < len && buf[i] && buf[i] != ' ' && buf[i] != ',' && buf[i] != ';' && buf[i] != '\t') i++;
    }
    return n;
}
static int plen43(DWORD mask)
{
    const BYTE *b = (const BYTE *)&mask; int n = 0, i, k;
    for (i = 0; i < 4; i++) for (k = 7; k >= 0; k--) { if (b[i] & (1 << k)) n++; else return n; }
    return n;
}
static DWORD mask43(int plen)
{
    BYTE b[4]; DWORD m; int i;
    for (i = 0; i < 4; i++) {
        int bits = plen - i * 8;
        b[i] = (BYTE)(bits >= 8 ? 0xFF : bits <= 0 ? 0 : (0xFF << (8 - bits)) & 0xFF);
    }
    memcpy(&m, b, 4);
    return m;
}
/* the mask of an address's class (A /8, B /16, C /24) */
static int classful43(DWORD a)
{
    BYTE b0 = ((const BYTE *)&a)[0];
    return b0 < 128 ? 8 : b0 < 192 ? 16 : 24;
}
static void sa4_43(N43_ADDR *x, DWORD a, int plen)
{
    memset(x, 0, sizeof *x);
    x->sa[0] = 2;                                                /* AF_INET (little-endian USHORT) */
    memcpy(x->sa + 4, &a, 4);
    x->len = 16; x->plen = (BYTE)plen;
}
static DWORD sa4get43(const N43_ADDR *x) { DWORD a; memcpy(&a, x->sa + 4, 4); return a; }
static int isv4_43(const N43_ADDR *x) { return x->len == 16 && x->sa[0] == 2 && x->sa[1] == 0; }

static void ip4s43(DWORD a, char *s)
{
    const BYTE *b = (const BYTE *)&a;
    wsprintfA(s, "%u.%u.%u.%u", b[0], b[1], b[2], b[3]);
}

/* ---- registry ----------------------------------------------------------- */
static int regv43(HKEY root, const char *path, const char *val, char *out, int cap)
{
    HKEY k; DWORD t = 0, n = (DWORD)cap - 2; LONG r;
    if (RegOpenKeyExA(root, path, 0, KEY_READ, &k) != ERROR_SUCCESS) return -1;
    r = RegQueryValueExA(k, val, NULL, &t, (BYTE *)out, &n);
    RegCloseKey(k);
    if (r != ERROR_SUCCESS) return -1;
    if (t == REG_DWORD && n == 4) return (int)n;
    out[n] = 0; out[n + 1] = 0;
    return (int)n;
}
static DWORD regdw43(HKEY root, const char *path, const char *val, DWORD def)
{
    char b[16]; DWORD d;
    if (regv43(root, path, val, b, sizeof b) != 4) return def;
    memcpy(&d, b, 4);
    return d;
}
static void regs43(HKEY root, const char *path, const char *val, char *out, int cap)
{
    if (regv43(root, path, val, out, cap) <= 0) out[0] = 0;
}

/* ---- sources ------------------------------------------------------------- */
static N43_AD *add43(N43_NET *n)
{
    N43_AD *a;
    if (n->n >= N43_MAXA) return NULL;
    a = &n->a[n->n++];
    memset(a, 0, sizeof *a);
    a->type = 6; a->mtu = 1500; a->speed = 100000000;
    return a;
}
static void loop43(N43_NET *n)
{
    int i;
    N43_AD *a;
    for (i = 0; i < n->n; i++) if (n->a[i].loop) return;
    if (n->n >= N43_MAXA) return;
    /* the loopback interface goes first, with index 1 */
    memmove(&n->a[1], &n->a[0], sizeof n->a[0] * (size_t)n->n);
    n->n++;
    a = &n->a[0];
    memset(a, 0, sizeof *a);
    lstrcpyA(a->name, "{6BD113CC-5EC2-7638-B953-0B889DA72014}");
    a2w43(a->desc, "Software Loopback Interface 1", 132);
    a2w43(a->fname, "Loopback Pseudo-Interface 1", 132);
    a->idx = 1; a->type = 24; a->mtu = 0xFFFFFFFFUL; a->up = 1; a->loop = 1;
    a->speed = 1073741824;
    sa4_43(&a->uni[0], 0x0100007FUL, 8); a->nuni = 1;
}

/* the hardware address of an NT adapter: NetBIOS\Linkage gives, in order,
 * the bound devices (Bind) and their LANA numbers (LanaMap: two bytes each,
 * "exported", LANA); NCBASTAT on that LANA answers the adapter status */
typedef struct {
    UCHAR cmd, ret, lsn, num; PUCHAR buf; WORD len; UCHAR callname[16], name[16];
    UCHAR rto, sto; void *post; UCHAR lana, cplt;
#ifdef _WIN64
    UCHAR rsv[18];
#else
    UCHAR rsv[10];
#endif
    HANDLE ev;
} N43_NCB;
static int mac43(const char *adapter, BYTE *mac)
{
    typedef UCHAR (APIENTRY *P)(N43_NCB *);
    char *bind, map[256], *p;
    int lb, lm, k = 0, i, r = 0;
    P nb;
    if (!adapter[0]) return 0;
    nb = (P)host43("NETAPI32.DLL", "Netbios");
    if (!nb) return 0;
    bind = (char *)HeapAlloc(GetProcessHeap(), 0, 4096);         /* (no stack probes: see src_gaa43) */
    if (!bind) return 0;
    lb = regv43(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Services\\NetBIOS\\Linkage", "Bind", bind, 4096);
    lm = regv43(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Services\\NetBIOS\\Linkage", "LanaMap", map, sizeof map);
    if (lb <= 0 || lm <= 0) { HeapFree(GetProcessHeap(), 0, bind); return 0; }
    for (p = bind; p < bind + lb && *p; p += lstrlenA(p) + 1, k++) {
        const char *u = p + lstrlenA(p);
        int L = lstrlenA(adapter);
        while (u > p && u[-1] != '_' && u[-1] != '\\') u--;
        if (lstrlenA(u) != L || lstrcmpiA(u, adapter)) continue;
        if (k * 2 + 1 >= lm) break;
        {
            N43_NCB n; BYTE st[600];
            UCHAR lana = (UCHAR)map[k * 2 + 1];
            memset(&n, 0, sizeof n); n.cmd = 0x32; n.lana = lana;           /* NCBRESET */
            nb(&n);
            memset(&n, 0, sizeof n); n.cmd = 0x33; n.lana = lana;           /* NCBASTAT */
            n.callname[0] = '*'; for (i = 1; i < 16; i++) n.callname[i] = ' ';
            n.buf = st; n.len = sizeof st;
            if (nb(&n) == 0) { memcpy(mac, st, 6); r = 6; }
            break;
        }
    }
    HeapFree(GetProcessHeap(), 0, bind);
    return r;
}

static void src_nt43(N43_NET *n)
{
    static char macs[N43_MAXA][32]; static BYTE macv[N43_MAXA][6]; static int nmac = 0;
    char *bind = (char *)HeapAlloc(GetProcessHeap(), 0, 4096), *p, key[200], buf[1024];
    char gl[1024];
    int lb, i, L, lan = 0;
    DWORD ips[N43_MAXIP], msk[N43_MAXIP];
    if (!bind) return;
    regs43(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters", "Hostname", n->host, sizeof n->host);
    regs43(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters", "Domain", n->domain, sizeof n->domain);
    if (!n->domain[0]) regs43(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters", "DhcpDomain", n->domain, sizeof n->domain);
    L = regv43(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters", "NameServer", gl, sizeof gl);
    n->ndns = L > 0 ? ip4list43(gl, L, n->dns, 4) : 0;
    if (!n->ndns) {
        L = regv43(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters", "DhcpNameServer", gl, sizeof gl);
        n->ndns = L > 0 ? ip4list43(gl, L, n->dns, 4) : 0;
    }
    lb = regv43(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Linkage", "Bind", bind, 4096);
    for (p = bind; lb > 0 && p < bind + lb && *p; p += lstrlenA(p) + 1) {
        const char *x = p + lstrlenA(p);
        N43_AD *a; int ni, nm, ng, k, dhcp;
        while (x > p && x[-1] != '\\') x--;
        if (!*x || lstrlenA(x) > 100) continue;
        a = add43(n);
        if (!a) break;
        rexl_strcpyn(a->name, x, sizeof a->name);
        a->idx = (DWORD)n->n + 1;
        wsprintfA(key, "SYSTEM\\CurrentControlSet\\Services\\%s\\Parameters\\Tcpip", x);
        dhcp = (int)regdw43(HKEY_LOCAL_MACHINE, key, "EnableDHCP", 0);
        a->dhcp = dhcp;
        L = regv43(HKEY_LOCAL_MACHINE, key, dhcp ? "DhcpIPAddress" : "IPAddress", buf, sizeof buf);
        ni = L > 0 ? ip4list43(buf, L, ips, N43_MAXIP) : 0;
        L = regv43(HKEY_LOCAL_MACHINE, key, dhcp ? "DhcpSubnetMask" : "SubnetMask", buf, sizeof buf);
        nm = L > 0 ? ip4list43(buf, L, msk, N43_MAXIP) : 0;
        for (k = 0; k < ni; k++) sa4_43(&a->uni[a->nuni++], ips[k], k < nm ? plen43(msk[k]) : classful43(ips[k]));
        L = regv43(HKEY_LOCAL_MACHINE, key, dhcp ? "DhcpDefaultGateway" : "DefaultGateway", buf, sizeof buf);
        ng = L > 0 ? ip4list43(buf, L, ips, 4) : 0;
        for (k = 0; k < ng; k++) sa4_43(&a->gw[a->ngw++], ips[k], 0);
        L = regv43(HKEY_LOCAL_MACHINE, key, "NameServer", buf, sizeof buf);
        ng = L > 0 ? ip4list43(buf, L, ips, 4) : 0;
        if (!ng && dhcp) { L = regv43(HKEY_LOCAL_MACHINE, key, "DhcpNameServer", buf, sizeof buf); ng = L > 0 ? ip4list43(buf, L, ips, 4) : 0; }
        for (k = 0; k < ng; k++) sa4_43(&a->dns[a->ndns++], ips[k], 0);
        if (dhcp) {
            L = regv43(HKEY_LOCAL_MACHINE, key, "DhcpServer", buf, sizeof buf);
            if (L > 0) ip4list43(buf, L, &a->dhcpsrv, 1);
        }
        if (!a->ndns) for (k = 0; k < n->ndns; k++) sa4_43(&a->dns[a->ndns++], n->dns[k], 0);
        a2w43(a->suffix, n->domain, 64);
        if (!rexl_strnicmp(x, "NdisWan", 7)) { a->type = 23; a->mtu = 1500; a->speed = 28800; }
        /* description: NetworkCards\<n> whose ServiceName is the adapter */
        {
            HKEY nc; DWORD j; char sub[64], sv[100];
            buf[0] = 0;
            if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\NetworkCards", 0, KEY_READ, &nc) == ERROR_SUCCESS) {
                for (j = 0; RegEnumKeyA(nc, j, sub, sizeof sub) == ERROR_SUCCESS; j++) {
                    wsprintfA(key, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\NetworkCards\\%s", sub);
                    regs43(HKEY_LOCAL_MACHINE, key, "ServiceName", sv, sizeof sv);
                    if (lstrcmpiA(sv, x)) continue;
                    regs43(HKEY_LOCAL_MACHINE, key, "Description", buf, 132);
                    if (!buf[0]) regs43(HKEY_LOCAL_MACHINE, key, "Title", buf, 132);
                    break;
                }
                RegCloseKey(nc);
            }
            if (!buf[0]) {
                wsprintfA(key, "SYSTEM\\CurrentControlSet\\Services\\%s", x);
                regs43(HKEY_LOCAL_MACHINE, key, "DisplayName", buf, 132);
            }
            a2w43(a->desc, buf[0] ? buf : x, 132);
        }
        if (a->type == 23) a2w43(a->fname, "WAN Connection", 132);
        else {
            lan++;
            if (lan > 1) wsprintfA(buf, "Local Area Connection %d", lan); else lstrcpyA(buf, "Local Area Connection");
            a2w43(a->fname, buf, 132);
        }
        a->up = a->nuni > 0;
        /* the hardware address (kept: it does not change) */
        for (i = 0; i < nmac; i++) if (!lstrcmpiA(macs[i], x)) break;
        if (i == nmac && nmac < N43_MAXA) {
            rexl_strcpyn(macs[nmac], x, 32);
            memset(macv[nmac], 0, 6);
            if (a->type != 23) mac43(x, macv[nmac]);
            nmac++;
        }
        if (i < nmac && (macv[i][0] | macv[i][1] | macv[i][2] | macv[i][3] | macv[i][4] | macv[i][5])) {
            memcpy(a->mac, macv[i], 6); a->maclen = 6;
        }
    }
    HeapFree(GetProcessHeap(), 0, bind);
}

/* ---- Winsock: gethostbyname(<this host>) --------------------------------- */
static int byname43(DWORD *out, int max, char *host, int cap)
{
    typedef int (WINAPI *PS)(WORD, void *);
    typedef int (WINAPI *PC)(void);
    typedef int (WINAPI *PN)(char *, int);
    typedef struct { char *name; char **al; short type, len; char **addr; } HE;
    typedef HE *(WINAPI *PH)(const char *);
    PS st = (PS)sock43("WSAStartup"); PC cl = (PC)sock43("WSACleanup");
    PN gn = (PN)sock43("gethostname"); PH gh = (PH)sock43("gethostbyname");
    BYTE wsd[512]; char nm[256]; HE *h; int n = 0, i;
    if (!st || !gn || !gh) return 0;
    if (st(0x0101, wsd) != 0) return 0;
    if (gn(nm, sizeof nm) == 0) {
        if (host && cap > 0 && !host[0]) rexl_strcpyn(host, nm, cap);
        h = gh(nm);
        if (h && h->len == 4 && h->addr)
            for (i = 0; h->addr[i] && n < max; i++) {
                DWORD a; memcpy(&a, h->addr[i], 4);
                if (((const BYTE *)&a)[0] != 127 && a) out[n++] = a;
            }
    }
    if (cl) cl();
    return n;
}

static void src_9x43(N43_NET *n)
{
    HKEY k; DWORD j; char sub[64], key[200], buf[1024], dd[132];
    DWORD ips[N43_MAXIP], msk[N43_MAXIP];
    int L, usedhost = 0;
    regs43(HKEY_LOCAL_MACHINE, "System\\CurrentControlSet\\Services\\VxD\\MSTCP", "HostName", n->host, sizeof n->host);
    regs43(HKEY_LOCAL_MACHINE, "System\\CurrentControlSet\\Services\\VxD\\MSTCP", "Domain", n->domain, sizeof n->domain);
    L = regv43(HKEY_LOCAL_MACHINE, "System\\CurrentControlSet\\Services\\VxD\\MSTCP", "NameServer", buf, sizeof buf);
    n->ndns = L > 0 ? ip4list43(buf, L, n->dns, 4) : 0;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "System\\CurrentControlSet\\Services\\Class\\NetTrans", 0, KEY_READ, &k) != ERROR_SUCCESS) return;
    for (j = 0; RegEnumKeyA(k, j, sub, sizeof sub) == ERROR_SUCCESS; j++) {
        N43_AD *a; int ni, nm, q;
        wsprintfA(key, "System\\CurrentControlSet\\Services\\Class\\NetTrans\\%s", sub);
        regs43(HKEY_LOCAL_MACHINE, key, "DriverDesc", dd, sizeof dd);
        if (!strstr(dd, "TCP/IP")) continue;
        a = add43(n);
        if (!a) break;
        wsprintfA(a->name, "NetTrans\\%s", sub);
        a->idx = (DWORD)n->n + 1;
        L = regv43(HKEY_LOCAL_MACHINE, key, "IPAddress", buf, sizeof buf);
        ni = L > 0 ? ip4list43(buf, L, ips, N43_MAXIP) : 0;
        L = regv43(HKEY_LOCAL_MACHINE, key, "IPMask", buf, sizeof buf);
        nm = L > 0 ? ip4list43(buf, L, msk, N43_MAXIP) : 0;
        if (!ni && !usedhost) {
            /* DHCP: the leased address, from the resolver's view of this host */
            ni = byname43(ips, N43_MAXIP, n->host, sizeof n->host);
            nm = 0; usedhost = 1; a->dhcp = ni > 0;
        }
        for (q = 0; q < ni; q++) sa4_43(&a->uni[a->nuni++], ips[q], q < nm ? plen43(msk[q]) : classful43(ips[q]));
        L = regv43(HKEY_LOCAL_MACHINE, key, "DefaultGateway", buf, sizeof buf);
        ni = L > 0 ? ip4list43(buf, L, ips, 4) : 0;
        for (q = 0; q < ni; q++) sa4_43(&a->gw[a->ngw++], ips[q], 0);
        for (q = 0; q < n->ndns; q++) sa4_43(&a->dns[a->ndns++], n->dns[q], 0);
        a2w43(a->suffix, n->domain, 64);
        a2w43(a->desc, dd, 132);
        wsprintfA(buf, "Local Area Connection %d", (int)a->idx - 1);
        a2w43(a->fname, buf, 132);
        a->up = a->nuni > 0;
    }
    RegCloseKey(k);
    /* the adapter each TCP/IP binding belongs to: Enum\<bus>\<device>\<instance>
     * (Class "Net") lists "MSTCP\<n>" under Bindings; Enum\Network\MSTCP\<n>
     * has Driver "NetTrans\<m>" */
    {
        HKEY e1, e2, e3, bk; DWORD a1, a2, a3, b; char s1[64], s2[200], s3[64], vn[64], cls[32], drv[64], ad[132];
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Enum", 0, KEY_READ, &e1) != ERROR_SUCCESS) return;
        for (a1 = 0; RegEnumKeyA(e1, a1, s1, sizeof s1) == ERROR_SUCCESS; a1++) {
            if (!lstrcmpiA(s1, "Network")) continue;
            if (RegOpenKeyExA(e1, s1, 0, KEY_READ, &e2) != ERROR_SUCCESS) continue;
            for (a2 = 0; RegEnumKeyA(e2, a2, s2, sizeof s2) == ERROR_SUCCESS; a2++) {
                if (RegOpenKeyExA(e2, s2, 0, KEY_READ, &e3) != ERROR_SUCCESS) continue;
                for (a3 = 0; RegEnumKeyA(e3, a3, s3, sizeof s3) == ERROR_SUCCESS; a3++) {
                    wsprintfA(key, "Enum\\%s\\%s\\%s", s1, s2, s3);
                    regs43(HKEY_LOCAL_MACHINE, key, "Class", cls, sizeof cls);
                    if (lstrcmpiA(cls, "Net")) continue;
                    regs43(HKEY_LOCAL_MACHINE, key, "DeviceDesc", ad, sizeof ad);
                    lstrcatA(key, "\\Bindings");
                    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, key, 0, KEY_READ, &bk) != ERROR_SUCCESS) continue;
                    for (b = 0; ; b++) {
                        DWORD vl = sizeof vn; int q;
                        if (RegEnumValueA(bk, b, vn, &vl, NULL, NULL, NULL, NULL) != ERROR_SUCCESS) break;
                        if (rexl_strnicmp(vn, "MSTCP\\", 6)) continue;
                        wsprintfA(s2 + 100, "Enum\\Network\\%s", vn);
                        regs43(HKEY_LOCAL_MACHINE, s2 + 100, "Driver", drv, sizeof drv);
                        for (q = 0; q < n->n; q++)
                            if (!lstrcmpiA(n->a[q].name, drv) && ad[0]) {
                                a2w43(n->a[q].desc, ad, 132);
                                if (strstr(ad, "Dial-Up") || strstr(ad, "Dial-up")) { n->a[q].type = 23; n->a[q].speed = 28800; }
                            }
                    }
                    RegCloseKey(bk);
                }
                RegCloseKey(e3);
            }
            RegCloseKey(e2);
        }
        RegCloseKey(e1);
    }
}

/* B: the system's GetAdaptersInfo */
static int src_ai43(N43_NET *n)
{
    typedef DWORD (WINAPI *PA)(N43_AI *, PULONG);
    typedef DWORD (WINAPI *PP)(ULONG, N43_PAI *, PULONG);
    typedef DWORD (WINAPI *PN)(N43_FI *, PULONG);
    typedef DWORD (WINAPI *PI)(N43_IFROW *);
    PA ga = (PA)host43("IPHLPAPI.DLL", "GetAdaptersInfo");
    PP gp = (PP)host43("IPHLPAPI.DLL", "GetPerAdapterInfo");
    PN gn = (PN)host43("IPHLPAPI.DLL", "GetNetworkParams");
    PI gi = (PI)host43("IPHLPAPI.DLL", "GetIfEntry");
    ULONG len = 0; N43_AI *list, *ai; BYTE *fb = NULL; ULONG fl = 0;
    if (!ga) return 0;
    if (gn && gn(NULL, &fl) == ERROR_BUFFER_OVERFLOW && fl && (fb = (BYTE *)HeapAlloc(GetProcessHeap(), 0, fl)) != NULL) {
        N43_FI *fi = (N43_FI *)fb; N43_IPS *s;
        if (gn(fi, &fl) == NO_ERROR) {
            rexl_strcpyn(n->host, fi->HostName, sizeof n->host);
            rexl_strcpyn(n->domain, fi->DomainName, sizeof n->domain);
            for (s = &fi->DnsServerList; s && n->ndns < 4; s = s->Next) { DWORD a; if (ip4p43(s->ip, &a) && a) n->dns[n->ndns++] = a; }
        }
        HeapFree(GetProcessHeap(), 0, fb);
    }
    if (ga(NULL, &len) != ERROR_BUFFER_OVERFLOW || !len) return 1;
    list = (N43_AI *)HeapAlloc(GetProcessHeap(), 0, len);
    if (!list) return 1;
    if (ga(list, &len) != NO_ERROR) { HeapFree(GetProcessHeap(), 0, list); return 1; }
    for (ai = list; ai; ai = ai->Next) {
        N43_AD *a = add43(n); N43_IPS *s; int k;
        if (!a) break;
        rexl_strcpyn(a->name, ai->AdapterName, sizeof a->name);
        a2w43(a->desc, ai->Description, 132);
        a->idx = ai->Index; a->type = ai->Type ? ai->Type : 6;
        if (ai->AddressLength <= 8) { a->maclen = ai->AddressLength; memcpy(a->mac, ai->Address, ai->AddressLength); }
        a->dhcp = ai->DhcpEnabled != 0;
        for (s = &ai->IpAddressList; s && a->nuni < N43_MAXIP; s = s->Next) {
            DWORD ip, m;
            if (ip4p43(s->ip, &ip) && ip) sa4_43(&a->uni[a->nuni++], ip, ip4p43(s->mask, &m) ? plen43(m) : classful43(ip));
        }
        for (s = &ai->GatewayList; s && a->ngw < 4; s = s->Next) { DWORD g; if (ip4p43(s->ip, &g) && g) sa4_43(&a->gw[a->ngw++], g, 0); }
        if (a->dhcp) ip4p43(ai->DhcpServer.ip, &a->dhcpsrv);
        if (gp) {
            ULONG pl = 0; N43_PAI *pa;
            if (gp(ai->Index, NULL, &pl) == ERROR_BUFFER_OVERFLOW && pl && (pa = (N43_PAI *)HeapAlloc(GetProcessHeap(), 0, pl)) != NULL) {
                if (gp(ai->Index, pa, &pl) == NO_ERROR)
                    for (s = &pa->DnsServerList; s && a->ndns < 4; s = s->Next) { DWORD d; if (ip4p43(s->ip, &d) && d) sa4_43(&a->dns[a->ndns++], d, 0); }
                HeapFree(GetProcessHeap(), 0, pa);
            }
        }
        if (!a->ndns) for (k = 0; k < n->ndns; k++) sa4_43(&a->dns[a->ndns++], n->dns[k], 0);
        a2w43(a->suffix, n->domain, 64);
        a->up = a->nuni > 0;
        if (gi) {
            N43_IFROW r; memset(&r, 0, sizeof r); r.dwIndex = ai->Index;
            if (gi(&r) == NO_ERROR) {
                a->up = r.dwOperStatus >= 4 && a->nuni > 0;   /* CONNECTED / OPERATIONAL */
                if (r.dwMtu) a->mtu = r.dwMtu;
                if (r.dwSpeed) a->speed = r.dwSpeed;
            }
        }
        /* the connection's name (Windows 2000: Control\Network\{class}\{id}\Connection) */
        {
            char key[300], nm[132];
            wsprintfA(key, "SYSTEM\\CurrentControlSet\\Control\\Network\\{4D36E972-E325-11CE-BFC1-08002BE10318}\\%s\\Connection", ai->AdapterName);
            regs43(HKEY_LOCAL_MACHINE, key, "Name", nm, sizeof nm);
            if (nm[0]) a2w43(a->fname, nm, 132); else wcpy43(a->fname, a->desc, 132);
        }
    }
    HeapFree(GetProcessHeap(), 0, list);
    return 1;
}

/* A: the system's GetAdaptersAddresses (XP layout at least) */
static int src_gaa43(N43_NET *n)
{
    typedef ULONG (WINAPI *P)(ULONG, ULONG, PVOID, N43_AA *, PULONG);
    P g = (P)host43("IPHLPAPI.DLL", "GetAdaptersAddresses");
    ULONG len = 16384; N43_AA *list = NULL, *aa; int tries, i, k;
    ULONG r = ERROR_BUFFER_OVERFLOW;
    N43_NET *pinfo;                                              /* masks / gateways / DHCP from B */
    /* (on the heap: the Open Watcom build has no stack probes, and a frame
     * larger than a page would step over the guard page of a new thread) */
    if (!g) return 0;
    for (tries = 0; tries < 3 && r == ERROR_BUFFER_OVERFLOW; tries++) {
        if (list) HeapFree(GetProcessHeap(), 0, list);
        list = (N43_AA *)HeapAlloc(GetProcessHeap(), 0, len);
        if (!list) return 0;
        r = g(0, 0x10 /* GAA_FLAG_INCLUDE_PREFIX */, NULL, list, &len);
    }
    if (r != NO_ERROR) { if (list) HeapFree(GetProcessHeap(), 0, list); return r == ERROR_NO_DATA; }
    pinfo = (N43_NET *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *pinfo);
    if (!pinfo) { HeapFree(GetProcessHeap(), 0, list); return 0; }
    src_ai43(pinfo);
    rexl_strcpyn(n->host, pinfo->host, sizeof n->host);
    rexl_strcpyn(n->domain, pinfo->domain, sizeof n->domain);
    n->ndns = pinfo->ndns; memcpy(n->dns, pinfo->dns, sizeof n->dns);
    for (aa = list; aa; aa = aa->Next) {
        N43_AD *a = add43(n), *b = NULL; N43_UNI *u; N43_DNS *d;
        if (!a) break;
        for (i = 0; i < pinfo->n; i++) if (!lstrcmpiA(pinfo->a[i].name, aa->AdapterName)) b = &pinfo->a[i];
        rexl_strcpyn(a->name, aa->AdapterName ? aa->AdapterName : "", sizeof a->name);
        if (aa->Description) wcpy43(a->desc, aa->Description, 132);
        if (aa->FriendlyName) wcpy43(a->fname, aa->FriendlyName, 132);
        if (aa->DnsSuffix) wcpy43(a->suffix, aa->DnsSuffix, 64);
        a->idx = aa->h.s.Flags; a->ip6idx = aa->Ipv6IfIndex;
        a->type = aa->IfType; a->mtu = aa->Mtu; a->up = aa->OperStatus == 1;
        a->loop = aa->IfType == 24;
        a->dhcp = (aa->Flags & 4) != 0;
        if (aa->PhysicalAddressLength <= 8) { a->maclen = aa->PhysicalAddressLength; memcpy(a->mac, aa->PhysicalAddress, a->maclen); }
        if (aa->h.s.Length >= sizeof(N43_AA) && aa->TransmitLinkSpeed) a->speed = aa->TransmitLinkSpeed;
        else if (b) a->speed = b->speed;
        for (u = aa->FirstUnicastAddress; u && a->nuni < N43_MAXIP; u = u->Next) {
            N43_ADDR *x = &a->uni[a->nuni];
            int L = u->Address.len, best = -1; N43_PFX *p;
            if (!u->Address.sa || L < 16 || L > 28) continue;
            memset(x, 0, sizeof *x); memcpy(x->sa, u->Address.sa, (size_t)L); x->len = L;
            if (isv4_43(x)) {
                DWORD ip = sa4get43(x);
                if (b) for (k = 0; k < b->nuni; k++) if (sa4get43(&b->uni[k]) == ip) best = b->uni[k].plen;
                if (best < 0 && a->loop) best = 8;
            }
            /* else the longest prefix of the adapter that holds the address */
            if (best < 0)
                for (p = aa->FirstPrefix; p; p = p->Next) {
                    const BYTE *ps = (const BYTE *)p->Address.sa; int pl = (int)p->PrefixLength, bits, ok = 1, by;
                    int off = L == 16 ? 4 : 8, max = L == 16 ? 32 : 128;
                    if (!ps || p->Address.len != L || ps[0] != x->sa[0] || pl >= max || pl <= best) continue;
                    for (bits = 0; bits < pl && ok; bits += 8) {
                        by = pl - bits >= 8 ? 0xFF : (0xFF << (8 - (pl - bits))) & 0xFF;
                        if ((ps[off + bits / 8] & by) != (x->sa[off + bits / 8] & by)) ok = 0;
                    }
                    if (ok) best = pl;
                }
            if (best < 0) best = isv4_43(x) ? classful43(sa4get43(x)) : 64;
            x->plen = (BYTE)best;
            a->nuni++;
        }
        for (d = aa->FirstDnsServerAddress; d && a->ndns < 4; d = d->Next) {
            N43_ADDR *x = &a->dns[a->ndns]; int L = d->Address.len;
            if (!d->Address.sa || L < 16 || L > 28) continue;
            memset(x, 0, sizeof *x); memcpy(x->sa, d->Address.sa, (size_t)L); x->len = L;
            a->ndns++;
        }
        if (b) {
            for (k = 0; k < b->ngw; k++) a->gw[a->ngw++] = b->gw[k];
            a->dhcpsrv = b->dhcpsrv;
        }
    }
    HeapFree(GetProcessHeap(), 0, list);
    HeapFree(GetProcessHeap(), 0, pinfo);
    return 1;
}

static DWORD sig43(const N43_NET *n)
{
    DWORD h = 2166136261UL; const BYTE *p; size_t i;
    int k;
    for (k = 0; k < n->n; k++) {
        const N43_AD *a = &n->a[k];
        p = (const BYTE *)a->name; for (i = 0; a->name[i]; i++) h = (h ^ p[i]) * 16777619UL;
        h = (h ^ a->idx) * 16777619UL; h = (h ^ (DWORD)a->up) * 16777619UL;
        p = (const BYTE *)a->uni; for (i = 0; i < sizeof(N43_ADDR) * (size_t)a->nuni; i++) h = (h ^ p[i]) * 16777619UL;
        p = (const BYTE *)a->gw;  for (i = 0; i < sizeof(N43_ADDR) * (size_t)a->ngw; i++) h = (h ^ p[i]) * 16777619UL;
        p = (const BYTE *)a->dns; for (i = 0; i < sizeof(N43_ADDR) * (size_t)a->ndns; i++) h = (h ^ p[i]) * 16777619UL;
    }
    return h;
}

/* a new picture into *n */
static void take43(N43_NET *n)
{
    int i, have = 0;
    DWORD v = GetVersion();
    memset(n, 0, sizeof *n);
    if (!src_gaa43(n)) {
        memset(n, 0, sizeof *n);
        if (!src_ai43(n)) {
            memset(n, 0, sizeof *n);
            if (v & 0x80000000UL) src_9x43(n); else src_nt43(n);
        }
    }
    for (i = 0; i < n->n; i++) if (!n->a[i].loop && n->a[i].nuni) have = 1;
    if (!have) {
        /* nothing configured where the source says: the host's own addresses */
        DWORD ips[N43_MAXIP]; int k, c = byname43(ips, N43_MAXIP, n->host, sizeof n->host);
        if (c > 0) {
            N43_AD *a = NULL;
            for (i = 0; i < n->n && !a; i++) if (!n->a[i].loop && !n->a[i].nuni) a = &n->a[i];
            if (!a && (a = add43(n)) != NULL) {
                lstrcpyA(a->name, "REX0");
                a2w43(a->desc, "Network adapter", 132);
                a2w43(a->fname, "Local Area Connection", 132);
                a->idx = (DWORD)n->n + 1;
            }
            if (a) {
                for (k = 0; k < c; k++) sa4_43(&a->uni[a->nuni++], ips[k], classful43(ips[k]));
                if (!a->ndns) for (k = 0; k < n->ndns; k++) sa4_43(&a->dns[a->ndns++], n->dns[k], 0);
                a->up = 1;
            }
        }
    }
    if (!n->host[0]) byname43(NULL, 0, n->host, sizeof n->host);
    if (!n->host[0]) { DWORD L = sizeof n->host; GetComputerNameA(n->host, &L); }
    loop43(n);
    /* the IPv6 index is the IPv4 one where the source has none */
    for (i = 0; i < n->n; i++) if (!n->a[i].ip6idx) n->a[i].ip6idx = n->a[i].idx;
    n->sig = sig43(n);
}

/* the current picture, at most two seconds old; the caller holds lock43 */
static N43_NET *snap43(int fresh)
{
    DWORD now = GetTickCount();
    if (!g43_net) {
        g43_net = (N43_NET *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *g43_net);
        if (!g43_net) return NULL;
        fresh = 1;
    }
    if (fresh || now - g43_tick > 2000) {
        N43_NET *t = (N43_NET *)HeapAlloc(GetProcessHeap(), 0, sizeof *t);
        if (t) { take43(t); memcpy(g43_net, t, sizeof *t); HeapFree(GetProcessHeap(), 0, t); }
        g43_tick = GetTickCount();
    }
    return g43_net;
}
static N43_AD *byidx43(N43_NET *n, DWORD idx)
{
    int i;
    for (i = 0; i < n->n; i++) if (n->a[i].idx == idx) return &n->a[i];
    for (i = 0; i < n->n; i++) if (idx && n->a[i].ip6idx == idx) return &n->a[i];
    return NULL;
}
static ULONGLONG luid43(const N43_AD *a) { return ((ULONGLONG)(a->type & 0xFFFF) << 48) | ((ULONGLONG)(a->idx & 0xFFFFFF) << 24); }
static N43_AD *byluid43(N43_NET *n, ULONGLONG l)
{
    int i;
    for (i = 0; i < n->n; i++) if (luid43(&n->a[i]) == l) return &n->a[i];
    return NULL;
}

/* DNS names for GetComputerNameEx (shimapi13.c, shimapi10.c): 1/5 host,
 * 2/6 domain, 3/7 host.domain; -1 = not a DNS type */
int n43_dnsname(int type, char *out, int cap)
{
    N43_NET *n; char t[300];
    if (type != 1 && type != 2 && type != 3 && type != 5 && type != 6 && type != 7) return -1;
    lock43();
    n = snap43(0);
    t[0] = 0;
    if (n) {
        if (type == 1 || type == 5) lstrcpyA(t, n->host);
        else if (type == 2 || type == 6) lstrcpyA(t, n->domain);
        else { lstrcpyA(t, n->host); if (n->domain[0]) { lstrcatA(t, "."); lstrcatA(t, n->domain); } }
    }
    unlock43();
    rexl_strcpyn(out, t, cap);
    return lstrlenA(out);
}

/* ======================================================================== */
/*  GetAdaptersAddresses                                                     */
/* ======================================================================== */
#define AL8(x) (((x) + 7) & ~(SIZE_T)7)
typedef struct { BYTE *base; SIZE_T used, cap; } N43_BUF;
static void *put43(N43_BUF *b, SIZE_T sz)
{
    void *p;
    b->used = AL8(b->used);
    p = b->base && b->used + sz <= b->cap ? b->base + b->used : NULL;
    if (p) memset(p, 0, sz);
    b->used += sz;
    return p;
}
static WCHAR *putw43(N43_BUF *b, const WCHAR *s)
{
    int L = wlen43(s);
    WCHAR *p = (WCHAR *)put43(b, (SIZE_T)(L + 1) * sizeof(WCHAR));
    if (p) memcpy(p, s, (SIZE_T)(L + 1) * sizeof(WCHAR));
    return p;
}
static void *putsa43(N43_BUF *b, const N43_ADDR *x)
{
    BYTE *p = (BYTE *)put43(b, (SIZE_T)x->len);
    if (p) memcpy(p, x->sa, (SIZE_T)x->len);
    return p;
}
static int famok43(ULONG fam, const N43_ADDR *x)
{
    if (fam == 0) return 1;
    if (fam == 2) return isv4_43(x);
    if (fam == 23) return x->len == 28 && x->sa[0] == 23;
    return 0;
}
/* serialise the picture; returns the size needed */
static SIZE_T gaa43(N43_NET *n, ULONG fam, ULONG flags, BYTE *base, SIZE_T cap, int *count)
{
    N43_BUF b; N43_AA *prev = NULL; int i, k;
    b.base = base; b.used = 0; b.cap = cap;
    *count = 0;
    for (i = 0; i < n->n; i++) {
        N43_AD *a = &n->a[i]; N43_AA *aa; char *nm;
        N43_UNI *lu = NULL; N43_DNS *ld = NULL; N43_PFX *lp = NULL;
        int has = 0;
        for (k = 0; k < a->nuni; k++) if (famok43(fam, &a->uni[k])) has = 1;
        if (!has && fam == 23) continue;                         /* no IPv6 on this interface */
        aa = (N43_AA *)put43(&b, sizeof *aa);
        (*count)++;
        if (aa) {
            aa->h.s.Length = sizeof *aa; aa->h.s.Flags = a->idx;
            if (prev) prev->Next = aa;
            prev = aa;
        }
        nm = (char *)put43(&b, (SIZE_T)lstrlenA(a->name) + 1);
        if (nm) lstrcpyA(nm, a->name);
        if (!(flags & 1)) for (k = 0; k < a->nuni; k++) {        /* GAA_FLAG_SKIP_UNICAST */
            N43_UNI *u;
            if (!famok43(fam, &a->uni[k])) continue;
            u = (N43_UNI *)put43(&b, sizeof *u);
            {
                void *sa = putsa43(&b, &a->uni[k]);
                if (u) {
                    u->h.s.Length = sizeof *u;
                    u->Address.sa = sa; u->Address.len = a->uni[k].len;
                    u->PrefixOrigin = a->dhcp ? 3 : 1;           /* IpPrefixOriginDhcp / Manual */
                    u->SuffixOrigin = a->dhcp ? 3 : 1;
                    if (a->loop) u->PrefixOrigin = u->SuffixOrigin = 2;   /* WellKnown */
                    u->DadState = 4;                             /* IpDadStatePreferred */
                    u->ValidLifetime = u->PreferredLifetime = u->LeaseLifetime = 0xFFFFFFFFUL;
                    u->OnLinkPrefixLength = a->uni[k].plen;
                    if (lu) lu->Next = u; else if (aa) aa->FirstUnicastAddress = u;
                    lu = u;
                }
            }
        }
        if (!(flags & 8)) for (k = 0; k < a->ndns; k++) {        /* GAA_FLAG_SKIP_DNS_SERVER */
            N43_DNS *d;
            if (!famok43(fam, &a->dns[k])) continue;
            d = (N43_DNS *)put43(&b, sizeof *d);
            {
                void *sa = putsa43(&b, &a->dns[k]);
                if (d) {
                    d->h.s.Length = sizeof *d; d->Address.sa = sa; d->Address.len = a->dns[k].len;
                    if (ld) ld->Next = d; else if (aa) aa->FirstDnsServerAddress = d;
                    ld = d;
                }
            }
        }
        if (flags & 0x10) for (k = 0; k < a->nuni; k++) {        /* GAA_FLAG_INCLUDE_PREFIX */
            N43_ADDR px = a->uni[k]; N43_PFX *p; int bits, off, max;
            if (!famok43(fam, &px)) continue;
            off = px.len == 16 ? 4 : 8; max = px.len == 16 ? 32 : 128;
            for (bits = 0; bits < max; bits += 8) {
                int keep = px.plen - bits;
                int m = keep >= 8 ? 0xFF : keep <= 0 ? 0 : (0xFF << (8 - keep)) & 0xFF;
                px.sa[off + bits / 8] = (BYTE)(px.sa[off + bits / 8] & m);
            }
            p = (N43_PFX *)put43(&b, sizeof *p);
            {
                void *sa = putsa43(&b, &px);
                if (p) {
                    p->h.s.Length = sizeof *p; p->Address.sa = sa; p->Address.len = px.len; p->PrefixLength = px.plen;
                    if (lp) lp->Next = p; else if (aa) aa->FirstPrefix = p;
                    lp = p;
                }
            }
        }
        if (flags & 0x80) {                                      /* GAA_FLAG_INCLUDE_GATEWAYS */
            N43_DNS *lg = NULL;
            for (k = 0; k < a->ngw; k++) {
                N43_DNS *d;
                if (!famok43(fam, &a->gw[k])) continue;
                d = (N43_DNS *)put43(&b, sizeof *d);
                {
                    void *sa = putsa43(&b, &a->gw[k]);
                    if (d) {
                        d->h.s.Length = sizeof *d; d->Address.sa = sa; d->Address.len = a->gw[k].len;
                        if (lg) lg->Next = d; else if (aa) aa->FirstGatewayAddress = d;
                        lg = d;
                    }
                }
            }
        }
        {
            WCHAR *sfx = putw43(&b, a->suffix), *ds = putw43(&b, a->desc);
            WCHAR *fn = putw43(&b, (flags & 0x20) ? L"" : a->fname);
            void *dh = NULL;
            N43_ADDR ds4;
            if (a->dhcpsrv) { sa4_43(&ds4, a->dhcpsrv, 0); dh = putsa43(&b, &ds4); }
            if (aa) {
                aa->AdapterName = nm;
                aa->DnsSuffix = sfx; aa->Description = ds; aa->FriendlyName = fn;
                memcpy(aa->PhysicalAddress, a->mac, 8); aa->PhysicalAddressLength = a->maclen;
                aa->Flags = 0x80 | (a->dhcp ? 4 : 0) | (a->loop ? 0 : 1);   /* IPV4_ENABLED, DHCP, DDNS */
                for (k = 0; k < a->nuni; k++) if (a->uni[k].len == 28) aa->Flags |= 0x100;
                aa->Mtu = a->mtu; aa->IfType = a->type;
                aa->OperStatus = a->up ? 1 : 2;
                aa->Ipv6IfIndex = (aa->Flags & 0x100) ? a->ip6idx : 0;
                aa->ZoneIndices[0] = a->idx; aa->ZoneIndices[1] = a->idx; aa->ZoneIndices[14] = 1; aa->ZoneIndices[15] = 1;
                aa->TransmitLinkSpeed = aa->ReceiveLinkSpeed = a->speed;
                aa->Ipv4Metric = a->loop ? 75 : 20; aa->Ipv6Metric = aa->Ipv4Metric;
                aa->Luid = luid43(a);
                if (dh) { aa->Dhcpv4Server.sa = dh; aa->Dhcpv4Server.len = 16; }
                aa->CompartmentId = 1;
                aa->ConnectionType = 1;                         /* NET_IF_CONNECTION_DEDICATED */
                aa->NetworkGuid.Data1 = a->idx;
            }
        }
    }
    return b.used ? AL8(b.used) : 0;
}

REXAPI ULONG WINAPI rex_GetAdaptersAddresses(ULONG fam, ULONG flags, PVOID r, PVOID addrs, PULONG cb)
{
    N43_NET *n; SIZE_T need; int cnt;
    (void)r;
    if (!cb || (fam != 0 && fam != 2 && fam != 23)) return ERROR_INVALID_PARAMETER;
    lock43();
    n = snap43(0);
    if (!n) { unlock43(); return ERROR_NOT_ENOUGH_MEMORY; }
    need = gaa43(n, fam, flags, NULL, 0, &cnt);
    if (!cnt) { unlock43(); return ERROR_NO_DATA; }
    if (!addrs || *cb < need) { *cb = (ULONG)need; unlock43(); return ERROR_BUFFER_OVERFLOW; }
    gaa43(n, fam, flags, (BYTE *)addrs, *cb, &cnt);
    unlock43();
    return NO_ERROR;
}

/* ======================================================================== */
/*  the IPv4 calls of Windows 98 / NT 4.0 SP4                                */
/* ======================================================================== */
static void ips43(N43_IPS *s, DWORD ip, DWORD mask)
{
    memset(s, 0, sizeof *s);
    ip4s43(ip, s->ip); ip4s43(mask, s->mask);
}

REXAPI DWORD WINAPI rex_GetAdaptersInfo(PVOID out, PULONG len)
{
    typedef DWORD (WINAPI *P)(PVOID, PULONG);
    P h = (P)host43("IPHLPAPI.DLL", "GetAdaptersInfo");
    N43_NET *n; ULONG need = 0; int i, k, cnt = 0;
    if (h) return h(out, len);
    if (!len) return ERROR_INVALID_PARAMETER;
    lock43();
    n = snap43(0);
    if (!n) { unlock43(); return ERROR_NOT_ENOUGH_MEMORY; }
    for (i = 0; i < n->n; i++) {
        int v4 = 0;
        if (n->a[i].loop) continue;
        for (k = 0; k < n->a[i].nuni; k++) if (isv4_43(&n->a[i].uni[k])) v4++;
        need += sizeof(N43_AI) + (ULONG)(v4 > 1 ? v4 - 1 : 0) * sizeof(N43_IPS) + (ULONG)(n->a[i].ngw > 1 ? n->a[i].ngw - 1 : 0) * sizeof(N43_IPS);
        cnt++;
    }
    if (!cnt) { unlock43(); return ERROR_NO_DATA; }
    if (!out || *len < need) { *len = need; unlock43(); return ERROR_BUFFER_OVERFLOW; }
    {
        BYTE *p = (BYTE *)out; N43_AI *prev = NULL;
        N43_IPS *extra;
        for (i = 0; i < n->n; i++) {
            N43_AD *a = &n->a[i]; N43_AI *ai = (N43_AI *)p; N43_IPS *ls; int first = 1;
            if (a->loop) continue;
            memset(ai, 0, sizeof *ai);
            p += sizeof *ai; extra = (N43_IPS *)p;
            if (prev) prev->Next = ai;
            prev = ai;
            ai->ComboIndex = a->idx;
            rexl_strcpyn(ai->AdapterName, a->name, sizeof ai->AdapterName);
            WideCharToMultiByte(CP_ACP, 0, a->desc, -1, ai->Description, sizeof ai->Description, NULL, NULL);
            ai->AddressLength = a->maclen; memcpy(ai->Address, a->mac, 8);
            ai->Index = a->idx; ai->Type = a->type; ai->DhcpEnabled = (UINT)a->dhcp;
            ls = &ai->IpAddressList;
            for (k = 0; k < a->nuni; k++) {
                if (!isv4_43(&a->uni[k])) continue;
                if (!first) { ls->Next = extra; ls = extra++; }
                ips43(ls, sa4get43(&a->uni[k]), mask43(a->uni[k].plen));
                first = 0;
            }
            if (first) { lstrcpyA(ls->ip, "0.0.0.0"); lstrcpyA(ls->mask, "0.0.0.0"); }
            ai->CurrentIpAddress = first ? NULL : &ai->IpAddressList;
            ls = &ai->GatewayList; first = 1;
            for (k = 0; k < a->ngw; k++) {
                if (!first) { ls->Next = extra; ls = extra++; }
                ips43(ls, sa4get43(&a->gw[k]), 0xFFFFFFFFUL);
                first = 0;
            }
            if (first) { lstrcpyA(ls->ip, "0.0.0.0"); lstrcpyA(ls->mask, "0.0.0.0"); }
            if (a->dhcpsrv) ips43(&ai->DhcpServer, a->dhcpsrv, 0xFFFFFFFFUL);
            else { lstrcpyA(ai->DhcpServer.ip, "0.0.0.0"); lstrcpyA(ai->DhcpServer.mask, "0.0.0.0"); }
            lstrcpyA(ai->PrimaryWinsServer.ip, "0.0.0.0"); lstrcpyA(ai->SecondaryWinsServer.ip, "0.0.0.0");
            p = (BYTE *)extra;
        }
    }
    unlock43();
    return NO_ERROR;
}

static ULONG fixedinfo43(N43_NET *n, N43_FI *fi, ULONG cap)
{
    ULONG need = sizeof(N43_FI) + (ULONG)(n->ndns > 1 ? n->ndns - 1 : 0) * sizeof(N43_IPS);
    int k;
    if (!fi || cap < need) return need;
    memset(fi, 0, need);
    rexl_strcpyn(fi->HostName, n->host, sizeof fi->HostName);
    rexl_strcpyn(fi->DomainName, n->domain, sizeof fi->DomainName);
    for (k = 0; k < n->ndns; k++) {
        N43_IPS *s = k ? (N43_IPS *)(fi + 1) + (k - 1) : &fi->DnsServerList;
        ips43(s, n->dns[k], 0);
        s->mask[0] = 0;
        if (k) (k == 1 ? &fi->DnsServerList : (N43_IPS *)(fi + 1) + (k - 2))->Next = s;
    }
    fi->CurrentDnsServer = n->ndns ? &fi->DnsServerList : NULL;
    fi->NodeType = 1;                                            /* BROADCAST_NODETYPE */
    fi->EnableDns = n->ndns > 0;
    return 0;
}
REXAPI DWORD WINAPI rex_GetNetworkParams(LPVOID info, PULONG len)
{
    typedef DWORD (WINAPI *P)(LPVOID, PULONG);
    P h = (P)host43("IPHLPAPI.DLL", "GetNetworkParams");
    N43_NET *n; ULONG need;
    if (h) return h(info, len);
    if (!len) return ERROR_INVALID_PARAMETER;
    lock43();
    n = snap43(0);
    if (!n) { unlock43(); return ERROR_NOT_ENOUGH_MEMORY; }
    need = fixedinfo43(n, NULL, 0);
    if (!info || *len < need) { *len = need; unlock43(); return ERROR_BUFFER_OVERFLOW; }
    fixedinfo43(n, (N43_FI *)info, *len);
    unlock43();
    return NO_ERROR;
}
REXAPI DWORD WINAPI rex_GetPerAdapterInfo(ULONG idx, PVOID out, PULONG len)
{
    typedef DWORD (WINAPI *P)(ULONG, PVOID, PULONG);
    P h = (P)host43("IPHLPAPI.DLL", "GetPerAdapterInfo");
    N43_NET *n; N43_AD *a; ULONG need; int k, nd = 0;
    if (h) return h(idx, out, len);
    if (!len) return ERROR_INVALID_PARAMETER;
    lock43();
    n = snap43(0);
    a = n ? byidx43(n, idx) : NULL;
    if (!a || a->loop) { unlock43(); return ERROR_NO_DATA; }
    for (k = 0; k < a->ndns; k++) if (isv4_43(&a->dns[k])) nd++;
    need = sizeof(N43_PAI) + (ULONG)(nd > 1 ? nd - 1 : 0) * sizeof(N43_IPS);
    if (!out || *len < need) { *len = need; unlock43(); return ERROR_BUFFER_OVERFLOW; }
    {
        N43_PAI *pa = (N43_PAI *)out; N43_IPS *ls = &pa->DnsServerList, *extra = (N43_IPS *)(pa + 1); int first = 1;
        memset(pa, 0, need);
        for (k = 0; k < a->ndns; k++) {
            if (!isv4_43(&a->dns[k])) continue;
            if (!first) { ls->Next = extra; ls = extra++; }
            ips43(ls, sa4get43(&a->dns[k]), 0); ls->mask[0] = 0;
            first = 0;
        }
        pa->CurrentDnsServer = first ? NULL : &pa->DnsServerList;
    }
    unlock43();
    return NO_ERROR;
}
REXAPI DWORD WINAPI rex_GetIpAddrTable(PVOID t, PULONG size, BOOL order)
{
    typedef DWORD (WINAPI *P)(PVOID, PULONG, BOOL);
    P h = (P)host43("IPHLPAPI.DLL", "GetIpAddrTable");
    N43_NET *n; ULONG need, cnt = 0; int i, k;
    (void)order;                                                 /* the rows come in index order */
    if (h) return h(t, size, order);
    if (!size) return ERROR_INVALID_PARAMETER;
    lock43();
    n = snap43(0);
    if (!n) { unlock43(); return ERROR_NOT_ENOUGH_MEMORY; }
    for (i = 0; i < n->n; i++) for (k = 0; k < n->a[i].nuni; k++) if (isv4_43(&n->a[i].uni[k])) cnt++;
    need = sizeof(DWORD) + cnt * sizeof(N43_IPROW);
    if (!t || *size < need) { *size = need; unlock43(); return ERROR_INSUFFICIENT_BUFFER; }
    {
        DWORD *num = (DWORD *)t; N43_IPROW *r = (N43_IPROW *)(num + 1);
        *num = cnt;
        for (i = 0; i < n->n; i++) for (k = 0; k < n->a[i].nuni; k++) {
            DWORD ip;
            if (!isv4_43(&n->a[i].uni[k])) continue;
            ip = sa4get43(&n->a[i].uni[k]);
            memset(r, 0, sizeof *r);
            r->addr = ip; r->index = n->a[i].idx; r->mask = mask43(n->a[i].uni[k].plen);
            r->bcast = 1; r->reasm = 65535; r->type = (USHORT)(k == 0 ? 1 : 0);   /* MIB_IPADDR_PRIMARY */
            r++;
        }
    }
    unlock43();
    return NO_ERROR;
}
static void ifrow43(const N43_AD *a, N43_IFROW *r)
{
    int i;
    memset(r, 0, sizeof *r);
    for (i = 0; a->name[i] && i < 255; i++) r->wszName[i] = (WCHAR)(BYTE)a->name[i];
    r->dwIndex = a->idx; r->dwType = a->type; r->dwMtu = a->mtu;
    r->dwSpeed = a->speed > 0xFFFFFFFFUL ? 0xFFFFFFFFUL : (DWORD)a->speed;
    r->dwPhysAddrLen = a->maclen; memcpy(r->bPhysAddr, a->mac, 8);
    r->dwAdminStatus = 1;
    r->dwOperStatus = a->up ? 5 : 2;                             /* OPERATIONAL / UNREACHABLE */
    r->dwDescrLen = (DWORD)WideCharToMultiByte(CP_ACP, 0, a->desc, -1, (char *)r->bDescr, sizeof r->bDescr, NULL, NULL);
}
REXAPI DWORD WINAPI rex_GetIfEntry(LPVOID row)
{
    typedef DWORD (WINAPI *P)(LPVOID);
    P h = (P)host43("IPHLPAPI.DLL", "GetIfEntry");
    N43_NET *n; N43_AD *a; N43_IFROW *r = (N43_IFROW *)row;
    if (h) return h(row);
    if (!r) return ERROR_INVALID_PARAMETER;
    lock43();
    n = snap43(0);
    a = n ? byidx43(n, r->dwIndex) : NULL;
    if (a) ifrow43(a, r);
    unlock43();
    return a ? NO_ERROR : ERROR_INVALID_DATA;
}
REXAPI DWORD WINAPI rex_GetIfTable(PVOID t, PULONG size, BOOL order)
{
    typedef DWORD (WINAPI *P)(PVOID, PULONG, BOOL);
    P h = (P)host43("IPHLPAPI.DLL", "GetIfTable");
    N43_NET *n; ULONG need; int i;
    (void)order;
    if (h) return h(t, size, order);
    if (!size) return ERROR_INVALID_PARAMETER;
    lock43();
    n = snap43(0);
    if (!n) { unlock43(); return ERROR_NOT_ENOUGH_MEMORY; }
    need = sizeof(DWORD) + (ULONG)n->n * sizeof(N43_IFROW);
    if (!t || *size < need) { *size = need; unlock43(); return ERROR_INSUFFICIENT_BUFFER; }
    *(DWORD *)t = (DWORD)n->n;
    for (i = 0; i < n->n; i++) ifrow43(&n->a[i], (N43_IFROW *)((DWORD *)t + 1) + i);
    unlock43();
    return NO_ERROR;
}
REXAPI DWORD WINAPI rex_GetNumberOfInterfaces(PDWORD num)
{
    typedef DWORD (WINAPI *P)(PDWORD);
    P h = (P)host43("IPHLPAPI.DLL", "GetNumberOfInterfaces");
    N43_NET *n;
    if (h) return h(num);
    if (!num) return ERROR_INVALID_PARAMETER;
    lock43(); n = snap43(0); *num = n ? (DWORD)n->n : 0; unlock43();
    return NO_ERROR;
}

/* the routes: loopback, each interface's subnets, the default route through
 * each gateway; 9x/NT 3.x keep no other table that can be read */
static int routes43(N43_NET *n, N43_FWROW *out, int max)
{
    int i, k, c = 0;
    for (i = 0; i < n->n && c < max; i++) {
        N43_AD *a = &n->a[i];
        for (k = 0; k < a->nuni && c < max; k++) {
            DWORD ip, m;
            if (!isv4_43(&a->uni[k])) continue;
            ip = sa4get43(&a->uni[k]); m = mask43(a->uni[k].plen);
            memset(&out[c], 0, sizeof out[c]);
            out[c].dest = ip & m; out[c].mask = m; out[c].nexthop = ip; out[c].ifindex = a->idx;
            out[c].type = 3; out[c].proto = 2; out[c].m1 = a->loop ? 1 : 20;   /* DIRECT, LOCAL */
            out[c].m2 = out[c].m3 = out[c].m4 = out[c].m5 = 0xFFFFFFFFUL;
            c++;
        }
        for (k = 0; k < a->ngw && c < max; k++) {
            if (!isv4_43(&a->gw[k])) continue;
            memset(&out[c], 0, sizeof out[c]);
            out[c].nexthop = sa4get43(&a->gw[k]); out[c].ifindex = a->idx;
            out[c].type = 4; out[c].proto = 3; out[c].m1 = 20 + (DWORD)k;      /* INDIRECT, NETMGMT */
            out[c].m2 = out[c].m3 = out[c].m4 = out[c].m5 = 0xFFFFFFFFUL;
            c++;
        }
    }
    return c;
}
/* the best IPv4 route to dest: the longest matching prefix, then the metric */
static int best43(N43_NET *n, DWORD dest, N43_FWROW *best)
{
    N43_FWROW r[32]; int c = routes43(n, r, 32), i, bi = -1, bl = -1;
    if (((const BYTE *)&dest)[0] == 127) {
        for (i = 0; i < c; i++) if (r[i].ifindex == 1) { *best = r[i]; return 1; }
    }
    for (i = 0; i < c; i++) {
        int pl = plen43(r[i].mask);
        if ((dest & r[i].mask) != r[i].dest) continue;
        if (pl > bl || (pl == bl && r[i].m1 < r[bi].m1)) { bl = pl; bi = i; }
    }
    if (bi < 0) return 0;
    *best = r[bi];
    return 1;
}
REXAPI DWORD WINAPI rex_GetIpForwardTable(PVOID t, PULONG size, BOOL order)
{
    typedef DWORD (WINAPI *P)(PVOID, PULONG, BOOL);
    P h = (P)host43("IPHLPAPI.DLL", "GetIpForwardTable");
    N43_NET *n; N43_FWROW r[32]; int c; ULONG need;
    (void)order;
    if (h) return h(t, size, order);
    if (!size) return ERROR_INVALID_PARAMETER;
    lock43();
    n = snap43(0);
    c = n ? routes43(n, r, 32) : 0;
    unlock43();
    if (!c) return ERROR_NO_DATA;
    need = sizeof(DWORD) + (ULONG)c * sizeof(N43_FWROW);
    if (!t || *size < need) { *size = need; return ERROR_INSUFFICIENT_BUFFER; }
    *(DWORD *)t = (DWORD)c;
    memcpy((DWORD *)t + 1, r, (size_t)c * sizeof(N43_FWROW));
    return NO_ERROR;
}
REXAPI DWORD WINAPI rex_GetBestRoute(DWORD dest, DWORD src, PVOID row)
{
    typedef DWORD (WINAPI *P)(DWORD, DWORD, PVOID);
    P h = (P)host43("IPHLPAPI.DLL", "GetBestRoute");
    N43_NET *n; int ok;
    (void)src;
    if (h) return h(dest, src, row);
    if (!row) return ERROR_INVALID_PARAMETER;
    lock43(); n = snap43(0); ok = n && best43(n, dest, (N43_FWROW *)row); unlock43();
    return ok ? NO_ERROR : ERROR_HOST_UNREACHABLE;
}
REXAPI DWORD WINAPI rex_GetBestInterface(DWORD dest, PDWORD idx)
{
    typedef DWORD (WINAPI *P)(DWORD, PDWORD);
    P h = (P)host43("IPHLPAPI.DLL", "GetBestInterface");
    N43_NET *n; N43_FWROW r; int ok;
    if (h) return h(dest, idx);
    if (!idx) return ERROR_INVALID_PARAMETER;
    lock43(); n = snap43(0); ok = n && best43(n, dest, &r); unlock43();
    if (!ok) return ERROR_HOST_UNREACHABLE;
    *idx = r.ifindex;
    return NO_ERROR;
}
REXAPI DWORD WINAPI rex_GetBestInterfaceEx(const BYTE *sa, PDWORD idx)
{
    typedef DWORD (WINAPI *P)(const BYTE *, PDWORD);
    P h = (P)host43("IPHLPAPI.DLL", "GetBestInterfaceEx");
    DWORD a;
    if (h) return h(sa, idx);
    if (!sa || !idx) return ERROR_INVALID_PARAMETER;
    if (sa[0] != 2 || sa[1] != 0) return ERROR_NOT_SUPPORTED;   /* no IPv6 stack */
    memcpy(&a, sa + 4, 4);
    return rex_GetBestInterface(a, idx);
}

/* IP_INTERFACE_INFO: "\DEVICE\TCPIP_<adapter name>" for every adapter but loopback */
REXAPI DWORD WINAPI rex_GetInterfaceInfo(PVOID t, PULONG size)
{
    typedef DWORD (WINAPI *P)(PVOID, PULONG);
    P h = (P)host43("IPHLPAPI.DLL", "GetInterfaceInfo");
    N43_NET *n; ULONG need; int i, c = 0;
    typedef struct { ULONG Index; WCHAR Name[128]; } MAP;
    if (h) return h(t, size);
    if (!size) return ERROR_INVALID_PARAMETER;
    lock43();
    n = snap43(0);
    if (!n) { unlock43(); return ERROR_NOT_ENOUGH_MEMORY; }
    for (i = 0; i < n->n; i++) if (!n->a[i].loop) c++;
    need = sizeof(LONG) + (ULONG)c * sizeof(MAP);
    if (!c) { unlock43(); return ERROR_NO_DATA; }
    if (!t || *size < need) { *size = need; unlock43(); return ERROR_INSUFFICIENT_BUFFER; }
    *(LONG *)t = c;
    {
        MAP *m = (MAP *)((LONG *)t + 1);
        for (i = 0; i < n->n; i++) {
            char nm[300];
            if (n->a[i].loop) continue;
            wsprintfA(nm, "\\DEVICE\\TCPIP_%s", n->a[i].name);
            m->Index = n->a[i].idx;
            a2w43(m->Name, nm, 128);
            m++;
        }
    }
    unlock43();
    return NO_ERROR;
}
REXAPI DWORD WINAPI rex_GetAdapterIndex(LPWSTR name, PULONG idx)
{
    typedef DWORD (WINAPI *P)(LPWSTR, PULONG);
    P h = (P)host43("IPHLPAPI.DLL", "GetAdapterIndex");
    N43_NET *n; int i, L, k; DWORD r = ERROR_DEV_NOT_EXIST;
    if (h) return h(name, idx);
    if (!name || !idx) return ERROR_INVALID_PARAMETER;
    L = wlen43(name);
    lock43();
    n = snap43(0);
    for (i = 0; n && i < n->n; i++) {
        const char *an = n->a[i].name; int al = lstrlenA(an);
        if (al > L) continue;
        for (k = 0; k < al; k++) {
            WCHAR x = name[L - al + k], y = (WCHAR)(BYTE)an[k];
            if (x >= 'a' && x <= 'z') x = (WCHAR)(x - 32);
            if (y >= 'a' && y <= 'z') y = (WCHAR)(y - 32);
            if (x != y) break;
        }
        if (k == al) { *idx = n->a[i].idx; r = NO_ERROR; break; }
    }
    unlock43();
    return r;
}

/* ======================================================================== */
/*  Vista: LUIDs, names, rows                                                */
/* ======================================================================== */
static const char *ifpfx43(DWORD type)
{
    switch (type) {
    case 24: return "loopback";
    case 23: return "ppp";
    case 71: return "wireless";
    case 131: return "tunnel";
    default: return "ethernet";
    }
}
REXAPI DWORD WINAPI rex_ConvertInterfaceIndexToLuid(DWORD idx, ULONGLONG *luid)
{
    typedef DWORD (WINAPI *P)(DWORD, ULONGLONG *);
    P h = (P)host43("IPHLPAPI.DLL", "ConvertInterfaceIndexToLuid");
    N43_NET *n; N43_AD *a;
    if (h) return h(idx, luid);
    if (!luid) return ERROR_INVALID_PARAMETER;
    lock43(); n = snap43(0); a = n ? byidx43(n, idx) : NULL; if (a) *luid = luid43(a); unlock43();
    if (!a) { *luid = 0; return ERROR_FILE_NOT_FOUND; }
    return NO_ERROR;
}
REXAPI DWORD WINAPI rex_ConvertInterfaceLuidToIndex(const ULONGLONG *luid, PDWORD idx)
{
    typedef DWORD (WINAPI *P)(const ULONGLONG *, PDWORD);
    P h = (P)host43("IPHLPAPI.DLL", "ConvertInterfaceLuidToIndex");
    N43_NET *n; N43_AD *a;
    if (h) return h(luid, idx);
    if (!luid || !idx) return ERROR_INVALID_PARAMETER;
    lock43(); n = snap43(0); a = n ? byluid43(n, *luid) : NULL; if (a) *idx = a->idx; unlock43();
    return a ? NO_ERROR : ERROR_FILE_NOT_FOUND;
}
/* "<type>_<n>": the n-th interface of that type, from 0 (Vista's names) */
static int lname43(N43_NET *n, const N43_AD *a, char *out)
{
    int i, c = 0;
    for (i = 0; i < n->n && &n->a[i] != a; i++) if (!lstrcmpA(ifpfx43(n->a[i].type), ifpfx43(a->type))) c++;
    return wsprintfA(out, "%s_%d", ifpfx43(a->type), c);
}
REXAPI DWORD WINAPI rex_ConvertInterfaceLuidToNameA(const ULONGLONG *luid, char *name, SIZE_T cch)
{
    typedef DWORD (WINAPI *P)(const ULONGLONG *, char *, SIZE_T);
    P h = (P)host43("IPHLPAPI.DLL", "ConvertInterfaceLuidToNameA");
    N43_NET *n; N43_AD *a; char nm[64]; int L = -1;
    if (h) return h(luid, name, cch);
    if (!luid || !name) return ERROR_INVALID_PARAMETER;
    lock43(); n = snap43(0); a = n ? byluid43(n, *luid) : NULL; if (a) L = lname43(n, a, nm); unlock43();
    if (L < 0) return ERROR_FILE_NOT_FOUND;
    if ((SIZE_T)L >= cch) return ERROR_NOT_ENOUGH_MEMORY;
    lstrcpyA(name, nm);
    return NO_ERROR;
}
REXAPI DWORD WINAPI rex_ConvertInterfaceLuidToNameW(const ULONGLONG *luid, LPWSTR name, SIZE_T cch)
{
    typedef DWORD (WINAPI *P)(const ULONGLONG *, LPWSTR, SIZE_T);
    P h = (P)host43("IPHLPAPI.DLL", "ConvertInterfaceLuidToNameW");
    char nm[64]; DWORD r; int i;
    if (h) return h(luid, name, cch);
    if (!name) return ERROR_INVALID_PARAMETER;
    r = rex_ConvertInterfaceLuidToNameA(luid, nm, sizeof nm);
    if (r) return r;
    if ((SIZE_T)lstrlenA(nm) >= cch) return ERROR_NOT_ENOUGH_MEMORY;
    for (i = 0; nm[i]; i++) name[i] = (WCHAR)nm[i];
    name[i] = 0;
    return NO_ERROR;
}
REXAPI DWORD WINAPI rex_ConvertInterfaceNameToLuidA(const char *name, ULONGLONG *luid)
{
    typedef DWORD (WINAPI *P)(const char *, ULONGLONG *);
    P h = (P)host43("IPHLPAPI.DLL", "ConvertInterfaceNameToLuidA");
    N43_NET *n; int i; char nm[64]; DWORD r = ERROR_INVALID_NAME;
    if (h) return h(name, luid);
    if (!name || !luid) return ERROR_INVALID_PARAMETER;
    lock43();
    n = snap43(0);
    for (i = 0; n && i < n->n; i++) {
        lname43(n, &n->a[i], nm);
        if (!lstrcmpiA(nm, name)) { *luid = luid43(&n->a[i]); r = NO_ERROR; break; }
    }
    unlock43();
    return r;
}
REXAPI DWORD WINAPI rex_ConvertInterfaceNameToLuidW(LPCWSTR name, ULONGLONG *luid)
{
    typedef DWORD (WINAPI *P)(LPCWSTR, ULONGLONG *);
    P h = (P)host43("IPHLPAPI.DLL", "ConvertInterfaceNameToLuidW");
    char nm[64]; int i;
    if (h) return h(name, luid);
    if (!name || !luid) return ERROR_INVALID_PARAMETER;
    for (i = 0; name[i] && i < 63; i++) nm[i] = (char)(name[i] < 128 ? name[i] : '?');
    nm[i] = 0;
    if (name[i]) return ERROR_INVALID_NAME;
    return rex_ConvertInterfaceNameToLuidA(nm, luid);
}
REXAPI char *WINAPI rex_if_indextoname(ULONG idx, char *buf)
{
    typedef char *(WINAPI *P)(ULONG, char *);
    P h = (P)host43("IPHLPAPI.DLL", "if_indextoname");
    ULONGLONG l;
    if (h) return h(idx, buf);
    if (!buf || rex_ConvertInterfaceIndexToLuid(idx, &l) != NO_ERROR) return NULL;
    return rex_ConvertInterfaceLuidToNameA(&l, buf, 256) == NO_ERROR ? buf : NULL;
}
REXAPI ULONG WINAPI rex_if_nametoindex(const char *name)
{
    typedef ULONG (WINAPI *P)(const char *);
    P h = (P)host43("IPHLPAPI.DLL", "if_nametoindex");
    ULONGLONG l; DWORD idx;
    if (h) return h(name);
    if (!name || rex_ConvertInterfaceNameToLuidA(name, &l) != NO_ERROR) return 0;
    return rex_ConvertInterfaceLuidToIndex(&l, &idx) == NO_ERROR ? idx : 0;
}

/* SOCKADDR_INET from an N43_ADDR */
static void sinet43(BYTE *o, const N43_ADDR *x) { memset(o, 0, 28); memcpy(o, x->sa, (size_t)x->len); }

/* MIB_UNICASTIPADDRESS_ROW (80 bytes) */
static void unirow43(BYTE *r, const N43_AD *a, const N43_ADDR *x)
{
    ULONGLONG l = luid43(a);
    memset(r, 0, 80);
    sinet43(r, x);
    memcpy(r + 32, &l, 8);
    *(DWORD *)(r + 40) = a->idx;
    *(DWORD *)(r + 44) = a->loop ? 2 : a->dhcp ? 3 : 1;          /* PrefixOrigin */
    *(DWORD *)(r + 48) = a->loop ? 2 : a->dhcp ? 3 : 1;          /* SuffixOrigin */
    *(DWORD *)(r + 52) = 0xFFFFFFFFUL; *(DWORD *)(r + 56) = 0xFFFFFFFFUL;
    r[60] = x->plen;
    *(DWORD *)(r + 64) = 4;                                      /* IpDadStatePreferred */
}
REXAPI DWORD WINAPI rex_GetUnicastIpAddressTable(USHORT fam, PVOID *table)
{
    typedef DWORD (WINAPI *P)(USHORT, PVOID *);
    P h = (P)host43("IPHLPAPI.DLL", "GetUnicastIpAddressTable");
    N43_NET *n; int i, k, c = 0; BYTE *t;
    if (h) return h(fam, table);
    if (!table || (fam != 0 && fam != 2 && fam != 23)) return ERROR_INVALID_PARAMETER;
    *table = NULL;
    lock43();
    n = snap43(0);
    if (!n) { unlock43(); return ERROR_NOT_ENOUGH_MEMORY; }
    for (i = 0; i < n->n; i++) for (k = 0; k < n->a[i].nuni; k++) if (famok43(fam, &n->a[i].uni[k])) c++;
    if (!c) { unlock43(); return ERROR_NOT_FOUND; }
    t = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 8 + (SIZE_T)c * 80);
    if (!t) { unlock43(); return ERROR_NOT_ENOUGH_MEMORY; }
    *(ULONG *)t = (ULONG)c; c = 0;
    for (i = 0; i < n->n; i++) for (k = 0; k < n->a[i].nuni; k++)
        if (famok43(fam, &n->a[i].uni[k])) unirow43(t + 8 + (SIZE_T)c++ * 80, &n->a[i], &n->a[i].uni[k]);
    unlock43();
    *table = t;
    return NO_ERROR;
}
/* MIB_IPINTERFACE_ROW (168 bytes): Family, InterfaceLuid / InterfaceIndex in */
static void ifirow43(BYTE *r, const N43_AD *a, USHORT fam)
{
    ULONGLONG l = luid43(a);
    memset(r + 2, 0, 166);
    *(USHORT *)r = fam;
    memcpy(r + 8, &l, 8);
    *(DWORD *)(r + 16) = a->idx;
    *(DWORD *)(r + 20) = 0xFFFF;                                 /* MaxReassemblySize */
    r[42] = 0; r[43] = 0;                                        /* WeakHostSend / Receive */
    r[44] = 1;                                                   /* UseAutomaticMetric */
    r[45] = 1;                                                   /* UseNeighborUnreachabilityDetection */
    *(DWORD *)(r + 52) = 1;                                      /* RouterDiscoveryBehavior: enabled */
    *(DWORD *)(r + 56) = 1;                                      /* DadTransmits */
    *(DWORD *)(r + 60) = 30000; *(DWORD *)(r + 64) = 1000;       /* BaseReachableTime, RetransmitTime */
    *(DWORD *)(r + 68) = 600000;                                 /* PathMtuDiscoveryTimeout */
    *(DWORD *)(r + 80) = a->idx; *(DWORD *)(r + 84) = a->idx;    /* ZoneIndices */
    *(DWORD *)(r + 136) = 1; *(DWORD *)(r + 140) = 1;
    *(DWORD *)(r + 148) = a->loop ? 75 : 20;                     /* Metric */
    *(DWORD *)(r + 152) = a->mtu;                                /* NlMtu */
    r[156] = (BYTE)a->up;                                        /* Connected */
    r[158] = (BYTE)!a->loop; r[159] = (BYTE)!a->loop;            /* Neighbor / Router discovery */
    *(DWORD *)(r + 160) = 30000;                                 /* ReachableTime */
}
REXAPI DWORD WINAPI rex_GetIpInterfaceEntry(PVOID row)
{
    typedef DWORD (WINAPI *P)(PVOID);
    P h = (P)host43("IPHLPAPI.DLL", "GetIpInterfaceEntry");
    BYTE *r = (BYTE *)row; N43_NET *n; N43_AD *a = NULL; USHORT fam; ULONGLONG l; int i, ok = 0;
    if (h) return h(row);
    if (!r) return ERROR_INVALID_PARAMETER;
    fam = *(USHORT *)r;
    if (fam != 2 && fam != 23) return ERROR_INVALID_PARAMETER;
    memcpy(&l, r + 8, 8);
    lock43();
    n = snap43(0);
    if (n) a = l ? byluid43(n, l) : byidx43(n, *(DWORD *)(r + 16));
    if (a) for (i = 0; i < a->nuni; i++) if (famok43(fam, &a->uni[i])) ok = 1;
    if (a && ok) ifirow43(r, a, fam);
    unlock43();
    return a && ok ? NO_ERROR : ERROR_NOT_FOUND;
}
/* MIB_IPINTERFACE_TABLE: every card once for each family it has an address of */
REXAPI DWORD WINAPI rex_GetIpInterfaceTable(USHORT fam, PVOID *table)
{
    typedef DWORD (WINAPI *P)(USHORT, PVOID *);
    P h = (P)host43("IPHLPAPI.DLL", "GetIpInterfaceTable");
    N43_NET *n; int i, k, f, c = 0; BYTE *t; static const USHORT fams[2] = { 2, 23 };
    if (h) return h(fam, table);
    if (!table || (fam != 0 && fam != 2 && fam != 23)) return ERROR_INVALID_PARAMETER;
    *table = NULL;
    lock43();
    n = snap43(0);
    if (!n) { unlock43(); return ERROR_NOT_ENOUGH_MEMORY; }
    t = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 8 + (SIZE_T)n->n * 2 * 168);
    if (!t) { unlock43(); return ERROR_NOT_ENOUGH_MEMORY; }
    for (i = 0; i < n->n; i++) for (f = 0; f < 2; f++) {
        if (fam && fam != fams[f]) continue;
        for (k = 0; k < n->a[i].nuni; k++) if (famok43(fams[f], &n->a[i].uni[k])) { ifirow43(t + 8 + (SIZE_T)c++ * 168, &n->a[i], fams[f]); break; }
    }
    unlock43();
    if (!c) { HeapFree(GetProcessHeap(), 0, t); return ERROR_NOT_FOUND; }
    *(ULONG *)t = (ULONG)c; *table = t;
    return NO_ERROR;
}
/* MIB_IF_ROW2 (1352 bytes): the card itself, for programs of Windows Vista and later (Java 21 lists the cards so) */
static void ifrow2_43(BYTE *r, const N43_AD *a)
{
    ULONGLONG l = luid43(a), sp = a->speed; int i;
    memset(r, 0, 1352);
    memcpy(r, &l, 8); *(DWORD *)(r + 8) = a->idx;
    *(DWORD *)(r + 12) = 0x58455200UL | a->idx; for (i = 0; i < 8 && i < (int)a->maclen; i++) r[20 + i] = a->mac[i];       /* InterfaceGuid: one of its own, always the same */
    for (i = 0; a->fname[i] && i < 256; i++) ((WCHAR *)(r + 28))[i] = a->fname[i];                                              /* Alias */
    for (i = 0; a->desc[i] && i < 256; i++) ((WCHAR *)(r + 542))[i] = a->desc[i];
    *(DWORD *)(r + 1056) = a->maclen; memcpy(r + 1060, a->mac, 8); memcpy(r + 1092, a->mac, 8);
    *(DWORD *)(r + 1124) = a->mtu; *(DWORD *)(r + 1128) = a->type;
    *(DWORD *)(r + 1136) = a->loop ? 17 : 0;                     /* MediaType: loopback / 802.3 */
    *(DWORD *)(r + 1140) = a->loop ? 0 : 14;                     /* PhysicalMediumType: unspecified / 802.3 */
    *(DWORD *)(r + 1144) = a->loop ? 1 : 2; *(DWORD *)(r + 1148) = 0;                                                           /* loopback / broadcast; both ways */
    r[1152] = (BYTE)(a->loop ? 0 : 5) | (BYTE)(a->up ? 0 : 0x10);                                                               /* hardware, connector present; not connected */
    *(DWORD *)(r + 1156) = a->up ? 1 : 2; *(DWORD *)(r + 1160) = 1; *(DWORD *)(r + 1164) = a->up ? 1 : 2;                       /* OperStatus, AdminStatus, MediaConnectState */
    *(DWORD *)(r + 1184) = 1;                                    /* ConnectionType: dedicated */
    memcpy(r + 1192, &sp, 8); memcpy(r + 1200, &sp, 8);
}
static DWORD iftable2_43(PVOID *table)
{
    N43_NET *n; int i; BYTE *t;
    if (!table) return ERROR_INVALID_PARAMETER;
    *table = NULL;
    lock43();
    n = snap43(0);
    t = n ? (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 8 + (SIZE_T)n->n * 1352) : NULL;
    if (t) { *(ULONG *)t = (ULONG)n->n; for (i = 0; i < n->n; i++) ifrow2_43(t + 8 + (SIZE_T)i * 1352, &n->a[i]); }
    unlock43();
    *table = t;
    return t ? NO_ERROR : ERROR_NOT_ENOUGH_MEMORY;
}
REXAPI DWORD WINAPI rex_GetIfTable2(PVOID *table)
{
    typedef DWORD (WINAPI *P)(PVOID *); P h = (P)host43("IPHLPAPI.DLL", "GetIfTable2");
    return h ? h(table) : iftable2_43(table);
}
REXAPI DWORD WINAPI rex_GetIfTable2Ex(int level, PVOID *table)
{
    typedef DWORD (WINAPI *P)(int, PVOID *); P h = (P)host43("IPHLPAPI.DLL", "GetIfTable2Ex");
    if (h) return h(level, table);
    return level < 0 || level > 2 ? ERROR_INVALID_PARAMETER : iftable2_43(table);
}
static DWORD ifentry2_43(BYTE *r)
{
    ULONGLONG l; N43_NET *n; N43_AD *a = NULL;
    if (!r) return ERROR_INVALID_PARAMETER;
    memcpy(&l, r, 8);
    if (!l && !*(DWORD *)(r + 8)) return ERROR_INVALID_PARAMETER;
    lock43();
    n = snap43(0);
    if (n) a = l ? byluid43(n, l) : byidx43(n, *(DWORD *)(r + 8));
    if (a) ifrow2_43(r, a);
    unlock43();
    return a ? NO_ERROR : ERROR_FILE_NOT_FOUND;
}
REXAPI DWORD WINAPI rex_GetIfEntry2(PVOID row) { typedef DWORD (WINAPI *P)(PVOID); P h = (P)host43("IPHLPAPI.DLL", "GetIfEntry2"); return h ? h(row) : ifentry2_43((BYTE *)row); }
REXAPI DWORD WINAPI rex_GetIfEntry2Ex(int level, PVOID row) { typedef DWORD (WINAPI *P)(int, PVOID); P h = (P)host43("IPHLPAPI.DLL", "GetIfEntry2Ex"); return h ? h(level, row) : ifentry2_43((BYTE *)row); }
REXAPI DWORD WINAPI rex_GetUnicastIpAddressEntry(PVOID row)      /* Address, and the card by luid or number */
{
    typedef DWORD (WINAPI *P)(PVOID); P h = (P)host43("IPHLPAPI.DLL", "GetUnicastIpAddressEntry");
    BYTE *r = (BYTE *)row; ULONGLONG l; N43_NET *n; N43_AD *a = NULL; int k, ok = 0; USHORT fam;
    if (h) return h(row);
    if (!r) return ERROR_INVALID_PARAMETER;
    fam = *(USHORT *)r; memcpy(&l, r + 32, 8);
    if ((fam != 2 && fam != 23) || (!l && !*(DWORD *)(r + 40))) return ERROR_INVALID_PARAMETER;
    lock43();
    n = snap43(0);
    if (n) a = l ? byluid43(n, l) : byidx43(n, *(DWORD *)(r + 40));
    if (a) for (k = 0; k < a->nuni && !ok; k++) if (*(USHORT *)a->uni[k].sa == fam && !memcmp(a->uni[k].sa + (fam == 2 ? 4 : 8), r + (fam == 2 ? 4 : 8), fam == 2 ? 4 : 16)) { unirow43(r, a, &a->uni[k]); ok = 1; }
    unlock43();
    return ok ? NO_ERROR : a ? ERROR_NOT_FOUND : ERROR_FILE_NOT_FOUND;
}
/* MIB_IPFORWARD_ROW2 (104 bytes) */
static void fwrow2_43(BYTE *r, const N43_AD *a, const N43_FWROW *f)
{
    ULONGLONG l = luid43(a); N43_ADDR x;
    memset(r, 0, 104);
    memcpy(r, &l, 8);
    *(DWORD *)(r + 8) = a->idx;
    sa4_43(&x, f->dest, 0); sinet43(r + 12, &x); r[40] = (BYTE)plen43(f->mask);
    sa4_43(&x, f->type == 4 ? f->nexthop : 0, 0); sinet43(r + 44, &x);
    *(DWORD *)(r + 76) = 0xFFFFFFFFUL; *(DWORD *)(r + 80) = 0xFFFFFFFFUL;
    *(DWORD *)(r + 84) = f->m1 > 20 ? f->m1 - 20 : 0;           /* the route's metric, without the interface's */
    *(DWORD *)(r + 88) = f->proto;
    r[92] = (BYTE)a->loop; r[93] = 1; r[94] = 0; r[95] = 1;
}
REXAPI DWORD WINAPI rex_GetBestRoute2(const ULONGLONG *luid, DWORD idx, const BYTE *src, const BYTE *dst,
                                      ULONG opts, PVOID bestrow, PVOID bestsrc)
{
    typedef DWORD (WINAPI *P)(const ULONGLONG *, DWORD, const BYTE *, const BYTE *, ULONG, PVOID, PVOID);
    P h = (P)host43("IPHLPAPI.DLL", "GetBestRoute2");
    N43_NET *n; N43_FWROW f; N43_AD *a; DWORD d; int ok = 0, k;
    (void)luid; (void)idx; (void)src; (void)opts;
    if (h) return h(luid, idx, src, dst, opts, bestrow, bestsrc);
    if (!dst || !bestrow || !bestsrc) return ERROR_INVALID_PARAMETER;
    if (dst[0] != 2 || dst[1] != 0) return ERROR_NETWORK_UNREACHABLE;      /* no IPv6 stack */
    memcpy(&d, dst + 4, 4);
    lock43();
    n = snap43(0);
    if (n && best43(n, d, &f) && (a = byidx43(n, f.ifindex)) != NULL) {
        fwrow2_43((BYTE *)bestrow, a, &f);
        for (k = 0; k < a->nuni; k++) if (isv4_43(&a->uni[k])) { sinet43((BYTE *)bestsrc, &a->uni[k]); break; }
        ok = k < a->nuni;
    }
    unlock43();
    return ok ? NO_ERROR : ERROR_NETWORK_UNREACHABLE;
}

/* ======================================================================== */
/*  change notification                                                      */
/* ======================================================================== */
#define N43_MAXW 32
typedef struct { LPOVERLAPPED ov; HANDLE wait; int kind; } N43_WAIT;          /* kind 0 addr, 1 route */
typedef struct N43_REG {
    DWORD magic; int kind;                                       /* 0 interface, 1 unicast, 2 route */
    USHORT fam; void *cb; void *ctx; int initial, dead;
    struct N43_REG *next;
} N43_REG;
#define N43_MAGIC 0x4E52584EUL
static N43_WAIT g43_w[N43_MAXW]; static int g43_nw;
static N43_REG *g43_regs;
static HANDLE g43_thread, g43_wake, g43_pseudo;
static DWORD g43_tid;
static N43_NET *g43_last;
static CRITICAL_SECTION g43_cbcs; static long volatile g43_cbst;

typedef void (WINAPI *N43_CB)(void *, void *, int);

static void callrow43(N43_REG *r, N43_NET *n, const N43_AD *a, int what)
{
    BYTE row[256]; int k;
    N43_CB cb = (N43_CB)r->cb;
    if (r->kind == 0) {
        USHORT fams[2]; int nf = 0, f;
        if (r->fam != 23) fams[nf++] = 2;
        if (r->fam != 2) for (k = 0; k < a->nuni; k++) if (a->uni[k].len == 28) { fams[nf++] = 23; break; }
        for (f = 0; f < nf; f++) { ifirow43(row, a, fams[f]); cb(r->ctx, row, what); }
    } else if (r->kind == 1) {
        for (k = 0; k < a->nuni; k++) if (famok43(r->fam, &a->uni[k])) { unirow43(row, a, &a->uni[k]); cb(r->ctx, row, what); }
    } else {
        N43_FWROW fr[32]; int c = routes43(n, fr, 32);
        if (r->fam == 23) return;
        for (k = 0; k < c; k++) if (fr[k].ifindex == a->idx) { fwrow2_43(row, a, &fr[k]); cb(r->ctx, row, what); }
    }
}

/* the differences between two pictures, to every live registration */
static void fire43(N43_NET *old, N43_NET *now)
{
    N43_REG *r; int i, j;
    rexl_cs_once(&g43_cbst, &g43_cbcs);
    EnterCriticalSection(&g43_cbcs);
    for (r = g43_regs; r; r = r->next) {
        if (r->dead) continue;
        if (r->initial) { r->initial = 0; ((N43_CB)r->cb)(r->ctx, NULL, 3); continue; }  /* MibInitialNotification */
        if (!old) continue;
        for (i = 0; i < now->n; i++) {
            const N43_AD *a = &now->a[i]; int found = -1;
            for (j = 0; j < old->n; j++) if (old->a[j].idx == a->idx) found = j;
            if (found < 0) callrow43(r, now, a, 1);              /* MibAddInstance */
            else if (memcmp(old->a[found].uni, a->uni, sizeof a->uni) || old->a[found].nuni != a->nuni ||
                     old->a[found].up != a->up || old->a[found].ngw != a->ngw || memcmp(old->a[found].gw, a->gw, sizeof a->gw)) {
                if (r->kind == 1) {                              /* addresses: the ones that went, then the ones that came */
                    callrow43(r, old, &old->a[found], 2);
                    callrow43(r, now, a, 1);
                } else callrow43(r, now, a, 0);                  /* MibParameterNotification */
            }
        }
        for (j = 0; j < old->n; j++) {
            int found = 0;
            for (i = 0; i < now->n; i++) if (now->a[i].idx == old->a[j].idx) found = 1;
            if (!found) callrow43(r, old, &old->a[j], 2);       /* MibDeleteInstance */
        }
    }
    LeaveCriticalSection(&g43_cbcs);
}
static void complete43(int kind, DWORD status)
{
    int i;
    for (i = 0; i < g43_nw; ) {
        if (kind < 0 || g43_w[i].kind == kind || status != 0) {
            if (g43_w[i].ov) {
                g43_w[i].ov->Internal = status; g43_w[i].ov->InternalHigh = 0;
                if (g43_w[i].ov->hEvent) SetEvent(g43_w[i].ov->hEvent);
            }
            if (g43_w[i].wait) SetEvent(g43_w[i].wait);
            g43_w[i] = g43_w[--g43_nw];
        } else i++;
    }
}
static DWORD WINAPI watch43(LPVOID p)
{
    (void)p;
    for (;;) {
        N43_NET *now, *old = NULL; int pending, changed;
        WaitForSingleObject(g43_wake, 2000);
        lock43();
        now = snap43(1);
        changed = now && g43_last && now->sig != g43_last->sig;
        if (changed) {
            complete43(-1, 0);                                   /* address and route waits */
            old = (N43_NET *)HeapAlloc(GetProcessHeap(), 0, sizeof *old);
            if (old) memcpy(old, g43_last, sizeof *old);
        }
        if (now && g43_last) memcpy(g43_last, now, sizeof *now);
        pending = g43_regs != NULL;
        {
            N43_NET *cur = NULL;
            if (pending && now) { cur = (N43_NET *)HeapAlloc(GetProcessHeap(), 0, sizeof *cur); if (cur) memcpy(cur, now, sizeof *cur); }
            unlock43();
            if (cur) { fire43(changed ? old : NULL, cur); HeapFree(GetProcessHeap(), 0, cur); }
        }
        if (old) HeapFree(GetProcessHeap(), 0, old);
    }
}
/* start the watcher; the caller holds lock43 */
static int start43(void)
{
    if (g43_thread) return 1;
    if (!g43_last) {
        N43_NET *n = snap43(1);
        g43_last = (N43_NET *)HeapAlloc(GetProcessHeap(), 0, sizeof *g43_last);
        if (!g43_last || !n) return 0;
        memcpy(g43_last, n, sizeof *n);
    }
    if (!g43_wake) g43_wake = CreateEventA(NULL, FALSE, FALSE, NULL);
    g43_thread = CreateThread(NULL, 0, watch43, NULL, 0, &g43_tid);
    return g43_thread != NULL;
}
static DWORD notify43(HANDLE *h, LPOVERLAPPED ov, int kind)
{
    HANDLE w = NULL;
    lock43();
    if (!start43() || g43_nw >= N43_MAXW) { unlock43(); return ERROR_NOT_ENOUGH_MEMORY; }
    if (!ov) w = CreateEventA(NULL, TRUE, FALSE, NULL);
    if (!ov && !w) { unlock43(); return ERROR_NOT_ENOUGH_MEMORY; }
    g43_w[g43_nw].ov = ov; g43_w[g43_nw].wait = w; g43_w[g43_nw].kind = kind; g43_nw++;
    if (ov) {
        ov->Internal = 0x103;                                    /* STATUS_PENDING */
        if (ov->hEvent) ResetEvent(ov->hEvent);
        if (!g43_pseudo) g43_pseudo = CreateEventA(NULL, TRUE, FALSE, NULL);
        if (h) *h = g43_pseudo;
    }
    unlock43();
    if (ov) return ERROR_IO_PENDING;
    WaitForSingleObject(w, INFINITE);
    CloseHandle(w);
    return NO_ERROR;
}
REXAPI DWORD WINAPI rex_NotifyAddrChange(HANDLE *h, LPOVERLAPPED ov)
{
    typedef DWORD (WINAPI *P)(HANDLE *, LPOVERLAPPED);
    P host = (P)host43("IPHLPAPI.DLL", "NotifyAddrChange");
    if (host) return host(h, ov);
    if (ov && !h) return ERROR_INVALID_PARAMETER;
    return notify43(h, ov, 0);
}
REXAPI DWORD WINAPI rex_NotifyRouteChange(HANDLE *h, LPOVERLAPPED ov)
{
    typedef DWORD (WINAPI *P)(HANDLE *, LPOVERLAPPED);
    P host = (P)host43("IPHLPAPI.DLL", "NotifyRouteChange");
    if (host) return host(h, ov);
    if (ov && !h) return ERROR_INVALID_PARAMETER;
    return notify43(h, ov, 1);
}
REXAPI BOOL WINAPI rex_CancelIPChangeNotify(LPOVERLAPPED ov)
{
    typedef BOOL (WINAPI *P)(LPOVERLAPPED);
    P host = (P)host43("IPHLPAPI.DLL", "CancelIPChangeNotify");
    int i, found = 0;
    if (host) return host(ov);
    if (!ov) return FALSE;
    lock43();
    for (i = 0; i < g43_nw; i++)
        if (g43_w[i].ov == ov) {
            ov->Internal = 0xC0000120UL;                         /* STATUS_CANCELLED: ERROR_OPERATION_ABORTED */
            ov->InternalHigh = 0;
            if (ov->hEvent) SetEvent(ov->hEvent);
            g43_w[i] = g43_w[--g43_nw];
            found = 1;
            break;
        }
    unlock43();
    return found;
}
static DWORD reg43(int kind, USHORT fam, void *cb, void *ctx, BOOLEAN init, HANDLE *h)
{
    N43_REG *r;
    if (!cb || !h || (fam != 0 && fam != 2 && fam != 23)) return ERROR_INVALID_PARAMETER;
    r = (N43_REG *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *r);
    if (!r) return ERROR_NOT_ENOUGH_MEMORY;
    r->magic = N43_MAGIC; r->kind = kind; r->fam = fam; r->cb = cb; r->ctx = ctx; r->initial = init != 0;
    rexl_cs_once(&g43_cbst, &g43_cbcs);
    lock43();
    if (!start43()) { unlock43(); HeapFree(GetProcessHeap(), 0, r); return ERROR_NOT_ENOUGH_MEMORY; }
    unlock43();
    /* not under lock43: the watcher calls back holding g43_cbcs, and a
     * callback may ask for the adapters (lock43) */
    EnterCriticalSection(&g43_cbcs);
    r->next = g43_regs; g43_regs = r;
    LeaveCriticalSection(&g43_cbcs);
    if (init && g43_wake) SetEvent(g43_wake);                    /* the initial call comes from the watcher */
    *h = (HANDLE)r;
    return NO_ERROR;
}
REXAPI DWORD WINAPI rex_NotifyIpInterfaceChange(USHORT fam, PVOID cb, PVOID ctx, BOOLEAN init, HANDLE *h)
{
    typedef DWORD (WINAPI *P)(USHORT, PVOID, PVOID, BOOLEAN, HANDLE *);
    P host = (P)host43("IPHLPAPI.DLL", "NotifyIpInterfaceChange");
    if (host) return host(fam, cb, ctx, init, h);
    return reg43(0, fam, cb, ctx, init, h);
}
REXAPI DWORD WINAPI rex_NotifyUnicastIpAddressChange(USHORT fam, PVOID cb, PVOID ctx, BOOLEAN init, HANDLE *h)
{
    typedef DWORD (WINAPI *P)(USHORT, PVOID, PVOID, BOOLEAN, HANDLE *);
    P host = (P)host43("IPHLPAPI.DLL", "NotifyUnicastIpAddressChange");
    if (host) return host(fam, cb, ctx, init, h);
    return reg43(1, fam, cb, ctx, init, h);
}
REXAPI DWORD WINAPI rex_NotifyRouteChange2(USHORT fam, PVOID cb, PVOID ctx, BOOLEAN init, HANDLE *h)
{
    typedef DWORD (WINAPI *P)(USHORT, PVOID, PVOID, BOOLEAN, HANDLE *);
    P host = (P)host43("IPHLPAPI.DLL", "NotifyRouteChange2");
    if (host) return host(fam, cb, ctx, init, h);
    return reg43(2, fam, cb, ctx, init, h);
}
REXAPI DWORD WINAPI rex_CancelMibChangeNotify2(HANDLE h)
{
    typedef DWORD (WINAPI *P)(HANDLE);
    P host = (P)host43("IPHLPAPI.DLL", "CancelMibChangeNotify2");
    N43_REG *r = (N43_REG *)h, **pp; int found = 0;
    if (host) return host(h);
    if (!r) return ERROR_INVALID_PARAMETER;
    rexl_cs_once(&g43_cbst, &g43_cbcs);
    /* the watcher holds g43_cbcs while it calls: taking it waits for a
     * running callback (a callback that cancels its own registration runs
     * on the watcher, which owns the section already) */
    EnterCriticalSection(&g43_cbcs);
    for (pp = &g43_regs; *pp; pp = &(*pp)->next)
        if (*pp == r) { *pp = r->next; found = 1; break; }
    LeaveCriticalSection(&g43_cbcs);
    if (!found || r->magic != N43_MAGIC) return ERROR_INVALID_HANDLE;
    r->magic = 0;
    if (GetCurrentThreadId() == g43_tid) r->dead = 1;            /* freed never: fire43 may still walk it */
    else HeapFree(GetProcessHeap(), 0, r);
    return NO_ERROR;
}

/* ======================================================================== */
/*  NLA: WSALookupServiceBegin / Next / End                                   */
/* ======================================================================== */
typedef struct { ULONG cbSize; BYTE *pBlobData; } N43_BLOB;
typedef struct {                                                 /* WSAQUERYSETW / WSAQUERYSETA */
    DWORD dwSize; void *lpszServiceInstanceName; GUID *lpServiceClassId; void *lpVersion;
    void *lpszComment; DWORD dwNameSpace; GUID *lpNSProviderId; void *lpszContext;
    DWORD dwNumberOfProtocols; void *lpafpProtocols; void *lpszQueryString;
    DWORD dwNumberOfCsAddrs; void *lpcsaBuffer; DWORD dwOutputFlags; N43_BLOB *lpBlob;
} N43_QS;
static const GUID g43_nla = { 0x0037e515, 0xb5c9, 0x4a43, { 0xba, 0xda, 0x8b, 0x48, 0xa8, 0x7a, 0xd2, 0x39 } };
#define N43_NS_NLA 15
typedef struct { DWORD magic; int pos, n; DWORD type[N43_MAXA], speed[N43_MAXA]; char name[N43_MAXA][64]; WCHAR net[N43_MAXA][64]; } N43_LK;
#define N43_LKMAGIC 0x4C4B4E52UL

static N43_LK *g43_lk[16];
static int lkown43(HANDLE h)
{
    int i, r = 0;
    lock43();
    for (i = 0; i < 16; i++) if (g43_lk[i] && (HANDLE)g43_lk[i] == h) r = 1;
    unlock43();
    return r;
}
static int begin43(N43_QS *q, DWORD flags, HANDLE *h, int wide)
{
    typedef int (WINAPI *P)(N43_QS *, DWORD, HANDLE *);
    N43_LK *lk; N43_NET *n; int i, slot = -1;
    if (!q || !h) { wsaerr43(10014); return -1; }                 /* WSAEFAULT */
    if (q->dwNameSpace != N43_NS_NLA &&
        !(q->dwNameSpace == 0 && q->lpServiceClassId && !memcmp(q->lpServiceClassId, &g43_nla, sizeof(GUID)))) {
        P host = (P)host43("WS2_32.DLL", wide ? "WSALookupServiceBeginW" : "WSALookupServiceBeginA");
        if (host) return host(q, flags, h);
        wsaerr43(10108);                                         /* WSASERVICE_NOT_FOUND */
        return -1;
    }
    lk = (N43_LK *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *lk);
    if (!lk) { wsaerr43(10055); return -1; }                     /* WSAENOBUFS */
    lk->magic = N43_LKMAGIC;
    lock43();
    n = snap43(0);
    for (i = 0; n && i < n->n; i++) {
        N43_AD *a = &n->a[i];
        if (a->loop || !a->up || !a->nuni || lk->n >= N43_MAXA) continue;
        lk->type[lk->n] = a->type;
        lk->speed[lk->n] = a->speed > 0xFFFFFFFFUL ? 0xFFFFFFFFUL : (DWORD)a->speed;
        rexl_strcpyn(lk->name[lk->n], a->name, 64);
        wcpy43(lk->net[lk->n], a->suffix[0] ? a->suffix : a->fname, 64);
        lk->n++;
    }
    for (i = 0; i < 16; i++) if (!g43_lk[i]) { slot = i; break; }
    if (slot >= 0) g43_lk[slot] = lk;
    unlock43();
    if (slot < 0) { HeapFree(GetProcessHeap(), 0, lk); wsaerr43(10055); return -1; }
    *h = (HANDLE)lk;
    return 0;
}
static int next43(HANDLE h, DWORD flags, LPDWORD len, N43_QS *q, int wide)
{
    typedef int (WINAPI *P)(HANDLE, DWORD, LPDWORD, N43_QS *);
    N43_LK *lk = (N43_LK *)h;
    int cs = wide ? 2 : 1;
    if (!lkown43(h)) {
        P host = (P)host43("WS2_32.DLL", wide ? "WSALookupServiceNextW" : "WSALookupServiceNextA");
        if (host) return host(h, flags, len, q);
        wsaerr43(6);                                             /* WSA_INVALID_HANDLE */
        return -1;
    }
    if (!len) { wsaerr43(10014); return -1; }
    for (;;) {
        SIZE_T need, nl, al; int k;
        if (lk->pos >= lk->n) { wsaerr43(10110); return -1; }    /* WSA_E_NO_MORE */
        nl = (SIZE_T)(wlen43(lk->net[lk->pos]) + 1) * (SIZE_T)cs;
        al = (SIZE_T)lstrlenA(lk->name[lk->pos]) + 1;
        need = sizeof(N43_QS) + sizeof(GUID) + 40;
        if (flags & 0x10) need += nl;                            /* LUP_RETURN_NAME */
        if (flags & 0x200) need += sizeof(N43_BLOB) + 8 + 12 + 8 + al + 12 + 8 + 8;   /* LUP_RETURN_BLOB */
        need = AL8(need);
        if (!q || *len < need) {
            if (flags & 0x1000) { lk->pos++; continue; }         /* LUP_FLUSHPREVIOUS: skip it */
            *len = (DWORD)need;
            wsaerr43(10014);                                     /* WSAEFAULT: too small */
            return -1;
        }
        {
            BYTE *p = (BYTE *)(q + 1);
            memset(q, 0, sizeof *q);
            q->dwSize = sizeof *q;
            q->dwNameSpace = N43_NS_NLA;
            p = (BYTE *)AL8((ULONG_PTR)p);
            memcpy(p, &g43_nla, sizeof(GUID)); q->lpServiceClassId = (GUID *)p; p += sizeof(GUID);
            if (flags & 0x10) {
                q->lpszServiceInstanceName = p;
                if (wide) memcpy(p, lk->net[lk->pos], nl);
                else WideCharToMultiByte(CP_ACP, 0, lk->net[lk->pos], -1, (char *)p, (int)nl, NULL, NULL);
                p += nl;
            }
            if (flags & 0x200) {
                N43_BLOB *bl; BYTE *d, *s;
                p = (BYTE *)AL8((ULONG_PTR)p);
                bl = (N43_BLOB *)p; p += sizeof *bl;
                p = (BYTE *)AL8((ULONG_PTR)p);
                d = p;
                /* NLA_INTERFACE: header { type, dwSize, nextOffset }, dwType, dwSpeed, adapterName */
                s = d;
                *(DWORD *)(s + 0) = 1;
                *(DWORD *)(s + 4) = (DWORD)(12 + 8 + al);
                *(DWORD *)(s + 12) = lk->type[lk->pos];
                *(DWORD *)(s + 16) = lk->speed[lk->pos];
                memcpy(s + 20, lk->name[lk->pos], al);
                k = (int)AL8(12 + 8 + al);
                *(DWORD *)(s + 8) = (DWORD)k;
                /* NLA_CONNECTIVITY: network type unknown, Internet unknown */
                s = d + k;
                *(DWORD *)(s + 0) = 3; *(DWORD *)(s + 4) = 20; *(DWORD *)(s + 8) = 0;
                *(DWORD *)(s + 12) = 3;                          /* NLA_NETWORK_UNKNOWN */
                *(DWORD *)(s + 16) = 0;                          /* NLA_INTERNET_UNKNOWN */
                bl->cbSize = (ULONG)(k + 20); bl->pBlobData = d;
                q->lpBlob = bl;
            }
        }
        lk->pos++;
        return 0;
    }
}
REXAPI int WINAPI rex_WSALookupServiceBeginW(PVOID q, DWORD flags, HANDLE *h) { return begin43((N43_QS *)q, flags, h, 1); }
REXAPI int WINAPI rex_WSALookupServiceBeginA(PVOID q, DWORD flags, HANDLE *h) { return begin43((N43_QS *)q, flags, h, 0); }
REXAPI int WINAPI rex_WSALookupServiceNextW(HANDLE h, DWORD flags, LPDWORD len, PVOID q) { return next43(h, flags, len, (N43_QS *)q, 1); }
REXAPI int WINAPI rex_WSALookupServiceNextA(HANDLE h, DWORD flags, LPDWORD len, PVOID q) { return next43(h, flags, len, (N43_QS *)q, 0); }
REXAPI int WINAPI rex_WSALookupServiceEnd(HANDLE h)
{
    typedef int (WINAPI *P)(HANDLE);
    int i, mine = 0;
    lock43();
    for (i = 0; i < 16; i++) if (g43_lk[i] && (HANDLE)g43_lk[i] == h) { g43_lk[i] = NULL; mine = 1; }
    unlock43();
    if (mine) { ((N43_LK *)h)->magic = 0; HeapFree(GetProcessHeap(), 0, h); return 0; }
    {
        P host = (P)host43("WS2_32.DLL", "WSALookupServiceEnd");
        if (host) return host(h);
    }
    wsaerr43(6);
    return -1;
}
