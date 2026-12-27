/*
 * shimapi225.c - RetroExtender shim, batch 225: a console's colours and popups
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   kernel32  GetConsoleScreenBufferInfoEx SetConsoleScreenBufferInfoEx   (Windows Vista)
 *             GetConsoleInputExeNameA/W SetConsoleInputExeNameA/W         (Windows XP)
 *
 * The sixteen colours are those of HKEY_CURRENT_USER\Console (ColorTable00 -
 * 15, Windows NT 4.0) or the ones every console began with.  They belong to
 * the window, which another process draws: a program that wants other ones is
 * told so, after everything else it asked for has been set.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
#define K225(P, n) P f = (P)rexl_proc("KERNEL32.DLL", n)
static BOOL no225(DWORD e) { SetLastError(e); return FALSE; }

typedef struct { ULONG cb; COORD size, cur; WORD attr; SMALL_RECT win; COORD max; WORD popup; BOOL full; COLORREF col[16]; } CSBIX225;
static struct { HANDLE h; WORD popup; } g_pop225[16]; static int g_npop225;

static DWORD con225(const char *name, DWORD def)
{
    HKEY k; DWORD v = def, n = sizeof v, ty = 0;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Console", 0, KEY_READ, &k)) return def;
    if (RegQueryValueExA(k, name, NULL, &ty, (BYTE *)&v, &n) || ty != REG_DWORD || n != 4) v = def;
    RegCloseKey(k);
    return v;
}
static void colours225(COLORREF *c)
{
    static const COLORREF C[16] = { 0x000000, 0x800000, 0x008000, 0x808000, 0x000080, 0x800080, 0x008080, 0xC0C0C0, 0x808080, 0xFF0000, 0x00FF00, 0xFFFF00, 0x0000FF, 0xFF00FF, 0x00FFFF, 0xFFFFFF };
    char nm[16]; int i;
    for (i = 0; i < 16; i++) { wsprintfA(nm, "ColorTable%02d", i); c[i] = (COLORREF)con225(nm, C[i]) & 0xFFFFFF; }
}
REXAPI BOOL WINAPI rex_GetConsoleScreenBufferInfoEx(HANDLE h, CSBIX225 *x)
{
    typedef BOOL (WINAPI *P)(HANDLE, CSBIX225 *); K225(P, "GetConsoleScreenBufferInfoEx"); CONSOLE_SCREEN_BUFFER_INFO b; int i;
    if (f) return f(h, x);
    if (!x || x->cb != sizeof *x) return no225(ERROR_INVALID_PARAMETER);
    if (!GetConsoleScreenBufferInfo(h, &b)) return FALSE;
    x->size = b.dwSize; x->cur = b.dwCursorPosition; x->attr = b.wAttributes; x->win = b.srWindow; x->max = b.dwMaximumWindowSize; x->full = FALSE;
    x->popup = (WORD)con225("PopupColors", 0xF5);
    for (i = 0; i < g_npop225; i++) if (g_pop225[i].h == h) x->popup = g_pop225[i].popup;
    colours225(x->col);
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetConsoleScreenBufferInfoEx(HANDLE h, CSBIX225 *x)
{
    typedef BOOL (WINAPI *P)(HANDLE, CSBIX225 *); K225(P, "SetConsoleScreenBufferInfoEx"); CONSOLE_SCREEN_BUFFER_INFO b; COLORREF c[16]; SMALL_RECT w; int i;
    if (f) return f(h, x);
    if (!x || x->cb != sizeof *x) return no225(ERROR_INVALID_PARAMETER);
    if (!GetConsoleScreenBufferInfo(h, &b)) return FALSE;
    if (x->size.X <= 0 || x->size.Y <= 0 || x->cur.X < 0 || x->cur.Y < 0 || x->cur.X >= x->size.X || x->cur.Y >= x->size.Y) return no225(ERROR_INVALID_PARAMETER);
    if (x->size.X != b.dwSize.X || x->size.Y != b.dwSize.Y) {
        w = b.srWindow;                                                      /* a window larger than the new buffer goes first */
        if (w.Right - w.Left >= x->size.X) { w.Left = 0; w.Right = (SHORT)(x->size.X - 1); }
        if (w.Bottom - w.Top >= x->size.Y) { w.Top = 0; w.Bottom = (SHORT)(x->size.Y - 1); }
        if (memcmp(&w, &b.srWindow, sizeof w)) SetConsoleWindowInfo(h, TRUE, &w);
        if (!SetConsoleScreenBufferSize(h, x->size)) return FALSE;
    }
    w = x->win;                                                              /* (as wide as the later systems take it: one more than it says) */
    if (w.Right >= x->size.X) w.Right = (SHORT)(x->size.X - 1);
    if (w.Bottom >= x->size.Y) w.Bottom = (SHORT)(x->size.Y - 1);
    if (memcmp(&w, &b.srWindow, sizeof w) && w.Right >= w.Left && w.Bottom >= w.Top) SetConsoleWindowInfo(h, TRUE, &w);
    if (x->attr != b.wAttributes && !SetConsoleTextAttribute(h, x->attr)) return FALSE;
    if ((x->cur.X != b.dwCursorPosition.X || x->cur.Y != b.dwCursorPosition.Y) && !SetConsoleCursorPosition(h, x->cur)) return FALSE;
    for (i = 0; i < g_npop225 && g_pop225[i].h != h; i++) ;
    if (i == g_npop225 && i < 16) g_npop225++; else if (i == 16) i = 0;
    g_pop225[i].h = h; g_pop225[i].popup = x->popup;
    colours225(c);
    return memcmp(c, x->col, sizeof c) ? no225(ERROR_NOT_SUPPORTED) : TRUE;
}
/* the name the console keeps its history of commands under: the program's file until another is given */
static WCHAR g_exe225[80];
REXAPI BOOL WINAPI rex_SetConsoleInputExeNameW(LPCWSTR n)
{
    typedef BOOL (WINAPI *P)(LPCWSTR); K225(P, "SetConsoleInputExeNameW");
    if (f) return f(n);
    if (!n || !*n || lstrlenW(n) >= 79) return no225(ERROR_INVALID_PARAMETER);
    lstrcpyW(g_exe225, n);
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetConsoleInputExeNameA(LPCSTR n)
{
    typedef BOOL (WINAPI *P)(LPCSTR); K225(P, "SetConsoleInputExeNameA"); WCHAR w[80];
    if (f) return f(n);
    if (!n || !*n || !MultiByteToWideChar(CP_ACP, 0, n, -1, w, 79)) return no225(ERROR_INVALID_PARAMETER);
    lstrcpyW(g_exe225, w);
    return TRUE;
}
REXAPI DWORD WINAPI rex_GetConsoleInputExeNameW(DWORD n, LPWSTR out)
{
    typedef DWORD (WINAPI *P)(DWORD, LPWSTR); K225(P, "GetConsoleInputExeNameW"); WCHAR p[MAX_PATH]; const WCHAR *b; int i;
    if (f) return f(n, out);
    if (!g_exe225[0]) {
        i = (int)GetModuleFileNameW(NULL, p, MAX_PATH); p[i < MAX_PATH ? i : MAX_PATH - 1] = 0;
        for (b = p + i; b > p && b[-1] != '\\'; b--) ;
        for (i = 0; b[i] && i < 78; i++) g_exe225[i] = b[i];
        g_exe225[i] = 0;
    }
    if (!out || (DWORD)lstrlenW(g_exe225) >= n) { SetLastError(ERROR_BUFFER_OVERFLOW); return 0; }
    lstrcpyW(out, g_exe225);
    return (DWORD)lstrlenW(out);
}
REXAPI DWORD WINAPI rex_GetConsoleInputExeNameA(DWORD n, LPSTR out)
{
    typedef DWORD (WINAPI *P)(DWORD, LPSTR); K225(P, "GetConsoleInputExeNameA"); WCHAR w[80]; int k;
    if (f) return f(n, out);
    if (!rex_GetConsoleInputExeNameW(80, w)) return 0;
    k = WideCharToMultiByte(CP_ACP, 0, w, -1, NULL, 0, NULL, NULL);
    if (!out || (DWORD)k > n) { SetLastError(ERROR_BUFFER_OVERFLOW); return 0; }
    WideCharToMultiByte(CP_ACP, 0, w, -1, out, k, NULL, NULL);
    return (DWORD)k - 1;
}
