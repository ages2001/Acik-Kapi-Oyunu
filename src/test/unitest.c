/*
 * unitest.c - UNICODE window procedures and messages: what arrives where
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   UNITEST [OUT.TXT]          default C:\UT.TXT; started through REXLDR on Windows 9x
 *
 * A program of the *W functions only.  Every line is a fact Windows NT and
 * Wine agree on, so two outputs can be compared line by line (REXUNI's window
 * layer: src/uni/rexuni8.c; the common dialogs are tried by hand).
 */
#define UNICODE
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>

static FILE *o; static char oname[260];
static void out(const char *f, ...) { va_list a; o = fopen(oname, "a"); if (!o) return; va_start(a, f); vfprintf(o, f, a); va_end(a); fputc('\n', o); fclose(o); }
static const char *show(const WCHAR *w)            /* text as ASCII with \xNNNN */
{
    static char b[4][400]; static int k; int n = 0; char *s;
    k = (k + 1) & 3; s = b[k];
    if (!w) return "(null)";
    if (!((DWORD)w >> 16)) { sprintf(s, "#%u", (unsigned)(DWORD)w); return s; }
    for (; *w && n < 380; w++) if (*w >= 32 && *w < 127) s[n++] = (char)*w; else n += sprintf(s + n, "\\x%04x", *w);
    s[n] = 0; return s;
}
static int logtext;
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m) {
    case WM_NCCREATE: case WM_CREATE: { CREATESTRUCTW *c = (CREATESTRUCTW *)l; out("  %s name '%s' class '%s' param %ld", m == WM_CREATE ? "WM_CREATE" : "WM_NCCREATE", show(c->lpszName), show(c->lpszClass), (long)c->lpCreateParams); break; }
    case WM_SETTEXT: if (logtext) out("  WM_SETTEXT '%s'", show((WCHAR *)l)); break;
    case WM_GETTEXT: if (logtext) out("  WM_GETTEXT %u", (unsigned)w); break;
    case WM_CHAR: out("  WM_CHAR %04x", (unsigned)w); return 0;
    case WM_SETTINGCHANGE: if (l) out("  WM_SETTINGCHANGE '%s'", show((WCHAR *)l)); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static WNDPROC g_old; static int nsub;
static LRESULT CALLBACK sub(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_SETTEXT || m == EM_REPLACESEL) { nsub++; out("  sub %s '%s'", m == WM_SETTEXT ? "WM_SETTEXT" : "EM_REPLACESEL", show((WCHAR *)l)); }
    if (m == WM_CHAR) out("  sub WM_CHAR %04x", (unsigned)w);
    return CallWindowProcW(g_old, h, m, w, l);
}
static void pump(void) { MSG g; while (PeekMessageW(&g, NULL, 0, 0, PM_REMOVE)) { if (g.message == WM_CHAR) out("  loop WM_CHAR %04x", (unsigned)g.wParam); TranslateMessage(&g); DispatchMessageW(&g); } }

static int before, meas; static LPARAM initp;
static BOOL CALLBACK dp2(HWND h, UINT m, WPARAM w, LPARAM l) { (void)h; (void)w; (void)l; if (m == WM_USER + 5) { out("  second dialog procedure"); return TRUE; } return FALSE; }
static BOOL CALLBACK dp(HWND h, UINT m, WPARAM w, LPARAM l)
{
    (void)w;
    if (m == WM_INITDIALOG) { initp = l; out("  WM_INITDIALOG param %ld, messages before %s, WM_MEASUREITEM %d", (long)l, before ? "yes" : "no", meas); return TRUE; }
    if (!initp) before++;
    if (m == WM_MEASUREITEM) { meas++; ((MEASUREITEMSTRUCT *)l)->itemHeight = 23; return TRUE; }
    if (m == WM_USER + 5) { out("  first dialog procedure"); return TRUE; }
    (void)h;
    return FALSE;
}
static WORD *str(WORD *p, const WCHAR *s) { while ((*p++ = *s++) != 0) ; return p; }
static WORD *item(WORD *p, DWORD st, int x, int y, int cx, int cy, WORD id, WORD atom, const WCHAR *t)
{
    p = (WORD *)(((DWORD)p + 3) & ~3UL);
    *(DWORD *)p = st | WS_CHILD | WS_VISIBLE; p += 2; *(DWORD *)p = 0; p += 2;
    *p++ = (WORD)x; *p++ = (WORD)y; *p++ = (WORD)cx; *p++ = (WORD)cy; *p++ = id; *p++ = 0xFFFF; *p++ = atom; p = str(p, t); *p++ = 0;
    return p;
}
static void menu(const char *n, HMENU m)
{
    int i, k = m ? GetMenuItemCount(m) : -1; char b[64], x[200]; WCHAR w[64];
    out("  %s: %d items", n, k);
    for (i = 0; i < k; i++) {
        int c = GetMenuStringA(m, i, b, sizeof b, MF_BYPOSITION), j; x[0] = 0;
        for (j = 0; j < c && j < 40; j++) wsprintfA(x + 2 * j, "%02x", (BYTE)b[j]);
        w[0] = 0; GetMenuStringW(m, i, w, 64, MF_BYPOSITION);
        out("    %d state %04x submenu %d ANSI %d [%s] UTF-16 '%s'", i, (unsigned)GetMenuState(m, i, MF_BYPOSITION) & 0xFFF, GetSubMenu(m, i) != NULL, c, x, show(w));
    }
}
int WINAPI WinMain(HINSTANCE hi, HINSTANCE pi, LPSTR cl, int sh)
{
    WNDCLASSW c; HWND h, e, lb, cb, d; WCHAR b[400], big[3000]; char a[400]; LRESULT r; int i; static DWORD tm[600]; WORD *p; DWORD res; MSG g;
    static const WCHAR T1[] = { 'T', 0x131, 't', 'l', 'e', ' ', 0x2022, ' ', 0x65E5, 0x672C, 0 };
    (void)pi; (void)sh;
    strcpy(oname, cl && *cl ? cl : "C:\\UT.TXT"); remove(oname);
    memset(&c, 0, sizeof c); c.lpfnWndProc = wp; c.hInstance = hi; c.lpszClassName = L"UniTestClass"; c.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    out("RegisterClassW %d", RegisterClassW(&c) != 0);
    h = CreateWindowExW(0, L"UniTestClass", T1, WS_OVERLAPPEDWINDOW, 10, 10, 300, 200, NULL, NULL, hi, (LPVOID)4711);
    out("window %d unicode %d", h != NULL, IsWindowUnicode(h));
    out("own procedure %d", GetWindowLongW(h, GWL_WNDPROC) == (LONG)wp);
    out("WM_NOTIFYFORMAT %ld", (long)SendMessageW(h, 0x55, (WPARAM)h, 3));
    logtext = 1;
    out("SetWindowTextW"); SetWindowTextW(h, L"caf\xe9 one");
    out("SetWindowTextA"); SetWindowTextA(h, "two");
    out("SendMessageW"); SendMessageW(h, WM_SETTEXT, 0, (LPARAM)L"three \x131\x2022");
    out("SendMessageA"); SendMessageA(h, WM_SETTEXT, 0, (LPARAM)"four");
    logtext = 0;
    b[0] = 0; i = GetWindowTextW(h, b, 400); out("GetWindowTextW %d '%s' length %d", i, show(b), GetWindowTextLengthW(h));
    i = GetWindowTextW(h, b, 3); out("GetWindowTextW cut %d '%s'", i, show(b));
    a[0] = 0; i = GetWindowTextA(h, a, 400); out("GetWindowTextA %d '%s'", i, a);
    out("SendMessageTimeoutW"); logtext = 1; res = 0; r = SendMessageTimeoutW(h, WM_SETTEXT, 0, (LPARAM)L"five", SMTO_NORMAL, 1000, &res); out("  %d %d", r != 0, res != 0);
    out("SendNotifyMessageW"); r = SendNotifyMessageW(h, WM_SETTEXT, 0, (LPARAM)L"six"); out("  %d", r != 0);
    logtext = 0;
    out("WM_SETTINGCHANGE"); SendMessageW(h, WM_SETTINGCHANGE, 0, (LPARAM)L"intl");
    out("PostMessageW WM_CHAR"); PostMessageW(h, WM_CHAR, 'A', 1); PostMessageW(h, WM_CHAR, 0xE9, 1); PostMessageW(h, WM_CHAR, 0x4E2D, 1); pump();
    PostMessageA(h, WM_CHAR, 0xE9, 1); pump();

    out("Edit");
    e = CreateWindowExW(0, L"EDIT", L"start", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 200, 20, h, (HMENU)100, hi, NULL);
    out("  window %d unicode %d", e != NULL, IsWindowUnicode(e));
    g_old = (WNDPROC)SetWindowLongW(e, GWL_WNDPROC, (LONG)sub);
    out("  old %d now own %d", g_old != NULL, GetWindowLongW(e, GWL_WNDPROC) == (LONG)sub);
    SetWindowTextW(e, L"caf\xe9"); SendMessageW(e, EM_SETSEL, 4, 4); SendMessageW(e, EM_REPLACESEL, 0, (LPARAM)L" \xfc" L"ber"); SendMessageA(e, WM_SETTEXT, 0, (LPARAM)"ansi");
    SetWindowTextW(e, L"line one"); *(WORD *)b = 100; r = SendMessageW(e, EM_GETLINE, 0, (LPARAM)b); b[r] = 0; out("  EM_GETLINE %ld '%s'", (long)r, show(b));
    PostMessageW(e, WM_CHAR, 'x', 1); PostMessageW(e, WM_CHAR, 0xE9, 1); pump();
    GetWindowTextW(e, b, 400); out("  text '%s'", show(b));
    out("  back %d", SetWindowLongW(e, GWL_WNDPROC, (LONG)g_old) == (LONG)sub);
    i = nsub; SetWindowTextW(e, L"after"); out("  no longer called %d, text '%s'", i == nsub, (GetWindowTextW(e, b, 400), show(b)));
    for (i = 0; i < 2999; i++) big[i] = (WCHAR)('a' + i % 26);
    big[2999] = 0;
    SetWindowTextW(e, big); { static WCHAR bk[3100]; i = GetWindowTextW(e, bk, 3100); out("  long text %d same %d length %d", i, !lstrcmpW(bk, big), GetWindowTextLengthW(e)); }

    out("Superclass");
    r = GetClassInfoW(NULL, L"EDIT", &c); g_old = c.lpfnWndProc; c.lpfnWndProc = sub; c.lpszClassName = L"UniEdit"; c.hInstance = hi; c.style &= ~CS_GLOBALCLASS; nsub = 0;
    out("  GetClassInfoW %d RegisterClassW %d", r != 0, RegisterClassW(&c) != 0);
    d = CreateWindowExW(0, L"UniEdit", L"super \xe9", WS_CHILD, 0, 30, 200, 20, h, (HMENU)101, hi, NULL);
    SetWindowTextW(d, L"text \xe9"); GetWindowTextW(d, b, 400); out("  text '%s' unicode %d", show(b), IsWindowUnicode(d));
    out("  GetClassInfoW own %d", GetClassInfoW(hi, L"UniEdit", &c) && c.lpfnWndProc == sub);
    out("  GetClassLongW own %d", GetClassLongW(d, GCL_WNDPROC) == (DWORD)sub);
    GetClassNameW(d, b, 400); out("  class '%s'", show(b));

    out("Lists");
    lb = CreateWindowExW(0, L"LISTBOX", NULL, WS_CHILD | LBS_NOTIFY, 0, 60, 100, 60, h, (HMENU)102, hi, NULL);
    SendMessageW(lb, LB_ADDSTRING, 0, (LPARAM)L"alpha"); SendMessageW(lb, LB_ADDSTRING, 0, (LPARAM)L"b\xe9ta"); SendMessageA(lb, LB_ADDSTRING, 0, (LPARAM)"gamma");
    r = SendMessageW(lb, LB_GETTEXT, 1, (LPARAM)b); out("  LB_GETTEXT %ld '%s' length %ld find %ld", (long)r, show(b), (long)SendMessageW(lb, LB_GETTEXTLEN, 1, 0), (long)SendMessageW(lb, LB_FINDSTRINGEXACT, (WPARAM)-1, (LPARAM)L"gamma"));
    d = CreateWindowExW(0, L"LISTBOX", NULL, WS_CHILD | LBS_OWNERDRAWFIXED, 110, 60, 100, 60, h, (HMENU)103, hi, NULL);
    SendMessageW(d, LB_ADDSTRING, 0, 0x12345678); b[0] = b[1] = 0; r = SendMessageW(d, LB_GETTEXT, 0, (LPARAM)b); out("  data item %ld %08lx", (long)r, *(DWORD *)b);
    cb = CreateWindowExW(0, L"COMBOBOX", NULL, WS_CHILD | CBS_DROPDOWNLIST, 0, 130, 100, 60, h, (HMENU)104, hi, NULL);
    SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)L"eins"); SendMessageW(cb, CB_INSERTSTRING, 0, (LPARAM)L"n\xfcll"); SendMessageW(cb, CB_SETCURSEL, 0, 0);
    r = SendMessageW(cb, CB_GETLBTEXT, 0, (LPARAM)b); out("  CB_GETLBTEXT %ld '%s'", (long)r, show(b)); GetWindowTextW(cb, b, 400); out("  combo text '%s'", show(b));

    out("Menus");
    {   static const WORD t[] = { 0, 0, MF_POPUP, '&', 'O', 'n', 'e', 0, 0x80, 1, 'x', 0, MF_POPUP, 'A', 0, 0x80, 2, 'C', 0, 0, 3, 'D', 0, 0, 0, 0,
                                  MF_POPUP, 0x25BC, 0, 0x80, 4, 'y', 'z', 0, MF_POPUP, 'A', 'b', 0, 0x80, 6, 'q', 0, 0x80, 5, 0x2715, 0, 0, 0 };
        HMENU m = LoadMenuIndirectA((const MENUTEMPLATEA *)t), k = CreatePopupMenu();
        menu("LoadMenuIndirectA", m); m = LoadMenuIndirectW((const MENUTEMPLATEW *)t); menu("LoadMenuIndirectW", m); menu("its second submenu", m ? GetSubMenu(m, 1) : NULL);
        InsertMenuW(k, 0, MF_BYPOSITION | MF_POPUP, (UINT)CreatePopupMenu(), L"A"); InsertMenuW(k, 1, MF_BYPOSITION, 7, L"B"); InsertMenuW(k, 2, MF_BYPOSITION | MF_SEPARATOR, 0, L"text"); AppendMenuW(k, MF_STRING, 8, L"\x2715 \xe9");
        menu("InsertMenuW", k);
        {   struct { MENUITEMINFOW i; HBITMAP b; } mi; WCHAR tx[64]; BOOL g; int q;
            for (q = 0; q < 3; q++) {
                memset(&mi, 0, sizeof mi); mi.i.cbSize = sizeof mi; mi.i.fMask = MIIM_SUBMENU | 0x100 /* MIIM_FTYPE */ | MIIM_ID | MIIM_STATE;
                g = GetMenuItemInfoW(k, q, TRUE, &mi.i); out("  item %d info %d type %x state %x id %u submenu %d", q, g, mi.i.fType, mi.i.fState, mi.i.wID < 100 ? mi.i.wID : 999, mi.i.hSubMenu != NULL);
                mi.i.fState = MFS_GRAYED; out("  written back %d", SetMenuItemInfoW(k, q, TRUE, &mi.i));
            }
            memset(&mi, 0, sizeof mi); mi.i.cbSize = sizeof mi; mi.i.fMask = 0x40 /* MIIM_STRING */; mi.i.dwTypeData = L"new text"; out("  text only %d", SetMenuItemInfoW(k, 1, TRUE, &mi.i));
            memset(&mi, 0, sizeof mi); mi.i.cbSize = sizeof mi; mi.i.fMask = 0x40; g = GetMenuItemInfoW(k, 1, TRUE, &mi.i); out("  length %d %u", g, mi.i.cch);
            mi.i.dwTypeData = tx; mi.i.cch = 5; g = GetMenuItemInfoW(k, 1, TRUE, &mi.i); out("  cut %d %u '%s'", g, mi.i.cch, show(tx));
            memset(&mi, 0, sizeof mi); mi.i.cbSize = sizeof mi; mi.i.fMask = 0x40 | 0x100 | MIIM_ID | MIIM_SUBMENU; mi.i.fType = MFT_STRING; mi.i.wID = 9; mi.i.hSubMenu = CreatePopupMenu(); mi.i.dwTypeData = L"inserted"; out("  InsertMenuItemW %d", InsertMenuItemW(k, 1, TRUE, &mi.i));
            menu("afterwards", k);
        }
    }

    out("Dialog");
    p = (WORD *)tm; *(DWORD *)p = WS_POPUP | WS_CAPTION | DS_SETFONT; p += 2; *(DWORD *)p = 0; p += 2; *p++ = 2; *p++ = 10; *p++ = 10; *p++ = 150; *p++ = 80; *p++ = 0; *p++ = 0; p = str(p, L"Dialog \xe9"); *p++ = 8; p = str(p, L"MS Sans Serif");
    p = item(p, ES_AUTOHSCROLL | WS_BORDER, 5, 5, 100, 12, 200, 0x81, L"edit \xe9"); p = item(p, LBS_OWNERDRAWFIXED | WS_BORDER, 5, 25, 100, 40, 201, 0x83, L"");
    d = CreateDialogIndirectParamW(hi, (LPCDLGTEMPLATEW)tm, h, (DLGPROC)dp, 815);
    out("  dialog %d item height %ld", d != NULL, (long)SendDlgItemMessageW(d, 201, LB_GETITEMHEIGHT, 0, 0));
    GetWindowTextW(d, b, 400); out("  caption '%s'", show(b)); i = GetDlgItemTextW(d, 200, b, 400); out("  item %d '%s'", i, show(b));
    SetDlgItemTextW(d, 200, L"new \xfc"); GetDlgItemTextW(d, 200, b, 400); out("  item '%s'", show(b));
    SendMessageW(d, WM_USER + 5, 0, 0); r = SetWindowLongW(d, DWL_DLGPROC, (LONG)dp2); out("  DWL_DLGPROC own %d", r == (LONG)dp); SendMessageW(d, WM_USER + 5, 0, 0);
    out("  WM_NOTIFYFORMAT %ld", (long)SendMessageW(d, 0x55, (WPARAM)h, 3));
    SetFocus(GetDlgItem(d, 200)); g.hwnd = GetDlgItem(d, 200); g.message = WM_CHAR; g.wParam = 0xE9; g.lParam = 1; g.time = 0; g.pt.x = g.pt.y = 0;
    SetDlgItemTextW(d, 200, L""); r = IsDialogMessageW(d, &g); GetDlgItemTextW(d, 200, b, 400); out("  IsDialogMessageW %d '%s'", r != 0, show(b));
    DestroyWindow(d);
    DestroyWindow(h);
    out("end");
    return 0;
}
