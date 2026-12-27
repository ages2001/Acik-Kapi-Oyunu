/*
 * postest.c - RetroExtender probe: the flags of the functions that move windows
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * POSTEST output-file
 *
 * SetWindowPos, DeferWindowPos, SetWindowPlacement and RedrawWindow with each
 * flag by itself: the answer, the error, whether the window is where it was
 * asked to be, and how many WM_WINDOWPOSCHANGING it got.  Then SetWindowPos
 * with SWP_ASYNCWINDOWPOS on the window of a thread that is busy: how long the
 * caller waits, and where the window is afterwards.
 */
#include <windows.h>
#include <stdio.h>

static FILE *out; static int changing; static HWND other; static volatile LONG busy;

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == 0x0046 /* WM_WINDOWPOSCHANGING */) changing++;
    if (m == WM_USER) { busy = 1; Sleep(2000); busy = 0; return 0; }
    return DefWindowProcA(h, m, w, l);
}
static HWND make(const char *t) { return CreateWindowA("RexPosTest", t, WS_POPUP, 10, 10, 50, 40, NULL, NULL, GetModuleHandleA(NULL), NULL); }
static DWORD WINAPI thread(LPVOID p)
{
    MSG m; (void)p;
    other = make("other");
    while (GetMessageA(&m, NULL, 0, 0)) DispatchMessageA(&m);
    return 0;
}
static void say(const char *f, DWORD flag, BOOL r, DWORD e, HWND h, int x, int cx)
{
    RECT q; GetWindowRect(h, &q);
    fprintf(out, "%-19s %04lx: %s", f, flag, r ? "yes" : "NO");
    if (!r) fprintf(out, " (%lu)", e);
    fprintf(out, ", window %ld+%ld%s, changing %d\n", q.left, q.right - q.left, q.left == x && q.right - q.left == cx ? "" : " - NOT as asked", changing);
}
int main(int argc, char **argv)
{
    WNDCLASSA wc; HWND h; int i; BOOL r; DWORD e, id, t; HDWP d; WINDOWPLACEMENT p; MSG m;
    out = argc > 1 ? fopen(argv[1], "w") : stdout;
    if (!out) return 1;
    ZeroMemory(&wc, sizeof wc); wc.lpfnWndProc = proc; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = "RexPosTest"; RegisterClassA(&wc);
    h = make("one");
    for (i = -1; i < 16; i++) {
        DWORD f = i < 0 ? 0 : 1UL << i;
        if (i >= 0 && i < 8 && i != 5) continue;             /* those say what is not to be done, or show and hide */
        if (i == 11 || i == 12 || i == 15) continue;         /* no such flags */
        changing = 0; SetLastError(0); r = SetWindowPos(h, NULL, 100 + i, 20, 60 + i, 40, SWP_NOZORDER | SWP_NOACTIVATE | f); e = GetLastError();
        say("SetWindowPos", f, r, e, h, 100 + i, 60 + i);
        changing = 0; SetLastError(0); d = BeginDeferWindowPos(1); if (d) d = DeferWindowPos(d, h, NULL, 200 + i, 20, 80 + i, 40, SWP_NOZORDER | SWP_NOACTIVATE | f); e = GetLastError();
        r = d ? EndDeferWindowPos(d) : FALSE;
        say("DeferWindowPos", f, r, e, h, 200 + i, 80 + i);
    }
    for (i = -1; i < 3; i++) {
        DWORD f = i < 0 ? 0 : 1UL << i;
        ZeroMemory(&p, sizeof p); p.length = sizeof p; p.flags = f; p.showCmd = SW_HIDE; p.ptMaxPosition.x = p.ptMaxPosition.y = -1; SetRect(&p.rcNormalPosition, 300 + i, 20, 370 + i, 60);
        changing = 0; SetLastError(0); r = SetWindowPlacement(h, &p); e = GetLastError();
        say("SetWindowPlacement", f, r, e, h, 300 + i, 70);
    }
    for (i = 0; i < 12; i++) { SetLastError(0); r = RedrawWindow(h, NULL, NULL, 1UL << i); e = GetLastError(); fprintf(out, "RedrawWindow        %04lx: %s", 1UL << i, r ? "yes\n" : "NO"); if (!r) fprintf(out, " (%lu)\n", e); }
    CreateThread(NULL, 0, thread, NULL, 0, &id);
    while (!other) Sleep(20);
    Sleep(200); PostMessageA(other, WM_USER, 0, 0); while (!busy) Sleep(10);
    t = GetTickCount(); SetLastError(0); r = SetWindowPos(other, NULL, 401, 20, 90, 40, SWP_NOZORDER | SWP_NOACTIVATE | 0x4000); e = GetLastError(); t = GetTickCount() - t;
    fprintf(out, "SWP_ASYNCWINDOWPOS on a busy thread's window: %s (%lu), %s\n", r ? "yes" : "NO", e, t < 700 ? "the caller goes on at once" : "THE CALLER WAITS");
    r = SetWindowPos(other, NULL, 402, 20, 91, 40, SWP_NOZORDER | SWP_NOACTIVATE | 0x4000);
    for (i = 0; i < 60; i++) { Sleep(100); while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m); }
    say("afterwards", 0x4000, r, 0, other, 402, 91);
    PostThreadMessageA(id, WM_QUIT, 0, 0); DestroyWindow(h);
    if (argc > 1) fclose(out);
    return 0;
}
