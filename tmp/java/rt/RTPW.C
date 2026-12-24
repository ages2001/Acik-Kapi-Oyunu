/* RTPW: a RichEdit password field.  by ages2001 */
#include <windows.h>
#include <stdio.h>
static LRESULT CALLBACK wp(HWND w, UINT m, WPARAM a, LPARAM b) { if (m == WM_DESTROY) PostQuitMessage(0); return DefWindowProc(w, m, a, b); }
int WINAPI WinMain(HINSTANCE hi, HINSTANCE p, LPSTR cl, int n)
{
    WNDCLASS c; HWND w, e[6]; MSG m; int i; HMODULE r = LoadLibrary("riched20.dll"); char t[300];
    static const DWORD st[6] = { 0, 0, 0x20 /* ES_PASSWORD */, 0x20, 0, 0 }; HFONT f = CreateFont(-13, 0, 0, 0, 400, 0, 0, 0, 0, 0, 0, 0, 0, "Arial");
    memset(&c, 0, sizeof c); c.lpfnWndProc = wp; c.hInstance = hi; c.lpszClassName = "RTPW"; c.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1); c.hCursor = LoadCursor(0, IDC_ARROW); RegisterClass(&c);
    w = CreateWindow("RTPW", "RichEdit password", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 10, 10, 420, 320, 0, 0, hi, 0);
    for (i = 0; i < 6; i++) {
        e[i] = CreateWindowEx(0, "RichEdit20W", i < 5 ? "secret" : "", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL | st[i], 20, 10 + i * 40, 250, 26, w, (HMENU)(i + 1), hi, 0);
        if (!e[i]) { sprintf(t, "no window %d: %lu (dll %p)", i, GetLastError(), r); MessageBox(0, t, "RTPW", 0); return 1; }
        SendMessage(e[i], WM_SETFONT, (WPARAM)f, 1);
    }
    SendMessage(e[1], EM_SETPASSWORDCHAR, '*', 0); SendMessage(e[3], EM_SETPASSWORDCHAR, '#', 0); SendMessage(e[4], EM_SETPASSWORDCHAR, 0x25CF, 0);
    SendMessage(e[5], EM_SETPASSWORDCHAR, '*', 0); SetWindowText(e[5], "later");
    { FILE *o = fopen("RTPW.TXT", "w"); if (o) { for (i = 0; i < 6; i++) { GetWindowText(e[i], t, 99); fprintf(o, "%d: char %lX text \"%s\"\n", i, (long)SendMessage(e[i], EM_GETPASSWORDCHAR, 0, 0), t); } fclose(o); } }
    while (GetMessage(&m, 0, 0, 0)) { TranslateMessage(&m); DispatchMessage(&m); }
    return 0;
}
