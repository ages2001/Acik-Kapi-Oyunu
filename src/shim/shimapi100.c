/*
 * RetroExtender - REXSHIM: PSAPI's device-driver list (EnumDeviceDrivers,
 * GetDeviceDriverBaseName / GetDeviceDriverFileName, and their K32 names).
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
 * Measured with GPU-Z 2.72 on Windows NT 3.1: it asks for
 * PSAPI!EnumDeviceDrivers at start and quits when there is none (NT 3.1 has
 * no PSAPI.DLL; NT 4.0 has it only as a redistributable).  The system's
 * PSAPI is used where there is one; otherwise the list comes from
 * NtQuerySystemInformation(SystemModuleInformation), as PSAPI makes it.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

typedef LONG (WINAPI *P100_NQSI)(int, PVOID, ULONG, PULONG);

/* one module of the list, in the layout of Windows NT 3.51 - XP
 * (RTL_PROCESS_MODULE_INFORMATION, 284 bytes) */
typedef struct {
    HANDLE Section; PVOID MappedBase; PVOID ImageBase; ULONG ImageSize; ULONG Flags;
    USHORT LoadOrderIndex, InitOrderIndex, LoadCount, OffsetToFileName;
    UCHAR FullPathName[256];
} RX100_MOD;

static FARPROC psapi100(const char *n)
{
    static HMODULE m; static int tried;
    if (!tried) { tried = 1; m = LoadLibraryA("PSAPI.DLL"); }
    return m ? GetProcAddress(m, n) : NULL;
}

/* the module list: count and a heap block the caller frees; 0 = failed */
static ULONG mods100(RX100_MOD **out)
{
    P100_NQSI q = (P100_NQSI)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQuerySystemInformation");
    ULONG len = 0x4000, got = 0, n; LONG st; BYTE *b;
    *out = NULL;
    if (!q || (GetVersion() & 0x80000000UL)) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return 0; }
    for (;;) {
        b = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, len);
        if (!b) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return 0; }
        st = q(11, b, len, &got);
        if (st != (LONG)0xC0000004L || len >= 0x400000) break;   /* STATUS_INFO_LENGTH_MISMATCH */
        HeapFree(GetProcessHeap(), 0, b);
        len *= 2;
    }
    if (st < 0) { HeapFree(GetProcessHeap(), 0, b); SetLastError(ERROR_NOT_SUPPORTED); return 0; }
    n = *(ULONG *)b;
    if (n > (len - 4) / sizeof(RX100_MOD)) n = (len - 4) / sizeof(RX100_MOD);
    *out = (RX100_MOD *)(b + 4);
    return n;
}
static void free100(RX100_MOD *m) { if (m) HeapFree(GetProcessHeap(), 0, (BYTE *)m - 4); }

REXAPI BOOL WINAPI rex_EnumDeviceDrivers(LPVOID *d, DWORD cb, LPDWORD need)
{
    typedef BOOL (WINAPI *P)(LPVOID *, DWORD, LPDWORD);
    P f = (P)psapi100("EnumDeviceDrivers");
    RX100_MOD *m; ULONG n, i, max = cb / sizeof(LPVOID);
    if (f) return f(d, cb, need);
    if (!need) { SetLastError(ERROR_NOACCESS); return FALSE; }
    n = mods100(&m);
    if (!m) return FALSE;
    for (i = 0; i < n && i < max; i++) if (d) d[i] = m[i].ImageBase;
    *need = n * sizeof(LPVOID);
    free100(m);
    return TRUE;
}

/* the module whose ImageBase is base: copied into *out */
static int find100(LPVOID base, RX100_MOD *out)
{
    RX100_MOD *m; ULONG n = mods100(&m), i;
    if (!m) return 0;
    for (i = 0; i < n; i++)
        if (m[i].ImageBase == base) { *out = m[i]; free100(m); return 1; }
    free100(m);
    SetLastError(ERROR_INVALID_HANDLE);
    return 0;
}
/* the name of a driver: its file name (base) or its path as the list gives
 * it ("\SystemRoot\System32\drivers\x.sys", "\??\C:\...") */
static DWORD name100(LPVOID base, char *buf, DWORD n, int base_only)
{
    RX100_MOD mi; const char *s; DWORD k;
    if (!buf || !n) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; }
    if (!find100(base, &mi)) return 0;
    mi.FullPathName[255] = 0;
    s = (const char *)mi.FullPathName;
    if (base_only && mi.OffsetToFileName < 255) s += mi.OffsetToFileName;
    for (k = 0; s[k] && k < n - 1; k++) buf[k] = s[k];
    buf[k] = 0;
    return k;
}

REXAPI DWORD WINAPI rex_GetDeviceDriverBaseNameA(LPVOID base, LPSTR buf, DWORD n)
{
    typedef DWORD (WINAPI *P)(LPVOID, LPSTR, DWORD);
    P f = (P)psapi100("GetDeviceDriverBaseNameA");
    return f ? f(base, buf, n) : name100(base, buf, n, 1);
}
REXAPI DWORD WINAPI rex_GetDeviceDriverFileNameA(LPVOID base, LPSTR buf, DWORD n)
{
    typedef DWORD (WINAPI *P)(LPVOID, LPSTR, DWORD);
    P f = (P)psapi100("GetDeviceDriverFileNameA");
    return f ? f(base, buf, n) : name100(base, buf, n, 0);
}
static DWORD namew100(LPVOID base, LPWSTR buf, DWORD n, int base_only)
{
    char a[260]; DWORD k;
    if (!buf || !n) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; }
    if (!name100(base, a, sizeof a, base_only)) return 0;
    k = (DWORD)MultiByteToWideChar(CP_ACP, 0, a, -1, buf, (int)n);
    if (!k) { buf[n - 1] = 0; return n - 1; }
    return k - 1;
}
REXAPI DWORD WINAPI rex_GetDeviceDriverBaseNameW(LPVOID base, LPWSTR buf, DWORD n)
{
    typedef DWORD (WINAPI *P)(LPVOID, LPWSTR, DWORD);
    P f = (P)psapi100("GetDeviceDriverBaseNameW");
    return f ? f(base, buf, n) : namew100(base, buf, n, 1);
}
REXAPI DWORD WINAPI rex_GetDeviceDriverFileNameW(LPVOID base, LPWSTR buf, DWORD n)
{
    typedef DWORD (WINAPI *P)(LPVOID, LPWSTR, DWORD);
    P f = (P)psapi100("GetDeviceDriverFileNameW");
    return f ? f(base, buf, n) : namew100(base, buf, n, 0);
}
