/*
 * shimapi236.c - RetroExtender shim, batch 236: events of windows (WinEvents of Windows 98 / 2000) and the shell's hook messages
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   user32    SetWinEventHook UnhookWinEvent NotifyWinEvent IsWinEventHookInstalled
 *             RegisterShellHookWindow DeregisterShellHookWindow
 *
 * USER32 of the older systems tells nobody about windows.  A thread - there
 * while somebody listens - looks at the desktop's windows ten times a second (less often where a look takes long: a tenth of the time)
 * and tells what has changed since: which one is in front, windows made, gone,
 * shown, hidden, moved, renamed, minimised.  The function of a hook is called
 * in the thread that set it, out of its message loop, as Windows does it
 * without WINEVENT_INCONTEXT; a window that has registered with the shell gets
 * the "SHELLHOOK" message.  What changes inside windows of other programs
 * (the focus, a list's selection) is not told; a program's own NotifyWinEvent
 * reaches its own hooks.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
typedef void (CALLBACK *EVF236)(HANDLE h, DWORD ev, HWND w, LONG obj, LONG child, DWORD tid, DWORD ms);
typedef struct { DWORD lo, hi; EVF236 fn; DWORD pid, tid, fl; DWORD owner; HWND win; DWORD num; } HK236;
typedef struct { HWND w; DWORD tid, pid, name; RECT r; BYTE shown, icon, seen; } WN236;
typedef struct { DWORD ev; HWND w; LONG obj, child; DWORD tid, ms; } EV236;
#define MAXHK 32
#define MAXWN 512
static HK236 g_hk[MAXHK]; static HWND g_sh[16]; static WN236 *g_wn; static int g_nwn; static HWND g_front; static DWORD g_num; static HANDLE g_th;
static CRITICAL_SECTION g_cs; static LONG g_i; static UINT g_shmsg;
#define U236(P, n) P f = (P)rexl_proc("USER32.DLL", n)
#define TELL236 (WM_USER + 0x236)
static void lock236(void) { rexl_cs_once(&g_i, &g_cs); EnterCriticalSection(&g_cs); }
static void unlock236(void) { LeaveCriticalSection(&g_cs); }
static BOOL no236(DWORD e) { SetLastError(e); return FALSE; }

/* the window of a thread with hooks: what it is told it hands to the hook's function */
static LRESULT CALLBACK proc236(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == TELL236) {
        EV236 *e = (EV236 *)l; HK236 k; int i = (int)(w & 0xFF);
        lock236(); k = g_hk[i]; unlock236();
        if (k.fn && k.win == h && (k.num & 0xFFFFFF) == (DWORD)(w >> 8)) k.fn((HANDLE)(ULONG_PTR)(0x57450000UL + (k.num << 5) + (DWORD)i), e->ev, e->w, e->obj, e->child, e->tid, e->ms);
        HeapFree(GetProcessHeap(), 0, e);
        return 0;
    }
    return DefWindowProcA(h, m, w, l);
}
static void tell236(DWORD ev, HWND w, LONG obj, LONG child, DWORD tid, DWORD pid)
{
    int i; EV236 *e;
    lock236();
    for (i = 0; i < MAXHK; i++) {
        HK236 *k = &g_hk[i];
        if (!k->fn || ev < k->lo || ev > k->hi || (k->pid && k->pid != pid) || (k->tid && k->tid != tid)) continue;
        if (((k->fl & 1) && tid == k->owner) || ((k->fl & 2) && pid == GetCurrentProcessId())) continue;                 /* WINEVENT_SKIPOWNTHREAD, SKIPOWNPROCESS */
        e = (EV236 *)HeapAlloc(GetProcessHeap(), 0, sizeof *e); if (!e) break;
        e->ev = ev; e->w = w; e->obj = obj; e->child = child; e->tid = tid; e->ms = GetTickCount();
        if (!PostMessageA(k->win, TELL236, (WPARAM)((k->num << 8) | (DWORD)i), (LPARAM)e)) HeapFree(GetProcessHeap(), 0, e);
    }
    unlock236();
}
static void shell236(UINT what, HWND w)                                               /* windows the task bar would show: shown, without an owner, no tool windows */
{
    int i;
    if (what != 2 && (!IsWindowVisible(w) || GetWindow(w, GW_OWNER) || (GetWindowLongA(w, GWL_EXSTYLE) & 0x80))) return;
    lock236(); for (i = 0; i < 16; i++) if (g_sh[i]) PostMessageA(g_sh[i], g_shmsg, what, (LPARAM)w); unlock236();
}
static int names236(void)                                                             /* does anybody want to hear of changed titles? */
{
    int i, r = 0;
    lock236(); for (i = 0; i < MAXHK && !r; i++) if (g_hk[i].fn && g_hk[i].lo <= 0x800C && g_hk[i].hi >= 0x800C) r = 1; for (i = 0; i < 16 && !r; i++) if (g_sh[i]) r = 1; unlock236();
    return r;
}
static DWORD name236(HWND w)                                                          /* (InternalGetWindowText asks no program; here only windows that answer) */
{
    char t[128]; DWORD h = 0; int i, n; DWORD_PTR r = 0; int nine = (GetVersion() & 0x80000000UL) != 0;
    if (!names236()) return 0xFFFFFFFFUL;
    /* On Windows 9x no buffer may go with a time limit: when the time is over its selector is gone, and the window that
     * answers later writes there (measured on 95: general protection fault in USER.EXE, in the program that was slow) */
    t[0] = 0; if (!SendMessageTimeoutA(w, nine ? WM_NULL : WM_GETTEXT, nine ? 0 : sizeof t, nine ? 0 : (LPARAM)t, SMTO_ABORTIFHUNG | SMTO_BLOCK, 50, (PDWORD_PTR)&r)) return 0xFFFFFFFFUL;
    if (nine) GetWindowTextA(w, t, sizeof t);
    n = lstrlenA(t); for (i = 0; i < n; i++) h = h * 33 + (BYTE)t[i];
    return h & 0x7FFFFFFF;
}
static BOOL CALLBACK look236(HWND w, LPARAM first)
{
    WN236 n, *o = NULL; int i;
    /* (a window whose thread cannot be told - NT 3.5x's own, of another desktop's memory: USER32 meets an access violation of its
     * own there, handled, but every debugger and Dr. Watson showed it instead of a program's real error: asked once only) */
    n.w = w; n.pid = n.tid = 0; for (i = 0; i < g_nwn && !(g_wn[i].w == w && (!g_wn[i].tid || !g_wn[i].pid)); i++) ;
    if (i == g_nwn) n.tid = GetWindowThreadProcessId(w, &n.pid); else n.tid = g_wn[i].tid;                              /* (3.51 tells the thread and fails at the process) */
    n.shown = (BYTE)(IsWindowVisible(w) != 0); n.icon = (BYTE)(IsIconic(w) != 0); n.seen = 1; GetWindowRect(w, &n.r);
    for (i = 0; i < g_nwn; i++) if (g_wn[i].w == w && g_wn[i].tid == n.tid) { o = &g_wn[i]; break; }
    n.name = n.shown || !o ? (n.shown ? name236(w) : 0) : o->name;
    if (!o) {
        if (g_nwn >= MAXWN) return TRUE;
        g_wn[g_nwn++] = n; if (first) return TRUE;
        tell236(0x8000 /* EVENT_OBJECT_CREATE */, w, 0, 0, n.tid, n.pid); if (n.shown) { tell236(0x8002 /* SHOW */, w, 0, 0, n.tid, n.pid); shell236(1 /* HSHELL_WINDOWCREATED */, w); }
        return TRUE;
    }
    if (n.shown != o->shown) { tell236(n.shown ? 0x8002 : 0x8003 /* HIDE */, w, 0, 0, n.tid, n.pid); if (n.shown) shell236(1, w); else shell236(2 /* HSHELL_WINDOWDESTROYED */, w); }
    if (n.icon != o->icon) tell236(n.icon ? 0x16 : 0x17 /* EVENT_SYSTEM_MINIMIZESTART, END */, w, 0, 0, n.tid, n.pid);
    if (n.shown && !EqualRect(&n.r, &o->r)) tell236(0x800B /* LOCATIONCHANGE */, w, 0, 0, n.tid, n.pid);
    if (n.name == 0xFFFFFFFFUL) n.name = o->name;
    else if (n.shown && o->shown && n.name != o->name) { tell236(0x800C /* NAMECHANGE */, w, 0, 0, n.tid, n.pid); shell236(6 /* HSHELL_REDRAW */, w); }
    *o = n;
    return TRUE;
}
static DWORD WINAPI watch236(LPVOID p)
{
    int i, k, first = 1; (void)p;
    for (;;) {
        int some = 0; HWND f; DWORD t = GetTickCount();
        lock236();
        for (i = 0; i < MAXHK; i++) if (g_hk[i].fn) { if (IsWindow(g_hk[i].win)) some = 1; else g_hk[i].fn = NULL; }              /* its thread is gone */
        for (i = 0; i < 16; i++) if (g_sh[i]) { if (IsWindow(g_sh[i])) some = 1; else g_sh[i] = NULL; }
        if (!some) { CloseHandle(g_th); g_th = NULL; g_nwn = 0; unlock236(); return 0; }
        unlock236();                                                                  /* (no lock while the windows are asked: they may be waiting for it) */
        for (i = 0; i < g_nwn; i++) g_wn[i].seen = 0;
        EnumWindows(look236, first);
        for (i = k = 0; i < g_nwn; i++) if (g_wn[i].seen) g_wn[k++] = g_wn[i]; else { WN236 d = g_wn[i]; tell236(0x8001 /* EVENT_OBJECT_DESTROY */, d.w, 0, 0, d.tid, d.pid); if (d.shown) shell236(2, d.w); }
        g_nwn = k; f = GetForegroundWindow();
        if (first) g_front = f;
        else if (f != g_front) { DWORD pid = 0, tid = f ? GetWindowThreadProcessId(f, &pid) : 0; g_front = f; if (f) { tell236(3 /* EVENT_SYSTEM_FOREGROUND */, f, 0, 0, tid, pid); shell236(4 /* HSHELL_WINDOWACTIVATED */, f); } }
        first = 0; t = (GetTickCount() - t) * 10; Sleep(t < 100 ? 100 : t > 1500 ? 1500 : t);      /* (NT 3.51 with 40 windows and other programs at work) */
    }
}
static BOOL start236(void)                                                            /* (the caller holds the lock) */
{
    DWORD id;
    if (g_th) return TRUE;
    if (!g_wn && (g_wn = (WN236 *)HeapAlloc(GetProcessHeap(), 0, MAXWN * sizeof *g_wn)) == NULL) return no236(ERROR_NOT_ENOUGH_MEMORY);
    g_nwn = 0; g_th = CreateThread(NULL, 0, watch236, NULL, 0, &id); if (g_th) { HANDLE d; if (DuplicateHandle(GetCurrentProcess(), g_th, GetCurrentProcess(), &d, 0, FALSE, DUPLICATE_SAME_ACCESS)) CloseHandle(d); }
    return g_th != NULL;
}
REXAPI HANDLE WINAPI rex_SetWinEventHook(DWORD lo, DWORD hi, HMODULE mod, EVF236 fn, DWORD pid, DWORD tid, DWORD fl)
{
    typedef HANDLE (WINAPI *P)(DWORD, DWORD, HMODULE, EVF236, DWORD, DWORD, DWORD); U236(P, "SetWinEventHook"); static LONG reg; WNDCLASSA c; HWND w = NULL; int i; DWORD me = GetCurrentThreadId(), num;
    if (f) return f(lo, hi, mod, fn, pid, tid, fl);
    if (!fn) { SetLastError(1427 /* ERROR_INVALID_FILTER_PROC */); return NULL; }
    if (lo > hi) { SetLastError(1426 /* ERROR_INVALID_HOOK_FILTER */); return NULL; }
    if ((fl & 4) && !mod) { SetLastError(1428 /* ERROR_HOOK_NEEDS_HMOD */); return NULL; }
    if (rexl_add(&reg, 1) == 1) { memset(&c, 0, sizeof c); c.lpfnWndProc = proc236; c.hInstance = GetModuleHandleA(NULL); c.lpszClassName = "RexWinEvents"; RegisterClassA(&c); }
    lock236();
    for (i = 0; i < MAXHK; i++) if (g_hk[i].fn && g_hk[i].owner == me && IsWindow(g_hk[i].win)) w = g_hk[i].win;
    unlock236();
    if (!w) w = CreateWindowExA(0, "RexWinEvents", "", WS_POPUP, 0, 0, 0, 0, NULL, NULL, GetModuleHandleA(NULL), NULL);
    if (!w) return NULL;
    lock236();
    for (i = 0; i < MAXHK && g_hk[i].fn; i++) ;
    if (i == MAXHK || !start236()) { unlock236(); SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    num = ++g_num & 0x3FF; g_hk[i].lo = lo; g_hk[i].hi = hi; g_hk[i].pid = pid; g_hk[i].tid = tid; g_hk[i].fl = fl; g_hk[i].owner = me; g_hk[i].win = w; g_hk[i].num = num; g_hk[i].fn = fn;
    unlock236();
    return (HANDLE)(ULONG_PTR)(0x57450000UL + (num << 5) + (DWORD)i);
}
REXAPI BOOL WINAPI rex_UnhookWinEvent(HANDLE h)
{
    typedef BOOL (WINAPI *P)(HANDLE); U236(P, "UnhookWinEvent"); DWORD v = (DWORD)(ULONG_PTR)h, i = v & 31; HWND w = NULL; int k, last = 1, ok = 0;
    if (f) return f(h);
    lock236();
    if ((v & 0xFFFF8000UL) == 0x57450000UL && g_hk[i].fn && g_hk[i].num == ((v >> 5) & 0x3FF) && g_hk[i].owner == GetCurrentThreadId()) {
        ok = 1; w = g_hk[i].win; g_hk[i].fn = NULL; for (k = 0; k < MAXHK; k++) if (g_hk[k].fn && g_hk[k].win == w) last = 0;
    }
    unlock236();
    if (!ok) return no236(ERROR_INVALID_HANDLE);
    if (last) DestroyWindow(w);
    return TRUE;
}
REXAPI void WINAPI rex_NotifyWinEvent(DWORD ev, HWND w, LONG obj, LONG child)
{
    typedef void (WINAPI *P)(DWORD, HWND, LONG, LONG); U236(P, "NotifyWinEvent"); DWORD pid = 0, tid;
    if (f) { f(ev, w, obj, child); return; }
    if (!g_th) return;
    tid = w ? GetWindowThreadProcessId(w, &pid) : GetCurrentThreadId(); if (!w) pid = GetCurrentProcessId();
    lock236(); tell236(ev, w, obj, child, tid, pid); unlock236();
}
REXAPI BOOL WINAPI rex_IsWinEventHookInstalled(DWORD ev)
{ typedef BOOL (WINAPI *P)(DWORD); U236(P, "IsWinEventHookInstalled"); int i, r = 0; if (f) return f(ev); lock236(); for (i = 0; i < MAXHK; i++) if (g_hk[i].fn && ev >= g_hk[i].lo && ev <= g_hk[i].hi) r = 1; unlock236(); return r; }

REXAPI BOOL WINAPI rex_RegisterShellHookWindow(HWND w)
{
    typedef BOOL (WINAPI *P)(HWND); U236(P, "RegisterShellHookWindow"); int i, r = 0;
    if (f) return f(w);
    if (!IsWindow(w)) return no236(ERROR_INVALID_WINDOW_HANDLE);
    if (!g_shmsg) g_shmsg = RegisterWindowMessageA("SHELLHOOK");
    lock236();
    for (i = 0; i < 16; i++) if (g_sh[i] == w) r = 1;
    for (i = 0; i < 16 && !r; i++) if (!g_sh[i]) { g_sh[i] = w; r = start236(); if (!r) g_sh[i] = NULL; break; }
    unlock236();
    return r;
}
REXAPI BOOL WINAPI rex_DeregisterShellHookWindow(HWND w)
{
    typedef BOOL (WINAPI *P)(HWND); U236(P, "DeregisterShellHookWindow"); int i, r = 0;
    if (f) return f(w);
    lock236(); for (i = 0; i < 16; i++) if (w && g_sh[i] == w) { g_sh[i] = NULL; r = 1; } unlock236();
    return r;
}
