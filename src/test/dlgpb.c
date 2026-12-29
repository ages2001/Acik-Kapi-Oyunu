/*
 * dlgpb.c - a progress bar in a program that never loads COMCTL32
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows XP and 2000: no dialog (-1, error 1411) and no window (1407), also with a
 * manifest for version 6 of the controls; Vista and later show both.  Mozilla's
 * set-ups ("Extracting") are such programs.  DLGPB OUT.TXT [b]: b = the window first.
 */
#include <windows.h>
#include <stdio.h>
static BOOL CALLBACK dp(HWND h, UINT m, WPARAM w, LPARAM l) { (void)w; (void)l; if (m == WM_INITDIALOG) { SetTimer(h, 1, 1200, NULL); return TRUE; } if (m == WM_TIMER) EndDialog(h, 7); return FALSE; }
static WORD *str(WORD *p, const char *s) { do *p++ = (WORD)(BYTE)*s; while (*s++); return p; }
static FILE *o; static int bad;
static void dlg(void)
{
    static DWORD mem[128]; WORD *p = (WORD *)mem; DWORD *d = (DWORD *)p; int r; DWORD e;
    d[0] = WS_POPUP | WS_CAPTION | WS_VISIBLE; d[1] = 0; p += 4; *p++ = 1; *p++ = 40; *p++ = 40; *p++ = 200; *p++ = 40; *p++ = 0; *p++ = 0; p = str(p, "Extracting");
    p = (WORD *)(((ULONG_PTR)p + 3) & ~(ULONG_PTR)3); d = (DWORD *)p; d[0] = WS_CHILD | WS_VISIBLE | WS_BORDER; d[1] = 0; p += 4; *p++ = 8; *p++ = 10; *p++ = 180; *p++ = 12; *p++ = 100; p = str(p, "msctls_progress32"); *p++ = 0; *p++ = 0;
    SetLastError(0); r = (int)DialogBoxIndirectParamW(GetModuleHandleA(NULL), (LPCDLGTEMPLATEW)mem, NULL, (DLGPROC)dp, 0); e = GetLastError(); if (r != 7) bad++; fprintf(o, "dialog %d (7: shown), error %lu\n", r, r == 7 ? 0 : e);
}
static void win(void)
{
    HWND w; DWORD e; SetLastError(0); w = CreateWindowExW(0, L"msctls_progress32", L"", WS_POPUP | WS_VISIBLE | WS_BORDER, 100, 100, 200, 20, NULL, NULL, GetModuleHandleA(NULL), NULL); e = GetLastError();
    if (!w) bad++; fprintf(o, "window %s, error %lu\n", w ? "made" : "NOT made", w ? 0 : e); if (w) DestroyWindow(w);
}
int main(int c, char **v)
{
    o = c > 1 ? fopen(v[1], "w") : stdout; if (!o) return 2;
    fprintf(o, "COMCTL32 loaded before: %s\n", GetModuleHandleA("COMCTL32.DLL") ? "yes" : "no");
    if (c > 2) { win(); dlg(); } else { dlg(); win(); }
    fprintf(o, "%d wrong\n", bad); if (o != stdout) fclose(o); return bad != 0;
}
