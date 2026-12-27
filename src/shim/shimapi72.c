/*
 * shimapi72.c - RetroExtender shim: profile (.INI) files in UTF-16
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * GetPrivateProfileString / Int / Section and WritePrivateProfileString /
 * Section read and write a UTF-16LE file with a byte order mark as Unicode
 * text on Windows NT 4.0 and later.  Windows NT 3.1 does not (measured with
 * INITEST: every key of such a file reads as absent, and a write turns the
 * file into 24 bytes of mixed text), and Windows 9x has no Unicode profile
 * files at all.  Installers made with Unicode NSIS keep their page
 * descriptions in such files (InstallOptions: ioSpecial.ini, converted with
 * make_unicode): Mozilla's Firefox 115 installer showed empty pages on NT 3.1.
 *
 * For a file that starts with FF FE these functions do the work themselves;
 * every other file (and a file that does not exist yet) goes to the system's
 * function unchanged.  They are bound only on hosts whose own functions fail
 * the same test (src/common/rexhost.h, rexh_ini).
 *
 *   section and key names compare without regard to case (ASCII letters);
 *   a value loses the blanks around it and one pair of quotes;
 *   a write keeps every other line as it is, comments and blank lines
 *   included, and the file stays UTF-16LE with its byte order mark.
 *
 * A file with a long name on a FAT drive of Windows NT 3.1 is opened by its
 * short one (shimapi90.c), like in every other file function: a game read
 * its settings from "rainbowsav.ini" beside it, and NT 3.1 had only the
 * defaults for it - no saved game could be chosen.
 *
 * A section without a name ("[]") is found by Windows 2000 and XP when a
 * program asks for section "".  NT 3.1 does not find it, and every key it
 * writes there gets a "[]" of its own at the end of the file (INITEST).  Mario
 * Forever keeps its keys that way: no key moved him.  A call for section ""
 * is therefore answered here for a file in ANSI text too.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"

#define REXAPI

static int is9x72(void) { return (GetVersion() & 0x80000000UL) != 0; }
/* lstrcpynW is a stub on Windows 95 */
static void copyn72(WCHAR *d, const WCHAR *s, int cap)
{
    int i = 0;
    if (cap <= 0) return;
    while (i < cap - 1 && s[i]) { d[i] = s[i]; i++; }
    d[i] = 0;
}

/* the file a profile call means: a bare name is in the Windows folder */
static void path72(const WCHAR *file, WCHAR *out)
{
    int i, sep = 0;
    for (i = 0; file[i]; i++) if (file[i] == '\\' || file[i] == '/' || file[i] == ':') sep = 1;
    out[0] = 0;
    if (!sep) {
        char a[MAX_PATH]; UINT n = GetWindowsDirectoryA(a, MAX_PATH - 2);
        if (n && n < MAX_PATH - 2) {
            if (a[n - 1] != '\\') { a[n] = '\\'; a[n + 1] = 0; }
            MultiByteToWideChar(CP_ACP, 0, a, -1, out, MAX_PATH);
        }
    }
    i = lstrlenW(out);
    copyn72(out + i, file, MAX_PATH - i);
}
const WCHAR *rexsh_lfn(const WCHAR *in, WCHAR *out, int cap, int create);    /* shimapi90.c */
const char *rexsh_lfn_a(const char *in, char *out, int cap, int create);
int rexsh_lfn_active(void);
/* the name the system can open (b: room for MAX_PATH * 2) */
static const WCHAR *file72(const WCHAR *file, WCHAR *b, int create)
{
    WCHAR full[MAX_PATH * 2]; const WCHAR *r;
    if (!file || !rexsh_lfn_active()) return file;
    path72(file, full);
    r = rexsh_lfn(full, b, MAX_PATH * 2, create);
    return r == full ? file : r;                  /* (unchanged: as it was given, a bare name stays one) */
}
static const char *file72a(const char *file, char *b, int create)
{
    WCHAR w[MAX_PATH * 2], o[MAX_PATH * 2]; const WCHAR *r;
    if (!file || !rexsh_lfn_active() || !MultiByteToWideChar(CP_ACP, 0, file, -1, w, MAX_PATH * 2)) return file;
    r = file72(w, o, create);
    return r == w || !WideCharToMultiByte(CP_ACP, 0, r, -1, b, MAX_PATH * 2, NULL, NULL) ? file : b;
}
static HANDLE open72(const WCHAR *file, DWORD access, DWORD disp)
{
    WCHAR w[MAX_PATH * 2];
    path72(file, w);
    if (is9x72()) {
        char a[MAX_PATH];
        if (!WideCharToMultiByte(CP_ACP, 0, w, -1, a, MAX_PATH, NULL, NULL)) return INVALID_HANDLE_VALUE;
        return CreateFileA(a, access, FILE_SHARE_READ, NULL, disp, FILE_ATTRIBUTE_NORMAL, NULL);
    }
    return CreateFileW(w, access, FILE_SHARE_READ, NULL, disp, FILE_ATTRIBUTE_NORMAL, NULL);
}
/* the text of a profile file in ANSI: only for the section without a name */
static WCHAR *loada72(const WCHAR *file, DWORD *chars)
{
    HANDLE h; DWORD size, got = 0; char *a; WCHAR *t; int m = 0;
    if (!file) return NULL;
    if (is9x72()) WritePrivateProfileStringA(NULL, NULL, NULL, NULL);      /* what 9x still has in memory */
    h = open72(file, GENERIC_READ, OPEN_EXISTING);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    size = GetFileSize(h, NULL);
    a = size == 0xFFFFFFFFUL ? NULL : (char *)HeapAlloc(GetProcessHeap(), 0, size + 1);
    if (a && size && (!ReadFile(h, a, size, &got, NULL) || got != size)) { HeapFree(GetProcessHeap(), 0, a); a = NULL; }
    CloseHandle(h);
    if (!a) return NULL;
    t = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (size + 1) * sizeof(WCHAR));
    if (t) { if (size) m = MultiByteToWideChar(CP_ACP, 0, a, (int)size, t, (int)size); t[m] = 0; *chars = (DWORD)m; }
    HeapFree(GetProcessHeap(), 0, a);
    return t;
}
/* the text of a UTF-16LE profile file (without its mark, NUL terminated,
 * from the process heap), or NULL when the file is not one */
static WCHAR *load72(const WCHAR *file, DWORD *chars)
{
    HANDLE h; DWORD size, got = 0; BYTE mark[2]; WCHAR *t;
    if (!file) return NULL;
    h = open72(file, GENERIC_READ, OPEN_EXISTING);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    size = GetFileSize(h, NULL);
    if (size == 0xFFFFFFFFUL || size < 2 || !ReadFile(h, mark, 2, &got, NULL) || got != 2 || mark[0] != 0xFF || mark[1] != 0xFE) {
        CloseHandle(h); return NULL;
    }
    size -= 2;
    t = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, size + 2 * sizeof(WCHAR));
    if (!t) { CloseHandle(h); return NULL; }
    got = 0;
    if (size && !ReadFile(h, t, size, &got, NULL)) got = 0;
    CloseHandle(h);
    t[got / sizeof(WCHAR)] = 0;
    *chars = got / sizeof(WCHAR);
    return t;
}
/* the text these functions answer from, or NULL: the system's function does it */
static WCHAR *own72(const WCHAR *sec, const WCHAR *file, DWORD *chars, int *ansi)
{
    WCHAR *t = load72(file, chars);
    *ansi = 0;
    if (!t && sec && !sec[0]) { t = loada72(file, chars); *ansi = t != NULL; }
    return t;
}
static WCHAR up72(WCHAR c) { return (WCHAR)(c >= 'a' && c <= 'z' ? c - 32 : c); }
/* a[0..na) against the NUL terminated b */
static int same72(const WCHAR *a, int na, const WCHAR *b)
{
    int i;
    for (i = 0; i < na; i++) if (!b[i] || up72(a[i]) != up72(b[i])) return 0;
    return b[na] == 0;
}
static int blank72(WCHAR c) { return c == ' ' || c == '\t'; }

/* one line of the text: what it is and where its parts are */
typedef struct {
    const WCHAR *raw; int nraw;         /* the line without its line end */
    int kind;                           /* 0 other, 1 [section], 2 key=value, 3 a line without '=' */
    const WCHAR *name; int nname;       /* the section or key name */
    const WCHAR *val; int nval;         /* the value, blanks trimmed, quotes kept */
} LINE72;
/* reads the line at p; returns the start of the next one (NULL at the end) */
static const WCHAR *line72(const WCHAR *p, LINE72 *l)
{
    const WCHAR *e = p, *q, *x;
    if (!*p) return NULL;
    while (*e && *e != '\n') e++;
    l->raw = p; l->nraw = (int)(e - p);
    if (l->nraw && p[l->nraw - 1] == '\r') l->nraw--;
    l->kind = 0; l->name = l->val = p; l->nname = l->nval = 0;
    q = p; x = p + l->nraw;
    while (q < x && blank72(*q)) q++;
    if (q < x && *q == '[') {
        const WCHAR *r = q + 1;
        while (r < x && *r != ']') r++;
        if (r < x) { l->kind = 1; l->name = q + 1; l->nname = (int)(r - q - 1); }
    } else if (q < x && *q != ';') {
        const WCHAR *r = q;
        while (r < x && *r != '=') r++;
        if (r < x && r > q) {
            const WCHAR *k = r, *v = r + 1, *ve = x;
            while (k > q && blank72(k[-1])) k--;
            while (v < ve && blank72(*v)) v++;
            while (ve > v && blank72(ve[-1])) ve--;
            l->kind = 2; l->name = q; l->nname = (int)(k - q); l->val = v; l->nval = (int)(ve - v);
        } else if (r == x) {            /* (a list of names: the component lists of Visual Studio's setup) */
            while (r > q && blank72(r[-1])) r--;
            if (r > q) { l->kind = 3; l->name = q; l->nname = (int)(r - q); }
        }
    }
    return *e ? e + 1 : e;
}

/* appends n characters and a NUL to a list / string result */
typedef struct { WCHAR *out; DWORD size, used; int cut; } OUT72;
static void put72(OUT72 *o, const WCHAR *s, int n, int nul)
{
    int i;
    for (i = 0; i < n; i++) { if (o->used + 1 < o->size) o->out[o->used++] = s[i]; else { o->cut = 1; return; } }
    if (nul) { if (o->used + 1 < o->size) o->out[o->used++] = 0; else o->cut = 1; }
}

/* mode 0: the value of key; 1: the key names of the section; 2: every section
 * name; 3: the "key=value" lines of the section.  Returns the characters
 * stored (the Windows rules for truncated results); *found for mode 0 */
static DWORD read72(const WCHAR *text, int mode, const WCHAR *sec, const WCHAR *key, WCHAR *out, DWORD size, int *found)
{
    const WCHAR *p = text; LINE72 l; int in = 0; OUT72 o;
    o.out = out; o.size = size; o.used = 0; o.cut = 0;
    if (found) *found = 0;
    if (!out || !size) return 0;
    while ((p = line72(p, &l)) != NULL) {
        if (l.kind == 1) {
            in = sec && same72(l.name, l.nname, sec);
            if (mode == 2) put72(&o, l.name, l.nname, 1);
        } else if (l.kind == 3 && in) {
            if (mode == 1 || mode == 3) put72(&o, l.name, l.nname, 1);
        } else if (l.kind == 2 && in) {
            if (mode == 1) put72(&o, l.name, l.nname, 1);
            else if (mode == 3) { put72(&o, l.name, l.nname, 0); put72(&o, L"=", 1, 0); put72(&o, l.val, l.nval, 1); }
            else if (mode == 0 && same72(l.name, l.nname, key)) {
                const WCHAR *v = l.val; int n = l.nval;
                if (n >= 2 && (v[0] == '"' || v[0] == '\'') && v[n - 1] == v[0]) { v++; n -= 2; }
                put72(&o, v, n, 0);
                out[o.used] = 0;
                if (found) *found = 1;
                return o.used;
            }
        }
        if (o.cut) break;
    }
    if (mode == 0) { out[0] = 0; return 0; }
    if (o.cut) {                         /* a truncated list: two NULs, size - 2 */
        if (size >= 2) { out[size - 2] = 0; out[size - 1] = 0; return size - 2; }
        out[0] = 0; return 0;
    }
    out[o.used] = 0;                     /* the second NUL of the list */
    return o.used;
}

/* a growing text for the rewritten file */
typedef struct { WCHAR *t; DWORD n, cap; int bad; } BUF72;
static void add72(BUF72 *b, const WCHAR *s, int n)
{
    if (b->bad) return;
    if (b->n + (DWORD)n + 1 > b->cap) {
        DWORD cap = (b->n + (DWORD)n + 1) * 2 + 64;
        WCHAR *t = b->t ? (WCHAR *)HeapReAlloc(GetProcessHeap(), 0, b->t, cap * sizeof(WCHAR))
                        : (WCHAR *)HeapAlloc(GetProcessHeap(), 0, cap * sizeof(WCHAR));
        if (!t) { b->bad = 1; return; }
        b->t = t; b->cap = cap;
    }
    memcpy(b->t + b->n, s, n * sizeof(WCHAR)); b->n += n;
}
static void addz72(BUF72 *b, const WCHAR *s) { add72(b, s, lstrlenW(s)); }
static void pair72(BUF72 *b, const WCHAR *key, const WCHAR *val)
{ addz72(b, key); add72(b, L"=", 1); addz72(b, val); add72(b, L"\r\n", 2); }

/* key NULL: the section is removed (and, with lines, written anew from that
 * double-NUL list); val NULL: the key is removed; else the key is set */
static BOOL write72(const WCHAR *file, const WCHAR *text, const WCHAR *sec, const WCHAR *key, const WCHAR *val, const WCHAR *lines, int ansi)
{
    const WCHAR *p = text; LINE72 l; int in = 0, seen = 0, done = 0; BUF72 b; HANDLE h; DWORD wr; BOOL ok;
    b.t = NULL; b.n = b.cap = 0; b.bad = 0;
    while ((p = line72(p, &l)) != NULL) {
        if (l.kind == 1) {
            if (in && key && val && !done) { pair72(&b, key, val); done = 1; }      /* the key is new in its section */
            in = same72(l.name, l.nname, sec);
            if (in) seen = 1;
            if (in && !key) continue;                                             /* the section goes, header first */
        } else if (in) {
            if (!key) continue;
            if (l.kind == 2 && same72(l.name, l.nname, key)) {
                if (val && !done) { pair72(&b, key, val); done = 1; }
                continue;
            }
        }
        add72(&b, l.raw, l.nraw); add72(&b, L"\r\n", 2);
    }
    if (key && val && !done) {
        if (!seen) { add72(&b, L"[", 1); addz72(&b, sec); add72(&b, L"]\r\n", 3); }
        pair72(&b, key, val);
    }
    if (!key && lines) {
        add72(&b, L"[", 1); addz72(&b, sec); add72(&b, L"]\r\n", 3);
        while (*lines) { addz72(&b, lines); add72(&b, L"\r\n", 2); lines += lstrlenW(lines) + 1; }
    }
    if (b.bad) { if (b.t) HeapFree(GetProcessHeap(), 0, b.t); SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    h = open72(file, GENERIC_WRITE, CREATE_ALWAYS);
    if (h == INVALID_HANDLE_VALUE) { if (b.t) HeapFree(GetProcessHeap(), 0, b.t); return FALSE; }
    if (ansi) {
        int m = b.n ? WideCharToMultiByte(CP_ACP, 0, b.t, (int)b.n, NULL, 0, NULL, NULL) : 0; char *a = m ? (char *)HeapAlloc(GetProcessHeap(), 0, m) : NULL;
        ok = !b.n || (a && WideCharToMultiByte(CP_ACP, 0, b.t, (int)b.n, a, m, NULL, NULL) && WriteFile(h, a, (DWORD)m, &wr, NULL));
        if (a) HeapFree(GetProcessHeap(), 0, a);
    } else
    ok = WriteFile(h, "\xFF\xFE", 2, &wr, NULL) && (!b.n || WriteFile(h, b.t, b.n * sizeof(WCHAR), &wr, NULL));
    CloseHandle(h);
    if (b.t) HeapFree(GetProcessHeap(), 0, b.t);
    if (ok) SetLastError(0);            /* not CREATE_ALWAYS's "already exists" */
    return ok;
}

/* REX_TRACE=file with REX_TRACE_INI=1: one line for every call on a UTF-16 file */
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
static void tr72(const char *what, const WCHAR *sec, const WCHAR *key, const WCHAR *file, DWORD r)
{
    static int on = -1; char v[4], d[200], s[48], k[48], f[64]; int i, n;
    if (on < 0) on = GetEnvironmentVariableA("REX_TRACE_INI", v, sizeof v) > 0 && v[0] == '1';
    if (!on) return;
    for (i = 0; sec && sec[i] && i < 47; i++) s[i] = sec[i] < 0x80 ? (char)sec[i] : '?';
    s[i] = 0;
    for (i = 0; key && key[i] && i < 47; i++) k[i] = key[i] < 0x80 ? (char)key[i] : '?';
    k[i] = 0;
    n = file ? lstrlenW(file) : 0; if (n > 63) file += n - 63;
    for (i = 0; file && file[i] && i < 63; i++) f[i] = file[i] < 0x80 ? (char)file[i] : '?';
    f[i] = 0;
    wsprintfA(d, "[%s] %s  %s", sec ? s : "(null)", key ? k : "(null)", f);
    rexsh_trace(what, d, r, 0);
}

/* ---- the Unicode entry points ---- */
REXAPI DWORD WINAPI rex_GetPrivateProfileStringW(LPCWSTR sec, LPCWSTR key, LPCWSTR def, LPWSTR out, DWORD size, LPCWSTR file)
{
    DWORD n = 0, r; int found = 0, an; WCHAR fb[MAX_PATH * 2], *t = own72(sec, file = file72(file, fb, 0), &n, &an);
    if (!t) return size ? GetPrivateProfileStringW(sec, key, def, out, size, file) : 0;            /* (NT 3.1 answers to 0 with what lies on its stack) */
    if (!sec) r = read72(t, 2, NULL, NULL, out, size, NULL);
    else if (!key) r = read72(t, 1, sec, NULL, out, size, NULL);
    else {
        /* the default may lie in the output buffer itself (IrfanView 4.76:
         * GetPrivateProfileStringW(.., buf, buf, ..) - its list of file types
         * came back empty and no folder had a next picture) */
        WCHAR *own = NULL;
        if (def && out && def >= out && def < out + size && (own = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)(lstrlenW(def) + 1) * sizeof(WCHAR))) != NULL) def = lstrcpyW(own, def);
        r = read72(t, 0, sec, key, out, size, &found);
        if (!found && out && size) {
            if (!def) def = L"";
            copyn72(out, def, (int)size);
            r = (DWORD)lstrlenW(out);
        }
        if (own) HeapFree(GetProcessHeap(), 0, own);
    }
    HeapFree(GetProcessHeap(), 0, t);
    tr72(found || !key || !sec ? "ini get" : "ini get (default)", sec, key, file, r);
    return r;
}
REXAPI UINT WINAPI rex_GetPrivateProfileIntW(LPCWSTR sec, LPCWSTR key, INT def, LPCWSTR file)
{
    DWORD n = 0; int found = 0, neg = 0, i = 0, an; UINT v = 0; WCHAR b[40]; WCHAR fb[MAX_PATH * 2], *t = own72(sec, file = file72(file, fb, 0), &n, &an);
    if (!t) return GetPrivateProfileIntW(sec, key, def, file);
    b[0] = 0;
    if (sec && key) read72(t, 0, sec, key, b, 40, &found);
    HeapFree(GetProcessHeap(), 0, t);
    tr72(found ? "ini int" : "ini int (default)", sec, key, file, (DWORD)found);
    if (!found || !b[0]) return (UINT)def;     /* an empty value is the default too, as on Win32 */
    while (blank72(b[i])) i++;
    if (b[i] == '-') { neg = 1; i++; } else if (b[i] == '+') i++;
    while (b[i] >= '0' && b[i] <= '9') v = v * 10 + (UINT)(b[i++] - '0');
    return neg ? (UINT)(-(INT)v) : v;
}
REXAPI DWORD WINAPI rex_GetPrivateProfileSectionW(LPCWSTR sec, LPWSTR out, DWORD size, LPCWSTR file)
{
    DWORD n = 0, r; int an; WCHAR fb[MAX_PATH * 2], *t = own72(sec, file = file72(file, fb, 0), &n, &an);
    if (!t) return GetPrivateProfileSectionW(sec, out, size, file);
    r = sec ? read72(t, 3, sec, NULL, out, size, NULL) : 0;
    HeapFree(GetProcessHeap(), 0, t);
    return r;
}
REXAPI BOOL WINAPI rex_WritePrivateProfileStringW(LPCWSTR sec, LPCWSTR key, LPCWSTR val, LPCWSTR file)
{
    DWORD n = 0; int an; BOOL ok; WCHAR fb[MAX_PATH * 2], *t = own72(sec, file = file72(file, fb, 1), &n, &an);
    if (!t) return WritePrivateProfileStringW(sec, key, val, file);
    ok = sec ? write72(file, t, sec, key, val, NULL, an) : TRUE;      /* no section: "flush", nothing is cached here */
    HeapFree(GetProcessHeap(), 0, t);
    tr72(ok ? "ini set" : "ini set FAILED", sec, key, file, (DWORD)ok);
    return ok;
}
REXAPI BOOL WINAPI rex_WritePrivateProfileSectionW(LPCWSTR sec, LPCWSTR lines, LPCWSTR file)
{
    DWORD n = 0; int an; BOOL ok; WCHAR fb[MAX_PATH * 2], *t = own72(sec, file = file72(file, fb, 1), &n, &an);
    if (!t) return WritePrivateProfileSectionW(sec, lines, file);
    ok = sec ? write72(file, t, sec, NULL, NULL, lines ? lines : L"\0", an) : FALSE;
    HeapFree(GetProcessHeap(), 0, t);
    return ok;
}

/* ---- the ANSI entry points: the same file, names and values converted ---- */
static WCHAR *wide72(const char *a)
{
    int n; WCHAR *w;
    if (!a) return NULL;
    n = MultiByteToWideChar(CP_ACP, 0, a, -1, NULL, 0);
    w = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (n + 1) * sizeof(WCHAR));
    if (w) { MultiByteToWideChar(CP_ACP, 0, a, -1, w, n + 1); w[n] = 0; }
    return w;
}
/* a double-NUL list */
static WCHAR *widel72(const char *a)
{
    int n = 0, m; WCHAR *w;
    if (!a) return NULL;
    while (a[n]) n += lstrlenA(a + n) + 1;
    n++;
    m = MultiByteToWideChar(CP_ACP, 0, a, n, NULL, 0);
    w = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (m + 2) * sizeof(WCHAR));
    if (w) { MultiByteToWideChar(CP_ACP, 0, a, n, w, m); w[m] = 0; w[m + 1] = 0; }
    return w;
}
static void free72(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
static int uni72(const char *file, const char *sec)
{
    WCHAR *wf = wide72(file), *t; DWORD n = 0; int an;
    if (!wf) return 0;
    t = own72(sec && !sec[0] ? L"" : NULL, wf, &n, &an);
    free72(wf);
    if (!t) return 0;
    free72(t);
    return 1;
}
/* a wide result of n characters (NULs inside for lists) into the caller's ANSI buffer */
static DWORD narrow72(const WCHAR *w, DWORD n, char *out, DWORD size, int list)
{
    int m;
    if (!out || !size) return 0;
    m = n ? WideCharToMultiByte(CP_ACP, 0, w, (int)n, out, (int)size - (list ? 2 : 1), NULL, NULL) : 0;
    if (n && !m) {                       /* does not fit: as much as does, by the Windows rules */
        DWORD k = n;
        while (k && !(m = WideCharToMultiByte(CP_ACP, 0, w, (int)k, out, (int)size - (list ? 2 : 1), NULL, NULL))) k--;
    }
    out[m] = 0;
    if (list && (DWORD)m + 1 < size) out[m + 1] = 0;
    return (DWORD)m;
}
REXAPI DWORD WINAPI rex_GetPrivateProfileStringA(LPCSTR sec, LPCSTR key, LPCSTR def, LPSTR out, DWORD size, LPCSTR file)
{
    WCHAR *ws, *wk, *wd, *wf, *wo; DWORD r; char fb[MAX_PATH * 2];
    file = file72a(file, fb, 0);
    if (!file || !uni72(file, sec)) return GetPrivateProfileStringA(sec, key, def, out, size, file);
    if (!out || !size) return 0;
    ws = wide72(sec); wk = wide72(key); wd = wide72(def); wf = wide72(file);
    wo = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (size + 2) * sizeof(WCHAR));
    r = 0;
    if (wo && wf) {
        r = rex_GetPrivateProfileStringW(ws, wk, wd, wo, size, wf);
        r = narrow72(wo, r, out, size, !sec || !key);
    } else out[0] = 0;
    free72(ws); free72(wk); free72(wd); free72(wf); free72(wo);
    return r;
}
REXAPI UINT WINAPI rex_GetPrivateProfileIntA(LPCSTR sec, LPCSTR key, INT def, LPCSTR file)
{
    WCHAR *ws, *wk, *wf; UINT r; char fb[MAX_PATH * 2];
    file = file72a(file, fb, 0);
    if (!file || !uni72(file, sec)) return GetPrivateProfileIntA(sec, key, def, file);
    ws = wide72(sec); wk = wide72(key); wf = wide72(file);
    r = wf ? rex_GetPrivateProfileIntW(ws, wk, def, wf) : (UINT)def;
    free72(ws); free72(wk); free72(wf);
    return r;
}
REXAPI DWORD WINAPI rex_GetPrivateProfileSectionA(LPCSTR sec, LPSTR out, DWORD size, LPCSTR file)
{
    WCHAR *ws, *wf, *wo; DWORD r = 0; char fb[MAX_PATH * 2];
    file = file72a(file, fb, 0);
    if (!file || !uni72(file, sec)) return GetPrivateProfileSectionA(sec, out, size, file);
    if (!out || !size) return 0;
    ws = wide72(sec); wf = wide72(file);
    wo = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (size + 2) * sizeof(WCHAR));
    if (wo && wf) {
        r = rex_GetPrivateProfileSectionW(ws, wo, size, wf);
        r = narrow72(wo, r, out, size, 1);
    } else out[0] = 0;
    free72(ws); free72(wf); free72(wo);
    return r;
}
REXAPI BOOL WINAPI rex_WritePrivateProfileStringA(LPCSTR sec, LPCSTR key, LPCSTR val, LPCSTR file)
{
    WCHAR *ws, *wk, *wv, *wf; BOOL r; char fb[MAX_PATH * 2];
    file = file72a(file, fb, 1);
    if (!file || !uni72(file, sec)) return WritePrivateProfileStringA(sec, key, val, file);
    ws = wide72(sec); wk = wide72(key); wv = wide72(val); wf = wide72(file);
    r = wf ? rex_WritePrivateProfileStringW(ws, wk, wv, wf) : FALSE;
    free72(ws); free72(wk); free72(wv); free72(wf);
    return r;
}
REXAPI BOOL WINAPI rex_WritePrivateProfileSectionA(LPCSTR sec, LPCSTR lines, LPCSTR file)
{
    WCHAR *ws, *wl, *wf; BOOL r; char fb[MAX_PATH * 2];
    file = file72a(file, fb, 1);
    if (!file || !uni72(file, sec)) return WritePrivateProfileSectionA(sec, lines, file);
    ws = wide72(sec); wl = widel72(lines); wf = wide72(file);
    r = wf ? rex_WritePrivateProfileSectionW(ws, wl, wf) : FALSE;
    free72(ws); free72(wl); free72(wf);
    return r;
}

/* Is `name` one of this file's functions that must replace the system's own
 * on this host?  (rexh_ini() in rexhost.h is the same test at install time.) */
int rexsh_ini_override(const char *name)
{
    static const char *const names[] = {
        "GetPrivateProfileStringW", "GetPrivateProfileStringA", "GetPrivateProfileIntW", "GetPrivateProfileIntA",
        "GetPrivateProfileSectionW", "GetPrivateProfileSectionA", "WritePrivateProfileStringW",
        "WritePrivateProfileStringA", "WritePrivateProfileSectionW", "WritePrivateProfileSectionA" };
    static int old = -1; int i;
    for (i = 0; i < (int)(sizeof names / sizeof names[0]); i++) if (!rexl_ncmp(name, names[i])) break;
    if (i == (int)(sizeof names / sizeof names[0])) return 0;
    if (old < 0) {
        DWORD v = GetVersion();
        if (v & 0x80000000UL) old = 1;
        else if (LOBYTE(LOWORD(v)) >= 4) old = 0;
        else {
            char dir[MAX_PATH], f[MAX_PATH]; HANDLE h; DWORD wr;
            static const WCHAR body[] = L"[a]\r\nb=7\r\n";
            old = 1;
            if (GetTempPathA(MAX_PATH, dir) && GetTempFileNameA(dir, "rxi", 0, f)) {
                h = CreateFileA(f, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
                if (h != INVALID_HANDLE_VALUE) {
                    WriteFile(h, "\xFF\xFE", 2, &wr, NULL);
                    WriteFile(h, body, sizeof body - sizeof(WCHAR), &wr, NULL);
                    CloseHandle(h);
                    if (GetPrivateProfileIntA("a", "b", 0, f) == 7) old = 0;
                    WritePrivateProfileStringA(NULL, NULL, NULL, f);
                }
                DeleteFileA(f);
            }
        }
    }
    return old;
}
