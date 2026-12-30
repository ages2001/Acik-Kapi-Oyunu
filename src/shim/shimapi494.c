/*
 * shimapi494.c - RetroExtender shim, batch 494: type libraries registered for one user
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   RegisterTypeLibForUser, UnRegisterTypeLibForUser   (OLEAUT32, since Windows Vista) as RegisterTypeLib, but in
 *       HKEY_CURRENT_USER\Software\Classes: TypeLib\{id}\<version> with the file, flags and help folder, and Interface\{id} for
 *       every interface OLE Automation can carry to another process
 *   OaEnablePerUserTLibRegistration                    nothing to switch: they are always looked for
 *   rexsh_user_typelib    for LoadRegTypeLib (shimapi388.c) where the system has none: OLEAUT32 before Windows 2000 looks in the computer's only
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "rexlegacy.h"
#include "rexclass.h"
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
#ifndef REXAPI
#define REXAPI
#endif
/* TLIBATTR and TYPEATTR with their enumerations as int: Open Watcom makes them one byte, and the header's structures are wrong there */
typedef struct { GUID guid; LCID lcid; int syskind; WORD wMajorVerNum, wMinorVerNum, wLibFlags; } TLA494;
typedef struct { GUID guid; LCID lcid; DWORD res; LONG ctor, dtor; WCHAR *schema; ULONG inst; int typekind; WORD funcs, vars, impls, vft, align, wTypeFlags, maj, mnr; } TYA494;
#define VT494(o, n, T) ((T)(*(void ***)(o))[n])
typedef HRESULT (WINAPI *F_ATTR)(void *, void **); typedef void (WINAPI *F_RELA)(void *, void *); typedef HRESULT (WINAPI *F_DOC)(void *, int, WCHAR **, WCHAR **, DWORD *, WCHAR **); typedef UINT (WINAPI *F_CNT)(void *); typedef HRESULT (WINAPI *F_TI)(void *, UINT, void **); typedef ULONG (WINAPI *F_REL)(void *);
static void sfree494(WCHAR *s) { typedef void (WINAPI *P)(WCHAR *); P p = (P)rexl_proc("OLEAUT32.DLL", "SysFreeString"); if (s && p) p(s); }
static void id494(const GUID *g, char *o) { wsprintfA(o, "{%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}", g->Data1, g->Data2, g->Data3, g->Data4[0], g->Data4[1], g->Data4[2], g->Data4[3], g->Data4[4], g->Data4[5], g->Data4[6], g->Data4[7]); }
static LONG put494(const char *key, const char *name, const WCHAR *v)
{
    char k[300], a[MAX_PATH * 2]; HKEY h; DWORD d; LONG r;
    if (!WideCharToMultiByte(CP_ACP, 0, v ? v : L"", -1, a, sizeof a, NULL, NULL)) return ERROR_INVALID_PARAMETER;
    lstrcpyA(k, "Software\\Classes\\"); lstrcatA(k, key);
    r = RegCreateKeyExA(HKEY_CURRENT_USER, k, 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, &h, &d); if (r != ERROR_SUCCESS) return r;
    r = RegSetValueExA(h, name, 0, REG_SZ, (const BYTE *)a, (DWORD)lstrlenA(a) + 1); RegCloseKey(h);
    return r;
}
static LONG puta494(const char *key, const char *name, const char *v) { WCHAR w[300]; if (!MultiByteToWideChar(CP_ACP, 0, v, -1, w, 300)) return ERROR_INVALID_PARAMETER; return put494(key, name, w); }
REXAPI HRESULT WINAPI rex_RegisterTypeLibForUser(void *lib, WCHAR *path, WCHAR *help)
{
    TLA494 *a = NULL; HRESULT hr; char id[40], k[200], t[40], v[16]; WCHAR *nm = NULL, *doc = NULL, *hf = NULL, hd[MAX_PATH]; DWORD hc; LONG r; UINT i, n; int b;
    if (!lib || !path) return (HRESULT)0x80070057L;
    if ((hr = VT494(lib, 7, F_ATTR)(lib, (void **)&a)) < 0) return hr;
    id494(&a->guid, id); wsprintfA(v, "%x.%x", a->wMajorVerNum, a->wMinorVerNum);
    VT494(lib, 9, F_DOC)(lib, -1, &nm, &doc, &hc, &hf);
    wsprintfA(k, "TypeLib\\%s\\%s", id, v); r = put494(k, "", doc && *doc ? doc : nm);
    wsprintfA(k, "TypeLib\\%s\\%s\\%lx\\%s", id, v, a->lcid, a->syskind == 0 ? "win16" : a->syskind == 3 ? "win64" : "win32"); if (!r) r = put494(k, "", path);
    wsprintfA(k, "TypeLib\\%s\\%s\\FLAGS", id, v); wsprintfA(t, "%u", a->wLibFlags); if (!r) r = puta494(k, "", t);
    if (!help && lstrlenW(path) < MAX_PATH) { lstrcpyW(hd, path); for (b = lstrlenW(hd); b > 0 && hd[b - 1] != '\\'; b--) ; hd[b > 0 && !(b == 3 && hd[1] == ':') ? b - (b > 0) : b] = 0; help = hd; }
    wsprintfA(k, "TypeLib\\%s\\%s\\HELPDIR", id, v); if (!r) r = put494(k, "", help);
    sfree494(nm); sfree494(doc); sfree494(hf);
    n = VT494(lib, 3, F_CNT)(lib);
    for (i = 0; i < n && !r; i++) {
        void *ti = NULL, *tr = NULL; TYA494 *ta = NULL; WORD fl; int kind; char ii[40]; WCHAR *in = NULL; DWORD h2;
        if (VT494(lib, 4, F_TI)(lib, i, &ti) < 0 || !ti) continue;
        if (VT494(ti, 3, F_ATTR)(ti, (void **)&ta) >= 0) {                      
            kind = (int)ta->typekind; fl = ta->wTypeFlags; id494(&ta->guid, ii);
            if ((kind == 4 /* TKIND_DISPATCH */ && (fl & (0x40 | 0x100))) || (kind == 3 /* TKIND_INTERFACE */ && (fl & 0x100)) || kind == 4) {
                int dual = kind == 4 && !(fl & 0x40); const char *ps = dual ? "{00020420-0000-0000-C000-000000000046}" : "{00020424-0000-0000-C000-000000000046}";      /* PSDispatch, PSOAInterface */
                if (VT494(lib, 9, F_DOC)(lib, (int)i, &in, NULL, &h2, NULL) >= 0) {
                    wsprintfA(k, "Interface\\%s", ii); r = put494(k, "", in);
                    wsprintfA(k, "Interface\\%s\\ProxyStubClsid32", ii); if (!r) r = puta494(k, "", ps);
                    wsprintfA(k, "Interface\\%s\\TypeLib", ii); if (!r) r = puta494(k, "", id);
                    if (!r) r = puta494(k, "Version", v);
                    sfree494(in);
                }
            }
            VT494(ti, 19, F_RELA)(ti, ta);
        }
        (void)tr; VT494(ti, 2, F_REL)(ti);
    }
    rexsh_trace("type library registered for this user", id, (DWORD)r, n);
    VT494(lib, 12, F_RELA)(lib, a);
    return r ? (HRESULT)0x8002801CL /* TYPE_E_REGISTRYACCESS */ : S_OK;
}
static LONG del494(HKEY k, const char *s)
{
    HKEY h; char n[MAX_PATH]; LONG r = RegOpenKeyExA(k, s, 0, KEY_READ | KEY_WRITE, &h); if (r != ERROR_SUCCESS) return r;
    while (RegEnumKeyA(h, 0, n, sizeof n) == ERROR_SUCCESS && del494(h, n) == ERROR_SUCCESS) ;
    RegCloseKey(h); return RegDeleteKeyA(k, s);
}
REXAPI HRESULT WINAPI rex_UnRegisterTypeLibForUser(const GUID *id, WORD maj, WORD mnr, LCID lc, int sys)
{
    char g[40], k[200], n[8]; HKEY h; LONG r; int left; (void)lc; (void)sys;
    if (!id) return (HRESULT)0x80070057L;
    id494(id, g); wsprintfA(k, "Software\\Classes\\TypeLib\\%s\\%x.%x", g, maj, mnr); r = del494(HKEY_CURRENT_USER, k);
    if (r != ERROR_SUCCESS) return (HRESULT)0x8002801CL;
    wsprintfA(k, "Software\\Classes\\TypeLib\\%s", g);
    if (RegOpenKeyExA(HKEY_CURRENT_USER, k, 0, KEY_READ, &h) == ERROR_SUCCESS) { left = RegEnumKeyA(h, 0, n, sizeof n) != ERROR_NO_MORE_ITEMS; RegCloseKey(h); if (!left) RegDeleteKeyA(HKEY_CURRENT_USER, k); }
    return S_OK;
}
REXAPI void WINAPI rex_OaEnablePerUserTLibRegistration(void) { }
/* the file of a library that this user has: the version asked for, or a later one of the same major number; the language, its main language, neutral */
int rexsh_user_typelib(const GUID *id, WORD maj, WORD mnr, LCID lc, WCHAR *path, int cap)
{
    char g[40], k[260], n[64], v[MAX_PATH]; HKEY h, f; DWORD i, cb, t; unsigned a, b, best = 0, have = 0, L[3]; const char *p; LONG r;
    if (!id || !rexl_pre2k()) return 0;
    id494(id, g); wsprintfA(k, "Software\\Classes\\TypeLib\\%s", g); if (RegOpenKeyExA(HKEY_CURRENT_USER, k, 0, KEY_READ, &h) != ERROR_SUCCESS) return 0;
    for (i = 0; RegEnumKeyA(h, i, n, sizeof n) == ERROR_SUCCESS; i++) {
        for (a = 0, p = n; *p && *p != '.'; p++) a = a * 16 + (*p <= '9' ? *p - '0' : (*p | 32) - 'a' + 10);
        if (*p == '.') p++; for (b = 0; *p; p++) b = b * 16 + (*p <= '9' ? *p - '0' : (*p | 32) - 'a' + 10);
        if (a == maj && b >= mnr && (!have || b > best)) { best = b; have = 1; }
    }
    L[0] = LOWORD(lc); L[1] = LOWORD(lc) & 0x3FF; L[2] = 0;
    for (i = 0; have && i < 3; i++) {
        wsprintfA(k, "%x.%x\\%x\\win32", maj, best, L[i]); if (RegOpenKeyExA(h, k, 0, KEY_READ, &f) != ERROR_SUCCESS) continue;
        cb = sizeof v - 1; r = RegQueryValueExA(f, "", NULL, &t, (BYTE *)v, &cb); RegCloseKey(f);
        if (r == ERROR_SUCCESS && cb) { v[cb] = 0; RegCloseKey(h); return MultiByteToWideChar(CP_ACP, 0, v, -1, path, cap) > 0; }
    }
    RegCloseKey(h); return 0;
}
/* The OLEAUT32 RetroExtender brings for Windows that has none (NT 3.1) makes libraries with CreateTypeLib2 only, its CreateTypeLib fails.
 * ICreateTypeLib2 begins with ICreateTypeLib */
REXAPI HRESULT WINAPI rex_CreateTypeLib(int sys, const WCHAR *file, void **out)
{
    typedef HRESULT (WINAPI *P)(int, const WCHAR *, void **); P a = (P)rexl_proc("OLEAUT32.DLL", "CreateTypeLib"), b = (P)rexl_proc("OLEAUT32.DLL", "CreateTypeLib2"); HRESULT hr;
    if (!a) a = (P)rexl_proc("RXOLEAUT.DLL", "CreateTypeLib"); if (!b) b = (P)rexl_proc("RXOLEAUT.DLL", "CreateTypeLib2");
    if (!out) return (HRESULT)0x80070057L;
    *out = NULL; hr = a ? a(sys, file, out) : (HRESULT)0x80004005L;
    return hr == (HRESULT)0x80004005L && b ? b(sys, file, out) : hr;
}
