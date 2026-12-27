/*
 * shimapi108.c - RetroExtender shim, batch 108: font names of later systems
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows gives a name that is no font but has an entry in FontSubstitutes
 * the font it stands for: EnumFontFamilies("Helv") reports Arial.  Windows
 * NT 3.1 has Arial, Times New Roman and Courier New, no Tahoma, Microsoft
 * Sans Serif or Segoe UI, and no substitutes for them.
 *
 * Measured on NT 3.1: the .NET Framework's System.Windows.Forms asks GDI+
 * for its default font - the system's (MS Sans Serif: not TrueType, GDI+
 * refuses it as on every Windows), then "Tahoma", then the generic sans
 * serif family ("Microsoft Sans Serif", "Tahoma" in ReactOS's GDIPLUS) -
 * and ended with an ArgumentException, because none exists.
 *
 * EnumFontFamilies with a face name nothing was found for:
 *   - every caller: the name's entry in FontSubstitutes, as Windows does;
 *   - GDIPLUS.DLL: also the table below.  GDI+ takes the real name from the
 *     answer (Arial) and creates its fonts with that.  Other programs are
 *     told the truth: a program that looks for Segoe UI before it uses it
 *     must not find it.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

#ifndef REXAPI
#define REXAPI
#endif

static const struct { const WCHAR *name; const WCHAR *stand; } SUB108[] = {
    { L"Tahoma", L"Arial" }, { L"Microsoft Sans Serif", L"Arial" }, { L"MS Shell Dlg", L"Arial" }, { L"MS Shell Dlg 2", L"Arial" },
    { L"MS Sans Serif", L"Arial" }, { L"Segoe UI", L"Arial" }, { L"Verdana", L"Arial" }, { L"Calibri", L"Arial" }, { L"Trebuchet MS", L"Arial" },
    { L"Lucida Sans Unicode", L"Arial" }, { L"Lucida Grande", L"Arial" }, { L"Helvetica", L"Arial" }, { L"Arial Unicode MS", L"Arial" },
    { L"Cambria", L"Times New Roman" }, { L"Georgia", L"Times New Roman" }, { L"MS Serif", L"Times New Roman" }, { L"Palatino Linotype", L"Times New Roman" },
    { L"Consolas", L"Courier New" }, { L"Lucida Console", L"Courier New" }, { L"Courier", L"Courier New" }
};

typedef struct { FONTENUMPROCW fn; LPARAM lp; int n, tt; } EF108;
static int CALLBACK ef108(const LOGFONTW *lf, const TEXTMETRICW *tm, DWORD type, LPARAM p)
{
    EF108 *c = (EF108 *)p;
    c->n++;
    if (type & TRUETYPE_FONTTYPE) c->tt++;
    return c->fn(lf, tm, type, c->lp);
}

/* does the address belong to GDIPLUS.DLL (the program's copy or the system's)? */
static int gdiplus108(const void *ra)
{
    static const BYTE *b, *e;
    HMODULE m = GetModuleHandleA("GDIPLUS.DLL");
    if (!m) return 0;
    if ((const BYTE *)m != b) {
        const IMAGE_DOS_HEADER *dh = (const IMAGE_DOS_HEADER *)m;
        e = (const BYTE *)m + ((const IMAGE_NT_HEADERS *)((const BYTE *)m + dh->e_lfanew))->OptionalHeader.SizeOfImage;
        b = (const BYTE *)m;
    }
    return (const BYTE *)ra >= b && (const BYTE *)ra < e;
}

static int regsub108(const WCHAR *face, WCHAR *out)
{
    HKEY k; WCHAR v[LF_FACESIZE + 40]; DWORD cb = sizeof v - sizeof(WCHAR), ty = 0; int i, r = 0;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\FontSubstitutes", 0, KEY_READ, &k) != ERROR_SUCCESS) return 0;
    memset(v, 0, sizeof v);
    if (RegQueryValueExW(k, face, NULL, &ty, (BYTE *)v, &cb) == ERROR_SUCCESS && ty == REG_SZ && v[0]) {
        for (i = 0; v[i] && v[i] != ',' && i < LF_FACESIZE - 1; i++) out[i] = v[i];      /* ("Arial,204": the character set is not used) */
        out[i] = 0; r = i > 0;
    }
    RegCloseKey(k);
    return r;
}

const WCHAR *rexsh_segoe(const WCHAR *f);                       /* shimapi149.c */
static const WCHAR *stand108(const WCHAR *face, const void *ra, WCHAR *buf)
{
    int i;
    if (regsub108(face, buf) && lstrcmpiW(buf, face)) return buf;
    if (gdiplus108(ra) && rexsh_segoe(face)) return rexsh_segoe(face);
    if (gdiplus108(ra))
        for (i = 0; i < (int)(sizeof SUB108 / sizeof SUB108[0]); i++)
            if (!lstrcmpiW(face, SUB108[i].name)) return SUB108[i].stand;
    return NULL;
}

REXAPI int WINAPI rex_EnumFontFamiliesW(HDC dc, LPCWSTR face, FONTENUMPROCW fn, LPARAM lp)
{
    typedef int (WINAPI *P)(HDC, LPCWSTR, FONTENUMPROCW, LPARAM);
    static P real;
    const void *ra = ((void *const *)&dc)[-1];         /* the caller */
    EF108 c; int r; WCHAR buf[LF_FACESIZE]; const WCHAR *s;
    if (!real) real = (P)GetProcAddress(GetModuleHandleA("GDI32.DLL"), "EnumFontFamiliesW");
    if (!real) return 0;
    if (!face || !face[0] || !fn || lstrlenW(face) >= LF_FACESIZE) return real(dc, face, fn, lp);
    c.fn = fn; c.lp = lp; c.n = c.tt = 0;
    r = real(dc, face, (FONTENUMPROCW)ef108, (LPARAM)&c);
    /* nothing of that name (GDI+: nothing TrueType - it skips the others) */
    if (c.tt || (c.n && !gdiplus108(ra)) || (s = stand108(face, ra, buf)) == NULL) return r;
    return real(dc, s, fn, lp);
}

/* GdipCreateHalftonePalette of the ReactOS / Wine GDI+ is a stub that returns
 * NULL.  Windows Forms takes the colour table of its paint buffer from it on
 * displays of 256 colours and less; without one it had no buffer and drew
 * into the 1 x 1 bitmap of an empty memory DC (measured on NT 3.1, 16
 * colours: every control stayed blank).  The palette is GDI+'s 8-bit halftone
 * one: the 16 VGA colours in GDI's order, a gap, the 6 x 6 x 6 cube. */
REXAPI HPALETTE WINAPI rex_GdipCreateHalftonePalette(void)
{
    typedef HPALETTE (WINAPI *P)(void);
    static const BYTE step[6] = { 0x00, 0x33, 0x66, 0x99, 0xCC, 0xFF };
    struct { WORD ver, n; PALETTEENTRY e[256]; } lp;
    HMODULE m = GetModuleHandleA("GDIPLUS.DLL"); P real = m ? (P)GetProcAddress(m, "GdipCreateHalftonePalette") : NULL;
    HPALETTE h = real ? real() : NULL; int i;
    if (h) return h;
    memset(&lp, 0, sizeof lp); lp.ver = 0x300; lp.n = 256;
    for (i = 0; i < 16; i++) {
        BYTE v = (BYTE)(i < 8 ? 0x80 : 0xFF);
        if (i & 1) lp.e[i].peRed = v;
        if (i & 2) lp.e[i].peGreen = v;
        if (i & 4) lp.e[i].peBlue = v;
    }
    lp.e[7].peRed = lp.e[7].peGreen = lp.e[7].peBlue = 0xC0;
    lp.e[8].peRed = lp.e[8].peGreen = lp.e[8].peBlue = 0x80;
    for (i = 40; i < 256; i++) {
        lp.e[i].peBlue = step[(i - 40) % 6]; lp.e[i].peGreen = step[(i - 40) / 6 % 6]; lp.e[i].peRed = step[(i - 40) / 36];
    }
    return CreatePalette((const LOGPALETTE *)&lp);
}

/* asked by RexWantsOverride (shimapi17.c) and, for imports, rexh_fontsub in rexhost.h */
int rexsh_fontsub_override(const char *name)
{
    DWORD v = GetVersion();
    if (!rexl_ncmp(name, "GdipCreateHalftonePalette")) return 1;
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4) return 0;
    return !rexl_ncmp(name, "EnumFontFamiliesW");
}
