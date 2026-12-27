/* sh1test.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * Which WM_SIZE / WM_WINDOWPOSCHANGED does a top-level window get when it is
 * created, sized while hidden and shown in each state?  Compare the output of
 * two systems.  Only what NT 3.1 has is imported. */
#include <windows.h>
#include <stdio.h>
static int on;
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (on) switch (m) {
    case WM_SIZE: printf("    WM_SIZE %u %s\n", (unsigned)w, LOWORD(l) && HIWORD(l) ? "sized" : "empty"); break;
    case WM_MOVE: printf("    WM_MOVE\n"); break;
    case WM_SHOWWINDOW: printf("    WM_SHOWWINDOW %u %ld\n", (unsigned)w, (long)l); break;
    case 0x46: if (l) { WINDOWPOS *p = (WINDOWPOS *)l; printf("    CHANGING %04x\n", p->flags); } break;
    case 0x47: if (l) { WINDOWPOS *p = (WINDOWPOS *)l; printf("    CHANGED  %04x%s%s%s\n", p->flags, p->flags & 0x800 ? " noclientsize" : "", p->flags & 0x1000 ? " noclientmove" : "", p->flags & 0x8000 ? " STATE" : ""); } break;
    }
    return DefWindowProcA(h, m, w, l);
}
static void run(HINSTANCE i, DWORD style, int frame, int c1, int c2, int c3)
{
    HWND h; int c[3], k;
    c[0] = c1; c[1] = c2; c[2] = c3;
    printf("== style %08lx frame %d\n  create\n", style, frame);
    on = 1;
    h = CreateWindowA("RexShw", "shw", style, 40, 40, 300, 200, 0, 0, i, 0);
    if (frame) { printf("  SetWindowPos FRAMECHANGED\n"); SetWindowPos(h, 0, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | 0x20); }
    for (k = 0; k < 3; k++) if (c[k] >= 0) { printf("  ShowWindow %d\n", c[k]); ShowWindow(h, c[k]); printf("  = visible %d zoomed %d iconic %d\n", IsWindowVisible(h), IsZoomed(h), IsIconic(h)); }
    on = 0; DestroyWindow(h);
}
int main(void)
{
    WNDCLASSA c; HINSTANCE i = GetModuleHandleA(0);
    ZeroMemory(&c, sizeof c); c.lpfnWndProc = proc; c.hInstance = i; c.lpszClassName = "RexShw"; c.hCursor = LoadCursorA(0, (LPCSTR)IDC_ARROW); c.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    RegisterClassA(&c);
    run(i, WS_OVERLAPPEDWINDOW, 0, SW_SHOW, SW_SHOWMAXIMIZED, SW_RESTORE);
    run(i, WS_OVERLAPPEDWINDOW, 1, SW_SHOWMAXIMIZED, SW_HIDE, SW_SHOW);
    run(i, WS_OVERLAPPEDWINDOW | WS_MAXIMIZE, 0, SW_SHOWMAXIMIZED, SW_HIDE, SW_SHOWMAXIMIZED);
    run(i, WS_OVERLAPPEDWINDOW | WS_MAXIMIZE, 1, SW_SHOWMAXIMIZED, SW_SHOWMAXIMIZED, SW_RESTORE);
    run(i, WS_OVERLAPPEDWINDOW | WS_MAXIMIZE, 1, SW_SHOW, SW_HIDE, SW_SHOWNORMAL);
    run(i, WS_OVERLAPPEDWINDOW | WS_MINIMIZE, 0, SW_SHOWMINIMIZED, SW_RESTORE, SW_HIDE);
    run(i, WS_OVERLAPPEDWINDOW | WS_MINIMIZE, 0, SW_SHOWMINNOACTIVE, SW_HIDE, SW_SHOW);
    run(i, WS_OVERLAPPEDWINDOW, 0, SW_SHOWMINNOACTIVE, SW_SHOWMAXIMIZED, -1);
    run(i, WS_POPUP | WS_CAPTION, 1, SW_SHOW, SW_HIDE, SW_SHOW);
    return 0;
}
