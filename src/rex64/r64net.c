/*
 * RetroExtender - REX64.EXE: Winsock for x64 programs: the functions whose
 * structures hold pointers or sockets and so differ between 32 and 64 bits.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
#include "r64.h"
#define LE(e) neterr(e)
#define E_NOSUP 10045                                           /* WSAEOPNOTSUPP */

static void *ws(const char *n)                                  /* WS2_32, RetroExtender's network layer, WSOCK32, REXSHIM: as for all calls (r64thk.c) */
{
    static HMODULE h[4]; static int t; int i; void *p = 0; if (!t) { char b[MAX_PATH]; UINT m = SetErrorMode(1); h[0] = LoadLibraryA("WS2_32.DLL"); fmt(b, MAX_PATH, "%sREXNET.DLL", r64_rex); h[1] = LoadLibraryA(b); h[2] = LoadLibraryA("WSOCK32.DLL"); fmt(b, MAX_PATH, "%sREXSHIM.DLL", r64_rex); h[3] = LoadLibraryA(b); SetErrorMode(m); t = 1; }
    for (i = 0; i < 4 && !p; i++) if (h[i]) p = (void*)GetProcAddress(h[i], n); if (!p) trace("WS2_32.DLL!%s: not there", n); return p;
}
#define FN(var, name, ret, ...) ret (WINAPI *var)(__VA_ARGS__) = ws(name)
#define SK(i) ((u32)ARG(c, i))
/* WSAGetLastError is Windows' own: it hears of the errors told here as well */
static u32 neterr_get(void) { static u32 (WINAPI *f)(void); if (!f) { u32 e = GetLastError(); f = ws("WSAGetLastError"); SetLastError(e); if (!f) return e; } return f(); }
static void neterr(u32 e) { static void (WINAPI *f)(u32); if (!f) f = ws("WSASetLastError"); if (f) f(e); lasterr(e); }
#define GetLastError() neterr_get()

SYS(WSAStartup)
{
    static u8 b[1024]; FN(f, "WSAStartup", int, WORD, void*); u8 *o = PA(u8, 1); int r; if (!f) { RET(10091); return; } r = f((WORD)ARG(c, 0), b);
    if (o && !r) { *(u32*)o = *(u32*)b; *(u16*)(o + 4) = *(u16*)(b + 390); *(u16*)(o + 6) = *(u16*)(b + 392); *(u64*)(o + 8) = 0; xcpy(o + 16, b + 4, 257 + 129); } RET(r);
}
/* a chain of ADDRINFO: x64 { flags, family, type, protocol, len (8), name, addr, next }, 32-bit { ..., len (4), name / addr, next }.  ADDRINFOA and W: the same */
static void info(CPU *c, int w)
{
    FN(f, w ? "GetAddrInfoW" : "getaddrinfo", int, void*, void*, void*, void**); FN(fr, w ? "FreeAddrInfoW" : "freeaddrinfo", void, void*); u32 h[8], *r = 0, *p; u8 *hi = PA(u8, 2); u64 *out = PA(u64, 3), *link = out; int e; if (!f || !fr) { RET(10045); return; }
    if (hi) { xset(h, 0, 32); xcpy(h, hi, 16); } e = f(PA(void, 0), PA(void, 1), hi ? h : 0, (void**)&r); LE(GetLastError()); if (e) { if (out) *out = 0; RET(e); return; } *out = 0;
    for (p = r; p; p = (u32*)p[7]) {
        u32 nl = p[5] ? (w ? 2 * wlen((WCHAR*)p[5]) + 2 : xlen((char*)p[5]) + 1) : 0; u8 *q = xalloc(48 + ((p[4] + 7) & ~7u) + nl); if (!q) break; xset(q, 0, 48); xcpy(q, p, 16); *(u64*)(q + 16) = p[4];
        if (p[6]) { xcpy(q + 48, (void*)p[6], p[4]); *(u64*)(q + 32) = (u32)(q + 48); } if (nl) { u8 *z = q + 48 + ((p[4] + 7) & ~7u); xcpy(z, (void*)p[5], nl); *(u64*)(q + 24) = (u32)z; }
        *link = (u32)q; link = (u64*)(q + 40);
    }
    fr(r); RET(0);
}
SYS(getaddrinfo) { info(c, 0); }
SYS(GetAddrInfoW) { info(c, 1); }
static void info_free(CPU *c) { u32 p = A32(0), n; for (; p; p = n) { n = *(u32*)(p + 40); xfree((void*)p); } RET(0); }
SYS(freeaddrinfo) { info_free(c); }
SYS(FreeAddrInfoW) { info_free(c); }

/* HOSTENT, SERVENT, PROTOENT: one of each for a thread, as Winsock has it */
static u8 *room(void) { static DWORD t; u8 *p; if (!t) t = TlsAlloc() + 1; p = TlsGetValue(t - 1); if (!p) { p = xalloc(8192); TlsSetValue(t - 1, p); } return p; }
typedef struct { u8 *b; u32 n; } RM;
static u64 put(RM *m, const void *s, u32 n) { u8 *d; if (!s) return 0; m->n = (m->n + 7) & ~7u; if (m->n + n > 8000) return 0; d = m->b + m->n; xcpy(d, s, n); m->n += n; return (u32)d; }
static u64 list(RM *m, u32 *a, u32 len) { u32 n = 0, i; u64 *q; while (a && a[n]) n++; m->n = (m->n + 7) & ~7u; if (m->n + 8 * n + 8 > 8000) return 0; q = (u64*)(m->b + m->n); m->n += 8 * n + 8; for (i = 0; i < n; i++) q[i] = put(m, (void*)a[i], len ? len : xlen((char*)a[i]) + 1); q[n] = 0; return (u32)q; }
static void host(CPU *c, u32 *h) { RM m; u32 e = GetLastError(); u8 *o; if (!h) { LE(e); RET(0); return; } o = m.b = room(); m.n = 32; *(u64*)o = put(&m, (void*)h[0], xlen((char*)h[0]) + 1); *(u64*)(o + 8) = list(&m, (u32*)h[1], 0); *(u32*)(o + 16) = h[2]; *(u64*)(o + 24) = list(&m, (u32*)h[3], *(u16*)((u8*)h + 10)); LE(e); RET((u32)o); }
SYS(gethostbyname) { FN(f, "gethostbyname", u32*, char*); host(c, f ? f(PA(char, 0)) : 0); }
SYS(gethostbyaddr) { FN(f, "gethostbyaddr", u32*, char*, int, int); host(c, f ? f(PA(char, 0), (int)ARG(c, 1), (int)ARG(c, 2)) : 0); }
/* s_name, s_aliases, [x64: s_proto, s_port; 32-bit: s_port, s_proto] */
static void serv(CPU *c, u32 *h) { RM m; u32 e = GetLastError(); u8 *o; if (!h) { LE(e); RET(0); return; } o = m.b = room(); m.n = 32; *(u64*)o = put(&m, (void*)h[0], xlen((char*)h[0]) + 1); *(u64*)(o + 8) = list(&m, (u32*)h[1], 0); *(u64*)(o + 16) = put(&m, (void*)h[3], xlen((char*)h[3]) + 1); *(u32*)(o + 24) = *(u16*)(h + 2); LE(e); RET((u32)o); }
SYS(getservbyname) { FN(f, "getservbyname", u32*, char*, char*); serv(c, f ? f(PA(char, 0), PA(char, 1)) : 0); }
SYS(getservbyport) { FN(f, "getservbyport", u32*, int, char*); serv(c, f ? f((int)ARG(c, 0), PA(char, 1)) : 0); }
static void proto(CPU *c, u32 *h) { RM m; u32 e = GetLastError(); u8 *o; if (!h) { LE(e); RET(0); return; } o = m.b = room(); m.n = 32; *(u64*)o = put(&m, (void*)h[0], xlen((char*)h[0]) + 1); *(u64*)(o + 8) = list(&m, (u32*)h[1], 0); *(u32*)(o + 16) = *(u16*)(h + 2); LE(e); RET((u32)o); }
SYS(getprotobyname) { FN(f, "getprotobyname", u32*, char*); proto(c, f ? f(PA(char, 0)) : 0); }
SYS(getprotobynumber) { FN(f, "getprotobynumber", u32*, int); proto(c, f ? f((int)ARG(c, 0)) : 0); }

/* fd_set: { count, sockets of 8 bytes }; programs may make it longer than 64 */
static u32 *set_in(u32 at) { u32 n, i, *q; if (!at) return 0; n = *(u32*)at; if (n > 65536) n = 65536; q = xalloc(4 * n + 8); if (!q) return 0; q[0] = n; for (i = 0; i < n; i++) q[1 + i] = *(u32*)(at + 8 + 8 * i); return q; }
static void set_out(u32 at, u32 *q) { u32 i; if (!q) return; *(u32*)at = q[0]; for (i = 0; i < q[0]; i++) *(u64*)(at + 8 + 8 * i) = q[1 + i]; xfree(q); }
SYS(select) { FN(f, "select", int, int, void*, void*, void*, void*); u32 *a = set_in(A32(1)), *b = set_in(A32(2)), *d = set_in(A32(3)), e; int r = f ? f((int)ARG(c, 0), a, b, d, PA(void, 4)) : -1; e = f ? GetLastError() : 10091; set_out(A32(1), a); set_out(A32(2), b); set_out(A32(3), d); LE(e); RETS(r); }
SYS(__WSAFDIsSet) { u32 s = A32(0), p = A32(1), i; for (i = 0; p && i < *(u32*)p; i++) if (*(u32*)(p + 8 + 8 * i) == s) { RET(1); return; } RET(0); }
SYS(WSAPoll)                                                    /* { socket, events, revents }: 16 bytes here, 8 there */
{
    FN(f, "WSAPoll", int, void*, u32, int); u32 n = (u32)ARG(c, 1), i, e; u8 *p = PA(u8, 0), *q; int r; if (!f) { LE(E_NOSUP); RETS(-1); return; } q = xalloc(8 * n + 8); for (i = 0; i < n; i++) { *(u32*)(q + 8 * i) = *(u32*)(p + 16 * i); *(u32*)(q + 8 * i + 4) = *(u32*)(p + 16 * i + 8); }
    r = f(q, n, (int)ARG(c, 2)); e = GetLastError(); for (i = 0; i < n; i++) *(u16*)(p + 16 * i + 10) = *(u16*)(q + 8 * i + 6); xfree(q); LE(e); RETS(r);
}

/* WSABUF: { len, buf } with 16 bytes */
static u32 *bufs(u32 at, u32 n) { u32 *q = xalloc(8 * n + 8), i; if (q) for (i = 0; i < n; i++) { q[2 * i] = *(u32*)(at + 16 * i); q[2 * i + 1] = h32(*(u64*)(at + 16 * i + 8)); } return q; }
#define DONE(o, r) do { u32 e_ = GetLastError(); ov_end(o, !(r)); xfree(q); LE(e_); RETS(r); } while (0)
#define ROUTINE(i) if (ARG(c, i)) { trace("a completion routine for a socket: not possible"); LE(E_NOSUP); RETS(-1); return; }
SYS(WSASend) { FN(f, "WSASend", int, u32, void*, u32, void*, u32, void*, void*); u32 *q; OVERLAPPED *o; int r; if (!f) { LE(E_NOSUP); RETS(-1); return; } ROUTINE(6) q = bufs(A32(1), SK(2)); o = ov_begin(ARG(c, 5), A32(0)); r = f(SK(0), q, SK(2), PA(void, 3), SK(4), o, 0); DONE(o, r); }
SYS(WSARecv) { FN(f, "WSARecv", int, u32, void*, u32, void*, void*, void*, void*); u32 *q; OVERLAPPED *o; int r; if (!f) { LE(E_NOSUP); RETS(-1); return; } ROUTINE(6) q = bufs(A32(1), SK(2)); o = ov_begin(ARG(c, 5), A32(0)); r = f(SK(0), q, SK(2), PA(void, 3), PA(void, 4), o, 0); DONE(o, r); }
SYS(WSASendTo) { FN(f, "WSASendTo", int, u32, void*, u32, void*, u32, void*, int, void*, void*); u32 *q; OVERLAPPED *o; int r; if (!f) { LE(E_NOSUP); RETS(-1); return; } ROUTINE(8) q = bufs(A32(1), SK(2)); o = ov_begin(ARG(c, 7), A32(0)); r = f(SK(0), q, SK(2), PA(void, 3), SK(4), PA(void, 5), (int)ARG(c, 6), o, 0); DONE(o, r); }
SYS(WSARecvFrom) { FN(f, "WSARecvFrom", int, u32, void*, u32, void*, void*, void*, void*, void*, void*); u32 *q; OVERLAPPED *o; int r; if (!f) { LE(E_NOSUP); RETS(-1); return; } ROUTINE(8) q = bufs(A32(1), SK(2)); o = ov_begin(ARG(c, 7), A32(0)); r = f(SK(0), q, SK(2), PA(void, 3), PA(void, 4), PA(void, 5), PA(void, 6), o, 0); DONE(o, r); }
/* ---- functions a program asks a socket for (WSAIoctl); MSWSOCK.DLL has the older ones as well ---- */
static const struct { u32 g[4]; const char *name; } exts[5] = {
    { { 0xB5367DF1, 0x11CFCBAC, 0x8000CA95, 0x92A1485F }, "AcceptEx" }, { { 0xB5367DF2, 0x11CFCBAC, 0x8000CA95, 0x92A1485F }, "GetAcceptExSockaddrs" }, { { 0xB5367DF0, 0x11CFCBAC, 0x8000CA95, 0x92A1485F }, "TransmitFile" },
    { { 0x25A207B9, 0x4660DDF3, 0xE576E98E, 0x3E06748C }, "ConnectEx" }, { { 0x7FDA2E11, 0x436F8630, 0x36F531A0, 0x57C1EEA6 }, "DisconnectEx" } };
static void *ext(int i, u32 s)                                  /* the 32-bit function, from the socket's own provider */
{
    static void *f[5]; FN(io, "WSAIoctl", int, u32, u32, const void*, u32, void*, u32, void*, void*, void*); u32 n; void *p = 0;
    if (f[i]) return f[i]; if (io && !io(s, 0xC8000006u, exts[i].g, 16, &p, 4, &n, 0, 0) && p) return f[i] = p;
    if (i < 3) { HMODULE h = LoadLibraryA("MSWSOCK.DLL"); p = h ? (void*)GetProcAddress(h, exts[i].name) : 0; if (!p) p = ws(exts[i].name); if (p) f[i] = p; }
    return p;
}
#define EXT(i, sock, ret, ...) ret (WINAPI *f)(__VA_ARGS__) = ext(i, sock); if (!f) { LE(E_NOSUP); RET(0); return; }
#define DONEX(o, r) do { u32 e_ = GetLastError(); ov_end(o, r); LE(e_); RET(r); } while (0)
SYS(AcceptEx) { EXT(0, SK(0), BOOL, u32, u32, void*, u32, u32, u32, void*, void*) OVERLAPPED *o = ov_begin(ARG(c, 7), A32(0)); BOOL r = f(SK(0), SK(1), PA(void, 2), SK(3), SK(4), SK(5), PA(void, 6), o); DONEX(o, r); }
SYS(GetAcceptExSockaddrs)
{
    void (WINAPI *f)(void*, u32, u32, u32, void**, int*, void**, int*); void *l = 0, *r = 0; int nl = 0, nr = 0; f = ext(1, ~0u);
    if (f) f(PA(void, 0), SK(1), SK(2), SK(3), &l, &nl, &r, &nr); if (ARG(c, 4)) *PA(u64, 4) = g64((u32)l); if (ARG(c, 5)) *PA(int, 5) = nl; if (ARG(c, 6)) *PA(u64, 6) = g64((u32)r); if (ARG(c, 7)) *PA(int, 7) = nr; RET(0);
}
SYS(TransmitFile)                                               /* the texts in front of the file and behind it: { head, length, tail, length } */
{
    EXT(2, SK(0), BOOL, u32, void*, u32, u32, void*, void*, u32) u64 *p = PA(u64, 5); u32 b[4]; OVERLAPPED *o; BOOL r; static u32 keep[64][4]; static LONG k; u32 *q = b;
    if (p) { q = keep[InterlockedIncrement(&k) & 63]; q[0] = h32(p[0]); q[1] = (u32)p[1]; q[2] = h32(p[2]); q[3] = (u32)p[3]; }      /* (Windows may look at it until the end) */
    o = ov_begin(ARG(c, 4), A32(0)); r = f(SK(0), (void*)A32(1), SK(2), SK(3), o, p ? q : 0, SK(6)); DONEX(o, r);
}
SYS(ConnectEx) { EXT(3, SK(0), BOOL, u32, void*, int, void*, u32, void*, void*) OVERLAPPED *o = ov_begin(ARG(c, 6), A32(0)); BOOL r = f(SK(0), PA(void, 1), (int)ARG(c, 2), PA(void, 3), SK(4), PA(void, 5), o); DONEX(o, r); }
SYS(DisconnectEx) { EXT(4, SK(0), BOOL, u32, void*, u32, u32) OVERLAPPED *o = ov_begin(ARG(c, 1), A32(0)); BOOL r = f(SK(0), o, SK(2), SK(3)); DONEX(o, r); }
SYS(WSAIoctl)
{
    FN(f, "WSAIoctl", int, u32, u32, void*, u32, void*, u32, void*, void*, void*); u32 *q = 0, code = SK(1), i; OVERLAPPED *o; int r; if (!f) { LE(E_NOSUP); RETS(-1); return; }
    if (code == 0xC8000006u) {                                  /* the address of a function: the 64-bit one of MSWSOCK.DLL */
        u32 *g = PA(u32, 2); u64 a = 0; if (!g || SK(3) < 16 || !ARG(c, 4) || SK(5) < 8) { LE(10014); RETS(-1); return; }
        for (i = 0; i < 5; i++) if (g[0] == exts[i].g[0] && g[1] == exts[i].g[1] && g[2] == exts[i].g[2] && g[3] == exts[i].g[3]) { MOD *m; int e; if (ext(i, SK(0)) && (m = mod_load(L"MSWSOCK.DLL", 0, &e)) != 0) a = mod_proc(m, exts[i].name, 0, 0); break; }
        if (!a) { trace("a socket's function %x-...: not offered", g[0]); LE(10022); RETS(-1); return; }
        *PA(u64, 4) = a; if (ARG(c, 6)) *PA(u32, 6) = 8; if (ARG(c, 7)) { u8 *v = PA(u8, 7); *(u64*)v = 0; *(u64*)(v + 8) = 8; if (*(u64*)(v + 24)) SetEvent((HANDLE)(h32(*(u64*)(v + 24)) & ~1u)); } LE(0); RET(0); return;
    }
    if (code == 0xC8000024u) { LE(E_NOSUP); RETS(-1); return; }     /* (several of them at once) */
    ROUTINE(8)
    if (code == 0x48000022u && SK(5) >= 8) {                    /* the socket below all layers; before Vista nobody knows the question: the socket itself */
        u32 h = 0, n = 0; r = f(SK(0), code, 0, 0, &h, 4, &n, 0, 0); if (r && GetLastError() == 10038) { LE(10038); RETS(-1); return; } *PA(u64, 4) = r ? SK(0) : h; if (ARG(c, 6)) *PA(u32, 6) = 8; LE(0); RET(0); return;
    }
    o = ov_begin(ARG(c, 7), A32(0)); r = f(SK(0), code, PA(void, 2), SK(3), PA(void, 4), SK(5), PA(void, 6), o, 0); DONE(o, r);
}
SYS(WSAWaitForMultipleEvents) { FN(f, "WSAWaitForMultipleEvents", u32, u32, void*, BOOL, u32, BOOL); u32 n = SK(0), h[64], i, r; u64 *p = PA(u64, 1); if (!f || n > 64) { LE(87); RET(0xffffffffu); return; } for (i = 0; i < n; i++) h[i] = h32(p[i]); r = f(n, h, (BOOL)SK(2), SK(3), (BOOL)SK(4)); LE(GetLastError()); ov_sweep(); RET(r); }
