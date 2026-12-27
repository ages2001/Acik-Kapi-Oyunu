/*
 * uitest.c - RetroExtender guest probe: classic control drawing, host vs. REXSHIM
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *     UITEST.EXE            (next to REXSHIM.DLL; writes into its own folder)
 *
 * Draws one list of DrawEdge / DrawFrameControl calls twice - through the
 * host's USER32 (where it has the two functions: Windows 95, NT 4.0 and
 * later) and through REXSHIM's own drawing code (REX_TEST_NOUITOOLS=1) - on
 * a known background, and compares the results pixel by pixel:
 *
 *     UITEST.TXT   one line per call: the pixels that differ, the returned
 *                  rectangles when they differ; a total at the end
 *     UIREAL.BMP   what the host drew        (not on hosts without the calls)
 *     UIEMUL.BMP   what REXSHIM drew
 *
 * Run it on NT 4.0 or Windows 95 to check REXSHIM's drawing against the real
 * thing; on NT 3.x it only produces UIEMUL.BMP (to look at).
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef BOOL (WINAPI *P_DRAW)(HDC, LPRECT, UINT, UINT);

#define CELL 36
#define COLS 24
#define MAXC 1400
typedef struct { int fn; UINT a, b; int w, h; } CASE;
static CASE g_c[MAXC]; static int g_nc;

static void add(int fn, UINT a, UINT b, int w, int h)
{ if (g_nc < MAXC) { g_c[g_nc].fn = fn; g_c[g_nc].a = a; g_c[g_nc].b = b; g_c[g_nc].w = w; g_c[g_nc].h = h; g_nc++; } }

static void cases(void)
{
    static const UINT edges[] = { 5, 10, 6, 9, 1, 2, 4, 8 };
    static const UINT efl[] = { 0x0F, 0x100F, 0x080F, 0x400F, 0x800F, 0x03, 0x0C, 0x02, 0x09, 0x280F, 0x480F, 0x880F, 0x180F };
    static const UINT st5[] = { 0, 0x200, 0x100, 0x4000, 0x8000, 0x300 };
    static const UINT stb[] = { 0, 0x400, 0x200, 0x100, 0x500, 0x600, 0x4000, 0x8000, 0x4400, 0x8400 };
    static const int capsz[][2] = { {16, 14}, {18, 18}, {22, 22}, {13, 11}, {26, 24} };
    static const int scrsz[][2] = { {16, 16}, {17, 17}, {13, 13}, {20, 20}, {16, 24} };
    static const int btnsz[][2] = { {13, 13}, {16, 16}, {20, 12}, {26, 26}, {12, 12} };
    static const UINT scr[] = { 0, 1, 2, 3, 5, 8 };
    static const UINT btn[] = { 0, 4, 8, 0x10, 1, 2 };
    static const UINT men[] = { 0, 1, 2, 4 };
    int i, j, k;
    for (i = 0; i < 8; i++) for (j = 0; j < 13; j++) add(0, edges[i], efl[j], 30, 20);
    for (k = 0; k < 5; k++) for (i = 0; i < 5; i++) for (j = 0; j < 6; j++) add(1, 1, (UINT)i | st5[j], capsz[k][0], capsz[k][1]);
    for (k = 0; k < 5; k++) for (i = 0; i < 6; i++) for (j = 0; j < 6; j++) add(1, 3, scr[i] | st5[j], scrsz[k][0], scrsz[k][1]);
    for (k = 0; k < 5; k++) for (i = 0; i < 6; i++) for (j = 0; j < 10; j++) add(1, 4, btn[i] | stb[j], btnsz[k][0], btnsz[k][1]);
    for (k = 0; k < 3; k++) for (i = 0; i < 4; i++) add(1, 2, men[i], k == 0 ? 13 : k == 1 ? 16 : 9, k == 0 ? 13 : k == 1 ? 16 : 9);
    /* every size from small to large: the glyphs are a scaled font in the host */
    for (k = 9; k <= 30; k++) for (i = 0; i < 5; i++) add(1, 1, (UINT)i, k, k);
    for (k = 9; k <= 30; k++) for (i = 0; i < 4; i++) add(1, 3, (UINT)i, k, k);
    for (k = 9; k <= 30; k++) { add(1, 4, 0x400, k, k); add(1, 4, 0x404, k, k); }
    for (k = 7; k <= 26; k++) for (i = 0; i < 4; i++) add(1, 2, men[i], k, k);
    /* state bits that belong to another control type (Firefox passes
     * DFCS_BUTTONPUSH with its caption buttons) */
    for (i = 0; i < 8; i++) { add(1, 1, 0x10 | (UINT)i, 16, 14); add(1, 1, 0x20 | (UINT)i, 16, 14); add(1, 1, 0x80 | (UINT)i, 16, 14); }
    for (i = 0; i < 8; i++) { add(1, 3, 0x10 | (UINT)i, 16, 16); add(1, 3, 0x20 | (UINT)i, 16, 16); add(1, 3, 0x08 | (UINT)i, 16, 16); }
    for (i = 0; i < 8; i++) { add(1, 2, 0x10 | (UINT)i, 13, 13); add(1, 2, 0x08 | (UINT)i, 13, 13); }
    for (i = 0; i < 8; i++) { add(1, 4, 0x20 | (UINT)i, 13, 13); add(1, 4, 0x18 | (UINT)i, 13, 13); add(1, 4, 0x0C | (UINT)i, 13, 13); }
    for (i = 5; i < 8; i++) { add(1, 1, (UINT)i, 16, 14); add(1, 2, (UINT)i, 13, 13); add(1, 3, (UINT)i, 16, 16); }
    add(1, 0, 0, 16, 16); add(1, 5, 0, 16, 16); add(1, 6, 0, 16, 16);
}

static int g_rows, g_w, g_h;

/* draw every case into a new bitmap; rects[i] = the rectangle after the call, rets[i] = its result */
static HBITMAP render(P_DRAW edge, P_DRAW dfc, RECT *rects, BOOL *rets)
{
    HDC sc = GetDC(NULL), m = CreateCompatibleDC(sc);
    HBITMAP bm = CreateCompatibleBitmap(sc, g_w, g_h); HGDIOBJ o; HBRUSH bg = CreateSolidBrush(RGB(0, 128, 128));
    RECT all; int i;
    ReleaseDC(NULL, sc);
    if (!m || !bm) return NULL;
    o = SelectObject(m, bm);
    all.left = all.top = 0; all.right = g_w; all.bottom = g_h;
    FillRect(m, &all, bg); DeleteObject(bg);
    for (i = 0; i < g_nc; i++) {
        RECT r; r.left = (i % COLS) * CELL + 4; r.top = (i / COLS) * CELL + 4;
        r.right = r.left + g_c[i].w; r.bottom = r.top + g_c[i].h;
        rets[i] = g_c[i].fn == 0 ? edge(m, &r, g_c[i].a, g_c[i].b) : dfc(m, &r, g_c[i].a, g_c[i].b);
        rects[i] = r;
    }
    GdiFlush();
    SelectObject(m, o); DeleteDC(m);
    return bm;
}

static BYTE *pixels(HBITMAP bm)
{
    BITMAPINFO bi; HDC sc = GetDC(NULL); BYTE *p = (BYTE *)VirtualAlloc(NULL, (DWORD)g_w * 4 * g_h, MEM_COMMIT, PAGE_READWRITE);
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = g_w; bi.bmiHeader.biHeight = g_h;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    if (p) GetDIBits(sc, bm, 0, (UINT)g_h, p, &bi, DIB_RGB_COLORS);
    ReleaseDC(NULL, sc);
    return p;
}

static void save(const char *path, const BYTE *p)
{
    BITMAPFILEHEADER fh; BITMAPINFOHEADER ih; HANDLE f; DWORD n, row = ((DWORD)g_w * 3 + 3) & ~3UL; int x, y;
    BYTE *line = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, row);
    memset(&fh, 0, sizeof fh); memset(&ih, 0, sizeof ih);
    fh.bfType = 0x4D42; fh.bfOffBits = sizeof fh + sizeof ih; fh.bfSize = fh.bfOffBits + row * (DWORD)g_h;
    ih.biSize = sizeof ih; ih.biWidth = g_w; ih.biHeight = g_h; ih.biPlanes = 1; ih.biBitCount = 24;
    f = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (f == INVALID_HANDLE_VALUE || !line) return;
    WriteFile(f, &fh, sizeof fh, &n, NULL); WriteFile(f, &ih, sizeof ih, &n, NULL);
    for (y = 0; y < g_h; y++) {
        for (x = 0; x < g_w; x++) { line[x * 3] = p[(y * g_w + x) * 4]; line[x * 3 + 1] = p[(y * g_w + x) * 4 + 1]; line[x * 3 + 2] = p[(y * g_w + x) * 4 + 2]; }
        WriteFile(f, line, row, &n, NULL);
    }
    FlushFileBuffers(f); CloseHandle(f);
}

int WINAPI WinMain(HINSTANCE hi, HINSTANCE hp, LPSTR cmd, int show)
{
    char dir[MAX_PATH], path[MAX_PATH], *s; HMODULE shim; FILE *out;
    P_DRAW r_edge, r_dfc, e_edge, e_dfc;
    static RECT rr[MAXC], er[MAXC]; static BOOL rb[MAXC], eb[MAXC];
    HBITMAP bmr = NULL, bme; BYTE *pr = NULL, *pe; int i, total = 0, bad = 0;
    (void)hi; (void)hp; (void)cmd; (void)show;
    GetModuleFileNameA(NULL, dir, sizeof dir);
    s = strrchr(dir, '\\'); if (s) s[1] = 0;
    SetEnvironmentVariableA("REX_TEST_NOUITOOLS", "1");
    sprintf(path, "%sREXSHIM.DLL", dir);
    shim = LoadLibraryA(path);
    sprintf(path, "%sUITEST.TXT", dir);
    out = fopen(path, "w");
    if (!out) return 2;
    if (!shim) { fprintf(out, "REXSHIM.DLL did not load (error %lu)\n", GetLastError()); fclose(out); return 3; }
    e_edge = (P_DRAW)GetProcAddress(shim, "DrawEdge"); e_dfc = (P_DRAW)GetProcAddress(shim, "DrawFrameControl");
    r_edge = (P_DRAW)GetProcAddress(GetModuleHandleA("USER32.DLL"), "DrawEdge");
    r_dfc = (P_DRAW)GetProcAddress(GetModuleHandleA("USER32.DLL"), "DrawFrameControl");
    if (!e_edge || !e_dfc) { fprintf(out, "REXSHIM.DLL lacks the exports\n"); fclose(out); return 4; }
    cases();
    g_rows = (g_nc + COLS - 1) / COLS; g_w = COLS * CELL; g_h = g_rows * CELL;
    { HDC sc = GetDC(NULL); fprintf(out, "host %08lx, screen %d bits, %d cases, button face %06lx highlight %06lx shadow %06lx\n",
        GetVersion(), GetDeviceCaps(sc, BITSPIXEL) * GetDeviceCaps(sc, PLANES), g_nc,
        GetSysColor(COLOR_BTNFACE), GetSysColor(20), GetSysColor(COLOR_BTNSHADOW)); ReleaseDC(NULL, sc); }
    bme = render(e_edge, e_dfc, er, eb);
    pe = bme ? pixels(bme) : NULL;
    if (!pe) { fprintf(out, "cannot draw\n"); fclose(out); return 5; }
    sprintf(path, "%sUIEMUL.BMP", dir); save(path, pe);
    {
        /* the same list once more, each control on a 32-bit DIB section made
         * and selected through REXSHIM (what cairo, Qt and Firefox's theme
         * code do), read from the section's own memory */
        typedef HBITMAP (WINAPI *P_CDS)(HDC, const BITMAPINFO *, UINT, void **, HANDLE, DWORD);
        typedef HGDIOBJ (WINAPI *P_SEL)(HDC, HGDIOBJ);
        typedef BOOL (WINAPI *P_DEL)(HGDIOBJ);
        typedef BOOL (WINAPI *P_FL)(void);
        P_CDS cds = (P_CDS)GetProcAddress(shim, "CreateDIBSection"); P_SEL sel = (P_SEL)GetProcAddress(shim, "SelectObject");
        P_DEL del = (P_DEL)GetProcAddress(shim, "DeleteObject"); P_FL fl = (P_FL)GetProcAddress(shim, "GdiFlush");
        int dbad = 0, dpix = 0, first = -1;
        if (cds && sel && del && fl) {
            for (i = 0; i < g_nc; i++) {
                BITMAPINFO bi; DWORD *bits = NULL; HBITMAP bm; HDC m; HGDIOBJ o; RECT r; int x, y, d = 0, x0 = (i % COLS) * CELL, y0 = (i / COLS) * CELL;
                memset(&bi, 0, sizeof bi);
                bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = CELL; bi.bmiHeader.biHeight = -CELL;
                bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
                m = CreateCompatibleDC(NULL);
                bm = cds(m, &bi, DIB_RGB_COLORS, (void **)&bits, NULL, 0);
                if (!bm || !bits || !m) { fprintf(out, "DIB section: cannot create (case %d)\n", i); break; }
                o = sel(m, bm);
                for (x = 0; x < CELL * CELL; x++) bits[x] = 0x00008080UL;        /* the same background, written by the program */
                r.left = 4; r.top = 4; r.right = 4 + g_c[i].w; r.bottom = 4 + g_c[i].h;
                if (g_c[i].fn == 0) e_edge(m, &r, g_c[i].a, g_c[i].b); else e_dfc(m, &r, g_c[i].a, g_c[i].b);
                fl();
                for (y = 0; y < CELL; y++) for (x = 0; x < CELL; x++) {
                    DWORD a = bits[y * CELL + x] & 0xFFFFFF;
                    DWORD b = *(DWORD *)(pe + ((DWORD)(g_h - 1 - (y0 + y)) * g_w + x0 + x) * 4) & 0xFFFFFF;
                    if (a != b) d++;
                }
                if (d) { dbad++; dpix += d; if (first < 0) first = i; }
                sel(m, o); del(bm); DeleteDC(m);
            }
            fprintf(out, "through a REXSHIM DIB section: %d of %d cases differ from the plain bitmap, %d pixels in all", dbad, g_nc, dpix);
            if (first >= 0) fprintf(out, " (first: case %d)", first);
            fprintf(out, "\n");
        }
    }
    if (r_edge && r_dfc) {
        bmr = render(r_edge, r_dfc, rr, rb);
        pr = bmr ? pixels(bmr) : NULL;
    }
    if (!pr) { fprintf(out, "the host has no DrawEdge / DrawFrameControl: nothing to compare with\n"); fclose(out); return 0; }
    sprintf(path, "%sUIREAL.BMP", dir); save(path, pr);
    for (i = 0; i < g_nc; i++) {
        int x0 = (i % COLS) * CELL, y0 = (i / COLS) * CELL, x, y, d = 0, rd;
        for (y = 0; y < CELL; y++) for (x = 0; x < CELL; x++) {
            /* the DIB is bottom-up */
            DWORD a = *(DWORD *)(pr + ((DWORD)(g_h - 1 - (y0 + y)) * g_w + x0 + x) * 4) & 0xFFFFFF;
            DWORD b = *(DWORD *)(pe + ((DWORD)(g_h - 1 - (y0 + y)) * g_w + x0 + x) * 4) & 0xFFFFFF;
            if (a != b) d++;
        }
        rd = memcmp(&rr[i], &er[i], sizeof(RECT)) != 0 || (rb[i] != 0) != (eb[i] != 0);
        if (d || rd) {
            bad++; total += d;
            fprintf(out, "case %3d %s(%u, 0x%04x) %dx%d: %d pixels differ", i, g_c[i].fn ? "DrawFrameControl" : "DrawEdge",
                    g_c[i].a, g_c[i].b, g_c[i].w, g_c[i].h, d);
            if (rd) fprintf(out, "; host returns %d rect %ld,%ld,%ld,%ld - REXSHIM %d rect %ld,%ld,%ld,%ld",
                    rb[i], rr[i].left - x0, rr[i].top - y0, rr[i].right - x0, rr[i].bottom - y0,
                    eb[i], er[i].left - x0, er[i].top - y0, er[i].right - x0, er[i].bottom - y0);
            fprintf(out, "\n");
        }
    }
    fprintf(out, "%d of %d cases differ, %d pixels in all\n", bad, g_nc, total);
    fflush(out); fclose(out);
    return bad ? 1 : 0;
}
