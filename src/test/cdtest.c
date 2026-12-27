/*
 * cdtest.c - a program on a CD: where does it think it is?
 * by the Retro Driver Consortium (initial development: ages2001) (RetroExtender)
 *
 *   CDTEST           what the program sees of itself, a DLL beside it, a data
 *   file beside it; then it starts itself twice, with CreateProcess and with
 *   ShellExecute.  Results: C:\CDTEST.TXT
 * It needs a function only Windows Vista has (GetTickCount64), so it runs
 * only when it was prepared.  Built with -DDLL it is CDTEST_D.DLL.
 */
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
#include <string.h>
extern unsigned __int64 WINAPI GetTickCount64(void);
#ifdef DLL
static HINSTANCE g_h;
int WINAPI LibMain(HINSTANCE h, DWORD r, LPVOID p) { if (r == DLL_PROCESS_ATTACH) g_h = h; return 1; }
__declspec(dllexport) int WINAPI DllPath(char *b, int n) { GetTickCount64(); return (int)GetModuleFileNameA(g_h, b, n); }
#else
static void out(const char *f, ...) { FILE *o = fopen("C:\\CDTEST.TXT", "a"); va_list a; if (!o) return; va_start(a, f); vfprintf(o, f, a); va_end(a); fputc('\n', o); fclose(o); }
int WINAPI WinMain(HINSTANCE hi, HINSTANCE pi, LPSTR cl, int sh)
{
    char p[MAX_PATH], d[MAX_PATH], t[MAX_PATH + 40]; WCHAR w[MAX_PATH]; FILE *f; HMODULE m; int (WINAPI *dp)(char *, int); STARTUPINFOA si; PROCESS_INFORMATION q; DWORD n, c = 0; BYTE *own;
    p[0] = 0; n = GetModuleFileNameA(NULL, p, MAX_PATH); out("--- arguments \"%s\"\nA: %lu %s", cl, n, p);
    w[0] = 0; n = GetModuleFileNameW(NULL, w, MAX_PATH); wsprintfA(t, "%ls", w); out("W: %lu %s", n, t);
    n = GetModuleFileNameA(NULL, d, 6); out("six characters: %lu, error %lu", n, GetLastError());
    GetCurrentDirectoryA(MAX_PATH, d); out("command line %s\ncurrent folder %s\nticks %d, handle of its path %s", GetCommandLineA(), d, GetTickCount64() > 0, GetModuleHandleA(p) == GetModuleHandleA(NULL) ? "right" : "WRONG");
    strcpy(d, p); *(strrchr(d, '\\') + 1) = 0; sprintf(t, "%sDATA.TXT", d); f = fopen(t, "r"); t[0] = 0; if (f) { fgets(t, 80, f); fclose(f); } out("data beside it: %s", t[0] ? t : "NOT THERE");
    { HANDLE h = CreateFileA(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); BYTE b[16]; n = 0; own = b; memset(b, 0, 16); if (h != INVALID_HANDLE_VALUE) { SetFilePointer(h, -8, NULL, FILE_END); ReadFile(h, b, 8, &n, NULL); CloseHandle(h); } out("the end of its own file: %.8s", own); }
    m = LoadLibraryA("CDTEST_D.DLL"); out("DLL %s, error %lu", m ? "loaded" : "NOT LOADED", m ? 0 : GetLastError());
    dp = m ? (int (WINAPI *)(char *, int))GetProcAddress(m, "DllPath") : NULL; if (dp) { dp(t, MAX_PATH); out("the DLL is %s", t); }
    if (!*cl) {
        memset(&si, 0, sizeof si); si.cb = sizeof si; sprintf(t, "\"%s\" child", p);
        if (CreateProcessA(NULL, t, NULL, NULL, FALSE, 0, NULL, NULL, &si, &q)) { WaitForSingleObject(q.hProcess, 300000); GetExitCodeProcess(q.hProcess, &c); out("CreateProcess: exit code %lu", c); } else out("CreateProcess failed, error %lu", GetLastError());
        n = (DWORD)ShellExecuteA(NULL, "open", p, "shell", NULL, SW_SHOW); out("ShellExecute: %lu", n); Sleep(n > 32 ? 20000 : 0); out("end");
        MessageBoxA(NULL, "C:\\CDTEST.TXT is written.", "CDTEST", MB_OK);
    }
    return 7;
}
#endif
