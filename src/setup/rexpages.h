/*
 * rexpages.h - the pages of REXSETUP (rexwiz.h): welcome, licence, folder,
 * summary, end
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Included by rexsetup.c only.  /S (silent) and /Q (no questions: progress and
 * the last message, as Setup was before it had pages) show none of them.
 */
#ifndef REXPAGES_H
#define REXPAGES_H
#include "rexwiz.h"

#define PG_EDIT   101
#define PG_YES    102
#define PG_NO     103
#define PG_DIR    104
#define PG_BROWSE 105
#define PG_DESK   106
#define PG_SHOW   107
#define PG_ROOM   108
static HWND pg_dir, pg_room, pg_desk;
static int  pg_agreed;                   /* the licence, once */
static int  g_desktop = 1;               /* the Desktop shortcut is wanted */
static unsigned long pg_need;            /* KB */

/* a text that fits has no scroll bar (Windows NT 3.x shows it with both arrows as if there were more) */
static void wiz_nobar(HWND e)
{
    HDC dc; TEXTMETRICA tm; RECT r; HGDIOBJ f, o = NULL;
    if (!e || (dc = GetDC(e)) == NULL) return;
    if ((f = (HGDIOBJ)SendMessageA(e, WM_GETFONT, 0, 0)) != NULL) o = SelectObject(dc, f);
    GetTextMetricsA(dc, &tm); if (o) SelectObject(dc, o);
    ReleaseDC(e, dc); GetClientRect(e, &r);
    if (SendMessageA(e, EM_GETLINECOUNT, 0, 0) * tm.tmHeight + 4 > r.bottom) return;
    SetWindowLongA(e, GWL_STYLE, GetWindowLongA(e, GWL_STYLE) & ~WS_VSCROLL);
    SetWindowPos(e, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}
static void pg_kb(unsigned long kb, char *s)
{
    if (kb >= 10240) wsprintfA(s, "%lu MB", (kb + 512) >> 10); else wsprintfA(s, "%lu KB", kb);
}
/* free space of the drive a folder is (or will be) on, in KB; 0xFFFFFFFF: not known */
static unsigned long pg_free(const char *dir)
{
    typedef BOOL (WINAPI *EX)(LPCSTR, ULARGE_INTEGER *, ULARGE_INTEGER *, ULARGE_INTEGER *);
    char r[4]; DWORD sc, bs, fc, tc; double kb; ULARGE_INTEGER a, t, f; EX ex = (EX)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "GetDiskFreeSpaceExA");
    if (dir[0] && dir[1] == ':') { r[0] = dir[0]; r[1] = ':'; r[2] = '\\'; r[3] = 0; } else return 0xFFFFFFFFUL;
    /* (the older function counts to 2 GB on Windows 95 and 98: "2048 MB" of 9.7 GB) */
    if (ex && ex(r, &a, &t, &f)) { kb = a.HighPart * 4194304.0 + a.LowPart / 1024.0; return kb > 4000000000.0 ? 4000000000UL : (unsigned long)kb; }
    if (!GetDiskFreeSpaceA(r, &sc, &bs, &fc, &tc)) return 0xFFFFFFFFUL;
    kb = (double)sc * bs / 1024.0 * fc;
    return kb > 4000000000.0 ? 4000000000UL : (unsigned long)kb;
}
static int pg_drive_ok(const char *d)
{
    char r[4]; UINT t;
    if (!d[0] || d[1] != ':' || d[2] != '\\' || !d[3]) return 0;
    r[0] = d[0]; r[1] = ':'; r[2] = '\\'; r[3] = 0;
    t = GetDriveTypeA(r);
    return t != 0 && t != 1 && t != DRIVE_CDROM;
}
/* what an installation that is there already takes, in KB: its files are written over */
static double pg_sum(const char *dir, int deep)
{
    char p[MAX_PATH]; WIN32_FIND_DATAA f; HANDLE h; double kb = 0; if (deep > 8 || lstrlenA(dir) > MAX_PATH - 20) return 0; wsprintfA(p, "%s\\*.*", dir); if ((h = FindFirstFileA(p, &f)) == INVALID_HANDLE_VALUE) return 0;
    do { if (f.cFileName[0] == '.') continue; if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (lstrlenA(dir) + lstrlenA(f.cFileName) < MAX_PATH - 8) { wsprintfA(p, "%s\\%s", dir, f.cFileName); kb += pg_sum(p, deep + 1); } } else kb += f.nFileSizeHigh * 4194304.0 + f.nFileSizeLow / 1024.0; } while (FindNextFileA(h, &f));
    FindClose(h); return kb;
}
static unsigned long pg_net(const char *d, unsigned long need)          /* what is still missing there */
{
    static char last[MAX_PATH]; static unsigned long have; char lg[MAX_PATH], c[MAX_PATH]; int n; rex_strlcpy(c, d, MAX_PATH); n = lstrlenA(c); while (n > 3 && (c[n - 1] == '\\' || c[n - 1] == ' ')) c[--n] = 0;
    if (lstrcmpiA(last, c)) { rex_strlcpy(last, c, MAX_PATH); rex_path_join(c, UNINST_LOG, lg, MAX_PATH); have = GetFileAttributesA(lg) == 0xFFFFFFFFUL ? 0 : (unsigned long)(pg_sum(c, 0) * 0.95); }
    return need > have + need / 20 ? need - have : need / 20;
}
static void pg_roomline(void)
{
    char d[MAX_PATH], a[24], b[24], s[120]; unsigned long f;
    GetWindowTextA(pg_dir, d, MAX_PATH);
    f = pg_free(d); pg_kb(pg_net(d, pg_need), a);
    if (f == 0xFFFFFFFFUL) lstrcpyA(b, "-"); else pg_kb(f, b);
    wsprintfA(s, "%s\n%s", a, b);
    SetWindowTextA(pg_room, s);
}

/* ---- "Browse": the folders of a drive in a list box (LB_DIR: every Windows has it) ---- */
static struct { HWND w, list, path; int ret; char cur[MAX_PATH]; } pgb;
static void pgb_fill(void)
{
    char pat[MAX_PATH + 4];
    SendMessageA(pgb.list, LB_RESETCONTENT, 0, 0);
    rex_path_join(pgb.cur, "*.*", pat, MAX_PATH);
    SendMessageA(pgb.list, LB_DIR, DDL_DIRECTORY | DDL_DRIVES | DDL_EXCLUSIVE, (LPARAM)pat);
    SetWindowTextA(pgb.path, pgb.cur);
}
static void pgb_into(void)
{
    char s[MAX_PATH], old[MAX_PATH]; int i = (int)SendMessageA(pgb.list, LB_GETCURSEL, 0, 0), n;
    if (i < 0) return;
    if (SendMessageA(pgb.list, LB_GETTEXTLEN, i, 0) >= MAX_PATH) return;
    SendMessageA(pgb.list, LB_GETTEXT, i, (LPARAM)s);
    rex_strlcpy(old, pgb.cur, MAX_PATH); n = lstrlenA(s);
    if (s[0] == '[' && s[1] == '-') { pgb.cur[0] = s[2]; pgb.cur[1] = ':'; pgb.cur[2] = '\\'; pgb.cur[3] = 0; CharUpperA(pgb.cur); }
    else if (s[0] == '[' && n > 2) {
        s[n - 1] = 0;
        if (!lstrcmpA(s + 1, "..")) { rex_dirname(old, pgb.cur, MAX_PATH); if (lstrlenA(pgb.cur) == 2) lstrcatA(pgb.cur, "\\"); }
        else if (lstrlenA(old) + n < MAX_PATH) rex_path_join(old, s + 1, pgb.cur, MAX_PATH);
    } else return;
    if (GetFileAttributesA(pgb.cur) == 0xFFFFFFFFUL) { MessageBeep(0); rex_strlcpy(pgb.cur, old, MAX_PATH); return; }      /* (no disk in the drive) */
    pgb_fill();
}
static LRESULT CALLBACK pgb_proc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    if (m == WM_COMMAND) {
        if (LOWORD(wp) == PG_DIR && HIWORD(wp) == LBN_DBLCLK) { pgb_into(); return 0; }
        if (LOWORD(wp) == IDOK && HIWORD(wp) == BN_CLICKED) { if (GetFocus() == pgb.list && SendMessageA(pgb.list, LB_GETCURSEL, 0, 0) >= 0) pgb_into(); else pgb.ret = 1; return 0; }
        if (LOWORD(wp) == IDCANCEL && HIWORD(wp) == BN_CLICKED) { pgb.ret = 0; return 0; }
    }
    if (m == WM_CTLCOLORSTATIC) return SendMessageA(wiz.w, m, wp, lp);
    if (m == DM_GETDEFID) return MAKELONG(IDOK, DC_HASDEFID);
    if (m == WM_CLOSE) { pgb.ret = 0; return 0; }
    return DefWindowProcA(w, m, wp, lp);
}
static int pg_browse(char *dir)
{
    WNDCLASSA wc; RECT r, o; HWND c[5]; int i, w, h; MSG m; HINSTANCE inst = GetModuleHandleA(NULL); char p[MAX_PATH];
    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = pgb_proc; wc.hInstance = inst; wc.lpszClassName = "RexBrowse"; wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(ULONG_PTR)(COLOR_BTNFACE + 1);
    RegisterClassA(&wc);
    rex_strlcpy(pgb.cur, dir, MAX_PATH);
    while (lstrlenA(pgb.cur) > 3 && GetFileAttributesA(pgb.cur) == 0xFFFFFFFFUL) { rex_dirname(pgb.cur, p, MAX_PATH); if (lstrlenA(p) == 2) lstrcatA(p, "\\"); rex_strlcpy(pgb.cur, p, MAX_PATH); }
    if (GetFileAttributesA(pgb.cur) == 0xFFFFFFFFUL) { GetWindowsDirectoryA(pgb.cur, MAX_PATH); pgb.cur[3] = 0; }
    r.left = r.top = 0; r.right = WS_(300); r.bottom = WS_(250);
    AdjustWindowRect(&r, WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_DLGFRAME, FALSE); w = r.right - r.left; h = r.bottom - r.top;
    GetWindowRect(wiz.w, &o);
    pgb.w = CreateWindowA("RexBrowse", "Choose Folder", WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_DLGFRAME, (o.left + o.right - w) / 2, (o.top + o.bottom - h) / 2, w, h, wiz.w, NULL, inst, NULL);
    if (!pgb.w) return 0;
#define PGB(cls, t, st, id, x, y, ww, hh) CreateWindowA(cls, t, WS_CHILD | WS_VISIBLE | (st), WS_(x), WS_(y), WS_(ww), WS_(hh), pgb.w, (HMENU)(ULONG_PTR)(id), inst, NULL)
    c[0] = PGB("STATIC", "Open a folder or drive with a double-click:", SS_LEFT, 0, 12, 10, 276, 16);
    c[1] = pgb.path = PGB("STATIC", "", SS_LEFT | SS_NOPREFIX, 0, 12, 28, 276, 16);
    c[2] = pgb.list = PGB("LISTBOX", "", WS_TABSTOP | WS_BORDER | WS_VSCROLL | LBS_NOTIFY | LBS_SORT, PG_DIR, 12, 48, 276, 154);
    c[3] = PGB("BUTTON", "OK", WS_TABSTOP | BS_DEFPUSHBUTTON, IDOK, 128, 216, 75, 23);
    c[4] = PGB("BUTTON", "Cancel", WS_TABSTOP | BS_PUSHBUTTON, IDCANCEL, 213, 216, 75, 23);
#undef PGB
    for (i = 0; i < 5; i++) if (c[i]) SendMessageA(c[i], WM_SETFONT, (WPARAM)wiz.f, 0);
    pgb_fill();
    EnableWindow(wiz.w, FALSE); ShowWindow(pgb.w, SW_SHOWNORMAL); SetFocus(pgb.list);
    pgb.ret = 2;
    while (pgb.ret == 2 && GetMessageA(&m, NULL, 0, 0) > 0)
        if (!IsDialogMessageA(pgb.w, &m)) { TranslateMessage(&m); DispatchMessageA(&m); }
    EnableWindow(wiz.w, TRUE); DestroyWindow(pgb.w); SetForegroundWindow(wiz.w);
    if (pgb.ret != 1) return 0;
    rex_strlcpy(dir, pgb.cur, MAX_PATH);
    return 1;
}

/* ---- the pages ------------------------------------------------------------ */
static int pg_cb(int id, int code)
{
    if (id == PG_YES || id == PG_NO) { if (code == BN_CLICKED) { pg_agreed = id == PG_YES; EnableWindow(wiz.next, pg_agreed); } }
    else if (id == PG_DIR && code == EN_CHANGE) pg_roomline();
    else if (id == PG_BROWSE && code == BN_CLICKED) {
        char d[MAX_PATH], tail[MAX_PATH], cur[MAX_PATH];
        GetWindowTextA(pg_dir, d, MAX_PATH); rex_strlcpy(cur, d, MAX_PATH);
        rex_strlcpy(tail, rex_basename(cur), MAX_PATH);
        if (pg_browse(d)) {                                             /* the program's own folder below the one chosen */
            if (*tail && lstrcmpiA(rex_basename(d), tail) && lstrlenA(d) + lstrlenA(tail) + 2 < MAX_PATH) { rex_path_join(d, tail, cur, MAX_PATH); rex_strlcpy(d, cur, MAX_PATH); }
            SetWindowTextA(pg_dir, d);
        }
        SetFocus(pg_dir);
    }
    return 0;
}
static int pg_sure(void)
{
    return MessageBoxA(wiz.w, "Setup is not finished. If you leave it now, nothing is installed.\n\nLeave Setup?", REX_NAME " - Setup", MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) == IDYES;
}
/* a text file for an edit control: line ends are CR LF there */
static char *pg_text(const char *file)
{
    HANDLE h = CreateFileA(file, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); DWORD n, got = 0, i, j = 0; char *a, *b;
    if (h == INVALID_HANDLE_VALUE) return NULL;
    n = GetFileSize(h, NULL); if (n > 60000) n = 60000;
    a = (char *)malloc(n + 1); b = (char *)malloc(2 * n + 1);
    if (!a || !b || !ReadFile(h, a, n, &got, NULL)) got = 0;
    CloseHandle(h);
    if (!got) { free(a); free(b); return NULL; }
    for (i = 0; i < got && j < 63000; i++) { if (a[i] == '\n' && (!i || a[i - 1] != '\r')) b[j++] = '\r'; if (a[i] != '\f' && a[i]) b[j++] = a[i]; }
    b[j] = 0; free(a);
    return b;
}
/* The program is there already: 1 install over it, 0 leave, 2 the uninstaller has been started */
static int pg_there(const char *dir, const char *name)
{
    char lg[MAX_PATH], un[MAX_PATH], s[400], cmd[2 * MAX_PATH + 8]; int r; HWND a, b; STARTUPINFOA si; PROCESS_INFORMATION pi;
    rex_path_join(dir, UNINST_LOG, lg, MAX_PATH); rex_path_join(dir, "REXUNINS.EXE", un, MAX_PATH);
    if (!wiz.w || GetFileAttributesA(lg) == 0xFFFFFFFFUL || GetFileAttributesA(un) == 0xFFFFFFFFUL) return 1;
    for (;;) {
        wsprintfA(s, "%.70s is installed on this computer.", name);
        wiz_page(WIZ_INNER, "Program Maintenance", s);
        wsprintfA(s, "Folder: %s", dir);
        wiz_ctl("STATIC", s, SS_LEFT | SS_NOPREFIX, 0, 16, 74, 471, 16);
        a = wiz_ctl("BUTTON", "&Update or repair", WS_TABSTOP | WS_GROUP | BS_AUTORADIOBUTTON, PG_YES, 16, 108, 460, 18);
        wiz_ctl("STATIC", "Installs all files anew. Settings and programs stay as they are.", SS_LEFT, 0, 34, 128, 440, 16);
        b = wiz_ctl("BUTTON", "&Remove", BS_AUTORADIOBUTTON, PG_NO, 16, 162, 460, 18);
        wiz_ctl("STATIC", "Starts the uninstaller.", SS_LEFT, 0, 34, 182, 440, 16);
        SendMessageA(a, BM_SETCHECK, 1, 0);
        wiz_buttons(NULL, "&Next >", "Cancel");
        r = wiz_run(a, NULL);
        if (r == 0) { if (pg_sure()) return 0; continue; }
        if (!(SendMessageA(b, BM_GETCHECK, 0, 0) & 1)) return 1;
        wsprintfA(cmd, "\"%s\" \"%s\"", un, lg);
        ZeroMemory(&si, sizeof si); si.cb = sizeof si;
        if (!CreateProcessA(un, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { MessageBoxA(wiz.w, "The uninstaller could not be started.", REX_NAME " - Setup", MB_OK | MB_ICONERROR); continue; }
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
        return 2;
    }
}
/* welcome and licence.  1: go on, 0: leave */
static int pg_first(const char *srcdir, const char *name, const char *ver, int at)
{
    char t[96], s[1000], lic[MAX_PATH], *tx; int r; HWND e, y;
    wsprintfA(t, "%.70s - Setup", name);
    if (!wiz_open(t)) return 1;                                         /* (nobody to ask: as with /Q) */
    rex_path_join(srcdir, "LICENSE.TXT", lic, MAX_PATH);
    for (;;) {
        if (at == 0) {
            wsprintfA(t, "Welcome to the Setup of %.60s", name);
            wsprintfA(s, "Setup installs %.80s %.40s on this computer.\n\n"
                         "Close the programs you started with RetroExtender before you go on; files in use cannot be replaced.\n\n"
                         "The files of Windows are not changed, and everything can be removed again with the uninstaller.\n\n\n"
                         "Choose Next to go on, or Cancel to leave Setup.", name, ver);
            wiz_page(WIZ_COVER, t, s); wiz_buttons(NULL, "&Next >", "Cancel");
            r = wiz_run(NULL, NULL);
            if (r == 0) { if (pg_sure()) return 0; continue; }
            at = 1;
        }
        tx = pg_text(lic);
        if (!tx) return 1;
        wiz_page(WIZ_INNER, "Licence Agreement", "Please read the licence. Page Down shows the rest of it.");
        e = wiz_ctl("EDIT", "", WS_TABSTOP | WS_BORDER | WS_VSCROLL | ES_MULTILINE | ES_READONLY, PG_EDIT, 16, 66, 471, 180);
        SendMessageA(e, EM_LIMITTEXT, 0xFFFE, 0); SetWindowTextA(e, tx); free(tx);
        y = wiz_ctl("BUTTON", "I &accept the terms of the licence", WS_TABSTOP | WS_GROUP | BS_AUTORADIOBUTTON, PG_YES, 16, 254, 400, 18);
        wiz_ctl("BUTTON", "I &do not accept them", BS_AUTORADIOBUTTON, PG_NO, 16, 274, 400, 18);
        CheckRadioButton(wiz.w, PG_YES, PG_NO, pg_agreed ? PG_YES : PG_NO);
        wiz_buttons("< &Back", "&Next >", "Cancel"); EnableWindow(wiz.next, pg_agreed);
        r = wiz_run(pg_agreed ? y : e, pg_cb);
        if (r == 1) return 1;
        if (r < 0) { at = 0; continue; }
        if (pg_sure()) return 0;
    }
}
/* folder and summary.  1: install, 0: leave, -1: back to the licence */
static int pg_second(char *instdir, const char *name, const char *group, unsigned long need, int explorer)
{
    char d[MAX_PATH], s[1400], a[24], b[24]; int r, at = 0; unsigned long f; HWND e;
    if (!wiz.w) return 1;
    pg_need = need;
    for (;;) {
        if (at == 0) {
            wiz_page(WIZ_INNER, "Destination Folder", "Where shall the files go?");
            wsprintfA(s, "Setup installs %.80s in this folder. To take another one, write its name or choose Browse.", name);
            wiz_ctl("STATIC", s, SS_LEFT | SS_NOPREFIX, 0, 16, 74, 471, 30);
            pg_dir = wiz_ctl("EDIT", instdir, WS_TABSTOP | WS_BORDER | ES_AUTOHSCROLL, PG_DIR, 16, 112, 380, 21);
            SendMessageA(pg_dir, EM_LIMITTEXT, MAX_PATH - 40, 0);
            wiz_ctl("BUTTON", "B&rowse...", WS_TABSTOP | BS_PUSHBUTTON, PG_BROWSE, 408, 111, 79, 23);
            wiz_ctl("STATIC", "Space required:\nSpace available:", SS_LEFT, 0, 16, 150, 110, 34);
            pg_room = wiz_ctl("STATIC", "", SS_LEFT, PG_ROOM, 128, 150, 200, 34); pg_roomline();
            pg_desk = NULL;
            if (explorer) {
                pg_desk = wiz_ctl("BUTTON", "Create a &shortcut on the Desktop", WS_TABSTOP | BS_AUTOCHECKBOX, PG_DESK, 16, 206, 400, 18);
                SendMessageA(pg_desk, BM_SETCHECK, g_desktop, 0);
            }
            wiz_buttons("< &Back", "&Next >", "Cancel");
            r = wiz_run(NULL, pg_cb);
            GetWindowTextA(pg_dir, d, MAX_PATH);
            if (pg_desk) g_desktop = (int)SendMessageA(pg_desk, BM_GETCHECK, 0, 0) & 1;
            if (r == 0) { rex_strlcpy(instdir, d, MAX_PATH); if (pg_sure()) return 0; continue; }
            if (r < 0) { rex_strlcpy(instdir, d, MAX_PATH); return -1; }
            {   int n = lstrlenA(d); while (n > 3 && (d[n - 1] == '\\' || d[n - 1] == ' ')) d[--n] = 0; }
            rex_strlcpy(instdir, d, MAX_PATH);
            if (!pg_drive_ok(d)) { MessageBoxA(wiz.w, "Please give the folder with its drive, for example C:\\REXAPPS\\REX, on a disk that can be written.", REX_NAME " - Setup", MB_OK | MB_ICONEXCLAMATION); continue; }
            f = pg_free(d);
            {   unsigned long net = pg_net(d, need);
                if (f < net) {
                    pg_kb(net, a); pg_kb(f, b);
                    wsprintfA(s, "The drive %c: has not enough free space: %s are needed, %s are free.\n\nChoose another drive.", d[0], a, b);
                    MessageBoxA(wiz.w, s, REX_NAME " - Setup", MB_OK | MB_ICONEXCLAMATION); continue;
                } }
            at = 1;
        }
        wiz_page(WIZ_INNER, "Ready to Install", "Setup has all it needs to know.");
        wiz_ctl("STATIC", "Choose Install to begin, or Back to change something.", SS_LEFT, 0, 16, 74, 471, 16);
        wsprintfA(s, "Destination folder:\r\n    %s\r\n\r\n%s\r\n    %.80s\r\n\r\n%s", instdir, explorer ? "Start menu folder:" : "Program Manager group:", group,
                  !explorer ? "" : g_desktop ? "Desktop:\r\n    a shortcut" : "Desktop:\r\n    no shortcut");
        e = wiz_ctl("EDIT", s, WS_TABSTOP | WS_BORDER | WS_VSCROLL | ES_MULTILINE | ES_READONLY, PG_EDIT, 16, 100, 471, 180); wiz_nobar(e);
        wiz_buttons("< &Back", "&Install", "Cancel");
        r = wiz_run(NULL, NULL);
        if (r > 0) return 1;
        if (r < 0) { at = 0; continue; }
        if (pg_sure()) return 0;
    }
}
/* the last page; manual: a text file to offer, or NULL */
static void pg_last(const char *name, const char *text, const char *manual)
{
    char t[96]; HWND c = NULL;
    wsprintfA(t, "%.70s is installed", name);
    wiz_page(WIZ_COVER, t, text);
    if (manual && GetFileAttributesA(manual) != 0xFFFFFFFFUL)
        c = wiz_ctl("BUTTON", "Show the &manual", WS_TABSTOP | BS_AUTOCHECKBOX, PG_SHOW, 174, 266, 300, 18);
    wiz_buttons("", "&Finish", "");
    wiz_run(NULL, NULL);
    if (c && (SendMessageA(c, BM_GETCHECK, 0, 0) & 1)) {
        char cmd[MAX_PATH + 24]; STARTUPINFOA si; PROCESS_INFORMATION pi;
        const char *q = strchr(manual, ' ') ? "\"" : "";                 /* (Notepad of Windows 9x takes no file over 64 KB; Write of NT 3.x asks about a conversion) */
        wsprintfA(cmd, "%s %s%s%s", (GetVersion() & 0x80000000UL) ? "WRITE.EXE" : "NOTEPAD.EXE", q, manual, q);
        ZeroMemory(&si, sizeof si); si.cb = sizeof si;
        if (CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
    }
    wiz_close();
}
#endif
