/*
 * p36test.c - test program for PSE36NT (Windows NT 3.1 - XP; Win32 console, kernel32 only)
 *
 * Copyright (C) 2026 Retro Driver Consortium
 * Initial development by ages2001
 * SPDX-License-Identifier: GPL-2.0-only
 *
 *   p36test file PATH MB    write MB megabytes of a position-dependent pattern to PATH, close,
 *                           read it back and compare
 *   p36test hog MB SEC      commit and touch MB megabytes, then keep re-checking every page for
 *                           SEC seconds (more than the RAM below 4 GB forces paging)
 *   p36test set NAME VALUE  write the REG_SZ value NAME under PSE36NT's Parameters key (for
 *                           settings such as HiberPath where no registry editor can import, NT 3.1)
 *   p36test show            print (and log) the text values under that key: Status, Hibernation,
 *                           HiberSave, HiberPath
 *   p36test hiber on|off    turn Windows' hibernation on or off (2000 / XP: no powercfg on 2000)
 *
 * Each run appends one result line to C:\P36TEST.LOG.
 */
#include <windows.h>

static char g_line[256];

static void s_cat(char *d, const char *s) { while (*d) d++; while ((*d++ = *s++)) ; }
static void s_dec(char *d, DWORD v)
{
    char t[12]; int i = 0;
    do { t[i++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (*d) d++;
    while (i) *d++ = t[--i];
    *d = 0;
}
static DWORD s_atoi(const char *s) { DWORD v = 0; while (*s >= '0' && *s <= '9') v = v * 10 + (DWORD)(*s++ - '0'); return v; }

static void out(const char *s)
{
    DWORD n = 0; HANDLE h; const char *p = s;
    while (*p) p++;
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), s, (DWORD)(p - s), &n, NULL);
    h = CreateFileA("C:\\P36TEST.LOG", GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_ALWAYS, 0, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        SetFilePointer(h, 0, NULL, FILE_END);
        WriteFile(h, s, (DWORD)(p - s), &n, NULL);
        CloseHandle(h);
    }
}

static DWORD pat(DWORD i, DWORD seed) { DWORD x = i * 2654435761u + seed; return x ^ (x >> 13); }

static int t_file(const char *path, DWORD mb)
{
    DWORD *buf = VirtualAlloc(NULL, 65536, MEM_COMMIT, PAGE_READWRITE);   /* 64 KB, page aligned */
    DWORD i, k, n, bad = 0, t0, tw, tr, chunks = mb * 16;
    if (!buf) { out("file: no buffer\r\n"); return 1; }
    HANDLE h = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) { out("file: cannot create\r\n"); return 1; }
    t0 = GetTickCount();
    for (i = 0; i < chunks; i++) {
        for (k = 0; k < 16384; k++) buf[k] = pat(i * 16384 + k, 0x5EED36);
        if (!WriteFile(h, buf, 65536, &n, NULL) || n != 65536) { out("file: write failed\r\n"); CloseHandle(h); return 1; }
    }
    FlushFileBuffers(h); CloseHandle(h);
    tw = GetTickCount() - t0;
    h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_NO_BUFFERING, NULL);
    if (h == INVALID_HANDLE_VALUE) { out("file: cannot reopen\r\n"); return 1; }
    t0 = GetTickCount();
    for (i = 0; i < chunks; i++) {
        if (!ReadFile(h, buf, 65536, &n, NULL) || n != 65536) { out("file: read failed\r\n"); CloseHandle(h); return 1; }
        for (k = 0; k < 16384; k++) if (buf[k] != pat(i * 16384 + k, 0x5EED36)) bad++;
    }
    CloseHandle(h);
    tr = GetTickCount() - t0;
    g_line[0] = 0;
    s_cat(g_line, "file "); s_cat(g_line, path); s_cat(g_line, " "); s_dec(g_line, mb);
    s_cat(g_line, " MB: write "); s_dec(g_line, tw); s_cat(g_line, " ms, read+check ");
    s_dec(g_line, tr); s_cat(g_line, " ms, bad dwords "); s_dec(g_line, bad);
    s_cat(g_line, bad ? " FAIL\r\n" : " OK\r\n");
    out(g_line);
    return bad != 0;
}

static int t_hog(DWORD mb, DWORD sec)
{
    DWORD pages = mb * 256, i, bad = 0, pass = 0, t0, seed = GetTickCount();
    DWORD *m = VirtualAlloc(NULL, mb << 20, MEM_COMMIT, PAGE_READWRITE);
    if (!m) { out("hog: VirtualAlloc failed\r\n"); return 1; }
    for (i = 0; i < pages; i++) { m[i * 1024] = pat(i, seed); m[i * 1024 + 1023] = ~pat(i, seed); }
    t0 = GetTickCount();
    do {
        for (i = 0; i < pages; i++)
            if (m[i * 1024] != pat(i, seed) || m[i * 1024 + 1023] != ~pat(i, seed)) bad++;
        pass++;
    } while (GetTickCount() - t0 < sec * 1000);
    g_line[0] = 0;
    s_cat(g_line, "hog "); s_dec(g_line, mb); s_cat(g_line, " MB, "); s_dec(g_line, pass);
    s_cat(g_line, " passes in "); s_dec(g_line, (GetTickCount() - t0) / 1000);
    s_cat(g_line, " s, bad pages "); s_dec(g_line, bad); s_cat(g_line, bad ? " FAIL\r\n" : " OK\r\n");
    out(g_line);
    VirtualFree(m, 0, MEM_RELEASE);
    return bad != 0;
}

static int t_set(const char *name, const char *val)
{
    HKEY k; LONG r; DWORD n = 0;
    while (val[n]) n++;
    r = RegCreateKeyA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Services\\PSE36NT\\Parameters", &k);
    if (r == ERROR_SUCCESS) { r = RegSetValueExA(k, name, 0, REG_SZ, (const BYTE *)val, n + 1); RegCloseKey(k); }
    g_line[0] = 0; s_cat(g_line, "set "); s_cat(g_line, name); s_cat(g_line, " = "); s_cat(g_line, val);
    s_cat(g_line, r == ERROR_SUCCESS ? " OK\r\n" : " failed\r\n");
    out(g_line);
    return r != ERROR_SUCCESS;
}

static int t_show(void)
{
    static const char *nm[] = { "Status", "Hibernation", "HiberSave", "HiberPath" };
    HKEY k; int i;
    if (RegOpenKeyA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Services\\PSE36NT\\Parameters", &k) != ERROR_SUCCESS) {
        out("show: no PSE36NT Parameters key\r\n"); return 1;
    }
    for (i = 0; i < 4; i++) {
        static char v[600]; DWORD t, n = sizeof(v) - 1;
        if (RegQueryValueExA(k, (char *)nm[i], NULL, &t, (BYTE *)v, &n) != ERROR_SUCCESS || t != REG_SZ) continue;
        v[n] = 0;
        out(nm[i]); out(": "); out(v); out("\r\n");
    }
    RegCloseKey(k);
    return 0;
}

static int t_hiber(int on)
{
    typedef LONG (WINAPI *NPI)(DWORD, PVOID, DWORD, PVOID, DWORD);
    NPI p = (NPI)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtPowerInformation");
    HANDLE t; TOKEN_PRIVILEGES tp; BOOLEAN b = (BOOLEAN)(on != 0); LONG r = -1;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &t)) {
        tp.PrivilegeCount = 1; tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
        if (LookupPrivilegeValueA(NULL, "SeCreatePagefilePrivilege", &tp.Privileges[0].Luid))
            AdjustTokenPrivileges(t, FALSE, &tp, 0, NULL, NULL);
        CloseHandle(t);
    }
    if (p) r = p(10 /* SystemReserveHiberFile */, &b, sizeof(b), NULL, 0);
    out(r >= 0 ? (on ? "hibernation on\r\n" : "hibernation off\r\n") : "hibernation: failed\r\n");
    return r < 0;
}

void start(void)
{
    char *c = GetCommandLineA(), *a[4]; int n = 0;
    while (*c && n < 4) {
        while (*c == ' ') c++;
        if (!*c) break;
        a[n++] = c;
        while (*c && *c != ' ') c++;
        if (*c) *c++ = 0;
    }
    if (n == 4 && a[1][0] == 'f') ExitProcess((UINT)t_file(a[2], s_atoi(a[3])));
    if (n == 4 && a[1][0] == 'h') ExitProcess((UINT)t_hog(s_atoi(a[2]), s_atoi(a[3])));
    if (n == 4 && a[1][0] == 's') ExitProcess((UINT)t_set(a[2], a[3]));
    if (n == 2 && a[1][0] == 's') ExitProcess((UINT)t_show());
    if (n == 3 && a[1][0] == 'h' && a[1][1] == 'i') ExitProcess((UINT)t_hiber(a[2][1] == 'n' || a[2][1] == 'N'));
    out("usage: p36test file PATH MB | p36test hog MB SEC | p36test set NAME VALUE | p36test show | p36test hiber on|off\r\n");
    ExitProcess(2);
}
