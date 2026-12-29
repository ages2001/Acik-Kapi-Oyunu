/*
 * shimapi493.c - RetroExtender shim, batch 493: a question before a tool writes to an NTFS volume of the old kind
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Measured with AOMEI's NTFS to FAT32 converter 11.0.0 and the same 129 files (compared from outside):
 *   volume made and filled by Windows XP (NTFS 3.1):              129 right
 *   volume made by Windows NT 3.1 (NTFS 1.1), on NT 3.1:          0 - empty, the tool reports success
 *   the same volume upgraded to 3.1 by XP, converted on XP:       0 - empty, the tool reports success
 * Tools of today do not know what NT 3.1 wrote.  Windows itself does.
 *
 * So when a program locks a volume it may write to (FSCTL_LOCK_VOLUME on a handle with the right to write: what every
 * tool does before it works on one), the volume is looked at first, reading only:
 *   - $Volume says version 1.x (Windows NT 3.1 to 4.0), or
 *   - its folders have index blocks of less than 4096 bytes: made by NT 3.1; that stays when 2000 or XP upgrade it.
 * Then the user is asked.  "No" is the default, and is meant when no box can be shown: the lock fails with "access denied" and
 * the tool ends by itself.  "Yes" holds for this volume as long as the program runs; "No" for half a minute after the
 * program's last try (tools try many times).  Not seen: a tool that writes without a lock, or with a driver of its own.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "rexlegacy.h"
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
int rexsh_devname(HANDLE h, WCHAR *name, int *kind, DWORD *num, DWORD *part); HANDLE rexsh_reopen(WCHAR *name, DWORD acc);         /* shimapi151.c */
DWORD WINAPI rex_GetModuleFileNameA(HMODULE m, LPSTR f, DWORD n);

static int rd493(HANDLE h, LONGLONG at, void *b, DWORD n)
{ LARGE_INTEGER p; DWORD g = 0; p.QuadPart = at; SetLastError(0); return (SetFilePointer(h, (LONG)p.LowPart, &p.HighPart, FILE_BEGIN) != 0xFFFFFFFFUL || !GetLastError()) && ReadFile(h, b, n, &g, NULL) && g == n; }
/* 0: not NTFS, not an old one, or it cannot be read.  1: old; ver: major << 8 | minor, ix: bytes of an index block */
static int old493(HANDLE h, DWORD *ver, DWORD *ix)
{
    BYTE *b = (BYTE *)VirtualAlloc(NULL, 65536, MEM_COMMIT, PAGE_READWRITE); DWORD bps, cs, rs, i, o; int r = 0;
    *ver = *ix = 0; if (!b) return 0;
    if (rd493(h, 0, b, 512) && !memcmp(b + 3, "NTFS    ", 8) && (bps = *(WORD *)(b + 11)) >= 512 && bps <= 4096 && !(bps & (bps - 1)) && b[13]) {
        LONGLONG mft; signed char c;
        cs = bps * (b[13] <= 128 ? b[13] : 1UL << (256 - b[13])); memcpy(&mft, b + 48, 8);
        c = (signed char)b[64]; rs = c < 0 ? 1UL << -c : (DWORD)c * cs; c = (signed char)b[68]; *ix = c < 0 ? 1UL << -c : (DWORD)c * cs;
        if (rs >= 512 && rs <= 16384 && !(rs & (rs - 1)) && rd493(h, mft * cs + 3 * (LONGLONG)rs / 4096 * 4096, b, 32768)) {      /* record 3, $Volume; the first sixteen lie together */
            BYTE *v = b + (3 * rs) % 4096; WORD u, n;
            if (!memcmp(v, "FILE", 4) && (u = *(WORD *)(v + 4)) < rs && (n = *(WORD *)(v + 6)) <= rs / 512 + 1 && u + 2UL * n <= rs) {
                for (i = 1; i < n; i++) *(WORD *)(v + i * 512 - 2) = *(WORD *)(v + u + 2 * i);
                for (o = *(WORD *)(v + 20); o + 24 <= rs; o += i) {
                    if (*(DWORD *)(v + o) == 0xFFFFFFFFUL || (i = *(DWORD *)(v + o + 4)) < 16 || o + i > rs) break;
                    if (*(DWORD *)(v + o) == 0x70 && !v[o + 8] && *(WORD *)(v + o + 20) + 10UL <= i) { BYTE *q = v + o + *(WORD *)(v + o + 20); *ver = (DWORD)q[8] << 8 | q[9]; }
                }
            }
        }
        r = *ver >> 8 == 1 || (*ix && *ix < 4096);
    }
    VirtualFree(b, 0, MEM_RELEASE);
    return r;
}
static int writes493(HANDLE h)                                                     /* has the handle the right to write? */
{
    typedef LONG (WINAPI *Q)(HANDLE, int, PVOID, ULONG, PULONG); Q q = (Q)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQueryObject"); DWORD b[32], g = 0;
    memset(b, 0, sizeof b); return !q || q(h, 0 /* ObjectBasicInformation: Attributes, GrantedAccess, ... */, b, 56, &g) < 0 || (b[1] & (FILE_WRITE_DATA | FILE_APPEND_DATA)) != 0;
}
static char letter493(const WCHAR *dev)                                            /* the drive whose device this is */
{
    typedef DWORD (WINAPI *Q)(LPCWSTR, LPWSTR, DWORD); Q q = (Q)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "QueryDosDeviceW"); WCHAR d[3], t[600]; int c;
    d[1] = ':'; d[2] = 0; if (!q) return 0;
    for (c = 'A'; c <= 'Z'; c++) { d[0] = (WCHAR)c; t[0] = 0; if (q(d, t, 600) && !lstrcmpiW(t, dev)) return (char)c; }
    return 0;
}
/* a question of RetroExtender's own with Yes and No, "No" chosen: IDYES, IDNO, or something else: no box possible.  A thread without a window of its
 * own has nothing to own the box, and it lay behind the program's window (seen on NT 3.51, a console program): then a small one that is always on top owns it */
int rexsh_ask_user(const char *text, UINT icon)
{
    HWND a = GetActiveWindow(), o = a; int r;
    if (!o) {
        o = CreateWindowExA(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, "STATIC", "RetroExtender", WS_POPUP, GetSystemMetrics(SM_CXSCREEN) / 2, GetSystemMetrics(SM_CYSCREEN) / 2, 0, 0, NULL, NULL, GetModuleHandleA(NULL), NULL);
        if (o) { SetWindowPos(o, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW); SetForegroundWindow(o); }
    }
    r = MessageBoxA(o, text, "RetroExtender", MB_YESNO | icon | MB_DEFBUTTON2 | (a ? 0 : MB_SETFOREGROUND));
    if (o && o != a) DestroyWindow(o);
    return r;
}
#define N493 16
static struct { WCHAR n[80]; int yes; DWORD at; } g_a493[N493]; static int g_n493; static CRITICAL_SECTION g_cs493; static LONG g_csi493;
/* before FSCTL_LOCK_VOLUME: 1 go on, 0 the user said no */
int rexsh_old_ntfs_ok(HANDLE h)
{
    WCHAR n[300]; int k, i, r; DWORD num, part, ver, ix, e = GetLastError(); HANDLE d; char l, shown[MAX_PATH], t[MAX_PATH + 900], vn[16], w[120]; const char *b, *p;
    if ((GetVersion() & 0x80000000UL) || !rexsh_devname(h, n, &k, &num, &part) || !part || part == 0xFFFFFFFFUL || lstrlenW(n) >= 80 || !writes493(h)) { SetLastError(e); return 1; }
    rexl_cs_once(&g_csi493, &g_cs493); EnterCriticalSection(&g_cs493);
    for (i = 0; i < g_n493 && lstrcmpiW(g_a493[i].n, n); i++) ;
    if (i < g_n493 && (g_a493[i].yes || GetTickCount() - g_a493[i].at < 30000)) { r = g_a493[i].yes; g_a493[i].at = GetTickCount(); LeaveCriticalSection(&g_cs493); SetLastError(e); return r; }
    r = 1;
    if ((d = rexsh_reopen(n, GENERIC_READ)) != NULL) {
        if (old493(d, &ver, &ix)) r = 0;
        CloseHandle(d);
    }
    if (!r) {
        l = letter493(n); if (l) wsprintfA(vn, "Volume %c:", l); else lstrcpyA(vn, "The volume");
        if (ver >> 8 == 1) wsprintfA(w, "has the old NTFS format %lu.%lu of Windows NT.", ver >> 8, ver & 255); else lstrcpyA(w, "was made by Windows NT 3.1 and upgraded later. Its folders still have the old form.");
        if (!rex_GetModuleFileNameA(NULL, shown, sizeof shown)) lstrcpyA(shown, "The program");
        for (b = p = shown; *p; p++) if (*p == '\\' || *p == '/') b = p + 1;
        wsprintfA(t, "%s %s\n\n"
                     "%s wants to lock it, as tools do before they write to a volume directly. Tools made for newer Windows can destroy such a volume: in our test "
                     "with an NTFS to FAT32 converter ALL FILES WERE LOST, although the tool reported success.\n\n"
                     "Make a copy of your files on another disk first.\n\n"
                     "Do you want to let this program work on the volume?", vn, w, b);
        i = rexsh_ask_user(t, MB_ICONEXCLAMATION);
        r = i == IDYES; rexsh_trace("old NTFS volume: the user was asked before the lock", vn, ver, (DWORD)r);
        for (i = 0; i < g_n493 && lstrcmpiW(g_a493[i].n, n); i++) ;
        if (i < N493) { if (i == g_n493) g_n493++; lstrcpyW(g_a493[i].n, n); g_a493[i].yes = r; g_a493[i].at = GetTickCount(); }
    }
    LeaveCriticalSection(&g_cs493); SetLastError(e);
    return r;
}
