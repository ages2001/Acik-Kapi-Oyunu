/* junctest.c - guest probe: a junction made, used, read, renamed and removed (shimjunc.c); on NTFS of Windows 2000 and later the system's own */
#include <windows.h>
#include <stdio.h>
#include <string.h>
static FILE *f; static int bad;
static void ok(int c, const char *s) { DWORD e = GetLastError(); fprintf(f, "%s  %s (last error %lu)\r\n", c ? "ok  " : "FAIL", s, (unsigned long)e); fflush(f); if (!c) bad++; }
static HANDLE dir(const char *d, DWORD acc, DWORD fl) { return CreateFileA(d, acc, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | fl, NULL); }
static BOOL set(const char *link, const char *target)
{
    BYTE b[2048]; WCHAR t[300]; DWORD n, r; HANDLE h; BOOL k; WORD l;
    memset(b, 0, sizeof b); n = MultiByteToWideChar(CP_ACP, 0, target, -1, t, 300) - 1; l = (WORD)(n * 2);
    *(DWORD *)b = 0xA0000003UL; *(WORD *)(b + 4) = (WORD)(8 + l + 8 + 2 + l + 2); *(WORD *)(b + 10) = (WORD)(l + 8); *(WORD *)(b + 12) = (WORD)(l + 10); *(WORD *)(b + 14) = l;
    memcpy(b + 16, L"\\??\\", 8); memcpy(b + 24, t, l); memcpy(b + 16 + l + 10, t, l);
    h = dir(link, GENERIC_WRITE, 0x00200000); if (h == INVALID_HANDLE_VALUE) return FALSE;
    k = DeviceIoControl(h, 0x000900A4, b, *(WORD *)(b + 4) + 8, NULL, 0, &r, NULL); n = GetLastError(); CloseHandle(h); SetLastError(n);
    return k;
}
int main(void)
{
    char s[300]; BYTE b[2048]; DWORD n, a; HANDLE h; FILE *t; WIN32_FIND_DATAA fd; int seen = 0;
    f = fopen("JUNCTEST.TXT", "wb"); GetVersion();
    CreateDirectoryA("C:\\JT", NULL); CreateDirectoryA("C:\\JT\\target", NULL); CreateDirectoryA("C:\\JT\\target\\sub", NULL); CreateDirectoryA("C:\\JT\\link", NULL);
    t = fopen("C:\\JT\\target\\hello.txt", "wb"); if (t) { fputs("hello", t); fclose(t); }
    ok(!set("C:\\JT\\target", "C:\\JT\\link") && GetLastError() == ERROR_DIR_NOT_EMPTY, "a folder with files is refused");
    ok(set("C:\\JT\\link", "C:\\JT\\target"), "made");
    a = GetFileAttributesA("C:\\JT\\link"); ok(a != ~0UL && (a & 0x410) == 0x410, "attributes: folder, reparse point");
    ok(GetFileAttributesA("C:\\JT\\link\\hello.txt") != ~0UL, "a file through it");
    t = fopen("C:\\JT\\link\\hello.txt", "rb"); s[0] = 0; if (t) { fgets(s, 20, t); fclose(t); } ok(!strcmp(s, "hello"), "its contents");
    t = fopen("C:\\JT\\link\\sub\\new.txt", "wb"); if (t) { fputs("x", t); fclose(t); } ok(GetFileAttributesA("C:\\JT\\target\\sub\\new.txt") != ~0UL, "a new file lands in the target");
    h = FindFirstFileA("C:\\JT\\link\\*", &fd); if (h != INVALID_HANDLE_VALUE) { do if (!lstrcmpiA(fd.cFileName, "hello.txt")) seen = 1; while (FindNextFileA(h, &fd)); FindClose(h); } ok(seen, "a search in it");
    seen = 0; h = FindFirstFileA("C:\\JT\\*", &fd); if (h != INVALID_HANDLE_VALUE) { do { if (!lstrcmpiA(fd.cFileName, "link") && (fd.dwFileAttributes & 0x400) && fd.dwReserved0 == 0xA0000003UL) seen |= 1; if (!lstrcmpiA(fd.cFileName, "target") && (fd.dwFileAttributes & 0x400)) seen |= 2; } while (FindNextFileA(h, &fd)); FindClose(h); } ok(seen == 1, "a search above it shows the attribute, and only there");
    h = dir("C:\\JT\\link", 0, 0x00200000); n = 0; ok(h != INVALID_HANDLE_VALUE && DeviceIoControl(h, 0x000900A8, NULL, 0, b, sizeof b, &n, NULL) && *(DWORD *)b == 0xA0000003UL, "read back");
    s[0] = 0; if (n > 24) { memcpy(b + 16 + *(WORD *)(b + 8) + *(WORD *)(b + 10), L"", 2); WideCharToMultiByte(CP_ACP, 0, (WCHAR *)(b + 16 + *(WORD *)(b + 8)), -1, s, 300, NULL, NULL); } ok(!lstrcmpiA(s, "\\??\\C:\\JT\\target"), s); if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    ok(SetCurrentDirectoryA("C:\\JT\\link") && GetFileAttributesA("hello.txt") != ~0UL, "as current directory"); SetCurrentDirectoryA("C:\\");
    ok(MoveFileA("C:\\JT\\link", "C:\\JT\\link two") && GetFileAttributesA("C:\\JT\\link two\\hello.txt") != ~0UL && GetFileAttributesA("C:\\JT\\link") == ~0UL, "renamed");
    ok(RemoveDirectoryA("C:\\JT\\link two") && GetFileAttributesA("C:\\JT\\link two") == ~0UL && GetFileAttributesA("C:\\JT\\target\\hello.txt") != ~0UL, "removed; the target stays");
    CreateDirectoryA("C:\\JT\\link two", NULL); a = GetFileAttributesA("C:\\JT\\link two"); ok(a != ~0UL && !(a & 0x400) && GetFileAttributesA("C:\\JT\\link two\\hello.txt") == ~0UL, "a new folder of that name is an ordinary one");
    RemoveDirectoryA("C:\\JT\\link two"); DeleteFileA("C:\\JT\\target\\sub\\new.txt"); DeleteFileA("C:\\JT\\target\\hello.txt"); RemoveDirectoryA("C:\\JT\\target\\sub"); RemoveDirectoryA("C:\\JT\\target"); ok(RemoveDirectoryA("C:\\JT"), "cleaned");
    fprintf(f, "%d failure(s)\r\n", bad); fclose(f);
    return bad;
}
