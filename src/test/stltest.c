/*
 * stltest.c - RetroExtender test: is a program that was just written started
 * from what was written, or from something older?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   STLTEST.EXE program.exe count mode [megabytes]     -> STLTEST.TXT
 *
 * Does over and over what REXLDR does when it prepares a program: the
 * original (marked for Windows 5.0, which NT 3.x and 4.0 refuse with error
 * 193) lies in its place, a changed copy (marked 3.10) is written beside it
 * and flushed, the original is moved to _REX\ and the copy takes its place.
 * Then it is started at once.  mode is a sum of
 *   1  the original is started first (error 193, as in Program Manager)
 *   2  the original's version is asked for (VERSION.DLL maps it as an image)
 *   4  no FlushFileBuffers
 *   8  written over the original in place, not moved
 *  16  the copy's version is asked for before the last write to it
 *  32  the copy is read back past the cache until it is right
 * 256  written over the original in place without emptying the file first (as a linker or an update does)
 * 128  the end with the first one that stays refused; it is left in its place
 *  64  one that is refused is replaced by a fresh copy of itself and started again
 *
 * Measured on NT 3.1 (16 MB, D: on an IDE disk in QEMU): FASTFAT and NTFS 0 of
 * 350 refused.  FAT32 with FATWIN 1.4: none when flushed; without (mode 4, 5)
 * 1 of 5, and that one for good: the disk and the cache hold the right file,
 * the image NT has made once from older sectors is taken again and again.
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static FILE *g_o; static BYTE *g_b; static DWORD g_n;
static DWORD g_how = CREATE_ALWAYS;
static int put(const char *f, WORD ma, WORD mi, int chunk)
{
    HANDLE h = CreateFileA(f, GENERIC_WRITE, 0, NULL, g_how, FILE_ATTRIBUTE_NORMAL, NULL); DWORD i, w; WORD *v = (WORD *)(g_b + *(DWORD *)(g_b + 60) + 24 + 48);
    if (h == INVALID_HANDLE_VALUE) return 0;
    v[0] = ma; v[1] = mi;
    for (i = 0; i < g_n; i += w) if (!WriteFile(h, g_b + i, g_n - i < (DWORD)chunk ? g_n - i : (DWORD)chunk, &w, NULL) || !w) break;
    CloseHandle(h);
    return i >= g_n;
}
static DWORD start(const char *f)
{
    STARTUPINFOA si; PROCESS_INFORMATION pi; char c[MAX_PATH + 4]; DWORD e;
    memset(&si, 0, sizeof si); si.cb = sizeof si; wsprintfA(c, "\"%s\"", f); SetLastError(0);
    if (!CreateProcessA(f, c, NULL, NULL, FALSE, CREATE_SUSPENDED, NULL, NULL, &si, &pi)) { e = GetLastError(); return e ? e : 0xFFFFUL; }
    TerminateProcess(pi.hProcess, 0); WaitForSingleObject(pi.hProcess, 10000); CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    return 0;
}
static void vers(const char *f) { DWORD z; GetFileVersionInfoSizeA((LPSTR)f, &z); }
/* the first page as it lies on the disk (nb) or in the cache: subsystem version, or 0xFFFFFFFF */
static DWORD head(const char *f, int nb)
{
    static BYTE *p; DWORD n, r = 0xFFFFFFFFUL, pe; HANDLE h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, nb ? FILE_FLAG_NO_BUFFERING : 0, NULL);
    if (!p) p = (BYTE *)VirtualAlloc(NULL, 65536, MEM_COMMIT, PAGE_READWRITE);
    if (h == INVALID_HANDLE_VALUE) return 0xFFFFFFFEUL;
    memset(p, 0xEE, 4096);
    if (ReadFile(h, p, 4096, &n, NULL) && n == 4096 && p[0] == 'M' && (pe = *(DWORD *)(p + 60)) < 3000) r = *(DWORD *)(p + pe + 24 + 48);
    CloseHandle(h);
    return r;
}
int main(int argc, char **argv)
{
    char dir[MAX_PATH], path[MAX_PATH], bak[MAX_PATH], tmp[MAX_PATH], *q; int i, k, n = argc > 2 ? atoi(argv[2]) : 10, mode = argc > 3 ? atoi(argv[3]) : 1, bad = 0, stay = 0, cured = 0; HANDLE h; DWORD sz, e, e0, t0 = GetTickCount();
    if (argc < 2) return 1;
    h = CreateFileA(argv[1], GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); if (h == INVALID_HANDLE_VALUE) return 2;
    sz = GetFileSize(h, NULL); g_n = argc > 4 ? (DWORD)atoi(argv[4]) << 20 : sz; if (g_n < sz) g_n = sz;
    g_b = (BYTE *)VirtualAlloc(NULL, g_n, MEM_COMMIT, PAGE_READWRITE); if (!g_b || !ReadFile(h, g_b, sz, &e, NULL)) return 3;
    CloseHandle(h);
    GetModuleFileNameA(NULL, dir, MAX_PATH); q = strrchr(dir, '\\'); *q = 0; SetCurrentDirectoryA(dir);
    wsprintfA(path, "%s\\STALE.EXE", dir); wsprintfA(tmp, "%s\\_REX", dir); CreateDirectoryA(tmp, NULL); wsprintfA(bak, "%s\\_REX\\STALE.EXE", dir); wsprintfA(tmp, "%s\\_REX\\STALE.ENW", dir);
    g_o = fopen("STLTEST.TXT", "a"); if (!g_o) return 4;
    fprintf(g_o, "%s, %lu bytes, %d times, mode %d\n", argv[1], g_n, n, mode); fflush(g_o);
    for (i = 0; i < n; i++) {
        DeleteFileA(path); DeleteFileA(bak); DeleteFileA(tmp);
        if (!put(path, 5, 0, 65536)) { fprintf(g_o, "%d: original not written %lu\n", i, GetLastError()); break; }
        e0 = mode & 1 ? start(path) : 0;
        if ((mode & 1) && !i) fprintf(g_o, "the original itself: %lu\n", e0);
        if (mode & 2) vers(path);
        if (mode & 8) { int ok; if (mode & 256) g_how = OPEN_EXISTING; ok = put(path, 3, 10, 4096); g_how = CREATE_ALWAYS; if (!ok) { fprintf(g_o, "%d: not written over %lu\n", i, GetLastError()); break; } }
        else {
            if (!put(tmp, 5, 0, 4096)) { fprintf(g_o, "%d: copy not written %lu\n", i, GetLastError()); break; }
            if (mode & 16) vers(tmp);
            h = CreateFileA(tmp, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
            if (h != INVALID_HANDLE_VALUE) { WORD v[2]; v[0] = 3; v[1] = 10; SetFilePointer(h, *(LONG *)(g_b + 60) + 24 + 48, NULL, FILE_BEGIN); WriteFile(h, v, 4, &e, NULL); CloseHandle(h); }
        }
        if (!(mode & 4)) {
            h = CreateFileA(mode & 8 ? path : tmp, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
            if (h != INVALID_HANDLE_VALUE) { if (!FlushFileBuffers(h)) fprintf(g_o, "%d: flush %lu\n", i, GetLastError()); CloseHandle(h); }
        }
        if (mode & 32) for (k = 0; k < 100 && head(mode & 8 ? path : tmp, 1) != 0x000A0003UL; k++) Sleep(20);
        if (!(mode & 8) && (!MoveFileA(path, bak) || !MoveFileA(tmp, path))) { fprintf(g_o, "%d: not moved %lu\n", i, GetLastError()); break; }
        e = start(path);
        if (e) {
            bad++; fprintf(g_o, "%d: original %lu, prepared: error %lu, on disk %08lX, in cache %08lX;", i, e0, e, head(path, 1), head(path, 0));
            for (k = 0; k < 8 && e; k++) { Sleep(1000); e = start(path); fprintf(g_o, " %lu", e); }
            if (e) stay++;
            if (e && (mode & 64)) {                         /* another file (another control block of the file system), the same bytes */
                BOOL a = CopyFileA(path, tmp, FALSE), b, c; HANDLE x = CreateFileA(tmp, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
                if (x != INVALID_HANDLE_VALUE) { FlushFileBuffers(x); CloseHandle(x); }
                b = DeleteFileA(path); c = MoveFileA(tmp, path); e = start(path);
                fprintf(g_o, "; fresh copy (%d %d %d): %lu", a, b, c, e); if (!e) cured++;
            }
            fprintf(g_o, "\n"); fflush(g_o);
            if (e && (mode & 128)) { DeleteFileA(bak); i++; break; }
        }
    }
    fprintf(g_o, "%d of %d refused, %d for good, %d of them cured, %lu ms\n\n", bad, i, stay, cured, GetTickCount() - t0); fclose(g_o);
    return bad;
}
