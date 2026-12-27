/*
 * cbxtest.c - RetroExtender probe: Enter in a ComboBoxEx's edit
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * CBXTEST output-file
 *
 * A window with a ComboBoxEx (CBS_DROPDOWN), its edit subclassed once more
 * the way 7-Zip File Manager does it (SetWindowLongPtr / CallWindowProc).
 * Text is put in the edit, then WM_KEYDOWN VK_RETURN is sent to the edit
 * and posted to it; the probe writes which notifications reached the parent
 * (CBEN_ENDEDITW, CBEN_ENDEDITA) and the window procedures seen.  7-Zip
 * File Manager's address box did nothing on Enter on Windows NT 3.1.
 */
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>

static FILE *o;
static WNDPROC g_orig;
static int g_endw, g_enda, g_keys;

static LRESULT CALLBACK editsub(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_KEYDOWN) { g_keys++; fprintf(o, "outer subclass WM_KEYDOWN %u\n", (unsigned)w); }
    return CallWindowProcW(g_orig, h, m, w, l);
}
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_NOTIFY) {
        NMHDR *n = (NMHDR *)l;
        if (n->code == CBEN_ENDEDITW) { NMCBEENDEDITW *e = (NMCBEENDEDITW *)l; g_endw++; fprintf(o, "CBEN_ENDEDITW why=%d\n", e->iWhy); }
        else if (n->code == CBEN_ENDEDITA) { g_enda++; fprintf(o, "CBEN_ENDEDITA\n"); }
        else fprintf(o, "WM_NOTIFY code=%d\n", (int)n->code);
    }
    if (m == WM_NOTIFYFORMAT && l == NF_QUERY) return NFR_UNICODE;
    if (m == WM_DESTROY) PostQuitMessage(0);
    return DefWindowProcW(h, m, w, l);
}

int main(int argc, char **argv)
{
    WNDCLASSW wc; HWND top, cbx, cb, ed; INITCOMMONCONTROLSEX ic; MSG msg; DWORD t0; WNDPROC before;
    if (argc < 2 || (o = fopen(argv[1], "w")) == NULL) return 2;
    fprintf(o, "CBXTEST version %08lx\n", GetVersion());
    ic.dwSize = sizeof ic; ic.dwICC = ICC_USEREX_CLASSES;
    fprintf(o, "InitCommonControlsEx=%d\n", InitCommonControlsEx(&ic));
    ZeroMemory(&wc, sizeof wc); wc.lpfnWndProc = proc; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = L"CbxTest";
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassW(&wc);
    top = CreateWindowExW(0, L"CbxTest", L"CBXTEST", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 400, 200, NULL, NULL, GetModuleHandleA(NULL), NULL);
    cbx = CreateWindowExW(0, WC_COMBOBOXEXW, L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWN | WS_VSCROLL,
                          10, 10, 300, 200, top, (HMENU)1001, GetModuleHandleA(NULL), NULL);
    SendMessageW(cbx, CCM_SETUNICODEFORMAT, 1, 0);
    fprintf(o, "CBEM_SETEXTENDEDSTYLE old=%lx\n", (unsigned long)SendMessageW(cbx, CBEM_SETEXTENDEDSTYLE, 4, 4));   /* as 7-Zip FM */
    cb = (HWND)SendMessageW(cbx, CBEM_GETCOMBOCONTROL, 0, 0);
    ed = (HWND)SendMessageW(cbx, CBEM_GETEDITCONTROL, 0, 0);
    fprintf(o, "cbx=%p combo=%p edit=%p editparent=%p\n", (void *)cbx, (void *)cb, (void *)ed, ed ? (void *)GetParent(ed) : NULL);
    before = (WNDPROC)GetWindowLongW(ed, GWL_WNDPROC);
    SetWindowLongW(ed, GWL_USERDATA, 0x12345678);
    g_orig = (WNDPROC)SetWindowLongW(ed, GWL_WNDPROC, (LONG)editsub);
    fprintf(o, "edit proc before=%p orig returned=%p now=%p\n", (void *)before, (void *)g_orig, (void *)GetWindowLongW(ed, GWL_WNDPROC));
    SetWindowTextW(ed, L"C:\\TEMP\\");
    SetFocus(ed);
    SendMessageW(ed, WM_KEYDOWN, VK_RETURN, 0x001C0001);
    fprintf(o, "after SendMessage: keys=%d endW=%d endA=%d\n", g_keys, g_endw, g_enda);
    PostMessageW(ed, WM_KEYDOWN, VK_RETURN, 0x001C0001);
    t0 = GetTickCount();
    while (GetTickCount() - t0 < 1500) {
        if (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); } else Sleep(10);
    }
    fprintf(o, "after PostMessage: keys=%d endW=%d endA=%d\n", g_keys, g_endw, g_enda);
    if (argc > 2) {                                   /* then keys from the keyboard for that many seconds */
        DWORD secs = (DWORD)atoi(argv[2]);
        SetFocus(ed); fflush(o);
        t0 = GetTickCount();
        while (GetTickCount() - t0 < secs * 1000) {
            if (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); } else Sleep(10);
        }
        fprintf(o, "after keyboard: keys=%d endW=%d endA=%d\n", g_keys, g_endw, g_enda);
    }
    fclose(o);
    DestroyWindow(top);
    return 0;
}
