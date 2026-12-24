/* wt.c TITLE : the windows below the one with this title: class, place, style, text; of edit fields the first character shown and the selection */
#include <windows.h>
#include <stdio.h>
#include <string.h>
static void show(HWND w, int d)
{
    char c[80], t[120]; RECT r; HWND k; DWORD s; c[0] = t[0] = 0; GetClassNameA(w, c, 80); GetWindowRect(w, &r); SendMessageA(w, WM_GETTEXT, 119, (LPARAM)t); s = GetWindowLongA(w, GWL_STYLE);
    printf("%*s%p %s %ld,%ld %ldx%ld style %08lX%s \"%s\"", d * 2, "", w, c, r.left, r.top, r.right - r.left, r.bottom - r.top, s, IsWindowVisible(w) ? "" : " hidden", t);
    if (!lstrcmpiA(c, "edit")) printf(" first %ld sel %08lX", SendMessageA(w, 0xCE, 0, 0), SendMessageA(w, EM_GETSEL, 0, 0));
    printf("\n"); for (k = GetWindow(w, GW_CHILD); k; k = GetWindow(k, GW_HWNDNEXT)) show(k, d + 1);
}
int main(int c, char **v) { HWND w = FindWindowA(NULL, c > 1 ? v[1] : ""); if (!w) { printf("no such window\n"); return 1; } show(w, 0); return 0; }
