/*
 * shimapi530.c - RetroExtender shim, batch 530: "is this a 64-bit Windows?"
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   IsWow64Process IsWow64Process2 GetNativeSystemInfo GetSystemWow64Directory
 *   Wow64Disable/Revert/EnableWow64FsRedirection (shimapi205.c asks here)
 *   IsOS(OS_WOW6432) (shimapi14.c asks here: NSIS)
 *
 * The set-ups of x64 programs are 32-bit programs.  They ask whether Windows is
 * a 64-bit one and stop when it is not, although RetroExtender runs the program
 * they bring (REX64\, docs/REX64.md).  No is the true answer, and it stays the
 * answer for every program, except for one that brings an x64 program and whose
 * user says so:
 *
 *   profile [RetroExtender] X64=yes | no | ask (REXCFG; nothing: ask)
 *
 * ask: a box, once for a set-up, and only when REX64\ is there and something
 * speaks for an x64 program:
 *   - the name of the set-up, or of the one that started it, has win64, x64,
 *     amd64 ... in it (a reason to ask, never to decide), or
 *   - it was unpacked into the folder for temporary files and an x64 program
 *     lies beside it or one folder below (Firefox: core\firefox.exe).
 * The answer goes into the profile; what the set-up starts has the same one.
 * A set-up that was told to be silent is not asked for, the answer is no.
 *
 * A program that removes another (unins*.exe, uninst*.exe, helper.exe) and has
 * an x64 program beside it or one folder above says yes without a question: it
 * was installed that way.
 *
 * With yes the rest fits: there is one registry and one "Program Files" on this
 * Windows, for 32-bit programs and in REX64 (KEY_WOW64_64KEY / _32KEY are taken
 * and change nothing), nothing is redirected in the system's folder, and the
 * 32-bit system folder is the system folder.  Programs that REX64 runs are the
 * 64-bit processes.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexini.h"
#include "rexlegacy.h"

void rexsh_trace(const char *what, const char *s, DWORD a, DWORD b);
DWORD rexsh_cpu_ext(DWORD leaf);                                         /* shimapi35.c */
int rexsh_home(char *out);                                               /* shimapi140.c: RetroExtender's folder with a trailing backslash */
DWORD WINAPI rex_GetShortPathNameA(LPCSTR l, LPSTR s, DWORD n);
BOOL WINAPI rex_QueryFullProcessImageNameA(HANDLE p, DWORD f, LPSTR b, PDWORD n);
#define REXAPI
#ifndef REX_PROFILE_SECTION
#define REX_PROFILE_SECTION "RetroExtender"
#endif

static int low530(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static const char *leaf530(const char *p) { const char *q = p; for (; *p; p++) if (*p == '\\' || *p == '/' || *p == ':') q = p + 1; return q; }
static int has530(const char *s, const char *t)                          /* t in s, no matter how it is written */
{
    int i; for (; *s; s++) { for (i = 0; t[i] && low530((unsigned char)s[i]) == t[i]; i++) ; if (!t[i]) return 1; } return 0;
}

/* a Windows that is a 64-bit one itself: every answer is its own */
static int real530(void)
{
#ifdef _WIN64
    return 1;
#else
    typedef BOOL (WINAPI *P)(HANDLE, PBOOL); static int r = -1; P f; BOOL on = FALSE;
    if (r < 0) { f = (P)rexl_proc("KERNEL32.DLL", "IsWow64Process"); r = f && f(GetCurrentProcess(), &on) && on; }
    return r;
#endif
}
/* an x64 program (no DLL) on a Windows that does not run it: its subsystem, else 0 */
int rexsh_x64_file(const char *f)
{
    BYTE b[0x60]; DWORD n = 0, o; int r = 0; HANDLE h; if (real530()) return 0;
    h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); if (h == INVALID_HANDLE_VALUE) return 0;
    if (ReadFile(h, b, 0x40, &n, NULL) && n == 0x40 && *(WORD *)b == 0x5A4D && (o = *(DWORD *)(b + 0x3C)) < 0x10000000UL && SetFilePointer(h, (LONG)o, NULL, FILE_BEGIN) == o &&
        ReadFile(h, b, 0x60, &n, NULL) && n == 0x60 && *(DWORD *)b == 0x4550 && *(WORD *)(b + 4) == 0x8664 && !(*(WORD *)(b + 22) & 0x2000)) r = *(WORD *)(b + 24 + 68);
    CloseHandle(h); return r;
}
/* DIR (with a trailing backslash) has an x64 program, or one of its folders has (below) */
static int dir530(const char *dir, int below)
{
    char p[MAX_PATH]; WIN32_FIND_DATAA d; HANDLE h; int L = lstrlenA(dir), r = 0, k = 0;
    if (L > MAX_PATH - 20) return 0; lstrcpyA(p, dir); lstrcpyA(p + L, "*.*");
    h = FindFirstFileA(p, &d); if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        int n = lstrlenA(d.cFileName); if (d.cFileName[0] == '.' || L + n > MAX_PATH - 8) continue; lstrcpyA(p + L, d.cFileName);
        if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (below) { lstrcatA(p, "\\"); r = dir530(p, 0); } }
        else if (n > 4 && !lstrcmpiA(d.cFileName + n - 4, ".exe")) r = rexsh_x64_file(p) != 0;
    } while (!r && ++k < 2000 && FindNextFileA(h, &d));
    FindClose(h); return r;
}
/* what a name says: 1 for x64, 2 for 32 bits as well */
static int name530(const char *f)
{
    static const char *const a[] = { "win64", "x64", "amd64", "x86_64", "x86-64", "64bit", "64-bit", "64_bit" }, *const b[] = { "win32", "32bit", "32-bit", "ia32", "i386", "x32" }; int i, r = 0;
    f = leaf530(f); if (has530(f, "arm64") || has530(f, "aarch64")) return 0;
    for (i = 0; i < 8; i++) if (has530(f, a[i])) r |= 1;
    for (i = 0; i < 6; i++) if (has530(f, b[i])) r |= 2;
    if (has530(f, "x86") && !has530(f, "x86_64") && !has530(f, "x86-64")) r |= 2;
    return r;
}
static int quiet530(void)                                                /* told to be silent */
{
    static const char *const s[] = { " /s", " -s", " -ms", " /silent", " /verysilent", " /quiet", " --silent", " --quiet", " /qn", " -q", " /q" }; const char *c = GetCommandLineA(); int i, k;
    for (i = 0; i < 11; i++) { const char *p = c; for (; *p; p++) { for (k = 0; s[i][k] && low530((unsigned char)p[k]) == s[i][k]; k++) ; if (!s[i][k] && (!p[k] || p[k] == ' ' || p[k] == '"')) return 1; } }
    return 0;
}
static int below_temp530(const char *f)
{
    char t[MAX_PATH], a[MAX_PATH], b[MAX_PATH]; DWORD n = GetTempPathA(MAX_PATH, t); if (!n || n >= MAX_PATH) return 0;
    if (!rex_GetShortPathNameA(t, a, MAX_PATH)) lstrcpyA(a, t); if (!rex_GetShortPathNameA(f, b, MAX_PATH)) rexl_strcpyn(b, f, MAX_PATH); n = lstrlenA(a);
    return n > 3 && !rexl_strnicmp(a, b, (int)n);
}
static int longmode530(void)                                             /* the processor's own 64 bits */
{
#if !defined(_WIN64)
    typedef BOOL (WINAPI *P)(DWORD); (void)sizeof(P);
    return rexsh_cpu_ext(0x80000001UL) >> 29 & 1;
#else
    return 1;
#endif
}
static void env530(void)                                                 /* the variables a 32-bit program has on a 64-bit Windows */
{
    char p[MAX_PATH]; DWORD n = GetEnvironmentVariableA("ProgramFiles", p, MAX_PATH); SetEnvironmentVariableA("PROCESSOR_ARCHITEW6432", "AMD64");
    if (n && n < MAX_PATH) { SetEnvironmentVariableA("ProgramW6432", p); SetEnvironmentVariableA("ProgramFiles(x86)", p); }
}
static int find530(void)
{
    char exe[MAX_PATH], prof[MAX_PATH], v[16], d[MAX_PATH], home[MAX_PATH], m[900]; const char *b, *c; int k, up, h; DWORD n;
    if (real530()) return 0;
    if (!rexsh_home(home) || lstrlenA(home) > MAX_PATH - 20) return 0; lstrcatA(home, "REX64\\REX64.EXE"); if (GetFileAttributesA(home) == 0xFFFFFFFFUL) return 0;
    n = GetModuleFileNameA(NULL, exe, MAX_PATH); if (!n || n >= MAX_PATH) return 0;
    b = leaf530(exe); if (!rexl_strnicmp(b, "REX64", 5) || rexl_own_exe(b)) return 0;      /* RetroExtender's own: what REX64 runs is told by SYSTEM64\KERNEL32.DLL */
    v[0] = 0; n = GetEnvironmentVariableA("REX_PROFILE", prof, MAX_PATH); if (!n || n >= MAX_PATH) prof[0] = 0;
    if (prof[0]) GetPrivateProfileStringA(REX_PROFILE_SECTION, "X64", "", v, sizeof v, prof);
    if (!lstrcmpiA(v, "yes")) { rexsh_trace("64-bit Windows: yes, says the profile", prof, 0, 0); return 1; } if (!lstrcmpiA(v, "no")) return 0;
    /* one that removes: its own folder, or the one an uninstaller of NSIS that copied itself was started for */
    lstrcpyA(d, exe); d[b - exe] = 0;
    for (c = GetCommandLineA(); *c && !(c[0] == '_' && c[1] == '?' && c[2] == '='); c++) ;
    if (*c) { for (k = 0, c += 3; c[k] && c[k] != '"' && k < MAX_PATH - 2; k++) d[k] = c[k]; while (k && d[k - 1] == ' ') k--; if (k && d[k - 1] != '\\') d[k++] = '\\'; d[k] = 0; }
    if (*c || !rexl_strnicmp(b, "unins", 5) || !lstrcmpiA(b, "helper.exe")) {
        for (up = 0; up < 2 && lstrlenA(d) > 3; up++) { if (dir530(d, 0)) { rexsh_trace("64-bit Windows: yes, it removes an x64 program", d, 0, 0); return 1; } k = lstrlenA(d) - 1; while (k && d[k - 1] != '\\') k--; d[k] = 0; }
        return 0;
    }
    h = name530(exe) | (prof[0] ? name530(prof) : 0);
    if (!(h & 1) && !(below_temp530(exe) && dir530(d, 1))) return 0;
    if (quiet530()) { rexsh_trace("64-bit Windows: no (a silent set-up is not asked for)", exe, (DWORD)h, 0); return 0; }
    wsprintfA(m, "%.200s\n\nThis set-up installs a 64-bit program. RetroExtender can run it on this computer%s.\n\nTell the set-up that this is a 64-bit Windows?\n\n"
        "No: it is told the truth, and installs its 32-bit version if it has one.", leaf530(exe), longmode530() ? "" : ", but slowly: this processor has no 64-bit mode");
    k = lstrlenA(m); (void)k;
    k = MessageBoxA(NULL, m, "RetroExtender", MB_YESNO | MB_ICONQUESTION | MB_SETFOREGROUND | MB_TASKMODAL | ((h & 1) && !(h & 2) ? 0 : MB_DEFBUTTON2)) == IDYES;
    rexsh_trace(k ? "64-bit Windows: yes, says the user" : "64-bit Windows: no, says the user", exe, (DWORD)h, 0);
    if (prof[0]) { WritePrivateProfileStringA(REX_PROFILE_SECTION, "X64", k ? "yes" : "no", prof); WritePrivateProfileStringA(NULL, NULL, NULL, prof); }
    return k;
}
/* 1: this program is told that Windows is a 64-bit one (x64) */
int rexsh_says64(void)
{
    static volatile LONG state; static int ans; static DWORD who; DWORD e; LONG s;      /* 0 nobody asked, 1 being asked, 2 known */
    if (state == 2) return ans;
    e = GetLastError(); s = InterlockedExchange((LONG *)&state, 1);
    if (s == 2) { state = 2; return ans; }
    if (s == 1) { if (who == GetCurrentThreadId()) return 0; while (state == 1) Sleep(20); SetLastError(e); return ans; }      /* (the box itself asks: no) */
    who = GetCurrentThreadId(); ans = find530(); if (ans) env530(); state = 2; SetLastError(e); return ans;
}
/* a process that REX64 runs is a 64-bit one */
static int by_rex64(HANDLE h)
{
    char p[MAX_PATH]; DWORD n = MAX_PATH; const char *b; if (h == GetCurrentProcess() || !rex_QueryFullProcessImageNameA(h, 0, p, &n)) return 0;
    b = leaf530(p); return !lstrcmpiA(b, "REX64.EXE") || !lstrcmpiA(b, "REX64W.EXE");
}
REXAPI BOOL WINAPI rex_IsWow64Process(HANDLE h, PBOOL wow)
{
    typedef BOOL (WINAPI *P)(HANDLE, PBOOL); P f = (P)rexl_proc("KERNEL32.DLL", "IsWow64Process");
    if (f && (real530() || !f(h, wow))) return f(h, wow);                /* (a wrong handle: the system's error) */
    if (!wow) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    *wow = rexsh_says64() && !by_rex64(h); return TRUE;
}
/* (Windows 10 1709) the machine of the process under WOW64, else 0, and the computer's.  NSIS's RunningX64 asks this first; a stub's FALSE with the
 * machine left at 0 made Notepad++'s installer take NT 3.1 for 64-bit Windows (it ran "C:\WINNT31\SysWOW64\regsvr32.exe") */
REXAPI BOOL WINAPI rex_IsWow64Process2(HANDLE h, USHORT *proc, USHORT *native)
{
    typedef BOOL (WINAPI *P)(HANDLE, USHORT *, USHORT *); P f = (P)rexl_proc("KERNEL32.DLL", "IsWow64Process2"); int yes;
    if (f) return f(h, proc, native);
#ifdef _WIN64
    { typedef BOOL (WINAPI *Q)(HANDLE, PBOOL); Q q = (Q)rexl_proc("KERNEL32.DLL", "IsWow64Process"); BOOL on = FALSE; if (q && !q(h, &on)) return FALSE; if (proc) *proc = on ? 0x014C : 0; if (native) *native = 0x8664; (void)yes; return TRUE; }
#else
    if (real530()) { typedef BOOL (WINAPI *Q)(HANDLE, PBOOL); BOOL on = FALSE; if (!((Q)rexl_proc("KERNEL32.DLL", "IsWow64Process"))(h, &on)) return FALSE; if (proc) *proc = on ? 0x014C : 0; if (native) *native = 0x8664; return TRUE; }
    yes = rexsh_says64(); if (proc) *proc = yes && !by_rex64(h) ? 0x014C : 0; if (native) *native = yes ? 0x8664 : 0x014C; return TRUE;      /* 0: IMAGE_FILE_MACHINE_UNKNOWN, not a WOW64 process */
#endif
}
REXAPI void WINAPI rex_GetNativeSystemInfo(LPSYSTEM_INFO si)
{
    typedef void (WINAPI *P)(LPSYSTEM_INFO); P f = (P)rexl_proc("KERNEL32.DLL", "GetNativeSystemInfo"); if (f) f(si); else GetSystemInfo(si);
    if (si && !real530() && rexsh_says64()) { *(WORD *)si = 9 /* PROCESSOR_ARCHITECTURE_AMD64 */; si->dwProcessorType = 8664; }
}
