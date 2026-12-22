/*
 * RetroExtender - REXRUND.EXE: RUNDLL32 for systems that have none.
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
 *   REXRUND dll,entry [arguments]
 *
 * Windows NT 3.x has no RUNDLL32.EXE (Windows NT 4.0 brought it).  Programs
 * and their installers run DLL entry points with it - measured: ImDisk
 * Toolkit's config.exe runs "rundll32 setupapi.dll,InstallHinfSection
 * DefaultInstall 128 driver\imdisk.inf", and ImDisk's shell commands are
 * "rundll32.exe imdisk.cpl,RunDLL_MountFile %L".  REXCORE starts this program
 * through REXLDR in their place, so the DLL runs with RetroExtender.
 *
 *   REXRUND /REGSVR32 [/s] [/u] [/n] [/i[:text]] dll ...
 *
 * REGSVR32's work (it came with Windows 95 OSR2 / NT 4.0's OLE updates;
 * installers run it): DllRegisterServer, DllUnregisterServer, DllInstall.
 * Exit codes as REGSVR32's: 0, 1 arguments, 3 DLL not loaded, 4 no such
 * function, 5 the function failed.  REXCORE starts it in REGSVR32's place.
 *
 *   REXRUND /LODCTR file.ini           REXRUND /UNLODCTR service
 *
 * LODCTR's and UNLODCTR's work (names of performance counters): REXSHIM's
 * LoadPerfCounterTextStrings / UnloadPerfCounterTextStrings; the exit code
 * is their result.  Installers run them (.NET Framework 2.0).
 *
 *   REXRUND /CALL dll function ...     (REXLDR, trust_register)
 *
 * As RUNDLL32 does: the entry point is looked for as <entry>W (given the
 * arguments as UTF-16), then <entry> and <entry>A (ANSI), and called as
 *     void CALLBACK entry(HWND, HINSTANCE, LPSTR or LPWSTR, int nCmdShow)
 * with a hidden window as the owner.  A DLL the system does not have (such
 * as SETUPAPI.DLL on NT 3.x) is looked for in RetroExtender's REXSHIM.DLL,
 * which carries the functions of it that RetroExtender gives.
 */
#include <windows.h>

/* Many entry points are not what RUNDLL32 documents: they take no arguments,
 * or leave them on the stack.  RUNDLL32 puts the stack back itself (measured:
 * Notepad++'s installer runs "NppShell.dll",CleanupDll, a function without
 * parameters - the return from here then went to an address on the stack). */
void run_entry(FARPROC f, HWND w, HINSTANCE hi, const void *args, int show);
#pragma aux run_entry = "mov esi, esp" "push edi" "push edx" "push ecx" "push ebx" "call eax" "mov esp, esi" \
    parm [eax] [ebx] [ecx] [edx] [edi] modify [eax ebx ecx edx esi edi];

static void fail(const char *what, const char *detail)
{
    char m[600];
    wsprintfA(m, "%s\n\n%s", what, detail);
    MessageBoxA(NULL, m, "RetroExtender - RUNDLL", MB_OK | MB_ICONSTOP);
}

/* the arguments after the program token */
static LPWSTR after_program(LPWSTR c)
{
    while (*c == ' ' || *c == '\t') c++;
    if (*c == '"') { c++; while (*c && *c != '"') c++; if (*c) c++; }
    else while (*c && *c != ' ' && *c != '\t') c++;
    while (*c == ' ' || *c == '\t') c++;
    return c;
}

/* one argument, quoted or not; the rest returned */
static const char *arg1(const char *p, char *out, int cap)
{
    int n = 0, q = 0;
    while (*p == ' ' || *p == '\t') p++;
    if (*p == '"') { q = 1; p++; }
    while (*p && n < cap - 1 && (q ? *p != '"' : (*p != ' ' && *p != '\t'))) out[n++] = *p++;
    out[n] = 0;
    if (q && *p == '"') p++;
    return p;
}
static void ole_start(void)
{
    typedef long (WINAPI *P)(void *);
    HMODULE m = LoadLibraryA("OLE32.DLL"); P f = m ? (P)GetProcAddress(m, "OleInitialize") : NULL;
    if (f) f(NULL);
}
/* A DLL given with its path finds its own DLLs beside it.  Before Windows 2000
   LoadLibrary searches the folder of the program and the current one only
   (measured on NT 3.1: "crypt32.dll could not be found" for WINTRUST.DLL),
   so the DLL's folder becomes the current one while it loads. */
static HMODULE load_there(const char *a)
{
    char d[MAX_PATH], old[MAX_PATH]; int i, cut = -1; HMODULE h;
    for (i = 0; a[i] && i < MAX_PATH - 1; i++) { d[i] = a[i]; if (a[i] == '\\' || a[i] == '/') cut = i; }
    d[i] = 0;
    if (cut < 0 || !GetCurrentDirectoryA(sizeof old, old)) return LoadLibraryA(a);
    d[cut && d[cut - 1] != ':' ? cut : cut + 1] = 0;
    SetCurrentDirectoryA(d);
    h = LoadLibraryA(a);
    SetCurrentDirectoryA(old);
    return h;
}
typedef long (WINAPI *REGFN)(void);
typedef long (WINAPI *INSTFN)(BOOL, LPCWSTR);
static int regsvr32(const char *p)
{
    char a[MAX_PATH], text[MAX_PATH], m[700]; WCHAR wt[MAX_PATH]; int silent = 0, un = 0, noreg = 0, inst = 0, any = 0, rc = 0;
    text[0] = 0;
    ole_start();
    for (;;) {
        HMODULE h; const char *fn; long hr = 0;
        p = arg1(p, a, sizeof a);
        if (!a[0]) break;
        if ((a[0] == '/' || a[0] == '-') && a[1] && (!a[2] || a[2] == ':')) {
            int c = a[1] | 0x20;
            if (c == 's') silent = 1;
            else if (c == 'u') un = 1;
            else if (c == 'n') noreg = 1;
            else if (c == 'i') { inst = 1; if (a[2]) lstrcpyA(text, a + 3); }
            else if (c != 'c') { if (!silent) fail("Unknown option (REGSVR32 [/s] [/u] [/n] [/i[:text]] dll).", a); return 1; }
            continue;
        }
        any = 1;
        h = load_there(a);
        if (!h) { if (!silent) fail("The DLL could not be loaded.", a); rc = 3; continue; }
        fn = un ? "DllUnregisterServer" : "DllRegisterServer";
        if (inst) {
            INSTFN f = (INSTFN)GetProcAddress(h, "DllInstall");
            MultiByteToWideChar(CP_ACP, 0, text, -1, wt, MAX_PATH);
            if (!f) { if (!silent) fail("The DLL has no DllInstall function.", a); rc = 4; continue; }
            hr = f(!un, wt);
            if (hr < 0) fn = "DllInstall";
        }
        if (hr >= 0 && !noreg) {
            REGFN f = (REGFN)GetProcAddress(h, fn);
            if (!f) { if (!silent) { wsprintfA(m, "%s: no %s function.", a, fn); fail("The DLL cannot be registered.", m); } rc = 4; continue; }
            hr = f();
        }
        if (hr < 0) rc = 5;
        if (!silent) {
            wsprintfA(m, hr < 0 ? "%s in %s failed (0x%08lX)." : "%s in %s succeeded.", fn, a, hr);
            MessageBoxA(NULL, m, "RegSvr32", MB_OK | (hr < 0 ? MB_ICONSTOP : MB_ICONINFORMATION));
        }
    }
    if (!any) { if (!silent) fail("No DLL given.", "REGSVR32 [/s] [/u] [/n] [/i[:text]] dll"); return 1; }
    return rc;
}
static int callfns(const char *p)
{
    char a[MAX_PATH], fn[128]; HMODULE h; int rc = 0;
    p = arg1(p, a, sizeof a);
    ole_start();
    h = load_there(a);
    if (!h) return 3;
    for (;;) {
        REGFN f;
        p = arg1(p, fn, sizeof fn);
        if (!fn[0]) break;
        f = (REGFN)GetProcAddress(h, fn);
        if (!f) { if (!rc) rc = 4; continue; }
        if (f() < 0) rc = 5;
    }
    return rc;
}
static int is_mode(const char *c, const char *m)
{
    int i;
    for (i = 0; m[i]; i++) { char x = c[i]; if (x >= 'a' && x <= 'z') x = (char)(x - 32); if (x != m[i]) return 0; }
    return c[i] == 0 || c[i] == ' ';
}

int WINAPI WinMain(HINSTANCE hi, HINSTANCE prev, LPSTR unused, int show)
{
    LPWSTR cmd = after_program(GetCommandLineW()), args, comma;
    WCHAR dll[MAX_PATH], ent[128]; char enta[140], da[MAX_PATH], argsa[2048];
    HMODULE h; FARPROC fw = NULL, fa = NULL; HWND owner; int n = 0, q = 0;
    (void)prev;
    while (*unused == ' ') unused++;
    if (is_mode(unused, "/REGSVR32")) return regsvr32(unused + 9);
    if (is_mode(unused, "/LODCTR") || is_mode(unused, "/UNLODCTR")) {
        typedef DWORD (WINAPI *PLP)(LPSTR, BOOL); int un = unused[1] == 'U' || unused[1] == 'u';
        HMODULE m = LoadLibraryA("REXSHIM.DLL"); PLP f = m ? (PLP)GetProcAddress(m, un ? "UnloadPerfCounterTextStringsA" : "LoadPerfCounterTextStringsA") : NULL;
        return f ? (int)f(unused + 1, TRUE) : (int)ERROR_CALL_NOT_IMPLEMENTED;        /* ("LODCTR file": the first word is the program) */
    }
    if (is_mode(unused, "/CALL")) return callfns(unused + 5);
    /* "dll,entry args" - the DLL may be quoted */
    if (*cmd == '"') { q = 1; cmd++; }
    while (*cmd && n < MAX_PATH - 1 && (q ? *cmd != '"' : (*cmd != ',' && *cmd != ' '))) dll[n++] = *cmd++;
    dll[n] = 0;
    if (q && *cmd == '"') cmd++;
    while (*cmd == ' ') cmd++;
    if (*cmd != ',') {
        WideCharToMultiByte(CP_ACP, 0, dll, -1, da, MAX_PATH, NULL, NULL);
        fail("No entry point given (REXRUND dll,entry arguments).", da);
        return 1;
    }
    cmd++;
    while (*cmd == ' ') cmd++;
    comma = cmd; n = 0;
    while (*comma && *comma != ' ' && *comma != '\t' && n < 120) ent[n++] = *comma++;
    ent[n] = 0;
    { int i; for (i = 0; ent[i]; i++) if (ent[i] == '@') { ent[i] = 0; break; } }     /* entry@16 */
    args = comma;
    while (*args == ' ' || *args == '\t') args++;
    WideCharToMultiByte(CP_ACP, 0, dll, -1, da, MAX_PATH, NULL, NULL);
    WideCharToMultiByte(CP_ACP, 0, ent, -1, enta, sizeof enta - 2, NULL, NULL);
    WideCharToMultiByte(CP_ACP, 0, args, -1, argsa, sizeof argsa, NULL, NULL);
    argsa[sizeof argsa - 1] = 0;

    h = load_there(da);
    if (!h) {
        /* a DLL this Windows lacks: RetroExtender's REXSHIM.DLL, if it has the entry */
        HMODULE s = LoadLibraryA("REXSHIM.DLL");
        if (s) {
            char w[150];
            lstrcpyA(w, enta); lstrcatA(w, "W");
            if (GetProcAddress(s, w) || GetProcAddress(s, enta)) h = s;
        }
        if (!h) { fail("The DLL could not be loaded.", da); return 1; }
    }
    {
        char w[150];
        lstrcpyA(w, enta); lstrcatA(w, "W");
        fw = GetProcAddress(h, w);
        if (!fw) fa = GetProcAddress(h, enta);
        if (!fw && !fa) { lstrcpyA(w, enta); lstrcatA(w, "A"); fa = GetProcAddress(h, w); }
    }
    if (!fw && !fa) {
        char m[400];
        wsprintfA(m, "%s: %s", da, enta);
        fail("The entry point was not found.", m);
        return 1;
    }
    /* RUNDLL32's owner window: hidden */
    owner = CreateWindowA("STATIC", "RunDLL", WS_POPUP, 0, 0, 0, 0, NULL, NULL, hi, NULL);
    run_entry(fw ? fw : fa, owner, hi, fw ? (const void *)args : (const void *)argsa, show ? show : SW_SHOWNORMAL);
    if (owner) DestroyWindow(owner);
    return 0;
}
