/*
 * ritest.c - RetroExtender guest probe: raw input, events of windows, shell hook messages, facts
 *            about controls and menus, stack kept for an overflow's handler, services, pages
 *            (batches 234, 235 and 236)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *     RITEST.EXE OUT [REXSHIM.DLL]
 */
#include "rxt.h"
#define F(ret, name, args) typedef ret (WINAPI *P##name) args; P##name name = (P##name)t_fn(#name)
#define ERR() SetLastError(0xDEADBEEF)
#define LE() GetLastError()
typedef struct { USHORT page, usage; DWORD fl; HWND w; } RID; typedef struct { DWORD type, size; HANDLE dev; WPARAM wp; USHORT fl, pad, bfl, bdat; ULONG raw; LONG x, y; ULONG ex; } RM; typedef struct { DWORD type, size; HANDLE dev; WPARAM wp; USHORT code, fl, res, vk; UINT msg; ULONG ex; } RK;
typedef UINT (WINAPI *PGRD)(HANDLE, UINT, LPVOID, PUINT, UINT); static PGRD g_grd; static int g_in, g_btn, g_key, g_legm, g_legk, g_bad; static LONG g_dx, g_dy; static char g_keys[64]; static UINT g_shell; static char g_sh[64];
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == 0xFF) {
        BYTE b[64]; UINT n = 0, k; RM *r = (RM *)b; g_in++;
        if (g_grd((HANDLE)l, 0x10000003, NULL, &n, 16) || (n != 40 && n != 32)) g_bad++;
        k = sizeof b; if (g_grd((HANDLE)l, 0x10000003, b, &k, 16) != n) { g_bad++; return 0; }
        if (r->type == 0) { g_dx += r->x; g_dy += r->y; if (r->bfl) g_btn = g_btn * 100 + r->bfl; } else { RK *q = (RK *)b; g_key++; if (lstrlenA(g_keys) < 50) wsprintfA(g_keys + lstrlenA(g_keys), "%x%c", q->code, q->fl & 1 ? '-' : '+'); }
        return 0;
    }
    if (m == WM_MOUSEMOVE) g_legm++;
    if (m == WM_KEYDOWN) g_legk++;
    if (g_shell && m == g_shell && lstrlenA(g_sh) < 50) wsprintfA(g_sh + lstrlenA(g_sh), "%u", (UINT)w);
    return DefWindowProcA(h, m, w, l);
}
static void pump(DWORD ms) { DWORD t = GetTickCount(); MSG m; while (GetTickCount() - t < ms) { while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageA(&m); } Sleep(5); } }
static void zero(void) { g_in = g_btn = g_key = g_legm = g_legk = g_bad = 0; g_dx = g_dy = 0; g_keys[0] = 0; }
static HWND g_w;
static void t_raw(void)
{
    F(BOOL, RegisterRawInputDevices, (const RID *, UINT, UINT)); F(UINT, GetRawInputDeviceList, (LPVOID, PUINT, UINT)); F(UINT, GetRawInputDeviceInfoA, (HANDLE, UINT, LPVOID, PUINT)); F(UINT, GetRawInputData, (HANDLE, UINT, LPVOID, PUINT, UINT));
    F(UINT, GetRawInputBuffer, (LPVOID, PUINT, UINT)); F(UINT, GetRegisteredRawInputDevices, (RID *, PUINT, UINT)); F(BOOL, ClipCursor, (const RECT *)); F(BOOL, GetClipCursor, (LPRECT)); F(BOOL, SetCursorPos, (int, int)); F(int, ShowCursor, (BOOL));
    struct { HANDLE h; DWORD t; } l[4]; UINT n = 0, k; char b[200]; DWORD inf[8]; RID r[2], q[4]; BOOL ok; int i, sp[3], none[3] = { 0, 0, 0 }; RECT c, c2; MSG m;
    if (!RegisterRawInputDevices || !GetRawInputDeviceList) return;
    g_grd = GetRawInputData;
    k = GetRawInputDeviceList(NULL, &n, 8); OK2(!k && n == 2, "how many: %u", n); k = GetRawInputDeviceList(l, &n, 8); OK3(k == 2 && l[0].t == 0 && l[1].t == 1, "a mouse and a keyboard: %u %lu", k, l[1].t);
    n = 0; k = GetRawInputDeviceInfoA(l[0].h, 0x20000007, NULL, &n); OK3(!k && n > 20, "length of the name: %u %u", k, n); n = sizeof b; k = GetRawInputDeviceInfoA(l[0].h, 0x20000007, b, &n); OK3(k == (UINT)lstrlenA(b) + 1 && b[0] == '\\', "its name: %u %s", k, b);
    inf[0] = 32; n = 32; k = GetRawInputDeviceInfoA(l[1].h, 0x2000000b, inf, &n); OK3(k == 32 && inf[1] == 1 && inf[5] == 12, "the keyboard: %u, %lu function keys", k, inf[5]);
    ERR(); k = GetRawInputDeviceInfoA((HANDLE)5, 0x20000007, b, &n); OK2(k == (UINT)-1 && LE() == ERROR_INVALID_HANDLE, "no device: %lu", LE());
    r[0].page = 1; r[0].usage = 2; r[0].fl = 1; r[0].w = g_w; ERR(); ok = RegisterRawInputDevices(r, 1, sizeof(RID)); OK2(!ok && LE() == ERROR_INVALID_PARAMETER, "taken back with a window: %lu", LE());
    r[0].fl = 0x100; r[0].w = NULL; ERR(); ok = RegisterRawInputDevices(r, 1, sizeof(RID)); OK2(!ok && LE() == ERROR_INVALID_PARAMETER, "in the background without one: %lu", LE()); ERR(); ok = RegisterRawInputDevices(r, 1, 5); OK2(!ok && LE() == ERROR_INVALID_PARAMETER, "wrong size: %lu", LE());
    r[0].fl = 0; r[0].w = g_w; r[1].page = 1; r[1].usage = 6; r[1].fl = 0; r[1].w = NULL; ok = RegisterRawInputDevices(r, 2, sizeof(RID)); OK2(ok, "mouse and keyboard: %lu", LE());
    n = 4; k = GetRegisteredRawInputDevices(q, &n, sizeof(RID)); OK3(k == 2 && q[0].usage == 2, "registered: %u, %u", k, q[0].usage);
    SystemParametersInfoA(SPI_GETMOUSE, 0, sp, 0); SystemParametersInfoA(SPI_SETMOUSE, 0, none, 0); SetForegroundWindow(g_w); SetFocus(g_w); SetCursorPos(200, 200); pump(300); zero();
    for (i = 0; i < 10; i++) { mouse_event(MOUSEEVENTF_MOVE, 4, 3, 0, 0); pump(30); } pump(100); OK4(g_in > 0 && g_dx == 40 && g_dy == 30 && !g_bad, "moved by 40, 30: %ld %ld, %d messages", g_dx, g_dy, g_in); OK2(g_legm > 0, "the messages themselves too: %d", g_legm);
    zero(); mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0); mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0); pump(150); OK2(g_btn == 102, "a click: %d", g_btn);
    zero(); keybd_event('A', 0x1E, 0, 0); keybd_event('A', 0x1E, KEYEVENTF_KEYUP, 0); pump(200); OK3(g_key == 2 && !lstrcmpA(g_keys, "1e+1e-"), "a key: %d %s", g_key, g_keys); OK2(g_legk == 1, "as a message too: %d", g_legk);
    zero(); SetCursorPos(100, 100); pump(150); OK2(!g_dx && !g_dy, "put somewhere by the program: %ld", g_dx);
    r[1].fl = 0x30; ok = RegisterRawInputDevices(r + 1, 1, sizeof(RID)); zero(); keybd_event('B', 0x30, 0, 0); keybd_event('B', 0x30, KEYEVENTF_KEYUP, 0); pump(200); OK4(ok && g_key == 2 && !g_legk, "without the old messages: %d %s, %d", g_key, g_keys, g_legk);
    /* caught in one point, as SDL does it: the way goes on for ever */
    SetRect(&c, 320, 240, 321, 241); ShowCursor(FALSE); ok = ClipCursor(&c); GetClipCursor(&c2); OK3(ok && EqualRect(&c, &c2), "caught in a point: %ld %ld", c2.left, c2.right); pump(200); zero();
    for (i = 0; i < 60; i++) { mouse_event(MOUSEEVENTF_MOVE, 20, 0, 0, 0); pump(15); } pump(100); OK2(g_dx > 1000 && g_dx <= 1200, "1200 to the right: %ld", g_dx);
    ClipCursor(NULL); ShowCursor(TRUE);
    if (GetRawInputBuffer) {
        BYTE big[1000]; while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) ; n = 1; k = GetRawInputBuffer(NULL, &n, 16); OK3(!k && !n, "nothing waits: %u %u", k, n);
        for (i = 0; i < 3; i++) { mouse_event(MOUSEEVENTF_MOVE, (DWORD)(i & 1 ? -5 : 5), 0, 0, 0); Sleep(30); while (PeekMessageA(&m, NULL, WM_MOUSEFIRST, WM_MOUSELAST, PM_REMOVE)) ; }
        n = sizeof big; k = GetRawInputBuffer(big, &n, 16); OK3(k >= 1 && k <= 3 && ((RM *)big)->size == 40, "all that wait at once: %u, first %lu bytes", k, ((RM *)big)->size);
    }
    r[0].fl = r[1].fl = 1; r[0].w = r[1].w = NULL; ok = RegisterRawInputDevices(r, 2, sizeof(RID)); zero(); mouse_event(MOUSEEVENTF_MOVE, 9, 0, 0, 0); pump(150); OK3(ok && !g_in, "taken back: %d, %d", ok, g_in); SystemParametersInfoA(SPI_SETMOUSE, 0, sp, 0);
}
static char g_ev[200]; static HWND g_evw;
static void CALLBACK evf(HANDLE h, DWORD ev, HWND w, LONG o, LONG c, DWORD t, DWORD ms) { (void)h; (void)c; (void)t; (void)ms; if (w == g_evw && !o && lstrlenA(g_ev) < 180) wsprintfA(g_ev + lstrlenA(g_ev), "%lx ", ev); }
static void t_ev(void)
{
    F(HANDLE, SetWinEventHook, (DWORD, DWORD, HMODULE, PVOID, DWORD, DWORD, DWORD)); F(BOOL, UnhookWinEvent, (HANDLE)); F(void, NotifyWinEvent, (DWORD, HWND, LONG, LONG)); F(BOOL, RegisterShellHookWindow, (HWND)); F(BOOL, DeregisterShellHookWindow, (HWND)); F(BOOL, IsWinEventHookInstalled, (DWORD));
    HANDLE h; BOOL ok; HWND w;
    if (!SetWinEventHook) return;
    ERR(); h = SetWinEventHook(5, 4, NULL, evf, 0, 0, 0); OK2(!h && LE() == 1426, "from 5 to 4: %lu", LE()); ERR(); h = SetWinEventHook(3, 4, NULL, NULL, 0, 0, 0); OK2(!h && LE() == 1427, "no function: %lu", LE());
    h = SetWinEventHook(3, 0x800C, NULL, evf, 0, 0, 0); OK2(h != NULL, "a hook: %lu", LE()); if (IsWinEventHookInstalled) OK1(IsWinEventHookInstalled(3) && !IsWinEventHookInstalled(0x9000), "is there");
    g_shell = RegisterWindowMessageA("SHELLHOOK"); if (RegisterShellHookWindow) OK2(RegisterShellHookWindow(g_w), "the shell's messages: %lu", LE()); pump(400); g_ev[0] = 0; g_sh[0] = 0;
    w = g_evw = CreateWindowExA(0, "RITESTW", "one", WS_OVERLAPPEDWINDOW, 50, 50, 200, 100, NULL, NULL, GetModuleHandleA(NULL), NULL); pump(300); ShowWindow(w, SW_SHOW); pump(300); SetWindowTextA(w, "two"); pump(300); MoveWindow(w, 60, 60, 200, 100, TRUE); pump(300); NotifyWinEvent(0x800A, w, 0, 0); pump(100); DestroyWindow(w); pump(300);
    OK2(strstr(g_ev, "8000 ") && strstr(g_ev, "8002 ") && strstr(g_ev, "800c ") && strstr(g_ev, "800b ") && strstr(g_ev, "800a ") && strstr(g_ev, "8001 "), "made, shown, renamed, moved, told, gone: %s", g_ev); OK2(strstr(g_ev, " 3 ") != NULL, "in front: %s", g_ev);
    if (RegisterShellHookWindow) { OK2(strchr(g_sh, '1') && strchr(g_sh, '4') && strchr(g_sh, '6') && strchr(g_sh, '2'), "the shell's words for it: %s", g_sh); OK1(DeregisterShellHookWindow(g_w), "no more of them"); }
    ok = UnhookWinEvent(h); OK2(ok, "unhooked: %lu", LE()); ERR(); OK2(!UnhookWinEvent(h) && LE() == ERROR_INVALID_HANDLE, "twice: %lu", LE()); g_shell = 0;
}
static void t_ctl(void)
{
    F(BOOL, GetComboBoxInfo, (HWND, LPVOID)); F(BOOL, GetScrollBarInfo, (HWND, LONG, LPVOID)); F(BOOL, SetMenuDefaultItem, (HMENU, UINT, UINT)); F(UINT, GetMenuDefaultItem, (HMENU, UINT, UINT)); F(BOOL, GetMenuItemInfoW, (HMENU, UINT, BOOL, LPVOID));
    struct { DWORD cb; RECT it, bt; DWORD st; HWND c, e, l; } ci; struct { DWORD cb; RECT r; int line, top, bot, res; DWORD st[6]; } si; HWND c, d, s; BOOL ok; RECT r; HMENU m; UINT x; char cn[32]; DWORD mi[12];
    if (GetComboBoxInfo) {
        c = CreateWindowExA(0, "COMBOBOX", "", WS_CHILD | WS_VISIBLE | CBS_DROPDOWN, 10, 10, 120, 90, g_w, (HMENU)5, GetModuleHandleA(NULL), NULL); d = CreateWindowExA(0, "COMBOBOX", "", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST, 140, 10, 120, 90, g_w, (HMENU)6, GetModuleHandleA(NULL), NULL); SendMessageA(c, CB_ADDSTRING, 0, (LPARAM)"one"); SendMessageA(d, CB_ADDSTRING, 0, (LPARAM)"two");
        memset(&ci, 0, sizeof ci); ERR(); ok = GetComboBoxInfo(c, &ci); OK2(!ok && LE() == ERROR_INVALID_PARAMETER, "no size: %lu", LE()); ci.cb = sizeof ci; ok = GetComboBoxInfo(c, &ci); cn[0] = 0; GetClassNameA(ci.e, cn, 32); OK4(ok && ci.c == c && !lstrcmpiA(cn, "Edit"), "a combo box: %d, %s, %lu", ok, cn, LE());
        cn[0] = 0; GetClassNameA(ci.l, cn, 32); GetClientRect(c, &r); OK4(!lstrcmpiA(cn, "ComboLBox") && ci.bt.right == r.right && ci.bt.left > ci.it.left, "its list: %s, button %ld..%ld", cn, ci.bt.left, ci.bt.right); s = ci.l;
        ok = GetComboBoxInfo(d, &ci); OK4(ok && ci.e == d && ci.l && ci.l != s, "one without an edit field: %d %p %p", ok, ci.e, ci.l); x = (UINT)SendMessageA(ci.l, LB_GETCOUNT, 0, 0); OK2(x == 1, "the list has %u", x); DestroyWindow(c); DestroyWindow(d);
    }
    if (GetScrollBarInfo) {
        SetScrollRange(g_w, SB_VERT, 0, 100, FALSE); SetScrollPos(g_w, SB_VERT, 50, TRUE); memset(&si, 0, sizeof si); si.cb = sizeof si; ok = GetScrollBarInfo(g_w, -5, &si); GetClientRect(g_w, &r); OK4(ok && !si.st[0] && si.r.right - si.r.left == GetSystemMetrics(SM_CXVSCROLL) && si.r.bottom - si.r.top == r.bottom, "a scroll bar: %d, %ld high, state %lx", ok, si.r.bottom - si.r.top, si.st[0]);
        OK3(si.top > si.line && si.bot < r.bottom - si.line && (si.top + si.bot) / 2 > r.bottom / 2 - 4 && (si.top + si.bot) / 2 < r.bottom / 2 + 4, "its thumb in the middle: %d..%d", si.top, si.bot); ok = GetScrollBarInfo(g_w, -6, &si); OK3(ok && (si.st[0] & 0x8000), "none below: %d %lx", ok, si.st[0]); SetScrollRange(g_w, SB_VERT, 0, 0, TRUE);
    }
    if (SetMenuDefaultItem && GetMenuDefaultItem) {
        m = CreatePopupMenu(); AppendMenuA(m, MF_STRING, 11, "a"); AppendMenuA(m, MF_STRING, 12, "b"); x = GetMenuDefaultItem(m, 0, 0); OK2(x == (UINT)-1, "a menu without: %u", x); ok = SetMenuDefaultItem(m, 12, 0); x = GetMenuDefaultItem(m, 0, 0); OK3(ok && x == 12, "with: %d %u", ok, x); x = GetMenuDefaultItem(m, 1, 0); OK2(x == 1, "its place: %u", x);
        InsertMenuA(m, 0, MF_BYPOSITION | MF_STRING, 10, "0"); x = GetMenuDefaultItem(m, 1, 0); OK2(x == 2, "after one more: %u", x); if (GetMenuItemInfoW) { memset(mi, 0, sizeof mi); mi[0] = 44; mi[1] = 1; ok = GetMenuItemInfoW(m, 12, 0, mi); OK3(ok && (mi[3] & 0x1000), "in its state: %d %lx", ok, mi[3]); }
        ERR(); ok = SetMenuDefaultItem(m, 99, 0); OK2(!ok && LE() == 1456, "no such item: %lu", LE()); ok = SetMenuDefaultItem(m, (UINT)-1, 0); x = GetMenuDefaultItem(m, 0, 0); OK3(ok && x == (UINT)-1, "none again: %d %u", ok, x); DestroyMenu(m);
    }
}
static BOOL (WINAPI *g_sg)(PULONG); static volatile int g_used; static DWORD g_low; static BYTE *g_base;
static int deep(int n) { volatile BYTE b[900]; b[0] = (BYTE)n; return n > 100000 ? 0 : deep(n + 1) + b[0]; }
static int flt(EXCEPTION_POINTERS *p) { volatile BYTE big[17000]; int i; if (p->ExceptionRecord->ExceptionCode != 0xC00000FDUL) return EXCEPTION_CONTINUE_SEARCH; for (i = 16999; i >= 0; i -= 500) big[i] = 1; g_low = (DWORD)&big[0]; g_used = 1; return EXCEPTION_EXECUTE_HANDLER; }
static DWORD WINAPI over(LPVOID p) { ULONG n = 20000; int r = 0; MEMORY_BASIC_INFORMATION mi; (void)p; VirtualQuery(&mi, &mi, sizeof mi); g_base = (BYTE *)mi.AllocationBase; if (!g_sg(&n)) return LE(); n = 0; g_sg(&n); if (n != 20480) return 2; _try { r = deep(0); } _except (flt(GetExceptionInformation())) { r = 7777; } return (DWORD)r; }
static void t_stack(void)
{
    F(BOOL, SetThreadStackGuarantee, (PULONG)); HANDLE t; DWORD id, x = 0; ULONG n; BOOL ok; MEMORY_BASIC_INFORMATION mi;
    if (!SetThreadStackGuarantee) return;
    g_sg = SetThreadStackGuarantee; n = 0; ok = g_sg(&n); OK3(ok && !n, "nothing kept yet: %d %lu", ok, n); n = 0xFFFFFF0; ERR(); ok = g_sg(&n); OK3(!ok && LE() == ERROR_INVALID_PARAMETER && !n, "more than there is: %lu, %lu", LE(), n);
    t = CreateThread(NULL, 0, over, NULL, 0, &id); WaitForSingleObject(t, 20000); GetExitCodeThread(t, &x); OK4(x == 7777 && g_used, "17000 bytes in the handler of an overflow: %lu, %d, %lu above the end", x, g_used, g_low - (DWORD)g_base); CloseHandle(t);
    Sleep(200); VirtualQuery(g_base, &mi, sizeof mi); OK2(mi.State == MEM_FREE || mi.AllocationBase != g_base, "the stack is given back: %lx", mi.State);
}
static void t_misc(void)
{
    F(BOOL, QueryServiceStatusEx, (SC_HANDLE, int, LPBYTE, DWORD, LPDWORD)); F(BOOL, QueryWorkingSetEx, (HANDLE, LPVOID, DWORD)); F(BOOL, PathUnExpandEnvStringsA, (LPCSTR, LPSTR, UINT)); F(BOOL, AreFileApisANSI, (void)); F(HANDLE, OpenInputDesktop, (DWORD, BOOL, DWORD)); F(BOOL, GetCursorInfo, (LPVOID)); F(HANDLE, OpenWindowStationW, (LPCWSTR, BOOL, DWORD));
    BOOL ok; DWORD n = 0; char b[300], c[300];
    if (QueryServiceStatusEx) {
        SC_HANDLE m = OpenSCManagerA(NULL, NULL, SC_MANAGER_CONNECT), s = OpenServiceA(m, "EventLog", SERVICE_QUERY_STATUS | SERVICE_QUERY_CONFIG); DWORD st[9]; ERR(); ok = QueryServiceStatusEx(s, 0, NULL, 0, &n); OK3(!ok && LE() == ERROR_INSUFFICIENT_BUFFER && n == 36, "a service's state: %lu, %lu", LE(), n); ok = QueryServiceStatusEx(s, 0, (LPBYTE)st, sizeof st, &n); OK3(ok && st[1] == SERVICE_RUNNING, "runs: %lu, process %lu", st[1], st[7]); CloseServiceHandle(s); CloseServiceHandle(m);
    }
    if (QueryWorkingSetEx) { struct { PVOID v; ULONG_PTR a; } x[2]; static BYTE pg[4096]; pg[0] = 1; x[0].v = pg; x[1].v = (PVOID)0x70000000; ERR(); ok = QueryWorkingSetEx(GetCurrentProcess(), x, sizeof x); if (!ok) x[0].a = x[1].a = 0; OK4(ok ? (x[0].a & 1) && !(x[1].a & 1) : LE() == ERROR_NOT_SUPPORTED, "pages in memory: %lu, %lx %lx", LE(), x[0].a, x[1].a); }
    if (PathUnExpandEnvStringsA) { GetWindowsDirectoryA(b, 260); lstrcatA(b, "\\x.txt"); ok = PathUnExpandEnvStringsA(b, c, sizeof c); OK3(ok && !lstrcmpiA(c, "%SystemRoot%\\x.txt"), "a path with a variable: %d %s", ok, c); }
    if (AreFileApisANSI) OK1(AreFileApisANSI(), "ANSI");
    if (OpenInputDesktop) { HANDLE h = OpenInputDesktop(0, FALSE, 0x02000000UL); OK2(h != NULL, "the user's desktop: %lu", LE()); if (h) CloseDesktop((HDESK)h); }
    if (OpenWindowStationW) { HANDLE h = OpenWindowStationW(L"WinSta0", FALSE, 0x02000000UL); OK2(h != NULL, "the window station: %lu", LE()); }
    if (GetCursorInfo) { DWORD ci[5]; ci[0] = 20; ok = GetCursorInfo(ci); OK3(ok && ci[1] == 1, "the cursor: %d %lx", ok, ci[1]); }
}
int main(int argc, char **argv)
{
    WNDCLASSA c;
    if (t_begin(argc, argv)) return 2;
    memset(&c, 0, sizeof c); c.lpfnWndProc = wp; c.hInstance = GetModuleHandleA(NULL); c.lpszClassName = "RITESTW"; c.hCursor = LoadCursorA(NULL, IDC_ARROW); c.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); RegisterClassA(&c);
    g_w = CreateWindowExA(0, "RITESTW", "RITEST", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 400, 300, NULL, NULL, GetModuleHandleA(NULL), NULL); pump(300);
    t_misc(); t_ctl(); t_stack(); t_ev(); t_raw();
    DestroyWindow(g_w);
    return t_end("RITEST");
}
