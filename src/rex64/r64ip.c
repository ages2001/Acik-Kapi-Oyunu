/*
 * RetroExtender - REX64.EXE: IPHLPAPI's lists for x64 programs: network
 * adapters, their addresses, name servers.  They are chains of structures
 * with pointers, which are longer in 64-bit code.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
#include "r64.h"
extern HMODULE r64_shim(void);
/* IPHLPAPI.DLL's function; RetroExtender's own (REXSHIM: the layout of Vista on every Windows, or what an old one has not) */
static void *ip(const char *n, int ours)
{
    static HMODULE h; static int t; void *p = 0; if (!t) { UINT m = SetErrorMode(1); h = LoadLibraryA("IPHLPAPI.DLL"); SetErrorMode(m); t = 1; }
    if (ours && r64_shim()) p = (void*)GetProcAddress(r64_shim(), n); if (!p && h) p = (void*)GetProcAddress(h, n); if (!p && r64_shim()) p = (void*)GetProcAddress(r64_shim(), n); if (!p) trace("IPHLPAPI.DLL!%s: not there on this Windows", n); return p;
}
#define P32(p) (*(u32*)(p))
#define P64(p) (*(u64*)(p))
#define AL(x) (((x) + 7) & ~7u)
/* what the answer is written to: with no room it is only counted */
typedef struct { u8 *b; u32 at, max; } OUTB;
static u8 *take(OUTB *o, u32 n) { u8 *p = o->b && o->at + n <= o->max ? o->b + o->at : 0; o->at += AL(n); if (p) xset(p, 0, n); return p; }

/* IP_ADDR_STRING: { next, address, mask, context }: 40 bytes, 48 in 64-bit code; the first stands in the structure, the others behind */
static void astr(OUTB *o, u8 *d, const u8 *s)
{
    for (;;) { u8 *n; if (d) { P64(d) = 0; xcpy(d + 8, s + 4, 32); P32(d + 40) = P32(s + 36); } s = (u8*)P32(s); if (!s) return; n = take(o, 48); if (d) P64(d) = (u32)n; d = n; }
}
static u32 call2(LONG (WINAPI *f)(void*, ULONG*), u8 **b) { ULONG n = 0x1000; u32 e = 0, i; *b = 0; for (i = 0; i < 5; i++) { if (*b) xfree(*b); if (!(*b = xalloc(n))) return ERROR_NOT_ENOUGH_MEMORY; e = f(*b, &n); if (e != ERROR_BUFFER_OVERFLOW && e != ERROR_INSUFFICIENT_BUFFER) break; n += 0x400; } return e; }
SYS(GetAdaptersInfo)
{
    void *f = ip("GetAdaptersInfo", 0); u8 *b, *s, *last = 0; ULONG *n = PA(ULONG, 1); OUTB o; u32 e; if (!n) { RET(ERROR_INVALID_PARAMETER); return; } if (!f) { RET(ERROR_NOT_SUPPORTED); return; }
    if ((e = call2(f, &b)) != 0) { if (b) xfree(b); RET(e); return; } o.b = PA(u8, 0); o.at = 0; o.max = *n;
    for (s = b; s; s = (u8*)P32(s)) {
        u8 *d = take(&o, 704); if (last) P64(last) = (u32)d; last = d;
        if (d) { P32(d + 8) = P32(s + 4); xcpy(d + 12, s + 8, 260 + 132); P32(d + 404) = P32(s + 400); xcpy(d + 408, s + 404, 8); xcpy(d + 416, s + 412, 12); P32(d + 584) = P32(s + 548); P64(d + 688) = P32(s + 632); P64(d + 696) = P32(s + 636); }
        astr(&o, d ? d + 440 : 0, s + 428); astr(&o, d ? d + 488 : 0, s + 468); astr(&o, d ? d + 536 : 0, s + 508); astr(&o, d ? d + 592 : 0, s + 552); astr(&o, d ? d + 640 : 0, s + 592);
    }
    xfree(b); e = !o.b || o.at > o.max ? ERROR_BUFFER_OVERFLOW : 0; if (!o.at) e = ERROR_NO_DATA; *n = o.at; RET(e);
}
SYS(GetPerAdapterInfo)                                          /* { autoconfiguration, active, current server, list of name servers } */
{
    LONG (WINAPI *f)(ULONG, void*, ULONG*) = ip("GetPerAdapterInfo", 0); static u8 b[4096]; ULONG k = sizeof b, *n = PA(ULONG, 2); OUTB o; u8 *d; u32 e; if (!n) { RET(ERROR_INVALID_PARAMETER); return; } if (!f) { RET(ERROR_NOT_SUPPORTED); return; }
    EnterCriticalSection(&r64_cs); e = f(A32(0), b, &k); if (!e) { o.b = PA(u8, 1); o.at = 0; o.max = *n; d = take(&o, 64); if (d) { P32(d) = P32(b); P32(d + 4) = P32(b + 4); } astr(&o, d ? d + 16 : 0, b + 12); if (!o.b || o.at > o.max) e = ERROR_BUFFER_OVERFLOW; *n = o.at; } LeaveCriticalSection(&r64_cs); RET(e);
}
SYS(GetNetworkParams)                                           /* FIXED_INFO: names of the computer and the domain, current server, list, node type, scope, three switches */
{
    void *f = ip("GetNetworkParams", 0); u8 *b, *d; ULONG *n = PA(ULONG, 1); OUTB o; u32 e; if (!n) { RET(ERROR_INVALID_PARAMETER); return; } if (!f) { RET(ERROR_NOT_SUPPORTED); return; }
    if ((e = call2(f, &b)) != 0) { if (b) xfree(b); RET(e); return; } o.b = PA(u8, 0); o.at = 0; o.max = *n; d = take(&o, 600);
    if (d) { xcpy(d, b, 264); P32(d + 320) = P32(b + 308); xcpy(d + 324, b + 312, 260); xcpy(d + 584, b + 572, 12); } astr(&o, d ? d + 272 : 0, b + 268);
    xfree(b); e = !o.b || o.at > o.max ? ERROR_BUFFER_OVERFLOW : 0; *n = o.at; RET(e);
}
static u8 *blob(OUTB *o, const void *s, u32 n) { u8 *d; if (!s) return 0; d = take(o, n); if (d) xcpy(d, s, n); return d; }
static u32 wz(u32 p) { return p ? 2 * wlen((WCHAR*)p) + 2 : 0; }
/* a chain of addresses: kind 0 unicast, 1 a plain one, 2 a prefix.  32-bit: { length, flags, next, address { pointer 12, length 16 }, ... } */
static void chain(OUTB *o, u8 *link, u32 s, int kind)
{
    u32 z = kind == 0 ? 64 : kind == 2 ? 40 : 32; for (; s; s = P32(s + 8)) {
        u8 *p = (u8*)s, *d = take(o, z), *a = blob(o, (void*)P32(p + 12), P32(p + 16));
        if (d) { P32(d) = z; P32(d + 4) = P32(p + 4); P64(d + 16) = (u32)a; P32(d + 24) = P32(p + 16); if (kind == 0) { xcpy(d + 32, p + 20, 24); if (P32(p) >= 48) d[56] = p[44]; } else if (kind == 2) P32(d + 32) = P32(p + 20); }
        if (link) P64(link) = (u32)d; link = d ? d + 8 : 0; }
}
SYS(GetAdaptersAddresses)                                       /* (family, flags, 0, buffer, size) */
{
    LONG (WINAPI *f)(ULONG, ULONG, void*, void*, ULONG*) = ip("GetAdaptersAddresses", 1); ULONG *n = (ULONG*)(u32)ARG(c, 4), k = 0x4000; u8 *b = 0, *s, *last = 0; OUTB o; u32 e = 0, i; if (!n) { RET(ERROR_INVALID_PARAMETER); return; } if (!f) { RET(ERROR_NOT_SUPPORTED); return; }
    for (i = 0; i < 5; i++) { if (b) xfree(b); if (!(b = xalloc(k))) { RET(ERROR_NOT_ENOUGH_MEMORY); return; } e = f(A32(0), A32(1), 0, b, &k); if (e != ERROR_BUFFER_OVERFLOW) break; k += 0x1000; } if (e) { xfree(b); RET(e); return; }
    o.b = PA(u8, 3); o.at = 0; o.max = *n;
    for (s = b; s; s = (u8*)P32(s + 8)) {
        u32 z = P32(s); u8 *d = take(&o, 448), *t; if (last) P64(last + 8) = (u32)d; last = d;
        if (d) { P32(d) = 448; P32(d + 4) = P32(s + 4); xcpy(d + 80, s + 44, 28 + 4 + 64); if (z >= 228) { xcpy(d + 184, s + 144, 16); xcpy(d + 216, s + 168, 16); P32(d + 248) = P32(s + 192); xcpy(d + 252, s + 196, 24); } if (z >= 368) { xcpy(d + 296, s + 228, 130); P32(d + 428) = P32(s + 360); P32(d + 432) = P32(s + 364); } }
#define W_(at, from) t = blob(&o, (void*)P32(s + from), P32(s + from) ? wz(P32(s + from)) : 0); if (d) P64(d + at) = (u32)t;
        t = blob(&o, (void*)P32(s + 12), P32(s + 12) ? xlen((char*)P32(s + 12)) + 1 : 0); if (d) P64(d + 16) = (u32)t; W_(56, 32) W_(64, 36) W_(72, 40)
        chain(&o, d ? d + 24 : 0, P32(s + 16), 0); chain(&o, d ? d + 32 : 0, P32(s + 20), 1); chain(&o, d ? d + 40 : 0, P32(s + 24), 1); chain(&o, d ? d + 48 : 0, P32(s + 28), 1); if (z >= 144) chain(&o, d ? d + 176 : 0, P32(s + 140), 2);
        if (z >= 228) { chain(&o, d ? d + 200 : 0, P32(s + 160), 1); chain(&o, d ? d + 208 : 0, P32(s + 164), 1); t = blob(&o, (void*)P32(s + 184), P32(s + 188)); if (d) { P64(d + 232) = (u32)t; P32(d + 240) = P32(s + 188); } t = blob(&o, (void*)P32(s + 220), P32(s + 224)); if (d) { P64(d + 280) = (u32)t; P32(d + 288) = P32(s + 224); } }
    }
    xfree(b); e = !o.b || o.at > o.max ? ERROR_BUFFER_OVERFLOW : 0; *n = o.at; RET(e);
}
