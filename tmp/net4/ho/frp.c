/* a modal dialog, then a property sheet (wizard): is it in front?  FRP.TXT */
#include <windows.h>
#include <commctrl.h>
#include <prsht.h>
#include <stdio.h>
static FILE *f; static HWND g_ps;
static INT_PTR CALLBACK dp(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_INITDIALOG) { SetTimer(h, 1, 1500, NULL); return TRUE; } if (m == WM_TIMER) { KillTimer(h, 1); EndDialog(h, 1); } return FALSE; }
static VOID CALLBACK tm(HWND h, UINT m, UINT_PTR id, DWORD t) { HWND g = GetForegroundWindow(); char c[60] = ""; if (g) GetClassNameA(g, c, 60); fprintf(f, "timer: in front %p %s, sheet %p: %s\n", g, c, g_ps, g == g_ps ? "is in front" : "IS BEHIND"); fflush(f); KillTimer(NULL, id); PostMessageA(g_ps, WM_COMMAND, IDCANCEL, 0); }
static INT_PTR CALLBACK pp(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_INITDIALOG) { g_ps = GetParent(h); SetTimer(NULL, 0, 2500, tm); return TRUE; } return FALSE; }
int WINAPI WinMain(HINSTANCE i, HINSTANCE p, LPSTR c, int s)
{
    static struct { DLGTEMPLATE t; WORD x[8]; } T, P; PROPSHEETPAGEW pg; PROPSHEETHEADERW ph; INT_PTR r; HWND g; char cn[60];
    f = fopen("D:\\FRP.TXT", "w"); InitCommonControls();
    T.t.style = WS_POPUP | WS_CAPTION | WS_VISIBLE | WS_SYSMENU; T.t.x = 20; T.t.y = 20; T.t.cx = 150; T.t.cy = 60;
    P.t.style = WS_CHILD | WS_CAPTION; P.t.cx = 200; P.t.cy = 100;
    r = DialogBoxIndirectParamA(i, &T.t, NULL, dp, 0); g = GetForegroundWindow(); cn[0] = 0; if (g) GetClassNameA(g, cn, 60); fprintf(f, "dialog %d, then in front: %p %s\n", (int)r, g, cn);
    memset(&pg, 0, sizeof pg); pg.dwSize = sizeof pg; pg.dwFlags = PSP_DLGINDIRECT; pg.hInstance = i; pg.pResource = &P.t; pg.pfnDlgProc = pp;
    memset(&ph, 0, sizeof ph); ph.dwSize = sizeof ph; ph.dwFlags = PSH_WIZARD | PSH_PROPSHEETPAGE; ph.hInstance = i; ph.nPages = 1; ph.ppsp = &pg; ph.pszCaption = L"sheet";
    r = PropertySheetW(&ph); fprintf(f, "sheet ended %d\n", (int)r); fclose(f); return 0;
}
