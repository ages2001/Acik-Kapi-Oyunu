/*
 * shimapi46.c - RetroExtender shim: a notification area for the systems
 *               whose shell has none (Windows NT 3.x, Program Manager)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Shell_NotifyIcon is the Windows 95 / NT 4.0 shell's.  Under Program
 * Manager there is no taskbar: programs that keep an icon there (Electron
 * and Chromium's status tray: "Unable to create status tray icon", download
 * managers, chat programs) had no icon to click and some no way back to
 * their window.
 *
 * Where SHELL32 has no Shell_NotifyIcon, REXSHIM shows a small always-on-top
 * window in the bottom right corner of the screen, "Notification Area",
 * holding the icons of every program (one window for the whole session):
 *
 *   NIM_ADD / NIM_MODIFY / NIM_DELETE / NIM_SETVERSION / NIM_SETFOCUS,
 *   NIF_MESSAGE, NIF_ICON, NIF_TIP (shown when the mouse rests on the icon),
 *   NIF_STATE (NIS_HIDDEN), NIF_INFO (a balloon above the area with title
 *   and text, NIN_BALLOONSHOW / NIN_BALLOONUSERCLICK / NIN_BALLOONTIMEOUT /
 *   NIN_BALLOONHIDE), NIF_GUID (the icon is found by its GUID);
 *   the mouse messages go to the program's window as the shell sends them:
 *   before NOTIFYICON_VERSION_4 wParam = id, lParam = the message (and
 *   WM_CONTEXTMENU / NIN_SELECT from version 3 on); with version 4 wParam =
 *   the cursor position, lParam = message | id << 16;
 *   Shell_NotifyIconGetRect gives the icon's place on the screen;
 *   Shell_NotifyIconA converts and calls the same.
 *
 * The window lives on a thread of the first process that adds an icon;
 * the others send their requests to it (WM_COPYDATA).  Icons whose window
 * is gone are removed, as Explorer does.  When that process ends, its
 * REXSHIM sends "TaskbarCreated" to every top-level window - the message the
 * shell sends after a restart - and the programs add their icons again: the
 * first of them is the new home of the area.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);   /* shimapi25.c: REX_TRACE=file */

#define T46_CLASS   "RexNotifyArea"
#define T46_TIP     "RexNotifyTip"
#define T46_MAGIC   0x54584552UL                                 /* 'REXT' */
#define T46_MAX     64
#define T46_ICON    16
#define T46_CELL    22

/* NOTIFYICONDATAW as Windows Vista lays it out; smaller versions are a
 * prefix of it (cbSize says which) */
typedef struct {
    DWORD cbSize; HWND hWnd; UINT uID; UINT uFlags; UINT uCallbackMessage; HICON hIcon;
    WCHAR szTip[128]; DWORD dwState, dwStateMask; WCHAR szInfo[256];
    UINT uVersion; WCHAR szInfoTitle[64]; DWORD dwInfoFlags; GUID guidItem; HICON hBalloonIcon;
} T46_NID;
#define T46_V1W ((DWORD)(ULONG_PTR)&((T46_NID *)0)->szTip + 64 * sizeof(WCHAR))
#define T46_V2W ((DWORD)(ULONG_PTR)&((T46_NID *)0)->guidItem)
#define T46_V3W ((DWORD)(ULONG_PTR)&((T46_NID *)0)->hBalloonIcon)
typedef struct {                                                 /* NOTIFYICONDATAA */
    DWORD cbSize; HWND hWnd; UINT uID; UINT uFlags; UINT uCallbackMessage; HICON hIcon;
    char szTip[128]; DWORD dwState, dwStateMask; char szInfo[256];
    UINT uVersion; char szInfoTitle[64]; DWORD dwInfoFlags; GUID guidItem; HICON hBalloonIcon;
} T46_NIDA;
#define T46_V1A ((DWORD)(ULONG_PTR)&((T46_NIDA *)0)->szTip + 64)
#define T46_V2A ((DWORD)(ULONG_PTR)&((T46_NIDA *)0)->guidItem)
#define T46_V3A ((DWORD)(ULONG_PTR)&((T46_NIDA *)0)->hBalloonIcon)

typedef struct { DWORD magic, msg; T46_NID d; } T46_REQ;
typedef struct {
    HWND hwnd; UINT id; UINT cbmsg; HICON icon; WCHAR tip[128];
    DWORD state; UINT version; GUID guid; int hasguid;
} T46_ITEM;

static T46_ITEM g46_it[T46_MAX]; static int g46_n;               /* in the hosting process */
static HWND g46_wnd, g46_tipw, g46_balw;
static HANDLE g46_thread; static DWORD g46_tid;
static int g46_hover = -1, g46_tipshown, g46_balitem = -1;
static WCHAR g46_baltitle[64], g46_baltext[256];
static UINT g46_taskbarcreated;
static long volatile g46_st; static CRITICAL_SECTION g46_cs;

static FARPROC host46(const char *fn)
{
    HMODULE m = GetModuleHandleA("SHELL32.DLL"), self = GetModuleHandleA("REXSHIM.DLL");
    FARPROC f;
    MEMORY_BASIC_INFORMATION mi;
    if (!m) m = LoadLibraryA("SHELL32.DLL");
    f = m ? GetProcAddress(m, fn) : NULL;
    if (f && self && VirtualQuery((LPCVOID)f, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) f = NULL;
    return f;
}
static void wcpy46(WCHAR *d, const WCHAR *s, int cap) { int i; for (i = 0; s[i] && i < cap - 1; i++) d[i] = s[i]; d[i] = 0; }
static int wlen46(const WCHAR *s) { int n = 0; while (s[n]) n++; return n; }

/* ---- drawing ------------------------------------------------------------- */
static void icon46(HDC dc, HICON ic, int x, int y)
{
    ICONINFO ii; BITMAP bm; HDC m;
    if (!ic) return;
    if (!GetIconInfo(ic, &ii)) { rexsh_trace("Notification area", "GetIconInfo failed", (DWORD)(ULONG_PTR)ic, GetLastError()); return; }
    m = CreateCompatibleDC(dc);
    if (ii.hbmMask && GetObjectA(ii.hbmMask, sizeof bm, &bm)) {
        int w = bm.bmWidth, h = ii.hbmColor ? bm.bmHeight : bm.bmHeight / 2;
        SelectObject(m, ii.hbmMask);
        SetStretchBltMode(dc, COLORONCOLOR);
        StretchBlt(dc, x, y, T46_ICON, T46_ICON, m, 0, 0, w, h, SRCAND);
        if (ii.hbmColor) { SelectObject(m, ii.hbmColor); StretchBlt(dc, x, y, T46_ICON, T46_ICON, m, 0, 0, w, h, SRCINVERT); }
        else StretchBlt(dc, x, y, T46_ICON, T46_ICON, m, 0, h, w, h, SRCINVERT);   /* monochrome: AND over XOR */
    }
    DeleteDC(m);
    if (ii.hbmMask) DeleteObject(ii.hbmMask);
    if (ii.hbmColor) DeleteObject(ii.hbmColor);
}
static int visible46(int i) { return !(g46_it[i].state & 1); }   /* NIS_HIDDEN */
static int nvis46(void) { int i, n = 0; for (i = 0; i < g46_n; i++) if (visible46(i)) n++; return n; }
/* the item under x of the area's client area */
static int hit46(int x)
{
    int i, k = 0;
    for (i = 0; i < g46_n; i++) {
        if (!visible46(i)) continue;
        if (x >= 3 + k * T46_CELL && x < 3 + (k + 1) * T46_CELL) return i;
        k++;
    }
    return -1;
}
void rexsh_front_lent(HWND had, HWND got);                     /* shimapi345.c */
static HWND g46_had; static DWORD g46_placed;                  /* who was in front when the area was put on the screen, and when */
static void place46(void)
{
    HWND had = GetForegroundWindow();
    int n = nvis46(), sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    int w = 6 + n * T46_CELL + 2 * GetSystemMetrics(SM_CXBORDER), h = T46_CELL + 6 + 2 * GetSystemMetrics(SM_CYBORDER);
    if (!g46_wnd) return;
    if (!n) { ShowWindow(g46_wnd, SW_HIDE); return; }
    SetWindowPos(g46_wnd, HWND_TOPMOST, sw - w - 2, sh - h - 2, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    if (had != g46_wnd) { g46_had = had; g46_placed = GetTickCount(); rexsh_front_lent(had, g46_wnd); }
    InvalidateRect(g46_wnd, NULL, TRUE);
}
static void rect46(int i, RECT *r)
{
    int k = 0, j; POINT p = { 0, 0 };
    for (j = 0; j < i; j++) if (visible46(j)) k++;
    ClientToScreen(g46_wnd, &p);
    r->left = p.x + 3 + k * T46_CELL; r->top = p.y + 3;
    r->right = r->left + T46_CELL; r->bottom = r->top + T46_CELL;
}

/* a popup with text: the tooltip (one line) or the balloon (title + text) */
static void popup46(HWND w, const WCHAR *title, const WCHAR *text, int item)
{
    HDC dc = GetDC(w); HFONT f = (HFONT)GetStockObject(ANSI_VAR_FONT), of = (HFONT)SelectObject(dc, f);
    RECT tr = { 0, 0, 260, 0 }, br = { 0, 0, 260, 0 }, ir; int tw, th, x, y;
    char a[600];
    if (title && title[0]) { WideCharToMultiByte(CP_ACP, 0, title, -1, a, sizeof a, NULL, NULL); DrawTextA(dc, a, -1, &tr, DT_CALCRECT | DT_WORDBREAK); }
    WideCharToMultiByte(CP_ACP, 0, text, -1, a, sizeof a, NULL, NULL);
    DrawTextA(dc, a, -1, &br, DT_CALCRECT | DT_WORDBREAK);
    SelectObject(dc, of); ReleaseDC(w, dc);
    tw = (tr.right > br.right ? tr.right : br.right) + 10; th = tr.bottom + br.bottom + 8 + (tr.bottom ? 4 : 0);
    rect46(item, &ir);
    x = ir.left + T46_CELL / 2 - tw / 2; y = ir.top - th - 6;
    if (x + tw > GetSystemMetrics(SM_CXSCREEN) - 2) x = GetSystemMetrics(SM_CXSCREEN) - 2 - tw;
    if (x < 2) x = 2;
    if (y < 2) y = ir.bottom + 6;
    SetWindowPos(w, HWND_TOPMOST, x, y, tw, th, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(w, NULL, TRUE);
}
static LRESULT CALLBACK tipproc46(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    if (m == WM_PAINT) {
        PAINTSTRUCT ps; HDC dc = BeginPaint(w, &ps); RECT r; HFONT of; char a[600]; int bal = w == g46_balw;
        HBRUSH bg = CreateSolidBrush(RGB(255, 255, 225));
        GetClientRect(w, &r);
        FillRect(dc, &r, bg); DeleteObject(bg);
        FrameRect(dc, &r, (HBRUSH)GetStockObject(BLACK_BRUSH));
        SetBkMode(dc, TRANSPARENT);
        of = (HFONT)SelectObject(dc, GetStockObject(ANSI_VAR_FONT));
        InflateRect(&r, -5, -4);
        if (bal) {
            RECT t = r;
            if (g46_baltitle[0]) {
                WideCharToMultiByte(CP_ACP, 0, g46_baltitle, -1, a, sizeof a, NULL, NULL);
                DrawTextA(dc, a, -1, &t, DT_CALCRECT | DT_WORDBREAK);
                DrawTextA(dc, a, -1, &t, DT_WORDBREAK);
                r.top = t.bottom + 4;
            }
            WideCharToMultiByte(CP_ACP, 0, g46_baltext, -1, a, sizeof a, NULL, NULL);
        } else if (g46_hover >= 0 && g46_hover < g46_n)
            WideCharToMultiByte(CP_ACP, 0, g46_it[g46_hover].tip, -1, a, sizeof a, NULL, NULL);
        else a[0] = 0;
        DrawTextA(dc, a, -1, &r, DT_WORDBREAK);
        SelectObject(dc, of);
        EndPaint(w, &ps);
        return 0;
    }
    if (m == WM_LBUTTONDOWN && w == g46_balw) {                  /* a click on the balloon */
        int i = g46_balitem;
        KillTimer(g46_wnd, 2);
        ShowWindow(w, SW_HIDE);
        g46_balitem = -1;
        if (i >= 0 && i < g46_n && g46_it[i].cbmsg) {
            T46_ITEM *t = &g46_it[i];
            PostMessageA(t->hwnd, t->cbmsg, t->version >= 4 ? 0 : t->id, t->version >= 4 ? (LPARAM)(0x405 | (t->id << 16)) : 0x405);   /* NIN_BALLOONUSERCLICK */
        }
        return 0;
    }
    return DefWindowProcA(w, m, wp, lp);
}

/* the program's callback for a mouse message on item i */
static void notify46(int i, UINT mouse, int x, int y)
{
    T46_ITEM *t = &g46_it[i];
    if (!t->cbmsg || !IsWindow(t->hwnd)) return;
    if (t->version >= 4) PostMessageA(t->hwnd, t->cbmsg, (WPARAM)MAKELONG(x, y), (LPARAM)(mouse | (t->id << 16)));
    else PostMessageA(t->hwnd, t->cbmsg, (WPARAM)t->id, (LPARAM)mouse);
}
static void balloonend46(UINT why)
{
    int i = g46_balitem;
    if (i < 0) return;
    g46_balitem = -1;
    KillTimer(g46_wnd, 2);
    if (g46_balw) ShowWindow(g46_balw, SW_HIDE);
    if (i < g46_n && g46_it[i].cbmsg) {
        T46_ITEM *t = &g46_it[i];
        PostMessageA(t->hwnd, t->cbmsg, t->version >= 4 ? 0 : t->id, t->version >= 4 ? (LPARAM)(why | (t->id << 16)) : (LPARAM)why);
    }
}

/* ---- the requests -------------------------------------------------------- */
static int find46(const T46_NID *d)
{
    int i;
    for (i = 0; i < g46_n; i++) {
        if ((d->uFlags & 0x20) && d->cbSize > T46_V2W && g46_it[i].hasguid) {   /* NIF_GUID */
            if (!memcmp(&g46_it[i].guid, &d->guidItem, sizeof(GUID))) return i;
        } else if (g46_it[i].hwnd == d->hWnd && g46_it[i].id == d->uID) return i;
    }
    return -1;
}
static BOOL apply46(DWORD msg, const T46_NID *d)
{
    int i = find46(d);
    T46_ITEM *t;
    switch (msg) {
    case 0:                                                      /* NIM_ADD */
        if (i >= 0 || g46_n >= T46_MAX) return FALSE;
        t = &g46_it[g46_n++];
        memset(t, 0, sizeof *t);
        t->hwnd = d->hWnd; t->id = d->uID;
        if ((d->uFlags & 0x20) && d->cbSize > T46_V2W) { t->guid = d->guidItem; t->hasguid = 1; }
        i = g46_n - 1;
        /* fall through: the fields given */
    case 1:                                                      /* NIM_MODIFY */
        if (i < 0) return FALSE;
        t = &g46_it[i];
        if (d->uFlags & 1) t->cbmsg = d->uCallbackMessage;       /* NIF_MESSAGE */
        if (d->uFlags & 2) {                                     /* NIF_ICON: a copy of our own, as the shell
                                                                  * keeps (programs free theirs afterwards:
                                                                  * Electron's goes with its NativeImage) */
            HICON c = d->hIcon ? CopyIcon(d->hIcon) : NULL;
            if (t->icon) DestroyIcon(t->icon);
            t->icon = c;
        }
        if (d->uFlags & 4) wcpy46(t->tip, d->szTip, d->cbSize > T46_V1W ? 128 : 64);   /* NIF_TIP */
        if ((d->uFlags & 8) && d->cbSize > T46_V1W) t->state = (t->state & ~d->dwStateMask) | (d->dwState & d->dwStateMask);   /* NIF_STATE */
        if ((d->uFlags & 0x10) && d->cbSize > T46_V1W) {          /* NIF_INFO: the balloon */
            if (g46_balitem >= 0) balloonend46(0x403);           /* NIN_BALLOONHIDE */
            if (d->szInfo[0] && visible46(i)) {
                UINT ms = d->uVersion < 10000 ? 10000 : d->uVersion > 30000 ? 30000 : d->uVersion;
                wcpy46(g46_baltitle, d->szInfoTitle, 64); wcpy46(g46_baltext, d->szInfo, 256);
                g46_balitem = i;
                place46();
                popup46(g46_balw, g46_baltitle, g46_baltext, i);
                SetTimer(g46_wnd, 2, ms, NULL);
                if (t->cbmsg) PostMessageA(t->hwnd, t->cbmsg, t->version >= 4 ? 0 : t->id, t->version >= 4 ? (LPARAM)(0x402 | (t->id << 16)) : 0x402);   /* NIN_BALLOONSHOW */
            }
        }
        place46();
        return TRUE;
    case 2:                                                      /* NIM_DELETE */
        if (i < 0) return FALSE;
        if (g46_balitem == i) balloonend46(0x403);
        else if (g46_balitem > i) g46_balitem--;
        if (g46_hover == i) { g46_hover = -1; ShowWindow(g46_tipw, SW_HIDE); }
        if (g46_it[i].icon) DestroyIcon(g46_it[i].icon);
        memmove(&g46_it[i], &g46_it[i + 1], (size_t)(g46_n - i - 1) * sizeof g46_it[0]);
        g46_n--;
        place46();
        return TRUE;
    case 3:                                                      /* NIM_SETFOCUS */
        return i >= 0;
    case 4:                                                      /* NIM_SETVERSION */
        if (i < 0) return FALSE;
        if (d->uVersion > 4) return FALSE;
        g46_it[i].version = d->uVersion;
        return TRUE;
    }
    return FALSE;
}

static LRESULT CALLBACK areaproc46(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    switch (m) {
    case WM_COPYDATA: {
        const COPYDATASTRUCT *cd = (const COPYDATASTRUCT *)lp; T46_REQ r;
        if (!cd || cd->dwData != T46_MAGIC || cd->cbData != sizeof r) return FALSE;
        memcpy(&r, cd->lpData, sizeof r);
        if (r.magic != T46_MAGIC) return FALSE;
        if (r.msg == 0x100) {                                    /* Shell_NotifyIconGetRect */
            int i = find46(&r.d); RECT rc;
            if (i < 0 || !visible46(i)) return 0;
            rect46(i, &rc);
            return MAKELONG(rc.left, rc.top);
        }
        return apply46(r.msg, &r.d);
    }
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(w, &ps); int i, k = 0;
        for (i = 0; i < g46_n; i++) {
            if (!visible46(i)) continue;
            icon46(dc, g46_it[i].icon, 3 + k * T46_CELL + (T46_CELL - T46_ICON) / 2, 3 + (T46_CELL - T46_ICON) / 2);
            k++;
        }
        EndPaint(w, &ps);
        return 0;
    }
    case WM_ERASEBKGND: {
        RECT r; HBRUSH b = CreateSolidBrush(GetSysColor(COLOR_BTNFACE));
        GetClientRect(w, &r); FillRect((HDC)wp, &r, b); DeleteObject(b);
        return 1;
    }
    case WM_MOUSEMOVE: case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_LBUTTONDBLCLK:
    case WM_RBUTTONDOWN: case WM_RBUTTONUP: case WM_RBUTTONDBLCLK:
    case WM_MBUTTONDOWN: case WM_MBUTTONUP: case WM_MBUTTONDBLCLK: {
        int i = hit46((short)LOWORD(lp)); POINT p;
        GetCursorPos(&p);
        if (m == WM_MOUSEMOVE) {
            if (i != g46_hover) {
                g46_hover = i; g46_tipshown = 0;
                ShowWindow(g46_tipw, SW_HIDE);
                if (i >= 0) SetTimer(w, 1, 600, NULL);
            }
        } else if (g46_tipw) { ShowWindow(g46_tipw, SW_HIDE); g46_tipshown = 1; }
        if (i < 0) return 0;
        notify46(i, m, p.x, p.y);
        if (g46_it[i].version >= 3) {
            if (m == WM_RBUTTONUP) notify46(i, 0x7B, p.x, p.y);           /* WM_CONTEXTMENU */
            if (m == WM_LBUTTONUP) notify46(i, 0x400, p.x, p.y);          /* NIN_SELECT */
        }
        return 0;
    }
    case WM_ACTIVATE:                                            /* nobody clicked it: NT 3.x made it active for being new (the server does so a moment later) */
        if (LOWORD(wp) == WA_ACTIVE && g46_had && GetTickCount() - g46_placed < 3000) PostMessageA(w, WM_APP + 46, 0, 0);
        return 0;
    case WM_APP + 46:
        if (g46_had) rexsh_front_lent(g46_had, w);
        g46_had = NULL;
        return 0;
    case WM_TIMER:
        if (wp == 1) {                                           /* the tooltip, and the hover's end */
            POINT p; RECT r;
            GetCursorPos(&p); GetWindowRect(w, &r);
            if (!PtInRect(&r, p)) { g46_hover = -1; ShowWindow(g46_tipw, SW_HIDE); KillTimer(w, 1); return 0; }
            if (g46_hover >= 0 && !g46_tipshown && g46_it[g46_hover].tip[0] && g46_balitem < 0) {
                popup46(g46_tipw, NULL, g46_it[g46_hover].tip, g46_hover);
                g46_tipshown = 1;
            }
            SetTimer(w, 1, 250, NULL);
        } else if (wp == 2) balloonend46(0x404);                 /* NIN_BALLOONTIMEOUT */
        else if (wp == 3) {                                      /* icons whose window is gone */
            int i, gone = 0;
            for (i = g46_n - 1; i >= 0; i--)
                if (!IsWindow(g46_it[i].hwnd)) {
                    if (g46_balitem == i) balloonend46(0x403);
                    if (g46_it[i].icon) DestroyIcon(g46_it[i].icon);
                    memmove(&g46_it[i], &g46_it[i + 1], (size_t)(g46_n - i - 1) * sizeof g46_it[0]);
                    g46_n--; gone = 1;
                }
            if (gone) place46();
        }
        return 0;
    }
    return DefWindowProcA(w, m, wp, lp);
}

static DWORD WINAPI thread46(LPVOID p)
{
    HANDLE ready = (HANDLE)p; MSG msg; WNDCLASSA wc;
    HINSTANCE hi = GetModuleHandleA("REXSHIM.DLL");
    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = areaproc46; wc.hInstance = hi; wc.hCursor = LoadCursorA(NULL, (LPCSTR)IDC_ARROW);
    wc.lpszClassName = T46_CLASS; wc.style = CS_DBLCLKS;
    RegisterClassA(&wc);
    wc.lpfnWndProc = tipproc46; wc.lpszClassName = T46_TIP; wc.style = CS_SAVEBITS;
    RegisterClassA(&wc);
    g46_wnd = CreateWindowExA(WS_EX_TOPMOST, T46_CLASS, "" /* (no title: it is no task, neither in the Task List nor in Task Manager) */, WS_POPUP | WS_BORDER,
                              0, 0, 10, 10, NULL, NULL, hi, NULL);
    g46_tipw = CreateWindowExA(WS_EX_TOPMOST, T46_TIP, "", WS_POPUP, 0, 0, 10, 10, NULL, NULL, hi, NULL);
    g46_balw = CreateWindowExA(WS_EX_TOPMOST, T46_TIP, "", WS_POPUP, 0, 0, 10, 10, NULL, NULL, hi, NULL);
    if (g46_wnd) SetTimer(g46_wnd, 3, 2000, NULL);
    SetEvent(ready);
    if (!g46_wnd) return 1;
    while (GetMessageA(&msg, NULL, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageA(&msg); }
    return 0;
}
/* the area's window: the one in the session, else a new one in this process */
static HWND area46(void)
{
    HWND w = FindWindowA(T46_CLASS, NULL);
    if (w) return w;
    rexl_cs_once(&g46_st, &g46_cs);
    EnterCriticalSection(&g46_cs);
    if (!g46_thread) {
        HANDLE ready = CreateEventA(NULL, TRUE, FALSE, NULL);
        g46_thread = CreateThread(NULL, 0, thread46, ready, 0, &g46_tid);
        if (g46_thread && ready) WaitForSingleObject(ready, 10000);
        if (ready) CloseHandle(ready);
    }
    LeaveCriticalSection(&g46_cs);
    return g46_wnd;
}
static LRESULT send46(DWORD msg, const T46_NID *d)
{
    T46_REQ r; COPYDATASTRUCT cd; HWND w; DWORD_PTR res = 0; int tries;
    memset(&r, 0, sizeof r);
    r.magic = T46_MAGIC; r.msg = msg; r.d = *d;
    cd.dwData = T46_MAGIC; cd.cbData = sizeof r; cd.lpData = &r;
    /* an area whose process is ending (after "TaskbarCreated") does not
     * answer; it is gone a moment later and this process makes the next */
    for (tries = 0; tries < 10; tries++) {
        w = area46();
        if (!w) return 0;
        if (SendMessageTimeoutA(w, WM_COPYDATA, (WPARAM)d->hWnd, (LPARAM)&cd, SMTO_ABORTIFHUNG, 5000, &res)) return (LRESULT)res;
        if (w == g46_wnd) return 0;                              /* our own area failed: give up */
        Sleep(200);
    }
    return 0;
}

/* a NOTIFYICONDATAW of any version -> the full one (szTip of version 1 is 64) */
static int norm46(const void *in, T46_NID *d)
{
    DWORD cb = in ? *(const DWORD *)in : 0;
    if (cb < (DWORD)(ULONG_PTR)&((T46_NID *)0)->szTip) return 0;   /* not even the fixed part */
    memset(d, 0, sizeof *d);
    memcpy(d, in, cb > sizeof *d ? sizeof *d : cb);
    if (cb <= T46_V1W) d->szTip[63] = 0;
    d->szTip[127] = 0; d->szInfo[255] = 0; d->szInfoTitle[63] = 0;
    return 1;
}
/* ---- the notification area of Windows 95, 98 and NT 4.0 ---------------------
 * SHELL32 before version 5.0 knows an icon's callback message, picture and tip,
 * nothing else.  An icon added as hidden (NIF_STATE, NIS_HIDDEN) was shown: Task
 * Manager of Windows XP puts its twelve pictures there so, to have them ready,
 * and all twelve stood beside the clock.  REXSHIM keeps the icons of the process
 * and gives the system only those that are to be seen; an icon that is shown
 * later is added then.  A balloon's text and NIM_SETVERSION / NIM_SETFOCUS are
 * what that shell does not have: the last two say so (FALSE). */
typedef struct { HWND w; UINT id, msg; HICON ic; WCHAR tip[64]; DWORD st; } T46_OLD;
static T46_OLD *g46_old; static int g46_nold, g46_cold;
static BOOL give46(DWORD m, const T46_OLD *o, UINT fl)
{
    typedef BOOL (WINAPI *P)(DWORD, LPVOID); P f; T46_NID d; T46_NIDA a;
    if (GetVersion() & 0x80000000UL) {
        f = (P)host46("Shell_NotifyIconA"); if (!f) return FALSE;
        memset(&a, 0, sizeof a); a.cbSize = T46_V1A; a.hWnd = o->w; a.uID = o->id; a.uFlags = fl; a.uCallbackMessage = o->msg; a.hIcon = o->ic;
        if (!WideCharToMultiByte(CP_ACP, 0, o->tip, -1, a.szTip, 64, NULL, NULL)) a.szTip[63] = 0;
        return f(m, &a);
    }
    f = (P)host46("Shell_NotifyIconW"); if (!f) return FALSE;
    memset(&d, 0, sizeof d); d.cbSize = T46_V1W; d.hWnd = o->w; d.uID = o->id; d.uFlags = fl; d.uCallbackMessage = o->msg; d.hIcon = o->ic; wcpy46(d.szTip, o->tip, 64);
    return f(m, &d);
}
static BOOL old46(DWORD m, const T46_NID *d)
{
    T46_OLD *o = NULL, t; int i; BOOL ok = TRUE; UINT fl = d->uFlags & 7; DWORD st;
    if (m > 2) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    rexl_cs_once(&g46_st, &g46_cs);
    EnterCriticalSection(&g46_cs);
    for (i = g46_nold; i-- > 0; ) if (!IsWindow(g46_old[i].w)) { if (g46_old[i].ic) DestroyIcon(g46_old[i].ic); g46_old[i] = g46_old[--g46_nold]; }
    for (i = 0; i < g46_nold; i++) if (g46_old[i].w == d->hWnd && g46_old[i].id == d->uID) { o = g46_old + i; break; }
    if (!o) { memset(&t, 0, sizeof t); t.w = d->hWnd; t.id = d->uID; } else t = *o;
    if (fl & 1) t.msg = d->uCallbackMessage;
    if (fl & 2) t.ic = d->hIcon;
    if (fl & 4) wcpy46(t.tip, d->szTip, 64);
    st = t.st; if (d->uFlags & 8) st = (st & ~d->dwStateMask) | (d->dwState & d->dwStateMask);
    t.st = st;
    if (m == 0 /* NIM_ADD */ && o && (o->st & 1)) ok = FALSE;                    /* there already, unseen */
    else if (m == 0 || (m == 1 && o && (o->st & 1) && !(st & 1))) {
        if (!(st & 1)) ok = give46(0, &t, m == 0 ? fl : (t.msg ? 1U : 0U) | (t.ic ? 2U : 0U) | (t.tip[0] ? 4U : 0U));
        if (ok && !o) {
            if (g46_nold == g46_cold) {
                T46_OLD *n = (T46_OLD *)(g46_old ? HeapReAlloc(GetProcessHeap(), 0, g46_old, (g46_cold + 16) * sizeof *n) : HeapAlloc(GetProcessHeap(), 0, 16 * sizeof *n));
                if (n) { g46_old = n; g46_cold += 16; }
            }
            if (g46_nold < g46_cold) { o = g46_old + g46_nold++; memset(o, 0, sizeof *o); }
            else if (st & 1) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); ok = FALSE; }
        }
    } else if (m == 1 /* NIM_MODIFY */) {
        if (o && !(o->st & 1) && (st & 1)) ok = give46(2, &t, 0);
        else if (!o || !(st & 1)) ok = fl ? give46(1, &t, fl) : o != NULL;
    } else {                                                                     /* NIM_DELETE */
        if (!o || !(o->st & 1)) ok = give46(2, &t, 0);
        if (o) { if (o->ic) DestroyIcon(o->ic); *o = g46_old[--g46_nold]; o = NULL; }
    }
    if (ok && o) {                                                               /* a picture of REXSHIM's own: the program may destroy its icon */
        HICON was = o->ic;
        if (fl & 2) t.ic = d->hIcon ? CopyIcon(d->hIcon) : NULL;
        *o = t;
        if ((fl & 2) && was) DestroyIcon(was);
    }
    LeaveCriticalSection(&g46_cs);
    return ok;
}
static int oldshell46(void)
{
    static int is = -1; DWORD v = GetVersion();
    if (is < 0) is = ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) == 4) && rexl_shell680(GetModuleHandleA("SHELL32.DLL"));
    return is;
}
REXAPI BOOL WINAPI rex_Shell_NotifyIconW(DWORD m, LPVOID data)
{
    typedef BOOL (WINAPI *P)(DWORD, LPVOID);
    P h = (P)host46("Shell_NotifyIconW");
    T46_NID d;
    if (oldshell46() || rexl_stub9x((const void *)h)) { if (!norm46(data, &d)) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; } return old46(m, &d); }
    if (h) return h(m, data);
    if (!data || m > 4 || !norm46(data, &d)) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (!g46_taskbarcreated) g46_taskbarcreated = RegisterWindowMessageA("TaskbarCreated");
    {
        BOOL ok = send46(m, &d) ? TRUE : FALSE;
        char t[64];
        wsprintfA(t, "msg %lu flags 0x%lx icon %08lx id %u", m, (unsigned long)d.uFlags, (unsigned long)(ULONG_PTR)d.hIcon, d.uID);
        if (!ok) rexsh_trace("Shell_NotifyIcon failed", t, d.cbSize, ok);   /* REX_TRACE */
        return ok;
    }
}
REXAPI BOOL WINAPI rex_Shell_NotifyIconA(DWORD m, LPVOID data)
{
    typedef BOOL (WINAPI *P)(DWORD, LPVOID);
    P h = (P)host46("Shell_NotifyIconA");
    const T46_NIDA *a = (const T46_NIDA *)data; T46_NID w; DWORD cb;
    if (h && !oldshell46()) return h(m, data);
    if (!a || m > 4) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    cb = a->cbSize;
    if (cb < (DWORD)(ULONG_PTR)&((T46_NIDA *)0)->szTip) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    memset(&w, 0, sizeof w);
    w.hWnd = a->hWnd; w.uID = a->uID; w.uFlags = a->uFlags; w.uCallbackMessage = a->uCallbackMessage; w.hIcon = a->hIcon;
    MultiByteToWideChar(CP_ACP, 0, a->szTip, cb > T46_V1A ? 128 : 64, w.szTip, cb > T46_V1A ? 128 : 64);
    w.szTip[cb > T46_V1A ? 127 : 63] = 0;
    w.cbSize = T46_V1W;
    if (cb > T46_V1A) {
        w.cbSize = T46_V2W;
        w.dwState = a->dwState; w.dwStateMask = a->dwStateMask;
        MultiByteToWideChar(CP_ACP, 0, a->szInfo, 256, w.szInfo, 256); w.szInfo[255] = 0;
        w.uVersion = a->uVersion;
        MultiByteToWideChar(CP_ACP, 0, a->szInfoTitle, 64, w.szInfoTitle, 64); w.szInfoTitle[63] = 0;
        w.dwInfoFlags = a->dwInfoFlags;
    }
    if (cb > T46_V2A) { w.cbSize = T46_V3W; w.guidItem = a->guidItem; }
    if (cb > T46_V3A) { w.cbSize = sizeof w; w.hBalloonIcon = a->hBalloonIcon; }
    return rex_Shell_NotifyIconW(m, &w);
}
/* NOTIFYICONIDENTIFIER: cbSize, hWnd, uID, guidItem */
REXAPI HRESULT WINAPI rex_Shell_NotifyIconGetRect(const void *ident, RECT *r)
{
    typedef HRESULT (WINAPI *P)(const void *, RECT *);
    P h = (P)host46("Shell_NotifyIconGetRect");
    typedef struct { DWORD cbSize; HWND hWnd; UINT uID; GUID guidItem; } NII;
    const NII *n = (const NII *)ident; T46_NID d; LRESULT pos;
    if (h) return h(ident, r);
    if (!n || !r || n->cbSize < sizeof(NII)) return E_INVALIDARG;
    memset(&d, 0, sizeof d);
    d.cbSize = sizeof d; d.hWnd = n->hWnd; d.uID = n->uID; d.guidItem = n->guidItem;
    { static const GUID z = { 0, 0, 0, { 0, 0, 0, 0, 0, 0, 0, 0 } }; if (memcmp(&n->guidItem, &z, sizeof z)) d.uFlags = 0x20; }
    pos = send46(0x100, &d);
    if (!pos) return E_FAIL;
    r->left = (short)LOWORD(pos); r->top = (short)HIWORD(pos);
    r->right = r->left + T46_CELL; r->bottom = r->top + T46_CELL;
    return S_OK;
}

/* DLL_PROCESS_DETACH (shimmain.c): this process held the area - the other
 * programs are told to add their icons again (one of them takes it over) */
void rexsh_tray_exit(void)
{
    int i, others = 0;
    if (!g46_wnd) return;
    for (i = 0; i < g46_n; i++) {
        DWORD pid = 0;
        GetWindowThreadProcessId(g46_it[i].hwnd, &pid);
        if (pid != GetCurrentProcessId()) others = 1;
    }
    DestroyWindow(g46_wnd);                                      /* fails from another thread: the class goes with the process */
    g46_wnd = NULL;
    if (others) {
        UINT tc = RegisterWindowMessageA("TaskbarCreated");
        PostMessageA(HWND_BROADCAST, tc, 0, 0);
    }
}
