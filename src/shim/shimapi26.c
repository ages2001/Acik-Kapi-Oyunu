/*
 * shimapi26.c - RetroExtender shim: device-syntax paths ("\\?\C:\dir\file")
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Programs prefix a path with "\\?\" to hand it to the system unparsed
 * (Firefox does it for everything below its profile's "storage" directory).
 * Windows NT 4.0 and later understand the prefix.  Windows NT 3.1 does not -
 * measured there (src/test probe, GetFileAttributesW / CreateFileW):
 *
 *      "\\?\C:\REXT\GO.BAT"   error 53 (ERROR_BAD_NETPATH) after 3.5 seconds:
 *                             the name is taken for a share on a server "?"
 *      "\\.\C:\REXT\GO.BAT"   works
 *      "C:\REXT\GO.BAT"       works
 *
 * so on NT 3.x the path-taking file functions come here and get the prefix
 * removed first:
 *
 *      \\?\X:\...              ->  X:\...
 *      \\?\UNC\server\share\.. ->  \\server\share\..
 *      \\?\Volume{...}\..       ->  X:\..    (the names of shimapi213.c)
 *      \\?\anything else       ->  \\.\anything else
 *
 * A path without the prefix is passed on untouched, as is everything on a
 * host that knows the prefix.  rexsh_devpath() does the same for the other
 * batches that take paths (GetFileAttributesEx, FindFirstFileEx, ...).
 * GetFullPathName puts the prefix back in front of its result, as the real
 * function leaves it there.
 *
 *   kernel32  CreateFileW CreateFileA CreateDirectoryW CreateDirectoryA
 *             CreateDirectoryExW RemoveDirectoryW RemoveDirectoryA DeleteFileW
 *             DeleteFileA GetFileAttributesW GetFileAttributesA
 *             SetFileAttributesW SetFileAttributesA FindFirstFileW
 *             FindFirstFileA MoveFileW MoveFileA MoveFileExW MoveFileExA
 *             CopyFileW CopyFileA GetFullPathNameW GetDiskFreeSpaceW
 *             GetVolumeInformationW GetDriveTypeW SetCurrentDirectoryW
 *             GetTempFileNameW GetTempFileNameA
 *             ReadFile WriteFile (a NULL byte-count pointer, see below)
 *             ConnectNamedPipe CloseHandle (emulated completion ports; the
 *             named pipes of Windows 9x are in shimapi30.c)
 *             DeviceIoControl (at the end)
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#define REXSH_NO_DEVPATH
#include "shimhost.h"
#include "shimovl.h"
#include "rexlegacy.h"
#include "rexvol.h"
#include "rexkeep.h"
#include "rexftr.h"

#define REXAPI

/* 1 when this host needs the prefix removed (NT before 4.0; the 9x *W layer
 * REXUNI removes it itself) */
static int old26(void)
{
    DWORD v = GetVersion();
    return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 4;
}

static int pre26w(const WCHAR *p)
{ return p && p[0] == '\\' && p[1] == '\\' && p[2] == '?' && p[3] == '\\'; }
static int pre26a(const char *p)
{ return p && p[0] == '\\' && p[1] == '\\' && p[2] == '?' && p[3] == '\\'; }

const WCHAR *rexsh_lfn(const WCHAR *in, WCHAR *out, int cap, int create);    /* shimapi90.c: long names on NT 3.1 FAT */
const char *rexsh_lfn_a(const char *in, char *out, int cap, int create);
static const WCHAR *devpath0(const WCHAR *in, WCHAR *buf, int cap);
static const char *devpath0_a(const char *in, char *buf, int cap);
/* in: any path; out: the path this host can open (in itself, or buf) */
const WCHAR *rexsh_devpath(const WCHAR *in, WCHAR *buf, int cap) { return rexsh_lfn(devpath0(in, buf, cap), buf, cap, 0); }
const char *rexsh_devpath_a(const char *in, char *buf, int cap) { return rexsh_lfn_a(devpath0_a(in, buf, cap), buf, cap, 0); }
/* the same for a path the call creates (its last component gets a short name on NT 3.1 FAT) */
static const WCHAR *newpath26(const WCHAR *in, WCHAR *buf, int cap) { return rexsh_lfn(devpath0(in, buf, cap), buf, cap, 1); }
static const char *newpath26a(const char *in, char *buf, int cap) { return rexsh_lfn_a(devpath0_a(in, buf, cap), buf, cap, 1); }
/* a volume's name (shimapi213.c): "\\?\Volume{...}\dir" is "X:\dir", without
 * the backslash the volume itself, "\\.\X:" */
REXVOL_MATCH(WCHAR, vol26w)
REXVOL_MATCH(char, vol26a)
char rexsh_volletter(char c);                             /* shimapi213.c */
static int novol26(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 4; }       /* NT 4.0: knows the prefix, not the volumes' names */
static const WCHAR *devpath0(const WCHAR *in, WCHAR *buf, int cap)
{
    const WCHAR *r; int i = 0; char v;
    if (!pre26w(in) || (!old26() && !(novol26() && vol26w(in + 4)))) return in;
    r = in + 4;
    if ((v = vol26w(r)) != 0 && (v = rexsh_volletter(v)) == 0) {      /* a volume without a letter: by its device name */
        if (!old26()) return in;
        buf[i++] = '\\'; buf[i++] = '\\'; buf[i++] = '.'; buf[i++] = '\\';
    } else if (v) {
        r += REXVOL_LEN;
        if (!*r) { buf[i++] = '\\'; buf[i++] = '\\'; buf[i++] = '.'; buf[i++] = '\\'; }
        buf[i++] = (WCHAR)v; buf[i++] = ':';
    } else
    if ((r[0] == 'U' || r[0] == 'u') && (r[1] == 'N' || r[1] == 'n') && (r[2] == 'C' || r[2] == 'c') && r[3] == '\\') {
        buf[i++] = '\\'; r += 3;                         /* \\?\UNC\server -> \\server */
    } else if (!(r[0] && r[1] == ':')) {
        buf[i++] = '\\'; buf[i++] = '\\'; buf[i++] = '.'; buf[i++] = '\\';
    }
    while (*r && i < cap - 1) buf[i++] = *r++;
    buf[i] = 0;
    return buf;
}
static const char *devpath0_a(const char *in, char *buf, int cap)
{
    const char *r; int i = 0; char v;
    if (!pre26a(in) || (!old26() && !(GetVersion() & 0x80000000UL) && !(novol26() && vol26a(in + 4)))) return in;
    r = in + 4;
    if ((GetVersion() & 0x80000000UL) && !vol26a(r) && r[1] != ':' && rexl_strnicmp(r, "UNC\\", 4)) return in;      /* (a device interface: iface26) */
    if ((v = vol26a(r)) != 0 && (v = rexsh_volletter(v)) == 0) {
        if (!old26()) return in;
        buf[i++] = '\\'; buf[i++] = '\\'; buf[i++] = '.'; buf[i++] = '\\';
    } else if (v) {
        r += REXVOL_LEN;
        if (!*r) { buf[i++] = '\\'; buf[i++] = '\\'; buf[i++] = '.'; buf[i++] = '\\'; }
        buf[i++] = v; buf[i++] = ':';
    } else
    if ((r[0] == 'U' || r[0] == 'u') && (r[1] == 'N' || r[1] == 'n') && (r[2] == 'C' || r[2] == 'c') && r[3] == '\\') {
        buf[i++] = '\\'; r += 3;
    } else if (!(r[0] && r[1] == ':')) {
        buf[i++] = '\\'; buf[i++] = '\\'; buf[i++] = '.'; buf[i++] = '\\';
    }
    while (*r && i < cap - 1) buf[i++] = *r++;
    buf[i] = 0;
    return buf;
}

/* the long names of what is gone (NT 3.1's FAT, shimapi90.c; both keep the last
 * error).  check: the call that should have made it failed - only if it is not there */
void rexsh_lfn_gone(const WCHAR *p, int check);
void rexsh_lfn_recase(const WCHAR *p, const WCHAR *newpath);
int rexsh_lfn_emptied(const WCHAR *dir);
void rexsh_lfn_dirs(const WCHAR *p);
int rexsh_lfn_active(void);
static void gone26a(const char *p, int check)
{ WCHAR w[MAX_PATH * 2]; if (rexsh_lfn_active() && p && MultiByteToWideChar(CP_ACP, 0, p, -1, w, MAX_PATH * 2)) rexsh_lfn_gone(w, check); }
#define MADE26(r, p) (void)((r) ? 0 : (rexsh_lfn_gone(p, 1), 0))
#define MADE26A(r, p) (void)((r) ? 0 : (gone26a(p, 1), 0))

#define PW(n, p) WCHAR n[MAX_PATH * 2]; const WCHAR *n##_ = rexsh_devpath(p, n, MAX_PATH * 2)
#define PA(n, p) char n[MAX_PATH * 2]; const char *n##_ = rexsh_devpath_a(p, n, MAX_PATH * 2)
#define NW(n, p) WCHAR n[MAX_PATH * 2]; const WCHAR *n##_ = newpath26(p, n, MAX_PATH * 2)
#define NA(n, p) char n[MAX_PATH * 2]; const char *n##_ = newpath26a(p, n, MAX_PATH * 2)
#define OPENS26(d) ((d) == OPEN_EXISTING || (d) == TRUNCATE_EXISTING)
const WCHAR *rexsh_sysfile(const WCHAR *in, WCHAR *out);          /* shimapi140.c: tools of later Windows' system folder */
const char *rexsh_sysfile_a(const char *in, char *out);
#define READS26(acc) (!((acc) & (GENERIC_WRITE | GENERIC_ALL | DELETE)))
/* a file REX prepared in place: read and copied as it was before (shimapi167.c) */
const WCHAR *rexsh_orig_w(const WCHAR *p, WCHAR *out);
const char *rexsh_orig_a(const char *p, char *out);
void rexsh_orig_deleted(const WCHAR *p); int rexsh_own_deleted(const WCHAR *p);
void rexsh_orig_moved(const WCHAR *from, const WCHAR *to); void rexsh_orig_later(const WCHAR *p); void rexsh_orig_dirlater(const WCHAR *dir);
int rexsh_orig_emptied(const WCHAR *dir);
/* a Control Panel item in the system folder of NT 3.x (shimapi159.c) */
void rexsh_cpl_put(const WCHAR *p); void rexsh_cpl_put_a(const char *p); void rexsh_cpl_open(HANDLE h, const WCHAR *p); void rexsh_cpl_open_a(HANDLE h, const char *p);
int rexsh_cpl_closing(HANDLE h); void rexsh_cpl_closed(void); void rexsh_sys_before(const WCHAR *p); void rexsh_sys_before_a(const char *p);
int rexsh_osf_w(int op, const WCHAR *s, const WCHAR *d, DWORD fl); int WINAPI rex_RexOsFile(int op, const char *s, const char *d, DWORD fl); int rexsh_osf_new_w(const WCHAR *f, WCHAR *to); int rexsh_osf_new_a(const char *f, char *to);
void rexsh_osf_opened_w(HANDLE h, const WCHAR *f, const WCHAR *prg); void rexsh_osf_opened_a(HANDLE h, const char *f, const char *prg); int rexsh_osf_close(HANDLE h, BOOL *r); void rexsh_osf_ini(HANDLE h, const char *f); int rexsh_osf_gone_a(const char *f); int rexsh_osf_gone_w(const WCHAR *f);       /* shimapi460.c: Windows' own files */
int rexsh_sys_later(const WCHAR *p, const WCHAR *d);
#define ONLYREADS26(acc, fl) (READS26(acc) && !((acc) & (GENERIC_EXECUTE | FILE_WRITE_DATA | FILE_APPEND_DATA | FILE_WRITE_ATTRIBUTES | WRITE_DAC | WRITE_OWNER)) && !((fl) & (FILE_FLAG_DELETE_ON_CLOSE | FILE_FLAG_BACKUP_SEMANTICS)))

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
/* REX_FILETRACE=1 (rexftr.h): r is what the call answered, it goes on as it is */
int rexsh_ftr = 1;
ULONG_PTR rexsh_file_trace(const char *fn, const void *name, int wide, ULONG_PTR r)
{
    static int on; char b[MAX_PATH + 64], v[4]; int n = 0, i; DWORD e = GetLastError();
    if (!on) on = GetEnvironmentVariableA("REX_FILETRACE", v, sizeof v) > 0 ? 1 : -1;
    if (on < 0) { rexsh_ftr = 0; SetLastError(e); return r; }
    while (fn[n]) { b[n] = fn[n]; n++; }
    b[n++] = ' ';
    if (((ULONG_PTR)name >> 16) != 0) for (i = 0; i < MAX_PATH; i++) {
        WCHAR c = wide ? ((const WCHAR *)name)[i] : (WCHAR)(BYTE)((const char *)name)[i];
        if (!c) break;
        b[n++] = c < 256 ? (char)c : '?';
    }
    b[n] = 0; SetLastError(e); rexsh_trace("file", b, (DWORD)r, 0); SetLastError(e);
    return r;
}
/* "\\.\Global\NAME": the global namespace of the terminal-server sessions of
 * Windows 2000 and later; before, every device name is global - "\\.\NAME"
 * (Process Explorer's "\\.\Global\PROCEXP152": path not found on NT 3.1) */
static int global26(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 5; }
/* A .NET assembly with machine code in it, opened by the runtime: prepared
 * before it is read, and the original read (REXCORE, RexMixedImage).
 * b: the path as it was opened; h: open on it.  The handle to use; *did = 1:
 * it was such an assembly. */
static HANDLE mixed26(const WCHAR *b, HANDLE h, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD fl, int *did)
{
    typedef int (WINAPI *P)(const char *, int, char *); static P f; static int asked;
    BYTE q[1536]; DWORD n = 0, pe, va, i, ns, rs, e = GetLastError(); char a[MAX_PATH], o[MAX_PATH]; const BYTE *s; int k = lstrlenW(b), rex = 0; HANDLE h2;
    if (k < 8 || k >= MAX_PATH || (b[k - 1] | 32) != 'l' || (b[k - 2] | 32) != 'l' || (b[k - 3] | 32) != 'd' || b[k - 4] != '.' || b[1] != ':' ||
        !GetModuleHandleA("MSCOREE.DLL")) return h;                                           /* only DLLs, only in a .NET process */
    if (!ReadFile(h, q, sizeof q, &n, NULL)) n = 0;
    SetFilePointer(h, 0, NULL, FILE_BEGIN);
    SetLastError(e);
    if (n < 0x200 || q[0] != 'M' || q[1] != 'Z' || (pe = *(const DWORD *)(q + 0x3C)) > n - 0x100 || *(const DWORD *)(q + pe) != 0x4550UL) return h;
    if (*(const WORD *)(q + pe + 24) != 0x10B || *(const DWORD *)(q + pe + 24 + 92) < 15 || !(va = *(const DWORD *)(q + pe + 24 + 96 + 14 * 8))) return h;
    ns = *(const WORD *)(q + pe + 6); s = q + pe + 24 + *(const WORD *)(q + pe + 20);
    for (i = 0, rs = 0; i < ns && s + 40 * (i + 1) <= q + n; i++) {
        const DWORD *d = (const DWORD *)(s + 40 * i);
        if (!rexl_strnicmp((const char *)d, ".rex", 4)) rex = 1;
        if (va >= d[3] && va - d[3] < d[4]) rs = va - d[3] + d[5];                            /* where the CLR header is */
    }
    if (!rs) return h;
    {   DWORD cor[5]; n = 0;
        SetFilePointer(h, (LONG)rs, NULL, FILE_BEGIN);
        if (!ReadFile(h, cor, sizeof cor, &n, NULL)) n = 0;
        SetFilePointer(h, 0, NULL, FILE_BEGIN); SetLastError(e);
        if (n != sizeof cor || (cor[4] & 1)) return h;                                        /* IL only: the runtime loads it itself */
    }
    if (!asked) { HMODULE m = GetModuleHandleA("REXCORE.DLL"); if (m) f = (P)GetProcAddress(m, "RexMixedImage"); asked = 1; }
    if (!f || !WideCharToMultiByte(CP_ACP, 0, b, -1, a, MAX_PATH, NULL, NULL)) return h;
    CloseHandle(h); *did = 1;                            /* (it may be replaced now) */
    if (f(a, rex, o)) {
        h2 = CreateFileA(o, acc, share, sa, OPEN_EXISTING, fl, NULL);
        if (h2 != INVALID_HANDLE_VALUE) { rexsh_trace("a .NET assembly with machine code: the original is read", o, (DWORD)rex, 0); SetLastError(e); return h2; }
    }
    return CreateFileW(b, acc, share, sa, OPEN_EXISTING, fl, NULL);
}
/* a process that has opened a named pipe has done its start: REXCORE takes the
 * priority back that it gives a child of the same program (rexcore.c, RexStarted) */
static void pipe26(HANDLE h)
{
    typedef void (WINAPI *P)(void); static P f; static int asked; DWORD e = GetLastError();
    if (h == INVALID_HANDLE_VALUE) return;
    if (!asked) { HMODULE m = GetModuleHandleA("REXCORE.DLL"); if (m) f = (P)GetProcAddress(m, "RexStarted"); asked = 1; }
    if (f) f();
    SetLastError(e);
}
#define ISPIPE26(f) ((f) && (f)[0] == '\\' && (f)[1] == '\\' && (f)[2] == '.' && (f)[3] == '\\' && ((f)[4] | 32) == 'p' && \
                     ((f)[5] | 32) == 'i' && ((f)[6] | 32) == 'p' && ((f)[7] | 32) == 'e' && (f)[8] == '\\')
/* An open that touches no data (access 0, attributes only) takes no part in
 * sharing: neither what others allow nor what it allows itself counts.  NT 3.1
 * still asks what it allows - "sharing violation" for CreateFile(name, 0, 0, ...)
 * of a file somebody has open, 4176 cases of Wine's file test - so it allows
 * everything here. */
#define DATA26 (GENERIC_READ | GENERIC_WRITE | GENERIC_EXECUTE | GENERIC_ALL | 0x02000000UL | DELETE | FILE_READ_DATA | FILE_WRITE_DATA | FILE_APPEND_DATA | FILE_EXECUTE)
#define SHARE26(acc, share, disp, fl) (!((acc) & DATA26) && ((disp) == OPEN_EXISTING || (disp) == OPEN_ALWAYS) && !((fl) & FILE_FLAG_DELETE_ON_CLOSE) && (share) < 7 && old26() ? 7 : (share))
static int iface26(const char *f, DWORD acc, char *t, HANDLE *h);
static int ifaceW26(const WCHAR *f, DWORD acc, WCHAR *w, HANDLE *h)
{
    char a[330], t[64]; int i, r;
    if (!f || f[0] != '\\' || f[1] != '\\' || (f[2] != '?' && f[2] != '.')) return 0;
    for (i = 0; f[i] && i < 329; i++) a[i] = (char)(f[i] < 128 ? f[i] : '?');
    if (f[i]) return 0;
    a[i] = 0; r = iface26(a, acc, t, h);
    if (r == 1) for (i = 0; ; i++) { w[i] = (WCHAR)(BYTE)t[i]; if (!t[i]) break; }
    return r;
}
/* Later systems let every handle ask for its file's attributes; NT 3.1 gives
 * one that was opened to write exactly the rights of that: GetNamedPipeInfo and
 * GetFileInformationByHandle are refused (measured: a pipe's writing end has
 * 120116h, 120196h on later systems).  Not for the console's names, which are
 * no files. */
#define CON26(c) (((c)[0] | 32) == 'c' && ((c)[1] | 32) == 'o' && ((c)[2] | 32) == 'n')
#define ATTR26(acc, f) do { if ((acc) && !((acc) & (GENERIC_READ | GENERIC_ALL | FILE_READ_ATTRIBUTES)) && (f) && !CON26(f) && old26()) (acc) |= FILE_READ_ATTRIBUTES; } while (0)
HANDLE rexsh_pipe66_open(LPCWSTR name, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl, HANDLE tmpl); void rexsh_pipe66_closed(HANDLE h);     /* shimapi66.c */
static int is9x_26(void) { return (GetVersion() & 0x80000000UL) != 0; }
const WCHAR *rexsh_compfont(const WCHAR *asked, const WCHAR *real, WCHAR *out);          /* shimapi342.c: WPF's lists of fonts */
int rexsh_junc_w(const WCHAR *in, WCHAR *out, int cap, int self);
static HANDLE open26w(LPCWSTR f, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl, HANDLE tmpl)
{
    HANDLE h; WCHAR g26[MAX_PATH], i26[64], j26[MAX_PATH * 2]; int ri;
    if ((ri = ifaceW26(f, acc, i26, &h)) != 0) { if (ri == 2) return h; f = i26; }
    if ((fl & FILE_FLAG_BACKUP_SEMANTICS) && !(fl & 0x00200000UL) && rexsh_junc_w(f, j26, MAX_PATH * 2, 1)) f = j26;      /* the folder a junction stands for */
    if (ISPIPE26(f) && !is9x_26()) { ATTR26(acc, f); h = rexsh_pipe66_open(f, acc, share, sa, disp, fl, tmpl); pipe26(h); return h; }
    if ((acc & 0x40) && old26()) acc &= ~0x40UL;         /* FILE_DELETE_CHILD: NT 3.1's FAT refuses the whole call with "access denied" (Wine's file test) */
    share = SHARE26(acc, share, disp, fl); ATTR26(acc, f);
    if (f && f[0] == '\\' && f[1] == '\\' && f[2] == '.' && f[3] == '\\' && global26() &&
        (f[4] == 'G' || f[4] == 'g') && lstrlenW(f) < MAX_PATH) {
        static const WCHAR gl[] = L"global\\"; int i, ok = 1;
        for (i = 0; gl[i] && ok; i++) { WCHAR c = f[4 + i]; if (c >= 'A' && c <= 'Z') c = (WCHAR)(c + 32); ok = c == gl[i]; }
        if (ok) { g26[0] = g26[1] = '\\'; g26[2] = '.'; g26[3] = '\\'; lstrcpyW(g26 + 4, f + 11); f = g26; }
    }
    /* a read-only file cannot be opened to be deleted (NT 3.1 deletes it: Wine's file test) */
    if ((fl & FILE_FLAG_DELETE_ON_CLOSE) && old26()) { DWORD at; PW(ro, f); at = GetFileAttributesW(ro_); if (at != 0xFFFFFFFFUL && (at & FILE_ATTRIBUTE_READONLY)) { SetLastError(ERROR_ACCESS_DENIED); return INVALID_HANDLE_VALUE; } }
    if ((disp == CREATE_ALWAYS || disp == TRUNCATE_EXISTING || (disp != OPEN_EXISTING && rexsh_osf_gone_w(f))) && (acc & (GENERIC_WRITE | GENERIC_ALL | FILE_WRITE_DATA))) {
        WCHAR o26[MAX_PATH]; NW(c, f);
        if (rexsh_osf_new_w(c_, o26)) { h = CreateFileW(o26, acc, share, sa, CREATE_ALWAYS, fl, tmpl); rexsh_osf_opened_w(h, c_, o26); if (h != INVALID_HANDLE_VALUE) SetLastError(disp == CREATE_ALWAYS ? ERROR_ALREADY_EXISTS : 0); return h; }
    }
    if (!OPENS26(disp)) { NW(c, f); rexsh_sys_before(c_); h = CreateFileW(c_, acc, share, sa, disp, fl, tmpl); MADE26(h != INVALID_HANDLE_VALUE, c_); rexsh_cpl_open(h, c_); }
    else {
        PW(b, f);
        WCHAR cf26[MAX_PATH]; const WCHAR *cf;
        if (READS26(acc)) b_ = rexsh_sysfile(b_, b);
        if (acc == GENERIC_READ && disp == OPEN_EXISTING && (cf = rexsh_compfont(f, b_, cf26)) != NULL) b_ = cf;
        h = INVALID_HANDLE_VALUE;
        if (disp == OPEN_EXISTING && ONLYREADS26(acc, fl) && old26()) {
            WCHAR o26[MAX_PATH * 2]; const WCHAR *q; int did = 0;
            if (acc == GENERIC_READ && GetModuleHandleA("MSCOREE.DLL") && (h = CreateFileW(b_, acc, share, sa, disp, fl, tmpl)) != INVALID_HANDLE_VALUE) h = mixed26(b_, h, acc, share, sa, fl, &did);
            if (!did && ((q = rexsh_orig_w(b_, o26)) != b_ || h == INVALID_HANDLE_VALUE)) { if (h != INVALID_HANDLE_VALUE) CloseHandle(h); h = CreateFileW(q, acc, share, sa, disp, fl, tmpl); }
        } else h = CreateFileW(b_, acc, share, sa, disp, fl, tmpl);
    }
    if (ISPIPE26(f)) pipe26(h);
    if (h == INVALID_HANDLE_VALUE && GetLastError() == ERROR_PATH_NOT_FOUND) {   /* REX_TRACE: a folder that is not there */
        char a[300]; DWORD e = GetLastError();
        a[0] = 0; if (f) WideCharToMultiByte(CP_ACP, 0, f, -1, a, sizeof a, NULL, NULL);
        rexsh_trace("CreateFileW: path not found", a, disp, acc);
        SetLastError(e);
    }
    return h;
}
int rexsh_p9_name(const char *full);                                             /* shimapi30.c: named pipes on Windows 9x */
HANDLE rexsh_p9_open(LPCSTR name, DWORD acc, LPSECURITY_ATTRIBUTES sa, DWORD fl);
extern LONG g_dk245n;                                                         /* shimapi245.c: disks as devices on 9x */
int rexsh_dk9_open(const char *f, DWORD acc, HANDLE *h); void rexsh_dk9_volume(HANDLE h, char letter, DWORD acc); void rexsh_dk9_close(HANDLE h);
int rexsh_dk9_rw(HANDLE h, void *b, DWORD n, DWORD *got, OVERLAPPED *ov, int write, BOOL *r); int rexsh_dk9_seek(HANDLE h, LONGLONG off, DWORD how, LONGLONG *now, BOOL *r);
int rexsh_dk9_ctl(HANDLE h, DWORD code, const void *in, DWORD ni, BYTE *out, DWORD no, DWORD *ret, BOOL *r);
static int vol9_name(const char *f);
static HANDLE vol9_open(char letter);
int rexsh_d9_open(LPCSTR name, DWORD acc, DWORD disp, DWORD fl, LPSECURITY_ATTRIBUTES sa, HANDLE *out);   /* shimapi32.c */
int rexsh_d9_is(HANDLE h);
void rexsh_d9_closed(HANDLE h);
/* \\.\PhysicalDriveN without a medium: NT 4.0 puts "The drive is not ready for use; its door may be open" on the screen
 * (USBNT's places for sticks; a program that tries the first eight disks gets it five times), later systems say nothing. */
#define PHYS26(f) ((f) && (f)[0] == '\\' && (f)[1] == '\\' && (f)[2] == '.' && (f)[3] == '\\' && ((f)[4] | 32) == 'p' && ((f)[5] | 32) == 'h' && ((f)[6] | 32) == 'y' && ((f)[7] | 32) == 's')
#define QUIET26(call) { HANDLE h; UINT m = SetErrorMode(SEM_FAILCRITICALERRORS); DWORD e; SetErrorMode(m | SEM_FAILCRITICALERRORS); h = call; e = GetLastError(); SetErrorMode(m); SetLastError(e); return h; }
const WCHAR *rexsh_pipename_w(const WCHAR *n, WCHAR *buf); const char *rexsh_pipename_a(const char *n, char *buf);        /* shimapi194.c: "\\\\?\\pipe\\..." */
/* ---- a program that is to vanish after it has run (Windows NT 3.1) ----
 * An uninstaller cannot delete itself: it makes a copy of itself in the temporary folder, opens that with
 * FILE_FLAG_DELETE_ON_CLOSE (often a handle its child inherits), and starts it; the file goes with the last handle.  On NT 3.1's
 * FAT the file is as good as deleted from that moment: nobody can open it again, and it does not start (InstallShield's
 * LaunchSetup: "Set5.tmp").  So the flag stays away for such a handle, and the file is deleted when the handle is closed; one
 * that runs then, at the next start of the system. */
typedef struct DEL26 { struct DEL26 *next; HANDLE h; WCHAR f[1]; } DEL26;
static DEL26 *g_del26;
static CRITICAL_SECTION g_dcs26; static long volatile g_dcsi26;
static void dlock26(void) { rexl_cs_once(&g_dcsi26, &g_dcs26); EnterCriticalSection(&g_dcs26); }
static int inherit26(DWORD fl, LPSECURITY_ATTRIBUTES sa, DWORD disp)
{
    DWORD v = GetVersion();
    return (fl & FILE_FLAG_DELETE_ON_CLOSE) && ((sa && sa->bInheritHandle) || disp == OPEN_EXISTING) && !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3 && HIBYTE(LOWORD(v)) < 50;
}
/* a handle that asks for no access keeps the file from being prepared (REXLDR puts another one in its place, and on NT 3.1's
 * FAT the name of an open file stays taken): one of NUL's does as well */
static HANDLE apart26(HANDLE h, DWORD acc, LPSECURITY_ATTRIBUTES sa)
{
    HANDLE n;
    if (h == INVALID_HANDLE_VALUE || (acc & ~(DWORD)(SYNCHRONIZE | DELETE))) return h;
    n = CreateFileA("NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, sa, OPEN_EXISTING, 0, NULL);
    if (n == INVALID_HANDLE_VALUE) return h;
    (CloseHandle)(h);
    return n;
}
static void gone26(const WCHAR *f)
{
    DWORD e = GetLastError();
    if (!DeleteFileW(f)) MoveFileExW(f, NULL, 4 /* MOVEFILE_DELAY_UNTIL_REBOOT */);
    rexsh_lfn_gone(f, 1); SetLastError(e);
}
static void noted26(HANDLE h, const WCHAR *f)
{
    WCHAR full[MAX_PATH], sh[MAX_PATH * 2], *fp; const WCHAR *q; DEL26 *d; DWORD e = GetLastError();
    if (h == INVALID_HANDLE_VALUE || !f) return;
    q = rexsh_lfn(f, sh, MAX_PATH * 2, 0);
    if (GetFullPathNameW(q, MAX_PATH, full, &fp) && (d = (DEL26 *)HeapAlloc(GetProcessHeap(), 0, sizeof *d + lstrlenW(full) * sizeof(WCHAR))) != NULL) {
        d->h = h; lstrcpyW(d->f, full); dlock26(); d->next = g_del26; g_del26 = d; LeaveCriticalSection(&g_dcs26);
    }
    SetLastError(e);
}
static DEL26 *taken26(HANDLE h)                           /* the one this handle keeps, out of the list */
{
    DEL26 **p, *d = NULL;
    if (!g_del26) return NULL;
    dlock26();
    for (p = &g_del26; *p; p = &(*p)->next) if ((*p)->h == h) { d = *p; *p = d->next; break; }
    LeaveCriticalSection(&g_dcs26);
    return d;
}
void rexsh_selfdel_exit(void) { DEL26 *d; for (d = g_del26; d; d = d->next) { (CloseHandle)(d->h); gone26(d->f); } g_del26 = NULL; }
/* A file opened for appending only (FILE_APPEND_DATA without FILE_WRITE_DATA):
 * every write goes to its end.  Windows NT 3.1 writes where the position is
 * (measured, src/test/apndtst.c: two programs, or two starts of one, wrote over
 * each other's lines in the log files of Chromium programs).  Such handles are
 * kept here, and WriteFile gives "the end" as the place - the file system's own
 * way (FILE_WRITE_TO_END_OF_FILE), so that writers do not come between. */
#define APN26 64
static HANDLE g_ap26[APN26]; static LONG g_nap26;
static int appends26(HANDLE h) { int i; if (g_nap26 > 0) for (i = 0; i < APN26; i++) if (g_ap26[i] == h) return 1; return 0; }
static void ap26_add(HANDLE h) { int i; for (i = 0; i < APN26; i++) if (!g_ap26[i] && !InterlockedExchange((LONG *)&g_ap26[i], (LONG)(LONG_PTR)h)) { InterlockedIncrement(&g_nap26); return; } }
static void ap26_drop(HANDLE h) { int i; if (g_nap26 > 0) for (i = 0; i < APN26; i++) if (g_ap26[i] == h) { g_ap26[i] = NULL; InterlockedDecrement(&g_nap26); } }
void rexsh_append_dup(HANDLE from, HANDLE to) { if (to && appends26(from)) ap26_add(to); }                     /* shimapi222.c */
static HANDLE new26(HANDLE h, DWORD acc)
{
    if (h == INVALID_HANDLE_VALUE || !old26()) return h;
    ap26_drop(h);                                          /* (the number of one that was closed behind our back) */
    if ((acc & FILE_APPEND_DATA) && !(acc & (FILE_WRITE_DATA | GENERIC_WRITE | GENERIC_ALL)) && GetFileType(h) == FILE_TYPE_DISK) ap26_add(h);
    return h;
}
static HANDLE cfw26(LPCWSTR f, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl, HANDLE tmpl);
static HANDLE cfa26(LPCSTR f, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl, HANDLE tmpl);
/* a volume opened to ask something: a handle that does not empty its cache (shimapi492.c) */
HANDLE rexsh_vol_open(char d, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl); HANDLE rexsh_vol_real(HANDLE h); int rexsh_vol_lazy(HANDLE h); void rexsh_vol_close(HANDLE h); int rexsh_vol_pos(HANDLE h, HANDLE real, int back); HANDLE rexsh_vol_note(HANDLE h, char d, DWORD acc);
#define VOL26(f) ((f) && (f)[0] == '\\' && (f)[1] == '\\' && ((f)[2] == '.' || (f)[2] == '?') && (f)[3] == '\\' && (((f)[4] | 32) >= 'a' && ((f)[4] | 32) <= 'z') && (f)[5] == ':' && !(f)[6])
REXAPI HANDLE WINAPI rex_CreateFileW(LPCWSTR f, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl, HANDLE tmpl)
{ DWORD e; HANDLE h = cfw26(f, acc, share, sa, disp, fl, tmpl); e = GetLastError(); new26(h, acc); SetLastError(e); return h; }
REXAPI HANDLE WINAPI rex_CreateFileA(LPCSTR f, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl, HANDLE tmpl)
{ DWORD e; HANDLE h = cfa26(f, acc, share, sa, disp, fl, tmpl); e = GetLastError(); new26(h, acc); if (acc & (GENERIC_WRITE | GENERIC_ALL | FILE_WRITE_DATA)) rexsh_osf_ini(h, f); SetLastError(e); return h; }
static HANDLE cfw26(LPCWSTR f, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl, HANDLE tmpl)
{
    WCHAR pb[MAX_PATH]; f = rexsh_pipename_w(f, pb);
    if (inherit26(fl, sa, disp)) { HANDLE h = open26w(f, acc, share, sa, disp, fl & ~FILE_FLAG_DELETE_ON_CLOSE, tmpl); h = apart26(h, acc, sa); noted26(h, f); return h; }
    if (VOL26(f)) { HANDLE v = rexsh_vol_open((char)f[4], acc, share, sa, disp, fl); if (v) return v; return rexsh_vol_note(open26w(f, acc, share, sa, disp, fl, tmpl), (char)f[4], acc); }
    if (PHYS26(f)) QUIET26(rexsh_vol_note(open26w(f, acc, share, sa, disp, fl, tmpl), (lstrlenW)(f) == 18 && f[17] >= '0' && f[17] <= '9' ? (char)f[17] : 0, acc))
    return open26w(f, acc, share, sa, disp, fl, tmpl);
}
static HANDLE open26a(LPCSTR f, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl, HANDLE tmpl)
{
    char g26[MAX_PATH], i26[64]; int ri; HANDLE hi26;
    if ((ri = iface26(f, acc, i26, &hi26)) != 0) { if (ri == 2) return hi26; f = i26; }
    if (f && is9x_26() && pre26a(f) && vol26a(f + 4) && !f[4 + REXVOL_LEN]) f = devpath0_a(f, i26, sizeof i26);      /* a volume's name: "\\.\X:" */
    if (ISPIPE26(f) && !is9x_26()) { WCHAR w[MAX_PATH]; if (MultiByteToWideChar(CP_ACP, 0, f, -1, w, MAX_PATH)) return rex_CreateFileW(w, acc, share, sa, disp, fl, tmpl); }
    if ((acc & 0x40) && old26()) acc &= ~0x40UL;         /* (see the W form) */
    share = SHARE26(acc, share, disp, fl); ATTR26(acc, f);
    if (f && f[0] == '\\' && f[1] == '\\' && f[2] == '.' && f[3] == '\\' && global26() &&
        !rexl_strnicmp(f + 4, "Global\\", 7) && lstrlenA(f) < MAX_PATH) {
        g26[0] = g26[1] = '\\'; g26[2] = '.'; g26[3] = '\\'; lstrcpyA(g26 + 4, f + 11); f = g26;
    }
    {
    PA(b, f);
    if ((fl & FILE_FLAG_DELETE_ON_CLOSE) && old26()) { DWORD at = GetFileAttributesA(b_); if (at != 0xFFFFFFFFUL && (at & FILE_ATTRIBUTE_READONLY)) { SetLastError(ERROR_ACCESS_DENIED); return INVALID_HANDLE_VALUE; } }     /* (see CreateFileW) */
    if (f && f[0] == '\\' && (GetVersion() & 0x80000000UL)) {       /* Windows 9x: what it has no device for */
        if (rexsh_p9_name(f)) return rexsh_p9_open(f, acc, sa, fl);  /* "\\.\pipe\name" */
        {   HANDLE dh;
            if (rexsh_dk9_open(f, acc, &dh)) return dh;              /* "\\.\PhysicalDriveN" */
            if (vol9_name(f)) {                                      /* "\\.\X:" */
                dh = vol9_open(f[4]);
                if (dh != INVALID_HANDLE_VALUE) { rexsh_dk9_volume(dh, f[4], acc); SetLastError(0); }
                return dh;
            }
        }
    }
    if ((fl & FILE_FLAG_BACKUP_SEMANTICS) && (GetVersion() & 0x80000000UL)) {   /* Windows 9x: a directory (shimapi32.c) */
        HANDLE d;
        if (rexsh_d9_open(b_, acc, disp, fl, sa, &d)) return d;
    }
    if ((disp == CREATE_ALWAYS || disp == TRUNCATE_EXISTING || (disp != OPEN_EXISTING && rexsh_osf_gone_a(f))) && (acc & (GENERIC_WRITE | GENERIC_ALL | FILE_WRITE_DATA))) {
        char o26[MAX_PATH]; HANDLE h; NA(c, f);
        if (rexsh_osf_new_a(c_, o26)) { h = CreateFileA(o26, acc, share, sa, CREATE_ALWAYS, fl, tmpl); rexsh_osf_opened_a(h, c_, o26); if (h != INVALID_HANDLE_VALUE) SetLastError(disp == CREATE_ALWAYS ? ERROR_ALREADY_EXISTS : 0); return h; }
    }
    if (!OPENS26(disp)) { HANDLE h; NA(c, f); rexsh_sys_before_a(c_); h = CreateFileA(c_, acc, share, sa, disp, fl, tmpl); MADE26A(h != INVALID_HANDLE_VALUE, c_); rexsh_cpl_open_a(h, c_); return h; }
    if (READS26(acc)) b_ = rexsh_sysfile_a(b_, b);
    if (disp == OPEN_EXISTING && ONLYREADS26(acc, fl) && old26()) { char o26[MAX_PATH * 2]; return CreateFileA(rexsh_orig_a(b_, o26), acc, share, sa, disp, fl, tmpl); }
    {   HANDLE h = CreateFileA(b_, acc, share, sa, disp, fl, tmpl);
        if (ISPIPE26(f)) pipe26(h);
        return h;
    }
    }
}
static HANDLE cfa26(LPCSTR f, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl, HANDLE tmpl)
{
    char pb[MAX_PATH]; f = rexsh_pipename_a(f, pb);
    if (inherit26(fl, sa, disp) && f) {
        HANDLE h = apart26(open26a(f, acc, share, sa, disp, fl & ~FILE_FLAG_DELETE_ON_CLOSE, tmpl), acc, sa); WCHAR w[MAX_PATH];
        if (MultiByteToWideChar(CP_ACP, 0, f, -1, w, MAX_PATH)) noted26(h, w);
        return h;
    }
    if (VOL26(f)) { HANDLE v = rexsh_vol_open(f[4], acc, share, sa, disp, fl); if (v) return v; return rexsh_vol_note(open26a(f, acc, share, sa, disp, fl, tmpl), (char)f[4], acc); }
    if (PHYS26(f)) QUIET26(rexsh_vol_note(open26a(f, acc, share, sa, disp, fl, tmpl), (lstrlenA)(f) == 18 && f[17] >= '0' && f[17] <= '9' ? (char)f[17] : 0, acc))
    return open26a(f, acc, share, sa, disp, fl, tmpl);
}

REXAPI BOOL WINAPI rex_CreateDirectoryW(LPCWSTR d, LPSECURITY_ATTRIBUTES sa) { BOOL r; NW(b, d); r = CreateDirectoryW(b_, sa); MADE26(r, b_); return r; }
REXAPI BOOL WINAPI rex_CreateDirectoryA(LPCSTR d, LPSECURITY_ATTRIBUTES sa) { BOOL r; NA(b, d); r = CreateDirectoryA(b_, sa); MADE26A(r, b_); return r; }
REXAPI BOOL WINAPI rex_CreateDirectoryExW(LPCWSTR t, LPCWSTR d, LPSECURITY_ATTRIBUTES sa)
{ BOOL r; PW(a, t); NW(b, d); r = CreateDirectoryExW(a_, b_, sa); MADE26(r, b_); return r; }
/* a folder whose files are all gone still holds the list of their long names */
static int release26(const WCHAR *dir);
static BOOL rmdir26(const WCHAR *p)
{
    BOOL r = RemoveDirectoryW(p);
    if (!r && old26() && GetLastError() == ERROR_SHARING_VIOLATION && release26(p)) r = RemoveDirectoryW(p);
    if (!r && rexsh_lfn_active()) { DWORD e = GetLastError(); if (rexsh_lfn_emptied(p)) r = RemoveDirectoryW(p); else SetLastError(e); }
    if (!r && GetLastError() == ERROR_DIR_NOT_EMPTY) { if (rexsh_orig_emptied(p)) r = RemoveDirectoryW(p); else SetLastError(ERROR_DIR_NOT_EMPTY); }
    if (r) { rexsh_lfn_gone(p, 0); rexsh_lfn_dirs(NULL); }
    return r;
}
/* folders that are junctions (shimjunc.c) */
int rexsh_junc_w(const WCHAR *in, WCHAR *out, int cap, int self); int rexsh_junc_a(const char *in, char *out, int cap, int self);
int rexsh_junc_is(const WCHAR *in); int rexsh_junc_is_a(const char *in); void rexsh_junc_gone(const WCHAR *p); void rexsh_junc_moved(const WCHAR *from, const WCHAR *to);
int rexsh_junc_ctl(HANDLE h, DWORD code, const void *in, DWORD ni, void *out, DWORD no, DWORD *ret);
void rexsh_junc_first(HANDLE h, const WCHAR *pat, const WCHAR *name, const char *an, DWORD *at, DWORD *res);
void rexsh_junc_next(HANDLE h, const WCHAR *name, const char *an, DWORD *at, DWORD *res); void rexsh_junc_closed(HANDLE h);
static BOOL unlinked26(BOOL r, const WCHAR *w, const char *a, int link)
{
    WCHAR b[MAX_PATH * 2];
    if (r && link) { DWORD e = GetLastError(); if (a && MultiByteToWideChar(CP_ACP, 0, a, -1, b, MAX_PATH * 2)) w = b; if (w) rexsh_junc_gone(w); SetLastError(e); }
    return r;
}
static BOOL relinked26(BOOL r, const WCHAR *a, const WCHAR *b, int link) { if (r && link && b) rexsh_junc_moved(a, b); return r; }
void rexsh_group_deleted_w(const WCHAR *dir);                              /* shimapi51.c */
REXAPI DWORD WINAPI rex_GetLongPathNameW(LPCWSTR s, LPWSTR l, DWORD n);
/* a folder's whole name, asked before it goes: a relative or an 8.3 one says nothing about whose it was */
static void whole26(const WCHAR *d, WCHAR *w)
{
    WCHAR f[MAX_PATH], *x; DWORD n;
    w[0] = 0; if (!d || !d[0] || !old26()) return;
    n = GetFullPathNameW(d, MAX_PATH, f, &x); if (!n || n >= MAX_PATH) return;
    n = rex_GetLongPathNameW(f, w, MAX_PATH); if (!n || n >= MAX_PATH) lstrcpyW(w, f);
}
static BOOL gonedir26(BOOL r, const WCHAR *o) { if (r && o[0]) { DWORD e = GetLastError(); rexsh_group_deleted_w(o); SetLastError(e); } return r; }
REXAPI BOOL WINAPI rex_RemoveDirectoryW(LPCWSTR d)
{
    int l = rexsh_junc_is(d); WCHAR o[MAX_PATH]; PW(b, d);
    whole26(b_, o);
    return gonedir26(unlinked26(rmdir26(b_), d, NULL, l), o);
}
REXAPI BOOL WINAPI rex_RemoveDirectoryA(LPCSTR d)
{
    WCHAR w[MAX_PATH * 2], o[MAX_PATH]; int l = rexsh_junc_is_a(d); PA(b, d); BOOL r;
    if (!b_ || !MultiByteToWideChar(CP_ACP, 0, b_, -1, w, MAX_PATH * 2)) w[0] = 0;
    whole26(w, o);
    r = unlinked26(w[0] ? rmdir26(w) : RemoveDirectoryA(b_), NULL, d, l);
    return gonedir26(r, o);
}
void rexsh_link_deleted_w(const WCHAR *file);                              /* shimapi51.c */
REXAPI BOOL WINAPI rex_DeleteFileW(LPCWSTR f)
{
    BOOL r; PW(b, f);
    if (rexsh_osf_w(3, b_, NULL, 0)) return TRUE;
    rexsh_sys_before(b_);
    r = DeleteFileW(b_);
    if (!r && rexsh_own_deleted(b_)) r = TRUE;
    if (r && b_) rexsh_orig_deleted(b_);
    if (r) rexsh_lfn_gone(b_, 0);
    if (f) { DWORD e = GetLastError(); rexsh_link_deleted_w(f); SetLastError(e); }
    return r;
}
REXAPI BOOL WINAPI rex_DeleteFileA(LPCSTR f)
{
    BOOL r; PA(b, f);
    if (rex_RexOsFile(3, b_, NULL, 0)) return TRUE;
    rexsh_sys_before_a(b_);
    r = DeleteFileA(b_);
    if (!r && b_) { DWORD e = GetLastError(); WCHAR w[MAX_PATH * 2]; if (MultiByteToWideChar(CP_ACP, 0, b_, -1, w, MAX_PATH * 2)) { SetLastError(e); if (rexsh_own_deleted(w)) r = TRUE; } SetLastError(e); }
    if (r && b_) { WCHAR w[MAX_PATH * 2]; if (MultiByteToWideChar(CP_ACP, 0, b_, -1, w, MAX_PATH * 2)) rexsh_orig_deleted(w); }
    if (r) gone26a(b_, 0);
    if (f) {
        WCHAR w[MAX_PATH]; DWORD e = GetLastError();
        if (MultiByteToWideChar(CP_ACP, 0, f, -1, w, MAX_PATH)) rexsh_link_deleted_w(w);
        SetLastError(e);
    }
    return r;
}
static DWORD linkat26(DWORD a, int l) { return a != 0xFFFFFFFFUL && l ? a | 0x400 /* FILE_ATTRIBUTE_REPARSE_POINT */ : a; }
REXAPI DWORD WINAPI rex_GetFileAttributesW(LPCWSTR f) { int l = rexsh_junc_is(f); PW(b, f); return linkat26(GetFileAttributesW(rexsh_sysfile(b_, b)), l); }
REXAPI DWORD WINAPI rex_GetFileAttributesA(LPCSTR f) { int l = rexsh_junc_is_a(f); PA(b, f); return linkat26(GetFileAttributesA(rexsh_sysfile_a(b_, b)), l); }
REXAPI BOOL WINAPI rex_SetFileAttributesW(LPCWSTR f, DWORD a) { PW(b, f); return SetFileAttributesW(b_, a); }
REXAPI BOOL WINAPI rex_SetFileAttributesA(LPCSTR f, DWORD a) { PA(b, f); return SetFileAttributesA(b_, a); }
HANDLE rexsh_lfn_first(const WCHAR *pattern, HANDLE h, WIN32_FIND_DATAW *fd, const WCHAR *pat);    /* shimapi90.c */
const WCHAR *rexsh_lfn_pattern(const WCHAR *in, const WCHAR *asked, WCHAR *out, WCHAR *pat);
int rexsh_lfn_next(HANDLE h, WIN32_FIND_DATAW *fd);
void rexsh_lfn_closed(HANDLE h);
int rexsh_lfn_active(void);
/* A search on FAT meets a file again when it was written anew behind the place
 * the search has reached - and REX does that to every DLL a program loads for
 * the first time (measured on NT 3.1: Winamp looks for *.W5S and loads each
 * file it finds; it found all of them twice, had every part twice and ended
 * when it took them down).  NTFS and the buffered searches of later systems do
 * not show this.  Each search remembers the names it has given. */
typedef struct SEEN26 { struct SEEN26 *next; HANDLE h; DWORD *k; int n, cap;  WCHAR dir[MAX_PATH]; } SEEN26;
static int put26(SEEN26 *s, DWORD a, DWORD b)                    /* 1: it was there */
{
    int i = (int)(a & (DWORD)(s->cap - 1));
    while (s->k[2 * i] || s->k[2 * i + 1]) { if (s->k[2 * i] == a && s->k[2 * i + 1] == b) return 1; i = (i + 1) & (s->cap - 1); }
    s->k[2 * i] = a; s->k[2 * i + 1] = b; s->n++;
    return 0;
}
/* the name of a found file (exactly one of w, a); first: a new search with this pattern.  1: given already */
/* the folder a search looks through, as a whole name without a '\' at its end */
static void whole2_26(const WCHAR *in, WCHAR *out)
{
    WCHAR *x; DWORD n = GetFullPathNameW(in, MAX_PATH, out, &x);
    if (!n || n >= MAX_PATH) { out[0] = 0; return; }
    while (n > 3 && out[n - 1] == '\\') out[--n] = 0;
}
static void dir26(const WCHAR *pw, const char *pa, WCHAR *out)
{
    WCHAR b[MAX_PATH * 2]; int i, k = 0;
    out[0] = 0;
    if (pw) { if (lstrlenW(pw) >= MAX_PATH * 2) return; lstrcpyW(b, pw); } else if (!pa || !MultiByteToWideChar(CP_ACP, 0, pa, -1, b, MAX_PATH * 2)) return;
    for (i = 0; b[i]; i++) if (b[i] == '\\' || b[i] == ':') k = i + 1;
    b[k] = 0; whole2_26(k ? b : L".", out);
}
/* Windows NT 3.x does not remove a folder this program is still searching (error 32: FindFirstFile opens it without
 * FILE_SHARE_DELETE; NT 4.0 and later let it go).  Set-ups made with WiX clear their folder that way, closing the search
 * at the very end: Python's left both of its in %TEMP%.  The search gets another handle to close instead of the folder's;
 * what it has read already is still given out.  1: there was one */
static SEEN26 *g_seen26; static CRITICAL_SECTION g_cs26; static LONG volatile g_ci26;
static int release26(const WCHAR *dir)
{
#ifndef _WIN64
    typedef LONG (WINAPI *Q)(HANDLE, PVOID, PVOID, ULONG, int); Q q = (Q)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQueryInformationFile");
    SEEN26 *s; WCHAR w[MAX_PATH]; int n = 0; DWORD e = GetLastError(); HANDLE ev;
    whole2_26(dir, w);
    if (w[0] && q) {
        rexl_cs_once(&g_ci26, &g_cs26); EnterCriticalSection(&g_cs26);
        for (s = g_seen26; s; s = s->next) {
            HANDLE *f = (HANDLE *)s->h; ULONG io[2], st[6];                    /* (its first word is the folder's handle: checked) */
            if (lstrcmpiW(s->dir, w) || IsBadReadPtr(f, 4) || q(*f, io, st, 24, 5 /* FileStandardInformation */) < 0 || !((BYTE *)st)[21] /* Directory */) continue;
            if ((ev = CreateEventA(NULL, TRUE, FALSE, NULL)) != NULL) { HANDLE o = *f; *f = ev; CloseHandle(o); s->dir[0] = 0; n = 1; }
        }
        LeaveCriticalSection(&g_cs26);
    }
    SetLastError(e);
    return n;
#else
    (void)dir; return 0;
#endif
}
static int seen26(HANDLE h, const WCHAR *w, const char *a, const WCHAR *pw, const char *pa)
{
    SEEN26 *s; DWORD x = 5381, y = 0x811C9DC5UL, e = GetLastError(); int i, r = 0, c;
    if (!old26() || h == INVALID_HANDLE_VALUE) return 0;
    if (pw || pa) { for (i = 0; (c = pw ? pw[i] : (BYTE)pa[i]) != 0 && c != '*' && c != '?'; i++) ; if (!c) return 0; }        /* one name: one answer */
    for (i = 0; (c = w ? w[i] : (BYTE)a[i]) != 0; i++) { if (c >= 'a' && c <= 'z') c -= 32; x = x * 33 + (DWORD)c; y = (y ^ (DWORD)c) * 16777619UL; }
    if (!x && !y) y = 1;
    rexl_cs_once(&g_ci26, &g_cs26); EnterCriticalSection(&g_cs26);
    for (s = g_seen26; s && s->h != h; s = s->next) ;
    if (!s && (pw || pa) && (s = (SEEN26 *)HeapAlloc(GetProcessHeap(), 0, sizeof *s)) != NULL) {
        s->h = h; s->n = 0; s->cap = 64; s->k = (DWORD *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 64 * 8);
        if (s->k) { dir26(pw, pa, s->dir); s->next = g_seen26; g_seen26 = s; } else { HeapFree(GetProcessHeap(), 0, s); s = NULL; }
    }
    if (s) {
        if (s->n * 2 >= s->cap) {
            DWORD *o = s->k, *k = (DWORD *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (SIZE_T)s->cap * 2 * 8); int oc = s->cap;
            if (k) { s->k = k; s->cap = oc * 2; s->n = 0; for (i = 0; i < oc; i++) if (o[2 * i] || o[2 * i + 1]) put26(s, o[2 * i], o[2 * i + 1]); HeapFree(GetProcessHeap(), 0, o); }
        }
        if (s->n + 1 < s->cap) r = put26(s, x, y);
    }
    LeaveCriticalSection(&g_cs26);
    SetLastError(e);
    return r;
}
static void unseen26(HANDLE h)
{
    SEEN26 **p, *s; DWORD e = GetLastError();
    if (!g_seen26) return;
    rexl_cs_once(&g_ci26, &g_cs26); EnterCriticalSection(&g_cs26);
    for (p = &g_seen26; (s = *p) != NULL && s->h != h; p = &s->next) ;
    if (s) *p = s->next;
    LeaveCriticalSection(&g_cs26);
    if (s) { HeapFree(GetProcessHeap(), 0, s->k); HeapFree(GetProcessHeap(), 0, s); }
    SetLastError(e);
}
/* RetroExtender's own in a program's folder - _REX with the originals, the list
 * of long names - is not shown by a search with wildcards, as the rest of the
 * file functions show the files as they were (shimapi167.c).  Measured on NT
 * 3.1: Winamp's skin engine looks for its parts in every folder below wacs\;
 * it found the original in _REX\, that was prepared in its turn, with a _REX\
 * of its own, and so on for ever. */
static int own26(const WCHAR *w, const char *a)
{
    static const char r[] = "_REX", t[] = "LFN.TXT"; int i, c;
    for (i = 0; i < 4; i++) { c = w ? w[i] : (BYTE)a[i]; if (c >= 'a' && c <= 'z') c -= 32; if (c != r[i]) return 0; }
    for (; ; i++) { c = w ? w[i] : (BYTE)a[i]; if (c >= 'a' && c <= 'z') c -= 32; if (c != t[i - 4]) return i == 4 && !c; if (!c) return 1; }
}
static int wild26(const WCHAR *w, const char *a)
{
    int i, c;
    for (i = 0; (c = w ? w[i] : (BYTE)a[i]) != 0; i++) if (c == '*' || c == '?') return 1;
    return 0;
}
static HANDLE none26(HANDLE h) { FindClose(h); SetLastError(ERROR_FILE_NOT_FOUND); return INVALID_HANDLE_VALUE; }
/* the first find of the pattern p that is the program's */
static HANDLE firstw26(HANDLE h, const WCHAR *p, WIN32_FIND_DATAW *fd)
{
    if (h != INVALID_HANDLE_VALUE && p && fd && old26() && own26(fd->cFileName, NULL) && wild26(p, NULL))
        do if (!FindNextFileW(h, fd)) return none26(h); while (own26(fd->cFileName, NULL));
    return h;
}
static HANDLE firsta26(HANDLE h, const char *p, WIN32_FIND_DATAA *fd)
{
    if (h != INVALID_HANDLE_VALUE && p && fd && old26() && own26(NULL, fd->cFileName) && wild26(NULL, p))
        do if (!FindNextFileA(h, fd)) return none26(h); while (own26(NULL, fd->cFileName));
    return h;
}
REXAPI HANDLE WINAPI rex_FindFirstFileW(LPCWSTR f, LPWIN32_FIND_DATAW fd)
{
    PW(b, f);
    {   WCHAR sf[MAX_PATH]; const WCHAR *s1 = rexsh_sysfile(b_, sf), *q;
        if (s1 == sf) {                              /* found under the name asked for */
            HANDLE h = FindFirstFileW(sf, fd);
            for (q = b_ + lstrlenW(b_); q > b_ && q[-1] != '\\'; q--) ;
            if (h != INVALID_HANDLE_VALUE) lstrcpyW(fd->cFileName, q);
            return h;
        }
    }
    if (rexsh_lfn_active()) {
        WCHAR q[MAX_PATH * 2], pat[MAX_PATH]; const WCHAR *s2 = rexsh_lfn_pattern(b_, f, q, pat); HANDLE h = firstw26(FindFirstFileW(s2, fd), s2, fd);
        seen26(h, fd->cFileName, NULL, s2, NULL);
        h = rexsh_lfn_first(s2, h, fd, pat); if (fd) rexsh_junc_first(h, f, fd->cFileName, NULL, &fd->dwFileAttributes, &fd->dwReserved0);
        return h;
    }
    { HANDLE h = firstw26(FindFirstFileW(b_, fd), b_, fd); if (b_ && fd) { seen26(h, fd->cFileName, NULL, b_, NULL); rexsh_junc_first(h, b_, fd->cFileName, NULL, &fd->dwFileAttributes, &fd->dwReserved0); } return h; }
}
static void fda26(const WIN32_FIND_DATAW *w, LPWIN32_FIND_DATAA a)
{
    a->dwFileAttributes = w->dwFileAttributes; a->ftCreationTime = w->ftCreationTime; a->ftLastAccessTime = w->ftLastAccessTime;
    a->ftLastWriteTime = w->ftLastWriteTime; a->nFileSizeHigh = w->nFileSizeHigh; a->nFileSizeLow = w->nFileSizeLow;
    a->dwReserved0 = w->dwReserved0; a->dwReserved1 = w->dwReserved1;
    if (!WideCharToMultiByte(CP_ACP, 0, w->cFileName, -1, a->cFileName, MAX_PATH, NULL, NULL)) a->cFileName[0] = 0;
    if (!WideCharToMultiByte(CP_ACP, 0, w->cAlternateFileName, -1, a->cAlternateFileName, 14, NULL, NULL)) a->cAlternateFileName[0] = 0;
}
REXAPI HANDLE WINAPI rex_FindFirstFileA(LPCSTR f, LPWIN32_FIND_DATAA fd)
{
    PA(b, f);
    {   char sf[MAX_PATH]; const char *s1 = rexsh_sysfile_a(b_, sf), *q;
        if (s1 == sf) {
            HANDLE h = FindFirstFileA(sf, fd);
            for (q = b_ + lstrlenA(b_); q > b_ && q[-1] != '\\'; q--) ;
            if (h != INVALID_HANDLE_VALUE) lstrcpyA(fd->cFileName, q);
            return h;
        }
    }
    if (rexsh_lfn_active() && fd) {                  /* NT 3.1: through the W form, for the long names */
        WCHAR w[MAX_PATH * 2], o[MAX_PATH * 2], q[MAX_PATH * 2], pat[MAX_PATH]; WIN32_FIND_DATAW wd; HANDLE h; const WCHAR *s2;
        if (!MultiByteToWideChar(CP_ACP, 0, b_, -1, w, MAX_PATH * 2)) return FindFirstFileA(b_, fd);
        s2 = rexsh_lfn_pattern(w, MultiByteToWideChar(CP_ACP, 0, f, -1, o, MAX_PATH * 2) ? o : w, q, pat);
        h = firstw26(FindFirstFileW(s2, &wd), s2, &wd); seen26(h, wd.cFileName, NULL, s2, NULL);
        h = rexsh_lfn_first(s2, h, &wd, pat);
        if (h != INVALID_HANDLE_VALUE) { rexsh_junc_first(h, w, wd.cFileName, NULL, &wd.dwFileAttributes, &wd.dwReserved0); fda26(&wd, fd); }
        return h;
    }
    {   HANDLE h = firsta26(FindFirstFileA(b_, fd), b_, fd); WCHAR w[MAX_PATH * 2];
        if (b_ && fd) { seen26(h, NULL, fd->cFileName, NULL, b_); if (h != INVALID_HANDLE_VALUE && MultiByteToWideChar(CP_ACP, 0, b_, -1, w, MAX_PATH * 2)) rexsh_junc_first(h, w, NULL, fd->cFileName, &fd->dwFileAttributes, &fd->dwReserved0); }
        return h; }
}
/* A handle of a search is an address in Windows NT.  Before 2000 it is used without a look at it: ePSXe searches its
 * folder for a BIOS file, finds none and asks for the next one all the same - with INVALID_HANDLE_VALUE, which ended it
 * on NT 3.1 (RtlEnterCriticalSection at 13h).  Later systems answer that it is no handle.  (1 is what NT gives for a
 * device's name.) */
static int nosearch26(HANDLE h)
{
    static int old = -1; if (old < 0) { DWORD v = GetVersion(); old = !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 5; }
    if (!old || h == (HANDLE)1) return 0;
    if (h != INVALID_HANDLE_VALUE && (ULONG_PTR)h >= 0x10000 && !((ULONG_PTR)h & 3) && !IsBadWritePtr(h, 0x20)) return 0;
    SetLastError(ERROR_INVALID_HANDLE); return 1;
}
REXAPI BOOL WINAPI rex_FindNextFileW(HANDLE h, LPWIN32_FIND_DATAW fd)
{
    if (nosearch26(h)) return FALSE;
    for (;;) {
        if (!FindNextFileW(h, fd)) return FALSE;
        if (old26() && own26(fd->cFileName, NULL)) continue;       /* (after a single name there is no next one) */
        if (seen26(h, fd->cFileName, NULL, NULL, NULL)) continue;
        if (!rexsh_lfn_active() || rexsh_lfn_next(h, fd)) { rexsh_junc_next(h, fd->cFileName, NULL, &fd->dwFileAttributes, &fd->dwReserved0); return TRUE; }
    }
}
REXAPI BOOL WINAPI rex_FindNextFileA(HANDLE h, LPWIN32_FIND_DATAA fd)
{
    WIN32_FIND_DATAW wd;
    if (nosearch26(h)) return FALSE;
    if (!rexsh_lfn_active() || !fd) { BOOL r; do r = FindNextFileA(h, fd); while (r && fd && ((old26() && own26(NULL, fd->cFileName)) || seen26(h, NULL, fd->cFileName, NULL, NULL))); if (r && fd) rexsh_junc_next(h, NULL, fd->cFileName, &fd->dwFileAttributes, &fd->dwReserved0); return r; }
    if (!rex_FindNextFileW(h, &wd)) return FALSE;
    fda26(&wd, fd);
    return TRUE;
}
REXAPI BOOL WINAPI rex_FindClose(HANDLE h)
{
    if (nosearch26(h)) return FALSE;
    if (rexsh_lfn_active()) rexsh_lfn_closed(h);
    unseen26(h); rexsh_junc_closed(h);
    return FindClose(h);
}
/* from (a) to (b), asked for as d: which long names are true now */
static BOOL moved26(BOOL r, const WCHAR *a, const WCHAR *b, const WCHAR *d, DWORD fl)
{
    if (r && a && !b && (fl & 4)) rexsh_orig_later(a);
    if (r && b && !(fl & 4 /* MOVEFILE_DELAY_UNTIL_REBOOT */)) rexsh_orig_moved(a, b);
    if (!b || !rexsh_lfn_active() || (fl & 4 /* MOVEFILE_DELAY_UNTIL_REBOOT */)) return r;
    if (!r) { DWORD e = GetLastError(); rexsh_lfn_gone(b, 1); SetLastError(e == ERROR_ALREADY_EXISTS && (fl & 1) ? ERROR_ACCESS_DENIED : e); }      /* (a folder is not replaced) */
    else { if (lstrcmpiW(a, b)) rexsh_lfn_gone(a, 0); rexsh_lfn_recase(b, d); rexsh_lfn_dirs(b); }        /* (a file that was replaced has the new name's letters too) */
    return r;
}
REXAPI BOOL WINAPI rex_MoveFileW(LPCWSTR s, LPCWSTR d) { BOOL r; int l = rexsh_junc_is(s), o; PW(a, s); NW(b, d); if ((o = rexsh_osf_w(2, a_, b_, 0)) != 0) return o > 0; rexsh_sys_before(a_); rexsh_sys_before(b_); r = moved26(MoveFileW(a_, b_), a_, b_, d, 0); relinked26(r, s, d, l); if (r) rexsh_cpl_put(b_); return r; }
REX_KEEP(keep26w, WCHAR, WIN32_FIND_DATAW, FindFirstFileW, lstrlenW, lstrcmpiW)
REX_KEEP(keep26a, char, WIN32_FIND_DATAA, FindFirstFileA, lstrlenA, lstrcmpiA)
REXAPI BOOL WINAPI rex_MoveFileExW(LPCWSTR s, LPCWSTR d, DWORD fl) { BOOL r; int l = rexsh_junc_is(s), o; WCHAR k[MAX_PATH]; PW(a, s); NW(b, d); if ((o = rexsh_osf_w(2, a_, d ? b_ : NULL, fl)) != 0) return o > 0; if (fl & 4) { if (b_ && !rexsh_sys_later(a_, b_)) return TRUE; if (!b_) rexsh_orig_dirlater(a_); } else { rexsh_sys_before(a_); rexsh_sys_before(b_); } r = moved26(MoveFileExW(a_, (fl & 5) == 1 && keep26w(b_, k, MAX_PATH) ? k : b_, fl), a_, b_, d, fl); if (!(fl & 4)) relinked26(r, s, d, l); if (r && !(fl & 4)) rexsh_cpl_put(b_); return r; }
/* a file onto itself: refused (NT 3.1 answers that it was copied; measured with Wine's file test) */
int rexsh_same_file(LPCWSTR s, LPCWSTR d);                                     /* shimapi218.c */
/* The store of side-by-side assemblies, <Windows>\winsxs with its folders
 * manifests and policies, is there on every system since Windows XP, and SXS.DLL
 * copies into it without making it: Windows Installer could not install the
 * assemblies of Visual C++ 2005 and gave up (measured on NT 3.1: Office 2007,
 * after its last file).  It is made when something is to be stored there. */
static int winsxs26(LPCWSTR d)
{
    static const WCHAR S[] = { '\\','w','i','n','s','x','s','\\',0 }; WCHAR p[MAX_PATH]; int n = (int)GetWindowsDirectoryW(p, MAX_PATH), i, k, made = 0;
    if (n <= 0 || n > MAX_PATH - 10 || !d || lstrlenW(d) >= MAX_PATH) return 0;
    for (i = 0; i < n + 8; i++) {
        WCHAR a = d[i], b = i < n ? p[i] : S[i - n];
        if (!a) return 0;
        if (a != b && (WCHAR)(DWORD_PTR)CharUpperW((LPWSTR)(DWORD_PTR)a) != (WCHAR)(DWORD_PTR)CharUpperW((LPWSTR)(DWORD_PTR)b)) return 0;
    }
    lstrcpyW(p, d);
    for (k = n + 7; p[k]; k++) if (p[k] == '\\') { p[k] = 0; if (rex_CreateDirectoryW(p, NULL)) made = 1; p[k] = '\\'; }
    return made;
}
REXAPI BOOL WINAPI rex_CopyFileW(LPCWSTR s, LPCWSTR d, BOOL fail)
{
    BOOL r; int o; DWORD e; WCHAR o26[MAX_PATH * 2]; PW(a, s); NW(b, d);
    if (!fail && rexsh_same_file(a_, b_)) { SetLastError(ERROR_SHARING_VIOLATION); return FALSE; }
    if ((!fail || rexsh_osf_gone_w(b_)) && (o = rexsh_osf_w(1, a_, b_, 0)) != 0) return o > 0;
    if (!fail) rexsh_sys_before(b_);
    r = CopyFileW(rexsh_orig_w(a_, o26), b_, fail);      /* (as it was: NSIS' uninstaller copies itself and adds itself up there) */ e = GetLastError();
    MADE26(r, b_);
    if (r) { rexsh_cpl_put(b_); SetLastError(0); return r; }
    if (e == ERROR_PATH_NOT_FOUND && winsxs26(d)) return rex_CopyFileW(s, d, fail);
    SetLastError(e);
    return r;
}
#define WIDE26(w, a) ((a) && MultiByteToWideChar(CP_ACP, 0, a, -1, w, MAX_PATH * 2))
REXAPI BOOL WINAPI rex_MoveFileExA(LPCSTR s, LPCSTR d, DWORD fl)
{
    WCHAR ws[MAX_PATH * 2], wd[MAX_PATH * 2];
    if (!is9x_26() && WIDE26(ws, s) && (!d || WIDE26(wd, d))) return rex_MoveFileExW(ws, d ? wd : NULL, fl);
    /* Windows 9x has a stub under this name ("not implemented", 120: Java 8's set-up); the wide one is REXUNI's there and does it */
    if (is9x_26()) {
        if (!s || !MultiByteToWideChar(CP_ACP, 0, s, -1, ws, MAX_PATH * 2) || (d && !MultiByteToWideChar(CP_ACP, 0, d, -1, wd, MAX_PATH * 2))) { SetLastError(ERROR_PATH_NOT_FOUND); return FALSE; }
        return MoveFileExW(ws, d ? wd : NULL, fl);
    }
    { char k[MAX_PATH]; int o; PA(a, s); NA(b, d); if ((o = rex_RexOsFile(2, a_, d ? b_ : NULL, fl)) != 0) return o > 0; return MoveFileExA(a_, (fl & 5) == 1 && keep26a(b_, k, MAX_PATH) ? k : b_, fl); }
}
REXAPI BOOL WINAPI rex_MoveFileA(LPCSTR s, LPCSTR d)
{
    WCHAR ws[MAX_PATH * 2], wd[MAX_PATH * 2];
    if (WIDE26(ws, s) && WIDE26(wd, d)) return rex_MoveFileW(ws, wd);
    { BOOL r; int o; PA(a, s); NA(b, d); if ((o = rex_RexOsFile(2, a_, b_, 0)) != 0) return o > 0; r = MoveFileA(a_, b_); if (r) rexsh_cpl_put_a(b_); return r; }
}
REXAPI BOOL WINAPI rex_CopyFileA(LPCSTR s, LPCSTR d, BOOL fail) { BOOL r; int o; char o26[MAX_PATH * 2]; WCHAR ws[MAX_PATH * 2], wd[MAX_PATH * 2]; if (s && d && MultiByteToWideChar(CP_ACP, 0, s, -1, ws, MAX_PATH * 2) && MultiByteToWideChar(CP_ACP, 0, d, -1, wd, MAX_PATH * 2)) return rex_CopyFileW(ws, wd, fail); { PA(a, s); NA(b, d); if ((!fail || rexsh_osf_gone_a(b_)) && (o = rex_RexOsFile(1, a_, b_, 0)) != 0) return o > 0; r = CopyFileA(rexsh_orig_a(a_, o26), b_, fail); MADE26A(r, b_); if (r) rexsh_cpl_put_a(b_); return r; } }
/* NT 3.x stores through every pointer; later systems take NULL for a number
 * the caller does not want (measured on NT 3.1: BOOTICE 1.3.4 died in
 * GetDiskFreeSpaceA before its window) */
REXAPI BOOL WINAPI rex_GetDiskFreeSpaceW(LPCWSTR r, LPDWORD spc, LPDWORD bps, LPDWORD fc, LPDWORD tc)
{ DWORD x; PW(b, r); return GetDiskFreeSpaceW(b_, spc ? spc : &x, bps ? bps : &x, fc ? fc : &x, tc ? tc : &x); }
REXAPI BOOL WINAPI rex_GetDiskFreeSpaceA(LPCSTR r, LPDWORD spc, LPDWORD bps, LPDWORD fc, LPDWORD tc)
{ DWORD x; PA(b, r); return GetDiskFreeSpaceA(b_, spc ? spc : &x, bps ? bps : &x, fc ? fc : &x, tc ? tc : &x); }
/* A FAT volume of NT 3.1 says "names of 12 characters"; with the long names
 * RetroExtender keeps there (shimapi90.c) the answer is VFAT's.  Word 2007
 * proposed "WindowsN.docx" for a document that begins with "Windows NT". */
static void vfat26(LPDWORD maxc, LPDWORD fl)
{
    if (!maxc && !fl) return;
    if (maxc && *maxc == 12) *maxc = 255; else if (maxc) return;
    if (fl) *fl |= FILE_CASE_PRESERVED_NAMES | FILE_UNICODE_ON_DISK;
}
REXAPI BOOL WINAPI rex_GetVolumeInformationW(LPCWSTR r, LPWSTR name, DWORD nn, LPDWORD ser, LPDWORD maxc, LPDWORD fl, LPWSTR fs, DWORD nf)
{ BOOL ok; DWORD m; PW(b, r); ok = GetVolumeInformationW(b_, name, nn, ser, maxc ? maxc : &m, fl, fs, nf); if (ok && rexsh_lfn_active()) vfat26(maxc ? maxc : &m, fl); return ok; }
REXAPI BOOL WINAPI rex_GetVolumeInformationA(LPCSTR r, LPSTR name, DWORD nn, LPDWORD ser, LPDWORD maxc, LPDWORD fl, LPSTR fs, DWORD nf)
{ BOOL ok; DWORD m; PA(b, r); ok = GetVolumeInformationA(b_, name, nn, ser, maxc ? maxc : &m, fl, fs, nf); if (ok && rexsh_lfn_active()) vfat26(maxc ? maxc : &m, fl); return ok; }
/* "X:" is the drive too since Windows 2000 (measured on NT 3.1: no such root) */
static UINT type26(UINT t, char c, char c1, char c2)
{
    char r[4];
    if (t != DRIVE_NO_ROOT_DIR || c1 != ':' || c2 || !((c | 32) >= 'a' && (c | 32) <= 'z')) return t;
    r[0] = c; r[1] = ':'; r[2] = '\\'; r[3] = 0;
    return GetDriveTypeA(r);
}
REXAPI UINT WINAPI rex_GetDriveTypeW(LPCWSTR r)
{ UINT t; PW(b, r); t = GetDriveTypeW(b_); return b_ && b_[0] && b_[1] == ':' && !b_[2] && b_[0] < 128 ? type26(t, (char)b_[0], ':', 0) : t; }
REXAPI UINT WINAPI rex_GetDriveTypeA(LPCSTR r)
{ UINT t; PA(b, r); t = GetDriveTypeA(b_); return b_ && b_[0] && b_[1] == ':' ? type26(t, b_[0], b_[1], b_[2]) : t; }
REXAPI BOOL WINAPI rex_SetCurrentDirectoryW(LPCWSTR d) { WCHAR j[MAX_PATH * 2]; if (rexsh_junc_w(d, j, MAX_PATH * 2, 1)) d = j; { PW(b, d); return SetCurrentDirectoryW(b_); } }
REXAPI BOOL WINAPI rex_SetCurrentDirectoryA(LPCSTR d) { char j[MAX_PATH * 2]; if (rexsh_junc_a(d, j, MAX_PATH * 2, 1)) d = j; { PA(b, d); return SetCurrentDirectoryA(b_); } }
/* A name that belongs to a folder: CreateFile(CREATE_NEW) answers "access
 * denied" for it on Windows NT 3.1 and not "file exists" as later, and
 * GetTempFileName gives up with 0 / ERROR_ACCESS_DENIED - the next call
 * looks at the next number (measured, src/test/tmptest.c).  The numbers
 * start again with every start of Windows, so a folder left behind by a
 * program that was cut off (a Multimedia Fusion game's C:\TEMP\MRT6.TMP)
 * kept that program from starting ever after: "Cannot create subdirectory
 * in temporary directory !".
 * Windows NT 4.0 (SP6a) does the same: REX's Windows Installer had made 103
 * folders msi1.tmp ... msi67.tmp for Office 2007's assemblies, and the first
 * custom action after that got no name: "1627", and the set-up went back.  So
 * 100 tries are not enough either; after them a file of our own shows whether
 * it is the names or the folder that is refused. */
static int temp26(LPCWSTR dw, LPCSTR da)
{
    WCHAR w[MAX_PATH + 32]; char a[MAX_PATH + 32], t[24]; HANDLE h; int i, n;
    wsprintfA(t, "\\r%lx.%03x", GetTickCount() & 0xFFFFFFFUL, (UINT)GetCurrentThreadId() & 0xFFF);
    if (dw) {
        n = lstrlenW(dw); if (n >= MAX_PATH) return 0;
        for (i = 0; i < n; i++) w[i] = dw[i];
        if (n && w[n - 1] == '\\') n--;
        for (i = 0; t[i]; i++) w[n + i] = (WCHAR)t[i];
        w[n + i] = 0; h = CreateFileW(w, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_FLAG_DELETE_ON_CLOSE, NULL);
    } else {
        if (!da || lstrlenA(da) >= MAX_PATH) return 0;
        lstrcpyA(a, da); n = lstrlenA(a); if (n && a[n - 1] == '\\') a[n - 1] = 0;
        lstrcatA(a, t); h = CreateFileA(a, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_FLAG_DELETE_ON_CLOSE, NULL);
    }
    if (h == INVALID_HANDLE_VALUE) return 0;
    CloseHandle(h); return 1;
}
#define TEMPTRY(call, dw, da) \
    UINT r; long i = 0; \
    for (;;) { \
        r = call; if (r || uniq || GetLastError() != ERROR_ACCESS_DENIED) break; \
        if (++i == 100 && !temp26(dw, da)) { SetLastError(ERROR_ACCESS_DENIED); break; } \
        if (i >= 65535L) { SetLastError(ERROR_ACCESS_DENIED); break; } \
    } \
    return r
/* Windows NT 3.1 puts the end of GetTempPathW's answer at twice its length -
 * the number of bytes taken for one of characters - when it adds the
 * backslash: a buffer of just the right size, as programs ask for with (0,
 * NULL), has a zero written behind it (Visual C# 2008: "Attempted to read or
 * write protected memory" while a project was made).  A large one of our own. */
REXAPI DWORD WINAPI rex_GetTempPathW(DWORD n, LPWSTR out)
{
    WCHAR t[MAX_PATH * 4]; DWORD r = (GetTempPathW)(MAX_PATH, t);
    if (!r || r >= MAX_PATH || t[r]) return r >= MAX_PATH ? r : 0;
    if (n <= r || !out) { if (n && out) out[0] = 0; return r + 1; }
    memcpy(out, t, (r + 1) * sizeof(WCHAR));
    return r;
}
REXAPI UINT WINAPI rex_GetTempFileNameW(LPCWSTR dir, LPCWSTR pre, UINT uniq, LPWSTR out)
{ PW(b, dir); { TEMPTRY(GetTempFileNameW(b_, pre, uniq, out), b_, NULL); } }
REXAPI UINT WINAPI rex_GetTempFileNameA(LPCSTR dir, LPCSTR pre, UINT uniq, LPSTR out)
{ PA(b, dir); { TEMPTRY(GetTempFileNameA(b_, pre, uniq, out), NULL, b_); } }

DWORD rexsh_full_long(LPCWSTR given, LPWSTR full, DWORD n, DWORD cap);      /* shimapi219.c */
/* GetFullPathName keeps the prefix: "\\?\C:\a\..\b" -> "\\?\C:\b" */
REXAPI DWORD WINAPI rex_GetFullPathNameW(LPCWSTR f, DWORD cap, LPWSTR out, LPWSTR *part)
{
    WCHAR b[MAX_PATH * 2], full[MAX_PATH * 2], *fp = NULL; const WCHAR *p;
    DWORD n, add;
    p = devpath0(f, b, MAX_PATH * 2);                /* (the prefix only: the long names stay) */
    if (p == f) {
        if (!rexsh_lfn_active()) return GetFullPathNameW(f, cap, out, part);
        n = GetFullPathNameW(f, MAX_PATH * 2, full, &fp);                      /* (a name relative to a directory with a long name) */
        if (!n || n >= MAX_PATH * 2) return GetFullPathNameW(f, cap, out, part);
        add = fp ? n - (DWORD)(fp - full) : 0; n = rexsh_full_long(f, full, n, MAX_PATH * 2);
        if (n >= cap || !out) return n + 1;
        memcpy(out, full, (n + 1) * sizeof(WCHAR)); if (part) *part = fp ? out + (n - add) : NULL;
        return n;
    }
    n = GetFullPathNameW(p, MAX_PATH * 2, full, &fp);
    if (!n || n >= MAX_PATH * 2) return n;
    /* what was removed goes back: "\\?\" in front of X:\..., "\\?\UNC" for \\server, "\\?\" for \\.\ */
    add = (full[0] == '\\' && full[1] == '\\' && full[2] == '.') ? 0 : (full[0] == '\\' && full[1] == '\\') ? 6 : 4;
    if (add == 0) {                                   /* \\.\name -> \\?\name */
        if (n + 1 > cap) return n + 1;
        memcpy(out, full, (n + 1) * sizeof(WCHAR)); out[2] = '?';
        if (part) *part = fp ? out + (fp - full) : NULL;
        return n;
    }
    if (n + add + 1 - (add == 6 ? 1 : 0) > cap) return n + add + 1;
    if (add == 6) {                                   /* \\server\share -> \\?\UNC\server\share */
        memcpy(out, L"\\\\?\\UNC", 7 * sizeof(WCHAR));
        memcpy(out + 7, full + 1, n * sizeof(WCHAR));
        if (part) *part = fp ? out + 6 + (fp - full) : NULL;
        return n + 6;
    }
    memcpy(out, L"\\\\?\\", 4 * sizeof(WCHAR));
    memcpy(out + 4, full, (n + 1) * sizeof(WCHAR));
    if (part) *part = fp ? out + 4 + (fp - full) : NULL;
    return n + 4;
}

static const char *const NAMES26[] = {
    "CreateFileW", "CreateFileA", "CreateDirectoryW", "CreateDirectoryA", "CreateDirectoryExW",
    "RemoveDirectoryW", "RemoveDirectoryA", "DeleteFileW", "DeleteFileA", "GetFileAttributesW",
    "GetFileAttributesA", "SetFileAttributesW", "SetFileAttributesA", "FindFirstFileW", "FindFirstFileA",
    "MoveFileW", "MoveFileA", "MoveFileExW", "MoveFileExA", "CopyFileW", "CopyFileA", "GetFullPathNameW",
    "GetDiskFreeSpaceW", "GetDiskFreeSpaceA", "GetVolumeInformationW", "GetVolumeInformationA", "GetDriveTypeW", "GetDriveTypeA", "SetCurrentDirectoryW", "GetTempFileNameW", "GetTempFileNameA",
    /* long names on NT 3.1's FAT (shimapi90.c) */
    "FindNextFileW", "FindNextFileA", "FindClose", "SetCurrentDirectoryA"
};
/* ReadFile / WriteFile without a byte count.
 *
 * With an OVERLAPPED structure a program may pass NULL for
 * lpNumberOfBytesRead / lpNumberOfBytesWritten (Windows 2000's ReadFile
 * tests the pointer: "cmp ecx,ebx / je").  The KERNEL32 of Windows NT 3.1,
 * 3.5 and 3.51 stores a zero through it before anything else ("mov esi,
 * [ebp+14h] / mov dword ptr [esi],0" - read from all three files), and the
 * program dies with an access violation inside ReadFile; Firefox did, on a
 * page that reads a file that way.  On NT 3.x both come here and get a place
 * to store the count. */
int rexsh_port_io(int kind, HANDLE h, void *in, DWORD nin, void *out, DWORD nout, DWORD code, LPOVERLAPPED ov, DWORD *got, BOOL *ret);      /* shimapi57.c: transfers on emulated completion ports */
enum { IO26_READ, IO26_WRITE, IO26_LISTEN, IO26_DEV, IO26_FS };
void rexsh_io_going(HANDLE h, LPOVERLAPPED ov);                                 /* ... and who began one without a port */
/* NT 3.1's ReadFile, WriteFile ... leave the OVERLAPPED's status as it was until
 * the transfer ends; later systems write STATUS_PENDING there first of all, and
 * HasOverlappedIoCompleted and GetOverlappedResult look at nothing else (a
 * server of Wine's pipe test took a caller for connected that was not there). */
#define BEGIN26(ov) do { if ((ov) && old26()) (ov)->Internal = 0x103; } while (0)
#define GOING26(r, h, ov) do { if (!(r) && (ov) && GetLastError() == ERROR_IO_PENDING) rexsh_io_going(h, ov); } while (0)
/* Its pipes say "pending" of every transfer that had to wait in the queue for a
 * moment, and it is over when the call comes back: later systems say so. */
static BOOL done26(BOOL r, LPDWORD n, LPOVERLAPPED ov)
{
    if (r || !ov || !old26() || GetLastError() != ERROR_IO_PENDING || (LONG)ov->Internal < 0 || ov->Internal == 0x103) return r;
    if (n) *n = (DWORD)ov->InternalHigh;
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}
int rexsh_port_close(HANDLE h);

/* Windows 9x: a disk file cannot be read or written with an OVERLAPPED
 * structure at all - ReadFile / WriteFile answer ERROR_INVALID_PARAMETER.
 * NT programs use the structure on ordinary (synchronous) handles to say
 * *where* to read or write; SQLite does every page access that way, and on
 * Windows 95 each of Firefox's databases failed with "disk I/O error" after
 * its file had been created.  For disk files the position is set and the
 * call made without the structure, the pair under one lock, with NT's
 * results: the byte count also in InternalHigh, the file pointer behind the
 * data, and a read that starts at or behind the end of the file fails with
 * ERROR_HANDLE_EOF.  The event of the structure is taken back at the
 * beginning and set at the end, as NT does it: a program may wait for it
 * although the call has done everything already (Rufus's image reader:
 * "Read error", a wait of 5 seconds that ended with WAIT_TIMEOUT). */
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);   /* shimapi25.c: REX_TRACE=file */
static CRITICAL_SECTION g_pos26; static LONG g_pos26i;
static int is9x26(void) { return (GetVersion() & 0x80000000UL) != 0; }
static BOOL pos26(HANDLE h, LPOVERLAPPED ov)
{
    LONG hi = (LONG)ov->OffsetHigh;
    DWORD lo = SetFilePointer(h, (LONG)ov->Offset, &hi, FILE_BEGIN);
    return !(lo == 0xFFFFFFFFUL && GetLastError() != NO_ERROR);
}
static HANDLE event26(HANDLE h, LPOVERLAPPED ov) { return ov ? rexovl_event(h, ov->hEvent) : NULL; }       /* (bit 0: not to a completion port) */
static BOOL rw9x26(HANDLE h, LPVOID buf, DWORD n, LPDWORD done, LPOVERLAPPED ov, int write)
{
    BOOL r; DWORD e; HANDLE ev = event26(h, ov);
    if (ev) ResetEvent(ev);
    rexl_cs_once(&g_pos26i, &g_pos26);
    EnterCriticalSection(&g_pos26);
    *done = 0;
    if (!pos26(h, ov)) { e = GetLastError(); LeaveCriticalSection(&g_pos26); SetLastError(e); return FALSE; }
    r = write ? (WriteFile)(h, buf, n, done, NULL) : (ReadFile)(h, buf, n, done, NULL);
    e = GetLastError();
    LeaveCriticalSection(&g_pos26);
    if (!r) { SetLastError(e); rexsh_trace(write ? "WriteFile at a position" : "ReadFile at a position", NULL, ov->Offset, n); }
    ov->Internal = r ? 0 : 0xC0000001UL; ov->InternalHigh = *done;
    if (r && !write && n && !*done) { ov->Internal = 0xC0000011UL; SetLastError(ERROR_HANDLE_EOF); return FALSE; }
    if (r && ev) SetEvent(ev);
    SetLastError(e);
    return r;
}

int rexsh_p9_known(HANDLE h);                                                    /* shimapi30.c: named pipes on Windows 9x */
int rexsh_p9_rw(HANDLE h, LPVOID buf, DWORD n, LPDWORD xfer, LPOVERLAPPED ov, int write, BOOL *ret);
int rexsh_p9_connect(HANDLE h, LPOVERLAPPED ov, BOOL *ret);
int rexsh_p9_close(HANDLE h, BOOL *ret);
static int vol9_close(HANDLE h);
/* Windows 9x: is the handle a named pipe of REXSHIM's (then the call is done
 * there), a disk file with a position, or the system's business?  A handle
 * not yet known as a pipe is tried with the system first - a pipe end is a
 * section handle, which ReadFile / WriteFile refuse - so ordinary file I/O
 * pays nothing for the pipes. */
static BOOL rw9x(HANDLE h, LPVOID buf, DWORD n, LPDWORD done, LPOVERLAPPED ov, int write)
{
    BOOL r; DWORD e;
    if (rexsh_d9_is(h)) { *done = 0; SetLastError(ERROR_INVALID_FUNCTION); return FALSE; }   /* a directory */
    if (g_dk245n && rexsh_dk9_rw(h, buf, n, done, ov, write, &r)) return r;
    if (rexsh_p9_known(h) && rexsh_p9_rw(h, buf, n, done, ov, write, &r)) return r;
    if (ov) {
        if (GetFileType(h) == FILE_TYPE_DISK) return rw9x26(h, buf, n, done, ov, write);
        if (rexsh_p9_rw(h, buf, n, done, ov, write, &r)) return r;
        return write ? (WriteFile)(h, buf, n, done, ov) : (ReadFile)(h, buf, n, done, ov);
    }
    r = write ? (WriteFile)(h, buf, n, done, NULL) : (ReadFile)(h, buf, n, done, NULL);
    if (r) return r;
    e = GetLastError();
    if (rexsh_p9_rw(h, buf, n, done, NULL, write, &r)) return r;
    SetLastError(e);
    return FALSE;
}
/* Windows NT 3.x says "0 bytes read" of a positioned read behind the end of a
 * file; later systems fail with ERROR_HANDLE_EOF, and a program that reads with
 * an OVERLAPPED looks for that (measured on NT 3.1, src/test/aptest.c) */
static int eof26(HANDLE h) { return old26() && GetFileType(h) == FILE_TYPE_DISK; }
int rexsh_syncread(HANDLE h, BOOL *r);                                          /* shimapi367.c: a wait for a pipe that CancelSynchronousIo can end */
/* One call for many megabytes past the cache (FILE_FLAG_NO_BUFFERING): the
 * system locks the whole buffer in memory first, and Windows NT 3.1 refuses
 * that from 16 MB on (measured, src/test/bigio.c: ERROR_INVALID_USER_BUFFER,
 * for 153 MB ERROR_NOT_ENOUGH_MEMORY or ERROR_ACCESS_DENIED, nothing
 * transferred; Chrome's set-up writes its 153 MB archive with one call).  Later
 * systems take it.  Then it is done in pieces of a megabyte, and is over when
 * the call comes back.  0: not such a case, the refusal stands. */
int rexsh_port_find(HANDLE h, void **port, ULONG_PTR *key);                                 /* shimapi11.c */
static int pieces26(HANDLE h, void *buf, DWORD n, LPDWORD done, LPOVERLAPPED ov, int write, BOOL *r)
{
    DWORD e = GetLastError(), all = 0; void *port; ULONG_PTR key; HANDLE ev = NULL; int ok = 1;
    if (n <= 0x100000UL || (e != ERROR_INVALID_USER_BUFFER && e != ERROR_NOT_ENOUGH_MEMORY && e != ERROR_ACCESS_DENIED && e != ERROR_NOACCESS && e != ERROR_NO_SYSTEM_RESOURCES &&
        e != 1453 /* ERROR_WORKING_SET_QUOTA */) || GetFileType(h) != FILE_TYPE_DISK || (ov && rexsh_port_find(h, &port, &key))) { SetLastError(e); return 0; }
    if (ov && (ev = CreateEventA(NULL, TRUE, FALSE, NULL)) == NULL) { SetLastError(e); return 0; }
    while (all < n) {
        DWORD k = n - all > 0x100000UL ? 0x100000UL : n - all, got = 0; OVERLAPPED o;
        if (ov) {
            memset(&o, 0, sizeof o); o.hEvent = ev; o.Offset = ov->Offset + all; o.OffsetHigh = ov->OffsetHigh + (o.Offset < all); ResetEvent(ev);
        }
        ok = write ? (WriteFile)(h, (BYTE *)buf + all, k, &got, ov ? &o : NULL) : (ReadFile)(h, (BYTE *)buf + all, k, &got, ov ? &o : NULL);
        if (!ok && ov && GetLastError() == ERROR_IO_PENDING) ok = (GetOverlappedResult)(h, &o, &got, TRUE);
        if (!ok) break;
        all += got;
        if (got < k) break;
    }
    if (!ok) { DWORD e2 = GetLastError(); if (!all) { if (e2 == ERROR_HANDLE_EOF) e = e2; } else if (!write && e2 == ERROR_HANDLE_EOF) ok = 1; else e = e2; }
    if (ev) CloseHandle(ev);
    if (ov) { ov->Internal = ok ? 0 : 0xC0000001UL; ov->InternalHigh = all; if (ok && ov->hEvent) SetEvent(rexovl_event(h, ov->hEvent)); }
    *done = all; *r = ok; SetLastError(ok ? ERROR_SUCCESS : e);
    return 1;
}
REXAPI BOOL WINAPI rex_ReadFile(HANDLE h, LPVOID buf, DWORD n, LPDWORD got, LPOVERLAPPED ov)
{
    DWORD dummy = 0; BOOL r;
    if (!got) got = &dummy;
    if (rexsh_vol_lazy(h)) { HANDLE v = rexsh_vol_real(h); *got = 0; if (!v || (!ov && !rexsh_vol_pos(h, v, 0))) return FALSE; r = rex_ReadFile(v, buf, n, got, ov); if (!ov) rexsh_vol_pos(h, v, 1); return r; }
    if (!ov && !rexsh_syncread(h, &r)) { *got = 0; return r; }
    if (!is9x26() && !old26()) return (ReadFile)(h, buf, n, got, ov);              /* (Windows NT 4.0 to 2003 are here for that only) */
    if (is9x26()) return rw9x(h, buf, n, got, ov, 0);
    if (ov && rexsh_port_io(IO26_READ, h, NULL, 0, buf, n, 0, ov, NULL, &r)) { *got = 0; return r; }
    BEGIN26(ov); r = (ReadFile)(h, buf, n, got, ov); r = done26(r, got, ov); GOING26(r, h, ov);
    if (!r && n > 0x100000UL && GetLastError() != ERROR_IO_PENDING) pieces26(h, buf, n, got, ov, 0, &r);
    return r && ov && n && !*got && eof26(h) ? (SetLastError(ERROR_HANDLE_EOF), FALSE) : r;
}
int rexsh_con_utf8(HANDLE h, const void *buf, DWORD n, DWORD *put, BOOL *ret);             /* shimapi513.c: UTF-8 to a console */
REXAPI BOOL WINAPI rex_WriteFile(HANDLE h, LPCVOID buf, DWORD n, LPDWORD put, LPOVERLAPPED ov)
{
    DWORD dummy = 0; BOOL r;
    if (!put) put = &dummy;
    if (rexsh_vol_lazy(h)) { HANDLE v = rexsh_vol_real(h); *put = 0; if (!v || (!ov && !rexsh_vol_pos(h, v, 0))) return FALSE; r = rex_WriteFile(v, buf, n, put, ov); if (!ov) rexsh_vol_pos(h, v, 1); return r; }
    if (is9x26()) return rw9x(h, (LPVOID)buf, n, put, ov, 1);
    if (!ov && rexsh_con_utf8(h, buf, n, put, &r)) return r;
    if (g_nap26 > 0 && n && appends26(h)) {
        OVERLAPPED end;
        if (ov) ov->Offset = ov->OffsetHigh = 0xFFFFFFFFUL;
        else { memset(&end, 0, sizeof end); end.Offset = end.OffsetHigh = 0xFFFFFFFFUL; return (WriteFile)(h, buf, n, put, &end); }
    }
    if (ov && rexsh_port_io(IO26_WRITE, h, (void *)buf, n, NULL, 0, 0, ov, NULL, &r)) { *put = 0; return r; }
    BEGIN26(ov); r = (WriteFile)(h, buf, n, put, ov); r = done26(r, put, ov); GOING26(r, h, ov);
    if (!r && n > 0x100000UL && GetLastError() != ERROR_IO_PENDING && pieces26(h, (void *)buf, n, put, ov, 1, &r)) return r;
    if (!r && GetLastError() == ERROR_NOACCESS) SetLastError(ERROR_INVALID_USER_BUFFER);         /* (what later systems say for a bad buffer) */
    return r;
}
/* ConnectNamedPipe and CloseHandle: for the emulated completion ports of
 * NT 3.1 (shimapi11.c) - a pending connect completes into the port its pipe
 * is associated with; closing ends an association or closes a port - and for
 * the named pipes and drive handles of Windows 9x. */
REXAPI BOOL WINAPI rex_ConnectNamedPipe(HANDLE h, LPOVERLAPPED ov)
{
    BOOL r;
    if (is9x26() && rexsh_p9_connect(h, ov, &r)) return r;
    if (!is9x26() && ov && rexsh_port_io(IO26_LISTEN, h, NULL, 0, NULL, 0, 0, ov, NULL, &r)) return r;
    BEGIN26(ov); r = (ConnectNamedPipe)(h, ov);
    if (r && old26()) {                                 /* a pipe that does not wait: TRUE for "it listens from now on"; later systems say what the second call says, ERROR_PIPE_LISTENING */
        DWORD st = 0;
        if ((GetNamedPipeHandleStateA)(h, &st, NULL, NULL, NULL, NULL, 0) && (st & PIPE_NOWAIT)) { BEGIN26(ov); r = (ConnectNamedPipe)(h, ov); }
    }
    GOING26(r, h, ov);
    return r;
}
int rexsh_job_close(HANDLE h);                          /* shimapi40.c */
void rexsh_rdc_close(HANDLE h);                         /* shimapi42.c */
void rexsh_mask_closed(HANDLE h);
void rexsh_afd_close(HANDLE h);
void rexsh_usb_closed(HANDLE h);
int rexsh_kept(HANDLE h);
WCHAR *rexsh_delmark_close(HANDLE h);                    /* shimapi207.c */
REXAPI BOOL WINAPI rex_CloseHandle(HANDLE h)
{
    BOOL r; WCHAR *dm;
    if (rexsh_kept(h)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }        /* HANDLE_FLAG_PROTECT_FROM_CLOSE (shimapi11.c) */
    rexsh_vol_close(h);                                 /* a volume's real handle (shimapi492.c) */
    rexsh_rdc_close(h);                                 /* a watched directory: its pending call ends - while the port it reports to is still known (VS Code waited for that for ever when it was closed) */
    if (rexsh_port_close(h)) return TRUE;
    rexsh_pipe66_closed(h);                             /* one end of a named pipe */
    rexsh_job_close(h);                                 /* a job's handle: kill-on-close, then the event goes */
    rexsh_afd_close(h);                                 /* \Device\Afd (shimapi264.c): its polls end */
    ap26_drop(h);
    if ((dm = rexsh_delmark_close(h)) != NULL) {        /* (NT 3.x) a file that was marked for deletion: with it goes what REX kept of it */
        rexsh_usb_closed(h); rexsh_mask_closed(h); r = (CloseHandle)(h);
        rexsh_orig_deleted(dm); rexsh_lfn_gone(dm, 1); HeapFree(GetProcessHeap(), 0, dm); return r;
    }
    rexsh_usb_closed(h);                                /* a USB hub (shimapi323.c) */
    rexsh_mask_closed(h);                               /* a folder read natively with a mask (shimapi220.c) */
    if (is9x26()) {
        if (rexsh_p9_close(h, &r)) return r;
        if (g_dk245n) rexsh_dk9_close(h);
        vol9_close(h);
        rexsh_d9_closed(h);
    }
    if (rexsh_osf_close(h, &r)) return r;
    if (rexsh_cpl_closing(h)) { r = (CloseHandle)(h); rexsh_cpl_closed(); return r; }
    { DEL26 *d = taken26(h); if (d) { r = (CloseHandle)(h); gone26(d->f); HeapFree(GetProcessHeap(), 0, d); return r; } }
    return (CloseHandle)(h);
}

/* ---- DeviceIoControl before Windows XP --------------------------------------
 * The control codes of later systems - "what device is this?"
 * (IOCTL_STORAGE_QUERY_PROPERTY: Firefox asks it for the drive it runs from at
 * every start), device numbers, sizes, partition tables - are answered from what
 * NT 3.x and 4.0 do have (shimapi324.c), SMART and ATA requests are carried to
 * the disk's port driver (shimapi325.c), and USB hubs and controllers have
 * handles of their own (shimapi323.c).  Every code the system knows goes to
 * the system.  Windows 2000 lacks only what XP brought: DISK_GET_DRIVE_GEOMETRY_EX
 * and DISK_GET_LENGTH_INFO above all (Rufus: "appears to contain no media");
 * XP and 2003 are here for the NULL below and for codes of Vista. */
#define IOCTL_STORAGE_QUERY_PROPERTY_26 0x002D1400UL
static int stor26(void)
{
    DWORD v = GetVersion();
    return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) <= 5;
}
int rexsh_usb_open(const char *f, DWORD acc, HANDLE *out); void rexsh_usb_closed(HANDLE h);                                            /* shimapi323.c */
int rexsh_usb_ioctl(HANDLE h, DWORD code, const void *in, DWORD ni, void *out, DWORD no, LPDWORD ret, LPOVERLAPPED ov);
void rexsh_diskcyl(HANDLE h, void *geo); void rexsh_partnum(HANDLE h, DWORD code, void *out, DWORD got);                                              /* shimapi324.c */
int rexsh_diskctl(HANDLE h, DWORD code, const void *in, DWORD inlen, void *out, DWORD outlen, LPDWORD ret);                           /* shimapi324.c */
int rexsh_atactl(HANDLE h, DWORD code, const void *in, DWORD inlen, void *out, DWORD outlen, LPDWORD ret);                            /* shimapi325.c */
int rexsh_smart9(HANDLE h, DWORD code, const void *in, DWORD inlen, void *outp, DWORD outlen, LPDWORD ret);
int rexsh_dk9_first(HANDLE h, BYTE *b);                                                                                                  /* shimapi245.c */
void rexsh_atamend(HANDLE h, DWORD code, const void *in, DWORD inlen, void *outp, DWORD outlen);
int rexsh_usbex(HANDLE h, DWORD code, const void *in, DWORD ni, void *out, DWORD no, LPDWORD ret);                                     /* shimapi330.c */
int dv_iftarget(const char *path, char *out);                                                                                          /* shimapi320.c */
void rexsh_watch_disks(void);
/* CreateFile on the name of a device's interface, "\\?\usbstor#disk&ven_...#{...}", or of a USB
 * controller, "\\.\HCD0": what the system can open instead, in t; 2: *h is the handle, 0: no such name */
static int iface26(const char *f, DWORD acc, char *t, HANDLE *h)
{
    int i, r;
    if (!f || f[0] != '\\' || f[1] != '\\' || (f[2] != '?' && f[2] != '.') || f[3] != '\\') return 0;
    if (f[2] == '.' && !rexl_strnicmp(f + 4, "PhysicalDrive", 13)) { rexsh_watch_disks(); return 0; }       /* a program for disks: it hears when one comes or goes (shimapi326.c) */
    if ((f[4] | 32) != 'h' || (f[5] | 32) != 'c' || (f[6] | 32) != 'd') { for (i = 4; f[i] && f[i] != '#'; i++) if (f[i] == '\\') return 0; if (!f[i]) return 0; }
    r = dv_iftarget(f, t);
    if (r == 1) return 1;
    return rexsh_usb_open(f, acc, h) ? 2 : 0;
}
/* ---- Windows 9x: "\\.\X:" ---------------------------------------------------
 * Windows NT opens a drive itself under that name, and programs ask the
 * handle what kind of device it is (Firefox at every start, for the drives
 * it runs from).  Windows 9x has no such device.  There the name gives a
 * handle to VWIN32 - the system's own door to the DOS drive functions - that
 * REXSHIM remembers together with the drive letter, and DeviceIoControl
 * answers IOCTL_STORAGE_QUERY_PROPERTY for it from what Windows 9x knows:
 *   removable or not        Int 21h function 4408h, through VWIN32
 *   CD-ROM                  GetDriveType
 *   vendor, product,        the registry entry of the device that holds the
 *   revision, bus           letter now: the devices present are listed under
 *       HKEY_DYN_DATA\Config Manager\Enum (value HardWareKey), their entries
 *       under HKLM\Enum carry CurrentDriveLetterAssignment, Manufacturer,
 *       ProductId and RevisionLevel (read in the registry of Windows 95; a
 *       drive the real-mode BIOS serves has no entry, and then the
 *       descriptor carries no strings and "bus unknown")
 * Reading, writing and the other control codes: shimapi245.c, with the
 * disks themselves.  A code it has no answer for fails with
 * ERROR_INVALID_FUNCTION: it would mean something else to VWIN32. */
#define VOL9_MAX 16
static struct { HANDLE h; char letter; } g_vol9[VOL9_MAX];
static CRITICAL_SECTION g_vol9cs; static LONG g_vol9i; static LONG g_vol9n;
static int vol9_name(const char *f)
{
    char c;
    if (!f || f[0] != '\\' || f[1] != '\\' || f[2] != '.' || f[3] != '\\') return 0;
    c = f[4];
    return ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) && f[5] == ':' && !f[6];
}
static HANDLE vol9_open(char letter)
{
    char root[4]; HANDLE h; int i;
    root[0] = letter; root[1] = ':'; root[2] = '\\'; root[3] = 0;
    if (GetDriveTypeA(root) == DRIVE_NO_ROOT_DIR) { SetLastError(ERROR_FILE_NOT_FOUND); return INVALID_HANDLE_VALUE; }
    h = CreateFileA("\\\\.\\vwin32", 0, 0, NULL, 0, FILE_FLAG_DELETE_ON_CLOSE, NULL);
    if (h == INVALID_HANDLE_VALUE) return h;
    rexl_cs_once(&g_vol9i, &g_vol9cs);
    EnterCriticalSection(&g_vol9cs);
    for (i = 0; i < VOL9_MAX && g_vol9[i].h; i++) ;
    if (i < VOL9_MAX) { g_vol9[i].h = h; g_vol9[i].letter = letter; InterlockedIncrement(&g_vol9n); }
    LeaveCriticalSection(&g_vol9cs);
    if (i == VOL9_MAX) { (CloseHandle)(h); SetLastError(ERROR_TOO_MANY_OPEN_FILES); return INVALID_HANDLE_VALUE; }
    SetLastError(0);
    return h;
}
static char vol9_letter(HANDLE h)
{
    int i; char c = 0;
    if (!g_vol9n) return 0;
    EnterCriticalSection(&g_vol9cs);
    for (i = 0; i < VOL9_MAX; i++) if (g_vol9[i].h == h) { c = g_vol9[i].letter; break; }
    LeaveCriticalSection(&g_vol9cs);
    return c;
}
static int vol9_close(HANDLE h)
{
    int i, was = 0;
    if (!g_vol9n) return 0;
    EnterCriticalSection(&g_vol9cs);
    for (i = 0; i < VOL9_MAX; i++) if (g_vol9[i].h == h) { g_vol9[i].h = NULL; InterlockedDecrement(&g_vol9n); was = 1; break; }
    LeaveCriticalSection(&g_vol9cs);
    return was;
}
static int vol9_regstr(HKEY k, const char *name, char *out, DWORD cap)
{
    DWORD n = cap - 1, t = 0;
    out[0] = 0;
    if (RegQueryValueExA(k, name, NULL, &t, (BYTE *)out, &n) != ERROR_SUCCESS || t != REG_SZ) { out[0] = 0; return 0; }
    out[cap - 1] = 0;
    return 1;
}
/* the registry entry of the present device that has the letter: 1 = found */
static int vol9_device(char letter, char *man, char *prod, char *rev, DWORD cap, DWORD *bus)
{
    HKEY dyn, k, e; char sub[32], hw[200], path[220], let[40]; DWORD i; int found = 0;
    if (letter >= 'a') letter = (char)(letter - 32);
    if (RegOpenKeyExA((HKEY)(ULONG_PTR)0x80000006UL /* HKEY_DYN_DATA */, "Config Manager\\Enum", 0, KEY_READ, &dyn) != ERROR_SUCCESS) return 0;
    for (i = 0; !found && RegEnumKeyA(dyn, i, sub, sizeof sub) == ERROR_SUCCESS; i++) {
        if (RegOpenKeyExA(dyn, sub, 0, KEY_READ, &k) != ERROR_SUCCESS) continue;
        if (vol9_regstr(k, "HardWareKey", hw, sizeof hw)) {
            wsprintfA(path, "Enum\\%s", hw);
            if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &e) == ERROR_SUCCESS) {
                if (vol9_regstr(e, "CurrentDriveLetterAssignment", let, sizeof let)) {
                    char *p;
                    for (p = let; *p; p++) if (*p == letter || *p == letter + 32) found = 1;
                }
                if (found) {
                    vol9_regstr(e, "Manufacturer", man, cap);
                    vol9_regstr(e, "ProductId", prod, cap);
                    vol9_regstr(e, "RevisionLevel", rev, cap);
                    hw[5] = 0;
                    *bus = !lstrcmpiA(hw, "SCSI\\") ? 1 /* BusTypeScsi */ : !lstrcmpiA(hw, "ESDI\\") ? 3 /* BusTypeAta */ : 0;
                }
                RegCloseKey(e);
            }
        }
        RegCloseKey(k);
    }
    RegCloseKey(dyn);
    return found;
}
static BOOL vol9_query(HANDLE vw, char letter, const DWORD *in, DWORD inlen, BYTE *out, DWORD outlen, LPDWORD ret);
BOOL rexsh_vol9_query(HANDLE vw, char letter, const DWORD *in, DWORD inlen, BYTE *out, DWORD outlen, LPDWORD ret) { return vol9_query(vw, letter, in, inlen, out, outlen, ret); }      /* (shimapi245.c) */
static BOOL vol9_query(HANDLE vw, char letter, const DWORD *in, DWORD inlen, BYTE *out, DWORD outlen, LPDWORD ret)
{
    struct { DWORD ebx, edx, ecx, eax, edi, esi, flags; } r; DWORD cb = 0, total = 40, bus = 0, type = 0; int removable = 0, i;
    char man[64], prod[64], rev[64], root[4]; BYTE blob[40 + 3 * 64], *d = blob;
    if (!in || inlen < 8 || in[0] != 0 /* StorageDeviceProperty */ || in[1] > 1) { SetLastError(ERROR_INVALID_FUNCTION); return FALSE; }
    if (in[1] == 1) { if (ret) *ret = 0; return TRUE; }                  /* PropertyExistsQuery */
    if (!out || outlen < 8) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    root[0] = letter; root[1] = ':'; root[2] = '\\'; root[3] = 0;
    if (GetDriveTypeA(root) == DRIVE_CDROM) { type = 5; removable = 1; }
    memset(&r, 0, sizeof r);
    r.eax = 0x4408; r.ebx = (DWORD)((letter | 32) - 'a' + 1); r.flags = 1;
    if ((DeviceIoControl)(vw, 1 /* VWIN32_DIOC_DOS_IOCTL */, &r, sizeof r, &r, sizeof r, &cb, NULL) && !(r.flags & 1))
        removable = (r.eax & 0xFFFF) == 0;
    man[0] = prod[0] = rev[0] = 0;
    vol9_device(letter, man, prod, rev, sizeof man, &bus);
    memset(blob, 0, sizeof blob);
    *(DWORD *)(d + 0) = 40;
    d[8] = (BYTE)type; d[10] = (BYTE)removable;
    *(DWORD *)(d + 28) = bus;
    if (man[0]) { for (i = 0; man[i]; i++) d[total + i] = (BYTE)man[i]; *(DWORD *)(d + 12) = total; total += (DWORD)i + 1; }
    if (prod[0]) { for (i = 0; prod[i]; i++) d[total + i] = (BYTE)prod[i]; *(DWORD *)(d + 16) = total; total += (DWORD)i + 1; }
    if (rev[0]) { for (i = 0; rev[i]; i++) d[total + i] = (BYTE)rev[i]; *(DWORD *)(d + 20) = total; total += (DWORD)i + 1; }
    *(DWORD *)(d + 4) = total;
    if (outlen > total) outlen = total;
    memcpy(out, d, outlen);
    if (ret) *ret = outlen;
    return TRUE;
}

REXAPI DWORD WINAPI rex_SetFilePointer(HANDLE h, LONG lo, PLONG hi, DWORD how)            /* (taken over on 9x only: a disk's position) */
{
    BOOL r; LONGLONG now = 0;
    if (!g_dk245n || !rexsh_dk9_seek(h, hi ? (LONGLONG)*hi << 32 | (DWORD)lo : (LONGLONG)lo, how, &now, &r)) return (SetFilePointer)(h, lo, hi, how);
    if (!r) return INVALID_SET_FILE_POINTER;
    if (hi) *hi = (LONG)(now >> 32);
    else if (now >> 32) { SetLastError(ERROR_INVALID_PARAMETER); return INVALID_SET_FILE_POINTER; }
    return (DWORD)now;
}
int rexsh_old_ntfs_ok(HANDLE h);
static BOOL dio26(HANDLE h, DWORD code, LPVOID in, DWORD inlen, LPVOID out, DWORD outlen, LPDWORD ret, LPOVERLAPPED ov);
REXAPI BOOL WINAPI rex_DeviceIoControl(HANDLE h, DWORD code, LPVOID in, DWORD inlen, LPVOID out, DWORD outlen,
                                       LPDWORD ret, LPOVERLAPPED ov)
{
    int z = rexsh_vol_lazy(h);                                                       /* a volume opened to ask something (shimapi492.c) */
    if (z) {
        BOOL ok; HANDLE v;
        if (z == 1 && code >> 16 != 9 && !(code & 0x8000)) {                          /* not for the file system, nothing that needs the right to write */
            ok = dio26(h, code, in, inlen, out, outlen, ret, ov);
            if (ok || GetLastError() != ERROR_ACCESS_DENIED) return ok;
        }
        if ((v = rexsh_vol_real(h)) == NULL) return FALSE;
        return dio26(v, code, in, inlen, out, outlen, ret, ov);
    }
    return dio26(h, code, in, inlen, out, outlen, ret, ov);
}
static BOOL dio26(HANDLE h, DWORD code, LPVOID in, DWORD inlen, LPVOID out, DWORD outlen, LPDWORD ret, LPOVERLAPPED ov)
{
    BOOL ok; DWORD e, none, ask, prop26; int r; char letter; BYTE req[64];
    if (code == 0x00090018UL /* FSCTL_LOCK_VOLUME */ && !is9x26() && !rexsh_old_ntfs_ok(h)) { SetLastError(ERROR_ACCESS_DENIED); return FALSE; }      /* an NTFS volume of the old kind: the user is asked (shimapi493.c) */
    if (g_dk245n && is9x26()) {
        if ((code == 0x0004D028UL || code == 0x0004D02CUL || code == 0x0004D030UL) && rexsh_dk9_first(h, NULL) && (r = rexsh_atactl(h, code, in, inlen, out, outlen, ret)) != 0) return r > 0;      /* ATA commands for a disk */
        if (rexsh_dk9_ctl(h, code, in, inlen, (BYTE *)out, outlen, ret, &ok)) {
            if (!ok && (code == 0x00074080UL || code == 0x0007C084UL || code == 0x0007C088UL) && GetLastError() != ERROR_INVALID_FUNCTION && (r = rexsh_smart9(h, code, in, inlen, out, outlen, ret)) != 0) return r > 0;
            return ok;
        }
    }
    if (is9x26() && (letter = vol9_letter(h)) != 0) {
        if (code == IOCTL_STORAGE_QUERY_PROPERTY_26) return vol9_query(h, letter, (const DWORD *)in, inlen, (BYTE *)out, outlen, ret);
        SetLastError(ERROR_INVALID_FUNCTION);
        return FALSE;
    }
    if (ov && !is9x26() && rexsh_port_io(code >> 16 == 9 ? IO26_FS : IO26_DEV, h, in, inlen, out, outlen, code, ov, ret, &ok)) return ok;
    if (is9x26() && (r = rexsh_usb_ioctl(h, code, in, inlen, out, outlen, ret, ov)) != 0) return r > 0;      /* a USB hub or controller (WINUSB's tree) */
    if (!stor26()) { BEGIN26(ov); ok = (DeviceIoControl)(h, code, in, inlen, out, outlen, ret, ov); GOING26(ok, h, ov); return ok; }
    if ((r = rexsh_usb_ioctl(h, code, in, inlen, out, outlen, ret, ov)) != 0) return r > 0;
    if ((code & 0xFFFFFFF3UL) == 0x000900A0UL || code == 0x000900ACUL || code == 0x000900A8UL) { r = rexsh_junc_ctl(h, code, in, inlen, out, outlen, ret); if (r) { if (r > 0 && ov) { ov->Internal = 0; ov->InternalHigh = ret ? *ret : 0; if (ov->hEvent) SetEvent(ov->hEvent); } return r > 0; } }      /* junctions */
    if (!ret && !ov) ret = &none;                                                    /* every NT before Vista writes there whatever it is; programs of today pass NULL (Rufus) */
    prop26 = code == IOCTL_STORAGE_QUERY_PROPERTY_26 && in && inlen >= 8 && ((const DWORD *)in)[1] <= 1 ? *(const DWORD *)in : 0;
    ask = !ov && in && (code == 0x0007C088UL || code == 0x0004D008UL) ? inlen < sizeof req ? inlen : sizeof req : 0; if (ask) memcpy(req, in, ask);      /* (request and answer may be one buffer) */
    BEGIN26(ov); ok = (DeviceIoControl)(h, code, in, inlen, out, outlen, ret, ov); GOING26(ok, h, ov);
    if (ok && code == IOCTL_STORAGE_QUERY_PROPERTY_26 && prop26 >= 2 && !(ret ? *ret : ov ? (DWORD)ov->InternalHigh : 0)) {
        /* XP's drivers say yes to every question they do not know, and write nothing (measured on XP SP3: properties 2 to 13,
         * 0 bytes).  balenaEtcher took the size of a sector (property 6) from there: whatever its stack held */
        rexsh_trace("disk property: the driver said yes and gave nothing, not taken", NULL, prop26, outlen);
        if (ret) *ret = 0; ok = FALSE; SetLastError(ERROR_INVALID_FUNCTION);      /* (what the disk itself has told is asked for below: shimapi324.c) */
    }
    if (ok) { if (ask) rexsh_atamend(h, code, req, ask, out, outlen); if (code == 0x00070000UL && !ov && out && outlen >= 24) rexsh_diskcyl(h, out); else if ((code == 0x0007400CUL || code == 0x00074004UL) && !ov && out && ret) rexsh_partnum(h, code, out, *ret); return ok; }
    if ((e = GetLastError()) == ERROR_IO_PENDING) return ok;
    r = rexsh_usbex(h, code, in, inlen, out, outlen, ret);
    if (!r) { SetLastError(e); r = rexsh_atactl(h, code, in, inlen, out, outlen, ret); }
    if (!r) { SetLastError(e); r = rexsh_diskctl(h, code, in, inlen, out, outlen, ret); }
    if (r > 0) { if (ov) { ov->Internal = 0; ov->InternalHigh = ret ? *ret : 0; if (ov->hEvent) SetEvent(ov->hEvent); } return TRUE; }
    if (!r) SetLastError(e);
    rexsh_trace("DeviceIoControl refused: code, error", NULL, code, GetLastError());
    return FALSE;
}

/* asked by RexWantsOverride (shimapi17.c): these names are taken over on NT 3.x */
int rexsh_devpath_override(const char *name)
{
    int i;
    if (stor26() && !rexl_ncmp(name, "DeviceIoControl")) return 1;     /* NT 3.x and 4.0 */
    if (is9x26())                                    /* positioned I/O, drive handles; the pipe names: shimapi30.c */
        return !rexl_ncmp(name, "ReadFile") || !rexl_ncmp(name, "WriteFile") || !rexl_ncmp(name, "DeviceIoControl") || !rexl_ncmp(name, "SetFilePointer");
    if (!old26()) return 0;
    if (!rexl_ncmp(name, "ReadFile") || !rexl_ncmp(name, "WriteFile")) return 1;
    if (!rexl_ncmp(name, "ConnectNamedPipe") || !rexl_ncmp(name, "CloseHandle")) return 1;
    for (i = 0; i < (int)(sizeof NAMES26 / sizeof NAMES26[0]); i++)
        if (!rexl_ncmp(name, NAMES26[i])) return 1;
    return 0;
}

/* the other calls that may be on their way for a while: the same note (NT 3.1) */
REXAPI BOOL WINAPI rex_WaitCommEvent(HANDLE h, LPDWORD ev, LPOVERLAPPED ov) { BOOL r; BEGIN26(ov); r = (WaitCommEvent)(h, ev, ov); GOING26(r, h, ov); return r; }
