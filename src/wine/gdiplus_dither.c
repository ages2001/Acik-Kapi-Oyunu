/*
 * gdiplus_dither.c - GDI+ pictures, gradients and transparent colours on displays of 16 and 256 colours
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Whatever GDI+ computes pixel by pixel goes to the screen through
 * GdiAlphaBlend.  On a display with a palette GDI then takes the nearest
 * colour for every pixel, and of a gradient three grey bars are left.
 * Microsoft's GDI+ dithers there, and so does this: every colour the palette
 * does not have becomes a pattern of those it has (16 candidates a colour,
 * found by carrying the error on, after Thomas Knoll; the place in a 4 x 4
 * matrix picks one of them).  Colours the palette has, or nearly has, stay
 * plain: areas of a window's own colours do not get a grain.
 */
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <windef.h>
#include <winbase.h>
#include <wingdi.h>
#include <winuser.h>

#define N 16
typedef struct { DWORD rgb; BYTE used, plain; BYTE c[N]; } MIX;
typedef struct { BYTE r[256], g[256], b[256]; WORD lum[256]; int n; BYTE lut[32768]; BYTE have[4096]; MIX mix[1024]; } PAL;

static const BYTE vga[16][3] = { {0,0,0},{128,0,0},{0,128,0},{128,128,0},{0,0,128},{128,0,128},{0,128,128},{192,192,192},{128,128,128},{255,0,0},{0,255,0},{255,255,0},{0,0,255},{255,0,255},{0,255,255},{255,255,255} };
static const BYTE bayer[4][4] = { {0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5} };

/* bits a pixel of what is drawn on: the screen's, or those of the bitmap in a memory DC */
int rn_depth(HDC dc)
{
    BITMAP bm;
    if (GetDeviceCaps(dc, TECHNOLOGY) != DT_RASDISPLAY) return 32;
    if (GetObjectType(dc) == OBJ_MEMDC)
    {
        HGDIOBJ b = GetCurrentObject(dc, OBJ_BITMAP);
        return b && GetObjectW(b, sizeof(bm), &bm) ? bm.bmBitsPixel * bm.bmPlanes : 32;
    }
    return GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES);
}

static void palette(HDC dc, int depth, PAL *p)
{
    PALETTEENTRY e[256];
    int i, n = 0;

    if (depth == 8 && GetDeviceCaps(dc, RASTERCAPS) & RC_PALETTE)
    {
        HGDIOBJ h = GetCurrentObject(dc, OBJ_PAL);
        UINT k = GetSystemPaletteEntries(dc, 0, 256, e);
        /* the 20 colours the system keeps, and those of the palette the program has selected */
        for (i = 0; i < 10 && k == 256; i++) { p->r[n] = e[i].peRed; p->g[n] = e[i].peGreen; p->b[n++] = e[i].peBlue; p->r[n] = e[246 + i].peRed; p->g[n] = e[246 + i].peGreen; p->b[n++] = e[246 + i].peBlue; }
        if (h && h != GetStockObject(DEFAULT_PALETTE))
        {
            k = GetPaletteEntries(h, 0, 236, e);
            for (i = 0; i < (int)k && n < 256; i++) if (!(e[i].peFlags & PC_EXPLICIT)) { p->r[n] = e[i].peRed; p->g[n] = e[i].peGreen; p->b[n++] = e[i].peBlue; }
        }
    }
    if (!n) for (; n < 16; n++) { p->r[n] = vga[n][0]; p->g[n] = vga[n][1]; p->b[n] = vga[n][2]; }
    p->n = n;
    for (i = 0; i < n; i++) p->lum[i] = (WORD)(p->r[i] * 77 + p->g[i] * 151 + p->b[i] * 28);
    memset(p->have, 0, sizeof(p->have));
    memset(p->mix, 0, sizeof(p->mix));
}

static int dist(const PAL *p, int i, int r, int g, int b)
{
    int dr = p->r[i] - r, dg = p->g[i] - g, db = p->b[i] - b;
    return dr * dr * 3 + dg * dg * 6 + db * db * 2;
}
/* the palette's nearest colour to one that may lie outside 0..255 (a colour with the error carried on) */
static int nearest(PAL *p, int r, int g, int b)
{
    int k, i, m = 0, d, best = 0x7fffffff;
    if (p->n <= 16)
    {
        for (i = 0; i < p->n; i++) if ((d = dist(p, i, r, g, b)) < best) { best = d; m = i; }
        return m;
    }
    r = r < -32 ? 0 : r > 287 ? 31 : (r + 32) / 10; g = g < -32 ? 0 : g > 287 ? 31 : (g + 32) / 10; b = b < -32 ? 0 : b > 287 ? 31 : (b + 32) / 10;
    k = r << 10 | g << 5 | b;
    if (p->have[k >> 3] & (1 << (k & 7))) return p->lut[k];
    r = r * 10 - 27; g = g * 10 - 27; b = b * 10 - 27;
    for (i = 0; i < p->n; i++) if ((d = dist(p, i, r, g, b)) < best) { best = d; m = i; }
    p->have[k >> 3] |= 1 << (k & 7);
    return p->lut[k] = (BYTE)m;
}
static int clip(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

static const MIX *mix(PAL *p, DWORD rgb)
{
    MIX *m = &p->mix[(rgb ^ rgb >> 7 ^ rgb >> 13) & 1023];
    int r = rgb >> 16 & 255, g = rgb >> 8 & 255, b = rgb & 255, er = 0, eg = 0, eb = 0, i, j;

    if (m->used && m->rgb == rgb) return m;
    m->rgb = rgb; m->used = 1;
    i = nearest(p, r, g, b);
    m->plain = abs(p->r[i] - r) <= 10 && abs(p->g[i] - g) <= 10 && abs(p->b[i] - b) <= 10;
    m->c[0] = (BYTE)i;
    if (m->plain) return m;
    for (i = 0; i < N; i++)
    {
        int c = nearest(p, r + er * 13 / 16, g + eg * 13 / 16, b + eb * 13 / 16); WORD l = p->lum[c];
        er += r - p->r[c]; eg += g - p->g[c]; eb += b - p->b[c];
        for (j = i; j > 0 && p->lum[m->c[j - 1]] > l; j--) m->c[j] = m->c[j - 1];        /* dark to light */
        m->c[j] = (BYTE)c;
    }
    return m;
}

/* the 32-bit bitmap in src (premultiplied alpha; copy: its colours as they are), or a 24-bit one, onto dst; TRUE: done */
BOOL rn_dither_blend(HDC dst, INT dx, INT dy, INT dw, INT dh, HDC src, INT sx, INT sy, INT sw, INT sh, BOOL copy)
{
    static PAL *shared;
    PAL *p;
    BITMAPINFOHEADER bih = { sizeof(bih) };
    DIBSECTION ds;
    DWORD *bits;
    HBITMAP hbm;
    HDC dc;
    int depth, x, y, stride, topdown, deep;

    if (dw <= 0 || dh <= 0 || sw <= 0 || sh <= 0) return FALSE;
    depth = rn_depth(dst);
    if (depth != 4 && depth != 8) return FALSE;
    if (GetObjectW(GetCurrentObject(src, OBJ_BITMAP), sizeof(ds), &ds) != sizeof(ds) || (ds.dsBm.bmBitsPixel != 32 && ds.dsBm.bmBitsPixel != 24) || !ds.dsBm.bmBits) return FALSE;
    if (sx < 0 || sy < 0 || sx + sw > ds.dsBm.bmWidth || sy + sh > ds.dsBm.bmHeight) return FALSE;
    deep = ds.dsBm.bmBitsPixel == 24;
    stride = (ds.dsBm.bmWidth * ds.dsBm.bmBitsPixel + 31) / 32 * 4; topdown = ds.dsBmih.biHeight < 0;
    if (!(dc = CreateCompatibleDC(NULL))) return FALSE;
    bih.biWidth = dw; bih.biHeight = -dh; bih.biPlanes = 1; bih.biBitCount = 32;
    hbm = CreateDIBSection(dc, (BITMAPINFO *)&bih, DIB_RGB_COLORS, (void **)&bits, NULL, 0);
    p = (PAL *)InterlockedExchange((LONG *)&shared, 0);                /* one is kept for the next call */
    if (!p) p = HeapAlloc(GetProcessHeap(), 0, sizeof(*p));
    if (!hbm || !p)
    {
        if (hbm) DeleteObject(hbm);
        if (p) HeapFree(GetProcessHeap(), 0, p);
        DeleteDC(dc);
        return FALSE;
    }
    hbm = SelectObject(dc, hbm);
    if (!copy) BitBlt(dc, 0, 0, dw, dh, dst, dx, dy, SRCCOPY);
    GdiFlush();
    palette(dst, depth, p);
    for (y = 0; y < dh; y++)
    {
        int row = sy + (dh == sh ? y : (int)((LONGLONG)y * sh / dh));
        const BYTE *in = (const BYTE *)ds.dsBm.bmBits + stride * (topdown ? row : ds.dsBm.bmHeight - 1 - row);
        DWORD *out = bits + (SIZE_T)dw * y, last = 0, v; const MIX *m = NULL;
        for (x = 0; x < dw; x++)
        {
            int sp = sx + (dw == sw ? x : (int)((LONGLONG)x * sw / dw));
            DWORD c = deep ? in[sp * 3] | in[sp * 3 + 1] << 8 | in[sp * 3 + 2] << 16 | 0xff000000 : ((const DWORD *)in)[sp], a = c >> 24;
            if (!a && !copy) continue;                                      /* what is there stays */
            if (a == 255 || copy) v = c & 0xffffff;
            else
            {
                DWORD o = out[x], k = 255 - a;
                int r = (c >> 16 & 255) + ((o >> 16 & 255) * k + 127) / 255, g = (c >> 8 & 255) + ((o >> 8 & 255) * k + 127) / 255, b = (c & 255) + ((o & 255) * k + 127) / 255;
                v = clip(r) << 16 | clip(g) << 8 | clip(b);
            }
            if (!m || v != last) { m = mix(p, v); last = v; }
            a = m->plain ? m->c[0] : m->c[bayer[(dy + y) & 3][(dx + x) & 3]];
            out[x] = p->r[a] << 16 | p->g[a] << 8 | p->b[a];
        }
    }
    BitBlt(dst, dx, dy, dw, dh, dc, 0, 0, SRCCOPY);
    DeleteObject(SelectObject(dc, hbm));
    DeleteDC(dc);
    p = (PAL *)InterlockedExchange((LONG *)&shared, (LONG)p);
    if (p) HeapFree(GetProcessHeap(), 0, p);
    return TRUE;
}
