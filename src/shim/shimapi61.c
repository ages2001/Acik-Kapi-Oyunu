/*
 * shimapi61.c - RetroExtender shim: the native file functions libuv asks
 *               NTDLL for, on Windows 9x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * libuv (Node.js, so Electron) fetches its NTDLL functions with
 * GetProcAddress when it starts, and ends the process when one is missing:
 * Electron 44 on Windows 95 stopped in uv_winapi_init with
 * uv_fatal_error(ERROR_PROC_NOT_FOUND, "GetProcAddress") - a breakpoint
 * exception from DebugBreak, seen in REXSHIM's crash trace.  Windows 9x's
 * NTDLL has none of them.  RtlNtStatusToDosError, NtQueryInformationFile,
 * NtSetInformationFile, NtQueryInformationProcess and NtQuerySystemInformation
 * come from other batches (NtDeviceIoControlFile: shimapi10.c, which answers
 * STATUS_NOT_IMPLEMENTED); these are the two that were missing:
 *
 *   NtQueryVolumeInformationFile  FileFsVolumeInformation (serial number of
 *       the handle's file, label of the drive with that serial),
 *       FileFsSizeInformation, FileFsDeviceInformation,
 *       FileFsAttributeInformation, FileFsFullSizeInformation; others
 *       STATUS_INVALID_INFO_CLASS
 *   NtQueryDirectoryFile  on a directory handle of REXSHIM's (shimapi32.c):
 *       FileDirectoryInformation, FileFullDirectoryInformation,
 *       FileBothDirectoryInformation, FileNamesInformation,
 *       FileIdBothDirectoryInformation, FileIdFullDirectoryInformation;
 *       synchronous (an event given is set)
 *
 * Where the system's NTDLL has the function (Windows NT), that is called.
 *
 * Also: a program that asks GetProcAddress for CommandLineToArgvW on
 * Windows 9x gets REXSHIM's (shimapi14.c).  SHELL32 of Windows 95 exports
 * it as a stub that returns NULL (CLTEST), and REXCORE takes a *W export
 * of the system as it is unless REXSHIM asks for it here; Electron
 * resolves it through its delay-load table and returned -1 from wWinMain
 * at once (gdb: the call returned NULL).
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI

typedef struct { LONG Status; ULONG_PTR Information; } IOSB61;
typedef struct { USHORT Length, MaximumLength; WCHAR *Buffer; } USTR61;

#define ST_OK             0L
#define ST_NO_MORE_FILES  ((LONG)0x80000006UL)
#define ST_BUF_OVERFLOW   ((LONG)0x80000005UL)
#define ST_INVALID_CLASS  ((LONG)0xC0000003UL)
#define ST_LENGTH         ((LONG)0xC0000004UL)
#define ST_ACCESS_VIOL    ((LONG)0xC0000005UL)
#define ST_HANDLE         ((LONG)0xC0000008UL)
#define ST_INVALID_PARAM  ((LONG)0xC000000DUL)
#define ST_NO_SUCH_FILE   ((LONG)0xC000000FUL)
#define ST_INVALID_DEVREQ ((LONG)0xC0000010UL)
#define ST_BUF_TOO_SMALL  ((LONG)0xC0000023UL)
#define ST_NOT_SUPPORTED  ((LONG)0xC00000BBUL)

BOOL WINAPI rex_GetFileInformationByHandle(HANDLE h, LPBY_HANDLE_FILE_INFORMATION fi);   /* shimapi32.c */
int rexsh_d9_is(HANDLE h);
int rexsh_d9_path(HANDLE h, char *out, int cb);

static FARPROC host61(const char *fn)
{
    HMODULE m = GetModuleHandleA("NTDLL.DLL");
    return m ? GetProcAddress(m, fn) : NULL;
}
static LONG st_of61(DWORD e)
{
    switch (e) {
    case ERROR_INVALID_HANDLE:    return ST_HANDLE;
    case ERROR_ACCESS_DENIED:     return (LONG)0xC0000022UL;
    case ERROR_INVALID_PARAMETER: return ST_INVALID_PARAM;
    case ERROR_FILE_NOT_FOUND:    return (LONG)0xC0000034UL;
    case ERROR_PATH_NOT_FOUND:    return (LONG)0xC000003AUL;
    case ERROR_NOT_READY:         return (LONG)0xC00000A3UL;
    case ERROR_INVALID_FUNCTION:
    case ERROR_NOT_SUPPORTED:
    case ERROR_CALL_NOT_IMPLEMENTED: return ST_INVALID_DEVREQ;
    case ERROR_INSUFFICIENT_BUFFER: return ST_BUF_TOO_SMALL;
    case ERROR_MORE_DATA:         return ST_BUF_OVERFLOW;
    }
    return (LONG)(0xC0070000UL | (e & 0xFFFF));
}
static LONG done61(IOSB61 *io, HANDLE ev, LONG st, ULONG_PTR info)
{
    if (io) { io->Status = st; io->Information = info; }
    if (ev && st >= 0) SetEvent(ev);
    return st;
}
static int a2w61(const char *a, WCHAR *w, int cch)
{
    int n = MultiByteToWideChar(CP_ACP, 0, a, -1, w, cch);
    return n > 0 ? n - 1 : 0;
}
static void put_li61(BYTE *p, ULONGLONG v) { ((DWORD *)p)[0] = (DWORD)v; ((DWORD *)p)[1] = (DWORD)(v >> 32); }

/* ---- the drive of a handle ---------------------------------------------------
 * A directory handle of REXSHIM's carries its path.  Windows 9x keeps no
 * name for a file handle; its volume serial number (GetFileInformationByHandle)
 * is matched against the drives that are not floppies. */
static int root61(HANDLE h, char root[4], DWORD *serial)
{
    BY_HANDLE_FILE_INFORMATION fi; char p[MAX_PATH * 2], r[4] = "C:\\"; DWORD s;
    if (rexsh_d9_path(h, p, sizeof p) && p[0] && p[1] == ':') {
        root[0] = p[0]; root[1] = ':'; root[2] = '\\'; root[3] = 0;
        if (serial) { *serial = 0; GetVolumeInformationA(root, NULL, 0, serial, NULL, NULL, NULL, 0); }
        return 1;
    }
    if (!rex_GetFileInformationByHandle(h, &fi)) return 0;
    if (serial) *serial = fi.dwVolumeSerialNumber;
    for (r[0] = 'C'; r[0] <= 'Z'; r[0]++) {
        UINT t = GetDriveTypeA(r);
        if (t != DRIVE_FIXED && t != DRIVE_REMOTE && t != DRIVE_CDROM && t != DRIVE_RAMDISK) continue;
        if (GetVolumeInformationA(r, NULL, 0, &s, NULL, NULL, NULL, 0) && s == fi.dwVolumeSerialNumber) {
            root[0] = r[0]; root[1] = ':'; root[2] = '\\'; root[3] = 0;
            return 1;
        }
    }
    return 0;
}

/* ---- NtQueryVolumeInformationFile -------------------------------------------- */
REXAPI LONG WINAPI rex_NtQueryVolumeInformationFile(HANDLE h, IOSB61 *io, PVOID buf, ULONG len, int cls)
{
    typedef LONG (WINAPI *P)(HANDLE, IOSB61 *, PVOID, ULONG, int);
    P real = (P)host61("NtQueryVolumeInformationFile");
    BYTE *o = (BYTE *)buf; char root[4]; DWORD serial = 0;
    if (real) return real(h, io, buf, len, cls);
    if (!buf) return done61(io, NULL, ST_ACCESS_VIOL, 0);
    switch (cls) {
    case 1: {                                   /* FileFsVolumeInformation */
        char lab[64]; WCHAR wl[64]; int n = 0; ULONG need;
        if (len < 24) return done61(io, NULL, ST_LENGTH, 0);
        lab[0] = 0;
        if (!root61(h, root, &serial)) {
            BY_HANDLE_FILE_INFORMATION fi;
            if (!rex_GetFileInformationByHandle(h, &fi)) return done61(io, NULL, st_of61(GetLastError()), 0);
            serial = fi.dwVolumeSerialNumber;
        } else GetVolumeInformationA(root, lab, sizeof lab, NULL, NULL, NULL, NULL, 0);
        if (lab[0]) n = a2w61(lab, wl, 64);
        memset(o, 0, 18);
        *(DWORD *)(o + 8) = serial;
        need = 18 + (ULONG)n * 2;
        if (need > len) {                      /* the label cut, as NT does */
            ULONG fit = (len - 18) / 2;
            *(DWORD *)(o + 12) = (DWORD)n * 2;
            memcpy(o + 18, wl, fit * 2);
            return done61(io, NULL, ST_BUF_OVERFLOW, len);
        }
        *(DWORD *)(o + 12) = (DWORD)n * 2;
        memcpy(o + 18, wl, (size_t)n * 2);
        return done61(io, NULL, ST_OK, need);
    }
    case 3: case 7: {                           /* FileFsSizeInformation / FileFsFullSizeInformation */
        DWORD spc, bps, fr, tot;
        ULONG need = cls == 3 ? 24 : 32;
        if (len < need) return done61(io, NULL, ST_LENGTH, 0);
        if (!root61(h, root, NULL)) return done61(io, NULL, ST_NOT_SUPPORTED, 0);
        if (!GetDiskFreeSpaceA(root, &spc, &bps, &fr, &tot)) return done61(io, NULL, st_of61(GetLastError()), 0);
        memset(o, 0, need);
        put_li61(o, tot);
        put_li61(o + 8, fr);
        if (cls == 7) { put_li61(o + 16, fr); *(DWORD *)(o + 24) = spc; *(DWORD *)(o + 28) = bps; }
        else { *(DWORD *)(o + 16) = spc; *(DWORD *)(o + 20) = bps; }
        return done61(io, NULL, ST_OK, need);
    }
    case 4: {                                   /* FileFsDeviceInformation */
        DWORD t, dev = 0x22, ch = 0, mode;      /* FILE_DEVICE_UNKNOWN */
        if (len < 8) return done61(io, NULL, ST_LENGTH, 0);
        t = rexsh_d9_is(h) ? FILE_TYPE_DISK : GetFileType(h);
        if (t == FILE_TYPE_DISK) {
            dev = 7;                            /* FILE_DEVICE_DISK */
            if (root61(h, root, NULL)) {
                UINT dt = GetDriveTypeA(root);
                if (dt == DRIVE_REMOTE) { dev = 0x14; ch = 0x10; }   /* FILE_DEVICE_NETWORK_FILE_SYSTEM, FILE_REMOTE_DEVICE */
                else if (dt == DRIVE_CDROM) { dev = 2; ch = 1; }      /* FILE_DEVICE_CD_ROM, FILE_REMOVABLE_MEDIA */
                else if (dt == DRIVE_REMOVABLE) ch = 1;
            }
        } else if (t == FILE_TYPE_PIPE) dev = 0x11;                  /* FILE_DEVICE_NAMED_PIPE */
        else if (t == FILE_TYPE_CHAR) dev = GetConsoleMode(h, &mode) ? 0x50 : 0x22;   /* FILE_DEVICE_CONSOLE */
        else if (GetLastError() == ERROR_INVALID_HANDLE) return done61(io, NULL, ST_HANDLE, 0);
        ((DWORD *)o)[0] = dev; ((DWORD *)o)[1] = ch;
        return done61(io, NULL, ST_OK, 8);
    }
    case 5: {                                   /* FileFsAttributeInformation */
        char fs[32]; WCHAR wf[32]; DWORD maxc = 0, fl = 0; int n; ULONG need;
        if (len < 16) return done61(io, NULL, ST_LENGTH, 0);
        if (!root61(h, root, NULL)) return done61(io, NULL, ST_NOT_SUPPORTED, 0);
        if (!GetVolumeInformationA(root, NULL, 0, NULL, &maxc, &fl, fs, sizeof fs)) return done61(io, NULL, st_of61(GetLastError()), 0);
        n = a2w61(fs, wf, 32);
        ((DWORD *)o)[0] = fl; ((DWORD *)o)[1] = maxc; ((DWORD *)o)[2] = (DWORD)n * 2;
        need = 12 + (ULONG)n * 2;
        if (need > len) { memcpy(o + 12, wf, ((len - 12) / 2) * 2); return done61(io, NULL, ST_BUF_OVERFLOW, len); }
        memcpy(o + 12, wf, (size_t)n * 2);
        return done61(io, NULL, ST_OK, need);
    }
    }
    return done61(io, NULL, ST_INVALID_CLASS, 0);
}

/* ---- NtQueryDirectoryFile -------------------------------------------------------
 * One enumeration per directory handle: the FindFirstFile handle, and the
 * entry found but not yet returned (it did not fit). */
#define DQ_TAB 16
typedef struct { HANDLE dir, find; int have, done; WIN32_FIND_DATAA fd; } DQ61;
static DQ61 g_dq[DQ_TAB];
static LONG volatile g_dqlock;
static void lock61(void) { while (InterlockedExchange((LONG *)&g_dqlock, 1)) Sleep(0); }
static void unlock61(void) { InterlockedExchange((LONG *)&g_dqlock, 0); }
static void dq_free61(DQ61 *q) { if (q->find && q->find != INVALID_HANDLE_VALUE) FindClose(q->find); memset(q, 0, sizeof *q); }
void rexsh_dq_closed(HANDLE h)
{
    int i;
    lock61();
    for (i = 0; i < DQ_TAB; i++) if (g_dq[i].dir == h) dq_free61(&g_dq[i]);
    unlock61();
}
static ULONG fixed61(int cls)
{
    switch (cls) {
    case 1:  return 64;     /* FILE_DIRECTORY_INFORMATION      */
    case 2:  return 68;     /* FILE_FULL_DIR_INFORMATION       */
    case 3:  return 94;     /* FILE_BOTH_DIR_INFORMATION       */
    case 12: return 12;     /* FILE_NAMES_INFORMATION          */
    case 37: return 104;    /* FILE_ID_BOTH_DIR_INFORMATION    */
    case 38: return 80;     /* FILE_ID_FULL_DIR_INFORMATION    */
    }
    return 0;
}
/* one entry at o (room bytes); returns its size, 0 when it does not fit */
static ULONG put61(BYTE *o, ULONG room, int cls, const WIN32_FIND_DATAA *fd, ULONG idx, int partial_ok, int *cut)
{
    WCHAR wn[MAX_PATH], ws[14]; int n = a2w61(fd->cFileName, wn, MAX_PATH), ns = 0;
    ULONG fx = fixed61(cls), need = fx + (ULONG)n * 2, nameoff = fx;
    *cut = 0;
    if (need > room) {
        if (!partial_ok || room < fx) return 0;
        *cut = 1;
    }
    memset(o, 0, fx);
    if (cls == 12) {
        ((DWORD *)o)[1] = idx; ((DWORD *)o)[2] = (DWORD)n * 2;
    } else {
        ULONGLONG sz = ((ULONGLONG)fd->nFileSizeHigh << 32) | fd->nFileSizeLow;
        ((DWORD *)o)[1] = idx;
        put_li61(o + 8,  ((ULONGLONG)fd->ftCreationTime.dwHighDateTime << 32) | fd->ftCreationTime.dwLowDateTime);
        put_li61(o + 16, ((ULONGLONG)fd->ftLastAccessTime.dwHighDateTime << 32) | fd->ftLastAccessTime.dwLowDateTime);
        put_li61(o + 24, ((ULONGLONG)fd->ftLastWriteTime.dwHighDateTime << 32) | fd->ftLastWriteTime.dwLowDateTime);
        put_li61(o + 32, ((ULONGLONG)fd->ftLastWriteTime.dwHighDateTime << 32) | fd->ftLastWriteTime.dwLowDateTime);
        put_li61(o + 40, sz);
        put_li61(o + 48, (sz + 4095) & ~(ULONGLONG)4095);
        *(DWORD *)(o + 56) = fd->dwFileAttributes;
        *(DWORD *)(o + 60) = (DWORD)n * 2;
        /* EaSize at 64 (0); short name for the "both" forms */
        if (cls == 3 || cls == 37) {
            if (fd->cAlternateFileName[0]) ns = a2w61(fd->cAlternateFileName, ws, 14);
            o[68] = (BYTE)(ns * 2);
            memcpy(o + 70, ws, (size_t)ns * 2);
        }
        /* FileId (37: at 96, 38: at 72) stays 0: FAT has no file IDs */
    }
    if (*cut) {
        ULONG fit = (room - fx) / 2;
        memcpy(o + nameoff, wn, fit * 2);
        return room;
    }
    memcpy(o + nameoff, wn, (size_t)n * 2);
    return (need + 7) & ~7UL;
}
/* Windows NT: long names on NT 3.1's FAT, the folder classes of later systems (shimapi220.c) */
LONG rexsh_nt_querydir(void *q, HANDLE h, HANDLE ev, PVOID apc, PVOID ctx, IOSB61 *io, PVOID buf, ULONG len, int cls, BOOLEAN single, USTR61 *mask, BOOLEAN restart);
REXAPI LONG WINAPI rex_NtQueryDirectoryFile(HANDLE h, HANDLE ev, PVOID apc, PVOID apcctx, IOSB61 *io,
                                            PVOID buf, ULONG len, int cls, BOOLEAN single, USTR61 *mask, BOOLEAN restart)
{
    typedef LONG (WINAPI *P)(HANDLE, HANDLE, PVOID, PVOID, IOSB61 *, PVOID, ULONG, int, BOOLEAN, USTR61 *, BOOLEAN);
    P real = (P)host61("NtQueryDirectoryFile");
    char dir[MAX_PATH * 2], pat[MAX_PATH * 2 + 8]; DQ61 *q = NULL; int i, k, first = 0; ULONG used = 0, last = 0, idx = 0;
    BYTE *o = (BYTE *)buf; LONG st = ST_OK;
    if (real) return rexsh_nt_querydir((void *)real, h, ev, apc, apcctx, io, buf, len, cls, single, mask, restart);
    (void)apc; (void)apcctx;
    if (!buf) return done61(io, NULL, ST_ACCESS_VIOL, 0);
    if (!fixed61(cls)) return done61(io, NULL, ST_INVALID_CLASS, 0);
    if (len < fixed61(cls)) return done61(io, NULL, ST_LENGTH, 0);
    if (!rexsh_d9_path(h, dir, sizeof dir))          /* a file: what NT answers for one */
        return done61(io, NULL, GetFileType(h) == FILE_TYPE_UNKNOWN && GetLastError() == ERROR_INVALID_HANDLE ? ST_HANDLE : ST_INVALID_PARAM, 0);
    lock61();
    for (i = 0; i < DQ_TAB && !q; i++) if (g_dq[i].dir == h) q = &g_dq[i];
    if (q && restart) dq_free61(q), q = NULL;
    if (!q) {
        for (i = 0; i < DQ_TAB && !q; i++) if (!g_dq[i].dir) q = &g_dq[i];
        if (!q) { unlock61(); return done61(io, NULL, (LONG)0xC000009AUL, 0); }   /* STATUS_INSUFFICIENT_RESOURCES */
        k = lstrlenA(dir);
        memcpy(pat, dir, (size_t)k + 1);
        if (k && pat[k - 1] != '\\') pat[k++] = '\\';
        if (mask && mask->Buffer && mask->Length) {
            int m = WideCharToMultiByte(CP_ACP, 0, mask->Buffer, mask->Length / 2, pat + k, (int)(sizeof pat) - k - 1, NULL, NULL);
            if (m <= 0) { unlock61(); return done61(io, NULL, ST_INVALID_PARAM, 0); }
            pat[k + m] = 0;
        } else { pat[k] = '*'; pat[k + 1] = 0; }
        q->dir = h;
        q->find = FindFirstFileA(pat, &q->fd);
        if (q->find == INVALID_HANDLE_VALUE) { DWORD e = GetLastError(); dq_free61(q); unlock61();
            return done61(io, NULL, (e == ERROR_FILE_NOT_FOUND || e == ERROR_NO_MORE_FILES) ? ST_NO_SUCH_FILE : st_of61(e), 0); }
        q->have = 1; first = 1;
    }
    for (;;) {
        ULONG n; int cut;
        if (!q->have) {
            if (q->done || !FindNextFileA(q->find, &q->fd)) { q->done = 1; break; }
            q->have = 1;
        }
        if (used) used = (used + 7) & ~7UL;
        n = put61(o + used, len - used, cls, &q->fd, idx, used == 0, &cut);
        if (!n) break;                                    /* stays for the next call */
        if (used) *(DWORD *)(o + last) = used - last;     /* NextEntryOffset of the previous one */
        last = used; used += n; idx++;
        if (cut) { st = ST_BUF_OVERFLOW; q->have = 0; break; }
        q->have = 0;
        if (single) break;
        if (used >= len) break;
    }
    if (!idx) {
        st = q->done ? (first ? ST_NO_SUCH_FILE : ST_NO_MORE_FILES) : ST_BUF_TOO_SMALL;
        unlock61();
        return done61(io, NULL, st, 0);
    }
    *(DWORD *)(o + last) = 0;
    if (used > len) used = len;
    unlock61();
    return done61(io, ev, st, st == ST_OK ? used : len);
}

/* asked by RexWantsOverride (shimapi17.c) */
int rexsh_stubw9x_override(const char *name)
{
    if (!(GetVersion() & 0x80000000UL)) return 0;
    return !rexl_ncmp(name, "CommandLineToArgvW");
}
