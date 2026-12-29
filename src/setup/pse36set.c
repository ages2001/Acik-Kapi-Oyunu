/*
 * pse36set.c - PSE36SET.EXE: installs and removes PSE36NT.
 *
 * Copyright (C) 2026 Retro Driver Consortium
 * Initial development by ages2001
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * Built once per Windows family (tools/mkapps.sh), each copy in its own bin folder:
 *   P36_FAM_NT    bin\NT      Windows NT 3.1, 3.5, 3.51, 4.0        (PSE36NT.SYS)
 *   P36_FAM_2KXP  bin\2KXP32  Windows 2000 and XP, 32-bit           (PSE36NT.SYS)
 * A copy started on another family says which folder to use. (Windows 95 / 98 / Me are not
 * supported; their earlier port is kept apart, in PSE36WIN9X.)
 *
 *   PSE36SET           install: checks first and refuses with an error box when the system
 *                      cannot run PSE36NT; otherwise asks (Install / Cancel), installs, and
 *                      offers the restart it needs (Restart Now / Restart Later)
 *   PSE36SET /REMOVE   remove: asks (Remove / Cancel), removes, offers the restart
 *   PSE36UNI           the same build with P36_UNINSTALL: the uninstaller, copied to the
 *                      system folder and listed in Add/Remove Programs (not on NT 3.x)
 *
 * Install refuses when
 *   - Windows is not of this folder's family (or is newer than XP);
 *   - the processor has no PSE-36 (CPUID.1:EDX bits 3 and 17);
 *   - Windows 2000 / XP runs the PAE kernel (ntkrnlpa.exe / ntkrpamp.exe: /PAE, or DEP on
 *     XP SP2 and later);
 *   - the user may not write HKLM (not an administrator), or files are missing.
 * Install does
 *   - copies PSE36NT.SYS to system32\drivers, PSE36UI.EXE, PSE36UI.DLL and PSE36UNI.EXE to
 *     system32 (files in use are replaced at the next restart);
 *   - creates the service PSE36NT (kernel driver, Start = 1) and its Parameters key;
 *   - starts PSE36UI.EXE at every logon: NT 4.0 and later through the Run key, NT 3.x by
 *     adding it to Winlogon's Userinit list;
 *   - Windows 2000 / XP: leaves hibernation as it is; the driver saves X: to PSE36HIB.* files
 *     at a hibernation and puts it back at resume (it refuses when there is not enough space);
 *   - Windows NT 3.1 - 4.0: their own FAT driver cannot read FAT32, which the disk X: is,
 *     so FATWIN 1.4 (FAT12/16/32 driver, bin\NT\FATWIN.SYS + FATINST.EXE) is installed
 *     too, after a separate question; when FATWIN is already installed nothing is asked, and
 *     a build older than the one in the setup folder is replaced.
 * At every start the driver itself puts its paging files on X: (X:\PF01\pagefile.sys, ...).
 * Only functions that the oldest Windows of the family has are imported; the rest is looked
 * up at run time.
 */
#include <windows.h>

#if !defined(P36_FAM_NT) && !defined(P36_FAM_2KXP)
#error define P36_FAM_NT or P36_FAM_2KXP
#endif

#define TITLE "PSE36NT 1.0 Setup"
#define SVC   "SYSTEM\\CurrentControlSet\\Services\\PSE36NT"
#define RUNK  "Software\\Microsoft\\Windows\\CurrentVersion\\Run"
#define WLK   "Software\\Microsoft\\Windows NT\\CurrentVersion\\Winlogon"
#define MMK   "SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Memory Management"
#define ARPK  "Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\PSE36NT"
#define NFILES 4

#define DRVFILE "PSE36NT.SYS"
#ifdef P36_FAM_NT
#define FOLDER  "NT"
#else
#define FOLDER  "2KXP32"
#endif
static const char *files[NFILES] = { DRVFILE, "PSE36UI.EXE", "PSE36UI.DLL", "PSE36UNI.EXE" };

static char g_msg[2048];
static DWORD g_major, g_minor, g_9x;          /* g_9x: started on Windows 95 / 98 / Me */

static int  s_len(const char *s) { int n = 0; while (s[n]) n++; return n; }
static void s_cpy(char *d, const char *s) { while ((*d++ = *s++)) ; }
static void s_cat(char *d, const char *s) { while (*d) d++; while ((*d++ = *s++)) ; }
static int  up(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
static int  s_ieq(const char *a, const char *b) { while (*a && up(*a) == up(*b)) a++, b++; return up(*a) == up(*b); }
static int  s_ihas(const char *s, const char *w)
{
    int i, j;
    for (i = 0; s[i]; i++) { for (j = 0; w[j] && up(s[i + j]) == up(w[j]); j++) ; if (!w[j]) return 1; }
    return 0;
}
static void s_dec(char *d, DWORD v)
{
    char t[12]; int i = 0; do { t[i++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (*d) d++;
    while (i) *d++ = t[--i];
    *d = 0;
}

/* ------------------------------------------------------------------ the window ------ */
/* One window for every question and message: a dark blue band with the PSE36NT icon and
   title, the message icon, the text, and one or two buttons. The window is sized to the text
   (measured with the dialog's font), so nothing is cut off on any Windows; only the 16 VGA
   colours are used, as NT 3.1's displays have no more. */
typedef struct { const char *text, *yes, *no; LPCSTR icon; } ASK;
#define HDR 48                                  /* height of the band, pixels */
static HICON g_app;
static HFONT g_big;
static const char *g_sub =
#ifdef P36_UNINSTALL
    "Uninstall - the memory above 4 GB as the disk X:";
#else
    "Setup - the memory above 4 GB as the disk X:";
#endif

static int text_w(HDC dc, const char *s)
{
    RECT r; r.left = r.top = 0; r.right = 2000; r.bottom = 0;
    DrawTextA(dc, s, -1, &r, DT_CALCRECT | DT_SINGLELINE);
    return r.right;
}
static void ask_layout(HWND d, ASK *a)
{
    HWND t = GetDlgItem(d, 102);
    HDC dc = GetDC(t);
    HGDIOBJ o = SelectObject(dc, (HGDIOBJ)SendMessageA(d, WM_GETFONT, 0, 0));
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    int w = 420, h, bw, bh = 26, cw, ch, i;
    RECT r;
    for (;;) {                                  /* wider rather than taller than the screen */
        r.left = r.top = 0; r.right = w; r.bottom = 0;
        DrawTextA(dc, a->text, -1, &r, DT_CALCRECT | DT_WORDBREAK | DT_EXPANDTABS | DT_NOPREFIX);
        h = r.bottom;
        if (HDR + h + 120 <= sh - 24 || w + 120 >= sw) break;
        w += 60;
    }
    bw = text_w(dc, a->yes) + 32;
    if (a->no && text_w(dc, a->no) + 32 > bw) bw = text_w(dc, a->no) + 32;
    if (bw < 96) bw = 96;
    SelectObject(dc, o);
    ReleaseDC(t, dc);
    cw = 64 + w + 22;
    i = a->no ? 2 * bw + 32 : bw + 22;
    if (cw < i) cw = i;
    if (cw < 300) cw = 300;
    ch = HDR + 16 + (h > 32 ? h : 32) + 20 + bh + 12;
    MoveWindow(GetDlgItem(d, 101), 18, HDR + 16, 32, 32, FALSE);
    MoveWindow(t, 64, HDR + 16, w, h + 2, FALSE);
    if (a->no) {
        MoveWindow(GetDlgItem(d, IDOK), cw - 22 - 2 * bw - 10, ch - 12 - bh, bw, bh, FALSE);
        MoveWindow(GetDlgItem(d, IDCANCEL), cw - 22 - bw, ch - 12 - bh, bw, bh, FALSE);
    } else {
        ShowWindow(GetDlgItem(d, IDCANCEL), SW_HIDE);
        MoveWindow(GetDlgItem(d, IDOK), cw - 22 - bw, ch - 12 - bh, bw, bh, FALSE);
    }
    r.left = r.top = 0; r.right = cw; r.bottom = ch;
    AdjustWindowRect(&r, (DWORD)GetWindowLongA(d, GWL_STYLE), FALSE);
    /* centred on the screen (DS_CENTER is not in NT 3.1) */
    SetWindowPos(d, NULL, (sw - (r.right - r.left)) / 2, (sh - (r.bottom - r.top)) / 2,
                 r.right - r.left, r.bottom - r.top, SWP_NOZORDER);
}
static void ask_paint(HWND d)
{
    PAINTSTRUCT ps; RECT c, b; HDC dc = BeginPaint(d, &ps);
    HBRUSH nb = CreateSolidBrush(RGB(0, 0, 128));
    HPEN p1, p2; HGDIOBJ o;
    GetClientRect(d, &c);
    b = c; b.bottom = HDR;
    FillRect(dc, &b, nb);
    DeleteObject(nb);
    p1 = CreatePen(PS_SOLID, 1, RGB(0, 128, 128));     /* teal edge under the band */
    o = SelectObject(dc, p1);
    MoveToEx(dc, 0, HDR - 2, NULL); LineTo(dc, c.right, HDR - 2);
    SelectObject(dc, o); DeleteObject(p1);
    if (g_app) DrawIcon(dc, 10, (HDR - 32) / 2, g_app);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 255, 255));
    o = SelectObject(dc, g_big ? (HGDIOBJ)g_big : (HGDIOBJ)SendMessageA(d, WM_GETFONT, 0, 0));
    TextOutA(dc, 52, 6, "PSE36NT 1.0", 11);
    SelectObject(dc, (HGDIOBJ)SendMessageA(d, WM_GETFONT, 0, 0));
    SetTextColor(dc, RGB(255, 255, 0));
    TextOutA(dc, 52, 27, g_sub, s_len(g_sub));
    SelectObject(dc, o);
    /* an etched line above the buttons */
    {
        int y = c.bottom - 12 - 26 - 10;
        p1 = CreatePen(PS_SOLID, 1, GetSysColor(COLOR_BTNSHADOW));
        p2 = CreatePen(PS_SOLID, 1, RGB(255, 255, 255));
        o = SelectObject(dc, p1); MoveToEx(dc, 10, y, NULL); LineTo(dc, c.right - 10, y);
        SelectObject(dc, p2); MoveToEx(dc, 10, y + 1, NULL); LineTo(dc, c.right - 10, y + 1);
        SelectObject(dc, o); DeleteObject(p1); DeleteObject(p2);
    }
    EndPaint(d, &ps);
}
static BOOL CALLBACK ask_proc(HWND d, UINT m, WPARAM wp, LPARAM lp)
{
    if (m == WM_INITDIALOG) {
        ASK *a = (ASK *)lp;
        if (!g_app) g_app = LoadIconA(GetModuleHandleA(NULL), MAKEINTRESOURCEA(1));
        if (!g_big) g_big = CreateFontA(-18, 0, 0, 0, FW_BOLD, 0, 0, 0, ANSI_CHARSET, OUT_DEFAULT_PRECIS,
                                        CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, VARIABLE_PITCH | FF_SWISS, "Arial");
        SetDlgItemTextA(d, 102, a->text);
        SetDlgItemTextA(d, IDOK, a->yes);
        if (a->no) SetDlgItemTextA(d, IDCANCEL, a->no);
        SendDlgItemMessageA(d, 101, STM_SETICON, (WPARAM)LoadIconA(NULL, a->icon), 0);
        ask_layout(d, a);
        return TRUE;
    }
    if (m == WM_PAINT) { ask_paint(d); return TRUE; }
    if (m == WM_COMMAND && (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL)) {
        EndDialog(d, LOWORD(wp) == IDOK);
        return TRUE;
    }
    return FALSE;
}
/* two buttons (no: the second one's label), or one (no = NULL); 1 for the first button */
static int ask(const char *text, const char *yes, const char *no, LPCSTR icon)
{
    ASK a; a.text = text; a.yes = yes; a.no = no; a.icon = icon;
    return DialogBoxParamA(GetModuleHandleA(NULL), MAKEINTRESOURCEA(100), NULL, ask_proc, (LPARAM)&a) == 1;
}

static int fail(const char *m)
{
    ask(m, "OK", NULL, IDI_HAND);
    ExitProcess(1);
    return 1;
}

static int priv(const char *name)
{
    HANDLE t; TOKEN_PRIVILEGES tp; int ok = 0;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &t)) return 0;
    tp.PrivilegeCount = 1; tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    if (LookupPrivilegeValueA(NULL, name, &tp.Privileges[0].Luid))
        ok = AdjustTokenPrivileges(t, FALSE, &tp, 0, NULL, NULL) && GetLastError() == ERROR_SUCCESS;
    CloseHandle(t);
    return ok;
}

/* "Restart Now" / "Restart Later" */
static void restart_ask(const char *text)
{
    if (!ask(text, "Restart &Now", "Restart &Later", IDI_ASTERISK)) return;
    priv("SeShutdownPrivilege");
    if (!ExitWindowsEx(EWX_REBOOT, 0))
        ask("Windows could not be restarted from here. Restart it yourself.", "OK", NULL, IDI_EXCLAMATION);
}

/* ------------------------------------------------------------------ checks ---------- */
static void cpuid(DWORD leaf, DWORD *a, DWORD *b, DWORD *c, DWORD *d)
{
    __asm__ __volatile__("cpuid" : "=a"(*a), "=b"(*b), "=c"(*c), "=d"(*d) : "a"(leaf), "c"(0));
}
static int has_cpuid(void)
{
    DWORD f1, f2;
    __asm__ __volatile__("pushfl; popl %0; movl %0,%1; xorl $0x200000,%0; pushl %0; popfl;"
                         "pushfl; popl %0; pushl %1; popfl" : "=&r"(f1), "=&r"(f2));
    return ((f1 ^ f2) & 0x200000) != 0;
}

/* Windows name for the messages: "NT 3.51", "2000", "XP", "95", "98", "Me", ... */
static void win_name(char *ver)
{
    ver[0] = 0;
    if (g_9x) {                                         /* only for the refusal */
        if (g_major == 4 && g_minor == 0) s_cat(ver, "95");
        else if (g_major == 4 && g_minor == 10) s_cat(ver, "98");
        else if (g_major == 4 && g_minor == 90) s_cat(ver, "Me");
        else { s_dec(ver, g_major); s_cat(ver, "."); s_dec(ver, g_minor); }
        return;
    }
    if (g_major == 5 && g_minor == 0) s_cat(ver, "2000");
    else if (g_major == 5 && g_minor == 1) s_cat(ver, "XP");
    else {
        s_cat(ver, g_major < 5 ? "NT " : ""); s_dec(ver, g_major); s_cat(ver, ".");
        if (g_minor && !(g_minor % 10)) s_dec(ver, g_minor / 10); else s_dec(ver, g_minor);
    }
}

/* the folder of the release for this Windows, or 0 if there is none */
static const char *folder_for(void)
{
    if (g_9x) return 0;
    if (g_major <= 4) return "NT";
    if (g_major == 5 && g_minor <= 1) return "2KXP32";
    return 0;
}

static void family_check(void)
{
    const char *f = folder_for(); char ver[16];
    win_name(ver);
    if (f && s_ieq(f, FOLDER)) return;
    g_msg[0] = 0;
    if (!f) {
        s_cat(g_msg, "PSE36NT cannot be installed on this version of Windows (");
        s_cat(g_msg, ver);
        s_cat(g_msg, ").\n\nIt runs on Windows NT 3.1, 3.5, 3.51 and 4.0, Windows 2000 and Windows XP "
                     "(32-bit). Later versions have PAE and use the memory above 4 GB themselves.");
        if (g_9x) s_cat(g_msg, " Windows 95, 98 and Me are not supported by PSE36NT.");
    } else {
        s_cat(g_msg, "This copy of PSE36SET is for ");
#if defined(P36_FAM_NT)
        s_cat(g_msg, "Windows NT 3.1 - 4.0");
#else
        s_cat(g_msg, "Windows 2000 and XP");
#endif
        s_cat(g_msg, " (folder " FOLDER ").\n\nFor Windows "); s_cat(g_msg, ver);
        s_cat(g_msg, " run PSE36SET.EXE from the folder "); s_cat(g_msg, f); s_cat(g_msg, " of the release.");
    }
    fail(g_msg);
}

/* Does the file hold one of the strings sig[] (lower case ASCII), as UTF-16 or (if ascii) as
   8-bit text, case ignored? 1 yes, 0 no, -1 the file cannot be read */
static int sig_at(const UCHAR *b, int avail, const char *sig, int wide)
{
    int j, c;
    for (j = 0; sig[j]; j++) {
        if ((wide ? 2 * j + 1 : j) >= avail) return 0;
        c = b[wide ? 2 * j : j];
        if (c >= 'A' && c <= 'Z') c += 32;
        if (c != sig[j] || (wide && b[2 * j + 1])) return 0;
    }
    return 1;
}
static int file_has(const char *path, const char **sig, int nsig, int ascii)
{
    HANDLE h; UCHAR *buf; DWORD n, keep = 0; int hit = 0, i, k, last = 0;
    h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return -1;
    buf = VirtualAlloc(NULL, 0x10000 + 128, MEM_COMMIT, PAGE_READWRITE);
    if (!buf) { CloseHandle(h); return -1; }
    while (!hit && !last) {
        if (!ReadFile(h, buf + keep, 0x10000, &n, NULL) || !n) { last = 1; n = 0; }
        n += keep;
        for (i = 0; !hit && i < (int)n && (last || i + 64 <= (int)n); i++)
            for (k = 0; k < nsig && !hit; k++)
                hit = sig_at(buf + i, (int)n - i, sig[k], 1) || (ascii && sig_at(buf + i, (int)n - i, sig[k], 0));
        keep = n < 64 ? n : 64;                           /* a string across two reads */
        for (i = 0; i < (int)keep; i++) buf[i] = buf[n - keep + i];
    }
    VirtualFree(buf, 0, MEM_RELEASE);
    CloseHandle(h);
    return hit;
}

#ifdef P36_FAM_2KXP
/* the running kernel: first module of SystemModuleInformation; its full path (as the loader
   gives it: "\WINDOWS\system32\x.exe", "\SystemRoot\...", "\??\C:\...") becomes a Win32 path */
static int kernel_file(char *name, char *path)
{
    typedef LONG (WINAPI *NQSI)(ULONG, PVOID, ULONG, PULONG);
    NQSI q = (NQSI)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQuerySystemInformation");
    ULONG len = 0; UCHAR *b; int ok = 0;
    name[0] = 0; path[0] = 0;
    if (!q) return 0;
    b = VirtualAlloc(NULL, 0x40000, MEM_COMMIT, PAGE_READWRITE);
    if (!b) return 0;
    if (q(11, b, 0x40000, &len) >= 0 && *(ULONG *)b) {
        UCHAR *m = b + 4;                       /* RTL_PROCESS_MODULE_INFORMATION */
        USHORT off = *(USHORT *)(m + 26);
        char *full = (char *)m + 28, win[MAX_PATH]; int j = 0;
        if (off < 256) {
            s_cpy(name, full + off);
            GetWindowsDirectoryA(win, MAX_PATH);
            while ("\\SYSTEMROOT\\"[j] && up(full[j]) == "\\SYSTEMROOT\\"[j]) j++;
            if (j == 12) { s_cpy(path, win); s_cat(path, full + 11); }
            else if (full[0] == '\\' && full[1] == '?' && full[2] == '?' && full[3] == '\\') s_cpy(path, full + 4);
            else if (full[0] == '\\') { path[0] = win[0]; path[1] = ':'; path[2] = 0; s_cat(path, full); }
            else s_cpy(path, full);
            ok = 1;
        }
    }
    VirtualFree(b, 0, MEM_RELEASE);
    return ok;
}

/* Is the running kernel a PAE build? Its file is searched for the module name that every PAE
   kernel carries in its version resource (OriginalFilename / InternalName, UTF-16):
   "ntkrnlpa.exe" (uniprocessor) or "ntkrpamp.exe" (multiprocessor). This does not depend on
   BOOT.INI switches or on the file name the kernel was loaded under (/KERNEL=). If the file
   cannot be read, the kernel's own report (SharedUserData ProcessorFeatures[PF_PAE_ENABLED])
   decides. */
static int pae_kernel(char *kname)
{
    static const char *sig[2] = { "ntkrnlpa.exe", "ntkrpamp.exe" };
    char path[MAX_PATH + 8]; int r = -1;
    if (kernel_file(kname, path)) r = file_has(path, sig, 2, 0);
    if (r < 0) r = *(volatile UCHAR *)(0x7FFE0274 + 9) != 0;
    return r;
}

static void del_file(const char *f);

/* Windows 2000 / XP, removal: hibernation off (NtPowerInformation SystemReserveHiberFile =
   FALSE). Without its power device the driver, which runs until the restart, can neither save
   X: nor refuse a hibernation. */
static int hiber_off(void)
{
    typedef LONG (WINAPI *NPI)(ULONG, PVOID, ULONG, PVOID, ULONG);
    NPI p = (NPI)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtPowerInformation");
    BOOLEAN f = FALSE;
    if (!p) return 0;
    priv("SeCreatePagefilePrivilege");
    return p(10, &f, sizeof(f), NULL, 0) >= 0;
}

/* Windows 2000 / XP, removal: the driver's own power device (ROOT\..., service PSE36NT) goes,
   through SETUPAPI.DLL, looked up at run time */
static void power_device_remove(void)
{
    typedef HANDLE (WINAPI *GCD)(const GUID *, const char *, HWND, DWORD);
    typedef BOOL (WINAPI *EDI)(HANDLE, DWORD, void *);
    typedef BOOL (WINAPI *GRP)(HANDLE, void *, DWORD, DWORD *, BYTE *, DWORD, DWORD *);
    typedef BOOL (WINAPI *GID)(HANDLE, void *, char *, DWORD, DWORD *);
    typedef BOOL (WINAPI *CCI)(DWORD, HANDLE, void *);
    typedef BOOL (WINAPI *DIL)(HANDLE);
    struct { DWORD cb; GUID cls; DWORD inst; ULONG_PTR res; } did;
    HMODULE m = LoadLibraryA("SETUPAPI.DLL"); GCD gcd; EDI edi; GRP grp; GID gid; CCI cci; DIL dil;
    HANDLE h; DWORD i; char v[260], id[260];
    if (!m) return;
    gcd = (GCD)GetProcAddress(m, "SetupDiGetClassDevsA"); edi = (EDI)GetProcAddress(m, "SetupDiEnumDeviceInfo");
    grp = (GRP)GetProcAddress(m, "SetupDiGetDeviceRegistryPropertyA");
    gid = (GID)GetProcAddress(m, "SetupDiGetDeviceInstanceIdA");
    cci = (CCI)GetProcAddress(m, "SetupDiCallClassInstaller"); dil = (DIL)GetProcAddress(m, "SetupDiDestroyDeviceInfoList");
    if (!gcd || !edi || !grp || !gid || !cci || !dil) return;
    h = gcd(NULL, "ROOT", NULL, 0x4 /* DIGCF_ALLCLASSES */);
    if (h == INVALID_HANDLE_VALUE) return;
    for (i = 0; ; i++) {
        did.cb = sizeof(did);
        if (!edi(h, i, &did)) break;
        if (!grp(h, &did, 4 /* SPDRP_SERVICE */, NULL, (BYTE *)v, sizeof(v), NULL) || !s_ihas(v, "PSE36NT") ||
            s_len(v) != 7) continue;
        if (gid(h, &did, id, sizeof(id), NULL) && s_ihas(id, "LEGACY_")) continue;
        cci(5 /* DIF_REMOVE */, h, &did);
    }
    dil(h);
}

/* the save files PSE36HIB.* (in HiberPath, default the Windows folder) */
static void hiber_files(void)
{
    char d[MAX_PATH + 16], f[MAX_PATH + 32]; HKEY k; DWORD t, n = MAX_PATH; WIN32_FIND_DATAA fd; HANDLE h; int l;
    d[0] = 0;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, SVC "\\Parameters", 0, KEY_READ, &k) == ERROR_SUCCESS) {
        if (RegQueryValueExA(k, "HiberPath", NULL, &t, (BYTE *)d, &n) != ERROR_SUCCESS || t != REG_SZ || d[1] != ':') d[0] = 0;
        RegCloseKey(k);
    }
    if (!d[0]) GetWindowsDirectoryA(d, MAX_PATH);
    l = s_len(d); if (l && d[l - 1] != '\\') s_cat(d, "\\");
    s_cpy(f, d); s_cat(f, "PSE36HIB.*");
    h = FindFirstFileA(f, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do { s_cpy(f, d); s_cat(f, fd.cFileName); SetFileAttributesA(f, FILE_ATTRIBUTE_NORMAL); del_file(f); }
    while (FindNextFileA(h, &fd));
    FindClose(h);
}
#endif

/* ------------------------------------------------------------------ helpers --------- */
static void dir_of_exe(char *d)
{
    int i, s = 0;
    GetModuleFileNameA(NULL, d, MAX_PATH);
    for (i = 0; d[i]; i++) if (d[i] == '\\') s = i;
    d[s + 1] = 0;
}

/* where file i goes */
static void target(char *b, int i)
{
    GetSystemDirectoryA(b, MAX_PATH);
    s_cat(b, i ? "\\" : "\\DRIVERS\\");
    s_cat(b, files[i]);
}


/* PSE36UI of this version leaves when the event PSE36UI_QUIT is set, and takes its global
   hook with it. Returns 1 when no PSE36UI runs (any more), 0 when one still runs after 5 s
   (an earlier build without the event). */
static int stop_ui(void)
{
    HANDLE e = OpenEventA(EVENT_MODIFY_STATE, FALSE, "PSE36UI_QUIT"), m; int i;
    if (e) { SetEvent(e); CloseHandle(e); }
    for (i = 0; i < 50; i++) {                          /* the mutex goes with the process */
        m = OpenMutexA(SYNCHRONIZE, FALSE, "PSE36UI");
        if (!m) return 1;
        CloseHandle(m);
        if (!e) return 0;
        Sleep(100);
    }
    return 0;
}

/* copy; when the target is in use (a loaded driver on NT 3.x, a running program) it is renamed
   to NAME.EX~ first, which NT allows for a file in use, and the copy takes its name; the old
   file is deleted at the next restart. Not for PSE36UI.DLL while an earlier PSE36UI that
   cannot be stopped still hooks with it (rename_ok 0). Only if that fails the new file is put beside it as
   NAME.EX_ and replaced at the restart (the target deleted first, then the copy renamed: NT 3.1
   does not replace an existing file at the restart). */
static int put_file(const char *src, const char *dst, int rename_ok, int *later)
{
    char tmp[MAX_PATH + 8], old[MAX_PATH + 8];
    if (CopyFileA(src, dst, FALSE)) return 1;
    s_cpy(old, dst); old[s_len(old) - 1] = '~';         /* NAME.EXE -> NAME.EX~ */
    DeleteFileA(old);
    if (rename_ok && MoveFileA(dst, old)) {
        if (CopyFileA(src, dst, FALSE)) { MoveFileExA(old, NULL, MOVEFILE_DELAY_UNTIL_REBOOT); return 1; }
        MoveFileA(old, dst);
    }
    s_cpy(tmp, dst); tmp[s_len(tmp) - 1] = '_';          /* NAME.EXE -> NAME.EX_ (8.3, one per file) */
    if (!CopyFileA(src, tmp, FALSE)) return 0;
    MoveFileExA(dst, NULL, MOVEFILE_DELAY_UNTIL_REBOOT);
    if (!MoveFileExA(tmp, dst, MOVEFILE_REPLACE_EXISTING | MOVEFILE_DELAY_UNTIL_REBOOT)) return 0;
    *later = 1;
    return 1;
}

/* A removal that is still waiting for its restart would delete the files that are about to be
   installed: its pending deletes of PSE36 files are dropped (NT: PendingFileRenameOperations,
   and FileRenameOperations on NT 3.1 / 3.5). */
static void cancel_pending_deletes(void)
{
    static WCHAR v[16384], o[16384];
    HKEY k; DWORD t, n = sizeof(v) - 4, on = 0; int i, changed = 0;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Control\\Session Manager", 0,
                      KEY_READ | KEY_WRITE, &k) != ERROR_SUCCESS) return;
    if (RegQueryValueExW(k, L"PendingFileRenameOperations", NULL, &t, (BYTE *)v, &n) == ERROR_SUCCESS && t == REG_MULTI_SZ) {
        n /= sizeof(WCHAR); v[n] = 0; v[n + 1] = 0;
        for (i = 0; i < (int)n && v[i]; ) {            /* pairs: source, target ("" = delete) */
            int s = i, d, ours = 0, j;
            while (v[i]) i++;
            d = ++i;
            while (i < (int)n && v[i]) i++;
            i++;
            if (!v[d])                                      /* a delete: is it one of ours? */
                for (j = s; v[j]; j++)
                    if (v[j] == '\\' && (v[j + 1] | 32) == 'p' && (v[j + 2] | 32) == 's' && (v[j + 3] | 32) == 'e' &&
                        v[j + 4] == '3' && v[j + 5] == '6') ours = 1;
            if (ours) { changed = 1; continue; }
            for (j = s; j < i; j++) o[on++] = v[j];
        }
        if (changed) {
            if (on) { o[on++] = 0; RegSetValueExW(k, L"PendingFileRenameOperations", 0, REG_MULTI_SZ, (BYTE *)o, on * sizeof(WCHAR)); }
            else RegDeleteValueW(k, L"PendingFileRenameOperations");
        }
    }
    RegCloseKey(k);
    /* NT 3.1 / 3.5: one value per operation under Session Manager\FileRenameOperations,
       named after the source, with an empty target for a delete */
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Control\\Session Manager\\FileRenameOperations",
                      0, KEY_READ | KEY_WRITE, &k) == ERROR_SUCCESS) {
        static char nm[600], dt[600]; DWORD j = 0, nn, dn;
        for (;;) {
            nn = sizeof(nm); dn = sizeof(dt) - 2;
            if (RegEnumValueA(k, j, nm, &nn, NULL, &t, (BYTE *)dt, &dn) != ERROR_SUCCESS) break;
            dt[dn] = 0; dt[dn + 1] = 0;
            if (s_ihas(nm, "\\PSE36") && (!dn || !dt[0] || (t == REG_MULTI_SZ && !dt[0]) || ((t == REG_SZ || t == REG_EXPAND_SZ) && !dt[0])))
                RegDeleteValueA(k, nm);
            else j++;
        }
        RegCloseKey(k);
    }
}

static void del_file(const char *f)
{
    if (DeleteFileA(f)) return;
    MoveFileExA(f, NULL, MOVEFILE_DELAY_UNTIL_REBOOT);
}

static int set_dword(HKEY k, const char *n, DWORD v)
{
    return RegSetValueExA(k, n, 0, REG_DWORD, (BYTE *)&v, 4) == ERROR_SUCCESS;
}
/* delete a key with all its subkeys (NT's RegDeleteKey leaves keys that have subkeys, such as
   the Enum key that NT 4.0 and later add under a started driver's service key) */
static LONG del_tree(HKEY root, const char *path)
{
    HKEY k; char sub[260];
    if (RegOpenKeyExA(root, path, 0, KEY_ALL_ACCESS, &k) == ERROR_SUCCESS) {
        while (RegEnumKeyA(k, 0, sub, sizeof(sub)) == ERROR_SUCCESS)
            if (del_tree(k, sub) != ERROR_SUCCESS) break;
        RegCloseKey(k);
    }
    return RegDeleteKeyA(root, path);
}

static void set_sz(HKEY k, const char *n, const char *v)
{
    RegSetValueExA(k, n, 0, REG_SZ, (BYTE *)v, s_len(v) + 1);
}

#ifdef P36_FAM_NT
/* Userinit list (NT 3.x): add or remove PSE36UI */
static void userinit(int add)
{
    static char v[1024], o[1100]; HKEY k; DWORD t, n = sizeof(v) - 1; int i, s;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, WLK, 0, KEY_READ | KEY_WRITE, &k) != ERROR_SUCCESS) return;
    if (RegQueryValueExA(k, "Userinit", NULL, &t, (BYTE *)v, &n) == ERROR_SUCCESS && (t == REG_SZ || t == REG_EXPAND_SZ)) {
        v[n] = 0;
        o[0] = 0;
        for (i = 0, s = 0; ; i++) {                     /* rebuild the list without pse36ui */
            if (v[i] == ',' || !v[i]) {
                char c = v[i]; v[i] = 0;
                if (i > s && !s_ihas(v + s, "pse36ui")) { if (o[0]) s_cat(o, ","); s_cat(o, v + s); }
                if (!c) break;
                s = i + 1;
            }
        }
        if (add) { if (o[0]) s_cat(o, ","); s_cat(o, "pse36ui.exe"); }
        RegSetValueExA(k, "Userinit", 0, t, (BYTE *)o, s_len(o) + 1);
    }
    RegCloseKey(k);
}
#endif


#ifdef P36_FAM_NT
/* ------------------------------------------------------------------ FATWIN ---------- */
/* NT 3.1 - 4.0 cannot read FAT32: X: needs FATWIN (FAT12/16/32 driver by ages2001; FATNT is
   its earlier name). What counts is the file that the FAT file system is loaded from, not a
   service being there (FATWIN.SYS may have been put back to Microsoft's FASTFAT.SYS by hand):
   - the Fastfat service when it is enabled (Start < 4): its ImagePath, or drivers\FASTFAT.SYS
     (FATINST's default install puts FATWIN there);
   - otherwise an enabled "fatwin" or "fatnt" service (FATINST /DISABLE): its ImagePath, or
     drivers\FATWIN.SYS / FATNT.SYS;
   - otherwise the Fastfat file again (loaded on demand).
   That file must hold "fatwin" or "fatnt" (UTF-16 or 8-bit, any case); Microsoft's FASTFAT.SYS of NT
   3.1, 3.5, 3.51 and 4.0 holds neither. */
static int svc_file(const char *svc, const char *deflt, char *path, DWORD *start)
{
    char key[96], v[MAX_PATH], win[MAX_PATH]; HKEY k; DWORD t, n; int i = 0;
    *start = 0xFFFFFFFF; v[0] = 0;
    s_cpy(key, "SYSTEM\\CurrentControlSet\\Services\\"); s_cat(key, svc);
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, key, 0, KEY_READ, &k) != ERROR_SUCCESS) return 0;
    n = sizeof(*start);
    if (RegQueryValueExA(k, "Start", NULL, &t, (BYTE *)start, &n) != ERROR_SUCCESS || t != REG_DWORD) *start = 0xFFFFFFFF;
    n = sizeof(v) - 1;
    if (RegQueryValueExA(k, "ImagePath", NULL, &t, (BYTE *)v, &n) != ERROR_SUCCESS || (t != REG_SZ && t != REG_EXPAND_SZ)) n = 0;
    v[n] = 0;
    RegCloseKey(k);
    GetWindowsDirectoryA(win, MAX_PATH);
    if (!v[0]) { s_cpy(path, win); s_cat(path, "\\SYSTEM32\\DRIVERS\\"); s_cat(path, deflt); return 1; }
    while (v[i] && "\\SYSTEMROOT\\"[i] && up(v[i]) == "\\SYSTEMROOT\\"[i]) i++;
    if (i == 12) { s_cpy(path, win); s_cat(path, v + 11); return 1; }
    for (i = 0; v[i] && "%SYSTEMROOT%"[i] && up(v[i]) == "%SYSTEMROOT%"[i]; i++) ;
    if (i == 12) { s_cpy(path, win); s_cat(path, v + 12); return 1; }
    if (v[0] == '\\' && v[1] == '?' && v[2] == '?' && v[3] == '\\') { s_cpy(path, v + 4); return 1; }
    if (v[1] == ':') { s_cpy(path, v); return 1; }
    if (v[0] == '\\') { path[0] = win[0]; path[1] = ':'; path[2] = 0; s_cat(path, v); return 1; }
    s_cpy(path, win); s_cat(path, "\\"); s_cat(path, v);   /* relative to SystemRoot */
    return 1;
}
static int fatwin_file(char *p)
{
    static const char *sig[2] = { "fatwin", "fatnt" };
    static const char *svc[2][2] = { { "fatwin", "FATWIN.SYS" }, { "fatnt", "FATNT.SYS" } };
    char ff[MAX_PATH + 32]; DWORD st; int i;
    ff[0] = 0;
    if (svc_file("Fastfat", "FASTFAT.SYS", ff, &st) && st < 4) { s_cpy(p, ff); return file_has(ff, sig, 2, 1) > 0; }
    for (i = 0; i < 2; i++)
        if (svc_file(svc[i][0], svc[i][1], p, &st) && st < 4) return file_has(p, sig, 2, 1) > 0;
    if (!ff[0]) { GetSystemDirectoryA(ff, MAX_PATH); s_cat(ff, "\\DRIVERS\\FASTFAT.SYS"); }
    s_cpy(p, ff);
    return file_has(ff, sig, 2, 1) > 0;
}
static int fatwin_installed(void) { char p[MAX_PATH + 32]; return fatwin_file(p); }

/* link time of a PE file, 0 if it cannot be read */
static DWORD pe_time(const char *path)
{
    BYTE b[0x400]; DWORD n = 0, pe, t = 0;
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    if (!ReadFile(h, b, sizeof(b), &n, NULL)) n = 0;
    CloseHandle(h);
    if (n < 0x40 || b[0] != 'M' || b[1] != 'Z') return 0;
    pe = *(DWORD *)(b + 0x3C);
    if (pe < 0x40 || pe > n || n - pe < 12 || b[pe] != 'P' || b[pe + 1] != 'E') return 0;
    t = *(DWORD *)(b + pe + 8);
    return t;
}
/* 1 when the installed FATWIN / FATNT was built before the FATWIN.SYS in the setup folder. The
   version number is no help: builds with the same number differ. */
static int fatwin_old(const char *src)
{
    char p[MAX_PATH + 32], n[MAX_PATH + 32]; DWORD a, b;
    if (!fatwin_file(p)) return 0;
    s_cpy(n, src); s_cat(n, "FATWIN.SYS");
    a = pe_time(p); b = pe_time(n);
    return b && a < b;
}
/* The new driver takes the name of the installed one, so the services and FASTFAT.SAV stay as
   they are. It is copied beside it first; the old one is kept as FATWIN.OLD. A loaded driver can
   be renamed. Returns 0 with the old driver in place when a step fails. */
static int fatwin_update(const char *src)
{
    char p[MAX_PATH + 32], n[MAX_PATH + 32], t[MAX_PATH + 48], o[MAX_PATH + 48]; int i, s = 0;
    if (!fatwin_file(p)) return 0;
    s_cpy(n, src); s_cat(n, "FATWIN.SYS");
    for (i = 0; p[i]; i++) if (p[i] == '\\') s = i + 1;
    s_cpy(t, p); t[s] = 0; s_cpy(o, t); s_cat(t, "FATWIN.NEW"); s_cat(o, "FATWIN.OLD");
    SetFileAttributesA(t, FILE_ATTRIBUTE_NORMAL); DeleteFileA(t);
    if (!CopyFileA(n, t, FALSE)) { DeleteFileA(t); return 0; }
    SetFileAttributesA(t, FILE_ATTRIBUTE_NORMAL);
    if (pe_time(t) != pe_time(n)) { DeleteFileA(t); return 0; }
    SetFileAttributesA(o, FILE_ATTRIBUTE_NORMAL); DeleteFileA(o);
    if (!MoveFileA(p, o)) { DeleteFileA(t); return 0; }
    if (!MoveFileA(t, p)) { MoveFileA(o, p); DeleteFileA(t); return 0; }
    return 1;
}

/* asks, then runs FATINST.EXE from the setup folder (it finds FATWIN.SYS beside itself);
   returns 1 when FATWIN is installed, 0 when the user said no; fails on an error */
static int fatwin_install(const char *src)
{
    char exe[MAX_PATH + 32], cmd[MAX_PATH + 40], ver[16]; STARTUPINFOA si; PROCESS_INFORMATION pi; DWORD code = 1;
    int i;
    for (i = 0; i < 2; i++) {
        s_cpy(exe, src); s_cat(exe, i ? "FATWIN.SYS" : "FATINST.EXE");
        if (GetFileAttributesA(exe) == 0xFFFFFFFF) {
            g_msg[0] = 0; s_cat(g_msg, i ? "FATWIN.SYS" : "FATINST.EXE");
            s_cat(g_msg, " is missing. Windows NT needs FATWIN to read the FAT32 disk X:; run PSE36SET from "
                         "the folder NT of the release, which holds FATWIN.SYS and FATINST.EXE.");
            fail(g_msg);
        }
    }
    win_name(ver);
    g_msg[0] = 0;
    s_cat(g_msg, "FATWIN 1.4 is needed.\n\nPSE36NT puts the memory above 4 GB on one FAT32 disk, X:, and "
                 "Windows "); s_cat(g_msg, ver);
    s_cat(g_msg, " cannot read FAT32 by itself. FATWIN is a FAT12 / FAT16 / FAT32 file system driver (by "
                 "ages2001, GPL-2.0) that does, and it also serves the FAT disks you have now.\n\n"
                 "Setup will run FATINST.EXE from this folder: it puts FATWIN.SYS in the place of "
                 "system32\\drivers\\FASTFAT.SYS and keeps the original as FASTFAT.SAV. FATWIN stays installed "
                 "when PSE36NT is removed; FATINST /U puts the original driver back.\n\n"
                 "Install FATWIN now?");
    if (!ask(g_msg, "Install &FATWIN", "Cancel", IDI_QUESTION)) return 0;
    s_cpy(exe, src); s_cat(exe, "FATINST.EXE");
    s_cpy(cmd, "\""); s_cat(cmd, exe); s_cat(cmd, "\"");
    for (i = 0; i < (int)sizeof(si); i++) ((char *)&si)[i] = 0;
    si.cb = sizeof(si); si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE;
    if (!CreateProcessA(exe, cmd, NULL, NULL, FALSE, DETACHED_PROCESS, NULL, src, &si, &pi))
        fail("Setup cannot start FATINST.EXE. PSE36NT has not been installed.");
    WaitForSingleObject(pi.hProcess, INFINITE);
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    if (code || !fatwin_installed())
        fail("FATWIN could not be installed (FATINST.EXE reported an error). PSE36NT has not been installed.\n\n"
             "Run FATINST.EXE from a command prompt to see the reason.");
    return 1;
}
#endif

/* ------------------------------------------------------------------ install --------- */
static void __attribute__((unused)) install(void)
{
    char src[MAX_PATH], a[MAX_PATH + 32], b[MAX_PATH + 32], kname[300], ver[16];
    DWORD ea, eb, ec, ed, disp; HKEY k, p; int i, later = 0, fw = 1, fwnew = 0, fwold = 0, ui_stopped;
    (void)fw; (void)fwold;

    win_name(ver);
    kname[0] = 0;
    if (!has_cpuid()) fail("This processor does not support PSE-36 (it has no CPUID instruction).\n\n"
                           "PSE36NT cannot be installed.");
    cpuid(0, &ea, &eb, &ec, &ed);
    if (ea >= 1) cpuid(1, &ea, &eb, &ec, &ed); else ed = 0;
    if (!(ed & (1u << 3)) || !(ed & (1u << 17)))
        fail("This processor does not support PSE-36 (Page Size Extension, 36-bit; "
             "CPUID function 1, EDX bit 17).\n\nPSE36NT reaches the memory above 4 GB through "
             "PSE-36 and cannot be installed on this computer.");
#ifdef P36_FAM_2KXP
    if (pae_kernel(kname)) {
        g_msg[0] = 0;
        s_cat(g_msg, "Windows is running its PAE kernel");
        if (kname[0]) { s_cat(g_msg, " ("); s_cat(g_msg, kname); s_cat(g_msg, ")"); }
        s_cat(g_msg, ": its file is a PAE build (ntkrnlpa.exe / ntkrpamp.exe).\n\nPSE36NT works only "
                     "with the standard (non-PAE) kernel, so it cannot be installed now.\n\nTo use it, "
                     "start Windows with the standard kernel, for example with /NOPAE in BOOT.INI (on XP SP2 "
                     "and later /NOPAE /EXECUTE instead of /NOEXECUTE=...). Then run PSE36SET again.");
        fail(g_msg);
    }
    /* not installed: a power device left behind by an earlier copy (its service gone) goes
       now, so that the driver reports a fresh one at the restart */
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, SVC, 0, KEY_READ, &k) == ERROR_SUCCESS) RegCloseKey(k);
    else power_device_remove();
#endif

    dir_of_exe(src);
    for (i = 0; i < NFILES; i++) {
        s_cpy(a, src); s_cat(a, files[i]);
        if (GetFileAttributesA(a) == 0xFFFFFFFF) {
            g_msg[0] = 0; s_cat(g_msg, files[i]);
            s_cat(g_msg, " is missing. Run PSE36SET from the folder that holds " DRVFILE ", "
                         "PSE36UI.EXE, PSE36UI.DLL and PSE36UNI.EXE.");
            fail(g_msg);
        }
    }
    if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, SVC, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &k, &disp) != ERROR_SUCCESS)
        fail("Setup cannot write the registry. Log on as an administrator and run PSE36SET again.");
    g_msg[0] = 0;
    s_cat(g_msg, "This computer can run PSE36NT: the processor has PSE-36");
    if (kname[0]) { s_cat(g_msg, " and Windows "); s_cat(g_msg, ver); s_cat(g_msg, " runs the standard kernel ("); s_cat(g_msg, kname); s_cat(g_msg, ")"); }
    s_cat(g_msg, ".\n\nSetup will\n"
                 "- copy PSE36NT.SYS to system32\\drivers, and PSE36UI.EXE, PSE36UI.DLL and the "
                 "uninstaller PSE36UNI.EXE to system32;\n"
                 "- add the PSE36NT driver (started with Windows);\n"
                 "- start PSE36UI at every logon (it adds the RAM with PSE36 to the RAM line of ");
    s_cat(g_msg, g_major < 4 ? "Program Manager's About box);" : "System Properties);");
#ifdef P36_FAM_NT
    fw = fatwin_installed();
    if (!fw) s_cat(g_msg, "\n- install FATWIN 1.4, the FAT32 driver that Windows NT needs for X: (asked next);");
    else if ((fwold = fatwin_old(src)) != 0)
        s_cat(g_msg, "\n- update FATWIN, which reads the FAT32 disk X: (the installed one is older than the one in "
                     "this folder; it is kept as FATWIN.OLD);");
    else s_cat(g_msg, "\n- use FATWIN, which is installed, for the FAT32 disk X:;");
#endif
#ifdef P36_FAM_2KXP
    s_cat(g_msg, "\n- keep hibernation: at a hibernation X:'s data is saved to PSE36HIB.* files in the Windows "
                 "folder (as much free space as data on X: is needed) and put back at resume.");
#endif
    s_cat(g_msg, "\n\nAfter the next restart the memory above 4 GB is one FAT32 disk, X:, and Windows pages to "
                 "it: PSE36NT puts paging files on X: at every start (X:\\PF01\\pagefile.sys, ...; up to "
                 "4095 MB each). Install PSE36NT 1.0 now?");
    if (!ask(g_msg, "&Install", "Cancel", IDI_QUESTION)) { RegCloseKey(k); if (disp == REG_CREATED_NEW_KEY) RegDeleteKeyA(HKEY_LOCAL_MACHINE, SVC); ExitProcess(0); }
#ifdef P36_FAM_NT
    if (!fw) {
        if (!fatwin_install(src)) { RegCloseKey(k); if (disp == REG_CREATED_NEW_KEY) RegDeleteKeyA(HKEY_LOCAL_MACHINE, SVC); ExitProcess(0); }
        fwnew = 1;
    } else if (fwold && !fatwin_update(src)) {
        RegCloseKey(k); if (disp == REG_CREATED_NEW_KEY) RegDeleteKeyA(HKEY_LOCAL_MACHINE, SVC);
        fail("Setup cannot replace the older FATWIN in system32\\drivers; it was left as it is. PSE36NT has not "
             "been installed.\n\nCheck the free space on the Windows drive and run PSE36SET again.");
    }
#endif
    cancel_pending_deletes();
    ui_stopped = stop_ui();
    for (i = 0; i < NFILES; i++) {
        s_cpy(a, src); s_cat(a, files[i]);
        target(b, i);
        if (!put_file(a, b, i != 2 || ui_stopped, &later)) {    /* files[2]: PSE36UI.DLL */
            RegCloseKey(k);
            g_msg[0] = 0; s_cat(g_msg, "Setup cannot copy "); s_cat(g_msg, files[i]);
            s_cat(g_msg, " to "); s_cat(g_msg, b); s_cat(g_msg, ".");
            fail(g_msg);
        }
    }
    set_dword(k, "Type", 1); set_dword(k, "Start", 1); set_dword(k, "ErrorControl", 1);
    s_cpy(a, "System32\\drivers\\PSE36NT.SYS");
    RegSetValueExA(k, "ImagePath", 0, REG_EXPAND_SZ, (BYTE *)a, s_len(a) + 1);
    if (RegCreateKeyExA(k, "Parameters", 0, NULL, 0, KEY_ALL_ACCESS, NULL, &p, &disp) == ERROR_SUCCESS) RegCloseKey(p);
    RegCloseKey(k);

    if (g_major >= 4 &&                                 /* Add/Remove Programs entry */
        RegCreateKeyExA(HKEY_LOCAL_MACHINE, ARPK, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &k, &disp) == ERROR_SUCCESS) {
        set_sz(k, "DisplayName", "PSE36NT 1.0 (RAM above 4 GB as disk X: with paging files)");
        GetSystemDirectoryA(a, MAX_PATH); s_cat(a, "\\PSE36UNI.EXE");
        set_sz(k, "UninstallString", a);
        set_sz(k, "DisplayVersion", "1.0");
        set_sz(k, "Publisher", "RDC");
        set_dword(k, "NoModify", 1); set_dword(k, "NoRepair", 1);
        RegCloseKey(k);
    }
#ifdef P36_FAM_NT
    if (g_major < 4) userinit(1); else
#endif
    if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, RUNK, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &k, &disp) == ERROR_SUCCESS) {
        set_sz(k, "PSE36UI", "PSE36UI.EXE");
        RegCloseKey(k);
    }

    g_msg[0] = 0;
    s_cat(g_msg, fwnew ? "PSE36NT 1.0 and FATWIN 1.4 are installed." :
                 fwold ? "PSE36NT 1.0 is installed and FATWIN is updated." : "PSE36NT 1.0 is installed.");
    s_cat(g_msg, fwnew || fwold ? "\n\nWindows must be restarted to start them." : "\n\nWindows must be restarted to start it.");
    s_cat(g_msg, " The memory above 4 GB then appears as the "
                 "FAT32 disk X: (the next free letter if X: is in use) with its paging files, and ");
    s_cat(g_msg, g_major < 4 ? "Program Manager's About box" : "System Properties");
    s_cat(g_msg, " shows the RAM together with it.\n\nX: is empty at every start; PSE36NT sets up its paging "
                 "files again each time, so do not change them in Control Panel. Paging files on other disks "
                 "stay as they are.");
    s_cat(g_msg, g_major < 4 ? "\n\nTo remove PSE36NT later, run PSE36UNI.EXE (File, Run)."
                             : "\n\nTo remove PSE36NT later, use Add/Remove Programs, or run PSE36UNI.EXE.");
    if (later) s_cat(g_msg, "\n\nSome files were in use; they are replaced at the restart.");
#ifdef P36_FAM_2KXP
    s_cat(g_msg, "\n\nHibernation: X:'s data is saved to PSE36HIB.* in the Windows folder when you hibernate, "
                 "and put back at resume; without enough free space the hibernation is refused.");
#endif
    restart_ask(g_msg);
}

/* ------------------------------------------------------------------ remove ---------- */
/* "?:\\PFnn\\pagefile.sys ...": a paging file that PSE36NT put on its disk */
static int pf_ours(const char *e)
{
    return e[0] && e[1] == ':' && e[2] == '\\' && up(e[3]) == 'P' && up(e[4]) == 'F' &&
           e[5] >= '0' && e[5] <= '9' && e[6] >= '0' && e[6] <= '9' && e[7] == '\\' &&
           s_ihas(e + 8, "PAGEFILE.SYS") && up(e[8]) == 'P';
}

/* paging files on the PSE36NT disk come out of PagingFiles; if none is left, one on the
   system drive takes their place */
static void pagefiles(void)
{
    static char v[2048], o[2100], dev[256]; HKEY k; char drv[3]; DWORD t, n = sizeof(v) - 2, on = 0; int i;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, MMK, 0, KEY_READ | KEY_WRITE, &k) != ERROR_SUCCESS) return;
    if (RegQueryValueExA(k, "PagingFiles", NULL, &t, (BYTE *)v, &n) == ERROR_SUCCESS && t == REG_MULTI_SZ) {
        v[n] = 0; v[n + 1] = 0;
        for (i = 0; v[i]; i += s_len(v + i) + 1) {
            int ours = 0;
            drv[0] = v[i]; drv[1] = ':'; drv[2] = 0;
            if (pf_ours(v + i)) ours = 1;
            if (v[i + 1] == ':' && QueryDosDeviceA(drv, dev, sizeof(dev)) && s_ihas(dev, "PSE36Disk")) ours = 1;
            if (!ours) { s_cpy(o + on, v + i); on += (DWORD)s_len(v + i) + 1; }
        }
        if (!on) {
            MEMORYSTATUS ms; char sys[MAX_PATH];
            ms.dwLength = sizeof(ms); GlobalMemoryStatus(&ms);
            GetSystemDirectoryA(sys, MAX_PATH);
            o[0] = sys[0]; o[1] = 0; s_cat(o, ":\\pagefile.sys ");
            s_dec(o, (DWORD)(ms.dwTotalPhys >> 20) + 12); s_cat(o, " ");
            s_dec(o, (DWORD)(ms.dwTotalPhys >> 20) * 2);
            on = (DWORD)s_len(o) + 1;
        }
        o[on++] = 0;
        RegSetValueExA(k, "PagingFiles", 0, REG_MULTI_SZ, (BYTE *)o, on);
    }
    RegCloseKey(k);
}

static void removeit(void)
{
    char b[MAX_PATH + 32]; HKEY k; int i, hib = 0;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, SVC, 0, KEY_ALL_ACCESS, &k) != ERROR_SUCCESS)
        fail("PSE36NT is not installed, or this account may not change it (log on as an administrator).");
    if (!ask("Remove PSE36NT 1.0?\n\nThe driver, PSE36UI and their files are removed at the next restart, "
             "together with the disk X: and everything on it. Its paging files are taken out of the "
             "paging-file settings (if no other is left, one on the system drive takes their place)."
#ifdef P36_FAM_NT
             "\n\nFATWIN, the FAT32 driver, stays installed; FATINST /U removes it."
#else
             "\n\nThe hibernation save files PSE36HIB.* are deleted too."
#endif
             , "&Remove", "Cancel", IDI_QUESTION)) { RegCloseKey(k); ExitProcess(0); }
    RegCloseKey(k);
#ifdef P36_FAM_2KXP
    hiber_files();                                      /* before the key goes: HiberPath */
    power_device_remove();
    hib = hiber_off();
#endif
    if (del_tree(HKEY_LOCAL_MACHINE, SVC) != ERROR_SUCCESS) {
        /* a key that cannot go now (in use): the driver is disabled instead */
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, SVC, 0, KEY_ALL_ACCESS, &k) != ERROR_SUCCESS || !set_dword(k, "Start", 4))
            fail("Setup cannot remove the registry entries. Log on as an administrator and run PSE36SET /REMOVE again.");
        RegCloseKey(k);
    }
    pagefiles();
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, RUNK, 0, KEY_ALL_ACCESS, &k) == ERROR_SUCCESS) {
        RegDeleteValueA(k, "PSE36UI"); RegCloseKey(k);
    }
#ifdef P36_FAM_NT
    userinit(0);
#endif
    RegDeleteKeyA(HKEY_LOCAL_MACHINE, ARPK);
    stop_ui();
    for (i = 0; i < NFILES; i++) { target(b, i); del_file(b); }
    restart_ask(hib ? "PSE36NT has been removed.\n\nWindows must be restarted: its files and the disk X: go away "
                      "at the restart.\n\nHibernation has been turned off, as X: can no longer be saved until "
                      "the restart; turn it on again in Power Options afterwards if you use it."
                    : "PSE36NT has been removed.\n\nWindows must be restarted: its files and the disk X: go away "
                      "at the restart.");
}

void start(void)
{
    DWORD v = GetVersion();
    char *c = GetCommandLineA();
    g_9x = (v & 0x80000000u) != 0;
    g_major = v & 0xFF; g_minor = (v >> 8) & 0xFF;
    family_check();
#ifdef P36_UNINSTALL
    (void)c; removeit();                                /* PSE36UNI.EXE */
#else
    if (s_ihas(c, "/REMOVE") || s_ihas(c, "-REMOVE")) removeit();
    else install();
#endif
    ExitProcess(0);
}
