#include <windows.h>
static char o[1024], me[260], *a[] = { "one", "-a -b", " -lead=\"D:\\X Y\\\"", "-dir=\"D:\\X Y\" /t", "\"q r\" s", "" };
void start(void) {
  char *c = GetCommandLineA(); HANDLE f; DWORD w; int i;
  f = CreateFileA("D:\\SHX.TXT", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, 0, NULL); SetFilePointer(f, 0, NULL, FILE_END);
  WriteFile(f, o, wsprintfA(o, "[%s]\r\n", c), &w, NULL); CloseHandle(f);
  if (c[0] == '@' || !lstrlenA(c)) ExitProcess(1);
  GetModuleFileNameA(NULL, me, 260);
  if (GetEnvironmentVariableA("SHXGO", o, 9)) { SetEnvironmentVariableA("SHXGO", NULL); for (i = 0; i < 6; i++) { ShellExecuteA(NULL, i & 1 ? "open" : NULL, me, a[i], "D:\\", SW_HIDE); Sleep(700); } }
  ExitProcess(0); }
