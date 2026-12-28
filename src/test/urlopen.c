/*
 * urlopen.c - opening an address ("rextest:one") by its registered handler, and the folders of SHGetKnownFolderPath
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   URLOPEN            registers HKEY_CLASSES_ROOT\rextest with itself as the handler, opens it in five ways, and takes
 *                      the registration away again.  (URLOPEN /H TEXT is the handler: it writes TEXT to C:\URLOPEN.TXT.)
 */
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
#include <string.h>
static int bad; static char got[600];
static void is(const char *t, int ok, DWORD e) { if (!ok) bad++; printf("  %-64s %s (%lu)\n", t, ok ? "right" : "WRONG", ok ? 0 : e); }
static int came(const char *want)
{
    int i; FILE *f;
    for (i = 0; i < 50; i++) { Sleep(100); f = fopen("C:\\URLOPEN.TXT", "r"); if (f) { got[0] = 0; fgets(got, sizeof got, f); fclose(f); if (got[0]) break; } }
    DeleteFileA("C:\\URLOPEN.TXT"); if (i == 50) { lstrcpyA(got, "(nothing)"); return 0; }
    return !strcmp(got, want);
}
static void set(const char *k, const char *n, const char *v) { HKEY h; if (RegCreateKeyA(HKEY_CLASSES_ROOT, k, &h) == 0) { RegSetValueExA(h, n, 0, REG_SZ, (BYTE *)v, lstrlenA(v) + 1); RegCloseKey(h); } }
typedef BOOL (WINAPI *XW)(SHELLEXECUTEINFOW *);
static int ex(XW f, const WCHAR *file, const WCHAR *cls, ULONG mask, DWORD *e)
{
    SHELLEXECUTEINFOW x; BOOL r; memset(&x, 0, sizeof x); x.cbSize = sizeof x; x.lpFile = file; x.lpClass = cls; x.fMask = mask | (cls ? 1 : 0); x.nShow = SW_SHOWNORMAL;
    SetLastError(0); r = f(&x); *e = GetLastError(); return r;
}
static void folder(const char *name, DWORD a, WORD b, WORD c, const BYTE *d, const char *tail)
{
    typedef HRESULT (WINAPI *K)(const GUID *, DWORD, HANDLE, WCHAR **); static K k; GUID g; WCHAR *p = NULL; char s[MAX_PATH]; HRESULT hr; int n, t = lstrlenA(tail); static HMODULE sh;
    if (!k) { sh = LoadLibraryA("SHELL32.DLL"); k = (K)GetProcAddress(sh, "SHGetKnownFolderPath"); }
    g.Data1 = a; g.Data2 = b; g.Data3 = c; memcpy(g.Data4, d, 8); s[0] = 0;
    hr = k ? k(&g, 0, NULL, &p) : -1; if (hr == 0 && p) WideCharToMultiByte(CP_ACP, 0, p, -1, s, MAX_PATH, NULL, NULL);
    n = lstrlenA(s); printf("  %s: %s\n", name, s); is(name, hr == 0 && n > t && !lstrcmpiA(s + n - t, tail), (DWORD)hr);
}
int main(int c, char **v)
{
    char m[MAX_PATH], cmd[MAX_PATH + 40]; int r; DWORD e; XW f;
    if (c > 2 && !strcmp(v[1], "/H")) { FILE *o = fopen("C:\\URLOPEN.TMP", "w"); if (o) { fputs(v[2], o); fclose(o); MoveFileA("C:\\URLOPEN.TMP", "C:\\URLOPEN.TXT"); } return 0; }
    GetModuleFileNameA(NULL, m, MAX_PATH); sprintf(cmd, "\"%s\" /H \"%%1\"", m); DeleteFileA("C:\\URLOPEN.TXT");
    set("rextest", "", "URL:RetroExtender test"); set("rextest", "URL Protocol", ""); set("rextest\\shell\\open\\command", "", cmd);
    r = (int)ShellExecuteA(NULL, "open", "rextest:one", NULL, NULL, SW_SHOWNORMAL); e = GetLastError(); is("ShellExecuteA(\"open\", address)", r > 32 && came("rextest:one"), e);
    r = (int)ShellExecuteA(NULL, NULL, "rextest://two.example/a?b=c&d=1.2.3", NULL, NULL, SW_SHOWNORMAL); e = GetLastError(); is("ShellExecuteA(NULL, address with a query)", r > 32 && came("rextest://two.example/a?b=c&d=1.2.3"), e);
    r = (int)ShellExecuteW(NULL, L"open", L"rextest:three", NULL, NULL, SW_SHOWNORMAL); e = GetLastError(); is("ShellExecuteW", r > 32 && came("rextest:three"), e);
    f = (XW)GetProcAddress(LoadLibraryA("SHELL32.DLL"), "ShellExecuteExW"); is("ShellExecuteExW is there", f != NULL, GetLastError());
    if (f) {
        is("ShellExecuteExW(address)", ex(f, L"rextest:four", NULL, 0, &e) && came("rextest:four"), e);
        is("... with its class named (as Chrome's uninstaller does)", ex(f, L"rextest:five", L"rextest", 0x100, &e) && came("rextest:five"), e);
        is("... an address by another scheme's handler", ex(f, L"nosuch:six", L"rextest", 0x100, &e) && came("nosuch:six"), e);
        is("... a class that is not there: refused", !ex(f, L"nosuch:seven", L"rexnone", 0x400, &e), e);
        is("... an address that nobody opens: refused", !ex(f, L"nosuch:eight", NULL, 0x400, &e), e);
    }
    RegDeleteKeyA(HKEY_CLASSES_ROOT, "rextest\\shell\\open\\command"); RegDeleteKeyA(HKEY_CLASSES_ROOT, "rextest\\shell\\open"); RegDeleteKeyA(HKEY_CLASSES_ROOT, "rextest\\shell"); RegDeleteKeyA(HKEY_CLASSES_ROOT, "rextest");
    { static const BYTE d[8] = { 0xB3,0xD9,0xA7,0xE5,0x43,0x32,0x32,0x8C }; folder("Application Shortcuts", 0xA3918781UL, 0xE5F2, 0x4890, d, "\\Application Shortcuts"); }
    { static const BYTE d[8] = { 0xB5,0xB4,0x2D,0x72,0xE5,0x4E,0xAA,0xA4 }; folder("Saved Games", 0x4C5C32FFUL, 0xBB9D, 0x43B0, d, "\\Saved Games"); }
    { static const BYTE d[8] = { 0x9B,0x45,0xF6,0x70,0x23,0x5F,0x79,0xC0 }; folder("Public Downloads", 0x3D644C9BUL, 0x1FB8, 0x4F30, d, "\\Downloads"); }
    { static const BYTE d[8] = { 0xB8,0x5D,0x6C,0x9C,0xE1,0x56,0x60,0xCB }; folder("User Program Files", 0x5CD7AEE2UL, 0x2219, 0x4A67, d, "\\Programs"); }
    printf("%d wrong\n", bad); return bad;
}
