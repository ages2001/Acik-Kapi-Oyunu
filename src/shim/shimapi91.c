/*
 * RetroExtender - REXSHIM: window values of REXSHIM's own.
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
 * REXSHIM keeps values per window (a subclass record, an icon, the last
 * size passed on).  Window properties are not used for them: on Windows
 * NT 3.1 a property named by a string gets its number from the USER
 * server's own atom table, while programs name theirs with global atoms
 * (GlobalAddAtom) - the two number ranges overlap, and a program then reads
 * REXSHIM's value as its own.  Measured: HxD 2.5 (Delphi's FindControl,
 * GetProp(h, ControlAtom)) read REXSHIM's "RexLastSize" value 0x00F003B3 as
 * an object pointer and stopped with an access violation at 0x004FCA0D.
 *
 * The values are kept here in a table of the process instead, the same on
 * every Windows.  shimhost.h maps GetPropA, SetPropA and RemovePropA of
 * REXSHIM's sources to these functions.
 */
#define REX_PROP_IMPL
#include <windows.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI

typedef struct { HWND h; LPCSTR k; HANDLE v; } RX91;
static RX91 *t91;
static int n91, cap91;
static LONG lock91;

static void enter91(void) { while (InterlockedExchange(&lock91, 1)) Sleep(0); }
static void leave91(void) { InterlockedExchange(&lock91, 0); }

static int same91(LPCSTR a, LPCSTR b)
{
    if (a == b) return 1;
    if (!HIWORD((ULONG_PTR)a) || !HIWORD((ULONG_PTR)b)) return 0;
    while (*a && *a == *b) { a++; b++; }      /* (NT 3.1's lstrcmpA converts both through the heap) */
    return *a == *b;
}
static int find91(HWND h, LPCSTR k)
{
    int i;
    for (i = 0; i < n91; i++) if (t91[i].h == h && same91(t91[i].k, k)) return i;
    return -1;
}

HANDLE rexsh_prop_get(HWND h, LPCSTR k)
{
    HANDLE v = NULL; int i;
    if (!h) return NULL;
    enter91();
    i = find91(h, k);
    if (i >= 0) v = t91[i].v;
    leave91();
    return v;
}

HANDLE rexsh_prop_remove(HWND h, LPCSTR k)
{
    HANDLE v = NULL; int i;
    enter91();
    i = find91(h, k);
    if (i >= 0) { v = t91[i].v; t91[i] = t91[--n91]; }
    leave91();
    return v;
}

BOOL rexsh_prop_set(HWND h, LPCSTR k, HANDLE v)
{
    int i, j; BOOL ok = TRUE;
    if (!h || !IsWindow(h)) { SetLastError(ERROR_INVALID_WINDOW_HANDLE); return FALSE; }
    enter91();
    i = find91(h, k);
    if (i >= 0) { t91[i].v = v; leave91(); return TRUE; }
    if (n91 == cap91) {
        /* windows destroyed without their values removed are dropped first */
        for (j = 0; j < n91; ) if (!IsWindow(t91[j].h)) t91[j] = t91[--n91]; else j++;
    }
    if (n91 == cap91) {
        int nc = cap91 ? cap91 * 2 : 64;
        RX91 *nt = (RX91 *)(t91 ? HeapReAlloc(GetProcessHeap(), 0, t91, nc * sizeof *nt)
                                : HeapAlloc(GetProcessHeap(), 0, nc * sizeof *nt));
        if (nt) { t91 = nt; cap91 = nc; } else ok = FALSE;
    }
    if (ok) { t91[n91].h = h; t91[n91].k = k; t91[n91].v = v; n91++; }
    leave91();
    return ok;
}

/* ---- functions NT 3.1 does not have, asked for by name at run time ---- */

/* WINNLSEnableIME / WINNLSGetEnableStatus (USER32 of the Far East editions
 * and of NT 3.5 on): with no input method the state is only kept.  Delphi's
 * VCL resolves WINNLSEnableIME on the first key press of an edit control
 * (HxD 2.5 on NT 3.1: "External exception C06D007F", its delay-load helper's
 * ERROR_PROC_NOT_FOUND). */
static LONG ime91 = 1;
REXAPI BOOL WINAPI rex_WINNLSEnableIME(HWND h, BOOL on)
{
    (void)h;
    return InterlockedExchange(&ime91, on ? 1 : 0) != 0;
}
REXAPI BOOL WINAPI rex_WINNLSGetEnableStatus(HWND h)
{
    (void)h;
    return ime91 != 0;
}

/* PathCleanupSpec (SHELL32, Windows 95 / NT 4.0): characters a file name
 * cannot hold are removed; on a volume without long names (and with no
 * long-name map of REXSHIM's, shimapi90.c) the name is cut to 8.3. */
#define RX_PCS_REPLACEDCHAR 0x1
#define RX_PCS_REMOVEDCHAR  0x2
#define RX_PCS_TRUNCATED    0x4
#define RX_PCS_FATAL        0x80000000UL
REXAPI int WINAPI rex_PathCleanupSpec(LPCWSTR dir, LPWSTR spec)
{
    static const WCHAR bad[] = { '\\', '/', ':', '*', '?', '"', '<', '>', '|', 0 };
    DWORD fl = 0; int i, j, k, dot;
    (void)dir;
    if (!spec) return (int)RX_PCS_FATAL;
    for (i = j = 0; spec[i]; i++) {
        WCHAR c = spec[i]; int isbad = c < 32;
        for (k = 0; !isbad && bad[k]; k++) if (c == bad[k]) isbad = 1;
        if (isbad) { fl |= RX_PCS_REMOVEDCHAR; continue; }
        spec[j++] = c;
    }
    spec[j] = 0;
    while (j && (spec[j - 1] == ' ' || spec[j - 1] == '.')) { spec[--j] = 0; fl |= RX_PCS_REMOVEDCHAR; }
    if (!j) return (int)(fl | RX_PCS_FATAL);
    if (dir && dir[0]) {
        WCHAR root[4]; DWORD mc = 255, f;
        root[0] = dir[0]; root[1] = ':'; root[2] = '\\'; root[3] = 0;
        if (dir[1] == ':' && GetVolumeInformationW(root, NULL, 0, NULL, &mc, &f, NULL, 0) && mc <= 12) {
            /* REXSHIM's own long names (shimapi90.c) serve such volumes on NT 3.1 */
            DWORD v = GetVersion();
            if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3) {
                WCHAR b[13]; int n = 0;
                for (dot = -1, i = 0; spec[i]; i++) if (spec[i] == '.') dot = i;
                for (i = 0; spec[i] && i != dot && n < 8; i++) if (spec[i] != ' ' && spec[i] != '.') b[n++] = spec[i];
                if (dot >= 0) { b[n++] = '.'; for (i = dot + 1, k = 0; spec[i] && k < 3; i++, k++) b[n++] = spec[i]; }
                b[n] = 0;
                if (lstrcmpW(b, spec)) { lstrcpyW(spec, b); fl |= RX_PCS_TRUNCATED; }
            }
        }
    }
    return (int)fl;
}
