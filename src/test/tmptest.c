/*
 * tmptest.c - TMPTEST.EXE: GetTempFileName and names that are taken, by files
 *             and by folders; then what installers do with such a name (delete
 *             the file, make a folder of that name); a folder that held long
 *             names and is emptied has to go
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   TMPTEST X:\DIR\OUT.TXT       works in X:\DIR\TT
 *
 * Measured on Windows NT 3.1: a name taken by a folder ends the call with 0 /
 * ERROR_ACCESS_DENIED (later systems: the next free name), because
 * CreateFile(CREATE_NEW) answers 5 there and not 80 (ERROR_FILE_EXISTS).
 */
#include <windows.h>
#include <stdio.h>

static void one(FILE *o, const char *d, const char *what, int wide)
{
    char b[300]; WCHAR w[300], wd[300]; UINT n; DWORD e; BOOL x, y; DWORD e1, e2;
    SetLastError(0); b[0] = 0; w[0] = 0;
    if (wide) { MultiByteToWideChar(CP_ACP, 0, d, -1, wd, 300); n = GetTempFileNameW(wd, L"zzz", 0, w); e = GetLastError(); WideCharToMultiByte(CP_ACP, 0, w, -1, b, 300, NULL, NULL); }
    else { n = GetTempFileNameA(d, "zzz", 0, b); e = GetLastError(); }
    fprintf(o, "%-28s %c -> %x \"%s\" err %lu attr %lx", what, wide ? 'W' : 'A', n, b, e, GetFileAttributesA(b));
    if (n) {
        x = wide ? DeleteFileW(w) : DeleteFileA(b); e1 = GetLastError(); y = wide ? CreateDirectoryW(w, NULL) : CreateDirectoryA(b, NULL); e2 = GetLastError();
        fprintf(o, ", DeleteFile %d (%lu), CreateDirectory %d (%lu)", x, x ? 0 : e1, y, y ? 0 : e2);
    }
    fprintf(o, "\n"); fflush(o);
}
int main(int c, char **v)
{
    FILE *o; char d[300], b[300], x[300]; UINT n, i; int k; HANDLE h;
    if (c < 2 || !(o = fopen(v[1], "w"))) return 1;
    lstrcpyA(d, v[1]); k = lstrlenA(d); while (k && d[k - 1] != '\\') k--; lstrcpyA(d + k, "TT"); CreateDirectoryA(d, NULL);
    n = GetTempFileNameA(d, "zzz", 0, b); fprintf(o, "first %x %s\n", n, b);
    for (k = 0; k < 2; k++) {
        n = GetTempFileNameA(d, "zzz", 0, b);
        for (i = n + 1; i < n + 5; i++) { wsprintfA(x, "%s\\zzz%x.tmp", d, i); fprintf(o, "mkdir %s %d\n", x, CreateDirectoryA(x, NULL)); }
        one(o, d, "next four are folders", k); one(o, d, "again", k); one(o, d, "again", k); one(o, d, "again", k); one(o, d, "again", k);
    }
    n = GetTempFileNameA(d, "zzz", 0, b); fprintf(o, "now %x %s\n", n, b);
    for (i = n + 1; i < n + 3; i++) { wsprintfA(x, "%s\\zzz%x.tmp", d, i); h = CreateFileA(x, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); CloseHandle(h); }
    one(o, d, "next two are files", 0); one(o, d, "again", 1);
    h = CreateFileA(d, GENERIC_READ, 0, NULL, CREATE_NEW, 0, NULL); fprintf(o, "CreateFile(CREATE_NEW) on a folder: %d err %lu\n", h != INVALID_HANDLE_VALUE, GetLastError());
    for (k = 0; k < 2; k++) {
        WCHAR w[300]; BOOL r;
        wsprintfA(b, "%s\\LF", d); fprintf(o, "folder %s: made %d", b, CreateDirectoryA(b, NULL));
        for (i = 0; i < 2; i++) { wsprintfA(x, "%s\\%s", b, i ? "another long name.sft" : "a long file name.mvx"); h = CreateFileA(x, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); fprintf(o, ", file %d", h != INVALID_HANDLE_VALUE); CloseHandle(h); }
        MultiByteToWideChar(CP_ACP, 0, b, -1, w, 300);
        fprintf(o, ", delete %d", DeleteFileA(x)); SetLastError(0); r = k ? RemoveDirectoryW(w) : RemoveDirectoryA(b); fprintf(o, ", RemoveDirectory%c with one left %d (%lu)", k ? 'W' : 'A', r, GetLastError());
        wsprintfA(x, "%s\\a long file name.mvx", b); fprintf(o, ", delete %d", DeleteFileA(x)); SetLastError(0); r = k ? RemoveDirectoryW(w) : RemoveDirectoryA(b); fprintf(o, ", then %d (%lu), attributes %lx\n", r, r ? 0 : GetLastError(), GetFileAttributesA(b));
    }
    fprintf(o, "done\n"); fclose(o);
    return 0;
}
