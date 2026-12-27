/*
 * cbotst.c - RetroExtender probe: an owner-drawn combo box with an edit field (CBS_DROPDOWN, CBS_OWNERDRAWFIXED, CBS_HASSTRINGS)
 * by the Retro Driver Consortium (initial development: ages2001) - GPL-2.0
 *
 *   CBOTST output-file
 *
 * WordPad's lists of fonts: the name is looked for in the list, chosen, and has to stand in the field.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static FILE *g_f; static int g_draw;
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_MEASUREITEM) { ((MEASUREITEMSTRUCT *)l)->itemHeight = 16; return TRUE; }
    if (m == WM_DRAWITEM) { g_draw++; return TRUE; }
    if (m == WM_COMPAREITEM) return 0;
    return DefWindowProcW(h, m, w, l);
}
static void text(const char *what, HWND c)
{
    WCHAR t[64]; char a[64]; HWND e = GetWindow(c, GW_CHILD); t[0] = 0; GetWindowTextW(c, t, 64); WideCharToMultiByte(CP_ACP, 0, t, -1, a, 64, NULL, NULL);
    fprintf(g_f, "    %-26s combo '%s'", what, a); t[0] = 0; if (e) { GetWindowTextW(e, t, 64); WideCharToMultiByte(CP_ACP, 0, t, -1, a, 64, NULL, NULL); fprintf(g_f, " field '%s'", a); } fprintf(g_f, " chosen %ld\n", (long)SendMessageW(c, CB_GETCURSEL, 0, 0));
}
int main(int argc, char **argv)
{
    static const struct { const char *n; DWORD st; } S[] = { { "plain", CBS_DROPDOWN | CBS_SORT | CBS_HASSTRINGS }, { "owner-drawn", CBS_DROPDOWN | CBS_OWNERDRAWFIXED | CBS_SORT | CBS_HASSTRINGS }, { "owner-drawn, not sorted", CBS_DROPDOWN | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS }, { "WordPad's (352h)", 0x352 } };
    WNDCLASSW c; HWND h, b; int i; MSG m;
    if (argc < 2 || !(g_f = fopen(argv[1], "w"))) return 2;
    fprintf(g_f, "CBOTST  host GetVersion=0x%08lx\n", (unsigned long)GetVersion());
    memset(&c, 0, sizeof c); c.lpfnWndProc = wp; c.hInstance = GetModuleHandleA(NULL); c.lpszClassName = L"CboW"; RegisterClassW(&c);
    h = CreateWindowExW(0, L"CboW", L"cbo", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 50, 50, 300, 200, NULL, NULL, c.hInstance, NULL);
    for (i = 0; i < 4; i++) {
        b = CreateWindowExW(0, L"COMBOBOX", NULL, WS_CHILD | WS_VISIBLE | WS_VSCROLL | S[i].st, 5, 5, 160, 120, h, (HMENU)(100 + i), c.hInstance, NULL);
        fprintf(g_f, "%s: window %s, style %08lx\n", S[i].n, b ? "made" : "NOT MADE", b ? (unsigned long)GetWindowLongA(b, GWL_STYLE) : 0);
        if (!b) continue;
        SendMessageW(b, CB_ADDSTRING, 0, (LPARAM)L"Times"); SendMessageW(b, CB_ADDSTRING, 0, (LPARAM)L"Arial"); SendMessageW(b, CB_ADDSTRING, 0, (LPARAM)L"Courier");
        fprintf(g_f, "    items %ld, exact 'Arial' %ld, 'Ar' %ld\n", (long)SendMessageW(b, CB_GETCOUNT, 0, 0), (long)SendMessageW(b, CB_FINDSTRINGEXACT, (WPARAM)-1, (LPARAM)L"Arial"), (long)SendMessageW(b, CB_FINDSTRING, (WPARAM)-1, (LPARAM)L"Ar"));
        { WCHAR t[40]; char a[40]; LRESULT r; t[0] = 0; r = SendMessageW(b, CB_GETLBTEXT, 0, (LPARAM)t); WideCharToMultiByte(CP_ACP, 0, t, -1, a, 40, NULL, NULL); fprintf(g_f, "    text of item 0: %ld '%s'\n", (long)r, a); }
        SendMessageW(b, CB_SETCURSEL, 1, 0); text("CB_SETCURSEL 1:", b);
        SetWindowTextW(b, L"Courier"); text("SetWindowText Courier:", b);
        SendMessageW(b, CB_SELECTSTRING, (WPARAM)-1, (LPARAM)L"Times"); text("CB_SELECTSTRING Times:", b);
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
        DestroyWindow(b);
    }
    fprintf(g_f, "end\n"); fclose(g_f); return 0;
}
