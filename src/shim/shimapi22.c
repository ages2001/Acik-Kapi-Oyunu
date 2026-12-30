/*
 * shimapi22.c - REXSHIM batch 22: DrawText's newer format bits, WM_NOTIFYFORMAT
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Two things every Windows 95 / NT 4.0 common control relies on and USER32
 * of NT 3.1 / NT 3.5 does not have (measured with src/test/lvtest.c on
 * NT 3.1: a report-mode list view drew no labels at all):
 *
 *   DrawTextA / W, DrawTextExA / W
 *       NT 3.1 fails the whole call with ERROR_INVALID_FLAGS when a format
 *       bit above 0xFFFF is set (DT_MODIFYSTRING, DT_RTLREADING,
 *       DT_WORD_ELLIPSIS, DT_NOFULLWIDTHCHARBREAK, DT_HIDEPREFIX,
 *       DT_PREFIXONLY) and silently ignores DT_EDITCONTROL, DT_PATH_ELLIPSIS
 *       and DT_END_ELLIPSIS.  On such a host the text is laid out here -
 *       line breaks, word wrap, the three kinds of ellipsis, the "last
 *       visible line" rule of DT_EDITCONTROL, hidden / underline-only
 *       prefixes, the modified string - and each finished line is handed to
 *       the system's DrawText as plain single-line text, so fonts, tabs,
 *       prefix underlines and alignment stay the system's own.
 *       The rules are NT 4.0's, found by comparison (src/test/txtest.c: of
 *       7711 cases - texts x rectangles x formats, DrawTextW / A / ExW -
 *       pixels, return value, calculated rectangle, modified string and
 *       uiLengthDrawn agree in all but 13, every one of them right-aligned
 *       wrapped text with DT_END_ELLIPSIS, where NT 4.0 breaks a line one
 *       word earlier in a way this code does not reproduce).
 *       Not covered: DT_TABSTOP together with ellipsis bits (the tab count
 *       occupies the same bits; such text is drawn without ellipsis).
 *       DT_HIDEPREFIX / DT_PREFIXONLY are Windows 2000 additions and could
 *       not be compared on NT 4.0.  The margins of DRAWTEXTPARAMS are taken
 *       in average character widths as documented; NT 4.0 itself moved the
 *       text by that many pixels in the test (MS Sans Serif 8).
 *
 *   SendMessageA / W
 *       WM_NOTIFYFORMAT / NF_QUERY: DefWindowProc of NT 3.x answers 0, on
 *       Windows 95 / NT 4.0 it tells the control whether the parent window is
 *       ANSI or Unicode.  A control that gets 0 after NF_REQUERY sends its
 *       notifications in the wrong character set (a VCL program then never
 *       sees LVN_GETDISPINFOA).  The wrapper supplies the answer for windows
 *       that leave the message unanswered.
 *
 * rexsh_text_override() names the functions that replace the system's on the
 * running host; rexh_text() in src/common/rexhost.h is its install-time twin.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI

void *rexsh_dib_pre(HDC dc);                 /* shimapi17.c */
void rexsh_dib_post(void *p);

#define F_EDIT      0x00002000U
#define F_PATHELL   0x00004000U
#define F_ENDELL    0x00008000U
#define F_MODIFY    0x00010000U
#define F_WORDELL   0x00040000U
#define F_HIDEPFX   0x00100000U
#define F_PFXONLY   0x00200000U
#define F_HIGH      0xFFFF0000U

static void *mem22(SIZE_T n) { return HeapAlloc(GetProcessHeap(), 0, n); }
static void free22(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }

/* Does the host's DrawText lack the Windows 95 format bits? */
static int oldtext22(void)
{
    static int old = -1;
    if (old < 0) {
        char v[8];
        if (GetEnvironmentVariableA("REX_TEST_NOUITOOLS", v, sizeof v) > 0 && v[0] == '1') old = 1;
        else {
            HDC dc = CreateCompatibleDC(NULL); RECT r; char a[8];
            a[0] = 'a'; a[1] = 0; SetRect(&r, 0, 0, 50, 50);
            old = dc ? DrawTextA(dc, a, 1, &r, DT_CALCRECT | DT_SINGLELINE | F_MODIFY) == 0 : 0;
            if (dc) DeleteDC(dc);
        }
    }
    return old;
}

/* One line through the host's DrawText, or, when the font lacks a character
 * another font has (NT 3.x, shimapi148.c), drawn here the same way. */
int rexsh_fb_needed(HDC dc, const WCHAR *s, int n);
int rexsh_fb_width(HDC dc, const WCHAR *s, int n, INT *adv);
int rexsh_fb_ansi(HDC dc, LPCSTR s, int n, WCHAR **w, int *wn);
BOOL WINAPI rex_ExtTextOutW(HDC dc, int x, int y, UINT opt, const RECT *rc, LPCWSTR s, UINT n, const INT *dx);
static int strip22(WCHAR *s, int n, int *under);
static int one22(HDC dc, const WCHAR *s, int n, RECT *r, UINT f)
{
    WCHAR *b; int under = -1, w = 0, i, x, y, k, tabw; TEXTMETRICW tm; UINT ta; INT *adv;
    if (n < 0) n = lstrlenW(s);
    if (!(f & DT_SINGLELINE) || !rexsh_fb_needed(dc, s, n)) return DrawTextW(dc, s, n, r, f);
    b = (WCHAR *)mem22((SIZE_T)(n + 1) * (sizeof(WCHAR) + sizeof(INT)) + 8);
    if (!b) return DrawTextW(dc, s, n, r, f);
    adv = (INT *)(((ULONG_PTR)(b + n + 1) + 3) & ~(ULONG_PTR)3);
    memcpy(b, s, n * sizeof(WCHAR)); b[n] = 0;
    if (!(f & DT_NOPREFIX)) n = strip22(b, n, &under);
    GetTextMetricsW(dc, &tm); tabw = 8 * tm.tmAveCharWidth;
    rexsh_fb_width(dc, b, n, adv);
    for (i = 0; i < n; i++) {
        if (b[i] == 9 && (f & DT_EXPANDTABS) && tabw > 0) { b[i] = L' '; adv[i] = tabw - w % tabw; }
        w += adv[i];
    }
    w += tm.tmOverhang;
    if (f & DT_CALCRECT) {
        k = tm.tmHeight + ((f & DT_EXTERNALLEADING) ? tm.tmExternalLeading : 0);
        r->right = r->left + w; r->bottom = r->top + k;
        free22(b); return k;
    }
    x = (f & DT_CENTER) ? r->left + (r->right - r->left - w) / 2 : (f & DT_RIGHT) ? r->right - w : r->left;
    y = (f & DT_VCENTER) ? r->top + (r->bottom - r->top - tm.tmHeight) / 2 : (f & DT_BOTTOM) ? r->bottom - tm.tmHeight : r->top;
    ta = SetTextAlign(dc, TA_LEFT | TA_TOP | TA_NOUPDATECP);
    rex_ExtTextOutW(dc, x, y, (f & DT_NOCLIP) ? 0 : ETO_CLIPPED, r, b, (UINT)n, adv);
    if (under >= 0 && under < n) {
        HPEN pen = CreatePen(PS_SOLID, 1, GetTextColor(dc)), op = (HPEN)SelectObject(dc, pen); int a = x;
        for (i = 0; i < under; i++) a += adv[i];
        MoveToEx(dc, a, y + tm.tmAscent + 1, NULL); LineTo(dc, a + adv[under], y + tm.tmAscent + 1);
        SelectObject(dc, op); DeleteObject(pen);
    }
    SetTextAlign(dc, ta);
    free22(b);
    return y - r->top + tm.tmHeight;
}

/* the bits of the caller's format that the host's single-line DrawText gets */
#define HOSTBITS (DT_NOPREFIX | DT_EXPANDTABS)

static int width22(HDC dc, const WCHAR *s, int n, UINT bf)
{
    RECT r;
    if (n <= 0) return 0;
    SetRect(&r, 0, 0, 0, 0);
    one22(dc, s, n, &r, DT_CALCRECT | DT_SINGLELINE | (bf & HOSTBITS));
    return r.right;
}

/* a lone '&' at the end of s[0..k) would take the next character as its own */
static int cut22(const WCHAR *s, int k, UINT bf)
{
    int a = 0, i;
    if (bf & DT_NOPREFIX) return k;
    for (i = k; i > 0 && s[i - 1] == L'&'; i--) a++;
    return (a & 1) ? k - 1 : k;
}

/* how many leading characters of s fit into w pixels */
static int fit22(HDC dc, const WCHAR *s, int n, int w, UINT bf)
{
    int lo = 0, hi = n;
    while (lo < hi) {
        int mid = (lo + hi + 1) / 2;
        if (width22(dc, s, mid, bf) <= w) lo = mid; else hi = mid - 1;
    }
    return lo;
}

/* "text that is too lo..." : s has room for n + 4 characters; returns the new length.
 * (Like NT 4.0 the cut does not look at prefix marks.) */
static int endell22(HDC dc, WCHAR *s, int n, int w, UINT bf, WCHAR *t)
{
    int lo = 0, hi = n;
    while (lo < hi) {
        int mid = (lo + hi + 1) / 2;
        memcpy(t, s, mid * sizeof(WCHAR)); t[mid] = t[mid + 1] = t[mid + 2] = L'.';
        if (width22(dc, t, mid + 3, bf) <= w) lo = mid; else hi = mid - 1;
    }
    s[lo] = s[lo + 1] = s[lo + 2] = L'.'; s[lo + 3] = 0;
    return lo + 3;
}

/* "C:\some\...\file.txt": characters in front of the last backslash give way.
 * Returns the new length, or -1 when there is no backslash (the text stays as it is;
 * NT 4.0 does not take a forward slash for a separator). */
static int pathell22(HDC dc, WCHAR *s, int n, int w, UINT bf, WCHAR *t)
{
    int p = -1, i, lo, hi, tail;
    for (i = 0; i < n; i++) if (s[i] == L'\\') p = i;
    if (p < 0) return -1;
    tail = n - p; lo = 0; hi = p;
    while (lo < hi) {
        int mid = (lo + hi + 1) / 2;
        memcpy(t, s, mid * sizeof(WCHAR)); t[mid] = t[mid + 1] = t[mid + 2] = L'.';
        memcpy(t + mid + 3, s + p, tail * sizeof(WCHAR));
        if (width22(dc, t, mid + 3 + tail, bf) <= w) lo = mid; else hi = mid - 1;
    }
    memcpy(t, s + p, tail * sizeof(WCHAR));
    s[lo] = s[lo + 1] = s[lo + 2] = L'.';
    memcpy(s + lo + 3, t, tail * sizeof(WCHAR)); s[lo + 3 + tail] = 0;
    return lo + 3 + tail;
}

/* take the prefix marks out: "&File" -> "File", "&&" -> "&".  *under: index of the marked character or -1 */
static int strip22(WCHAR *s, int n, int *under)
{
    int i, j = 0;
    *under = -1;
    for (i = 0; i < n; i++) {
        if (s[i] == L'&' && i + 1 < n) { i++; if (s[i] != L'&') *under = j; }
        else if (s[i] == L'&') break;
        s[j++] = s[i];
    }
    s[j] = 0;
    return j;
}

/* one finished line: through the host, or only the underline of its prefix character */
static int line22(HDC dc, const WCHAR *s, int n, RECT *lr, UINT hf, UINT f, int under, int lh, int ascent)
{
    if (!(f & F_PFXONLY)) return one22(dc, s, n, lr, hf);
    if (under >= 0 && under < n && !(hf & DT_CALCRECT)) {
        int tw = width22(dc, s, n, hf), x = lr->left, y = lr->top, a, b, sv; HPEN pen, op;
        if (hf & DT_CENTER) x = lr->left + (lr->right - lr->left - tw) / 2;
        else if (hf & DT_RIGHT) x = lr->right - tw;
        if (hf & DT_VCENTER) y = lr->top + (lr->bottom - lr->top) / 2 - lh / 2;
        else if (hf & DT_BOTTOM) y = lr->bottom - lh;
        a = x + width22(dc, s, under, hf); b = x + width22(dc, s, under + 1, hf);
        sv = SaveDC(dc);
        if (!(hf & DT_NOCLIP)) IntersectClipRect(dc, lr->left, lr->top, lr->right, lr->bottom);
        pen = CreatePen(PS_SOLID, 1, GetTextColor(dc)); op = (HPEN)SelectObject(dc, pen);
        MoveToEx(dc, a, y + ascent + 1, NULL); LineTo(dc, b - 1, y + ascent + 1);
        SelectObject(dc, op); DeleteObject(pen); RestoreDC(dc, sv);
    }
    return lh;
}

/* DrawTextW with the Windows 95 format bits on a host that lacks them.
 * s: n characters in a buffer with room for n + 8.  *used: characters consumed.
 * Returns what DrawText returns; when F_MODIFY is set s holds the text as drawn. */
static int emu22(HDC dc, WCHAR *s, int n, RECT *rc, UINT f, int *used, int count)
{
    UINT bf, ef; int under = -1, w, ret; WCHAR *t; TEXTMETRICW tm; int lh;

    *used = n;
    if (f & DT_TABSTOP) {
        /* bits 8..15 are the tab count here, not flags */
        return one22(dc, s, n, rc, f & 0xFFFF);
    }
    bf = f & 0xFFFF & ~(F_EDIT | F_PATHELL | F_ENDELL);
    if (!(f & DT_NOPREFIX) && (f & (F_HIDEPFX | F_PFXONLY))) { n = strip22(s, n, &under); bf |= DT_NOPREFIX; }
    if (f & DT_SINGLELINE) bf &= ~(UINT)DT_WORDBREAK;
    if (!(f & (F_PATHELL | F_ENDELL | F_WORDELL | F_PFXONLY)) && ((f & DT_SINGLELINE) || (!(f & F_EDIT) && !count && !rexsh_fb_needed(dc, s, n))))
        return one22(dc, s, n, rc, bf);              /* nothing left that the host cannot do */

    t = (WCHAR *)mem22((n + 8) * sizeof(WCHAR));
    if (!t) return 0;
    GetTextMetricsW(dc, &tm);
    lh = tm.tmHeight + ((f & DT_EXTERNALLEADING) ? tm.tmExternalLeading : 0);
    w = rc->right - rc->left;

    ef = bf & ~(UINT)DT_EXPANDTABS;                      /* NT 4.0 fits the ellipsis with unexpanded tabs */
    if (f & DT_SINGLELINE) {
        if ((f & (F_PATHELL | F_ENDELL | F_WORDELL)) && width22(dc, s, n, ef) > w) {
            int fits = 0;
            if (f & F_PATHELL) { int k = pathell22(dc, s, n, w, ef, t); if (k >= 0) { n = k; fits = width22(dc, s, n, ef) <= w; } }
            if (!fits && (f & (F_ENDELL | F_WORDELL))) n = endell22(dc, s, n, w, ef, t);
        }
        *used = n;
        ret = line22(dc, s, n, rc, bf, f, under, lh, tm.tmAscent);
        if (f & F_PFXONLY) {
            if (f & DT_CALCRECT) { rc->right = rc->left + width22(dc, s, n, bf); rc->bottom = rc->top + lh; }
            else if (f & DT_VCENTER) ret = (rc->bottom - rc->top) / 2 - lh / 2 + lh;
            else if (f & DT_BOTTOM) ret = rc->bottom - rc->top;
        }
        free22(t);
        return ret;
    }

    {
        /* Several lines.  What NT 4.0 does (src/test/txtest.c compares against it):
         *  - a blank or a tab ends a word; the blank stays on the line it ends if it fits;
         *  - a word wider than the rectangle is kept whole, an edit control (DT_EDITCONTROL)
         *    breaks inside it;
         *  - DT_END_ELLIPSIS: on the last visible line of a longer text everything that is
         *    left - line breaks included - becomes that line, cut to fit with "..."; the
         *    text's own last line gets the ellipsis when it is too wide; lines in between
         *    are only clipped (the path ellipsis is not applied to a wrapped text's last line);
         *  - an edit control stops before a line that would be partly visible and does not
         *    count the empty line after a final line break;
         *  - DT_CALCRECT: a line wider than the rectangle widens it for the lines that follow. */
        WCHAR *ln = (WCHAR *)mem22((n + 8) * sizeof(WCHAR)), *out = NULL;
        int i = 0, y = rc->top, maxw = 0, last, outn = 0, tail = 0, done = 0, drawn = -1;
        UINT ff = f;
        if (!ln) { free22(t); return 0; }
        if (f & F_MODIFY) out = (WCHAR *)mem22((n + 8) * sizeof(WCHAR));
        if (ff & DT_CALCRECT) ff |= DT_NOCLIP;
        do {
            int e = i, len, next, lw, fits, changed = 0, rem, whole = 0;
            last = !(ff & DT_NOCLIP) && y + ((f & F_EDIT) ? 2 * lh - 1 : lh) > rc->bottom;
            while (e < n && s[e] != L'\r' && s[e] != L'\n') e++;
            len = e - i; next = e;
            memcpy(ln, s + i, len * sizeof(WCHAR)); ln[len] = 0;
            lw = width22(dc, ln, len, bf); fits = lw <= w;
            if (!fits && (f & DT_WORDBREAK)) {
                int k = fit22(dc, ln, len, w, bf), p = k, took;
                while (p > 0 && ln[p] != L' ' && ln[p] != L'\t') p--;
                if (p > 0 || ln[0] == L' ' || ln[0] == L'\t') {
                    /* Where the break character goes depends on the alignment: left-aligned text keeps it
                     * on the line when it still fits, centred text drops it, right-aligned text drops a
                     * blank and lets a tab open the next line. */
                    if (f & DT_RIGHT) { len = p; took = p + (ln[p] == L' '); }
                    else if (f & DT_CENTER) { len = p; took = p + 1; }
                    else { took = p + 1; len = p < k ? p + 1 : p; }
                } else if ((f & (F_EDIT | F_WORDELL)) == F_EDIT) {
                    /* an edit control breaks inside a word that is too long */
                    k = cut22(ln, k, bf); if (k < 1) k = 1;
                    len = took = k;
                } else {
                    /* The whole word, although it does not fit.  The blank after it is swallowed
                     * (right-aligned text: left for the next line).  A line break after it gets an
                     * empty line of its own - not with DT_WORD_ELLIPSIS, and not with DT_CALCRECT,
                     * where the rectangle grows to the word instead. */
                    p = k; while (p < len && ln[p] != L' ' && ln[p] != L'\t') p++;
                    took = (p < len && !(f & DT_RIGHT)) ? p + 1 : p;
                    if (p == len && !(f & (F_WORDELL | DT_CALCRECT))) whole = 1;
                    len = p;
                }
                if (took < 1) took = 1;
                ln[len] = 0; next = i + took;
                lw = width22(dc, ln, len, bf); fits = lw <= w;
            }
            tail = 0; rem = next < n;                    /* text or a line break is left */
            if (next < n && (s[next] == L'\r' || s[next] == L'\n') && next == e && !whole) {
                next += (s[next] == L'\r' && next + 1 < n && s[next + 1] == L'\n') ? 2 : 1;
                tail = next >= n;                        /* the text ends with a line break */
            }
            if (last && (f & (F_ENDELL | F_PATHELL)) && rem) {
                /* the last visible line of a longer text: all that is left, cut to fit */
                int k = -1;
                len = n - i; memcpy(ln, s + i, len * sizeof(WCHAR)); ln[len] = 0;
                fits = width22(dc, ln, len, ef) <= w;
                if (!fits && (f & F_PATHELL) && (k = pathell22(dc, ln, len, w, ef, t)) >= 0) { len = k; fits = width22(dc, ln, len, ef) <= w; }
                if (!fits && (f & F_ENDELL)) { len = endell22(dc, ln, len, w, ef, t); k = 0; }
                lw = width22(dc, ln, len, bf); changed = k >= 0; done = 1; next = n; tail = 0; drawn = i + len;
            } else if (!fits) {
                /* the text's own last line (with word wrap: only when no line break follows it) */
                int fin = (f & DT_WORDBREAK) ? !rem : next >= n;
                if (fin && (f & F_PATHELL) && !(f & DT_WORDBREAK)) {
                    int k = pathell22(dc, ln, len, w, ef, t);
                    if (k >= 0) { len = k; lw = width22(dc, ln, len, bf); fits = lw <= w; changed = 1; }
                }
                if (!fits && ((f & F_WORDELL) || (fin && (f & F_ENDELL)))) {
                    len = endell22(dc, ln, len, w, ef, t); lw = width22(dc, ln, len, bf); changed = 1;
                    if (next >= n && last && (f & F_ENDELL)) drawn = i + len;
                }
            }
            if (!(f & DT_CALCRECT)) {
                RECT lr; int u = (under >= i && under < i + len) ? under - i : -1;
                lr.left = rc->left; lr.right = rc->right; lr.top = y; lr.bottom = y + lh;
                if (!(ff & DT_NOCLIP) && lr.bottom > rc->bottom) lr.bottom = rc->bottom;
                if (lr.bottom > lr.top || (ff & DT_NOCLIP))
                    line22(dc, ln, len, &lr, DT_SINGLELINE | (bf & HOSTBITS) | (f & (DT_CENTER | DT_RIGHT | DT_NOCLIP)), f, u, lh,
                           tm.tmAscent);
            }
            if (lw > maxw) maxw = lw;
            if ((f & DT_CALCRECT) && (f & DT_WORDBREAK) && lw > w) w = lw;
            if (out) {
                /* the text as drawn: untouched lines as they were, an ellipsised line in its new form */
                if (!changed) { memcpy(out + outn, s + i, (next - i) * sizeof(WCHAR)); outn += next - i; }
                else {
                    if (outn + len > n + 4) len = n + 4 - outn;
                    memcpy(out + outn, ln, len * sizeof(WCHAR)); outn += len;
                    if (!done && next > e && next < n && outn + (next - e) <= n + 4) { memcpy(out + outn, s + e, (next - e) * sizeof(WCHAR)); outn += next - e; }
                }
            }
            y += lh; i = next;
        } while (i < n && !done && !last);               /* nothing below the last visible line is counted */
        /* a text that ends with a line break has one more, empty line (not in an edit control) */
        if (!(f & F_EDIT) && ((tail && i >= n && !done) || (done && (s[n - 1] == L'\n' || s[n - 1] == L'\r')))) y += lh;
        *used = drawn >= 0 ? drawn : i;
        if (out) { memcpy(s, out, outn * sizeof(WCHAR)); s[outn] = 0; free22(out); }
        if (f & DT_CALCRECT) { rc->right = rc->left + maxw; rc->bottom = y; }
        free22(ln); free22(t);
        return y - rc->top;
    }
}

static int text22(HDC dc, const WCHAR *s, int n, RECT *rc, UINT f, WCHAR *back, int *used)
{
    WCHAR *b; int r, u = 0;
    if (!s || !rc) return 0;
    if (n == 0 || (n < 0 && !s[0]))                      /* nothing to lay out: the host's answer for no text */
        return DrawTextW(dc, s, n, rc, (f & DT_TABSTOP) ? (f & 0xFFFF) : (f & 0xFFFF & ~(F_EDIT | F_PATHELL | F_ENDELL)));
    if (n < 0) n = lstrlenW(s);
    b = (WCHAR *)mem22((n + 8) * sizeof(WCHAR));
    if (!b) return 0;
    memcpy(b, s, n * sizeof(WCHAR)); b[n] = 0;
    r = emu22(dc, b, n, rc, f, &u, used != NULL);
    if (back && (f & F_MODIFY) && !(f & DT_TABSTOP)) lstrcpyW(back, b);
    if (used) *used = u;
    free22(b);
    return r;
}

REXAPI int WINAPI rex_DrawTextW(HDC dc, LPCWSTR s, int n, LPRECT rc, UINT f)
{
    void *p = rexsh_dib_pre(dc); int r;
    if (oldtext22() && (f & (F_HIGH | F_EDIT | F_PATHELL | F_ENDELL))) r = text22(dc, s, n, rc, f, (WCHAR *)s, NULL);
    else if (s && rc && rexsh_fb_needed(dc, s, n < 0 ? lstrlenW(s) : n)) r = text22(dc, s, n, rc, f, NULL, NULL);
    else r = DrawTextW(dc, s, n, rc, f);
    rexsh_dib_post(p);
    return r;
}

static int atext22(HDC dc, LPCSTR s, int n, LPRECT rc, UINT f, int *used)
{
    WCHAR *w; int wn, r, u = 0, i;
    if (!s || !rc) return 0;
    if (n == 0 || (n < 0 && !s[0]))
        return DrawTextA(dc, s, n, rc, (f & DT_TABSTOP) ? (f & 0xFFFF) : (f & 0xFFFF & ~(F_EDIT | F_PATHELL | F_ENDELL)));
    if (n < 0) n = lstrlenA(s);
    w = (WCHAR *)mem22((n + 8) * sizeof(WCHAR));
    if (!w) return 0;
    wn = n ? MultiByteToWideChar(CP_ACP, 0, s, n, w, n) : 0; w[wn] = 0;
    r = emu22(dc, w, wn, rc, f, &u, used != NULL);
    if ((f & F_MODIFY) && !(f & DT_TABSTOP)) {
        i = WideCharToMultiByte(CP_ACP, 0, w, -1, (LPSTR)s, n + 5, NULL, NULL);
        if (i <= 0) ((LPSTR)s)[n] = 0;
    }
    if (used) *used = u >= wn ? n : WideCharToMultiByte(CP_ACP, 0, w, u, NULL, 0, NULL, NULL);
    free22(w);
    return r;
}

REXAPI int WINAPI rex_DrawTextA(HDC dc, LPCSTR s, int n, LPRECT rc, UINT f)
{
    if ((GetVersion() & 0x80000000UL) && rc) {           /* 98 draws nothing for a rectangle in read-only memory (src/test/rodata.c) */
        RECT c = *rc; int k = DrawTextA(dc, s, n, &c, f); if (f & DT_CALCRECT) *rc = c;
        return k;
    }
    {
    void *p = rexsh_dib_pre(dc); int r;
    WCHAR *w; int wn;
    if (oldtext22() && (f & (F_HIGH | F_EDIT | F_PATHELL | F_ENDELL))) r = atext22(dc, s, n, rc, f, NULL);
    else if (s && rc && rexsh_fb_ansi(dc, s, n < 0 ? lstrlenA(s) : n, &w, &wn)) { r = text22(dc, w, wn, rc, f, NULL, NULL); free22(w); }
    else r = DrawTextA(dc, s, n, rc, f);
    rexsh_dib_post(p);
    return r;
    }
}

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);   /* shimapi25.c */
/* DrawTextEx on a host without it: the margins and the tab length of DRAWTEXTPARAMS */
typedef struct { UINT cbSize; int iTabLength, iLeftMargin, iRightMargin; UINT uiLengthDrawn; } RX_DTP;

static int ex22(HDC dc, const void *s, int n, LPRECT rc, UINT f, RX_DTP *dtp, int wide)
{
    RECT r; int ret, used = 0, lm = 0, rm = 0;
    if (!rc) return 0;
    r = *rc;
    if (dtp && dtp->cbSize >= sizeof(RX_DTP)) {
        /* pixels, whatever the documentation says ("units equal to the average
         * character width"): Windows Forms' TextRenderer passes a sixth of the
         * font's height, and its MeasureText is known to add some 7 pixels to a
         * text, not 40 (measured on NT 3.1: every menu item and label of a tool
         * strip was that much too wide) */
        lm = dtp->iLeftMargin; rm = dtp->iRightMargin;
        r.left += lm; r.right -= rm;
        if (f & DT_TABSTOP) {
            /* the old way to pass a tab length shares its bits with other flags */
            if (!(f & 0xFF00) && dtp->iTabLength > 0 && dtp->iTabLength < 256) f |= (UINT)dtp->iTabLength << 8;
            else f &= ~(UINT)DT_TABSTOP;
        }
    } else f &= ~(UINT)DT_TABSTOP;
    {   /* REX_TRACE_TEXT=1: every DrawTextEx in the trace */
        static int tr = -1; char b[8];
        if (tr < 0) tr = GetEnvironmentVariableA("REX_TRACE_TEXT", b, sizeof b) > 0 && b[0] == '1';
        if (tr) {
            char t[200]; int i, k = wsprintfA(t, "DrawTextEx %ld,%ld-%ld,%ld flags %X margins %d,%d dc %lX: ", rc->left, rc->top, rc->right, rc->bottom, f, lm, rm, (DWORD)(ULONG_PTR)dc);
            for (i = 0; k < 190 && (n < 0 || i < n); i++) { WCHAR c = wide ? ((const WCHAR *)s)[i] : (BYTE)((const char *)s)[i]; if (!c) break; t[k++] = (char)(c < 0x80 ? c : '?'); }
            t[k] = 0; rexsh_trace(t, "", 0, 0);
        }
    }
    {   /* cut off at the rectangle, not at its margins: a text wider than the
         * room between them starts to the left of it (measured: Windows Forms
         * gives a label one pixel less than it measured, and the first column
         * of the text was missing) */
        int sv = (lm || rm) && !(f & (DT_NOCLIP | DT_CALCRECT)) ? SaveDC(dc) : 0;
        if (sv) IntersectClipRect(dc, rc->left, rc->top, rc->right, rc->bottom);
        if (wide) ret = text22(dc, (const WCHAR *)s, n, &r, sv ? f | DT_NOCLIP : f, (WCHAR *)s, &used);
        else ret = atext22(dc, (LPCSTR)s, n, &r, sv ? f | DT_NOCLIP : f, &used);
        if (sv) RestoreDC(dc, sv);
    }
    if (f & DT_CALCRECT) { rc->right = r.right + rm; rc->bottom = r.bottom; }
    if (dtp && dtp->cbSize >= sizeof(RX_DTP)) dtp->uiLengthDrawn = (UINT)used;
    return ret;
}

int rexsh_DrawTextEx(HDC dc, const void *s, int n, LPRECT rc, UINT f, void *dtp, int wide)
{
    return ex22(dc, s, n, rc, f, (RX_DTP *)dtp, wide);
}

REXAPI int WINAPI rex_DrawTextExA(HDC dc, LPSTR s, int n, LPRECT rc, UINT f, LPVOID dtp)
{
    typedef int (WINAPI *P)(HDC, LPSTR, int, LPRECT, UINT, LPVOID);
    HMODULE u = GetModuleHandleA("USER32.DLL");
    P h = u && !oldtext22() ? (P)GetProcAddress(u, "DrawTextExA") : NULL;
    void *p = rexsh_dib_pre(dc); int r;
    r = h ? h(dc, s, n, rc, f, dtp) : ex22(dc, s, n, rc, f, (RX_DTP *)dtp, 0);
    rexsh_dib_post(p);
    return r;
}

/* ---- WM_NOTIFYFORMAT ---- */
#define RX_WM_NOTIFYFORMAT 0x0055
#define RX_NF_QUERY 3

static LRESULT format22(HWND h, LRESULT r, UINT m, LPARAM l)
{
    if (m == RX_WM_NOTIFYFORMAT && r == 0 && l == RX_NF_QUERY && IsWindow(h)) return IsWindowUnicode(h) ? 2 : 1;
    return r;
}
int rexsh_static_image(HWND h, UINT *m, WPARAM *w, LPARAM *l);      /* shimapi74.c: STM_SETIMAGE on NT 3.x */
void rexsh_btnimage(HWND h);                                        /* shimapi85.c: BM_SETIMAGE on NT 3.x */
int rexsh_streamin(HWND h, UINT m, WPARAM w, LPARAM l, int wide, LRESULT *r);   /* shimapi84.c: UTF-8 into RichEdit */
int rexsh_settextex(HWND h, WPARAM w, LPARAM l, int wide, LRESULT *r);          /* shimapi84.c: ... and set as such */
int rexsh_rebar(HWND h, UINT m, WPARAM w, LPARAM l, int wide, LRESULT *out);      /* shimapi89.c: Vista's REBARBANDINFO */
static void msgtrace22(HWND h, UINT m, WPARAM w);
void rexsh_list_text(HWND h, UINT m, LPARAM l, int wide);               /* shimapi454.c: letters the system's font has not */
static void msgtrace22n(HWND h, UINT m, LPARAM l);  static void msgtrace22s(HWND h, UINT m, LPARAM l, int wide);
/* WM_MDISETMENU (0x230) with no frame menu (wParam NULL: "keep it") on
 * Windows NT 3.x: the USER server in CSRSS faults on it, the program's
 * connection to it is gone (STATUS_PORT_DISCONNECTED in every USER call -
 * HxD 2.5 on NT 3.1 and 3.51, Delphi's MDI forms).  The frame's present
 * menu is passed instead; with none there is nothing to set. 1: skip. */
static int mdimenu22(HWND h, WPARAM *w, LPARAM l)
{
    DWORD v = GetVersion(); HMENU cur;
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4 || *w) return 0;
    cur = GetMenu(GetParent(h));
    if (cur) { *w = (WPARAM)cur; return 0; }
    (void)l;
    return 1;
}
/* WM_ERASEBKGND sent with a DC to another window on NT 3.x: what that
 * window's erase leaves in the DC stays the sender's (measured on NT 3.1:
 * ReactOS's flat - transparent - toolbar has its parent erase its background
 * through the toolbar's DC with the window origin moved; the toolbar's
 * buttons were then outside the DC, RectVisible FALSE, nothing drawn - 7-Zip's
 * "parent folder" button empty).  The DC is saved and restored around it, as
 * Windows' own erase leaves it. */
static int erase22(UINT m, WPARAM w)
{
    DWORD v = GetVersion();
    if (m != WM_ERASEBKGND || !w || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4) return 0;
    return SaveDC((HDC)w);
}
/* WM_PAINT sent with a DC ("draw yourself into this") on NT 3.x: SendMessage
 * goes through the USER server there and the DC does not arrive - the window
 * got wParam 0, took BeginPaint's DC, whose clip was empty, and drew nothing
 * (measured on NT 3.1: HxD's toolbars, Delphi's Toolbar2000, draw into a
 * memory DC when they change size and copy that; the menu bar stayed empty
 * after the window was maximized).  A window of the sender's own thread gets
 * the message directly, as SendMessage does on later systems.
 * WM_ERASEBKGND the same way: the DC arrives, but as another handle, made by
 * the server for the same bitmap.  Where that is one of REXSHIM's DIB sections
 * (shimapi17.c) it is not known by that handle, and what the window painted
 * never came into the section's bits (measured on NT 3.1: a control paints
 * into a memory DC and has its parent erase that first - black corners round
 * the buttons and black lines along the progress bar of Google's updater). */
/* The dialog's own procedure, asked without DefDlgProc: that is the server's on NT 3.1, and the DC it brings is another one.
 * 1: it painted.  (From shimapi80.c, too: a procedure put before DefDlgProc hands the message on with CallWindowProc.) */
int rexsh_dlgerase(HWND h, UINT m, WPARAM w, LPARAM l, LRESULT *r)
{
    char c[16]; DWORD v = GetVersion(); LONG d; BOOL k;
    if ((m != WM_ERASEBKGND && m != WM_ICONERASEBKGND) || !w || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4) return 0;
    if (!GetClassNameA(h, c, sizeof c) || lstrcmpA(c, "#32770") || GetWindowThreadProcessId(h, NULL) != GetCurrentThreadId()) return 0;
    d = IsWindowUnicode(h) ? GetWindowLongW(h, 4) : GetWindowLongA(h, 4);          /* DWL_DLGPROC */
    if (!d || (ULONG_PTR)d >= 0xFFFF0000UL) d = IsWindowUnicode(h) ? GetWindowLongA(h, 4) : GetWindowLongW(h, 4);
    if (!d || (ULONG_PTR)d >= 0xFFFF0000UL) return 0;
    k = ((DLGPROC)(LONG_PTR)d)(h, m, w, l);
    if (!k) return 0;                                    /* (DefDlgProc fills with the dialog's brush: it asks once more) */
    *r = (LRESULT)k;
    return 1;
}
int rexsh_sysproc(ULONG_PTR a);                                     /* shimapi80.c */
static int paint22(HWND h, UINT m, WPARAM w, LPARAM l, int wide, LRESULT *r)
{
    DWORD v = GetVersion(); LONG p;
    if ((m != WM_PAINT && m != WM_ERASEBKGND && m != WM_ICONERASEBKGND) || !w || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4) return 0;
    if (!IsWindow(h) || GetWindowThreadProcessId(h, NULL) != GetCurrentThreadId()) return 0;
    if (m != WM_PAINT) {                                 /* in the window's own character set: the other gives a handle that leads through the server */
        wide = IsWindowUnicode(h); p = wide ? GetWindowLongW(h, -4) : GetWindowLongA(h, -4);
        if (!p) return 0;
        if ((ULONG_PTR)p >= 0xFFFF0000UL || rexsh_sysproc((ULONG_PTR)p)) return rexsh_dlgerase(h, m, w, l, r);      /* a window of the system's: its way */
        *r = ((WNDPROC)(LONG_PTR)p)(h, m, w, l);
        return 1;
    }
    p = wide ? GetWindowLongW(h, -4) : GetWindowLongA(h, -4);      /* GWL_WNDPROC */
    if (!p) return 0;
    *r = wide ? CallWindowProcW((WNDPROC)(LONG_PTR)p, h, m, w, l) : CallWindowProcA((WNDPROC)(LONG_PTR)p, h, m, w, l);
    return 1;
}
static HWND tbfwd22(HWND h, UINT m, LPARAM l);
/* A flat toolbar asks its parent with NM_CUSTOMDRAW / CDDS_PREERASE whether
 * the parent paints the background.  Windows' toolbar says which part (its
 * client area; an empty rectangle only from one that is not flat), ReactOS's,
 * which RetroExtender gives the older systems, leaves the rectangle empty.
 * Eclipse's SWT fills that rectangle and says "done": what had been on the
 * screen before showed through all its toolbars (seen on NT 3.1). */
typedef struct { NMHDR h; DWORD stage; HDC dc; RECT r; } NMCD22;
static void preerase22(LPARAM l)
{
    NMCD22 *c = (NMCD22 *)l; char n[24];
    if (!l || IsBadReadPtr(c, sizeof *c) || c->h.code != (UINT)-12 /* NM_CUSTOMDRAW */ || c->stage != 3 /* CDDS_PREERASE */ || !IsRectEmpty(&c->r)) return;
    if (!IsWindow(c->h.hwndFrom) || !(GetWindowLongA(c->h.hwndFrom, GWL_STYLE) & 0x0800 /* TBSTYLE_FLAT */)) return;
    n[0] = 0; GetClassNameA(c->h.hwndFrom, n, sizeof n);
    if (!lstrcmpiA(n, "ToolbarWindow32")) GetClientRect(c->h.hwndFrom, &c->r);
}
int rexsh_editmsg(HWND h, UINT m, WPARAM w, LPARAM l, LRESULT *r);  /* shimapi404.c: an edit field's limit and places */
void rexsh_editrect(HWND h, UINT m, LPARAM *l, RECT *r, int sys);          /* the same: no rectangle is the whole field */
int rexsh_settext(HWND h, LPARAM l, int wide, LRESULT *r);        /* shimapi187.c: characters the bitmap fonts lack */
int rexsh_listpoint(HWND h, LPARAM l, LRESULT *r);                /* shimapi512.c: a list box's line under a point */
void rexsh_editlow(HWND h, UINT m, LPARAM l);                    /* shimapi404.c: a field too low for a line */
/* CB_GETEDITSEL with pointers: NT 3.1 writes the two numbers to these addresses in the memory of its window server, not in the
 * program's.  The program got nothing (probe SELPTR, 12 of 32 wrong), and where the server has no memory there its half of the
 * thread was gone: Double Commander and other programs made with Lazarus stood still for ever.  The answer itself has both */
static int editsel22(HWND h, WPARAM w, LPARAM l, int wide, LRESULT *r)
{
    DWORD v = GetVersion();
    if ((!w && !l) || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3) return 0;
    *r = wide ? SendMessageW(h, CB_GETEDITSEL, 0, 0) : SendMessageA(h, CB_GETEDITSEL, 0, 0);
    if (*r != CB_ERR) { if (w) *(DWORD *)w = LOWORD(*r); if (l) *(DWORD *)l = HIWORD(*r); }
    return 1;
}
REXAPI LRESULT WINAPI rex_SendMessageA(HWND h, UINT m, WPARAM w, LPARAM l)
{
    LRESULT r; int sv; RECT er;
    if (m == CB_GETEDITSEL && editsel22(h, w, l, 0, &r)) return r;
    if (m == EM_SETRECT || m == EM_SETRECTNP) rexsh_editrect(h, m, &l, &er, 0);
    msgtrace22(h, m, w); msgtrace22n(h, m, l); msgtrace22s(h, m, l, 0);
    if (m == LB_ADDSTRING || m == LB_INSERTSTRING || m == CB_ADDSTRING || m == CB_INSERTSTRING) rexsh_list_text(h, m, l, 0);
    if (m == 0x0230 && mdimenu22(h, &w, l)) return 0;
    if (m == WM_SETTEXT && l && rexsh_settext(h, l, 0, &r)) return r;
    if ((m == EM_LIMITTEXT || m == CB_LIMITTEXT || (m >= 0x00D5 && m <= 0x00D7)) && rexsh_editmsg(h, m, w, l, &r)) return r;
    if (m == 0x01A9 && rexsh_listpoint(h, l, &r)) return r;
    if (m == 0x0449 && rexsh_streamin(h, m, w, l, 0, &r)) return r;
    if (m == 0x0461 && rexsh_settextex(h, w, l, 0, &r)) return r;
    if (m > WM_USER && (m <= WM_USER + 29 || m == WM_USER + 64 || m == WM_USER + 66) && rexsh_rebar(h, m, w, l, 0, &r)) return r;
    if (m == 0x0172 || m == 0x0173) rexsh_static_image(h, &m, &w, &l);
    if (m == 0x00F6 || m == 0x00F7) rexsh_btnimage(h);
    if (m == WM_NOTIFY) { HWND p = tbfwd22(h, m, l); preerase22(l); if (p) h = p; }
    sv = erase22(m, w);
    if (paint22(h, m, w, l, 0, &r)) { if (sv) RestoreDC((HDC)w, sv); return r; }
    r = SendMessageA(h, m, w, l);
    if (sv) RestoreDC((HDC)w, sv);
    if (m == EM_SETRECT || m == EM_SETRECTNP) rexsh_editlow(h, m, l);
    return m == RX_WM_NOTIFYFORMAT ? format22(h, r, m, l) : r;
}
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
static void msgtrace22(HWND h, UINT m, WPARAM w)
{
    static int on = -1; char c[48];
    if (on < 0) { char v[4]; on = GetEnvironmentVariableA("REX_MSGTRACE", v, sizeof v) > 0; }
    if (!on) return;
    c[0] = 0; GetClassNameA(h, c, sizeof c);
    rexsh_trace("SendMessage", c, (DWORD)m, (DWORD)w);
}
static void msgtrace22n(HWND h, UINT m, LPARAM l)
{
    static int on = -1; char c[48];
    if (on < 0) { char v[4]; on = GetEnvironmentVariableA("REX_MSGTRACE", v, sizeof v) > 0; }
    if (!on || m != WM_NOTIFY || !l || IsBadReadPtr((void *)l, 12)) return;
    c[0] = 0; GetClassNameA(h, c, sizeof c);
    rexsh_trace("SendMessage WM_NOTIFY code", c, (DWORD)((NMHDR *)l)->code, (DWORD)(ULONG_PTR)((NMHDR *)l)->hwndFrom);
}
static void msgtrace22s(HWND h, UINT m, LPARAM l, int wide)                       /* the lines of lists: the string, the list's style */
{
    static int on = -1; char c[80]; int i;
    if (on < 0) { char v[4]; on = GetEnvironmentVariableA("REX_MSGTRACE", v, sizeof v) > 0; }
    if (!on || (m != LB_ADDSTRING && m != LB_INSERTSTRING && m != CB_ADDSTRING && m != CB_INSERTSTRING)) return;
    lstrcpyA(c, "line of a list: "); i = lstrlenA(c);
    if (!l || IsBadReadPtr((void *)l, 2)) lstrcpyA(c + i, "(no string)");
    else { const char *a = (const char *)l; for (; i < 78; i++) { WCHAR x = wide ? *(const WCHAR *)a : (WCHAR)(BYTE)*a; if (!x) break; c[i] = x < 256 ? (char)x : '?'; a += wide ? 2 : 1; if (!((ULONG_PTR)a & 0xFFF) && IsBadReadPtr(a, 2)) { i++; break; } } c[i] = 0; }
    rexsh_trace(c, "", (DWORD)GetWindowLongA(h, GWL_STYLE), (DWORD)l);
}
/* WM_NOTIFY from a toolbar's child window (a combo box put in the toolbar):
 * Windows' toolbar passes it on to the toolbar's parent; ReactOS's, which
 * RetroExtender gives NT 3.x (RXCOMCTL), keeps all but its own tooltip
 * notifications (measured: 7-Zip File Manager's address box, a ComboBoxEx in
 * a toolbar, sent CBEN_ENDEDITW to the toolbar on Enter on NT 3.1 and the
 * panel never saw it - Enter did nothing).  Such a notification goes to the
 * toolbar's parent here, as on Windows.  The sender need not be the toolbar's
 * child any more: 7-Zip makes the box in the toolbar and its rebar band takes
 * it over (measured: the box's parent was the rebar), the box still notifies
 * the toolbar, and on Windows the toolbar's parent (the rebar) passes it on. */
static void msgtrace22x(const char *what, HWND a, HWND b)
{
    static int on = -1;
    if (on < 0) { char v[4]; on = GetEnvironmentVariableA("REX_MSGTRACE", v, sizeof v) > 0; }
    if (on) rexsh_trace(what, "", (DWORD)(ULONG_PTR)a, (DWORD)(ULONG_PTR)b);
}
int rexsh_ros_here(void);                                      /* shimapi17.c: RXCOMCTL.DLL is ReactOS's */
static HWND tbfwd22(HWND h, UINT m, LPARAM l)
{
    char c[24]; NMHDR *n = (NMHDR *)l; HWND p;
    if (m != WM_NOTIFY || !l || IsBadReadPtr((void *)l, sizeof(NMHDR))) return NULL;
    if (!n->hwndFrom || n->hwndFrom == h || ((int)n->code <= -520 && (int)n->code >= -549)) return NULL;   /* TTN_* */
    c[0] = 0; GetClassNameA(h, c, sizeof c);
    if (lstrcmpiA(c, "ToolbarWindow32")) return NULL;
    if (!rexsh_ros_here() || IsChild(n->hwndFrom, h)) return NULL;        /* (Microsoft's own does it itself; a pager asks the toolbar in it for its size: Explorer's quick launch of Windows 2000 went round for ever) */
    { char k[24]; k[0] = 0; GetClassNameA(n->hwndFrom, k, sizeof k); if (!lstrcmpiA(k, "tooltips_class32")) return NULL; }
    p = GetParent(h);
    msgtrace22x("WM_NOTIFY to a toolbar: passed to its parent", n->hwndFrom, p);
    return p;
}
int rexsh_lvdraw(UINT m, LPARAM l, LRESULT *r, HDC *back); void rexsh_lvdrawn(HDC back);      /* shimapi473.c */
REXAPI LRESULT WINAPI rex_SendMessageW(HWND h, UINT m, WPARAM w, LPARAM l)
{
    LRESULT r; int sv; RECT er; HDC lv = NULL;
    if ((m == WM_DRAWITEM || m == WM_NOTIFY) && rexsh_lvdraw(m, l, &r, &lv)) return r;
    if (m == CB_GETEDITSEL && editsel22(h, w, l, 1, &r)) return r;
    if (m == EM_SETRECT || m == EM_SETRECTNP) rexsh_editrect(h, m, &l, &er, 0);
    msgtrace22(h, m, w); msgtrace22n(h, m, l); msgtrace22s(h, m, l, 1);
    if (m == LB_ADDSTRING || m == LB_INSERTSTRING || m == CB_ADDSTRING || m == CB_INSERTSTRING) rexsh_list_text(h, m, l, 1);
    if (m == 0x0230 && mdimenu22(h, &w, l)) return 0;
    if (m == WM_SETTEXT && l && rexsh_settext(h, l, 1, &r)) return r;
    if ((m == EM_LIMITTEXT || m == CB_LIMITTEXT || (m >= 0x00D5 && m <= 0x00D7)) && rexsh_editmsg(h, m, w, l, &r)) return r;
    if (m == 0x01A9 && rexsh_listpoint(h, l, &r)) return r;
    if (m == 0x0449 && rexsh_streamin(h, m, w, l, 1, &r)) return r;
    if (m == 0x0461 && rexsh_settextex(h, w, l, 1, &r)) return r;
    if (m > WM_USER && (m <= WM_USER + 29 || m == WM_USER + 64 || m == WM_USER + 66) && rexsh_rebar(h, m, w, l, 1, &r)) return r;
    if (m == 0x0172 || m == 0x0173) rexsh_static_image(h, &m, &w, &l);
    if (m == 0x00F6 || m == 0x00F7) rexsh_btnimage(h);
    if (m == WM_NOTIFY) { HWND p = tbfwd22(h, m, l); preerase22(l); if (p) h = p; }
    sv = erase22(m, w);
    if (paint22(h, m, w, l, 1, &r)) { if (sv) RestoreDC((HDC)w, sv); return r; }
    /* STM_SETIMAGE, STM_GETIMAGE and the button's two, sent wide to a procedure that is not: NT 3.51 does not know them on that way
     * and hands over 0 for the picture (measured: the pages of Windows Installer stayed white).  There is no text in them */
    r = (m == 0x0172 || m == 0x0173 || m == 0x00F6 || m == 0x00F7) && !IsWindowUnicode(h) ? SendMessageA(h, m, w, l) : SendMessageW(h, m, w, l);
    if (lv) rexsh_lvdrawn(lv);
    if (sv) RestoreDC((HDC)w, sv);
    if (m == EM_SETRECT || m == EM_SETRECTNP) rexsh_editlow(h, m, l);
    return m == RX_WM_NOTIFYFORMAT ? format22(h, r, m, l) : r;
}

/* the same for a dialog's control: a picture set with
 * SendDlgItemMessage(STM_SETIMAGE) is as usual as one with SendMessage */
REXAPI LRESULT WINAPI rex_SendDlgItemMessageA(HWND d, int id, UINT m, WPARAM w, LPARAM l) { HWND c = GetDlgItem(d, id); return c ? rex_SendMessageA(c, m, w, l) : 0; }
REXAPI LRESULT WINAPI rex_SendDlgItemMessageW(HWND d, int id, UINT m, WPARAM w, LPARAM l) { HWND c = GetDlgItem(d, id); return c ? rex_SendMessageW(c, m, w, l) : 0; }

/* Is `name` one of this file's functions that must replace the system's own
 * on this host?  (rexh_text() in rexhost.h mirrors this for install time.) */
int rexsh_text_override(const char *name)
{
    DWORD v = GetVersion();
    if (v & 0x80000000UL) return 0;
    if (!rexl_ncmp(name, "SendMessageA") || !rexl_ncmp(name, "SendMessageW") || !rexl_ncmp(name, "SendDlgItemMessageA") || !rexl_ncmp(name, "SendDlgItemMessageW")) return LOBYTE(LOWORD(v)) < 4;
    if (!rexl_ncmp(name, "DrawTextA") || !rexl_ncmp(name, "DrawTextW")) return oldtext22();
    return 0;
}
