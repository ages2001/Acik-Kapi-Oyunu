/*
 * pstest.c - a wizard as MFC makes it: PropertySheet under a CBT hook that
 * takes over the window while it is being created
 * by the Retro Driver Consortium (initial development: ages2001) (RetroExtender)
 *
 *   PSTEST [0|1|2|3 ...]   0: no hook, 1: a hook that only looks, 2: one that
 *   replaces the window procedure as MFC does, 3: as 2, a plain dialog instead
 *   of a sheet.  Each closes by itself after a second.  Results: C:\PS.TXT
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static void out(const char *f, ...) { FILE *o = fopen("C:\\PS.TXT", "a"); va_list a; if (!o) return; va_start(a, f); vfprintf(o, f, a); va_end(a); fputc('\n', o); fclose(o); }
typedef struct { DWORD dwSize, dwFlags; HINSTANCE hInstance; LPCVOID pResource; LPVOID icon; LPCWSTR title; DLGPROC proc; LPARAM lp; LPVOID cb; UINT *ref; LPCWSTR h1, h2; } PSP;
typedef struct { DWORD dwSize, dwFlags; HWND parent; HINSTANCE inst; LPVOID icon; LPCWSTR caption; UINT n, start; LPVOID pages; LPVOID cb; } PSH;
static WORD g_page[64]; static HHOOK g_hook; static int g_mode, g_n; static WNDPROC g_old; static HWND g_top;
static WORD *put(WORD *p, const char *s) { do *p++ = (WORD)(BYTE)*s; while (*s++); return p; }
static void page(void)                                      /* an empty DIALOGEX page, as IrfanView's setup has it */
{
    WORD *p = g_page; DWORD st = 0x40800040;
    *p++ = 1; *p++ = 0xFFFF; *p++ = 0; *p++ = 0; *p++ = 0; *p++ = 0; *p++ = LOWORD(st); *p++ = HIWORD(st); *p++ = 0; *p++ = 0; *p++ = 0; *p++ = 220; *p++ = 120; *p++ = 0; *p++ = 0; *p++ = 0;
    *p++ = 8; *p++ = 400; *p++ = 0; p = put(p, "MS Sans Serif");
}
static INT_PTR CALLBACK pageproc(HWND h, UINT m, WPARAM w, LPARAM l)
{ if (m == WM_INITDIALOG) { out("  page made, class of its parent known"); SetTimer(h, 1, 1000, NULL); return TRUE; } if (m == WM_TIMER) { KillTimer(h, 1); PostMessageA(GetParent(h), WM_COMMAND, IDCANCEL, 0); return TRUE; } return FALSE; }
static INT_PTR CALLBACK dlgproc(HWND h, UINT m, WPARAM w, LPARAM l)
{ if (m == WM_INITDIALOG) { out("  dialog made"); SetTimer(h, 1, 1000, NULL); return TRUE; } if (m == WM_TIMER || (m == WM_COMMAND && LOWORD(w) == IDCANCEL)) { KillTimer(h, 1); EndDialog(h, 7); return TRUE; } return FALSE; }
static LRESULT CALLBACK newproc(HWND h, UINT m, WPARAM w, LPARAM l) { return CallWindowProcW(g_old, h, m, w, l); }
static LRESULT CALLBACK hook(int code, WPARAM w, LPARAM l)
{
    LRESULT r = CallNextHookEx(g_hook, code, w, l);
    if (code == HCBT_CREATEWND) {
        CBT_CREATEWNDW *c = (CBT_CREATEWNDW *)l; char cl[80]; cl[0] = 0;
        if ((ULONG_PTR)c->lpcs->lpszClass >> 16) WideCharToMultiByte(CP_ACP, 0, c->lpcs->lpszClass, -1, cl, sizeof cl, NULL, NULL); else wsprintfA(cl, "#%lu", (DWORD)(ULONG_PTR)c->lpcs->lpszClass);
        if (g_n++ < 14) out("  hook: window %p class %s style %08lx parent %p inst %p, next hook says %ld", (void *)w, cl, c->lpcs->style, (void *)c->lpcs->hwndParent, (void *)c->lpcs->hInstance, (long)r);
        if (g_mode >= 2 && !g_top) { g_top = (HWND)w; g_old = (WNDPROC)SetWindowLongW((HWND)w, GWL_WNDPROC, (LONG)newproc); out("  procedure replaced, the old one %p, error %lu", (void *)g_old, g_old ? 0 : GetLastError()); }
    } else if (g_n < 14 && code != HCBT_SETFOCUS && code != HCBT_ACTIVATE) out("  hook: code %d, next says %ld", code, (long)r);
    return r;
}
int WINAPI WinMain(HINSTANCE hi, HINSTANCE pi, LPSTR cl, int sh)
{
    typedef INT_PTR (WINAPI *PS)(PSH *); typedef BOOL (WINAPI *ICX)(void *); HMODULE cc = LoadLibraryA("COMCTL32.DLL"); PS ps = cc ? (PS)GetProcAddress(cc, "PropertySheetW") : NULL; ICX ic = cc ? (ICX)GetProcAddress(cc, "InitCommonControlsEx") : NULL; DWORD icx[2]; PSP p[2]; PSH h; INT_PTR r;
    icx[0] = 8; icx[1] = 0xFFFF; out("common controls %p, InitCommonControlsEx %d, PropertySheetW %p", (void *)cc, ic ? ic(icx) : -1, (void *)ps);
    page();
    for (; *cl; cl++) {
        if (*cl < '0' || *cl > '3') continue;
        g_mode = *cl - '0'; g_n = 0; g_top = NULL; g_old = NULL; g_hook = NULL; out("%c:", *cl);
        if (g_mode) { g_hook = SetWindowsHookExW(WH_CBT, hook, NULL, GetCurrentThreadId()); out("  hook %p error %lu", (void *)g_hook, g_hook ? 0 : GetLastError()); }
        memset(p, 0, sizeof p); memset(&h, 0, sizeof h);
        p[0].dwSize = p[1].dwSize = 40; p[0].dwFlags = p[1].dwFlags = 1 /* PSP_DLGINDIRECT */; p[0].hInstance = p[1].hInstance = hi; p[0].pResource = p[1].pResource = g_page; p[0].proc = p[1].proc = pageproc;
        h.dwSize = sizeof h; h.dwFlags = 0x8 | 0x20; /* PSH_PROPSHEETPAGE, PSH_WIZARD */ h.inst = hi; h.caption = L"PSTEST"; h.n = 2; h.pages = p;
        SetLastError(0);
        if (g_mode == 3) r = DialogBoxIndirectParamW(hi, (LPCDLGTEMPLATEW)g_page, GetDesktopWindow(), dlgproc, 0);
        else r = ps ? ps(&h) : -99;
        out("  result %ld, error %lu", (long)r, GetLastError());
        if (g_hook) UnhookWindowsHookEx(g_hook);
    }
    out("end");
    return 0;
}
