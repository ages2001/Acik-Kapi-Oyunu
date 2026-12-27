/*
 * rexftr.h - REXSHIM: a record of the file calls (REX_FILETRACE=1, with
 *            REX_TRACE=file)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * To be included after windows.h, in the files whose wrappers call the
 * system's file functions: each call goes on as it is, and its name, its path,
 * its answer and the last error are written down.  One comparison per call when
 * it is not asked for.
 */
#ifndef REXFTR_H
#define REXFTR_H
extern int rexsh_ftr;                                        /* 0: not asked for (shimapi26.c) */
ULONG_PTR rexsh_file_trace(const char *fn, const void *name, int wide, ULONG_PTR r);
#define FTR(T, fn, a, w, call) ((T)(rexsh_ftr ? rexsh_file_trace(fn, a, w, (ULONG_PTR)(call)) : (ULONG_PTR)(call)))
#define CreateFileW(a, b, c, d, e, f, g)     FTR(HANDLE, "CreateFileW", a, 1, (CreateFileW)(a, b, c, d, e, f, g))
#define CreateFileA(a, b, c, d, e, f, g)     FTR(HANDLE, "CreateFileA", a, 0, (CreateFileA)(a, b, c, d, e, f, g))
#define GetFileAttributesW(a)                FTR(DWORD, "GetFileAttributesW", a, 1, (GetFileAttributesW)(a))
#define GetFileAttributesA(a)                FTR(DWORD, "GetFileAttributesA", a, 0, (GetFileAttributesA)(a))
#define SetFileAttributesW(a, b)             FTR(BOOL, "SetFileAttributesW", a, 1, (SetFileAttributesW)(a, b))
#define SetFileAttributesA(a, b)             FTR(BOOL, "SetFileAttributesA", a, 0, (SetFileAttributesA)(a, b))
#define FindFirstFileW(a, b)                 FTR(HANDLE, "FindFirstFileW", a, 1, (FindFirstFileW)(a, b))
#define FindFirstFileA(a, b)                 FTR(HANDLE, "FindFirstFileA", a, 0, (FindFirstFileA)(a, b))
#define DeleteFileW(a)                       FTR(BOOL, "DeleteFileW", a, 1, (DeleteFileW)(a))
#define DeleteFileA(a)                       FTR(BOOL, "DeleteFileA", a, 0, (DeleteFileA)(a))
#define MoveFileW(a, b)                      FTR(BOOL, "MoveFileW", a, 1, (MoveFileW)(a, b))
#define MoveFileA(a, b)                      FTR(BOOL, "MoveFileA", a, 0, (MoveFileA)(a, b))
#define MoveFileExW(a, b, c)                 FTR(BOOL, "MoveFileExW", a, 1, (MoveFileExW)(a, b, c))
#define MoveFileExA(a, b, c)                 FTR(BOOL, "MoveFileExA", a, 0, (MoveFileExA)(a, b, c))
#define CopyFileW(a, b, c)                   FTR(BOOL, "CopyFileW", a, 1, (CopyFileW)(a, b, c))
#define CopyFileA(a, b, c)                   FTR(BOOL, "CopyFileA", a, 0, (CopyFileA)(a, b, c))
#define CreateDirectoryW(a, b)               FTR(BOOL, "CreateDirectoryW", a, 1, (CreateDirectoryW)(a, b))
#define CreateDirectoryA(a, b)               FTR(BOOL, "CreateDirectoryA", a, 0, (CreateDirectoryA)(a, b))
#define RemoveDirectoryW(a)                  FTR(BOOL, "RemoveDirectoryW", a, 1, (RemoveDirectoryW)(a))
#define RemoveDirectoryA(a)                  FTR(BOOL, "RemoveDirectoryA", a, 0, (RemoveDirectoryA)(a))
#define GetTempFileNameW(a, b, c, d)         FTR(UINT, "GetTempFileNameW", a, 1, (GetTempFileNameW)(a, b, c, d))
#define GetTempFileNameA(a, b, c, d)         FTR(UINT, "GetTempFileNameA", a, 0, (GetTempFileNameA)(a, b, c, d))
#define GetDiskFreeSpaceW(a, b, c, d, e)     FTR(BOOL, "GetDiskFreeSpaceW", a, 1, (GetDiskFreeSpaceW)(a, b, c, d, e))
#define GetDiskFreeSpaceA(a, b, c, d, e)     FTR(BOOL, "GetDiskFreeSpaceA", a, 0, (GetDiskFreeSpaceA)(a, b, c, d, e))
#define GetVolumeInformationW(a, b, c, d, e, f, g, h) FTR(BOOL, "GetVolumeInformationW", a, 1, (GetVolumeInformationW)(a, b, c, d, e, f, g, h))
#define GetVolumeInformationA(a, b, c, d, e, f, g, h) FTR(BOOL, "GetVolumeInformationA", a, 0, (GetVolumeInformationA)(a, b, c, d, e, f, g, h))
#define GetDriveTypeW(a)                     FTR(UINT, "GetDriveTypeW", a, 1, (GetDriveTypeW)(a))
#define GetFullPathNameW(a, b, c, d)         FTR(DWORD, "GetFullPathNameW", a, 1, (GetFullPathNameW)(a, b, c, d))
#endif
