/*
 * shltst.c - a script of today, started the ways programs start one
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   SHLTST             writes C:\SHLT\TODAY.CMD and runs it.  Through REXLDR on Windows NT 3.x (elsewhere the system's CMD.EXE has to
 *                      give the same answers).
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
static int bad;
static const char script[] =
"@echo off\r\nsetlocal\r\nset D=C:\\SHLT\\Google\\GoogleUpdater\r\nmkdir %D%\\160\\sub 2>nul\r\necho x> %D%\\160\\sub\\f.txt\r\n"
"echo args [%1] [%2] at %~dp0\r\n@echo %D% | FindStr /L \\Google\\GoogleUpdater > nul\r\nif %ERRORLEVEL% NEQ 0 (echo not found) else (echo found)\r\n"
"for /L %%G IN (1,1,3) do (\r\n  rmdir %D% /s /q > nul\r\n  if not exist %D% (echo gone %%G & goto :next)\r\n)\r\n:next\r\nset /a N=3*4+1\r\necho %N%\r\n"
"set S=hello world\r\necho %S:world=REX% %S:~0,5%\r\nfor /f \"tokens=1,2 delims=,\" %%a in (\"one,two\") do echo %%b %%a\r\ncall :sub 7\r\nexit /b 5\r\n:sub\r\necho sub %1\r\nexit /b 0\r\n";
static void run(const char *what, const char *app, const char *cmd, int wide)
{
    static char out[4096], c[600]; static const char *const want[] = { "found\r\n", "gone 1", "13\r\n", "hello REX hello", "two one", "sub 7", "args [--dir] [\"C:\\Program Files\\Google\\GoogleUpdater\"]" };
    SECURITY_ATTRIBUTES sa; STARTUPINFOA si; STARTUPINFOW sw; PROCESS_INFORMATION pi; HANDLE h; DWORD n = 0, code = 99; BOOL ok; int i, w = 0; WCHAR wa[300], wc[600];
    sa.nLength = sizeof sa; sa.lpSecurityDescriptor = NULL; sa.bInheritHandle = TRUE;
    h = CreateFileA("C:\\SHLT\\OUT.TXT", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, CREATE_ALWAYS, 0, NULL);
    memset(&si, 0, sizeof si); si.cb = sizeof si; si.dwFlags = STARTF_USESTDHANDLES; si.hStdInput = GetStdHandle(STD_INPUT_HANDLE); si.hStdOutput = si.hStdError = h; memcpy(&sw, &si, sizeof sw); lstrcpyA(c, cmd);
    MultiByteToWideChar(CP_ACP, 0, cmd, -1, wc, 600); if (app) MultiByteToWideChar(CP_ACP, 0, app, -1, wa, 300);
    ok = wide ? CreateProcessW(app ? wa : NULL, wc, NULL, NULL, TRUE, 0, NULL, NULL, &sw, &pi) : CreateProcessA(app, c, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi);
    if (!ok) { printf("  %-44s not started, error %lu\n", what, GetLastError()); bad++; CloseHandle(h); return; }
    WaitForSingleObject(pi.hProcess, 120000); GetExitCodeProcess(pi.hProcess, &code);
    SetFilePointer(h, 0, NULL, FILE_BEGIN); ReadFile(h, out, sizeof out - 1, &n, NULL); out[n] = 0; CloseHandle(h);
    for (i = 0; i < 7; i++) if (!strstr(out, want[i])) w++;
    if (code != 5) w++;
    if (w) bad++;
    printf("  %-44s exit code %lu, %d of 7 answers missing  %s\n", what, code, w - (code != 5), w ? "WRONG" : "right"); if (w) printf("---- its output:\n%s\n----\n", out);
    fflush(stdout);
}
int main(void)
{
    char sh[MAX_PATH], b[600]; HANDLE h; DWORD n;
    CreateDirectoryA("C:\\SHLT", NULL); h = CreateFileA("C:\\SHLT\\TODAY.CMD", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); WriteFile(h, script, sizeof script - 1, &n, NULL); CloseHandle(h);
    GetSystemDirectoryA(sh, MAX_PATH - 10); lstrcatA(sh, "\\cmd.exe");
#define ARGS "--dir=\"C:\\Program Files\\Google\\GoogleUpdater\""
    run("cmd /c, found on the path", NULL, "cmd /c C:\\SHLT\\TODAY.CMD " ARGS, 0); run("cmd.exe /C, wide", NULL, "cmd.exe /C \"C:\\SHLT\\TODAY.CMD " ARGS "\"", 1);
    wsprintfA(b, "\"%s\" /Q /C \"\"C:\\SHLT\\TODAY.CMD\" " ARGS "\"", sh); run("the system's by its whole name (Google)", NULL, b, 1); run("... as application name", sh, b, 0);
    run("the .CMD file by itself", NULL, "C:\\SHLT\\TODAY.CMD " ARGS, 0); run("... wide, as application name", "C:\\SHLT\\TODAY.CMD", "TODAY.CMD " ARGS, 1);
    DeleteFileA("C:\\SHLT\\TODAY.CMD"); DeleteFileA("C:\\SHLT\\OUT.TXT"); RemoveDirectoryA("C:\\SHLT\\Google"); RemoveDirectoryA("C:\\SHLT");
    printf("%d wrong\n", bad); return bad;
}
