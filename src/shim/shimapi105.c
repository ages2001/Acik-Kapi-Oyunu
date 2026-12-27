/*
 * RetroExtender - REXSHIM: firmware tables (SMBIOS, BIOS memory) before
 * Windows Vista.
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
 * GetSystemFirmwareTable / EnumSystemFirmwareTables came with Windows
 * Server 2003 SP1 / Vista.  Hardware tools read the machine's SMBIOS
 * through them (measured on NT 3.1: CPU-Z showed no mainboard maker,
 * model nor BIOS).  Here the tables are read from physical memory through
 * the \Device\PhysicalMemory section, as tools did before Vista:
 *   'RSMB'  the SMBIOS structure table behind the "_SM_" / "_SM3_" entry
 *           point in F0000-FFFFF, with the RawSMBIOSData header;
 *   'FIRM'  the BIOS memory at C0000 and E0000, 128 KB each.
 * Reading physical memory needs an administrator, as on those systems.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI
#define SIG_RSMB 0x52534D42UL   /* 'RSMB' */
#define SIG_FIRM 0x4649524DUL   /* 'FIRM' */
#define SIG_ACPI 0x41435049UL   /* 'ACPI' */

typedef struct { USHORT Length, MaximumLength; PWSTR Buffer; } US105;
typedef struct { ULONG Length; HANDLE RootDirectory; US105 *ObjectName; ULONG Attributes; PVOID sd, sqos; } OA105;
typedef LONG (WINAPI *P_OPENSEC)(HANDLE *, ACCESS_MASK, OA105 *);
typedef LONG (WINAPI *P_MAPVIEW)(HANDLE, HANDLE, PVOID *, ULONG_PTR, SIZE_T, LARGE_INTEGER *, SIZE_T *, DWORD, ULONG, ULONG);
typedef LONG (WINAPI *P_UNMAPVIEW)(HANDLE, PVOID);
typedef LONG (WINAPI *P_CLOSE)(HANDLE);

static FARPROC nt105(const char *fn)
{
    HMODULE m = GetModuleHandleA("NTDLL.DLL");
    return m ? GetProcAddress(m, fn) : NULL;
}
static FARPROC k105(const char *fn)
{   /* the system's own, never REXSHIM's */
    HMODULE m = GetModuleHandleA("KERNEL32.DLL"), self = GetModuleHandleA("REXSHIM.DLL");
    FARPROC f = m ? GetProcAddress(m, fn) : NULL; MEMORY_BASIC_INFORMATION mi;
    if (f && self && VirtualQuery((LPCVOID)f, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) return NULL;
    return f;
}

/* physical memory [pa, pa+n) into out; 0 = not readable */
static int phys105(DWORD pa, DWORD n, BYTE *out)
{
    static const WCHAR name[] = L"\\Device\\PhysicalMemory";
    P_OPENSEC os = (P_OPENSEC)nt105("NtOpenSection");
    P_MAPVIEW mv = (P_MAPVIEW)nt105("NtMapViewOfSection");
    P_UNMAPVIEW uv = (P_UNMAPVIEW)nt105("NtUnmapViewOfSection");
    P_CLOSE cl = (P_CLOSE)nt105("NtClose");
    US105 us; OA105 oa; HANDLE h = NULL; PVOID base = NULL; LARGE_INTEGER off; SIZE_T vs; DWORD al;
    if (!os || !mv || !uv || !cl || !n) return 0;
    us.Buffer = (PWSTR)name; us.Length = (USHORT)(sizeof name - sizeof(WCHAR)); us.MaximumLength = (USHORT)sizeof name;
    memset(&oa, 0, sizeof oa); oa.Length = sizeof oa; oa.ObjectName = &us; oa.Attributes = 0x40 /* OBJ_CASE_INSENSITIVE */;
    if (os(&h, SECTION_MAP_READ, &oa) < 0 || !h) return 0;
    al = pa & 0xFFFUL;
    off.QuadPart = pa - al; vs = n + al;
    if (mv(h, GetCurrentProcess(), &base, 0, 0, &off, &vs, 1 /* ViewShare */, 0, PAGE_READONLY) < 0 || !base) { cl(h); return 0; }
    /* the view starts at the page (the system may round the offset down further) */
    {
        DWORD lead = (DWORD)(pa - (DWORD)off.QuadPart);
        if (lead + n <= vs) memcpy(out, (BYTE *)base + lead, n);
        else { uv(GetCurrentProcess(), base); cl(h); return 0; }
    }
    uv(GetCurrentProcess(), base);
    cl(h);
    return 1;
}

static BYTE sum105(const BYTE *p, DWORD n) { BYTE s = 0; while (n--) s = (BYTE)(s + *p++); return s; }

/* the SMBIOS table: version, its physical address and length */
static int smbios105(BYTE *maj, BYTE *min, BYTE *rev, DWORD *addr, DWORD *len)
{
    BYTE *f = (BYTE *)HeapAlloc(GetProcessHeap(), 0, 0x10000); DWORD o; int ok = 0;
    if (!f) return 0;
    if (phys105(0xF0000UL, 0x10000UL, f)) {
        for (o = 0; o + 0x20 <= 0x10000UL && !ok; o += 16) {
            BYTE *e = f + o;
            if (e[0] == '_' && e[1] == 'S' && e[2] == 'M' && e[3] == '_' && e[5] >= 0x1F && o + e[5] <= 0x10000UL &&
                !sum105(e, e[5]) && e[0x10] == '_' && e[0x11] == 'D' && e[0x12] == 'M' && e[0x13] == 'I') {
                *maj = e[6]; *min = e[7]; *rev = e[0x1E] ? e[0x1E] : 0;
                *len = *(WORD *)(e + 0x16); *addr = *(DWORD *)(e + 0x18); ok = *len != 0;
            } else if (e[0] == '_' && e[1] == 'S' && e[2] == 'M' && e[3] == '3' && e[4] == '_' && e[6] >= 0x18 &&
                       o + e[6] <= 0x10000UL && !sum105(e, e[6]) && *(DWORD *)(e + 0x14) == 0) {
                *maj = e[7]; *min = e[8]; *rev = e[0xA];
                *len = *(DWORD *)(e + 0x0C); *addr = *(DWORD *)(e + 0x10); ok = *len != 0 && *len < 0x100000UL;
            }
        }
    }
    HeapFree(GetProcessHeap(), 0, f);
    return ok;
}

REXAPI UINT WINAPI rex_EnumSystemFirmwareTables(DWORD prov, PVOID buf, DWORD size)
{
    typedef UINT (WINAPI *P)(DWORD, PVOID, DWORD);
    P h = (P)k105("EnumSystemFirmwareTables");
    DWORD ids[2]; UINT n = 0; BYTE a, b, c; DWORD ad, ln;
    if (h) return h(prov, buf, size);
    if (prov == SIG_RSMB) { if (smbios105(&a, &b, &c, &ad, &ln)) ids[n++] = 0; }
    else if (prov == SIG_FIRM) { ids[n++] = 0xC0000UL; ids[n++] = 0xE0000UL; }
    else if (prov != SIG_ACPI) { SetLastError(ERROR_INVALID_FUNCTION); return 0; }
    if (!n) { SetLastError(ERROR_NOT_FOUND); return 0; }
    if (buf && size >= n * 4) memcpy(buf, ids, n * 4);
    return n * 4;
}

REXAPI UINT WINAPI rex_GetSystemFirmwareTable(DWORD prov, DWORD id, PVOID buf, DWORD size)
{
    typedef UINT (WINAPI *P)(DWORD, DWORD, PVOID, DWORD);
    P h = (P)k105("GetSystemFirmwareTable");
    if (h) return h(prov, id, buf, size);
    { char v[4]; if (GetEnvironmentVariableA("REX_NOFWT", v, sizeof v)) { SetLastError(ERROR_NOT_FOUND); return 0; } }
    if (prov == SIG_RSMB) {
        BYTE maj, min, rev; DWORD ad, ln, need;
        if (!smbios105(&maj, &min, &rev, &ad, &ln)) { SetLastError(ERROR_NOT_FOUND); return 0; }
        need = 8 + ln;
        if (!buf || size < need) return need;           /* the size it needs; nothing copied */
        ((BYTE *)buf)[0] = 0; ((BYTE *)buf)[1] = maj; ((BYTE *)buf)[2] = min; ((BYTE *)buf)[3] = rev;
        *(DWORD *)((BYTE *)buf + 4) = ln;
        if (!phys105(ad, ln, (BYTE *)buf + 8)) { SetLastError(ERROR_ACCESS_DENIED); return 0; }
        return need;
    }
    if (prov == SIG_FIRM) {
        if (id != 0xC0000UL && id != 0xE0000UL) { SetLastError(ERROR_NOT_FOUND); return 0; }
        if (!buf || size < 0x20000UL) return 0x20000UL;
        if (!phys105(id, 0x20000UL, (BYTE *)buf)) { SetLastError(ERROR_ACCESS_DENIED); return 0; }
        return 0x20000UL;
    }
    SetLastError(prov == SIG_ACPI ? ERROR_NOT_FOUND : ERROR_INVALID_FUNCTION);
    return 0;
}
