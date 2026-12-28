/*
 * nccre.c - what a parent sees of a child during the child's WM_NCCREATE
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * A splitter window of the Microsoft Foundation Classes takes the client edge
 * off its parent in its own WM_NCCREATE.  The parent then gets WM_SIZE and
 * lays out its children - is the new child among them already?
 * NCCRE > FILE : every message of both windows from there on, in order.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
static HWND par, kid; static int deep;
static void say(const char *who, UINT m, WPARAM w, LPARAM l) { printf("%*s%s msg %04X w %lX l %lX\n", deep * 2, "", who, m, (DWORD)w, (DWORD)l); }
static LRESULT CALLBACK cp(HWND h, UINT m, WPARAM w, LPARAM l)
{
    LRESULT r; say("child ", m, w, l); deep++;
    if (m == WM_NCCREATE || m == WM_CREATE) {
        RECT a, b; POINT o; o.x = o.y = 0; GetWindowRect(h, &a); GetClientRect(h, &b); ClientToScreen(h, &o);
        printf("%*swindow %ld,%ld,%ld,%ld client %ld,%ld at %ld,%ld\n", deep * 2, "", a.left, a.top, a.right, a.bottom, b.right, b.bottom, o.x, o.y);
    }
    if (m == WM_NCCREATE) {
        DWORD x; kid = h;
        printf("%*schild %lX parent's first child %lX IsChild %d GetParent %lX\n", deep * 2, "", (DWORD)h, (DWORD)GetWindow(par, GW_CHILD), IsChild(par, h), (DWORD)GetParent(h));
        x = GetWindowLong(par, GWL_EXSTYLE); SetWindowLong(par, GWL_EXSTYLE, x & ~0x200UL);
        printf("%*sparent's extended style %lX -> %lX\n", deep * 2, "", x, GetWindowLong(par, GWL_EXSTYLE));
        SetWindowPos(par, NULL, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    }
    r = DefWindowProc(h, m, w, l); deep--;
    return r;
}
static LRESULT CALLBACK pp(HWND h, UINT m, WPARAM w, LPARAM l)
{
    LRESULT r; HWND c; int n = 0; RECT rc;
    say("parent", m, w, l); deep++;
    if (m == WM_CREATE) {
        par = h; GetClientRect(h, &rc); printf("%*sclient %ld x %ld\n", deep * 2, "", rc.right, rc.bottom);
        CreateWindow("NCC", "", WS_CHILD | WS_VISIBLE, 0, 0, 0, 0, h, (HMENU)5, NULL, NULL);
        printf("%*safter it: first child %lX\n", deep * 2, "", (DWORD)GetWindow(h, GW_CHILD));
    }
    if (m == WM_SIZE) {
        for (c = GetTopWindow(h); c && n < 9; c = GetNextWindow(c, GW_HWNDNEXT)) { n++; if (c == kid) { printf("%*sthe child is moved\n", deep * 2, ""); MoveWindow(c, 0, 0, 100, 100, TRUE); } }
        printf("%*schildren found %d, dialog item 5: %lX\n", deep * 2, "", n, (DWORD)GetDlgItem(h, 5));
    }
    r = DefWindowProc(h, m, w, l); deep--;
    return r;
}
int main(void)
{
    WNDCLASS wc; HWND h; DWORD v = GetVersion();
    memset(&wc, 0, sizeof wc); wc.lpszClassName = "NCC"; wc.lpfnWndProc = cp; RegisterClass(&wc);
    wc.lpszClassName = "NCP"; wc.lpfnWndProc = pp; RegisterClass(&wc);
    printf("Windows %lu.%lu\n", v & 255, (v >> 8) & 255);
    h = CreateWindowEx(0x200, "NCP", "NCCRE", WS_OVERLAPPEDWINDOW, 0, 0, 300, 200, NULL, NULL, NULL, NULL);
    DestroyWindow(h);
    return 0;
}
