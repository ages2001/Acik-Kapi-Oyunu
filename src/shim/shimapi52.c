/*
 * shimapi52.c - RetroExtender shim: file associations (AssocQueryString,
 *               AssocQueryKey) for systems whose SHLWAPI has none
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * SHLWAPI's association functions came with Internet Explorer 5 (Windows
 * 2000, and 98 / NT 4.0 with IE 5).  Programs ask them which program opens
 * a file type, what a type is called, its icon, its MIME type or a
 * protocol's command (Electron's and Chromium's "open with", the "default
 * browser" checks of browsers, download managers, editors).  REXSHIM's
 * answer was always ERROR_NO_ASSOCIATION; now it reads the registry the
 * way SHLWAPI does:
 *
 *   the key of ".ext" (its ProgID when that is registered, else the
 *   extension's own key), of a ProgID or protocol name ("http"), or with
 *   ASSOCF_OPEN_BYEXENAME of Applications\name.exe; the verb is pszExtra,
 *   else the default of the key's shell subkey, else "open", else the
 *   first verb there;
 *
 *   ASSOCSTR_COMMAND, EXECUTABLE (searched along the path when the command
 *   has no folder), FRIENDLYDOCNAME, FRIENDLYAPPNAME (the program's
 *   FileDescription, else its name), NOOPEN, DDECOMMAND, DDEIFEXEC,
 *   DDEAPPLICATION, DDETOPIC, INFOTIP, QUICKTIP, CONTENTTYPE, DEFAULTICON,
 *   PROGID; the buffer protocol of the real functions (S_FALSE and the
 *   length for a NULL buffer, E_POINTER when it is too small and
 *   ASSOCF_NOTRUNCATE is set);
 *   AssocQueryKey: ASSOCKEY_SHELLEXECCLASS, APP, CLASS.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#include "rexclass.h"

#define REXAPI
int rexsh_user_choice(const char *what, char *pid, DWORD cap);                /* shimapi192.c */

static FARPROC host52(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll), self = GetModuleHandleA("REXSHIM.DLL");
    FARPROC f; MEMORY_BASIC_INFORMATION mi; DWORD e = GetLastError();
    if (!m) m = rexsh_host_lib(dll);
    f = m ? GetProcAddress(m, fn) : NULL;
    SetLastError(e);
    if (f && self && VirtualQuery((LPCVOID)f, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) return NULL;
    return f;
}

#define NOASSOC52  ((HRESULT)0x80070483L)              /* HRESULT_FROM_WIN32(ERROR_NO_ASSOCIATION) */
#define AF_BYEXE   0x2
#define AF_NOTRUNC 0x20
#define AS_COMMAND 1
#define AS_EXE     2
#define AS_DOCNAME 3
#define AS_APPNAME 4
#define AS_NOOPEN  5
#define AS_DDECMD  7
#define AS_DDEIF   8
#define AS_DDEAPP  9
#define AS_DDETOP  10
#define AS_INFOTIP 11
#define AS_QUICK   12
#define AS_CTYPE   14
#define AS_ICON    15
#define AS_PROGID  20

static void cpy52(char *d, const char *s, int cap)
{
    int k = 0;
    if (cap <= 0) return;
    for (; s[k] && k < cap - 1; k++) d[k] = s[k];
    d[k] = 0;
}
/* the default (or named) string value of root\sub, expanded */
static int regstr52(HKEY root, const char *sub, const char *val, char *out, DWORD cap)
{
    HKEY k; DWORD t = 0, n = cap; LONG r; char raw[1024];
    out[0] = 0;
    if ((root == HKEY_CLASSES_ROOT ? rexl_class_key(sub, KEY_READ, &k) : RegOpenKeyExA(root, sub, 0, KEY_READ, &k)) != ERROR_SUCCESS) return 0;
    n = sizeof raw;
    r = RegQueryValueExA(k, val, NULL, &t, (LPBYTE)raw, &n);
    RegCloseKey(k);
    if (r != ERROR_SUCCESS || (t != REG_SZ && t != REG_EXPAND_SZ)) return 0;
    raw[sizeof raw - 1] = 0;
    if (t == REG_EXPAND_SZ) { DWORD m = ExpandEnvironmentStringsA(raw, out, cap); if (!m || m > cap) return 0; }
    else { if (strlen(raw) >= cap) return 0; strcpy(out, raw); }
    return 1;
}
static int haskey52(const char *sub)
{
    HKEY k;
    if (rexl_class_key(sub, KEY_READ, &k) != ERROR_SUCCESS) return 0;
    RegCloseKey(k);
    return 1;
}

/* the class key for an association string, and the ProgID / extension */
static int classkey52(const char *assoc, DWORD fl, char *key, char *ext)
{
    char pid[260];
    ext[0] = 0;
    if (!assoc || !assoc[0]) return 0;
    if (fl & AF_BYEXE) {
        const char *b = assoc + strlen(assoc);
        while (b > assoc && b[-1] != '\\' && b[-1] != '/') b--;
        wsprintfA(key, "Applications\\%s", b);
        return haskey52(key);
    }
    if (assoc[0] == '.') {
        if (strlen(assoc) >= 250) return 0;
        strcpy(ext, assoc);
        if (rexsh_user_choice(assoc, pid, sizeof pid) && haskey52(pid)) { strcpy(key, pid); return 1; }      /* the user's default program (shimapi192.c) */
        if (regstr52(HKEY_CLASSES_ROOT, assoc, NULL, pid, sizeof pid) && pid[0] && haskey52(pid)) { strcpy(key, pid); return 1; }
        strcpy(key, assoc);
        return haskey52(key);
    }
    if (strlen(assoc) >= 250) return 0;
    if (strlen(assoc) < 40 && rexsh_user_choice(assoc, pid, sizeof pid) && haskey52(pid)) { strcpy(key, pid); return 1; }
    strcpy(key, assoc);
    return haskey52(key);
}
static void verb52(const char *key, const char *extra, char *verb)
{
    char sub[300]; HKEY k;
    if (extra && extra[0]) { cpy52(verb, extra, 80); return; }
    wsprintfA(sub, "%s\\shell", key);
    if (regstr52(HKEY_CLASSES_ROOT, sub, NULL, verb, 80) && verb[0]) return;
    wsprintfA(sub, "%s\\shell\\open", key);
    if (haskey52(sub)) { strcpy(verb, "open"); return; }
    verb[0] = 0;
    wsprintfA(sub, "%s\\shell", key);
    if (rexl_class_key(sub, KEY_READ, &k) == ERROR_SUCCESS) {
        if (RegEnumKeyA(k, 0, verb, 80) != ERROR_SUCCESS) verb[0] = 0;
        RegCloseKey(k);
    }
}
/* the program of a command line */
static int exe52(const char *cmd, char *out, DWORD cap)
{
    char p[MAX_PATH]; const char *s = cmd; int n = 0; char *f;
    while (*s == ' ') s++;
    if (*s == '"') { s++; while (*s && *s != '"' && n < MAX_PATH - 1) p[n++] = *s++; }
    else {
        /* up to the first space that follows ".exe" / ".com", else the first space */
        const char *e = s, *cut = NULL;
        for (; *e; e++)
            if ((e[0] == '.') && (!rexl_strnicmp(e, ".exe", 4) || !rexl_strnicmp(e, ".com", 4)) && (e[4] == ' ' || !e[4])) { cut = e + 4; break; }
        if (!cut) { cut = s; while (*cut && *cut != ' ') cut++; }
        while (s < cut && n < MAX_PATH - 1) p[n++] = *s++;
    }
    p[n] = 0;
    if (!p[0]) return 0;
    if (!strchr(p, '\\') && !strchr(p, '/')) {
        if (SearchPathA(NULL, p, ".exe", cap, out, &f)) return 1;
    }
    if (strlen(p) >= cap) return 0;
    strcpy(out, p);
    return 1;
}
static int appname52(const char *exe, char *out, DWORD cap)
{
    typedef DWORD (WINAPI *GS)(LPCSTR, LPDWORD);
    typedef BOOL (WINAPI *GI)(LPCSTR, DWORD, DWORD, LPVOID);
    typedef BOOL (WINAPI *QV)(LPCVOID, LPCSTR, LPVOID *, PUINT);
    GS gs = (GS)host52("VERSION.DLL", "GetFileVersionInfoSizeA");
    GI gi = (GI)host52("VERSION.DLL", "GetFileVersionInfoA");
    QV qv = (QV)host52("VERSION.DLL", "VerQueryValueA");
    DWORD h, n; BYTE *d; const char *b;
    if (gs && gi && qv && (n = gs(exe, &h)) != 0 && n < 1024 * 1024 && (d = (BYTE *)HeapAlloc(GetProcessHeap(), 0, n)) != NULL) {
        WORD *tr; UINT tl; char q[64], *v; UINT vl; int ok = 0;
        if (gi(exe, 0, n, d) && qv(d, "\\VarFileInfo\\Translation", (LPVOID *)&tr, &tl) && tl >= 4) {
            wsprintfA(q, "\\StringFileInfo\\%04x%04x\\FileDescription", tr[0], tr[1]);
            if (qv(d, q, (LPVOID *)&v, &vl) && vl && v[0] && strlen(v) < cap) { strcpy(out, v); ok = 1; }
        }
        HeapFree(GetProcessHeap(), 0, d);
        if (ok) return 1;
    }
    b = exe + strlen(exe);
    while (b > exe && b[-1] != '\\' && b[-1] != '/') b--;
    if (strlen(b) >= cap) return 0;
    strcpy(out, b);
    { char *dot = strrchr(out, '.'); if (dot) *dot = 0; }
    return out[0] != 0;
}

static HRESULT query52(DWORD fl, int str, const char *assoc, const char *extra, char *val, DWORD cap)
{
    char key[300], ext[260], verb[96], sub[420];
    if (!classkey52(assoc, fl, key, ext)) return NOASSOC52;
    val[0] = 0;
    switch (str) {
    case AS_PROGID:
        if (!strcmp(key, ext)) return NOASSOC52;       /* the extension has no ProgID */
        cpy52(val, key, cap); return S_OK;
    case AS_DOCNAME:
        if (regstr52(HKEY_CLASSES_ROOT, key, NULL, val, cap) && val[0]) return S_OK;
        return NOASSOC52;
    case AS_INFOTIP: return regstr52(HKEY_CLASSES_ROOT, key, "InfoTip", val, cap) ? S_OK : NOASSOC52;
    case AS_QUICK:   return regstr52(HKEY_CLASSES_ROOT, key, "QuickTip", val, cap) ? S_OK : NOASSOC52;
    case AS_NOOPEN:  return regstr52(HKEY_CLASSES_ROOT, key, "NoOpen", val, cap) ? S_OK : NOASSOC52;
    case AS_CTYPE:
        if (ext[0] && regstr52(HKEY_CLASSES_ROOT, ext, "Content Type", val, cap)) return S_OK;
        return regstr52(HKEY_CLASSES_ROOT, key, "Content Type", val, cap) ? S_OK : NOASSOC52;
    case AS_ICON:
        wsprintfA(sub, "%s\\DefaultIcon", key);
        if (regstr52(HKEY_CLASSES_ROOT, sub, NULL, val, cap) && val[0]) return S_OK;
        if (ext[0] && strcmp(key, ext)) { wsprintfA(sub, "%s\\DefaultIcon", ext); if (regstr52(HKEY_CLASSES_ROOT, sub, NULL, val, cap) && val[0]) return S_OK; }
        return NOASSOC52;
    }
    verb52(key, extra, verb);
    if (!verb[0]) return NOASSOC52;
    switch (str) {
    case AS_COMMAND: case AS_EXE: case AS_APPNAME: {
        char cmd[1024];
        wsprintfA(sub, "%s\\shell\\%s\\command", key, verb);
        if (!regstr52(HKEY_CLASSES_ROOT, sub, NULL, cmd, sizeof cmd) || !cmd[0]) return NOASSOC52;
        if (str == AS_COMMAND) { cpy52(val, cmd, cap); return strlen(cmd) < cap ? S_OK : E_POINTER; }
        if (!exe52(cmd, val, cap)) return NOASSOC52;
        if (str == AS_APPNAME) { char e[MAX_PATH]; cpy52(e, val, MAX_PATH); return appname52(e, val, cap) ? S_OK : NOASSOC52; }
        return S_OK; }
    case AS_DDECMD: wsprintfA(sub, "%s\\shell\\%s\\ddeexec", key, verb); break;
    case AS_DDEIF:  wsprintfA(sub, "%s\\shell\\%s\\ddeexec\\ifexec", key, verb); break;
    case AS_DDEAPP: wsprintfA(sub, "%s\\shell\\%s\\ddeexec\\application", key, verb); break;
    case AS_DDETOP: wsprintfA(sub, "%s\\shell\\%s\\ddeexec\\topic", key, verb); break;
    default: return E_INVALIDARG;
    }
    if (regstr52(HKEY_CLASSES_ROOT, sub, NULL, val, cap) && val[0]) return S_OK;
    if (str == AS_DDETOP) { wsprintfA(sub, "%s\\shell\\%s\\ddeexec", key, verb); if (haskey52(sub)) { cpy52(val, "System", cap); return S_OK; } }
    return NOASSOC52;
}
/* the buffer protocol of AssocQueryString */
static HRESULT give52(DWORD fl, const char *v, HRESULT hr, LPWSTR outw, LPSTR outa, DWORD *cch)
{
    DWORD need;
    if (hr != S_OK) return hr;
    if (!cch) return E_INVALIDARG;
    need = outw ? (DWORD)MultiByteToWideChar(CP_ACP, 0, v, -1, NULL, 0) : (DWORD)strlen(v) + 1;
    if (!outw && !outa) {
        need = (DWORD)MultiByteToWideChar(CP_ACP, 0, v, -1, NULL, 0);
        if (need < strlen(v) + 1) need = (DWORD)strlen(v) + 1;
        *cch = need; return S_FALSE;
    }
    if (*cch < need) {
        if (fl & AF_NOTRUNC) { *cch = need; return E_POINTER; }
        if (*cch == 0) return E_POINTER;
    }
    if (outw) { if (!MultiByteToWideChar(CP_ACP, 0, v, -1, outw, (int)*cch)) outw[*cch - 1] = 0; }
    else cpy52(outa, v, (int)*cch);
    *cch = need < *cch ? need : *cch;
    return S_OK;
}

REXAPI HRESULT WINAPI rex_AssocQueryStringW(DWORD fl, int str, LPCWSTR assoc, LPCWSTR extra, LPWSTR out, DWORD *cch)
{
    typedef HRESULT (WINAPI *P)(DWORD, int, LPCWSTR, LPCWSTR, LPWSTR, DWORD *);
    P h = (P)host52("SHLWAPI.DLL", "AssocQueryStringW");
    char a[300], x[96], *v; HRESULT hr;
    if (h) return h(fl, str, assoc, extra, out, cch);
    if (!assoc) return E_INVALIDARG;
    if (!WideCharToMultiByte(CP_ACP, 0, assoc, -1, a, sizeof a, NULL, NULL)) return E_INVALIDARG;
    x[0] = 0;
    if (extra) WideCharToMultiByte(CP_ACP, 0, extra, -1, x, sizeof x, NULL, NULL);
    v = (char *)HeapAlloc(GetProcessHeap(), 0, 2048);
    if (!v) return E_OUTOFMEMORY;
    hr = give52(fl, v, query52(fl, str, a, x, v, 2048), out, NULL, cch);
    HeapFree(GetProcessHeap(), 0, v);
    return hr;
}
REXAPI HRESULT WINAPI rex_AssocQueryStringA(DWORD fl, int str, LPCSTR assoc, LPCSTR extra, LPSTR out, DWORD *cch)
{
    typedef HRESULT (WINAPI *P)(DWORD, int, LPCSTR, LPCSTR, LPSTR, DWORD *);
    P h = (P)host52("SHLWAPI.DLL", "AssocQueryStringA");
    char *v; HRESULT hr;
    if (h) return h(fl, str, assoc, extra, out, cch);
    if (!assoc) return E_INVALIDARG;
    v = (char *)HeapAlloc(GetProcessHeap(), 0, 2048);
    if (!v) return E_OUTOFMEMORY;
    hr = give52(fl, v, query52(fl, str, assoc, extra, v, 2048), NULL, out, cch);
    HeapFree(GetProcessHeap(), 0, v);
    return hr;
}

static HRESULT key52(DWORD fl, int which, const char *assoc, const char *extra, HKEY *out)
{
    char key[300], ext[260], verb[96], sub[420]; const char *open;
    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!classkey52(assoc, fl, key, ext)) return NOASSOC52;
    switch (which) {
    case 1:                                            /* ASSOCKEY_SHELLEXECCLASS */
    case 3: open = key; break;                         /* ASSOCKEY_CLASS */
    case 2: {                                          /* ASSOCKEY_APP: Applications\<exe> */
        char cmd[1024], exe[MAX_PATH]; const char *b;
        verb52(key, extra, verb);
        wsprintfA(sub, "%s\\shell\\%s\\command", key, verb);
        if (!verb[0] || !regstr52(HKEY_CLASSES_ROOT, sub, NULL, cmd, sizeof cmd) || !exe52(cmd, exe, MAX_PATH)) return NOASSOC52;
        b = exe + strlen(exe);
        while (b > exe && b[-1] != '\\') b--;
        wsprintfA(sub, "Applications\\%s", b);
        open = sub; break; }
    default: return E_INVALIDARG;
    }
    return rexl_class_key(open, KEY_READ, out) == ERROR_SUCCESS ? S_OK : NOASSOC52;
}
REXAPI HRESULT WINAPI rex_AssocQueryKeyW(DWORD fl, int which, LPCWSTR assoc, LPCWSTR extra, HKEY *out)
{
    typedef HRESULT (WINAPI *P)(DWORD, int, LPCWSTR, LPCWSTR, HKEY *);
    P h = (P)host52("SHLWAPI.DLL", "AssocQueryKeyW");
    char a[300], x[96];
    if (h) return h(fl, which, assoc, extra, out);
    if (!assoc || !WideCharToMultiByte(CP_ACP, 0, assoc, -1, a, sizeof a, NULL, NULL)) return E_INVALIDARG;
    x[0] = 0;
    if (extra) WideCharToMultiByte(CP_ACP, 0, extra, -1, x, sizeof x, NULL, NULL);
    return key52(fl, which, a, x, out);
}
REXAPI HRESULT WINAPI rex_AssocQueryKeyA(DWORD fl, int which, LPCSTR assoc, LPCSTR extra, HKEY *out)
{
    typedef HRESULT (WINAPI *P)(DWORD, int, LPCSTR, LPCSTR, HKEY *);
    P h = (P)host52("SHLWAPI.DLL", "AssocQueryKeyA");
    if (h) return h(fl, which, assoc, extra, out);
    if (!assoc) return E_INVALIDARG;
    return key52(fl, which, assoc, extra, out);
}
