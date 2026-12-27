/*
 * imgtest.c - RetroExtender probe: image lists and small icons
 * by the Retro Driver Consortium (initial development: ages2001)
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

static HIMAGELIST il[4], il2[4], il3[4], il4[4]; static int ok[4][4], ok2[4][2];
static HIMAGELIST il5[2]; static int ok5[2][4];
static const char *nm[4] = { "COLOR4", "COLOR8", "COLOR24", "COLOR32" };

static LRESULT CALLBACK wp(HWND w, UINT m, WPARAM a, LPARAM l)
{
    if (m == WM_PAINT) {
        PAINTSTRUCT ps; HDC dc = BeginPaint(w, &ps); int i; char t[80];
        for (i = 0; i < 4; i++) {
            wsprintfA(t, "%s: %d %d %d %d / %d %d", nm[i], ok[i][0], ok[i][1], ok[i][2], ok[i][3], ok2[i][0], ok2[i][1]);
            TextOutA(dc, 10, 10 + i * 30, t, lstrlenA(t));
            if (il[i]) {
                ImageList_Draw(il[i], 0, dc, 200, 10 + i * 30, ILD_NORMAL);
                ImageList_Draw(il[i], 1, dc, 230, 10 + i * 30, ILD_NORMAL);
                ImageList_DrawEx(il[i], 0, dc, 260, 10 + i * 30, 16, 16, CLR_NONE, CLR_NONE, ILD_NORMAL);
                if (il2[i]) { ImageList_DrawEx(il2[i], 2, dc, 570, 10 + i * 30, 16, 16, RGB(192, 192, 192), CLR_NONE, ILD_NORMAL);
                              ImageList_DrawEx(il2[i], 1, dc, 590, 10 + i * 30, 16, 16, RGB(255, 255, 255), CLR_NONE, ILD_NORMAL); }
                if (il3[i]) ImageList_DrawEx(il3[i], 4, dc, 140, 12 + i * 30, 16, 16, RGB(192, 192, 192), CLR_NONE, ILD_NORMAL);
                if (il4[i]) { ImageList_DrawEx(il4[i], 1, dc, 160, 12 + i * 30, 16, 16, RGB(192, 192, 192), CLR_NONE, ILD_NORMAL);
                              ImageList_DrawEx(il4[i], 2, dc, 180, 12 + i * 30, 16, 16, RGB(192, 192, 192), CLR_NONE, ILD_NORMAL); }
                ImageList_DrawEx(il[i], 1, dc, 290, 10 + i * 30, 16, 16, CLR_DEFAULT, CLR_DEFAULT, ILD_TRANSPARENT);
                ImageList_DrawEx(il[i], 2, dc, 320, 10 + i * 30, 16, 16, CLR_NONE, CLR_NONE, ILD_NORMAL);
                ImageList_DrawEx(il[i], 3, dc, 350, 10 + i * 30, 16, 16, CLR_NONE, CLR_NONE, ILD_NORMAL);
                /* Process Explorer's process list: a background colour, no foreground */
                ImageList_DrawEx(il[i], 3, dc, 380, 10 + i * 30, 16, 16, RGB(255, 255, 255), CLR_NONE, ILD_NORMAL);
                ImageList_DrawEx(il[i], 3, dc, 410, 10 + i * 30, 16, 16, RGB(255, 255, 160), CLR_NONE, ILD_TRANSPARENT);
                ImageList_DrawEx(il[i], 2, dc, 440, 10 + i * 30, 0, 0, RGB(255, 255, 255), CLR_NONE, ILD_NORMAL);
                {   /* into a row buffer, as Process Explorer draws its process list:
                     * a 32-bit DIB section, then a compatible bitmap */
                    BITMAPINFO bi; void *bits; HDC m = CreateCompatibleDC(dc); HBITMAP b, cb; HGDIOBJ o; RECT r;
                    memset(&bi, 0, sizeof bi);
                    bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = 40; bi.bmiHeader.biHeight = -16;
                    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
                    b = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
                    if (b) {
                        o = SelectObject(m, b); SetRect(&r, 0, 0, 40, 16); FillRect(m, &r, (HBRUSH)GetStockObject(LTGRAY_BRUSH));
                        ImageList_DrawEx(il[i], 3, m, 16, 0, 16, 16, RGB(255, 255, 255), CLR_NONE, ILD_NORMAL);
                        BitBlt(dc, 470, 10 + i * 30, 40, 16, m, 0, 0, SRCCOPY);
                        SelectObject(m, o); DeleteObject(b);
                    }
                    cb = CreateCompatibleBitmap(dc, 40, 16);
                    if (cb) {
                        o = SelectObject(m, cb); SetRect(&r, 0, 0, 40, 16); FillRect(m, &r, (HBRUSH)GetStockObject(LTGRAY_BRUSH));
                        ImageList_DrawEx(il[i], 3, m, 16, 0, 16, 16, RGB(255, 255, 255), CLR_NONE, ILD_NORMAL);
                        BitBlt(dc, 520, 10 + i * 30, 40, 16, m, 0, 0, SRCCOPY);
                        SelectObject(m, o); DeleteObject(cb);
                    }
                    DeleteDC(m);
                }
            }
        }
        for (i = 0; i < 2; i++) {                      /* Process Explorer's icon cache */
            HDC m = CreateCompatibleDC(dc); HBITMAP cb = CreateCompatibleBitmap(dc, 80, 16); HGDIOBJ o; RECT r; int k;
            wsprintfA(t, "PX%d: %d %d %d n=%d", i ? 32 : 16, ok5[i][0], ok5[i][1], ok5[i][2], ok5[i][3]);
            TextOutA(dc, 10, 130 + i * 20, t, lstrlenA(t));
            if (il5[i] && cb) {
                o = SelectObject(m, cb); SetRect(&r, 0, 0, 80, 16); FillRect(m, &r, (HBRUSH)GetStockObject(WHITE_BRUSH));
                for (k = 0; k < 3; k++) ImageList_DrawEx(il5[i], k, m, 16 + k * 20, 0, 16, 16, RGB(255, 255, 255), CLR_NONE, ILD_NORMAL);
                BitBlt(dc, 200, 130 + i * 20, 80, 16, m, 0, 0, SRCCOPY);
                SelectObject(m, o);
            }
            if (cb) DeleteObject(cb);
            DeleteDC(m);
        }
        EndPaint(w, &ps);
        return 0;
    }
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcA(w, m, a, l);
}

int WINAPI WinMain(HINSTANCE h, HINSTANCE p, LPSTR c, int s)
{
    WNDCLASSA wc; HWND w; MSG msg; int i; HICON big = NULL, sm = NULL, app, sfi1, sfi2; WCHAR me[MAX_PATH];
    static const UINT fl[4] = { ILC_COLOR4 | ILC_MASK, ILC_COLOR8 | ILC_MASK, ILC_COLOR24 | ILC_MASK, ILC_COLOR32 | ILC_MASK };
    (void)p; (void)c;
    InitCommonControls();
    GetModuleFileNameW(NULL, me, MAX_PATH);
    ExtractIconExW(L"C:\\WINNT31\\system32\\progman.exe", 0, &big, &sm, 1);
    app = LoadIconA(NULL, IDI_APPLICATION);
    {   SHFILEINFOW a, b; memset(&a, 0, sizeof a); memset(&b, 0, sizeof b);
        SHGetFileInfoW(L"C:\\WINNT31\\system32\\smss.exe", 0, &a, sizeof a, SHGFI_ICON | SHGFI_SMALLICON);
        SHGetFileInfoW(L"C:\\WINNT31\\system32\\progman.exe", 0, &b, sizeof b, SHGFI_ICON | SHGFI_SMALLICON);
        sfi1 = a.hIcon; sfi2 = b.hIcon; }
    for (i = 0; i < 4; i++) {
        il[i] = ImageList_Create(16, 16, fl[i], 4, 4);
        if (il[i]) { ok[i][0] = ImageList_ReplaceIcon(il[i], -1, sm ? sm : app); ok[i][1] = ImageList_ReplaceIcon(il[i], -1, app);
                     ok[i][2] = ImageList_ReplaceIcon(il[i], -1, sfi1); ok[i][3] = ImageList_ReplaceIcon(il[i], -1, sfi2); }
    }
    /* Process Explorer: placeholders by ImageList_Add, then ImageList_ReplaceIcon at an index */
    {   HDC sdc = GetDC(NULL); HDC m = CreateCompatibleDC(sdc); HBITMAP hb = CreateCompatibleBitmap(sdc, 64, 16); HGDIOBJ o; RECT r;
        o = SelectObject(m, hb); SetRect(&r, 0, 0, 64, 16); FillRect(m, &r, (HBRUSH)GetStockObject(GRAY_BRUSH)); SelectObject(m, o);
        DeleteDC(m); ReleaseDC(NULL, sdc);
        for (i = 0; i < 4; i++) {
            il2[i] = ImageList_Create(16, 16, fl[i], 0x100, 0x100);
            if (il2[i]) { ok2[i][0] = ImageList_Add(il2[i], hb, NULL); ok2[i][1] = ImageList_ReplaceIcon(il2[i], 2, sfi2); }
            /* placeholders, then an icon appended */
            il3[i] = ImageList_Create(16, 16, fl[i], 0x100, 0x100);
            if (il3[i]) { ImageList_Add(il3[i], hb, NULL); ImageList_ReplaceIcon(il3[i], -1, sfi2); }
            /* icons appended, then one replaced at its index */
            il4[i] = ImageList_Create(16, 16, fl[i], 0x100, 0x100);
            if (il4[i]) { ImageList_ReplaceIcon(il4[i], -1, app); ImageList_ReplaceIcon(il4[i], -1, app); ImageList_ReplaceIcon(il4[i], -1, app);
                          ImageList_ReplaceIcon(il4[i], 2, sfi2); }
        }
        DeleteObject(hb);
    }
    for (i = 0; i < 2; i++) {
        il5[i] = ImageList_Create(i ? 32 : 16, i ? 32 : 16, ILC_COLOR32 | ILC_MASK, 0x100, 0x100);
        if (il5[i]) { ok5[i][0] = ImageList_ReplaceIcon(il5[i], 0, LoadIconA(NULL, IDI_APPLICATION));   /* NT 3.1: handle 1 */ ok5[i][1] = ImageList_ReplaceIcon(il5[i], 1, sfi2);
                      ok5[i][2] = ImageList_ReplaceIcon(il5[i], 2, app); ok5[i][3] = ImageList_GetImageCount(il5[i]); }
    }
    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = wp; wc.hInstance = h; wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH); wc.lpszClassName = "IMGTEST";
    RegisterClassA(&wc);
    w = CreateWindowA("IMGTEST", sm ? "IMGTEST (small icon made)" : "IMGTEST (no small icon)", WS_OVERLAPPEDWINDOW, 0, 20, 630, 200, NULL, NULL, h, NULL);
    ShowWindow(w, s);
    while (GetMessageA(&msg, NULL, 0, 0)) { TranslateMessage(&msg); DispatchMessageA(&msg); }
    return 0;
}
