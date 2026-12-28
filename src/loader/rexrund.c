/*
 * RetroExtender - REXRUND.EXE: RUNDLL32 for systems that have none.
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

/* ---- Control Panel applets ----
 *   REXRUND /CPLINFO applet.cpl out.cpl REXLDR.EXE
 *       (REXLDR, cpl_standins) out.cpl: the stand-in (src/cpl/rexcpl.c, in
 *       this program as resource 1) with what the applets of applet.cpl say
 *       about themselves at its end
 *   REXRUND shell32.dll,Control_RunDLL file.cpl[,[@number|name][,arguments]]
 *       where SHELL32 has no such function (NT 3.x): the applet is opened, as
 *       the Explorer does it.  A file NT 3.x has not (desk.cpl, timedate.cpl):
 *       its own Control Panel with the applet for the same thing. */
#include "../cpl/rexcpl.h"
typedef LONG (WINAPI *CPLFN)(HWND, UINT, LONG, LONG);
typedef struct { int idIcon, idName, idInfo; LONG lData; } CPLI;
typedef struct { DWORD dwSize, dwFlags, dwHelpContext; LONG lData; HICON hIcon; union { struct { char n[32], i[64], h[128]; } a; struct { WCHAR n[32], i[64], h[128]; } w; } u; } NCPLI;
typedef struct { char name[64], info[128]; HICON icon; LONG data; } APPL;
static void cut(char *d, const char *s, int cap) { int i; for (i = 0; s[i] && i < cap - 1; i++) d[i] = s[i]; d[i] = 0; }
static void applet(HMODULE m, CPLFN f, HWND w, int i, APPL *a)
{
    CPLI c; NCPLI n; int need;
    ZeroMemory(&c, sizeof c); ZeroMemory(&n, sizeof n); ZeroMemory(a, sizeof *a);
    f(w, 3 /* CPL_INQUIRE */, i, (LONG)&c);
    a->data = c.lData;
    if (c.idName) LoadStringA(m, c.idName, a->name, sizeof a->name);
    if (c.idInfo) LoadStringA(m, c.idInfo, a->info, sizeof a->info);
    if (c.idIcon) a->icon = LoadIconA(m, MAKEINTRESOURCEA(c.idIcon));
    need = !a->name[0] || !a->icon;                          /* CPL_DYNAMIC_RES, or an applet that only knows CPL_NEWINQUIRE */
    if (!need) return;
    n.dwSize = sizeof n;
    f(w, 8 /* CPL_NEWINQUIRE */, i, (LONG)&n);
    if (n.dwSize == 20 + 32 + 64 + 128) { if (!a->name[0]) cut(a->name, n.u.a.n, 32); if (!a->info[0]) cut(a->info, n.u.a.i, 64); }
    else if (n.dwSize == sizeof n && n.u.w.n[0]) {
        if (!a->name[0]) WideCharToMultiByte(CP_ACP, 0, n.u.w.n, -1, a->name, sizeof a->name - 1, NULL, NULL);
        if (!a->info[0]) WideCharToMultiByte(CP_ACP, 0, n.u.w.i, -1, a->info, sizeof a->info - 1, NULL, NULL);
    }
    if (!a->icon) a->icon = n.hIcon;
    if (n.lData) a->data = n.lData;
}
/* an icon as it stands in an RT_ICON resource; the bytes written */
static DWORD iconbits(HICON ic, BYTE *out, DWORD cap)
{
    struct { BITMAPINFOHEADER h; RGBQUAD c[256]; } x; ICONINFO ii; BITMAP bm; HDC dc; int w, h, bpp; DWORD cb, cx, cm, r = 0; BITMAPINFOHEADER *o = (BITMAPINFOHEADER *)out;
    ii.hbmColor = ii.hbmMask = NULL;
    if (!ic || !GetIconInfo(ic, &ii) || !GetObjectA(ii.hbmMask, sizeof bm, &bm)) return 0;
    w = bm.bmWidth; h = ii.hbmColor ? bm.bmHeight : bm.bmHeight / 2;
    dc = GetDC(NULL); bpp = GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES) <= 4 ? 4 : 24;
    cx = (((DWORD)w * bpp + 31) / 32 * 4) * h; cm = (((DWORD)w + 31) / 32 * 4) * h; cb = 40 + (bpp == 4 ? 64 : 0) + cx + cm;
    if (ii.hbmColor && cb <= cap) {
        ZeroMemory(&x, sizeof x); x.h.biSize = 40; x.h.biWidth = w; x.h.biHeight = h; x.h.biPlanes = 1; x.h.biBitCount = (WORD)bpp;
        if (GetDIBits(dc, ii.hbmColor, 0, h, out + cb - cx - cm, (BITMAPINFO *)&x, DIB_RGB_COLORS)) {
            ZeroMemory(o, 40); o->biSize = 40; o->biWidth = w; o->biHeight = 2 * h; o->biPlanes = 1; o->biBitCount = (WORD)bpp; o->biSizeImage = cx + cm;
            if (bpp == 4) CopyMemory(out + 40, x.c, 64);
            ZeroMemory(&x, sizeof x); x.h.biSize = 40; x.h.biWidth = w; x.h.biHeight = h; x.h.biPlanes = 1; x.h.biBitCount = 1;
            if (GetDIBits(dc, ii.hbmMask, 0, h, out + cb - cm, (BITMAPINFO *)&x, DIB_RGB_COLORS)) {
                if (x.c[0].rgbRed) { BYTE *p = out + cb - cm; DWORD i; for (i = 0; i < cm; i++) p[i] ^= 0xFF; }      /* (white first) */
                r = cb;
            }
        }
    }
    ReleaseDC(NULL, dc);
    if (ii.hbmColor) DeleteObject(ii.hbmColor);
    if (ii.hbmMask) DeleteObject(ii.hbmMask);
    return r;
}
static int cplinfo(HINSTANCE hi, const char *p)
{
    char cpl[MAX_PATH], out[MAX_PATH], ldr[MAX_PATH]; HMODULE m; CPLFN f; HANDLE o; BYTE *b; const BYTE *dll; HRSRC rs; DWORD n, put; REXCPL_HEAD *h; REXCPL_TAIL t; int i, k = 0, ok; HWND w; const char *base;
    p = arg1(p, cpl, sizeof cpl); p = arg1(p, out, sizeof out); arg1(p, ldr, sizeof ldr);
    b = (BYTE *)GlobalAlloc(GPTR, 0x40000);
    if (!ldr[0] || !b) return 2;
    h = (REXCPL_HEAD *)b; n = sizeof *h; lstrcpyA(h->ldr, ldr); lstrcpyA(h->real, cpl);
    { HDC dc = GetDC(NULL); h->depth = GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES); ReleaseDC(NULL, dc); }
    for (base = cpl + lstrlenA(cpl); base > cpl && base[-1] != '\\'; base--) ;
    ole_start();
    m = load_there(cpl); f = m ? (CPLFN)GetProcAddress(m, "CPlApplet") : NULL;
    w = CreateWindowA("STATIC", "RunDLL", WS_POPUP, 0, 0, 0, 0, NULL, NULL, hi, NULL);
    if (f && f(w, 1 /* CPL_INIT */, 0, 0)) {
        k = (int)f(w, 2 /* CPL_GETCOUNT */, 0, 0);
        for (i = 0; i < k && i < 32 && n + 0x4000 < 0x40000; i++) {
            APPL a; REXCPL_ITEM *t = (REXCPL_ITEM *)(b + n);
            applet(m, f, w, i, &a);
            lstrcpyA(t->name, a.name[0] ? a.name : base); lstrcpyA(t->info, a.info);
            t->cbicon = iconbits(a.icon, t->icon, 0x3000);
            t->size = (sizeof *t + t->cbicon + 3) & ~3UL; n += t->size; h->count++;
            f(w, 6 /* CPL_STOP */, i, a.data);
        }
        f(w, 7 /* CPL_EXIT */, 0, 0);
    }
    rs = FindResourceA(hi, MAKEINTRESOURCEA(1), (LPCSTR)RT_RCDATA); dll = rs ? (const BYTE *)LockResource(LoadResource(hi, rs)) : NULL;
    if (!dll) return 3;
    o = CreateFileA(out, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (o == INVALID_HANDLE_VALUE) return 4;
    t.magic = REXCPL_MAGIC; t.size = n;
    ok = WriteFile(o, dll, SizeofResource(hi, rs), &put, NULL) && put == SizeofResource(hi, rs) && WriteFile(o, b, n, &put, NULL) && put == n && WriteFile(o, &t, sizeof t, &put, NULL) && put == sizeof t;
    CloseHandle(o);
    if (!ok) { DeleteFileA(out); return 5; }
    return m ? 0 : 1;
}
static int same_name(const char *a, const char *b)
{
    for (;;) {
        char x, y;
        while (*a == '&') a++;
        while (*b == '&') b++;
        x = *a; y = *b; if (x >= 'a' && x <= 'z') x -= 32; if (y >= 'a' && y <= 'z') y -= 32;
        if (x != y) return 0;
        if (!x) return 1;
        a++; b++;
    }
}
static int control_run(HWND w, char *p, int show)
{
    /* what NT 3.x's own Control Panel has for the applets of later systems */
    static const struct { const char *cpl, *own; } nt3[] = {
        { "desk.cpl", "Desktop" }, { "timedate.cpl", "Date/Time" }, { "intl.cpl", "International" }, { "sysdm.cpl", "System" }, { "mmsys.cpl", "Sound" }, { "ncpa.cpl", "Network" },
        { "netcpl.cpl", "Network" }, { "main.cpl", "Mouse" }, { "powercfg.cpl", "UPS" }, { "modem.cpl", "Ports" }, { "hdwwiz.cpl", "Drivers" }, { "devmgr.cpl", "Devices" }, { "srvmgr.cpl", "Services" } };
    char file[MAX_PATH], sel[128], *args; const char *base; int n = 0, q = 0, i, k, no = -1; HMODULE m; CPLFN f; LONG r = 0; APPL a;
    while (*p == ' ') p++;
    if (*p == '"') { q = 1; p++; }
    while (*p && n < MAX_PATH - 1 && (q ? *p != '"' : *p != ',')) file[n++] = *p++;
    while (n > 0 && file[n - 1] == ' ') n--;
    file[n] = 0;
    if (q && *p == '"') p++;
    while (*p && *p != ',') p++;
    if (*p) p++;
    for (n = 0; *p && *p != ',' && n < 127; p++) if (*p != '"') sel[n++] = *p;
    sel[n] = 0; args = *p == ',' ? p + 1 : p;
    for (base = file + lstrlenA(file); base > file && base[-1] != '\\' && base[-1] != '/' && base[-1] != ':'; base--) ;
    if (!file[0]) return WinExec("CONTROL.EXE", show) > 31 ? 0 : 1;
    if (base == file) { char full[MAX_PATH], *part; if (SearchPathA(NULL, file, ".cpl", MAX_PATH, full, &part)) lstrcpyA(file, full); }
    if (GetFileAttributesA(file) == 0xFFFFFFFFUL) {
        for (i = 0; i < (int)(sizeof nt3 / sizeof nt3[0]); i++) if (same_name(base, nt3[i].cpl)) { char c[80]; wsprintfA(c, "CONTROL.EXE %s", nt3[i].own); return WinExec(c, show) > 31 ? 0 : 1; }
        fail("The Control Panel item was not found.", file); return 1;
    }
    m = load_there(file); f = m ? (CPLFN)GetProcAddress(m, "CPlApplet") : NULL;
    if (!f || GetProcAddress(m, "RexCplStandIn")) { fail("The Control Panel item could not be loaded.", file); return 1; }
    if (!f(w, 1, 0, 0)) { FreeLibrary(m); return 1; }
    k = (int)f(w, 2, 0, 0);
    if (sel[0] == '@') { for (no = 0, i = 1; sel[i] >= '0' && sel[i] <= '9'; i++) no = no * 10 + sel[i] - '0'; }
    for (i = 0; i < k; i++) {                                 /* (each one is asked: some set themselves up then) */
        APPL t; applet(m, f, w, i, &t);
        if (no < 0 && (!sel[0] || same_name(sel, t.name))) no = i;
        if (i == no) a = t;
    }
    if (no < 0) { no = 0; applet(m, f, w, 0, &a); }
    if (no < k) {
        if (args[0]) {
            WCHAR wa[512]; MultiByteToWideChar(CP_ACP, 0, args, -1, wa, 512); wa[511] = 0;
            r = f(w, 10 /* CPL_STARTWPARMSW */, no, (LONG)wa);
            if (!r) r = f(w, 9 /* CPL_STARTWPARMSA */, no, (LONG)args);
        }
        if (!r) f(w, 5 /* CPL_DBLCLK */, no, a.data);
    }
    for (i = 0; i < k; i++) f(w, 6 /* CPL_STOP */, i, i == no ? a.data : 0);
    f(w, 7 /* CPL_EXIT */, 0, 0);
    return 0;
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
    if (is_mode(unused, "/CPLINFO")) return cplinfo(hi, unused + 8);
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

    {   /* the Explorer's way to open a Control Panel item, where SHELL32 has none */
        static const char cr[] = "Control_RunDLL"; int i; const char *d = da + lstrlenA(da);
        while (d > da && d[-1] != '\\') d--;
        for (i = 0; cr[i] && enta[i] == cr[i]; i++) ;
        if (!cr[i] && (same_name(d, "shell32.dll") || same_name(d, "shell32"))) {
            HMODULE m = GetModuleHandleA("SHELL32.DLL"); if (!m) m = LoadLibraryA("SHELL32.DLL");
            if (!m || (!GetProcAddress(m, "Control_RunDLL") && !GetProcAddress(m, "Control_RunDLLW"))) {
                ole_start();
                return control_run(CreateWindowA("STATIC", "RunDLL", WS_POPUP, 0, 0, 0, 0, NULL, NULL, hi, NULL), argsa, show ? show : SW_SHOWNORMAL);
            }
        }
    }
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
    if (same_name(enta, "InstallHinfSection") || same_name(enta, "InstallHinfSectionA") || same_name(enta, "InstallHinfSectionW")) {
        /* the system's own INF installation: then the drivers it copied are made ready (shimapi98.c) */
        HMODULE s = LoadLibraryA("REXSHIM.DLL"); typedef void (WINAPI *P)(LPCWSTR); P f = s && s != h ? (P)GetProcAddress(s, "RexInfReady") : NULL;
        if (f) f(args);
    }
    if (owner) DestroyWindow(owner);
    return 0;
}
