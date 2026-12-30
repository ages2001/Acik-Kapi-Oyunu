/*
 * rexcompat.c - shared compatibility-dialog load/save
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The Windows version a program is told it runs on ("compatibility mode")
 * can be set per program (profile key CompatMode) and system-wide (registry,
 * see rexosver.h).  Both dialogs list the same table: every DOS-based
 * Windows from 95 on, every NT-based Windows from NT 3.1 to Windows 11.
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rex.h"
#include "rexini.h"
#include "rexosver.h"
#include "rexcompat.h"

#define ITEM_DEFAULT "(system-wide default)"
#define ITEM_REAL    "(real Windows version)"

/* ---- the mode list ------------------------------------------------------- */
/* per-program list: 0 = default, 1 = real, 2.. = table; system-wide list: 0 = real, 1.. = table */
static void fill_modes(HWND dlg, int id, int with_default)
{
    int i;
    SendDlgItemMessageA(dlg, id, CB_RESETCONTENT, 0, 0);
    if (with_default) SendDlgItemMessageA(dlg, id, CB_ADDSTRING, 0, (LPARAM)ITEM_DEFAULT);
    SendDlgItemMessageA(dlg, id, CB_ADDSTRING, 0, (LPARAM)ITEM_REAL);
    for (i = 0; i < REX_OSVER_COUNT; i++)
        SendDlgItemMessageA(dlg, id, CB_ADDSTRING, 0, (LPARAM)REX_OSVERS[i].label);
}
static int index_of(const REX_OSVER *o) { return o ? (int)(o - REX_OSVERS) : -1; }

/* whose Internet functions (WININET, WINHTTP, SChannel, CRYPT32) the program gets: shimapi385.c */
static const struct { const char *key, *text; } NETS[] = {
    { "", "(by the program's age)" }, { "rex", "RetroExtender's (TLS 1.3)" }, { "system", "this Windows' own" } };
static void load_net(HWND dlg, rex_ini *ini)
{
    const char *v = ini ? rex_ini_get(ini, REX_PROFILE_SECTION, "Network", "") : ""; int i, sel = 0;
    SendDlgItemMessageA(dlg, IDC_NETWORK, CB_RESETCONTENT, 0, 0);
    for (i = 0; i < 3; i++) { SendDlgItemMessageA(dlg, IDC_NETWORK, CB_ADDSTRING, 0, (LPARAM)NETS[i].text); if (!lstrcmpiA(v, NETS[i].key)) sel = i; }
    SendDlgItemMessageA(dlg, IDC_NETWORK, CB_SETCURSEL, sel, 0);
}

/* what a set-up is told that asks whether this is a 64-bit Windows: shimapi530.c */
static const struct { const char *key, *text; } X64S[] = { { "ask", "ask me, if it is for a set-up" }, { "yes", "yes: x64 set-ups (REX64)" }, { "no", "no, the truth" } };
static void load_x64(HWND dlg, rex_ini *ini)
{
    const char *v = ini ? rex_ini_get(ini, REX_PROFILE_SECTION, "X64", "") : ""; int i, sel = 0;
    SendDlgItemMessageA(dlg, IDC_X64, CB_RESETCONTENT, 0, 0);
    for (i = 0; i < 3; i++) { SendDlgItemMessageA(dlg, IDC_X64, CB_ADDSTRING, 0, (LPARAM)X64S[i].text); if (!lstrcmpiA(v, X64S[i].key)) sel = i; }
    SendDlgItemMessageA(dlg, IDC_X64, CB_SETCURSEL, sel, 0);
}

/* "now: Windows XP" below the list, so "default" is not a riddle */
static void show_global(HWND dlg)
{
    char key[40], t[160]; const REX_OSVER *o;
    rexos_global_get(key, sizeof key);
    o = rexos_find(key);
    wsprintfA(t, "System-wide default: %s", o ? o->label : "the real Windows version");
    SetDlgItemTextA(dlg, IDC_GNOTE, t);
}

void rex_compat_load(HWND dlg, const char *profile)
{
    rex_ini *ini = rex_ini_load(profile);
    long flags = 0;
    int sel = 0;

    CheckDlgButton(dlg, IDC_AUTOREDIR,
        (!ini || rex_ini_get_bool(ini, REX_PROFILE_SECTION, "AutoRedirect", 1)) ? BST_CHECKED : BST_UNCHECKED);
    fill_modes(dlg, IDC_SPOOF, 1);
    if (ini) {
        const char *cm = rex_ini_get(ini, REX_PROFILE_SECTION, "CompatMode", "");
        const char *sv = rex_ini_get(ini, REX_PROFILE_SECTION, "SpoofVersion", "");
        CheckDlgButton(dlg, IDC_FORCECORE, rex_ini_get_bool(ini,REX_PROFILE_SECTION,"ForceCore",0)?BST_CHECKED:BST_UNCHECKED);
        flags = rex_ini_get_long(ini, REX_PROFILE_SECTION, "Flags", 0);
        if (!lstrcmpiA(cm, "none") || !lstrcmpiA(cm, "host")) sel = 1;
        else if (rexos_find(cm)) sel = 2 + index_of(rexos_find(cm));
        else if (*sv && lstrcmpiA(cm, "default")) {         /* the older SpoofVersion=maj.min */
            int a = 0, b = 0, pl = (int)rex_ini_get_long(ini, REX_PROFILE_SECTION, "SpoofPlatform", 0);
            const REX_OSVER *o;
            sscanf(sv, "%d.%d", &a, &b);
            o = rexos_by_version(a, b, pl);
            if (o) sel = 2 + index_of(o);
        }
    }
    CheckDlgButton(dlg, IDC_SINGLECPU, (flags & REX_FLAG_SINGLECPU)?BST_CHECKED:BST_UNCHECKED);
    CheckDlgButton(dlg, IDC_NODEP,     (flags & REX_FLAG_DISABLEDEP)?BST_CHECKED:BST_UNCHECKED);
    CheckDlgButton(dlg, IDC_HIDPI,     (flags & REX_FLAG_HIDPI)?BST_CHECKED:BST_UNCHECKED);
    CheckDlgButton(dlg, IDC_WINSXS,    (flags & REX_FLAG_WINSXS)?BST_CHECKED:BST_UNCHECKED);
    SendDlgItemMessageA(dlg, IDC_SPOOF, CB_SETCURSEL, sel, 0);
    load_net(dlg, ini); load_x64(dlg, ini);
    if (ini) rex_ini_free(ini);
    SetDlgItemTextA(dlg, IDC_PATH, profile);
    show_global(dlg);
}

/* ---- profile update that keeps what it does not own ------------------------ */
static int key_is(const char *line, const char *key)
{
    int n = lstrlenA(key), i;
    while (*line == ' ' || *line == '\t') line++;
    for (i = 0; i < n; i++) {
        char a = line[i], b = key[i];
        if (a >= 'a' && a <= 'z') a -= 32;
        if (b >= 'a' && b <= 'z') b -= 32;
        if (a != b) return 0;
    }
    line += n;
    while (*line == ' ' || *line == '\t') line++;
    return *line == '=';
}

/* the settings REXCFG and REXPROP own, written into the profile's section;
 * every other line of the file stays as it is */
static int profile_write(const char *profile, int autoredir, int forcecore, const char *mode, long flags)
{
    static const char *const OWN[] = { "AutoRedirect", "ForceCore", "CompatMode", "SpoofVersion",
                                       "SpoofPlatform", "SpoofVersionOff", "Flags" };
    int  i, insec = 0, done = 0;
    char mine[400];
    char *old = NULL, *p, *line;
    long len = 0;
    FILE *f;
    sprintf(mine, "AutoRedirect=%d\r\nForceCore=%d\r\nCompatMode=%s\r\nFlags=0x%lx\r\n",
            autoredir ? 1 : 0, forcecore ? 1 : 0, mode, flags);

    f = fopen(profile, "rb");
    if (f) {
        fseek(f, 0, SEEK_END); len = ftell(f); fseek(f, 0, SEEK_SET);
        old = (char *)malloc((size_t)len + 2);
        if (old) { len = (long)fread(old, 1, (size_t)len, f); old[len] = 0; }
        fclose(f);
    }
    f = fopen(profile, "wb");
    if (!f) { free(old); return 0; }
    for (p = old; p && *p; ) {
        char *e = p, save;
        while (*e && *e != '\n') e++;
        if (*e == '\n') e++;
        save = *e; *e = 0; line = p;
        while (*line == ' ' || *line == '\t') line++;
        if (*line == '[') {
            if (insec && !done) { fputs(mine, f); done = 1; }
            insec = !_strnicmp(line + 1, REX_PROFILE_SECTION, strlen(REX_PROFILE_SECTION)) &&
                    line[1 + strlen(REX_PROFILE_SECTION)] == ']';
            fputs(p, f);
            if (insec && !done) { if (e[-1] != '\n') fputs("\r\n", f); fputs(mine, f); done = 1; }
        } else {
            int own = 0;
            if (insec) for (i = 0; i < (int)(sizeof OWN / sizeof OWN[0]); i++) if (key_is(line, OWN[i])) own = 1;
            if (!own) { fputs(p, f); if (!save && e[-1] != '\n') fputs("\r\n", f); }
        }
        *e = save; p = e;
    }
    if (!done) fprintf(f, "[%s]\r\n%s", REX_PROFILE_SECTION, mine);
    fclose(f);
    free(old);
    return 1;
}

int rex_compat_save(HWND dlg, const char *profile)
{
    long flags = 0, oldflags = 0;
    int  sel;
    char mode[40];
    rex_ini *ini;

    ini = rex_ini_load(profile);
    if (ini) { oldflags = rex_ini_get_long(ini, REX_PROFILE_SECTION, "Flags", 0); rex_ini_free(ini); }
    /* flags this dialog does not show stay as they are */
    flags = oldflags & ~(long)(REX_FLAG_SINGLECPU | REX_FLAG_DISABLEDEP | REX_FLAG_HIDPI | REX_FLAG_WINSXS | REX_FLAG_FORWARD);
    if (IsDlgButtonChecked(dlg, IDC_SINGLECPU)) flags |= REX_FLAG_SINGLECPU;
    if (IsDlgButtonChecked(dlg, IDC_NODEP))     flags |= REX_FLAG_DISABLEDEP;
    if (IsDlgButtonChecked(dlg, IDC_HIDPI))     flags |= REX_FLAG_HIDPI;
    if (IsDlgButtonChecked(dlg, IDC_WINSXS))    flags |= REX_FLAG_WINSXS;
    if (IsDlgButtonChecked(dlg, IDC_AUTOREDIR)) flags |= REX_FLAG_FORWARD;
    sel = (int)SendDlgItemMessageA(dlg, IDC_SPOOF, CB_GETCURSEL, 0, 0);
    if (sel < 0 || sel >= REX_OSVER_COUNT + 2) sel = 0;
    lstrcpyA(mode, sel == 0 ? "default" : sel == 1 ? "none" : REX_OSVERS[sel - 2].key);
    if (!profile_write(profile, IsDlgButtonChecked(dlg, IDC_AUTOREDIR), IsDlgButtonChecked(dlg, IDC_FORCECORE), mode, flags)) return 0;
    sel = (int)SendDlgItemMessageA(dlg, IDC_NETWORK, CB_GETCURSEL, 0, 0);
    { int x = (int)SendDlgItemMessageA(dlg, IDC_X64, CB_GETCURSEL, 0, 0); if (x >= 0 && x < 3) WritePrivateProfileStringA(REX_PROFILE_SECTION, "X64", x ? X64S[x].key : NULL, profile); }
    if (sel >= 0 && sel < 3) { WritePrivateProfileStringA(REX_PROFILE_SECTION, "Network", sel ? NETS[sel].key : NULL, profile); WritePrivateProfileStringA(NULL, NULL, NULL, profile); }
    return 1;
}

/* Without a dialog (REXCFG ... /MODE=key): the compatibility mode of one
 * profile - a key of REX_OSVERS, "default" or "none" - or, with profile ==
 * NULL, the system-wide default (a key or "none").  0 = stored, 1 = no such
 * mode, 2 = could not be written. */
int rex_compat_setmode(const char *profile, const char *mode)
{
    const REX_OSVER *o = rexos_find(mode);
    char key[40]; rex_ini *ini; int ar = 1, fc = 1; long flags = 0;
    if (o) lstrcpyA(key, o->key);
    else if (!lstrcmpiA(mode, "none")) lstrcpyA(key, "none");
    else if (profile && !lstrcmpiA(mode, "default")) lstrcpyA(key, "default");
    else return 1;
    if (!profile) return rexos_global_set(key) ? 0 : 2;
    ini = rex_ini_load(profile);
    if (ini) {
        ar = rex_ini_get_bool(ini, REX_PROFILE_SECTION, "AutoRedirect", 1);
        fc = rex_ini_get_bool(ini, REX_PROFILE_SECTION, "ForceCore", 1);
        flags = rex_ini_get_long(ini, REX_PROFILE_SECTION, "Flags", 0);
        rex_ini_free(ini);
    }
    return profile_write(profile, ar, fc, key, flags) ? 0 : 2;
}

/* ---- the system-wide default ------------------------------------------------ */
static INT_PTR CALLBACK global_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    (void)lp;
    switch (msg) {
    case WM_INITDIALOG: {
        char key[40]; const REX_OSVER *o;
        fill_modes(dlg, IDC_GMODE, 0);
        rexos_global_get(key, sizeof key);
        o = rexos_find(key);
        SendDlgItemMessageA(dlg, IDC_GMODE, CB_SETCURSEL, o ? 1 + index_of(o) : 0, 0);
        return TRUE;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK) {
            int sel = (int)SendDlgItemMessageA(dlg, IDC_GMODE, CB_GETCURSEL, 0, 0);
            if (sel < 0 || sel > REX_OSVER_COUNT) sel = 0;
            if (!rexos_global_set(sel ? REX_OSVERS[sel - 1].key : "none")) {
                MessageBoxA(dlg, "The system-wide default could not be stored.\n"
                                 "On Windows NT this needs an administrator account.",
                            REX_NAME, MB_ICONERROR);
                return TRUE;
            }
            EndDialog(dlg, 1); return TRUE;
        }
        if (LOWORD(wp) == IDCANCEL) { EndDialog(dlg, 0); return TRUE; }
        break;
    }
    return FALSE;
}

int rex_compat_global(HINSTANCE inst, HWND owner)
{
    int r = (int)DialogBoxParamA(inst, MAKEINTRESOURCEA(IDD_GLOBAL), owner, global_proc, 0);
    if (r == 1 && owner) show_global(owner);
    return r == 1;
}
