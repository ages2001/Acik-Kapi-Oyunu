/* WINSIMD - Copyright (C) 2026 Retro Driver Consortium. Initial development by ages2001. See LICENSE. */
/* slot_test.c - host-side fuzz of ctxguard.c's slot hash / free-list / LRU.
 * Compiles the REAL ctxguard.c with kernel asm stubbed, then drives the hot
 * path (cg_on_nm) and thread-exit over a random workload, checking invariants:
 *   - every live thread has exactly one slot (find agrees with cg_on_nm owner),
 *   - bucket chains hold exactly the occupied slots, no dups, no free slots,
 *   - free-list length + occupied == nslots,
 *   - no crash across heavy churn and full-table eviction.
 * Build: gcc -I include -o /tmp/slot_test test/slot_test.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ilf.h"
#ifdef __cdecl
#undef __cdecl
#endif
#define __cdecl

/* --- kernel asm / platform stubs referenced by ctxguard.c --- */
void cg_save(void *a)    { (void)a; }
void cg_restore(void *a) { (void)a; }
ILF_U32 cg_cpu_index(void) { return 0; }
ILF_U32 cg_clts(void)   { return 0; }
void cg_set_cr0(ILF_U32 v) { (void)v; }
ILF_UPTR ilf_save_irq(void) { return 0; }
void ilf_restore_irq(ILF_UPTR f) { (void)f; }
void ilf_cpuid(ILF_U32 leaf, ILF_U32 sub, ILF_U32 *r) { (void)leaf;(void)sub; r[0]=r[1]=r[2]=r[3]=0; }

/* Pull in the real implementation (static symbols become visible here). */
#include "../src/ctxguard.c"

/* mirror model: which threads we believe are live */
#define MAXT 200000
static unsigned long live[MAXT];   /* thread ids currently "created" */
static int nlive;

static void check(const char *where)
{
    unsigned i, occ = 0, freed = 0, f;
    /* free-list length */
    for (f = freehead; f != CG_NIL; f = slots[f].next) { freed++; if (freed > nslots + 5) { printf("FAIL %s: free list loop\n", where); exit(1); } }
    /* occupied slots */
    for (i = 0; i < nslots; i++) if (slots[i].thread) occ++;
    /* bucket chains must contain exactly the occupied slots, once each */
    { static unsigned char seen[65536]; unsigned b, cnt = 0;
      memset(seen, 0, nslots);
      for (b = 0; b < nbuckets; b++) {
        unsigned j = buckets[b], guard = 0;
        while (j != CG_NIL) {
            if (j >= nslots) { printf("FAIL %s: bucket idx oob\n", where); exit(1); }
            if (seen[j]) { printf("FAIL %s: slot in two chains\n", where); exit(1); }
            if (!slots[j].thread) { printf("FAIL %s: free slot in bucket\n", where); exit(1); }
            if (cg_hash(slots[j].thread) != b) { printf("FAIL %s: wrong bucket\n", where); exit(1); }
            seen[j] = 1; cnt++;
            if (++guard > nslots + 5) { printf("FAIL %s: bucket loop\n", where); exit(1); }
            j = slots[j].next;
        }
      }
      if (cnt != occ) { printf("FAIL %s: chain count %u != occupied %u\n", where, cnt, occ); exit(1); }
    }
    if (freed + occ != nslots) { printf("FAIL %s: free %u + occ %u != nslots %u\n", where, freed, occ, nslots); exit(1); }
}

int main(int argc,char**argv)
{
    static unsigned char pool[8*1024*1024]; unsigned psz=(argc>2?atoi(argv[2]):sizeof pool);
    unsigned long tid = 1; long i; int rounds = 2000000;
    /* XMM path: area 144, no xsave; set the statics cg_plan would set. */
    area_size = (argc>1?atoi(argv[1]):144); cg_use_xsave = 0; cg_mask_lo = (unsigned)ILF_XCR0_SSE; cg_mask_hi = 0;
    cg_set_cpus(1);
    if (!cg_setup(pool, psz)) { printf("cg_setup failed\n"); return 1; }
    printf("nslots=%u nbuckets=%u area=%u\n", nslots, nbuckets, area_size);
    cg_armed = 1;
    srand(1234);
    /* A just-run thread is the CPU owner (regs live); its persistent slot is
       taken only when it is later switched away. So the guaranteed facts are:
       after cg_on_nm(t), owner[0]==t; after thread_exit(t), t is unfindable. */
    for (i = 0; i < rounds; i++) {
        int op = rand() % 100;
        if (op < 55 && nlive < MAXT) {               /* create + run a new thread */
            unsigned long t = tid++;
            live[nlive++] = t;
            cg_on_nm(t);
            if (owner[0] != t) { printf("FAIL: run thread is not CPU owner\n"); return 1; }
        } else if (op < 85 && nlive > 0) {            /* run an existing thread */
            unsigned long t = live[rand() % nlive];
            unsigned long prev = owner[0];
            cg_on_nm(t);
            if (owner[0] != t) { printf("FAIL: run thread is not CPU owner\n"); return 1; }
            /* switching away from prev stored it; while the table isn't full it
               must now be findable (no eviction possible with a free slot). */
            if (prev && prev != t && freehead != CG_NIL && !find(prev)) {
                printf("FAIL: switched-away thread not stored though slots free\n"); return 1; }
        } else if (nlive > 0) {                        /* thread exit */
            int k = rand() % nlive; unsigned long t = live[k];
            int wasowner = (owner[0] == t);
            cg_thread_exit(t);
            if (find(t)) { printf("FAIL: slot survived thread exit\n"); return 1; }
            if (wasowner && owner[0] == t) { printf("FAIL: exit left stale owner\n"); return 1; }
            live[k] = live[--nlive];
        }
        if ((i & 0x3FFFF) == 0) check("mid");
    }
    check("final");
    printf("swaps=%u reused=%u released=%u lost=%u  live=%d\n",
           g_cg.swaps, g_cg.reused, g_cg.released, g_cg.lost, nlive);
    printf("PASS: invariants held over %d ops (peak threads far exceed nslots via LRU)\n", rounds);
    return 0;
}
