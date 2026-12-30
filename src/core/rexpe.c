/*
 * rexpe.c - PE import-table patcher
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Technique ("one redirect descriptor per function"):
 *
 *   For every imported function F we want to steal, F currently lives in some
 *   descriptor D (e.g. kernel32) at thunk index k.  The OS loader would abort
 *   process start because F is unresolved, so we must make D resolve cleanly
 *   AND still deliver REXSHIM's F into the IAT slot the application calls.
 *
 *     1. Point D's import-name-table entry for F at a placeholder name that
 *        every host exports ("GetModuleHandleA").  Now D binds without error.
 *     2. Append a brand-new import descriptor S for REXSHIM.DLL whose
 *        FirstThunk is the *same* IAT slot F used, and whose name table lists
 *        the real F.  S is placed after D, so when the loader processes it,
 *        REXSHIM's F overwrites the placeholder address in that slot.
 *
 *   All new data (strings, name tables, the rebuilt descriptor array) goes in
 *   a fresh ".rex" section appended to the file; the import data directory is
 *   repointed at the rebuilt array and any bound-import directory is cleared.
 *
 * Freestanding: no windows.h, so it also builds and runs on the Linux host.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_MSC_VER) || defined(__WATCOMC__)
typedef unsigned char      u8;
typedef unsigned short     u16;
typedef unsigned int       u32;
typedef unsigned __int64   u64;
#else
#include <stdint.h>
typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
#endif

#include "rexpe.h"

/* ---- on-disk PE structures (packed) ------------------------------------- */
#pragma pack(push, 1)
typedef struct { u16 e_magic; u8 pad[58]; u32 e_lfanew; } DOSH;
typedef struct {
    u16 Machine; u16 NumberOfSections; u32 TimeDateStamp;
    u32 PointerToSymbolTable; u32 NumberOfSymbols;
    u16 SizeOfOptionalHeader; u16 Characteristics;
} FILEH;
typedef struct { u32 VirtualAddress; u32 Size; } DDIR;
typedef struct {
    u8  Name[8];
    u32 VirtualSize; u32 VirtualAddress;
    u32 SizeOfRawData; u32 PointerToRawData;
    u32 PointerToRelocations; u32 PointerToLinenumbers;
    u16 NumberOfRelocations; u16 NumberOfLinenumbers;
    u32 Characteristics;
} SECH;
typedef struct {
    u32 OriginalFirstThunk; u32 TimeDateStamp;
    u32 ForwarderChain; u32 Name; u32 FirstThunk;
} IMPD;
#pragma pack(pop)

#define DDIR_IMPORT 1
#define DDIR_IAT    12
#define DDIR_BOUND  11
#define SCN_CODE    0x00000020UL
#define SCN_IDATA   0x00000040UL
#define SCN_READ    0x40000000UL
#define SCN_WRITE   0x80000000UL

#define PH_NAME "GetModuleHandleA"   /* placeholder, present on every host    */

static void seterr(char *err, int sz, const char *m)
{ if (err && sz > 0) { int i=0; for(;i<sz-1&&m[i];i++) err[i]=m[i]; err[i]=0; } }

static u32 alignup(u32 v, u32 a) { return a ? ((v + a - 1) / a) * a : v; }

/* locate the optional-header field offsets we need, PE32 vs PE32+ */
typedef struct {
    u8  *base; long size;
    FILEH *fh; u8 *opt; int is64;
    DDIR *dd; u32 nrva;
    SECH *sec; int nsec;
    u32 secalign, filealign, sizeofimage_off, sizeofheaders;
    u32 opt_sizeofimage; u32 headers_end;
    FILE *lf;                 /* lazy: the open file, sections read on first use */
    u8 lz[96];                /* lazy: section i has been read                  */
    long mem;                 /* bytes of the file from its start that are in base */
    int big;                  /* base is reserved address space, see mem_get()  */
    int bad;                  /* no memory for a section: nothing is written back */
    u32 delta, rsz; long ro;  /* lazy, prepared again: sections are moved as they are read, by the table at ro */
    int rsec;                 /* the section of that table + 1: read, not written */
} PEV;

/* Memory for a file.  A big one gets address space for all of it but memory
 * only for the parts that are read, and what lies behind the last section is
 * never read at all, only copied: a self-extracting game of 376 MB (a 364 KB
 * program, its data behind it) took 376 MB of memory twice over, and NT 3.1
 * with 512 MB of RAM paged for minutes without coming to an end (measured,
 * a Multimedia Fusion 2 game). */
#define PE_BIG  0x400000L     /* files from 4 MB on                            */
#define PE_ROOM 0x4000        /* usable behind the bytes read, zero in a big file */
#if defined(_WIN32) || defined(__NT__)
__declspec(dllimport) void * __stdcall VirtualAlloc(void *, size_t, unsigned long, unsigned long);
__declspec(dllimport) int __stdcall VirtualFree(void *, size_t, unsigned long);
static u8 *mem_get(long n)              { return (u8 *)VirtualAlloc(NULL, (size_t)n + 0x20000, 0x2000, 4); }
static int mem_use(PEV *v, u32 at, u32 n) { return !v->big || VirtualAlloc(v->base + at, n + PE_ROOM, 0x1000, 4) != NULL; }
static void mem_put(PEV *v)
{ if (v->big && v->base) VirtualFree(v->base, 0, 0x8000); else free(v->base); v->base = NULL; }
#else                                     /* the Linux host commits on first use itself */
static u8 *mem_get(long n)              { return (u8 *)calloc(1, (size_t)n + 0x20000); }
static int mem_use(PEV *v, u32 at, u32 n) { (void)v; (void)at; (void)n; return 1; }
static void mem_put(PEV *v)             { free(v->base); v->base = NULL; }
#endif

/* Never more than 128 KB in one request.  Windows 95 whose disk goes through the BIOS ("real mode drivers" in its IOS.LOG)
 * stands still or starts the computer again when a section of some 50 MB is asked for at once and is not in its cache yet
 * (RetroExtender's Setup at GECKO\\XUL.DLL, 3 of 3; probe src/test/rebtst.c: at once it hung, in pieces it came through). */
#ifndef PE_PIECE
#define PE_PIECE 0x20000UL
#endif
static size_t get_n(void *to, size_t n, FILE *f)
{
    size_t at = 0, k, g;
    while (at < n) { k = n - at > PE_PIECE ? PE_PIECE : n - at; g = fread((u8 *)to + at, 1, k, f); at += g; if (g != k) break; }
    return at;
}
static size_t put_n(const void *from, size_t n, FILE *f)
{
    size_t at = 0, k, g;
    while (at < n) { k = n - at > PE_PIECE ? PE_PIECE : n - at; g = fwrite((const u8 *)from + at, 1, k, f); at += g; if (g != k) break; }
    return at;
}
static void pe_close(PEV *v)
{
    if (v->lf) { fclose(v->lf); v->lf = NULL; }
    mem_put(v);
}

/* pe_open2: lazy = 0 reads the whole file; lazy = 1 reads the headers only
 * and each section when rva2off() first lands in it (pe_close() then).  A
 * query or an in-place change of a few bytes thus touches only the pages it
 * needs: Electron's 250 MB electron.exe, read whole once per step, kept a
 * Windows 95 machine with 256 MB paging for most of an hour during Setup.
 * lazy = 0 on a big file reads up to the end of the last section only
 * (v->mem); pe_put() copies the rest. */
static int pe_open2(const char *path, PEV *v, char *err, int es, int lazy)
{
    FILE *f; long n, hn; u8 *b; DOSH *d; u32 peoff; u16 magic;
    memset(v, 0, sizeof(*v));
    f = fopen(path, "rb");
    if (!f) { seterr(err,es,"cannot open input"); return REXPE_ERR_OPEN; }
    fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
    if (n < 0x200) { fclose(f); seterr(err,es,"file too small"); return REXPE_ERR_FORMAT; }
    v->big = n >= PE_BIG;
    b = v->base = v->big ? mem_get(n) : (u8 *)malloc((size_t)n + PE_ROOM);
    if (!b) { fclose(f); return REXPE_ERR_MEM; }
    hn = lazy || v->big ? (n < 0x1000 ? n : 0x1000) : n;
    if (!mem_use(v, 0, (u32)hn)) { fclose(f); mem_put(v); return REXPE_ERR_MEM; }
    if (get_n(b, (size_t)hn,f)!=(size_t)hn){fclose(f);mem_put(v);seterr(err,es,"read failed");return REXPE_ERR_OPEN;}
    if (lazy || v->big) {                     /* the whole header block        */
        u32 po = ((DOSH *)b)->e_lfanew, sh;
        long want = hn;
        if (((DOSH *)b)->e_magic == 0x5A4D && po + 4 + 20 + 64 <= (u32)hn) {
            sh = *(u32 *)(b + po + 4 + 20 + 60);           /* SizeOfHeaders, PE32 and PE32+ */
            if ((long)sh > want) want = (long)sh < n ? (long)sh : n;
            {   long se = (long)po + 4 + 20 + *(u16 *)(b + po + 4 + 16) + 40L * *(u16 *)(b + po + 4 + 2);
                if (se > want) want = se < n ? se : n; }
        }
        if (want > hn && (!mem_use(v, 0, (u32)want) || get_n(b + hn, (size_t)(want - hn), f) != (size_t)(want - hn)))
            { fclose(f); mem_put(v); seterr(err,es,"read failed"); return REXPE_ERR_OPEN; }
        v->lf = f; hn = want;
    } else fclose(f);
    v->size = v->mem = n;

    d = (DOSH *)b;
    if (d->e_magic != 0x5A4D) { pe_close(v); seterr(err,es,"not MZ"); return REXPE_ERR_FORMAT; }
    peoff = d->e_lfanew;
    if (peoff + 24 > (u32)(v->lf ? hn : n) || *(u32 *)(b+peoff) != 0x00004550UL)
        { pe_close(v); seterr(err,es,"no PE signature"); return REXPE_ERR_FORMAT; }
    v->fh  = (FILEH *)(b + peoff + 4);
    v->opt = b + peoff + 4 + (u32)sizeof(FILEH);
    magic  = *(u16 *)v->opt;
    v->is64 = (magic == 0x20B);
    if (magic != 0x10B && magic != 0x20B)
        { pe_close(v); seterr(err,es,"unknown optional magic"); return REXPE_ERR_FORMAT; }

    /* field offsets within the optional header */
    if (!v->is64) {
        v->secalign       = *(u32 *)(v->opt + 32);
        v->filealign      = *(u32 *)(v->opt + 36);
        v->sizeofimage_off= 56;
        v->sizeofheaders  = *(u32 *)(v->opt + 60);
        v->nrva           = *(u32 *)(v->opt + 92);
        v->dd             = (DDIR *)(v->opt + 96);
    } else {
        v->secalign       = *(u32 *)(v->opt + 32);
        v->filealign      = *(u32 *)(v->opt + 36);
        v->sizeofimage_off= 56;
        v->sizeofheaders  = *(u32 *)(v->opt + 60);
        v->nrva           = *(u32 *)(v->opt + 108);
        v->dd             = (DDIR *)(v->opt + 112);
    }
    v->opt_sizeofimage = *(u32 *)(v->opt + v->sizeofimage_off);
    v->nsec = v->fh->NumberOfSections;
    v->sec  = (SECH *)(v->opt + v->fh->SizeOfOptionalHeader);
    v->headers_end = (u32)((u8 *)(v->sec + v->nsec) - b);
    if (v->lf && (v->nsec > (int)sizeof v->lz || v->headers_end > (u32)hn || !lazy)) {
        if (!lazy && v->nsec <= (int)sizeof v->lz && v->headers_end <= (u32)hn) {
            /* a big file, whole image wanted: up to the end of the last section */
            u32 e = (u32)hn; int i;
            for (i = 0; i < v->nsec; i++) {
                u32 po = v->sec[i].PointerToRawData, rs = v->sec[i].SizeOfRawData;
                if (rs && po < (u32)n && po + rs > e) e = po + rs > (u32)n ? (u32)n : po + rs;
            }
            if (v->nrva > 4 && v->dd[4].VirtualAddress >= e && v->dd[4].VirtualAddress - e < 0x1000 && v->dd[4].Size < 0x20000 && v->dd[4].VirtualAddress < (u32)n && v->dd[4].Size <= (u32)n - v->dd[4].VirtualAddress)
                e = v->dd[4].VirtualAddress + v->dd[4].Size;     /* the signature with them: pe_grow may move all of it */
            v->mem = (long)e;
        }                                                        /* else an odd image: read it all */
        if (!mem_use(v, 0, (u32)v->mem)) { pe_close(v); return REXPE_ERR_MEM; }
        if (fseek(v->lf, 0, SEEK_SET) || get_n(b, (size_t)v->mem, v->lf) != (size_t)v->mem)
            { pe_close(v); seterr(err,es,"read failed"); return REXPE_ERR_OPEN; }
        fclose(v->lf); v->lf = NULL;
    }
    return REXPE_OK;
}
static int pe_open(const char *path, PEV *v, char *err, int es) { return pe_open2(path, v, err, es, 0); }
/* lazy, prepared again: the relocations that lie in section i */
static void move_sec(PEV *v, int i)
{
    u32 va = v->sec[i].VirtualAddress, end = va + v->sec[i].SizeOfRawData, pos; u8 *rel = v->base + v->ro, *at = v->base + v->sec[i].PointerToRawData;
    for (pos = 0; pos + 8 <= v->rsz; ) {
        u32 page = *(u32 *)(rel + pos), bsz = *(u32 *)(rel + pos + 4), k, n;
        if (!bsz) break;
        if (bsz < 8 || (bsz & 1) || pos + bsz > v->rsz) { v->bad = 1; return; }
        n = page + 0x1000 > va && page < end ? (bsz - 8) / 2 : 0;
        for (k = 0; k < n; k++) {
            u16 e = *(u16 *)(rel + pos + 8 + 2 * k); u32 type = e >> 12, a = page + (e & 0xFFF);
            if (!type || a < va || a + (type == 3 ? 4 : 2) > end) continue;
            if (type == 3) *(u32 *)(at + (a - va)) += v->delta;
            else if (type == 1 && !(v->delta & 0xFFFF)) *(u16 *)(at + (a - va)) = (u16)(*(u16 *)(at + (a - va)) + (v->delta >> 16));
            else if (type == 2) *(u16 *)(at + (a - va)) = (u16)(*(u16 *)(at + (a - va)) + (v->delta & 0xFFFF));
            else { v->bad = 1; return; }
        }
        pos += bsz;
    }
}
/* A new section needs 40 bytes behind the section table.  In a DLL whose first
 * section follows right there (binkw32.dll of 2005: 13 sections, 16 bytes
 * free) everything behind the header moves up by one unit of the file's
 * alignment.  In memory nothing changes: the header has a page of its own,
 * and it may fill it.  Not where data follows the last section - who put it
 * there may look for it at a fixed place - unless it is GCC's symbol table and
 * its names (BlastEm), or the signature (DiskGenius 6: 12 sections, not a byte
 * free), which the header points to.  1: there is room (now). */
static int pe_grow(PEV *v)
{
    u32 a = v->filealign ? v->filealign : 0x200, h = v->sizeofheaders, lo = 0xFFFFFFFFUL, end = 0; int i; DDIR *g;
    if (v->headers_end + sizeof(SECH) <= h) return 1;
    for (i = 0; i < v->nsec; i++) {
        u32 e = v->sec[i].PointerToRawData + v->sec[i].SizeOfRawData;
        if (v->sec[i].VirtualAddress < lo) lo = v->sec[i].VirtualAddress;
        if (v->sec[i].SizeOfRawData && v->sec[i].PointerToRawData < h) return 0;
        if (v->sec[i].SizeOfRawData && e > end) end = e;
    }
    if (v->fh->PointerToSymbolTable && v->fh->PointerToSymbolTable >= end && v->fh->PointerToSymbolTable <= alignup(end, a) && v->fh->NumberOfSymbols < 0x1000000UL) {
        u32 t = v->fh->PointerToSymbolTable + 18 * v->fh->NumberOfSymbols;
        if (t + 4 <= (u32)v->size && *(u32 *)(v->base + t) >= 4 && *(u32 *)(v->base + t) <= (u32)v->size - t) end = t + *(u32 *)(v->base + t);
    }
    if (v->nrva > 4 && v->dd[4].Size && v->dd[4].VirtualAddress >= end && v->dd[4].VirtualAddress <= alignup(end, a) && v->dd[4].Size <= (u32)v->size && v->dd[4].VirtualAddress <= (u32)v->size - v->dd[4].Size)
        end = v->dd[4].VirtualAddress + v->dd[4].Size;
    if (a > PE_ROOM || h + a > lo || h > (u32)v->size || v->lf || v->mem != v->size || (u32)v->size > alignup(end, a) || v->headers_end + sizeof(SECH) > h + a) return 0;
    g = v->nrva > 6 ? &v->dd[6] : NULL;                               /* the debug directory names places in the file */
    if (g && g->VirtualAddress && g->Size) {
        long o = -1; for (i = 0; i < v->nsec; i++) if (g->VirtualAddress >= v->sec[i].VirtualAddress && g->VirtualAddress + g->Size <= v->sec[i].VirtualAddress + v->sec[i].SizeOfRawData) o = (long)(v->sec[i].PointerToRawData + g->VirtualAddress - v->sec[i].VirtualAddress);
        if (o >= 0 && o + (long)g->Size <= v->size) for (i = 0; (u32)(i + 1) * 28 <= g->Size; i++) { u32 *q = (u32 *)(v->base + o + i * 28 + 24); if (*q >= h) *q += a; }
    }
    memmove(v->base + h + a, v->base + h, (size_t)v->size - h); memset(v->base + h, 0, a);
    for (i = 0; i < v->nsec; i++) if (v->sec[i].PointerToRawData >= h) v->sec[i].PointerToRawData += a;
    if (v->fh->PointerToSymbolTable >= h) v->fh->PointerToSymbolTable += a;
    if (v->nrva > 4 && v->dd[4].VirtualAddress >= h) v->dd[4].VirtualAddress += a;       /* (a place in the file as well) */
    *(u32 *)(v->opt + 60) = v->sizeofheaders = h + a; v->size += (long)a; v->mem += (long)a;
    return 1;
}
/* lazy: read section i's file data now (a failed read leaves zeros) */
static void pe_load(PEV *v, int i)
{
    u32 po, rs;
    if (!v->lf || i < 0 || i >= v->nsec || v->lz[i]) return;
    v->lz[i] = 1;
    po = v->sec[i].PointerToRawData; rs = v->sec[i].SizeOfRawData;
    if (!rs || po >= (u32)v->size) return;
    if (po + rs > (u32)v->size) rs = (u32)v->size - po;
    if (!mem_use(v, po, rs)) { v->bad = 1; return; }
    if (fseek(v->lf, (long)po, SEEK_SET) || get_n(v->base + po, rs, v->lf) != rs) { memset(v->base + po, 0, rs); if (v->delta) v->bad = 1; }
    else if (v->delta) move_sec(v, i);
}
/* lazy: write the header block and every section read back in place (only
 * they can have been changed) */
static int pe_writeback(PEV *v, const char *path)
{
    FILE *of; int i; u32 hdr = v->sizeofheaders > v->headers_end ? v->sizeofheaders : v->headers_end;
    if (hdr > (u32)v->size) hdr = (u32)v->size;
    if (v->bad) return REXPE_ERR_MEM;
    of = fopen(path, "r+b");
    if (!of) return REXPE_ERR_WRITE;
    if (put_n(v->base, hdr, of) != hdr) { fclose(of); return REXPE_ERR_WRITE; }
    for (i = 0; i < v->nsec; i++) {
        u32 po = v->sec[i].PointerToRawData, rs = v->sec[i].SizeOfRawData;
        if (!v->lz[i] || i + 1 == v->rsec || !rs || po >= (u32)v->size) continue;
        if (po + rs > (u32)v->size) rs = (u32)v->size - po;
        if (fseek(of, (long)po, SEEK_SET) || put_n(v->base + po, rs, of) != rs) { fclose(of); return REXPE_ERR_WRITE; }
    }
    return fclose(of) ? REXPE_ERR_WRITE : REXPE_OK;
}

static int put_zero(FILE *of, u32 n)
{
    static const u8 z[512]; u32 k;
    for (; n; n -= k) { k = n > sizeof z ? (u32)sizeof z : n; if (put_n(z, k, of) != k) return 0; }
    return 1;
}
/* the file ends here */
#if defined(_WIN32) || defined(__NT__)
#include <io.h>
static int cut_at(FILE *of, long n) { fflush(of); return chsize(fileno(of), n) == 0; }
#else
#include <unistd.h>
static int cut_at(FILE *of, long n) { fflush(of); return ftruncate(fileno(of), n) == 0; }
#endif
static int g_again;
void rexpe_set_again(int on) { g_again = on; }
/* In a free word of the DOS header: prepared by a RetroExtender that changes
 * nothing but the headers, import tables (delay-load, TLS callbacks),
 * resources and its own section; whoever changes code takes it away. */
#define REX_MARK 0x31584552UL        /* "REX1" */
#define REX_MARK2 0x32584552UL       /* "REX2": and no place in it reads the version from the PEB (scan_peb).  A file that has such places, or
                                      * was prepared before they were looked for (REX1), goes the long way when it is prepared again */
#define MARK_AT  0x34
static int g_keeptail;
void rexpe_set_keeptail(int on) { g_keeptail = on; }
static u32 g_newbase;
static int pe_move(PEV *v, u32 newbase);
static int again_ready(PEV *v);
void rexpe_set_base(unsigned long base) { g_newbase = (u32)base; }
static u32 g_maximage;
void rexpe_set_maximage(unsigned long n) { g_maximage = (u32)n; }
/* NT 3.1's kernel takes no image of more than 256 MB (MiVerifyImageHeader:
 * SizeOfImage above 10000000h is STATUS_INVALID_IMAGE_FORMAT; read in
 * NTOSKRNL, measured with Chrome 159's CHROME.DLL, 259 MB).  An image that has
 * just been given an address of its own needs its relocation table no more: it
 * goes, when it is what stands last, and REX's section takes its place. */
static void pe_slim(PEV *v)
{
    SECH *l = &v->sec[v->nsec - 1]; int i;
    if (!g_maximage || v->is64 || *(u32 *)(v->opt + v->sizeofimage_off) <= g_maximage || v->nsec < 2 || v->nrva <= 5) return;
    if (!v->dd[5].VirtualAddress || l->VirtualAddress != v->dd[5].VirtualAddress || l->VirtualAddress >= g_maximage) return;
    for (i = 0; i < v->nsec - 1; i++) if (v->sec[i].VirtualAddress > l->VirtualAddress) return;
    *(u32 *)(v->opt + v->sizeofimage_off) = l->VirtualAddress;
    memset(l, 0, sizeof *l);
    v->nsec--; v->headers_end -= (u32)sizeof *l; v->fh->NumberOfSections = (u16)v->nsec;
    v->dd[5].VirtualAddress = v->dd[5].Size = 0;
    v->fh->Characteristics |= 0x0001;                          /* IMAGE_FILE_RELOCS_STRIPPED */
}
/* A program that carries its files as resources (the set-up that Google Chrome's updater downloads: 443 MB, one resource
 * of 437) is an image of that size, and no kernel before Windows XP takes one above 256 MB.  Its large resources need no
 * place in the image: outfile gets everything else, their entries keep their address with REXPE_FAR in it, and
 * REXSHIM's LoadResource maps them from the original, which lies in _REX (shimapi390.c).  Only where the resource section
 * comes last or has the relocation table alone behind it. */
#define THIN_BIG 0x100000UL
#define THIN_TREE 0x200000UL
typedef struct { FILE *in; u8 *t; u32 n, rva, raw, rs, end, at, cap; u8 *d; int bad, nfar; } THIN;
static int thin_put(THIN *t, u32 rva, u32 len)            /* a small one: behind what is there */
{
    u32 o = alignup(t->at, 16);
    if (rva < t->rva || rva - t->rva > t->rs || len > t->rs - (rva - t->rva)) return 0;
    if (o + len + 16 > t->cap) { u32 c = (o + len + 16) * 2; u8 *b = (u8 *)realloc(t->d, c); if (!b) return 0; memset(b + t->cap, 0, c - t->cap); t->d = b; t->cap = c; }
    if (fseek(t->in, (long)(t->raw + (rva - t->rva)), SEEK_SET) || get_n(t->d + o, len, t->in) != len) return 0;
    t->at = o + len;
    return (int)(t->rva + o);
}
static void thin_walk(THIN *t, u32 dir, int level, int put)  /* put 0: how far the tree goes; 1: the data */
{
    u32 k, n;
    if (level > 3 || dir + 16 > t->n) { t->bad = 1; return; }
    n = (u32)*(u16 *)(t->t + dir + 12) + *(u16 *)(t->t + dir + 14);
    if (n > (t->n - dir - 16) / 8) { t->bad = 1; return; }
    if (dir + 16 + 8 * n > t->end) t->end = dir + 16 + 8 * n;
    for (k = 0; k < n && !t->bad; k++) {
        u32 nm = *(u32 *)(t->t + dir + 16 + 8 * k), to = *(u32 *)(t->t + dir + 20 + 8 * k);
        if (nm & 0x80000000UL) { nm &= 0x7FFFFFFFUL; if (nm + 2 > t->n || nm + 2 + 2 * (u32)*(u16 *)(t->t + nm) > t->n) { t->bad = 1; return; } if (nm + 2 + 2 * (u32)*(u16 *)(t->t + nm) > t->end) t->end = nm + 2 + 2 * (u32)*(u16 *)(t->t + nm); }
        if (to & 0x80000000UL) { thin_walk(t, to & 0x7FFFFFFFUL, level + 1, put); continue; }
        if (to + 16 > t->n) { t->bad = 1; return; }
        if (to + 16 > t->end) t->end = to + 16;
        if (put) {
            u32 *e = (u32 *)(t->d + to); int r;
            if (e[0] >= REXPE_FAR) { t->bad = 1; return; }
            if (e[1] >= THIN_BIG) { e[0] |= REXPE_FAR; t->nfar++; }
            else if (e[1]) { r = thin_put(t, e[0], e[1]); if (!r) { t->bad = 1; return; } ((u32 *)(t->d + to))[0] = (u32)r; }
        }
    }
}
int rexpe_thin(const char *infile, const char *outfile, unsigned long max)
{
    PEV v; THIN t; SECH *r, *l = NULL; FILE *of = NULL; u8 *cb = NULL; u32 k, n, raw, va; int ok = 0, i, ri;
    if (!max || pe_open2(infile, &v, NULL, 0, 1) != REXPE_OK) return 0;
    memset(&t, 0, sizeof t);
    ri = v.nsec - 1;
    if (v.is64 || !v.lf || *(u32 *)(v.opt + v.sizeofimage_off) <= (u32)max || v.nrva <= 5 || v.nsec < 2) goto done;
    if (v.dd[5].VirtualAddress && v.sec[ri].VirtualAddress == v.dd[5].VirtualAddress) l = &v.sec[ri--];
    r = &v.sec[ri];
    if (r->VirtualAddress != v.dd[2].VirtualAddress || !r->SizeOfRawData || r->PointerToRawData + r->SizeOfRawData > (u32)v.size) goto done;
    for (i = 0; i < ri; i++) if (v.sec[i].VirtualAddress > r->VirtualAddress || (v.sec[i].SizeOfRawData && v.sec[i].PointerToRawData + v.sec[i].SizeOfRawData > r->PointerToRawData)) goto done;
    t.in = v.lf; t.rva = r->VirtualAddress; t.raw = r->PointerToRawData; t.rs = r->SizeOfRawData; t.n = t.rs < THIN_TREE ? t.rs : THIN_TREE;
    t.t = (u8 *)malloc(t.n); cb = (u8 *)malloc(0x10000);
    if (!t.t || !cb || fseek(v.lf, (long)t.raw, SEEK_SET) || get_n(t.t, t.n, v.lf) != t.n) goto done;
    thin_walk(&t, 0, 1, 0);
    if (t.bad) goto done;
    t.cap = t.end + 0x10000; t.d = (u8 *)calloc(1, t.cap); if (!t.d) goto done;
    memcpy(t.d, t.t, t.end); t.at = t.end;
    thin_walk(&t, 0, 1, 1);
    if (t.bad || !t.nfar) goto done;
    /* the headers: this section shorter, the relocations behind it */
    raw = alignup(t.at, v.filealign); va = r->VirtualAddress + alignup(t.at, v.secalign); k = l ? l->PointerToRawData : 0;
    r->VirtualSize = t.at; r->SizeOfRawData = raw; v.dd[2].Size = t.at;
    if (l) { l->PointerToRawData = r->PointerToRawData + raw; l->VirtualAddress = v.dd[5].VirtualAddress = va; va += alignup(l->VirtualSize > l->SizeOfRawData ? l->VirtualSize : l->SizeOfRawData, v.secalign); }
    if (va > (u32)max) goto done;
    *(u32 *)(v.opt + v.sizeofimage_off) = va; *(u32 *)(v.opt + 64) = 0; v.dd[4].VirtualAddress = v.dd[4].Size = 0;      /* (check sum, signature: the original's) */
    of = fopen(outfile, "wb"); if (!of) goto done;
    n = v.sizeofheaders < (u32)v.size ? v.sizeofheaders : (u32)v.size;
    ok = put_n(v.base, n, of) == n && !fseek(v.lf, (long)n, SEEK_SET);
    for (; ok && n < t.raw; n += i) { i = (int)(t.raw - n > 0x10000 ? 0x10000 : t.raw - n); ok = get_n(cb, (size_t)i, v.lf) == (size_t)i && put_n(cb, (size_t)i, of) == (size_t)i; }
    ok = ok && put_n(t.d, t.at, of) == t.at && put_zero(of, raw - t.at);
    if (ok && l) {
        ok = !fseek(v.lf, (long)k, SEEK_SET);
        for (n = 0; ok && n < l->SizeOfRawData; n += i) { i = (int)(l->SizeOfRawData - n > 0x10000 ? 0x10000 : l->SizeOfRawData - n); ok = get_n(cb, (size_t)i, v.lf) == (size_t)i && put_n(cb, (size_t)i, of) == (size_t)i; }
    }
done:
    if (of && fclose(of)) ok = 0;
    free(t.t); free(t.d); free(cb); pe_close(&v);
    return ok;
}
static void (*g_progress)(long, long);
void rexpe_set_progress(void (*fn)(long done, long total)) { g_progress = fn; }
static void (*g_note)(const char *, const char *);
void rexpe_set_note(void (*fn)(const char *what, const char *detail)) { g_note = fn; }
/* the changed image as a new file with one section more: the bytes in memory,
 * the rest of the input file as it is, and the section's len bytes at offset
 * at, filled up to raw */
static int pe_put(PEV *v, const char *infile, const char *outfile, u32 at, const void *data, u32 len, u32 raw)
{
    FILE *of, *f = NULL; int ok; long left = v->size - v->mem; u8 *cb = NULL; size_t k;
    if (v->lf) {                             /* prepared again (rexpe_set_again): the headers, what was read, REX's section */
        int r = pe_writeback(v, outfile);
        if (r != REXPE_OK) return r;
        of = fopen(outfile, "r+b");
        if (!of) return REXPE_ERR_WRITE;
        ok = !fseek(of, (long)at, SEEK_SET) && put_n(data, len, of) == len && put_zero(of, raw - len) && cut_at(of, (long)(at + raw));
        if (fclose(of)) ok = 0;
        return ok ? REXPE_OK : REXPE_ERR_WRITE;
    }
    if (left > 0 && g_keeptail) {
        of = fopen(outfile, "r+b");
        if (!of) return REXPE_ERR_WRITE;
        ok = put_n(v->base, (size_t)v->mem, of) == (size_t)v->mem && !fseek(of, v->size, SEEK_SET) &&
             put_zero(of, at - (u32)v->size) && put_n(data, len, of) == len && put_zero(of, raw - len);
        if (fclose(of)) ok = 0;
        return ok ? REXPE_OK : REXPE_ERR_WRITE;
    }
    if (left > 0) {                          /* (an input that is also the output would be gone by then) */
        const char *a = infile, *b = outfile;
        while (*a && *a == *b) { a++; b++; }
        if (*a == *b || (cb = (u8 *)malloc(0x40000)) == NULL || (f = fopen(infile, "rb")) == NULL || fseek(f, v->mem, SEEK_SET))
            { if (f) fclose(f); free(cb); return REXPE_ERR_WRITE; }
    }
    of = fopen(outfile, "wb");
    if (!of) { if (f) fclose(f); free(cb); return REXPE_ERR_WRITE; }
    ok = put_n(v->base, (size_t)v->mem, of) == (size_t)v->mem;
    for (; ok && left > 0; left -= (long)k) {
        k = left > 0x40000 ? 0x40000 : (size_t)left;
        ok = get_n(cb, k, f) == k && put_n(cb, k, of) == k;
        if (g_progress) g_progress(v->size - left + (long)k, v->size);
    }
    ok = ok && put_zero(of, at - (u32)v->size) && put_n(data, len, of) == len && put_zero(of, raw - len);
    if (fclose(of)) ok = 0;                  /* (a full disk may show only here) */
    if (f) fclose(f);
    free(cb);
    return ok ? REXPE_OK : REXPE_ERR_WRITE;
}

static long rva2off(PEV *v, u32 rva)
{
    int i;
    for (i = 0; i < v->nsec; i++) {
        u32 va = v->sec[i].VirtualAddress;
        u32 sz = v->sec[i].SizeOfRawData;
        if (sz < v->sec[i].VirtualSize) sz = v->sec[i].VirtualSize;
        if (rva >= va && rva < va + sz) {
            /* the zero-filled tail past the file data (all of a UPX0
             * section) is not in the file: GPU-Z 2.72 points there */
            if (rva - va >= v->sec[i].SizeOfRawData) return -1;
            if (v->lf) pe_load(v, i);
            if (v->bad) return -1;
            return (long)v->sec[i].PointerToRawData + (long)(rva - va);
        }
    }
    return -1;
}

/* lazy: n bytes at rva, to look at only.  Not the whole section (Chrome's
 * .text has 230 MB), and nothing of it is written back */
static long pe_peek(PEV *v, u32 rva, u32 n)
{
    int i; u32 at, po;
    if (v->lf) for (i = 0; i < v->nsec; i++) {
        at = rva - v->sec[i].VirtualAddress;
        if (rva < v->sec[i].VirtualAddress || at >= v->sec[i].SizeOfRawData) continue;
        po = v->sec[i].PointerToRawData + at;
        if (v->lz[i]) break;
        if (n > v->sec[i].SizeOfRawData - at || po + n > (u32)v->size) return -1;
        if (!mem_use(v, po, n) || fseek(v->lf, (long)po, SEEK_SET) || get_n(v->base + po, n, v->lf) != n) return -1;
        return (long)po;
    }
    return rva2off(v, rva);
}
/* a growable blob for the new section payload */
typedef struct { u8 *p; u32 len, cap; } BLOB;
static int blob_need(BLOB *b, u32 extra)
{
    if (b->len + extra > b->cap) {
        u32 nc = b->cap ? b->cap * 2 : 256;
        while (nc < b->len + extra) nc *= 2;
        { u8 *np = (u8 *)realloc(b->p, nc); if (!np) return 0; b->p = np; b->cap = nc; }
    }
    return 1;
}
static u32 blob_put(BLOB *b, const void *data, u32 n)
{ u32 at=b->len; if(!blob_need(b,n)) return 0xFFFFFFFF; memcpy(b->p+at,data,n); b->len=at+n; return at; }
static void blob_align(BLOB *b, u32 a)
{ while (b->len % a) { u8 z=0; blob_put(b,&z,1); } }

/*
 * patch_core - redirect imported functions to one or more shim DLLs in a
 * SINGLE pass / SINGLE appended section.  Doing every group at once avoids the
 * fragility of patching an already-patched image repeatedly.
 *
 * Technique per stolen function F (in source descriptor D at slot k):
 *   - repoint D's name-table entry for F at a "keeper" (an import of D we do
 *     NOT steal), which is guaranteed resolvable from D's own DLL, so D binds
 *     cleanly on real Windows;
 *   - append one new descriptor for F's target shim DLL whose FirstThunk reuses
 *     F's original IAT slot, so the shim's F lands exactly where the app calls.
 */
typedef struct { u32 ft_slot, int_off, keeper, rva_name, rva_oft; int grp; char name[96]; } REXSTOLEN;

#include "rexordmap.h"       /* g_ordmap: ordinal -> name (shared with REXCORE) */

/* ws2_32.dll's ordinals (they differ from wsock32.dll's for 10-12: ws2_32
 * has ioctlsocket/inet_addr/inet_ntoa where Winsock 1.1 has inet_addr/
 * inet_ntoa/ioctlsocket).  When ws2_32 is served by WSOCK32.DLL, imports by
 * ordinal are rewritten as imports by these names. */
static const char *const g_ws2ord[152] = {
    0, "accept", "bind", "closesocket", "connect", "getpeername", "getsockname",
    "getsockopt", "htonl", "htons", "ioctlsocket", "inet_addr", "inet_ntoa", "listen",
    "ntohl", "ntohs", "recv", "recvfrom", "select", "send", "sendto", "setsockopt",
    "shutdown", "socket",
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,                    /* 24-50 */
    "gethostbyaddr", "gethostbyname", "getprotobyname", "getprotobynumber",
    "getservbyname", "getservbyport", "gethostname",
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, /* 58-100 */
    "WSAAsyncSelect", "WSAAsyncGetHostByAddr", "WSAAsyncGetHostByName",
    "WSAAsyncGetProtoByNumber", "WSAAsyncGetProtoByName", "WSAAsyncGetServByPort",
    "WSAAsyncGetServByName", "WSACancelAsyncRequest", "WSASetBlockingHook",
    "WSAUnhookBlockingHook", "WSAGetLastError", "WSASetLastError",
    "WSACancelBlockingCall", "WSAIsBlocking", "WSAStartup", "WSACleanup",
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,              /* 117-150 */
    "__WSAFDIsSet"
};
static int ieq(const char *a, const char *b);
static const char *ord_name(const char *dll, u32 ord)
{
    int i;
    for (i = 0; i < (int)(sizeof g_ordmap / sizeof g_ordmap[0]); i++)
        if (g_ordmap[i].ord == ord && ieq(dll, g_ordmap[i].dll)) return g_ordmap[i].name;
    return NULL;
}

static int ieq(const char *a, const char *b)
{
    for (;; a++, b++) {
        int x = (unsigned char)*a, y = (unsigned char)*b;
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return 0;
        if (!x) return 1;
    }
}

int rexpe_patch_groups(const char *infile, const char *outfile,
                       const rexpe_group *groups, int ngroups,
                       int *nredir, char *err, int errsz)
{
    return rexpe_patch_ex(infile, outfile, groups, ngroups, NULL, 0, nredir, NULL, err, errsz);
}

int rexpe_patch_ex(const char *infile, const char *outfile,
                   const rexpe_group *groups, int ngroups,
                   const char *const (*ren)[2], int nren,
                   int *nredir, int *nrenamed, char *err, int errsz)
{
    return rexpe_patch_ex2(infile, outfile, groups, ngroups, ren, nren,
                           NULL, 0, nredir, nrenamed, err, errsz);
}

/* case-insensitive match; a pattern ending in '*' matches any name with
 * that prefix (e.g. "api-ms-win-core-*") */
static int iwild(const char *name, const char *pat)
{
    for (;; name++, pat++) {
        int x = (unsigned char)*name, y = (unsigned char)*pat;
        if (y == '*' && pat[1] == 0) return 1;
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return 0;
        if (!x) return 1;
    }
}

/* ---- PEB fix-up (Windows 9x) -------------------------------------------
 * On NT, fs:[30h] is the PEB.  On Windows 9x the same TIB slot holds the
 * process database, whose fields mean something else (offset 18h, the
 * process heap, happens to match; 10h - the NT ProcessParameters - does
 * not).  With the fix-up on, every "mov r32, fs:[30h]" of a code section is
 * rewritten to "mov r32, [slot]" + nop, where slot is the IAT entry of an
 * import of REXCORE!RexPeb - an NT-layout PEB that REXCORE keeps for the
 * process - and the new absolute address gets a base relocation. */
static int g_pebfix = 0;
void rexpe_set_pebfix(int on) { g_pebfix = on; }

/* ---- IAT relocation (loaders that bind by FirstThunk) --------------------
 * The slot-sharing technique above relies on the loader reading import names
 * from OriginalFirstThunk.  Windows NT 3.1's loader binds from FirstThunk -
 * the IAT itself - so a shared slot would be resolved against both DLLs.  In
 * this mode (32-bit images) the import directory is rebuilt from scratch:
 * every descriptor gets its own null-terminated name table and IAT in .rex,
 * the stolen functions one descriptor per target DLL, and a small
 * position-independent stub - the new entry point, and the first TLS callback
 * when there is one - copies the bound addresses into the image's original
 * IAT slots (which the code calls through) before any of its code runs. */
static int g_iatrel = 0;
void rexpe_set_iatrel(int on) { g_iatrel = on; }
static const char *const *g_dkeep; static int g_ndkeep;
void rexpe_set_delay_keep(const char *const *names, int n) { g_dkeep = names; g_ndkeep = n; }

/* The version Windows writes into the PEB (0A4h major, 0A8h minor, 0ACh build,
 * 0B0h platform) is the real one, while a program asks GetVersion and gets what
 * the compatibility mode says.  Code that reads the PEB for it gets two answers
 * that do not fit together.  Measured: e3k's Firefox 153.10 brings its own
 * thread-local storage for Windows before 6.0 (as YY-Thunks has it), found the
 * index REXCORE had given its xul.dll already, did nothing at the start, and
 * copied "0 * 4 - 4" bytes at the next thread's: the program was gone without a
 * word.  Changing the PEB itself is no way, Windows' own DLLs read it.  So a
 * place that loads the PEB's address and reads one of these fields with its very
 * next instruction gets REXCORE!RexPebV: a copy of the PEB with the version the
 * program is told.  On Windows 9x (g_pebfix) every load of the PEB is changed as
 * before, now also the one by "mov r32, fs:[18h]; mov r32, [r32+30h]". */
static int peb_verfield(const u8 *p, u32 len, u32 k, u8 r)
{
    if (k < len && p[k] == 0x66) k++;
    if (k + 1 < len && p[k] == 0x0F && p[k+1] == 0xB7) k += 2;                                    /* movzx */
    else if (k < len && (p[k] == 0x83 || p[k] == 0x81 || p[k] == 0x8B || p[k] == 0x3B || p[k] == 0x39 || p[k] == 0xFF)) k++;     /* cmp, mov, push */
    else return 0;
    return k + 5 <= len && (p[k] & 0xC7) == (0x80 | r) && !p[k+2] && !p[k+3] && !p[k+4] &&
           (p[k+1] == 0xA4 || p[k+1] == 0xA8 || p[k+1] == 0xAC || p[k+1] == 0xB0);
}
typedef struct { u32 rva; int kind; } PEBSITE;     /* bit 0: 64 8B /r, else 64 A1; bit 1: by way of fs:[18h], 3 bytes more */

static int scan_peb(PEV *v, PEBSITE *out, int cap)
{
    int z, n = 0;
    for (z = 0; z < v->nsec; z++) {
        SECH *sh = &v->sec[z]; u32 k, len;
        u8 *p;
        if (!(sh->Characteristics & 0x20000000UL)) continue;      /* MEM_EXECUTE */
        if (sh->PointerToRawData + sh->SizeOfRawData > (u32)v->size) continue;
        p = v->base + sh->PointerToRawData;
        len = sh->SizeOfRawData;
        if (sh->VirtualSize && sh->VirtualSize < len) len = sh->VirtualSize;
        for (k = 0; k + 7 <= len && n < cap; k++) {
            u32 l; u8 r; int two = 0;
            if (p[k] != 0x64) continue;
            if (p[k+1] == 0xA1) { l = 6; r = 0; }
            else if (p[k+1] == 0x8B && (p[k+2] & 0xC7) == 0x05) { l = 7; r = (u8)((p[k+2] >> 3) & 7); }
            else continue;
            if (p[k+l-3] || p[k+l-2] || p[k+l-1]) continue;
            if (p[k+l-4] == 0x18) {
                if (r == 4 || k + l + 3 > len || p[k+l] != 0x8B || p[k+l+1] != (u8)(0x40 | (r << 3) | r) || p[k+l+2] != 0x30) continue;
                two = 1;
            } else if (p[k+l-4] != 0x30) continue;
            if (!g_pebfix && (r == 4 || !peb_verfield(p, len, k + l + (two ? 3 : 0), r))) continue;
            out[n].rva = sh->VirtualAddress + k; out[n].kind = (l == 7) | (two << 1); n++;
            k += l + (two ? 3 : 0) - 1;
        }
    }
    return n;
}


/* With the PEB fix-up also: "mov r32, fs:[18h]; mov r32, [r32+0E0Ch]" (the same
 * register twice) reads TEB.DeallocationStack, the low end of the thread's stack
 * reservation, which NT has at TEB+0E0Ch.  Windows 9x's TIB is part of a much
 * smaller thread database: the read lands in other data of the system heap (V8 in
 * Electron 44 took 81B0A660h there as the stack's limit and stopped at a CHECK on
 * Windows 95).  The pair becomes "xor r32, r32" + nops: no value, which is what such
 * code then has to cope with (V8 works the limit out from the stack base instead). */
static int fix_tebdealloc(PEV *v)
{
    int z, n = 0;
    for (z = 0; z < v->nsec; z++) {
        SECH *sh = &v->sec[z]; u32 k, len; u8 *p;
        if (!(sh->Characteristics & 0x20000000UL)) continue;      /* MEM_EXECUTE */
        if (sh->PointerToRawData + sh->SizeOfRawData > (u32)v->size) continue;
        p = v->base + sh->PointerToRawData;
        len = sh->SizeOfRawData;
        if (sh->VirtualSize && sh->VirtualSize < len) len = sh->VirtualSize;
        for (k = 0; k + 13 <= len; k++) {
            u8 r, m2;
            if (p[k] != 0x64 || p[k+1] != 0x8B || (p[k+2] & 0xC7) != 0x05) continue;
            if (p[k+3] != 0x18 || p[k+4] || p[k+5] || p[k+6]) continue;
            r = (u8)((p[k+2] >> 3) & 7); m2 = p[k+8];
            if (r == 4 || p[k+7] != 0x8B || m2 != (u8)(0x80 | (r << 3) | r)) continue;
            if (p[k+9] != 0x0C || p[k+10] != 0x0E || p[k+11] || p[k+12]) continue;
            p[k] = 0x31; p[k+1] = (u8)(0xC0 | (r << 3) | r);
            memset(p + k + 2, 0x90, 11);
            n++; k += 12;
        }
    }
    return n;
}

/* With the PEB fix-up also: the fields of the thread block (TEB) that only
 * Windows NT has.  ReactOS's OLE32 and RPCRT4 keep what they know of a thread
 * there ("mov r32, fs:[18h]", then [r32+0F80h] ReservedForOle, [r32+0F1Ch]
 * ReservedForNtRpc).  Windows 9x's block (TIB) is a part of the kernel's thread
 * object, a few hundred bytes in the system's shared heap: such a read got some
 * pointer of other data (measured on Windows 95 with CrystalDiskMark's setup:
 * CoInitialize walked it as the list of its "initialize spies" and faulted), and
 * a write put one into it.  The load becomes "call stub" (5 of its 6 or 7 bytes,
 * position independent, no relocation), and the stub leaves in that register
 * what REXCORE!RexTeb answers: a page of the thread's own with the fields of a
 * TEB.  All other registers and the flags stay as they are.  Loads whose fields
 * are those every Windows has (0 to 18h) are left alone. */
typedef struct { u32 rva; u8 reg, len; } TEBSITE;
static int scan_teb(PEV *v, TEBSITE *out, int cap)
{
    int z, n = 0;
    for (z = 0; z < v->nsec; z++) {
        SECH *sh = &v->sec[z]; u32 k, len; u8 *p;
        if (!(sh->Characteristics & 0x20000000UL)) continue;      /* MEM_EXECUTE */
        if (sh->PointerToRawData + sh->SizeOfRawData > (u32)v->size) continue;
        p = v->base + sh->PointerToRawData;
        len = sh->SizeOfRawData;
        if (sh->VirtualSize && sh->VirtualSize < len) len = sh->VirtualSize;
        for (k = 0; k + 14 <= len && n < cap; k++) {
            u32 l, q, end; u8 r;
            if (p[k] != 0x64) continue;
            if (p[k+1] == 0xA1) { l = 6; r = 0; }
            else if (p[k+1] == 0x8B && (p[k+2] & 0xC7) == 0x05) { l = 7; r = (u8)((p[k+2] >> 3) & 7); }
            else continue;
            if (p[k+l-4] != 0x18 || p[k+l-3] || p[k+l-2] || p[k+l-1] || r == 4) continue;
            if (p[k+l] == 0x8B && p[k+l+1] == (u8)(0x40 | (r << 3) | r) && p[k+l+2] == 0x30) continue;      /* scan_peb's */
            end = k + l + 20; if (end + 5 > len) end = len - 5;
            for (q = k + l + 1; q <= end; q++) {                  /* a ModRM byte [r + disp32] with one of the two */
                if ((p[q] & 0xC7) != (0x80 | r) || p[q+2] != 0x0F || p[q+3] || p[q+4]) continue;
                if (p[q+1] != 0x80 && p[q+1] != 0x1C) continue;
                out[n].rva = sh->VirtualAddress + k; out[n].reg = r; out[n].len = (u8)l; n++;
                break;
            }
            k += l - 1;
        }
    }
    return n;
}
/* the stub for register r: secVA + bl->len; slot: RVA of the bound address of RexTeb */
static u32 emit_tebstub(BLOB *bl, u32 secVA, int r, u32 slot)
{
    u8 c[20]; int k = 0; u32 at = secVA + bl->len, next, d;
    if (r) c[k++] = 0x50;                                            /* push eax        */
    c[k++] = 0xE8; c[k++] = 0; c[k++] = 0; c[k++] = 0; c[k++] = 0;   /* call $+5        */
    next = at + (u32)k; d = slot - next;
    c[k++] = 0x58;                                                   /* pop eax         */
    c[k++] = 0xFF; c[k++] = r ? 0x90 : 0xA0; memcpy(c + k, &d, 4); k += 4;   /* call / jmp [eax+d] */
    if (r) { c[k++] = 0x89; c[k++] = (u8)(0xC0 | r); c[k++] = 0x58; c[k++] = 0xC3; }   /* mov r,eax ; pop eax ; ret */
    blob_put(bl, c, (u32)k);
    return at;
}

typedef struct { u32 oldslot, newslot; } IATMAP;

/* The copy routine, run once (a flag in .rex) before any of the image's
 * code:
 *   - zero the uninitialised tail (VirtualSize beyond SizeOfRawData) of
 *     each section: Windows NT 3.1's image loader fills it with the file
 *     bytes that follow the section instead of zeros; the TLS index slot the
 *     loader has already written is kept;
 *   - copy the bound addresses into the original IAT slots.
 * Position independent (call $+5 / pop ebx gives the image base). */
static u32 emit_copy(BLOB *bl, u32 secVA, u32 tab, u32 n, u32 ztab, u32 nz, u32 flag, u32 keep)
{
    u8 c[160]; int k = 0, jne_at, jz_at, z_at; u32 at = secVA + bl->len, l1, one = 1;
    long rel;
    c[k++] = 0x60;                                                    /* pushad          */
    c[k++] = 0xE8; c[k++] = 0; c[k++] = 0; c[k++] = 0; c[k++] = 0;    /* call $+5        */
    l1 = at + (u32)k;
    c[k++] = 0x5B;                                                    /* pop ebx         */
    c[k++] = 0x81; c[k++] = 0xEB; memcpy(c + k, &l1, 4); k += 4;      /* sub ebx, L1     */
    c[k++] = 0x83; c[k++] = 0xBB; memcpy(c + k, &flag, 4); k += 4; c[k++] = 0;   /* cmp [ebx+flag],0 */
    c[k++] = 0x0F; c[k++] = 0x85; jne_at = k; k += 4;                 /* jne done        */
    c[k++] = 0xC7; c[k++] = 0x83; memcpy(c + k, &flag, 4); k += 4; memcpy(c + k, &one, 4); k += 4;
    c[k++] = 0x8B; c[k++] = 0x93; memcpy(c + k, &keep, 4); k += 4;    /* mov edx,[ebx+keep] */
    c[k++] = 0x8D; c[k++] = 0xB3; memcpy(c + k, &ztab, 4); k += 4;    /* lea esi,[ebx+ztab] */
    c[k++] = 0xBD; memcpy(c + k, &nz, 4); k += 4;                     /* mov ebp, nz     */
    c[k++] = 0x85; c[k++] = 0xED;                                     /* test ebp, ebp   */
    c[k++] = 0x74; jz_at = k; k++;                                    /* jz zdone        */
    z_at = k;
    c[k++] = 0x8B; c[k++] = 0x3E;                                     /* Z: mov edi,[esi] */
    c[k++] = 0x01; c[k++] = 0xDF;                                     /* add edi, ebx    */
    c[k++] = 0x8B; c[k++] = 0x4E; c[k++] = 0x04;                      /* mov ecx,[esi+4] */
    c[k++] = 0x31; c[k++] = 0xC0;                                     /* xor eax, eax    */
    c[k++] = 0xFC;                                                    /* cld             */
    c[k++] = 0xF3; c[k++] = 0xAA;                                     /* rep stosb       */
    c[k++] = 0x83; c[k++] = 0xC6; c[k++] = 0x08;                      /* add esi, 8      */
    c[k++] = 0x4D;                                                    /* dec ebp         */
    c[k++] = 0x75; c[k] = (u8)(0x100 - (k + 1 - z_at)); k++;          /* jnz Z           */
    c[jz_at] = (u8)(k - (jz_at + 1));
    c[k++] = 0x89; c[k++] = 0x93; memcpy(c + k, &keep, 4); k += 4;    /* zdone: mov [ebx+keep],edx */
    c[k++] = 0x8D; c[k++] = 0xB3; memcpy(c + k, &tab, 4); k += 4;     /* lea esi,[ebx+tab] */
    c[k++] = 0xB9; memcpy(c + k, &n, 4); k += 4;                      /* mov ecx, n      */
    c[k++] = 0xE3; c[k++] = 17;                                       /* jecxz done      */
    c[k++] = 0x8B; c[k++] = 0x06;                                     /* L: mov eax,[esi] */
    c[k++] = 0x8B; c[k++] = 0x56; c[k++] = 0x04;                      /* mov edx,[esi+4] */
    c[k++] = 0x8B; c[k++] = 0x14; c[k++] = 0x13;                      /* mov edx,[ebx+edx] */
    c[k++] = 0x89; c[k++] = 0x14; c[k++] = 0x03;                      /* mov [ebx+eax],edx */
    c[k++] = 0x83; c[k++] = 0xC6; c[k++] = 0x08;                      /* add esi, 8      */
    c[k++] = 0x49;                                                    /* dec ecx         */
    c[k++] = 0x75; c[k++] = (u8)(0x100 - 17);                         /* jnz L           */
    rel = (long)k - (long)(jne_at + 4);
    memcpy(c + jne_at, &rel, 4);
    c[k++] = 0x61;                                                    /* done: popad     */
    c[k++] = 0xC3;                                                    /* ret             */
    blob_put(bl, c, (u32)k);
    return at;
}

/* call copy; then jmp target (rel32), or - target 0 - "mov eax,1; ret 0Ch" */
static u32 emit_entry(BLOB *bl, u32 secVA, u32 copy, u32 target)
{
    u8 c[16]; int k = 0; u32 at = secVA + bl->len; long rel;
    rel = (long)copy - (long)(at + 5);
    c[k++] = 0xE8; memcpy(c + k, &rel, 4); k += 4;
    if (target) {
        rel = (long)target - (long)(at + (u32)k + 5);
        c[k++] = 0xE9; memcpy(c + k, &rel, 4); k += 4;
    } else {
        c[k++] = 0xB8; c[k++] = 1; c[k++] = 0; c[k++] = 0; c[k++] = 0;
        c[k++] = 0xC2; c[k++] = 0x0C; c[k++] = 0;
    }
    blob_put(bl, c, (u32)k);
    return at;
}

/* Newer compilers put the security cookie into .rdata: Windows 8 and later set it
 * while the image is made, older systems leave it to the program's own start code,
 * which writes to it like to any other variable.  Its page becomes writable. */
static void split_writable(PEV *v, int q, u32 lo, u32 hi);
static void cookie_open(PEV *v)
{
    u32 off = v->is64 ? 88 : 60, sz = v->is64 ? 8 : 4, rva; long o; int i; u8 *b;
    if (v->nrva <= 10 || !v->dd[10].VirtualAddress || (o = pe_peek(v, v->dd[10].VirtualAddress, off + sz)) < 0) return;
    b = v->base + o; if (*(u32 *)b < off + sz) return;
    if (v->is64) { u32 lo = *(u32 *)(b + off), hi = *(u32 *)(b + off + 4), bl = *(u32 *)(v->opt + 24), bh = *(u32 *)(v->opt + 28); if (!lo && !hi) return; rva = lo - bl; if (hi - bh - (lo < bl)) return; }
    else { if (!*(u32 *)(b + off)) return; rva = *(u32 *)(b + off) - *(u32 *)(v->opt + 28); }
    for (i = 0; i < v->nsec; i++) if (rva >= v->sec[i].VirtualAddress && rva - v->sec[i].VirtualAddress < (v->sec[i].VirtualSize ? v->sec[i].VirtualSize : v->sec[i].SizeOfRawData)) { split_writable(v, i, rva, rva + sz); return; }
}
/* The common language runtime refuses an image with a section marked as code
 * and writable at once (PEDecoder::CheckNTHeaders; System.Data.dll of .NET
 * 2.0 on NT 3.1: "DLL initialization routine failed").  Made writable for
 * its import address table, such a section is one of data - the execute bit
 * says what may run. */
static void cor_sections(PEV *v, int n)
{
    int i;
    if (v->nrva <= 14 || !v->dd[14].VirtualAddress) return;
    for (i = 0; i < n; i++)
        if ((v->sec[i].Characteristics & (SCN_WRITE | SCN_CODE)) == (SCN_WRITE | SCN_CODE))
            v->sec[i].Characteristics = (v->sec[i].Characteristics & ~SCN_CODE) | SCN_IDATA;
}
/* Make the pages [lo, hi) of section q writable.  When the section is not
 * writable already and its other pages can stay as they are (4 KB section
 * alignment, room in the headers), it is split at page boundaries into up to
 * three sections of the same name - only the middle one writable; RVAs do
 * not change.  A whole-section IMAGE_SCN_MEM_WRITE would be seen by code
 * that asks whether its data is read-only: MSVC's run-time initialises
 * floating point only when _FPinit lies in a non-writable section
 * (_IsNonwritableInCurrentImage) - CPU-Z, with .rdata made writable, stopped
 * with R6002 "floating point support not loaded" (exit code 255). */
static void split_writable(PEV *v, int q, u32 lo, u32 hi)
{
    SECH s = v->sec[q], part[3]; u32 va = s.VirtualAddress, vs = s.VirtualSize ? s.VirtualSize : s.SizeOfRawData;
    u32 cut[4]; int n = 0, i, k;
    if (s.Characteristics & SCN_WRITE) return;
    lo &= ~0xFFFu; hi = alignup(hi, 0x1000);
    if (v->secalign != 0x1000 || (v->filealign && 0x1000 % v->filealign) || lo < va) lo = va;
    if (v->secalign != 0x1000 || (v->filealign && 0x1000 % v->filealign) || hi > va + vs) hi = va + vs;
    cut[0] = va; cut[1] = lo; cut[2] = hi; cut[3] = va + vs;
    for (i = 0; i < 3; i++) {
        u32 a = cut[i], b = cut[i + 1], ro, rs;
        if (a >= b) continue;
        part[n] = s;
        part[n].VirtualAddress = a;
        part[n].VirtualSize = b - a;
        ro = a - va;                                         /* raw data of this part */
        rs = ro < s.SizeOfRawData ? s.SizeOfRawData - ro : 0;
        if (i < 2 && rs > b - a) rs = b - a;
        part[n].SizeOfRawData = rs;
        part[n].PointerToRawData = rs ? s.PointerToRawData + ro : 0;
        if (i == 1) part[n].Characteristics |= SCN_WRITE;
        n++;
    }
    /* room for the extra headers and, later, REX's own section */
    if (n <= 1 || v->headers_end + (u32)(n - 1 + 1) * sizeof(SECH) > v->sizeofheaders || v->nsec + n - 1 > 90) {
        v->sec[q].Characteristics |= SCN_WRITE;
        return;
    }
    if (v->lf) {                             /* lazy: what has been read is counted by section */
        pe_load(v, q);
        for (k = v->nsec - 1; k > q; k--) if (k + n - 1 < (int)sizeof v->lz) v->lz[k + n - 1] = v->lz[k];
        for (k = 1; k < n; k++) v->lz[q + k] = v->lz[q];
        if (v->rsec > q + 1) v->rsec += n - 1;
    }
    memmove(v->sec + q + n, v->sec + q + 1, (size_t)(v->nsec - q - 1) * sizeof(SECH));
    for (k = 0; k < n; k++) v->sec[q + k] = part[k];
    v->nsec += n - 1;
    v->fh->NumberOfSections = (u16)v->nsec;
    v->headers_end += (u32)(n - 1) * sizeof(SECH);
}

/* The same for a .NET assembly with machine code (C++/CLI).  The common
 * language runtime takes it only when its metadata lies within one section and
 * its CLR header in one that is not writable (PEDecoder::CheckCorHeader;
 * System.Transactions.dll, CustomMarshalers.dll: "DLL initialization routine
 * failed", 0x8007045A) - the section with the import address table, for most.
 * So its sections stay as they are: every import address is bound in REX's own
 * section, and this routine, run in the copy routine's place, opens the pages
 * with VirtualProtect (bound at vp; the old protection goes to spare) before
 * it goes on to the copy.
 * Every other image has its pages opened this way, too, and its section headers
 * left alone: the pages of the addresses hold constants as well, and Visual
 * C++'s start code goes on only when some of them lie in a section that is not
 * writable (AOMEI's UserMgr.dll, whose imports take 214h bytes, answered FALSE
 * from its start on NT 3.1: "DLL initialization routine failed"). */
static u32 emit_open(BLOB *bl, u32 secVA, const u32 (*rg)[2], int nrg, u32 vp, u32 flag, u32 spare, u32 copy)
{
    u8 c[300]; int k = 0, i, jne_at; u32 at = secVA + bl->len, l1; long rel;
    c[k++] = 0x60;                                                    /* pushad          */
    c[k++] = 0xE8; c[k++] = 0; c[k++] = 0; c[k++] = 0; c[k++] = 0;    /* call $+5        */
    l1 = at + (u32)k;
    c[k++] = 0x5B;                                                    /* pop ebx         */
    c[k++] = 0x81; c[k++] = 0xEB; memcpy(c + k, &l1, 4); k += 4;      /* sub ebx, L1     */
    c[k++] = 0x83; c[k++] = 0xBB; memcpy(c + k, &flag, 4); k += 4; c[k++] = 0;   /* cmp [ebx+flag],0 */
    c[k++] = 0x0F; c[k++] = 0x85; jne_at = k; k += 4;                 /* jne done        */
    for (i = 0; i < nrg; i++) {
        c[k++] = 0x8D; c[k++] = 0x83; memcpy(c + k, &spare, 4); k += 4;      /* lea eax,[ebx+spare] */
        c[k++] = 0x50;                                                /* push eax        */
        c[k++] = 0x6A; c[k++] = 0x40;                                 /* push PAGE_EXECUTE_READWRITE */
        c[k++] = 0x68; memcpy(c + k, &rg[i][1], 4); k += 4;           /* push length     */
        c[k++] = 0x8D; c[k++] = 0x83; memcpy(c + k, &rg[i][0], 4); k += 4;   /* lea eax,[ebx+rva] */
        c[k++] = 0x50;                                                /* push eax        */
        c[k++] = 0xFF; c[k++] = 0x93; memcpy(c + k, &vp, 4); k += 4;  /* call [ebx+vp]   */
    }
    rel = (long)k - (long)(jne_at + 4);
    memcpy(c + jne_at, &rel, 4);
    c[k++] = 0x61;                                                    /* done: popad     */
    rel = (long)copy - (long)(at + (u32)k + 5);
    c[k++] = 0xE9; memcpy(c + k, &rel, 4); k += 4;                    /* jmp copy        */
    blob_put(bl, c, (u32)k);
    return at;
}
static int build_iatrel(PEV *v, BLOB *bl, u32 secVA, IMPD *desc, int ndesc, u32 rva_k32, u32 rva_ph,
                        REXSTOLEN *st, int ns, const int *dfirst, const int *dlast,
                        const short *rento, const u32 *rva_ren,
                        const unsigned char *allstolen,
                        const rexpe_group *groups, int ngroups, const u32 *rva_dll,
                        int npre, const unsigned char *preskip, u32 (*rva_pre)[3],
                        int npeb, const u32 *rva_pebslot,
                        u32 *impdir_rva, u32 *impdir_sz)
{
    IMPD *nd; int nnd = 0, i, g, s, nmap = 0, total = 0, z;
    IATMAP *map; u32 *raws; u32 ftlo = 0xFFFFFFFFu, fthi = 0, tab, copy, ep, ib, ztab, nz = 0, flag, keep;
    unsigned char premerged[16];
    int cor = v->nrva > 14 && v->dd[14].VirtualAddress != 0, nrg = 0, vpmap = -1; u32 rg[8][2], vpname = 0;      /* emit_open */
    blob_align(bl, 4); vpname = secVA + bl->len; blob_put(bl, "\0\0VirtualProtect", 17); blob_align(bl, 4);
    for (i = 0; i < ndesc; i++) {
        u32 nr = desc[i].OriginalFirstThunk ? desc[i].OriginalFirstThunk : desc[i].FirstThunk;
        long no = rva2off(v, nr); int k;
        if (no < 0) continue;
        for (k = 0; *(u32 *)(v->base + no + (long)k * 4); k++) total++;
    }
    memset(premerged, 0, sizeof premerged);
    nd   = (IMPD *)calloc((size_t)ndesc + (size_t)ngroups + (size_t)npre + 4, sizeof(IMPD));
    map  = (IATMAP *)calloc((size_t)total + 17, sizeof(IATMAP));
    raws = (u32 *)calloc((size_t)total + 17, sizeof(u32));
    if (!nd || !map || !raws) { free(nd); free(map); free(raws); return -1; }
#define NEWARRAYS(cnt, dllname) do {                                           \
        u32 o_, f_; int q_;                                                    \
        blob_align(bl, 4);                                                     \
        o_ = secVA + bl->len; blob_put(bl, raws, (u32)(cnt) * 4);              \
        { u32 zz = 0; blob_put(bl, &zz, 4); }                                  \
        f_ = secVA + bl->len; blob_put(bl, raws, (u32)(cnt) * 4);              \
        { u32 zz = 0; blob_put(bl, &zz, 4); }                                  \
        for (q_ = 0; q_ < (cnt); q_++) map[nmap0 + q_].newslot = f_ + (u32)q_ * 4; \
        if (f_ < ftlo) ftlo = f_;                                              \
        if (f_ + (u32)(cnt) * 4 + 4 > fthi) fthi = f_ + (u32)(cnt) * 4 + 4;    \
        nd[nnd].OriginalFirstThunk = o_; nd[nnd].FirstThunk = f_;              \
        nd[nnd].Name = (dllname); nnd++;                                       \
    } while (0)
    /* the original descriptors stay as they are (their IAT is where the
     * code calls, and what programs that inspect their own import table -
     * Firefox's DLL interceptor - expect); a stolen entry's name becomes the
     * descriptor's keeper in BOTH its name table and the on-disk IAT, so a
     * loader that binds from either finds only resolvable names.
     * NT 3.1's loader binds only the first descriptor of a DLL name: the
     * descriptors that end up with the same name (the API-set contracts all
     * renamed to ucrtbase.dll, say) are merged into one new descriptor whose
     * slots the stub copies; a descriptor whose every import went to a shim
     * is dropped (its slots are all copied too). */
    {
        const char **fname = (const char **)calloc((size_t)ndesc + 1, sizeof(char *));
        u32 *fnrva = (u32 *)calloc((size_t)ndesc + 1, sizeof(u32));
        unsigned char *done = (unsigned char *)calloc((size_t)ndesc + 1, 1);
        if (!fname || !fnrva || !done) { free(fname); free(fnrva); free(done); free(nd); free(map); free(raws); return -1; }
        for (i = 0; i < ndesc; i++) {
            u32 r = rento[i] >= 0 ? rva_ren[(int)rento[i]] : desc[i].Name;
            fnrva[i] = r;
            if (r >= secVA) fname[i] = (const char *)(bl->p + (r - secVA));
            else { long o = rva2off(v, r); fname[i] = o >= 0 ? (const char *)(v->base + o) : ""; }
            for (s = dfirst[i]; s < dlast[i]; s++) {     /* keepers in OFT and on-disk IAT */
                u32 ph = st[s].keeper ? st[s].keeper : rva_ph;
                long fo = rva2off(v, st[s].ft_slot);
                *(u32 *)(v->base + st[s].int_off) = ph;
                if (fo >= 0) *(u32 *)(v->base + fo) = ph;
            }
        }
        /* a descriptor named like a shim group (a missing DLL renamed to
         * REXSHIM.DLL) joins that group's descriptor below */
        for (i = 0; i < ndesc; i++)
            for (g = 0; g < ngroups; g++)
                if (!allstolen[i] && ieq(fname[i], groups[g].dll)) { done[i] = (unsigned char)(2 + g); break; }
        for (i = 0; i < ndesc; i++) {
            int j, dup = 0;
            if (done[i] || allstolen[i]) continue;
            for (j = i + 1; j < ndesc; j++) if (!allstolen[j] && ieq(fname[i], fname[j])) dup = 1;
            if (!dup && !cor && !(vpmap < 0 && ieq(fname[i], "KERNEL32.DLL"))) {       /* unique: kept in place (KERNEL32's gets VirtualProtect: NT 3.1 binds one descriptor of a name) */
                nd[nnd] = desc[i];
                nd[nnd].Name = fnrva[i];
                nd[nnd].TimeDateStamp = 0; nd[nnd].ForwarderChain = 0;
                nnd++;
                done[i] = 1;
                continue;
            }
            {   /* merge every descriptor of this name, minus stolen entries */
                int cnt = 0, nmap0 = nmap;
                for (j = i; j < ndesc; j++) {
                    u32 nr; long no; int k;
                    if (done[j] || allstolen[j] || !ieq(fname[i], fname[j])) continue;
                    done[j] = 1;
                    nr = desc[j].OriginalFirstThunk ? desc[j].OriginalFirstThunk : desc[j].FirstThunk;
                    no = rva2off(v, nr);
                    if (no < 0) continue;
                    for (k = 0; ; k++) {
                        u32 raw = *(u32 *)(v->base + no + (long)k * 4), slot = desc[j].FirstThunk + (u32)k * 4;
                        int stolen = 0;
                        if (!raw) break;
                        for (s = dfirst[j]; s < dlast[j]; s++) if (st[s].ft_slot == slot) { stolen = 1; break; }
                        if (stolen) continue;
                        raws[cnt++] = raw; map[nmap++].oldslot = slot;
                    }
                }
                if (cnt && vpmap < 0 && ieq(fname[i], "KERNEL32.DLL")) { vpmap = nmap; raws[cnt++] = vpname; map[nmap++].oldslot = 0; }
                if (cnt) NEWARRAYS(cnt, fnrva[i]);
            }
        }
        /* one descriptor per target DLL: the stolen functions plus the
         * remaining entries of descriptors already named like it */
        /* groups that name the same DLL (REXSHIM's API list and its bulk
         * list) share ONE descriptor: NT 3.1 binds only the first of a name,
         * and a second one's slots would be copied unbound (name RVAs) */
        for (g = 0; g < ngroups; g++) {
            int cnt = 0, nmap0 = nmap, g0 = 0;
            for (g0 = 0; g0 < g; g0++) if (ieq(groups[g0].dll, groups[g].dll)) break;
            if (g0 < g) continue;                        /* merged into group g0 */
            for (s = 0; s < ns; s++)
                if (ieq(groups[st[s].grp].dll, groups[g].dll)) { raws[cnt++] = st[s].rva_name; map[nmap++].oldslot = st[s].ft_slot; }
            for (i = 0; i < ndesc; i++) {
                u32 nr; long no; int k;
                if (done[i] < 2 || !ieq(groups[done[i] - 2].dll, groups[g].dll)) continue;
                nr = desc[i].OriginalFirstThunk ? desc[i].OriginalFirstThunk : desc[i].FirstThunk;
                no = rva2off(v, nr);
                if (no < 0) continue;
                for (k = 0; ; k++) {
                    u32 raw = *(u32 *)(v->base + no + (long)k * 4), slot = desc[i].FirstThunk + (u32)k * 4;
                    int stolen = 0;
                    if (!raw) break;
                    for (s = dfirst[i]; s < dlast[i]; s++) if (st[s].ft_slot == slot) { stolen = 1; break; }
                    if (stolen) continue;
                    raws[cnt++] = raw; map[nmap++].oldslot = slot;
                }
            }
            /* a single function asked of the same DLL (REXCORE!RexTlsEntry for
             * a DLL with thread-local storage) joins this descriptor too - a
             * second descriptor of the name would stay unbound on NT 3.1 */
            for (i = 0; i < npre && i < 16; i++) {
                const char *pn; u32 hn;
                if (preskip[i] || premerged[i] || rva_pre[i][0] < secVA || rva_pre[i][1] < secVA) continue;
                pn = (const char *)(bl->p + (rva_pre[i][0] - secVA));
                if (!ieq(pn, groups[g].dll)) continue;
                hn = *(u32 *)(bl->p + (rva_pre[i][1] - secVA));
                raws[cnt++] = hn; map[nmap++].oldslot = rva_pre[i][2];
                premerged[i] = 1;
            }
            if (cnt) NEWARRAYS(cnt, rva_dll[g]);
        }
        if (vpmap < 0) { int nmap0 = nmap; vpmap = nmap; raws[0] = vpname; map[nmap++].oldslot = 0; NEWARRAYS(1, rva_k32); }
        free(fname); free(fnrva); free(done);
    }
#undef NEWARRAYS
    /* preloads and the RexPeb slot keep their own arrays (nothing to copy) */
    for (i = 0; i < npre; i++) {
        if (preskip[i] || (i < 16 && premerged[i])) continue;
        nd[nnd].OriginalFirstThunk = rva_pre[i][1]; nd[nnd].FirstThunk = rva_pre[i][2];
        nd[nnd].Name = rva_pre[i][0]; nnd++;
    }
    if (npeb) {
        nd[nnd].OriginalFirstThunk = rva_pebslot[1]; nd[nnd].FirstThunk = rva_pebslot[2];
        nd[nnd].Name = rva_pebslot[0]; nnd++;
    }
    /* copy table + stubs */
    blob_align(bl, 4);
    tab = secVA + bl->len;
    for (z = 0, i = 0; z < nmap; z++) if (map[z].oldslot) { blob_put(bl, &map[z].oldslot, 4); blob_put(bl, &map[z].newslot, 4); i++; }
    /* uninitialised section tails, the once-flag and a spare slot */
    ztab = secVA + bl->len;
    for (z = 0; z < v->nsec; z++) {
        u32 vs = v->sec[z].VirtualSize, rs = v->sec[z].SizeOfRawData;
        /* (one without any bytes in the file has zeros on Windows NT 3.1 too - measured - and must not be cleared: another
         * DLL may have used this one before its start.  libwinpthread registers its frames with libgcc that way, and
         * libgcc, its list emptied afterwards, ended Chocolate Doom with abort() when they were taken back) */
        if (vs > rs && (rs || v->sec[z].PointerToRawData)) {
            u32 r = v->sec[z].VirtualAddress + rs, l = vs - rs; blob_put(bl, &r, 4); blob_put(bl, &l, 4); nz++;
            /* the routine writes there: a read-only section (.rdata with a
             * short raw size - UltraISO's) must let it */
            if (!(v->sec[z].Characteristics & SCN_WRITE)) { if (nrg < 4) { rg[nrg][0] = r; rg[nrg++][1] = l; } else v->sec[z].Characteristics |= SCN_WRITE; }
        }
    }
    flag = secVA + bl->len;
    { u32 zz[3] = { 0, 0, 0 }; blob_put(bl, zz, 12); }
    keep = flag + 4;
    if (v->nrva > 9 && v->dd[9].VirtualAddress) {          /* the TLS index slot */
        long to = rva2off(v, v->dd[9].VirtualAddress);
        if (to >= 0 && *(u32 *)(v->base + to + 8)) keep = *(u32 *)(v->base + to + 8) - *(u32 *)(v->opt + 28);
    }
    blob_align(bl, 16);
    copy = emit_copy(bl, secVA, tab, (u32)i, ztab, nz, flag, keep);
    {
        for (z = 0; z < v->nsec; z++) {
            u32 va = v->sec[z].VirtualAddress, sz = v->sec[z].VirtualSize ? v->sec[z].VirtualSize : v->sec[z].SizeOfRawData, lo = 0xFFFFFFFFu, hi = 0;
            if (v->sec[z].Characteristics & SCN_WRITE) continue;
            for (i = 0; i < nmap; i++)
                if (map[i].oldslot >= va && map[i].oldslot < va + sz) { if (map[i].oldslot < lo) lo = map[i].oldslot; if (map[i].oldslot + 4 > hi) hi = map[i].oldslot + 4; }
            if (lo < hi) { if (nrg < 8) { rg[nrg][0] = lo; rg[nrg++][1] = hi - lo; } else v->sec[z].Characteristics |= SCN_WRITE; }
        }
        if (nrg) { blob_align(bl, 16); copy = emit_open(bl, secVA, (const u32 (*)[2])rg, nrg, map[vpmap].newslot, flag, flag + 8, copy); }
    }
    /* where it is, for REXCORE (early_imports): the DLL may be used before its own start code runs.  In the reserved
     * words of the old header; a program whose new header begins there keeps them. */
    if (*(u32 *)(v->base + 0x3C) >= 0x40) { *(u32 *)(v->base + 0x28) = 0x50435852UL; *(u32 *)(v->base + 0x2C) = copy; *(u32 *)(v->base + 0x30) = flag; }
    ep = *(u32 *)(v->opt + 16);
    *(u32 *)(v->opt + 16) = emit_entry(bl, secVA, copy, ep);
    ib = *(u32 *)(v->opt + 28);
    /* TLS callbacks run before the entry point: the first one goes through
     * the copy too (its array slot keeps its base relocation) */
    if (v->nrva > 9 && v->dd[9].VirtualAddress) {
        long to = rva2off(v, v->dd[9].VirtualAddress);
        if (to >= 0) {
            u32 cbva = *(u32 *)(v->base + to + 12);
            long co = cbva ? rva2off(v, cbva - ib) : -1;
            if (co >= 0 && *(u32 *)(v->base + co)) {
                u32 cb0 = *(u32 *)(v->base + co) - ib;
                *(u32 *)(v->base + co) = ib + emit_entry(bl, secVA, copy, cb0);
            }
        }
    }
    (void)ftlo; (void)fthi;          /* DD[12] keeps describing the original IAT */
    /* the descriptor array */
    blob_align(bl, 4);
    *impdir_rva = secVA + bl->len;
    blob_put(bl, nd, (u32)nnd * (u32)sizeof(IMPD));
    { IMPD zero; memset(&zero, 0, sizeof zero); blob_put(bl, &zero, (u32)sizeof(IMPD)); }
    *impdir_sz = (u32)(nnd + 1) * (u32)sizeof(IMPD);
    free(nd); free(map); free(raws);
    return 0;
}

/* name -> group index for one patch run: the name lists run to several
 * thousand entries and an image to several thousand imports, so the lookup
 * is a hash table (rebuilt per image, groups in priority order). */
#define GH_SIZE 32768u
static const char *gh_name[GH_SIZE]; static signed char gh_grp[GH_SIZE];
static unsigned gh_hash(const char *s)
{
    unsigned h = 2166136261u;
    while (*s) { h ^= (unsigned char)*s++; h *= 16777619u; }
    return h;
}
static void gbuild(const rexpe_group *groups, int ngroups)
{
    int gi, j;
    memset((void *)gh_name, 0, sizeof gh_name);
    for (gi = 0; gi < ngroups; gi++)
        for (j = 0; j < groups[gi].n; j++) {
            const char *nm = groups[gi].names[j]; unsigned h = gh_hash(nm) & (GH_SIZE - 1), probes = 0;
            /* one slot per (name, group): a name may be in several lists */
            while (gh_name[h] && !(gh_grp[h] == gi && strcmp(gh_name[h], nm) == 0) && ++probes < GH_SIZE)
                h = (h + 1) & (GH_SIZE - 1);
            if (probes >= GH_SIZE) return;                    /* full: cannot happen with these sizes */
            if (!gh_name[h]) { gh_name[h] = nm; gh_grp[h] = (signed char)gi; }
        }
}
/* the lowest-numbered group >= from that lists nm, or -1 */
static int gfind_from(const char *nm, int from)
{
    unsigned h = gh_hash(nm) & (GH_SIZE - 1), probes = 0; int best = -1;
    while (gh_name[h] && ++probes < GH_SIZE) {
        if (gh_grp[h] >= from && (best < 0 || gh_grp[h] < best) && strcmp(gh_name[h], nm) == 0) best = gh_grp[h];
        h = (h + 1) & (GH_SIZE - 1);
    }
    return best;
}
static int gfind(const char *nm) { return gfind_from(nm, 0); }

int rexpe_patch_ex2(const char *infile, const char *outfile,
                    const rexpe_group *groups, int ngroups,
                    const char *const (*ren)[2], int nren,
                    const char *const (*pre)[2], int npre,
                    int *nredir, int *nrenamed, char *err, int errsz)
{
    PEV v; int rc, i, g; u32 tsz;
    long impoff; IMPD *desc; int ndesc = 0;
    u32 impdir_rva, impdir_sz;
    BLOB bl; u32 secVA, secRaw, rva_ph;
    u32 rva_dll[16];
    REXSTOLEN *st = NULL; int cap = 4096, ns = 0, s;
    unsigned char *allstolen = NULL;   /* per descriptor: no keeper left   */
    short *rento = NULL;               /* per descriptor: rename target    */
    int *dfirst = NULL, *dlast = NULL; /* per descriptor: its range of st[] */
    u32 rva_k32 = 0, descpos, rva_ren[REXPE_MAXREN]; int nrn = 0;
    u32 rva_pre[16][3];                 /* per preload: dll name, INT, IAT   */
    unsigned char preskip[16]; int r0, npreuse = 0;
    long dlyfld[128]; int dlyren[128], ndly = 0; u8 dlyva[128];   /* delay-import renames (Chrome 159 delay-loads 58 DLLs) */
    long dlyoo[128]; const char *dlyon[128]; int ndlyo = 0;  /* delay ordinals -> names */
    unsigned char dlyov[128];
    PEBSITE *pebs = NULL; int npeb = 0; u32 rva_pebslot[3] = { 0, 0, 0 };
    TEBSITE *tebs = NULL; int nteb = 0; u32 rva_tebslot[3] = { 0, 0, 0 };
    u32 newreloc_rva = 0, newreloc_sz = 0;
    FILE *of;

    if (nredir) *nredir = 0;
    if (nrenamed) *nrenamed = 0;
    if (ngroups > 16) ngroups = 16;
    gbuild(groups, ngroups);
    if (nren > REXPE_MAXREN) nren = REXPE_MAXREN;
    if (npre > 16) npre = 16;
    if (npre < 0 || !pre) npre = 0;
    memset(preskip, 0, sizeof preskip);
    rc = pe_open2(infile, &v, err, errsz, g_again);
    if (rc != REXPE_OK) return rc;
    if (g_again && v.lf) {
        /* prepared before, for the same address: what is not read now stands in the output already, moved
         * (one that had to grow has its sections elsewhere: rexpe_can_again says no) */
        rc = again_ready(&v);
        if (rc != REXPE_OK) { pe_close(&v); return rc; }
        pe_slim(&v);
    } else {
        pe_grow(&v);
        if (g_newbase && pe_move(&v, g_newbase) == REXPE_OK) pe_slim(&v);       /* (one that cannot be moved stays where it is) */
    }
    tsz = v.is64 ? 8u : 4u;
    impdir_rva = v.dd[DDIR_IMPORT].VirtualAddress;
    if (!impdir_rva) { pe_close(&v); seterr(err,errsz,"no import directory"); return REXPE_ERR_NOIMPORT; }
    impoff = rva2off(&v, impdir_rva);
    if (impoff < 0) { pe_close(&v); return REXPE_ERR_FORMAT; }
    desc = (IMPD *)(v.base + impoff);
    while (desc[ndesc].Name || desc[ndesc].FirstThunk) ndesc++;

    st = (REXSTOLEN *)calloc(cap, sizeof *st);
    allstolen = (unsigned char *)calloc((size_t)ndesc + 1, 1);
    rento = (short *)malloc(((size_t)ndesc + 1) * sizeof *rento);
    dfirst = (int *)calloc((size_t)ndesc + 1, sizeof(int));
    dlast  = (int *)calloc((size_t)ndesc + 1, sizeof(int));
    if (!st || !allstolen || !rento || !dfirst || !dlast) {
        free(st); free(allstolen); free(rento); free(dfirst); free(dlast); pe_close(&v); return REXPE_ERR_MEM;
    }
    /* whole-DLL renames (a DLL the host lacks -> the shim), applied to the
     * rebuilt descriptor array in the same new section */
    for (i = 0; i < ndesc; i++) {
        long dn = rva2off(&v, desc[i].Name); int r;
        rento[i] = -1;
        if (dn < 0) continue;
        for (r = 0; r < nren; r++)
            if (iwild((const char *)(v.base + dn), ren[r][0])) { rento[i] = (short)r; nrn++; break; }
    }
    /* a preload the image already imports needs no extra descriptor */
    for (i = 0; i < ndesc; i++) {
        long dn = rva2off(&v, desc[i].Name); int r;
        if (dn < 0) continue;
        for (r = 0; r < npre; r++)
            if (pre[r][0] && ieq((const char *)(v.base + dn), pre[r][0])) preskip[r] = 1;
    }
    for (r0 = 0; r0 < npre; r0++) if (!preskip[r0]) npreuse++;
    if (!v.is64 && !v.lf) {                  /* (lf: prepared again, the sections are not in memory, and REX2 says there is none) */
        pebs = (PEBSITE *)calloc(8192, sizeof *pebs);
        if (pebs) npeb = scan_peb(&v, pebs, 8192);
        if (npeb) npreuse++;                 /* its own REXCORE!RexPeb (or RexPebV) slot */
    }
    if (g_pebfix && !v.is64) {
        fix_tebdealloc(&v);
        tebs = g_iatrel ? NULL : (TEBSITE *)calloc(8192, sizeof *tebs);
        if (tebs) nteb = scan_teb(&v, tebs, 8192);
        if (nteb) npreuse++;                 /* its own REXCORE!RexTeb slot */
    }
    /* delay-load imports by ordinal of a function the host lacks (NT 3.1's
     * shell32 has 80 ordinals, its winspool no GetDefaultPrinterW, msi.dll
     * does not exist): the entry becomes an import by name, so the delay
     * helper's GetProcAddress lands on REXCORE's REXSHIM fallback instead of
     * failing - or, for a DLL renamed to the shim, instead of binding
     * whatever export of the shim has that ordinal. */
    if (v.nrva > 13 && v.dd[13].VirtualAddress) {
        long dofs = rva2off(&v, v.dd[13].VirtualAddress); int k2;
        u64 ib = v.is64 ? *(u64 *)(v.opt + 24) : (u64)*(u32 *)(v.opt + 28);
        for (k2 = 0; dofs >= 0 && k2 < 256; k2++) {
            u32 *dd = (u32 *)(v.base + dofs + (long)k2 * 32);
            u32 nrva, irva; long dn, io; int k, isva;
            if ((long)((u8 *)dd - v.base) + 32 > v.size) break;
            if (!dd[1] && !dd[3]) break;
            isva = !(dd[0] & 1);
            nrva = isva ? (u32)((u64)dd[1] - ib) : dd[1];
            irva = isva ? (u32)((u64)dd[4] - ib) : dd[4];
            dn = rva2off(&v, nrva); io = rva2off(&v, irva);
            if (dn < 0 || io < 0) continue;
            for (k = 0; ndlyo < 128; k++) {
                long eo = io + (long)k * (long)tsz; u64 raw; const char *on; int gi, j, hit = -1;
                char ordq[16];
                if (eo + (long)tsz > v.size) break;
                raw = v.is64 ? *(u64 *)(v.base + eo) : (u64)*(u32 *)(v.base + eo);
                if (!raw) break;
                if (!(v.is64 ? (raw >> 63) : (raw >> 31))) continue;
                on = ord_name((const char *)(v.base + dn), (u32)(raw & 0xFFFF));
                if (!on) continue;
                hit = gfind(on);
                if (hit < 0) continue;
                sprintf(ordq, "#%u", (unsigned)(raw & 0xFFFF));
                if (groups[hit].keep && !groups[hit].keep((const char *)(v.base + dn), ordq, groups[hit].ctx))
                    continue;
                dlyoo[ndlyo] = eo; dlyon[ndlyo] = on; dlyov[ndlyo] = (unsigned char)isva; ndlyo++;
            }
        }
    }
    /* delay-load descriptors naming a DLL the host lacks are renamed too
     * (the delay helper then LoadLibrary()s the shim instead) */
    if (nren && v.nrva > 13 && v.dd[13].VirtualAddress) {
        long dofs = rva2off(&v, v.dd[13].VirtualAddress); int k2;
        u64 ib = v.is64 ? *(u64 *)(v.opt + 24) : (u64)*(u32 *)(v.opt + 28);
        for (k2 = 0; dofs >= 0 && k2 < 256 && ndly < 128; k2++) {
            u32 *dd = (u32 *)(v.base + dofs + (long)k2 * 32);
            u32 nrva; long dn; int r;
            if ((long)((u8 *)dd - v.base) + 32 > v.size) break;
            if (!dd[1] && !dd[3]) break;
            nrva = (dd[0] & 1) ? dd[1] : (u32)((u64)dd[1] - ib);
            dn = rva2off(&v, nrva);
            if (dn < 0) continue;
            for (r = 0; r < g_ndkeep && !ieq((const char *)(v.base + dn), g_dkeep[r]); r++) ;
            if (r < g_ndkeep) continue;
            for (r = 0; r < nren; r++)
                if (iwild((const char *)(v.base + dn), ren[r][0])) {
                    dlyfld[ndly] = (long)((u8 *)&dd[1] - v.base); dlyren[ndly] = r;
                    dlyva[ndly] = (u8)!(dd[0] & 1);
                    ndly++; nrn++; break;
                }
        }
    }

    /* bound imports: the slots hold addresses, right for one version of the
     * other DLLs, and the time stamp says of which.  The rebuilt table has no
     * time stamps, and NT 3.1 binds by what is in the slots: the names go
     * back there, as in a file that was never bound (measured: a prepared DLL
     * that had been bound did not load, ERROR_NOACCESS) */
    for (i = 0; i < ndesc; i++)
        if (desc[i].TimeDateStamp && desc[i].OriginalFirstThunk) {
            long fo = rva2off(&v, desc[i].FirstThunk), oo = rva2off(&v, desc[i].OriginalFirstThunk); int w = v.is64 ? 8 : 4; long k;
            if (fo < 0 || oo < 0) continue;
            for (k = 0; oo + w * (k + 1) <= v.size && fo + w * (k + 1) <= v.size && (*(u32 *)(v.base + oo + w * k) || (w == 8 && *(u32 *)(v.base + oo + w * k + 4))); k++)
                memcpy(v.base + fo + w * k, v.base + oo + w * k, (size_t)w);
            desc[i].TimeDateStamp = 0; desc[i].ForwarderChain = 0;
        }
    /* the new section's address is known from the section table alone:
     * the blob starts here so pass 1 can already point entries into it */
    memset(&bl, 0, sizeof bl);
    { u32 maxend = 0; int z;
      for (z = 0; z < v.nsec; z++) {
          u32 e = v.sec[z].VirtualAddress +
                  (v.sec[z].VirtualSize ? v.sec[z].VirtualSize : v.sec[z].SizeOfRawData);
          if (e > maxend) maxend = e;
      }
      secVA = alignup(maxend, v.secalign);
    }
    /* A DLL served by another one: its imports by ordinal become imports by
     * name (name table and on-disk IAT) - the stand-in numbers its exports
     * differently.  ws2_32 on WSOCK32.DLL (the two number 10-12 differently);
     * anything on REXSHIM.DLL, whose ordinals mean nothing: OLEAUT32 as Delphi
     * and C++Builder programs import it, the OLE dialogs of MFC (the names
     * come from real export tables, rexords.h).  An ordinal with no known
     * name becomes a name nobody exports, so the loader reports it instead
     * of binding the call to whatever REXSHIM has at that number. */
    if (!v.is64) {
        int nconv = 0;
        for (i = 0; i < ndesc; i++) {
            long dn = rva2off(&v, desc[i].Name), no; u32 nr; int k, to_ws, to_shim, is_ws2;
            const char *dll;
            if (dn < 0 || rento[i] < 0) continue;
            dll = (const char *)(v.base + dn);
            is_ws2 = ieq(dll, "ws2_32.dll");
            to_ws = is_ws2 && ieq(ren[(int)rento[i]][1], "WSOCK32.DLL");
            to_shim = ieq(ren[(int)rento[i]][1], "REXSHIM.DLL");
            if (!to_ws && !to_shim) continue;
            nr = desc[i].OriginalFirstThunk ? desc[i].OriginalFirstThunk : desc[i].FirstThunk;
            no = rva2off(&v, nr);
            if (no < 0) continue;
            for (k = 0; ; k++) {
                u32 raw = *(u32 *)(v.base + no + (long)k * 4), o = raw & 0xFFFF, hn;
                long fo; const char *nm; char unk[96];
                if (!raw) break;
                if (!(raw & 0x80000000UL)) continue;
                nm = is_ws2 ? ((o < 152) ? g_ws2ord[o] : NULL) : ord_name(dll, o);
                if (!nm) {
                    int L = 0, q2;
                    if (!to_shim) continue;                 /* WSOCK32 keeps the ordinals it shares */
                    q2 = sprintf(unk, "Ordinal_%u_of_", (unsigned)o);
                    while (dll[L] && dll[L] != '.' && q2 + L < 90) { unk[q2 + L] = dll[L]; L++; }
                    unk[q2 + L] = 0;
                    nm = unk;
                    if (g_note) g_note("import by a number without a name", unk);
                }
                blob_align(&bl, 2);
                hn = secVA + bl.len;
                { u16 h = 0; blob_put(&bl, &h, 2); blob_put(&bl, nm, (u32)strlen(nm) + 1); }
                *(u32 *)(v.base + no + (long)k * 4) = hn;
                fo = rva2off(&v, desc[i].FirstThunk + (u32)k * 4);
                if (fo >= 0 && desc[i].OriginalFirstThunk) *(u32 *)(v.base + fo) = hn;
                nconv++;
            }
        }
        if (nconv) nrn++;          /* the image changes even if nothing else does */
        blob_align(&bl, 2);
    }

    /* Pass 1: per descriptor, collect stolen functions + a keeper. */
    for (i = 0; i < ndesc; i++) {
        u32 oft = desc[i].OriginalFirstThunk, ft = desc[i].FirstThunk;
        u32 names_rva = oft ? oft : ft;
        long names_off = rva2off(&v, names_rva);
        int k, first = ns; u32 desc_keeper = 0;
        if (names_off < 0) continue;
        for (k = 0; ; k++) {
            u64 raw; u32 ent; long entoff; const char *nm; int is_ord, gi, hit = -1, j;
            if (v.is64) raw = *(u64 *)(v.base + names_off + (long)k*tsz);
            else        raw = *(u32 *)(v.base + names_off + (long)k*tsz);
            if (raw == 0) break;
            is_ord = v.is64 ? ((raw & 0x8000000000000000ULL)!=0) : ((raw & 0x80000000UL)!=0);
            if (is_ord) {
                long dn = rva2off(&v, desc[i].Name);
                const char *on = dn >= 0 ? ord_name((const char *)(v.base + dn), (u32)(raw & 0xFFFF)) : NULL;
                char ordq[16];
                /* an import by ordinal that stays bound is a keeper as good
                 * as a name (Winsock's ws2_32.lib imports the 1.1 calls by
                 * ordinal: without this a descriptor whose named imports
                 * all went to REXSHIM counted as "all stolen" and its
                 * ordinal imports were never bound) */
                if (!on) { if (desc_keeper == 0 && !v.is64) desc_keeper = (u32)raw; continue; }
                hit = gfind(on);
                if (hit < 0) { if (desc_keeper == 0 && !v.is64) desc_keeper = (u32)raw; continue; }
                sprintf(ordq, "#%u", (unsigned)(raw & 0xFFFF));
                if (groups[hit].keep && !groups[hit].keep((const char *)(v.base + dn), ordq, groups[hit].ctx)) {
                    if (desc_keeper == 0 && !v.is64) desc_keeper = (u32)raw;
                    continue;                    /* the host exports that ordinal */
                }
                if (ns < cap) {
                    int L = 0;
                    st[ns].ft_slot = ft + (u32)k*tsz;
                    st[ns].int_off = (u32)(names_off + (long)k*tsz);
                    st[ns].grp = hit;
                    while (on[L] && L < 95) { st[ns].name[L] = on[L]; L++; }
                    st[ns].name[L] = 0;
                    ns++;
                }
                continue;
            }
            ent = (u32)raw;
            if (ent >= secVA && ent - secVA + 2 < bl.len) {
                nm = (const char *)(bl.p + (ent - secVA) + 2);   /* rewritten above (ws2_32) */
            } else {
                entoff = rva2off(&v, ent);
                if (entoff < 0) continue;
                nm = (const char *)(v.base + entoff + 2);
            }
            /* the first list (in group order) that has the name and whose host
             * check says "take it"; a later list gets its turn when an earlier
             * one leaves the import alone (REXSHIM declines a *W function the
             * 9x kernel exports as a stub, REXUNI then takes it) */
            hit = gfind(nm);
            while (hit >= 0 && groups[hit].keep) {
                long dn = rva2off(&v, desc[i].Name);
                if (dn < 0 || groups[hit].keep((const char *)(v.base + dn), nm, groups[hit].ctx)) break;
                hit = gfind_from(nm, hit + 1);       /* the host has it: maybe another list wants it */
            }
            if (hit >= 0) {
                if (ns < cap) {
                    int L = 0;
                    st[ns].ft_slot = ft + (u32)k*tsz;
                    st[ns].int_off = (u32)(names_off + (long)k*tsz);
                    st[ns].grp = hit;
                    while (nm[L] && L < 95) { st[ns].name[L] = nm[L]; L++; }
                    st[ns].name[L] = 0;
                    ns++;
                }
            } else if (desc_keeper == 0) {
                desc_keeper = ent;
            }
        }
        for (s = first; s < ns; s++) st[s].keeper = desc_keeper;
        dfirst[i] = first; dlast[i] = ns;
        /* Every import of this descriptor was stolen: nothing of its DLL is
         * left to bind, and a DLL such as api-ms-win-*.dll may not export
         * the generic placeholder.  Such a descriptor is repointed at
         * KERNEL32.DLL (which always exports the placeholder), so its DLL is
         * not even loaded any more. */
        if (ns > first && desc_keeper == 0) allstolen[i] = 1;
    }
    if (ns == 0 && nrn == 0 && npreuse == 0 && ndlyo == 0 && !(g_iatrel && !v.is64)) { free(pebs); pebs = NULL; free(tebs); tebs = NULL; rc = REXPE_ERR_NOTFOUND; seterr(err,errsz,"requested names not imported"); goto done2; }

    /* --- build the single new section (bl / secVA set up before pass 1) --- */
    #define CUR (secVA + bl.len)
    /* target dll name strings (one per group) */
    for (g = 0; g < ngroups; g++) {
        rva_dll[g] = CUR; blob_put(&bl, groups[g].dll, (u32)strlen(groups[g].dll)+1);
    }
    blob_align(&bl, 2);
    rva_k32 = CUR; blob_put(&bl, "KERNEL32.DLL", 13);
    blob_align(&bl, 2);
    { int r; for (r = 0; r < nren; r++) { rva_ren[r] = CUR; blob_put(&bl, ren[r][1], (u32)strlen(ren[r][1]) + 1); } }
    { int q; u64 ib = v.is64 ? *(u64 *)(v.opt + 24) : (u64)*(u32 *)(v.opt + 28);
      for (q = 0; q < ndly; q++) {
          u32 nv = rva_ren[dlyren[q]];
          if (dlyva[q]) nv = (u32)(ib + nv);                /* VC6-style VA descriptor */
          *(u32 *)(v.base + dlyfld[q]) = nv;
      } }
    blob_align(&bl, 2);
    { int q; u64 ib = v.is64 ? *(u64 *)(v.opt + 24) : (u64)*(u32 *)(v.opt + 28);
      for (q = 0; q < ndlyo; q++) {
          u32 hn = CUR; u16 h = 0;
          blob_put(&bl, &h, 2); blob_put(&bl, dlyon[q], (u32)strlen(dlyon[q]) + 1); blob_align(&bl, 2);
          if (v.is64) *(u64 *)(v.base + dlyoo[q]) = dlyov[q] ? ib + hn : (u64)hn;
          else        *(u32 *)(v.base + dlyoo[q]) = dlyov[q] ? (u32)(ib + hn) : hn;
      } }
    rva_ph = CUR; { u16 h=0; blob_put(&bl,&h,2); blob_put(&bl, PH_NAME, (u32)strlen(PH_NAME)+1); }
    blob_align(&bl, 2);
    /* real import-by-name per stolen function */
    for (s = 0; s < ns; s++) {
        st[s].rva_name = CUR;
        { u16 h=0; blob_put(&bl,&h,2); blob_put(&bl, st[s].name, (u32)strlen(st[s].name)+1); }
        blob_align(&bl, 2);
    }
    /* 2-entry INT array per stolen function */
    blob_align(&bl, tsz);
    for (s = 0; s < ns; s++) {
        st[s].rva_oft = CUR;
        if (v.is64) { u64 a=st[s].rva_name, z=0; blob_put(&bl,&a,8); blob_put(&bl,&z,8); }
        else        { u32 a=st[s].rva_name, z=0; blob_put(&bl,&a,4); blob_put(&bl,&z,4); }
    }
    /* preloads: a DLL loaded with the process (static import of one of its
     * exports), so the loader sets up its implicit TLS - pre-Vista loaders
     * do that only for DLLs present at process start, never for LoadLibrary */
    for (r0 = 0; r0 < npre; r0++) {
        if (preskip[r0]) continue;
        rva_pre[r0][0] = CUR; blob_put(&bl, pre[r0][0], (u32)strlen(pre[r0][0]) + 1);
        blob_align(&bl, 2);
        { u32 hn = CUR; u16 h = 0; blob_put(&bl, &h, 2);
          blob_put(&bl, pre[r0][1], (u32)strlen(pre[r0][1]) + 1);
          blob_align(&bl, tsz);
          rva_pre[r0][1] = CUR;
          if (v.is64) { u64 a = hn, z = 0; blob_put(&bl,&a,8); blob_put(&bl,&z,8); }
          else        { u32 a = hn, z = 0; blob_put(&bl,&a,4); blob_put(&bl,&z,4); }
          rva_pre[r0][2] = CUR;
          if (v.is64) { u64 a = hn, z = 0; blob_put(&bl,&a,8); blob_put(&bl,&z,8); }
          else        { u32 a = hn, z = 0; blob_put(&bl,&a,4); blob_put(&bl,&z,4); }
        }
    }
    if (nteb) {
        u32 hn, a, z = 0, stub[8]; u16 h = 0; int q;
        rva_tebslot[0] = CUR; blob_put(&bl, "REXCORE.DLL", 12);
        blob_align(&bl, 2); hn = CUR; blob_put(&bl, &h, 2); blob_put(&bl, "RexTeb", 7);
        blob_align(&bl, 4); a = hn;
        rva_tebslot[1] = CUR; blob_put(&bl, &a, 4); blob_put(&bl, &z, 4);
        rva_tebslot[2] = CUR; blob_put(&bl, &a, 4); blob_put(&bl, &z, 4);
        memset(stub, 0, sizeof stub);
        for (q = 0; q < nteb; q++) {
            u8 *c = v.base + rva2off(&v, tebs[q].rva); int r = tebs[q].reg; u32 d;
            if (!stub[r]) stub[r] = emit_tebstub(&bl, secVA, r, rva_tebslot[2]);
            d = stub[r] - (tebs[q].rva + 5);
            c[0] = 0xE8; memcpy(c + 1, &d, 4); c[5] = 0x90; if (tebs[q].len > 6) c[6] = 0x90;
        }
        blob_align(&bl, 4);
    }
    if (npeb) {
        rva_pebslot[0] = CUR; blob_put(&bl, "REXCORE.DLL", 12);
        blob_align(&bl, 2);
        { u32 hn = CUR; u16 h = 0; u32 a, z = 0;
          blob_put(&bl, &h, 2); blob_put(&bl, g_pebfix ? "RexPeb" : "RexPebV", g_pebfix ? 7 : 8);
          blob_align(&bl, 4);
          a = hn;
          rva_pebslot[1] = CUR; blob_put(&bl, &a, 4); blob_put(&bl, &z, 4);
          rva_pebslot[2] = CUR; blob_put(&bl, &a, 4); blob_put(&bl, &z, 4); }
        /* rewrite the sites */
        { int q; u32 ib = *(u32 *)(v.opt + 28), absa = ib + rva_pebslot[2];
          for (q = 0; q < npeb; q++) {
              u8 *c = v.base + rva2off(&v, pebs[q].rva);
              if (!(pebs[q].kind & 1)) { c[0] = 0xA1; memcpy(c + 1, &absa, 4); c[5] = 0x90; if (pebs[q].kind & 2) memset(c + 6, 0x90, 3); }
              else { c[0] = 0x8B; c[1] = c[2]; memcpy(c + 2, &absa, 4); c[6] = 0x90; if (pebs[q].kind & 2) memset(c + 7, 0x90, 3); }
          } }
        /* base relocations: the old table with one HIGHLOW per site merged
         * in.  One block per page, pages ascending, as linkers write it:
         * Windows 95 notes where each page's block is when it loads an
         * image and applies it when the page comes in - a second block
         * for a page, appended after the others, is not what it finds
         * (Firefox's ucrtbase.dll ended in "fatal exception 0E" there). */
        if (v.nrva > 5 && v.dd[5].VirtualAddress && v.dd[5].Size) {
            long ro = rva2off(&v, v.dd[5].VirtualAddress); int q = 0;
            if (ro >= 0) {
                const u8 *old = v.base + ro; u32 osz = v.dd[5].Size, pos = 0;
                u16 *ent = (u16 *)malloc(sizeof(u16) * (4096 + (size_t)npeb + 8));
                if (!ent) { rc = REXPE_ERR_MEM; seterr(err, errsz, "out of memory"); goto done2; }
                blob_align(&bl, 4);
                newreloc_rva = CUR;
#define PEB_AT(e) (pebs[e].rva + ((pebs[e].kind & 1) ? 2u : 1u))
                for (;;) {
                    u32 opage = 0xFFFFFFFFu, osize = 0, npage, page, hdr[2]; int n = 0, k;
                    if (pos + 8 <= osz) {
                        memcpy(&opage, old + pos, 4); memcpy(&osize, old + pos + 4, 4);
                        if (osize < 8 || pos + osize > osz || (osize - 8) / 2 > 4096) { opage = 0xFFFFFFFFu; pos = osz; }
                    }
                    npage = q < npeb ? (PEB_AT(q) & ~0xFFFu) : 0xFFFFFFFFu;
                    if (opage == 0xFFFFFFFFu && npage == 0xFFFFFFFFu) break;
                    page = opage <= npage ? opage : npage;
                    if (opage == page) {                       /* the linker's entries, without its padding */
                        n = (int)((osize - 8) / 2);
                        memcpy(ent, old + pos + 8, (size_t)n * 2);
                        while (n > 0 && ent[n - 1] == 0) n--;
                        pos += osize;
                    }
                    while (q < npeb && (PEB_AT(q) & ~0xFFFu) == page) {
                        u16 e = (u16)(0x3000 | (PEB_AT(q) & 0xFFF));
                        for (k = n; k > 0 && (ent[k - 1] & 0xFFF) > (e & 0xFFF); k--) ent[k] = ent[k - 1];
                        ent[k] = e; n++; q++;
                    }
                    if (n & 1) ent[n++] = 0;                   /* blocks are a multiple of 4 bytes */
                    hdr[0] = page; hdr[1] = 8 + (u32)n * 2;
                    blob_put(&bl, hdr, 8);
                    blob_put(&bl, ent, (u32)n * 2);
                }
#undef PEB_AT
                free(ent);
                newreloc_sz = CUR - newreloc_rva;
                /* an empty block after the table, outside its counted size:
                 * the Windows 95 loader walks the blocks until it meets one
                 * (in a linker's .reloc section the zero padding is that
                 * block); without it, it read on through the rest of this
                 * section and faulted at its end ("invalid page fault in
                 * KERNEL32.DLL" while loading the same DLL) */
                { u32 zz[2]; zz[0] = zz[1] = 0; blob_put(&bl, zz, 8); }
            }
        }
    }
    if (g_iatrel && !v.is64) {
        if (build_iatrel(&v, &bl, secVA, desc, ndesc, rva_k32, rva_ph, st, ns, dfirst, dlast,
                         rento, rva_ren, allstolen, groups, ngroups, rva_dll,
                         npre, preskip, rva_pre, npeb, rva_pebslot,
                         &impdir_rva, &impdir_sz) != 0) {
            rc = REXPE_ERR_MEM; seterr(err, errsz, "IAT relocation failed"); goto done2;
        }
        if (nrenamed) *nrenamed = nrn;
        goto place;
    }
    /* rebuilt descriptor array: existing + one new per stolen function + null */
    blob_align(&bl, 4);
    impdir_rva = CUR;
    descpos = bl.len;
    blob_put(&bl, desc, (u32)ndesc * (u32)sizeof(IMPD));
    for (i = 0; i < ndesc; i++) {
        if (allstolen[i]) ((IMPD *)(bl.p + descpos))[i].Name = rva_k32;
        else if (rento[i] >= 0) ((IMPD *)(bl.p + descpos))[i].Name = rva_ren[(int)rento[i]];
    }
    if (nrenamed) *nrenamed = nrn;
    for (s = 0; s < ns; s++) {
        IMPD nd;
        nd.OriginalFirstThunk = st[s].rva_oft;
        nd.TimeDateStamp = 0; nd.ForwarderChain = 0;
        nd.Name = rva_dll[st[s].grp];
        nd.FirstThunk = st[s].ft_slot;
        blob_put(&bl, &nd, (u32)sizeof(IMPD));
    }
    for (r0 = 0; r0 < npre; r0++) {
        IMPD nd;
        if (preskip[r0]) continue;
        nd.OriginalFirstThunk = rva_pre[r0][1];
        nd.TimeDateStamp = 0; nd.ForwarderChain = 0;
        nd.Name = rva_pre[r0][0];
        nd.FirstThunk = rva_pre[r0][2];
        blob_put(&bl, &nd, (u32)sizeof(IMPD));
    }
    if (nteb) {
        IMPD nd;
        nd.OriginalFirstThunk = rva_tebslot[1]; nd.TimeDateStamp = 0; nd.ForwarderChain = 0;
        nd.Name = rva_tebslot[0]; nd.FirstThunk = rva_tebslot[2];
        blob_put(&bl, &nd, (u32)sizeof(IMPD));
    }
    if (npeb) {
        IMPD nd;
        nd.OriginalFirstThunk = rva_pebslot[1]; nd.TimeDateStamp = 0; nd.ForwarderChain = 0;
        nd.Name = rva_pebslot[0]; nd.FirstThunk = rva_pebslot[2];
        blob_put(&bl, &nd, (u32)sizeof(IMPD));
    }
    { IMPD zero; memset(&zero,0,sizeof zero); blob_put(&bl,&zero,(u32)sizeof(IMPD)); }
    impdir_sz = (u32)(ndesc + ns + npreuse + 1) * (u32)sizeof(IMPD);

    /* neutralise each stolen source INT entry with its descriptor's keeper */
    for (s = 0; s < ns; s++) {
        u32 ph = st[s].keeper ? st[s].keeper : rva_ph;
        if (v.is64) *(u64 *)(v.base + st[s].int_off) = (u64)ph;
        else        *(u32 *)(v.base + st[s].int_off) = (u32)ph;
    }

place:
    cookie_open(&v);
    /* place the new section */
    secRaw = alignup((u32)v.size, v.filealign ? v.filealign : 0x200);
    {
        u32 rawsz = alignup(bl.len, v.filealign ? v.filealign : 0x200);
        if (v.headers_end + sizeof(SECH) > v.sizeofheaders) {
            rc = REXPE_ERR_NOROOM; seterr(err,errsz,"no header room for new section"); goto done2;
        }
        {
            SECH ns2; memset(&ns2, 0, sizeof ns2);
            memcpy(ns2.Name, ".rex\0\0\0\0", 8);
            ns2.VirtualSize = bl.len; ns2.VirtualAddress = secVA;
            ns2.SizeOfRawData = rawsz; ns2.PointerToRawData = secRaw;
            ns2.Characteristics = SCN_IDATA | SCN_READ | SCN_WRITE;
            if (g_iatrel && !v.is64)        /* the copy stub runs from here */
                ns2.Characteristics |= SCN_CODE | 0x20000000UL;   /* EXECUTE */
            memcpy((u8 *)(v.sec + v.nsec), &ns2, sizeof ns2);
        }
        v.fh->NumberOfSections = (u16)(v.nsec + 1);
        cor_sections(&v, v.nsec + 1);
        v.dd[DDIR_IMPORT].VirtualAddress = impdir_rva;
        v.dd[DDIR_IMPORT].Size           = impdir_sz;
        if (v.nrva > DDIR_BOUND) { v.dd[DDIR_BOUND].VirtualAddress = 0; v.dd[DDIR_BOUND].Size = 0; }
        if (newreloc_rva && !(v.fh->Characteristics & 0x0001)) { v.dd[5].VirtualAddress = newreloc_rva; v.dd[5].Size = newreloc_sz; }
        *(u32 *)(v.opt + v.sizeofimage_off) = alignup(secVA + bl.len, v.secalign);

        if (!g_pebfix && !npeb && ((DOSH *)v.base)->e_lfanew >= MARK_AT + 4 && !*(u32 *)(v.base + MARK_AT)) *(u32 *)(v.base + MARK_AT) = v.is64 ? REX_MARK : REX_MARK2;
        rc = pe_put(&v, infile, outfile, secRaw, bl.p, bl.len, rawsz);
        if (rc != REXPE_OK) { seterr(err,errsz,"write failed"); goto done2; }
        if (nredir) *nredir = ns;
    }
done2:
    free(bl.p);
done:
    free(pebs); free(tebs);
    free(allstolen);
    free(rento);
    free(dfirst);
    free(dlast);
    free(st);
    pe_close(&v);
    return rc;
}

int rexpe_patch(const char *infile, const char *outfile,
                const char *shimdll, const char *const *names, int nnames,
                int *nredir, char *err, int errsz)
{
    rexpe_group g; g.dll = shimdll; g.names = names; g.n = nnames;
    g.keep = 0; g.ctx = 0;
    return rexpe_patch_groups(infile, outfile, &g, 1, nredir, err, errsz);
}

/*
 * rexpe_redirect_dll - repoint a whole import descriptor from one DLL name to
 * another.  Used when the imported DLL does not exist on the target at all
 * (e.g. dwmapi.dll is Vista+): the shim DLL must export every name that
 * descriptor imports.  No thunk surgery - just the descriptor's Name field.
 */
int rexpe_redirect_dll(const char *infile, const char *outfile,
                       const char *fromdll, const char *todll,
                       char *err, int errsz)
{
    PEV v; int rc, hit = -1;
    long impoff; IMPD *desc; int ndesc = 0;
    u32 secVA, secRaw, rawsz;

    rc = pe_open(infile, &v, err, errsz);
    if (rc != REXPE_OK) return rc;
    pe_grow(&v);
    if (!v.dd[DDIR_IMPORT].VirtualAddress) { pe_close(&v); return REXPE_ERR_NOIMPORT; }
    impoff = rva2off(&v, v.dd[DDIR_IMPORT].VirtualAddress);
    if (impoff < 0) { pe_close(&v); return REXPE_ERR_FORMAT; }
    desc = (IMPD *)(v.base + impoff);
    while (desc[ndesc].Name || desc[ndesc].FirstThunk) {
        long no = rva2off(&v, desc[ndesc].Name);
        if (no >= 0) {
            const char *nm = (const char *)(v.base + no);
            /* case-insensitive compare */
            int a=0; const char *x=nm, *y=fromdll;
            while (x[a] && y[a]) {
                int cx=x[a], cy=y[a];
                if (cx>='A'&&cx<='Z') cx+=32; if (cy>='A'&&cy<='Z') cy+=32;
                if (cx!=cy) break; a++;
            }
            if (x[a]==0 && y[a]==0) { hit = ndesc; }
        }
        ndesc++;
    }
    if (hit < 0) { pe_close(&v); seterr(err,errsz,"source DLL not imported"); return REXPE_ERR_NOTFOUND; }

    /* append a section holding the replacement DLL name */
    { u32 maxend = 0; int s;
      for (s = 0; s < v.nsec; s++) {
          u32 e = v.sec[s].VirtualAddress +
                  (v.sec[s].VirtualSize ? v.sec[s].VirtualSize : v.sec[s].SizeOfRawData);
          if (e > maxend) maxend = e;
      }
      secVA = alignup(maxend, v.secalign);
    }
    if (v.headers_end + sizeof(SECH) > v.sizeofheaders)
        { pe_close(&v); seterr(err,errsz,"no header room"); return REXPE_ERR_NOROOM; }
    secRaw = alignup((u32)v.size, v.filealign ? v.filealign : 0x200);
    rawsz  = alignup((u32)strlen(todll)+1, v.filealign ? v.filealign : 0x200);
    {
        SECH ns; memset(&ns, 0, sizeof ns);
        memcpy(ns.Name, ".rexd\0\0\0", 8);
        ns.VirtualSize = (u32)strlen(todll)+1; ns.VirtualAddress = secVA;
        ns.SizeOfRawData = rawsz; ns.PointerToRawData = secRaw;
        ns.Characteristics = SCN_IDATA | SCN_READ | SCN_WRITE;
        memcpy((u8 *)(v.sec + v.nsec), &ns, sizeof ns);
    }
    v.fh->NumberOfSections = (u16)(v.nsec + 1);
    ((IMPD *)(v.base + impoff))[hit].Name = secVA;      /* repoint the name     */
    if (v.nrva > DDIR_BOUND) { v.dd[DDIR_BOUND].VirtualAddress = 0; v.dd[DDIR_BOUND].Size = 0; }
    *(u32 *)(v.opt + v.sizeofimage_off) = alignup(secVA + (u32)strlen(todll)+1, v.secalign);

    rc = pe_put(&v, infile, outfile, secRaw, todll, (u32)strlen(todll)+1, rawsz);
    pe_close(&v);
    return rc;
}

/* A DLL without a relocation table that is not marked as stripped of one: the
 * linkers from Visual C++ 2002 on write that for a DLL of resources only, in
 * which nothing needs relocating.  NT 3.1's loader takes the missing table for
 * "cannot be moved": when the preferred address is taken (0x400000, the
 * program's own, is these DLLs' usual one) it refuses the DLL with
 * STATUS_INVALID_IMAGE_FORMAT, error 193 (measured, and read in NTDLL). */
int rexpe_no_fixups(const char *path)
{
    PEV v; int r;
    if (pe_open2(path, &v, NULL, 0, 1) != REXPE_OK) return 0;
    r = (v.fh->Characteristics & 0x2001) == 0x2000 && v.nrva > 5 && !v.dd[5].VirtualAddress;
    pe_close(&v);
    return r;
}

/* A section named .rex without imports in it: the sign that a file was changed,
 * for one that has none to redirect - whoever reads the file gets the original
 * then (shimapi167.c) and an update of RetroExtender starts from that.
 * fixups: with an empty relocation table (one block that names nothing), what
 * the linkers of the nineties wrote for a DLL of resources, see above.
 * path is the changed copy of orig, the latter as long as the former. */
int rexpe_mark(const char *path, const char *orig, int fixups)
{
    PEV v; int rc, s; u32 end = 0, raw, rawsz, data[5]; SECH ns;
    rc = pe_open(path, &v, NULL, 0);
    if (rc != REXPE_OK) return rc;
    if (v.headers_end + sizeof(SECH) > v.sizeofheaders) { pe_close(&v); return REXPE_ERR_NOROOM; }
    for (s = 0; s < v.nsec; s++) {
        u32 e = v.sec[s].VirtualAddress + (v.sec[s].VirtualSize ? v.sec[s].VirtualSize : v.sec[s].SizeOfRawData);
        if (e > end) end = e;
    }
    end = alignup(end, v.secalign);
    rawsz = v.filealign ? v.filealign : 0x200;
    raw = alignup((u32)v.size, rawsz);
    memset(&ns, 0, sizeof ns);
    memcpy(ns.Name, ".rex\0\0\0\0", 8);
    ns.VirtualSize = sizeof data; ns.VirtualAddress = end; ns.SizeOfRawData = rawsz; ns.PointerToRawData = raw;
    ns.Characteristics = SCN_IDATA | SCN_READ;
    memcpy((u8 *)(v.sec + v.nsec), &ns, sizeof ns);
    v.fh->NumberOfSections = (u16)(v.nsec + 1);
    *(u32 *)(v.opt + v.sizeofimage_off) = alignup(end + sizeof data, v.secalign);
    memset(data, 0, sizeof data);
    memcpy(data, "REX", 4);
    data[2] = end; data[3] = 12;                 /* page, size of the block; two entries of type 0 (nothing) follow */
    if (fixups && v.nrva > 5) { v.dd[5].VirtualAddress = end + 8; v.dd[5].Size = 12; }
    rc = pe_put(&v, orig, path, raw, data, sizeof data, rawsz);
    pe_close(&v);
    return rc;
}

int rexpe_lower_subsystem(const char *path, int major, int minor, int *changed)
{
    PEV v; int rc; u16 *maj, *min; u32 lf, *keep, *res; FILE *of;
    if (changed) *changed = 0;
    rc = pe_open2(path, &v, NULL, 0, 1);
    if (rc != REXPE_OK) return rc;
    maj = (u16 *)(v.opt + 48);            /* same offset in PE32 and PE32+ */
    min = (u16 *)(v.opt + 50);
    lf = *(u32 *)(v.base + 0x3C); keep = (u32 *)(v.base + 0x38); res = (u32 *)(v.opt + 52);
    if (*maj > major || (*maj == major && *min > minor) || (major == 3 && *res >= 0x30000UL && *res < 0xB0000UL)) {
        /* the program's own number stays readable in the last two of the DOS
         * header's reserved words, right before the PE header's offset
         * (shimapi145.c, shimapi115.c).  Not in the reserved field behind the
         * version (Win32VersionValue): the common language runtime refuses an
         * image with a number there (measured: .NET 2.0 SP1 on NT 3.1, every
         * program ended with 8007000B).  Files an older RetroExtender
         * prepared that way are set right. */
        u32 own = *maj > major || (*maj == major && *min > minor) ? ((u32)*maj << 16) | *min : *res;
        if (major == 3) {
            *res = 0;
            if (lf >= 0x40 && *keep == 0) *keep = own;
        }
        if (*maj > major || (*maj == major && *min > minor)) { *maj = (u16)major; *min = (u16)minor; }
        of = fopen(path, "r+b");
        if (!of) { pe_close(&v); return REXPE_ERR_WRITE; }
        fseek(of, (long)((u8 *)maj - v.base), SEEK_SET);
        fwrite(maj, 2, 4, of);            /* the two adjacent u16 fields, the reserved one   */
        if (lf >= 0x40) { fseek(of, 0x38L, SEEK_SET); fwrite(keep, 4, 1, of); }
        fclose(of);
        if (changed) *changed = 1;
    }
    pe_close(&v);
    return REXPE_OK;
}

/* Windows 95 / 98 / ME commit the pages of a stack one by one, when the page
 * below is touched for the first time.  Its exception dispatcher cannot do
 * that for itself: an exception raised with less room left in the page than
 * the dispatcher needs ends the program ("invalid page fault in KERNEL32.DLL
 * at bff858cd", measured on Windows 95 with Notepad++ 8.9.9.1 in a new
 * thread).  A program built today has one page to begin with and raises
 * exceptions all the time.  So more of its stack is there from the start,
 * for the first thread and for every thread created without a size. */
int rexpe_stack_commit(const char *path, unsigned long min)
{
    PEV v; int rc; u32 *res, *com; FILE *of;
    rc = pe_open2(path, &v, NULL, 0, 1);
    if (rc != REXPE_OK) return rc;
    if (v.is64) { pe_close(&v); return REXPE_ERR_NOTFOUND; }
    res = (u32 *)(v.opt + 72); com = (u32 *)(v.opt + 76);
    if (min > *res / 2) min = *res / 2;
    min &= ~0xFFFUL;
    if (*com < min) {
        *com = (u32)min;
        of = fopen(path, "r+b");
        if (!of) { pe_close(&v); return REXPE_ERR_WRITE; }
        fseek(of, (long)((u8 *)com - v.base), SEEK_SET);
        fwrite(com, 4, 1, of);
        fclose(of);
    }
    pe_close(&v);
    return REXPE_OK;
}

/* NT 3.1's LdrFindResource_U tries a list of languages (the one asked for, its primary, 0,
 * 0x400, 0x800, the thread's, the defaults, 0x409, "the first") with a binary search per
 * language.  When a search runs out of entries on its "lower half" side instead of ending on
 * a single entry, the routine leaves with STATUS_UNSUCCESSFUL and never reaches the next
 * language (read from the NT 3.1 NTDLL; FindResource then fails with ERROR_GEN_FAILURE).
 * With the 35 languages of the ReactOS DLLs 0x800 does that: none of comctl32's dialogs and
 * strings could be found.  A directory with a single entry always works, so each resource
 * keeps only the language this machine would show. */
int rexpe_one_language(const char *path, unsigned lang, int *changed)
{
    PEV v; int rc, n = 0; long ro; u8 *res; u32 i, j, nt, nn; FILE *of;
    if (changed) *changed = 0;
    rc = pe_open2(path, &v, NULL, 0, 1);
    if (rc != REXPE_OK) return rc;
    if (v.nrva <= 2 || !v.dd[2].VirtualAddress || (ro = rva2off(&v, v.dd[2].VirtualAddress)) < 0) { pe_close(&v); return REXPE_OK; }
    res = v.base + ro;
#define RDIR_OK(o) ((long)(ro + (o) + 16) <= v.size)
#define RDIR_N(o) ((u32)*(u16 *)(res + (o) + 12) + *(u16 *)(res + (o) + 14))
#define RENT(o, k) ((u32 *)(res + (o) + 16 + 8 * (k)))
    nt = RDIR_OK(0) ? RDIR_N(0) : 0;
    for (i = 0; i < nt && (long)(ro + 16 + 8 * (i + 1)) <= v.size; i++) {
        u32 to = RENT(0, i)[1];
        if (!(to & 0x80000000UL)) continue;
        to &= 0x7FFFFFFFUL;
        if (!RDIR_OK(to)) continue;
        nn = RDIR_N(to);
        for (j = 0; j < nn && (long)(ro + to + 16 + 8 * (j + 1)) <= v.size; j++) {
            u32 lo = RENT(to, j)[1], cnt, k, pick = 0, rank = 9;
            if (!(lo & 0x80000000UL)) continue;
            lo &= 0x7FFFFFFFUL;
            if (!RDIR_OK(lo)) continue;
            cnt = RDIR_N(lo);
            if (cnt < 2 || (long)(ro + lo + 16 + 8 * cnt) > v.size) continue;
            for (k = 0; k < cnt; k++) {
                u32 id = RENT(lo, k)[0], r;
                r = id == lang ? 0 : (id & 0x3FF) == (lang & 0x3FF) ? 1 : id == 0x409 ? 2 : id == 0 ? 3 : (id & 0x3FF) == 9 ? 4 : 5;
                if (r < rank) { rank = r; pick = k; }
            }
            if (pick) { RENT(lo, 0)[0] = RENT(lo, pick)[0]; RENT(lo, 0)[1] = RENT(lo, pick)[1]; }
            *(u16 *)(res + lo + 12) = 0; *(u16 *)(res + lo + 14) = 1;
            n++;
        }
    }
#undef RDIR_OK
#undef RDIR_N
#undef RENT
    if (n) {
        of = fopen(path, "r+b");
        if (!of) { pe_close(&v); return REXPE_ERR_WRITE; }
        fseek(of, ro, SEEK_SET);
        put_n(res, (size_t)(v.size - ro < (long)v.dd[2].Size ? v.size - ro : (long)v.dd[2].Size), of);
        fclose(of);
        if (changed) *changed = n;
    }
    pe_close(&v);
    return REXPE_OK;
}

/* Windows 9x turns a program's resource directory into the 16-bit form of
 * Windows 3.x when it loads the image, where bit 15 of a numeric resource ID
 * marks "a number, not a name": an ID of 8000h or more cannot be
 * represented, and the loader refuses the whole image with ERROR_BAD_FORMAT
 * (KERNEL32 of Windows 95, the resource walk called before the image is
 * mapped; Electron's electron.exe carries 21 cursor groups numbered 49580
 * and up).  So on 9x each such ID becomes ID & 7FFFh - when that number is
 * not taken in the same directory - and the entries are sorted again; REXUNI
 * looks a resource up under the lowered ID when the original one is not
 * found (src/uni).  Returns REXPE_OK; *changed = IDs renumbered. */
static void res_sort_ids(u8 *dir)
{
    u32 nn = *(u16 *)(dir + 12), ni = *(u16 *)(dir + 14), i, j;
    u32 *e = (u32 *)(dir + 16) + 2 * nn;            /* the ID entries follow the named ones */
    for (i = 1; i < ni; i++)
        for (j = i; j > 0 && e[2 * (j - 1)] > e[2 * j]; j--) {
            u32 a = e[2 * j], b = e[2 * j + 1];
            e[2 * j] = e[2 * (j - 1)]; e[2 * j + 1] = e[2 * (j - 1) + 1];
            e[2 * (j - 1)] = a; e[2 * (j - 1) + 1] = b;
        }
}
int rexpe_low_resids(const char *path, int *changed)
{
    PEV v; int rc, n = 0; long ro; u8 *res; u32 i, j, nt, rs; FILE *of;
    if (changed) *changed = 0;
    rc = pe_open2(path, &v, NULL, 0, 1);
    if (rc != REXPE_OK) return rc;
    if (v.nrva <= 2 || !v.dd[2].VirtualAddress || (ro = rva2off(&v, v.dd[2].VirtualAddress)) < 0) { pe_close(&v); return REXPE_OK; }
    res = v.base + ro;
    rs = v.dd[2].Size;
    if ((long)(ro + rs) > v.size) rs = (u32)(v.size - ro);
    if (rs < 16) { pe_close(&v); return REXPE_OK; }
    nt = (u32)*(u16 *)(res + 12) + *(u16 *)(res + 14);
    for (i = 0; i < nt && 16 + 8 * (i + 1) <= rs; i++) {
        u32 to = ((u32 *)(res + 16))[2 * i + 1], cnt, nn, moved = 0;
        if (!(to & 0x80000000UL)) continue;
        to &= 0x7FFFFFFFUL;
        if (to + 16 > rs) continue;
        nn = *(u16 *)(res + to + 12); cnt = nn + *(u16 *)(res + to + 14);
        if (to + 16 + 8 * cnt > rs) continue;
        for (j = nn; j < cnt; j++) {
            u32 *id = (u32 *)(res + to + 16) + 2 * j, k, low, taken = 0;
            if (*id < 0x8000UL || *id > 0xFFFFUL) continue;
            low = *id & 0x7FFFUL;
            for (k = nn; k < cnt; k++) if (((u32 *)(res + to + 16))[2 * k] == low) taken = 1;
            if (taken) continue;
            *id = low; n++; moved = 1;
        }
        if (moved) res_sort_ids(res + to);
    }
    if (n) {
        of = fopen(path, "r+b");
        if (!of) { pe_close(&v); return REXPE_ERR_WRITE; }
        fseek(of, ro, SEEK_SET);
        put_n(res, rs, of);
        fclose(of);
        if (changed) *changed = n;
    }
    pe_close(&v);
    return REXPE_OK;
}

/* Windows 9x: the pages holding import address tables become writable.
 * The 9x loader binds the IAT in place, but a page of a section without
 * IMAGE_SCN_MEM_WRITE is paged back in from the image file when it is
 * needed again, bound slots and all lost: Electron's electron.exe (IAT in
 * its 32 MB .rdata, 256 MB machine) was seen on Windows 95 with
 * KERNEL32!VirtualProtect bound at the entry point and, once the page had
 * been discarded, its slot holding the file's hint/name RVA again (gdb on
 * the VM; the call through it then faulted).  Pages of a writable section
 * go to the swap file instead.  *changed = sections changed */
int rexpe_iat_writable(const char *path, int nodir, int *changed)
{
    PEV v; int rc, n = 0, i; u32 lo, hi, k;
    if (changed) *changed = 0;
    rc = pe_open2(path, &v, NULL, 0, 1);
    if (rc != REXPE_OK) return rc;
    if (v.is64) { pe_close(&v); return REXPE_OK; }
    if (nodir && v.nrva > 12 && v.dd[12].VirtualAddress && v.dd[12].Size) { pe_close(&v); return REXPE_OK; }
    for (i = v.nsec - 1; i >= 0; i--) {
        u32 va = v.sec[i].VirtualAddress, sz = v.sec[i].VirtualSize ? v.sec[i].VirtualSize : v.sec[i].SizeOfRawData;
        lo = 0xFFFFFFFFu; hi = 0;
        if (v.nrva > 12 && v.dd[12].VirtualAddress && v.dd[12].Size && v.dd[12].VirtualAddress < va + sz && v.dd[12].VirtualAddress + v.dd[12].Size > va) {
            lo = v.dd[12].VirtualAddress < va ? va : v.dd[12].VirtualAddress;
            hi = v.dd[12].VirtualAddress + v.dd[12].Size > va + sz ? va + sz : v.dd[12].VirtualAddress + v.dd[12].Size;
        }
        if (v.nrva > 1 && v.dd[1].VirtualAddress) {          /* every descriptor's FirstThunk, to its last address */
            for (k = 0; ; k++) {
                long io = rva2off(&v, v.dd[1].VirtualAddress + k * 20), to; IMPD *d; u32 e;
                if (io < 0 || io + 20 > v.size) break;
                d = (IMPD *)(v.base + io);
                if (!d->Name && !d->FirstThunk) break;
                if (d->FirstThunk < va || d->FirstThunk >= va + sz) continue;
                for (e = 0; d->FirstThunk + (e + 1) * 4 < va + sz; e++) {
                    if ((to = rva2off(&v, (d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk) + e * 4)) < 0 || to + 4 > v.size || !*(u32 *)(v.base + to)) break;
                    d = (IMPD *)(v.base + io);
                }
                if (d->FirstThunk < lo) lo = d->FirstThunk;
                if (d->FirstThunk + (e + 1) * 4 > hi) hi = d->FirstThunk + (e + 1) * 4;
            }
        }
        /* only these pages: _except_handler3 of Visual C++ 2005 and later calls no handler whose table lies in a
         * section that can be written to (Pale Moon's MOZJS.DLL on 98: "caused an exception 406D1388H") */
        if (lo < hi && !(v.sec[i].Characteristics & SCN_WRITE)) { split_writable(&v, i, lo, hi); n++; }
    }
    if (n) {
        cor_sections(&v, v.nsec);
        rc = pe_writeback(&v, path);
        if (rc != REXPE_OK) { pe_close(&v); return rc; }
        if (changed) *changed = n;
    }
    pe_close(&v);
    return REXPE_OK;
}

/* ---- preferred load address ----------------------------------------------- */
int rexpe_span(const char *path, unsigned long *base, unsigned long *size, int *flags)
{
    PEV v; int rc, f = 0;
    rc = pe_open2(path, &v, NULL, 0, 1);
    if (rc != REXPE_OK) return rc;
    if (v.fh->Characteristics & 0x2000) f |= REXPE_SPAN_DLL;
    if (v.is64) f |= REXPE_SPAN_64;
    if (v.fh->Machine == 0x014C) f |= REXPE_SPAN_X86;
    if (!(v.fh->Characteristics & 0x0001)) f |= REXPE_SPAN_MOVABLE;       /* relocations not stripped */
    if (base) *base = v.is64 ? 0 : *(u32 *)(v.opt + 28);
    /* (a file whose reads of the PEB are changed gets its relocation table a second time, in REX's section: Firefox 115's XUL.DLL
     * grew by 3.8 MB into the room of the DLL above it, and Windows 98 had to move all of its 120 MB at each start) */
    if (size) *size = v.opt_sizeofimage + (!v.is64 && v.nrva > 5 && v.dd[5].VirtualAddress && v.dd[5].Size < v.opt_sizeofimage ? v.dd[5].Size : 0);
    if (flags) *flags = f;
    pe_close(&v);
    return REXPE_OK;
}

/* May path, prepared before from orig, be prepared again by rexpe_set_again?
 * It has the mark, is that program and stands at the same address (base, 0 is
 * the original's own). */
int rexpe_can_again(const char *path, const char *orig, unsigned long base)
{
    PEV p, o; int ok = 0, i, k, n = 0;
    if (pe_open2(path, &p, NULL, 0, 1) != REXPE_OK) return 0;
    if (pe_open2(orig, &o, NULL, 0, 1) != REXPE_OK) { pe_close(&p); return 0; }
    if (((DOSH *)p.base)->e_lfanew >= MARK_AT + 4 && *(u32 *)(p.base + MARK_AT) == (p.is64 ? REX_MARK : REX_MARK2) && ((DOSH *)p.base)->e_lfanew == ((DOSH *)o.base)->e_lfanew &&
        !o.is64 && !p.is64 && p.size > o.size && p.fh->TimeDateStamp == o.fh->TimeDateStamp && *(u32 *)(p.opt + 4) == *(u32 *)(o.opt + 4) &&
        *(u32 *)(p.opt + 28) == (base ? (u32)base : *(u32 *)(o.opt + 28))) {
        for (i = 0; i < o.nsec; i++) {                       /* every section where it was (one may be split, one gone: split_writable, pe_slim) */
            if (!o.sec[i].SizeOfRawData) { n++; continue; }
            for (k = 0; k < p.nsec; k++) if (p.sec[k].VirtualAddress == o.sec[i].VirtualAddress && p.sec[k].PointerToRawData == o.sec[i].PointerToRawData) break;
            if (k < p.nsec || (o.nrva > 5 && o.sec[i].VirtualAddress == o.dd[5].VirtualAddress)) n++;
        }
        ok = n == o.nsec;
    }
    pe_close(&o); pe_close(&p);
    return ok;
}

/* the file bytes of a fixup at rva, n bytes long: NULL when they are not all
 * inside one section's data in the file */
static u8 *fix_at(PEV *v, u32 rva, u32 n)
{
    int i;
    for (i = 0; i < v->nsec; i++) {
        u32 va = v->sec[i].VirtualAddress, raw = v->sec[i].SizeOfRawData;
        if (rva >= va && rva - va < raw) {
            if (rva - va + n > raw || (long)(v->sec[i].PointerToRawData + (rva - va) + n) > v->size) return NULL;
            if (v->lf) pe_load(v, i);
            if (v->bad) return NULL;
            return v->base + v->sec[i].PointerToRawData + (rva - va);
        }
    }
    return NULL;
}

/* prepared again: the table is read, each section is moved when it is read, and
 * those that hold imports are read now - what an older RetroExtender changed
 * there must not stay */
static int again_ready(PEV *v)
{
    static const int D[] = { 1, 2, 9, 12, 13 }; int i, k; long o; u32 q; IMPD *d;
    if (g_newbase && g_newbase != *(u32 *)(v->opt + 28)) {
        if (v->is64 || (v->fh->Characteristics & 0x0001) || (g_newbase & 0xFFFFUL) || v->nrva <= 5 || !v->dd[5].VirtualAddress) return REXPE_ERR_FORMAT;
        o = rva2off(v, v->dd[5].VirtualAddress);
        if (o < 0 || o + (long)v->dd[5].Size > v->size) return REXPE_ERR_FORMAT;
        for (i = 0; i < v->nsec; i++) { if (v->sec[i].VirtualAddress == v->dd[5].VirtualAddress) v->rsec = i + 1; else if (v->lz[i]) return REXPE_ERR_FORMAT; }
        if (!v->rsec) return REXPE_ERR_FORMAT;               /* (the table inside another section: the long way) */
        v->ro = o; v->rsz = v->dd[5].Size; v->delta = g_newbase - *(u32 *)(v->opt + 28);
        *(u32 *)(v->opt + 28) = g_newbase;
    }
    for (i = 0; i < 5; i++) if ((int)v->nrva > D[i] && v->dd[D[i]].VirtualAddress) rva2off(v, v->dd[D[i]].VirtualAddress);
    if (!v->is64 && v->nrva > 9 && v->dd[9].VirtualAddress && (o = rva2off(v, v->dd[9].VirtualAddress)) >= 0 && o + 24 <= v->size && (q = *(u32 *)(v->base + o + 12)) != 0)
        rva2off(v, q - *(u32 *)(v->opt + 28));                                       /* the callbacks' addresses (moved by now) */
    if (v->nrva > 13 && v->dd[13].VirtualAddress && (o = rva2off(v, v->dd[13].VirtualAddress)) >= 0)
        for (; o + 32 <= v->size && *(u32 *)(v->base + o + 4); o += 32)              /* delay-load: name, handle, addresses, names, bound, unload */
            for (k = 1; k < 7; k++) {
                q = *(u32 *)(v->base + o + 4 * k);
                if (q) rva2off(v, (*(u32 *)(v->base + o) & 1) || v->is64 ? q : q - *(u32 *)(v->opt + 28));
            }
    o = v->dd[DDIR_IMPORT].VirtualAddress ? rva2off(v, v->dd[DDIR_IMPORT].VirtualAddress) : -1;
    if (o >= 0) for (d = (IMPD *)(v->base + o); d->Name || d->FirstThunk; d++) { rva2off(v, d->Name); rva2off(v, d->FirstThunk); if (d->OriginalFirstThunk) rva2off(v, d->OriginalFirstThunk); }
    return v->bad ? REXPE_ERR_MEM : REXPE_OK;
}
/* every entry of the relocation table applied to the image in memory, and its
 * new address into the header.  Two passes: first only look (an entry that
 * cannot be applied leaves the image untouched), then apply. */
static int pe_move(PEV *v, u32 newbase)
{
    u32 delta, pos, dsz; long ro; u8 *rel; int pass;
    if (v->is64 || (v->fh->Characteristics & 0x0001) || (newbase & 0xFFFFUL)) return REXPE_ERR_FORMAT;
    delta = newbase - *(u32 *)(v->opt + 28);
    if (!delta) return REXPE_OK;
    dsz = (v->nrva > 5 && v->dd[5].VirtualAddress) ? v->dd[5].Size : 0;
    ro = dsz ? rva2off(v, v->dd[5].VirtualAddress) : -1;
    if (dsz && (ro < 0 || ro + (long)dsz > v->size)) return REXPE_ERR_FORMAT;
    rel = dsz ? v->base + ro : NULL;
    for (pass = 0; pass < 2; pass++) {
        for (pos = 0; pos + 8 <= dsz; ) {
            u32 page = *(u32 *)(rel + pos), bsz = *(u32 *)(rel + pos + 4), k, n; u8 *pg;
            if (!bsz) break;                               /* padding at the end of the table */
            if (bsz < 8 || (bsz & 1) || pos + bsz > dsz) return REXPE_ERR_FORMAT;
            n = (bsz - 8) / 2;
            pg = fix_at(v, page, 0x1000);                  /* the whole page in one section: no search for each entry */
            for (k = 0; k < n; k++) {
                u16 e = *(u16 *)(rel + pos + 8 + 2 * k); u32 type = e >> 12, o = e & 0xFFF; u8 *t;
                if (type == 0) continue;                   /* IMAGE_REL_BASED_ABSOLUTE: filler */
                if (type == 3) {                           /* HIGHLOW */
                    t = pg && o <= 0xFFC ? pg + o : fix_at(v, page + o, 4);
                    if (!t) return REXPE_ERR_FORMAT;
                    if (pass) *(u32 *)t += delta;
                } else if (type == 1 || type == 2) {       /* HIGH / LOW: one half of the address */
                    t = fix_at(v, page + o, 2);
                    if (!t || (type == 1 && (delta & 0xFFFF))) return REXPE_ERR_FORMAT;
                    if (pass) *(u16 *)t = (u16)(*(u16 *)t + (type == 1 ? (delta >> 16) : (delta & 0xFFFF)));
                } else return REXPE_ERR_FORMAT;            /* a kind x86 images do not carry */
            }
            pos += bsz;
        }
    }
    *(u32 *)(v->opt + 28) = newbase;
    return REXPE_OK;
}

int rexpe_rebase(const char *path, unsigned long newbase, int *changed)
{
    PEV v; int rc; u32 old;
    if (changed) *changed = 0;
    rc = pe_open2(path, &v, NULL, 0, 1);
    if (rc != REXPE_OK) return rc;
    old = v.is64 ? 0 : *(u32 *)(v.opt + 28);
    rc = pe_move(&v, (u32)newbase);
    if (rc == REXPE_OK && old != (u32)newbase) {
        rc = pe_writeback(&v, path);
        if (rc == REXPE_OK && changed) *changed = 1;
    }
    pe_close(&v);
    return rc;
}

int rexpe_unbind(const char *path, int *changed)
{
    PEV v; int rc, n = 0; long io;
    if (changed) *changed = 0;
    rc = pe_open2(path, &v, NULL, 0, 1);
    if (rc != REXPE_OK) return rc;
    if (v.nrva > DDIR_BOUND && (v.dd[DDIR_BOUND].VirtualAddress || v.dd[DDIR_BOUND].Size)) {
        v.dd[DDIR_BOUND].VirtualAddress = 0; v.dd[DDIR_BOUND].Size = 0; n++;
    }
    if (v.nrva > DDIR_IMPORT && v.dd[DDIR_IMPORT].VirtualAddress && (io = rva2off(&v, v.dd[DDIR_IMPORT].VirtualAddress)) >= 0) {
        IMPD *d = (IMPD *)(v.base + io);
        for (; (long)((u8 *)(d + 1) - v.base) <= v.size && (d->Name || d->FirstThunk); d++)
            if (d->TimeDateStamp && d->OriginalFirstThunk) {       /* bound: the names are still there to bind by */
                long fo = rva2off(&v, d->FirstThunk), oo = rva2off(&v, d->OriginalFirstThunk); u32 k;
                if (fo < 0 || oo < 0) continue;
                for (k = 0; (long)(oo + 4 * (k + 1)) <= v.size && (long)(fo + 4 * (k + 1)) <= v.size && *(u32 *)(v.base + oo + 4 * k); k++)
                    *(u32 *)(v.base + fo + 4 * k) = *(u32 *)(v.base + oo + 4 * k);
                d->TimeDateStamp = 0; d->ForwarderChain = 0; n++;
            }
    }
    if (n && !v.is64) {
        if (pe_writeback(&v, path) != REXPE_OK) { pe_close(&v); return REXPE_ERR_WRITE; }
        if (changed) *changed = 1;
    }
    pe_close(&v);
    return REXPE_OK;
}

int rexpe_is_dll(const char *path)
{
    PEV v; int rc, dll;
    rc = pe_open2(path, &v, NULL, 0, 1);
    if (rc != REXPE_OK) return -rc;
    dll = (v.fh->Characteristics & 0x2000) != 0;
    pe_close(&v);
    return dll;
}

/* a .NET assembly?  0 no; 1 its code is IL only and MSCOREE.DLL its only
 * import: the CLR checks exactly that when it loads one ("one import
 * descriptor, mscoree"), so such a file must never have its imports changed;
 * 2 it has native code or imports as well (C++/CLI, System.Data): prepared
 * like any other image */
int rexpe_managed(const char *path)
{
    PEV v; int r = 0; long co, io; const u8 *d;
    if (pe_open2(path, &v, NULL, 0, 1) != REXPE_OK) return 0;
    if (v.nrva > 14 && v.dd[14].VirtualAddress && (co = rva2off(&v, v.dd[14].VirtualAddress)) >= 0 && co + 20 <= v.size) {
        r = (*(u32 *)(v.base + co + 16) & 1) ? 1 : 2;           /* COMIMAGE_FLAGS_ILONLY */
        if (r == 1 && v.dd[DDIR_IMPORT].VirtualAddress && (io = rva2off(&v, v.dd[DDIR_IMPORT].VirtualAddress)) >= 0 && io + 40 <= v.size) {
            long no;
            d = v.base + io;
            no = rva2off(&v, *(const u32 *)(d + 12));
            if (*(const u32 *)(d + 20 + 12) || no < 0 || no + 12 > v.size || !ieq((const char *)(v.base + no), "mscoree.dll")) r = 2;
        }
    }
    pe_close(&v);
    return r;
}

int rexpe_has_tls(const char *path)
{
    PEV v; int rc, has;
    rc = pe_open2(path, &v, NULL, 0, 1);
    if (rc != REXPE_OK) return 0;
    has = v.nrva > 9 && v.dd[9].VirtualAddress != 0;
    pe_close(&v);
    return has;
}

/* Windows 95 loads a DLL with a TLS directory only together with the program:
 * LoadLibrary fails with ERROR_DLL_INIT_FAILED before the DLL's entry point is
 * called (KERNEL32 of 95 RTM, bff95e3b: a directory, and the module was not
 * there at process start).  REXCORE looks after the storage itself, called by
 * the entry stub (rexpe_tls_entry), so on 9x the directory's address moves
 * from the VirtualAddress field to the Size field, which that loader does not
 * read.  Bit 31: no code of the DLL uses thread-local storage at all (no
 * access to fs:[2Ch]) - every DLL built by GCC has a directory, for its
 * callbacks - and it needs none of the 64 TlsAlloc indexes. */
int rexpe_tls_hide(const char *path)
{
    PEV v; int rc, i, uses = 0; u32 k, a;
    rc = pe_open2(path, &v, NULL, 0, 1);
    if (rc != REXPE_OK) return rc;
    rc = REXPE_ERR_NOTFOUND;
    if (v.is64 || v.nrva <= 9 || !v.dd[9].VirtualAddress) goto done;
    for (i = 0; i < v.nsec && !uses; i++) {
        SECH *s = &v.sec[i]; const u8 *p; u32 len = s->SizeOfRawData;
        if (!(s->Characteristics & (0x20000000UL | SCN_CODE)) || !len) continue;
        if (rva2off(&v, s->VirtualAddress) < 0) continue;      /* (reads the section) */
        if (s->VirtualSize && s->VirtualSize < len) len = s->VirtualSize;
        p = v.base + s->PointerToRawData;
        for (k = 0; k + 7 <= len; k++)
            if (p[k] == 0x64 && ((p[k + 1] == 0xA1 && p[k + 2] == 0x2C && !p[k + 3] && !p[k + 4] && !p[k + 5]) ||
                                 (p[k + 1] == 0x8B && (p[k + 2] & 0xC7) == 0x05 && p[k + 3] == 0x2C && !p[k + 4] && !p[k + 5] && !p[k + 6]))) { uses = 1; break; }
    }
    a = v.dd[9].VirtualAddress;
    v.dd[9].Size = a | (uses ? 0 : 0x80000000UL); v.dd[9].VirtualAddress = 0;
    rc = pe_writeback(&v, path);
done:
    pe_close(&v);
    return rc;
}
/* A DLL with thread-local storage that is loaded at run time: systems older
 * than Windows Vista give it no TLS index (its _tls_index stays 0 and its
 * code then uses another module's block).  REXCORE assigns one - but has to
 * do so before any code of the DLL runs.  So the entry point of such a DLL
 * (x86, already carrying an import of REXCORE.DLL!RexTlsEntry, see the
 * callers) is replaced by a stub in the last section:
 *
 *     call $+5 / pop eax
 *     push [esp+12] (three times: reserved, reason, module)
 *     call [eax + slot]            ; REXCORE!RexTlsEntry(module, reason, reserved)
 *     jmp  original entry          ; or "mov eax,1 / ret 12" when there was none
 *
 * Position independent: no base relocation is needed.  REXPE_OK when the
 * stub is in place (or was already), REXPE_ERR_NOTFOUND when the image is
 * not such a DLL.
 *
 * rexpe_set_tlscb (Windows NT 3.x): the callbacks are REXCORE's to call, for
 * every such DLL.  NT 3.1's NTDLL calls those of a DLL loaded at run time as
 * well, or does not, by what the heap block of its module entry held before:
 * the field that decides (TlsIndex) is never written for such a DLL (read in
 * LdrpAllocateDataTableEntry, 7400h, and LdrShutdownThread, 569Fh).  Called by
 * both, Chrome 159's thread end ran twice and copied from address 0 - "tab
 * crashed", in some processes and not in others.  So the directory names an
 * empty list, and the real one's address stands before it, beside the stub:
 *     "REXT", RVA of the list, 0 */
static int g_tlscb;
void rexpe_set_tlscb(int on) { g_tlscb = on; }
int rexpe_tls_entry(const char *path)
{
    long cbo = -1; u32 cbv = 0;
    PEV v; int rc, i, last = -1, q, k = 0, grow = 0, stub_sec = -1; long io, eo, chain_at = -1;
    u32 slot = 0, ep, used, stubrva, newimg, chain_rva = 0, inner = 0, target; u8 c[64]; long rel;
    SECH *s; FILE *f;
    rc = pe_open2(path, &v, NULL, 0, 1);
    if (rc != REXPE_OK) return rc;
    rc = REXPE_ERR_NOTFOUND;
    if (v.is64 || v.nrva <= 9 || !v.dd[9].VirtualAddress || !v.dd[DDIR_IMPORT].VirtualAddress) goto done;
    io = rva2off(&v, v.dd[DDIR_IMPORT].VirtualAddress);
    if (io < 0) goto done;
    for (; io + (long)sizeof(IMPD) <= v.size; io += (long)sizeof(IMPD)) {
        IMPD *d = (IMPD *)(v.base + io); long no, to;
        if (!d->Name && !d->FirstThunk) break;
        no = pe_peek(&v, d->Name, 12);                       /* (with its end) */
        if (no < 0 || !ieq((const char *)(v.base + no), "REXCORE.DLL")) continue;
        to = rva2off(&v, d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk);
        if (to < 0) continue;
        for (q = 0; *(u32 *)(v.base + to + (long)q * 4); q++) {
            u32 e = *(u32 *)(v.base + to + (long)q * 4); long ho;
            if (e & 0x80000000UL) continue;
            ho = rva2off(&v, e);
            if (ho >= 0 && strcmp((const char *)(v.base + ho + 2), "RexTlsEntry") == 0) { slot = d->FirstThunk + (u32)q * 4; break; }
        }
        if (slot) break;
    }
    if (!slot) goto done;
    ep = *(u32 *)(v.opt + 16);
    if (ep && (eo = pe_peek(&v, ep, 13)) >= 0 && v.base[eo] == 0xE8 && memcmp(v.base + eo + 1, "\0\0\0\0\x58\xFF\x74\x24\x0C", 9) == 0) {
        rc = REXPE_OK; goto done;                              /* the stub is there already */
    }
    /* an entry that is "call X / jmp Y" or "call X / mov eax,1 / ret 12" is
     * REX's own for NT 3.1 (emit_entry: X copies the import addresses into
     * place): the stub goes between the two, the copy has to come first */
    if (ep && (eo = pe_peek(&v, ep, 13)) >= 0 && v.base[eo] == 0xE8) {
        (void)rva2off(&v, ep);                                 /* (this one may be changed below) */
        if (v.base[eo + 5] == 0xE9) {
            long r; memcpy(&r, v.base + eo + 6, 4);
            chain_at = eo + 5; chain_rva = ep + 5; inner = (u32)((long)(ep + 10) + r);
            {   /* ... unless Y is the stub already */
                long yo = pe_peek(&v, inner, 10);
                if (yo >= 0 && yo + 10 <= v.size && v.base[yo] == 0xE8 && memcmp(v.base + yo + 1, "\0\0\0\0\x58\xFF\x74\x24\x0C", 9) == 0) { rc = REXPE_OK; goto done; }
            }
            for (i = 0; i < v.nsec; i++)
                if (stub_sec < 0 && ep >= v.sec[i].VirtualAddress && ep < v.sec[i].VirtualAddress + v.sec[i].SizeOfRawData) stub_sec = i;
        } else if (memcmp(v.base + eo + 5, "\xB8\x01\0\0\0\xC2\x0C\0", 8) == 0) {
            chain_at = eo + 5; chain_rva = ep + 5; inner = 0;
            for (i = 0; i < v.nsec; i++)
                if (stub_sec < 0 && ep >= v.sec[i].VirtualAddress && ep < v.sec[i].VirtualAddress + v.sec[i].SizeOfRawData) stub_sec = i;
        }
    }
    for (i = 0; i < v.nsec; i++)
        if (last < 0 || v.sec[i].VirtualAddress > v.sec[last].VirtualAddress) last = i;
    if (last < 0) goto done;
    s = &v.sec[last];
    rc = REXPE_ERR_FORMAT;
    if (rva2off(&v, s->VirtualAddress) < 0) goto done;         /* reads the section */
    used = alignup(s->VirtualSize, 4);
    if (used + 52 > s->SizeOfRawData) {
        /* no room left in the section's file data: one more file block, when the section ends the file */
        if (s->PointerToRawData + s->SizeOfRawData != (u32)v.size || !v.filealign) goto done;
        used = s->SizeOfRawData; grow = 1;
    }
    stubrva = s->VirtualAddress + used;
    c[k++] = 0xE8; c[k++] = 0; c[k++] = 0; c[k++] = 0; c[k++] = 0;       /* call $+5 */
    c[k++] = 0x58;                                                       /* pop eax  */
    for (i = 0; i < 3; i++) { c[k++] = 0xFF; c[k++] = 0x74; c[k++] = 0x24; c[k++] = 0x0C; }
    rel = (long)slot - (long)(stubrva + 5);
    c[k++] = 0xFF; c[k++] = 0x90; memcpy(c + k, &rel, 4); k += 4;        /* call [eax+rel] */
    target = chain_at >= 0 ? inner : ep;
    if (target) {
        rel = (long)target - (long)(stubrva + (u32)k + 5);
        c[k++] = 0xE9; memcpy(c + k, &rel, 4); k += 4;
    } else {
        c[k++] = 0xB8; c[k++] = 1; c[k++] = 0; c[k++] = 0; c[k++] = 0;
        c[k++] = 0xC2; c[k++] = 0x0C; c[k++] = 0;
    }
    if (g_tlscb && (cbo = pe_peek(&v, v.dd[9].VirtualAddress, 24)) >= 0) {
        u32 cb = *(u32 *)(v.base + cbo + 12);
        if (!cb) cbo = -1;
        else {
            while (k & 3) c[k++] = 0xCC;
            cb -= *(u32 *)(v.opt + 28);
            memcpy(c + k, "REXT", 4); memcpy(c + k + 4, &cb, 4); memset(c + k + 8, 0, 4);
            k += 12; cbv = *(u32 *)(v.opt + 28) + stubrva + (u32)k - 4; cbo += 12;
        }
    }
    if (!grow) memcpy(v.base + s->PointerToRawData + used, c, (size_t)k);
    else s->SizeOfRawData += v.filealign;
    s->VirtualSize = used + (u32)k;
    s->Characteristics |= 0x20000000UL | SCN_READ | SCN_CODE;
    cor_sections(&v, v.nsec);
    newimg = alignup(s->VirtualAddress + s->VirtualSize, v.secalign);
    if (newimg > *(u32 *)(v.opt + 56)) *(u32 *)(v.opt + 56) = newimg;   /* SizeOfImage */
    if (chain_at >= 0) {                    /* REX's NT 3.1 entry: copy, then the stub */
        rel = (long)stubrva - (long)(chain_rva + 5);
        v.base[chain_at] = 0xE9; memcpy(v.base + chain_at + 1, &rel, 4);
        (void)stub_sec;
    } else *(u32 *)(v.opt + 16) = stubrva;
    rc = pe_writeback(&v, path);
    if (rc == REXPE_OK && grow) {
        u8 *blk = (u8 *)calloc(1, v.filealign);
        f = blk ? fopen(path, "ab") : NULL;
        if (!f) rc = REXPE_ERR_WRITE;
        else { memcpy(blk, c, (size_t)k); if (put_n(blk, v.filealign, f) != v.filealign) rc = REXPE_ERR_WRITE; fclose(f); }
        free(blk);
    }
    if (rc == REXPE_OK && cbo >= 0) {        /* (last: an address in the image, so its relocation stays right) */
        f = fopen(path, "r+b");
        if (!f || fseek(f, cbo, SEEK_SET) || fwrite(&cbv, 4, 1, f) != 1) rc = REXPE_ERR_WRITE;
        if (f && fclose(f)) rc = REXPE_ERR_WRITE;
    }
done:
    pe_close(&v);
    return rc;
}

/* A packed DLL whose unpacker takes a sum over the DLL's own header (Petite 2:
 * "This file has been tampered with and MAY BE INFECTED BY A VIRUS!"; BASS.DLL,
 * in hundreds of games).  A header that older systems load is another one - the
 * version of the system in it alone - so for the time of its entry point the
 * DLL has the one it came with: REXCORE!RexHdrEntry puts it there, calls the
 * entry point, and takes it away again.  The stub hands over the record that
 * stands behind it:
 *
 *     call $+5 / pop eax / push [esp+12] (three times: reserved, reason, module)
 *     lea ecx,[eax+record] / push ecx / call [eax+slot] / ret 12
 *     record: "REXH", bytes of the header, RVA of the entry point, 0, the header
 *
 * rexpe_packed: is it such a DLL?  Its entry point lies in code that is
 * written to; which packer it is does not matter, the others do not look. */
int rexpe_packed(const char *path)
{
    PEV v; int i, p = 0; u32 ep;
    if (pe_open2(path, &v, NULL, 0, 1) != REXPE_OK) return 0;
    ep = *(u32 *)(v.opt + 16);
    if (!v.is64 && ep && (v.fh->Characteristics & 0x2000))
        for (i = 0; i < v.nsec; i++) if (ep >= v.sec[i].VirtualAddress && ep - v.sec[i].VirtualAddress < v.sec[i].SizeOfRawData && (v.sec[i].Characteristics & 0xA0000000UL) == 0xA0000000UL) p = 1;
    pe_close(&v); return p;
}
static u32 pre_slot(PEV *v, const char *fn)                          /* where the address of REXCORE!fn comes */
{
    long io = rva2off(v, v->dd[DDIR_IMPORT].VirtualAddress), no, to, ho; int q;
    for (; io >= 0 && io + (long)sizeof(IMPD) <= v->size; io += (long)sizeof(IMPD)) {
        IMPD *d = (IMPD *)(v->base + io);
        if (!d->Name && !d->FirstThunk) break;
        no = pe_peek(v, d->Name, 12); if (no < 0 || !ieq((const char *)(v->base + no), "REXCORE.DLL")) continue;
        to = rva2off(v, d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk);
        for (q = 0; to >= 0 && *(u32 *)(v->base + to + (long)q * 4); q++) {
            u32 e = *(u32 *)(v->base + to + (long)q * 4);
            if (!(e & 0x80000000UL) && (ho = rva2off(v, e)) >= 0 && !strcmp((const char *)(v->base + ho + 2), fn)) return d->FirstThunk + (u32)q * 4;
        }
    }
    return 0;
}
int rexpe_hdr_entry(const char *path, const char *orig)
{
    PEV v, o; int rc, i, last = 0; long eo, rel; u32 slot, ep, used, rva, n, len, have, add, target; u8 *c; SECH *s; FILE *f;
    rc = pe_open2(orig, &o, NULL, 0, 1); if (rc != REXPE_OK) return rc;
    rc = pe_open2(path, &v, NULL, 0, 1); if (rc != REXPE_OK) { pe_close(&o); return rc; }
    n = o.headers_end; len = 36 + 16 + n; c = NULL; rc = REXPE_ERR_NOTFOUND;
    if (v.is64 || !v.nsec || n > 0x1000 || n > (u32)o.size || (slot = pre_slot(&v, "RexHdrEntry")) == 0) goto done;
    for (i = 1; i < v.nsec; i++) if (v.sec[i].VirtualAddress > v.sec[last].VirtualAddress) last = i;
    s = &v.sec[last]; rc = REXPE_ERR_FORMAT; ep = *(u32 *)(v.opt + 16);
    if (rva2off(&v, s->VirtualAddress) < 0 || (c = (u8 *)calloc(1, len)) == NULL) goto done;
    used = alignup(s->VirtualSize, 4); have = s->SizeOfRawData; add = 0;
    if (used + len > have) {                                         /* more of the file: the section has to end it */
        if (s->PointerToRawData + have != (u32)v.size || !v.filealign) goto done;
        add = alignup(used + len, v.filealign) - have;
    }
    rva = s->VirtualAddress + used; target = ep;
    memcpy(c, "\xE8\0\0\0\0\x58\xFF\x74\x24\x0C\xFF\x74\x24\x0C\xFF\x74\x24\x0C\x8D\x88\x1F\0\0\0\x51\xFF\x90", 27);           /* (the record: stub + 36) */
    rel = (long)slot - (long)(rva + 5); memcpy(c + 27, &rel, 4); memcpy(c + 31, "\xC2\x0C\0", 3);
    eo = pe_peek(&v, ep, 13);
    if (eo >= 0 && v.base[eo] == 0xE8 && v.base[eo + 5] == 0xE9) {    /* REX's own entry for NT 3.1 (emit_entry): the import addresses come first */
        (void)rva2off(&v, ep); memcpy(&rel, v.base + eo + 6, 4); target = (u32)((long)(ep + 10) + rel);
        rel = (long)rva - (long)(ep + 10); memcpy(v.base + eo + 6, &rel, 4);
    } else *(u32 *)(v.opt + 16) = rva;
    rc = REXPE_OK;
    {   u8 *r = c + 36; memcpy(r, "REXH", 4); memcpy(r + 4, &n, 4); memcpy(r + 8, &target, 4); memcpy(r + 16, o.base, n); }
    if (!add) memcpy(v.base + s->PointerToRawData + used, c, len);
    else s->SizeOfRawData += add;
    s->VirtualSize = used + len; s->Characteristics |= 0x20000000UL | SCN_READ | SCN_CODE;
    if (alignup(s->VirtualAddress + s->VirtualSize, v.secalign) > *(u32 *)(v.opt + 56)) *(u32 *)(v.opt + 56) = alignup(s->VirtualAddress + s->VirtualSize, v.secalign);
    rc = pe_writeback(&v, path);
    if (rc == REXPE_OK && add) {
        u8 *b = (u8 *)calloc(1, have + add - used);
        if (!b || (f = fopen(path, "r+b")) == NULL) rc = REXPE_ERR_WRITE;
        else { memcpy(b, c, len); if (fseek(f, (long)(s->PointerToRawData + used), SEEK_SET) || put_n(b, have + add - used, f) != have + add - used) rc = REXPE_ERR_WRITE; if (fclose(f)) rc = REXPE_ERR_WRITE; }
        free(b);
    }
done:
    free(c); pe_close(&v); pe_close(&o);
    return rc;
}

int rexpe_first_export(const char *path, char *name, int namesz)
{
    PEV v; int rc; long eo, no, nm; u32 nnames;
    if (namesz < 2) return REXPE_ERR_FORMAT;
    name[0] = 0;
    rc = pe_open2(path, &v, NULL, 0, 1);
    if (rc != REXPE_OK) return rc;
    rc = REXPE_ERR_NOTFOUND;
    if (v.dd[0].VirtualAddress && (eo = rva2off(&v, v.dd[0].VirtualAddress)) >= 0) {
        nnames = *(u32 *)(v.base + eo + 24);
        no = rva2off(&v, *(u32 *)(v.base + eo + 32));
        if (nnames && no >= 0 && (nm = rva2off(&v, *(u32 *)(v.base + no))) >= 0) {
            int L = 0; const char *q = (const char *)(v.base + nm);
            while (q[L] && L < namesz - 1) { name[L] = q[L]; L++; }
            name[L] = 0;
            rc = REXPE_OK;
        }
    }
    pe_close(&v);
    return rc;
}

/* Make an exported function return at once: its first bytes become "ret"
 * (argbytes 0: cdecl) or "ret argbytes" (stdcall).  For a program feature
 * that cannot work on a host - e.g. Firefox's DLL blocklist, whose ntdll
 * hooks break LdrLoadDll on Windows NT 3.1. */
int rexpe_neuter_export(const char *path, const char *name, int argbytes)
{
    static const u32 none = 0;
    PEV v; long eo, no, fo, oo, at; u32 n, i; int rc = REXPE_ERR_NOTFOUND; FILE *f;
    if (pe_open2(path, &v, NULL, 0, 1) != REXPE_OK) return REXPE_ERR_OPEN;
    if (!v.dd[0].VirtualAddress || (eo = rva2off(&v, v.dd[0].VirtualAddress)) < 0) goto done;
    n = *(u32 *)(v.base + eo + 24);
    no = rva2off(&v, *(u32 *)(v.base + eo + 32));
    fo = rva2off(&v, *(u32 *)(v.base + eo + 28));
    oo = rva2off(&v, *(u32 *)(v.base + eo + 36));
    if (no < 0 || fo < 0 || oo < 0) goto done;
    for (i = 0; i < n; i++) {
        long nm = rva2off(&v, *(u32 *)(v.base + no + (long)i * 4));
        if (nm >= 0 && strcmp((const char *)(v.base + nm), name) == 0) {
            u16 ord = *(u16 *)(v.base + oo + (long)i * 2);
            u32 frva = *(u32 *)(v.base + fo + (long)ord * 4);
            u8 code[3];
            at = pe_peek(&v, frva, 1);
            if (at < 0) break;
            if (argbytes) { code[0] = 0xC2; code[1] = (u8)argbytes; code[2] = (u8)(argbytes >> 8); }
            else code[0] = 0xC3;
            f = fopen(path, "r+b");
            if (!f) { rc = REXPE_ERR_WRITE; break; }
            fseek(f, at, SEEK_SET);
            put_n(code, argbytes ? 3 : 1, f);
            if (((DOSH *)v.base)->e_lfanew >= 0x40 && (*(u32 *)(v.base + MARK_AT) == REX_MARK || *(u32 *)(v.base + MARK_AT) == REX_MARK2)) { fseek(f, (long)MARK_AT, SEEK_SET); fwrite(&none, 4, 1, f); }
            fclose(f);
            rc = REXPE_OK;
            break;
        }
    }
done:
    pe_close(&v);
    return rc;
}

/* ">DLL.function" of the i-th exported name when it is a forwarder (its
 * address lies inside the export directory), "" otherwise */
static void fwd_of(PEV *v, long eo, u32 i, char *out)
{
    long oo = rva2off(v, *(u32 *)(v->base + eo + 36)), fo = rva2off(v, *(u32 *)(v->base + eo + 28)), t;
    u32 lo = v->dd[0].VirtualAddress, hi = lo + v->dd[0].Size, ord, rva, n;
    out[0] = 0;
    if (oo < 0 || fo < 0) return;
    ord = *(unsigned short *)(v->base + oo + (long)i * 2);
    if (ord >= *(u32 *)(v->base + eo + 20)) return;
    rva = *(u32 *)(v->base + fo + (long)ord * 4);
    if (rva < lo || rva >= hi || (t = rva2off(v, rva)) < 0) return;
    n = (u32)strlen((const char *)(v->base + t));
    if (n == 0 || n > 126) return;
    out[0] = '>'; memcpy(out + 1, v->base + t, n + 1);
}

/* is FN in a rexpe_export_names() list?  *FWD (may be NULL) gets the
 * "DLL.function" it forwards to, or NULL */
int rexpe_export_find(const char *ex, const char *fn, const char **fwd)
{
    const char *p; size_t L = strlen(fn);
    if (fwd) *fwd = NULL;
    for (p = ex; p && *p; p += strlen(p) + 1)
        if (strncmp(p, fn, L) == 0 && (p[L] == 0 || p[L] == '>')) {
            if (fwd && p[L] == '>') *fwd = p + L + 1;
            return 1;
        }
    return 0;
}

/* every exported name of a DLL file, NUL-separated and ending in an empty
 * name (caller frees); NULL on error.  Lets REXSETUP judge an app-local DLL
 * by its file - it cannot be loaded before its own imports are patched.
 * A forwarded export is listed as "name>DLL.function" (rexpe_export_find):
 * ReactOS's MSIMG32 forwards AlphaBlend to gdi32.GdiAlphaBlend, which NT 3.1
 * does not have (measured: CPU-Z installed by REXSETUP, "entry point
 * gdi32.GdiAlphaBlend could not be located"). */
char *rexpe_export_names(const char *path)
{
    PEV v; long eo, no, fo; u32 n, i, tot = 1, nf, ob; char *out = NULL, *w;
    if (pe_open2(path, &v, NULL, 0, 1) != REXPE_OK) return NULL;
    if (!v.dd[0].VirtualAddress || (eo = rva2off(&v, v.dd[0].VirtualAddress)) < 0) goto done;
    n = *(u32 *)(v.base + eo + 24);
    no = rva2off(&v, *(u32 *)(v.base + eo + 32));
    if (no < 0) goto done;
    for (i = 0; i < n; i++) {
        long nm = rva2off(&v, *(u32 *)(v.base + no + (long)i * 4));
        if (nm >= 0) tot += (u32)strlen((const char *)(v.base + nm)) + 1 + 1 + 128;
    }
    nf = *(u32 *)(v.base + eo + 20); ob = *(u32 *)(v.base + eo + 16);
    tot += nf * 8;                                 /* "#<ordinal>" for every slot */
    out = (char *)malloc(tot);
    if (!out) goto done;
    w = out;
    for (i = 0; i < n; i++) {
        long nm = rva2off(&v, *(u32 *)(v.base + no + (long)i * 4));
        if (nm >= 0) {
            size_t L = strlen((const char *)(v.base + nm)); memcpy(w, v.base + nm, L); w += L;
            fwd_of(&v, eo, i, w); w += strlen(w) + 1;
        }
    }
    fo = rva2off(&v, *(u32 *)(v.base + eo + 28));
    for (i = 0; fo >= 0 && i < nf; i++)
        if (*(u32 *)(v.base + fo + (long)i * 4)) { sprintf(w, "#%u", (unsigned)(ob + i)); w += strlen(w) + 1; }
    *w = 0;
done:
    pe_close(&v);
    return out;
}

/* the DLL names an image imports (import directory): "a\0b\0\0" (malloc) */
char *rexpe_import_dlls(const char *path)
{
    PEV v; long io; u32 tot = 1, k; char *out = NULL, *w;
    if (pe_open2(path, &v, NULL, 0, 1) != REXPE_OK) return NULL;
    if (v.nrva < 2 || !v.dd[1].VirtualAddress || (io = rva2off(&v, v.dd[1].VirtualAddress)) < 0) goto done;
    for (k = 0; ; k++) {
        IMPD *d = (IMPD *)(v.base + io + (long)k * (long)sizeof(IMPD)); long no;
        if (!d->Name && !d->FirstThunk) break;
        if ((no = rva2off(&v, d->Name)) >= 0) tot += (u32)strlen((const char *)(v.base + no)) + 1;
    }
    out = (char *)malloc(tot);
    if (!out) goto done;
    w = out;
    for (k = 0; ; k++) {
        IMPD *d = (IMPD *)(v.base + io + (long)k * (long)sizeof(IMPD)); long no;
        if (!d->Name && !d->FirstThunk) break;
        if ((no = rva2off(&v, d->Name)) >= 0) { size_t L = strlen((const char *)(v.base + no)) + 1; memcpy(w, v.base + no, L); w += L; }
    }
    *w = 0;
done:
    pe_close(&v);
    return out;
}

/* the functions it imports from one of them: "name\0#12\0\0" (an ordinal as
 * '#' and its number; malloc, NULL when it does not import that DLL) */
char *rexpe_import_names(const char *path, const char *dll)
{
    PEV v; long io, no, to; u32 tot = 1, k, j, sz; char *out = NULL, *w = NULL; int pass, hit = 0;
    if (pe_open2(path, &v, NULL, 0, 1) != REXPE_OK) return NULL;
    if (v.nrva < 2 || !v.dd[1].VirtualAddress || (io = rva2off(&v, v.dd[1].VirtualAddress)) < 0) goto done;
    sz = v.is64 ? 8 : 4;
    for (pass = 0; pass < 2; pass++) {
        if (pass) { if (!hit || (out = (char *)malloc(tot)) == NULL) goto done; w = out; }
        for (k = 0; ; k++) {
            IMPD *d = (IMPD *)(v.base + io + (long)k * (long)sizeof(IMPD));
            if (!d->Name && !d->FirstThunk) break;
            if ((no = rva2off(&v, d->Name)) < 0 || !ieq((const char *)(v.base + no), dll)) continue;
            hit = 1;
            if ((to = rva2off(&v, d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk)) < 0) continue;
            for (j = 0; to + (long)((j + 1) * sz) <= v.size; j++) {
                u32 lo = *(u32 *)(v.base + to + j * sz), hi = v.is64 ? *(u32 *)(v.base + to + j * sz + 4) : 0;
                char num[16]; const char *n; u32 L;
                if (!lo && !hi) break;
                if ((v.is64 ? hi : lo) & 0x80000000UL) {
                    u32 o = lo & 0xFFFF; int q = 15;
                    num[q] = 0; do { num[--q] = (char)('0' + o % 10); o /= 10; } while (o);
                    num[--q] = '#'; n = num + q;
                } else {
                    if ((no = rva2off(&v, lo)) < 0) continue;
                    n = (const char *)(v.base + no + 2);
                }
                L = (u32)strlen(n) + 1;
                if (pass) { memcpy(w, n, L); w += L; } else tot += L;
            }
        }
    }
    *w = 0;
done:
    pe_close(&v);
    return out;
}

/* the same for the DLLs it delay-loads (names as RVAs only; VC6's address
 * form is skipped) */
char *rexpe_delay_dlls(const char *path)
{
    PEV v; long io; u32 tot = 1, k; char *out = NULL, *w; int pass;
    if (pe_open2(path, &v, NULL, 0, 1) != REXPE_OK) return NULL;
    if (v.nrva < 14 || !v.dd[13].VirtualAddress || (io = rva2off(&v, v.dd[13].VirtualAddress)) < 0) goto done;
    w = NULL;
    for (pass = 0; pass < 2; pass++) {
        if (pass) { out = (char *)malloc(tot); if (!out) goto done; w = out; }
        for (k = 0; k < 128 && io + (long)(k + 1) * 32 <= v.size; k++) {
            u32 *d = (u32 *)(v.base + io + (long)k * 32); long no; u32 L;
            if (!d[1]) break;
            if (!(d[0] & 1) || (no = rva2off(&v, d[1])) < 0) continue;
            L = (u32)strlen((const char *)(v.base + no)) + 1;
            if (pass) { memcpy(w, v.base + no, L); w += L; } else tot += L;
        }
    }
    *w = 0;
done:
    pe_close(&v);
    return out;
}

const char *rexpe_strerror(int code)
{
    switch (code) {
    case REXPE_OK:          return "ok";
    case REXPE_ERR_OPEN:    return "cannot open file";
    case REXPE_ERR_FORMAT:  return "not a valid PE image";
    case REXPE_ERR_NOROOM:  return "no header room for a new section";
    case REXPE_ERR_NOIMPORT:return "image has no import directory";
    case REXPE_ERR_NOTFOUND:return "none of the requested imports were present";
    case REXPE_ERR_MEM:     return "out of memory";
    case REXPE_ERR_WRITE:   return "write failed";
    default:                return "unknown error";
    }
}
