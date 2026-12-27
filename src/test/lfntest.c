/*
 * lfntest.c - LFNTEST.EXE: long file names on a drive that keeps 8.3 ones
 *             (Windows NT 3.1's FAT, REXSHIM's shimapi90.c / 26 / 164)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   LFNTEST X:\DIR [FILES]       works in X:\DIR\LFN Test Folder (removed again)
 *
 * "ok" / "FAIL" for each step and the number of failures at the end; start it
 * through REXLDR.  A second copy of the program makes files in the same folder
 * at the same time.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static int bad, all;
static void t(int ok, const char *what) { DWORD e = GetLastError(); all++; if (!ok) bad++; printf("%s %s", ok ? "ok  " : "FAIL", what); if (!ok) printf("   (error %lu)", e); printf("\n"); fflush(stdout); }
static int put(const char *f, const char *text) { HANDLE h = CreateFileA(f, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); DWORD w; if (h == INVALID_HANDLE_VALUE) return 0; WriteFile(h, text, lstrlenA(text), &w, NULL); CloseHandle(h); return 1; }
static int same(const char *f, const char *text) { char b[300]; HANDLE h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); DWORD n = 0; if (h == INVALID_HANDLE_VALUE) return 0; ReadFile(h, b, 299, &n, NULL); b[n] = 0; CloseHandle(h); return !strcmp(b, text); }
static int there(const char *f) { return GetFileAttributesA(f) != 0xFFFFFFFFUL; }
static int count(const char *pat, const char *want, int *found)
{
    WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA(pat, &fd); int n = 0;
    if (found) *found = 0;
    if (h == INVALID_HANDLE_VALUE) return 0;
    do { if (fd.cFileName[0] == '.') continue; n++; if (want && !strcmp(fd.cFileName, want)) *found = 1; if (strstr(fd.cFileName, "REXLFN")) n += 100000; } while (FindNextFileA(h, &fd));
    FindClose(h);
    return n;
}
typedef DWORD (WINAPI *GNSI)(LPCSTR, int, DWORD, PSID *, PSID *, PACL *, PACL *, PSECURITY_DESCRIPTOR *);
int main(int c, char **v)
{
    char d[300], f[300], g[300], s[300], *p; int i, k, n = c > 2 ? atoi(v[2]) : 300, q; DWORD t0, t1, t2; HANDLE h; WIN32_FIND_DATAA fd;
    if (c < 2) return 1;
    wsprintfA(d, "%s\\LFN Test Folder", v[1]);
    if (c > 3) {                                    /* the second copy */
        for (i = k = 0; i < n; i++) { wsprintfA(f, "%s\\made by the second program %d.text", d, i); k += put(f, f); }
        return k == n ? 0 : 1;
    }
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("Windows %lx\n", GetVersion());
    t(CreateDirectoryA(d, NULL), "CreateDirectory with a long name");
    t(!CreateDirectoryA(d, NULL) && GetLastError() == ERROR_ALREADY_EXISTS, "the second time: exists already");
    t0 = GetTickCount();
    for (i = k = 0; i < n; i++) { wsprintfA(f, "%s\\Some long file name %d.text", d, i); k += put(f, f); }
    t1 = GetTickCount();
    printf("%d files made in %lu ms\n", n, t1 - t0); t(k == n, "all made");
    for (i = k = 0; i < n; i++) { wsprintfA(f, "%s\\some LONG file name %d.text", d, i); wsprintfA(g, "%s\\Some long file name %d.text", d, i); k += same(f, g); }
    t2 = GetTickCount(); printf("read in %lu ms\n", t2 - t1); t(k == n, "each has its own text (asked for in other letters)");
    wsprintfA(f, "%s\\*.*", d); t0 = GetTickCount(); wsprintfA(g, "Some long file name %d.text", n - 1); k = count(f, g, &q);
    printf("%d found in %lu ms\n", k, GetTickCount() - t0); t(k == n && q, "FindFirstFile / FindNextFile: all, with their long names, no map file");
    wsprintfA(f, "%s\\*.text", d); t(count(f, NULL, NULL) == n, "FindFirstFile *.text");
    wsprintfA(f, "%s\\Some long file name 1?.text", d); k = count(f, NULL, NULL); t(k == 11, "FindFirstFile with a question mark (1 and 10 to 19: before a point it may stand for nothing)");
    /* two programs at once */
    GetModuleFileNameA(NULL, g, sizeof g); wsprintfA(s, "\"%s\" %s 60 second", g, v[1]);
    {
        STARTUPINFOA si; PROCESS_INFORMATION pi; DWORD x = 99;
        memset(&si, 0, sizeof si); si.cb = sizeof si;
        t(CreateProcessA(NULL, s, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi), "a second copy started");
        for (i = k = 0; i < 60; i++) { wsprintfA(f, "%s\\made by the first program %d.text", d, i); k += put(f, f); }
        WaitForSingleObject(pi.hProcess, 120000); GetExitCodeProcess(pi.hProcess, &x); CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
        t(k == 60 && x == 0, "both made their files");
        for (i = k = 0; i < 60; i++) {
            wsprintfA(f, "%s\\made by the first program %d.text", d, i); k += same(f, f);
            wsprintfA(f, "%s\\made by the second program %d.text", d, i); k += same(f, f);
        }
        printf("%d of 120\n", k); t(k == 120, "every file of both has its own text");
    }
    /* renaming */
    wsprintfA(f, "%s\\Some long file name 5.text", d); wsprintfA(g, "%s\\A quite different long name.document", d);
    t(MoveFileA(f, g) && !there(f) && there(g), "MoveFile to another long name");
    wsprintfA(s, "%s\\A QUITE Different Long Name.Document", d); t(MoveFileA(g, s), "MoveFile to the same letters in another case");
    h = FindFirstFileA(s, &fd); t(h != INVALID_HANDLE_VALUE && !strcmp(fd.cFileName, "A QUITE Different Long Name.Document"), "... the new case is shown"); if (h != INVALID_HANDLE_VALUE) FindClose(h);
    wsprintfA(g, "%s\\SHORT.TXT", d); t(MoveFileA(s, g) && !there(s) && there(g), "MoveFile to a short name");
    t(MoveFileExA(g, s, MOVEFILE_REPLACE_EXISTING) && there(s) && !there(g), "MoveFileEx back to the long one");
    wsprintfA(g, "%s\\A copy of the file.text", d); t(CopyFileA(s, g, TRUE) && there(g), "CopyFile"); t(!CopyFileA(s, g, TRUE), "CopyFile over it, not wanted");
    /* the other functions with a path */
    t(SetFileAttributesA(g, FILE_ATTRIBUTE_READONLY) && (GetFileAttributesA(g) & FILE_ATTRIBUTE_READONLY), "Set / GetFileAttributes"); SetFileAttributesA(g, FILE_ATTRIBUTE_NORMAL);
    { BYTE sd[1024]; DWORD need = 0; SetLastError(0); i = GetFileSecurityA(d, 7, sd, sizeof sd, &need); printf("GetFileSecurity: %d, %lu bytes\n", i, need); t(i || GetLastError() != ERROR_INVALID_NAME, "GetFileSecurity of the folder knows the name"); }
    { GNSI gn = (GNSI)GetProcAddress(LoadLibraryA("ADVAPI32.DLL"), "GetNamedSecurityInfoA"); PSECURITY_DESCRIPTOR sd = NULL; PACL a = NULL; DWORD r = gn ? gn(d, 1, 4, NULL, NULL, &a, NULL, &sd) : 9999; printf("GetNamedSecurityInfo: %lu, descriptor %d, list %d\n", r, sd != NULL, a != NULL); t(r != ERROR_INVALID_NAME, "GetNamedSecurityInfo of the folder knows the name"); }
    h = FindFirstChangeNotificationA(d, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME); t(h != INVALID_HANDLE_VALUE, "FindFirstChangeNotification"); if (h != INVALID_HANDLE_VALUE) FindCloseChangeNotification(h);
    { OFSTRUCT o; HFILE x = OpenFile(g, &o, OF_READ); t(x != HFILE_ERROR, "OpenFile"); if (x != HFILE_ERROR) _lclose(x); x = _lopen(g, OF_READ); t(x != HFILE_ERROR, "_lopen"); if (x != HFILE_ERROR) _lclose(x); }
    k = SearchPathA(d, "A copy of the file.text", NULL, sizeof f, f, &p); t(k > 0 && !lstrcmpiA(p, "A copy of the file.text") && there(f), "SearchPath, file and folder long");
    k = SearchPathA(d, "A copy of the file", ".text", sizeof f, f, &p); t(k > 0 && there(f), "SearchPath with an extension");
    t(SearchPathA(d, "There is no such file.text", NULL, sizeof f, f, &p) == 0, "SearchPath for a file that is not there");
    wsprintfA(f, "%s\\An enhanced metafile.emf", d);
    { HDC dc = CreateEnhMetaFileA(NULL, f, NULL, "a\0b\0"); HENHMETAFILE m = NULL; if (dc) { MoveToEx(dc, 1, 1, NULL); LineTo(dc, 50, 50); m = CloseEnhMetaFile(dc); } t(m != NULL && there(f), "CreateEnhMetaFile into a file"); if (m) DeleteEnhMetaFile(m); m = GetEnhMetaFileA(f); t(m != NULL, "GetEnhMetaFile"); if (m) DeleteEnhMetaFile(m); }
    wsprintfA(f, "%s\\No such folder\\a file with a long name.text", d); t(!put(f, "x"), "a file in a folder that is not there");
    wsprintfA(f, "%s\\A folder in the folder", d); wsprintfA(g, "%s\\one more long name.text", f);
    t(CreateDirectoryA(f, NULL) && put(g, "x"), "a folder in the folder with a file"); t(!RemoveDirectoryA(f), "RemoveDirectory refuses, the file is there");
    t(there(g), "... and the file is still found"); t(DeleteFileA(g) && !there(g), "DeleteFile"); t(RemoveDirectoryA(f) && !there(f), "RemoveDirectory of the emptied folder");
    t(CreateDirectoryA(f, NULL) && RemoveDirectoryA(f), "made again and removed again");
    /* all away; the folder must go */
    t0 = GetTickCount(); k = 0;
    wsprintfA(s, "%s\\*.*", d); h = FindFirstFileA(s, &fd);
    if (h != INVALID_HANDLE_VALUE) { do { if (fd.cFileName[0] == '.') continue; wsprintfA(f, "%s\\%s", d, fd.cFileName); k += DeleteFileA(f) != 0; } while (FindNextFileA(h, &fd)); FindClose(h); }
    printf("%d deleted in %lu ms\n", k, GetTickCount() - t0); t(count(s, NULL, NULL) == 0, "nothing left in the folder");
    for (i = k = 0; i < 40; i++) { wsprintfA(f, "%s\\Another long file name %d.text", d, i); k += put(f, f) && same(f, f) && DeleteFileA(f); } t(k == 40, "40 files made and deleted one after the other");
    t(RemoveDirectoryA(d) && !there(d), "RemoveDirectory");
    printf("%d steps, %d failed\n", all, bad);
    return bad;
}
