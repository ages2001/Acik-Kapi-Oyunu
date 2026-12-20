/*
 * RetroExtender - REXSHIM: a program's own kernel driver (services).
 *
 * Copyright (C) 2026 ages2001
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
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"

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
static int file_of95(const WCHAR *img, char *out)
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

const char *rexsh_lfn_a(const char *in, char *out, int cap, int create);
int rexsh_lfn_active(void);
static const char *short95(const char *f, char *buf);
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
static void prepsys95(const WCHAR *img)
{
    char f[MAX_PATH], ldr[MAX_PATH], cmd[2 * MAX_PATH + 24];
    STARTUPINFOA si; PROCESS_INFORMATION pi; DWORD code = 0xFFFFFFFFUL, e = GetLastError();
    if (!old95() || !file_of95(img, f)) return;
    if (!GetEnvironmentVariableA("REX_LDR", ldr, MAX_PATH) && !ldr_beside95(ldr)) {
        /* neither started by REXLDR nor a package with REXLDR beside REXSHIM */
        rexsh_trace("kernel driver not prepared (no REXLDR)", f, 0, 0);
        return;
    }
    {
        char sb[MAX_PATH]; const char *sp = short95(f, sb);
        if (sp != f) lstrcpyA(f, sp);
    }
    wsprintfA(cmd, "\"%s\" /PREPSYS \"%s\"", ldr, f);
    ZeroMemory(&si, sizeof si); si.cb = sizeof si;
    if (CreateProcessA(ldr, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        WaitForSingleObject(pi.hProcess, 120000UL);
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    }
    rexsh_trace("kernel driver: REXLDR /PREPSYS", f, code, 0);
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

REXAPI SC_HANDLE WINAPI rex_CreateServiceW(SC_HANDLE m, LPCWSTR n, LPCWSTR dn, DWORD acc, DWORD type, DWORD start,
                                           DWORD err, LPCWSTR img, LPCWSTR grp, LPDWORD tag, LPCWSTR dep,
                                           LPCWSTR user, LPCWSTR pw)
{
    WCHAR nb[MAX_PATH + 16];
    if (type & (SERVICE_KERNEL_DRIVER | SERVICE_FILE_SYSTEM_DRIVER)) { prepsys95(img); img = img95(img, nb); }
    return CreateServiceW(m, n, dn, acc, type, start, err, img, grp, tag, dep, user, pw);
}
REXAPI SC_HANDLE WINAPI rex_CreateServiceA(SC_HANDLE m, LPCSTR n, LPCSTR dn, DWORD acc, DWORD type, DWORD start,
                                           DWORD err, LPCSTR img, LPCSTR grp, LPDWORD tag, LPCSTR dep,
                                           LPCSTR user, LPCSTR pw)
{
    char ab[MAX_PATH + 16];
    if ((type & (SERVICE_KERNEL_DRIVER | SERVICE_FILE_SYSTEM_DRIVER)) && img) {
        WCHAR w[MAX_PATH + 16], nb[MAX_PATH + 16]; const WCHAR *r;
        MultiByteToWideChar(CP_ACP, 0, img, -1, w, MAX_PATH);
        prepsys95(w);
        r = img95(w, nb);
        if (r == nb) { WideCharToMultiByte(CP_ACP, 0, nb, -1, ab, sizeof ab, NULL, NULL); img = ab; }
    }
    return CreateServiceA(m, n, dn, acc, type, start, err, img, grp, tag, dep, user, pw);
}

/* StartService of an existing driver service: its image is prepared first
 * (a program that keeps its service installed, or one installed before) */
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
            ChangeServiceConfigW(s, SERVICE_NO_CHANGE, SERVICE_NO_CHANGE, SERVICE_NO_CHANGE, nb, NULL, NULL, NULL, NULL, NULL, NULL);
        }
    }
}
REXAPI BOOL WINAPI rex_StartServiceW(SC_HANDLE s, DWORD n, LPCWSTR *a)
{
    start95(s);
    return StartServiceW(s, n, a);
}
REXAPI BOOL WINAPI rex_StartServiceA(SC_HANDLE s, DWORD n, LPCSTR *a)
{
    start95(s);
    return StartServiceA(s, n, a);
}

int rexsh_svc_override(const char *name)
{
    if (!old95()) return 0;
    return !lstrcmpA(name, "CreateServiceW") || !lstrcmpA(name, "CreateServiceA") ||
           !lstrcmpA(name, "StartServiceW") || !lstrcmpA(name, "StartServiceA");
}
