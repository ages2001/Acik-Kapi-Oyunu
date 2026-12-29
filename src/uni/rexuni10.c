/*
 * rexuni10.c - REXUNI.DLL batch 10: upper and lower case, character types and
 *              the comparison of texts, for all of Unicode
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * kernel32  LCMapStringW GetStringTypeW GetStringTypeExW CompareStringW
 *           lstrcmpW lstrcmpiW
 * user32    CharUpperW CharLowerW CharUpperBuffW CharLowerBuffW IsCharAlphaW
 *           IsCharAlphaNumericW IsCharUpperW IsCharLowerW
 *
 * Windows 95 has these for the characters of its ANSI code page only, and its
 * own *W functions are stubs.  A program written for Unicode asks for every
 * letter there is (an editor that marks words, a search without case), and
 * texts longer than a conversion buffer compared as equal.  Tables: unitab.h.
 */
#include <windows.h>
#include "rex.h"
#include "rexlegacy.h"
#include "unitab.h"
#include "unifit.h"

#define U
#define N_CASE (int)(sizeof UT_CASE / sizeof UT_CASE[0])
#define N_TYPE (int)(sizeof UT_TYPE / sizeof UT_TYPE[0])

static WCHAR low10(WCHAR c)
{
    int a = 0, b = N_CASE - 1;
    if (c < 0x80) return (WCHAR)(c >= 'A' && c <= 'Z' ? c + 32 : c);
    while (a < b) { int m = (a + b + 1) / 2; if (UT_CASE[m].c <= c) a = m; else b = m - 1; }
    /* (runs of step 2 lie between each other in a few places: the one before may hold it too) */
    for (b = a; b >= 0 && b > a - 4; b--) {
        unsigned d = (unsigned)c - UT_CASE[b].c;
        if (UT_CASE[b].c <= c && d % UT_CASE[b].step == 0 && d / UT_CASE[b].step < UT_CASE[b].n) return (WCHAR)(c + UT_CASE[b].d);
    }
    return c;
}
/* the other way: the runs are not in the order of the lower case letters, so
 * a small table of first letters is made once */
static WCHAR up10(WCHAR c)
{
    static WORD ix[N_CASE]; static LONG ready; int a, b, i, j;
    if (c < 0x80) return (WCHAR)(c >= 'a' && c <= 'z' ? c - 32 : c);
    if (!ready) {
        WORD t[N_CASE];
        for (i = 0; i < N_CASE; i++) {
            long l = UT_CASE[i].c + UT_CASE[i].d;
            for (j = i; j > 0 && UT_CASE[t[j - 1]].c + UT_CASE[t[j - 1]].d > l; j--) t[j] = t[j - 1];
            t[j] = (WORD)i;
        }
        memcpy(ix, t, sizeof ix); ready = 1;
    }
    a = 0; b = N_CASE - 1;
    while (a < b) { int m = (a + b + 1) / 2; if (UT_CASE[ix[m]].c + UT_CASE[ix[m]].d <= (long)c) a = m; else b = m - 1; }
    for (b = a; b >= 0 && b > a - 4; b--) {
        long f = UT_CASE[ix[b]].c + UT_CASE[ix[b]].d, d = (long)c - f;
        if (d >= 0 && d % UT_CASE[ix[b]].step == 0 && d / UT_CASE[ix[b]].step < UT_CASE[ix[b]].n) return (WCHAR)(c - UT_CASE[ix[b]].d);
    }
    return c;
}
static WORD type10(WCHAR c)
{
    int a = 0, b = N_TYPE - 1; WORD t;
    while (a < b) { int m = (a + b + 1) / 2; if (UT_TYPE[m].c <= c) a = m; else b = m - 1; }
    t = UT_TYPE[a].t;
    if (t & 0x8000) { t &= 0x7FFF; if ((c - UT_TYPE[a].c) & 1) t ^= C1_UPPER | C1_LOWER; }
    return t;
}
static int len10(LPCWSTR s) { int n = 0; while (s[n]) n++; return n; }
static int res10(const void *p) { return ((ULONG_PTR)p >> 16) == 0; }

U LPWSTR WINAPI rexu_CharUpperW(LPWSTR s)
{
    LPWSTR p = s;
    if (res10(s)) return (LPWSTR)(ULONG_PTR)up10((WCHAR)(ULONG_PTR)s);
    for (; *p; p++) *p = up10(*p);
    return s;
}
U LPWSTR WINAPI rexu_CharLowerW(LPWSTR s)
{
    LPWSTR p = s;
    if (res10(s)) return (LPWSTR)(ULONG_PTR)low10((WCHAR)(ULONG_PTR)s);
    for (; *p; p++) *p = low10(*p);
    return s;
}
U DWORD WINAPI rexu_CharUpperBuffW(LPWSTR s, DWORD n) { DWORD i; for (i = 0; s && i < n; i++) s[i] = up10(s[i]); return s ? n : 0; }
U DWORD WINAPI rexu_CharLowerBuffW(LPWSTR s, DWORD n) { DWORD i; for (i = 0; s && i < n; i++) s[i] = low10(s[i]); return s ? n : 0; }
U BOOL WINAPI rexu_IsCharAlphaW(WCHAR c) { return (type10(c) & C1_ALPHA) != 0; }
U BOOL WINAPI rexu_IsCharAlphaNumericW(WCHAR c) { return (type10(c) & (C1_ALPHA | C1_DIGIT)) != 0; }
U BOOL WINAPI rexu_IsCharUpperW(WCHAR c) { return (type10(c) & C1_UPPER) != 0; }
U BOOL WINAPI rexu_IsCharLowerW(WCHAR c) { return (type10(c) & C1_LOWER) != 0; }

/* CT_CTYPE2 and 3 of a character outside the ANSI code page, by its block */
static WORD type2_10(WCHAR c, WORD t)
{
    if ((c >= 0x590 && c < 0x700) || (c >= 0xFB1D && c < 0xFE00) || (c >= 0xFE70 && c < 0xFF00)) {
        if (t & C1_ALPHA) return C2_RIGHTTOLEFT;
        return (WORD)(c >= 0x660 && c <= 0x669 ? C2_ARABICNUMBER : t & C1_DEFINED ? C2_OTHERNEUTRAL : 0);
    }
    if (t & C1_DIGIT) return C2_EUROPENUMBER;
    if (t & C1_SPACE) return (WORD)(c == 0x2029 ? C2_BLOCKSEPARATOR : C2_WHITESPACE);
    if (t & C1_ALPHA) return C2_LEFTTORIGHT;
    return (WORD)(t & C1_DEFINED ? C2_OTHERNEUTRAL : 0);
}
static WORD type3_10(WCHAR c, WORD t)
{
    WORD r = 0;
    if (t & C1_ALPHA) r |= C3_ALPHA;
    if (c >= 0x300 && c < 0x370) r |= C3_NONSPACING | C3_DIACRITIC;
    if ((c >= 0x3041 && c <= 0x3094) || c == 0x309D || c == 0x309E) r |= C3_HIRAGANA | C3_FULLWIDTH;
    if (c >= 0x30A1 && c <= 0x30FE) r |= C3_KATAKANA | C3_FULLWIDTH;
    if (c >= 0xFF66 && c <= 0xFF9F) r |= C3_KATAKANA | C3_HALFWIDTH;
    if (c >= 0xFF01 && c <= 0xFF5E) r |= C3_FULLWIDTH;
    if ((c >= 0x4E00 && c <= 0x9FFF) || (c >= 0x3400 && c <= 0x4DBF) || (c >= 0xF900 && c <= 0xFAFF)) r = C3_IDEOGRAPH | C3_ALPHA | C3_FULLWIDTH;
    if ((t & C1_PUNCT) && !r) r = C3_SYMBOL;
    return r;
}
U BOOL WINAPI rexu_GetStringTypeW(DWORD t, LPCWSTR s, int n, LPWORD out)
{
    int i;
    if (!s || !out || !n || (t != CT_CTYPE1 && t != CT_CTYPE2 && t != CT_CTYPE3)) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (n < 0) n = len10(s) + 1;
    for (i = 0; i < n; i++) {
        WCHAR c = s[i], back = 0; WORD v = 0; char a[4]; int l; BOOL bad = FALSE;
        if (t == CT_CTYPE1) { out[i] = type10(c); continue; }
        l = WideCharToMultiByte(CP_ACP, 0, &c, 1, a, sizeof a, NULL, &bad);
        if (l > 0 && !bad && MultiByteToWideChar(CP_ACP, 0, a, l, &back, 1) == 1 && back == c && GetStringTypeA(LOCALE_USER_DEFAULT, t, a, l, &v)) out[i] = v;
        else out[i] = t == CT_CTYPE2 ? type2_10(c, type10(c)) : type3_10(c, type10(c));
    }
    return TRUE;
}
U BOOL WINAPI rexu_GetStringTypeExW(LCID lc, DWORD type, LPCWSTR s, int n, LPWORD out) { (void)lc; return rexu_GetStringTypeW(type, s, n, out); }

/* can the text go through the ANSI code page and back? */
static int ansi10(LPCWSTR s, int n)
{
    char a[4]; WCHAR b; int i, l; BOOL bad;
    for (i = 0; i < n; i++) {
        if (s[i] < 0x80) continue;
        bad = FALSE;
        l = WideCharToMultiByte(CP_ACP, 0, s + i, 1, a, sizeof a, NULL, &bad);
        if (l <= 0 || bad || MultiByteToWideChar(CP_ACP, 0, a, l, &b, 1) != 1 || b != s[i]) return 0;
    }
    return 1;
}
/* ---- text on the screen: a character that looks like it (unifit.h) -------- */
static const struct { WORD a, b; char c; } FIT10[] = {
    {0x2000, 0x200A, ' '}, {0x2010, 0x2015, '-'}, {0x2018, 0x201B, '\''}, {0x201C, 0x201F, '"'}, {0x2022, 0x2023, '*'}, {0x2024, 0x2026, '.'},
    {0x202F, 0x202F, ' '}, {0x2032, 0x2032, '\''}, {0x2033, 0x2033, '"'}, {0x2039, 0x2039, '<'}, {0x203A, 0x203A, '>'}, {0x2043, 0x2043, '-'},
    {0x2044, 0x2044, '/'}, {0x205F, 0x205F, ' '}, {0x2190, 0x2190, '<'}, {0x2191, 0x2191, '^'}, {0x2192, 0x2192, '>'}, {0x2193, 0x2193, 'v'},
    {0x21D0, 0x21D0, '<'}, {0x21D2, 0x21D2, '>'}, {0x2212, 0x2212, '-'}, {0x2215, 0x2215, '/'}, {0x2217, 0x2219, '*'}, {0x221A, 0x221A, 'v'},
    {0x2223, 0x2223, '|'}, {0x2236, 0x2236, ':'}, {0x223C, 0x223C, '~'}, {0x2264, 0x2264, '<'}, {0x2265, 0x2265, '>'}, {0x2500, 0x2501, '-'},
    {0x2502, 0x2503, '|'}, {0x250C, 0x254B, '+'}, {0x2550, 0x2550, '='}, {0x2551, 0x2551, '|'}, {0x2552, 0x256C, '+'}, {0x2588, 0x2593, '#'},
    {0x25A0, 0x25AB, '#'}, {0x25B2, 0x25B5, '^'}, {0x25B6, 0x25BB, '>'}, {0x25BC, 0x25BF, 'v'}, {0x25C0, 0x25C5, '<'}, {0x25C6, 0x25C9, '*'},
    {0x25CB, 0x25CB, 'o'}, {0x25CF, 0x25CF, '*'}, {0x25E6, 0x25E6, 'o'}, {0x2605, 0x2606, '*'}, {0x2610, 0x2612, '#'}, {0x2713, 0x2714, 'v'},
    {0x2715, 0x2718, 'x'}, {0x274C, 0x274C, 'x'}, {0x274E, 0x274E, 'x'}, {0x2795, 0x2795, '+'}, {0x2796, 0x2796, '-'}, {0x27A1, 0x27A1, '>'},
    {0x2B05, 0x2B05, '<'}, {0x2B06, 0x2B06, '^'}, {0x2B07, 0x2B07, 'v'}, {0x3000, 0x3000, ' '}
};
WCHAR rexu_fit(WCHAR c)
{
    int a = 0, b = (int)(sizeof FIT10 / sizeof FIT10[0]) - 1;
    if (c < 0x80 || ansi10(&c, 1)) return c;
    if (c >= 0xFF01 && c <= 0xFF5E) return (WCHAR)(c - 0xFEE0);    /* the fullwidth forms */
    while (a < b) { int m = (a + b + 1) / 2; if (FIT10[m].a <= c) a = m; else b = m - 1; }
    return c >= FIT10[a].a && c <= FIT10[a].b ? (WCHAR)(BYTE)FIT10[a].c : c;
}
/* The bitmap fonts of Windows 95 and 98 (MS Sans Serif, that of every dialog, button and menu) draw a bar for the
 * dots, quotation marks and dashes of typography, which the code page has: "Browse|", "Installing Firefox|" (Mozilla's
 * set-ups).  On buttons, labels and in menus, where a text is only shown, the plain characters stand for them.  Asked of
 * the font itself: such a character looks like its sign for characters it has not. */
static int bar10(WCHAR c)
{
    static signed char known[8]; static const WCHAR T[8] = { 0x2018, 0x2019, 0x201C, 0x201D, 0x2013, 0x2014, 0x2026, 0x2022 };
    int k, i, same = 1; char a[4]; HDC s, d; HBITMAP b; HFONT f; HGDIOBJ ob, of; TEXTMETRICA tm; SIZE z1, z2; DWORD e;
    for (k = 0; k < 8 && T[k] != c; k++) ;
    if (k == 8) return 0;
    if (known[k]) return known[k] > 0;
    e = GetLastError();
    if (WideCharToMultiByte(CP_ACP, 0, &c, 1, a, sizeof a, NULL, NULL) != 1) { known[k] = -1; SetLastError(e); return 0; }
    s = GetDC(NULL); d = CreateCompatibleDC(s); ReleaseDC(NULL, s); b = CreateBitmap(48, 24, 1, 1, NULL);
    f = CreateFontA(-11, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, "MS Sans Serif");
    if (d && b && f) {
        ob = SelectObject(d, b); of = SelectObject(d, f); a[1] = 0;
        if (!GetTextMetricsA(d, &tm) || (tm.tmPitchAndFamily & TMPF_TRUETYPE)) same = 0;
        else {
            a[1] = (char)tm.tmDefaultChar;
            if (!GetTextExtentPointA(d, a, 1, &z1) || !GetTextExtentPointA(d, a + 1, 1, &z2) || z1.cx != z2.cx) same = 0;
            PatBlt(d, 0, 0, 48, 24, WHITENESS); TextOutA(d, 0, 0, a, 1); TextOutA(d, 24, 0, a + 1, 1);
            for (i = 0; same && i < 24 * 20; i++) if (GetPixel(d, i % 24, i / 24) != GetPixel(d, 24 + i % 24, i / 24)) same = 0;
        }
        SelectObject(d, ob); SelectObject(d, of);
    } else same = 0;
    if (f) DeleteObject(f);
    if (b) DeleteObject(b);
    if (d) DeleteDC(d);
    known[k] = (signed char)(same ? 1 : -1); SetLastError(e);
    return same;
}
/* s, or a copy of it in b (cap characters) with plain ones */
LPCWSTR rexu_plain(LPCWSTR s, WCHAR *b, int cap)
{
    int i, o = 0, hit = 0;
    if (!s || !((ULONG_PTR)s >> 16)) return s;
    for (i = 0; s[i]; i++) if (s[i] >= 0x2013 && s[i] <= 0x2026 && bar10(s[i])) hit = 1;
    if (!hit || i * 3 >= cap) return s;
    for (i = 0; s[i]; i++) {
        WCHAR c = s[i];
        if (c < 0x2013 || c > 0x2026 || !bar10(c)) b[o++] = c;
        else if (c == 0x2026) { b[o++] = '.'; b[o++] = '.'; b[o++] = '.'; }
        else b[o++] = c <= 0x2014 ? '-' : c <= 0x2019 ? '\'' : c <= 0x201D ? '"' : 0xB7;
    }
    b[o] = 0;
    return b;
}
int rexu_fit_a(LPCWSTR w, int n, char *a, int cb)
{
    BOOL bad = FALSE; int k = WideCharToMultiByte(CP_ACP, 0, w, n, a, cb, NULL, &bad), i; WCHAR *t;
    if (!bad) return k;
    if (n < 0) n = len10(w) + 1;
    t = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)n * sizeof(WCHAR));
    if (!t) return k;
    for (i = 0; i < n; i++) t[i] = rexu_fit(w[i]);
    k = WideCharToMultiByte(CP_ACP, 0, t, n, a, cb, NULL, NULL);
    HeapFree(GetProcessHeap(), 0, t);
    return k;
}

#define LC10_CASE   0x01000300UL         /* LCMAP_LOWERCASE | LCMAP_UPPERCASE | LCMAP_LINGUISTIC_CASING */
#define LC10_KEY    0x00000400UL
#define LC10_REV    0x00000800UL
U int WINAPI rexu_LCMapStringW(LCID lc, DWORD f, LPCWSTR s, int n, LPWSTR d, int nd)
{
    int i, tr; char *a, *b; int la, r;
    if (!s || !n || nd < 0 || (nd && !d)) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    if (n < 0) n = len10(s) + 1;
    if (!(f & LC10_KEY) && !(f & ~(LC10_CASE | LC10_REV))) {       /* one character for one */
        if (!nd) return n;
        if (nd < n) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; }
        i = PRIMARYLANGID(LANGIDFROMLCID(lc == LOCALE_USER_DEFAULT || !lc ? GetUserDefaultLCID() : lc));
        tr = (f & 0x01000000UL) && (i == 0x1F || i == 0x2C);       /* Turkish, Azerbaijani: only when asked for */
        for (i = 0; i < n; i++) {
            WCHAR c = s[i];
            if (f & 0x200) c = (WCHAR)(tr && c == 'i' ? 0x130 : tr && c == 0x131 ? 'I' : up10(c));
            else if (f & 0x100) c = (WCHAR)(tr && c == 'I' ? 0x131 : tr && c == 0x130 ? 'i' : low10(c));
            d[i] = (f & LC10_REV) ? (WCHAR)((c << 8) | (c >> 8)) : c;
        }
        return n;
    }
    /* sort keys, widths and the like: the system's, by way of the code page */
    a = (char *)LocalAlloc(LPTR, (UINT)n * 2 + 2);
    if (!a) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return 0; }
    la = WideCharToMultiByte(CP_ACP, 0, s, n, a, n * 2, NULL, NULL);
    r = la ? LCMapStringA(lc, f & ~0x01000000UL, a, la, NULL, 0) : 0;
    b = r > 0 ? (char *)LocalAlloc(LPTR, (UINT)r + (UINT)n * 3 + 4) : NULL;
    if (b) r = LCMapStringA(lc, f & ~0x01000000UL, a, la, b, r); else r = 0;
    if (r > 0 && (f & LC10_KEY)) {
        /* characters the code page does not have are '?' for the system: they
         * follow its key by number, so that different texts keep different keys */
        if (!ansi10(s, n)) {
            int k = r > 0 && !b[r - 1] ? r - 1 : r;
            b[k++] = 1;
            for (i = 0; i < n; i++) if (s[i] >= 0x80 && !ansi10(s + i, 1)) {
                WCHAR c = (f & 1 /* NORM_IGNORECASE */) ? low10(s[i]) : s[i];
                b[k++] = (char)(2 + (c >> 10)); b[k++] = (char)(2 + ((c >> 5) & 31)); b[k++] = (char)(2 + (c & 31));
            }
            b[k++] = 0; r = k;
        }
        if (nd) { if (r > nd) { SetLastError(ERROR_INSUFFICIENT_BUFFER); r = 0; } else memcpy(d, b, (size_t)r); }
    } else if (r > 0) {
        i = MultiByteToWideChar(CP_ACP, 0, b, r, nd ? d : NULL, nd);
        if (nd && !i) SetLastError(ERROR_INSUFFICIENT_BUFFER);
        r = i;
        if (nd && (f & LC10_REV)) for (i = 0; i < r; i++) d[i] = (WCHAR)((d[i] << 8) | (d[i] >> 8));
    }
    if (b) LocalFree(b);
    LocalFree(a);
    return r;
}

/* The place where two texts begin to differ is looked for here, the system
 * says how the characters from there on compare (its rules: accents after
 * letters, small before capital).  A character the code page does not have
 * is ordered by its number, its case last. */
#define W10 500
U int WINAPI rexu_CompareStringW(LCID lc, DWORD f, LPCWSTR a, int na, LPCWSTR b, int nb)
{
    char x[2 * W10 + 2], y[2 * W10 + 2]; int i, j, k, m, lx, ly, r;
    if (!a || !b) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    if (na < 0) na = len10(a);
    if (nb < 0) nb = len10(b);
    for (i = 0; i < na && i < nb && a[i] == b[i]; i++) ;
    if (i == na && i == nb) return 2;
    i = i > 8 ? i - 8 : 0;                                         /* (what goes together stays together) */
    for (;;) {
        j = na - i < W10 ? na - i : W10; k = nb - i < W10 ? nb - i : W10;
        if (!ansi10(a + i, j) || !ansi10(b + i, k)) break;
        lx = j > 0 ? WideCharToMultiByte(CP_ACP, 0, a + i, j, x, sizeof x, NULL, NULL) : 0;
        ly = k > 0 ? WideCharToMultiByte(CP_ACP, 0, b + i, k, y, sizeof y, NULL, NULL) : 0;
        r = CompareStringA(lc, f, x, lx, y, ly);
        if (r != 2 || (i + j >= na && i + k >= nb)) return r;
        i += j < k ? j : k;
        if (i >= na || i >= nb) { if (i >= na && i >= nb) return 2; if (j != k) return r; }
    }
    /* character by character: letters first, case at the end */
    m = 2;
    for (; i < na && i < nb; i++) {
        WCHAR c = a[i], d = b[i], cl = low10(c), dl = low10(d);
        if (c == d) continue;
        if (cl != dl) {
            if (ansi10(&c, 1) && ansi10(&d, 1)) {
                lx = WideCharToMultiByte(CP_ACP, 0, &c, 1, x, sizeof x, NULL, NULL); ly = WideCharToMultiByte(CP_ACP, 0, &d, 1, y, sizeof y, NULL, NULL);
                r = CompareStringA(lc, f, x, lx, y, ly);
                if (r == 2) continue;
                return r;
            }
            return cl < dl ? 1 : 3;
        }
        if (!(f & 1 /* NORM_IGNORECASE */) && m == 2) m = c == cl ? 1 : 3;
    }
    return na - i > nb - i ? 3 : na - i < nb - i ? 1 : m;
}
static int cmp10(LPCWSTR a, LPCWSTR b, DWORD f)
{
    int r;
    if (!a || !b) return a ? 1 : b ? -1 : 0;
    r = rexu_CompareStringW(GetUserDefaultLCID(), f, a, -1, b, -1);
    return r ? r - 2 : 0;
}
U int WINAPI rexu_lstrcmpW(LPCWSTR a, LPCWSTR b) { return cmp10(a, b, 0); }
U int WINAPI rexu_lstrcmpiW(LPCWSTR a, LPCWSTR b) { return cmp10(a, b, NORM_IGNORECASE); }
