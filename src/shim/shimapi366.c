/*
 * RetroExtender - REXSHIM: this computer's name for the network, in Unicode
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
 *   ws2_32    GetHostNameW (Windows 8)
 *
 * It is what os.hostname() of Node.js 18 and later asks (libuv): VS Code 1.83
 * ended itself at its start, "uv_os_gethostname returned UNKNOWN".  The name
 * is gethostname's, with its rules: WSANOTINITIALISED before WSAStartup,
 * WSAEFAULT for no buffer or one that is too small.  Where the sockets are
 * there and have no name to give, it is the computer's name - Windows makes
 * the one from the other.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#define REXAPI

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

#define E_FAULT366 10014                                  /* WSAEFAULT */
#define E_START366 10093                                  /* WSANOTINITIALISED */
static FARPROC sock366(const char *n)
{
    int rexsh_sock_init(void); FARPROC rexsh_lo_proc(const char *n); HMODULE m; FARPROC f = NULL;
    if (rexsh_sock_init() == 1 && (f = rexsh_lo_proc(n)) != NULL) return f;       /* no TCP/IP: shimapi510.c */
    m = GetModuleHandleA("WS2_32.DLL");
    if (!m) m = GetModuleHandleA("WSOCK32.DLL");
    if (!m) m = LoadLibraryA("WS2_32.DLL");
    if (!m) m = LoadLibraryA("WSOCK32.DLL");
    if (m) f = GetProcAddress(m, n);
    return f;
}
static int no366(int e) { typedef void (WINAPI *P)(int); P f = (P)sock366("WSASetLastError"); if (f) f(e); else SetLastError((DWORD)e); return -1; }
REXAPI int WINAPI rex_GetHostNameW(WCHAR *name, int cap)
{
    typedef int (WINAPI *PW)(WCHAR *, int); typedef int (WINAPI *PA)(char *, int); typedef int (WINAPI *PE)(void);
    PW sys = (PW)rexl_proc("WS2_32.DLL", "GetHostNameW"); PA ga; PE err; char a[256]; WCHAR w[256]; int n, e; DWORD k = sizeof a;
    if (sys) return sys(name, cap);
    ga = (PA)sock366("gethostname"); err = (PE)sock366("WSAGetLastError");
    if (!ga) return no366(E_START366);
    memset(a, 0, sizeof a);
    if (ga(a, sizeof a - 1) != 0 || !a[0]) {
        e = err ? err() : 0;
        if (e == E_START366) return -1;
        if (!GetComputerNameA(a, &k)) return no366(e ? e : E_FAULT366);
        rexsh_trace("GetHostNameW: the sockets give none, the computer's name", a, (DWORD)e, 0);
    }
    n = MultiByteToWideChar(CP_ACP, 0, a, -1, w, 256);
    if (!name || n <= 0 || cap < n) return no366(E_FAULT366);
    memcpy(name, w, (size_t)n * sizeof(WCHAR));
    return 0;
}
