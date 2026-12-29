/*
 * RetroExtender - REXSHIM: kernel object names with a namespace prefix.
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
 * Programs name their mutexes, events, semaphores and file mappings
 * "Global\..." or "Local\..." (the Terminal Services namespaces of Windows
 * 2000 and later).  Windows NT 3.x and 4.0 have one namespace and take the
 * backslash as a path: the call fails (ERROR_PATH_NOT_FOUND).  Measured:
 * CPU-Z makes its driver lock "Global\..." with CreateMutexA; on NT 3.1 the
 * mutex was never made, and CPU-Z did not load its driver at all ("CPU-Z
 * Errors").  Below Windows 2000 the prefix is dropped here, so every program
 * using the same name - REX's or not - still meets the same object.
 *
 * CreateFileMapping with an access list and no name: Windows NT before 8
 * takes the list and does not keep to it.  Measured on NT 3.1: with an empty
 * list a handle for reading was duplicated into one for writing; with a name
 * the same is ERROR_ACCESS_DENIED.  Chromium shares memory with its processes
 * this way, each of them tries the handle it is given and ends itself when
 * one for reading can be made to write.  Such a section gets a name nobody
 * knows (what Chromium itself did as long as it ran on Windows 7).
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI

static int oldns96(void)
{
    DWORD v = GetVersion();
    return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 5;
}
static int pre96(const WCHAR *s, const char *p)
{
    int i;
    for (i = 0; p[i]; i++) {
        WCHAR c = s[i];
        if (c >= 'a' && c <= 'z') c = (WCHAR)(c - 32);
        if (c != (WCHAR)(p[i] >= 'a' && p[i] <= 'z' ? p[i] - 32 : p[i])) return 0;
    }
    return i;
}
LPCWSTR rexsh_nsname(LPCWSTR name); LPCSTR rexsh_nsname_a(LPCSTR name);       /* shimapi344.c */
/* the name without "Global\", "Local\" or "Session\<n>\" */
LPCWSTR rexsh_objname_w(LPCWSTR n)
{
    int k; LPCWSTR r;
    if (!n || IsBadStringPtrW(n, 64)) return n;
    if ((r = rexsh_nsname(n)) != NULL) return r;                                          /* a private namespace's (shimapi344.c) */
    if (!oldns96()) return n;
    if ((k = pre96(n, "Global\\")) != 0 || (k = pre96(n, "Local\\")) != 0) return n + k;
    if ((k = pre96(n, "Session\\")) != 0) {
        const WCHAR *p = n + k;
        while (*p >= '0' && *p <= '9') p++;
        if (*p == '\\' && p > n + k) return p + 1;
    }
    return n;
}
LPCSTR rexsh_objname_a(LPCSTR n)
{
    WCHAR w[16]; int i; LPCSTR r;
    if (!n || IsBadStringPtrA(n, 64)) return n;
    if ((r = rexsh_nsname_a(n)) != NULL) return r;
    if (!oldns96()) return n;
    for (i = 0; i < 15 && n[i]; i++) w[i] = (WCHAR)(unsigned char)n[i];
    w[i] = 0;
    return n + (rexsh_objname_w(w) - w);
}

/* TRUE is what is not 0: Windows NT 3.1 takes 1 only for the first state of an event and the first owner of a mutex (measured: with
 * 2, 100h and -1 the event is not set).  Delphi and C++Builder give -1; GoldWave 5.70 waited for ever for a thread to be ready */
REXAPI HANDLE WINAPI rex_CreateMutexA(LPSECURITY_ATTRIBUTES sa, BOOL own, LPCSTR n) { return CreateMutexA(sa, own != 0, rexsh_objname_a(n)); }
REXAPI HANDLE WINAPI rex_CreateMutexW(LPSECURITY_ATTRIBUTES sa, BOOL own, LPCWSTR n) { return CreateMutexW(sa, own != 0, rexsh_objname_w(n)); }
REXAPI HANDLE WINAPI rex_OpenMutexA(DWORD acc, BOOL inh, LPCSTR n) { return OpenMutexA(acc, inh, rexsh_objname_a(n)); }
REXAPI HANDLE WINAPI rex_OpenMutexW(DWORD acc, BOOL inh, LPCWSTR n) { return OpenMutexW(acc, inh, rexsh_objname_w(n)); }
/* "ScmCreatedEvent": the service RpcSs of Windows NT 3.5 and later sets it when it can be asked for objects of other programs, and
 * Windows NT 4.0's SHELL32 waits up to a minute for it.  Where there is no such service (NT 3.1; 3.5x without a network) the
 * runtime's OLE32 starts its own when it needs one: nothing is to be waited for */
static int noscm96(LPCWSTR n)
{
    static const char want[] = "ScmCreatedEvent"; static int no = -1; int i; DWORD v = GetVersion(); HKEY k;
    if (!n) return 0;
    for (i = 0; want[i]; i++) if (n[i] != (WCHAR)want[i]) return 0;
    if (n[i] || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3) return 0;
    if (no < 0) { no = RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Services\\RpcSs", 0, KEY_READ, &k) != ERROR_SUCCESS; if (!no) RegCloseKey(k); }
    return no;
}
REXAPI HANDLE WINAPI rex_CreateEventA(LPSECURITY_ATTRIBUTES sa, BOOL man, BOOL init, LPCSTR n) { return CreateEventA(sa, man != 0, init != 0, rexsh_objname_a(n)); }
REXAPI HANDLE WINAPI rex_CreateEventW(LPSECURITY_ATTRIBUTES sa, BOOL man, BOOL init, LPCWSTR n) { return CreateEventW(sa, man != 0, init != 0 || noscm96(n), rexsh_objname_w(n)); }
REXAPI HANDLE WINAPI rex_OpenEventA(DWORD acc, BOOL inh, LPCSTR n) { return OpenEventA(acc, inh, rexsh_objname_a(n)); }
REXAPI HANDLE WINAPI rex_OpenEventW(DWORD acc, BOOL inh, LPCWSTR n) { return OpenEventW(acc, inh, rexsh_objname_w(n)); }
REXAPI HANDLE WINAPI rex_CreateSemaphoreA(LPSECURITY_ATTRIBUTES sa, LONG init, LONG max, LPCSTR n) { return CreateSemaphoreA(sa, init, max, rexsh_objname_a(n)); }
REXAPI HANDLE WINAPI rex_CreateSemaphoreW(LPSECURITY_ATTRIBUTES sa, LONG init, LONG max, LPCWSTR n) { return CreateSemaphoreW(sa, init, max, rexsh_objname_w(n)); }
REXAPI HANDLE WINAPI rex_OpenSemaphoreA(DWORD acc, BOOL inh, LPCSTR n) { return OpenSemaphoreA(acc, inh, rexsh_objname_a(n)); }
REXAPI HANDLE WINAPI rex_OpenSemaphoreW(DWORD acc, BOOL inh, LPCWSTR n) { return OpenSemaphoreW(acc, inh, rexsh_objname_w(n)); }
static int nolist96(void)                        /* Windows NT before 8: no access list for a section without a name */
{
    DWORD v = GetVersion();
    return !(v & 0x80000000UL) && (LOBYTE(LOWORD(v)) < 6 || (LOBYTE(LOWORD(v)) == 6 && HIBYTE(LOWORD(v)) < 2));
}
static int listed96(LPSECURITY_ATTRIBUTES sa)
{
    BOOL has = FALSE, def; PACL acl = NULL;
    return sa && sa->lpSecurityDescriptor && nolist96() && GetSecurityDescriptorDacl(sa->lpSecurityDescriptor, &has, &acl, &def) && has && acl;
}
static HANDLE named96(HANDLE f, LPSECURITY_ATTRIBUTES sa, DWORD prot, DWORD hi, DWORD lo)
{
    static DWORD seq; LARGE_INTEGER q; char n[64]; HANDLE h = NULL; int i;
    for (i = 0; i < 16; i++) {
        QueryPerformanceCounter(&q);
        wsprintfA(n, "RexSect_%08lX%08lX%08lX%08lX", GetCurrentProcessId() * 2654435761UL ^ q.LowPart, ++seq * 69069UL + GetCurrentThreadId(), q.LowPart * 1664525UL + (DWORD)q.HighPart, GetTickCount() ^ (DWORD)(ULONG_PTR)&q);
        h = CreateFileMappingA(f, sa, prot, hi, lo, n);
        if (!h || GetLastError() != ERROR_ALREADY_EXISTS) break;                             /* (somebody else's: another name) */
        CloseHandle(h); h = NULL; SetLastError(ERROR_ALREADY_EXISTS);
    }
    return h;
}
/* Sections whose pages may be executed came with Windows XP SP2.  Before, CreateFileMapping refuses the PAGE_EXECUTE_ values with
 * error 87 and OpenFileMapping the right FILE_MAP_EXECUTE with error 5, while VirtualProtect makes the pages of any view
 * executable and MapViewOfFile takes no notice of the right (measured on NT 3.51; PHP 8's opcache asks so, and its web server
 * ended with "Unable to create file mapping").  What was refused is asked for once more without them. */
static DWORD noexec96(DWORD prot)
{
    DWORD e = GetLastError(), p = prot & 0xF0;
    if (e != ERROR_INVALID_PARAMETER || (p != 0x20 && p != 0x40 && p != 0x80)) return 0;       /* (PAGE_EXECUTE alone is no section's anywhere) */
    return (prot & ~0xFFUL) | p >> 4;
}
REXAPI HANDLE WINAPI rex_CreateFileMappingA(HANDLE f, LPSECURITY_ATTRIBUTES sa, DWORD prot, DWORD hi, DWORD lo, LPCSTR n)
{
    HANDLE h; DWORD p;
    if (!n && listed96(sa)) return named96(f, sa, prot, hi, lo);
    n = rexsh_objname_a(n); h = CreateFileMappingA(f, sa, prot, hi, lo, n);
    return !h && (p = noexec96(prot)) != 0 ? CreateFileMappingA(f, sa, p, hi, lo, n) : h;
}
REXAPI HANDLE WINAPI rex_CreateFileMappingW(HANDLE f, LPSECURITY_ATTRIBUTES sa, DWORD prot, DWORD hi, DWORD lo, LPCWSTR n)
{
    HANDLE h; DWORD p;
    if (!n && listed96(sa)) return named96(f, sa, prot, hi, lo);
    n = rexsh_objname_w(n); h = CreateFileMappingW(f, sa, prot, hi, lo, n);
    return !h && (p = noexec96(prot)) != 0 ? CreateFileMappingW(f, sa, p, hi, lo, n) : h;
}
static DWORD noexmap96(DWORD acc)
{
    if (!(acc & 0x20) || GetLastError() != ERROR_ACCESS_DENIED) return 0;
    acc &= ~0x20UL; return acc ? acc : FILE_MAP_READ;
}
REXAPI HANDLE WINAPI rex_OpenFileMappingA(DWORD acc, BOOL inh, LPCSTR n)
{ HANDLE h; n = rexsh_objname_a(n); h = OpenFileMappingA(acc, inh, n); return !h && (acc = noexmap96(acc)) != 0 ? OpenFileMappingA(acc, inh, n) : h; }
REXAPI HANDLE WINAPI rex_OpenFileMappingW(DWORD acc, BOOL inh, LPCWSTR n)
{ HANDLE h; n = rexsh_objname_w(n); h = OpenFileMappingW(acc, inh, n); return !h && (acc = noexmap96(acc)) != 0 ? OpenFileMappingW(acc, inh, n) : h; }

/* RexWantsOverride (shimapi17.c): the system has these, REXSHIM's go first */
int rexsh_objns_override(const char *name)
{
    static const char *const fn[] = {
        "CreateMutexA", "CreateMutexW", "OpenMutexA", "OpenMutexW", "CreateEventA", "CreateEventW", "OpenEventA",
        "OpenEventW", "CreateSemaphoreA", "CreateSemaphoreW", "OpenSemaphoreA", "OpenSemaphoreW",
        "CreateFileMappingA", "CreateFileMappingW", "OpenFileMappingA", "OpenFileMappingW", NULL
    };
    int i; DWORD v = GetVersion();
    if (LOBYTE(LOWORD(v)) >= 6) return 0;                                                  /* (from Windows 2000 on for private namespaces only) */
    for (i = 0; fn[i]; i++) if (!rexl_ncmp(fn[i], name)) return !(v & 0x80000000UL) || name[lstrlenA(name) - 1] == 'A';     /* (Windows 9x: the wide ones are REXUNI's) */
    return 0;
}
