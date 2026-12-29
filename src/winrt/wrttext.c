/* RetroExtender - REXWRT.DLL: how texts look
 * SPDX-License-Identifier: GPL-2.0
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * XAML's own font is Segoe UI (Segoe UI Variable in Windows 11).  It is used
 * where it is installed; RexUI has the same widths (runtime/fonts/REXUI.TXT)
 * and takes its place elsewhere.
 *
 * Windows 10 draws these texts smooth, in levels of grey.  Windows NT 3.1 and
 * 3.5 cannot do that at all, NT 4.0 and later do it another way, so it is done
 * here: a text is drawn four times as large in black and white, and what is
 * covered of a pixel says how much of the colour it gets, with the correction
 * DirectWrite makes for dark and light letters (contrast 1, gamma 1.8).  That
 * is for displays of 32768 colours and more; with 256 or 16 colours the letters
 * are GDI's.
 *
 * A letter the font has not is taken from the first other font that has it.
 */
#include "wrtxaml.h"

#define NTX 48
#define NFC 24
typedef struct { char name[64]; BYTE *cov; int tried; } FACE;          /* cov: one bit for each of 65536 letters */
static FACE g_fc[NFC]; static int g_nfc;
static TXF g_tx[NTX]; static HDC g_dc; static int g_bits = -1; static CRITICAL_SECTION g_cs; static int g_csok;
typedef struct { DWORD key; const TXF *t; int n, w, h; WCHAR *s; BYTE *b; } CV;             /* what is covered (0 to 16), kept for the next time */
#define NCV 256
static CV g_cv[NCV]; static DWORD g_cvall; static int g_cvat;

static void begin(void) { if (!g_csok) { InitializeCriticalSection(&g_cs); g_csok = 1; } EnterCriticalSection(&g_cs); if (!g_dc) { HDC d = GetDC(NULL); g_dc = CreateCompatibleDC(d); g_bits = GetDeviceCaps(d, BITSPIXEL) * GetDeviceCaps(d, PLANES); ReleaseDC(NULL, d); } }
static void end(void) { LeaveCriticalSection(&g_cs); }
int tx_soft(void) { begin(); end(); return g_bits >= 15; }

/* ---- which fonts there are ---------------------------------------------------------------------------------------- */
static int CALLBACK seen(const LOGFONTA *l, const TEXTMETRICA *t, DWORD y, LPARAM p) { (void)t; (void)y; (void)l; *(int *)p = 1; return 0; }
int tx_there(const char *face)
{
    static struct { char n[64]; int there; } k[32]; static int nk; int i, r = 0; HDC d; if (!*face || lstrlenA(face) > 31) return 0; for (i = 0; i < nk; i++) if (!lstrcmpiA(k[i].n, face)) return k[i].there;
    d = GetDC(NULL); EnumFontFamiliesA(d, (LPSTR)face, (FONTENUMPROCA)seen, (LPARAM)&r); ReleaseDC(NULL, d); i = nk < 32 ? nk++ : 31; wrt_ncpy(k[i].n, face, 64); k[i].there = r; return r;
}
static const char *const SANS[] = { "Segoe UI", "RexUI", "Tahoma", "Arial", NULL }, *const MONO[] = { "Consolas", "Lucida Console", "DejaVu Sans Mono", "Courier New", NULL }, *const SERF[] = { "Cambria", "Times New Roman", NULL };
static const char *first(const char *const *l) { for (; l[1]; l++) if (tx_there(*l)) break; return *l; }
static int has_word(const char *s, const char *w) { int n = lstrlenA(w); for (; *s; s++) { int i; for (i = 0; i < n && (s[i] | 32) == (w[i] | 32); i++) ; if (i == n) return 1; } return 0; }
/* the font for a FontFamily's Source (NULL: XAML's own), a size and a weight; *w: what is left for GDI to do */
void tx_family(const char *src, int h, int *w, char *face)
{
    char one[64]; const char *p = src, *q; int i, own; *face = 0;
    while (p && *p) {                                        /* "Yu Gothic UI, Segoe UI": the first that is there */
        while (*p == ' ' || *p == ',') p++; for (i = 0; *p && *p != ','; p++) if (i < 63) one[i++] = *p; while (i > 0 && one[i - 1] == ' ') i--; one[i] = 0; if (!i) break;
        if (has_word(one, "segoe ui") || has_word(one, "XamlAuto") || has_word(one, "RexUI")) break;
        if (tx_there(one)) { lstrcpyA(face, one); return; }
        q = has_word(one, "mono") || has_word(one, "consol") || has_word(one, "courier") || has_word(one, "cascadia") ? first(MONO) : has_word(one, "cambria") || has_word(one, "times") || has_word(one, "georgia") || has_word(one, "serif") || has_word(one, "constantia") || has_word(one, "palatino") ? first(SERF) : NULL;
        if (q) { lstrcpyA(face, q); return; }
        one[0] = 0;
    }
    q = first(SANS);
    if (src && has_word(src, "variable")) {                  /* Windows 11's: three designs by size; GDI knows them by the names of the files for one weight each */
        const char *v = has_word(src, "display") ? "Segoe UI Variable Static Displa" : has_word(src, "small") ? "Segoe UI Variable Static Small" : has_word(src, "text") || h < 26 ? "Segoe UI Variable Static Text" : "Segoe UI Variable Static Displa";
        if ((*w <= 0 || (*w >= 380 && *w < 550) || *w >= 650) && !has_word(src, "semi") && !has_word(src, "light")) { if (tx_there(v)) { lstrcpyA(face, v); return; } if (q != SANS[0] && tx_there("Segoe UI Variable")) { lstrcpyA(face, "Segoe UI Variable"); return; } }
    }
    own = q == SANS[0] || q == SANS[1]; lstrcpyA(face, q); if (!own) return;
    if (src && has_word(src, "semib")) *w = 600; else if (src && has_word(src, "semil")) *w = 350; else if (src && has_word(src, "light")) *w = 300;
    {   /* the weights between have files of their own */
        const char *a = *w > 0 && *w < 330 ? " Light" : *w >= 330 && *w < 380 ? " Semilight" : *w >= 550 && *w < 650 ? " Semibold" : NULL;
        if (a) { char b[64]; wsprintfA(b, "%s%s", (LPSTR)q, (LPSTR)a); if (tx_there(b)) { lstrcpyA(face, b); *w = 400; } else if (*w < 400) *w = 400; } else *w = *w >= 650 ? 700 : 400;
    }
}

/* ---- which letters a font has --------------------------------------------------------------------------------------- */
static DWORD be(const BYTE *p, int n) { DWORD v = 0; while (n-- > 0) v = v << 8 | *p++; return v; }
static void covers(FACE *f, HFONT h)
{
    typedef DWORD (WINAPI *GFD)(HDC, DWORD, DWORD, LPVOID, DWORD); static GFD get; static int t; DWORD n, i, k, at = 0; BYTE *b; HGDIOBJ o; int best = 0; f->tried = 1;
    if (!t) { t = 1; get = (GFD)GetProcAddress(GetModuleHandleA("GDI32.DLL"), "GetFontData"); } if (!get) return; o = SelectObject(g_dc, h); n = get(g_dc, 0x70616D63UL, 0, NULL, 0);       /* "cmap" */
    if (n != GDI_ERROR && n > 12 && n < 0x400000UL && (b = (BYTE *)wrt_alloc(n)) != NULL) {
        if (get(g_dc, 0x70616D63UL, 0, b, n) == n) {
            k = be(b + 2, 2); for (i = 0; i < k && 4 + (i + 1) * 8 <= n; i++) { DWORD p = be(b + 4 + i * 8, 2), e = be(b + 6 + i * 8, 2), q = be(b + 8 + i * 8, 4); int g = p == 3 && (e == 1 || e == 0) ? 2 : p == 0 ? 1 : 0; if (q + 16 <= n && be(b + q, 2) == 4 && g > best) { best = g; at = q; } }
            if (best && (f->cov = (BYTE *)wrt_alloc(8192)) != NULL) {
                DWORD sc = be(b + at + 6, 2) / 2, s, c; const BYTE *en = b + at + 14, *st = en + sc * 2 + 2, *dl = st + sc * 2, *ro = dl + sc * 2;
                if (at + 16 + sc * 8 <= n) for (s = 0; s < sc; s++) { DWORD a = be(st + s * 2, 2), z = be(en + s * 2, 2), r = be(ro + s * 2, 2), d = be(dl + s * 2, 2); for (c = a; c <= z && c < 0xFFFF; c++) { DWORD g; if (r) { const BYTE *q = ro + s * 2 + r + (c - a) * 2; if (q + 2 > b + n) break; g = be(q, 2); if (g) g = (g + d) & 0xFFFF; } else g = (c + d) & 0xFFFF; if (g) f->cov[c >> 3] |= (BYTE)(1 << (c & 7)); } }
            }
        }
        wrt_free(b);
    }
    SelectObject(g_dc, o);
}
static FACE *face_of(const char *n) { int i; for (i = 0; i < g_nfc; i++) if (!strcmp(g_fc[i].name, n)) return &g_fc[i]; if (g_nfc < NFC) { i = g_nfc++; wrt_ncpy(g_fc[i].name, n, 64); return &g_fc[i]; } return NULL; }
static int letter(const TXF *t, WCHAR c)                     /* 1: it has it (or nobody can tell) */
{ FACE *f = (FACE *)t->fc; if (!f) return 1; if (!f->tried) covers(f, t->f ? t->f : t->b); if (!f->cov) return !t->sub || c < 0x250 || (c >= 0x2010 && c < 0x2040); return f->cov[c >> 3] >> (c & 7) & 1; }

/* ---- the fonts themselves ------------------------------------------------------------------------------------------- */
static void drop(const TXF *t) { int i; for (i = 0; i < NCV; i++) if (g_cv[i].b && g_cv[i].t == t) { g_cvall -= g_cv[i].w * g_cv[i].h; wrt_free(g_cv[i].b); wrt_free(g_cv[i].s); memset(&g_cv[i], 0, sizeof g_cv[i]); } }
static TXF *made(const char *face, int h, int w, int it, int sub)
{
    static int next; int i, soft = g_bits >= 15; TXF *t; TEXTMETRICA m; HGDIOBJ o; int seg;
    for (i = 0; i < NTX; i++) { t = &g_tx[i]; if ((t->f || t->b) && t->h == h && t->w == w && t->it == it && !strcmp(t->face, face)) return t; }
    for (i = 0; i < NTX; i++) { t = &g_tx[next++ % NTX]; if (!t->used) break; t->used = 0; }          /* (what was asked for just now stays) */
    if (t->f) DeleteObject(t->f); if (t->b) DeleteObject(t->b); drop(t); memset(t, 0, sizeof *t); t->h = h; t->w = w; t->it = it; t->sub = sub; t->soft = soft; wrt_ncpy(t->face, face, 64); t->fc = face_of(face);
    if (soft) t->b = CreateFontA(-h * 4, 0, 0, 0, w, it, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, NONANTIALIASED_QUALITY, DEFAULT_PITCH, face); else t->f = CreateFontA(-h, 0, 0, 0, w, it, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, PROOF_QUALITY, DEFAULT_PITCH, face);
    o = SelectObject(g_dc, soft ? t->b : t->f); GetTextMetricsA(g_dc, &m); SelectObject(g_dc, o); { char real[64]; o = SelectObject(g_dc, soft ? t->b : t->f); GetTextFaceA(g_dc, 63, real); SelectObject(g_dc, o); wrt_log("font %s %d weight %d: %s %ld", face, h, w, real, m.tmWeight); } t->tall = m.tmHeight; t->asc = m.tmAscent; t->over = it ? m.tmHeight / 4 : m.tmOverhang + (soft ? 4 : 0);
    seg = !strncmp(face, "Segoe UI", 8) || !strncmp(face, "RexUI", 5); t->lh = seg ? (h * 2724 + 1024) / 2048 : soft ? (m.tmHeight + 2) / 4 : m.tmHeight; t->base = seg ? (h * 2210 + 1024) / 2048 : soft ? (m.tmAscent + 2) / 4 : m.tmAscent;
    return t;
}
TXF *tx_font(const char *face, int h, int w, int it) { TXF *t; begin(); t = made(face, h, w, it, 0); t->used = 1; end(); return t; }
int tx_has(TXF *t, WCHAR c) { int r; begin(); r = letter(t, c) && ((FACE *)t->fc) && ((FACE *)t->fc)->cov; end(); return r; }
static TXF *other(const TXF *t, WCHAR c)                     /* the font a letter comes from that t has not */
{
    static const char *const L[] = { "Segoe UI Symbol", "Arial", "Lucida Sans Unicode", "DejaVu Sans", "WenQuanYi Zen Hei", "FreeSerif" }; int i; TXF *q;
    for (i = 0; i < 6; i++) if (strcmp(L[i], t->face) && tx_there(L[i])) { q = made(L[i], t->h, t->w, t->it, 1); if (letter(q, c)) return q; } return NULL;
}
static int run(const TXF *t, const WCHAR *s, int n, const TXF **q)          /* how many letters come from one font */
{
    int i; const TXF *a; if (letter(t, s[0]) || s[0] <= ' ') { *q = t; for (i = 1; i < n && (s[i] <= ' ' || letter(t, s[i])); i++) ; return i; }
    a = other(t, s[0]); *q = a ? a : t; for (i = 1; i < n && s[i] > ' ' && !letter(t, s[i]) && (!a || letter(a, s[i])); i++) ; return i;
}
static int across(const TXF *t, const WCHAR *s, int n)       /* in the units of the font that is drawn with (quarters when soft) */
{ int i, k, c = 0; const TXF *q; SIZE z; for (i = 0; i < n; i += k) { k = run(t, s + i, n - i, &q); SelectObject(g_dc, q->soft ? q->b : q->f); z.cx = 0; GetTextExtentPointW(g_dc, s + i, k, &z); c += z.cx; } return c; }
int tx_wide(TXF *t, const WCHAR *s, int n) { int c; HGDIOBJ o; if (n <= 0) return 0; begin(); o = SelectObject(g_dc, GetStockObject(SYSTEM_FONT)); c = across(t, s, n); SelectObject(g_dc, o); end(); return t->soft ? (c + 3) / 4 : c; }

/* ---- drawing ---------------------------------------------------------------------------------------------------------- */
static const BYTE NB[16] = { 0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4 };
static CV *cover(const TXF *t, const WCHAR *s, int n)
{
    DWORD key = 5381; int i, k, x, y, W, H, st; CV *v; HBITMAP bm; HGDIOBJ o, ob; const TXF *q; BYTE *b; SIZE z;
    for (i = 0; i < n; i++) key = key * 33 + s[i]; for (i = 0; i < NCV; i++) if (g_cv[i].b && g_cv[i].key == key && g_cv[i].t == t && g_cv[i].n == n && !memcmp(g_cv[i].s, s, n * 2)) return &g_cv[i];
    v = &g_cv[g_cvat++ % NCV]; if (v->b) { g_cvall -= v->w * v->h; wrt_free(v->b); wrt_free(v->s); memset(v, 0, sizeof *v); }
    if (g_cvall > 0x100000UL) for (i = 0; i < NCV; i++) if (g_cv[i].b) { g_cvall -= g_cv[i].w * g_cv[i].h; wrt_free(g_cv[i].b); wrt_free(g_cv[i].s); memset(&g_cv[i], 0, sizeof g_cv[i]); }
    ob = SelectObject(g_dc, GetStockObject(SYSTEM_FONT)); W = across(t, s, n) + 8 + t->over + t->h; W = (W + 63) & ~31; H = (t->tall + t->h + 7) & ~3; if (W > 16000 || H > 4000) { SelectObject(g_dc, ob); return NULL; }        /* 4 (one pixel) at the left, a quarter of the height above */
    if ((bm = CreateBitmap(W, H, 1, 1, NULL)) == NULL) { SelectObject(g_dc, ob); return NULL; }
    o = SelectObject(g_dc, bm); PatBlt(g_dc, 0, 0, W, H, WHITENESS); SetTextColor(g_dc, 0); SetBkMode(g_dc, TRANSPARENT); x = 4; for (i = 0; i < n; i += k) { k = run(t, s + i, n - i, &q); SelectObject(g_dc, q->b); TextOutW(g_dc, x, (t->h & ~3) + t->asc - q->asc, s + i, k); z.cx = 0; GetTextExtentPointW(g_dc, s + i, k, &z); x += z.cx; }
    SelectObject(g_dc, o); SelectObject(g_dc, ob); st = W / 8;
    v->w = W / 4; v->h = H / 4; v->b = (BYTE *)wrt_alloc((DWORD)v->w * v->h); v->s = (WCHAR *)wrt_alloc(n * 2 + 2); b = (BYTE *)wrt_alloc((DWORD)st * H);
    if (!v->b || !v->s || !b || !GetBitmapBits(bm, (LONG)st * H, b)) { DeleteObject(bm); wrt_free(b); wrt_free(v->b); wrt_free(v->s); memset(v, 0, sizeof *v); return NULL; }
    DeleteObject(bm); for (y = 0; y < H; y++) { const BYTE *r = b + (DWORD)y * st; BYTE *d = v->b + (DWORD)(y / 4) * v->w; for (x = 0; x < st; x++) { BYTE c = (BYTE)~r[x]; if (c) { d[2 * x] = (BYTE)(d[2 * x] + NB[c >> 4]); d[2 * x + 1] = (BYTE)(d[2 * x + 1] + NB[c & 15]); } } }
    wrt_free(b); memcpy(v->s, s, n * 2); v->n = n; v->key = key; v->t = t; g_cvall += v->w * v->h; return v;
}
static void levels(COLORREF c, float *l)                     /* 0 to 16 covered: how much of the colour */
{
    static const float G[4] = { 0.1469f, -0.8911f, 1.4644f, -0.3234f }; float f[3], lum, k; int i, j; f[0] = GetRValue(c) / 255.0f; f[1] = GetGValue(c) / 255.0f; f[2] = GetBValue(c) / 255.0f;
    lum = f[0] * 0.30f + f[1] * 0.59f + f[2] * 0.11f; k = 3 - 4 * lum; if (k < 0) k = 0; if (k > 1) k = 1;
    for (i = 0; i <= 16; i++) { float a = i / 16.0f; a = a * (k + 1) / (a * k + 1); for (j = 0; j < 3; j++) { float x = a + a * (1 - a) * ((G[0] * f[j] + G[1]) * a + (G[2] * f[j] + G[3])); l[i * 3 + j] = x < 0 ? 0 : x > 1 ? 1 : x; } }
}
static void lay(HDC dc, const BYTE *cov, int w, int hh, int x, int y, int even)         /* the colour of the texts, as much of it as is covered */
{
    COLORREF c = GetTextColor(dc); float l[51]; BITMAPINFOHEADER h; HBITMAP bm; HGDIOBJ o; BYTE *b; int st, i, k, x0 = 0, x1 = w, y0 = 0, y1 = hh; RECT r;
    if (GetClipBox(dc, &r) != ERROR) { if (x + x0 < r.left) x0 = r.left - x; if (y + y0 < r.top) y0 = r.top - y; if (x + x1 > r.right) x1 = r.right - x; if (y + y1 > r.bottom) y1 = r.bottom - y; } if (x0 >= x1 || y0 >= y1) return;
    if (even) for (i = 0; i <= 16; i++) l[i * 3] = l[i * 3 + 1] = l[i * 3 + 2] = i / 16.0f; else levels(c, l); st = ((x1 - x0) * 3 + 3) & ~3; if ((b = (BYTE *)wrt_alloc((DWORD)st * (y1 - y0))) == NULL) return; if ((bm = CreateCompatibleBitmap(dc, x1 - x0, y1 - y0)) == NULL) { wrt_free(b); return; }
    o = SelectObject(g_dc, bm); BitBlt(g_dc, 0, 0, x1 - x0, y1 - y0, dc, x + x0, y + y0, SRCCOPY); SelectObject(g_dc, o); memset(&h, 0, sizeof h); h.biSize = sizeof h; h.biWidth = x1 - x0; h.biHeight = y1 - y0; h.biPlanes = 1; h.biBitCount = 24;
    if (GetDIBits(g_dc, bm, 0, y1 - y0, b, (BITMAPINFO *)&h, DIB_RGB_COLORS)) {
        int q[3]; q[0] = GetBValue(c); q[1] = GetGValue(c); q[2] = GetRValue(c);
        for (i = y0; i < y1; i++) { const BYTE *a = cov + (DWORD)i * w; BYTE *d = b + (DWORD)(y1 - 1 - i) * st; for (k = x0; k < x1; k++) if (a[k]) { BYTE *p = d + (k - x0) * 3; const float *g = l + a[k] * 3; p[0] = (BYTE)(p[0] + (q[0] - p[0]) * g[2]); p[1] = (BYTE)(p[1] + (q[1] - p[1]) * g[1]); p[2] = (BYTE)(p[2] + (q[2] - p[2]) * g[0]); } }
        SetDIBitsToDevice(dc, x + x0, y + y0, x1 - x0, y1 - y0, 0, 0, 0, y1 - y0, b, (BITMAPINFO *)&h, DIB_RGB_COLORS);
    }
    DeleteObject(bm); wrt_free(b);
}
static void soft(HDC dc, const TXF *t, int x, int y, const WCHAR *s, int n) { CV *v = cover(t, s, n); if (v) lay(dc, v->b, v->w, v->h, x - 1, y + t->base - t->asc / 4 - (t->h & ~3) / 4, 0); }
/* what F draws in black on a field W x H of four times the size, laid on DC smooth; 0: this display has too few colours for it */
int tx_draw(HDC dc, int x, int y, int w, int h, void (*f)(HDC dc, void *p), void *p)
{
    HBITMAP bm; HGDIOBJ o; BYTE *b, *c; int W = (w * 4 + 31) & ~31, H = h * 4, st = W / 8, i, k, ok = 0; begin(); if (g_bits < 15 || W > 16000 || H > 4000 || (bm = CreateBitmap(W, H, 1, 1, NULL)) == NULL) { end(); return 0; }
    o = SelectObject(g_dc, bm); PatBlt(g_dc, 0, 0, W, H, WHITENESS); SetTextColor(g_dc, 0); f(g_dc, p); SelectObject(g_dc, o); b = (BYTE *)wrt_alloc((DWORD)st * H); c = (BYTE *)wrt_alloc((DWORD)(W / 4) * h);
    if (b && c && GetBitmapBits(bm, (LONG)st * H, b)) { for (i = 0; i < H; i++) for (k = 0; k < st; k++) { BYTE q = (BYTE)~b[(DWORD)i * st + k], *d = c + (DWORD)(i / 4) * (W / 4) + 2 * k; if (q) { d[0] = (BYTE)(d[0] + NB[q >> 4]); d[1] = (BYTE)(d[1] + NB[q & 15]); } } lay(dc, c, W / 4, h, x, y, 1); ok = 1; }
    wrt_free(b); wrt_free(c); DeleteObject(bm); end(); return ok;
}
void tx_out(HDC dc, TXF *t, int x, int y, const WCHAR *s, int n)          /* y: the upper edge of the line (t->lh high) */
{
    HGDIOBJ o; int i, k; const TXF *q; SIZE z; if (n <= 0) return; begin();
    if (t->soft) soft(dc, t, x, y, s, n);
    else { o = SelectObject(dc, t->f); for (i = 0; i < n; i += k) { k = run(t, s + i, n - i, &q); SelectObject(dc, q->f); TextOutW(dc, x, y + t->base - q->asc, s + i, k); z.cx = 0; GetTextExtentPointW(dc, s + i, k, &z); x += z.cx; } SelectObject(dc, o); }
    end();
}
void tx_end(void) { int i; if (!g_csok) return; for (i = 0; i < NTX; i++) { drop(&g_tx[i]); if (g_tx[i].f) DeleteObject(g_tx[i].f); if (g_tx[i].b) DeleteObject(g_tx[i].b); } memset(g_tx, 0, sizeof g_tx); if (g_dc) DeleteDC(g_dc); g_dc = NULL; }
