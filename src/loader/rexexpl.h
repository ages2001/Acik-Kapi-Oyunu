/*
 * rexexpl.h - REXLDR: the Explorer of a later Windows on Windows NT 3.x
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 *
 * Windows NT 3.x has no shell with folders: nothing in its registry says what opens a folder or a drive, and the classes of
 * SHELL32, BROWSEUI and SHDOCVW are not there.  Microsoft's set-up of the later Windows writes both.  Here REXLDR does it when an
 * EXPLORER.EXE with its own DLLs (a file *.LOC beside it, see own_first) is started for the first time: the DLLs register
 * themselves (REXRUND /REGSVR32 as REXREG.EXE in their folder, so that they find each other), and the few entries every Windows has
 * are written where nothing is yet.  Not on Windows 95, NT 4.0 and later: those have a shell of their own, whose entries stay.
 */
static void xp_key(const char *key, const char *name, const char *val, int always)
{
    HKEY k; DWORD d;
    if (RegCreateKeyExA(HKEY_CLASSES_ROOT, key, 0, "", 0, KEY_ALL_ACCESS, NULL, &k, &d) != ERROR_SUCCESS) return;
    if (always || RegQueryValueExA(k, name, NULL, NULL, NULL, NULL) != ERROR_SUCCESS) RegSetValueExA(k, name, 0, REG_SZ, (const BYTE *)val, (DWORD)lstrlenA(val) + 1);
    RegCloseKey(k);
}
/* the desktop as a web page (Active Desktop: bit 6 of ShellState's flags) is off with a new Explorer, as Windows XP's and 2000's set-up
 * leave it: left to itself the shell drew the desktop's ground with MSHTML, on every start, for no more than a wallpaper */
static void explorer_nohtml(void)
{
    static const BYTE std[36] = { 0x24,0,0,0, 0x30,0x28,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0, 1,0,0,0, 13,0,0,0, 0,0,0,0, 2,0,0,0 };
    BYTE b[256]; DWORD n = sizeof b, ty, d; HKEY k;
    if (RegCreateKeyExA(HKEY_CURRENT_USER, "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer", 0, "", 0, KEY_ALL_ACCESS, NULL, &k, &d) != ERROR_SUCCESS) return;
    if (RegQueryValueExA(k, "ShellState", NULL, &ty, b, &n) != ERROR_SUCCESS || n < 8 || ty != REG_BINARY) RegSetValueExA(k, "ShellState", 0, REG_BINARY, std, sizeof std);
    else if (b[4] & 0x40) { b[4] &= (BYTE)~0x40; RegSetValueExA(k, "ShellState", 0, REG_BINARY, b, n); }
    RegCloseKey(k);
}
static void explorer_set(const char *self, const char *instdir, const char *target, const char *dir)
{
    static const char *const dl[] = { "SHELL32.DLL", "BROWSEUI.DLL", "SHDOCVW.DLL", "MYDOCS.DLL", "NTSHRUI.DLL", "WEBVW.DLL", "WEBCHECK.DLL" };
    /* key, name, value ("%E": the Explorer, "%S": its SHELL32), 1: also over what is there */
    static const struct { const char *k, *n, *v; int a; } R[] = {
        { "Folder", "", "Folder", 0 }, { "Folder\\DefaultIcon", "", "%S,3", 1 },
        { "Folder\\shell\\open\\ddeexec", "", "[ViewFolder(\"%l\", %I, %S_)]", 0 }, { "Folder\\shell\\open\\ddeexec\\application", "", "Folders", 0 },
        { "Folder\\shell\\open\\ddeexec\\ifexec", "", "[]", 0 }, { "Folder\\shell\\open\\ddeexec\\topic", "", "AppProperties", 0 },
        { "Folder\\shell\\explore\\command", "", "%E /e,/idlist,%I,%L", 1 }, { "Folder\\shell\\explore\\ddeexec", "", "[ExploreFolder(\"%l\", %I, %S_)]", 0 },
        { "Folder\\shell\\explore\\ddeexec\\application", "", "Folders", 0 }, { "Folder\\shell\\explore\\ddeexec\\ifexec", "", "[]", 0 }, { "Folder\\shell\\explore\\ddeexec\\topic", "", "AppProperties", 0 },
        { "Directory", "", "File Folder", 0 }, { "Directory", "AlwaysShowExt", "", 0 }, { "Directory\\DefaultIcon", "", "%S,3", 1 }, { "Directory\\shell", "", "none", 0 },
        { "Drive", "", "Drive", 0 }, { "Drive\\DefaultIcon", "", "%S,8", 1 }, { "Drive\\shell", "", "none", 0 },
        { ".lnk", "", "lnkfile", 0 }, { "lnkfile", "", "Shortcut", 0 }, { "lnkfile", "IsShortcut", "", 0 }, { "lnkfile", "NeverShowExt", "", 0 }, { "lnkfile\\CLSID", "", "{00021401-0000-0000-C000-000000000046}", 0 },
        { "lnkfile\\shellex\\IconHandler", "", "{00021401-0000-0000-C000-000000000046}", 0 }, { "lnkfile\\shellex\\DropHandler", "", "{00021401-0000-0000-C000-000000000046}", 0 },
        { ".exe", "", "exefile", 0 }, { "exefile", "", "Application", 0 }, { "exefile\\DefaultIcon", "", "%1", 0 }, { "exefile\\shell\\open\\command", "", "\"%1\" %*", 0 },
        { ".com", "", "comfile", 0 }, { "comfile", "", "MS-DOS Application", 0 }, { "comfile\\DefaultIcon", "", "%S,2", 0 }, { "comfile\\shell\\open\\command", "", "\"%1\" %*", 0 },
        { ".bat", "", "batfile", 0 }, { "batfile", "", "MS-DOS Batch File", 0 }, { "batfile\\DefaultIcon", "", "%S,-153", 0 }, { "batfile\\shell\\open\\command", "", "\"%1\" %*", 0 },
        { ".cmd", "", "cmdfile", 0 }, { "cmdfile", "", "Windows NT Command Script", 0 }, { "cmdfile\\DefaultIcon", "", "%S,-153", 0 }, { "cmdfile\\shell\\open\\command", "", "\"%1\" %*", 0 },
        { ".dll", "", "dllfile", 0 }, { "dllfile", "", "Application Extension", 0 }, { "dllfile\\DefaultIcon", "", "%S,-154", 0 },
        { ".sys", "", "sysfile", 0 }, { "sysfile", "", "System file", 0 }, { "sysfile\\DefaultIcon", "", "%S,-154", 0 },
        { ".ini", "", "inifile", 0 }, { "inifile", "", "Configuration Settings", 0 }, { "inifile\\DefaultIcon", "", "%S,-151", 0 }, { "inifile\\shell\\open\\command", "", "NOTEPAD.EXE %1", 0 },
        { ".inf", "", "inffile", 0 }, { "inffile", "", "Setup Information", 0 }, { "inffile\\DefaultIcon", "", "%S,-151", 0 }, { "inffile\\shell\\open\\command", "", "NOTEPAD.EXE %1", 0 },
        { ".txt", "", "txtfile", 0 }, { "txtfile", "", "Text Document", 0 }, { "txtfile\\DefaultIcon", "", "%S,-152", 0 }, { "txtfile\\shell\\open\\command", "", "NOTEPAD.EXE %1", 0 },
        { ".hlp", "", "hlpfile", 0 }, { "hlpfile", "", "Help File", 0 }, { "hlpfile\\DefaultIcon", "", "%S,23", 0 }, { "hlpfile\\shell\\open\\command", "", "WINHLP32.EXE %1", 0 },
    };
    char ex[MAX_PATH], sh[MAX_PATH], want[MAX_PATH + 40], have[MAX_PATH + 40], rr[MAX_PATH], src[MAX_PATH], cmd[2048], v[MAX_PATH + 60]; const char *s; char *o; int i, set; DWORD n = sizeof have, ty; HKEY k; STARTUPINFOA si; PROCESS_INFORMATION pi;
    DWORD w = GetVersion();
    if ((w & 0x80000000UL) || LOBYTE(LOWORD(w)) != 3 || rex_stricmp(rex_basename(target), "EXPLORER.EXE") || !own_first(dir)) return;
    rex_path_join(dir, "EXPLORER.EXE", ex, MAX_PATH); rex_path_join(dir, "SHELL32.DLL", sh, MAX_PATH);
    if (GetFileAttributesA(sh) == 0xFFFFFFFFUL) return;
    wsprintfA(want, "%s /idlist,%%I,%%L", ex); have[0] = 0;
    if (RegOpenKeyExA(HKEY_CLASSES_ROOT, "Folder\\shell\\open\\command", 0, KEY_READ, &k) == ERROR_SUCCESS) { if (RegQueryValueExA(k, "", NULL, &ty, (BYTE *)have, &n) != ERROR_SUCCESS) have[0] = 0; RegCloseKey(k); }
    if (!lstrcmpiA(want, have)) return;                      /* done */
    ldr_trace("REXLDR: the classes of this Explorer are registered", ex, 0, 0); explorer_nohtml();
    rex_path_join(instdir, "REXRUND.EXE", src, MAX_PATH); rex_path_join(dir, "REXREG.EXE", rr, MAX_PATH);
    if (!CopyFileA(src, rr, FALSE)) return;
    wsprintfA(cmd, "\"%s\" \"%s\" /REGSVR32 /s /i", self, rr);
    for (i = 0; i < (int)(sizeof dl / sizeof dl[0]); i++) { rex_path_join(dir, dl[i], src, MAX_PATH); if (GetFileAttributesA(src) != 0xFFFFFFFFUL && lstrlenA(cmd) + MAX_PATH < (int)sizeof cmd) { lstrcatA(cmd, " \""); lstrcatA(cmd, src); lstrcatA(cmd, "\""); } }
    ZeroMemory(&si, sizeof si); si.cb = sizeof si; set = GetEnvironmentVariableA("REX_LDR", v, sizeof v) > 0; if (!set) SetEnvironmentVariableA("REX_LDR", self);
    if (CreateProcessA(self, cmd, NULL, NULL, FALSE, 0, NULL, dir, &si, &pi)) { rexldr_wait(pi.hProcess); if (!GetExitCodeProcess(pi.hProcess, &n)) n = 0xFFFF; CloseHandle(pi.hThread); CloseHandle(pi.hProcess); ldr_trace("REXLDR: registered, answer of REGSVR32's work", rr, n, 0); }
    else ldr_trace("REXLDR: not started", cmd, GetLastError(), 0);
    if (!set) SetEnvironmentVariableA("REX_LDR", NULL);
    DeleteFileA(rr); rex_path_join(dir, "REXREG.RXP", rr, MAX_PATH); DeleteFileA(rr); rex_path_join(dir, "_REX\\REXREG.EXE", rr, MAX_PATH); SetFileAttributesA(rr, FILE_ATTRIBUTE_NORMAL); DeleteFileA(rr);
    for (i = 0; i < (int)(sizeof R / sizeof R[0]); i++) {
        for (o = v, s = R[i].v; *s && o < v + sizeof v - MAX_PATH; ) {
            if (s[0] == '%' && s[1] == 'S' && s[2] == '_') { *o++ = '%'; *o++ = 'S'; s += 3; }
            else if (s[0] == '%' && (s[1] == 'S' || s[1] == 'E')) { lstrcpyA(o, s[1] == 'S' ? sh : ex); o += lstrlenA(o); s += 2; }
            else *o++ = *s++;
        }
        *o = 0; xp_key(R[i].k, R[i].n, v, R[i].a);
    }
    xp_key("Folder\\shell\\open\\command", "", want, 1);      /* (last: this one says that all is done) */
}
