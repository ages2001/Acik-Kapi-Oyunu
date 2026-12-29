/*
 * rexuni4.c - REXUNI.DLL batch 4: menus, dialogs, resources, locale/string
 *             information and the remaining kernel32/shell32 *W calls that
 *             exist only as non-working stubs on Windows 9x
 * by the Retro Driver Consortium (initial development: ages2001)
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
#include "rexlegacy.h"
#include "unitrace.h"
#include "uniface.h"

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
#include "unifit.h"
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

/* text of a menu (never a path: unifit.h) */
static char *wm4(LPCWSTR w, char *buf, int cb)
{
    if (!w) return NULL;
    if (!rexu_fit_a(w, -1, buf, cb)) buf[0] = 0;
    return buf;
}

/* ---- resources ----------------------------------------------------------- */
/* The text in a menu or dialog template is Unicode, and Windows 95 turns it
 * into its code page itself, with "_" for what that does not have.  Where a
 * template has such characters, a copy with similar ones is used (NULL: it has
 * none).  The copy is as long, so nothing moves. */
static const BYTE *res4(HINSTANCE h, LPCSTR n, LPCSTR type, DWORD *cb)      /* (never as an argument beside cb: C leaves the order open) */
{
    HRSRC r = FindResourceA(h, n, type); const BYTE *p = r ? (const BYTE *)LockResource(LoadResource(h, r)) : NULL;
    *cb = p ? SizeofResource(h, r) : 0;
    return p;
}
static int fit_run(WCHAR *s, const WCHAR *e, int *hit)               /* a text; its length with the 0 */
{
    int n = 0; WCHAR c;
    for (; s + n < e && s[n]; n++) if ((c = rexu_fit(s[n])) != s[n]) { s[n] = c; *hit = 1; }
    return n + 1;
}
static BYTE *copy4(const BYTE *p, DWORD cb) { BYTE *c = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, cb + 16); if (c) memcpy(c, p, cb); return c; }
static BYTE *fit_menu(const BYTE *p, DWORD cb)
{
    BYTE *c; WCHAR *w, *e; int hit = 0, ex, deep = 0, last[16];
    if (!p || cb < 8 || (c = copy4(p, cb)) == NULL) return NULL;
    e = (WCHAR *)(c + (cb & ~1UL)); ex = *(WORD *)c == 1;
    w = (WCHAR *)(c + 4 + *(WORD *)(c + 2)); last[0] = 0;
    while (w < e) {
        int pop, end;
        if (ex) {
            if (w + 7 > e) break;
            pop = w[6] & 1; end = w[6] & 0x80; w += 7;
        } else { pop = w[0] & MF_POPUP; end = w[0] & 0x80; w += pop ? 1 : 2; }
        w += fit_run(w, e, &hit);
        if (ex) { w = (WCHAR *)(c + (((BYTE *)w - c + 3) & ~3)); if (pop) w += 2; }
        if (pop) { if (deep == 15) break; last[deep++] = end; }
        else while (end) { if (!deep) { w = e; break; } end = last[--deep]; }
    }
    if (hit) return c;
    HeapFree(GetProcessHeap(), 0, c);
    return NULL;
}
static WCHAR *skip4(WCHAR *w, const WCHAR *e, int *hit)              /* a number (FFFFh n) or a text; hit: it is shown */
{
    int dummy;
    if (w < e && *w == 0xFFFF) return w + 2;
    if (hit) return w + fit_run(w, e, hit);
    for (dummy = 0; w + dummy < e && w[dummy]; dummy++) ;
    return w + dummy + 1;
}
LPCWSTR rexu_plain(LPCWSTR s, WCHAR *b, int cap);           /* rexuni10.c */
static BYTE *fit_dlg(const BYTE *p, DWORD cb)
{
    BYTE *c; WCHAR *w, *e; int hit = 0, ex, n; DWORD style;
    if (!p || cb < 24 || (c = copy4(p, cb)) == NULL) return NULL;
    e = (WCHAR *)(c + (cb & ~1UL)); ex = ((WORD *)c)[0] == 1 && ((WORD *)c)[1] == 0xFFFF;
    style = *(DWORD *)(c + (ex ? 12 : 0)); n = *(WORD *)(c + (ex ? 16 : 8));
    w = (WCHAR *)(c + (ex ? 26 : 18));
    w = skip4(w, e, NULL); w = skip4(w, e, NULL); w = skip4(w, e, &hit);
    if (style & 0x40 /* DS_SETFONT */) { w += ex ? 3 : 1; w = skip4(w, e, NULL); }
    while (n-- > 0 && w < e) {
        w = (WCHAR *)(c + (((BYTE *)w - c + 3) & ~3));
        w += ex ? 12 : 9;
        {   WCHAR *cl = w; int shown = w + 1 < e && w[0] == 0xFFFF && (w[1] == 0x80 || w[1] == 0x82), k; (void)cl;
            w = skip4(w, e, NULL);
            if (shown && w < e && *w != 0xFFFF) for (k = 0; w + k < e && w[k]; k++) if (w[k] >= 0x2013 && w[k] < 0x2026) { WCHAR o[2], b[4]; o[0] = w[k]; o[1] = 0; if (rexu_plain(o, b, 4) == b) { w[k] = b[0]; hit = 1; } }
            w = skip4(w, e, &hit); }
        if (w < e) w = (WCHAR *)((BYTE *)w + 2 + (ex ? *w : *w > 2 ? *w - 2 : 0));
    }
    {   BYTE *g = rexface_dlg(hit ? c : p, cb);           /* a font this system does not have (uniface.h) */
        int one = LOBYTE(LOWORD(GetVersion())) == 4 && HIBYTE(LOWORD(GetVersion())) == 0;     /* Windows 95: centred and right-aligned fields of one line (uniface.h) */
        if (g) { HeapFree(GetProcessHeap(), 0, c); if (one) rexdlg_align(g, cb + 64, 1); return g; }
        if (one && rexdlg_align(c, cb, 0)) { if (!hit) memcpy(c, p, cb); rexdlg_align(c, cb, 1); return c; } }
    if (hit) return c;
    HeapFree(GetProcessHeap(), 0, c);
    return NULL;
}
static void free4(void *p) { DWORD e = GetLastError(); if (p) HeapFree(GetProcessHeap(), 0, p); SetLastError(e); }
/* a template given as such: how long it is, is found by going through it */
static DWORD dlg_cb(const void *t)
{
    MEMORY_BASIC_INFORMATION mb;
    if (!t || !VirtualQuery((void *)t, &mb, sizeof mb)) return 0;
    return (DWORD)((BYTE *)mb.BaseAddress + mb.RegionSize - (BYTE *)t) > 0x10000UL ? 0x10000UL : (DWORD)((BYTE *)mb.BaseAddress + mb.RegionSize - (BYTE *)t);
}

U HMENU WINAPI rexu_LoadMenuW(HINSTANCE h, LPCWSTR n)
{
    char a[256]; LPCSTR r = resname(n, a, sizeof a); DWORD cb; const BYTE *t = res4(h, r, (LPCSTR)RT_MENU, &cb); BYTE *c = fit_menu(t, cb); HMENU m;
    if (!c) return LoadMenuA(h, r);
    m = LoadMenuIndirectA((const MENUTEMPLATEA *)c); free4(c);
    return m;
}
/* the menu a window class names is loaded by the system, which never comes by
 * here: rexuni8.c asks for it when the window is made.  NULL: nothing in it
 * that the system would not show */
HMENU rexu4_class_menu(HINSTANCE h, LPCSTR n)
{
    DWORD cb; const BYTE *t = res4(h, n, (LPCSTR)RT_MENU, &cb); BYTE *c = fit_menu(t, cb); HMENU m = c ? LoadMenuIndirectA((const MENUTEMPLATEA *)c) : NULL;
    free4(c);
    return m;
}
U HMENU WINAPI rexu_LoadMenuIndirectW(const MENUTEMPLATEW *t)
{
    BYTE *c = fit_menu((const BYTE *)t, dlg_cb(t)); HMENU m = LoadMenuIndirectA((const MENUTEMPLATEA *)(c ? c : (const BYTE *)t));
    free4(c);
    return m;
}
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
LPARAM rexu5_dlgbegin(DLGPROC app, LPARAM lp);
void rexu5_dlgend(LPARAM l);
HWND rexu5_dlgfixed(HWND h);                               /* (a class of the program's own may never ask the dialog procedure) */
#define DLG_CALL(R, call, copy) { \
    R r; DWORD e; LPARAM c = proc ? rexu5_dlgbegin(proc, lp) : lp; DLGPROC p = proc ? (DLGPROC)rexu5_dlgthunk : NULL; \
    r = call; e = GetLastError(); if (!r || r == (R)-1) rex_note("dialog: none, or it ended with 0 or -1", "", (DWORD)(ULONG_PTR)r, (DWORD)(ULONG_PTR)par); \
    if (proc) rexu5_dlgend(c); free4(copy); SetLastError(e); return r; }
U INT_PTR WINAPI rexu_DialogBoxParamW(HINSTANCE h, LPCWSTR t, HWND par, DLGPROC proc, LPARAM lp)
{
    char a[256]; LPCSTR n = resname(t, a, sizeof a); DWORD cb; const BYTE *r4 = res4(h, n, (LPCSTR)RT_DIALOG, &cb); BYTE *f = fit_dlg(r4, cb);
    DLG_CALL(INT_PTR, f ? DialogBoxIndirectParamA(h, (LPCDLGTEMPLATEA)f, par, p, c) : DialogBoxParamA(h, n, par, p, c), f);
}
U HWND WINAPI rexu_CreateDialogParamW(HINSTANCE h, LPCWSTR t, HWND par, DLGPROC proc, LPARAM lp)
{
    char a[256]; LPCSTR n = resname(t, a, sizeof a); DWORD cb; const BYTE *r4 = res4(h, n, (LPCSTR)RT_DIALOG, &cb); BYTE *f = fit_dlg(r4, cb);
    DLG_CALL(HWND, rexu5_dlgfixed(f ? CreateDialogIndirectParamA(h, (LPCDLGTEMPLATEA)f, par, p, c) : CreateDialogParamA(h, n, par, p, c)), f);
}
U INT_PTR WINAPI rexu_DialogBoxIndirectParamW(HINSTANCE h, LPCDLGTEMPLATEW t, HWND par, DLGPROC proc, LPARAM lp)
{
    BYTE *f = fit_dlg((const BYTE *)t, dlg_cb(t));                             /* templates are Unicode */
    DLG_CALL(INT_PTR, DialogBoxIndirectParamA(h, f ? (LPCDLGTEMPLATEA)f : (LPCDLGTEMPLATEA)t, par, p, c), f);
}
U HWND WINAPI rexu_CreateDialogIndirectParamW(HINSTANCE h, LPCDLGTEMPLATEW t, HWND par, DLGPROC proc, LPARAM lp)
{
    BYTE *f = fit_dlg((const BYTE *)t, dlg_cb(t));
    DLG_CALL(HWND, rexu5_dlgfixed(CreateDialogIndirectParamA(h, f ? (LPCDLGTEMPLATEA)f : (LPCDLGTEMPLATEA)t, par, p, c)), f);
}

/* ---- menus ------------------------------------------------------------------ */
LPCWSTR rexu_plain(LPCWSTR s, WCHAR *b, int cap);           /* rexuni10.c */
#define REX_MF_NOSTRING (MF_BITMAP | MF_OWNERDRAW | MF_SEPARATOR)
U BOOL WINAPI rexu_AppendMenuW(HMENU m, UINT f, UINT_PTR id, LPCWSTR s)
{
    char a[512]; WCHAR w[512];
    return AppendMenuA(m, f, id, (f & REX_MF_NOSTRING) ? (LPCSTR)s : wm4(rexu_plain(s, w, 512), a, sizeof a));
}
U BOOL WINAPI rexu_InsertMenuW(HMENU m, UINT pos, UINT f, UINT_PTR id, LPCWSTR s)
{
    char a[512]; WCHAR w[512];
    return InsertMenuA(m, pos, f, id, (f & REX_MF_NOSTRING) ? (LPCSTR)s : wm4(rexu_plain(s, w, 512), a, sizeof a));
}
U BOOL WINAPI rexu_ModifyMenuW(HMENU m, UINT pos, UINT f, UINT_PTR id, LPCWSTR s)
{
    char a[512]; WCHAR w[512];
    return ModifyMenuA(m, pos, f, id, (f & REX_MF_NOSTRING) ? (LPCSTR)s : wm4(rexu_plain(s, w, 512), a, sizeof a));
}
U int WINAPI rexu_GetMenuStringW(HMENU m, UINT id, LPWSTR s, int n, UINT f)
{
    char a[512]; int r = GetMenuStringA(m, id, a, sizeof a, f);
    if (s && n > 0) { aw4(a, -1, s, n); return wlen4(s); }
    return r;
}

/* MENUITEMINFO.  Windows 98 and 2000 split MIIM_TYPE ("type and text") into
 * MIIM_FTYPE and MIIM_STRING, and added MIIM_BITMAP with a longer structure
 * (48 bytes); Windows 95 refuses the length and does not know the bits.  A
 * program that sets the type only means to leave the text as it is: with
 * MIIM_TYPE in its place the text was gone, and an item without text is a line
 * (measured on Windows 95: Notepad++ writes every item of its Language menu
 * back that way - 27 lines and no language).  So the part that was not named is
 * read first.  The A functions are here for ANSI programs of today. */
typedef struct { UINT cbSize, fMask, fType, fState, wID; HMENU hSubMenu;
                 HBITMAP hbmpChecked, hbmpUnchecked; ULONG_PTR dwItemData;
                 LPWSTR dwTypeData; UINT cch; } REX_MIIW;
typedef struct { UINT cbSize, fMask, fType, fState, wID; HMENU hSubMenu;
                 HBITMAP hbmpChecked, hbmpUnchecked; ULONG_PTR dwItemData;
                 LPSTR dwTypeData; UINT cch; } REX_MIIA;
typedef struct { REX_MIIA a; HBITMAP bmp; } REX_MIIA48;
#define REX_MIIM_TYPE   0x10
#define REX_MIIM_STRING 0x40
#define REX_MIIM_BITMAP 0x80
#define REX_MIIM_FTYPE  0x100
#define REX_MIIM_NEW    (REX_MIIM_STRING | REX_MIIM_BITMAP | REX_MIIM_FTYPE)
#define REX_MFT_STRING_MASK (MFT_BITMAP | MFT_SEPARATOR | MFT_OWNERDRAW)
static int menu98(void) { DWORD v = GetVersion(); return LOBYTE(LOWORD(v)) > 4 || HIBYTE(LOWORD(v)) >= 10; }

static BOOL mii_put(HMENU m, UINT i, BOOL byp, const REX_MIIW *w, int wide, int insert)
{
    REX_MIIA48 x; REX_MIIA *a = &x.a; char b[512], cur[512]; WCHAR pl[512]; UINT fm; int text;
    if (!w || (w->cbSize != sizeof(REX_MIIA) && w->cbSize != sizeof(REX_MIIA48))) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    fm = w->fMask; memset(&x, 0, sizeof x); memcpy(a, w, sizeof *a);
    text = (fm & REX_MIIM_STRING) || ((fm & REX_MIIM_TYPE) && !(w->fType & REX_MFT_STRING_MASK));
    if (text) a->dwTypeData = wide ? wm4(w->dwTypeData ? rexu_plain(w->dwTypeData, pl, 512) : L"", b, sizeof b) : w->dwTypeData ? (LPSTR)w->dwTypeData : (LPSTR)"";
    if (menu98()) {
        a->cbSize = sizeof x;
        if (w->cbSize == sizeof x) x.bmp = ((const REX_MIIA48 *)w)->bmp; else a->fMask &= ~(UINT)REX_MIIM_BITMAP;
    } else {
        a->cbSize = sizeof *a; a->fMask &= ~(UINT)REX_MIIM_NEW;
        if ((fm & (REX_MIIM_STRING | REX_MIIM_FTYPE)) && !(fm & REX_MIIM_TYPE)) {
            REX_MIIA o; int have = 0;
            a->fMask |= REX_MIIM_TYPE; cur[0] = 0;
            memset(&o, 0, sizeof o); o.cbSize = sizeof o; o.fMask = REX_MIIM_TYPE; o.dwTypeData = cur; o.cch = sizeof cur;
            if (!insert && (fm & (REX_MIIM_STRING | REX_MIIM_FTYPE)) != (REX_MIIM_STRING | REX_MIIM_FTYPE)) have = GetMenuItemInfoA(m, i, byp, (LPMENUITEMINFOA)&o);
            if (!(fm & REX_MIIM_FTYPE)) a->fType = have ? o.fType & ~(UINT)REX_MFT_STRING_MASK : MFT_STRING;
            else if (!text) {                                            /* the type only */
                if (!(a->fType & REX_MFT_STRING_MASK)) { a->dwTypeData = have && !(o.fType & REX_MFT_STRING_MASK) ? cur : (LPSTR)""; a->cch = (UINT)lstrlenA(a->dwTypeData); }
                else if (have && (a->fType & o.fType & (MFT_BITMAP | MFT_OWNERDRAW))) a->dwTypeData = o.dwTypeData;
            }
        }
        if (!a->fMask && fm) return TRUE;                                /* (only a picture beside the text: not to be had here) */
    }
    return insert ? InsertMenuItemA(m, i, byp, (LPCMENUITEMINFOA)a) : SetMenuItemInfoA(m, i, byp, (LPCMENUITEMINFOA)a);
}
U BOOL WINAPI rexu_InsertMenuItemW(HMENU m, UINT i, BOOL byp, const void *mii) { return mii_put(m, i, byp, (const REX_MIIW *)mii, 1, 1); }
U BOOL WINAPI rexu_InsertMenuItemA(HMENU m, UINT i, BOOL byp, const void *mii) { return mii_put(m, i, byp, (const REX_MIIW *)mii, 0, 1); }
U BOOL WINAPI rexu_SetMenuItemInfoW(HMENU m, UINT i, BOOL byp, const void *mii) { return mii_put(m, i, byp, (const REX_MIIW *)mii, 1, 0); }
U BOOL WINAPI rexu_SetMenuItemInfoA(HMENU m, UINT i, BOOL byp, const void *mii) { return mii_put(m, i, byp, (const REX_MIIW *)mii, 0, 0); }

static BOOL mii_get(HMENU m, UINT i, BOOL byp, REX_MIIW *w, int wide)
{
    REX_MIIA48 x; REX_MIIA *a = &x.a; char b[512]; UINT fm, cb; int text, n98 = menu98(); LPWSTR out; UINT cch;
    if (!w || (w->cbSize != sizeof(REX_MIIA) && w->cbSize != sizeof(REX_MIIA48))) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    fm = w->fMask; cb = w->cbSize; out = w->dwTypeData; cch = w->cch;
    memset(&x, 0, sizeof x); memcpy(a, w, sizeof *a);
    a->cbSize = n98 ? sizeof x : sizeof *a;
    if (!n98) { a->fMask &= ~(UINT)REX_MIIM_NEW; if (fm & (REX_MIIM_STRING | REX_MIIM_FTYPE)) a->fMask |= REX_MIIM_TYPE; }
    a->dwTypeData = b; a->cch = sizeof b; b[0] = 0;
    if (!a->fMask && fm) a->fMask = MIIM_ID;                             /* (is there such an item?) */
    if (!GetMenuItemInfoA(m, i, byp, (LPMENUITEMINFOA)a)) return FALSE;
    text = (fm & (REX_MIIM_STRING | REX_MIIM_TYPE)) != 0;
    memcpy(w, a, sizeof *a);
    w->cbSize = cb; w->fMask = fm; w->dwTypeData = out; w->cch = cch;
    if (cb == sizeof x && (fm & REX_MIIM_BITMAP)) ((REX_MIIA48 *)w)->bmp = n98 ? x.bmp : NULL;
    if (!text) return TRUE;
    if (a->fType & REX_MFT_STRING_MASK) { if (fm & REX_MIIM_TYPE) w->dwTypeData = (LPWSTR)a->dwTypeData; else w->cch = 0; return TRUE; }     /* a bitmap's handle */
    if (!out || !cch) { w->cch = wide ? (UINT)aw4(b, -1, NULL, 0) - 1 : (UINT)lstrlenA(b); return TRUE; }
    if (wide) {
        WCHAR t[512]; int n;
        t[0] = 0; aw4(b, -1, t, 512); n = wlen4(t); if (n > (int)cch - 1) n = (int)cch - 1;
        memcpy(out, t, (size_t)n * sizeof(WCHAR)); out[n] = 0; w->cch = (UINT)n;
    } else { rexl_strcpyn((char *)out, b, (int)cch); w->cch = (UINT)lstrlenA((char *)out); }
    return TRUE;
}
U BOOL WINAPI rexu_GetMenuItemInfoW(HMENU m, UINT i, BOOL byp, void *mii) { return mii_get(m, i, byp, (REX_MIIW *)mii, 1); }
U BOOL WINAPI rexu_GetMenuItemInfoA(HMENU m, UINT i, BOOL byp, void *mii) { return mii_get(m, i, byp, (REX_MIIW *)mii, 0); }

/* ---- window class / long / keyboard / clipboard ------------------------- */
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
    for (i = 0; i <= r; i++) buf[i] = (WCHAR)(unsigned char)(a[i] >= 'a' && a[i] <= 'z' ? a[i] - 32 : a[i]);   /* "c:\" here, "C:\" on NT */
    return r;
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
{ char a[MAX_PATH * 2]; return LoadLibraryExA(rexsep_one(wa4(f, a, sizeof a)), r, fl & 0x0BUL);   /* 9x knows 1, 2, 8 */ }

U HINSTANCE WINAPI rexu_ShellExecuteW(HWND h, LPCWSTR op, LPCWSTR f, LPCWSTR p, LPCWSTR d, INT sh)
{
    typedef HINSTANCE (WINAPI *P)(HWND, LPCSTR, LPCSTR, LPCSTR, LPCSTR, INT);
    P se = (P)up4("SHELL32.DLL", "ShellExecuteA");
    char a[64], b[MAX_PATH * 2], c[2048], e[MAX_PATH * 2];
    if (!se) return (HINSTANCE)(ULONG_PTR)ERROR_CALL_NOT_IMPLEMENTED;
    return se(h, wa4(op, a, sizeof a), wa4(f, b, sizeof b), wa4(p, c, sizeof c), wa4(d, e, sizeof e), sh);
}

/* ---- accelerators / system parameters ------------------------------------ */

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
