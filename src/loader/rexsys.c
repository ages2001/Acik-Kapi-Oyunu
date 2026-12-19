/*
 * RetroExtender - REXLDR /PREPSYS: a program's kernel driver for this system.
 *
 * Copyright (C) 2026 ages2001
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
 *   3. REXK learns where this system keeps a process's id (calibration for
 *      PsGetCurrentProcessId).
 *
 * A driver importing a name REXK does not know, or a function neither the
 * system nor REXK has, is left as it is (the system then refuses it, as it
 * would without REX).  Exit code: 0 prepared, 1 nothing to do, 2 refused /
 * error.
 */
#include <windows.h>
#include <string.h>
#include "rexknm.h"

void rexsys_trace(const char *what, const char *detail, DWORD a, DWORD b);   /* rexldr.c */

typedef struct { BYTE *b; DWORD n; IMAGE_NT_HEADERS *nt; } SYSPE;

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
    if (e <= 0 || (DWORD)e > n - sizeof(IMAGE_NT_HEADERS)) return 0;
    p->nt = (IMAGE_NT_HEADERS *)(b + e);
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

/* ---- REXK.SYS installed and running ---- */
typedef SC_HANDLE (WINAPI *OSCM)(LPCSTR, LPCSTR, DWORD);
typedef SC_HANDLE (WINAPI *OSVC)(SC_HANDLE, LPCSTR, DWORD);
typedef SC_HANDLE (WINAPI *CSVC)(SC_HANDLE, LPCSTR, LPCSTR, DWORD, DWORD, DWORD, DWORD, LPCSTR, LPCSTR, LPDWORD, LPCSTR, LPCSTR, LPCSTR);
typedef BOOL (WINAPI *SSVC)(SC_HANDLE, DWORD, LPCSTR *);
typedef BOOL (WINAPI *CLSV)(SC_HANDLE);
static int rexk_running(const char *instdir)
{
    char src[MAX_PATH], dst[MAX_PATH]; HMODULE a = LoadLibraryA("ADVAPI32.DLL");
    OSCM oscm; OSVC osvc; CSVC csvc; SSVC ssvc; CLSV clsv; SC_HANDLE m, s; int ok = 0;
    WIN32_FIND_DATAA fs, fd; HANDLE h1, h2;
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
        /* (a running REXK keeps its file open: the copy waits for the next start of Windows) */
        if (!CopyFileA(src, dst, FALSE) && h2 == INVALID_HANDLE_VALUE) { rexsys_trace("REXK.SYS copy failed", dst, GetLastError(), 0); return 0; }
    }
    m = oscm(NULL, NULL, SC_MANAGER_ALL_ACCESS);
    if (!m) { rexsys_trace("service manager not reached", "", GetLastError(), 0); return 0; }
    s = osvc(m, "RexK", SERVICE_ALL_ACCESS);
    if (!s) s = csvc(m, "RexK", "RetroExtender kernel layer", SERVICE_ALL_ACCESS, SERVICE_KERNEL_DRIVER,
                     SERVICE_DEMAND_START, SERVICE_ERROR_NORMAL, "\\SystemRoot\\System32\\drivers\\REXK.SYS",
                     NULL, NULL, NULL, NULL, NULL);
    if (s) {
        if (ssvc(s, 0, NULL) || GetLastError() == ERROR_SERVICE_ALREADY_RUNNING) ok = 1;
        else rexsys_trace("RexK did not start", "", GetLastError(), 0);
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

int rexsys_prep(const char *instdir, const char *path)
{
    char sys[MAX_PATH], kpath[MAX_PATH], hpath[MAX_PATH], npath[MAX_PATH], miss[200];
    BYTE *b; DWORD n, dir; SYSPE p; EXPSET k, h, nd; IMAGE_IMPORT_DESCRIPTOR *d; int have_nd;
    IMAGE_IMPORT_DESCRIPTOR *dk = NULL, *dh = NULL; int i, lacking = 0, refused = 0, already = 0, rc = 1;
    b = load_file(path, &n);
    if (!b || !open_pe(&p, b, n) || p.nt->OptionalHeader.Subsystem != IMAGE_SUBSYSTEM_NATIVE) {
        if (b) HeapFree(GetProcessHeap(), 0, b);
        return 1;                                     /* no 32-bit x86 driver: not ours to judge */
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
            if (kind != 'I') { refused = 1; if (lstrlenA(miss) + lstrlenA(fn) < 190) { lstrcatA(miss, fn); lstrcatA(miss, " "); } }
        }
    }
    if (already) { rc = rexk_running(instdir) ? 0 : 2; goto done; }
    if (!lacking) goto done;                          /* the system has all it imports */
    if (refused || !dk) {
        rexsys_trace("PREPSYS: the driver needs what neither the system nor REXK has", miss, (DWORD)lacking, 0);
        rc = 2; goto done;
    }
    if (!rexk_running(instdir)) { rc = 2; goto done; }
    {
        char dirp[MAX_PATH], bak[MAX_PATH], *fp; HANDLE f; DWORD w; DWORD cso;
        char *name = (char *)rva_ptr(&p, dk->Name, 9);
        if (!name) { rc = 2; goto done; }
        lstrcpyA(name, "REXK.SYS");                   /* "ntoskrnl.exe" has room for it */
        if (dh) dh->Name = dk->Name;                  /* HAL.dll: the same string */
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
        rexsys_trace("PREPSYS: driver bound to REXK.SYS", path, (DWORD)lacking, 0);
        rc = 0;
    }
done:
    if (k.file) HeapFree(GetProcessHeap(), 0, k.file);
    if (h.file) HeapFree(GetProcessHeap(), 0, h.file);
    HeapFree(GetProcessHeap(), 0, b);
    return rc;
}
