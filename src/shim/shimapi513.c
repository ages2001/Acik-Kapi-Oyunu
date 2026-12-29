/*
 * shimapi513.c - RetroExtender shim, batch 513: UTF-8 as the code page of a
 *                console's output
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * SetConsoleOutputCP(65001) fails on Windows NT 3.x, which has no such code
 * page.  Programs of today write UTF-8 with WriteFile all the same, and every
 * letter outside ASCII came out as two or three of the console's own (seen
 * with PHP 8.6 on NT 3.51).  Here the call is remembered for the process, and
 * what it writes to a console by WriteFile and WriteConsoleA is turned into
 * UTF-16 for WriteConsoleW.  A letter may be spread over two writes.  Bytes
 * that are no UTF-8 become U+FFFD, as later Windows shows them.  Which letters
 * there are is up to the console's font.
 *
 * Not there: UTF-8 for the console's input (SetConsoleCP is the system's and
 * fails); other processes on the same console do not see the change.
 * Bound on NT where IsValidCodePage(65001) is FALSE (rexh_utf8).
 */
#include <windows.h>
#include "rex.h"

#define REXAPI
static volatile LONG g_on, g_busy;
static struct { HANDLE h; BYTE b[4]; int n; } g_part[4];         /* the beginning of a letter, by handle */

REXAPI BOOL WINAPI rex_SetConsoleOutputCP(UINT cp)
{
    if (cp == 65001 && !(GetVersion() & 0x80000000UL) && !(SetConsoleOutputCP)(cp)) {
        if (!(GetConsoleOutputCP)()) return FALSE;               /* no console: the system's error */
        g_on = 1; SetLastError(0); return TRUE;
    }
    if (cp != 65001) { if (!(SetConsoleOutputCP)(cp)) return FALSE; g_on = 0; }
    return cp != 65001 || !(GetVersion() & 0x80000000UL);
}
REXAPI UINT WINAPI rex_GetConsoleOutputCP(void) { return g_on ? 65001 : (GetConsoleOutputCP)(); }

/* 1: h is a console and all n bytes went there (or *ret is FALSE, with the error); 0: not ours */
int rexsh_con_utf8(HANDLE h, const void *buf, DWORD n, DWORD *put, BOOL *ret)
{
    WCHAR w[512]; const BYTE *p = (const BYTE *)buf; DWORD i = 0, mode, e = GetLastError(), done; int k = 0, slot, need;
    if (!g_on || !n) return 0;
    if (!GetConsoleMode(h, &mode)) { SetLastError(e); return 0; }
    while (InterlockedExchange((LONG *)&g_busy, 1)) Sleep(1);
    for (slot = 0; slot < 3 && g_part[slot].h && g_part[slot].h != h; slot++) ;
    if (g_part[slot].h != h) { g_part[slot].h = h; g_part[slot].n = 0; }
    *ret = TRUE;
    while (*ret && (i < n || k)) {
        BYTE *b = g_part[slot].b; DWORD c = 0xFFFFFFFFUL; int m = g_part[slot].n, j;
        if (i < n) {
            BYTE x = p[i];
            if (!m) {
                if (x < 0x80) { c = x; i++; }
                else if (x < 0xC2 || x > 0xF4) { c = 0xFFFD; i++; }
                else { b[0] = x; g_part[slot].n = 1; i++; }
            } else {
                need = b[0] < 0xE0 ? 2 : b[0] < 0xF0 ? 3 : 4;
                if ((x & 0xC0) != 0x80 || (m == 1 && ((b[0] == 0xE0 && x < 0xA0) || (b[0] == 0xED && x > 0x9F) || (b[0] == 0xF0 && x < 0x90) || (b[0] == 0xF4 && x > 0x8F)))) {
                    c = 0xFFFD; g_part[slot].n = 0;              /* (x itself is looked at again) */
                } else {
                    b[m++] = x; g_part[slot].n = m; i++;
                    if (m == need) { c = b[0] & (0xFF >> (need + 1)); for (j = 1; j < need; j++) c = c << 6 | (b[j] & 0x3F); g_part[slot].n = 0; }
                }
            }
        }
        if (c != 0xFFFFFFFFUL) { if (c > 0xFFFF) { c -= 0x10000; w[k++] = (WCHAR)(0xD800 | c >> 10); w[k++] = (WCHAR)(0xDC00 | (c & 0x3FF)); } else w[k++] = (WCHAR)c; }
        if (k > 500 || (i == n && k)) { if (!WriteConsoleW(h, w, (DWORD)k, &done, NULL)) *ret = FALSE; k = 0; }
    }
    InterlockedExchange((LONG *)&g_busy, 0);
    if (put) *put = *ret ? n : 0;
    if (*ret) SetLastError(e);
    return 1;
}
REXAPI BOOL WINAPI rex_WriteConsoleA(HANDLE h, const void *buf, DWORD n, LPDWORD put, LPVOID resv)
{
    BOOL r;
    if (g_on && rexsh_con_utf8(h, buf, n, put, &r)) return r;
    return (WriteConsoleA)(h, buf, n, put, resv);
}
