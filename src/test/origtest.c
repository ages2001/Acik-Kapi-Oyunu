/*
 * origtest.c - ORIGTEST.EXE: files REX prepared in place, read, copied, moved
 *              and deleted (src/shim/shimapi167.c).  Windows NT 3.x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   ORIGTEST FOLDER REXSHIM.DLL PROGRAM.EXE
 *
 * PROGRAM.EXE is a prepared program (its original in _REX\ beside it).  It is
 * copied with its original into a new folder FOLDER\OT, then everything is
 * done there with REXSHIM's functions and looked at with the system's own.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static HMODULE shim; static int ok, bad;
static void is(const char *what, long got, long want) { if (got == want) ok++; else { bad++; printf("FAILED %s: %ld, not %ld\n", what, got, want); } }
static long size(const char *f) { WIN32_FIND_DATAA d; HANDLE h = FindFirstFileA(f, &d); if (h == INVALID_HANDLE_VALUE) return -1; FindClose(h); return (long)d.nFileSizeLow; }
static char dir[MAX_PATH], b1[MAX_PATH], b2[MAX_PATH];
static const char *in(char *b, const char *n) { wsprintfA(b, "%s\\%s", dir, n); return b; }
int main(int c, char **v)
{
    HANDLE (WINAPI *cf)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE); HANDLE (WINAPI *cw)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
    BOOL (WINAPI *cp)(LPCSTR, LPCSTR, BOOL), (WINAPI *mv)(LPCSTR, LPCSTR), (WINAPI *del)(LPCSTR), (WINAPI *rd)(LPCSTR); HFILE (WINAPI *lo)(LPCSTR, int);
    char org[MAX_PATH], *p; long prep, orig; HANDLE h; HFILE lf; WCHAR w[MAX_PATH]; DWORD t; int i;
    if (c < 4) { printf("ORIGTEST FOLDER REXSHIM.DLL PROGRAM.EXE\n"); return 1; }
    shim = LoadLibraryA(v[2]); if (!shim) { printf("no %s\n", v[2]); return 1; }
    cf = (void *)GetProcAddress(shim, "CreateFileA"); cw = (void *)GetProcAddress(shim, "CreateFileW"); cp = (void *)GetProcAddress(shim, "CopyFileA"); mv = (void *)GetProcAddress(shim, "MoveFileA"); del = (void *)GetProcAddress(shim, "DeleteFileA"); rd = (void *)GetProcAddress(shim, "RemoveDirectoryA"); lo = (void *)GetProcAddress(shim, "_lopen");
    lstrcpyA(org, v[3]); p = org + lstrlenA(org); while (p > org && p[-1] != '\\') p--;
    memmove(p + 5, p, lstrlenA(p) + 1); memcpy(p, "_REX\\", 5);
    prep = size(v[3]); orig = size(org); printf("prepared %ld bytes, original %ld\n", prep, orig);
    if (prep < 0 || orig < 0) return 1;
    wsprintfA(dir, "%s\\OT", v[1]); CreateDirectoryA(dir, NULL); CreateDirectoryA(in(b1, "_REX"), NULL); CreateDirectoryA(in(b1, "SUB"), NULL);
    CopyFileA(v[3], in(b1, "P.EXE"), FALSE); CopyFileA(org, in(b1, "_REX\\P.EXE"), FALSE);
    h = cf(in(b1, "P.EXE"), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); is("CreateFileA, reading", (long)GetFileSize(h, NULL), orig); CloseHandle(h);
    MultiByteToWideChar(CP_ACP, 0, b1, -1, w, MAX_PATH); h = cw(w, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); is("CreateFileW, reading", (long)GetFileSize(h, NULL), orig); CloseHandle(h);
    h = cf(b1, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); is("CreateFileA, writing", (long)GetFileSize(h, NULL), prep); CloseHandle(h);
    lf = lo(b1, OF_READ); is("_lopen", (long)GetFileSize((HANDLE)lf, NULL), orig); _lclose(lf);
    is("CopyFile", cp(b1, in(b2, "C.EXE"), FALSE) != 0, 1); is("  the copy", size(b2), orig);
    is("MoveFile", mv(b1, in(b2, "SUB\\Q.EXE")) != 0, 1); is("  moved", size(b2), prep); is("  its original too", size(in(b1, "SUB\\_REX\\Q.EXE")), orig); is("  nothing left of it", size(in(b1, "_REX\\P.EXE")), -1); is("  nor the folder", GetFileAttributesA(in(b1, "_REX")) == 0xFFFFFFFFUL, 1);
    h = cf(b2, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); is("reading at the new place", (long)GetFileSize(h, NULL), orig); CloseHandle(h);
    is("DeleteFile", del(b2) != 0, 1); is("  the original too", size(in(b1, "SUB\\_REX\\Q.EXE")), -1); is("  and _REX", GetFileAttributesA(in(b1, "SUB\\_REX")) == 0xFFFFFFFFUL, 1);
    /* a folder with nothing but REX's */
    CopyFileA(v[3], in(b1, "SUB\\RXTEST.DLL"), FALSE); CopyFileA(v[2], in(b1, "SUB\\REXSHIM.DLL"), FALSE); h = CreateFileA(in(b1, "SUB\\X.RXP"), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); CloseHandle(h);
    CopyFileA(org, in(b1, "SUB\\OWN.TXT"), FALSE);
    is("RemoveDirectory, a file of the program's left", rd(in(b1, "SUB")), 0); is("  nothing was removed", size(in(b2, "SUB\\RXTEST.DLL")), prep);
    DeleteFileA(in(b2, "SUB\\OWN.TXT")); is("RemoveDirectory, only REX's files left", rd(b1) != 0, 1); is("  gone", GetFileAttributesA(b1) == 0xFFFFFFFFUL, 1);
    /* how much does it cost? */
    t = GetTickCount(); for (i = 0; i < 300; i++) { h = cf(in(b1, "C.EXE"), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); CloseHandle(h); } printf("300 opens %lu ms, ", GetTickCount() - t);
    t = GetTickCount(); for (i = 0; i < 300; i++) { h = CreateFileA(in(b1, "C.EXE"), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); CloseHandle(h); } printf("the system's %lu ms\n", GetTickCount() - t);
    DeleteFileA(b1); RemoveDirectoryA(dir);
    printf("%d right, %d failed\n", ok, bad);
    return bad != 0;
}
