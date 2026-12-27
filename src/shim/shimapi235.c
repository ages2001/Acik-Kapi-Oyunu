/*
 * shimapi235.c - RetroExtender shim, batch 235: raw input (Windows XP) made from the messages of older systems
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   user32    RegisterRawInputDevices GetRegisteredRawInputDevices GetRawInputData GetRawInputBuffer
 *             GetRawInputDeviceList GetRawInputDeviceInfoA/W DefRawInputProc ClipCursor GetClipCursor
 *
 * A program (35 of 114 in the corpus are bound to these functions; games read
 * the mouse with them) names a mouse or a keyboard and gets a WM_INPUT for
 * every movement, button and key.  Here a hook looks at the mouse and key
 * messages the program's threads fetch; each becomes a RAWINPUT, posted before
 * the message itself is worked on.  Movements are the way between two
 * positions of the cursor: where the program has hidden or caught the cursor
 * (first-person games) it is taken back to the middle each time it comes near
 * an edge, so the way has no end.  With RIDEV_NOLEGACY the messages themselves
 * are taken out.  With RIDEV_INPUTSINK a thread watches keys and buttons while
 * another program is in front.
 *
 * The devices are one mouse and one keyboard, as the systems before Windows
 * 98 and 2000 know them; other kinds can be registered and never send anything.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
#define WM_INPUT235 0x00FF
#define DEV_MOUSE ((HANDLE)(ULONG_PTR)0x00010041UL)
#define DEV_KEYB  ((HANDLE)(ULONG_PTR)0x00010043UL)
typedef struct { USHORT page, usage; DWORD fl; HWND w; } RID235;                      /* RAWINPUTDEVICE */
typedef struct { DWORD type, size; HANDLE dev; WPARAM wp; } RIH235;                   /* RAWINPUTHEADER */
typedef struct { USHORT fl, pad; union { ULONG both; struct { USHORT fl, data; } b; } u; ULONG raw; LONG x, y; ULONG extra; } RMOUSE235;
typedef struct { USHORT code, fl, res, vk; UINT msg; ULONG extra; } RKEY235;
typedef struct { RIH235 h; union { RMOUSE235 m; RKEY235 k; } d; } RI235;
static BOOL no235(DWORD e) { SetLastError(e); return FALSE; }
static UINT bad235(DWORD e) { SetLastError(e); return (UINT)-1; }
#define U235(P, n) P f = (P)rexl_proc("USER32.DLL", n)

#define MAXREG 16
#define RING 512
static CRITICAL_SECTION g_cs; static LONG g_i;
static RID235 g_reg[MAXREG]; static int g_nreg;
static RI235 g_ring[RING]; static DWORD g_seq;                                        /* HRAWINPUT: 52000000h + number, the last 512 are kept */
static struct { DWORD tid; HHOOK h; } g_hook[32];
static POINT g_last; static int g_havelast; static RECT g_clip; static int g_clipped, g_wide; static HANDLE g_sink; static int g_stop;
static void lock235(void) { rexl_cs_once(&g_i, &g_cs); EnterCriticalSection(&g_cs); }
static void unlock235(void) { LeaveCriticalSection(&g_cs); }
static RID235 *reg235(int usage) { int i; for (i = 0; i < g_nreg; i++) if (g_reg[i].page == 1 && g_reg[i].usage == usage) return &g_reg[i]; return NULL; }

/* one more record, told to the window that wants it (none: the one with the focus) */
static void send235(const RID235 *r, RI235 *in, HWND focus, int sink)
{
    HWND w = r->w ? r->w : focus; DWORD s;
    if (!w || !IsWindow(w)) return;
    in->h.wp = sink ? 1 : 0; in->h.size = sizeof(RIH235) + (in->h.type ? sizeof(RKEY235) : sizeof(RMOUSE235));
    lock235(); s = g_seq++; g_ring[s % RING] = *in; unlock235();
    PostMessageA(w, WM_INPUT235, in->h.wp, (LPARAM)(0x52000000UL + (s & 0xFFFFFFUL)));
}
static RI235 *get235(HANDLE h)                                                        /* (the caller holds the lock) */
{
    DWORD v = (DWORD)(ULONG_PTR)h, s;
    if ((v & 0xFF000000UL) != 0x52000000UL) return NULL;
    s = v & 0xFFFFFFUL; return ((g_seq - s) & 0xFFFFFFUL) == 0 || ((g_seq - s) & 0xFFFFFFUL) > RING ? NULL : &g_ring[s % RING];
}

/* ---- the mouse -------------------------------------------------------------------- */
BOOL WINAPI rex_GetCursorInfo(void *ci);                                              /* shimapi14.c */
static int hidden235(void)                                                            /* the program shows no cursor */
{ typedef struct { DWORD cb, fl; HCURSOR c; POINT p; } CI; CI ci; ci.cb = sizeof ci; return rex_GetCursorInfo(&ci) && !(ci.fl & 1); }
static void middle235(HWND w, POINT p)
{   /* near an edge of the room the cursor has: back to its middle, the way goes on from there */
    RECT r; int mx, my;
    if (g_clipped || g_wide) GetClipCursor(&r); else { if (!hidden235()) return; SetRect(&r, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)); }
    if (!g_wide && !hidden235()) return;                                              /* a cursor one can see stays where the user puts it */
    (void)w; mx = (r.right - r.left) / 8; my = (r.bottom - r.top) / 8;
    if (p.x >= r.left + mx && p.x < r.right - mx && p.y >= r.top + my && p.y < r.bottom - my) return;
    g_last.x = (r.left + r.right) / 2; g_last.y = (r.top + r.bottom) / 2; SetCursorPos(g_last.x, g_last.y);
}
static void mouse235(MSG *m, const RID235 *r)
{
    static const struct { UINT msg; USHORT fl; } B[] = { { WM_LBUTTONDOWN, 1 }, { WM_LBUTTONDBLCLK, 1 }, { WM_LBUTTONUP, 2 }, { WM_RBUTTONDOWN, 4 }, { WM_RBUTTONDBLCLK, 4 }, { WM_RBUTTONUP, 8 }, { WM_MBUTTONDOWN, 0x10 }, { WM_MBUTTONDBLCLK, 0x10 }, { WM_MBUTTONUP, 0x20 } };
    RI235 in; UINT msg = m->message; int i, nc = msg >= WM_NCMOUSEMOVE && msg <= WM_NCMBUTTONDBLCLK; POINT p = m->pt;
    if (nc) msg = msg - WM_NCMOUSEMOVE + WM_MOUSEMOVE;
    memset(&in, 0, sizeof in); in.h.dev = DEV_MOUSE;
    if (g_havelast) { in.d.m.x = p.x - g_last.x; in.d.m.y = p.y - g_last.y; }
    g_last = p; g_havelast = 1;
    for (i = 0; i < (int)(sizeof B / sizeof B[0]); i++) if (B[i].msg == msg) in.d.m.u.b.fl = B[i].fl;
    if (msg == 0x20A) { in.d.m.u.b.fl = 0x400; in.d.m.u.b.data = HIWORD(m->wParam); }                    /* WM_MOUSEWHEEL */
    if (msg == 0x20B || msg == 0x20D) in.d.m.u.b.fl = HIWORD(m->wParam) == 2 ? 0x100 : 0x40;           /* the fourth and the fifth button */
    if (msg == 0x20C) in.d.m.u.b.fl = HIWORD(m->wParam) == 2 ? 0x200 : 0x80;
    in.d.m.extra = (ULONG)GetMessageExtraInfo();
    if (in.d.m.x || in.d.m.y || in.d.m.u.b.fl) send235(r, &in, GetFocus(), 0);
    if (msg == WM_MOUSEMOVE) middle235(m->hwnd, p);
}
/* ---- the keyboard ----------------------------------------------------------------- */
static void key235(MSG *m, const RID235 *r)
{
    RI235 in; DWORD l = (DWORD)m->lParam; UINT scan = (l >> 16) & 0xFF;
    memset(&in, 0, sizeof in); in.h.type = 1; in.h.dev = DEV_KEYB;
    in.d.k.vk = (USHORT)(m->wParam & 0xFF); in.d.k.code = (USHORT)(scan ? scan : MapVirtualKeyA((UINT)m->wParam, 0));
    in.d.k.fl = (USHORT)((l & 0x80000000UL ? 1 : 0) | (l & 0x01000000UL ? 2 : 0)); in.d.k.msg = m->message; in.d.k.extra = (ULONG)GetMessageExtraInfo();
    send235(r, &in, m->hwnd, 0);
}

int rexsh_ll_want(void); int rexsh_ll_message(MSG *m); void rexsh_ll_key(int vk, int down); void rexsh_ll_mouse(UINT msg, POINT p); void rexsh_ll_thread(void);   /* shimapi407.c */
static LRESULT CALLBACK hook235(int code, WPARAM wp, LPARAM lp)
{
    MSG *m = (MSG *)lp; int i; HHOOK mine = NULL; DWORD me = GetCurrentThreadId(); RID235 *r; UINT msg; MSG c;
    lock235(); for (i = 0; i < 32; i++) if (g_hook[i].tid == me) { mine = g_hook[i].h; break; } unlock235();
    if (code == HC_ACTION && m && wp == PM_REMOVE) {                                  /* (looked at and left in the queue: it comes again) */
        msg = m->message; c = *m;
        if ((msg >= WM_MOUSEFIRST && msg <= 0x20D) || (msg >= WM_NCMOUSEMOVE && msg <= WM_NCMBUTTONDBLCLK)) { r = reg235(2); if (r) { mouse235(m, r); if ((r->fl & 0x30) == 0x30 && msg >= WM_MOUSEFIRST) { m->message = WM_NULL; m->wParam = 0; m->lParam = 0; } } }
        else if (msg == WM_KEYDOWN || msg == WM_KEYUP || msg == WM_SYSKEYDOWN || msg == WM_SYSKEYUP) { r = reg235(6); if (r) { key235(m, r); if ((r->fl & 0x30) == 0x30) { m->message = WM_NULL; m->wParam = 0; m->lParam = 0; } } }
        if (rexsh_ll_want() && rexsh_ll_message(&c)) { m->message = WM_NULL; m->wParam = 0; m->lParam = 0; }   /* low-level hooks (shimapi407.c) */
    }
    return CallNextHookEx(mine, code, wp, lp);
}
static void hookin235(DWORD tid)
{
    int i, free1 = -1;
    lock235();
    for (i = 0; i < 32; i++) { if (g_hook[i].tid == tid) break; if (!g_hook[i].tid && free1 < 0) free1 = i; }
    if (i == 32 && free1 >= 0) { g_hook[free1].h = SetWindowsHookExA(WH_GETMESSAGE, hook235, NULL, tid); if (g_hook[free1].h) g_hook[free1].tid = tid; }
    unlock235();
}
static BOOL CALLBACK win235(HWND w, LPARAM l) { DWORD pid = 0, tid = GetWindowThreadProcessId(w, &pid); (void)l; if (pid == GetCurrentProcessId() && IsWindowVisible(w)) hookin235(tid); return TRUE; }
void rexsh_raw_thread(void)                                                           /* DllMain: a thread ends, its hook with it */
{ int i; DWORD me = GetCurrentThreadId(); rexsh_ll_thread(); if (!g_sink) return; lock235(); for (i = 0; i < 32; i++) if (g_hook[i].tid == me) { g_hook[i].tid = 0; g_hook[i].h = NULL; } unlock235(); }

/* Every registration has this thread: ten times a second it looks for windows
 * of threads without a hook; for RIDEV_INPUTSINK it looks fifty times a second
 * at keys and buttons while another program has the user's attention. */
static DWORD WINAPI watch235(LPVOID p)
{
    BYTE down[256]; int k, n = 0, first = 1; POINT last; (void)p;
    memset(down, 0, sizeof down); GetCursorPos(&last);
    while (!g_stop) {
        RID235 *mo, *ke; DWORD pid = 0; HWND fg; int ours, sink, ll = rexsh_ll_want(); RI235 in; POINT c;
        lock235(); mo = reg235(2); ke = reg235(6); sink = ll || (mo && (mo->fl & 0x1100)) || (ke && (ke->fl & 0x1100)); unlock235();
        Sleep(sink ? 20 : 100); if (n++ % (sink ? 10 : 2) == 0) EnumWindows(win235, 0);
        if (!sink) { first = 1; continue; }
        fg = GetForegroundWindow(); if (fg) GetWindowThreadProcessId(fg, &pid); ours = pid == GetCurrentProcessId();
        if ((ll & 1) || (ke && (ke->fl & 0x1100))) for (k = 8; k < 255; k++) {
            int d = (GetAsyncKeyState(k) & 0x8000) != 0; if (d == down[k]) continue;
            down[k] = (BYTE)d; if (first || ours || (k >= 0xA0 && k <= 0xA5)) continue;
            if (ll & 1) rexsh_ll_key(k, d);
            if (!ke || !(ke->fl & 0x1100)) continue;
            memset(&in, 0, sizeof in); in.h.type = 1; in.h.dev = DEV_KEYB; in.d.k.vk = (USHORT)k; in.d.k.code = (USHORT)MapVirtualKeyA((UINT)k, 0); in.d.k.fl = (USHORT)(d ? 0 : 1); in.d.k.msg = d ? WM_KEYDOWN : WM_KEYUP; send235(ke, &in, NULL, 1);
        }
        GetCursorPos(&c);
        if ((ll & 2) || (mo && (mo->fl & 0x1100))) {
            static const struct { BYTE vk; USHORT dn, up; } B[3] = { { VK_LBUTTON, 1, 2 }, { VK_RBUTTON, 4, 8 }, { VK_MBUTTON, 0x10, 0x20 } }; USHORT f = 0;
            for (k = 0; k < 3; k++) { int d = (GetAsyncKeyState(B[k].vk) & 0x8000) != 0; if (d != down[B[k].vk]) { down[B[k].vk] = (BYTE)d; if (!first) f |= d ? B[k].dn : B[k].up; if ((ll & 2) && !first && !ours) rexsh_ll_mouse((k == 0 ? WM_LBUTTONDOWN : k == 1 ? WM_RBUTTONDOWN : WM_MBUTTONDOWN) + (d ? 0 : 1), c); } }
            if ((ll & 2) && !ours && !first && (c.x != last.x || c.y != last.y)) rexsh_ll_mouse(WM_MOUSEMOVE, c);
            if (mo && (mo->fl & 0x1100) && !ours && !first && (f || c.x != last.x || c.y != last.y)) { memset(&in, 0, sizeof in); in.h.dev = DEV_MOUSE; in.d.m.x = c.x - last.x; in.d.m.y = c.y - last.y; in.d.m.u.b.fl = f; send235(mo, &in, NULL, 1); }
        }
        last = c; first = 0;
    }
    return 0;
}

void rexsh_raw_watch(void)                                                            /* low-level hooks want the same hooks and the same thread */
{
    hookin235(GetCurrentThreadId()); EnumWindows(win235, 0);
    lock235(); if (!g_sink) { DWORD id; g_sink = CreateThread(NULL, 0, watch235, NULL, 0, &id); } unlock235();
}
/* ---- the functions ------------------------------------------------------------------ */
REXAPI BOOL WINAPI rex_RegisterRawInputDevices(const RID235 *d, UINT n, UINT cb)
{
    typedef BOOL (WINAPI *P)(const RID235 *, UINT, UINT); U235(P, "RegisterRawInputDevices"); UINT i; int k;
    if (f) return f(d, n, cb);
    if (!d || !n || cb != sizeof *d) return no235(ERROR_INVALID_PARAMETER);
    for (i = 0; i < n; i++) {
        if ((d[i].fl & 1) && d[i].w) return no235(ERROR_INVALID_PARAMETER);           /* RIDEV_REMOVE has no window */
        if ((d[i].fl & 0x1100) && !d[i].w) return no235(ERROR_INVALID_PARAMETER);      /* RIDEV_INPUTSINK needs one */
        if (d[i].w && !IsWindow(d[i].w)) return no235(ERROR_INVALID_WINDOW_HANDLE);
        if (!d[i].page || (!d[i].usage && !(d[i].fl & 0x20))) return no235(ERROR_INVALID_PARAMETER);
    }
    lock235();
    for (i = 0; i < n; i++) {
        for (k = 0; k < g_nreg && !(g_reg[k].page == d[i].page && g_reg[k].usage == d[i].usage); k++) ;
        if (d[i].fl & 1) { if (k < g_nreg) g_reg[k] = g_reg[--g_nreg]; continue; }
        if (k == g_nreg) { if (k == MAXREG) { unlock235(); return no235(ERROR_NOT_ENOUGH_MEMORY); } g_nreg++; }
        g_reg[k] = d[i];
    }
    k = g_nreg; g_havelast = 0;
    unlock235();
    if (k) {
        hookin235(GetCurrentThreadId()); EnumWindows(win235, 0);
        lock235(); if (!g_sink) { DWORD id; g_sink = CreateThread(NULL, 0, watch235, NULL, 0, &id); } unlock235();
    }
    return TRUE;
}
REXAPI UINT WINAPI rex_GetRegisteredRawInputDevices(RID235 *d, PUINT n, UINT cb)
{
    typedef UINT (WINAPI *P)(RID235 *, PUINT, UINT); U235(P, "GetRegisteredRawInputDevices"); UINT k, i;
    if (f) return f(d, n, cb);
    if (cb != sizeof *d || !n || (d && !*n)) return bad235(ERROR_INVALID_PARAMETER);
    lock235(); k = (UINT)g_nreg;
    if (!d || *n < k) { *n = k; unlock235(); if (!d) return 0; return bad235(ERROR_INSUFFICIENT_BUFFER); }
    for (i = 0; i < k; i++) d[i] = g_reg[i];
    unlock235();
    return k;
}
static UINT put235(const RI235 *r, UINT cmd, LPVOID d, PUINT cb)
{
    UINT n = cmd == 0x10000005UL ? sizeof(RIH235) : r->h.size;
    if (!d) { *cb = n; return 0; }
    if (*cb < n) return bad235(ERROR_INSUFFICIENT_BUFFER);
    memcpy(d, r, n); *cb = n; return n;
}
REXAPI UINT WINAPI rex_GetRawInputData(HANDLE h, UINT cmd, LPVOID d, PUINT cb, UINT hdr)
{
    typedef UINT (WINAPI *P)(HANDLE, UINT, LPVOID, PUINT, UINT); U235(P, "GetRawInputData"); RI235 *r, c;
    if (f) return f(h, cmd, d, cb, hdr);
    if (!cb || hdr != sizeof(RIH235) || (cmd != 0x10000003UL && cmd != 0x10000005UL)) return bad235(ERROR_INVALID_PARAMETER);
    lock235(); r = get235(h); if (r) c = *r; unlock235();
    return r ? put235(&c, cmd, d, cb) : bad235(ERROR_INVALID_HANDLE);
}
REXAPI UINT WINAPI rex_GetRawInputBuffer(LPVOID b, PUINT cb, UINT hdr)
{
    typedef UINT (WINAPI *P)(LPVOID, PUINT, UINT); U235(P, "GetRawInputBuffer"); MSG m; UINT n = 0, at = 0; RI235 *r, c;
    if (f) return f(b, cb, hdr);
    if (!cb || hdr != sizeof(RIH235)) return bad235(ERROR_INVALID_PARAMETER);
    if (!b) { *cb = PeekMessageA(&m, NULL, WM_INPUT235, WM_INPUT235, PM_NOREMOVE) ? sizeof(RI235) : 0; return 0; }
    while (PeekMessageA(&m, NULL, WM_INPUT235, WM_INPUT235, PM_NOREMOVE)) {
        lock235(); r = get235((HANDLE)m.lParam); if (r) c = *r; unlock235();
        if (r && at + c.h.size > *cb) { if (!n) { *cb = c.h.size; return bad235(ERROR_INSUFFICIENT_BUFFER); } break; }
        PeekMessageA(&m, NULL, WM_INPUT235, WM_INPUT235, PM_REMOVE); if (!r) continue;
        memcpy((BYTE *)b + at, &c, c.h.size); at += (c.h.size + sizeof(ULONG_PTR) - 1) & ~(UINT)(sizeof(ULONG_PTR) - 1); n++;
    }
    return n;
}
REXAPI UINT WINAPI rex_GetRawInputDeviceList(struct { HANDLE h; DWORD t; } *l, PUINT n, UINT cb)
{
    typedef UINT (WINAPI *P)(LPVOID, PUINT, UINT); U235(P, "GetRawInputDeviceList"); int m = GetSystemMetrics(SM_MOUSEPRESENT) != 0; UINT k = (UINT)(1 + m);
    if (f) return f(l, n, cb);
    if (!n || cb != sizeof *l) return bad235(ERROR_INVALID_PARAMETER);
    if (!l) { *n = k; return 0; }
    if (*n < k) { *n = k; return bad235(ERROR_INSUFFICIENT_BUFFER); }
    if (m) { l->h = DEV_MOUSE; l->t = 0; l++; }
    l->h = DEV_KEYB; l->t = 1;
    return k;
}
static const char *const NAME235[2] = { "\\\\?\\ROOT#MOUSE#0000#{378de44c-56ef-11d1-bc8c-00a0c91405dd}", "\\\\?\\ROOT#KEYBOARD#0000#{884b96c3-56ef-11d1-bc8c-00a0c91405dd}" };
static UINT info235(HANDLE h, UINT cmd, LPVOID d, PUINT cb, int wide)
{
    int key = h == DEV_KEYB, i, L; const char *s = NAME235[key]; DWORD *v = (DWORD *)d;
    if (!cb) return bad235(ERROR_NOACCESS);
    if (h != DEV_KEYB && h != DEV_MOUSE) return bad235(ERROR_INVALID_HANDLE);
    if (cmd == 0x20000005UL) { *cb = 0; return 0; }                                   /* RIDI_PREPARSEDDATA: only of other devices */
    if (cmd == 0x20000007UL) {                                                        /* RIDI_DEVICENAME, counted in characters */
        L = lstrlenA(s) + 1; if (!d) { *cb = (UINT)L; return 0; }
        if (*cb < (UINT)L) { *cb = (UINT)L; return bad235(ERROR_INSUFFICIENT_BUFFER); }
        for (i = 0; i < L; i++) if (wide) ((WCHAR *)d)[i] = (BYTE)s[i]; else ((char *)d)[i] = s[i];
        return (UINT)L;
    }
    if (cmd != 0x2000000BUL) return bad235(ERROR_INVALID_PARAMETER);                  /* RIDI_DEVICEINFO: 32 bytes */
    if (!d) { *cb = 32; return 0; }
    if (*cb < 32) { *cb = 32; return bad235(ERROR_INSUFFICIENT_BUFFER); }
    if (v[0] != 32) return bad235(ERROR_INVALID_PARAMETER);
    memset(v + 1, 0, 28); v[1] = (DWORD)key;
    if (key) { v[2] = (DWORD)GetKeyboardType(0); v[3] = (DWORD)GetKeyboardType(1); v[4] = 1; v[5] = (DWORD)GetKeyboardType(2); v[6] = 3; v[7] = 101; }
    else { v[2] = 2; v[3] = (DWORD)GetSystemMetrics(SM_CMOUSEBUTTONS); }
    *cb = 32; return 32;
}
REXAPI UINT WINAPI rex_GetRawInputDeviceInfoW(HANDLE h, UINT cmd, LPVOID d, PUINT cb) { typedef UINT (WINAPI *P)(HANDLE, UINT, LPVOID, PUINT); U235(P, "GetRawInputDeviceInfoW"); return f ? f(h, cmd, d, cb) : info235(h, cmd, d, cb, 1); }
REXAPI UINT WINAPI rex_GetRawInputDeviceInfoA(HANDLE h, UINT cmd, LPVOID d, PUINT cb) { typedef UINT (WINAPI *P)(HANDLE, UINT, LPVOID, PUINT); U235(P, "GetRawInputDeviceInfoA"); return f ? f(h, cmd, d, cb) : info235(h, cmd, d, cb, 0); }

/* A cursor caught in a room too small to move in (SDL catches it in one single
 * point): with a mouse registered the room is made wide enough for the way of
 * the mouse to show, 200 points; the program is told what it asked for. */
int rexsh_knows_planes(const void *ra);                         /* shimapi261.c: REX's own DLLs count in the screen's points */
int rexsh_view_out(POINT *p); int rexsh_view_rect(RECT *r);       /* shimapi401.c: a point, a room of the full-screen mode REXDX plays, as the screen's */
REXAPI BOOL WINAPI rex_ClipCursor(const RECT *r)
{
    const void *ra = ((void *const *)&r)[-1]; RECT q, vr; int on;
    if (r && !rexsh_knows_planes(ra)) { vr = *r; if (rexsh_view_rect(&vr)) r = &vr; }
    lock235(); on = reg235(2) != NULL; unlock235();
    g_clipped = r != NULL; if (r) g_clip = *r; g_wide = 0;
    if (r && on && !rexl_proc("USER32.DLL", "RegisterRawInputDevices") && (r->right - r->left < 100 || r->bottom - r->top < 100)) {
        int cx = GetSystemMetrics(SM_CXSCREEN), cy = GetSystemMetrics(SM_CYSCREEN); q = *r;
        if (q.right - q.left < 100) { q.left = (r->left + r->right) / 2 - 100; q.right = q.left + 200; if (q.left < 0) OffsetRect(&q, -q.left, 0); if (q.right > cx) OffsetRect(&q, cx - q.right, 0); }
        if (q.bottom - q.top < 100) { q.top = (r->top + r->bottom) / 2 - 100; q.bottom = q.top + 200; if (q.top < 0) OffsetRect(&q, 0, -q.top); if (q.bottom > cy) OffsetRect(&q, 0, cy - q.bottom); }
        g_wide = 1; g_havelast = 0; return ClipCursor(&q);
    }
    return ClipCursor(r);
}
/* a cursor the program puts somewhere is no movement of the mouse */
REXAPI BOOL WINAPI rex_SetCursorPos(int x, int y) { const void *ra = ((void *const *)&x)[-1]; BOOL r; POINT v; v.x = x; v.y = y; if (!rexsh_knows_planes(ra) && rexsh_view_out(&v)) { x = v.x; y = v.y; } r = SetCursorPos(x, y); if (r && g_nreg) { POINT p; if (GetCursorPos(&p)) g_last = p; } return r; }
REXAPI BOOL WINAPI rex_GetClipCursor(LPRECT r) { if (g_wide && r) { *r = g_clip; return TRUE; } return GetClipCursor(r); }
