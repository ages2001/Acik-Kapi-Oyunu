/*
 * uxtheme_late.c - what UXTHEME (Wine) asks of Wine's own USER32
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Wine's USER32 lets UXTHEME draw the scroll bars, the buttons of a title bar and the ground of dialogs
 * (RegisterUserApiHook).  Windows has no such door before XP; the functions are kept here, and REXSHIM finds them with
 * RexThemeHooks for the windows it draws itself.  What they call for "as USER32 would" does nothing here.
 */
#include <stdarg.h>
#include <windef.h>
#include <winbase.h>
#include <wingdi.h>
#include <winuser.h>

static struct user_api_hook kept; static BOOL have;

static LRESULT WINAPI own_dlg(HWND h, UINT m, WPARAM w, LPARAM l, BOOL uni) { return uni ? DefDlgProcW(h, m, w, l) : DefDlgProcA(h, m, w, l); }
static LRESULT WINAPI own_sb(HWND h, UINT m, WPARAM w, LPARAM l, BOOL uni) { return uni ? DefWindowProcW(h, m, w, l) : DefWindowProcA(h, m, w, l); }
static void WINAPI own_nc(HWND h, HDC dc, enum NONCLIENT_BUTTON_TYPE t, RECT r, BOOL down, BOOL gray) { }
static void WINAPI own_draw(HWND h, HDC dc, INT bar, enum SCROLL_HITTEST hit, const struct SCROLL_TRACKING_INFO *ti, BOOL arrows, BOOL inner, RECT *r, UINT fl, INT arrow, INT pos, INT size, BOOL vert) { }

BOOL WINAPI RegisterUserApiHook(const struct user_api_hook *n, struct user_api_hook *o)
{
    kept = *n; have = TRUE;
    o->pDefDlgProc = own_dlg; o->pNonClientButtonDraw = own_nc; o->pScrollBarDraw = own_draw; o->pScrollBarWndProc = own_sb;
    return TRUE;
}
void WINAPI UnregisterUserApiHook(void) { have = FALSE; }
BOOL WINAPI RexThemeHooks(struct user_api_hook *h) { if (have && h) *h = kept; return have; }

/* the colours, sizes and fonts of the style that is loaded (RexKeep...: msstyles.c); REXSHIM's GetSysColor asks for them */
static struct { COLORREF c; BOOL have; } col[64]; static NONCLIENTMETRICSW ncm; static LOGFONTW icon; static BOOL havem, flat;

void RexKeepNone(void) { memset(col, 0, sizeof(col)); havem = flat = FALSE; }
void RexKeepColors(int n, const int *idx, const COLORREF *c) { int i; for (i = 0; i < n; i++) if (idx[i] >= 0 && idx[i] < 64) { col[idx[i]].c = c[i]; col[idx[i]].have = TRUE; } }
void RexKeepMetrics(const NONCLIENTMETRICSW *m, const LOGFONTW *f) { ncm = *m; icon = *f; havem = TRUE; }
void RexKeepFlat(BOOL f) { flat = f; }
BOOL WINAPI RexThemeColor(INT i, COLORREF *c) { if (i < 0 || i >= 64 || !col[i].have) return FALSE; *c = col[i].c; return TRUE; }
BOOL WINAPI RexThemeMetrics(NONCLIENTMETRICSW *m, LOGFONTW *f, BOOL *fl) { if (!havem) return FALSE; if (m) *m = ncm; if (f) *f = icon; if (fl) *fl = flat; return TRUE; }
