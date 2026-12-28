/* cmdtst.c - command links and split buttons (Windows Vista's kinds of button) in a window, and a task dialog with command links.
 * CMDTST [OUT.TXT]; by the Retro Driver Consortium (initial development: ages2001) */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#pragma pack(push, 1)
typedef struct { int id; PCWSTR t; } BTN;
typedef struct { UINT cb; HWND own; HINSTANCE hi; UINT fl, common; PCWSTR title; HICON ico; PCWSTR inst, text; UINT n; const BTN *b; int def; UINT nr; const BTN *rb; int drb; PCWSTR ver, more, exc, col; HICON fi; PCWSTR foot; PVOID cbf; LONG_PTR cbd; UINT w; } CFG;
#pragma pack(pop)
#define NOTE 0x1609         /* BCM_SETNOTE */
static HWND g_w[5]; static FILE *o; static int g_drop;
static HWND button(HWND p, int id, const char *t, DWORD st, int x, int y, int w, int h)
{
    HWND b = CreateWindowExA(0, "BUTTON", t, WS_CHILD | WS_VISIBLE | WS_TABSTOP | st, x, y, w, h, p, (HMENU)id, GetModuleHandleA(NULL), NULL);
    SendMessageA(b, WM_SETFONT, (WPARAM)GetStockObject(ANSI_VAR_FONT), 0); return b;
}
static void task(HWND w)
{
    typedef HRESULT (WINAPI *TD)(const CFG *, int *, int *, BOOL *); TD td; CFG c; int k = 0; BTN b[2]; HRESULT r;
    td = (TD)GetProcAddress(LoadLibraryA("COMCTL32.DLL"), "TaskDialogIndirect");
    if (!td) { SetWindowTextA(w, "no TaskDialogIndirect"); return; }
    b[0].id = 101; b[0].t = L"Take the first way\nThe note of the first command link"; b[1].id = 102; b[1].t = L"Take the other way\nThe note of the second one";
    memset(&c, 0, sizeof c); c.cb = sizeof c; c.own = w; c.fl = 0x10; c.common = 8; c.title = L"Task dialog"; c.ico = (HICON)(ULONG_PTR)0xFFFD; c.inst = L"Which way?"; c.text = L"Two command links in a task dialog."; c.n = 2; c.b = b;
    r = td(&c, &k, NULL, NULL); if (o) { fprintf(o, "task dialog: %08lX, button %d\n", r, k); fflush(o); }
}
static LRESULT CALLBACK wp(HWND w, UINT m, WPARAM a, LPARAM l)
{
    char s[80];
    if (m == WM_CREATE) {
        g_w[0] = button(w, 1, "Install Now", 0x0E, 12, 12, 420, 64); SendMessageA(g_w[0], NOTE, 0, (LPARAM)L"A command link with a note below its text");
        g_w[1] = button(w, 2, "Customize installation", 0x0F, 12, 84, 420, 64); SendMessageA(g_w[1], NOTE, 0, (LPARAM)L"BS_DEFCOMMANDLINK: the default one");
        g_w[2] = button(w, 3, "Not to be used now", 0x0E, 12, 156, 420, 44); EnableWindow(g_w[2], FALSE);
        g_w[3] = button(w, 4, "Split button", 0x0C, 12, 214, 130, 26); g_w[4] = button(w, 5, "Task dialog...", 0, 156, 214, 130, 26);
        return 0;
    }
    if (m == WM_COMMAND && HIWORD(a) == 0) { wsprintfA(s, "pressed: %d", LOWORD(a)); SetWindowTextA(w, s); if (o) { fprintf(o, "%s\n", s); fflush(o); } if (LOWORD(a) == 5) task(w); return 0; }
    if (m == WM_NOTIFY && ((NMHDR *)l)->code == (UINT)(-1250 + 2)) { g_drop++; SetWindowTextA(w, "drop down"); if (o) { fprintf(o, "drop down\n"); fflush(o); } return 0; }
    if (m == WM_DESTROY) PostQuitMessage(0);
    return DefWindowProcA(w, m, a, l);
}
int main(int ac, char **av)
{
    WNDCLASSA c; MSG m; HWND w;
    if (ac > 1) o = fopen(av[1], "w");
    memset(&c, 0, sizeof c); c.lpfnWndProc = wp; c.hInstance = GetModuleHandleA(NULL); c.hCursor = LoadCursor(NULL, IDC_ARROW); c.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); c.lpszClassName = "cmdtst";
    RegisterClassA(&c); w = CreateWindowA("cmdtst", "Command links", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 90, 60, 460, 290, NULL, NULL, c.hInstance, NULL);
    while (GetMessageA(&m, NULL, 0, 0)) { if (IsDialogMessageA(w, &m)) continue; TranslateMessage(&m); DispatchMessageA(&m); }
    if (o) fclose(o); return 0;
}
