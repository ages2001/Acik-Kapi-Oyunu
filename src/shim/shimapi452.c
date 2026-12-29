/*
 * shimapi452.c - REXSHIM batch 452: the message of the right mouse button on Windows NT 3.x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Since Windows 95 a window that leaves WM_RBUTTONUP to DefWindowProc gets WM_CONTEXTMENU, and one that leaves that to it too
 * hands it to its parent: this is how nearly every program shows the menu of what was clicked on.  Shift+F10 and the menu key
 * send the same with the place -1.  Windows NT 3.x knows nothing of it (src/test/ctxm.c): programs showed no menu at all.
 *
 * Here are the answers of DefWindowProc (shimapi80.c), DefMDIChildProc and DefFrameProc, of a dialog whose procedure says FALSE
 * (shimapi25.c), and of Windows' own controls, whose procedures ask the system's DefWindowProc: these are seen to after the
 * message, in DispatchMessage, IsDialogMessage and CallWindowProc.  An edit field shows Undo, Cut, Copy, Paste, Delete and
 * Select All, as Windows 95's does; the title bar shows the system menu.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#ifndef REXAPI
#define REXAPI
#endif
#define CTX452 0x007B                                                  /* WM_CONTEXTMENU */
int rexsh_sysproc(ULONG_PTR a);                                        /* shimapi80.c */
BOOL WINAPI rex_TrackPopupMenuEx(HMENU m, UINT f, int x, int y, HWND w, const void *t);

static int nt3_452(void) { static int is = -1; if (is < 0) { DWORD v = GetVersion(); is = !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3; } return is; }
/* NT 3.51's DefWindowProc sends it for the right button, not for the keys (src/test/ctxm.c): 1 there.  The system's own controls need nothing
 * from here for the button then, only an edit field its menu.  Asked of a window that is never shown. */
static int g_got452;
static LRESULT CALLBACK ask452(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == CTX452) { g_got452 = 1; return 0; } return DefWindowProcA(h, m, w, l); }
static int button452(void)
{
    static int is = -1;
    if (is < 0) {
        WNDCLASSA c; HWND h; ZeroMemory(&c, sizeof c); c.lpfnWndProc = ask452; c.hInstance = GetModuleHandleA(NULL); c.lpszClassName = "RexAsksForContextMenu"; RegisterClassA(&c);
        g_got452 = 0; h = CreateWindowA(c.lpszClassName, "", WS_POPUP, 0, 0, 1, 1, NULL, NULL, c.hInstance, NULL);
        if (h) { SendMessageA(h, WM_RBUTTONUP, 0, 0); DestroyWindow(h); }
        UnregisterClassA(c.lpszClassName, c.hInstance); is = g_got452;
    }
    return is;
}
/* does this message ask for a menu?  *l: where */
static int asks452(HWND h, UINT m, WPARAM w, LPARAM l, LPARAM *at)
{
    if (m == WM_RBUTTONUP) { POINT p; p.x = (short)LOWORD(l); p.y = (short)HIWORD(l); ClientToScreen(h, &p); *at = MAKELONG(p.x, p.y); return 1; }
    if (m == WM_NCRBUTTONUP && (w == HTCAPTION || w == HTSYSMENU)) { *at = l; return 1; }
    if ((m == WM_KEYUP && w == 0x5D /* VK_APPS */) || (m == WM_SYSKEYDOWN && w == VK_F10 && GetKeyState(VK_SHIFT) < 0)) { *at = -1; return 1; }
    return 0;
}
/* the menu of an edit field */
static void edit452(HWND h, LPARAM at)
{
    enum { M_UNDO = 1, M_CUT, M_COPY, M_PASTE, M_DEL, M_ALL }; HMENU m; DWORD a = 0, b = 0; LONG st = GetWindowLongA(h, GWL_STYLE); int n, id, pw, ro = (st & ES_READONLY) != 0; POINT p;
    if (GetFocus() != h) SetFocus(h);
    SendMessageA(h, EM_GETSEL, (WPARAM)&a, (LPARAM)&b); n = GetWindowTextLengthA(h); pw = SendMessageA(h, EM_GETPASSWORDCHAR, 0, 0) != 0;
    if (!(m = CreatePopupMenu())) return;
#define ON452(c) (MF_STRING | ((c) ? MF_ENABLED : MF_GRAYED))
    AppendMenuA(m, ON452(!ro && SendMessageA(h, EM_CANUNDO, 0, 0)), M_UNDO, "&Undo"); AppendMenuA(m, MF_SEPARATOR, 0, NULL);
    AppendMenuA(m, ON452(!ro && !pw && a != b), M_CUT, "Cu&t"); AppendMenuA(m, ON452(!pw && a != b), M_COPY, "&Copy");
    AppendMenuA(m, ON452(!ro && (IsClipboardFormatAvailable(CF_TEXT) || IsClipboardFormatAvailable(CF_UNICODETEXT))), M_PASTE, "&Paste");
    AppendMenuA(m, ON452(!ro && a != b), M_DEL, "&Delete"); AppendMenuA(m, MF_SEPARATOR, 0, NULL); AppendMenuA(m, ON452(n > 0 && (a > 0 || b < (DWORD)n)), M_ALL, "Select &All");
    if (at == -1) { RECT r; GetClientRect(h, &r); p.x = r.right / 2; p.y = r.bottom / 2; ClientToScreen(h, &p); } else { p.x = (short)LOWORD(at); p.y = (short)HIWORD(at); }
    id = (int)rex_TrackPopupMenuEx(m, 0x0100 /* TPM_RETURNCMD */ | TPM_RIGHTBUTTON, p.x, p.y, h, NULL);
    DestroyMenu(m);
    if (!IsWindow(h)) return;
    switch (id) {
    case M_UNDO: SendMessageA(h, WM_UNDO, 0, 0); break;
    case M_CUT: SendMessageA(h, WM_CUT, 0, 0); break;
    case M_COPY: SendMessageA(h, WM_COPY, 0, 0); break;
    case M_PASTE: SendMessageA(h, WM_PASTE, 0, 0); break;
    case M_DEL: SendMessageA(h, WM_CLEAR, 0, 0); break;
    case M_ALL: SendMessageA(h, EM_SETSEL, 0, -1); break;
    }
}
/* what DefWindowProc does with WM_CONTEXTMENU */
static LRESULT menu452(HWND h, WPARAM w, LPARAM l)
{
    HMENU m; int id;
    if (GetWindowLongA(h, GWL_STYLE) & WS_CHILD) { HWND p = GetParent(h); return p ? SendMessageA(p, CTX452, w, l) : 0; }
    if (l == -1) return 0;
    { LONG k = (LONG)SendMessageA(h, WM_NCHITTEST, 0, l); if ((k != HTCAPTION && k != HTSYSMENU) || !(GetWindowLongA(h, GWL_STYLE) & WS_SYSMENU) || !(m = GetSystemMenu(h, FALSE))) return 0; }
    SendMessageA(h, WM_INITMENU, (WPARAM)m, 0);
    id = (int)rex_TrackPopupMenuEx(m, 0x0100 | TPM_RIGHTBUTTON, (short)LOWORD(l), (short)HIWORD(l), h, NULL);
    if (id && IsWindow(h)) PostMessageA(h, WM_SYSCOMMAND, (WPARAM)id, 0);
    return 0;
}
/* a message in the hands of DefWindowProc; 1: answered here */
int rexsh_ctx_def(HWND h, UINT m, WPARAM w, LPARAM l, LRESULT *r)
{
    LPARAM at;
    if (m != CTX452 && m != WM_RBUTTONUP && m != WM_NCRBUTTONUP && m != WM_KEYUP && m != WM_SYSKEYDOWN) return 0;
    if (!nt3_452() || !h) return 0;
    if (m == CTX452) { *r = menu452(h, w, l); return 1; }
    if (!asks452(h, m, w, l, &at)) return 0;
    SendMessageA(h, CTX452, (WPARAM)h, at); *r = 0;
    return 1;
}

/* Windows' own controls: 1 an edit field, 2 another, 0 none of them; *p: its class's procedures */
static int control452(HWND h, WNDPROC p[2])
{
    static const char *const n[] = { "Edit", "Button", "Static", "ListBox", "ComboBox", "ScrollBar" }; static WNDPROC c[6][2]; static int got; char s[16]; int i;
    if (!GetClassNameA(h, s, sizeof s)) return 0;
    for (i = 0; i < 6 && lstrcmpiA(s, n[i]); i++) ;
    if (i == 6) return 0;
    if (!got) {
        int k; WNDCLASSA a; WNDCLASSW w; WCHAR u[16];
        for (k = 0; k < 6; k++) {
            if (GetClassInfoA(NULL, n[k], &a)) c[k][0] = a.lpfnWndProc;
            MultiByteToWideChar(CP_ACP, 0, n[k], -1, u, 16); if (GetClassInfoW(NULL, u, &w)) c[k][1] = w.lpfnWndProc;
        }
        got = 1;
    }
    p[0] = c[i][0]; p[1] = c[i][1];
    return i ? 2 : 1;
}
/* CallWindowProc gave such a control's own procedure a message (r: its answer) */
void rexsh_ctx_called(WNDPROC to, HWND h, UINT m, WPARAM w, LPARAM l, LRESULT *r)
{
    WNDPROC p[2]; int k; LPARAM at;
    if (m != CTX452 && m != WM_RBUTTONUP && m != WM_KEYUP && m != WM_SYSKEYDOWN) return;
    if (!nt3_452() || !IsWindow(h) || !(k = control452(h, p)) || !to || (to != p[0] && to != p[1])) return;
    if ((m == CTX452 || m == WM_RBUTTONUP) && button452()) { if (k == 1 && m == CTX452) { edit452(h, l); *r = 0; } return; }
    if (m == CTX452) { if (k == 1) { edit452(h, l); *r = 0; } else *r = menu452(h, w, l); }
    else if (asks452(h, m, w, l, &at)) SendMessageA(h, CTX452, (WPARAM)h, at);
}
/* a message went to its window: a control nobody stands before (or REXSHIM alone)? */
static int ours452(ULONG_PTR a)
{
    MEMORY_BASIC_INFORMATION i, j;
    return VirtualQuery((LPCVOID)a, &i, sizeof i) && VirtualQuery((LPCVOID)(ULONG_PTR)ours452, &j, sizeof j) && i.AllocationBase == j.AllocationBase;
}
void rexsh_ctx_sent(const MSG *m)
{
    WNDPROC p[2], c; int k; LPARAM at;
    if (!m || (m->message != CTX452 && m->message != WM_RBUTTONUP && m->message != WM_KEYUP && m->message != WM_SYSKEYDOWN) || !nt3_452() || !m->hwnd || !IsWindow(m->hwnd)) return;
    if (m->message == WM_KEYUP && m->wParam != 0x5D) return;
    if (!(k = control452(m->hwnd, p))) return;
    c = (WNDPROC)(ULONG_PTR)GetWindowLongPtrA(m->hwnd, -4 /* GWLP_WNDPROC */);
    if (c != p[0] && c != p[1]) {
        c = (WNDPROC)(ULONG_PTR)GetWindowLongPtrW(m->hwnd, -4);
        if (c != p[0] && c != p[1] && !ours452((ULONG_PTR)c)) return;
    }
    if (k == 2 && (m->message == CTX452 || m->message == WM_RBUTTONUP) && button452()) return;
    if (m->message == CTX452) at = m->lParam; else if (!asks452(m->hwnd, m->message, m->wParam, m->lParam, &at)) return;
    if (k == 1) edit452(m->hwnd, at); else menu452(m->hwnd, m->message == CTX452 ? m->wParam : (WPARAM)m->hwnd, at);
}

/* the windows of MDI programs */
REXAPI LRESULT WINAPI rex_DefMDIChildProcA(HWND h, UINT m, WPARAM w, LPARAM l) { LRESULT r; return rexsh_ctx_def(h, m, w, l, &r) ? r : DefMDIChildProcA(h, m, w, l); }
REXAPI LRESULT WINAPI rex_DefMDIChildProcW(HWND h, UINT m, WPARAM w, LPARAM l) { LRESULT r; return rexsh_ctx_def(h, m, w, l, &r) ? r : DefMDIChildProcW(h, m, w, l); }
REXAPI LRESULT WINAPI rex_DefFrameProcA(HWND h, HWND c, UINT m, WPARAM w, LPARAM l) { LRESULT r; return rexsh_ctx_def(h, m, w, l, &r) ? r : DefFrameProcA(h, c, m, w, l); }
REXAPI LRESULT WINAPI rex_DefFrameProcW(HWND h, HWND c, UINT m, WPARAM w, LPARAM l) { LRESULT r; return rexsh_ctx_def(h, m, w, l, &r) ? r : DefFrameProcW(h, c, m, w, l); }
