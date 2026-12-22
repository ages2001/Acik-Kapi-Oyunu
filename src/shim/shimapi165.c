/*
 * shimapi165.c - RetroExtender shim, batch 165: the page setup dialog, menu
 *                items by place, private data and other functions current
 *                programs ask for (Office 2007, Acrobat Reader)
 * by ages2001
 *
 *   comdlg32  PageSetupDlg (Windows 95, NT 3.51): paper, source, orientation
 *             and margins, over the system's own PrintDlg and printer driver
 *   user32    GetMenuItemRect MenuItemFromPoint SetLayeredWindowAttributes
 *   shell32   SHGetImageList (the system's icon lists as an interface)
 *   kernel32  GetSystemDefaultLocaleName EnumLanguageGroupLocales
 *   advapi32  LsaStorePrivateData LsaRetrievePrivateData
 *   mpr       WNetAddConnection3 WNetGetProviderName
 *   userenv   GetProfileType
 *
 * Timer queues are in shimapi12.c.
 */
#include <windows.h>
#include <commdlg.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI
static FARPROC sys165(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll);
    if (!m) m = LoadLibraryA(dll);
    return m ? GetProcAddress(m, fn) : NULL;
}
static BOOL bad165(DWORD e) { SetLastError(e); return FALSE; }
static void cpw165(WCHAR *d, const WCHAR *s, int n) { while (n > 1 && *s) { *d++ = *s++; n--; } *d = 0; }
#ifdef _WIN64
#define GETP165(w) GetWindowLongPtrA(w, DWLP_USER)
#define SETP165(w, p) SetWindowLongPtrA(w, DWLP_USER, (LONG_PTR)(p))
#else
#define GETP165(w) GetWindowLongA(w, DWL_USER)
#define SETP165(w, p) SetWindowLongA(w, DWL_USER, (LONG)(p))
#endif

/* ---- page setup ------------------------------------------------------------ */
/* PAGESETUPDLG, both forms: only the types of the strings differ */
typedef struct {
    DWORD lStructSize; HWND hwndOwner; HGLOBAL hDevMode, hDevNames; DWORD Flags; POINT ptPaperSize; RECT rtMinMargin, rtMargin; HINSTANCE hInstance;
    LPARAM lCustData; void *hook, *paint; const void *tmpl; HGLOBAL hTmpl;
} PSD165;
#define PSD_MINMARGINS_ 0x1
#define PSD_MARGINS_ 0x2
#define PSD_INCHES_ 0x4
#define PSD_MM_ 0x8
#define PSD_NOMARGINS_ 0x10
#define PSD_NOPRINTER_ 0x20
#define PSD_NOWARNING_ 0x80
#define PSD_NOORIENT_ 0x100
#define PSD_NOPAPER_ 0x200
#define PSD_RETURNDEFAULT_ 0x400
#define PSD_HOOK_ 0x2000
#define PSD_TEMPLATE_ 0x8000
#define PSD_TEMPLATEHANDLE_ 0x20000
typedef struct { PSD165 *p; int wide, mm; RECT min, mar; char dev[64], port[64]; WCHAR devw[64], portw[64]; } PS165;
enum { ID_PAPER = 1137, ID_SOURCE = 1138, ID_PORT = 1056, ID_LAND = 1057, ID_LEFT = 1155, ID_TOP = 1156, ID_RIGHT = 1157, ID_BOTTOM = 1158, ID_PRN = 1026 };
/* the device mode's fields, whichever form it has */
#define DM(s, f) (*((s)->wide ? &((DEVMODEW *)dm)->f : &((DEVMODEA *)dm)->f))
static DWORD caps165(PS165 *s, WORD what, void *out)
{
    void *dm = s->p->hDevMode ? GlobalLock(s->p->hDevMode) : NULL; DWORD r;
    typedef DWORD (WINAPI *PA)(LPCSTR, LPCSTR, WORD, LPSTR, const DEVMODEA *); typedef DWORD (WINAPI *PW)(LPCWSTR, LPCWSTR, WORD, LPWSTR, const DEVMODEW *);
    if (s->wide) { PW f = (PW)sys165("WINSPOOL.DRV", "DeviceCapabilitiesW"); r = f ? f(s->devw, s->portw, what, (LPWSTR)out, (DEVMODEW *)dm) : 0; }
    else { PA f = (PA)sys165("WINSPOOL.DRV", "DeviceCapabilitiesA"); r = f ? f(s->dev, s->port, what, (LPSTR)out, (DEVMODEA *)dm) : 0; }
    if (dm) GlobalUnlock(s->p->hDevMode);
    return r == 0xFFFFFFFFUL ? 0 : r;
}
static void names165(PS165 *s)
{
    DEVNAMES *n = s->p->hDevNames ? (DEVNAMES *)GlobalLock(s->p->hDevNames) : NULL;
    s->dev[0] = s->port[0] = 0; s->devw[0] = s->portw[0] = 0;
    if (!n) return;
    if (s->wide) { cpw165(s->devw, (WCHAR *)n + n->wDeviceOffset, 64); cpw165(s->portw, (WCHAR *)n + n->wOutputOffset, 64); }
    else { rexl_strcpyn(s->dev, (char *)n + n->wDeviceOffset, 64); rexl_strcpyn(s->port, (char *)n + n->wOutputOffset, 64); }
    GlobalUnlock(s->p->hDevNames);
}
/* the default printer, or the "Print Setup" dialog; 0: none, or cancelled */
static int printer165(PS165 *s, HWND owner, int ask)
{
    typedef BOOL (WINAPI *PW)(PRINTDLGW *); typedef BOOL (WINAPI *PA)(PRINTDLGA *); PW fw = (PW)sys165("COMDLG32.DLL", "PrintDlgW"); PA fa = (PA)sys165("COMDLG32.DLL", "PrintDlgA"); int ok;
    if (s->wide ? !fw : !fa) return 0;
    if (s->wide) { PRINTDLGW d; memset(&d, 0, sizeof d); d.lStructSize = sizeof d; d.hwndOwner = owner; d.hDevMode = s->p->hDevMode; d.hDevNames = s->p->hDevNames; d.Flags = ask ? PD_PRINTSETUP : PD_RETURNDEFAULT; if (!ask) d.hDevMode = d.hDevNames = NULL; ok = fw(&d); if (ok) { s->p->hDevMode = d.hDevMode; s->p->hDevNames = d.hDevNames; } }
    else { PRINTDLGA d; memset(&d, 0, sizeof d); d.lStructSize = sizeof d; d.hwndOwner = owner; d.hDevMode = s->p->hDevMode; d.hDevNames = s->p->hDevNames; d.Flags = ask ? PD_PRINTSETUP : PD_RETURNDEFAULT; if (!ask) d.hDevMode = d.hDevNames = NULL; ok = fa(&d); if (ok) { s->p->hDevMode = d.hDevMode; s->p->hDevNames = d.hDevNames; } }
    if (ok) names165(s);
    return ok;
}
static LONG unit165(const PS165 *s, LONG tenth_mm) { return s->mm ? tenth_mm * 10 : MulDiv(tenth_mm, 1000, 254); }
/* the paper's size, and the edge the printer cannot reach */
static void paper165(PS165 *s)
{
    void *dm = s->p->hDevMode ? GlobalLock(s->p->hDevMode) : NULL; HDC ic; POINT sz = { 2100, 2970 }; int i, n, land = 0;
    if (dm) {
        short id = (DM(s, dmFields) & DM_PAPERSIZE) ? DM(s, dmPaperSize) : 0;
        land = (DM(s, dmFields) & DM_ORIENTATION) && DM(s, dmOrientation) == DMORIENT_LANDSCAPE;
        if ((DM(s, dmFields) & DM_PAPERWIDTH) && (DM(s, dmFields) & DM_PAPERLENGTH) && DM(s, dmPaperWidth) > 0 && DM(s, dmPaperLength) > 0) { sz.x = DM(s, dmPaperWidth); sz.y = DM(s, dmPaperLength); }
        n = (int)caps165(s, DC_PAPERS, NULL);
        if (id > 0 && n > 0 && n < 1000) {
            WORD *w = (WORD *)HeapAlloc(GetProcessHeap(), 0, n * (2 + sizeof(POINT))); POINT *p = (POINT *)(w + n);
            if (w && (int)caps165(s, DC_PAPERS, w) == n && (int)caps165(s, DC_PAPERSIZE, p) == n) for (i = 0; i < n; i++) if (w[i] == (WORD)id) { POINT q; memcpy(&q, (BYTE *)p + i * sizeof q, sizeof q); if (q.x > 0 && q.y > 0) sz = q; break; }
            if (w) HeapFree(GetProcessHeap(), 0, w);
        }
    }
    if (land) { LONG t = sz.x; sz.x = sz.y; sz.y = t; }
    s->p->ptPaperSize.x = unit165(s, sz.x); s->p->ptPaperSize.y = unit165(s, sz.y);
    memset(&s->min, 0, sizeof s->min);
    ic = s->wide ? CreateICW(NULL, s->devw, NULL, (DEVMODEW *)dm) : CreateICA(NULL, s->dev, NULL, (DEVMODEA *)dm);
    if (!ic) ic = s->wide ? CreateICW(L"WINSPOOL", s->devw, s->portw, (DEVMODEW *)dm) : CreateICA("WINSPOOL", s->dev, s->port, (DEVMODEA *)dm);
    if (ic) {
        POINT off = { 0, 0 }, pg = { 0, 0 }; int dx = GetDeviceCaps(ic, LOGPIXELSX), dy = GetDeviceCaps(ic, LOGPIXELSY), k = s->mm ? 2540 : 1000;
        if (Escape(ic, GETPRINTINGOFFSET, 0, NULL, &off) <= 0) { off.x = GetDeviceCaps(ic, 112); off.y = GetDeviceCaps(ic, 113); }
        if (Escape(ic, GETPHYSPAGESIZE, 0, NULL, &pg) <= 0) { pg.x = GetDeviceCaps(ic, 110); pg.y = GetDeviceCaps(ic, 111); }
        if (dx > 0 && dy > 0) {
            s->min.left = MulDiv(off.x, k, dx); s->min.top = MulDiv(off.y, k, dy);
            if (pg.x > 0) s->min.right = MulDiv(pg.x - off.x - GetDeviceCaps(ic, HORZRES), k, dx);
            if (pg.y > 0) s->min.bottom = MulDiv(pg.y - off.y - GetDeviceCaps(ic, VERTRES), k, dy);
            if (s->min.right < 0) s->min.right = 0;
            if (s->min.bottom < 0) s->min.bottom = 0;
        }
        DeleteDC(ic);
    }
    if (dm) GlobalUnlock(s->p->hDevMode);
}
static void fill165(PS165 *s, HWND w, int id, WORD names, WORD codes, int namelen, int cur)
{
    HWND c = GetDlgItem(w, id); int n = (int)caps165(s, names, NULL), i, sz = s->wide ? 2 : 1; BYTE *b; WORD *k;
    SendMessageA(c, CB_RESETCONTENT, 0, 0);
    if (n <= 0 || n > 1000 || (int)caps165(s, codes, NULL) < n) { EnableWindow(c, FALSE); return; }
    b = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n * (namelen * sz + 2) + 64); if (!b) return;
    k = (WORD *)(b + n * namelen * sz); caps165(s, names, b); caps165(s, codes, k);
    for (i = 0; i < n; i++) {
        WCHAR t[72]; char ta[72]; int r;
        if (s->wide) { memcpy(t, b + i * namelen * 2, namelen * 2); t[namelen] = 0; r = (int)SendMessageW(c, CB_ADDSTRING, 0, (LPARAM)t); }
        else { memcpy(ta, b + i * namelen, namelen); ta[namelen] = 0; r = (int)SendMessageA(c, CB_ADDSTRING, 0, (LPARAM)ta); }
        if (r >= 0) { SendMessageA(c, CB_SETITEMDATA, r, k[i]); if (k[i] == (WORD)cur) SendMessageA(c, CB_SETCURSEL, r, 0); }
    }
    if (SendMessageA(c, CB_GETCURSEL, 0, 0) < 0) SendMessageA(c, CB_SETCURSEL, 0, 0);
    EnableWindow(c, !(s->p->Flags & PSD_NOPAPER_));
    HeapFree(GetProcessHeap(), 0, b);
}
static const int g_edit165[4] = { ID_LEFT, ID_TOP, ID_RIGHT, ID_BOTTOM };
static void show165(PS165 *s, HWND w)
{
    void *dm = s->p->hDevMode ? GlobalLock(s->p->hDevMode) : NULL; int paper = 0, src = 0, land = 0, i, d; char t[32], dec[4];
    if (dm) { paper = DM(s, dmPaperSize); src = DM(s, dmDefaultSource); land = (DM(s, dmFields) & DM_ORIENTATION) && DM(s, dmOrientation) == DMORIENT_LANDSCAPE; GlobalUnlock(s->p->hDevMode); }
    fill165(s, w, ID_PAPER, DC_PAPERNAMES, DC_PAPERS, 64, paper); fill165(s, w, ID_SOURCE, DC_BINNAMES, DC_BINS, 24, src);
    CheckRadioButton(w, ID_PORT, ID_LAND, land ? ID_LAND : ID_PORT);
    if (!GetProfileStringA("intl", "sDecimal", ".", dec, sizeof dec)) lstrcpyA(dec, ".");
    for (i = 0; i < 4; i++) {
        LONG v = ((LONG *)&s->mar)[i]; if (s->mm) v *= 10;             /* millimetres: 25,4 ; inches: 1,25 */
        d = (int)(v % 1000); wsprintfA(t, "%ld%s%03d", v / 1000, dec, d);
        d = lstrlenA(t); while (d > 0 && t[d - 1] == '0') t[--d] = 0; if (d > 0 && t[d - 1] == dec[0]) t[d - 1] = 0;
        SetDlgItemTextA(w, g_edit165[i], t); EnableWindow(GetDlgItem(w, g_edit165[i]), !(s->p->Flags & PSD_NOMARGINS_));
    }
    EnableWindow(GetDlgItem(w, ID_PORT), !(s->p->Flags & PSD_NOORIENT_)); EnableWindow(GetDlgItem(w, ID_LAND), !(s->p->Flags & PSD_NOORIENT_));
    EnableWindow(GetDlgItem(w, ID_PRN), !(s->p->Flags & PSD_NOPRINTER_));
}
static void setdm165(PS165 *s, int field, short v)
{
    void *dm = s->p->hDevMode ? GlobalLock(s->p->hDevMode) : NULL;
    if (!dm) return;
    if (field == DM_PAPERSIZE) { DM(s, dmPaperSize) = v; DM(s, dmFields) = (DM(s, dmFields) & ~(DM_PAPERWIDTH | DM_PAPERLENGTH)) | DM_PAPERSIZE; }
    else if (field == DM_ORIENTATION) { DM(s, dmOrientation) = v; DM(s, dmFields) |= DM_ORIENTATION; }
    else { DM(s, dmDefaultSource) = v; DM(s, dmFields) |= DM_DEFAULTSOURCE; }
    GlobalUnlock(s->p->hDevMode);
}
/* the four numbers; 0: one of them is none, or they leave no room on the paper */
static int margins165(PS165 *s, HWND w)
{
    int i; char t[32], *p; LONG v[4];
    if (s->p->Flags & PSD_NOMARGINS_) return 1;
    for (i = 0; i < 4; i++) {
        LONG a = 0, f = 0, k = 1000; int n = 0;
        GetDlgItemTextA(w, g_edit165[i], t, sizeof t);
        for (p = t; *p == ' '; p++) ;
        for (; *p >= '0' && *p <= '9' && a < 100000; p++, n++) a = a * 10 + (*p - '0');
        if (*p == '.' || *p == ',') for (p++; *p >= '0' && *p <= '9'; p++, n++) if (k > 1) { k /= 10; f += (*p - '0') * k; }
        v[i] = a * 1000 + f; if (s->mm) v[i] = (v[i] + 5) / 10;
        if (!n || v[i] < ((LONG *)&s->min)[i]) {
            if (!n || (s->p->Flags & PSD_MINMARGINS_)) { MessageBeep(MB_ICONEXCLAMATION); SetFocus(GetDlgItem(w, g_edit165[i])); SendDlgItemMessageA(w, g_edit165[i], EM_SETSEL, 0, -1); return 0; }
        }
    }
    if (v[0] + v[2] >= s->p->ptPaperSize.x || v[1] + v[3] >= s->p->ptPaperSize.y) { MessageBoxA(w, "The margins leave no room on the page. Enter smaller ones.", "Page Setup", MB_OK | MB_ICONEXCLAMATION); SetFocus(GetDlgItem(w, ID_LEFT)); return 0; }
    memcpy(&s->mar, v, sizeof v);
    return 1;
}
static BOOL CALLBACK proc165(HWND w, UINT m, WPARAM a, LPARAM l)
{
    PS165 *s = (PS165 *)GETP165(w); int c;
    if (m == WM_INITDIALOG) {
        RECT r, o; HWND h;
        s = (PS165 *)l; SETP165(w, s);
        SendDlgItemMessageA(w, ID_LEFT, EM_LIMITTEXT, 10, 0); SendDlgItemMessageA(w, ID_TOP, EM_LIMITTEXT, 10, 0); SendDlgItemMessageA(w, ID_RIGHT, EM_LIMITTEXT, 10, 0); SendDlgItemMessageA(w, ID_BOTTOM, EM_LIMITTEXT, 10, 0);
        show165(s, w);
        GetWindowRect(w, &r); h = s->p->hwndOwner;
        if (h && IsWindowVisible(h) && !IsIconic(h)) GetWindowRect(h, &o); else SetRect(&o, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
        {
            int x = o.left + (o.right - o.left - (r.right - r.left)) / 2, y = o.top + (o.bottom - o.top - (r.bottom - r.top)) / 2, mx = GetSystemMetrics(SM_CXSCREEN) - (r.right - r.left), my = GetSystemMetrics(SM_CYSCREEN) - (r.bottom - r.top);
            SetWindowPos(w, NULL, x > mx ? mx : x < 0 ? 0 : x, y > my ? my : y < 0 ? 0 : y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        if ((s->p->Flags & PSD_HOOK_) && s->p->hook) ((UINT (CALLBACK *)(HWND, UINT, WPARAM, LPARAM))s->p->hook)(w, m, a, (LPARAM)s->p);
        return TRUE;
    }
    if (!s) return FALSE;
    if ((s->p->Flags & PSD_HOOK_) && s->p->hook && ((UINT (CALLBACK *)(HWND, UINT, WPARAM, LPARAM))s->p->hook)(w, m, a, l)) return TRUE;
    if (m != WM_COMMAND) return FALSE;
    switch (LOWORD(a)) {
    case ID_PAPER: case ID_SOURCE:
        if (HIWORD(a) != CBN_SELCHANGE) break;
        c = (int)SendDlgItemMessageA(w, LOWORD(a), CB_GETCURSEL, 0, 0);
        if (c >= 0) { setdm165(s, LOWORD(a) == ID_PAPER ? DM_PAPERSIZE : DM_DEFAULTSOURCE, (short)SendDlgItemMessageA(w, LOWORD(a), CB_GETITEMDATA, c, 0)); paper165(s); }
        return TRUE;
    case ID_PORT: case ID_LAND:
        if (HIWORD(a) != BN_CLICKED) break;
        setdm165(s, DM_ORIENTATION, (short)(LOWORD(a) == ID_LAND ? DMORIENT_LANDSCAPE : DMORIENT_PORTRAIT)); paper165(s);
        return TRUE;
    case ID_PRN: margins165(s, w); if (printer165(s, w, 1)) { paper165(s); show165(s, w); } return TRUE;
    case IDOK: if (margins165(s, w)) EndDialog(w, 1); return TRUE;
    case IDCANCEL: EndDialog(w, 0); return TRUE;
    }
    return FALSE;
}
/* a dialog template built by hand: windows.h's DLGTEMPLATE, then the controls */
static WORD *ws165(WORD *p, const char *s) { do *p++ = (WORD)(BYTE)*s; while (*s++); return p; }
static WORD *ctl165(WORD *p, DLGTEMPLATE *t, DWORD style, int x, int y, int cx, int cy, int id, WORD cls, const char *text)
{
    DLGITEMTEMPLATE i;
    p = (WORD *)(((ULONG_PTR)p + 3) & ~(ULONG_PTR)3);
    i.style = style | WS_CHILD | WS_VISIBLE; i.dwExtendedStyle = 0; i.x = (short)x; i.y = (short)y; i.cx = (short)cx; i.cy = (short)cy; i.id = (WORD)id;
    memcpy(p, &i, sizeof i); p = (WORD *)((BYTE *)p + 18);
    *p++ = 0xFFFF; *p++ = cls; p = ws165(p, text); *p++ = 0;
    t->cdit++;
    return p;
}
static BOOL setup165(PSD165 *p, int wide)
{
    PS165 s; DWORD tb[512], fl; DLGTEMPLATE *t = (DLGTEMPLATE *)tb; WORD *q; int r, old;
    if (!p || p->lStructSize < sizeof *p || (p->Flags & (PSD_TEMPLATE_ | PSD_TEMPLATEHANDLE_))) return bad165(ERROR_INVALID_PARAMETER);
    if ((p->Flags & PSD_RETURNDEFAULT_) && (p->hDevMode || p->hDevNames)) return bad165(ERROR_INVALID_PARAMETER);
    memset(&s, 0, sizeof s); s.p = p; s.wide = wide;
    if (p->Flags & PSD_MM_) s.mm = 1; else if (!(p->Flags & PSD_INCHES_)) { char b[4]; s.mm = GetProfileStringA("intl", "iMeasure", "1", b, sizeof b) && b[0] == '0'; }      /* (as the Control Panel has it) */
    if (p->hDevNames) names165(&s);
    else {
        HGLOBAL own = p->hDevMode; p->hDevMode = NULL;
        if (!printer165(&s, p->hwndOwner, 0)) {
            p->hDevMode = own;
            if (!(p->Flags & PSD_NOWARNING_)) MessageBoxA(p->hwndOwner, "No printer is installed. Install one with Print Manager first.", "Page Setup", MB_OK | MB_ICONEXCLAMATION);
            return FALSE;                                /* (CommDlgExtendedError has PrintDlg's reason) */
        }
        if (own) { if (p->hDevMode) GlobalFree(p->hDevMode); p->hDevMode = own; }
    }
    paper165(&s);
    if (p->Flags & PSD_MARGINS_) s.mar = p->rtMargin; else { LONG v = s.mm ? 2540 : 1000; SetRect(&s.mar, v, v, v, v); }
    if ((p->Flags & PSD_MINMARGINS_) && !IsRectEmpty(&p->rtMinMargin)) s.min = p->rtMinMargin;
    if (!(p->Flags & PSD_RETURNDEFAULT_)) {
        memset(tb, 0, sizeof tb); fl = CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP | WS_GROUP; old = LOBYTE(LOWORD(GetVersion())) < 4 && !(GetVersion() & 0x80000000UL);
        t->style = WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_SETFONT | WS_VISIBLE; t->cx = 240; t->cy = 150;
        q = (WORD *)((BYTE *)t + 18); *q++ = 0; *q++ = 0; q = ws165(q, "Page Setup"); *q++ = 8; q = ws165(q, old ? "MS Sans Serif" : "MS Shell Dlg");
        q = ctl165(q, t, BS_GROUPBOX, 8, 6, 224, 48, -1, 0x80, "Paper");
        q = ctl165(q, t, SS_LEFT, 16, 20, 36, 8, -1, 0x82, "Si&ze:"); q = ctl165(q, t, fl, 60, 18, 164, 100, ID_PAPER, 0x85, "");
        q = ctl165(q, t, SS_LEFT, 16, 38, 36, 8, -1, 0x82, "&Source:"); q = ctl165(q, t, fl, 60, 36, 164, 80, ID_SOURCE, 0x85, "");
        q = ctl165(q, t, BS_GROUPBOX, 8, 60, 70, 56, -1, 0x80, "Orientation");
        q = ctl165(q, t, BS_AUTORADIOBUTTON | WS_TABSTOP | WS_GROUP, 16, 76, 56, 10, ID_PORT, 0x80, "P&ortrait"); q = ctl165(q, t, BS_AUTORADIOBUTTON, 16, 94, 56, 10, ID_LAND, 0x80, "L&andscape");
        q = ctl165(q, t, BS_GROUPBOX | WS_GROUP, 86, 60, 146, 56, -1, 0x80, s.mm ? "Margins (millimeters)" : "Margins (inches)");
#define ED165 (WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL)
        q = ctl165(q, t, SS_LEFT, 94, 78, 24, 8, -1, 0x82, "&Left:"); q = ctl165(q, t, ED165, 120, 76, 34, 12, ID_LEFT, 0x81, "");
        q = ctl165(q, t, SS_LEFT, 164, 78, 24, 8, -1, 0x82, "&Right:"); q = ctl165(q, t, ED165, 190, 76, 34, 12, ID_RIGHT, 0x81, "");
        q = ctl165(q, t, SS_LEFT, 94, 97, 24, 8, -1, 0x82, "&Top:"); q = ctl165(q, t, ED165, 120, 95, 34, 12, ID_TOP, 0x81, "");
        q = ctl165(q, t, SS_LEFT, 164, 97, 25, 8, -1, 0x82, "&Bottom:"); q = ctl165(q, t, ED165, 190, 95, 34, 12, ID_BOTTOM, 0x81, "");
        q = ctl165(q, t, BS_DEFPUSHBUTTON | WS_TABSTOP | WS_GROUP, 72, 128, 50, 14, IDOK, 0x80, "OK"); q = ctl165(q, t, BS_PUSHBUTTON | WS_TABSTOP, 127, 128, 50, 14, IDCANCEL, 0x80, "Cancel");
        ctl165(q, t, BS_PUSHBUTTON | WS_TABSTOP, 182, 128, 50, 14, ID_PRN, 0x80, "&Printer...");
        r = (int)DialogBoxIndirectParamA(p->hInstance ? p->hInstance : GetModuleHandleA(NULL), t, p->hwndOwner, (DLGPROC)proc165, (LPARAM)&s);
        if (r != 1) return FALSE;
    }
    p->rtMargin = s.mar; p->rtMinMargin = s.min;
    p->Flags = (p->Flags & ~(DWORD)(PSD_INCHES_ | PSD_MM_)) | (s.mm ? PSD_MM_ : PSD_INCHES_);
    return TRUE;
}
REXAPI BOOL WINAPI rex_PageSetupDlgW(PSD165 *p) { typedef BOOL (WINAPI *P)(PSD165 *); P f = (P)sys165("COMDLG32.DLL", "PageSetupDlgW"); return f ? f(p) : setup165(p, 1); }
REXAPI BOOL WINAPI rex_PageSetupDlgA(PSD165 *p) { typedef BOOL (WINAPI *P)(PSD165 *); P f = (P)sys165("COMDLG32.DLL", "PageSetupDlgA"); return f ? f(p) : setup165(p, 0); }

/* ---- menus ------------------------------------------------------------------ */
/* The menu bar of NT 3.x: items side by side from the left edge, each as wide
 * as its text plus one base unit on either side, the next line when the window
 * ends (measured on NT 3.1's screen: Program Manager's items begin at 0, 40,
 * 104 and 176 with texts of 24, 48 and 56 pixels in the 8 pixel system font). */
static int text165(HMENU m, UINT i, HDC dc, UINT *st)
{
    char t[260], *s, *d; SIZE z; UINT f = GetMenuState(m, i, MF_BYPOSITION);
    *st = f;
    if (f == 0xFFFFFFFFU || (f & (MF_BITMAP | MF_OWNERDRAW)) || (f & MF_SEPARATOR)) return -1;
    if (!GetMenuStringA(m, i, t, sizeof t, MF_BYPOSITION)) return 0;
    for (s = d = t; *s; s++) { if (*s == '\t' || *s == '\b') break; if (*s == '&' && s[1]) s++; *d++ = *s; }
    *d = 0;
    return GetTextExtentPointA(dc, t, lstrlenA(t), &z) ? (int)z.cx : 0;
}
static HWND popup165(HMENU m)                                /* the open popup window of this menu */
{
    HWND w = NULL; char c[16];
    for (w = GetWindow(GetDesktopWindow(), GW_CHILD); w; w = GetWindow(w, GW_HWNDNEXT))
        if (IsWindowVisible(w) && GetClassNameA(w, c, sizeof c) && !lstrcmpA(c, "#32768")) {
            DWORD r = 0; if (SendMessageTimeoutA(w, 0x01E1 /* MN_GETHMENU */, 0, 0, SMTO_ABORTIFHUNG, 200, &r) && (HMENU)(ULONG_PTR)r == m) return w;
        }
    return NULL;
}
static BOOL items165(HWND h, HMENU m, UINT want, const POINT *pt, RECT *out, int *hit)       /* one item's place, or the item at a point (screen) */
{
    int n = GetMenuItemCount(m), i, x, y, bar = h && GetMenu(h) == m, hgt = GetSystemMetrics(SM_CYMENU), unit = LOWORD(GetDialogBaseUnits()); HDC dc; RECT w, c; UINT st; BOOL ok = FALSE; HGDIOBJ of;
    if (n <= 0 || (!pt && want >= (UINT)n)) return bad165(ERROR_MENU_ITEM_NOT_FOUND);
    dc = GetDC(NULL); of = SelectObject(dc, GetStockObject(SYSTEM_FONT));
    if (bar) {
        LONG s = GetWindowLongA(h, GWL_STYLE); int fx = GetSystemMetrics((s & WS_THICKFRAME) ? SM_CXFRAME : (s & WS_CAPTION) == WS_CAPTION ? SM_CXDLGFRAME : SM_CXBORDER), fy = GetSystemMetrics((s & WS_THICKFRAME) ? SM_CYFRAME : (s & WS_CAPTION) == WS_CAPTION ? SM_CYDLGFRAME : SM_CYBORDER);
        GetWindowRect(h, &w); x = w.left += fx; w.right -= fx; y = w.top + fy + ((s & WS_CAPTION) == WS_CAPTION ? GetSystemMetrics(SM_CYCAPTION) : 0);
        for (i = 0; i < n && !ok; i++) {
            int cx = text165(m, i, dc, &st);
            if (cx < 0) break;                           /* a picture, or drawn by the program: its width is not known */
            cx += 2 * unit; if (x > w.left && x + cx > w.right) { x = w.left; y += hgt; }
            SetRect(&c, x, y, x + cx, y + hgt); x += cx;
            if (pt ? PtInRect(&c, *pt) : (UINT)i == want) { ok = TRUE; if (out) *out = c; if (hit) *hit = i; }
        }
    } else {
        HWND p = popup165(m); int total = 0, b = GetSystemMetrics(SM_CYBORDER), have;
        if (p) {
            GetWindowRect(p, &w); InflateRect(&w, -b, -b); have = w.bottom - w.top;
            for (i = 0; i < n; i++) total += (GetMenuState(m, i, MF_BYPOSITION) & MF_SEPARATOR) ? 1 : 2;
            for (i = 0, x = 0; i < n && !ok && total; i++) {      /* separators are half as high as the others */
                int k = (GetMenuState(m, i, MF_BYPOSITION) & MF_SEPARATOR) ? 1 : 2;
                SetRect(&c, w.left, w.top + MulDiv(have, x, total), w.right, w.top + MulDiv(have, x + k, total)); x += k;
                if (pt ? PtInRect(&c, *pt) : (UINT)i == want) { ok = TRUE; if (out) *out = c; if (hit) *hit = i; }
            }
        }
    }
    SelectObject(dc, of); ReleaseDC(NULL, dc);
    return ok ? TRUE : bad165(ERROR_MENU_ITEM_NOT_FOUND);
}
REXAPI BOOL WINAPI rex_GetMenuItemRect(HWND h, HMENU m, UINT i, LPRECT r)
{
    typedef BOOL (WINAPI *P)(HWND, HMENU, UINT, LPRECT); P f = (P)sys165("USER32.DLL", "GetMenuItemRect");
    if (f) return f(h, m, i, r);
    return r ? items165(h, m, i, NULL, r, NULL) : bad165(ERROR_INVALID_PARAMETER);
}
REXAPI int WINAPI rex_MenuItemFromPoint(HWND h, HMENU m, POINT pt)
{
    typedef int (WINAPI *P)(HWND, HMENU, POINT); P f = (P)sys165("USER32.DLL", "MenuItemFromPoint"); int k = -1;
    if (f) return f(h, m, pt);
    return items165(h, m, 0, &pt, NULL, &k) ? k : -1;
}
/* A window without transparency is opaque: that much can be set on a system
 * that knows no layered windows, and nothing else (as before: refused) */
REXAPI BOOL WINAPI rex_SetLayeredWindowAttributes(HWND h, COLORREF key, BYTE alpha, DWORD fl)
{
    typedef BOOL (WINAPI *P)(HWND, COLORREF, BYTE, DWORD); P f = (P)sys165("USER32.DLL", "SetLayeredWindowAttributes");
    if (f) return f(h, key, alpha, fl);
    if (!IsWindow(h)) return bad165(ERROR_INVALID_WINDOW_HANDLE);
    if ((fl & 1 /* LWA_COLORKEY */) || !(fl & 2 /* LWA_ALPHA */) || alpha != 255) return bad165(ERROR_CALL_NOT_IMPLEMENTED);
    return TRUE;
}

/* ---- shell32 ------------------------------------------------------------------ */
DWORD_PTR WINAPI rex_SHGetFileInfoW(LPCWSTR p, DWORD attr, void *fi, UINT cb, UINT fl);
REXAPI HRESULT WINAPI rex_SHGetImageList(int which, const GUID *iid, void **out)
{
    typedef HRESULT (WINAPI *P)(int, const GUID *, void **); typedef HRESULT (WINAPI *Q)(HANDLE, const GUID *, void **); P f = (P)sys165("SHELL32.DLL", "SHGetImageList"); Q q; HANDLE il; static const char *const lib[] = { "RXCOMCTL.DLL", "COMCTL32.DLL" }; int i;
    struct { HICON icon; int ix; DWORD attr; WCHAR name[MAX_PATH], type[80]; } fi;
    if (f) return f(which, iid, out);
    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (which != 0 && which != 1 && which != 3) return E_INVALIDARG;            /* 32, 16, the caption's size; 48 and 256: Windows XP and Vista */
    il = (HANDLE)rex_SHGetFileInfoW(L"x.txt", FILE_ATTRIBUTE_NORMAL, &fi, sizeof fi, 0x4000 | 0x10 | (which ? 1 : 0));     /* SYSICONINDEX | USEFILEATTRIBUTES | SMALLICON */
    if (!il) return E_FAIL;
    for (i = 0; i < 2; i++) { HMODULE m = GetModuleHandleA(lib[i]); if (m && (q = (Q)GetProcAddress(m, "HIMAGELIST_QueryInterface")) != NULL) return q(il, iid, out); }
    return E_NOINTERFACE;
}

/* ---- kernel32 ----------------------------------------------------------------- */
int WINAPI rex_LCIDToLocaleName(LCID lcid, LPWSTR out, int cch, DWORD flags);          /* shimapi2.c */
REXAPI int WINAPI rex_GetSystemDefaultLocaleName(LPWSTR out, int cch)
{
    typedef int (WINAPI *P)(LPWSTR, int); P f = (P)sys165("KERNEL32.DLL", "GetSystemDefaultLocaleName");
    return f ? f(out, cch) : rex_LCIDToLocaleName(GetSystemDefaultLCID(), out, cch, 0);
}
/* which languages belong to a group (EnumSystemLanguageGroups' numbers) */
static int group165(LANGID l)
{
    static const BYTE g[][2] = { { 0x05, 2 }, { 0x0E, 2 }, { 0x15, 2 }, { 0x18, 2 }, { 0x1A, 2 }, { 0x1B, 2 }, { 0x1C, 2 }, { 0x24, 2 }, { 0x25, 3 }, { 0x26, 3 }, { 0x27, 3 }, { 0x08, 4 }, { 0x02, 5 }, { 0x19, 5 }, { 0x22, 5 }, { 0x23, 5 },
        { 0x2F, 5 }, { 0x1F, 6 }, { 0x2C, 6 }, { 0x11, 7 }, { 0x12, 8 }, { 0x1E, 11 }, { 0x0D, 12 }, { 0x01, 13 }, { 0x20, 13 }, { 0x29, 13 }, { 0x2A, 14 }, { 0x39, 15 }, { 0x49, 15 }, { 0x4A, 15 }, { 0x4B, 15 }, { 0x4E, 15 }, { 0x37, 16 }, { 0x2B, 17 } };
    int i;
    if (PRIMARYLANGID(l) == 0x04) return SUBLANGID(l) == 1 || SUBLANGID(l) == 3 || SUBLANGID(l) == 5 ? 9 : 10;
    if (l == 0x0C1A) return 5;                            /* Serbian in Cyrillic letters */
    for (i = 0; i < (int)(sizeof g / sizeof g[0]); i++) if (g[i][0] == PRIMARYLANGID(l)) return g[i][1];
    return 1;
}
typedef BOOL (CALLBACK *LGLW165)(DWORD, LCID, LPWSTR, LONG_PTR); typedef BOOL (CALLBACK *LGLA165)(DWORD, LCID, LPSTR, LONG_PTR);
static LGLW165 g_lw165; static LGLA165 g_la165; static DWORD g_lg165; static LONG_PTR g_lp165; static CRITICAL_SECTION g_cs165; static LONG volatile g_ci165;
static BOOL CALLBACK each165(LPSTR s)
{
    DWORD v = 0; char *p; WCHAR w[16]; int i;
    for (p = s; *p; p++) v = v * 16 + (DWORD)(*p <= '9' ? *p - '0' : (*p | 32) - 'a' + 10);
    if (group165(LANGIDFROMLCID(v)) != (int)g_lg165) return TRUE;
    if (g_la165) return g_la165(g_lg165, v, s, g_lp165);
    for (i = 0; s[i] && i < 15; i++) w[i] = (WCHAR)(BYTE)s[i];
    w[i] = 0;
    return g_lw165(g_lg165, v, w, g_lp165);
}
static BOOL groups165(LGLW165 w, LGLA165 a, DWORD g, DWORD fl, LONG_PTR p)
{
    BOOL r; typedef BOOL (WINAPI *E)(BOOL (CALLBACK *)(LPSTR), DWORD); E e = (E)GetProcAddress(GetModuleHandleA("REXSHIM.DLL"), "EnumSystemLocalesA");
    if ((!w && !a) || fl) return bad165(fl ? ERROR_INVALID_FLAGS : ERROR_INVALID_PARAMETER);
    if (!e) e = (E)sys165("KERNEL32.DLL", "EnumSystemLocalesA");
    if (!e) return bad165(ERROR_CALL_NOT_IMPLEMENTED);
    rexl_cs_once(&g_ci165, &g_cs165);
    EnterCriticalSection(&g_cs165); g_lw165 = w; g_la165 = a; g_lg165 = g; g_lp165 = p; r = e(each165, 1 /* LCID_INSTALLED */); LeaveCriticalSection(&g_cs165);
    return r;
}
REXAPI BOOL WINAPI rex_EnumLanguageGroupLocalesW(LGLW165 fn, DWORD g, DWORD fl, LONG_PTR p)
{ typedef BOOL (WINAPI *P)(LGLW165, DWORD, DWORD, LONG_PTR); P f = (P)sys165("KERNEL32.DLL", "EnumLanguageGroupLocalesW"); return f ? f(fn, g, fl, p) : groups165(fn, NULL, g, fl, p); }
REXAPI BOOL WINAPI rex_EnumLanguageGroupLocalesA(LGLA165 fn, DWORD g, DWORD fl, LONG_PTR p)
{ typedef BOOL (WINAPI *P)(LGLA165, DWORD, DWORD, LONG_PTR); P f = (P)sys165("KERNEL32.DLL", "EnumLanguageGroupLocalesA"); return f ? f(fn, g, fl, p) : groups165(NULL, fn, g, fl, p); }

/* ---- advapi32: private data, over the secrets NT 3.1 has already ------------------ */
typedef struct { USHORT Length, MaximumLength; PWSTR Buffer; } LSASTR165;
REXAPI LONG WINAPI rex_LsaStorePrivateData(PVOID pol, LSASTR165 *key, LSASTR165 *data)
{
    typedef LONG (WINAPI *P)(PVOID, LSASTR165 *, LSASTR165 *); typedef LONG (WINAPI *O)(PVOID, LSASTR165 *, DWORD, PVOID *); typedef LONG (WINAPI *C1)(PVOID); LONG r; PVOID h = NULL;
    P f = (P)sys165("ADVAPI32.DLL", "LsaStorePrivateData"), set = (P)sys165("ADVAPI32.DLL", "LsaSetSecret"); O op = (O)sys165("ADVAPI32.DLL", "LsaOpenSecret"), mk = (O)sys165("ADVAPI32.DLL", "LsaCreateSecret"); C1 cl = (C1)sys165("ADVAPI32.DLL", "LsaClose"), del = (C1)sys165("ADVAPI32.DLL", "LsaDelete");
    if (f) return f(pol, key, data);
    if (!set || !op || !mk || !cl || !del) return (LONG)0xC0000002L;               /* STATUS_NOT_IMPLEMENTED */
    r = op(pol, key, data ? 0x1 /* SECRET_SET_VALUE */ : 0x00010000L /* DELETE */, &h);
    if (r == (LONG)0xC0000034L && data) r = mk(pol, key, 0x1, &h);                 /* STATUS_OBJECT_NAME_NOT_FOUND: a new one */
    if (r < 0) return r;
    if (data) { r = set(h, data, NULL); cl(h); } else r = del(h);                  /* (LsaDelete closes the handle) */
    return r;
}
REXAPI LONG WINAPI rex_LsaRetrievePrivateData(PVOID pol, LSASTR165 *key, LSASTR165 **data)
{
    typedef LONG (WINAPI *P)(PVOID, LSASTR165 *, LSASTR165 **); typedef LONG (WINAPI *O)(PVOID, LSASTR165 *, DWORD, PVOID *); typedef LONG (WINAPI *QS)(PVOID, LSASTR165 **, LARGE_INTEGER *, LSASTR165 **, LARGE_INTEGER *); typedef LONG (WINAPI *C1)(PVOID); LONG r; PVOID h = NULL;
    P f = (P)sys165("ADVAPI32.DLL", "LsaRetrievePrivateData"); O op = (O)sys165("ADVAPI32.DLL", "LsaOpenSecret"); QS q = (QS)sys165("ADVAPI32.DLL", "LsaQuerySecret"); C1 cl = (C1)sys165("ADVAPI32.DLL", "LsaClose");
    if (f) return f(pol, key, data);
    if (!op || !q || !cl) return (LONG)0xC0000002L;
    if (!data) return (LONG)0xC000000DL;
    *data = NULL; r = op(pol, key, 0x2 /* SECRET_QUERY_VALUE */, &h);
    if (r < 0) return r;
    r = q(h, data, NULL, NULL, NULL); cl(h);
    return r;
}

/* ---- mpr, userenv --------------------------------------------------------------- */
#define CONN165(X, T) \
REXAPI DWORD WINAPI rex_WNetAddConnection3##X(HWND h, NETRESOURCE##X *nr, T pw, T user, DWORD fl) \
{ \
    typedef DWORD (WINAPI *P)(HWND, NETRESOURCE##X *, T, T, DWORD); typedef DWORD (WINAPI *Q)(NETRESOURCE##X *, T, T, DWORD); P f = (P)sys165("MPR.DLL", "WNetAddConnection3" #X); Q q; \
    if (f) return f(h, nr, pw, user, fl); \
    q = (Q)sys165("MPR.DLL", "WNetAddConnection2" #X); return q ? q(nr, pw, user, fl & 1 /* CONNECT_UPDATE_PROFILE */) : ERROR_NO_NETWORK; \
}
CONN165(W, LPCWSTR)
CONN165(A, LPCSTR)
REXAPI DWORD WINAPI rex_WNetGetProviderNameA(DWORD type, LPSTR buf, LPDWORD n)
{
    typedef DWORD (WINAPI *P)(DWORD, LPSTR, LPDWORD); P f = (P)sys165("MPR.DLL", "WNetGetProviderNameA"); HKEY k; char b[256]; DWORD c = sizeof b - 1, t, r;
    if (f) return f(type, buf, n);
    if (!n) return ERROR_INVALID_PARAMETER;
    if (type != 0x00020000UL /* WNNC_NET_LANMAN */) return ERROR_NO_NETWORK;
    r = (DWORD)RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Services\\LanmanWorkstation\\NetworkProvider", 0, KEY_READ, &k);
    if (r) return ERROR_NO_NETWORK;
    r = (DWORD)RegQueryValueExA(k, "Name", NULL, &t, (BYTE *)b, &c); RegCloseKey(k);
    if (r) return ERROR_NO_NETWORK;
    b[c] = 0; c = (DWORD)lstrlenA(b) + 1;
    if (*n < c || !buf) { *n = c; return ERROR_MORE_DATA; }
    lstrcpyA(buf, b);
    return ERROR_SUCCESS;
}
REXAPI DWORD WINAPI rex_WNetGetProviderNameW(DWORD type, LPWSTR buf, LPDWORD n)
{
    typedef DWORD (WINAPI *P)(DWORD, LPWSTR, LPDWORD); P f = (P)sys165("MPR.DLL", "WNetGetProviderNameW"); char b[256]; DWORD c = sizeof b, r;
    if (f) return f(type, buf, n);
    if (!n) return ERROR_INVALID_PARAMETER;
    r = rex_WNetGetProviderNameA(type, b, &c);
    if (r) return r;
    c = (DWORD)lstrlenA(b) + 1;
    if (*n < c || !buf) { *n = c; return ERROR_MORE_DATA; }
    MultiByteToWideChar(CP_ACP, 0, b, -1, buf, (int)*n);
    return ERROR_SUCCESS;
}
/* before Windows 2000: the profile is a local one unless the account names a
 * folder on a server (User Manager), which NT 3.1 does not know */
REXAPI BOOL WINAPI rex_GetProfileType(LPDWORD fl)
{
    typedef BOOL (WINAPI *P)(LPDWORD); P f = (P)sys165("USERENV.DLL", "GetProfileType");
    if (f) return f(fl);
    if (!fl) return bad165(ERROR_INVALID_PARAMETER);
    *fl = 0;
    return TRUE;
}
