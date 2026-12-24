/* keyt.c: what GetKeyState / GetKeyboardState say for every key while nothing, or Alt, is held; the key messages */
#include <windows.h>
#include <stdio.h>
static FILE *o;
static void st(const char *t)
{
    int i; BYTE k[256]; fprintf(o, "%s GetKeyState:", t);
    for (i = 0; i < 256; i++) { SHORT s = GetKeyState(i); if (s) fprintf(o, " %02x=%04x", i, (unsigned short)s); }
    memset(k, 0, 256); GetKeyboardState(k); fprintf(o, "\n   GetKeyboardState:");
    for (i = 0; i < 256; i++) if (k[i]) fprintf(o, " %02x=%02x", i, k[i]);
    fprintf(o, "\n   GetAsyncKeyState:");
    for (i = 0; i < 256; i++) { SHORT s = GetAsyncKeyState(i); if (s) fprintf(o, " %02x=%04x", i, (unsigned short)s); }
    fprintf(o, "\n"); fflush(o);
}
static LRESULT CALLBACK wp(HWND w, UINT m, WPARAM a, LPARAM b)
{
    if ((m >= 0x100 && m <= 0x108) || m == WM_SYSCOMMAND || m == WM_SETFOCUS || m == WM_KILLFOCUS) { char t[80]; sprintf(t, "msg %04x w=%x l=%08lx", m, (unsigned)a, (long)b); st(t); }
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcA(w, m, a, b);
}
int WINAPI WinMain(HINSTANCE h, HINSTANCE p, LPSTR c, int s)
{
    WNDCLASSA k; MSG m; HWND w; memset(&k, 0, sizeof k); o = fopen("D:\\KEYT.TXT", "w"); if (!o) return 1;
    k.lpfnWndProc = wp; k.hInstance = h; k.lpszClassName = "keyt"; k.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); RegisterClassA(&k);
    w = CreateWindowA("keyt", "KEYT", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 50, 50, 400, 200, 0, 0, h, 0);
    st("start");
    while (GetMessageA(&m, 0, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageA(&m); }
    fclose(o); return 0;
}
