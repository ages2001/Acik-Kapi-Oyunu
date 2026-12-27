/*
 * wdbg.c - Wine's debug channels in the DLLs tools/mkwine.sh builds
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The same as in REXNET.DLL (src/net/compat/wine/debug.h): ERR, FIXME and
 * WARN go to the file REX_TRACE names, one line each, TRACE only in a DLL
 * built with RN_TRACE=1 and REX_WINETRACE set (to a file's name: while that
 * file is there, for one step of a long run).  Without REX_TRACE nothing is
 * formatted.  Linked into every such DLL, with the entry point that sets it up.
 */
#include <stdarg.h>
#include <stdio.h>
#include <windef.h>
#include <winbase.h>
#include <winuser.h>
#include "wine/debug.h"

#ifndef WDLL
#define WDLL "WINE"
#endif
int rn_dbg_level;
static char g_file[MAX_PATH], g_on[MAX_PATH];

int rn_dbg_printf(int cls, const char *chan, const char *func, const char *fmt, ...)
{
    static const char *const C[] = { "", "warn ", "fixme ", "err " };
    char b[1200]; va_list ap; int n, k; HANDLE h; DWORD w, e = GetLastError();
    if (!g_file[0] || (!cls && g_on[0] && GetFileAttributesA(g_on) == INVALID_FILE_ATTRIBUTES)) return 0;
    n = wsprintfA(b, "[%lu pid %lu] " WDLL " %s%s:%s ", GetTickCount(), GetCurrentProcessId(), C[cls & 3], chan, func);
    va_start(ap, fmt); k = _vsnprintf(b + n, sizeof b - n - 3, fmt, ap); va_end(ap);
    n = k < 0 ? (int)sizeof b - 3 : n + k;
    while (n > 0 && (b[n - 1] == '\n' || b[n - 1] == '\r')) n--;
    b[n++] = '\r'; b[n++] = '\n';
    h = CreateFileA(g_file, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) { SetFilePointer(h, 0, NULL, FILE_END); WriteFile(h, b, n, &w, NULL); CloseHandle(h); }
    SetLastError(e);
    return n;
}
static char *ring(void) { static char b[16][300]; static LONG i; return b[(ULONG)InterlockedIncrement(&i) & 15]; }
const char *rn_dbg_sprintf(const char *f, ...)
{ char *b = ring(); va_list ap; va_start(ap, f); if (_vsnprintf(b, 299, f, ap) < 0) b[299] = 0; va_end(ap); return b; }
const char *rn_dbgstr_an(const char *s, int n)
{
    char *b, *o;
    if (!s) return "(null)";
    if (IsBadReadPtr(s, 1)) return "(bad)";
    b = o = ring(); *o++ = '"';
    for (; (n < 0 ? *s : n > 0) && o < b + 290; s++, n--) *o++ = *s >= 32 ? *s : '.';
    *o++ = '"'; *o = 0;
    return b;
}
const char *rn_dbgstr_wn(const WCHAR *s, int n)
{
    char *b, *o;
    if (!s) return "(null)";
    if (!((ULONG_PTR)s >> 16)) return rn_dbg_sprintf("#%04x", (unsigned)(ULONG_PTR)s);
    if (IsBadReadPtr(s, 2)) return "(bad)";
    b = o = ring(); *o++ = 'L'; *o++ = '"';
    for (; (n < 0 ? *s : n > 0) && o < b + 290; s++, n--) *o++ = *s >= 32 && *s < 127 ? (char)*s : *s < 32 ? '.' : '?';
    *o++ = '"'; *o = 0;
    return b;
}
const char *rn_dbgstr_guid(const GUID *g)
{
    if (!g) return "(null)";
    return rn_dbg_sprintf("{%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x}", g->Data1, g->Data2, g->Data3, g->Data4[0], g->Data4[1],
                          g->Data4[2], g->Data4[3], g->Data4[4], g->Data4[5], g->Data4[6], g->Data4[7]);
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD why, LPVOID r);
BOOL WINAPI wine_entry(HINSTANCE inst, DWORD why, LPVOID r)
{
    if (why == DLL_PROCESS_ATTACH) {
        DWORD n = GetEnvironmentVariableA("REX_TRACE", g_file, sizeof g_file); char t[MAX_PATH];
        if (!n || n >= sizeof g_file) g_file[0] = 0;
        else rn_dbg_level = GetEnvironmentVariableA("REX_WINETRACE", t, sizeof t) ? 2 : 1;
        if (rn_dbg_level == 2 && t[0] && t[1] == ':') lstrcpyA(g_on, t);
    }
    return DllMain(inst, why, r);
}
