/*
 * RetroExtender - REXLDR /PREPSYS: a program's kernel driver for this system.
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
 * REXSHIM runs "REXLDR /PREPSYS <driver.sys>" when a program installs or
 * starts a kernel driver of its own (CreateService / StartService with a
 * kernel-driver service; src/shim/shimapi95.c).  When the driver imports
 * functions of NTOSKRNL.EXE / HAL.DLL this system does not have:
 *
 *   1. REXK.SYS (src/kernel/rexk.c) is put into <system>\drivers and started
 *      as the service "RexK" (once);
 *   2. the driver's NTOSKRNL.EXE and HAL.DLL imports are pointed at REXK.SYS
 *      - REXK exports every name, the system's own functions as jumps to
 *      them - the original kept in <folder>\_REX\;
 *   3. REXK learns where this system keeps a process's and a thread's id
 *      (calibration for PsGetCurrentProcessId / PsGetCurrentThreadId).
 *
 * On NT 3.x a driver linked with a file alignment under 512 bytes is first
 * laid out again (realign below), as that loader requires.
 *
 * A driver importing a name REXK does not know, or a function neither the
 * system nor REXK has, is left as it is (the system then refuses it, as it
 * would without REX).  Exit code: 0 prepared, 1 nothing to do, 2 refused /
 * error.
 */
#include <windows.h>
#include <string.h>
#include "rexknm.h"
#include "../common/rexfresh.h"

void rexsys_trace(const char *what, const char *detail, DWORD a, DWORD b);   /* rexldr.c */

typedef struct { BYTE *b; DWORD n; IMAGE_NT_HEADERS32 *nt; } SYSPE;

static BYTE *load_file(const char *path, DWORD *n)
{
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    BYTE *b = NULL; DWORD got = 0;
    *n = 0;
    if (h == INVALID_HANDLE_VALUE) return NULL;
    *n = GetFileSize(h, NULL);
    if (*n != 0xFFFFFFFFUL && *n > 0x40 && *n < 64UL * 1024 * 1024) b = (BYTE *)HeapAlloc(GetProcessHeap(), 0, *n);
    if (b && (!ReadFile(h, b, *n, &got, NULL) || got != *n)) { HeapFree(GetProcessHeap(), 0, b); b = NULL; }
    CloseHandle(h);
    return b;
}
static int open_pe(SYSPE *p, BYTE *b, DWORD n)
{
    LONG e;
    p->b = b; p->n = n;
    if (!b || n < 0x40 || b[0] != 'M' || b[1] != 'Z') return 0;
    e = *(LONG *)(b + 0x3C);
    if (e <= 0 || (DWORD)e > n - sizeof(IMAGE_NT_HEADERS32)) return 0;
    p->nt = (IMAGE_NT_HEADERS32 *)(b + e);
    return p->nt->Signature == IMAGE_NT_SIGNATURE && p->nt->FileHeader.Machine == IMAGE_FILE_MACHINE_I386;
}
static BYTE *rva_ptr(const SYSPE *p, DWORD rva, DWORD len)
{
    IMAGE_SECTION_HEADER *s = (IMAGE_SECTION_HEADER *)((BYTE *)&p->nt->OptionalHeader + p->nt->FileHeader.SizeOfOptionalHeader); int i;
    for (i = 0; i < p->nt->FileHeader.NumberOfSections; i++, s++) {
        DWORD sz = s->Misc.VirtualSize > s->SizeOfRawData ? s->Misc.VirtualSize : s->SizeOfRawData;
        if (rva >= s->VirtualAddress && rva - s->VirtualAddress < sz) {
            DWORD off = s->PointerToRawData + (rva - s->VirtualAddress);
            if (off > p->n || len > p->n - off) return NULL;
            return p->b + off;
        }
    }
    return NULL;
}

/* the names a system DLL exports (sorted, as export tables are) */
typedef struct { BYTE *file; SYSPE pe; DWORD *names; DWORD count; } EXPSET;
static int exp_load(EXPSET *x, const char *path)
{
    DWORD n; IMAGE_EXPORT_DIRECTORY *e; DWORD dir;
    memset(x, 0, sizeof *x);
    x->file = load_file(path, &n);
    if (!x->file || !open_pe(&x->pe, x->file, n)) return 0;
    dir = x->pe.nt->OptionalHeader.DataDirectory[0].VirtualAddress;
    e = (IMAGE_EXPORT_DIRECTORY *)rva_ptr(&x->pe, dir, sizeof *e);
    if (!e) return 0;
    x->names = (DWORD *)rva_ptr(&x->pe, e->AddressOfNames, e->NumberOfNames * 4);
    x->count = x->names ? e->NumberOfNames : 0;
    return x->count > 0;
}
static int exp_has(const EXPSET *x, const char *name)
{
    long lo = 0, hi = (long)x->count - 1;
    while (lo <= hi) {
        long mid = (lo + hi) / 2; const char *s = (const char *)rva_ptr(&x->pe, x->names[mid], 1); int c;
        if (!s) return 0;
        c = strcmp(name, s);
        if (!c) return 1;
        if (c < 0) hi = mid - 1; else lo = mid + 1;
    }
    return 0;
}
/* calls REXK passes on without Windows 2000's object attribute flags (rexkx.c rkx_wrap):
 * before Windows 2000 a driver that makes them goes through REXK as well */
static const char *const rexk_wrapped[] = {
    "ZwCreateFile", "ZwOpenFile", "ZwOpenKey", "ZwCreateKey", "ZwCreateSection", "ZwOpenSection",
    "ZwOpenSymbolicLinkObject", "ZwCreateSymbolicLinkObject", "ZwCreateDirectoryObject", "ZwOpenDirectoryObject",
    "ZwOpenEvent", "ZwOpenProcess", "ZwOpenThread", "ZwOpenTimer", "PsCreateSystemThread", "IoCreateFile",
    "ObOpenObjectByName", "ZwCreateEvent", "ZwCreateTimer", "ZwDeleteFile", "ZwQueryFullAttributesFile",
    "ObOpenObjectByPointer", "ObReferenceObjectByName", NULL
};
/* data REXK keeps itself where the kernel has none (rexk.c data_default,
 * late_data, rkx_seexports) */
static int rexk_data_made(const char *fn)
{
    static const char *const d[] = { "MmSystemRangeStart", "MmHighestUserAddress", "MmUserProbeAddress",
                                     "NtBuildNumber", "SeExports", "ExEventObjectType", "IoDriverObjectType", NULL };
    int i;
    for (i = 0; d[i]; i++) if (!lstrcmpA(fn, d[i])) return 1;
    return 0;
}
static int rexk_wraps(const char *name)
{
    int i;
    if ((GetVersion() & 0xFF) >= 5) return 0;
    for (i = 0; rexk_wrapped[i]; i++) if (!strcmp(rexk_wrapped[i], name)) return 1;
    return 0;
}
static char rexk_kind_of(const char *name)       /* 0 when REXK does not export it */
{
    int i;
    for (i = 0; i < REXK_NAMES; i++) if (!strcmp(rexk_names[i] + 1, name)) return rexk_names[i][0];
    return 0;
}

/* PE checksum (the same as imagehlp's CheckSumMappedFile) */
static DWORD pe_checksum(BYTE *b, DWORD n, DWORD csoff)
{
    DWORD sum = 0, i; WORD *w = (WORD *)b;
    for (i = 0; i < n / 2; i++) {
        if (i * 2 == csoff || i * 2 == csoff + 2) continue;
        sum += w[i];
        sum = (sum & 0xFFFF) + (sum >> 16);
    }
    if (n & 1) { sum += b[n - 1]; sum = (sum & 0xFFFF) + (sum >> 16); }
    sum = (sum & 0xFFFF) + (sum >> 16);
    return sum + n;
}

/* ---- a driver laid out for the loader of Windows NT 3.x ----
 * NT 3.x loads a driver only when its FileAlignment is a multiple of 512 and
 * its SectionAlignment at least that (the kernel's image header check);
 * newer drivers are often linked with 0x80 for both, file layout = memory
 * layout.  realign() makes such an image the NT 3.x way without moving any
 * byte relative to another: the whole old image (headers included) becomes
 * one section at RVA 0x1000, so every RVA grows by 0x1000 - code addresses
 * relative to each other stay as they are; absolute addresses are fixed
 * through the image's relocations, and the RVAs stored in the import,
 * export, resource and debug tables are moved too.  Returns the new file
 * or NULL. */
#define RA_D 0x1000UL
static DWORD ra_up(DWORD v, DWORD a) { return (v + a - 1) & ~(a - 1); }
static void ra_res(BYTE *m, DWORD size, DWORD base, DWORD off, int depth)
{
    IMAGE_RESOURCE_DIRECTORY *d; IMAGE_RESOURCE_DIRECTORY_ENTRY *e; int i, n;
    if (depth > 3 || base + off + sizeof *d > size) return;
    d = (IMAGE_RESOURCE_DIRECTORY *)(m + base + off);
    n = d->NumberOfNamedEntries + d->NumberOfIdEntries;
    e = (IMAGE_RESOURCE_DIRECTORY_ENTRY *)(d + 1);
    for (i = 0; i < n && (BYTE *)(e + i + 1) <= m + size; i++) {
        DWORD o = e[i].OffsetToData;
        if (o & 0x80000000UL) ra_res(m, size, base, o & 0x7FFFFFFFUL, depth + 1);
        else if (base + o + 16 <= size) *(DWORD *)(m + base + o) += RA_D;   /* IMAGE_RESOURCE_DATA_ENTRY.OffsetToData */
    }
}
static BYTE *realign(BYTE *b, DWORD n, DWORD *outn)
{
    SYSPE p; IMAGE_NT_HEADERS32 *nt; IMAGE_SECTION_HEADER *s, *ns; IMAGE_DATA_DIRECTORY *dd;
    DWORD size, i, j, nrel = 0, *rel = NULL, relva, relsz = 0, raw, total, e;
    BYTE *m = NULL, *o = NULL, *rb;
    *outn = 0;
    if (!open_pe(&p, b, n)) return NULL;
    nt = p.nt;
    size = ra_up(nt->OptionalHeader.SizeOfImage, 0x200);
    e = *(DWORD *)(b + 0x3C);
    if (size > 32UL * 1024 * 1024 || e + 24 + nt->FileHeader.SizeOfOptionalHeader + 2 * 40 > 0x400) {
        rexsys_trace("PREPSYS: the driver's headers do not fit the new layout", "", e, size);
        return NULL;
    }
    dd = nt->OptionalHeader.DataDirectory;
    if (dd[13].VirtualAddress || dd[14].VirtualAddress || !dd[5].VirtualAddress) {
        rexsys_trace("PREPSYS: the driver's layout cannot be moved (delay imports, .NET or no relocations)", "", 0, 0);
        return NULL;
    }
    /* the image as the loader would map it */
    m = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size);
    if (!m) return NULL;
    memcpy(m, b, nt->OptionalHeader.SizeOfHeaders < n ? nt->OptionalHeader.SizeOfHeaders : n);
    s = (IMAGE_SECTION_HEADER *)((BYTE *)&nt->OptionalHeader + nt->FileHeader.SizeOfOptionalHeader);
    for (i = 0; i < nt->FileHeader.NumberOfSections; i++) {
        DWORD c = s[i].SizeOfRawData;
        if (s[i].Misc.VirtualSize && c > s[i].Misc.VirtualSize) c = s[i].Misc.VirtualSize;
        if (s[i].PointerToRawData + c > n || s[i].VirtualAddress + c > size) goto bad;
        memcpy(m + s[i].VirtualAddress, b + s[i].PointerToRawData, c);
    }
    /* relocations: every absolute address gains RA_D */
    rel = (DWORD *)HeapAlloc(GetProcessHeap(), 0, (dd[5].Size + 8) * 2);
    if (!rel) goto bad;
    for (i = 0; i + 8 <= dd[5].Size;) {
        IMAGE_BASE_RELOCATION *r = (IMAGE_BASE_RELOCATION *)(m + dd[5].VirtualAddress + i); WORD *w;
        if (dd[5].VirtualAddress + i + 8 > size || r->SizeOfBlock < 8 || r->SizeOfBlock > dd[5].Size - i) break;
        w = (WORD *)(r + 1);
        for (j = 0; j < (r->SizeOfBlock - 8) / 2; j++) {
            DWORD t = w[j] >> 12, a = r->VirtualAddress + (w[j] & 0xFFF);
            if (t == 0) continue;
            if (t != 3 || a + 4 > size) goto bad;
            *(DWORD *)(m + a) += RA_D;
            rel[nrel++] = a + RA_D;
        }
        i += r->SizeOfBlock;
    }
    /* imports */
    if (dd[1].VirtualAddress) {
        IMAGE_IMPORT_DESCRIPTOR *d = (IMAGE_IMPORT_DESCRIPTOR *)(m + dd[1].VirtualAddress);
        for (; (BYTE *)(d + 1) <= m + size && d->Name; d++) {
            DWORD arr[2]; int k;
            arr[0] = d->OriginalFirstThunk; arr[1] = d->FirstThunk;
            for (k = 0; k < 2; k++) {
                DWORD *t;
                if (!arr[k] || (k == 1 && arr[1] == arr[0])) continue;
                for (t = (DWORD *)(m + arr[k]); (BYTE *)(t + 1) <= m + size && *t; t++)
                    if (!(*t & 0x80000000UL)) *t += RA_D;
            }
            if (d->OriginalFirstThunk) d->OriginalFirstThunk += RA_D;
            d->Name += RA_D;
            if (d->FirstThunk) d->FirstThunk += RA_D;
            d->TimeDateStamp = 0; d->ForwarderChain = 0;      /* not bound any more */
        }
    }
    /* exports */
    if (dd[0].VirtualAddress && dd[0].VirtualAddress + sizeof(IMAGE_EXPORT_DIRECTORY) <= size) {
        IMAGE_EXPORT_DIRECTORY *x = (IMAGE_EXPORT_DIRECTORY *)(m + dd[0].VirtualAddress);
        DWORD *f = (DWORD *)(m + x->AddressOfFunctions), *nm = (DWORD *)(m + x->AddressOfNames);
        for (i = 0; i < x->NumberOfFunctions && (BYTE *)(f + i + 1) <= m + size; i++) if (f[i]) f[i] += RA_D;
        for (i = 0; i < x->NumberOfNames && (BYTE *)(nm + i + 1) <= m + size; i++) nm[i] += RA_D;
        x->Name += RA_D; x->AddressOfFunctions += RA_D; x->AddressOfNames += RA_D; x->AddressOfNameOrdinals += RA_D;
    }
    if (dd[2].VirtualAddress) ra_res(m, size, dd[2].VirtualAddress, 0, 0);
    /* debug directory: its data keeps its place, at a new file offset */
    if (dd[6].VirtualAddress) {
        IMAGE_DEBUG_DIRECTORY *g = (IMAGE_DEBUG_DIRECTORY *)(m + dd[6].VirtualAddress);
        for (i = 0; i < dd[6].Size / sizeof *g && (BYTE *)(g + i + 1) <= m + size; i++)
            if (g[i].AddressOfRawData) { g[i].PointerToRawData = 0x400 + g[i].AddressOfRawData; g[i].AddressOfRawData += RA_D; }
            else g[i].PointerToRawData = 0;
    }
    /* the new relocation table, in blocks of 4 KB pages */
    rb = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, nrel * 2 + (size / 0x1000 + 2) * 12 + 16);
    if (!rb) goto bad;
    for (i = 0; i < nrel;) {
        DWORD page = rel[i] & ~0xFFFUL, at = relsz; IMAGE_BASE_RELOCATION *r = (IMAGE_BASE_RELOCATION *)(rb + at); WORD *w = (WORD *)(r + 1); DWORD c = 0;
        while (i < nrel && (rel[i] & ~0xFFFUL) == page) { w[c++] = (WORD)(0x3000 | (rel[i] & 0xFFF)); i++; }
        if (c & 1) w[c++] = 0;
        r->VirtualAddress = page; r->SizeOfBlock = 8 + c * 2;
        relsz += r->SizeOfBlock;
    }
    /* the new file: headers (0x400), the image (one section), the relocations */
    raw = ra_up(size, 0x200);
    relva = ra_up(RA_D + size, 0x1000);
    total = 0x400 + raw + ra_up(relsz ? relsz : 8, 0x200);
    o = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, total);
    if (!o) { HeapFree(GetProcessHeap(), 0, rb); goto bad; }
    memcpy(o, b, e + 24 + nt->FileHeader.SizeOfOptionalHeader);
    {
        IMAGE_NT_HEADERS32 *h = (IMAGE_NT_HEADERS32 *)(o + e); IMAGE_DATA_DIRECTORY *nd = h->OptionalHeader.DataDirectory;
        static const int moved[] = { 0, 1, 2, 3, 6, 7, 8, 9, 10, 12 };
        h->FileHeader.NumberOfSections = 2;
        h->OptionalHeader.FileAlignment = 0x200;
        h->OptionalHeader.SectionAlignment = 0x1000;
        h->OptionalHeader.SizeOfHeaders = 0x400;
        h->OptionalHeader.AddressOfEntryPoint += RA_D;
        h->OptionalHeader.BaseOfCode = RA_D; h->OptionalHeader.BaseOfData = RA_D;
        h->OptionalHeader.SizeOfImage = relva + ra_up(relsz ? relsz : 8, 0x1000);
        for (i = 0; i < sizeof moved / sizeof moved[0]; i++) if (nd[moved[i]].VirtualAddress) nd[moved[i]].VirtualAddress += RA_D;
        nd[4].VirtualAddress = nd[4].Size = 0;                /* the signature no longer applies */
        nd[11].VirtualAddress = nd[11].Size = 0;
        nd[5].VirtualAddress = relva; nd[5].Size = relsz;
        ns = (IMAGE_SECTION_HEADER *)((BYTE *)&h->OptionalHeader + h->FileHeader.SizeOfOptionalHeader);
        if ((BYTE *)(ns + 2) > o + 0x400) { HeapFree(GetProcessHeap(), 0, rb); goto bad; }
        memset(ns, 0, 2 * sizeof *ns);
        memcpy(ns[0].Name, ".text", 5);
        ns[0].VirtualAddress = RA_D; ns[0].Misc.VirtualSize = size;
        ns[0].PointerToRawData = 0x400; ns[0].SizeOfRawData = raw;
        ns[0].Characteristics = IMAGE_SCN_CNT_CODE | IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_MEM_READ | IMAGE_SCN_MEM_WRITE;
        memcpy(ns[1].Name, ".reloc", 6);
        ns[1].VirtualAddress = relva; ns[1].Misc.VirtualSize = relsz;
        ns[1].PointerToRawData = 0x400 + raw; ns[1].SizeOfRawData = ra_up(relsz ? relsz : 8, 0x200);
        ns[1].Characteristics = IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_DISCARDABLE | IMAGE_SCN_MEM_READ;
    }
    memcpy(o + 0x400, m, size);
    memcpy(o + 0x400 + raw, rb, relsz);
    HeapFree(GetProcessHeap(), 0, rb);
    HeapFree(GetProcessHeap(), 0, rel);
    HeapFree(GetProcessHeap(), 0, m);
    *outn = total;
    return o;
bad:
    rexsys_trace("PREPSYS: the driver's layout could not be moved", "", 0, 0);
    if (rel) HeapFree(GetProcessHeap(), 0, rel);
    if (m) HeapFree(GetProcessHeap(), 0, m);
    return NULL;
}
static int needs_realign(const SYSPE *p)
{
    DWORD fa = p->nt->OptionalHeader.FileAlignment, sa = p->nt->OptionalHeader.SectionAlignment;
    IMAGE_SECTION_HEADER *sh; int i;
    if ((GetVersion() & 0xFF) != 3) return 0;            /* NT 4.0 and later load such drivers */
    if (p->nt->OptionalHeader.MajorOperatingSystemVersion == 3 && p->nt->OptionalHeader.MinorOperatingSystemVersion <= ((GetVersion() >> 8) & 0xFF)) return 0;     /* made for this Windows: its own */
    if ((fa & 0x1FF) || fa == 0 || sa < fa) return 1;
    /* a section with less file data than memory (zero-initialised data):
     * NT 3.1's loader leaves that tail as it finds it - measured with GPU-Z
     * 2.72's driver, whose .data has 0x200 bytes in the file of 0x474C; its
     * object count there was not 0, and its unload called garbage (a bugcheck
     * 1E).  realign() writes the whole memory image, the zeros included. */
    sh = (IMAGE_SECTION_HEADER *)((BYTE *)&p->nt->OptionalHeader + p->nt->FileHeader.SizeOfOptionalHeader);
    for (i = 0; i < p->nt->FileHeader.NumberOfSections; i++)
        if (!(sh[i].Characteristics & IMAGE_SCN_MEM_DISCARDABLE) && sh[i].Misc.VirtualSize > sh[i].SizeOfRawData) return 1;
    return 0;
}

/* ---- the entry stub on NT 3.x ----
 * NT 3.x gives a driver no DriverObject->DriverExtension; REXK's
 * RexKDriverEntry makes one and then runs the driver's DriverEntry.  A new
 * last section holds the import directory (the old descriptors and one
 * for REXK.SYS!RexKDriverEntry) and the stub
 *     mov eax, <old entry>     (B8 imm32, relocated)
 *     jmp [IAT RexKDriverEntry] (FF 25 imm32, relocated)
 * the entry point now points at.  The relocation table gets the two new
 * addresses (its section is rebuilt as the section after). */
/* A driver library that is there and has not all the driver wants (NDIS.SYS before NT 4.0), while REXK has it.  The kernel of NT 3.51
 * takes the names from the table of addresses, up to its end, so one descriptor cannot be divided between two files (seen: "could not
 * locate the entry point NdisFreePacket in driver NDIS.SYS").  The missing name becomes one the library has, and a table behind
 * the stub ("RXFX", count, { where the address belongs, name }) tells REXK's RexKDriverEntry to put its own function there before
 * the driver runs. */
static EXPSET g_lib; static char g_libname[16];             /* NDIS.SYS, when something is missing in it */
static int lib_lacks(const SYSPE *p, DWORD thunk)
{
    const char *fn = thunk & 0x80000000UL ? NULL : (const char *)rva_ptr(p, thunk + 2, 1);
    return fn && !exp_has(&g_lib, fn) && rexk_kind_of(fn) == 'I';
}
static DWORD *lib_names(const SYSPE *p, const IMAGE_IMPORT_DESCRIPTOR *d)
{
    const char *dn = (const char *)rva_ptr(p, d->Name, 1);
    return g_libname[0] && dn && !lstrcmpiA(dn, g_libname) ? (DWORD *)rva_ptr(p, d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk, 4) : NULL;
}
static BYTE *entry_shim(BYTE *b, DWORD n, DWORD *outn)
{
    SYSPE q; DWORD ents = 0, put, from;
    SYSPE p; IMAGE_NT_HEADERS32 *nt; IMAGE_SECTION_HEADER *s, *last, *ns, *rs; IMAGE_DATA_DIRECTORY *dd;
    DWORD ndesc = 0, i, fa, sa, va, fo, size, oldrel, oldrelsz, rva, base, total, relva, relfo, relsz, relraw;
    BYTE *o, *sec; IMAGE_IMPORT_DESCRIPTOR *od, *nd;
    *outn = 0;
    if (!open_pe(&p, b, n)) return NULL;
    nt = p.nt; dd = nt->OptionalHeader.DataDirectory;
    fa = nt->OptionalHeader.FileAlignment; sa = nt->OptionalHeader.SectionAlignment;
    s = (IMAGE_SECTION_HEADER *)((BYTE *)&nt->OptionalHeader + nt->FileHeader.SizeOfOptionalHeader);
    if ((BYTE *)(s + nt->FileHeader.NumberOfSections + 1) > b + nt->OptionalHeader.SizeOfHeaders || !dd[1].VirtualAddress || !dd[5].VirtualAddress) {
        rexsys_trace("PREPSYS: no room for REXK's entry in the driver's headers", "", 0, 0);
        return NULL;
    }
    od = (IMAGE_IMPORT_DESCRIPTOR *)rva_ptr(&p, dd[1].VirtualAddress, sizeof *od);
    while (od && od[ndesc].Name) {
        DWORD *t = lib_names(&p, &od[ndesc]), k;
        if (t) for (k = 0; t[k]; k++) if (lib_lacks(&p, t[k])) ents++;
        ndesc++;
    }
    q = p;
    /* the relocation section must be the last one: it is moved after the new section */
    last = &s[nt->FileHeader.NumberOfSections - 1];
    oldrel = dd[5].VirtualAddress; oldrelsz = dd[5].Size;
    if (last->VirtualAddress != oldrel) { rexsys_trace("PREPSYS: the relocations are not the driver's last section", "", 0, 0); return NULL; }
    va = last->VirtualAddress; fo = last->PointerToRawData;                 /* the new section takes .reloc's place */
    /* new section: descriptors (ndesc + 2), the ILT and IAT (2 each), hint/name, DLL name, stub */
    size = (ndesc + 2) * 20 + 8 + 8 + 20 + 12 + 16 + 8 + ents * 8;
    relsz = oldrelsz + 12;
    relva = (va + size + sa - 1) & ~(sa - 1);
    relfo = (fo + size + fa - 1) & ~(fa - 1);
    relraw = (relsz + fa - 1) & ~(fa - 1);
    total = relfo + relraw;
    o = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, total);
    if (!o) return NULL;
    memcpy(o, b, fo);
    if (!open_pe(&p, o, total)) { HeapFree(GetProcessHeap(), 0, o); return NULL; }
    nt = p.nt; dd = nt->OptionalHeader.DataDirectory;
    s = (IMAGE_SECTION_HEADER *)((BYTE *)&nt->OptionalHeader + nt->FileHeader.SizeOfOptionalHeader);
    ns = &s[nt->FileHeader.NumberOfSections - 1];
    rs = ns + 1;
    sec = o + fo;
    nd = (IMAGE_IMPORT_DESCRIPTOR *)sec;
    memcpy(nd, od, ndesc * 20);                                             /* od points into the old file */
    rva = va + (ndesc + 2) * 20;                                            /* ILT */
    put = rva + 8 + 8 + 20 + 12 + 16;
    memcpy(sec + (put - va), "RXFX", 4); *(DWORD *)(sec + (put - va) + 4) = ents; put += 8;
    for (from = 0; from < ndesc && ents; from++) {
        DWORD *t = lib_names(&q, &od[from]), k, there = 0, *n1, *n2;
        if (!t) continue;
        for (k = 0; t[k]; k++) if (!lib_lacks(&q, t[k])) { there = t[k]; break; }
        if (!there) { HeapFree(GetProcessHeap(), 0, o); return NULL; }
        for (k = 0; t[k]; k++) {
            if (!lib_lacks(&q, t[k])) continue;
            *(DWORD *)(sec + (put - va)) = od[from].FirstThunk + k * 4; *(DWORD *)(sec + (put - va) + 4) = t[k] + 2; put += 8;
            n1 = od[from].OriginalFirstThunk ? (DWORD *)rva_ptr(&p, od[from].OriginalFirstThunk + k * 4, 4) : NULL; n2 = (DWORD *)rva_ptr(&p, od[from].FirstThunk + k * 4, 4);
            if (n1) *n1 = there;
            if (n2) *n2 = there;
        }
    }
    nd[ndesc].OriginalFirstThunk = rva; nd[ndesc].FirstThunk = rva + 8; nd[ndesc].Name = rva + 16 + 20;
    *(DWORD *)(sec + (rva - va)) = rva + 16;                                /* -> hint/name */
    *(DWORD *)(sec + (rva - va) + 8) = rva + 16;                            /* IAT, the same until bound */
    memcpy(sec + (rva - va) + 16 + 2, "RexKDriverEntry", 15);
    memcpy(sec + (rva - va) + 16 + 20, "REXK.SYS", 8);
    base = nt->OptionalHeader.ImageBase;
    {
        BYTE *st = sec + (rva - va) + 16 + 20 + 12; DWORD strva = rva + 16 + 20 + 12;
        st[0] = 0xB8; *(DWORD *)(st + 1) = base + nt->OptionalHeader.AddressOfEntryPoint;
        st[5] = 0xFF; st[6] = 0x25; *(DWORD *)(st + 7) = base + rva + 8;
        nt->OptionalHeader.AddressOfEntryPoint = strva;
        /* relocations: the old blocks, then one for the stub's two addresses */
        memcpy(o + relfo, b + last->PointerToRawData, oldrelsz);
        {
            IMAGE_BASE_RELOCATION *r = (IMAGE_BASE_RELOCATION *)(o + relfo + oldrelsz); WORD *w = (WORD *)(r + 1);
            DWORD a1 = strva + 1, a2 = strva + 7;
            if ((a1 & ~0xFFFUL) != (a2 & ~0xFFFUL)) { HeapFree(GetProcessHeap(), 0, o); return NULL; }
            r->VirtualAddress = a1 & ~0xFFFUL; r->SizeOfBlock = 12;
            w[0] = (WORD)(0x3000 | (a1 & 0xFFF)); w[1] = (WORD)(0x3000 | (a2 & 0xFFF));
        }
    }
    /* section headers: the new one replaces .reloc's entry, .reloc follows */
    memset(ns, 0, 2 * sizeof *ns);
    memcpy(ns->Name, ".rexk", 5);
    ns->VirtualAddress = va; ns->Misc.VirtualSize = size; ns->PointerToRawData = fo; ns->SizeOfRawData = (size + fa - 1) & ~(fa - 1);
    ns->Characteristics = IMAGE_SCN_CNT_CODE | IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_MEM_READ | IMAGE_SCN_MEM_WRITE;
    memcpy(rs->Name, ".reloc", 6);
    rs->VirtualAddress = relva; rs->Misc.VirtualSize = relsz; rs->PointerToRawData = relfo; rs->SizeOfRawData = relraw;
    rs->Characteristics = IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_DISCARDABLE | IMAGE_SCN_MEM_READ;
    nt->FileHeader.NumberOfSections++;
    dd[1].VirtualAddress = va; dd[1].Size = (ndesc + 2) * 20;
    if (ents) rexsys_trace("PREPSYS: what this driver library has not is REXK's", g_libname, ents, 0);
    dd[5].VirtualAddress = relva; dd[5].Size = relsz;
    dd[4].VirtualAddress = dd[4].Size = 0;
    dd[11].VirtualAddress = dd[11].Size = 0;
    nt->OptionalHeader.SizeOfImage = relva + ((relsz + sa - 1) & ~(sa - 1));
    *outn = total;
    return o;
}

/* ---- REXK.SYS installed and running ---- */
typedef SC_HANDLE (WINAPI *OSCM)(LPCSTR, LPCSTR, DWORD);
typedef SC_HANDLE (WINAPI *OSVC)(SC_HANDLE, LPCSTR, DWORD);
typedef SC_HANDLE (WINAPI *CSVC)(SC_HANDLE, LPCSTR, LPCSTR, DWORD, DWORD, DWORD, DWORD, LPCSTR, LPCSTR, LPDWORD, LPCSTR, LPCSTR, LPCSTR);
typedef BOOL (WINAPI *SSVC)(SC_HANDLE, DWORD, LPCSTR *);
typedef BOOL (WINAPI *CLSV)(SC_HANDLE);
/* Is a REXK.SYS in memory - as a service or as the import of a driver?  From the kernel's list of loaded modules
 * (NtQuerySystemInformation, class 11); its entries differ between the versions, the file name is looked for as it is. */
static int rexk_loaded(void)
{
    typedef LONG (NTAPI *Q)(ULONG, PVOID, ULONG, PULONG); static const char w[] = "REXK.SYS";
    Q q = (Q)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQuerySystemInformation"); DWORD n = 65536, i, got; int k, r = 0; char *b; LONG st = -1;
    if (!q) return 0;
    for (b = NULL; n <= 1048576UL; n *= 2) {
        b = (char *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n); if (!b) return 0;
        got = 0; st = q(11, b, n, &got);
        if (st >= 0) break;
        HeapFree(GetProcessHeap(), 0, b); b = NULL;
        if (st != (LONG)0xC0000004L) break;                          /* STATUS_INFO_LENGTH_MISMATCH: a larger one */
    }
    if (!b) { rexsys_trace("PREPSYS: the list of loaded drivers was not read", "", (DWORD)st, 0); return 0; }
    for (i = 0; !r && i + sizeof w <= n; i++) {
        for (k = 0; w[k] && (b[i + k] >= 'a' && b[i + k] <= 'z' ? b[i + k] - 32 : b[i + k]) == w[k]; k++) ;
        r = !w[k] && !b[i + k];
    }
    HeapFree(GetProcessHeap(), 0, b);
    return r;
}
/* A newer REXK.SYS is taken at the next start of Windows and never loaded beside the one that runs.  The file under the
 * running one cannot be written but can be renamed; so the new file has its name at once.  (MoveFileEx "at the next start" is
 * too late: that is done after the system-start drivers are loaded.  Measured on NT 3.1: the old one in memory, the file
 * replaced, the service started - a second REXK, and STOP 0A.)  1: the new file is in its place */
static int rexk_swap(const char *src, const char *dst)
{
    typedef BOOL (WINAPI *MFX)(LPCSTR, LPCSTR, DWORD); MFX mfx = (MFX)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "MoveFileExA");
    char nw[MAX_PATH], old[MAX_PATH]; int i, n = lstrlenA(dst) - 3;
    lstrcpyA(nw, dst); lstrcpyA(nw + n, "NEW"); SetFileAttributesA(nw, FILE_ATTRIBUTE_NORMAL);
    if (!CopyFileA(src, nw, FALSE)) { rexsys_trace("REXK.SYS in use and not replaced", nw, GetLastError(), 0); return 0; }
    for (i = 0; i < 10; i++) {                                       /* (several updates between two starts) */
        lstrcpyA(old, dst); wsprintfA(old + n, "OL%d", i);
        SetFileAttributesA(old, FILE_ATTRIBUTE_NORMAL); DeleteFileA(old);
        if (GetFileAttributesA(old) == 0xFFFFFFFFUL) break;
    }
    if (i < 10 && MoveFileA(dst, old)) {
        if (MoveFileA(nw, dst)) {
            if (mfx) mfx(old, NULL, MOVEFILE_DELAY_UNTIL_REBOOT);
            rexsys_trace("REXK.SYS in use: renamed, the new one runs from the next start of Windows", old, 0, 0);
            return 1;
        }
        MoveFileA(old, dst);
    }
    rexsys_trace("REXK.SYS in use and not renamed", dst, GetLastError(), 0);
    if (mfx && mfx(nw, dst, MOVEFILE_REPLACE_EXISTING | MOVEFILE_DELAY_UNTIL_REBOOT)) rexsys_trace("REXK.SYS: the new one replaces it when Windows starts again", nw, 0, 0);
    return 0;
}
static int rexk_running(const char *instdir)
{
    char src[MAX_PATH], dst[MAX_PATH]; HMODULE a = LoadLibraryA("ADVAPI32.DLL");
    OSCM oscm; OSVC osvc; CSVC csvc; SSVC ssvc; CLSV clsv; SC_HANDLE m, s; int ok = 0;
    WIN32_FIND_DATAA fs, fd; HANDLE h1, h2; int loaded = rexk_loaded();
    if (!a) return 0;
    oscm = (OSCM)GetProcAddress(a, "OpenSCManagerA"); osvc = (OSVC)GetProcAddress(a, "OpenServiceA");
    csvc = (CSVC)GetProcAddress(a, "CreateServiceA"); ssvc = (SSVC)GetProcAddress(a, "StartServiceA");
    clsv = (CLSV)GetProcAddress(a, "CloseServiceHandle");
    if (!oscm || !osvc || !csvc || !ssvc || !clsv) return 0;
    lstrcpyA(src, instdir); lstrcatA(src, "\\REXK.SYS");
    GetSystemDirectoryA(dst, MAX_PATH - 20); lstrcatA(dst, "\\drivers\\REXK.SYS");
    h1 = FindFirstFileA(src, &fs);
    if (h1 == INVALID_HANDLE_VALUE) { rexsys_trace("REXK.SYS not in RetroExtender's folder", src, 0, 0); return 0; }
    FindClose(h1);
    h2 = FindFirstFileA(dst, &fd);
    if (h2 != INVALID_HANDLE_VALUE) FindClose(h2);
    if (h2 == INVALID_HANDLE_VALUE || fd.nFileSizeLow != fs.nFileSizeLow ||
        CompareFileTime(&fd.ftLastWriteTime, &fs.ftLastWriteTime) < 0) {
        if (h2 != INVALID_HANDLE_VALUE && loaded) rexk_swap(src, dst);
        else if (!CopyFileA(src, dst, FALSE)) {
            if (h2 == INVALID_HANDLE_VALUE) { rexsys_trace("REXK.SYS copy failed", dst, GetLastError(), 0); return 0; }
            rexk_swap(src, dst);
        }
        if (LOBYTE(LOWORD(GetVersion())) < 4) rexfr_to_disk(dst);     /* (NT 3.1 makes a driver's image from the disk: zeros in REX64.SYS once, STOP 1E) */
    }
    {   /* the device class key drivers built with the WDK's IoCreateDeviceSecure
         * (wdmsec.lib) open; Windows NT 3.x has none - an empty key, as NT 4.0 has */
        HKEY ck; DWORD disp = 0;
        if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Control\\Class", 0, NULL, 0, KEY_READ, NULL, &ck, &disp) == ERROR_SUCCESS) {
            if (disp == REG_CREATED_NEW_KEY) rexsys_trace("PREPSYS: made the empty device class key", "Control\\Class", 0, 0);
            RegCloseKey(ck);
        }
    }
    m = oscm(NULL, NULL, SC_MANAGER_ALL_ACCESS);
    if (!m) { rexsys_trace("service manager not reached", "", GetLastError(), 0); return 0; }
    /* started with the system (SERVICE_SYSTEM_START): ready before the drivers
     * bound to it that start at boot - and if one loads first anyway, REXK
     * starts itself at its first call (rk_lazy, src/kernel/rexk.c).  Then the
     * service itself "fails" (already loaded), and with SERVICE_ERROR_NORMAL
     * NT 3.51 told everybody who logged on that a driver failed (event 7026) */
    s = osvc(m, "RexK", SERVICE_ALL_ACCESS);
    if (s) {
        typedef BOOL (WINAPI *CHSC)(SC_HANDLE, DWORD, DWORD, DWORD, LPCSTR, LPCSTR, LPDWORD, LPCSTR, LPCSTR, LPCSTR, LPCSTR);
        CHSC ch = (CHSC)GetProcAddress(a, "ChangeServiceConfigA");
        if (ch) ch(s, SERVICE_NO_CHANGE, SERVICE_SYSTEM_START, SERVICE_ERROR_IGNORE, NULL, NULL, NULL, NULL, NULL, NULL, NULL);
    } else s = csvc(m, "RexK", "RetroExtender kernel layer", SERVICE_ALL_ACCESS, SERVICE_KERNEL_DRIVER,
                    SERVICE_SYSTEM_START, SERVICE_ERROR_IGNORE, "\\SystemRoot\\System32\\drivers\\REXK.SYS",
                    NULL, NULL, NULL, NULL, NULL);
    {   /* the first of the groups: a system-start driver bound to REXK (UsbHid of Inside Out Networks, group "Keyboard Port") else
         * brings it in as its import, the service itself fails (exit 31) and there is no \\.\RexK to calibrate it by (measured on
         * NT 3.1: running from the next start on with the group, not without).  Written into the key: ChangeServiceConfig ends
         * NT 3.1's controller. */
        HKEY gk; static const char grp[] = "SCSI miniport"; char have[40]; DWORD gt, gn = sizeof have;
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Services\\RexK", 0, KEY_QUERY_VALUE | KEY_SET_VALUE, &gk) == ERROR_SUCCESS) {
            have[0] = 0; if (RegQueryValueExA(gk, "Group", NULL, &gt, (BYTE *)have, &gn) != ERROR_SUCCESS) have[0] = 0;
            if (lstrcmpiA(have, grp)) RegSetValueExA(gk, "Group", 0, REG_SZ, (const BYTE *)grp, sizeof grp);
            {   /* removed and installed again with no restart between: switched off and marked for deletion by REXUNINS */
                DWORD on = 9; gn = sizeof on;
                RegDeleteValueA(gk, "DeleteFlag");
                if (RegQueryValueExA(gk, "Start", NULL, &gt, (BYTE *)&on, &gn) == ERROR_SUCCESS && on != SERVICE_SYSTEM_START) { on = SERVICE_SYSTEM_START; RegSetValueExA(gk, "Start", 0, REG_DWORD, (const BYTE *)&on, sizeof on); }
            }
            RegCloseKey(gk);
        }
    }
    if (s) {
        /* a REXK the kernel already loaded as a driver's import refuses to
         * start as a service - it runs all the same: not an error */
        if (loaded) ok = 1;                              /* (never a second one beside it: the file may be a newer one by now) */
        else if (ssvc(s, 0, NULL) || GetLastError() == ERROR_SERVICE_ALREADY_RUNNING) ok = 1;
        else { rexsys_trace("RexK did not start as a service (in use as an import, or an error)", "", GetLastError(), 0); ok = 1; }
        clsv(s);
    } else rexsys_trace("RexK service not made", "", GetLastError(), 0);
    clsv(m);
    if (ok) {                                         /* tell REXK a process id of ours */
        HANDLE d = CreateFileA("\\\\.\\RexK", GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
        if (d != INVALID_HANDLE_VALUE) {
            DWORD ids[2], got = 0, out = 0;
            ids[0] = GetCurrentProcessId(); ids[1] = GetCurrentThreadId();
            DeviceIoControl(d, 0x00222400UL /* IOCTL_REXK_CALIBRATE: process and thread id */, ids, 8, &out, 4, &got, NULL);
            rexsys_trace("RexK calibration (process id offset)", "", out, ids[0]);
            CloseHandle(d);
        }
    }
    return ok;
}

/* What stands in the place of a driver that waits for another one: a driver without imports that says STATUS_DLL_NOT_FOUND.  Nothing at
 * all does not do - a set-up that has just written the file sets its date and attributes (InstallShield 6, the drivers of Inside Out
 * Networks: "An error occurred during the move data process: -2147024894"). */
static int write_stub(const char *path)
{
    static const BYTE code[] = { 0xB8, 0x35, 0x01, 0x00, 0xC0, 0xC2, 0x08, 0x00 };      /* mov eax, C0000135h; ret 8 */
    BYTE b[1024]; IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(b + 0x80); IMAGE_SECTION_HEADER *s; HANDLE f; DWORD w = 0;
    memset(b, 0, sizeof b); b[0] = 'M'; b[1] = 'Z'; *(LONG *)(b + 0x3C) = 0x80;
    nt->Signature = IMAGE_NT_SIGNATURE; nt->FileHeader.Machine = IMAGE_FILE_MACHINE_I386; nt->FileHeader.NumberOfSections = 1; nt->FileHeader.SizeOfOptionalHeader = 0xE0;
    nt->FileHeader.Characteristics = 0x010E; nt->FileHeader.TimeDateStamp = 0x52455853UL;
    nt->OptionalHeader.Magic = 0x10B; nt->OptionalHeader.SizeOfCode = 0x200; nt->OptionalHeader.AddressOfEntryPoint = 0x1000; nt->OptionalHeader.BaseOfCode = 0x1000; nt->OptionalHeader.ImageBase = 0x10000;
    nt->OptionalHeader.SectionAlignment = 0x1000; nt->OptionalHeader.FileAlignment = 0x200; nt->OptionalHeader.MajorOperatingSystemVersion = nt->OptionalHeader.MajorSubsystemVersion = 3;
    nt->OptionalHeader.MinorOperatingSystemVersion = nt->OptionalHeader.MinorSubsystemVersion = 10; nt->OptionalHeader.SizeOfImage = 0x2000; nt->OptionalHeader.SizeOfHeaders = 0x200;
    nt->OptionalHeader.Subsystem = IMAGE_SUBSYSTEM_NATIVE; nt->OptionalHeader.NumberOfRvaAndSizes = 16;
    nt->OptionalHeader.DataDirectory[5].VirtualAddress = 0x1010; nt->OptionalHeader.DataDirectory[5].Size = 12;           /* an empty list: the file can lie anywhere */
    s = (IMAGE_SECTION_HEADER *)((BYTE *)nt + 24 + 0xE0); memcpy(s->Name, ".text", 5); s->Misc.VirtualSize = 0x1000; s->VirtualAddress = 0x1000; s->SizeOfRawData = 0x200; s->PointerToRawData = 0x200; s->Characteristics = 0x68000020UL;
    memcpy(b + 0x200, code, sizeof code); *(DWORD *)(b + 0x210) = 0x1000; *(DWORD *)(b + 0x214) = 12;
    nt->OptionalHeader.CheckSum = pe_checksum(b, sizeof b, (DWORD)((BYTE *)&nt->OptionalHeader.CheckSum - b));
    f = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL); if (f == INVALID_HANDLE_VALUE) return 0;
    if (!WriteFile(f, b, sizeof b, &w, NULL)) w = 0;
    CloseHandle(f); return w == sizeof b;
}
static int prep_one(const char *instdir, const char *path); static int prep_two(const char *instdir, const char *path);
/* A driver can import another one's functions, and where that file is not there, the kernel of Windows NT 3.x stops the computer:
 * "STOP: c0000034 Object Name not found", at every start from then on.  Measured: VMware 1.0's set-up puts Windows NT 4.0's
 * CDAUDIO.SYS over the system's own on NT 3.51; it wants CLASS2.SYS, which came with NT 4.0.  1: such a driver; in the system's
 * folder Windows' own is put back, if one was there (_REX\\<name>.WIN, shimapi159.c), and otherwise, on NT 3.x, a stand-in takes
 * the place of the new one.  The set-up's file stays in _REX. */
static int no_library(SYSPE *p, const char *path)
{
    IMAGE_IMPORT_DESCRIPTOR *d; char sys[MAX_PATH], f[MAX_PATH], dirp[MAX_PATH], bak[MAX_PATH], own[MAX_PATH], *fp = NULL; int n, m;
    if (!p->nt->OptionalHeader.DataDirectory[1].VirtualAddress) return 0;
    GetSystemDirectoryA(sys, MAX_PATH - 80);
    for (d = (IMAGE_IMPORT_DESCRIPTOR *)rva_ptr(p, p->nt->OptionalHeader.DataDirectory[1].VirtualAddress, sizeof *d); d && d->Name; d++) {
        const char *dn = (const char *)rva_ptr(p, d->Name, 1);
        if (!dn) return 0;
        if (lstrlenA(dn) > 60 || !lstrcmpiA(dn, "ntoskrnl.exe") || !lstrcmpiA(dn, "hal.dll") || !lstrcmpiA(dn, "REXK.SYS")) continue;
        wsprintfA(f, "%s\\DRIVERS\\%s", sys, dn); if (GetFileAttributesA(f) != 0xFFFFFFFFUL) continue;
        wsprintfA(f, "%s\\%s", sys, dn); if (GetFileAttributesA(f) != 0xFFFFFFFFUL) continue;
        break;
    }
    if (!d || !d->Name) return 0;
    rexsys_trace("PREPSYS: the driver needs another one that is not there", f, 0, 0);
    if (!GetFullPathNameA(path, MAX_PATH - 8, dirp, &fp) || !fp) return 1;
    wsprintfA(f, "%s\\DRIVERS\\", sys); m = (int)(fp - dirp);
    lstrcpyA(own, dirp); own[m] = 0;
    if (lstrcmpiA(own, f)) return 1;                                      /* not in the system's folder (yet) */
    memcpy(bak, dirp, m); lstrcpyA(bak + m, "_REX"); CreateDirectoryA(bak, NULL);
    lstrcatA(bak, "\\"); lstrcatA(bak, fp); lstrcpyA(own, bak); n = lstrlenA(own);
    if (n < 4 || own[n - 4] != '.') return 1;
    lstrcpyA(own + n - 3, "WIN"); lstrcpyA(bak + n - 3, "NEW");
    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    if (GetFileAttributesA(own) != 0xFFFFFFFFUL) {
        CopyFileA(path, bak, FALSE);
        if (CopyFileA(own, path, FALSE)) rexsys_trace("PREPSYS: Windows' own driver is back", path, 0, 0);
        else rexsys_trace("PREPSYS: Windows' own driver could not be put back", path, GetLastError(), 0);
    } else if ((GetVersion() & 0xFF) == 3 && CopyFileA(path, bak, FALSE) && (write_stub(path) || DeleteFileA(path)))
        rexsys_trace("PREPSYS: set aside, the kernel would stop at it - a stand-in until the other one is there", path, 0, 0);
    return 1;
}
/* A driver is there: is it the one that others wait for?  (A set-up copies its files in any order.) */
static void waiting(const char *instdir)
{
    char dir[MAX_PATH], pat[MAX_PATH], from[MAX_PATH], to[MAX_PATH]; WIN32_FIND_DATAA fd; HANDLE h; static int busy;
    GetSystemDirectoryA(dir, MAX_PATH - 80); lstrcatA(dir, "\\DRIVERS\\");
    if (busy) return;
    busy = 1;
    lstrcpyA(pat, dir); lstrcatA(pat, "_REX\\*.NEW");
    if ((h = FindFirstFileA(pat, &fd)) != INVALID_HANDLE_VALUE) {
        do {
            DWORD n; BYTE *b; SYSPE p; int still = 1, k = lstrlenA(fd.cFileName);
            if (k > 60 || k < 5) continue;
            wsprintfA(from, "%s_REX\\%s", dir, fd.cFileName);
            if ((b = load_file(from, &n)) != NULL) { still = !open_pe(&p, b, n) || no_library(&p, from); HeapFree(GetProcessHeap(), 0, b); }
            if (still) continue;
            wsprintfA(to, "%s%s", dir, fd.cFileName); lstrcpyA(to + lstrlenA(to) - 3, "SYS");
            if (CopyFileA(from, to, FALSE) && DeleteFileA(from)) { rexsys_trace("PREPSYS: what the driver needs is there now", to, 0, 0); prep_one(instdir, to); }
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    busy = 0;
}
int rexsys_prep(const char *instdir, const char *path)
{
    int r = prep_one(instdir, path);
    if (r != 6) waiting(instdir);
    return r;
}
static int prep_one(const char *instdir, const char *path)
{
    if (g_lib.file) { HeapFree(GetProcessHeap(), 0, g_lib.file); memset(&g_lib, 0, sizeof g_lib); }
    g_libname[0] = 0;
    return prep_two(instdir, path);
}
static int prep_two(const char *instdir, const char *path)
{
    char sys[MAX_PATH], kpath[MAX_PATH], hpath[MAX_PATH], npath[MAX_PATH], miss[200];
    BYTE *b; DWORD n, dir; SYSPE p; EXPSET k, h, nd; IMAGE_IMPORT_DESCRIPTOR *d; int have_nd;
    IMAGE_IMPORT_DESCRIPTOR *dk = NULL, *dh = NULL; int i, lacking = 0, refused = 0, already = 0, rc = 1, realigned = 0;
    {   /* a copy prepared before the REXK.SYS now in RetroExtender's folder:
         * prepared again from the original kept in _REX (measured on NT 3.1:
         * CPU-Z found its service of an earlier day, the driver bound to an
         * older REXK did not load and CPU-Z read no chipset) */
        char dirp[MAX_PATH], bak[MAX_PATH], rk[MAX_PATH], *fp = NULL; const char *base = path + lstrlenA(path);
        WIN32_FIND_DATAA f1, f2, f3; HANDLE h1, h2, h3;
        while (base > path && base[-1] != '\\' && base[-1] != '/') base--;
        if (GetFullPathNameA(path, MAX_PATH, dirp, &fp) && fp && lstrlenA(instdir) < MAX_PATH - 12) {
            *fp = 0;
            lstrcpyA(bak, dirp); lstrcatA(bak, "_REX\\"); lstrcatA(bak, base);
            lstrcpyA(rk, instdir); lstrcatA(rk, "\\REXK.SYS");
            h1 = FindFirstFileA(path, &f1); h2 = FindFirstFileA(bak, &f2); h3 = FindFirstFileA(rk, &f3);
            if (h1 != INVALID_HANDLE_VALUE && h2 != INVALID_HANDLE_VALUE && h3 != INVALID_HANDLE_VALUE &&
                CompareFileTime(&f1.ftLastWriteTime, &f3.ftLastWriteTime) < 0 && CopyFileA(bak, path, FALSE))
                rexsys_trace("PREPSYS: prepared before this REXK, prepared again from the original", path, 0, 0);
            if (h1 != INVALID_HANDLE_VALUE) FindClose(h1);
            if (h2 != INVALID_HANDLE_VALUE) FindClose(h2);
            if (h3 != INVALID_HANDLE_VALUE) FindClose(h3);
        }
    }
    b = load_file(path, &n);
    if (!b || !open_pe(&p, b, n) || p.nt->OptionalHeader.Subsystem != IMAGE_SUBSYSTEM_NATIVE) {
        if (b) HeapFree(GetProcessHeap(), 0, b);
        return 1;                                     /* no 32-bit x86 driver: not ours to judge */
    }
    if (no_library(&p, path)) { HeapFree(GetProcessHeap(), 0, b); return 6; }
    if (needs_realign(&p)) {
        DWORD nn; BYTE *nb = realign(b, n, &nn);
        if (!nb) { HeapFree(GetProcessHeap(), 0, b); return 2; }
        HeapFree(GetProcessHeap(), 0, b);
        b = nb; n = nn; realigned = 1;
        open_pe(&p, b, n);
        rexsys_trace("PREPSYS: driver laid out for this system's loader (alignment 512 / 4096)", path, n, 0);
    }
    GetSystemDirectoryA(sys, MAX_PATH - 20);
    lstrcpyA(kpath, sys); lstrcatA(kpath, "\\ntoskrnl.exe");
    lstrcpyA(hpath, sys); lstrcatA(hpath, "\\hal.dll");
    lstrcpyA(npath, sys); lstrcatA(npath, "\\ntdll.dll");
    have_nd = exp_load(&nd, npath);                   /* 'Z' names: system services REXK calls by NTDLL's number */
    if (!exp_load(&k, kpath) || !exp_load(&h, hpath)) {
        rexsys_trace("PREPSYS: the system's kernel export tables were not read", kpath, 0, 0);
        HeapFree(GetProcessHeap(), 0, b); return 2;
    }
    miss[0] = 0;
    dir = p.nt->OptionalHeader.DataDirectory[1].VirtualAddress;
    for (d = (IMAGE_IMPORT_DESCRIPTOR *)rva_ptr(&p, dir, sizeof *d); d && d->Name; d++) {
        const char *dn = (const char *)rva_ptr(&p, d->Name, 1); DWORD *t;
        int isk, ish;
        if (!dn) break;
        isk = !lstrcmpiA(dn, "ntoskrnl.exe"); ish = !lstrcmpiA(dn, "hal.dll");
        if (!lstrcmpiA(dn, "REXK.SYS")) { already = 1; continue; }
        if (!lstrcmpiA(dn, "NDIS.SYS") && (GetVersion() & 0xFF) == 3 && !g_lib.file) {
            char lp[MAX_PATH]; wsprintfA(lp, "%s\\DRIVERS\\NDIS.SYS", sys);
            if (exp_load(&g_lib, lp) && (t = (DWORD *)rva_ptr(&p, d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk, 4)) != NULL)
                for (; *t; t++) if (lib_lacks(&p, *t)) { lstrcpyA(g_libname, "NDIS.SYS"); lacking++; }
            continue;
        }
        if (!isk && !ish) continue;
        if (isk) dk = d; else dh = d;
        t = (DWORD *)rva_ptr(&p, d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk, 4);
        for (; t && *t; t++) {
            const char *fn; char kind;
            if (*t & 0x80000000UL) { refused = 1; lstrcpyA(miss, "(by ordinal)"); continue; }
            fn = (const char *)rva_ptr(&p, *t + 2, 1);
            if (!fn) continue;
            kind = rexk_kind_of(fn);
            if (exp_has(&k, fn) || exp_has(&h, fn)) {
                if (!kind) { refused = 1; if (lstrlenA(miss) + lstrlenA(fn) < 190) { lstrcatA(miss, fn); lstrcatA(miss, " "); } }
                else if (rexk_wraps(fn)) lacking++;       /* present, but REXK's way is needed */
                continue;
            }
            lacking++;
            if (kind == 'Z' && have_nd) {
                char alt[96]; int j;
                alt[0] = fn[0] == 'Z' ? 'N' : 'Z'; alt[1] = fn[0] == 'Z' ? 't' : 'w';
                for (j = 2; fn[j] && j < 95; j++) alt[j] = fn[j];
                alt[j] = 0;
                if (exp_has(&nd, fn) || exp_has(&nd, alt)) continue;
            }
            if (kind == 'D' && rexk_data_made(fn)) continue;
            if (kind != 'I') { refused = 1; if (lstrlenA(miss) + lstrlenA(fn) < 190) { lstrcatA(miss, fn); lstrcatA(miss, " "); } }
        }
    }
    if (already) { rc = rexk_running(instdir) ? 0 : 2; goto done; }
    if (!lacking && !realigned) goto done;            /* the system has all it imports */
    if (refused || !dk) {
        rexsys_trace("PREPSYS: the driver needs what neither the system nor REXK has", miss, (DWORD)lacking, 0);
        rc = 2; goto done;
    }
    if (lacking && !rexk_running(instdir)) { rc = 2; goto done; }
    {
        char dirp[MAX_PATH], bak[MAX_PATH], *fp; HANDLE f; DWORD w; DWORD cso;
        if (lacking) {
            char *name = (char *)rva_ptr(&p, dk->Name, 9);
            if (!name) { rc = 2; goto done; }
            lstrcpyA(name, "REXK.SYS");               /* "ntoskrnl.exe" has room for it */
            if (dh) dh->Name = dk->Name;              /* HAL.dll: the same string */
        }
        if (lacking && (GetVersion() & 0xFF) == 3) {   /* NT 3.x: REXK's entry first (DriverExtension) */
            DWORD nn; BYTE *nb = entry_shim(b, n, &nn);
            if (!nb) { rc = 2; goto done; }
            HeapFree(GetProcessHeap(), 0, b);
            b = nb; n = nn;
            open_pe(&p, b, n);
        }
        cso = (DWORD)((BYTE *)&p.nt->OptionalHeader.CheckSum - b);
        p.nt->OptionalHeader.CheckSum = 0;
        p.nt->OptionalHeader.CheckSum = pe_checksum(b, n, cso);
        GetFullPathNameA(path, MAX_PATH, dirp, &fp);
        if (fp) *fp = 0;
        lstrcpyA(bak, dirp); lstrcatA(bak, "_REX");
        CreateDirectoryA(bak, NULL);
        {   /* the original kept: <folder>\_REX\<name> */
            const char *base = path + lstrlenA(path);
            while (base > path && base[-1] != '\\' && base[-1] != '/') base--;
            lstrcpyA(bak, dirp); lstrcatA(bak, "_REX\\"); lstrcatA(bak, base);
            CopyFileA(path, bak, FALSE);
        }
        SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
        f = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (f == INVALID_HANDLE_VALUE || !WriteFile(f, b, n, &w, NULL) || w != n) {
            rexsys_trace("PREPSYS: the driver could not be written", path, GetLastError(), 0);
            if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
            rc = 2; goto done;
        }
        CloseHandle(f);
        rexsys_trace(lacking ? "PREPSYS: driver bound to REXK.SYS" : "PREPSYS: driver rewritten", path, (DWORD)lacking, 0);
        rc = 0;
    }
done:
    if (k.file) HeapFree(GetProcessHeap(), 0, k.file);
    if (h.file) HeapFree(GetProcessHeap(), 0, h.file);
    HeapFree(GetProcessHeap(), 0, b);
    return rc;
}
