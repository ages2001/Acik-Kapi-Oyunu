#include <windows.h>
#include <stdio.h>
static DWORD WINAPI th(LPVOID p) { HMODULE m; (void)p; SetLastError(0); m = LoadLibraryA("D:\\T1\\BD.DLL"); return m ? 1 : GetLastError(); }
int main(void)
{
    FILE *f = fopen("D:\\T1\\BADS.TXT", "w"); int i; HMODULE k = GetModuleHandleA("KERNEL32.DLL");
    fprintf(f, "FlsAlloc %s\n", GetProcAddress(k, "FlsAlloc") ? "there" : "not there"); fflush(f);
    for (i = 0; i < 3; i++) {
        DWORD id, x = 0; HANDLE h = CreateThread(NULL, 0, th, NULL, 0, &id);
        WaitForSingleObject(h, INFINITE); GetExitCodeThread(h, &x); CloseHandle(h); fprintf(f, "thread %d ended, LoadLibrary: %lu\n", i, x); fflush(f);
    }
    fprintf(f, "end\n"); fclose(f); return 0;
}
