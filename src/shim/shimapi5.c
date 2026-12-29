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

/* ---- theme state ------------------------------------------------------- */
HANDLE rexsh_theme29(LPCWSTR cls); int rexsh_istheme29(HANDLE t);          /* shimapi429.c: "CompositedWindow::Window" */
REXAPI HTH  WINAPI rex_OpenThemeData(HWND h, LPCWSTR cls) { typedef HTH (WINAPI *P)(HWND, LPCWSTR); P f = (P)rexl_proc("UXTHEME.DLL", "OpenThemeData"); HTH t = f ? f(h, cls) : NULL; return t ? t : (HTH)rexsh_theme29(cls); }
REXAPI HTH  WINAPI rex_OpenThemeDataEx(HWND h, LPCWSTR cls, DWORD f) { (void)h;(void)cls;(void)f; return NULL; }
REXAPI LONG WINAPI rex_CloseThemeData(HTH t) { typedef LONG (WINAPI *P)(HTH); P f; if (rexsh_istheme29((HANDLE)t) || (f = (P)rexl_proc("UXTHEME.DLL", "CloseThemeData")) == NULL) return T_OK; return f(t); }
REXAPI BOOL WINAPI rex_IsThemeActive(void) { return FALSE; }
REXAPI BOOL WINAPI rex_IsAppThemed(void) { return FALSE; }
REXAPI BOOL WINAPI rex_IsCompositionActive(void) { return FALSE; }
REXAPI BOOL WINAPI rex_IsThemePartDefined(HTH t, int p, int s) { (void)t;(void)p;(void)s; return FALSE; }
REXAPI BOOL WINAPI rex_IsThemeBackgroundPartiallyTransparent(HTH t, int p, int s)
{ (void)t;(void)p;(void)s; return FALSE; }
REXAPI BOOL WINAPI rex_IsThemeDialogTextureEnabled(HWND h) { (void)h; return FALSE; }
REXAPI LONG WINAPI rex_EnableThemeDialogTexture(HWND h, DWORD f) { (void)h;(void)f; return T_OK; }
REXAPI LONG WINAPI rex_EnableTheming(BOOL e) { (void)e; return T_OK; }
REXAPI LONG WINAPI rex_SetWindowTheme(HWND h, LPCWSTR a, LPCWSTR b) { (void)h;(void)a;(void)b; return T_OK; }
REXAPI HTH  WINAPI rex_GetWindowTheme(HWND h) { (void)h; return NULL; }
REXAPI DWORD WINAPI rex_GetThemeAppProperties(void) { return 0; }
REXAPI void WINAPI rex_SetThemeAppProperties(DWORD f) { (void)f; }
REXAPI LONG WINAPI rex_GetCurrentThemeName(LPWSTR f, int nf, LPWSTR c, int nc, LPWSTR s, int ns)
{
    if (f && nf) f[0] = 0;
    if (c && nc) c[0] = 0;
    if (s && ns) s[0] = 0;
    return T_NOTIMPL;
}
REXAPI LONG WINAPI rex_GetThemeDocumentationProperty(LPCWSTR n, LPCWSTR p, LPWSTR v, int c)
{ (void)n;(void)p; if (v && c) v[0] = 0; return T_NOTIMPL; }

/* ---- drawing: nothing themed to draw; callers then draw classically ---- */
REXAPI LONG WINAPI rex_DrawThemeBackground(HTH t, HDC dc, int p, int s, const RECT *r, const RECT *c)
{ (void)t;(void)dc;(void)p;(void)s;(void)r;(void)c; return T_HANDLE; }
REXAPI LONG WINAPI rex_DrawThemeBackgroundEx(HTH t, HDC dc, int p, int s, const RECT *r, const void *o)
{ (void)t;(void)dc;(void)p;(void)s;(void)r;(void)o; return T_HANDLE; }
REXAPI LONG WINAPI rex_DrawThemeText(HTH t, HDC dc, int p, int s, LPCWSTR x, int n, DWORD f, DWORD f2, const RECT *r)
{ (void)t;(void)dc;(void)p;(void)s;(void)x;(void)n;(void)f;(void)f2;(void)r; return T_HANDLE; }
REXAPI LONG WINAPI rex_DrawThemeEdge(HTH t, HDC dc, int p, int s, const RECT *r, UINT e, UINT f, RECT *c)
{
    /* the classic edge is exactly what XP draws unthemed */
    typedef BOOL (WINAPI *P)(HDC, LPRECT, UINT, UINT);
    P de = (P)u32("DrawEdge");
    (void)t;(void)p;(void)s;
    if (dc && r && de) { RECT q = *r; de(dc, &q, e, f); if (c) *c = q; return T_OK; }
    return T_HANDLE;
}
REXAPI LONG WINAPI rex_DrawThemeIcon(HTH t, HDC dc, int p, int s, const RECT *r, HANDLE il, int i)
{ (void)t;(void)dc;(void)p;(void)s;(void)r;(void)il;(void)i; return T_HANDLE; }
LRESULT WINAPI rex_SendMessageA(HWND h, UINT m, WPARAM w, LPARAM l);      /* shimapi22.c: a DC goes with it on NT 3.x */
REXAPI LONG WINAPI rex_DrawThemeParentBackground(HWND h, HDC dc, const RECT *r)
{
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
}
REXAPI LONG WINAPI rex_DrawThemeParentBackgroundEx(HWND h, HDC dc, DWORD f, const RECT *r)
{ (void)f; return rex_DrawThemeParentBackground(h, dc, r); }
REXAPI LONG WINAPI rex_HitTestThemeBackground(HTH t, HDC dc, int p, int s, DWORD o, const RECT *r,
                                             HRGN g, POINT pt, WORD *code)
{ (void)t;(void)dc;(void)p;(void)s;(void)o;(void)r;(void)g;(void)pt; if (code) *code = 0; return T_HANDLE; }

/* ---- metrics/properties of a (non-existent) theme handle --------------- */
#define NOPROP4(name, T) \
    REXAPI LONG WINAPI rex_##name(HTH t, int p, int s, int id, T v) \
    { (void)t;(void)p;(void)s;(void)id;(void)v; return T_HANDLE; }
NOPROP4(GetThemeColor, COLORREF *)
NOPROP4(GetThemeBool, BOOL *)
NOPROP4(GetThemeInt, int *)
NOPROP4(GetThemeEnumValue, int *)
NOPROP4(GetThemePosition, POINT *)
NOPROP4(GetThemeRect, RECT *)
NOPROP4(GetThemeIntList, void *)
NOPROP4(GetThemePropertyOrigin, int *)

REXAPI LONG WINAPI rex_GetThemeMetric(HTH t, HDC dc, int p, int s, int id, int *v)
{ (void)t;(void)dc;(void)p;(void)s;(void)id; if (v) *v = 0; return T_HANDLE; }
REXAPI LONG WINAPI rex_GetThemeMargins(HTH t, HDC dc, int p, int s, int id, const RECT *r, void *m)
{ (void)t;(void)dc;(void)p;(void)s;(void)id;(void)r;(void)m; return T_HANDLE; }
REXAPI LONG WINAPI rex_GetThemeFont(HTH t, HDC dc, int p, int s, int id, LOGFONTW *f)
{ (void)t;(void)dc;(void)p;(void)s;(void)id;(void)f; return T_HANDLE; }
REXAPI LONG WINAPI rex_GetThemeString(HTH t, int p, int s, int id, LPWSTR b, int n)
{ (void)t;(void)p;(void)s;(void)id; if (b && n) b[0] = 0; return T_HANDLE; }
REXAPI LONG WINAPI rex_GetThemeFilename(HTH t, int p, int s, int id, LPWSTR b, int n)
{ (void)t;(void)p;(void)s;(void)id; if (b && n) b[0] = 0; return T_HANDLE; }
REXAPI LONG WINAPI rex_GetThemePartSize(HTH t, HDC dc, int p, int s, const RECT *r, int e, SIZE *sz)
{ (void)t;(void)dc;(void)p;(void)s;(void)r;(void)e; if (sz) sz->cx = sz->cy = 0; return T_HANDLE; }
REXAPI LONG WINAPI rex_GetThemeTextExtent(HTH t, HDC dc, int p, int s, LPCWSTR x, int n, DWORD f,
                                          const RECT *b, RECT *e)
{ (void)t;(void)dc;(void)p;(void)s;(void)x;(void)n;(void)f;(void)b;(void)e; return T_HANDLE; }
REXAPI LONG WINAPI rex_GetThemeTextMetrics(HTH t, HDC dc, int p, int s, TEXTMETRICW *m)
{ (void)t;(void)dc;(void)p;(void)s;(void)m; return T_HANDLE; }
REXAPI LONG WINAPI rex_GetThemeBackgroundContentRect(HTH t, HDC dc, int p, int s, const RECT *b, RECT *c)
{ (void)t;(void)dc;(void)p;(void)s; if (b && c) *c = *b; return T_HANDLE; }
REXAPI LONG WINAPI rex_GetThemeBackgroundExtent(HTH t, HDC dc, int p, int s, const RECT *c, RECT *e)
{ (void)t;(void)dc;(void)p;(void)s; if (c && e) *e = *c; return T_HANDLE; }
REXAPI LONG WINAPI rex_GetThemeBackgroundRegion(HTH t, HDC dc, int p, int s, const RECT *r, HRGN *g)
{ (void)t;(void)dc;(void)p;(void)s;(void)r; if (g) *g = NULL; return T_HANDLE; }

/* ---- system metrics: the classic values ------------------------------- */
REXAPI COLORREF WINAPI rex_GetThemeSysColor(HTH t, int i) { (void)t; return GetSysColor(i); }
REXAPI HBRUSH WINAPI rex_GetThemeSysColorBrush(HTH t, int i)
{
    typedef HBRUSH (WINAPI *P)(int);
    P f = (P)u32("GetSysColorBrush");
    (void)t;
    return f ? f(i) : CreateSolidBrush(GetSysColor(i));   /* NT 3.1: no stock brushes */
}
REXAPI int  WINAPI rex_GetThemeSysSize(HTH t, int i) { (void)t; return GetSystemMetrics(i); }
REXAPI LONG WINAPI rex_GetThemeSysString(HTH t, int i, LPWSTR b, int n)
{ (void)t;(void)i; if (b && n) b[0] = 0; return T_NOTIMPL; }
