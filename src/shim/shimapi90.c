/*
 * shimapi90.c - RetroExtender shim, batch 90: long file names on the FAT
 *               drives of Windows NT 3.1
 * by ages2001
 *
 * The FAT file system of Windows NT 3.1 keeps 8.3 names only (long names on
 * FAT came with NT 3.5).  Programs and their setups use long names all the
 * time - "C:\Program Files\HxD", "Notepad++", "HxD Hex Editor" - and NT 3.1
 * refuses them: Inno Setup, "Setup was unable to create the directory
 * C:\Program Files.  Error 123".
 *
 * On such a drive REXSHIM gives each long name a short one, as the later
 * systems do ("Program Files" -> PROGRA~1), and keeps the pairs in a hidden
 * file of the directory, _REXLFN.TXT (one "SHORT<tab>Long name" line each,
 * UTF-8).  The path-taking file functions (shimapi26.c and the batches that
 * use rexsh_devpath) open the short names; FindFirstFile / FindNextFile
 * answer the long name with the short one as cAlternateFileName and do not
 * show _REXLFN.TXT.  A name that is a valid 8.3 name stays as it is.
 *
 * Other programs - Program Manager, File Manager - see the short names, as
 * DOS programs see them on the later systems.
 */
#define REXAPI
#include <windows.h>
#include <string.h>
#include "rex.h"
#define REXSH_NO_DEVPATH
#include "shimhost.h"
#include "rexlegacy.h"

#define MAPNAME L"_REXLFN.TXT"

/* UTF-8 by hand: NT 3.x has no CP_UTF8 */
static int enc90(const WCHAR *w, char *o, int cap)
{
    int k = 0;
    for (; *w; w++) {
        unsigned c = *w;
        if (c < 0x80) { if (k + 1 >= cap) break; o[k++] = (char)c; }
        else if (c < 0x800) { if (k + 2 >= cap) break; o[k++] = (char)(0xC0 | (c >> 6)); o[k++] = (char)(0x80 | (c & 0x3F)); }
        else { if (k + 3 >= cap) break; o[k++] = (char)(0xE0 | (c >> 12)); o[k++] = (char)(0x80 | ((c >> 6) & 0x3F)); o[k++] = (char)(0x80 | (c & 0x3F)); }
    }
    o[k] = 0;
    return k;
}
static void dec90(const char *s, WCHAR *w, int cap)
{
    int k = 0; const unsigned char *u = (const unsigned char *)s;
    while (*u && k < cap - 1) {
        unsigned c = *u++;
        if (c >= 0xE0 && u[0] && u[1]) { c = ((c & 0x0F) << 12) | ((u[0] & 0x3F) << 6) | (u[1] & 0x3F); u += 2; }
        else if (c >= 0xC0 && u[0]) { c = ((c & 0x1F) << 6) | (u[0] & 0x3F); u++; }
        w[k++] = (WCHAR)c;
    }
    w[k] = 0;
}
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
static void cpyn90(WCHAR *d, const WCHAR *s, int cap) { int i; for (i = 0; s[i] && i < cap - 1; i++) d[i] = s[i]; d[i] = 0; }
void rexsh_lfn_closed(HANDLE h);

static CRITICAL_SECTION g_cs90; static long volatile g_csi90;
static void lock90(void)
{
    if (rexl_cas(&g_csi90, 1, 0) == 0) { InitializeCriticalSection(&g_cs90); g_csi90 = 2; }
    while (g_csi90 != 2) Sleep(0);
    EnterCriticalSection(&g_cs90);
}

static int nt31_90(void)
{
    DWORD v = GetVersion();
    return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3 && HIBYTE(LOWORD(v)) < 50;
}

/* does drive X: keep 8.3 names only? (cached per letter: 0 unknown, 1 yes, 2 no) */
static BYTE g_drv90[26];
static int short_drive90(WCHAR d)
{
    int i; WCHAR root[4]; DWORD maxc = 255, fl = 0; WCHAR fs[16];
    if (d >= 'a' && d <= 'z') d = (WCHAR)(d - 32);
    if (d < 'A' || d > 'Z') return 0;
    i = d - 'A';
    if (!g_drv90[i]) {
        root[0] = d; root[1] = ':'; root[2] = '\\'; root[3] = 0;
        fs[0] = 0;
        if (GetVolumeInformationW(root, NULL, 0, NULL, &maxc, &fl, fs, 16)) g_drv90[i] = (BYTE)(maxc <= 12 ? 1 : 2);
        else return 0;                                   /* no medium: ask again next time */
    }
    return g_drv90[i] == 1;
}

/* a component FAT takes as it is */
static int is83(const WCHAR *c, int n)
{
    int i, dot = -1;
    if (n <= 0 || n > 12) return 0;
    if ((n == 1 && c[0] == '.') || (n == 2 && c[0] == '.' && c[1] == '.')) return 1;
    for (i = 0; i < n; i++) {
        WCHAR ch = c[i];
        if (ch == '.') { if (dot >= 0 || i == 0) return 0; dot = i; continue; }
        if (ch >= 128 || ch <= ' ') return 0;
        if (ch == '"' || ch == '*' || ch == '+' || ch == ',' || ch == '/' || ch == ':' || ch == ';' || ch == '<' ||
            ch == '=' || ch == '>' || ch == '?' || ch == '[' || ch == ']' || ch == '|' || ch == '\\') return 0;
    }
    if (dot < 0) return n <= 8;
    return dot <= 8 && n - dot - 1 <= 3 && n - dot - 1 >= 1;
}
static int wild(const WCHAR *c, int n) { int i; for (i = 0; i < n; i++) if (c[i] == '*' || c[i] == '?') return 1; return 0; }
static int needs90(const WCHAR *p)
{
    const WCHAR *s = p, *q;
    for (;;) {
        while (*s == '\\' || *s == '/') s++;
        if (!*s) return 0;
        for (q = s; *q && *q != '\\' && *q != '/'; q++) ;
        if (!(q - s == 2 && s[1] == ':') && !wild(s, (int)(q - s)) && !is83(s, (int)(q - s))) return 1;
        s = q;
    }
}

/* ---- the map file of a directory ---- */
typedef struct { WCHAR sh[13]; WCHAR lg[MAX_PATH]; } ENT90;
static int readmap90(const WCHAR *dir, ENT90 *e, int cap)
{
    WCHAR f[MAX_PATH + 16]; HANDLE h; DWORD sz, got = 0; char *b; int n = 0, i;
    lstrcpyW(f, dir); i = lstrlenW(f); if (i && f[i - 1] != '\\') f[i++] = '\\'; lstrcpyW(f + i, MAPNAME);
    h = CreateFileW(f, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    sz = GetFileSize(h, NULL);
    if (sz == 0xFFFFFFFF || sz > 1024 * 1024) { CloseHandle(h); return 0; }
    b = (char *)HeapAlloc(GetProcessHeap(), 0, sz + 1);
    if (!b) { CloseHandle(h); return 0; }
    ReadFile(h, b, sz, &got, NULL); CloseHandle(h);
    b[got] = 0;
    /* zero bytes - the tail of a line the file system had not yet written
     * when Windows stopped - end a line, not the file (measured on NT 3.1
     * after a stop screen: 22 zero bytes, the line after them was lost and
     * its name given a new "~2" alias) */
    for (i = 0; i < (int)got; i++) if (!b[i]) b[i] = '\n';
    {
        char *p = b;
        while (*p && n < cap) {
            char *t = p, *lf; int k;
            while (*p && *p != '\t' && *p != '\n') p++;
            if (*p != '\t') { while (*p && *p != '\n') p++; if (*p) p++; continue; }
            *p++ = 0;
            lf = p; while (*p && *p != '\r' && *p != '\n') p++;
            if (*p == '\r') *p++ = 0;
            if (*p == '\n') *p++ = 0;
            for (k = 0; t[k] && k < 12; k++) e[n].sh[k] = (WCHAR)(BYTE)t[k];
            e[n].sh[k] = 0;
            dec90(lf, e[n].lg, MAX_PATH);
            if (!e[n].lg[0]) continue;
            n++;
        }
    }
    HeapFree(GetProcessHeap(), 0, b);
    return n;
}
static void addmap90(const WCHAR *dir, const WCHAR *sh, const WCHAR *lg)
{
    WCHAR f[MAX_PATH + 16]; HANDLE h; DWORD w; char line[MAX_PATH * 3 + 20]; int i, k;
    lstrcpyW(f, dir); i = lstrlenW(f); if (i && f[i - 1] != '\\') f[i++] = '\\'; lstrcpyW(f + i, MAPNAME);
    h = CreateFileW(f, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    SetFilePointer(h, 0, NULL, FILE_END);
    for (k = 0; sh[k] && k < 12; k++) line[k] = (char)sh[k];
    line[k++] = '\t';
    i = enc90(lg, line + k, MAX_PATH * 3);
    if (i > 0) { k += i; line[k++] = '\r'; line[k++] = '\n'; WriteFile(h, line, (DWORD)k, &w, NULL); }
    CloseHandle(h);
}

/* a new short name for lg in dir: BASE~n.EXT, not there yet */
static void alias90(const WCHAR *dir, const WCHAR *lg, const ENT90 *e, int ne, WCHAR *out)
{
    WCHAR base[8], ext[4], probe[MAX_PATH + 16]; const WCHAR *dot = NULL, *p; int nb = 0, nx = 0, n, i, d;
    for (p = lg; *p; p++) if (*p == '.') dot = p;
    if (dot == lg) dot = NULL;
    for (p = lg; *p && (!dot || p < dot) && nb < 6; p++) {
        WCHAR c = *p;
        if (c == ' ' || c == '.') continue;
        if (c >= 'a' && c <= 'z') c = (WCHAR)(c - 32);
        if (c >= 128 || c == '+' || c == ',' || c == ';' || c == '=' || c == '[' || c == ']') c = '_';
        base[nb++] = c;
    }
    if (!nb) base[nb++] = '_';
    if (dot) for (p = dot + 1; *p && nx < 3; p++) {
        WCHAR c = *p;
        if (c == ' ') continue;
        if (c >= 'a' && c <= 'z') c = (WCHAR)(c - 32);
        if (c >= 128 || c == '+' || c == ',' || c == ';' || c == '=' || c == '[' || c == ']' || c == '.') c = '_';
        ext[nx++] = c;
    }
    for (n = 1; n < 100000; n++) {
        int dig = n < 10 ? 1 : n < 100 ? 2 : n < 1000 ? 3 : n < 10000 ? 4 : 5, keep = nb;
        WCHAR num[8]; int taken = 0;
        if (keep > 7 - dig) keep = 7 - dig;
        if (keep < 1) keep = 1;
        for (i = 0; i < keep; i++) out[i] = base[i];
        out[i++] = '~';
        d = n;
        { int j; for (j = dig - 1; j >= 0; j--) { num[j] = (WCHAR)('0' + d % 10); d /= 10; } for (j = 0; j < dig; j++) out[i++] = num[j]; }
        if (nx) { int j; out[i++] = '.'; for (j = 0; j < nx; j++) out[i++] = ext[j]; }
        out[i] = 0;
        for (i = 0; i < ne; i++) if (!lstrcmpiW(e[i].sh, out)) { taken = 1; break; }
        if (taken) continue;
        lstrcpyW(probe, dir); i = lstrlenW(probe); if (i && probe[i - 1] != '\\') probe[i++] = '\\'; lstrcpyW(probe + i, out);
        if (GetFileAttributesW(probe) == 0xFFFFFFFF) return;
    }
}

/* in -> out (the short form); create: record a new name for the last component */
static const WCHAR *map90(const WCHAR *in, WCHAR *out, int cap, int create)
{
    WCHAR full[MAX_PATH * 2], *fp, cur[MAX_PATH * 2]; ENT90 *e; const WCHAR *s, *q; int nl, len;
    if (!in || !nt31_90() || !needs90(in)) return in;
    if (!GetFullPathNameW(in, MAX_PATH * 2, full, &fp)) return in;
    if (!(full[0] && full[1] == ':' && full[2] == '\\') || !short_drive90(full[0])) return in;
    e = (ENT90 *)HeapAlloc(GetProcessHeap(), 0, sizeof(ENT90) * 256);
    if (!e) return in;
    cur[0] = full[0]; cur[1] = ':'; cur[2] = '\\'; cur[3] = 0; len = 3;
    lock90();
    for (s = full + 3; *s; s = q) {
        WCHAR comp[MAX_PATH]; int n, last, ne, i;
        while (*s == '\\') s++;
        if (!*s) break;
        for (q = s; *q && *q != '\\'; q++) ;
        n = (int)(q - s); if (n >= MAX_PATH) n = MAX_PATH - 1;
        memcpy(comp, s, n * sizeof(WCHAR)); comp[n] = 0;
        last = !*q || (q[0] == '\\' && !q[1]);
        if (!is83(comp, n) && !wild(comp, n)) {
            ne = readmap90(cur, e, 256);
            for (i = 0; i < ne; i++) if (!lstrcmpiW(e[i].lg, comp)) break;
            if (i < ne) lstrcpyW(comp, e[i].sh);
            else {
                WCHAR sh[13];
                alias90(cur, comp, e, ne, sh);
                if (create && last) addmap90(cur, sh, comp);
                lstrcpyW(comp, sh);
            }
            n = lstrlenW(comp);
        }
        nl = len + n + 1;
        if (nl >= MAX_PATH * 2) break;
        if (len > 3) cur[len++] = '\\';
        memcpy(cur + len, comp, n * sizeof(WCHAR)); len += n; cur[len] = 0;
    }
    LeaveCriticalSection(&g_cs90);
    HeapFree(GetProcessHeap(), 0, e);
    if (len + 1 > cap) return in;
    lstrcpyW(out, cur);
    {   /* REX_TRACE: each long path and its short form */
        char a[MAX_PATH * 2]; int k = enc90(in, a, MAX_PATH);
        a[k] = ' '; a[k + 1] = '>'; a[k + 2] = ' '; enc90(out, a + k + 3, MAX_PATH);
        rexsh_trace("long name", a, (DWORD)create, 0);
    }
    return out;
}

/* A DLL of RetroExtender's runtime folder where Windows would have it: a
 * program asks for <system32>\\msi.dll before it uses the Windows Installer
 * (measured: the .NET Framework 2.0 SP1 setup wants version 3.1 of that file
 * and said "You must install Windows Installer 3.1").  On a system without
 * the file, reading it, its attributes and its version means ROSRT's. */
static int vsys90(const WCHAR *in, WCHAR *out, int cap)
{
    static int st = -1, sn, rn; static WCHAR sd[MAX_PATH], rt[MAX_PATH]; int i, n; DWORD e;
    if (!in || !in[0] || in[1] != ':') return 0;
    if (st < 0) {
        char a[MAX_PATH]; int k = (int)GetEnvironmentVariableA("REX_LDR", a, MAX_PATH);
        sn = (int)GetSystemDirectoryW(sd, MAX_PATH);
        if (k > 0 && k < MAX_PATH - 8) {
            while (k > 0 && a[k - 1] != '\\') k--;
            a[k] = 0; lstrcatA(a, "ROSRT\\");
            if (MultiByteToWideChar(CP_ACP, 0, a, -1, rt, MAX_PATH)) rn = lstrlenW(rt);
        }
        st = sn > 0 && sn < MAX_PATH && rn > 0;
    }
    if (!st) return 0;
    for (i = 0; i < sn; i++) if (CharUpperW((LPWSTR)(ULONG_PTR)in[i]) != CharUpperW((LPWSTR)(ULONG_PTR)sd[i])) return 0;
    if (in[sn] != '\\' || (n = lstrlenW(in + sn + 1)) < 5 || n > 40 || lstrcmpiW(in + sn + 1 + n - 4, L".dll")) return 0;
    for (i = sn + 1; in[i]; i++) if (in[i] == '\\' || in[i] == '/' || in[i] == '*' || in[i] == '?') return 0;
    e = GetLastError();
    if (rn + n + 1 > cap || GetFileAttributesW(in) != 0xFFFFFFFFUL) { SetLastError(e); return 0; }
    {
        WCHAR o[MAX_PATH]; char nm[48], a[MAX_PATH];
        lstrcpyW(o, rt); lstrcpyW(o + rn, in + sn + 1);
        if (GetFileAttributesW(o) == 0xFFFFFFFFUL) {          /* a name that is no 8.3 one: ROSRT.INI [file] */
            char ini[MAX_PATH];
            WideCharToMultiByte(CP_ACP, 0, in + sn + 1, -1, nm, sizeof nm, NULL, NULL);
            WideCharToMultiByte(CP_ACP, 0, rt, -1, ini, sizeof ini, NULL, NULL); lstrcatA(ini, "ROSRT.INI");
            if (!GetPrivateProfileStringA("file", nm, "", a, sizeof a, ini) || !MultiByteToWideChar(CP_ACP, 0, a, -1, o + rn, MAX_PATH - rn) || GetFileAttributesW(o) == 0xFFFFFFFFUL) { SetLastError(e); return 0; }
        }
        lstrcpyW(out, o);
        WideCharToMultiByte(CP_ACP, 0, out, -1, a, sizeof a, NULL, NULL);
        rexsh_trace("runtime DLL for a system file", a, 0, 0);
    }
    SetLastError(e);
    return 1;
}
/* ---- for shimapi26.c and the other path-taking batches ---- */
const WCHAR *rexsh_lfn(const WCHAR *in, WCHAR *out, int cap, int create)
{
    WCHAR tmp[MAX_PATH * 2]; const WCHAR *r;
    if (in && nt31_90() && !create && in != out && vsys90(in, out, cap)) return out;
    if (!in || !nt31_90() || !needs90(in)) return in;
    if (in == out) { cpyn90(tmp, in, MAX_PATH * 2); in = tmp; }
    r = map90(in, out, cap, create);
    return r == tmp ? (lstrcpyW(out, tmp), out) : r;
}
const char *rexsh_lfn_a(const char *in, char *out, int cap, int create)
{
    WCHAR w[MAX_PATH * 2], o[MAX_PATH * 2]; const WCHAR *r;
    if (!in || !nt31_90()) return in;
    if (!MultiByteToWideChar(CP_ACP, 0, in, -1, w, MAX_PATH * 2)) return in;
    if (!create && vsys90(w, o, MAX_PATH * 2)) return WideCharToMultiByte(CP_ACP, 0, o, -1, out, cap, NULL, NULL) ? out : in;
    if (!needs90(w)) return in;
    r = map90(w, o, MAX_PATH * 2, create);
    if (r == w) return in;
    if (!WideCharToMultiByte(CP_ACP, 0, o, -1, out, cap, NULL, NULL)) return in;
    return out;
}

/* ---- FindFirstFile / FindNextFile: the long names back ---- */
typedef struct { HANDLE h; WCHAR dir[MAX_PATH]; WCHAR pat[MAX_PATH]; } FIND90;
static FIND90 g_find90[64];

static WCHAR up90(WCHAR c) { return (WCHAR)(c >= 'a' && c <= 'z' ? c - 32 : c); }
/* Windows' wildcards on a long name: '*' any run, '?' one character;
 * "*.*" matches every name, also one without a dot */
static int wm90(const WCHAR *p, const WCHAR *n)
{
    if (!lstrcmpW(p, L"*.*")) return 1;
    for (;;) {
        if (!*p) return !*n;
        if (*p == '*') { p++; if (!*p) return 1; for (; *n; n++) if (wm90(p, n)) return 1; return wm90(p, n); }
        if (!*n) { while (*p == '*' || *p == '.') p++; return !*p; }
        if (*p != '?' && up90(*p) != up90(*n)) return 0;
        p++; n++;
    }
}
static void dirof90(const WCHAR *pattern, WCHAR *dir)
{
    WCHAR full[MAX_PATH * 2], *fp = NULL; int i;
    dir[0] = 0;
    if (!GetFullPathNameW(pattern, MAX_PATH * 2, full, &fp)) return;
    i = lstrlenW(full);
    while (i > 0 && full[i - 1] != '\\') i--;
    if (i <= 0 || i >= MAX_PATH) return;
    memcpy(dir, full, i * sizeof(WCHAR)); dir[i] = 0;
}
/* 0: an entry to skip (the map file, or one the long pattern does not match) */
static int fix90(const WCHAR *dir, const WCHAR *pat, WIN32_FIND_DATAW *fd)
{
    ENT90 *e; int ne, i;
    if (!lstrcmpiW(fd->cFileName, MAPNAME)) return 0;
    if (!dir[0]) return 1;
    e = (ENT90 *)HeapAlloc(GetProcessHeap(), 0, sizeof(ENT90) * 256);
    if (!e) return 1;
    ne = readmap90(dir, e, 256);
    for (i = 0; i < ne; i++)
        if (!lstrcmpiW(e[i].sh, fd->cFileName)) {
            cpyn90(fd->cAlternateFileName, fd->cFileName, 14);
            cpyn90(fd->cFileName, e[i].lg, MAX_PATH);
            break;
        }
    HeapFree(GetProcessHeap(), 0, e);
    if (pat && pat[0] && !wm90(pat, fd->cFileName) && !(fd->cAlternateFileName[0] && wm90(pat, fd->cAlternateFileName))) return 0;
    return 1;
}
/* the other way: a path of short names (File Manager's drops, a command
 * line from Program Manager) with the long names of REXSHIM's maps put
 * back, as later Windows gives them.  Components with no map entry stay. */
const WCHAR *rexsh_lfn_long(const WCHAR *in, WCHAR *out, int cap)
{
    WCHAR shortp[MAX_PATH]; ENT90 *e; int o = 0, so = 0, i, n, k;
    const WCHAR *s = in, *q;
    if (!in || !nt31_90() || !in[0] || in[1] != ':' || !short_drive90(in[0]) || lstrlenW(in) >= MAX_PATH) return in;
    e = (ENT90 *)HeapAlloc(GetProcessHeap(), 0, 128 * sizeof *e);
    if (!e) return in;
    out[o++] = in[0]; out[o++] = ':'; shortp[so++] = in[0]; shortp[so++] = ':';
    s = in + 2;
    for (;;) {
        while (*s == '\\' || *s == '/') s++;
        if (!*s) break;
        for (q = s; *q && *q != '\\' && *q != '/'; q++) ;
        n = (int)(q - s);
        shortp[so] = 0;
        if (so == 2) { shortp[so] = '\\'; shortp[so + 1] = 0; }
        k = -1;
        if (is83(s, n)) {
            int ne = readmap90(shortp, e, 128);
            for (i = 0; i < ne && k < 0; i++) {
                int j;
                if (lstrlenW(e[i].sh) != n) continue;
                for (j = 0; j < n && up90(e[i].sh[j]) == up90(s[j]); j++) ;
                if (j == n) k = i;
            }
        }
        if (o + 1 + (k >= 0 ? lstrlenW(e[k].lg) : n) >= cap || so + 1 + n >= MAX_PATH) { HeapFree(GetProcessHeap(), 0, e); return in; }
        out[o++] = '\\';
        if (k >= 0) { lstrcpyW(out + o, e[k].lg); o += lstrlenW(e[k].lg); }
        else { for (i = 0; i < n; i++) out[o++] = s[i]; }
        shortp[so++] = '\\'; for (i = 0; i < n; i++) shortp[so++] = s[i];
        s = q;
    }
    if (o == 2) out[o++] = '\\';
    out[o] = 0;
    HeapFree(GetProcessHeap(), 0, e);
    return out;
}
int rexsh_lfn_active(void) { return nt31_90(); }

/* RemoveDirectory said "not empty": when all the folder holds is the list of
 * long names - which the program is never shown - the folder is empty to it.
 * (Measured on NT 3.1: Mario Forever deletes its files one by one, sees no
 * more, tries RemoveDirectory eleven times and leaves C:\TEMP\MRTn.TMP.)
 * 1: the folder is gone; 0: the last error is RemoveDirectory's. */
int rexsh_lfn_rmdir(const WCHAR *dir)
{
    WCHAR f[MAX_PATH + 16]; WIN32_FIND_DATAW fd; HANDLE h; int i, map = 0, other = 0; DWORD e = GetLastError();
    if (e != ERROR_DIR_NOT_EMPTY || !dir || !nt31_90() || (i = lstrlenW(dir)) == 0 || i > MAX_PATH) return 0;
    lstrcpyW(f, dir); if (f[i - 1] != '\\' && f[i - 1] != '/') f[i++] = '\\';
    f[i] = '*'; f[i + 1] = '.'; f[i + 2] = '*'; f[i + 3] = 0;
    h = FindFirstFileW(f, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (fd.cFileName[0] == '.' && (!fd.cFileName[1] || (fd.cFileName[1] == '.' && !fd.cFileName[2]))) continue;
            if (lstrcmpiW(fd.cFileName, MAPNAME)) other = 1; else map = 1;
        } while (!other && FindNextFileW(h, &fd));
        FindClose(h);
    }
    if (map && !other) {
        lstrcpyW(f + i, MAPNAME);
        if (DeleteFileW(f) && RemoveDirectoryW(dir)) return 1;
        e = GetLastError();
    }
    SetLastError(e);
    return 0;
}

/* the search pattern to give the system: a wildcard last component that is
 * no 8.3 pattern ("*.lang") is searched as "*.*" and matched here against
 * the long names (HxD's language file "HxD Hex Editor.lang" was not found:
 * the 8.3 name has the extension LAN).  pat: that component, else empty. */
const WCHAR *rexsh_lfn_pattern(const WCHAR *in, WCHAR *out, WCHAR *pat)
{
    int n, i; const WCHAR *last;
    pat[0] = 0;
    if (!in || !nt31_90()) return in;
    n = lstrlenW(in);
    for (i = n; i > 0 && in[i - 1] != '\\' && in[i - 1] != '/' && in[i - 1] != ':'; i--) ;
    last = in + i;
    if (!wild(last, n - i) || n - i >= MAX_PATH) return in;
    {
        WCHAR full[MAX_PATH * 2], *fp;
        if (!GetFullPathNameW(in, MAX_PATH * 2, full, &fp) || !(full[1] == ':' && short_drive90(full[0]))) return in;
    }
    cpyn90(pat, last, MAX_PATH);
    if (i + 4 >= MAX_PATH * 2) { pat[0] = 0; return in; }
    memcpy(out, in, i * sizeof(WCHAR)); lstrcpyW(out + i, L"*.*");
    return out;
}
/* after the system's FindFirstFileW(mapped pattern); pat from rexsh_lfn_pattern */
HANDLE rexsh_lfn_first(const WCHAR *pattern, HANDLE h, WIN32_FIND_DATAW *fd, const WCHAR *pat)
{
    WCHAR dir[MAX_PATH]; int i, slot = -1;
    if (h == INVALID_HANDLE_VALUE || !nt31_90()) return h;
    dirof90(pattern, dir);
    if (!dir[0] || !(dir[1] == ':' && short_drive90(dir[0]))) return h;
    lock90();
    for (i = 0; i < 64; i++) if (!g_find90[i].h) { g_find90[i].h = h; lstrcpyW(g_find90[i].dir, dir); cpyn90(g_find90[i].pat, pat ? pat : L"", MAX_PATH); slot = i; break; }
    LeaveCriticalSection(&g_cs90);
    while (!fix90(dir, pat, fd))
        if (!FindNextFileW(h, fd)) { FindClose(h); rexsh_lfn_closed(h); SetLastError(ERROR_FILE_NOT_FOUND); return INVALID_HANDLE_VALUE; }
    (void)slot;
    return h;
}
int rexsh_lfn_next(HANDLE h, WIN32_FIND_DATAW *fd)    /* after a successful FindNextFileW; 0: skip it */
{
    int i;
    for (i = 0; i < 64; i++) if (g_find90[i].h == h) return fix90(g_find90[i].dir, g_find90[i].pat, fd);
    return 1;
}
void rexsh_lfn_closed(HANDLE h)
{
    int i;
    for (i = 0; i < 64; i++) if (g_find90[i].h == h) { g_find90[i].h = NULL; break; }
}

/* for REXCORE (CreateProcess, LoadLibrary, ShellExecute): the short form of
 * a path on NT 3.1's FAT; FALSE when it stays as it is */
REXAPI BOOL WINAPI rex_RexLfnPathA(const char *in, char *out, int cap)
{
    const char *r = rexsh_lfn_a(in, out, cap, 0);
    return r == out;
}

/* ---- VERSION.DLL opens the file itself: the short form first ---- */
const WCHAR *rexsh_sysfile(const WCHAR *in, WCHAR *out);          /* shimapi140.c: tools of later Windows' system folder */
const char *rexsh_sysfile_a(const char *in, char *out);
typedef DWORD (WINAPI *GFVIS90)(LPCWSTR, LPDWORD);
typedef BOOL (WINAPI *GFVI90)(LPCWSTR, DWORD, DWORD, LPVOID);
typedef DWORD (WINAPI *GFVISA90)(LPCSTR, LPDWORD);
typedef BOOL (WINAPI *GFVIA90)(LPCSTR, DWORD, DWORD, LPVOID);
DWORD rexsh_fvi_size(LPCWSTR file);                                  /* shimapi160.c: read from the file itself */
int rexsh_fvi_get(LPCWSTR file, DWORD cb, LPVOID buf);
static LPCWSTR wide90(const char *a, WCHAR *w) { return a && MultiByteToWideChar(CP_ACP, 0, a, -1, w, MAX_PATH * 2) ? w : NULL; }
static FARPROC ver90(const char *fn)
{
    HMODULE m = GetModuleHandleA("VERSION.DLL");
    if (!m) m = LoadLibraryA("VERSION.DLL");
    return m ? GetProcAddress(m, fn) : NULL;
}
/* The 16-bit USER.EXE, GDI.EXE and KRNL386.EXE of NT 3.1 have no version
 * resource (measured: GetFileVersionInfoSize answers 0).  Setup programs take
 * the language of the system from <system32>\user.exe - the installers of
 * Visual Studio and of the .NET Framework do, without a check, and crashed.
 * Such a file answers with the information of its 32-bit counterpart. */
static LPCWSTR sys16n(LPCWSTR f, WCHAR *b)
{
    static const WCHAR *const n16[3] = { L"user.exe", L"gdi.exe", L"krnl386.exe" }; static const WCHAR *const n32[3] = { L"user32.dll", L"gdi32.dll", L"kernel32.dll" };
    WCHAR s[MAX_PATH]; int n, k; LPCWSTR p = f;
    if (!f || !(n = (int)GetSystemDirectoryW(s, MAX_PATH)) || n >= MAX_PATH - 16) return NULL;
    for (k = 0; f[k]; k++) if (f[k] == '\\' || f[k] == '/' || f[k] == ':') p = f + k + 1;
    if (p != f) {                                             /* a path: only the system folder's */
        if (p - f != n + 1) return NULL;
        for (k = 0; k < n; k++) if (CharUpperW((LPWSTR)(ULONG_PTR)f[k]) != CharUpperW((LPWSTR)(ULONG_PTR)s[k])) return NULL;
    }
    for (k = 0; k < 3; k++) if (!lstrcmpiW(p, n16[k])) { lstrcpyW(b, s); lstrcatW(b, L"\\"); lstrcatW(b, n32[k]); return b; }
    return NULL;
}
static LPCWSTR sys16w(LPCWSTR f, WCHAR *b)
{
    if (!nt31_90() && vsys90(f, b, MAX_PATH)) return b;        /* (NT 3.1: rexsh_lfn has done it) */
    if ((GetVersion() & 0x80000000UL) || LOBYTE(LOWORD(GetVersion())) != 3) return NULL;
    return sys16n(f, b);
}
static LPCSTR sys16a(LPCSTR f, char *b)
{
    WCHAR w[MAX_PATH], o[MAX_PATH]; LPCWSTR r;
    if (!f || !MultiByteToWideChar(CP_ACP, 0, f, -1, w, MAX_PATH)) return NULL;
    r = sys16w(w, o);
    return r && WideCharToMultiByte(CP_ACP, 0, r, -1, b, MAX_PATH, NULL, NULL) ? b : NULL;
}
REXAPI DWORD WINAPI rex_GetFileVersionInfoSizeW(LPCWSTR f, LPDWORD h)
{
    GFVIS90 p = (GFVIS90)ver90("GetFileVersionInfoSizeW"); WCHAR b[MAX_PATH * 2]; DWORD n, r; LPCWSTR u, s = rexsh_sysfile(rexsh_lfn(f, b, MAX_PATH * 2, 0), b);
    if (s && nt31_90() && (n = rexsh_fvi_size(s)) != 0) { if (h) *h = 0; return n; }
    if (!p) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return 0; }
    r = p(s, h);
    return r || (u = sys16w(f, b)) == NULL ? r : p(u, h);
}
REXAPI BOOL WINAPI rex_GetFileVersionInfoW(LPCWSTR f, DWORD h, DWORD n, LPVOID d)
{
    GFVI90 p = (GFVI90)ver90("GetFileVersionInfoW"); WCHAR b[MAX_PATH * 2]; int r; LPCWSTR u, s = rexsh_sysfile(rexsh_lfn(f, b, MAX_PATH * 2, 0), b);
    if (s && d && nt31_90() && (r = rexsh_fvi_get(s, n, d)) >= 0) return r;
    if (!p) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    r = p(s, h, n, d);
    return r || (u = sys16w(f, b)) == NULL ? r : p(u, h, n, d);
}
REXAPI DWORD WINAPI rex_GetFileVersionInfoSizeA(LPCSTR f, LPDWORD h)
{
    GFVISA90 p = (GFVISA90)ver90("GetFileVersionInfoSizeA"); char b[MAX_PATH * 2]; WCHAR w[MAX_PATH * 2]; DWORD n, r; LPCSTR u, s = rexsh_sysfile_a(rexsh_lfn_a(f, b, MAX_PATH * 2, 0), b);
    if (nt31_90() && wide90(s, w) && (n = rexsh_fvi_size(w)) != 0) { if (h) *h = 0; return n; }
    if (!p) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return 0; }
    r = p(s, h);
    return r || (u = sys16a(f, b)) == NULL ? r : p(u, h);
}
REXAPI BOOL WINAPI rex_GetFileVersionInfoA(LPCSTR f, DWORD h, DWORD n, LPVOID d)
{
    GFVIA90 p = (GFVIA90)ver90("GetFileVersionInfoA"); char b[MAX_PATH * 2]; WCHAR w[MAX_PATH * 2]; int r; LPCSTR u, s = rexsh_sysfile_a(rexsh_lfn_a(f, b, MAX_PATH * 2, 0), b);
    if (d && nt31_90() && wide90(s, w) && (r = rexsh_fvi_get(w, n, d)) >= 0) return r;
    if (!p) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    r = p(s, h, n, d);
    return r || (u = sys16a(f, b)) == NULL ? r : p(u, h, n, d);
}
/* (every Windows NT before Windows 7: the stand-ins of shimapi140.c) */
static int nt60_90(void)
{
    DWORD v = GetVersion();
    return !(v & 0x80000000UL) && (LOBYTE(LOWORD(v)) < 6 || (LOBYTE(LOWORD(v)) == 6 && HIBYTE(LOWORD(v)) < 1));
}
int rexsh_lfn_override(const char *name)
{
    return nt60_90() && (!lstrcmpA(name, "GetFileVersionInfoSizeW") || !lstrcmpA(name, "GetFileVersionInfoW") ||
                         !lstrcmpA(name, "GetFileVersionInfoSizeA") || !lstrcmpA(name, "GetFileVersionInfoA"));
}
