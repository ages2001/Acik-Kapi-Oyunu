/*
 * shimapi192.c - RetroExtender shim: default programs
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * What opens an address (https:, mailto:) or a file, and which program is the
 * default for it, on systems before Windows Vista:
 *
 *   IApplicationAssociationRegistration   (the object is made in shimapi16.c)
 *       the defaults a program registers under
 *       HKLM\Software\RegisteredApplications -> its Capabilities key
 *       (URLAssociations, FileAssociations) are set, asked for and cleared as
 *       the user's choice, in the keys Vista keeps it in:
 *         HKCU\Software\Microsoft\Windows\Shell\Associations\UrlAssociations\<scheme>\UserChoice
 *         HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\FileExts\<.ext>\UserChoice
 *   RexOpenCommand   for REXCORE's ShellExecute: the command that opens an
 *       address or a file - the user's choice, then the classes (rexclass.h).
 *       Program Manager's systems (NT 3.x) know no addresses at all, and
 *       nothing of a user's own classes.
 *
 * Not there: the "Default Programs" window itself, and the check sum Windows
 * 8 and later want beside a user's choice (nobody reads it here).
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "rexlegacy.h"
#include "rexclass.h"
int rexsh_cmpia(LPCSTR a, LPCSTR b);            /* shimhost.h */
#define lstrcmpiA(a, b) rexsh_cmpia(a, b)

#define REXAPI
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
LPVOID WINAPI rex_CoTaskMemAlloc(SIZE_T n);                    /* shimapi11.c */

#define URLS192  "Software\\Microsoft\\Windows\\Shell\\Associations\\UrlAssociations"
#define EXTS192  "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FileExts"
#define NOASSOC192 ((HRESULT)0x80070483L)                       /* HRESULT_FROM_WIN32(ERROR_NO_ASSOCIATION) */
enum { T_EXT, T_URL, T_CLIENT, T_MIME };                        /* ASSOCIATIONTYPE */

/* a string value; 1 there and not empty */
static int val192(HKEY k, const char *name, char *out, DWORD cap)
{
    char raw[1024]; DWORD n = sizeof raw - 1, t = 0, m;
    out[0] = 0;
    if (RegQueryValueExA(k, name, NULL, &t, (BYTE *)raw, &n) != ERROR_SUCCESS || (t != REG_SZ && t != REG_EXPAND_SZ)) return 0;
    raw[n < sizeof raw - 1 ? n : sizeof raw - 1] = 0;
    if (t == REG_EXPAND_SZ) { m = ExpandEnvironmentStringsA(raw, out, cap); if (!m || m > cap) { out[0] = 0; return 0; } }
    else { if ((DWORD)lstrlenA(raw) >= cap) return 0; lstrcpyA(out, raw); }
    return out[0] != 0;
}
static int key192(HKEY root, const char *sub, const char *name, char *out, DWORD cap)
{
    HKEY k; int r; LONG e = root == HKEY_CLASSES_ROOT ? rexl_class_key(sub, KEY_READ, &k) : RegOpenKeyExA(root, sub, 0, KEY_READ, &k);
    out[0] = 0;
    if (e != ERROR_SUCCESS) return 0;
    r = val192(k, name, out, cap); RegCloseKey(k);
    return r;
}
static void wa192(LPCWSTR w, char *a, int cap) { if (!w || !WideCharToMultiByte(CP_ACP, 0, w, -1, a, cap, NULL, NULL)) a[0] = 0; a[cap - 1] = 0; }

/* the user's choice for an extension (".htm") or a scheme ("http") */
static int choice192(const char *what, int url, char *pid, DWORD cap)
{
    char k[300];
    if (lstrlenA(what) > 100) { pid[0] = 0; return 0; }
    wsprintfA(k, "%s\\%s\\UserChoice", url ? URLS192 : EXTS192, what);
    return key192(HKEY_CURRENT_USER, k, "Progid", pid, cap);
}
int rexsh_user_choice(const char *what, char *pid, DWORD cap) { return choice192(what, what[0] != '.', pid, cap); }      /* shimapi52.c */
/* the class that counts for it now; level 0 is the computer's alone */
static int current192(const char *what, int type, int level, char *pid, DWORD cap)
{
    char k[300], v[16]; HKEY h; DWORD n, t; LONG e;
    if (type == T_CLIENT) {
        wsprintfA(k, "Software\\Clients\\%s", what);
        return (level != 0 && key192(HKEY_CURRENT_USER, k, "", pid, cap)) || key192(HKEY_LOCAL_MACHINE, k, "", pid, cap);
    }
    if (type == T_MIME) {
        char x[64];
        wsprintfA(k, "MIME\\Database\\Content Type\\%s", what);
        return key192(HKEY_CLASSES_ROOT, k, "Extension", x, sizeof x) && current192(x, T_EXT, level, pid, cap);
    }
    if (level != 0 && choice192(what, type == T_URL, pid, cap)) return 1;
    if (type == T_EXT) {
        if (level != 0) return key192(HKEY_CLASSES_ROOT, what, "", pid, cap);
        wsprintfA(k, "Software\\Classes\\%s", what);
        return key192(HKEY_LOCAL_MACHINE, k, "", pid, cap);
    }
    /* a scheme's class has a value "URL Protocol" (mostly an empty one) or a command */
    if (level == 0) { wsprintfA(k, "Software\\Classes\\%s", what); e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, k, 0, KEY_READ, &h); }
    else e = rexl_class_key(what, KEY_READ, &h);
    pid[0] = 0;
    if (e != ERROR_SUCCESS) return 0;
    n = sizeof v; e = RegQueryValueExA(h, "URL Protocol", NULL, &t, (BYTE *)v, &n); RegCloseKey(h);
    if (e != ERROR_SUCCESS && e != ERROR_MORE_DATA) {
        char c[1024]; wsprintfA(k, "%s\\shell\\open\\command", what);
        if (!key192(HKEY_CLASSES_ROOT, k, "", c, sizeof c)) return 0;
    }
    if ((DWORD)lstrlenA(what) >= cap) return 0;
    lstrcpyA(pid, what);
    return 1;
}
static int command192(const char *pid, char *out, DWORD cap)
{
    char k[400];
    if (lstrlenA(pid) > 300) return 0;
    wsprintfA(k, "%s\\shell\\open\\command", pid);
    return key192(HKEY_CLASSES_ROOT, k, "", out, cap);
}

/* ---- the command that opens an address or a file --------------------------- */
/* the length of the scheme of an address, 0: no address ("C:\..." has one letter) */
static int scheme192(const char *s)
{
    int i;
    if (!((s[0] | 32) >= 'a' && (s[0] | 32) <= 'z')) return 0;
    for (i = 1; (s[i] >= '0' && s[i] <= '9') || ((s[i] | 32) >= 'a' && (s[i] | 32) <= 'z') || s[i] == '+' || s[i] == '-' || s[i] == '.'; i++) ;
    return s[i] == ':' && i > 1 && i < 40 ? i : 0;
}
static int fill192(LPCSTR what, int url, const char *c, LPSTR cmd, int cap);
/* the command of a class that the caller names (SEE_MASK_CLASSNAME: "https" for Chrome's page after it was uninstalled) */
REXAPI int WINAPI rex_RexClassCommand(LPCSTR cls, LPCSTR what, LPSTR cmd, int cap)
{
    char pid[300], c[1024];
    if (!cls || !cls[0] || lstrlenA(cls) >= 300 || !what || !what[0] || !cmd || cap < 16) return 0;
    if (!(cls[0] != '.' && choice192(cls, 1, pid, sizeof pid) && command192(pid, c, sizeof c)) && !command192(cls, c, sizeof c) &&
        !(cls[0] == '.' && current192(cls, T_EXT, 1, pid, sizeof pid) && command192(pid, c, sizeof c))) return 0;
    return fill192(what, scheme192(what) > 0, c, cmd, cap);
}
/* 1: cmd is the command line that opens it; 0: no program is registered for it */
REXAPI int WINAPI rex_RexOpenCommand(LPCSTR what, LPSTR cmd, int cap)
{
    char name[128], pid[300], c[1024]; const char *s, *q; int n, url;
    if (!what || !what[0] || !cmd || cap < 16) return 0;
    n = scheme192(what); url = n > 0;
    if (url) { memcpy(name, what, (size_t)n); name[n] = 0; }
    else {
        for (s = what, q = NULL; *s; s++) if (*s == '.') q = s; else if (*s == '\\' || *s == '/' || *s == ':') q = NULL;
        if (!q || lstrlenA(q) >= (int)sizeof name) return 0;
        lstrcpyA(name, q); n = lstrlenA(name);
        while (n && (name[n - 1] == '"' || name[n - 1] == ' ')) name[--n] = 0;
    }
    if (!current192(name, url ? T_URL : T_EXT, 1, pid, sizeof pid) || !command192(pid, c, sizeof c)) {
        if (url || !command192(name, c, sizeof c)) return 0;    /* an extension may have the command itself */
    }
    return fill192(what, url, c, cmd, cap);
}
/* the command with the address or file put in */
static int fill192(LPCSTR what, int url, const char *c, LPSTR cmd, int cap)
{
    char *d = cmd, *end = cmd + cap - 1; const char *s, *q; int used = 0;
    for (s = c; *s && d < end; s++) {
        if (s[0] == '%' && (s[1] == '1' || (s[1] | 32) == 'l' || (s[1] | 32) == 'v')) {
            for (q = what; *q && d < end; q++) {
                if (*q == '"') { if (url && d + 3 < end) { *d++ = '%'; *d++ = '2'; *d++ = '2'; } }      /* must not end the argument */
                else *d++ = *q;
            }
            used = 1; s++;
        } else if (s[0] == '%' && (s[1] == '*' || (s[1] >= '2' && s[1] <= '9'))) s++;
        else if (s[0] == '%' && s[1] == '%') { *d++ = '%'; s++; }
        else *d++ = *s;
    }
    if (!used) {
        if (d + lstrlenA(what) + 4 >= end) return 0;
        *d++ = ' '; *d++ = '"'; for (q = what; *q; q++) if (*q != '"') *d++ = *q; *d++ = '"';
    }
    if (d >= end) return 0;                                 /* (cut: not to be run) */
    *d = 0;
    rexsh_trace("opened with", cmd, (DWORD)url, 0);
    return 1;
}

/* ---- IApplicationAssociationRegistration ------------------------------------ */
/* the key with what a registered program can open */
static int caps192(const char *app, char *k, DWORD cap) { return key192(HKEY_LOCAL_MACHINE, "Software\\RegisteredApplications", app, k, cap) || key192(HKEY_CURRENT_USER, "Software\\RegisteredApplications", app, k, cap); }
static HKEY capkey192(const char *app, int url)
{
    char k[400]; HKEY h;
    if (!caps192(app, k, 340)) return NULL;
    lstrcatA(k, url ? "\\URLAssociations" : "\\FileAssociations");
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, k, 0, KEY_READ, &h) == ERROR_SUCCESS || RegOpenKeyExA(HKEY_CURRENT_USER, k, 0, KEY_READ, &h) == ERROR_SUCCESS) return h;
    return NULL;
}
static HRESULT set192(const char *what, int url, const char *pid)
{
    char k[300]; HKEY h; DWORD d; LONG e;
    if (lstrlenA(what) > 100) return E_INVALIDARG;
    wsprintfA(k, "%s\\%s\\UserChoice", url ? URLS192 : EXTS192, what);
    e = RegCreateKeyExA(HKEY_CURRENT_USER, k, 0, NULL, 0, KEY_WRITE, NULL, &h, &d);
    if (e == ERROR_SUCCESS) { e = RegSetValueExA(h, "Progid", 0, REG_SZ, (const BYTE *)pid, (DWORD)lstrlenA(pid) + 1); RegCloseKey(h); }
    rexsh_trace("default program", what, (DWORD)e, 0);
    return e ? (HRESULT)(0x80070000L | (e & 0xFFFF)) : S_OK;
}
/* is pid what opens it?  Its own class, or a class with the same command */
static int is192(const char *what, int type, int level, const char *pid)
{
    char cur[300], a[1024], b[1024];
    if (!current192(what, type, level, cur, sizeof cur)) return 0;
    if (!lstrcmpiA(cur, pid)) return 1;
    return (type == T_EXT || type == T_URL) && command192(cur, a, sizeof a) && command192(pid, b, sizeof b) && !lstrcmpiA(a, b);
}
HRESULT rexsh_assoc_current(LPCWSTR q, int type, int level, LPWSTR *out)
{
    char what[256], pid[300]; int n;
    if (!out) return E_POINTER;
    *out = NULL; wa192(q, what, sizeof what);
    if (!what[0] || type < T_EXT || type > T_MIME || (type == T_EXT && what[0] != '.')) return E_INVALIDARG;
    if (!current192(what, type, level, pid, sizeof pid)) return NOASSOC192;
    n = lstrlenA(pid) + 1; *out = (LPWSTR)rex_CoTaskMemAlloc(n * sizeof(WCHAR));
    if (!*out) return E_OUTOFMEMORY;
    MultiByteToWideChar(CP_ACP, 0, pid, -1, *out, n);
    return S_OK;
}
HRESULT rexsh_assoc_is(LPCWSTR q, int type, int level, LPCWSTR app, BOOL *is)
{
    char what[256], a[256], pid[300], k[400]; HKEY h; int ok = 0;
    if (!is) return E_POINTER;
    *is = FALSE; wa192(q, what, sizeof what); wa192(app, a, sizeof a);
    if (!what[0] || !a[0]) return E_INVALIDARG;
    if (type == T_CLIENT) {                                 /* ...\StartMenuInternet\NAME\Capabilities */
        char *p, *e; if (!caps192(a, k, 340) || !current192(what, type, level, pid, sizeof pid)) return S_OK;
        e = strrchr(k, '\\'); if (e) *e = 0;
        p = strrchr(k, '\\');
        *is = p && !lstrcmpiA(p + 1, pid);
        return S_OK;
    }
    h = capkey192(a, type == T_URL);
    if (h) { ok = val192(h, what, pid, sizeof pid); RegCloseKey(h); }
    if (!ok) return NOASSOC192;                             /* the program has not registered itself for this */
    *is = is192(what, type, level, pid);
    return S_OK;
}
/* every association of a program: asked (is) or set */
static HRESULT all192(LPCWSTR app, int level, BOOL *is, const char *one, int onetype)
{
    char a[256], name[256], pid[300]; int url, i, n = 0, bad = 0; HRESULT hr = S_OK, r; HKEY h; DWORD cn, cd, t;
    wa192(app, a, sizeof a);
    if (!a[0]) return E_INVALIDARG;
    for (url = 0; url < 2; url++) {
        if (one && url != (onetype == T_URL)) continue;
        h = capkey192(a, url);
        if (!h) continue;
        for (i = 0; ; i++) {
            LONG e; cn = sizeof name; cd = sizeof pid - 1;
            e = RegEnumValueA(h, (DWORD)i, name, &cn, NULL, &t, (BYTE *)pid, &cd);
            if (e == ERROR_NO_MORE_ITEMS || (e != ERROR_SUCCESS && e != ERROR_MORE_DATA)) break;
            if (e == ERROR_MORE_DATA || t != REG_SZ || !name[0]) continue;
            pid[cd] = 0;
            if (one && lstrcmpiA(one, name)) continue;
            n++;
            if (is) { if (!is192(name, url ? T_URL : T_EXT, level, pid)) bad++; }
            else { r = set192(name, url, pid); if (r < 0) hr = r; }
        }
        RegCloseKey(h);
    }
    if (is) *is = n > 0 && !bad;
    return n ? hr : NOASSOC192;
}
HRESULT rexsh_assoc_isall(LPCWSTR app, int level, BOOL *is) { HRESULT hr; if (!is) return E_POINTER; *is = FALSE; hr = all192(app, level, is, NULL, 0); return hr == NOASSOC192 ? S_OK : hr; }
HRESULT rexsh_assoc_set(LPCWSTR app, LPCWSTR q, int type)       /* q NULL: all of them */
{
    char what[256];
    if (!q) return all192(app, 1, NULL, NULL, 0);
    wa192(q, what, sizeof what);
    if (!what[0]) return E_INVALIDARG;
    if (type != T_EXT && type != T_URL) return E_NOTIMPL;       /* a start menu client or a MIME type: there is no such place here */
    return all192(app, 1, NULL, what, type);
}
HRESULT rexsh_assoc_clear(void)
{
    static const char *const root[2] = { URLS192, EXTS192 }; int i, j; HKEY h; char n[256]; DWORD cn; FILETIME ft;
    for (i = 0; i < 2; i++) {
        if (RegOpenKeyExA(HKEY_CURRENT_USER, root[i], 0, KEY_READ, &h) != ERROR_SUCCESS) continue;
        for (j = 0; cn = sizeof n - 12, RegEnumKeyExA(h, (DWORD)j, n, &cn, NULL, NULL, NULL, &ft) == ERROR_SUCCESS; j++) { lstrcatA(n, "\\UserChoice"); RegDeleteKeyA(h, n); }
        RegCloseKey(h);
    }
    return S_OK;
}
