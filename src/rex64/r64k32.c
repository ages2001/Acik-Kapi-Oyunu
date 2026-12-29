/*
 * RetroExtender - REX64.EXE: the functions of KERNEL32 and NTDLL that need
 * more than a conversion of their arguments.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
#include "r64.h"

#define LE(e) lasterr(e)
void *k32(const char *n) { HMODULE h = GetModuleHandleA("KERNEL32.DLL"); return (void*)GetProcAddress(h, n); }

/* (KERNEL32.DLL's own 64-bit code gives out the small blocks and calls these for the others: dll/heap.c)
   ---- heap: blocks of an x64 program begin at a multiple of 16, those of 32-bit Windows at one of 8, of Windows 9x at one of 4 ----
   block = Windows' block + 8 to + 20; the 8 bytes before it: a mark and the distance */
#define MARK 0x34365852u
static void *hmake(u8 *p) { u8 *q; if (!p) return 0; q = (u8*)(((u32)p + 23) & ~15u); ((u32*)q)[-2] = MARK; ((u32*)q)[-1] = q - p; return q; }
static u32 hdist(u32 q) { return (q & 15) == 0 && ((u32*)q)[-2] == MARK ? ((u32*)q)[-1] : 0; }
static u32 hflags(u32 f) { return f & (HEAP_NO_SERIALIZE | HEAP_ZERO_MEMORY | HEAP_REALLOC_IN_PLACE_ONLY); }         /* (failure is reported by 0, not by an exception) */
SYS(RexHeapAlloc)
{
    u64 n = ARG(c, 2); void *p = n > 0x7ffe0000u ? 0 : HeapAlloc((HANDLE)A32(0), hflags((u32)ARG(c, 1)), (u32)n + 24);
    if (!p) LE(ERROR_NOT_ENOUGH_MEMORY); RET((u32)hmake(p));
}
SYS(RexHeapReAlloc)
{
    u64 n = ARG(c, 3); u32 q = A32(2), d = q ? hdist(q) : 0, f = hflags((u32)ARG(c, 1)), old; HANDLE h = (HANDLE)A32(0); u8 *p, *r;
    if (!q || n > 0x7ffe0000u) { LE(ERROR_NOT_ENOUGH_MEMORY); RET(0); return; }
    if (!d) { RET((u32)HeapReAlloc(h, f, (void*)q, (u32)n)); return; }
    old = HeapSize(h, 0, (void*)(q - d)) - d;
    p = HeapReAlloc(h, f, (void*)(q - d), (u32)n + 24);
    if (!p && !(f & HEAP_REALLOC_IN_PLACE_ONLY) && old < 0x7ffe0000u && (p = HeapAlloc(h, f, (u32)n + 24)) != 0) {
        r = hmake(p); xcpy(r, (void*)q, old < (u32)n ? old : (u32)n); ((u32*)q)[-2] = 0; HeapFree(h, f & HEAP_NO_SERIALIZE, (void*)(q - d)); RET((u32)r); return; }
    if (!p) { LE(ERROR_NOT_ENOUGH_MEMORY); RET(0); return; }
    r = (u8*)(((u32)p + 23) & ~15u);
    if ((u32)(r - p) != d) xcpy(r, p + d, old < (u32)n ? old : (u32)n);
    if ((f & HEAP_ZERO_MEMORY) && (u32)n > old) xset(r + old, 0, (u32)n - old);
    ((u32*)r)[-2] = MARK; ((u32*)r)[-1] = r - p; RET((u32)r);
}
SYS(RexHeapFree)
{
    u32 q = A32(2), d; if (!q) { RET(1); return; } d = hdist(q); if (d) ((u32*)q)[-2] = 0;
    if (HeapFree((HANDLE)A32(0), hflags((u32)ARG(c, 1)), (void*)(q - d))) RET(1); else { LE(GetLastError()); mit_heap((void*)(q - d)); RET(0); }
}
SYS(RexHeapSize) { u32 q = A32(2), d = q ? hdist(q) : 0; u32 n = q ? HeapSize((HANDLE)A32(0), 0, (void*)(q - d)) : ~0u; if (n == ~0u) RET(~0ull); else { /* the size asked for: the 24 bytes more are ours */ RET(d ? n - 24 : n); } }
/* (NT 3.1 has none of the next three) */
SYS(RexHeapValidate) { u32 q = A32(2), d = q ? hdist(q) : 0; BOOL (WINAPI *p)(HANDLE, DWORD, const void*) = k32("HeapValidate"); RET(p ? p((HANDLE)A32(0), 0, q ? (void*)(q - d) : 0) : 1); }
SYS(RexHeapCreate) { u64 m = ARG(c, 2), i = ARG(c, 1); HANDLE h = HeapCreate((u32)ARG(c, 0) & HEAP_NO_SERIALIZE, i > 0x1000000 ? 0x100000 : (u32)i, 0); (void)m; if (!h) LE(GetLastError()); RET((u32)h); }
SYS(RexHeapDestroy) { BOOL r = HeapDestroy((HANDLE)A32(0)); if (!r) LE(GetLastError()); RET(r); }
SYS(HeapQueryInformation) { u32 *p = PA(u32, 2); if (ARG(c, 3) >= 4 && p) { *p = 0; if (ARG(c, 4)) *PA(u64, 4) = 4; RET(1); } else { LE(ERROR_INSUFFICIENT_BUFFER); RET(0); } }
static void hlock(CPU *c, const char *n) { BOOL (WINAPI *p)(HANDLE) = k32(n); if (p) { RET(p((HANDLE)A32(0))); } else { LE(ERROR_CALL_NOT_IMPLEMENTED); RET(0); } }
SYS(HeapLock) { hlock(c, "HeapLock"); }
SYS(HeapUnlock) { hlock(c, "HeapUnlock"); }
SYS(HeapCompact) { RET(0x10000); }

/* ---- memory ---- */
#define MB 0x100000ull
static CRITICAL_SECTION big_cs; void big_start(void) { InitializeCriticalSection(&big_cs); }
static u32 big_piece(BIG *b, u64 a, int make)                   /* where this address is in our memory; 0: nowhere (yet) */
{
    u64 lo = b->lo + ((a - b->lo) & ~(MB - 1)); u32 h; int i;
    for (i = 0; i < r64_nwin; i++) if (r64_win[i].lo == lo) return r64_win[i].host + (u32)(a - lo);
    if (!make) return 0; h = (u32)r64_high((u32)MB, MEM_RESERVE, PAGE_NOACCESS); if (!h) return 0; if (!add_window(lo, (u32)MB, h)) { VirtualFree((void*)h, 0, MEM_RELEASE); return 0; } return h + (u32)(a - lo);
}
static u64 big_new(u64 a, u64 n)
{
    static u64 next = 0x7A080000000ull; BIG *b, *o; int i; u64 lo; if (n > 1ull << 42) return 0; n = (n + 0xffff) & ~0xffffull; b = xalloc(sizeof *b); if (!b) return 0; EnterCriticalSection(&r64_cs); lo = a & ~0xffffull; if (!lo) { lo = next; next += (n + 0x1ffffffffull) & ~0xffffffffull; }
    if (!(u32)(lo >> 32) || lo + n > 0x7fff00000000ull) goto no; for (o = r64_bigs; o; o = o->next) if (lo < o->hi && o->lo < lo + n) goto no; for (i = 0; i < r64_nwin; i++) if (lo < r64_win[i].hi && r64_win[i].lo < lo + n) goto no;
    b->lo = lo; b->hi = lo + n; b->next = r64_bigs; r64_bigs = b; LeaveCriticalSection(&r64_cs); if (r64_trace) trace("%d MB reserved at %I (above 4 GB, real memory only for what is used)", (u32)(n >> 20), lo); return lo;
no: LeaveCriticalSection(&r64_cs); xfree(b); return 0;
}
/* Committing again what is committed gives the pages the new protection - since Windows 2000.  NT 3.1 leaves the old one (measured with Firefox:
   its JavaScript engine commits for code first, to be read and run only, then the same pages for writing, and fell writing there). */
static void *commit(void *at, u32 n, u32 ty, u32 pr)
{
    static int old; void *p = VirtualAlloc(at, n, ty, pr); MEMORY_BASIC_INFORMATION m; u32 a, e; DWORD o; if (!old) old = (r64_ver() & 0xff) < 5 ? 1 : 2;
    if (!p || old == 2 || (ty & MEM_RESERVE) || !(ty & MEM_COMMIT)) return p;
    for (a = (u32)at & ~0xfffu, e = (u32)at + n; a < e && VirtualQuery((void*)a, &m, sizeof m); a = (u32)m.BaseAddress + m.RegionSize) if (m.State == MEM_COMMIT && m.Protect != pr) VirtualProtect((void*)a, (e < (u32)m.BaseAddress + m.RegionSize ? e : (u32)m.BaseAddress + m.RegionSize) - a, pr, &o);
    return p;
}
/* the same call for every piece of [a, a + n); what: 0 commit, 1 decommit, 2 protect */
static BOOL big_do(BIG *b, u64 a, u64 n, int what, u32 pr, DWORD *was)
{
    u64 e = a + n; int first = 1; a &= ~0xfffull; e = (e + 0xfff) & ~0xfffull; if (!n || e > b->hi) { SetLastError(ERROR_INVALID_ADDRESS); return 0; } EnterCriticalSection(&big_cs);
    while (a < e) {
        u64 z = b->lo + ((a - b->lo) & ~(MB - 1)) + MB; u32 h, k; DWORD o = 0; BOOL r; if (z > e) z = e; k = (u32)(z - a); h = big_piece(b, a, what == 0);
        if (!h) { if (what == 1) { a = z; continue; } SetLastError(what ? ERROR_INVALID_ADDRESS : ERROR_NOT_ENOUGH_MEMORY); LeaveCriticalSection(&big_cs); return 0; }
        r = what == 0 ? commit((void*)h, k, MEM_COMMIT, pr) != 0 : what == 1 ? VirtualFree((void*)h, k, MEM_DECOMMIT) : VirtualProtect((void*)h, k, pr, &o); if (!r) { LeaveCriticalSection(&big_cs); return 0; }
        if (first && was) *was = o; first = 0; a = z; }
    LeaveCriticalSection(&big_cs); return 1;
}
static BOOL big_free(BIG *b)
{
    BIG **q; int i; EnterCriticalSection(&big_cs); EnterCriticalSection(&r64_cs); for (q = &r64_bigs; *q != b; q = &(*q)->next) ; *q = b->next;
    for (i = 0; i < r64_nwin; ) if (r64_win[i].lo >= b->lo && r64_win[i].lo < b->hi) { u32 h = r64_win[i].host; VirtualFree((void*)h, 0, MEM_RELEASE); r64_win[i] = r64_win[r64_nwin - 1]; r64_nwin--; } else i++;
    LeaveCriticalSection(&r64_cs); LeaveCriticalSection(&big_cs); xfree(b); return 1;
}
SYS(VirtualProtect)
{
    u64 a = ARG(c, 0), n = ARG(c, 1); DWORD o = 0; BOOL r; BIG *b = (u32)(a >> 32) ? big_of(a) : 0; if (n >> 32) { LE(ERROR_INVALID_PARAMETER); RET(0); return; }
    if (!ARG(c, 3)) { LE(ERROR_NOACCESS); RET(0); return; } { int x = b ? mit_newcode((u32)ARG(c, 2)) : mit_tocode(h32(a), (u32)n, (u32)ARG(c, 2)); if (x) { LE(x); RET(0); return; } } r = b ? big_do(b, a, n, 2, (u32)ARG(c, 2), &o) : shr_protect((void*)h32(a), (u32)n, (u32)ARG(c, 2), &o); if (r) *PA(u32, 3) = o; else LE(GetLastError()); RET(r);
}
SYS(VirtualAlloc)
{
    u64 a = ARG(c, 0), n = ARG(c, 1), lo; u32 ty = (u32)ARG(c, 2) & ~(MEM_TOP_DOWN | 0x20000000u | 0x200000u), pr = (u32)ARG(c, 3); void *p; u32 h = h32(a);
    if ((ty & 0x80000) && !(ty & (MEM_COMMIT | MEM_RESERVE))) { RET(a); return; }                                                  /* MEM_RESET: a hint */
    ty &= MEM_COMMIT | MEM_RESERVE; { int e = mit_newcode(pr); if (e) { LE(e); RET(0); return; } }
    { BIG *b = (u32)(a >> 32) ? big_of(a) : 0; if (b) { if (ty & MEM_RESERVE) { LE(ERROR_INVALID_ADDRESS); RET(0); return; } if (big_do(b, a, n, 0, pr, 0)) RET(a & ~0xfffull); else { LE(GetLastError()); RET(0); } return; } }
    if (ty == MEM_RESERVE && n >= 0x18000000) { u64 r = big_new(a, n); if (!r) LE(ERROR_NOT_ENOUGH_MEMORY); RET(r); return; }
    if (n > 0x7fff0000u) { LE(ERROR_NOT_ENOUGH_MEMORY); RET(0); return; }
    if ((u32)(a >> 32) && h == (u32)a) {                         /* above 4 GB, asked for by address: a window there */
        lo = a & ~0xffffull; n = ((a + n + 0xfff) & ~0xfffull) - lo;
        if (!(ty & MEM_RESERVE)) { LE(ERROR_INVALID_ADDRESS); RET(0); return; }
        p = VirtualAlloc(0, (u32)n, ty, pr); if (!p) { LE(GetLastError()); RET(0); return; }
        if (!add_window(lo, (u32)((n + 0xffff) & ~0xffffull), (u32)p)) { VirtualFree(p, 0, MEM_RELEASE); LE(ERROR_NOT_ENOUGH_MEMORY); RET(0); return; }
        RET(lo); return;
    }
    if (ty == MEM_COMMIT && !a) ty |= MEM_RESERVE;
    if (a && (s32)h < 0) { LE(ERROR_INVALID_ADDRESS); RET(0); return; }
    p = commit((void*)h, (u32)n, ty, pr); __sync_fetch_and_add(&r64_xgen, 1);
    if (!p && ty == MEM_RESERVE && !a && n >= 0x1000000) { u64 r = big_new(0, n); if (r) { RET(r); return; } SetLastError(ERROR_NOT_ENOUGH_MEMORY); }
    if (!p) LE(GetLastError());
    if (r64_trace > 1) trace("VirtualAlloc(%I, %I, %x, %x) = %x", a, n, ty, pr, p);
    RET(g64((u32)p));
}
/* A hint, says its description: Windows may bring the pages in ahead, nothing else changes.  Without it Firefox reads its 182 MB library once
   from end to end before it loads it (on NT 3.1 minutes) */
SYS(PrefetchVirtualMemory) { if ((u32)ARG(c, 0) != 0xffffffffu || !ARG(c, 1) || !ARG(c, 2) || ARG(c, 3)) { LE(ERROR_INVALID_PARAMETER); RET(0); } else RET(1); }
SYS(VirtualFree)
{
    { u64 at = ARG(c, 0), n = ARG(c, 1); BIG *b = (u32)(at >> 32) ? big_of(at) : 0; if (b) { BOOL r = (u32)ARG(c, 2) == MEM_RELEASE ? at == b->lo && !n && big_free(b) : big_do(b, at, n ? n : b->hi - at, 1, 0, 0); if (!r) LE((u32)ARG(c, 2) == MEM_RELEASE ? ERROR_INVALID_ADDRESS : GetLastError()); RET(r); return; } }
    u64 a = ARG(c, 0); u32 h = h32(a), t = (u32)ARG(c, 2); int i; BOOL r = VirtualFree((void*)h, (u32)ARG(c, 1), t);
    __sync_fetch_and_add(&r64_xgen, 1); if (!r) LE(GetLastError()); else if (t == MEM_RELEASE && (u32)(a >> 32)) for (i = 0; i < r64_nwin; i++) if (r64_win[i].lo == a) { r64_win[i] = r64_win[r64_nwin - 1]; r64_nwin--; break; }
    RET(r);
}
SYS(VirtualQuery)
{
    MEMORY_BASIC_INFORMATION m; u64 a = ARG(c, 0); u8 *d = PA(u8, 1); u32 h = h32(a);
    if (ARG(c, 2) < 48) { LE(ERROR_BAD_LENGTH); RET(0); return; }
    xset(d, 0, 48);
    { BIG *b = (u32)(a >> 32) ? big_of(a) : 0; if (b) {
        u32 at = big_piece(b, a, 0); u64 z = b->lo + ((a - b->lo) & ~(MB - 1)) + MB; *(u64*)(d + 8) = b->lo; *(u32*)(d + 16) = PAGE_NOACCESS; *(u64*)d = a & ~0xfffull;
        if (!at) { while (z < b->hi && !big_piece(b, z, 0)) z += MB; if (z > b->hi) z = b->hi; *(u64*)(d + 24) = z - (a & ~0xfffull); *(u32*)(d + 32) = MEM_RESERVE; *(u32*)(d + 40) = MEM_PRIVATE; }
        else { VirtualQuery((void*)at, &m, sizeof m); if (z > b->hi) z = b->hi; *(u64*)(d + 24) = m.RegionSize < z - (a & ~0xfffull) ? m.RegionSize : z - (a & ~0xfffull); *(u32*)(d + 32) = m.State; *(u32*)(d + 36) = m.State == MEM_COMMIT ? m.Protect : 0; *(u32*)(d + 40) = MEM_PRIVATE; }
        RET(48); return; } }
    if (((u32)(a >> 32) && h == (u32)a) || h >= 0x7fff0000u) {   /* nothing there: free up to the next window or the end */
        u64 e = 0x7fffffff0000ull; int i; if (a >= e) { LE(ERROR_INVALID_PARAMETER); RET(0); return; }
        a &= ~0xfffull; for (i = 0; i < r64_nwin; i++) if (r64_win[i].lo > a && r64_win[i].lo < e) e = r64_win[i].lo;
        *(u64*)d = a; *(u64*)(d + 24) = e - a; *(u32*)(d + 32) = MEM_FREE; *(u32*)(d + 36) = PAGE_NOACCESS; RET(48); return;
    }
    if (!VirtualQuery((void*)h, &m, sizeof m)) { LE(GetLastError()); RET(0); return; }
    /* an image of an x64 program: private memory and views to Windows, one image to the program */
    { MOD *q; u32 b = (u32)m.BaseAddress; for (q = r64_mods; q && !(b >= q->host && b < q->host + q->size); q = q->next) ;
      if (q) { MEMORY_BASIC_INFORMATION x; u32 e = b + m.RegionSize; while (q->shared && e < q->host + q->size && VirtualQuery((void*)e, &x, sizeof x) && x.State == m.State && x.Protect == m.Protect) e = (u32)x.BaseAddress + x.RegionSize; m.RegionSize = e - b; m.AllocationBase = (void*)q->host; m.AllocationProtect = PAGE_EXECUTE_WRITECOPY; m.Type = 0x1000000; } }
    *(u64*)d = g64((u32)m.BaseAddress); *(u64*)(d + 8) = g64((u32)m.AllocationBase); *(u32*)(d + 16) = m.AllocationProtect; *(u64*)(d + 24) = m.RegionSize; *(u32*)(d + 32) = m.State; *(u32*)(d + 36) = m.Protect; *(u32*)(d + 40) = m.Type; RET(48);
}
SYS(GlobalMemoryStatusEx)                                       /* 64 bytes in both worlds */
{
    typedef BOOL (WINAPI *G)(void*); G g = (G)k32("GlobalMemoryStatusEx"); u8 *d = PA(u8, 0); MEMORYSTATUS m;
    if (*(u32*)d != 64) { LE(ERROR_INVALID_PARAMETER); RET(0); return; }
    if (g) { RET(g(d)); return; }
    m.dwLength = sizeof m; GlobalMemoryStatus(&m); if (!m.dwMemoryLoad && m.dwTotalPhys >= 100 && m.dwAvailPhys <= m.dwTotalPhys) m.dwMemoryLoad = (m.dwTotalPhys - m.dwAvailPhys) / (m.dwTotalPhys / 100); *(u32*)(d + 4) = m.dwMemoryLoad; *(u64*)(d + 8) = m.dwTotalPhys; *(u64*)(d + 16) = m.dwAvailPhys; *(u64*)(d + 24) = m.dwTotalPageFile; *(u64*)(d + 32) = m.dwAvailPageFile; *(u64*)(d + 40) = m.dwTotalVirtual; *(u64*)(d + 48) = m.dwAvailVirtual; *(u64*)(d + 56) = 0; RET(1);
}
static void sysinfo(CPU *c)
{
    SYSTEM_INFO s; u8 *d = PA(u8, 0); GetSystemInfo(&s); xset(d, 0, 48);
    *(u16*)d = 9; *(u32*)(d + 4) = s.dwPageSize; *(u64*)(d + 8) = 0x10000; *(u64*)(d + 16) = 0x7FFEFFFFull; *(u64*)(d + 24) = s.dwActiveProcessorMask; *(u32*)(d + 32) = s.dwNumberOfProcessors; *(u32*)(d + 36) = 8664; *(u32*)(d + 40) = s.dwAllocationGranularity; *(u16*)(d + 44) = 6; *(u16*)(d + 46) = 0x0F06; RET(0);
}
SYS(GetSystemInfo) { sysinfo(c); }
SYS(GetNativeSystemInfo) { sysinfo(c); }

/* ---- waiting ---- */
/* An OVERLAPPED of the program: Windows works with one of ours, which has to stay where it is until the operation is over and nobody will speak of it
 * any more.  Three things happen in any order, on several threads: the call that began it returns (in), the operation ends and its result is written to
 * the program's (busy; this may be the last moment the program's one exists), a completion port gives our address (pkt) and wants to know whose it was. */
typedef struct OV { struct OV *next; u64 at, who; OVERLAPPED o; int busy, in, pkt; u32 since; } OV;
static OV *ovs; static CRITICAL_SECTION ov_cs; static int ov_init; static u32 port_of[2048]; static int ports;       /* handles that belong to a completion port (by value / 4) */
static void ov_lock(void) { if (!ov_init) { InitializeCriticalSection(&ov_cs); ov_init = 1; } EnterCriticalSection(&ov_cs); }
static OVERLAPPED *ov_new(u64 at, u64 who, int whole, u32 h)
{
    OV *o; u8 *p = (u8*)h32(at); u32 now; if (!at) return 0; now = GetTickCount();
    ov_lock(); for (o = ovs; o; o = o->next) if (!o->busy && !o->in && (!o->pkt || (o->pkt == 2 && now - o->since > 30000))) break;
    if (!o) { o = xalloc(sizeof *o); if (!o) { LeaveCriticalSection(&ov_cs); return 0; } o->next = ovs; ovs = o; }
    o->at = at; o->who = who; xset(&o->o, 0, sizeof o->o); o->o.Internal = 0x103; if (whole) { o->o.Offset = *(u32*)(p + 16); o->o.OffsetHigh = *(u32*)(p + 20); o->o.hEvent = (HANDLE)h32(*(u64*)(p + 24)); } o->busy = o->in = 1; o->since = now;
    o->pkt = !ports || ((u32)o->o.hEvent & 1) ? 0 : (h >> 2) < 65536 && (port_of[h >> 7] >> ((h >> 2) & 31) & 1) ? 1 : o->o.hEvent ? 0 : 2;       /* 2: perhaps (the same file by another handle) */
    *(u64*)p = 0x103; *(u64*)(p + 8) = 0; LeaveCriticalSection(&ov_cs); return &o->o;
}
static OV *ov_of(void *p) { return (OV*)((u8*)p - ((u32)&((OV*)0)->o)); }
OVERLAPPED *ov_begin(u64 at, u32 h) { return ov_new(at, at, 1, h); }
static void ov_out(OV *o) { u8 *p = (u8*)h32(o->at); if (o->busy && o->at) { *(u64*)(p + 8) = o->o.InternalHigh; *(u64*)p = (u32)o->o.Internal; } o->busy = 0; o->at = 0; }
void ov_sweep(void)                                             /* what is finished becomes visible to the program */
{
    OV *o; if (!ovs) return; ov_lock(); for (o = ovs; o; o = o->next) if (o->busy && o->o.Internal != 0x103) ov_out(o); LeaveCriticalSection(&ov_cs);
}
void ov_end(OVERLAPPED *p, BOOL ok)                             /* right after the call: over, under way, or not begun */
{
    OV *o; u32 e = GetLastError(); if (!p) return; o = ov_of(p); ov_lock(); o->in = 0;
    if (ok || e != ERROR_IO_PENDING) { if (o->busy) { if (!ok && o->o.Internal == 0x103) o->o.Internal = 0xC0000001u; ov_out(o); } if (!ok && e != ERROR_MORE_DATA) o->pkt = 0; }
    LeaveCriticalSection(&ov_cs); SetLastError(e);
}
/* the same for an IO_STATUS_BLOCK of the native functions: its two fields are those an OVERLAPPED begins with */
u32 *ov_iosb(u64 at, u64 who, u32 h) { u32 *r = (u32*)ov_new(at, who, 0, h); if (r && !who) ov_of(r)->pkt = 0; return r; }       /* (without an argument there is no packet) */
void ov_status(u32 *io, u32 st) { OV *o; if (!io) return; o = ov_of(io); ov_lock(); o->in = 0; if (st != 0x103) { if (o->busy) { if (o->o.Internal == 0x103) o->o.Internal = st; ov_out(o); } if (st >> 30 == 3) o->pkt = 0; } LeaveCriticalSection(&ov_cs); }
u32 *ov_find(u64 at) { OV *o; ov_lock(); for (o = ovs; o && !(o->busy && o->at == at); o = o->next) ; LeaveCriticalSection(&ov_cs); return o ? (u32*)&o->o : 0; }
u64 ov_orig(OVERLAPPED *p) { OV *o; u64 a = 0; if (!p) return 0; ov_lock(); for (o = ovs; o; o = o->next) if (&o->o == p) { a = o->who; ov_out(o); o->pkt = 0; break; } LeaveCriticalSection(&ov_cs); return a ? a : g64((u32)p); }
/* keys of completion ports are 64 bits wide: the large ones have a number */
static u64 *pkeys; static u32 npkeys, mpkeys;
u32 pkey(u64 k)
{
    u32 i; if (k < 0x80000000u) return (u32)k; ov_lock(); for (i = 0; i < npkeys; i++) if (pkeys[i] == k) goto out;
    if (npkeys == mpkeys) { u64 *n = xalloc(8 * (mpkeys + 256)); if (!n) { LeaveCriticalSection(&ov_cs); return (u32)k; } if (pkeys) { xcpy(n, pkeys, 8 * npkeys); xfree(pkeys); } pkeys = n; mpkeys += 256; } pkeys[npkeys++] = k;
out: LeaveCriticalSection(&ov_cs); return 0x80000000u | i;
}
static u64 pkey64(u32 k) { u64 r = k; if (!(k >> 31)) return k; ov_lock(); if ((k & 0x7fffffff) < npkeys) r = pkeys[k & 0x7fffffff]; LeaveCriticalSection(&ov_cs); return r; }
SYS(CreateIoCompletionPort)
{
    HANDLE (WINAPI *f)(HANDLE, HANDLE, u32, u32) = k32("CreateIoCompletionPort"), r; u32 h = A32(0); if (!f) { LE(ERROR_CALL_NOT_IMPLEMENTED); RET(0); return; }
    if (h != 0xffffffffu) { ov_lock(); ports = 1; if ((h >> 2) < 65536) port_of[h >> 7] |= 1u << ((h >> 2) & 31); LeaveCriticalSection(&ov_cs); } r = f((HANDLE)h, (HANDLE)A32(1), pkey(ARG(c, 2)), (u32)ARG(c, 3)); if (!r) LE(GetLastError()); RET((u32)r);
}
SYS(PostQueuedCompletionStatus) { BOOL (WINAPI *f)(HANDLE, DWORD, u32, void*) = k32("PostQueuedCompletionStatus"); BOOL r; if (!f) { LE(ERROR_CALL_NOT_IMPLEMENTED); RET(0); return; } r = f((HANDLE)A32(0), (u32)ARG(c, 1), pkey(ARG(c, 2)), PA(void, 3)); if (!r) LE(GetLastError()); RET(r); }
/* Windows without completion ports of its own (NT 3.1; Windows 9x, whose overlapped operations are missing too): the ports are REXSHIM's, and
 * so are the functions which put an operation on them.  The system's own would do the work and nobody would hear of it. */
HMODULE r64_shim(void);
void *r64_io(const char *n, void *own)
{
    static int ours = -1; void *p; if (ours < 0) ours = (r64_ver() >> 31) || !own_proc(GetModuleHandleA("KERNEL32.DLL"), "CreateIoCompletionPort");
    p = ours && r64_shim() ? (void*)GetProcAddress(r64_shim(), n) : 0; return p ? p : own;
}
#define VIA(n) static __typeof__(n) *f; if (!f) f = r64_io(#n, n)
#define IO(call) do { OVERLAPPED *ov; DWORD e; BOOL r; SetLastError(TEB64(thr_cur(), 0x68, u32)); ov = ov_begin(ovarg, A32(0)); r = (call); e = GetLastError(); ov_end(ov, r); LE(e); RET(r); } while (0)
/* the number of bytes: a program may leave it out when it gives an OVERLAPPED; KERNEL32 of NT 3.1 writes a 0 there first, without looking */
static DWORD no_count;
#define CNT(i) (A32(i) ? PA(DWORD, i) : ovarg ? &no_count : 0)
SYS(ReadFile)  { u64 ovarg = ARG(c, 4); VIA(ReadFile); if (dev_rw(c, 0)) return; IO(f((HANDLE)A32(0), PA(void, 1), (u32)ARG(c, 2), CNT(3), ov)); if (r64_trace > 1) trace("ReadFile(%x, %d) = %d", A32(0), (u32)ARG(c, 2), (u32)c->r[RAX]); }
SYS(WriteFile) { u64 ovarg = ARG(c, 4); VIA(WriteFile); if (dev_rw(c, 1)) return; if (r64_trace > 1) trace("WriteFile(%x, %d)", A32(0), (u32)ARG(c, 2)); IO(f((HANDLE)A32(0), PA(void, 1), (u32)ARG(c, 2), CNT(3), ov)); }
SYS(DeviceIoControl) { u64 ovarg = ARG(c, 7); if (mit_fsctl((u32)ARG(c, 1))) { LE(ERROR_ACCESS_DENIED); RET(0); return; } VIA(DeviceIoControl); if (dev_ioctl(c) || pass_ioctl(c)) return; IO(f((HANDLE)A32(0), (u32)ARG(c, 1), PA(void, 2), (u32)ARG(c, 3), PA(void, 4), (u32)ARG(c, 5), CNT(6), ov)); }
SYS(ReadDirectoryChangesW)
{
    u64 ovarg = ARG(c, 6); static BOOL (WINAPI *p)(HANDLE, void*, DWORD, BOOL, DWORD, DWORD*, OVERLAPPED*, void*); if (!p) p = k32("ReadDirectoryChangesW"); if (!p || ARG(c, 7)) { if (p) trace("ReadDirectoryChangesW with a function at its end: refused"); LE(ERROR_CALL_NOT_IMPLEMENTED); RET(0); return; }
    IO(p((HANDLE)A32(0), PA(void, 1), (u32)ARG(c, 2), (u32)ARG(c, 3), (u32)ARG(c, 4), PA(DWORD, 5), ov, 0));
}
SYS(LockFileEx) { u64 ovarg = ARG(c, 5); typedef BOOL (WINAPI *P)(HANDLE, DWORD, DWORD, DWORD, DWORD, OVERLAPPED*); P p = (P)k32("LockFileEx"); if (!p) { u8 *o = PA(u8, 5); BOOL r = LockFile((HANDLE)A32(0), *(u32*)(o + 16), *(u32*)(o + 20), (u32)ARG(c, 3), (u32)ARG(c, 4)); LE(GetLastError()); RET(r); return; } IO(p((HANDLE)A32(0), (u32)ARG(c, 1), 0, (u32)ARG(c, 3), (u32)ARG(c, 4), ov)); }
SYS(UnlockFileEx) { u64 ovarg = ARG(c, 4); u8 *o = PA(u8, 4); BOOL r = UnlockFile((HANDLE)A32(0), *(u32*)(o + 16), *(u32*)(o + 20), (u32)ARG(c, 2), (u32)ARG(c, 3)); (void)ovarg; LE(GetLastError()); RET(r); }
SYS(ConnectNamedPipe) { u64 ovarg = ARG(c, 1); VIA(ConnectNamedPipe); IO(f((HANDLE)A32(0), ov)); }
SYS(GetOverlappedResult)
{
    u64 at = ARG(c, 1); u8 *p = PA(u8, 1); OV *o; BOOL r; DWORD n = 0, e; VIA(GetOverlappedResult);
    ov_lock(); for (o = ovs; o && !(o->busy && o->at == at); o = o->next) ; LeaveCriticalSection(&ov_cs);
    if (!o) { u32 st = *(u32*)p; if (PA(u32, 2)) *PA(u32, 2) = *(u32*)(p + 8); if (st == 0x103) { LE(ERROR_IO_INCOMPLETE); RET(0); } else if ((s32)st < 0) { LE(st == 0xC0000011u ? ERROR_HANDLE_EOF : ERROR_GEN_FAILURE); RET(0); } else RET(1); return; }
    r = f((HANDLE)A32(0), &o->o, &n, (u32)ARG(c, 3)); e = GetLastError(); if (r || e != ERROR_IO_INCOMPLETE) { ov_lock(); if (o->at == at) ov_out(o); LeaveCriticalSection(&ov_cs); }
    if (PA(u32, 2)) *PA(u32, 2) = n; LE(e); RET(r);
}
SYS(GetQueuedCompletionStatus)
{
    typedef BOOL (WINAPI *P)(HANDLE, DWORD*, DWORD*, OVERLAPPED**, DWORD); P p = (P)k32("GetQueuedCompletionStatus"); DWORD key = 0; OVERLAPPED *o = 0; BOOL r;
    if (!p) { LE(ERROR_CALL_NOT_IMPLEMENTED); RET(0); return; }
    r = p((HANDLE)A32(0), PA(DWORD, 1), &key, &o, (u32)ARG(c, 4)); LE(GetLastError()); if (PA(u64, 2)) *PA(u64, 2) = pkey64(key); if (PA(u64, 3)) *PA(u64, 3) = ov_orig(o); RET(r);
}
SYS(WaitForSingleObject) { u32 r = WaitForSingleObject((HANDLE)A32(0), (u32)ARG(c, 1)); if (r == 0xffffffffu) LE(GetLastError()); ov_sweep(); RET(r); }
SYS(WaitForSingleObjectEx) { u32 r = WaitForSingleObjectEx((HANDLE)A32(0), (u32)ARG(c, 1), (u32)ARG(c, 2)); if (r == 0xffffffffu) LE(GetLastError()); ov_sweep(); RET(r); }
static int hlist(CPU *c, int ai, HANDLE *h, u32 n) { u64 *p = PA(u64, ai); u32 i; if (n > 64) { LE(ERROR_INVALID_PARAMETER); RET(0xffffffffu); return 0; } for (i = 0; i < n; i++) h[i] = (HANDLE)h32(p[i]); return 1; }
/* (waiting for all: 0, as x64 Windows says; Windows 2000 names the one that came last) */
SYS(WaitForMultipleObjects) { HANDLE h[64]; u32 n = (u32)ARG(c, 0), r; if (!hlist(c, 1, h, n)) return; r = WaitForMultipleObjects(n, h, (u32)ARG(c, 2), (u32)ARG(c, 3)); if (r == 0xffffffffu) LE(GetLastError()); if (r < n && (u32)ARG(c, 2)) r = 0; ov_sweep(); RET(r); }
SYS(WaitForMultipleObjectsEx) { HANDLE h[64]; u32 n = (u32)ARG(c, 0), r; if (!hlist(c, 1, h, n)) return; r = WaitForMultipleObjectsEx(n, h, (u32)ARG(c, 2), (u32)ARG(c, 3), (u32)ARG(c, 4)); if (r == 0xffffffffu) LE(GetLastError()); if (r < n && (u32)ARG(c, 2)) r = 0; ov_sweep(); RET(r); }
SYS(MsgWaitForMultipleObjects) { HANDLE h[64]; u32 n = (u32)ARG(c, 0), r; typedef DWORD (WINAPI *P)(DWORD, HANDLE*, BOOL, DWORD, DWORD); static P p; if (!p) p = (P)GetProcAddress(LoadLibraryA("USER32.DLL"), "MsgWaitForMultipleObjects"); if (!hlist(c, 1, h, n)) return; r = p(n, h, (u32)ARG(c, 2), (u32)ARG(c, 3), (u32)ARG(c, 4)); if (r == 0xffffffffu) LE(GetLastError()); ov_sweep(); RET(r); }
SYS(MsgWaitForMultipleObjectsEx)
{
    HANDLE h[64]; u32 n = (u32)ARG(c, 0), r, fl = (u32)ARG(c, 4); static BOOL (WINAPI *pk)(void*, HWND, UINT, UINT, UINT); static DWORD (WINAPI *p)(DWORD, HANDLE*, BOOL, DWORD, DWORD); HMODULE u = LoadLibraryA("USER32.DLL"); u8 msg[64];
    if (!p) { p = (void*)GetProcAddress(u, "MsgWaitForMultipleObjects"); pk = (void*)GetProcAddress(u, "PeekMessageA"); }
    if (!hlist(c, 1, h, n)) return;
    if ((fl & 4) && pk(msg, 0, 0, 0, 0)) { RET(n); return; }     /* MWMO_INPUTAVAILABLE */
    r = p(n, h, fl & 1, (u32)ARG(c, 2), (u32)ARG(c, 3)); if (r == 0xffffffffu) LE(GetLastError()); ov_sweep(); RET(r);
}
SYS(Sleep) { Sleep((u32)ARG(c, 0)); ov_sweep(); RET(0); }
SYS(SleepEx) { u32 r = SleepEx((u32)ARG(c, 0), (u32)ARG(c, 1)); ov_sweep(); RET(r); }
SYS(SwitchToThread) { Sleep(0); RET(1); }

/* WaitOnAddress: everything NTDLL64 waits with (locks, condition variables, once) is made of this */
typedef struct WA { struct WA *next; u32 at; HANDLE ev; int woken; } WA;
static WA *was[16]; static CRITICAL_SECTION wa_cs; static int wa_init;
#define WAH(a) (((a) >> 4 ^ (a) >> 9) & 15)
void wa_start(void) { InitializeCriticalSection(&wa_cs); wa_init = 1; }
SYS(RexWait)                                                    /* (address, compare address, size, milliseconds): 0 woken, 258 time */
{
    u32 a = A32(0), n = (u32)ARG(c, 2), ms = (u32)ARG(c, 3), r; WA w, **q; THR *t = thr_cur();
    EnterCriticalSection(&wa_cs);
    if (xcmp((void*)a, PA(void, 1), n)) { LeaveCriticalSection(&wa_cs); RET(0); return; }
    w.at = a; w.ev = t->event; w.woken = 0; w.next = was[WAH(a)]; was[WAH(a)] = &w;
    LeaveCriticalSection(&wa_cs);
    r = WaitForSingleObject(w.ev, ms);
    EnterCriticalSection(&wa_cs);
    if (!w.woken) { for (q = &was[WAH(a)]; *q; q = &(*q)->next) if (*q == &w) { *q = w.next; break; } } else if (r) { WaitForSingleObject(w.ev, 0); r = 0; }
    LeaveCriticalSection(&wa_cs); RET(r);
}
SYS(RexWake)                                                    /* (address, all) */
{
    u32 a = A32(0); int all = (int)ARG(c, 1); WA **q;
    EnterCriticalSection(&wa_cs);
    for (q = &was[WAH(a)]; *q; ) { WA *w = *q; if (w->at == a) { *q = w->next; w->woken = 1; SetEvent(w->ev); if (!all) break; } else q = &w->next; }
    LeaveCriticalSection(&wa_cs); RET(0);
}

/* ---- the rest ---- */
WCHAR *env_block(void)                                          /* a copy on the process's heap */
{
    WCHAR *(WINAPI *w)(void) = k32("GetEnvironmentStringsW"); char *(WINAPI *a)(void), *s; WCHAR *r, *e = 0; u32 n = 0;
    if (w && (e = w()) != 0) { while (e[n] || e[n + 1]) n++; n += 2; r = xalloc(2 * n); if (r) xcpy(r, e, 2 * n); return r; }
    a = k32("GetEnvironmentStringsA"); if (!a) a = k32("GetEnvironmentStrings"); if (!a || !(s = a())) return 0;      /* NT 3.1: the one name, and it is an ANSI block */
    while (s[n] || s[n + 1]) n++; n += 2; r = xalloc(2 * n); if (r) MultiByteToWideChar(CP_ACP, 0, s, n, r, n); return r;
}
SYS(GetEnvironmentStringsW) { RET((u32)env_block()); }
SYS(FreeEnvironmentStringsW) { u32 p = A32(0); RET(p ? HeapFree(GetProcessHeap(), 0, (void*)p) : 1); }
SYS(RexTrace) { trace("%s %I", PA(char, 0), ARG(c, 1)); RET(0); }
static u32 fmsg(CPU *c, int wide)
{
    u32 fl = (u32)ARG(c, 0), a[24], i, n = 0; u64 *v = PA(u64, 6); u64 src = ARG(c, 1);
    if (!ARG(c, 4)) { LE(fl & FORMAT_MESSAGE_ALLOCATE_BUFFER ? ERROR_NOT_ENOUGH_MEMORY : ERROR_INVALID_PARAMETER); return 0; }        /* (as Windows: VLC's Qt asks like that) */
    if (v && !(fl & FORMAT_MESSAGE_IGNORE_INSERTS)) { if (!(fl & FORMAT_MESSAGE_ARGUMENT_ARRAY)) v = (u64*)h32(*v); for (i = 0; i < 24 && !IsBadReadPtr(v + i, 8); i++) { a[i] = h32(v[i]); n = i + 1; } for (; i < 24; i++) a[i] = 0; }
    fl = n ? fl | FORMAT_MESSAGE_ARGUMENT_ARRAY : fl; SetLastError(0);
    { void *s = (void*)(fl & FORMAT_MESSAGE_FROM_HMODULE ? mod_h32(src) : h32(src)); DWORD tmp = 0; void *out = fl & FORMAT_MESSAGE_ALLOCATE_BUFFER ? (void*)&tmp : PA(void, 4); u32 r;
      if ((fl & FORMAT_MESSAGE_FROM_HMODULE) && !src) s = 0;
      r = wide ? FormatMessageW(fl, s, (u32)ARG(c, 2), (u32)ARG(c, 3), out, (u32)ARG(c, 5), n ? (va_list*)a : 0) : FormatMessageA(fl, s, (u32)ARG(c, 2), (u32)ARG(c, 3), out, (u32)ARG(c, 5), n ? (va_list*)a : 0);
      if (fl & FORMAT_MESSAGE_ALLOCATE_BUFFER) *PA(u64, 4) = tmp; if (!r) LE(GetLastError()); return r; }
}
SYS(FormatMessageW) { RET(fmsg(c, 1)); }
SYS(FormatMessageA) { RET(fmsg(c, 0)); }

/* programs started by the program: x64 ones through REX64.EXE again */
int is64(const WCHAR *p)                                 /* its subsystem (3: console), 0: no x64 program */
{
    HANDLE f = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0); u8 h[0x400]; DWORD n = 0; u32 pe;
    if (f == INVALID_HANDLE_VALUE) return 0; ReadFile(f, h, sizeof h, &n, 0); CloseHandle(f); if (n < 0x100 || h[0] != 'M' || h[1] != 'Z') return 0; pe = *(u32*)(h + 0x3C); return pe < 0x3f0 && *(u32*)(h + pe) == 0x4550 && *(u16*)(h + pe + 4) == 0x8664 ? *(u16*)(h + pe + 24 + 68) : 0;
}
/* a 32-bit program started by the program: its environment says x86, as Windows has it (r64_start says AMD64 for this one).  0: nothing to change */
WCHAR *env_x86(const WCHAR *given)
{
    static const WCHAR k[] = L"PROCESSOR_ARCHITECTURE=AMD64"; WCHAR *b, *p; u32 n = 0, i;
    if (r64_ver() & 0x80000000u) return 0;
    if (given) { while (given[n] || given[n + 1]) n++; n += 2; b = xalloc(2 * n); if (!b) return 0; xcpy(b, given, 2 * n); } else { b = env_block(); if (!b) return 0; while (b[n] || b[n + 1]) n++; n += 2; }
    for (p = b; *p; p += wlen(p) + 1) { for (i = 0; k[i] && (p[i] == k[i] || (p[i] ^ 32) == k[i]); i++) ; if (!k[i] && !p[i]) { xcpy(p + 23, L"x86", 6); xcpy(p + 26, p + 28, 2 * (n - (u32)(p + 28 - b))); return b; } }
    xfree(b); return 0;
}
/* (CreateProcess: r64sbx.c) */
SYS(IsProcessorFeaturePresent) { static const u8 yes[] = { 2, 3, 6, 8, 10, 12, 13, 14, 23, 36, 37, 38 }; u32 f = (u32)ARG(c, 0), i; for (i = 0; i < sizeof yes; i++) if (yes[i] == f) { RET(1); return; } RET(0); }
SYS(GetTickCount64)
{
    static u32 last, hi; u32 t; typedef u64 (WINAPI *P)(void); static P p; static int init; if (!init) { p = (P)k32("GetTickCount64"); init = 1; } if (p) { RET(p()); return; }
    EnterCriticalSection(&r64_cs); t = GetTickCount(); if (t < last) hi++; last = t; { u64 r = (u64)hi << 32 | t; LeaveCriticalSection(&r64_cs); RET(r); }
}

/* ---- NTDLL ---- */
SYS(NtQueryInformationFile)
{
    LONG (WINAPI *p)(HANDLE, void*, void*, u32, u32) = (void*)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQueryInformationFile"); u32 io[2] = { 0, 0 }; u64 *o = PA(u64, 1); LONG r;
    r = p((HANDLE)A32(0), io, PA(void, 2), (u32)ARG(c, 3), (u32)ARG(c, 4)); if (o) { *(u32*)o = io[0]; o[1] = io[1]; } RETS(r);
}
/* Code page 1252 got the euro, Z and z with a hook (80h, 8Eh, 9Eh) with Windows 98 and 2000.  Older tables have control codes there; x64 programs
   are of later days: the three are put in place */
static const struct { u8 c; u16 w; } late1252[] = { { 0x80, 0x20AC }, { 0x8E, 0x17D }, { 0x9E, 0x17E } };
static int old1252(u32 cp) { static int t; if (!t) { WCHAR w = 0; t = MultiByteToWideChar(1252, 0, "\x80", 1, &w, 1) == 1 && w == 0x80 ? 2 : 1; } return t == 2 && (cp == 1252 || ((cp == 0 || cp == 3) && GetACP() == 1252)); }
SYS(RexMultiByteToWideChar)
{
    int r, i, k; char *s = PA(char, 2); WCHAR *d = PA(WCHAR, 4); SetLastError(TEB64(thr_cur(), 0x68, u32)); r = MultiByteToWideChar((u32)ARG(c, 0), (u32)ARG(c, 1), s, (int)ARG(c, 3), d, (int)ARG(c, 5)); LE(GetLastError());
    if (r > 0 && (int)ARG(c, 5) && old1252((u32)ARG(c, 0))) for (i = 0; i < r; i++) for (k = 0; k < 3; k++) if ((u8)s[i] == late1252[k].c && d[i] == late1252[k].c) d[i] = late1252[k].w;       /* (one byte, one character) */
    RETS(r);
}
SYS(RexWideCharToMultiByte)
{
    int r, i, k, n = (int)ARG(c, 3); WCHAR *s = PA(WCHAR, 2), *t = 0; SetLastError(TEB64(thr_cur(), 0x68, u32));
    if (s && n && old1252((u32)ARG(c, 0))) { if (n < 0) n = wlen(s) + 1; for (i = 0; i < n; i++) for (k = 0; k < 3; k++) if (s[i] == late1252[k].w) { if (!t) { if (!(t = xalloc(2 * n))) break; xcpy(t, s, 2 * n); } t[i] = late1252[k].c; } }
    r = WideCharToMultiByte((u32)ARG(c, 0), (u32)ARG(c, 1), t ? t : s, n, PA(char, 4), (int)ARG(c, 5), PA(char, 6), PA(BOOL, 7)); LE(GetLastError()); if (t) xfree(t); RETS(r);
}
/* what a token says: pointers inside the answer, so the layouts differ */
SYS(GetTokenInformation)
{
    typedef BOOL (WINAPI *P)(HANDLE, u32, void*, DWORD, DWORD*); P f = (P)GetProcAddress(LoadLibraryA("ADVAPI32.DLL"), "GetTokenInformation"); u32 cl = (u32)ARG(c, 1), have = (u32)ARG(c, 3), n = 0, h32_, h64, k = 0, i, stp = 0; u8 *b, *o = PA(u8, 2); DWORD x; BOOL r;
    if (!f) { LE(ERROR_CALL_NOT_IMPLEMENTED); RET(0); return; }
    if (cl == 25) { u8 *q = o; if (PA(DWORD, 4)) *PA(DWORD, 4) = 28; if (have < 28 || !q) { LE(ERROR_INSUFFICIENT_BUFFER); RET(0); return; } xset(q, 0, 28); *(u64*)q = (u32)q + 16; *(u32*)(q + 8) = 0x60; q[16] = q[17] = 1; q[23] = 16; *(u32*)(q + 24) = il_token((HANDLE)A32(0)); RET(1); return; }      /* the level (r64il.c) */
    if (cl == 28) {                                              /* the logon's own SID (Vista): among the groups it is the one with this mark */
        u32 *g = xalloc(0x8000), i, l; u8 *q = o, *sid = 0; DWORD z; if (!g || !f((HANDLE)A32(0), 2, g, 0x8000, &z)) { LE(GetLastError()); if (g) xfree(g); RET(0); return; } for (i = 0; i < g[0]; i++) if ((g[2 + 2 * i] & 0xC0000000u) == 0xC0000000u) { sid = (u8*)g[1 + 2 * i]; break; }
        if (!sid) { xfree(g); LE(1168 /* ERROR_NOT_FOUND */); RET(0); return; } l = 8 + 4 * sid[1]; if (PA(DWORD, 4)) *PA(DWORD, 4) = 24 + l; if (have < 24 + l || !q) { xfree(g); LE(ERROR_INSUFFICIENT_BUFFER); RET(0); return; }
        xset(q, 0, 24); *(u32*)q = 1; *(u64*)(q + 8) = (u32)q + 24; *(u32*)(q + 16) = g[2 + 2 * i]; xcpy(q + 24, sid, l); xfree(g); RET(1); return; }
    if (cl != 1 && cl != 2 && cl != 4 && cl != 5 && cl != 6 && cl != 11) { SetLastError(0); r = f((HANDLE)A32(0), cl, o, have, PA(DWORD, 4)); LE(GetLastError()); RET(r); return; }
    f((HANDLE)A32(0), cl, 0, 0, (DWORD*)&n); if (!n) { LE(GetLastError()); RET(0); return; } b = xalloc(n + 16); if (!f((HANDLE)A32(0), cl, b, n, &x)) { LE(GetLastError()); xfree(b); RET(0); return; }
    if (cl == 2 || cl == 11) { k = *(u32*)b; stp = 4; h32_ = 4 + 8 * k; h64 = 8 + 16 * k; } else if (cl == 1) { k = 1; h32_ = 8; h64 = 16; } else { h32_ = 4; h64 = 8; }
    if (h32_ > n) h32_ = n; if (PA(DWORD, 4)) *PA(DWORD, 4) = h64 + n - h32_; if (have < h64 + n - h32_) { xfree(b); LE(ERROR_INSUFFICIENT_BUFFER); RET(0); return; }
    xset(o, 0, h64); xcpy(o + h64, b + h32_, n - h32_);
#define MV(p) ((p) ? (u32)(o + h64) + ((p) - (u32)b - h32_) : 0)
    if (stp) *(u32*)o = k; if (cl == 1 || stp) for (i = 0; i < k; i++) { *(u64*)(o + 2 * stp + 16 * i) = MV(*(u32*)(b + stp + 8 * i)); *(u32*)(o + 2 * stp + 16 * i + 8) = *(u32*)(b + stp + 8 * i + 4); } else *(u64*)o = MV(*(u32*)b);
    xfree(b); LE(0); RET(1);
}
/* the modules of a process: of our own, the x64 ones */
static void *psapi(const char *n) { char k[60]; void *p = (void*)GetProcAddress(LoadLibraryA("PSAPI.DLL"), n); if (!p) { fmt(k, 60, "K32%s", n); p = k32(k); } return p; }
static u32 pid_of(u32 h) { DWORD (WINAPI *f)(HANDLE) = k32("GetProcessId"); return f ? f((HANDLE)h) : 0; }
static void enum_mods(CPU *c)
{
    u32 h = A32(0), have = (u32)ARG(c, 2) / 8, n = 0, i; u64 *o = PA(u64, 1); MOD *m; DWORD x; HMODULE t[512]; BOOL (WINAPI *f)(HANDLE, HMODULE*, DWORD, DWORD*);
    if (h == 0xffffffffu || pid_of(h) == GetCurrentProcessId()) { EnterCriticalSection(&r64_cs); if (r64_main) { if (n < have) o[n] = r64_main->base; n++; } for (m = r64_mods; m; m = m->next) if (m != r64_main) { if (n < have) o[n] = m->base; n++; } LeaveCriticalSection(&r64_cs); if (PA(DWORD, 3)) *PA(DWORD, 3) = 8 * n; RET(1); return; }
    f = psapi("EnumProcessModules"); if (!f) { LE(ERROR_CALL_NOT_IMPLEMENTED); RET(0); return; } if (!f((HANDLE)h, t, sizeof t, &x)) { LE(GetLastError()); RET(0); return; } n = x / 4; for (i = 0; i < n && i < have && i < 512; i++) o[i] = (u32)t[i]; if (PA(DWORD, 3)) *PA(DWORD, 3) = 8 * n; RET(1);
}
SYS(K32EnumProcessModules) { enum_mods(c); }
SYS(K32EnumProcessModulesEx) { enum_mods(c); }
SYS(EnumProcessModules) { enum_mods(c); }
SYS(EnumProcessModulesEx) { enum_mods(c); }
static void mod_info(CPU *c)
{
    u64 b = ARG(c, 1); u8 *o = PA(u8, 2); MOD *m; u32 t[3]; BOOL (WINAPI *f)(HANDLE, HMODULE, void*, DWORD); if ((u32)ARG(c, 3) < 24) { LE(ERROR_INSUFFICIENT_BUFFER); RET(0); return; }
    if (A32(0) == 0xffffffffu) { for (m = r64_mods; m && m->base != b; m = m->next) ; if (!m) { LE(ERROR_INVALID_HANDLE); RET(0); return; } *(u64*)o = m->base; *(u64*)(o + 8) = m->size; *(u64*)(o + 16) = m->entry; RET(1); return; }
    f = psapi("GetModuleInformation"); if (!f || !f((HANDLE)A32(0), (HMODULE)h32(b), t, 12)) { LE(f ? GetLastError() : ERROR_CALL_NOT_IMPLEMENTED); RET(0); return; } *(u64*)o = t[0]; *(u64*)(o + 8) = t[1]; *(u64*)(o + 16) = t[2]; RET(1);
}
SYS(K32GetModuleInformation) { mod_info(c); }
SYS(GetModuleInformation) { mod_info(c); }
#define VT_BSTR 8
/* OLEAUT32's conversions for the variants of x64 programs (dll/oleaut32.c): numbers, dates, strings */
SYS(RexVarChange)
{
    typedef HRESULT (WINAPI *CH)(void*, void*, u32, u16, u16); typedef u16 *(WINAPI *AL)(const void*, u32); typedef u32 (WINAPI *LN)(void*); typedef void (WINAPI *FR)(void*); static HMODULE l; CH ch; AL al; LN ln; FR fr;
    u32 in[4], out[4], how = (u32)ARG(c, 2), lc = (u32)(ARG(c, 2) >> 32), *st = PA(u32, 3), n; u8 *s = PA(u8, 1), *d = PA(u8, 0); u16 t = (u16)how, v = *(u16*)s; HRESULT r;
    if (!l) { UINT m = SetErrorMode(1); l = LoadLibraryA("OLEAUT32.DLL"); SetErrorMode(m); } ch = (CH)GetProcAddress(l, "VariantChangeTypeEx"); al = (AL)GetProcAddress(l, "SysAllocStringByteLen"); ln = (LN)GetProcAddress(l, "SysStringByteLen"); fr = (FR)GetProcAddress(l, "SysFreeString");
    if (!l || !ch || !al || !ln || !fr) { RETS(0x80020005); return; } xcpy(in, s, 16); if (v == VT_BSTR) in[2] = (u32)al((void*)st[2], st[0]); xset(out, 0, 16); r = ch(out, in, lc, (u16)(how >> 16), t); if (v == VT_BSTR) fr((void*)in[2]);
    xset(d, 0, 24); if (r >= 0) { if (t == VT_BSTR) { n = out[2] ? ln((void*)out[2]) : 0; if (n > 2000) r = 0x8002000A; else { st[1] = n; xcpy(st + 4, (void*)out[2], n); } fr((void*)out[2]); } else xcpy(d, out, 16); } RETS(r);
}

/* sizes of memory: { cb, faults, 8 sizes [, private] } */

static void pmem(CPU *c)
{
    u32 b[11], n = (u32)ARG(c, 2), i, k = n >= 80 ? 9 : 8; u8 *o = PA(u8, 1); static BOOL (WINAPI *f)(HANDLE, void*, u32); BOOL r; if (n < 72) { LE(ERROR_INSUFFICIENT_BUFFER); RET(0); return; }
    if (!f) { UINT m = SetErrorMode(1); HMODULE h = LoadLibraryA("PSAPI.DLL"); SetErrorMode(m); f = h ? (void*)GetProcAddress(h, "GetProcessMemoryInfo") : 0; if (!f && r64_shim()) f = (void*)GetProcAddress(r64_shim(), "GetProcessMemoryInfo"); } if (!f) { LE(ERROR_CALL_NOT_IMPLEMENTED); RET(0); return; }
    xset(b, 0, sizeof b); b[0] = 8 + 4 * k; r = f((HANDLE)A32(0), b, b[0]); if (!r && k == 9) { b[0] = 40; r = f((HANDLE)A32(0), b, 40); b[10] = b[8]; } if (!r) { LE(GetLastError()); RET(0); return; }        /* (2000 has no private size: what it has of the pagefile) */
    *(u32*)o = 8 + 8 * k; *(u32*)(o + 4) = b[1]; for (i = 0; i < k; i++) *(u64*)(o + 8 + 8 * i) = b[2 + i]; RET(1);
}
/* the pages a process has in memory: { how many, page | bits ... }, 32-bit numbers in 32-bit Windows, 64-bit ones here; the bits have the same places */
static u32 *wset(HANDLE h, u32 *n)
{
    BOOL (WINAPI *f)(HANDLE, void*, DWORD) = psapi("QueryWorkingSet"); u32 cap = 0x20000, *b; if (!f) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return 0; }
    for (;;) { if (!(b = xalloc(cap))) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return 0; } if (f(h, b, cap)) { *n = b[0]; return b; } if (GetLastError() != ERROR_BAD_LENGTH || cap >= 0x1000000) { DWORD e = GetLastError(); xfree(b); SetLastError(e); return 0; } cap *= 2; xfree(b); }
}
static void qws(CPU *c)
{
    u32 n, i, *b = wset((HANDLE)A32(0), &n), z = (u32)ARG(c, 2); u64 *d = PA(u64, 1); if (!b) { LE(GetLastError()); RET(0); return; } if (!d || z < 8) { xfree(b); LE(ERROR_BAD_LENGTH); RET(0); return; }
    d[0] = n; if ((u64)n * 8 + 8 > z) { xfree(b); LE(ERROR_BAD_LENGTH); RET(0); return; } for (i = 0; i < n; i++) d[1 + i] = b[1 + i]; xfree(b); RET(1);
}
SYS(QueryWorkingSet) { qws(c); }
SYS(K32QueryWorkingSet) { qws(c); }
/* the same for addresses that are named: { address, bits }.  Bit 0: in memory; 1-3 how many share it; 4-14 its protection; 15 shared */
static void qwx(CPU *c)
{
    u32 n, i, k, z = (u32)ARG(c, 2) / 16, *b; u64 *d = PA(u64, 1); if (!d || !z) { LE(ERROR_BAD_LENGTH); RET(0); return; } if (!(b = wset((HANDLE)A32(0), &n))) { LE(GetLastError()); RET(0); return; }
    for (i = 0; i < z; i++) { u32 pg = h32(d[2 * i]) >> 12; d[2 * i + 1] = 0; if (d[2 * i] >> 32 && h32(d[2 * i]) == (u32)d[2 * i]) continue; for (k = 1; k <= n; k++) if (b[k] >> 12 == pg) { static const u16 pr[8] = { 0, 2, 0x10, 0x20, 4, 8, 0x40, 0x80 }; d[2 * i + 1] = 1 | (b[k] >> 5 & 7) << 1 | (u32)pr[b[k] & 7] << 4 | (b[k] >> 8 & 1) << 15; break; } }
    xfree(b); RET(1);
}
SYS(QueryWorkingSetEx) { qwx(c); }
SYS(K32QueryWorkingSetEx) { qwx(c); }
SYS(K32GetProcessMemoryInfo) { pmem(c); }
SYS(GetProcessMemoryInfo) { pmem(c); }
SYS(WaitCommEvent) { u64 ovarg = ARG(c, 2); IO(WaitCommEvent((HANDLE)A32(0), PA(DWORD, 1), ov)); }
SYS(CancelIoEx)
{
    BOOL (WINAPI *f)(HANDLE, void*) = k32("CancelIoEx"); void *o = 0; BOOL r; if (ARG(c, 1) && !(o = ov_find(ARG(c, 1)))) { LE(ERROR_NOT_FOUND); RET(0); return; }
    if (!f) { BOOL (WINAPI *g)(HANDLE) = k32("CancelIo"); if (!g) { LE(ERROR_CALL_NOT_IMPLEMENTED); RET(0); return; } r = g((HANDLE)A32(0)); } else r = f((HANDLE)A32(0), o); if (!r) LE(GetLastError()); RET(r);       /* (CancelIo: what this thread has begun) */
}
/* entries of an access list: { rights, mode, inheritance, { next, multiple, form, type, name } } */
static void aclset(CPU *c, int w)
{
    u32 n = (u32)ARG(c, 0), i, r; u8 *s = PA(u8, 1), *b; void *out = 0; DWORD (WINAPI *f)(u32, void*, void*, void**) = (void*)GetProcAddress(LoadLibraryA("ADVAPI32.DLL"), w ? "SetEntriesInAclW" : "SetEntriesInAclA"); if (!f) { RET(ERROR_CALL_NOT_IMPLEMENTED); return; }
    if (n > 4096 || !(b = xalloc(32 * n + 32))) { RET(ERROR_NOT_ENOUGH_MEMORY); return; } for (i = 0; i < n; i++) { if (*(u32*)(s + 48 * i + 28) > 2) { trace("SetEntriesInAcl: names of objects are refused"); xfree(b); RET(ERROR_NOT_SUPPORTED); return; } str_to32("dddpdddp", s + 48 * i, b + 32 * i); }
    r = f(n, n ? b : 0, PA(void, 2), &out); if (!r && ARG(c, 3)) *PA(u64, 3) = (u32)out; xfree(b); RET(r);
}
SYS(SetEntriesInAclA) { aclset(c, 0); }
SYS(SetEntriesInAclW) { aclset(c, 1); }
/* { type, start, error, program, group, tag, dependencies, account, name } and the texts behind it */
static void svcconf(CPU *c, int w)
{
    u32 n = (u32)ARG(c, 2), need = 0, i, end = 64; u8 *b = xalloc(8192), *o = PA(u8, 1); BOOL r = b ? (w ? QueryServiceConfigW((SC_HANDLE)A32(0), (void*)b, 8192, &need) : QueryServiceConfigA((SC_HANDLE)A32(0), (void*)b, 8192, &need)) : 0; static const u8 at[6][2] = { { 12, 16 }, { 16, 24 }, { 24, 40 }, { 28, 48 }, { 32, 56 }, { 0, 0 } }; if (!r) { LE(GetLastError()); if (b) xfree(b); RET(0); return; }
    for (i = 0; i < 5; i++) { u32 p = *(u32*)(b + at[i][0]), l = 0; if (p) { if (i == 2) while (w ? *(WCHAR*)(p + l) || *(WCHAR*)(p + l + 2) : *(char*)(p + l) || *(char*)(p + l + 1)) l += w ? 2 : 1; else l = w ? 2 * wlen((WCHAR*)p) : xlen((char*)p); l += w ? (i == 2 ? 4 : 2) : i == 2 ? 2 : 1; } end += (l + 1) & ~1u; }
    if (PA(u32, 3)) *PA(u32, 3) = end; if (n < end || !o) { xfree(b); LE(ERROR_INSUFFICIENT_BUFFER); RET(0); return; } xset(o, 0, 64); *(u32*)o = *(u32*)b; *(u32*)(o + 4) = *(u32*)(b + 4); *(u32*)(o + 8) = *(u32*)(b + 8); *(u32*)(o + 32) = *(u32*)(b + 20); end = 64;
    for (i = 0; i < 5; i++) { u32 p = *(u32*)(b + at[i][0]), l; if (!p) continue; if (i == 2) { l = 0; while (w ? *(WCHAR*)(p + l) || *(WCHAR*)(p + l + 2) : *(char*)(p + l) || *(char*)(p + l + 1)) l += w ? 2 : 1; l += w ? 4 : 2; } else l = w ? 2 * wlen((WCHAR*)p) + 2 : xlen((char*)p) + 1; xcpy(o + end, (void*)p, l); *(u64*)(o + at[i][1]) = ARG(c, 1) + end; end += (l + 1) & ~1u; }
    xfree(b); RET(1);
}
SYS(QueryServiceConfigA) { svcconf(c, 0); }
SYS(QueryServiceConfigW) { svcconf(c, 1); }
SYS(GetKeyboardLayoutList) { HKL h[64]; int n = (int)ARG(c, 0), r, i; u64 *o = PA(u64, 1); static int (WINAPI *p)(int, HKL*); if (!p) p = own_proc(GetModuleHandleA("USER32.DLL"), "GetKeyboardLayoutList"); if (n > 64) n = 64; r = p ? p(o ? n : 0, h) : 0; if (o && n) for (i = 0; i < r; i++) o[i] = g64s((u32)h[i]); RET(r); }
SYS(timeSetEvent)                                               /* (delay, exactness, function or event, its number, kind) */
{
    static u32 (WINAPI *f)(u32, u32, u32, u32, u32); u32 k = (u32)ARG(c, 4); if (!f) f = (void*)GetProcAddress(LoadLibraryA("WINMM.DLL"), "timeSetEvent"); if (!f) { RET(0); return; }
    RET(f((u32)ARG(c, 0), (u32)ARG(c, 1), k & 0x30 ? A32(2) : cb_make(ARG(c, 2), 5), A32(3), k));
}

/* A view of an x64 program file as an image (SEC_IMAGE; Notepad++ looks at its plug-ins so): the kernels before Windows XP refuse the file, 2000 with error 193 too.
   A section of its own then, with the parts of the file where the header puts them */
static HANDLE image64(HANDLE f)
{
    u8 hd[0x1000], *o, *s, *d; u32 pe, n, i, size, hs, at = SetFilePointer(f, 0, 0, FILE_CURRENT); DWORD k = 0; HANDLE m = 0; int ok; xset(hd, 0, sizeof hd); SetFilePointer(f, 0, 0, FILE_BEGIN);
    ok = ReadFile(f, hd, sizeof hd, &k, 0) && k >= 0x200 && *(u16*)hd == 0x5A4D && (pe = *(u32*)(hd + 0x3C)) <= 0xC00 && *(u32*)(hd + pe) == 0x4550 && *(u16*)(hd + pe + 4) == 0x8664;
    if (ok) {
        o = hd + pe + 24; size = *(u32*)(o + 56); hs = *(u32*)(o + 60); n = *(u16*)(hd + pe + 6); s = o + *(u16*)(hd + pe + 20);
        if (size && size < 0x40000000 && hs <= size && (u32)(s - hd) + 40 * n <= sizeof hd && (m = CreateFileMappingA(INVALID_HANDLE_VALUE, 0, PAGE_READWRITE, 0, size, 0)) != 0) {
            d = MapViewOfFile(m, FILE_MAP_WRITE, 0, 0, 0); ok = d != 0; if (d) { SetFilePointer(f, 0, 0, FILE_BEGIN); ok = ReadFile(f, d, hs, &k, 0) && k == hs;
                for (i = 0; ok && i < n; i++, s += 40) { u32 v = *(u32*)(s + 8), r = *(u32*)(s + 16), va = *(u32*)(s + 12), fo = *(u32*)(s + 20); if (!v) v = r; if (va >= size || v > size - va) { ok = 0; break; } if (r > v) r = v; if (r && fo) { SetFilePointer(f, fo, 0, FILE_BEGIN); ok = ReadFile(f, d + va, r, &k, 0) && k == r; } }
                UnmapViewOfFile(d); }
            if (!ok) { CloseHandle(m); m = 0; } } }
    SetFilePointer(f, at, 0, FILE_BEGIN); return m;
}
static void mapping(CPU *c, API *a)
{
    u32 pr = (u32)ARG(c, 2); HANDLE f = (HANDLE)A32(0), h; if (!a->dll) { int i; for (i = 0; r64_dlls[i]; i++) if (!xicmp(r64_dlls[i], "KERNEL32.DLL")) break; a->dll = i; }
    generic(c, a); if (c->r[RAX] || !(pr & 0x1000000) || TEB64(thr_cur(), 0x68, u32) != ERROR_BAD_EXE_FORMAT || f == INVALID_HANDLE_VALUE) return;
    if ((h = image64(f)) != 0) { trace("CreateFileMapping: an x64 image, by its parts"); LE(0); RET((u32)h); }
}
SYS(CreateFileMappingA) { static API a = { "CreateFileMappingA", "l{<SA}lllp" }; mapping(c, &a); }
SYS(CreateFileMappingW) { static API a = { "CreateFileMappingW", "l{<SA}lllp" }; mapping(c, &a); }
