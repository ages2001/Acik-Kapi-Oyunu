/*
 * rexwdir.h - RetroExtender: which files in the Windows folder are Windows' own
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows' own files are never prepared: the system runs them itself, and
 * RetroExtender does not change system files.  But not everything below the
 * Windows folder is Windows':
 *
 *   - Windows 95 / 98 / ME keep the user's folders there: the desktop, the
 *     Start menu, Application Data, and the temporary files (measured on
 *     Windows 95: TEMP is C:\WINDOWS\TEMP - the plug-ins an NSIS installer
 *     unpacks there were taken for system files, ran without a UNICODE layer
 *     or did not load at all, error 31); Windows NT 4.0 has its user profiles
 *     in WINNT\Profiles;
 *   - the .NET Framework's folders Microsoft.NET and assembly: a product's,
 *     put there by its installer;
 *   - a folder in the system folder that is named with a GUID in braces:
 *     InstallShield 6 unpacks its helpers there while it runs (measured on
 *     NT 3.51: SYSTEM32\{82436EB5-...}\STACK406.EXE, a set-up within the set-up
 *     of Inside Out Networks' USB drivers; it ran without RetroExtender and
 *     its drivers were not bound to REXK.SYS).
 *
 * Used by REXCORE (DLLs and programs at run time) and REXLDR.
 */
#ifndef REXWDIR_H
#define REXWDIR_H

#include <windows.h>
#include <string.h>

/* the first folder of file below win ("" = file is not below win, or directly in it) */
static void rexl_win_sub(const char *file, const char *win, char *out, int cap)
{
    int n = lstrlenA(win), k; const char *p;
    out[0] = 0;
    if (n && win[n - 1] == '\\') n--;
    if (lstrlenA(file) <= n + 1 || rexl_strnicmp(file, win, n) || file[n] != '\\') return;
    p = file + n + 1;
    for (k = 0; p[k] && p[k] != '\\'; k++) ;
    if (!p[k] || k >= cap) return;
    memcpy(out, p, (size_t)k); out[k] = 0;
}
/* The same file, by size and time (two seconds: FAT)?  a: of the Windows folder, b: the original SHADOW\_REX\ keeps */
static int rexl_same_file(const WIN32_FIND_DATAA *a, const WIN32_FIND_DATAA *b)
{
    FILETIME t;
    if (a->nFileSizeLow != b->nFileSizeLow) return 0;
    if (CompareFileTime(&a->ftLastWriteTime, &b->ftLastWriteTime) >= 0) { t.dwHighDateTime = a->ftLastWriteTime.dwHighDateTime - b->ftLastWriteTime.dwHighDateTime - (a->ftLastWriteTime.dwLowDateTime < b->ftLastWriteTime.dwLowDateTime); t.dwLowDateTime = a->ftLastWriteTime.dwLowDateTime - b->ftLastWriteTime.dwLowDateTime; }
    else { t.dwHighDateTime = b->ftLastWriteTime.dwHighDateTime - a->ftLastWriteTime.dwHighDateTime - (b->ftLastWriteTime.dwLowDateTime < a->ftLastWriteTime.dwLowDateTime); t.dwLowDateTime = b->ftLastWriteTime.dwLowDateTime - a->ftLastWriteTime.dwLowDateTime; }
    return !t.dwHighDateTime && t.dwLowDateTime <= 20000000UL;
}
/* 1: file is below the Windows folder and belongs to Windows */
static int rexl_windows_file(const char *file)
{
    /* long name; its 8.3 alias begins with the first six letters */
    static const char *const FREE[] = {
        "Temp", "Tmp", "Desktop", "Start Menu", "Application Data", "Local Settings", "All Users", "Profiles",
        "Temporary Internet Files", "Downloaded Program Files", "Microsoft.NET", "assembly", NULL };
    char win[MAX_PATH], sub[64], t[MAX_PATH]; int i, k, n;
    n = (int)GetWindowsDirectoryA(win, MAX_PATH);
    if (n <= 0 || n >= MAX_PATH) return 0;
    if (lstrlenA(file) <= n || rexl_strnicmp(file, win, n) || (file[n] != '\\' && win[n - 1] != '\\')) return 0;
    rexl_win_sub(file, win, sub, sizeof sub);
    if (!sub[0]) return 1;
    i = (int)GetSystemDirectoryA(t, MAX_PATH);
    if (i > 0 && i < MAX_PATH && !rexl_strnicmp(file, t, i) && file[i] == '\\' && file[i + 1] == '{') {
        for (k = i + 2; file[k] && file[k] != '\\' && file[k] != '}'; k++) ;
        if (k - i == 38 && file[k] == '}' && file[k + 1] == '\\') return 0;
    }
    for (i = 0; FREE[i]; i++) {
        const char *l = FREE[i]; char six[8]; int j;
        if (!lstrcmpiA(sub, l)) return 0;
        if (lstrlenA(l) <= 8 && !strchr(l, ' ') && !strchr(l, '.')) continue;       /* no alias of its own */
        for (j = k = 0; l[k] && l[k] != '.' && j < 6; k++) if (l[k] != ' ') six[j++] = l[k];
        six[j] = 0;
        if (lstrlenA(sub) > j + 1 && !rexl_strnicmp(sub, six, j) && sub[j] == '~') return 0;
    }
    /* temporary files below the Windows folder under another name */
    /* (only a folder TMP or TEMP names: without them GetTempPath answers with the current folder - for a service that is
     * the system folder.  .NET 4.8's NGEN service, started by Windows NT 3.1 itself, loaded VERSION.DLL; that counted as
     * a temporary file, and KERNEL32, USER32 and GDI32 were prepared in place: "STOP c0000221 Bad Image Checksum" at the
     * next start.  The system folder is never one, whatever the variables say) */
    if (!GetEnvironmentVariableA("TMP", t, 2) && !GetEnvironmentVariableA("TEMP", t, 2)) return 1;
    i = (int)GetSystemDirectoryA(t, MAX_PATH);
    if (i > 0 && i < MAX_PATH && !rexl_strnicmp(file, t, i) && (file[i] == '\\' || !file[i])) return 1;
    k = (int)GetTempPathA(MAX_PATH, t);
    if (k > n + 1 && k < MAX_PATH && lstrlenA(file) > k && !rexl_strnicmp(t, win, n) && !rexl_strnicmp(file, t, k)) return 0;
    return 1;
}
#endif
