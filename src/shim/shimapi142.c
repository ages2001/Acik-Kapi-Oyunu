/*
 * shimapi142.c - RetroExtender shim, batch 142: USER32's window, menu and
 *                desktop functions of Windows 98 / 2000 and later
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * They were "not available" stubs.  A program that uses the structure
 * without looking at the return value then works with what lay on its stack:
 * measured on NT 3.1 with Rufus 4.16, whose layout code takes the window
 * style from GetWindowInfo and grew every control by 2 to 10 pixels at each
 * step (the volume label field ended 34 pixels high, over the labels below).
 *
 *   window    GetWindowInfo GetTitleBarInfo GetMenuBarInfo GetListBoxInfo
 *             RealGetWindowClassA RealChildWindowFromPoint FindWindowExA
 *             GetShellWindow IsHungAppWindow ShowWindowAsync
 *             GetWindowModuleFileNameA/W Get/SetWindowContextHelpId
 *             TileWindows CascadeWindows DrawCaption DrawAnimatedRects
 *             CalculatePopupWindowPosition PaintDesktop
 *   menu      GetMenuInfo SetMenuInfo Get/SetMenuContextHelpId EndMenu
 *             GetMenuItemInfoA
 *   other     DrawStateA MessageBoxIndirectA GetIconInfoExA/W
 *             PrivateExtractIconsA/W GetUserObjectInformationA
 *             EnumDesktopWindows EnumDesktopsA/W EnumWindowStationsA/W
 *             MapVirtualKeyExA VkKeyScanExA/W BroadcastSystemMessage(Ex)A/W
 *             SetCoalescableTimer SetMessageExtraInfo IsGUIThread
 *             GetProcessDefaultLayout ShutdownBlockReasonCreate/Destroy/Query
 *             GetClipboardSequenceNumber Add/RemoveClipboardFormatListener
 *             GetUpdatedClipboardFormats (one hidden clipboard viewer)
 *   DPI       GetDpiForSystem GetDpiForWindow ... : one screen, one
 *             resolution, the device's LOGPIXELSX; the *ForDpi forms scale
 *
 * rexsh_ni(): what the generated "not available" stubs (shimgen.c,
 * shimgen2.c) call instead of SetLastError: with REX_TRACE the name of each
 * function a program calls and does not get is written once.
 */
#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
BOOL WINAPI rex_DrawIconEx(HDC, int, int, HICON, int, int, UINT, HBRUSH, UINT);
HBRUSH WINAPI rex_GetSysColorBrush(int);

static FARPROC user142(const char *fn)
{
    HMODULE m = GetModuleHandleA("USER32.DLL");
    if (!m) m = LoadLibraryA("USER32.DLL");
    return m ? GetProcAddress(m, fn) : NULL;
}
#define HOST142(T, fn) T f = (T)user142(fn)
#ifdef _WIN64
#define WLP142(h, i) GetWindowLongPtrA(h, i)
#define CLP142(h, i) GetClassLongPtrA(h, i)
#define GWL_HINSTANCE GWLP_HINSTANCE
#define GCL_HICON GCLP_HICON
#else
#define WLP142(h, i) GetWindowLongA(h, i)
#define CLP142(h, i) GetClassLongA(h, i)
#endif
static int nt3_142(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 4; }

/* ---- the stubs' common part --------------------------------------------- */
void rexsh_ni(const void *f)
{
    static int on = -1; static const void *seen[512]; static int n; int i; char p[8];
    if (on < 0) on = GetEnvironmentVariableA("REX_TRACE", p, sizeof p) > 0;
    if (on) {
        for (i = 0; i < n && seen[i] != f; i++) ;
        if (i == n && n < 512) {
            MEMORY_BASIC_INFORMATION mi; const char *nm = "?";
            seen[n++] = f;
            if (VirtualQuery(f, &mi, sizeof mi)) {
                BYTE *b = (BYTE *)mi.AllocationBase; IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
                IMAGE_EXPORT_DIRECTORY *x = (IMAGE_EXPORT_DIRECTORY *)(b + nt->OptionalHeader.DataDirectory[0].VirtualAddress); DWORD k;
                DWORD *fn = (DWORD *)(b + (DWORD)(ULONG_PTR)x->AddressOfFunctions), *na = (DWORD *)(b + (DWORD)(ULONG_PTR)x->AddressOfNames);
                WORD *no = (WORD *)(b + (DWORD)(ULONG_PTR)x->AddressOfNameOrdinals);
                for (k = 0; k < x->NumberOfNames; k++) if (b + fn[no[k]] == (const BYTE *)f) { nm = (const char *)(b + na[k]); break; }
            }
            rexsh_trace("not available:", nm, 0, 0);
        }
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
}

/* ---- windows ------------------------------------------------------------ */
typedef struct { DWORD cb; RECT win, cli; DWORD style, ex, status; UINT bx, by; ATOM atom; WORD ver; } WINFO142;
REXAPI BOOL WINAPI rex_GetWindowInfo(HWND h, WINFO142 *i)
{
    typedef BOOL (WINAPI *P)(HWND, WINFO142 *); HOST142(P, "GetWindowInfo");
    if (f) return f(h, i);
    if (!i || !IsWindow(h)) { SetLastError(i ? ERROR_INVALID_WINDOW_HANDLE : ERROR_INVALID_PARAMETER); return FALSE; }
    GetWindowRect(h, &i->win);
    GetClientRect(h, &i->cli);
    MapWindowPoints(h, NULL, (POINT *)&i->cli, 2);
    i->style = (DWORD)GetWindowLongA(h, GWL_STYLE);
    i->ex = (DWORD)GetWindowLongA(h, GWL_EXSTYLE);
    i->status = GetActiveWindow() == h || GetForegroundWindow() == h ? 1 : 0;       /* WS_ACTIVECAPTION */
    i->bx = (UINT)(i->cli.left - i->win.left);
    i->by = (UINT)(i->win.bottom - i->cli.bottom);
    i->atom = (ATOM)GetClassLongA(h, -32 /* GCW_ATOM */);
    i->ver = 0x0400;
    return TRUE;
}
typedef struct { DWORD cb; RECT r; DWORD st[6]; } TBAR142;
REXAPI BOOL WINAPI rex_GetTitleBarInfo(HWND h, TBAR142 *t)
{
    typedef BOOL (WINAPI *P)(HWND, TBAR142 *); LONG s; RECT w; int fx, fy; HOST142(P, "GetTitleBarInfo");
    if (f) return f(h, t);
    if (!t || t->cb < sizeof *t || !IsWindow(h)) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    memset(&t->r, 0, sizeof *t - sizeof t->cb);
    s = GetWindowLongA(h, GWL_STYLE);
    t->st[0] = 0x00100000UL;                                                 /* STATE_SYSTEM_FOCUSABLE */
    if ((s & WS_CAPTION) != WS_CAPTION) { t->st[0] |= 0x8000; return TRUE; } /* STATE_SYSTEM_INVISIBLE */
    GetWindowRect(h, &w);
    fx = GetSystemMetrics((s & WS_THICKFRAME) ? SM_CXFRAME : SM_CXDLGFRAME);
    fy = GetSystemMetrics((s & WS_THICKFRAME) ? SM_CYFRAME : SM_CYDLGFRAME);
    t->r.left = w.left + fx; t->r.right = w.right - fx; t->r.top = w.top + fy; t->r.bottom = t->r.top + GetSystemMetrics(SM_CYCAPTION) - 1;
    if (!(s & WS_SYSMENU)) t->st[1] = t->st[2] = t->st[3] = t->st[4] = t->st[5] = 0x8000;
    else {
        if (!(s & (WS_MINIMIZEBOX | WS_MAXIMIZEBOX))) t->st[2] = t->st[3] = 0x8000;
        else { if (!(s & WS_MINIMIZEBOX)) t->st[2] = 1; if (!(s & WS_MAXIMIZEBOX)) t->st[3] = 1; }
        t->st[4] = 0x8000;                                                   /* no context help button */
        if (nt3_142()) t->st[5] = 0x8000;                                    /* NT 3.x: no close button */
    }
    return TRUE;
}
typedef struct { DWORD cb; RECT r; HMENU menu; HWND w; DWORD f; } MBAR142;
REXAPI BOOL WINAPI rex_GetMenuBarInfo(HWND h, LONG obj, LONG item, MBAR142 *m)
{
    typedef BOOL (WINAPI *P)(HWND, LONG, LONG, MBAR142 *); RECT w, c; LONG s; HMENU mn; int fy, fx; HOST142(P, "GetMenuBarInfo");
    if (f) return f(h, obj, item, m);
    if (!m || m->cb < sizeof *m || !IsWindow(h)) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    memset(&m->r, 0, sizeof *m - sizeof m->cb);
    if (obj != -3L) return FALSE;                                            /* OBJID_MENU: the menu bar */
    mn = GetMenu(h);
    s = GetWindowLongA(h, GWL_STYLE);
    if (!mn || (s & WS_CHILD)) return FALSE;
    m->menu = mn; m->w = h;
    GetWindowRect(h, &w); GetClientRect(h, &c); MapWindowPoints(h, NULL, (POINT *)&c, 2);
    fx = GetSystemMetrics((s & WS_THICKFRAME) ? SM_CXFRAME : (s & WS_CAPTION) == WS_CAPTION ? SM_CXDLGFRAME : SM_CXBORDER);
    fy = GetSystemMetrics((s & WS_THICKFRAME) ? SM_CYFRAME : (s & WS_CAPTION) == WS_CAPTION ? SM_CYDLGFRAME : SM_CYBORDER);
    if ((s & WS_CAPTION) == WS_CAPTION) fy += GetSystemMetrics(SM_CYCAPTION);
    if (item == 0) { m->r.left = w.left + fx; m->r.right = w.right - fx; m->r.top = w.top + fy; m->r.bottom = c.top; }
    return TRUE;
}
REXAPI DWORD WINAPI rex_GetListBoxInfo(HWND h)
{
    typedef DWORD (WINAPI *P)(HWND); RECT r; int k; HOST142(P, "GetListBoxInfo");
    if (f) return f(h);
    GetClientRect(h, &r);
    k = (int)SendMessageA(h, LB_GETITEMHEIGHT, 0, 0);
    return k > 0 && r.bottom > k ? (DWORD)(r.bottom / k) : 1;                /* items in a column */
}
REXAPI UINT WINAPI rex_RealGetWindowClassA(HWND h, LPSTR s, UINT n)
{
    typedef UINT (WINAPI *P)(HWND, LPSTR, UINT); HOST142(P, "RealGetWindowClassA");
    return f ? f(h, s, n) : (UINT)GetClassNameA(h, s, (int)n);
}
REXAPI HWND WINAPI rex_RealChildWindowFromPoint(HWND p, POINT pt)
{
    typedef HWND (WINAPI *P)(HWND, POINT); HWND c, box = NULL; RECT r; POINT s; char cl[16]; HOST142(P, "RealChildWindowFromPoint");
    if (f) return f(p, pt);
    GetClientRect(p, &r);
    if (!PtInRect(&r, pt)) return NULL;
    s = pt; ClientToScreen(p, &s);
    for (c = GetWindow(p, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT)) {
        if (!IsWindowVisible(c)) continue;
        GetWindowRect(c, &r);
        if (!PtInRect(&r, s)) continue;
        /* a group box lets the control inside it be found */
        if (GetClassNameA(c, cl, sizeof cl) && !lstrcmpiA(cl, "Button") && (GetWindowLongA(c, GWL_STYLE) & 0xF) == BS_GROUPBOX) { if (!box) box = c; continue; }
        return c;
    }
    return box ? box : p;
}
HWND WINAPI rex_FindWindowExW(HWND, HWND, LPCWSTR, LPCWSTR);
/* FindWindowEx(HWND_MESSAGE, ...): the message-only windows of all programs,
 * Windows 2000's.  Before it REXCORE makes them hidden windows of their own
 * (rexcore.c, no_msgonly), so they are looked for among those.  Chrome finds
 * the browser that is running this way; without an answer the second start
 * ended with "profile in use", and no link of another program was opened. */
#define MSGWND142 ((HWND)(LONG_PTR)-3)
int rexsh_no_msgonly(void) { DWORD v = GetVersion(); return (v & 0x80000000UL) || LOBYTE(LOWORD(v)) < 5; }
HWND rexsh_find_msgwnd(HWND after, LPCSTR cls, LPCSTR title, LPCWSTR clsw, LPCWSTR titlew, int wide)
{
    HWND c; char b[512]; WCHAR w[512];
    if (wide && (GetVersion() & 0x80000000UL)) return NULL;                         /* (the caller converts) */
    if (!after) {                                                                 /* the system compares by itself: no message to a program that is busy */
        c = wide ? FindWindowW(clsw, titlew) : FindWindowA(cls, title);
        if (c && !IsWindowVisible(c) && !GetWindow(c, GW_OWNER)) return c;
    }
    for (c = after ? GetWindow(after, GW_HWNDNEXT) : GetWindow(GetDesktopWindow(), GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT)) {
        if (IsWindowVisible(c) || GetWindow(c, GW_OWNER)) continue;
        if (wide) {
            if (clsw) { if (!GetClassNameW(c, w, 512)) continue; if (((ULONG_PTR)clsw >> 16) == 0) { WCHAR a[256]; if (!GlobalGetAtomNameW((ATOM)(ULONG_PTR)clsw, a, 256) || lstrcmpiW(a, w)) continue; } else if (lstrcmpiW(w, clsw)) continue; }
            if (titlew) { w[0] = 0; GetWindowTextW(c, w, 512); if (lstrcmpiW(w, titlew)) continue; }
        } else {
            if (cls) { if (!GetClassNameA(c, b, sizeof b)) continue; if (((ULONG_PTR)cls >> 16) == 0) { char a[256]; if (!GlobalGetAtomNameA((ATOM)(ULONG_PTR)cls, a, sizeof a) || lstrcmpiA(a, b)) continue; } else if (lstrcmpiA(b, cls)) continue; }
            if (title) { b[0] = 0; GetWindowTextA(c, b, sizeof b); if (lstrcmpiA(b, title)) continue; }
        }
        return c;
    }
    return NULL;
}
REXAPI HWND WINAPI rex_FindWindowExA(HWND p, HWND after, LPCSTR cls, LPCSTR title)
{
    typedef HWND (WINAPI *P)(HWND, HWND, LPCSTR, LPCSTR); HWND c; char b[512]; HOST142(P, "FindWindowExA");
    if (p == MSGWND142 && rexsh_no_msgonly()) return rexsh_find_msgwnd(after, cls, title, NULL, NULL, 0);
    if (f) return f(p, after, cls, title);
    if (!p) p = GetDesktopWindow();
    if (after && GetParent(after) != p && p != GetDesktopWindow()) { SetLastError(ERROR_INVALID_WINDOW_HANDLE); return NULL; }
    for (c = after ? GetWindow(after, GW_HWNDNEXT) : GetWindow(p, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT)) {
        if (cls) {
            if (((ULONG_PTR)cls >> 16) == 0) { if (!GetClassNameA(c, b, sizeof b)) continue; else { char a[256]; if (!GlobalGetAtomNameA((ATOM)(ULONG_PTR)cls, a, sizeof a) || lstrcmpiA(a, b)) continue; } }
            else if (!GetClassNameA(c, b, sizeof b) || lstrcmpiA(b, cls)) continue;
        }
        if (title) { b[0] = 0; GetWindowTextA(c, b, sizeof b); if (lstrcmpiA(b, title)) continue; }
        return c;
    }
    return NULL;
}
/* the shell's window: Program Manager's on NT 3.x */
REXAPI HWND WINAPI rex_GetShellWindow(void)
{
    typedef HWND (WINAPI *P)(void); HOST142(P, "GetShellWindow");
    return f ? f() : FindWindowA("Progman", NULL);
}
REXAPI BOOL WINAPI rex_IsHungAppWindow(HWND h)
{
    typedef BOOL (WINAPI *P)(HWND); typedef LRESULT (WINAPI *PT)(HWND, UINT, WPARAM, LPARAM, UINT, UINT, DWORD *); DWORD r = 0; PT t; HOST142(P, "IsHungAppWindow");
    if (f) return f(h);
    if (!IsWindow(h) || GetWindowThreadProcessId(h, NULL) == GetCurrentThreadId()) return FALSE;
    t = (PT)user142("SendMessageTimeoutA");
    return t && !t(h, WM_NULL, 0, 0, 2 /* SMTO_ABORTIFHUNG */ | 1 /* SMTO_BLOCK */, 1000, &r);
}
REXAPI BOOL WINAPI rex_ShowWindowAsync(HWND h, int c)
{
    typedef BOOL (WINAPI *P)(HWND, int); HOST142(P, "ShowWindowAsync");
    return f ? f(h, c) : ShowWindow(h, c);
}
static UINT modname142(HWND h, void *s, UINT n, int wide)
{
    DWORD pid = 0; HINSTANCE i;
    if (!GetWindowThreadProcessId(h, &pid) || pid != GetCurrentProcessId()) { SetLastError(ERROR_INVALID_WINDOW_HANDLE); return 0; }
    i = (HINSTANCE)WLP142(h, GWL_HINSTANCE);
    return wide ? GetModuleFileNameW(i, (LPWSTR)s, n) : GetModuleFileNameA(i, (LPSTR)s, n);
}
REXAPI UINT WINAPI rex_GetWindowModuleFileNameA(HWND h, LPSTR s, UINT n) { typedef UINT (WINAPI *P)(HWND, LPSTR, UINT); HOST142(P, "GetWindowModuleFileNameA"); return f ? f(h, s, n) : modname142(h, s, n, 0); }
REXAPI UINT WINAPI rex_GetWindowModuleFileNameW(HWND h, LPWSTR s, UINT n) { typedef UINT (WINAPI *P)(HWND, LPWSTR, UINT); HOST142(P, "GetWindowModuleFileNameW"); return f ? f(h, s, n) : modname142(h, s, n, 1); }

/* TileWindows / CascadeWindows: the list given, or the parent's visible children, in rc or the parent's client area */
static int arrange142(HWND p, UINT how, const RECT *rc, UINT n, const HWND *list, HWND *out, RECT *area)
{
    HWND c; int k = 0; UINT i;
    if (rc) *area = *rc; else GetClientRect(p ? p : GetDesktopWindow(), area);
    if (list) { for (i = 0; i < n && k < 64; i++) if (IsWindowVisible(list[i]) && !IsIconic(list[i])) out[k++] = list[i]; return k; }
    for (c = GetWindow(p ? p : GetDesktopWindow(), GW_CHILD); c && k < 64; c = GetWindow(c, GW_HWNDNEXT)) {
        if (!IsWindowVisible(c) || IsIconic(c) || GetWindow(c, GW_OWNER)) continue;
        if (!p && !(GetWindowLongA(c, GWL_STYLE) & WS_THICKFRAME)) continue;
        if ((how & 2 /* MDITILE_SKIPDISABLED */) && !IsWindowEnabled(c)) continue;
        out[k++] = c;
    }
    return k;
}
REXAPI WORD WINAPI rex_TileWindows(HWND p, UINT how, const RECT *rc, UINT n, const HWND *list)
{
    typedef WORD (WINAPI *P)(HWND, UINT, const RECT *, UINT, const HWND *); HWND w[64]; RECT a; int k, i, cols, rows, x, y, cw, ch, col, left, inc; HOST142(P, "TileWindows");
    if (f) return f(p, how, rc, n, list);
    k = arrange142(p, how, rc, n, list, w, &a);
    if (!k) return 0;
    for (cols = 1; cols * cols <= k; cols++) ;
    cols--;                                          /* the square root, rounded down */
    if (how & 1 /* MDITILE_HORIZONTAL */) { rows = (k + cols - 1) / cols; if (k < 4) { cols = 1; rows = k; } }
    else if (k < 4) { cols = k; rows = 1; } else rows = k / cols;
    left = k; i = 0;
    cw = (a.right - a.left) / cols; x = a.left;
    for (col = 0; col < cols; col++) {
        inc = left / (cols - col); if (inc < 1) inc = 1;
        ch = (a.bottom - a.top) / inc; y = a.top;
        for (; inc > 0 && i < k; inc--, i++, left--) {
            if (IsZoomed(w[i])) ShowWindow(w[i], SW_RESTORE);
            SetWindowPos(w[i], NULL, x, y, cw, ch, SWP_NOZORDER | SWP_NOACTIVATE);
            y += ch;
        }
        x += cw;
    }
    (void)rows;
    return (WORD)k;
}
REXAPI WORD WINAPI rex_CascadeWindows(HWND p, UINT how, const RECT *rc, UINT n, const HWND *list)
{
    typedef WORD (WINAPI *P)(HWND, UINT, const RECT *, UINT, const HWND *); HWND w[64]; RECT a; int k, i, d, x, y; HOST142(P, "CascadeWindows");
    if (f) return f(p, how, rc, n, list);
    k = arrange142(p, how, rc, n, list, w, &a);
    d = GetSystemMetrics(SM_CYCAPTION) + GetSystemMetrics(SM_CYFRAME) - 1;
    for (i = 0; i < k; i++) {
        HWND c = w[k - 1 - i]; int q = (a.bottom - a.top) / (4 * d); if (q < 1) q = 1;
        x = a.left + (i % q) * d; y = a.top + (i % q) * d;
        if (IsZoomed(c)) ShowWindow(c, SW_RESTORE);
        SetWindowPos(c, HWND_TOP, x, y, (a.right - a.left) * 3 / 4, (a.bottom - a.top) * 3 / 4, SWP_NOACTIVATE);
    }
    return (WORD)k;
}
/* DC_ACTIVE 1, DC_SMALLCAP 2, DC_ICON 4, DC_TEXT 8, DC_INBUTTON 16 */
REXAPI BOOL WINAPI rex_DrawCaption(HWND h, HDC dc, const RECT *r, UINT fl)
{
    typedef BOOL (WINAPI *P)(HWND, HDC, const RECT *, UINT); RECT t; char s[256]; int act = fl & 1, btn = fl & 0x10, om; COLORREF oc; HFONT of; HOST142(P, "DrawCaption");
    if (f) return f(h, dc, r, fl);
    if (!r) return FALSE;
    t = *r;
    FillRect(dc, &t, rex_GetSysColorBrush(btn ? COLOR_BTNFACE : act ? COLOR_ACTIVECAPTION : COLOR_INACTIVECAPTION));
    if (fl & 4) {
        HICON i = (HICON)SendMessageA(h, 0x7F /* WM_GETICON */, 0, 0); int k = t.bottom - t.top - 2;
        if (!i) i = (HICON)CLP142(h, GCL_HICON);
        if (i && k > 0) { rex_DrawIconEx(dc, t.left + 1, t.top + 1, i, k, k, 0, NULL, 3); t.left += k + 2; }
    }
    if (fl & 8) {
        s[0] = 0; GetWindowTextA(h, s, sizeof s);
        om = SetBkMode(dc, TRANSPARENT);
        oc = SetTextColor(dc, GetSysColor(btn ? COLOR_BTNTEXT : act ? COLOR_CAPTIONTEXT : COLOR_INACTIVECAPTIONTEXT));
        of = (HFONT)SelectObject(dc, GetStockObject(SYSTEM_FONT));
        t.left += 2;
        DrawTextA(dc, s, -1, &t, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_LEFT | 0x8000 /* DT_END_ELLIPSIS */);
        SelectObject(dc, of); SetTextColor(dc, oc); SetBkMode(dc, om);
    }
    return TRUE;
}
/* window animation is off here (SPI_GETANIMATION answers so): nothing to draw, as on a Windows set that way */
REXAPI BOOL WINAPI rex_DrawAnimatedRects(HWND h, int id, const RECT *a, const RECT *b) { typedef BOOL (WINAPI *P)(HWND, int, const RECT *, const RECT *); HOST142(P, "DrawAnimatedRects"); return f ? f(h, id, a, b) : a != NULL && b != NULL; }
REXAPI BOOL WINAPI rex_PaintDesktop(HDC dc)
{
    typedef BOOL (WINAPI *P)(HDC); RECT r; HOST142(P, "PaintDesktop");
    if (f) return f(dc);
    if (GetClipBox(dc, &r) == ERROR) return FALSE;
    return FillRect(dc, &r, rex_GetSysColorBrush(COLOR_BACKGROUND)) != 0;
}
/* TPM_* alignment, the anchor's excluded rectangle, the screen's edges */
REXAPI BOOL WINAPI rex_CalculatePopupWindowPosition(const POINT *p, const SIZE *z, UINT fl, RECT *ex, RECT *out)
{
    typedef BOOL (WINAPI *P)(const POINT *, const SIZE *, UINT, RECT *, RECT *); int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN), x, y; RECT o, q; HOST142(P, "CalculatePopupWindowPosition");
    if (f) return f(p, z, fl, ex, out);
    if (!p || !z || !out) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    x = p->x - ((fl & 8) ? z->cx : (fl & 4) ? z->cx / 2 : 0);
    y = p->y - ((fl & 0x20) ? z->cy : (fl & 0x10) ? z->cy / 2 : 0);
    if (x + z->cx > sw) x = sw - z->cx;
    if (x < 0) x = 0;
    if (y + z->cy > sh) y = sh - z->cy;
    if (y < 0) y = 0;
    SetRect(&o, x, y, x + z->cx, y + z->cy);
    if (ex && IntersectRect(&q, &o, ex)) {
        if (fl & 0x40) {                                                     /* TPM_VERTICAL: above or below */
            if (ex->bottom + z->cy <= sh) y = ex->bottom; else if (ex->top - z->cy >= 0) y = ex->top - z->cy;
        } else if (ex->right + z->cx <= sw) x = ex->right; else if (ex->left - z->cx >= 0) x = ex->left - z->cx;
        SetRect(&o, x, y, x + z->cx, y + z->cy);
    }
    *out = o;
    return TRUE;
}

/* ---- menus -------------------------------------------------------------- */
typedef struct { DWORD cb, mask, style; UINT maxh; HBRUSH back; DWORD help; ULONG_PTR data; } MINFO142;
static struct { HMENU m; MINFO142 i; } g_menu142[128]; static int g_menun142; static CRITICAL_SECTION g_cs142; static LONG volatile g_csi142;
static void lock142(void) { rexl_cs_once((long *)&g_csi142, &g_cs142); EnterCriticalSection(&g_cs142); }
static int menu142(HMENU m, int make)
{
    int i, fr = -1;
    for (i = 0; i < g_menun142; i++) { if (g_menu142[i].m == m) return i; if (fr < 0 && !IsMenu(g_menu142[i].m)) fr = i; }
    if (!make) return -1;
    if (fr < 0) { if (g_menun142 == 128) return -1; fr = g_menun142++; }
    memset(&g_menu142[fr], 0, sizeof g_menu142[fr]); g_menu142[fr].m = m;
    return fr;
}
/* the values are kept for GetMenuInfo; NT 3.x draws menus in the system's
 * colours whatever the background brush says */
REXAPI BOOL WINAPI rex_SetMenuInfo(HMENU m, const MINFO142 *i)
{
    typedef BOOL (WINAPI *P)(HMENU, const MINFO142 *); int k, n; HOST142(P, "SetMenuInfo");
    if (f) return f(m, i);
    if (!i || i->cb < sizeof *i || !IsMenu(m)) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    lock142(); k = menu142(m, 1);
    if (k >= 0) {
        MINFO142 *d = &g_menu142[k].i;
        if (i->mask & 1) d->maxh = i->maxh;
        if (i->mask & 2) d->back = i->back;
        if (i->mask & 4) d->help = i->help;
        if (i->mask & 8) d->data = i->data;
        if (i->mask & 0x10) d->style = i->style;
    }
    LeaveCriticalSection(&g_cs142);
    if (i->mask & 0x80000000UL) for (n = GetMenuItemCount(m), k = 0; k < n; k++) { HMENU s = GetSubMenu(m, k); if (s) rex_SetMenuInfo(s, i); }
    return TRUE;
}
REXAPI BOOL WINAPI rex_GetMenuInfo(HMENU m, MINFO142 *i)
{
    typedef BOOL (WINAPI *P)(HMENU, MINFO142 *); int k; MINFO142 z; HOST142(P, "GetMenuInfo");
    if (f) return f(m, i);
    if (!i || i->cb < sizeof *i || !IsMenu(m)) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    memset(&z, 0, sizeof z);
    lock142(); k = menu142(m, 0); if (k >= 0) z = g_menu142[k].i; LeaveCriticalSection(&g_cs142);
    if (i->mask & 1) i->maxh = z.maxh;
    if (i->mask & 2) i->back = z.back;
    if (i->mask & 4) i->help = z.help;
    if (i->mask & 8) i->data = z.data;
    if (i->mask & 0x10) i->style = z.style;
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetMenuContextHelpId(HMENU m, DWORD id) { typedef BOOL (WINAPI *P)(HMENU, DWORD); MINFO142 i; HOST142(P, "SetMenuContextHelpId"); if (f) return f(m, id); memset(&i, 0, sizeof i); i.cb = sizeof i; i.mask = 4; i.help = id; return rex_SetMenuInfo(m, &i); }
REXAPI DWORD WINAPI rex_GetMenuContextHelpId(HMENU m) { typedef DWORD (WINAPI *P)(HMENU); MINFO142 i; HOST142(P, "GetMenuContextHelpId"); if (f) return f(m); memset(&i, 0, sizeof i); i.cb = sizeof i; i.mask = 4; rex_GetMenuInfo(m, &i); return i.help; }
/* the thread's menu ends: WM_CANCELMODE to the window that owns the capture */
int rexsh_popup_on(void); void rexsh_popup_end(void);                 /* shimapi453.c */
REXAPI BOOL WINAPI rex_EndMenu(void)
{
    typedef BOOL (WINAPI *P)(void); HWND w; HOST142(P, "EndMenu");
    if (rexsh_popup_on()) { rexsh_popup_end(); return TRUE; }
    if (f) return f();
    w = GetActiveWindow();
    if (!w) return FALSE;
    SendMessageA(w, WM_CANCELMODE, 0, 0);
    return TRUE;
}
typedef struct { UINT cb, mask, type, state, id; HMENU sub; HBITMAP chk, unchk; ULONG_PTR data; void *text; UINT cch; HBITMAP bmp; } MII142;
BOOL WINAPI rex_GetMenuItemInfoW(HMENU, UINT, BOOL, MII142 *);
BOOL rexsh_mii_get(FARPROC fn, HMENU h, UINT item, BOOL bypos, void *m, int wide);       /* shimapi332.c */
REXAPI BOOL WINAPI rex_GetMenuItemInfoA(HMENU m, UINT it, BOOL pos, MII142 *i)
{
    typedef BOOL (WINAPI *P)(HMENU, UINT, BOOL, MII142 *); WCHAR w[1024]; void *t; UINT n; BOOL r; HOST142(P, "GetMenuItemInfoA");
    if (f) return rexsh_mii_get((FARPROC)f, m, it, pos, i, 0);
    if (!i || !(i->mask & (0x40 /* MIIM_STRING */ | 0x10 /* MIIM_TYPE */)) || !i->text || !i->cch) return rex_GetMenuItemInfoW(m, it, pos, i);
    t = i->text; n = i->cch;
    i->text = w; i->cch = 1024; w[0] = 0;
    r = rex_GetMenuItemInfoW(m, it, pos, i);
    if (r && i->text == w && (i->mask & 0x40 || !(i->type & (4 | 0x100 | 0x800)))) {      /* a text item */
        int k = WideCharToMultiByte(CP_ACP, 0, w, -1, (LPSTR)t, (int)n, NULL, NULL);
        ((char *)t)[n - 1] = 0;
        i->cch = k > 0 ? (UINT)k - 1 : (UINT)lstrlenA((char *)t);
    } else if (r && i->text != w) return r;                                                 /* a bitmap handle etc. */
    i->text = t;
    return r;
}

/* ---- drawing, icons, message box ---------------------------------------- */
typedef BOOL (CALLBACK *DSP142)(HDC, LPARAM, WPARAM, int, int);
BOOL WINAPI rex_DrawStateW(HDC, HBRUSH, DSP142, LPARAM, WPARAM, int, int, int, int, UINT);
REXAPI BOOL WINAPI rex_DrawStateA(HDC dc, HBRUSH b, DSP142 cb, LPARAM l, WPARAM w, int x, int y, int cx, int cy, UINT fl)
{
    typedef BOOL (WINAPI *P)(HDC, HBRUSH, DSP142, LPARAM, WPARAM, int, int, int, int, UINT); UINT t = fl & 0xF; WCHAR s[1024]; int n; HOST142(P, "DrawStateA");
    if (f) return f(dc, b, cb, l, w, x, y, cx, cy, fl);
    if ((t == 1 || t == 2) && l) {                                                        /* DST_TEXT, DST_PREFIXTEXT */
        n = MultiByteToWideChar(CP_ACP, 0, (LPCSTR)l, w ? (int)w : -1, s, 1023);
        if (n < 0) n = 0;
        s[n] = 0;
        return rex_DrawStateW(dc, b, cb, (LPARAM)s, w ? (WPARAM)n : 0, x, y, cx, cy, fl);
    }
    return rex_DrawStateW(dc, b, cb, l, w, x, y, cx, cy, fl);
}
typedef struct { UINT cb; HWND own; HINSTANCE hi; const void *text, *cap; DWORD style; const void *icon; DWORD_PTR help; void *hcb; DWORD lang; } MBP142;
int WINAPI rex_MessageBoxIndirectW(const MBP142 *);
REXAPI int WINAPI rex_MessageBoxIndirectA(const MBP142 *p)
{
    typedef int (WINAPI *P)(const MBP142 *); MBP142 q; WCHAR *t, c[256], i[128]; int r; HOST142(P, "MessageBoxIndirectA");
    if (f) return f(p);
    if (!p) return 0;
    q = *p;
    t = (WCHAR *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 8192 * sizeof(WCHAR));
    if (!t) return 0;
    if (((ULONG_PTR)q.text >> 16) != 0) { MultiByteToWideChar(CP_ACP, 0, (LPCSTR)q.text, -1, t, 8191); q.text = t; }
    if (((ULONG_PTR)q.cap >> 16) != 0) { c[0] = 0; MultiByteToWideChar(CP_ACP, 0, (LPCSTR)q.cap, -1, c, 255); c[255] = 0; q.cap = c; }
    if (((ULONG_PTR)q.icon >> 16) != 0) { i[0] = 0; MultiByteToWideChar(CP_ACP, 0, (LPCSTR)q.icon, -1, i, 127); i[127] = 0; q.icon = i; }
    r = rex_MessageBoxIndirectW(&q);
    HeapFree(GetProcessHeap(), 0, t);
    return r;
}
typedef struct { DWORD cb; BOOL icon; DWORD hx, hy; HBITMAP mask, color; WORD id; WCHAR mod[MAX_PATH], res[MAX_PATH]; } II142W;
typedef struct { DWORD cb; BOOL icon; DWORD hx, hy; HBITMAP mask, color; WORD id; char mod[MAX_PATH], res[MAX_PATH]; } II142A;
REXAPI BOOL WINAPI rex_GetIconInfoExW(HICON h, II142W *i)
{
    typedef BOOL (WINAPI *P)(HICON, II142W *); ICONINFO n; HOST142(P, "GetIconInfoExW");
    if (f) return f(h, i);
    if (!i || i->cb != sizeof *i) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (!GetIconInfo(h, &n)) return FALSE;
    i->icon = n.fIcon; i->hx = n.xHotspot; i->hy = n.yHotspot; i->mask = n.hbmMask; i->color = n.hbmColor; i->id = 0; i->mod[0] = i->res[0] = 0;   /* where it came from is not recorded */
    return TRUE;
}
REXAPI BOOL WINAPI rex_GetIconInfoExA(HICON h, II142A *i)
{
    typedef BOOL (WINAPI *P)(HICON, II142A *); ICONINFO n; HOST142(P, "GetIconInfoExA");
    if (f) return f(h, i);
    if (!i || i->cb != sizeof *i) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (!GetIconInfo(h, &n)) return FALSE;
    i->icon = n.fIcon; i->hx = n.xHotspot; i->hy = n.yHotspot; i->mask = n.hbmMask; i->color = n.hbmColor; i->id = 0; i->mod[0] = i->res[0] = 0;
    return TRUE;
}
/* icons of a program, DLL or icon file in the size asked for: LoadImage's choice of the group's images */
HANDLE WINAPI rex_LoadImageW(HINSTANCE, LPCWSTR, UINT, int, int, UINT);
typedef struct { int at, want, cx, cy; HICON ico; UINT id; } PEI142;
static BOOL CALLBACK pei_cb142(HMODULE m, LPCWSTR type, LPWSTR name, LONG_PTR l)
{
    PEI142 *q = (PEI142 *)l;
    (void)type;
    if (q->at++ != q->want) return TRUE;
    q->ico = (HICON)rex_LoadImageW(m, name, IMAGE_ICON, q->cx, q->cy, 0);
    q->id = ((ULONG_PTR)name >> 16) == 0 ? (UINT)(ULONG_PTR)name : 0;
    return FALSE;
}
/* SHELL32's pictures by their Windows 95 numbers.  NT 3.x's SHELL32 holds
 * none (measured on NT 3.1: no icon resources at all), and programs take the
 * folder, the drives, "My Computer", the programs folder from it by number:
 * Inno Setup's "Select Start Menu Folder" page had an empty place (number
 * 39).  The number in REXSHIM's own resources (res/rexshim.rc), 0 = none. */
static const BYTE shico142[] = {
/*  0 */ 3, 3, 4, 1, 2, 8, 8, 5, 5, 5,      /* document, document, program, folder, open folder, 5.25", 3.5", removable, hard disk, network drive */
/* 10 */ 5, 9, 5, 13, 13, 10, 12, 13, 13, 14, /* .. not connected, CD-ROM, RAM disk, globe, -, computer, printer, network, workgroup, programs */
/* 20 */ 3, 18, 15, 16, 4, 10, 10, 10, 0, 0, /* documents, settings, find, help, run, suspend, undock, shut down, (overlays) */
/* 30 */ 0, 17, 17, 13, 11, 18, 14, 12, 1, 14, /* (overlay), recycle bin empty / full, dial-up, desktop, control panel, program group, printers, fonts, taskbar and start menu */
/* 40 */ 9, 0, 0, 1, 10 };                   /* audio CD, -, -, favourites, log off */
/* index >= 0, or a resource number as -n (n is the index + 1): the picture's resource number in REXSHIM, 0 = none */
UINT rexsh_shell_icon(int idx)
{
    DWORD v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4) return 0;
    if (idx < -1) idx = -idx - 1; else if (idx == -1) return 0;
    return idx < (int)sizeof shico142 ? shico142[idx] : 0;
}
const WCHAR *rexsh_lfn(const WCHAR *in, WCHAR *out, int cap, int create);         /* shimapi90.c */
/* An Explorer with its own SHELL32 (PROGRAM.LOC: that one is loaded as RXSHELL3.DLL): the registry of its Windows names the icons of
 * SYSTEM32\SHELL32.DLL and of EXPLORER.EXE in the Windows folder; here they are the program's */
static int ownshell142(LPCWSTR file, LPWSTR out)
{
    HMODULE m = GetModuleHandleA("RXSHELL3.DLL"); int i, b = 0; WCHAR e[MAX_PATH]; if (!m || !file || HIWORD((ULONG_PTR)file) == 0) return 0;
    for (i = 0; file[i]; i++) if (file[i] == '\\' || file[i] == '/') b = i + 1;
    if (!lstrcmpiW(file + b, L"shell32.dll")) return GetModuleFileNameW(m, out, MAX_PATH) > 0;
    if (lstrcmpiW(file + b, L"explorer.exe") || !(i = (int)GetModuleFileNameW(NULL, e, MAX_PATH)) || i < 13 || lstrcmpiW(e + i - 12, L"explorer.exe")) return 0;
    lstrcpyW(out, e); return 1;
}
REXAPI UINT WINAPI rex_PrivateExtractIconsW(LPCWSTR file, int idx, int cx, int cy, HICON *out, UINT *ids, UINT n, UINT fl)
{
    typedef UINT (WINAPI *P)(LPCWSTR, int, int, int, HICON *, UINT *, UINT, UINT); HMODULE m; UINT got = 0, k; int len; WCHAR full[MAX_PATH], lfn[MAX_PATH * 2], *fp; PEI142 q; int own; BOOL (WINAPI *fr)(HMODULE); HOST142(P, "PrivateExtractIconsW");
    if (f) return f(file, idx, cx, cy, out, ids, n, fl);
    /* (a long name on an 8.3 drive: SearchPath of NT 3.1 does not find it - the icons of Office 2007's documents are in Installer\{90120000-...}) */
    own = ownshell142(file, full);
    if (!own && (!file || !SearchPathW(NULL, rexsh_lfn(file, lfn, MAX_PATH * 2, 0), NULL, MAX_PATH, full, &fp))) return 0xFFFFFFFF;
    q.cx = LOWORD(cx); q.cy = LOWORD(cy);                                    /* (the high words: a second size, not given) */
    len = lstrlenW(full);
    if (!own && len > 11 && out && n && rexsh_shell_icon(idx) && !lstrcmpiW(full + len - 12, L"\\shell32.dll")) {
        for (k = 0; k < n && idx + (int)k < (int)sizeof shico142; k++) {
            UINT id = rexsh_shell_icon(idx < 0 ? idx - (int)k : idx + (int)k);
            out[k] = id ? (HICON)rex_LoadImageW(GetModuleHandleA("REXSHIM.DLL"), (LPCWSTR)(ULONG_PTR)id, IMAGE_ICON, q.cx, q.cy, 0) : NULL;
            if (ids) ids[k] = (UINT)(idx < 0 ? -idx : idx + 1) + k;
            if (!out[k]) break;
            got++;
        }
        return got;
    }
    if (len > 4 && !lstrcmpiW(full + len - 4, L".ico")) {
        if (!out) return 1;
        if (idx || !n) return 0;
        out[0] = (HICON)rex_LoadImageW(NULL, full, IMAGE_ICON, q.cx, q.cy, LR_LOADFROMFILE);
        if (ids) ids[0] = 0;
        return out[0] != NULL;
    }
    {   /* (REXCORE's: NT 3.1 has no data files, core/rexdata.h) */
        HMODULE c = GetModuleHandleA("REXCORE.DLL"); HMODULE (WINAPI *ll)(LPCWSTR, HANDLE, DWORD) = c ? (HMODULE (WINAPI *)(LPCWSTR, HANDLE, DWORD))GetProcAddress(c, "LoadLibraryExW") : NULL;
        fr = c ? (BOOL (WINAPI *)(HMODULE))GetProcAddress(c, "FreeLibrary") : NULL;
        m = ll && fr ? ll(full, NULL, LOAD_LIBRARY_AS_DATAFILE) : LoadLibraryExW(full, NULL, LOAD_LIBRARY_AS_DATAFILE);
    }
    if (!m) return 0xFFFFFFFF;
    if (!out || idx == -1) {                                                 /* how many are there? */
        q.at = 0; q.want = -1;
        EnumResourceNamesW(m, (LPCWSTR)RT_GROUP_ICON, (ENUMRESNAMEPROCW)pei_cb142, (LONG_PTR)&q);
        got = (UINT)q.at;
    } else if (idx < 0) {                                                    /* a resource number */
        if (n) { out[0] = (HICON)rex_LoadImageW(m, (LPCWSTR)(ULONG_PTR)(-idx & 0xFFFF), IMAGE_ICON, q.cx, q.cy, 0); if (ids) ids[0] = (UINT)-idx; got = out[0] != NULL; }
    } else for (k = 0; k < n; k++) {
        q.at = 0; q.want = idx + (int)k; q.ico = NULL; q.id = 0;
        EnumResourceNamesW(m, (LPCWSTR)RT_GROUP_ICON, (ENUMRESNAMEPROCW)pei_cb142, (LONG_PTR)&q);
        if (!q.ico) break;
        out[k] = q.ico; if (ids) ids[k] = q.id;
        got++;
    }
    if (fr) fr(m); else FreeLibrary(m);
    return got;
}
REXAPI UINT WINAPI rex_PrivateExtractIconsA(LPCSTR file, int idx, int cx, int cy, HICON *out, UINT *ids, UINT n, UINT fl)
{
    typedef UINT (WINAPI *P)(LPCSTR, int, int, int, HICON *, UINT *, UINT, UINT); WCHAR w[MAX_PATH]; HOST142(P, "PrivateExtractIconsA");
    if (f) return f(file, idx, cx, cy, out, ids, n, fl);
    if (!file || !MultiByteToWideChar(CP_ACP, 0, file, -1, w, MAX_PATH)) return 0xFFFFFFFF;
    return rex_PrivateExtractIconsW(w, idx, cx, cy, out, ids, n, fl);
}

/* ---- desktops, keyboard, messages --------------------------------------- */
BOOL WINAPI rex_GetUserObjectInformationW(HANDLE, int, PVOID, DWORD, LPDWORD);
REXAPI BOOL WINAPI rex_GetUserObjectInformationA(HANDLE h, int ix, PVOID b, DWORD n, LPDWORD need)
{
    typedef BOOL (WINAPI *P)(HANDLE, int, PVOID, DWORD, LPDWORD); WCHAR w[256]; DWORD k = 0; int c; HOST142(P, "GetUserObjectInformationA");
    if (f) return f(h, ix, b, n, need);
    if (ix != 2 && ix != 3) return rex_GetUserObjectInformationW(h, ix, b, n, need);        /* not UOI_NAME, UOI_TYPE */
    w[0] = 0;
    if (!rex_GetUserObjectInformationW(h, ix, w, sizeof w, &k)) return FALSE;
    c = WideCharToMultiByte(CP_ACP, 0, w, -1, NULL, 0, NULL, NULL);
    if (need) *need = (DWORD)c;
    if ((DWORD)c > n || !b) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    return WideCharToMultiByte(CP_ACP, 0, w, -1, (LPSTR)b, (int)n, NULL, NULL) != 0;
}
REXAPI BOOL WINAPI rex_EnumDesktopWindows(HANDLE d, WNDENUMPROC cb, LPARAM l) { typedef BOOL (WINAPI *P)(HANDLE, WNDENUMPROC, LPARAM); HOST142(P, "EnumDesktopWindows"); return f ? f(d, cb, l) : EnumWindows(cb, l); }
typedef BOOL (CALLBACK *ENA142)(LPSTR, LPARAM); typedef BOOL (CALLBACK *ENW142)(LPWSTR, LPARAM);
REXAPI BOOL WINAPI rex_EnumDesktopsA(HANDLE s, ENA142 cb, LPARAM l) { typedef BOOL (WINAPI *P)(HANDLE, ENA142, LPARAM); char n[] = "Default"; HOST142(P, "EnumDesktopsA"); return f ? f(s, cb, l) : cb(n, l); }
REXAPI BOOL WINAPI rex_EnumDesktopsW(HANDLE s, ENW142 cb, LPARAM l) { typedef BOOL (WINAPI *P)(HANDLE, ENW142, LPARAM); WCHAR n[] = L"Default"; HOST142(P, "EnumDesktopsW"); return f ? f(s, cb, l) : cb(n, l); }
REXAPI BOOL WINAPI rex_EnumWindowStationsA(ENA142 cb, LPARAM l) { typedef BOOL (WINAPI *P)(ENA142, LPARAM); char n[] = "WinSta0"; HOST142(P, "EnumWindowStationsA"); return f ? f(cb, l) : cb(n, l); }
REXAPI BOOL WINAPI rex_EnumWindowStationsW(ENW142 cb, LPARAM l) { typedef BOOL (WINAPI *P)(ENW142, LPARAM); WCHAR n[] = L"WinSta0"; HOST142(P, "EnumWindowStationsW"); return f ? f(cb, l) : cb(n, l); }
REXAPI UINT WINAPI rex_MapVirtualKeyExA(UINT c, UINT t, HANDLE kl) { typedef UINT (WINAPI *P)(UINT, UINT, HANDLE); HOST142(P, "MapVirtualKeyExA"); return f ? f(c, t, kl) : MapVirtualKeyA(c, t); }
REXAPI SHORT WINAPI rex_VkKeyScanExA(CHAR c, HANDLE kl) { typedef SHORT (WINAPI *P)(CHAR, HANDLE); HOST142(P, "VkKeyScanExA"); return f ? f(c, kl) : VkKeyScanA(c); }
REXAPI SHORT WINAPI rex_VkKeyScanExW(WCHAR c, HANDLE kl) { typedef SHORT (WINAPI *P)(WCHAR, HANDLE); HOST142(P, "VkKeyScanExW"); return f ? f(c, kl) : VkKeyScanW(c); }
/* BSF_QUERY 1, BSF_POSTMESSAGE 0x10; the recipients are always the top-level windows of the programs */
static long bsm142(DWORD fl, UINT m, WPARAM w, LPARAM l, int wide)
{
    if (fl & 0x10) return (wide ? PostMessageW(HWND_BROADCAST, m, w, l) : PostMessageA(HWND_BROADCAST, m, w, l)) ? 1 : -1;
    if (wide) SendMessageW(HWND_BROADCAST, m, w, l); else SendMessageA(HWND_BROADCAST, m, w, l);
    return 1;
}
REXAPI long WINAPI rex_BroadcastSystemMessageA(DWORD fl, LPDWORD to, UINT m, WPARAM w, LPARAM l) { typedef long (WINAPI *P)(DWORD, LPDWORD, UINT, WPARAM, LPARAM); HOST142(P, "BroadcastSystemMessageA"); return f ? f(fl, to, m, w, l) : bsm142(fl, m, w, l, 0); }
REXAPI long WINAPI rex_BroadcastSystemMessageW(DWORD fl, LPDWORD to, UINT m, WPARAM w, LPARAM l) { typedef long (WINAPI *P)(DWORD, LPDWORD, UINT, WPARAM, LPARAM); HOST142(P, "BroadcastSystemMessageW"); return f ? f(fl, to, m, w, l) : bsm142(fl, m, w, l, 1); }
REXAPI long WINAPI rex_BroadcastSystemMessageExA(DWORD fl, LPDWORD to, UINT m, WPARAM w, LPARAM l, LPVOID i) { (void)i; return rex_BroadcastSystemMessageA(fl, to, m, w, l); }
REXAPI long WINAPI rex_BroadcastSystemMessageExW(DWORD fl, LPDWORD to, UINT m, WPARAM w, LPARAM l, LPVOID i) { (void)i; return rex_BroadcastSystemMessageW(fl, to, m, w, l); }
REXAPI UINT_PTR WINAPI rex_SetCoalescableTimer(HWND h, UINT_PTR id, UINT ms, TIMERPROC p, ULONG tol) { typedef UINT_PTR (WINAPI *P)(HWND, UINT_PTR, UINT, TIMERPROC, ULONG); HOST142(P, "SetCoalescableTimer"); return f ? f(h, id, ms, p, tol) : SetTimer(h, id, ms, p); }
REXAPI LPARAM WINAPI rex_SetMessageExtraInfo(LPARAM l) { typedef LPARAM (WINAPI *P)(LPARAM); static LPARAM last; LPARAM o = last; HOST142(P, "SetMessageExtraInfo"); if (f) return f(l); last = l; return o; }
REXAPI BOOL WINAPI rex_IsGUIThread(BOOL conv) { typedef BOOL (WINAPI *P)(BOOL); HOST142(P, "IsGUIThread"); return f ? f(conv) : TRUE; }     /* every thread may make windows before Windows 2000 */
REXAPI BOOL WINAPI rex_GetProcessDefaultLayout(DWORD *d) { typedef BOOL (WINAPI *P)(DWORD *); HOST142(P, "GetProcessDefaultLayout"); if (f) return f(d); if (!d) return FALSE; *d = 0; return TRUE; }
/* a text for the "programs are still running" screen, which this system does not have: kept for ShutdownBlockReasonQuery */
REXAPI BOOL WINAPI rex_ShutdownBlockReasonCreate(HWND h, LPCWSTR s)
{
    typedef BOOL (WINAPI *P)(HWND, LPCWSTR); WCHAR *o, *c; HOST142(P, "ShutdownBlockReasonCreate");
    if (f) return f(h, s);
    if (!IsWindow(h) || !s) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    o = (WCHAR *)GetPropA(h, "RexShutR"); c = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (lstrlenW(s) + 1) * sizeof(WCHAR));
    if (!c) return FALSE;
    lstrcpyW(c, s); SetPropA(h, "RexShutR", (HANDLE)c);
    if (o) HeapFree(GetProcessHeap(), 0, o);
    return TRUE;
}
REXAPI BOOL WINAPI rex_ShutdownBlockReasonDestroy(HWND h)
{ typedef BOOL (WINAPI *P)(HWND); WCHAR *o; HOST142(P, "ShutdownBlockReasonDestroy"); if (f) return f(h); o = (WCHAR *)RemovePropA(h, "RexShutR"); if (o) HeapFree(GetProcessHeap(), 0, o); return IsWindow(h); }
REXAPI BOOL WINAPI rex_ShutdownBlockReasonQuery(HWND h, LPWSTR s, DWORD *n)
{
    typedef BOOL (WINAPI *P)(HWND, LPWSTR, DWORD *); WCHAR *o; DWORD k; HOST142(P, "ShutdownBlockReasonQuery");
    if (f) return f(h, s, n);
    o = (WCHAR *)GetPropA(h, "RexShutR");
    if (!o || !n) return FALSE;
    k = (DWORD)lstrlenW(o) + 1;
    if (s && *n >= k) lstrcpyW(s, o);
    *n = k;
    return TRUE;
}

/* ---- the clipboard's changes: one hidden viewer window, on a thread of its own ---- */
static LONG volatile g_clipn142; static HWND g_clipw142, g_clipnext142, g_clipl142[32]; static HANDLE g_clipt142;
static LRESULT CALLBACK clip_proc142(HWND h, UINT m, WPARAM w, LPARAM l)
{
    int i;
    if (m == WM_DRAWCLIPBOARD) {
        g_clipn142++;
        for (i = 0; i < 32; i++) if (g_clipl142[i]) PostMessageA(g_clipl142[i], 0x31D /* WM_CLIPBOARDUPDATE */, 0, 0);
        if (g_clipnext142) SendMessageA(g_clipnext142, m, w, l);
        return 0;
    }
    if (m == WM_CHANGECBCHAIN) { if ((HWND)w == g_clipnext142) g_clipnext142 = (HWND)l; else if (g_clipnext142) SendMessageA(g_clipnext142, m, w, l); return 0; }
    if (m == WM_DESTROY) { ChangeClipboardChain(h, g_clipnext142); PostQuitMessage(0); return 0; }
    return DefWindowProcA(h, m, w, l);
}
static DWORD WINAPI clip_thread142(LPVOID ev)
{
    WNDCLASSA c; MSG m;
    memset(&c, 0, sizeof c); c.lpfnWndProc = clip_proc142; c.hInstance = GetModuleHandleA("REXSHIM.DLL"); c.lpszClassName = "RexClipView";
    RegisterClassA(&c);
    g_clipw142 = CreateWindowExA(0, "RexClipView", "", WS_POPUP, 0, 0, 0, 0, NULL, NULL, c.hInstance, NULL);
    if (g_clipw142) g_clipnext142 = SetClipboardViewer(g_clipw142);
    SetEvent((HANDLE)ev);
    while (g_clipw142 && GetMessageA(&m, NULL, 0, 0)) DispatchMessageA(&m);
    return 0;
}
static int clip_on142(void)
{
    DWORD t; HANDLE ev;
    lock142();
    if (!g_clipt142) {
        ev = CreateEventA(NULL, TRUE, FALSE, NULL);
        g_clipt142 = CreateThread(NULL, 0, clip_thread142, ev, 0, &t);
        if (g_clipt142) WaitForSingleObject(ev, 5000);
        CloseHandle(ev);
    }
    LeaveCriticalSection(&g_cs142);
    return g_clipw142 != NULL;
}
REXAPI DWORD WINAPI rex_GetClipboardSequenceNumber(void) { typedef DWORD (WINAPI *P)(void); HOST142(P, "GetClipboardSequenceNumber"); if (f) return f(); return clip_on142() ? (DWORD)g_clipn142 + 1 : 0; }
REXAPI BOOL WINAPI rex_AddClipboardFormatListener(HWND h)
{
    typedef BOOL (WINAPI *P)(HWND); int i; HOST142(P, "AddClipboardFormatListener");
    if (f) return f(h);
    if (!IsWindow(h) || !clip_on142()) { SetLastError(ERROR_INVALID_WINDOW_HANDLE); return FALSE; }
    for (i = 0; i < 32; i++) if (g_clipl142[i] && !IsWindow(g_clipl142[i])) g_clipl142[i] = NULL;
    for (i = 0; i < 32; i++) if (g_clipl142[i] == h) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    for (i = 0; i < 32; i++) if (!g_clipl142[i]) { g_clipl142[i] = h; return TRUE; }
    SetLastError(ERROR_NOT_ENOUGH_MEMORY);
    return FALSE;
}
REXAPI BOOL WINAPI rex_RemoveClipboardFormatListener(HWND h)
{
    typedef BOOL (WINAPI *P)(HWND); int i; HOST142(P, "RemoveClipboardFormatListener");
    if (f) return f(h);
    for (i = 0; i < 32; i++) if (g_clipl142[i] == h) { g_clipl142[i] = NULL; return TRUE; }
    SetLastError(ERROR_INVALID_PARAMETER);
    return FALSE;
}
REXAPI BOOL WINAPI rex_GetUpdatedClipboardFormats(UINT *l, UINT n, UINT *out)
{
    typedef BOOL (WINAPI *P)(UINT *, UINT, UINT *); UINT c = 0, x = 0; HOST142(P, "GetUpdatedClipboardFormats");
    if (f) return f(l, n, out);
    if (!out) { SetLastError(ERROR_NOACCESS); return FALSE; }
    if (OpenClipboard(NULL)) { while ((x = EnumClipboardFormats(x)) != 0) { if (l && c < n) l[c] = x; c++; } CloseClipboard(); }
    *out = c;
    if (c > n) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    return TRUE;
}

/* ---- DPI: one screen of one resolution ---------------------------------- */
static UINT dpi142(void) { static UINT d; if (!d) { HDC dc = GetDC(NULL); d = (UINT)GetDeviceCaps(dc, LOGPIXELSX); ReleaseDC(NULL, dc); if (!d) d = 96; } return d; }
/* the contexts: shimapi346.c */
REXAPI UINT WINAPI rex_GetDpiForSystem(void) { typedef UINT (WINAPI *P)(void); HOST142(P, "GetDpiForSystem"); return f ? f() : dpi142(); }
REXAPI UINT WINAPI rex_GetDpiForWindow(HWND h) { typedef UINT (WINAPI *P)(HWND); HOST142(P, "GetDpiForWindow"); return f ? f(h) : IsWindow(h) ? dpi142() : 0; }
REXAPI UINT WINAPI rex_GetSystemDpiForProcess(HANDLE p) { typedef UINT (WINAPI *P)(HANDLE); HOST142(P, "GetSystemDpiForProcess"); return f ? f(p) : dpi142(); }
int WINAPI rex_GetSystemMetrics(int);                         /* shimapi19.c: NT 3.1 reads another table past number 43 (SM_CYEDGE gave 800000h) */
REXAPI int WINAPI rex_GetSystemMetricsForDpi(int i, UINT d) { typedef int (WINAPI *P)(int, UINT); int v; HOST142(P, "GetSystemMetricsForDpi"); if (f) return f(i, d); v = rex_GetSystemMetrics(i); return d && d != dpi142() && i != SM_CXSCREEN && i != SM_CYSCREEN ? MulDiv(v, (int)d, (int)dpi142()) : v; }
REXAPI BOOL WINAPI rex_AdjustWindowRectExForDpi(RECT *r, DWORD s, BOOL m, DWORD x, UINT d) { typedef BOOL (WINAPI *P)(RECT *, DWORD, BOOL, DWORD, UINT); HOST142(P, "AdjustWindowRectExForDpi"); return f ? f(r, s, m, x, d) : AdjustWindowRectEx(r, s, m, x); }
REXAPI BOOL WINAPI rex_SystemParametersInfoForDpi(UINT a, UINT u, PVOID p, UINT w, UINT d) { typedef BOOL (WINAPI *P)(UINT, UINT, PVOID, UINT, UINT); HOST142(P, "SystemParametersInfoForDpi"); return f ? f(a, u, p, w, d) : SystemParametersInfoW(a, u, p, w); }
REXAPI BOOL WINAPI rex_EnableNonClientDpiScaling(HWND h) { typedef BOOL (WINAPI *P)(HWND); HOST142(P, "EnableNonClientDpiScaling"); return f ? f(h) : IsWindow(h); }
REXAPI BOOL WINAPI rex_LogicalToPhysicalPoint(HWND h, POINT *p) { (void)h; return p != NULL; }
REXAPI BOOL WINAPI rex_PhysicalToLogicalPoint(HWND h, POINT *p) { (void)h; return p != NULL; }
REXAPI BOOL WINAPI rex_LogicalToPhysicalPointForPerMonitorDPI(HWND h, POINT *p) { (void)h; return p != NULL; }
REXAPI BOOL WINAPI rex_PhysicalToLogicalPointForPerMonitorDPI(HWND h, POINT *p) { (void)h; return p != NULL; }
REXAPI BOOL WINAPI rex_GetPhysicalCursorPos(POINT *p) { return GetCursorPos(p); }
REXAPI BOOL WINAPI rex_SetPhysicalCursorPos(int x, int y) { return SetCursorPos(x, y); }
REXAPI HWND WINAPI rex_WindowFromPhysicalPoint(POINT p) { return WindowFromPoint(p); }
