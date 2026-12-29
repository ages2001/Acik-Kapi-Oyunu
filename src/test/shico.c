/* shico.c - the icons SHGetFileInfo gives for a file (large, small, small by the system image list): size, depth, picture and mask in
 * letters.  SHICO FILE OUT.TXT; by the Retro Driver Consortium (initial development: ages2001) */
#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>
#include <stdio.h>
static FILE *o;
static void bits(const char *n, HBITMAP b)
{
    BITMAP m; HDC dc; HGDIOBJ s; int x, y;
    if (!b || !GetObjectA(b, sizeof m, &m)) { fprintf(o, "  %s: none\n", n); return; }
    fprintf(o, "  %s: %ld x %ld, %d bits\n", n, m.bmWidth, m.bmHeight, m.bmBitsPixel); dc = CreateCompatibleDC(NULL); s = SelectObject(dc, b);
    for (y = 0; y < m.bmHeight && y < 32; y += 2) { fprintf(o, "    "); for (x = 0; x < m.bmWidth && x < 32; x += 2) { COLORREF c = GetPixel(dc, x, y); fprintf(o, "%02X%02X%02X ", GetRValue(c), GetGValue(c), GetBValue(c)); } fprintf(o, "\n"); }
    SelectObject(dc, s); DeleteDC(dc);
}
static void icon(const char *n, HICON h)
{
    ICONINFO f;
    fprintf(o, "%s: %p\n", n, (void *)h);
    if (h && GetIconInfo(h, &f)) { bits("colour", f.hbmColor); bits("mask", f.hbmMask); }
    fflush(o);
}
int main(int ac, char **av)
{
    static const UINT how[4] = { 0x100, 0x101, 0x111, 0x4001 }; static const char *const n[4] = { "large", "small", "small, by its name only", "system image list" }; SHFILEINFOA s; int i; DWORD r; WORD ix = 0;
    if (ac < 3 || (o = fopen(av[2], "w")) == NULL) return 99;
    for (i = 0; i < 4; i++) {
        memset(&s, 0, sizeof s); r = SHGetFileInfoA(av[1], 0x80, &s, sizeof s, how[i] | 0x1000); fprintf(o, "location '%s' %d\n", s.szDisplayName, s.iIcon);
        memset(&s, 0, sizeof s); r = SHGetFileInfoA(av[1], 0x80, &s, sizeof s, how[i]); fprintf(o, "answer %08lx, number %d\n", r, s.iIcon);
        icon(n[i], i == 3 ? ImageList_GetIcon((HIMAGELIST)r, s.iIcon, 0) : s.hIcon);
    }
    icon("ExtractAssociatedIcon", ExtractAssociatedIconA(GetModuleHandleA(NULL), av[1], &ix));
    fclose(o); return 0;
}
