/*
 * shimapi460.c - RetroExtender shim, batch 460: a program does not put its files in the place of Windows' own
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * A set-up made for another Windows brings that one's drivers along.  VMware 1.0 put the CDAUDIO.SYS of NT 4.0 over the one of
 * NT 3.51, and Windows did not start any more.  Here it is done for every program, on every Windows up to XP:
 *
 *  which files   the drivers, the kernel and what starts with it (place460); not the DLLs programs share (MFC42, MSVCRT, COMCTL32).
 *  whose         Windows' own: Microsoft's, a product with "Windows" in its name (rexfver.h).  A driver of another maker, the
 *                program's own from an earlier version for one, is replaced as ever.
 *  by what       a file of Microsoft for this very Windows (a service pack, a repair), or one that belongs to no Windows
 *                (DirectX), may come in.  Any other goes to _REX\NAME.PRG beside it, and the program hears that all went well.
 *
 * Windows' file is not touched at all: a file that is copied or moved is looked at before; one that a program writes itself is
 * written to _REX\NAME.PRG and put in place when it is closed, if it may.  Moving Windows' file away copies it, deleting it does nothing.
 *
 * (.PRG, not .NEW: rexsys.c takes up the .NEW files when the library they wait for has come.)
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "../common/rexlegacy.h"
/* the system's functions, not REXSHIM's: those ask here */
#undef CreateFileA
#undef CopyFileA
#undef DeleteFileA
#undef MoveFileExA
#undef CreateDirectoryA
#undef SetFileAttributesA
#undef GetFileAttributesA
#include "../common/rexfver.h"
#define REXAPI

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
void rexsh_sys_before(const WCHAR *p); void rexsh_cpl_put(const WCHAR *p);                        /* shimapi159.c */

typedef struct O460 { struct O460 *next; HANDLE h; int lz; char to[MAX_PATH], prg[MAX_PATH]; } O460;
static O460 *g_o460; static CRITICAL_SECTION g_cs460; static LONG g_csi460;
static void lock460(void) { rexl_cs_once(&g_csi460, &g_cs460); EnterCriticalSection(&g_cs460); }

/* Windows 2000 and XP watch over these files themselves (OSFPROT: the old one is back after 5 or 6 seconds) and do not want this;
 * it is done there all the same, so that nothing stands in its place meanwhile.  Later ones do not let it happen. */
static int on460(void) { DWORD v = GetVersion(); return (v & 0x80000000UL) || LOBYTE(LOWORD(v)) <= 5; }
static int is9x460(void) { return (GetVersion() & 0x80000000UL) != 0; }

/* the full name, without \\?\ and \??\; NULL: none, or not on a drive */
static char *full460(const char *p, char *out)
{
    char *fp, *q; DWORD n;
    if (!p) return NULL;
    if (p[0] == '\\' && (p[1] == '\\' || p[1] == '?') && p[2] == '?' && p[3] == '\\') p += 4;
    n = GetFullPathNameA(p, MAX_PATH, out, &fp);
    if (n < 4 || n >= MAX_PATH || out[1] != ':') return NULL;
    for (q = out; *q; q++) if (*q == '/') *q = '\\';
    return out;
}
static int in460(const char *list, const char *n)               /* "a|b|c|" */
{
    int i;
    for (;;) {
        for (i = 0; n[i] && osv_up((unsigned char)n[i]) == list[i]; i++) ;
        if (!n[i] && list[i] == '|') return 1;
        while (*list && *list != '|') list++;
        if (!*list || !*++list) return 0;
    }
}
static int ext460(const char *n, const char *e) { int k = lstrlenA(n), m = lstrlenA(e); return k > m && !lstrcmpiA(n + k - m, e); }
/* 0: no place of interest; 1: Windows' file if its version block says so; 2: always Windows' (files without a version block) */
static int place460(const char *f)
{
    char s[MAX_PATH]; const char *n; int k, w;
    if (ext460(f, ".tmp") || ext460(f, ".txt")) return 0;
    k = (int)GetSystemDirectoryA(s, MAX_PATH); if (k <= 0 || k >= MAX_PATH - 1) return 0;
    s[k] = 0; n = f + k + 1;
    if (lstrlenA(f) > k + 1 && f[k] == '\\') {
        char c = f[k]; int same; char t[MAX_PATH]; memcpy(t, f, (size_t)k); t[k] = 0; same = !lstrcmpiA(t, s); (void)c;
        if (same) {
            const char *b = n, *q; for (q = n; *q; q++) if (*q == '\\') b = q + 1;
            if (is9x460()) {
                if (b == n) return in460("VMM32.VXD|", b) ? 2 : ext460(b, ".vxd") || ext460(b, ".drv") || in460("KRNL386.EXE|USER.EXE|GDI.EXE|KERNEL32.DLL|USER32.DLL|GDI32.DLL|ADVAPI32.DLL|MSGSRV32.EXE|MPREXE.EXE|", b);
                memcpy(t, n, (size_t)(b - n)); t[b - n - 1] = 0;
                if (!ext460(b, ".vxd") && !ext460(b, ".pdr") && !ext460(b, ".mpd") && !ext460(b, ".386")) return 0;        /* (not a copy kept as .OLD) */
                return !lstrcmpiA(t, "IOSUBSYS") ? 1 : !lstrcmpiA(t, "VMM32") ? (in460("VMM.VXD|IOS.VXD|", b) ? 2 : 1) : 0;
            }
            if (b == n) return ext460(b, ".sys") || in460("NTOSKRNL.EXE|NTKRNLPA.EXE|NTKRNLMP.EXE|NTDLL.DLL|KERNEL32.DLL|USER32.DLL|GDI32.DLL|ADVAPI32.DLL|RPCRT4.DLL|CSRSS.EXE|CSRSRV.DLL|"
                "BASESRV.DLL|WINSRV.DLL|SMSS.EXE|WINLOGON.EXE|LSASS.EXE|LSASRV.DLL|SAMSRV.DLL|SERVICES.EXE|SCREG.EXE|AUTOCHK.EXE|HAL.DLL|VGA.DLL|FRAMEBUF.DLL|", b);
            memcpy(t, n, (size_t)(b - n)); t[b - n - 1] = 0;
            return !lstrcmpiA(t, "DRIVERS") && ext460(b, ".sys");
        }
    }
    /* the drivers of the WDM of Windows 98, and what DOS loads in front of it */
    if (is9x460()) {
        w = (int)GetWindowsDirectoryA(s, MAX_PATH - 20); if (w <= 0 || w >= MAX_PATH - 20) return 0;
        if (lstrlenA(f) > w + 1 && f[w] == '\\') {
            char t[MAX_PATH]; memcpy(t, f, (size_t)w); t[w] = 0;
            if (!lstrcmpiA(t, s)) {
                n = f + w + 1; if (!strchr(n, '\\')) return in460("HIMEM.SYS|IFSHLP.SYS|DBLBUFF.SYS|", n) ? 2 : 0;
                memcpy(t, n, 17); t[17] = 0; if (!lstrcmpiA(t, "SYSTEM32\\DRIVERS\\") && !strchr(n + 17, '\\') && ext460(n, ".sys")) return in460("USBD.SYS|", n + 17) ? 2 : 1;
            }
        }
    }
    /* what starts Windows, in the root of its drive */
    if (f[2] == '\\' && !strchr(f + 3, '\\')) return in460(is9x460() ? "IO.SYS|" : "NTLDR|NTDETECT.COM|", f + 3) ? 2 : 0;
    return 0;
}
static BYTE *load460(const char *f, DWORD *n)
{
    HANDLE h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); BYTE *b = NULL; DWORD got = 0;
    if (h == INVALID_HANDLE_VALUE) return NULL;
    *n = GetFileSize(h, NULL);
    if (*n && *n < 0x1000000UL && (b = (BYTE *)HeapAlloc(GetProcessHeap(), 0, *n)) != NULL && (!ReadFile(h, b, *n, &got, NULL) || got != *n)) { HeapFree(GetProcessHeap(), 0, b); b = NULL; }
    CloseHandle(h);
    return b;
}
static void beside460(const char *f, char *dir, char *o, const char *ext)      /* dir: ...\_REX, o: ...\_REX\NAME.EXT (ext NULL: the name as it is) */
{
    const char *b = f, *q; char *e; int k;
    for (q = f; *q; q++) if (*q == '\\') b = q + 1;
    k = (int)(b - f); memcpy(dir, f, (size_t)k); lstrcpyA(dir + k, "_REX"); wsprintfA(o, "%s\\%s", dir, b);
    if (ext) { for (e = NULL, q = o + k + 5; *q; q++) if (*q == '.') e = o + (q - o); if (e) lstrcpyA(e, ext); else lstrcatA(o, ext); }
}
/* f (full name) is there and Windows' own */
static int own460(const char *f, int *place)
{
    char d[MAX_PATH + 8], o[MAX_PATH + 16]; BYTE *b; DWORD n = 0; REX_OSVER_INFO v; int k;
    if (lstrlenA(f) > MAX_PATH - 12 || (k = place460(f)) == 0 || GetFileAttributesA(f) == 0xFFFFFFFFUL) return 0;
    if (place) *place = k;
    if (k == 2) return 1;
    beside460(f, d, o, NULL); if (GetFileAttributesA(o) != 0xFFFFFFFFUL) return 0;           /* prepared by RetroExtender: a program's */
    b = load460(f, &n); if (!b) return 0;
    osv_read(b, (long)n, &v); HeapFree(GetProcessHeap(), 0, b);
    return v.windows;
}
/* s, perhaps packed, to t; its length, < 0: not done */
static LONG lzcopy460(const char *s, const char *t)
{
    typedef INT (WINAPI *PO)(LPSTR, LPOFSTRUCT, WORD); typedef LONG (WINAPI *PC)(INT, INT); typedef void (WINAPI *PL)(INT);
    HMODULE m = LoadLibraryA("LZ32.DLL"); PO op; PC cp; PL cl; OFSTRUCT x; INT i, o; LONG r = -1;
    if (!m) return -1;
    op = (PO)GetProcAddress(m, "LZOpenFileA"); cp = (PC)GetProcAddress(m, "LZCopy"); cl = (PL)GetProcAddress(m, "LZClose");
    if (op && cp && cl && (i = op((LPSTR)s, &x, OF_READ)) >= 0) { if ((o = op((LPSTR)t, &x, OF_CREATE | OF_WRITE)) >= 0) { r = cp(i, o); cl(o); } cl(i); }
    FreeLibrary(m);
    return r;
}
/* may s come into the place of d, Windows' own? */
static int fits460(const char *s, const char *d)
{
    BYTE *a, *b; DWORD n = 0, m = 0, w = GetVersion(); REX_OSVER_INFO v, c; int r = 0, nt;
    a = load460(s, &n);
    if (a && n > 14 && (!memcmp(a, "SZDD", 4) || !memcmp(a, "KWAJ", 4) || !memcmp(a, "MSCF", 4))) {          /* packed: what is in it? */
        char t[MAX_PATH], p[MAX_PATH]; LONG k = -1; r = !memcmp(a, "MSCF", 4); HeapFree(GetProcessHeap(), 0, a);
        if (r) { rexsh_trace("Windows' own file: a cabinet is to come over it, not looked into", s, 0, 0); return 1; }
        if (!GetTempPathA(MAX_PATH - 16, p) || !GetTempFileNameA(p, "rxo", 0, t)) return 1;
        k = lzcopy460(s, t); r = k > 0 ? fits460(t, d) : 1; DeleteFileA(t); return r;
    } b = load460(d, &m); memset(&v, 0, sizeof v); memset(&c, 0, sizeof c);
    if (a && b && n == m && !memcmp(a, b, n)) r = 1;
    if (a) { osv_read(a, (long)n, &v); HeapFree(GetProcessHeap(), 0, a); }
    if (b) { osv_read(b, (long)m, &c); HeapFree(GetProcessHeap(), 0, b); }
    if (r || !a) return 1;                                      /* (the same; or not to be read: what the system says to it) */
    if (!v.ms) return 0;
    if (!v.os) return !osv_has(v.product, "WINDOWS NT") || !is9x460();       /* DirectX, the multimedia files */
    nt = v.major >= 5 || osv_has(v.product, "NT(") || osv_has(v.product, " NT");         /* (from 2000 on without the letters, and 9x never came to 5) */
    if (is9x460() ? nt : !nt) return 0;                         /* NT 4.0 and Windows 95 are both 4.0 */
    if (c.found && v.major == c.major && v.minor == c.minor) return 1;       /* (Windows 98 has files of 4.0, 4.71 and 4.80 as well) */
    if (v.major != LOBYTE(LOWORD(w))) return 0;
    return is9x460() && HIBYTE(LOWORD(w)) == 0 ? v.minor < 10 : v.minor == HIBYTE(LOWORD(w));           /* (Windows 95's later editions: 4.03) */
}
/* Windows' files a program believes it has deleted or moved away: what comes to such a name is new to it */
static char *g_gone460[32]; static LONG g_ngone460;
static int gone460(const char *f, int add)
{
    int i, r = 0; char *p;
    if (!add && !g_ngone460) return 0;
    lock460();
    for (i = 0; i < g_ngone460 && !r; i++) r = !lstrcmpiA(g_gone460[i], f);
    if (add && !r && g_ngone460 < 32 && (p = (char *)HeapAlloc(GetProcessHeap(), 0, (DWORD)lstrlenA(f) + 1)) != NULL) { lstrcpyA(p, f); g_gone460[g_ngone460++] = p; }
    LeaveCriticalSection(&g_cs460);
    return r;
}
static int aside460(const char *s, const char *d)
{
    char dir[MAX_PATH + 8], o[MAX_PATH + 16]; DWORD e = GetLastError();
    beside460(d, dir, o, ".PRG"); CreateDirectoryA(dir, NULL); SetFileAttributesA(o, FILE_ATTRIBUTE_NORMAL);
    if (s) CopyFileA(s, o, FALSE);
    rexsh_trace("Windows' own file stays, the program's is set aside", o, 0, 0);
    SetLastError(e); return 1;
}
int rexsh_osf_gone_a(const char *f);
/* a file that may come, to a name whose file is gone to the program (and is there) */
static BOOL over460(const char *s, const char *d) { WCHAR w[MAX_PATH]; if (MultiByteToWideChar(CP_ACP, 0, d, -1, w, MAX_PATH)) rexsh_sys_before(w); SetFileAttributesA(d, FILE_ATTRIBUTE_NORMAL); return CopyFileA(s, d, FALSE); }
/* op 1: s is copied over d.  2: s is moved to d (fl: MoveFileEx).  3: s is deleted.
 * 0: the system does it; 1: done, TRUE; -1: done, FALSE */
REXAPI int WINAPI rex_RexOsFile(int op, const char *s, const char *d, DWORD fl)
{
    char a[MAX_PATH], b[MAX_PATH]; DWORD e = GetLastError(); int r = 0;
    if (op == 4) return rexsh_osf_gone_a(s);                  /* (for REXUNI) */
    if (!on460() || !s || !full460(s, a) || (d && !full460(d, b))) { SetLastError(e); return 0; }
    if (op == 1) { if (d && own460(b, NULL)) { if (!fits460(a, b)) r = aside460(a, b); else if (gone460(b, 0)) return over460(a, b) ? 1 : -1; } }
    else if (op == 2) {
        if (own460(a, NULL)) {                                /* Windows' own is moved away */
            if (d && !CopyFileA(a, b, !(fl & 1))) return -1;
            rexsh_trace("Windows' own file stays (it was to be moved away)", a, fl, 0); if (!(fl & 4)) gone460(a, 1); r = 1;
        } else if (d && ((fl & 1) || gone460(b, 0)) && own460(b, NULL)) {
            if (!fits460(a, b)) r = aside460(a, b); else if (gone460(b, 0) && !(fl & 4)) { if (!over460(a, b)) return -1; r = 1; }
            if (r && !DeleteFileA(a) && (fl & 4) && !is9x460()) MoveFileExA(a, NULL, 4);
        }
    } else if (op == 3 && own460(a, NULL)) { rexsh_trace("Windows' own file stays (it was to be deleted)", a, 0, 0); gone460(a, 1); r = 1; }
    SetLastError(r ? 0 : e);
    return r;
}
static const char *nar460(const WCHAR *w, char *a) { return w && WideCharToMultiByte(CP_ACP, 0, w, -1, a, MAX_PATH, NULL, NULL) ? a : NULL; }
int rexsh_osf_w(int op, const WCHAR *s, const WCHAR *d, DWORD fl)
{
    char a[MAX_PATH], b[MAX_PATH]; const char *x, *y;
    if (!on460()) return 0;
    x = nar460(s, a); y = nar460(d, b);
    return x && (!d || y) ? rex_RexOsFile(op, x, y, fl) : 0;
}

/* ReplaceFile: from in the place of to, whose old state goes to keep */
int rexsh_osf_replace(const WCHAR *to, const WCHAR *from, const WCHAR *keep)
{
    char t[MAX_PATH], f[MAX_PATH], k[MAX_PATH]; const char *x, *y, *z; int r;
    if (!on460()) return 0;
    x = nar460(from, f); y = nar460(to, t); z = nar460(keep, k); if (!x || !y) return 0;
    r = rex_RexOsFile(2, x, y, 1);
    if (r > 0 && z) CopyFileA(y, z, FALSE);
    return r;
}

/* ---- a program writes the file itself ---- */
/* f is there, and gone to the program: CREATE_NEW and "fail if it is there" hold for one that was deleted */
int rexsh_osf_gone_a(const char *f) { char a[MAX_PATH]; DWORD e; int r; if (!g_ngone460 || !f) return 0; e = GetLastError(); r = full460(f, a) && gone460(a, 0); SetLastError(e); return r; }
int rexsh_osf_gone_w(const WCHAR *f) { char a[MAX_PATH]; return g_ngone460 && nar460(f, a) && rexsh_osf_gone_a(a); }
/* f is to be written anew: the name to write to instead goes to to.  0: write to it.  (A file in use: the system says so, the
 * program then has it exchanged at the next start, which comes by rexsh_osf_pending or rexsh_osf_wininit.) */
int rexsh_osf_new_a(const char *f, char *to)
{
    char a[MAX_PATH], dir[MAX_PATH + 8], o[MAX_PATH + 16]; DWORD e = GetLastError(); int r = 0;
    if (on460() && f && full460(f, a) && own460(a, NULL)) {
        HANDLE h; DWORD at = GetFileAttributesA(a); if (at & FILE_ATTRIBUTE_READONLY) SetFileAttributesA(a, FILE_ATTRIBUTE_NORMAL);
        h = CreateFileA(a, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
        if (at & FILE_ATTRIBUTE_READONLY) SetFileAttributesA(a, at);
        if (h == INVALID_HANDLE_VALUE) { SetLastError(e); return 0; }
        beside460(a, dir, o, ".PRG"); CreateDirectoryA(dir, NULL); SetFileAttributesA(o, FILE_ATTRIBUTE_NORMAL);
        if (lstrlenA(o) < MAX_PATH) { lstrcpyA(to, o); r = 1; }
    }
    SetLastError(e); return r;
}
int rexsh_osf_new_w(const WCHAR *f, WCHAR *to) { char a[MAX_PATH], o[MAX_PATH]; const char *x; return on460() && (x = nar460(f, a)) != NULL && rexsh_osf_new_a(x, o) && MultiByteToWideChar(CP_ACP, 0, o, -1, to, MAX_PATH); }
static void open460(HANDLE h, int lz, const char *f, const char *prg)
{
    O460 *o; DWORD e = GetLastError();
    o = (O460 *)HeapAlloc(GetProcessHeap(), 0, sizeof *o); if (!o) return;
    if (!full460(f, o->to) || lstrlenA(prg) >= MAX_PATH) { HeapFree(GetProcessHeap(), 0, o); return; }
    lstrcpyA(o->prg, prg); o->h = h; o->lz = lz;
    lock460(); o->next = g_o460; g_o460 = o; LeaveCriticalSection(&g_cs460);
    SetLastError(e);
}
void rexsh_osf_opened_a(HANDLE h, const char *f, const char *prg) { if (h != INVALID_HANDLE_VALUE) open460(h, 0, f, prg); }
void rexsh_osf_opened_w(HANDLE h, const WCHAR *f, const WCHAR *prg) { char a[MAX_PATH], b[MAX_PATH]; if (h != INVALID_HANDLE_VALUE && nar460(f, a) && nar460(prg, b)) open460(h, 0, a, b); }
static O460 *take460(HANDLE h, int lz)
{
    O460 **q, *o;
    if (!g_o460) return NULL;
    lock460(); for (q = &g_o460; (o = *q) != NULL && (o->h != h || o->lz != lz); q = &o->next) ; if (o) *q = o->next; LeaveCriticalSection(&g_cs460);
    return o;
}
/* it is written: into its place, if it may */
static void done460(O460 *o)
{
    DWORD e = GetLastError(); WCHAR w[MAX_PATH];
    if (fits460(o->prg, o->to)) {
        if (MultiByteToWideChar(CP_ACP, 0, o->to, -1, w, MAX_PATH)) rexsh_sys_before(w); else w[0] = 0;
        SetFileAttributesA(o->to, FILE_ATTRIBUTE_NORMAL);
        if (CopyFileA(o->prg, o->to, FALSE)) { DeleteFileA(o->prg); if (w[0]) rexsh_cpl_put(w); }
    } else rexsh_trace("Windows' own file stays, the program's is set aside", o->prg, 0, 0);
    HeapFree(GetProcessHeap(), 0, o); SetLastError(e);
}
/* WININIT.INI written as a text: the lines of its [rename] that would harm go when it is closed */
static void ini460(const char *f)
{
    DWORD n = 0, e = GetLastError(), g; char *b = (char *)load460(f, &n), *o, *p, *q, *t, c; int in = 0, cut = 0, k = 0;
    if (b && (o = (char *)HeapAlloc(GetProcessHeap(), 0, n + 2)) != NULL) {
        for (p = b; p < b + n; p = q) {
            char l[2 * MAX_PATH + 8]; int m, drop = 0;
            for (q = p; q < b + n && *q != '\n'; q++) ; if (q < b + n) q++;
            m = (int)(q - p); if (m < (int)sizeof l) {
                memcpy(l, p, (size_t)m); while (m && (l[m - 1] == '\n' || l[m - 1] == '\r' || l[m - 1] == ' ')) m--; l[m] = 0;
                if (l[0] == '[') in = !lstrcmpiA(l, "[rename]");
                else if (in && l[0] != ';' && (t = strchr(l, '=')) != NULL) {
                    char *a = t + 1; while (t > l && t[-1] == ' ') t--; c = *t; *t = 0; (void)c; while (*a == ' ') a++;
                    drop = (lstrcmpiA(l, "NUL") ? rex_RexOsFile(2, a, l, 1 | 4) : rex_RexOsFile(3, a, NULL, 0)) > 0;
                }
            }
            if (drop) cut = 1; else { memcpy(o + k, p, (size_t)(q - p)); k += (int)(q - p); }
        }
        if (cut) { HANDLE h = CreateFileA(f, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL); if (h != INVALID_HANDLE_VALUE) { WriteFile(h, o, (DWORD)k, &g, NULL); CloseHandle(h); } }
        HeapFree(GetProcessHeap(), 0, o);
    }
    if (b) HeapFree(GetProcessHeap(), 0, b);
    SetLastError(e);
}
void rexsh_osf_ini(HANDLE h, const char *f) { DWORD e = GetLastError(); int n = f && h != INVALID_HANDLE_VALUE && is9x460() ? lstrlenA(f) : 0; if (n >= 11 && !lstrcmpiA(f + n - 11, "WININIT.INI")) open460(h, 2, f, ""); SetLastError(e); }
int rexsh_osf_close(HANDLE h, BOOL *r)
{
    O460 *o; int ini = 0;
    if (!g_o460) return 0;
    if ((o = take460(h, 0)) == NULL) { if ((o = take460(h, 2)) == NULL) return 0; ini = 1; }
    *r = (CloseHandle)(h);
    if (ini) { ini460(o->to); HeapFree(GetProcessHeap(), 0, o); } else done460(o);
    return 1;
}

/* ---- LZ32 and VERSION.DLL ---- */
/* a file opened to be written with LZOpenFile: the handle is LZ32's */
int rexsh_osf_lz(const char *f, WORD m, char *to) { return (m & 0x1000 /* OF_CREATE */) && rexsh_osf_new_a(f, to); }
void rexsh_osf_lzopen(INT h, const char *f, const char *prg) { if (h >= 0) open460((HANDLE)(LONG_PTR)h, 1, f, prg); }
void *rexsh_osf_lztake(INT h) { return take460((HANDLE)(LONG_PTR)h, 1); }          /* LZClose (shimapi106.c) */
void rexsh_osf_lzdone(void *o) { done460((O460 *)o); }
/* VerInstallFile (s, sd: name and folder of the source, perhaps packed; d, dd: of the file): 1, it stays */
int rexsh_osf_ver(const char *s, const char *sd, const char *d, const char *dd)
{
    char a[MAX_PATH], f[MAX_PATH], to[MAX_PATH];
    if (!on460() || !s || !sd || !d || !dd || lstrlenA(s) + lstrlenA(sd) > MAX_PATH - 2 || lstrlenA(d) + lstrlenA(dd) > MAX_PATH - 2) return 0;
    wsprintfA(a, "%s%s%s", dd, *dd && dd[lstrlenA(dd) - 1] != '\\' ? "\\" : "", d); if (!rexsh_osf_new_a(a, to)) return 0;
    full460(a, f); wsprintfA(a, "%s%s%s", sd, *sd && sd[lstrlenA(sd) - 1] != '\\' ? "\\" : "", s);
    if (lzcopy460(a, to) < 0 || fits460(to, f)) { DeleteFileA(to); return 0; }
    rexsh_trace("Windows' own file stays, the program's is set aside", to, 0, 0);
    return 1;
}

/* ---- what is to be done at the next start ---- */
/* PendingFileRenameOperations (NT), n letters: pairs of names, "\??\from", "!\??\to" ("" deletes).  A pair that would harm goes; the new length */
DWORD rexsh_osf_pending(WCHAR *w, DWORD n)
{
    DWORD at = 0, out = 0, a, b, e, i; int r, bang;
    if (!on460()) return n;
    while (at < n && w[at]) {
        a = at; while (at < n && w[at]) at++; b = ++at; while (at < n && w[at]) at++; e = ++at;
        if (e > n) { e = n; }
        bang = b < n && w[b] == '!';
        r = b >= n ? 0 : w[b] ? rexsh_osf_w(2, w + a, w + b + bang, 1 | 4) : rexsh_osf_w(3, w + a, NULL, 0);
        if (r <= 0) { for (i = a; i < e; i++) w[out++] = w[i]; }
    }
    if (out < n) w[out++] = 0;
    return out;
}
/* [rename] of WININIT.INI (9x): key is the new name, val the file there is; "NUL" deletes.  1: not written */
int rexsh_osf_wininit(const char *sec, const char *key, const char *val, const char *file)
{
    int n = file ? lstrlenA(file) : 0;
    if (!on460() || !is9x460() || !sec || !key || !val || n < 11 || lstrcmpiA(file + n - 11, "WININIT.INI") || lstrcmpiA(sec, "rename")) return 0;
    return (lstrcmpiA(key, "NUL") ? rex_RexOsFile(2, val, key, 1 | 4) : rex_RexOsFile(3, val, NULL, 0)) > 0;
}

/* ---- the set-up functions of Windows itself (SETUPAPI.DLL of 95 - NT 4.0) copy for the program: its queue asks before each file ---- */
typedef struct { const void *target, *source; UINT err; DWORD flags; } FP460;       /* FILEPATHS */
/* SetupDefaultQueueCallback (shimapi112.c) is asked msg: 1, the file is to be left out (FILEOP_SKIP) */
int rexsh_osf_queue(UINT msg, UINT_PTR p1, int wide)
{
    const FP460 *q = (const FP460 *)p1; int op; const void *s, *d;
    if (!on460() || !q || (msg != 0x0B /* SPFILENOTIFY_STARTCOPY */ && msg != 5 /* STARTDELETE */ && msg != 8 /* STARTRENAME */)) return 0;
    op = msg == 0x0B ? 1 : msg == 5 ? 3 : 2; s = op == 3 ? q->target : q->source; d = op == 3 ? NULL : q->target;
    return (wide ? rexsh_osf_w(op, (const WCHAR *)s, (const WCHAR *)d, 1) : rex_RexOsFile(op, (const char *)s, (const char *)d, 1)) > 0;
}
