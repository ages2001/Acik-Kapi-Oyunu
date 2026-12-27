/*
 * uniface.h - the user interface fonts of later systems on Windows 95 and 98
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * "MS Shell Dlg 2", Tahoma, Segoe UI: every program since Windows 2000 names
 * one of them in its dialogs.  Windows 95 has none of them and its font
 * mapper takes the bold System font instead: measured with BOOTICE ("Tahoma")
 * and WinRAR ("MS Shell Dlg 2"), whose dialogs became half as wide again and
 * did not fit on the screen.  The system's own cure is a list of substitutes
 * in WIN.INI ("MS Shell Dlg=MS Sans Serif"); it is read here first and never
 * changed.  A font that is neither there nor installed is replaced by the one
 * of its kind the system has.  Nothing happens on Windows NT (shimapi149.c).
 *
 * Used by REXUNI (the *W functions) and REXSHIM (the *A ones).
 *
 * rexdlg_align: a dialog's centred and right-aligned edit fields of one line,
 * which Windows 95 and NT 3.1 - 4.0 do not have (../shim/shimapi338.c).
 */
#ifndef UNIFACE_H
#define UNIFACE_H

#include <windows.h>
#include <string.h>

static int CALLBACK rexface_one(const LOGFONTA *l, const TEXTMETRICA *t, DWORD ty, LPARAM p) { (void)l; (void)t; (void)ty; *(int *)p = 1; return 0; }
/* what stands in for this font: 0 nothing (it is there), 1 a sans serif, 2 one of fixed width, 3 a serif */
static int rexface_kind(const char *f, BYTE pitch, BYTE charset)
{
    static const char *const FIXED[] = { "Consolas", "Lucida Console", "Cascadia Mono", "Cascadia Code", "Andale Mono", "Lucida Sans Typewriter", "DejaVu Sans Mono", "Monaco", "Menlo", NULL };
    static const char *const SERIF[] = { "Cambria", "Georgia", "Palatino Linotype", "Book Antiqua", "Constantia", "Garamond", "Sylfaen", "Century Schoolbook", "Bookman Old Style", NULL };
    static const char *const SIGNS[] = { "Webdings", "Wingdings 2", "Wingdings 3", "Marlett", "Segoe MDL2 Assets", "Segoe Fluent Icons", "Segoe UI Symbol", "Segoe UI Emoji", "Cambria Math", "MS Reference Specialty", NULL };
    static char last[12][LF_FACESIZE]; static signed char kind[12]; static int at;
    char v[LF_FACESIZE + 8]; int i, k = 1, there = 0; HDC dc;
    if (!(GetVersion() & 0x80000000UL) || !f[0] || f[0] == '@' || charset == SYMBOL_CHARSET) return 0;
    for (i = 0; i < 12; i++) if (last[i][0] && !lstrcmpiA(last[i], f)) { k = kind[i]; goto have; }
    dc = GetDC(NULL);
    EnumFontFamiliesA(dc, f, (FONTENUMPROCA)rexface_one, (LPARAM)&there);
    ReleaseDC(NULL, dc);
    if (there || GetProfileStringA("FontSubstitutes", f, "", v, sizeof v)) k = 0;
    else {
        for (i = 0; SIGNS[i]; i++) if (!lstrcmpiA(f, SIGNS[i])) k = 0;
        for (i = 0; FIXED[i]; i++) if (!lstrcmpiA(f, FIXED[i])) k = 2;
        for (i = 0; SERIF[i]; i++) if (!lstrcmpiA(f, SERIF[i])) k = 3;
    }
    if (lstrlenA(f) < LF_FACESIZE) { i = at; at = (at + 1) % 12; last[i][0] = 0; kind[i] = (signed char)k; lstrcpyA(last[i], f); }
have:
    if (k == 1) {                                               /* a name not known here: by what the program says about it */
        if ((pitch & 0xF0) == FF_SCRIPT || (pitch & 0xF0) == FF_DECORATIVE) return 0;
        if ((pitch & 3) == FIXED_PITCH || (pitch & 0xF0) == FF_MODERN) return 2;
        if ((pitch & 0xF0) == FF_ROMAN) return 3;
    }
    return k;
}
/* Segoe UI from 14 points of height on: RexUI where its files are there (../shim/shimapi149.c, runtime/fonts/REXUI.TXT) */
static const char *rexface_segoe(const char *f, int height, int turned)
{
    static int have; HDC dc; char b[LF_FACESIZE + 1]; int i;
    if (!turned && height > -14 && height < 19) return NULL;
    for (i = 0; i < LF_FACESIZE - 1 && f[i]; i++) b[i] = f[i];
    b[i] = 0; CharLowerA(b);
    if (memcmp(b, "segoe ui", 8) || (b[8] && b[8] != ' ') || strstr(b, "symbol") || strstr(b, "emoji") || strstr(b, "historic")) return NULL;
    if (!have) { dc = GetDC(NULL); i = 0; EnumFontFamiliesA(dc, "RexUI", (FONTENUMPROCA)rexface_one, (LPARAM)&i); ReleaseDC(NULL, dc); if (!(have = i)) return NULL; }
    return strstr(b, "semilig") ? "RexUI Semilight" : strstr(b, "light") ? "RexUI Light" : strstr(b, "semib") ? "RexUI Semibold" : "RexUI";
}
/* height as in LOGFONT; turned: not horizontal (no bitmap font then) */
static const char *rexface_for(const char *f, int height, int turned, BYTE pitch, BYTE charset)
{
    int k = rexface_kind(f, pitch, charset);
    if (!k) return NULL;
    { const char *u = rexface_segoe(f, height, turned); if (u) return u; }
    if (k == 2) return "Courier New";
    if (k == 3) return "Times New Roman";
    return !turned && height >= -16 && height <= 20 ? "MS Sans Serif" : "Arial";
}
/* Half bold (600, FW_SEMIBOLD: headings of today's programs): Windows 95 takes the regular face and thickens it, but
 * says the width of the bold one - the letters of "Drive Properties" in Rufus 4.16 touched each other (WGTTEST: 154
 * points said, 137 drawn; from 650 on it takes the bold face, 151 and 151).  Windows NT takes the bold one at 600. */
static int rexface_weight(int w) { return (GetVersion() & 0x80000000UL) && w > 550 && w < 650 ? FW_BOLD : w; }
static void rexface_lf(LOGFONTA *l)
{
    const char *n; l->lfFaceName[LF_FACESIZE - 1] = 0;
    l->lfWeight = rexface_weight((int)l->lfWeight);
    n = rexface_for(l->lfFaceName, (int)l->lfHeight, l->lfEscapement != 0 || l->lfWidth != 0, l->lfPitchAndFamily, l->lfCharSet);
    if (n) lstrcpyA(l->lfFaceName, n);
}
/* a dialog template with another font, in the process heap; NULL: it stays as it is */
static BYTE *rexface_dlg(const BYTE *t, DWORD cb)
{
    const WORD *w, *e, *q; int ex, i, n, points; DWORD style, a, b, k; char f[LF_FACESIZE]; const char *to; BYTE *c;
    if (!t || cb < 24 || !(GetVersion() & 0x80000000UL)) return NULL;
    ex = ((const WORD *)t)[0] == 1 && ((const WORD *)t)[1] == 0xFFFF; style = *(const DWORD *)(t + (ex ? 12 : 0));
    if (!(style & 0x40 /* DS_SETFONT */)) return NULL;
    w = (const WORD *)(t + (ex ? 26 : 18)); e = (const WORD *)(t + (cb & ~1UL));
    for (i = 0; i < 3; i++) { if (w >= e) return NULL; if (*w == 0xFFFF) w += 2; else { while (w < e && *w) w++; w++; } }      /* menu, class, title */
    if (w + 4 >= e) return NULL;
    points = *w; w += ex ? 3 : 1;
    for (q = w; q < e && *q; q++) ;
    if (q >= e || q - w >= LF_FACESIZE) return NULL;
    for (n = 0; w + n < q; n++) { if (w[n] > 0x7E) return NULL; f[n] = (char)w[n]; }
    f[n] = 0;
    to = rexface_for(f, -(points * 96 + 36) / 72, 0, 0, ex ? ((const BYTE *)(w - 1))[1] : DEFAULT_CHARSET);
    if (!to) return NULL;
    a = (DWORD)((const BYTE *)(q + 1) - t); a = (a + 3) & ~3UL;                                                     /* the controls: here before ... */
    k = (DWORD)((const BYTE *)w - t); b = (k + (DWORD)(lstrlenA(to) + 1) * 2 + 3) & ~3UL;                              /* ... and there now */
    if (a > cb) a = cb;
    c = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, b + (cb - a) + 16);
    if (!c) return NULL;
    memcpy(c, t, k);
    for (i = 0; to[i]; i++) ((WORD *)(c + k))[i] = (WORD)(BYTE)to[i];
    memcpy(c + b, t + a, cb - a);
    return c;
}
/* ES_CENTER / ES_RIGHT without ES_MULTILINE: set it, and 8000h as the mark.  How many there are; set: 0 counts only. */
static int rexdlg_align(BYTE *t, DWORD cb, int set)
{
    const WORD *w = (const WORD *)t, *e; int ex = w[0] == 1 && w[1] == 0xFFFF, i, k, n, hits = 0; DWORD style, st, *p; BYTE *q;
    style = *(const DWORD *)(t + (ex ? 12 : 0)); n = *(const WORD *)(t + (ex ? 16 : 8));
    e = cb == 0xFFFFFFFFUL ? (const WORD *)~(ULONG_PTR)1 : (const WORD *)(t + (cb & ~1UL));
    w = (const WORD *)(t + (ex ? 26 : 18));
#define REXDLG_SKIP(w) if (*(w) == 0xFFFF) (w) += 2; else { while ((w) < e && *(w)) (w)++; (w)++; }
    for (i = 0; i < 3; i++) { if (w >= e) return hits; REXDLG_SKIP(w) }
    if (style & 0x40) { w += ex ? 3 : 1; while (w < e && *w) w++; w++; }
    for (i = 0; i < n; i++) {
        q = t + (((const BYTE *)w - t + 3) & ~3L);
        if ((const WORD *)(q + (ex ? 28 : 22)) >= e) return hits;
        p = (DWORD *)(q + (ex ? 8 : 0)); st = *p; w = (const WORD *)(q + (ex ? 24 : 18));
        k = w[0] == 0xFFFF ? w[1] == 0x81 : (w[0] | 32) == 'e' && (w[1] | 32) == 'd' && (w[2] | 32) == 'i' && (w[3] | 32) == 't' && !w[4];
        if (k && (st & 3) && !(st & (4 /* ES_MULTILINE */ | 0x20 /* ES_PASSWORD */))) { hits++; if (set) *p = st | 0x8004; }
        REXDLG_SKIP(w)
        if (w >= e) return hits;
        REXDLG_SKIP(w)
        if (w >= e) return hits;
        w = (const WORD *)((const BYTE *)w + 2 + *w);
    }
    return hits;
}
#endif
