/*
 * RetroExtender - probe: what a program ties to the items of its menus
 *
 * Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 as published
 * by the Free Software Foundation.
 *
 * ModifyMenu / InsertMenu with MF_OWNERDRAW, SetMenuItemInfo and
 * InsertMenuItem give an item a value of the program's; GetMenuItemInfo has
 * to give it back, also of an item in a menu bar and of one that is text
 * again (Free Download Manager 3.9 takes it for the address of its object).
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef struct { UINT cbSize, fMask, fType, fState, wID; HMENU hSubMenu; HBITMAP c, u; ULONG_PTR dwItemData; LPWSTR dwTypeData; UINT cch; HBITMAP bmp; } MII;
typedef BOOL (WINAPI *GP)(HMENU, UINT, BOOL, MII *);
static GP pGet, pSet, pIns; static int bad;
static void look(HMENU m, UINT i, ULONG_PTR want, HMENU sub, UINT id, const char *what)
{
    MII q; int ok; memset(&q, 0, sizeof q); q.cbSize = 48; q.fMask = 0x27;
    if (!pGet(m, i, TRUE, &q)) { printf("WRONG  %-44s no answer (%lu)\n", what, GetLastError()); bad++; return; }
    ok = q.dwItemData == want && q.hSubMenu == sub && (sub || q.wID == id); if (!ok) bad++;
    printf("%s  %-44s data %lX (%lX) id %X\n", ok ? "right" : "WRONG", what, (DWORD)q.dwItemData, (DWORD)want, q.wID);
}
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM l)
{
    if (m == WM_MEASUREITEM) { ((MEASUREITEMSTRUCT *)l)->itemWidth = 60; ((MEASUREITEMSTRUCT *)l)->itemHeight = 18; return TRUE; }
    return DefWindowProcA(w, m, a, l);
}
int main(void)
{
    WNDCLASSA c; HWND w; HMENU bar = CreateMenu(), p1 = CreatePopupMenu(), p2 = CreatePopupMenu(), p3 = CreatePopupMenu(); MII q; HMODULE u = GetModuleHandleA("USER32.DLL");
    pGet = (GP)GetProcAddress(u, "GetMenuItemInfoW"); pSet = (GP)GetProcAddress(u, "SetMenuItemInfoW"); pIns = (GP)GetProcAddress(u, "InsertMenuItemW");
    if (!pGet || !pSet || !pIns) { printf("no MenuItemInfo\n"); return 2; }
    memset(&c, 0, sizeof c); c.lpfnWndProc = proc; c.hInstance = GetModuleHandleA(NULL); c.lpszClassName = "BARDATA"; RegisterClassA(&c);
    AppendMenuA(p1, MF_STRING, 101, "One"); AppendMenuA(p1, MF_STRING, 102, "Two"); AppendMenuA(p2, MF_STRING, 201, "Three"); AppendMenuA(p3, MF_STRING, 301, "Four");
    AppendMenuA(bar, MF_POPUP, (UINT_PTR)p1, "&First"); AppendMenuA(bar, MF_STRING, 55, "&Second");
    w = CreateWindowA("BARDATA", "bardata", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 400, 200, NULL, bar, c.hInstance, NULL);
    ModifyMenuW(bar, 0, MF_BYPOSITION | MF_OWNERDRAW | MF_POPUP, (UINT_PTR)p1, (LPCWSTR)0x1111); look(bar, 0, 0x1111, p1, 0, "bar, submenu, ModifyMenuW");
    ModifyMenuA(bar, 1, MF_BYPOSITION | MF_OWNERDRAW, 55, (LPCSTR)0x2222); look(bar, 1, 0x2222, NULL, 55, "bar, command, ModifyMenuA");
    ModifyMenuW(bar, 1, MF_BYPOSITION | MF_OWNERDRAW | MF_GRAYED, 56, (LPCWSTR)0x2223); look(bar, 1, 0x2223, NULL, 56, "bar, command, new identifier");
    { UINT s = GetMenuState(bar, 1, MF_BYPOSITION); if (!(s & MF_GRAYED)) { printf("WRONG  bar, command, not gray (%X)\n", s); bad++; } }
    InsertMenuW(bar, 1, MF_BYPOSITION | MF_POPUP, (UINT_PTR)p2, L"&Between"); ModifyMenuW(bar, 1, MF_BYPOSITION | MF_OWNERDRAW | MF_POPUP, (UINT_PTR)p2, (LPCWSTR)0x3333);
    look(bar, 1, 0x3333, p2, 0, "bar, submenu put between"); look(bar, 0, 0x1111, p1, 0, "bar, the one before it"); look(bar, 2, 0x2223, NULL, 56, "bar, the one after it");
    ModifyMenuW(bar, 1, MF_BYPOSITION | MF_STRING | MF_POPUP, (UINT_PTR)p2, L"&Text"); look(bar, 1, 0x3333, p2, 0, "bar, submenu, text again");
    ModifyMenuW(p1, 0, MF_BYPOSITION | MF_OWNERDRAW, 101, (LPCWSTR)0x4444); look(p1, 0, 0x4444, NULL, 101, "menu, ModifyMenuW");
    ModifyMenuW(p1, 0, MF_BYPOSITION | MF_STRING, 101, L"One"); look(p1, 0, 0x4444, NULL, 101, "menu, text again");
    memset(&q, 0, sizeof q); q.cbSize = 48; q.fMask = 0x20; q.dwItemData = 0x5555; pSet(p1, 1, TRUE, &q); look(p1, 1, 0x5555, NULL, 102, "menu, SetMenuItemInfo, data alone");
    memset(&q, 0, sizeof q); q.cbSize = 48; q.fMask = 0x32; q.wID = 103; q.dwItemData = 0x6666; q.dwTypeData = L"Text"; pIns(p1, 1, TRUE, &q);
    look(p1, 1, 0x6666, NULL, 103, "menu, InsertMenuItem, text and data"); look(p1, 2, 0x5555, NULL, 102, "menu, the one after it");
    memset(&q, 0, sizeof q); q.cbSize = 48; q.fMask = 0x20; q.dwItemData = 0x7777; pSet(bar, 0, TRUE, &q); look(bar, 0, 0x7777, p1, 0, "bar, SetMenuItemInfo, data alone");
    DrawMenuBar(w);
    printf("%d wrong\n", bad); fflush(stdout);
    DestroyWindow(w); return bad != 0;
}
