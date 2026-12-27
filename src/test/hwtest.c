/*
 * hwtest.c - RetroExtender guest probe: the heaps of a process and what is in them (batch 67)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *     HWTEST.EXE OUT [REXSHIM.DLL]
 */
#include "rxt.h"
#define F(ret, name, args) typedef ret (WINAPI *P##name) args; static P##name p##name
#define G(name) p##name = (P##name)t_fn(#name)
#define ERR() SetLastError(0xDEADBEEF)
#define LE() GetLastError()
typedef struct { PVOID data; DWORD cb; BYTE over, region; WORD flags; union { struct { HANDLE mem; DWORD res[3]; } b; struct { DWORD com, uncom; PVOID first, last; } r; } u; } PHE;
typedef struct { DWORD cb, alloc, com, res, max; } HS;
F(DWORD, GetProcessHeaps, (DWORD, PHANDLE)); F(BOOL, HeapWalk, (HANDLE, PHE *)); F(BOOL, HeapSummary, (HANDLE, DWORD, HS *));
int main(int argc, char **argv)
{
    HANDLE h, v[64]; DWORD n, i, sum, frees, gaps, regs, hit, before; PVOID p[5]; static const DWORD sz[5] = { 100, 5000, 1, 40000, 333 }; PHE e; HS s; BOOL ok; MEMORY_BASIC_INFORMATION m; int in;
    if (t_begin(argc, argv)) return 2;
    G(GetProcessHeaps); G(HeapWalk); G(HeapSummary); if (t_missing) return t_end("HWTEST");
    before = pGetProcessHeaps(64, v); for (i = 0; i < before && v[i] != GetProcessHeap(); i++) ; OK2(before && i < before, "the process's own is on the list of %lu", before);
    h = HeapCreate(0, 0, 0); n = pGetProcessHeaps(64, v); for (i = 0; i < n && v[i] != h; i++) ; OK3(n == before + 1 && i < n, "one more: %lu, at %lu", n, i); n = pGetProcessHeaps(0, NULL); OK2(n == before + 1, "how many: %lu", n);
    for (i = 0; i < 5; i++) p[i] = HeapAlloc(h, 0, sz[i]); HeapFree(h, 0, p[1]);
    memset(&e, 0, sizeof e); sum = frees = gaps = regs = hit = 0; in = 1;
    for (n = 0; n < 1000; n++) {
        ERR(); ok = pHeapWalk(h, &e); if (!ok) break;
        if (e.flags & 1) { regs++; OK4(e.u.r.com && e.u.r.first > e.data && e.u.r.last > e.u.r.first, "a region: %lx %p %p", e.u.r.com, e.u.r.first, e.u.r.last); continue; }
        if (e.flags & 2) { gaps++; VirtualQuery(e.data, &m, sizeof m); OK4(m.State == MEM_RESERVE && m.RegionSize == e.cb, "reserved only: %lx %lx of %lx", m.State, m.RegionSize, e.cb); continue; }
        if (e.flags & 4) { sum += e.cb; for (i = 0; i < 5; i++) if (e.data == p[i]) { hit |= 1u << i; OK4(e.cb == sz[i], "block %lu: %lu of %lu bytes", i, e.cb, sz[i]); } } else frees++;
        if (IsBadReadPtr(e.data, e.cb)) in = 0;
    }
    OK2(LE() == ERROR_NO_MORE_ITEMS, "the end: %lu", LE()); OK3(hit == 0x1D, "the four blocks: %lx of %lu entries", hit, n); OK3(regs == 1 && frees >= 1, "one region, free ones: %lu, %lu", regs, frees); OK1(in, "all of it can be read"); t_say("%lu entries, %lu bytes in use, %lu free blocks, %lu gaps", n, sum, frees, gaps);
    memset(&s, 0, sizeof s); s.cb = sizeof s; ERR(); ok = pHeapSummary(h, 0, &s); OK4(ok && s.alloc == sum && s.com >= sum, "in short: %lu, %lu in use, %lu committed", LE(), s.alloc, s.com);
    memset(&e, 0, sizeof e); ERR(); ok = pHeapWalk((HANDLE)0x10000, &e); OK3(!ok && LE() == ERROR_INVALID_HANDLE, "no heap: %d, %lu", ok, LE());
    HeapDestroy(h); n = pGetProcessHeaps(64, v); for (i = 0; i < n && v[i] != h; i++) ; OK3(n == before && i == n, "gone again: %lu, %lu", n, i);
    return t_end("HWTEST");
}
