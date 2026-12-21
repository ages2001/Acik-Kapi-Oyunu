/*
 * imgtest.c - RetroExtender probe: image lists and small icons
 * by ages2001
 *
 * A window with four rows, each drawing the same icon through a COMCTL32
 * image list: ILC_COLOR4|ILC_MASK, ILC_COLOR8|ILC_MASK, ILC_COLOR24|ILC_MASK,
 * ILC_COLOR32|ILC_MASK (Process Explorer's process list uses the last), the
 * icon from ExtractIconExW's small icon of the probe's own file and from
 * LoadIcon(IDI_APPLICATION), drawn with ImageList_Draw and ImageList_DrawEx.
 * Run through REXLDR to get REX's COMCTL32 and SHELL32 functions.
 */
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>

static HIMAGELIST il[4]; static int ok[4][2];
static const char *nm[4] = { "COLOR4", "COLOR8", "COLOR24", "COLOR32" };

static LRESULT CALLBACK wp(HWND w, UINT m, WPARAM a, LPARAM l)
{
    if (m == WM_PAINT) {
        PAINTSTRUCT ps; HDC dc = BeginPaint(w, &ps); int i; char t[80];
        for (i = 0; i < 4; i++) {
            wsprintfA(t, "%s: add %d %d", nm[i], ok[i][0], ok[i][1]);
            TextOutA(dc, 10, 10 + i * 30, t, lstrlenA(t));
            if (il[i]) {
                ImageList_Draw(il[i], 0, dc, 200, 10 + i * 30, ILD_NORMAL);
                ImageList_Draw(il[i], 1, dc, 230, 10 + i * 30, ILD_NORMAL);
                ImageList_DrawEx(il[i], 0, dc, 260, 10 + i * 30, 16, 16, CLR_NONE, CLR_NONE, ILD_NORMAL);
                ImageList_DrawEx(il[i], 1, dc, 290, 10 + i * 30, 16, 16, CLR_DEFAULT, CLR_DEFAULT, ILD_TRANSPARENT);
            }
        }
        EndPaint(w, &ps);
        return 0;
    }
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcA(w, m, a, l);
}

int WINAPI WinMain(HINSTANCE h, HINSTANCE p, LPSTR c, int s)
{
    WNDCLASSA wc; HWND w; MSG msg; int i; HICON big = NULL, sm = NULL, app; WCHAR me[MAX_PATH];
    static const UINT fl[4] = { ILC_COLOR4 | ILC_MASK, ILC_COLOR8 | ILC_MASK, ILC_COLOR24 | ILC_MASK, ILC_COLOR32 | ILC_MASK };
    (void)p; (void)c;
    InitCommonControls();
    GetModuleFileNameW(NULL, me, MAX_PATH);
    ExtractIconExW(L"C:\\WINNT31\\system32\\progman.exe", 0, &big, &sm, 1);
    app = LoadIconA(NULL, IDI_APPLICATION);
    for (i = 0; i < 4; i++) {
        il[i] = ImageList_Create(16, 16, fl[i], 4, 4);
        if (il[i]) { ok[i][0] = ImageList_ReplaceIcon(il[i], -1, sm ? sm : app); ok[i][1] = ImageList_ReplaceIcon(il[i], -1, app); }
    }
    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = wp; wc.hInstance = h; wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH); wc.lpszClassName = "IMGTEST";
    RegisterClassA(&wc);
    w = CreateWindowA("IMGTEST", sm ? "IMGTEST (small icon made)" : "IMGTEST (no small icon)", WS_OVERLAPPEDWINDOW, 20, 20, 360, 180, NULL, NULL, h, NULL);
    ShowWindow(w, s);
    while (GetMessageA(&msg, NULL, 0, 0)) { TranslateMessage(&msg); DispatchMessageA(&msg); }
    return 0;
}
