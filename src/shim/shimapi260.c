/*
 * shimapi260.c - RetroExtender shim, batch 260: IPv6 sockets where the
 *                system has IPv4 only
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Since Windows Vista a program may take for granted that a socket of the
 * family AF_INET6 can be made, also on a computer without any IPv6 network:
 * one such socket with IPV6_V6ONLY switched off serves IPv4 as well, under
 * addresses like ::ffff:192.0.2.1.  Java does so from Java 7 on wherever the
 * version is 6.0 or later, without a second try with IPv4 (measured on
 * Windows NT 3.1 in the Windows 7 mode: "Address family not supported by
 * protocol family: create", no socket at all); so do Node.js, Go and others.
 *
 * Here such a socket is an IPv4 socket of the system whose addresses are
 * translated in every call (the functions below stand in front of the
 * system's in the table of shimapi183.c):
 *
 *   ::ffff:a.b.c.d   a.b.c.d (not for a socket with IPV6_V6ONLY)
 *   ::1              127.0.0.6: NT 3.1 takes every address of 127.x for this
 *                    computer and keeps them apart (measured: a listener on
 *                    127.0.0.6 is not reached through 127.0.0.1)
 *   ::               0.0.0.0, or 127.0.0.6 for a socket with IPV6_V6ONLY,
 *                    which IPv4 must not reach
 *   anything else    there is no IPv6 network: WSAENETUNREACH, and
 *                    WSAEADDRNOTAVAIL where an own address is asked for
 *
 * An IPv6-only socket and an IPv4 one may use the same port number on
 * Windows.  Here both belong to IPv4, so the second of them is bound with
 * SO_REUSEADDR (measured on NT 3.1: each gets the connections to its own
 * address, in whichever order they were bound).
 *
 * A program that is shown a Windows before Vista gets WSAEAFNOSUPPORT, as
 * there.  IPv6 multicast groups do not exist (WSAEADDRNOTAVAIL).
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

typedef UINT_PTR SOCK;
#define NOSOCK (~(SOCK)0)
typedef SOCK (WINAPI *O_III)(int, int, int);
typedef int  (WINAPI *O_S)(SOCK);
typedef int  (WINAPI *O_SAI)(SOCK, const void *, int);
typedef int  (WINAPI *O_SAP)(SOCK, void *, int *);
typedef SOCK (WINAPI *O_ACC)(SOCK, void *, int *);
typedef int  (WINAPI *O_RCF)(SOCK, char *, int, int, void *, int *);
typedef int  (WINAPI *O_SNT)(SOCK, const char *, int, int, const void *, int);
typedef int  (WINAPI *O_SSO)(SOCK, int, int, const char *, int);
typedef int  (WINAPI *O_GSO)(SOCK, int, int, char *, int *);
static O_III o_socket; static O_S o_close; static O_SAI o_bind, o_connect; static O_SAP o_peer, o_name; static O_ACC o_accept;
static O_RCF o_recvfrom; static O_SNT o_sendto; static O_SSO o_set; static O_GSO o_get;
static int  (WINAPI *o_geterr)(void); static void (WINAPI *o_seterr)(int);

typedef struct v6sk { struct v6sk *next; SOCK s; int type; WORD port; BYTE only, any; DWORD mcif, hops, mhops, loop, prot; } V6;
static V6 *g_v6[32]; static CRITICAL_SECTION g_cs; static LONG g_csi; static LONG g_n6;
#define H6(s) (((UINT)(s) ^ ((UINT)(s) >> 5)) & 31)
static void lock6(void) { rexl_cs_once(&g_csi, &g_cs); EnterCriticalSection(&g_cs); }
#define unlock6() LeaveCriticalSection(&g_cs)
#define LO6 0x0600007FUL                    /* 127.0.0.6 and 127.0.0.1 in network order */
#define LO4 0x0100007FUL

static int fail6(int e) { if (o_seterr) o_seterr(e); else SetLastError((DWORD)e); return -1; }
static int copy6(SOCK s, V6 *c)             /* a copy of what is known about an IPv6 socket; 0: it is none */
{
    V6 *k; int r = 0;
    if (!g_n6) return 0;
    lock6();
    for (k = g_v6[H6(s)]; k && k->s != s; k = k->next) ;
    if (k) { *c = *k; r = 1; }
    unlock6();
    return r;
}
static void put6(SOCK s, const V6 *c)       /* changed fields back; a new socket if there is none of that number */
{
    V6 *k, *n;
    lock6();
    for (k = g_v6[H6(s)]; k && k->s != s; k = k->next) ;
    if (!k && (k = (V6 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *k)) != NULL) { k->next = g_v6[H6(s)]; g_v6[H6(s)] = k; g_n6++; }
    if (k) { n = k->next; *k = *c; k->next = n; k->s = s; }
    unlock6();
}
static void drop6(SOCK s)
{
    V6 **p, *k;
    if (!g_n6) return;
    lock6();
    for (p = &g_v6[H6(s)]; *p && (*p)->s != s; p = &(*p)->next) ;
    if ((k = *p) != NULL) { *p = k->next; HeapFree(GetProcessHeap(), 0, k); g_n6--; }
    unlock6();
}
/* is one of this process's IPv6 sockets bound to that port at ::1 or, IPv6 only, at :: ? */
static int uses6(WORD port, int type, SOCK but)
{
    V6 *k; int i, r = 0;
    if (!g_n6 || !port) return 0;
    lock6();
    for (i = 0; i < 32 && !r; i++) for (k = g_v6[i]; k; k = k->next) if (k->s != but && k->port == port && k->type == type) { r = 1; break; }
    unlock6();
    return r;
}
/* is the program shown a Windows that has IPv6 (Vista, 6.0)? */
int rexsh_v6_shown(void)
{
    static int r = -1;
    if (r < 0) {
        typedef BOOL (WINAPI *GV)(OSVERSIONINFOW *); HMODULE c = GetModuleHandleA("REXCORE.DLL"); GV gv = c ? (GV)GetProcAddress(c, "GetVersionExW") : NULL; OSVERSIONINFOW v;
        memset(&v, 0, sizeof v); v.dwOSVersionInfoSize = sizeof v;
        r = gv && gv(&v) && v.dwPlatformId == 2 && v.dwMajorVersion >= 6;
    }
    return r;
}
/* an IPv6 address as the program gives it -> the system's (16 bytes); 0 or the error */
static int to4(const V6 *k, const BYTE *a, int n, BYTE *b, int own)
{
    static const BYTE map[12] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xFF }; DWORD ip; int i, z;
    if (!a || n < 16) return 10014;                                     /* WSAEFAULT */
    if (!*(const WORD *)a) { memcpy(b, a, 16); return 0; }              /* AF_UNSPEC: ends the association of a datagram socket */
    if (*(const WORD *)a != 23) return 10047;                           /* WSAEAFNOSUPPORT */
    if (n < 24) return 10014;
    for (z = 0, i = 8; i < 23; i++) z |= a[i];
    if (!z && a[23] == 0) ip = own ? (k->only ? LO6 : 0) : LO6;         /* :: as a destination is this computer */
    else if (!z && a[23] == 1) ip = LO6;
    else if (!memcmp(a + 8, map, 12)) { if (k->only) return own ? 10049 : 10051; memcpy(&ip, a + 20, 4); }
    else return own ? 10049 : 10051;                                    /* WSAEADDRNOTAVAIL, WSAENETUNREACH */
    memset(b, 0, 16); b[0] = 2; b[2] = a[2]; b[3] = a[3]; memcpy(b + 4, &ip, 4);
    return 0;
}
/* and back.  lo: the other end is ::1, so 127.0.0.1 is meant as ::1 too; any: 127.0.0.6 stands for :: */
static int from4(const BYTE *b, int lo, int any, void *a, int *n)
{
    BYTE o[28]; DWORD ip;
    if (!a || !n) return 10014;
    if (*n < 28) return 10014;
    memcpy(&ip, b + 4, 4); memset(o, 0, sizeof o); o[0] = 23; o[2] = b[2]; o[3] = b[3];
    if (!ip || (any && ip == LO6)) ;
    else if (ip == LO6 || (lo && ip == LO4)) o[23] = 1;
    else { o[18] = o[19] = 0xFF; memcpy(o + 20, &ip, 4); }
    memcpy(a, o, 28); *n = 28;
    return 0;
}
static DWORD ip_of(O_SAP f, SOCK s, WORD *port)         /* this end's or the other end's IPv4 address, 0xFFFFFFFF: none */
{
    BYTE b[32]; int l = sizeof b; DWORD ip;
    if (f(s, b, &l)) return 0xFFFFFFFFUL;
    memcpy(&ip, b + 4, 4); if (port) memcpy(port, b + 2, 2);
    return ip;
}
static int bind_shared(SOCK s, const void *b)           /* a second time, sharing the port with the other family */
{
    int one = 1, zero = 0, r;
    if (o_set(s, 0xFFFF, 4 /* SO_REUSEADDR */, (const char *)&one, sizeof one)) return fail6(10048);
    r = o_bind(s, b, 16);
    if (r) { int e = o_geterr(); o_set(s, 0xFFFF, 4, (const char *)&zero, sizeof zero); return fail6(e); }
    return 0;
}

static SOCK WINAPI v6_socket(int af, int type, int proto)
{
    SOCK s; V6 k;
    if (af != 23) return o_socket(af, type, proto);
    if (!rexsh_v6_shown()) { fail6(10047); return NOSOCK; }             /* WSAEAFNOSUPPORT */
    if ((type != 1 && type != 2) || (proto && proto != (type == 1 ? 6 : 17))) { fail6(type == 3 ? 10013 : 10043); return NOSOCK; }     /* raw IPv6, ICMPv6: not here */
    s = o_socket(2, type, proto);
    if (s == NOSOCK) return s;
    memset(&k, 0, sizeof k); k.type = type; k.only = 1; k.hops = 128; k.mhops = 1; k.loop = 1;
    put6(s, &k);
    return s;
}
static int WINAPI v6_close(SOCK s) { drop6(s); return o_close(s); }
static int WINAPI v6_bind(SOCK s, const void *a, int n)
{
    V6 k; BYTE b[16]; int r; DWORD ip; WORD p;
    if (!copy6(s, &k)) {
        int t = 0, l = sizeof t;
        r = o_bind(s, a, n);
        if (!r || !g_n6 || n < 16 || o_geterr() != 10048 || o_get(s, 0xFFFF, 0x1008 /* SO_TYPE */, (char *)&t, &l)) return r;
        return uses6(((const WORD *)a)[1], t, s) ? bind_shared(s, a) : fail6(10048);
    }
    r = to4(&k, (const BYTE *)a, n, b, 1);
    if (r) return fail6(r);
    memcpy(&ip, b + 4, 4); memcpy(&p, b + 2, 2);
    if (ip == LO6 && uses6(p, k.type, s)) return fail6(10048);          /* WSAEADDRINUSE: another IPv6 socket has it */
    r = o_bind(s, b, 16);
    if (r && ip == LO6 && o_geterr() == 10048) r = bind_shared(s, b);
    if (r) return r;
    if (ip == LO6) { ip_of(o_name, s, &p); k.port = p; k.any = !((const BYTE *)a)[23]; put6(s, &k); }
    return 0;
}
static int WINAPI v6_connect(SOCK s, const void *a, int n)
{
    V6 k; BYTE b[16], o[16]; int r; DWORD ip;
    if (!copy6(s, &k)) return o_connect(s, a, n);
    r = to4(&k, (const BYTE *)a, n, b, 0);
    if (r) return fail6(r);
    memcpy(&ip, b + 4, 4);
    if (b[0] && ip == LO6 && ip_of(o_name, s, NULL) == 0xFFFFFFFFUL) {  /* to ::1 from ::1, so that the other end sees that */
        memset(o, 0, sizeof o); o[0] = 2; memcpy(o + 4, &ip, 4);
        o_bind(s, o, 16);
    }
    return o_connect(s, b, 16);
}
static SOCK WINAPI v6_accept(SOCK s, void *a, int *n)
{
    V6 k; BYTE b[32]; int l = sizeof b, e; SOCK w;
    if (!copy6(s, &k)) return o_accept(s, a, n);
    if (a && (!n || *n < 28)) { fail6(10014); return NOSOCK; }
    w = o_accept(s, b, &l);
    if (w == NOSOCK) return w;
    k.port = 0; k.any = 0;
    put6(w, &k);
    if (a && (e = from4(b, ip_of(o_name, w, NULL) == LO6, 0, a, n)) != 0) { fail6(e); }
    return w;
}
static int WINAPI v6_name(SOCK s, void *a, int *n)
{
    V6 k; BYTE b[32]; int l = sizeof b, r;
    if (!copy6(s, &k)) return o_name(s, a, n);
    r = o_name(s, b, &l);
    if (r) return r;
    r = from4(b, ip_of(o_peer, s, NULL) == LO6, k.any, a, n);
    return r ? fail6(r) : 0;
}
static int WINAPI v6_peer(SOCK s, void *a, int *n)
{
    V6 k; BYTE b[32]; int l = sizeof b, r;
    if (!copy6(s, &k)) return o_peer(s, a, n);
    r = o_peer(s, b, &l);
    if (r) return r;
    r = from4(b, ip_of(o_name, s, NULL) == LO6, 0, a, n);
    return r ? fail6(r) : 0;
}
static int WINAPI v6_recvfrom(SOCK s, char *p, int n, int fl, void *a, int *al)
{
    V6 k; BYTE b[32]; int l = sizeof b, r, e;
    if (!a || !copy6(s, &k)) return o_recvfrom(s, p, n, fl, a, al);
    if (!al || *al < 28) return fail6(10014);
    memset(b, 0, sizeof b);
    r = o_recvfrom(s, p, n, fl, b, &l);
    if (r < 0 && (e = o_geterr()) != 10040 /* WSAEMSGSIZE: the address is there */) return fail6(e);
    e = r < 0 ? 10040 : 0;
    if (b[0]) from4(b, ip_of(o_name, s, NULL) == LO6, 0, a, al);
    else if (k.type == 1) ;                                             /* a stream has no sender's address */
    return e ? fail6(e) : r;
}
static int WINAPI v6_sendto(SOCK s, const char *p, int n, int fl, const void *a, int al)
{
    V6 k; BYTE b[16]; int r;
    if (!a || !al || !copy6(s, &k)) return o_sendto(s, p, n, fl, a, al);
    r = to4(&k, (const BYTE *)a, al, b, 0);
    if (r) return fail6(r);
    return o_sendto(s, p, n, fl, b, 16);
}
/* IPPROTO_IPV6: the system's IPv4 option under its Winsock 1.1 number where there is one of that meaning */
static int WINAPI v6_set(SOCK s, int lv, int o, const char *v, int n)
{
    V6 k; DWORD x = 0;
    if (lv != 41 || !copy6(s, &k)) return o_set(s, lv, o, v, n);
    if (!v || n < 1) return fail6(10014);
    if (o == 12 || o == 13) {                                           /* IPV6_JOIN_GROUP, IPV6_LEAVE_GROUP */
        static const BYTE map[12] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xFF }; BYTE m[8];
        if (n < 20) return fail6(10014);
        if (k.only || memcmp(v, map, 12)) return fail6(10049);          /* WSAEADDRNOTAVAIL: no IPv6 network to join it on */
        memset(m, 0, 8); memcpy(m, v + 12, 4);
        return o_set(s, 0, o == 12 ? 5 : 6, (const char *)m, 8);
    }
    memcpy(&x, v, n < 4 ? (size_t)n : 4);
    switch (o) {
    case 27:                                                            /* IPV6_V6ONLY, before bind */
        if (ip_of(o_name, s, NULL) != 0xFFFFFFFFUL) return fail6(10022);
        k.only = x != 0; break;
    case 4:  if (x != 0xFFFFFFFFUL && o_set(s, 0, 7, (const char *)&x, 4)) return -1; k.hops = x == 0xFFFFFFFFUL ? 128 : x; break;    /* IPV6_UNICAST_HOPS: TTL */
    case 10: o_set(s, 0, 3, (const char *)&x, 4); k.mhops = x; break;  /* IPV6_MULTICAST_HOPS */
    case 11: o_set(s, 0, 4, (const char *)&x, 4); k.loop = x != 0; break;      /* IPV6_MULTICAST_LOOP */
    case 9:  k.mcif = x; break;                                         /* IPV6_MULTICAST_IF: there is one network at most */
    case 23: k.prot = x; break;                                         /* IPV6_PROTECTION_LEVEL: about Teredo and site-local addresses, of which there are none */
    default: return fail6(10042);                                       /* WSAENOPROTOOPT */
    }
    put6(s, &k);
    return 0;
}
static int WINAPI v6_getopt(SOCK s, int lv, int o, char *v, int *n)
{
    V6 k; DWORD x;
    if (lv != 41 || !copy6(s, &k)) return o_get(s, lv, o, v, n);
    switch (o) {
    case 27: x = k.only; break;
    case 4:  x = k.hops; break;
    case 10: x = k.mhops; break;
    case 11: x = k.loop; break;
    case 9:  x = k.mcif; break;
    case 23: x = k.prot ? k.prot : 20; break;                           /* PROTECTION_LEVEL_EDGERESTRICTED */
    default: return fail6(10042);
    }
    if (!v || !n || *n < 1) return fail6(10014);
    if (*n > 4) *n = 4;
    memcpy(v, &x, (size_t)*n);
    return 0;
}
/* shimapi183.c hands over its table of the system's functions, on a Winsock 1.1 system */
void rexsh_v6_hook(FARPROC *socket_, FARPROC *close_, FARPROC *bind_, FARPROC *connect_, FARPROC *accept_, FARPROC *name_, FARPROC *peer_,
                   FARPROC *recvfrom_, FARPROC *sendto_, FARPROC *set_, FARPROC *get_, FARPROC geterr_, FARPROC seterr_)
{
    if (!*socket_ || !*close_ || !*bind_ || !*connect_ || !*accept_ || !*name_ || !*peer_ || !*recvfrom_ || !*sendto_ || !*set_ || !*get_ || !geterr_) return;
    o_socket = (O_III)*socket_; o_close = (O_S)*close_; o_bind = (O_SAI)*bind_; o_connect = (O_SAI)*connect_; o_accept = (O_ACC)*accept_;
    o_name = (O_SAP)*name_; o_peer = (O_SAP)*peer_; o_recvfrom = (O_RCF)*recvfrom_; o_sendto = (O_SNT)*sendto_; o_set = (O_SSO)*set_; o_get = (O_GSO)*get_;
    o_geterr = (int (WINAPI *)(void))geterr_; o_seterr = (void (WINAPI *)(int))seterr_;
    *socket_ = (FARPROC)v6_socket; *close_ = (FARPROC)v6_close; *bind_ = (FARPROC)v6_bind; *connect_ = (FARPROC)v6_connect; *accept_ = (FARPROC)v6_accept;
    *name_ = (FARPROC)v6_name; *peer_ = (FARPROC)v6_peer; *recvfrom_ = (FARPROC)v6_recvfrom; *sendto_ = (FARPROC)v6_sendto; *set_ = (FARPROC)v6_set; *get_ = (FARPROC)v6_getopt;
}
