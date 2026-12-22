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

int WINAPI WinMain(HINSTANCE hi, HINSTANCE prev, LPSTR unused, int show)
{
    LPWSTR cmd = after_program(GetCommandLineW()), args, comma;
    WCHAR dll[MAX_PATH], ent[128]; char enta[140], da[MAX_PATH], argsa[2048];
    HMODULE h; FARPROC fw = NULL, fa = NULL; HWND owner; int n = 0, q = 0;
    (void)prev; (void)unused;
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

    h = LoadLibraryA(da);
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
