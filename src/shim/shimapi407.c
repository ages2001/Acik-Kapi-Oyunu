/*
 * shimapi407.c - RetroExtender shim, batch 407: low-level keyboard and mouse hooks (Windows NT 4 SP3, 2000)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   user32    SetWindowsHookExA/W UnhookWindowsHookEx CallNextHookEx
 *
 * WH_KEYBOARD_LL and WH_MOUSE_LL show a program every key and every movement
 * before anybody else gets them, and let it take them away.  Windows NT 3.x,
 * 95, 98 and ME refuse both, and a program that reads its keyboard this way
 * (86Box does, games do that keep the Windows key to themselves) hears
 * nothing.
 *
 * Here they are made from the messages the program's own threads fetch (the
 * hook of shimapi235.c calls rexsh_ll_message): what the program's function
 * takes away becomes a WM_NULL.  While another program is in front, keys and
 * buttons are looked at fifty times a second (rexsh_ll_poll); those can be
 * told, not taken away.  The function runs on the thread that set the hook,
 * as on the newer systems; from another thread it is called through a hidden
 * window of that thread and gets 300 ms.
 *
 * Every other hook goes to the system as it comes.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
#ifndef WH_KEYBOARD_LL
#define WH_KEYBOARD_LL 13
#define WH_MOUSE_LL 14
#endif
typedef struct { DWORD vk, scan, fl, time; ULONG_PTR extra; } KB407;                  /* KBDLLHOOKSTRUCT */
typedef struct { POINT pt; DWORD data, fl, time; ULONG_PTR extra; } MS407;            /* MSLLHOOKSTRUCT */
typedef struct { int id; HOOKPROC fn; DWORD tid; HWND w; } LL407;
#define MAXLL 16
static LL407 g_ll[MAXLL];                                                             /* a handle is the address of its line; the last one set comes first */
static CRITICAL_SECTION g_cs; static LONG g_i; static LONG g_n;
static DWORD g_tls = 0xFFFFFFFFUL;                                                    /* line + 1 of the function that runs on this thread */
void rexsh_raw_watch(void);                                                           /* shimapi235.c: hooks and the watching thread */
static void lock407(void) { rexl_cs_once(&g_i, &g_cs); EnterCriticalSection(&g_cs); }
static void unlock407(void) { LeaveCriticalSection(&g_cs); }
static int line407(HHOOK h) { int i; for (i = 0; i < MAXLL; i++) if ((void *)h == (void *)&g_ll[i]) return i; return -1; }

/* the functions of one kind from line `from` downwards; each decides by CallNextHookEx about the next one */
static LRESULT run407(int from, int id, int code, WPARAM wp, LPARAM lp)
{
    int i; LL407 l; LRESULT r; void *was; DWORD_PTR res = 0;
    lock407(); for (i = from; i >= 0 && !(g_ll[i].fn && g_ll[i].id == id); i--) ; if (i >= 0) l = g_ll[i]; unlock407();
    if (i < 0) return 0;
    if (l.tid != GetCurrentThreadId()) {                                              /* told on its own thread */
        struct { int from, id, code; WPARAM wp; LPARAM lp; } a; a.from = i; a.id = id; a.code = code; a.wp = wp; a.lp = lp;
        return l.w && SendMessageTimeoutA(l.w, WM_USER + 407, (WPARAM)0x407, (LPARAM)&a, SMTO_ABORTIFHUNG, 300, (void *)&res) ? (LRESULT)res : 0;
    }
    was = TlsGetValue(g_tls); TlsSetValue(g_tls, (LPVOID)(ULONG_PTR)(i + 1)); r = l.fn(code, wp, lp); TlsSetValue(g_tls, was);
    return r;
}
static LRESULT CALLBACK wnd407(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    if (m == WM_USER + 407 && wp == 0x407 && lp) { struct { int from, id, code; WPARAM wp; LPARAM lp; } *a = (void *)lp; return run407(a->from, a->id, a->code, a->wp, a->lp); }
    return DefWindowProcA(w, m, wp, lp);
}

/* ---- one key, one event of the mouse ------------------------------------------------- */
static DWORD side407(DWORD vk, UINT scan, int ext)                                    /* left or right */
{
    if (vk == VK_SHIFT) return scan == 0x36 ? 0xA1 : 0xA0;
    if (vk == VK_CONTROL) return ext ? 0xA3 : 0xA2;
    if (vk == VK_MENU) return ext ? 0xA5 : 0xA4;
    return vk;
}
int rexsh_ll_want(void) { int i, r = 0; if (!g_n) return 0; for (i = 0; i < MAXLL; i++) if (g_ll[i].fn) r |= g_ll[i].id == WH_KEYBOARD_LL ? 1 : 2; return r; }
/* a message a thread of the program has just taken out of its queue: nonzero = the program's function keeps it */
int rexsh_ll_message(MSG *m)
{
    UINT msg = m->message; DWORD l = (DWORD)m->lParam; KB407 k; MS407 s;
    if (!g_n) return 0;
    if (msg == WM_KEYDOWN || msg == WM_KEYUP || msg == WM_SYSKEYDOWN || msg == WM_SYSKEYUP) {
        int ext = (l & 0x01000000UL) != 0; k.scan = (l >> 16) & 0xFF; k.vk = side407((DWORD)(m->wParam & 0xFF), k.scan, ext);
        k.fl = (ext ? 1 : 0) | (l & 0x20000000UL ? 0x20 : 0) | (l & 0x80000000UL ? 0x80 : 0); k.time = m->time; k.extra = (ULONG_PTR)GetMessageExtraInfo();
        return run407(MAXLL - 1, WH_KEYBOARD_LL, HC_ACTION, msg, (LPARAM)&k) != 0;
    }
    if (msg >= WM_NCMOUSEMOVE && msg <= WM_NCMBUTTONDBLCLK) msg = msg - WM_NCMOUSEMOVE + WM_MOUSEMOVE;
    if (msg >= WM_MOUSEFIRST && msg <= 0x20D) {
        if (msg == WM_LBUTTONDBLCLK || msg == WM_RBUTTONDBLCLK || msg == WM_MBUTTONDBLCLK || msg == 0x20D) msg -= 2;       /* the low-level hook knows no double click */
        s.pt = m->pt; s.data = msg >= 0x20A ? (DWORD)m->wParam & 0xFFFF0000UL : 0; s.fl = 0; s.time = m->time; s.extra = (ULONG_PTR)GetMessageExtraInfo();
        return run407(MAXLL - 1, WH_MOUSE_LL, HC_ACTION, msg, (LPARAM)&s) != 0;
    }
    return 0;
}
/* seen while another program is in front: it goes there whatever the function says */
void rexsh_ll_key(int vk, int down)
{
    KB407 k; UINT msg; int alt = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
    k.scan = MapVirtualKeyA((UINT)vk, 0); k.vk = side407((DWORD)vk, k.scan, 0); k.fl = (down ? 0 : 0x80) | (alt ? 0x20 : 0); k.time = GetTickCount(); k.extra = 0;
    msg = alt && !(GetAsyncKeyState(VK_CONTROL) & 0x8000) ? (down ? WM_SYSKEYDOWN : WM_SYSKEYUP) : (down ? WM_KEYDOWN : WM_KEYUP);
    run407(MAXLL - 1, WH_KEYBOARD_LL, HC_ACTION, msg, (LPARAM)&k);
}
void rexsh_ll_mouse(UINT msg, POINT p) { MS407 s; memset(&s, 0, sizeof s); s.pt = p; s.time = GetTickCount(); run407(MAXLL - 1, WH_MOUSE_LL, HC_ACTION, msg, (LPARAM)&s); }
void rexsh_ll_thread(void)                                                            /* DllMain: a thread ends, its hooks with it */
{ int i; DWORD me = GetCurrentThreadId(); if (!g_n) return; lock407(); for (i = 0; i < MAXLL; i++) if (g_ll[i].fn && g_ll[i].tid == me) { memset(&g_ll[i], 0, sizeof g_ll[i]); g_n--; } unlock407(); }

/* ---- the functions --------------------------------------------------------------------- */
static HHOOK set407(int id, HOOKPROC fn, HINSTANCE mod, DWORD tid, int wide)
{
    HHOOK h; int i; HWND w; WNDCLASSA c;
    h = wide ? SetWindowsHookExW(id, fn, mod, tid) : SetWindowsHookExA(id, fn, mod, tid);
    if (h || (id != WH_KEYBOARD_LL && id != WH_MOUSE_LL)) return h;                   /* (Windows NT 4 with SP3 has them) */
    if (!fn) { SetLastError(1427 /* ERROR_INVALID_FILTER_PROC */); return NULL; }
    if (tid) { SetLastError(1429 /* ERROR_GLOBAL_ONLY_HOOK */); return NULL; }
    lock407(); if (g_tls == 0xFFFFFFFFUL) g_tls = TlsAlloc(); unlock407();
    if (g_tls == 0xFFFFFFFFUL) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    memset(&c, 0, sizeof c); c.lpfnWndProc = wnd407; c.hInstance = GetModuleHandleA(NULL); c.lpszClassName = "RexLowLevelHook"; RegisterClassA(&c);
    w = CreateWindowExA(0, "RexLowLevelHook", "", WS_POPUP, 0, 0, 0, 0, NULL, NULL, c.hInstance, NULL);
    lock407();
    for (i = MAXLL - 1; i >= 0 && !g_ll[i].fn; i--) ;
    if (++i == MAXLL) { for (i = 0; i < MAXLL && g_ll[i].fn; i++) ; }                 /* (the place after the newest; none: any free one) */
    if (i < MAXLL) { g_ll[i].id = id; g_ll[i].fn = fn; g_ll[i].tid = GetCurrentThreadId(); g_ll[i].w = w; g_n++; }
    unlock407();
    if (i == MAXLL) { if (w) DestroyWindow(w); SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    rexsh_trace(id == WH_KEYBOARD_LL ? "low-level keyboard hook made from messages" : "low-level mouse hook made from messages", NULL, (DWORD)(ULONG_PTR)fn, 0);
    rexsh_raw_watch(); SetLastError(0);
    return (HHOOK)&g_ll[i];
}
REXAPI HHOOK WINAPI rex_SetWindowsHookExA(int id, HOOKPROC fn, HINSTANCE mod, DWORD tid) { return set407(id, fn, mod, tid, 0); }
REXAPI HHOOK WINAPI rex_SetWindowsHookExW(int id, HOOKPROC fn, HINSTANCE mod, DWORD tid) { return set407(id, fn, mod, tid, 1); }
REXAPI BOOL WINAPI rex_UnhookWindowsHookEx(HHOOK h)
{
    int i = line407(h); HWND w = NULL; DWORD tid;
    if (i < 0) return UnhookWindowsHookEx(h);
    lock407(); if (!g_ll[i].fn) { unlock407(); SetLastError(1404 /* ERROR_INVALID_HOOK_HANDLE */); return FALSE; }
    w = g_ll[i].w; tid = g_ll[i].tid; memset(&g_ll[i], 0, sizeof g_ll[i]); g_n--; unlock407();
    if (w) { if (tid == GetCurrentThreadId()) DestroyWindow(w); else PostMessageA(w, WM_CLOSE, 0, 0); }
    return TRUE;
}
REXAPI LRESULT WINAPI rex_CallNextHookEx(HHOOK h, int code, WPARAM wp, LPARAM lp)
{
    int i;
    if (g_n || line407(h) >= 0) {
        i = g_tls == 0xFFFFFFFFUL ? 0 : (int)(ULONG_PTR)TlsGetValue(g_tls);           /* inside a low-level function: the one set before it */
        if (i > 0) return g_ll[i - 1].fn ? run407(i - 2, g_ll[i - 1].id, code, wp, lp) : 0;
        if (line407(h) >= 0) return 0;
    }
    return CallNextHookEx(h, code, wp, lp);
}
