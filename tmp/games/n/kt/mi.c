/* mi.c: menu items by identifier, the way Eclipse's SWT uses them; an edit field's limit and character places */
#define COBJMACROS
#include <windows.h>
#include <objbase.h>
#include <stdio.h>
static int bad, all;
static void ok(int c, const char *w) { all++; if (!c) bad++; printf("%s %s (error %lu)\n", c ? "ok   " : "WRONG", w, GetLastError()); SetLastError(0); }
static UINT nid = 108;
static UINT create(HMENU m, int at, UINT type)
{
    MENUITEMINFOW i; UINT id = nid++; memset(&i, 0, sizeof i); i.cbSize = sizeof i; i.fMask = MIIM_ID | MIIM_TYPE | MIIM_DATA; i.wID = id; i.dwItemData = id; i.fType = type; i.dwTypeData = L" ";
    ok(InsertMenuItemW(m, at, TRUE, &i), "InsertMenuItem"); return id;
}
static void text(HMENU m, UINT id, const WCHAR *t)
{
    MENUITEMINFOW i; WCHAR b[64]; memset(&i, 0, sizeof i); i.cbSize = sizeof i; i.fMask = MIIM_STRING; i.dwTypeData = (LPWSTR)t;
    ok(SetMenuItemInfoW(m, id, FALSE, &i), "set text by identifier");
    b[0] = 0; i.dwTypeData = b; i.cch = 64; ok(GetMenuItemInfoW(m, id, FALSE, &i) && !lstrcmpW(b, t), "text read back");
}
static void enabled(HMENU m, UINT id, int on)
{
    MENUITEMINFOW i; memset(&i, 0, sizeof i); i.cbSize = sizeof i; i.fMask = MIIM_STATE;
    ok(GetMenuItemInfoW(m, id, FALSE, &i), "state by identifier");
    if (on) i.fState &= ~(MFS_DISABLED | MFS_GRAYED); else i.fState |= MFS_DISABLED | MFS_GRAYED;
    ok(SetMenuItemInfoW(m, id, FALSE, &i), "set state by identifier");
    memset(&i, 0, sizeof i); i.cbSize = sizeof i; i.fMask = MIIM_STATE; ok(GetMenuItemInfoW(m, id, FALSE, &i) && !(i.fState & (MFS_DISABLED | MFS_GRAYED)) == on, "state read back");
}
static int cascade(HMENU m, UINT id, HMENU sub)
{
    MENUITEMINFOW i; WCHAR b[128]; int at = 0; memset(&i, 0, sizeof i); i.cbSize = sizeof i; i.fMask = MIIM_DATA;
    while (GetMenuItemInfoW(m, at, TRUE, &i)) { if (i.dwItemData == id) break; at++; }
    ok(i.dwItemData == id, "found by its data"); if (i.dwItemData != id) return -1;
    i.fMask = MIIM_STATE | MIIM_TYPE | MIIM_DATA; i.dwTypeData = b; i.cch = 128; ok(GetMenuItemInfoW(m, at, TRUE, &i), "all of it");
    i.fMask |= MIIM_SUBMENU; i.hSubMenu = sub; RemoveMenu(m, at, MF_BYPOSITION); ok(InsertMenuItemW(m, at, TRUE, &i), "inserted with a submenu");
    i.fMask = MIIM_ID; i.wID = id; ok(SetMenuItemInfoW(m, at, TRUE, &i), "identifier set");
    return at;
}
int main(void)
{
    HMENU bar = CreateMenu(), pop = CreatePopupMenu(), pop2 = CreatePopupMenu(); UINT f, e, a, s, g; HWND w, h; LRESULT r; int k; WCHAR t[80];
    f = create(bar, 0, MFT_STRING); text(bar, f, L"&File"); cascade(bar, f, pop); enabled(bar, f, 1); text(bar, f, L"&Datei");
    e = create(bar, 1, MFT_STRING); text(bar, e, L"&Edit"); enabled(bar, e, 0); enabled(bar, e, 1);
    a = create(pop, 0, MFT_STRING); text(pop, a, L"&Open"); s = create(pop, 1, MFT_SEPARATOR); enabled(pop, s, 1); g = create(pop, 2, MFT_STRING); cascade(pop, g, pop2); text(pop, g, L"&New"); enabled(pop, g, 0); enabled(bar, g, 1);
    ok(GetSubMenu(bar, 0) == pop && GetSubMenu(pop, 2) == pop2, "the submenus are still there");
    { MENUITEMINFOW i; memset(&i, 0, sizeof i); i.cbSize = sizeof i; i.fMask = MIIM_STATE; k = GetMenuItemInfoW(bar, 9999, FALSE, &i); ok(!k && GetLastError() == 1456, "an identifier that is none"); }
    ok(DeleteMenu(pop, g, MF_BYCOMMAND) && GetMenuItemCount(pop) == 2, "an item with a submenu taken out by its identifier"); ok(!DeleteMenu(pop, g, MF_BYCOMMAND), "and only once"); ok(!IsMenu(pop2), "its submenu is gone, too");
    { static const GUID c = { 0x56FDF344UL, 0xFD6D, 0x11D0, { 0x95,0x8A,0,0x60,0x97,0xC9,0xA0,0x90 } }, i3 = { 0xEA1AFB91UL, 0x9E28, 0x4B86, { 0x90,0xE9,0x9E,0x9F,0x8A,0x5E,0xEF,0xAF } }; void **o = NULL; HRESULT hr; CoInitialize(NULL);
      hr = CoCreateInstance(&c, NULL, CLSCTX_INPROC_SERVER, &i3, (void **)&o); printf("TaskbarList: %lX\n", (long)hr); ok(hr == 0 && o, "the taskbar's object");
      if (o) { void **v = *(void ***)o; hr = ((HRESULT (WINAPI *)(void *))v[3])(o); printf("HrInit %lX", (long)hr); hr = ((HRESULT (WINAPI *)(void *, HWND, int))v[10])(o, GetDesktopWindow(), 2); printf(" SetProgressState %lX\n", (long)hr); ok(((ULONG (WINAPI *)(void *))v[2])(o) == 0, "released"); } }
    w = CreateWindowA("STATIC", "", WS_OVERLAPPEDWINDOW, 0, 0, 400, 200, NULL, NULL, GetModuleHandleA(NULL), NULL);
    h = CreateWindowW(L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 200, 24, w, NULL, GetModuleHandleA(NULL), NULL);
    r = SendMessageW(h, EM_GETLIMITTEXT, 0, 0); printf("limit at the start %ld\n", (long)r); ok(r >= 30000, "a limit");
    SendMessageW(h, EM_LIMITTEXT, 50, 0); ok(SendMessageW(h, EM_GETLIMITTEXT, 0, 0) == 50, "the limit that was set");
    SendMessageW(h, EM_LIMITTEXT, 0, 0); r = SendMessageW(h, EM_GETLIMITTEXT, 0, 0); printf("limit after 0: %lX\n", (long)r); ok((r & 0x7FFFFFFF) > 60000, "no limit");
    SetWindowTextW(h, L"D:\\workspace and more"); r = SendMessageW(h, EM_POSFROMCHAR, 0, 0); k = (short)LOWORD(r); r = SendMessageW(h, EM_POSFROMCHAR, 5, 0); printf("character 0 at %d, 5 at %d,%d\n", k, (short)LOWORD(r), (short)HIWORD(r)); ok((short)LOWORD(r) > k + 15, "character places");
    k = (int)LOWORD(SendMessageW(h, EM_CHARFROMPOS, 0, MAKELPARAM(LOWORD(r) + 1, 6))); printf("back: %d\n", k); ok(k == 5, "and back"); ok(SendMessageW(h, EM_POSFROMCHAR, 99, 0) == -1, "behind the end: -1");
    h = CreateWindowW(L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_MULTILINE | WS_VSCROLL, 0, 30, 200, 80, w, NULL, GetModuleHandleA(NULL), NULL); SetWindowTextW(h, L"one\r\ntwo\tthree\r\nfour");
    r = SendMessageW(h, EM_POSFROMCHAR, 9, 0); printf("line 2, behind the tab: %d,%d\n", (short)LOWORD(r), (short)HIWORD(r)); ok((short)HIWORD(r) > 8 && (short)LOWORD(r) > 25, "second line"); r = SendMessageW(h, EM_CHARFROMPOS, 0, MAKELPARAM(LOWORD(r) + 1, HIWORD(r) + 3)); printf("back: %d line %d\n", LOWORD(r), HIWORD(r)); ok(LOWORD(r) == 9 && HIWORD(r) == 1, "and back");
    h = CreateWindowW(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWN, 0, 130, 200, 80, w, NULL, GetModuleHandleA(NULL), NULL); SendMessageW(h, CB_LIMITTEXT, 0, 0); r = SendMessageW(GetWindow(h, GW_CHILD), EM_GETLIMITTEXT, 0, 0); printf("a combo box's: %lX\n", (long)r); ok((r & 0x7FFFFFFF) > 60000, "a combo box's limit");
    SetWindowTextW(h, L"D:\\EWS"); GetWindowTextW(h, t, 80); ok(!lstrcmpW(t, L"D:\\EWS"), "a combo box's text");
    DestroyWindow(w); printf("%d checks, %d wrong\n", all, bad); return bad;
}
