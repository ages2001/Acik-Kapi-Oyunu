/*
 * shimapi25.c - REXSHIM batch 25: extended dialog and menu templates
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * DIALOGEX and MENUEX resources came with Windows 95 / NT 4.0, and nearly
 * every program built since uses them.  Measured on NT 3.1
 * (src/test/dlgtest.c): DialogBoxIndirectParam returns -1
 * (ERROR_RESOURCE_DATA_NOT_FOUND) for a DLGTEMPLATEEX, LoadMenuIndirect
 * returns NULL for a MENUEX template - 7-Zip came up without a menu bar and
 * without any of its dialogs.  A classic template with DS_SETFONT gets its
 * font in bold (weight 700) there; programs marked for Windows 4.0 and later
 * expect the weight they asked for.
 *
 * On a host that cannot create a DIALOGEX (probed once):
 *   DialogBoxParamA / W, CreateDialogParamA / W, DialogBoxIndirectParamA / W,
 *   CreateDialogIndirectParamA / W
 *       An extended template is rewritten as a classic one (16-bit control
 *       ids, extended styles the system knows, "MS Shell Dlg" resolved) and
 *       created by the system's dialog manager.  The program's dialog
 *       procedure sits behind a small relay that gives every control the
 *       font of the template - weight, italic and character set included -
 *       before WM_INITDIALOG, answers WM_GETFONT with it and centres a
 *       DS_CENTER dialog.  Classic templates go through the same relay for
 *       the font weight.  Help ids are dropped (the system has no WM_HELP).
 *       The dialog keeps the system's dialog units, which come from the
 *       bold font: it is a little wider than on Windows 95.
 *   LoadMenuA / W, LoadMenuIndirectA / W
 *       A MENUEX template is built with CreateMenu / AppendMenu: text,
 *       ids, popups, separators, breaks, grayed and checked states.
 *       A menu named by a window class is built the same way when a window
 *       of the class is created (RexClassMenu, called by REXCORE).
 *
 * rexsh_res_override() / rexh_res() (rexhost.h): bound on NT 3.x.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "rexlegacy.h"
#include "shimhost.h"
#include "../uni/uniface.h"
#include "rexexst.h"
LRESULT WINAPI rex_CallWindowProcA(WNDPROC, HWND, UINT, WPARAM, LPARAM); LRESULT WINAPI rex_CallWindowProcW(WNDPROC, HWND, UINT, WPARAM, LPARAM);      /* shimapi80.c: a DC goes with the message on NT 3.x */

#define REXAPI
int rexsh_turn_in(const MSG *m, DWORD *t); void rexsh_turn_out(DWORD t);     /* shimapi470.c */

#ifndef DWL_MSGRESULT
#define DWL_MSGRESULT 0
#endif
#define RX_DS_SETFONT 0x40
#define RX_DS_FIXEDSYS 0x08
#define RX_DS_CENTER 0x0800

static void *mem25(SIZE_T n) { return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n); }
static void free25(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }

/* REX_TRACE=file in the environment: one line per failed call (the same file REXCORE writes) */
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b)
{
    static int on = -1; static char path[MAX_PATH];
    char line[400]; DWORD err = GetLastError();
    if (on < 0) on = GetEnvironmentVariableA("REX_TRACE", path, sizeof path) > 0;
    if (on) {
        wsprintfA(line, "[%lu pid %lu tid %lu] %s %.200s a=%08lx b=%08lx err=%lu\r\n", GetTickCount(),
                  GetCurrentProcessId(), GetCurrentThreadId(), what, detail ? detail : "", a, b, err);
        rexl_append(path, line);
    }
    SetLastError(err);
}

static void *face9x25(const void *t);
static int isex25(const void *t) { const WORD *w = (const WORD *)t; return t && w[0] == 1 && w[1] == 0xFFFF; }

/* ---- reading and writing template fields ---- */
static const BYTE *al25(const BYTE *p, const BYTE *base) { return base + (((p - base) + 3) & ~(SIZE_T)3); }
static const BYTE *skipsz25(const BYTE *p)       /* sz_Or_Ord */
{
    const WORD *w = (const WORD *)p;
    if (*w == 0xFFFF) return p + 4;
    while (*w) w++;
    return (const BYTE *)(w + 1);
}
typedef struct { BYTE *b; SIZE_T n, cap; } RX_OUT;
static void put25(RX_OUT *o, const void *d, SIZE_T n)
{
    if (o->n + n <= o->cap) memcpy(o->b + o->n, d, n);
    o->n += n;
}
static void put16(RX_OUT *o, WORD v) { put25(o, &v, 2); }
static void put32(RX_OUT *o, DWORD v) { put25(o, &v, 4); }
static void pad25(RX_OUT *o) { static const BYTE z[4] = { 0 }; put25(o, z, (4 - (o->n & 3)) & 3); }

/* does the system map this face name to a real font? */
static int subst25(const WCHAR *face)
{
    HKEY k; char a[64]; BYTE v[64]; DWORD n = sizeof v, ty; int ok = 0;
    WideCharToMultiByte(CP_ACP, 0, face, -1, a, sizeof a, NULL, NULL);
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\FontSubstitutes", 0, KEY_READ, &k) == ERROR_SUCCESS) {
        ok = RegQueryValueExA(k, a, NULL, &ty, v, &n) == ERROR_SUCCESS;
        RegCloseKey(k);
    }
    return ok;
}
/* A dialog that is a page of another one (DS_CONTROL, Windows 95) has no title
 * bar whatever its template says: USER32 takes WS_CAPTION and WS_SYSMENU away.
 * NT 3.x does not know the style (the licence page of NSIS installers had an
 * empty title bar and hid what lies below it). */
#define RX_DS_CONTROL 0x0400
static DWORD style25(DWORD style)
{
    DWORD v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4 || !(style & RX_DS_CONTROL)) return style;
    return style & ~(DWORD)(WS_CAPTION | WS_SYSMENU);
}
static const WCHAR *face25(const WCHAR *f)
{
    static const WCHAR sans[] = { 'M','S',' ','S','a','n','s',' ','S','e','r','i','f',0 };
    static const WCHAR shell[] = { 'M','S',' ','S','h','e','l','l',' ','D','l','g',0 };
    int i;
    for (i = 0; shell[i] && f[i] == shell[i]; i++) ;
    if (!shell[i] && (!f[i] || f[i] == L' ') && !subst25(f)) return sans;      /* "MS Shell Dlg", "MS Shell Dlg 2" */
    return f;
}

/* a modal dialog whose message loop REXSHIM runs (NT 3.x, see dialog25) */
typedef struct RX_MODAL { int ended, gone; INT_PTR result; HWND owner; int reenable, front; } RX_MODAL;
typedef struct RX_DLG {
    DLGPROC proc; LPARAM lp; HFONT font, given; int center, ml, tmpl_font; RX_MODAL *modal; WNDPROC oldwp;
    HINSTANCE hi; const void *tmpl;                      /* for the static controls (shimapi143.c), until WM_INITDIALOG */
    WORD points, weight; BYTE italic, charset; WCHAR face[LF_FACESIZE];
    HMENU menu;                                          /* a menu the system could not load, until WM_INITDIALOG (menu25) */
    int own;                                             /* the window procedure asks no dialog procedure (below) */
    int early;                                           /* REXSHIM lays the dialog out: the program has not heard of it yet */
    const void *place; int bx, by;                       /* the template, until WM_INITDIALOG; the dialog's units when they are not the system's (shimapi158.c) */
} RX_DLG;

/* An extended template as a classic one.  Returns the buffer (HeapFree) and fills the font of *d. */
static void *classic25(const void *tmpl, RX_DLG *d)
{
    const BYTE *b = (const BYTE *)tmpl, *p; RX_OUT o; int pass, i; DWORD style, ex; WORD n;
    DWORD known = (GetVersion() & 0x80000000UL) || LOBYTE(LOWORD(GetVersion())) >= 4 ? 0xFFFFFFFFUL : 0x0000003FUL;
    o.b = NULL; o.cap = 0;
    for (pass = 0; pass < 2; pass++) {
        const BYTE *q;
        o.n = 0;
        p = b + 4 + 4;                                   /* dlgVer, signature, helpID */
        ex = *(const DWORD *)p; style = *(const DWORD *)(p + 4); n = *(const WORD *)(p + 8);
        d->center = (style & RX_DS_CENTER) != 0;
        put32(&o, style25(style) & ~(DWORD)RX_DS_FIXEDSYS); put32(&o, ex & known); put16(&o, n);
        put25(&o, p + 10, 8);                            /* x, y, cx, cy */
        p += 18;
        q = skipsz25(p); put25(&o, p, (SIZE_T)(q - p)); p = q;       /* menu */
        q = skipsz25(p); put25(&o, p, (SIZE_T)(q - p)); p = q;       /* class */
        q = skipsz25(p); put25(&o, p, (SIZE_T)(q - p)); p = q;       /* title (never an ordinal) */
        if (style & RX_DS_SETFONT) {
            const WCHAR *f, *g;
            d->points = *(const WORD *)p; d->weight = *(const WORD *)(p + 2); d->italic = p[4]; d->charset = p[5];
            f = (const WCHAR *)(p + 6); g = face25(f);
            for (i = 0; i < LF_FACESIZE - 1 && g[i]; i++) d->face[i] = g[i];
            d->face[i] = 0;
            put16(&o, d->points); put25(&o, d->face, (SIZE_T)(i + 1) * 2);
            p = skipsz25((const BYTE *)f);
        }
        for (i = 0; i < n; i++) {
            DWORD id; WORD extra;
            p = al25(p, b); pad25(&o);
            put32(&o, *(const DWORD *)(p + 8)); put32(&o, *(const DWORD *)(p + 4) & known);   /* style, exStyle */
            put25(&o, p + 12, 8);                        /* x, y, cx, cy */
            id = *(const DWORD *)(p + 20); put16(&o, (WORD)id);
            p += 24;
            q = skipsz25(p); put25(&o, p, (SIZE_T)(q - p)); p = q;   /* class */
            q = skipsz25(p); put25(&o, p, (SIZE_T)(q - p)); p = q;   /* title or resource ordinal */
            extra = *(const WORD *)p; p += 2;
            put16(&o, extra);
            if (extra) { put25(&o, p, extra); p += extra; }
        }
        pad25(&o);
        if (!pass) { o.cap = o.n + 16; o.b = (BYTE *)mem25(o.cap); if (!o.b) return NULL; }
    }
    return o.b;
}
/* the font of a classic template (weight as asked: normal) */
static void oldfont25(const void *tmpl, RX_DLG *d)
{
    const BYTE *p = (const BYTE *)tmpl; DWORD style = *(const DWORD *)p; int i; const WCHAR *g;
    d->center = (style & RX_DS_CENTER) != 0;
    if (!(style & RX_DS_SETFONT)) return;
    p += 18; p = skipsz25(p); p = skipsz25(p); p = skipsz25(p);
    d->points = *(const WORD *)p; d->weight = FW_NORMAL; d->italic = 0; d->charset = DEFAULT_CHARSET;
    g = face25((const WCHAR *)(p + 2));
    for (i = 0; i < LF_FACESIZE - 1 && g[i]; i++) d->face[i] = g[i];
    d->face[i] = 0;
}

/* ---- the relay in front of the program's dialog procedure ---- */
static DWORD g_tls = 0xFFFFFFFF;
static const char g_prop[] = "RexDlgRelay";

static BOOL CALLBACK font25(HWND c, LPARAM f)
{
    SendMessageA(c, WM_SETFONT, (WPARAM)f, 0);
    return TRUE;
}
void rexsh_textfix(HWND h);                                     /* shimapi187.c: characters the system's fonts lack */
void rexsh_progedge(HWND h);                                    /* shimapi143.c: the frame of a progress bar */
static BOOL CALLBACK text25(HWND c, LPARAM l) { (void)l; rexsh_textfix(c); rexsh_progedge(c); return TRUE; }
void rexsh_mlbuttons(HWND dlg);
void rexsh_ownbuttons(HWND dlg);                                /* shimapi85.c: the background of owner-drawn buttons */
void rexsh_dlgcombos(HWND dlg);
int rexsh_cdwant(void);
int rexsh_alignwant(void);
void rexsh_dlgedits(HWND dlg);
void rexsh_alignedits(HWND dlg);                               /* shimapi338.c: centred and right-aligned fields of one line */
void rexsh_vbuttons(HWND dlg);                                 /* shimapi441.c: command links, split buttons */
void rexsh_cdbuttons(HWND dlg);                                /* shimapi337.c: buttons that ask how to be painted */
int rexsh_app40(void);                                          /* shimapi145.c */
int rexsh_edit_static(HWND c);
int rexsh_btn_static(HWND c);
void rexsh_font_units(HFONT f, int *bx, int *by);               /* shimapi158.c: dialog units */
void rexsh_dlg_place(HWND h, const void *tmpl, int sx, int sy, int bx, int by);
HBRUSH rexsh_look3d(UINT m, HDC dc, HWND ctl);
ULONG_PTR rexsh_wndproc_thunk(ULONG_PTR proc);
int rexsh_dlgstatics(HWND h, HINSTANCE hi, const void *tmpl);   /* shimapi143.c: Windows 95's static control on NT 3.x */

/* The font a dialog says it has.  NT 3.x makes the font of a template bold and
 * answers WM_GETFONT with it in the server, without asking the dialog
 * procedure, and WM_SETFONT to the dialog does not change that (measured on
 * NT 3.1, weight 700): pages that NSIS's plug-ins build with the font of their
 * parent came out bold.  So the window procedure in front of the system's
 * keeps the font, as USER32 does it since Windows 95. */
#ifdef _WIN64
#define SETPROC25(h, wide, fn) ((wide) ? SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)(fn)) : SetWindowLongPtrA(h, GWLP_WNDPROC, (LONG_PTR)(fn)))
#else
#define SETPROC25(h, wide, fn) ((wide) ? SetWindowLongW(h, -4 /* GWL_WNDPROC */, (LONG)(fn)) : SetWindowLongA(h, -4, (LONG)(fn)))
#endif
static int nt3x25(void);
static LRESULT CALLBACK fontwp25(HWND h, UINT m, WPARAM w, LPARAM l)
{
    RX_DLG *d = (RX_DLG *)GetPropA(h, g_prop);
    if (!d || !d->oldwp) return IsWindowUnicode(h) ? DefDlgProcW(h, m, w, l) : DefDlgProcA(h, m, w, l);
    if (m == WM_GETFONT) return (LRESULT)d->given;
    if (m == WM_SETFONT) d->given = (HFONT)w;
    if (d->own && d->early && m != WM_DESTROY && m != WM_NCDESTROY) return IsWindowUnicode(h) ? DefWindowProcW(h, m, w, l) : DefWindowProcA(h, m, w, l);     /* (REXSHIM's layout) */
    if (d->own && m == WM_NCDESTROY) {                          /* no dialog procedure to clean up */
        WNDPROC p = d->oldwp; LRESULT r = IsWindowUnicode(h) ? rex_CallWindowProcW(p, h, m, w, l) : rex_CallWindowProcA(p, h, m, w, l);
        RemovePropA(h, g_prop);
        if (d->font) DeleteObject(d->font);
        free25(d);
        return r;
    }
    return IsWindowUnicode(h) ? rex_CallWindowProcW(d->oldwp, h, m, w, l) : rex_CallWindowProcA(d->oldwp, h, m, w, l);
}
static void mkfont25(HWND h, RX_DLG *d)
{
    HDC dc; LOGFONTW lf;
    if (d->font || !d->face[0] || !d->points) return;
    dc = GetDC(h);
    memset(&lf, 0, sizeof lf);
    lf.lfHeight = -MulDiv(d->points, GetDeviceCaps(dc, LOGPIXELSY), 72);
    lf.lfWeight = d->weight ? d->weight : FW_NORMAL; lf.lfItalic = d->italic; lf.lfCharSet = d->charset;
    lstrcpyW(lf.lfFaceName, d->face);
    ReleaseDC(h, dc);
    d->font = CreateFontIndirectW(&lf);
}
/* the dialog stands with its controls: what Windows 95 has different, before the program hears WM_INITDIALOG */
static void init25(HWND h, RX_DLG *d)
{
    d->tmpl_font = 0; d->early = 1;
    if (nt3x25()) { HWND c; for (c = GetWindow(h, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT)) if (GetDlgCtrlID(c) == 0xFFFF) SetWindowLongA(c, GWL_ID, -1); }      /* IDC_STATIC, cut to 16 bits by the old form of the template */
    if (d->menu) {                        /* the window grows by the menu bar */
        RECT a, b, r;
        GetClientRect(h, &a); SetMenu(h, d->menu); GetClientRect(h, &b); GetWindowRect(h, &r);
        SetWindowPos(h, NULL, 0, 0, r.right - r.left, r.bottom - r.top + a.bottom - b.bottom, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        d->menu = NULL;
    }
    if (d->font) {
        EnumChildWindows(h, font25, (LPARAM)d->font);
        if (d->place && nt3x25()) {
            RECT u; int bx, by;
            SetRect(&u, 0, 0, 4, 8); MapDialogRect(h, &u); rexsh_font_units(d->font, &bx, &by);
            if (bx > 0 && by > 0 && u.right > 0 && u.bottom > 0 && (bx != u.right || by != u.bottom)) { rexsh_dlg_place(h, d->place, u.right, u.bottom, bx, by); d->bx = bx; d->by = by; }
        }
        if (!d->oldwp && nt3x25()) {
            d->given = d->font;
            d->oldwp = (WNDPROC)SETPROC25(h, IsWindowUnicode(h), fontwp25);
        }
    }
    if (d->center) {
        RECT r, pr; HWND par = GetParent(h); int x, y;
        GetWindowRect(h, &r);
        if (par && IsWindowVisible(par) && !IsIconic(par)) GetWindowRect(par, &pr);
        else SetRect(&pr, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
        x = pr.left + ((pr.right - pr.left) - (r.right - r.left)) / 2; y = pr.top + ((pr.bottom - pr.top) - (r.bottom - r.top)) / 2;
        if (x < 0) x = 0;
        if (y < 0) y = 0;
        SetWindowPos(h, NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    if (d->ml) rexsh_mlbuttons(h);        /* shimapi85.c: BS_MULTILINE check boxes on NT 3.x */
    if (d->tmpl) { rexsh_dlgstatics(h, d->hi, d->tmpl); d->tmpl = NULL; }
    d->place = NULL;
    rexsh_dlgedits(h);                    /* shimapi404.c: multi-line fields too low for a line on NT 3.x */
    rexsh_dlgcombos(h);                   /* shimapi152.c: the height of drop-down lists on NT 3.x */
    if (nt3x25()) { rexsh_textfix(h); EnumChildWindows(h, text25, 0); rexsh_ownbuttons(h); }
    rexsh_vbuttons(h); rexsh_cdbuttons(h); rexsh_alignedits(h);
    d->early = 0;
}
int rexsh_ctx_def(HWND h, UINT m, WPARAM w, LPARAM l, LRESULT *r); void rexsh_ctx_sent(const MSG *m);
static INT_PTR CALLBACK relay25(HWND h, UINT m, WPARAM w, LPARAM l)
{
    RX_DLG *d = (RX_DLG *)GetPropA(h, g_prop); INT_PTR r; int look;
    if (!d) {
        d = (RX_DLG *)TlsGetValue(g_tls);
        if (!d) return FALSE;
        SetPropA(h, g_prop, (HANDLE)d); TlsSetValue(g_tls, NULL);
    }
    /* What the layout below sends (WM_SIZE, WM_MOVE ...) comes before WM_INITDIALOG; Windows has a dialog's size settled before its
     * procedure hears anything.  Task Manager's pages took it for a real one, their data not there yet (crash on NT 3.1). */
    if (d->early && m != WM_DESTROY && m != WM_NCDESTROY && !(m >= WM_CTLCOLORMSGBOX && m <= WM_CTLCOLORSTATIC)) return FALSE;
    if (m == WM_INITDIALOG || m == WM_SETFONT) mkfont25(h, d);
    if (m == WM_SETFONT && d->font && d->tmpl_font) { w = (WPARAM)d->font; d->tmpl_font = 0; }     /* the system's bold one */
    if (m == WM_INITDIALOG) {
        init25(h, d);
        l = d->lp;
    }
    look = m >= WM_CTLCOLORMSGBOX && m <= WM_CTLCOLORSTATIC && rexsh_app40();
    if (look && ((m == WM_CTLCOLOREDIT && rexsh_edit_static((HWND)l)) || (m == WM_CTLCOLORBTN && rexsh_btn_static((HWND)l)))) m = WM_CTLCOLORSTATIC;      /* as Windows 95 asks */
    r = d->proc ? d->proc(h, m, w, l) : FALSE;
    if (!r) { LRESULT q; if (rexsh_ctx_def(h, m, w, l, &q)) return TRUE; }                       /* shimapi452.c: WM_CONTEXTMENU */
    if (look && !r) r = (INT_PTR)rexsh_look3d(m, (HDC)w, (HWND)l);                               /* shimapi145.c: Windows 95's dialog colours */
    if (m == WM_NCDESTROY) {
        RemovePropA(h, g_prop);
        if (d->modal) { d->modal->gone = 1; d->modal->ended = 1; }
        if (d->font) DeleteObject(d->font);
        free25(d);
    }
    return r;
}

/* the units of a dialog that has not the system's (shimapi158.c) */
int rexsh_dlg_units(HWND h, int *bx, int *by)
{
    RX_DLG *d = h ? (RX_DLG *)GetPropA(h, g_prop) : NULL;
    if (!d || !d->bx) return 0;
    *bx = d->bx; *by = d->by;
    return 1;
}

/* DWL_DLGPROC of a relayed dialog: the program's procedure behind the relay
 * (shimapi145.c, shimapi80.c).  0: not one of them. */
ULONG_PTR rexsh_wndproc_unthunk(ULONG_PTR p);
int rexsh_dlgproc(HWND h, LONG set, int doset, LONG *old)
{
    RX_DLG *d = h ? (RX_DLG *)GetPropA(h, g_prop) : NULL;
    if (!d) return 0;
    *old = (LONG)rexsh_wndproc_unthunk((ULONG_PTR)d->proc);
    if (doset) d->proc = (DLGPROC)rexsh_wndproc_thunk((ULONG_PTR)set);
    return 1;
}

/* Is an extended template made into a classic one, and the dialog relayed?  On all of Windows NT 3.x.  NT 3.1 does not know the
 * format - it reads the bytes as a classic template.  NT 3.5x does, but gives a program that is marked for a Windows before 4.0
 * - and REXLDR has to mark every program so - the bold font and units of 7/4, and the font "System" for a face it does not have
 * (measured on NT 3.51 with DLGUNIT: 700 pixels for 400 units instead of 600, 800 with "Segoe UI"; Chrome's updater did not fit
 * on a screen of 640).  Classic templates were right there all along: they were relayed. */
static int noex25(void)
{
    DWORD v = GetVersion();
    return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 4;
}

/* ---- common controls named in a template ----------------------------------
 * From Windows XP on, a program with a comctl32 6 manifest gets the common
 * control window classes (msctls_progress32, SysListView32, ...) without
 * calling InitCommonControls: the activation context names COMCTL32 as their
 * DLL and USER32 loads it when a window of such a class is created.  Systems
 * before XP know nothing of this, and a dialog that holds such a control
 * fails ("dialog not created", Mozilla's 7-Zip installer stub: its progress
 * dialog on NT 3.1).  So before a dialog is created, a common-control class
 * in its template that is not registered makes REXSHIM load COMCTL32 (the
 * program's own copy first - the ReactOS runtime REX puts beside it on
 * systems that have none - then the system's) and register its classes. */
static int ccname25(const WCHAR *c)
{
    static const char *const pre[] = { "msctls_", "Sys", "ToolbarWindow32", "ComboBoxEx32", "ReBarWindow32",
                                       "tooltips_class32", "NativeFontCtl" };
    int i, k;
    for (i = 0; i < (int)(sizeof pre / sizeof pre[0]); i++) {
        for (k = 0; pre[i][k] && c[k]; k++) {               /* capitals or not: "SYSTABCONTROL32" in COMCTL32's own wizard */
            WCHAR x = (WCHAR)(BYTE)pre[i][k], y = c[k];
            if (x >= 'A' && x <= 'Z') x += 32;
            if (y >= 'A' && y <= 'Z') y += 32;
            if (x != y) break;
        }
        if (!pre[i][k]) return 1;
    }
    return 0;
}
static void ccload25(void)
{
    static int done = 0;
    typedef BOOL (WINAPI *ICCEX)(const void *);
    typedef void (WINAPI *ICC)(void);
    HMODULE m; ICCEX ex; ICC ic; DWORD icc[2];
    if (done) return;
    done = 1;
    /* (2000, XP: by its bare name, so that a manifest decides which version; LoadLibraryA here is the system folder's, shimhost.h) */
    { DWORD v = GetVersion(); m = !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 5 ? LoadLibraryExA("COMCTL32.DLL", NULL, 0) : LoadLibraryA("COMCTL32.DLL"); }
    if (!m) { rexsh_trace("common controls: COMCTL32 not loaded", "", GetLastError(), 0); return; }
    ex = (ICCEX)GetProcAddress(m, "InitCommonControlsEx");
    if (!ex) {      /* the system's is older: REX's copy beside the program (alias name, see REXLDR) */
        char p[MAX_PATH]; int n = (int)GetModuleFileNameA(NULL, p, MAX_PATH);
        HMODULE m2;
        while (n > 0 && p[n - 1] != '\\') n--;
        if (n > 0 && n < MAX_PATH - 14) {
            lstrcpyA(p + n, "RXCOMCTL.DLL");
            if ((m2 = LoadLibraryA(p)) != NULL) { m = m2; ex = (ICCEX)GetProcAddress(m, "InitCommonControlsEx"); }
        }
    }
    ic = (ICC)GetProcAddress(m, "InitCommonControls");
    icc[0] = sizeof icc; icc[1] = 0x3FFF;               /* every ICC_* class set */
    { BOOL ok = ex ? ex(icc) : FALSE; char f[MAX_PATH]; f[0] = 0; GetModuleFileNameA(m, f, MAX_PATH);
      if (!ok && ic) ic();
      rexsh_trace("common controls of", f, (DWORD)ok, GetLastError()); }
}
/* Where the system has older controls of its own (Windows 95, NT 4.0) the
 * classes of RetroExtender's are registered for one module at a time (REXCORE,
 * "Two sets of common controls"): the module to make the dialog for. */
static HINSTANCE ccinst25(HINSTANCE hi, const WCHAR *c)
{
    typedef HINSTANCE (WINAPI *P)(HINSTANCE, const void *, int);
    static P f; static int asked;
    if (!asked) { HMODULE m = GetModuleHandleA("REXCORE.DLL"); asked = 1; if (m) f = (P)GetProcAddress(m, "RexCcInst"); }
    return f ? f(hi, c, 1) : hi;
}
/* the module in whose name a class of RetroExtender's common controls is asked for (shimapi157.c) */
HINSTANCE rexsh_ccinst(const WCHAR *c) { return ccinst25(GetModuleHandleA(NULL), c); }
static int hascc25(void)            /* the same question as rexh_cc_split() in rexhost.h */
{
    static int on = -1; char p[MAX_PATH]; UINT n;
    if (on < 0) { n = GetSystemDirectoryA(p, MAX_PATH - 14); if (n && n < MAX_PATH - 14) { lstrcpyA(p + n, "\\COMCTL32.DLL"); on = GetFileAttributesA(p) != 0xFFFFFFFFUL; } else on = 0; }
    return on;
}
static void cc25(const void *tmpl, HINSTANCE *hi)
{
    const BYTE *base = (const BYTE *)tmpl, *p; int n, i, ex = isex25(tmpl), split; DWORD style;
    DWORD v = GetVersion(); HINSTANCE to = *hi;
    /* Windows XP too: a program whose manifest names version 6 and which never loads COMCTL32 itself gets the
     * classes from Vista on.  XP loads the DLL, and its RegisterClassNameW registers nothing (measured without
     * RetroExtender, src/test/dlgpb.c: DialogBox -1, error 1411).  Mozilla's set-ups are such programs: no
     * "Extracting" box, and the thread that unpacks waited for it for ever. */
    if (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) > 5) return;
    if (ex) { style = *(const DWORD *)(base + 12); n = *(const WORD *)(base + 16); p = base + 26; }
    else    { style = *(const DWORD *)base;        n = *(const WORD *)(base + 8);  p = base + 18; }
    p = skipsz25(p); p = skipsz25(p); p = skipsz25(p);                   /* menu, class, title */
    if (style & DS_SETFONT) {
        p += ex ? 6 : 2;                                                    /* size (, weight, italic, charset) */
        while (*(const WCHAR *)p) p += 2;
        p += 2;
    }
    split = hascc25();
    for (i = 0; i < n && i < 512; i++) {
        p = al25(p, base);
        p += ex ? 24 : 18;
        if (*(const WORD *)p != 0xFFFF) {
            const WCHAR *c = (const WCHAR *)p;
            if (ccname25(c)) {
                WNDCLASSW wc; char a[40]; int k; static int loaded;
                for (k = 0; k < 39 && c[k]; k++) a[k] = (char)c[k];
                a[k] = 0;
                if (split && !loaded) { loaded = 1; if (!GetModuleHandleA("RXCOMCTL.DLL")) ccload25(); }     /* (the system's class is another control) */
                if (split) { HINSTANCE r = ccinst25(*hi, c); if (r != *hi) to = r; }
                else if ((LOBYTE(LOWORD(v)) == 5 && !GetModuleHandleA("COMCTL32.DLL")) /* first: asked without it, XP says yes, and then has none */ || !GetClassInfoW(NULL, c, &wc)) { rexsh_trace("common controls: class not registered", a, 0, 0); ccload25(); return; }
            }
        }
        p = skipsz25(p);                                                    /* class */
        p = skipsz25(p);                                                    /* title */
        p += 2 + *(const WORD *)p;                                          /* creation data */
    }
    *hi = to;
}

/* 3D edges on Windows NT 3.x: a control whose template gives it only
 * WS_EX_CLIENTEDGE / WS_EX_STATICEDGE (the frame of edit and list boxes since
 * Windows 95) has no frame there - white on a white dialog.  A copy of the
 * template with WS_BORDER for those controls (and, for a classic template,
 * without the title bar of a DS_CONTROL dialog); NULL when none needs it. */
static int nt3x25(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 4; }
static void *edge25(const void *tmpl)
{
    const BYTE *base = (const BYTE *)tmpl, *p, *item[512], *late[512]; int n, i, k = 0, nl = 0, ex = isex25(tmpl); DWORD style; SIZE_T len; BYTE *c;
    DWORD v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4) return NULL;
    if (ex) { style = *(const DWORD *)(base + 12); n = *(const WORD *)(base + 16); p = base + 26; }
    else    { style = *(const DWORD *)base;        n = *(const WORD *)(base + 8);  p = base + 18; }
    p = skipsz25(p); p = skipsz25(p); p = skipsz25(p);
    if (style & DS_SETFONT) { p += ex ? 6 : 2; while (*(const WCHAR *)p) p += 2; p += 2; }
    for (i = 0; i < n && i < 512; i++) {
        DWORD st, xs;
        p = al25(p, base);
        st = ex ? *(const DWORD *)(p + 8) : *(const DWORD *)p;
        xs = *(const DWORD *)(p + 4);
        {   const BYTE *cl = p + (ex ? 24 : 18);
            /* ... and a static control with SS_SUNKEN (0x1000, Windows 95): NT 3.x's
             * static draws no frame for it (GPU-Z's value fields were not there) */
            int sunken = *(const WORD *)cl == 0xFFFF && *(const WORD *)(cl + 2) == 0x0082 && (st & 0x1000);
            /* a button has its own frame: WS_BORDER put a second, black one around
             * each of BOOTICE's (WS_EX_STATICEDGE) */
            int button = *(const WORD *)cl == 0xFFFF && *(const WORD *)(cl + 2) == 0x0080;
            /* ... nor one for the line of a wizard page, a sunken frame one unit high (shimapi94.c draws it etched) */
            const short *sz = (const short *)(p + (ex ? 16 : 12));
            if (sunken && (st & 0x1F) >= 4 && (st & 0x1F) <= 9 && (sz[0] <= 1 || sz[1] <= 1)) button = 1;
            if (!button && ((xs & 0x00020200UL) || sunken) && (st & WS_CHILD) && !(st & (WS_BORDER | WS_DLGFRAME)) && k < 512) item[k++] = p;
            if (!ex && (xs & ~0x3FUL)) late[nl++] = p;
        }
        p += ex ? 24 : 18;
        p = skipsz25(p); p = skipsz25(p);
        p += 2 + *(const WORD *)p;
    }
    if (!k && (ex || (style25(style) == style && !nl && !(*(const DWORD *)(base + 4) & ~0x3FUL)))) return NULL;
    len = (SIZE_T)(p - base);
    c = (BYTE *)mem25(len + 4);
    if (!c) return NULL;
    memcpy(c, base, len);
    for (i = 0; i < k; i++) *(DWORD *)(c + (item[i] - base) + (ex ? 8 : 0)) |= WS_BORDER;
    /* extended styles NT 3.x does not know: it refuses the whole dialog (error 87,
     * WS_EX_APPWINDOW of ImDisk's; the extended templates: classic25) */
    for (i = 0; i < nl; i++) *(DWORD *)(c + (late[i] - base) + 4) &= 0x3F;
    if (!ex) { *(DWORD *)c = style25(style); *(DWORD *)(c + 4) &= 0x3F; }
    return c;
}

/* A template as NT 4.0 can show it: a copy, or NULL when there is nothing to
 * change.
 *  - It makes no dialog when the template or one of its controls has an
 *    extended style it does not know (rexexst.h).
 *  - A font it does not have becomes the bold System font (rexsh_face,
 *    shimapi149.c).
 *  - The texts of labels and buttons, with the characters its fonts have
 *    (rexsh_near_text, shimapi187.c).
 * (NT 3.x: edge25, classic25 and the relay) */
int rexsh_face(WCHAR *f, int h, int w, int pf, int cs);                            /* shimapi149.c */
int rexsh_near_text(HDC dc, const WCHAR *in, WCHAR *out, int cap);                /* shimapi187.c */
static int suspects25(const BYTE *p) { const WCHAR *s = (const WCHAR *)p; int n = 0; if (*s == 0xFFFF) return 0; for (; *s; s++) if (*s >= 0x100 || (*s >= 0x80 && *s < 0xA0)) n++; return n; }
static void *known25(const void *tmpl)
{
    const BYTE *base = (const BYTE *)tmpl, *p, *q; int n, i, k, ex = isex25(tmpl), hd = ex ? 26 : 18, ih = ex ? 24 : 18, changed = 0, sus, pt = 0, wt = 400, it = 0; DWORD v = GetVersion(), style, *x; BYTE *c, *o; SIZE_T cap;
    WCHAR face[64], tx[600]; HDC dc = NULL; HFONT f = NULL; HGDIOBJ old = NULL;
    if ((v & 0x80000000UL) || (LOBYTE(LOWORD(v)) != 4 && LOBYTE(LOWORD(v)) != 5)) return NULL;        /* (2000, XP: the font alone) */
    style = *(const DWORD *)(base + (ex ? 12 : 0)); n = *(const WORD *)(base + (ex ? 16 : 8));
    p = base + hd; p = skipsz25(p); p = skipsz25(p); sus = suspects25(p); p = skipsz25(p);
    if (style & DS_SETFONT) { p += ex ? 6 : 2; while (*(const WCHAR *)p) p += 2; p += 2; }
    for (i = 0; i < n; i++) { p = al25(p, base) + ih; p = skipsz25(p); sus += suspects25(p); p = skipsz25(p); p += 2 + *(const WORD *)p; }
    if (LOBYTE(LOWORD(v)) == 5) sus = 0;
    cap = (SIZE_T)(p - base) + sizeof face + (SIZE_T)sus * 6 + 16;
    if ((c = (BYTE *)mem25(cap)) == NULL) return NULL;
#define PUT25(from, len) (memcpy(o, from, (size_t)(len)), o += (len))
#define EXST25(at) (x = (DWORD *)(at), rexl_exstyle(*x) != *x ? (*x = rexl_exstyle(*x), changed = 1) : 0)
    o = c; p = base; PUT25(p, hd); p += hd; EXST25(c + (ex ? 8 : 4));
    for (k = 0; k < 3; k++) { q = skipsz25(p); PUT25(p, q - p); p = q; }          /* menu, class, title */
    if (style & DS_SETFONT) {
        pt = *(const WORD *)p; if (ex) { wt = *(const WORD *)(p + 2); it = p[4]; if (!wt) wt = 400; }
        k = ex ? 6 : 2; PUT25(p, k); p += k;
        for (k = 0; ((const WCHAR *)p)[k] && k < 63; k++) face[k] = ((const WCHAR *)p)[k];
        face[k] = 0; while (*(const WCHAR *)p) p += 2; p += 2;
        dc = CreateCompatibleDC(NULL);
        k = -MulDiv(pt, GetDeviceCaps(dc, LOGPIXELSY), 72);
        if (rexsh_face(face, k, 0, 0, DEFAULT_CHARSET)) changed = 1;
        k = (lstrlenW(face) + 1) * 2; PUT25(face, k);
    }
    for (i = 0; i < n; i++) {
        WORD cl = 0; DWORD st;
        p = al25(p, base); o = c + (((o - c) + 3) & ~(SIZE_T)3);
        PUT25(p, ih); p += ih; EXST25(o - ih + 4);
        st = *(const DWORD *)(o - ih + (ex ? 8 : 0));
        if (*(const WORD *)p == 0xFFFF) cl = ((const WORD *)p)[1];
        q = skipsz25(p); PUT25(p, q - p); p = q;
        q = skipsz25(p); k = 0;
        if (sus && suspects25(p) && (q - p) < 1000 && (cl == 0x80 || (cl == 0x82 && ((st & 0x1F) <= 2 || (st & 0x1F) == 0x0B || (st & 0x1F) == 0x0C)))) {
            if (dc && !f && pt) { f = CreateFontW(-MulDiv(pt, GetDeviceCaps(dc, LOGPIXELSY), 72), 0, 0, 0, wt, (DWORD)it, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, face); if (f) old = SelectObject(dc, f); }
            if (!dc) dc = CreateCompatibleDC(NULL);
            k = rexsh_near_text(dc, (const WCHAR *)p, tx, 600);
        }
        if (k) { PUT25(tx, (k + 1) * 2); changed = 1; } else PUT25(p, q - p);
        p = q; k = 2 + *(const WORD *)p; PUT25(p, k); p += k;
    }
    if (f) { SelectObject(dc, old); DeleteObject(f); }
    if (dc) DeleteDC(dc);
    if (!changed) { free25(c); return NULL; }
    return c;
}

/* The menu of a dialog template is loaded by the system: a MENUEX resource
 * (Windows 95) is none to NT 3.x and the dialog is not made at all (measured
 * on NT 3.1: ImDisk's Control Panel item, "Failed to launch").  Such a dialog
 * is made without it (the copy of the template this returns) and gets the menu
 * REXSHIM builds (*menu) before the program's WM_INITDIALOG. */
static int nomenuex25(void);
static int ismenuex25(const void *t);
REXAPI HMENU WINAPI rex_LoadMenuW(HINSTANCE hi, LPCWSTR name);
static void *menu25(HINSTANCE hi, const void *tmpl, HMENU *menu)
{
    const BYTE *base = (const BYTE *)tmpl, *p, *q; int n, i, pass, ex = isex25(tmpl), hdr = ex ? 26 : 18; DWORD style; const WORD *w = (const WORD *)(base + hdr); LPCWSTR name; HRSRC rs; HGLOBAL g; const void *t; RX_OUT o;
    if (!*w || !nt3x25() || !nomenuex25()) return NULL;
    name = *w == 0xFFFF ? MAKEINTRESOURCEW(w[1]) : (LPCWSTR)w;
    rs = FindResourceW(hi, name, (LPCWSTR)RT_MENU); g = rs ? LoadResource(hi, rs) : NULL; t = g ? LockResource(g) : NULL;
    if (!t || !ismenuex25(t) || (*menu = rex_LoadMenuW(hi, name)) == NULL) return NULL;
    style = *(const DWORD *)(ex ? base + 12 : base); n = *(const WORD *)(ex ? base + 16 : base + 8);
    o.b = NULL; o.cap = 0;
    for (pass = 0; pass < 2; pass++) {
        o.n = 0; put25(&o, base, hdr); put16(&o, 0);
        p = skipsz25(base + hdr); q = skipsz25(skipsz25(p));                 /* class, title */
        if (style & DS_SETFONT) { q += ex ? 6 : 2; q = skipsz25(q); }
        put25(&o, p, (SIZE_T)(q - p));
        for (i = 0, p = q; i < n; i++) {
            p = al25(p, base); pad25(&o);
            q = skipsz25(skipsz25(p + (ex ? 24 : 18))); q += 2 + *(const WORD *)q;
            put25(&o, p, (SIZE_T)(q - p)); p = q;
        }
        pad25(&o);
        if (!pass) { o.cap = o.n + 16; o.b = (BYTE *)mem25(o.cap); if (!o.b) { DestroyMenu(*menu); *menu = NULL; return NULL; } }
    }
    return o.b;
}

/* Does the template hold a check box or radio button with BS_MULTILINE or
 * BS_PUSHLIKE, BS_TOP or BS_BOTTOM, or a button with BS_BITMAP or BS_ICON (shimapi85.c)? */
static int ml25(const void *tmpl)
{
    const BYTE *base = (const BYTE *)tmpl, *p; int n, i, ex = isex25(tmpl); DWORD style;
    if (!nt3x25()) return 0;
    if (ex) { style = *(const DWORD *)(base + 12); n = *(const WORD *)(base + 16); p = base + 26; }
    else    { style = *(const DWORD *)base;        n = *(const WORD *)(base + 8);  p = base + 18; }
    p = skipsz25(p); p = skipsz25(p); p = skipsz25(p);
    if (style & DS_SETFONT) { p += ex ? 6 : 2; while (*(const WCHAR *)p) p += 2; p += 2; }
    for (i = 0; i < n && i < 512; i++) {
        DWORD st; const BYTE *c; DWORD t;
        p = al25(p, base);
        st = ex ? *(const DWORD *)(p + 8) : *(const DWORD *)p;
        p += ex ? 24 : 18;
        c = p;
        t = st & 0x0F;
        if (*(const WORD *)c == 0xFFFF && *(const WORD *)(c + 2) == 0x0080) {
            int check = t == 2 || t == 3 || t == 4 || t == 5 || t == 6 || t == 9;
            if (check ? (st & 0x10C0) || (((st & 0x2000) || (st & 0xC00) == 0x400 || (st & 0xC00) == 0x800 /* BS_TOP, BS_BOTTOM */) && !(st & 0x20)) : t <= 1 && (st & 0x20C0)) return 1;
        }
        p = skipsz25(p); p = skipsz25(p);
        p += 2 + *(const WORD *)p;
    }
    return 0;
}

int rexsh_dlgnav_on(void);
int rexsh_dlgnav_msg(MSG *m);
int rexsh_front_left(HWND h); void rexsh_front_gone(void), rexsh_front_new(HWND h);      /* shimapi345.c: the next window comes to the front */
/* one dialog from a template in memory; modal or not, A or W */
/* the length of a template */
static SIZE_T size25(const void *tmpl)
{
    const BYTE *base = (const BYTE *)tmpl, *p; int n, i, ex = isex25(tmpl); DWORD style;
    if (ex) { style = *(const DWORD *)(base + 12); n = *(const WORD *)(base + 16); p = base + 26; }
    else    { style = *(const DWORD *)base;        n = *(const WORD *)(base + 8);  p = base + 18; }
    p = skipsz25(p); p = skipsz25(p); p = skipsz25(p);
    if (style & DS_SETFONT) { p += ex ? 6 : 2; while (*(const WCHAR *)p) p += 2; p += 2; }
    for (i = 0; i < n; i++) { p = al25(p, base); p += ex ? 24 : 18; p = skipsz25(p); p = skipsz25(p); p += 2 + *(const WORD *)p; }
    return (SIZE_T)(p - base);
}
static INT_PTR dialog25(HINSTANCE hi, const void *tmpl, HWND par, DLGPROC proc, LPARAM lp, int modal, int wide)
{
    RX_DLG *d; void *conv = NULL, *edged = NULL, *bare = NULL, *lined = NULL; const void *use = tmpl; INT_PTR r; int ml = 0, st = 0, al = 0; HMENU menu = NULL;
    if (proc) proc = (DLGPROC)rexsh_wndproc_thunk((ULONG_PTR)proc);   /* shimapi80.c: NT 3.x only */
    if (tmpl) cc25(tmpl, &hi);
    if (tmpl && (bare = menu25(hi, tmpl, &menu)) != NULL) { tmpl = bare; use = bare; }
    if (tmpl) { void *e = edge25(tmpl); if (!e) e = known25(tmpl); if (e) { edged = e; tmpl = e; use = e; } }
    if (tmpl && rexsh_alignwant() && (al = rexdlg_align((BYTE *)tmpl, 0xFFFFFFFFUL, 0)) != 0) {
        SIZE_T n = size25(tmpl);
        if ((lined = mem25(n + 4)) != NULL) { memcpy(lined, tmpl, n); rexdlg_align((BYTE *)lined, 0xFFFFFFFFUL, 1); tmpl = use = lined; } else al = 0;
    }
    if (tmpl) { ml = ml25(tmpl); st = rexsh_dlgstatics(NULL, hi, tmpl); }
    if (!tmpl || (!noex25() && !ml && !st && !menu && !al && !rexsh_app40() && !rexsh_cdwant())) {
        if (!wide && !edged && (edged = face9x25(tmpl)) != NULL) tmpl = edged;
        if (modal) r = wide ? DialogBoxIndirectParamW(hi, (LPCDLGTEMPLATEW)tmpl, par, proc, lp) : DialogBoxIndirectParamA(hi, (LPCDLGTEMPLATEA)tmpl, par, proc, lp);
        else r = (INT_PTR)(wide ? CreateDialogIndirectParamW(hi, (LPCDLGTEMPLATEW)tmpl, par, proc, lp) : CreateDialogIndirectParamA(hi, (LPCDLGTEMPLATEA)tmpl, par, proc, lp));
        if (edged) free25(edged);
        free25(lined); free25(bare);
        return r;
    }
    if (g_tls == 0xFFFFFFFF) { DWORD t = TlsAlloc(); if (g_tls == 0xFFFFFFFF) g_tls = t; }
    d = (RX_DLG *)mem25(sizeof *d);
    if (!d) { free25(lined); return modal ? -1 : 0; }
    d->proc = proc; d->lp = lp; d->ml = ml; d->hi = hi; d->tmpl = st ? tmpl : NULL; d->tmpl_font = 1; d->place = tmpl; d->menu = menu;
    if (isex25(tmpl) && !noex25()) ;                       /* the system reads it (relayed for ml only) */
    else if (isex25(tmpl)) { conv = classic25(tmpl, d); if (!conv) { free25(d); return modal ? -1 : 0; } use = conv; }
    else oldfont25(tmpl, d);
    TlsSetValue(g_tls, d);
    if (modal && rexsh_dlgnav_on()) {
        /* Windows NT 3.x: the modal loop is run here, so that every message
         * passes REXSHIM's IsDialogMessage (shimapi76.c: the keys of dialogs
         * that hold child dialogs).  As the system does it: the owner is
         * disabled, the dialog is created like a modeless one and shown, and
         * the loop ends when the dialog procedure calls EndDialog (bound to
         * rex_EndDialog below) or the window is gone. */
        RX_MODAL md; HWND dlg, owner = par; MSG msg, was;
        memset(&md, 0, sizeof md);
        while (owner && (GetWindowLongA(owner, GWL_STYLE) & WS_CHILD)) owner = GetParent(owner);
        md.owner = owner;
        if (owner && IsWindowEnabled(owner)) { md.reenable = 1; EnableWindow(owner, FALSE); }
        d->modal = &md;
        dlg = wide ? CreateDialogIndirectParamW(hi, (LPCDLGTEMPLATEW)use, par, relay25, 0) : CreateDialogIndirectParamA(hi, (LPCDLGTEMPLATEA)use, par, relay25, 0);
        if (!dlg || md.gone) {
            if (md.reenable) { md.reenable = 0; EnableWindow(owner, TRUE); }
            r = dlg ? md.result : -1;
        } else {
            if (!md.ended) { ShowWindow(dlg, SW_SHOWNORMAL); rexsh_front_new(dlg); rexsh_front_dialog(dlg); }
            while (!md.ended) {
                BOOL done;
                if (!(wide ? GetMessageW(&msg, NULL, 0, 0) : GetMessageA(&msg, NULL, 0, 0))) { PostQuitMessage((int)msg.wParam); break; }
                if (md.ended) { if (wide) DispatchMessageW(&msg); else DispatchMessageA(&msg); break; }
                if (rexsh_dlgnav_msg(&msg)) continue;
                was = msg;
                { DWORD t; int in = rexsh_turn_in(&msg, &t); done = wide ? IsDialogMessageW(dlg, &msg) : IsDialogMessageA(dlg, &msg); if (in) rexsh_turn_out(t); }
                if (!done) {
                    TranslateMessage(&msg);
                    if (wide) DispatchMessageW(&msg); else DispatchMessageA(&msg);
                }
                rexsh_ctx_sent(&was);
            }
            if (md.reenable) { md.reenable = 0; EnableWindow(owner, TRUE); }
            r = md.result;
            if (!md.gone) {
                RX_DLG *d2 = (RX_DLG *)GetPropA(dlg, g_prop);
                if (d2) d2->modal = NULL;
                if (rexsh_front_left(dlg)) md.front = 1;
                DestroyWindow(dlg);
                if (md.front) rexsh_front_gone();
            }
        }
        d = NULL;                             /* (freed with the window, or below when it never came to life) */
    }
    else if (modal) r = wide ? DialogBoxIndirectParamW(hi, (LPCDLGTEMPLATEW)use, par, relay25, 0) : DialogBoxIndirectParamA(hi, (LPCDLGTEMPLATEA)use, par, relay25, 0);
    else r = (INT_PTR)(wide ? CreateDialogIndirectParamW(hi, (LPCDLGTEMPLATEW)use, par, relay25, 0) : CreateDialogIndirectParamA(hi, (LPCDLGTEMPLATEA)use, par, relay25, 0));
    if (!modal && r && d && TlsGetValue(g_tls) == (LPVOID)d) {
        /* A window class of the program's own whose procedure ends in DefWindowProc (Windows 2000's Calculator): nobody ever calls the
         * dialog procedure.  The font, the places and the controls are seen to all the same. */
        HWND h = (HWND)r;
        TlsSetValue(g_tls, NULL); SetPropA(h, g_prop, (HANDLE)d); d->own = 1;
        mkfont25(h, d);
        if (nt3x25()) { d->early = 1; d->given = d->font ? d->font : (HFONT)SendMessageA(h, WM_GETFONT, 0, 0); d->oldwp = (WNDPROC)SETPROC25(h, IsWindowUnicode(h), fontwp25); }
        init25(h, d);
        if (!d->oldwp) { RemovePropA(h, g_prop); free25(d); }
        d = NULL;
    }
    if (!modal && r) { rexsh_front_new((HWND)r); rexsh_front_dialog((HWND)r); }
    rexsh_trace(((modal && r == -1) || (!modal && !r)) ? "dialog not created" : "dialog", isex25(tmpl) ? "extended template" : "classic template",
                (DWORD)(ULONG_PTR)r, *(const DWORD *)((const BYTE *)tmpl + (isex25(tmpl) ? 12 : 0)));
    { RX_DLG *pend = (RX_DLG *)TlsGetValue(g_tls); if (pend && (pend == d || !d)) { TlsSetValue(g_tls, NULL); free25(pend); } }   /* the dialog never came to life */
    free25(conv);
    free25(lined);
    free25(edged);
    free25(bare);
    return r;
}
/* Windows 95 and 98, an ANSI dialog: a template with a font these systems do
 * not have, with another one (../uni/uniface.h; REXUNI does it for the UNICODE
 * functions).  NULL: nothing to do. */
static void *face9x25(const void *t)
{
    MEMORY_BASIC_INFORMATION m; DWORD n;
    if (!t || !(GetVersion() & 0x80000000UL) || !VirtualQuery(t, &m, sizeof m)) return NULL;
    n = (DWORD)((const BYTE *)m.BaseAddress + m.RegionSize - (const BYTE *)t);
    return rexface_dlg((const BYTE *)t, n > 0x10000UL ? 0x10000UL : n);
}
static const void *res25(HINSTANCE hi, const void *name, const void *type, int wide)
{
    HRSRC r = wide ? FindResourceW(hi, (LPCWSTR)name, (LPCWSTR)type) : FindResourceA(hi, (LPCSTR)name, (LPCSTR)type);
    HGLOBAL g = r ? LoadResource(hi, r) : NULL;
    return g ? LockResource(g) : NULL;
}

/* EndDialog for a modal dialog whose loop runs in dialog25 (NT 3.x): the
 * result is kept, the owner comes back and the dialog is hidden, as the
 * system does it; the loop then destroys the window.  Every other dialog:
 * the system's EndDialog. */
REXAPI BOOL WINAPI rex_EndDialog(HWND h, INT_PTR result)
{
    RX_DLG *d = h ? (RX_DLG *)GetPropA(h, g_prop) : NULL;
    if (!d || !d->modal) return EndDialog(h, result);
    d->modal->result = result;
    d->modal->ended = 1;
    d->modal->front = rexsh_front_left(h);
    if (d->modal->reenable) { d->modal->reenable = 0; EnableWindow(d->modal->owner, TRUE); }
    SetWindowPos(h, NULL, 0, 0, 0, 0, SWP_HIDEWINDOW | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    if (d->modal->owner && GetActiveWindow() == h) SetActiveWindow(d->modal->owner);
    PostMessageA(h, WM_NULL, 0, 0);           /* wakes the loop */
    return TRUE;
}

REXAPI INT_PTR WINAPI rex_DialogBoxIndirectParamA(HINSTANCE hi, LPCDLGTEMPLATEA t, HWND par, DLGPROC p, LPARAM l) { return dialog25(hi, t, par, p, l, 1, 0); }
REXAPI INT_PTR WINAPI rex_DialogBoxIndirectParamW(HINSTANCE hi, LPCDLGTEMPLATEW t, HWND par, DLGPROC p, LPARAM l) { return dialog25(hi, t, par, p, l, 1, 1); }
REXAPI HWND WINAPI rex_CreateDialogIndirectParamA(HINSTANCE hi, LPCDLGTEMPLATEA t, HWND par, DLGPROC p, LPARAM l) { return (HWND)dialog25(hi, t, par, p, l, 0, 0); }
REXAPI HWND WINAPI rex_CreateDialogIndirectParamW(HINSTANCE hi, LPCDLGTEMPLATEW t, HWND par, DLGPROC p, LPARAM l) { return (HWND)dialog25(hi, t, par, p, l, 0, 1); }
REXAPI INT_PTR WINAPI rex_DialogBoxParamA(HINSTANCE hi, LPCSTR name, HWND par, DLGPROC p, LPARAM l)
{
    const void *t; if (p) p = (DLGPROC)rexsh_wndproc_thunk((ULONG_PTR)p);
    if (!noex25()) { t = res25(hi, name, RT_DIALOG, 0); if (t && nt3x25()) return dialog25(hi, t, par, p, l, 1, 0); if (t) { HINSTANCE to = hi; void *c = face9x25(t); cc25(t, &to); if (c || (c = known25(t)) != NULL) { INT_PTR r = DialogBoxIndirectParamA(to, (LPCDLGTEMPLATEA)c, par, p, l); free25(c); return r; } if (to != hi) return DialogBoxIndirectParamA(to, (LPCDLGTEMPLATEA)t, par, p, l); } return DialogBoxParamA(hi, name, par, p, l); }
    t = res25(hi, name, RT_DIALOG, 0);
    if (!t) return -1;
    return dialog25(hi, t, par, p, l, 1, 0);
}
REXAPI INT_PTR WINAPI rex_DialogBoxParamW(HINSTANCE hi, LPCWSTR name, HWND par, DLGPROC p, LPARAM l)
{
    const void *t; if (p) p = (DLGPROC)rexsh_wndproc_thunk((ULONG_PTR)p);
    if (!noex25()) { t = res25(hi, name, RT_DIALOG, 1); if (t && nt3x25()) return dialog25(hi, t, par, p, l, 1, 1); if (t) { HINSTANCE to = hi; void *c; cc25(t, &to); if ((c = known25(t)) != NULL) { INT_PTR r = DialogBoxIndirectParamW(to, (LPCDLGTEMPLATEW)c, par, p, l); free25(c); return r; } if (to != hi) return DialogBoxIndirectParamW(to, (LPCDLGTEMPLATEW)t, par, p, l); } return DialogBoxParamW(hi, name, par, p, l); }
    t = res25(hi, name, RT_DIALOG, 1);
    if (!t) return -1;
    return dialog25(hi, t, par, p, l, 1, 1);
}
REXAPI HWND WINAPI rex_CreateDialogParamA(HINSTANCE hi, LPCSTR name, HWND par, DLGPROC p, LPARAM l)
{
    const void *t; if (p) p = (DLGPROC)rexsh_wndproc_thunk((ULONG_PTR)p);
    if (!noex25()) { t = res25(hi, name, RT_DIALOG, 0); if (t && nt3x25()) return (HWND)dialog25(hi, t, par, p, l, 0, 0); if (t) { HINSTANCE to = hi; void *c = face9x25(t); cc25(t, &to); if (c || (c = known25(t)) != NULL) { HWND r = CreateDialogIndirectParamA(to, (LPCDLGTEMPLATEA)c, par, p, l); free25(c); return r; } if (to != hi) return CreateDialogIndirectParamA(to, (LPCDLGTEMPLATEA)t, par, p, l); } return CreateDialogParamA(hi, name, par, p, l); }
    t = res25(hi, name, RT_DIALOG, 0);
    return t ? (HWND)dialog25(hi, t, par, p, l, 0, 0) : NULL;
}
REXAPI HWND WINAPI rex_CreateDialogParamW(HINSTANCE hi, LPCWSTR name, HWND par, DLGPROC p, LPARAM l)
{
    const void *t; if (p) p = (DLGPROC)rexsh_wndproc_thunk((ULONG_PTR)p);
    if (!noex25()) { t = res25(hi, name, RT_DIALOG, 1); if (t && nt3x25()) return (HWND)dialog25(hi, t, par, p, l, 0, 1); if (t) { HINSTANCE to = hi; void *c; cc25(t, &to); if ((c = known25(t)) != NULL) { HWND r = CreateDialogIndirectParamW(to, (LPCDLGTEMPLATEW)c, par, p, l); free25(c); return r; } if (to != hi) return CreateDialogIndirectParamW(to, (LPCDLGTEMPLATEW)t, par, p, l); } return CreateDialogParamW(hi, name, par, p, l); }
    t = res25(hi, name, RT_DIALOG, 1);
    return t ? (HWND)dialog25(hi, t, par, p, l, 0, 1) : NULL;
}

/* ---- MENUEX ---- */
void rexsh_mi_note(HMENU m, int pos, const UINT *id, int own, const ULONG_PTR *data, const WCHAR *text);        /* shimapi154.c */
static const BYTE *menuex25(HMENU m, const BYTE *p, const BYTE *base)
{
    for (;;) {
        DWORD type, state, id; WORD res; const WCHAR *text; UINT f = 0; const BYTE *q;
        p = al25(p, base);
        type = *(const DWORD *)p; state = *(const DWORD *)(p + 4); id = *(const DWORD *)(p + 8); res = *(const WORD *)(p + 12);
        text = (const WCHAR *)(p + 14);
        q = (const BYTE *)text; while (*(const WORD *)q) q += 2;
        p = al25(q + 2, base);
        if (type & 0x800) f |= MF_SEPARATOR;             /* MFT_SEPARATOR */
        if (type & 0x20) f |= MF_MENUBARBREAK;
        if (type & 0x40) f |= MF_MENUBREAK;
        if (type & 0x4000) f |= MF_HELP;                 /* MFT_RIGHTJUSTIFY: the Windows 3.1 "help" position */
        if (state & 0x3) f |= MF_GRAYED;                 /* MFS_GRAYED */
        if (state & 0x8) f |= MF_CHECKED;
        if (res & 0x01) {                                /* a popup: help id, then its items */
            HMENU sub = CreatePopupMenu();
            p += 4;
            if (!sub) return NULL;
            p = menuex25(sub, p, base);
            if (!p) { DestroyMenu(sub); return NULL; }
            if (AppendMenuW(m, f | MF_POPUP, (UINT_PTR)sub, text) && id) { UINT n = id; rexsh_mi_note(m, GetMenuItemCount(m) - 1, &n, -1, NULL, NULL); }      /* (NT 3.x has no place for it: Windows 2000's SHELL32 finds File and Edit by it) */
        } else AppendMenuW(m, f, id, (f & MF_SEPARATOR) ? NULL : text);
        if (res & 0x80) return p;                        /* the last item of this level */
    }
}
static int nomenuex25(void)
{
    static int no = -1;
    if (no < 0) {
        static const WORD t[] = { 1, 4, 0, 0,  0, 0, 0, 0, 1, 0, 0x80, 'x', 0, 0 };
        DWORD v = GetVersion();
        if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4) no = 0;
        else { HMENU m = LoadMenuIndirectA(t); no = m == NULL; if (m) DestroyMenu(m); }
    }
    return no;
}
static HMENU buildmenu25(const void *tmpl)
{
    const BYTE *b = (const BYTE *)tmpl; HMENU m = CreateMenu();
    if (!m) return NULL;
    if (!menuex25(m, b + 4 + ((const WORD *)b)[1], b)) { DestroyMenu(m); return NULL; }
    return m;
}
static int ismenuex25(const void *t) { return t && ((const WORD *)t)[0] == 1; }
void rexsh_menu_fix(HMENU m, const void *tmpl, DWORD size);    /* shimapi88.c: NT 3.x */
static HMENU fixmenu25(HMENU m, const void *t, DWORD size) { if (m) rexsh_menu_fix(m, t, size); return m; }
static DWORD ressz25(HINSTANCE hi, const void *name, int wide)
{
    HRSRC r = wide ? FindResourceW(hi, (LPCWSTR)name, (LPCWSTR)RT_MENU) : FindResourceA(hi, (LPCSTR)name, (LPCSTR)RT_MENU);
    return r ? SizeofResource(hi, r) : 0;
}
REXAPI HMENU WINAPI rex_LoadMenuIndirectA(const void *t) { return fixmenu25((ismenuex25(t) && nomenuex25()) ? buildmenu25(t) : LoadMenuIndirectA(t), t, 0x10000); }
REXAPI HMENU WINAPI rex_LoadMenuIndirectW(const void *t) { return fixmenu25((ismenuex25(t) && nomenuex25()) ? buildmenu25(t) : LoadMenuIndirectW(t), t, 0x10000); }
REXAPI HMENU WINAPI rex_LoadMenuA(HINSTANCE hi, LPCSTR name)
{
    const void *t = res25(hi, name, RT_MENU, 0);
    if (!nomenuex25()) return fixmenu25(LoadMenuA(hi, name), t, ressz25(hi, name, 0));
    return fixmenu25(ismenuex25(t) ? buildmenu25(t) : LoadMenuA(hi, name), t, ressz25(hi, name, 0));
}
REXAPI HMENU WINAPI rex_LoadMenuW(HINSTANCE hi, LPCWSTR name)
{
    const void *t = res25(hi, name, RT_MENU, 1);
    if (!nomenuex25()) return fixmenu25(LoadMenuW(hi, name), t, ressz25(hi, name, 1));
    return fixmenu25(ismenuex25(t) ? buildmenu25(t) : LoadMenuW(hi, name), t, ressz25(hi, name, 1));
}

/* A window class can name its menu; USER32 then loads it itself when a window of the class is
 * created without one - and cannot, if it is a MENUEX.  REXCORE's CreateWindowEx asks here
 * first: the menu built from an extended template, or NULL to leave the matter to the system. */
REXAPI HMENU WINAPI rex_RexClassMenu(HINSTANCE inst, const void *cls, BOOL wide)
{
    const void *name, *t;
    if (!nomenuex25()) return NULL;
    if (wide) { WNDCLASSW wc; if (!GetClassInfoW(inst, (LPCWSTR)cls, &wc)) return NULL; name = wc.lpszMenuName; }
    else { WNDCLASSA wc; if (!GetClassInfoA(inst, (LPCSTR)cls, &wc)) return NULL; name = wc.lpszMenuName; }
    if (!name) return NULL;
    t = res25(inst, name, RT_MENU, wide);
    return ismenuex25(t) ? buildmenu25(t) : NULL;
}

/* The menu USER32 loaded for a window from its class (NT 3.x): the symbols of
 * its items (shimapi88.c).  REXCORE's CreateWindowEx calls this. */
REXAPI void WINAPI rex_RexMenuFix(HWND w, HINSTANCE inst, const void *cls, BOOL wide)
{
    const void *name, *t; HMENU m;
    if (!w || !(m = GetMenu(w))) return;
    if (wide) { WNDCLASSW wc; if (!GetClassInfoW(inst, (LPCWSTR)cls, &wc)) return; name = wc.lpszMenuName; }
    else { WNDCLASSA wc; if (!GetClassInfoA(inst, (LPCSTR)cls, &wc)) return; name = wc.lpszMenuName; }
    if (!name) return;
    t = res25(inst, name, RT_MENU, wide);
    rexsh_menu_fix(m, t, ressz25(inst, name, wide));
}

static const char *const g_names25[] = {
    "DialogBoxParamA", "DialogBoxParamW", "CreateDialogParamA", "CreateDialogParamW", "DialogBoxIndirectParamA",
    "DialogBoxIndirectParamW", "CreateDialogIndirectParamA", "CreateDialogIndirectParamW", "LoadMenuA", "LoadMenuW",
    "LoadMenuIndirectA", "LoadMenuIndirectW"
};
/* Must these replace the system's on this host?  (rexh_res() in rexhost.h is the install-time twin.) */
int rexsh_res_override(const char *name)
{
    DWORD v = GetVersion(); int i;
    /* before Windows XP: the dialog functions, for the common-control
     * classes a template names (cc25; Mozilla's 7-Zip installer stub on
     * NT 3.51 - its progress dialog was never created, both of its threads
     * then waited for ever); XP and 2003: for the font of a template */
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) <= 5)
        for (i = 0; i < 8; i++) if (!rexl_ncmp(name, g_names25[i])) return 1;
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4) return 0;
    for (i = 0; i < (int)(sizeof g_names25 / sizeof g_names25[0]); i++) if (!rexl_ncmp(name, g_names25[i])) return 1;
    return 0;
}
