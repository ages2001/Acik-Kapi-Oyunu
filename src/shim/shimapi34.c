/*
 * shimapi34.c - RetroExtender shim: TaskDialog and TaskDialogIndirect
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The task dialog is COMCTL32 6.10 (Vista).  Programs for Windows 7 show
 * their message boxes with it (Electron's dialog.showMessageBox and
 * showErrorBox, Chromium's own prompts); the systems served here have none.
 * REXSHIM builds one from an empty dialog template and ordinary controls:
 *
 *   window title (or the program's file name), main instruction (bold),
 *   content, main icon (TD_*_ICON, a resource, or an HICON), expanded
 *   information with its expando button (in the content area or the
 *   footer), progress bar (normal and marquee), radio buttons, custom
 *   buttons or command links, the common buttons (OK Yes No Retry Cancel
 *   Close), verification check box, footer with its icon;
 *   strings given as MAKEINTRESOURCE ids are loaded from hInstance.
 *   Hyperlinks (TDF_ENABLE_HYPERLINKS): content, expanded information and
 *   footer are laid out word by word here, links underlined in the link
 *   colour; a click on a link sends TDN_HYPERLINK_CLICKED with its href.
 *
 *   The callback gets TDN_DIALOG_CONSTRUCTED, TDN_CREATED, TDN_BUTTON_CLICKED
 *   (S_FALSE keeps the dialog open), TDN_RADIO_BUTTON_CLICKED,
 *   TDN_VERIFICATION_CLICKED, TDN_EXPANDO_BUTTON_CLICKED,
 *   TDN_HYPERLINK_CLICKED, TDN_TIMER (TDF_CALLBACK_TIMER, every 200 ms;
 *   S_FALSE resets the count), TDN_HELP (F1), TDN_NAVIGATED and TDN_DESTROYED,
 *   and the dialog answers the TDM_* messages: click / enable button and radio
 *   button, click verification, set / update element text, progress bar
 *   range / position / state / marquee, update icon, navigate page.
 *
 *   Escape and the close box cancel only with TDF_ALLOW_DIALOG_CANCELLATION or
 *   a Cancel button, as on Vista.  Results: the button, the radio button and
 *   the verification state.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI

BOOL WINAPI rex_DrawIconEx(HDC dc, int x, int y, HICON ic, int cx, int cy, UINT step, HBRUSH bg, UINT fl);  /* shimapi12.c */

/* TASKDIALOGCONFIG and TASKDIALOG_BUTTON are packed (commctrl.h, pshpack1) */
#include <pshpack1.h>
typedef struct { int id; LPCWSTR text; } RX_TDB;
typedef HRESULT (CALLBACK *RX_TDCB)(HWND, UINT, WPARAM, LPARAM, LONG_PTR);
typedef struct {
    UINT cbSize; HWND hwndParent; HINSTANCE hInstance; DWORD dwFlags; DWORD dwCommonButtons;
    LPCWSTR pszWindowTitle; LPCWSTR pszMainIcon; LPCWSTR pszMainInstruction; LPCWSTR pszContent;
    UINT cButtons; const RX_TDB *pButtons; int nDefaultButton;
    UINT cRadioButtons; const RX_TDB *pRadioButtons; int nDefaultRadioButton;
    LPCWSTR pszVerificationText; LPCWSTR pszExpandedInformation; LPCWSTR pszExpandedControlText;
    LPCWSTR pszCollapsedControlText; LPCWSTR pszFooterIcon; LPCWSTR pszFooter;
    RX_TDCB pfCallback; LONG_PTR lpCallbackData; UINT cxWidth;
} RX_TDC;
#include <poppack.h>

#define TDF_ENABLE_HYPERLINKS_         0x0001
#define TDF_USE_HICON_MAIN_            0x0002
#define TDF_USE_HICON_FOOTER_          0x0004
#define TDF_ALLOW_DIALOG_CANCELLATION_ 0x0008
#define TDF_USE_COMMAND_LINKS_         0x0010
#define TDF_USE_COMMAND_LINKS_NO_ICON_ 0x0020
#define TDF_EXPAND_FOOTER_AREA_        0x0040
#define TDF_EXPANDED_BY_DEFAULT_       0x0080
#define TDF_VERIFICATION_FLAG_CHECKED_ 0x0100
#define TDF_SHOW_PROGRESS_BAR_         0x0200
#define TDF_SHOW_MARQUEE_PROGRESS_BAR_ 0x0400
#define TDF_CALLBACK_TIMER_            0x0800
#define TDF_POSITION_RELATIVE_TO_WINDOW_ 0x1000
#define TDF_NO_DEFAULT_RADIO_BUTTON_   0x4000
#define TDF_CAN_BE_MINIMIZED_          0x8000

#define TDN_CREATED_ 0
#define TDN_NAVIGATED_ 1
#define TDN_BUTTON_CLICKED_ 2
#define TDN_HYPERLINK_CLICKED_ 3
#define TDN_TIMER_ 4
#define TDN_DESTROYED_ 5
#define TDN_RADIO_BUTTON_CLICKED_ 6
#define TDN_DIALOG_CONSTRUCTED_ 7
#define TDN_VERIFICATION_CLICKED_ 8
#define TDN_HELP_ 9
#define TDN_EXPANDO_BUTTON_CLICKED_ 10

#define ID_RADIO0  0x7000
#define ID_VERIFY  0x7100
#define ID_EXPANDO 0x7101
#define MAXB 32
#define MAXL 16

typedef struct { RECT r[8]; int nr; WCHAR href[260]; } TDLINK;
typedef struct { WCHAR *s; signed char *lk; } TDTXT;   /* text and, per character, its link (-1: none) */
typedef struct {
    RX_TDC c;                           /* the current page */
    WCHAR *title, *instr, *expctl, *collctl, *verif;
    TDTXT content, expinfo, footer;     /* links taken out of the markup */
    TDLINK links[MAXL]; int nlinks;
    struct { int id; HWND w; WCHAR *label, *note; } btn[MAXB]; int nbtn;   /* label / note: command links */
    HWND radio[MAXB]; int radioid[MAXB]; int nradio;
    HWND hverify, hexpando;
    HICON mainicon, footicon;
    HFONT font, bold, ulfont, cmdfont;
    HBRUSH face;
    int expanded, result, radiores, verifyres, done;
    int pmin, pmax, ppos, pstate, marquee, mpos;
    DWORD t0;
    RECT rinstr, rcontent, rexp, rprog, rfoot, rfooticon, rmainicon;
    int ybottom, yfoot;
    HWND dlg;
} TDS;

/* the wide functions: USER32's on Windows NT, REXUNI's on Windows 9x */
static FARPROC w34(const char *fn)
{
    HMODULE m;
    if (GetVersion() & 0x80000000UL) { m = GetModuleHandleA("REXUNI.DLL"); if (!m) m = LoadLibraryA("REXUNI.DLL"); }
    else m = GetModuleHandleA("USER32.DLL");
    return m ? GetProcAddress(m, fn) : NULL;
}
typedef int (WINAPI *P_DTW)(HDC, LPCWSTR, int, LPRECT, UINT);
typedef HWND (WINAPI *P_CWW)(DWORD, LPCWSTR, LPCWSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);
typedef BOOL (WINAPI *P_SWTW)(HWND, LPCWSTR);
typedef int (WINAPI *P_LSW)(HINSTANCE, UINT, LPWSTR, int);
typedef INT_PTR (WINAPI *P_DBIPW)(HINSTANCE, LPCDLGTEMPLATEW, HWND, DLGPROC, LPARAM);
static P_DTW g_dtw; static P_CWW g_cww; static P_SWTW g_swtw; static P_LSW g_lsw; static P_DBIPW g_dbipw;

static int wl34(LPCWSTR s) { int n = 0; if (s) while (s[n]) n++; return n; }
static WCHAR *wdup34(LPCWSTR s, int n)
{
    WCHAR *d;
    if (n < 0) n = wl34(s);
    d = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (n + 1) * sizeof(WCHAR));
    if (!d) return NULL;
    if (n) memcpy(d, s, n * sizeof(WCHAR));
    d[n] = 0;
    return d;
}
static void wfree34(WCHAR **p) { if (*p) HeapFree(GetProcessHeap(), 0, *p); *p = NULL; }

/* a string argument: text, a MAKEINTRESOURCE id in hInstance, or none */
static WCHAR *str34(HINSTANCE hi, LPCWSTR s)
{
    WCHAR buf[1024]; int n;
    if (!s) return NULL;
    if (!((ULONG_PTR)s >> 16)) {
        n = g_lsw ? g_lsw(hi, (UINT)(ULONG_PTR)s, buf, 1024) : 0;
        return n > 0 ? wdup34(buf, n) : NULL;
    }
    return wdup34(s, -1);
}
static int wieq34(const WCHAR *a, const char *b, int n)
{
    int i;
    for (i = 0; i < n; i++) {
        WCHAR x = a[i]; char y = b[i];
        if (x >= 'A' && x <= 'Z') x = (WCHAR)(x + 32);
        if (!x || x != (WCHAR)y) return 0;
    }
    return 1;
}
/* hyperlinks: <a href="x">text</a> becomes text whose characters carry the
 * link's number; the hrefs are kept in order */
static void txfree34(TDTXT *x)
{
    wfree34(&x->s);
    if (x->lk) HeapFree(GetProcessHeap(), 0, x->lk);
    x->lk = NULL;
}
static void links34(TDS *t, TDTXT *x, WCHAR *s)
{
    WCHAR *o; signed char *lk; int i = 0, j = 0, n, cur = -1;
    txfree34(x);
    if (!s) return;
    n = wl34(s);
    o = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (n + 1) * sizeof(WCHAR));
    lk = (signed char *)HeapAlloc(GetProcessHeap(), 0, n + 1);
    if (!o || !lk) { if (o) HeapFree(GetProcessHeap(), 0, o); if (lk) HeapFree(GetProcessHeap(), 0, lk); x->s = s; return; }
    while (s[i]) {
        if ((t->c.dwFlags & TDF_ENABLE_HYPERLINKS_) && s[i] == '<' && (s[i + 1] == 'a' || s[i + 1] == 'A') &&
            (s[i + 2] == ' ' || s[i + 2] == '>')) {
            int k = i + 2, h0 = -1, h1 = -1;
            while (s[k] && s[k] != '>') {
                if (h0 < 0 && wieq34(s + k, "href=", 5)) {
                    WCHAR q; k += 5; q = s[k];
                    if (q == '"' || q == '\'') { h0 = ++k; while (s[k] && s[k] != q) k++; h1 = k; if (s[k]) k++; continue; }
                    h0 = k; while (s[k] && s[k] != ' ' && s[k] != '>') k++; h1 = k; continue;
                }
                k++;
            }
            if (!s[k]) { lk[j] = -1; o[j++] = s[i++]; continue; }
            if (t->nlinks < MAXL) {
                int L = h0 >= 0 ? h1 - h0 : 0;
                if (L > 259) L = 259;
                if (L) memcpy(t->links[t->nlinks].href, s + h0, L * sizeof(WCHAR));
                t->links[t->nlinks].href[L] = 0;
                t->links[t->nlinks].nr = 0;
                cur = t->nlinks++;
            }
            i = k + 1;
            continue;
        }
        if ((t->c.dwFlags & TDF_ENABLE_HYPERLINKS_) && s[i] == '<' && s[i + 1] == '/' &&
            (s[i + 2] == 'a' || s[i + 2] == 'A') && s[i + 3] == '>') { i += 4; cur = -1; continue; }
        lk[j] = (signed char)cur; o[j++] = s[i++];
    }
    o[j] = 0; lk[j] = -1;
    HeapFree(GetProcessHeap(), 0, s);
    x->s = o; x->lk = lk;
}

/* word-by-word layout of a text block (links underlined); returns its height */
typedef BOOL (WINAPI *P_GTEPW)(HDC, LPCWSTR, int, LPSIZE);
typedef BOOL (WINAPI *P_TOW)(HDC, int, int, LPCWSTR, int);
static P_GTEPW g_gtepw; static P_TOW g_tow;
static int runw34(TDS *t, HDC dc, const TDTXT *x, int a, int b)
{
    int w = 0, i = a;
    while (i < b) {
        int j = i; SIZE sz; HGDIOBJ o;
        while (j < b && x->lk[j] == x->lk[i]) j++;
        o = SelectObject(dc, x->lk[i] >= 0 ? t->ulfont : t->font);
        sz.cx = 0; if (g_gtepw) g_gtepw(dc, x->s + i, j - i, &sz);
        SelectObject(dc, o);
        w += sz.cx; i = j;
    }
    return w;
}
static int flow34(TDS *t, HDC dc, const TDTXT *x, const RECT *area, int draw)
{
    TEXTMETRICA tm; HGDIOBJ o; int n, i = 0, cx = 0, cy = 0, lh, W = area->right - area->left;
    if (!x->s || !x->s[0]) return 0;
    if (!x->lk) return 0;
    o = SelectObject(dc, t->font); GetTextMetricsA(dc, &tm); SelectObject(dc, o);
    lh = tm.tmHeight + tm.tmExternalLeading;
    n = wl34(x->s);
    while (i < n) {
        int j, k, ww;
        if (x->s[i] == '\n') { cx = 0; cy += lh; i++; continue; }
        if (x->s[i] == '\r') { i++; continue; }
        for (j = i; j < n && x->s[j] != ' ' && x->s[j] != '\t' && x->s[j] != '\n' && x->s[j] != '\r'; j++) ;
        for (k = j; k < n && (x->s[k] == ' ' || x->s[k] == '\t'); k++) ;
        ww = runw34(t, dc, x, i, j);
        if (cx > 0 && cx + ww > W) { cx = 0; cy += lh; }
        {   /* the word and the blanks after it, run by run */
            int a = i;
            while (a < k) {
                int b = a, rw; WCHAR sp[64]; int m, q;
                while (b < k && x->lk[b] == x->lk[a] && !((x->s[b] == ' ' || x->s[b] == '\t') != (x->s[a] == ' ' || x->s[a] == '\t'))) b++;
                rw = runw34(t, dc, x, a, b);
                if (draw && g_tow) {
                    int lnk = x->lk[a], blank = x->s[a] == ' ' || x->s[a] == '\t';
                    for (m = 0, q = a; q < b && m < 63; q++, m++) sp[m] = x->s[q] == '\t' ? ' ' : x->s[q];
                    o = SelectObject(dc, lnk >= 0 && !blank ? t->ulfont : t->font);
                    SetTextColor(dc, lnk >= 0 ? RGB(0, 102, 204) : GetSysColor(COLOR_WINDOWTEXT));
                    if (b - a <= 63) g_tow(dc, area->left + cx, area->top + cy, sp, m);
                    else g_tow(dc, area->left + cx, area->top + cy, x->s + a, b - a);
                    SelectObject(dc, o);
                    if (lnk >= 0 && !blank && t->links[lnk].nr < 8) {
                        RECT *r = &t->links[lnk].r[t->links[lnk].nr++];
                        SetRect(r, area->left + cx, area->top + cy, area->left + cx + rw, area->top + cy + lh);
                    }
                }
                cx += rw; a = b;
            }
        }
        i = k;
    }
    return cy + (cx > 0 ? lh : 0);
}

static HRESULT cb34(TDS *t, UINT n, WPARAM w, LPARAM l)
{
    if (!t->c.pfCallback) return S_OK;
    return t->c.pfCallback(t->dlg, n, w, l, t->c.lpCallbackData);
}

static HICON icon34(TDS *t, LPCWSTR spec, int usehicon)
{
    if (usehicon) return (HICON)spec;
    if (!spec) return NULL;
    switch ((int)(short)(ULONG_PTR)spec) {
    case -1: return LoadIconA(NULL, IDI_EXCLAMATION);   /* TD_WARNING_ICON */
    case -2: return LoadIconA(NULL, IDI_HAND);          /* TD_ERROR_ICON */
    case -3: return LoadIconA(NULL, IDI_ASTERISK);      /* TD_INFORMATION_ICON */
    case -4: return LoadIconA(NULL, IDI_EXCLAMATION);   /* TD_SHIELD_ICON: no shield before Vista */
    }
    if (!((ULONG_PTR)spec >> 16)) {
        HICON h = LoadIconA(t->c.hInstance, (LPCSTR)spec);
        return h ? h : LoadIconA(NULL, (LPCSTR)spec);
    }
    return NULL;
}

static void strings34(TDS *t)
{
    HINSTANCE hi = t->c.hInstance;
    wfree34(&t->title); wfree34(&t->instr); txfree34(&t->content); txfree34(&t->expinfo);
    wfree34(&t->expctl); wfree34(&t->collctl); wfree34(&t->verif); txfree34(&t->footer);
    t->nlinks = 0;
    t->title = str34(hi, t->c.pszWindowTitle);
    if (!t->title) {
        char m[MAX_PATH]; WCHAR w[MAX_PATH]; const char *b, *p; int n;
        GetModuleFileNameA(NULL, m, sizeof m);
        for (b = p = m; *p; p++) if (*p == '\\' || *p == '/' || *p == ':') b = p + 1;
        n = MultiByteToWideChar(CP_ACP, 0, b, -1, w, MAX_PATH);
        t->title = wdup34(w, n > 0 ? n - 1 : 0);
    }
    t->instr = str34(hi, t->c.pszMainInstruction);
    links34(t, &t->content, str34(hi, t->c.pszContent));
    links34(t, &t->expinfo, str34(hi, t->c.pszExpandedInformation));
    t->expctl = str34(hi, t->c.pszExpandedControlText);
    t->collctl = str34(hi, t->c.pszCollapsedControlText);
    t->verif = str34(hi, t->c.pszVerificationText);
    links34(t, &t->footer, str34(hi, t->c.pszFooter));
    /* "" is no element, as NULL */
    if (t->expinfo.s && !t->expinfo.s[0]) txfree34(&t->expinfo);
    if (t->footer.s && !t->footer.s[0]) txfree34(&t->footer);
    if (t->content.s && !t->content.s[0]) txfree34(&t->content);
    if (t->verif && !t->verif[0]) wfree34(&t->verif);
    if (t->instr && !t->instr[0]) wfree34(&t->instr);
    t->mainicon = icon34(t, t->c.pszMainIcon, (t->c.dwFlags & TDF_USE_HICON_MAIN_) != 0);
    t->footicon = icon34(t, t->c.pszFooterIcon, (t->c.dwFlags & TDF_USE_HICON_FOOTER_) != 0);
}

static int measure34(HDC dc, HFONT f, const WCHAR *s, int w)
{
    RECT r; HGDIOBJ o;
    if (!s || !*s || !g_dtw) return 0;
    SetRect(&r, 0, 0, w, 0);
    o = SelectObject(dc, f);
    g_dtw(dc, s, -1, &r, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX | DT_EXPANDTABS);
    SelectObject(dc, o);
    return r.bottom;
}
static HWND ctl34(TDS *t, const char *cls, const WCHAR *text, DWORD style, int id)
{
    WCHAR wc[16]; int i; HWND h;
    for (i = 0; cls[i] && i < 15; i++) wc[i] = (WCHAR)cls[i];
    wc[i] = 0;
    h = g_cww ? g_cww(0, wc, text ? text : L"", WS_CHILD | WS_VISIBLE | style, 0, 0, 10, 10, t->dlg,
                      (HMENU)(ULONG_PTR)id, (HINSTANCE)GetWindowLongPtrA(t->dlg, GWLP_HINSTANCE), NULL) : NULL;
    if (h) SendMessageA(h, WM_SETFONT, (WPARAM)t->font, 0);
    return h;
}
static void commons34(DWORD cb, int *ids, const WCHAR **txt, int *n)
{
    static const struct { DWORD f; int id; const WCHAR *t; } c[] = {
        { 0x01, IDOK, L"OK" }, { 0x02, IDYES, L"&Yes" }, { 0x04, IDNO, L"&No" },
        { 0x10, IDRETRY, L"&Retry" }, { 0x08, IDCANCEL, L"Cancel" }, { 0x20, 8 /* IDCLOSE */, L"&Close" } };
    int i;
    *n = 0;
    for (i = 0; i < 6; i++) if (cb & c[i].f) { ids[*n] = c[i].id; txt[*n] = c[i].t; (*n)++; }
}

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
/* make the controls once per page */
static void build34(TDS *t)
{
    int i, ids[6], nc; const WCHAR *ct[6];
    int cmdlinks = (t->c.dwFlags & (TDF_USE_COMMAND_LINKS_ | TDF_USE_COMMAND_LINKS_NO_ICON_)) != 0;
    for (i = 0; i < t->nbtn; i++) { if (t->btn[i].w) DestroyWindow(t->btn[i].w); wfree34(&t->btn[i].label); wfree34(&t->btn[i].note); }
    for (i = 0; i < t->nradio; i++) if (t->radio[i]) DestroyWindow(t->radio[i]);
    if (t->hverify) DestroyWindow(t->hverify);
    if (t->hexpando) DestroyWindow(t->hexpando);
    t->nbtn = t->nradio = 0; t->hverify = t->hexpando = NULL;
    for (i = 0; i < (int)t->c.cRadioButtons && t->nradio < MAXB; i++) {
        WCHAR *s = str34(t->c.hInstance, t->c.pRadioButtons[i].text);
        t->radio[t->nradio] = ctl34(t, "BUTTON", s, BS_AUTORADIOBUTTON | WS_TABSTOP | (i == 0 ? WS_GROUP : 0), ID_RADIO0 + i);
        t->radioid[t->nradio++] = t->c.pRadioButtons[i].id;
        wfree34(&s);
    }
    for (i = 0; i < (int)t->c.cButtons && t->nbtn < MAXB; i++) {
        WCHAR *s = str34(t->c.hInstance, t->c.pButtons[i].text);
        t->btn[t->nbtn].id = t->c.pButtons[i].id;
        t->btn[t->nbtn].label = t->btn[t->nbtn].note = NULL;
        if (cmdlinks) {
            /* a command link: label, then the note after the first line break;
             * drawn here (BS_OWNERDRAW) as a full-width, left-aligned, wrapped
             * entry, as comctl32 6 draws it */
            int k = 0;
            if (s) while (s[k] && s[k] != '\n') k++;
            t->btn[t->nbtn].label = wdup34(s ? s : L"", k);
            if (s && s[k] == '\n' && s[k + 1]) t->btn[t->nbtn].note = wdup34(s + k + 1, wl34(s + k + 1));
            t->btn[t->nbtn].w = ctl34(t, "BUTTON", t->btn[t->nbtn].label, BS_OWNERDRAW | WS_TABSTOP | (i == 0 ? WS_GROUP : 0), t->c.pButtons[i].id);
        } else
            t->btn[t->nbtn].w = ctl34(t, "BUTTON", s, BS_PUSHBUTTON | WS_TABSTOP | (i == 0 ? WS_GROUP : 0), t->c.pButtons[i].id);
        t->nbtn++;
        wfree34(&s);
    }
    commons34(t->c.dwCommonButtons, ids, ct, &nc);
    if (!t->c.cButtons && !nc) { ids[0] = IDOK; ct[0] = L"OK"; nc = 1; }   /* no button given: OK, as Vista does */
    for (i = 0; i < nc && t->nbtn < MAXB; i++) {
        t->btn[t->nbtn].id = ids[i];
        t->btn[t->nbtn].w = ctl34(t, "BUTTON", ct[i], BS_PUSHBUTTON | WS_TABSTOP, ids[i]);
        t->nbtn++;
    }
    /* an empty string is no element (GPU-Z 2.72 passes "" for the expanded
     * information: no "details" button on Windows) */
    if (t->expinfo.s && t->expinfo.s[0]) t->hexpando = ctl34(t, "BUTTON", NULL, BS_PUSHBUTTON | WS_TABSTOP, ID_EXPANDO);
    if (t->verif && t->verif[0]) t->hverify = ctl34(t, "BUTTON", t->verif, BS_AUTOCHECKBOX | WS_TABSTOP, ID_VERIFY);
    if (t->hverify && (t->c.dwFlags & TDF_VERIFICATION_FLAG_CHECKED_)) SendMessageA(t->hverify, BM_SETCHECK, 1, 0);
    if (t->nradio && !(t->c.dwFlags & TDF_NO_DEFAULT_RADIO_BUTTON_)) {
        int k = 0;
        for (i = 0; i < t->nradio; i++) if (t->radioid[i] == t->c.nDefaultRadioButton) k = i;
        SendMessageA(t->radio[k], BM_SETCHECK, 1, 0);
    }
}

/* the width of a single line of text in the dialog font */
static int textw34(TDS *t, HDC dc, const WCHAR *s)
{
    SIZE sz; HGDIOBJ o;
    if (!s || !g_gtepw) return 0;
    o = SelectObject(dc, t->font);
    sz.cx = 0; g_gtepw(dc, s, wl34(s), &sz);
    SelectObject(dc, o);
    return sz.cx;
}
static void btntext34(HWND w, WCHAR *tx, int n)
{
    typedef int (WINAPI *P)(HWND, LPWSTR, int);
    static P g;
    if (!g) g = (P)w34("GetWindowTextW");
    tx[0] = 0;
    if (g) g(w, tx, n);
}
/* the left indent of a command link's text: the arrow, unless _NO_ICON */
static int cmdindent34(TDS *t) { return (t->c.dwFlags & TDF_USE_COMMAND_LINKS_NO_ICON_) ? 8 : 30; }
static int iscmd34(TDS *t, HWND w)
{
    int i;
    for (i = 0; i < t->nbtn; i++) if (t->btn[i].w == w) return t->btn[i].label != NULL ? i + 1 : 0;
    return 0;
}
/* a command link: white, a frame when pressed or focused, the green arrow,
 * the label (larger, dark blue) and the note under it */
static void drawcmd34(TDS *t, const DRAWITEMSTRUCT *di, int k)
{
    HDC dc = di->hDC; RECT r = di->rcItem, tr; HGDIOBJ o; int ind = cmdindent34(t), dis = (di->itemState & ODS_DISABLED) != 0;
    int dn = (di->itemState & ODS_SELECTED) != 0, h;
    FillRect(dc, &r, (HBRUSH)GetStockObject(WHITE_BRUSH));
    if (dn || (di->itemState & ODS_FOCUS)) {
        HPEN pn = CreatePen(PS_SOLID, 1, dn ? RGB(96, 96, 96) : RGB(160, 160, 160)); HGDIOBJ op = SelectObject(dc, pn);
        HGDIOBJ ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
        Rectangle(dc, r.left, r.top, r.right, r.bottom);
        SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(pn);
    }
    if (dn) OffsetRect(&r, 1, 1);
    if (!(t->c.dwFlags & TDF_USE_COMMAND_LINKS_NO_ICON_)) {   /* the arrow: a shaft and a head */
        POINT pt[7]; HBRUSH b = CreateSolidBrush(dis ? RGB(160, 160, 160) : RGB(0, 150, 50));
        HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, GetStockObject(NULL_PEN));
        int x = r.left + 8, y = r.top + 8;
        pt[0].x = x;      pt[0].y = y + 4;  pt[1].x = x + 7;  pt[1].y = y + 4;  pt[2].x = x + 7;  pt[2].y = y;
        pt[3].x = x + 14; pt[3].y = y + 6;  pt[4].x = x + 7;  pt[4].y = y + 12; pt[5].x = x + 7;  pt[5].y = y + 8;
        pt[6].x = x;      pt[6].y = y + 8;
        Polygon(dc, pt, 7);
        SelectObject(dc, op); SelectObject(dc, ob); DeleteObject(b);
    }
    SetBkMode(dc, TRANSPARENT);
    SetRect(&tr, r.left + ind, r.top + 6, r.right - 6, r.bottom - 4);
    o = SelectObject(dc, t->cmdfont);
    SetTextColor(dc, dis ? GetSysColor(COLOR_GRAYTEXT) : RGB(21, 28, 85));
    h = 0;
    if (g_dtw) { RECT c = tr; g_dtw(dc, t->btn[k].label, -1, &c, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX); h = c.bottom - c.top;
                 g_dtw(dc, t->btn[k].label, -1, &tr, DT_WORDBREAK | DT_NOPREFIX); }
    SelectObject(dc, t->font);
    if (t->btn[k].note && g_dtw) {
        tr.top += h + 2;
        SetTextColor(dc, dis ? GetSysColor(COLOR_GRAYTEXT) : RGB(64, 64, 64));
        g_dtw(dc, t->btn[k].note, -1, &tr, DT_WORDBREAK | DT_NOPREFIX);
    }
    SelectObject(dc, o);
}

/* place everything; the window is sized to fit */
static void layout34(TDS *t)
{
    HDC dc = GetDC(t->dlg); TEXTMETRICA tm; HGDIOBJ o;
    int du, m, W, x0, y, i, bh, gap, left, first, rowy, total, x, lh;
    int cmd = (t->c.dwFlags & (TDF_USE_COMMAND_LINKS_ | TDF_USE_COMMAND_LINKS_NO_ICON_)) != 0;
    int ncmd = cmd ? (int)t->c.cButtons : 0;
    int bwid[MAXB];
    RECT cr, a;
    o = SelectObject(dc, t->font); GetTextMetricsA(dc, &tm); SelectObject(dc, o);
    du = tm.tmAveCharWidth ? tm.tmAveCharWidth : 7;
    lh = tm.tmHeight;
    m = du + du / 2 + 1;                                 /* margin */
    if (t->c.cxWidth) { RECT r; SetRect(&r, 0, 0, (int)t->c.cxWidth, 0); MapDialogRect(t->dlg, &r); W = r.right; }
    else W = 52 * du;
    if (W < 30 * du) W = 30 * du;
    x0 = m + (t->mainicon ? 32 + m : 0);
    y = m;
    SetRect(&t->rmainicon, m, m, m + 32, m + 32);
    i = measure34(dc, t->bold, t->instr, W);
    SetRect(&t->rinstr, x0, y, x0 + W, y + i); if (i) y += i + m / 2;
    SetRect(&t->rcontent, x0, y, x0 + W, y);
    i = flow34(t, dc, &t->content, &t->rcontent, 0);
    t->rcontent.bottom = y + i; if (i) y += i + m / 2;
    SetRectEmpty(&t->rexp);
    if (t->expinfo.s && t->expanded && !(t->c.dwFlags & TDF_EXPAND_FOOTER_AREA_)) {
        SetRect(&t->rexp, x0, y, x0 + W, y);
        i = flow34(t, dc, &t->expinfo, &t->rexp, 0);
        t->rexp.bottom = y + i; y += i + m / 2;
    }
    if (t->mainicon && y < m + 32 + m / 2) y = m + 32 + m / 2;
    SetRectEmpty(&t->rprog);
    if (t->c.dwFlags & (TDF_SHOW_PROGRESS_BAR_ | TDF_SHOW_MARQUEE_PROGRESS_BAR_)) {
        SetRect(&t->rprog, x0, y, x0 + W, y + lh); y += lh + m / 2;
    }
    for (i = 0; i < t->nradio; i++) { MoveWindow(t->radio[i], x0, y, W, lh + 4, FALSE); y += lh + 6; }
    if (t->nradio) y += m / 2;
    bh = lh + 10; gap = du;
    for (i = 0; i < ncmd && i < t->nbtn; i++) {          /* command links: full width, one per line, as tall as their text */
        int tw = W - cmdindent34(t) - du, h = measure34(dc, t->cmdfont, t->btn[i].label, tw);
        if (t->btn[i].note) h += 2 + measure34(dc, t->font, t->btn[i].note, tw);
        if (h < lh) h = lh;
        MoveWindow(t->btn[i].w, x0, y, W, h + 12, FALSE); y += h + 12 + gap / 2;
    }
    t->ybottom = y + m / 2;
    /* the button row: expando and verification on the left, buttons on the right */
    rowy = t->ybottom + m;
    left = m;
    if (t->hexpando) {
        const WCHAR *ec = t->expctl && t->expctl[0] ? t->expctl : NULL, *cc = t->collctl && t->collctl[0] ? t->collctl : NULL;
        const WCHAR *e = t->expanded ? (ec ? ec : L"Hide details") : (cc ? cc : (ec ? ec : L"See details"));
        int w = textw34(t, dc, e) + 4 * du;
        if (g_swtw) g_swtw(t->hexpando, e);
        MoveWindow(t->hexpando, left, rowy, w, bh, FALSE); left += w + gap;
    }
    total = 0;
    for (i = ncmd; i < t->nbtn; i++) {
        WCHAR tx[128];
        btntext34(t->btn[i].w, tx, 128);
        bwid[i] = textw34(t, dc, tx) + 4 * du;
        if (bwid[i] < 12 * du) bwid[i] = 12 * du;
        total += bwid[i] + gap;
    }
    first = x0 + W - total + gap;                        /* right-aligned with the text */
    if (t->hverify) {
        int vw = textw34(t, dc, t->verif) + 3 * du;
        if (left + vw + gap <= first) { MoveWindow(t->hverify, left, rowy + (bh - lh - 4) / 2, vw, lh + 4, FALSE); left += vw + gap; }
        else { MoveWindow(t->hverify, m, rowy + bh + m / 2, x0 + W - m, lh + 4, FALSE); }
    }
    if (first < left) first = left;
    for (x = first, i = ncmd; i < t->nbtn; i++) { MoveWindow(t->btn[i].w, x, rowy, bwid[i], bh, FALSE); x += bwid[i] + gap; }
    y = rowy + bh + m;
    if (!t->hexpando && !t->hverify && ncmd >= t->nbtn) y = t->ybottom;   /* only command links: no button row */
    if (t->hverify) {
        RECT vr; POINT p;
        GetWindowRect(t->hverify, &vr); p.x = vr.left; p.y = vr.bottom; ScreenToClient(t->dlg, &p);
        if (p.y + m / 2 > y) y = p.y + m / 2;
    }
    if (x + m > x0 + W + m) W = x - x0;                  /* buttons wider than the text */
    /* footer */
    t->yfoot = y;
    SetRectEmpty(&t->rfoot); SetRectEmpty(&t->rfooticon);
    if (t->footer.s || (t->expinfo.s && t->expanded && (t->c.dwFlags & TDF_EXPAND_FOOTER_AREA_))) {
        int fx = m + (t->footicon ? 16 + du : 0), h;
        y += m / 2;
        if (t->footicon) SetRect(&t->rfooticon, m, y, m + 16, y + 16);
        SetRect(&t->rfoot, fx, y, x0 + W, y);
        h = flow34(t, dc, &t->footer, &t->rfoot, 0);
        t->rfoot.bottom = y + h; y += h;
        if (t->expinfo.s && t->expanded && (t->c.dwFlags & TDF_EXPAND_FOOTER_AREA_)) {
            if (h) y += m / 2;
            SetRect(&t->rexp, m, y, x0 + W, y);
            h = flow34(t, dc, &t->expinfo, &t->rexp, 0);
            t->rexp.bottom = y + h; y += h;
        }
        y += m;
    }
    ReleaseDC(t->dlg, dc);
    /* the window around the client area */
    SetRect(&cr, 0, 0, x0 + W + m, y);
    a = cr;
    AdjustWindowRectEx(&a, (DWORD)GetWindowLongA(t->dlg, GWL_STYLE), FALSE, (DWORD)GetWindowLongA(t->dlg, GWL_EXSTYLE));
    SetWindowPos(t->dlg, NULL, 0, 0, a.right - a.left, a.bottom - a.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    InvalidateRect(t->dlg, NULL, TRUE);
}

static void center34(TDS *t)
{
    RECT w, p; int x, y, sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    GetWindowRect(t->dlg, &w);
    if ((t->c.dwFlags & TDF_POSITION_RELATIVE_TO_WINDOW_) && t->c.hwndParent && IsWindow(t->c.hwndParent) && !IsIconic(t->c.hwndParent))
        GetWindowRect(t->c.hwndParent, &p);
    else SetRect(&p, 0, 0, sw, sh);
    x = p.left + ((p.right - p.left) - (w.right - w.left)) / 2;
    y = p.top + ((p.bottom - p.top) - (w.bottom - w.top)) / 2;
    if (x + (w.right - w.left) > sw) x = sw - (w.right - w.left);
    if (y + (w.bottom - w.top) > sh) y = sh - (w.bottom - w.top);
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    SetWindowPos(t->dlg, NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

static void deflt34(TDS *t)
{
    int i, k = -1;
    for (i = 0; i < t->nbtn; i++) if (t->btn[i].id == t->c.nDefaultButton) k = i;
    if (k < 0 && t->nbtn) k = 0;                        /* none named: the first button */
    if (k < 0 || !t->btn[k].w) return;
    SendMessageA(t->dlg, DM_SETDEFID, (WPARAM)t->btn[k].id, 0);
    if (!t->btn[k].label) SendMessageA(t->btn[k].w, BM_SETSTYLE, BS_DEFPUSHBUTTON, TRUE);   /* (it would end a command link's BS_OWNERDRAW) */
    SetFocus(t->btn[k].w);
}

static void paint34(TDS *t)
{
    PAINTSTRUCT ps; HDC dc = BeginPaint(t->dlg, &ps); RECT cr, r; HGDIOBJ o; int i;
    HBRUSH white = (HBRUSH)GetStockObject(WHITE_BRUSH);
    for (i = 0; i < t->nlinks; i++) t->links[i].nr = 0;  /* found again while drawing */
    GetClientRect(t->dlg, &cr);
    SetRect(&r, 0, 0, cr.right, t->ybottom); FillRect(dc, &r, white);
    SetRect(&r, 0, t->ybottom, cr.right, cr.bottom); FillRect(dc, &r, t->face);
    { HPEN pn = CreatePen(PS_SOLID, 1, GetSysColor(COLOR_BTNSHADOW)); HGDIOBJ op = SelectObject(dc, pn);
      MoveToEx(dc, 0, t->ybottom, NULL); LineTo(dc, cr.right, t->ybottom);
      if (!IsRectEmpty(&t->rfoot) || (t->rexp.top >= t->yfoot && !IsRectEmpty(&t->rexp))) {
          MoveToEx(dc, 0, t->yfoot, NULL); LineTo(dc, cr.right, t->yfoot);
      }
      SelectObject(dc, op); DeleteObject(pn); }
    SetBkMode(dc, TRANSPARENT);
    if (t->mainicon) DrawIcon(dc, t->rmainicon.left, t->rmainicon.top, t->mainicon);
    if (t->footicon) rex_DrawIconEx(dc, t->rfooticon.left, t->rfooticon.top, t->footicon, 16, 16, 0, NULL, 3 /* DI_NORMAL */);
    if (t->instr && g_dtw) {
        o = SelectObject(dc, t->bold); SetTextColor(dc, RGB(0, 51, 153));
        r = t->rinstr; g_dtw(dc, t->instr, -1, &r, DT_WORDBREAK | DT_NOPREFIX | DT_EXPANDTABS);
        SelectObject(dc, o);
    }
    flow34(t, dc, &t->content, &t->rcontent, 1);
    if (!IsRectEmpty(&t->rexp)) flow34(t, dc, &t->expinfo, &t->rexp, 1);
    flow34(t, dc, &t->footer, &t->rfoot, 1);
    if (!IsRectEmpty(&t->rprog)) {
        RECT b = t->rprog, f;
        HBRUSH bar = CreateSolidBrush(t->pstate == 2 ? RGB(204, 0, 0) : t->pstate == 3 ? RGB(204, 170, 0) : RGB(6, 176, 37));
        FrameRect(dc, &b, (HBRUSH)GetStockObject(GRAY_BRUSH));
        InflateRect(&b, -1, -1); FillRect(dc, &b, t->face);
        f = b;
        if (t->marquee) {
            int w = (b.right - b.left) / 4, span = (b.right - b.left) + w;
            f.left = b.left + (t->mpos % (span > 0 ? span : 1)) - w; f.right = f.left + w;
            if (f.left < b.left) f.left = b.left;
            if (f.right > b.right) f.right = b.right;
        } else if (t->pmax > t->pmin) {
            int p = t->ppos < t->pmin ? t->pmin : t->ppos > t->pmax ? t->pmax : t->ppos;
            f.right = b.left + (int)((long)(b.right - b.left) * (p - t->pmin) / (t->pmax - t->pmin));
        } else f.right = b.left;
        if (f.right > f.left) FillRect(dc, &f, bar);
        DeleteObject(bar);
    }
    EndPaint(t->dlg, &ps);
}

static void finish34(TDS *t, int id)
{
    int i;
    t->result = id;
    t->radiores = 0;
    for (i = 0; i < t->nradio; i++) if (SendMessageA(t->radio[i], BM_GETCHECK, 0, 0) == 1) t->radiores = t->radioid[i];
    t->verifyres = t->hverify ? SendMessageA(t->hverify, BM_GETCHECK, 0, 0) == 1 : 0;
    t->done = 1;
    EndDialog(t->dlg, id);
}
static int cancancel34(TDS *t)
{
    int i;
    if (t->c.dwFlags & TDF_ALLOW_DIALOG_CANCELLATION_) return 1;
    for (i = 0; i < t->nbtn; i++) if (t->btn[i].id == IDCANCEL) return 1;
    return 0;
}
static void click34(TDS *t, int id)
{
    int i;
    for (i = 0; i < t->nbtn; i++) if (t->btn[i].id == id) {
        if (!IsWindowEnabled(t->btn[i].w)) return;
        break;
    }
    if (id == IDCANCEL && i == t->nbtn && !cancancel34(t)) return;
    if (cb34(t, TDN_BUTTON_CLICKED_, (WPARAM)id, 0) == S_FALSE) return;
    finish34(t, id);
}

static TDTXT *elem34(TDS *t, int e)
{
    switch (e) {
    case 0: return &t->content;     /* TDE_CONTENT */
    case 1: return &t->expinfo;     /* TDE_EXPANDED_INFORMATION */
    case 2: return &t->footer;      /* TDE_FOOTER */
    }
    return NULL;                    /* TDE_MAIN_INSTRUCTION (3): plain text */
}

static INT_PTR CALLBACK proc34(HWND d, UINT msg, WPARAM wp, LPARAM lp)
{
    TDS *t = (TDS *)GetWindowLongPtrA(d, DWLP_USER);
    switch (msg) {
    case WM_INITDIALOG: {
        LOGFONTA lf;
        t = (TDS *)lp;
        SetWindowLongPtrA(d, DWLP_USER, (LONG_PTR)t);
        t->dlg = d;
        t->font = (HFONT)SendMessageA(d, WM_GETFONT, 0, 0);
        if (!t->font) t->font = (HFONT)GetStockObject(SYSTEM_FONT);
        memset(&lf, 0, sizeof lf);
        GetObjectA(t->font, sizeof lf, &lf);
        lf.lfWeight = FW_BOLD;
        lf.lfHeight = lf.lfHeight < 0 ? lf.lfHeight - lf.lfHeight / 4 : lf.lfHeight + lf.lfHeight / 4;
        t->bold = CreateFontIndirectA(&lf);
        if (!t->bold) t->bold = t->font;
        GetObjectA(t->font, sizeof lf, &lf);
        lf.lfHeight = lf.lfHeight < 0 ? lf.lfHeight - lf.lfHeight / 5 : lf.lfHeight + lf.lfHeight / 5;
        t->cmdfont = CreateFontIndirectA(&lf);          /* command link labels: a little larger */
        if (!t->cmdfont) t->cmdfont = t->font;
        GetObjectA(t->font, sizeof lf, &lf);
        lf.lfUnderline = TRUE;
        t->ulfont = CreateFontIndirectA(&lf);
        if (!t->ulfont) t->ulfont = t->font;
        t->face = CreateSolidBrush(GetSysColor(COLOR_BTNFACE));
        if (g_swtw) g_swtw(d, t->title);
        t->expanded = (t->c.dwFlags & TDF_EXPANDED_BY_DEFAULT_) != 0;
        t->pmin = 0; t->pmax = 100; t->ppos = 0; t->pstate = 1;
        t->marquee = (t->c.dwFlags & TDF_SHOW_MARQUEE_PROGRESS_BAR_) != 0;
        build34(t);
        layout34(t);
        center34(t);
        if (t->c.dwFlags & TDF_CAN_BE_MINIMIZED_) SetWindowLongA(d, GWL_STYLE, GetWindowLongA(d, GWL_STYLE) | WS_MINIMIZEBOX);
        if (!cancancel34(t)) EnableMenuItem(GetSystemMenu(d, FALSE), SC_CLOSE, MF_BYCOMMAND | MF_GRAYED);
        t->t0 = GetTickCount();
        if ((t->c.dwFlags & TDF_CALLBACK_TIMER_) || t->marquee) SetTimer(d, 1, 200, NULL);
        cb34(t, TDN_DIALOG_CONSTRUCTED_, 0, 0);
        deflt34(t);
        PostMessageA(d, WM_USER + 0x7F, 0, 0);          /* TDN_CREATED once the window is up */
        return FALSE;                                   /* the focus was set */
    }
    case WM_USER + 0x7F:
        if (t) cb34(t, TDN_CREATED_, 0, 0);
        return TRUE;
    case WM_PAINT:
        if (t) { paint34(t); return TRUE; }
        break;
    case WM_ERASEBKGND:
        return TRUE;
    case WM_DRAWITEM: {
        const DRAWITEMSTRUCT *di = (const DRAWITEMSTRUCT *)lp; int k;
        if (!t || !di || di->CtlType != ODT_BUTTON || !(k = iscmd34(t, di->hwndItem))) break;
        drawcmd34(t, di, k - 1);
        return TRUE;
    }
    case WM_CTLCOLORBTN: case WM_CTLCOLORSTATIC: {
        RECT r; POINT p;
        if (!t) break;
        GetWindowRect((HWND)lp, &r); p.x = r.left; p.y = r.top; ScreenToClient(d, &p);
        if (p.y < t->ybottom) { SetBkColor((HDC)wp, RGB(255, 255, 255)); return (INT_PTR)GetStockObject(WHITE_BRUSH); }
        SetBkColor((HDC)wp, GetSysColor(COLOR_BTNFACE));
        return (INT_PTR)t->face;
    }
    case WM_LBUTTONUP: {
        POINT p; int i, j;
        if (!t) break;
        p.x = (short)LOWORD(lp); p.y = (short)HIWORD(lp);
        for (i = 0; i < t->nlinks; i++) for (j = 0; j < t->links[i].nr; j++)
            if (PtInRect(&t->links[i].r[j], p)) { cb34(t, TDN_HYPERLINK_CLICKED_, 0, (LPARAM)t->links[i].href); return TRUE; }
        return TRUE;
    }
    case WM_SETCURSOR:
        if (t && t->nlinks) {
            POINT p; int i, j; GetCursorPos(&p); ScreenToClient(d, &p);
            for (i = 0; i < t->nlinks; i++) for (j = 0; j < t->links[i].nr; j++)
                if (PtInRect(&t->links[i].r[j], p)) { SetCursor(LoadCursorA(NULL, IDC_UPARROW)); SetWindowLongPtrA(d, DWLP_MSGRESULT, TRUE); return TRUE; }
        }
        break;
    case WM_HELP:
        if (t) cb34(t, TDN_HELP_, 0, 0);
        return TRUE;
    case WM_TIMER:
        if (t) {
            if (t->marquee) { t->mpos += 8; InvalidateRect(d, &t->rprog, FALSE); }
            if (t->c.dwFlags & TDF_CALLBACK_TIMER_)
                if (cb34(t, TDN_TIMER_, (WPARAM)(GetTickCount() - t->t0), 0) == S_FALSE) t->t0 = GetTickCount();
        }
        return TRUE;
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (!t) break;
        if (id >= ID_RADIO0 && id < ID_RADIO0 + t->nradio) {
            cb34(t, TDN_RADIO_BUTTON_CLICKED_, (WPARAM)t->radioid[id - ID_RADIO0], 0); return TRUE;
        }
        if (id == ID_VERIFY) {
            cb34(t, TDN_VERIFICATION_CLICKED_, (WPARAM)(SendMessageA(t->hverify, BM_GETCHECK, 0, 0) == 1), 0); return TRUE;
        }
        if (id == ID_EXPANDO) {
            t->expanded = !t->expanded; layout34(t);
            cb34(t, TDN_EXPANDO_BUTTON_CLICKED_, (WPARAM)t->expanded, 0); return TRUE;
        }
        if (HIWORD(wp) == BN_CLICKED || HIWORD(wp) == 0) { click34(t, id); return TRUE; }
        break;
    }
    case WM_SYSCOMMAND:
        if ((wp & 0xFFF0) == SC_CLOSE && t) { if (cancancel34(t)) click34(t, IDCANCEL); return TRUE; }
        break;
    case WM_DESTROY:
        if (t) {
            KillTimer(d, 1);
            if (!t->done) { t->result = IDCANCEL; t->done = 1; }
            cb34(t, TDN_DESTROYED_, 0, 0);
            if (t->bold && t->bold != t->font) DeleteObject(t->bold);
            if (t->ulfont && t->ulfont != t->font) DeleteObject(t->ulfont);
            if (t->cmdfont && t->cmdfont != t->font) DeleteObject(t->cmdfont);
            { int i; for (i = 0; i < t->nbtn; i++) { wfree34(&t->btn[i].label); wfree34(&t->btn[i].note); } }
            if (t->face) DeleteObject(t->face);
            t->bold = t->ulfont = t->cmdfont = NULL; t->face = NULL;
        }
        break;
    /* ---- TDM_* ---- */
    case WM_USER + 101:                                 /* TDM_NAVIGATE_PAGE */
        if (t && lp && ((RX_TDC *)lp)->cbSize == sizeof(RX_TDC)) {
            t->c = *(const RX_TDC *)lp;
            strings34(t);
            if (g_swtw) g_swtw(d, t->title);
            t->expanded = (t->c.dwFlags & TDF_EXPANDED_BY_DEFAULT_) != 0;
            t->marquee = (t->c.dwFlags & TDF_SHOW_MARQUEE_PROGRESS_BAR_) != 0;
            build34(t); layout34(t); deflt34(t);
            KillTimer(d, 1);
            t->t0 = GetTickCount();
            if ((t->c.dwFlags & TDF_CALLBACK_TIMER_) || t->marquee) SetTimer(d, 1, 200, NULL);
            cb34(t, TDN_NAVIGATED_, 0, 0);
        }
        SetWindowLongPtrA(d, DWLP_MSGRESULT, 0); return TRUE;
    case WM_USER + 102:                                 /* TDM_CLICK_BUTTON */
        if (t) click34(t, (int)wp);
        return TRUE;
    case WM_USER + 103:                                 /* TDM_SET_MARQUEE_PROGRESS_BAR */
        if (t) { t->marquee = wp != 0; KillTimer(d, 1); if (t->marquee || (t->c.dwFlags & TDF_CALLBACK_TIMER_)) SetTimer(d, 1, 200, NULL); InvalidateRect(d, &t->rprog, FALSE); }
        SetWindowLongPtrA(d, DWLP_MSGRESULT, TRUE); return TRUE;
    case WM_USER + 104:                                 /* TDM_SET_PROGRESS_BAR_STATE: PBST_NORMAL 1, ERROR 2, PAUSED 3 */
        if (t) { LRESULT old = t->pstate; t->pstate = (int)wp; InvalidateRect(d, &t->rprog, FALSE); SetWindowLongPtrA(d, DWLP_MSGRESULT, old); }
        return TRUE;
    case WM_USER + 105:                                 /* TDM_SET_PROGRESS_BAR_RANGE */
        if (t) { LRESULT old = MAKELPARAM(t->pmin, t->pmax); t->pmin = LOWORD(lp); t->pmax = HIWORD(lp); InvalidateRect(d, &t->rprog, FALSE); SetWindowLongPtrA(d, DWLP_MSGRESULT, old); }
        return TRUE;
    case WM_USER + 106:                                 /* TDM_SET_PROGRESS_BAR_POS */
        if (t) { LRESULT old = t->ppos; t->ppos = (int)wp; InvalidateRect(d, &t->rprog, FALSE); SetWindowLongPtrA(d, DWLP_MSGRESULT, old); }
        return TRUE;
    case WM_USER + 107:                                 /* TDM_SET_PROGRESS_BAR_MARQUEE */
        if (t) { t->marquee = wp != 0; KillTimer(d, 1); if (t->marquee || (t->c.dwFlags & TDF_CALLBACK_TIMER_)) SetTimer(d, 1, 200, NULL); InvalidateRect(d, &t->rprog, FALSE); }
        return TRUE;
    case WM_USER + 108:                                 /* TDM_SET_ELEMENT_TEXT: the layout follows */
    case WM_USER + 114: {                               /* TDM_UPDATE_ELEMENT_TEXT: same size */
        TDTXT *e;
        if (!t) break;
        if (wp == 3) { wfree34(&t->instr); t->instr = str34(t->c.hInstance, (LPCWSTR)lp); }
        else if ((e = elem34(t, (int)wp)) != NULL) links34(t, e, str34(t->c.hInstance, (LPCWSTR)lp));
        else return TRUE;
        if (msg == WM_USER + 108) layout34(t); else InvalidateRect(d, NULL, FALSE);
        return TRUE;
    }
    case WM_USER + 110: {                               /* TDM_CLICK_RADIO_BUTTON */
        int i;
        if (!t) break;
        for (i = 0; i < t->nradio; i++) SendMessageA(t->radio[i], BM_SETCHECK, t->radioid[i] == (int)wp, 0);
        cb34(t, TDN_RADIO_BUTTON_CLICKED_, wp, 0);
        return TRUE;
    }
    case WM_USER + 111: {                               /* TDM_ENABLE_BUTTON */
        int i;
        if (t) for (i = 0; i < t->nbtn; i++) if (t->btn[i].id == (int)wp) EnableWindow(t->btn[i].w, lp != 0);
        return TRUE;
    }
    case WM_USER + 112: {                               /* TDM_ENABLE_RADIO_BUTTON */
        int i;
        if (t) for (i = 0; i < t->nradio; i++) if (t->radioid[i] == (int)wp) EnableWindow(t->radio[i], lp != 0);
        return TRUE;
    }
    case WM_USER + 113:                                 /* TDM_CLICK_VERIFICATION */
        if (t && t->hverify) {
            SendMessageA(t->hverify, BM_SETCHECK, wp ? 1 : 0, 0);
            if (lp) SetFocus(t->hverify);
            cb34(t, TDN_VERIFICATION_CLICKED_, wp != 0, 0);
        }
        return TRUE;
    case WM_USER + 115:                                 /* TDM_SET_BUTTON_ELEVATION_REQUIRED_STATE: no UAC here */
        return TRUE;
    case WM_USER + 116:                                 /* TDM_UPDATE_ICON */
        if (t) {
            if (wp == 0) t->mainicon = icon34(t, (LPCWSTR)lp, (t->c.dwFlags & TDF_USE_HICON_MAIN_) != 0);
            else t->footicon = icon34(t, (LPCWSTR)lp, (t->c.dwFlags & TDF_USE_HICON_FOOTER_) != 0);
            layout34(t);
        }
        return TRUE;
    }
    return FALSE;
}

static void free34(TDS *t)
{
    wfree34(&t->title); wfree34(&t->instr); txfree34(&t->content); txfree34(&t->expinfo);
    wfree34(&t->expctl); wfree34(&t->collctl); wfree34(&t->verif); txfree34(&t->footer);
    HeapFree(GetProcessHeap(), 0, t);
}

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
REXAPI HRESULT WINAPI rex_TaskDialogIndirect(const RX_TDC *cfg, int *pButton, int *pRadio, BOOL *pVerify)
{
    TDS *t; INT_PTR r;
    /* an empty dialog: popup, caption, system menu, the font named; no controls */
    WORD tmpl[64]; int k = 0;
    static const WCHAR face[] = L"MS Sans Serif";
    int i;
    if (pButton) *pButton = 0;
    if (pRadio) *pRadio = 0;
    if (pVerify) *pVerify = FALSE;
    rexsh_trace("TaskDialogIndirect", "", cfg ? cfg->cbSize : 0, cfg ? cfg->dwFlags : 0);
    if (!cfg || cfg->cbSize != sizeof(RX_TDC)) return E_INVALIDARG;
    if (!g_dtw) {
        g_dtw = (P_DTW)w34("DrawTextW"); g_cww = (P_CWW)w34("CreateWindowExW"); g_swtw = (P_SWTW)w34("SetWindowTextW");
        g_lsw = (P_LSW)w34("LoadStringW"); g_dbipw = (P_DBIPW)w34("DialogBoxIndirectParamW");
        g_gtepw = (P_GTEPW)GetProcAddress(GetModuleHandleA("GDI32.DLL"), "GetTextExtentPointW");
        g_tow = (P_TOW)GetProcAddress(GetModuleHandleA("GDI32.DLL"), "TextOutW");
    }
    if (!g_dbipw || !g_cww) return E_NOTIMPL;
    t = (TDS *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *t);
    if (!t) return E_OUTOFMEMORY;
    t->c = *cfg;
    strings34(t);
    /* DLGTEMPLATE (DWORD aligned in the array) */
    *(DWORD *)&tmpl[k] = WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_SETFONT; k += 2;
    *(DWORD *)&tmpl[k] = 0; k += 2;      /* extended style */
    tmpl[k++] = 0;                       /* cdit */
    tmpl[k++] = 0; tmpl[k++] = 0; tmpl[k++] = 100; tmpl[k++] = 50;
    tmpl[k++] = 0;                       /* menu */
    tmpl[k++] = 0;                       /* class */
    tmpl[k++] = 0;                       /* title (set later) */
    tmpl[k++] = 8;                       /* point size */
    for (i = 0; face[i]; i++) tmpl[k++] = face[i];
    tmpl[k++] = 0;
    r = g_dbipw(t->c.hInstance ? t->c.hInstance : GetModuleHandleA(NULL), (LPCDLGTEMPLATEW)(void *)tmpl,
                cfg->hwndParent, proc34, (LPARAM)t);
    if (r == -1 && !t->done) {
        DWORD e = GetLastError();
        free34(t);
        return e ? HRESULT_FROM_WIN32(e) : E_FAIL;
    }
    if (pButton) *pButton = t->result;
    if (pRadio) *pRadio = t->radiores;
    if (pVerify) *pVerify = t->verifyres;
    free34(t);
    return S_OK;
}

REXAPI HRESULT WINAPI rex_TaskDialog(HWND owner, HINSTANCE hi, LPCWSTR title, LPCWSTR instr, LPCWSTR content,
                                     DWORD buttons, LPCWSTR icon, int *pButton)
{
    RX_TDC c;
    memset(&c, 0, sizeof c);
    c.cbSize = sizeof c;
    c.hwndParent = owner;
    c.hInstance = hi;
    c.dwCommonButtons = buttons;
    c.pszWindowTitle = title;
    c.pszMainInstruction = instr;
    c.pszContent = content;
    c.pszMainIcon = icon;
    c.dwFlags = TDF_POSITION_RELATIVE_TO_WINDOW_;
    return rex_TaskDialogIndirect(&c, pButton, NULL, NULL);
}
