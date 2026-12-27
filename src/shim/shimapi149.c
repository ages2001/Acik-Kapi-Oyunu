/*
 * shimapi149.c - RetroExtender shim, batch 149: fonts of later systems by
 *                their kind (Windows NT 3.x and 4.0)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * A font name NT 3.1 does not have ends in its font mapper.  Measured there
 * for eighteen names, six sizes and two weights: whatever is asked for -
 * Consolas, Lucida Console, Georgia, with or without the family bits - becomes
 * Arial or MS Sans Serif.  For Segoe UI, Tahoma, Verdana that is what one
 * wants; a hex editor or a source view in Consolas is not usable in a
 * proportional font, and a serif text face should stay one.
 *
 * CreateFont(Indirect)A / W: such a name, when no font of it is installed,
 * is replaced by the font of its kind every NT 3.x has - Courier New or Times
 * New Roman; the entry a user makes in FontSubstitutes comes first (shimapi108.c
 * reads the same key).  All other names go to the system as they are.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "../uni/uniface.h"

#define REXAPI
static const WCHAR *const FIXED149[] = { L"Consolas", L"Lucida Console", L"Cascadia Mono", L"Cascadia Code", L"Andale Mono", L"Lucida Sans Typewriter", L"DejaVu Sans Mono", L"Monaco", L"Menlo", L"Courier Std", NULL };
static const WCHAR *const SERIF149[] = { L"Cambria", L"Georgia", L"Palatino Linotype", L"Book Antiqua", L"Constantia", L"Garamond", L"Times", L"Sylfaen", L"Century Schoolbook", L"Bookman Old Style", NULL };
static int nt149(void) { DWORD v = GetVersion(); return (v & 0x80000000UL) ? 0 : LOBYTE(LOWORD(v)); }
static FARPROC g149(const char *fn) { HMODULE m = GetModuleHandleA("GDI32.DLL"); return m ? GetProcAddress(m, fn) : NULL; }
static int CALLBACK one149(const LOGFONTW *l, const TEXTMETRICW *t, DWORD ty, LPARAM p) { (void)l; (void)t; (void)ty; *(int *)p = 1; return 0; }
static int there149(const WCHAR *f)                              /* a font of that name, or the user's entry for it */
{
    typedef int (WINAPI *P)(HDC, LPCWSTR, FONTENUMPROCW, LPARAM); P en = (P)g149("EnumFontFamiliesW"); HKEY key; DWORD n = 0, ty; int there = 0; HDC dc = GetDC(NULL);
    if (en) en(dc, f, (FONTENUMPROCW)one149, (LPARAM)&there);
    ReleaseDC(NULL, dc);
    if (!there && RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\FontSubstitutes", 0, KEY_READ, &key) == ERROR_SUCCESS) {
        there = RegQueryValueExW(key, f, NULL, &ty, NULL, &n) == ERROR_SUCCESS;
        RegCloseKey(key);
    }
    return there;
}
/* Segoe UI and Segoe UI Variable (Windows Vista to 11): RexUI, the free font
 * of the same widths in the REXFONTS folder (runtime/fonts/REXUI.TXT).  Its
 * name for F, NULL: another font, or RexUI is not there.  A real Segoe UI in
 * REXFONTS or in the system is found before this is asked. */
const WCHAR *rexsh_segoe(const WCHAR *f)
{
    static const WCHAR sg[] = L"segoe ui"; static int have = -1; WCHAR b[LF_FACESIZE]; const WCHAR *r; int i;
    for (i = 0; i < LF_FACESIZE - 1 && f[i]; i++) b[i] = (WCHAR)(f[i] >= 'A' && f[i] <= 'Z' ? f[i] + 32 : f[i]);
    b[i] = 0;
    for (i = 0; sg[i]; i++) if (b[i] != sg[i]) return NULL;
    if ((b[i] && b[i] != ' ') || wcsstr(b, L"symbol") || wcsstr(b, L"emoji") || wcsstr(b, L"historic")) return NULL;
    if (have <= 0) have = there149(L"RexUI");
    if (!have) return NULL;
    r = wcsstr(b, L"semilight") || wcsstr(b, L"semilig") ? L"RexUI Semilight" : wcsstr(b, L"light") ? L"RexUI Light" : wcsstr(b, L"semib") ? L"RexUI Semibold" : L"RexUI";
    return r;
}
/* The face for a font of height h (a LOGFONT's), width w, family bits pf that
 * is asked for by the name F: 1, F has another name now.
 *
 * NT 4.0 (measured on SP1, probe GDXTEST) takes the bold System font for a
 * name it does not know, whatever the weight: Rufus (Segoe UI), WinRAR
 * (MS Shell Dlg 2) and BOOTICE looked shouted.  There every name without a
 * font is given one of its kind: MS Sans Serif in the sizes it has, else
 * Arial, for everything that is neither fixed nor serif.
 *
 * Windows 2000 does the same with "Segoe UI Symbol" (seen: Rufus, bold and a
 * quarter too wide).  It and XP have Tahoma, which is what Segoe UI took the
 * place of: the Segoe UI names are Tahoma there, other unknown ones Arial. */
int rexsh_face(WCHAR *f, int h, int w, int pf, int cs)
{
    static WCHAR last[16][LF_FACESIZE]; static signed char kind[16]; static DWORD at[16]; static int next; static int cons = -1;      /* the names met last: 0 leave, 1 fixed, 2 serif, 3 another one */
    int i, k = 0, nt = nt149(); DWORD now;
    if (!f[0] || !nt || nt > 5 || (cs == SYMBOL_CHARSET && nt >= 4)) return 0;
    now = GetTickCount();
    for (i = 0; i < 16; i++) if (last[i][0] && !lstrcmpiW(last[i], f)) { k = kind[i]; if (nt == 3 || now - at[i] < 2000) goto have; break; }      /* (a program may bring its fonts at any time) */
    if (i == 16) { i = next; next = (next + 1) & 15; }
    k = nt >= 4 || rexsh_segoe(f) ? 3 : 0;
    { int j; for (j = 0; FIXED149[j]; j++) if (!lstrcmpiW(f, FIXED149[j])) k = 1; for (j = 0; SERIF149[j]; j++) if (!lstrcmpiW(f, SERIF149[j])) k = 2; }
    if (k && there149(f)) k = 0;
    lstrcpyW(last[i], f); kind[i] = (signed char)k; at[i] = now;
have:
    if (!k) return 0;
    /* Segoe UI: small letters stay in the fonts made for few pixels (below) */
    if (k == 3 && (w || h <= -14 || h >= 19)) { const WCHAR *u = rexsh_segoe(f); if (u) { lstrcpyW(f, u); return 1; } }
    if (k == 3) { if ((pf & 3) == FIXED_PITCH || (pf & 0xF0) == FF_MODERN) k = 1; else if ((pf & 0xF0) == FF_ROMAN) k = 2; }
    if (k == 1) {
        if (cons < 0) cons = nt >= 4 && there149(L"Lucida Console");
        lstrcpyW(f, cons ? L"Lucida Console" : L"Courier New");
    } else if (k == 2) lstrcpyW(f, L"Times New Roman");
    else if (nt == 5) {
        static const WCHAR sg[] = L"segoe ui"; static int tah = -1;
        for (i = 0; sg[i] && (f[i] >= 'A' && f[i] <= 'Z' ? f[i] + 32 : f[i]) == sg[i]; i++) ;
        if (tah < 0) tah = there149(L"Tahoma");
        lstrcpyW(f, !sg[i] && tah ? L"Tahoma" : L"Arial");
    } else {
        static const BYTE em[6] = { 11, 13, 16, 19, 24, 32 }, cell[6] = { 13, 16, 20, 24, 29, 37 };                 /* MS Sans Serif 8 to 24 at 96 dots an inch */
        int fit = !h;
        for (i = 0; i < 6 && !fit; i++) { int d = h < 0 ? -h - em[i] : h - cell[i]; if (d >= -1 && d <= 1) fit = 1; }
        lstrcpyW(f, fit && !w ? L"MS Sans Serif" : L"Arial");
    }
    return 1;
}
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
static HFONT made149(HFONT f, const LOGFONTA *a, const LOGFONTW *w, const void *ra)      /* REX_TRACE_FONT=1 (see DeleteObject, shimapi17.c) */
{
    static int tr = -1; char v[4], t[120], n[LF_FACESIZE * 2]; const LOGFONTA *l = a ? a : (const LOGFONTA *)w;
    if (tr < 0) tr = GetEnvironmentVariableA("REX_TRACE_FONT", v, sizeof v) > 0;
    if (!tr) return f;
    if (a) { strncpy(n, a->lfFaceName, LF_FACESIZE - 1); n[LF_FACESIZE - 1] = 0; } else { n[0] = 0; WideCharToMultiByte(CP_ACP, 0, w->lfFaceName, -1, n, sizeof n, NULL, NULL); }
    wsprintfA(t, "\"%s\" %ld weight %ld set %u", n, l->lfHeight, l->lfWeight, (UINT)l->lfCharSet); rexsh_trace("font made", t, (DWORD)(ULONG_PTR)f, (DWORD)(ULONG_PTR)ra);
    return f;
}
REXAPI HFONT WINAPI rex_CreateFontIndirectW(const LOGFONTW *l)
{
    typedef HFONT (WINAPI *P)(const LOGFONTW *); static P f; LOGFONTW w;
    if (!f) f = (P)g149("CreateFontIndirectW");
    if (!f) return NULL;
    if (!l) return f(l);
    w = *l; w.lfFaceName[LF_FACESIZE - 1] = 0;
    rexsh_face(w.lfFaceName, (int)w.lfHeight, (int)w.lfWidth, w.lfPitchAndFamily, w.lfCharSet);
    return made149(f(&w), NULL, &w, ((void *const *)&l)[-1]);
}
REXAPI HFONT WINAPI rex_CreateFontIndirectA(const LOGFONTA *l)
{
    typedef HFONT (WINAPI *P)(const LOGFONTA *); static P f; LOGFONTA a; WCHAR n[LF_FACESIZE];
    if (!f) f = (P)g149("CreateFontIndirectA");
    if (!f) return NULL;
    if (!l) return f(l);
    a = *l; a.lfFaceName[LF_FACESIZE - 1] = 0;
    rexface_lf(&a);                                             /* Windows 9x */
    if (!(GetVersion() & 0x80000000UL) && a.lfFaceName[0] && MultiByteToWideChar(CP_ACP, 0, a.lfFaceName, -1, n, LF_FACESIZE) && rexsh_face(n, (int)a.lfHeight, (int)a.lfWidth, a.lfPitchAndFamily, a.lfCharSet))
        WideCharToMultiByte(CP_ACP, 0, n, -1, a.lfFaceName, LF_FACESIZE, NULL, NULL);
    return made149(f(&a), &a, NULL, ((void *const *)&l)[-1]);
}
#define ARGS149(C) int h, int w, int e, int o, int wt, DWORD it, DWORD un, DWORD so, DWORD cs, DWORD op, DWORD cp, DWORD q, DWORD pf, C face
#define FILL149(L) L l; int i = 0; memset(&l, 0, sizeof l); l.lfHeight = h; l.lfWidth = w; l.lfEscapement = e; l.lfOrientation = o; l.lfWeight = wt; l.lfItalic = (BYTE)it; l.lfUnderline = (BYTE)un; \
    l.lfStrikeOut = (BYTE)so; l.lfCharSet = (BYTE)cs; l.lfOutPrecision = (BYTE)op; l.lfClipPrecision = (BYTE)cp; l.lfQuality = (BYTE)q; l.lfPitchAndFamily = (BYTE)pf; \
    if (face) for (; face[i] && i < LF_FACESIZE - 1; i++) l.lfFaceName[i] = face[i];
REXAPI HFONT WINAPI rex_CreateFontW(ARGS149(LPCWSTR)) { FILL149(LOGFONTW) return rex_CreateFontIndirectW(&l); }
REXAPI HFONT WINAPI rex_CreateFontA(ARGS149(LPCSTR)) { FILL149(LOGFONTA) return rex_CreateFontIndirectA(&l); }
