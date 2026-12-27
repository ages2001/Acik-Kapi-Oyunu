/*
 * shimapi115.c - RetroExtender shim: signed .NET programs on Windows NT 3.x;
 *                performance counter names (loadperf)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * MapViewOfFile / MapViewOfFileEx
 *   Windows NT 3.x starts no program that asks for a later subsystem version
 *   than its own, so REXLDR writes 3.10 into the header of a .NET program and
 *   keeps the program's own number in reserved words of the DOS header
 *   (rexpe.c, rexpe_lower_subsystem).  Nothing else of such a file changes - but many
 *   .NET programs are signed ("strong name"), and the common language runtime
 *   computes the signature's hash over the file, header included.  Measured
 *   with RegSvcs.exe of .NET 2.0: "Strong name validation failed", 8013141A.
 *   When a file is mapped for reading and turns out to be a .NET program
 *   REXLDR prepared, the page with the header becomes the caller's private
 *   copy with the program's own numbers in it: the runtime checks what the
 *   program's maker signed.  The file itself stays as it is.
 *
 * LoadPerfCounterTextStringsA/W, UnloadPerfCounterTextStringsA/W
 *   Installers name their performance counters with it (LODCTR.EXE).  See
 *   the second half of the file.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexperf.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);        /* shimapi25.c */

/* asked by RexWantsOverride (shimapi17.c) and, for imports, rexh_map in rexhost.h */
int rexsh_map_override(const char *name)
{
    DWORD v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4) return 0;
    return !rexl_ncmp(name, "MapViewOfFile") || !rexl_ncmp(name, "MapViewOfFileEx");
}
static void own_header115(BYTE *p)
{
    MEMORY_BASIC_INFORMATION mi; DWORD pe, own, old, x, e = GetLastError(); BYTE *opt;
    /* (a view may be of pages that are only reserved, or that may not be read: Wine's virtual memory test) */
    if (VirtualQuery(p, &mi, sizeof mi) == sizeof mi && mi.RegionSize >= 0x200 && mi.State == MEM_COMMIT &&
        (mi.Protect & 0xFF) != PAGE_NOACCESS && (mi.Protect & 0xFF) != PAGE_EXECUTE && !(mi.Protect & PAGE_GUARD) && p[0] == 'M' && p[1] == 'Z') {
        pe = *(const DWORD *)(p + 0x3C);
        if (pe >= 0x40 && pe < mi.RegionSize - 0x108 && *(const DWORD *)(p + pe) == 0x00004550UL) {
            opt = p + pe + 24; own = *(const DWORD *)(p + 0x38);
            if (HIWORD(own) < 3 || HIWORD(own) > 10 || LOWORD(own) >= 100) own = *(const DWORD *)(opt + 52);      /* (an older RetroExtender kept it there) */
            if (!own) own = 0x00040000UL;                  /* (prepared before the number was kept: 4.0, what every compiler of the time wrote) */
            if (*(const WORD *)opt == 0x10B && *(const WORD *)(opt + 48) == 3 && *(const WORD *)(opt + 50) <= 51 && HIWORD(own) >= 3 && HIWORD(own) <= 10 && LOWORD(own) < 100 &&
                *(const DWORD *)(opt + 92) > 14 && *(const DWORD *)(opt + 96 + 14 * 8)) {        /* the CLR header: a .NET image */
                if (VirtualProtect(p, pe + 0x80, PAGE_WRITECOPY, &old)) {
                    if (*(const DWORD *)(p + 0x38) == own) *(DWORD *)(p + 0x38) = 0;
                    *(WORD *)(opt + 48) = HIWORD(own); *(WORD *)(opt + 50) = LOWORD(own); *(DWORD *)(opt + 52) = 0;
                    VirtualProtect(p, pe + 0x80, old, &x);
                    rexsh_trace("a .NET program mapped: its own header", "", own, 0);
                } else rexsh_trace("a .NET program mapped: header not writable", "", own, GetLastError());
            }
        }
    }
    SetLastError(e);
}
REXAPI LPVOID WINAPI rex_MapViewOfFile(HANDLE h, DWORD acc, DWORD hi, DWORD lo, SIZE_T n)
{
    BYTE *p = (BYTE *)MapViewOfFile(h, acc, hi, lo, n);
    if (p && !hi && !lo && !(acc & FILE_MAP_WRITE) && (n == 0 || n >= 0x200)) own_header115(p);
    return p;
}
REXAPI LPVOID WINAPI rex_MapViewOfFileEx(HANDLE h, DWORD acc, DWORD hi, DWORD lo, SIZE_T n, LPVOID at)
{
    BYTE *p = (BYTE *)MapViewOfFileEx(h, acc, hi, lo, n, at);
    if (p && !hi && !lo && !(acc & FILE_MAP_WRITE) && (n == 0 || n >= 0x200)) own_header115(p);
    return p;
}

/* ---- performance counter names (LOADPERF.DLL, Windows NT 4.0) ----------------
 * Windows NT 3.1 keeps the names of all counters in the registry,
 *     HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Perflib
 *         Last Counter, Last Help        the highest numbers given out
 *         009\Counters, 009\Help         "number\0text\0" ... "\0"
 * (read from its hive), a service's own numbers under its Performance key:
 * First/Last Counter, First/Last Help.  LODCTR enters the names of a .INI
 * file there: [info] drivername= and symbolfile= (a C header with the
 * counters' offsets), [text] <symbol>_<language>_NAME= and _HELP=.
 * Windows NT 3.5 and 3.51 keep the names in files and bring a LODCTR.EXE,
 * which is started there. */
#define PERFLIB115 "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Perflib"

static WCHAR *load115(const WCHAR *file, DWORD *chars)      /* a text file, ANSI or UTF-16; ends with a NUL */
{
    HANDLE h = CreateFileW(file, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); DWORD n, got = 0; BYTE *b; WCHAR *w = NULL;
    if (h == INVALID_HANDLE_VALUE) return NULL;
    n = GetFileSize(h, NULL);
    b = n < 0x2000000UL ? (BYTE *)HeapAlloc(GetProcessHeap(), 0, n + 2) : NULL;
    if (b && ReadFile(h, b, n, &got, NULL)) {
        w = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (got + 2) * sizeof(WCHAR));
        if (w) {
            if (got >= 2 && b[0] == 0xFF && b[1] == 0xFE) { n = got / 2 - 1; CopyMemory(w, b + 2, n * sizeof(WCHAR)); }
            else n = got ? (DWORD)MultiByteToWideChar(CP_ACP, 0, (LPCSTR)b, (int)got, w, (int)got + 1) : 0;
            w[n] = 0; if (chars) *chars = n;
        }
    }
    if (b) HeapFree(GetProcessHeap(), 0, b);
    CloseHandle(h);
    return w;
}
static const WCHAR *line115(const WCHAR **pp, int *len)     /* the next line without the blanks around it; NULL: no more */
{
    const WCHAR *p = *pp, *e;
    if (!*p) return NULL;
    for (e = p; *e && *e != '\n'; e++) ;
    *pp = *e ? e + 1 : e;
    while (p < e && (*p == ' ' || *p == '\t')) p++;
    while (e > p && (e[-1] == '\r' || e[-1] == ' ' || e[-1] == '\t')) e--;
    *len = (int)(e - p);
    return p;
}
static int same115(const WCHAR *p, const char *s, int n)    /* the first n characters, without case */
{
    int i;
    for (i = 0; i < n && s[i]; i++) if ((p[i] | 32) != (s[i] | 32)) return 0;
    return !s[i] || i == n;
}
/* the value of KEY= in [SECTION] */
static int key115(const WCHAR *t, const char *sect, const char *key, WCHAR *out, int cap)
{
    const WCHAR *l; int n, in = 0, sl = lstrlenA(sect), kl = lstrlenA(key), i;
    while ((l = line115(&t, &n)) != NULL) {
        if (n && *l == '[') { in = n == sl + 2 && same115(l + 1, sect, sl); continue; }
        if (!in || n <= kl || !same115(l, key, kl)) continue;
        for (i = kl; i < n && (l[i] == ' ' || l[i] == '\t'); i++) ;
        if (i >= n || l[i] != '=') continue;
        for (i++; i < n && (l[i] == ' ' || l[i] == '\t'); i++) ;
        for (n -= i, l += i, i = 0; i < n && i < cap - 1; i++) out[i] = l[i];
        out[i] = 0;
        return 1;
    }
    return 0;
}
/* "#define NAME 12" in the header; -1: not there */
static long def115(const WCHAR *h, const WCHAR *name, int nl)
{
    const WCHAR *l; int n, i, k; long v;
    while ((l = line115(&h, &n)) != NULL) {
        if (n < 9 || l[0] != '#') continue;
        for (i = 1; i < n && (l[i] == ' ' || l[i] == '\t'); i++) ;
        if (n - i < 7 || !same115(l + i, "define", 6)) continue;
        for (i += 6; i < n && (l[i] == ' ' || l[i] == '\t'); i++) ;
        for (k = 0; k < nl && i + k < n && l[i + k] == name[k]; k++) ;
        if (k < nl) continue;
        i += nl;
        if (i >= n || (l[i] != ' ' && l[i] != '\t')) continue;
        while (i < n && (l[i] == ' ' || l[i] == '\t' || l[i] == '(')) i++;
        for (v = 0, k = i; i < n && l[i] >= '0' && l[i] <= '9'; i++) v = v * 10 + (l[i] - '0');
        return i > k ? v : -1;
    }
    return -1;
}
typedef struct { WCHAR *p; DWORD n, cap; } BUF115;
static int put115(BUF115 *b, const WCHAR *s, int n)
{
    if (b->n + (DWORD)n + 2 > b->cap) {
        DWORD c = (b->n + (DWORD)n + 2) * 2; WCHAR *q = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, c * sizeof(WCHAR));
        if (!q) return 0;
        if (b->p) { CopyMemory(q, b->p, b->n * sizeof(WCHAR)); HeapFree(GetProcessHeap(), 0, b->p); }
        b->p = q; b->cap = c;
    }
    CopyMemory(b->p + b->n, s, (DWORD)n * sizeof(WCHAR)); b->n += (DWORD)n; b->p[b->n++] = 0;
    return 1;
}
static int num115(BUF115 *b, DWORD v)
{
    char a[16]; WCHAR w[16]; int i;
    wsprintfA(a, "%lu", v); for (i = 0; a[i]; i++) w[i] = (WCHAR)a[i];
    return put115(b, w, i);
}
static DWORD dw115(HKEY k, const char *n, DWORD def) { DWORD v = 0, cb = 4, ty = 0; return RegQueryValueExA(k, n, NULL, &ty, (BYTE *)&v, &cb) == ERROR_SUCCESS && ty == REG_DWORD ? v : def; }
static LONG setdw115(HKEY k, const char *n, DWORD v) { return RegSetValueExA(k, n, 0, REG_DWORD, (const BYTE *)&v, 4); }
/* add: names behind the value's own; else: the numbers lo .. hi taken out of it */
static LONG names115(HKEY k, const char *val, const BUF115 *add, DWORD lo, DWORD hi)
{
    static const WCHAR two[1] = { 0 }; WCHAR *w = NULL; DWORD cb = 0, ty = 0; LONG r; BUF115 n = { 0 }; const WCHAR *p, *e; WCHAR nm[16]; int i;
    for (i = 0; val[i] && i < 15; i++) nm[i] = (WCHAR)val[i];
    nm[i] = 0;
    r = RegQueryValueExW(k, nm, NULL, &ty, NULL, &cb);
    if (r == ERROR_SUCCESS && cb) {
        w = (WCHAR *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, cb + 8);
        if (!w) return ERROR_NOT_ENOUGH_MEMORY;
        r = RegQueryValueExW(k, nm, NULL, &ty, (BYTE *)w, &cb);
        if (r != ERROR_SUCCESS) { HeapFree(GetProcessHeap(), 0, w); return r; }
        for (p = w, e = w + cb / sizeof(WCHAR); p < e && *p; ) {
            DWORD v = 0; const WCHAR *q = p, *t;
            for (; *p >= '0' && *p <= '9'; p++) v = v * 10 + (*p - '0');
            t = q + lstrlenW(q) + 1;
            if (!(add == NULL && v >= lo && v <= hi)) { put115(&n, q, lstrlenW(q)); put115(&n, t, lstrlenW(t)); }
            p = t + lstrlenW(t) + 1;
        }
        HeapFree(GetProcessHeap(), 0, w);
    }
    if (add && add->n) { DWORD o = 0; while (o < add->n) { int l = lstrlenW(add->p + o); put115(&n, add->p + o, l); o += (DWORD)l + 1; } }
    put115(&n, two, 0);
    r = n.p ? RegSetValueExW(k, nm, 0, REG_MULTI_SZ, (const BYTE *)n.p, n.n * sizeof(WCHAR)) : ERROR_NOT_ENOUGH_MEMORY;
    if (n.p) HeapFree(GetProcessHeap(), 0, n.p);
    return r;
}
static const WCHAR *arg115(LPCWSTR c)                       /* behind the first word */
{
    int q = 0;
    while (*c == ' ' || *c == '\t') c++;
    if (*c == '"') { q = 1; c++; while (*c && *c != '"') c++; if (*c) c++; }
    else while (*c && *c != ' ' && *c != '\t') c++;
    (void)q;
    while (*c == ' ' || *c == '\t') c++;
    return c;
}
static void word115(const WCHAR *c, WCHAR *o)
{
    int n = 0; WCHAR q = *c == '"' ? '"' : ' ';
    if (q == '"') c++;
    while (*c && *c != q && n < MAX_PATH - 1) o[n++] = *c++;
    while (n && (o[n - 1] == ' ' || o[n - 1] == '\t')) n--;
    o[n] = 0;
}
/* NT 3.5x: the system's own LODCTR / UNLODCTR */
static DWORD own_tool115(const char *tool, const WCHAR *arg)
{
    char cmd[MAX_PATH * 2 + 8], a[MAX_PATH]; STARTUPINFOA si; PROCESS_INFORMATION pi; DWORD c = 1; int n = (int)GetSystemDirectoryA(cmd, MAX_PATH);
    if (n <= 0 || !WideCharToMultiByte(CP_ACP, 0, arg, -1, a, MAX_PATH, NULL, NULL)) return ERROR_INVALID_PARAMETER;
    lstrcatA(cmd, "\\"); lstrcatA(cmd, tool);
    if (GetFileAttributesA(cmd) == 0xFFFFFFFFUL) return ERROR_CALL_NOT_IMPLEMENTED;
    lstrcatA(cmd, " "); lstrcatA(cmd, a);
    ZeroMemory(&si, sizeof si); si.cb = sizeof si; si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE;
    if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) return GetLastError();
    WaitForSingleObject(pi.hProcess, INFINITE); GetExitCodeProcess(pi.hProcess, &c);
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    return c;
}
static int perf_key115(const WCHAR *drv, REGSAM sam, HKEY *k)
{
    WCHAR p[400]; static const WCHAR a[] = L"SYSTEM\\CurrentControlSet\\Services\\";
    if (lstrlenW(drv) > 200) return 0;
    lstrcpyW(p, a); lstrcatW(p, drv); lstrcatW(p, L"\\Performance");
    return RegOpenKeyExW(HKEY_LOCAL_MACHINE, p, 0, sam, k) == ERROR_SUCCESS;
}

/* a library this system's own programs cannot load is not left where they would try (rexperf.h) */
static void own115(const WCHAR *drv)
{
    HKEY k;
    if (!perf_key115(drv, KEY_READ | KEY_WRITE, &k)) return;
    if (rexpf_move(k)) rexsh_trace("LODCTR: a library for later systems, kept from this system's programs", "", 0, 0);
    RegCloseKey(k);
}

REXAPI DWORD WINAPI rex_LoadPerfCounterTextStringsW(LPWSTR cmd, BOOL quiet)
{
    WCHAR file[MAX_PATH], full[MAX_PATH], drv[260], sym[MAX_PATH], hf[MAX_PATH * 2], *ini, *hdr = NULL, *fp; const WCHAR *t, *l; int n, any = 0;
    HKEY pl = NULL, dk = NULL, lk; DWORD r = ERROR_SUCCESS, first, fhelp, maxo = 0, i; char lang[16]; BUF115 cn, hp;
    (void)quiet;
    if (!cmd) return ERROR_INVALID_PARAMETER;
    word115(arg115(cmd), file);
    if (!file[0] || !GetFullPathNameW(file, MAX_PATH, full, &fp)) return ERROR_INVALID_PARAMETER;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, PERFLIB115, 0, KEY_READ | KEY_WRITE, &pl) != ERROR_SUCCESS) return ERROR_CANTOPEN;
    if (RegOpenKeyExA(pl, "009", 0, KEY_READ, &lk) == ERROR_SUCCESS) {
        any = RegQueryValueExA(lk, "Counters", NULL, NULL, NULL, &i) == ERROR_SUCCESS; RegCloseKey(lk);
    }
    if (!any) {
        RegCloseKey(pl); r = own_tool115("LODCTR.EXE", file);
        if (!r && (ini = load115(full, NULL)) != NULL) { if (key115(ini, "info", "drivername", drv, 260)) own115(drv); HeapFree(GetProcessHeap(), 0, ini); }
        return r;
    }
    ini = load115(full, NULL);
    if (!ini) { r = GetLastError(); RegCloseKey(pl); return r ? r : ERROR_FILE_NOT_FOUND; }
    if (!key115(ini, "info", "drivername", drv, 260) || !key115(ini, "info", "symbolfile", sym, MAX_PATH)) r = ERROR_BAD_FORMAT;
    if (!r) {
        lstrcpyW(hf, full); if (fp) hf[fp - full] = 0;
        if (sym[0] == '\\' || (sym[0] && sym[1] == ':')) lstrcpyW(hf, sym); else lstrcatW(hf, sym);
        if ((hdr = load115(hf, NULL)) == NULL) r = ERROR_FILE_NOT_FOUND;
    }
    if (!r && !perf_key115(drv, KEY_READ | KEY_WRITE, &dk)) r = ERROR_BADKEY;          /* the service has no Performance key */
    if (!r && dw115(dk, "First Counter", 0xFFFFFFFFUL) != 0xFFFFFFFFUL && dw115(dk, "First Help", 0xFFFFFFFFUL) != 0xFFFFFFFFUL) {
        rexsh_trace("LODCTR: names are there already", "", dw115(dk, "First Counter", 0), 0);
        goto out;                                                                       /* not twice */
    }
    if (!r) {
        first = dw115(pl, "Last Counter", 0) + 2; fhelp = dw115(pl, "Last Help", 1) + 2;
        for (i = 0; !r && RegEnumKeyA(pl, i, lang, sizeof lang) == ERROR_SUCCESS; i++) {
            char use[16], suf[24]; int sl, k, pass, got = 0;
            for (pass = 0; pass < 2 && !got; pass++) {                                  /* the language's own texts, else English */
                lstrcpyA(use, pass ? "009" : lang); wsprintfA(suf, "_%s_NAME", use); sl = lstrlenA(suf);
                ZeroMemory(&cn, sizeof cn); ZeroMemory(&hp, sizeof hp);
                for (t = ini, any = 0; (l = line115(&t, &n)) != NULL; ) {
                    int e, h; long v;
                    if (n && *l == '[') { any = n == 6 && same115(l + 1, "text", 4); continue; }
                    if (!any) continue;
                    for (e = 0; e < n && l[e] != '='; e++) ;
                    if (e >= n) continue;
                    for (k = e; k && (l[k - 1] == ' ' || l[k - 1] == '\t'); k--) ;
                    if (k <= sl) continue;
                    h = same115(l + k - 4, "HELP", 4);
                    if ((!h && !same115(l + k - 4, "NAME", 4)) || !same115(l + k - sl, suf, sl - 4)) continue;
                    if ((v = def115(hdr, l, k - sl)) < 0) continue;
                    for (e++; e < n && (l[e] == ' ' || l[e] == '\t'); e++) ;
                    if ((DWORD)v > maxo) maxo = (DWORD)v;
                    num115(h ? &hp : &cn, (h ? fhelp : first) + (DWORD)v); put115(h ? &hp : &cn, l + e, n - e);
                    got = 1;
                }
                if (got && RegOpenKeyExA(pl, lang, 0, KEY_READ | KEY_WRITE, &lk) == ERROR_SUCCESS) {
                    r = (DWORD)names115(lk, "Counters", &cn, 0, 0); if (!r) r = (DWORD)names115(lk, "Help", &hp, 0, 0);
                    RegCloseKey(lk);
                }
                if (cn.p) HeapFree(GetProcessHeap(), 0, cn.p);
                if (hp.p) HeapFree(GetProcessHeap(), 0, hp.p);
            }
        }
        if (!r) {
            setdw115(dk, "First Counter", first); setdw115(dk, "Last Counter", first + maxo); setdw115(dk, "First Help", fhelp); setdw115(dk, "Last Help", fhelp + maxo);
            setdw115(pl, "Last Counter", first + maxo); r = (DWORD)setdw115(pl, "Last Help", fhelp + maxo);
        }
    }
out:
    if (dk && !r && rexpf_move(dk)) rexsh_trace("LODCTR: a library for later systems, kept from this system's programs", "", 0, 0);
    rexsh_trace("LODCTR", "", r, maxo);
    if (dk) RegCloseKey(dk);
    RegCloseKey(pl);
    if (hdr) HeapFree(GetProcessHeap(), 0, hdr);
    HeapFree(GetProcessHeap(), 0, ini);
    return r;
}
REXAPI DWORD WINAPI rex_UnloadPerfCounterTextStringsW(LPWSTR cmd, BOOL quiet)
{
    WCHAR drv[MAX_PATH]; HKEY pl, dk, lk; DWORD a, b, c, d, i, cb; char lang[16]; int any = 0;
    (void)quiet;
    if (!cmd) return ERROR_INVALID_PARAMETER;
    word115(arg115(cmd), drv);
    if (!drv[0]) return ERROR_INVALID_PARAMETER;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, PERFLIB115, 0, KEY_READ | KEY_WRITE, &pl) != ERROR_SUCCESS) return ERROR_CANTOPEN;
    if (RegOpenKeyExA(pl, "009", 0, KEY_READ, &lk) == ERROR_SUCCESS) { any = RegQueryValueExA(lk, "Counters", NULL, NULL, NULL, &cb) == ERROR_SUCCESS; RegCloseKey(lk); }
    if (!any) { RegCloseKey(pl); return own_tool115("UNLODCTR.EXE", drv); }
    if (!perf_key115(drv, KEY_READ | KEY_WRITE, &dk)) { RegCloseKey(pl); return ERROR_BADKEY; }
    a = dw115(dk, "First Counter", 0); b = dw115(dk, "Last Counter", 0); c = dw115(dk, "First Help", 0); d = dw115(dk, "Last Help", 0);
    if (a > 1 && b >= a && c > 1 && d >= c) {
        for (i = 0; RegEnumKeyA(pl, i, lang, sizeof lang) == ERROR_SUCCESS; i++)
            if (RegOpenKeyExA(pl, lang, 0, KEY_READ | KEY_WRITE, &lk) == ERROR_SUCCESS) { names115(lk, "Counters", NULL, a, b); names115(lk, "Help", NULL, c, d); RegCloseKey(lk); }
        RegDeleteValueA(dk, "First Counter"); RegDeleteValueA(dk, "Last Counter"); RegDeleteValueA(dk, "First Help"); RegDeleteValueA(dk, "Last Help");
        if (dw115(pl, "Last Counter", 0) == b && a > 2) { setdw115(pl, "Last Counter", a - 2); setdw115(pl, "Last Help", c - 2); }      /* the last ones given out */
        a = ERROR_SUCCESS;
    } else a = ERROR_BADKEY;
    RegCloseKey(dk); RegCloseKey(pl);
    return a;
}
static WCHAR *wide115(LPCSTR a) { int n = a ? MultiByteToWideChar(CP_ACP, 0, a, -1, NULL, 0) : 0; WCHAR *w = n ? (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (DWORD)n * sizeof(WCHAR)) : NULL; if (w) MultiByteToWideChar(CP_ACP, 0, a, -1, w, n); return w; }
REXAPI DWORD WINAPI rex_LoadPerfCounterTextStringsA(LPSTR cmd, BOOL quiet)
{ WCHAR *w = wide115(cmd); DWORD r = w ? rex_LoadPerfCounterTextStringsW(w, quiet) : ERROR_INVALID_PARAMETER; if (w) HeapFree(GetProcessHeap(), 0, w); return r; }
REXAPI DWORD WINAPI rex_UnloadPerfCounterTextStringsA(LPSTR cmd, BOOL quiet)
{ WCHAR *w = wide115(cmd); DWORD r = w ? rex_UnloadPerfCounterTextStringsW(w, quiet) : ERROR_INVALID_PARAMETER; if (w) HeapFree(GetProcessHeap(), 0, w); return r; }
