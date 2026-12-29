/* rexboot.h - files that go at the next start of Windows - RetroExtender (REX) by the Retro Driver Consortium (initial development:
 * ages2001), GPL-2.0
 * Windows NT keeps them in the registry (MoveFileEx), Windows 95, 98 and Me in WININIT.INI (rexboot9.h). */
#ifndef REXBOOT_H
#define REXBOOT_H
#include "rexboot9.h"
static char *rexb_ini(char *ini, DWORD *n)
{
    HANDLE h; DWORD got = 0; char *b; *n = 0;
    if (!GetWindowsDirectoryA(ini, MAX_PATH - 16)) return NULL;
    lstrcatA(ini, "\\WININIT.INI"); h = CreateFileA(ini, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h != INVALID_HANDLE_VALUE) *n = GetFileSize(h, NULL);
    if (*n > 0x100000UL || (b = (char *)LocalAlloc(LMEM_FIXED, *n + 2)) == NULL) { if (h != INVALID_HANDLE_VALUE) CloseHandle(h); return NULL; }
    if (h != INVALID_HANDLE_VALUE) { if (!ReadFile(h, b, *n, &got, NULL)) got = 0; CloseHandle(h); if (got != *n) { LocalFree(b); return NULL; } }
    b[*n] = 0;
    return b;
}
static int rexb_short(const char *f, char *sh)
{
    typedef DWORD (WINAPI *SP)(LPCSTR, LPSTR, DWORD); SP sp = (SP)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "GetShortPathNameA"); DWORD n;      /* (NT 3.1 has none) */
    n = sp ? sp(f, sh, MAX_PATH) : 0;
    if (!n || n >= MAX_PATH) { if (lstrlenA(f) >= MAX_PATH) return 0; lstrcpyA(sh, f); }
    return 1;
}
/* F is deleted when Windows starts the next time (a folder: when nothing is in it then) */
static BOOL rexb_delete(const char *f)
{
    return GetVersion() & 0x80000000UL ? rexboot9(NULL, f) : MoveFileExA(f, NULL, MOVEFILE_DELAY_UNTIL_REBOOT);
}
/* Is F to be deleted then? */
static int rexb_going(const char *f)
{
    char me[MAX_PATH], q[MAX_PATH], t[MAX_PATH], *b, *p, *e; DWORD n = 0, ty; HKEY k; int i, r = 0;
    if (!rexb_short(f, me)) return 0;
    if (GetVersion() & 0x80000000UL) {
        if (!(b = rexb_ini(t, &n))) return 0;
        for (p = b; *p && !r; ) {
            for (i = 0; p[i] && p[i] != '\r' && p[i] != '\n'; i++) ;
            if (i > 4 && i < MAX_PATH && (p[0] | 32) == 'n' && (p[1] | 32) == 'u' && (p[2] | 32) == 'l' && p[3] == '=') { char c = p[i]; p[i] = 0; r = rexb_short(p + 4, q) && !lstrcmpiA(q, me); p[i] = c; }
            p += i; while (*p == '\r' || *p == '\n') p++;
        }
        LocalFree(b); return r;
    }
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Control\\Session Manager", 0, KEY_READ, &k) != ERROR_SUCCESS) return 0;
    if (RegQueryValueExA(k, "PendingFileRenameOperations", NULL, &ty, NULL, &n) == ERROR_SUCCESS && n > 4 && n < 0x400000UL && (b = (char *)LocalAlloc(LMEM_FIXED, n + 2)) != NULL) {
        if (RegQueryValueExA(k, "PendingFileRenameOperations", NULL, &ty, (BYTE *)b, &n) == ERROR_SUCCESS) {
            b[n] = b[n + 1] = 0;
            for (p = b, e = b + n; p < e && *p && !r; p += lstrlenA(p) + 1) {         /* pairs: "\??\file", its new name or nothing */
                char *to = p + lstrlenA(p) + 1;
                if (to < e && !*to && !strncmp(p, "\\??\\", 4) && lstrlenA(p + 4) < MAX_PATH) r = rexb_short(p + 4, q) && !lstrcmpiA(q, me);
                p = to;
            }
        }
        LocalFree(b);
    }
    RegCloseKey(k);
    return r;
}
#endif /* REXBOOT_H */
