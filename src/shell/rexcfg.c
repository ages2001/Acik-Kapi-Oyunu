/*
 * rexcfg.c - REXCFG.EXE : compatibility settings editor
 * by ages2001
 *
 *   REXCFG <profile.rxp | program.exe>   settings of one application
 *   REXCFG /G        (or no argument)    the system-wide compatibility mode
 *   REXCFG <profile.rxp | program.exe> /MODE=<key>    no dialog: set the program's mode
 *   REXCFG /G /MODE=<key>                             no dialog: set the system-wide mode
 *       <key>: a name from the list (WIN7, WINXP, NT40 ...), "none" (the real
 *       version) or, for a program, "default".  Exit code 0 = stored,
 *       1 = no such mode, 2 = could not be written.
 *
 * A portable, shell-independent editor - the same compatibility knobs the
 * REXPROP.DLL property-sheet page exposes, but usable on every tier including
 * the Program Manager hosts.  As in KernelEx, the Windows version a program
 * is told it runs on can be chosen per program and as a system-wide default;
 * the list holds every DOS-based Windows from 95 on and every NT-based
 * Windows from NT 3.1 to Windows 11.  The dialogs and their profile /
 * registry I/O live in rexcompat.c and are shared with REXPROP.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "rexstr.h"
#include "rexcompat.h"

static char g_profile[MAX_PATH];
static HINSTANCE g_inst;

static INT_PTR CALLBACK dlgproc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    (void)lp;
    switch (msg) {
    case WM_INITDIALOG:
        rex_compat_load(dlg, g_profile);
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK) {
            if (!rex_compat_save(dlg, g_profile))
                MessageBoxA(dlg, "Could not write the profile.", REX_NAME, MB_ICONERROR);
            EndDialog(dlg, 1); return TRUE;
        }
        if (LOWORD(wp) == IDC_GLOBAL) { rex_compat_global(g_inst, dlg); return TRUE; }
        if (LOWORD(wp) == IDCANCEL) { EndDialog(dlg, 0); return TRUE; }
        break;
    }
    return FALSE;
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
    /* no argument, or /G: the system-wide default mode */
    if (!g_profile[0] || !lstrcmpiA(g_profile, "/G") || !lstrcmpiA(g_profile, "-G")) {
        rex_compat_global(inst, NULL);
        return 0;
    }
    /* a program instead of its profile: PROGRAM.EXE -> PROGRAM.RXP */
    if (!rex_ends_with(g_profile, REX_PROFILE_EXT)) {
        char tmp[MAX_PATH];
        rex_replace_ext(g_profile, REX_PROFILE_EXT, tmp, MAX_PATH);
        rex_strlcpy(g_profile, tmp, MAX_PATH);
    }
    DialogBoxParamA(inst, MAKEINTRESOURCEA(IDD_CFG), NULL, dlgproc, 0);
    return 0;
}
