/* kq.c - are keys kept while a program is busy, and what do they say?  KQ busy|sleep [click] : 25 s, then counts (test tool of the games worker) */
#include <windows.h>
#include <string.h>
static LRESULT CALLBACK W(HWND w, UINT m, WPARAM a, LPARAM b) { if (m == WM_DESTROY) PostQuitMessage(0); return DefWindowProcA(w, m, a, b); }
int WINAPI WinMain(HINSTANCE h, HINSTANCE p, LPSTR c, int s)
{
    WNDCLASSA k; MSG m; HWND w; DWORD t, n; int rp = 0, dn = 0, up = 0, ch = 0; char b[600], txt[128], lp[200]; volatile int z = 0; HANDLE f;
    memset(&k, 0, sizeof k); k.lpfnWndProc = W; k.hInstance = h; k.lpszClassName = "KQT"; k.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); RegisterClassA(&k);
    w = CreateWindowA("KQT", "KQ", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40, 300, 200, 0, 0, h, 0); SetFocus(w);
    if (strstr(c, "click")) while (GetMessageA(&m, 0, 0, 0)) { TranslateMessage(&m); DispatchMessageA(&m); if (m.message == WM_LBUTTONUP) break; }
    t = GetTickCount(); while (GetTickCount() - t < 1000) if (PeekMessageA(&m, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageA(&m); }
    SetWindowTextA(w, "busy"); t = GetTickCount();
    if (strstr(c, "sleep")) Sleep(25000); else if (!strstr(c, "now")) while (GetTickCount() - t < 25000) z++;
    SetWindowTextA(w, "counting"); t = GetTickCount(); txt[0] = lp[0] = 0;
    while (GetTickCount() - t < (strstr(c, "now") ? 25000UL : 4000UL)) if (PeekMessageA(&m, 0, 0, 0, PM_REMOVE)) {
        if (m.message == WM_KEYDOWN) { dn++; if (m.lParam & 0x40000000L) rp++; if (dn < 6) wsprintfA(lp + lstrlenA(lp), "%08lX ", (long)m.lParam); }
        if (m.message == WM_KEYUP) { up++; if (up < 6) wsprintfA(lp + lstrlenA(lp), "^%08lX ", (long)m.lParam); }
        if (m.message == WM_CHAR && ch < 120) { txt[ch++] = (char)m.wParam; txt[ch] = 0; }
        TranslateMessage(&m); DispatchMessageA(&m);
    }
    wsprintfA(b, "%s: down %d (repeats %d) up %d chars %d \"%s\" %s\r\n", c, dn, rp, up, ch, txt, lp);
    f = CreateFileA("D:\\KQ.TXT", GENERIC_WRITE, 0, 0, OPEN_ALWAYS, 0, 0); SetFilePointer(f, 0, 0, FILE_END); WriteFile(f, b, lstrlenA(b), &n, 0); CloseHandle(f);
    MessageBoxA(0, b, "KQ", 0); return 0;
}
