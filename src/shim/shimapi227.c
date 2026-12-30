/*
 * shimapi227.c - RetroExtender shim, batch 227: modules - by which name, how often, and is there such an API set
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   kernel32    GetModuleHandleExA/W (Windows XP), GetModuleFileNameA/W
 *   ntdll       LdrGetDllHandle LdrGetDllHandleEx LdrGetDllFullName LdrAddRefDll
 *               ApiSetQueryApiSetPresence ApiSetQueryApiSetPresenceEx   (Windows 10)
 *   kernelbase  IsApiSetImplemented
 *
 * GetModuleFileName is there everywhere, but
 *   - Windows before Vista fills a buffer that is too small without an end and
 *     without an error; today's programs make theirs larger only when the error
 *     is ERROR_INSUFFICIENT_BUFFER (Rust's, Go's and .NET's own functions);
 *   - on NT 3.1's FAT drives the system knows the short name of a file only
 *     (shimapi90.c keeps the long ones).  "Notepad++.exe" and "MyPlugIn.dll"
 *     make the names of their settings and languages from their own:
 *     NOTEPA~1.ini is not there.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#include "rexdlls.h"

#ifndef REXAPI
#define REXAPI
#endif
#define K227(P, n) P f = (P)rexl_proc("KERNEL32.DLL", n)
#define N227(P, n) P f = (P)rexl_proc("NTDLL.DLL", n)
#define NAME227 (MAX_PATH * 2)
#define ST_PARAM ((LONG)0xC000000DL)
#define ST_NODLL ((LONG)0xC0000135L)
typedef struct { USHORT n, max; WCHAR *s; } US227;
const WCHAR *rexsh_lfn_long(const WCHAR *in, WCHAR *out, int cap);                    /* shimapi90.c */
static BOOL no227(DWORD e) { SetLastError(e); return FALSE; }

/* A file of the Windows folder is loaded from the copy RetroExtender prepared
 * in its SHADOW folder: its name stays the one the program knows - MSXML6.DLL
 * looks for MSXML6R.DLL, its texts, beside itself. */
static int shadow227(WCHAR *f)
{
    static WCHAR sd[MAX_PATH]; static int n = -1; WCHAR o[MAX_PATH]; int i, k; char a[MAX_PATH];
    if (n < 0) {
        int j = 0; DWORD l = GetEnvironmentVariableA("REX_LDR", a, MAX_PATH);
        if (l && l < MAX_PATH - 8) {
            while (l && a[l - 1] != '\\') l--;
            lstrcpyA(a + l, "SHADOW\\"); j = MultiByteToWideChar(CP_ACP, 0, a, -1, sd, MAX_PATH) - 1;
        }
        n = j > 0 ? j : 0;
    }
    if (!n) return 0;
    for (i = 0; i < n; i++) if (f[i] != sd[i] && (WCHAR)(f[i] | 0x20) != (WCHAR)(sd[i] | 0x20)) return 0;
    for (k = n; f[k]; k++) if (f[k] == '\\') return 0;
    for (i = 0; i < 2; i++) {
        UINT l = i ? GetWindowsDirectoryA(a, MAX_PATH) : GetSystemDirectoryA(a, MAX_PATH); int w;
        if (!l || l >= MAX_PATH || (w = MultiByteToWideChar(CP_ACP, 0, a, -1, o, MAX_PATH) - 1) <= 0 || w + (k - n) + 2 > MAX_PATH) continue;
        if (o[w - 1] != '\\') o[w++] = '\\';
        lstrcpyW(o + w, f + n);
        if (!WideCharToMultiByte(CP_ACP, 0, o, -1, a, MAX_PATH, NULL, NULL) || GetFileAttributesA(a) == 0xFFFFFFFFUL) continue;
        lstrcpyW(f, o);
        return 1;
    }
    return 0;
}
/* A prepared copy of a DLL of the system folder, beside the program (REXLDR's prep_sysdll leaves _REX\\NAME.dSY): such a DLL looks for its own files where
 * it is, in the system folder.  Windows' ODBCCP32.DLL beside our MSIEXEC said "ODBC can't load the resource \\REXAPPS\\REX\\MSI\\" at every package
 * (a tester, NT 3.51 with Office): its texts are in another file there. */
static int system227(WCHAR *f)
{
    char a[MAX_PATH], m[MAX_PATH], t[MAX_PATH + 24], sd[MAX_PATH]; char *b; int n;
    if (lstrlenW(f) >= MAX_PATH || !WideCharToMultiByte(CP_ACP, 0, f, -1, a, sizeof a, NULL, NULL)) return 0;
    for (b = a + lstrlenA(a); b > a && b[-1] != '\\'; b--) ;
    if (b == a || lstrlenA(a) > MAX_PATH - 8) return 0;
    rexl_strcpyn(t, a, (int)(b - a) + 1); lstrcatA(t, "_REX\\"); lstrcatA(t, b); rexl_mark83(t, "SY", m, sizeof m);
    if (!m[0] || GetFileAttributesA(m) == 0xFFFFFFFFUL) return 0;
    n = (int)GetSystemDirectoryA(sd, sizeof sd); if (!n || n + lstrlenA(b) + 2 > MAX_PATH) return 0;
    if (sd[n - 1] != '\\') sd[n++] = '\\';
    lstrcpyA(sd + n, b); if (GetFileAttributesA(sd) == 0xFFFFFFFFUL) return 0;
    return MultiByteToWideChar(CP_ACP, 0, sd, -1, f, MAX_PATH) > 0;
}
/* the whole name of a module as the program knows it; its length, 0: no such module */
static int name227(HMODULE m, WCHAR *f)
{
    static struct { HMODULE m; WCHAR s[MAX_PATH], f[MAX_PATH]; } last[6]; static LONG busy; static int nextl;      /* (each folder's list of names would be read every time) */
    WCHAR s[NAME227]; const WCHAR *l; DWORD r; int i;
    if (GetVersion() & 0x80000000UL) {
        char a[MAX_PATH]; r = (GetModuleFileNameA)(m, a, sizeof a);
        if (!r || r >= sizeof a) return 0;
        r = (DWORD)MultiByteToWideChar(CP_ACP, 0, a, -1, f, NAME227) - 1;
        return shadow227(f) || system227(f) ? lstrlenW(f) : (int)r;
    }
    r = (GetModuleFileNameW)(m, s, NAME227);
    if (!r || r >= NAME227) return 0;
    s[r] = 0; f[0] = 0;
    if (!InterlockedExchange(&busy, 1)) {
        for (i = 0; i < 6; i++) if (last[i].s[0] && last[i].m == m && !lstrcmpW(last[i].s, s)) { lstrcpyW(f, last[i].f); break; }
        InterlockedExchange(&busy, 0);
        if (f[0]) return lstrlenW(f);
    }
    if (shadow227(s) || system227(s)) f[0] = 0;
    l = rexsh_lfn_long(s, f, NAME227);
    if (l != f) lstrcpyW(f, l ? l : s);
    r = (DWORD)lstrlenW(f);
    if (r < MAX_PATH && lstrlenW(s) < MAX_PATH && !InterlockedExchange(&busy, 1)) {
        i = nextl; nextl = (nextl + 1) % 6; last[i].m = m; lstrcpyW(last[i].s, s); lstrcpyW(last[i].f, f);
        InterlockedExchange(&busy, 0);
    }
    return (int)r;
}
REXAPI DWORD WINAPI rex_GetModuleFileNameW(HMODULE m, LPWSTR buf, DWORD n)
{
    WCHAR f[NAME227]; DWORD L = (DWORD)name227(m, f);
    if (!L) { SetLastError(ERROR_MOD_NOT_FOUND); return 0; }
    if (n > L) { memcpy(buf, f, (L + 1) * sizeof(WCHAR)); SetLastError(ERROR_SUCCESS); return L; }
    if (n) { memcpy(buf, f, (n - 1) * sizeof(WCHAR)); buf[n - 1] = 0; }
    SetLastError(ERROR_INSUFFICIENT_BUFFER);
    return n;
}
REXAPI DWORD WINAPI rex_GetModuleFileNameA(HMODULE m, LPSTR buf, DWORD n)
{
    WCHAR f[NAME227]; char a[NAME227 * 2]; int L = name227(m, f); typedef BOOL (WINAPI *AF)(void); AF ansi = (AF)rexl_proc("KERNEL32.DLL", "AreFileApisANSI");
    if (!L) { SetLastError(ERROR_MOD_NOT_FOUND); return 0; }
    L = WideCharToMultiByte(ansi && !ansi() ? CP_OEMCP : CP_ACP, 0, f, -1, a, sizeof a, NULL, NULL) - 1;
    if (L < 0) return 0;
    if (n > (DWORD)L) { memcpy(buf, a, (size_t)L + 1); SetLastError(ERROR_SUCCESS); return (DWORD)L; }
    if (n) { memcpy(buf, a, n - 1); buf[n - 1] = 0; }
    SetLastError(ERROR_INSUFFICIENT_BUFFER);
    return n;
}

/* ---- who is loaded ------------------------------------------------------- */
/* through REXCORE, which knows the DLLs RetroExtender put in another's place, long names and API sets */
static HMODULE loaded227(LPCWSTR name)
{
    typedef HMODULE (WINAPI *GH)(LPCWSTR); HMODULE c = GetModuleHandleA("REXCORE.DLL"); GH g = c ? (GH)GetProcAddress(c, "GetModuleHandleW") : NULL;
    if (g) return g(name);
    if (GetVersion() & 0x80000000UL) {
        char a[MAX_PATH]; if (!WideCharToMultiByte(CP_ACP, 0, name, -1, a, sizeof a, NULL, NULL)) return NULL;
        return GetModuleHandleA(a);
    }
    return (GetModuleHandleW)(name);
}
static BOOL is_module227(HMODULE m) { char a[MAX_PATH]; return m && (GetModuleFileNameA)(m, a, sizeof a) != 0; }
#if !defined(_WIN64)
typedef struct LDRE227 { LIST_ENTRY load, mem, init; PVOID base, entry; ULONG size; US227 full, name; ULONG flags; USHORT count, tls; } LDRE227;
#if defined(__WATCOMC__)
void *teb227_(void);
#pragma aux teb227_ = "mov eax, fs:[18h]" value [eax] modify exact [eax];
#define TEB227() teb227_()
#else
#define TEB227() ((void *)NtCurrentTeb())
#endif
/* the loader's own entry of a module (Windows NT; the same from NT 3.1 to XP as far as the count) */
static LDRE227 *entry227(HMODULE m)
{
    BYTE *peb, *ldr; LIST_ENTRY *h, *e; int i;
    if ((GetVersion() & 0x80000000UL) || LOBYTE(LOWORD(GetVersion())) > 5) return NULL;
    peb = *(BYTE **)((BYTE *)TEB227() + 0x30); if (!peb || (ldr = *(BYTE **)(peb + 0x0C)) == NULL) return NULL;
    h = (LIST_ENTRY *)(ldr + 0x0C);
    for (e = h->Flink, i = 0; e && e != h && i < 4096; e = e->Flink, i++) if (((LDRE227 *)e)->base == (PVOID)m) return (LDRE227 *)e;
    return NULL;
}
#endif
/* another entry point for a loaded DLL, in the loader's list only (shimapi208.c); what it was */
PVOID rexsh_entry_instead(HMODULE m, PVOID fn)
{
#if !defined(_WIN64)
    LDRE227 *d = m ? entry227(m) : NULL; PVOID was; if (!d || !d->entry) return NULL; was = d->entry; d->entry = fn; return was;
#else
    (void)m; (void)fn; return NULL;
#endif
}
/* one more reference, or (pin) as many as nobody gives back */
static BOOL hold227(HMODULE m, BOOL pin)
{
    char a[MAX_PATH]; HMODULE x; int i, n = 1; DWORD e = GetLastError();
#if !defined(_WIN64)
    if (pin) { LDRE227 *d = entry227(m); if (d) { d->count = 0xFFFF; return TRUE; } }
#endif
    if (pin) n = 64;
    if (!(GetModuleFileNameA)(m, a, sizeof a)) return FALSE;                              /* (its ANSI form works on every host; the name is the loader's own) */
    for (i = 0; i < n; i++) { x = (LoadLibraryA)(a); if (x != m) { if (x) FreeLibrary(x); break; } }
    SetLastError(e);
    return i > 0;
}
#define MH_PIN  1
#define MH_KEEP 2
#define MH_ADDR 4
REXAPI BOOL WINAPI rex_GetModuleHandleExW(DWORD fl, LPCWSTR name, HMODULE *out)
{
    typedef BOOL (WINAPI *P)(DWORD, LPCWSTR, HMODULE *); K227(P, "GetModuleHandleExW"); HMODULE m; DWORD e = GetLastError();
    if (!out) return no227(ERROR_INVALID_PARAMETER);
    *out = NULL;
    if ((fl & ~7UL) || (fl & (MH_PIN | MH_KEEP)) == (MH_PIN | MH_KEEP)) return no227(ERROR_INVALID_PARAMETER);
    if (f && (!name || (fl & MH_ADDR))) return f(fl, name, out);
    if (!name) m = GetModuleHandleA(NULL);
    else if (fl & MH_ADDR) {
        MEMORY_BASIC_INFORMATION i;
        m = VirtualQuery((LPCVOID)name, &i, sizeof i) && i.State == MEM_COMMIT ? (HMODULE)i.AllocationBase : NULL;
        if (!is_module227(m)) m = NULL;
    } else m = loaded227(name);
    if (!m) return no227(ERROR_MOD_NOT_FOUND);
    if (!(fl & MH_KEEP)) hold227(m, fl & MH_PIN);
    *out = m; SetLastError(e);
    return TRUE;
}
REXAPI BOOL WINAPI rex_GetModuleHandleExA(DWORD fl, LPCSTR name, HMODULE *out)
{
    WCHAR w[NAME227]; int i;
    if (!name || (fl & MH_ADDR) || !out) return rex_GetModuleHandleExW(fl, (LPCWSTR)name, out);
    if (!MultiByteToWideChar(CP_ACP, 0, name, -1, w, NAME227)) {                          /* longer than any module's */
        for (i = 0; i < NAME227 - 1; i++) w[i] = 'a';
        w[i] = 0;
    }
    return rex_GetModuleHandleExW(fl, w, out);
}
/* ---- the loader's names for it ------------------------------------------- */
REXAPI LONG WINAPI rex_LdrGetDllHandleEx(ULONG fl, LPCWSTR path, ULONG *chars, const US227 *n, HMODULE *out)
{
    typedef LONG (WINAPI *P)(ULONG, LPCWSTR, ULONG *, const US227 *, HMODULE *); N227(P, "LdrGetDllHandleEx"); WCHAR w[NAME227]; HMODULE m; int k; DWORD e = GetLastError();
    if (f) return f(fl, path, chars, n, out);
    if ((fl & ~7UL) || (fl & 3) == 3 || !n || (!out && !(fl & 2))) return ST_PARAM;
    k = n->n / (int)sizeof(WCHAR); if (k >= NAME227) return ST_NODLL;
    if (k) memcpy(w, n->s, (size_t)k * sizeof(WCHAR));
    w[k] = 0; m = k ? loaded227(w) : NULL; SetLastError(e);
    if (out) *out = m;
    if (!m) return ST_NODLL;
    if (!(fl & 1)) hold227(m, fl & 2);
    return 0;
}
REXAPI LONG WINAPI rex_LdrGetDllHandle(LPCWSTR path, ULONG *chars, const US227 *n, HMODULE *out)
{
    typedef LONG (WINAPI *P)(LPCWSTR, ULONG *, const US227 *, HMODULE *); N227(P, "LdrGetDllHandle");
    return f ? f(path, chars, n, out) : rex_LdrGetDllHandleEx(1, path, chars, n, out);
}
REXAPI LONG WINAPI rex_LdrAddRefDll(ULONG fl, HMODULE m)
{
    typedef LONG (WINAPI *P)(ULONG, HMODULE); N227(P, "LdrAddRefDll");
    if (f) return f(fl, m);
    return (fl & ~1UL) || !is_module227(m) || !hold227(m, fl & 1) ? ST_PARAM : 0;
}
REXAPI LONG WINAPI rex_LdrGetDllFullName(HMODULE m, US227 *o)
{
    typedef LONG (WINAPI *P)(HMODULE, US227 *); N227(P, "LdrGetDllFullName"); WCHAR w[NAME227]; int L, c;
    if (f) return f(m, o);
    L = name227(m ? m : GetModuleHandleA(NULL), w); if (!L) return ST_NODLL;
    L *= (int)sizeof(WCHAR); c = L < o->max ? L : o->max;
    memcpy(o->s, w, (size_t)c); o->n = (USHORT)c;
    if (c + (int)sizeof(WCHAR) <= o->max) o->s[c / sizeof(WCHAR)] = 0;
    return o->max < L + (int)sizeof(WCHAR) ? (LONG)0xC0000023L : 0;
}
/* ---- API sets ------------------------------------------------------------ */
/* n: the name, k its length.  *dll: it has something behind the version (".dll").  0: a name of no set; 1: a
 * set RetroExtender has somebody for; 2: such a set, of a version nobody has */
static int set227(const WCHAR *n, int k, int *dll)
{
    char a[80]; int i, d, p;
    *dll = 0;
    if (k > 74 || k < 5) return 0;
    for (i = 0; i < k; i++) a[i] = (char)(n[i] >= 'A' && n[i] <= 'Z' ? n[i] + 32 : n[i] < 128 ? n[i] : '?');
    a[i] = 0;
    for (i = 0; a[i] && a[i] != '.'; i++) ;
    *dll = a[i] != 0;
    /* ...-l1-1-0 */
    for (p = i, d = 0; p > 0 && ((a[p - 1] >= '0' && a[p - 1] <= '9') || a[p - 1] == '-'); p--) if (a[p - 1] == '-') d++;
    if (p < 2 || a[p - 1] != 'l' || a[p - 2] != '-' || d != 2) return 0;
    lstrcpyA(a + i, ".dll");
    if (!rex_set_host(a)) return 0;
    return a[i - 1] >= '9' || a[i - 2] != '-' ? 2 : 1;
}
static int api227(const WCHAR *n, int k) { return k >= 4 && (n[0] | 32) >= 'a' && (((n[0] | 32) == 'a' && (n[1] | 32) == 'p' && (n[2] | 32) == 'i') || ((n[0] | 32) == 'e' && (n[1] | 32) == 'x' && (n[2] | 32) == 't')) && n[3] == '-'; }
REXAPI LONG WINAPI rex_ApiSetQueryApiSetPresence(const US227 *n, BOOLEAN *yes)
{
    typedef LONG (WINAPI *P)(const US227 *, BOOLEAN *); N227(P, "ApiSetQueryApiSetPresence"); int d;
    if (f) return f(n, yes);
    if (!n || !yes) return ST_PARAM;
    *yes = (BOOLEAN)(set227(n->s, n->n / 2, &d) != 0);
    return 0;
}
REXAPI LONG WINAPI rex_ApiSetQueryApiSetPresenceEx(const US227 *n, BOOLEAN *known, BOOLEAN *yes)
{
    typedef LONG (WINAPI *P)(const US227 *, BOOLEAN *, BOOLEAN *); N227(P, "ApiSetQueryApiSetPresenceEx"); int r, d;
    if (f) return f(n, known, yes);
    if (!n || !known || !yes || !api227(n->s, n->n / 2)) return ST_PARAM;
    for (d = 0; d < n->n / 2; d++) if (n->s[d] == '.') return ST_PARAM;
    r = set227(n->s, n->n / 2, &d);
    *known = *yes = (BOOLEAN)(r == 1);
    return 0;
}
REXAPI BOOL WINAPI rex_IsApiSetImplemented(LPCSTR n)
{
    typedef BOOL (WINAPI *P)(LPCSTR); P f = (P)rexl_proc("KERNELBASE.DLL", "IsApiSetImplemented"); WCHAR w[80]; int k = n ? lstrlenA(n) : 0, d;
    if (f) return f(n);
    if (!k || k > 74) return FALSE;
    for (d = 0; d <= k; d++) w[d] = (WCHAR)(BYTE)n[d];
    return set227(w, k, &d) == 1 && !d;
}
