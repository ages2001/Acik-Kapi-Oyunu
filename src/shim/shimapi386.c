/*
 * shimapi386.c - RetroExtender shim, batch 386: a folder's list shows prepared
 *                programs as they were (NT 4.0, 2000, XP)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * REXLDR prepares programs and DLLs in place; the original is kept in the
 * folder _REX beside them.  Who asks for the size, the time or the content of
 * such a file is given the original's (shimapi11.c, shimapi167.c); the same has
 * to stand in the list of its folder.  Steam's client compares that list with
 * the one of its packages at each start (measured on XP: it "repaired" itself
 * for ever).  NT 3.x's functions are REXSHIM's anyway (shimapi26.c).
 *
 * Only a search in a folder that has a _REX is looked at: its handle is kept
 * here with the folder's name until it is closed.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#undef FindFirstFileW                   /* the system's own here (shimhost.h) */
#undef FindFirstFileA
#undef FindNextFileW
#undef FindNextFileA
#undef FindClose
#undef GetFileAttributesW

#define REXAPI
int rexsh_was(LPCWSTR f, WIN32_FIND_DATAW *o);                          /* shimapi11.c: the original's entry */
HANDLE WINAPI rex_FindFirstFileW(LPCWSTR, LPWIN32_FIND_DATAW); HANDLE WINAPI rex_FindFirstFileA(LPCSTR, LPWIN32_FIND_DATAA);      /* shimapi26.c: NT 4.0 and older, 9x */
BOOL WINAPI rex_FindNextFileW(HANDLE, LPWIN32_FIND_DATAW); BOOL WINAPI rex_FindNextFileA(HANDLE, LPWIN32_FIND_DATAA); BOOL WINAPI rex_FindClose(HANDLE);

#define NF386 64
static struct { HANDLE h; WCHAR *dir; } g_f[NF386]; static LONG g_n, g_lk; static int g_at;
static void lk386(void) { while (InterlockedExchange(&g_lk, 1)) Sleep(1); }
static void ul386(void) { InterlockedExchange(&g_lk, 0); }
static int major386(void) { DWORD v = GetVersion(); return v & 0x80000000UL ? 0 : LOBYTE(LOWORD(v)); }

/* the original's size and time into an entry of the folder dir ("C:\X\") */
static void own386(const WCHAR *dir, const WCHAR *name, DWORD at, DWORD *hi, DWORD *lo, FILETIME *t)
{
    WCHAR p[MAX_PATH * 2]; WIN32_FIND_DATAW o; int n = lstrlenW(dir);
    if ((at & FILE_ATTRIBUTE_DIRECTORY) || n + lstrlenW(name) >= MAX_PATH) return;
    lstrcpyW(p, dir); lstrcpyW(p + n, name);
    if (rexsh_was(p, &o)) { *hi = o.nFileSizeHigh; *lo = o.nFileSizeLow; *t = o.ftLastWriteTime; }
}
/* a search for f was begun: h and its first entry */
static void begun386(HANDLE h, LPCWSTR f, WCHAR *dir, int cap)
{
    WCHAR r[MAX_PATH * 2]; int i, k = 0, j; DWORD a, e; WCHAR *d;
    dir[0] = 0;
    if (h == INVALID_HANDLE_VALUE || !f) return;
    if (f[0] == '\\' && f[1] == '\\' && f[2] == '?' && f[3] == '\\' && f[4] && f[5] == ':') f += 4;
    for (i = 0; f[i]; i++) if (f[i] == '\\' || f[i] == '/' || f[i] == ':') k = i + 1;
    if (k + 8 >= cap || k + 8 >= MAX_PATH) return;
    memcpy(r, f, (size_t)k * sizeof(WCHAR)); r[k] = '_'; r[k + 1] = 'R'; r[k + 2] = 'E'; r[k + 3] = 'X'; r[k + 4] = 0;
    e = GetLastError(); a = GetFileAttributesW(r); SetLastError(e);
    if (a == 0xFFFFFFFFUL || !(a & FILE_ATTRIBUTE_DIRECTORY)) return;
    r[k] = 0; lstrcpyW(dir, k ? r : L".\\");
    if ((d = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (size_t)(lstrlenW(dir) + 1) * sizeof(WCHAR))) == NULL) return;
    lstrcpyW(d, dir);
    lk386();
    for (j = 0; j < NF386 && g_f[j].h && g_f[j].h != h; j++) ;
    if (j == NF386) { j = g_at; g_at = (g_at + 1) % NF386; }             /* (more searches at once than that: the oldest goes without) */
    if (g_f[j].h) HeapFree(GetProcessHeap(), 0, g_f[j].dir); else g_n++;
    g_f[j].h = h; g_f[j].dir = d;
    ul386();
}
static int dir386(HANDLE h, WCHAR *dir)                                  /* 1: the folder this search is in */
{
    int j, r = 0;
    if (!g_n) return 0;
    lk386(); for (j = 0; j < NF386 && !r; j++) if (g_f[j].h == h) { lstrcpyW(dir, g_f[j].dir) /* (shorter than MAX_PATH: begun386) */; r = 1; } ul386();
    return r;
}
/* for FindFirstFileEx (shimapi11.c, shimapi12.c) and the functions below */
void rexsh_find_begun_w(HANDLE h, LPCWSTR f, WIN32_FIND_DATAW *d)
{
    WCHAR dir[MAX_PATH]; int m = major386();
    if (m < 4 || m > 5) return;
    begun386(h, f, dir, MAX_PATH);
    if (dir[0] && d) own386(dir, d->cFileName, d->dwFileAttributes, &d->nFileSizeHigh, &d->nFileSizeLow, &d->ftLastWriteTime);
}
static void entry386(const WCHAR *dir, WIN32_FIND_DATAA *d)
{
    WCHAR n[MAX_PATH];
    if (d && MultiByteToWideChar(CP_ACP, 0, d->cFileName, -1, n, MAX_PATH)) own386(dir, n, d->dwFileAttributes, &d->nFileSizeHigh, &d->nFileSizeLow, &d->ftLastWriteTime);
}
void rexsh_find_begun_a(HANDLE h, LPCSTR f, WIN32_FIND_DATAA *d)
{
    WCHAR dir[MAX_PATH], w[MAX_PATH]; int m = major386();
    if (m < 4 || m > 5 || !f || !MultiByteToWideChar(CP_ACP, 0, f, -1, w, MAX_PATH)) return;
    begun386(h, w, dir, MAX_PATH);
    if (dir[0]) entry386(dir, d);
}
REXAPI HANDLE WINAPI rexd_FindFirstFileW(LPCWSTR f, LPWIN32_FIND_DATAW d) { HANDLE h = major386() == 5 ? FindFirstFileW(f, d) : rex_FindFirstFileW(f, d); rexsh_find_begun_w(h, f, d); return h; }
REXAPI HANDLE WINAPI rexd_FindFirstFileA(LPCSTR f, LPWIN32_FIND_DATAA d) { HANDLE h = major386() == 5 ? FindFirstFileA(f, d) : rex_FindFirstFileA(f, d); rexsh_find_begun_a(h, f, d); return h; }
REXAPI BOOL WINAPI rexd_FindNextFileW(HANDLE h, LPWIN32_FIND_DATAW d)
{
    WCHAR dir[MAX_PATH]; BOOL r = major386() == 5 ? FindNextFileW(h, d) : rex_FindNextFileW(h, d);
    if (r && d && dir386(h, dir)) own386(dir, d->cFileName, d->dwFileAttributes, &d->nFileSizeHigh, &d->nFileSizeLow, &d->ftLastWriteTime);
    return r;
}
REXAPI BOOL WINAPI rexd_FindNextFileA(HANDLE h, LPWIN32_FIND_DATAA d)
{
    WCHAR dir[MAX_PATH]; BOOL r = major386() == 5 ? FindNextFileA(h, d) : rex_FindNextFileA(h, d);
    if (r && dir386(h, dir)) entry386(dir, d);
    return r;
}
REXAPI BOOL WINAPI rexd_FindClose(HANDLE h)
{
    int j;
    if (g_n) {
        lk386();
        for (j = 0; j < NF386; j++) if (g_f[j].h && g_f[j].h == h) { HeapFree(GetProcessHeap(), 0, g_f[j].dir); g_f[j].h = NULL; g_f[j].dir = NULL; g_n--; }
        ul386();
    }
    return major386() == 5 ? FindClose(h) : rex_FindClose(h);
}
