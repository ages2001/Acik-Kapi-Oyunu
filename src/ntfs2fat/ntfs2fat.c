/*
 * ntfs2fat.c - NTFS2FAT.EXE: an NTFS volume becomes FAT32 or FAT16, Windows NT 3.1 to XP (32 and 64 bits)
 * by the Retro Driver Consortium (initial development: ages2001).  GPL-2.0
 *
 * Why: a converter of today (AOMEI's, measured) turned a volume made by NT 3.1 into an empty one and reported success.  Windows itself
 * reads its own old format correctly.  So all files are read with Windows' own calls and copied to another volume; the copy is read back
 * past the cache and compared; only then the user is asked, and the volume is written anew from the copy, read back and compared again.
 *
 *   1 look (nothing is written)          4 the question; lock; the new volume is written, its boot sector last
 *   2 copy out                           5 mount it and compare every file through Windows
 *   3 read the copy back, compare        6 the copy stays until the user deletes it
 *
 * A power cut in 1 to 3 leaves the NTFS volume as it was.  From 4 on /RESUME writes the new volume again from the copy: nothing in the
 * new volume depends on how far the last run came.  Sector 0 carries an identifier while the volume is unfinished.
 */
#include "n2f.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include "rexhash.h"
#define VER "0.2 TEST"
char g_copy[MAX_PATH]; BYTE *g_io; volatile LONG g_break; static volatile LONG g_noBreak;
static HANDLE g_log = INVALID_HANDLE_VALUE; static STATE g_st; static LST g_l; static char g_drv = 0; static int g_long, g_old, g_lose; static WCHAR g_label[MAX_PATH]; static char g_labelo[MAX_PATH];
static DWORD g_nstream, g_nea, g_nlink, g_ncomp, g_bad, g_shown, g_nopen;

static void cpya(char *d, const char *s, int n) { while (--n > 0 && *s) *d++ = *s++; *d = 0; }
void say(const char *f, ...)
{
    static char b[4096]; va_list v; DWORD g; char *p, *q; va_start(v, f); _vsnprintf(b, sizeof b - 1, f, v); va_end(v); b[sizeof b - 1] = 0;
    fputs(b, stdout); fflush(stdout);
    if (g_log != INVALID_HANDLE_VALUE) for (p = b; *p; p = q) { for (q = p; *q && *q != '\n'; q++) ; if (q > p) WriteFile(g_log, p, q - p, &g, NULL); if (*q) { WriteFile(g_log, "\r\n", 2, &g, NULL); q++; } }
}
void progress(const char *what, U64 at, U64 all)
{
    static DWORD t; DWORD n = GetTickCount(); int end = at >= all;
    if (!end && n - t < 500) return;
    t = n; printf("\r  %s: %lu of %lu KB (%d%%)  %s", what, (DWORD)(at / 1024), (DWORD)(all / 1024), all ? (int)(at * 100 / all) : 100, end ? "\n" : ""); fflush(stdout);
}
static void finish(int code)
{
    if (code == 1) say("\nNothing was changed on the volume.\n");
    if (g_log != INVALID_HANDLE_VALUE) { FlushFileBuffers(g_log); CloseHandle(g_log); }
    exit(code);
}
#define STOP(x) { say x; say("\n"); finish(1); }
static BOOL WINAPI brk(DWORD t) { (void)t; if (g_noBreak) { printf("\n  Not now: the volume is being written. Please wait.\n"); fflush(stdout); return TRUE; } InterlockedExchange((LONG *)&g_break, 1); return TRUE; }
static void chkbrk(void) { if (g_break) STOP(("\nStopped by the user.")) }
static const char *oem(const WCHAR *w) { static char b[4][1200]; static int k; k = (k + 1) & 3; if (!WideCharToMultiByte(CP_OEMCP, 0, w, -1, b[k], sizeof b[k], NULL, NULL)) lstrcpyA(b[k], "?"); return b[k]; }
static const char *mb(U64 n) { static char b[4][32]; static int k; DWORD t; k = (k + 1) & 3; t = (DWORD)(n * 10 / 1048576); wsprintfA(b[k], "%lu.%lu MB", t / 10, t % 10); return b[k]; }

/* ---- the list ---- */
static void *bigger(void *p, DWORD at, DWORD need, DWORD cap)                          /* memory that grows in its place */
{
    if (!p && !(p = VirtualAlloc(NULL, cap, MEM_RESERVE, PAGE_READWRITE))) STOP(("Not enough address space for the list of files."))
    if (at + need > cap || !VirtualAlloc((BYTE *)p + at, need, MEM_COMMIT, PAGE_READWRITE)) STOP(("Too many files, or not enough memory for their list."))
    return p;
}
static WCHAR *pathof(const LST *l, DWORD i, WCHAR *end, int sn)                        /* "\dir\file", built from its end; the short names with sn */
{
    *--end = 0;
    while (i) {
        const WCHAR *w = l->nm + l->e[i].name; WCHAR s[16]; int n;
        if (sn) {
            char a[16]; int k = 0, j; for (j = 0; j < 8 && l->e[i].sn[j] != ' '; j++) a[k++] = (char)l->e[i].sn[j];
            if (l->e[i].sn[8] != ' ') { a[k++] = '.'; for (j = 8; j < 11 && l->e[i].sn[j] != ' '; j++) a[k++] = (char)l->e[i].sn[j]; } a[k] = 0; MultiByteToWideChar(CP_OEMCP, 0, a, -1, s, 16); w = s;
        }
        n = lstrlenW(w); end -= n; memcpy(end, w, n * 2); *--end = '\\'; i = l->e[i].parent;
    }
    return end;
}
#define PLEN 34000
static WCHAR g_pb[PLEN];
/* the whole path; NULL: too long for this Windows */
static const WCHAR *full(const LST *l, DWORD i, int sn)
{
    WCHAR *p = pathof(l, i, g_pb + PLEN, sn); int k;
    if (!*p) *--p = '\\', p[1] = 0;
    k = g_pb + PLEN - p; *--p = ':'; *--p = (WCHAR)g_drv; if (g_long) { p -= 4; memcpy(p, L"\\\\?\\", 8); } else if (k + 2 >= MAX_PATH) return NULL;
    return p;
}
static void trouble(const LST *l, DWORD i, const char *why) { g_bad++; if (g_shown < 25) { g_shown++; say("  %s: %s\n", oem(pathof(l, i, g_pb + PLEN, 0)), why); } else if (g_shown == 25) { g_shown++; say("  ... (more)\n"); } }
/* streams and OS/2 attributes that FAT cannot hold: the headers BackupRead gives */
static void streams(LST *l, DWORD i, HANDLE h)
{
    struct { DWORD id, attr, lo, hi, nlen; } s; void *c = NULL; DWORD g, a, b; WCHAR w[300]; char t[700]; BYTE *raw = (BYTE *)&s;
    for (;;) {
        if (!BackupRead(h, raw, 20, &g, FALSE, FALSE, &c) || g < 20) break;
        if (s.nlen > 590) break;
        if (s.nlen && (!BackupRead(h, (BYTE *)w, s.nlen, &g, FALSE, FALSE, &c) || g != s.nlen)) break;
        w[s.nlen / 2] = 0;
        if (s.id == 4) { g_nstream++; if (!g_lose) { wsprintfA(t, "has an extra stream %s (%lu bytes)", oem(w), s.lo); trouble(l, i, t); } }
        else if (s.id == 2) { g_nea++; if (!g_lose) trouble(l, i, "has OS/2 extended attributes"); }
        if ((s.lo || s.hi) && !BackupSeek(h, s.lo, s.hi, &a, &b, &c) && GetLastError() != ERROR_SEEK) break;
    }
    BackupRead(h, raw, 0, &g, TRUE, FALSE, &c);
}
static DWORD g_ecap = 0x0C000000UL, g_ncap = 0x0C000000UL;
/* all files and folders, one folder after the other.  check: look into each file for what FAT cannot hold */
static void walk(LST *l, int check)
{
    WIN32_FIND_DATAW f; HANDLE h; DWORD d, i; ENT *e; const WCHAR *p; WCHAR pat[PLEN / 16]; int n, m;
    l->e = (ENT *)bigger(l->e, 0, sizeof(ENT), g_ecap); l->nm = (WCHAR *)bigger(l->nm, 0, 16, g_ncap); memset(l->e, 0, sizeof(ENT)); l->e[0].attr = FILE_ATTRIBUTE_DIRECTORY; l->nm[0] = l->nm[1] = 0; l->nn = 2; l->n = 1;
    { FILETIME t; SYSTEMTIME s; GetSystemTime(&s); s.wMilliseconds = 0; SystemTimeToFileTime(&s, &t); l->e[0].cr = l->e[0].ac = l->e[0].wr = t; }
    for (d = 0; d < l->n; d++) {
        chkbrk(); if (!(l->e[d].attr & FILE_ATTRIBUTE_DIRECTORY)) continue;
        p = full(l, d, 0); if (!p || lstrlenW(p) > PLEN / 16 - 4) { trouble(l, d, "this path is too long"); continue; }
        lstrcpyW(pat, p); if (pat[lstrlenW(pat) - 1] != '\\') lstrcatW(pat, L"\\"); lstrcatW(pat, L"*.*"); if (g_long) pat[lstrlenW(pat) - 2] = 0;       /* ("\\?\X:\*") */
        l->e[d].first = l->n; h = FindFirstFileW(pat, &f);
        if (h == INVALID_HANDLE_VALUE) { if (GetLastError() != ERROR_FILE_NOT_FOUND && GetLastError() != ERROR_NO_MORE_FILES) { char t[80]; wsprintfA(t, "this folder cannot be read (Windows error %lu)", GetLastError()); trouble(l, d, t); } continue; }
        do {
            if (!lstrcmpW(f.cFileName, L".") || !lstrcmpW(f.cFileName, L"..")) continue;
            if (!d && !lstrcmpiW(f.cFileName, L"System Volume Information")) continue;                     /* Windows' own notes about the NTFS volume */
            n = lstrlenW(f.cFileName); m = lstrlenW(f.cAlternateFileName);
            bigger(l->e, l->n * sizeof(ENT), sizeof(ENT), g_ecap); bigger(l->nm, l->nn * 2, (n + m + 2) * 2, g_ncap);
            e = l->e + l->n; memset(e, 0, sizeof *e); e->parent = d; e->name = l->nn; lstrcpyW(l->nm + l->nn, f.cFileName); lstrcpyW(l->nm + l->nn + n + 1, f.cAlternateFileName); l->nn += n + m + 2;
            e->attr = f.dwFileAttributes; e->cr = f.ftCreationTime; e->ac = f.ftLastAccessTime; e->wr = f.ftLastWriteTime; i = l->n++; l->e[d].count++;
            if (!(e->attr & FILE_ATTRIBUTE_DIRECTORY)) { e->size = f.nFileSizeLow; if (check && (f.nFileSizeHigh || e->size > 0xFFFFFF00UL)) trouble(l, i, "4 GB or larger: FAT cannot hold it"); }
            if (e->attr & 0x400) { trouble(l, i, "a link or mount point (reparse point)"); e->attr &= ~(DWORD)FILE_ATTRIBUTE_DIRECTORY; e->size = 0; }
            if (!check) continue;
            { const WCHAR *w = f.cFileName; int k; for (k = 0; k < n && w[k] >= 32 && !wcschr(L"\"*/:<>?\\|", w[k]); k++) ; if (k < n || w[n - 1] == '.' || w[n - 1] == ' ') trouble(l, i, "FAT cannot hold this name"); }
            if (e->attr & 0x4000) trouble(l, i, "is encrypted");
            if (e->attr & FILE_ATTRIBUTE_COMPRESSED) g_ncomp++;
        } while (FindNextFileW(h, &f));
        if (GetLastError() != ERROR_NO_MORE_FILES) { char t[80]; wsprintfA(t, "reading this folder failed (Windows error %lu)", GetLastError()); trouble(l, d, t); }
        FindClose(h);
    }
    if (!check) return;
    for (i = 1; i < l->n; i++) {                                                       /* open each once: may it be read, has it more than FAT holds */
        BY_HANDLE_FILE_INFORMATION bi; chkbrk(); if (l->e[i].attr & 0x400) continue;
        if (!(p = full(l, i, 0))) { trouble(l, i, "this path is too long"); continue; }
        h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
        if (h == INVALID_HANDLE_VALUE) { char t[80]; wsprintfA(t, "cannot be opened (Windows error %lu)", GetLastError()); trouble(l, i, t); g_nopen++; continue; }
        if (!(l->e[i].attr & FILE_ATTRIBUTE_DIRECTORY) && GetFileInformationByHandle(h, &bi) && bi.nNumberOfLinks > 1) g_nlink++;
        streams(l, i, h); CloseHandle(h);
    }
}
static int samelist(const LST *a, const LST *b)                                        /* has the volume changed since the copy was made? */
{
    DWORD i; if (a->n != b->n) return 0;
    for (i = 1; i < a->n; i++) if (a->e[i].size != b->e[i].size || a->e[i].parent != b->e[i].parent || (a->e[i].attr ^ b->e[i].attr) & 0x1F || lstrcmpW(a->nm + a->e[i].name, b->nm + b->e[i].name) ||
        (!(a->e[i].attr & FILE_ATTRIBUTE_DIRECTORY) && CompareFileTime(&a->e[i].wr, &b->e[i].wr))) { say("  Different now: %s\n", oem(pathof(b, i, g_pb + PLEN, 0))); return 0; }
    return 1;
}

/* ---- the volume ---- */
static HANDLE vopen(char d, DWORD acc) { char n[8]; HANDLE h; wsprintfA(n, "\\\\.\\%c:", d); h = CreateFileA(n, acc, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_FLAG_NO_BUFFERING | FILE_FLAG_WRITE_THROUGH, NULL); return h; }
static int rd(HANDLE h, U64 at, void *b, DWORD n) { LARGE_INTEGER p; DWORD g = 0; p.QuadPart = (LONGLONG)at; SetLastError(0); return (SetFilePointer(h, (LONG)p.LowPart, &p.HighPart, FILE_BEGIN) != 0xFFFFFFFFUL || !GetLastError()) && ReadFile(h, b, n, &g, NULL) && g == n; }
static int wr(HANDLE h, U64 at, const void *b, DWORD n) { LARGE_INTEGER p; DWORD g = 0; p.QuadPart = (LONGLONG)at; SetLastError(0); return (SetFilePointer(h, (LONG)p.LowPart, &p.HighPart, FILE_BEGIN) != 0xFFFFFFFFUL || !GetLastError()) && WriteFile(h, b, n, &g, NULL) && g == n; }
typedef struct { U64 start, len; DWORD hidden, num; BYTE type, boot, known, rew; } PART;
static int part(HANDLE h, PART *p) { DWORD g = 0; BYTE b[40]; if (!DeviceIoControl(h, 0x00074004UL /* IOCTL_DISK_GET_PARTITION_INFO */, NULL, 0, b, 32, &g, NULL)) return 0; memcpy(p, b, 28); return 1; }
static void looks(U64 *sectors, DWORD *serial, char *fmt)                              /* reads the boot sector and record 3, $Volume */
{
    HANDLE h = vopen(g_drv, GENERIC_READ); BYTE *b = g_io, *v; U64 mft; DWORD cs, rs, i, o; signed char c; DISK_GEOMETRY ge; DWORD g; PART p;
    if (h == INVALID_HANDLE_VALUE) STOP(("The volume cannot be opened directly (Windows error %lu). This needs an administrator.", GetLastError()))
    if (!part(h, &p)) STOP(("This is no partition of a disk with a usual partition table (MBR), or Windows does not tell its place (error %lu).", GetLastError()))
    if ((p.type & 0x7F) != 7) STOP(("The partition has type %02X, not 07 (dynamic disks and disks with GPT are not supported).", p.type))
    if (!rd(h, 0, b, 512)) STOP(("Sector 0 cannot be read (Windows error %lu).", GetLastError()))
    if (memcmp(b + 3, "NTFS    ", 8) || b[510] != 0x55 || b[511] != 0xAA) STOP(("There is no NTFS boot sector."))
    if (*(WORD *)(b + 11) != 512) STOP(("Only disks with sectors of 512 bytes are supported."))
    if (p.start / 512 + p.len / 512 > 0xFFFFFFFFUL) STOP(("The partition lies beyond 2 TB."))
    memcpy(sectors, b + 40, 8); memcpy(serial, b + 72, 4); memcpy(&mft, b + 48, 8); cs = 512UL * (b[13] <= 128 ? b[13] : 1UL << (256 - b[13]));
    c = (signed char)b[64]; rs = c < 0 ? 1UL << -c : (DWORD)c * cs; if (*sectors > p.len / 512) STOP(("The volume is larger than its partition: please run CHKDSK."))
    g_st.start = p.start; g_st.length = p.len; g_st.oldtype = p.type; g_st.l.hidden = (DWORD)(p.start / 512); lstrcpyA(fmt, "?");
    g_st.l.spt = 63; g_st.l.heads = 255; if (DeviceIoControl(h, 0x00070000UL, NULL, 0, &ge, sizeof ge, &g, NULL)) { if (ge.SectorsPerTrack && ge.SectorsPerTrack < 64) g_st.l.spt = (WORD)ge.SectorsPerTrack; if (ge.TracksPerCylinder && ge.TracksPerCylinder < 256) g_st.l.heads = (WORD)ge.TracksPerCylinder; }
    if (rs >= 512 && rs <= 16384 && rd(h, mft * cs + 3 * rs / 4096 * 4096, b, 32768)) {
        v = b + 3 * rs % 4096;
        if (!memcmp(v, "FILE", 4)) for (o = *(WORD *)(v + 20); o + 24 <= rs && *(DWORD *)(v + o) != 0xFFFFFFFFUL; o += i) {
            if ((i = *(DWORD *)(v + o + 4)) < 16 || o + i > rs) break;
            if (*(DWORD *)(v + o) == 0x70 && !v[o + 8] && *(WORD *)(v + o + 20) + 10UL <= i) { BYTE *q = v + o + *(WORD *)(v + o + 20); wsprintfA(fmt, "%d.%d", q[8], q[9]); }
        }
    }
    CloseHandle(h);
}
/* volumes that must stay: Windows', its boot files', a paging file's, this program's */
static void refuse(void)
{
    char b[MAX_PATH], t[600], n[8]; HKEY k; DWORD y, s = 4096, i; char *p, *q; static const char *const boot[] = { "NTLDR", "NTDETECT.COM", "BOOT.INI", "BOOTMGR", "PAGEFILE.SYS", "HIBERFIL.SYS", "OSLOADER.EXE" };
    GetWindowsDirectoryA(b, sizeof b); if ((b[0] & ~32) == g_drv) STOP(("Windows is on this volume. It cannot be converted while Windows runs from it."))
    GetSystemDirectoryA(b, sizeof b); if ((b[0] & ~32) == g_drv) STOP(("Windows is on this volume."))
    GetModuleFileNameA(NULL, b, sizeof b); if ((b[0] & ~32) == g_drv) STOP(("This program was started from the volume. Start it from another one."))
    if (GetCurrentDirectoryA(sizeof b, b) && (b[0] & ~32) == g_drv) STOP(("The current folder is on this volume. Change to another drive first."))
    for (i = 0; i < sizeof boot / sizeof boot[0]; i++) { WIN32_FIND_DATAA f; HANDLE h; wsprintfA(b, "%c:\\%s", g_drv, boot[i]); if ((h = FindFirstFileA(b, &f)) != INVALID_HANDLE_VALUE) { FindClose(h); STOP(("%s is on this volume: it starts Windows or holds a paging file.", b)) } }
    if (!(q = (char *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 4100))) finish(1);
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Memory Management", 0, KEY_READ, &k)) STOP(("The list of paging files cannot be read."))
    if (RegQueryValueExA(k, "PagingFiles", NULL, &y, (BYTE *)q, &s)) s = 0;
    RegCloseKey(k); for (p = q; s && *p; p += lstrlenA(p) + 1) if ((*p & ~32) == g_drv && p[1] == ':') STOP(("Windows uses a paging file on this volume (%s). Move it first.", p))
    wsprintfA(n, "%c:", g_drv); if (!QueryDosDeviceA(n, t, sizeof t)) STOP(("Drive %s has no device.", n)) CharLowerA(t); if (memcmp(t, "\\device\\harddisk", 16)) STOP(("Drive %s is no partition of a hard disk (%s).", n, t))
}

/* ---- the copy ---- */
void copyname(DWORD no, char *b) { wsprintfA(b, "%s\\D%05lu\\%08lu.DAT", g_copy, no / 1000, no); }
static void inner(const char *n, char *b) { wsprintfA(b, "%s\\%s", g_copy, n); }
static void sum(const void *p, DWORD n, BYTE *s) { RXH_CTX c; BYTE t[64]; rxh_init(&c, RXH_SHA256); rxh_update(&c, (const BYTE *)p, n); rxh_final(&c, t); memcpy(s, t, 32); }
static void listsum(BYTE *s) { BYTE t[64]; sum(g_l.e, g_l.n * sizeof(ENT), t); sum(g_l.nm, g_l.nn * 2, t + 32); sum(t, 64, s); }
static int savestate(DWORD stage)
{
    char n[MAX_PATH + 16]; HANDLE h; static BYTE b[1024]; int r; BYTE s[32]; inner("STATE.N2F", n);
    memcpy(g_st.magic, "NTFS2FA1", 8); g_st.seq++; g_st.stage = stage; g_st.sum = 0; sum(&g_st, sizeof g_st, s); memcpy(&g_st.sum, s, 4);
    h = CreateFileA(n, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_FLAG_WRITE_THROUGH, NULL); if (h == INVALID_HANDLE_VALUE) return 0;
    if (GetFileSize(h, NULL) != 1024) { memset(b, 0, sizeof b); wr(h, 0, b, 1024); }
    memset(b, 0, 512); memcpy(b, &g_st, sizeof g_st); r = wr(h, g_st.seq & 1 ? 512 : 0, b, 512) && FlushFileBuffers(h); CloseHandle(h);
    return r;
}
static int loadstate(void)
{
    char n[MAX_PATH + 16]; HANDLE h; STATE s; BYTE t[32]; DWORD c; int i, ok = 0; inner("STATE.N2F", n);
    h = CreateFileA(n, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); if (h == INVALID_HANDLE_VALUE) return 0;
    for (i = 0; i < 2; i++) { if (!rd(h, i * 512, &s, sizeof s) || memcmp(s.magic, "NTFS2FA1", 8)) continue; c = s.sum; s.sum = 0; sum(&s, sizeof s, t); if (memcmp(&c, t, 4)) continue; s.sum = c; if (!ok || s.seq > g_st.seq) { g_st = s; ok = 1; } }
    CloseHandle(h); return ok;
}
static int save(const char *name, const void *a, DWORD na, const void *b, DWORD nb)
{
    char n[MAX_PATH + 16]; HANDLE h; DWORD g; int r; inner(name, n); h = CreateFileA(n, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_FLAG_WRITE_THROUGH, NULL); if (h == INVALID_HANDLE_VALUE) return 0;
    r = WriteFile(h, a, na, &g, NULL) && g == na && (!nb || (WriteFile(h, b, nb, &g, NULL) && g == nb)) && FlushFileBuffers(h); CloseHandle(h); return r;
}
static int savelist(void)
{
    DWORD hd[4]; char n[MAX_PATH + 16]; HANDLE h; DWORD i, g; WCHAR w[64]; char t[160]; int j, r = 1; static const char head[] = "number   SHA-256                                                          bytes      name\r\n";
    hd[0] = g_l.n; hd[1] = g_l.nn; hd[2] = sizeof(ENT); hd[3] = 1; if (!save("LIST.N2F", hd, 16, NULL, 0)) return 0;
    inner("LIST.N2F", n); h = CreateFileA(n, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_FLAG_WRITE_THROUGH, NULL); if (h == INVALID_HANDLE_VALUE) return 0;
    r = wr(h, 16, g_l.e, g_l.n * sizeof(ENT)) && wr(h, 16 + (U64)g_l.n * sizeof(ENT), g_l.nm, g_l.nn * 2) && FlushFileBuffers(h); CloseHandle(h); if (!r) return 0;
    inner("LIST.TXT", n); h = CreateFileA(n, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); if (h == INVALID_HANDLE_VALUE) return 0;       /* for people: the copy's files under numbers, their names */
    WriteFile(h, "\xFF\xFE", 2, &g, NULL); for (i = 0; head[i]; i++) { w[0] = (WCHAR)head[i]; WriteFile(h, w, 2, &g, NULL); }
    for (i = 1; i < g_l.n && r; i++) {
        const WCHAR *p = pathof(&g_l, i, g_pb + PLEN, 0); static WCHAR o[200]; if (g_l.e[i].attr & FILE_ATTRIBUTE_DIRECTORY) wsprintfA(t, "folder %84s", ""); else { wsprintfA(t, "%08lu ", g_l.e[i].no); for (j = 0; j < 32; j++) wsprintfA(t + 9 + j * 2, "%02x", g_l.e[i].sha[j]); wsprintfA(t + 73, " %10lu ", g_l.e[i].size); }
        for (j = 0; t[j]; j++) o[j] = (WCHAR)t[j]; r = WriteFile(h, o, j * 2, &g, NULL) && WriteFile(h, p, lstrlenW(p) * 2, &g, NULL) && WriteFile(h, L"\r\n", 4, &g, NULL);
    }
    r = r && FlushFileBuffers(h); CloseHandle(h); return r;
}
static int loadlist(void)
{
    char n[MAX_PATH + 16]; HANDLE h; DWORD hd[4]; BYTE s[32]; int r; inner("LIST.N2F", n); h = CreateFileA(n, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); if (h == INVALID_HANDLE_VALUE) return 0;
    if (!rd(h, 0, hd, 16) || hd[2] != sizeof(ENT) || hd[3] != 1 || !hd[0] || hd[0] > g_ecap / sizeof(ENT) || hd[1] > g_ncap / 2) { CloseHandle(h); return 0; }
    g_l.e = (ENT *)bigger(NULL, 0, hd[0] * sizeof(ENT), g_ecap); g_l.nm = (WCHAR *)bigger(NULL, 0, hd[1] * 2, g_ncap); g_l.n = hd[0]; g_l.nn = hd[1];
    r = rd(h, 16, g_l.e, g_l.n * sizeof(ENT)) && rd(h, 16 + (U64)g_l.n * sizeof(ENT), g_l.nm, g_l.nn * 2); CloseHandle(h); if (!r) return 0;
    listsum(s); return !memcmp(s, g_st.listsha, 32);
}
static U64 total(void) { U64 t = 0; DWORD i; for (i = 1; i < g_l.n; i++) t += g_l.e[i].size; return t; }
static void copyout(void)
{
    DWORD i, no = 0, g, k, left; HANDLE a, b; char n[MAX_PATH + 32], d[MAX_PATH + 32]; U64 at = 0, all = total(); ENT *e; RXH_CTX c; BYTE s[64]; const WCHAR *p;
    say("Step 2: copying to %s\n", g_copy);
    for (i = 1; i < g_l.n; i++) {
        e = g_l.e + i; if (e->attr & FILE_ATTRIBUTE_DIRECTORY) continue;
        rxh_init(&c, RXH_SHA256);
        if (e->size) {
            e->no = ++no; copyname(no, n); if (no == 1 || no % 1000 == 0) { wsprintfA(d, "%s\\D%05lu", g_copy, no / 1000); CreateDirectoryA(d, NULL); }
            p = full(&g_l, i, 0); a = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_SEQUENTIAL_SCAN, NULL);
            if (a == INVALID_HANDLE_VALUE) STOP(("\n%s cannot be read now (Windows error %lu). Close all programs that use the volume.", oem(p), GetLastError()))
            b = CreateFileA(n, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL); if (b == INVALID_HANDLE_VALUE) STOP(("\n%s cannot be written (Windows error %lu).", n, GetLastError()))
            for (left = e->size; left; left -= k) {
                chkbrk(); k = left < IOSZ ? left : IOSZ;
                if (!ReadFile(a, g_io, k, &g, NULL) || g != k) STOP(("\n%s: reading failed (Windows error %lu).", oem(p), GetLastError()))
                rxh_update(&c, g_io, k); if (!WriteFile(b, g_io, k, &g, NULL) || g != k) STOP(("\n%s: writing failed (Windows error %lu).", n, GetLastError()))
                at += k; progress("Copying", at, all);
            }
            if (ReadFile(a, g_io, 1, &g, NULL) && g) STOP(("\n%s has grown while it was copied.", oem(p)))
            CloseHandle(a); if (!FlushFileBuffers(b)) STOP(("\n%s: writing failed (Windows error %lu).", n, GetLastError())) CloseHandle(b);
        }
        rxh_final(&c, s); memcpy(e->sha, s, 32);
    }
    say("  %lu files with contents, %s.\n", no, mb(all));
}
/* every file of the copy, read past the cache, against the sums of the original's bytes */
static int verify(void)
{
    DWORD i, g, k, left, ok = 0; HANDLE h; char n[MAX_PATH + 32]; U64 at = 0, all = total(); ENT *e; RXH_CTX c; BYTE s[64];
    say("Step 3: reading the copy back from the disk and comparing\n");
    for (i = 1; i < g_l.n; i++) {
        e = g_l.e + i; if (e->attr & FILE_ATTRIBUTE_DIRECTORY || !e->size) continue;
        copyname(e->no, n); h = CreateFileA(n, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_NO_BUFFERING, NULL);
        if (h == INVALID_HANDLE_VALUE) { say("\n  %s is missing (Windows error %lu).\n", n, GetLastError()); return 0; }
        if (GetFileSize(h, NULL) != e->size) { say("\n  %s has the wrong size.\n", n); return 0; }
        for (rxh_init(&c, RXH_SHA256), left = e->size; left; left -= k) { chkbrk(); k = left < IOSZ ? left : IOSZ; if (!ReadFile(h, g_io, IOSZ, &g, NULL) || g < k) { say("\n  %s cannot be read back (Windows error %lu).\n", n, GetLastError()); return 0; } rxh_update(&c, g_io, k); at += k; progress("Comparing", at, all); }
        CloseHandle(h); rxh_final(&c, s); if (memcmp(s, e->sha, 32)) { say("\n  %s is not the same as the original: %s\n", n, oem(pathof(&g_l, i, g_pb + PLEN, 0))); return 0; }
        ok++;
    }
    say("  %lu files are the same as their originals.\n", ok); return 1;
}

/* ---- step 4 and 5 ---- */
static int ask(int again)
{
    char t[1900]; DWORD i, f = 0, d = 0; for (i = 1; i < g_l.n; i++) if (g_l.e[i].attr & FILE_ATTRIBUTE_DIRECTORY) d++; else f++;
    wsprintfA(t, "%s drive %c: \"%s\" (%s) to FAT%lu?\n\n"
        "ALL DATA ON THIS VOLUME IS REPLACED: %lu files and %lu folders, written anew from the copy in %s.\n\n"
        "The copy was read back and is the same as the originals. It stays until you delete it.\n\n"
        "Lost for good: permissions, owners, compression%s%s%s.\n\n"
        "This is a TEST version. If the power fails, start Windows again and enter:  NTFS2FAT /RESUME %s\n\nChange the volume now?",
        again ? "Go on converting" : "Convert", g_drv, g_labelo, mb(g_st.length), g_st.l.type, f, d, g_copy, g_nlink ? ", hard links (each becomes a file of its own)" : "", g_nstream ? ", extra streams" : "", g_nea ? ", OS/2 attributes" : "", g_copy);
    return MessageBoxA(NULL, t, "NTFS2FAT - Retro Driver Consortium", MB_YESNO | MB_ICONEXCLAMATION | MB_DEFBUTTON2 | MB_SETFOREGROUND) == IDYES;
}
static void unfinished(void)
{
    say("\nTHE VOLUME %c: IS NOT FINISHED. All files are safe in the copy: %s\nDo not format the volume. Enter:  NTFS2FAT /RESUME %s\n", g_drv, g_copy, g_copy); finish(2);
}
static void marker(BYTE *s)                                                             /* sector 0 while the volume is unfinished */
{
    memset(s, 0, 512); memcpy(s, "NTFS2FAT unfinished", 19); memcpy(s + 32, g_st.id, 16); wsprintfA((char *)s + 64, "\r\nThis volume is being converted. Its files are safe in %s. Do not format it. Enter: NTFS2FAT /RESUME %s\r\n", g_copy, g_copy);
}
static int lockit(HANDLE h) { DWORD g; int i; for (i = 0; i < 10; i++) { if (DeviceIoControl(h, 0x00090018UL, NULL, 0, NULL, 0, &g, NULL)) return 1; if (i < 9) Sleep(500); } return 0; }
/* The copy must be on its disk whole - the folders and the FAT, too, which Windows writes some seconds after the files - before the volume is touched.
 * (Seen in a power cut during the copying: STATE.N2F was there without its contents.)  Flushing the volume's own handle writes everything. */
static int copysafe(void)
{
    HANDLE h; int r; char n[MAX_PATH + 32]; DWORD i;
    h = vopen(g_copy[0], GENERIC_READ | GENERIC_WRITE); if (h == INVALID_HANDLE_VALUE) return 0;
    r = FlushFileBuffers(h) != 0; CloseHandle(h); if (!r) return 0;
    Sleep(1000); inner("STATE.N2F", n); h = CreateFileA(n, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_NO_BUFFERING, NULL); if (h == INVALID_HANDLE_VALUE) return 0;
    r = GetFileSize(h, NULL) == 1024 && ReadFile(h, g_io, 4096, &i, NULL) && i == 1024; CloseHandle(h); return r;
}
static void writing(int touched)
{
    HANDLE h; DWORD g, e; BYTE *s = g_io, m[512]; PART p; LST now; int k;
    h = vopen(g_drv, GENERIC_READ | GENERIC_WRITE); if (h == INVALID_HANDLE_VALUE) { say("The volume cannot be opened for writing (Windows error %lu).\n", GetLastError()); if (touched) unfinished(); finish(1); }
    if (!touched) {
        memset(&now, 0, sizeof now); say("Step 4: has anything changed on %c: since it was copied?\n", g_drv); walk(&now, 0);
        if (!samelist(&g_l, &now)) STOP(("The volume has changed since it was copied. Delete %s and start again.", g_copy))
    }
    if (!copysafe()) { e = GetLastError(); say("The disk of the copy (%c:) cannot be flushed (Windows error %lu).\n", g_copy[0], e); if (touched) unfinished(); finish(1); }
    if (!lockit(h)) { e = GetLastError(); say("The volume cannot be locked (Windows error %lu): a program or a window uses it. Close it and enter:  NTFS2FAT /RESUME %s\n", e, g_copy); if (touched) unfinished(); finish(1); }
    if (!part(h, &p) || p.start != g_st.start || p.len != g_st.length) { say("The partition is not where it was. Nothing is written.\n"); if (touched) unfinished(); finish(1); }
    if (!savestate(ST_WRITING) || !copysafe()) { say("The state cannot be written to %s (Windows error %lu).\n", g_copy, GetLastError()); if (touched) unfinished(); finish(1); }
    InterlockedExchange((LONG *)&g_noBreak, 1);
    DeviceIoControl(h, 0x00090020UL /* FSCTL_DISMOUNT_VOLUME */, NULL, 0, NULL, 0, &g, NULL);
    marker(s); if (!wr(h, 0, s, 512)) { say("Sector 0 cannot be written (Windows error %lu).\n", GetLastError()); unfinished(); }
    say("  Locked. Writing FAT%lu: clusters of %lu bytes, %lu of %lu used.\n", g_st.l.type, g_st.l.spc * 512, g_st.l.used, g_st.l.nclu);
    if (!fat_stream(h, &g_st.l, &g_l, 0)) unfinished();
    if (!fat_stream(h, &g_st.l, &g_l, 1)) unfinished();
    fat_boot(&g_st.l, m); memcpy(s, m, 512); if (!wr(h, 0, s, 512) || !rd(h, 0, s, 512) || memcmp(s, m, 512)) { say("The boot sector cannot be written (Windows error %lu).\n", GetLastError()); unfinished(); }
    { BYTE t[4]; t[0] = g_st.l.ptype; t[1] = t[2] = t[3] = 0; if (!DeviceIoControl(h, 0x0007C008UL /* IOCTL_DISK_SET_PARTITION_INFO */, t, 1, NULL, 0, &g, NULL)) { say("The partition's type cannot be set to %02X (Windows error %lu).\n", g_st.l.ptype, GetLastError()); unfinished(); } }
    if (!savestate(ST_WRITTEN)) say("  (The state could not be written.)\n");
    DeviceIoControl(h, 0x00090020UL, NULL, 0, NULL, 0, &g, NULL); k = DeviceIoControl(h, 0x0009001CUL /* FSCTL_UNLOCK_VOLUME */, NULL, 0, NULL, 0, &g, NULL); CloseHandle(h); (void)k;
    InterlockedExchange((LONG *)&g_noBreak, 0);
    say("  Written, read back and the same.\n");
}
static void compare(void)
{
    DWORD i, g, k, left, ok = 0, dirs = 0, mx = 0, bad = 0; char r[8], fs[32]; WCHAR lb[MAX_PATH]; HANDLE h; U64 at = 0, all = total(); RXH_CTX c; BYTE s[64]; const WCHAR *p; int sn; ENT *e; WIN32_FIND_DATAW f;
    wsprintfA(r, "%c:\\", g_drv); say("Step 5: %c: is mounted again and every file compared through Windows\n", g_drv);
    { WCHAR w[8]; for (i = 0; i < 4; i++) w[i] = (WCHAR)r[i]; fs[0] = 0; { WCHAR fw[32]; fw[0] = 0; if (GetVolumeInformationW(w, lb, MAX_PATH, NULL, &mx, &g, fw, 32)) cpya(fs, oem(fw), 32); } }
    if (memcmp(fs, "FAT", 3)) {
        savestate(ST_WRITTEN); say("  This Windows does not open the new volume (Windows error %lu%s%s).\n  The volume was read back from the disk and is right, but its files were NOT compared through Windows.\n", GetLastError(), fs[0] ? ", " : "", fs);
        if (g_st.l.type == 32) say("  Windows before 2000 needs a driver for FAT32.\n");
        say("  After the next start enter:  NTFS2FAT /RESUME %s\n", g_copy); finish(2);
    }
    sn = mx < 13; if (sn) say("  This Windows knows only short names on FAT. The long names are on the volume as well; later systems show them.\n");
    for (i = 1; i < g_l.n; i++) {
        e = g_l.e + i; p = full(&g_l, i, sn); chkbrk(); if (!p) { say("  Path too long for this Windows: %s\n", oem(pathof(&g_l, i, g_pb + PLEN, 0))); bad++; continue; }
        h = FindFirstFileW(p, &f); if (h == INVALID_HANDLE_VALUE) { say("  Missing: %s\n", oem(p)); bad++; continue; } FindClose(h);
        if (!sn && lstrcmpW(f.cFileName, g_l.nm + e->name)) { say("  Other name: %s\n", oem(p)); bad++; }
        if (e->attr & FILE_ATTRIBUTE_DIRECTORY) { if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) { say("  No folder: %s\n", oem(p)); bad++; } else dirs++; continue; }
        if (f.nFileSizeLow != e->size || (f.dwFileAttributes ^ e->attr) & 7) { say("  Other size or attributes: %s\n", oem(p)); bad++; continue; }
        h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_NO_BUFFERING, NULL); if (h == INVALID_HANDLE_VALUE) { say("  Cannot be opened: %s (Windows error %lu)\n", oem(p), GetLastError()); bad++; continue; }
        for (rxh_init(&c, RXH_SHA256), left = e->size; left; left -= k) { k = left < IOSZ ? left : IOSZ; if (!ReadFile(h, g_io, IOSZ, &g, NULL) || g < k) break; rxh_update(&c, g_io, k); at += k; progress("Comparing", at, all); }
        CloseHandle(h); rxh_final(&c, s); if (left || memcmp(s, e->sha, 32)) { say("\n  Other contents: %s\n", oem(p)); bad++; continue; } ok++;
    }
    say("  %lu files and %lu folders are right, %lu are not.\n", ok, dirs, bad); if (bad) unfinished();
    savestate(ST_DONE); say("\nDone: %c: is FAT%lu now, and all %lu files were compared.\nThe copy stays in %s. Delete it when you have looked at the new volume.\n", g_drv, g_st.l.type, ok, g_copy); finish(0);
}

static void usage(void)
{
    printf("NTFS2FAT " VER " - converts an NTFS volume to FAT32 or FAT16, Windows NT 3.1 to XP\n"
        "by the Retro Driver Consortium (initial development: ages2001), GPL-2.0\n\n"
        "  NTFS2FAT X: /LOOK             looks only, writes nothing\n"
        "  NTFS2FAT X: D:\\COPY           copies all files to the new folder D:\\COPY, compares,\n"
        "                                asks, and writes the volume anew from the copy\n"
        "  NTFS2FAT X: D:\\COPY /COPYONLY stops after the compared copy\n"
        "  NTFS2FAT /RESUME D:\\COPY      goes on after a power cut or an error\n\n"
        "  /32 /16   FAT32 or FAT16 (else: FAT32 from Windows 2000 on, FAT16 before)\n"
        "  /LOSE     lets extra streams and OS/2 attributes go; without it they stop the\n"
        "            program with a list. Permissions and hard links are always lost.\n\n"
        "This is a TEST version: have a second copy of everything that matters.\n"
        "Exit codes: 0 done, 1 nothing changed, 2 volume not finished, use /RESUME.\n");
}
static void privilege(void)
{
    HANDLE t; TOKEN_PRIVILEGES p; if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &t)) return;
    p.PrivilegeCount = 1; p.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED; if (LookupPrivilegeValueA(NULL, "SeBackupPrivilege", &p.Privileges[0].Luid)) AdjustTokenPrivileges(t, FALSE, &p, 0, NULL, NULL); CloseHandle(t);
}
int main(int c, char **v)
{
    int i, look = 0, only = 0, resume = 0, type = 0; char *x, fmt[16], why[400], r[8], fs[32]; U64 sect = 0, need, fr; DWORD serial = 0, files = 0, dirs = 0, a, b, d, n, cl; DWORD V = GetVersion();
    for (i = 1; i < c; i++) {
        x = v[i];
        if (x[0] == '/' || x[0] == '-') { x++; if (!_stricmp(x, "LOOK")) look = 1; else if (!_stricmp(x, "COPYONLY")) only = 1; else if (!_stricmp(x, "RESUME")) resume = 1; else if (!_stricmp(x, "LOSE")) g_lose = 1; else if (!strcmp(x, "32")) type = 32; else if (!strcmp(x, "16")) type = 16; else { usage(); return 1; } }
        else if (!g_drv && !resume && ((x[0] | 32) >= 'a' && (x[0] | 32) <= 'z') && x[1] == ':' && !x[2]) g_drv = (char)(x[0] & ~32);
        else if (!g_copy[0] && lstrlenA(x) < 150) { char *f; GetFullPathNameA(x, MAX_PATH, g_copy, &f); n = lstrlenA(g_copy); if (n > 3 && g_copy[n - 1] == '\\') g_copy[n - 1] = 0; }
        else { usage(); return 1; }
    }
    if (V & 0x80000000UL) { printf("This program needs Windows NT, 2000 or XP: Windows 95 to Me have no NTFS.\n"); return 1; }
    if (resume ? !g_copy[0] || g_drv : !g_drv || (!look && !g_copy[0])) { usage(); return 1; }
    setvbuf(stdout, NULL, _IONBF, 0); SetErrorMode(SEM_FAILCRITICALERRORS); privilege(); SetConsoleCtrlHandler((PHANDLER_ROUTINE)brk, TRUE);
    if (!(g_io = (BYTE *)VirtualAlloc(NULL, IOSZ, MEM_COMMIT, PAGE_READWRITE))) { printf("Not enough memory.\n"); return 1; }
    if (g_copy[0] && !look) {
        char o[MAX_PATH + 32]; wsprintfA(r, "%c:\\", g_copy[0]); d = GetDriveTypeA(r);
        if (g_copy[1] != ':' || lstrlenA(g_copy) < 4 || (d != DRIVE_FIXED && d != DRIVE_REMOVABLE)) STOP(("%s: the copy needs a folder on a local disk (no RAM disk, network or CD).", g_copy))
        if (!resume) { if ((g_copy[0] & ~32) == g_drv) STOP(("The copy must go to another volume than %c:.", g_drv)) if (!CreateDirectoryA(g_copy, NULL)) STOP(("The folder %s cannot be made (Windows error %lu). It must be a new one.", g_copy, GetLastError())) }
        inner("NTFS2FAT.LOG", o); g_log = CreateFileA(o, GENERIC_WRITE, FILE_SHARE_READ, NULL, resume ? OPEN_EXISTING : CREATE_ALWAYS, FILE_FLAG_WRITE_THROUGH, NULL); if (g_log != INVALID_HANDLE_VALUE) SetFilePointer(g_log, 0, NULL, FILE_END);
    }
    say("NTFS2FAT " VER ", Retro Driver Consortium. Windows %lu.%lu\n\n", (DWORD)LOBYTE(LOWORD(V)), (DWORD)HIBYTE(LOWORD(V)));
    if (resume) {
        if (!loadstate()) STOP(("%s holds no complete state of this program. If the power failed while the files were being copied, they are all still on their volume:\ndelete %s and start again.", g_copy, g_copy)) g_drv = (char)g_st.drive;
        memcpy(g_labelo, g_st.l.label, 11); for (g_labelo[11] = 0, i = 10; i >= 0 && g_labelo[i] == ' '; i--) g_labelo[i] = 0;
        { WCHAR w[8]; w[0] = '\\'; w[1] = '\\'; w[2] = '?'; w[3] = '\\'; w[4] = (WCHAR)g_drv; w[5] = ':'; w[6] = '\\'; w[7] = 0; a = GetFileAttributesW(w); g_long = a != 0xFFFFFFFFUL || !(LOBYTE(LOWORD(V)) == 3 && HIBYTE(LOWORD(V)) < 50); }
        if (g_st.stage == ST_COPYING) STOP(("The copy was not finished. Your files are still on %c:. Delete %s and start again.", g_drv, g_copy))
        if (!loadlist()) { say("The list of files in %s is damaged.\n", g_copy); finish(g_st.stage >= ST_WRITING ? 2 : 1); }
        if (g_st.stage == ST_DONE) { say("%c: was converted already.\n", g_drv); finish(0); }
        if (g_st.stage == ST_WRITTEN) { say("%c: was written; it is compared now.\n", g_drv); compare(); }
        { HANDLE h = vopen(g_drv, GENERIC_READ); PART p; int mine = 0, nt = 0; BYTE m[512];
          if (h == INVALID_HANDLE_VALUE || !part(h, &p) || p.start != g_st.start || p.len != g_st.length || !rd(h, 0, g_io, 512)) { say("Drive %c: is not the partition it was (Windows error %lu). Nothing is written.\n", g_drv, GetLastError()); finish(g_st.stage >= ST_WRITING ? 2 : 1); }
          marker(m); mine = !memcmp(g_io, m, 48); if (!mine) { fat_boot(&g_st.l, m); mine = !memcmp(g_io, m, 512); } nt = !memcmp(g_io + 3, "NTFS    ", 8) && !memcmp(g_io + 72, &g_st.ntserial, 4); CloseHandle(h);
          if (!mine && !nt) { say("Drive %c: holds something else now. Nothing is written. Your files are in %s.\n", g_drv, g_copy); finish(2); }
          if (nt) refuse();
          if (!verify()) { if (mine) { say("The copy is damaged. Nothing more is written.\n"); finish(2); } STOP(("The copy is damaged. Your files are still on %c:.", g_drv)) }
          if (!ask(mine)) { say("Answered No.\n"); if (mine) unfinished(); finish(1); }
          writing(mine); compare(); }
    }
    wsprintfA(r, "%c:\\", g_drv); d = GetDriveTypeA(r); if (d != DRIVE_FIXED && d != DRIVE_REMOVABLE) STOP(("%c: is no local disk.", g_drv))
    { WCHAR w[8], fw[32]; for (i = 0; i < 4; i++) w[i] = (WCHAR)r[i]; g_label[0] = fw[0] = 0; if (!GetVolumeInformationW(w, g_label, MAX_PATH, &serial, &a, &b, fw, 32)) STOP(("%c: cannot be read (Windows error %lu).", g_drv, GetLastError())) cpya(fs, oem(fw), 32); lstrcpyA(g_labelo, oem(g_label)); if (lstrcmpA(fs, "NTFS")) STOP(("%c: is %s, not NTFS.", g_drv, fs))
      w[0] = '\\'; w[1] = '\\'; w[2] = '?'; w[3] = '\\'; w[4] = (WCHAR)g_drv; w[5] = ':'; w[6] = '\\'; w[7] = 0; g_long = GetFileAttributesW(w) != 0xFFFFFFFFUL; }
    refuse(); looks(&sect, &g_st.ntserial, fmt);
    say("Step 1: looking at %c: \"%s\", %s, NTFS %s\n", g_drv, g_labelo, mb(g_st.length), fmt); walk(&g_l, 1);
    for (i = 1; (DWORD)i < g_l.n; i++) if (g_l.e[i].attr & FILE_ATTRIBUTE_DIRECTORY) dirs++; else files++;
    say("  %lu files, %lu folders, %s.\n", files, dirs, mb(total()));
    if (g_ncomp) say("  %lu are compressed: they need more room on FAT.\n", g_ncomp); if (g_nlink) say("  %lu have more than one name (hard links): each becomes a file of its own.\n", g_nlink); if (g_nstream) say("  %lu extra streams%s.\n", g_nstream, g_lose ? " will be lost (/LOSE)" : ""); if (g_nea) say("  %lu files with OS/2 attributes%s.\n", g_nea, g_lose ? ", they will be lost (/LOSE)" : "");
    if (g_bad) STOP(("%lu problems. FAT cannot hold these files as they are, or they cannot be read.%s", g_bad, (g_nstream || g_nea) && !g_lose ? " /LOSE lets extra streams and OS/2 attributes go." : ""))
    /* the new volume */
    if (!fat_names(&g_l, why)) STOP(("%s", why))
    g_old = LOBYTE(LOWORD(V)) < 5; g_st.l.serial = GetTickCount() ^ serial ^ 0x46415431UL; n = (DWORD)sect; if (sect > 0xFFFFFFFEUL) STOP(("The volume is too large."))
    if (type) i = fat_layout(&g_st.l, &g_l, n, type, why);
    else if (g_old) { type = 16; if (!(i = fat_layout(&g_st.l, &g_l, n, 16, why))) lstrcatA(why, " Windows before 2000 needs a driver for FAT32; with one, use /32."); }
    else { type = 32; if (!(i = fat_layout(&g_st.l, &g_l, n, 32, why))) i = fat_layout(&g_st.l, &g_l, n, type = 16, why); }
    if (!i) STOP(("%s", why))
    if (type == 32 && g_old) say("  FAT32: Windows before 2000 opens it only with a driver.\n");
    { int k = 0; const char *o = g_labelo; for (i = 0; i < 11; i++) g_st.l.label[i] = ' '; for (; *o && k < 11; o++) if ((BYTE)*o >= 32 && !strchr("*?/\\|.,;:+=[]<>\"", *o)) g_st.l.label[k++] = (BYTE)(*o >= 'a' && *o <= 'z' ? *o - 32 : *o); if (!k) memcpy(g_st.l.label, "NO NAME    ", 11); }
    { U64 e = (g_st.start + g_st.length) / 512; int far_ = e > 16450560UL; g_st.l.ptype = (BYTE)(type == 32 ? (far_ ? 0x0C : 0x0B) : (far_ ? 0x0E : 0x06)); if (type == 16 && g_old) g_st.l.ptype = 6; }
    say("  New volume: FAT%d, clusters of %lu bytes, %lu of %lu used.\n", type, g_st.l.spc * 512, g_st.l.used, g_st.l.nclu);
    if (look) { say("\nThis volume can be converted. "); finish(1); }
    /* room for the copy */
    wsprintfA(r, "%c:\\", g_copy[0]); if (!GetDiskFreeSpaceA(r, &a, &b, &d, &n)) STOP(("%s cannot be asked for its room (Windows error %lu).", r, GetLastError())) cl = a * b; fr = (U64)cl * d;
    for (need = 0, i = 1; (DWORD)i < g_l.n; i++) need += ((U64)g_l.e[i].size + cl - 1) / cl * cl;
    need += (U64)g_l.n * (sizeof(ENT) + 32 + 200) + g_l.nn * 4 + (U64)(files / 1000 + 8) * cl; need += need / 50 + 4194304UL;
    say("  The copy needs %s with a reserve; %s has %s.\n", mb(need), r, mb(fr)); if (fr < need) STOP(("Not enough room for the copy."))
    { RXH_CTX q; BYTE s[64]; DWORD t[4]; t[0] = GetTickCount(); t[1] = GetCurrentProcessId(); t[2] = serial; t[3] = g_st.l.serial; rxh_init(&q, RXH_SHA256); rxh_update(&q, (BYTE *)t, 16); { SYSTEMTIME y; GetSystemTime(&y); rxh_update(&q, (BYTE *)&y, sizeof y); } rxh_final(&q, s); memcpy(g_st.id, s, 16); }
    g_st.drive = g_drv; if (!savestate(ST_COPYING)) STOP(("%s cannot be written (Windows error %lu).", g_copy, GetLastError()))
    copyout(); listsum(g_st.listsha); if (!savelist()) STOP(("The list cannot be written to %s (Windows error %lu).", g_copy, GetLastError()))
    if (!verify()) STOP(("The copy is not right. Please check the disk of %s.", g_copy)) if (!loadlist()) STOP(("The list does not read back as it was written."))
    if (!savestate(ST_COPIED)) STOP(("The state cannot be written (Windows error %lu).", GetLastError()))
    if (only) { say("\nThe copy in %s is complete and compared (names: LIST.TXT).\nTo go on with the volume:  NTFS2FAT /RESUME %s\n", g_copy, g_copy); finish(1); }
    if (!ask(0)) { say("Answered No. The copy stays in %s.\n", g_copy); finish(1); }
    writing(0); compare();
    return 0;
}
