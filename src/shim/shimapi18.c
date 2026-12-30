/*
 * shimapi18.c - REXSHIM batch 18: text by glyph index
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Modern text stacks (Firefox's HarfBuzz + Skia, Qt, DirectWrite-less
 * Chromium) shape text themselves from the font's own tables and hand GDI
 * glyph indices: ExtTextOut(ETO_GLYPH_INDEX), GetGlyphOutline
 * (GGO_GLYPH_INDEX), GetCharWidthI, GetCharABCWidthsI, GetGlyphIndices.
 *
 *   Windows NT 3.1 / 3.5 / 3.51  know none of it: GDI takes characters only.
 *   Windows NT 4.0 / 95          draw by glyph index, but have no
 *                                GetGlyphIndices / GetCharWidthI /
 *                                GetCharABCWidthsI / GetTextExtentPointI.
 *
 * A TrueType font says which glyph each character has (its 'cmap' table,
 * readable with GetFontData on every one of these systems).  REXSHIM reads
 * it once per font and keeps both directions:
 *
 *   character -> glyph   GetGlyphIndices on every system without it
 *   glyph -> character   on NT 3.x a glyph-index call is turned back into
 *                        the character call the system has; the width calls
 *                        by index become width calls by character
 *
 * What cannot be done this way: a glyph no character maps to (ligatures,
 * contextual forms and other glyphs that only OpenType substitution
 * reaches).  On NT 3.x such a glyph is drawn as the font's default
 * character and measured like it - Latin, Greek and Cyrillic text is
 * unaffected, complex scripts are.
 *
 * A raster or vector font has no 'cmap'.  Windows numbers its glyphs by the
 * character's code in the font's code page (20h-FFh); a character it lacks is
 * FFFFh when asked for, else 1Fh.  Programs count on it: cairo asks
 * GetCharWidth32A for the width of such a glyph.  (REXSHIM gave the Unicode
 * value and never "not there": Pale Moon asked for the width of 2026h, the
 * one-character ellipsis of "Browse...", NT 3.1 has none, cairo took the font
 * and its reference surface for broken, and the next dialog ended the browser.)
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#include "rexggo.h"
#include "rexgtr.h"

#define REXAPI
#define RX_GDI_ERROR 0xFFFFFFFFUL

static FARPROC p18(const char *fn)
{
    HMODULE m = GetModuleHandleA("GDI32.DLL");
    if (!m) m = LoadLibraryA("GDI32.DLL");
    return m ? GetProcAddress(m, fn) : NULL;
}
static int nt3_18(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 4; }
static int pre2k_18(void) { DWORD v = GetVersion(); return (v & 0x80000000UL) || LOBYTE(LOWORD(v)) < 5; }

void *rexsh_dib_pre(HDC dc); void rexsh_dib_post(void *d);          /* shimapi17.c */

/* ------------------------------------------------------------------------ */
/*  the font cache                                                          */
/* ------------------------------------------------------------------------ */
typedef struct {
    WCHAR face[LF_FACESIZE]; LONG weight; BYTE italic, used, tt, cs;
    WORD defchar, first, last;
    WORD *u2g, *g2u;            /* 65536 entries each (BMP); without a cmap: u2g 1 there, 2 not; g2u 256, code -> character */
    DWORD stamp;
} RX18_FONT;
#define RX18_MAX 24
static RX18_FONT g_f[RX18_MAX];
static CRITICAL_SECTION g_cs; static LONG g_csi; static DWORD g_clock;
static void lock18(void)
{
    rexl_cs_once(&g_csi, &g_cs);
    EnterCriticalSection(&g_cs);
}
#define unlock18() LeaveCriticalSection(&g_cs)

#define BE16(p) ((WORD)(((p)[0] << 8) | (p)[1]))
#define BE32(p) (((DWORD)(p)[0] << 24) | ((DWORD)(p)[1] << 16) | ((DWORD)(p)[2] << 8) | (DWORD)(p)[3])

static void map18(RX18_FONT *f, DWORD ch, DWORD g)
{
    if (ch > 0xFFFF || g == 0 || g > 0xFFFF) return;
    f->u2g[ch] = (WORD)g;
    if (!f->g2u[g]) f->g2u[g] = (WORD)ch;
}
static void cmap4(RX18_FONT *f, const BYTE *t, DWORD len)
{
    DWORD segs, i, c;
    const BYTE *end, *start, *delta, *ro;
    if (len < 16) return;
    segs = BE16(t + 6) / 2;
    if (16 + segs * 8 > len) return;
    end = t + 14; start = end + segs * 2 + 2; delta = start + segs * 2; ro = delta + segs * 2;
    for (i = 0; i < segs; i++) {
        DWORD e = BE16(end + i * 2), s = BE16(start + i * 2), d = BE16(delta + i * 2), r = BE16(ro + i * 2);
        if (s > e) continue;
        for (c = s; c <= e && c != 0xFFFF; c++) {
            DWORD g;
            if (!r) g = (c + d) & 0xFFFF;
            else {
                const BYTE *p = ro + i * 2 + r + (c - s) * 2;
                if (p + 2 > t + len) break;
                g = BE16(p);
                if (g) g = (g + d) & 0xFFFF;
            }
            map18(f, c, g);
        }
    }
}
static void cmap12(RX18_FONT *f, const BYTE *t, DWORD len)
{
    DWORD n, i, c;
    if (len < 16) return;
    n = BE32(t + 12);
    if (16 + n * 12 > len) return;
    for (i = 0; i < n; i++) {
        const BYTE *g = t + 16 + i * 12;
        DWORD s = BE32(g), e = BE32(g + 4), g0 = BE32(g + 8);
        if (s > 0xFFFF) break;
        if (e > 0xFFFF) e = 0xFFFF;
        for (c = s; c <= e; c++) map18(f, c, g0 + (c - s));
    }
}
static void load18(RX18_FONT *f, HDC dc)
{
    typedef DWORD (WINAPI *PFD)(HDC, DWORD, DWORD, LPVOID, DWORD);
    PFD gfd = (PFD)p18("GetFontData");
    DWORD len, n, i, best = 0, boff = 0; int bscore = -1, symbol = 0; BYTE *t;
    f->tt = 0;
    if (!gfd) return;
    len = gfd(dc, 0x70616d63UL /* 'cmap' */, 0, NULL, 0);
    if (len == RX_GDI_ERROR || len < 4 || len > 0x400000UL) return;
    t = (BYTE *)HeapAlloc(GetProcessHeap(), 0, len);
    if (!t) return;
    if (gfd(dc, 0x70616d63UL, 0, t, len) != len) { HeapFree(GetProcessHeap(), 0, t); return; }
    n = BE16(t + 2);
    for (i = 0; i < n && 4 + (i + 1) * 8 <= len; i++) {
        const BYTE *r = t + 4 + i * 8;
        DWORD pid = BE16(r), eid = BE16(r + 2), off = BE32(r + 4); WORD fmt; int score = -1;
        if (off + 4 > len) continue;
        fmt = BE16(t + off);
        if (pid == 3 && eid == 10 && fmt == 12) score = 5;
        else if (pid == 3 && eid == 1 && fmt == 4) score = 4;
        else if (pid == 0 && fmt == 12) score = 3;
        else if (pid == 0 && fmt == 4) score = 2;
        else if (pid == 3 && eid == 0 && fmt == 4) score = 1;        /* symbol fonts: U+F0xx */
        if (score > bscore) { bscore = score; best = fmt; boff = off; symbol = (score == 1); }
    }
    if (bscore >= 0) {
        f->u2g = (WORD *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 65536 * sizeof(WORD));
        f->g2u = (WORD *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 65536 * sizeof(WORD));
        if (f->u2g && f->g2u) {
            if (best == 4) cmap4(f, t + boff, len - boff); else cmap12(f, t + boff, len - boff);
            if (symbol) {
                /* the system addresses a symbol font's glyphs as characters 0x20-0xFF too */
                DWORD c;
                for (c = 0x20; c < 0x100; c++) {
                    WORD g = f->u2g[0xF000 + c];
                    if (!g) continue;
                    if (!f->u2g[c]) f->u2g[c] = g;
                    f->g2u[g] = (WORD)c;          /* and back: the character the old GDI expects */
                }
            }
            f->tt = 1;
        } else {
            if (f->u2g) HeapFree(GetProcessHeap(), 0, f->u2g);
            if (f->g2u) HeapFree(GetProcessHeap(), 0, f->g2u);
            f->u2g = f->g2u = NULL;
        }
    }
    HeapFree(GetProcessHeap(), 0, t);
}
/* the cache entry of the font selected into dc (caller holds the lock) */
static RX18_FONT *font18(HDC dc)
{
    WCHAR face[LF_FACESIZE]; TEXTMETRICW tm; int i, victim = 0; RX18_FONT *f;
    face[0] = 0;
    if (!GetTextFaceW(dc, LF_FACESIZE, face) || !GetTextMetricsW(dc, &tm)) return NULL;
    for (i = 0; i < RX18_MAX; i++) {
        f = &g_f[i];
        if (f->used && f->weight == tm.tmWeight && f->italic == tm.tmItalic && f->cs == tm.tmCharSet && !lstrcmpW(f->face, face)) {
            f->stamp = ++g_clock;
            return f;
        }
    }
    for (i = 0; i < RX18_MAX; i++) {
        if (!g_f[i].used) { victim = i; break; }
        if (g_f[i].stamp < g_f[victim].stamp) victim = i;
    }
    f = &g_f[victim];
    if (f->u2g) HeapFree(GetProcessHeap(), 0, f->u2g);
    if (f->g2u) HeapFree(GetProcessHeap(), 0, f->g2u);
    memset(f, 0, sizeof *f);
    lstrcpyW(f->face, face); f->weight = tm.tmWeight; f->italic = tm.tmItalic; f->used = 1;
    f->defchar = tm.tmDefaultChar; f->first = tm.tmFirstChar; f->last = tm.tmLastChar; f->cs = tm.tmCharSet; f->stamp = ++g_clock;
    load18(f, dc);
    return f;
}
/* a bitmap font's characters: 1 there, 2 not (f->u2g is the table then) */
static int raster18(RX18_FONT *f, HDC dc, WCHAR c)
{
    typedef BOOL (WINAPI *P)(HDC, int, int, UINT, const RECT *, LPCWSTR, UINT, const INT *);
    P eto; HDC m; HBITMAP b; HGDIOBJ ob, of; BYTE a[2][32 * 4]; int k; RECT r; WCHAR t; WORD v = 1;
    if (!f->u2g) f->u2g = (WORD *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 65536 * sizeof(WORD));
    if (!f->u2g) return 1;
    if (f->u2g[c]) return f->u2g[c] == 1;
    eto = (P)p18("ExtTextOutW"); m = CreateCompatibleDC(NULL); b = CreateBitmap(32, 32, 1, 1, NULL);
    if (eto && m && b) {
        ob = SelectObject(m, b); of = SelectObject(m, GetCurrentObject(dc, OBJ_FONT));
        SetRect(&r, 0, 0, 32, 32);
        for (k = 0; k < 2; k++) {
            t = k ? 0xFFFE : c;                         /* U+FFFE is no character: the font's default one is drawn */
            memset(a[k], 0, sizeof a[k]);
            eto(m, 0, 0, 2 /* ETO_OPAQUE */, &r, &t, 1, NULL);
            GetBitmapBits(b, sizeof a[k], a[k]);
        }
        if (!memcmp(a[0], a[1], sizeof a[0])) v = 2;
        SelectObject(m, of); SelectObject(m, ob);
    }
    if (b) DeleteObject(b);
    if (m) DeleteDC(m);
    f->u2g[c] = v;
    return v == 1;
}
/* does the font of dc have this character? (shimapi148.c) */
int rexsh_font_has(HDC dc, WCHAR c)
{
    RX18_FONT *f; int r = 1;
    lock18();
    f = font18(dc);
    if (f) r = f->tt ? f->u2g[c] != 0 : raster18(f, dc, c);
    unlock18();
    return r;
}

/* the characters of a font without a cmap by their codes in its code page */
static void codes18(RX18_FONT *f)
{
    static const WORD cps[][2] = { { 0, 1252 }, { 77, 10000 }, { 128, 932 }, { 129, 949 }, { 134, 936 }, { 136, 950 }, { 161, 1253 }, { 162, 1254 },
                                   { 163, 1258 }, { 177, 1255 }, { 178, 1256 }, { 186, 1257 }, { 204, 1251 }, { 222, 874 }, { 238, 1250 } };
    UINT cp = CP_ACP; int i; char b; WCHAR w[2];
    if (f->g2u) return;
    f->g2u = (WORD *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 256 * sizeof(WORD));
    if (!f->g2u) return;
    if (f->cs == 255) cp = CP_OEMCP;
    for (i = 0; i < (int)(sizeof cps / sizeof cps[0]); i++) if (cps[i][0] == f->cs && IsValidCodePage(cps[i][1])) cp = cps[i][1];
    for (i = 0x20; i < 0x100; i++) {
        b = (char)i; w[0] = 0;
        if (i < 0x7F || f->cs == 2 /* SYMBOL_CHARSET */) f->g2u[i] = (WORD)i;
        else if (MultiByteToWideChar(cp, 0, &b, 1, w, 2) == 1) f->g2u[i] = w[0];
    }
}
/* the glyph of a character in such a font: its code; -1 the font lacks it */
static int code18(RX18_FONT *f, HDC dc, WCHAR c)
{
    int i;
    codes18(f);
    if (!f->g2u) return c < 0x100 ? c : -1;
    if (f->cs == 2 && c >= 0xF020 && c <= 0xF0FF) c = (WCHAR)(c & 0xFF);
    for (i = 0x20; i < 0x100 && f->g2u[i] != c; i++) ;
    if (i == 0x100) return -1;
    if (c == f->defchar || (c < 0x7F && c >= f->first && c <= f->last)) return i;     /* (the default character looks like one that is not there) */
    return raster18(f, dc, c) ? i : -1;
}

/* glyph index -> the character to give GDI instead */
static WCHAR g2u18(RX18_FONT *f, WORD g)
{
    if (!f) return (WCHAR)g;
    if (!f->tt) {
        if (g == 0x1F || g == 0xFFFF) return (WCHAR)f->defchar;
        codes18(f);
        return g < 0x100 && f->g2u && f->g2u[g] ? (WCHAR)f->g2u[g] : (WCHAR)g;
    }
    if (f->g2u[g]) return (WCHAR)f->g2u[g];
    return (WCHAR)f->defchar;
}
WCHAR rexsh_glyph_char(HDC dc, WORD g)
{
    WCHAR c;
    lock18(); c = g2u18(font18(dc), g); unlock18();
    return c;
}

/* ------------------------------------------------------------------------ */
/*  GetGlyphIndices (NT 3.x, NT 4.0, 95)                                     */
/* ------------------------------------------------------------------------ */
REXAPI DWORD WINAPI rex_GetGlyphIndicesW(HDC dc, LPCWSTR s, int n, LPWORD out, DWORD fl)
{
    typedef DWORD (WINAPI *P)(HDC, LPCWSTR, int, LPWORD, DWORD);
    P h = (P)p18("GetGlyphIndicesW");
    RX18_FONT *f; int i;
    if (h) return h(dc, s, n, out, fl);
    if (!s || !out || n < 0) return RX_GDI_ERROR;
    lock18();
    f = font18(dc);
    for (i = 0; i < n; i++) {
        if (f && f->tt) {
            WORD g = f->u2g[s[i]];
            out[i] = g ? g : (WORD)((fl & 1 /* GGI_MARK_NONEXISTING_GLYPHS */) ? 0xFFFF : f->u2g[f->defchar]);
        } else if (f) {
            /* not there and nobody wants to know: the character itself, which the text functions draw from
             * another font (shimapi148.c); below 100h it would be another glyph's number */
            int g = code18(f, dc, s[i]);
            out[i] = (WORD)(g >= 0 ? g : (fl & 1) ? 0xFFFF : s[i] > 0xFF ? s[i] : 0x1F);
        } else out[i] = s[i];
    }
    unlock18();
    return (DWORD)n;
}
REXAPI DWORD WINAPI rex_GetGlyphIndicesA(HDC dc, LPCSTR s, int n, LPWORD out, DWORD fl)
{
    typedef DWORD (WINAPI *P)(HDC, LPCSTR, int, LPWORD, DWORD);
    P h = (P)p18("GetGlyphIndicesA");
    WCHAR w[256]; LPWSTR b = w; DWORD r; int wn;
    if (h) return h(dc, s, n, out, fl);
    if (!s || !out || n < 0) return RX_GDI_ERROR;
    if (n > 256) b = (LPWSTR)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)n * sizeof(WCHAR));
    if (!b) return RX_GDI_ERROR;
    wn = MultiByteToWideChar(CP_ACP, 0, s, n, b, n);
    r = rex_GetGlyphIndicesW(dc, b, wn, out, fl);
    if (b != w) HeapFree(GetProcessHeap(), 0, b);
    return r;
}

/* ------------------------------------------------------------------------ */
/*  widths by glyph index (NT 3.x, NT 4.0, 95)                               */
/* ------------------------------------------------------------------------ */
int rexsh_fb_needed(HDC dc, const WCHAR *s, int n);                /* shimapi148.c: characters from another font */
int rexsh_fb_char(HDC dc, WCHAR c, int *w, ABC *abc);
int rexsh_fb_ansi(HDC dc, LPCSTR s, int n, WCHAR **w, int *wn);
BOOL rexsh_fb_out(HDC dc, int x, int y, UINT opt, const RECT *rc, const WCHAR *s, UINT n, const INT *dx);
static BOOL width18(HDC dc, WCHAR c, int *w)
{
    typedef BOOL (WINAPI *P)(HDC, UINT, UINT, LPINT);
    static P f32, fw;
    if (rexsh_fb_char(dc, c, w, NULL)) return TRUE;
    if (!f32) f32 = (P)p18("GetCharWidth32W");
    if (!fw) fw = (P)p18("GetCharWidthW");
    if (f32 && f32(dc, c, c, w)) return TRUE;
    return fw ? fw(dc, c, c, w) : FALSE;
}
/* a bitmap font made bold by GDI: each character's width holds the overhang, which counts once at the end of a text.
 * What a program adds up by glyph numbers are advances (measured on Windows 98: "release" is 42 wide, its letters 48) */
static int over18(HDC dc) { TEXTMETRICA t; return GetTextMetricsA(dc, &t) && !(t.tmPitchAndFamily & TMPF_TRUETYPE) ? (int)t.tmOverhang : 0; }
REXAPI BOOL WINAPI rex_GetCharWidthI(HDC dc, UINT first, UINT n, LPWORD gi, LPINT w)
{
    typedef BOOL (WINAPI *P)(HDC, UINT, UINT, LPWORD, LPINT);
    P h = (P)p18("GetCharWidthI");
    UINT i; int ov;
    if (h) return h(dc, first, n, gi, w);
    if (!w) return FALSE;
    ov = over18(dc);
    for (i = 0; i < n; i++) {
        WCHAR c = rexsh_glyph_char(dc, (WORD)(gi ? gi[i] : first + i));
        if (!width18(dc, c, &w[i])) w[i] = 0; else if (w[i] > ov) w[i] -= ov;
    }
    return TRUE;
}
REXAPI BOOL WINAPI rex_GetCharABCWidthsI(HDC dc, UINT first, UINT n, LPWORD gi, LPABC abc)
{
    typedef BOOL (WINAPI *P)(HDC, UINT, UINT, LPWORD, LPABC);
    typedef BOOL (WINAPI *PW)(HDC, UINT, UINT, LPABC);
    P h = (P)p18("GetCharABCWidthsI");
    PW aw = (PW)p18("GetCharABCWidthsW");
    UINT i; int ov;
    if (h) return h(dc, first, n, gi, abc);
    if (!abc) return FALSE;
    ov = over18(dc);
    for (i = 0; i < n; i++) {
        WCHAR c = rexsh_glyph_char(dc, (WORD)(gi ? gi[i] : first + i));
        if (rexsh_fb_char(dc, c, NULL, &abc[i])) continue;
        if (!aw || !aw(dc, c, c, &abc[i])) {            /* not a TrueType font: the plain width */
            int w = 0;
            width18(dc, c, &w);
            abc[i].abcA = 0; abc[i].abcB = (UINT)w; abc[i].abcC = w > ov ? -ov : 0;
        }
    }
    return TRUE;
}
BOOL WINAPI rex_GetTextExtentPoint32W(HDC dc, LPCWSTR s, int n, LPSIZE z);      /* shimapi148.c */
REXAPI BOOL WINAPI rex_GetTextExtentPointI(HDC dc, LPWORD gi, int n, LPSIZE sz)
{
    typedef BOOL (WINAPI *P)(HDC, LPWORD, int, LPSIZE);
    typedef BOOL (WINAPI *PW)(HDC, LPCWSTR, int, LPSIZE);
    P h = (P)p18("GetTextExtentPointI");
    PW ew = (PW)p18("GetTextExtentPoint32W");
    WCHAR w[256]; LPWSTR b = w; BOOL ok; int i;
    if (h) return h(dc, gi, n, sz);
    if (!sz || !gi || n < 0) return FALSE;
    if (!ew) ew = (PW)p18("GetTextExtentPointW");
    if (!ew) return FALSE;
    if (n > 256) b = (LPWSTR)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)n * sizeof(WCHAR));
    if (!b) return FALSE;
    for (i = 0; i < n; i++) b[i] = rexsh_glyph_char(dc, gi[i]);
    ok = rexsh_fb_needed(dc, b, n) ? rex_GetTextExtentPoint32W(dc, b, n, sz) : ew(dc, b, n, sz);
    if (b != w) HeapFree(GetProcessHeap(), 0, b);
    return ok;
}

/* ------------------------------------------------------------------------ */
/*  ExtTextOut (NT 3.x: no ETO_GLYPH_INDEX)                                  */
/* ------------------------------------------------------------------------ */
typedef BOOL (WINAPI *P_ETOW)(HDC, int, int, UINT, const RECT *, LPCWSTR, UINT, const INT *);
typedef BOOL (WINAPI *P_ETOA)(HDC, int, int, UINT, const RECT *, LPCSTR, UINT, const INT *);
#define RX_ETO_GLYPH_INDEX 0x0010
/* ETO_NUMERICSLOCAL, _NUMERICSLATIN, _IGNORELANGUAGE: which digits and whether the script engine looks at the
 * text.  NT 4.0 has no such engine and draws nothing when it is asked (seen: the text in Rufus's status bar) */
#define RX_ETO_SCRIPT 0x1C00
#define RX_ETO_KNOWN_NT3   0x0006          /* ETO_OPAQUE | ETO_CLIPPED */

REXAPI BOOL WINAPI rex_ExtTextOutW(HDC dc, int x, int y, UINT opt, const RECT *rc, LPCWSTR s, UINT n, const INT *dx);
REXAPI BOOL WINAPI rex_ExtTextOutA(HDC dc, int x, int y, UINT opt, const RECT *rc, LPCSTR s, UINT n, const INT *dx);
/* the opaque rectangle on a DIB section: in its own colour (shimapi17.c) */
int rexsh_dib_fill(HDC dc, const RECT *rc, COLORREF c);
static UINT opaque18(HDC dc, UINT opt, const RECT *rc) { return (opt & ETO_OPAQUE) && rc && rexsh_dib_fill(dc, rc, GetBkColor(dc)) ? opt & ~(UINT)ETO_OPAQUE : opt; }
void rexsh_text_now(HDC dc);            /* shimapi17.c: NT 3.5x does text later, a program that reads the section found none (Firefox 10: black bars) */
static BOOL eto_glyphs(HDC dc, int x, int y, UINT opt, const RECT *rc, const WORD *g, UINT n, const INT *dx)
{
    P_ETOW f = (P_ETOW)p18("ExtTextOutW");
    WCHAR w[256]; LPWSTR b = w; UINT i; BOOL ok; void *d; RX18_FONT *ft;
    if (!f) return FALSE;
    if (n > 256) b = (LPWSTR)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)n * sizeof(WCHAR));
    if (!b) return FALSE;
    lock18();
    ft = font18(dc);
    for (i = 0; i < n; i++) b[i] = g2u18(ft, g[i]);
    unlock18();
    opt = opaque18(dc, opt, rc);
    d = rexsh_dib_pre(dc);
    if (rexsh_fb_needed(dc, b, (int)n)) ok = rexsh_fb_out(dc, x, y, opt & RX_ETO_KNOWN_NT3, rc, b, n, dx);
    else ok = f(dc, x, y, opt & RX_ETO_KNOWN_NT3, rc, b, n, dx);
    rexsh_dib_post(d); if (n) rexsh_text_now(dc);
    if (b != w) HeapFree(GetProcessHeap(), 0, b);
    return ok;
}
/* ETO_PDY (Windows 2000): the distances are pairs - along the line and up
 * from it.  Older systems read the pairs as one distance per character, so
 * every second letter was drawn on top of the one before (measured on NT
 * 3.1: all text of the ReactOS RichEdit, whose USP10 always writes pairs -
 * Rufus's update policy).  Without vertical distances the pairs become plain
 * ones; with them each character is drawn at its place. */
#define RX_ETO_PDY 0x2000
static BOOL eto_pdy(HDC dc, int x, int y, UINT opt, const RECT *rc, const void *s, UINT n, const INT *dx, int wide)
{
    INT b[256], *p = b; UINT i, v = 0; BOOL ok = TRUE; int two = wide || (opt & RX_ETO_GLYPH_INDEX);
    opt &= ~(UINT)RX_ETO_PDY;
    if (!dx || !n) return wide ? rex_ExtTextOutW(dc, x, y, opt, rc, (LPCWSTR)s, n, NULL) : rex_ExtTextOutA(dc, x, y, opt, rc, (LPCSTR)s, n, NULL);
    for (i = 0; i < n; i++) if (dx[2 * i + 1]) v = 1;
    if (!v) {
        if (n > 256) p = (INT *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)n * sizeof(INT));
        if (!p) return FALSE;
        for (i = 0; i < n; i++) p[i] = dx[2 * i];
        ok = wide ? rex_ExtTextOutW(dc, x, y, opt, rc, (LPCWSTR)s, n, p) : rex_ExtTextOutA(dc, x, y, opt, rc, (LPCSTR)s, n, p);
        if (p != b) HeapFree(GetProcessHeap(), 0, p);
        return ok;
    }
    if (rc && (opt & 2 /* ETO_OPAQUE */)) rex_ExtTextOutW(dc, x, y, 2, rc, NULL, 0, NULL);
    opt &= ~(UINT)2;
    for (i = 0; i < n; i++) {
        const char *c = (const char *)s + (two ? 2 : 1) * i;
        if (!(wide ? rex_ExtTextOutW(dc, x, y, opt, rc, (LPCWSTR)c, 1, NULL) : rex_ExtTextOutA(dc, x, y, opt, rc, c, 1, NULL))) ok = FALSE;
        x += dx[2 * i]; y -= dx[2 * i + 1];
    }
    return ok;
}
static int before2000_18(void) { DWORD v = GetVersion(); return (v & 0x80000000UL) || LOBYTE(LOWORD(v)) < 5; }
REXAPI BOOL WINAPI rex_ExtTextOutW(HDC dc, int x, int y, UINT opt, const RECT *rc, LPCWSTR s, UINT n, const INT *dx)
{
    P_ETOW f = (P_ETOW)p18("ExtTextOutW");
    void *d; BOOL ok;
    if (!f) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    GTR("ExtTextOutW", dc, NULL, 7, x);
    if ((opt & RX_ETO_PDY) && before2000_18()) return eto_pdy(dc, x, y, opt, rc, s, n, dx, 1);
    if (nt3_18()) {
        if ((opt & RX_ETO_GLYPH_INDEX) && s) return eto_glyphs(dc, x, y, opt, rc, (const WORD *)s, n, dx);
        opt &= RX_ETO_KNOWN_NT3;           /* ETO_RTLREADING, ETO_PDY, ... are later additions */
    } else if (before2000_18()) opt &= ~(UINT)RX_ETO_SCRIPT;
    if (opt & ETO_OPAQUE) { UINT o = opaque18(dc, opt, rc); if (o != opt && (!s || !n)) return TRUE; opt = o; }
    d = rexsh_dib_pre(dc);
    if (s && n && n < 65536 && rexsh_fb_needed(dc, s, (int)n)) ok = rexsh_fb_out(dc, x, y, opt, rc, s, n, dx);
    else ok = f(dc, x, y, opt, rc, s, n, dx);
    rexsh_dib_post(d); if (n) rexsh_text_now(dc);
    return ok;
}
REXAPI BOOL WINAPI rex_ExtTextOutA(HDC dc, int x, int y, UINT opt, const RECT *rc, LPCSTR s, UINT n, const INT *dx)
{
    P_ETOA f = (P_ETOA)p18("ExtTextOutA");
    void *d; BOOL ok;
    if (!f) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    GTR("ExtTextOutA", dc, NULL, 7, x);
    if ((opt & RX_ETO_PDY) && before2000_18()) return eto_pdy(dc, x, y, opt, rc, s, n, dx, 0);
    if (nt3_18()) {
        /* with ETO_GLYPH_INDEX the "string" is an array of 16-bit glyph indices here too */
        if ((opt & RX_ETO_GLYPH_INDEX) && s) return eto_glyphs(dc, x, y, opt, rc, (const WORD *)s, n, dx);
        opt &= RX_ETO_KNOWN_NT3;
    } else if (before2000_18()) opt &= ~(UINT)RX_ETO_SCRIPT;
    if (opt & ETO_OPAQUE) { UINT o = opaque18(dc, opt, rc); if (o != opt && (!s || !n)) return TRUE; opt = o; }
    d = rexsh_dib_pre(dc);
    {   WCHAR *w; int wn;
        if (s && n && n < 65536 && rexsh_fb_ansi(dc, s, (int)n, &w, &wn)) { ok = rexsh_fb_out(dc, x, y, opt, rc, w, (UINT)wn, dx); HeapFree(GetProcessHeap(), 0, w); }
        else ok = f(dc, x, y, opt, rc, s, n, dx);
    }
    rexsh_dib_post(d); if (n) rexsh_text_now(dc);
    return ok;
}

/* ------------------------------------------------------------------------ */
/*  GetGlyphOutline                                                          */
/*    NT 3.x: no GGO_GLYPH_INDEX (0x80), no pictures with grey levels.       */
/*    Before 2000: no cubic curves (GGO_BEZIER), no GGO_UNHINTED (0x100) -   */
/*    dropped; the outline is then the hinted one.  See rexggo.h.            */
/* ------------------------------------------------------------------------ */
typedef DWORD (WINAPI *P_GGO)(HDC, UINT, UINT, LPGLYPHMETRICS, DWORD, LPVOID, const MAT2 *);
typedef struct { P_GGO f; HDC dc; UINT ch, more; const MAT2 *m; } GGO18;
static DWORD get18(void *ctx, UINT fmt, LPGLYPHMETRICS gm, DWORD cb, void *buf) { GGO18 *g = (GGO18 *)ctx; return g->f(g->dc, g->ch, fmt | g->more, gm, cb, buf, g->m); }
static DWORD ggo18(P_GGO f, HDC dc, UINT ch, UINT fmt, LPGLYPHMETRICS gm, DWORD cb, LPVOID buf, const MAT2 *m)
{
    MAT2 mc;                                            /* (98 refuses one in read-only memory: src/test/rodata.c) */
    UINT k = fmt & 0x7F; GGO18 g; DWORD r;
    if (m) { mc = *m; m = &mc; }
    g.f = f; g.dc = dc; g.ch = ch; g.more = fmt & 0x80; g.m = m;
    if (k == 3 && pre2k_18()) return rexggo_bezier(get18, &g, gm, cb, buf);
    if (k >= 4 && k <= 6 && nt3_18()) return rexggo_gray(get18, &g, k, gm, cb, buf);
    r = f(dc, ch, fmt, gm, cb, buf, m);
    if (r == RX_GDI_ERROR && k >= 4 && k <= 6 && pre2k_18() && !(buf && cb)) r = rexggo_gray(get18, &g, k, gm, cb, buf);
    return r;
}
REXAPI DWORD WINAPI rex_GetGlyphOutlineW(HDC dc, UINT ch, UINT fmt, LPGLYPHMETRICS gm, DWORD cb, LPVOID buf, const MAT2 *m)
{
    P_GGO f = (P_GGO)p18("GetGlyphOutlineW");
    if (!f) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return RX_GDI_ERROR; }
    if (pre2k_18()) fmt &= ~0x100U;
    if (nt3_18() && (fmt & 0x80)) { ch = rexsh_glyph_char(dc, (WORD)ch); fmt &= ~0x80U; }
    return ggo18(f, dc, ch, fmt, gm, cb, buf, m);
}
REXAPI DWORD WINAPI rex_GetGlyphOutlineA(HDC dc, UINT ch, UINT fmt, LPGLYPHMETRICS gm, DWORD cb, LPVOID buf, const MAT2 *m)
{
    P_GGO f = (P_GGO)p18("GetGlyphOutlineA");
    if (!f) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return RX_GDI_ERROR; }
    if (pre2k_18()) fmt &= ~0x100U;
    if (nt3_18() && (fmt & 0x80)) {
        /* a glyph index names a Unicode character: answer from the W function */
        P_GGO fw = (P_GGO)p18("GetGlyphOutlineW");
        if (!fw) return RX_GDI_ERROR;
        return ggo18(fw, dc, rexsh_glyph_char(dc, (WORD)ch), fmt & ~0x80U, gm, cb, buf, m);
    }
    return ggo18(f, dc, ch, fmt, gm, cb, buf, m);
}

/* Is `name` one of this file's functions that must replace the system's own
 * on this host?  (rexh_takeover() in rexhost.h mirrors this for install time.) */
/* GetFontData for the tables of OpenType's layout.  Uniscribe asks for GSUB,
 * GPOS and GDEF at every piece of text it shapes and keeps them only when they
 * are there.  A font of 1993 has none, and on NT 3.x every question goes to
 * CSRSS and back (measured on NT 3.1 while a product key was typed into the
 * setup of Office 2007: 27 000 changes of address space a second, minutes for
 * 25 letters in RichEdit).  That a font has no such table is remembered by its
 * handle until it is deleted. */
#define NOTAB18 32
static struct { HGDIOBJ f; DWORD none; } g_nt[NOTAB18]; static int g_ntn;
static DWORD layout18(DWORD tag) { return tag == 0x42555347UL ? 1 : tag == 0x534F5047UL ? 2 : tag == 0x46454447UL ? 4 : 0; }      /* 'GSUB', 'GPOS', 'GDEF' */
REXAPI DWORD WINAPI rex_GetFontData(HDC dc, DWORD tag, DWORD off, LPVOID buf, DWORD n)
{
    typedef DWORD (WINAPI *PFD)(HDC, DWORD, DWORD, LPVOID, DWORD);
    static PFD h; DWORD b = layout18(tag), r; HGDIOBJ f = NULL; int i;
    if (!h) h = (PFD)p18("GetFontData");
    if (!h) return RX_GDI_ERROR;
    if (b && (f = GetCurrentObject(dc, OBJ_FONT)) != NULL)
        for (i = 0; i < NOTAB18; i++) if (g_nt[i].f == f && (g_nt[i].none & b)) return RX_GDI_ERROR;
    r = h(dc, tag, off, buf, n);
    if (f && r == RX_GDI_ERROR && !off && !buf) {
        lock18();
        for (i = 0; i < NOTAB18 && g_nt[i].f != f; i++) ;
        if (i == NOTAB18) { i = g_ntn; g_ntn = (g_ntn + 1) % NOTAB18; g_nt[i].none = 0; g_nt[i].f = f; }
        g_nt[i].none |= b;
        unlock18();
    }
    return r;
}
void rexsh_font_gone(HGDIOBJ o)                          /* DeleteObject (shimapi17.c): its number may come back as another font */
{ int i; for (i = 0; i < NOTAB18; i++) if (g_nt[i].f == o) { g_nt[i].none = 0; g_nt[i].f = NULL; } }

int rexsh_glyph_override(const char *name)
{
    DWORD v = GetVersion();
    if (v & 0x80000000UL) return !rexl_ncmp(name, "GetGlyphOutlineA");       /* GGO_BEZIER */
    if (LOBYTE(LOWORD(v)) < 5 && (!rexl_ncmp(name, "ExtTextOutW") || !rexl_ncmp(name, "ExtTextOutA"))) return 1;   /* NT 4.0: ETO_PDY only */
    if (LOBYTE(LOWORD(v)) < 5 && (!rexl_ncmp(name, "GetGlyphOutlineW") || !rexl_ncmp(name, "GetGlyphOutlineA"))) return 1;
    if (LOBYTE(LOWORD(v)) == 3 && !rexl_ncmp(name, "GetFontData")) return 1;       /* CSRSS asked once for a table that is not there */
    return 0;
}
