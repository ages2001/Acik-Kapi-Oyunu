/*
 * pse36uih.c - PSE36UI.DLL: adds "(N <unit> RAM with PSE36)" to the RAM line of
 * System Properties (NT 4.0, 2000, XP) and of the About box of Program Manager (NT 3.x).
 *
 * Copyright (C) 2026 Retro Driver Consortium
 * Initial development by ages2001
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * PSE36UI.EXE installs P36Hook as a global WH_CALLWNDPROC hook (exists from NT 3.1 on).
 * When a static control (or XP's "Link Window", which System Properties uses for the
 * computer lines) is given a text that holds a size ("KB", "MB" or "GB"), the hook
 * starts a zero-delay timer in that thread; the timer callback, which runs after the dialog
 * has set its text, reads the text back and, if it is the RAM line, appends the total with
 * the PSE36NT disks in the same unit and number format and makes the control wide enough.
 *
 * RAM lines recognised:
 *   "<n> KB RAM"                     NT 4.0, Windows 2000 (System Properties, General)
 *   "<n> MB of RAM", "<n> GB of RAM" Windows XP (after "<speed> GHz, ")
 *   "<n> KB" next to a "... Memory:" label, or after it in the same text: NT 3.x About box
 * The amount added is TotalMB, which pse36nt.sys writes at every start
 * (HKLM\System\CurrentControlSet\Services\PSE36NT\Parameters).
 * Only kernel32, user32, gdi32 and advapi32 functions present in NT 3.1 are imported.
 */
#include <windows.h>

#define MAXPEND 8
static HWND  g_pend[MAXPEND];
static int   g_npend;
static UINT  g_timer;
static LONG  g_total = -1;          /* TotalMB, read once per process */
static int   g_busy;
static int   g_static;          /* the control being fixed is a Static (style checks apply) */

static int s_len(const char *s) { int n = 0; while (s[n]) n++; return n; }
static void s_cat(char *d, const char *s) { while (*d) d++; while ((*d++ = *s++)) ; }
static int up(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
static int s_ieq(const char *a, const char *b) { while (*a && up(*a) == up(*b)) a++, b++; return up(*a) == up(*b); }
static int s_has(const char *s, const char *w)
{
    int i, j;
    for (i = 0; s[i]; i++) {
        for (j = 0; w[j] && up(s[i + j]) == up(w[j]); j++) ;
        if (!w[j]) return 1;
    }
    return 0;
}

static LONG total_mb(void)
{
    HKEY k; DWORD v = 0, t, n = 4;
    if (g_total >= 0) return g_total;
    g_total = 0;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Services\\PSE36NT\\Parameters",
                      0, KEY_READ, &k) == ERROR_SUCCESS) {
        if (RegQueryValueExA(k, "TotalMB", NULL, &t, (BYTE *)&v, &n) == ERROR_SUCCESS && t == REG_DWORD)
            g_total = (LONG)v;
        RegCloseKey(k);
    }
    return g_total;
}

/* locale separators, looked up at run time (GetLocaleInfoA may be missing) */
static char loc_sep(LCTYPE what, char def)
{
    typedef int (WINAPI *GLI)(LCID, LCTYPE, LPSTR, int);
    static GLI gli; static int tried; char b[8];
    if (!tried) { tried = 1; gli = (GLI)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "GetLocaleInfoA"); }
    if (gli && gli(0x400, what, b, sizeof(b)) > 1) return b[0];
    return def;
}

/* value (scaled by 10^fd) with thousands separator ts and decimal separator ds */
static void fmt(char *d, DWORD v, int fd, char ts, char ds)
{
    char t[40]; int i = 0, g = 0, k;
    for (k = 0; k < fd; k++) { t[i++] = (char)('0' + v % 10); v /= 10; }
    if (fd) t[i++] = ds;
    do {
        if (g == 3) { if (ts) t[i++] = ts; g = 0; }
        t[i++] = (char)('0' + v % 10); v /= 10; g++;
    } while (v);
    while (*d) d++;
    while (i) *d++ = t[--i];
    *d = 0;
}

typedef struct { HWND me; int found; } SIBF;
static BOOL CALLBACK sib(HWND h, LPARAM lp)
{
    SIBF *f = (SIBF *)lp; char b[128];
    if (h != f->me && GetWindowTextA(h, b, sizeof(b)) > 0 && s_has(b, "Memory")) { f->found = 1; return FALSE; }
    return TRUE;
}

typedef struct { HWND me; RECT r, own; int hit, nempty; HWND empty[8]; } OVF;
static BOOL CALLBACK ovl(HWND h, LPARAM lp)       /* a visible control in the way below? */
{
    OVF *f = (OVF *)lp; RECT w, x; char b[4];
    if (h == f->me || !IsWindowVisible(h) || GetParent(h) != GetParent(f->me)) return TRUE;
    GetWindowRect(h, &w);
    if (!IntersectRect(&x, &w, &f->r)) return TRUE;
    if (w.left <= f->own.left && w.right >= f->own.right &&      /* a frame around the RAM */
        w.top <= f->own.top && w.bottom >= f->own.bottom) return TRUE;   /* line itself */
    if (GetWindowTextA(h, b, sizeof(b)) <= 0) {          /* an empty text (Static, XP's Link */
        char cls[16];                                    /* Window): hidden if we grow */
        int n = GetClassNameA(h, cls, sizeof(cls));
        if (n && (s_ieq(cls, "Static") || s_ieq(cls, "Link Window") || s_ieq(cls, "SysLink"))) {
            if (f->nempty < 8) f->empty[f->nempty++] = h;
            return TRUE;
        }
    }
    f->hit = 1; return FALSE;
}

/* after a dialog got wider by dx: one-line controls and rules that reached its right side get
   wider, push buttons move to the middle of the new width; texts of several lines stay */
typedef struct { HWND par, me; int oldw, dx, cy; } STR;
static BOOL CALLBACK stretch(HWND h, LPARAM lp)
{
    STR *s = (STR *)lp; RECT r; POINT a, b; char cls[8];
    if (h == s->me || GetParent(h) != s->par) return TRUE;
    GetWindowRect(h, &r);
    a.x = r.left; a.y = r.top; b.x = r.right; b.y = r.bottom;
    ScreenToClient(s->par, &a); ScreenToClient(s->par, &b);
    GetClassNameA(h, cls, sizeof(cls));
    if (up(cls[0]) == 'B' && (GetWindowLongA(h, GWL_STYLE) & 0x0F) <= BS_DEFPUSHBUTTON)
        MoveWindow(h, a.x + s->dx / 2, a.y, b.x - a.x, b.y - a.y, TRUE);
    else if (b.x >= s->oldw - 40 && a.x < s->oldw / 2 && b.y - a.y < s->cy * 3 / 2)
        MoveWindow(h, a.x, a.y, b.x - a.x + s->dx, b.y - a.y, TRUE);   /* one line or a rule */
    return TRUE;
}

#ifdef P36DBG
static void dbg(const char *a, const char *b)
{
    HANDLE f = CreateFileA("C:\\P36UI.LOG", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, 0, NULL);
    DWORD w; char m[400]; m[0] = 0; s_cat(m, a); s_cat(m, b); s_cat(m, "\r\n");
    if (f == INVALID_HANDLE_VALUE) return;
    SetFilePointer(f, 0, NULL, FILE_END); WriteFile(f, m, s_len(m), &w, NULL); CloseHandle(f);
}
#else
#define dbg(a, b)
#endif

static void fix(HWND h)
{
    char txt[256], out[320], num[40];
    int i, j, fd = 0, ndig = 0, intdig = 0, alone, ns, sp;
    char ts = 0, ds = 0, unit;
    DWORD ip = 0, fp = 0, tot, scale = 1;
    LONG add;
    HWND par;
    if (!IsWindow(h) || GetWindowTextA(h, txt, sizeof(txt)) <= 0 || s_has(txt, "PSE36")) return;
    {
        char cls[16];
        g_static = GetClassNameA(h, cls, sizeof(cls)) && s_ieq(cls, "Static");
    }
    dbg("fix: ", txt);
    add = total_mb();
    if (add <= 0) return;
    /* the number: the last run of digits (with separators) that is followed by a size unit,
       e.g. "2.10 GHz, 1.00 GB of RAM" -> "1.00" "GB" */
    ns = -1; j = 0;
    for (i = 0; txt[i]; ) {
        int e = i, d = 0, u;
        if (txt[i] < '0' || txt[i] > '9' || (i && txt[i - 1] >= '0' && txt[i - 1] <= '9')) { i++; continue; }
        for (; txt[e]; e++) {
            if (txt[e] >= '0' && txt[e] <= '9') { d++; continue; }
            if ((txt[e] == ',' || txt[e] == '.' || txt[e] == '\'' || (UCHAR)txt[e] == 0xA0) &&
                txt[e + 1] >= '0' && txt[e + 1] <= '9') continue;
            break;
        }
        for (u = e; txt[u] == ' ' || (UCHAR)txt[u] == 0xA0; u++) ;
        if ((up(txt[u]) == 'K' || up(txt[u]) == 'M' || up(txt[u]) == 'G') && up(txt[u + 1]) == 'B') {
            ns = i; j = e; ndig = d;
        }
        i = e;
    }
    if (ns < 0) return;
    i = ns;
    sp = txt[j] == ' ' || (UCHAR)txt[j] == 0xA0;          /* "1.00 GB" or "64.0MB" */
    if (ndig > 9) return;
    {   /* last separator followed by exactly 3 digits = thousands, else decimals */
        int last = -1, k;
        for (k = i; k < j; k++) if (txt[k] < '0' || txt[k] > '9') last = k;
        for (k = i; k < j; k++) if (txt[k] < '0' || txt[k] > '9') { ts = txt[k]; break; }
        if (last >= 0 && j - last - 1 != 3) { ds = txt[last]; fd = j - last - 1; if (ts == ds) ts = 0; }
        for (k = i; k < j; k++) {
            if (txt[k] >= '0' && txt[k] <= '9') {
                if (ds && k > last) fp = fp * 10 + (DWORD)(txt[k] - '0');
                else { ip = ip * 10 + (DWORD)(txt[k] - '0'); intdig++; }
            }
        }
    }
    if (fd > 2) return;
    while (txt[j] == ' ' || (UCHAR)txt[j] == 0xA0) j++;
    unit = (char)up(txt[j]);
    if ((unit != 'K' && unit != 'M' && unit != 'G') || up(txt[j + 1]) != 'B') return;
    alone = 1;                                        /* "<n> KB" alone (NT 3.x About)? */
    for (i = j + 2; txt[i]; i++) if (txt[i] != ' ') alone = 0;
    if (alone) {                                      /* label in the same text, or next to it */
        SIBF f; f.me = h; f.found = 0;
        char c = txt[ns]; txt[ns] = 0;
        if (s_has(txt, "Memory")) f.found = 1;
        txt[ns] = c;
        par = GetParent(h);
        if (!par) return;
        if (!f.found) EnumChildWindows(par, sib, (LPARAM)&f);
        if (!f.found) return;
    } else if (!s_has(txt + j + 2, "RAM")) return;
    /* total in the same unit and format */
    for (i = 0; i < fd; i++) scale *= 10;
    if (unit == 'K')      tot = ip + (DWORD)add * 1024;
    else if (unit == 'M') tot = ip * scale + fp + (DWORD)add * scale;
    else                  tot = ip * scale + fp + ((DWORD)add * scale + 512) / 1024;
    if (unit == 'K') fd = 0;
    if (!ts) ts = loc_sep(0x0F /* LOCALE_STHOUSAND */, ',');
    if (!ds) ds = loc_sep(0x0E /* LOCALE_SDECIMAL */, '.');
    num[0] = 0; fmt(num, tot, fd, ts, ds);
    out[0] = 0; s_cat(out, txt);
    {
        char u[4]; u[0] = unit; u[1] = 'B'; u[2] = 0;
        s_cat(out, " ("); s_cat(out, num); if (sp) s_cat(out, " "); s_cat(out, u); s_cat(out, " RAM with PSE36)");
    }
    /* make room: wider in the parent; else a dialog box of its own gets wider, a property page
       gets a second line below the RAM line when nothing but empty texts is there */
    par = GetParent(h);
    if (par) {
        HDC dc = GetDC(h); HFONT f = (HFONT)SendMessageA(h, WM_GETFONT, 0, 0), of = 0;
        SIZE sz; RECT r, pc; POINT p; int need, lines = 1;
        if (f) of = SelectObject(dc, f);
        GetTextExtentPointA(dc, out, s_len(out), &sz);
        if (of) SelectObject(dc, of);
        ReleaseDC(h, dc);
        GetWindowRect(h, &r); GetClientRect(par, &pc);
        p.x = r.left; p.y = r.top; ScreenToClient(par, &p);
        need = sz.cx + 4;
        if (p.x + need > pc.right - 4) {
            if (!(GetWindowLongA(par, GWL_STYLE) & WS_CHILD)) {
                RECT pw; STR s;                       /* a dialog box of its own: make it wider */
                s.par = par; s.oldw = pc.right; s.dx = p.x + need - (pc.right - 4); s.me = h; s.cy = sz.cy;
                GetWindowRect(par, &pw);
                MoveWindow(par, pw.left - s.dx / 2, pw.top, pw.right - pw.left + s.dx, pw.bottom - pw.top, TRUE);
                EnumChildWindows(par, stretch, (LPARAM)&s);
                InvalidateRect(par, NULL, TRUE);
            } else {                                  /* a page: a second line if there is room */
                OVF o; o.me = h; o.hit = 0; o.nempty = 0; o.own = r;
                o.r = r; o.r.top = r.bottom; o.r.bottom = r.top + 2 * sz.cy + 2;
                o.r.right = r.left + (pc.right - 4 - p.x);
                EnumChildWindows(par, ovl, (LPARAM)&o);
                if (!o.hit && (!g_static || (GetWindowLongA(h, GWL_STYLE) & 0x1F) <= SS_RIGHT)) {
                    char t2[320]; t2[0] = 0; s_cat(t2, txt); s_cat(t2, "\r\n"); s_cat(t2, out + s_len(txt) + 1);
                    out[0] = 0; s_cat(out, t2); lines = 2;
                    for (i = 0; i < o.nempty; i++) ShowWindow(o.empty[i], SW_HIDE);  /* they would paint over it */
                }
                need = pc.right - 4 - p.x;
            }
        }
        {   /* width for the text, height for its lines (the dialog's line may be shorter) */
            int wd = need > r.right - r.left ? need : r.right - r.left;
            int ht = sz.cy * lines + 2;
            if (ht < r.bottom - r.top) ht = r.bottom - r.top;
            if (wd != r.right - r.left || ht != r.bottom - r.top) MoveWindow(h, p.x, p.y, wd, ht, TRUE);
        }
    }
    g_busy = 1; SetWindowTextA(h, out); g_busy = 0;
}

static VOID CALLBACK tick(HWND w, UINT m, UINT_PTR id, DWORD t)
{
    int i, n = g_npend;
    (void)w; (void)m; (void)t;
    KillTimer(NULL, id); g_timer = 0;
    g_npend = 0;
    for (i = 0; i < n; i++) fix(g_pend[i]);
}

/* a size in the new text? ANSI or UTF-16 */
static int sizetext(const UCHAR *s)
{
    int i;
    if (IsBadReadPtr(s, 2)) return 0;
    for (i = 0; i < 200 && (s[i] || s[i + 1]); i++) {
        if (s[i + 1] == 'B' && (s[i] == 'K' || s[i] == 'M' || s[i] == 'G')) return 1;
        if (s[i + 1] == 0 && s[i + 2] == 'B' && (s[i] == 'K' || s[i] == 'M' || s[i] == 'G')) return 1;
    }
    return 0;
}

__declspec(dllexport) LRESULT CALLBACK P36Hook(int code, WPARAM wp, LPARAM lp)
{
    if (code == HC_ACTION && !g_busy) {
        CWPSTRUCT *c = (CWPSTRUCT *)lp;
        if (c->message == WM_SETTEXT && c->lParam && sizetext((const UCHAR *)c->lParam)) {
            char cls[16];                             /* static texts; XP's System Properties */
            int n = GetClassNameA(c->hwnd, cls, sizeof(cls));   /* uses "Link Window" there */
            if (n && (s_ieq(cls, "Static") || s_ieq(cls, "Link Window") || s_ieq(cls, "SysLink"))) {
                int i;
                for (i = 0; i < g_npend && g_pend[i] != c->hwnd; i++) ;
                if (i == g_npend && g_npend < MAXPEND) g_pend[g_npend++] = c->hwnd;
                if (!g_timer) g_timer = SetTimer(NULL, 0, 1, tick);
            }
        }
    }
    return CallNextHookEx(NULL, code, wp, lp);
}

BOOL WINAPI DllMainCRTStartup(HINSTANCE h, DWORD r, LPVOID p) { (void)h; (void)r; (void)p; return TRUE; }
