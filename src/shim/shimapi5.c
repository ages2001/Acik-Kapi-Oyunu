/*
 * shimapi5.c - RetroExtender: the whole UxTheme API, "classic" edition
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * uxtheme.dll first shipped with Windows XP.  On Windows 2000 and older, REX
 * repoints an application's entire uxtheme.dll import descriptor at REXSHIM
 * (only when the host lacks the DLL), so REXSHIM must answer every UxTheme
 * entry point.  It answers as XP itself does with visual styles switched off
 * ("Windows Classic"): no theme is active, OpenThemeData returns NULL, and the
 * drawing/metric calls fail with E_NOTIMPL / E_HANDLE - the exact situation
 * every UxTheme client is written to handle by drawing the classic way.
 *
 * The metric helpers that have classic equivalents (GetThemeSysColor,
 * GetThemeSysColorBrush, GetThemeSysSize, GetThemeSysBool) return the classic
 * values, so code that uses them unconditionally still gets correct numbers.
 *
 * A visual style (a *.MSSTYLES file the user has, HKCU\\Software\\Microsoft\\Windows\\
 * CurrentVersion\\ThemeManager as Windows XP writes it): REXLDR puts Wine's
 * UXTHEME.DLL beside the programs that ask for the common controls 6, and every
 * function here goes there first (ux5).
 *
 * DrawThemeBackgroundEx is also exported as ordinal 47, the number under which
 * some applications import it from uxtheme.dll.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI
#define T_NOTIMPL ((LONG)0x80004001L)    /* E_NOTIMPL */
#define T_HANDLE  ((LONG)0x80070006L)    /* E_HANDLE  */
#define T_OK      0L

typedef void *HTH;

/* user32 entry points that NT 3.1 lacks are resolved at run time so that
 * REXSHIM itself keeps loading there */
static FARPROC u32(const char *fn)
{ HMODULE m = GetModuleHandleA("USER32.DLL"); return m ? GetProcAddress(m, fn) : NULL; }

/* ---- the theme's own UXTHEME.DLL, where REXLDR put one beside the program -- */
static HMODULE uxm5; static int uxt5;
static HMODULE uxmod5(void)
{
    char f[MAX_PATH]; int i; DWORD e;
    if (uxt5) return uxm5;
    e = GetLastError(); uxt5 = 1; uxm5 = GetModuleHandleA("UXTHEME.DLL");
    if (!uxm5) {
        i = (int)GetModuleFileNameA(NULL, f, MAX_PATH - 16); while (i > 0 && f[i - 1] != '\\') i--;
        lstrcpyA(f + i, "UXTHEME.DLL"); if (GetFileAttributesA(f) != 0xFFFFFFFFUL) uxm5 = LoadLibraryA(f);
        rexsh_trace("visual style: the program's UXTHEME.DLL", f, (DWORD)(ULONG_PTR)uxm5, GetLastError());
    }
    SetLastError(e); return uxm5;
}
static FARPROC ux5(FARPROC *f, char *t, const char *fn) { if (!*t) { HMODULE m = uxmod5(); if (m) *f = GetProcAddress(m, fn); *t = 1; } return *f; }
#define UX5(P, name) static FARPROC f_; static char t_; P fx = (P)ux5(&f_, &t_, name)

/* a colour of the style that is loaded (GetSysColor, shimapi19.c); looked for at most four times a second while none is */
int rexsh_stylecolor(int i, COLORREF *c)
{
    typedef BOOL (WINAPI *P)(int, COLORREF *); static P f; static DWORD last; static int none; DWORD now;
    if (!f) {
        HMODULE m; now = GetTickCount(); if (none && now - last < 250) return 0;
        last = now; none = 1; m = uxt5 ? uxm5 : GetModuleHandleA("UXTHEME.DLL"); if (!m) return 0;
        f = (P)GetProcAddress(m, "RexThemeColor"); if (!f) { return 0; }
    }
    return f(i, c);
}

/* ---- theme state ------------------------------------------------------- */
HANDLE rexsh_theme29(LPCWSTR cls); int rexsh_istheme29(HANDLE t);          /* shimapi429.c: "CompositedWindow::Window" */
REXAPI HTH  WINAPI rex_OpenThemeData(HWND h, LPCWSTR cls) { typedef HTH (WINAPI *P)(HWND, LPCWSTR); UX5(P, "OpenThemeData"); HTH t = fx ? fx(h, cls) : NULL; return t ? t : (HTH)rexsh_theme29(cls); }
REXAPI HTH WINAPI rex_OpenThemeDataEx(HWND h, LPCWSTR cls, DWORD f) { { typedef HTH (WINAPI *P)(HWND, LPCWSTR, DWORD); UX5(P, "OpenThemeDataEx"); if (fx) return fx(h, cls, f); }  (void)h;(void)cls;(void)f; return NULL; }
REXAPI LONG WINAPI rex_CloseThemeData(HTH t) { typedef LONG (WINAPI *P)(HTH); UX5(P, "CloseThemeData"); if (rexsh_istheme29((HANDLE)t) || !fx || !t) return T_OK; return fx(t); }
REXAPI BOOL WINAPI rex_IsThemeActive(void) { { typedef BOOL (WINAPI *P)(void); UX5(P, "IsThemeActive"); if (fx) return fx(); }  return FALSE; }
REXAPI BOOL WINAPI rex_IsAppThemed(void) { { typedef BOOL (WINAPI *P)(void); UX5(P, "IsAppThemed"); if (fx) return fx(); }  return FALSE; }
REXAPI BOOL WINAPI rex_IsCompositionActive(void) { return FALSE; }
REXAPI BOOL WINAPI rex_IsThemePartDefined(HTH t, int p, int s) { { typedef BOOL (WINAPI *P)(HTH, int, int); UX5(P, "IsThemePartDefined"); if (fx && t && !rexsh_istheme29((HANDLE)t)) return fx(t, p, s); }  (void)t;(void)p;(void)s; return FALSE; }
REXAPI BOOL WINAPI rex_IsThemeBackgroundPartiallyTransparent(HTH t, int p, int s)
{ { typedef BOOL (WINAPI *P)(HTH, int, int); UX5(P, "IsThemeBackgroundPartiallyTransparent"); if (fx && t && !rexsh_istheme29((HANDLE)t)) return fx(t, p, s); }  (void)t;(void)p;(void)s; return FALSE; }
REXAPI BOOL WINAPI rex_IsThemeDialogTextureEnabled(HWND h) { { typedef BOOL (WINAPI *P)(HWND); UX5(P, "IsThemeDialogTextureEnabled"); if (fx) return fx(h); }  (void)h; return FALSE; }
REXAPI LONG WINAPI rex_EnableThemeDialogTexture(HWND h, DWORD f) { { typedef LONG (WINAPI *P)(HWND, DWORD); UX5(P, "EnableThemeDialogTexture"); if (fx) return fx(h, f); }  (void)h;(void)f; return T_OK; }
REXAPI LONG WINAPI rex_EnableTheming(BOOL e) { { typedef LONG (WINAPI *P)(BOOL); UX5(P, "EnableTheming"); if (fx) return fx(e); }  (void)e; return T_OK; }
REXAPI LONG WINAPI rex_SetWindowTheme(HWND h, LPCWSTR a, LPCWSTR b) { { typedef LONG (WINAPI *P)(HWND, LPCWSTR, LPCWSTR); UX5(P, "SetWindowTheme"); if (fx) return fx(h, a, b); }  (void)h;(void)a;(void)b; return T_OK; }
REXAPI HTH WINAPI rex_GetWindowTheme(HWND h) { { typedef HTH (WINAPI *P)(HWND); UX5(P, "GetWindowTheme"); if (fx) return fx(h); }  (void)h; return NULL; }
REXAPI DWORD WINAPI rex_GetThemeAppProperties(void) { { typedef DWORD (WINAPI *P)(void); UX5(P, "GetThemeAppProperties"); if (fx) return fx(); }  return 0; }
REXAPI void WINAPI rex_SetThemeAppProperties(DWORD f) { { typedef void (WINAPI *P)(DWORD); UX5(P, "SetThemeAppProperties"); if (fx) { fx(f); return; }; }  (void)f; }
REXAPI LONG WINAPI rex_GetCurrentThemeName(LPWSTR f, int nf, LPWSTR c, int nc, LPWSTR s, int ns)
{ { typedef LONG (WINAPI *P)(LPWSTR, int, LPWSTR, int, LPWSTR, int); UX5(P, "GetCurrentThemeName"); if (fx) return fx(f, nf, c, nc, s, ns); } 
    if (f && nf) f[0] = 0;
    if (c && nc) c[0] = 0;
    if (s && ns) s[0] = 0;
    return T_NOTIMPL;
}
REXAPI LONG WINAPI rex_GetThemeDocumentationProperty(LPCWSTR n, LPCWSTR p, LPWSTR v, int c)
{ { typedef LONG (WINAPI *P)(LPCWSTR, LPCWSTR, LPWSTR, int); UX5(P, "GetThemeDocumentationProperty"); if (fx) return fx(n, p, v, c); }  (void)n;(void)p; if (v && c) v[0] = 0; return T_NOTIMPL; }

/* ---- drawing: nothing themed to draw; callers then draw classically ---- */
REXAPI LONG WINAPI rex_DrawThemeBackground(HTH t, HDC dc, int p, int s, const RECT *r, const RECT *c)
{ { typedef LONG (WINAPI *P)(HTH, HDC, int, int, const RECT *, const RECT *); UX5(P, "DrawThemeBackground"); if (fx && t && !rexsh_istheme29((HANDLE)t)) return fx(t, dc, p, s, r, c); }  (void)t;(void)dc;(void)p;(void)s;(void)r;(void)c; return T_HANDLE; }
REXAPI LONG WINAPI rex_DrawThemeBackgroundEx(HTH t, HDC dc, int p, int s, const RECT *r, const void *o)
{ { typedef LONG (WINAPI *P)(HTH, HDC, int, int, const RECT *, const void *); UX5(P, "DrawThemeBackgroundEx"); if (fx && t && !rexsh_istheme29((HANDLE)t)) return fx(t, dc, p, s, r, o); }  (void)t;(void)dc;(void)p;(void)s;(void)r;(void)o; return T_HANDLE; }
REXAPI LONG WINAPI rex_DrawThemeText(HTH t, HDC dc, int p, int s, LPCWSTR x, int n, DWORD f, DWORD f2, const RECT *r)
{ { typedef LONG (WINAPI *P)(HTH, HDC, int, int, LPCWSTR, int, DWORD, DWORD, const RECT *); UX5(P, "DrawThemeText"); if (fx && t && !rexsh_istheme29((HANDLE)t)) return fx(t, dc, p, s, x, n, f, f2, r); }  (void)t;(void)dc;(void)p;(void)s;(void)x;(void)n;(void)f;(void)f2;(void)r; return T_HANDLE; }
REXAPI LONG WINAPI rex_DrawThemeEdge(HTH t, HDC dc, int p, int s, const RECT *r, UINT e, UINT f, RECT *c)
{ { typedef LONG (WINAPI *P)(HTH, HDC, int, int, const RECT *, UINT, UINT, RECT *); UX5(P, "DrawThemeEdge"); if (fx && t && !rexsh_istheme29((HANDLE)t)) return fx(t, dc, p, s, r, e, f, c); } {
    /* the classic edge is exactly what XP draws unthemed */
    typedef BOOL (WINAPI *P)(HDC, LPRECT, UINT, UINT);
    P de = (P)u32("DrawEdge");
    (void)t;(void)p;(void)s;
    if (dc && r && de) { RECT q = *r; de(dc, &q, e, f); if (c) *c = q; return T_OK; }
    return T_HANDLE;
} }
REXAPI LONG WINAPI rex_DrawThemeIcon(HTH t, HDC dc, int p, int s, const RECT *r, HANDLE il, int i)
{ { typedef LONG (WINAPI *P)(HTH, HDC, int, int, const RECT *, HANDLE, int); UX5(P, "DrawThemeIcon"); if (fx && t && !rexsh_istheme29((HANDLE)t)) return fx(t, dc, p, s, r, il, i); }  (void)t;(void)dc;(void)p;(void)s;(void)r;(void)il;(void)i; return T_HANDLE; }
LRESULT WINAPI rex_SendMessageA(HWND h, UINT m, WPARAM w, LPARAM l);      /* shimapi22.c: a DC goes with it on NT 3.x */
REXAPI LONG WINAPI rex_DrawThemeParentBackground(HWND h, HDC dc, const RECT *r)
{ { typedef LONG (WINAPI *P)(HWND, HDC, const RECT *); UX5(P, "DrawThemeParentBackground"); if (fx) return fx(h, dc, r); } {
    /* ask the parent to erase into our DC, as UxTheme does */
    HWND par = GetParent(h);
    POINT o = {0, 0};
    (void)r;
    if (!par || !dc) return T_HANDLE;
    MapWindowPoints(h, par, &o, 1);
    OffsetViewportOrgEx(dc, -o.x, -o.y, &o);
    rex_SendMessageA(par, WM_ERASEBKGND, (WPARAM)dc, 0);
    SetViewportOrgEx(dc, o.x, o.y, NULL);
    return T_OK;
} }
REXAPI LONG WINAPI rex_DrawThemeParentBackgroundEx(HWND h, HDC dc, DWORD f, const RECT *r)
{ { typedef LONG (WINAPI *P)(HWND, HDC, DWORD, const RECT *); UX5(P, "DrawThemeParentBackgroundEx"); if (fx) return fx(h, dc, f, r); }  (void)f; return rex_DrawThemeParentBackground(h, dc, r); }
REXAPI LONG WINAPI rex_HitTestThemeBackground(HTH t, HDC dc, int p, int s, DWORD o, const RECT *r,
                                             HRGN g, POINT pt, WORD *code)
{ { typedef LONG (WINAPI *P)(HTH, HDC, int, int, DWORD, const RECT *, HRGN, POINT, WORD *); UX5(P, "HitTestThemeBackground"); if (fx && t && !rexsh_istheme29((HANDLE)t)) return fx(t, dc, p, s, o, r, g, pt, code); }  (void)t;(void)dc;(void)p;(void)s;(void)o;(void)r;(void)g;(void)pt; if (code) *code = 0; return T_HANDLE; }

/* ---- metrics/properties of a (non-existent) theme handle --------------- */
#define NOPROP4(name, T) \
    REXAPI LONG WINAPI rex_##name(HTH t, int p, int s, int id, T v) \
    { typedef LONG (WINAPI *P)(HTH, int, int, int, T); UX5(P, #name); if (fx && t && !rexsh_istheme29((HANDLE)t)) return fx(t, p, s, id, v); \
      (void)t;(void)p;(void)s;(void)id;(void)v; return T_HANDLE; }
NOPROP4(GetThemeColor, COLORREF *)
NOPROP4(GetThemeBool, BOOL *)
NOPROP4(GetThemeInt, int *)
NOPROP4(GetThemeEnumValue, int *)
NOPROP4(GetThemePosition, POINT *)
NOPROP4(GetThemeRect, RECT *)
NOPROP4(GetThemeIntList, void *)
NOPROP4(GetThemePropertyOrigin, int *)

REXAPI LONG WINAPI rex_GetThemeMetric(HTH t, HDC dc, int p, int s, int id, int *v)
{ { typedef LONG (WINAPI *P)(HTH, HDC, int, int, int, int *); UX5(P, "GetThemeMetric"); if (fx && t && !rexsh_istheme29((HANDLE)t)) return fx(t, dc, p, s, id, v); }  (void)t;(void)dc;(void)p;(void)s;(void)id; if (v) *v = 0; return T_HANDLE; }
REXAPI LONG WINAPI rex_GetThemeMargins(HTH t, HDC dc, int p, int s, int id, const RECT *r, void *m)
{ { typedef LONG (WINAPI *P)(HTH, HDC, int, int, int, const RECT *, void *); UX5(P, "GetThemeMargins"); if (fx && t && !rexsh_istheme29((HANDLE)t)) return fx(t, dc, p, s, id, r, m); }  (void)t;(void)dc;(void)p;(void)s;(void)id;(void)r;(void)m; return T_HANDLE; }
REXAPI LONG WINAPI rex_GetThemeFont(HTH t, HDC dc, int p, int s, int id, LOGFONTW *f)
{ { typedef LONG (WINAPI *P)(HTH, HDC, int, int, int, LOGFONTW *); UX5(P, "GetThemeFont"); if (fx && t && !rexsh_istheme29((HANDLE)t)) return fx(t, dc, p, s, id, f); }  (void)t;(void)dc;(void)p;(void)s;(void)id;(void)f; return T_HANDLE; }
REXAPI LONG WINAPI rex_GetThemeString(HTH t, int p, int s, int id, LPWSTR b, int n)
{ { typedef LONG (WINAPI *P)(HTH, int, int, int, LPWSTR, int); UX5(P, "GetThemeString"); if (fx && t && !rexsh_istheme29((HANDLE)t)) return fx(t, p, s, id, b, n); }  (void)t;(void)p;(void)s;(void)id; if (b && n) b[0] = 0; return T_HANDLE; }
REXAPI LONG WINAPI rex_GetThemeFilename(HTH t, int p, int s, int id, LPWSTR b, int n)
{ { typedef LONG (WINAPI *P)(HTH, int, int, int, LPWSTR, int); UX5(P, "GetThemeFilename"); if (fx && t && !rexsh_istheme29((HANDLE)t)) return fx(t, p, s, id, b, n); }  (void)t;(void)p;(void)s;(void)id; if (b && n) b[0] = 0; return T_HANDLE; }
REXAPI LONG WINAPI rex_GetThemePartSize(HTH t, HDC dc, int p, int s, const RECT *r, int e, SIZE *sz)
{ { typedef LONG (WINAPI *P)(HTH, HDC, int, int, const RECT *, int, SIZE *); UX5(P, "GetThemePartSize"); if (fx && t && !rexsh_istheme29((HANDLE)t)) return fx(t, dc, p, s, r, e, sz); }  (void)t;(void)dc;(void)p;(void)s;(void)r;(void)e; if (sz) sz->cx = sz->cy = 0; return T_HANDLE; }
REXAPI LONG WINAPI rex_GetThemeTextExtent(HTH t, HDC dc, int p, int s, LPCWSTR x, int n, DWORD f,
                                          const RECT *b, RECT *e)
{ { typedef LONG (WINAPI *P)(HTH, HDC, int, int, LPCWSTR, int, DWORD, const RECT *, RECT *); UX5(P, "GetThemeTextExtent"); if (fx && t && !rexsh_istheme29((HANDLE)t)) return fx(t, dc, p, s, x, n, f, b, e); }  (void)t;(void)dc;(void)p;(void)s;(void)x;(void)n;(void)f;(void)b;(void)e; return T_HANDLE; }
REXAPI LONG WINAPI rex_GetThemeTextMetrics(HTH t, HDC dc, int p, int s, TEXTMETRICW *m)
{ { typedef LONG (WINAPI *P)(HTH, HDC, int, int, TEXTMETRICW *); UX5(P, "GetThemeTextMetrics"); if (fx && t && !rexsh_istheme29((HANDLE)t)) return fx(t, dc, p, s, m); }  (void)t;(void)dc;(void)p;(void)s;(void)m; return T_HANDLE; }
REXAPI LONG WINAPI rex_GetThemeBackgroundContentRect(HTH t, HDC dc, int p, int s, const RECT *b, RECT *c)
{ { typedef LONG (WINAPI *P)(HTH, HDC, int, int, const RECT *, RECT *); UX5(P, "GetThemeBackgroundContentRect"); if (fx && t && !rexsh_istheme29((HANDLE)t)) return fx(t, dc, p, s, b, c); }  (void)t;(void)dc;(void)p;(void)s; if (b && c) *c = *b; return T_HANDLE; }
REXAPI LONG WINAPI rex_GetThemeBackgroundExtent(HTH t, HDC dc, int p, int s, const RECT *c, RECT *e)
{ { typedef LONG (WINAPI *P)(HTH, HDC, int, int, const RECT *, RECT *); UX5(P, "GetThemeBackgroundExtent"); if (fx && t && !rexsh_istheme29((HANDLE)t)) return fx(t, dc, p, s, c, e); }  (void)t;(void)dc;(void)p;(void)s; if (c && e) *e = *c; return T_HANDLE; }
REXAPI LONG WINAPI rex_GetThemeBackgroundRegion(HTH t, HDC dc, int p, int s, const RECT *r, HRGN *g)
{ { typedef LONG (WINAPI *P)(HTH, HDC, int, int, const RECT *, HRGN *); UX5(P, "GetThemeBackgroundRegion"); if (fx && t && !rexsh_istheme29((HANDLE)t)) return fx(t, dc, p, s, r, g); }  (void)t;(void)dc;(void)p;(void)s;(void)r; if (g) *g = NULL; return T_HANDLE; }

/* ---- system metrics: the classic values ------------------------------- */
REXAPI COLORREF WINAPI rex_GetThemeSysColor(HTH t, int i) { { typedef COLORREF (WINAPI *P)(HTH, int); UX5(P, "GetThemeSysColor"); if (fx) return fx(t, i); }  (void)t; return GetSysColor(i); }
REXAPI HBRUSH WINAPI rex_GetThemeSysColorBrush(HTH t, int i)
{ { typedef HBRUSH (WINAPI *P)(HTH, int); UX5(P, "GetThemeSysColorBrush"); if (fx) return fx(t, i); } {
    typedef HBRUSH (WINAPI *P)(int);
    P f = (P)u32("GetSysColorBrush");
    (void)t;
    return f ? f(i) : CreateSolidBrush(GetSysColor(i));   /* NT 3.1: no stock brushes */
} }
REXAPI int WINAPI rex_GetThemeSysSize(HTH t, int i) { { typedef int (WINAPI *P)(HTH, int); UX5(P, "GetThemeSysSize"); if (fx) return fx(t, i); }  (void)t; return GetSystemMetrics(i); }
REXAPI LONG WINAPI rex_GetThemeSysString(HTH t, int i, LPWSTR b, int n)
{ { typedef LONG (WINAPI *P)(HTH, int, LPWSTR, int); UX5(P, "GetThemeSysString"); if (fx) return fx(t, i, b, n); }  (void)t;(void)i; if (b && n) b[0] = 0; return T_NOTIMPL; }
