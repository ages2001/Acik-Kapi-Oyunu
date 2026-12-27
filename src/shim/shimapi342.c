/*
 * shimapi342.c - RetroExtender shim, batch 342: the fonts WPF falls back to
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * WPF looks for a character its font does not have in the families four files
 * of the Fonts folder name (Global*.CompositeFont, put there by the .NET Framework's
 * set-up).  For arrows, bullets, boxes and the like they are Segoe UI, Tahoma,
 * Meiryo and MS Gothic: Windows NT 3.x, 4.0 and 95 have none of them, and WPF shows
 * the empty box of a missing character (measured on NT 3.1: a password box, whose
 * dots are U+25CF).  A program that reads such a file gets a copy of it, kept in
 * RetroExtender's RT folder, with families that are there added at the end of each
 * list: Lucida Sans Unicode, which every Windows NT has, and those of RetroExtender's
 * REXFONTS folder.  The file itself stays as it is.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

int rexsh_home(char *out);                                              /* shimapi140.c: RetroExtender's folder, with the backslash */

static int ends342(const WCHAR *p, const char *e)
{
    int n = lstrlenW(p), k = lstrlenA(e), i;
    if (n < k) return 0;
    for (i = 0; i < k; i++) { WCHAR c = p[n - k + i]; if (c >= 'A' && c <= 'Z') c = (WCHAR)(c + 32); if (c != (WCHAR)e[i]) return 0; }
    return 1;
}
static int has342(const char *s, int n, const char *w)
{
    int i, k = lstrlenA(w); for (i = 0; i + k <= n; i++) if (!rexl_strnicmp(s + i, w, k)) return 1;
    return 0;
}
static void put342(HANDLE h, const char *s, int n) { DWORD g; if (n > 0) WriteFile(h, s, (DWORD)n, &g, NULL); }
/* text: the file; every Target="..." gets the families of add behind its own */
static void lists342(HANDLE h, const char *t, int n, const char *add)
{
    int i = 0, from = 0, a, b;
    while (i + 8 < n) {
        if (t[i] != 'T' || rexl_strnicmp(t + i, "Target", 6)) { i++; continue; }
        for (a = i + 6; a < n && (t[a] == ' ' || t[a] == '\t' || t[a] == '=' || t[a] == '\r' || t[a] == '\n'); a++) ;
        if (a >= n || t[a] != '"') { i++; continue; }
        for (b = ++a; b < n && t[b] != '"'; b++) ;
        if (b >= n) break;
        put342(h, t + from, b - from); from = b; i = b + 1;
        if (!has342(t + a, b - a, "Lucida Sans Unicode")) put342(h, ", Lucida Sans Unicode", 21);
        put342(h, add, lstrlenA(add));
    }
    put342(h, t + from, n - from);
}
/* asked: the path a program opens for reading, real: where the file is; NULL: nothing to do with it */
const WCHAR *rexsh_compfont(const WCHAR *asked, const WCHAR *real, WCHAR *out)
{
    static const char *const fam[3] = { "DejaVu Sans", "WenQuanYi Zen Hei", "FreeSerif" };
    char dir[MAX_PATH], to[MAX_PATH], tmp[MAX_PATH], add[1200], win[MAX_PATH]; const WCHAR *b, *q; HANDLE s, d; DWORD n, g = 0, e; char *t; int i, k; FILETIME ts, td;
    if (!asked || !real || !ends342(asked, ".compositefont")) return NULL;
    for (b = q = asked; *q; q++) if (*q == '\\' || *q == '/' || *q == ':') b = q + 1;
    if (q - b < 18) return NULL;
    e = GetLastError();
    n = GetWindowsDirectoryA(win, MAX_PATH - 20); if (!n || n > MAX_PATH - 20) return NULL;
    lstrcpyA(win + n, "\\FONTS\\TAHOMA.TTF"); if (GetFileAttributesA(win) != 0xFFFFFFFFUL) { SetLastError(e); return NULL; }
    if (!rexsh_home(dir) || lstrlenA(dir) > MAX_PATH - 40) { SetLastError(e); return NULL; }
    lstrcpyA(to, dir); lstrcatA(to, "RT"); CreateDirectoryA(to, NULL); lstrcatA(to, "\\CF"); k = lstrlenA(to);
    for (i = 6; i < 12; i++) to[k++] = b[i] > ' ' && b[i] < 127 ? (char)b[i] : '_';           /* GlobalUserInterface: CFUSERIN.CFN */
    lstrcpyA(to + k, ".CFN");
    s = CreateFileW(real, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (s == INVALID_HANDLE_VALUE) { SetLastError(e); return NULL; }
    n = GetFileSize(s, NULL);
    d = CreateFileA(to, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (d != INVALID_HANDLE_VALUE) {
        k = GetFileTime(s, NULL, NULL, &ts) && GetFileTime(d, NULL, NULL, &td) && CompareFileTime(&td, &ts) >= 0 && GetFileSize(d, NULL) > n; CloseHandle(d);
        if (k) { CloseHandle(s); goto have; }
    }
    if (n < 100 || n > 1000000 || (t = (char *)HeapAlloc(GetProcessHeap(), 0, n)) == NULL) { CloseHandle(s); SetLastError(e); return NULL; }
    if (!ReadFile(s, t, n, &g, NULL)) g = 0;
    CloseHandle(s);
    for (add[0] = 0, i = 0; i < 3; i++) {
        lstrcatA(add, ", file:///"); k = lstrlenA(add); lstrcatA(add, dir); lstrcatA(add, "REXFONTS/#"); lstrcatA(add, fam[i]);
        for (; add[k]; k++) if (add[k] == '\\') add[k] = '/';
    }
    wsprintfA(tmp, "%sRT\\CF%05lX.TMP", dir, GetCurrentProcessId() & 0xFFFFFUL);
    d = g == n ? CreateFileA(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL) : INVALID_HANDLE_VALUE;
    if (d == INVALID_HANDLE_VALUE) { HeapFree(GetProcessHeap(), 0, t); SetLastError(e); return NULL; }
    lists342(d, t, (int)n, add); CloseHandle(d); HeapFree(GetProcessHeap(), 0, t);
    DeleteFileA(to);
    if (!MoveFileA(tmp, to)) { DeleteFileA(tmp); if (GetFileAttributesA(to) == 0xFFFFFFFFUL) { SetLastError(e); return NULL; } }
have:
    rexsh_trace("a composite font with fonts this system has", to, 0, 0);
    SetLastError(e);
    return MultiByteToWideChar(CP_ACP, 0, to, -1, out, MAX_PATH) ? out : NULL;
}
