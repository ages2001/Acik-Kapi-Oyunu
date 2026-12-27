/*
 * fstest.c - guest probe: the file calls a database library makes
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   FSTEST [DIR]        writes FSTEST.TXT to the current directory
 *
 * The sequence SQLite's Windows layer runs when it opens a database, with
 * the ANSI functions (its path on Windows 9x) and the Unicode ones, each
 * with its result and error: size queries of GetFullPathName, attribute
 * queries for missing files, CreateFile with the share and flag bits it
 * passes, byte-range locks at 0x40000000, file size and truncation, file
 * mappings.  Shows which call a system answers differently.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static FILE *out;
static void say(const char *fmt, ...)
{
    char b[500]; va_list a;
    va_start(a, fmt); vsprintf(b, fmt, a); va_end(a);
    fputs(b, stdout); if (out) { fputs(b, out); fflush(out); }
}
#define R(expr) (SetLastError(0), (DWORD)(expr))

int main(int argc, char **argv)
{
    char dir[MAX_PATH], name[MAX_PATH], buf[MAX_PATH], *part; WCHAR wname[MAX_PATH], wbuf[MAX_PATH]; DWORD r, e, n;
    HANDLE h, m; void *v; OVERLAPPED ov;
    out = fopen("FSTEST.TXT", "w");
    if (argc > 1) lstrcpyA(dir, argv[1]); else GetCurrentDirectoryA(sizeof dir, dir);
    wsprintfA(name, "%s\\Probe Data.sqlite", dir);
    MultiByteToWideChar(CP_ACP, 0, name, -1, wname, MAX_PATH);
    say("GetVersion %08lX  file \"%s\"\n", GetVersion(), name);
    DeleteFileA(name);

    r = R(GetFullPathNameA(name, 0, NULL, NULL)); e = GetLastError(); say("GetFullPathNameA(name,0,NULL,NULL) = %lu err %lu (length is %d)\n", r, e, lstrlenA(name));
    r = R(GetFullPathNameA(name, sizeof buf, buf, &part)); e = GetLastError(); say("GetFullPathNameA(name,260,buf,&part) = %lu err %lu\n", r, e);
    r = R(GetFullPathNameA("Probe Data.sqlite", 0, NULL, NULL)); e = GetLastError(); say("GetFullPathNameA(relative,0,NULL,NULL) = %lu err %lu\n", r, e);
    r = R(GetFullPathNameW(wname, 0, NULL, NULL)); e = GetLastError(); say("GetFullPathNameW(name,0,NULL,NULL) = %lu err %lu\n", r, e);
    r = R(GetFullPathNameW(wname, MAX_PATH, wbuf, NULL)); e = GetLastError(); say("GetFullPathNameW(name,260,buf,NULL) = %lu err %lu\n", r, e);
    r = R(GetFileAttributesA(name)); e = GetLastError(); say("GetFileAttributesA(missing) = %08lX err %lu\n", r, e);
    r = R(GetFileAttributesA(dir)); e = GetLastError(); say("GetFileAttributesA(dir) = %08lX err %lu\n", r, e);
    r = R(GetTempPathA(sizeof buf, buf)); e = GetLastError(); say("GetTempPathA = %lu err %lu \"%s\"\n", r, e, r ? buf : "");

    h = CreateFileA(name, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    e = GetLastError(); say("CreateFileA(rw, share rw, OPEN_ALWAYS, NORMAL) = %08lX err %lu\n", (DWORD)h, e);
    if (h == INVALID_HANDLE_VALUE) {
        h = CreateFileA(name, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, 0, NULL);
        e = GetLastError(); say("CreateFileA(rw, no share, OPEN_ALWAYS, 0) = %08lX err %lu\n", (DWORD)h, e);
    }
    if (h != INVALID_HANDLE_VALUE) {
        HANDLE h2;
        r = R(WriteFile(h, "SQLite format 3", 16, &n, NULL)); e = GetLastError(); say("WriteFile = %lu err %lu wrote %lu\n", r, e, n);
        r = R(GetFileSize(h, &n)); e = GetLastError(); say("GetFileSize = %lu err %lu\n", r, e);
        r = R(LockFile(h, 0x40000000UL + 2 + 17, 0, 1, 0)); e = GetLastError(); say("LockFile(1 byte in the shared range) = %lu err %lu\n", r, e);
        r = R(LockFile(h, 0x40000000UL + 1, 0, 1, 0)); e = GetLastError(); say("LockFile(reserved byte) = %lu err %lu\n", r, e);
        r = R(LockFile(h, 0x40000000UL, 0, 1, 0)); e = GetLastError(); say("LockFile(pending byte) = %lu err %lu\n", r, e);
        r = R(UnlockFile(h, 0x40000000UL + 2 + 17, 0, 1, 0)); e = GetLastError(); say("UnlockFile(shared byte) = %lu err %lu\n", r, e);
        r = R(LockFile(h, 0x40000000UL + 2, 0, 510, 0)); e = GetLastError(); say("LockFile(whole shared range, 510) = %lu err %lu\n", r, e);
        r = R(UnlockFile(h, 0x40000000UL + 2, 0, 510, 0)); e = GetLastError(); say("UnlockFile(510) = %lu err %lu\n", r, e);
        r = R(UnlockFile(h, 0x40000000UL, 0, 1, 0)); UnlockFile(h, 0x40000000UL + 1, 0, 1, 0);
        memset(&ov, 0, sizeof ov); ov.Offset = 0x40000002UL;
        r = R(LockFileEx(h, 1 /* fail immediately */, 0, 510, 0, &ov)); e = GetLastError(); say("LockFileEx(shared, 510) = %lu err %lu\n", r, e);
        if (r) { r = R(UnlockFileEx(h, 0, 510, 0, &ov)); e = GetLastError(); say("UnlockFileEx = %lu err %lu\n", r, e); }
        h2 = CreateFileA(name, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        e = GetLastError(); say("second CreateFileA on the open file = %08lX err %lu\n", (DWORD)h2, e);
        if (h2 != INVALID_HANDLE_VALUE) CloseHandle(h2);
        r = R(SetFilePointer(h, 32768, NULL, FILE_BEGIN)); e = GetLastError(); say("SetFilePointer(32768) = %lu err %lu\n", r, e);
        r = R(SetEndOfFile(h)); e = GetLastError(); say("SetEndOfFile = %lu err %lu\n", r, e);
        r = R(FlushFileBuffers(h)); e = GetLastError(); say("FlushFileBuffers = %lu err %lu\n", r, e);
        m = CreateFileMappingA(h, NULL, PAGE_READWRITE, 0, 32768, NULL); e = GetLastError(); say("CreateFileMappingA(32768) = %08lX err %lu\n", (DWORD)m, e);
        if (m) {
            v = MapViewOfFile(m, FILE_MAP_WRITE | FILE_MAP_READ, 0, 0, 32768); e = GetLastError(); say("MapViewOfFile = %08lX err %lu\n", (DWORD)v, e);
            if (v) UnmapViewOfFile(v);
            CloseHandle(m);
        }
        {   /* does a byte-range lock keep a mapped view of the same bytes from being read?
             * (a database's shared-memory file holds its lock bytes inside the first mapped page) */
            HANDLE m2; BYTE *v2; int bad;
            FlushFileBuffers(h);
            r = R(LockFile(h, 120, 0, 8, 0)); e = GetLastError(); say("LockFile(bytes 120..127) = %lu err %lu\n", r, e);
            m2 = CreateFileMappingA(h, NULL, PAGE_READWRITE, 0, 32768, NULL); e = GetLastError();
            v2 = m2 ? (BYTE *)MapViewOfFile(m2, FILE_MAP_WRITE | FILE_MAP_READ, 0, 0, 32768) : NULL;
            say("mapping with the lock held: map %08lX view %08lX err %lu\n", (DWORD)m2, (DWORD)v2, e);
            if (v2) {
                bad = IsBadReadPtr(v2 + 0x20, 16); say("  read of view+0x20 (same page as the lock): %s\n", bad ? "FAULTS" : "ok");
                bad = IsBadReadPtr(v2 + 0x2000, 16); say("  read of view+0x2000 (another page): %s\n", bad ? "FAULTS" : "ok");
                bad = IsBadWritePtr(v2 + 0x40, 4); say("  write of view+0x40: %s\n", bad ? "FAULTS" : "ok");
                UnmapViewOfFile(v2);
            }
            if (m2) CloseHandle(m2);
            UnlockFile(h, 120, 0, 8, 0);
            m2 = CreateFileMappingA(h, NULL, PAGE_READWRITE, 0, 32768, NULL);
            v2 = m2 ? (BYTE *)MapViewOfFile(m2, FILE_MAP_WRITE | FILE_MAP_READ, 0, 0, 32768) : NULL;
            if (v2) { bad = IsBadReadPtr(v2 + 0x20, 16); say("after UnlockFile: read of view+0x20: %s\n", bad ? "FAULTS" : "ok"); UnmapViewOfFile(v2); }
            if (m2) CloseHandle(m2);
        }
        CloseHandle(h);
    }
    h = CreateFileW(wname, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    e = GetLastError(); say("CreateFileW = %08lX err %lu\n", (DWORD)h, e);
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    h = CreateFileA(name, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | 4 /* FILE_SHARE_DELETE */, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    e = GetLastError(); say("CreateFileA(share rw + delete) = %08lX err %lu\n", (DWORD)h, e);
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    r = R(DeleteFileA(name)); e = GetLastError(); say("DeleteFileA = %lu err %lu\n", r, e);
    if (out) fclose(out);
    return 0;
}
