/* stgtest.c - STGTEST FILE.MSI [2]: a compound file opened for reading by two at once, as Windows Installer does
 * RetroExtender - a project of the Retro Driver Consortium
 * Initial development by ages2001.  GNU GPL version 2.
 * Start it with REXLDR: StgOpenStorage is REXSHIM's then (batch 440). */
#include <windows.h>
#include <stdio.h>
typedef HRESULT (WINAPI *P)(LPCWSTR, void *, DWORD, void *, DWORD, void **);
int main(int c, char **v)
{
    HMODULE o = LoadLibrary("OLE32.DLL"); P f = o ? (P)GetProcAddress(o, "StgOpenStorage") : NULL; WCHAR w[MAX_PATH]; void *a = NULL, *b = NULL; HRESULT r; HANDLE h, h2; DWORD n;
    char cmd[600]; STARTUPINFO si; PROCESS_INFORMATION pi; BYTE hd[32];
    if (c < 2 || !f) { printf("STGTEST FILE\n"); return 1; }
    MultiByteToWideChar(CP_ACP, 0, v[1], -1, w, MAX_PATH);
    h = CreateFile(v[1], GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h != INVALID_HANDLE_VALUE) { ReadFile(h, hd, 32, &n, NULL); printf("%s: version %d, sectors of %d bytes\n", c > 2 ? "second process" : "first process", hd[26], 1 << hd[30]); CloseHandle(h); }
    r = f(w, NULL, 0x20 /* STGM_READ | STGM_SHARE_DENY_WRITE */, NULL, 0, &a); printf("  first open  %08lx\n", r);
    r = f(w, NULL, 0x20, NULL, 0, &b); printf("  second open %08lx\n", r);
    SetLastError(0); h = CreateFile(v[1], GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); printf("  CreateFile(read, share read) %s error %lu\n", h == INVALID_HANDLE_VALUE ? "no" : "yes", GetLastError());
    SetLastError(0); h2 = CreateFile(v[1], GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); printf("  CreateFile(read, share both) %s error %lu\n", h2 == INVALID_HANDLE_VALUE ? "no" : "yes", GetLastError());
    if (c == 2) {
        memset(&si, 0, sizeof si); si.cb = sizeof si; wsprintf(cmd, "\"%s\" \"%s\" 2", v[0], v[1]); fflush(stdout);
        if (CreateProcess(NULL, cmd, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) WaitForSingleObject(pi.hProcess, INFINITE); else printf("  no second process: %lu\n", GetLastError());
    }
    return 0;
}
