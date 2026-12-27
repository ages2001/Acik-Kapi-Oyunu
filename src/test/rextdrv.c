/*
 * rextdrv.c - REXTDRV.EXE : in-guest validation driver for REX packages
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Runs inside a test VM (started from the StartUp group / a logon command)
 * and drives a two-boot test of one package, writing everything it observes
 * to C:\REXT\RESULT.TXT for the host to read back from the disk image.
 *
 *   C:\REXT\REXTEST.INI
 *     [test]
 *     Package=C:\REXT\FLASH32     ; package folder (REXSETUP + REXPKG.INI)
 *     InstDir=C:\FLASH32
 *     AppId=FLASH32
 *     Run=FP32.EXE                ; relative to InstDir
 *     Args=C:\REXT\REXTEST.SWF
 *     Reboot=1                    ; restart between install and run
 *     SetupWait=15                ; minutes to wait for REXSETUP (default 15)
 *
 *   boot 1: REXSETUP /S (waited for), then the checks below, then a restart
 *           (when Reboot=1) - C:\REXT\STAGE2 marks that stage 1 is done.
 *   boot 2: the WINSIMD status check, then the application is started.
 *
 * Checks: host version/tier, installed exe, UNINST.LOG, Desktop shortcut or
 * Program Manager group, Add/Remove entry, file association, WINSIMD
 * registration and (boot 2) WINSIMD's live guard status.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "rex.h"
#include "rexini.h"
#include "rexstr.h"
#include "rexlegacy.h"

#define ROOT     "C:\\REXT"
#define RESULT   ROOT "\\RESULT.TXT"
#define STAGE2   ROOT "\\STAGE2"
#define TESTINI  ROOT "\\REXTEST.INI"

static FILE *g_out;

static void say(const char *k, const char *v)
{ if (g_out) { fprintf(g_out, "%-10s %s\r\n", k, v); fflush(g_out); } }

static int exists(const char *p) { return GetFileAttributesA(p) != 0xFFFFFFFFUL; }

static const char *yn(int b) { return b ? "yes" : "NO"; }

static int reg_str(HKEY root, const char *sub, const char *val, char *out, DWORD cb)
{
    HKEY k; DWORD t; int ok = 0;
    out[0] = 0;
    if (RegOpenKeyExA(root, sub, 0, KEY_READ, &k) == ERROR_SUCCESS) {
        if (RegQueryValueExA(k, val, NULL, &t, (LPBYTE)out, &cb) == ERROR_SUCCESS) ok = 1;
        RegCloseKey(k);
    }
    return ok;
}

static int reg_dword(HKEY root, const char *sub, const char *val, DWORD *out)
{
    HKEY k; DWORD t, cb = sizeof *out; int ok = 0;
    if (RegOpenKeyExA(root, sub, 0, KEY_READ, &k) == ERROR_SUCCESS) {
        if (RegQueryValueExA(k, val, NULL, &t, (LPBYTE)out, &cb) == ERROR_SUCCESS
            && t == REG_DWORD) ok = 1;
        RegCloseKey(k);
    }
    return ok;
}

static DWORD g_setupwait = 15;          /* minutes; SetupWait= in REXTEST.INI */
static DWORD run_wait(const char *exe, char *cmd, const char *dir)
{
    STARTUPINFOA si; PROCESS_INFORMATION pi; DWORD rc = 0xFFFFFFFFUL;
    ZeroMemory(&si, sizeof si); si.cb = sizeof si;
    /* exe as lpApplicationName: NT 3.1 does not strip quotes from cmd's argv[0] */
    if (!CreateProcessA(exe, cmd, NULL, NULL, FALSE, 0, NULL, dir, &si, &pi)) return rc;
    WaitForSingleObject(pi.hProcess, g_setupwait * 60UL * 1000UL);
    GetExitCodeProcess(pi.hProcess, &rc);
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    return rc;
}

static void winsimd_status(int is9x)
{
    char b[200];
    if (is9x) {
        HANDLE h = CreateFileA("\\\\.\\WINSIMD", 0, 0, NULL, 0, FILE_FLAG_DELETE_ON_CLOSE, NULL);
        say("WSVXDREG", yn(reg_str(HKEY_LOCAL_MACHINE,
            "System\\CurrentControlSet\\Services\\VxD\\WINSIMD", "StaticVxD", b, sizeof b)));
        if (h != INVALID_HANDLE_VALUE) {
            DWORD st[16], got = 0;
            ZeroMemory(st, sizeof st);
            if (DeviceIoControl(h, 2, NULL, 0, st, sizeof st, &got, NULL) && got >= 4) {
                wsprintfA(b, "live, %lu status bytes, word0=0x%08lx", got, st[0]);
                say("WSVXD", b);
            } else say("WSVXD", "opened, status ioctl failed");
            CloseHandle(h);
        } else say("WSVXD", "not loaded");
    } else {
        DWORD f = 0, comp = 0;
        say("WSSVC", yn(reg_str(HKEY_LOCAL_MACHINE,
            "SYSTEM\\CurrentControlSet\\Services\\winsimd", "ImagePath", b, sizeof b)
            || reg_dword(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Services\\winsimd",
                         "Start", &f)));
        if (reg_dword(HKEY_LOCAL_MACHINE,
                      "SYSTEM\\CurrentControlSet\\Services\\winsimd\\Runtime", "GuardFlags", &f)) {
            reg_dword(HKEY_LOCAL_MACHINE,
                      "SYSTEM\\CurrentControlSet\\Services\\winsimd\\Runtime", "GuardComponents", &comp);
            wsprintfA(b, "GuardFlags=0x%lx (XMM guard %s) GuardComponents=0x%lx",
                      f, ((f & 3) == 3) ? "ACTIVE" : "off", comp);
            say("WSGUARD", b);
        } else say("WSGUARD", "no Runtime key (driver not running)");
    }
}

static void reboot_now(int is9x)
{
    /* NT needs the shutdown privilege for a restart */
    if (!is9x) {
        HANDLE tok; TOKEN_PRIVILEGES tp;
        if (OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &tok)) {
            LookupPrivilegeValueA(NULL, "SeShutdownPrivilege", &tp.Privileges[0].Luid);
            tp.PrivilegeCount = 1;
            tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
            AdjustTokenPrivileges(tok, FALSE, &tp, 0, NULL, NULL);
            CloseHandle(tok);
        }
    }
    ExitWindowsEx(EWX_REBOOT, 0);
}

/* windows on screen when the wait ends: the program's own visible top-level
 * windows, and any system error box (those belong to CSRSS / the shell, and
 * carry the reason in the caption) */
static DWORD g_wpid; static int g_wown; static char g_werr[160], g_wttl[200];
static BOOL CALLBACK win_cb(HWND h, LPARAM lp)
{
    static const char *const bad[] = { "Entry Point Not Found", "Unable To Locate", "Ordinal Not Found",
        "Application Error", "Error Starting Program", "Bad Image", "Illegal Operation",
        "Unhandled exception", "Program Error", "System Error", NULL };
    char t[160]; DWORD pid = 0; int i;
    (void)lp;
    if (!IsWindowVisible(h)) return TRUE;
    t[0] = 0; GetWindowTextA(h, t, sizeof t);
    for (i = 0; bad[i]; i++)
        if (strstr(t, bad[i])) { if (!g_werr[0]) rex_strlcpy(g_werr, t, sizeof g_werr); return TRUE; }
    GetWindowThreadProcessId(h, &pid);
    if (pid == g_wpid) {
        g_wown++;
        if (t[0] && lstrlenA(g_wttl) + lstrlenA(t) + 4 < (int)sizeof g_wttl) {
            if (g_wttl[0]) lstrcatA(g_wttl, " | ");
            lstrcatA(g_wttl, t);
        }
    }
    return TRUE;
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmdline, int show)
{
    rex_ini *ini;
    const char *pkg, *inst_dir, *appid, *run, *args;
    char cmd[MAX_PATH * 2], path[MAX_PATH], b[400];
    int is9x = (GetVersion() & 0x80000000UL) != 0;
    int stage2 = exists(STAGE2);
    rex_tier_t tier = rex_detect_tier();
    (void)inst; (void)prev; (void)cmdline; (void)show;

    ini = rex_ini_load(TESTINI);
    if (!ini) return 1;
    pkg      = rex_ini_get(ini, "test", "Package", ROOT "\\PKG");
    inst_dir = rex_ini_get(ini, "test", "InstDir", "C:\\REXAPP");
    appid    = rex_ini_get(ini, "test", "AppId", "REXAPP");
    run      = rex_ini_get(ini, "test", "Run", "APP.EXE");
    args     = rex_ini_get(ini, "test", "Args", "");

    g_out = fopen(RESULT, (stage2 || exists(ROOT "\\FATWIN1")) ? "ab" : "wb");
    wsprintfA(b, "%s  GetVersion=0x%08lx  tier=%s  shell=%s", stage2 ? "boot 2" : "boot 1",
              GetVersion(), rex_tier_name(tier),
              rex_detect_shell(tier) == REX_SHELL_PROGMAN ? "Program Manager" : "Explorer");
    say("HOST", b);

    if (!stage2) {
        DWORD rc, t0;
        g_setupwait = (DWORD)rex_ini_get_long(ini, "test", "SetupWait", 15);
        t0 = GetTickCount();
        { char exe[MAX_PATH]; wsprintfA(exe, "%s\\REXSETUP.EXE", pkg);
          wsprintfA(cmd, "\"%s\" REXPKG.INI %s /S %s", exe, inst_dir,
                    rex_ini_get(ini, "test", "SetupArgs", ""));
          rc = run_wait(exe, cmd, pkg); }
        wsprintfA(b, "exit code %ld after %lu s", (long)rc, (GetTickCount() - t0) / 1000UL);
        say("REXSETUP", b);
        if (rc == 5 && !exists(ROOT "\\FATWIN1")) {
            /* Setup installed the FATWIN driver: restart, then stage 1 again */
            { FILE *m = fopen(ROOT "\\FATWIN1", "wb"); if (m) fclose(m); }
            say("FATWIN", "installed by Setup - restarting, Setup runs again");
            if (g_out) { fclose(g_out); g_out = NULL; }
            reboot_now(is9x);
            rex_ini_free(ini);
            return 0;
        }

        if (run[0] && run[1] == ':') rex_strlcpy(path, run, MAX_PATH);   /* absolute Run= */
        else rex_path_join(inst_dir, run, path, MAX_PATH);
        say("APPEXE", yn(exists(path)));
        rex_path_join(inst_dir, "UNINST.LOG", path, MAX_PATH);
        say("UNINSLOG", yn(exists(path)));
        if (g_out) {                        /* copy the log's non-FILE lines */
            FILE *l = fopen(path, "rb"); char line[512];
            if (l) {
                while (fgets(line, sizeof line, l))
                    if (strncmp(line, "FILE ", 5) && line[0] != ';') {
                        char *e = line + strlen(line);
                        while (e > line && (e[-1] == '\r' || e[-1] == '\n')) *--e = 0;
                        say("  log", line);
                    }
                fclose(l);
            }
        }
        wsprintfA(path, "Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\%s", appid);
        say("ARPENTRY", yn(reg_str(HKEY_LOCAL_MACHINE, path, "UninstallString", b, sizeof b)));
        if (b[0]) say("  uninst", b);
        reg_str(HKEY_CLASSES_ROOT, ".swf", NULL, b, sizeof b);
        say("ASSOC", b[0] ? b : "(none)");
        if (is9x || tier <= REX_TIER_NT4) winsimd_status(is9x);

        if (g_out) { fclose(g_out); g_out = NULL; }
        { FILE *m = fopen(STAGE2, "wb"); if (m) fclose(m); }
        if (rex_ini_get_bool(ini, "test", "Reboot", 1)) {
            reboot_now(is9x);
            rex_ini_free(ini);
            return 0;
        }
        g_out = fopen(RESULT, "ab");
    }

    if (is9x || tier <= REX_TIER_NT4) winsimd_status(is9x);
    {   /* Env=NAME=value[;NAME=value...] for the application */
        char env[512], *p, *q;
        rex_strlcpy(env, rex_ini_get(ini, "test", "Env", ""), sizeof env);
        for (p = env; *p; p = q) {
            char *eq;
            for (q = p; *q && *q != ';'; q++) ;
            if (*q) *q++ = 0;
            if ((eq = strchr(p, '=')) != NULL) { *eq = 0; SetEnvironmentVariableA(p, eq + 1); }
        }
    }
    if (run[0] && run[1] == ':') rex_strlcpy(path, run, MAX_PATH);   /* absolute */
    else rex_path_join(inst_dir, run, path, MAX_PATH);
    wsprintfA(cmd, "\"%s\" %s", path, args);
    {
        STARTUPINFOA si; PROCESS_INFORMATION pi;
        ZeroMemory(&si, sizeof si); si.cb = sizeof si;
        if (CreateProcessA(path, cmd, NULL, NULL, FALSE, 0, NULL, inst_dir, &si, &pi)) {
            DWORD w = WaitForSingleObject(pi.hProcess,
                          (DWORD)rex_ini_get_long(ini, "test", "Wait", 20) * 1000UL);
            DWORD rc = 0;
            if (w == WAIT_TIMEOUT) {
                /* a live process is not a working program: a loader error box
                 * ("Entry Point Not Found", ...) keeps it alive as well, so
                 * the windows on screen are reported with it */
                g_wpid = pi.dwProcessId; g_wown = 0; g_werr[0] = 0; g_wttl[0] = 0;
                EnumWindows(win_cb, 0);
                if (g_werr[0]) { wsprintfA(b, "FAILED: error box \"%s\"", g_werr); say("APPRUN", b); }
                else { wsprintfA(b, "process alive after the wait, %d visible window(s)%s%s",
                                 g_wown, g_wttl[0] ? ": " : "", g_wttl); say("APPRUN", b); }
            }
            else { GetExitCodeProcess(pi.hProcess, &rc);
                   wsprintfA(b, "exited early, code 0x%08lx", rc); say("APPRUN", b); }
            CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
        } else {
            wsprintfA(b, "CreateProcess failed, error %lu", GetLastError());
            say("APPRUN", b);
        }
    }
    say("DONE", "ok");
    if (g_out) fclose(g_out);
    rex_ini_free(ini);
    return 0;
}
