/*
 * shimapi111.c - RetroExtender shim, batch 111: reading INF files (SETUPAPI)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows NT 3.x has no SETUPAPI.DLL (Windows 95 / NT 4.0).  Programs also
 * keep their own settings in INF form and read them with it: the setup
 * engine of Visual Studio and the .NET Framework asks for SetupOpenInfFile,
 * SetupFindFirstLine, SetupGetStringField and their like by name and said "A
 * problem has been encountered while loading the setup components" without
 * them (measured on NT 3.1).
 *
 * Here: SetupOpenInfFileA/W, SetupOpenAppendInfFileA/W, SetupCloseInfFile,
 * SetupFindFirstLineA/W, SetupFindNextLine, SetupFindNextMatchLineA/W,
 * SetupGetLineByIndexA/W, SetupGetLineCountA/W, SetupGetLineTextA/W,
 * SetupGetFieldCount, SetupGetStringFieldA/W, SetupGetIntField,
 * SetupGetMultiSzFieldA/W, SetupGetBinaryField, SetupEnumInfSectionsA/W,
 * SetupSetDirectoryIdA/W.
 *
 * The file is UTF-16 (with its byte order mark) or in the ANSI code page.
 * Sections of one name are one section; a line is "key = field, field" or
 * fields alone; ';' starts a comment and '\' at the end of a line continues
 * it, both outside quotation marks; "" inside them is one of them.  %name%
 * is replaced from [Strings] (from [Strings.<language>] first), %% by %, a
 * number by that directory.  (Installing an INF: shimapi98.c.)
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

#ifndef REXAPI
#define REXAPI
#endif

#define E111_EXPECTED_SECTION   0xE0000000UL
#define E111_WRONG_STYLE        0xE0000100UL      /* ERROR_WRONG_INF_STYLE   */
#define E111_SECTION_NOT_FOUND  0xE0000101UL
#define E111_LINE_NOT_FOUND     0xE0000102UL
#define E111_CLASS_MISMATCH     0xE0000201UL

typedef struct { int first, n, key; } LN111;                      /* fields first .. first + n - 1; key: a field or -1 */
typedef struct { WCHAR *name; LN111 *ln; int n, cap; } SC111;
typedef struct INF111 {
    DWORD magic; struct INF111 *next;                             /* appended files */
    WCHAR *buf; int nbuf;                                         /* the fields' texts, one after the other */
    WCHAR **fl; int nfl, capfl;
    SC111 *sc; int nsc, capsc;
    struct { DWORD id; WCHAR *dir; } ud[16]; int nud;
} INF111;
typedef struct { void *Inf; void *CurrentInf; UINT Section; UINT Line; } CTX111;
#define MAGIC111 0x46494E58UL

static void *al111(DWORD n) { return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n ? n : 1); }
static void fr111(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
static void *gr111(void *p, DWORD oldn, DWORD n)
{
    void *q = al111(n);
    if (q && p) { memcpy(q, p, oldn); fr111(p); }
    return q;
}
static void cpy111(WCHAR *d, const WCHAR *s, int cap) { int i; for (i = 0; s[i] && i < cap - 1; i++) d[i] = s[i]; d[i] = 0; }      /* (NT 3.1 has no lstrcpyn) */
static int sp111(WCHAR c) { return c == ' ' || c == '\t' || c == '\r' || c == 0xA0 || c == 0xFEFF; }

static int field111(INF111 *f, const WCHAR *s, int n)
{
    if (f->nfl == f->capfl) {
        int c = f->capfl ? f->capfl * 2 : 256; WCHAR **q = (WCHAR **)gr111(f->fl, (DWORD)(f->capfl * sizeof *q), (DWORD)(c * sizeof *q));
        if (!q) return -1;
        f->fl = q; f->capfl = c;
    }
    f->fl[f->nfl] = f->buf + f->nbuf;
    memcpy(f->buf + f->nbuf, s, (SIZE_T)n * sizeof(WCHAR)); f->nbuf += n; f->buf[f->nbuf++] = 0;
    return f->nfl++;
}
static int sect111(const INF111 *f, LPCWSTR name)
{
    int i;
    for (i = 0; i < f->nsc; i++) if (!lstrcmpiW(f->sc[i].name, name)) return i;
    return -1;
}
static int addsect111(INF111 *f, const WCHAR *s, int n)
{
    int k = field111(f, s, n), i;
    if (k < 0) return -1;
    i = sect111(f, f->fl[k]);
    if (i >= 0) return i;
    if (f->nsc == f->capsc) {
        int c = f->capsc ? f->capsc * 2 : 32; SC111 *q = (SC111 *)gr111(f->sc, (DWORD)(f->capsc * sizeof *q), (DWORD)(c * sizeof *q));
        if (!q) return -1;
        f->sc = q; f->capsc = c;
    }
    memset(&f->sc[f->nsc], 0, sizeof f->sc[0]); f->sc[f->nsc].name = f->fl[k];
    return f->nsc++;
}
static LN111 *addline111(INF111 *f, int s)
{
    SC111 *c = &f->sc[s];
    if (c->n == c->cap) {
        int k = c->cap ? c->cap * 2 : 16; LN111 *q = (LN111 *)gr111(c->ln, (DWORD)(c->cap * sizeof *q), (DWORD)(k * sizeof *q));
        if (!q) return NULL;
        c->ln = q; c->cap = k;
    }
    c->ln[c->n].first = f->nfl; c->ln[c->n].n = 0; c->ln[c->n].key = -1;
    return &c->ln[c->n++];
}

/* one logical line at p: the fields; returns the start of the next line */
static const WCHAR *line111(INF111 *f, int s, const WCHAR *p, const WCHAR *e, WCHAR *tmp)
{
    LN111 *l = NULL; int n = 0, q = 0, keep = 0, any = 0, i;       /* keep: characters of tmp that are not trailing blanks */
    for (;;) {
        WCHAR c = p < e ? *p : (WCHAR)'\n';
        if (!q && c == ';') { while (p < e && *p != '\n') p++; c = '\n'; }
        if (c == '\\' && !q) {
            const WCHAR *r = p + 1;                              /* a continuation: only blanks or a comment follow */
            while (r < e && sp111(*r)) r++;
            if (r < e && *r == ';') while (r < e && *r != '\n') r++;
            if (r >= e || *r == '\n') { p = r < e ? r + 1 : r; while (p < e && sp111(*p)) p++; if (p < e) continue; c = '\n'; }
        }
        if (c == '"') {
            if (q && p + 1 < e && p[1] == '"') { tmp[n++] = '"'; keep = n; p += 2; continue; }
            q = !q; any = 1; keep = n; p++; continue;
        }
        if (c == '\n' || (!q && (c == ',' || (c == '=' && l == NULL)))) {
            if (c == '\n' && !n && !any && !l) return p < e ? p + 1 : e;                 /* an empty line */
            if (!l) { l = addline111(f, s); if (!l) return e; }
            i = field111(f, tmp, keep);
            if (i < 0) return e;
            if (c == '=') { l->key = i; l->first = f->nfl; l->n = 0; }
            else l->n++;
            n = keep = 0; any = 0; q = 0;
            if (c == '\n') {
                if (l->key < 0 && l->n == 1) l->key = l->first;        /* a single field is its own key */
                return p < e ? p + 1 : e;
            }
            p++; continue;
        }
        if (!q && sp111(c)) { if (n) tmp[n++] = c == '\r' ? ' ' : c; p++; continue; }     /* blanks before a field go, inside it stay */
        tmp[n++] = c; keep = n; p++;
    }
}
static void free111(INF111 *f)
{
    int i;
    if (!f) return;
    for (i = 0; i < f->nsc; i++) fr111(f->sc[i].ln);
    for (i = 0; i < f->nud; i++) fr111(f->ud[i].dir);
    fr111(f->sc); fr111(f->fl); fr111(f->buf); f->magic = 0; fr111(f);
}
static INF111 *parse111(const WCHAR *t, int n)
{
    INF111 *f = (INF111 *)al111(sizeof *f); const WCHAR *p = t, *e; WCHAR *tmp; int s = -1, i;
    if (!f) return NULL;
    for (i = 0; i < n; i++) if (t[i] == 0x1A || !t[i]) { n = i; break; }         /* Ctrl-Z ends a text file */
    e = t + n;
    f->magic = MAGIC111;
    f->buf = (WCHAR *)al111((DWORD)(n * 2 + 64) * sizeof(WCHAR)); tmp = (WCHAR *)al111((DWORD)(n + 16) * sizeof(WCHAR));
    if (!f->buf || !tmp) { fr111(tmp); free111(f); return NULL; }
    while (p < e) {
        const WCHAR *q = p;
        while (q < e && sp111(*q)) q++;
        if (q < e && *q == '[') {
            const WCHAR *b = ++q; while (q < e && *q != ']' && *q != '\n') q++;
            { const WCHAR *c = q; while (b < c && sp111(*b)) b++; while (c > b && sp111(c[-1])) c--; s = addsect111(f, b, (int)(c - b)); }
            while (q < e && *q != '\n') q++;
            p = q < e ? q + 1 : e;
            if (s < 0) break;
            continue;
        }
        if (s < 0) { while (q < e && *q != '\n') q++; p = q < e ? q + 1 : e; continue; }     /* before the first section */
        p = line111(f, s, p, e, tmp);
    }
    fr111(tmp);
    return f;
}
static INF111 *load111(LPCWSTR path)
{
    HANDLE h; DWORD n, got = 0; BYTE *b; WCHAR *w = NULL; int c = 0; INF111 *f = NULL; char a[MAX_PATH];
    h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE && (GetVersion() & 0x80000000UL) && WideCharToMultiByte(CP_ACP, 0, path, -1, a, sizeof a, NULL, NULL))
        h = CreateFileA(a, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    n = GetFileSize(h, NULL);
    b = (BYTE *)al111(n + 4);
    if (b && ReadFile(h, b, n, &got, NULL)) {
        if (got >= 2 && b[0] == 0xFF && b[1] == 0xFE) f = parse111((WCHAR *)(b + 2), (int)(got - 2) / 2);
        else if ((w = (WCHAR *)al111((got + 2) * sizeof(WCHAR))) != NULL) {
            c = got ? MultiByteToWideChar(CP_ACP, 0, (char *)b, (int)got, w, (int)got + 1) : 0;
            f = parse111(w, c);
        }
        if (!f) SetLastError(ERROR_NOT_ENOUGH_MEMORY);
    }
    fr111(b); fr111(w);
    { DWORD e = GetLastError(); CloseHandle(h); SetLastError(e); }
    return f;
}
static INF111 *inf111(void *h)
{
    INF111 *f = (INF111 *)h;
    if (!f || h == INVALID_HANDLE_VALUE || IsBadReadPtr(f, sizeof *f) || f->magic != MAGIC111) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    return f;
}

/* ---- strings ---- */
static void dirid111(INF111 *f, long id, WCHAR *o)
{
    int i, n;
    o[0] = 0;
    for (i = 0; i < f->nud; i++) if (f->ud[i].id == (DWORD)id) { cpy111(o, f->ud[i].dir, MAX_PATH); return; }
    if (id == 10 || id == 17 || id == 18 || id == 20 || id == 24 || id == 25 || id == 30) GetWindowsDirectoryW(o, MAX_PATH - 16);
    else if (id == 11 || id == 12 || id == 16425 || id == 51 || id == 52) GetSystemDirectoryW(o, MAX_PATH - 16);
    else if (id == 50) { GetWindowsDirectoryW(o, MAX_PATH - 16); lstrcatW(o, L"\\system"); }
    if (id == 12) lstrcatW(o, L"\\drivers");
    if (id == 17) lstrcatW(o, L"\\inf");
    if (id == 18) lstrcatW(o, L"\\help");
    if (id == 20) lstrcatW(o, L"\\fonts");
    if (id == 24 || id == 30) o[id == 30 ? 3 : 2] = 0;
    n = lstrlenW(o); if (n > 3 && o[n - 1] == '\\') o[n - 1] = 0;
}
static const WCHAR *lookup111(INF111 *f, const WCHAR *key)
{
    WCHAR sn[24]; char a[16]; int pass, i, k, s;
    for (pass = 0; pass < 3; pass++) {
        if (pass == 2) lstrcpyW(sn, L"Strings");
        else { wsprintfA(a, "%04X", (unsigned)(pass ? (GetUserDefaultLangID() & 0x3FF) : GetUserDefaultLangID())); lstrcpyW(sn, L"Strings."); for (i = 0; i <= 4; i++) sn[8 + i] = (WCHAR)a[i]; }
        s = sect111(f, sn);
        if (s < 0) continue;
        for (k = 0; k < f->sc[s].n; k++) {
            LN111 *l = &f->sc[s].ln[k];
            if (l->key >= 0 && !lstrcmpiW(f->fl[l->key], key)) return l->n ? f->fl[l->first] : L"";
        }
    }
    return NULL;
}
/* text with %name% replaced; o may be NULL (length only).  Returns the length without the end mark */
static int subst111(INF111 *f, const WCHAR *t, WCHAR *o, int cap)
{
    int n = 0;
    while (*t) {
        if (*t == '%') {
            const WCHAR *e = t + 1; WCHAR key[128], d[MAX_PATH]; int k = 0; const WCHAR *v = NULL;
            if (*e == '%') { if (o && n < cap) o[n] = '%'; n++; t += 2; continue; }
            while (*e && *e != '%' && k < 127) key[k++] = *e++;
            key[k] = 0;
            if (*e == '%') {
                long id = 0; int j; for (j = 0; key[j] >= '0' && key[j] <= '9'; j++) id = id * 10 + (key[j] - '0');
                v = lookup111(f, key);
                if (!v && j == k && k) { dirid111(f, id, d); if (d[0]) v = d; }
            }
            if (v) { while (*v) { if (o && n < cap) o[n] = *v; n++; v++; } t = e + 1; continue; }
        }
        if (o && n < cap) o[n] = *t;
        n++; t++;
    }
    if (o && n < cap) o[n] = 0;
    return n;
}

/* ---- the functions ---- */
REXAPI HANDLE WINAPI rex_SetupOpenInfFileW(PCWSTR name, PCWSTR cls, DWORD style, PUINT eline)
{
    WCHAR p[MAX_PATH], *fp; INF111 *f; int s, i, sig = 0; const WCHAR *c = NULL;
    if (eline) *eline = 0;
    if (!name || !name[0]) { SetLastError(ERROR_INVALID_PARAMETER); return INVALID_HANDLE_VALUE; }
    for (i = 0; name[i] && name[i] != '\\' && name[i] != '/' && name[i] != ':'; i++) ;
    cpy111(p, name, MAX_PATH);
    if (!name[i]) {                                   /* a bare name: %windir%\inf, then the system folder */
        WCHAR d[MAX_PATH]; GetWindowsDirectoryW(d, MAX_PATH - 8); lstrcatW(d, L"\\inf");
        if (!SearchPathW(d, name, NULL, MAX_PATH, p, &fp)) {
            GetSystemDirectoryW(d, MAX_PATH);
            if (!SearchPathW(d, name, NULL, MAX_PATH, p, &fp)) { SetLastError(ERROR_FILE_NOT_FOUND); return INVALID_HANDLE_VALUE; }
        }
    }
    f = load111(p);
    if (!f) return INVALID_HANDLE_VALUE;
    s = sect111(f, L"Version");
    if (s >= 0) for (i = 0; i < f->sc[s].n; i++) {
        LN111 *l = &f->sc[s].ln[i];
        if (l->key < 0 || !l->n) continue;
        if (!lstrcmpiW(f->fl[l->key], L"Signature")) sig = !lstrcmpiW(f->fl[l->first], L"$Chicago$") || !lstrcmpiW(f->fl[l->first], L"$Windows NT$") || !lstrcmpiW(f->fl[l->first], L"$Windows 95$");
        if (!lstrcmpiW(f->fl[l->key], L"Class")) c = f->fl[l->first];
    }
    if (!sig && !(style & 1 /* INF_STYLE_OLDNT */)) { free111(f); SetLastError(E111_WRONG_STYLE); return INVALID_HANDLE_VALUE; }
    if (cls && (!c || lstrcmpiW(c, cls))) { free111(f); SetLastError(E111_CLASS_MISMATCH); return INVALID_HANDLE_VALUE; }
    SetLastError(0);
    return (HANDLE)f;
}
static WCHAR *wide111(const char *a)
{
    int n; WCHAR *w;
    if (!a) return NULL;
    n = MultiByteToWideChar(CP_ACP, 0, a, -1, NULL, 0); w = (WCHAR *)al111((DWORD)(n + 1) * sizeof(WCHAR));
    if (w) MultiByteToWideChar(CP_ACP, 0, a, -1, w, n);
    return w;
}
REXAPI HANDLE WINAPI rex_SetupOpenInfFileA(PCSTR name, PCSTR cls, DWORD style, PUINT eline)
{
    WCHAR *n = wide111(name), *c = wide111(cls); HANDLE h = rex_SetupOpenInfFileW(n, c, style, eline); DWORD e = GetLastError();
    fr111(n); fr111(c); SetLastError(e);
    return h;
}
REXAPI BOOL WINAPI rex_SetupOpenAppendInfFileW(PCWSTR name, HANDLE to, PUINT eline)
{
    INF111 *f = inf111(to), *g; HANDLE h;
    if (!f) return FALSE;
    if (!name) { SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }       /* (the layout files of [Version] LayoutFile) */
    h = rex_SetupOpenInfFileW(name, NULL, 2, eline);
    if (h == INVALID_HANDLE_VALUE) return FALSE;
    for (g = f; g->next; g = g->next) ;
    g->next = (INF111 *)h;
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetupOpenAppendInfFileA(PCSTR name, HANDLE to, PUINT eline)
{
    WCHAR *n = wide111(name); BOOL r = rex_SetupOpenAppendInfFileW(n, to, eline); DWORD e = GetLastError();
    fr111(n); SetLastError(e);
    return r;
}
REXAPI void WINAPI rex_SetupCloseInfFile(HANDLE h)
{
    INF111 *f = inf111(h), *n;
    for (; f; f = n) { n = f->next; free111(f); }
}
static BOOL find111(INF111 *top, INF111 *f, int s, int from, LPCWSTR key, LPCWSTR sname, CTX111 *o)
{
    for (; f; f = f->next, s = -1, from = 0) {
        int i;
        if (s < 0) s = sect111(f, sname);
        if (s < 0) continue;
        for (i = from; i < f->sc[s].n; i++) {
            LN111 *l = &f->sc[s].ln[i];
            if (key && (l->key < 0 || lstrcmpiW(f->fl[l->key], key))) continue;
            o->Inf = top; o->CurrentInf = f; o->Section = (UINT)s; o->Line = (UINT)i;
            SetLastError(0);
            return TRUE;
        }
    }
    SetLastError(E111_LINE_NOT_FOUND);
    return FALSE;
}
REXAPI BOOL WINAPI rex_SetupFindFirstLineW(HANDLE h, PCWSTR sect, PCWSTR key, CTX111 *o)
{
    INF111 *f = inf111(h), *g; int any = 0;
    if (!f) return FALSE;
    if (!sect || !o) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    for (g = f; g; g = g->next) if (sect111(g, sect) >= 0) any = 1;
    if (!any) { SetLastError(E111_LINE_NOT_FOUND); return FALSE; }
    return find111(f, f, -1, 0, key, sect, o);
}
REXAPI BOOL WINAPI rex_SetupFindFirstLineA(HANDLE h, PCSTR sect, PCSTR key, CTX111 *o)
{
    WCHAR *s = wide111(sect), *k = wide111(key); BOOL r = rex_SetupFindFirstLineW(h, s, k, o); DWORD e = GetLastError();
    fr111(s); fr111(k); SetLastError(e);
    return r;
}
static INF111 *ctx111(const CTX111 *c, LN111 **l)
{
    INF111 *f = c ? inf111(c->CurrentInf) : NULL;
    if (!f) { if (!c) SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    if (c->Section >= (UINT)f->nsc || c->Line >= (UINT)f->sc[c->Section].n) { SetLastError(E111_LINE_NOT_FOUND); return NULL; }
    *l = &f->sc[c->Section].ln[c->Line];
    return f;
}
static BOOL next111(const CTX111 *in, LPCWSTR key, CTX111 *o)
{
    LN111 *l; INF111 *f = ctx111(in, &l);
    if (!f || !o) return FALSE;
    return find111((INF111 *)in->Inf, f, (int)in->Section, (int)in->Line + 1, key, f->sc[in->Section].name, o);
}
REXAPI BOOL WINAPI rex_SetupFindNextLine(const CTX111 *in, CTX111 *o) { return next111(in, NULL, o); }
REXAPI BOOL WINAPI rex_SetupFindNextMatchLineW(const CTX111 *in, PCWSTR key, CTX111 *o) { return next111(in, key, o); }
REXAPI BOOL WINAPI rex_SetupFindNextMatchLineA(const CTX111 *in, PCSTR key, CTX111 *o)
{
    WCHAR *k = wide111(key); BOOL r = next111(in, k, o); DWORD e = GetLastError();
    fr111(k); SetLastError(e);
    return r;
}
REXAPI LONG WINAPI rex_SetupGetLineCountW(HANDLE h, PCWSTR sect)
{
    INF111 *f = inf111(h); LONG n = -1; int s;
    for (; f && sect; f = f->next) if ((s = sect111(f, sect)) >= 0) n = (n < 0 ? 0 : n) + f->sc[s].n;
    SetLastError(n < 0 ? E111_SECTION_NOT_FOUND : 0);
    return n;
}
REXAPI LONG WINAPI rex_SetupGetLineCountA(HANDLE h, PCSTR sect)
{
    WCHAR *s = wide111(sect); LONG r = rex_SetupGetLineCountW(h, s); DWORD e = GetLastError();
    fr111(s); SetLastError(e);
    return r;
}
REXAPI BOOL WINAPI rex_SetupGetLineByIndexW(HANDLE h, PCWSTR sect, DWORD idx, CTX111 *o)
{
    INF111 *top = inf111(h), *f; int s;
    if (!top) return FALSE;
    if (!sect || !o) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    for (f = top; f; f = f->next) {
        if ((s = sect111(f, sect)) < 0) continue;
        if (idx < (DWORD)f->sc[s].n) { o->Inf = top; o->CurrentInf = f; o->Section = (UINT)s; o->Line = idx; SetLastError(0); return TRUE; }
        idx -= (DWORD)f->sc[s].n;
    }
    SetLastError(E111_LINE_NOT_FOUND);
    return FALSE;
}
REXAPI BOOL WINAPI rex_SetupGetLineByIndexA(HANDLE h, PCSTR sect, DWORD idx, CTX111 *o)
{
    WCHAR *s = wide111(sect); BOOL r = rex_SetupGetLineByIndexW(h, s, idx, o); DWORD e = GetLastError();
    fr111(s); SetLastError(e);
    return r;
}
REXAPI DWORD WINAPI rex_SetupGetFieldCount(const CTX111 *c)
{
    LN111 *l; INF111 *f = ctx111(c, &l);
    if (!f) return 0;
    SetLastError(0);
    return (DWORD)l->n;
}
static const WCHAR *raw111(const CTX111 *c, DWORD i, INF111 **pf)
{
    LN111 *l; INF111 *f = ctx111(c, &l);
    if (!f) return NULL;
    *pf = f;
    if (!i) { if (l->key >= 0) return f->fl[l->key]; }
    else if (i <= (DWORD)l->n) return f->fl[l->first + (int)i - 1];
    SetLastError(ERROR_INVALID_PARAMETER);
    return NULL;
}
static BOOL put111(const WCHAR *t, int n, PWSTR bw, PSTR ba, DWORD cap, PDWORD req)      /* n characters without the end mark */
{
    DWORD need = bw || !ba ? (DWORD)n + 1 : 0;
    if (ba) need = (DWORD)WideCharToMultiByte(CP_ACP, 0, t, n + 1, NULL, 0, NULL, NULL);
    if (req) *req = need;
    if (bw || ba) {
        if (cap < need) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
        if (bw) memcpy(bw, t, need * sizeof(WCHAR)); else WideCharToMultiByte(CP_ACP, 0, t, n + 1, ba, (int)cap, NULL, NULL);
    } else if (cap) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    SetLastError(0);
    return TRUE;
}
static WCHAR *text111(INF111 *f, const WCHAR *t, int *n)
{
    WCHAR *w; *n = subst111(f, t, NULL, 0);
    w = (WCHAR *)al111((DWORD)(*n + 1) * sizeof(WCHAR));
    if (w) subst111(f, t, w, *n + 1); else SetLastError(ERROR_NOT_ENOUGH_MEMORY);
    return w;
}
static BOOL sfield111(const CTX111 *c, DWORD i, PWSTR bw, PSTR ba, DWORD cap, PDWORD req)
{
    INF111 *f; const WCHAR *t = raw111(c, i, &f); WCHAR *w; int n; BOOL r; DWORD e;
    if (req) *req = 0;
    if (!t || !(w = text111(f, t, &n))) return FALSE;
    r = put111(w, n, bw, ba, cap, req); e = GetLastError();
    fr111(w); SetLastError(e);
    return r;
}
REXAPI BOOL WINAPI rex_SetupGetStringFieldW(const CTX111 *c, DWORD i, PWSTR b, DWORD n, PDWORD req) { return sfield111(c, i, b, NULL, n, req); }
REXAPI BOOL WINAPI rex_SetupGetStringFieldA(const CTX111 *c, DWORD i, PSTR b, DWORD n, PDWORD req)
{
    if (!b) {                                             /* the size in ANSI characters */
        INF111 *f; const WCHAR *t = raw111(c, i, &f); WCHAR *w; int k;
        if (!t || !(w = text111(f, t, &k))) return FALSE;
        if (req) *req = (DWORD)WideCharToMultiByte(CP_ACP, 0, w, k + 1, NULL, 0, NULL, NULL);
        fr111(w); SetLastError(n ? ERROR_INVALID_PARAMETER : 0);
        return !n;
    }
    return sfield111(c, i, NULL, b, n, req);
}
REXAPI BOOL WINAPI rex_SetupGetIntField(const CTX111 *c, DWORD i, PINT v)
{
    WCHAR b[32]; int k = 0, neg = 0; DWORD x = 0;
    if (!v) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (!sfield111(c, i, b, NULL, 32, NULL)) return FALSE;
    while (b[k] == ' ') k++;
    if (b[k] == '-') { neg = 1; k++; } else if (b[k] == '+') k++;
    if (b[k] == '0' && (b[k + 1] == 'x' || b[k + 1] == 'X')) {
        for (k += 2; b[k]; k++) {
            int d = b[k] >= '0' && b[k] <= '9' ? b[k] - '0' : (b[k] | 32) >= 'a' && (b[k] | 32) <= 'f' ? (b[k] | 32) - 'a' + 10 : -1;
            if (d < 0) { SetLastError(ERROR_INVALID_DATA); return FALSE; }
            x = x * 16 + (DWORD)d;
        }
    } else for (; b[k]; k++) { if (b[k] < '0' || b[k] > '9') { SetLastError(ERROR_INVALID_DATA); return FALSE; } x = x * 10 + (DWORD)(b[k] - '0'); }
    *v = neg ? -(INT)x : (INT)x;
    SetLastError(0);
    return TRUE;
}
static BOOL multi111(const CTX111 *c, DWORD i, PWSTR bw, PSTR ba, DWORD cap, PDWORD req)
{
    LN111 *l; INF111 *f = ctx111(c, &l); DWORD k, tot = 0; WCHAR *all, *p; BOOL r; DWORD e; int n;
    if (!f) return FALSE;
    if (!i || i > (DWORD)l->n + 1) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    for (k = i; k <= (DWORD)l->n; k++) tot += (DWORD)subst111(f, f->fl[l->first + (int)k - 1], NULL, 0) + 1;
    all = p = (WCHAR *)al111((tot + 2) * sizeof(WCHAR));
    if (!all) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    for (k = i; k <= (DWORD)l->n; k++) {
        n = subst111(f, f->fl[l->first + (int)k - 1], p, (int)(tot + 2 - (DWORD)(p - all)));
        if (!n) break;                                    /* an empty field ends the list */
        p += n + 1;
    }
    *p = 0;
    r = put111(all, (int)(p - all), bw, ba, cap, req); e = GetLastError();
    fr111(all); SetLastError(e);
    return r;
}
REXAPI BOOL WINAPI rex_SetupGetMultiSzFieldW(const CTX111 *c, DWORD i, PWSTR b, DWORD n, PDWORD req) { return multi111(c, i, b, NULL, n, req); }
REXAPI BOOL WINAPI rex_SetupGetMultiSzFieldA(const CTX111 *c, DWORD i, PSTR b, DWORD n, PDWORD req) { return multi111(c, i, NULL, b, n, req); }
REXAPI BOOL WINAPI rex_SetupGetBinaryField(const CTX111 *c, DWORD i, PBYTE b, DWORD n, PDWORD req)
{
    LN111 *l; INF111 *f = ctx111(c, &l); DWORD k, cnt;
    if (!f) return FALSE;
    if (!i || i > (DWORD)l->n) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    cnt = (DWORD)l->n - i + 1;
    if (req) *req = cnt;
    if (!b) { SetLastError(n ? ERROR_INVALID_PARAMETER : 0); return !n; }
    if (n < cnt) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    for (k = 0; k < cnt; k++) {
        const WCHAR *t = f->fl[l->first + (int)(i + k) - 1]; int v = 0, d = 0;
        for (; *t; t++, d++) {
            int x = *t >= '0' && *t <= '9' ? *t - '0' : (*t | 32) >= 'a' && (*t | 32) <= 'f' ? (*t | 32) - 'a' + 10 : -1;
            if (x < 0 || d >= 2) { SetLastError(ERROR_INVALID_DATA); return FALSE; }
            v = v * 16 + x;
        }
        b[k] = (BYTE)v;
    }
    SetLastError(0);
    return TRUE;
}
/* a whole line without its key: the fields, joined by commas */
static BOOL ltext111(CTX111 *c, HANDLE h, LPCWSTR sect, LPCWSTR key, PWSTR bw, PSTR ba, DWORD cap, PDWORD req)
{
    CTX111 x; LN111 *l; INF111 *f; int k, tot = 0, n = 0; WCHAR *all; BOOL r; DWORD e;
    if (!c) { if (!rex_SetupFindFirstLineW(h, sect, key, &x)) return FALSE; c = &x; }
    f = ctx111(c, &l);
    if (!f) return FALSE;
    for (k = 0; k < l->n; k++) tot += subst111(f, f->fl[l->first + k], NULL, 0) + 1;
    all = (WCHAR *)al111((DWORD)(tot + 2) * sizeof(WCHAR));
    if (!all) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    for (k = 0; k < l->n; k++) { if (k) all[n++] = ','; n += subst111(f, f->fl[l->first + k], all + n, tot + 2 - n); }
    all[n] = 0;
    r = put111(all, n, bw, ba, cap, req); e = GetLastError();
    fr111(all); SetLastError(e);
    return r;
}
REXAPI BOOL WINAPI rex_SetupGetLineTextW(CTX111 *c, HANDLE h, PCWSTR sect, PCWSTR key, PWSTR b, DWORD n, PDWORD req) { return ltext111(c, h, sect, key, b, NULL, n, req); }
REXAPI BOOL WINAPI rex_SetupGetLineTextA(CTX111 *c, HANDLE h, PCSTR sect, PCSTR key, PSTR b, DWORD n, PDWORD req)
{
    WCHAR *s = wide111(sect), *k = wide111(key); BOOL r = ltext111(c, h, s, k, NULL, b, n, req); DWORD e = GetLastError();
    fr111(s); fr111(k); SetLastError(e);
    return r;
}
static BOOL enum111(HANDLE h, UINT i, PWSTR bw, PSTR ba, UINT cap, UINT *req)
{
    INF111 *f = inf111(h); DWORD q = 0; BOOL r;
    if (!f) return FALSE;
    for (; f; f = f->next) { if (i < (UINT)f->nsc) break; i -= (UINT)f->nsc; }
    if (!f) { SetLastError(ERROR_NO_MORE_ITEMS); return FALSE; }
    r = put111(f->sc[i].name, lstrlenW(f->sc[i].name), bw, ba, cap, &q);
    if (req) *req = q;
    return r;
}
REXAPI BOOL WINAPI rex_SetupEnumInfSectionsW(HANDLE h, UINT i, PWSTR b, UINT n, UINT *req) { return enum111(h, i, b, NULL, n, req); }
REXAPI BOOL WINAPI rex_SetupEnumInfSectionsA(HANDLE h, UINT i, PSTR b, UINT n, UINT *req) { return enum111(h, i, NULL, b, n, req); }
REXAPI BOOL WINAPI rex_SetupSetDirectoryIdW(HANDLE h, DWORD id, PCWSTR dir)
{
    INF111 *f = inf111(h); int i; WCHAR *w;
    if (!f) return FALSE;
    for (i = 0; i < f->nud; i++) if (f->ud[i].id == id) break;
    if (!dir) { if (i < f->nud) { fr111(f->ud[i].dir); f->ud[i] = f->ud[--f->nud]; } return TRUE; }
    if (i == 16) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    w = (WCHAR *)al111((DWORD)(lstrlenW(dir) + 1) * sizeof(WCHAR));
    if (!w) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    lstrcpyW(w, dir);
    if (i < f->nud) fr111(f->ud[i].dir); else f->nud++;
    f->ud[i].id = id; f->ud[i].dir = w;
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetupSetDirectoryIdA(HANDLE h, DWORD id, PCSTR dir)
{
    WCHAR *d = wide111(dir); BOOL r = rex_SetupSetDirectoryIdW(h, id, d); DWORD e = GetLastError();
    fr111(d); SetLastError(e);
    return r;
}
