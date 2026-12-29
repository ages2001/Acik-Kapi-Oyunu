/*
 * rexunins.c - REXUNINS.EXE : reverses a RetroExtender installation
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   REXUNINS <UNINST.LOG>
 *
 * Reads the uninstall log written by REXSETUP and removes, in a safe order,
 * the Desktop shortcut / program group, the Add/Remove registry entry, every
 * copied file, and finally the install directory.  REXUNINS never touches a
 * file it did not record installing.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "rex.h"
#include "rexstr.h"
#include "rexlegacy.h"
#include "rexshort.h"
#include "rexwiz.h"

#define REGBASE "Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\"

/* split "a|b|c" in place */
static int split3(char *s, char **a, char **b, char **c)
{
    *a = s; *b = strchr(s, '|'); if (!*b) return 0; *(*b)++ = 0;
    *c = strchr(*b, '|');        if (!*c) return 0; *(*c)++ = 0;
    return 1;
}

/* ASSOC ".ext|progid|previous": give the extension back only if it is still
 * ours (another program may have taken it since). */
static void undo_assoc(char *rec)
{
    char *ext, *progid, *prev, cur[200]; HKEY k; DWORD n = sizeof cur, t;
    if (!split3(rec, &ext, &progid, &prev)) return;
    if (RegOpenKeyExA(HKEY_CLASSES_ROOT, ext, 0, KEY_READ | KEY_WRITE, &k) != ERROR_SUCCESS)
        return;
    if (RegQueryValueExA(k, NULL, NULL, &t, (LPBYTE)cur, &n) == ERROR_SUCCESS
        && t == REG_SZ && !rex_stricmp(cur, progid)) {
        if (*prev) {
            RegSetValueExA(k, NULL, 0, REG_SZ, (const BYTE *)prev, lstrlenA(prev) + 1);
            RegCloseKey(k);
        } else {
            RegCloseKey(k);
            if (RegDeleteKeyA(HKEY_CLASSES_ROOT, ext) != ERROR_SUCCESS) {
                /* has subkeys another program added: just clear our value */
                if (RegOpenKeyExA(HKEY_CLASSES_ROOT, ext, 0, KEY_WRITE, &k) == ERROR_SUCCESS) {
                    RegSetValueExA(k, NULL, 0, REG_SZ, (const BYTE *)"", 1);
                    RegCloseKey(k);
                }
            }
        }
    } else RegCloseKey(k);
}

/* PROGID: delete the class keys REXSETUP created (leaf first: NT's
 * RegDeleteKey does not delete subkeys) */
static void undo_progid(const char *progid)
{
    static const char *const sub[] = { "\\shell\\open\\command", "\\shell\\open",
                                       "\\shell", "\\DefaultIcon", "" };
    char k[200]; int i;
    for (i = 0; i < 5; i++) {
        wsprintfA(k, "%s%s", progid, sub[i]);
        RegDeleteKeyA(HKEY_CLASSES_ROOT, k);
    }
}

/* INIEXT "ext|exe|previous": WIN.INI [Extensions] (File Manager) */
static void undo_iniext(char *rec)
{
    char *ext, *exe, *prev, cur[MAX_PATH + 8];
    if (!split3(rec, &ext, &exe, &prev)) return;
    GetProfileStringA("Extensions", ext, "", cur, sizeof cur);
    if (rexl_strnicmp(cur, exe, lstrlenA(exe)) == 0)
        /* (a Setup run over an older one, before 28 Dec 2026, took RetroExtender itself for the program before it) */
        WriteProfileStringA("Extensions", ext, *prev && rexl_strnicmp(prev, exe, lstrlenA(exe)) ? prev : NULL);
}

/* tell Explorer the associations changed (shell32 4.0+, loaded on demand) */
static void notify_assoc(void)
{
    typedef void (WINAPI *PFN)(LONG, UINT, LPCVOID, LPCVOID);
    HMODULE sh = rexl_syslib("SHELL32.DLL");
    if (sh) {
        PFN f = (PFN)GetProcAddress(sh, "SHChangeNotify");
        if (f) f(0x08000000L /* SHCNE_ASSOCCHANGED */, 0, NULL, NULL);
        FreeLibrary(sh);
    }
}

/* Windows 95, 98 and ME: MoveFileEx is not there and answers no.  What WININIT.INI names in [rename] as NUL=file is deleted
 * at the next start; the file's short name, one line for each (the same key again and again: not for the profile functions). */
static void boot_delete9x(const char *f)
{
    char ini[MAX_PATH], sh[MAX_PATH], line[MAX_PATH + 8], *b, *p; HANDLE h; DWORD n = 0, got = 0, k;
    typedef DWORD (WINAPI *SP)(LPCSTR, LPSTR, DWORD); SP sp = (SP)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "GetShortPathNameA");      /* (NT 3.1 has none) */
    if (!sp || !sp(f, sh, MAX_PATH) || !GetWindowsDirectoryA(ini, MAX_PATH - 16)) return;
    lstrcatA(ini, "\\WININIT.INI"); wsprintfA(line, "NUL=%s\r\n", sh);
    h = CreateFileA(ini, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h != INVALID_HANDLE_VALUE) n = GetFileSize(h, NULL);
    if (n > 0x100000UL || (b = (char *)malloc(n + sizeof line + 16)) == NULL) { if (h != INVALID_HANDLE_VALUE) CloseHandle(h); return; }
    if (h != INVALID_HANDLE_VALUE) { if (!ReadFile(h, b, n, &got, NULL)) got = 0; CloseHandle(h); if (got != n) { free(b); return; } }
    b[n] = 0;
    for (p = b; *p; p++) if (*p == '[' && (p == b || p[-1] == '\n')) { char c = p[8]; int same; if (lstrlenA(p) < 8) break; p[8] = 0; same = !lstrcmpiA(p, "[rename]"); p[8] = c; if (same) break; }
    if (*p == '[' && lstrlenA(p) >= 8) {                /* after the section's line */
        while (*p && *p != '\n') p++;
        if (*p) p++; else { lstrcatA(b, "\r\n"); p = b + lstrlenA(b); }
    } else { if (n && b[n - 1] != '\n') lstrcatA(b, "\r\n"); lstrcatA(b, "[rename]\r\n"); p = b + lstrlenA(b); }
    k = (DWORD)lstrlenA(line); memmove(p + k, p, (size_t)lstrlenA(p) + 1); memcpy(p, line, k);
    h = CreateFileA(ini, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) { WriteFile(h, b, (DWORD)lstrlenA(b), &got, NULL); CloseHandle(h); }
    free(b);
}
/* A file goes now, or - it is open, a font Windows has loaded for one - with the next start.  (The last page says so; the
 * fonts of RetroExtender stayed on NT 3.51.) */
static void file_out(const char *f)
{
    SetFileAttributesA(f, FILE_ATTRIBUTE_NORMAL);
    if (DeleteFileA(f) || GetFileAttributesA(f) == 0xFFFFFFFFUL) return;
    if (GetVersion() & 0x80000000UL) boot_delete9x(f); else MoveFileExA(f, NULL, 4 /* MOVEFILE_DELAY_UNTIL_REBOOT */);
}
/* Windows 95, 98 and ME have nothing that takes a folder away at the next start, and a program that runs keeps its file and so
 * its folder (REXUNINS.EXE alone stayed in C:\\REXAPPS\\REX).  There a copy in the folder for temporary files does the work.  1: it does */
static int from_temp(const char *self, const char *cmdline)
{
    char t[MAX_PATH], x[MAX_PATH], *cl; STARTUPINFOA si; PROCESS_INFORMATION pi; int r = 0; DWORD n;
    if (!(GetVersion() & 0x80000000UL) || !lstrcmpiA(rex_basename(self), "REXUNTMP.EXE")) return 0;
    n = GetTempPathA(MAX_PATH - 16, t); if (!n || n >= MAX_PATH - 16) return 0;
    rex_path_join(t, "REXUNTMP.EXE", x, MAX_PATH);
    SetFileAttributesA(x, FILE_ATTRIBUTE_NORMAL); if (!CopyFileA(self, x, FALSE)) return 0;
    SetFileAttributesA(x, FILE_ATTRIBUTE_NORMAL);
    cl = (char *)malloc((size_t)lstrlenA(x) + (size_t)lstrlenA(cmdline) + 8); if (!cl) return 0;
    wsprintfA(cl, "\"%s\" ", x); lstrcatA(cl, cmdline); ZeroMemory(&si, sizeof si); si.cb = sizeof si;
    if (CreateProcessA(x, cl, NULL, NULL, FALSE, 0, NULL, t, &si, &pi)) { r = 1; CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
    free(cl);
    return r;
}
/* A folder of copies RetroExtender made in its own install folder: gone with it, and the folders in it.  own 0: everything.
 * own 1 (CD\\number: programs that cannot be prepared where they are, on a CD): the copies of programs and what belongs to
 * them; what such a program wrote beside itself is the user's and stays, with its folder. */
static void drop_copies(const char *dir, int own)
{
    static const char *const mine[] = { ".EXE", ".DLL", ".OCX", ".DRV", ".CPL", ".AX", ".RXP", ".COM", ".SCR", ".MANIFEST" };
    char pat[MAX_PATH], f[MAX_PATH]; WIN32_FIND_DATAA fd; HANDLE h; int i, again; const char *e;
    if (lstrlenA(dir) > MAX_PATH - 16) return;
    do {                                                      /* (NT 3.x: a folder inside is not removed while this one is being searched) */
        again = 0;
        rex_path_join(dir, "*.*", pat, MAX_PATH);
        h = FindFirstFileA(pat, &fd);
        if (h == INVALID_HANDLE_VALUE) break;
        do {
            if (!lstrcmpA(fd.cFileName, ".") || !lstrcmpA(fd.cFileName, "..") || lstrlenA(dir) + lstrlenA(fd.cFileName) > MAX_PATH - 2) continue;
            rex_path_join(dir, fd.cFileName, f, MAX_PATH);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                FindClose(h); h = INVALID_HANDLE_VALUE;
                drop_copies(f, own && lstrcmpiA(fd.cFileName, "_REX"));
                if (GetFileAttributesA(f) == 0xFFFFFFFFUL) { again = 1; break; }
                /* it stays: the others are looked for after it */
                h = FindFirstFileA(pat, &fd); if (h == INVALID_HANDLE_VALUE) break;
                while (lstrcmpiA(fd.cFileName, rex_basename(f)) && FindNextFileA(h, &fd)) ;
                continue;
            }
            e = strrchr(fd.cFileName, '.');
            if (own && lstrcmpiA(fd.cFileName, "HOME.TXT")) {
                for (i = 0; e && i < (int)(sizeof mine / sizeof mine[0]) && lstrcmpiA(e, mine[i]); i++) ;
                if (!e || i == (int)(sizeof mine / sizeof mine[0])) continue;
            }
            file_out(f);
        } while (FindNextFileA(h, &fd));
        if (h != INVALID_HANDLE_VALUE) FindClose(h);
    } while (again);
    if (!RemoveDirectoryA(dir) && !own && GetFileAttributesA(dir) != 0xFFFFFFFFUL) MoveFileExA(dir, NULL, 4);
}

/* a driver's file: now, or when Windows starts again (it is in memory until then) */
static void drop_driver(const char *n)
{
    typedef BOOL (WINAPI *MX)(LPCSTR, LPCSTR, DWORD); MX mx = (MX)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "MoveFileExA"); char p[MAX_PATH];
    if (GetVersion() & 0x80000000UL) return;
    GetSystemDirectoryA(p, MAX_PATH - 40); lstrcatA(p, "\\drivers\\"); lstrcatA(p, n);
    if (GetFileAttributesA(p) == 0xFFFFFFFFUL) return;
    if (!DeleteFileA(p) && mx) mx(p, NULL, 4 /* MOVEFILE_DELAY_UNTIL_REBOOT */);
}
static int file_has(const char *path, const char *what, int wide)
{
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); DWORD n = 0, k; int r = 0; char *b;
    if (h == INVALID_HANDLE_VALUE) return 0;
    k = GetFileSize(h, NULL);
    if (k < 0x800000UL && (b = (char *)malloc(k + 1)) != NULL) { if (ReadFile(h, b, k, &n, NULL)) { DWORD l = (DWORD)lstrlenA(what), j; for (k = 0; !r && k + l * (wide ? 2 : 1) <= n; k++) { for (j = 0; j < l && b[k + j * (wide ? 2 : 1)] == what[j]; j++) ; r = j == l; } } free(b); }
    CloseHandle(h);
    return r;
}
/* FATWIN, which Setup put in the place of Windows NT 3.1's Fastfat.sys: the original comes back if the user wants it, else the folder
 * with the program that can do it later stays.  1: keep that folder */
static int fat_driver(const char *dir, int silent)
{
    char d[MAX_PATH], x[MAX_PATH], f[MAX_PATH], q[600], cl[MAX_PATH + 8]; STARTUPINFOA si; PROCESS_INFORMATION pi; DWORD rc = 1;
    rex_path_join(dir, "FATWIN", d, MAX_PATH); rex_path_join(d, "FATINST.EXE", x, MAX_PATH);
    GetSystemDirectoryA(f, MAX_PATH - 40); lstrcatA(f, "\\drivers\\fastfat.sav"); if (GetFileAttributesA(f) == 0xFFFFFFFFUL || GetFileAttributesA(x) == 0xFFFFFFFFUL) return 0;
    lstrcpyA(f + lstrlenA(f) - 3, "sys"); if (!file_has(f, "\\FatWin", 1) && !file_has(f, "fatwin.sys", 0)) return 0;
    if (!silent) {
        wsprintfA(q, "FATWIN, the driver that keeps long file names on FAT drives, is in the place of Windows' own Fastfat.sys.\n\nPut the driver of Windows back?\n\n"
                  "Long names are not seen without FATWIN; programs that were installed under one may not find their files. With No, FATWIN stays, and\n    %s /U\nputs the original back later.", x);
        if (MessageBoxA(wiz.w, q, REX_NAME " - Uninstall", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) return 1;
    } else return 1;
    wsprintfA(cl, "\"%s\" /U", x); ZeroMemory(&si, sizeof si); si.cb = sizeof si; si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE;
    if (CreateProcessA(x, cl, NULL, NULL, FALSE, 0, NULL, d, &si, &pi)) { WaitForSingleObject(pi.hProcess, 60000); GetExitCodeProcess(pi.hProcess, &rc); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
    if (!rc) return 0;
    wsprintfA(q, "The driver of Windows could not be put back (error %lu).\n\n    %s\n\nstays, so that you can try again: FATINST /U.", (unsigned long)rc, d); MessageBoxA(wiz.w, q, REX_NAME " - Uninstall", MB_OK | MB_ICONEXCLAMATION);
    return 1;
}
/* REXK.SYS, the functions of later systems for drivers (REXLDR copied it to Windows' drivers).  A driver prepared by RetroExtender
 * that Windows starts by itself (ImDisk) does not load without it: then it stays, and the user hears why. */
static void kernel_layer(int silent)
{
    typedef SC_HANDLE (WINAPI *OM)(LPCSTR, LPCSTR, DWORD); typedef SC_HANDLE (WINAPI *OS)(SC_HANDLE, LPCSTR, DWORD); typedef BOOL (WINAPI *DS)(SC_HANDLE); typedef BOOL (WINAPI *CS)(SC_HANDLE, DWORD, LPSERVICE_STATUS);
    HMODULE a = LoadLibraryA("ADVAPI32.DLL"); OM om = (OM)GetProcAddress(a, "OpenSCManagerA"); OS os = (OS)GetProcAddress(a, "OpenServiceA"); DS ds = (DS)GetProcAddress(a, "DeleteService"), cl = (DS)GetProcAddress(a, "CloseServiceHandle"); CS cs = (CS)GetProcAddress(a, "ControlService");
    static const char base[] = "SYSTEM\\CurrentControlSet\\Services"; HKEY k, v; char n[128], p[MAX_PATH], f[MAX_PATH], who[300]; DWORD i, cb, ty, st; SC_HANDLE m, s; SERVICE_STATUS ss;
    if ((GetVersion() & 0x80000000UL) || !om || !os || !ds || !cl || !cs) return;
    who[0] = 0;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, base, 0, KEY_READ, &k) == ERROR_SUCCESS) {
        for (i = 0; RegEnumKeyA(k, i, n, sizeof n) == ERROR_SUCCESS; i++) {
            if (!lstrcmpiA(n, "RexK") || RegOpenKeyExA(k, n, 0, KEY_READ, &v) != ERROR_SUCCESS) continue;
            st = 9; cb = sizeof st; if (RegQueryValueExA(v, "Start", NULL, &ty, (BYTE *)&st, &cb) != ERROR_SUCCESS) st = 9;
            p[0] = 0; cb = sizeof p; if (RegQueryValueExA(v, "ImagePath", NULL, &ty, (BYTE *)p, &cb) != ERROR_SUCCESS) wsprintfA(p, "%s.SYS", n);
            RegCloseKey(v);
            if (st > 2) continue;
            GetSystemDirectoryA(f, MAX_PATH - 60); lstrcatA(f, "\\drivers\\"); lstrcatA(f, rex_basename(p));
            if (file_has(f, "REXK.SYS", 0) && lstrlenA(who) < 200) { if (who[0]) lstrcatA(who, ", "); lstrcatA(who, n); }
        }
        RegCloseKey(k);
    }
    if (who[0]) {
        char q[700];
        wsprintfA(q, "These drivers of other programs start with Windows and need RetroExtender's REXK.SYS:\n\n    %s\n\nIt stays in Windows' folder of drivers. Remove those programs first, or delete it when they are gone.", who);
        if (!silent) MessageBoxA(wiz.w, q, REX_NAME " - Uninstall", MB_OK | MB_ICONINFORMATION);
        return;
    }
    /* It starts before the session manager, which deletes the files that were in use: loaded once more, its file would stay (measured on
     * NT 3.1).  Off by the key: ChangeServiceConfig ends NT 3.1's controller. */
    lstrcpyA(p, base); lstrcatA(p, "\\RexK");
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, p, 0, KEY_SET_VALUE, &v) == ERROR_SUCCESS) { st = 4; RegSetValueExA(v, "Start", 0, REG_DWORD, (const BYTE *)&st, sizeof st); RegCloseKey(v); }
    if ((m = om(NULL, NULL, SC_MANAGER_ALL_ACCESS)) == NULL) return;
    if ((s = os(m, "RexK", SERVICE_ALL_ACCESS)) != NULL) { cs(s, SERVICE_CONTROL_STOP, &ss); ds(s); cl(s); }
    cl(m); drop_driver("REXK.SYS");
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmdline, int show)
{
    char logpath[MAX_PATH], self[MAX_PATH]; int simd = 0;
    char name[256] = "this application";
    FILE *f; char line[1024];
    /* collected items */
    static char files[3000][MAX_PATH]; int nf = 0;
    static char lnks[32][MAX_PATH];   int nl = 0;
    static char dirs[400][MAX_PATH];   int nd = 0;
    char progman[256] = ""; char regkey[MAX_PATH] = "";
    static char assoc[16][400];      int na = 0;
    static char iniext[16][400];     int ni = 0;
    static char progids[4][128];     int np = 0;
    static char fontsub[4][128];     int nfs = 0;
    static char stdkeys[4][128];     int nsk = 0;
    int i, silent = 0;
    (void)prev; (void)show; (void)inst;

    GetModuleFileNameA(NULL, self, MAX_PATH);


    { char *p=cmdline,*t=logpath,*e=logpath+MAX_PATH-1; int quoted;
      while(*p==' ')p++;
      quoted = (*p=='"'); if (quoted) p++;
      while(*p && t<e && (quoted ? *p!='"' : *p!=' ')) *t++=*p++;
      *t=0;
      /* /S after it (looked for in all of the line it was found in a folder's name: C:\\MY-SETUP) */
      for (; *p; p++) if ((p[0]=='/'||p[0]=='-') && (p[1]=='S'||p[1]=='s') && (p[-1]==' '||p[-1]=='"')) { silent=1; break; } }
    if (!logpath[0]) { MessageBoxA(NULL,"No uninstall log specified.",REX_NAME,MB_ICONERROR); return 1; }
    if (!silent && from_temp(self, cmdline)) return 0;           /* (with /S somebody waits for this very program) */

    f = fopen(logpath, "rb");
    if (!f) { MessageBoxA(NULL,"Uninstall log not found.",REX_NAME,MB_ICONERROR); return 1; }
    while (fgets(line, sizeof line, f)) {
        char *nl2 = line + strlen(line);
        while (nl2>line && (nl2[-1]=='\r'||nl2[-1]=='\n'||nl2[-1]==' ')) *--nl2=0;
        if (line[0]==';'||line[0]==0) continue;
        if (!strncmp(line,"NAME ",5))        rex_strlcpy(name,line+5,sizeof name);
        else if (!strncmp(line,"FILE ",5)&&nf<3000) rex_strlcpy(files[nf++],line+5,MAX_PATH);
        else if (!strncmp(line,"LNK ",4) &&nl<32)  rex_strlcpy(lnks[nl++],line+4,MAX_PATH);
        else if (!strncmp(line,"DIR ",4) &&nd<400)  rex_strlcpy(dirs[nd++],line+4,MAX_PATH);
        else if (!strncmp(line,"PROGMAN ",8))  rex_strlcpy(progman,line+8,sizeof progman);
        else if (!strncmp(line,"REGKEY ",7))   rex_strlcpy(regkey,line+7,MAX_PATH);
        else if (!strncmp(line,"ASSOC ",6) &&na<16)  rex_strlcpy(assoc[na++],line+6,400);
        else if (!strncmp(line,"INIEXT ",7)&&ni<16)  rex_strlcpy(iniext[ni++],line+7,400);
        else if (!strncmp(line,"PROGID ",7)&&np<4)   rex_strlcpy(progids[np++],line+7,128);
        else if (!strncmp(line,"FONTSUB ",8)&&nfs<4) rex_strlcpy(fontsub[nfs++],line+8,128);
        else if (!strncmp(line,"STDKEY ",7)&&nsk<4)  rex_strlcpy(stdkeys[nsk++],line+7,128);
        else if (!strncmp(line,"PACK winsimd",12)||!strncmp(line,"PACKKEPT winsimd",16)) simd = 1;
    }
    fclose(f);

    if (!silent) {                                     /* pages as in Setup (rexwiz.h) */
        char q[900], t[96]; int rex = !lstrcmpiA(name, "RetroExtender");
        wsprintfA(t, "Remove %.70s", name);
        wsprintfA(q, "%.200s and all of its %sfiles will be removed from this computer.\n\n"
                     "%s"
                     "Documents you made with your programs stay where they are.\n\n\n"
                     "Choose Remove to begin, or Cancel to keep it.", name, rex ? "" : "RetroExtender ",
                     rex ? "Programs that need RetroExtender do not start without it. Close them before you go on.\n\n" : "Close the program before you go on.\n\n");
        wiz.warn = 1;
        if (wiz_open(t)) {
            wiz_page(WIZ_COVER, t, q); wiz_buttons("", "&Remove", "Cancel");
            if (wiz_run(wiz.cancel, NULL) != 1) { wiz_close(); return 0; }
            wiz_progress("Removing", "The files are being removed.");
            rexg_begin(t, "Removing shortcuts and settings.", name);
        } else if (MessageBoxA(NULL, q, REX_NAME " - Uninstall", MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) != IDYES) return 0;
    }

    if (nd) for (i=0;i<nf;i++) if (!lstrcmpiA(rex_basename(files[i]), "FATINST.EXE")) {
        if (fat_driver(dirs[0], silent)) for (i=0;i<nf;i++) { int l = lstrlenA(dirs[0]); if (lstrlenA(files[i]) > l + 8 && !rexl_strnicmp(files[i] + l, "\\FATWIN\\", 8)) files[i][0] = 0; }
        break;
    }
    /* WINSIMD, the driver Setup installed for SSE (PACKS.INI): it takes itself away, before its files go */
    if (simd && nd) {
        char d[MAX_PATH], x[MAX_PATH], cl[MAX_PATH + 24]; STARTUPINFOA si; PROCESS_INFORMATION pi; HKEY k; DWORD rc = 1;
        rex_path_join(dirs[0], "WINSIMD", d, MAX_PATH); rex_path_join(d, "WINSIMD.EXE", x, MAX_PATH);
        if (GetFileAttributesA(x) != 0xFFFFFFFFUL && !silent &&
            MessageBoxA(wiz.w, "Setup also installed WINSIMD, a driver that lets programs use the SSE instructions of the processor.\n\nRemove it as well?\n\nChoose No if you use it without RetroExtender.",
                        REX_NAME " - Uninstall", MB_YESNO | MB_ICONQUESTION) == IDYES) {
            wsprintfA(cl, "\"%s\" /remove /silent", x); ZeroMemory(&si, sizeof si); si.cb = sizeof si; si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE;
            if (CreateProcessA(x, cl, NULL, NULL, FALSE, 0, NULL, d, &si, &pi)) { WaitForSingleObject(pi.hProcess, 60000); GetExitCodeProcess(pi.hProcess, &rc); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
            if (!rc) drop_driver("WINSIMD.SYS");
            if (!rc && RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender\\Packs", 0, KEY_WRITE, &k) == ERROR_SUCCESS) { RegDeleteValueA(k, "winsimd"); RegCloseKey(k); RegDeleteKeyA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender\\Packs"); }
        }
    }

    /* shortcuts */
    for (i=0;i<nl;i++) DeleteFileA(lnks[i]);
    if (progman[0]) rex_progman_delgroup(progman);

    /* file associations: extensions first, then the class keys */
    for (i=0;i<na;i++) undo_assoc(assoc[i]);
    for (i=0;i<ni;i++) undo_iniext(iniext[i]);
    for (i=0;i<np;i++) undo_progid(progids[i]);
    if (na) notify_assoc();

    /* font substitutes REXSETUP added (FONTSUB "name|face"): gone again if still ours */
    for (i=0;i<nfs;i++) {
        char *bar = strchr(fontsub[i], '|'); HKEY k; char cur[128]; DWORD cb = sizeof cur, t = 0;
        if (!bar) continue;
        *bar++ = 0;
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\FontSubstitutes", 0,
                          KEY_READ | KEY_WRITE, &k) != ERROR_SUCCESS) continue;
        if (RegQueryValueExA(k, fontsub[i], NULL, &t, (BYTE *)cur, &cb) == ERROR_SUCCESS && !lstrcmpiA(cur, bar))
            RegDeleteValueA(k, fontsub[i]);
        RegCloseKey(k);
    }

    /* standard keys REXSETUP created (STDKEY "HKLM|path"): gone again if still empty
     * (checked first: RegDeleteKey of Windows 9x would take subkeys along) */
    for (i=0;i<nsk;i++) {
        char *bar = strchr(stdkeys[i], '|'); HKEY root, k; DWORD nsub = 0, nval = 0;
        if (!bar) continue;
        *bar++ = 0;
        root = !lstrcmpA(stdkeys[i], "HKCU") ? HKEY_CURRENT_USER : HKEY_LOCAL_MACHINE;
        if (RegOpenKeyExA(root, bar, 0, KEY_READ, &k) != ERROR_SUCCESS) continue;
        if (RegQueryInfoKeyA(k, NULL, NULL, NULL, &nsub, NULL, NULL, &nval, NULL, NULL, NULL, NULL) != ERROR_SUCCESS) nsub = 1;
        RegCloseKey(k);
        if (!nsub && !nval) RegDeleteKeyA(root, bar);
    }

    /* the note of the folder a package was put in (rexsetup.c, was_put): for every one whose log is gone now or is this one */
    {
        HKEY k; char v[MAX_PATH], d[MAX_PATH], f[MAX_PATH]; DWORD q = 0, vc, dc, ty;
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender\\Folders", 0, KEY_READ | KEY_WRITE, &k) == ERROR_SUCCESS) {
            while (vc = MAX_PATH, dc = MAX_PATH, RegEnumValueA(k, q, v, &vc, NULL, &ty, (BYTE *)d, &dc) == ERROR_SUCCESS) {
                rex_path_join(d, "UNINST.LOG", f, MAX_PATH);
                if (ty == REG_SZ && (!lstrcmpiA(f, logpath) || GetFileAttributesA(f) == 0xFFFFFFFFUL)) RegDeleteValueA(k, v); else q++;
            }
            RegCloseKey(k); if (!q) RegDeleteKeyA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender\\Folders");
        }
    }

    /* RetroExtender's own loader, recorded by REXLDR and REXSETUP for
     * programs started without it: forgotten when its file goes */
    {
        HKEY k; char ldr[MAX_PATH]; DWORD cb = sizeof ldr, ty = 0;
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender", 0, KEY_READ | KEY_WRITE, &k) == ERROR_SUCCESS) {
            if (RegQueryValueExA(k, "Loader", NULL, &ty, (BYTE *)ldr, &cb) == ERROR_SUCCESS && ty == REG_SZ)
                for (i = 0; i < nf; i++) if (!lstrcmpiA(files[i], ldr)) {
                    HKEY cv; DWORD made = 0, mc = sizeof made;
                    {   /* the COM servers REXLDR registered (rexcom.c) */
                        char cl[MAX_PATH + 24]; STARTUPINFOA si; PROCESS_INFORMATION pi;
                        wsprintfA(cl, "\"%s\" /UNREGCOM", ldr);
                        ZeroMemory(&si, sizeof si); si.cb = sizeof si;
                        if (CreateProcessA(ldr, cl, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
                            WaitForSingleObject(pi.hProcess, 60000);
                            CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
                        }
                    }
                    RegDeleteValueA(k, "Loader");
                    RegDeleteKeyA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender\\DriverRight");      /* the answers to REXSHIM's question about device drivers (rexdrvr.h) */
                    /* the ProgramFilesDir REXLDR wrote on NT 3.x (rexldr.c) */
                    if (RegQueryValueExA(k, "MadeProgramFilesDir", NULL, NULL, (BYTE *)&made, &mc) == ERROR_SUCCESS && made &&
                        RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software\\Microsoft\\Windows\\CurrentVersion", 0, KEY_WRITE, &cv) == ERROR_SUCCESS) {
                        RegDeleteValueA(cv, "ProgramFilesDir"); RegDeleteValueA(cv, "CommonFilesDir");
                        RegCloseKey(cv);
                    }
                    RegDeleteValueA(k, "MadeProgramFilesDir");
                    made = 0; mc = sizeof made;                      /* and the DirectX version */
                    if (RegQueryValueExA(k, "MadeDirectXVersion", NULL, NULL, (BYTE *)&made, &mc) == ERROR_SUCCESS && made &&
                        RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software\\Microsoft\\DirectX", 0, KEY_WRITE, &cv) == ERROR_SUCCESS) {
                        RegDeleteValueA(cv, "Version"); RegDeleteValueA(cv, "InstalledVersion"); RegCloseKey(cv);
                    }
                    RegDeleteValueA(k, "MadeDirectXVersion");
                    made = 0; mc = sizeof made;                      /* and the list of keyboard layouts (NT 3.1) */
                    if (RegQueryValueExA(k, "MadeKeyboardLayouts", NULL, NULL, (BYTE *)&made, &mc) == ERROR_SUCCESS && made) {
                        static const char lk[] = "SYSTEM\\CurrentControlSet\\Control\\Keyboard Layouts"; char n[64]; DWORD q = 0;
                        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, lk, 0, KEY_READ | KEY_WRITE, &cv) == ERROR_SUCCESS) {
                            while (q < 200 && RegEnumKeyA(cv, q, n, sizeof n) == ERROR_SUCCESS) if (RegDeleteKeyA(cv, n) != ERROR_SUCCESS) q++;
                            RegCloseKey(cv);
                        }
                        RegDeleteKeyA(HKEY_LOCAL_MACHINE, lk);
                    }
                    RegDeleteValueA(k, "MadeKeyboardLayouts");
                    break;
                }
            {   /* nothing in it any more: the key too (Windows 9x would take keys in it along, so look first) */
                DWORD ns = 1, nv = 1; if (RegQueryInfoKeyA(k, NULL, NULL, NULL, &ns, NULL, NULL, &nv, NULL, NULL, NULL, NULL) != ERROR_SUCCESS) ns = 1;
                RegCloseKey(k); if (!ns && !nv) RegDeleteKeyA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender");
            }
        }
    }

    /* Add/Remove registry entry */
    if (regkey[0]) {
        /* regkey is "Software\...\Uninstall\<AppId>" under HKLM */
        RegDeleteKeyA(HKEY_LOCAL_MACHINE, regkey);
    }

    /* RetroExtender itself: the time zones it put into the registry (REXSETUP, time_zones) */
    for (i=0;i<nf;i++) if (!lstrcmpiA(rex_basename(files[i]), "REXSHIM.DLL")) {
        int j; HMODULE m = NULL; int (WINAPI *f)(int);
        for (j=0;j<nf;j++) if (!lstrcmpiA(rex_basename(files[j]), "REXLDR.EXE")) {
            m = LoadLibraryExA(files[i], NULL, 8 /* LOAD_WITH_ALTERED_SEARCH_PATH */);      /* (this program may run in another folder, and what REXSHIM needs lies beside it: from_temp) */
            break;
        }
        f = m ? (int (WINAPI *)(int))GetProcAddress(m, "RexTimeZones") : NULL;
        if (f) f(2);
        if (m) FreeLibrary(m);
        break;
    }
    /* files (skip our own running image; delete it after reboot) */
    if (wiz.w) rexg_begin("", "Removing files.", name);
    for (i=0;i<nf;i++) {
        if (wiz.w && !(i & 7)) { rexg_file(rex_basename(files[i])); rexg_pos(i, nf); }
        if (!files[i][0] || lstrcmpiA(files[i], self) == 0) continue;
        file_out(files[i]);
    }

    /* RetroExtender itself: the prepared copies REXLDR made beside it (SHADOW\,
     * the DLLs of its Windows Installer in MSI\, its store of patched runtime DLLs) are in no log */
    for (i=0;i<nf;i++) if (!lstrcmpiA(rex_basename(files[i]), "REXLDR.EXE")) {
        static const char *sub[] = { "MSI\\_REX", "MSI", "COM\\_REX", "COM", "SHADOW\\_REX", "SHADOW", "ROSRT\\_C", "ROSRT\\_REX", "RT\\_REX", "RT", "RUND\\_REX", "RUND", "ICONS", "CMD\\_REX", "CMD", "GECKO\\_REX", "GECKO", "HH\\_REX", "HH", "ORIG", "_REX" };     /* (GECKO: 84 MB stayed on NT 3.51 after a help file had been read) */
        char d[MAX_PATH], s2[MAX_PATH]; int j;
        rex_dirname(files[i], d, MAX_PATH);
        for (j = 0; j < (int)(sizeof sub / sizeof sub[0]); j++) { rex_path_join(d, sub[j], s2, MAX_PATH); drop_copies(s2, 0); }
        rex_path_join(d, "CD", s2, MAX_PATH); drop_copies(s2, 1);
        rex_path_join(d, "REXPREP.TXT", s2, MAX_PATH); DeleteFileA(s2);
        if (GetVersion() & 0x80000000UL) {                 /* the resources of x64 programs that did not come to their end (src/rex64/r64ldr.c) */
            WIN32_FIND_DATAA t; HANDLE h; DWORD n = GetTempPathA(MAX_PATH, d);
            if (n && n < MAX_PATH - 14) { lstrcpyA(d + n, "R64*.TMP"); h = FindFirstFileA(d, &t); if (h != INVALID_HANDLE_VALUE) { do { lstrcpyA(d + n, t.cFileName); DeleteFileA(d); } while (FindNextFileA(h, &t)); FindClose(h); } }
        }
    }

    for (i=0;i<nf;i++) if (!lstrcmpiA(rex_basename(files[i]), "REXLDR.EXE")) { kernel_layer(silent); break; }

    DeleteFileA(logpath);                                  /* (this program's own list) */
    if (GetVersion() & 0x80000000UL) boot_delete9x(self);
    if (nd) { char r[MAX_PATH]; rex_path_join(dirs[0], "SETUP.RUN", r, MAX_PATH); DeleteFileA(r); }      /* (Setup's mark, when it was cut off) */
    /* directories: try now; schedule leftover (incl. this exe) for reboot */
    for (i=nd-1;i>=0;i--) {
        if (!RemoveDirectoryA(dirs[i])) {
#ifdef MOVEFILE_DELAY_UNTIL_REBOOT
            MoveFileExA(self, NULL, MOVEFILE_DELAY_UNTIL_REBOOT);
            MoveFileExA(dirs[i], NULL, MOVEFILE_DELAY_UNTIL_REBOOT);
#endif
        }
    }

    if (nd) {                                              /* C:\\REXAPPS, the folder over it that Setup made: when nothing is in it any more */
        char up[MAX_PATH]; rex_dirname(dirs[0], up, MAX_PATH);
        if (!lstrcmpiA(rex_basename(up), "REXAPPS")) RemoveDirectoryA(up);
    }

    if (wiz.w) {
        char t[96];
        wsprintfA(t, "%.70s was removed", name);
        rexg_pos(1, 1); rexg_end();
        wiz_page(WIZ_COVER, t, "Files that were still in use go with the next restart of Windows.");
        wiz_buttons("", "&Finish", "");
        wiz_run(NULL, NULL);
        wiz_close();
    }
    return 0;
}
