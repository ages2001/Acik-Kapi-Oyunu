/*
 * rexuni4.c - REXUNI.DLL batch 4: menus, dialogs, resources, locale/string
 *             information and the remaining kernel32/shell32 *W calls that
 *             exist only as non-working stubs on Windows 9x
 * by ages2001
 *
 * Model (as in rexuni2.c): windows and dialogs are created through the ANSI
 * API, so the system talks ANSI to them; every *W call the application makes
 * is converted on the way in and out.  Dialog templates in a PE file are
 * always stored in Unicode, so DialogBoxParamW/CreateDialogParamW by
 * resource ID load exactly the same template through the A function.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"

#define U

static FARPROC up4(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll);
    if (!m) m = LoadLibraryA(dll);
    return m ? GetProcAddress(m, fn) : NULL;
}
static int intres(const void *p) { return ((ULONG_PTR)p >> 16) == 0; }
static LPCSTR resname(LPCWSTR w, char *buf, int cb)
{
    if (!w) return NULL;
    if (intres(w)) return (LPCSTR)w;
    if (!WideCharToMultiByte(CP_ACP, 0, w, -1, buf, cb, NULL, NULL)) buf[0] = 0;
    return buf;
}
#include "unidev.h"
static char *wa4(LPCWSTR w, char *buf, int cb)
{
    if (!w) return NULL;
    if (!WideCharToMultiByte(CP_ACP, 0, w, -1, buf, cb, NULL, NULL)) buf[0] = 0;
    undev(buf);
    return buf;
}
static int aw4(const char *a, int na, LPWSTR w, int cch)
{ return MultiByteToWideChar(CP_ACP, 0, a ? a : "", na, w, cch); }
static int wlen4(LPCWSTR w) { int n = 0; if (w) while (w[n]) n++; return n; }

/* ---- resources ----------------------------------------------------------- */
U HMENU WINAPI rexu_LoadMenuW(HINSTANCE h, LPCWSTR n)
{ char a[256]; return LoadMenuA(h, resname(n, a, sizeof a)); }
U HACCEL WINAPI rexu_LoadAcceleratorsW(HINSTANCE h, LPCWSTR n)
{ char a[256]; return LoadAcceleratorsA(h, resname(n, a, sizeof a)); }
U HBITMAP WINAPI rexu_LoadBitmapW(HINSTANCE h, LPCWSTR n)
{ char a[256]; return LoadBitmapA(h, resname(n, a, sizeof a)); }
U HANDLE WINAPI rexu_LoadImageW(HINSTANCE h, LPCWSTR n, UINT t, int cx, int cy, UINT f)
{
    typedef HANDLE (WINAPI *P)(HINSTANCE, LPCSTR, UINT, int, int, UINT);
    P li = (P)up4("USER32.DLL", "LoadImageA");
    char a[MAX_PATH * 2]; HANDLE r;
    if (!li) return NULL;
    r = li(h, resname(n, a, sizeof a), t, cx, cy, f);
    if (!r && h && !(f & LR_LOADFROMFILE) && ((ULONG_PTR)n >> 16) == 0 && (ULONG_PTR)n >= 0x8000)
        r = li(h, (LPCSTR)((ULONG_PTR)n & 0x7FFF), t, cx, cy, f);      /* lowered by REXSETUP (rexpe_low_resids) */
    return r;
}

/* ---- dialogs --------------------------------------------------------------- */
INT_PTR CALLBACK rexu5_dlgthunk(HWND h, UINT m, WPARAM wp, LPARAM lp);
LPARAM rexu5_dlgctx(DLGPROC app, LPARAM lp);
#define DLGWRAP(proc, lp) (proc ? rexu5_dlgthunk : NULL), (proc ? rexu5_dlgctx(proc, lp) : lp)
U INT_PTR WINAPI rexu_DialogBoxParamW(HINSTANCE h, LPCWSTR t, HWND p, DLGPROC proc, LPARAM lp)
{ char a[256]; return DialogBoxParamA(h, resname(t, a, sizeof a), p, DLGWRAP(proc, lp)); }
U HWND WINAPI rexu_CreateDialogParamW(HINSTANCE h, LPCWSTR t, HWND p, DLGPROC proc, LPARAM lp)
{ char a[256]; return CreateDialogParamA(h, resname(t, a, sizeof a), p, DLGWRAP(proc, lp)); }
U INT_PTR WINAPI rexu_DialogBoxIndirectParamW(HINSTANCE h, LPCDLGTEMPLATEW t, HWND p, DLGPROC proc, LPARAM lp)
{ return DialogBoxIndirectParamA(h, (LPCDLGTEMPLATEA)t, p, DLGWRAP(proc, lp)); }   /* templates are Unicode */
U HWND WINAPI rexu_CreateDialogIndirectParamW(HINSTANCE h, LPCDLGTEMPLATEW t, HWND p, DLGPROC proc, LPARAM lp)
{ return CreateDialogIndirectParamA(h, (LPCDLGTEMPLATEA)t, p, DLGWRAP(proc, lp)); }

U BOOL WINAPI rexu_SetDlgItemTextW(HWND d, int id, LPCWSTR s)
{ char a[2048]; return SetDlgItemTextA(d, id, wa4(s, a, sizeof a)); }
U UINT WINAPI rexu_GetDlgItemTextW(HWND d, int id, LPWSTR s, int n)
{
    char a[2048]; UINT r = GetDlgItemTextA(d, id, a, sizeof a);
    if (!s || n <= 0) return r;
    aw4(a, -1, s, n);
    return (UINT)wlen4(s);
}

/* the window-text and get/set-text messages go through rexu_SendMessageW */
LRESULT WINAPI rexu_SendMessageW(HWND h, UINT m, WPARAM wp, LPARAM lp);
U LRESULT WINAPI rexu_SendDlgItemMessageW(HWND d, int id, UINT m, WPARAM wp, LPARAM lp)
{ return rexu_SendMessageW(GetDlgItem(d, id), m, wp, lp); }

/* ---- menus ------------------------------------------------------------------ */
#define REX_MF_NOSTRING (MF_BITMAP | MF_OWNERDRAW | MF_SEPARATOR)
U BOOL WINAPI rexu_AppendMenuW(HMENU m, UINT f, UINT_PTR id, LPCWSTR s)
{
    char a[512];
    return AppendMenuA(m, f, id, (f & REX_MF_NOSTRING) ? (LPCSTR)s : wa4(s, a, sizeof a));
}
U BOOL WINAPI rexu_InsertMenuW(HMENU m, UINT pos, UINT f, UINT_PTR id, LPCWSTR s)
{
    char a[512];
    return InsertMenuA(m, pos, f, id, (f & REX_MF_NOSTRING) ? (LPCSTR)s : wa4(s, a, sizeof a));
}
U BOOL WINAPI rexu_ModifyMenuW(HMENU m, UINT pos, UINT f, UINT_PTR id, LPCWSTR s)
{
    char a[512];
    return ModifyMenuA(m, pos, f, id, (f & REX_MF_NOSTRING) ? (LPCSTR)s : wa4(s, a, sizeof a));
}
U int WINAPI rexu_GetMenuStringW(HMENU m, UINT id, LPWSTR s, int n, UINT f)
{
    char a[512]; int r = GetMenuStringA(m, id, a, sizeof a, f);
    if (s && n > 0) { aw4(a, -1, s, n); return wlen4(s); }
    return r;
}

/* MENUITEMINFO: the Windows 95 size (no hbmpItem) is what 9x user32 accepts */
typedef struct { UINT cbSize, fMask, fType, fState, wID; HMENU hSubMenu;
                 HBITMAP hbmpChecked, hbmpUnchecked; ULONG_PTR dwItemData;
                 LPWSTR dwTypeData; UINT cch; } REX_MIIW;
typedef struct { UINT cbSize, fMask, fType, fState, wID; HMENU hSubMenu;
                 HBITMAP hbmpChecked, hbmpUnchecked; ULONG_PTR dwItemData;
                 LPSTR dwTypeData; UINT cch; } REX_MIIA;
#define REX_MIIM_TYPE   0x10
#define REX_MIIM_STRING 0x40
#define REX_MIIM_FTYPE  0x100
#define REX_MFT_STRING_MASK (MFT_BITMAP | MFT_SEPARATOR | MFT_OWNERDRAW)

static int mii_has_text(const REX_MIIW *w)
{
    if (w->fMask & REX_MIIM_STRING) return 1;
    return (w->fMask & REX_MIIM_TYPE) && !(w->fType & REX_MFT_STRING_MASK);
}

static void mii_w2a(const REX_MIIW *w, REX_MIIA *a, char *buf, int cb)
{
    memcpy(a, w, sizeof *a);
    a->cbSize = sizeof *a;
    a->fMask &= ~(UINT)(REX_MIIM_STRING | REX_MIIM_FTYPE | 0x80 /* MIIM_BITMAP */);
    if (w->fMask & (REX_MIIM_STRING | REX_MIIM_FTYPE)) a->fMask |= REX_MIIM_TYPE;
    if (mii_has_text(w) && w->dwTypeData) a->dwTypeData = wa4(w->dwTypeData, buf, cb);
}

U BOOL WINAPI rexu_InsertMenuItemW(HMENU m, UINT i, BOOL byp, const void *mii)
{ REX_MIIA a; char b[512]; mii_w2a((const REX_MIIW *)mii, &a, b, sizeof b); return InsertMenuItemA(m, i, byp, (LPCMENUITEMINFOA)&a); }
U BOOL WINAPI rexu_SetMenuItemInfoW(HMENU m, UINT i, BOOL byp, const void *mii)
{ REX_MIIA a; char b[512]; mii_w2a((const REX_MIIW *)mii, &a, b, sizeof b); return SetMenuItemInfoA(m, i, byp, (LPCMENUITEMINFOA)&a); }

U BOOL WINAPI rexu_GetMenuItemInfoW(HMENU m, UINT i, BOOL byp, void *mii)
{
    REX_MIIW *w = (REX_MIIW *)mii;
    REX_MIIA a; char b[512]; BOOL r;
    LPWSTR out = w->dwTypeData; UINT cch = w->cch;
    memcpy(&a, w, sizeof a);
    a.cbSize = sizeof a;
    a.fMask &= ~(UINT)(REX_MIIM_STRING | REX_MIIM_FTYPE | 0x80);
    if (w->fMask & (REX_MIIM_STRING | REX_MIIM_FTYPE)) a.fMask |= REX_MIIM_TYPE;
    a.dwTypeData = b; a.cch = sizeof b;
    r = GetMenuItemInfoA(m, i, byp, (LPMENUITEMINFOA)&a);
    if (!r) return FALSE;
    {
        UINT keepmask = w->fMask;
        memcpy(w, &a, sizeof a);
        w->cbSize = sizeof *w; w->fMask = keepmask;
    }
    if (!(a.fType & REX_MFT_STRING_MASK)) {
        if (out && cch) { aw4(b, -1, out, (int)cch); w->dwTypeData = out; w->cch = (UINT)wlen4(out); }
        else { w->dwTypeData = out; w->cch = (UINT)aw4(b, -1, NULL, 0) - 1; }
    } else w->dwTypeData = out;
    return TRUE;
}

/* ---- window class / long / keyboard / clipboard ------------------------- */
U BOOL WINAPI rexu_GetClassInfoW(HINSTANCE h, LPCWSTR cls, LPWNDCLASSW wc)
{
    WNDCLASSA a; char n[256]; BOOL r;
    r = GetClassInfoA(h, resname(cls, n, sizeof n), &a);
    if (!r) return FALSE;
    memcpy(wc, &a, sizeof a);                    /* same layout */
    wc->lpszClassName = cls;
    wc->lpszMenuName = intres(a.lpszMenuName) ? (LPCWSTR)a.lpszMenuName : NULL;
    return TRUE;
}
U LONG WINAPI rexu_GetWindowLongW(HWND h, int i) { return GetWindowLongA(h, i); }
U LONG WINAPI rexu_SetWindowLongW(HWND h, int i, LONG v) { return SetWindowLongA(h, i, v); }
U DWORD WINAPI rexu_GetClassLongW(HWND h, int i) { return GetClassLongA(h, i); }
U UINT WINAPI rexu_MapVirtualKeyW(UINT c, UINT t) { return MapVirtualKeyA(c, t); }
U UINT WINAPI rexu_RegisterClipboardFormatW(LPCWSTR n)
{ char a[256]; return RegisterClipboardFormatA(wa4(n, a, sizeof a)); }
U UINT WINAPI rexu_RegisterWindowMessageW(LPCWSTR n)
{ char a[256]; return RegisterWindowMessageA(wa4(n, a, sizeof a)); }
U HWND WINAPI rexu_FindWindowW(LPCWSTR c, LPCWSTR t)
{ char a[256], b[512]; return FindWindowA(resname(c, a, sizeof a), wa4(t, b, sizeof b)); }

/* ---- kernel32: locale / strings / version / libraries ------------------- */
U int WINAPI rexu_GetLocaleInfoW(LCID lc, LCTYPE t, LPWSTR buf, int n)
{
    char a[256]; int r;
    if (t & 0x20000000UL /* LOCALE_RETURN_NUMBER */) return GetLocaleInfoA(lc, t, (LPSTR)buf, n * 2) / 2;
    r = GetLocaleInfoA(lc, t, a, sizeof a);
    if (!r) return 0;
    if (!buf || !n) return aw4(a, -1, NULL, 0);
    return aw4(a, -1, buf, n);
}

U DWORD WINAPI rexu_GetLogicalDriveStringsW(DWORD n, LPWSTR buf)
{
    char a[256]; DWORD r = GetLogicalDriveStringsA(sizeof a, a), i;
    if (!r || r > sizeof a) return r;
    if (!buf || n <= r) return r + 1;
    for (i = 0; i <= r; i++) buf[i] = (WCHAR)(unsigned char)a[i];   /* "C:\" is ASCII */
    return r;
}

U BOOL WINAPI rexu_GetStringTypeW(DWORD t, LPCWSTR s, int n, LPWORD out)
{
    int i;
    if (n < 0) n = wlen4(s) + 1;
    for (i = 0; i < n; i++) {
        WCHAR c = s[i]; char a[4]; WORD v = 0; BOOL ok;
        int l = WideCharToMultiByte(CP_ACP, 0, &c, 1, a, sizeof a, NULL, NULL);
        ok = l > 0 && GetStringTypeA(LOCALE_USER_DEFAULT, t, a, l, &v);
        if (!ok) {                           /* unconvertible: classify basically */
            v = 0;
            if (t == CT_CTYPE1) v = (c >= 0x80) ? C1_ALPHA : 0;
        }
        out[i] = v;
    }
    return TRUE;
}

U int WINAPI rexu_LCMapStringW(LCID lc, DWORD f, LPCWSTR s, int n, LPWSTR d, int nd)
{
    char a[4096], b[8192]; int la, r;
    la = WideCharToMultiByte(CP_ACP, 0, s, n, a, sizeof a, NULL, NULL);
    if (!la) return 0;
    r = LCMapStringA(lc, f, a, la, b, sizeof b);
    if (!r) return 0;
    if (f & 0x400 /* LCMAP_SORTKEY: bytes */) {
        if (nd && d) { if (r > nd) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; } memcpy(d, b, r); }
        return r;
    }
    return aw4(b, r, nd ? d : NULL, nd);
}

typedef struct { DWORD sz, maj, min, build, plat; WCHAR csd[128]; WORD spmaj, spmin, suite;
                 BYTE type, res; } REX_OSVW;
typedef struct { DWORD sz, maj, min, build, plat; CHAR csd[128]; WORD spmaj, spmin, suite;
                 BYTE type, res; } REX_OSVA;
U BOOL WINAPI rexu_GetVersionExW(void *vi)
{
    REX_OSVW *w = (REX_OSVW *)vi;
    REX_OSVA a;
    DWORD want = w->sz;
    if (want != 276 && want != 284) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    memset(&a, 0, sizeof a);
    a.sz = 148;                                  /* OSVERSIONINFOA (9x knows no Ex) */
    if (!GetVersionExA((LPOSVERSIONINFOA)&a)) return FALSE;
    w->maj = a.maj; w->min = a.min; w->build = a.build; w->plat = a.plat;
    aw4(a.csd, -1, w->csd, 128);
    if (want == 284) { w->spmaj = w->spmin = w->suite = 0; w->type = 1; w->res = 0; }
    return TRUE;
}

U HMODULE WINAPI rexu_LoadLibraryExW(LPCWSTR f, HANDLE r, DWORD fl)
{ char a[MAX_PATH * 2]; return LoadLibraryExA(wa4(f, a, sizeof a), r, fl & 0x0BUL);   /* 9x knows 1, 2, 8 */ }

U HINSTANCE WINAPI rexu_ShellExecuteW(HWND h, LPCWSTR op, LPCWSTR f, LPCWSTR p, LPCWSTR d, INT sh)
{
    typedef HINSTANCE (WINAPI *P)(HWND, LPCSTR, LPCSTR, LPCSTR, LPCSTR, INT);
    P se = (P)up4("SHELL32.DLL", "ShellExecuteA");
    char a[64], b[MAX_PATH * 2], c[2048], e[MAX_PATH * 2];
    if (!se) return (HINSTANCE)(ULONG_PTR)ERROR_CALL_NOT_IMPLEMENTED;
    return se(h, wa4(op, a, sizeof a), wa4(f, b, sizeof b), wa4(p, c, sizeof c), wa4(d, e, sizeof e), sh);
}

/* ---- accelerators / system parameters ------------------------------------ */
U int WINAPI rexu_TranslateAcceleratorW(HWND h, HACCEL a, LPMSG m) { return TranslateAcceleratorA(h, a, m); }

static void lf_a2w(const LOGFONTA *a, LOGFONTW *w)
{
    memcpy(w, a, (size_t)((const char *)a->lfFaceName - (const char *)a));
    aw4(a->lfFaceName, -1, w->lfFaceName, LF_FACESIZE);
}
static void lf_w2a4(const LOGFONTW *w, LOGFONTA *a)
{
    memcpy(a, w, (size_t)((const char *)w->lfFaceName - (const char *)w));
    wa4(w->lfFaceName, a->lfFaceName, LF_FACESIZE);
}

/* NONCLIENTMETRICS without the Vista iPaddedBorderWidth (what 9x knows) */
typedef struct { UINT cbSize; int iBorderWidth, iScrollWidth, iScrollHeight, iCaptionWidth,
                 iCaptionHeight; LOGFONTA lfCaptionFont; int iSmCaptionWidth, iSmCaptionHeight;
                 LOGFONTA lfSmCaptionFont; int iMenuWidth, iMenuHeight; LOGFONTA lfMenuFont,
                 lfStatusFont, lfMessageFont; } REX_NCMA;
typedef struct { UINT cbSize; int iBorderWidth, iScrollWidth, iScrollHeight, iCaptionWidth,
                 iCaptionHeight; LOGFONTW lfCaptionFont; int iSmCaptionWidth, iSmCaptionHeight;
                 LOGFONTW lfSmCaptionFont; int iMenuWidth, iMenuHeight; LOGFONTW lfMenuFont,
                 lfStatusFont, lfMessageFont; int iPaddedBorderWidth; } REX_NCMW;

/* The ANSI call behind the wide one: REXSHIM's when it is loaded - it knows
 * the parameters this Windows does not (the tables of shimapi23.c) and the
 * package's REX_UIFONT / REX_FONTSMOOTH - else the system's. */
static BOOL spi_a4(UINT act, UINT ui, PVOID pv, UINT wini)
{
    typedef BOOL (WINAPI *P)(UINT, UINT, PVOID, UINT);
    static P sh; static int asked;
    if (!asked) {
        HMODULE m = GetModuleHandleA("REXSHIM.DLL");
        asked = 1;
        if (m) sh = (P)GetProcAddress(m, "SystemParametersInfoA");
    }
    return sh ? sh(act, ui, pv, wini) : SystemParametersInfoA(act, ui, pv, wini);
}
#define SystemParametersInfoA spi_a4

U BOOL WINAPI rexu_SystemParametersInfoW(UINT act, UINT ui, PVOID pv, UINT wini)
{
    switch (act) {
    case 0x29: {                                         /* SPI_GETNONCLIENTMETRICS */
        REX_NCMA a; REX_NCMW *w = (REX_NCMW *)pv;
        a.cbSize = sizeof a;
        if (!w || !SystemParametersInfoA(act, sizeof a, &a, wini)) return FALSE;
        w->iBorderWidth = a.iBorderWidth; w->iScrollWidth = a.iScrollWidth;
        w->iScrollHeight = a.iScrollHeight; w->iCaptionWidth = a.iCaptionWidth;
        w->iCaptionHeight = a.iCaptionHeight; lf_a2w(&a.lfCaptionFont, &w->lfCaptionFont);
        w->iSmCaptionWidth = a.iSmCaptionWidth; w->iSmCaptionHeight = a.iSmCaptionHeight;
        lf_a2w(&a.lfSmCaptionFont, &w->lfSmCaptionFont);
        w->iMenuWidth = a.iMenuWidth; w->iMenuHeight = a.iMenuHeight;
        lf_a2w(&a.lfMenuFont, &w->lfMenuFont); lf_a2w(&a.lfStatusFont, &w->lfStatusFont);
        lf_a2w(&a.lfMessageFont, &w->lfMessageFont);
        if (w->cbSize >= sizeof(REX_NCMW)) w->iPaddedBorderWidth = 0;
        return TRUE;
    }
    case 0x2A: {                                         /* SPI_SETNONCLIENTMETRICS */
        REX_NCMA a; const REX_NCMW *w = (const REX_NCMW *)pv;
        if (!w) return FALSE;
        a.cbSize = sizeof a;
        a.iBorderWidth = w->iBorderWidth; a.iScrollWidth = w->iScrollWidth;
        a.iScrollHeight = w->iScrollHeight; a.iCaptionWidth = w->iCaptionWidth;
        a.iCaptionHeight = w->iCaptionHeight; lf_w2a4(&w->lfCaptionFont, &a.lfCaptionFont);
        a.iSmCaptionWidth = w->iSmCaptionWidth; a.iSmCaptionHeight = w->iSmCaptionHeight;
        lf_w2a4(&w->lfSmCaptionFont, &a.lfSmCaptionFont);
        a.iMenuWidth = w->iMenuWidth; a.iMenuHeight = w->iMenuHeight;
        lf_w2a4(&w->lfMenuFont, &a.lfMenuFont); lf_w2a4(&w->lfStatusFont, &a.lfStatusFont);
        lf_w2a4(&w->lfMessageFont, &a.lfMessageFont);
        return SystemParametersInfoA(act, sizeof a, &a, wini);
    }
    case 0x1F: {                                         /* SPI_GETICONTITLELOGFONT */
        LOGFONTA a;
        if (!pv || !SystemParametersInfoA(act, sizeof a, &a, wini)) return FALSE;
        lf_a2w(&a, (LOGFONTW *)pv);
        return TRUE;
    }
    case 0x73: {                                         /* SPI_GETDESKWALLPAPER */
        char a[MAX_PATH];
        if (!pv || !SystemParametersInfoA(act, sizeof a, a, wini)) return FALSE;
        aw4(a, -1, (LPWSTR)pv, (int)ui);
        return TRUE;
    }
    case 0x14: {                                         /* SPI_SETDESKWALLPAPER */
        char a[MAX_PATH];
        return SystemParametersInfoA(act, ui, pv ? wa4((LPCWSTR)pv, a, sizeof a) : NULL, wini);
    }
    default:                                             /* numeric parameters */
        return SystemParametersInfoA(act, ui, pv, wini);
    }
}
#undef SystemParametersInfoA
