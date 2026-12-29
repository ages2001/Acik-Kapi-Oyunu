/*
 * RetroExtender - REXSHIM: a program's own kernel driver (services).
 *
 * Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 as published
 * by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
 * for more details.
 *
 * CPU-Z, GPU-Z, ImDisk and the like install a kernel driver of their own as
 * a service and start it.  Built for Windows XP and later, such a driver
 * imports kernel functions an older Windows NT lacks.  Before the service is
 * made or started here, "REXLDR /PREPSYS <driver>" binds the driver to
 * REXK.SYS, RetroExtender's kernel layer, where it needs to (src/loader/
 * rexsys.c, src/kernel/rexk.c).  Windows NT 3.x knows no "\??\" in an image
 * path: "\DosDevices\" is given instead.
 *
 * A program that is a service (Office's Source Engine, an updater, a database)
 * is started by the service controller, not by a program of RetroExtender's:
 * it is prepared when its service is made or started, "REXLDR /PREP", and its
 * command line is given as this system takes it (svccmd95).
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

static int old95(void)
{
    DWORD v = GetVersion();
    return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 6;
}
static int nt3x95(void)
{
    DWORD v = GetVersion();
    return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3;
}

static int nicmp95(const WCHAR *a, const WCHAR *b, int n)
{
    int i;
    for (i = 0; i < n; i++) {
        WCHAR x = a[i], y = b[i];
        if (x >= 'a' && x <= 'z') x = (WCHAR)(x - 32);
        if (y >= 'a' && y <= 'z') y = (WCHAR)(y - 32);
        if (x != y) return 1;
        if (!x) return 0;
    }
    return 0;
}
/* an image path as a file name: "\??\C:\x", "\DosDevices\C:\x", "\SystemRoot\x",
 * "System32\drivers\x" (relative to the Windows folder), a quoted path */
static int file_of95r(const WCHAR *img, char *out)
{
    WCHAR w[MAX_PATH]; char win[MAX_PATH]; int i = 0, j = 0;
    if (!img) return 0;
    while (img[i] == ' ') i++;
    if (img[i] == '"') i++;
    for (; img[i] && img[i] != '"' && j < MAX_PATH - 1; i++) w[j++] = img[i];
    w[j] = 0;
    if (!w[0]) return 0;
    if (w[0] == '\\' && w[1] == '?' && w[2] == '?' && w[3] == '\\') { WideCharToMultiByte(CP_ACP, 0, w + 4, -1, out, MAX_PATH, NULL, NULL); return 1; }
    if (!nicmp95(w, L"\\DosDevices\\", 12)) { WideCharToMultiByte(CP_ACP, 0, w + 12, -1, out, MAX_PATH, NULL, NULL); return 1; }
    GetWindowsDirectoryA(win, MAX_PATH);
    if (!nicmp95(w, L"\\SystemRoot\\", 12)) {
        char t[MAX_PATH]; WideCharToMultiByte(CP_ACP, 0, w + 12, -1, t, MAX_PATH, NULL, NULL);
        if (lstrlenA(win) + lstrlenA(t) + 2 >= MAX_PATH) return 0;
        lstrcpyA(out, win); lstrcatA(out, "\\"); lstrcatA(out, t); return 1;
    }
    if (w[1] == ':' || (w[0] == '\\' && w[1] == '\\')) { WideCharToMultiByte(CP_ACP, 0, w, -1, out, MAX_PATH, NULL, NULL); return 1; }
    {
        char t[MAX_PATH]; WideCharToMultiByte(CP_ACP, 0, w, -1, t, MAX_PATH, NULL, NULL);
        if (lstrlenA(win) + lstrlenA(t) + 2 >= MAX_PATH) return 0;
        lstrcpyA(out, win); lstrcatA(out, "\\"); lstrcatA(out, t); return 1;
    }
}

/* ... with one backslash between names: "C:\\TEMP\\\\x.sys" (GPU-Z 2.72 joins
 * the temporary folder, its backslash and another): Win32 takes the empty
 * name, the object manager's path does not (measured on NT 3.1: "The
 * system cannot find the path specified" when the driver starts) */
static int file_of95(const WCHAR *img, char *out)
{
    int i, k;
    if (!file_of95r(img, out)) return 0;
    for (i = k = 0; out[i]; i++) if (!(out[i] == '\\' && k > 1 && out[k - 1] == '\\')) out[k++] = out[i];
    out[k] = 0;
    return 1;
}

const char *rexsh_lfn_a(const char *in, char *out, int cap, int create);
int rexsh_lfn_active(void);
static const char *short95(const char *f, char *buf);
static int nicmpa95(const char *a, const char *b, int n);
/* A REXSETUP package (mkpkg.py --sys) carries REXLDR.EXE and REXK.SYS beside
 * REXSHIM.DLL; a program it installed is not started through REXLDR. */
static int ldr_beside95(char *out)
{
    MEMORY_BASIC_INFORMATION mbi; char *p; WIN32_FIND_DATAA fd; HANDLE h;
    if (!VirtualQuery((LPCVOID)ldr_beside95, &mbi, sizeof mbi) || !mbi.AllocationBase) return 0;
    if (!GetModuleFileNameA((HMODULE)mbi.AllocationBase, out, MAX_PATH - 12)) return 0;
    p = out + lstrlenA(out);
    while (p > out && p[-1] != '\\' && p[-1] != '/' && p[-1] != ':') p--;
    lstrcpyA(p, "REXLDR.EXE");
    h = FindFirstFileA(out, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    FindClose(h);
    return 1;
}
/* REXLDR <verb> "<file>", waited for; its exit code */
static int runldr95(const char *verb, const char *file, DWORD *code)
{
    char ldr[MAX_PATH], cmd[2 * MAX_PATH + 24]; STARTUPINFOA si; PROCESS_INFORMATION pi;
    *code = 0xFFFFFFFFUL;
    if (!GetEnvironmentVariableA("REX_LDR", ldr, MAX_PATH) && !ldr_beside95(ldr)) return 0;     /* neither started by REXLDR nor a package with REXLDR beside REXSHIM */
    wsprintfA(cmd, "\"%s\" %s \"%s\"", ldr, verb, file);
    ZeroMemory(&si, sizeof si); si.cb = sizeof si;
    if (CreateProcessA(ldr, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        WaitForSingleObject(pi.hProcess, 600000UL);                    /* (two minutes were too few for 8 MB on a slow machine: the service was made and started while its program was still being prepared, 1053) */
        GetExitCodeProcess(pi.hProcess, code);
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    }
    return 1;
}
static void prepsys95(const WCHAR *img);
static DWORD g_rc95;
void rexsh_prepsys(const WCHAR *file) { prepsys95(file); }
DWORD rexsh_prepsys_rc(const WCHAR *file) { g_rc95 = 0; prepsys95(file); return g_rc95; }                      /* shimapi159.c: a program wrote a driver into the system folder */
static void prepsys95(const WCHAR *img)
{
    char f[MAX_PATH]; DWORD code, e = GetLastError();
    if (!old95() || !file_of95(img, f)) return;
    {
        char sb[MAX_PATH]; const char *sp = short95(f, sb);
        if (sp != f) lstrcpyA(f, sp);
    }
    if (!runldr95("/PREPSYS", f, &code)) { rexsh_trace("kernel driver not prepared (no REXLDR)", f, 0, 0); return; }
    rexsh_trace("kernel driver: REXLDR /PREPSYS", f, code, 0); g_rc95 = code;
    if (code == 0) {                                  /* a second process id for REXK's calibration */
        HANDLE d = CreateFileA("\\\\.\\RexK", GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
        if (d != INVALID_HANDLE_VALUE) {
            DWORD pid = GetCurrentProcessId(), got = 0, out = 0;
            DeviceIoControl(d, 0x00222400UL /* IOCTL_REXK_CALIBRATE */, &pid, 4, &out, 4, &got, NULL);
            CloseHandle(d);
        }
    }
    SetLastError(e);
}

/* A program made for a later Windows than this one is none of this system's,
 * wherever it lies.  Files of the system folder are not changed: REXLDR
 * /SHADOW makes a prepared copy in RetroExtender's own folder (measured on NT
 * 3.51: IONUSB.EXE of Inside Out Networks' USB drivers, a service program in
 * SYSTEM32 - "CancelIo could not be located in KERNEL32.dll"). */
static int foreign95(const char *f)
{
    BYTE d[1024]; DWORD got = 0, pe, v = GetVersion(); int r = 0; HANDLE h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    if (ReadFile(h, d, sizeof d, &got, NULL) && got > 0x40 && d[0] == 'M' && d[1] == 'Z' && (pe = *(DWORD *)(d + 0x3C)) + 96 < got && !memcmp(d + pe, "PE\0\0", 4)) {
        unsigned ma = *(WORD *)(d + pe + 72), mi = *(WORD *)(d + pe + 74), hm = LOBYTE(LOWORD(v)), hn = HIBYTE(LOWORD(v));
        r = ma > hm || (ma == hm && mi > hn);
    }
    CloseHandle(h);
    return r;
}
/* f lies in the Windows folder and is made for a later Windows: a product's program among the system's (links to it: shimapi51.c) */
int rexsh_foreign_win(const char *f)
{
    char win[MAX_PATH]; int wl = (int)GetWindowsDirectoryA(win, MAX_PATH);
    return nt3x95() && wl > 0 && wl < MAX_PATH && lstrlenA(f) > wl && f[wl] == '\\' && !nicmpa95(f, win, wl) && foreign95(f);
}
static int shadow95(const char *f, char *out)                    /* out: MAX_PATH */
{
    char ldr[MAX_PATH]; const char *b; char *q; DWORD code;
    if (!runldr95("/SHADOW", f, &code)) return 0;
    rexsh_trace("service program of the system folder: REXLDR /SHADOW", f, code, 0);
    if (code || (!GetEnvironmentVariableA("REX_LDR", ldr, MAX_PATH) && !ldr_beside95(ldr))) return 0;
    for (q = ldr + lstrlenA(ldr); q > ldr && q[-1] != '\\'; q--) ;
    *q = 0;
    for (b = f + lstrlenA(f); b > f && b[-1] != '\\'; b--) ;
    if (lstrlenA(ldr) + lstrlenA(b) + 8 >= MAX_PATH) return 0;
    { char t[MAX_PATH]; wsprintfA(t, "%sSHADOW\\%s", ldr, b); lstrcpyA(out, t); }
    return GetFileAttributesA(out) != 0xFFFFFFFFUL;
}

/* The command line of a service program: the program prepared, out (2 *
 * MAX_PATH) the line as this system's service controller takes it.  1: that is
 * another one than img.  NT 3.1's knows neither the long names of RetroExtender
 * nor a quoted program (measured: Office 2007's setup made the service
 * "C:\Program Files\Common Files\Microsoft Shared\Source Engine\OSE.EXE",
 * StartService said ERROR_FILE_NOT_FOUND, and the next setup gave up there).
 * Programs of the Windows folder are the system's own business. */
static int svccmd95(const WCHAR *img, char *out)
{
    char raw[2 * MAX_PATH], x[2 * MAX_PATH], f[MAX_PATH + 4], sb[MAX_PATH], win[MAX_PATH]; const char *sp = NULL, *args; DWORD code; int i = 0, n, k, wl, v31 = nt3x95() && HIBYTE(LOWORD(GetVersion())) < 50;
    if (!img || !old95() || lstrlenW(img) >= 2 * MAX_PATH - 8 || !WideCharToMultiByte(CP_ACP, 0, img, -1, raw, sizeof raw, NULL, NULL)) return 0;
    if (raw[0] == '%' || raw[1] == '%') { n = (int)ExpandEnvironmentStringsA(raw, x, sizeof x); if (n > 0 && n < (int)sizeof x) lstrcpyA(raw, x); }
    while (raw[i] == ' ') i++;
    if (raw[i] == '"') {
        for (n = ++i; raw[n] && raw[n] != '"'; n++) ;
        if (n - i >= MAX_PATH) return 0;
        memcpy(f, raw + i, (size_t)(n - i)); f[n - i] = 0; args = raw[n] ? raw + n + 1 : raw + n;
        sp = short95(f, sb);
        if (GetFileAttributesA(sp) == 0xFFFFFFFFUL) sp = NULL;
    } else for (args = NULL, n = i; !sp; n++) {                  /* the first part of it that is a file, as CreateProcess looks for it */
        if (raw[n] && raw[n] != ' ') continue;
        if (n - i >= MAX_PATH) return 0;
        memcpy(f, raw + i, (size_t)(n - i)); f[n - i] = 0;
        for (k = 0; k < 2 && !sp; k++) {
            DWORD a; if (k) lstrcatA(f, ".exe");
            sp = short95(f, sb); a = GetFileAttributesA(sp);
            if (a == 0xFFFFFFFFUL || (a & FILE_ATTRIBUTE_DIRECTORY)) sp = NULL;
        }
        args = raw + n;
        if (!raw[n]) break;
    }
    if (!sp || sp[0] == 0 || sp[1] != ':') return 0;
    wl = (int)GetWindowsDirectoryA(win, MAX_PATH);
    if (wl > 0 && wl < MAX_PATH && lstrlenA(sp) > wl && sp[wl] == '\\' && !nicmpa95(sp, win, wl)) {
        /* the system's own: in the Windows folder itself or in SYSTEM32.  Other folders in it
         * are other people's (C:\\WINNT\\Microsoft.NET\\Framework\\v2.0.50727\\mscorsvw.exe) */
        const char *q = sp + wl + 1;
        for (n = 0; q[n] && q[n] != '\\'; n++) ;
        if (!q[n] || (n == 8 && !nicmpa95(q, "SYSTEM32", 8)) || (n == 6 && !nicmpa95(q, "SYSTEM", 6))) {
            if (!foreign95(sp) || !shadow95(sp, f)) return 0;
            sp = f; goto line;                                   /* a product's, in the system folder: the prepared copy is the service's program */
        }
    }
    if (runldr95("/PREP", sp, &code)) rexsh_trace("service program: REXLDR /PREP", sp, code, 0);
    if (sp == f && !v31) return 0;                               /* a name the system knows; it takes quotes as well */
line:
    if (lstrlenA(sp) + lstrlenA(args) >= 2 * MAX_PATH - 2) return 0;
    lstrcpyA(out, sp); lstrcatA(out, args);
    if (!lstrcmpA(out, raw)) return 0;
    rexsh_trace("service program: command line for this system", out, 0, 0);
    return 1;
}

/* NT 3.1 with RetroExtender's long names (shimapi90.c): the 8.3 path the
 * file really has - neither REXLDR nor the kernel knows the long one.
 * Measured: CPU-Z writes its driver to <CommonAppData>\CPUID Software\
 * cpu-z\<13 letters>; REXLDR /PREPSYS found no such file (exit code 1) and
 * the kernel would not have either. */
const char *rexsh_lfn_a(const char *in, char *out, int cap, int create);
int rexsh_lfn_active(void);
static const char *short95(const char *f, char *buf)
{
    if (!rexsh_lfn_active()) return f;
    return rexsh_lfn_a(f, buf, MAX_PATH, 0);
}
/* the image path for this system (nbuf: MAX_PATH + 16): on NT 3.x a file
 * with a drive letter ("\??\C:\x", "\DosDevices\C:\x", "C:\x") is given by its
 * DOS path - the 8.3 one where long names are RetroExtender's */
static const WCHAR *img95(const WCHAR *img, WCHAR *nbuf)
{
    char f[MAX_PATH], sb[MAX_PATH]; const char *sp;
    if (!img || !nt3x95()) return img;
    if (file_of95(img, f) && f[1] == ':' && ((img[0] == '\\' && (img[1] == '?' || !nicmp95(img, L"\\DosDevices\\", 12))) || img[1] == ':')) {
        sp = short95(f, sb);
        if (lstrlenA(sp) < MAX_PATH) {
            /* NT 3.1's service controller takes a DOS path (measured: "D:\A31\X.SYS"
             * started; "\DosDevices\D:\A31\X.SYS" was refused, ERROR_INVALID_NAME) */
            MultiByteToWideChar(CP_ACP, 0, sp, -1, nbuf, MAX_PATH);
            if (lstrcmpiA(sp, f)) rexsh_trace("kernel driver: image path in 8.3", sp, 0, 0);
            return nbuf;
        }
    }
    if (img[0] == '\\' && img[1] == '?' && img[2] == '?' && img[3] == '\\' && lstrlenW(img) < MAX_PATH) {
        lstrcpyW(nbuf, L"\\DosDevices\\"); lstrcatW(nbuf, img + 4);
        return nbuf;
    }
    return img;
}

static int drvcopy95(const WCHAR *img, WCHAR *nb);
/* A driver service of that name exists already - left by an earlier run
 * that did not remove it.  Its image is the copy prepared then, for the REXK
 * of that day (measured on NT 3.1: CPU-Z's service of the day before kept
 * its old driver, which then read no chipset).  The image the program now
 * installs, prepared now, becomes the service's; the earlier copy goes. */
static int nicmpa95(const char *a, const char *b, int n);
static void kimg95(const WCHAR *img, WCHAR *nb);
static void exists95(const WCHAR *n, const WCHAR *img, int copied)
{
    HKEY k; WCHAR key[300], old[MAX_PATH + 16], kn[MAX_PATH + 16]; DWORD t, sz = sizeof old - sizeof(WCHAR), one = 0, osz = sizeof one; char fo[MAX_PATH], fn[MAX_PATH];
    DWORD e = GetLastError();
    if (!nt3x95() || !n || !img || lstrlenW(n) >= 200) return;
    lstrcpyW(key, L"SYSTEM\\CurrentControlSet\\Services\\"); lstrcatW(key, n);
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, key, 0, KEY_READ | KEY_SET_VALUE, &k) != ERROR_SUCCESS) return;
    old[0] = 0;
    if (RegQueryValueExW(k, L"ImagePath", NULL, &t, (BYTE *)old, &sz) == ERROR_SUCCESS) old[sz / sizeof(WCHAR)] = 0;
    else old[0] = 0;
    RegQueryValueExW(k, L"RexCopy", NULL, &t, (BYTE *)&one, &osz);
    /* written past the service controller, the path must be the kernel's: CreateService makes one of "C:\\X.SYS", the start of a service
     * reads what stands in the registry (NT 3.51, Edgeport 3.60 over 4.06: USBD.SYS did not start any more, error 123) */
    kimg95(img, kn); if (kn[0]) img = kn;
    if (lstrcmpiW(old, img)) {
        RegSetValueExW(k, L"ImagePath", 0, REG_EXPAND_SZ, (const BYTE *)img, (DWORD)(lstrlenW(img) + 1) * sizeof(WCHAR));
        one = copied ? 1 : 0;
        RegSetValueExW(k, L"RexCopy", 0, REG_DWORD, (const BYTE *)&one, sizeof one);
        rexsh_trace("kernel driver: existing service given the new image", NULL, 0, 0);
        if (old[0] && file_of95(old, fo) && file_of95(img, fn) && lstrcmpiA(fo, fn)) {
            /* the earlier copy, if it was one of REX's (in System32\drivers) */
            char win[MAX_PATH]; int wl = (int)GetWindowsDirectoryA(win, MAX_PATH);
            if (wl > 0 && wl < MAX_PATH - 20) {
                lstrcatA(win, "\\system32\\drivers\\");
                if (!nicmpa95(fo, win, lstrlenA(win))) { SetFileAttributesA(fo, FILE_ATTRIBUTE_NORMAL); DeleteFileA(fo); }
            }
        }
    }
    RegCloseKey(k);
    SetLastError(e);
}
/* Which service is behind a handle?  Remembered when it is made or opened here
 * (a program may have asked for the right to change it only, not to read it). */
static struct { SC_HANDLE h; WCHAR n[128]; } g_sh95[64]; static int g_shn95; static CRITICAL_SECTION g_shc95; static LONG g_shi95;
static SC_HANDLE note95(SC_HANDLE h, LPCWSTR n)
{
    int i; DWORD e = GetLastError();
    if (!h || !n || lstrlenW(n) >= 128) return h;
    rexl_cs_once(&g_shi95, &g_shc95); EnterCriticalSection(&g_shc95);
    for (i = 0; i < 64 && g_sh95[i].h != h; i++) ;
    if (i == 64) i = g_shn95++ & 63;
    g_sh95[i].h = h; lstrcpyW(g_sh95[i].n, n);
    LeaveCriticalSection(&g_shc95); SetLastError(e);
    return h;
}
static SC_HANDLE notea95(SC_HANDLE h, LPCSTR n) { WCHAR w[128]; return h && n && MultiByteToWideChar(CP_ACP, 0, n, -1, w, 128) ? note95(h, w) : h; }
/* its key in the registry; NULL: the last error says why */
HKEY rexsh_svckey(SC_HANDLE s, REGSAM acc)
{
    BYTE buf[4096]; DWORD need = 0, i, n, t; QUERY_SERVICE_CONFIGW *c = (QUERY_SERVICE_CONFIGW *)buf; HKEY root, k = NULL; WCHAR key[260], v[2 * MAX_PATH], d[260]; LONG r;
    if ((r = RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services", 0, KEY_READ, &root)) != ERROR_SUCCESS) { SetLastError((DWORD)r); return NULL; }
    key[0] = 0;
    rexl_cs_once(&g_shi95, &g_shc95); EnterCriticalSection(&g_shc95);
    for (i = 0; i < 64; i++) if (s && g_sh95[i].h == s) lstrcpyW(key, g_sh95[i].n);
    LeaveCriticalSection(&g_shc95);
    if (key[0]) {
        r = RegOpenKeyExW(root, key, 0, acc, &k); RegCloseKey(root);
        if (r != ERROR_SUCCESS) { SetLastError((DWORD)r); return NULL; }
        return k;
    }
    if (!QueryServiceConfigW(s, c, sizeof buf, &need)) { DWORD e = GetLastError(); RegCloseKey(root); SetLastError(e); return NULL; }
    for (i = 0; RegEnumKeyW(root, i, key, 260) == ERROR_SUCCESS; i++) {
        if (RegOpenKeyExW(root, key, 0, KEY_READ | acc, &k) != ERROR_SUCCESS) { k = NULL; continue; }
        n = sizeof v - sizeof(WCHAR); v[0] = 0; if (RegQueryValueExW(k, L"ImagePath", NULL, &t, (BYTE *)v, &n) == ERROR_SUCCESS) v[n / sizeof(WCHAR)] = 0;
        n = sizeof d - sizeof(WCHAR); d[0] = 0; if (RegQueryValueExW(k, L"DisplayName", NULL, &t, (BYTE *)d, &n) == ERROR_SUCCESS) d[n / sizeof(WCHAR)] = 0;
        if ((!c->lpBinaryPathName || !lstrcmpiW(v, c->lpBinaryPathName)) && (!c->lpDisplayName || !lstrcmpiW(key, c->lpDisplayName) || !lstrcmpiW(d, c->lpDisplayName))) break;
        RegCloseKey(k); k = NULL;
    }
    RegCloseKey(root);
    if (!k) SetLastError(ERROR_SERVICE_DOES_NOT_EXIST);
    return k;
}
int rexsh_ldrpath(char *out) { return GetEnvironmentVariableA("REX_LDR", out, MAX_PATH) || ldr_beside95(out); }

/* The accounts LocalService and NetworkService came with Windows XP.  Before it
 * services run as LocalSystem, or as a user with a password; one asked for under
 * one of those two names becomes LocalSystem's there (measured on NT 3.1: the
 * setup of the .NET Framework 3.0 makes its font cache a service of "NT
 * AUTHORITY\\LocalService" and gave up, error 1603). */
static LPCWSTR acct95(LPCWSTR user)
{
    static const WCHAR *const none[] = { L"LocalService", L"Local Service", L"NetworkService", L"Network Service" };
    DWORD v = GetVersion(); int i, k;
    if (!user || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) > 5 || (LOBYTE(LOWORD(v)) == 5 && HIBYTE(LOWORD(v)))) return user;
    for (i = k = 0; user[i]; i++) if (user[i] == '\\') k = i + 1;
    if (!k || (user[0] | 32) != 'n' || (user[1] | 32) != 't') return user;
    for (i = 0; i < 4; i++) if (!lstrcmpiW(user + k, none[i])) { rexsh_trace("service account of Windows XP: LocalSystem", NULL, (DWORD)i, 0); return NULL; }
    return user;
}
/* SERVICE_INTERACTIVE_PROCESS came with Windows NT 3.5; NT 3.1 calls the type an invalid parameter and gives every service of the system
 * account the desktop (IONUSB.EXE of Inside Out Networks makes itself a service of type 110h) */
static DWORD type95(DWORD t) { return nt3x95() && HIBYTE(LOWORD(GetVersion())) < 50 && t != SERVICE_NO_CHANGE ? t & ~0x100UL : t; }
/* is the program of this service one RetroExtender has prepared (its original lies in _REX beside it)?  img: ImagePath */
static int prepared95(LPCWSTR img)
{
    WCHAR f[MAX_PATH + 8]; int i = 0, k, b; DWORD at;
    if (!img) return 0;
    if (*img == '"') { for (img++; img[i] && img[i] != '"'; i++) ; }
    else for (; img[i] && !((img[i] == '.') && (img[i + 1] | 32) == 'e' && (img[i + 2] | 32) == 'x' && (img[i + 3] | 32) == 'e' && (!img[i + 4] || img[i + 4] == ' ') && (i += 4)); i++) if (i > MAX_PATH) return 0;
    if (i < 4 || i > MAX_PATH - 8) return 0;
    for (b = i; b > 0 && img[b - 1] != '\\'; b--) ;
    for (k = 0; k < b; k++) f[k] = img[k];
    lstrcpyW(f + b, L"_REX\\"); for (k = b; k < i; k++) f[k + 5] = img[k];
    f[i + 5] = 0; at = GetFileAttributesW(f);
    return b && at != 0xFFFFFFFFUL && !(at & FILE_ATTRIBUTE_DIRECTORY);
}
static int preparea95(LPCSTR img) { WCHAR w[2 * MAX_PATH]; return img && MultiByteToWideChar(CP_ACP, 0, img, -1, w, 2 * MAX_PATH) && prepared95(w); }
/* What a service of today depends on: RpcSs, and with it DcomLaunch (Windows XP SP2) and RpcEptMapper (Windows 7), always there.
 * NT 3.x has RpcSs only with its networking installed, the other two never: StartService answered 1075, "the dependency service
 * does not exist or has been marked for deletion" (Chrome's updater on NT 3.51, "Startup error: 0x124fb").  What COM needs of
 * it is RetroExtender's part there (shimapi360.c), and OLE32 starts it when it is wanted.  So these three are left out where
 * the system does not have them; every other name stays.  NULL: no list; else the list, in b when it was changed. */
/* One is added: WINSIMD, where it runs.  It allows the processor's SSE instructions on Windows that does not, it starts with the
 * services and stands in no group, and a service of today that came first ended with "illegal instruction" (Chrome's updater at the
 * start of NT 3.51, Dr. Watson, 0F 57 = XORPS).  own: the service's program is one RetroExtender has prepared; nobody else's. */
static int simd95(SC_HANDLE m, LPCWSTR dep)
{
    SC_HANDLE s; SERVICE_STATUS st; int r;
    for (; dep && *dep; dep += lstrlenW(dep) + 1) if (!lstrcmpiW(dep, L"WINSIMD")) return 0;
    s = OpenServiceW(m, L"WINSIMD", SERVICE_QUERY_STATUS); if (!s) return 0;
    r = QueryServiceStatus(s, &st) && st.dwCurrentState == SERVICE_RUNNING; CloseServiceHandle(s);
    return r;
}
static LPCWSTR deps95(LPCWSTR dep, WCHAR *b, int cap, int own)
{
    static const WCHAR *const base[] = { L"RpcSs", L"DcomLaunch", L"RpcEptMapper" }; const WCHAR *p; int i, n = 0, cut = 0, add; SC_HANDLE m, s; DWORD v = GetVersion(), e = GetLastError();
    if ((!own && (!dep || !*dep)) || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) > 5) return dep;
    m = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT); if (!m) { SetLastError(e); return dep; }
    add = own && simd95(m, dep);
    for (p = dep ? dep : L""; *p; p += lstrlenW(p) + 1) {
        for (i = 0; i < 3 && lstrcmpiW(p, base[i]); i++) ;
        if (i < 3) {
            s = OpenServiceW(m, p, SERVICE_QUERY_STATUS);
            if (s) CloseServiceHandle(s); else if (GetLastError() == ERROR_SERVICE_DOES_NOT_EXIST) { cut++; continue; }
        }
        if (n + lstrlenW(p) + 12 > cap) { n = -1; break; }
        lstrcpyW(b + n, p); n += lstrlenW(p) + 1;
    }
    CloseServiceHandle(m); SetLastError(e);
    if (n < 0 || (!cut && !add)) return dep;
    if (add) { lstrcpyW(b + n, L"WINSIMD"); n += 8; rexsh_trace("the service comes after WINSIMD", NULL, 0, 0); }
    b[n] = 0; if (!n) b[1] = 0;
    if (cut) rexsh_trace("a service's dependency this Windows does not have, left out", NULL, (DWORD)cut, 0);
    return b;
}
static LPCSTR depa95(LPCSTR dep, char *b, int cap, int own)
{
    WCHAR w[1024], o[1024]; LPCWSTR r; int n;
    if (!own && (!dep || !*dep)) return dep;
    w[0] = w[1] = 0;
    if (dep && *dep) { for (n = 0; dep[n] || dep[n + 1]; n++) if (n > 1000) return dep; if (!MultiByteToWideChar(CP_ACP, 0, dep, n + 2, w, 1024)) return dep; }
    if ((r = deps95(w, o, 1024, own)) != o) return dep;
    for (n = 0; o[n] || o[n + 1]; n++) ;
    return WideCharToMultiByte(CP_ACP, 0, o, n + 2, b, cap, NULL, NULL) ? b : dep;
}
REXAPI SC_HANDLE WINAPI rex_CreateServiceW(SC_HANDLE m, LPCWSTR n, LPCWSTR dn, DWORD acc, DWORD type, DWORD start,
                                           DWORD err, LPCWSTR img, LPCWSTR grp, LPDWORD tag, LPCWSTR dep,
                                           LPCWSTR user, LPCWSTR pw)
{
    WCHAR nb[2 * MAX_PATH], db[1024]; char cl[2 * MAX_PATH];
    SC_HANDLE h; int copied = 0;
    if (type & (SERVICE_KERNEL_DRIVER | SERVICE_FILE_SYSTEM_DRIVER)) {
        prepsys95(img);
        if (drvcopy95(img, nb)) { img = nb; copied = 1; } else img = img95(img, nb);
    } else if (svccmd95(img, cl)) { MultiByteToWideChar(CP_ACP, 0, cl, -1, nb, 2 * MAX_PATH); img = nb; }
    if (user && !acct95(user)) user = pw = NULL;
    h = CreateServiceW(m, n, dn, acc, type95(type), start, err, img, grp, tag, deps95(dep, db, 1024, !(type & (SERVICE_KERNEL_DRIVER | SERVICE_FILE_SYSTEM_DRIVER)) && prepared95(img)), user, pw);
    if (!h) { DWORD e = GetLastError(); rexsh_trace("CreateService", "", type, e); SetLastError(e); }
    if (!h && GetLastError() == ERROR_SERVICE_EXISTS && (type & (SERVICE_KERNEL_DRIVER | SERVICE_FILE_SYSTEM_DRIVER)))
        exists95(n, img, copied);
    if (h && copied && n && lstrlenW(n) < 200) {
        HKEY k; WCHAR key[300]; DWORD one = 1;
        lstrcpyW(key, L"SYSTEM\\CurrentControlSet\\Services\\"); lstrcatW(key, n);
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, key, 0, KEY_SET_VALUE, &k) == ERROR_SUCCESS) {
            RegSetValueExW(k, L"RexCopy", 0, REG_DWORD, (const BYTE *)&one, sizeof one); RegCloseKey(k);
        }
    }
    return note95(h, n);
}
REXAPI SC_HANDLE WINAPI rex_CreateServiceA(SC_HANDLE m, LPCSTR n, LPCSTR dn, DWORD acc, DWORD type, DWORD start,
                                           DWORD err, LPCSTR img, LPCSTR grp, LPDWORD tag, LPCSTR dep,
                                           LPCSTR user, LPCSTR pw)
{
    char ab[2 * MAX_PATH], db[1100]; SC_HANDLE h; int copied = 0;
    if (!(type & (SERVICE_KERNEL_DRIVER | SERVICE_FILE_SYSTEM_DRIVER)) && img) {
        WCHAR w[2 * MAX_PATH];
        if (MultiByteToWideChar(CP_ACP, 0, img, -1, w, 2 * MAX_PATH) && svccmd95(w, ab)) img = ab;
    } else if (img) {
        WCHAR w[MAX_PATH + 16], nb[MAX_PATH + 16]; const WCHAR *r;
        MultiByteToWideChar(CP_ACP, 0, img, -1, w, MAX_PATH);
        prepsys95(w);
        copied = drvcopy95(w, nb);
        r = copied ? nb : img95(w, nb);
        if (r == nb) { WideCharToMultiByte(CP_ACP, 0, nb, -1, ab, sizeof ab, NULL, NULL); img = ab; }
    }
    if (user) { WCHAR u[260]; if (MultiByteToWideChar(CP_ACP, 0, user, -1, u, 260) && !acct95(u)) user = pw = NULL; }
    h = CreateServiceA(m, n, dn, acc, type95(type), start, err, img, grp, tag, depa95(dep, db, sizeof db, !(type & (SERVICE_KERNEL_DRIVER | SERVICE_FILE_SYSTEM_DRIVER)) && preparea95(img)), user, pw);
    if (!h) { DWORD e = GetLastError(); rexsh_trace("CreateService", n, type, e); SetLastError(e); }
    if (!h && GetLastError() == ERROR_SERVICE_EXISTS && img && n && (type & (SERVICE_KERNEL_DRIVER | SERVICE_FILE_SYSTEM_DRIVER))) {
        WCHAR wn[260], wi[MAX_PATH + 16]; DWORD e = GetLastError();
        if (MultiByteToWideChar(CP_ACP, 0, n, -1, wn, 260) && MultiByteToWideChar(CP_ACP, 0, img, -1, wi, MAX_PATH + 16)) exists95(wn, wi, copied);
        SetLastError(e);
    }
    return notea95(h, n);
}

/* StartService of an existing driver service: its image is prepared first
 * (a program that keeps its service installed, or one installed before) */
static int nicmpa95(const char *a, const char *b, int n);
/* NT 3.x's kernel loads a driver from the Windows folder (measured on NT 3.1:
 * "\SystemRoot\..." loads; GPU-Z 2.72's C:\TEMP\GPU-Z-v8.sys did not, as
 * "C:\..." - "invalid name" - nor as "\DosDevices\C:\..." - "path not
 * found").  A driver elsewhere is copied into System32\drivers under its own
 * (8.3) name; nb gets "System32\drivers\NAME", and the service key RexCopy = 1
 * (DeleteService removes the copy).  0: not needed (inside the Windows
 * folder, not NT 3.x) or not possible. */
static int drvcopy95(const WCHAR *img, WCHAR *nb)
{
    char f[MAX_PATH], sb[MAX_PATH], win[MAX_PATH], dst[MAX_PATH]; const char *sp, *b; int wl, i;
    if (!nt3x95() || !img || !file_of95(img, f) || f[1] != ':') return 0;
    sp = short95(f, sb);
    wl = (int)GetWindowsDirectoryA(win, MAX_PATH);
    if (wl <= 0 || wl >= MAX_PATH - 40) return 0;
    if (win[wl - 1] == '\\') win[--wl] = 0;
    if (lstrlenA(sp) > wl && sp[wl] == '\\' && !nicmpa95(sp, win, wl)) return 0;
    for (b = sp + lstrlenA(sp); b > sp && b[-1] != '\\' && b[-1] != ':'; b--) ;
    if (!*b || lstrlenA(b) > 12) return 0;
    wsprintfA(dst, "%s\\system32\\drivers\\%s", win, b);
    SetFileAttributesA(dst, FILE_ATTRIBUTE_NORMAL);
    if (!CopyFileA(sp, dst, FALSE)) { rexsh_trace("kernel driver: copy into System32\\drivers failed", dst, GetLastError(), 0); return 0; }
    {   /* its original beside it in _REX, as REXLDR /PREPSYS keeps one: a
         * later REXK has it prepared again from there (rexsys.c) */
        char o[MAX_PATH], k[MAX_PATH]; int dl = (int)(b - sp);
        if (dl > 0 && dl + 5 + lstrlenA(b) < MAX_PATH) {
            memcpy(o, sp, (size_t)dl); o[dl] = 0;     /* (no lstrcpynA on NT 3.1) */
            lstrcatA(o, "_REX\\"); lstrcatA(o, b);
            if (GetFileAttributesA(o) == 0xFFFFFFFFUL) lstrcpyA(o, sp);   /* not prepared there: it is the original */
            wsprintfA(k, "%s\\system32\\drivers\\_REX", win); CreateDirectoryA(k, NULL);
            lstrcatA(k, "\\"); lstrcatA(k, b);
            CopyFileA(o, k, FALSE);
        }
    }
    lstrcpyW(nb, L"System32\\drivers\\");
    i = lstrlenW(nb);
    MultiByteToWideChar(CP_ACP, 0, b, -1, nb + i, 16);
    rexsh_trace("kernel driver: copied into System32\\drivers", dst, 0, 0);
    return 1;
}
static int nicmpa95(const char *a, const char *b, int n)
{
    int i;
    for (i = 0; i < n; i++) {
        int x = (unsigned char)a[i], y = (unsigned char)b[i];
        if (x >= 'a' && x <= 'z') x -= 32;
        if (y >= 'a' && y <= 'z') y -= 32;
        if (x != y) return x - y;
        if (!x) return 0;
    }
    return 0;
}
static void kimg95(const WCHAR *img, WCHAR *nb);
/* the service key whose ImagePath is old: ImagePath = nw */
static void svckey95(const WCHAR *old, const WCHAR *nw, int copy)
{
    HKEY root, k; WCHAR key[260], v[MAX_PATH + 16]; DWORD i, n, t;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services", 0, KEY_READ, &root) != ERROR_SUCCESS) return;
    for (i = 0; RegEnumKeyW(root, i, key, 260) == ERROR_SUCCESS; i++) {
        if (RegOpenKeyExW(root, key, 0, KEY_READ | KEY_SET_VALUE, &k) != ERROR_SUCCESS) continue;
        n = sizeof v - sizeof(WCHAR);
        if (RegQueryValueExW(k, L"ImagePath", NULL, &t, (BYTE *)v, &n) == ERROR_SUCCESS) {
            char fo[MAX_PATH], fv[MAX_PATH];
            v[n / sizeof(WCHAR)] = 0;
            if (!lstrcmpiW(v, old) || (file_of95(v, fv) && file_of95(old, fo) && !lstrcmpiA(fv, fo))) {
                RegSetValueExW(k, L"ImagePath", 0, REG_EXPAND_SZ, (const BYTE *)nw, (DWORD)(lstrlenW(nw) + 1) * sizeof(WCHAR));
                if (copy) { DWORD one = 1; RegSetValueExW(k, L"RexCopy", 0, REG_DWORD, (const BYTE *)&one, sizeof one); }
                rexsh_trace("service image path set", NULL, 0, 0);
                RegCloseKey(k);
                break;
            }
        }
        RegCloseKey(k);
    }
    RegCloseKey(root);
}
REXAPI BOOL WINAPI rex_ChangeServiceConfigW(SC_HANDLE s, DWORD type, DWORD start, DWORD err, LPCWSTR img, LPCWSTR grp, LPDWORD tag, LPCWSTR dep, LPCWSTR user, LPCWSTR pw, LPCWSTR dn);
static void start95(SC_HANDLE s)
{
    BYTE buf[2048]; DWORD need = 0; QUERY_SERVICE_CONFIGW *c = (QUERY_SERVICE_CONFIGW *)buf;
    if (!old95()) return;
    if (QueryServiceConfigW(s, c, sizeof buf, &need) &&
        (c->dwServiceType & (SERVICE_KERNEL_DRIVER | SERVICE_FILE_SYSTEM_DRIVER)) && c->lpBinaryPathName) {
        prepsys95(c->lpBinaryPathName);
        if (nt3x95() && c->lpBinaryPathName[0] == '\\' && c->lpBinaryPathName[1] == '?' && c->lpBinaryPathName[2] == '?') {
            WCHAR nb[MAX_PATH + 16];
            img95(c->lpBinaryPathName, nb);
            rex_ChangeServiceConfigW(s, SERVICE_NO_CHANGE, SERVICE_NO_CHANGE, SERVICE_NO_CHANGE, nb, NULL, NULL, NULL, NULL, NULL, NULL);
        } else if (nt3x95()) {
            /* a path the service controller cannot pass on (an empty name in it):
             * the service's key gets the one img95 makes - in the registry, as
             * NT 3.1's ChangeServiceConfigW ends the service controller (measured) */
            WCHAR kb[MAX_PATH + 16];
            if (drvcopy95(c->lpBinaryPathName, kb)) svckey95(c->lpBinaryPathName, kb, 1);
        }
    }
}

/* A service program whose service was made before RetroExtender looked after
 * them, or before its file was there: prepared, and its command line set right
 * in the service's key, when somebody opens the service to start it. */
#define W32SVC95 (SERVICE_WIN32_OWN_PROCESS | SERVICE_WIN32_SHARE_PROCESS)
static void svcfix95(const WCHAR *name)
{
    static WCHAR done[8][64]; static int nd; HKEY k; WCHAR key[300], v[2 * MAX_PATH], w[2 * MAX_PATH]; char cl[2 * MAX_PATH]; DWORD t, type = 0, n, e = GetLastError(); int i;
    if (!name || lstrlenW(name) >= 200) return;
    if (lstrlenW(name) < 64) { for (i = 0; i < 8; i++) if (!lstrcmpiW(done[i], name)) return; i = nd++ & 7; lstrcpyW(done[i], name); }   /* once in a process */
    lstrcpyW(key, L"SYSTEM\\CurrentControlSet\\Services\\"); lstrcatW(key, name);
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, key, 0, KEY_READ | KEY_SET_VALUE, &k) == ERROR_SUCCESS) {
        n = sizeof type;
        if (RegQueryValueExW(k, L"Type", NULL, &t, (BYTE *)&type, &n) == ERROR_SUCCESS && (type & W32SVC95)) {
            n = sizeof v - sizeof(WCHAR);
            if (RegQueryValueExW(k, L"ImagePath", NULL, &t, (BYTE *)v, &n) == ERROR_SUCCESS) {
                v[n / sizeof(WCHAR)] = 0;
                if (svccmd95(v, cl) && MultiByteToWideChar(CP_ACP, 0, cl, -1, w, 2 * MAX_PATH))
                    RegSetValueExW(k, L"ImagePath", 0, REG_EXPAND_SZ, (const BYTE *)w, (DWORD)(lstrlenW(w) + 1) * sizeof(WCHAR));
            }
        }
        RegCloseKey(k);
    }
    SetLastError(e);
}
#define STARTS95(acc) (((acc) & (SERVICE_START | GENERIC_EXECUTE | GENERIC_ALL | MAXIMUM_ALLOWED)) != 0)
SC_HANDLE rexsh_rpcss_open(SC_HANDLE h, const WCHAR *n); int rexsh_rpcss_start(SC_HANDLE h, BOOL *r);      /* shimapi360.c: "RpcSs" on NT 3.1 */
REXAPI SC_HANDLE WINAPI rex_OpenServiceW(SC_HANDLE m, LPCWSTR n, DWORD acc) { if (GetVersion() & 0x80000000UL) return rexsh_rpcss_open(NULL, n); /* (9x: OpenServiceW is REXUNI's, and that one asks here) */ if (old95() && STARTS95(acc)) svcfix95(n); return note95(rexsh_rpcss_open(OpenServiceW(m, n, acc), n), n); }
REXAPI SC_HANDLE WINAPI rex_OpenServiceA(SC_HANDLE m, LPCSTR n, DWORD acc)
{ WCHAR w[260]; SC_HANDLE h; if (!n || !MultiByteToWideChar(CP_ACP, 0, n, -1, w, 260)) w[0] = 0; if (old95() && STARTS95(acc) && w[0]) svcfix95(w); h = OpenServiceA(m, n, acc); return notea95(rexsh_rpcss_open(h, w), n); }

/* ChangeServiceConfig on NT 3.1: the system's own ends the service controller
 * (measured by shimapi98.c: the call hung, SCREG.EXE wrote to address 0, every
 * later service call failed).  The values go into the service's key, where the
 * controller takes the program and its account from when it starts a service;
 * the way it starts and what it depends on count from the next start of
 * Windows.  The key is the one with this program and this name. */
static int v31_95(void) { return nt3x95() && HIBYTE(LOWORD(GetVersion())) < 50; }
static BOOL chgcfg95(SC_HANDLE s, DWORD type, DWORD start, DWORD err, LPCWSTR img, LPCWSTR grp, LPCWSTR dep, LPCWSTR user, LPCWSTR dn)
{
    DWORD n; HKEY k = rexsh_svckey(s, KEY_SET_VALUE);
    if (!k) return FALSE;
#define TXT95(name, ty, val) RegSetValueExW(k, name, 0, ty, (const BYTE *)(val), (DWORD)(lstrlenW(val) + 1) * sizeof(WCHAR))
    if (type != SERVICE_NO_CHANGE) RegSetValueExW(k, L"Type", 0, REG_DWORD, (const BYTE *)&type, 4);
    if (start != SERVICE_NO_CHANGE) RegSetValueExW(k, L"Start", 0, REG_DWORD, (const BYTE *)&start, 4);
    if (err != SERVICE_NO_CHANGE) RegSetValueExW(k, L"ErrorControl", 0, REG_DWORD, (const BYTE *)&err, 4);
    if (img) TXT95(L"ImagePath", REG_EXPAND_SZ, img);
    if (grp) TXT95(L"Group", REG_SZ, grp);
    if (user) TXT95(L"ObjectName", REG_SZ, user);
    if (dn) TXT95(L"DisplayName", REG_SZ, dn);
    if (dep) { for (n = 0; dep[n] || dep[n + 1]; n++) if (n > 4000) break; RegSetValueExW(k, L"DependOnService", 0, REG_MULTI_SZ, (const BYTE *)dep, (n + 2) * sizeof(WCHAR)); }
#undef TXT95
    RegCloseKey(k);
    rexsh_trace("ChangeServiceConfig: written into the service's key", NULL, start, 0);
    return TRUE;
}
REXAPI BOOL WINAPI rex_ChangeServiceConfigW(SC_HANDLE s, DWORD type, DWORD start, DWORD err, LPCWSTR img, LPCWSTR grp, LPDWORD tag, LPCWSTR dep, LPCWSTR user, LPCWSTR pw, LPCWSTR dn)
{
    char cl[2 * MAX_PATH]; WCHAR w[2 * MAX_PATH], db[1024];
    if (img && !(type != SERVICE_NO_CHANGE && (type & (SERVICE_KERNEL_DRIVER | SERVICE_FILE_SYSTEM_DRIVER))) && svccmd95(img, cl) && MultiByteToWideChar(CP_ACP, 0, cl, -1, w, 2 * MAX_PATH)) img = w;
    if (dep) dep = deps95(dep, db, 1024, prepared95(img));                     /* (NULL: they stay as they are) */
    if (user && !acct95(user)) { user = L"LocalSystem"; pw = v31_95() ? NULL : L""; }
    if (!v31_95()) return ChangeServiceConfigW(s, type, start, err, img, grp, tag, dep, user, pw, dn);
    type = type95(type);
    if (pw && *pw) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }        /* (the account's password is the controller's secret) */
    if (tag) *tag = 0;
    return chgcfg95(s, type, start, err, img, grp, dep, user, dn);
}
static WCHAR *wide95(LPCSTR a, WCHAR *b, int cap) { return a && MultiByteToWideChar(CP_ACP, 0, a, -1, b, cap) ? b : NULL; }
REXAPI BOOL WINAPI rex_ChangeServiceConfigA(SC_HANDLE s, DWORD type, DWORD start, DWORD err, LPCSTR img, LPCSTR grp, LPDWORD tag, LPCSTR dep, LPCSTR user, LPCSTR pw, LPCSTR dn)
{
    WCHAR wi[2 * MAX_PATH], wg[260], wu[260], wn[260], wp[260], wd[1024]; const WCHAR *d = NULL;
    if (dep) { int n; for (n = 0; dep[n] || dep[n + 1]; n++) if (n > 1000) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; } if (MultiByteToWideChar(CP_ACP, 0, dep, n + 2, wd, 1024)) d = wd; }
    return rex_ChangeServiceConfigW(s, type, start, err, wide95(img, wi, 2 * MAX_PATH), wide95(grp, wg, 260), tag, d, wide95(user, wu, 260), wide95(pw, wp, 260), wide95(dn, wn, 260));
}
void rexsh_drvright_tell(void);                                  /* shimapi490.c */
/* Before a service is started: what it depends on is put in order (deps95) - if its program is one RetroExtender has prepared;
 * nobody else's entry is touched.  Many a service was made without RetroExtender, by an older one, or before its program was
 * prepared, and a set-up leaves an entry alone that looks right to it: StartService said 1075 (NT 3.51, Chrome's updater), or the
 * service ran before WINSIMD at the next start of Windows.  NT 3.1's controller reads the list at its next start only. */
static void order95(SC_HANDLE s)
{
    BYTE buf[4096]; QUERY_SERVICE_CONFIGW *c = (QUERY_SERVICE_CONFIGW *)buf; WCHAR name[128], db[1024]; DWORD need, i, e = GetLastError(); SC_HANDLE m, h; int r = 0;
    if (!old95()) return;
    name[0] = 0; rexl_cs_once(&g_shi95, &g_shc95); EnterCriticalSection(&g_shc95);
    for (i = 0; i < 64; i++) if (s && g_sh95[i].h == s) lstrcpyW(name, g_sh95[i].n);
    LeaveCriticalSection(&g_shc95);
    m = name[0] ? OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT) : NULL;
    if (m) {
        h = OpenServiceW(m, name, SERVICE_QUERY_CONFIG | SERVICE_CHANGE_CONFIG);       /* (an ordinary user may not: it stays) */
        if (h) {
            if (QueryServiceConfigW(h, c, sizeof buf, &need) && !(c->dwServiceType & (SERVICE_KERNEL_DRIVER | SERVICE_FILE_SYSTEM_DRIVER)) && prepared95(c->lpBinaryPathName) &&
                deps95(c->lpDependencies, db, 1024, 1) == db) {
                r = rex_ChangeServiceConfigW(h, SERVICE_NO_CHANGE, SERVICE_NO_CHANGE, SERVICE_NO_CHANGE, NULL, NULL, NULL, db, NULL, NULL, NULL);
                rexsh_trace("what a service depends on, put in order", NULL, (DWORD)r, GetLastError());
            }
            CloseServiceHandle(h);
        }
        CloseServiceHandle(m);
    }
    SetLastError(e);
}
REXAPI BOOL WINAPI rex_StartServiceW(SC_HANDLE s, DWORD n, LPCWSTR *a)
{
    BOOL r;
    if (rexsh_rpcss_start(s, &r)) return r;
    start95(s);
    order95(s);
    r = StartServiceW(s, n, a);
    if (old95()) { DWORD e = GetLastError(); rexsh_trace("StartService", NULL, (DWORD)r, e); if (r) rexsh_drvright_tell(); SetLastError(e); }
    return r;
}
REXAPI BOOL WINAPI rex_StartServiceA(SC_HANDLE s, DWORD n, LPCSTR *a)
{
    BOOL r;
    if (rexsh_rpcss_start(s, &r)) return r;
    start95(s);
    order95(s);
    r = StartServiceA(s, n, a);
    if (old95()) { DWORD e = GetLastError(); rexsh_trace("StartService", NULL, (DWORD)r, e); if (r) rexsh_drvright_tell(); SetLastError(e); }
    return r;
}

/* NtLoadDriver("\Registry\Machine\System\CurrentControlSet\Services\X"):
 * Process Explorer writes the service key itself and loads its driver this
 * way, with no service controller (measured: PROCEXP152.SYS, ImagePath
 * "\??\C:\...").  The image is prepared like a service's, and on NT 3.x the
 * key gets an image path that kernel can open: "\SystemRoot\..." inside the
 * Windows folder, "\DosDevices\X:\..." elsewhere, in 8.3 where the long
 * names are RetroExtender's. */
typedef struct { USHORT Length, MaximumLength; PWSTR Buffer; } RX95_USTR;
/* for REXSHIM's INF installation (shimapi98.c): a service's image prepared,
 * and the image path the service controller of this system takes */
void rexsh_prepsys_w(const WCHAR *img) { prepsys95(img); }
const WCHAR *rexsh_svcimg_w(const WCHAR *img, WCHAR *nbuf) { return img95(img, nbuf); }
static void kimg95(const WCHAR *img, WCHAR *nb);
/* ... and the form NT 3.x's kernel opens itself ("\\SystemRoot\\..."): a driver key written directly */
void rexsh_kimg_w(const WCHAR *img, WCHAR *nb) { kimg95(img, nb); }
static void kimg95(const WCHAR *img, WCHAR *nb)
{
    char f[MAX_PATH], sb[MAX_PATH], sb2[MAX_PATH], win[MAX_PATH]; const char *sp; int wl;
    nb[0] = 0;
    if (!file_of95(img, f) || f[1] != ':') return;
    sp = short95(f, sb);
    wl = (int)GetWindowsDirectoryA(win, MAX_PATH);
    if (wl > 0 && wl < MAX_PATH && win[wl - 1] == '\\') win[--wl] = 0;
    { int q; for (q = 0; q < wl && sp[q]; q++) sb2[q] = sp[q]; sb2[q] = 0; }
    if (wl > 0 && lstrlenA(sp) > wl && !lstrcmpiA(sb2, win) && sp[wl] == '\\') {
        lstrcpyW(nb, L"\\SystemRoot");
        MultiByteToWideChar(CP_ACP, 0, sp + wl, -1, nb + 11, MAX_PATH);
    } else {
        lstrcpyW(nb, L"\\DosDevices\\");
        MultiByteToWideChar(CP_ACP, 0, sp, -1, nb + 12, MAX_PATH);
    }
}
/* for the trace of a refused NtLoadDriver: the privileges of the caller's
 * token as a bit mask by LUID (SeLoadDriverPrivilege is 10); *en gets the
 * enabled ones.  0xFFFFFFFF: the token could not be read */
static DWORD priv95(DWORD *en)
{
    HANDLE t; BYTE b[1024]; DWORD n = 0, i, r = 0xFFFFFFFFUL; TOKEN_PRIVILEGES *tp = (TOKEN_PRIVILEGES *)b;
    *en = 0;
    if (!OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &t) && !OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t))
        return r;
    if (GetTokenInformation(t, TokenPrivileges, b, sizeof b, &n)) {
        r = 0;
        for (i = 0; i < tp->PrivilegeCount; i++)
            if (tp->Privileges[i].Luid.LowPart < 32 && !tp->Privileges[i].Luid.HighPart) {
                r |= 1UL << tp->Privileges[i].Luid.LowPart;
                if (tp->Privileges[i].Attributes & SE_PRIVILEGE_ENABLED) *en |= 1UL << tp->Privileges[i].Luid.LowPart;
            }
    }
    CloseHandle(t);
    return r;
}
/* The caller's token has no SeLoadDriverPrivilege (measured on NT 3.1: an
 * administrator's token lacks it there, LUID 10 missing; Windows XP gives it
 * to administrators): the service controller, which runs as the system, loads
 * the driver instead - for a user allowed to create and start services, as an
 * administrator is.  The key the program wrote is the service's; the service
 * controller learns of it by CreateService (it reads the keys only when
 * Windows starts) with the image as it takes it (img95). */
static WCHAR *svcname95(const RX95_USTR *svc, WCHAR *out)
{
    int n = svc->Length / 2, i = n;
    while (i > 0 && svc->Buffer[i - 1] != '\\') i--;
    if (n - i <= 0 || n - i >= 256) return NULL;
    { int q; for (q = 0; q < n - i; q++) out[q] = svc->Buffer[i + q]; out[n - i] = 0; }
    return out;
}
static LONG scm_load95(const RX95_USTR *svc, const WCHAR *img)
{
    WCHAR name[256], nb[MAX_PATH + 16]; SC_HANDLE m, h; LONG st = (LONG)0xC0000061L; DWORD e;
    if (!svcname95(svc, name)) return st;
    m = OpenSCManagerW(NULL, NULL, SC_MANAGER_CREATE_SERVICE | SC_MANAGER_CONNECT);
    if (!m) { rexsh_trace("kernel driver: service controller refused", "", GetLastError(), 0); return st; }
    h = OpenServiceW(m, name, SERVICE_START | SERVICE_CHANGE_CONFIG | SERVICE_QUERY_STATUS);
    if (h && img) rex_ChangeServiceConfigW(h, SERVICE_KERNEL_DRIVER, SERVICE_DEMAND_START, SERVICE_ERROR_NORMAL,
                                       img95(img, nb), NULL, NULL, NULL, NULL, NULL, NULL);
    if (!h && img)
        h = CreateServiceW(m, name, name, SERVICE_START | SERVICE_CHANGE_CONFIG | SERVICE_QUERY_STATUS,
                           SERVICE_KERNEL_DRIVER, SERVICE_DEMAND_START, SERVICE_ERROR_NORMAL, img95(img, nb),
                           NULL, NULL, NULL, NULL, NULL);
    if (h) {
        if (StartServiceW(h, 0, NULL)) st = 0;
        else if ((e = GetLastError()) == ERROR_SERVICE_ALREADY_RUNNING) st = (LONG)0xC000010EL;   /* STATUS_IMAGE_ALREADY_LOADED */
        else rexsh_trace("kernel driver: StartService", "", e, 0);
        CloseServiceHandle(h);
    } else rexsh_trace("kernel driver: CreateService", "", GetLastError(), 0);
    CloseServiceHandle(m);
    return st;
}
REXAPI LONG WINAPI rex_NtLoadDriver(RX95_USTR *svc)
{
    typedef LONG (WINAPI *F)(RX95_USTR *);
    F f = (F)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtLoadDriver");
    WCHAR img[MAX_PATH + 16]; int have = 0;
    if (!f) return (LONG)0xC0000002L;                   /* STATUS_NOT_IMPLEMENTED */
    if (old95() && svc && svc->Buffer && svc->Length / 2 < 300) {
        WCHAR k[320]; const WCHAR *name; int n = svc->Length / 2;
        HKEY h; DWORD t = 0, sz; WCHAR nb[MAX_PATH + 16];
        static const WCHAR pre[] = L"\\Registry\\Machine\\";
        { int q; for (q = 0; q < n; q++) k[q] = svc->Buffer[q]; k[n] = 0; }
        if (!nicmp95(k, pre, 18)) {
            name = k + 18;
            if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, name, 0, KEY_QUERY_VALUE | KEY_SET_VALUE, &h) == ERROR_SUCCESS) {
                sz = sizeof img - 2 * sizeof(WCHAR);
                if (RegQueryValueExW(h, L"ImagePath", NULL, &t, (LPBYTE)img, &sz) == ERROR_SUCCESS &&
                    (t == REG_SZ || t == REG_EXPAND_SZ)) {
                    img[sz / 2] = 0;
                    have = 1;
                    prepsys95(img);
                    if (nt3x95()) {
                        kimg95(img, nb);
                        if (nb[0] && lstrcmpiW(nb, img)) {
                            char a[MAX_PATH + 16];
                            RegSetValueExW(h, L"ImagePath", 0, t, (const BYTE *)nb, (DWORD)(lstrlenW(nb) + 1) * 2);
                            WideCharToMultiByte(CP_ACP, 0, nb, -1, a, sizeof a, NULL, NULL);
                            rexsh_trace("kernel driver: NtLoadDriver image path", a, 0, 0);
                        }
                    }
                }
                RegCloseKey(h);
            }
        }
    }
    {
        LONG st = f(svc);
        char a[320]; WideCharToMultiByte(CP_ACP, 0, svc && svc->Buffer ? svc->Buffer : L"", svc ? svc->Length / 2 : 0, a, 300, NULL, NULL);
        a[svc && svc->Length / 2 < 300 ? svc->Length / 2 : 0] = 0;
        rexsh_trace("kernel driver: NtLoadDriver", a, (DWORD)st, 0);
        if (st == (LONG)0xC0000061L && old95() && svc && svc->Buffer) {   /* STATUS_PRIVILEGE_NOT_HELD */
            DWORD en, hv = priv95(&en);
            rexsh_trace("kernel driver: privileges held / enabled (bits by LUID; load driver = 10)", "", hv, en);
            st = scm_load95(svc, have ? img : NULL);
            rexsh_trace("kernel driver: loaded by the service controller", a, (DWORD)st, 0);
        }
        return st;
    }
}

/* NtUnloadDriver of a driver the service controller loaded (above) */
REXAPI LONG WINAPI rex_NtUnloadDriver(RX95_USTR *svc)
{
    typedef LONG (WINAPI *F)(RX95_USTR *);
    F f = (F)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtUnloadDriver");
    LONG st;
    if (!f) return (LONG)0xC0000002L;
    st = f(svc);
    if (st == (LONG)0xC0000061L && old95() && svc && svc->Buffer) {
        WCHAR name[256]; SC_HANDLE m, h; SERVICE_STATUS ss;
        if (svcname95(svc, name) && (m = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT)) != NULL) {
            if ((h = OpenServiceW(m, name, SERVICE_STOP)) != NULL) {
                if (ControlService(h, SERVICE_CONTROL_STOP, &ss)) st = 0;
                CloseServiceHandle(h);
            }
            CloseServiceHandle(m);
        }
        rexsh_trace("kernel driver: stopped by the service controller", "", (DWORD)st, 0);
    }
    return st;
}

int rexsh_svc_override(const char *name)
{
    if (!old95()) return 0;
    return !rexl_ncmp(name, "CreateServiceW") || !rexl_ncmp(name, "CreateServiceA") ||
           !rexl_ncmp(name, "StartServiceW") || !rexl_ncmp(name, "StartServiceA") || !rexl_ncmp(name, "NtLoadDriver") || !rexl_ncmp(name, "NtUnloadDriver") ||
           !rexl_ncmp(name, "OpenServiceW") || !rexl_ncmp(name, "OpenServiceA") || ((v31_95() || LOWORD(GetVersion()) == 5 || (BYTE)GetVersion() < 5) && (!rexl_ncmp(name, "ChangeServiceConfigW") || !rexl_ncmp(name, "ChangeServiceConfigA"))) ||
           ((BYTE)GetVersion() < 5 && (!rexl_ncmp(name, "StartServiceCtrlDispatcherW") || !rexl_ncmp(name, "StartServiceCtrlDispatcherA") ||
                                       !rexl_ncmp(name, "RegisterServiceCtrlHandlerW") || !rexl_ncmp(name, "RegisterServiceCtrlHandlerA") || !rexl_ncmp(name, "SetServiceStatus") || !rexl_ncmp(name, "DeleteService") ||
                                      !rexl_ncmp(name, "FormatMessageW") || !rexl_ncmp(name, "FormatMessageA")));
}

/* DeleteService: a driver REXSHIM copied into System32\drivers (drvcopy95)
 * goes with its service */
REXAPI BOOL WINAPI rex_DeleteService(SC_HANDLE s)
{
    BYTE buf[2048]; DWORD need = 0; QUERY_SERVICE_CONFIGW *c = (QUERY_SERVICE_CONFIGW *)buf; char f[MAX_PATH];
    int del = 0; BOOL r;
    f[0] = 0;
    if (nt3x95() && QueryServiceConfigW(s, c, sizeof buf, &need) && c->lpBinaryPathName &&
        (c->dwServiceType & (SERVICE_KERNEL_DRIVER | SERVICE_FILE_SYSTEM_DRIVER))) {
        HKEY root, k; WCHAR key[260], v[MAX_PATH + 16]; DWORD i, n, t, one;
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services", 0, KEY_READ, &root) == ERROR_SUCCESS) {
            for (i = 0; !del && RegEnumKeyW(root, i, key, 260) == ERROR_SUCCESS; i++) {
                if (RegOpenKeyExW(root, key, 0, KEY_READ, &k) != ERROR_SUCCESS) continue;
                n = sizeof v - sizeof(WCHAR);
                if (RegQueryValueExW(k, L"ImagePath", NULL, &t, (BYTE *)v, &n) == ERROR_SUCCESS) {
                    v[n / sizeof(WCHAR)] = 0;
                    n = sizeof one; one = 0;
                    if (!lstrcmpiW(v, c->lpBinaryPathName) &&
                        RegQueryValueExW(k, L"RexCopy", NULL, &t, (BYTE *)&one, &n) == ERROR_SUCCESS && one == 1)
                        del = file_of95(v, f);
                }
                RegCloseKey(k);
            }
            RegCloseKey(root);
        }
    }
    r = DeleteService(s);
    if (old95()) { DWORD e = GetLastError(); rexsh_trace("DeleteService", f[0] ? f : NULL, (DWORD)r, e); SetLastError(e); }
    if (r && del && f[0]) {
        char k[MAX_PATH]; const char *b = f + lstrlenA(f); int dl;
        SetFileAttributesA(f, FILE_ATTRIBUTE_NORMAL); if (!DeleteFileA(f)) MoveFileExA(f, NULL, MOVEFILE_DELAY_UNTIL_REBOOT);
        while (b > f && b[-1] != '\\') b--;
        dl = (int)(b - f);
        if (dl > 0 && dl + 5 + lstrlenA(b) < MAX_PATH) {   /* and its original kept in _REX */
            memcpy(k, f, (size_t)dl); k[dl] = 0;
            lstrcatA(k, "_REX\\"); lstrcatA(k, b);
            DeleteFileA(k);
        }
    }
    return r;
}
