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
static BOOL CALLBACK group(HMODULE m, LPCSTR t, LPSTR n, LONG l) { *(LPSTR *)l = n; (void)m; (void)t; return FALSE; }
/* the way of programs that read the icon out of the file themselves (Total Commander) */
static void by_hand(const char *f, int size)
{
    HMODULE m = LoadLibraryExA(f, NULL, LOAD_LIBRARY_AS_DATAFILE); LPSTR n = NULL; HRSRC r; int id; BYTE *b; char w[60];
    if (!m) { fprintf(o, "LoadLibraryEx: error %lu\n", GetLastError()); return; }
    EnumResourceNamesA(m, (LPCSTR)RT_GROUP_ICON, (ENUMRESNAMEPROC)group, (LONG)&n);
    r = FindResourceA(m, n, (LPCSTR)RT_GROUP_ICON); b = r ? (BYTE *)LockResource(LoadResource(m, r)) : NULL;
    if (!b) { fprintf(o, "no group (%p): error %lu\n", (void *)n, GetLastError()); FreeLibrary(m); return; }
    id = LookupIconIdFromDirectoryEx(b, TRUE, size, size, LR_DEFAULTCOLOR); fprintf(o, "group %p: %d pictures, for %d points number %d\n", (void *)n, *(WORD *)(b + 4), size, id);
    r = FindResourceA(m, MAKEINTRESOURCEA(id), (LPCSTR)RT_ICON); b = r ? (BYTE *)LockResource(LoadResource(m, r)) : NULL;
    if (b) { fprintf(o, "size %lu: %lu, %ld x %ld, %d bits\n", SizeofResource(m, r), *(DWORD *)b, *(LONG *)(b + 4), *(LONG *)(b + 8), *(WORD *)(b + 14)); sprintf(w, "CreateIconFromResourceEx %d", size); icon(w, CreateIconFromResourceEx(b, SizeofResource(m, r), TRUE, 0x30000, size, size, LR_DEFAULTCOLOR)); }
    FreeLibrary(m);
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
    by_hand(av[1], 16); by_hand(av[1], 32);
    { HICON l = NULL, k = NULL, s0; UINT n = ExtractIconExA(av[1], 0, &l, &k, 1); s0 = k; fprintf(o, "ExtractIconEx %u\n", n); icon("its large one", l); icon("its small one", k);
      if (l) {       /* what image lists of 16 points make of the large one: put in, then drawn on red */
          static const UINT fl[] = { 0, 4, 8, 16, 24, 32, 0xFE }; int q, w; HDC sc = GetDC(NULL), dc = CreateCompatibleDC(sc); HBITMAP bm = CreateCompatibleBitmap(sc, 32, 32); SelectObject(dc, bm);
          for (q = 0; q < 14; q++) for (w = 0; w < 2; w++) {
              HIMAGELIST i = ImageList_Create(16, 16, fl[q % 7] | (q >= 7 ? ILC_MASK : 0), 1, 1); int k, x; RECT r; HBRUSH b = CreateSolidBrush(RGB(255, 0, 0));
              SetRect(&r, 0, 0, 32, 32); FillRect(dc, &r, b); DeleteObject(b); k = ImageList_ReplaceIcon(i, -1, w && s0 ? s0 : l); ImageList_Draw(i, 0, dc, 0, 0, ILD_TRANSPARENT);
              fprintf(o, "list %02X%s, %s icon: %d ", fl[q % 7], q >= 7 ? " with mask" : "          ", w ? "small" : "large", k); for (x = 0; x < 16; x += 2) fprintf(o, " %06lX", GetPixel(dc, x, 9)); fprintf(o, "\n"); fflush(o); ImageList_Destroy(i);
          } } }
    fclose(o); return 0;
}
