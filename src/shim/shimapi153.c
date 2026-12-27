/*
 * shimapi153.c - RetroExtender shim, batch 153: which common controls a
 *                program is told it has
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * On old systems programs get ReactOS's common controls beside them under the
 * name RXCOMCTL.DLL.  Two questions are open to a program that wants to know
 * what it can use: DllGetVersion of COMCTL32 and the version resource of
 * "comctl32.dll".  Windows XP and later answer both with 6.x when the
 * program's manifest asks for common controls 6 (the activation context sends
 * the bare name to the copy in WinSxS), with 5.8x otherwise.
 *
 * Measured on NT 3.1: PeaZip and every other Lazarus program read the version
 * of "comctl32.dll" at their start (LCL, GetFileVersion(comctl32)), found the
 * system's own 3.10 and took the way for controls before Internet Explorer 6:
 * image lists of the display's depth with a mask of one bit instead of 32-bit
 * ones with an alpha channel.
 *
 *   RexCcVersion                     DllGetVersion of RXCOMCTL.DLL (REXCORE's
 *                                    GetProcAddress, rxcc_proc)
 *   rexsh_ccfile / rexsh_ccver       used by the version functions of
 *                                    shimapi90.c
 * Nothing changes for a program that runs on the system's own COMCTL32.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

#ifndef REXAPI
#define REXAPI
#endif

int rexsh_cc6(void);                                             /* shimapi74.c */
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);   /* shimapi25.c */

/* the number of the controls 6 of the Windows version the program is told: Vista and later 6.10 */
static void six153(DWORD *ms, DWORD *ls)
{
    typedef BOOL (WINAPI *GV)(OSVERSIONINFOW *);
    HMODULE c = GetModuleHandleA("REXCORE.DLL"); GV gv = c ? (GV)GetProcAddress(c, "GetVersionExW") : NULL; OSVERSIONINFOW v;
    memset(&v, 0, sizeof v); v.dwOSVersionInfoSize = sizeof v;
    *ms = MAKELONG(0, 6); *ls = MAKELONG(5512, 2900);            /* Windows XP SP3 */
    if (!gv || !gv(&v) || v.dwPlatformId != 2) return;
    if (v.dwMajorVersion >= 6) { *ms = MAKELONG(10, 6); *ls = MAKELONG(v.dwBuildNumber == 7601 ? 17514 : v.dwBuildNumber == 6002 ? 18005 : 16384, v.dwBuildNumber); }
    else if (v.dwMajorVersion == 5 && v.dwMinorVersion == 2) *ls = MAKELONG(3959, 3790);
}
/* DLLVERSIONINFO: size, major, minor, build, platform; DLLVERSIONINFO2 adds flags and all four numbers in one */
REXAPI HRESULT WINAPI RexCcVersion(DWORD *v)
{
    typedef HRESULT (WINAPI *P)(DWORD *); HMODULE m = GetModuleHandleA("RXCOMCTL.DLL"); P p = m ? (P)GetProcAddress(m, "DllGetVersion") : NULL; HRESULT r; DWORD ms, ls;
    if (!p) return E_NOTIMPL;
    r = p(v);
    if (r != S_OK || !v || !rexsh_cc6()) return r;
    six153(&ms, &ls);
    v[1] = HIWORD(ms); v[2] = LOWORD(ms); v[3] = HIWORD(ls);
    if (v[0] >= 32) { v[6] = ls; v[7] = ms; }
    return r;
}
static int same153(const WCHAR *w, const char *a)
{
    int i;
    for (i = 0; w[i] && a[i]; i++) if ((w[i] >= 'A' && w[i] <= 'Z' ? w[i] + 32 : w[i]) != (WCHAR)(BYTE)a[i]) return 0;
    return w[i] == (WCHAR)(BYTE)a[i];
}
/* "comctl32.dll" without a folder: the copy this program works with; any other name as it is */
const WCHAR *rexsh_ccfile(const WCHAR *f, WCHAR *out)
{
    HMODULE m; char a[MAX_PATH]; int i;
    if (!f || !same153(f, "comctl32.dll") || (m = GetModuleHandleA("RXCOMCTL.DLL")) == NULL || !GetModuleFileNameA(m, a, MAX_PATH)) return f;
    for (i = 0; a[i]; i++) if ((BYTE)a[i] >= 0x80) break;
    if (!a[i]) { for (i = 0; a[i]; i++) out[i] = (WCHAR)(BYTE)a[i]; out[i] = 0; return out; }
    return MultiByteToWideChar(CP_ACP, 0, a, -1, out, MAX_PATH) ? out : f;
}
/* the information just read from `file`: 6.x when it is that copy and the program's manifest asks for 6 */
void rexsh_ccver(const WCHAR *file, void *data, DWORD n)
{
    const WCHAR *b = file; DWORD ms, ls, *x = (DWORD *)((BYTE *)data + 0x28), i, e; int k; WCHAR *s = (WCHAR *)data;
    if (!file || !data || n < 0x28 + 52 || x[0] != 0xFEEF04BDUL) return;
    for (k = 0; file[k]; k++) if (file[k] == '\\' || file[k] == '/' || file[k] == ':') b = file + k + 1;
    if (!same153(b, "rxcomctl.dll") || !rexsh_cc6()) return;
    six153(&ms, &ls);
    x[2] = x[4] = ms; x[3] = x[5] = ls;                       /* VS_FIXEDFILEINFO: file, product */
    e = *(WORD *)data; if (e > n) e = n; e /= sizeof(WCHAR);
    for (i = 0x5C / 2; i + 5 <= e; i++)                      /* the texts beside it say the same */
        if (s[i] == '5' && s[i + 1] == '.' && s[i + 2] == '8' && s[i + 3] == '2' && !s[i + 4]) {
            s[i] = '6'; s[i + 2] = LOWORD(ms) ? '1' : '0'; s[i + 3] = LOWORD(ms) ? '0' : 0;
        }
}
