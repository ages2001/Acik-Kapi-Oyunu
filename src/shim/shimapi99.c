/*
 * RetroExtender - REXSHIM: PathIsDirectoryEmpty, NtSignalAndWaitForSingleObject,
 * service dispatch for own-process services with an empty name.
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
 * Measured with ImDisk Toolkit on Windows NT 3.1: MountImg.exe and
 * RamDiskUI.exe import SHLWAPI's PathIsDirectoryEmptyW (NT 3.1 has no
 * SHLWAPI.DLL; "Entry Point Not Found"), RamDyn32.exe imports NTDLL's
 * NtSignalAndWaitForSingleObject (not in NT 3.1's NTDLL).
 */
#include <windows.h>
#include "rex.h"
#include "rexlegacy.h"
#include "shimhost.h"

#define REXAPI

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

/* lstrcpyn is not in NT 3.1's KERNEL32 */
static void cpy99(WCHAR *d, const WCHAR *s, int cap)
{
    int i;
    for (i = 0; i < cap - 1 && s[i]; i++) d[i] = s[i];
    d[i] = 0;
}

/* a folder with nothing in it but "." and ".."; FALSE for a file or a
 * missing folder, as SHLWAPI answers */
REXAPI BOOL WINAPI rex_PathIsDirectoryEmptyW(LPCWSTR p)
{
    WCHAR m[MAX_PATH + 4]; WIN32_FIND_DATAW fd; HANDLE h; int n; BOOL empty = TRUE;
    DWORD a;
    if (!p || (n = lstrlenW(p)) == 0 || n > MAX_PATH - 3) return FALSE;
    a = GetFileAttributesW(p);
    if (a == 0xFFFFFFFFUL || !(a & FILE_ATTRIBUTE_DIRECTORY)) return FALSE;
    lstrcpyW(m, p);
    if (m[n - 1] != '\\' && m[n - 1] != '/') m[n++] = '\\';
    m[n++] = '*'; m[n++] = '.'; m[n++] = '*'; m[n] = 0;
    h = FindFirstFileW(m, &fd);
    if (h == INVALID_HANDLE_VALUE) return TRUE;
    do {
        if (fd.cFileName[0] == '.' && (!fd.cFileName[1] || (fd.cFileName[1] == '.' && !fd.cFileName[2]))) continue;
        empty = FALSE;
        break;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return empty;
}
REXAPI BOOL WINAPI rex_PathIsDirectoryEmptyA(LPCSTR p)
{
    WCHAR w[MAX_PATH];
    if (!p || !MultiByteToWideChar(CP_ACP, 0, p, -1, w, MAX_PATH)) return FALSE;
    return rex_PathIsDirectoryEmptyW(w);
}

/* NtSignalAndWaitForSingleObject: signal (event, mutex or semaphore), then
 * wait - the two steps apart, not as one, where the kernel cannot do it.
 * The time-out is NT's: 100 ns units, negative = relative, NULL = none. */
REXAPI LONG WINAPI rex_NtSignalAndWaitForSingleObject(HANDLE sig, HANDLE w, BOOLEAN alertable, PLARGE_INTEGER t)
{
    DWORD ms = INFINITE, r;
    if (t) {
        if (t->QuadPart < 0) {
            LONGLONG v = -t->QuadPart / 10000;
            ms = v >= 0xFFFFFFFELL ? 0xFFFFFFFEUL : (DWORD)v;
        } else ms = 0;   /* an absolute time already reached or not: checked once */
    }
    if (!SetEvent(sig) && !ReleaseMutex(sig) && !ReleaseSemaphore(sig, 1, NULL))
        return (LONG)0xC0000008L;                                    /* STATUS_INVALID_HANDLE */
    r = WaitForSingleObjectEx(w, ms, alertable);
    if (r == WAIT_OBJECT_0) return 0;
    if (r == WAIT_ABANDONED) return 0x80L;                           /* STATUS_ABANDONED_WAIT_0 */
    if (r == WAIT_TIMEOUT) return 0x102L;                            /* STATUS_TIMEOUT */
    if (r == WAIT_IO_COMPLETION) return 0xC0L;                       /* STATUS_USER_APC */
    return (LONG)0xC0000008L;
}

/* RegisterServiceCtrlHandlerEx (Windows 2000) on RegisterServiceCtrlHandler:
 * the extended handler gets each control with no event data and the context
 * given here.  Measured: ImDisk's RAM disk starter service (RamDiskUI.exe
 * SVC) on NT 3.1 - no status handle, so it never reported "running" and the
 * service controller logged "hung on starting".  Up to four services of one
 * process each get a handler of their own. */
typedef DWORD (WINAPI *RX99_HEX)(DWORD, DWORD, LPVOID, LPVOID);
static struct { RX99_HEX f; LPVOID ctx; } g99[4];
static void WINAPI h99_0(DWORD c) { if (g99[0].f) g99[0].f(c, 0, NULL, g99[0].ctx); }
static void WINAPI h99_1(DWORD c) { if (g99[1].f) g99[1].f(c, 0, NULL, g99[1].ctx); }
static void WINAPI h99_2(DWORD c) { if (g99[2].f) g99[2].f(c, 0, NULL, g99[2].ctx); }
static void WINAPI h99_3(DWORD c) { if (g99[3].f) g99[3].f(c, 0, NULL, g99[3].ctx); }
static LPHANDLER_FUNCTION const h99[4] = { h99_0, h99_1, h99_2, h99_3 };
static LONG g99n;
/* the service name found for an own-process service's empty dispatch-table
 * name (see StartServiceCtrlDispatcher below) */
static WCHAR g99svc[260];

/* "" for an own-process service: the service controllers before Windows 2000
 * match the table by name, so the found name is used instead */
static LPCWSTR svcname99(LPCWSTR name)
{
    if ((!name || !name[0]) && g99svc[0]) return g99svc;
    return name ? name : L"";
}

REXAPI SERVICE_STATUS_HANDLE WINAPI rex_RegisterServiceCtrlHandlerExW(LPCWSTR name, RX99_HEX f, LPVOID ctx)
{
    static LONG lock99;
    LONG i;
    /* InterlockedIncrement gives only the sign of the result before NT 4.0 */
    while (InterlockedExchange(&lock99, 1)) Sleep(0);
    i = g99n < 4 && f ? g99n++ : 4;
    InterlockedExchange(&lock99, 0);
    if (i >= 4) { SetLastError(f ? ERROR_NOT_ENOUGH_MEMORY : ERROR_INVALID_PARAMETER); return 0; }
    g99[i].f = f; g99[i].ctx = ctx;
    {
        SERVICE_STATUS_HANDLE h = RegisterServiceCtrlHandlerW(svcname99(name), h99[i]);
        DWORD e = GetLastError();
        rexsh_trace("service: RegisterServiceCtrlHandlerEx", NULL, (DWORD)h, e);
        SetLastError(e);
        return h;
    }
}
/* Windows NT 3.x: "At least one service or driver failed during system startup"
 * for every service of the automatic ones that is no longer running when all
 * have been started, also one that has done its work and ended without an
 * error (Google's updater starts its daily task so; later Windows say nothing).
 * The service database is locked as long as they are being started: such a
 * service says "stopped" when that is over. */
static void boot99(const SERVICE_STATUS *st)
{
    typedef BOOL (WINAPI *P)(SC_HANDLE, LPQUERY_SERVICE_LOCK_STATUSA, DWORD, LPDWORD); static LONG ran; DWORD v = GetVersion(), t0 = GetTickCount(), need; SC_HANDLE m; P f;
    BYTE b[600]; QUERY_SERVICE_LOCK_STATUSA *q = (QUERY_SERVICE_LOCK_STATUSA *)b; int n = 0;
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 || !st) return;
    if (st->dwCurrentState == SERVICE_RUNNING) { ran = 1; return; }
    if (st->dwCurrentState != SERVICE_STOPPED || st->dwWin32ExitCode || !ran) return;
    f = (P)rexl_proc("ADVAPI32.DLL", "QueryServiceLockStatusA"); m = f ? OpenSCManagerA(NULL, NULL, SC_MANAGER_QUERY_LOCK_STATUS) : NULL; if (!m) return;
    while (GetTickCount() - t0 < 600000 && f(m, q, sizeof b, &need) && q->fIsLocked) { Sleep(500); n++; }
    CloseServiceHandle(m); if (n) { Sleep(1000); rexsh_trace("service: told that it has stopped when Windows had started the others", NULL, GetTickCount() - t0, 0); }
}
REXAPI BOOL WINAPI rex_SetServiceStatus(SERVICE_STATUS_HANDLE h, LPSERVICE_STATUS st)
{
    BOOL r; boot99(st); r = SetServiceStatus(h, st);
    {
    DWORD e = GetLastError();
    rexsh_trace("service: SetServiceStatus", r ? "ok" : "failed", st ? st->dwCurrentState : 0, e);
    SetLastError(e);
    }
    return r;
}
REXAPI SERVICE_STATUS_HANDLE WINAPI rex_RegisterServiceCtrlHandlerW(LPCWSTR name, LPHANDLER_FUNCTION f)
{
    return RegisterServiceCtrlHandlerW(svcname99(name), f);
}
REXAPI SERVICE_STATUS_HANDLE WINAPI rex_RegisterServiceCtrlHandlerA(LPCSTR name, LPHANDLER_FUNCTION f)
{
    WCHAR w[256];
    w[0] = 0;
    if (name) MultiByteToWideChar(CP_ACP, 0, name, -1, w, 256);
    return RegisterServiceCtrlHandlerW(svcname99(w), f);
}

static int wieq99(const WCHAR *a, const WCHAR *b, int n)
{
    int i;
    for (i = 0; i < n; i++) {
        WCHAR x = a[i], y = b[i];
        if (x >= 'a' && x <= 'z') x = (WCHAR)(x - 32);
        if (y >= 'a' && y <= 'z') y = (WCHAR)(y - 32);
        if (x != y) return 0;
        if (!x) return 1;
    }
    return 1;
}

/* does an ImagePath name a program whose file name is l or s (the long and
 * the 8.3 name of this process's program)? */
static int imgmatch99(const WCHAR *img, const WCHAR *l, const WCHAR *s)
{
    const WCHAR *p;
    for (p = img; *p; p++) {
        const WCHAR *b; int n;
        if (!wieq99(p, L".EXE", 4)) continue;
        b = p;
        while (b > img && b[-1] != '\\' && b[-1] != '/' && b[-1] != '"' && b[-1] != ':') b--;
        n = (int)(p - b) + 4;
        if (l[0] && lstrlenW(l) == n && wieq99(b, l, n)) return 1;
        if (s[0] && lstrlenW(s) == n && wieq99(b, s, n)) return 1;
        /* an unquoted path without folders after a space: the last word */
        {
            const WCHAR *q = p;
            while (q > b && q[-1] != ' ') q--;
            if (q != b) {
                n = (int)(p - q) + 4;
                if (l[0] && lstrlenW(l) == n && wieq99(q, l, n)) return 1;
                if (s[0] && lstrlenW(s) == n && wieq99(q, s, n)) return 1;
            }
        }
    }
    return 0;
}

/* the name of the own-process service whose ImagePath runs this program;
 * with more than one such service, the one being started */
static int findsvc99(void)
{
    WCHAR me[MAX_PATH], key[260], img[1024], first[260], *l, *s;
    WIN32_FIND_DATAW fd; HANDLE h; HKEY root, k; DWORD i, t, n, ty;
    SC_HANDLE scm; int found = 0;
    if (!GetModuleFileNameW(NULL, me, MAX_PATH)) return 0;
    h = FindFirstFileW(me, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    FindClose(h);
    l = fd.cFileName; s = fd.cAlternateFileName;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services", 0, KEY_READ, &root) != ERROR_SUCCESS)
        return 0;
    scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    first[0] = 0;
    for (i = 0; RegEnumKeyW(root, i, key, 260) == ERROR_SUCCESS; i++) {
        if (RegOpenKeyExW(root, key, 0, KEY_READ, &k) != ERROR_SUCCESS) continue;
        n = sizeof ty; ty = 0;
        if (RegQueryValueExW(k, L"Type", NULL, &t, (BYTE *)&ty, &n) != ERROR_SUCCESS || !(ty & 0x30)) { RegCloseKey(k); continue; }
        n = sizeof img - sizeof(WCHAR);
        if (RegQueryValueExW(k, L"ImagePath", NULL, &t, (BYTE *)img, &n) != ERROR_SUCCESS) { RegCloseKey(k); continue; }
        RegCloseKey(k);
        img[n / sizeof(WCHAR)] = 0;
        if (!imgmatch99(img, l, s)) continue;
        if (!first[0]) cpy99(first, key, 260);
        if (scm) {
            SC_HANDLE sv = OpenServiceW(scm, key, SERVICE_QUERY_STATUS);
            if (sv) {
                SERVICE_STATUS st;
                if (QueryServiceStatus(sv, &st) && st.dwCurrentState == SERVICE_START_PENDING) {
                    cpy99(g99svc, key, 260); found = 1;
                }
                CloseServiceHandle(sv);
            }
            if (found) break;
        }
    }
    if (scm) CloseServiceHandle(scm);
    RegCloseKey(root);
    if (!found && first[0]) { cpy99(g99svc, first, 260); found = 1; }
    if (found) {
        char a[260];
        WideCharToMultiByte(CP_ACP, 0, g99svc, -1, a, 260, NULL, NULL);
        rexsh_trace("service: own-process service name for an empty dispatch-table name", a, 0, 0);
    }
    return found;
}

/* StartServiceCtrlDispatcher with an empty service name: Windows 2000 and
 * later accept "" for a SERVICE_WIN32_OWN_PROCESS service, the NT 3.x/4.0
 * dispatchers only the service's name.  Measured: ImDisk's RAM disk starter
 * (RamDiskUI.exe SVC, table {"", SvcMain}) on NT 3.1 - SvcMain never ran and
 * the service controller logged "hung on starting". */
void rexsh_svcwatch(LPCWSTR name);                          /* shimapi118.c: failure actions */
REXAPI BOOL WINAPI rex_StartServiceCtrlDispatcherW(const SERVICE_TABLE_ENTRYW *t)
{
    SERVICE_TABLE_ENTRYW c[2]; int i;
    for (i = 0; t && t[i].lpServiceProc; i++) if (t[i].lpServiceName) rexsh_svcwatch(t[i].lpServiceName);
    if (t && t[0].lpServiceProc && t[0].lpServiceName && !t[0].lpServiceName[0] && !t[1].lpServiceProc
        && (BYTE)GetVersion() < 5 && !(GetVersion() & 0x80000000UL) && findsvc99()) {
        c[0].lpServiceName = g99svc; c[0].lpServiceProc = t[0].lpServiceProc;
        c[1].lpServiceName = NULL; c[1].lpServiceProc = NULL;
        rexsh_svcwatch(g99svc);
        return StartServiceCtrlDispatcherW(c);
    }
    return StartServiceCtrlDispatcherW((SERVICE_TABLE_ENTRYW *)t);
}
REXAPI BOOL WINAPI rex_StartServiceCtrlDispatcherA(const SERVICE_TABLE_ENTRYA *t)
{
    SERVICE_TABLE_ENTRYA c[2]; static char an[260]; int i; WCHAR w[260];
    for (i = 0; t && t[i].lpServiceProc; i++) if (t[i].lpServiceName && MultiByteToWideChar(CP_ACP, 0, t[i].lpServiceName, -1, w, 260)) rexsh_svcwatch(w);
    if (t && t[0].lpServiceProc && t[0].lpServiceName && !t[0].lpServiceName[0] && !t[1].lpServiceProc
        && (BYTE)GetVersion() < 5 && !(GetVersion() & 0x80000000UL) && findsvc99()) {
        WideCharToMultiByte(CP_ACP, 0, g99svc, -1, an, 260, NULL, NULL);
        c[0].lpServiceName = an; c[0].lpServiceProc = t[0].lpServiceProc;
        c[1].lpServiceName = NULL; c[1].lpServiceProc = NULL;
        rexsh_svcwatch(g99svc);
        return StartServiceCtrlDispatcherA(c);
    }
    return StartServiceCtrlDispatcherA((SERVICE_TABLE_ENTRYA *)t);
}
REXAPI SERVICE_STATUS_HANDLE WINAPI rex_RegisterServiceCtrlHandlerExA(LPCSTR name, RX99_HEX f, LPVOID ctx)
{
    WCHAR w[256];
    w[0] = 0;
    if (name) MultiByteToWideChar(CP_ACP, 0, name, -1, w, 256);
    return rex_RegisterServiceCtrlHandlerExW(w, f, ctx);
}
