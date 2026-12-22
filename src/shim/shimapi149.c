/*
 * shimapi149.c - RetroExtender shim, batch 149: fonts of later systems by
 *                their kind (Windows NT 3.x)
 * by ages2001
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
static int nt3_149(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3; }
static FARPROC g149(const char *fn) { HMODULE m = GetModuleHandleA("GDI32.DLL"); return m ? GetProcAddress(m, fn) : NULL; }
static int CALLBACK one149(const LOGFONTW *l, const TEXTMETRICW *t, DWORD ty, LPARAM p) { (void)l; (void)t; (void)ty; *(int *)p = 1; return 0; }

static void face149(WCHAR *f)
{
    static WCHAR last[8][LF_FACESIZE]; static signed char kind[8]; static int at;         /* the names met last: 0 leave, 1 fixed, 2 serif */
    int i, k = 0, there = 0; HDC dc;
    if (!f[0] || !nt3_149()) return;
    for (i = 0; i < 8; i++) if (last[i][0] && !lstrcmpiW(last[i], f)) { k = kind[i]; goto have; }
    for (i = 0; FIXED149[i]; i++) if (!lstrcmpiW(f, FIXED149[i])) k = 1;
    for (i = 0; SERIF149[i]; i++) if (!lstrcmpiW(f, SERIF149[i])) k = 2;
    if (k) {
        typedef int (WINAPI *P)(HDC, LPCWSTR, FONTENUMPROCW, LPARAM); P en = (P)g149("EnumFontFamiliesW"); HKEY key; DWORD n = 0, ty;
        dc = GetDC(NULL);
        if (en) en(dc, f, (FONTENUMPROCW)one149, (LPARAM)&there);
        ReleaseDC(NULL, dc);
        if (!there && RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\FontSubstitutes", 0, KEY_READ, &key) == ERROR_SUCCESS) {
            there = RegQueryValueExW(key, f, NULL, &ty, NULL, &n) == ERROR_SUCCESS;
            RegCloseKey(key);
        }
        if (there) k = 0;
    }
    i = at; at = (at + 1) & 7;
    lstrcpyW(last[i], f); kind[i] = (signed char)k;
have:
    if (k) lstrcpyW(f, k == 1 ? L"Courier New" : L"Times New Roman");
}
REXAPI HFONT WINAPI rex_CreateFontIndirectW(const LOGFONTW *l)
{
    typedef HFONT (WINAPI *P)(const LOGFONTW *); static P f; LOGFONTW w;
    if (!f) f = (P)g149("CreateFontIndirectW");
    if (!f) return NULL;
    if (!l) return f(l);
    w = *l; w.lfFaceName[LF_FACESIZE - 1] = 0;
    face149(w.lfFaceName);
    return f(&w);
}
REXAPI HFONT WINAPI rex_CreateFontIndirectA(const LOGFONTA *l)
{
    typedef HFONT (WINAPI *P)(const LOGFONTA *); static P f; LOGFONTA a; WCHAR n[LF_FACESIZE];
    if (!f) f = (P)g149("CreateFontIndirectA");
    if (!f) return NULL;
    if (!l) return f(l);
    a = *l; a.lfFaceName[LF_FACESIZE - 1] = 0;
    rexface_lf(&a);                                             /* Windows 9x */
    if (nt3_149() && a.lfFaceName[0] && MultiByteToWideChar(CP_ACP, 0, a.lfFaceName, -1, n, LF_FACESIZE)) {
        face149(n);
        WideCharToMultiByte(CP_ACP, 0, n, -1, a.lfFaceName, LF_FACESIZE, NULL, NULL);
    }
    return f(&a);
}
#define ARGS149(C) int h, int w, int e, int o, int wt, DWORD it, DWORD un, DWORD so, DWORD cs, DWORD op, DWORD cp, DWORD q, DWORD pf, C face
#define FILL149(L) L l; int i = 0; memset(&l, 0, sizeof l); l.lfHeight = h; l.lfWidth = w; l.lfEscapement = e; l.lfOrientation = o; l.lfWeight = wt; l.lfItalic = (BYTE)it; l.lfUnderline = (BYTE)un; \
    l.lfStrikeOut = (BYTE)so; l.lfCharSet = (BYTE)cs; l.lfOutPrecision = (BYTE)op; l.lfClipPrecision = (BYTE)cp; l.lfQuality = (BYTE)q; l.lfPitchAndFamily = (BYTE)pf; \
    if (face) for (; face[i] && i < LF_FACESIZE - 1; i++) l.lfFaceName[i] = face[i];
REXAPI HFONT WINAPI rex_CreateFontW(ARGS149(LPCWSTR)) { FILL149(LOGFONTW) return rex_CreateFontIndirectW(&l); }
REXAPI HFONT WINAPI rex_CreateFontA(ARGS149(LPCSTR)) { FILL149(LOGFONTA) return rex_CreateFontIndirectA(&l); }
