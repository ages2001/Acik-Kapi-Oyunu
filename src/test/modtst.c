/* modtst.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * A DLL this system has not (uxtheme.dll), looked for the way Chromium's
 * PinSystemLibrary does: by its full path in the system folder, then a
 * function by a number nobody knows.  VS Code called function 135 of its own
 * program file instead of getting none.  Run it through REXLDR. */
#include <windows.h>
#include <stdio.h>
typedef BOOL (WINAPI *GMHE)(DWORD, LPCWSTR, HMODULE *);
static int bad;
static void is(const char *what, int ok, DWORD v) { if (!ok) bad++; printf("  %-52s %08lx  %s\n", what, v, ok ? "right" : "WRONG"); fflush(stdout); }
int main(void)
{
    HMODULE k = GetModuleHandleA("KERNEL32.DLL"), me = GetModuleHandleA(NULL), m, l; GMHE g = (GMHE)GetProcAddress(k, "GetModuleHandleExW"); WCHAR p[MAX_PATH], q[MAX_PATH]; FARPROC f; char n[MAX_PATH]; int i;
    static const WCHAR *D[] = { L"uxtheme.dll", L"dwmapi.dll", L"nosuch1.dll", 0 };
    static const WCHAR *O[] = { L"comctl32.dll", L"user32.dll", L"ole32.dll", L"dbghelp.dll", L"bcrypt.dll", L"ncrypt.dll", L"dwrite.dll", L"propsys.dll", L"ws2_32.dll", L"version.dll", L"shcore.dll", L"crypt32.dll", L"winhttp.dll", L"gdiplus.dll", L"msimg32.dll", L"iphlpapi.dll", L"wtsapi32.dll", L"d3d11.dll", L"api-ms-win-core-synch-l1-2-0.dll", 0 };
    printf("the program %p, KERNEL32 %p\n", me, k); if (!g) { printf("no GetModuleHandleExW\n"); return 1; }
    for (i = 0; D[i]; i++) {
        GetSystemDirectoryW(p, MAX_PATH); lstrcatW(p, L"\\"); lstrcatW(p, D[i]); printf(" %ls\n", p);
        m = me; SetLastError(0); if (g(0, p, &m)) { n[0] = 0; GetModuleFileNameA(m, n, sizeof n); printf("    GetModuleHandleEx: %p %s\n", m, n); is("not the program", m != me, (DWORD)m); } else is("GetModuleHandleEx: none, and no handle", m == NULL, GetLastError());
        l = LoadLibraryExW(p, NULL, 0x800); n[0] = 0; if (l) GetModuleFileNameA(l, n, sizeof n); printf("    LoadLibraryEx: %p %s (%lu)\n", l, n, l ? 0 : GetLastError()); is("not the program", l != me, (DWORD)l);
        if (l) { f = GetProcAddress(l, (LPCSTR)135); is("a number nobody knows: no function", f == NULL, (DWORD)f); m = NULL; g(1, p, &m); is("pinned: the same handle", m == l, (DWORD)m); }
    }
    printf(" the same rule for others: what LoadLibrary gives for a path is found under it\n");
    for (i = 0; O[i]; i++) {
        char w[80]; GetSystemDirectoryW(p, MAX_PATH); lstrcatW(p, L"\\"); lstrcatW(p, O[i]); l = LoadLibraryExW(p, NULL, 0x800); if (!l) { printf("    %ls: not loaded (%lu)\n", O[i], GetLastError()); continue; }
        n[0] = 0; GetModuleFileNameA(l, n, sizeof n); m = NULL; if (!g(0, p, &m)) m = NULL; printf("    %s\n", n); sprintf(w, "%ls by its path", O[i]); is(w, m == l, (DWORD)m);
        m = NULL; if (!g(0, O[i], &m)) m = NULL; sprintf(w, "%ls by its name", O[i]); is(w, m == l, (DWORD)m);
        if (m) FreeLibrary(m); FreeLibrary(l);
    }
    printf(" with the prefix \\\\?\\, a file with a long name:\n");
    {   /* a copy of a DLL of REX's own as "vscode-policy-watcher.node" */
        WCHAR d[MAX_PATH], t[MAX_PATH], u[MAX_PATH + 8]; char w[80]; int j;
        GetModuleFileNameW(NULL, d, MAX_PATH); for (j = lstrlenW(d); j && d[j - 1] != '\\'; j--) ; d[j] = 0; lstrcpyW(t, d); lstrcatW(t, L"MSIMG32.DLL");
        lstrcatW(d, L"a long folder name"); CreateDirectoryW(d, NULL); lstrcatW(d, L"\\a-module-of-native-code.node"); if (!CopyFileW(t, d, FALSE)) printf("    CopyFile: %lu\n", GetLastError());
        l = LoadLibraryExW(d, NULL, 8); sprintf(w, "the plain path (%lu)", l ? 0 : GetLastError()); is(w, l != NULL, (DWORD)l);
        lstrcpyW(u, L"\\\\?\\"); lstrcatW(u, d); m = LoadLibraryExW(u, NULL, 8); sprintf(w, "with the prefix (%lu)", m ? 0 : GetLastError()); is(w, m && m == l, (DWORD)m);
        m = NULL; g(0, u, &m); is("GetModuleHandleEx with the prefix", m && m == l, (DWORD)m);
        m = LoadLibraryW(L"\\\\?\\C:\\a long folder name\\nothing.node"); is("one that is not there: error 126 or 3", !m && (GetLastError() == 126 || GetLastError() == 3), GetLastError());
    }
    lstrcpyW(q, L"kernel32.dll"); m = NULL; g(0, q, &m); is("KERNEL32 by name", m == k, (DWORD)m);
    {   /* its own file, opened, and the name of that */
        typedef DWORD (WINAPI *FP)(HANDLE, LPWSTR, DWORD, DWORD); FP f = (FP)GetProcAddress(k, "GetFinalPathNameByHandleW"); HANDLE h; WCHAR a[MAX_PATH], b[MAX_PATH]; DWORD n;
        GetModuleFileNameW(NULL, a, MAX_PATH); h = CreateFileW(a, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); b[0] = 0; n = f ? f(h, b, MAX_PATH, 0) : 0; CloseHandle(h);
        printf(" its own file: %ls\n   the name of its handle: %ls\n", a, b); is("the same name", n > 4 && !lstrcmpiW(a, b + 4), n);
    }
    printf("%d wrong\n", bad); return bad;
}
