/*
 * dxfmt.c - RetroExtender DirectX: pixel formats, DXT textures, image copies
 * by the Retro Driver Consortium (initial development: ages2001)
 */
#include "rexdx.h"

static const RXFMT g_f[] = {
    /* fmt          bits  a  r  g  b   as  rs  gs  bs */
    { RXF_A8R8G8B8, 32,   8, 8, 8, 8,  24, 16,  8,  0 },
    { RXF_X8R8G8B8, 32,   0, 8, 8, 8,  24, 16,  8,  0 },
    { RXF_R5G6B5,   16,   0, 5, 6, 5,   0, 11,  5,  0 },
    { RXF_X1R5G5B5, 16,   0, 5, 5, 5,  15, 10,  5,  0 },
    { RXF_A1R5G5B5, 16,   1, 5, 5, 5,  15, 10,  5,  0 },
    { RXF_A4R4G4B4, 16,   4, 4, 4, 4,  12,  8,  4,  0 },
    { RXF_X4R4G4B4, 16,   0, 4, 4, 4,  12,  8,  4,  0 },
    { RXF_R8G8B8,   24,   0, 8, 8, 8,   0, 16,  8,  0 },
    { RXF_A8B8G8R8, 32,   8, 8, 8, 8,  24,  0,  8, 16 },
    { RXF_X8B8G8R8, 32,   0, 8, 8, 8,  24,  0,  8, 16 },
    { RXF_R3G3B2,    8,   0, 3, 3, 2,   0,  5,  2,  0 },
    { RXF_P8,        8,   0, 0, 0, 0,   0,  0,  0,  0 },
    { RXF_A8,        8,   8, 0, 0, 0,   0,  0,  0,  0 },
    { RXF_L8,        8,   0, 8, 8, 8,   0,  0,  0,  0 },
    { RXF_A8L8,     16,   8, 8, 8, 8,   8,  0,  0,  0 },
    { RXF_A4L4,      8,   4, 4, 4, 4,   4,  0,  0,  0 },
    { RXF_V8U8,     16,   0, 8, 8, 0,   0,  0,  8,  0 },         /* du, dv for the bump stages: kept as they are */
    { RXF_A2R10G10B10, 32, 2, 8, 8, 8, 0,  0,  0,  0 }, { RXF_A2B10G10R10, 32, 2, 8, 8, 8, 0, 0, 0, 0 },
    { RXF_4CC('R', 'X', 'R', '8'), 8, 0, 8, 8, 8, 0, 0, 0, 0 }, { RXF_4CC('R', 'X', 'G', '8'), 16, 0, 8, 8, 8, 0, 0, 8, 0 },             /* Direct3D 10's R8 and R8G8 (dx11.h): what is not there reads 0 */
    /* more than 8 bits a channel: read and written by sm/smcore.c (rx_wide) */
    { RXF_G16R16, 32, 0, 0, 0, 0, 0, 0, 0, 0 }, { RXF_A16B16G16R16, 64, 0, 0, 0, 0, 0, 0, 0, 0 }, { RXF_Q8W8V8U8, 32, 0, 0, 0, 0, 0, 0, 0, 0 }, { RXF_V16U16, 32, 0, 0, 0, 0, 0, 0, 0, 0 }, { RXF_L16, 16, 0, 0, 0, 0, 0, 0, 0, 0 },
    { RXF_R16F, 16, 0, 0, 0, 0, 0, 0, 0, 0 }, { RXF_G16R16F, 32, 0, 0, 0, 0, 0, 0, 0, 0 }, { RXF_A16B16G16R16F, 64, 0, 0, 0, 0, 0, 0, 0, 0 },
    { RXF_R32F, 32, 0, 0, 0, 0, 0, 0, 0, 0 }, { RXF_G32R32F, 64, 0, 0, 0, 0, 0, 0, 0, 0 }, { RXF_A32B32G32R32F, 128, 0, 0, 0, 0, 0, 0, 0, 0 }
};
const RXFMT *rx_fmt(DWORD fmt)
{
    int i;
    for (i = 0; i < (int)(sizeof g_f / sizeof g_f[0]); i++) if (g_f[i].fmt == fmt) return &g_f[i];
    return NULL;
}
int rx_isdxt(DWORD f) { return (f & 0xFFFFFF) == (RXF_DXT(0) & 0xFFFFFF) && (f >> 24) >= '1' && (f >> 24) <= '5'; }
void (*rx_wide)(DWORD fmt, BYTE *p, DWORD *argb, int n, int write);       /* set by dxsm.c */
int rx_iswide(DWORD f) { return f == RXF_G16R16 || f == RXF_A16B16G16R16 || f == RXF_Q8W8V8U8 || f == RXF_V16U16 || f == RXF_L16 || (f >= RXF_R16F && f <= RXF_A32B32G32R32F); }
int rx_isdepth(DWORD f) { return f == RXF_INTZ || f == RXF_DF24 || f == RXF_DF16 || f == RXF_D24FS8 || f == RXF_D16 || f == RXF_D24S8 || f == RXF_D24X8 || f == RXF_D32 || f == RXF_D15S1; }
int rx_pitch(DWORD fmt, int w)
{
    const RXFMT *f;
    if (rx_isdxt(fmt)) return ((w + 3) / 4) * (fmt == RXF_DXT(1) ? 8 : 16);
    if (rx_isdepth(fmt)) return w * 4;                       /* every depth buffer is 24 bits depth + 8 stencil here */
    f = rx_fmt(fmt);
    return f ? ((w * f->bits + 31) / 32) * 4 : 0;
}
int rx_rows(DWORD fmt, int h) { return rx_isdxt(fmt) ? (h + 3) / 4 : h; }

/* ---- one row ------------------------------------------------------------ */
static BYTE g_x5[32], g_x6[64], g_x4[16]; static int g_tab;
static void tabs(void)
{
    int i;
    for (i = 0; i < 32; i++) g_x5[i] = (BYTE)((i << 3) | (i >> 2));
    for (i = 0; i < 64; i++) g_x6[i] = (BYTE)((i << 2) | (i >> 4));
    for (i = 0; i < 16; i++) g_x4[i] = (BYTE)(i * 17);
    g_tab = 1;
}
void rx_to32(DWORD fmt, const BYTE *s, DWORD *d, int n, const DWORD *pal)
{
    const WORD *w = (const WORD *)s; const DWORD *q = (const DWORD *)s; int i; DWORD v;
    if (!g_tab) tabs();
    switch (fmt) {
    case RXF_A8R8G8B8: if ((const BYTE *)d != s) memcpy(d, s, n * 4); break;
    case RXF_X8R8G8B8: for (i = 0; i < n; i++) d[i] = q[i] | 0xFF000000UL; break;
    case RXF_A8B8G8R8: for (i = 0; i < n; i++) { v = q[i]; d[i] = (v & 0xFF00FF00UL) | ((v >> 16) & 0xFF) | ((v & 0xFF) << 16); } break;
    case RXF_X8B8G8R8: for (i = 0; i < n; i++) { v = q[i]; d[i] = 0xFF000000UL | (v & 0xFF00) | ((v >> 16) & 0xFF) | ((v & 0xFF) << 16); } break;
    case RXF_R5G6B5: for (i = 0; i < n; i++) { v = w[i]; d[i] = 0xFF000000UL | ((DWORD)g_x5[v >> 11] << 16) | ((DWORD)g_x6[(v >> 5) & 63] << 8) | g_x5[v & 31]; } break;
    case RXF_X1R5G5B5: for (i = 0; i < n; i++) { v = w[i]; d[i] = 0xFF000000UL | ((DWORD)g_x5[(v >> 10) & 31] << 16) | ((DWORD)g_x5[(v >> 5) & 31] << 8) | g_x5[v & 31]; } break;
    case RXF_A1R5G5B5: for (i = 0; i < n; i++) { v = w[i]; d[i] = ((v & 0x8000) ? 0xFF000000UL : 0) | ((DWORD)g_x5[(v >> 10) & 31] << 16) | ((DWORD)g_x5[(v >> 5) & 31] << 8) | g_x5[v & 31]; } break;
    case RXF_A4R4G4B4: for (i = 0; i < n; i++) { v = w[i]; d[i] = ((DWORD)g_x4[v >> 12] << 24) | ((DWORD)g_x4[(v >> 8) & 15] << 16) | ((DWORD)g_x4[(v >> 4) & 15] << 8) | g_x4[v & 15]; } break;
    case RXF_X4R4G4B4: for (i = 0; i < n; i++) { v = w[i]; d[i] = 0xFF000000UL | ((DWORD)g_x4[(v >> 8) & 15] << 16) | ((DWORD)g_x4[(v >> 4) & 15] << 8) | g_x4[v & 15]; } break;
    case RXF_R8G8B8: for (i = 0; i < n; i++, s += 3) d[i] = 0xFF000000UL | ((DWORD)s[2] << 16) | ((DWORD)s[1] << 8) | s[0]; break;
    case RXF_R3G3B2: for (i = 0; i < n; i++) { v = s[i]; d[i] = 0xFF000000UL | (((v >> 5) * 73 >> 1) << 16) | ((((v >> 2) & 7) * 73 >> 1) << 8) | ((v & 3) * 85); } break;
    case RXF_P8: if (pal) for (i = 0; i < n; i++) d[i] = pal[s[i]]; else for (i = 0; i < n; i++) d[i] = 0xFF000000UL | (s[i] * 0x10101UL); break;
    case RXF_A8: for (i = 0; i < n; i++) d[i] = (DWORD)s[i] << 24; break;
    case RXF_4CC('R', 'X', 'R', '8'): for (i = 0; i < n; i++) d[i] = 0xFF000000UL | (DWORD)s[i] << 16; break;
    case RXF_4CC('R', 'X', 'G', '8'): for (i = 0; i < n; i++) d[i] = 0xFF000000UL | (DWORD)s[2 * i] << 16 | (DWORD)s[2 * i + 1] << 8; break;
    case RXF_L8: for (i = 0; i < n; i++) d[i] = 0xFF000000UL | (s[i] * 0x10101UL); break;
    case RXF_A8L8: for (i = 0; i < n; i++) d[i] = ((DWORD)(w[i] & 0xFF00) << 16) | ((w[i] & 0xFF) * 0x10101UL); break;
    case RXF_A4L4: for (i = 0; i < n; i++) d[i] = ((DWORD)g_x4[s[i] >> 4] << 24) | (g_x4[s[i] & 15] * 0x10101UL); break;
    case RXF_V8U8: for (i = 0; i < n; i++) d[i] = 0xFF000000UL | w[i]; break;        /* du in blue, dv in green, signed */
    case RXF_A2R10G10B10: for (i = 0; i < n; i++) { v = q[i]; d[i] = ((v >> 30) * 85 << 24) | ((v >> 22 & 255) << 16) | ((v >> 12 & 255) << 8) | (v >> 2 & 255); } break;
    case RXF_A2B10G10R10: for (i = 0; i < n; i++) { v = q[i]; d[i] = ((v >> 30) * 85 << 24) | ((v >> 2 & 255) << 16) | ((v >> 12 & 255) << 8) | (v >> 22 & 255); } break;
    default: if (rx_wide && rx_iswide(fmt)) rx_wide(fmt, (BYTE *)s, d, n, 0); else memset(d, 0, n * 4);
    }
}
void rx_from32(DWORD fmt, const DWORD *s, BYTE *d, int n)
{
    WORD *w = (WORD *)d; DWORD *q = (DWORD *)d, v; int i;
    switch (fmt) {
    case RXF_A8R8G8B8: case RXF_X8R8G8B8: if ((const BYTE *)s != d) memcpy(d, s, n * 4); break;
    case RXF_A8B8G8R8: case RXF_X8B8G8R8: for (i = 0; i < n; i++) { v = s[i]; q[i] = (v & 0xFF00FF00UL) | ((v >> 16) & 0xFF) | ((v & 0xFF) << 16); } break;
    case RXF_R5G6B5: for (i = 0; i < n; i++) { v = s[i]; w[i] = (WORD)(((v >> 8) & 0xF800) | ((v >> 5) & 0x07E0) | ((v >> 3) & 0x001F)); } break;
    case RXF_X1R5G5B5: for (i = 0; i < n; i++) { v = s[i]; w[i] = (WORD)(((v >> 9) & 0x7C00) | ((v >> 6) & 0x03E0) | ((v >> 3) & 0x001F)); } break;
    case RXF_A1R5G5B5: for (i = 0; i < n; i++) { v = s[i]; w[i] = (WORD)(((v >> 16) & 0x8000) | ((v >> 9) & 0x7C00) | ((v >> 6) & 0x03E0) | ((v >> 3) & 0x001F)); } break;
    case RXF_A4R4G4B4: case RXF_X4R4G4B4: for (i = 0; i < n; i++) { v = s[i]; w[i] = (WORD)(((v >> 16) & 0xF000) | ((v >> 12) & 0x0F00) | ((v >> 8) & 0x00F0) | ((v >> 4) & 0x000F)); } break;
    case RXF_R8G8B8: for (i = 0; i < n; i++, d += 3) { v = s[i]; d[0] = (BYTE)v; d[1] = (BYTE)(v >> 8); d[2] = (BYTE)(v >> 16); } break;
    case RXF_R3G3B2: for (i = 0; i < n; i++) { v = s[i]; d[i] = (BYTE)(((v >> 16) & 0xE0) | ((v >> 11) & 0x1C) | ((v >> 6) & 3)); } break;
    case RXF_A8: for (i = 0; i < n; i++) d[i] = (BYTE)(s[i] >> 24); break;
    case RXF_4CC('R', 'X', 'R', '8'): for (i = 0; i < n; i++) d[i] = (BYTE)(s[i] >> 16); break;
    case RXF_4CC('R', 'X', 'G', '8'): for (i = 0; i < n; i++) { d[2 * i] = (BYTE)(s[i] >> 16); d[2 * i + 1] = (BYTE)(s[i] >> 8); } break;
    case RXF_L8: for (i = 0; i < n; i++) { v = s[i]; d[i] = (BYTE)((((v >> 16) & 0xFF) * 77 + ((v >> 8) & 0xFF) * 150 + (v & 0xFF) * 29) >> 8); } break;
    case RXF_A8L8: for (i = 0; i < n; i++) { v = s[i]; w[i] = (WORD)(((v >> 16) & 0xFF00) | ((((v >> 16) & 0xFF) * 77 + ((v >> 8) & 0xFF) * 150 + (v & 0xFF) * 29) >> 8)); } break;
    case RXF_V8U8: for (i = 0; i < n; i++) w[i] = (WORD)s[i]; break;
    case RXF_A2R10G10B10: for (i = 0; i < n; i++) { v = s[i]; q[i] = (v & 0xC0000000UL) | (v & 0xFF0000UL) << 6 | (v >> 2 & 0x300000UL) << 0 | (v & 0xFF00) << 4 | (v >> 4 & 0xC00) | (v & 0xFF) << 2 | (v >> 6 & 3); } break;
    case RXF_A2B10G10R10: for (i = 0; i < n; i++) { v = s[i]; q[i] = (v & 0xC0000000UL) | (v & 0xFF) << 22 | (v >> 6 & 3) << 20 | (v & 0xFF00) << 4 | (v >> 4 & 0xC00) | (v >> 16 & 0xFF) << 2 | (v >> 22 & 3); } break;
    default: if (rx_wide && rx_iswide(fmt)) rx_wide(fmt, d, (DWORD *)s, n, 1); break;                                          /* (palette formats are never written as colours) */
    }
}
DWORD rx_color(DWORD fmt, DWORD argb) { DWORD o[4]; o[0] = 0; rx_from32(fmt, &argb, (BYTE *)o, 1); return o[0]; }

/* ---- DXT ---------------------------------------------------------------- */
static DWORD c565(WORD v) { return ((DWORD)g_x5[v >> 11] << 16) | ((DWORD)g_x6[(v >> 5) & 63] << 8) | g_x5[v & 31]; }
static DWORD mix(DWORD a, DWORD b, int wa, int wb, int dv)
{
    DWORD o = 0; int k;
    for (k = 0; k < 24; k += 8) o |= ((((a >> k) & 0xFF) * wa + ((b >> k) & 0xFF) * wb) / dv) << k;
    return o;
}
static void dxtcol(const BYTE *s, DWORD *c, int one)
{
    WORD a = (WORD)(s[0] | (s[1] << 8)), b = (WORD)(s[2] | (s[3] << 8)); DWORD ca = c565(a), cb = c565(b);
    c[0] = ca | 0xFF000000UL; c[1] = cb | 0xFF000000UL;
    if (a > b || !one) { c[2] = mix(ca, cb, 2, 1, 3) | 0xFF000000UL; c[3] = mix(ca, cb, 1, 2, 3) | 0xFF000000UL; }
    else { c[2] = mix(ca, cb, 1, 1, 2) | 0xFF000000UL; c[3] = 0; }
}
void rx_dxt32(DWORD fmt, const BYTE *s, int pitch, int w, int h, DWORD *d, int dp)
{
    int k = (int)(fmt >> 24) - '0', bx, by, x, y; DWORD c[4]; BYTE al[8]; BYTE t[16];
    if (!g_tab) tabs();
    for (by = 0; by < h; by += 4, s += pitch) {
        const BYTE *b = s;
        for (bx = 0; bx < w; bx += 4) {
            const BYTE *cb = k == 1 ? b : b + 8; DWORD bits;
            if (k == 2 || k == 3) for (y = 0; y < 16; y++) t[y] = g_x4[(b[y >> 1] >> ((y & 1) * 4)) & 15];
            else if (k >= 4) {
                DWORD lo = b[2] | ((DWORD)b[3] << 8) | ((DWORD)b[4] << 16), hi = b[5] | ((DWORD)b[6] << 8) | ((DWORD)b[7] << 16);
                al[0] = b[0]; al[1] = b[1];
                if (b[0] > b[1]) for (x = 1; x < 7; x++) al[x + 1] = (BYTE)(((7 - x) * b[0] + x * b[1]) / 7);
                else { for (x = 1; x < 5; x++) al[x + 1] = (BYTE)(((5 - x) * b[0] + x * b[1]) / 5); al[6] = 0; al[7] = 255; }
                for (y = 0; y < 8; y++) { t[y] = al[(lo >> (y * 3)) & 7]; t[y + 8] = al[(hi >> (y * 3)) & 7]; }
            }
            dxtcol(cb, c, k == 1);
            bits = *(const DWORD *)(cb + 4);
            for (y = 0; y < 4 && by + y < h; y++) {
                DWORD *o = d + (by + y) * dp + bx, m = bits >> (y * 8);
                for (x = 0; x < 4 && bx + x < w; x++, m >>= 2) o[x] = k == 1 ? c[m & 3] : (c[m & 3] & 0xFFFFFFUL) | ((DWORD)t[y * 4 + x] << 24);
            }
            b += k == 1 ? 8 : 16;
        }
    }
}

/* ---- images ------------------------------------------------------------- */
/* one row of an image, scaled: n pixels from source column u (16.16) in steps
 * of du, between rows y0 and y1 (weight fy of 256 for y1) */
static void row32(const RXIMG *s, int y, DWORD *o) { rx_to32(s->fmt, s->bits + y * s->pitch, o, s->w, s->pal); }
static DWORD lerp8(DWORD a, DWORD b, DWORD f)
{
    DWORD rb = ((a & 0xFF00FFUL) + ((((b & 0xFF00FFUL) - (a & 0xFF00FFUL)) * f) >> 8)) & 0xFF00FFUL;
    DWORD ag = (((a >> 8) & 0xFF00FFUL) + (((((b >> 8) & 0xFF00FFUL) - ((a >> 8) & 0xFF00FFUL)) * f) >> 8)) & 0xFF00FFUL;
    return rb | (ag << 8);
}
int rx_copy(const RXIMG *d, const RECT *dr, const RXIMG *s, const RECT *sr, int filter)
{
    RECT a, b; int dw, dh, sw, sh, x, y, x0, x1, y0, y1; const RXFMT *fd = rx_fmt(d->fmt), *fs = rx_fmt(s->fmt);
    DWORD *r0, *r1, *o; int have0 = -1, have1 = -1;
    if (dr) a = *dr; else SetRect(&a, 0, 0, d->w, d->h);
    if (sr) b = *sr; else SetRect(&b, 0, 0, s->w, s->h);
    dw = a.right - a.left; dh = a.bottom - a.top; sw = b.right - b.left; sh = b.bottom - b.top;
    if (dw <= 0 || dh <= 0 || sw <= 0 || sh <= 0) return 0;
    if (b.left < 0 || b.top < 0 || b.right > s->w || b.bottom > s->h) return 0;
    x0 = RX_MAX(a.left, 0); x1 = RX_MIN(a.right, d->w); y0 = RX_MAX(a.top, 0); y1 = RX_MIN(a.bottom, d->h);
    if (x0 >= x1 || y0 >= y1) return 1;
    if (rx_isdepth(d->fmt) || rx_isdepth(s->fmt)) {          /* depth: rows as they are, same size only */
        if (!rx_isdepth(d->fmt) || !rx_isdepth(s->fmt) || dw != sw || dh != sh) return 0;
        for (y = y0; y < y1; y++) memcpy(d->bits + y * d->pitch + x0 * 4, s->bits + (y - a.top + b.top) * s->pitch + (x0 - a.left + b.left) * 4, (x1 - x0) * 4);
        return 1;
    }
    if (rx_isdxt(d->fmt) || rx_isdxt(s->fmt)) {              /* compressed: blocks as they are */
        int bs = d->fmt == RXF_DXT(1) ? 8 : 16;
        if (d->fmt != s->fmt || dw != sw || dh != sh || ((a.left | a.top | b.left | b.top) & 3)) return 0;
        for (y = 0; y < (dh + 3) / 4; y++)
            memcpy(d->bits + (a.top / 4 + y) * d->pitch + a.left / 4 * bs, s->bits + (b.top / 4 + y) * s->pitch + b.left / 4 * bs, (dw + 3) / 4 * bs);
        return 1;
    }
    if (!fd || !fs) return 0;
    if (dw == sw && dh == sh && (d->fmt == s->fmt || (fd->bits == 32 && fs->bits == 32 && fd->rs == fs->rs && !fd->an))) {
        int by = fd->bits / 8, n = (x1 - x0) * by, up = d->bits == s->bits && a.top > b.top;     /* (within one image: overlapping rows) */
        if (d->bits != s->bits) for (y = y0; y < y1; y++) memcpy(d->bits + y * d->pitch + x0 * by, s->bits + (y - a.top + b.top) * s->pitch + (x0 - a.left + b.left) * by, n);
        else for (y = up ? y1 - 1 : y0; up ? y >= y0 : y < y1; y += up ? -1 : 1)
            memmove(d->bits + y * d->pitch + x0 * by, s->bits + (y - a.top + b.top) * s->pitch + (x0 - a.left + b.left) * by, n);
        return 1;
    }
    if (d->fmt == RXF_P8) {                                  /* indexes: only copied, never matched */
        if (s->fmt != RXF_P8) return 0;
        for (y = y0; y < y1; y++) {
            const BYTE *q = s->bits + (b.top + (int)((double)(y - a.top) * sh / dh)) * s->pitch; BYTE *w = d->bits + y * d->pitch;
            DWORD u = ((DWORD)sw << 16) / dw, p = u * (x0 - a.left);
            for (x = x0; x < x1; x++, p += u) w[x] = q[b.left + (p >> 16)];
        }
        return 1;
    }
    r0 = (DWORD *)rx_alloc((s->w * 2 + d->w + 4) * 4); if (!r0) return 0;
    r1 = r0 + s->w; o = r1 + s->w;
    {
        DWORD du = (DWORD)(((double)sw * 65536.0) / dw), dv = (DWORD)(((double)sh * 65536.0) / dh);
        for (y = y0; y < y1; y++) {
            if (filter == RX_FLT_LINEAR && (dw != sw || dh != sh)) {
                int v = (int)(dv * (DWORD)(y - a.top)) + (int)(dv >> 1) - 32768, iy, u; DWORD fy;
                if (v < 0) v = 0;
                iy = b.top + (v >> 16); fy = (v >> 8) & 0xFF;
                if (have0 != iy) { if (have1 == iy) memcpy(r0, r1, s->w * 4); else row32(s, iy, r0); have0 = iy; }
                { int j = RX_MIN(iy + 1, b.bottom - 1); if (have1 != j) { row32(s, j, r1); have1 = j; } }
                for (x = x0; x < x1; x++) {
                    int i, j; DWORD fx;
                    u = (int)(du * (DWORD)(x - a.left)) + (int)(du >> 1) - 32768; if (u < 0) u = 0;
                    i = b.left + (u >> 16); j = RX_MIN(i + 1, b.right - 1); fx = (u >> 8) & 0xFF;
                    o[x] = lerp8(lerp8(r0[i], r0[j], fx), lerp8(r1[i], r1[j], fx), fy);
                }
            } else {                                         /* (point: the pixel under the centre) */
                int iy = b.top + (int)((dv * (DWORD)(y - a.top) + (dv >> 1)) >> 16); DWORD u = du * (DWORD)(x0 - a.left) + (du >> 1);
                if (iy >= b.bottom) iy = b.bottom - 1;
                if (have0 != iy) { row32(s, iy, r0); have0 = iy; }
                if (dw == sw) memcpy(o + x0, r0 + b.left + x0 - a.left, (x1 - x0) * 4);
                else for (x = x0; x < x1; x++, u += du) o[x] = r0[b.left + (u >> 16)];
            }
            rx_from32(d->fmt, o + x0, d->bits + y * d->pitch + x0 * fd->bits / 8, x1 - x0);
        }
    }
    rx_free(r0);
    return 1;
}
void rx_fill(const RXIMG *d, const RECT *r, DWORD v)
{
    RECT a; const RXFMT *f = rx_fmt(d->fmt); int bits = f ? f->bits : 32, x, y, n;
    if (r) a = *r; else SetRect(&a, 0, 0, d->w, d->h);
    a.left = RX_MAX(a.left, 0); a.top = RX_MAX(a.top, 0); a.right = RX_MIN(a.right, d->w); a.bottom = RX_MIN(a.bottom, d->h);
    n = a.right - a.left;
    if (n <= 0) return;
    for (y = a.top; y < a.bottom; y++) {
        BYTE *p = d->bits + y * d->pitch + a.left * bits / 8;
        if (bits == 32) { DWORD *q = (DWORD *)p; for (x = 0; x < n; x++) q[x] = v; }
        else if (bits == 16) { WORD *q = (WORD *)p; for (x = 0; x < n; x++) q[x] = (WORD)v; }
        else if (bits == 24) for (x = 0; x < n; x++, p += 3) { p[0] = (BYTE)v; p[1] = (BYTE)(v >> 8); p[2] = (BYTE)(v >> 16); }
        else memset(p, (int)(v & 0xFF), n);
    }
}
