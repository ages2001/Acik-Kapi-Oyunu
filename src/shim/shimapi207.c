/*
 * shimapi207.c - RetroExtender shim, batch 207: files by handle - every class of
 * information, opening again, by number, streams, hard links
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   kernel32  GetFileInformationByHandleEx  classes 0, 1, 2, 7 - 11, 13 - 20, 23, 24
 *             SetFileInformationByHandle    classes 0, 3 - 6, 12, 21, 22
 *             CreateFile2 ReOpenFile OpenFileById
 *             FindFirstStreamW FindNextStreamW
 *             FindFirstFileNameW FindNextFileNameW
 *             CreateHardLinkA CreateHardLinkW
 *
 * GetFileInformationByHandleEx (Windows Vista) hands most classes to the kernel,
 * and each kernel knows the classes of its time.  What an older one lacks is put
 * together from what it has:
 *   - a folder read by its handle: Windows 2000's class with file numbers is
 *     not in Windows NT 3.1 - 4.0; the folder's path is taken and listed with
 *     FindFirstFile (that also gives the long names REX keeps for FAT drives
 *     on NT 3.1, and works on Windows 95 / 98 where a folder has a handle only
 *     through REX);
 *   - attributes with a reparse tag (no such thing before 2000: tag 0), the
 *     volume's number with the file's, sectors, compression (none).
 * A class of a later Windows that changes how a file is deleted or renamed
 * (21, 22: "POSIX semantics") fails with ERROR_INVALID_PARAMETER, as Windows 8
 * does; Rust, Go and libuv then take the plain class.
 *
 * Windows NT has had hard links on NTFS from the start (its POSIX subsystem uses
 * them); only the Win32 function came with Windows 2000.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif

typedef struct { USHORT n, max; WCHAR *s; } US207;
typedef struct { ULONG len; HANDLE root; US207 *name; ULONG attr; PVOID sd, sqos; } OA207;
typedef struct { LONG Status; ULONG_PTR Information; } IOSB207;

ULONG WINAPI rex_RtlNtStatusToDosError(LONG st);
LONG WINAPI rex_NtQueryInformationFile(HANDLE h, void *io, PVOID buf, ULONG len, int cls);   /* shimapi31.c: Windows 9x */
LONG WINAPI rex_NtSetInformationFile(HANDLE h, void *io, PVOID buf, ULONG len, int cls);
DWORD WINAPI rex_GetFinalPathNameByHandleW(HANDLE h, LPWSTR buf, DWORD cch, DWORD flags);    /* shimapi32.c */
BOOL WINAPI rex_GetFileInformationByHandle(HANDLE h, LPBY_HANDLE_FILE_INFORMATION fi);
HANDLE WINAPI rex_CreateFileW(LPCWSTR f, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl, HANDLE tmpl);   /* shimapi26.c */
HANDLE WINAPI rex_CreateFileA(LPCSTR f, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl, HANDLE tmpl);
HANDLE WINAPI rex_FindFirstFileW(LPCWSTR f, LPWIN32_FIND_DATAW fd);
HANDLE WINAPI rex_FindFirstFileA(LPCSTR f, LPWIN32_FIND_DATAA fd);
BOOL WINAPI rex_FindNextFileW(HANDLE h, LPWIN32_FIND_DATAW fd);
BOOL WINAPI rex_FindNextFileA(HANDLE h, LPWIN32_FIND_DATAA fd);
BOOL WINAPI rex_FindClose(HANDLE h);
const WCHAR *rexsh_lfn(const WCHAR *in, WCHAR *out, int cap, int create);                    /* shimapi90.c: long names on FAT, NT 3.1 */
const WCHAR *rexsh_lfn_long(const WCHAR *in, WCHAR *out, int cap);
void rexsh_lfn_gone(const WCHAR *p, int check);
int rexsh_lfn_active(void);
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
LONG WINAPI rex_NtCreateFile(HANDLE *h, DWORD acc, const void *oa, void *io, PLARGE_INTEGER alloc, ULONG attr, ULONG share, ULONG disp, ULONG op, PVOID ea, ULONG eal);

static int nine207(void) { return (GetVersion() & 0x80000000UL) != 0; }
int rexsh_ntname(HANDLE h, WCHAR *out, int cch);                                     /* shimapi32.c */
LONG WINAPI rex_NtQueryDirectoryFile(HANDLE h, HANDLE ev, PVOID apc, PVOID ctx, IOSB207 *io, PVOID buf, ULONG len, int cls, BOOLEAN single, PVOID mask, BOOLEAN restart);      /* shimapi61.c */
static int nt5207(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) >= 5; }
static BOOL no207(DWORD e) { SetLastError(e); return FALSE; }
static BOOL st207(LONG st) { if (st >= 0) return TRUE; SetLastError(rex_RtlNtStatusToDosError(st)); return FALSE; }
typedef LONG (WINAPI *PQI)(HANDLE, void *, PVOID, ULONG, int);
static LONG query207(HANDLE h, PVOID b, ULONG n, int cls)
{
    IOSB207 io; PQI q = nine207() ? NULL : (PQI)rexl_proc("NTDLL.DLL", "NtQueryInformationFile");
    return q ? q(h, &io, b, n, cls) : rex_NtQueryInformationFile(h, &io, b, n, cls);
}
static LONG set207(HANDLE h, PVOID b, ULONG n, int cls)
{
    IOSB207 io; PQI q = nine207() ? NULL : (PQI)rexl_proc("NTDLL.DLL", "NtSetInformationFile");
    return q ? q(h, &io, b, n, cls) : rex_NtSetInformationFile(h, &io, b, n, cls);
}
/* the file's path "C:\dir\file" (long names); 0: it has none */
static int path207(HANDLE h, WCHAR *w, int cap)
{
    DWORD n = rex_GetFinalPathNameByHandleW(h, w, (DWORD)cap, 0); WCHAR l[MAX_PATH * 2]; const WCHAR *r; int k;
    if (!n || n >= (DWORD)cap) return 0;
    k = n > 4 && w[0] == '\\' && w[1] == '\\' && w[2] == '?' ? 4 : 0;
    if (k && (w[4] | 32) == 'u' && (w[5] | 32) == 'n' && (w[6] | 32) == 'c' && w[7] == '\\') { k = 6; w[6] = '\\'; }     /* \\?\UNC\server -> \\server */
    memmove(w, w + k, (n - (DWORD)k + 1) * sizeof(WCHAR)); n -= (DWORD)k;
    if (rexsh_lfn_active() && (r = rexsh_lfn_long(w, l, MAX_PATH * 2)) != w && lstrlenW(r) < cap) { lstrcpyW(w, r); n = (DWORD)lstrlenW(w); }
    return (int)n;
}

/* ---- a folder read by its handle --------------------------------------------------------- */
typedef struct { HANDLE dir, find; WIN32_FIND_DATAW fd; int have; DWORD used, clu; WCHAR path[MAX_PATH * 2]; } SCAN207;
static SCAN207 *g_sc207[16]; static CRITICAL_SECTION g_cs207; static LONG g_csi207; static DWORD g_use207;
static void fdw207(const WIN32_FIND_DATAA *a, WIN32_FIND_DATAW *w)
{
    memcpy(w, a, (size_t)((const BYTE *)a->cFileName - (const BYTE *)a));            /* (the same up to the names) */
    MultiByteToWideChar(CP_ACP, 0, a->cFileName, -1, w->cFileName, MAX_PATH);
    MultiByteToWideChar(CP_ACP, 0, a->cAlternateFileName, -1, w->cAlternateFileName, 14);
}
static HANDLE first207(const WCHAR *p, WIN32_FIND_DATAW *fd)
{
    char a[MAX_PATH * 2]; WIN32_FIND_DATAA fa; HANDLE h;
    if (!nine207()) return rex_FindFirstFileW(p, fd);
    if (!WideCharToMultiByte(CP_ACP, 0, p, -1, a, sizeof a, NULL, NULL)) return INVALID_HANDLE_VALUE;
    h = rex_FindFirstFileA(a, &fa);
    if (h != INVALID_HANDLE_VALUE) fdw207(&fa, fd);
    return h;
}
static BOOL next207(HANDLE h, WIN32_FIND_DATAW *fd)
{
    WIN32_FIND_DATAA fa;
    if (!nine207()) return rex_FindNextFileW(h, fd);
    if (!rex_FindNextFileA(h, &fa)) return FALSE;
    fdw207(&fa, fd);
    return TRUE;
}
/* head: where the name stands; id: FILE_ID_BOTH_DIR_INFO 104, FILE_FULL_DIR_INFO 68, FILE_ID_EXTD_DIR_INFO 88 */
static BOOL dir207(HANDLE h, BYTE *b, DWORD size, int head, int restart)
{
    SCAN207 *s = NULL; WCHAR p[MAX_PATH * 2]; int i, old = 0, n; DWORD at = 0, last = 0, wrote = 0, e = 0; BY_HANDLE_FILE_INFORMATION fi;
    if (size < (DWORD)head + 4) return no207(ERROR_BAD_LENGTH);
    if (!rex_GetFileInformationByHandle(h, &fi)) return FALSE;
    if (!(fi.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) return no207(ERROR_INVALID_PARAMETER);
    n = path207(h, p, MAX_PATH * 2 - 4); if (!n) return FALSE;
    rexl_cs_once(&g_csi207, &g_cs207);
    EnterCriticalSection(&g_cs207);
    for (i = 0; i < 16; i++) {
        if (g_sc207[i] && g_sc207[i]->dir == h) { s = g_sc207[i]; break; }
        if (!g_sc207[i] || (g_sc207[old] && g_sc207[i]->used < g_sc207[old]->used)) old = i;
    }
    if (!s) {
        if (!g_sc207[old]) g_sc207[old] = (SCAN207 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(SCAN207));
        s = g_sc207[old];
        if (!s) { LeaveCriticalSection(&g_cs207); return no207(ERROR_NOT_ENOUGH_MEMORY); }
        restart = 1;
    } else if (lstrcmpiW(s->path, p)) restart = 1;                                   /* (the handle's number belonged to another folder) */
    s->used = ++g_use207;
    if (restart) {
        DWORD spc = 0, bps = 0, x, y; char r[8]; int k = lstrlenW(p);
        if (s->find && s->find != INVALID_HANDLE_VALUE) rex_FindClose(s->find);
        s->dir = h; lstrcpyW(s->path, p); s->have = 0;
        r[0] = (char)p[0]; r[1] = ':'; r[2] = '\\'; r[3] = 0;
        s->clu = p[1] == ':' && GetDiskFreeSpaceA(r, &spc, &bps, &x, &y) && spc && bps ? spc * bps : 4096;
        if (k && p[k - 1] != '\\') p[k++] = '\\';
        p[k] = '*'; p[k + 1] = 0;
        s->find = first207(p, &s->fd);
        s->have = s->find != INVALID_HANDLE_VALUE;
        if (!s->have) { e = GetLastError(); if (e == ERROR_FILE_NOT_FOUND) e = ERROR_NO_MORE_FILES; }     /* (an empty drive) */
    } else if (!s->find || s->find == INVALID_HANDLE_VALUE) e = ERROR_NO_MORE_FILES;
    while (!e) {
        WIN32_FIND_DATAW *f = &s->fd; DWORD nl, need; BYTE *o; ULONGLONG sz;
        if (!s->have) {
            if (!next207(s->find, f)) { e = GetLastError(); rex_FindClose(s->find); s->find = NULL; break; }
            s->have = 1;
        }
        nl = (DWORD)lstrlenW(f->cFileName) * 2; need = (DWORD)head + nl;
        if (at + need > size) { if (!wrote) e = ERROR_MORE_DATA; break; }            /* (kept for the next call) */
        o = b + at; memset(o, 0, (size_t)head);
        if (wrote) *(DWORD *)(b + last) = at - last;
        memcpy(o + 8, &f->ftCreationTime, 8); memcpy(o + 16, &f->ftLastAccessTime, 8);
        memcpy(o + 24, &f->ftLastWriteTime, 8); memcpy(o + 32, &f->ftLastWriteTime, 8);
        *(DWORD *)(o + 40) = f->nFileSizeLow; *(DWORD *)(o + 44) = f->nFileSizeHigh;
        sz = ((ULONGLONG)f->nFileSizeHigh << 32 | f->nFileSizeLow) + s->clu - 1; sz -= sz % s->clu;
        memcpy(o + 48, &sz, 8);
        *(DWORD *)(o + 56) = f->dwFileAttributes; *(DWORD *)(o + 60) = nl;
        if (head == 104) {
            int k = lstrlenW(f->cAlternateFileName); if (k > 12) k = 12;
            o[68] = (BYTE)(k * 2); memcpy(o + 70, f->cAlternateFileName, (size_t)k * 2);
        }                                                                            /* (the file's number: 0, "not supported") */
        memcpy(o + head, f->cFileName, nl);
        last = at; at = (at + need + 7) & ~7UL; wrote++; s->have = 0;
        if (at + (DWORD)head + 4 > size) break;
    }
    LeaveCriticalSection(&g_cs207);
    return wrote ? TRUE : no207(e ? e : ERROR_NO_MORE_FILES);
}

/* ---- GetFileInformationByHandleEx ------------------------------------------------------------ */
static BOOL name207(HANDLE h, BYTE *b, DWORD size)
{   /* the path on its volume, "\dir\file"; not all of it fits: ERROR_MORE_DATA with the length */
    WCHAR w[MAX_PATH * 2]; int n = path207(h, w, MAX_PATH * 2), k; DWORD c;
    if (!n) return FALSE;
    k = w[1] == ':' ? 2 : w[0] == '\\' && w[1] == '\\' ? 1 : 0;
    c = (DWORD)(n - k) * 2; *(DWORD *)b = c;
    memcpy(b + 4, w + k, c <= size - 4 ? c : (size - 4) & ~1UL);
    return c <= size - 4 ? TRUE : no207(ERROR_MORE_DATA);
}
typedef BOOL (WINAPI *PGI)(HANDLE, int, LPVOID, DWORD);
REXAPI BOOL WINAPI rex_GetFileInformationByHandleEx(HANDLE h, int cls, LPVOID buf, DWORD size)
{
    static const BYTE LEAST[25] = { 40, 24, 6, 0, 0, 0, 0, 26, 16, 8, 106, 106, 0, 116, 70, 70, 28, 4, 24, 90, 90, 0, 0, 4, 6 };
    PGI f = (PGI)rexl_proc("KERNEL32.DLL", "GetFileInformationByHandleEx"); BYTE *b = (BYTE *)buf; LONG st; BY_HANDLE_FILE_INFORMATION fi; LARGE_INTEGER x[5];
    if (f) return f(h, cls, buf, size);
    if (cls < 0 || cls > 24 || !LEAST[cls]) return no207(ERROR_INVALID_PARAMETER);
    if (size < LEAST[cls]) return no207(ERROR_BAD_LENGTH);
    if (!b) return no207(ERROR_NOACCESS);
    switch (cls) {
    case 0: return st207(query207(h, b, size, 4));                                   /* FileBasicInfo */
    case 1: return st207(query207(h, b, size, 5));                                   /* FileStandardInfo */
    case 2:                                                                          /* FileNameInfo */
        /* (what is no file on a disk has no path to look for: Chrome's crash handler asks for the name of a pipe) */
        if (!nine207() && (!rexsh_lfn_active() || GetFileType(h) != FILE_TYPE_DISK)) {
            st = query207(h, b, size, 9);
            if (st != (LONG)0xC0000003UL && st != (LONG)0xC000000DUL) return st207(st);
        }
        /* fall through */
    case 24: return name207(h, b, size);                                             /* FileNormalizedNameInfo */
    case 7: return st207(query207(h, b, size, 22));                                  /* FileStreamInfo: file systems without streams say so */
    case 8:                                                                          /* FileCompressionInfo */
        st = nine207() ? -1 : query207(h, b, size, 28);
        if (st >= 0) return TRUE;
        if (!st207(query207(h, x, 24, 5))) return FALSE;                             /* not compressed: as long as it is */
        memset(b, 0, 16); memcpy(b, &x[1], 8);
        return TRUE;
    case 9:                                                                          /* FileAttributeTagInfo */
        st = query207(h, b, size, 35);
        if (st >= 0) return TRUE;
        if (!st207(query207(h, x, 40, 4))) return FALSE;
        ((DWORD *)b)[0] = *(DWORD *)&x[4]; ((DWORD *)b)[1] = 0;
        return TRUE;
    case 10: case 11: case 14: case 15: case 19: case 20: {                          /* FileIdBothDirectory(Restart)Info, FileFullDirectory(Restart)Info, FileIdExtdDirectory(Restart)Info */
        int again = cls == 11 || cls == 15 || cls == 20; IOSB207 io;
        if (nine207()) return dir207(h, b, size, cls < 12 ? 104 : cls < 16 ? 68 : 88, again);
        /* Windows NT: the open folder itself keeps the place (REXSHIM's form has long names and the classes of later systems, shimapi220.c) */
        st = rex_NtQueryDirectoryFile(h, NULL, NULL, NULL, &io, b, size, cls < 12 ? 37 : cls < 16 ? 2 : 60, FALSE, NULL, (BOOLEAN)again);
        if (st == 0x103) { WaitForSingleObject(h, INFINITE); st = io.Status; }
        return st207(st == (LONG)0xC000000FUL ? (LONG)0x80000006UL : st);            /* STATUS_NO_SUCH_FILE: an empty drive */
    }
    case 13: return no207(ERROR_INVALID_PARAMETER);                                  /* FileRemoteProtocolInfo: not on a server (and what Windows says of local files) */
    case 16: {                                                                       /* FileStorageInfo: the volume's sectors; how they lie on the disk is not known */
        WCHAR w[MAX_PATH * 2]; char r[4]; DWORD spc, bps, a, c, *o = (DWORD *)b;
        if (!path207(h, w, MAX_PATH * 2)) return FALSE;
        r[0] = (char)w[0]; r[1] = ':'; r[2] = '\\'; r[3] = 0;
        if (w[1] != ':' || !GetDiskFreeSpaceA(r, &spc, &bps, &a, &c)) return no207(ERROR_INVALID_PARAMETER);
        o[0] = o[1] = o[2] = o[3] = bps; o[4] = 0; o[5] = o[6] = 0xFFFFFFFFUL;       /* STORAGE_INFO_OFFSET_UNKNOWN */
        return TRUE;
    }
    case 17:                                                                         /* FileAlignmentInfo */
        if (nine207()) { *(DWORD *)b = 0; return rex_GetFileInformationByHandle(h, &fi); }
        return st207(query207(h, b, size, 17));
    case 18:                                                                         /* FileIdInfo: the volume's number (64 bits), the file's (128) */
        if (!rex_GetFileInformationByHandle(h, &fi)) return FALSE;
        memset(b, 0, 24);
        *(DWORD *)b = fi.dwVolumeSerialNumber; *(DWORD *)(b + 8) = fi.nFileIndexLow; *(DWORD *)(b + 12) = fi.nFileIndexHigh;
        return TRUE;
    }
    return no207(ERROR_INVALID_PARAMETER);
}

/* ---- SetFileInformationByHandle ----------------------------------------------------------------- */
typedef BOOLEAN (WINAPI *PD2N)(LPCWSTR, US207 *, PWSTR *, PVOID);
/* a rename or a link, class c: the name as a native one (and as an 8.3 one on NT 3.1's FAT) */
static LONG moved207(HANDLE h, BOOL over, HANDLE root, const WCHAR *name, int c)
{
    PD2N d2n = (PD2N)rexl_proc("NTDLL.DLL", "RtlDosPathNameToNtPathName_U"); US207 nt; BYTE *ri; LONG st; DWORD nl; const DWORD off = 2 * sizeof(HANDLE);
    WCHAR full[MAX_PATH * 2], s[MAX_PATH * 2], was[MAX_PATH * 2]; LPWSTR part; const WCHAR *use = name; int lfn = rexsh_lfn_active() && !root, nw = 0;
    memset(&nt, 0, sizeof nt);
    if (!root && name[0] != ':') {
        if (lfn && GetFullPathNameW(name, MAX_PATH, full, &part)) {
            nw = path207(h, was, MAX_PATH * 2);
            use = rexsh_lfn(full, s, MAX_PATH * 2, 1);
        }
        if (!d2n) return (LONG)0xC0000002UL;
        if (!d2n(use, &nt, NULL, NULL)) return (LONG)0xC0000033UL;                   /* STATUS_OBJECT_NAME_INVALID */
        use = nt.s; nl = nt.n;
    } else nl = (DWORD)lstrlenW(name) * 2;
    ri = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, off + 4 + nl + 8);
    if (ri) {
        ri[0] = (BYTE)(over != 0); *(HANDLE *)(ri + sizeof(HANDLE)) = root; *(DWORD *)(ri + off) = nl; memcpy(ri + off + 4, use, nl);
        st = set207(h, ri, off + 4 + nl, c);
        HeapFree(GetProcessHeap(), 0, ri);
        if (st >= 0 && nw && c == 10) rexsh_lfn_gone(was, 1);
        if (st < 0 && nw) rexsh_lfn_gone(full, 1);
    } else st = (LONG)0xC0000017UL;
    if (nt.s) HeapFree(GetProcessHeap(), 0, nt.s);
    return st;
}
/* A file marked for deletion (FileDispositionInfo).  Windows NT 3.1 refuses
 * everything with its handle from then on, STATUS_DELETE_PENDING, taking the mark
 * away as well (measured, src/test/delwrite.c); later systems go on with it until
 * it is closed.  A file writer that marks first, so that nothing is left behind
 * when it is interrupted, and takes the mark away at the end (Chrome's set-up)
 * wrote nothing there.  On Windows NT 3.x the mark is kept here and given to the
 * system when the handle is closed, or the process ends (shimapi26.c, 370). */
#define DEL207 64
static HANDLE g_del207[DEL207]; static LONG g_ndel207;
static int mark207(HANDLE h, int on, LONG *st)
{
    BY_HANDLE_FILE_INFORMATION fi; DWORD acc = 0; int i; IOSB207 io; typedef LONG (NTAPI *Q)(HANDLE, void *, void *, ULONG, int); Q q; DWORD v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3) return 0;
    for (i = 0; i < DEL207; i++) if (h && g_del207[i] == h) { if (!on) { g_del207[i] = NULL; InterlockedDecrement(&g_ndel207); } *st = 0; return 1; }
    if (!on || GetFileType(h) != FILE_TYPE_DISK || !(GetFileInformationByHandle)(h, &fi) || (fi.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) return 0;
    if (fi.dwFileAttributes & FILE_ATTRIBUTE_READONLY) { *st = (LONG)0xC0000121UL; return 1; }                   /* STATUS_CANNOT_DELETE */
    q = (Q)rexl_proc("NTDLL.DLL", "NtQueryInformationFile");
    if (q && q(h, &io, &acc, 4, 8) >= 0 && !(acc & DELETE)) { *st = (LONG)0xC0000022UL; return 1; }
    for (i = 0; i < DEL207; i++) if (!g_del207[i] && !InterlockedExchange((LONG *)&g_del207[i], (LONG)(LONG_PTR)h)) { InterlockedIncrement(&g_ndel207); *st = 0; return 1; }
    return 0;
}
/* returns the file's path (HeapFree), for what goes with it once the handle is closed; NULL: no mark, or no path */
WCHAR *rexsh_delmark_close(HANDLE h)
{
    int i; BYTE yes = 1; DWORD e; WCHAR *w = NULL;
    if (g_ndel207 <= 0 || !h) return NULL;
    for (i = 0; i < DEL207; i++) if (g_del207[i] == h) {
        g_del207[i] = NULL; InterlockedDecrement(&g_ndel207); e = GetLastError();
        w = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, MAX_PATH * 2 * sizeof(WCHAR));
        if (w && !path207(h, w, MAX_PATH * 2)) { HeapFree(GetProcessHeap(), 0, w); w = NULL; }
        if (set207(h, &yes, 1, 13) < 0 && w) { HeapFree(GetProcessHeap(), 0, w); w = NULL; }
        SetLastError(e); return w;
    }
    return NULL;
}
void rexsh_delmark_all(void) { int i; if (g_ndel207 > 0) for (i = 0; i < DEL207; i++) if (g_del207[i]) rexsh_delmark_close(g_del207[i]); }
/* A folder removed by its handle: what is left in it may be RetroExtender's alone (Chrome's installers remove the folder they
 * unpacked into this way), as with RemoveDirectory (shimapi26.c, rmdir26) */
int rexsh_lfn_emptied(const WCHAR *p); int rexsh_orig_emptied(const WCHAR *dir);      /* shimapi90.c, shimapi167.c */
static LONG rmdir207(HANDLE h, BYTE d, LONG st)
{
    WCHAR w[MAX_PATH * 2];
    if (!d || st != (LONG)0xC0000101UL /* STATUS_DIRECTORY_NOT_EMPTY */ || (GetVersion() & 0x80000000UL) || !path207(h, w, MAX_PATH * 2)) return st;
    if (rexsh_lfn_active() && rexsh_lfn_emptied(w)) st = set207(h, &d, 1, 13);
    if (st == (LONG)0xC0000101UL && rexsh_orig_emptied(w)) st = set207(h, &d, 1, 13);
    return st;
}
REXAPI BOOL WINAPI rex_SetFileInformationByHandle(HANDLE h, int cls, LPVOID buf, DWORD size)
{
    PGI f = (PGI)rexl_proc("KERNEL32.DLL", "SetFileInformationByHandle"); BYTE *b = (BYTE *)buf; int i;
    if (f) return f(h, cls, buf, size);
    if (!b) return no207(ERROR_NOACCESS);
    switch (cls) {
    case 0: {                                                                        /* FileBasicInfo */
        LARGE_INTEGER x[5];
        if (size < 40) return no207(ERROR_BAD_LENGTH);
        memcpy(x, b, 40);
        if (!nt5207()) {
            for (i = 0; i < 4; i++) if (x[i].HighPart < 0) x[i].QuadPart = 0;        /* -1, -2 (leave this time alone from now on): not before 2000 */
            *(DWORD *)&x[4] &= 0xFFFUL & ~0xF00UL & ~0x48UL;                         /* the attributes of the time: 1 2 4 10h 20h 80h */
        }
        return st207(set207(h, x, 40, 4));
    }
    case 3: {                                                                        /* FileRenameInfo */
        const DWORD off = 2 * sizeof(HANDLE); DWORD nl; WCHAR *name; LONG st;
        if (size < off + 6) return no207(ERROR_BAD_LENGTH);
        nl = *(DWORD *)(b + off); if (nl > size - off - 4 || !nl) nl = size - off - 4;
        name = (WCHAR *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, nl + 4); if (!name) return no207(ERROR_NOT_ENOUGH_MEMORY);
        memcpy(name, b + off + 4, nl & ~1UL);
        if (nine207()) {                                                             /* an open file keeps its name there */
            HeapFree(GetProcessHeap(), 0, name);
            return no207(ERROR_NOT_SUPPORTED);
        }
        st = moved207(h, b[0], *(HANDLE *)(b + sizeof(HANDLE)), name, 10);
        HeapFree(GetProcessHeap(), 0, name);
        return st207(st);
    }
    case 4: { BYTE d; if (size < 1) return no207(ERROR_BAD_LENGTH); d = (BYTE)(b[0] != 0); { LONG st; if (mark207(h, d, &st)) return st207(st); } return st207(rmdir207(h, d, set207(h, &d, 1, 13))); }     /* FileDispositionInfo */
    case 5: return size < 8 ? no207(ERROR_BAD_LENGTH) : st207(set207(h, b, 8, 19));  /* FileAllocationInfo */
    case 6: return size < 8 ? no207(ERROR_BAD_LENGTH) : st207(set207(h, b, 8, 20));  /* FileEndOfFileInfo */
    case 12:                                                                         /* FileIoPriorityHintInfo: IoPriorityHintNormal is what every request has */
        if (size < 4) return no207(ERROR_BAD_LENGTH);
        return *(DWORD *)b <= 2 ? TRUE : no207(ERROR_INVALID_PARAMETER);             /* (a hint: before Vista all requests are equal) */
    }
    return no207(ERROR_INVALID_PARAMETER);
}

/* ---- opening files -------------------------------------------------------------------------------- */
typedef struct { DWORD cb, attr, flags, qos; LPSECURITY_ATTRIBUTES sa; HANDLE tmpl; } CF2P207;
REXAPI HANDLE WINAPI rex_CreateFile2(LPCWSTR name, DWORD acc, DWORD share, DWORD disp, const CF2P207 *p)
{
    typedef HANDLE (WINAPI *P)(LPCWSTR, DWORD, DWORD, DWORD, const CF2P207 *); P f = (P)rexl_proc("KERNEL32.DLL", "CreateFile2"); DWORD fl = 0;
    if (f) return f(name, acc, share, disp, p);
    if (p && p->cb < sizeof *p) { SetLastError(ERROR_INVALID_PARAMETER); return INVALID_HANDLE_VALUE; }
    if (p) fl = (p->attr & 0x0000FFFFUL) | (p->flags & 0xFFE00000UL) | (p->qos & 0x001F0000UL);      /* each its own kind only */
    if (nine207() && name) {
        char a[MAX_PATH * 2];
        if (!WideCharToMultiByte(CP_ACP, 0, name, -1, a, sizeof a, NULL, NULL)) return INVALID_HANDLE_VALUE;
        return rex_CreateFileA(a, acc, share, p ? p->sa : NULL, disp, fl, p ? p->tmpl : NULL);
    }
    return rex_CreateFileW(name, acc, share, p ? p->sa : NULL, disp, fl, p ? p->tmpl : NULL);
}
/* CreateFile's flags and rights as the kernel takes them */
static DWORD acc207(DWORD a, DWORD fl) { return a | SYNCHRONIZE | FILE_READ_ATTRIBUTES | (fl & FILE_FLAG_DELETE_ON_CLOSE ? DELETE : 0); }
static ULONG opt207(DWORD fl)
{
    return (fl & FILE_FLAG_BACKUP_SEMANTICS ? 0x4000UL : 0x40UL) | (fl & FILE_FLAG_WRITE_THROUGH ? 2 : 0) | (fl & FILE_FLAG_NO_BUFFERING ? 8 : 0) |
           (fl & FILE_FLAG_RANDOM_ACCESS ? 0x800 : 0) | (fl & FILE_FLAG_SEQUENTIAL_SCAN ? 4 : 0) | (fl & FILE_FLAG_DELETE_ON_CLOSE ? 0x1000 : 0) |
           (fl & FILE_FLAG_OVERLAPPED ? 0 : 0x20UL) | (fl & 0x00200000UL ? 0x200000UL : 0);        /* FILE_FLAG_OPEN_REPARSE_POINT */
}
static LONG open207(HANDLE *out, HANDLE root, US207 *u, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD fl, ULONG more)
{
    OA207 oa; IOSB207 io;
    memset(&oa, 0, sizeof oa); oa.len = sizeof oa; oa.root = root; oa.name = u; oa.attr = 0x40 | (sa && sa->bInheritHandle ? 2 : 0); oa.sd = sa ? sa->lpSecurityDescriptor : NULL;
    return rex_NtCreateFile(out, acc207(acc, fl), &oa, &io, NULL, 0, share, 1 /* FILE_OPEN */, opt207(fl) | more, NULL, 0);
}
/* The same file once more, with other rights: opened relative to the handle with
 * an empty name (NTFS), else by its path - and only if that is still this file. */
REXAPI HANDLE WINAPI rex_ReOpenFile(HANDLE h, DWORD acc, DWORD share, DWORD fl)
{
    typedef HANDLE (WINAPI *P)(HANDLE, DWORD, DWORD, DWORD); P f = (P)rexl_proc("KERNEL32.DLL", "ReOpenFile");
    HANDLE n = INVALID_HANDLE_VALUE; WCHAR w[MAX_PATH * 2]; char a[MAX_PATH * 2]; BY_HANDLE_FILE_INFORMATION x, y; LONG st = -1; US207 u;
    if (f) return f(h, acc, share, fl);
    if (fl & 0xFFFF) { SetLastError(ERROR_INVALID_PARAMETER); return INVALID_HANDLE_VALUE; }        /* flags only, no attributes */
    if (GetFileType(h) == FILE_TYPE_PIPE && !nine207()) {                                         /* a server's pipe: its other end */
        static const WCHAR np[] = L"\\Device\\NamedPipe\\"; int i;
        if (!rexsh_ntname(h, w, MAX_PATH * 2)) return INVALID_HANDLE_VALUE;
        for (i = 0; np[i] && ((w[i] ^ np[i]) & ~0x20) == 0; i++) ;
        if (np[i]) { SetLastError(ERROR_INVALID_PARAMETER); return INVALID_HANDLE_VALUE; }
        lstrcpyW((WCHAR *)a, L"\\\\.\\pipe\\"); if (lstrlenW(w + i) > MAX_PATH - 12) { SetLastError(ERROR_INVALID_NAME); return INVALID_HANDLE_VALUE; }
        lstrcatW((WCHAR *)a, w + i);
        return rex_CreateFileW((WCHAR *)a, acc, share, NULL, OPEN_EXISTING, fl, NULL);
    }
    if (!rex_GetFileInformationByHandle(h, &x)) return INVALID_HANDLE_VALUE;
    if (x.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { SetLastError(ERROR_ACCESS_DENIED); return INVALID_HANDLE_VALUE; }      /* files only */
    if (!nine207()) {
        u.n = u.max = 0; u.s = NULL;
        st = open207(&n, h, &u, acc, share, NULL, fl, 0);
        if (st >= 0) return n;
        if (st == (LONG)0xC0000043UL || st == (LONG)0xC0000022UL) { st207(st); return INVALID_HANDLE_VALUE; }     /* shared otherwise, no rights: that is the answer */
    }
    if (!path207(h, w, MAX_PATH * 2)) { if (!nine207()) st207(st); return INVALID_HANDLE_VALUE; }
    if (nine207()) {
        if (!WideCharToMultiByte(CP_ACP, 0, w, -1, a, sizeof a, NULL, NULL)) return INVALID_HANDLE_VALUE;
        n = rex_CreateFileA(a, acc, share, NULL, OPEN_EXISTING, fl, NULL);
    } else n = rex_CreateFileW(w, acc, share, NULL, OPEN_EXISTING, fl, NULL);
    if (n == INVALID_HANDLE_VALUE) return n;
    if (!rex_GetFileInformationByHandle(n, &y) || x.dwVolumeSerialNumber != y.dwVolumeSerialNumber || CompareFileTime(&x.ftCreationTime, &y.ftCreationTime) ||
        ((x.nFileIndexLow || x.nFileIndexHigh) && (x.nFileIndexLow != y.nFileIndexLow || x.nFileIndexHigh != y.nFileIndexHigh))) {
        CloseHandle(n); SetLastError(ERROR_FILE_NOT_FOUND);
        return INVALID_HANDLE_VALUE;
    }
    return n;
}
REXAPI HANDLE WINAPI rex_OpenFileById(HANDLE vol, const DWORD *id, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD fl)
{
    typedef HANDLE (WINAPI *P)(HANDLE, const DWORD *, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD); P f = (P)rexl_proc("KERNEL32.DLL", "OpenFileById");
    US207 u; HANDLE n = NULL; LONG st; int t;
    if (f) return f(vol, id, acc, share, sa, fl);
    /* id: size, kind (0 the 64-bit number, 1 an object's GUID, 2 the 128-bit number), value */
    if (!id || id[0] < 24 || (t = (int)id[1]) < 0 || t > 2) { SetLastError(ERROR_INVALID_PARAMETER); return INVALID_HANDLE_VALUE; }
    if (nine207() || (t == 1 && !nt5207()) || (t == 2 && (id[4] || id[5]))) { SetLastError(ERROR_NOT_SUPPORTED); return INVALID_HANDLE_VALUE; }
    u.s = (WCHAR *)(id + 2); u.n = u.max = (USHORT)(t == 1 ? 16 : 8);
    st = open207(&n, vol, &u, acc, share, sa, fl, 0x2000 /* FILE_OPEN_BY_FILE_ID */);
    return st207(st) ? n : INVALID_HANDLE_VALUE;
}

/* ---- streams ---------------------------------------------------------------------------------------- */
/* The handle a caller gets is a real one of FindFirstFile, so the system's
 * FindClose closes it; what is left to say is kept beside it. */
typedef struct { LARGE_INTEGER size; WCHAR name[MAX_PATH + 36]; } FSD207;            /* WIN32_FIND_STREAM_DATA */
static struct { HANDLE h; BYTE *b; DWORD at; } g_fs207[16]; static int g_fsn207;
static void stream207(const BYTE *e, FSD207 *d)                                      /* FILE_STREAM_INFORMATION: next, length, size, allocated, name */
{
    DWORD n = *(const DWORD *)(e + 4) / 2; if (n > MAX_PATH + 35) n = MAX_PATH + 35;
    memcpy(&d->size, e + 8, 8); memcpy(d->name, e + 24, n * 2); d->name[n] = 0;
}
REXAPI HANDLE WINAPI rex_FindFirstStreamW(LPCWSTR file, int level, LPVOID data, DWORD fl)
{
    typedef HANDLE (WINAPI *P)(LPCWSTR, int, LPVOID, DWORD); P f = (P)rexl_proc("KERNEL32.DLL", "FindFirstStreamW");
    HANDLE h, s; WIN32_FIND_DATAW fd; WCHAR w[MAX_PATH * 2]; BYTE *b; DWORD n; LONG st; int i, k;
    if (f) return f(file, level, data, fl);
    if (level || fl || !data || !file) { SetLastError(ERROR_INVALID_PARAMETER); return INVALID_HANDLE_VALUE; }
    if (nine207()) { SetLastError(ERROR_INVALID_PARAMETER); return INVALID_HANDLE_VALUE; }     /* FAT has none (the documented answer) */
    h = rex_CreateFileW(file, FILE_READ_ATTRIBUTES, 7, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (h == INVALID_HANDLE_VALUE) return h;
    for (n = 0x1000, b = NULL; ; n *= 2) {
        if (b) HeapFree(GetProcessHeap(), 0, b);
        b = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n);
        if (!b) { CloseHandle(h); SetLastError(ERROR_NOT_ENOUGH_MEMORY); return INVALID_HANDLE_VALUE; }
        st = query207(h, b, n, 22);
        if (st != (LONG)0x80000005UL || n > 0x100000) break;
    }
    CloseHandle(h);
    if (st < 0 || !*(DWORD *)(b + 4)) { HeapFree(GetProcessHeap(), 0, b); SetLastError(st < 0 ? ERROR_INVALID_PARAMETER : ERROR_HANDLE_EOF); return INVALID_HANDLE_VALUE; }
    for (k = 0; file[k] && k < MAX_PATH * 2 - 3; k++) w[k] = file[k];
    w[k] = 0;
    if (k && w[k - 1] == '\\') { w[k] = '*'; w[k + 1] = 0; }
    s = rex_FindFirstFileW(w, &fd);
    if (s == INVALID_HANDLE_VALUE) { DWORD e = GetLastError(); HeapFree(GetProcessHeap(), 0, b); SetLastError(e); return s; }
    stream207(b, (FSD207 *)data);
    rexl_cs_once(&g_csi207, &g_cs207);
    EnterCriticalSection(&g_cs207);
    for (i = 0; i < 16 && g_fs207[i].h != s; i++) ;
    if (i == 16) i = g_fsn207++ & 15;
    if (g_fs207[i].b) HeapFree(GetProcessHeap(), 0, g_fs207[i].b);
    g_fs207[i].h = s; g_fs207[i].b = b; g_fs207[i].at = 0;
    LeaveCriticalSection(&g_cs207);
    return s;
}
REXAPI BOOL WINAPI rex_FindNextStreamW(HANDLE h, LPVOID data)
{
    typedef BOOL (WINAPI *P)(HANDLE, LPVOID); P f = (P)rexl_proc("KERNEL32.DLL", "FindNextStreamW"); int i; DWORD n, e = ERROR_INVALID_HANDLE;
    if (f) return f(h, data);
    rexl_cs_once(&g_csi207, &g_cs207);
    EnterCriticalSection(&g_cs207);
    for (i = 0; i < 16 && !(g_fs207[i].h == h && g_fs207[i].b); i++) ;
    if (i < 16) {
        n = *(DWORD *)(g_fs207[i].b + g_fs207[i].at);
        if (n) { g_fs207[i].at += n; stream207(g_fs207[i].b + g_fs207[i].at, (FSD207 *)data); e = 0; }
        else e = ERROR_HANDLE_EOF;
    }
    LeaveCriticalSection(&g_cs207);
    return e ? no207(e) : TRUE;
}

/* ---- the names of a file (hard links) ------------------------------------------------------------------ */
REXAPI HANDLE WINAPI rex_FindFirstFileNameW(LPCWSTR file, DWORD fl, LPDWORD len, PWSTR name)
{   /* A file with one name: that one.  Which other names a file has the system
     * cannot be asked before Vista, and a list with one name of several would be
     * wrong. */
    typedef HANDLE (WINAPI *P)(LPCWSTR, DWORD, LPDWORD, PWSTR); P f = (P)rexl_proc("KERNEL32.DLL", "FindFirstFileNameW");
    HANDLE h; BY_HANDLE_FILE_INFORMATION fi; WCHAR w[MAX_PATH * 2]; int n = 0; WIN32_FIND_DATAW fd; BOOL ok;
    if (f) return f(file, fl, len, name);
    if (fl || !len || !name || !file) { SetLastError(ERROR_INVALID_PARAMETER); return INVALID_HANDLE_VALUE; }
    if (nine207()) { SetLastError(ERROR_INVALID_FUNCTION); return INVALID_HANDLE_VALUE; }
    h = rex_CreateFileW(file, FILE_READ_ATTRIBUTES, 7, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (h == INVALID_HANDLE_VALUE) return h;
    ok = rex_GetFileInformationByHandle(h, &fi); if (ok) n = path207(h, w, MAX_PATH * 2);
    CloseHandle(h);
    if (!ok || !n || w[1] != ':') return INVALID_HANDLE_VALUE;
    if (fi.nNumberOfLinks > 1) { SetLastError(ERROR_NOT_SUPPORTED); return INVALID_HANDLE_VALUE; }
    if (*len < (DWORD)n - 1) { *len = (DWORD)n - 1; SetLastError(ERROR_MORE_DATA); return INVALID_HANDLE_VALUE; }     /* without the drive, with the end */
    *len = (DWORD)n - 1; lstrcpyW(name, w + 2);
    return rex_FindFirstFileW(file, &fd);
}
REXAPI BOOL WINAPI rex_FindNextFileNameW(HANDLE h, LPDWORD len, PWSTR name)
{
    typedef BOOL (WINAPI *P)(HANDLE, LPDWORD, PWSTR); P f = (P)rexl_proc("KERNEL32.DLL", "FindNextFileNameW");
    return f ? f(h, len, name) : no207(ERROR_HANDLE_EOF);
}
REXAPI BOOL WINAPI rex_CreateHardLinkW(LPCWSTR n, LPCWSTR e, LPSECURITY_ATTRIBUTES sa)
{
    typedef BOOL (WINAPI *P)(LPCWSTR, LPCWSTR, LPSECURITY_ATTRIBUTES); P f = (P)rexl_proc("KERNEL32.DLL", "CreateHardLinkW"); HANDLE h; LONG st;
    if (f) return f(n, e, sa);
    if (!n || !e) return no207(ERROR_INVALID_PARAMETER);
    if (nine207()) return no207(ERROR_INVALID_FUNCTION);                             /* (what FAT answers) */
    h = rex_CreateFileW(e, FILE_WRITE_ATTRIBUTES | SYNCHRONIZE, 7, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return FALSE;
    st = moved207(h, FALSE, NULL, n, 11 /* FileLinkInformation */);
    CloseHandle(h);
    if (st == (LONG)0xC0000010UL || st == (LONG)0xC00000BBUL || st == (LONG)0xC000000DUL || st == (LONG)0xC0000003UL) return no207(ERROR_INVALID_FUNCTION);   /* a file system without them */
    return st207(st);
}
REXAPI BOOL WINAPI rex_CreateHardLinkA(LPCSTR n, LPCSTR e, LPSECURITY_ATTRIBUTES sa)
{
    typedef BOOL (WINAPI *P)(LPCSTR, LPCSTR, LPSECURITY_ATTRIBUTES); P f = (P)rexl_proc("KERNEL32.DLL", "CreateHardLinkA"); WCHAR a[MAX_PATH * 2], b[MAX_PATH * 2];
    if (f) return f(n, e, sa);
    if (!n || !e || !MultiByteToWideChar(CP_ACP, 0, n, -1, a, MAX_PATH * 2) || !MultiByteToWideChar(CP_ACP, 0, e, -1, b, MAX_PATH * 2)) return no207(ERROR_INVALID_PARAMETER);
    return rex_CreateHardLinkW(a, b, sa);
}
