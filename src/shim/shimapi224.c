/*
 * shimapi224.c - RetroExtender shim, batch 224: told when a DLL comes or goes
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   ntdll  LdrRegisterDllNotification LdrUnregisterDllNotification   (Windows Vista)
 *
 * Chromium keeps its list of modules that way (its about:conflicts page, the
 * check for DLLs that do not belong to it).  An older loader tells nobody.
 * REXCORE, which every LoadLibrary and FreeLibrary of a prepared program goes
 * through, asks here after each (RexDllsChanged); with somebody registered the
 * modules of the process are listed and compared with those known before.  The
 * call comes after the DLL's own start and not before it, which only shows to
 * a program that wants to change the DLL.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif

typedef struct { USHORT n, max; const WCHAR *s; } US224;
typedef struct { ULONG flags; const US224 *full, *base; PVOID at; ULONG size; } DATA224;
typedef void (CALLBACK *FN224)(ULONG why, const DATA224 *d, PVOID ctx);
typedef struct CB224 { struct CB224 *next; FN224 fn; PVOID ctx; } CB224;
typedef struct { DWORD dwSize, id, pid, g, p; BYTE *base; DWORD size; HMODULE h; WCHAR name[256], path[MAX_PATH]; } ME224;       /* MODULEENTRY32W */
typedef struct { BYTE *at; DWORD size; int seen; WCHAR path[MAX_PATH]; } MOD224;
HANDLE WINAPI rex_CreateToolhelp32Snapshot(DWORD fl, DWORD pid);                       /* shimapi29.c */
BOOL WINAPI rex_Module32FirstW(HANDLE s, void *me); BOOL WINAPI rex_Module32NextW(HANDLE s, void *me);
DWORD WINAPI rex_GetCurrentProcessId(void);                                             /* shimapi.c */

static CB224 *g_cb224; static MOD224 *g_mod224; static int g_nmod224, g_cap224, g_busy224; static CRITICAL_SECTION g_cs224; static LONG g_i224;
static void tell224(ULONG why, MOD224 *m)
{
    US224 f, b; DATA224 d; const WCHAR *p; CB224 *c, *n;
    f.s = m->path; f.n = (USHORT)(lstrlenW(m->path) * sizeof(WCHAR)); f.max = (USHORT)(f.n + sizeof(WCHAR));
    for (b.s = p = m->path; *p; p++) if (*p == '\\') b.s = p + 1;
    b.n = (USHORT)(lstrlenW(b.s) * sizeof(WCHAR)); b.max = (USHORT)(b.n + sizeof(WCHAR));
    d.flags = 0; d.full = &f; d.base = &b; d.at = m->at; d.size = m->size;
    for (c = g_cb224; c; c = n) { n = c->next; c->fn(why, &d, c->ctx); }
}
/* the modules now, compared with those known; quiet: only take them down */
static void look224(int quiet)
{
    ME224 e; HANDLE s; BOOL ok; int i;
    s = rex_CreateToolhelp32Snapshot(8 /* TH32CS_SNAPMODULE */, rex_GetCurrentProcessId()); if (s == INVALID_HANDLE_VALUE || !s) return;
    for (i = 0; i < g_nmod224; i++) g_mod224[i].seen = 0;
    memset(&e, 0, sizeof e); e.dwSize = sizeof e;
    for (ok = rex_Module32FirstW(s, &e); ok; ok = rex_Module32NextW(s, &e)) {
        for (i = 0; i < g_nmod224 && g_mod224[i].at != e.base; i++) ;
        if (i < g_nmod224) { g_mod224[i].seen = 1; continue; }
        if (g_nmod224 == g_cap224) {
            int c = g_cap224 ? g_cap224 * 2 : 64; MOD224 *n = (MOD224 *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)c * sizeof *n);
            if (!n) break;
            if (g_mod224) { memcpy(n, g_mod224, (size_t)g_nmod224 * sizeof *n); HeapFree(GetProcessHeap(), 0, g_mod224); }
            g_mod224 = n; g_cap224 = c;
        }
        i = g_nmod224++; g_mod224[i].at = e.base; g_mod224[i].size = e.size; g_mod224[i].seen = 1; lstrcpyW(g_mod224[i].path, e.path);
        if (!quiet) tell224(1, &g_mod224[i]);                                /* LDR_DLL_NOTIFICATION_REASON_LOADED */
    }
    CloseHandle(s);
    for (i = 0; i < g_nmod224; i++) if (!g_mod224[i].seen) { MOD224 m = g_mod224[i]; g_mod224[i--] = g_mod224[--g_nmod224]; if (!quiet) tell224(2, &m); }
}
REXAPI void WINAPI rex_RexDllsChanged(void)
{
    DWORD e;
    if (!g_cb224) return;
    e = GetLastError(); rexl_cs_once(&g_i224, &g_cs224); EnterCriticalSection(&g_cs224);
    if (g_cb224 && !g_busy224) { g_busy224 = 1; look224(0); g_busy224 = 0; }                  /* (a call that loads a DLL itself: told with the next one) */
    LeaveCriticalSection(&g_cs224); SetLastError(e);
}
REXAPI LONG WINAPI rex_LdrRegisterDllNotification(ULONG flags, FN224 fn, PVOID ctx, PVOID *cookie)
{
    typedef LONG (WINAPI *P)(ULONG, FN224, PVOID, PVOID *); P f = (P)rexl_proc("NTDLL.DLL", "LdrRegisterDllNotification"); CB224 *c, **p;
    if (f) return f(flags, fn, ctx, cookie);
    if (flags || !fn || !cookie) return (LONG)0xC000000DL;
    c = (CB224 *)HeapAlloc(GetProcessHeap(), 0, sizeof *c); if (!c) return (LONG)0xC0000017L;
    c->next = NULL; c->fn = fn; c->ctx = ctx;
    rexl_cs_once(&g_i224, &g_cs224); EnterCriticalSection(&g_cs224);
    if (!g_cb224) look224(1);
    for (p = &g_cb224; *p; p = &(*p)->next) ;
    *p = c; *cookie = c;
    LeaveCriticalSection(&g_cs224);
    return 0;
}
REXAPI LONG WINAPI rex_LdrUnregisterDllNotification(PVOID cookie)
{
    typedef LONG (WINAPI *P)(PVOID); P f = (P)rexl_proc("NTDLL.DLL", "LdrUnregisterDllNotification"); CB224 *c, **p;
    if (f) return f(cookie);
    rexl_cs_once(&g_i224, &g_cs224); EnterCriticalSection(&g_cs224);
    for (p = &g_cb224; (c = *p) != NULL && c != (CB224 *)cookie; p = &c->next) ;
    if (c) *p = c->next;
    LeaveCriticalSection(&g_cs224);
    if (!c) return (LONG)0xC0000135L;                                        /* STATUS_DLL_NOT_FOUND */
    HeapFree(GetProcessHeap(), 0, c);
    return 0;
}
