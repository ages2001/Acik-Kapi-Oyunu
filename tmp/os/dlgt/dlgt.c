#include <windows.h>
#include <stdio.h>
#include <string.h>
static void out(const char *f, ...) { FILE *o = fopen("C:\\DL.TXT", "a"); va_list a; if (!o) return; va_start(a, f); vfprintf(o, f, a); va_end(a); fputc('\n', o); fclose(o); }
static WORD *put(WORD *p, const char *s) { do *p++ = (WORD)(BYTE)*s; while (*s++); return p; }
static BYTE raw[1024]; static int n_init, n_msg;
static INT_PTR CALLBACK dp(HWND h, UINT m, WPARAM w, LPARAM l) { n_msg++; if (m == WM_INITDIALOG) { n_init++; return TRUE; } return FALSE; }
static BYTE *tpl(int ex, DWORD st, DWORD xst, int items, const char *font, int tail, int fill, int offs)
{
    WORD *p, *b; memset(raw, fill, sizeof raw); b = p = (WORD *)(raw + 16 + offs);
    if (ex) { *p++ = 1; *p++ = 0xFFFF; *p++ = 0; *p++ = 0; *p++ = LOWORD(xst); *p++ = HIWORD(xst); *p++ = LOWORD(st); *p++ = HIWORD(st); }
    else { *p++ = LOWORD(st); *p++ = HIWORD(st); *p++ = LOWORD(xst); *p++ = HIWORD(xst); }
    *p++ = (WORD)items; *p++ = 0; *p++ = 0; *p++ = 220; *p++ = 120; *p++ = 0; *p++ = 0; *p++ = 0;
    if (font) { *p++ = 8; if (ex) { *p++ = 400; *p++ = 0; } p = put(p, font); }
    while (items-- > 0) {
        while ((p - b) & 1) *p++ = 0;
        if (ex) { *p++ = 0; *p++ = 0; *p++ = 0; *p++ = 0; *p++ = 0; *p++ = 0x5000; *p++ = 7; *p++ = 7; *p++ = 100; *p++ = 10; *p++ = 0xFFFF; *p++ = 0xFFFF; }
        else { *p++ = 0; *p++ = 0x5000; *p++ = 0; *p++ = 0; *p++ = 7; *p++ = 7; *p++ = 100; *p++ = 10; *p++ = 0xFFFF; }
        *p++ = 0xFFFF; *p++ = 0x82; p = put(p, "text"); *p++ = 0;
    }
    return (BYTE *)b;
}
static void one(const char *what, const BYTE *t, HWND par, HINSTANCE hi)
{
    HWND h; DWORD e; n_init = n_msg = 0; SetLastError(0);
    h = CreateDialogIndirectParamA(hi, (LPCDLGTEMPLATEA)t, par, dp, 0); e = GetLastError();
    out("%-58s -> %08lx error %lu, WM_INITDIALOG %d, messages %d", what, (DWORD)h, e, n_init, n_msg);
    if (h) DestroyWindow(h);
}
int WINAPI WinMain(HINSTANCE hi, HINSTANCE pi, LPSTR cl, int sh)
{
    HWND d = GetDesktopWindow(), o = CreateWindowA("STATIC", "o", WS_OVERLAPPEDWINDOW, 0, 0, 300, 200, NULL, NULL, hi, NULL);
    DWORD C = WS_CHILD | WS_BORDER | DS_SETFONT; const char *F = "MS Sans Serif";
    out("desktop %08lx own %08lx", (DWORD)d, (DWORD)o);
    one("EX child border, 0 items, parent desktop", tpl(1, C, 0, 0, F, 0, 0, 0), d, hi);
    one("EX child border, 0 items, parent own", tpl(1, C, 0, 0, F, 0, 0, 0), o, hi);
    one("EX child border, 1 item, parent own", tpl(1, C, 0, 1, F, 0, 0, 0), o, hi);
    one("EX child, 0 items, parent own", tpl(1, WS_CHILD | DS_SETFONT, 0, 0, F, 0, 0, 0), o, hi);
    one("EX popup, 0 items, no parent", tpl(1, WS_POPUP | WS_CAPTION | DS_SETFONT, 0, 0, F, 0, 0, 0), NULL, hi);
    one("EX popup, 1 item, no parent", tpl(1, WS_POPUP | WS_CAPTION | DS_SETFONT, 0, 1, F, 0, 0, 0), NULL, hi);
    one("EX popup, 0 items, no parent, no font", tpl(1, WS_POPUP | WS_CAPTION, 0, 0, NULL, 0, 0, 0), NULL, hi);
    one("EX child, 1 item, parent own, no font", tpl(1, WS_CHILD, 0, 1, NULL, 0, 0, 0), o, hi);
    one("EX child, 1 item, parent own, CONTROLPARENT", tpl(1, WS_CHILD | DS_SETFONT, 0x10000, 1, F, 0, 0, 0), o, hi);
    one("EX child, 1 item, parent own, DS_CONTROL", tpl(1, WS_CHILD | DS_SETFONT | 0x400, 0, 1, F, 0, 0, 0), o, hi);
    one("EX child, 1 item, parent own, DS_FIXEDSYS|SETFONT", tpl(1, WS_CHILD | 0x48, 0, 1, F, 0, 0, 0), o, hi);
    one("EX child, 1 item, garbage around", tpl(1, C, 0, 1, F, 0, 0xCC, 0), o, hi);
    one("EX child, 0 items, garbage around", tpl(1, C, 0, 0, F, 0, 0xCC, 0), o, hi);
    one("EX child, 1 item, address not a multiple of 4", tpl(1, C, 0, 1, F, 0, 0, 2), o, hi);
    one("old child border, 0 items, parent own", tpl(0, C, 0, 0, F, 0, 0, 0), o, hi);
    one("old child border, 1 item, parent own", tpl(0, C, 0, 1, F, 0, 0, 0), o, hi);
    one("old popup, 0 items, no parent", tpl(0, WS_POPUP | WS_CAPTION | DS_SETFONT, 0, 0, F, 0, 0, 0), NULL, hi);
    one("old child, 1 item, address not a multiple of 4", tpl(0, C, 0, 1, F, 0, 0, 2), o, hi);
    one("EX child, no parent at all", tpl(1, C, 0, 1, F, 0, 0, 0), NULL, hi);
    one("EX child, 1 item, font Tahoma", tpl(1, C, 0, 1, "Tahoma", 0, 0, 0), o, hi);
    out("end"); return 0;
}
