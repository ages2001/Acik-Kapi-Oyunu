/* keeps SetupUtility.exe open for reading and starts it, as SetupEngine does */
#include <windows.h>
#include <stdio.h>
int main(void)
{ HANDLE h = CreateFileA("SetupUtility.exe", GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); STARTUPINFOA s; PROCESS_INFORMATION p; char c[] = "SetupUtility.exe /screboot"; DWORD x = 0; BOOL ok; FILE *f;
  memset(&s, 0, sizeof s); s.cb = sizeof s; SetLastError(0); ok = CreateProcessA(NULL, c, NULL, NULL, FALSE, 0, NULL, NULL, &s, &p); f = fopen("D:\\HOLD.TXT", "w"); fprintf(f, "open %d, started %d, error %lu\n", h != INVALID_HANDLE_VALUE, ok, GetLastError()); fflush(f);
  if (ok) { WaitForSingleObject(p.hProcess, 120000); GetExitCodeProcess(p.hProcess, &x); fprintf(f, "exit code %lX\n", x); } fclose(f); return 0; }
