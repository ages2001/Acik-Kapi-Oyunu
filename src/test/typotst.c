/*
 * typotst.c - dots, quotation marks and dashes of typography in windows of a Unicode program
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The bitmap fonts of Windows 95 and 98 have none of them and draw bars ("Browse|").  TYPOTST OUT.TXT [SECONDS]: a button,
 * labels (made with the text, and given it later), a menu, a dialog made from memory and an edit field.  The edit field's text
 * is the user's: it has to come back as it was.  What is drawn is to be looked at.
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#define TXT L"Browse\x2026  Firefox\x2019s \x201Cnew\x201D tab \x2013 a\x2014z"
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_TIMER) { PostQuitMessage(0); return 0; } return DefWindowProcW(h, m, w, l); }
static BOOL CALLBACK dp(HWND h, UINT m, WPARAM w, LPARAM l) { (void)h; (void)w; (void)l; return m == WM_INITDIALOG; }
static WORD *str(WORD *p, const WCHAR *s) { while ((*p++ = *s++) != 0) ; return p; }
static WORD *item(WORD *p, int y, int cls, DWORD st, const WCHAR *t, int id)
{
    DWORD *d = (DWORD *)(((ULONG_PTR)p + 3) & ~3UL); d[0] = WS_CHILD | WS_VISIBLE | st; d[1] = 0; p = (WORD *)(d + 2); *p++ = 6; *p++ = (WORD)y; *p++ = 180; *p++ = 14; *p++ = (WORD)id; *p++ = 0xFFFF; *p++ = (WORD)cls; p = str(p, t); *p++ = 0; return p;
}
int main(int c, char **v)
{
    static DWORD mem[600]; WNDCLASSW k; HWND h, e, s; HMENU m = CreateMenu(), q = CreatePopupMenu(); MSG g; WCHAR b[200]; WORD *p; DWORD *d = mem; HFONT f = (HFONT)GetStockObject(DEFAULT_GUI_FONT); HINSTANCE hi = GetModuleHandleW(NULL); FILE *o = c > 1 ? fopen(v[1], "w") : stdout; int ok;
    memset(&k, 0, sizeof k); k.lpfnWndProc = wp; k.hInstance = hi; k.lpszClassName = L"typo"; k.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1); RegisterClassW(&k);
    AppendMenuW(q, MF_STRING, 5, L"Save as\x2026"); AppendMenuW(m, MF_POPUP, (UINT_PTR)q, L"&File\x2026"); AppendMenuW(m, MF_STRING, 6, L"Firefox\x2019s"); { MENUITEMINFOW mi; memset(&mi, 0, sizeof mi); mi.cbSize = 44; mi.fMask = 0x10 | 2; mi.wID = 7; mi.dwTypeData = (LPWSTR)L"Open\x2026"; { typedef BOOL (WINAPI *IM)(HMENU, UINT, BOOL, const MENUITEMINFOW *); IM im = (IM)GetProcAddress(GetModuleHandleA("USER32.DLL"), "InsertMenuItemW"); if (im) im(m, 2, TRUE, &mi); } }
    h = CreateWindowExW(0, L"typo", L"TYPOTST", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 420, 210, NULL, m, hi, NULL);
    s = CreateWindowExW(0, L"BUTTON", TXT, WS_CHILD | WS_VISIBLE, 8, 8, 390, 26, h, NULL, hi, NULL); SendMessageW(s, WM_SETFONT, (WPARAM)f, 1);
    s = CreateWindowExW(0, L"STATIC", TXT, WS_CHILD | WS_VISIBLE, 8, 42, 390, 18, h, NULL, hi, NULL); SendMessageW(s, WM_SETFONT, (WPARAM)f, 1);
    s = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE, 8, 66, 390, 18, h, NULL, hi, NULL); SendMessageW(s, WM_SETFONT, (WPARAM)f, 1); SetWindowTextW(s, TXT);
    e = CreateWindowExW(0, L"EDIT", TXT, WS_CHILD | WS_VISIBLE | WS_BORDER, 8, 92, 390, 22, h, NULL, hi, NULL); SendMessageW(e, WM_SETFONT, (WPARAM)f, 1);
    GetWindowTextW(e, b, 200); ok = !memcmp(b, TXT, sizeof(TXT)); fprintf(o, "edit field made with it: %s\n", ok ? "ok" : "CHANGED"); c = !ok;
    SetWindowTextW(e, TXT); b[0] = 0; GetWindowTextW(e, b, 200); ok = !memcmp(b, TXT, sizeof(TXT)); fprintf(o, "edit field given it: %s\n%d wrong\n", ok ? "ok" : "CHANGED", c + !ok); fclose(o);
    d[0] = WS_POPUP | WS_CAPTION | WS_VISIBLE | 0x40; d[1] = 0; p = (WORD *)(d + 2); *p++ = 2; *p++ = 4; *p++ = 120; *p++ = 194; *p++ = 44; *p++ = 0; *p++ = 0; p = str(p, L"from memory"); *p++ = 8; p = str(p, L"MS Sans Serif");
    p = item(p, 4, 0x80, 0, L"Firefox\x2019s \x201Cnew\x201D \x2013 a\x2014z", 10); item(p, 24, 0x82, 0, L"Firefox\x2019s \x201Cnew\x201D \x2013 a\x2014z", 11);
    CreateDialogIndirectParamW(hi, (LPCDLGTEMPLATEW)mem, h, dp, 0);
    SetTimer(h, 1, (c > 2 ? atoi(v[2]) : 40) * 1000, NULL); while (GetMessageW(&g, NULL, 0, 0) > 0) DispatchMessageW(&g);
    return 0;
}
