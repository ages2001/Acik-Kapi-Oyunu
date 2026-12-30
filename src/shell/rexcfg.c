/*
 * rexcfg.c - REXCFG.EXE : compatibility settings editor
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   REXCFG <profile.rxp | program.exe>   settings of one application
 *   REXCFG                               asks for the program (an Open dialog)
 *   REXCFG /G                            the system-wide compatibility mode
 *   REXCFG <profile.rxp | program.exe> /MODE=<key>    no dialog: set the program's mode
 *   REXCFG /G /MODE=<key>                             no dialog: set the system-wide mode
 *       <key>: a name from the list (WIN7, WINXP, NT40 ...), "none" (the real
 *       version) or, for a program, "default".  Exit code 0 = stored,
 *       1 = no such mode, 2 = could not be written.
 *
 *   REXCFG <program.exe> /DRIVER=<yes|no|ask>         no dialog: may the program use a
 *       device driver of its own (Windows NT 3.1 only, see rexdrvr.h)
 *
 * A portable, shell-independent editor - the same compatibility knobs the
 * REXPROP.DLL property-sheet page exposes, but usable on every tier including
 * the Program Manager hosts.  The Windows version a program
 * is told it runs on can be chosen per program and as a system-wide default;
 * the list holds every DOS-based Windows from 95 on and every NT-based
 * Windows from NT 3.1 to Windows 11.  The dialogs and their profile /
 * registry I/O live in rexcompat.c and are shared with REXPROP.
 */
#include <windows.h>
#include "rexlegacy.h"
#include <string.h>
#include "rex.h"
#include "rexstr.h"
#include "rexcompat.h"
#include "rexdrvr.h"

static char g_profile[MAX_PATH];
static HINSTANCE g_inst;

/* the program a profile belongs to */
static void exe_of(char *exe) { rex_replace_ext(g_profile, ".EXE", exe, MAX_PATH); }

/* Windows NT 3.1: what the user answered when the program asked for its device driver (REXSHIM, shimapi490.c) */
static void driver_load(HWND dlg)
{
    static const char *const T[] = { "Ask me", "Allowed", "Not allowed" };
    char exe[MAX_PATH]; int i, r;
    if (!drvr_host()) {                                          /* no such line on other systems: what is below it moves up */
        static const int below[] = { IDC_PATH, IDOK, IDCANCEL }; RECT a, b; int d;
        GetWindowRect(GetDlgItem(dlg, IDC_DRIVER), &a); GetWindowRect(GetDlgItem(dlg, IDC_X64), &b); d = a.top - b.top;
        ShowWindow(GetDlgItem(dlg, IDC_DRIVER), SW_HIDE); ShowWindow(GetDlgItem(dlg, IDC_DRVNOTE), SW_HIDE);
        for (i = 0; i < 3; i++) {
            HWND h = GetDlgItem(dlg, below[i]); POINT p; GetWindowRect(h, &a); p.x = a.left; p.y = a.top - d; ScreenToClient(dlg, &p);
            SetWindowPos(h, NULL, p.x, p.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        GetWindowRect(dlg, &a); SetWindowPos(dlg, NULL, 0, 0, a.right - a.left, a.bottom - a.top - d, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        return;
    }
    exe_of(exe); r = drvr_get(exe, NULL);
    for (i = 0; i < 3; i++) SendDlgItemMessageA(dlg, IDC_DRIVER, CB_ADDSTRING, 0, (LPARAM)T[i]);
    SendDlgItemMessageA(dlg, IDC_DRIVER, CB_SETCURSEL, r < 0 ? 0 : r ? 1 : 2, 0);
}
static int driver_save(HWND dlg)
{
    char exe[MAX_PATH]; int sel, now;
    if (!drvr_host()) return 1;
    sel = (int)SendDlgItemMessageA(dlg, IDC_DRIVER, CB_GETCURSEL, 0, 0); now = sel == 1 ? 1 : sel == 2 ? 0 : -1;
    exe_of(exe);
    return drvr_get(exe, NULL) == now || drvr_set(exe, now);
}

static INT_PTR CALLBACK dlgproc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    (void)lp;
    switch (msg) {
    case WM_INITDIALOG:
        rex_compat_load(dlg, g_profile);
        driver_load(dlg);
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK) {
            if (!rex_compat_save(dlg, g_profile))
                MessageBoxA(dlg, "Could not write the profile.", REX_NAME, MB_ICONERROR);
            if (!driver_save(dlg)) {
                MessageBoxA(dlg, "The setting for the program's device driver could not be stored.\nThis needs an administrator account.", REX_NAME, MB_ICONERROR);
                return TRUE;
            }
            EndDialog(dlg, 1); return TRUE;
        }
        if (LOWORD(wp) == IDC_GLOBAL) { rex_compat_global(g_inst, dlg); return TRUE; }
        if (LOWORD(wp) == IDCANCEL) { EndDialog(dlg, 0); return TRUE; }
        break;
    }
    return FALSE;
}

/* The common "Open" dialog (the structure of Windows NT 3.1 / 95, 76 bytes;
 * COMDLG32 loaded on demand).  0 when the user cancels. */
static int pick_program(char *out)
{
    typedef struct {
        DWORD lStructSize; HWND hwndOwner; HINSTANCE hInstance; LPCSTR lpstrFilter; LPSTR lpstrCustomFilter;
        DWORD nMaxCustFilter, nFilterIndex; LPSTR lpstrFile; DWORD nMaxFile; LPSTR lpstrFileTitle; DWORD nMaxFileTitle;
        LPCSTR lpstrInitialDir, lpstrTitle; DWORD Flags; WORD nFileOffset, nFileExtension; LPCSTR lpstrDefExt;
        LPARAM lCustData; void *lpfnHook; LPCSTR lpTemplateName;
    } OFN;
    typedef BOOL (WINAPI *P)(OFN *);
    HMODULE m = rexl_syslib("COMDLG32.DLL");
    P get = m ? (P)GetProcAddress(m, "GetOpenFileNameA") : NULL;
    OFN o;
    out[0] = 0;
    if (!get) return 0;
    ZeroMemory(&o, sizeof o);
    o.lStructSize = sizeof o;
    o.lpstrFilter = "Programs (*.exe)\0*.exe\0All files (*.*)\0*.*\0";
    o.lpstrFile = out; o.nMaxFile = MAX_PATH;
    o.lpstrTitle = REX_NAME " - choose the program whose Windows version to set";
    o.Flags = 0x00001000UL | 0x00000800UL | 0x00000004UL;     /* OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY */
    return get(&o) && out[0];
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmdline, int show)
{
    char *p = cmdline, *t = g_profile;
    (void)prev; (void)show;
    g_inst = inst;
    while (*p == ' ' || *p == '"') p++;
    while (*p && *p != '"' && t < g_profile + MAX_PATH - 1) *t++ = *p++;
    *t = 0;
    while (t > g_profile && t[-1] == ' ') *--t = 0;
    /* ... /MODE=<key>: for scripts and unattended installs */
    {
        const char *m = cmdline; char mode[40]; int i = 0;
        for (; *m; m++) if (m[0] == '/' && !_strnicmp(m, "/MODE=", 6)) break;
        if (*m) {
            char *c;
            for (m += 6; *m && *m != ' ' && i < (int)sizeof mode - 1; m++) mode[i++] = *m;
            mode[i] = 0;
            for (c = g_profile; *c; c++) if (c[0] == '/' && !_strnicmp(c, "/MODE=", 6)) { *c = 0; break; }
            t = g_profile + lstrlenA(g_profile);
            while (t > g_profile && t[-1] == ' ') *--t = 0;
            if (!g_profile[0] || !lstrcmpiA(g_profile, "/G") || !lstrcmpiA(g_profile, "-G"))
                return rex_compat_setmode(NULL, mode);
            if (!rex_ends_with(g_profile, REX_PROFILE_EXT)) {
                char tmp[MAX_PATH];
                rex_replace_ext(g_profile, REX_PROFILE_EXT, tmp, MAX_PATH);
                rex_strlcpy(g_profile, tmp, MAX_PATH);
            }
            return rex_compat_setmode(g_profile, mode);
        }
    }
    {   /* ... /X64=yes|no|ask: what a set-up is told that asks for a 64-bit Windows (shimapi530.c) */
        char *m = g_profile, a[8]; int i = 0;
        for (; *m; m++) if (m[0] == '/' && !_strnicmp(m, "/X64=", 5)) break;
        if (*m) {
            char *c = m; for (m += 5; *m && *m != ' ' && i < 7; m++) a[i++] = *m; a[i] = 0; *c = 0; while (c > g_profile && c[-1] == ' ') *--c = 0;
            if (!g_profile[0] || (lstrcmpiA(a, "yes") && lstrcmpiA(a, "no") && lstrcmpiA(a, "ask"))) return 1;
            if (!rex_ends_with(g_profile, REX_PROFILE_EXT)) { char tmp[MAX_PATH]; rex_replace_ext(g_profile, REX_PROFILE_EXT, tmp, MAX_PATH); rex_strlcpy(g_profile, tmp, MAX_PATH); }
            return WritePrivateProfileStringA(REX_PROFILE_SECTION, "X64", a, g_profile) ? 0 : 2;
        }
    }
    {   /* ... /DRIVER=yes|no|ask */
        char *m = g_profile; int a;
        for (; *m; m++) if (m[0] == '/' && !_strnicmp(m, "/DRIVER=", 8)) break;
        if (*m) {
            a = !lstrcmpiA(m + 8, "yes") ? 1 : !lstrcmpiA(m + 8, "no") ? 0 : !lstrcmpiA(m + 8, "ask") ? -1 : 2;
            while (m > g_profile && m[-1] == ' ') m--;
            *m = 0;
            if (a == 2 || !g_profile[0] || !drvr_host()) return 1;
            return drvr_set(g_profile, a) ? 0 : 2;
        }
    }
    /* /G: the system-wide default mode */
    if (!lstrcmpiA(g_profile, "/G") || !lstrcmpiA(g_profile, "-G")) {
        rex_compat_global(inst, NULL);
        return 0;
    }
    /* no argument (the "RetroExtender Compatibility" icon): ask for the
     * program; its dialog also leads to the system-wide mode */
    if (!g_profile[0] && !pick_program(g_profile)) return 0;
    /* a program instead of its profile: PROGRAM.EXE -> PROGRAM.RXP */
    if (!rex_ends_with(g_profile, REX_PROFILE_EXT)) {
        char tmp[MAX_PATH];
        rex_replace_ext(g_profile, REX_PROFILE_EXT, tmp, MAX_PATH);
        rex_strlcpy(g_profile, tmp, MAX_PATH);
    }
    DialogBoxParamA(inst, MAKEINTRESOURCEA(IDD_CFG), NULL, dlgproc, 0);
    return 0;
}
