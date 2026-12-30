/*
 * rexsetup.c - REXSETUP.EXE : OS-aware application installer
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   REXSETUP [package.ini] [install-dir]
 *
 * Reads a package descriptor, copies the package into the install directory,
 * import-patches the main executable so it runs on the host, writes the app
 * profile, and creates shortcuts appropriate to the host shell:
 *
 *   Program Manager hosts (NT 3.1 / 3.5x):  a program group containing an
 *       application item AND an uninstall item.
 *   Explorer hosts (NT4 / Win9x / 2000 / XP):  a Desktop shortcut for the app
 *       plus an "Add/Remove Programs" entry whose Uninstall runs REXUNINS.
 *
 * An uninstall log (UNINST.LOG) records everything created so REXUNINS can
 * reverse it precisely.  No operating-system file is ever modified.
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include "rex.h"
#include "rexlegacy.h"
#include "rexsimd.h"
#include "rexini.h"
#include "rexstr.h"
#include "rexapis.h"
#include "rexuniapis.h"
#include "rexshort.h"
#include "../core/rexpe.h"
#include "rexhost.h"
#include "rexfit.h"
#include "rexcorel.h"
#include "rexbulk.h"
#include "rexprog.h"
#include "rexwiz.h"

#define UNINST_LOG "UNINST.LOG"
#define REGBASE "Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\"

static FILE *g_log = NULL;
static int   g_reboot = 0;      /* a runtime pack needs a restart to load */
static int   g_silent = 0;      /* /S: no UI; optional packs are skipped  */
/* each line goes out at once: a Setup that stops half-way (power, a hang)
 * leaves an uninstall log - and a record - of what it had done */
static void logline(const char *kind, const char *val)
{ if (g_log) { fprintf(g_log, "%s %s\n", kind, val); fflush(g_log); } }

/* An update writes a new log, and what only the older one knew was forgotten (measured on NT 3.51, 28 Dec 2026: SHLWAPI.DLL and
 * DBGHELP.DLL that the first Setup had put beside REXLDR stayed after "Remove", and Paintbrush did not get .MSP back, because
 * the second Setup had found RetroExtender there).  So at the end the older log's lines come in: files, folders and shortcuts
 * that are still there, keys and font names, and who had a file name extension BEFORE RetroExtender. */
static char *g_oldlog;
static char *log_text(const char *path)
{
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); DWORD n, got = 0; char *t;
    if (h == INVALID_HANDLE_VALUE) return NULL;
    n = GetFileSize(h, NULL);
    t = n < 0x400000UL ? (char *)malloc(n + 1) : NULL;
    if (t) { if (!ReadFile(h, t, n, &got, NULL)) got = 0; t[got] = 0; }
    CloseHandle(h);
    return t;
}
/* the line at p: its length, *next the one after it */
static int log_line(const char *p, const char **next)
{
    int n = 0, k;
    while (p[n] && p[n] != '\r' && p[n] != '\n') n++;
    for (k = n; p[k] == '\r' || p[k] == '\n'; k++) ;
    *next = p + k;
    return n;
}
/* the line of t that is the same as l in its first n letters and ends there or, with bar, goes on with '|' */
static const char *log_find(const char *t, const char *l, int n, int bar)
{
    const char *nx; int k;
    for (; t && *t; t = nx) { k = log_line(t, &nx); if ((bar ? k > n && t[n] == '|' : k == n) && !rexl_strnicmp(t, l, n)) return t; }
    return NULL;
}
static int log_key(const char *l, int n)                      /* the length up to the first '|' */
{ int k; for (k = 0; k < n && l[k] != '|'; k++) ; return k; }
static int log_is(const char *l, const char *kind) { int n = lstrlenA(kind); return !rexl_strnicmp(l, kind, n) && l[n] == ' '; }
static void close_log(const char *path)
{
    static const char *const keep[] = { "FILE", "DIR", "LNK", "STDKEY", "FONTSUB" }; char *neu, f[MAX_PATH]; const char *p, *nx, *q, *q2; FILE *o; int n, i;
    if (g_log) fclose(g_log);
    g_log = NULL;
    if (!g_oldlog) return;
    neu = log_text(path); o = neu ? fopen(path, "wb") : NULL;
    if (o) {
        for (p = neu; *p; p = nx) {
            n = log_line(p, &nx); if (!n) continue;
            q = log_is(p, "ASSOC") || log_is(p, "INIEXT") ? log_find(g_oldlog, p, log_key(p, n), 1) : NULL;
            if (q) { i = log_line(q, &q2); fprintf(o, "%.*s\n", i, q); } else fprintf(o, "%.*s\n", n, p);
        }
        for (p = g_oldlog; *p; p = nx) {
            n = log_line(p, &nx); if (!n) continue;
            if (log_is(p, "ASSOC") || log_is(p, "INIEXT")) { if (!log_find(neu, p, log_key(p, n), 1)) fprintf(o, "%.*s\n", n, p); continue; }
            for (i = 0; i < 5 && !log_is(p, keep[i]); i++) ;
            if (i == 5 || log_find(neu, p, n, 0)) continue;
            if (i < 3) { int k = lstrlenA(keep[i]) + 1; if (n - k >= MAX_PATH) continue; rexl_strcpyn(f, p + k, n - k + 1); if (GetFileAttributesA(f) == 0xFFFFFFFFUL) continue; }
            fprintf(o, "%.*s\n", n, p);
        }
        fclose(o);
    }
    free(neu); free(g_oldlog); g_oldlog = NULL;
}

/* What is going on (rexprog.h).  g_work: the amount of the stage, g_done of it. */
static char g_what[64];                  /* the package's name */
static long g_work, g_done, g_npe;
static rex_tier_t g_tier;
static int  g_own;                       /* RetroExtender's own package (Prepare=1) */
static void stage(const char *line, long work)
{
    if (g_silent) return;
    g_work = work; g_done = 0;
    rexg_begin(REX_NAME " - Setup", line, g_what);
    rexg_file(""); rexg_pos(0, work);
}
static void stage_file(const char *file, long more)
{
    if (g_silent) return;
    rexg_file(rex_basename(file)); rexg_pos(g_done, g_work); g_done += more;
}
/* a child process is waited for with this program's window alive */
static void wait_child(HANDLE h, DWORD ms)
{
    DWORD t0 = GetTickCount(), r;
    for (;;) {
        DWORD el = GetTickCount() - t0;
        if (el >= ms) return;
        r = MsgWaitForMultipleObjects(1, &h, FALSE, ms - el, QS_ALLINPUT);
        if (r != WAIT_OBJECT_0 + 1) return;
        rexg_pump();
    }
}

static rex_tier_t tier_from_name(const char *n)
{
    if (!rex_stricmp(n,"WIN32S")) return REX_TIER_WIN32S;
    if (!rex_stricmp(n,"NT31"))   return REX_TIER_NT31;
    if (!rex_stricmp(n,"NT35"))   return REX_TIER_NT35;
    if (!rex_stricmp(n,"WIN9X"))  return REX_TIER_WIN9X;
    if (!rex_stricmp(n,"NT4"))    return REX_TIER_NT4;
    if (!rex_stricmp(n,"NT5"))    return REX_TIER_NT5;
    if (!rex_stricmp(n,"NT51"))   return REX_TIER_NT51;
    if (!rex_stricmp(n,"NT52X64"))return REX_TIER_NT52_X64;
    return REX_TIER_UNKNOWN;
}

/* Run a pack command with <dir> as the working directory and wait for it.
 * No cmd.exe is assumed (Windows 9x has only COMMAND.COM): an executable is
 * started directly from <dir>; a .BAT/.CMD goes through %COMSPEC%. */
static int run_in_dir(const char *dir, const char *apply)
{
    char cmd[MAX_PATH*3], prog[MAX_PATH], comspec[MAX_PATH], appexe[MAX_PATH];
    const char *args = apply, *appname = NULL;
    int n = 0, isbat;
    STARTUPINFOA si; PROCESS_INFORMATION pi;

    while (*args == ' ') args++;
    while (*args && *args != ' ' && n < MAX_PATH-1) prog[n++] = *args++;
    prog[n] = '\0';
    isbat = rex_ends_with(prog, ".BAT") || rex_ends_with(prog, ".CMD");
    if (isbat) {
        if (!GetEnvironmentVariableA("COMSPEC", comspec, sizeof comspec))
            rex_strlcpy(comspec, (GetVersion() & 0x80000000UL) ?
                        "COMMAND.COM" : "CMD.EXE", sizeof comspec);
        wsprintfA(cmd, "%s /c %s\\%s%s", comspec, dir, prog, args);
    } else {
        /* NT 3.1's CreateProcess does not strip quotes from the first token of
         * lpCommandLine, so a quoted exe path is passed explicitly as
         * lpApplicationName (unquoted) while lpCommandLine still carries a
         * quoted argv[0]. */
        rex_path_join(dir, prog, appexe, MAX_PATH);
        appname = appexe;
        wsprintfA(cmd, "\"%s\"%s", appexe, args);
    }
    ZeroMemory(&si, sizeof si); si.cb = sizeof si;
    if (!CreateProcessA(appname, cmd, NULL, NULL, FALSE, 0, NULL, dir, &si, &pi))
        return 0;
    wait_child(pi.hProcess, 10UL * 60UL * 1000UL);            /* <= 10 min */
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    return 1;
}

/* Apply runtime packs listed in <instdir>\PACKS.INI whose tier matches the
 * host: run each pack's Apply command from <instdir>\<id>\ and wait. */

/* "MS Shell Dlg" and "MS Shell Dlg 2" are not fonts but names the system
 * maps through HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\
 * FontSubstitutes (to MS Sans Serif and Tahoma on Windows 2000 / XP).
 * Programs resolve them from that key themselves - Firefox asks for
 * "MS Shell Dlg 2" for every button and field - and NT 3.x / 4.0 and
 * Windows 9x have no such entry (9x not even the key), so the text came out
 * in the program's fallback face.  A package that names a user-interface
 * font (Env=REX_UIFONT=<face>) gets the two names mapped to it where they
 * are missing; UNINST.LOG notes each value written ("FONTSUB name|face") and
 * REXUNINS removes it again if it is still the one written here. */
static void fontsub_ui(const char *env)
{
    static const char *const names[] = { "MS Shell Dlg", "MS Shell Dlg 2" };
    const char *p = env; char face[LF_FACESIZE]; HKEY k; DWORD disp; int i, n = 0;
    face[0] = 0;
    while (p && *p) {
        if (!strncmp(p, "REX_UIFONT=", 11)) {
            p += 11;
            while (*p && *p != ';' && n < LF_FACESIZE - 1) face[n++] = *p++;
            face[n] = 0;
            break;
        }
        while (*p && *p != ';') p++;
        if (*p) p++;
    }
    if (!face[0]) return;
    if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\FontSubstitutes", 0, NULL, 0,
                        KEY_READ | KEY_WRITE, NULL, &k, &disp) != ERROR_SUCCESS) return;
    for (i = 0; i < 2; i++) {
        char cur[LF_FACESIZE * 2]; DWORD cb = sizeof cur, t = 0;
        if (RegQueryValueExA(k, names[i], NULL, &t, (BYTE *)cur, &cb) == ERROR_SUCCESS) continue;      /* the system has one */
        if (RegSetValueExA(k, names[i], 0, REG_SZ, (const BYTE *)face, lstrlenA(face) + 1) == ERROR_SUCCESS) {
            char rec[LF_FACESIZE * 2 + 8];
            wsprintfA(rec, "%s|%s", names[i], face);
            logline("FONTSUB", rec);
        }
    }
    RegCloseKey(k);
}

/* HKLM\SOFTWARE\Policies and HKCU\Software\Policies exist, empty, on every
 * Windows since 2000, and programs open them without expecting a failure
 * (Firefox reports "Enterprise Policies: Unable to access registry" for each
 * start otherwise).  Where one is missing it is created; UNINST.LOG notes it
 * ("STDKEY HKLM|path") and REXUNINS removes it again if it is still empty. */
static void std_keys(void)
{
    static const struct { HKEY root; const char *tag, *path; } keys[] = {
        { HKEY_LOCAL_MACHINE, "HKLM", "SOFTWARE\\Policies" },
        { HKEY_CURRENT_USER,  "HKCU", "Software\\Policies" },
    };
    int i;
    for (i = 0; i < 2; i++) {
        HKEY k; DWORD disp = 0; char rec[96];
        if (RegOpenKeyExA(keys[i].root, keys[i].path, 0, KEY_READ, &k) == ERROR_SUCCESS) { RegCloseKey(k); continue; }
        if (RegCreateKeyExA(keys[i].root, keys[i].path, 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, &k, &disp) != ERROR_SUCCESS) continue;
        RegCloseKey(k);
        if (disp == REG_CREATED_NEW_KEY) {
            wsprintfA(rec, "%s|%s", keys[i].tag, keys[i].path);
            logline("STDKEY", rec);
        }
    }
}

/* The time zones of today's Windows that this system has not in its registry
 * (NT 3.1 has none at all): Java, .NET, Go and Qt read them there.  With
 * RetroExtender itself only; REXUNINS takes them out again with it.  Without the
 * rights for it REXCORE tries again when a program asks (src/shim/shimapi214.c). */
static void time_zones(const char *instdir)
{
    char p[MAX_PATH]; HMODULE m; int (WINAPI *f)(int);
    rex_path_join(instdir, "REXLDR.EXE", p, MAX_PATH);
    if (GetFileAttributesA(p) == 0xFFFFFFFFUL) return;
    rex_path_join(instdir, "REXSHIM.DLL", p, MAX_PATH);
    m = LoadLibraryA(p); if (!m) return;
    f = (int (WINAPI *)(int))GetProcAddress(m, "RexTimeZones");
    if (f) f(1);
    FreeLibrary(m);
}

static void apply_packs(const char *instdir, rex_tier_t tier)
{
    char path[MAX_PATH], ids[1024];
    rex_ini *ini;
    const char *idlist;
    char *p;

    rex_path_join(instdir, "PACKS.INI", path, MAX_PATH);
    ini = rex_ini_load(path);
    if (!ini) return;
    idlist = rex_ini_get(ini, "packs", "Ids", "");
    rex_strlcpy(ids, idlist, sizeof ids);

    for (p = ids; *p; ) {
        char id[64]; int i = 0;
        char sect[80]; const char *apply, *minn, *maxn; rex_tier_t mint, maxt;
        char dir[MAX_PATH];
        while (*p==' '||*p==','||*p=='\t') p++;
        if (!*p) break;
        while (*p && *p!=' ' && *p!=',' && *p!='\t' && i < 63) id[i++] = *p++;
        id[i] = '\0';

        wsprintfA(sect, "pack:%s", id);
        apply = rex_ini_get(ini, sect, "Apply", NULL);
        if (!apply) continue;
        minn = rex_ini_get(ini, sect, "MinTier", "NT4");
        maxn = rex_ini_get(ini, sect, "MaxTier", "NT52X64");
        mint = tier_from_name(minn);
        maxt = tier_from_name(maxn);
        if (tier < mint || (maxt != REX_TIER_UNKNOWN && tier > maxt)) continue;

        if (rex_ini_get_bool(ini, sect, "Optional", 0)) {
            char q[400];
            if (g_silent) continue;
            rexg_end();
            wsprintfA(q, "Install the optional component\n\n    %s\n\n%s",
                      rex_ini_get(ini, sect, "Name", id),
                      rex_ini_get(ini, sect, "Ask", "Recommended for this computer."));
            if (MessageBoxA(wiz.w, q, REX_NAME " - Setup",
                            MB_YESNO | MB_ICONQUESTION) != IDYES) continue;
        }
        {   /* Version= (and Present=<key under HKEY_LOCAL_MACHINE>): a pack that
             * an earlier Setup applied in this version, and whose key is
             * still there, is not applied again - no second "restart
             * Windows" for a driver that is already running */
            const char *ver = rex_ini_get(ini, sect, "Version", ""), *pres = rex_ini_get(ini, sect, "Present", "");
            char have[64]; DWORD cb = sizeof have, ty = 0; HKEY k; int same = 0;
            have[0] = 0;
            if (*ver && RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender\\Packs", 0, KEY_READ, &k) == ERROR_SUCCESS) {
                if (RegQueryValueExA(k, id, NULL, &ty, (BYTE *)have, &cb) == ERROR_SUCCESS && ty == REG_SZ) same = !lstrcmpiA(have, ver);
                RegCloseKey(k);
            }
            if (same && *pres) {
                if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, pres, 0, KEY_READ, &k) == ERROR_SUCCESS) RegCloseKey(k); else same = 0;
            }
            if (same) { logline("PACKKEPT", id); continue; }
            rex_path_join(instdir, id, dir, MAX_PATH);
            stage("Installing a component of the package.", 0);
            if (!g_silent) rexg_file(rex_ini_get(ini, sect, "Name", id));
            if (run_in_dir(dir, apply)) {
                DWORD disp;
                logline("PACK", id);
                /* a driver Windows can start now needs no restart (rexsimd.h); one that
                 * was running already is the old one: the new one comes with the restart */
                if (rex_ini_get_bool(ini, sect, "Reboot", 0) && (lstrcmpiA(id, "winsimd") || rex_simd_start() != 1)) g_reboot = 1;
                if (*ver && RegCreateKeyExA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender\\Packs", 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, &k, &disp) == ERROR_SUCCESS) {
                    RegSetValueExA(k, id, 0, REG_SZ, (const BYTE *)ver, (DWORD)lstrlenA(ver) + 1);
                    RegCloseKey(k);
                }
            }
        }
    }
    rex_ini_free(ini);
}

static void msg(const char *s){ rexg_end(); if(!g_silent) MessageBoxA(wiz.w,s,REX_NAME" - Setup",MB_OK|MB_ICONINFORMATION); }
static void err(const char *s){ rexg_end(); if(!g_silent) MessageBoxA(wiz.w,s,REX_NAME" - Setup",MB_OK|MB_ICONERROR); }
static int has_flag(const char *s, const char *flag)
{ int n=lstrlenA(flag); for(;*s;s++) if(rexl_strnicmp(s,flag,n)==0) return 1; return 0; }

/* recursive-free flat copy of every file in srcdir into dstdir.  inplace:
 * the package is being installed where it lies (srcdir is dstdir) - every
 * file is only logged for the uninstaller.  CopyFileA of a file onto itself
 * is no no-op: Windows 95 ran it for all 1,277 files of the Electron package,
 * read the whole 250 MB electron.exe doing so, and stalled for good on
 * UNINST.LOG, which Setup itself holds open (gdb on KERNEL32!CopyFileA). */
static int is_image(const char *n) { return rex_ends_with(n, ".EXE") || rex_ends_with(n, ".DLL"); }
/* how much there is to copy (KB), and how many programs and DLLs to prepare */
static void count_tree(const char *dir)
{
    char pat[MAX_PATH], s[MAX_PATH]; WIN32_FIND_DATAA fd; HANDLE h;
    rex_path_join(dir, "*", pat, MAX_PATH);
    h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (fd.cFileName[0] == '.') continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { rex_path_join(dir, fd.cFileName, s, MAX_PATH); count_tree(s); }
        else { g_work += (long)(fd.nFileSizeLow >> 10) + 4; if (is_image(fd.cFileName)) g_npe++; }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}
/* One file.  It does not stay read-only when it comes from a CD (measured on
 * Windows 95: REXSHIM.DLL could not be replaced by its bound form then, an
 * update of RetroExtender could not write over it).  A file that cannot be
 * written because a program has it open is named, not left as it was. */
static int g_cancel;
/* The drive became full while files were prepared or the runtime was put beside them: such a program would say "a DLL could not be
 * found" later, so Setup does not call that installed.  How many files, and the first of them. */
static int g_lack; static char g_lackf[MAX_PATH];
static void lacks(const char *f) { if (!g_lack++) rex_strlcpy(g_lackf, f, MAX_PATH); logline("NOROOM", f); }
static int disk_full(DWORD e) { return e == ERROR_DISK_FULL || e == ERROR_HANDLE_DISK_FULL; }
static int room_for(const char *f, DWORD bytes)
{
    char r[4]; DWORD a, b, c, d;
    if (f[1] != ':') return 1;
    r[0] = f[0]; r[1] = ':'; r[2] = '\\'; r[3] = 0;
    return !GetDiskFreeSpaceA(r, &a, &b, &c, &d) || (double)a * b * c > (double)bytes + 262144.0;
}
static void copy_file(const char *s, const char *d)
{
    DWORD a, e; char q[2 * MAX_PATH + 200];
    for (;;) {
        a = GetFileAttributesA(d);
        if (a != 0xFFFFFFFFUL && (a & FILE_ATTRIBUTE_READONLY)) SetFileAttributesA(d, FILE_ATTRIBUTE_NORMAL);
        if (CopyFileA(s, d, FALSE)) break;
        e = GetLastError();
        logline("COPYFAIL", d);
        if (disk_full(e)) DeleteFileA(d);                             /* (half a file) */
        if (g_silent) { if (disk_full(e)) { lacks(d); g_cancel = 1; } return; }
        wsprintfA(q, e == ERROR_SHARING_VIOLATION || e == ERROR_LOCK_VIOLATION || e == ERROR_ACCESS_DENIED || e == ERROR_USER_MAPPED_FILE ?
                     "%s\nis in use and cannot be replaced.\n\nClose the programs that run with RetroExtender, then choose Retry." :
                     disk_full(e) ? "%s\ncould not be written: the drive is full.\n\nMake room there, then choose Retry." :
                     "%s\ncould not be written (error %lu).", d, (unsigned long)e);
        rexg_end();
        if (MessageBoxA(wiz.w, q, REX_NAME " - Setup", MB_RETRYCANCEL | MB_ICONEXCLAMATION) != IDRETRY) { g_cancel = 1; return; }
        rexg_again();
    }
    a = GetFileAttributesA(d);
    if (a != 0xFFFFFFFFUL && (a & FILE_ATTRIBUTE_READONLY)) {
        a &= ~FILE_ATTRIBUTE_READONLY;
        SetFileAttributesA(d, a ? a : FILE_ATTRIBUTE_NORMAL);
    }
}
/* x64 programs on Windows 95, 98 and ME: the interpreter only.  The driver of Windows NT stays away, the host for x64 drivers, and OpenGL
 * (46 MB, which the interpreter would draw with for minutes) */
static int not_9x(const char *dir, const char *name)
{
    static const char *const no[] = { "REX64.SYS", "REX64DRV.EXE", "OPENGL32.DLL", "REXGAL3.DLL", "REXGLA.DLL" }; int i; const char *d = rex_basename(dir);
    if (rex_stricmp(d, "REX64") && rex_stricmp(d, "SYSTEM64")) return 0;
    for (i = 0; i < 5; i++) if (!rex_stricmp(name, no[i])) return 1;
    return 0;
}
static void copy_tree2(const char *srcdir, const char *dstdir, int inplace)
{
    char pat[MAX_PATH], s[MAX_PATH], d[MAX_PATH];
    WIN32_FIND_DATAA fd; HANDLE h;
    rex_path_join(srcdir, "*", pat, MAX_PATH);
    h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (fd.cFileName[0] == '.') continue;
        if (g_cancel) break;
        if (rex_stricmp(fd.cFileName, "PAYLOAD.RXA") == 0) continue;   /* unpacked separately */
        if (!inplace && g_tier != REX_TIER_NT31 && rex_stricmp(fd.cFileName, "FATWIN") == 0) continue;   /* (Windows NT 3.1's only) */
        if (!inplace && g_tier == REX_TIER_WIN9X && not_9x(srcdir, fd.cFileName)) continue;
        rex_path_join(srcdir, fd.cFileName, s, MAX_PATH);
        rex_path_join(dstdir, fd.cFileName, d, MAX_PATH);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (!inplace) CreateDirectoryA(d, NULL);
            logline("DIR", d);          /* reversed log removes it after files */
            copy_tree2(s, d, inplace);
        } else {
            if (inplace && rex_stricmp(fd.cFileName, UNINST_LOG) == 0) continue;
            stage_file(s, (long)(fd.nFileSizeLow >> 10) + 4);
            if (!inplace) copy_file(s, d);
            logline("FILE", d);
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

#include "rexpages.h"

/* ---- long file names --------------------------------------------------
 * NT 3.1's FAT has no long names (VFAT arrived with NT 3.5 and Windows 95);
 * its NTFS and HPFS do.  A package whose program needs long names declares
 * LongNames=1, and its payload travels as PAYLOAD.RXA (one 8.3-named file),
 * so it can be shipped on any medium (FAT, ISO 9660) and is unpacked here
 * with its real names. */
static DWORD vol_maxname(const char *path)
{
    char root[4]; DWORD maxc = 0, fl = 0;
    if (!path[0] || path[1] != ':') return 0;
    root[0] = path[0]; root[1] = ':'; root[2] = '\\'; root[3] = 0;
    if (!GetVolumeInformationA(root, NULL, 0, NULL, &maxc, &fl, NULL, 0)) return 0;
    return maxc;
}

/* first fixed drive whose file system keeps long names, or 0 */
static char longname_drive(void)
{
    char r[4] = "C:\\";
    for (r[0] = 'C'; r[0] <= 'Z'; r[0]++)
        if (GetDriveTypeA(r) == DRIVE_FIXED && vol_maxname(r) >= 255) return r[0];
    return 0;
}

/* ---- FATWIN --------------------------------------------------------------
 * FATWIN (formerly FATNT; Retro Driver Consortium, GNU GPL v2) is a FAT12/16/32
 * file system driver with long (VFAT) names.  Windows NT 3.1's own Fastfat.sys
 * keeps 8.3 names only, so on that system, and on no other, Setup asks once
 * whether the driver shall be installed when neither FATWIN nor FATNT is there.
 * The package carries it in FATWIN\ (mkpkg.py --fatwin).  FATINST.EXE keeps
 * Fastfat.sys as Fastfat.sav and puts FATWIN in its place - NT 3.1's loader
 * takes the boot volume's file system by that name - so the name of a file
 * says nothing: the driver is known by the names inside it (its device
 * \FatWin or \FatNt, its export "fatwin.sys" or "fatnt.sys").  An installed
 * FATNT stays as it is: it has long names too, and FATINST would replace it. */
enum { FW_HAVE = 1, FW_NEW, FW_NO, FW_FAIL, FW_NONE };

static int has_bytes(const unsigned char *b, DWORD n, const char *t, int wide)
{
    DWORD i, k, L = (DWORD)lstrlenA(t), w = wide ? 2 : 1;
    if (n < L * w) return 0;
    for (i = 0; i <= n - L * w; i++) {
        for (k = 0; k < L; k++)
            if ((b[i + k * w] | 0x20) != ((unsigned char)t[k] | 0x20) || (wide && b[i + k * w + 1])) break;
        if (k == L) return 1;
    }
    return 0;
}
/* the driver file <system>\drivers\<name>: is it FATNT or FATWIN? */
static int fat_ours(const char *name)
{
    char sys[MAX_PATH], path[MAX_PATH]; unsigned char *b; DWORD n, got = 0; HANDLE h; int r = 0;
    GetSystemDirectoryA(sys, MAX_PATH);
    if (lstrlenA(sys) + lstrlenA(name) + 12 >= MAX_PATH) return 0;
    wsprintfA(path, "%s\\drivers\\%s", sys, name);
    h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    n = GetFileSize(h, NULL);
    if (n >= 1024 && n < 0x400000UL && (b = (unsigned char *)malloc(n)) != NULL) {
        if (ReadFile(h, b, n, &got, NULL) && got == n)
            r = has_bytes(b, n, "fatwin.sys", 0) || has_bytes(b, n, "fatnt.sys", 0) ||
                has_bytes(b, n, "\\FatWin", 1) || has_bytes(b, n, "\\FatNt", 1);
        free(b);
    }
    CloseHandle(h);
    return r;
}
/* a service of its own (FATINST /DISABLE): there and not switched off */
static int fat_service(const char *name)
{
    char k[96]; HKEY h; DWORD start = 4, t, cb = sizeof start; int r = 0;
    wsprintfA(k, "SYSTEM\\CurrentControlSet\\Services\\%s", name);
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, k, 0, KEY_QUERY_VALUE, &h) != ERROR_SUCCESS) return 0;
    if (RegQueryValueExA(h, "Start", NULL, &t, (BYTE *)&start, &cb) == ERROR_SUCCESS && start < 4) r = 1;
    RegCloseKey(h);
    return r;
}
static int fatwin_there(void)
{
    return fat_ours("fastfat.sys") || (fat_service("fatwin") && fat_ours("fatwin.sys")) ||
           (fat_service("fatnt") && fat_ours("fatnt.sys"));
}
/* a hard disk volume with FAT: only there the driver changes anything */
static int fat_drive(void)
{
    char r[4] = "C:\\", fs[32];
    for (r[0] = 'C'; r[0] <= 'Z'; r[0]++) {
        fs[0] = 0;
        if (GetDriveTypeA(r) == DRIVE_FIXED && GetVolumeInformationA(r, NULL, 0, NULL, NULL, NULL, fs, sizeof fs) &&
            rexl_strnicmp(fs, "FAT", 3) == 0) return 1;
    }
    return 0;
}
/* SETUP.RUN in RetroExtender's folder: its files are being copied.  When Setup is cut off - the power, a restart - it stays,
 * and REXLDR knows that what it prepared in between has to be prepared again (unfinished(), rexldr.c) */
/* The folder a package was put in before.  Where there is no list of installed programs (Program Manager) nothing else says it, and
 * Setup proposed drive C: for a new version of what lies on D:.  Packages of before this note: RetroExtender's own loader is noted
 * for the programs, and the usual folder is looked for on every hard disk. */
#define FOLDERS "Software\\RetroExtender\\Folders"             /* (REXUNINS takes the note away) */
static int put_there(const char *d) { char f[MAX_PATH]; rex_path_join(d, UNINST_LOG, f, MAX_PATH); return GetFileAttributesA(f) != 0xFFFFFFFFUL; }
static void was_put(const char *id, char *d)
{
    HKEY k; DWORD cb = MAX_PATH, ty = 0; int i; UINT em;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, FOLDERS, 0, KEY_READ, &k) == ERROR_SUCCESS) {
        if (RegQueryValueExA(k, id, NULL, &ty, (BYTE *)d, &cb) != ERROR_SUCCESS || ty != REG_SZ) d[0] = 0;
        RegCloseKey(k); if (d[0] && put_there(d)) return;
    }
    d[0] = 0; cb = MAX_PATH;
    if (!lstrcmpiA(id, "REX") && RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender", 0, KEY_READ, &k) == ERROR_SUCCESS) {
        if (RegQueryValueExA(k, "Loader", NULL, &ty, (BYTE *)d, &cb) != ERROR_SUCCESS || ty != REG_SZ) d[0] = 0;
        RegCloseKey(k); for (i = lstrlenA(d); i > 0 && d[i] != '\\'; i--) ; d[i] = 0;
        if (d[0] && put_there(d)) return;
    }
    em = SetErrorMode(SEM_FAILCRITICALERRORS);
    for (i = 'C'; i <= 'Z'; i++) {
        char r[4]; wsprintfA(r, "%c:\\", i); if (GetDriveTypeA(r) != DRIVE_FIXED) continue;
        wsprintfA(d, "%sREXAPPS\\%s", r, id); if (put_there(d)) { SetErrorMode(em); return; }
    }
    SetErrorMode(em); d[0] = 0;
}
/* The proposed folder's drive is too small and another hard disk is not: that one is proposed */
static unsigned long free_kb(const char *r) { DWORD a, b, c, d; return GetDiskFreeSpaceA(r, &a, &b, &c, &d) ? (unsigned long)((double)a * b * c / 1024.0 > 4e9 ? 4e9 : (double)a * b * c / 1024.0) : 0; }
static void room_elsewhere(char *d, unsigned long need, int longnames)
{
    char r[4]; int i; UINT em;
    r[0] = d[0]; r[1] = ':'; r[2] = '\\'; r[3] = 0;
    if (d[1] != ':' || free_kb(r) >= need) return;
    em = SetErrorMode(SEM_FAILCRITICALERRORS);
    for (i = 'C'; i <= 'Z'; i++) {
        r[0] = (char)i; if (GetDriveTypeA(r) != DRIVE_FIXED || free_kb(r) < need || (longnames && vol_maxname(r) < 255)) continue;
        d[0] = (char)i; break;
    }
    SetErrorMode(em);
}
/* An uninstaller leaves what was in use to the next start of Windows.  Installed again before that start, the new files had gone
 * with it: such notes about this folder, and about the drivers Setup and REXLDR put into Windows' folder, are taken away. */
static int pend_ours(const WCHAR *w, const char *dir)
{
    char a[MAX_PATH * 2]; const char *p; int l = lstrlenA(dir);
    if (!WideCharToMultiByte(CP_ACP, 0, w, -1, a, sizeof a, NULL, NULL)) return 0;
    for (p = a; *p && p[1] != ':'; p++) ;                             /* (\DosDevices\C:\.. on NT 3.x, \??\C:\.. later) */
    if (*p && !rexl_strnicmp(p, dir, l) && (!p[l] || p[l] == '\\')) return 1;
    for (p = a + lstrlenA(a); p > a && p[-1] != '\\'; p--) ;
    return !lstrcmpiA(p, "REXK.SYS") || !lstrcmpiA(p, "WINSIMD.SYS");
}
static void keep_pending(const char *instdir)
{
    static const WCHAR val[] = { 'P','e','n','d','i','n','g','F','i','l','e','R','e','n','a','m','e','O','p','e','r','a','t','i','o','n','s',0 };
    HKEY k; DWORD ty = 0, cb = 0; WCHAR *b, *o; DWORD n, i, j, c, at = 0; int cut = 0; char full[MAX_PATH], *fp;
    if ((GetVersion() & 0x80000000UL) || !GetFullPathNameA(instdir, MAX_PATH, full, &fp)) return;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Control\\Session Manager", 0, KEY_READ | KEY_WRITE, &k) != ERROR_SUCCESS) return;
    if (RegQueryValueExW(k, val, NULL, &ty, NULL, &cb) == ERROR_SUCCESS && ty == REG_MULTI_SZ && cb > 4 && (b = (WCHAR *)malloc(cb * 2 + 8)) != NULL) {
        o = b + cb / 2 + 2; memset(b, 0, cb * 2 + 8);
        if (RegQueryValueExW(k, val, NULL, &ty, (BYTE *)b, &cb) == ERROR_SUCCESS) {
            n = cb / 2;
            for (i = 0; i < n && b[i]; i = c) {                          /* pairs: the file, and its new name or nothing */
                for (j = i; j < n && b[j]; j++) ;
                for (c = j + 1; c < n && b[c]; c++) ;
                c++;
                if (!b[j + 1] && pend_ours(b + i, full)) { cut = 1; continue; }
                if (c > n) c = n;
                memcpy(o + at, b + i, (c - i) * 2); at += c - i;
            }
            if (cut) { if (at) { o[at++] = 0; RegSetValueExW(k, val, 0, REG_MULTI_SZ, (BYTE *)o, at * 2); } else RegDeleteValueW(k, val); }
        }
        free(b);
    }
    RegCloseKey(k);
}
static void setup_mark(const char *instdir, int on)
{
    char p[MAX_PATH]; HANDLE h; DWORD n;
    rex_path_join(instdir, "SETUP.RUN", p, MAX_PATH);
    if (!on) { SetFileAttributesA(p, FILE_ATTRIBUTE_NORMAL); DeleteFileA(p); return; }
    h = CreateFileA(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    WriteFile(h, "RetroExtender's Setup did not come to its end. Please start it again.\r\n", 71, &n, NULL); FlushFileBuffers(h); CloseHandle(h);
}
/* when a driver file was built (its header says so); 0: cannot be told */
static DWORD built_at(const char *f)
{
    BYTE b[1024]; DWORD n = 0, pe, r = 0; HANDLE h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    if (ReadFile(h, b, sizeof b, &n, NULL) && n > 0x40 && b[0] == 'M' && b[1] == 'Z' && (pe = *(DWORD *)(b + 0x3C)) + 12 <= n && *(DWORD *)(b + pe) == IMAGE_NT_SIGNATURE) r = *(DWORD *)(b + pe + 8);
    CloseHandle(h); return r;
}
/* an older FATWIN in the place of Fastfat.sys gets the one of this package: before 29 December 2026 it did not notice another floppy disk */
static int fatwin_old(const char *newer)
{
    char f[MAX_PATH]; DWORD a, b;
    if (!fat_ours("fastfat.sys")) return 0;
    GetSystemDirectoryA(f, MAX_PATH - 40); lstrcatA(f, "\\drivers\\fastfat.sys");
    a = built_at(f); b = built_at(newer);
    return a && b && a < b;
}
static int fatwin_step(const char *srcdir, const char *name, int consent)
{
    char dir[MAX_PATH], exe[MAX_PATH], sys[MAX_PATH], cmd[MAX_PATH + 8], q[1400];
    STARTUPINFOA si; PROCESS_INFORMATION pi; DWORD rc = 1;
    rex_path_join(srcdir, "FATWIN\\FATWIN.SYS", sys, MAX_PATH);
    if (fatwin_there()) { if (!fatwin_old(sys)) return FW_HAVE; consent = 1; }
    if (!fat_drive()) return FW_NONE;
    rex_path_join(srcdir, "FATWIN", dir, MAX_PATH);
    rex_path_join(dir, "FATINST.EXE", exe, MAX_PATH);
    rex_path_join(dir, "FATWIN.SYS", sys, MAX_PATH);
    if (GetFileAttributesA(exe) == 0xFFFFFFFF || GetFileAttributesA(sys) == 0xFFFFFFFF) return FW_NONE;
    if (!consent) {
        if (g_silent) return FW_NO;                 /* unattended: only with /FATWIN */
        wsprintfA(q, "Windows NT 3.1 keeps only short file names (8.3) on FAT drives. Many programs need long ones.\n\n"
                  "Setup can install FATWIN, a FAT file system driver with long file names "
                  "(Retro Driver Consortium, GNU GPL v2). It takes the place of Fastfat.sys; the original "
                  "is kept as Fastfat.sav, and FATWIN\\FATINST.EXE /U in the folder of %s puts it back.\n\n"
                  "FATWIN works after the next restart of Windows.\n\nInstall FATWIN now?", name);
        if (MessageBoxA(wiz.w, q, REX_NAME " - Setup", MB_YESNO | MB_ICONQUESTION) != IDYES) {
            wsprintfA(q, "Setup goes on without FATWIN.\n\n"
                      "On FAT drives of this computer these will not work:\n\n"
                      "-  RetroExtender packages that need long file names: Firefox, MyPal, Electron programs, "
                      "Visual Studio Code, Python, MultiMC, Notepad++, WinRAR, Winamp, IrfanView, UltraISO and others. "
                      "Their Setup will not install them there.\n"
                      "-  Programs that are not started with RetroExtender and look for their files by long names.\n\n"
                      "Programs started with RetroExtender keep their long names in lists of their own; "
                      "File Manager and the command prompt show the short names.\n\n"
                      "Run this Setup again to install FATWIN later.");
            msg(q);
            return FW_NO;
        }
    }
    ZeroMemory(&si, sizeof si); si.cb = sizeof si;
    si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE;       /* (a console program; its exit code is what counts) */
    wsprintfA(cmd, "\"%s\"", exe);
    if (!CreateProcessA(exe, cmd, NULL, NULL, FALSE, 0, NULL, dir, &si, &pi)) rc = GetLastError();
    else {
        if (WaitForSingleObject(pi.hProcess, 120000UL) != WAIT_OBJECT_0 || !GetExitCodeProcess(pi.hProcess, &rc)) rc = 1460;
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    }
    if (rc == 0 && !fatwin_there()) rc = 2;         /* (the driver is really in its place) */
    if (rc != 0) {
        wsprintfA(q, "FATWIN could not be installed (error %lu). Only an administrator can install it.\n\n"
                  "Setup goes on without it: FAT drives keep only short file names.", (unsigned long)rc);
        err(q);
        return FW_FAIL;
    }
    return FW_NEW;
}

static int rd_all(HANDLE h, void *b, DWORD n)
{
    DWORD got = 0;
    return ReadFile(h, b, n, &got, NULL) && got == n;
}

/* PAYLOAD.RXA (tools/mkrxa.py):  "REXARC1\n", u32 count, then per entry
 * u16 kind (0 file, 1 directory), u16 name length, name (relative, '\\'),
 * and for files u32 size + the bytes.  Returns files written, -1 on error. */
static int extract_rxa(const char *rxa, const char *dstdir)
{
    static char buf[65536];
    char magic[8], rel[MAX_PATH], d[MAX_PATH];
    DWORD count, i, size;
    unsigned short kind, nl;
    int files = 0;
    HANDLE h = CreateFileA(rxa, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                           FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (h == INVALID_HANDLE_VALUE) return -1;
    if (!rd_all(h, magic, 8) || memcmp(magic, "REXARC1\n", 8) || !rd_all(h, &count, 4))
        goto bad;
    for (i = 0; i < count; i++) {
        if (!rd_all(h, &kind, 2) || !rd_all(h, &nl, 2) || nl >= MAX_PATH || !rd_all(h, rel, nl))
            goto bad;
        rel[nl] = 0;
        rex_path_join(dstdir, rel, d, MAX_PATH);
        if (kind == 1) {
            CreateDirectoryA(d, NULL);
            logline("DIR", d);
            continue;
        }
        if (!rd_all(h, &size, 4)) goto bad;
        stage_file(d, (long)(size >> 10));
        {
            HANDLE o = CreateFileA(d, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                                   FILE_ATTRIBUTE_NORMAL, NULL);
            if (o == INVALID_HANDLE_VALUE) { logline("RXAFAIL", d); goto bad; }
            while (size) {
                DWORD n = size > sizeof buf ? sizeof buf : size, w = 0;
                if (!rd_all(h, buf, n) || !WriteFile(o, buf, n, &w, NULL) || w != n) {
                    CloseHandle(o); goto bad;
                }
                size -= n;
                if (!g_silent) rexg_step(0);
            }
            CloseHandle(o);
            logline("FILE", d);
            files++;
        }
    }
    CloseHandle(h);
    return files;
bad:
    CloseHandle(h);
    return -1;
}

/* ---- app-local runtime DLLs (ROSRT\) -------------------------------------
 * A package may carry DLLs for systems that lack them or ship versions too
 * old for the program - e.g. ReactOS's comctl32 6 / gdiplus / msimg32 /
 * usp10 / shlwapi / msvcrt (LGPL, from the Wine project) for NT 3.x and
 * Windows 95.  ROSRT\ROSRT.INI [copy] lists each DLL with an export: the DLL
 * is put next to the program when the host has no such DLL, or one without
 * that export (an empty value: only when the DLL is missing).  The copies
 * are patched with everything else; the system's own files are untouched.
 *
 * When the host has a DLL of that name (too old for the program) and it is
 * a "known DLL", a copy under the same name would never be loaded: the NT
 * session manager maps the KnownDLLs list and every DLL those import
 * statically (NT 4.0: OLECNV32 -> MSVCRT, SHELL32 -> COMCTL32), and the
 * loader takes such a name from there without looking in the program's
 * folder.  The copy therefore gets an alias name (MSVCRT.DLL -> RXMSVCRT.DLL)
 * and the program's imports of the original name are repointed at it. */
#define REX_ALIAS_MAX 16
static char g_alias[REX_ALIAS_MAX][2][16];
static int  g_nalias = 0;

static const char *alias_of(const char *dll)
{
    int i;
    for (i = 0; i < g_nalias; i++)
        if (rex_stricmp(g_alias[i][0], dll) == 0) return g_alias[i][1];
    return NULL;
}

/* "MSVCRT.DLL" -> "RXMSVCRT.DLL": RX + the first six characters of the name */
static void alias_name(const char *dll, char *out)
{
    int n = 0;
    out[0] = 'R'; out[1] = 'X';
    while (dll[n] && dll[n] != '.' && n < 6) { out[2 + n] = dll[n]; n++; }
    lstrcpyA(out + 2 + n, ".DLL");
}

/* Is the system's DLL of this name a known DLL (taken from the system no
 * matter what is in the program's folder)?  NT: the session manager's
 * \KnownDlls object directory holds a section for each one, including the
 * static imports of the listed DLLs, so it is asked directly.  Windows 9x:
 * the KnownDLLs registry list. */
typedef struct { USHORT Length, MaximumLength; PWSTR Buffer; } RX_USTR;
typedef struct { ULONG Length; HANDLE Root; RX_USTR *Name; ULONG Attr; PVOID Sd, Sqos; } RX_OA;
typedef LONG (WINAPI *RX_NTOPENSECTION)(HANDLE *, ULONG, RX_OA *);
typedef LONG (WINAPI *RX_NTCLOSE)(HANDLE);

static int is_known_dll(const char *dll)
{
    if (!(GetVersion() & 0x80000000)) {
        HMODULE nt = GetModuleHandleA("ntdll.dll");
        RX_NTOPENSECTION op = nt ? (RX_NTOPENSECTION)GetProcAddress(nt, "NtOpenSection") : NULL;
        RX_NTCLOSE cl = nt ? (RX_NTCLOSE)GetProcAddress(nt, "NtClose") : NULL;
        WCHAR w[64]; RX_USTR u; RX_OA oa; HANDLE h = NULL; LONG st; int n = 0;
        const char *pre = "\\KnownDlls\\";
        if (!op || !cl) return 0;
        while (*pre) w[n++] = (WCHAR)(unsigned char)*pre++;
        while (*dll && n < 62) w[n++] = (WCHAR)(unsigned char)*dll++;
        w[n] = 0;
        u.Length = (USHORT)(n * 2); u.MaximumLength = (USHORT)(n * 2 + 2); u.Buffer = w;
        oa.Length = sizeof oa; oa.Root = NULL; oa.Name = &u;
        oa.Attr = 0x40;                            /* OBJ_CASE_INSENSITIVE */
        oa.Sd = NULL; oa.Sqos = NULL;
        st = op(&h, 0x0004 | 0x0008, &oa);         /* SECTION_MAP_READ | _EXECUTE */
        if (st >= 0) { cl(h); return 1; }
        return (ULONG)st == 0xC0000022UL;          /* exists, access denied   */
    } else {
        HKEY k; DWORD i = 0; int hit = 0;
        if (RegOpenKeyA(HKEY_LOCAL_MACHINE,
                "System\\CurrentControlSet\\Control\\SessionManager\\KnownDLLs", &k) != ERROR_SUCCESS)
            return 0;
        for (;; i++) {
            char nm[64], val[MAX_PATH]; DWORD cn = sizeof nm, cv = sizeof val, t;
            if (RegEnumValueA(k, i, nm, &cn, NULL, &t, (LPBYTE)val, &cv) != ERROR_SUCCESS) break;
            if (t == REG_SZ && rex_stricmp(val, dll) == 0) { hit = 1; break; }
        }
        RegCloseKey(k);
        return hit;
    }
}

static int own_bound(const char *name);
/* RetroExtender's own package: of its programs only REXDW.DLL and REXNET.DLL
 * use runtime DLLs - is K one of those, by itself or through another one?
 * (Measured: twenty others, 15 MB, were copied into its folder for nothing.) */
static int own_needs(const char *rdir, const char *instdir, const char *k)
{
    static char need[32][40]; static int n = -1; int i;
    if (n < 0) {
        static const char *const own[] = { "REXDW.DLL", "REXNET.DLL" }; int at; char f[MAX_PATH], *im, *q;
        n = 0;
        for (at = -2; at < n; at++) {
            rex_path_join(at < 0 ? instdir : rdir, at < 0 ? own[at + 2] : need[at], f, MAX_PATH);
            im = rexpe_import_dlls(f);
            for (q = im; q && *q; q += lstrlenA(q) + 1) {
                rex_path_join(rdir, q, f, MAX_PATH);
                if (GetFileAttributesA(f) == 0xFFFFFFFFUL || lstrlenA(q) >= 40) continue;
                for (i = 0; i < n && rex_stricmp(need[i], q); i++) ;
                if (i == n && n < 32) rex_strlcpy(need[n++], q, 40);
            }
            free(im);
        }
    }
    for (i = 0; i < n; i++) if (!rex_stricmp(need[i], k)) return 1;
    return 0;
}
static void apply_rosrt(const char *instdir)
{
    char dir[MAX_PATH], ini[MAX_PATH], src[MAX_PATH], dst[MAX_PATH], keys[2048], *k;
    rex_path_join(instdir, "ROSRT", dir, MAX_PATH);
    rex_path_join(dir, "ROSRT.INI", ini, MAX_PATH);
    if (GetFileAttributesA(ini) == 0xFFFFFFFF) return;
    if (!GetPrivateProfileStringA("copy", NULL, "", keys, sizeof keys, ini)) return;
    for (k = keys; *k; k += lstrlenA(k) + 1) {
        char need[128]; HMODULE m; int use;
        if (g_own && !own_needs(dir, instdir, k)) continue;
        GetPrivateProfileStringA("copy", k, "", need, sizeof need, ini);
        m = GetModuleHandleA(k);
        if (!m) m = LoadLibraryA(k);
        use = !m || (need[0] && !GetProcAddress(m, need));
        if (m && !GetModuleHandleA(k)) FreeLibrary(m);
        if (!use) continue;
        rex_path_join(dir, k, src, MAX_PATH);
        rex_path_join(instdir, k, dst, MAX_PATH);
        if (GetFileAttributesA(dst) != 0xFFFFFFFF) continue;     /* the program's own */
        if (!g_silent) rexg_file(k);
        if (m && is_known_dll(k) && g_nalias < REX_ALIAS_MAX && lstrlenA(k) < 16) {
            char al[16], line[64];
            alias_name(k, al);
            rex_path_join(instdir, al, dst, MAX_PATH);
            if (!CopyFileA(src, dst, FALSE)) { if (disk_full(GetLastError())) { DeleteFileA(dst); lacks(dst); } continue; }
            rex_strlcpy(g_alias[g_nalias][0], k, 16);
            rex_strlcpy(g_alias[g_nalias][1], al, 16); g_nalias++;
            wsprintfA(line, "%s as %s", k, al);
            logline("FILE", dst); logline("ROSRT", line);
            continue;
        }
        if (CopyFileA(src, dst, FALSE)) { logline("FILE", dst); logline("ROSRT", k); }
        else if (disk_full(GetLastError())) { DeleteFileA(dst); lacks(dst); }
    }
}

/* copy src to dst replacing every %INSTDIR% with dir */
static void expand_instdir(const char *src, const char *dir, char *dst, int cb)
{
    int n = 0;
    while (*src && n < cb - 1) {
        if (rexl_strnicmp(src, "%INSTDIR%", 9) == 0) {
            const char *d = dir;
            while (*d && n < cb - 1) dst[n++] = *d++;
            src += 9;
        } else dst[n++] = *src++;
    }
    dst[n] = 0;
}

/* Program Manager (NT 3.x) cannot read 32bpp icons: prefer <name>16.ICO */
static void icon_for_progman(const char *ico, char *out)
{
    int n = lstrlenA(ico);
    rex_strlcpy(out, ico, MAX_PATH);
    if (n > 4 && n < MAX_PATH - 3 && rexl_strnicmp(ico + n - 4, ".ICO", 4) == 0) {
        char alt[MAX_PATH];
        rex_strlcpy(alt, ico, MAX_PATH);
        alt[n - 4] = 0;
        lstrcatA(alt, "16.ICO");
        if (GetFileAttributesA(alt) != 0xFFFFFFFFUL) rex_strlcpy(out, alt, MAX_PATH);
    }
}

static void reg_sz(HKEY root, const char *sub, const char *name, const char *val)
{
    HKEY k;
    if (RegCreateKeyExA(root, sub, 0, NULL, 0, KEY_WRITE, NULL, &k, NULL) == ERROR_SUCCESS) {
        RegSetValueExA(k, name, 0, REG_SZ, (const BYTE *)val, lstrlenA(val) + 1);
        RegCloseKey(k);
    }
}

/* Associate=.swf .spl : HKCR\.ext -> RetroExtender.<AppId> with open command
 * and icon; on Program Manager hosts also WIN.INI [Extensions] for File
 * Manager.  The previous owner of each extension is logged so REXUNINS can
 * restore it. */
static void associate(const char *list, const char *appId, const char *name,
                      const char *appexe, const char *icon, rex_shell_t shell,
                      const char *assocargs)
{
    char exts[256], progid[96], sub[200], cmd[MAX_PATH + 16], prev[200], line[400];
    char *p = exts;
    rex_strlcpy(exts, list, sizeof exts);
    wsprintfA(progid, "RetroExtender.%s", appId);
    reg_sz(HKEY_CLASSES_ROOT, progid, NULL, name);
    wsprintfA(sub, "%s\\DefaultIcon", progid);
    wsprintfA(cmd, "%s,0", (icon && *icon) ? icon : appexe);
    reg_sz(HKEY_CLASSES_ROOT, sub, NULL, cmd);
    wsprintfA(sub, "%s\\shell\\open\\command", progid);
    wsprintfA(cmd, "\"%s\" %s", appexe, (assocargs && *assocargs) ? assocargs : "\"%1\"");
    reg_sz(HKEY_CLASSES_ROOT, sub, NULL, cmd);
    logline("PROGID", progid);
    for (;;) {
        char ext[32]; int i = 0; HKEY k; DWORD n = sizeof prev, t;
        while (*p == ' ' || *p == ',') p++;
        if (!*p) break;
        while (*p && *p != ' ' && *p != ',' && i < 30) ext[i++] = *p++;
        ext[i] = 0;
        if (ext[0] != '.') continue;
        prev[0] = 0;
        if (RegOpenKeyExA(HKEY_CLASSES_ROOT, ext, 0, KEY_READ, &k) == ERROR_SUCCESS) {
            if (RegQueryValueExA(k, NULL, NULL, &t, (LPBYTE)prev, &n) != ERROR_SUCCESS
                || t != REG_SZ) prev[0] = 0;
            RegCloseKey(k);
        }
        if (!rex_stricmp(prev, progid)) prev[0] = 0;     /* re-install       */
        reg_sz(HKEY_CLASSES_ROOT, ext, NULL, progid);
        wsprintfA(line, "%s|%s|%s", ext, progid, prev);
        logline("ASSOC", line);
        if (shell == REX_SHELL_PROGMAN) {      /* File Manager: [Extensions] */
            char v[MAX_PATH + 8];
            GetProfileStringA("Extensions", ext + 1, "", prev, sizeof prev);
            wsprintfA(v, "%s ^%s", appexe, ext);
            WriteProfileStringA("Extensions", ext + 1, v);
            wsprintfA(line, "%s|%s|%s", ext + 1, appexe, prev);
            logline("INIEXT", line);
        }
    }
}

/* ---- import patching on the host ---------------------------------------- */
static int g_autoredir = 1, g_uni = 0, g_npatched = 0, g_core = 0;
/* TlsPreload: DLLs with implicit TLS that the program LoadLibrary()s; they
 * become static imports of the TlsHosts EXEs (pre-Vista loaders set up TLS
 * only for modules present at process start) */
static char g_tlspre[512], g_tlshosts[512], g_instdir[MAX_PATH];

static int name_in_list(const char *name, const char *list);

static const char *base_name(const char *path)
{
    const char *b = path, *p;
    for (p = path; *p; p++) if (*p == '\\' || *p == '/' || *p == ':') b = p + 1;
    return b;
}
/* ---- app-local DLLs ------------------------------------------------------
 * A DLL in the install folder (the program's own, or one a runtime pack put
 * there - e.g. ReactOS's comctl32 on NT 3.x) is what the loader will bind
 * to, not the system's.  It cannot be loaded here before its own imports
 * are patched, so it is judged by its export table on disk. */
#define REX_LOCAL_MAX 48
static struct { char name[64]; char *ex; } g_loc[REX_LOCAL_MAX];
static int g_nloc = 0;

static const char *local_exports(const char *dll)
{
    char path[MAX_PATH]; int i;
    { const char *h = rex_set_host(dll); if (h && !rex_stricmp(h, "KERNEL32.DLL")) return NULL; if (h) dll = h; }   /* API sets (rexdlls.h) */
    { const char *al = alias_of(dll); if (al) dll = al; }   /* runtime copy under an alias */
    for (i = 0; i < g_nloc; i++)
        if (rex_stricmp(g_loc[i].name, dll) == 0) return g_loc[i].ex;
    rex_path_join(g_instdir, dll, path, MAX_PATH);
    if (GetFileAttributesA(path) == 0xFFFFFFFF) return NULL;
    if (g_nloc < REX_LOCAL_MAX) {
        rex_strlcpy(g_loc[g_nloc].name, dll, sizeof g_loc[0].name);
        g_loc[g_nloc].ex = rexpe_export_names(path);
        return g_loc[g_nloc++].ex;
    }
    return rexpe_export_names(path);            /* (leaks; cache full)     */
}

static int app_has_dll(const char *dll)
{
    return local_exports(dll) != NULL || rexh_has_dll(dll);
}

/* a local DLL's forwarded export: there only if the system has the target
 * (and the loader follows forwarders - the NT 3.x one does not, see above) */
static int fwd_lacks(const char *fwd, void *ctx)
{
    char d[80]; int i = 0;
    if (!(GetVersion() & 0x80000000UL) && LOBYTE(LOWORD(GetVersion())) < 4) return 1;
    while (fwd[i] && fwd[i] != '.' && i < 70) { d[i] = fwd[i]; i++; }
    if (fwd[i] != '.' || fwd[i + 1] == '#') return 1;
    lstrcpyA(d + i, ".dll");
    return rexh_lacks(d, fwd + i + 1, ctx);
}
static int app_lacks(const char *dll, const char *fn, void *ctx)
{
    const char *ex = local_exports(dll), *fwd;
    if (!ex) return rexh_lacks(dll, fn, ctx);
    if (!rexpe_export_find(ex, fn, &fwd)) return 1;
    return fwd ? fwd_lacks(fwd, ctx) : 0;
}

/* a DLL's name in a list of names (each with its NUL, an empty one at the end) */
static int named_in(const char *list, const char *dll)
{
    const char *q;
    for (q = list; q && *q; q += lstrlenA(q) + 1) if (!rex_stricmp(q, dll)) return 1;
    return 0;
}
/* Make one image loadable here: redirect only the imports this host lacks
 * (REXSHIM, host-checked) plus the *W layer on 9x (REXUNI; the 9x stubs do
 * export the names, so no host filter), repoint whole DLLs the host does not
 * have, and lower an EXE's subsystem version to what this loader accepts. */
static DWORD size_of(const char *f)                       /* a file's size and what preparing adds */
{
    WIN32_FIND_DATAA d; HANDLE h = FindFirstFileA(f, &d); if (h == INVALID_HANDLE_VALUE) return 0;
    FindClose(h); return d.nFileSizeLow + d.nFileSizeLow / 32 + 65536UL;
}
static void patch_image(const char *file)
{
    char tmp[MAX_PATH], e[160];
    const char *ren[256][2];                                /* (rexpe.c takes 256) */
    const char *pre[8][2];
    static char prebuf[8][2][MAX_PATH];
    int nred = 0, nrn = 0, ng = 0, nr = 0, np = 0, d, isdll, ch = 0, tls = 0;
    rexpe_group grp[6];
    logline("BIND", file);
    stage_file(file, 1);
    if (g_core) {      /* ForceCore: version spoof + dynamic fallback (REXCORE) */
        grp[ng].dll = "REXCORE.DLL"; grp[ng].names = REX_CORE_APIS; grp[ng].n = REX_CORE_API_COUNT;
        grp[ng].keep = NULL; grp[ng].ctx = NULL; ng++;
        if (rexh_cc_split()) {               /* two sets of common controls: rexcore.c keeps their window classes apart */
            grp[ng].dll = "REXCORE.DLL"; grp[ng].names = REX_CC_APIS; grp[ng].n = REX_CC_API_COUNT;
            grp[ng].keep = NULL; grp[ng].ctx = NULL; ng++;
        }
    }
    if (g_autoredir) {
        grp[ng].dll = "REXSHIM.DLL"; grp[ng].names = REX_SHIM_APIS;
        grp[ng].n = REX_SHIM_API_COUNT; grp[ng].keep = app_lacks; grp[ng].ctx = NULL; ng++;
        /* the generated "not available" functions (tools/mkbulk.py): the rest
         * of the Win32 API this host lacks, so no import stays unresolved */
        grp[ng].dll = "REXSHIM.DLL"; grp[ng].names = REX_BULK_APIS;
        grp[ng].n = REX_BULK_API_COUNT; grp[ng].keep = app_lacks; grp[ng].ctx = REXH_BULK; ng++;
        /* the Universal CRT's API sets are forwarders to ucrtbase.dll: with
         * an app-local ucrtbase they bind to it directly (no reliance on
         * export forwarding, which the oldest loaders handle differently) */
        if (local_exports("ucrtbase.dll") && !rexh_has_dll("api-ms-win-crt-runtime-l1-1-0.dll")) {
            ren[nr][0] = "api-ms-win-crt-*"; ren[nr][1] = "ucrtbase.dll"; nr++;
        }
        for (d = 0; d < g_nalias && nr < 48; d++) {            /* aliased runtime copies */
            ren[nr][0] = g_alias[d][0]; ren[nr][1] = g_alias[d][1]; nr++;
        }
        {   /* the DLLs this file names, at load and later, that the host lacks */
            char *im = rexpe_import_dlls(file), *dl = rexpe_delay_dlls(file);
            for (d = 0; d < REX_MISSING_DLL_COUNT + REX_ABSENT_COUNT && nr < 200; d++) {
                const char *n = d < REX_MISSING_DLL_COUNT ? REX_MISSING_DLLS[d][0] : REX_ABSENT_DLLS[d - REX_MISSING_DLL_COUNT];
                if ((!named_in(im, n) && !named_in(dl, n)) || app_has_dll(n)) continue;
                ren[nr][0] = n; ren[nr][1] = d < REX_MISSING_DLL_COUNT ? REX_MISSING_DLLS[d][1] : "REXSHIM.DLL"; nr++;
            }
            free(im); free(dl);
        }
        for (d = 0; d < REX_ALT_DLL_COUNT && nr < 220; d++)
            if (!app_has_dll(REX_ALT_DLLS[d][0]) && app_has_dll(REX_ALT_DLLS[d][1])) {
                ren[nr][0] = REX_ALT_DLLS[d][0]; ren[nr][1] = REX_ALT_DLLS[d][1]; nr++;
            }
        /* API sets (Windows 7+): every api-ms-win-core-* contract is served
         * by KERNEL32 on older systems, a few others by ADVAPI32, OLE32 ...
         * (rexdlls.h), the functions these lack by REXSHIM (rexh_lacks) */
        if (nr < 246 - REX_SET_COUNT && !rexh_has_dll("api-ms-win-core-synch-l1-1-0.dll")) {
            static char pat[REX_SET_COUNT][40];
            for (d = 0; d < REX_SET_COUNT; d++) {
                const char *h = REX_SETS[d][1], *al = alias_of(h); int k;
                if (!rex_stricmp(h, "KERNEL32.DLL")) continue;
                if (al) h = al;
                else if (!app_has_dll(h)) for (k = 0; k < REX_MISSING_DLL_COUNT; k++) if (!rex_stricmp(h, REX_MISSING_DLLS[k][0])) h = REX_MISSING_DLLS[k][1];
                rex_strlcpy(pat[d], REX_SETS[d][0], 39); lstrcatA(pat[d], "*");
                ren[nr][0] = pat[d]; ren[nr][1] = h; nr++;
            }
            ren[nr][0] = "api-ms-win-core-*"; ren[nr][1] = "KERNEL32.DLL"; nr++;
        }
        for (d = 0; d < REX_KIN_COUNT && nr < 255; d++)        /* KERNELBASE, COMBASE ... */
            if (!app_has_dll(REX_KIN[d][0])) {
                const char *h = REX_KIN[d][1], *al = alias_of(h); int k;
                if (al) h = al;
                else if (!app_has_dll(h)) for (k = 0; k < REX_MISSING_DLL_COUNT; k++) if (!rex_stricmp(h, REX_MISSING_DLLS[k][0])) h = REX_MISSING_DLLS[k][1];
                ren[nr][0] = REX_KIN[d][0]; ren[nr][1] = h; nr++;
            }
    }
    /* TLS preloads into the host EXEs (every target here is pre-Vista) */
    if (g_tlspre[0] && name_in_list(base_name(file), g_tlshosts)) {
        const char *p = g_tlspre;
        while (*p && np < 8) {
            char nm[MAX_PATH], full[MAX_PATH]; int L = 0;
            while (*p == ' ' || *p == ',') p++;
            while (*p && *p != ' ' && *p != ',' && L < MAX_PATH - 1) nm[L++] = *p++;
            nm[L] = 0;
            if (!L) break;
            rex_path_join(g_instdir, nm, full, MAX_PATH);
            if (rexpe_has_tls(full) &&
                rexpe_first_export(full, prebuf[np][1], MAX_PATH) == REXPE_OK) {
                rex_strlcpy(prebuf[np][0], nm, MAX_PATH);
                pre[np][0] = prebuf[np][0]; pre[np][1] = prebuf[np][1]; np++;
                logline("PRELOAD", nm);
            }
        }
    }
    if (g_uni) {
        grp[ng].dll = "REXUNI.DLL"; grp[ng].names = REX_UNI_APIS;
        grp[ng].n = REX_UNI_API_COUNT; grp[ng].keep = NULL; grp[ng].ctx = NULL; ng++;
    }
#ifndef _WIN64
    /* a DLL with thread-local storage that the program may load at run time:
     * REXCORE gives it its TLS index (see RexTlsEntry in rexcore.c) */
    if (g_core && np < 8 && rexpe_is_dll(file) == 1 && rexpe_has_tls(file)) {
        pre[np][0] = "REXCORE.DLL"; pre[np][1] = "RexTlsEntry"; np++; tls = 1;
    }
#endif
    if (ng > 0 || nr > 0 || np > 0) {
        int prc = REXPE_ERR_WRITE;
        rex_replace_ext(file, ".$$$", tmp, MAX_PATH);
        if (room_for(tmp, size_of(file)) && (prc = rexpe_patch_ex2(file, tmp, grp, ng, (const char *const (*)[2])ren, nr,
                            (const char *const (*)[2])pre, np,
                            &nred, &nrn, e, sizeof e)) == REXPE_OK) {
            SetFileAttributesA(file, FILE_ATTRIBUTE_NORMAL);
            DeleteFileA(file); if (!MoveFileA(tmp, file)) DeleteFileA(tmp);
            g_npatched++;
            rexpe_set_tlscb(!(GetVersion() & 0x80000000UL) && LOBYTE(LOWORD(GetVersion())) < 4);          /* (NT 3.1 calls some DLLs' TLS callbacks itself, some not) */
            if (tls && rexpe_tls_entry(file) == REXPE_OK) {
                if (GetVersion() & 0x80000000UL) rexpe_tls_hide(file);          /* Windows 95 loads no DLL with a TLS directory later */
                logline("TLSENTRY", base_name(file));
            }
        } else { DeleteFileA(tmp); if (prc == REXPE_ERR_WRITE) lacks(file); }        /* NOTFOUND or error: leave as is  */
    }
    {   int rc, ma, mi, f = rexf_fit(file, &rc, &ma, &mi, &ch);          /* what this Windows needs in every file */
        if (f & REXFIT_RESID) logline("RESID", file);
        if (f & REXFIT_IAT) logline("IATWRITE", file);
        if (f & REXFIT_ONELANG) logline("ONELANG", file);
    }
}

/* Windows 9x: REXSHIM itself calls about eighty *W functions of the system,
 * and there they are "not implemented" stubs (GetModuleFileNameW failing
 * inside GetModuleHandleEx left nss3.dll without its reference - Firefox
 * crashed when the first NSPR thread ended).  REXSHIM's own *W imports are
 * bound to REXUNI like the program's, so every batch gets working ones.
 * REXUNI imports system DLLs only, so there is no cycle. */
static void patch_own_wide(const char *instdir)
{
    char file[MAX_PATH], tmp[MAX_PATH], e[160];
    rexpe_group grp[1];
    int nred = 0, nrn = 0;
    rex_path_join(instdir, "REXSHIM.DLL", file, MAX_PATH);
    if (GetFileAttributesA(file) == 0xFFFFFFFFUL) return;
    grp[0].dll = "REXUNI.DLL"; grp[0].names = REX_UNI_APIS; grp[0].n = REX_UNI_API_COUNT;
    grp[0].keep = NULL; grp[0].ctx = NULL;
    rex_replace_ext(file, ".$$$", tmp, MAX_PATH);
    if (rexpe_patch_ex2(file, tmp, grp, 1, NULL, 0, NULL, 0, &nred, &nrn, e, sizeof e) == REXPE_OK) {
        SetFileAttributesA(file, FILE_ATTRIBUTE_NORMAL);
        DeleteFileA(file);
        if (!MoveFileA(tmp, file)) DeleteFileA(tmp);
        logline("OWNWIDE", "REXSHIM.DLL");
    } else DeleteFileA(tmp);
}

static int name_in_list(const char *name, const char *list)
{
    int n = lstrlenA(name);
    const char *p = list;
    while (*p) {
        const char *q;
        while (*p == ' ' || *p == ',') p++;
        q = p;
        while (*q && *q != ' ' && *q != ',') q++;
        if (q - p == n && rexl_strnicmp(p, name, n) == 0) return 1;
        p = q;
    }
    return 0;
}

/* REX's DLLs that are built like a program's - against the API of a newer
 * Windows - and are bound like one: DirectWrite (docs/DIRECTWRITE.md) and the
 * network DLL (tools/mknet.sh) */
static int own_bound(const char *name)
{
    return !lstrcmpiA(name, "REXDW.DLL") || !lstrcmpiA(name, "REXNET.DLL");
}

/* every *.EXE / *.DLL under dir, except REX's own files (own_bound() ones are
 * not in this respect) and the folders in
 * 'skip' (runtime packs are installers of their own and are never patched) */
static void patch_tree(const char *dir, const char *skip)
{
    /* collect first, patch afterwards: a patched file is re-created (delete +
     * rename), and on FAT the new directory entry would otherwise come up
     * again later in the same FindNextFile walk */
    char pat[MAX_PATH], f[MAX_PATH];
    WIN32_FIND_DATAA fd; HANDLE h;
    char (*files)[MAX_PATH] = NULL, (*dirs)[MAX_PATH] = NULL;
    int nf = 0, nd = 0, cf = 0, cd = 0, i;
    rex_path_join(dir, "*", pat, MAX_PATH);
    h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        const char *n = fd.cFileName;
        if (n[0] == '.') continue;
        rex_path_join(dir, n, f, MAX_PATH);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (name_in_list(n, skip)) continue;
            if (nd == cd) {
                void *g = LocalAlloc(LPTR, (cd = cd ? cd * 2 : 16) * MAX_PATH);
                if (!g) break;
                if (dirs) { memcpy(g, dirs, nd * MAX_PATH); LocalFree(dirs); }
                dirs = (char (*)[MAX_PATH])g;
            }
            rex_strlcpy(dirs[nd++], f, MAX_PATH);
        } else if ((rex_ends_with(n, ".EXE") || rex_ends_with(n, ".DLL"))
                   && (rexl_strnicmp(n, "REX", 3) != 0 || own_bound(n))) {
            if (nf == cf) {
                void *g = LocalAlloc(LPTR, (cf = cf ? cf * 2 : 64) * MAX_PATH);
                if (!g) break;
                if (files) { memcpy(g, files, nf * MAX_PATH); LocalFree(files); }
                files = (char (*)[MAX_PATH])g;
            }
            rex_strlcpy(files[nf++], f, MAX_PATH);
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    for (i = 0; i < nf; i++) patch_image(files[i]);
    for (i = 0; i < nd; i++) patch_tree(dirs[i], skip);
    if (files) LocalFree(files);
    if (dirs) LocalFree(dirs);
}

/* ---- every DLL its own place in the address space ---------------------------
 * Linkers give every DLL the same preferred address (10000000h; REX's own
 * DLLs ask for 00400000h, where the EXE is).  The Windows versions served
 * here have one answer to a collision: the loader relocates the DLL in each
 * process, and every page it changes stops being shared with the file and
 * with the other processes - it is private memory, charged to the paging
 * file.  Measured on NT 3.1 with Firefox 115, whose XUL.DLL alone is 113 MB:
 * each of its processes carried about 135 MB of such memory before doing
 * anything, and four of them filled 1 GB of RAM plus paging file.
 *
 * So the last step of an installation gives every 32-bit DLL in the install
 * folder an address of its own and writes it into the file (rexpe_rebase:
 * exactly the changes the loader would make, made once).  The DLLs are laid
 * out downwards from 3C000000h, largest first, in 64 KB steps, not below
 * 10000000h: that range is free of system DLLs on every Windows from NT 3.1
 * to XP and of shared memory on Windows 9x, and far above where a process's
 * heaps start to grow, so a DLL loaded late still finds its place.  A DLL
 * that does not fit, has no relocations or cannot be moved in the file stays
 * as it is - it still loads, relocated like before.
 *
 * REXBASE.INI in the install folder records address and size per file, so
 * "/PATCH=<file>" can put a replaced DLL back where the others expect room.
 * Rebase=0 in the profile turns the step off. */
#define RB_TOP    0x3C000000UL
#define RB_BOTTOM 0x10000000UL
typedef struct { char path[MAX_PATH]; unsigned long size; } RB_ITEM;
static RB_ITEM *g_rb; static int g_nrb, g_crb;
static void rebase_collect(const char *dir, const char *skip)
{
    char pat[MAX_PATH], f[MAX_PATH]; WIN32_FIND_DATAA fd; HANDLE h;
    rex_path_join(dir, "*", pat, MAX_PATH);
    h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        const char *n = fd.cFileName; unsigned long base, size; int fl, ch;
        if (n[0] == '.') continue;
        rex_path_join(dir, n, f, MAX_PATH);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (!name_in_list(n, skip)) rebase_collect(f, skip); continue; }
        if (!rex_ends_with(n, ".DLL") && !rex_ends_with(n, ".EXE")) continue;
        if (rexpe_span(f, &base, &size, &fl) != REXPE_OK || (fl & REXPE_SPAN_64) || !(fl & REXPE_SPAN_X86)) continue;
        rexpe_unbind(f, &ch);                      /* addresses of other DLLs stored in the file would go stale */
        if (!(fl & REXPE_SPAN_DLL) || !(fl & REXPE_SPAN_MOVABLE) || !size) continue;
        if (g_nrb == g_crb) {
            void *g = LocalAlloc(LPTR, (g_crb = g_crb ? g_crb * 2 : 64) * sizeof(RB_ITEM));
            if (!g) break;
            if (g_rb) { memcpy(g, g_rb, g_nrb * sizeof(RB_ITEM)); LocalFree(g_rb); }
            g_rb = (RB_ITEM *)g;
        }
        rex_strlcpy(g_rb[g_nrb].path, f, MAX_PATH); g_rb[g_nrb].size = size; g_nrb++;
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}
static void rebase_tree(const char *instdir, const char *skip)
{
    char ini[MAX_PATH], num[32]; FILE *o; unsigned long top = RB_TOP; int i, j, done = 0, L = lstrlenA(instdir);
    g_nrb = 0;
    rebase_collect(instdir, skip);
    for (i = 1; i < g_nrb; i++) {                  /* largest first (an insertion sort: a few hundred files at most) */
        RB_ITEM t = g_rb[i];
        for (j = i; j > 0 && g_rb[j - 1].size < t.size; j--) g_rb[j] = g_rb[j - 1];
        g_rb[j] = t;
    }
    stage("Giving each DLL its own place in memory.", g_nrb);
    rex_path_join(instdir, "REXBASE.INI", ini, MAX_PATH);
    o = fopen(ini, "wb");
    if (o) fprintf(o, "; RetroExtender: the load address given to each DLL at installation (address,size)\r\n[bases]\r\n");
    for (i = 0; i < g_nrb; i++) {
        unsigned long sz = (g_rb[i].size + 0xFFFFUL) & ~0xFFFFUL; int ch = 0; const char *rel = g_rb[i].path + L;
        stage_file(g_rb[i].path, 1);
        if (sz > top - RB_BOTTOM) continue;        /* no room left for this one */
        if (rexpe_rebase(g_rb[i].path, top - sz, &ch) != REXPE_OK) continue;
        top -= sz;
        while (*rel == '\\') rel++;
        if (o) fprintf(o, "%s=%08lX,%08lX\r\n", rel, top, sz);
        done++;
    }
    if (o) { fclose(o); logline("FILE", ini); }
    wsprintfA(num, "%d of %d", done, g_nrb);
    logline("REBASE", num);
    if (g_rb) { LocalFree(g_rb); g_rb = NULL; g_crb = 0; }
}
/* /PATCH=<file>: the place the file had (when the new one still fits there) */
static void rebase_one(const char *instdir, const char *file)
{
    char ini[MAX_PATH]; rex_ini *b; const char *v, *rel = file + lstrlenA(instdir); unsigned long base = 0, room = 0, cur, size; int fl, ch;
    while (*rel == '\\') rel++;
    rex_path_join(instdir, "REXBASE.INI", ini, MAX_PATH);
    if ((b = rex_ini_load(ini)) == NULL) return;
    v = rex_ini_get(b, "bases", rel, "");
    for (; (*v >= '0' && *v <= '9') || (*v >= 'A' && *v <= 'F'); v++) base = base * 16 + (unsigned long)(*v <= '9' ? *v - '0' : *v - 'A' + 10);
    if (*v == ',') for (v++; (*v >= '0' && *v <= '9') || (*v >= 'A' && *v <= 'F'); v++) room = room * 16 + (unsigned long)(*v <= '9' ? *v - '0' : *v - 'A' + 10);
    rex_ini_free(b);
    if (!base || rexpe_span(file, &cur, &size, &fl) != REXPE_OK || size > room) return;
    rexpe_unbind(file, &ch);
    if (rexpe_rebase(file, base, &ch) == REXPE_OK && ch) logline("REBASE", rel);
}

static rex_shell_t detect_shell_now(rex_tier_t *tout)
{
    rex_tier_t t = rex_detect_tier();
    if (tout) *tout = t;
    return rex_detect_shell(t);
}

/* This program's file.  A folder with letters that the ANSI character set lacks
 * ("?"), with double-byte ones (their second byte may be a backslash) or a very
 * long one is taken by its short names, so everything below can open it. */
static void self_path(char *self)
{
    typedef DWORD (WINAPI *PA)(LPCSTR, LPSTR, DWORD);
    typedef DWORD (WINAPI *PW)(LPCWSTR, LPWSTR, DWORD);
    HMODULE k = GetModuleHandleA("KERNEL32.DLL"); PA pa; PW pw; int i, odd = 0; DWORD n;
    char s[MAX_PATH]; WCHAR w[MAX_PATH], v[MAX_PATH]; BOOL lost = FALSE;
    self[0] = 0;
    n = GetModuleFileNameA(NULL, self, MAX_PATH);
    self[n < MAX_PATH ? n : MAX_PATH - 1] = 0;
    for (i = 0; self[i]; i++) if (self[i] == '?' || (self[i] & 0x80)) odd = 1;
    if (!odd && i < 180) return;
    if (!(GetVersion() & 0x80000000UL) && (pw = (PW)GetProcAddress(k, "GetShortPathNameW")) != NULL) {
        n = GetModuleFileNameW(NULL, w, MAX_PATH);
        if (n && n < MAX_PATH && (n = pw(w, v, MAX_PATH)) != 0 && n < MAX_PATH &&
            WideCharToMultiByte(CP_ACP, 0, v, -1, s, MAX_PATH, NULL, &lost) && !lost) lstrcpyA(self, s);
    } else if ((pa = (PA)GetProcAddress(k, "GetShortPathNameA")) != NULL) {
        n = pa(self, s, MAX_PATH);
        if (n && n < MAX_PATH) lstrcpyA(self, s);
    }
}
/* The arguments.  A program that starts Setup with its path without quotation
 * marks ("C:\Documents and Settings\...\REXSETUP.EXE") leaves the part after
 * the first blank in front of them: "and" was taken for the descriptor. */
static LPSTR own_args(const char *self, LPSTR given)
{
    LPSTR c = GetCommandLineA(); int n = lstrlenA(self); const char *p, *base = "REXSETUP.EXE"; char full[MAX_PATH];
    DWORD m = GetModuleFileNameA(NULL, full, MAX_PATH);
    if (!c || *c == '"') return given;
    if (m && m < MAX_PATH && rexl_strnicmp(c, full, (int)m) == 0 && (c[m] == 0 || c[m] == ' ' || c[m] == '\t')) return c + m;
    if (rexl_strnicmp(c, self, n) == 0 && (c[n] == 0 || c[n] == ' ' || c[n] == '\t')) return c + n;
    base = rex_basename(self);
    for (p = given; *p; p++)                /* ("and Settings\...\REXSETUP.EXE /S") */
        if (p > given && p[-1] == '\\' && rexl_strnicmp(p, base, lstrlenA(base)) == 0 && !strchr(given, '"')) return (LPSTR)p + lstrlenA(base);
    return given;
}
static int is_fullpath(const char *p) { return (p[0] && p[1] == ':') || p[0] == '\\'; }
/* The package next door: SETUP\ below this folder, beside it, or beside its
 * parent (the release: bin\x86\REXSETUP.exe and SETUP\).  Its own REXSETUP.EXE
 * goes on with the same arguments.  Returns its exit code, -1 = none there. */
static int other_setup(const char *srcdir, const char *args)
{
    static const char *at[3] = { "SETUP", "..\\SETUP", "..\\..\\SETUP" };
    char d[MAX_PATH], full[MAX_PATH], f[MAX_PATH], *cmd; LPSTR fp; int i; DWORD rc = 1; STARTUPINFOA si; PROCESS_INFORMATION pi;
    for (i = 0; i < 3; i++) {
        rex_path_join(srcdir, at[i], d, MAX_PATH);
        if (!GetFullPathNameA(d, MAX_PATH, full, &fp)) continue;
        rex_path_join(full, "REXPKG.INI", f, MAX_PATH);
        if (GetFileAttributesA(f) == 0xFFFFFFFFUL) continue;
        rex_path_join(full, "REXSETUP.EXE", f, MAX_PATH);
        if (GetFileAttributesA(f) == 0xFFFFFFFFUL) continue;
        if ((cmd = (char *)malloc(lstrlenA(f) + lstrlenA(args) + 8)) == NULL) return -1;
        lstrcpyA(cmd, "\""); lstrcatA(cmd, f); lstrcatA(cmd, "\" "); lstrcatA(cmd, args);
        ZeroMemory(&si, sizeof si); si.cb = sizeof si;
        i = CreateProcessA(f, cmd, NULL, NULL, FALSE, 0, NULL, full, &si, &pi);
        free(cmd);
        if (!i) return -1;
        WaitForSingleObject(pi.hProcess, INFINITE);
        GetExitCodeProcess(pi.hProcess, &rc);
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
        return (int)rc;
    }
    return -1;
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmdline, int show)
{
    char self[MAX_PATH], srcdir[MAX_PATH];
    char pkgini[MAX_PATH], instdir[MAX_PATH], logpath[MAX_PATH];
    char appexe[MAX_PATH], appbase[MAX_PATH], profile[MAX_PATH];
    char iconapp[MAX_PATH], iconuni[MAX_PATH], appargs[MAX_PATH];
    char patchone[MAX_PATH];       /* /PATCH=<file>: see below */
    char a1[MAX_PATH] = "", a2[MAX_PATH] = "";
    const char *name, *appId, *ver, *pub, *exeRel, *iconRel, *group, *scName;
    rex_ini *pkg;
    rex_tier_t tier; rex_shell_t shell;
    char buf[1024];
    int longnames, fw = 0, pages, back = 0, there = 0, usual = 0;
    (void)prev; (void)show; (void)inst;

    self_path(self);
    rex_dirname(self, srcdir, MAX_PATH);
    cmdline = own_args(self, cmdline);
    g_silent = has_flag(cmdline, "/S");
    pages = !g_silent && !has_flag(cmdline, "/Q");              /* /Q: no pages, only the progress and the last message */
    patchone[0] = 0;

    /* arg1 = package ini (default REXPKG.INI beside setup); arg2 = install dir */
    {
        char tok[MAX_PATH]; char *p = cmdline, *t; int slot = 0;
        while (*p) {
            while (*p==' '||*p=='\t') p++;
            if (!*p) break;
            t = tok;
            if (*p=='"'){ p++; while(*p&&*p!='"')*t++=*p++; if(*p=='"')p++; }
            else        { while(*p&&*p!=' '&&*p!='\t')*t++=*p++; }
            *t = 0;
            if (rexl_strnicmp(tok, "/PATCH=", 7) == 0) rex_strlcpy(patchone, tok + 7, MAX_PATH);
            if (tok[0]=='/' || tok[0]=='-') continue;   /* a flag: skip       */
            if (slot==0){ rex_strlcpy(a1,tok,MAX_PATH); slot=1; }
            else if (slot==1){ rex_strlcpy(a2,tok,MAX_PATH); slot=2; }
        }
        if (a1[0] && !rex_ends_with(a1, ".INI")) {      /* no descriptor: the folder to install to */
            DWORD at = GetFileAttributesA(a1);
            if (at != 0xFFFFFFFFUL && !(at & FILE_ATTRIBUTE_DIRECTORY)) {
                wsprintfA(buf, "%.260s\n\nThis is Setup; it does not start other programs. Install RetroExtender, "
                          "then open this file with the RetroExtender icon.", a1);
                err(buf); return 2;
            }
            if (!a2[0]) rex_strlcpy(a2, a1, MAX_PATH);
            a1[0] = 0;
        }
        if (!a1[0])              rex_path_join(srcdir, "REXPKG.INI", pkgini, MAX_PATH);
        else if (is_fullpath(a1)) rex_strlcpy(pkgini, a1, MAX_PATH);
        else {
            rex_path_join(srcdir, a1, pkgini, MAX_PATH);
            if (GetFileAttributesA(pkgini) == 0xFFFFFFFFUL) rex_strlcpy(pkgini, a1, MAX_PATH);
        }
        instdir[0] = 0;
        if (a2[0]) rex_strlcpy(instdir, a2, MAX_PATH);
    }

    pkg = rex_ini_load(pkgini);
    if (!pkg) {
        DWORD e = GetFileAttributesA(pkgini) == 0xFFFFFFFFUL ? GetLastError() : 0;
        if (!a1[0]) {
            /* started from somewhere else in the unpacked release (bin\x86, its
             * first folder): the package in SETUP\ has a REXSETUP.EXE of its own */
            int rc = other_setup(srcdir, cmdline);
            if (rc >= 0) return rc;
            wsprintfA(buf, "Setup cannot go on: the file REXPKG.INI, which says what is to be installed, is missing in\n%.260s\n\n"
                      "REXSETUP.EXE needs the other files of its package beside it. They are missing when it is opened "
                      "inside the ZIP file, or copied alone.\n\n"
                      "Unpack the whole ZIP file into a folder, then run REXSETUP.EXE in its SETUP folder.", srcdir);
            err(buf);
        } else {
            wsprintfA(buf, "The package descriptor cannot be read (error %lu):\n%.260s", (unsigned long)e, pkgini);
            err(buf);
        }
        return 1;
    }

    name   = rex_ini_get(pkg, "Package", "Name", "Application");
    appId  = rex_ini_get(pkg, "Package", "AppId", "REXAPP");
    ver    = rex_ini_get(pkg, "Package", "Version", REX_VER_STR);
    pub    = rex_ini_get(pkg, "Package", "Publisher", "Retro Driver Consortium");
    exeRel = rex_ini_get(pkg, "Package", "AppExe", "APP.EXE");
    iconRel= rex_ini_get(pkg, "Package", "Icon", "");
    scName = rex_ini_get(pkg, "Package", "ShortcutName", name);
    /* Program Manager group: the package's Group=, else the program's own
     * name (what its vendor installer would call the Start-menu folder),
     * never a shared catch-all group */
    group  = rex_ini_get(pkg, "Package", "Group", "");
    if (!*group) {
        static char gname[64];
        char *p;
        rex_strlcpy(gname, scName, sizeof gname);
        p = strstr(gname, " (RetroExtender)");
        if (p) *p = 0;
        group = gname;
    }

    shell = detect_shell_now(&tier);
    g_tier = tier;

    /* MinTier/MaxTier: refuse plainly on a host the package does not
     * support, instead of installing something that cannot start */
    {
        const char *mn = rex_ini_get(pkg, "Package", "MinTier", "");
        const char *mx = rex_ini_get(pkg, "Package", "MaxTier", "");
        rex_tier_t lo = *mn ? tier_from_name(mn) : REX_TIER_UNKNOWN;
        rex_tier_t hi = *mx ? tier_from_name(mx) : REX_TIER_UNKNOWN;
        if ((lo != REX_TIER_UNKNOWN && tier < lo) || (hi != REX_TIER_UNKNOWN && tier > hi)) {
            wsprintfA(buf, "%s does not support this version of Windows (%s).\n\n"
                      "Supported: %s%s%s.", name, rex_tier_name(tier),
                      *mn ? mn : "any", *mx ? " to " : " and later", *mx ? mx : "");
            err(buf);
            rex_ini_free(pkg);
            return 3;
        }
    }

    if (patchone[0]) pages = 0;
    if (pages || (!patchone[0] && !instdir[0])) {     /* there already?  the folder it was put in, or would be put in (without pages: put over it) */
        char d[MAX_PATH], t[96]; int r; HKEY k; DWORD cb = sizeof d, ty = 0;
        rex_strlcpy(d, instdir, MAX_PATH);
        if (!d[0]) {
            wsprintfA(buf, "%s%s", REGBASE, appId);
            if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, buf, 0, KEY_READ, &k) == ERROR_SUCCESS) {
                if (RegQueryValueExA(k, "InstallLocation", NULL, &ty, (BYTE *)d, &cb) != ERROR_SUCCESS || ty != REG_SZ) d[0] = 0;
                RegCloseKey(k);
            }
        }
        if (!d[0]) was_put(appId, d);
        if (!d[0]) { GetWindowsDirectoryA(d, MAX_PATH); wsprintfA(d + 3, "REXAPPS\\%s", appId); }
        wsprintfA(t, "%.70s - Setup", name);
        r = pages && GetFileAttributesA(d) != 0xFFFFFFFFUL && wiz_open(t) ? pg_there(d, name) : 1;
        if (r != 1) { wiz_close(); rex_ini_free(pkg); return r ? 0 : 8; }
        {   char lg[MAX_PATH]; rex_path_join(d, UNINST_LOG, lg, MAX_PATH); if (GetFileAttributesA(lg) != 0xFFFFFFFFUL) { there = pages && wiz.w != NULL; if (!instdir[0]) rex_strlcpy(instdir, d, MAX_PATH); } }
    }
again:
    if (pages && !pg_first(srcdir, name, ver, back | there)) { wiz_close(); rex_ini_free(pkg); return 8; }

    /* Windows NT 3.1 only: the driver for long file names on FAT */
    if (tier == REX_TIER_NT31 && !patchone[0] && !back) fw = fatwin_step(srcdir, name, has_flag(cmdline, "/FATWIN"));

    /* default install dir: <windrive>\REXAPPS\<AppId>; a LongNames=1
     * package goes to the first drive that keeps long names when the
     * Windows drive does not (NT 3.1 on FAT, with an NTFS/HPFS data drive) */
    longnames = rex_ini_get_bool(pkg, "Package", "LongNames", 0);
    if (instdir[0] == 0) {
        char win[MAX_PATH];
        GetWindowsDirectoryA(win, MAX_PATH);
        win[3] = 0;                       /* "C:\" */
        if (longnames && vol_maxname(win) < 255) {
            char dl = longname_drive();
            if (dl) win[0] = dl;
        }
        wsprintfA(instdir, "%sREXAPPS\\%s", win, appId); usual = 1;
    }
    if (pages) {
        int go; unsigned long need;
        g_work = 0; g_npe = 0; count_tree(srcdir); need = (unsigned long)g_work;
        if (usual) room_elsewhere(instdir, need + need / 3 + 2048, longnames);
        go = pg_second(instdir, name, group, need + need / 3 + 2048, shell != REX_SHELL_PROGMAN);     /* (prepared copies come on top) */
        if (go < 0) { back = 1; goto again; }
        if (!go) { wiz_close(); rex_ini_free(pkg); return 8; }
        wsprintfA(buf, "%.80s is being installed. This takes some minutes on a slow computer.", name);
        if (wiz.w) wiz_progress("Installing", buf);
    }
    else if (!patchone[0]) {     /* without pages: the same drive as with them, and an end before the first file when there is no room */
        unsigned long need, there; char r[4];
        g_work = 0; g_npe = 0; count_tree(instdir); there = (unsigned long)g_work;        /* (written over, or the package lies there already) */
        g_work = 0; g_npe = 0; count_tree(srcdir); need = (unsigned long)g_work; need += need / 3 + 2048;
        if (usual) room_elsewhere(instdir, need, longnames);
        r[0] = instdir[0]; r[1] = ':'; r[2] = '\\'; r[3] = 0;
        if (instdir[1] == ':' && free_kb(r) && free_kb(r) + there < need) {
            wsprintfA(buf, "%.80s needs %lu MB on drive %c:, and there are %lu MB.\n\nMake room there, or name another folder: REXSETUP REXPKG.INI d:\\folder", name, need / 1024 + 1, instdir[0], free_kb(r) / 1024);
            err(buf); rex_ini_free(pkg); return 7;
        }
    }
    if (longnames && vol_maxname(instdir) < 255) {
        if (fw == FW_NEW || fw == FW_HAVE) {
            wsprintfA(buf, "FATWIN is installed, but it works only after a restart of Windows. "
                      "Restart Windows, then run this Setup again to install %s.", name);
            msg(buf);
            rex_ini_free(pkg);
            return 5;                     /* restart, then run Setup again */
        }
        wsprintfA(buf, "%s needs a drive with long file names.\n\n"
                  "%c: keeps only 8.3 names (on Windows NT 3.1 this is the FAT file "
                  "system). Install to an NTFS or HPFS drive, e.g. one formatted with "
                  "FORMAT d: /FS:NTFS, or let RetroExtender's Setup install FATWIN, "
                  "which adds long names to FAT.",
                  name, instdir[0]);
        err(buf);
        rex_ini_free(pkg);
        return 4;
    }

    /* REXSETUP REXPKG.INI <install dir> /PATCH=<file>: one EXE or DLL of an
     * installed package was replaced by a fresh, unpatched copy (a newer
     * build of the same file) - bind just that file to this host as Setup
     * did for the others.  Nothing is copied, logged or registered. */
    if (patchone[0]) {
        if (GetFileAttributesA(instdir) == 0xFFFFFFFF) { err("/PATCH: the install folder does not exist."); rex_ini_free(pkg); return 6; }
        goto bind;
    }

    /* create install tree */
    {
        char part[MAX_PATH]; int i;                      /* every folder on the way: a page may have asked for a deep one */
        rex_strlcpy(part, instdir, MAX_PATH);
        for (i = 3; part[i]; i++) if (part[i] == '\\') { part[i] = 0; CreateDirectoryA(part, NULL); part[i] = '\\'; }
        CreateDirectoryA(instdir, NULL);
    }
    rex_path_join(instdir, UNINST_LOG, logpath, MAX_PATH);
    g_oldlog = log_text(logpath);
    if (g_oldlog) { char nm[300]; wsprintfA(nm, "NAME %.250s", name); if (!log_find(g_oldlog, nm, lstrlenA(nm), 0)) { free(g_oldlog); g_oldlog = NULL; } }      /* (another package's) */
    g_log = fopen(logpath, "wb");
    fprintf(g_log ? g_log : stderr, "; RetroExtender uninstall log for %s\n", name);
    logline("NAME", name);
    logline("APPID", appId);
    logline("DIR", instdir);     /* first: the reversed walk removes it last */
    keep_pending(instdir);
    { HKEY k; if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, FOLDERS, 0, NULL, 0, KEY_WRITE, NULL, &k, NULL) == ERROR_SUCCESS) { RegSetValueExA(k, appId, 0, REG_SZ, (const BYTE *)instdir, lstrlenA(instdir) + 1); RegCloseKey(k); } }

    if (rex_ini_get_bool(pkg, "Package", "Prepare", 0)) setup_mark(instdir, 1);      /* (until all files are there) */

    /* copy the package payload (app files + REX runtime shipped in srcdir) */
    {
        char fs[MAX_PATH], fi[MAX_PATH]; LPSTR fp;
        int inplace = GetFullPathNameA(srcdir, MAX_PATH, fs, &fp) && GetFullPathNameA(instdir, MAX_PATH, fi, &fp) &&
                      rex_stricmp(fs, fi) == 0;
        if (inplace) logline("INPLACE", instdir);
        wsprintfA(g_what, "%.60s", name);
        g_work = 0; g_npe = 0; count_tree(srcdir);
        stage("Copying files.", g_work);
        copy_tree2(srcdir, instdir, inplace);
        if (g_cancel) {
            char part2[MAX_PATH];
            wsprintfA(buf, "%s is not completely installed. Start this Setup again when the file is no longer in use.", name);
            close_log(logpath);
            rex_path_join(srcdir, "REXUNINS.EXE", part2, MAX_PATH);
            if (g_silent || g_oldlog || GetFileAttributesA(part2) == 0xFFFFFFFF) err(buf);
            else {                                       /* a first installation that stopped on its way: nothing stays, if that is wanted */
                wsprintfA(buf, "%.80s is not completely installed. You can start this Setup again when there is room, or when the file is no longer in use.\n\nRemove what was copied so far?", name);
                rexg_end();
                if (MessageBoxA(wiz.w, buf, REX_NAME " - Setup", MB_YESNO | MB_ICONQUESTION) == IDYES) {
                    static char cl[3 * MAX_PATH]; STARTUPINFOA si; PROCESS_INFORMATION pi;
                    wsprintfA(cl, "\"%s\" \"%s\" /S", part2, logpath); ZeroMemory(&si, sizeof si); si.cb = sizeof si;
                    if (CreateProcessA(part2, cl, NULL, NULL, FALSE, 0, NULL, srcdir, &si, &pi)) { WaitForSingleObject(pi.hProcess, INFINITE); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
                }
            }
            rex_ini_free(pkg);
            return 7;
        }
    }
    {
        char rxa[MAX_PATH];
        rex_path_join(srcdir, "PAYLOAD.RXA", rxa, MAX_PATH);
        if (GetFileAttributesA(rxa) != 0xFFFFFFFF) {
            int nf = extract_rxa(rxa, instdir);
            wsprintfA(buf, "%d", nf);
            logline("RXA", buf);
            if (nf < 0) {
                err("The package payload (PAYLOAD.RXA) could not be unpacked; "
                    "the disk may be full.");
                close_log(logpath);
                rex_ini_free(pkg);
                return 5;
            }
        }
    }

    /* OnlyOn.<tier>=<file> ... (OnlyOn.NT31, OnlyOn.NT35, OnlyOn.WIN9X, OnlyOn.NT4,
     * OnlyOn.NT5, OnlyOn.NT51, OnlyOn.NT52X64): files of the payload that
     * belong to one kind of Windows - settings a program needs only there.
     * On every other system they are removed again after the copy. */
    {
        static const struct { rex_tier_t t; const char *key; } tk[] = {
            { REX_TIER_NT31, "OnlyOn.NT31" }, { REX_TIER_NT35, "OnlyOn.NT35" }, { REX_TIER_WIN9X, "OnlyOn.WIN9X" },
            { REX_TIER_NT4, "OnlyOn.NT4" }, { REX_TIER_NT5, "OnlyOn.NT5" }, { REX_TIER_NT51, "OnlyOn.NT51" },
            { REX_TIER_NT52_X64, "OnlyOn.NT52X64" } };
        int ti;
        for (ti = 0; ti < (int)(sizeof tk / sizeof tk[0]); ti++) {
            const char *p = rex_ini_get(pkg, REX_PROFILE_SECTION, tk[ti].key, "");
            if (tk[ti].t == tier) continue;
            while (*p) {
                char rel[MAX_PATH], full[MAX_PATH]; int L = 0;
                while (*p == ' ' || *p == ',') p++;
                while (*p && *p != ' ' && *p != ',' && L < MAX_PATH - 1) rel[L++] = *p++;
                rel[L] = 0;
                if (!L) break;
                rex_path_join(instdir, rel, full, MAX_PATH);
                DeleteFileA(full);
            }
        }
    }

bind:
    stage("Preparing the files for this version of Windows.", patchone[0] ? 0 : g_npe);
    g_own = rex_ini_get_bool(pkg, "Package", "Prepare", 0);
    apply_rosrt(instdir);

    /* Neuter=<dll>:<export>[:<argbytes>] ... - program features that cannot
     * work on this host return at once (NeuterMaxTier: up to which tier) */
    {
        const char *nl = rex_ini_get(pkg, REX_PROFILE_SECTION, "Neuter", "");
        const char *mx = rex_ini_get(pkg, REX_PROFILE_SECTION, "NeuterMaxTier", "");
        rex_tier_t hi = *mx ? tier_from_name(mx) : REX_TIER_UNKNOWN;
        if (*nl && !patchone[0] && (hi == REX_TIER_UNKNOWN || tier <= hi)) {
            const char *p = nl;
            while (*p) {
                char item[512], dll[MAX_PATH], path[MAX_PATH], *c1, *c2; int L = 0, ab = 0;
                while (*p == ' ' || *p == ',') p++;
                while (*p && *p != ' ' && *p != ',' && L < (int)sizeof item - 1) item[L++] = *p++;
                item[L] = 0;
                if (!L) break;
                c1 = strchr(item, ':');
                if (!c1) continue;
                *c1++ = 0;
                c2 = strchr(c1, ':');
                if (c2) { *c2++ = 0; ab = atoi(c2); }
                rex_strlcpy(dll, item, sizeof dll);
                rex_path_join(instdir, dll, path, MAX_PATH);
                if (rexpe_neuter_export(path, c1, ab) == REXPE_OK) logline("NEUTER", c1);
            }
        }
    }

    /* locate + patch the main exe in the install dir */
    rex_path_join(instdir, exeRel, appexe, MAX_PATH);
    rex_strlcpy(appbase, rex_basename(appexe), MAX_PATH);
    expand_instdir(rex_ini_get(pkg, "Package", "AppArgs", ""), instdir, appargs, sizeof appargs);
    {
        /* Patch=0: the app is already self-contained for legacy Windows (e.g.
         * FLASHWIN players, which also carry an overlay a rewrite must not
         * disturb) - install it untouched. */
        int dopatch = rex_ini_get_bool(pkg, REX_PROFILE_SECTION, "Patch", 1);
        g_autoredir = rex_ini_get_bool(pkg, REX_PROFILE_SECTION, "AutoRedirect", 1);
        g_core = rex_ini_get_bool(pkg, REX_PROFILE_SECTION, "ForceCore", 1);
        g_uni = (int)rex_ini_get_long(pkg, REX_PROFILE_SECTION, "UniRedirect", -1);
        if (g_uni < 0) g_uni = (tier == REX_TIER_WIN9X);
        rex_strlcpy(g_tlspre, rex_ini_get(pkg, REX_PROFILE_SECTION, "TlsPreload", ""), sizeof g_tlspre);
        rex_strlcpy(g_tlshosts, rex_ini_get(pkg, REX_PROFILE_SECTION, "TlsHosts", ""), sizeof g_tlshosts);
        rex_strlcpy(g_instdir, instdir, sizeof g_instdir);
        /* PebFix=1: on Windows 9x, direct PEB reads go to REXCORE's NT-layout PEB */
        rexpe_set_pebfix(tier == REX_TIER_WIN9X &&
                         rex_ini_get_bool(pkg, REX_PROFILE_SECTION, "PebFix", 0));
        /* IatRelocate: Windows NT 3.1's loader binds imports by FirstThunk,
         * so there every patched image gets a rebuilt import table (auto);
         * 1 forces it on any host, 0 turns it off */
        {
            const char *ir = rex_ini_get(pkg, REX_PROFILE_SECTION, "IatRelocate", "auto");
            int on = (*ir == '1') || ((*ir == 'a' || *ir == 'A') && tier == REX_TIER_NT31);
            rexpe_set_iatrel(on);
            if (on) logline("IATREL", "1");
        }
        if (patchone[0]) {
            char one[MAX_PATH];
            rex_path_join(instdir, patchone, one, MAX_PATH);
            if (GetFileAttributesA(one) == 0xFFFFFFFF) { err("/PATCH: file not found in the install folder."); rex_ini_free(pkg); return 6; }
            /* RetroExtender's own files are not bound like a program's: REXSHIM.DLL
             * gets what it got at install time (on Windows 9x its *W imports go to
             * REXUNI), REXDW.DLL and REXNET.DLL are bound like a program's, the others need nothing */
            if (!lstrcmpiA(rex_basename(one), "REXSHIM.DLL")) { if (dopatch && g_uni) patch_own_wide(instdir); }
            else if (rexl_strnicmp(rex_basename(one), "REX", 3) != 0 || own_bound(rex_basename(one))) { if (dopatch) patch_image(one); }
            if (dopatch && rex_ini_get_bool(pkg, REX_PROFILE_SECTION, "Rebase", 1)) rebase_one(instdir, one);
            rex_ini_free(pkg);
            return 0;
        }
        if (dopatch) {
            /* PatchAll=1: every EXE/DLL of the package (multi-binary apps
             * such as browsers), else just the main executable */
            if (rex_ini_get_bool(pkg, REX_PROFILE_SECTION, "PatchAll", 0)) {
                char skip[1024], pp[MAX_PATH]; rex_ini *pk;
                rex_strlcpy(skip, rex_ini_get(pkg, REX_PROFILE_SECTION, "PatchSkip", ""), sizeof skip);
                rex_path_join(instdir, "PACKS.INI", pp, MAX_PATH);
                lstrcatA(skip, " ROSRT");                    /* the originals stay as shipped */
                if ((pk = rex_ini_load(pp)) != NULL) {      /* never patch packs */
                    lstrcatA(skip, " ");
                    lstrcatA(skip, rex_ini_get(pk, "packs", "Ids", ""));
                    rex_ini_free(pk);
                }
                patch_tree(instdir, skip);
            }
            else
                patch_image(appexe);
            if (g_uni) patch_own_wide(instdir);
        }
        /* last, on the files as they will be loaded: each DLL its own address */
        if (dopatch && rex_ini_get_bool(pkg, REX_PROFILE_SECTION, "Rebase", 1)) {
            char skip[1024], pp[MAX_PATH]; rex_ini *pk;
            rex_strlcpy(skip, rex_ini_get(pkg, REX_PROFILE_SECTION, "PatchSkip", ""), sizeof skip);
            rex_path_join(instdir, "PACKS.INI", pp, MAX_PATH);
            lstrcatA(skip, " ROSRT");
            if ((pk = rex_ini_load(pp)) != NULL) {
                lstrcatA(skip, " ");
                lstrcatA(skip, rex_ini_get(pk, "packs", "Ids", ""));
                rex_ini_free(pk);
            }
            rebase_tree(instdir, skip);
        }
    }

    if (g_lack) {
        wsprintfA(buf, "Drive %c: is full. %d files could not be prepared, the first is\n%s\n\n%.80s would not work like that and is not completely installed. Make room there, then start this Setup again.", g_lackf[0], g_lack, g_lackf, name);
        close_log(logpath); err(buf); rex_ini_free(pkg); return 7;
    }

    /* write the profile <appbase>.RXP */
    rex_replace_ext(appexe, REX_PROFILE_EXT, profile, MAX_PATH);
    {
        FILE *pf = fopen(profile, "wb");
        if (pf) {
            const char *sv = rex_ini_get(pkg, REX_PROFILE_SECTION, "SpoofVersion", "");
            const char *cm = rex_ini_get(pkg, REX_PROFILE_SECTION, "CompatMode", "");
            fprintf(pf, "[%s]\n", REX_PROFILE_SECTION);
            fprintf(pf, "AutoRedirect=%d\n", rex_ini_get_bool(pkg,REX_PROFILE_SECTION,"AutoRedirect",1));
            fprintf(pf, "ForceCore=%d\n",   rex_ini_get_bool(pkg,REX_PROFILE_SECTION,"ForceCore",1));
            /* compatibility mode: the package's choice, or "default" = the
             * system-wide mode (REXCFG changes either later) */
            if (*cm) fprintf(pf, "CompatMode=%s\n", cm);
            else if (*sv) fprintf(pf, "SpoofVersion=%s\n", sv);
            else fprintf(pf, "CompatMode=default\n");
            fprintf(pf, "Flags=0x%lx\n", rex_ini_get_long(pkg,REX_PROFILE_SECTION,"Flags",0));
            { const char *ca = rex_ini_get(pkg, REX_PROFILE_SECTION, "ChildArgs", "");
              if (*ca) fprintf(pf, "ChildArgs=%s\n", ca); }
            { const char *ev = rex_ini_get(pkg, REX_PROFILE_SECTION, "Env", "");
              char dd[MAX_PATH], tmp[MAX_PATH], win[MAX_PATH];
              /* Env.<tier>= (Env.NT31, Env.NT35, Env.WIN9X, Env.NT4, Env.NT5, Env.NT51,
               * Env.NT52X64): variables for this kind of Windows only, after the common ones */
              static char evall[2048];
              { static const struct { rex_tier_t t; const char *key; } tk[] = {
                    { REX_TIER_NT31, "Env.NT31" }, { REX_TIER_NT35, "Env.NT35" }, { REX_TIER_WIN9X, "Env.WIN9X" },
                    { REX_TIER_NT4, "Env.NT4" }, { REX_TIER_NT5, "Env.NT5" }, { REX_TIER_NT51, "Env.NT51" },
                    { REX_TIER_NT52_X64, "Env.NT52X64" } };
                int ti; const char *te = "";
                for (ti = 0; ti < (int)(sizeof tk / sizeof tk[0]); ti++)
                    if (tk[ti].t == tier) te = rex_ini_get(pkg, REX_PROFILE_SECTION, tk[ti].key, "");
                if (*te && lstrlenA(ev) + lstrlenA(te) + 2 < (int)sizeof evall) {
                    lstrcpyA(evall, ev);
                    if (*ev) lstrcatA(evall, ";");
                    lstrcatA(evall, te);
                    ev = evall;
                } }
              dd[0] = 0;
              /* a long-name program on a host whose Windows drive keeps only
               * 8.3 names (NT 3.1 on FAT): its per-user data (profile, cache)
               * and temporary files go to the install drive, which does */
              GetWindowsDirectoryA(win, MAX_PATH);
              if (longnames && vol_maxname(win) < 255) {
                  wsprintfA(dd, "%c:\\REXDATA", instdir[0]);
                  CreateDirectoryA(dd, NULL);
                  wsprintfA(tmp, "%s\\TEMP", dd);
                  CreateDirectoryA(tmp, NULL);
                  logline("DATADIR", dd);
              }
              if (*ev || dd[0]) {
                  fprintf(pf, "Env=%s", ev);
                  if (dd[0]) fprintf(pf, "%sREX_DATADIR=%s;TEMP=%s;TMP=%s",
                                     *ev ? ";" : "", dd, tmp, tmp);
                  fprintf(pf, "\n");
              } }
            fclose(pf);
            logline("FILE", profile);
            fontsub_ui(rex_ini_get(pkg, REX_PROFILE_SECTION, "Env", ""));
            std_keys();
            time_zones(instdir);
        }
    }

    /* apply any runtime packs shipped with the package that match this host */
    apply_packs(instdir, tier);

    /* Prepare=1 (RetroExtender's own package): what every program needs of it
     * is prepared for this system now, not when the first program starts */
    if (rex_ini_get_bool(pkg, "Package", "Prepare", 0)) {
        char ldr[MAX_PATH];
        setup_mark(instdir, 0);
        rex_path_join(instdir, "REXLDR.EXE", ldr, MAX_PATH);
        if (GetFileAttributesA(ldr) != 0xFFFFFFFFUL) {
            rexg_end();                          /* (it has a window of its own) */
            if (wiz.w) wiz_progress("Installing", "The runtime files are being prepared for this version of Windows.");
            if (run_in_dir(instdir, "REXLDR.EXE /SETUP")) logline("PREPARED", instdir);
        }
    }
    rexg_end();

    /* icons */
    iconapp[0]=iconuni[0]=0;
    if (*iconRel) {
        rex_path_join(instdir, iconRel, iconapp, MAX_PATH);
    }
    rex_path_join(instdir, rex_ini_get(pkg, "Package", "UninstallIcon", "REXUNIN.ICO"),
                  iconuni, MAX_PATH);           /* app icon + red X           */

    /* uninstaller command */
    {
        char uninexe[MAX_PATH], unincmd[MAX_PATH];
        rex_path_join(instdir, "REXUNINS.EXE", uninexe, MAX_PATH);
        wsprintfA(unincmd, "\"%s\" \"%s\"", uninexe, logpath);

        if (shell == REX_SHELL_PROGMAN) {
            /* program group: app item + uninstall item */
            if (rex_progman_begin(group)) {
                char appcmd[MAX_PATH], pa[MAX_PATH], pu[MAX_PATH];
                char pmuncmd[MAX_PATH], unname[96];
                const char *q;
                if (*iconapp) icon_for_progman(iconapp, pa); else rex_strlcpy(pa, appexe, MAX_PATH);
                icon_for_progman(iconuni, pu);
                /* NT 3.1 starts a Program Manager item with CreateProcess,
                 * which there does not strip quotes from the program path:
                 * quote only paths that contain a space */
                q = strchr(appexe, ' ') ? "\"" : "";
                if (*appargs) wsprintfA(appcmd, "%s%s%s %s", q, appexe, q, appargs);
                else          wsprintfA(appcmd, "%s%s%s", q, appexe, q);
                q = strchr(uninexe, ' ') ? "\"" : "";
                {
                    const char *ql = strchr(logpath, ' ') ? "\"" : "";
                    wsprintfA(pmuncmd, "%s%s%s %s%s%s", q, uninexe, q, ql, logpath, ql);
                }
                wsprintfA(unname, "Uninstall %.80s", scName);
                rex_progman_additem(appcmd, scName, pa, 0);
                {   /* "<name> Compatibility": REXCFG on this program's profile */
                    char cfg[MAX_PATH], cfgcmd[MAX_PATH * 2 + 8], cfgname[96];
                    const char *qc, *qp;
                    rex_path_join(instdir, "REXCFG.EXE", cfg, MAX_PATH);
                    if (GetFileAttributesA(cfg) != 0xFFFFFFFFUL) {
                        qc = strchr(cfg, ' ') ? "\"" : ""; qp = strchr(profile, ' ') ? "\"" : "";
                        /* CfgPick=1 (RetroExtender's own package): REXCFG asks for the program */
                        if (rex_ini_get_bool(pkg, "Package", "CfgPick", 0)) wsprintfA(cfgcmd, "%s%s%s", qc, cfg, qc);
                        else wsprintfA(cfgcmd, "%s%s%s %s%s%s", qc, cfg, qc, qp, profile, qp);
                        wsprintfA(cfgname, "%.70s Compatibility", scName);
                        rex_progman_additem(cfgcmd, cfgname, *iconapp ? pa : cfg, 0);   /* (cfg has 32 bit icons too) */
                    }
                }
                rex_progman_additem(pmuncmd, unname, pu, 0);
                /* the item made last is the one that is chosen, and Enter starts it: not the uninstaller, but the
                 * program (made once more it takes its old place, "ReplaceItem") */
                rex_progman_additem(appcmd, scName, pa, 0);
                rex_progman_end();
                logline("PROGMAN", group);
            }
        } else {
            /* Explorer: Desktop shortcut (app only), a folder in the Start menu, Add/Remove entry */
            char desktop[MAX_PATH], lnk[MAX_PATH], si[MAX_PATH]; int use_old_icons = 0;
            /* icons with 32-bit colour only are drawn from Windows XP on;
             * the systems before it show the generic icon for them
             * (measured: Windows 95, the Desktop shortcut of RetroExtender's
             * own setup) - they get <name>16.ICO, like Program Manager */
            rex_strlcpy(si, *iconapp ? iconapp : appexe, MAX_PATH);
            {
                DWORD v = GetVersion();
                int old = (v & 0x80000000UL) || LOBYTE(LOWORD(v)) < 5 || (LOBYTE(LOWORD(v)) == 5 && HIBYTE(LOWORD(v)) == 0);
                if (old && *iconapp) icon_for_progman(iconapp, si);
                use_old_icons = old;
            }
            if (g_desktop && rex_desktop_dir(desktop, MAX_PATH)) {
                wsprintfA(lnk, "%s\\%s.lnk", desktop, scName);
                if (rex_make_lnk(lnk, appexe, *appargs ? appargs : NULL, instdir,
                                 si, 0, name))
                    logline("LNK", lnk);
            }
            {   /* Start menu, Programs: a folder with the three items of the
                 * Program Manager group (the folder is logged first: the
                 * uninstaller removes it when its items are gone) */
                char prog[MAX_PATH], dir[MAX_PATH], tgt[MAX_PATH], par[MAX_PATH + 4], iu[MAX_PATH];
                if (rex_programs_dir(prog, MAX_PATH) && lstrlenA(prog) + lstrlenA(group) + lstrlenA(scName) + 24 < MAX_PATH) {
                    rex_path_join(prog, group, dir, MAX_PATH);
                    if (CreateDirectoryA(dir, NULL) || GetLastError() == ERROR_ALREADY_EXISTS) logline("DIR", dir);
                    wsprintfA(lnk, "%s\\%s.lnk", dir, scName);
                    if (rex_make_lnk(lnk, appexe, *appargs ? appargs : NULL, instdir, si, 0, name)) logline("LNK", lnk);
                    rex_path_join(instdir, "REXCFG.EXE", tgt, MAX_PATH);
                    if (GetFileAttributesA(tgt) != 0xFFFFFFFFUL) {
                        wsprintfA(par, "\"%s\"", profile);
                        wsprintfA(lnk, "%s\\%.70s Compatibility.lnk", dir, scName);
                        if (rex_make_lnk(lnk, tgt, rex_ini_get_bool(pkg, "Package", "CfgPick", 0) ? NULL : par, instdir, NULL, 0, "Compatibility settings")) logline("LNK", lnk);
                    }
                    if (use_old_icons) icon_for_progman(iconuni, iu); else rex_strlcpy(iu, iconuni, MAX_PATH);
                    wsprintfA(par, "\"%s\"", logpath);
                    wsprintfA(lnk, "%s\\Uninstall %.80s.lnk", dir, scName);
                    if (rex_make_lnk(lnk, uninexe, par, instdir, iu, 0, "Removes the program and RetroExtender's files")) logline("LNK", lnk);
                }
            }
            /* Add/Remove Programs */
            {
                HKEY k; char sub[MAX_PATH];
                wsprintfA(sub, "%s%s", REGBASE, appId);
                if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, sub, 0, NULL, 0,
                                    KEY_WRITE, NULL, &k, NULL) == ERROR_SUCCESS) {
                    DWORD one = 1;
                    RegSetValueExA(k,"DisplayName",0,REG_SZ,(const BYTE*)name,lstrlenA(name)+1);
                    RegSetValueExA(k,"DisplayVersion",0,REG_SZ,(const BYTE*)ver,lstrlenA(ver)+1);
                    RegSetValueExA(k,"Publisher",0,REG_SZ,(const BYTE*)pub,lstrlenA(pub)+1);
                    RegSetValueExA(k,"InstallLocation",0,REG_SZ,(const BYTE*)instdir,lstrlenA(instdir)+1);
                    {   /* the "Change" button of Add/Remove Programs opens the compatibility settings */
                        char cfg[MAX_PATH], cfgcmd[MAX_PATH * 2 + 8];
                        rex_path_join(instdir, "REXCFG.EXE", cfg, MAX_PATH);
                        if (GetFileAttributesA(cfg) != 0xFFFFFFFFUL) {
                            wsprintfA(cfgcmd, "\"%s\" \"%s\"", cfg, profile);
                            RegSetValueExA(k,"ModifyPath",0,REG_SZ,(const BYTE*)cfgcmd,lstrlenA(cfgcmd)+1);
                        }
                    }
                    RegSetValueExA(k,"UninstallString",0,REG_SZ,(const BYTE*)unincmd,lstrlenA(unincmd)+1);
                    if (*iconapp) { const char *di = use_old_icons ? si : iconapp; RegSetValueExA(k,"DisplayIcon",0,REG_SZ,(const BYTE*)di,lstrlenA(di)+1); }
                    RegSetValueExA(k,"NoModify",0,REG_DWORD,(const BYTE*)&one,sizeof one);
                    RegSetValueExA(k,"NoRepair",0,REG_DWORD,(const BYTE*)&one,sizeof one);
                    RegCloseKey(k);
                    logline("REGKEY", sub);
                }
            }
        }
    }

    /* file associations (Associate=.swf .spl) */
    {
        const char *assoc = rex_ini_get(pkg, "Package", "Associate", "");
        const char *unless = rex_ini_get(pkg, "Package", "AssocUnless", "");
        const char *more = rex_ini_get(pkg, "Package", shell == REX_SHELL_PROGMAN ? "AssocProgman" : "AssocAlways", "");      /* whatever AssocUnless says; Program Manager's systems have their own list (three letters in File Manager) */
        char probe[MAX_PATH], *fp, all[256];
        /* AssocUnless=msiexec.exe: the files stay the system's where it has that program */
        if (*unless && SearchPathA(NULL, unless, NULL, MAX_PATH, probe, &fp)) assoc = "";
        if (lstrlenA(assoc) + lstrlenA(more) < 250) { wsprintfA(all, "%s %s", assoc, more); assoc = *more ? all : assoc; }
        {   /* AssocHelp=.chm: help files, where the system has no HH.EXE */
            static char allh[300]; const char *hh = rex_ini_get(pkg, "Package", "AssocHelp", "");
            if (*hh && !SearchPathA(NULL, "hh.exe", NULL, MAX_PATH, probe, &fp) && lstrlenA(assoc) + lstrlenA(hh) < 290) { wsprintfA(allh, "%s %s", assoc, hh); assoc = allh; }
        }
        if (*assoc) {
            typedef void (WINAPI *PFN)(LONG, UINT, LPCVOID, LPCVOID);
            HMODULE sh;
            char aa[MAX_PATH];
            expand_instdir(rex_ini_get(pkg, "Package", "AssocArgs", ""), instdir, aa, sizeof aa);
            associate(assoc, appId, name, appexe, iconapp, shell, aa);
            if ((sh = LoadLibraryA("SHELL32.DLL")) != NULL) {   /* Explorer refresh */
                PFN f = (PFN)GetProcAddress(sh, "SHChangeNotify");
                if (f) f(0x08000000L /* SHCNE_ASSOCCHANGED */, 0, NULL, NULL);
                FreeLibrary(sh);
            }
        }
    }

    close_log(logpath);
    rex_ini_free(pkg);

    wsprintfA(buf, "%s was installed to:\n%s\n\nHost: %s%s%s", name, instdir,
              rex_tier_name(tier),
              fw == FW_NEW ? "\n\nFATWIN was installed. Restart Windows: from then on FAT drives keep long file names." : "",
              g_reboot ? "\n\nA runtime component was installed. Restart Windows "
                         "before starting the application." : "");
    if (wiz.w) {
        char man[MAX_PATH], t[1024];
        wsprintfA(t, "Folder:\n%s\n\n%s%s%s", instdir,
                  shell == REX_SHELL_PROGMAN ? "The program is in its group in Program Manager." : "The program is in the Start menu.",
                  fw == FW_NEW ? "\n\nFATWIN was installed. Restart Windows: from then on FAT drives keep long file names." : "",
                  g_reboot ? "\n\nA runtime component was installed. Restart Windows before you start the program." : "");
        rex_path_join(instdir, "MANUAL.TXT", man, MAX_PATH);
        rexg_end();
        pg_last(name, t, man);
        return 0;
    }
    msg(buf);
    return 0;
}
