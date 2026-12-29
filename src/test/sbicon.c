/* sbicon.c - the icons in the parts of every status bar on the screen: size, depth, and the picture and the mask in letters.
 * SBICON OUT.TXT; by the Retro Driver Consortium (initial development: ages2001) */
#include <windows.h>
#include <stdio.h>
static FILE *o; static HICON seen[64]; static int ns;
static void bits(const char *n, HBITMAP b)
{
    BITMAP m; HDC dc; HGDIOBJ s; int x, y;
    if (!b || !GetObjectA(b, sizeof m, &m)) { fprintf(o, "  %s: none\n", n); return; }
    fprintf(o, "  %s: %ld x %ld, %d bits\n", n, m.bmWidth, m.bmHeight, m.bmBitsPixel); dc = CreateCompatibleDC(NULL); s = SelectObject(dc, b);
    for (y = 0; y < m.bmHeight && y < 32; y += 2) { fprintf(o, "    "); for (x = 0; x < m.bmWidth && x < 32; x += 2) { COLORREF c = GetPixel(dc, x, y); fprintf(o, "%02X%02X%02X ", GetRValue(c), GetGValue(c), GetBValue(c)); } fprintf(o, "\n"); }
    SelectObject(dc, s); DeleteDC(dc);
}
static BOOL CALLBACK kid(HWND h, LPARAM l)
{
    char c[40]; int i, k; (void)l;
    if (!GetClassNameA(h, c, sizeof c) || lstrcmpiA(c, "msctls_statusbar32")) return TRUE;
    for (i = 0; i < 12; i++) {
        HICON n = (HICON)SendMessageA(h, WM_USER + 20, i, 0); ICONINFO f;
        if (!n) continue;
        for (k = 0; k < ns && seen[k] != n; k++) ;
        fprintf(o, "%p part %d icon %p%s\n", (void *)h, i, (void *)n, k < ns ? " (above)" : "");
        if (k < ns || ns == 64) continue;
        seen[ns++] = n;
        if (GetIconInfo(n, &f)) { bits("colour", f.hbmColor); bits("mask", f.hbmMask); } else fprintf(o, "  GetIconInfo: error %lu\n", GetLastError());
        fflush(o);
    }
    return TRUE;
}
static BOOL CALLBACK top(HWND h, LPARAM l) { EnumChildWindows(h, kid, l); return TRUE; }
int main(int ac, char **av) { o = fopen(ac > 1 ? av[1] : "C:\\SBICON.TXT", "w"); if (!o) return 99; EnumWindows(top, 0); fprintf(o, "%d icons\n", ns); fclose(o); return 0; }
