/* win7flg.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * Flags of Windows 7 that older systems refuse, though the function is there: Steam's client uses all of them
 * without a second try.  Run it natively and through REXLDR. */
#define _WIN32_WINNT 0x0400
#include <winsock2.h>
#include <stdio.h>
int main(void)
{
    HMODULE k = GetModuleHandleA("KERNEL32.DLL"), w; WIN32_FIND_DATAW d; HANDLE h; WSADATA wd; SOCKET s; int bad = 0, n = 0; DWORD fl = 9;
    HANDLE (WINAPI *f)(LPCWSTR, int, void *, int, void *, DWORD) = (void *)GetProcAddress(k, "FindFirstFileExW"); SOCKET (WINAPI *so)(int, int, int, void *, UINT, DWORD); BOOL (WINAPI *gi)(HANDLE, DWORD *) = (void *)GetProcAddress(k, "GetHandleInformation");
    WCHAR p[MAX_PATH]; char a[MAX_PATH]; GetSystemDirectoryA(a, 200); lstrcatA(a, "\\*"); MultiByteToWideChar(CP_ACP, 0, a, -1, p, MAX_PATH);
    if (!f) printf("no FindFirstFileExW\n"), bad++;
    else { h = f(p, 1, &d, 0, NULL, 2); if (h == INVALID_HANDLE_VALUE) printf("FindFirstFileEx, basic, large fetch: error %lu\n", GetLastError()), bad++; else { do n++; while (FindNextFileW(h, &d)); FindClose(h); printf("FindFirstFileEx: %d files in the system folder\n", n); if (n < 50) bad++; } }
    w = LoadLibraryA("WS2_32.DLL"); so = (void *)GetProcAddress(w, "WSASocketA"); WSAStartup(0x202, &wd);
    if (!so) printf("no WSASocketA\n"), bad++;
    else { s = so(2, 1, 6, NULL, 0, 0x81); if (s == INVALID_SOCKET) printf("WSASocket, not inherited: error %d\n", WSAGetLastError()), bad++; else { if (gi) gi((HANDLE)s, &fl); printf("WSASocket: %lx, inherited: %lu\n", (DWORD)s, fl & 1); if (fl & 1) bad++; closesocket(s); } }
    printf("SetFileCompletionNotificationModes is %s\n", GetProcAddress(k, "SetFileCompletionNotificationModes") ? "there" : "missing"); printf("%d wrong\n", bad); return bad;
}
