/*
 * RetroExtender - REXSHIM: processor topology (GetLogicalProcessorInformation
 * and GetLogicalProcessorInformationEx).
 *
 * Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 as published
 * by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
 * for more details.
 *
 * Windows XP SP3 has GetLogicalProcessorInformation, Windows 7 the Ex form.
 * Where the system has neither, the answer is built here: the processors
 * the system runs (GetSystemInfo), grouped into cores and packages as CPUID
 * describes the processor, and its caches from CPUID (Intel leaf 4, AMD leaf
 * 0x8000001D or 0x80000005 / 0x80000006).  One NUMA node, one group.
 * Measured: CPU-Z asks GetLogicalProcessorInformationEx(RelationAll) in a
 * loop until it gets TRUE or ERROR_INSUFFICIENT_BUFFER - the earlier stand-in
 * (ERROR_CALL_NOT_IMPLEMENTED) kept it there for ever on Windows NT 3.1.
 */
#include <windows.h>
#include <stddef.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI

#if defined(__WATCOMC__)
/* Open Watcom: CPUID (0F A2) as bytes, as shimapi35.c does */
static void wcpuid97(DWORD leaf, DWORD sub, DWORD *r);
#pragma aux wcpuid97 = "push ebx" "push edi" "mov edi, edx" "mov ecx, esi" 0x0f 0xa2 \
    "mov [edi], eax" "mov [edi+4], ebx" "mov [edi+8], ecx" "mov [edi+12], edx" "pop edi" "pop ebx" \
    parm [eax] [esi] [edx] modify [eax ecx edx];
static int wcpuid_ok97(void);
#pragma aux wcpuid_ok97 = "pushfd" "pop eax" "mov ecx, eax" "xor eax, 200000h" "push eax" "popfd" \
    "pushfd" "pop eax" "push ecx" "popfd" "xor eax, ecx" "and eax, 200000h" value [eax] modify [ecx];
#endif
static void cpuid97(DWORD leaf, DWORD sub, DWORD r[4])
{
#if defined(__GNUC__)
    __asm__ volatile ("cpuid" : "=a"(r[0]), "=b"(r[1]), "=c"(r[2]), "=d"(r[3]) : "a"(leaf), "c"(sub));
#elif defined(__WATCOMC__)
    wcpuid97(leaf, sub, r);
#else
    r[0] = r[1] = r[2] = r[3] = 0; (void)leaf; (void)sub;
#endif
}
static int has_cpuid97(void)
{
#if defined(_WIN64)
    return 1;
#elif defined(__GNUC__)
    DWORD a = 0;
    __asm__ volatile ("pushfl; popl %%eax; movl %%eax, %%ecx; xorl $0x200000, %%eax; pushl %%eax; popfl;"
                      "pushfl; popl %%eax; pushl %%ecx; popfl; xorl %%ecx, %%eax" : "=a"(a) : : "ecx");
    return (a & 0x200000UL) != 0;
#elif defined(__WATCOMC__)
    return wcpuid_ok97() != 0;
#else
    return 0;
#endif
}

/* ---- the topology ---- */
typedef struct { BYTE level, assoc; WORD line; DWORD size; int type; DWORD share; } CACHE97;
typedef struct { DWORD n, per_core, per_pkg; int ncache; CACHE97 c[8]; } TOPO97;

static void topo97(TOPO97 *t)
{
    SYSTEM_INFO si; DWORD r[4], max, emax, vendor_amd, logical = 1, cores = 1, i;
    memset(t, 0, sizeof *t);
    GetSystemInfo(&si);
    t->n = si.dwNumberOfProcessors ? si.dwNumberOfProcessors : 1;
    if (t->n > 8 * sizeof(ULONG_PTR)) t->n = 8 * sizeof(ULONG_PTR);
    t->per_core = 1; t->per_pkg = t->n;
    if (!has_cpuid97()) return;
    cpuid97(0, 0, r); max = r[0];
    vendor_amd = (r[1] == 0x68747541UL);                     /* "Auth"enticAMD */
    cpuid97(0x80000000UL, 0, r); emax = r[0];
    if (max >= 1) {
        cpuid97(1, 0, r);
        if (r[3] & (1UL << 28)) logical = (r[1] >> 16) & 0xFF; /* HTT: logical processors per package */
        if (!logical) logical = 1;
    }
    if (!vendor_amd && max >= 4) { cpuid97(4, 0, r); if (r[0] & 0x1F) cores = ((r[0] >> 26) & 0x3F) + 1; }
    if (vendor_amd && emax >= 0x80000008UL) { cpuid97(0x80000008UL, 0, r); cores = (r[2] & 0xFF) + 1; }
    if (cores > logical) logical = cores;
    /* what the system runs: whole cores and packages where the counts fit */
    if (logical / cores > 1 && t->n % (logical / cores) == 0) t->per_core = logical / cores;
    t->per_pkg = logical < t->n && t->n % logical == 0 ? logical : t->n;
    /* caches */
    if (!vendor_amd && max >= 4) {
        for (i = 0; i < 8; i++) {
            DWORD type;
            cpuid97(4, i, r);
            type = r[0] & 0x1F;
            if (!type) break;
            t->c[t->ncache].level = (BYTE)((r[0] >> 5) & 7);
            t->c[t->ncache].assoc = (r[0] & (1UL << 9)) ? 0xFF : (BYTE)(((r[1] >> 22) & 0x3FF) + 1);
            t->c[t->ncache].line = (WORD)((r[1] & 0xFFF) + 1);
            t->c[t->ncache].size = (((r[1] >> 22) & 0x3FF) + 1) * (((r[1] >> 12) & 0x3FF) + 1) * ((r[1] & 0xFFF) + 1) * (r[2] + 1);
            t->c[t->ncache].type = type == 1 ? 2 : type == 2 ? 1 : 0;   /* CacheData 2, CacheInstruction 1, CacheUnified 0 */
            t->c[t->ncache].share = ((r[0] >> 14) & 0xFFF) + 1;
            t->ncache++;
        }
    } else if (vendor_amd && emax >= 0x8000001DUL) {
        for (i = 0; i < 8; i++) {
            DWORD type;
            cpuid97(0x8000001DUL, i, r);
            type = r[0] & 0x1F;
            if (!type) break;
            t->c[t->ncache].level = (BYTE)((r[0] >> 5) & 7);
            t->c[t->ncache].assoc = (r[0] & (1UL << 9)) ? 0xFF : (BYTE)(((r[1] >> 22) & 0x3FF) + 1);
            t->c[t->ncache].line = (WORD)((r[1] & 0xFFF) + 1);
            t->c[t->ncache].size = (((r[1] >> 22) & 0x3FF) + 1) * (((r[1] >> 12) & 0x3FF) + 1) * ((r[1] & 0xFFF) + 1) * (r[2] + 1);
            t->c[t->ncache].type = type == 1 ? 2 : type == 2 ? 1 : 0;
            t->c[t->ncache].share = ((r[0] >> 14) & 0xFFF) + 1;
            t->ncache++;
        }
    } else if (vendor_amd && emax >= 0x80000005UL) {
        cpuid97(0x80000005UL, 0, r);                          /* L1 data (ECX) and instruction (EDX) */
        if (r[2] >> 24) { CACHE97 *c = &t->c[t->ncache++]; c->level = 1; c->type = 2; c->size = (r[2] >> 24) * 1024; c->assoc = (BYTE)((r[2] >> 16) & 0xFF); c->line = (WORD)(r[2] & 0xFF); c->share = 1; }
        if (r[3] >> 24) { CACHE97 *c = &t->c[t->ncache++]; c->level = 1; c->type = 1; c->size = (r[3] >> 24) * 1024; c->assoc = (BYTE)((r[3] >> 16) & 0xFF); c->line = (WORD)(r[3] & 0xFF); c->share = 1; }
        if (emax >= 0x80000006UL) {
            cpuid97(0x80000006UL, 0, r);
            if (r[2] >> 16) { CACHE97 *c = &t->c[t->ncache++]; c->level = 2; c->type = 0; c->size = (r[2] >> 16) * 1024; c->assoc = (BYTE)((r[2] >> 12) & 0xF); c->line = (WORD)(r[2] & 0xFF); c->share = 1; }
            if (r[3] >> 18) { CACHE97 *c = &t->c[t->ncache++]; c->level = 3; c->type = 0; c->size = (r[3] >> 18) * 512 * 1024; c->assoc = (BYTE)((r[3] >> 12) & 0xF); c->line = (WORD)(r[3] & 0xFF); c->share = logical; }
        }
    }
}
static ULONG_PTR mask97(DWORD first, DWORD count)
{
    ULONG_PTR m = 0; DWORD i;
    for (i = first; i < first + count && i < 8 * sizeof(ULONG_PTR); i++) m |= (ULONG_PTR)1 << i;
    return m;
}
/* the processors sharing cache c with processor p: aligned blocks of c.share */
static DWORD sharers97(const TOPO97 *t, const CACHE97 *c)
{
    DWORD s = c->share ? c->share : 1;
    if (s > t->per_pkg) s = t->per_pkg;
    if (s < t->per_core) s = t->per_core;
    return s;
}

/* ---- GetLogicalProcessorInformation: { mask, relationship, 16-byte union } ---- */
typedef struct { ULONG_PTR mask; int rel; union { BYTE flags; DWORD node; struct { BYTE level, assoc; WORD line; DWORD size; int type; } cache; ULONGLONG r[2]; } u; } RX_SLPI97;

REXAPI BOOL WINAPI rex_GetLogicalProcessorInformation(RX_SLPI97 *buf, PDWORD len)
{
    TOPO97 t; DWORD need = 0, k = 0, p, i, pass;
    if (!len) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    topo97(&t);
    for (pass = 0; pass < 2; pass++) {
        k = 0;
        for (p = 0; p < t.n; p += t.per_core) {                /* cores */
            if (pass) { buf[k].mask = mask97(p, t.per_core); buf[k].rel = 0; buf[k].u.flags = t.per_core > 1; }
            k++;
        }
        for (i = 0; i < (DWORD)t.ncache; i++) {                 /* caches */
            DWORD s = sharers97(&t, &t.c[i]);
            for (p = 0; p < t.n; p += s) {
                if (pass) {
                    buf[k].mask = mask97(p, s); buf[k].rel = 2;
                    buf[k].u.cache.level = t.c[i].level; buf[k].u.cache.assoc = t.c[i].assoc;
                    buf[k].u.cache.line = t.c[i].line; buf[k].u.cache.size = t.c[i].size; buf[k].u.cache.type = t.c[i].type;
                }
                k++;
            }
        }
        for (p = 0; p < t.n; p += t.per_pkg) {                  /* packages */
            if (pass) { buf[k].mask = mask97(p, t.per_pkg); buf[k].rel = 3; }
            k++;
        }
        if (pass) { buf[k].mask = mask97(0, t.n); buf[k].rel = 1; buf[k].u.node = 0; }   /* NUMA node 0 */
        k++;
        if (!pass) {
            need = k * sizeof(RX_SLPI97);
            if (!buf || *len < need) { *len = need; SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
            memset(buf, 0, need);
        }
    }
    *len = need;
    return TRUE;
}

/* ---- GetLogicalProcessorInformationEx ---- */
typedef struct { ULONG_PTR mask; WORD group; WORD res[3]; } RX_GA97;
typedef struct { BYTE flags, eff; BYTE res[20]; WORD groups; RX_GA97 gm[1]; } RX_PROC97;
typedef struct { DWORD node; BYTE res[18]; WORD groups; RX_GA97 gm[1]; } RX_NUMA97;
typedef struct { BYTE level, assoc; WORD line; DWORD size; int type; BYTE res[18]; WORD groups; RX_GA97 gm[1]; } RX_CACHE97;
typedef struct { BYTE maxp, actp; BYTE res[38]; ULONG_PTR mask; } RX_PGI97;
typedef struct { WORD maxg, actg; BYTE res[20]; RX_PGI97 gi[1]; } RX_GROUP97;
typedef struct { int rel; DWORD size; union { RX_PROC97 p; RX_NUMA97 n; RX_CACHE97 c; RX_GROUP97 g; } u; } RX_SLPIX97;
#define HDR97 offsetof(RX_SLPIX97, u)

static BYTE *put97(BYTE *o, BYTE *end, int rel, DWORD body, DWORD *need, RX_SLPIX97 **rec)
{
    DWORD sz = (DWORD)HDR97 + body;
    sz = (sz + sizeof(ULONG_PTR) - 1) & ~(DWORD)(sizeof(ULONG_PTR) - 1);
    *need += sz;
    if (!o || o + sz > end) { *rec = NULL; return o; }
    memset(o, 0, sz);
    *rec = (RX_SLPIX97 *)o;
    (*rec)->rel = rel; (*rec)->size = sz;
    return o + sz;
}
REXAPI BOOL WINAPI rex_GetLogicalProcessorInformationEx(int want, BYTE *buf, PDWORD len)
{
    TOPO97 t; DWORD need = 0, p, i; BYTE *o = buf, *end; RX_SLPIX97 *r; int all = (want == 0xFFFF);
    if (!len || (want > 7 && !all) || want < 0) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    topo97(&t);
    end = buf ? buf + *len : NULL;
    if (all || want == 0) for (p = 0; p < t.n; p += t.per_core) {       /* RelationProcessorCore */
        o = put97(o, end, 0, sizeof(RX_PROC97), &need, &r);
        if (r) { r->u.p.flags = t.per_core > 1; r->u.p.groups = 1; r->u.p.gm[0].mask = mask97(p, t.per_core); }
    }
    if (all || want == 1) {                                             /* RelationNumaNode */
        o = put97(o, end, 1, sizeof(RX_NUMA97), &need, &r);
        if (r) { r->u.n.node = 0; r->u.n.groups = 1; r->u.n.gm[0].mask = mask97(0, t.n); }
    }
    if (all || want == 2) for (i = 0; i < (DWORD)t.ncache; i++) {        /* RelationCache */
        DWORD s = sharers97(&t, &t.c[i]);
        for (p = 0; p < t.n; p += s) {
            o = put97(o, end, 2, sizeof(RX_CACHE97), &need, &r);
            if (r) {
                r->u.c.level = t.c[i].level; r->u.c.assoc = t.c[i].assoc; r->u.c.line = t.c[i].line;
                r->u.c.size = t.c[i].size; r->u.c.type = t.c[i].type; r->u.c.groups = 1; r->u.c.gm[0].mask = mask97(p, s);
            }
        }
    }
    if (all || want == 3) for (p = 0; p < t.n; p += t.per_pkg) {         /* RelationProcessorPackage */
        o = put97(o, end, 3, sizeof(RX_PROC97), &need, &r);
        if (r) { r->u.p.groups = 1; r->u.p.gm[0].mask = mask97(p, t.per_pkg); }
    }
    if (all || want == 4) {                                             /* RelationGroup */
        o = put97(o, end, 4, sizeof(RX_GROUP97), &need, &r);
        if (r) {
            r->u.g.maxg = r->u.g.actg = 1;
            r->u.g.gi[0].maxp = r->u.g.gi[0].actp = (BYTE)t.n;
            r->u.g.gi[0].mask = mask97(0, t.n);
        }
    }
    if (!buf || *len < need) { *len = need; SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    *len = need;
    return TRUE;
}

/* ---- processor groups and NUMA (Windows 7 / Vista / XP SP2): one group and
 * one node hold every processor the system runs ---- */
static DWORD nproc97(void)
{
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    return si.dwNumberOfProcessors ? si.dwNumberOfProcessors : 1;
}
static ULONGLONG all97(void) { DWORD n = nproc97(); return n >= 64 ? ~(ULONGLONG)0 : (((ULONGLONG)1 << n) - 1); }
typedef struct { ULONG_PTR mask; WORD group; WORD res[3]; } RX_GAFF97;
typedef struct { WORD group; BYTE number; BYTE res; } RX_PNUM97;

REXAPI WORD WINAPI rex_GetActiveProcessorGroupCount(void) { return 1; }
REXAPI WORD WINAPI rex_GetMaximumProcessorGroupCount(void) { return 1; }
REXAPI DWORD WINAPI rex_GetMaximumProcessorCount(WORD grp) { return (grp == 0 || grp == 0xFFFF) ? nproc97() : 0; }
REXAPI BOOL WINAPI rex_GetNumaHighestNodeNumber(PULONG n)
{ if (!n) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; } *n = 0; return TRUE; }
REXAPI BOOL WINAPI rex_GetNumaNodeProcessorMask(UCHAR node, PULONGLONG mask)
{
    if (!mask) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    *mask = node == 0 ? all97() : 0;
    return TRUE;
}
REXAPI BOOL WINAPI rex_GetNumaNodeProcessorMaskEx(USHORT node, RX_GAFF97 *ga)
{
    if (!ga) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    memset(ga, 0, sizeof *ga);
    if (node != 0) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    ga->mask = (ULONG_PTR)all97();
    return TRUE;
}
REXAPI BOOL WINAPI rex_GetNumaProcessorNode(UCHAR proc, PUCHAR node)
{
    if (!node) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (proc >= nproc97()) { *node = 0xFF; SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    *node = 0;
    return TRUE;
}
REXAPI BOOL WINAPI rex_GetNumaProcessorNodeEx(RX_PNUM97 *p, PUSHORT node)
{
    if (!p || !node) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (p->group != 0 || p->number >= nproc97()) { *node = 0xFFFF; SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    *node = 0;
    return TRUE;
}
REXAPI BOOL WINAPI rex_GetNumaNodeNumberFromHandle(HANDLE h, PUSHORT node)
{ (void)h; if (!node) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; } *node = 0; return TRUE; }
REXAPI BOOL WINAPI rex_GetNumaProximityNode(ULONG prox, PUCHAR node)
{ (void)prox; if (!node) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; } *node = 0; return TRUE; }
REXAPI BOOL WINAPI rex_GetNumaProximityNodeEx(ULONG prox, PUSHORT node)
{ (void)prox; if (!node) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; } *node = 0; return TRUE; }
REXAPI BOOL WINAPI rex_GetNumaAvailableMemoryNode(UCHAR node, PULONGLONG bytes)
{
    MEMORYSTATUS ms;
    if (!bytes) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (node != 0) { *bytes = 0; SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    ms.dwLength = sizeof ms; GlobalMemoryStatus(&ms);
    *bytes = ms.dwAvailPhys;
    return TRUE;
}
REXAPI BOOL WINAPI rex_GetNumaAvailableMemoryNodeEx(USHORT node, PULONGLONG bytes) { return rex_GetNumaAvailableMemoryNode((UCHAR)(node ? 0xFF : 0), bytes); }
/* group 0 only; the mask through SetThreadAffinityMask where the system has it */
REXAPI BOOL WINAPI rex_SetThreadGroupAffinity(HANDLE t, const RX_GAFF97 *ga, RX_GAFF97 *prev)
{
    typedef DWORD_PTR (WINAPI *P)(HANDLE, DWORD_PTR);
    HMODULE k = GetModuleHandleA("KERNEL32.DLL");
    P set = k ? (P)GetProcAddress(k, "SetThreadAffinityMask") : NULL;
    ULONG_PTR all = (ULONG_PTR)all97(), old = all;
    if (!ga || ga->group != 0 || !(ga->mask & all) || (ga->mask & ~all)) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (set) {
        DWORD_PTR o = set(t, ga->mask);
        if (!o) return FALSE;
        old = o;
    } else if (ga->mask != all) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }   /* Windows 9x: one processor */
    if (prev) { memset(prev, 0, sizeof *prev); prev->mask = old; }
    return TRUE;
}
