/*
 * shimapi211.c - RetroExtender shim, batch 211: registry, security and package
 * functions programs of the corpus are bound to
 * by ages2001
 *
 *   advapi32  RegLoadMUIStringA/W RegCopyTreeA/W RegRenameKey RegConnectRegistryExA/W
 *             RegOpenCurrentUser RegOpenUserClassesRoot RegDisable / Enable /
 *             QueryReflectionKey
 *             InitiateShutdownA/W InitiateSystemShutdownExA/W
 *             IsWellKnownSid EqualDomainSid AddMandatoryAce
 *             BuildSecurityDescriptorA/W GetEffectiveRightsFromAclA/W
 *             GetAuditedPermissionsFromAclA/W
 *             EventActivityIdControl EventWriteEx EventWriteString
 *             QueryServiceConfig2A/W EnumServicesStatusExA/W LogonUserExA/W
 *   kernel32  LoadPackagedLibrary GetCurrentPackageInfo GetCurrentPackagePath
 *             GetPackagePathByFullName GetStagedPackagePathByFullName
 *             GetPackagesByPackageFamily FindPackagesByPackageFamily
 *             OpenPackageInfoByFullName ClosePackageInfo GetPackageInfo
 *             GetPackagePath GetPackageId GetApplicationUserModelId
 *             PackageFamilyNameFromFullName PackageIdFromFullName
 *             GetSystemWindowsDirectoryA GetConsoleProcessList
 *             SetSearchPathMode SearchPathA/W
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
#define A211(P, n) P f = (P)rexl_proc("ADVAPI32.DLL", n)
#define K211(P, n) P f = (P)rexl_proc("KERNEL32.DLL", n)

static int nine211(void) { return (GetVersion() & 0x80000000UL) != 0; }
static BOOL no211(DWORD e) { SetLastError(e); return FALSE; }
static void *mem211(size_t n) { return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n); }
static void free211(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
static WCHAR *wide211(LPCSTR a)                                                      /* NULL stays NULL */
{ int n; WCHAR *w; if (!a) return NULL; n = MultiByteToWideChar(CP_ACP, 0, a, -1, NULL, 0); w = (WCHAR *)mem211((size_t)(n + 1) * 2); if (w) MultiByteToWideChar(CP_ACP, 0, a, -1, w, n); return w; }
/* a wide registry function: Windows 9x's are REXUNI's */
static FARPROC reg211(const char *n)
{
    HMODULE m = NULL;
    if (nine211()) { m = GetModuleHandleA("REXUNI.DLL"); if (!m) m = LoadLibraryA("REXUNI.DLL"); }
    if (!m) m = GetModuleHandleA("ADVAPI32.DLL");
    return m ? GetProcAddress(m, n) : NULL;
}
typedef LONG (WINAPI *PRQV)(HKEY, LPCWSTR, LPDWORD, LPDWORD, LPBYTE, LPDWORD); typedef LONG (WINAPI *PRSV)(HKEY, LPCWSTR, DWORD, DWORD, const BYTE *, DWORD);
typedef LONG (WINAPI *PREV)(HKEY, DWORD, LPWSTR, LPDWORD, LPDWORD, LPDWORD, LPBYTE, LPDWORD); typedef LONG (WINAPI *PREK)(HKEY, DWORD, LPWSTR, LPDWORD, LPDWORD, LPWSTR, LPDWORD, PFILETIME);
typedef LONG (WINAPI *PROK)(HKEY, LPCWSTR, DWORD, REGSAM, PHKEY); typedef LONG (WINAPI *PRCK)(HKEY, LPCWSTR, DWORD, LPWSTR, DWORD, REGSAM, LPSECURITY_ATTRIBUTES, PHKEY, LPDWORD);

/* ======================================================================== */
/*  Registry                                                                */
/* ======================================================================== */
/* a text in the resources of a DLL: "@%SystemRoot%\system32\x.dll,-101" */
REXAPI LONG WINAPI rex_RegLoadMUIStringW(HKEY k, LPCWSTR name, LPWSTR out, DWORD cb, LPDWORD need, DWORD fl, LPCWSTR dir)
{
    typedef LONG (WINAPI *P)(HKEY, LPCWSTR, LPWSTR, DWORD, LPDWORD, DWORD, LPCWSTR); A211(P, "RegLoadMUIStringW");
    PRQV qv = (PRQV)reg211("RegQueryValueExW"); WCHAR *v = NULL, *x = NULL, *c, *p, path[MAX_PATH * 2]; DWORD n = 0, ty; LONG r; int i, id = 0; HMODULE m; BYTE *res; HRSRC h; const WCHAR *s;
    char a[MAX_PATH * 2], b[MAX_PATH * 2];
    if (f) return f(k, name, out, cb, need, fl, dir);
    if (!k || (!out && cb) || (cb & 1) || ((fl & 1) && need) || (fl & ~1UL)) return ERROR_INVALID_PARAMETER;     /* REG_MUI_STRING_TRUNCATE 1 */
    if (!qv) return ERROR_CALL_NOT_IMPLEMENTED;
    r = qv(k, name, NULL, &ty, NULL, &n); if (r) return r;
    if ((ty != REG_SZ && ty != REG_EXPAND_SZ) || !n) return ERROR_FILE_NOT_FOUND;
    v = (WCHAR *)mem211(n + 4); if (!v) return ERROR_NOT_ENOUGH_MEMORY;
    r = qv(k, name, NULL, &ty, (LPBYTE)v, &n);
    if (r) { free211(v); return r; }
    if (v[0] != '@') { free211(v); return ERROR_INVALID_DATA; }
    WideCharToMultiByte(CP_ACP, 0, v + 1, -1, a, sizeof a, NULL, NULL); a[sizeof a - 1] = 0; free211(v);
    n = ExpandEnvironmentStringsA(a, b, sizeof b); if (!n || n > sizeof b) return ERROR_INVALID_DATA;
    x = wide211(b); if (!x) return ERROR_NOT_ENOUGH_MEMORY;
    for (c = NULL, p = x; *p; p++) if (*p == ',') c = p;
    if (!c || c[1] != '-') { free211(x); return ERROR_INVALID_DATA; }
    for (p = c + 2; *p >= '0' && *p <= '9'; p++) id = id * 10 + (*p - '0');
    *c = 0;
    i = 0; if (dir && *dir) { while (dir[i] && i < MAX_PATH) { path[i] = dir[i]; i++; } if (path[i - 1] != '\\') path[i++] = '\\'; }
    if (i + lstrlenW(x) >= MAX_PATH * 2) { free211(x); return ERROR_INVALID_DATA; }
    lstrcpyW(path + i, x); free211(x);
    WideCharToMultiByte(CP_ACP, 0, path, -1, a, sizeof a, NULL, NULL);
    m = LoadLibraryExA(a, NULL, LOAD_LIBRARY_AS_DATAFILE); if (!m) return ERROR_FILE_NOT_FOUND;
    h = FindResourceA(m, MAKEINTRESOURCEA((id >> 4) + 1), (LPCSTR)6 /* RT_STRING */); res = h ? (BYTE *)LockResource(LoadResource(m, h)) : NULL;
    if (!res) { FreeLibrary(m); return ERROR_NOT_FOUND; }
    for (s = (const WCHAR *)res, i = id & 15; i; i--) s += *s + 1;                    /* sixteen texts, each with its length */
    n = *s++;
    if (!n) { FreeLibrary(m); return ERROR_NOT_FOUND; }
    r = 0;
    if ((n + 1) * 2 <= cb) { memcpy(out, s, n * 2); out[n] = 0; }
    else if ((fl & 1) && cb >= 2) { memcpy(out, s, cb - 2); out[cb / 2 - 1] = 0; }
    else if (out || (fl & 1)) r = ERROR_MORE_DATA;
    if (need) *need = (n + 1) * 2;
    FreeLibrary(m);
    return r;
}
REXAPI LONG WINAPI rex_RegLoadMUIStringA(HKEY k, LPCSTR name, LPSTR out, DWORD cb, LPDWORD need, DWORD fl, LPCSTR dir)
{   /* (Windows has it in name only) */
    (void)k; (void)name; (void)out; (void)cb; (void)need; (void)fl; (void)dir;
    return ERROR_CALL_NOT_IMPLEMENTED;
}
static LONG copy211(HKEY s, HKEY d, int depth)
{
    PREV ev = (PREV)reg211("RegEnumValueW"); PREK ek = (PREK)reg211("RegEnumKeyExW"); PRSV sv = (PRSV)reg211("RegSetValueExW"); PROK ok = (PROK)reg211("RegOpenKeyExW"); PRCK ck = (PRCK)reg211("RegCreateKeyExW");
    WCHAR *n; BYTE *b; DWORD cap = 0x1000, i, cn, cb, ty; LONG r = 0; FILETIME ft; HKEY a, c;
    if (!ev || !ek || !sv || !ok || !ck) return ERROR_CALL_NOT_IMPLEMENTED;
    if (depth > 512) return ERROR_STACK_OVERFLOW;
    n = (WCHAR *)mem211(0x8000); b = (BYTE *)mem211(cap); if (!n || !b) { free211(n); free211(b); return ERROR_NOT_ENOUGH_MEMORY; }
    for (i = 0; ; ) {
        cn = 0x3FFF; cb = cap; r = ev(s, i, n, &cn, NULL, &ty, b, &cb);
        if (r == ERROR_MORE_DATA && cap < 0x4000000) { free211(b); cap = cb > cap ? cb : cap * 2; b = (BYTE *)mem211(cap); if (!b) { free211(n); return ERROR_NOT_ENOUGH_MEMORY; } continue; }
        if (r) break;
        r = sv(d, n, 0, ty, b, cb); if (r) break;
        i++;
    }
    if (r == ERROR_NO_MORE_ITEMS) r = 0;
    for (i = 0; !r; i++) {
        cn = 0x3FFF; r = ek(s, i, n, &cn, NULL, NULL, NULL, &ft); if (r) { if (r == ERROR_NO_MORE_ITEMS) r = 0; break; }
        r = ok(s, n, 0, KEY_READ, &a); if (r) break;
        r = ck(d, n, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &c, NULL);
        if (!r) { r = copy211(a, c, depth + 1); RegCloseKey(c); }
        RegCloseKey(a);
    }
    free211(n); free211(b);
    return r;
}
REXAPI LONG WINAPI rex_RegCopyTreeW(HKEY s, LPCWSTR sub, HKEY d)
{
    typedef LONG (WINAPI *P)(HKEY, LPCWSTR, HKEY); A211(P, "RegCopyTreeW"); PROK ok; HKEY k; LONG r;
    if (f) return f(s, sub, d);
    if (!sub || !*sub) return copy211(s, d, 0);
    ok = (PROK)reg211("RegOpenKeyExW"); if (!ok) return ERROR_CALL_NOT_IMPLEMENTED;
    r = ok(s, sub, 0, KEY_READ, &k); if (r) return r;
    r = copy211(k, d, 0); RegCloseKey(k);
    return r;
}
REXAPI LONG WINAPI rex_RegCopyTreeA(HKEY s, LPCSTR sub, HKEY d)
{ WCHAR *w = wide211(sub); LONG r = sub && !w ? ERROR_NOT_ENOUGH_MEMORY : rex_RegCopyTreeW(s, w, d); free211(w); return r; }
LONG WINAPI rex_RegDeleteTreeW(HKEY k, LPCWSTR sub);
REXAPI LONG WINAPI rex_RegRenameKey(HKEY k, LPCWSTR sub, LPCWSTR name)
{   /* the kernel can since XP; before that: a copy beside it, and the old one goes */
    typedef LONG (WINAPI *P)(HKEY, LPCWSTR, LPCWSTR); typedef struct { USHORT n, max; const WCHAR *s; } US; typedef LONG (WINAPI *PN)(HANDLE, US *); A211(P, "RegRenameKey"); PN nt;
    PROK ok = (PROK)reg211("RegOpenKeyExW"); PRCK ck = (PRCK)reg211("RegCreateKeyExW"); WCHAR to[512]; int i, cut = 0; HKEY a, b; LONG r; DWORD disp = 0; US u;
    if (f) return f(k, sub, name);
    if (!k || !name || !*name || !ok || !ck) return ERROR_INVALID_PARAMETER;
    for (i = 0; name[i]; i++) if (name[i] == '\\' || i > 254) return ERROR_INVALID_PARAMETER;
    nt = nine211() ? NULL : (PN)rexl_proc("NTDLL.DLL", "NtRenameKey");
    if (nt) {
        typedef ULONG (WINAPI *PE)(LONG); PE e = (PE)rexl_proc("NTDLL.DLL", "RtlNtStatusToDosError");
        r = sub && *sub ? ok(k, sub, 0, KEY_WRITE, &a) : (a = k, 0); if (r) return r;
        u.s = name; u.n = (USHORT)(lstrlenW(name) * 2); u.max = (USHORT)(u.n + 2);
        r = nt(a, &u); if (a != k) RegCloseKey(a);
        return r < 0 ? (LONG)(e ? e(r) : ERROR_ACCESS_DENIED) : 0;
    }
    if (!sub || !*sub) return ERROR_NOT_SUPPORTED;                                   /* (which key a handle is of nobody tells before XP) */
    for (i = 0; sub[i] && i < 250; i++) { to[i] = sub[i]; if (sub[i] == '\\') cut = i + 1; }
    if (sub[i]) return ERROR_INVALID_PARAMETER;
    lstrcpyW(to + cut, name);
    r = ok(k, sub, 0, KEY_READ, &a); if (r) return r;
    r = ck(k, to, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &b, &disp);
    if (!r && disp != REG_CREATED_NEW_KEY) { RegCloseKey(b); r = ERROR_ACCESS_DENIED; }    /* there is one of that name (what Windows answers) */
    else if (!r) { r = copy211(a, b, 0); RegCloseKey(b); }
    RegCloseKey(a);
    if (disp == REG_CREATED_NEW_KEY) rex_RegDeleteTreeW(k, r ? to : sub);
    return r;
}
REXAPI LONG WINAPI rex_RegConnectRegistryExW(LPCWSTR m, HKEY k, ULONG fl, PHKEY out)
{ typedef LONG (WINAPI *P)(LPCWSTR, HKEY, ULONG, PHKEY); typedef LONG (WINAPI *PO)(LPCWSTR, HKEY, PHKEY); A211(P, "RegConnectRegistryExW"); PO o = (PO)reg211("RegConnectRegistryW"); return f ? f(m, k, fl, out) : o ? o(m, k, out) : ERROR_CALL_NOT_IMPLEMENTED; }
REXAPI LONG WINAPI rex_RegConnectRegistryExA(LPCSTR m, HKEY k, ULONG fl, PHKEY out)
{ typedef LONG (WINAPI *P)(LPCSTR, HKEY, ULONG, PHKEY); A211(P, "RegConnectRegistryExA"); return f ? f(m, k, fl, out) : RegConnectRegistryA((LPSTR)m, k, out); }
REXAPI LONG WINAPI rex_RegOpenCurrentUser(REGSAM sam, PHKEY out)
{   /* a handle of one's own to the key of the user the thread works for */
    typedef LONG (WINAPI *P)(REGSAM, PHKEY); A211(P, "RegOpenCurrentUser");
    return f ? f(sam, out) : RegOpenKeyExA(HKEY_CURRENT_USER, NULL, 0, sam, out);
}
REXAPI LONG WINAPI rex_RegOpenUserClassesRoot(HANDLE tok, DWORD op, REGSAM sam, PHKEY out)
{   /* before Windows 2000 the classes are the same for everybody */
    typedef LONG (WINAPI *P)(HANDLE, DWORD, REGSAM, PHKEY); A211(P, "RegOpenUserClassesRoot");
    if (f) return f(tok, op, sam, out);
    if (op) return ERROR_INVALID_PARAMETER;
    return RegOpenKeyExA(HKEY_CLASSES_ROOT, NULL, 0, sam, out);
}
/* the two views of a 64-bit Windows: with one view there is nothing to reflect */
REXAPI LONG WINAPI rex_RegDisableReflectionKey(HKEY k) { typedef LONG (WINAPI *P)(HKEY); A211(P, "RegDisableReflectionKey"); (void)k; return f ? f(k) : ERROR_SUCCESS; }
REXAPI LONG WINAPI rex_RegEnableReflectionKey(HKEY k) { typedef LONG (WINAPI *P)(HKEY); A211(P, "RegEnableReflectionKey"); (void)k; return f ? f(k) : ERROR_CALL_NOT_IMPLEMENTED; }
REXAPI LONG WINAPI rex_RegQueryReflectionKey(HKEY k, BOOL *off)
{ typedef LONG (WINAPI *P)(HKEY, BOOL *); A211(P, "RegQueryReflectionKey"); if (f) return f(k, off); if (!off) return ERROR_INVALID_PARAMETER; *off = TRUE; return ERROR_SUCCESS; }

/* ======================================================================== */
/*  Shutting down                                                           */
/* ======================================================================== */
REXAPI BOOL WINAPI rex_InitiateSystemShutdownExA(LPSTR m, LPSTR msg, DWORD t, BOOL force, BOOL again, DWORD why)
{ typedef BOOL (WINAPI *P)(LPSTR, LPSTR, DWORD, BOOL, BOOL, DWORD); typedef BOOL (WINAPI *PO)(LPSTR, LPSTR, DWORD, BOOL, BOOL); A211(P, "InitiateSystemShutdownExA"); PO o = (PO)rexl_proc("ADVAPI32.DLL", "InitiateSystemShutdownA"); return f ? f(m, msg, t, force, again, why) : o ? o(m, msg, t, force, again) : no211(ERROR_CALL_NOT_IMPLEMENTED); }
REXAPI BOOL WINAPI rex_InitiateSystemShutdownExW(LPWSTR m, LPWSTR msg, DWORD t, BOOL force, BOOL again, DWORD why)
{ typedef BOOL (WINAPI *P)(LPWSTR, LPWSTR, DWORD, BOOL, BOOL, DWORD); typedef BOOL (WINAPI *PO)(LPWSTR, LPWSTR, DWORD, BOOL, BOOL); A211(P, "InitiateSystemShutdownExW"); PO o = nine211() ? NULL : (PO)rexl_proc("ADVAPI32.DLL", "InitiateSystemShutdownW"); return f ? f(m, msg, t, force, again, why) : o ? o(m, msg, t, force, again) : no211(ERROR_CALL_NOT_IMPLEMENTED); }
/* flags: others' programs and one's own by force 1, 2; again 4, off 8, the
 * warning time does not hold 0x20; updates and restarting programs: nothing */
REXAPI DWORD WINAPI rex_InitiateShutdownW(LPWSTR m, LPWSTR msg, DWORD t, DWORD fl, DWORD why)
{
    typedef DWORD (WINAPI *P)(LPWSTR, LPWSTR, DWORD, DWORD, DWORD); A211(P, "InitiateShutdownW");
    if (f) return f(m, msg, t, fl, why);
    if ((fl & 4) && (fl & (8 | 0x10))) return ERROR_INVALID_PARAMETER;
    return rex_InitiateSystemShutdownExW(m, msg, t, (fl & 3) != 0, (fl & 4) != 0, why) ? ERROR_SUCCESS : GetLastError();
}
REXAPI DWORD WINAPI rex_InitiateShutdownA(LPSTR m, LPSTR msg, DWORD t, DWORD fl, DWORD why)
{
    typedef DWORD (WINAPI *P)(LPSTR, LPSTR, DWORD, DWORD, DWORD); A211(P, "InitiateShutdownA");
    if (f) return f(m, msg, t, fl, why);
    if ((fl & 4) && (fl & (8 | 0x10))) return ERROR_INVALID_PARAMETER;
    return rex_InitiateSystemShutdownExA(m, msg, t, (fl & 3) != 0, (fl & 4) != 0, why) ? ERROR_SUCCESS : GetLastError();
}

/* ======================================================================== */
/*  Security                                                                */
/* ======================================================================== */
typedef struct { BYTE rev, n, auth[6]; DWORD sub[1]; } SID211;
typedef struct { BYTE type, flags; WORD size; DWORD mask; DWORD sid; } ACE211;
typedef struct { BYTE rev, z; WORD size, count, z2; } ACL211;
static BOOL sid211(PSID s) { return s && !IsBadReadPtr(s, 8) && ((SID211 *)s)->rev == 1 && ((SID211 *)s)->n <= 15; }
static int dom211(PSID s)                                                            /* "S-1-5-21-a-b-c", with a number of an account behind it or not */
{ const SID211 *p = (const SID211 *)s; return p->auth[5] == 5 && !p->auth[0] && !p->auth[1] && !p->auth[2] && !p->auth[3] && !p->auth[4] && (p->n == 4 || p->n == 5) && p->sub[0] == 21; }
BOOL WINAPI rex_CreateWellKnownSid(int type, PSID dom, PSID out, DWORD *cb);
REXAPI BOOL WINAPI rex_IsWellKnownSid(PSID s, int type)
{
    typedef BOOL (WINAPI *P)(PSID, int); A211(P, "IsWellKnownSid"); BYTE b[96], d[40]; DWORD n = sizeof b, e = GetLastError(); BOOL r;
    if (f) return f(s, type);
    if (!sid211(s)) return no211(ERROR_INVALID_SID);
    r = rex_CreateWellKnownSid(type, NULL, b, &n);
    if (!r && dom211(s) && ((SID211 *)s)->n == 5) {                                  /* an account every domain has: with the domain of this one */
        memcpy(d, s, 24); ((SID211 *)d)->n = 4; n = sizeof b; r = rex_CreateWellKnownSid(type, d, b, &n);
    }
    SetLastError(e);
    return r && EqualSid(s, b);
}
REXAPI BOOL WINAPI rex_EqualDomainSid(PSID a, PSID b, BOOL *same)
{
    typedef BOOL (WINAPI *P)(PSID, PSID, BOOL *); A211(P, "EqualDomainSid"); const SID211 *x = (const SID211 *)a, *y = (const SID211 *)b;
    if (f) return f(a, b, same);
    if (!sid211(a) || !sid211(b) || !same) return no211(ERROR_INVALID_SID);
    *same = FALSE;
    if (x->n && y->n && x->sub[0] == 32 && y->sub[0] == 32 && x->auth[5] == 5 && y->auth[5] == 5) { *same = TRUE; return TRUE; }     /* BUILTIN is one, too */
    if (!dom211(a) || !dom211(b)) return no211(ERROR_NON_DOMAIN_SID);
    *same = !memcmp(x->sub, y->sub, 16);
    return TRUE;
}
/* The label of an object (Windows Vista: "low", "medium" ...) is an entry of its
 * own kind (0x11) in the audit list.  A list may hold it; a system before
 * Vista passes over it. */
REXAPI BOOL WINAPI rex_AddMandatoryAce(PACL acl, DWORD rev, DWORD fl, DWORD pol, PSID label)
{
    typedef BOOL (WINAPI *P)(PACL, DWORD, DWORD, DWORD, PSID); A211(P, "AddMandatoryAce"); PVOID at = NULL; ACE211 *a; DWORD n; ACL211 *l = (ACL211 *)acl;
    if (f) return f(acl, rev, fl, pol, label);
    if (!sid211(label)) return no211(ERROR_INVALID_SID);
    if (((SID211 *)label)->auth[5] != 16 || (pol & ~7UL)) return no211(ERROR_INVALID_PARAMETER);
    if (rev < ACL_REVISION || rev > 4 || l->rev > 4) return no211(ERROR_REVISION_MISMATCH);
    if (!IsValidAcl(acl)) return no211(ERROR_INVALID_ACL);
    n = 8 + GetLengthSid(label);
    if (!FindFirstFreeAce(acl, &at) || !at || (BYTE *)at + n > (BYTE *)acl + l->size) return no211(ERROR_ALLOTTED_SPACE_EXCEEDED);
    a = (ACE211 *)at; a->type = 0x11; a->flags = (BYTE)fl; a->size = (WORD)n; a->mask = pol; memcpy(&a->sid, label, n - 8);
    l->count++; if (rev > l->rev) l->rev = (BYTE)rev;
    return TRUE;
}
/* TRUSTEE and EXPLICIT_ACCESS (accctrl.h, Windows NT 4.0) */
typedef struct T211 { struct T211 *multi; int op, form, type; PVOID name; } T211;
typedef struct { DWORD rights; int mode; DWORD inherit; T211 who; } X211;
DWORD WINAPI rex_SetEntriesInAclW(ULONG n, const X211 *e, PACL old, PACL *out);
DWORD WINAPI rex_SetEntriesInAclA(ULONG n, const X211 *e, PACL old, PACL *out);
static PSID who211(const T211 *t, int wide, DWORD *e)                                 /* the SID of a trustee, to be freed; NULL: *e */
{
    PSID s = NULL; DWORD n = 0, d = 0; SID_NAME_USE u; WCHAR *dw; char *da;
    *e = ERROR_INVALID_PARAMETER;
    if (!t || !t->name) return NULL;
    if (t->form == 0) {                                                              /* TRUSTEE_IS_SID */
        if (!sid211(t->name)) { *e = ERROR_INVALID_SID; return NULL; }
        n = GetLengthSid(t->name); s = (PSID)mem211(n); if (!s) { *e = ERROR_NOT_ENOUGH_MEMORY; return NULL; }
        memcpy(s, t->name, n);
        return s;
    }
    if (t->form != 1) return NULL;                                                   /* TRUSTEE_IS_NAME */
    if (wide ? !lstrcmpiW((WCHAR *)t->name, L"CURRENT_USER") : !lstrcmpiA((char *)t->name, "CURRENT_USER")) {
        HANDLE h; BYTE b[256];
        if (!OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &h) && !OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &h)) { *e = GetLastError(); return NULL; }
        if (!GetTokenInformation(h, TokenUser, b, sizeof b, &n)) { *e = GetLastError(); CloseHandle(h); return NULL; }
        CloseHandle(h); n = GetLengthSid(*(PSID *)b); s = (PSID)mem211(n); if (s) memcpy(s, *(PSID *)b, n); else *e = ERROR_NOT_ENOUGH_MEMORY;
        return s;
    }
    if (wide) LookupAccountNameW(NULL, (WCHAR *)t->name, NULL, &n, NULL, &d, &u); else LookupAccountNameA(NULL, (char *)t->name, NULL, &n, NULL, &d, &u);
    if (!n) { *e = GetLastError(); return NULL; }
    s = (PSID)mem211(n); dw = (WCHAR *)mem211((d + 1) * 2); da = (char *)dw; if (!s || !dw) { free211(s); free211(dw); *e = ERROR_NOT_ENOUGH_MEMORY; return NULL; }
    if (!(wide ? LookupAccountNameW(NULL, (WCHAR *)t->name, s, &n, dw, &d, &u) : LookupAccountNameA(NULL, (char *)t->name, s, &n, da, &d, &u))) { *e = GetLastError(); free211(s); s = NULL; }
    free211(dw);
    return s;
}
static DWORD build211(const T211 *own, const T211 *grp, ULONG na, const X211 *acc, ULONG nu, const X211 *aud, PSECURITY_DESCRIPTOR old, PULONG size, PSECURITY_DESCRIPTOR *out, int wide)
{
    SECURITY_DESCRIPTOR sd; PSID o = NULL, g = NULL, so = NULL, sg = NULL; PACL d = NULL, s = NULL, od = NULL, os = NULL; BOOL has = FALSE, def, hd = FALSE, hs = FALSE; DWORD e = 0, n = 0;
    if (!size || !out) return ERROR_INVALID_PARAMETER;
    *out = NULL;
    if (!InitializeSecurityDescriptor(&sd, SECURITY_DESCRIPTOR_REVISION)) return GetLastError();
    if (old) {
        if (!IsValidSecurityDescriptor(old)) return ERROR_INVALID_SECURITY_DESCR;
        GetSecurityDescriptorOwner(old, &so, &def); GetSecurityDescriptorGroup(old, &sg, &def);
        if (GetSecurityDescriptorDacl(old, &has, &od, &def)) hd = has; if (!has) od = NULL;
        has = FALSE; if (GetSecurityDescriptorSacl(old, &has, &os, &def)) hs = has; if (!has) os = NULL;
    }
    if (own) { o = who211(own, wide, &e); if (!o) goto end; so = o; }
    if (grp) { g = who211(grp, wide, &e); if (!g) goto end; sg = g; }
    e = 0;
    if (na) { e = wide ? rex_SetEntriesInAclW(na, acc, od, &d) : rex_SetEntriesInAclA(na, acc, od, &d); if (e) goto end; od = d; hd = TRUE; }
    if (nu) { e = wide ? rex_SetEntriesInAclW(nu, aud, os, &s) : rex_SetEntriesInAclA(nu, aud, os, &s); if (e) goto end; os = s; hs = TRUE; }
    if ((so && !SetSecurityDescriptorOwner(&sd, so, FALSE)) || (sg && !SetSecurityDescriptorGroup(&sd, sg, FALSE)) ||
        (hd && !SetSecurityDescriptorDacl(&sd, TRUE, od, FALSE)) || (hs && !SetSecurityDescriptorSacl(&sd, TRUE, os, FALSE))) { e = GetLastError(); goto end; }
    MakeSelfRelativeSD(&sd, NULL, &n);
    if (!n) { e = GetLastError(); goto end; }
    *out = (PSECURITY_DESCRIPTOR)LocalAlloc(LPTR, n); if (!*out) { e = ERROR_NOT_ENOUGH_MEMORY; goto end; }
    if (!MakeSelfRelativeSD(&sd, *out, &n)) { e = GetLastError(); LocalFree(*out); *out = NULL; goto end; }
    *size = n;
end:
    free211(o); free211(g); if (d) LocalFree(d); if (s) LocalFree(s);
    return e;
}
REXAPI DWORD WINAPI rex_BuildSecurityDescriptorW(const T211 *o, const T211 *g, ULONG na, const X211 *a, ULONG nu, const X211 *u, PSECURITY_DESCRIPTOR old, PULONG n, PSECURITY_DESCRIPTOR *out)
{ typedef DWORD (WINAPI *P)(const T211 *, const T211 *, ULONG, const X211 *, ULONG, const X211 *, PSECURITY_DESCRIPTOR, PULONG, PSECURITY_DESCRIPTOR *); A211(P, "BuildSecurityDescriptorW"); return f ? f(o, g, na, a, nu, u, old, n, out) : build211(o, g, na, a, nu, u, old, n, out, 1); }
REXAPI DWORD WINAPI rex_BuildSecurityDescriptorA(const T211 *o, const T211 *g, ULONG na, const X211 *a, ULONG nu, const X211 *u, PSECURITY_DESCRIPTOR old, PULONG n, PSECURITY_DESCRIPTOR *out)
{ typedef DWORD (WINAPI *P)(const T211 *, const T211 *, ULONG, const X211 *, ULONG, const X211 *, PSECURITY_DESCRIPTOR, PULONG, PSECURITY_DESCRIPTOR *); A211(P, "BuildSecurityDescriptorA"); return f ? f(o, g, na, a, nu, u, old, n, out) : build211(o, g, na, a, nu, u, old, n, out, 0); }
/* What may somebody do?  The entries for him and for everybody count, and - when
 * it is the user this program works for - for the groups in his token.  (Groups
 * of another account are asked of no domain controller here.) */
static int in211(PSID who, PSID ace, TOKEN_GROUPS *tg)
{
    static const BYTE every[12] = { 1, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0 }; DWORD i;
    if (EqualSid(who, ace) || (((SID211 *)ace)->n == 1 && !memcmp(ace, every, 12))) return 1;
    for (i = 0; tg && i < tg->GroupCount; i++) if (EqualSid(tg->Groups[i].Sid, ace)) return 1;
    return 0;
}
static DWORD rights211(PACL acl, const T211 *t, DWORD *allow, DWORD *ok, DWORD *bad, int wide)
{
    DWORD e, i, n = 0, deny = 0, got = 0; PSID s; HANDLE h = NULL; BYTE u[256]; TOKEN_GROUPS *tg = NULL; ACL211 *l = (ACL211 *)acl; ACE211 *a;
    if (!acl || !IsValidAcl(acl)) return ERROR_INVALID_ACL;
    s = who211(t, wide, &e); if (!s) return e;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &h)) {
        if (GetTokenInformation(h, TokenUser, u, sizeof u, &n) && EqualSid(*(PSID *)u, s)) {
            GetTokenInformation(h, TokenGroups, NULL, 0, &n); tg = (TOKEN_GROUPS *)mem211(n + 4);
            if (tg && !GetTokenInformation(h, TokenGroups, tg, n, &n)) { free211(tg); tg = NULL; }
        }
        CloseHandle(h);
    }
    if (ok) *ok = *bad = 0;
    for (i = 0, a = (ACE211 *)(l + 1); i < l->count; i++, a = (ACE211 *)((BYTE *)a + a->size)) {
        if (a->type > 2 || (a->flags & INHERIT_ONLY_ACE) || !in211(s, (PSID)&a->sid, tg)) continue;
        if (a->type == 0) got |= a->mask & ~deny;
        else if (a->type == 1) deny |= a->mask & ~got;
        else if (ok) { if (a->flags & SUCCESSFUL_ACCESS_ACE_FLAG) *ok |= a->mask; if (a->flags & FAILED_ACCESS_ACE_FLAG) *bad |= a->mask; }
    }
    if (allow) *allow = got;
    free211(tg); free211(s);
    return ERROR_SUCCESS;
}
REXAPI DWORD WINAPI rex_GetEffectiveRightsFromAclW(PACL acl, const T211 *t, DWORD *m)
{ typedef DWORD (WINAPI *P)(PACL, const T211 *, DWORD *); A211(P, "GetEffectiveRightsFromAclW"); return f ? f(acl, t, m) : !m ? ERROR_INVALID_PARAMETER : rights211(acl, t, m, NULL, NULL, 1); }
REXAPI DWORD WINAPI rex_GetEffectiveRightsFromAclA(PACL acl, const T211 *t, DWORD *m)
{ typedef DWORD (WINAPI *P)(PACL, const T211 *, DWORD *); A211(P, "GetEffectiveRightsFromAclA"); return f ? f(acl, t, m) : !m ? ERROR_INVALID_PARAMETER : rights211(acl, t, m, NULL, NULL, 0); }
REXAPI DWORD WINAPI rex_GetAuditedPermissionsFromAclW(PACL acl, const T211 *t, DWORD *ok, DWORD *bad)
{ typedef DWORD (WINAPI *P)(PACL, const T211 *, DWORD *, DWORD *); A211(P, "GetAuditedPermissionsFromAclW"); return f ? f(acl, t, ok, bad) : !ok || !bad ? ERROR_INVALID_PARAMETER : rights211(acl, t, NULL, ok, bad, 1); }
REXAPI DWORD WINAPI rex_GetAuditedPermissionsFromAclA(PACL acl, const T211 *t, DWORD *ok, DWORD *bad)
{ typedef DWORD (WINAPI *P)(PACL, const T211 *, DWORD *, DWORD *); A211(P, "GetAuditedPermissionsFromAclA"); return f ? f(acl, t, ok, bad) : !ok || !bad ? ERROR_INVALID_PARAMETER : rights211(acl, t, NULL, ok, bad, 0); }
REXAPI BOOL WINAPI rex_LogonUserExW(LPWSTR u, LPWSTR d, LPWSTR p, DWORD t, DWORD pr, PHANDLE tok, PSID *sid, PVOID *prof, LPDWORD nprof, PVOID q)
{
    typedef BOOL (WINAPI *P)(LPWSTR, LPWSTR, LPWSTR, DWORD, DWORD, PHANDLE, PSID *, PVOID *, LPDWORD, PVOID); typedef BOOL (WINAPI *PO)(LPWSTR, LPWSTR, LPWSTR, DWORD, DWORD, PHANDLE); A211(P, "LogonUserExW"); PO o = nine211() ? NULL : (PO)rexl_proc("ADVAPI32.DLL", "LogonUserW");
    if (f) return f(u, d, p, t, pr, tok, sid, prof, nprof, q);
    if (!o) return no211(ERROR_CALL_NOT_IMPLEMENTED);
    if (sid || prof || nprof || q) return no211(ERROR_NOT_SUPPORTED);                 /* (the plain function tells none of it) */
    return o(u, d, p, t, pr, tok);
}

/* ======================================================================== */
/*  Event tracing: a program's activity                                     */
/* ======================================================================== */
DWORD WINAPI rex_FlsAlloc(PVOID cb); PVOID WINAPI rex_FlsGetValue(DWORD i); BOOL WINAPI rex_FlsSetValue(DWORD i, PVOID v);     /* shimapi208.c */
BOOLEAN WINAPI rex_SystemFunction036(PVOID buf, ULONG len);
static void WINAPI actfree211(PVOID p) { free211(p); }
REXAPI ULONG WINAPI rex_EventActivityIdControl(ULONG what, GUID *id)
{   /* one GUID for each thread, which its events would carry */
    typedef ULONG (WINAPI *P)(ULONG, GUID *); A211(P, "EventActivityIdControl"); static LONG once, serial; static DWORD slot = 0xFFFFFFFFUL; static GUID seed; GUID *cur, nw, was;
    if (f) return f(what, id);
    if (!id || what < 1 || what > 5) return ERROR_INVALID_PARAMETER;
    if (rexl_add(&once, 1) == 1) { rex_SystemFunction036(&seed, sizeof seed); slot = rex_FlsAlloc((PVOID)actfree211); }
    if (what == 3 || what == 5) { nw = seed; nw.Data1 = (DWORD)rexl_add(&serial, 1); nw.Data2 = LOWORD(GetCurrentThreadId()); }
    if (what == 3) { *id = nw; return ERROR_SUCCESS; }                                /* CREATE_ID */
    if (slot == 0xFFFFFFFFUL) return ERROR_NOT_ENOUGH_MEMORY;
    cur = (GUID *)rex_FlsGetValue(slot);
    if (!cur) { cur = (GUID *)mem211(sizeof *cur); if (!cur) return ERROR_NOT_ENOUGH_MEMORY; rex_FlsSetValue(slot, cur); }
    was = *cur;
    switch (what) {
    case 1: *id = was; break;                                                        /* GET_ID */
    case 2: *cur = *id; break;                                                       /* SET_ID */
    case 4: *cur = *id; *id = was; break;                                            /* GET_SET_ID */
    default: *cur = nw; *id = was; break;                                            /* CREATE_SET_ID */
    }
    return ERROR_SUCCESS;
}
/* nobody listens: an event nobody has asked for is no error (as EventWrite) */
REXAPI ULONG WINAPI rex_EventWriteEx(ULONGLONG h, const void *d, ULONGLONG filter, ULONG fl, const GUID *a, const GUID *r, ULONG n, PVOID data)
{ typedef ULONG (WINAPI *P)(ULONGLONG, const void *, ULONGLONG, ULONG, const GUID *, const GUID *, ULONG, PVOID); A211(P, "EventWriteEx"); if (f) return f(h, d, filter, fl, a, r, n, data); return d && n <= 128 && (!n || data) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER; }
REXAPI ULONG WINAPI rex_EventWriteString(ULONGLONG h, UCHAR level, ULONGLONG key, PCWSTR s)
{ typedef ULONG (WINAPI *P)(ULONGLONG, UCHAR, ULONGLONG, PCWSTR); A211(P, "EventWriteString"); if (f) return f(h, level, key, s); return s ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER; }

/* ======================================================================== */
/*  Services                                                                */
/* ======================================================================== */
int rexsh_svc_text(SC_HANDLE h, WCHAR *t, DWORD cch);                                 /* shimapi231.c */
static BOOL conf211(SC_HANDLE h, DWORD lv, LPBYTE b, DWORD n, LPDWORD need, DWORD sz, int wide)
{   /* the service manager before Windows 2000 keeps nothing to do after a failure; a description is where it is there, in the service's registry key */
    SERVICE_STATUS st; WCHAR t[1024]; int L = 0;
    if (!need) return no211(ERROR_INVALID_ADDRESS);
    if (lv != 1 && lv != 2) return no211(ERROR_INVALID_LEVEL);
    if (!QueryServiceStatus(h, &st) && GetLastError() == ERROR_INVALID_HANDLE) return FALSE;
    if (lv == 1 && (L = rexsh_svc_text(h, t, 1024)) != 0) { if (wide) L = (L + 1) * (int)sizeof(WCHAR); else L = WideCharToMultiByte(CP_ACP, 0, t, -1, NULL, 0, NULL, NULL); }
    *need = sz + (DWORD)L;
    if (n < *need || !b) return no211(ERROR_INSUFFICIENT_BUFFER);
    memset(b, 0, sz);
    if (L) { *(void **)b = b + sz; if (wide) memcpy(b + sz, t, (size_t)L); else WideCharToMultiByte(CP_ACP, 0, t, -1, (char *)b + sz, L, NULL, NULL); }
    return TRUE;
}
REXAPI BOOL WINAPI rex_QueryServiceConfig2W(SC_HANDLE h, DWORD lv, LPBYTE b, DWORD n, LPDWORD need)
{ typedef BOOL (WINAPI *P)(SC_HANDLE, DWORD, LPBYTE, DWORD, LPDWORD); A211(P, "QueryServiceConfig2W"); return f ? f(h, lv, b, n, need) : conf211(h, lv, b, n, need, lv == 1 ? sizeof(void *) : 4 + 4 * sizeof(void *) + (sizeof(void *) == 8 ? 4 : 0), 1); }
REXAPI BOOL WINAPI rex_QueryServiceConfig2A(SC_HANDLE h, DWORD lv, LPBYTE b, DWORD n, LPDWORD need)
{ typedef BOOL (WINAPI *P)(SC_HANDLE, DWORD, LPBYTE, DWORD, LPDWORD); A211(P, "QueryServiceConfig2A"); return f ? f(h, lv, b, n, need) : conf211(h, lv, b, n, need, lv == 1 ? sizeof(void *) : 4 + 4 * sizeof(void *) + (sizeof(void *) == 8 ? 4 : 0), 0); }
/* the list with process numbers: Windows NT 3.x and 4.0 do not tell the process
 * of a service, 0 is what a stopped one has; the group is a filter they do not know */
typedef struct { PVOID name, disp; SERVICE_STATUS st; DWORD pid, fl; } ESP211;
#define ENUM211(X, T, CH, LEN) \
REXAPI BOOL WINAPI rex_EnumServicesStatusEx##X(SC_HANDLE h, int lv, DWORD type, DWORD state, LPBYTE b, DWORD n, LPDWORD need, LPDWORD cnt, LPDWORD res, const CH *grp) \
{ \
    typedef BOOL (WINAPI *P)(SC_HANDLE, int, DWORD, DWORD, LPBYTE, DWORD, LPDWORD, LPDWORD, LPDWORD, const CH *); typedef BOOL (WINAPI *PO)(SC_HANDLE, DWORD, DWORD, T *, DWORD, LPDWORD, LPDWORD, LPDWORD); \
    A211(P, "EnumServicesStatusEx" #X); PO o = (PO)rexl_proc("ADVAPI32.DLL", "EnumServicesStatus" #X); T *t; DWORD k = 0, c = 0, all, i, zero = 0; BYTE *end; ESP211 *e = (ESP211 *)b; BOOL r; \
    if (f) return f(h, lv, type, state, b, n, need, cnt, res, grp); \
    if (!o) return no211(ERROR_CALL_NOT_IMPLEMENTED); \
    if (lv) return no211(ERROR_INVALID_LEVEL); \
    if (!need || !cnt || (n && !b)) return no211(ERROR_INVALID_ADDRESS); \
    if (grp) return no211(ERROR_NOT_SUPPORTED); \
    *cnt = 0; *need = 0; if (!res) res = &zero; \
    all = *res; o(h, type, state, NULL, 0, &k, &c, &all); if (!k) return GetLastError() == ERROR_MORE_DATA || GetLastError() == 0; \
    t = (T *)mem211(k += 1024); if (!t) return no211(ERROR_NOT_ENOUGH_MEMORY); \
    all = *res; r = o(h, type, state, t, k, need, &c, &all); if (!r) { DWORD x = GetLastError(); free211(t); return no211(x); } \
    for (all = 0, i = 0; i < c; i++) all += sizeof(ESP211) + ((DWORD)LEN(t[i].lpServiceName) + (DWORD)LEN(t[i].lpDisplayName) + 2) * sizeof(CH); \
    if (all > n) { *need = all; free211(t); return no211(ERROR_MORE_DATA); } \
    for (end = b + n, i = 0; i < c; i++) { \
        DWORD x = ((DWORD)LEN(t[i].lpServiceName) + 1) * sizeof(CH), y = ((DWORD)LEN(t[i].lpDisplayName) + 1) * sizeof(CH); \
        end -= x; memcpy(end, t[i].lpServiceName, x); e[i].name = end; end -= y; memcpy(end, t[i].lpDisplayName, y); e[i].disp = end; \
        e[i].st = t[i].ServiceStatus; e[i].pid = 0; e[i].fl = 0; \
    } \
    *cnt = c; *need = 0; *res = 0; free211(t); \
    return TRUE; \
}
ENUM211(W, ENUM_SERVICE_STATUSW, WCHAR, lstrlenW)
ENUM211(A, ENUM_SERVICE_STATUSA, char, lstrlenA)

/* ======================================================================== */
/*  Packages of the Windows store: none is installed, none is running       */
/* ======================================================================== */
#define NOPACK211 15700                                                              /* APPMODEL_ERROR_NO_PACKAGE */
#define PK211(name, args, call, r) REXAPI LONG WINAPI rex_##name args { typedef LONG (WINAPI *P) args; K211(P, #name); return f ? f call : (r); }
PK211(GetCurrentPackageInfo, (UINT32 fl, UINT32 *n, BYTE *b, UINT32 *c), (fl, n, b, c), !n ? ERROR_INVALID_PARAMETER : NOPACK211)
PK211(GetCurrentPackagePath, (UINT32 *n, PWSTR b), (n, b), !n ? ERROR_INVALID_PARAMETER : NOPACK211)
PK211(GetPackagePathByFullName, (PCWSTR name, UINT32 *n, PWSTR b), (name, n, b), !name || !n ? ERROR_INVALID_PARAMETER : ERROR_NOT_FOUND)
PK211(GetStagedPackagePathByFullName, (PCWSTR name, UINT32 *n, PWSTR b), (name, n, b), !name || !n ? ERROR_INVALID_PARAMETER : ERROR_NOT_FOUND)
PK211(OpenPackageInfoByFullName, (PCWSTR name, UINT32 z, PVOID *h), (name, z, h), !name || z || !h ? ERROR_INVALID_PARAMETER : (*h = NULL, ERROR_NOT_FOUND))
PK211(ClosePackageInfo, (PVOID h), (h), ERROR_INVALID_HANDLE)
PK211(GetPackageInfo, (PVOID h, UINT32 fl, UINT32 *n, BYTE *b, UINT32 *c), (h, fl, n, b, c), ERROR_INVALID_HANDLE)
PK211(GetPackageId, (HANDLE p, UINT32 *n, BYTE *b), (p, n, b), !n ? ERROR_INVALID_PARAMETER : NOPACK211)
PK211(GetPackagePath, (PVOID id, UINT32 z, UINT32 *n, PWSTR b), (id, z, n, b), !id || z || !n ? ERROR_INVALID_PARAMETER : ERROR_NOT_FOUND)
PK211(GetPackagesByPackageFamily, (PCWSTR fam, UINT32 *c, PWSTR *names, UINT32 *n, PWSTR b), (fam, c, names, n, b), !fam || !c || !n ? ERROR_INVALID_PARAMETER : (*c = 0, *n = 0, ERROR_SUCCESS))
PK211(FindPackagesByPackageFamily, (PCWSTR fam, UINT32 fl, UINT32 *c, PWSTR *names, UINT32 *n, PWSTR b, UINT32 *props), (fam, fl, c, names, n, b, props), !fam || !c || !n ? ERROR_INVALID_PARAMETER : (*c = 0, *n = 0, ERROR_SUCCESS))
PK211(GetApplicationUserModelId, (HANDLE p, UINT32 *n, PWSTR b), (p, n, b), !p || !n ? ERROR_INVALID_PARAMETER : 15703)      /* APPMODEL_ERROR_NO_APPLICATION */
REXAPI HMODULE WINAPI rex_LoadPackagedLibrary(LPCWSTR name, DWORD z)
{ typedef HMODULE (WINAPI *P)(LPCWSTR, DWORD); K211(P, "LoadPackagedLibrary"); if (f) return f(name, z); SetLastError(z ? ERROR_INVALID_PARAMETER : NOPACK211); return NULL; }
/* "Name_1.2.3.4_x86_res_publisherid": five parts, the last of 13 letters */
static int parts211(PCWSTR s, int *at, int *len)
{
    int i, k = 0, st = 0;
    for (i = 0; ; i++) if (!s[i] || s[i] == '_') { if (k > 4) return 0; at[k] = st; len[k++] = i - st; st = i + 1; if (!s[i]) break; }
    return k == 5 && len[0] >= 3 && len[0] <= 50 && len[4] == 13 && len[1] && len[2] ? 1 : 0;
}
REXAPI LONG WINAPI rex_PackageFamilyNameFromFullName(PCWSTR s, UINT32 *n, PWSTR out)
{
    typedef LONG (WINAPI *P)(PCWSTR, UINT32 *, PWSTR); K211(P, "PackageFamilyNameFromFullName"); int at[5], len[5]; UINT32 need, cap;
    if (f) return f(s, n, out);
    if (!s || !n || (*n && !out) || !parts211(s, at, len)) return ERROR_INVALID_PARAMETER;
    need = (UINT32)(len[0] + 1 + len[4] + 1); cap = *n; *n = need;
    if (cap < need) return ERROR_INSUFFICIENT_BUFFER;
    memcpy(out, s, (size_t)len[0] * 2); out[len[0]] = '_'; memcpy(out + len[0] + 1, s + at[4], (size_t)len[4] * 2); out[need - 1] = 0;
    return ERROR_SUCCESS;
}
typedef struct { UINT32 z, arch; ULONGLONG ver; PWSTR name, pub, res, pubid; } PID211;     /* PACKAGE_ID (packed to 4 on x86) */
REXAPI LONG WINAPI rex_PackageIdFromFullName(PCWSTR s, UINT32 fl, UINT32 *n, BYTE *b)
{
    typedef LONG (WINAPI *P)(PCWSTR, UINT32, UINT32 *, BYTE *); K211(P, "PackageIdFromFullName"); int at[5], len[5], i, k; UINT32 need, cap; PID211 *d = (PID211 *)b; WCHAR *w; ULONGLONG v = 0; DWORD part = 0;
    static const struct { const char *n; UINT32 a; } AR[] = { { "x86", 0 }, { "x64", 9 }, { "arm", 5 }, { "arm64", 12 }, { "neutral", 11 }, { "x86a64", 14 } };
    if (f) return f(s, fl, n, b);
    if (!s || !n || (*n && !b) || !parts211(s, at, len)) return ERROR_INVALID_PARAMETER;
    if (fl & 0x100) return ERROR_NOT_FOUND;                                          /* PACKAGE_INFORMATION_FULL: of an installed one */
    need = sizeof(PID211) + (UINT32)(len[0] + 1 + (len[3] ? len[3] + 1 : 0) + len[4] + 1) * 2; cap = *n; *n = need;
    if (cap < need) return ERROR_INSUFFICIENT_BUFFER;
    memset(d, 0, sizeof *d);
    for (i = at[1], k = 0; i <= at[1] + len[1]; i++) { if (i == at[1] + len[1] || s[i] == '.') { v = v << 16 | (part & 0xFFFF); part = 0; k++; } else if (s[i] >= '0' && s[i] <= '9') part = part * 10 + (DWORD)(s[i] - '0'); else return ERROR_INVALID_PARAMETER; }
    if (k != 4) return ERROR_INVALID_PARAMETER;
    d->ver = v; d->arch = 0xFFFF;
    for (k = 0; k < 6; k++) { for (i = 0; AR[k].n[i] && i < len[2] && (s[at[2] + i] | 32) == AR[k].n[i]; i++) ; if (!AR[k].n[i] && i == len[2]) d->arch = AR[k].a; }
    if (d->arch == 0xFFFF) return ERROR_INVALID_PARAMETER;
    w = (WCHAR *)(d + 1);
    d->name = w; memcpy(w, s, (size_t)len[0] * 2); w += len[0]; *w++ = 0;
    if (len[3]) { d->res = w; memcpy(w, s + at[3], (size_t)len[3] * 2); w += len[3]; *w++ = 0; }
    d->pubid = w; memcpy(w, s + at[4], (size_t)len[4] * 2); w[len[4]] = 0;
    return ERROR_SUCCESS;
}

/* ======================================================================== */
/*  Folders, consoles                                                       */
/* ======================================================================== */
REXAPI UINT WINAPI rex_GetSystemWindowsDirectoryA(LPSTR b, UINT n)
{ typedef UINT (WINAPI *P)(LPSTR, UINT); K211(P, "GetSystemWindowsDirectoryA"); return f ? f(b, n) : GetWindowsDirectoryA(b, n); }      /* (no terminal server: the same folder) */

/* Which processes belong to this console?  Each process's start parameters have
 * the console it is attached to, and the number is the same in all of them
 * (the console server keeps one table).  A process that may not be read is
 * left out. */
BOOL rexps_enum_processes(DWORD *ids, DWORD cb, DWORD *ret);                         /* shimapi29.c */
#ifndef _WIN64
static DWORD console211(HANDLE p)
{
    typedef LONG (WINAPI *PQ)(HANDLE, int, PVOID, ULONG, PULONG); PQ q = (PQ)rexl_proc("NTDLL.DLL", "NtQueryInformationProcess"); DWORD b[6], pp = 0, c = 0, n;
    if (!q || q(p, 0, b, sizeof b, &n) < 0 || !b[1]) return 0;
    if (!ReadProcessMemory(p, (LPVOID)(b[1] + 0x10), &pp, 4, &n) || !pp || !ReadProcessMemory(p, (LPVOID)(pp + 0x10), &c, 4, &n)) return 0;
    return c == 0xFFFFFFFFUL || c == 0xFFFFFFFEUL || c == 0xFFFFFFFDUL ? 0 : c;       /* (none, a new one, none visible: wishes of CreateProcess) */
}
#endif
REXAPI DWORD WINAPI rex_GetConsoleProcessList(LPDWORD list, DWORD n)
{
    typedef DWORD (WINAPI *P)(LPDWORD, DWORD); K211(P, "GetConsoleProcessList");
#ifndef _WIN64
    DWORD *ids, got = 0, i, c = 0, mine, me = GetCurrentProcessId(); HANDLE h;
#endif
    if (f) return f(list, n);
    if (!list || !n) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
#ifndef _WIN64
    if (nine211()) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return 0; }
    mine = console211(GetCurrentProcess()); if (!mine) { SetLastError(ERROR_INVALID_HANDLE); return 0; }
    ids = (DWORD *)mem211(4096); if (!ids) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return 0; }
    ids[1023] = me; list[0] = me; c = 1;
    if (rexps_enum_processes(ids, 4092, &got)) for (i = 0; i < got / 4; i++) {
        if (!ids[i] || ids[i] == me || (h = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, ids[i])) == NULL) continue;
        if (console211(h) == mine) { if (c < n) list[c] = ids[i]; c++; }
        CloseHandle(h);
    }
    free211(ids);
    return c;                                                                        /* (more than n: so many are needed) */
#else
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return 0;
#endif
}

/* The order in which SearchPath looks when it is given no folders: the current
 * one second, or - "safe" - last.  XP and 2003 got the switch with an update.
 * SearchPath itself: shimapi164.c, which asks for the folders here. */
static int g_safe211, g_perm211;
REXAPI BOOL WINAPI rex_SetSearchPathMode(DWORD fl)
{
    typedef BOOL (WINAPI *P)(DWORD); K211(P, "SetSearchPathMode");
    if (f) return f(fl);
    if (nine211()) return no211(ERROR_CALL_NOT_IMPLEMENTED);
    if (fl != 1 && fl != 0x10000 && fl != 0x8001) return no211(ERROR_INVALID_PARAMETER);     /* BASE_SEARCH_PATH_ENABLE_SAFE_SEARCHMODE, _DISABLE_, _PERMANENT */
    if (g_perm211) return no211(ERROR_ACCESS_DENIED);
    g_safe211 = (fl & 1) != 0; if (fl & 0x8000) g_perm211 = 1;
    return TRUE;
}
WCHAR *rexsh_safepath(void)                                                          /* NULL: as usual; else to be freed */
{
    WCHAR *b; int k; DWORD cap;
    if (!g_safe211) return NULL;
    cap = GetEnvironmentVariableW(L"PATH", NULL, 0) + 5 * MAX_PATH;
    b = (WCHAR *)mem211(cap * sizeof(WCHAR)); if (!b) return NULL;
    GetModuleFileNameW(NULL, b, MAX_PATH); for (k = lstrlenW(b); k && b[k - 1] != '\\'; k--) ;
    b[k++] = ';';
    k += (int)GetSystemDirectoryW(b + k, MAX_PATH); b[k++] = ';';
    k += (int)GetWindowsDirectoryW(b + k, MAX_PATH - 8); lstrcpyW(b + k, L"\\SYSTEM;"); k += 8;
    k += (int)GetWindowsDirectoryW(b + k, MAX_PATH); b[k++] = ';'; b[k] = 0;
    k += (int)GetEnvironmentVariableW(L"PATH", b + k, cap - (DWORD)k - 4);
    lstrcpyW(b + k, L";.");
    return b;
}
