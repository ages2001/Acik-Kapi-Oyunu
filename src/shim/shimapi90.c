/*
 * shimapi90.c - RetroExtender shim, batch 90: long file names on the FAT
 *               drives of Windows NT 3.1
 * by the Retro Driver Consortium (initial development: ages2001)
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
 * Its letters: the FAT of NT 3.1 turns "readme.txt" into README.TXT, later
 * systems give the name back as it was written.  Programs compare the names
 * they list with those they know (Python finds the package "json" only when
 * the folder's list says "json", not "JSON"), so the letters of a new 8.3
 * name are in the list too: "README.TXT<tab>readme.txt".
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
static WCHAR next90(const BYTE **pp)                     /* one character; a zero byte ends the text */
{
    const BYTE *u = *pp; unsigned c = *u++;
    if (c >= 0xE0 && u[0] && u[1]) { c = ((c & 0x0F) << 12) | ((u[0] & 0x3F) << 6) | (u[1] & 0x3F); u += 2; }
    else if (c >= 0xC0 && u[0]) { c = ((c & 0x1F) << 6) | (u[0] & 0x3F); u++; }
    *pp = u;
    return (WCHAR)c;
}
static void dec90(const char *s, int n, WCHAR *w, int cap)
{
    int k = 0; const BYTE *u = (const BYTE *)s, *e = u + n;
    while (u < e && k < cap - 1) w[k++] = next90(&u);
    w[k] = 0;
}
static WCHAR up90(WCHAR c) { return (WCHAR)(c >= 'a' && c <= 'z' ? c - 32 : c < 128 ? c : (WCHAR)(ULONG_PTR)CharUpperW((LPWSTR)(ULONG_PTR)c)); }
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
static void cpyn90(WCHAR *d, const WCHAR *s, int cap) { int i; for (i = 0; s[i] && i < cap - 1; i++) d[i] = s[i]; d[i] = 0; }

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

/* does drive X: keep 8.3 names only? (cached per letter: 0 unknown, 1 yes, 2 no, 3 no, and it is a FAT drive) */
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
        if (GetVolumeInformationW(root, NULL, 0, NULL, &maxc, &fl, fs, 16)) g_drv90[i] = (BYTE)(maxc <= 12 ? 1 : fs[0] == 'F' && fs[1] == 'A' && fs[2] == 'T' ? 3 : 2);
        else return 0;                                   /* no medium: ask again next time */
    }
    return g_drv90[i] == 1;
}
/* A FAT drive whose driver keeps long names now (FATWIN in the place of NT 3.1's Fastfat.sys): what was made before is there under its short
 * name only - PROGRA~1 - and the folder's map still says that it is "Program Files".  Such names are found and shown as before; new ones are
 * the file system's own.  1: 8.3 names only; 2: such a drive */
static int mapped90(WCHAR d) { if (short_drive90(d)) return 1; if (d >= 'a' && d <= 'z') d = (WCHAR)(d - 32); return d >= 'A' && d <= 'Z' && g_drv90[d - 'A'] == 3 ? 2 : 0; }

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
/* an 8.3 name with letters the FAT would turn into capitals */
static int small90(const WCHAR *c, int n)
{
    int i;
    for (i = 0; i < n; i++) if (c[i] >= 'a' && c[i] <= 'z') return is83(c, n);
    return 0;
}
/* the last component of a path; *n: its length, a closing separator left out */
static const WCHAR *last90(const WCHAR *p, int *n)
{
    int e = lstrlenW(p), s;
    while (e > 0 && (p[e - 1] == '\\' || p[e - 1] == '/')) e--;
    for (s = e; s > 0 && p[s - 1] != '\\' && p[s - 1] != '/' && p[s - 1] != ':'; s--) ;
    *n = e - s;
    return p + s;
}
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

/* ---- the map file of a directory ----
 * A line for each name.  The line of a name that is gone keeps its place with
 * its tab overwritten: a line without a tab says nothing.  When such lines are
 * the larger part, the next new name writes the file anew.  Only one program
 * writes at a time (the file is not shared for writing, the next one waits),
 * and every change is one WriteFile: who reads meanwhile sees the names as
 * they were before or after it. */
#define DIR90 (MAX_PATH * 2)
static void in90(const WCHAR *dir, const WCHAR *name, WCHAR *f)        /* f: DIR90 + 16 */
{
    int i;
    lstrcpyW(f, dir); i = lstrlenW(f); if (i && f[i - 1] != '\\') f[i++] = '\\'; lstrcpyW(f + i, name);
}
static HANDLE open90(const WCHAR *dir, int write, DWORD disp)
{
    WCHAR f[DIR90 + 16]; HANDLE h; int i;
    in90(dir, MAPNAME, f);
    for (i = 0; ; i++) {
        h = write ? CreateFileW(f, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, NULL, disp, FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM, NULL)
                  : CreateFileW(f, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, disp, 0, NULL);
        if (h != INVALID_HANDLE_VALUE || GetLastError() != ERROR_SHARING_VIOLATION || i >= 200) return h;
        Sleep(10);
    }
}
static char *text90(HANDLE h, DWORD *len)                /* all of it, a zero byte behind it */
{
    DWORD sz = GetFileSize(h, NULL), got = 0, i; char *b;
    if (sz == 0xFFFFFFFFUL || sz > 8UL * 1024 * 1024 || (b = (char *)HeapAlloc(GetProcessHeap(), 0, sz + 1)) == NULL) return NULL;
    SetFilePointer(h, 0, NULL, FILE_BEGIN);
    if (!ReadFile(h, b, sz, &got, NULL)) got = 0;
    b[got] = 0; if (len) *len = got;
    /* zero bytes - the tail of a line the file system had not yet written
     * when Windows stopped - end a line, not the file (measured on NT 3.1
     * after a stop screen: 22 zero bytes, the line after them was lost and
     * its name given a new "~2" alias) */
    for (i = 0; i < got; i++) if (!b[i]) b[i] = '\n';
    return b;
}
static char *read90(const WCHAR *dir)                    /* NULL: the folder has no map */
{
    HANDLE h = open90(dir, 0, OPEN_EXISTING); char *b;
    if (h == INVALID_HANDLE_VALUE) return NULL;
    b = text90(h, NULL); CloseHandle(h);
    return b;
}
static void free90(char *m) { if (m) HeapFree(GetProcessHeap(), 0, m); }
typedef struct { char *sh, *lg; int ns, nl; } LINE90;
static int line90(char **pp, LINE90 *l)                  /* the next name from *pp on; 0: that was the last one */
{
    char *p = *pp;
    while (p && *p) {
        char *t = p, *e;
        while (*p && *p != '\n') p++;
        e = p; if (*p) p++;
        for (l->sh = t; t < e && *t != '\t'; t++) ;
        if (t == e) continue;
        l->ns = (int)(t - l->sh); l->lg = ++t;
        while (e > t && e[-1] == '\r') e--;
        l->nl = (int)(e - t);
        if (l->ns < 1 || l->ns > 12 || !l->nl) continue;
        *pp = p;
        return 1;
    }
    *pp = p;
    return 0;
}
static int islong90(const LINE90 *l, const WCHAR *name)
{
    const BYTE *u = (const BYTE *)l->lg, *e = u + l->nl;
    while (u < e) if (up90(next90(&u)) != up90(*name++)) return 0;
    return !*name;
}
static int isshort90(const LINE90 *l, const WCHAR *sh)
{
    int i;
    for (i = 0; i < l->ns; i++) if (up90(sh[i]) != up90((WCHAR)(BYTE)l->sh[i])) return 0;
    return !sh[i];
}
static int tilde90(const WCHAR *p) { for (; *p; p++) if (*p == '~') return 1; return 0; }
static int toshort90(char *m, const WCHAR *name, WCHAR *sh)            /* sh: 13 */
{
    LINE90 l; int i;
    while (line90(&m, &l)) if (islong90(&l, name)) { for (i = 0; i < l.ns; i++) sh[i] = (WCHAR)(BYTE)l.sh[i]; sh[i] = 0; return 1; }
    return 0;
}
/* ---- the maps in memory ----
 * A path with four folders asked for four maps, each opened, read and searched
 * from its start, at every call; a compiler looks for thousands of files
 * (measured with F#'s on Windows NT 3.1: a third of the time went into it).
 * So a program keeps the maps it has read.  All programs share one number that
 * goes up with every change of any map; while it stands still, what is in
 * memory is right.  Without that number (no shared memory) every map is read
 * again.  Three seconds are the limit in any case: programs RetroExtender does
 * not run may delete a folder or put one back. */
typedef struct MAP90 { struct MAP90 *next; DWORD hd; long gen; DWORD tick; char *m; int n; LINE90 *l; DWORD *hl, *hs; WCHAR dir[1]; } MAP90;
static MAP90 *g_maps90; static int g_nmap90; static DWORD g_now90; static long volatile *g_gen90; static int g_genst90;
static DWORD hash90(const WCHAR *p) { DWORD h = 0; for (; *p; p++) h = h * 33 + up90(*p); return h; }
static void gen90(void)                                  /* (NT 3.1 only: a NULL DACL, services and users share it) */
{
    SECURITY_DESCRIPTOR sd; SECURITY_ATTRIBUTES sa; HANDLE m;
    if (g_genst90) return;
    sa.nLength = sizeof sa; sa.bInheritHandle = FALSE; sa.lpSecurityDescriptor = &sd;
    if (InitializeSecurityDescriptor(&sd, 1) && SetSecurityDescriptorDacl(&sd, TRUE, NULL, FALSE) &&
        (m = CreateFileMappingA((HANDLE)(LONG_PTR)-1, &sa, PAGE_READWRITE, 0, 4096, "RexLfnMaps")) != NULL)
        g_gen90 = (long volatile *)MapViewOfFile(m, FILE_MAP_READ | FILE_MAP_WRITE, 0, 0, 0);            /* (kept until the program ends) */
    g_genst90 = 1;
}
static void bump90(void) { DWORD e = GetLastError(); gen90(); if (g_gen90) InterlockedIncrement((LONG *)g_gen90); SetLastError(e); }
static void drop90(MAP90 *e) { free90(e->m); if (e->l) HeapFree(GetProcessHeap(), 0, e->l); e->m = NULL; e->l = NULL; e->n = 0; }
static void fill90(MAP90 *e)
{
    char *p; LINE90 l; int n = 0; WCHAR w[MAX_PATH]; int i;
    e->gen = g_gen90 ? *g_gen90 : 0; e->tick = g_now90;
    if ((e->m = p = read90(e->dir)) == NULL) return;
    while (line90(&p, &l)) n++;
    e->l = (LINE90 *)HeapAlloc(GetProcessHeap(), 0, (n + 1) * (sizeof(LINE90) + 2 * sizeof(DWORD)));
    if (!e->l) { free90(e->m); e->m = NULL; e->gen--; return; }
    e->hl = (DWORD *)(e->l + n); e->hs = e->hl + n;
    for (p = e->m; e->n < n && line90(&p, &l); e->n++) {
        e->l[e->n] = l; dec90(l.lg, l.nl, w, MAX_PATH); e->hl[e->n] = hash90(w);
        for (i = 0; i < l.ns; i++) w[i] = (WCHAR)(BYTE)l.sh[i];
        w[i] = 0; e->hs[e->n] = hash90(w);
    }
}
/* the map of a folder, m NULL: it has none.  With the lock held, and good until it is given back; now: g_now90 */
static MAP90 *get90(const WCHAR *dir)
{
    MAP90 *e, **pp; int k = lstrlenW(dir); DWORD h = hash90(dir), was = GetLastError();
    gen90();
    for (pp = &g_maps90; (e = *pp) != NULL; pp = &e->next) if (e->hd == h && !lstrcmpiW(e->dir, dir)) break;
    if (e) {
        *pp = e->next; e->next = g_maps90; g_maps90 = e;                             /* the last one used comes first */
        if (!g_gen90 || e->gen != *g_gen90 || g_now90 - e->tick > 3000) { drop90(e); fill90(e); }
        SetLastError(was); return e;
    }
    if (g_nmap90 >= 64) {
        for (pp = &g_maps90; (*pp)->next; pp = &(*pp)->next) ;
        e = *pp; *pp = NULL; g_nmap90--; drop90(e); HeapFree(GetProcessHeap(), 0, e);
    }
    e = (MAP90 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *e + k * sizeof(WCHAR));
    if (!e) { SetLastError(was); return NULL; }
    e->hd = h; lstrcpyW(e->dir, dir); e->next = g_maps90; g_maps90 = e; g_nmap90++;
    fill90(e);
    SetLastError(was); return e;
}
static int cshort90(MAP90 *e, const WCHAR *name, WCHAR *sh)            /* toshort90 */
{
    DWORD h = hash90(name); int i, k;
    if (e && e->m) for (i = 0; i < e->n; i++) if (e->hl[i] == h && islong90(&e->l[i], name)) { for (k = 0; k < e->l[i].ns; k++) sh[k] = (WCHAR)(BYTE)e->l[i].sh[k]; sh[k] = 0; return 1; }
    return 0;
}
static int clong90(MAP90 *e, const WCHAR *sh, WCHAR *name)             /* tolong90 */
{
    DWORD h = hash90(sh); int i;
    if (e && e->m) for (i = 0; i < e->n; i++) if (e->hs[i] == h && isshort90(&e->l[i], sh)) { dec90(e->l[i].lg, e->l[i].nl, name, MAX_PATH); return 1; }
    return 0;
}
static void lock90(void);
static char *load90(const WCHAR *dir)                    /* a copy of one's own */
{
    MAP90 *e; char *b = NULL; int n;
    lock90(); g_now90 = GetTickCount(); e = get90(dir);
    if (e && e->m) { n = lstrlenA(e->m); b = (char *)HeapAlloc(GetProcessHeap(), 0, n + 1); if (b) memcpy(b, e->m, n + 1); }
    LeaveCriticalSection(&g_cs90);
    return b;
}
/* the same for one name after the other of a folder: the search begins behind
 * the last one found (*cur), for both are in the order they were made in */
static int nextlong90(char *m, char **cur, const WCHAR *sh, WCHAR *name)
{
    LINE90 l; char *p = *cur ? *cur : m, *stop = p; int again = 0;
    for (;;) {
        if (!line90(&p, &l)) { if (again || stop == m) return 0; again = 1; p = m; continue; }
        if (again && l.sh >= stop) return 0;
        if (isshort90(&l, sh)) { dec90(l.lg, l.nl, name, MAX_PATH); *cur = p; return 1; }
    }
}

/* the entry sh of dir has no other name (not the alias of a long name the file system keeps) */
static int bare90(const WCHAR *dir, const WCHAR *sh)
{
    WCHAR f[DIR90 + 16]; WIN32_FIND_DATAW fd; HANDLE h; DWORD e = GetLastError(); int r = 0;
    in90(dir, sh, f); h = FindFirstFileW(f, &fd);
    if (h != INVALID_HANDLE_VALUE) { r = !lstrcmpiW(fd.cFileName, sh); FindClose(h); }
    SetLastError(e); return r;
}

/* a new short name for lg in dir: BASE~n.EXT, not there yet.  m: the map */
static void alias90(const WCHAR *dir, const WCHAR *lg, char *m, WCHAR *out)
{
    WCHAR base[8], ext[4], probe[DIR90 + 16]; const WCHAR *dot = NULL, *p; int nb = 0, nx = 0, i, d; long n, top = 0; LINE90 l;
    while (*lg == '.' && lg[1]) lg++;                     /* ("..a" is A~1, as Windows makes it) */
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
    while (line90(&m, &l)) {                              /* the highest number of this name so far */
        int k; long v = 0;
        for (i = 0; i < l.ns && i < nb && l.sh[i] != '~' && up90((WCHAR)(BYTE)l.sh[i]) == base[i]; i++) ;
        if (i >= l.ns || l.sh[i] != '~') continue;
        for (k = i + 1; k < l.ns && l.sh[k] >= '0' && l.sh[k] <= '9'; k++) v = v * 10 + (l.sh[k] - '0');
        if (k == i + 1 || (nx ? k >= l.ns || l.sh[k] != '.' || l.ns - k - 1 != nx : k < l.ns)) continue;
        for (i = 0; i < nx && up90((WCHAR)(BYTE)l.sh[k + 1 + i]) == ext[i]; i++) ;
        if (i == nx && v > top) top = v;
    }
    if (top >= 99999L) top = 0;
    for (n = top + 1; n < 200000L; n++) {
        int dig = n < 10 ? 1 : n < 100 ? 2 : n < 1000 ? 3 : n < 10000 ? 4 : n < 100000L ? 5 : 6, keep = nb; WCHAR num[8]; long v = n;
        if (keep > 7 - dig) keep = 7 - dig;
        if (keep < 1) keep = 1;
        for (i = 0; i < keep; i++) out[i] = base[i];
        out[i++] = '~';
        for (d = dig - 1; d >= 0; d--) { num[d] = (WCHAR)('0' + v % 10); v /= 10; }
        for (d = 0; d < dig; d++) out[i++] = num[d];
        if (nx) { out[i++] = '.'; for (d = 0; d < nx; d++) out[i++] = ext[d]; }
        out[i] = 0;
        in90(dir, out, probe);
        if (GetFileAttributesW(probe) == 0xFFFFFFFFUL) return;
    }
}
/* one more line in the open map h, which holds the n bytes m */
static void add90(HANDLE h, char *m, DWORD n, const WCHAR *sh, const WCHAR *lg)
{
    char *p = m, *b = NULL, line[MAX_PATH * 3 + 24]; LINE90 l; DWORD live = 0, w; int i, k = 0;
    if (n && m[n - 1] != '\n') { line[k++] = '\r'; line[k++] = '\n'; }
    for (i = 0; sh[i] && i < 12; i++) line[k++] = (char)up90(sh[i]);
    line[k++] = '\t'; k += enc90(lg, line + k, MAX_PATH * 3); line[k++] = '\r'; line[k++] = '\n';
    if (n > 2048) while (line90(&p, &l)) live += l.ns + l.nl + 3;
    if (n > 2048 && live < n / 2) b = (char *)HeapAlloc(GetProcessHeap(), 0, n + k);
    if (b) {
        DWORD o = 0;
        for (p = m; line90(&p, &l); ) { memcpy(b + o, l.sh, l.ns + 1 + l.nl); o += l.ns + 1 + l.nl; b[o++] = '\r'; b[o++] = '\n'; }
        memcpy(b + o, line, k); o += k;
        for (live = o; live < n; live++) b[live] = '\n';
        SetFilePointer(h, 0, NULL, FILE_BEGIN); WriteFile(h, b, live, &w, NULL);
        SetFilePointer(h, o, NULL, FILE_BEGIN); SetEndOfFile(h);
        HeapFree(GetProcessHeap(), 0, b);
    } else { SetFilePointer(h, n, NULL, FILE_BEGIN); WriteFile(h, line, (DWORD)k, &w, NULL); }
}
/* the short name for a new long one; written down while no other program can */
static void new90(const WCHAR *dir, const WCHAR *lg, WCHAR *sh)
{
    HANDLE h = open90(dir, 1, OPEN_ALWAYS); char *m = NULL; DWORD n = 0;
    if (h != INVALID_HANDLE_VALUE) m = text90(h, &n);
    if (!m || !toshort90(m, lg, sh)) { alias90(dir, lg, m, sh); if (m) add90(h, m, n, sh, lg); }
    free90(m);
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    bump90();
}
/* the letters of an 8.3 name; one of capitals only needs no line */
static void note90(const WCHAR *dir, const WCHAR *name)
{
    int nl = lstrlenW(name), sm = small90(name, nl), hit = 0; char *m, *p, u[16]; DWORD n = 0, w; LINE90 l;
    HANDLE h = open90(dir, 1, sm ? OPEN_ALWAYS : OPEN_EXISTING);
    if (h == INVALID_HANDLE_VALUE) return;
    m = p = text90(h, &n);
    while (m && !hit && line90(&p, &l)) hit = isshort90(&l, name);
    if (hit && !sm) { SetFilePointer(h, (LONG)(l.lg - 1 - m), NULL, FILE_BEGIN); WriteFile(h, "|", 1, &w, NULL); }
    else if (hit && l.nl == nl) {
        enc90(name, u, sizeof u);
        if (memcmp(u, l.lg, nl)) { SetFilePointer(h, (LONG)(l.lg - m), NULL, FILE_BEGIN); WriteFile(h, u, (DWORD)nl, &w, NULL); }
    } else if (m && !hit && sm) add90(h, m, n, name, name);
    free90(m); CloseHandle(h);
    bump90();
}
/* a short path -> its folder and name; 0: nothing the maps know */
static int split90(const WCHAR *p, WCHAR *dir, WCHAR **name)           /* dir: DIR90 */
{
    WCHAR *fp = NULL; DWORD n;
    if (!p || !nt31_90() || (n = GetFullPathNameW(p, DIR90, dir, &fp)) == 0 || n >= DIR90 || !fp) return 0;
    if (dir[1] != ':' || !mapped90(dir[0]) || !is83(fp, lstrlenW(fp)) || fp[0] == '.') return 0;
    *name = fp;
    return 1;
}
/* The file or folder of this short path is gone: so is its long name.
 * keep: only if that is true (a file that could not be created). */
void rexsh_lfn_gone(const WCHAR *p, int check)
{
    WCHAR d[DIR90], *nm, sh[MAX_PATH]; HANDLE h; char *m, *q; LINE90 l; DWORD e = GetLastError(), w; int hit;
    if (split90(p, d, &nm) && (!check || GetFileAttributesW(p) == 0xFFFFFFFFUL)) {
        cpyn90(sh, nm, MAX_PATH); *nm = 0; hit = tilde90(sh);
        if (!hit) { for (q = m = load90(d); m && !hit && line90(&q, &l); ) hit = isshort90(&l, sh); free90(m); }      /* (most 8.3 names have no line) */
        h = hit ? open90(d, 1, OPEN_EXISTING) : INVALID_HANDLE_VALUE;
        if (h != INVALID_HANDLE_VALUE) {
            m = q = text90(h, NULL);
            while (m && line90(&q, &l)) if (isshort90(&l, sh)) { SetFilePointer(h, (LONG)(l.lg - 1 - m), NULL, FILE_BEGIN); WriteFile(h, "|", 1, &w, NULL); }
            free90(m); CloseHandle(h); bump90();
        }
    }
    SetLastError(e);
}
/* a file renamed to the same letters in another case ("read me.txt" to
 * "Read Me.txt") keeps its short name: the long one is written down anew */
void rexsh_lfn_recase(const WCHAR *p, const WCHAR *newpath)
{
    WCHAR d[DIR90], *nm, sh[MAX_PATH], t[MAX_PATH]; const WCHAR *n; char *m, *q, u[MAX_PATH * 3 + 4]; LINE90 l; HANDLE h; DWORD e = GetLastError(), w; int k;
    n = last90(newpath, &k);
    if (k > 0 && k < MAX_PATH && split90(p, d, &nm)) {
        cpyn90(sh, nm, MAX_PATH); *nm = 0; cpyn90(t, n, k + 1);
        if (is83(t, k)) { if (!lstrcmpiW(t, sh)) note90(d, t); SetLastError(e); return; }
        k = enc90(t, u, sizeof u);
        h = open90(d, 1, OPEN_EXISTING);
        if (h != INVALID_HANDLE_VALUE) {
            m = q = text90(h, NULL);
            while (m && line90(&q, &l)) if (isshort90(&l, sh) && l.nl == k) { SetFilePointer(h, (LONG)(l.lg - m), NULL, FILE_BEGIN); WriteFile(h, u, (DWORD)k, &w, NULL); }
            free90(m); CloseHandle(h); bump90();
        }
    }
    SetLastError(e);
}
/* a folder has gone (NULL) or has another name now: the maps in memory are of folders by their names */
void rexsh_lfn_dirs(const WCHAR *p)
{
    DWORD a, e = GetLastError();
    if (nt31_90() && (!p || ((a = GetFileAttributesW(p)) != 0xFFFFFFFFUL && (a & FILE_ATTRIBUTE_DIRECTORY)))) bump90();
    SetLastError(e);
}
/* RemoveDirectory was refused: when the map is all that is left in the folder,
 * it goes, and the caller tries again.  (Measured: the help system of Office
 * 2007 empties a folder and removes it; it stayed, and the next installation
 * failed because it could not make it.) */
int rexsh_lfn_emptied(const WCHAR *dir)
{
    WCHAR f[DIR90 + 16], full[DIR90], *fp; WIN32_FIND_DATAW fd; REXDIR h; int only = 1, map = 0; DWORD n;
    if (!dir || !nt31_90() || (n = GetFullPathNameW(dir, DIR90, full, &fp)) == 0 || n >= DIR90 || full[1] != ':' || !mapped90(full[0])) return 0;
    if (!rexsh_dir_first(full, &fd, &h)) return 0;
    do {
        if (!lstrcmpW(fd.cFileName, L".") || !lstrcmpW(fd.cFileName, L"..")) continue;
        if (!lstrcmpiW(fd.cFileName, MAPNAME)) map = 1; else only = 0;
    } while (only && rexsh_dir_next(&h, &fd));
    rexsh_dir_close(&h);
    if (!only || !map) return 0;
    in90(full, MAPNAME, f);
    SetFileAttributesW(f, FILE_ATTRIBUTE_NORMAL);
    only = DeleteFileW(f); bump90();
    return only;
}

/* in -> out (the short form); create: record a new name for the last component */
static const WCHAR *map90(const WCHAR *in, WCHAR *out, int cap, int create)
{
    WCHAR full[MAX_PATH * 2], *fp, cur[DIR90]; const WCHAR *s, *q; int nl, len, kind, hits = 0;
    if (!in || !nt31_90() || !(needs90(in) || create)) return in;
    if (!GetFullPathNameW(in, MAX_PATH * 2, full, &fp)) return in;
    if (!(full[0] && full[1] == ':' && full[2] == '\\') || (kind = mapped90(full[0])) == 0) return in;
    if (kind == 2) create = 0;
    cur[0] = full[0]; cur[1] = ':'; cur[2] = '\\'; cur[3] = 0; len = 3;
    lock90(); g_now90 = GetTickCount();
    for (s = full + 3; *s; s = q) {
        WCHAR comp[MAX_PATH]; int n, last;
        while (*s == '\\') s++;
        if (!*s) break;
        for (q = s; *q && *q != '\\'; q++) ;
        n = (int)(q - s); if (n >= MAX_PATH) n = MAX_PATH - 1;
        memcpy(comp, s, n * sizeof(WCHAR)); comp[n] = 0;
        last = !*q || (q[0] == '\\' && !q[1]);
        if (!is83(comp, n) && !wild(comp, n)) {
            MAP90 *m = get90(cur); WCHAR sh[13];
            if (kind == 2) { if (cshort90(m, comp, sh) && bare90(cur, sh)) hits++; else sh[0] = 0; }
            else if (!cshort90(m, comp, sh)) { if (create && last) new90(cur, comp, sh); else alias90(cur, comp, m ? m->m : NULL, sh); }
            if (sh[0]) { lstrcpyW(comp, sh); n = lstrlenW(comp); }
        } else if (create && last && small90(comp, n)) {     /* (before it is made, as above; when that fails rexsh_lfn_gone takes it out again) */
            WCHAR f[DIR90 + 16]; in90(cur, comp, f);
            if (GetFileAttributesW(f) == 0xFFFFFFFFUL) note90(cur, comp);
        }
        nl = len + n + 1;
        if (nl >= DIR90) break;
        if (len > 3) cur[len++] = '\\';
        memcpy(cur + len, comp, n * sizeof(WCHAR)); len += n; cur[len] = 0;
    }
    LeaveCriticalSection(&g_cs90);
    if (len + 1 > cap || (kind == 2 && !hits)) return in;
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
/* The Fonts folder of the Windows folder: since Windows 95 / NT 4.0.  Windows
 * NT 3.x keeps the .TTF files in the 16-bit system folder (measured: NT 3.1).
 * Programs read the font files themselves - Microsoft's GDI+, which the .NET
 * Framework brings, builds "<Windows>\Fonts\ARIAL.TTF" from the names in the
 * registry and had no font at all ("Font '?' cannot be found") - and look
 * through the folder.  On NT 3.x without such a folder its paths mean the
 * system folder's; "everything in it" means the .TTF files. */
static int fonts90(const WCHAR *in, WCHAR *out, int cap)
{
    static int st = -1, wn; static WCHAR wd[MAX_PATH]; const WCHAR *r; int i;
    if (st == 0 || !in || !in[0] || in[1] != ':') return 0;
    if (st < 0) {
        DWORD v = GetVersion(), e = GetLastError(), a;
        if (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3) {
            wn = (int)GetWindowsDirectoryW(wd, MAX_PATH - 8);
            if (wn > 3 && wn < MAX_PATH - 8) {
                lstrcpyW(wd + wn, L"\\FONTS");
                a = GetFileAttributesW(wd);
                if (a != 0xFFFFFFFFUL && (a & FILE_ATTRIBUTE_DIRECTORY)) wn = 0; else wn += 6;
            } else wn = 0;
        }
        st = wn > 0;
        SetLastError(e);
        if (!st) return 0;
    }
    for (i = 0; i < wn; i++) { WCHAR c = in[i] == '/' ? '\\' : in[i]; if (up90(c) != up90(wd[i])) return 0; }
    r = in + wn;
    if (*r && *r != '\\' && *r != '/') return 0;
    if ((*r == '\\' || *r == '/') && r[1] == '*' && (!r[2] || (r[2] == '.' && r[3] == '*' && !r[4]))) r = L"\\*.TTF";
    if (wn + 1 + lstrlenW(r) + 1 > cap) return 0;
    {
        WCHAR t[MAX_PATH * 2];
        if (lstrlenW(r) >= MAX_PATH) return 0;
        lstrcpyW(t, wd); lstrcpyW(t + wn - 5, L"SYSTEM"); lstrcatW(t, r);
        lstrcpyW(out, t);
    }
    return 1;
}
/* "<Windows>\\FONTS\\x" as it is there (shimapi123.c): 1 = OUT has it */
int rexsh_fonts_path(const WCHAR *in, WCHAR *out, int cap) { return fonts90(in, out, cap); }
/* ---- for shimapi26.c and the other path-taking batches ---- */
int rexsh_junc_w(const WCHAR *in, WCHAR *out, int cap, int self); int rexsh_junc_a(const char *in, char *out, int cap, int self);
const WCHAR *rexsh_lfn(const WCHAR *in, WCHAR *out, int cap, int create)
{
    WCHAR tmp[MAX_PATH * 2]; const WCHAR *r; int k;
    if (in && rexsh_junc_w(in, tmp, MAX_PATH * 2, 0) && lstrlenW(tmp) < cap) in = lstrcpyW(out, tmp);       /* below a junction (shimjunc.c) */
    if (in && fonts90(in, out, cap)) in = out;
    if (in && nt31_90() && !create && in != out && vsys90(in, out, cap)) return out;
    if (!in || !nt31_90()) return in;
    if (!needs90(in)) { if (create && (r = last90(in, &k), small90(r, k))) map90(in, tmp, MAX_PATH * 2, 1); return in; }
    if (in == out) { cpyn90(tmp, in, MAX_PATH * 2); in = tmp; }
    r = map90(in, out, cap, create);
    return r == tmp ? (lstrcpyW(out, tmp), out) : r;
}
const char *rexsh_lfn_a(const char *in, char *out, int cap, int create)
{
    WCHAR w[MAX_PATH * 2], o[MAX_PATH * 2]; const WCHAR *r; DWORD v = GetVersion();
    if (!in || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) > 4) return in;
    if (LOBYTE(LOWORD(v)) == 4) { char j[MAX_PATH * 2]; return rexsh_junc_a(in, j, MAX_PATH * 2, 0) && lstrlenA(j) < cap ? lstrcpyA(out, j) : in; }      /* below a junction (shimjunc.c), nothing else */
    {   char j[MAX_PATH * 2]; if (rexsh_junc_a(in, j, MAX_PATH * 2, 0) && lstrlenA(j) < cap) in = lstrcpyA(out, j); }
    if (!nt31_90() && (in[1] != ':' || (in[0] && !in[2]))) return in;
    if (!MultiByteToWideChar(CP_ACP, 0, in, -1, w, MAX_PATH * 2)) return in;
    if (fonts90(w, w, MAX_PATH * 2)) { if (!WideCharToMultiByte(CP_ACP, 0, w, -1, out, cap, NULL, NULL)) return in; in = out; }
    if (!nt31_90()) return in;
    if (!create && vsys90(w, o, MAX_PATH * 2)) return WideCharToMultiByte(CP_ACP, 0, o, -1, out, cap, NULL, NULL) ? out : in;
    if (!needs90(w)) { int k; if (create && (r = last90(w, &k), small90(r, k))) map90(w, o, MAX_PATH * 2, 1); return in; }
    r = map90(w, o, MAX_PATH * 2, create);
    if (r == w) return in;
    if (!WideCharToMultiByte(CP_ACP, 0, o, -1, out, cap, NULL, NULL)) return in;
    return out;
}

/* ---- FindFirstFile / FindNextFile: the long names back ---- */
typedef struct FIND90 { struct FIND90 *next; HANDLE h; char *map, *cur; int asked; WCHAR dir[DIR90]; WCHAR pat[MAX_PATH]; } FIND90;
static FIND90 *g_find90;

/* Windows' search masks.  The file systems compare with five special
 * characters: '*' any run, '?' one character, '<' any run that goes no
 * further than the last dot, '>' one character or none before a dot and at
 * the end, '"' a dot or the end; KERNEL32 turns "*.", "?" and the dot of ".*"
 * into the last three (mask90). */
static int name90(const WCHAR *m, const WCHAR *n, int len, int i)
{
    int j;
    for (; *m; m++) {
        if (*m == '*') {
            while (m[1] == '*') m++;
            if (!m[1]) return 1;
            for (j = i; j <= len; j++) if (name90(m + 1, n, len, j)) return 1;
            return 0;
        }
        if (*m == '<') {
            int end = len;
            for (j = i; j < len; j++) if (n[j] == '.') end = j + 1;
            for (j = i; j <= end; j++) if (name90(m + 1, n, len, j)) return 1;
            return 0;
        }
        if (i >= len) { if (*m == '>' || *m == '"') continue; return 0; }
        if (*m == '?') { i++; continue; }
        if (*m == '>') { if (n[i] != '.') i++; else if (!m[1]) i++; continue; }
        if (*m == '"' ? n[i] != '.' : up90(*m) != up90(n[i])) return 0;
        i++;
    }
    return i == len;
}
static void mask90(WCHAR *m)
{
    int n = lstrlenW(m), noext = n && m[n - 1] == '.', i;
    while (n && (m[n - 1] == '.' || m[n - 1] == ' ')) n--;
    for (i = 0; i < n; i++) {
        if (m[i] == '.' && (m[i + 1] == '*' || m[i + 1] == '?')) m[i] = '"';
        else if (m[i] == '?') m[i] = '>';
    }
    m[n] = 0;
    if (noext && n && m[n - 1] == '*') m[n - 1] = '<';
}
static int wm90(const WCHAR *p, const WCHAR *n)
{
    int k = lstrlenW(n);
    if (k == 2 && n[0] == '.' && n[1] == '.') k = 1;          /* (the parent folder matches what "." does) */
    return name90(p, n, k, 0);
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
static int fix90(FIND90 *s, WIN32_FIND_DATAW *fd)
{
    WCHAR lg[MAX_PATH]; int k, t;
    if (!lstrcmpiW(fd->cFileName, MAPNAME)) return 0;
    if (fd->cFileName[0] != '.') {
        t = tilde90(fd->cFileName);
        if (!s->asked) { s->asked = 1; s->map = load90(s->dir); s->cur = NULL; }
        k = s->map && nextlong90(s->map, &s->cur, fd->cFileName, lg);
        if (!k && t) { free90(s->map); s->map = load90(s->dir); s->cur = NULL; k = s->map && nextlong90(s->map, &s->cur, fd->cFileName, lg); }      /* newer than the search */
        if (k) { if (!is83(lg, lstrlenW(lg))) cpyn90(fd->cAlternateFileName, fd->cFileName, 14); cpyn90(fd->cFileName, lg, MAX_PATH); }
    }
    return !s->pat[0] || wm90(s->pat, fd->cFileName) || (fd->cAlternateFileName[0] && wm90(s->pat, fd->cAlternateFileName));
}
/* for a folder read natively (shimapi220.c).  dir: in its short form; NULL: no drive with 8.3 names only */
void *rexsh_lfn_open(const WCHAR *dir)
{
    FIND90 *s; int n = lstrlenW(dir);
    if (!nt31_90() || dir[0] == 0 || dir[1] != ':' || !mapped90(dir[0]) || n > DIR90 - 2) return NULL;
    s = (FIND90 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *s);
    if (s) { lstrcpyW(s->dir, dir); if (dir[n - 1] != '\\') { s->dir[n] = '\\'; s->dir[n + 1] = 0; } }
    return s;
}
int rexsh_lfn_entry(void *v, WCHAR *name, WCHAR *alt)    /* name: MAX_PATH, alt: 14; 0: not to be shown */
{
    WIN32_FIND_DATAW fd; int r;
    cpyn90(fd.cFileName, name, MAX_PATH); cpyn90(fd.cAlternateFileName, alt, 14);
    r = fix90((FIND90 *)v, &fd);
    cpyn90(name, fd.cFileName, MAX_PATH); cpyn90(alt, fd.cAlternateFileName, 14);
    return r;
}
int rexsh_lfn_match(const WCHAR *mask, const WCHAR *name, const WCHAR *alt) { return wm90(mask, name) || (alt[0] && wm90(mask, alt)); }
void rexsh_lfn_shut(void *v) { FIND90 *s = (FIND90 *)v; if (s) { free90(s->map); HeapFree(GetProcessHeap(), 0, s); } }
/* the other way: a path of short names (File Manager's drops, a command
 * line from Program Manager) with the long names of REXSHIM's maps put
 * back, as later Windows gives them.  Components with no map entry stay. */
const WCHAR *rexsh_lfn_long(const WCHAR *in, WCHAR *out, int cap)
{
    WCHAR shortp[MAX_PATH], one[MAX_PATH], lg[MAX_PATH]; int o = 0, so = 0, i, n, k, kind;
    const WCHAR *s = in, *q;
    if (!in || !nt31_90() || !in[0] || in[1] != ':' || !(kind = mapped90(in[0])) || lstrlenW(in) >= MAX_PATH) return in;
    out[o++] = in[0]; out[o++] = ':'; shortp[so++] = in[0]; shortp[so++] = ':';
    s = in + 2;
    for (;;) {
        while (*s == '\\' || *s == '/') s++;
        if (!*s) break;
        for (q = s; *q && *q != '\\' && *q != '/'; q++) ;
        n = (int)(q - s);
        for (i = 0; i < n; i++) one[i] = s[i];
        one[n] = 0;
        shortp[so] = 0;
        if (so == 2) { shortp[so] = '\\'; shortp[so + 1] = 0; }
        k = 0;
        if (is83(s, n) && one[0] != '.') { lock90(); if (s == in + 3) g_now90 = GetTickCount(); k = clong90(get90(shortp), one, lg); LeaveCriticalSection(&g_cs90); if (k && kind == 2 && !bare90(shortp, one)) k = 0; }
        if (o + 1 + (k ? lstrlenW(lg) : n) >= cap || so + 1 + n >= MAX_PATH) return in;
        out[o++] = '\\';
        lstrcpyW(out + o, k ? lg : one); o += lstrlenW(out + o);
        shortp[so++] = '\\'; for (i = 0; i < n; i++) shortp[so++] = s[i];
        s = q;
    }
    if (o == 2) out[o++] = '\\';
    out[o] = 0;
    return out;
}
int rexsh_lfn_active(void) { return nt31_90(); }

/* the search pattern to give the system: a wildcard last component that is
 * no 8.3 pattern ("*.lang") is searched as "*.*" and matched here against
 * the long names (HxD's language file "HxD Hex Editor.lang" was not found:
 * the 8.3 name has the extension LAN).  pat: that component, else empty. */
const WCHAR *rexsh_lfn_pattern(const WCHAR *in, const WCHAR *asked, WCHAR *out, WCHAR *pat)
{
    int n, i, k; const WCHAR *last;
    pat[0] = 0;
    if (!in || !nt31_90()) return in;
    n = lstrlenW(in);
    for (i = n; i > 0 && in[i - 1] != '\\' && in[i - 1] != '/' && in[i - 1] != ':'; i--) ;
    last = in + i;
    if (n - i >= MAX_PATH) return in;
    if (!wild(last, n - i)) { for (k = i; k < n && in[k] != '<' && in[k] != '>' && in[k] != '"'; k++) ; if (k == n) return in; }
    else if (asked && asked != in) {                         /* (GetFullPathName takes the dot from "*.", which means something) */
        for (k = lstrlenW(asked); k > 0 && asked[k - 1] != '\\' && asked[k - 1] != '/' && asked[k - 1] != ':'; k--) ;
        if (wild(asked + k, lstrlenW(asked + k)) && lstrlenW(asked + k) < MAX_PATH) last = asked + k;
    }
    {
        WCHAR full[MAX_PATH * 2], *fp;
        if (!GetFullPathNameW(in, MAX_PATH * 2, full, &fp) || !(full[1] == ':' && (k = mapped90(full[0])) != 0)) return in;
        if (k == 2) { MAP90 *m; fp = full + lstrlenW(full); while (fp > full + 3 && fp[-1] != '\\') fp--; *fp = 0; lock90(); g_now90 = GetTickCount(); m = get90(full); k = m && m->m; LeaveCriticalSection(&g_cs90); if (!k) return in; }
    }
    cpyn90(pat, last, MAX_PATH); mask90(pat);
    if (i + 4 >= MAX_PATH * 2) { pat[0] = 0; return in; }
    memcpy(out, in, i * sizeof(WCHAR)); lstrcpyW(out + i, L"*.*");
    return out;
}
/* after the system's FindFirstFileW(mapped pattern); pat from rexsh_lfn_pattern */
HANDLE rexsh_lfn_first(const WCHAR *pattern, HANDLE h, WIN32_FIND_DATAW *fd, const WCHAR *pat)
{
    WCHAR dir[MAX_PATH]; FIND90 *s;
    if (h == INVALID_HANDLE_VALUE || !nt31_90()) return h;
    dirof90(pattern, dir);
    if (!dir[0] || !(dir[1] == ':' && mapped90(dir[0]))) return h;
    s = (FIND90 *)HeapAlloc(GetProcessHeap(), 0, sizeof *s);
    if (!s) return h;
    s->h = h; s->map = s->cur = NULL; s->asked = 0; lstrcpyW(s->dir, dir); cpyn90(s->pat, pat ? pat : L"", MAX_PATH);
    while (!fix90(s, fd))
        if (!FindNextFileW(h, fd)) { FindClose(h); free90(s->map); HeapFree(GetProcessHeap(), 0, s); SetLastError(ERROR_FILE_NOT_FOUND); return INVALID_HANDLE_VALUE; }
    lock90(); s->next = g_find90; g_find90 = s; LeaveCriticalSection(&g_cs90);
    return h;
}
int rexsh_lfn_next(HANDLE h, WIN32_FIND_DATAW *fd)    /* after a successful FindNextFileW; 0: skip it */
{
    FIND90 *s;
    lock90(); for (s = g_find90; s && s->h != h; s = s->next) ; LeaveCriticalSection(&g_cs90);
    return s ? fix90(s, fd) : 1;
}
void rexsh_lfn_closed(HANDLE h)
{
    FIND90 **p, *s;
    lock90();
    for (p = &g_find90; (s = *p) != NULL && s->h != h; p = &s->next) ;
    if (s) *p = s->next;
    LeaveCriticalSection(&g_cs90);
    if (s) { free90(s->map); HeapFree(GetProcessHeap(), 0, s); }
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
const WCHAR *rexsh_ccfile(const WCHAR *f, WCHAR *out);                /* shimapi153.c: "comctl32.dll" is the program's own copy */
void rexsh_ccver(const WCHAR *file, void *data, DWORD n);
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
/* The version of a C runtime that RetroExtender itself hands to programs (REXAPPS\\REX\\VCRT: UCRTBASE,
 * VCRUNTIME140, MSVCP140 ...) and the system has not, asked for by its name alone or in the system folder.
 * (Measured: Python 3.15's set-up asks for "ucrtbase.dll", wants 10.0.10137 or later, and otherwise
 * fetches ucrt.msi from the internet.) */
static LPCWSTR vcrt90(LPCWSTR f, WCHAR *b)
{
    WCHAR sd[MAX_PATH]; char a[MAX_PATH]; LPCWSTR p = f; int k, n; DWORD e = GetLastError();
    if (!f) return NULL;
    for (k = 0; f[k]; k++) if (f[k] == '\\' || f[k] == '/' || f[k] == ':') p = f + k + 1;
    if (p != f) {
        n = (int)GetSystemDirectoryW(sd, MAX_PATH);
        if (n <= 0 || p - f != n + 1) return NULL;
        for (k = 0; k < n; k++) if (CharUpperW((LPWSTR)(ULONG_PTR)f[k]) != CharUpperW((LPWSTR)(ULONG_PTR)sd[k])) return NULL;
    }
    n = lstrlenW(p); if (n < 5 || n > 24 || lstrcmpiW(p + n - 4, L".dll")) return NULL;
    k = (int)GetEnvironmentVariableA("REX_LDR", a, MAX_PATH);
    if (k <= 0 || k >= MAX_PATH - 40) return NULL;
    while (k > 0 && a[k - 1] != '\\') k--;
    lstrcpyA(a + k, "VCRT\\"); k += 5;
    if (!WideCharToMultiByte(CP_ACP, 0, p, -1, a + k, MAX_PATH - k, NULL, NULL) || GetFileAttributesA(a) == 0xFFFFFFFFUL || !MultiByteToWideChar(CP_ACP, 0, a, -1, b, MAX_PATH)) b = NULL;
    else rexsh_trace("version of a runtime DLL", a, 0, 0);
    SetLastError(e);
    return b;
}
static LPCWSTR sys16w(LPCWSTR f, WCHAR *b)
{
    if (!nt31_90() && vsys90(f, b, MAX_PATH)) return b;        /* (NT 3.1: rexsh_lfn has done it) */
    if (vcrt90(f, b)) return b;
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
/* In a compatibility mode (REXCORE's version spoof) the system's own files
 * tell that version too.  Programs that do not trust GetVersionEx read it
 * from KERNEL32.DLL: Java since 8 (os.name was "Windows NT", os.version
 * "3.10" on NT 3.1 while everything else said Windows 7), the Universal CRT,
 * Qt, installers. */
static void fvi_mode(LPCWSTR f, LPVOID d, DWORD n)
{
    static const WCHAR *const own[] = { L"kernel32.dll", L"kernelbase.dll", L"ntdll.dll", L"user32.dll", L"gdi32.dll", L"advapi32.dll", L"shell32.dll",
                                        L"ntoskrnl.exe", L"hal.dll", L"winver.exe", L"win32k.sys" };
    static const DWORD sub[][2] = { { 7601, 17514 }, { 6002, 18005 }, { 3790, 3959 }, { 2600, 5512 }, { 2195, 7006 }, { 9200, 16384 }, { 9600, 17415 } };
    typedef BOOL (WINAPI *GV)(OSVERSIONINFOW *);
    HMODULE c = GetModuleHandleA("REXCORE.DLL"); GV gv; OSVERSIONINFOW v; WCHAR sd[MAX_PATH]; LPCWSTR b = f; int i, k; DWORD *x, h = GetVersion(), r = 1;
    if (!f || !d || !c || n < 0x28 + 52) return;
    for (k = 0; f[k]; k++) if (f[k] == '\\' || f[k] == '/' || f[k] == ':') b = f + k + 1;
    for (i = 0; i < (int)(sizeof own / sizeof own[0]) && lstrcmpiW(b, own[i]); i++) ;
    if (i == (int)(sizeof own / sizeof own[0])) return;
    if (b != f) {                                             /* a path: only the system folder's */
        k = (int)GetSystemDirectoryW(sd, MAX_PATH);
        if (b - f != k + 1) return;
        for (i = 0; i < k; i++) if (CharUpperW((LPWSTR)(ULONG_PTR)f[i]) != CharUpperW((LPWSTR)(ULONG_PTR)sd[i])) return;
    }
    gv = (GV)GetProcAddress(c, "GetVersionExW");
    memset(&v, 0, sizeof v); v.dwOSVersionInfoSize = sizeof v;
    if (!gv || !gv(&v) || v.dwPlatformId != 2 || (v.dwMajorVersion == LOBYTE(LOWORD(h)) && v.dwMinorVersion == HIBYTE(LOWORD(h)))) return;
    x = (DWORD *)((BYTE *)d + 0x28);                          /* VS_FIXEDFILEINFO */
    if (x[0] != 0xFEEF04BDUL) return;
    for (i = 0; i < (int)(sizeof sub / sizeof sub[0]); i++) if (sub[i][0] == v.dwBuildNumber) r = sub[i][1];
    x[2] = x[4] = MAKELONG(v.dwMinorVersion, v.dwMajorVersion);
    x[3] = x[5] = MAKELONG(r, v.dwBuildNumber);
}
/* a Control Panel item that has a stand-in on NT 3.x: the original's information (shimapi159.c, 167.c) */
const WCHAR *rexsh_orig_w(const WCHAR *p, WCHAR *out);
static LPCWSTR cpl90(LPCWSTR s, WCHAR *o)
{
    int n = s ? lstrlenW(s) : 0;
    return n > 4 && (s[n - 1] | 32) == 'l' && (s[n - 2] | 32) == 'p' && nt31_90() ? rexsh_orig_w(s, o) : s;
}
REXAPI DWORD WINAPI rex_GetFileVersionInfoSizeW(LPCWSTR f, LPDWORD h)
{
    GFVIS90 p = (GFVIS90)ver90("GetFileVersionInfoSizeW"); WCHAR b[MAX_PATH * 2], o[MAX_PATH * 2], cc[MAX_PATH]; DWORD n, r; LPCWSTR u, s = cpl90(rexsh_sysfile(rexsh_lfn(f = rexsh_ccfile(f, cc), b, MAX_PATH * 2, 0), b), o);
    if (s && nt31_90() && (n = rexsh_fvi_size(s)) != 0) { if (h) *h = 0; return n; }
    if (!p) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return 0; }
    r = p(s, h);
    return r || (u = sys16w(f, b)) == NULL ? r : p(u, h);
}
REXAPI BOOL WINAPI rex_GetFileVersionInfoW(LPCWSTR f, DWORD h, DWORD n, LPVOID d)
{
    GFVI90 p = (GFVI90)ver90("GetFileVersionInfoW"); WCHAR b[MAX_PATH * 2], o[MAX_PATH * 2], cc[MAX_PATH]; int r; LPCWSTR u, s = cpl90(rexsh_sysfile(rexsh_lfn(f = rexsh_ccfile(f, cc), b, MAX_PATH * 2, 0), b), o);
    if (s && d && nt31_90() && (r = rexsh_fvi_get(s, n, d)) >= 0) { if (r) { fvi_mode(s, d, n); rexsh_ccver(s, d, n); } return r; }
    if (!p) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    r = p(s, h, n, d);
    if (r) { fvi_mode(s, d, n); rexsh_ccver(s, d, n); }
    return r || (u = sys16w(f, b)) == NULL ? r : p(u, h, n, d);
}
/* "comctl32.dll" asked for in ANSI: the wide functions above know the program's copy (NT: both hand out the same block) */
static int cc90(LPCSTR f, WCHAR *w) { WCHAR o[MAX_PATH]; return f && !(GetVersion() & 0x80000000UL) && lstrlenA(f) == 12 && wide90(f, w) && rexsh_ccfile(w, o) == o; }
REXAPI DWORD WINAPI rex_GetFileVersionInfoSizeA(LPCSTR f, LPDWORD h)
{
    GFVISA90 p = (GFVISA90)ver90("GetFileVersionInfoSizeA"); char b[MAX_PATH * 2]; WCHAR w[MAX_PATH * 2], o[MAX_PATH * 2]; DWORD n, r; LPCSTR u, s = rexsh_sysfile_a(rexsh_lfn_a(f, b, MAX_PATH * 2, 0), b);
    if (cc90(f, w)) return rex_GetFileVersionInfoSizeW(w, h);
    if (nt31_90() && wide90(s, w) && (n = rexsh_fvi_size(cpl90(w, o))) != 0) { if (h) *h = 0; return n; }
    if (!p) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return 0; }
    r = p(s, h);
    return r || (u = sys16a(f, b)) == NULL ? r : p(u, h);
}
REXAPI BOOL WINAPI rex_GetFileVersionInfoA(LPCSTR f, DWORD h, DWORD n, LPVOID d)
{
    GFVIA90 p = (GFVIA90)ver90("GetFileVersionInfoA"); char b[MAX_PATH * 2]; WCHAR w[MAX_PATH * 2], o[MAX_PATH * 2]; int r; LPCSTR u, s = rexsh_sysfile_a(rexsh_lfn_a(f, b, MAX_PATH * 2, 0), b);
    if (cc90(f, w)) return rex_GetFileVersionInfoW(w, h, n, d);
    if (d && nt31_90() && wide90(s, w) && (r = rexsh_fvi_get(cpl90(w, o), n, d)) >= 0) { if (r) fvi_mode(w, d, n); return r; }
    if (!p) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    r = p(s, h, n, d);
    if (r && wide90(s, w)) fvi_mode(w, d, n);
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
    return nt60_90() && (!rexl_ncmp(name, "GetFileVersionInfoSizeW") || !rexl_ncmp(name, "GetFileVersionInfoW") ||
                         !rexl_ncmp(name, "GetFileVersionInfoSizeA") || !rexl_ncmp(name, "GetFileVersionInfoA"));
}
