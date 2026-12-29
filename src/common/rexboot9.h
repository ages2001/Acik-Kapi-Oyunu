/*
 * rexboot9.h - RetroExtender: what Windows 95, 98 and ME do with a file at the next start (WININIT.INI, [rename])
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * WritePrivateProfileString does not do for this: the section has one line for each file, those of the files that go away are
 * all called NUL, and a second one would take the place of the first.  The names are the short ones, the file is DOS's to read.
 */
#ifndef REXBOOT9_H
#define REXBOOT9_H
#include <windows.h>
/* from (it is there) goes away (to NULL), or in the place of to (there as well) */
static BOOL rexboot9(const char *to, const char *from)
{
    typedef DWORD (WINAPI *SP)(LPCSTR, LPSTR, DWORD); SP sp = (SP)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "GetShortPathNameA");      /* (NT 3.1 has none) */
    char ini[MAX_PATH], a[MAX_PATH], b[MAX_PATH], line[2 * MAX_PATH + 8], *t, *p; HANDLE h; DWORD n = 0, got = 0, k, i; BOOL r = FALSE;
    lstrcpyA(b, "NUL");
    if (!sp || !(k = sp(from, a, MAX_PATH)) || k >= MAX_PATH || (to && (!(k = sp(to, b, MAX_PATH)) || k >= MAX_PATH)) || !GetWindowsDirectoryA(ini, MAX_PATH - 16)) return FALSE;
    lstrcatA(ini, "\\WININIT.INI"); lstrcpyA(line, b); lstrcatA(line, "="); lstrcatA(line, a); lstrcatA(line, "\r\n");
    h = CreateFileA(ini, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h != INVALID_HANDLE_VALUE) n = GetFileSize(h, NULL);
    if (n > 0x100000UL || (t = (char *)HeapAlloc(GetProcessHeap(), 0, n + sizeof line + 16)) == NULL) { if (h != INVALID_HANDLE_VALUE) CloseHandle(h); return FALSE; }
    if (h != INVALID_HANDLE_VALUE) { if (!ReadFile(h, t, n, &got, NULL)) got = 0; CloseHandle(h); if (got != n) { HeapFree(GetProcessHeap(), 0, t); return FALSE; } }
    t[n] = 0;
    for (p = t; *p; p++) if (*p == '[' && (p == t || p[-1] == '\n')) { char c; int same; if (lstrlenA(p) < 8) { p += lstrlenA(p); break; } c = p[8]; p[8] = 0; same = !lstrcmpiA(p, "[rename]"); p[8] = c; if (same) break; }
    if (*p == '[') {                                    /* after the section's line */
        while (*p && *p != '\n') p++;
        if (*p) p++; else { lstrcatA(t, "\r\n"); p = t + lstrlenA(t); }
    } else { if (n && t[n - 1] != '\n') lstrcatA(t, "\r\n"); lstrcatA(t, "[rename]\r\n"); p = t + lstrlenA(t); }
    k = (DWORD)lstrlenA(line); for (i = (DWORD)lstrlenA(p) + 1; i > 0; i--) p[k + i - 1] = p[i - 1];
    for (i = 0; i < k; i++) p[i] = line[i];
    h = CreateFileA(ini, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) { k = (DWORD)lstrlenA(t); r = WriteFile(h, t, k, &got, NULL) && got == k; CloseHandle(h); }
    HeapFree(GetProcessHeap(), 0, t);
    return r;
}
#endif
