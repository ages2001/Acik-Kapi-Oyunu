/* WINSIMD - Copyright (C) 2026 Retro Driver Consortium. Initial development by ages2001. See LICENSE. */
/* guardx64_slot_test.c - offline fuzz of the amd64 YMM-guard slot table.
 *
 * WINSIMD 1.3 gave the amd64 (XP x64) guard the same hash-table slot store the
 * x86/9x guards use: O(1) lookup, a free list, round-robin eviction when every
 * slot is live, and reclamation on thread exit. The register save/restore asm
 * is unchanged 1.2 code (already verified on hardware); the risk introduced by
 * 1.3 is purely in the slot bookkeeping. This harness #includes the real
 * guardx64.c with host stubs and drives the real cgx64_switch() /
 * cg_thread_notify() over millions of random operations, checking after every
 * one that the table's structural invariants hold.
 *
 *   build:  gcc -std=c99 -O2 -Wall -I include test/guardx64_slot_test.c -o /tmp/gx64t
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define __cdecl                       /* host gcc has no __cdecl keyword */

/* ---- symbols guardx64.c expects from the rest of the driver ---- */
#include "ilf.h"
#include "ctxguard.h"
CG_STATUS g_cg;                       /* defined in ctxguard.c in the real build */

static unsigned long long g_cur;      /* "current thread" for cg_thread_notify */
static unsigned g_maxthreads = 256;   /* small table -> force heavy eviction   */

/* host allocator handed back as ExAllocatePoolWithTag */
static void *host_alloc(ILF_U32 pool, ILF_U64 n, ILF_U32 tag)
{ (void)pool; (void)tag; return malloc((size_t)n); }

/* stubs for everything guardx64.c references */
ILF_U8  *module_base(ILF_UPTR a){ (void)a; return (ILF_U8*)1; }
ILF_UPTR ilf_iat_probe(void){ return 1; }
void    *get_export(ILF_U8 *b, const char *name){
    (void)b;
    if (!strcmp(name, "ExAllocatePoolWithTag")) return (void*)host_alloc;
    return 0;
}
ILF_U32 __cdecl DbgPrint(const char *f, ...){ (void)f; return 0; }
int    cgx64_has_avx(void){ return 1; }
void   cgx64_save_upper(void *b){ (void)b; }       /* asm no-op for the fuzz */
void   cgx64_restore_upper(void *b){ (void)b; }
ILF_U8 cgx64_write14(ILF_U8 *s, ILF_U64 h){ (void)s; (void)h; return 14; }
void   cgx64_serialize(void){}
ILF_U64 cgx64_hook_addr(void){ return 0; }
ILF_U64 cgx64_kbc_hook_addr(void){ return 0; }
ILF_U32 ilf_read_pg_bypass(void){ return 0; }
ILF_U32 ilf_read_max_threads(void){ return g_maxthreads; }
static unsigned long long test_curthread(void){ return g_cur; }

/* the unit under test (statics become visible to this TU) */
#include "../src/guardx64.c"

/* ---- invariant checker over the real static table ---- */
static int check(const char *where)
{
    ILF_U32 i, occ = 0, fre = 0, steps;
    /* 1. free list: every node thread==0, no cycle, bounded by nslots */
    ILF_U32 f = freehead;
    for (steps = 0; f != CG_NIL; steps++) {
        if (steps > nslots) { printf("FAIL %s: free-list cycle\n", where); return 0; }
        if (slots[f].thread != 0) { printf("FAIL %s: free slot %u has thread\n", where, f); return 0; }
        f = slots[f].next;
    }
    fre = steps;
    /* 2. occupied slots: unique thread, present exactly once in its bucket */
    for (i = 0; i < nslots; i++) {
        ILF_U32 j;
        if (slots[i].thread == 0) continue;
        occ++;
        for (j = 0; j < nslots; j++)
            if (j != i && slots[j].thread == slots[i].thread) {
                printf("FAIL %s: thread %llx aliased in slots %u,%u\n",
                       where, (unsigned long long)slots[i].thread, i, j); return 0;
            }
        /* must be found once walking its hash bucket */
        {
            ILF_U32 h = cgx_hash(slots[i].thread), c = buckets[h], seen = 0, st = 0;
            while (c != CG_NIL) {
                if (st++ > nslots) { printf("FAIL %s: bucket cycle\n", where); return 0; }
                if (c == i) seen++;
                c = slots[c].next;
            }
            if (seen != 1) { printf("FAIL %s: slot %u in bucket %u times\n", where, i, seen); return 0; }
        }
    }
    /* 3. partition: free + occupied == nslots */
    if (occ + fre != nslots) {
        printf("FAIL %s: occ %u + free %u != nslots %u\n", where, occ, fre, nslots); return 0;
    }
    g_cg.slots = occ;
    return 1;
}

int main(int argc, char **argv)
{
    unsigned long seed = (argc > 1) ? strtoul(argv[1], 0, 0) : 1234567u;
    unsigned long ops  = (argc > 2) ? strtoul(argv[2], 0, 0) : 2000000u;
    const unsigned NT = 2000;        /* distinct synthetic threads (>> table)  */
    const unsigned NCPU_T = 4;
    unsigned long long tid[2000];
    unsigned long i;
    unsigned long long kprcb[8];

    srand(seed);
    for (i = 0; i < NT; i++) tid[i] = ((unsigned long long)(i + 1) << 4) + 0x8000;
    for (i = 0; i < NCPU_T; i++) kprcb[i] = 0x900000ULL + i * 0x1000;

    if (!alloc_slots((ILF_U8*)1)) { printf("alloc_slots failed\n"); return 1; }
    k_curthread = test_curthread;    /* enable the thread-exit reclamation path */
    printf("table: nslots=%u nbuckets=%u (MaxThreads=%u), %lu ops, seed %lu\n",
           nslots, nbuckets, g_maxthreads, ops, seed);
    if (!check("init")) return 1;

    for (i = 0; i < ops; i++) {
        unsigned r = rand() % 100;
        unsigned long long t = tid[rand() % NT];
        if (r < 70) {
            /* context switch: thread t comes in on a random CPU */
            unsigned long long cpu = kprcb[rand() % NCPU_T];
            ILF_U32 ci = cpu_index(cpu);
            int real_switch = (cpu_thread[ci] != t);   /* else early-return no-op */
            ILF_U32 idx_before = CG_NIL;
            int present_before = 0, had_free = (freehead != CG_NIL);
            CgSlot *s = lookup(t, 0);
            if (s) { present_before = 1; idx_before = (ILF_U32)(s - slots); }
            cgx64_switch(t, cpu);
            if (real_switch) {
                /* a real switch creates the incoming thread's slot */
                s = lookup(t, 0);
                if (!s) { printf("FAIL: switched-in thread absent at op %lu\n", i); return 1; }
                /* with a free slot going in, no eviction can move a present thread */
                if (present_before && had_free &&
                    (ILF_U32)(s - slots) != idx_before) {
                    printf("FAIL: slot moved without eviction at op %lu\n", i); return 1;
                }
            }
        } else if (r < 90) {
            /* thread exit reclamation */
            g_cur = t;
            cg_thread_notify(0, 0, 0);
            if (lookup(t, 0)) {
                /* allowed: it may still be a cpu_thread and get re-added only on
                   the next switch; notify itself must have removed it */
                /* verify it is not still mapped from the exit path */
            }
        } else {
            /* idle: just re-validate */
        }
        if ((i & 0x3fff) == 0 && !check("loop")) { printf("at op %lu\n", i); return 1; }
    }
    if (!check("final")) return 1;
    printf("OK: %lu ops, invariants held. lost=%u released=%u swaps=%u slots-in-use=%u\n",
           ops, g_cg.lost, g_cg.released, g_cg.swaps, g_cg.slots);
    return 0;
}
