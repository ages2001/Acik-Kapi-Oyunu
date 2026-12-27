/*
 * mnusub.c - RetroExtender probe: does a popup keep its submenu when its item is changed?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * MNUSUB output-file
 *
 * A bar with popups, one of them with a popup of its own.  The text of an item
 * is changed with SetMenuItemInfoW(MIIM_STRING), by position and by the
 * submenu, then its state, then with ModifyMenuW as a string; after each the
 * submenus are looked at.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef struct { UINT cb, mask, type, state, id; HMENU sub; HBITMAP c, u; ULONG_PTR data; LPWSTR text; UINT cch; HBITMAP it; } MII;
typedef BOOL (WINAPI *SMI)(HMENU, UINT, BOOL, const MII *);
static FILE *f;
static void show(const char *what, BOOL ok, HMENU bar)
{
    int i, j; fprintf(f, "%-44s %s:", what, ok ? "ok" : "FAILED");
    for (i = 0; i < GetMenuItemCount(bar); i++) {
        HMENU s = GetSubMenu(bar, i); WCHAR t[40]; char a[40]; t[0] = 0; GetMenuStringW(bar, i, t, 40, MF_BYPOSITION); WideCharToMultiByte(CP_ACP, 0, t, -1, a, 40, NULL, NULL);
        fprintf(f, "  [%d '%s' ", i, a);
        if (!s) fprintf(f, "no submenu]"); else if (!IsMenu(s)) fprintf(f, "submenu is GONE]"); else { fprintf(f, "%d items", GetMenuItemCount(s)); for (j = 0; j < GetMenuItemCount(s); j++) if (GetSubMenu(s, j)) fprintf(f, ", %d is a popup of %d", j, GetMenuItemCount(GetSubMenu(s, j))); fprintf(f, "]"); }
    }
    fprintf(f, "\n"); fflush(f);
}
int main(int argc, char **argv)
{
    HMENU bar, p1, p2, sub; MII m; SMI smi; BOOL ok;
    if (argc < 2 || !(f = fopen(argv[1], "w"))) return 2;
    fprintf(f, "MNUSUB  host GetVersion=0x%08lx\n", (unsigned long)GetVersion());
    smi = (SMI)GetProcAddress(GetModuleHandleA("USER32.DLL"), "SetMenuItemInfoW");
    bar = CreateMenu(); p1 = CreatePopupMenu(); p2 = CreatePopupMenu(); sub = CreatePopupMenu();
    AppendMenuW(p1, MF_STRING, 101, L"One"); AppendMenuW(p1, MF_STRING, 102, L"Two");
    AppendMenuW(sub, MF_STRING, 201, L"A"); AppendMenuW(sub, MF_STRING, 202, L"B"); AppendMenuW(sub, MF_STRING, 203, L"C");
    AppendMenuW(p2, MF_STRING, 103, L"Three"); AppendMenuW(p2, MF_POPUP, (UINT_PTR)sub, L"More");
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)p1, L"File"); AppendMenuW(bar, MF_POPUP, (UINT_PTR)p2, L"Edit");
    show("made", TRUE, bar);
    memset(&m, 0, sizeof m); m.cb = sizeof m; m.mask = 0x40 /* MIIM_STRING */; m.text = L"Datei"; m.cch = 5;
    if (smi) {
        SetLastError(0); ok = smi(bar, 0, TRUE, &m); show("SetMenuItemInfo(bar, 0, position, text)", ok, bar);
        m.text = L"Bearbeiten"; m.cch = 10; ok = smi(bar, 1, TRUE, &m); show("SetMenuItemInfo(bar, 1, position, text)", ok, bar);
        m.text = L"Mehr"; m.cch = 4; ok = smi(p2, 1, TRUE, &m); show("SetMenuItemInfo(popup, 1, position, text)", ok, bar);
        m.mask = 1 /* MIIM_STATE */; m.state = 3 /* MFS_GRAYED */; ok = smi(p2, 1, TRUE, &m); show("SetMenuItemInfo(popup, 1, position, state)", ok, bar);
        m.mask = 0x40; m.text = L"Drei"; m.cch = 4; ok = smi(bar, 103, FALSE, &m); show("SetMenuItemInfo(bar, 103 below, command)", ok, bar);
    } else fprintf(f, "no SetMenuItemInfoW\n");
    ok = ModifyMenuW(bar, 102, MF_BYCOMMAND | MF_STRING, 102, L"Zwei"); show("ModifyMenu(bar, 102 below, command)", ok, bar);
    ok = ModifyMenuW(bar, 0, MF_BYPOSITION | MF_POPUP, (UINT_PTR)GetSubMenu(bar, 0), L"File"); show("ModifyMenu(bar, 0, the same submenu)", ok, bar);
    ok = ModifyMenuW(bar, 0, MF_BYPOSITION | MF_STRING, 5, L"Plain"); show("ModifyMenu(bar, 0, a string)", ok, bar);
    fprintf(f, "end\n"); fclose(f); return 0;
}
