/*
 * RetroExtender - the host of a pseudo console (REXNONE.EXE /PTY <name>)
 *
 * Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 as published
 * by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
 * for more details.
 *
 * Windows 10 (1809) lets a program be the screen and the keyboard of a console
 * itself: CreatePseudoConsole takes a pipe to read keys from and one to write
 * the screen to, both as a terminal's character sequences.  Visual Studio
 * Code's terminal and other terminal windows of today are made with it.  The
 * systems before have one console window, and what is in it can be read.
 *
 * This program owns such a console, with its window hidden.  REXSHIM
 * (shimapi369.c) starts it for CreatePseudoConsole, and the programs that are
 * to run in the pseudo console are started from here, so that the console is
 * theirs as well.  The part of the screen buffer the window shows is read
 * again and again; what is different from the last time goes to the pipe as
 * sequences.  The buffer is far longer than the window: lines that have gone
 * up out of the window between two looks are still there and are sent as well,
 * so the terminal's own list of past lines is complete.  Before the buffer's
 * end is reached its contents are moved up, at a moment when nothing changes.
 *
 * What comes from the other pipe is turned into key events, and Ctrl+C into
 * the console's signal.
 *
 * What is lost: more lines at once than the buffer has below the window (the
 * last screen is right again); 16 colours, as the console has them; mouse
 * events; the shapes of the cursor.
 */
#include <windows.h>
#include <string.h>
#include <stdlib.h>
#include "rexpty.h"

#define PAST 1000                               /* lines of the buffer besides the window's */
#define MAXC 500
#define MAXR 200
static REXPTY *P; static HANDLE g_out, g_con = INVALID_HANDLE_VALUE, g_in, g_kick; static HWND g_wnd; static int g_nt;
static int g_c, g_r;                            /* the terminal's size */
static CHAR_INFO *g_scr, *g_new;                /* what the terminal shows (g_r lines of g_c cells); what the console has */
static int g_top;                               /* the line of the buffer the terminal's first line stands for */
static int g_cx = -1, g_cy = -1, g_vis = 1, g_attr = -1, g_begun, g_bad;
static HANDLE g_kids[32]; static int g_nkids;

/* ---- to the terminal ------------------------------------------------------ */
static char g_o[8192]; static int g_n;
static void flush(void) { DWORD k; int at = 0; while (at < g_n && !g_bad) { if (!WriteFile(g_out, g_o + at, (DWORD)(g_n - at), &k, NULL) || !k) g_bad = 1; else at += (int)k; } g_n = 0; }
static void put(const char *s, int n) { while (n > 0) { int k = (int)sizeof g_o - g_n; if (k > n) k = n; memcpy(g_o + g_n, s, (size_t)k); g_n += k; s += k; n -= k; if (g_n == (int)sizeof g_o) flush(); } }
static void puts_(const char *s) { put(s, lstrlenA(s)); }
static void putw(WCHAR c)
{
    static const WCHAR low[32] = { ' ', 0x263A, 0x263B, 0x2665, 0x2666, 0x2663, 0x2660, 0x2022, 0x25D8, 0x25CB, 0x25D9, 0x2642, 0x2640, 0x266A, 0x266B, 0x263C, 0x25BA, 0x25C4, 0x2195, 0x203C, 0x00B6, 0x00A7, 0x25AC, 0x21A8, 0x2191, 0x2193, 0x2192, 0x2190, 0x221F, 0x2194, 0x25B2, 0x25BC };
    char b[3]; int n = 0;
    if (c < 32) c = low[c]; else if (c == 127) c = 0x2302;
    if (c < 0x80) b[n++] = (char)c;
    else if (c < 0x800) { b[n++] = (char)(0xC0 | (c >> 6)); b[n++] = (char)(0x80 | (c & 63)); }
    else { b[n++] = (char)(0xE0 | (c >> 12)); b[n++] = (char)(0x80 | ((c >> 6) & 63)); b[n++] = (char)(0x80 | (c & 63)); }
    put(b, n);
}
static void colour(int a)                       /* grey on black is the terminal's own pair of colours, black below is its own background */
{
    char s[40]; int f = a & 15, b = (a >> 4) & 15;
#define ANSI(x) ((((x) & 4) ? 1 : 0) | (((x) & 2) ? 2 : 0) | (((x) & 1) ? 4 : 0))
    a &= 0xFF; if (a == g_attr) return;
    g_attr = a; lstrcpyA(s, "\033[0");
    if (f != 7) wsprintfA(s + lstrlenA(s), ";%d", (f & 8 ? 90 : 30) + ANSI(f));
    else if (b) lstrcatA(s, ";37");
    if (b) wsprintfA(s + lstrlenA(s), ";%d", (b & 8 ? 100 : 40) + ANSI(b));
    lstrcatA(s, "m"); puts_(s);
}
static void at(int x, int y) { char s[24]; wsprintfA(s, "\033[%d;%dH", y + 1, x + 1); puts_(s); }
#define BLANK(c) ((c)->Char.UnicodeChar == ' ' && !((c)->Attributes & 0xF0))
#define SAME(a, b) ((a)->Char.UnicodeChar == (b)->Char.UnicodeChar && !(((a)->Attributes ^ (b)->Attributes) & 0x03FF))
/* one line: what is different in it.  fresh: the terminal has a blank line there */
static void line(const CHAR_INFO *n, CHAR_INFO *o, int y, int fresh)
{
    int a = 0, b = g_c - 1, e, i;
    if (fresh) for (i = 0; i < g_c; i++) { o[i].Char.UnicodeChar = ' '; o[i].Attributes = 7; }
    while (a < g_c && (SAME(n + a, o + a) || (BLANK(n + a) && BLANK(o + a)))) a++;
    if (a == g_c) return;
    while (b > a && (SAME(n + b, o + b) || (BLANK(n + b) && BLANK(o + b)))) b--;
    if (a && (n[a].Attributes & 0x200)) a--;                                /* not in the middle of a wide character */
    for (e = g_c; e > a && BLANK(n + e - 1); e--) ;                         /* from here on the line is empty */
    at(a, y);
    for (i = a; i <= b && i < e; i++) { if (n[i].Attributes & 0x200) continue; colour(n[i].Attributes); putw(n[i].Char.UnicodeChar); }
    if (b >= e) { colour(7); puts_("\033[K"); }
    memcpy(o, n, (size_t)g_c * sizeof *o);
}

/* ---- the console ------------------------------------------------------------ */
static int info(CONSOLE_SCREEN_BUFFER_INFO *i)            /* the buffer shown now: a program may have made its own */
{
    if (g_con != INVALID_HANDLE_VALUE) CloseHandle(g_con);
    g_con = CreateFileA("CONOUT$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    return g_con != INVALID_HANDLE_VALUE && GetConsoleScreenBufferInfo(g_con, i);
}
static void size(int c, int r)
{
    CONSOLE_SCREEN_BUFFER_INFO i; COORD b, big; SMALL_RECT w; int k;
    if (c < 2) c = 2; if (r < 1) r = 1; if (c > MAXC) c = MAXC; if (r > MAXR) r = MAXR;
    if (!info(&i)) return;
    big = GetLargestConsoleWindowSize(g_con);
    w.Left = 0; w.Top = i.srWindow.Top; w.Right = (SHORT)((c < big.X || !big.X ? c : big.X) - 1); w.Bottom = (SHORT)(w.Top + (r < big.Y || !big.Y ? r : big.Y) - 1);
    b.X = (SHORT)(c > i.dwSize.X ? c : i.dwSize.X); b.Y = (SHORT)(PAST + r > i.dwSize.Y ? PAST + r : i.dwSize.Y);        /* first at least as large as both windows, */
    SetConsoleScreenBufferSize(g_con, b);
    if (w.Bottom >= b.Y) { w.Top = (SHORT)(w.Top - (w.Bottom - b.Y + 1)); w.Bottom = (SHORT)(b.Y - 1); if (w.Top < 0) w.Top = 0; }
    SetConsoleWindowInfo(g_con, TRUE, &w);
    b.X = (SHORT)c; b.Y = (SHORT)(PAST + r); SetConsoleScreenBufferSize(g_con, b);                                        /* then what it is to be */
    if (g_scr) HeapFree(GetProcessHeap(), 0, g_scr); if (g_new) HeapFree(GetProcessHeap(), 0, g_new);
    g_c = c; g_r = r; k = c * r * (int)sizeof(CHAR_INFO);
    g_scr = (CHAR_INFO *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (DWORD)k); g_new = (CHAR_INFO *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (DWORD)k);
    if (!g_scr || !g_new) g_bad = 1;
}
/* lines y .. y+n-1 of the buffer, g_c cells each (blank where the buffer is narrower or at its end) */
static void grab(int y, int n, CHAR_INFO *to, const CONSOLE_SCREEN_BUFFER_INFO *i)
{
    int step = 14000 / (g_c * (int)sizeof(CHAR_INFO)), k, x, h; if (step < 1) step = 1;
    for (k = 0; k < n * g_c; k++) { to[k].Char.UnicodeChar = ' '; to[k].Attributes = 7; }
    for (k = 0; k < n; k += step) {
        COORD s, z; SMALL_RECT r; BOOL ok;
        h = n - k < step ? n - k : step; if (y + k + h > i->dwSize.Y) h = i->dwSize.Y - y - k; if (h <= 0) break;
        s.X = (SHORT)g_c; s.Y = (SHORT)h; z.X = z.Y = 0; r.Left = 0; r.Top = (SHORT)(y + k); r.Right = (SHORT)((g_c < i->dwSize.X ? g_c : i->dwSize.X) - 1); r.Bottom = (SHORT)(y + k + h - 1);
        ok = g_nt && ReadConsoleOutputW(g_con, to + k * g_c, s, z, &r);
        if (!ok && ReadConsoleOutputA(g_con, to + k * g_c, s, z, &r)) for (x = 0; x < h * g_c; x++) { CHAR_INFO *q = to + k * g_c + x; char c = q->Char.AsciiChar; WCHAR w = (BYTE)c; if ((BYTE)c >= 0x80) MultiByteToWideChar(GetConsoleOutputCP(), 0, &c, 1, &w, 1); q->Char.UnicodeChar = w; }
    }
}
/* the lines above the terminal's first one go, before the buffer is full */
static void movedown(const CONSOLE_SCREEN_BUFFER_INFO *i)
{
    SMALL_RECT r; COORD to, c; CHAR_INFO f; SMALL_RECT w; int d = g_top;
    r.Left = 0; r.Top = (SHORT)d; r.Right = (SHORT)(i->dwSize.X - 1); r.Bottom = (SHORT)(i->dwSize.Y - 1); to.X = to.Y = 0; f.Char.UnicodeChar = ' '; f.Attributes = i->wAttributes;
    if (!(g_nt ? ScrollConsoleScreenBufferW(g_con, &r, NULL, to, &f) : ScrollConsoleScreenBufferA(g_con, &r, NULL, to, &f))) return;
    w = i->srWindow; w.Top = (SHORT)(w.Top - d); w.Bottom = (SHORT)(w.Bottom - d); SetConsoleWindowInfo(g_con, TRUE, &w);
    c = i->dwCursorPosition; c.Y = (SHORT)(c.Y - d); SetConsoleCursorPosition(g_con, c); g_top = 0;
}
/* one look.  1: something was different */
static int look(int quiet)
{
    CONSOLE_SCREEN_BUFFER_INFO i; CONSOLE_CURSOR_INFO ci; int top, k, n0, all = 0, y; static char title[256]; static int tick;
    if (!g_begun || !g_scr || !g_new || g_bad || !info(&i)) return 0;
    n0 = g_n;
    top = i.srWindow.Bottom - g_r + 1; if (top < 0) top = 0;                 /* (the window can be lower than the terminal: a small display) */
    if (g_cx < 0) { puts_("\033[?25l\033[2J\033[m\033[H"); g_attr = 7; g_vis = 0; g_top = top; for (k = 0; k < g_c * g_r; k++) { g_scr[k].Char.UnicodeChar = ' '; g_scr[k].Attributes = 7; } g_cx = g_cy = 0; }
    all = top != g_top;
    if (top < g_top) g_top = top;                                            /* cleared, or gone back: only what is there now */
    grab(g_top, g_r, g_new, &i);
#define HIDE() { if (g_vis) { puts_("\033[?25l"); g_vis = 0; } g_cx = -2; }
    for (y = 0; y < g_r; y++) if (memcmp(g_new + y * g_c, g_scr + y * g_c, (size_t)g_c * sizeof *g_new)) { int m = g_n; if (m + 64 > (int)sizeof g_o) flush(); HIDE() line(g_new + y * g_c, g_scr + y * g_c, y, 0); }
    while (g_top < top) {                                                    /* the text has gone up: line by line, the terminal keeps what leaves its screen */
        HIDE() colour(7); at(0, g_r - 1); puts_("\n"); memmove(g_scr, g_scr + g_c, (size_t)(g_r - 1) * g_c * sizeof *g_scr);
        g_top++; grab(g_top + g_r - 1, 1, g_new, &i); line(g_new, g_scr + (g_r - 1) * g_c, g_r - 1, 1);
    }
    if (!GetConsoleCursorInfo(g_con, &ci)) ci.bVisible = TRUE;
    k = i.dwCursorPosition.X < g_c ? i.dwCursorPosition.X : g_c - 1; y = i.dwCursorPosition.Y - g_top;
    if (y < 0 || y >= g_r) ci.bVisible = FALSE; else if (k != g_cx || y != g_cy) { at(k, y); g_cx = k; g_cy = y; }
    if (!ci.bVisible != !g_vis) { puts_(ci.bVisible ? "\033[?25h" : "\033[?25l"); g_vis = ci.bVisible != 0; }
    if (tick++ % 16 == 0) { char t[256]; t[0] = 0; if (GetConsoleTitleA(t, sizeof t) && lstrcmpA(t, title)) { WCHAR w[256]; int m = MultiByteToWideChar(CP_ACP, 0, t, -1, w, 256); lstrcpyA(title, t); puts_("\033]0;"); for (k = 0; k + 1 < m; k++) putw(w[k]); puts_("\007"); } }
    k = g_n != n0 || all; if (g_n) flush();
    if (g_top > PAST - 100 || (quiet && g_top > PAST / 2)) if (i.dwSize.Y > g_r + PAST / 2) movedown(&i);
    return k;
}

/* ---- keys --------------------------------------------------------------------- */
static void key(WORD vk, WCHAR ch, DWORD st)
{
    INPUT_RECORD r[2]; DWORD n; int i;
    memset(r, 0, sizeof r);
    for (i = 0; i < 2; i++) {
        KEY_EVENT_RECORD *k = &r[i].Event.KeyEvent;
        r[i].EventType = KEY_EVENT; k->bKeyDown = i == 0; k->wRepeatCount = 1; k->wVirtualKeyCode = vk; k->wVirtualScanCode = (WORD)MapVirtualKeyA(vk, 0); k->dwControlKeyState = st;
        if (g_nt) k->uChar.UnicodeChar = ch; else { char a = 0; if (ch) WideCharToMultiByte(GetConsoleCP(), 0, &ch, 1, &a, 1, NULL, NULL); k->uChar.AsciiChar = a; }
    }
    if (g_nt) WriteConsoleInputW(g_in, r, 2, &n); else WriteConsoleInputA(g_in, r, 2, &n);
}
static void typed(WCHAR c, DWORD st)
{
    WORD vk = 0; SHORT s;
    if (c == 3) { DWORD m; if (GetConsoleMode(g_in, &m) && (m & ENABLE_PROCESSED_INPUT)) { GenerateConsoleCtrlEvent(CTRL_C_EVENT, 0); return; } }
    if (c == '\r' || c == '\n') { key(VK_RETURN, '\r', st | (c == '\n' ? LEFT_CTRL_PRESSED : 0)); return; }
    if (c == 127) { key(VK_BACK, 8, st); return; }
    if (c == 8) { key(VK_BACK, 127, st | LEFT_CTRL_PRESSED); return; }
    if (c == '\t') { key(VK_TAB, '\t', st); return; }
    if (c == 27) { key(VK_ESCAPE, 27, st); return; }
    if (c == 0) { key('2', 0, st | LEFT_CTRL_PRESSED); return; }
    if (c < 27) { key((WORD)('A' + c - 1), c, st | LEFT_CTRL_PRESSED); return; }
    s = c < 0x100 ? VkKeyScanA((char)c) : (SHORT)-1;
    if (s != -1) { vk = (WORD)(s & 0xFF); if (s & 0x100) st |= SHIFT_PRESSED; if ((s & 0x600) == 0x600) st |= LEFT_CTRL_PRESSED | RIGHT_ALT_PRESSED; }
    key(vk, c, st);
}
static BYTE g_b[4096]; static int g_nb;
/* a sequence at p: the bytes it takes, 0: not all of it is here yet */
static int sequence(const BYTE *p, int n)
{
    int a[4], na = 0, i, f; DWORD st = 0; WORD vk = 0;
    static const struct { BYTE c; BYTE vk; } L[] = { { 'A', VK_UP }, { 'B', VK_DOWN }, { 'C', VK_RIGHT }, { 'D', VK_LEFT }, { 'H', VK_HOME }, { 'F', VK_END }, { 'P', VK_F1 }, { 'Q', VK_F2 }, { 'R', VK_F3 }, { 'S', VK_F4 }, { 'E', VK_CLEAR } };
    static const BYTE T[] = { 0, VK_HOME, VK_INSERT, VK_DELETE, VK_END, VK_PRIOR, VK_NEXT, VK_HOME, VK_END, 0, 0, VK_F1, VK_F2, VK_F3, VK_F4, VK_F5, 0, VK_F6, VK_F7, VK_F8, VK_F9, VK_F10, 0, VK_F11, VK_F12 };
    if (n < 2) return 0;
    if (p[1] != '[' && p[1] != 'O') { if (p[1] == 27) { typed(27, 0); return 1; } if (p[1] < 0x80) { typed((WCHAR)p[1], LEFT_ALT_PRESSED); return 2; } typed(27, 0); return 1; }
    memset(a, 0, sizeof a);
    for (i = 2; i < n && ((p[i] >= '0' && p[i] <= '9') || p[i] == ';' || p[i] == '?' || p[i] == '<'); i++) if (p[i] == ';') { if (na < 3) na++; } else if (p[i] <= '9') a[na] = a[na] * 10 + p[i] - '0';
    if (i >= n) return i > 32 ? n : 0;
    f = p[i++];
    if (na && a[1] > 1) { int m = a[1] - 1; if (m & 1) st |= SHIFT_PRESSED; if (m & 2) st |= LEFT_ALT_PRESSED; if (m & 4) st |= LEFT_CTRL_PRESSED; }
    if (f == 'M' || f == 'm' || f == 'R' && na || f == 'c' || f == 'n' || f == 'I' || f == 'O') { if (f == 'M' && i == 3) i += 3; return i > n ? 0 : i; }      /* the mouse, answers, the focus: nothing for the console */
    if (f == 'Z') { key(VK_TAB, '\t', SHIFT_PRESSED); return i; }
    if (f == '~' && a[0] >= 0 && a[0] < (int)sizeof T) vk = T[a[0]];
    else { int k; for (k = 0; k < (int)(sizeof L / sizeof L[0]); k++) if (L[k].c == f) vk = L[k].vk; }
    if (vk) key(vk, 0, st | (vk >= VK_PRIOR && vk <= VK_DELETE ? ENHANCED_KEY : 0));
    return i;
}
static void keys(int last)
{
    int i = 0, k; WCHAR w;
    while (i < g_nb) {
        const BYTE *p = g_b + i; int n = g_nb - i;
        if (*p == 27) { if ((k = sequence(p, n)) == 0) { if (!last && n < 40) break; typed(27, 0); k = 1; } i += k; continue; }
        if (*p < 0x80) { typed((WCHAR)*p, 0); i++; continue; }
        k = *p >= 0xF0 ? 4 : *p >= 0xE0 ? 3 : *p >= 0xC0 ? 2 : 1; if (n < k) { if (!last) break; k = n; }
        w = k == 2 ? (WCHAR)(((p[0] & 31) << 6) | (p[1] & 63)) : k == 3 ? (WCHAR)(((p[0] & 15) << 12) | ((p[1] & 63) << 6) | (p[2] & 63)) : (WCHAR)'?';
        typed(w, 0); i += k;
    }
    memmove(g_b, g_b + i, (size_t)(g_nb - i)); g_nb -= i;
}
static DWORD WINAPI reader(LPVOID v)
{
    DWORD k; (void)v;
    while (ReadFile((HANDLE)P->in, g_b + g_nb, sizeof g_b - (DWORD)g_nb, &k, NULL)) {
        g_nb += (int)k; keys(0);
        if (g_nb) { DWORD a = 0; Sleep(20); if (!PeekNamedPipe((HANDLE)P->in, NULL, 0, NULL, &a, NULL) || !a) keys(1); }     /* an Esc alone, not the beginning of a sequence */
        SetEvent(g_kick);
    }
    return 0;
}

/* ---- the programs in it --------------------------------------------------------- */
static void run(void)
{
    PROCESS_INFORMATION pi; union { STARTUPINFOA a; STARTUPINFOW w; } si; BYTE *d = P->data; BOOL ok; int i; DWORD fl = P->flags & ~(CREATE_NEW_CONSOLE | DETACHED_PROCESS | 0x08000000UL | 0x00080000UL);
#define AT(x) ((x) == 0xFFFFFFFFUL ? NULL : (void *)(d + (x)))
    memset(&si, 0, sizeof si); si.a.cb = sizeof si.a; si.a.dwFlags = P->siflags & STARTF_USESHOWWINDOW; si.a.wShowWindow = (WORD)P->show;
    if (P->std[0] || P->std[1] || P->std[2]) {
        si.a.dwFlags |= STARTF_USESTDHANDLES; si.a.hStdInput = P->std[0] ? (HANDLE)P->std[0] : GetStdHandle(STD_INPUT_HANDLE); si.a.hStdOutput = P->std[1] ? (HANDLE)P->std[1] : GetStdHandle(STD_OUTPUT_HANDLE); si.a.hStdError = P->std[2] ? (HANDLE)P->std[2] : GetStdHandle(STD_ERROR_HANDLE);
    }
    if (P->uenv) fl |= 0x400UL; else fl &= ~0x400UL;                         /* CREATE_UNICODE_ENVIRONMENT */
    SetLastError(0);
    ok = P->wide ? CreateProcessW((LPCWSTR)AT(P->app), (LPWSTR)AT(P->cmd), NULL, NULL, (si.a.dwFlags & STARTF_USESTDHANDLES) != 0, fl, AT(P->env), (LPCWSTR)AT(P->dir), &si.w, &pi)
                 : CreateProcessA((LPCSTR)AT(P->app), (LPSTR)AT(P->cmd), NULL, NULL, (si.a.dwFlags & STARTF_USESTDHANDLES) != 0, fl, AT(P->env), (LPCSTR)AT(P->dir), &si.a, &pi);
    P->werr = GetLastError();
    for (i = 0; i < 3; i++) if (P->std[i]) CloseHandle((HANDLE)P->std[i]);
    if (ok) {
        P->pid = pi.dwProcessId; P->tid = pi.dwThreadId; P->proc = (DWORD)pi.hProcess; P->thread = (DWORD)pi.hThread;
        for (i = 0; i < g_nkids; i++) if (WaitForSingleObject(g_kids[i], 0) == WAIT_OBJECT_0) { CloseHandle(g_kids[i]); g_kids[i--] = g_kids[--g_nkids]; }
        if (g_nkids < 32 && DuplicateHandle(GetCurrentProcess(), pi.hProcess, GetCurrentProcess(), &g_kids[g_nkids], 0, FALSE, DUPLICATE_SAME_ACCESS)) g_nkids++;
        if (!g_begun) { DWORD id; HANDLE t; g_begun = 1; if ((t = CreateThread(NULL, 0, reader, NULL, 0, &id)) != NULL) CloseHandle(t); }      /* (a pipe not connected yet would only say so before) */
    }
    P->ok = ok;
}
static BOOL WINAPI signal_(DWORD t) { return t == CTRL_C_EVENT || t == CTRL_BREAK_EVENT; }        /* the programs' business, not this one's */
static void finish(void)
{
    int i;
    GenerateConsoleCtrlEvent(CTRL_BREAK_EVENT, 0); Sleep(100);              /* ends what does not handle it, also programs started by the first one */
    for (i = 0; i < g_nkids; i++) TerminateProcess(g_kids[i], 0);
    ExitProcess(0);
}
int rexpty_main(const char *name)
{
    char n[64]; HANDLE m, h[5], a; CONSOLE_SCREEN_BUFFER_INFO i; int k, busy = 0; DWORD last = 0, now, ms; static const char L[] = "qsckp";
    if (lstrlenA(name) > 60 || !(m = OpenFileMappingA(FILE_MAP_READ | FILE_MAP_WRITE, FALSE, name)) || !(P = (REXPTY *)MapViewOfFile(m, FILE_MAP_READ | FILE_MAP_WRITE, 0, 0, 0)) || P->magic != PTY_MAGIC) return 1;
    wsprintfA(n, "%sa", name); a = OpenEventA(EVENT_MODIFY_STATE, FALSE, n); if (!a) return 1;
    for (k = 0; k < 3; k++) { wsprintfA(n, "%s%c", name, L[k]); if (!(h[k] = OpenEventA(SYNCHRONIZE, FALSE, n))) { P->err = GetLastError(); P->state = 2; SetEvent(a); return 1; } }
    g_nt = !(GetVersion() & 0x80000000UL); g_out = (HANDLE)P->out; h[3] = g_kick = CreateEventA(NULL, FALSE, FALSE, NULL); h[4] = (HANDLE)P->parent;
    g_in = CreateFileA("CONIN$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    SetConsoleCtrlHandler(signal_, TRUE);
    if (g_in == INVALID_HANDLE_VALUE || !info(&i)) { P->err = GetLastError(); P->state = 2; SetEvent(a); return 1; }
    SetConsoleTitleA(name); for (k = 0; k < 20 && !(g_wnd = FindWindowA(NULL, name)); k++) Sleep(10);
    if (g_wnd) ShowWindow(g_wnd, SW_HIDE);
    SetConsoleTitleA(""); size((int)P->cols, (int)P->rows);
    P->state = 1; SetEvent(a);
    for (;;) {
        now = GetTickCount(); ms = !g_begun ? 1000 : now - last < 400 ? 15 : now - last < 3000 ? 40 : 100;
        k = (int)WaitForMultipleObjects(5, h, FALSE, ms);
        if (k == (int)WAIT_FAILED) finish();                                /* never a loop without a wait */
        k -= WAIT_OBJECT_0;
        if (k == 0) { run(); SetEvent(a); last = GetTickCount(); }
        else if (k == 1) { size((int)P->cols, (int)P->rows); g_cx = -1; last = GetTickCount(); }
        else if (k == 2 || k == 4) { if (k == 2) look(0); finish(); }
        else if (k == 3) last = GetTickCount();
        busy = look(!busy); if (busy) last = GetTickCount();
        if (g_bad) finish();                                                /* nobody reads the screen any more */
    }
}
