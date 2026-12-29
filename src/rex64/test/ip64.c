/* RetroExtender - REX64: IP64.EXE: the lists of IPHLPAPI, two ways that have to agree   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0 */
#define _WIN32_WINNT 0x601
#include <winsock2.h>
#include <iphlpapi.h>
#include <powrprof.h>
static HANDLE o; static int bad, all; static char b[900];
static void ck(const char *n, int ok, u_long r) { DWORD k; int i = wsprintfA(b, "%-44s %s  %u\r\n", n, ok ? "right" : "WRONG", r); all++; if (!ok) bad++; WriteFile(o, b, i, &k, 0); }
static void say(const char *f, const void *p, const void *q, u_long x, u_long y) { DWORD k; int i = wsprintfA(b, f, p, q, x, y); WriteFile(o, b, i, &k, 0); }
void start(void)
{
    static char u[70000]; IP_ADAPTER_INFO *a = (void*)u, *i; IP_ADAPTER_ADDRESSES *d, *e; FIXED_INFO *f; ULONG n = 0, k, r; int same = 0, cnt = 0, gw = 0; char *v = u + 20000; IP_ADDR_STRING *s;
    o = GetStdHandle(STD_OUTPUT_HANDLE);
    r = GetAdaptersInfo(0, &n); ck("GetAdaptersInfo: how much room", r == ERROR_BUFFER_OVERFLOW && n >= sizeof *a, n); n = 20000; r = GetAdaptersInfo(a, &n); ck("GetAdaptersInfo", !r, r); if (r) goto end;
    for (i = a; i; i = i->Next) { cnt++; say("  %s: %s, %u bytes, first %02x\r\n", i->AdapterName, i->Description, i->AddressLength, i->Address[0]); for (s = &i->IpAddressList; s; s = s->Next) say("    %s / %s\r\n", s->IpAddress.String, s->IpMask.String, 0, 0); for (s = &i->GatewayList; s; s = s->Next) say("    gateway %s, DHCP %s\r\n", s->IpAddress.String, i->DhcpServer.IpAddress.String, 0, 0); }
    k = 50000; d = (void*)v; r = GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_INCLUDE_PREFIX | GAA_FLAG_INCLUDE_GATEWAYS, 0, d, &k); ck("GetAdaptersAddresses", !r, r); if (r) goto end;
    for (e = d; e; e = e->Next) { IP_ADAPTER_UNICAST_ADDRESS *w; say("  %S: %S\r\n", e->FriendlyName, e->Description, 0, 0); for (w = e->FirstUnicastAddress; w; w = w->Next) if (w->Address.lpSockaddr->sa_family == AF_INET) say("    %u.%u.x.%u / %u\r\n", (void*)(ULONG_PTR)((u_char*)w->Address.lpSockaddr)[4], (void*)(ULONG_PTR)((u_char*)w->Address.lpSockaddr)[5], ((u_char*)w->Address.lpSockaddr)[7], w->OnLinkPrefixLength);
        if (e->FirstGatewayAddress) gw++; for (i = a; i; i = i->Next) if (!lstrcmpiA(i->AdapterName, e->AdapterName) && i->AddressLength == e->PhysicalAddressLength && !memcmp(i->Address, e->PhysicalAddress, i->AddressLength)) { same++; break; } }
    ck("the same cards with the same addresses", same == cnt, same);
    n = 0; r = GetNetworkParams(0, &n); ck("GetNetworkParams: how much room", r == ERROR_BUFFER_OVERFLOW && n >= sizeof *f, n); f = (void*)u; n = 20000; r = GetNetworkParams(f, &n); ck("GetNetworkParams", !r, r); if (!r) say("  %s: name server %s\r\n", f->HostName, f->DnsServerList.IpAddress.String, 0, 0);
    { SYSTEM_POWER_CAPABILITIES c; memset(&c, 0, sizeof c); r = GetPwrCapabilities(&c); ck("GetPwrCapabilities (POWRPROF.DLL)", r, GetLastError()); }
end: ck("all", !bad, all); ExitProcess(bad);
}
