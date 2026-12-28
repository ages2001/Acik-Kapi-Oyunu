/*
 * rexfresh.h - a file that was just written and is to be run (REXLDR, REXCORE)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows NT makes the image of a program from what lies on the disk, and
 * keeps it when the program has ended, or never began: the next start gets
 * the same one, as long as the file system has a control block for the file.
 * An image made a moment too early - from sectors the cache has not written
 * yet - therefore stays wrong until Windows is started again, while everybody
 * who reads the file finds it right.
 *
 * Measured on NT 3.1 with src/test/stltest.c (16 MB): the FAT driver of NT 3.1
 * and NTFS write the cache out first and never went wrong (350 tries); on a
 * FAT32 volume of FATWIN 1.4 a program that took the place of another one and
 * was started before the cache was written gave error 193 at once and at every
 * further try, disk and cache being right (3 of 50).  A fresh copy of the file
 * - another control block - was started without fail.  CreateProcess itself
 * says 193 for whatever keeps NT 3.1 from making the image (read in its
 * KERNEL32 at 778862D9h; only three states have another number).
 *
 * rexfr_to_disk: written out, then read back past the cache until that is what
 *                was written.  A flush alone may do nothing (rexldr.c, to_disk).
 * rexfr_renew:   the file's place is taken by a fresh copy of itself.
 */
#ifndef REXFRESH_H
#define REXFRESH_H
#include <windows.h>
#define REXFR_BLK 0x10000UL
#define REXFR_ALL 0x4000000UL          /* up to 64 MB all of it, of larger files 8 MB at the beginning and at the end */

/* 1: the disk has what the cache has; 0: not yet; -1: cannot be told */
static int rexfr_same(const char *f)
{
    BYTE *b; DWORD sz, at = 0, n, m; int r = -1;
    HANDLE c, d = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_FLAG_NO_BUFFERING, NULL);
    if (d == INVALID_HANDLE_VALUE) return -1;
    c = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    b = (BYTE *)VirtualAlloc(NULL, 2 * REXFR_BLK, MEM_COMMIT, PAGE_READWRITE);
    if (c != INVALID_HANDLE_VALUE && b && (sz = GetFileSize(c, NULL)) != 0xFFFFFFFFUL) {
        for (r = 1; at < sz; at += REXFR_BLK) {
            if (sz > REXFR_ALL && at == 0x800000UL) {
                at = (sz - 0x800000UL) & ~(REXFR_BLK - 1);
                if (SetFilePointer(c, (LONG)at, NULL, FILE_BEGIN) != at || SetFilePointer(d, (LONG)at, NULL, FILE_BEGIN) != at) { r = -1; break; }
            }
            if (!ReadFile(d, b, REXFR_BLK, &n, NULL) || !ReadFile(c, b + REXFR_BLK, REXFR_BLK, &m, NULL)) { r = -1; break; }      /* (a volume with sectors of its own size) */
            if (n < m || memcmp(b, b + REXFR_BLK, m)) { r = 0; break; }
            if (!m) break;
        }
    }
    if (b) VirtualFree(b, 0, MEM_RELEASE);
    if (c != INVALID_HANDLE_VALUE) CloseHandle(c);
    CloseHandle(d);
    return r;
}
/* the number of times the disk had something older (0: right at once) */
static int rexfr_to_disk(const char *f)
{
    int i; HANDLE h; DWORD e = GetLastError();
    for (i = 0; i < 50; i++) {
        h = CreateFileA(f, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        if (h != INVALID_HANDLE_VALUE) { FlushFileBuffers(h); CloseHandle(h); }
        if (rexfr_same(f)) break;
        Sleep(100);
    }
    SetLastError(e);
    return i;
}
/* tmp, aside: names in the same volume that are free or may be deleted.  1: done */
static int rexfr_renew(const char *f, const char *tmp, const char *aside)
{
    SetFileAttributesA(tmp, FILE_ATTRIBUTE_NORMAL); DeleteFileA(tmp);
    if (!CopyFileA(f, tmp, FALSE)) return 0;
    rexfr_to_disk(tmp);
    SetFileAttributesA(aside, FILE_ATTRIBUTE_NORMAL); DeleteFileA(aside);
    if (!MoveFileA(f, aside)) { DeleteFileA(tmp); return 0; }
    if (!MoveFileA(tmp, f)) { MoveFileA(aside, f); DeleteFileA(tmp); return 0; }
    DeleteFileA(aside);                                       /* (in use somewhere: goes at the next time) */
    return 1;
}
#endif
