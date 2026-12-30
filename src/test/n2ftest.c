/*
 * RetroExtender - Copyright (C) 2026 Retro Driver Consortium
 * Initial development by ages2001.  GPL-2.0.
 *
 * N2FTEST.EXE - what NTFS2FAT has to refuse, made on purpose (test disks only):
 *   HOLD file share secs   keeps a file open (share 0 none, 1 read, 3 all)
 *   FILL file left         a file that leaves LEFT KB free on its disk
 *   EAT  watch file left   waits until WATCH exists, then FILL
 *   MANY dir n             n small files, 100 in a folder, contents by number (tools/n2fmany.py checks them)
 *   ODD  dir kind          1: two names that differ in capitals only, 2: a name with a dot at its end
 *   PAGE + entry / PAGE - : one more paging file in the registry / the last one away
 *   WAIT secs / YES secs   answers the converter's question with Yes when it comes
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static BYTE buf[65536];
static int fill(const char *f, unsigned long left)
{
    char r[8]; DWORD a, b, c, d, g, k; double fr = 0; HANDLE h; unsigned long kb = 0; int i;
    r[0] = f[0]; strcpy(r + 1, ":\\"); h = CreateFileA(f, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); if (h == INVALID_HANDLE_VALUE) { printf("FILL: error %lu\n", GetLastError()); return 1; }
    for (i = 0; i < 40; i++) { if (!GetDiskFreeSpaceA(r, &a, &b, &c, &d)) break; fr = (double)a * b * c / 1024; if (fr <= left) break; k = (DWORD)(fr - left); if (k < a * b / 1024) k = a * b / 1024; if (i > 8) k = k / 2 + 1; g = kb + k; if (SetFilePointer(h, (LONG)(g * 1024), NULL, FILE_BEGIN) == 0xFFFFFFFFUL || !SetEndOfFile(h)) continue; kb = g; }
    CloseHandle(h); printf("FILL: %lu KB written, %.0f KB free\n", kb, fr); return 0;
}
int main(int c, char **v)
{
    DWORD g; int i; if (c < 3) return 1;
    if (!stricmp(v[1], "WAIT")) { Sleep(atoi(v[2]) * 1000); return 0; }
    if (!stricmp(v[1], "YES")) { HWND w; for (i = 0; i < atoi(v[2]) * 2; i++) { if ((w = FindWindowA(NULL, "NTFS2FAT - Retro Driver Consortium")) != NULL) { Sleep(1500); PostMessageA(w, WM_COMMAND, IDYES, 0); printf("YES: answered\n"); return 0; } Sleep(500); } printf("YES: no question came\n"); return 1; }
    if (!stricmp(v[1], "HOLD") && c > 4) { HANDLE h = CreateFileA(v[2], GENERIC_READ | GENERIC_WRITE, atoi(v[3]), NULL, OPEN_EXISTING, 0, NULL); printf("HOLD: %s %lu\n", v[2], h == INVALID_HANDLE_VALUE ? GetLastError() : 0); if (h != INVALID_HANDLE_VALUE) Sleep(atoi(v[4]) * 1000); return 0; }
    if (!stricmp(v[1], "PAGE")) {
        HKEY k; char m[2048], *p, *last = m; DWORD n = sizeof m - 300, y; memset(m, 0, sizeof m);
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Memory Management", 0, KEY_READ | KEY_WRITE, &k) || RegQueryValueExA(k, "PagingFiles", NULL, &y, (BYTE *)m, &n)) { printf("PAGE: no list\n"); return 1; }
        for (p = m; *p; p += strlen(p) + 1) last = p; if (v[2][0] == '+' && c > 3) strcpy(p, v[3]); else { memset(last, 0, 300); }
        for (p = m; *p; p += strlen(p) + 1) printf("PAGE: %s\n", p); y = (DWORD)(p - m) + 1; printf("PAGE: %lu\n", (DWORD)RegSetValueExA(k, "PagingFiles", 0, REG_MULTI_SZ, (BYTE *)m, y)); RegCloseKey(k); return 0;
    }
    if (!stricmp(v[1], "FILL") && c > 3) return fill(v[2], strtoul(v[3], NULL, 10));
    if (!stricmp(v[1], "EAT") && c > 4) { for (i = 0; i < 6000 && GetFileAttributesA(v[2]) == 0xFFFFFFFFUL; i++) Sleep(20); return fill(v[3], strtoul(v[4], NULL, 10)); }
    if (!stricmp(v[1], "DEL")) { WCHAR w[300]; lstrcpyW(w, L"\\\\?\\"); MultiByteToWideChar(CP_ACP, 0, v[2], -1, w + 4, 200); printf("DEL: %d\n", DeleteFileW(w)); return 0; }
    if (!stricmp(v[1], "ODD") && c > 3) {
        WCHAR w[300], n[2][40]; int k = atoi(v[3]); HANDLE h; lstrcpyW(n[0], k == 1 ? L"\\Same Name.txt" : L"\\ends with a dot."); lstrcpyW(n[1], L"\\SAME name.TXT");
        for (i = 0; i < (k == 1 ? 2 : 1); i++) { lstrcpyW(w, L"\\\\?\\"); MultiByteToWideChar(CP_ACP, 0, v[2], -1, w + 4, 200); lstrcatW(w, n[i]); h = CreateFileW(w, GENERIC_WRITE, 0, NULL, CREATE_NEW, k == 1 ? FILE_FLAG_POSIX_SEMANTICS : 0, NULL);
            printf("ODD: %lu\n", h == INVALID_HANDLE_VALUE ? GetLastError() : 0); if (h != INVALID_HANDLE_VALUE) CloseHandle(h); }
        return 0;
    }
    if (!stricmp(v[1], "MANY") && c > 3) {
        int n = atoi(v[3]), bad = 0; char p[300]; CreateDirectoryA(v[2], NULL);
        for (i = 0; i < n; i++) {
            DWORD s = (DWORD)i * 2654435761UL + 1, len = (DWORD)((i * 37 + (i / 7) * 211) % 9000), k; HANDLE h;
            if (i % 100 == 0) { sprintf(p, "%s\\Folder number %03d", v[2], i / 100); CreateDirectoryA(p, NULL); }
            for (k = 0; k < len; k++) { s = s * 1103515245UL + 12345; buf[k] = (BYTE)(s >> 16); }
            sprintf(p, "%s\\Folder number %03d\\Small file %05d with a long name.data", v[2], i / 100, i); h = CreateFileA(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, i % 11 ? 0 : FILE_ATTRIBUTE_READONLY, NULL);
            if (h == INVALID_HANDLE_VALUE || (len && (!WriteFile(h, buf, len, &g, NULL) || g != len))) { if (!bad++) printf("MANY: file %d: error %lu\n", i, GetLastError()); } if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
        }
        printf("MANY: %d files, %d not made\n", n, bad); return 0;
    }
    return 1;
}
