/*
 * RetroExtender - REXCPL: what the Control Panel of Windows NT 3.x loads in
 *                 place of an applet of a later Windows (a resource of
 *                 REXRUND.EXE, which writes it out)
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
 * CONTROL.EXE loads every *.CPL of the system folder, and it is a program of
 * the system: RetroExtender is not in it.  A .CPL made for a later Windows,
 * which some product's setup put there, brought "The dynamic link library
 * msvcrt.dll could not be found" each time the Control Panel was opened
 * (measured on NT 3.1 with ImDisk's IMDISK.CPL).  REXLDR (cpl_standins) puts
 * a copy of this file in its place and keeps the original in _REX\ beside it,
 * as for every file RetroExtender prepares.  At the end of the copy stand the
 * names, the texts and the icons of the applets, as the original gave them
 * (REXRUND /CPLINFO).  Opened, an applet is started through RetroExtender:
 *     REXLDR REXRUND.EXE shell32.dll,Control_RunDLL "<file>",@<number>
 * No original (the product was removed): no applet.
 *
 * Only functions Windows NT 3.1 has are used here.
 */
#include <windows.h>
#include "rexcpl.h"

typedef struct { int idIcon, idName, idInfo; LONG lData; } CPLINFO_;
typedef struct { DWORD dwSize, dwFlags, dwHelpContext; LONG lData; HICON hIcon; char szName[32], szInfo[64], szHelpFile[128]; } NEWCPLINFO_;

static HINSTANCE g_inst;
static BYTE *g_data;                    /* REXCPL_HEAD and the applets */

static int there(const char *f) { DWORD a = GetFileAttributesA(f); return a != 0xFFFFFFFFUL && !(a & FILE_ATTRIBUTE_DIRECTORY); }
/* the applet n */
static const REXCPL_ITEM *item(int n)
{
    const REXCPL_HEAD *h = (const REXCPL_HEAD *)g_data; const BYTE *p = g_data + sizeof *h;
    if (!g_data || n < 0 || n >= (int)h->count) return NULL;
    while (n-- > 0) p += ((const REXCPL_ITEM *)p)->size;
    return (const REXCPL_ITEM *)p;
}
/* what stands at the end of this file */
static int load(void)
{
    char me[MAX_PATH], o[MAX_PATH + 8]; HANDLE f; REXCPL_TAIL t; DWORD n = 0; int i, k = 0; REXCPL_HEAD *h;
    if (g_data) return 1;
    if (!GetModuleFileNameA(g_inst, me, MAX_PATH)) return 0;
    for (i = 0; me[i]; i++) if (me[i] == '\\') k = i + 1;
    if (i + 6 > MAX_PATH) return 0;
    for (i = 0; i < k; i++) o[i] = me[i];
    lstrcpyA(o + k, "_REX\\"); lstrcatA(o, me + k);
    if (!there(o)) return 0;                                 /* the product is gone */
    f = CreateFileA(me, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    SetFilePointer(f, -(LONG)sizeof t, NULL, FILE_END);
    if (ReadFile(f, &t, sizeof t, &n, NULL) && n == sizeof t && t.magic == REXCPL_MAGIC && t.size >= sizeof *h && t.size < 0x400000UL &&
        (g_data = (BYTE *)LocalAlloc(LPTR, t.size)) != NULL) {
        SetFilePointer(f, -(LONG)(sizeof t + t.size), NULL, FILE_END);
        if (!ReadFile(f, g_data, t.size, &n, NULL) || n != t.size) { LocalFree(g_data); g_data = NULL; }
    }
    CloseHandle(f);
    h = (REXCPL_HEAD *)g_data;
    if (h && (!h->count || !there(h->ldr))) { LocalFree(g_data); g_data = NULL; }
    return g_data != NULL;
}
static void text(char *d, const char *s, int cap) { int i; for (i = 0; s[i] && i < cap - 1; i++) d[i] = s[i]; d[i] = 0; }
static LONG open(HWND w, int n, const char *args)
{
    const REXCPL_HEAD *h = (const REXCPL_HEAD *)g_data; char *c, dir[MAX_PATH]; STARTUPINFOA si; PROCESS_INFORMATION pi; int i, k = 0; BOOL r; HCURSOR old;
    if (!item(n)) return 1;
    c = (char *)LocalAlloc(LPTR, 4 * MAX_PATH + (args ? lstrlenA(args) : 0));
    if (!c) return 1;
    lstrcpyA(dir, h->ldr); for (i = 0; dir[i]; i++) if (dir[i] == '\\') k = i;
    dir[k] = 0;
    wsprintfA(c, "\"%s\" \"%s\\REXRUND.EXE\" shell32.dll,Control_RunDLL \"%s\",@%d", h->ldr, dir, h->real, n);
    if (args && args[0]) { lstrcatA(c, ","); lstrcatA(c, args); }
    for (i = 0; i < (int)sizeof si; i++) ((BYTE *)&si)[i] = 0;
    si.cb = sizeof si;
    old = SetCursor(LoadCursorA(NULL, IDC_WAIT));
    r = CreateProcessA(h->ldr, c, NULL, NULL, FALSE, 0, NULL, dir, &si, &pi);      /* (NT 3.1 takes no quoted name from the command line) */
    SetCursor(old);
    LocalFree(c);
    if (!r) { MessageBoxA(w, "RetroExtender could not be started.", item(n)->name, MB_OK | MB_ICONSTOP); return 1; }
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    return 0;
}
LONG WINAPI CPlApplet(HWND w, UINT m, LONG a, LONG b)
{
    const REXCPL_ITEM *t;
    switch (m) {
    case 1: return load();                                   /* CPL_INIT */
    case 2: return g_data ? (LONG)((REXCPL_HEAD *)g_data)->count : 0;                 /* CPL_GETCOUNT */
    case 3:                                                  /* CPL_INQUIRE: CPL_DYNAMIC_RES - CPL_NEWINQUIRE tells it */
        if (b) { CPLINFO_ *i = (CPLINFO_ *)b; i->idIcon = i->idName = i->idInfo = 0; i->lData = 0; }
        return 0;
    case 8:                                                  /* CPL_NEWINQUIRE; the ANSI form, the only one NT 3.1's takes */
        t = item((int)a);
        if (b && t) {
            NEWCPLINFO_ *i = (NEWCPLINFO_ *)b;
            i->dwSize = sizeof *i; i->dwFlags = 0; i->dwHelpContext = 0; i->lData = 0;
            i->hIcon = t->cbicon ? CreateIconFromResource((PBYTE)t->icon, t->cbicon, TRUE, 0x00030000) : NULL;
            if (!i->hIcon) i->hIcon = LoadIconA(NULL, IDI_APPLICATION);
            text(i->szName, t->name, sizeof i->szName); text(i->szInfo, t->info, sizeof i->szInfo); i->szHelpFile[0] = 0;
        }
        return 0;
    case 5: return open(w, (int)a, NULL);                    /* CPL_DBLCLK */
    case 9: return !open(w, (int)a, (const char *)b);        /* CPL_STARTWPARMSA */
    case 7: if (g_data) { LocalFree(g_data); g_data = NULL; } return 0;               /* CPL_EXIT */
    }
    return 0;
}
/* (REXRUND asks for it: a stand-in must not open a stand-in) */
int WINAPI RexCplStandIn(void) { return 1; }
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID r)
{
    (void)r;
    if (why == DLL_PROCESS_ATTACH) g_inst = h;
    return TRUE;
}
