/*
 * shimapi140.c - RetroExtender shim, batch 140: programs of a later Windows'
 *                system folder that a program takes for granted
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * A program made for Windows 8 knows that BCDBOOT.EXE is in the system folder
 * and does not look: Rufus 4.16 reads the file version of
 * "<system32>\bcdboot.exe" and uses the result unchecked - before Windows 7
 * there is no such file, and it dies before its window (measured on NT 3.1:
 * access violation at rufus.exe+3AB03, a read through NULL).
 *
 * For the few names of SYS140 the reading file functions (attributes, find,
 * open, version information) show RetroExtender's REXNONE.EXE when the system
 * folder has no file of that name.  It carries Windows 7's version number,
 * and REXCORE starts it when the tool is started: a message and exit code 1
 * (src/loader/rexnone.c).  A name belongs here only when its absence breaks
 * programs that never ask - a tool programs look for before they offer
 * something (PowerShell, DISM) must stay absent.
 *
 * The second list is one name long: the root certificates.  Windows keeps
 * them in the registry; a system without CryptoAPI has none, and then no
 * signature and no server can be trusted.  The runtime CRYPT32.DLL (ReactOS,
 * from Wine) also reads them from the file where Unix systems keep them,
 * "/etc/ssl/certs/ca-certificates.crt": there it finds ROSRT\CACERT.PEM,
 * Mozilla's list.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#define REXSH_NO_DEVPATH
#include "shimhost.h"
#include "rexlegacy.h"

static const char *const SYS140[] = { "bcdboot.exe" };
#define STANDIN140 "REXNONE.EXE"

/* RetroExtender's folder with a trailing backslash: the loader's (REX_LDR), else the one recorded at its first start */
static int rexdir140(char *out)
{
    char *q; HKEY k; DWORD cb = MAX_PATH, ty = 0; int n = (int)GetEnvironmentVariableA("REX_LDR", out, MAX_PATH);
    if (n <= 0 || n >= MAX_PATH) {
        out[0] = 0;
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software\\RetroExtender", 0, KEY_READ, &k) != ERROR_SUCCESS) return 0;
        if (RegQueryValueExA(k, "Loader", NULL, &ty, (BYTE *)out, &cb) != ERROR_SUCCESS || ty != REG_SZ) out[0] = 0;
        RegCloseKey(k);
    }
    for (q = out + lstrlenA(out); q > out && q[-1] != '\\'; q--) ;
    *q = 0;
    return out[0] != 0;
}
int rexsh_home(char *out) { return rexdir140(out); }                     /* shimapi65.c */
static int name140(const char *p)          /* a listed tool of the system folder that is not there */
{
    char sd[MAX_PATH]; int i, n = (int)GetSystemDirectoryA(sd, MAX_PATH);
    if (n <= 0 || n >= MAX_PATH || rexl_strnicmp(p, sd, n) || p[n] != '\\') return 0;
    for (i = 0; i < (int)(sizeof SYS140 / sizeof SYS140[0]); i++)
        if (!lstrcmpiA(p + n + 1, SYS140[i])) return GetFileAttributesA(p) == 0xFFFFFFFFUL;
    return 0;
}
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
/* L_INTL.NLS, the table of upper and lower case letters: the common language
 * runtime reads the system's own.  Since Windows NT 3.5 it starts with a
 * header word (1) before the size of the first table; Windows NT 3.1's
 * starts with the size (both read from the files).  Taken for the later
 * format the tables are off by one word and every ToLower() of a .NET
 * program ended in garbage or an access violation (measured).  Reading the
 * file means a copy with the header word, kept in RetroExtender's RT\ or,
 * where that cannot be written, in the folder for temporary files. */
static const char *nls140(const char *in, char *out)
{
    char sd[MAX_PATH], tmp[MAX_PATH]; int i, k, n = (int)GetSystemDirectoryA(sd, MAX_PATH); HANDLE h; DWORD v = GetVersion(), sz, got, at; BYTE *b; int ok;
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 || n <= 0 || n >= MAX_PATH || rexl_strnicmp(in, sd, n) || in[n] != '\\' || lstrcmpiA(in + n + 1, "l_intl.nls")) return in;
    h = CreateFileA(in, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return in;
    sz = GetFileSize(h, NULL); b = sz >= 0x100 && sz < 0x20000UL ? (BYTE *)HeapAlloc(GetProcessHeap(), 0, sz + 2) : NULL;
    ok = b && ReadFile(h, b + 2, sz, &got, NULL) && got == sz && *(WORD *)(b + 2) > 1 && *(WORD *)(b + 2) < sz / 2;
    CloseHandle(h);
    for (i = 0; ok && i < 2; i++) {
        if (i == 0) { if (!rexdir140(out) || lstrlenA(out) + 16 >= MAX_PATH) continue; lstrcatA(out, "RT"); CreateDirectoryA(out, NULL); lstrcatA(out, "\\"); }
        else { k = (int)GetTempPathA(MAX_PATH - 16, out); if (k <= 0 || k >= MAX_PATH - 16) break; }
        k = lstrlenA(out); lstrcpyA(tmp, out); lstrcatA(out, "L_INTL.NLS");
        at = GetFileAttributesA(out);
        if (at == 0xFFFFFFFFUL) {
            wsprintfA(tmp + k, "NLS%lX.TMP", GetCurrentProcessId());
            h = CreateFileA(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
            if (h == INVALID_HANDLE_VALUE) continue;
            *(WORD *)b = 1;
            at = WriteFile(h, b, sz + 2, &got, NULL) && got == sz + 2;
            CloseHandle(h);
            if (!at || (!MoveFileA(tmp, out) && GetFileAttributesA(out) == 0xFFFFFFFFUL)) { DeleteFileA(tmp); continue; }
            DeleteFileA(tmp);                                    /* (another process was first) */
            rexsh_trace("letter case table with the header word of Windows NT 3.5", out, sz, 0);
        }
        HeapFree(GetProcessHeap(), 0, b);
        return out;
    }
    if (b) HeapFree(GetProcessHeap(), 0, b);
    return in;
}
/* in: a path about to be read; out: the stand-in's path (returned), or in */
const char *rexsh_sysfile_a(const char *in, char *out)
{
    DWORD e = GetLastError(); int n;
    if (!in || lstrlenA(in) >= MAX_PATH) return in;
    if (nls140(in, out) == out) { SetLastError(e); return out; }
    if (!name140(in)) { SetLastError(e); return in; }
    n = rexdir140(out);
    if (n && lstrlenA(out) + (int)sizeof STANDIN140 < MAX_PATH) {
        lstrcatA(out, STANDIN140);
        if (GetFileAttributesA(out) != 0xFFFFFFFFUL) {
            rexsh_trace("a program of later Windows' system folder: REXNONE.EXE shown", in, 0, 0);
            SetLastError(e);
            return out;
        }
    }
    SetLastError(e);
    return in;
}
const WCHAR *rexsh_sysfile(const WCHAR *in, WCHAR *out)
{
    char a[MAX_PATH], o[MAX_PATH]; int i;
    if (!in) return in;
    for (i = 0; in[i] && i < MAX_PATH - 1; i++) { if (in[i] >= 0x80) return in; a[i] = (char)in[i]; }
    if (in[i]) return in;
    a[i] = 0;
    if (rexsh_sysfile_a(a, o) != o) return in;
    for (i = 0; o[i]; i++) out[i] = (WCHAR)(BYTE)o[i];
    out[i] = 0;
    return out;
}
