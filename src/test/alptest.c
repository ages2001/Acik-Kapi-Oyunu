/*
 * alptest.c - RetroExtender probe: pixels on their way through GDI, 32 bits to the display's own and back
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   ALPTEST OUTPUT-FILE
 *
 * A row of sixteen known pixels goes through each step AlphaBlend is made of (shimapi12.c) where the system has none:
 * GetDIBits of a 32-bit section (selected into a DC or not), SetDIBits into a bitmap of the display, GetDIBits of that,
 * BitBlt from a section, AlphaBlend itself.  Each line prints what came out as letters of the colours put in.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef BOOL (WINAPI *P_AB)(HDC, int, int, int, int, HDC, int, int, int, int, DWORD);
static const DWORD C[8] = { 0xFF0000FFUL, 0xFF00FF00UL, 0xFFFF0000UL, 0xFF00FFFFUL, 0xFFFF00FFUL, 0xFFFFFF00UL, 0xFF000000UL, 0xFFFFFFFFUL };
static const char L[] = "bgrcmykw";
static FILE *out;
/* (NT 3.1 has none of the three: looked up, so that the probe starts there) */
static BOOL (WINAPI *pDrawIconEx)(HDC, int, int, HICON, int, int, UINT, HBRUSH, UINT);
static HANDLE (WINAPI *pLoadImageA)(HINSTANCE, LPCSTR, UINT, int, int, UINT);
static HBITMAP (WINAPI *pCreateDIBSection)(HDC, const BITMAPINFO *, UINT, void **, HANDLE, DWORD);
#define DrawIconEx pDrawIconEx
#undef LoadImageA
#define LoadImageA pLoadImageA
#define CreateDIBSection pCreateDIBSection
static char let(DWORD v) { int i; for (i = 0; i < 8; i++) if ((C[i] & 0xFFFFFF) == (v & 0xFFFFFF)) return L[i]; return '?'; }
static void row(const char *what, const DWORD *p, int n, int ret)       /* the colours, and the fourth byte of each: '.' 0, '#' 255, '+' something else */
{
    char s[40], a[40]; int i;
    for (i = 0; i < n; i++) { s[i] = let(p[i]); a[i] = (p[i] >> 24) == 0 ? '.' : (p[i] >> 24) == 255 ? '#' : '+'; } s[n] = a[n] = 0;
    fprintf(out, "%-58s %s ret %d  4th byte %s  first %08lx %08lx\n", what, s, ret, a, p[0], p[1]);
}
static void pix(const char *what, HDC dc, int y, int ret)
{
    DWORD v[16]; int i; COLORREF c;
    for (i = 0; i < 16; i++) { c = GetPixel(dc, i, y); v[i] = ((c & 0xFF) << 16) | (c & 0xFF00) | ((c >> 16) & 0xFF); }
    row(what, v, 16, ret);
}
int main(int argc, char **argv)
{
    HDC sc = GetDC(NULL), m = CreateCompatibleDC(sc), m2 = CreateCompatibleDC(sc); BITMAPINFO bi; DWORD *bits, px[64], a[64]; HBITMAP sec, b, o, o2; int i, h, r; P_AB ab; HMODULE ms;
    if (argc < 2 || (out = fopen(argv[1], "w")) == NULL) return 2;
    *(FARPROC *)&pDrawIconEx = GetProcAddress(GetModuleHandleA("USER32.DLL"), "DrawIconEx"); *(FARPROC *)&pLoadImageA = GetProcAddress(GetModuleHandleA("USER32.DLL"), "LoadImageA"); *(FARPROC *)&pCreateDIBSection = GetProcAddress(GetModuleHandleA("GDI32.DLL"), "CreateDIBSection");
    if (!pDrawIconEx || !pLoadImageA || !pCreateDIBSection) { fprintf(out, "the system has not all of the functions, and RetroExtender is not here\n"); fclose(out); return 1; }
    fprintf(out, "ALPTEST %08lx, %d bits x %d planes\n", GetVersion(), GetDeviceCaps(sc, BITSPIXEL), GetDeviceCaps(sc, PLANES));
    for (h = 4; h >= -4; h -= 8) {
        fprintf(out, "%s\n", h > 0 ? "bottom-up" : "top-down");
        memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = 40; bi.bmiHeader.biWidth = 16; bi.bmiHeader.biHeight = h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
        sec = CreateDIBSection(sc, &bi, DIB_RGB_COLORS, (void **)&bits, NULL, 0);
        for (i = 0; i < 64; i++) px[i] = C[(i & 15) & 7];
        for (i = 0; i < 64; i++) bits[i] = px[i];
        memset(a, 0x55, sizeof a); r = GetDIBits(m, sec, 0, 4, a, &bi, DIB_RGB_COLORS); row("GetDIBits of a section, in no DC", a, 16, r);
        o = SelectObject(m, sec);
        memset(a, 0x55, sizeof a); r = GetDIBits(m, sec, 0, 4, a, &bi, DIB_RGB_COLORS); row("GetDIBits of a section, selected, its DC", a, 16, r);
        memset(a, 0x55, sizeof a); r = GetDIBits(sc, sec, 0, 4, a, &bi, DIB_RGB_COLORS); row("GetDIBits of a section, selected, the screen's DC", a, 16, r);
        memset(a, 0x55, sizeof a); r = GetDIBits(m, sec, 1, 2, a, &bi, DIB_RGB_COLORS); row("the same, two rows from the second on", a, 16, r);
        pix("GetPixel of the section", m, 1, 0);
        b = CreateCompatibleBitmap(sc, 16, 4);
        r = SetDIBits(sc, b, 0, 4, px, &bi, DIB_RGB_COLORS); o2 = SelectObject(m2, b); pix("SetDIBits into a bitmap of the display, GetPixel", m2, 1, r);
        SelectObject(m2, o2);
        memset(a, 0x55, sizeof a); r = GetDIBits(sc, b, 0, 4, a, &bi, DIB_RGB_COLORS); row("GetDIBits of it", a, 16, r);
        SelectObject(m2, b); PatBlt(m2, 0, 0, 16, 4, BLACKNESS);
        r = BitBlt(m2, 0, 0, 16, 4, m, 0, 0, SRCCOPY); pix("BitBlt section -> bitmap of the display", m2, 1, r);
        PatBlt(m2, 0, 0, 16, 4, BLACKNESS); r = StretchDIBits(m2, 0, 0, 16, 4, 0, 0, 16, 4, px, &bi, DIB_RGB_COLORS, SRCCOPY); pix("StretchDIBits -> bitmap of the display", m2, 1, r);
        PatBlt(m2, 0, 0, 16, 4, BLACKNESS); r = SetDIBitsToDevice(m2, 0, 0, 16, 4, 0, 0, 0, 4, px, &bi, DIB_RGB_COLORS); pix("SetDIBitsToDevice -> bitmap of the display", m2, 1, r);
        PatBlt(m, 0, 0, 16, 4, BLACKNESS); for (i = 0; i < 64; i++) px[i] = C[(i & 15) & 7];
        r = SetDIBits(sc, b, 0, 4, px, &bi, DIB_RGB_COLORS); r = BitBlt(m, 0, 0, 16, 4, m2, 0, 0, SRCCOPY); GdiFlush(); row("BitBlt bitmap of the display -> section", bits, 16, r);
        for (i = 0; i < 64; i++) bits[i] = px[i];
        ms = LoadLibraryA("MSIMG32.DLL"); ab = ms ? (P_AB)GetProcAddress(ms, "AlphaBlend") : NULL;
        if (ab) {
            PatBlt(m2, 0, 0, 16, 4, BLACKNESS); r = ab(m2, 0, 0, 16, 4, m, 0, 0, 16, 4, 0x01FF0000UL); pix("AlphaBlend, all opaque", m2, 1, r);
            for (i = 0; i < 64; i++) if ((i & 15) == 15) bits[i] = 0;
            PatBlt(m2, 0, 0, 16, 4, BLACKNESS); r = ab(m2, 0, 0, 16, 4, m, 0, 0, 16, 4, 0x01FF0000UL); pix("AlphaBlend, the last one clear", m2, 1, r);
        } else fprintf(out, "no AlphaBlend\n");
        SelectObject(m, o); SelectObject(m2, o2); DeleteObject(sec); DeleteObject(b);
    }
    /* at every offset, to the screen and to a bitmap of its kind; then through an image list */
    {   typedef HANDLE (WINAPI *P_CR)(int, int, UINT, int, int); typedef int (WINAPI *P_ADD)(HANDLE, HBITMAP, HBITMAP); typedef BOOL (WINAPI *P_DRAW)(HANDLE, int, HDC, int, int, UINT); typedef BOOL (WINAPI *P_ICX)(void *);
        static const UINT F[4] = { 0x20 | 1, 0x20, 0x18 | 1, 0xFE | 1 }; HMODULE cc = LoadLibraryA("COMCTL32.DLL"); P_CR cr = (P_CR)GetProcAddress(cc, "ImageList_Create"); P_ADD add = (P_ADD)GetProcAddress(cc, "ImageList_Add"); P_DRAW dr = (P_DRAW)GetProcAddress(cc, "ImageList_Draw"); HANDLE il; int k, fl; char t[80];
        char mn[MAX_PATH]; GetModuleFileNameA(cc, mn, sizeof mn); fprintf(out, "common controls: %s\n", mn);
        memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = 40; bi.bmiHeader.biWidth = 16; bi.bmiHeader.biHeight = 4; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
        sec = CreateDIBSection(sc, &bi, DIB_RGB_COLORS, (void **)&bits, NULL, 0); b = CreateCompatibleBitmap(sc, 32, 32); ms = GetModuleHandleA("MSIMG32.DLL"); ab = ms ? (P_AB)GetProcAddress(ms, "AlphaBlend") : NULL;
        for (i = 0; i < 64; i++) bits[i] = (i & 15) == 15 ? 0 : C[i & 7];
        o = SelectObject(m, sec); o2 = SelectObject(m2, b);
        for (k = 0; ab && k < 9; k++) {
            HDC d; int q;
            for (q = 0; q < 2; q++) {
                DWORD v[16]; COLORREF c;
                d = q ? m2 : sc; PatBlt(d, 0, 0, 32, 8, WHITENESS); r = ab(d, k, 1, 16, 4, m, 0, 0, 16, 4, 0x01FF0000UL);
                for (i = 0; i < 16; i++) { c = GetPixel(d, k + i, 2); v[i] = ((c & 0xFF) << 16) | (c & 0xFF00) | ((c >> 16) & 0xFF); }
                sprintf(t, "AlphaBlend to %s at %d", q ? "a bitmap" : "the screen", k); row(t, v, 16, r);
            }
        }
        SelectObject(m, o);
        for (fl = 0; fl < 4; fl++) {
            HBITMAP msk = CreateBitmap(16, 4, 1, 1, NULL); int at;
            HDC mm = CreateCompatibleDC(NULL); HBITMAP om = SelectObject(mm, msk); PatBlt(mm, 0, 0, 16, 4, BLACKNESS); PatBlt(mm, 15, 0, 1, 4, WHITENESS); SelectObject(mm, om); DeleteDC(mm);
            il = cr(16, 4, F[fl], 1, 1); at = add(il, sec, msk);
            for (k = 0; k < 4; k++) {
                DWORD v[16]; COLORREF c; HDC d = k & 1 ? m2 : sc; int x = k & 2 ? 5 : 0;
                PatBlt(d, 0, 0, 32, 8, WHITENESS); r = dr(il, at, d, x, 1, 1 /* ILD_TRANSPARENT */);
                for (i = 0; i < 16; i++) { c = GetPixel(d, x + i, 2); v[i] = ((c & 0xFF) << 16) | (c & 0xFF00) | ((c >> 16) & 0xFF); }
                sprintf(t, "image list %02x, image %d, to %s at %d", F[fl], at, k & 1 ? "a bitmap" : "the screen", x); row(t, v, 16, r);
            }
            DeleteObject(msk);
        }
        /* icons made from such a section: with alpha, with alpha 0 everywhere and a mask, with alpha 255 everywhere */
        {   typedef int (WINAPI *P_RI)(HANDLE, int, HICON); P_RI ri = (P_RI)GetProcAddress(cc, "ImageList_ReplaceIcon"); int al; DWORD *ib; HBITMAP is;
            bi.bmiHeader.biHeight = 16; is = CreateDIBSection(sc, &bi, DIB_RGB_COLORS, (void **)&ib, NULL, 0);
            for (al = 0; al < 4; al++) {
                HBITMAP msk = CreateBitmap(16, 16, 1, 1, NULL), om; HDC mm = CreateCompatibleDC(NULL); ICONINFO ii; HICON ic; int at;
                om = SelectObject(mm, msk); PatBlt(mm, 0, 0, 16, 16, BLACKNESS); PatBlt(mm, 15, 0, 1, 16, WHITENESS); SelectObject(mm, om); DeleteDC(mm);
                for (i = 0; i < 256; i++) ib[i] = (i & 15) == 15 ? 0 : al == 0 ? C[i & 7] : al == 1 ? (C[i & 7] & 0xFFFFFF) : al == 2 ? C[i & 7] : (C[i & 7] & 0xFFFFFF) | ((i & 15) == 14 ? 0x80000000UL : 0xFF000000UL);
                if (al == 2) for (i = 0; i < 256; i++) ib[i] |= 0xFF000000UL;
                GdiFlush();
                ii.fIcon = TRUE; ii.xHotspot = ii.yHotspot = 0; ii.hbmMask = msk; ii.hbmColor = is; ic = CreateIconIndirect(&ii);
                for (k = 0; k < 6; k++) {
                    DWORD v[16]; COLORREF c; HDC d = k & 1 ? m2 : sc; int x = k == 2 || k == 3 ? 5 : 0;
                    PatBlt(d, 0, 0, 32, 32, WHITENESS);
                    if (k < 4) r = DrawIconEx(d, x, 0, ic, 16, 16, 0, NULL, DI_NORMAL);
                    else { il = cr(16, 16, F[k == 5 ? 0 : 1], 1, 1); at = ri(il, -1, ic); r = dr(il, at, d, x, 0, 1); }
                    if (k == 4) {
                        typedef BOOL (WINAPI *P_GI)(HANDLE, int, HBITMAP *); P_GI gi = (P_GI)GetProcAddress(cc, "ImageList_GetImageInfo"); HBITMAP ib2[8]; BITMAP q; int w2; DWORD px2[256];
                        if (gi && gi(il, at, ib2)) for (w2 = 0; w2 < 2; w2++) if (ib2[w2]) {
                            GetObjectA(ib2[w2], sizeof q, &q); memset(px2, 0, sizeof px2);
                            fprintf(out, "   the list's %s: %ld x %ld, %d planes, %d bits;", w2 ? "mask" : "image", q.bmWidth, q.bmHeight, q.bmPlanes, q.bmBitsPixel);
                            if (q.bmBits) memcpy(px2 + 32, (BYTE *)q.bmBits + (q.bmHeight - 3) * q.bmWidthBytes, 64);        /* (a section, bottom-up: its third row) */
                            for (i = 0; i < 16; i++) fprintf(out, " %08lx", px2[32 + i]);
                            fprintf(out, "\n");
                        }
                        r = 1;
                    }
                    for (i = 0; i < 16; i++) { c = GetPixel(d, x + i, 2); v[i] = ((c & 0xFF) << 16) | (c & 0xFF00) | ((c >> 16) & 0xFF); }
                    sprintf(t, "icon, alpha %s, %s to %s at %d", al == 0 ? "255 / 0" : al == 1 ? "0" : al == 2 ? "255" : "255 / 128 / 0", k < 4 ? "DrawIconEx" : k == 4 ? "image list 20" : "image list 21", k & 1 ? "a bitmap" : "the screen", x); row(t, v, 16, r);
                }
                {   ICONINFO g; BITMAP q; BYTE raw[64]; int j, w2;
                    memset(&g, 0, sizeof g); r = GetIconInfo(ic, &g);
                    for (w2 = 0; w2 < 2; w2++) {
                        HBITMAP z = w2 ? g.hbmMask : g.hbmColor; memset(&q, 0, sizeof q); memset(raw, 0xEE, sizeof raw);
                        if (z) { GetObjectA(z, sizeof q, &q); r = (int)GetBitmapBits(z, 16, raw); }
                        fprintf(out, "   GetIconInfo %s %lx: %ld x %ld, %ld bytes a row, %d planes, %d bits, bits %p; %d:", w2 ? "mask" : "colour", (DWORD)z, q.bmWidth, q.bmHeight, q.bmWidthBytes, q.bmPlanes, q.bmBitsPixel, q.bmBits, r);
                        for (j = 0; j < 16; j++) fprintf(out, " %02x", raw[j]);
                        fprintf(out, "\n");
                    }
                    for (w2 = 0; w2 < 2; w2++) {                          /* as COMCTL32's image lists read the mask: one bit, top-down */
                        struct { BITMAPINFOHEADER h; DWORD c[2]; } mi; BYTE mb[64]; HDC dq = CreateCompatibleDC(NULL);
                        memset(&mi, 0, sizeof mi); mi.h.biSize = 40; mi.h.biWidth = 16; mi.h.biHeight = -16; mi.h.biPlanes = 1; mi.h.biBitCount = 1; mi.h.biSizeImage = 64; memset(mb, 0xEE, sizeof mb);
                        r = GetDIBits(w2 ? sc : dq, g.hbmMask, 0, 16, mb, (BITMAPINFO *)&mi, DIB_RGB_COLORS); DeleteDC(dq);
                        fprintf(out, "   GetDIBits of the mask, 1 bit, %s DC: %d, colours %08lx %08lx, rows", w2 ? "screen's" : "memory", r, mi.c[0], mi.c[1]);
                        for (j = 0; j < 16; j++) fprintf(out, " %02x", mb[j]);
                        fprintf(out, "\n");
                    }
                    if (g.hbmColor) {
                        DWORD v[16]; HBITMAP o3, s2; DWORD *sb; HDC d3 = CreateCompatibleDC(sc), d4 = CreateCompatibleDC(sc); o3 = SelectObject(d3, g.hbmColor); pix("   its colour bitmap, GetPixel", d3, 2, 0);
                        bi.bmiHeader.biHeight = 16; s2 = CreateDIBSection(sc, &bi, DIB_RGB_COLORS, (void **)&sb, NULL, 0); SelectObject(d4, s2); memset(sb, 0x77, 1024);
                        r = BitBlt(d4, 0, 0, 16, 16, d3, 0, 0, SRCCOPY); GdiFlush(); row("   BitBlt of it into a 32-bit section", sb + 32, 16, r);
                        memset(sb, 0x77, 1024); r = StretchBlt(d4, 0, 0, 16, 16, d3, 0, 0, 16, 16, SRCCOPY); GdiFlush(); row("   StretchBlt of it into a 32-bit section", sb + 32, 16, r);
                        SelectObject(d3, g.hbmMask); r = BitBlt(m2, 0, 0, 16, 16, d3, 0, 0, SRCCOPY); pix("   its mask on the display", m2, 2, r);
                        r = BitBlt(d4, 0, 0, 16, 16, d3, 0, 0, SRCAND); GdiFlush(); row("   the mask ANDed to the section", sb + 32, 16, r); (void)v;
                        SelectObject(d3, o3); DeleteDC(d3); DeleteDC(d4); DeleteObject(s2);
                    }
                }
                DestroyIcon(ic); DeleteObject(msk);
            }
        }
        SelectObject(m2, o2); DeleteObject(sec); DeleteObject(b);
    }
    /* CopyImage of icons: how many pixels of the copy differ from the original */
    {   typedef HANDLE (WINAPI *P_CI)(HANDLE, UINT, int, int, UINT); P_CI ci = (P_CI)GetProcAddress(GetModuleHandleA("USER32.DLL"), "CopyImage"); HMODULE sh = LoadLibraryA("SHELL32.DLL"); int k, f;
        for (k = 0; k < 4; k++) for (f = 0; f < 3; f++) {
            HICON ic, c; int z = k == 1 ? 32 : 16, x, y, bad = 0; HBITMAP q = CreateCompatibleBitmap(sc, 72, 36), oq; UINT fl = f == 1 ? 0x4000 : 0; int cz = f == 2 ? 24 : z;
            if (k == 0) {
                ICONINFO ii; HDC t = CreateCompatibleDC(sc); HBITMAP ot; ii.fIcon = TRUE; ii.xHotspot = ii.yHotspot = 0; ii.hbmMask = CreateBitmap(16, 16, 1, 1, NULL); ii.hbmColor = CreateCompatibleBitmap(sc, 16, 16);
                ot = SelectObject(t, ii.hbmMask); PatBlt(t, 0, 0, 16, 16, WHITENESS); PatBlt(t, 2, 2, 12, 12, BLACKNESS); SelectObject(t, ii.hbmColor); PatBlt(t, 0, 0, 16, 16, BLACKNESS); SetBkColor(t, 0x00FF00); { RECT rc; SetRect(&rc, 2, 2, 14, 14); ExtTextOutA(t, 0, 0, ETO_OPAQUE, &rc, "", 0, NULL); } SelectObject(t, ot); DeleteDC(t);
                ic = CreateIconIndirect(&ii);
            } else ic = k == 1 ? LoadIconA(NULL, (LPCSTR)32513) : k == 2 ? (HICON)LoadImageA(sh, MAKEINTRESOURCEA(4), IMAGE_ICON, 16, 16, 0) : (HICON)LoadImageA(sh, MAKEINTRESOURCEA(4), IMAGE_ICON, 16, 16, LR_SHARED);
            c = ci ? (HICON)ci(ic, IMAGE_ICON, cz, cz, fl) : NULL; oq = SelectObject(m2, q); PatBlt(m2, 0, 0, 72, 36, WHITENESS);
            DrawIconEx(m2, 0, 0, ic, z, z, 0, NULL, DI_NORMAL); DrawIconEx(m2, 36, 0, c, z, z, 0, NULL, DI_NORMAL);
            for (y = 0; y < z; y++) for (x = 0; x < z; x++) if (GetPixel(m2, x, y) != GetPixel(m2, x + 36, y)) bad++;
            fprintf(out, "CopyImage of %s, %d x %d to %d, flags %x: %p -> %p, %d of %d pixels differ\n", k == 0 ? "a made icon" : k == 1 ? "IDI_HAND" : k == 2 ? "SHELL32's 4" : "SHELL32's 4, shared", z, z, cz, fl, ic, c, bad, z * z);
            SelectObject(m2, oq); DeleteObject(q);
        }
    }
    /* does GetDIBits fill the colour table in, or read it?  The table is given as garbage */
    {   static const WORD B[3] = { 1, 4, 8 }; struct { BITMAPINFOHEADER h; DWORD c[256]; } mi; BYTE mb[64]; int k, j, q; HBITMAP z; HDC t = CreateCompatibleDC(sc); HBITMAP ot;
        for (q = 0; q < 8; q++) for (k = 0; k < 3; k++) {
            static const char *const W[8] = { "mono, top-down", "display's, top-down", "mono, bottom-up", "display's, bottom-up", "mono, memory DC", "mono, colours used said", "1-bit section", "second call" }; int td = q != 2 && q != 3;
            if (q == 6) { struct { BITMAPINFOHEADER h; DWORD c[2]; } si; void *sb; memset(&si, 0, sizeof si); si.h.biSize = 40; si.h.biWidth = 16; si.h.biHeight = 4; si.h.biPlanes = 1; si.h.biBitCount = 1; si.c[1] = 0xFFFFFF; z = CreateDIBSection(sc, (BITMAPINFO *)&si, DIB_RGB_COLORS, &sb, NULL, 0); }
            else z = q == 1 || q == 3 ? CreateCompatibleBitmap(sc, 16, 4) : CreateBitmap(16, 4, 1, 1, NULL);
            ot = SelectObject(t, z); PatBlt(t, 0, 0, 16, 4, WHITENESS); PatBlt(t, 1, 0, 2, 4, BLACKNESS); SelectObject(t, ot);
            memset(&mi, 0x3C, sizeof mi); memset(&mi.h, 0, sizeof mi.h); mi.h.biSize = 40; mi.h.biWidth = 16; mi.h.biHeight = td ? -4 : 4; mi.h.biPlanes = 1; mi.h.biBitCount = B[k]; memset(mb, 0xEE, sizeof mb);
            if (q == 5) mi.h.biClrUsed = 1UL << B[k];
            if (q == 7) GetDIBits(sc, z, 0, 4, NULL, (BITMAPINFO *)&mi, DIB_RGB_COLORS);
            r = GetDIBits(q == 4 ? t : sc, z, 0, 4, mb, (BITMAPINFO *)&mi, DIB_RGB_COLORS);
            fprintf(out, "GetDIBits, %-24s %d bits: %d, used %lu, table %08lx %08lx %08lx .. %08lx, row", W[q], B[k], r, mi.h.biClrUsed, mi.c[0], mi.c[1], mi.c[2], mi.c[(1 << B[k]) - 1]);
            for (j = 0; j < 8; j++) fprintf(out, " %02x", mb[j]);
            fprintf(out, "\n"); DeleteObject(z);
        }
        {   PALETTEENTRY pe[20]; r = (int)GetSystemPaletteEntries(sc, 0, 20, pe); fprintf(out, "system palette: %d, colours %d, raster caps %x\n", r, GetDeviceCaps(sc, NUMCOLORS), GetDeviceCaps(sc, RASTERCAPS)); }
        DeleteDC(t);
    }
    fprintf(out, "done\n"); fclose(out);
    return 0;
}
