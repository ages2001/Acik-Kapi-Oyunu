#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
typedef struct { DWORD cb; ULONG mask; HWND hwnd; LPCWSTR verb, file, params, dir; int show; HINSTANCE inst; void *idl; LPCWSTR cls; HKEY hk; DWORD hot; HANDLE icon, proc; } SX;
typedef BOOL (WINAPI *P)(SX *);
int main(int c, char **v) {
    P f = (P)GetProcAddress(LoadLibraryA("SHELL32.DLL"), "ShellExecuteExW"); FILE *o = fopen("D:\\SX.TXT", "w"); int i;
    static const struct { LPCWSTR f, p; DWORD m; } T[] = {
        { L"C:\\WINNT31\\Microsoft.NET\\Framework\\v4.0.30319\\cvtres.exe ", L"/NOLOGO", 0x540 }, { L"C:\\WINNT31\\Microsoft.NET\\Framework\\v4.0.30319\\cvtres.exe", L"/NOLOGO", 0x540 },
        { L"C:\\WINNT31\\Microsoft.NET\\Framework\\v4.0.30319\\cvtres.exe", L"/NOLOGO /READONLY /MACHINE:X86 \"/Out:C:\\TEMP\\aa.wpg\" \"C:\\TEMP\\bb.wpg\"", 0x540 }, { L"notepad.exe", L"", 0x40 }, { L"D:\\C.BAT", NULL, 0x40 } };
    fprintf(o, "f %p\n", f);
    for (i = 0; i < 4; i++) { SX s; BOOL r; DWORD e, x = 0; memset(&s, 0, sizeof s); s.cb = sizeof s; s.mask = T[i].m; s.file = T[i].f; s.params = T[i].p; s.show = i == 3 ? 1 : 0; SetLastError(0); r = f(&s); e = GetLastError();
        if (s.proc && i < 3) { WaitForSingleObject(s.proc, 20000); GetExitCodeProcess(s.proc, &x); }
        fprintf(o, "%d: %d err %lu inst %p proc %p exit %lu\n", i, r, e, s.inst, s.proc, x); fflush(o); }
    fclose(o); return 0; }
