/*
 * shimapi390.c - REXSHIM batch 390: resources that are too large for the image
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001.  GPL-2.0, see the file COPYING.
 *
 * No Windows before XP starts a program whose image is larger than 256 MB.
 * The set-up that Google Chrome's updater downloads is one of 443 MB: a small
 * program and two resources, 437 and 6 MB.  REXLDR prepares such a program
 * without its large resources (rexpe.c, rexpe_thin): their entries have a mark
 * in the address (REXPE_FAR), and the original lies in _REX.  LoadResource maps
 * the resource from there; the pointer stays good while the program runs, as
 * one into the image does.  LockResource, SizeofResource and FindResource are
 * the system's: they need the entry only.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#define REXAPI
#define FAR390 0x40000000UL                               /* REXPE_FAR */
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

static struct { const void *e; void *p; } g_far390[16];
static LONG g_lk390;
/* the place in the file of an address in the image; the file's first bytes are at h */
static DWORD place390(const BYTE *h, DWORD len, DWORD rva, DWORD size)
{
    DWORD pe = *(const DWORD *)(h + 60), k, n, s;
    if (h[0] != 'M' || h[1] != 'Z' || pe > len - 0x200) return 0;
    n = *(const WORD *)(h + pe + 6); s = pe + 24 + *(const WORD *)(h + pe + 20);
    if (n > 96 || s + 40 * n > len) return 0;
    for (k = 0; k < n; k++) {
        const DWORD *q = (const DWORD *)(h + s + 40 * k + 8);         /* VirtualSize, VirtualAddress, SizeOfRawData, PointerToRawData */
        if (rva >= q[1] && rva - q[1] < q[2] && size <= q[2] - (rva - q[1])) return q[3] + (rva - q[1]);
    }
    return 0;
}
static void *map390(HMODULE m, const DWORD *e)
{
    WCHAR f[MAX_PATH], o[MAX_PATH + 8]; HANDLE h, s; int n, k; BYTE *v; DWORD at, low, len; void *p = NULL;
    n = (int)GetModuleFileNameW(m, f, MAX_PATH);
    if (n <= 0 || n >= MAX_PATH) return NULL;
    for (k = n; k > 0 && f[k - 1] != '\\'; k--) ;
    for (n = 0; n < k; n++) o[n] = f[n];
    lstrcpyW(o + k, L"_REX\\"); lstrcatW(o, f + k);
    h = CreateFileW(o, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) { rexsh_trace("LoadResource: the original with the large resources is not there", NULL, e[0], GetLastError()); return NULL; }
    len = GetFileSize(h, NULL);
    s = CreateFileMappingW(h, NULL, PAGE_READONLY, 0, 0, NULL);
    if (s) {
        v = (BYTE *)MapViewOfFile(s, FILE_MAP_READ, 0, 0, len < 0x10000 ? 0 : 0x10000);
        at = v ? place390(v, len < 0x10000 ? len : 0x10000, e[0] & ~FAR390, e[1]) : 0;
        if (v) UnmapViewOfFile(v);
        if (at) {
            low = at & ~0xFFFFUL;                         /* (a view begins at a multiple of 64 KB) */
            v = (BYTE *)MapViewOfFile(s, FILE_MAP_READ, 0, low, at - low + e[1]);
            if (v) p = v + (at - low);
        }
        n = (int)GetLastError(); CloseHandle(s);          /* (the view keeps the file) */
        rexsh_trace(p ? "LoadResource: a large resource, from the original" : "LoadResource: a large resource could not be mapped", NULL, e[1], p ? 0 : (DWORD)n);
    } else rexsh_trace("LoadResource: no section of the original", NULL, len, GetLastError());
    CloseHandle(h);
    return p;
}
REXAPI HGLOBAL WINAPI rex_LoadResource(HMODULE m, HRSRC r)
{
    const DWORD *e = (const DWORD *)r; int i; void *p; DWORD er;
    if (!r || ((ULONG_PTR)r & 3) || (GetVersion() & 0x80000000UL) || IsBadReadPtr(e, 16) || !(e[0] & FAR390) || (e[0] & 0x80000000UL) || e[1] < 0x100000UL) return LoadResource(m, r);
    while (InterlockedExchange(&g_lk390, 1)) Sleep(1);
    for (i = 0, p = NULL; i < 16 && !p; i++) if (g_far390[i].e == e) p = g_far390[i].p;
    if (!p && (p = map390(m, e)) != NULL) for (i = 0; i < 16; i++) if (!g_far390[i].e) { g_far390[i].e = e; g_far390[i].p = p; break; }
    er = GetLastError(); InterlockedExchange(&g_lk390, 0);
    SetLastError(p ? 0 : er ? er : ERROR_RESOURCE_DATA_NOT_FOUND);
    return (HGLOBAL)p;
}
