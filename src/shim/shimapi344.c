/*
 * shimapi344.c - RetroExtender shim, batch 344: private namespaces for kernel objects
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows Vista keeps objects of programs that trust each other apart from
 * all others: a boundary descriptor (a name and the accounts a program has to
 * run under) says which namespace is meant, CreatePrivateNamespace makes it,
 * OpenPrivateNamespace finds it, and "alias\name" is an object in it - the
 * alias is each process's own word for it.  .NET 4 keeps what debuggers and
 * the performance monitor read there and ends with "CLR error: 80070078"
 * without it (measured on Windows NT 3.1).
 *
 * Here a namespace is a mutex with a name made from the boundary (128 bits of
 * a hash over its name and accounts), held as long as a handle of it is open:
 * whoever asks for the same boundary finds the same one, a second creator
 * gets ERROR_ALREADY_EXISTS.  The objects in it get that name in front; the
 * functions that take an object's name ask rexsh_objname_w / _a (shimapi96.c),
 * which look the alias up here.
 *
 * PRIVATE_NAMESPACE_FLAG_DESTROY: the namespace goes with its last handle,
 * not at once - there is no way to take a mutex's name away while another
 * process holds it.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#define REXAPI

#define SIG344 0x44425852UL                                                           /* "RXBD" */
#define SIDS344 32
typedef struct { DWORD sig; int nsid; WCHAR name[260]; BYTE sid[SIDS344][68]; } BD344;
typedef struct NS344 { struct NS344 *next; HANDLE h; int alen; WCHAR alias[MAX_PATH]; WCHAR tag[40]; } NS344;
static NS344 *g_ns344; static CRITICAL_SECTION g_cs344; static LONG g_i344;
static BOOL no344(DWORD e) { SetLastError(e); return FALSE; }
static WCHAR up344(WCHAR c) { return c >= 'a' && c <= 'z' ? (WCHAR)(c - 32) : c; }
static BD344 *bd344(HANDLE h) { BD344 *b = (BD344 *)h; return h && !IsBadReadPtr(b, sizeof *b) && b->sig == SIG344 ? b : NULL; }

REXAPI HANDLE WINAPI rex_CreateBoundaryDescriptorW(LPCWSTR name, ULONG fl)
{
    typedef HANDLE (WINAPI *P)(LPCWSTR, ULONG); P f = (P)rexl_proc("KERNEL32.DLL", "CreateBoundaryDescriptorW"); BD344 *b; int i;
    if (f) return f(name, fl);
    if (!name || !*name || (fl & ~1UL)) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    b = (BD344 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *b); if (!b) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    for (i = 0; name[i] && i < 259; i++) b->name[i] = name[i];
    if (name[i]) { HeapFree(GetProcessHeap(), 0, b); SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    b->sig = SIG344;
    return (HANDLE)b;
}
REXAPI HANDLE WINAPI rex_CreateBoundaryDescriptorA(LPCSTR name, ULONG fl)
{
    WCHAR w[260];
    if (!name || !MultiByteToWideChar(CP_ACP, 0, name, -1, w, 260)) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    return rex_CreateBoundaryDescriptorW(w, fl);
}
static DWORD sidlen344(PSID s) { const BYTE *p = (const BYTE *)s; return !p || IsBadReadPtr(p, 8) || p[0] != 1 || p[1] > 15 || IsBadReadPtr(p, 8 + 4 * p[1]) ? 0 : 8 + 4UL * p[1]; }
REXAPI BOOL WINAPI rex_AddSIDToBoundaryDescriptor(HANDLE *h, PSID sid)
{
    typedef BOOL (WINAPI *P)(HANDLE *, PSID); P f = (P)rexl_proc("KERNEL32.DLL", "AddSIDToBoundaryDescriptor"); BD344 *b; DWORD n;
    if (f) return f(h, sid);
    if (!h || (b = bd344(*h)) == NULL || (n = sidlen344(sid)) == 0) return no344(ERROR_INVALID_PARAMETER);
    if (b->nsid == SIDS344) return no344(ERROR_NOT_ENOUGH_MEMORY);
    memcpy(b->sid[b->nsid++], sid, n);
    return TRUE;
}
/* (a level of trust before Windows Vista: no account has one; it only tells one boundary from another) */
REXAPI BOOL WINAPI rex_AddIntegrityLabelToBoundaryDescriptor(HANDLE *h, PSID sid)
{
    typedef BOOL (WINAPI *P)(HANDLE *, PSID); P f = (P)rexl_proc("KERNEL32.DLL", "AddIntegrityLabelToBoundaryDescriptor"); const BYTE *s = (const BYTE *)sid;
    if (f) return f(h, sid);
    if (!sidlen344(sid) || s[7] != 16) return no344(ERROR_INVALID_PARAMETER);              /* S-1-16-... */
    return rex_AddSIDToBoundaryDescriptor(h, sid);
}
REXAPI void WINAPI rex_DeleteBoundaryDescriptor(HANDLE h)
{
    typedef void (WINAPI *P)(HANDLE); P f = (P)rexl_proc("KERNEL32.DLL", "DeleteBoundaryDescriptor"); BD344 *b;
    if (f) { f(h); return; }
    if ((b = bd344(h)) != NULL) { b->sig = 0; HeapFree(GetProcessHeap(), 0, b); }
}

/* the caller has to run under every account of the boundary */
BOOL WINAPI rex_CheckTokenMembership(HANDLE t, PSID sid, PBOOL is);
static BOOL inside344(const BD344 *b)
{
    int i; BOOL is;
    if (GetVersion() & 0x80000000UL) return TRUE;                                         /* Windows 9x has no accounts */
    for (i = 0; i < b->nsid; i++) {
        if (b->sid[i][7] == 16) continue;
        is = FALSE;
        if (!rex_CheckTokenMembership(NULL, (PSID)b->sid[i], &is) || !is) return FALSE;
    }
    return TRUE;
}
static void tag344(const BD344 *b, WCHAR *t)
{
    static const DWORD seed[4] = { 2166136261UL, 0x9E3779B9UL, 0x6A09E667UL, 0xBB67AE85UL }; DWORD h, k; int j, i, n; char a[40]; const BYTE *p = (const BYTE *)b->name;
    lstrcpyA(a, "REXNS_");
    for (j = 0; j < 4; j++) {
        h = seed[j]; for (i = 0; b->name[i]; i++) ; n = i * 2;
        for (i = 0; i < n; i++) h = (h ^ p[i]) * 16777619UL + j;
        for (k = 0; k < (DWORD)b->nsid; k++) { h = (h ^ 0x100UL) * 16777619UL; for (i = 0; i < 8 + 4 * b->sid[k][1]; i++) h = (h ^ b->sid[k][i]) * 16777619UL + j; }
        h ^= h >> 15; h *= 0x85EBCA6BUL; h ^= h >> 13;
        wsprintfA(a + lstrlenA(a), "%08lX", h);
    }
    for (i = 0; (t[i] = (WCHAR)a[i]) != 0; i++) ;
}
static HANDLE ns344(LPSECURITY_ATTRIBUTES sa, HANDLE bd, LPCWSTR alias, int make)
{
    BD344 *b = bd344(bd); NS344 *n, *q; int i; HANDLE h; DWORD e; char ta[40];
    if (!b || !alias || !*alias) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    for (i = 0; alias[i]; i++) if (alias[i] == '\\' || i == MAX_PATH - 1) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    if (!inside344(b)) { SetLastError(ERROR_ACCESS_DENIED); return NULL; }
    n = (NS344 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *n); if (!n) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    for (n->alen = 0; alias[n->alen]; n->alen++) n->alias[n->alen] = alias[n->alen];
    tag344(b, n->tag); for (i = 0; (ta[i] = (char)n->tag[i]) != 0; i++) ;
    rexl_cs_once(&g_i344, &g_cs344); EnterCriticalSection(&g_cs344);
    for (q = g_ns344; q; q = q->next) { for (i = 0; i < n->alen && up344(q->alias[i]) == up344(n->alias[i]); i++) ; if (i == n->alen && q->alen == i) break; }
    h = NULL; e = ERROR_ALREADY_EXISTS;                                                   /* (this process's word for another one) */
    if (!q) {
        if (make) {
            SetLastError(0); h = CreateMutexA(sa, FALSE, ta); e = GetLastError();
            if (h && e == ERROR_ALREADY_EXISTS) { CloseHandle(h); h = NULL; }
            else if (!h && e == ERROR_ACCESS_DENIED) e = ERROR_ALREADY_EXISTS;            /* (it is there, another account's) */
        } else if ((h = OpenMutexA(SYNCHRONIZE, FALSE, ta)) == NULL) { e = GetLastError(); if (e == ERROR_FILE_NOT_FOUND || e == ERROR_INVALID_NAME) e = ERROR_PATH_NOT_FOUND; }
    }
    if (h) { n->h = h; n->next = g_ns344; g_ns344 = n; }
    LeaveCriticalSection(&g_cs344);
    if (!h) { HeapFree(GetProcessHeap(), 0, n); SetLastError(e); }
    return h;
}
REXAPI HANDLE WINAPI rex_CreatePrivateNamespaceW(LPSECURITY_ATTRIBUTES sa, LPVOID bd, LPCWSTR alias)
{
    typedef HANDLE (WINAPI *P)(LPSECURITY_ATTRIBUTES, LPVOID, LPCWSTR); P f = (P)rexl_proc("KERNEL32.DLL", "CreatePrivateNamespaceW");
    return f ? f(sa, bd, alias) : ns344(sa, (HANDLE)bd, alias, 1);
}
REXAPI HANDLE WINAPI rex_OpenPrivateNamespaceW(LPVOID bd, LPCWSTR alias)
{
    typedef HANDLE (WINAPI *P)(LPVOID, LPCWSTR); P f = (P)rexl_proc("KERNEL32.DLL", "OpenPrivateNamespaceW");
    return f ? f(bd, alias) : ns344(NULL, (HANDLE)bd, alias, 0);
}
REXAPI HANDLE WINAPI rex_CreatePrivateNamespaceA(LPSECURITY_ATTRIBUTES sa, LPVOID bd, LPCSTR alias)
{
    WCHAR w[MAX_PATH];
    if (!alias || !MultiByteToWideChar(CP_ACP, 0, alias, -1, w, MAX_PATH)) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    return rex_CreatePrivateNamespaceW(sa, bd, w);
}
REXAPI HANDLE WINAPI rex_OpenPrivateNamespaceA(LPVOID bd, LPCSTR alias)
{
    WCHAR w[MAX_PATH];
    if (!alias || !MultiByteToWideChar(CP_ACP, 0, alias, -1, w, MAX_PATH)) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    return rex_OpenPrivateNamespaceW(bd, w);
}
REXAPI BOOLEAN WINAPI rex_ClosePrivateNamespace(HANDLE h, ULONG fl)
{
    typedef BOOLEAN (WINAPI *P)(HANDLE, ULONG); P f = (P)rexl_proc("KERNEL32.DLL", "ClosePrivateNamespace"); NS344 **p, *n = NULL;
    if (f) return f(h, fl);
    rexl_cs_once(&g_i344, &g_cs344); EnterCriticalSection(&g_cs344);
    for (p = &g_ns344; *p; p = &(*p)->next) if ((*p)->h == h) { n = *p; *p = n->next; break; }
    LeaveCriticalSection(&g_cs344);
    if (!n) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    CloseHandle(h); HeapFree(GetProcessHeap(), 0, n);
    return TRUE;
}
/* "alias\name" -> the object's real name, NULL: no alias of this process.  (The buffers go round: a call uses its name at once.) */
LPCWSTR rexsh_nsname(LPCWSTR name)
{
    static WCHAR ring[16][MAX_PATH + 48]; static int at; NS344 *n; WCHAR *o; int i, k;
    if (!g_ns344) return NULL;
    EnterCriticalSection(&g_cs344);
    for (n = g_ns344; n; n = n->next) { for (i = 0; i < n->alen && up344(name[i]) == up344(n->alias[i]); i++) ; if (i == n->alen && name[i] == '\\') break; }
    if (n) {
        o = ring[at++ & 15];
        for (k = 0; n->tag[k]; k++) o[k] = n->tag[k];
        o[k++] = '_'; name += n->alen + 1;
        for (i = 0; name[i] && i < MAX_PATH; i++) o[k++] = name[i];
        o[k] = 0;
    } else o = NULL;
    LeaveCriticalSection(&g_cs344);
    return o;
}
LPCSTR rexsh_nsname_a(LPCSTR name)
{
    static char ring[16][MAX_PATH * 2 + 48]; static int at; WCHAR w[MAX_PATH + 1]; LPCWSTR r; char *o;
    if (!g_ns344 || !MultiByteToWideChar(CP_ACP, 0, name, -1, w, MAX_PATH + 1) || (r = rexsh_nsname(w)) == NULL) return NULL;
    EnterCriticalSection(&g_cs344); o = ring[at++ & 15]; LeaveCriticalSection(&g_cs344);
    return WideCharToMultiByte(CP_ACP, 0, r, -1, o, sizeof ring[0], NULL, NULL) ? o : NULL;
}
/* for REXUNI (Windows 9x): an object's name as rexsh_objname_w gives it */
LPCWSTR rexsh_objname_w(LPCWSTR n);
REXAPI LPCWSTR WINAPI rex_RexObjName(LPCWSTR n) { return rexsh_objname_w(n); }
