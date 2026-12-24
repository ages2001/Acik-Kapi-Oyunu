/* a modal dialog, then the next window: FRT 1 modeless visible dialog, 2 CreateWindow + ShowWindow, 3 CreateWindow visible; FRT.TXT: is it in front? */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
static FILE *f;
static BOOL CALLBACK dp(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_INITDIALOG) { SetTimer(h, 1, 1500, NULL); return TRUE; } if (m == WM_TIMER) { KillTimer(h, 1); if (l == 0 && !GetWindowLong(h, DWL_USER)) EndDialog(h, 1); } return FALSE; }
static BOOL CALLBACK np(HWND h, UINT m, WPARAM w, LPARAM l) { return m == WM_INITDIALOG; }
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l) { return DefWindowProc(h, m, w, l); }
int WINAPI WinMain(HINSTANCE i, HINSTANCE p, LPSTR c, int s)
{ static struct { DLGTEMPLATE t; WORD x[8]; } T; HWND w = NULL; int k; MSG m; DWORD t0; WNDCLASS wc; f = fopen("D:\\FRT.TXT", "w"); T.t.style = WS_POPUP | WS_CAPTION | WS_VISIBLE | WS_SYSMENU; T.t.x = 20; T.t.y = 20; T.t.cx = 150; T.t.cy = 60;
  memset(&wc, 0, sizeof wc); wc.lpfnWndProc = wp; wc.hInstance = i; wc.lpszClassName = "FRT"; wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); RegisterClass(&wc);
  for (k = 1; k <= 3; k++) { int r = DialogBoxIndirectParam(i, &T.t, NULL, dp, 0); HWND g = GetForegroundWindow(); char cn[40]; cn[0] = 0; if (g) GetClassName(g, cn, 40); fprintf(f, "%d: dialog %d, then in front: %p %s\n", k, r, g, cn);
    for (t0 = GetTickCount(); GetTickCount() - t0 < 1000; ) if (PeekMessage(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessage(&m); g = GetForegroundWindow(); fprintf(f, "   a second later: %p\n", g);
    if (k == 1) w = CreateDialogIndirectParam(i, &T.t, NULL, np, 0); else { w = CreateWindow("FRT", "next", WS_OVERLAPPEDWINDOW | (k == 3 ? WS_VISIBLE : 0), 30, 30, 300, 200, NULL, NULL, i, NULL); if (k == 2) ShowWindow(w, SW_SHOW); }
    for (t0 = GetTickCount(); GetTickCount() - t0 < 1000; ) if (PeekMessage(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessage(&m); g = GetForegroundWindow(); fprintf(f, "   the next window %s\n", g == w ? "is in front" : "IS BEHIND"); fflush(f); DestroyWindow(w); }
  fclose(f); return 0; }
