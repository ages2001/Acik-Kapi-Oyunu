/*
 * RetroExtender - REX64.EXE: the native functions (NTDLL's Nt...) for x64
 * programs, done by the 32-bit ones.  Written are those whose structures
 * hold pointers, handles or sizes; a class of information that is not
 * converted here is refused, never handed on as it is.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 * Which functions programs of today ask for: the lists of the REX64-M3
 * study (Copyright (C) 2026 ages2001).
 */
#include "r64.h"
u32 *ov_iosb(u64 at, u64 who, u32 h); void ov_status(u32 *io, u32 st); u32 *ov_find(u64 at);
#define NOTIMPL 0xC0000002u
#define BADCLASS 0xC0000003u
#define SHORT_ 0xC0000004u                                      /* STATUS_INFO_LENGTH_MISMATCH */
#define SMALL 0xC0000023u                                       /* STATUS_BUFFER_TOO_SMALL */
#define NOTSUP 0xC00000BBu
typedef struct { u16 n, max; WCHAR *p; } US32;
typedef struct { u32 len; HANDLE root; US32 *name; u32 attr; void *sd, *qos; } OA32;
static void *nt(const char *n) { void *p = (void*)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), n); if (!p) trace("NTDLL.DLL!%s: not there on this Windows", n); return p; }
#define NT(f, name, ...) LONG (WINAPI *f)(__VA_ARGS__) = nt(name); if (!f) { RETS(NOTIMPL); return; }
static HANDLE hd(u32 h) { return h < 0xfffffffeu || !(r64_ver() >> 31) ? (HANDLE)h : h == 0xffffffffu ? GetCurrentProcess() : GetCurrentThread(); }
#define HD(i) hd(A32(i))                                        /* (-1, -2: this process, this thread; Windows 9x has other numbers for them) */
#define STK(i) ((u32)ARG(c, i))

/* OBJECT_ATTRIBUTES { length, root, name, attributes, security, quality } */
static OA32 *oa(u64 a, OA32 *o, US32 *u)
{
    u8 *p = (u8*)h32(a); if (!a) return 0; o->len = sizeof *o; o->root = (HANDLE)h32(*(u64*)(p + 8)); o->attr = *(u32*)(p + 24); o->sd = (void*)sd32(*(u64*)(p + 32)); o->qos = (void*)h32(*(u64*)(p + 40)); o->name = 0;
    if (*(u64*)(p + 16)) { u8 *q = (u8*)h32(*(u64*)(p + 16)); u->n = *(u16*)q; u->max = *(u16*)(q + 2); u->p = (WCHAR*)h32(*(u64*)(q + 8)); o->name = u; } return o;
}
static void iosb(u64 a, const u32 *io) { u8 *p = (u8*)h32(a); if (!a) return; *(u64*)p = io[0]; *(u64*)(p + 8) = io[1]; }
static void hout(u64 a, HANDLE h, LONG r) { if (a && r >= 0) *(u64*)h32(a) = (u32)h; }
#define LEN(i, v) do { if (ARG(c, i)) *PA(u32, i) = (v); } while (0)

SYS(NtClose) { NT(f, "NtClose", HANDLE); RETS(f(HD(0))); }
SYS(NtDuplicateObject) { HANDLE h = 0; LONG r; NT(f, "NtDuplicateObject", HANDLE, HANDLE, HANDLE, HANDLE*, u32, u32, u32); r = f(HD(0), HD(1), HD(2), &h, STK(4), STK(5), STK(6)); hout(ARG(c, 3), h, r); RETS(r); }
/* may a program of low integrity open it for writing?  0: no; 1: yes; 2: look at the handle (r64il.c).  path: what it is called by Windows' other functions */
#define WRITES 0x520D0156u
static int may(const OA32 *o, u32 a, WCHAR *path)
{
    const WCHAR *n; u32 k; path[0] = 0; if (!il_low() || !(a & WRITES) || !o) return 1; if (o->root) return il_opened(o->root, ~0u, ~0u, "a file below a folder") ? 0 : 1;
    n = o->name ? o->name->p : 0; k = o->name ? o->name->n / 2 : 0; if (k > 4 && n[0] == '\\' && n[1] == '?' && n[2] == '?' && n[3] == '\\') { n += 4; k -= 4; } if (k < 2 || n[1] != ':') return 2; if (k >= MAX_PATH) return 0; xcpy(path, n, 2 * k); path[k] = 0; return !il_path(path, GENERIC_WRITE);
}
SYS(NtOpenFile)
{
    OA32 o; US32 u; HANDLE h = 0; u32 io[2] = { 0, 0 }; LONG r; WCHAR path[MAX_PATH]; int m; NT(f, "NtOpenFile", HANDLE*, u32, void*, u32*, u32, u32); if (!(m = may(oa(ARG(c, 2), &o, &u), STK(1), path))) { RETS(0xC0000022u); return; }
    if (m == 2) { r = f(&h, STK(1) | READ_CONTROL, &o, io, STK(4), STK(5)); if (r < 0 || il_opened(h, ~0u, ~0u, "a device or pipe")) { if (r >= 0) CloseHandle(h); RETS(r < 0 ? r : (LONG)0xC0000022); return; } hout(ARG(c, 0), h, r); iosb(ARG(c, 3), io); RETS(r); return; }
    r = f(&h, STK(1), oa(ARG(c, 2), &o, &u), io, STK(4), STK(5)); hout(ARG(c, 0), h, r); iosb(ARG(c, 3), io); RETS(r);
}
SYS(NtCreateFile)
{
    OA32 o; US32 u; HANDLE h = 0; u32 io[2] = { 0, 0 }; LONG r; WCHAR path[MAX_PATH]; int m; NT(f, "NtCreateFile", HANDLE*, u32, void*, u32*, void*, u32, u32, u32, u32, void*, u32);
    if (!(m = may(oa(ARG(c, 2), &o, &u), STK(1), path))) { RETS(0xC0000022u); return; }
    r = f(&h, STK(1) | (m == 2 ? READ_CONTROL : 0), oa(ARG(c, 2), &o, &u), io, PA(void, 4), STK(5), STK(6), STK(7), STK(8), PA(void, 9), STK(10)); if (r >= 0 && m == 2 && il_opened(h, ~0u, ~0u, "a device or pipe")) { CloseHandle(h); RETS(0xC0000022u); return; }
    if (r >= 0 && io[1] == 2 && path[0]) il_newfile(path); hout(ARG(c, 0), h, r); iosb(ARG(c, 3), io); RETS(r);
}
SYS(NtOpenDirectoryObject) { OA32 o; US32 u; HANDLE h = 0; LONG r; NT(f, "NtOpenDirectoryObject", HANDLE*, u32, void*); r = f(&h, STK(1), oa(ARG(c, 2), &o, &u)); hout(ARG(c, 0), h, r); RETS(r); }
/* handle, event, function to call when it is over (refused: it would be called with 32-bit code), its argument, status block ... */
static void rw(CPU *c, int wr)
{
    u32 *io; LONG r; NT(f, wr ? "NtWriteFile" : "NtReadFile", HANDLE, HANDLE, void*, void*, u32*, void*, u32, void*, void*);
    if (ARG(c, 2)) { trace("NtRead/WriteFile with a function to call: refused"); RETS(NOTSUP); return; } if (!ARG(c, 4)) { RETS(0xC0000005u); return; }
    io = ov_iosb(ARG(c, 4), ARG(c, 3), A32(0)); if (!io) { RETS(0xC0000017u); return; }
    r = f(HD(0), HD(1), 0, (void*)(ARG(c, 3) ? (u32)io : 0), io, PA(void, 5), STK(6), PA(void, 7), PA(void, 8)); ov_status(io, (u32)r); RETS(r);
}
SYS(NtReadFile) { rw(c, 0); }
SYS(NtWriteFile) { rw(c, 1); }
SYS(NtDeviceIoControlFile)
{
    u32 *io; LONG r; NT(f, "NtDeviceIoControlFile", HANDLE, HANDLE, void*, void*, u32*, u32, void*, u32, void*, u32);
    if (ARG(c, 2)) { trace("NtDeviceIoControlFile with a function to call: refused"); RETS(NOTSUP); return; } if (!ARG(c, 4)) { RETS(0xC0000005u); return; }
    /* what is asked of a driver of 32-bit Windows is handed on only where the structures have no pointers: files (9), named pipes (17), volumes and disks by METHOD_BUFFERED */
    { u32 code = STK(5), t = code >> 16; if (t != 9 && t != 0x11 && t != 0x56 && !((t == 7 || t == 0x2D) && !(code & 3))) { trace("NtDeviceIoControlFile(%x): refused", code); RETS(NOTSUP); return; } }
    io = ov_iosb(ARG(c, 4), ARG(c, 3), A32(0)); if (!io) { RETS(0xC0000017u); return; }
    r = f(HD(0), HD(1), 0, (void*)(ARG(c, 3) ? (u32)io : 0), io, STK(5), PA(void, 6), STK(7), PA(void, 8), STK(9)); ov_status(io, (u32)r); RETS(r);
}
SYS(NtCancelIoFile) { u32 io[2] = { 0, 0 }; LONG r; NT(f, "NtCancelIoFile", HANDLE, u32*); r = f(HD(0), io); iosb(ARG(c, 1), io); ov_sweep(); RETS(r); }
SYS(NtCancelIoFileEx)
{
    u32 io[2] = { 0, 0 }, *w = 0; LONG r; NT(f, "NtCancelIoFileEx", HANDLE, u32*, u32*); if (ARG(c, 1) && !(w = ov_find(ARG(c, 1)))) { io[0] = 0xC0000225u; iosb(ARG(c, 2), io); RETS(io[0]); return; }
    r = f(HD(0), w, io); iosb(ARG(c, 2), io); ov_sweep(); RETS(r);
}

/* ---- memory ---- */
static int here(CPU *c, int i) { u64 h = ARG(c, i); return h == ~0ull || GetCurrentProcess() == (HANDLE)h32(h); }
SYS(NtMapViewOfSection)
{
    u64 *b = PA(u64, 2), *vs = PA(u64, 6); u32 at = b ? h32(*b) : 0, size = vs ? (u32)*vs : 0; LONG r; NT(f, "NtMapViewOfSection", HANDLE, HANDLE, u32*, u32, u32, void*, u32*, u32, u32, u32);
    if (!b || !vs) { RETS(0xC0000005u); return; } if (*vs >> 32 || ARG(c, 4) >> 32) { RETS(0xC0000017u); return; } if (*b >> 32 && at == (u32)*b) { RETS(0xC0000018u); return; }
    if (here(c, 1) && mit_newcode(STK(9))) { RETS(0xC0000604u); return; }
    r = f(HD(0), HD(1), &at, 0, STK(4), PA(void, 5), &size, STK(7), STK(8), STK(9)); if (r >= 0) { *b = g64(at); *vs = size; } RETS(r);
}
SYS(NtProtectVirtualMemory)
{
    u64 *b = PA(u64, 1), *z = PA(u64, 2); u32 at, n; DWORD o = 0; LONG r; if (!b || !z || !ARG(c, 4)) { RETS(0xC0000005u); return; } at = h32(*b); n = (u32)*z;
    if (*z >> 32 || (*b >> 32 && at == (u32)*b)) { RETS(0xC0000141u); return; }
    if (here(c, 0)) { if (mit_tocode(at, n, STK(3))) { RETS(0xC0000604u); return; } if (!shr_protect((void*)at, n, STK(3), &o)) { u32 e = GetLastError(); RETS(e == ERROR_COMMITMENT_LIMIT ? 0xC000012Du : e == ERROR_INVALID_PARAMETER ? 0xC0000045u : 0xC0000018u); return; } n = ((at + n + 0xfff) & ~0xfffu) - (at & ~0xfffu); at &= ~0xfffu; r = 0; }
    else { r = shr_protect_in(HD(0), (void*)at, n, STK(3), &o) ? 0 : 0xC0000022u; n = ((at + n + 0xfff) & ~0xfffu) - (at & ~0xfffu); at &= ~0xfffu; }
    if (r >= 0) { *b = g64(at); *z = n; *PA(u32, 4) = o; } RETS(r);
}
SYS(NtUnmapViewOfSection) { NT(f, "NtUnmapViewOfSection", HANDLE, void*); RETS(f(HD(0), PA(void, 1))); }
static void mem(CPU *c, const char *n) { u32 k = 0; LONG r; NT(f, n, HANDLE, void*, void*, u32, u32*); if (ARG(c, 3) >> 32) { RETS(0xC0000005u); return; } r = f(HD(0), PA(void, 1), PA(void, 2), (u32)ARG(c, 3), &k); if (ARG(c, 4)) *PA(u64, 4) = k; RETS(r); }
SYS(NtReadVirtualMemory) { mem(c, "NtReadVirtualMemory"); }
SYS(NtWriteVirtualMemory) { u32 k = 0; if (here(c, 0)) { mem(c, "NtWriteVirtualMemory"); return; } if (ARG(c, 3) >> 32) { RETS(0xC0000005u); return; } { BOOL r = shr_write(HD(0), A32(1), PA(void, 2), (u32)ARG(c, 3), &k); if (ARG(c, 4)) *PA(u64, 4) = k; RETS(r ? 0 : 0x8000000Du); } }
/* text behind a UNICODE_STRING: 32-bit { len, max, pointer } text  ->  64-bit { len, max, -, pointer } text.  The size it needs, or 0: does not fit */
static u32 ustr(u8 *to, u64 to64, u32 room, const US32 *u, u32 head)
{
    u32 n = u->n, need = head + (u->p ? n + 2 : 0); if (need > room) return 0; if (u->p) { xcpy(to + head, u->p, n); *(u16*)(to + head + n) = 0; } *(u16*)to = (u16)n; *(u16*)(to + 2) = u->p ? (u16)(n + 2) : 0; *(u32*)(to + 4) = 0; *(u64*)(to + 8) = u->p ? to64 + head : 0; return need;
}
SYS(NtQueryVirtualMemory)                                       /* (process, address, class, buffer, size, size it has) */
{
    u32 cls = STK(2), n = (u32)ARG(c, 4); LONG r;
    if (cls == 0) {
        if (n < 48) { RETS(SHORT_); return; }
        if (here(c, 0)) {                                       /* this process: as VirtualQuery, with the windows above 4 GB */
            u64 a = ARG(c, 1), k = c->r[RCX], d = c->r[RDX], e = c->r[R8]; u32 was = TEB64(thr_cur(), 0x68, u32), ok; c->r[RCX] = a; c->r[RDX] = c->r[R9]; c->r[R8] = 48; sys_VirtualQuery(c); ok = (u32)c->r[RAX]; c->r[RCX] = k; c->r[RDX] = d; c->r[R8] = e; lasterr(was);
            if (ok && ARG(c, 5)) *PA(u64, 5) = 48; RETS(ok ? 0 : 0xC000000Du); return; }
        { MEMORY_BASIC_INFORMATION m; u8 *d = PA(u8, 3); u32 k; NT(f, "NtQueryVirtualMemory", HANDLE, void*, u32, void*, u32, u32*); if (ARG(c, 1) >> 32) { RETS(0xC000000Du); return; } r = f(HD(0), (void*)(u32)ARG(c, 1), 0, &m, sizeof m, &k);
          if (r >= 0) { xset(d, 0, 48); *(u64*)d = (u32)m.BaseAddress; *(u64*)(d + 8) = (u32)m.AllocationBase; *(u32*)(d + 16) = m.AllocationProtect; *(u64*)(d + 24) = m.RegionSize; *(u32*)(d + 32) = m.State; *(u32*)(d + 36) = m.Protect; *(u32*)(d + 40) = m.Type; if (ARG(c, 5)) *PA(u64, 5) = 48; } RETS(r); return; }
    }
    if (cls == 2) {                                             /* the file behind the memory.  A module of ours was read, not mapped: its name is known */
        static WCHAR dev[32]; u8 b[1100]; u32 k; US32 *u = (US32*)b; MOD *m = here(c, 0) ? mod_byaddr(ARG(c, 1)) : 0; NT(f, "NtQueryVirtualMemory", HANDLE, void*, u32, void*, u32, u32*);
        if (m) { WCHAR d[3]; DWORD (WINAPI *q)(const WCHAR*, WCHAR*, DWORD) = k32("QueryDosDeviceW"); u32 l; d[0] = m->path[0]; d[1] = ':'; d[2] = 0; dev[0] = 0; if (m->path[1] != ':' || !q || !q(d, dev, 32)) { RETS(0xC0000141u); return; }
            u->p = (WCHAR*)(b + 8); xcpy(u->p, dev, 2 * wlen(dev) + 2); wcat(u->p, m->path + 2); l = wlen(u->p); u->n = (u16)(l * 2); u->max = u->n + 2; r = 0; }
        else r = f(HD(0), PA(void, 1), 2, b, sizeof b, &k);
        if (r >= 0) { u32 z = ustr(PA(u8, 3), ARG(c, 3), n, u, 16); if (!z) r = 0x80000005; if (ARG(c, 5)) *PA(u64, 5) = 16 + u->n + 2; } RETS(r); return; }
    trace("NtQueryVirtualMemory: class %d refused", cls); RETS(BADCLASS);
}

/* ---- the registry ----  (its answers, KEY_..._INFORMATION, have no pointers: the same in both worlds) */
static US32 *us_in(u64 a, US32 *u) { u8 *q = (u8*)h32(a); if (!a) return 0; u->n = *(u16*)q; u->max = *(u16*)(q + 2); u->p = (WCHAR*)h32(*(u64*)(q + 8)); return u; }
#define VIEW 0x300                                              /* KEY_WOW64_64KEY, _32KEY: this Windows has one registry */
SYS(NtOpenKey) { OA32 o; US32 u; HANDLE h = 0; LONG r; NT(f, "NtOpenKey", HANDLE*, u32, void*); r = f(&h, STK(1) & ~VIEW, oa(ARG(c, 2), &o, &u)); hout(ARG(c, 0), h, r); RETS(r); }
SYS(NtOpenKeyEx) { OA32 o; US32 u; HANDLE h = 0; LONG r; NT(f, "NtOpenKey", HANDLE*, u32, void*); if (STK(3) & ~0xCu) { RETS(0xC000000Du); return; } r = f(&h, STK(1) & ~VIEW, oa(ARG(c, 2), &o, &u)); hout(ARG(c, 0), h, r); RETS(r); }       /* (8: a link itself, 4: with the right to back up) */
SYS(NtCreateKey) { OA32 o; US32 u, v; HANDLE h = 0; LONG r; NT(f, "NtCreateKey", HANDLE*, u32, void*, u32, void*, u32, u32*); r = f(&h, STK(1) & ~VIEW, oa(ARG(c, 2), &o, &u), 0, us_in(ARG(c, 4), &v), STK(5), PA(u32, 6)); hout(ARG(c, 0), h, r); RETS(r); }
SYS(NtDeleteKey) { NT(f, "NtDeleteKey", HANDLE); RETS(f(HD(0))); }
SYS(NtFlushKey) { NT(f, "NtFlushKey", HANDLE); RETS(f(HD(0))); }
SYS(NtDeleteValueKey) { US32 u; NT(f, "NtDeleteValueKey", HANDLE, void*); RETS(f(HD(0), us_in(ARG(c, 1), &u))); }
SYS(NtSetValueKey) { US32 u; NT(f, "NtSetValueKey", HANDLE, void*, u32, u32, void*, u32); RETS(f(HD(0), us_in(ARG(c, 1), &u), 0, STK(3), PA(void, 4), STK(5))); }
SYS(NtQueryValueKey) { US32 u; NT(f, "NtQueryValueKey", HANDLE, void*, u32, void*, u32, u32*); RETS(f(HD(0), us_in(ARG(c, 1), &u), STK(2), PA(void, 3), STK(4), PA(u32, 5))); }
SYS(NtQueryKey) { NT(f, "NtQueryKey", HANDLE, u32, void*, u32, u32*); if (STK(1) > 4) { RETS(BADCLASS); return; } RETS(f(HD(0), STK(1), PA(void, 2), STK(3), PA(u32, 4))); }
SYS(NtEnumerateKey) { NT(f, "NtEnumerateKey", HANDLE, u32, u32, void*, u32, u32*); if (STK(2) > 4) { RETS(BADCLASS); return; } RETS(f(HD(0), STK(1), STK(2), PA(void, 3), STK(4), PA(u32, 5))); }
SYS(NtEnumerateValueKey) { NT(f, "NtEnumerateValueKey", HANDLE, u32, u32, void*, u32, u32*); RETS(f(HD(0), STK(1), STK(2), PA(void, 3), STK(4), PA(u32, 5))); }
SYS(RtlFormatCurrentUserKeyPath)
{
    US32 u = { 0, 0, 0 }; u8 *o = PA(u8, 0); LONG r; void (WINAPI *fr)(US32*) = (void*)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "RtlFreeUnicodeString"); WCHAR *w; NT(f, "RtlFormatCurrentUserKeyPath", US32*); if (!o) { RETS(0xC0000005u); return; }
    r = f(&u); if (r < 0) { RETS(r); return; } w = xalloc(u.n + 2); if (w) { xcpy(w, u.p, u.n); w[u.n / 2] = 0; } if (fr) fr(&u); if (!w) { RETS(0xC0000017u); return; }      /* (the program frees it with its RtlFreeUnicodeString) */
    *(u16*)o = u.n; *(u16*)(o + 2) = u.n + 2; *(u32*)(o + 4) = 0; *(u64*)(o + 8) = (u32)w; RETS(0);
}

/* ---- questions ---- */
SYS(NtQueryInformationThread)
{
    u32 cls = STK(1), n = STK(3), k = 0; u8 *d = PA(u8, 2); LONG r; NT(f, "NtQueryInformationThread", HANDLE, u32, void*, u32, u32*);
    if (cls == 0) { u32 b[7]; THR *t; if (n != 48) { RETS(SHORT_); return; } r = f(HD(0), 0, b, 28, &k); if (r < 0) { RETS(r); return; } xset(d, 0, 48); *(u32*)d = b[0]; EnterCriticalSection(&r64_cs); for (t = r64_thrs; t && t->tid != b[3]; t = t->next) ; if (t) *(u64*)(d + 8) = t->teb; LeaveCriticalSection(&r64_cs);        /* (the 64-bit block; of a foreign thread none) */
        *(u64*)(d + 16) = b[2]; *(u64*)(d + 24) = b[3]; *(u64*)(d + 32) = b[4]; *(u32*)(d + 40) = b[5]; *(u32*)(d + 44) = b[6]; LEN(4, 48); RETS(0); return; }
    if (cls == 9) { THR *t; u32 b[7]; if (n != 8) { RETS(SHORT_); return; } r = f(HD(0), 0, b, 28, &k); if (r < 0) { RETS(r); return; } EnterCriticalSection(&r64_cs); for (t = r64_thrs; t && t->tid != b[3]; t = t->next) ; if (t) *(u64*)d = t->start; LeaveCriticalSection(&r64_cs); if (!t) { RETS(NOTSUP); return; } LEN(4, 8); RETS(0); return; }
    switch (cls) { case 1: case 12: case 14: case 16: case 17: case 20: case 35: r = f(HD(0), cls, d, n, &k); LEN(4, k); RETS(r); return; }     /* times, the last one, boost, I/O under way, hidden, break, suspended how often: numbers */
    trace("NtQueryInformationThread: class %d refused", cls); RETS(BADCLASS);
}
SYS(NtQueryInformationProcess)
{
    u32 cls = STK(1), n = STK(3), k = 0; u8 *d = PA(u8, 2); LONG r; NT(f, "NtQueryInformationProcess", HANDLE, u32, void*, u32, u32*);
    if (cls == 0) { u32 b[6]; if (n != 48) { RETS(SHORT_); return; } r = f(HD(0), 0, b, 24, &k); if (r < 0) { RETS(r); return; }
        *(u32*)d = b[0]; *(u32*)(d + 4) = 0; *(u64*)(d + 8) = b[4] == GetCurrentProcessId() ? g64(r64_peb) : shr_peb(HD(0));       /* (of another process: only if it is an x64 program; else that is a 32-bit block, not what is asked for) */
        *(u64*)(d + 16) = b[2]; *(u32*)(d + 24) = b[3]; *(u32*)(d + 28) = 0; *(u64*)(d + 32) = b[4]; *(u64*)(d + 40) = b[5]; LEN(4, 48); RETS(0); return; }
    if (cls == 7 || cls == 30) { u32 v = 0; if (n != 8) { RETS(SHORT_); return; } r = f(HD(0), cls, &v, 4, &k); if (r >= 0) { *(u64*)d = v; LEN(4, 8); } RETS(r); return; }        /* debugger's port, object */
    if (cls == 26) { if (n != 8) { RETS(SHORT_); return; } if (!here(c, 0) && !shr_peb(HD(0))) { RETS(NOTSUP); return; } *(u64*)d = 0; LEN(4, 8); RETS(0); return; }       /* the 32-bit block of a 64-bit process: none */
    if (cls == 27 || cls == 43) { u8 b[1100]; US32 *u = (US32*)b; u32 z; r = f(HD(0), cls, b, sizeof b, &k); if (r >= 0) { z = ustr(d, ARG(c, 2), n, u, 16); LEN(4, 16 + u->n + 2); if (!z) r = SHORT_; } RETS(r); return; }     /* the file's name */
    switch (cls) { case 4: case 12: case 18: case 20: case 24: case 29: case 31: case 34: case 36: r = f(HD(0), cls, d, n, &k); LEN(4, k); RETS(r); return; }        /* times, error mode, priority, handles, session, break, debug flags, execution, cookie: no pointers */
    trace("NtQueryInformationProcess: class %d refused", cls); RETS(BADCLASS);
}
SYS(NtQueryObject)
{
    u32 cls = STK(1), n = STK(3), k = 0, z; u8 *d = PA(u8, 2); LONG r; NT(f, "NtQueryObject", HANDLE, u32, void*, u32, u32*);
    if (cls == 0 || cls == 4) { r = f(HD(0), cls, d, n, &k); LEN(4, k); RETS(r); return; }
    if (cls == 1 || cls == 2) {                                 /* name; kind (name and 58h bytes of numbers) */
        u32 head = cls == 1 ? 16 : 16 + 0x58, cap = 0x10000 + 0x100; u8 *b = xalloc(cap); US32 *u = (US32*)b; if (!b) { RETS(0xC0000017u); return; }
        r = f(HD(0), cls, b, cap, &k); if (r < 0) { xfree(b); RETS(r); return; }
        LEN(4, head + (u->p ? u->n + 2 : 0)); if (n < head) { xfree(b); RETS(SHORT_); return; } z = ustr(d, ARG(c, 2), n, u, head); if (cls == 2 && z) xcpy(d + 16, b + 8, 0x58); xfree(b); RETS(z ? 0 : (s32)(cls == 1 ? 0x80000005u : SHORT_)); return; }
    trace("NtQueryObject: class %d refused", cls); RETS(BADCLASS);
}
SYS(NtQueryDirectoryObject)                                     /* (directory, buffer, size, one, from the start, position, size it has): pairs of texts, an empty pair, the texts */
{
    u32 n = STK(2), k = 0, ctx = ARG(c, 5) ? *PA(u32, 5) : 0, was, i, m, need; u8 *d = PA(u8, 1), *b, *e; US32 *u; LONG r; int one = (u8)ARG(c, 3); NT(f, "NtQueryDirectoryObject", HANDLE, void*, u32, u32, u32, u32*, u32*);
    if (!ARG(c, 5)) { RETS(0xC0000005u); return; } b = xalloc(n + 64); if (!b) { RETS(0xC0000017u); return; }
    if ((u8)ARG(c, 4)) ctx = 0; was = ctx; r = f(HD(0), b, n / 2 + 16 < n ? n / 2 + 16 : n, one, (u8)ARG(c, 4), &ctx, &k);          /* (half the room: the 64-bit heads are twice as large) */
    if (r < 0 || r == (LONG)0x8000001A) { LEN(6, k * 2); xfree(b); RETS(r); return; }
    u = (US32*)b; if (one) m = 1; else for (m = 0; u[2 * m].p; m++) ; for (need = 32 * (m + 1), i = 0; i < 2 * m; i++) need += u[i].n + 2;
    if (need > n) { LEN(6, need); xfree(b); (void)was; RETS(SMALL); return; }
    xset(d, 0, 32 * (m + 1)); e = d + 32 * (m + 1); for (i = 0; i < 2 * m; i++) { u8 *q = d + 16 * i; xcpy(e, u[i].p, u[i].n); *(u16*)(e + u[i].n) = 0; *(u16*)q = u[i].n; *(u16*)(q + 2) = u[i].n + 2; *(u64*)(q + 8) = ARG(c, 1) + (e - d); e += u[i].n + 2; }
    *PA(u32, 5) = ctx; LEN(6, need); xfree(b); RETS(r);
}
SYS(NtQuerySystemInformation)
{
    u32 cls = STK(0), n = STK(2), k = 0; u8 *d = PA(u8, 1); LONG r; NT(f, "NtQuerySystemInformation", u32, void*, u32, u32*);
    switch (cls) { case 1: case 3: case 8: case 23: case 35: r = f(cls, d, n, &k); LEN(3, k); RETS(r); return; }           /* processor, time of day, times of the processors, interrupts, kernel debugger: no pointers */
    if (cls == 0) { u32 b[11]; if (n < 64) { LEN(3, 64); RETS(SHORT_); return; } r = f(0, b, 44, &k); if (r < 0) { RETS(r); return; } xset(d, 0, 64); xcpy(d, b, 28); *(u64*)(d + 32) = b[7]; *(u64*)(d + 40) = b[8]; *(u64*)(d + 48) = b[9]; d[56] = (u8)b[10]; LEN(3, 64); RETS(0); return; }
    if (cls == 5) {                                             /* the processes and their threads */
        u32 cap = 0x20000, i, need = 0, last = 0, v5; u8 *b = 0, *p, *q; for (;;) { b = xalloc(cap); if (!b) { RETS(0xC0000017u); return; } r = f(5, b, cap, &k); if ((u32)r != SHORT_ || cap >= 0x800000) break; xfree(b); cap *= 2; }
        if (r < 0) { xfree(b); RETS(r); return; }
        v5 = !*(u32*)b || *(u32*)b >= 184 + 64 * *(u32*)(b + 4);        /* the layout, from the first entry (it has no name): the version does not tell it, RetroExtender's answer for old systems has the new one */
        for (p = b;; p += *(u32*)p) {
            /* 32-bit: next, threads, 24 free, 3 times, name (56), priority 64, id 68, parent 72, handles 76, session 80, - 84, sizes 88 - 131, files 136 - 183, threads of 64 bytes at 184 (NT 3.x and 4.0: at 136) */
            u32 th = *(u32*)(p + 4), nx = *(u32*)p, t32 = v5 ? 184 : 136, t64 = 0x100, s = t64 + th * 0x50, l = *(u16*)(p + 56), size = (s + l + 2 + 7) & ~7u;
            if (need + size <= n) {
                q = d + need; xset(q, 0, size); *(u32*)q = nx ? size : 0; *(u32*)(q + 4) = th; xcpy(q + 8, p + 8, 48); if (*(u32*)(p + 60)) { *(u16*)(q + 56) = (u16)l; *(u16*)(q + 58) = (u16)(l + 2); *(u64*)(q + 64) = ARG(c, 1) + need + s; xcpy(q + s, *(void**)(p + 60), l); }
                *(u32*)(q + 72) = *(u32*)(p + 64); *(u64*)(q + 80) = *(u32*)(p + 68); *(u64*)(q + 88) = *(u32*)(p + 72); *(u32*)(q + 96) = *(u32*)(p + 76); *(u32*)(q + 100) = v5 ? *(u32*)(p + 80) : 0;
                *(u64*)(q + 0x70) = *(u32*)(p + 88); *(u64*)(q + 0x78) = *(u32*)(p + 92); *(u32*)(q + 0x80) = *(u32*)(p + 96); for (i = 0; i < 9; i++) *(u64*)(q + 0x88 + 8 * i) = *(u32*)(p + 100 + 4 * i); if (v5) xcpy(q + 0xD0, p + 136, 48);
                for (i = 0; i < th; i++) { u8 *x = p + t32 + 64 * i, *y = q + t64 + 0x50 * i; xcpy(y, x, 28); *(u64*)(y + 32) = *(u32*)(x + 28); *(u64*)(y + 40) = *(u32*)(x + 32); *(u64*)(y + 48) = *(u32*)(x + 36); xcpy(y + 56, x + 40, 20); }
            }
            last = size; need += size; if (!nx) break;
        }
        (void)last; xfree(b); LEN(3, need); RETS(need <= n ? 0 : (s32)SHORT_); return; }
    trace("NtQuerySystemInformation: class %d refused", cls); RETS(BADCLASS);
}
SYS(NtQuerySection)
{
    u32 b[4], k = 0; u8 *d = PA(u8, 2); LONG r; NT(f, "NtQuerySection", HANDLE, u32, void*, u32, u32*); if (STK(1) != 0) { trace("NtQuerySection: class %d refused", STK(1)); RETS(BADCLASS); return; } if ((u32)ARG(c, 3) < 24) { RETS(SHORT_); return; }
    r = f(HD(0), 0, b, 16, &k); if (r >= 0) { *(u64*)d = b[0]; *(u32*)(d + 8) = b[1]; *(u32*)(d + 12) = 0; *(u64*)(d + 16) = *(u64*)(b + 2); if (ARG(c, 4)) *PA(u64, 4) = 24; } RETS(r);
}
