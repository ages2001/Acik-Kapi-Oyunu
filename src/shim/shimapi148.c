/*
 * shimapi148.c - RetroExtender shim, batch 148: a character the font does not
 *                have, taken from another font (Windows NT 3.x and 4.0)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The bitmap fonts of NT 3.x (MS Sans Serif, MS Serif, System) hold the
 * characters 20h - FFh and nothing else, not even the bullet, the dash and
 * the quotes of the Windows character set (80h - 9Fh); its TrueType fonts
 * have little more, except Lucida Sans Unicode.  GDI draws the font's default
 * character - a bar or a box - for the rest.  Windows 2000 and later take
 * such a character from another font (font linking).  Measured on NT 3.1: the
 * bullets of Rufus's update policy were bars; on NT 4.0 SP1 those of Winamp's
 * setup.
 *
 * REXSHIM's text functions ask rexsh_fb_needed() for strings with characters
 * above 7Fh.  When the current font lacks one, the string is drawn in pieces:
 * what the font has with the font, the rest with the first of FACES that has
 * it, on the same base line, in the same size, weight and slant; measuring
 * functions add up the same widths.
 *
 * Does the font have it?  A TrueType font's 'cmap' table says so (the cache of
 * shimapi18.c); for a bitmap font the character is drawn into a small bitmap
 * and compared with one that no font has, once per font and character.
 *
 *   ExtTextOut, TextOut, DrawText            through shimapi18.c, 17, 22
 *   GetTextExtentPoint(32), GetTextExtentExPoint, GetCharWidth(32),
 *   GetCharABCWidths                         below
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI
int rexsh_font_has(HDC dc, WCHAR c);                                           /* shimapi18.c */

static FARPROC g148(const char *fn)
{
    HMODULE m = GetModuleHandleA("GDI32.DLL");
    if (!m) m = LoadLibraryA("GDI32.DLL");
    return m ? GetProcAddress(m, fn) : NULL;
}
static int nt3_148(void) { static int is = -1; if (is < 0) { DWORD v = GetVersion(); is = !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 5; } return is; }

/* invisible: nothing drawn, no width */
static int ghost148(WCHAR c) { return (c >= 0x200B && c <= 0x200F) || (c >= 0x202A && c <= 0x202E) || (c >= 0x2060 && c <= 0x2064) || c == 0xFEFF || (c >= 0xFE00 && c <= 0xFE0F); }
#define SUSPECT148(c) ((c) >= 0x100 || ((c) >= 0x80 && (c) < 0xA0))

static CRITICAL_SECTION g_cs148; static LONG volatile g_csi148;
static void lock148(void) { rexl_cs_once((long *)&g_csi148, &g_cs148); EnterCriticalSection(&g_cs148); }

static const WCHAR *const FACES[] = { L"Times New Roman", L"Courier New", L"Arial", L"Lucida Sans Unicode", L"DejaVu Sans", L"FreeSerif", L"WenQuanYi Zen Hei" };
#define NF148 ((int)(sizeof FACES / sizeof FACES[0]))
typedef struct { LOGFONTW lf; HFONT f; TEXTMETRICW tm; DWORD stamp; } FB148;
#define NC148 32
static FB148 g_fb148[NC148]; static DWORD g_ck148;
static HDC g_dc148;                                                              /* a DC to look at fonts in */
static struct { WCHAR c; BYTE roman, idx; } g_pick148[256];                    /* idx: 1 + the place in FACES, 255 none */

/* the font face number i like the current one lf; its metrics.  (locked) */
static FB148 *get148(int i, const LOGFONTW *like)
{
    LOGFONTW lf; int k, v = 0; HGDIOBJ o; WCHAR face[LF_FACESIZE];
    memset(&lf, 0, sizeof lf);
    lf.lfHeight = like->lfHeight; lf.lfWeight = like->lfWeight >= 600 ? FW_BOLD : FW_NORMAL; lf.lfItalic = like->lfItalic; lf.lfUnderline = like->lfUnderline; lf.lfStrikeOut = like->lfStrikeOut;
    lf.lfCharSet = DEFAULT_CHARSET; lf.lfOutPrecision = OUT_TT_PRECIS;
    lstrcpyW(lf.lfFaceName, FACES[i]);
    for (k = 0; k < NC148; k++) if (g_fb148[k].f && !memcmp(&g_fb148[k].lf, &lf, sizeof lf)) { g_fb148[k].stamp = ++g_ck148; return &g_fb148[k]; }
    for (k = 0; k < NC148; k++) { if (!g_fb148[k].f) { v = k; break; } if (g_fb148[k].stamp < g_fb148[v].stamp) v = k; }
    if (g_fb148[v].f) DeleteObject(g_fb148[v].f);
    memset(&g_fb148[v], 0, sizeof g_fb148[v]);
    if (!g_dc148) g_dc148 = CreateCompatibleDC(NULL);
    g_fb148[v].f = CreateFontIndirectW(&lf);
    if (!g_fb148[v].f || !g_dc148) return NULL;
    o = SelectObject(g_dc148, g_fb148[v].f);
    face[0] = 0; GetTextFaceW(g_dc148, LF_FACESIZE, face); GetTextMetricsW(g_dc148, &g_fb148[v].tm);
    SelectObject(g_dc148, o);
    if (lstrcmpiW(face, FACES[i])) { DeleteObject(g_fb148[v].f); memset(&g_fb148[v], 0, sizeof g_fb148[v]); return NULL; }      /* not on this machine */
    g_fb148[v].lf = lf; g_fb148[v].stamp = ++g_ck148;
    return &g_fb148[v];
}
/* the current font of dc as the model: 0, no fallback for it (turned text, symbols) */
static int like148(HDC dc, LOGFONTW *lf, TEXTMETRICW *tm)
{
    HGDIOBJ f = GetCurrentObject(dc, OBJ_FONT);
    if (!GetTextMetricsW(dc, tm) || tm->tmCharSet == SYMBOL_CHARSET || tm->tmCharSet == OEM_CHARSET) return 0;
    memset(lf, 0, sizeof *lf);
    if (f && GetObjectW(f, sizeof *lf, lf) && (lf->lfEscapement || lf->lfOrientation)) return 0;
    lf->lfHeight = -(tm->tmHeight - tm->tmInternalLeading);
    if (!lf->lfHeight) lf->lfHeight = -tm->tmHeight;
    lf->lfWeight = tm->tmWeight; lf->lfItalic = tm->tmItalic; lf->lfUnderline = tm->tmUnderlined; lf->lfStrikeOut = tm->tmStruckOut; lf->lfPitchAndFamily = tm->tmPitchAndFamily;
    return 1;
}
/* the fallback font for c (locked) */
static FB148 *pick148(WCHAR c, const LOGFONTW *lf)
{
    int fixed = !(lf->lfPitchAndFamily & 1 /* TMPF_FIXED_PITCH: set for a variable one */), roman = (lf->lfPitchAndFamily & 0xF0) == FF_ROMAN ? 1 : fixed ? 2 : 0;
    int h = (c ^ (c >> 8) ^ (roman * 85)) & 255, k, i; FB148 *b;
    if (g_pick148[h].idx && g_pick148[h].c == c && g_pick148[h].roman == roman) return g_pick148[h].idx == 255 ? NULL : get148(g_pick148[h].idx - 1, lf);
    for (k = -1; k < NF148; k++) {
        HGDIOBJ o; int has;
        i = k < 0 ? (roman == 1 ? 0 : roman == 2 ? 1 : 2) : k;
        if (k >= 0 && k < 2) continue;                                          /* (the serif and the fixed one only as first choice) */
        b = get148(i, lf);
        if (!b) continue;
        o = SelectObject(g_dc148, b->f); has = rexsh_font_has(g_dc148, c); SelectObject(g_dc148, o);
        if (has) { g_pick148[h].c = c; g_pick148[h].roman = (BYTE)roman; g_pick148[h].idx = (BYTE)(i + 1); return b; }
    }
    g_pick148[h].c = c; g_pick148[h].roman = (BYTE)roman; g_pick148[h].idx = 255;
    return NULL;
}
static int cw148(HDC dc, WCHAR c)
{
    typedef BOOL (WINAPI *P)(HDC, UINT, UINT, LPINT); static P f; int w = 0;
    if (!f) { f = (P)g148("GetCharWidth32W"); if (!f) f = (P)g148("GetCharWidthW"); }
    if (f && f(dc, c, c, &w)) return w;
    return 0;
}

/* is there a character in s that the font of dc lacks and another font has? */
int rexsh_fb_needed(HDC dc, const WCHAR *s, int n)
{
    int i, any = 0; LOGFONTW lf; TEXTMETRICW tm;
    if (!s || !nt3_148()) return 0;
    for (i = 0; i < n; i++) if (SUSPECT148(s[i])) { any = 1; break; }
    if (!any || !like148(dc, &lf, &tm)) return 0;
    for (; i < n; i++) if (SUSPECT148(s[i]) && !rexsh_font_has(dc, s[i])) {
        FB148 *b;
        if (ghost148(s[i])) return 1;
        lock148(); b = pick148(s[i], &lf); LeaveCriticalSection(&g_cs148);
        if (b) return 1;
    }
    return 0;
}
/* a piece of s from i on that one font draws: *f NULL, the font of dc; returns its end */
static int run148(HDC dc, const WCHAR *s, int i, int n, const LOGFONTW *lf, HFONT *f, int *asc, int *ghost)
{
    int k; FB148 *b = NULL, *q; int g = 0, miss = SUSPECT148(s[i]) && !rexsh_font_has(dc, s[i]);
    if (miss) { if (ghost148(s[i])) g = 1; else b = pick148(s[i], lf); }
    *ghost = g;
    for (k = i + 1; k < n; k++) {
        int m = SUSPECT148(s[k]) && !rexsh_font_has(dc, s[k]), gg = m && ghost148(s[k]);
        q = m && !gg ? pick148(s[k], lf) : NULL;
        if (gg != g || q != b) break;
    }
    *f = b ? b->f : NULL; if (b) *asc = b->tm.tmAscent;
    return k;
}
/* the advance of every character (adv may be NULL); returns the sum */
int rexsh_fb_width(HDC dc, const WCHAR *s, int n, INT *adv)
{
    LOGFONTW lf; TEXTMETRICW tm; int i, e, k, sum = 0, asc, gh; HFONT f; HGDIOBJ o = NULL;
    if (!like148(dc, &lf, &tm)) return 0;
    lock148();
    for (i = 0; i < n; i = e) {
        e = run148(dc, s, i, n, &lf, &f, &asc, &gh);
        if (f) o = SelectObject(g_dc148, f);
        for (k = i; k < e; k++) { int w = gh ? 0 : cw148(f ? g_dc148 : dc, s[k]); if (!gh && !f && tm.tmOverhang) w -= tm.tmOverhang; if (adv) adv[k] = w; sum += w; }
        if (f) SelectObject(g_dc148, o);
    }
    LeaveCriticalSection(&g_cs148);
    return sum + (n && tm.tmOverhang ? tm.tmOverhang : 0);
}
/* ExtTextOutW with fallback; the caller has asked rexsh_fb_needed() */
BOOL rexsh_fb_out(HDC dc, int x, int y, UINT opt, const RECT *rc, const WCHAR *s, UINT n, const INT *dx)
{
    typedef BOOL (WINAPI *P)(HDC, int, int, UINT, const RECT *, LPCWSTR, UINT, const INT *); static P eto;
    LOGFONTW lf; TEXTMETRICW tm; INT ab[256], *adv = ab; UINT ta; int i, e, k, total = 0, base, asc = 0, gh, bk; HFONT f; HGDIOBJ o; BOOL ok = TRUE; POINT cp;
    if (!eto) eto = (P)g148("ExtTextOutW");
    if (!eto || !like148(dc, &lf, &tm)) return FALSE;
    if (n > 256) adv = (INT *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)n * sizeof(INT));
    if (!adv) return FALSE;
    rexsh_fb_width(dc, s, (int)n, adv);
    if (dx) for (i = 0; i < (int)n; i++) adv[i] = dx[i];
    for (i = 0; i < (int)n; i++) total += adv[i];
    ta = GetTextAlign(dc);
    if (ta & TA_UPDATECP) { GetCurrentPositionEx(dc, &cp); x = cp.x; y = cp.y; }
    if ((ta & 6) == TA_CENTER) x -= total / 2; else if ((ta & 6) == TA_RIGHT) x -= total;
    base = (ta & TA_BASELINE) == TA_BASELINE ? y : (ta & TA_BOTTOM) ? y + tm.tmAscent - tm.tmHeight : y + tm.tmAscent;
    if ((opt & ETO_OPAQUE) && rc) eto(dc, x, y, ETO_OPAQUE, rc, L"", 0, NULL);
    opt &= ETO_CLIPPED;
    bk = GetBkMode(dc);
    SetTextAlign(dc, TA_LEFT | TA_TOP | TA_NOUPDATECP);
    if (bk == OPAQUE) {                                                           /* one background behind all pieces */
        RECT r; r.left = x; r.right = x + total; r.top = base - tm.tmAscent; r.bottom = r.top + tm.tmHeight;
        if ((opt & ETO_CLIPPED) && rc) { RECT q; if (IntersectRect(&q, &r, rc)) eto(dc, 0, 0, ETO_OPAQUE, &q, L"", 0, NULL); }
        else eto(dc, 0, 0, ETO_OPAQUE, &r, L"", 0, NULL);
        SetBkMode(dc, TRANSPARENT);
    }
    lock148();
    for (i = 0; i < (int)n; i = e) {
        int w = 0;
        e = run148(dc, s, i, (int)n, &lf, &f, &asc, &gh);
        for (k = i; k < e; k++) w += adv[k];
        if (!gh) {
            o = f ? SelectObject(dc, f) : NULL;
            if (!eto(dc, x, base - (f ? asc : tm.tmAscent), opt, rc, s + i, (UINT)(e - i), adv + i)) ok = FALSE;
            if (f) SelectObject(dc, o);
        }
        x += w;
    }
    LeaveCriticalSection(&g_cs148);
    if (bk == OPAQUE) SetBkMode(dc, bk);
    SetTextAlign(dc, ta);
    if (ta & TA_UPDATECP) MoveToEx(dc, x, y, NULL);
    if (adv != ab) HeapFree(GetProcessHeap(), 0, adv);
    return ok;
}

/* bytes of the Windows character set a bitmap font lacks: go the wide way */
static int ansi148(HDC dc, LPCSTR s, int n, WCHAR **w, int *wn)
{
    int i;
    *w = NULL;
    if (!s || n <= 0 || !nt3_148()) return 0;
    for (i = 0; i < n; i++) if ((BYTE)s[i] >= 0x80 && ((BYTE)s[i] < 0xA0 || GetACP() != 1252)) break;
    if (i == n) return 0;
    *w = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)n * sizeof(WCHAR));
    if (!*w) return 0;
    *wn = MultiByteToWideChar(CP_ACP, 0, s, n, *w, n);
    if (*wn == n && rexsh_fb_needed(dc, *w, n)) return 1;
    HeapFree(GetProcessHeap(), 0, *w); *w = NULL;
    return 0;
}
int rexsh_fb_ansi(HDC dc, LPCSTR s, int n, WCHAR **w, int *wn) { return ansi148(dc, s, n, w, wn); }    /* HeapFree *w after 1 */

/* ---- measuring ---- */
static BOOL extw148(HDC dc, LPCWSTR s, int n, LPSIZE z)
{
    typedef BOOL (WINAPI *P)(HDC, LPCWSTR, int, LPSIZE); static P f;
    if (!f) { f = (P)g148("GetTextExtentPoint32W"); if (!f) f = (P)g148("GetTextExtentPointW"); }
    if (!f) return FALSE;
    if (z && n > 0 && rexsh_fb_needed(dc, s, n)) { TEXTMETRICW tm; if (!GetTextMetricsW(dc, &tm)) return FALSE; z->cx = rexsh_fb_width(dc, s, n, NULL); z->cy = tm.tmHeight; return TRUE; }
    return f(dc, s, n, z);
}
static BOOL exta148(HDC dc, LPCSTR s, int n, LPSIZE z)
{
    typedef BOOL (WINAPI *P)(HDC, LPCSTR, int, LPSIZE); static P f; WCHAR *w; int wn; BOOL r;
    if (!f) { f = (P)g148("GetTextExtentPoint32A"); if (!f) f = (P)g148("GetTextExtentPointA"); }
    if (!f) return FALSE;
    if (z && ansi148(dc, s, n, &w, &wn)) { r = extw148(dc, w, wn, z); HeapFree(GetProcessHeap(), 0, w); return r; }
    return f(dc, s, n, z);
}
REXAPI BOOL WINAPI rex_GetTextExtentPoint32W(HDC dc, LPCWSTR s, int n, LPSIZE z) { return extw148(dc, s, n, z); }
REXAPI BOOL WINAPI rex_GetTextExtentPointW(HDC dc, LPCWSTR s, int n, LPSIZE z) { return extw148(dc, s, n, z); }
REXAPI BOOL WINAPI rex_GetTextExtentPoint32A(HDC dc, LPCSTR s, int n, LPSIZE z) { return exta148(dc, s, n, z); }
REXAPI BOOL WINAPI rex_GetTextExtentPointA(HDC dc, LPCSTR s, int n, LPSIZE z) { return exta148(dc, s, n, z); }
REXAPI BOOL WINAPI rex_GetTextExtentExPointW(HDC dc, LPCWSTR s, int n, int max, LPINT fit, LPINT dx, LPSIZE z)
{
    typedef BOOL (WINAPI *P)(HDC, LPCWSTR, int, int, LPINT, LPINT, LPSIZE); static P f;
    if (!f) f = (P)g148("GetTextExtentExPointW");
    if (n > 0 && rexsh_fb_needed(dc, s, n)) {
        INT ab[256], *a = n > 256 ? (INT *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)n * sizeof(INT)) : ab; int i, sum = 0, k = n; TEXTMETRICW tm;
        if (!a || !GetTextMetricsW(dc, &tm)) { if (a && a != ab) HeapFree(GetProcessHeap(), 0, a); return FALSE; }
        rexsh_fb_width(dc, s, n, a);
        for (i = 0; i < n; i++) { sum += a[i]; if (fit && sum > max && k == n) { k = i; } a[i] = sum; }
        if (fit) *fit = k;
        if (dx) for (i = 0; i < (fit ? k : n); i++) dx[i] = a[i];
        if (z) { z->cx = sum; z->cy = tm.tmHeight; }
        if (a != ab) HeapFree(GetProcessHeap(), 0, a);
        return TRUE;
    }
    if (!f || !f(dc, s, n, max, fit, dx, z)) return FALSE;
    /* the size is that of the whole string: NT 3.1 answers 0 x 0 when asked
     * with a limit of 0 (measured; GDI+ does, for text of several fonts) */
    return z && n > 0 && !z->cx && !z->cy ? extw148(dc, s, n, z) : TRUE;
}
REXAPI BOOL WINAPI rex_GetTextExtentExPointA(HDC dc, LPCSTR s, int n, int max, LPINT fit, LPINT dx, LPSIZE z)
{
    typedef BOOL (WINAPI *P)(HDC, LPCSTR, int, int, LPINT, LPINT, LPSIZE); static P f; WCHAR *w; int wn; BOOL r;
    if (!f) f = (P)g148("GetTextExtentExPointA");
    if (ansi148(dc, s, n, &w, &wn)) { r = rex_GetTextExtentExPointW(dc, w, wn, max, fit, dx, z); HeapFree(GetProcessHeap(), 0, w); return r; }
    return f ? f(dc, s, n, max, fit, dx, z) : FALSE;
}
/* one character: 1, it comes from another font (*w its width, *abc if wanted) */
int rexsh_fb_char(HDC dc, WCHAR c, int *w, ABC *abc)
{
    LOGFONTW lf; TEXTMETRICW tm; FB148 *b; HGDIOBJ o; int r = 0;
    if (!SUSPECT148(c) || !nt3_148() || rexsh_font_has(dc, c) || !like148(dc, &lf, &tm)) return 0;
    if (ghost148(c)) { if (w) *w = 0; if (abc) memset(abc, 0, sizeof *abc); return 1; }
    lock148();
    b = pick148(c, &lf);
    if (b) {
        int cw; ABC a; typedef BOOL (WINAPI *PW)(HDC, UINT, UINT, LPABC); static PW aw;
        if (!aw) aw = (PW)g148("GetCharABCWidthsW");
        o = SelectObject(g_dc148, b->f);
        cw = cw148(g_dc148, c);
        if (w) *w = cw;
        if (abc) { if (aw && aw(g_dc148, c, c, &a)) *abc = a; else { abc->abcA = 0; abc->abcB = (UINT)cw; abc->abcC = 0; } }
        SelectObject(g_dc148, o);
        r = 1;
    }
    LeaveCriticalSection(&g_cs148);
    return r;
}
static BOOL widths148(HDC dc, UINT a, UINT z, LPINT w, const char *fn)
{
    typedef BOOL (WINAPI *P)(HDC, UINT, UINT, LPINT); P f = (P)g148(fn); UINT c; BOOL r;
    if (!f) f = (P)g148("GetCharWidthW");
    r = f ? f(dc, a, z, w) : FALSE;
    if (r && w && z >= 0x80 && z - a < 4096) for (c = a < 0x80 ? 0x80 : a; c <= z && c <= 0xFFFF; c++) rexsh_fb_char(dc, (WCHAR)c, &w[c - a], NULL);
    return r;
}
REXAPI BOOL WINAPI rex_GetCharWidth32W(HDC dc, UINT a, UINT z, LPINT w) { return widths148(dc, a, z, w, "GetCharWidth32W"); }
REXAPI BOOL WINAPI rex_GetCharWidthW(HDC dc, UINT a, UINT z, LPINT w) { return widths148(dc, a, z, w, "GetCharWidthW"); }
REXAPI BOOL WINAPI rex_GetCharABCWidthsW(HDC dc, UINT a, UINT z, LPABC w)
{
    typedef BOOL (WINAPI *P)(HDC, UINT, UINT, LPABC); static P f; UINT c; BOOL r;
    if (!f) f = (P)g148("GetCharABCWidthsW");
    r = f ? f(dc, a, z, w) : FALSE;
    if (r && w && z >= 0x80 && z - a < 4096) for (c = a < 0x80 ? 0x80 : a; c <= z && c <= 0xFFFF; c++) rexsh_fb_char(dc, (WCHAR)c, NULL, &w[c - a]);
    return r;
}

/* these take the place of the system's on NT 3.x and 4.0 (rexhost.h rexh_fback) */
int rexsh_fback_override(const char *name)
{
    static const char *const n[] = { "GetTextExtentPoint32W", "GetTextExtentPoint32A", "GetTextExtentPointW", "GetTextExtentPointA", "GetTextExtentExPointW", "GetTextExtentExPointA",
                                     "GetCharWidth32W", "GetCharWidthW", "GetCharABCWidthsW", "TextOutW", "TextOutA", "DrawTextW", "DrawTextA",
                                     "CreateFontIndirectW", "CreateFontIndirectA", "CreateFontW", "CreateFontA" /* shimapi149.c */ };
    int i;
    if (GetVersion() & 0x80000000UL) return !rexl_ncmp(name, "CreateFontIndirectA") || !rexl_ncmp(name, "CreateFontA");      /* Tahoma and the like on Windows 9x (../uni/uniface.h; the *W ones are REXUNI's) */
    if (LOBYTE(LOWORD(GetVersion())) == 5) { for (i = (int)(sizeof n / sizeof n[0]) - 4; i < (int)(sizeof n / sizeof n[0]); i++) if (!rexl_ncmp(name, n[i])) return 1; return 0; }      /* 2000, XP: the names of fonts */
    if (!nt3_148()) return 0;
    for (i = 0; i < (int)(sizeof n / sizeof n[0]); i++) if (!rexl_ncmp(name, n[i])) return 1;
    return 0;
}
