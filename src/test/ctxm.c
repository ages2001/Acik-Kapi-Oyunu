/* ctxm.c - who sends WM_CONTEXTMENU: the right button, Shift+F10 and the menu key at windows that leave the message to
 * DefWindowProc, a child that hands it to its parent, Windows' own controls (as they are and with a procedure before theirs that
 * passes everything on, or keeps the button to itself), a dialog.  CTXM OUT.TXT; by the Retro Driver Consortium (initial
 * development: ages2001) */
#include <windows.h>
#include <stdio.h>
static FILE *o; static int n, bad, keep; static WPARAM gw; static LPARAM gl; static WNDPROC old;
static LRESULT CALLBACK top(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == 0x7B) { n++; gw = w; gl = l; return 0; } return DefWindowProcA(h, m, w, l); }
static LRESULT CALLBACK pass(HWND h, UINT m, WPARAM w, LPARAM l) { return DefWindowProcA(h, m, w, l); }
static LRESULT CALLBACK sub(HWND h, UINT m, WPARAM w, LPARAM l) { if (keep && m == WM_RBUTTONUP) return 0; return CallWindowProcA(old, h, m, w, l); }
static BOOL CALLBACK dlg(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == 0x7B) { n++; gw = w; gl = l; return TRUE; } return FALSE; }
static void go(HWND h, UINT m, WPARAM w, LPARAM l) { MSG q; n = 0; gw = 0; gl = 0; memset(&q, 0, sizeof q); q.hwnd = h; q.message = m; q.wParam = w; q.lParam = l; DispatchMessageA(&q); }
static void say(const char *what, HWND h, int want, int x, int y)
{
    POINT p; LPARAM l; int no; p.x = x; p.y = y; ClientToScreen(h, &p); l = x < 0 ? (LPARAM)-1 : MAKELONG(p.x, p.y);
    no = n != want || (want && (gw != (WPARAM)h || gl != l)); bad += no;
    fprintf(o, "%-52s %d%s%s%s\n", what, n, n && gw != (WPARAM)h ? ", another window" : "", n && gl != l ? ", another place" : "", no ? "  WRONG" : ""); fflush(o);
}
int main(int ac, char **av)
{
    static const char *const c[3] = { "BUTTON", "STATIC", "LISTBOX" }; WNDCLASSA wc; HWND t, k, b; int i; BYTE s[256], s0[256]; char w[80]; struct { DLGTEMPLATE t; WORD a[8]; } d;
    o = fopen(ac > 1 ? av[1] : "C:\\CTXM.TXT", "w"); if (!o) return 99;
    memset(&wc, 0, sizeof wc); wc.hInstance = GetModuleHandleA(NULL); wc.lpfnWndProc = top; wc.lpszClassName = "CTXTOP"; RegisterClassA(&wc); wc.lpfnWndProc = pass; wc.lpszClassName = "CTXKID"; RegisterClassA(&wc);
    t = CreateWindowA("CTXTOP", "CTXM", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40, 300, 200, NULL, NULL, wc.hInstance, NULL);
    go(t, WM_RBUTTONUP, 0, MAKELONG(15, 27)); say("a window, right button", t, 1, 15, 27);
    k = CreateWindowA("CTXKID", "", WS_CHILD | WS_VISIBLE, 20, 20, 100, 50, t, NULL, wc.hInstance, NULL);
    go(k, WM_RBUTTONUP, 0, MAKELONG(5, 7)); say("its child", k, 1, 5, 7);
    for (i = 0; i < 3; i++) {
        b = CreateWindowA(c[i], "x", WS_CHILD | WS_VISIBLE, 10, 90, 80, 24, t, (HMENU)5, wc.hInstance, NULL);
        go(b, WM_RBUTTONUP, 0, MAKELONG(3, 4)); sprintf(w, "%s", c[i]); say(w, b, 1, 3, 4);
        old = (WNDPROC)SetWindowLongA(b, GWL_WNDPROC, (LONG)sub);
        keep = 0; go(b, WM_RBUTTONUP, 0, MAKELONG(3, 4)); sprintf(w, "%s with a procedure before its own", c[i]); say(w, b, 1, 3, 4);
        keep = 1; go(b, WM_RBUTTONUP, 0, MAKELONG(3, 4)); sprintf(w, "%s, the procedure keeps the button", c[i]); say(w, b, 0, 3, 4);
        DestroyWindow(b);
    }
    go(t, WM_KEYUP, 0x5D, 0xC0000001); say("the menu key", t, 1, -1, -1);
    SetFocus(t); GetKeyboardState(s0); memcpy(s, s0, 256); s[VK_SHIFT] = 0x80; SetKeyboardState(s);
    go(t, WM_SYSKEYDOWN, VK_F10, 0x00440001); say("Shift+F10", t, 1, -1, -1);
    SetKeyboardState(s0); 
    memset(&d, 0, sizeof d); d.t.style = WS_POPUP | WS_CAPTION | WS_VISIBLE; d.t.cx = 80; d.t.cy = 40;
    k = CreateDialogIndirectParamA(wc.hInstance, &d.t, t, (DLGPROC)dlg, 0);
    go(k, WM_RBUTTONUP, 0, MAKELONG(9, 8)); say("a dialog", k, 1, 9, 8);
    fprintf(o, "%d wrong\n", bad); fclose(o); ExitProcess(bad); return bad;
}
