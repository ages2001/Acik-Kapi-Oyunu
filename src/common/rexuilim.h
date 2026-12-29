/*
 * RetroExtender - the limits of a job on the user interface, enforced in the
 * limited process itself.  Shared by REX64.EXE (x64 programs) and REXSHIM.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 *
 * Why not by the kernel: Windows 2000 and XP take away ALL windows of other
 * programs as soon as a job has any one of these limits, not only with
 * JOB_OBJECT_UILIMIT_HANDLES (measured: GetClientRect of the desktop's window
 * fails with error 1400 for each of the eight limits alone).  A browser that
 * limits only the clipboard of its drawing process then draws nothing.
 *
 * How: the function of USER32 that would do the forbidden thing begins, in
 * this process's own copy of the page, with a jump to one that says no.  So
 * USER32's own use of it is stopped too (an edit field that copies).
 * UIL_OURS are the limits done this way; with one of the others (windows,
 * atoms) the kernel gets all of them, as the program said.
 */
#ifndef REXUILIM_H
#define REXUILIM_H
#define UIL_WINDOWS 1u
#define UIL_READCLIP 2u
#define UIL_WRITECLIP 4u
#define UIL_PARAMS 8u
#define UIL_DISPLAY 0x10u
#define UIL_ATOMS 0x20u
#define UIL_DESKTOP 0x40u
#define UIL_EXIT 0x80u
#define UIL_INJOB 0x80000000u       /* (between programs: it is in a job at all) */
#define UIL_OURS (UIL_READCLIP | UIL_WRITECLIP | UIL_PARAMS | UIL_DISPLAY | UIL_DESKTOP | UIL_EXIT)
static int uil_ours(DWORD f) { return f && !(f & ~UIL_OURS); }
static DWORD WINAPI uil_no1(DWORD a) { SetLastError(ERROR_ACCESS_DENIED); return 0; }
static DWORD WINAPI uil_no2(DWORD a, DWORD b) { SetLastError(ERROR_ACCESS_DENIED); return 0; }
static DWORD WINAPI uil_no6(DWORD a, DWORD b, DWORD c, DWORD d, DWORD e, DWORD f) { SetLastError(ERROR_ACCESS_DENIED); return 0; }
static DWORD WINAPI uil_no8(DWORD a, DWORD b, DWORD c, DWORD d, DWORD e, DWORD f, DWORD g, DWORD h) { SetLastError(ERROR_ACCESS_DENIED); return 0; }
static DWORD WINAPI uil_no3(DWORD a, DWORD b, DWORD c) { SetLastError(ERROR_ACCESS_DENIED); return 0; }
static LONG WINAPI uil_fail2(DWORD a, DWORD b) { return DISP_CHANGE_FAILED; }
static LONG WINAPI uil_fail5(DWORD a, DWORD b, DWORD c, DWORD d, DWORD e) { return DISP_CHANGE_FAILED; }
/* which actions of SystemParametersInfo change something (winuser.h); from 1000h on those with an odd number */
static int uil_sets(DWORD a) { static const BYTE set[] = { 2, 4, 6, 11, 13, 15, 17, 19, 20, 21, 23, 24, 26, 28, 29, 30, 32, 33, 34, 36, 37, 42, 44, 46, 47, 49, 51, 53, 55, 57, 59, 61, 63, 65, 67, 69, 71, 73, 75, 76, 77, 78, 81, 82, 85, 86, 87, 88, 90, 91, 93, 96, 97, 99, 101, 103, 105, 107, 109, 111, 113, 117, 119, 121, 123, 125, 127, 129, 131, 133, 135, 137, 139, 141 }; unsigned i; if (a >= 0x1000) return a & 1; for (i = 0; i < sizeof set; i++) if (set[i] == a) return 1; return 0; }
typedef BOOL (WINAPI *UILSPI)(UINT, UINT, PVOID, UINT);
/* the limits f from now on.  Returns those that could not be put in place (0: all).  UIL_PARAMS is the caller's: uil_sets says which call */
static DWORD uil_on(DWORD f)
{
    static const struct { DWORD f; const char *n; void *to; int need; } t[] = {
        { UIL_READCLIP, "GetClipboardData", (void*)uil_no1, 1 }, { UIL_WRITECLIP, "SetClipboardData", (void*)uil_no2, 1 },
        { UIL_DISPLAY, "ChangeDisplaySettingsA", (void*)uil_fail2, 0 }, { UIL_DISPLAY, "ChangeDisplaySettingsW", (void*)uil_fail2, 0 }, { UIL_DISPLAY, "ChangeDisplaySettingsExA", (void*)uil_fail5, 0 }, { UIL_DISPLAY, "ChangeDisplaySettingsExW", (void*)uil_fail5, 0 },
        { UIL_DESKTOP, "CreateDesktopA", (void*)uil_no6, 1 }, { UIL_DESKTOP, "CreateDesktopW", (void*)uil_no6, 1 }, { UIL_DESKTOP, "CreateDesktopExA", (void*)uil_no8, 0 }, { UIL_DESKTOP, "CreateDesktopExW", (void*)uil_no8, 0 }, { UIL_DESKTOP, "SwitchDesktop", (void*)uil_no1, 1 },
        { UIL_EXIT, "ExitWindowsEx", (void*)uil_no2, 1 } };
    HMODULE u = GetModuleHandleA("USER32.DLL"); DWORD left = f & ~(UIL_OURS & ~UIL_PARAMS), o; unsigned i; if (f && !u) u = LoadLibraryA("USER32.DLL");
    for (i = 0; i < sizeof t / sizeof *t; i++) if (f & t[i].f) {
        BYTE *p = u ? (BYTE*)GetProcAddress(u, t[i].n) : 0; if (!p) { if (t[i].need) left |= t[i].f; continue; }
        if (p[0] == 0xE9 && *(DWORD*)(p + 1) == (DWORD)t[i].to - (DWORD)(p + 5)) continue;
        if (!VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &o)) { left |= t[i].f; continue; }
        p[0] = 0xE9; *(DWORD*)(p + 1) = (DWORD)t[i].to - (DWORD)(p + 5); VirtualProtect(p, 5, o, &o); FlushInstructionCache(GetCurrentProcess(), p, 5); }
    return left;
}
#endif
