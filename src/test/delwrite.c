/* delwrite.c - RetroExtender (REX) by the Retro Driver Consortium, GPL-2.0
 * A file that is marked for deletion (SetFileInformationByHandle, FileDispositionInfo)
 * is still written, read, cut and mapped through its handle; without the mark
 * again it stays, with it it goes (the file writer of Chrome's set-up marks
 * first and takes the mark away when all went well).  Run it through REXLDR. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef BOOL (WINAPI *SI)(HANDLE, int, void *, DWORD); typedef LONG (NTAPI *NS)(HANDLE, void *, void *, ULONG, int);
static int bad; static SI si; static NS ns; static char f[MAX_PATH], g[MAX_PATH];
static void is(const char *what, int ok, DWORD e) { if (!ok) bad++; printf("  %-46s error %4lu  %s\n", what, e, ok ? "right" : "WRONG"); fflush(stdout); }
static BOOL mark(HANDLE h, BOOL on) { BYTE b = (BYTE)on; if (si) return si(h, 4, &b, 1); { DWORD io[2]; return ns && ns(h, io, &b, 1, 13) >= 0; } }
#define IS(txt, call) SetLastError(0); r = call; is(txt, r, GetLastError());
static void run(DWORD fl)
{
    HANDLE h, m; DWORD n; BOOL r; static BYTE b[8192]; BYTE *p = (BYTE *)(((ULONG_PTR)b + 4095) & ~(ULONG_PTR)4095); FILETIME ft; void *v;
    printf(" %s\n", fl ? "past the cache" : "through the cache"); h = CreateFileA(f, GENERIC_READ | GENERIC_WRITE | DELETE, 0, NULL, CREATE_ALWAYS, fl, NULL); is("opened", h != INVALID_HANDLE_VALUE, GetLastError());
    IS("marked for deletion", mark(h, TRUE)) memset(p, 'x', 4096); IS("written", WriteFile(h, p, 4096, &n, NULL) && n == 4096) IS("written again", WriteFile(h, p, 4096, &n, NULL) && n == 4096)
    SetFilePointer(h, 0, NULL, FILE_BEGIN); p[0] = 0; IS("read", ReadFile(h, p, 4096, &n, NULL) && n == 4096 && p[0] == 'x') SetFilePointer(h, 4096, NULL, FILE_BEGIN); IS("cut", SetEndOfFile(h) && GetFileSize(h, NULL) == 4096)
    GetSystemTime((SYSTEMTIME *)b); GetFileTime(h, NULL, NULL, &ft); IS("its time set", SetFileTime(h, NULL, NULL, &ft)) IS("flushed", FlushFileBuffers(h)) SetLastError(0); m = CreateFileMappingA(h, NULL, PAGE_READWRITE, 0, 0, NULL); v = m ? MapViewOfFile(m, FILE_MAP_WRITE, 0, 0, 0) : NULL; is("mapped", v != NULL, GetLastError()); if (v) UnmapViewOfFile(v); if (m) CloseHandle(m);
    IS("the mark taken away", mark(h, FALSE)) CloseHandle(h); is("the file is there", GetFileAttributesA(f) != 0xFFFFFFFFUL, GetLastError());
    h = CreateFileA(f, GENERIC_READ | GENERIC_WRITE | DELETE, 0, NULL, OPEN_EXISTING, fl, NULL); IS("marked again", mark(h, TRUE)) IS("written", WriteFile(h, p, 4096, &n, NULL) && n == 4096) CloseHandle(h); is("gone when it is closed", GetFileAttributesA(f) == 0xFFFFFFFFUL, GetLastError());
}
int main(void)
{
    si = (SI)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "SetFileInformationByHandle"); ns = (NS)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtSetInformationFile"); (void)g;
    GetTempPathA(sizeof f, f); lstrcatA(f, "DELWR.TMP"); run(0); run(FILE_FLAG_NO_BUFFERING); printf("%d wrong\n", bad); fflush(stdout); return bad;
}
