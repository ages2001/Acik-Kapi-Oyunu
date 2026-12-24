/* kl.c: keyboard layouts as GTK 3 uses them, one more is loaded, a handle that is none; then keys */
#include <windows.h>
#include <stdio.h>
static FILE *o;
static LRESULT CALLBACK wp(HWND w, UINT m, WPARAM a, LPARAM b)
{
    if (m == WM_KEYDOWN || m == WM_CHAR || m == WM_LBUTTONDOWN) { fprintf(o, "msg %x w=%x\n", m, (unsigned)a); fflush(o); }
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcA(w, m, a, b);
}
static void name(const char *t) { char n[20]; n[0] = 0; GetKeyboardLayoutNameA(n); fprintf(o, "%s: name %s, handle %p\n", t, n, GetKeyboardLayout(0)); fflush(o); }
int WINAPI WinMain(HINSTANCE h, HINSTANCE p, LPSTR c, int s)
{
    WNDCLASSA k; MSG m; HKL l[16], was, t; int i, n;
    o = fopen("D:\\KL.TXT", "w"); if (!o) return 1;
    name("start"); was = GetKeyboardLayout(0); n = GetKeyboardLayoutList(16, l); fprintf(o, "%d layouts\n", n);
    for (i = 0; i < n; i++) { SetLastError(0); t = ActivateKeyboardLayout(l[i], 0); fprintf(o, "activate %p: %p err %lu\n", l[i], t, GetLastError()); name("  "); }
    SetLastError(0); t = ActivateKeyboardLayout((HKL)0x04070407, 0); fprintf(o, "one that is not loaded: %p err %lu\n", t, GetLastError()); name("  ");
    SetLastError(0); t = LoadKeyboardLayoutA("0000041F", 0); fprintf(o, "load Turkish: %p err %lu\n", t, GetLastError()); name("  ");
    if (t) { HKL r = ActivateKeyboardLayout(t, 0); fprintf(o, "activate it: %p err %lu\n", r, GetLastError()); name("  "); r = ActivateKeyboardLayout(was, 0); fprintf(o, "and back: %p err %lu\n", r, GetLastError()); name("  "); }
    memset(&k, 0, sizeof k); k.lpfnWndProc = wp; k.hInstance = h; k.lpszClassName = "kl"; k.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); RegisterClassA(&k);
    CreateWindowA("kl", "KL", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 50, 50, 300, 200, 0, 0, h, 0);
    while (GetMessageA(&m, 0, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageA(&m); }
    fprintf(o, "end\n"); fclose(o); return 0;
}
