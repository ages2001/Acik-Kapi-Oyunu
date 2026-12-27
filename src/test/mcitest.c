/*
 * mcitest.c - MCITEST: a list of MCI commands, carried out and judged
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   MCITEST SCRIPT.TXT [LOG.TXT]
 *
 * One command a line, as mciSendString takes it; %w is the handle of the
 * program's own window (320x240).  A command has to succeed, unless
 *
 *   !296 open ...            it has to fail with this number (!* with any)
 *
 * and between them:
 *   ; text                   a remark, copied into the log
 *   = TEXT                   what the last command answered
 *   ~ VALUE DIFF             ... a number, this far from VALUE at most
 *   > VALUE   < VALUE        ... a number above, below it
 *   @keep, @same DIFF        ... is kept; is still the kept number, give or take DIFF
 *   @wait MS                 messages are answered meanwhile
 *   @end [MS]                until MM_MCINOTIFY comes (60 s, or MS)
 *   @note N                  the last MM_MCINOTIFY was N (1 successful, 2 superseded, 4 aborted, 8 failure), and is forgotten
 *   @signals N               so many MM_MCISIGNAL came since the last time (a number, or -1: how many is only said)
 *   @shot FILE.BMP           what the program's window shows
 *   @hdc ALIAS FILE.BMP      "update ALIAS hdc" into a picture of 320x240
 *   @size W H                the window's client area
 *   @show N                  ShowWindow
 *   @open TYPE FILE ALIAS    by mciSendCommandW, TYPE a name, a number, or - for none; ALIAS as well
 *   @opena TYPE FILE ALIAS   by mciSendCommandA
 *   @kill                    the window is destroyed (and made again by the next @size)
 *
 * Exit code: how many lines were wrong.
 */
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef MM_MCISIGNAL
#define MM_MCISIGNAL 0x3CB
#endif
static FILE *g_log; static DWORD g_t0; static HWND g_w; static int g_note, g_signals, g_bad, g_line; static long g_kept; static char g_r[400];
static void say(const char *f, ...)
{
    char b[900]; va_list a; int n = sprintf(b, "%7lu ", GetTickCount() - g_t0);
    va_start(a, f); _vsnprintf(b + n, sizeof b - n - 2, f, a); va_end(a); b[sizeof b - 2] = 0;
    printf("%s\n", b); fflush(stdout);
    if (g_log) { fprintf(g_log, "%s\n", b); fflush(g_log); }
}
static void bad(const char *f, ...)
{
    char b[600]; va_list a; va_start(a, f); _vsnprintf(b, sizeof b - 1, f, a); va_end(a); b[sizeof b - 1] = 0;
    g_bad++; say("  *** line %d WRONG: %s", g_line, b);
}
static LRESULT CALLBACK wproc(HWND w, UINT m, WPARAM a, LPARAM b)
{
    if (m == MM_MCINOTIFY) { g_note = (int)a; say("  MM_MCINOTIFY %lu", (DWORD)a); return 0; }
    if (m == MM_MCISIGNAL) { if (++g_signals <= 6) say("  MM_MCISIGNAL %lu %lu", (DWORD)a, (DWORD)b); return 0; }
    if (m == WM_CLOSE) return 0;
    return DefWindowProcA(w, m, a, b);
}
static void window(int w, int h)
{
    static int reg; RECT rc;
    if (!reg) {
        WNDCLASSA wc; memset(&wc, 0, sizeof wc); wc.lpfnWndProc = wproc; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = "MCITEST"; wc.hbrBackground = GetStockObject(GRAY_BRUSH); wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        RegisterClassA(&wc); reg = 1;
    }
    rc.left = rc.top = 0; rc.right = w; rc.bottom = h; AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, FALSE);
    if (g_w) SetWindowPos(g_w, NULL, 0, 0, rc.right - rc.left, rc.bottom - rc.top, SWP_NOMOVE | SWP_NOZORDER);
    else {
        g_w = CreateWindowA("MCITEST", "MCITEST", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, 60, 40, rc.right - rc.left, rc.bottom - rc.top, NULL, NULL, GetModuleHandleA(NULL), NULL);
        ShowWindow(g_w, SW_SHOWNORMAL); SetForegroundWindow(g_w);
    }
    UpdateWindow(g_w);
}
static void pump(DWORD ms, int until_note)
{
    DWORD t = GetTickCount(); MSG m;
    do {
        while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageA(&m); }
        if (until_note && g_note) return;
        if (ms) Sleep(10);
    } while (GetTickCount() - t < ms);
}
static void save(const char *file, HDC from, int w, int h)
{
    struct { BITMAPINFOHEADER h; DWORD p[4]; } i; BITMAPFILEHEADER f; HDC dc = CreateCompatibleDC(from); HBITMAP b = CreateCompatibleBitmap(from, w, h), o = SelectObject(dc, b); BYTE *bits; FILE *k; DWORD n = (w * 3 + 3) / 4 * 4 * h;
    BitBlt(dc, 0, 0, w, h, from, 0, 0, SRCCOPY); SelectObject(dc, o);
    memset(&i, 0, sizeof i); i.h.biSize = sizeof i.h; i.h.biWidth = w; i.h.biHeight = h; i.h.biPlanes = 1; i.h.biBitCount = 24; bits = malloc(n);
    if (bits && GetDIBits(from, b, 0, h, bits, (BITMAPINFO *)&i, DIB_RGB_COLORS) == h && (k = fopen(file, "wb")) != NULL) {
        f.bfType = 0x4D42; f.bfOffBits = sizeof f + sizeof i.h; f.bfSize = f.bfOffBits + n; f.bfReserved1 = f.bfReserved2 = 0;
        fwrite(&f, sizeof f, 1, k); fwrite(&i.h, sizeof i.h, 1, k); fwrite(bits, n, 1, k); fclose(k); say("  %s: %dx%d", file, w, h);
    } else bad("no picture %s", file);
    if (bits) free(bits);
    DeleteObject(b); DeleteDC(dc);
}
static void shot(const char *file) { RECT r; HDC dc; pump(0, 0); GetClientRect(g_w, &r); dc = GetDC(g_w); save(file, dc, r.right, r.bottom); ReleaseDC(g_w, dc); }
static void result(MCIERROR x, const char *what, int want)      /* want: 0 to succeed, >0 this error, -1 any */
{
    char e[200]; e[0] = 0; if (x) mciGetErrorStringA(x, e, sizeof e);
    say("%s: %lu %s%s%s", what, x, g_r[0] ? "= " : "", g_r, e);
    if (want < 0 ? !x : (int)x != want) { if (want > 0) bad("%d was to come", want); else bad(want ? "an error was to come" : "no error was to come"); }
}
static void open_cmd(int wide, const char *type, const char *file, const char *alias, int want)
{
    MCI_OPEN_PARMSA a; MCI_OPEN_PARMSW w; WCHAR t[80], f[300], l[80]; DWORD fl = MCI_OPEN_ELEMENT; MCIERROR x; char s[300];
    memset(&a, 0, sizeof a); memset(&w, 0, sizeof w);
    a.lpstrElementName = (char *)file; MultiByteToWideChar(CP_ACP, 0, file, -1, f, 300); w.lpstrElementName = f;
    if (alias[0] != '-') { a.lpstrAlias = (char *)alias; MultiByteToWideChar(CP_ACP, 0, alias, -1, l, 80); w.lpstrAlias = l; fl |= MCI_OPEN_ALIAS; }
    if (type[0] >= '0' && type[0] <= '9') { a.lpstrDeviceType = (char *)atol(type); w.lpstrDeviceType = (WCHAR *)atol(type); fl |= MCI_OPEN_TYPE | MCI_OPEN_TYPE_ID; }
    else if (type[0] != '-') { a.lpstrDeviceType = (char *)type; MultiByteToWideChar(CP_ACP, 0, type, -1, t, 80); w.lpstrDeviceType = t; fl |= MCI_OPEN_TYPE; }
    x = wide ? mciSendCommandW(0, MCI_OPEN, fl, (DWORD)&w) : mciSendCommandA(0, MCI_OPEN, fl, (DWORD)&a);
    sprintf(g_r, "%u", wide ? w.wDeviceID : a.wDeviceID); if (x) g_r[0] = 0;
    sprintf(s, "MCI_OPEN%s %s, %s", wide ? "W" : "A", type, file); result(x, s, want);
}
int main(int argc, char **argv)
{
    static char line[600], cmd[700], a[4][300]; FILE *s = argc > 1 ? fopen(argv[1], "r") : NULL; int n, want; char *p, *q;
    if (argc > 2) g_log = fopen(argv[2], "w");
    g_t0 = GetTickCount();
    if (!s) { say("no script"); return 255; }
    say("MCITEST %s", argv[1]); window(320, 240);
    while (fgets(line, sizeof line, s)) {
        g_line++; n = strlen(line); while (n && (line[n - 1] == '\n' || line[n - 1] == '\r' || line[n - 1] == ' ')) line[--n] = 0;
        if (!n) continue;
        want = 0; p = line; pump(0, 0);
        if (*p == '!') { p++; if (*p == '*') { want = -1; p++; } else want = strtol(p, &p, 10); while (*p == ' ') p++; }
        for (n = 0; n < 4; n++) a[n][0] = 0;
        if (*p == ';') { say("%s", p); continue; }
        if (*p == '=') { for (p++; *p == ' '; p++) ; if (_stricmp(p, g_r)) bad("\"%s\" was to come", p); continue; }
        if (*p == '~') { long v = 0, d = 0; sscanf(p + 1, "%ld %ld", &v, &d); if (labs(atol(g_r) - v) > d || !g_r[0]) bad("%ld +- %ld was to come", v, d); continue; }
        if (*p == '>') { if (!g_r[0] || atol(g_r) <= atol(p + 1)) bad("more than %ld was to come", atol(p + 1)); continue; }
        if (*p == '<') { if (!g_r[0] || atol(g_r) >= atol(p + 1)) bad("less than %ld was to come", atol(p + 1)); continue; }
        if (*p == '@') {
            sscanf(p + 1, "%299s %299s %299s %299s", a[0], a[1], a[2], a[3]);
            if (!strcmp(a[0], "wait")) pump(atol(a[1]), 0);
            else if (!strcmp(a[0], "end")) { pump(a[1][0] ? atol(a[1]) : 60000, 1); if (!g_note) bad("no MM_MCINOTIFY"); }
            else if (!strcmp(a[0], "note")) { pump(50, 1); if (g_note != atoi(a[1])) bad("notification %d, not %s", g_note, a[1]); g_note = 0; }
            else if (!strcmp(a[0], "signals")) { pump(50, 0); say("  %d signals", g_signals); if (atoi(a[1]) >= 0 && g_signals != atoi(a[1])) bad("%s signals were to come", a[1]); g_signals = 0; }
            else if (!strcmp(a[0], "keep")) g_kept = atol(g_r);
            else if (!strcmp(a[0], "same")) { if (labs(atol(g_r) - g_kept) > atol(a[1])) bad("%ld was to come again", g_kept); }
            else if (!strcmp(a[0], "shot")) shot(a[1]);
            else if (!strcmp(a[0], "size")) window(atoi(a[1]), atoi(a[2]));
            else if (!strcmp(a[0], "show")) { ShowWindow(g_w, atoi(a[1])); pump(100, 0); }
            else if (!strcmp(a[0], "kill")) { DestroyWindow(g_w); g_w = NULL; pump(100, 0); }
            else if (!strcmp(a[0], "open") || !strcmp(a[0], "opena")) open_cmd(!a[0][4], a[1], a[2], a[3], want);
            else if (!strcmp(a[0], "hdc")) {
                HDC o = GetDC(NULL), dc = CreateCompatibleDC(o); HBITMAP b = CreateCompatibleBitmap(o, 320, 240), old = SelectObject(dc, b); RECT r; r.left = r.top = 0; r.right = 320; r.bottom = 240;
                FillRect(dc, &r, GetStockObject(GRAY_BRUSH)); sprintf(cmd, "update %s hdc %lu", a[1], (DWORD)dc); g_r[0] = 0;
                result(mciSendStringA(cmd, g_r, sizeof g_r, g_w), cmd, want); save(a[2], dc, 320, 240);
                SelectObject(dc, old); DeleteObject(b); DeleteDC(dc); ReleaseDC(NULL, o);
            }
            else bad("unknown: %s", p);
            continue;
        }
        for (q = cmd; *p && q < cmd + sizeof cmd - 40; p++) if (p[0] == '%' && p[1] == 'w') { q += sprintf(q, "%lu", (DWORD)g_w); p++; } else *q++ = *p;
        *q = 0; g_r[0] = 0;
        result(mciSendStringA(cmd, g_r, sizeof g_r, g_w), cmd, want);
    }
    fclose(s); mciSendStringA("close all", NULL, 0, NULL); pump(100, 0);
    say(g_bad ? "MCITEST %d WRONG" : "MCITEST OK", g_bad);
    if (g_log) fclose(g_log);
    return g_bad;
}
