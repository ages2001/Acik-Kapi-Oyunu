#include <windows.h>
#include <stdlib.h>
int WINAPI WinMain(HINSTANCE a, HINSTANCE b, LPSTR c, int d)
{ HANDLE h, t; char m[80]; TOKEN_PRIVILEGES p; 
  if (OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &t)) { p.PrivilegeCount = 1; p.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED; LookupPrivilegeValueA(0, "SeDebugPrivilege", &p.Privileges[0].Luid); AdjustTokenPrivileges(t, 0, &p, 0, 0, 0); }
  h = OpenProcess(PROCESS_TERMINATE, 0, atoi(c)); if (h && TerminateProcess(h, 1)) return 0; wsprintfA(m, "error %lu", GetLastError()); MessageBoxA(0, m, c, 0); return 1; }
