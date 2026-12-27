/* dlgtest.c - does the host understand the extended resource formats?
 *
 * by the Retro Driver Consortium (initial development: ages2001) (RetroExtender test)
 *
 * Builds a DLGTEMPLATEEX (DIALOGEX) and a classic DLGTEMPLATE with the same
 * three controls and a MENUEX and a classic menu template in memory and gives
 * them to DialogBoxIndirectParam / LoadMenuIndirect.  The dialog procedure
 * reports what arrived - number of children, their classes, ids, rectangles,
 * the dialog font - and closes the dialog at once.  With the argument "s" the
 * calls go through REXSHIM.DLL in the program's folder.  Writes DLGTEST.TXT /
 * DLGSHIM.TXT (C:\REXT when that folder exists, else next to the program);
 * with "show" as second word the dialogs stay for four seconds.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static FILE *g_f; static int g_show;
typedef INT_PTR (WINAPI *P_DBI)(HINSTANCE, const void *, HWND, DLGPROC, LPARAM);
typedef HMENU (WINAPI *P_LMI)(const void *);
typedef BOOL (WINAPI *P_MDR)(HWND, LPRECT);

static BYTE *al(BYTE *p, BYTE *base) { while ((p - base) & 3) *p++ = 0; return p; }
static BYTE *w16(BYTE *p, WORD v) { memcpy(p, &v, 2); return p + 2; }
static BYTE *w32(BYTE *p, DWORD v) { memcpy(p, &v, 4); return p + 4; }
static BYTE *ws(BYTE *p, const char *s) { do { p = w16(p, (WORD)(BYTE)*s); } while (*s++); return p; }

static int dlgex(BYTE *b)
{
    BYTE *p = b;
    p = w16(p, 1); p = w16(p, 0xFFFF); p = w32(p, 0); p = w32(p, 0);
    p = w32(p, WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_SETFONT);
    p = w16(p, 3); p = w16(p, 20); p = w16(p, 20); p = w16(p, 180); p = w16(p, 70);
    p = w16(p, 0); p = w16(p, 0); p = ws(p, "Extended dialog");
    p = w16(p, 8); p = w16(p, 400); *p++ = 0; *p++ = 1; p = ws(p, "MS Sans Serif");
    p = al(p, b); p = w32(p, 0); p = w32(p, 0); p = w32(p, WS_CHILD | WS_VISIBLE | SS_LEFT);
    p = w16(p, 7); p = w16(p, 7); p = w16(p, 160); p = w16(p, 10); p = w32(p, 0xFFFFFFFF);
    p = w16(p, 0xFFFF); p = w16(p, 0x0082); p = ws(p, "A static text of the extended dialog"); p = w16(p, 0);
    p = al(p, b); p = w32(p, 0); p = w32(p, 0); p = w32(p, WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL);
    p = w16(p, 7); p = w16(p, 22); p = w16(p, 160); p = w16(p, 12); p = w32(p, 101);
    p = w16(p, 0xFFFF); p = w16(p, 0x0081); p = ws(p, "edit"); p = w16(p, 0);
    p = al(p, b); p = w32(p, 0); p = w32(p, 0); p = w32(p, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON);
    p = w16(p, 123); p = w16(p, 49); p = w16(p, 50); p = w16(p, 14); p = w32(p, IDOK);
    p = w16(p, 0xFFFF); p = w16(p, 0x0080); p = ws(p, "OK"); p = w16(p, 0);
    return (int)(p - b);
}
static int dlgold(BYTE *b)
{
    BYTE *p = b;
    p = w32(p, WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_SETFONT); p = w32(p, 0);
    p = w16(p, 3); p = w16(p, 20); p = w16(p, 20); p = w16(p, 180); p = w16(p, 70);
    p = w16(p, 0); p = w16(p, 0); p = ws(p, "Classic dialog"); p = w16(p, 8); p = ws(p, "MS Sans Serif");
    p = al(p, b); p = w32(p, WS_CHILD | WS_VISIBLE | SS_LEFT); p = w32(p, 0);
    p = w16(p, 7); p = w16(p, 7); p = w16(p, 160); p = w16(p, 10); p = w16(p, 0xFFFF);
    p = w16(p, 0xFFFF); p = w16(p, 0x0082); p = ws(p, "A static text of the classic dialog"); p = w16(p, 0);
    p = al(p, b); p = w32(p, WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL); p = w32(p, 0);
    p = w16(p, 7); p = w16(p, 22); p = w16(p, 160); p = w16(p, 12); p = w16(p, 101);
    p = w16(p, 0xFFFF); p = w16(p, 0x0081); p = ws(p, "edit"); p = w16(p, 0);
    p = al(p, b); p = w32(p, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON); p = w32(p, 0);
    p = w16(p, 123); p = w16(p, 49); p = w16(p, 50); p = w16(p, 14); p = w16(p, IDOK);
    p = w16(p, 0xFFFF); p = w16(p, 0x0080); p = ws(p, "OK"); p = w16(p, 0);
    return (int)(p - b);
}
static int menuex(BYTE *b)
{
    BYTE *p = b;
    p = w16(p, 1); p = w16(p, 4); p = w32(p, 0);
    p = w32(p, 0); p = w32(p, 0); p = w32(p, 500); p = w16(p, 0x01); p = ws(p, "&File"); p = al(p, b); p = w32(p, 0);
    p = w32(p, 0); p = w32(p, 0); p = w32(p, 540); p = w16(p, 0); p = ws(p, "&Open\tEnter"); p = al(p, b);
    p = w32(p, 0x800); p = w32(p, 0); p = w32(p, 0); p = w16(p, 0); p = ws(p, ""); p = al(p, b);
    p = w32(p, 0); p = w32(p, 3); p = w32(p, 541); p = w16(p, 0x80); p = ws(p, "E&xit"); p = al(p, b);
    p = w32(p, 0); p = w32(p, 0); p = w32(p, 501); p = w16(p, 0x81); p = ws(p, "&Help"); p = al(p, b); p = w32(p, 0);
    p = w32(p, 0); p = w32(p, 8); p = w32(p, 560); p = w16(p, 0x80); p = ws(p, "&About"); p = al(p, b);
    return (int)(p - b);
}
static int menuold(BYTE *b)
{
    BYTE *p = b;
    p = w16(p, 0); p = w16(p, 0);
    p = w16(p, MF_POPUP); p = ws(p, "&File");
    p = w16(p, 0); p = w16(p, 540); p = ws(p, "&Open\tEnter");
    p = w16(p, 0); p = w16(p, 0); p = ws(p, "");
    p = w16(p, MF_GRAYED | MF_END); p = w16(p, 541); p = ws(p, "E&xit");
    p = w16(p, MF_POPUP | MF_END); p = ws(p, "&Help");
    p = w16(p, MF_CHECKED | MF_END); p = w16(p, 560); p = ws(p, "&About");
    return (int)(p - b);
}

static BOOL CALLBACK kid(HWND h, LPARAM l)
{
    char cls[40], txt[60]; RECT r; POINT pt; LOGFONTA lf; HFONT f;
    GetClassNameA(h, cls, sizeof cls); GetWindowTextA(h, txt, sizeof txt); GetWindowRect(h, &r);
    pt.x = r.left; pt.y = r.top; ScreenToClient(GetParent(h), &pt);
    f = (HFONT)SendMessageA(h, WM_GETFONT, 0, 0); memset(&lf, 0, sizeof lf); if (f) GetObjectA(f, sizeof lf, &lf);
    fprintf(g_f, "    child id=%ld class=%s at %ld,%ld size %ldx%ld style=%08lx font=%s %ld/%ld \"%s\"\r\n", (long)(short)GetDlgCtrlID(h), cls,
            pt.x, pt.y, r.right - r.left, r.bottom - r.top, GetWindowLongA(h, GWL_STYLE), lf.lfFaceName, lf.lfHeight, lf.lfWeight, txt);
    (*(int *)l)++;
    return TRUE;
}
static P_MDR g_mdr;
static BOOL CALLBACK dp(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_INITDIALOG) {
        int n = 0; RECT r, u; char t[60];
        GetWindowTextA(h, t, sizeof t); GetClientRect(h, &r); SetRect(&u, 4, 8, 100, 100); g_mdr(h, &u);
        fprintf(g_f, "  WM_INITDIALOG lParam=%ld \"%s\" client %ldx%ld; MapDialogRect(4,8,100,100) = %ld,%ld,%ld,%ld; focus candidate id=%ld\r\n", (long)l, t,
                r.right, r.bottom, u.left, u.top, u.right, u.bottom, (long)GetDlgCtrlID((HWND)w));
        EnumChildWindows(h, kid, (LPARAM)&n);
        fprintf(g_f, "  %d children\r\n", n); fflush(g_f);
        if (g_show) SetTimer(h, 1, 4000, NULL); else EndDialog(h, 42);
        return TRUE;
    }
    if (m == WM_TIMER) { EndDialog(h, 42); return TRUE; }
    if (m == WM_COMMAND && (LOWORD(w) == IDOK || LOWORD(w) == IDCANCEL)) { EndDialog(h, 43); return TRUE; }
    return FALSE;
}
static void dump(HMENU m, int depth)
{
    int i, n = GetMenuItemCount(m);
    for (i = 0; i < n; i++) {
        char t[80]; UINT st = GetMenuState(m, i, MF_BYPOSITION); HMENU s = GetSubMenu(m, i);
        t[0] = 0; GetMenuStringA(m, i, t, sizeof t, MF_BYPOSITION);
        fprintf(g_f, "    %*sitem %d id=%ld state=%04x \"%s\"%s\r\n", depth * 2, "", i, s ? -1L : (long)GetMenuItemID(m, i), st, t, s ? " (popup)" : "");
        if (s) dump(s, depth + 1);
    }
}

int WINAPI WinMain(HINSTANCE hi, HINSTANCE hp, LPSTR cl, int sh)
{
    static BYTE t[2048]; char path[MAX_PATH], *p; HMODULE u = GetModuleHandleA("USER32.DLL"), m = u; int shim, k;
    P_DBI dbi; P_LMI lmi; INT_PTR r; HMENU mn;
    (void)hp; (void)sh;
    shim = cl && cl[0] == 's' && cl[1] != 'h'; g_show = cl && strstr(cl, "show") != NULL;
    if (shim) {
        GetModuleFileNameA(NULL, path, sizeof path); p = strrchr(path, '\\'); if (p) lstrcpyA(p + 1, "REXSHIM.DLL");
        m = LoadLibraryA(path);
    }
    g_f = fopen(shim ? "C:\\REXT\\DLGSHIM.TXT" : "C:\\REXT\\DLGTEST.TXT", "wb");
    if (!g_f) {
        GetModuleFileNameA(NULL, path, sizeof path); p = strrchr(path, '\\'); if (p) lstrcpyA(p + 1, shim ? "DLGSHIM.TXT" : "DLGTEST.TXT");
        g_f = fopen(path, "wb"); if (!g_f) return 1;
    }
    fprintf(g_f, "GetVersion=%08lx  %s\r\n", GetVersion(), shim ? (m ? "through REXSHIM" : "REXSHIM.DLL did not load") : "host USER32");
    if (!m) { fclose(g_f); return 2; }
    dbi = (P_DBI)GetProcAddress(m, "DialogBoxIndirectParamW"); lmi = (P_LMI)GetProcAddress(m, "LoadMenuIndirectW");
    g_mdr = (P_MDR)GetProcAddress(m, "MapDialogRect"); if (!g_mdr) g_mdr = (P_MDR)GetProcAddress(u, "MapDialogRect");
    if (!dbi) dbi = (P_DBI)GetProcAddress(u, "DialogBoxIndirectParamW");
    if (!lmi) lmi = (P_LMI)GetProcAddress(u, "LoadMenuIndirectW");
    for (k = 0; k < 2; k++) {
        memset(t, 0, sizeof t); if (k) dlgex(t); else dlgold(t);
        fprintf(g_f, "%s dialog template:\r\n", k ? "extended (DIALOGEX)" : "classic"); fflush(g_f);
        SetLastError(0); r = dbi(hi, t, NULL, (DLGPROC)dp, 1234);
        fprintf(g_f, "  DialogBoxIndirectParamW returned %ld, error %lu\r\n", (long)r, GetLastError()); fflush(g_f);
    }
    for (k = 0; k < 2; k++) {
        memset(t, 0, sizeof t); if (k) menuex(t); else menuold(t);
        fprintf(g_f, "%s menu template:\r\n", k ? "extended (MENUEX)" : "classic"); fflush(g_f);
        SetLastError(0); mn = lmi(t);
        fprintf(g_f, "  LoadMenuIndirectW returned %s, error %lu\r\n", mn ? "a menu" : "NULL", GetLastError());
        if (mn) { dump(mn, 0); DestroyMenu(mn); }
        fflush(g_f);
    }
    /* with "p": a property sheet of the common controls with one page from a template in memory */
    if (cl && strchr(cl, 'p')) {
        typedef struct { DWORD dwSize, dwFlags; HINSTANCE hInstance; const void *pResource; HICON hIcon; LPCWSTR pszTitle; DLGPROC pfnDlgProc;
                         LPARAM lParam; void *pfnCallback; UINT *pcRefParent; } PSPW;
        typedef struct { DWORD dwSize, dwFlags; HWND hwndParent; HINSTANCE hInstance; HICON hIcon; LPCWSTR pszCaption; UINT nPages; UINT nStartPage;
                         const PSPW *ppsp; void *pfnCallback; } PSHW;
        typedef INT_PTR (WINAPI *P_PS)(const PSHW *);
        static const WCHAR cap[] = { 'S','h','e','e','t',0 }, tab[] = { 'P','a','g','e',0 };
        HMODULE cc = LoadLibraryA("COMCTL32.DLL"); P_PS ps = cc ? (P_PS)GetProcAddress(cc, "PropertySheetW") : NULL;
        PSPW pg; PSHW sh2; static BYTE pt[1024]; int id; HRSRC rs;
        fprintf(g_f, "COMCTL32 %s, PropertySheetW %s\r\n", cc ? "loaded" : "missing", ps ? "found" : "missing");
        if (cc) {
            char mf[MAX_PATH]; HRSRC r2; DWORD e2; int ty;
            mf[0] = 0; GetModuleFileNameA(cc, mf, sizeof mf);
            fprintf(g_f, "  module %p = %s\r\n", (void *)cc, mf);
            for (ty = 1; ty <= 16; ty++) {
                int found = 0, k2;
                for (k2 = 1; k2 < 1100; k2++) if (FindResourceA(cc, MAKEINTRESOURCEA(k2), MAKEINTRESOURCEA(ty))) { if (!found) fprintf(g_f, "  type %d: first id %d", ty, k2); found++; }
                if (found) fprintf(g_f, ", %d ids below 1100\r\n", found);
            }
            SetLastError(0); r2 = FindResourceW(cc, MAKEINTRESOURCEW(1006), (LPCWSTR)RT_DIALOG); e2 = GetLastError();
            fprintf(g_f, "  FindResourceW(1006, RT_DIALOG) = %p, error %lu\r\n", (void *)r2, e2);
            SetLastError(0); r2 = FindResourceA(cc, MAKEINTRESOURCEA(1006), RT_DIALOG); e2 = GetLastError();
            fprintf(g_f, "  FindResourceA(1006, RT_DIALOG) = %p, error %lu\r\n", (void *)r2, e2);
            SetLastError(0); r2 = FindResourceExA(cc, RT_DIALOG, MAKEINTRESOURCEA(1006), 0x409); e2 = GetLastError();
            fprintf(g_f, "  FindResourceExA(1006, RT_DIALOG, 0x409) = %p, error %lu\r\n", (void *)r2, e2);
            fflush(g_f);
        }
        for (id = 1000; cc && id < 1030; id++) {
            SetLastError(0); rs = FindResourceW(cc, MAKEINTRESOURCEW(id), (LPCWSTR)RT_DIALOG);
            if (rs) fprintf(g_f, "  its dialog resource %d: %lu bytes\r\n", id, SizeofResource(cc, rs));
        }
        if (ps) {
            memset(pt, 0, sizeof pt); dlgex(pt);
            ((DWORD *)pt)[3] = WS_CHILD | DS_SETFONT | 0x400 /* DS_CONTROL */;
            memset(&pg, 0, sizeof pg); pg.dwSize = sizeof pg; pg.dwFlags = 1 /* PSP_DLGINDIRECT */ | 8 /* PSP_USETITLE */; pg.hInstance = hi;
            pg.pResource = pt; pg.pszTitle = tab; pg.pfnDlgProc = (DLGPROC)dp;
            memset(&sh2, 0, sizeof sh2); sh2.dwSize = sizeof sh2; sh2.dwFlags = 8 /* PSH_PROPSHEETPAGE */; sh2.hInstance = hi; sh2.pszCaption = cap;
            sh2.nPages = 1; sh2.ppsp = &pg;
            g_show = 1;
            SetLastError(0); r = ps(&sh2);
            fprintf(g_f, "PropertySheetW returned %ld, error %lu\r\n", (long)r, GetLastError());
        }
    }
    fclose(g_f);
    return 0;
}
