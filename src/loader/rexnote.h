/*
 * rexnote.h - REXLDR: a word about a program, once, beside it
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2.
 *
 * A description (APPS\<id>\REXPKG.INI, [Package] Note1=, Note2=) may have
 * something to say that the user should know: that this version cannot update
 * itself, for one.  Never a guess by age: only what a description says.  The
 * profile of the program names the description (Note=<id>), and the first
 * REXLDR of a start opens the box in a process of its own (REXLDR /NOTE <id>):
 * the program does not wait for it.  "Do not show this again" is set when the
 * box comes; HKEY_CURRENT_USER\Software\RetroExtender\Notes remembers it.
 */
#ifndef REXNOTE_H
#define REXNOTE_H
#define NOTE_KEY "Software\\RetroExtender\\Notes"
static int note_done(const char *id)
{
    HKEY k; DWORD t = 0, v = 0, n = sizeof v; int r;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, NOTE_KEY, 0, KEY_READ, &k)) return 0;
    r = RegQueryValueExA(k, id, 0, &t, (BYTE *)&v, &n) == 0 && t == REG_DWORD && v == 1; RegCloseKey(k); return r;
}
static void note_keep(const char *id)
{
    HKEY k; DWORD d, v = 1;
    if (RegCreateKeyExA(HKEY_CURRENT_USER, NOTE_KEY, 0, NULL, 0, KEY_WRITE, NULL, &k, &d)) return;
    RegSetValueExA(k, id, 0, REG_DWORD, (const BYTE *)&v, sizeof v); RegCloseKey(k);
}
static int note_id(const char *id) { int n; for (n = 0; id[n]; n++) if (n > 8 || id[n] == '\\' || id[n] == '/' || id[n] == ':' || id[n] == '.' || id[n] == '"' || id[n] == ' ') return 0; return n > 0; }
/* after the program was started: the box, by another REXLDR */
static void note_start_box(const char *self, const char *profile)
{
    char id[16], cl[MAX_PATH + 32]; STARTUPINFOA si; PROCESS_INFORMATION pi;
    GetPrivateProfileStringA(REX_PROFILE_SECTION, "Note", "", id, sizeof id, profile);
    if (!note_id(id) || note_done(id)) return;
    wsprintfA(cl, "\"%s\" /NOTE %s", self, id); memset(&si, 0, sizeof si); si.cb = sizeof si;
    if (CreateProcessA(self, cl, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); ldr_trace("REXLDR: a word about this program", id, 0, 0); }
}
static HBRUSH g_noteb; static int g_notec;                  /* the box's ground */
static LRESULT CALLBACK note_proc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    if (m == WM_COMMAND && (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL)) { SendMessageA(w, WM_CLOSE, 0, 0); return 0; }
    if (m == WM_CLOSE) { PostQuitMessage(SendMessageA(GetDlgItem(w, 100), BM_GETCHECK, 0, 0) ? 1 : 0); return 0; }
    if ((m == WM_CTLCOLORSTATIC || m == WM_CTLCOLORBTN) && g_noteb) {
        SetBkColor((HDC)wp, GetSysColor(g_notec)); SetTextColor((HDC)wp, GetSysColor(COLOR_WINDOWTEXT)); return (LRESULT)g_noteb;
    }
    return DefWindowProcA(w, m, wp, lp);
}
static int note_box(const char *instdir, const char *id)
{
    char ini[MAX_PATH], d[MAX_PATH], a[300], b[300], t[700], name[120]; WNDCLASSA wc; HWND w, s, c, o; HFONT f = (HFONT)GetStockObject(ANSI_VAR_FONT); HDC dc; HGDIOBJ of; TEXTMETRICA tm; RECT r, x;
    HINSTANCE in = GetModuleHandleA(NULL); MSG m; int cw, lh, wd, ht, th, nt3 = LOBYTE(LOWORD(GetVersion())) < 4;
    if (!note_id(id)) return 1;
    rex_path_join(instdir, "APPS", d, MAX_PATH); rex_path_join(d, id, ini, MAX_PATH); rex_path_join(ini, "REXPKG.INI", d, MAX_PATH);
    ini_str("Package", "Note1", "", a, sizeof a, d); ini_str("Package", "Note2", "", b, sizeof b, d); ini_str("Package", "Name", REX_NAME, name, sizeof name, d);
    if (!a[0]) return 1;
    wsprintfA(t, "%s\r\n\r\n%s", a, b);
    dc = GetDC(NULL); of = SelectObject(dc, f); GetTextMetricsA(dc, &tm); cw = tm.tmAveCharWidth; lh = tm.tmHeight + tm.tmExternalLeading;
    wd = 56 * cw; if (wd > GetSystemMetrics(SM_CXSCREEN) - 60) wd = GetSystemMetrics(SM_CXSCREEN) - 60;
    x.left = x.top = 0; x.right = wd; x.bottom = 1; DrawTextA(dc, t, -1, &x, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX); th = x.bottom; SelectObject(dc, of); ReleaseDC(NULL, dc);
    ht = 12 + th + 12 + lh + 6 + 12 + lh + 12 + 12;
    r.left = r.top = 0; r.right = wd + 28; r.bottom = ht; AdjustWindowRect(&r, WS_POPUP | WS_CAPTION | WS_SYSMENU, FALSE);
    memset(&wc, 0, sizeof wc); wc.lpfnWndProc = note_proc; wc.hInstance = in; wc.lpszClassName = "RexNote"; wc.hCursor = LoadCursorA(NULL, IDC_ARROW); wc.hIcon = LoadIconA(in, MAKEINTRESOURCEA(1));
    g_notec = nt3 ? COLOR_WINDOW : COLOR_BTNFACE; g_noteb = CreateSolidBrush(GetSysColor(g_notec)); wc.hbrBackground = g_noteb; RegisterClassA(&wc);
    r.right -= r.left; r.bottom -= r.top;
    w = CreateWindowExA(WS_EX_TOPMOST, "RexNote", REX_NAME, WS_POPUP | WS_CAPTION | WS_SYSMENU, (GetSystemMetrics(SM_CXSCREEN) - r.right) / 2, (GetSystemMetrics(SM_CYSCREEN) - r.bottom) / 3, r.right, r.bottom, NULL, NULL, in, NULL);
    if (!w) return 1;
    s = CreateWindowA("STATIC", t, WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOPREFIX, 14, 12, wd, th, w, (HMENU)99, in, NULL);
    c = CreateWindowA("BUTTON", "&Do not show this again", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, 14, 12 + th + 12, 30 * cw, lh + 6, w, (HMENU)100, in, NULL);
    o = CreateWindowA("BUTTON", "OK", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 14 + wd - 14 * cw, ht - 12 - (lh + 12), 14 * cw, lh + 12, w, (HMENU)IDOK, in, NULL);
    SendMessageA(s, WM_SETFONT, (WPARAM)f, 0); SendMessageA(c, WM_SETFONT, (WPARAM)f, 0); SendMessageA(o, WM_SETFONT, (WPARAM)f, 0); SendMessageA(c, BM_SETCHECK, 1, 0);
    /* above the program (its window came later and covered the box, NT 3.51: nobody saw it), but the keys stay with the program */
    SetWindowPos(w, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW); m.wParam = 0;
    while (GetMessageA(&m, NULL, 0, 0) > 0) if (!IsDialogMessageA(w, &m)) { TranslateMessage(&m); DispatchMessageA(&m); }
    if (m.wParam) note_keep(id);
    return 0;
}
#endif
