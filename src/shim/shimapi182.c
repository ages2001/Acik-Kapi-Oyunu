/*
 * RetroExtender - REXSHIM: where REXNET.DLL's functions are found.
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
 * REXNET.DLL (src/net, tools/mknet.sh) is WININET, WINHTTP, URLMON, CRYPT32,
 * CRYPTNET, CRYPTUI, WINTRUST, SECUR32 / SCHANNEL, BCRYPT and the CryptoAPI
 * of ADVAPI32 for systems that have none.  It is loaded when a program calls
 * the first of its functions: from the program's folder (a package can bring
 * it) or from RetroExtender's own, where it is bound to the running system
 * on first use like REXDW.DLL (REXCORE's LoadLibrary does that).
 *
 * A program gets the system's DLLs or REXNET's, whole: handles of the two
 * would not mix.  Which of them says shimapi385.c.  Only ADVAPI32 is there on every system and may
 * lack just the CryptoAPI.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#undef LoadLibraryA                   /* the system's own here, by full path */

#define REXAPI
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

static const char *const D182[] = { "WININET.DLL", "WINHTTP.DLL", "URLMON.DLL", "CRYPT32.DLL", "CRYPTNET.DLL", "CRYPTUI.DLL",
                                    "WINTRUST.DLL", "SECUR32.DLL", "BCRYPT.DLL", "ADVAPI32.DLL" };
#define D_ADVAPI 9
#define D_BCRYPT 8
#define D_CRYPT32 3                     /* CRYPT32, CRYPTNET, CRYPTUI, WINTRUST */
#define D_WINTRUST 6
#define D_URLMON 2
#define D_SECUR32 7
int rexsh_oldcrypt(const char *fn);     /* shimlook.c */
#define NF 900
#define NONE182 ((FARPROC)(ULONG_PTR)1)
static FARPROC g_f182[NF];

/* REXNET.DLL itself, NULL when there is none.  No lock: a thread inside a
 * DllMain and one inside this function would wait for each other; LoadLibrary
 * does the serialising, and twice loaded is once loaded. */
DWORD rexsh_net_binds;                  /* the thread in which REXNET binds its own packages */
static HMODULE net182(void)
{
    static HMODULE m; static int tried;
    typedef HMODULE (WINAPI *PLL)(LPCSTR); typedef HMODULE (WINAPI *PLX)(LPCSTR, HANDLE, DWORD);
    char p[MAX_PATH]; int k, pass; HMODULE core; PLL ll = NULL; PLX lx = NULL; DWORD e;
    if (m || tried) return m;
    e = GetLastError();
    m = GetModuleHandleA("REXNET.DLL");
    core = GetModuleHandleA("REXCORE.DLL");
    if (core) ll = (PLL)GetProcAddress(core, "LoadLibraryA");
    if (core) lx = (PLX)GetProcAddress(core, "LoadLibraryExA");
    if (!ll) ll = LoadLibraryA;
    for (pass = 0; !m && pass < 2; pass++) {
        if (pass == 0) k = (int)GetModuleFileNameA(GetModuleHandleA("REXSHIM.DLL"), p, MAX_PATH - 12);
        else k = (int)GetEnvironmentVariableA("REX_LDR", p, MAX_PATH - 12);
        if (k <= 0 || k >= MAX_PATH - 12) continue;
        while (k > 0 && p[k - 1] != '\\') k--;
        lstrcpyA(p + k, "REXNET.DLL");
        if (GetFileAttributesA(p) == 0xFFFFFFFFUL) continue;
        /* what it needs lies beside it (RXOLEAUT.DLL, where the system's is too old), not beside the program: measured on 98,
         * after a real set-up it did not load ("a library file it needs", 1157) */
        if (lx) m = lx(p, NULL, 8 /* LOAD_WITH_ALTERED_SEARCH_PATH */);
        if (!m) m = ll(p);
        rexsh_trace("REXNET.DLL", p, (DWORD)(ULONG_PTR)m, m ? 0 : GetLastError());
    }
    if (m) {
        /* its SChannel is bound at first use: it loads SCHANNEL.DLL, asks that for the table of functions and expects its
         * own (Wine's SCHANNEL.DLL hands it on).  Once, now, so that nobody else's gets in: the system's, or the one of
         * shimapi385.c, which calls REXNET again (measured on XP: until the stack ran out) */
        typedef LONG (WINAPI *PQ)(LPCSTR, void **); typedef LONG (WINAPI *PF)(void *); PQ q = (PQ)GetProcAddress(m, "QuerySecurityPackageInfoA"); PF fr = (PF)GetProcAddress(m, "FreeContextBuffer"); void *i = NULL;
        rexsh_net_binds = GetCurrentThreadId(); if (q && q("Schannel", &i) >= 0 && i && fr) fr(i);
        rexsh_net_binds = 0;
    }
    if (!m) rexsh_trace("no REXNET.DLL: network and certificate functions as before it", NULL, 0, 0);
    tried = 1;
    SetLastError(e);
    return m;
}
HMODULE rexsh_net_module(void) { return net182(); }

static HMODULE host182(int dll)
{
    static HMODULE h[10]; static BYTE known[10]; char p[MAX_PATH]; UINT n;
    if (!known[dll]) {
        /* the system folder's: neither REXSHIM under that name nor a copy beside the program */
        n = GetSystemDirectoryA(p, MAX_PATH - 16);
        if (n && n < MAX_PATH - 16) {
            p[n] = '\\'; lstrcpyA(p + n + 1, D182[dll]);
            if (GetFileAttributesA(p) != 0xFFFFFFFFUL) h[dll] = LoadLibraryA(p);
            /* certificates from before Internet Explorer 5 (98, NT 4.0): as if there were none (rexfix_oldcrypt) */
            if (h[dll] && dll >= D_CRYPT32 && dll <= D_WINTRUST && rexsh_oldcrypt(dll == D_WINTRUST ? "WinVerifyTrust" : "CertOpenStore")) h[dll] = NULL;
        }
        known[dll] = 1;
    }
    return h[dll];
}

/* the system's own function, or DLL (name NULL) */
FARPROC rexsh_net_host(int dll, const char *name) { HMODULE h = host182(dll); return !h ? NULL : name ? GetProcAddress(h, name) : (FARPROC)h; }
int rexsh_html_own(void);               /* shimapi388.c: ... in this program only */
int rexsh_net_control(void);            /* the same: RetroExtender's own web browser control */
int rexsh_net_own(void);                /* shimapi385.c: a program that gets the whole group from REXNET.DLL */
/* URLMON's functions that download; the others are Internet Explorer's (shimapi385.c) */
static int loads182(const char *n) { return !strncmp(n, "URLDownloadTo", 13) || !strncmp(n, "URLOpen", 7); }

/* Wine's WININET and WINHTTP look up a server's name before they start Winsock: Wine's does not mind, the system's says "not
 * initialised" (measured on XP: every address "could not be resolved" in a program that has no use for Winsock itself) */
static void sock182(void)
{
    typedef int (WINAPI *P)(WORD, void *); static int done; static BYTE data[1024]; HMODULE m; P f;
    if (done) return;
    done = 1; m = GetModuleHandleA("WS2_32.DLL"); if (!m) return;     /* (REXNET is linked to it; where there is none it is REXSHIM's) */
    f = (P)GetProcAddress(m, "WSAStartup"); if (f) { int r = f(MAKEWORD(2, 2), data); rexsh_trace("Winsock started for REXNET.DLL", NULL, (DWORD)r, 0); }
}

/* Addresses as objects (IUri) came with Internet Explorer 7.  A URLMON before that neither gives nor takes one, so there is nothing
 * to be mixed up when REXNET's functions for them stand in for those it lacks; the monikers made here are complete objects.
 * RetroExtender's MSXML3 needs them for every file it loads: on Windows 2000 SP4, which has no MSXML3 of its own, no document
 * could be loaded, and Office 2007's set-up said "a required file is either corrupted or not available". */
static int uri182(const char *n)
{
    static const char *const f[] = { "CreateUri", "CreateUriWithFragment", "CreateIUriBuilder", "CreateURLMonikerEx", "CreateURLMonikerEx2", "CoInternetCombineIUri",
        "CoInternetCombineUrlEx", "CoInternetParseIUri", "CoInternetGetSecurityUrlEx" };
    int i; for (i = 0; i < (int)(sizeof f / sizeof f[0]); i++) if (!strcmp(n, f[i])) return 1;
    return 0;
}
FARPROC rexsh_net(int i, const char *name, int dll)
{
    FARPROC f; HMODULE h, n; DWORD e;
    if (i >= 0 && i < NF && g_f182[i]) return g_f182[i] == NONE182 ? NULL : g_f182[i];
    e = GetLastError();
    if ((dll < D_SECUR32 || (dll == D_SECUR32 && !host182(dll))) && rexsh_net_own()) {
        f = dll == D_URLMON && !loads182(name) && !rexsh_net_control() && !rexsh_html_own() ? rexsh_net_host(dll, name) : NULL;
        if (!f) { f = GetProcAddress(net182(), name); if (f && dll <= D_URLMON) sock182(); }
        if (i >= 0 && i < NF) g_f182[i] = f ? f : NONE182;
        SetLastError(e);
        return f;
    }
    h = host182(dll);
    f = h ? GetProcAddress(h, name) : NULL;
    if (!f && (!h || dll == D_ADVAPI || (dll == D_URLMON && uri182(name)))) {
        n = net182();
        if (n) f = GetProcAddress(n, name);
        if (f && dll <= D_URLMON) sock182();
    }
    if (i >= 0 && i < NF) g_f182[i] = f ? f : NONE182;
    SetLastError(e);
    return f;
}
DWORD_PTR rexsh_nofunc(const char *name, DWORD_PTR r)
{
    rexsh_trace("not available here", name, (DWORD)r, 0);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return r;
}

/* ---- BCRYPT: random numbers alone do not need REXNET ----------------------------
 * Almost every current program opens the "RNG" provider or calls
 * BCryptGenRandom when it starts, and many ask CNG for nothing else.  Those
 * stay with REXSHIM (shimapi9.c); its provider handles are told apart by
 * their first word. */
LONG WINAPI rex_BCryptOpenAlgorithmProvider(PVOID *h, LPCWSTR alg, LPCWSTR impl, DWORD fl);
LONG WINAPI rex_BCryptCloseAlgorithmProvider(PVOID h, DWORD fl);
LONG WINAPI rex_BCryptGetProperty(PVOID h, LPCWSTR prop, PBYTE out, DWORD n, DWORD *res, DWORD fl);
LONG WINAPI rex_BCryptGenRandom(PVOID h, PBYTE b, DWORD n, DWORD fl);
int rexsh_bcrypt_own(PVOID h);                                  /* shimapi9.c: one of its handles */

REXAPI LONG WINAPI rexn_BCryptOpenAlgorithmProvider(PVOID *h, LPCWSTR alg, LPCWSTR impl, DWORD fl)
{
    typedef LONG (WINAPI *P)(PVOID *, LPCWSTR, LPCWSTR, DWORD);
    P f;
    if (!host182(D_BCRYPT) && alg && alg[0] == 'R' && alg[1] == 'N' && alg[2] == 'G' && !alg[3]) return rex_BCryptOpenAlgorithmProvider(h, alg, impl, fl);
    f = (P)rexsh_net(NF - 1, "BCryptOpenAlgorithmProvider", D_BCRYPT);
    return f ? f(h, alg, impl, fl) : rex_BCryptOpenAlgorithmProvider(h, alg, impl, fl);
}
REXAPI LONG WINAPI rexn_BCryptCloseAlgorithmProvider(PVOID h, DWORD fl)
{
    typedef LONG (WINAPI *P)(PVOID, DWORD);
    P f;
    if (rexsh_bcrypt_own(h)) return rex_BCryptCloseAlgorithmProvider(h, fl);
    f = (P)rexsh_net(NF - 2, "BCryptCloseAlgorithmProvider", D_BCRYPT);
    return f ? f(h, fl) : rex_BCryptCloseAlgorithmProvider(h, fl);
}
REXAPI LONG WINAPI rexn_BCryptGetProperty(PVOID h, LPCWSTR prop, PBYTE out, DWORD n, DWORD *res, DWORD fl)
{
    typedef LONG (WINAPI *P)(PVOID, LPCWSTR, PBYTE, DWORD, DWORD *, DWORD);
    P f;
    if (rexsh_bcrypt_own(h)) return rex_BCryptGetProperty(h, prop, out, n, res, fl);
    f = (P)rexsh_net(NF - 3, "BCryptGetProperty", D_BCRYPT);
    return f ? f(h, prop, out, n, res, fl) : rex_BCryptGetProperty(h, prop, out, n, res, fl);
}
REXAPI LONG WINAPI rexn_BCryptGenRandom(PVOID h, PBYTE b, DWORD n, DWORD fl)
{
    typedef LONG (WINAPI *P)(PVOID, PBYTE, DWORD, DWORD);
    P f;
    if (host182(D_BCRYPT) && (f = (P)rexsh_net(NF - 4, "BCryptGenRandom", D_BCRYPT)) != NULL) return f(h, b, n, fl);
    return rex_BCryptGenRandom(NULL, b, n, 2 /* BCRYPT_USE_SYSTEM_PREFERRED_RNG */);
}

/* ---- COM classes of URLMON (CoGetClassObject, shimapi49.c) --------------------------- */
HRESULT rexsh_net_class(REFCLSID c, REFIID i, void **o)
{
    typedef HRESULT (WINAPI *P)(REFCLSID, REFIID, void **);
    static const DWORD first[] = { 0x79EAC9E2UL, 0x79EAC9E3UL, 0x79EAC9E4UL, 0x79EAC9E5UL, 0x79EAC9E6UL, 0x79EAC9E7UL, 0x79EAC9E0UL,
                                   0x7B8A2D94UL, 0x7B8A2D95UL, 0x8F6B0360UL };      /* the protocols, the URL moniker, zone and security manager, gzip filter */
    P f; HMODULE m; int k;
    for (k = 0; k < (int)(sizeof first / sizeof first[0]) && c->Data1 != first[k]; k++) ;
    if (k == (int)(sizeof first / sizeof first[0]) || (host182(2) && !(rexsh_net_own() && (rexsh_net_control() || rexsh_html_own())))) return (HRESULT)0x80040154L;   /* REGDB_E_CLASSNOTREG */
    m = net182();
    f = m ? (P)GetProcAddress(m, "RexNetGetClassObject") : NULL;
    return f ? f(c, i, o) : (HRESULT)0x80040154L;
}
