/* sizetst.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * SIZETST FILE : how big is a program that REX prepared?  Five ways to ask, through REXLDR; all have to give the size
 * the file had before (the one of _REX\FILE). */
#include <windows.h>
#include <stdio.h>
int main(int c, char **v)
{
    HMODULE k = GetModuleHandleA("KERNEL32.DLL"); WCHAR w[MAX_PATH + 8], lw[MAX_PATH + 8] = L"\\\\?\\"; HANDLE h; WIN32_FIND_DATAW d; WIN32_FILE_ATTRIBUTE_DATA a; BY_HANDLE_FILE_INFORMATION i; char o[MAX_PATH], *p; DWORD want = 0; int bad = 0; 
    HANDLE (WINAPI *f)(LPCWSTR, int, void *, int, void *, DWORD) = (void *)GetProcAddress(k, "FindFirstFileExW"); BOOL (WINAPI *g)(LPCWSTR, int, void *) = (void *)GetProcAddress(k, "GetFileAttributesExW");
    if (c < 2) return 1;
    lstrcpyA(o, v[1]); p = strrchr(o, '\\'); if (p) { char n[MAX_PATH]; lstrcpyA(n, p + 1); lstrcpyA(p + 1, "_REX\\"); lstrcatA(o, n); }
    h = CreateFileA(o, 0x80, 7, NULL, OPEN_EXISTING, 0, NULL); if (h != INVALID_HANDLE_VALUE) { want = GetFileSize(h, NULL); CloseHandle(h); } printf("before it was prepared: %lu\n", want);
    MultiByteToWideChar(CP_ACP, 0, v[1], -1, w, MAX_PATH); lstrcpyW(lw + 4, w);
#define SAY(t, n) { DWORD s_ = (n); printf("%-28s %lu%s\n", t, s_, s_ == want ? "" : "  WRONG"); if (s_ != want) bad++; }
    h = f(w, 0, &d, 0, NULL, 0); SAY("FindFirstFileEx", h == INVALID_HANDLE_VALUE ? 0 : d.nFileSizeLow) if (h != INVALID_HANDLE_VALUE) FindClose(h);
    SAY("GetFileAttributesEx", g(w, 0, &a) ? a.nFileSizeLow : 0)
    h = CreateFileW(w, 0x80, 7, NULL, OPEN_EXISTING, 0, NULL); SAY("handle, attributes only", h != INVALID_HANDLE_VALUE && GetFileInformationByHandle(h, &i) ? i.nFileSizeLow : 0) CloseHandle(h);
    h = CreateFileW(lw, GENERIC_READ, 1, NULL, OPEN_EXISTING, 0, NULL); SAY("handle, read, \\\\?\\", h != INVALID_HANDLE_VALUE ? GetFileSize(h, NULL) : 0) CloseHandle(h);
    h = CreateFileA(v[1], GENERIC_READ, 1, NULL, OPEN_EXISTING, 0, NULL); SAY("handle, read, ANSI", h != INVALID_HANDLE_VALUE ? GetFileSize(h, NULL) : 0) CloseHandle(h);
    printf("%d wrong\n", bad); return bad;
}
