/* txtest.c - RetroExtender guest probe: DrawText format bits, host vs. REXSHIM
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *     TXTEST.EXE            (next to REXSHIM.DLL; writes into its own folder)
 *
 * Draws a matrix of texts x rectangles x DrawText formats twice: through the
 * host's USER32 and through REXSHIM's own text layout (REX_TEST_NOUITOOLS=1,
 * the code hosts older than Windows 95 / NT 4.0 get), and compares pixels,
 * return values, calculated rectangles and modified strings.
 *
 *     TXTEST.TXT   the differences, one line per case
 *     TXDIFF.BMP   the first differing cases side by side (host | REXSHIM)
 *
 * Run it on NT 4.0 or Windows 95 to check REXSHIM's layout against the real
 * one; on NT 3.1 / 3.5 the host column shows what the system does with the
 * newer bits (it fails or ignores them).
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

#define CW 208
#define CH 62
#define MAXSHOW 96

typedef int (WINAPI *P_DTW)(HDC, LPWSTR, int, LPRECT, UINT);
typedef int (WINAPI *P_DTA)(HDC, LPSTR, int, LPRECT, UINT);
typedef int (WINAPI *P_DTX)(HDC, LPWSTR, int, LPRECT, UINT, LPVOID);

static const WCHAR *const g_text[] = {
    L"Sample label",
    L"A label that is far too long for its rectangle",
    L"C:\\Program Files\\Some Folder\\Another One\\readme.txt",
    L"&File and &Edit && more words here",
    L"First line\nSecond line that is rather long and wraps around\r\nThird",
    L"Word1 Word2 Word3 Word4 Word5 Word6 Word7 Word8 Word9",
    L"Averyveryverylongwordwithoutanyblanksinsideit and more",
    L"Trailing newline\n",
    L"",
    L"no/slash here but a long text anyway, really",
    L"Tab\there\tand a long tail of text after the tabs",
};
#define NTEXT ((int)(sizeof g_text / sizeof g_text[0]))
static const SIZE g_size[] = { { 120, 16 }, { 60, 16 }, { 200, 16 }, { 120, 40 }, { 80, 50 }, { 30, 16 }, { 120, 26 }, { 150, 30 }, { 44, 54 } };
#define NSIZE ((int)(sizeof g_size / sizeof g_size[0]))

#define SL DT_SINGLELINE
#define WB DT_WORDBREAK
#define ED 0x2000U
#define PE 0x4000U
#define EE 0x8000U
#define MS 0x10000U
#define WE 0x40000U
#define HP 0x100000U
#define PO 0x200000U
static const UINT g_fmt[] = {
    SL, SL | EE, SL | PE, SL | WE, SL | EE | PE, SL | EE | DT_NOPREFIX, SL | EE | DT_VCENTER, SL | EE | DT_CENTER,
    SL | EE | DT_RIGHT, SL | EE | MS, SL | PE | MS, SL | WE | MS, SL | HP, SL | PO, SL | PO | DT_CENTER | DT_VCENTER,
    SL | PO | DT_RIGHT | DT_BOTTOM, SL | EE | DT_CALCRECT, SL | EE | DT_CALCRECT | MS, SL | PE | DT_CALCRECT,
    SL | EE | DT_EXPANDTABS, SL | EE | DT_NOCLIP, SL | EE | HP, 0x4a824, 0x8024, SL | ED,
    0, EE, PE, WE, ED, WB, WB | EE, WB | ED, WB | ED | EE, WB | WE, WB | PE, WB | ED | WE,
    WB | ED | WE | EE | DT_CENTER | DT_NOPREFIX, WB | DT_CALCRECT | EE, WB | DT_CALCRECT | ED | EE, WB | MS | EE,
    WB | ED | MS | EE, MS | EE, WB | HP, WB | PO, WB | DT_NOCLIP | EE, WB | DT_RIGHT | EE, WB | DT_CENTER | ED | EE,
    WB | EE | DT_EXPANDTABS, WB | EE | DT_EXTERNALLEADING, EE | DT_CALCRECT, WB | ED | DT_CALCRECT, ED | EE | DT_CENTER,
    WB | ED | EE | DT_RIGHT, WB | ED | PE, WB | ED | EE | DT_NOCLIP, WB | ED | DT_CENTER | DT_NOCLIP | DT_NOPREFIX, WB | PE | EE,
    WB | ED | DT_CENTER | DT_NOCLIP | DT_NOPREFIX | DT_CALCRECT, WB | DT_NOCLIP | WE, WB | DT_CALCRECT | WE,
    WB | DT_RIGHT | EE | MS, WB | DT_CENTER | EE, WB | DT_CENTER | EE | MS, WB | DT_CENTER, WB | DT_RIGHT | DT_CALCRECT | EE,
};
#define NFMT ((int)(sizeof g_fmt / sizeof g_fmt[0]))

static HDC g_dc[2]; static HBITMAP g_bm[2]; static BYTE *g_px[2];
static BITMAPINFO g_bi;

static void clear(int k)
{
    RECT r; SetRect(&r, 0, 0, CW, CH); FillRect(g_dc[k], &r, (HBRUSH)GetStockObject(WHITE_BRUSH));
}
static void grab(int k)
{
    GdiFlush(); GetDIBits(g_dc[k], g_bm[k], 0, CH, g_px[k], &g_bi, DIB_RGB_COLORS);
}
static int differ(void)
{
    int i, n = 0;
    for (i = 0; i < CW * CH; i++)
        if (g_px[0][i * 4] != g_px[1][i * 4] || g_px[0][i * 4 + 1] != g_px[1][i * 4 + 1] || g_px[0][i * 4 + 2] != g_px[1][i * 4 + 2]) n++;
    return n;
}
static void flags(char *o, UINT f)
{
    static const struct { UINT b; const char *n; } t[] = {
        { DT_SINGLELINE, "SINGLELINE" }, { DT_WORDBREAK, "WORDBREAK" }, { DT_CENTER, "CENTER" }, { DT_RIGHT, "RIGHT" },
        { DT_VCENTER, "VCENTER" }, { DT_BOTTOM, "BOTTOM" }, { DT_EXPANDTABS, "EXPANDTABS" }, { DT_NOCLIP, "NOCLIP" },
        { DT_EXTERNALLEADING, "EXTLEADING" }, { DT_CALCRECT, "CALCRECT" }, { DT_NOPREFIX, "NOPREFIX" },
        { ED, "EDITCONTROL" }, { PE, "PATH_ELLIPSIS" }, { EE, "END_ELLIPSIS" }, { MS, "MODIFYSTRING" },
        { WE, "WORD_ELLIPSIS" }, { HP, "HIDEPREFIX" }, { PO, "PREFIXONLY" },
    };
    int i; o[0] = 0;
    for (i = 0; i < (int)(sizeof t / sizeof t[0]); i++) if (f & t[i].b) { if (o[0]) strcat(o, "|"); strcat(o, t[i].n); }
    if (!o[0]) strcpy(o, "0");
}
static void ascii(char *o, const WCHAR *s)
{
    int i = 0;
    for (; *s && i < 120; s++) {
        if (*s == L'\n') { o[i++] = '\\'; o[i++] = 'n'; } else if (*s == L'\r') { o[i++] = '\\'; o[i++] = 'r'; }
        else if (*s == L'\t') { o[i++] = '\\'; o[i++] = 't'; } else o[i++] = (char)*s;
    }
    o[i] = 0;
}

int WINAPI WinMain(HINSTANCE hi, HINSTANCE hp, LPSTR cl, int sh)
{
    char dir[MAX_PATH], path[MAX_PATH], *p; FILE *out; HMODULE shim, u32; HDC sc;
    P_DTW rw, ew; P_DTA ra, ea; P_DTX rx, ex;
    int t, z, f, k, total = 0, bad = 0, shown = 0, pass; BYTE *sheet; HFONT font;
    (void)hi; (void)hp; (void)cl; (void)sh;
    GetModuleFileNameA(NULL, dir, sizeof dir); p = strrchr(dir, '\\'); if (p) p[1] = 0;
    SetEnvironmentVariableA("REX_TEST_NOUITOOLS", "1");
    sprintf(path, "%sREXSHIM.DLL", dir); shim = LoadLibraryA(path);
    sprintf(path, "%sTXTEST.TXT", dir); out = fopen(path, "w"); if (!out) return 2;
    if (!shim) { fprintf(out, "REXSHIM.DLL did not load (error %lu)\n", GetLastError()); fclose(out); return 3; }
    u32 = GetModuleHandleA("USER32.DLL");
    rw = (P_DTW)GetProcAddress(u32, "DrawTextW"); ra = (P_DTA)GetProcAddress(u32, "DrawTextA");
    rx = (P_DTX)GetProcAddress(u32, "DrawTextExW");
    ew = (P_DTW)GetProcAddress(shim, "DrawTextW"); ea = (P_DTA)GetProcAddress(shim, "DrawTextA");
    ex = (P_DTX)GetProcAddress(shim, "DrawTextExW");
    if (!ew || !ea || !ex) { fprintf(out, "REXSHIM.DLL lacks the exports\n"); fclose(out); return 4; }
    fprintf(out, "GetVersion=%08lx  host DrawTextExW %s\n", GetVersion(), rx ? "present" : "absent");

    memset(&g_bi, 0, sizeof g_bi); g_bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); g_bi.bmiHeader.biWidth = CW;
    g_bi.bmiHeader.biHeight = -CH; g_bi.bmiHeader.biPlanes = 1; g_bi.bmiHeader.biBitCount = 32;
    sc = GetDC(NULL); font = (HFONT)GetStockObject(ANSI_VAR_FONT);
    for (k = 0; k < 2; k++) {
        g_dc[k] = CreateCompatibleDC(sc); g_bm[k] = CreateCompatibleBitmap(sc, CW, CH);
        SelectObject(g_dc[k], g_bm[k]); SelectObject(g_dc[k], font);
        g_px[k] = (BYTE *)malloc(CW * CH * 4);
    }
    ReleaseDC(NULL, sc);
    sheet = (BYTE *)calloc(1, (size_t)(CW * 2 + 2) * (CH + 2) * MAXSHOW * 4);

    /* pass 0: DrawTextW, 1: DrawTextA, 2: DrawTextExW (no margins; uiLengthDrawn is compared too) */
    for (pass = (cl && cl[0] == 'x') ? 2 : (cl && cl[0] == 'a') ? 1 : 0; pass < 3; pass++)
    for (f = 0; f < NFMT; f++) for (t = 0; t < NTEXT; t++) for (z = 0; z < NSIZE; z++) {
        WCHAR w[2][160]; char a[2][320]; RECT r[2]; int ret[2], same;
        struct { UINT cb; int tab, lm, rm; UINT drawn; } dtp[2];
        if ((g_fmt[f] & (HP | PO)) && LOBYTE(LOWORD(GetVersion())) < 5) continue;   /* Windows 2000 additions */
        if (pass == 1 && (f % 3 || z % 2)) continue;            /* a third of the formats, half of the sizes */
        if (pass == 2 && (!rx || f % 4 || z % 2)) continue;
        for (k = 0; k < 2; k++) {
            lstrcpyW(w[k], g_text[t]); memset(w[k] + lstrlenW(w[k]) + 1, 0x5a, 16);
            WideCharToMultiByte(CP_ACP, 0, g_text[t], -1, a[k], 160, NULL, NULL);
            SetRect(&r[k], 4, 4, 4 + g_size[z].cx, 4 + g_size[z].cy);
            dtp[k].cb = sizeof dtp[k]; dtp[k].tab = 0; dtp[k].lm = 0; dtp[k].rm = 0; dtp[k].drawn = 0;
            clear(k); SetLastError(0);
            if (pass == 0) ret[k] = (k ? ew : rw)(g_dc[k], w[k], -1, &r[k], g_fmt[f]);
            else if (pass == 1) { ret[k] = (k ? ea : ra)(g_dc[k], a[k], -1, &r[k], g_fmt[f]); MultiByteToWideChar(CP_ACP, 0, a[k], -1, w[k], 160); }
            else ret[k] = (k ? ex : rx)(g_dc[k], w[k], -1, &r[k], g_fmt[f], &dtp[k]);
            grab(k);
        }
        total++;
        k = differ();
        same = !k && ret[0] == ret[1] && !memcmp(&r[0], &r[1], sizeof(RECT)) && !lstrcmpW(w[0], w[1]) &&
               (pass != 2 || dtp[0].drawn == dtp[1].drawn);
        if (!same) {
            char fl[200], tx[260], m0[260], m1[260];
            bad++; flags(fl, g_fmt[f]); ascii(tx, g_text[t]); ascii(m0, w[0]); ascii(m1, w[1]);
            fprintf(out, "%s #%d \"%s\" %ldx%ld %s: %d pixels; host ret %d rect %ld,%ld,%ld,%ld", pass == 0 ? "W" : pass == 1 ? "A" : "ExW",
                    shown < MAXSHOW ? shown : -1, tx, g_size[z].cx, g_size[z].cy, fl, k, ret[0], r[0].left, r[0].top, r[0].right, r[0].bottom);
            fprintf(out, " - REXSHIM ret %d rect %ld,%ld,%ld,%ld", ret[1], r[1].left, r[1].top, r[1].right, r[1].bottom);
            if (lstrcmpW(w[0], w[1])) fprintf(out, "; string host \"%s\" REXSHIM \"%s\"", m0, m1);
            if (pass == 2 && dtp[0].drawn != dtp[1].drawn) fprintf(out, "; drawn %u / %u", dtp[0].drawn, dtp[1].drawn);
            fprintf(out, "\n");
            if (shown < MAXSHOW) {
                int y, x, kk; size_t rowlen = (size_t)(CW * 2 + 2) * 4;
                for (kk = 0; kk < 2; kk++) for (y = 0; y < CH; y++) for (x = 0; x < CW; x++) {
                    BYTE *d = sheet + ((size_t)shown * (CH + 2) + y) * rowlen + (size_t)(kk * (CW + 2) + x) * 4;
                    const BYTE *s = g_px[kk] + (y * CW + x) * 4;
                    d[0] = s[0]; d[1] = s[1]; d[2] = s[2];
                    /* the rectangle's corner marks, outside the compared pixels' meaning */
                    if ((x == 3 || x == 4 + g_size[z].cx) && (y == 3 || y == 4 + g_size[z].cy)) { d[0] = 0; d[1] = 0; d[2] = 255; }
                }
                shown++;
            }
        }
    }
    fprintf(out, "%d of %d cases differ\n", bad, total);
    fclose(out);
    if (shown) {
        BITMAPFILEHEADER fh; BITMAPINFOHEADER bh; FILE *b; int W = CW * 2 + 2, H = (CH + 2) * shown;
        sprintf(path, "%sTXDIFF.BMP", dir); b = fopen(path, "wb");
        if (b) {
            memset(&fh, 0, sizeof fh); memset(&bh, 0, sizeof bh);
            fh.bfType = 0x4d42; fh.bfOffBits = sizeof fh + sizeof bh; fh.bfSize = fh.bfOffBits + (DWORD)W * H * 4;
            bh.biSize = sizeof bh; bh.biWidth = W; bh.biHeight = -H; bh.biPlanes = 1; bh.biBitCount = 32;
            fwrite(&fh, 1, sizeof fh, b); fwrite(&bh, 1, sizeof bh, b); fwrite(sheet, 1, (size_t)W * H * 4, b); fclose(b);
        }
    }
    return 0;
}
