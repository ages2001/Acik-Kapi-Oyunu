/*
 * ilgrow.c - guest probe: do image lists grow?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   ILGROW LOG
 *
 * Lists of COMCTL32 made with room for 0, 1 and 4 pictures, of every depth, with
 * and without a mask, get 3 pictures out of a 24-bit section or a bitmap of the
 * display by ImageList_AddMasked, ImageList_Add and an icon.  "count 3" is
 * right.  A second number is the count after a second time (6).
 */
#include <windows.h>
#include <stdio.h>
typedef void *IL;
static IL (WINAPI *mk)(int, int, UINT, int, int); static int (WINAPI *am)(IL, HBITMAP, COLORREF); static int (WINAPI *ad)(IL, HBITMAP, HBITMAP); static int (WINAPI *cn)(IL); static BOOL (WINAPI *de)(IL); static int (WINAPI *ri)(IL, int, HICON);
static HBITMAP pic(int sect)
{
    HDC s = GetDC(NULL), d = CreateCompatibleDC(s); BITMAPINFO b; void *p; HBITMAP h; HGDIOBJ o; RECT r; HBRUSH k;
    memset(&b, 0, sizeof b); b.bmiHeader.biSize = 40; b.bmiHeader.biWidth = 48; b.bmiHeader.biHeight = 16; b.bmiHeader.biPlanes = 1; b.bmiHeader.biBitCount = 24;
    h = sect ? CreateDIBSection(s, &b, DIB_RGB_COLORS, &p, NULL, 0) : CreateCompatibleBitmap(s, 48, 16);
    if (h) { o = SelectObject(d, h); SetRect(&r, 0, 0, 48, 16); k = CreateSolidBrush(RGB(255, 0, 255)); FillRect(d, &r, k); DeleteObject(k); SetRect(&r, 4, 4, 40, 12); FillRect(d, &r, GetStockObject(BLACK_BRUSH)); SelectObject(d, o); }
    DeleteDC(d); ReleaseDC(NULL, s);
    return h;
}
int main(int argc, char **argv)
{
    static const UINT dep[] = { 0, 4, 8, 16, 24, 32, 0xFE }; static const int ini[] = { 0, 1, 4 }; static const char *const way[] = { "AddMasked section", "AddMasked display", "Add section", "3 icons" };
    FILE *f = argc > 1 ? fopen(argv[1], "w") : stdout; HMODULE m = LoadLibraryA(argc > 2 ? argv[2] : "COMCTL32.DLL"); int d, i, k, w, bad = 0; char n[MAX_PATH] = "?";
    if (!f) f = stdout;
    if (!m) { fprintf(f, "no COMCTL32, error %lu\n", GetLastError()); return 1; }
    GetModuleFileNameA(m, n, MAX_PATH); fprintf(f, "%s, Windows %lu.%lu\n", n, GetVersion() & 255, (GetVersion() >> 8) & 255);
    mk = (void *)GetProcAddress(m, "ImageList_Create"); am = (void *)GetProcAddress(m, "ImageList_AddMasked"); ad = (void *)GetProcAddress(m, "ImageList_Add"); cn = (void *)GetProcAddress(m, "ImageList_GetImageCount"); de = (void *)GetProcAddress(m, "ImageList_Destroy"); ri = (void *)GetProcAddress(m, "ImageList_ReplaceIcon");
    if (!mk || !am || !ad || !cn || !de || !ri) { fprintf(f, "functions missing\n"); return 1; }
    for (w = 0; w < 4; w++) for (k = 1; k >= 0; k--) for (d = 0; d < 7; d++) {
        if (!k && w < 2) continue;
        fprintf(f, "%-18s depth %3u %-8s", way[w], dep[d], k ? "mask" : "no mask");
        for (i = 0; i < 3; i++) {
            IL l = mk(16, 16, dep[d] | k, ini[i], 3); int a = 0, c = 0, t, j; DWORD e = 0;
            if (!l) { fprintf(f, "  room %d: NO LIST (%lu)", ini[i], GetLastError()); bad++; continue; }
            for (t = 0; t < 2; t++) {
                HBITMAP b = pic(w != 1); SetLastError(0);
                if (w < 2) am(l, b, RGB(255, 0, 255)); else if (w == 2) ad(l, b, NULL); else for (j = 0; j < 3; j++) ri(l, -1, LoadIcon(NULL, IDI_APPLICATION));
                if (!t) e = GetLastError();
                DeleteObject(b); if (!t) a = cn(l); else c = cn(l);
            }
            fprintf(f, "  room %d: %d,%d", ini[i], a, c); if (a != 3 || c != 6) { bad++; fprintf(f, " WRONG(%lu)", e); }
            de(l);
        }
        fprintf(f, "\n");
    }
    fprintf(f, "%d wrong\n", bad); if (f != stdout) fclose(f);
    return bad;
}
