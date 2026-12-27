/*
 * tabtest.c - RetroExtender probe: a tab control and a mouse click
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * TABTEST output-file [seconds]
 *
 * A window with a SysTabControl32 of three tabs.  A click on the second tab
 * is sent (WM_LBUTTONDOWN / WM_LBUTTONUP at its TCM_GETITEMRECT centre) and
 * the probe writes the notifications the parent receives and the selection
 * after it, then TCM_SETCURFOCUS / Ctrl+Tab style keys.  CPU-Z's tabs did
 * not change on Windows NT 3.1.  With seconds: mouse clicks from the screen
 * are counted for that long.
 */
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>

static FILE *o;
static HWND g_tab;
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_NOTIFY) {
        NMHDR *n = (NMHDR *)l;
        fprintf(o, "WM_NOTIFY id=%u code=%d sel=%d\n", (unsigned)n->idFrom, (int)n->code, (int)SendMessageW(g_tab, TCM_GETCURSEL, 0, 0));
        fflush(o);
    }
    if (m == WM_NOTIFYFORMAT && l == NF_QUERY) return NFR_UNICODE;
    return DefWindowProcW(h, m, w, l);
}
static void pump(DWORD ms)
{
    MSG msg; DWORD t0 = GetTickCount();
    while (GetTickCount() - t0 < ms) {
        if (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); } else Sleep(10);
    }
}
int main(int argc, char **argv)
{
    WNDCLASSW wc; HWND top; INITCOMMONCONTROLSEX ic; TCITEMW it; RECT r; int i, x, y;
    static const WCHAR *names[] = { L"CPU", L"Mainboard", L"Memory" };
    if (argc < 2 || (o = fopen(argv[1], "w")) == NULL) return 2;
    fprintf(o, "TABTEST version %08lx\n", GetVersion());
    ic.dwSize = sizeof ic; ic.dwICC = ICC_TAB_CLASSES;
    fprintf(o, "InitCommonControlsEx=%d\n", InitCommonControlsEx(&ic));
    ZeroMemory(&wc, sizeof wc); wc.lpfnWndProc = proc; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = L"TabTest";
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1); wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassW(&wc);
    top = CreateWindowExW(0, L"TabTest", L"TABTEST", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 400, 250, NULL, NULL, GetModuleHandleA(NULL), NULL);
    g_tab = CreateWindowExW(0, WC_TABCONTROLW, L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_TABSTOP,
                            10, 10, 360, 180, top, (HMENU)1000, GetModuleHandleA(NULL), NULL);
    fprintf(o, "tab=%p\n", (void *)g_tab);
    for (i = 0; i < 3; i++) {
        ZeroMemory(&it, sizeof it); it.mask = TCIF_TEXT; it.pszText = (LPWSTR)names[i];
        fprintf(o, "TCM_INSERTITEMW %d -> %d\n", i, (int)SendMessageW(g_tab, TCM_INSERTITEMW, i, (LPARAM)&it));
    }
    pump(300);
    SendMessageW(g_tab, TCM_GETITEMRECT, 1, (LPARAM)&r);
    x = (r.left + r.right) / 2; y = (r.top + r.bottom) / 2;
    fprintf(o, "item 1 rect %ld,%ld,%ld,%ld sel=%d\n", r.left, r.top, r.right, r.bottom, (int)SendMessageW(g_tab, TCM_GETCURSEL, 0, 0));
    fprintf(o, "TCM_HITTEST: see below\n");
    {
        TCHITTESTINFO hi; hi.pt.x = x; hi.pt.y = y; hi.flags = 0;
        fprintf(o, "TCM_HITTEST (%d,%d) -> %d flags=%u\n", x, y, (int)SendMessageW(g_tab, TCM_HITTEST, 0, (LPARAM)&hi), hi.flags);
    }
    SendMessageW(g_tab, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(x, y));
    SendMessageW(g_tab, WM_LBUTTONUP, 0, MAKELPARAM(x, y));
    pump(300);
    fprintf(o, "after click: sel=%d\n", (int)SendMessageW(g_tab, TCM_GETCURSEL, 0, 0));
    SetFocus(g_tab);
    SendMessageW(g_tab, WM_KEYDOWN, VK_RIGHT, 0x014D0001);
    pump(300);
    fprintf(o, "after VK_RIGHT: sel=%d\n", (int)SendMessageW(g_tab, TCM_GETCURSEL, 0, 0));
    if (argc > 2) { fflush(o); pump((DWORD)atoi(argv[2]) * 1000); fprintf(o, "after screen: sel=%d\n", (int)SendMessageW(g_tab, TCM_GETCURSEL, 0, 0)); }
    fclose(o);
    DestroyWindow(top);
    return 0;
}
