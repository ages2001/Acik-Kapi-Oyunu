#include <windows.h>
#include <stdio.h>
static WNDPROC g_old; static HFONT g_f; static FILE *o; static LRESULT g_in;
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l)
{
    LRESULT r = CallWindowProc(g_old, h, m, w, l);
    if (m == WM_CREATE) { SendMessage(h, WM_SETFONT, (WPARAM)g_f, 0); g_in = SendMessage(h, WM_GETFONT, 0, 0); }
    return r;
}
static void one(const char *what, HFONT f, DWORD st, const char *base)
{
    WNDCLASS c; HWND p, h; LRESULT a; char n[40]; static int k;
    GetClassInfo(NULL, base, &c); g_old = (WNDPROC)c.lpfnWndProc; c.lpfnWndProc = wp; c.hInstance = GetModuleHandle(NULL); sprintf(n, "My%d", ++k); c.lpszClassName = n; RegisterClass(&c);
    g_f = f; g_in = 0;
    p = CreateWindow("STATIC", "", WS_OVERLAPPEDWINDOW, 0, 0, 300, 200, NULL, NULL, c.hInstance, NULL);
    h = CreateWindow(n, "", WS_CHILD | WS_VISIBLE | st, 5, 5, 100, 100, p, (HMENU)5, c.hInstance, NULL);
    a = SendMessage(h, WM_GETFONT, 0, 0);
    fprintf(o, "%s %s style %lx: font %lx; in WM_CREATE %lx; after %lx", base, what, st, (DWORD)f, g_in, a);
    SendMessage(h, WM_SETFONT, (WPARAM)f, 0); fprintf(o, "; set again %lx\n", SendMessage(h, WM_GETFONT, 0, 0));
    DestroyWindow(p);
}
int main(void)
{
    HFONT f = CreateFont(-11, 0, 0, 0, 400, 0, 0, 0, 1, 0, 0, 0, 34, "MS Sans Serif");
    o = fopen("SF.TXT", "w");
    one("made", f, 0x352 & ~3 | 2, "ComboBox"); one("made", f, 0x202, "ComboBox"); one("made", f, 3, "ComboBox"); one("made", f, 2, "ComboBox"); one("stock", GetStockObject(ANSI_VAR_FONT), 2, "ComboBox");
    one("made", f, 0, "Edit"); one("made", f, 0, "ListBox"); one("made", f, 0, "Button");
    fclose(o); return 0;
}
