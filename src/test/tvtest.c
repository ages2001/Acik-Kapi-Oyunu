/*
 * tvtest.c - RetroExtender probe: a tree view of the common controls
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * TVTEST output-file
 *
 * InitCommonControlsEx, then a window with a tree view child (by the class
 * name, as PuTTY creates its category tree), two items inserted with
 * TVM_INSERTITEMW.  Prints what each step answers and shows the window for
 * ten seconds.  PuTTY's configuration dialog had no category tree on
 * Windows NT 3.1.
 */
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_DESTROY) PostQuitMessage(0);
    return DefWindowProcW(h, m, w, l);
}

int main(int argc, char **argv)
{
    FILE *o; WNDCLASSW wc; HWND top, tv; INITCOMMONCONTROLSEX ic; BOOL ok; RECT r; DWORD t0; MSG msg;
    TVINSERTSTRUCTW is; HTREEITEM a, b; WNDCLASSW g;
    if (argc < 2 || (o = fopen(argv[1], "w")) == NULL) return 2;
    fprintf(o, "TVTEST version %08lx\n", GetVersion());
    ic.dwSize = sizeof ic; ic.dwICC = ICC_TREEVIEW_CLASSES;
    SetLastError(0); ok = InitCommonControlsEx(&ic);
    fprintf(o, "InitCommonControlsEx ok=%d err=%lu\n", ok, GetLastError());
    ok = GetClassInfoW(NULL, L"SysTreeView32", &g);
    fprintf(o, "GetClassInfoW(NULL, SysTreeView32) ok=%d inst=%p style=%x\n", ok, ok ? (void *)g.hInstance : NULL, ok ? g.style : 0);
    ZeroMemory(&wc, sizeof wc); wc.lpfnWndProc = proc; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = L"TvTest";
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassW(&wc);
    top = CreateWindowExW(0, L"TvTest", L"TVTEST", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 400, 300, NULL, NULL, GetModuleHandleA(NULL), NULL);
    fprintf(o, "top=%p\n", (void *)top);
    SetLastError(0);
    tv = CreateWindowExW(WS_EX_CLIENTEDGE, L"SysTreeView32", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | TVS_HASLINES | TVS_HASBUTTONS | TVS_LINESATROOT | TVS_SHOWSELALWAYS,
                         10, 10, 200, 200, top, (HMENU)100, GetModuleHandleA(NULL), NULL);
    fprintf(o, "treeview=%p err=%lu\n", (void *)tv, GetLastError());
    if (tv) {
        ZeroMemory(&is, sizeof is); is.hParent = TVI_ROOT; is.hInsertAfter = TVI_LAST; is.item.mask = TVIF_TEXT; is.item.pszText = L"Session";
        a = (HTREEITEM)SendMessageW(tv, TVM_INSERTITEMW, 0, (LPARAM)&is);
        is.hParent = a; is.item.pszText = L"Logging";
        b = (HTREEITEM)SendMessageW(tv, TVM_INSERTITEMW, 0, (LPARAM)&is);
        SendMessageW(tv, TVM_EXPAND, TVE_EXPAND, (LPARAM)a);
        GetWindowRect(tv, &r);
        fprintf(o, "items %p %p visible=%d rect=%ld,%ld,%ld,%ld count=%ld\n", (void *)a, (void *)b, IsWindowVisible(tv), r.left, r.top, r.right, r.bottom,
                (long)SendMessageW(tv, TVM_GETCOUNT, 0, 0));
    }
    fflush(o);
    t0 = GetTickCount();
    while (GetTickCount() - t0 < 10000) {
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
        Sleep(50);
    }
    fclose(o);
    return 0;
}
