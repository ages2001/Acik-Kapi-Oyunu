/*
 * shimapi12.c - RetroExtender missing-API implementations, batch 12
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The surface of current 7-Zip, WinRAR and CPU-Z, and of the ReactOS / Wine
 * runtime DLLs REX puts next to programs on the oldest systems (comctl32 6,
 * gdiplus, msimg32, shlwapi, usp10, msvcrt), on NT 3.1 / 3.5 / 3.51 and
 * Windows 95 / 98.  Every function first uses the host's own export when it
 * has one; otherwise it does the work with what the system does have:
 *
 *   kernel32  NT 3.1's missing ANSI NLS calls over the wide ones it has
 *             (GetLocaleInfoA, CompareStringA, LCMapStringA, GetStringTypeA /
 *             ExA), lstrcpynA, InterlockedExchangeAdd, ConvertDefaultLocale,
 *             UI-language queries, GetCPInfoExW, GetNumberFormatW,
 *             GetCompressedFileSizeW, MoveFileWithProgressW, FindFirstFileExA,
 *             GetPhysicallyInstalledSystemMemory, GetSystemWindowsDirectoryW,
 *             QueueUserAPC (NtQueueApcThread), QueueUserWorkItem (a thread),
 *             CreateTimerQueueTimer (a timer thread), Process32First/Next (A)
 *   ntdll     the C-runtime exports ReactOS's msvcrt imports from ntdll, the
 *             Rtl critical-section / bitmap / time / string helpers 9x lacks
 *   user32    menu-item info (Insert/Get/SetMenuItemInfoW over the classic
 *             menu calls), CheckMenuRadioItem, scroll info, DrawEdge,
 *             DrawFrameControl, DrawStateW, DrawTextExW, DrawIconEx,
 *             CopyImage, class info Ex, keyboard-layout queries, TrackMouseEvent
 *             (a hover/leave timer), MsgWaitForMultipleObjectsEx, monitor info W,
 *             System timers (98), and honest failures for layered windows,
 *             window regions, SendInput where the host has no keybd_event
 *   gdi32     CreateDIBSection on NT 3.1 (a DIB the program writes; selected
 *             into a DC it is a DDB - see the note there), DIB colour tables,
 *             GdiAlphaBlend / AlphaBlend (per-pixel, through GetDIBits),
 *             TransparentBlt, glyph indices, char widths, charset info, layout
 *   shell32 / ole32 / oleaut32 / advapi32 / psapi / iphlpapi / powrprof /
 *             propsys: the remaining calls of these programs
 */
#include <windows.h>
#include <stdarg.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
int WINAPI rex_GetSystemMetrics(int i);                       /* shimapi19.c: NT 3.1 reads past its table */
LCID rexsh_lcid_map(LCID lc);             /* shimapi83.c */
int rexsh_noinv(void);
#include "rexlegacy.h"
#include "rexgtr.h"
/* NT 3.1's GetDIBits puts the bands of a big top-down picture in the wrong order: shimapi17.c has the right one
 * (Visual C# 2008's Call Stack window had its header at the bottom) */
int WINAPI rex_GetDIBits(HDC dc, HBITMAP bm, UINT s, UINT n, void *bits, BITMAPINFO *bi, UINT use);
#define GetDIBits rex_GetDIBits

/* constants the oldest SDK headers (Open Watcom's NT 3.1 set) may lack */
#ifndef MFS_GRAYED
#define MFS_GRAYED 0x00000003L
#endif
#ifndef MFS_CHECKED
#define MFS_CHECKED 0x00000008L
#endif
#ifndef MF_DEFAULT
#define MF_DEFAULT 0x00001000L
#endif
#ifndef MF_RIGHTJUSTIFY
#define MF_RIGHTJUSTIFY 0x00004000L
#endif
#ifndef BDR_RAISEDOUTER
#define BDR_RAISEDOUTER 0x0001
#define BDR_SUNKENOUTER 0x0002
#define BDR_RAISEDINNER 0x0004
#define BDR_SUNKENINNER 0x0008
#endif
#ifndef EDGE_RAISED
#define EDGE_RAISED (BDR_RAISEDOUTER | BDR_RAISEDINNER)
#define EDGE_SUNKEN (BDR_SUNKENOUTER | BDR_SUNKENINNER)
#endif
#ifndef BF_LEFT
#define BF_LEFT 0x0001
#define BF_TOP 0x0002
#define BF_RIGHT 0x0004
#define BF_BOTTOM 0x0008
#define BF_RECT 0x000F
#define BF_MIDDLE 0x0800
#define BF_FLAT 0x4000
#define BF_ADJUST 0x2000
#endif
#ifndef SPI_GETWORKAREA
#define SPI_GETWORKAREA 0x0030
#endif
int rexsh_work_get(RECT *r);                                            /* shimapi445.c */
#ifndef COLOR_BTNHIGHLIGHT
#define COLOR_BTNHIGHLIGHT 20
#endif
#ifndef DEFAULT_CHARSET
#define DEFAULT_CHARSET 1
#endif
typedef VOID (CALLBACK *RX12_APC)(ULONG_PTR);
#define PAPCFUNC RX12_APC

#define REXAPI
/* exported wrappers defined at the end of the file */
BOOL WINAPI rex_DrawEdge(HDC dc, LPRECT rc, UINT edge, UINT fl);
BOOL WINAPI rex_DrawFrameControl(HDC dc, LPRECT rc, UINT type, UINT st);
int WINAPI rex_DrawTextExW(HDC dc, LPWSTR s, int n, LPRECT r, UINT f, LPVOID dtp);
BOOL WINAPI rex_DrawIconEx(HDC dc, int x, int y, HICON ic, int cx, int cy, UINT step, HBRUSH bg, UINT fl);
BOOL WINAPI rex_GdiAlphaBlend(HDC d, int dx, int dy, int dw, int dh, HDC s, int sx, int sy, int sw, int sh, DWORD bf);
static FARPROC p12(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll);
    if (!m) m = rexsh_host_lib(dll);
    return m ? GetProcAddress(m, fn) : NULL;
}
static FARPROC host12(const char *dll, const char *fn)
{   /* the host's export, never REXSHIM's own (which would recurse) */
    FARPROC f = p12(dll, fn);
    HMODULE self = GetModuleHandleA("REXSHIM.DLL");
    MEMORY_BASIC_INFORMATION mi;
    if (f && self && VirtualQuery((LPCVOID)f, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) return NULL;
    return f;
}
#define K32(fn) host12("KERNEL32.DLL", fn)
#define U32(fn) host12("USER32.DLL", fn)
#define G32(fn) host12("GDI32.DLL", fn)

static int wl12(LPCWSTR s) { int n = 0; if (s) while (s[n]) n++; return n; }
static int al12(LPCSTR s) { int n = 0; if (s) while (s[n]) n++; return n; }
static LPWSTR a2w12(LPCSTR a, int n, int *outn)
{   /* malloc'd wide copy of n chars (-1: to the NUL, which is included) */
    int len, cnt = n < 0 ? al12(a) + 1 : n; LPWSTR w;
    w = (LPWSTR)HeapAlloc(GetProcessHeap(), 0, (cnt + 1) * sizeof(WCHAR));
    if (!w) return NULL;
    len = cnt ? MultiByteToWideChar(CP_ACP, 0, a, cnt, w, cnt) : 0;
    w[len] = 0;
    if (outn) *outn = len;
    return w;
}
static void free12(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }

/* ======================================================================== */
/*  kernel32: ANSI NLS over the wide calls (NT 3.1 has only the W forms)    */
/* ======================================================================== */
/* GetLocaleInfoA: shimapi33.c */
REXAPI int WINAPI rex_CompareStringA(LCID lc, DWORD f, LPCSTR a, int na, LPCSTR b, int nb)
{
    typedef int (WINAPI *PA)(LCID, DWORD, LPCSTR, int, LPCSTR, int);
    typedef int (WINAPI *PW)(LCID, DWORD, LPCWSTR, int, LPCWSTR, int);
    PA ha = (PA)K32("CompareStringA"); PW hw = (PW)K32("CompareStringW");
    LPWSTR wa, wb; int la, lb, r;
    extern int rexsh_cmp_fold_w(LCID lc, DWORD f, const WCHAR *a, int na, const WCHAR *b, int nb);    /* shimapi73.c */
    int refine; LCID l0 = lc; DWORD f0 = f; extern int rexsh_cmp65(LCID l, DWORD fl, LPCWSTR a, int na, LPCWSTR b, int nb);      /* shimapi65.c */
    extern LCID rexsh_lcid_map(LCID lc); extern DWORD rexsh_cmpflags_map(DWORD f);     /* shimapi83.c */
    lc = rexsh_lcid_map(lc); f = rexsh_cmpflags_map(f);
    refine = !(GetVersion() & 0x80000000UL) && (f & NORM_IGNORECASE);
    if (ha) {
        r = ha(lc, f, a, na, b, nb);
        if ((r && (r != 2 || !refine)) || !a || !b) return r;
    } else if (!hw || !a || !b) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    wa = a2w12(a, na < 0 ? al12(a) : na, &la); wb = a2w12(b, nb < 0 ? al12(b) : nb, &lb);
    if (ha) { if (!r && wa && wb) { r = rexsh_cmp65(l0, f0, wa, la, wb, lb); refine = 0; } }
    else r = (wa && wb) ? hw(lc, f, wa, la, wb, lb) : 0;
    if (!ha && !r && wa && wb) { r = rexsh_cmp65(l0, f0, wa, la, wb, lb); refine = 0; }
    /* NT 3.1: equal without regard to case is checked again with case (shimapi73.c) */
    if (r == 2 && refine && wa && wb) { int c = rexsh_cmp_fold_w(lc, f, wa, la, wb, lb); if (c) r = c; }
    free12(wa); free12(wb);
    return r;
}
REXAPI int WINAPI rex_LCMapStringA(LCID lc, DWORD f, LPCSTR s, int ns, LPSTR d, int nd)
{
    typedef int (WINAPI *PA)(LCID, DWORD, LPCSTR, int, LPSTR, int);
    typedef int (WINAPI *PW)(LCID, DWORD, LPCWSTR, int, LPWSTR, int);
    PA ha = (PA)K32("LCMapStringA"); PW hw = (PW)K32("LCMapStringW");
    LPWSTR ws, wd; int ls, r;
    lc = rexsh_lcid_map(lc); if (rexsh_noinv()) f &= ~0x01000000UL;      /* shimapi83.c */
    if (ha && s && s == d && nd > 0 && !(f & 0x00000400UL)) {   /* written over the source: shimapi83.c */
        int n = ns < 0 ? al12(s) + 1 : ns; LPSTR t = n ? (LPSTR)HeapAlloc(GetProcessHeap(), 0, n) : NULL;
        if (t) {
            DWORD e;
            for (r = 0; r < n; r++) t[r] = s[r];
            r = ha(lc, f, t, n, d, nd); e = GetLastError();
            HeapFree(GetProcessHeap(), 0, t);
            if (!r) SetLastError(e);
            return r;
        }
    }
    if (ha) return ha(lc, f, s, ns, d, nd);
    if (!hw || !s) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    ws = a2w12(s, ns < 0 ? al12(s) + 1 : ns, &ls);
    if (!ws) return 0;
    if (f & 0x00000400UL) {                      /* LCMAP_SORTKEY: bytes out */
        r = hw(lc, f, ws, ls, (LPWSTR)d, nd);
        free12(ws);
        return r;
    }
    r = hw(lc, f, ws, ls, NULL, 0);
    wd = r > 0 ? (LPWSTR)HeapAlloc(GetProcessHeap(), 0, (r + 1) * sizeof(WCHAR)) : NULL;
    if (wd) {
        r = hw(lc, f, ws, ls, wd, r);
        r = WideCharToMultiByte(CP_ACP, 0, wd, r, nd ? d : NULL, nd, NULL, NULL);
    } else r = 0;
    free12(ws); free12(wd);
    return r;
}
REXAPI BOOL WINAPI rex_GetStringTypeExA(LCID lc, DWORD t, LPCSTR s, int n, LPWORD out)
{
    typedef BOOL (WINAPI *PA)(LCID, DWORD, LPCSTR, int, LPWORD);
    typedef BOOL (WINAPI *PW)(DWORD, LPCWSTR, int, LPWORD);
    PA ha = (PA)K32("GetStringTypeExA"); PW hw = (PW)K32("GetStringTypeW");
    LPWSTR w; int l; BOOL r;
    lc = rexsh_lcid_map(lc);                 /* shimapi83.c */
    if (!ha) ha = (PA)K32("GetStringTypeA");
    if (ha) return ha(lc, t, s, n, out);
    if (!hw || !s || !out) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    w = a2w12(s, n < 0 ? al12(s) + 1 : n, &l);
    r = w ? hw(t, w, l, out) : FALSE;
    free12(w);
    return r;
}
REXAPI BOOL WINAPI rex_GetStringTypeA(LCID lc, DWORD t, LPCSTR s, int n, LPWORD out)
{ return rex_GetStringTypeExA(lc, t, s, n, out); }
REXAPI LPSTR WINAPI rex_lstrcpynA(LPSTR d, LPCSTR s, int n)
{
    int i;
    if (!d || n <= 0) return d;
    for (i = 0; i < n - 1 && s && s[i]; i++) d[i] = s[i];
    d[i] = 0;
    return d;
}
BOOL WINAPI rex_GetCPInfo(UINT cp, LPCPINFO ci);                /* shimapi82.c */
REXAPI BOOL WINAPI rex_IsDBCSLeadByteEx(UINT cp, BYTE c)
{
    CPINFO ci; int i;
    if (!rex_GetCPInfo(cp, &ci)) return FALSE;
    for (i = 0; i < MAX_LEADBYTES && ci.LeadByte[i]; i += 2)
        if (c >= ci.LeadByte[i] && c <= ci.LeadByte[i + 1]) return TRUE;
    return FALSE;
}
REXAPI LCID WINAPI rex_ConvertDefaultLocale(LCID lc)
{
    if (lc == 0x400 || lc == 0) return GetUserDefaultLCID();       /* LOCALE_USER_DEFAULT  */
    if (lc == 0x800) return GetSystemDefaultLCID();                /* LOCALE_SYSTEM_DEFAULT */
    if ((lc & 0x3FF) && !(lc >> 10 & 0x3F)) lc |= 0x400;           /* SUBLANG_NEUTRAL -> default */
    return lc;
}

/* InterlockedExchangeAdd: a true atomic add (lock xadd) */
#if defined(__WATCOMC__)
LONG rx12_xadd(LONG volatile *p, LONG v);
#pragma aux rx12_xadd = "lock xadd [ecx], eax" parm [ecx] [eax] value [eax] modify exact [eax];
#endif
REXAPI LONG WINAPI rex_InterlockedExchangeAdd(LONG volatile *p, LONG v)
{
#if defined(__WATCOMC__)
    return rx12_xadd(p, v);
#else
    return __sync_fetch_and_add(p, v);
#endif
}

/* GetCPInfoExW: shimapi82.c (with CP_UTF8) */

/* GetNumberFormatW: the locale's decimal / thousands separators and grouping */
/* GetNumberFormatW: shimapi162.c */

REXAPI DWORD WINAPI rex_GetCompressedFileSizeW(LPCWSTR path, LPDWORD hi)
{
    typedef DWORD (WINAPI *P)(LPCWSTR, LPDWORD);
    P h = (P)K32("GetCompressedFileSizeW");
    HANDLE f; DWORD lo;
    if (h) return h(path, hi);
    f = CreateFileW(path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0xFFFFFFFFUL;
    lo = GetFileSize(f, hi);
    CloseHandle(f);
    return lo;
}
void rexsh_find_begun_a(HANDLE h, LPCSTR f, WIN32_FIND_DATAA *d); void rexsh_find_flags(int *lvl, DWORD *fl);                   /* shimapi11.c */
REXAPI HANDLE WINAPI rex_FindFirstFileExA(LPCSTR name, int lvl, LPVOID data, int op, LPVOID filt, DWORD fl)
{
    typedef HANDLE (WINAPI *P)(LPCSTR, int, LPVOID, int, LPVOID, DWORD);
    P h = (P)K32("FindFirstFileExA");
    if (h) { HANDLE r; rexsh_find_flags(&lvl, &fl); r = h(name, lvl, data, op, filt, fl); rexsh_find_begun_a(r, name, (WIN32_FIND_DATAA *)data); return r; }
    return FindFirstFileA(name, (LPWIN32_FIND_DATAA)data);
}
REXAPI BOOL WINAPI rex_GetPhysicallyInstalledSystemMemory(ULONGLONG *kb)
{
    MEMORYSTATUS ms;
    if (!kb) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    ms.dwLength = sizeof ms;
    GlobalMemoryStatus(&ms);
    *kb = (ULONGLONG)ms.dwTotalPhys / 1024;
    return TRUE;
}
REXAPI UINT WINAPI rex_GetSystemWindowsDirectoryW(LPWSTR b, UINT n) { return GetWindowsDirectoryW(b, n); }

/* QueueUserWorkItem and the timer queues: shimapi114.c */
/* Process32First / Next: shimapi29.c (Toolhelp) */
REXAPI BOOL WINAPI rex_BaseCheckAppcompatCache(LPCWSTR a, HANDLE f, PVOID e, PULONG r)
{ (void)a; (void)f; (void)e; if (r) *r = 0; return TRUE; }

/* ======================================================================== */
/*  ntdll: what ReactOS's msvcrt and comctl32 import from it                */
/* ======================================================================== */
REXAPI void *__cdecl rex_nt_memchr(const void *p, int c, size_t n)
{
    const unsigned char *s = (const unsigned char *)p;
    for (; n; n--, s++) if (*s == (unsigned char)c) return (void *)s;
    return NULL;
}
REXAPI char *__cdecl rex_nt_strchr(const char *s, int c)
{ for (;; s++) { if (*s == (char)c) return (char *)s; if (!*s) return NULL; } }
REXAPI int __cdecl rex_nt_strcmp(const char *a, const char *b)
{ while (*a && *a == *b) { a++; b++; } return (unsigned char)*a - (unsigned char)*b; }
REXAPI char *__cdecl rex_nt_strcpy(char *d, const char *s) { char *r = d; while ((*d++ = *s++) != 0) ; return r; }
REXAPI size_t __cdecl rex_nt_strcspn(const char *s, const char *rej)
{
    size_t n = 0; const char *r;
    for (; s[n]; n++) for (r = rej; *r; r++) if (*r == s[n]) return n;
    return n;
}
REXAPI size_t __cdecl rex_nt_wcslen(const WCHAR *s) { size_t n = 0; while (s[n]) n++; return n; }
REXAPI size_t __cdecl rex_nt_wcscspn(const WCHAR *s, const WCHAR *rej)
{
    size_t n = 0; const WCHAR *r;
    for (; s[n]; n++) for (r = rej; *r; r++) if (*r == s[n]) return n;
    return n;
}
REXAPI long __cdecl rex_nt_wcstol(const WCHAR *s, WCHAR **end, int base)
{
    long v = 0; int neg = 0, d;
    while (*s == ' ' || *s == '\t') s++;
    if (*s == '-' || *s == '+') neg = *s++ == '-';
    if ((base == 0 || base == 16) && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) { s += 2; base = 16; }
    if (base == 0) base = (*s == '0') ? 8 : 10;
    for (;; s++) {
        WCHAR c = *s;
        if (c >= '0' && c <= '9') d = c - '0';
        else if (c >= 'a' && c <= 'z') d = c - 'a' + 10;
        else if (c >= 'A' && c <= 'Z') d = c - 'A' + 10;
        else break;
        if (d >= base) break;
        v = v * base + d;
    }
    if (end) *end = (WCHAR *)s;
    return neg ? -v : v;
}
REXAPI void *__cdecl rex_nt_bsearch(const void *key, const void *base, size_t n, size_t sz,
                                     int (__cdecl *cmp)(const void *, const void *))
{
    size_t lo = 0, hi = n;
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        const void *e = (const char *)base + mid * sz;
        int c = cmp(key, e);
        if (!c) return (void *)e;
        if (c < 0) hi = mid; else lo = mid + 1;
    }
    return NULL;
}
/* a small vsnprintf: %d %i %u %o %x %X %c %s %S %ls %p %%, width, '0', '-', '+', ' ', '#', 'l'/'h'/'I64'/'ll' */
static int fmt12x(char *out, size_t cap, WCHAR *wout, const char *f, const WCHAR *wf, va_list ap, int full)      /* full: up to cap letters, then no zero (_vsnprintf) */
{
    size_t n = 0, room = full || !cap ? cap : cap - 1;
#define PUT(ch) do { unsigned l_ = (unsigned)(ch); if (n < room) { if (wout) wout[n] = (WCHAR)l_; else out[n] = (char)l_; } n++; } while (0)
    for (;;) {
        unsigned c = wf ? *wf : (unsigned char)*f;
        int width = 0, zero = 0, left = 0, isw = 0, prec = -1, big = 0, plus = 0, alt = 0, sho = 0;
        char num[72]; int nl = 0;
        if (!c) break;
        if (wf) wf++; else f++;
        if (c != '%') { PUT(c); continue; }
#define NX() (wf ? *wf : (unsigned char)*f)
#define ADV() (wf ? (void)wf++ : (void)f++)
        for (;; ADV()) { if (NX() == '-') left = 1; else if (NX() == '0') zero = 1; else if (NX() == '+') plus = '+'; else if (NX() == ' ') { if (!plus) plus = ' '; } else if (NX() == '#') alt = 1; else break; }
        if (NX() == '*') { width = va_arg(ap, int); if (width < 0) { left = 1; width = -width; } ADV(); }
        while (NX() >= '0' && NX() <= '9') { width = width * 10 + (int)(NX() - '0'); ADV(); }
        if (NX() == '.') { ADV(); prec = 0; if (NX() == '*') { prec = va_arg(ap, int); ADV(); } while (NX() >= '0' && NX() <= '9') { prec = prec * 10 + (int)(NX() - '0'); ADV(); } }
        while (NX() == 'l' || NX() == 'h' || NX() == 'I' || NX() == 'w') {
            if (NX() == 'l' && isw) big = 1;                                          /* ll */
            if (NX() == 'I') {
                ADV();
                if (NX() == '6' && (wf ? wf[1] : (WCHAR)(unsigned char)f[1]) == '4') { ADV(); ADV(); big = 1; }
                else if (NX() == '3' && (wf ? wf[1] : (WCHAR)(unsigned char)f[1]) == '2') { ADV(); ADV(); }
                else if (sizeof(void *) == 8) big = 1;
                continue;
            }
            if (NX() == 'l' || NX() == 'w') isw = 1; else sho = 1;
            ADV();
        }
        c = NX(); if (!c) break;
        ADV();
        if (c == 'd' || c == 'i' || c == 'u' || c == 'o' || c == 'x' || c == 'X' || c == 'p') {
            unsigned __int64 v; int sg = 0; unsigned b = (c == 'x' || c == 'X' || c == 'p') ? 16 : c == 'o' ? 8 : 10;
            if (c == 'p') { v = (unsigned __int64)(ULONG_PTR)va_arg(ap, void *); prec = 2 * sizeof(void *); }
            else if (c == 'd' || c == 'i') { __int64 s = big ? va_arg(ap, __int64) : (__int64)va_arg(ap, int); if (sho) s = (short)s; if (s < 0) { sg = '-'; v = 0 - (unsigned __int64)s; } else { sg = plus; v = (unsigned __int64)s; } }
            else v = big ? va_arg(ap, unsigned __int64) : (unsigned __int64)va_arg(ap, unsigned int);
            if (sho) v = c == 'd' || c == 'i' ? v : (unsigned short)v;
            if (!v || c == 'o' || c == 'p') alt = 0;
            if (prec > 60) prec = 60;
            while (v || nl < (prec < 0 ? 1 : prec)) { int d = (int)(v % b); num[nl++] = (char)(d < 10 ? '0' + d : (c == 'x' ? 'a' : 'A') + d - 10); v /= b; }
            { int L = nl + (sg != 0) + (alt && b == 16 ? 2 : 0);
              if (prec >= 0) zero = 0;
              if (!left && !zero) while (width > L) { PUT(' '); width--; }
              if (sg) PUT(sg);
              if (alt && b == 16) { PUT('0'); PUT(c); }
              if (!left) while (width > L) { PUT('0'); width--; }
              while (nl) PUT(num[--nl]);
              while (width-- > L) PUT(' '); }
        } else if (c == 'c' || c == 'C') {
            int ch = va_arg(ap, int);
            if (!left) while (width-- > 1) PUT(' ');
            PUT(ch);
            if (left) while (width-- > 1) PUT(' ');
        } else if (c == 's' || c == 'S') {
            int wide = isw || (!sho && (c == 'S' ? !wf : wf != NULL));
            const void *s = va_arg(ap, const void *); int L = 0, i;
            if (!s) { s = wide ? (const void *)L"(null)" : (const void *)"(null)"; }
            if (wide) { while ((prec < 0 || L < prec) && ((const WCHAR *)s)[L]) L++; } else { while ((prec < 0 || L < prec) && ((const char *)s)[L]) L++; }      /* (with a precision the text need not end) */
            if (!left) while (width-- > L) PUT(' ');
            for (i = 0; i < L; i++) PUT(wide ? ((const WCHAR *)s)[i] : (unsigned char)((const char *)s)[i]);
            if (left) while (width-- > L) PUT(' ');
        } else PUT(c);
#undef NX
#undef ADV
    }
    if (n < cap || (cap && !full)) { size_t z = n < cap ? n : cap - 1; if (wout) wout[z] = 0; else out[z] = 0; }
#undef PUT
    return (int)n;
}
static int fmt12(char *out, size_t cap, WCHAR *wout, const char *f, const WCHAR *wf, va_list ap) { return fmt12x(out, cap, wout, f, wf, ap, 0); }
/* As the C run time's: a text of exactly n letters fits, it has no zero then and n is the answer - StringCchPrintf asks
 * for the size less one and puts the zero there itself (.NET 4 measures a name first and then prints it into just that
 * room: "buffer too small", and mscorlib could not be installed); a longer one is cut at n letters: -1. */
REXAPI int __cdecl rex_nt__vsnprintf(char *b, size_t n, const char *f, va_list ap)
{ int r = fmt12x(b, n, NULL, f, NULL, ap, 1); return (size_t)r > n ? -1 : r; }
REXAPI int __cdecl rex_nt__vsnwprintf(WCHAR *b, size_t n, const WCHAR *f, va_list ap)
{ int r = fmt12x(NULL, n, b, NULL, f, ap, 1); return (size_t)r > n ? -1 : r; }
REXAPI int __cdecl rex_nt_sprintf(char *b, const char *f, ...)
{ va_list ap; int r; va_start(ap, f); r = fmt12(b, 0x7FFFFFFF, NULL, f, NULL, ap); va_end(ap); return r; }
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);   /* shimapi25.c: REX_TRACE=file */
/* Wine and ReactOS DLLs report their errors and unfinished parts (ERR, FIXME)
 * here; the old system's debugger port shows nothing, so with REX_TRACE set
 * they go to the trace file - why a borrowed component gave up. */
REXAPI ULONG WINAPI rex_vDbgPrintExWithPrefix(const char *pre, ULONG id, ULONG lvl, const char *f, va_list ap)
{
    static int on = -1;
    char b[400]; int n;
    (void)id;
    if (on < 0) on = GetEnvironmentVariableA("REX_TRACE", b, sizeof b) > 0;
    if (!on || !f) return 0;
    n = fmt12(b, sizeof b - 1, NULL, f, NULL, ap);
    if (n < 0) n = 0;
    if (n > (int)sizeof b - 1) n = sizeof b - 1;
    b[n] = 0;
    while (n > 0 && (b[n - 1] == '\n' || b[n - 1] == '\r')) b[--n] = 0;
    rexsh_trace(pre ? pre : "debug", b, lvl, 0);
    return 0;
}
REXAPI BOOLEAN WINAPI rex_RtlDllShutdownInProgress(void) { return FALSE; }
REXAPI LONG WINAPI rex_RtlIsThreadWithinLoaderCallout(void) { return 0; }

/* Rtl critical sections, as kernel32's (9x has no ntdll exports for them; shimapi240.c) */
VOID WINAPI rex_EnterCriticalSection(LPCRITICAL_SECTION c); VOID WINAPI rex_DeleteCriticalSection(LPCRITICAL_SECTION c);
REXAPI LONG WINAPI rex_RtlInitializeCriticalSection(LPCRITICAL_SECTION c) { InitializeCriticalSection(c); return 0; }
REXAPI LONG WINAPI rex_RtlDeleteCriticalSection(LPCRITICAL_SECTION c) { rex_DeleteCriticalSection(c); return 0; }
REXAPI LONG WINAPI rex_RtlEnterCriticalSection(LPCRITICAL_SECTION c) { rex_EnterCriticalSection(c); return 0; }
REXAPI LONG WINAPI rex_RtlLeaveCriticalSection(LPCRITICAL_SECTION c) { LeaveCriticalSection(c); return 0; }
REXAPI void WINAPI rex_RtlAssert(PVOID a, PVOID f, ULONG l, PCHAR m) { (void)a; (void)f; (void)l; (void)m; }
/* A thread's name for Visual C++'s debugger: the program raises 406D1388h and catches it itself.  On Windows 98 Pale Moon's
 * MOZJS.DLL did not get it back (a user's report: "PALEMOON caused an exception 406d1388H").  Without a debugger nobody wants
 * the name; the exception is as good as handled. */
REXAPI void WINAPI rex_RaiseException(DWORD code, DWORD fl, DWORD n, const ULONG_PTR *a)
{
    typedef BOOL (WINAPI *P)(void); P f;
    if (code == 0x406D1388UL && !(fl & EXCEPTION_NONCONTINUABLE)) { f = (P)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "IsDebuggerPresent"); if (!f || !f()) return; }
    RaiseException(code, fl, n, (void *)a);
}
REXAPI void WINAPI rex_RtlRaiseException(EXCEPTION_RECORD *r)
{
    if (r) RaiseException(r->ExceptionCode, r->ExceptionFlags, r->NumberParameters, r->ExceptionInformation);
}

/* RTL_BITMAP { ULONG SizeOfBitMap; PULONG Buffer; } */
typedef struct { ULONG size; ULONG *buf; } RX12_BM;
REXAPI void WINAPI rex_RtlInitializeBitMap(RX12_BM *b, ULONG *buf, ULONG n) { b->size = n; b->buf = buf; }
REXAPI void WINAPI rex_RtlSetBits(RX12_BM *b, ULONG s, ULONG n)
{ ULONG i; for (i = s; i < s + n && i < b->size; i++) b->buf[i >> 5] |= 1UL << (i & 31); }
REXAPI BOOLEAN WINAPI rex_RtlAreBitsSet(RX12_BM *b, ULONG s, ULONG n)
{ ULONG i; if (s + n > b->size || !n) return FALSE; for (i = s; i < s + n; i++) if (!(b->buf[i >> 5] >> (i & 31) & 1)) return FALSE; return TRUE; }
REXAPI BOOLEAN WINAPI rex_RtlAreBitsClear(RX12_BM *b, ULONG s, ULONG n)
{ ULONG i; if (s + n > b->size || !n) return FALSE; for (i = s; i < s + n; i++) if (b->buf[i >> 5] >> (i & 31) & 1) return FALSE; return TRUE; }

/* seconds since 1970 <-> 100 ns since 1601 */
#define RX12_EPOCH 11644473600ULL
REXAPI BOOLEAN WINAPI rex_RtlTimeToSecondsSince1970(const LARGE_INTEGER *t, PULONG s)
{
    ULONGLONG v = (ULONGLONG)t->QuadPart / 10000000ULL;
    if (v < RX12_EPOCH || v - RX12_EPOCH > 0xFFFFFFFFULL) return FALSE;
    *s = (ULONG)(v - RX12_EPOCH);
    return TRUE;
}
REXAPI void WINAPI rex_RtlSecondsSince1970ToTime(ULONG s, LARGE_INTEGER *t)
{ t->QuadPart = (LONGLONG)(((ULONGLONG)s + RX12_EPOCH) * 10000000ULL); }

typedef struct { USHORT Length, MaximumLength; PWSTR Buffer; } RX12_US;
REXAPI BOOLEAN WINAPI rex_RtlCreateUnicodeStringFromAsciiz(RX12_US *u, PCSTR a)
{
    int n = al12(a);
    u->Buffer = (PWSTR)HeapAlloc(GetProcessHeap(), 0, (n + 1) * sizeof(WCHAR));
    if (!u->Buffer) return FALSE;
    n = MultiByteToWideChar(CP_ACP, 0, a, n, u->Buffer, n);
    u->Buffer[n] = 0;
    u->Length = (USHORT)(n * 2); u->MaximumLength = (USHORT)(n * 2 + 2);
    return TRUE;
}
REXAPI LONG WINAPI rex_RtlUnicodeToMultiByteSize(PULONG out, PCWSTR s, ULONG bytes)
{
    *out = (ULONG)WideCharToMultiByte(CP_ACP, 0, s, (int)(bytes / 2), NULL, 0, NULL, NULL);
    return 0;
}
REXAPI LONG WINAPI rex_RtlIntegerToUnicodeString(ULONG v, ULONG base, RX12_US *u)
{
    WCHAR t[34]; int n = 0, i;
    if (!base) base = 10;
    if (base != 2 && base != 8 && base != 10 && base != 16) return (LONG)0xC000000DL;
    do { int d = (int)(v % base); t[n++] = (WCHAR)(d < 10 ? '0' + d : 'A' + d - 10); v /= base; } while (v);
    if ((USHORT)(n * 2) >= u->MaximumLength) return (LONG)0x80000005L;     /* BUFFER_OVERFLOW */
    for (i = 0; i < n; i++) u->Buffer[i] = t[n - 1 - i];
    u->Buffer[n] = 0; u->Length = (USHORT)(n * 2);
    return 0;
}
REXAPI LONG WINAPI rex_RtlUnicodeStringToInteger(const RX12_US *u, ULONG base, PULONG v)
{
    WCHAR t[40]; int n = u->Length / 2; WCHAR *e;
    if (n > 39) n = 39;
    memcpy(t, u->Buffer, n * 2); t[n] = 0;
    *v = (ULONG)rex_nt_wcstol(t, &e, (int)base);
    return 0;
}

/* ======================================================================== */
/*  user32                                                                  */
/* ======================================================================== */
/* MENUITEMINFOW: cbSize fMask fType fState wID hSubMenu hbmpChecked hbmpUnchecked dwItemData dwTypeData cch hbmpItem */
typedef struct { UINT cbSize, fMask, fType, fState, wID; HMENU hSubMenu; HBITMAP hbmpChecked, hbmpUnchecked;
                 ULONG_PTR dwItemData; LPWSTR dwTypeData; UINT cch; HBITMAP hbmpItem; } RX12_MII;
#define MIIM_STATE_ 0x01
#define MIIM_ID_ 0x02
#define MIIM_SUBMENU_ 0x04
#define MIIM_TYPE_ 0x10
#define MIIM_STRING_ 0x40
#define MIIM_FTYPE_ 0x100
int rexsh_mi_get(HMENU m, int pos, UINT *rid, ULONG_PTR *data, int *own, WCHAR *text, int cap);   /* shimapi154.c */
REXAPI BOOL WINAPI rex88_ModifyMenuW(HMENU h, UINT p, UINT f, UINT_PTR id, LPCWSTR s);                       /* shimapi88.c */
BOOL rexsh_mii_put(FARPROC fn, HMENU h, UINT item, BOOL bypos, const void *m, int wide, int insert);           /* shimapi332.c */
BOOL rexsh_mii_get(FARPROC fn, HMENU h, UINT item, BOOL bypos, void *m, int wide);
static UINT mflags12(const RX12_MII *m)
{
    UINT f = 0;
    if (m->fMask & (MIIM_TYPE_ | MIIM_FTYPE_)) {
        if (m->fType & MF_SEPARATOR) f |= MF_SEPARATOR;
        if (m->fType & MF_MENUBARBREAK) f |= MF_MENUBARBREAK;
        if (m->fType & MF_MENUBREAK) f |= MF_MENUBREAK;
        if (m->fType & MF_OWNERDRAW) f |= MF_OWNERDRAW;
        if (m->fType & MF_BITMAP) f |= MF_BITMAP;
        if (m->fType & MF_RIGHTJUSTIFY) f |= MF_RIGHTJUSTIFY;
    }
    if (m->fMask & MIIM_STATE_) {
        if (m->fState & MFS_GRAYED) f |= MF_GRAYED;
        if (m->fState & MFS_CHECKED) f |= MF_CHECKED;
    }
    if ((m->fMask & MIIM_SUBMENU_) && m->hSubMenu) f |= MF_POPUP;
    return f;
}
UINT WINAPI rex_GetMenuDefaultItem(HMENU h, UINT bypos, UINT fl); BOOL WINAPI rex_SetMenuDefaultItem(HMENU h, UINT item, UINT bypos);              /* shimapi234.c */
REXAPI BOOL WINAPI rex_InsertMenuItemW(HMENU h, UINT item, BOOL bypos, const RX12_MII *m)
{
    typedef BOOL (WINAPI *P)(HMENU, UINT, BOOL, const RX12_MII *);
    P n = (P)U32("InsertMenuItemW");
    UINT f; UINT_PTR id; LPCWSTR text = L"";
    if (n) return rexsh_mii_put((FARPROC)n, h, item, bypos, m, 1, 1);
    if (!m) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    f = mflags12(m) | (bypos ? MF_BYPOSITION : MF_BYCOMMAND);
    id = (f & MF_POPUP) ? (UINT_PTR)m->hSubMenu : ((m->fMask & MIIM_ID_) ? m->wID : 0);
    if (m->fMask & (MIIM_TYPE_ | MIIM_STRING_)) text = m->dwTypeData;
    if (f & (MF_BITMAP | MF_OWNERDRAW)) text = m->dwTypeData;
    if (f & MF_OWNERDRAW) text = (m->fMask & 0x20 /* MIIM_DATA */) ? (LPCWSTR)m->dwItemData : NULL;      /* what WM_MEASUREITEM and WM_DRAWITEM hand on */
    if ((f & (MF_SEPARATOR | MF_OWNERDRAW)) == MF_SEPARATOR) text = NULL;
    if (!InsertMenuW(h, item, f, id, text)) return FALSE;
    if ((m->fMask & MIIM_STATE_) && (m->fState & 0x1000 /* MFS_DEFAULT */) && id) { int i, c = GetMenuItemCount(h); for (i = 0; i < c; i++) if ((f & MF_POPUP) ? (UINT_PTR)GetSubMenu(h, i) == id : GetMenuItemID(h, i) == (UINT)id) { rex_SetMenuDefaultItem(h, (UINT)i, TRUE); break; } }
    return TRUE;
}
/* An item by its identifier, as Windows NT 4.0 and later find it: in the
 * submenus too, and an item that opens a submenu by the identifier it was
 * given (NT 3.x has the submenu's handle in that place).  Eclipse gives each
 * item of its menus an identifier and asks for its state with it; without
 * this it stopped with "Cannot get the enabled state" (seen on NT 3.1). */
int rexsh_mi_find(HMENU *h, UINT *item);          /* shimapi88.c */
REXAPI BOOL WINAPI rex_GetMenuItemInfoW(HMENU h, UINT item, BOOL bypos, RX12_MII *m)
{
    typedef BOOL (WINAPI *P)(HMENU, UINT, BOOL, RX12_MII *);
    P n = (P)U32("GetMenuItemInfoW");
    UINT st, kid; int pos, own = 0; HMENU sub; ULONG_PTR kdata;
    if (n) return rexsh_mii_get((FARPROC)n, h, item, bypos, m, 1);
    if (!m) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    pos = bypos || rexsh_mi_find(&h, &item) ? (int)item : -1;
    if (pos < 0) { SetLastError(1456 /* ERROR_MENU_ITEM_NOT_FOUND */); return FALSE; }
    st = GetMenuState(h, (UINT)pos, MF_BYPOSITION);
    if (st == 0xFFFFFFFFUL) { SetLastError(1456); return FALSE; }
    sub = GetSubMenu(h, pos);
    if (sub) st = (st & 0xFF) | MF_POPUP;          /* (the high byte counts the submenu's items) */
    kid = sub ? (UINT)(UINT_PTR)sub : GetMenuItemID(h, pos); kdata = 0;
    if (rexsh_mi_get(h, pos, &kid, &kdata, &own, NULL, 0) && own) st |= MF_OWNERDRAW;     /* shimapi154.c */
    if ((m->fMask & MIIM_STATE_) && rex_GetMenuDefaultItem(h, TRUE, 1) == (UINT)pos) st |= MF_DEFAULT;
    if (m->fMask & MIIM_STATE_) m->fState = st & (MF_GRAYED | MF_CHECKED | MF_HILITE | MF_DEFAULT);
    if (m->fMask & (MIIM_TYPE_ | MIIM_FTYPE_)) m->fType = st & (MF_SEPARATOR | MF_MENUBREAK | MF_MENUBARBREAK | MF_OWNERDRAW | MF_BITMAP | MF_RIGHTJUSTIFY);
    if (m->fMask & MIIM_ID_) m->wID = kid;
    if (m->fMask & MIIM_SUBMENU_) m->hSubMenu = sub;
    if (m->fMask & (MIIM_TYPE_ | MIIM_STRING_)) {
        if (st & MF_SEPARATOR) { if (m->dwTypeData && m->cch) m->dwTypeData[0] = 0; m->cch = 0; }      /* (without room the pointer may be anything: SHELL32 of NT 4.0) */
        else if (own && (m->fMask & MIIM_STRING_)) {      /* an owner-drawn item's text is still there (shimapi88.c) */
            WCHAR t[256]; UINT i;
            rexsh_mi_get(h, pos, NULL, NULL, NULL, t, 256);
            if (m->dwTypeData && m->cch) { for (i = 0; i + 1 < m->cch && t[i]; i++) m->dwTypeData[i] = t[i]; m->dwTypeData[i] = 0; m->cch = i; } else m->cch = (UINT)lstrlenW(t);
        }
        else if (m->dwTypeData && m->cch) m->cch = (UINT)GetMenuStringW(h, (UINT)pos, m->dwTypeData, (int)m->cch, MF_BYPOSITION);
        else { WCHAR t[256]; m->cch = (UINT)GetMenuStringW(h, (UINT)pos, t, 256, MF_BYPOSITION); }
    }
    if (m->fMask & 0x20 /* MIIM_DATA */) m->dwItemData = kdata;
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetMenuItemInfoW(HMENU h, UINT item, BOOL bypos, const RX12_MII *m)
{
    typedef BOOL (WINAPI *P)(HMENU, UINT, BOOL, const RX12_MII *);
    P n = (P)U32("SetMenuItemInfoW");
    UINT by = bypos ? MF_BYPOSITION : MF_BYCOMMAND;
    if (n) return rexsh_mii_put((FARPROC)n, h, item, bypos, m, 1, 0);
    if (!m) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (!bypos) {
        if (!rexsh_mi_find(&h, &item)) { SetLastError(1456 /* ERROR_MENU_ITEM_NOT_FOUND */); return FALSE; }
        bypos = TRUE; by = MF_BYPOSITION;
    }
    if (m->fMask & MIIM_STATE_) { UINT d = rex_GetMenuDefaultItem(h, (UINT)bypos, 1); if (m->fState & 0x1000 /* MFS_DEFAULT */) rex_SetMenuDefaultItem(h, item, (UINT)bypos); else if (d == item && d != (UINT)-1) rex_SetMenuDefaultItem(h, (UINT)-1, 0); }
    if (m->fMask & (MIIM_TYPE_ | MIIM_STRING_ | MIIM_ID_ | MIIM_SUBMENU_ | MIIM_FTYPE_)) {
        RX12_MII cur; WCHAR t[256];
        memset(&cur, 0, sizeof cur);
        cur.cbSize = sizeof cur; cur.fMask = MIIM_STATE_ | MIIM_ID_ | MIIM_SUBMENU_ | MIIM_TYPE_ | MIIM_STRING_ | 0x20;
        cur.dwTypeData = t; cur.cch = 256;
        if (!rex_GetMenuItemInfoW(h, item, bypos, &cur)) return FALSE;
        if (m->fMask & (MIIM_TYPE_ | MIIM_FTYPE_)) cur.fType = m->fType;
        if (m->fMask & (MIIM_TYPE_ | MIIM_STRING_)) cur.dwTypeData = m->dwTypeData;
        if (m->fMask & MIIM_ID_) cur.wID = m->wID;
        if (m->fMask & 0x20) cur.dwItemData = m->dwItemData;
        if (m->fMask & MIIM_SUBMENU_) cur.hSubMenu = m->hSubMenu;
        if (m->fMask & MIIM_STATE_) cur.fState = m->fState;
        cur.fMask |= MIIM_STATE_;
        {
            UINT f = mflags12(&cur);
            UINT_PTR id = (f & MF_POPUP) ? (UINT_PTR)cur.hSubMenu : cur.wID;
            if (!rex88_ModifyMenuW(h, item, by | f, id, (f & MF_OWNERDRAW) ? (LPCWSTR)cur.dwItemData : (f & MF_SEPARATOR) ? NULL : cur.dwTypeData)) return FALSE;
        }
        return TRUE;
    }
    if (m->fMask & MIIM_STATE_) {
        EnableMenuItem(h, item, by | ((m->fState & MFS_GRAYED) ? MF_GRAYED : MF_ENABLED));
        CheckMenuItem(h, item, by | ((m->fState & MFS_CHECKED) ? MF_CHECKED : MF_UNCHECKED));
    }
    return TRUE;
}
REXAPI BOOL WINAPI rex_CheckMenuRadioItem(HMENU h, UINT first, UINT last, UINT check, UINT fl)
{
    typedef BOOL (WINAPI *P)(HMENU, UINT, UINT, UINT, UINT);
    P n = (P)U32("CheckMenuRadioItem");
    UINT i, by = fl & MF_BYPOSITION;
    if (n) return n(h, first, last, check, fl);
    for (i = first; i <= last; i++) CheckMenuItem(h, i, by | (i == check ? MF_CHECKED : MF_UNCHECKED));
    return TRUE;
}
/* GetMenuDefaultItem, SetMenuDefaultItem: shimapi234.c */
/* TrackPopupMenuEx: shimapi150.c */
REXAPI LPSTR WINAPI rex_CharPrevExA(WORD cp, LPCSTR start, LPCSTR cur, DWORD fl)
{ (void)cp; (void)fl; return CharPrevA(start, cur); }
REXAPI HWND WINAPI rex_ChildWindowFromPointEx(HWND p, POINT pt, UINT fl)
{
    typedef HWND (WINAPI *P)(HWND, POINT, UINT);
    P n = (P)U32("ChildWindowFromPointEx");
    HWND c;
    if (n) return n(p, pt, fl);
    c = ChildWindowFromPoint(p, pt);
    if (c && c != p) {
        if ((fl & 1) && !IsWindowVisible(c)) return p;           /* CWP_SKIPINVISIBLE  */
        if ((fl & 2) && !IsWindowEnabled(c)) return p;           /* CWP_SKIPDISABLED   */
    }
    return c;
}

/* SCROLLINFO: cbSize fMask nMin nMax nPage nPos nTrackPos */
typedef struct { UINT cbSize, fMask; int nMin, nMax; UINT nPage; int nPos, nTrackPos; } RX12_SI;
/* Scroll information on hosts without SetScrollInfo (NT 3.1 and 3.5): the
 * range, the page and the position are kept per scroll bar (shimapi91.c's
 * table) and shown through SetScrollRange/SetScrollPos the way Windows 95
 * and NT 3.51 show them - a page that covers the range hides the bar
 * (SIF_DISABLENOSCROLL: disables it), the thumb runs up to nMax - nPage + 1,
 * a call that changes nothing on screen sets nothing (on NT 3.1 every
 * SetScrollRange changes the frame, the window gets WM_SIZE again). */
typedef struct { int min, max; UINT page; int set; } RX12_SB;
static const char P_SBH12[] = "RexScrollH", P_SBV12[] = "RexScrollV", P_SBC12[] = "RexScrollC";
HANDLE rexsh_prop_get(HWND h, LPCSTR k);
BOOL rexsh_prop_set(HWND h, LPCSTR k, HANDLE v);
static RX12_SB *sb12(HWND h, int bar, int make)
{
    LPCSTR k = bar == SB_HORZ ? P_SBH12 : bar == SB_VERT ? P_SBV12 : P_SBC12;
    RX12_SB *b = (RX12_SB *)rexsh_prop_get(h, k);
    if (!b && make) {
        b = (RX12_SB *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *b);
        if (b) {
            GetScrollRange(h, bar, &b->min, &b->max);
            if (!rexsh_prop_set(h, k, (HANDLE)b)) { HeapFree(GetProcessHeap(), 0, b); b = NULL; }
        }
    }
    return b;
}
static int top12(const RX12_SB *b)
{
    int mx = b->max;
    if (b->page) mx -= (int)b->page - 1;
    return mx < b->min ? b->min : mx;
}
REXAPI BOOL WINAPI rex_GetScrollInfo(HWND h, int bar, RX12_SI *si)
{
    typedef BOOL (WINAPI *P)(HWND, int, RX12_SI *);
    P n = (P)U32("GetScrollInfo");
    RX12_SB *b;
    if (n) return n(h, bar, si);
    if (!si) return FALSE;
    b = sb12(h, bar, 0);
    if (b) {                    /* set since with SetScrollRange: that range counts */
        int lo, hi;
        GetScrollRange(h, bar, &lo, &hi);
        if (lo != hi && (lo != b->min || hi != top12(b)) && !(lo == 0 && hi == 1 && top12(b) <= b->min)) b = NULL;
    }
    if (si->fMask & 1) {                                                  /* SIF_RANGE */
        if (b) { si->nMin = b->min; si->nMax = b->max; }
        else GetScrollRange(h, bar, &si->nMin, &si->nMax);
    }
    if (si->fMask & 2) si->nPage = b ? b->page : 0;                       /* SIF_PAGE  */
    if (si->fMask & (4 | 16)) si->nPos = si->nTrackPos = GetScrollPos(h, bar);
    return TRUE;
}
BOOL WINAPI rex_EnableScrollBar(HWND h, UINT bar, UINT arrows);     /* shimapi80.c */
REXAPI int WINAPI rex_SetScrollInfo(HWND h, int bar, const RX12_SI *si, BOOL redraw)
{
    typedef int (WINAPI *P)(HWND, int, const RX12_SI *, BOOL);
    P n = (P)U32("SetScrollInfo");
    RX12_SB *b; int lo, hi, mx, pos, oldpos, need;
    if (n) return n(h, bar, si, redraw);
    if (!si) return 0;
    b = sb12(h, bar, 1);
    if (!b) return 0;
    if (si->fMask & 1) { b->min = si->nMin; b->max = si->nMax; }
    if (si->fMask & 2) b->page = si->nPage;
    b->set = 1;
    mx = top12(b);
    need = mx > b->min;
    oldpos = GetScrollPos(h, bar);
    pos = (si->fMask & 4) ? si->nPos : oldpos;
    if (pos > mx) pos = mx;
    if (pos < b->min) pos = b->min;
    GetScrollRange(h, bar, &lo, &hi);
    if (need) {
        if (lo != b->min || hi != mx) SetScrollRange(h, bar, b->min, mx, FALSE);
        if (si->fMask & 8) rex_EnableScrollBar(h, (UINT)bar, 0 /* ESB_ENABLE_BOTH */);
    } else if (si->fMask & 8) {                                           /* SIF_DISABLENOSCROLL */
        if (lo == hi) SetScrollRange(h, bar, 0, 1, FALSE);
        rex_EnableScrollBar(h, (UINT)bar, 3 /* ESB_DISABLE_BOTH */);
    } else if (lo != hi) SetScrollRange(h, bar, b->min, b->min, FALSE);   /* hides the bar */
    if (pos != oldpos || redraw) SetScrollPos(h, bar, pos, redraw);
    return GetScrollPos(h, bar);
}
/* GetScrollBarInfo, GetComboBoxInfo: shimapi234.c */

/* DrawEdge / DrawFrameControl: the classic look, drawn in shimapi20.c.
 * REX_TEST_NOUITOOLS=1 in the environment makes a host that has the two
 * functions use that code too (build/tests' UITEST compares the two). */
BOOL rexui_DrawEdge(HDC dc, LPRECT rc, UINT edge, UINT fl);
BOOL rexui_DrawFrameControl(HDC dc, LPRECT rc, UINT type, UINT st);
static FARPROC uitool12(const char *fn)
{
    static int forced = -1; char v[8];
    if (forced < 0) forced = GetEnvironmentVariableA("REX_TEST_NOUITOOLS", v, sizeof v) > 0 && v[0] == '1';
    return forced ? NULL : U32(fn);
}
static BOOL WINAPI impl12_DrawEdge(HDC dc, LPRECT rc, UINT edge, UINT fl)
{
    typedef BOOL (WINAPI *P)(HDC, LPRECT, UINT, UINT);
    P n = (P)uitool12("DrawEdge");
    return n ? n(dc, rc, edge, fl) : rexui_DrawEdge(dc, rc, edge, fl);
}
static BOOL WINAPI impl12_DrawFrameControl(HDC dc, LPRECT rc, UINT type, UINT st)
{
    typedef BOOL (WINAPI *P)(HDC, LPRECT, UINT, UINT);
    P n = (P)uitool12("DrawFrameControl");
    return n ? n(dc, rc, type, st) : rexui_DrawFrameControl(dc, rc, type, st);
}
BOOL WINAPI rex_DrawIconEx(HDC, int, int, HICON, int, int, UINT, HBRUSH, UINT);
typedef BOOL (CALLBACK *RX12_DSP)(HDC, LPARAM, WPARAM, int, int);
/* DrawState where the system has none (NT 3.x).  A state other than "normal"
 * is made as USER32 does it: the thing is drawn in black on white into a one
 * plane bitmap, and its black points then take the colours of the state -
 * disabled: white one point to the right and below, dark grey above it. */
static BOOL draw12(HDC dc, UINT kind, RX12_DSP fn, LPARAM l, WPARAM w, int x, int y, int cx, int cy, UINT fl)
{
    RECT r; HDC m; HGDIOBJ o; BOOL ok = FALSE; int mode;
    switch (kind) {
    case 0:                                                          /* DST_COMPLEX: the program's own function, at 0,0 */
        if (!fn) return FALSE;
        if (x || y) { POINT p; SetViewportOrgEx(dc, 0, 0, &p); SetViewportOrgEx(dc, p.x + x, p.y + y, NULL); ok = fn(dc, l, w, cx, cy); SetViewportOrgEx(dc, p.x, p.y, NULL); return ok; }
        return fn(dc, l, w, cx, cy);
    case 1: case 2:                                                  /* DST_TEXT, DST_PREFIXTEXT */
        mode = SetBkMode(dc, TRANSPARENT); SetRect(&r, x, y, x + cx, y + cy);
        ok = DrawTextW(dc, (LPCWSTR)l, w ? (int)w : -1, &r, DT_NOCLIP | (kind == 1 ? DT_NOPREFIX : 0) | (fl & 0x8000 ? DT_RIGHT : 0)) != 0;
        SetBkMode(dc, mode); return ok;
    case 3: return rex_DrawIconEx(dc, x, y, (HICON)l, cx, cy, 0, NULL, 3);
    case 4:
        if (!(m = CreateCompatibleDC(dc))) return FALSE;
        o = SelectObject(m, (HBITMAP)l);
        if (o) { ok = BitBlt(dc, x, y, cx, cy, m, 0, 0, SRCCOPY); SelectObject(m, o); }
        DeleteDC(m); return ok;
    }
    return FALSE;
}
static BOOL WINAPI impl12_DrawStateW(HDC dc, HBRUSH br, RX12_DSP fn, LPARAM l, WPARAM w, int x, int y, int cx, int cy, UINT fl)
{
    typedef BOOL (WINAPI *P)(HDC, HBRUSH, RX12_DSP, LPARAM, WPARAM, int, int, int, int, UINT);
    P n = (P)U32("DrawStateW");
    UINT kind = fl & 0xF; HDC m; HBITMAP bm; HGDIOBJ ob, of; HBRUSH b; COLORREF fg, bg; RECT r; BOOL ok = FALSE; int k;
    if (n) return n(dc, br, fn, l, w, x, y, cx, cy, fl);
    if (kind > 4 || (!l && kind)) return FALSE;
    if (!cx || !cy) {                                                /* the size of the thing */
        int sx = 0, sy = 0; BITMAP i; ICONINFO ii;
        if (kind == 0) return FALSE;
        if (kind <= 2) { SetRect(&r, 0, 0, 0, 0); DrawTextW(dc, (LPCWSTR)l, w ? (int)w : -1, &r, DT_CALCRECT | DT_NOCLIP | (kind == 1 ? DT_NOPREFIX : 0)); sx = r.right; sy = r.bottom; }
        else if (kind == 4) { if (!GetObjectA((HBITMAP)l, sizeof i, &i)) return FALSE; sx = i.bmWidth; sy = i.bmHeight; }
        else {
            sx = GetSystemMetrics(SM_CXICON); sy = GetSystemMetrics(SM_CYICON);
            if (GetIconInfo((HICON)l, &ii)) {
                if (ii.hbmMask && GetObjectA(ii.hbmMask, sizeof i, &i)) { sx = i.bmWidth; sy = ii.hbmColor ? i.bmHeight : i.bmHeight / 2; }
                if (ii.hbmColor) DeleteObject(ii.hbmColor);
                if (ii.hbmMask) DeleteObject(ii.hbmMask);
            }
        }
        if (!cx) cx = sx;
        if (!cy) cy = sy;
    }
    if (!(fl & 0x00F0)) return draw12(dc, kind, fn, l, w, x, y, cx, cy, fl);      /* DSS_NORMAL */
    m = CreateCompatibleDC(dc); bm = CreateBitmap(cx, cy, 1, 1, NULL);
    if (!m || !bm) { if (m) DeleteDC(m); if (bm) DeleteObject(bm); return FALSE; }
    ob = SelectObject(m, bm); of = SelectObject(m, GetCurrentObject(dc, OBJ_FONT));
    SetRect(&r, 0, 0, cx, cy); FillRect(m, &r, (HBRUSH)GetStockObject(WHITE_BRUSH));
    SetTextColor(m, RGB(0, 0, 0)); SetBkColor(m, RGB(255, 255, 255));
    if (draw12(m, kind, fn, l, w, 0, 0, cx, cy, fl)) {
        ok = TRUE; fg = SetTextColor(dc, RGB(0, 0, 0)); bg = SetBkColor(dc, RGB(255, 255, 255));
        if (fl & 0x10) {                                             /* DSS_UNION: every other point */
            static const WORD g[8] = { 0x5555, 0xAAAA, 0x5555, 0xAAAA, 0x5555, 0xAAAA, 0x5555, 0xAAAA }; HBITMAP p = CreateBitmap(8, 8, 1, 1, g);
            b = CreatePatternBrush(p); SelectObject(m, b); PatBlt(m, 0, 0, cx, cy, 0x00FA0089UL); SelectObject(m, GetStockObject(WHITE_BRUSH)); DeleteObject(b); DeleteObject(p);
        }
        for (k = 0; k < 2; k++) {                                    /* what lies behind, then the thing: the brush where the bitmap is black */
            HGDIOBJ o; int mine = 1;
            if (!k && !(fl & 0x60)) continue;                        /* DSS_DISABLED, DSS_DEFAULT */
            if (k && !(fl & 0x20)) { b = br ? br : (HBRUSH)GetStockObject(BLACK_BRUSH); mine = 0; }
            else b = CreateSolidBrush(GetSysColor(!k && (fl & 0x20) ? COLOR_BTNHIGHLIGHT : COLOR_BTNSHADOW));
            o = SelectObject(dc, b); BitBlt(dc, x + !k, y + !k, cx, cy, m, 0, 0, 0x00B8074AUL); SelectObject(dc, o);
            if (mine) DeleteObject(b);
        }
        SetTextColor(dc, fg); SetBkColor(dc, bg);
    }
    SelectObject(m, of); SelectObject(m, ob); DeleteDC(m); DeleteObject(bm);
    return ok;
}
int rexsh_DrawTextEx(HDC dc, const void *s, int n, LPRECT rc, UINT f, void *dtp, int wide);   /* shimapi22.c */
static int WINAPI impl12_DrawTextExW(HDC dc, LPWSTR s, int n, LPRECT r, UINT f, LPVOID dtp)
{
    typedef int (WINAPI *P)(HDC, LPWSTR, int, LPRECT, UINT, LPVOID);
    P h = (P)uitool12("DrawTextExW");
    if (h) return h(dc, s, n, r, f, dtp);
    /* no DrawTextEx: the ellipsis / modify-string bits and the margins are laid out by REXSHIM */
    return rexsh_DrawTextEx(dc, s, n, r, f, dtp, 1);
}
DWORD *rexsh_icon_alpha(HICON h, int *cx, int *cy);             /* shimapi146.c: icons with alpha */
HICON rexsh_icon_copy(HICON h, int cx, int cy);
HICON rexsh_extract_icon(LPCWSTR file, int idx, int cx, int cy);
HBITMAP rexsh_compat_bitmap(HDC dc, int w, int h);        /* shimapi17.c: CreateCompatibleBitmap, also like a section of 32 bits (NT 4.0) */
static DWORD *grab12(HDC dc, int x, int y, int w, int h, HDC *mdc, HBITMAP *mbm, BITMAPINFO *bi);
void *rexsh_dib_pre(HDC dc);
static void put12(HDC dc, int x, int y, int w, int h, HDC mdc, HBITMAP mbm, BITMAPINFO *bi, DWORD *px);
static void free12(void *p);
/* An icon's two bitmaps and its size.  A monochrome icon has no colour bitmap: its mask
 * bitmap is twice as high, the AND mask above the XOR mask. */
static BOOL icon12(HICON ic, ICONINFO *ii, int *w, int *h)
{
    BITMAP bm;
    if (!GetIconInfo(ic, ii)) return FALSE;
    if (!ii->hbmMask || !GetObjectA(ii->hbmMask, sizeof bm, &bm)) {
        if (ii->hbmMask) DeleteObject(ii->hbmMask);
        if (ii->hbmColor) DeleteObject(ii->hbmColor);
        return FALSE;
    }
    *w = bm.bmWidth; *h = ii->hbmColor ? bm.bmHeight : bm.bmHeight / 2;
    return TRUE;
}
/* DrawIconEx on a host without it (NT 3.1 / 3.5): the icon in any size, mask and image
 * separately on request, composed off screen when a flicker-free brush is given */
static BOOL WINAPI impl12_DrawIconEx(HDC dc, int x, int y, HICON ic, int cx, int cy, UINT step, HBRUSH bg, UINT fl)
{
    typedef BOOL (WINAPI *P)(HDC, int, int, HICON, int, int, UINT, HBRUSH, UINT);
    P hst = (P)U32("DrawIconEx");
    ICONINFO ii; int w, h, tx = x, ty = y, mode; HDC m, t = dc; HBITMAP tb = NULL; HGDIOBJ om, ot = NULL;
    COLORREF otx, obk;
    if ((fl & 3) == 3 /* DI_NORMAL */) {                  /* an icon with alpha: blended (shimapi146.c) */
        int ax = cx, ay = cy; DWORD *a, *dp; HDC m1 = NULL; HBITMAP b1 = NULL; BITMAPINFO i1; int k;
        if (fl & 8 /* DI_DEFAULTSIZE */) { if (!ax) ax = GetSystemMetrics(SM_CXICON); if (!ay) ay = GetSystemMetrics(SM_CYICON); }
        a = rexsh_icon_alpha(ic, &ax, &ay);
        if (a) {
            dp = grab12(dc, x, y, ax, ay, &m1, &b1, &i1);
            if (dp && bg) {
                RECT r; LOGBRUSH lb; SetRect(&r, 0, 0, ax, ay);
                if (GetObjectA(bg, sizeof lb, &lb) && lb.lbStyle == BS_SOLID && !(lb.lbColor & 0xFD000000UL)) {
                    DWORD c = (lb.lbColor & 0xFF) << 16 | (lb.lbColor & 0xFF00) | (lb.lbColor >> 16 & 0xFF);
                    for (k = 0; k < ax * ay; k++) dp[k] = c;
                } else {
                    if (!m1) { m1 = CreateCompatibleDC(dc); b1 = rexsh_compat_bitmap(dc, ax, ay); }
                    om = SelectObject(m1, b1); FillRect(m1, &r, bg); SelectObject(m1, om);
                    GetDIBits(m1, b1, 0, (UINT)ay, dp, &i1, DIB_RGB_COLORS);
                }
            }
            if (dp) {
                for (k = 0; k < ax * ay; k++) {
                    DWORD S = a[k], D = dp[k], al = S >> 24, n = 255 - al;
                    if (al) dp[k] = (((S & 255) * al + (D & 255) * n) / 255) | ((((S >> 8) & 255) * al + ((D >> 8) & 255) * n) / 255) << 8 |
                                    ((((S >> 16) & 255) * al + ((D >> 16) & 255) * n) / 255) << 16;
                }
                put12(dc, x, y, ax, ay, m1, b1, &i1, dp);
            }
            free12(a); free12(dp);
            if (b1) DeleteObject(b1);
            if (m1) DeleteDC(m1);
            return dp != NULL;
        }
    }
    if (hst) return hst(dc, x, y, ic, cx, cy, step, bg, fl);
    if (!icon12(ic, &ii, &w, &h)) return FALSE;
    if (!cx) cx = (fl & 8 /* DI_DEFAULTSIZE */) ? GetSystemMetrics(SM_CXICON) : w;
    if (!cy) cy = (fl & 8) ? GetSystemMetrics(SM_CYICON) : h;
    m = CreateCompatibleDC(dc);
    if (bg) {
        RECT r; t = CreateCompatibleDC(dc); tb = rexsh_compat_bitmap(dc, cx, cy);
        if (t && tb) { ot = SelectObject(t, tb); SetRect(&r, 0, 0, cx, cy); FillRect(t, &r, bg); tx = ty = 0; }
        else { if (t) DeleteDC(t); if (tb) DeleteObject(tb); t = dc; tb = NULL; }
    }
    otx = SetTextColor(t, RGB(0, 0, 0)); obk = SetBkColor(t, RGB(255, 255, 255));
    mode = SetStretchBltMode(t, COLORONCOLOR);
    om = SelectObject(m, ii.hbmMask);
    if (fl & 1 /* DI_MASK */) StretchBlt(t, tx, ty, cx, cy, m, 0, 0, w, h, (fl & 2) ? SRCAND : SRCCOPY);
    if (fl & 2 /* DI_IMAGE */) {
        if (ii.hbmColor) { SelectObject(m, ii.hbmColor); StretchBlt(t, tx, ty, cx, cy, m, 0, 0, w, h, (fl & 1) ? SRCINVERT : SRCCOPY); }
        else StretchBlt(t, tx, ty, cx, cy, m, 0, h, w, h, (fl & 1) ? SRCINVERT : SRCCOPY);
    }
    SelectObject(m, om); DeleteDC(m);
    SetStretchBltMode(t, mode); SetTextColor(t, otx); SetBkColor(t, obk);
    if (tb) { BitBlt(dc, x, y, cx, cy, t, 0, 0, SRCCOPY); SelectObject(t, ot); DeleteDC(t); DeleteObject(tb); }
    DeleteObject(ii.hbmMask); if (ii.hbmColor) DeleteObject(ii.hbmColor);
    return TRUE;
}
/* a copy of an icon or cursor in another size */
static HICON resize12(HICON ic, int cx, int cy)
{
    ICONINFO ii, ni; int w, h; HDC sc, s, d; HGDIOBJ o1, o2; HICON r = NULL;
    if (!icon12(ic, &ii, &w, &h)) return NULL;
    sc = GetDC(NULL); s = CreateCompatibleDC(sc); d = CreateCompatibleDC(sc);
    memset(&ni, 0, sizeof ni);
    ni.fIcon = ii.fIcon; ni.xHotspot = ii.xHotspot * (DWORD)cx / (DWORD)w; ni.yHotspot = ii.yHotspot * (DWORD)cy / (DWORD)h;
    ni.hbmMask = CreateBitmap(cx, ii.hbmColor ? cy : cy * 2, 1, 1, NULL);
    ni.hbmColor = ii.hbmColor ? CreateCompatibleBitmap(sc, cx, cy) : NULL;
    if (s && d && ni.hbmMask && (ni.hbmColor || !ii.hbmColor)) {
        SetStretchBltMode(d, COLORONCOLOR);
        o1 = SelectObject(s, ii.hbmMask); o2 = SelectObject(d, ni.hbmMask);
        StretchBlt(d, 0, 0, cx, cy, s, 0, 0, w, h, SRCCOPY);
        if (!ii.hbmColor) StretchBlt(d, 0, cy, cx, cy, s, 0, h, w, h, SRCCOPY);
        else { SelectObject(s, ii.hbmColor); SelectObject(d, ni.hbmColor); StretchBlt(d, 0, 0, cx, cy, s, 0, 0, w, h, SRCCOPY); }
        SelectObject(s, o1); SelectObject(d, o2);
        r = CreateIconIndirect(&ni);
    }
    if (s) DeleteDC(s); if (d) DeleteDC(d); ReleaseDC(NULL, sc);
    if (ni.hbmMask) DeleteObject(ni.hbmMask); if (ni.hbmColor) DeleteObject(ni.hbmColor);
    DeleteObject(ii.hbmMask); if (ii.hbmColor) DeleteObject(ii.hbmColor);
    return r;
}
int rexsh_ros_caller(const void *ra);                   /* shimapi17.c */
HBITMAP rexsh_ros_bitmap(int w, int h);
int WINAPI rex_GetObjectA(HGDIOBJ o, int cb, void *out); HGDIOBJ WINAPI rex_SelectObject(HDC dc, HGDIOBJ o);
BOOL WINAPI rex_DeleteObject(HGDIOBJ o);
BOOL WINAPI rex_StretchBlt(HDC dc, int x, int y, int w, int h, HDC src, int sx, int sy, int sw, int sh, DWORD rop);
HBITMAP WINAPI rex_CreateDIBSection(HDC dc, const BITMAPINFO *bi, UINT use, void **bits, HANDLE sec, DWORD off);
typedef struct { BITMAP bm; BITMAPINFOHEADER bh; DWORD f[3]; HANDLE sec; DWORD off; } DS12;                         /* DIBSECTION */
/* From one 32-bit DIB section to another, in memory: a program has written its picture there, and GDI's bitmap behind it
 * may know nothing of it yet; the alpha channel goes along (WinRAR's toolbar on a display of 16 colours was black). */
static int copy32_12(HBITMAP from, HBITMAP to)
{
    DS12 s, d; int x, y, sh, dh;
    memset(&s, 0, sizeof s); memset(&d, 0, sizeof d); GdiFlush();
    if (rex_GetObjectA(from, sizeof s, &s) != (int)sizeof s || rex_GetObjectA(to, sizeof d, &d) != (int)sizeof d || !s.bm.bmBits || !d.bm.bmBits || s.bm.bmBitsPixel != 32 || d.bm.bmBitsPixel != 32) return 0;
    sh = s.bm.bmHeight; dh = d.bm.bmHeight;
    for (y = 0; y < dh; y++) {
        int sy = y * sh / dh; const DWORD *q = (const DWORD *)((const BYTE *)s.bm.bmBits + (SIZE_T)(s.bh.biHeight < 0 ? sy : sh - 1 - sy) * s.bm.bmWidthBytes);
        DWORD *p = (DWORD *)((BYTE *)d.bm.bmBits + (SIZE_T)(d.bh.biHeight < 0 ? y : dh - 1 - y) * d.bm.bmWidthBytes);
        for (x = 0; x < d.bm.bmWidth; x++) p[x] = q[x * s.bm.bmWidth / d.bm.bmWidth];
    }
    return 1;
}
int rexsh_deep_view(void);                             /* shimapi261.c */
static int is32_12(HBITMAP h) { DS12 s; memset(&s, 0, sizeof s); return GetObjectA(h, sizeof s, &s) == (int)sizeof s && s.bm.bmBitsPixel == 32 && s.bm.bmBits; }
/* A bitmap that is selected in a device context of the program cannot be selected in a second one; CopyImage of Windows copies it all the same
 * (HWMonitor's tree on NT 3.1: black signs).  Its picture, in a bitmap of our own */
int WINAPI rex_GetDIBits(HDC dc, HBITMAP bm, UINT first, UINT n, void *bits, BITMAPINFO *bi, UINT use);
int WINAPI rex_SetDIBits(HDC dc, HBITMAP bm, UINT first, UINT n, const void *bits, const BITMAPINFO *bi, UINT use);
static HBITMAP unselected12(HDC dc, HBITMAP h, const BITMAP *bm)
{
    BITMAPINFO bi; HDC sc = GetDC(NULL); HBITMAP t = NULL; void *p; DWORD n = (DWORD)bm->bmWidth * 4 * (DWORD)bm->bmHeight; (void)dc;
    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = bm->bmWidth; bi.bmiHeader.biHeight = bm->bmHeight; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 24;
    p = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n + 64);
    if (p && rex_GetDIBits(sc, h, 0, (UINT)bm->bmHeight, p, &bi, DIB_RGB_COLORS) > 0) {
        t = bm->bmBitsPixel == 1 ? CreateBitmap(bm->bmWidth, bm->bmHeight, 1, 1, NULL) : CreateCompatibleBitmap(sc, bm->bmWidth, bm->bmHeight);
        if (t && !rex_SetDIBits(sc, t, 0, (UINT)bm->bmHeight, p, &bi, DIB_RGB_COLORS)) { DeleteObject(t); t = NULL; }
    }
    if (p) HeapFree(GetProcessHeap(), 0, p);
    ReleaseDC(NULL, sc); return t;
}
REXAPI HANDLE WINAPI rex_CopyImage(HANDLE h, UINT type, int cx, int cy, UINT fl)
{
    typedef HANDLE (WINAPI *P)(HANDLE, UINT, int, int, UINT);
    P n = (P)U32("CopyImage");
    if (type == 1 || type == 2) {                       /* an icon with alpha stays one (shimapi146.c) */
        HICON a; int ax = cx, ay = cy;
        if ((fl & 0x40 /* LR_DEFAULTSIZE */) && !ax) ax = GetSystemMetrics(type == 1 ? SM_CXICON : SM_CXCURSOR);
        if ((fl & 0x40) && !ay) ay = GetSystemMetrics(type == 1 ? SM_CYICON : SM_CYCURSOR);
        a = rexsh_icon_copy((HICON)h, ax, ay);
        if (a) { if (fl & 8 /* LR_COPYDELETEORG */) DestroyIcon((HICON)h); return (HANDLE)a; }
    }
    /* Windows 95 / 98 copy a section of 32 bits to a bitmap of 32 bits, which a display of 16 colours cannot use (black: shimapi333.c) */
    if (n && !(type == 0 && (GetVersion() & 0x80000000UL) && rexsh_deep_view() && is32_12((HBITMAP)h))) return n(h, type, cx, cy, fl);
    if (type == 1 /* IMAGE_ICON */ || type == 2 /* IMAGE_CURSOR */) {
        HICON c = NULL; ICONINFO ii; int w = 0, hh = 0;
        if ((fl & 0x40 /* LR_DEFAULTSIZE */) && !cx) cx = GetSystemMetrics(type == 1 ? SM_CXICON : SM_CXCURSOR);
        if ((fl & 0x40) && !cy) cy = GetSystemMetrics(type == 1 ? SM_CYICON : SM_CYCURSOR);
        if ((cx || cy) && icon12((HICON)h, &ii, &w, &hh)) {
            DeleteObject(ii.hbmMask); if (ii.hbmColor) DeleteObject(ii.hbmColor);
            if (!cx) cx = w;
            if (!cy) cy = hh;
            if (cx != w || cy != hh) c = resize12((HICON)h, cx, cy);
        }
        if (!c) c = CopyIcon((HICON)h);
        if (c && (fl & 8 /* LR_COPYDELETEORG */)) DestroyIcon((HICON)h);
        return (HANDLE)c;
    }
    if (type == 0 /* IMAGE_BITMAP */) {
        BITMAP bm; HDC s, d, sc; HBITMAP nb; HGDIOBJ o1, o2;
        if (!GetObjectA((HBITMAP)h, sizeof bm, &bm)) return NULL;
        if (!cx) cx = bm.bmWidth;
        if (!cy) cy = bm.bmHeight;
        sc = GetDC(NULL);
        s = CreateCompatibleDC(sc); d = CreateCompatibleDC(sc);
        nb = (bm.bmBitsPixel == 1) ? CreateBitmap(cx, cy, 1, 1, NULL) : NULL;
        /* for ReactOS's common controls: as on a 32-bit display (shimapi17.c) */
        if (!nb && rexsh_ros_caller(((void *const *)&h)[-1]) && cy <= 64 && (DWORD)cx * (DWORD)cy <= 65536UL &&
            GetDeviceCaps(sc, BITSPIXEL) * GetDeviceCaps(sc, PLANES) < 32) nb = rexsh_ros_bitmap(cx, cy);
        if (!nb && (fl & 0x2000 /* LR_CREATEDIBSECTION */)) {
            DS12 q; BITMAPINFO bi; void *bits; memset(&q, 0, sizeof q); memset(&bi, 0, sizeof bi);
            bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = cx; bi.bmiHeader.biHeight = cy; bi.bmiHeader.biPlanes = 1;
            bi.bmiHeader.biBitCount = (WORD)(rex_GetObjectA((HBITMAP)h, sizeof q, &q) == (int)sizeof q && q.bm.bmBitsPixel == 32 ? 32 : 24);
            nb = rex_CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
        }
        if (!nb) nb = CreateCompatibleBitmap(sc, cx, cy);
        ReleaseDC(NULL, sc);
        if (nb && !copy32_12((HBITMAP)h, nb)) {
            HBITMAP tmp = NULL;
            o1 = rex_SelectObject(s, (HBITMAP)h);
            if (!o1 && (tmp = unselected12(d, (HBITMAP)h, &bm)) != NULL) o1 = rex_SelectObject(s, tmp);
            o2 = rex_SelectObject(d, nb);
            rex_StretchBlt(d, 0, 0, cx, cy, s, 0, 0, bm.bmWidth, bm.bmHeight, SRCCOPY);
            rex_SelectObject(s, o1); rex_SelectObject(d, o2);
            if (tmp) rex_DeleteObject(tmp);
        }
        DeleteDC(s); DeleteDC(d);
        if (nb && (fl & 8)) rex_DeleteObject((HBITMAP)h);
        return (HANDLE)nb;
    }
    SetLastError(ERROR_INVALID_PARAMETER);
    return NULL;
}
REXAPI BOOL WINAPI rex_FlashWindowEx(const UINT *fwi)
{
    typedef BOOL (WINAPI *P)(const UINT *);
    P n = (P)U32("FlashWindowEx");
    if (n) return n(fwi);
    if (!fwi) return FALSE;
    /* FLASHWINFO: cbSize, hwnd, dwFlags, uCount, dwTimeout */
    return FlashWindow((HWND)(UINT_PTR)fwi[1], fwi[2] != 0);
}
/* WNDCLASSEXW = cbSize, style, lpfnWndProc, cbClsExtra, cbWndExtra, hInstance, hIcon, hCursor,
 * hbrBackground, lpszMenuName, lpszClassName, hIconSm  ==  UINT + WNDCLASSW + HICON */
void rexsh_class_fix(WNDCLASSW *c);       /* shimapi80.c: NT 3.x class fields */
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
void rexsh_class_brush(ATOM a, HBRUSH b);                   /* shimapi474.c */
REXAPI ATOM WINAPI rex_RegisterClassExW(const BYTE *wc)
{
    typedef ATOM (WINAPI *P)(const BYTE *);
    P n = (P)U32("RegisterClassExW");
    BYTE cp[sizeof(UINT) + sizeof(WNDCLASSW) + sizeof(HICON)];
    if (!wc) return n ? n(wc) : 0;
    memcpy(cp, wc, sizeof cp);
    rexsh_class_fix((WNDCLASSW *)(cp + sizeof(UINT)));
    if (n) return n(cp);
    {
        const WNDCLASSW *c = (const WNDCLASSW *)(cp + sizeof(UINT)); ATOM a = RegisterClassW(c);
        if (a) rexsh_class_brush(a, c->hbrBackground);
        if (!a) {   /* REX_TRACE: why a class could not be registered */
            char nm[64]; int i; DWORD e = GetLastError();
            nm[0] = 0;
            if ((ULONG_PTR)c->lpszClassName >> 16) { for (i = 0; c->lpszClassName[i] && i < 63; i++) nm[i] = (char)c->lpszClassName[i]; nm[i] = 0; }
            rexsh_trace("RegisterClassExW failed", nm, e, (DWORD)c->style);
            SetLastError(e);
        }
        return a;
    }
}
void rexsh_class_told(void *wc, int uni);              /* shimapi80.c */
LPCWSTR rexsh_class_name_w(LPCWSTR cls, WCHAR *b);   /* shimapi80.c: a class atom's name (NT 3.x) */
REXAPI BOOL WINAPI rex_GetClassInfoExW(HINSTANCE hi, LPCWSTR cls0, BYTE *wc)
{
    WCHAR cb[256]; LPCWSTR cls = rexsh_class_name_w(cls0, cb);
    typedef BOOL (WINAPI *P)(HINSTANCE, LPCWSTR, BYTE *);
    P n = (P)U32("GetClassInfoExW");
    if (n) { BOOL r = n(hi, cls, wc); if (r && wc) rexsh_class_told(wc + sizeof(UINT), 1); return r; }
    if (!wc) return FALSE;
    if (!GetClassInfoW(hi, cls, (WNDCLASSW *)(wc + sizeof(UINT)))) return FALSE;
    rexsh_class_told(wc + sizeof(UINT), 1);
    if (cls != cls0) ((WNDCLASSW *)(wc + sizeof(UINT)))->lpszClassName = cls0;
    *(UINT *)wc = sizeof(UINT) + sizeof(WNDCLASSW) + sizeof(HICON);
    *(HICON *)(wc + sizeof(UINT) + sizeof(WNDCLASSW)) = NULL;
    return TRUE;
}
DWORD rexsh_kbd_active(void);                            /* shimapi403.c */
REXAPI HKL WINAPI rex_GetKeyboardLayout(DWORD th)
{
    typedef HKL (WINAPI *P)(DWORD);
    P n = (P)U32("GetKeyboardLayout");
    LANGID l = GetUserDefaultLangID(); DWORD k;
    if (n) return n(th);
    k = rexsh_kbd_active();                              /* the keyboard's own layout, not the user's language (shimapi403.c) */
    return k ? (HKL)(UINT_PTR)k : (HKL)(UINT_PTR)(((DWORD)l << 16) | l);
}
REXAPI int WINAPI rex_GetKeyboardLayoutList(int n, HKL *list)
{
    typedef int (WINAPI *P)(int, HKL *);
    P h = (P)U32("GetKeyboardLayoutList");
    if (h) return h(n, list);
    if (n >= 1 && list) list[0] = rex_GetKeyboardLayout(0);
    return 1;
}
REXAPI UINT WINAPI rex_MapVirtualKeyExW(UINT c, UINT t, HKL k)
{
    typedef UINT (WINAPI *P)(UINT, UINT, HKL);
    P h = (P)U32("MapVirtualKeyExW");
    if (h) return h(c, t, k);
    return MapVirtualKeyW(c, t);
}
REXAPI int WINAPI rex_ToUnicodeEx(UINT vk, UINT sc, const BYTE *ks, LPWSTR b, int n, UINT f, HKL k)
{
    typedef int (WINAPI *P)(UINT, UINT, const BYTE *, LPWSTR, int, UINT, HKL);
    typedef int (WINAPI *PU)(UINT, UINT, const BYTE *, LPWSTR, int, UINT);
    P h = (P)U32("ToUnicodeEx"); PU u = (PU)U32("ToUnicode");
    (void)k;
    if (h) return h(vk, sc, ks, b, n, f, k);
    if (u) return u(vk, sc, ks, b, n, f);
    {
        WORD ch = 0; int r = ToAscii(vk, sc, (BYTE *)ks, &ch, f);
        if (r > 0 && n > 0) { char c = (char)ch; MultiByteToWideChar(CP_ACP, 0, &c, 1, b, 1); }
        return r;
    }
}
REXAPI int WINAPI rex_ToAsciiEx(UINT vk, UINT sc, const BYTE *ks, LPWORD ch, UINT f, HKL k)
{
    typedef int (WINAPI *P)(UINT, UINT, const BYTE *, LPWORD, UINT, HKL);
    P h = (P)U32("ToAsciiEx");
    (void)k;
    if (h) return h(vk, sc, ks, ch, f, k);
    return ToAscii(vk, sc, (BYTE *)ks, ch, f);
}
/* NotifyWinEvent, SetWinEventHook: shimapi236.c */
REXAPI BOOL WINAPI rex_SetProcessDefaultLayout(DWORD l) { return l == 0; }
/* UpdateLayeredWindow: shimapi28.c */
/* SetWindowRgn, GetWindowRgn: shimapi28.c */
/* SendInput over keybd_event / mouse_event */
REXAPI UINT WINAPI rex_SendInput(UINT n, const BYTE *in, int cb)
{
    typedef UINT (WINAPI *P)(UINT, const BYTE *, int);
    typedef void (WINAPI *PK)(BYTE, BYTE, DWORD, ULONG_PTR);
    typedef void (WINAPI *PM)(DWORD, DWORD, DWORD, DWORD, ULONG_PTR);
    P h = (P)U32("SendInput"); PK kb = (PK)U32("keybd_event"); PM ms = (PM)U32("mouse_event");
    UINT i;
    if (h) return h(n, in, cb);
    for (i = 0; i < n; i++) {
        const BYTE *e = in + i * (UINT)cb;
        DWORD type = *(const DWORD *)e;
        if (type == 1 && kb) {           /* KEYBDINPUT: wVk wScan dwFlags time dwExtraInfo */
            WORD vk = *(const WORD *)(e + 4), sc = *(const WORD *)(e + 6); DWORD fl = *(const DWORD *)(e + 8);
            kb((BYTE)vk, (BYTE)sc, fl & 3, *(const ULONG_PTR *)(e + 16));
        } else if (type == 0 && ms) {    /* MOUSEINPUT: dx dy mouseData dwFlags time dwExtraInfo */
            const LONG *m = (const LONG *)(e + 4);
            ms((DWORD)m[3], (DWORD)m[0], (DWORD)m[1], (DWORD)m[2], *(const ULONG_PTR *)(e + 4 + 20));
        } else break;
    }
    return i;
}
/* TrackMouseEvent (Windows 98 / NT 4.0), with a timer on the tracked window.
 * One window at a time is tracked, as there is one mouse: when the next one
 * asks, the mouse has left the one before, which is told at once.  (Every
 * window had only its own timer before, and a timer that found another
 * window tracked said nothing: the menu and tool bars of Windows Forms
 * stayed lit when the mouse went from one to the other - seen on NT 3.1.) */
#define RX12_TME_ID 0x5245
#define TME12_HOVER 1
#define TME12_LEAVE 2
#define TME12_NC    0x10
typedef struct { DWORD cbSize, dwFlags; HWND hwnd; DWORD dwHoverTime; } RX12_TME;
static struct { HWND w; DWORD fl, hover, t0; POINT p0; } g_tme;
static int over12(HWND h, DWORD fl, POINT p)              /* is the mouse in the part of the window that is tracked? */
{
    RECT r; POINT c; int in;
    if (WindowFromPoint(p) != h) return 0;
    c = p; GetClientRect(h, &r); ScreenToClient(h, &c);
    in = PtInRect(&r, c);
    return (fl & TME12_NC) ? !in : in;
}
static void left12(void)
{
    HWND w = g_tme.w; DWORD fl = g_tme.fl;
    g_tme.w = NULL; g_tme.fl = 0;
    if (!w || !IsWindow(w)) return;
    KillTimer(w, RX12_TME_ID);
    if (fl & TME12_LEAVE) PostMessageA(w, (fl & TME12_NC) ? 0x02A2 /* WM_NCMOUSELEAVE */ : 0x02A3 /* WM_MOUSELEAVE */, 0, 0);
}
static VOID CALLBACK tme12(HWND h, UINT m, UINT_PTR id, DWORD t)
{
    POINT p; DWORD now;
    (void)m; (void)t;
    if (g_tme.w != h) { KillTimer(h, id); return; }
    GetCursorPos(&p);
    if (!over12(h, g_tme.fl, p)) { left12(); return; }
    if (!(g_tme.fl & TME12_HOVER)) return;
    now = GetTickCount();
    if (p.x < g_tme.p0.x - 2 || p.x > g_tme.p0.x + 2 || p.y < g_tme.p0.y - 2 || p.y > g_tme.p0.y + 2) { g_tme.p0 = p; g_tme.t0 = now; return; }
    if (now - g_tme.t0 < g_tme.hover) return;
    g_tme.fl &= ~(DWORD)TME12_HOVER;                          /* once, until it is asked for again */
    if (g_tme.fl & TME12_NC) PostMessageA(h, 0x02A0 /* WM_NCMOUSEHOVER */, (WPARAM)SendMessageA(h, WM_NCHITTEST, 0, MAKELPARAM(p.x, p.y)), MAKELPARAM(p.x, p.y));
    else {
        WPARAM k = 0;
        if (GetKeyState(VK_LBUTTON) < 0) k |= MK_LBUTTON;
        if (GetKeyState(VK_RBUTTON) < 0) k |= MK_RBUTTON;
        if (GetKeyState(VK_MBUTTON) < 0) k |= MK_MBUTTON;
        if (GetKeyState(VK_SHIFT) < 0) k |= MK_SHIFT;
        if (GetKeyState(VK_CONTROL) < 0) k |= MK_CONTROL;
        ScreenToClient(h, &p);
        PostMessageA(h, 0x02A1 /* WM_MOUSEHOVER */, k, MAKELPARAM(p.x, p.y));
    }
    if (!(g_tme.fl & TME12_LEAVE)) left12();
}
REXAPI BOOL WINAPI rex_TrackMouseEvent(RX12_TME *t)
{
    typedef BOOL (WINAPI *P)(RX12_TME *);
    P n = (P)U32("TrackMouseEvent"); DWORD f;
    /* (not COMCTL32's _TrackMouseEvent: ReactOS's, beside the program on
     * NT 3.1, calls USER32's TrackMouseEvent - which is this function: the
     * two called each other until the stack ran out, HxD's setup on NT 3.1) */
    if (n) return n(t);
    if (!t || t->cbSize < sizeof *t) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    f = t->dwFlags;
    if (f & 0x40000000UL) {                   /* TME_QUERY */
        t->dwFlags = g_tme.fl; t->hwnd = g_tme.w; t->dwHoverTime = g_tme.hover;
        return TRUE;
    }
    if (!IsWindow(t->hwnd)) { SetLastError(ERROR_INVALID_WINDOW_HANDLE); return FALSE; }
    if (f & 0x80000000UL) {                   /* TME_CANCEL: of this window, what it names */
        if (g_tme.w == t->hwnd) {
            g_tme.fl &= ~(f & (TME12_HOVER | TME12_LEAVE));
            if (!(g_tme.fl & (TME12_HOVER | TME12_LEAVE))) { KillTimer(g_tme.w, RX12_TME_ID); g_tme.w = NULL; g_tme.fl = 0; }
        }
        return TRUE;
    }
    if (g_tme.w && g_tme.w != t->hwnd) left12();
    if (g_tme.w != t->hwnd) { g_tme.w = t->hwnd; g_tme.fl = 0; if (!SetTimer(t->hwnd, RX12_TME_ID, 50, tme12)) { g_tme.w = NULL; return FALSE; } }
    g_tme.fl = (g_tme.fl & (TME12_HOVER | TME12_LEAVE)) | (f & (TME12_HOVER | TME12_LEAVE | TME12_NC));
    if (f & TME12_HOVER) {
        g_tme.hover = t->dwHoverTime && t->dwHoverTime != 0xFFFFFFFFUL ? t->dwHoverTime : 400;
        GetCursorPos(&g_tme.p0); g_tme.t0 = GetTickCount();
    }
    return TRUE;
}
/* ---- "\\.\DISPLAY1" ---------------------------------------------------------
 * GetMonitorInfo names a monitor's device "\\.\DISPLAY<n>", and a program
 * opens it with CreateDC(NULL, that name, ...).  Systems without multiple
 * monitor support - NT 3.x, NT 4.0, Windows 95, where the name comes from
 * the GetMonitorInfo below - know the screen as the driver "DISPLAY" only
 * and fail the call.  Firefox then registered no screen at all: a 0 x 0
 * screen, every dialog and secondary window clamped to 102 x 26 at
 * (-102,-26).  CreateDC / CreateIC are bound to REXSHIM on such hosts and
 * open the screen for these names. */
static int disp12a(const char *s)
{
    return s && s[0] == '\\' && s[1] == '\\' && s[2] == '.' && s[3] == '\\' &&
           (s[4] == 'D' || s[4] == 'd') && (s[5] == 'I' || s[5] == 'i') && (s[6] == 'S' || s[6] == 's') &&
           (s[7] == 'P' || s[7] == 'p') && (s[8] == 'L' || s[8] == 'l') && (s[9] == 'A' || s[9] == 'a') &&
           (s[10] == 'Y' || s[10] == 'y');
}
static int disp12w(const WCHAR *s)
{
    char a[16]; int i;
    if (!s) return 0;
    for (i = 0; i < 15 && s[i]; i++) a[i] = s[i] < 128 ? (char)s[i] : '?';
    a[i] = 0;
    return disp12a(a);
}
REXAPI HDC WINAPI rex_CreateDCA(LPCSTR drv, LPCSTR dev, LPCSTR port, const DEVMODEA *dm)
{
    if (disp12a(drv) || disp12a(dev)) return CreateDCA("DISPLAY", NULL, NULL, NULL);
    return CreateDCA(drv, dev, port, dm);
}
REXAPI HDC WINAPI rex_CreateDCW(LPCWSTR drv, LPCWSTR dev, LPCWSTR port, const DEVMODEW *dm)
{
    if (disp12w(drv) || disp12w(dev)) return CreateDCA("DISPLAY", NULL, NULL, NULL);
    return CreateDCW(drv, dev, port, dm);
}
REXAPI HDC WINAPI rex_CreateICA(LPCSTR drv, LPCSTR dev, LPCSTR port, const DEVMODEA *dm)
{
    if (disp12a(drv) || disp12a(dev)) return CreateICA("DISPLAY", NULL, NULL, NULL);
    return CreateICA(drv, dev, port, dm);
}
REXAPI HDC WINAPI rex_CreateICW(LPCWSTR drv, LPCWSTR dev, LPCWSTR port, const DEVMODEW *dm)
{
    if (disp12w(drv) || disp12w(dev)) return CreateICA("DISPLAY", NULL, NULL, NULL);
    return CreateICW(drv, dev, port, dm);
}
/* asked by RexWantsOverride (shimapi17.c) */
int rexsh_dispdc_override(const char *name)
{
    if (rexl_ncmp(name, "CreateDCA") && rexl_ncmp(name, "CreateDCW") && rexl_ncmp(name, "CreateICA") && rexl_ncmp(name, "CreateICW"))
        return 0;
    return U32("GetMonitorInfoA") == NULL;
}

typedef struct { DWORD cbSize; RECT rcMonitor, rcWork; DWORD dwFlags; WCHAR szDevice[32]; } RX12_MIW;
REXAPI BOOL WINAPI rex_GetMonitorInfoW(HANDLE mon, RX12_MIW *mi)
{
    typedef BOOL (WINAPI *P)(HANDLE, RX12_MIW *);
    P n = (P)U32("GetMonitorInfoW");
    if (n) return n(mon, mi);
    if (!mi || mi->cbSize < 40) return FALSE;
    mi->rcMonitor.left = mi->rcMonitor.top = 0;
    mi->rcMonitor.right = GetSystemMetrics(SM_CXSCREEN);
    mi->rcMonitor.bottom = GetSystemMetrics(SM_CYSCREEN);
    if (!SystemParametersInfoA(SPI_GETWORKAREA, 0, &mi->rcWork, 0) || mi->rcWork.right <= mi->rcWork.left || mi->rcWork.bottom <= mi->rcWork.top) mi->rcWork = mi->rcMonitor;
    { DWORD v = GetVersion(); if (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3) rexsh_work_get(&mi->rcWork); }
    mi->dwFlags = 1;                               /* MONITORINFOF_PRIMARY */
    if (mi->cbSize >= sizeof(RX12_MIW)) {
        static const WCHAR dn[] = { '\\','\\','.','\\','D','I','S','P','L','A','Y','1',0 };
        memcpy(mi->szDevice, dn, sizeof dn);
    }
    return TRUE;
}
/* the system timers ReactOS's comctl32 uses (98 / 95 do not export them) */
REXAPI UINT_PTR WINAPI rex_SetSystemTimer(HWND h, UINT_PTR id, UINT ms, TIMERPROC fn)
{
    typedef UINT_PTR (WINAPI *P)(HWND, UINT_PTR, UINT, TIMERPROC);
    P n = (P)U32("SetSystemTimer");
    if (n) return n(h, id, ms, fn);
    return SetTimer(h, id, ms, fn);
}
REXAPI BOOL WINAPI rex_KillSystemTimer(HWND h, UINT_PTR id)
{
    typedef BOOL (WINAPI *P)(HWND, UINT_PTR);
    P n = (P)U32("KillSystemTimer");
    if (n) return n(h, id);
    return KillTimer(h, id);
}
REXAPI BOOL WINAPI rex_User32InitializeImmEntryTable(DWORD magic) { (void)magic; return TRUE; }

/* ======================================================================== */
/*  gdi32                                                                   */
/* ======================================================================== */
/* CreateDIBSection, GetDIBColorTable, SetDIBColorTable: shimapi17.c */

/* shimapi17.c: a screen bitmap's pixels as 32-bit ones without GDI's slow
 * conversion (16 and 256 colours), and a 32-bit DIB section drawn on in place */
int rexsh_bm_get32(HBITMAP bm, int w, int h, DWORD *px);
int rexsh_bm_put32(HBITMAP bm, int w, int h, const DWORD *px);
int rexsh_dib_direct(HDC dc, RECT *c, BYTE **bits, int *h, DWORD *stride, int *topdown);
int rexsh_dib_emul(void);                                /* DIB sections are REXSHIM's: a system function sees only their stand-ins */
int rexsh_dib_rows(HDC dc, int x, int y, int w, int h, DWORD *px, int put);     /* a section's pixels as they are, no GDI */
static void bi12(BITMAPINFO *bi, int w, int h)           /* 32 bits, the top row first */
{
    memset(bi, 0, sizeof *bi);
    bi->bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi->bmiHeader.biWidth = w; bi->bmiHeader.biHeight = -h;
    bi->bmiHeader.biPlanes = 1; bi->bmiHeader.biBitCount = 32; bi->bmiHeader.biCompression = BI_RGB;
}
/* per-pixel blending through 32-bpp copies of both rectangles (*mdc and *mbm: NULL where a section's own pixels do) */
static DWORD *grab12(HDC dc, int x, int y, int w, int h, HDC *mdc, HBITMAP *mbm, BITMAPINFO *bi)
{
    DWORD *px; HGDIOBJ o;
    *mdc = NULL; *mbm = NULL; bi12(bi, w, h);
    if (rexsh_dib_emul() && (px = (DWORD *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)w * h * 4)) != NULL) { if (rexsh_dib_rows(dc, x, y, w, h, px, 0)) return px; free12(px); }
    *mdc = CreateCompatibleDC(dc);
    *mbm = rexsh_compat_bitmap(dc, w, h);
    if (!*mdc || !*mbm) return NULL;
    o = SelectObject(*mdc, *mbm);
    BitBlt(*mdc, 0, 0, w, h, dc, x, y, SRCCOPY);
    SelectObject(*mdc, o);
    px = (DWORD *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)w * h * 4);
    if (px && !rexsh_bm_get32(*mbm, w, h, px)) GetDIBits(*mdc, *mbm, 0, (UINT)h, px, bi, DIB_RGB_COLORS);
    return px;
}
static DWORD *grab_scaled12(HDC src, int sx, int sy, int sw, int sh, int w, int h, HDC *mdc, HBITMAP *mbm, BITMAPINFO *bi)
{
    DWORD *px; HGDIOBJ o;
    *mdc = NULL; *mbm = NULL; bi12(bi, w, h);
    if (rexsh_dib_emul() && sw > 0 && sh > 0 && (px = (DWORD *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)sw * sh * 4)) != NULL) {
        if (rexsh_dib_rows(src, sx, sy, sw, sh, px, 0)) {
            DWORD *q; int i, k;
            if (sw == w && sh == h) return px;
            q = (DWORD *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)w * h * 4);
            for (i = 0; q && i < h; i++) for (k = 0; k < w; k++) q[(long)i * w + k] = px[(long)(i * sh / h) * sw + k * sw / w];
            free12(px);
            return q;
        }
        free12(px);
    }
    *mdc = CreateCompatibleDC(src);
    *mbm = rexsh_compat_bitmap(src, w, h);
    if (!*mdc || !*mbm) return NULL;
    o = SelectObject(*mdc, *mbm);
    StretchBlt(*mdc, 0, 0, w, h, src, sx, sy, sw, sh, SRCCOPY);
    SelectObject(*mdc, o);
    px = (DWORD *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)w * h * 4);
    if (px && !rexsh_bm_get32(*mbm, w, h, px)) GetDIBits(*mdc, *mbm, 0, (UINT)h, px, bi, DIB_RGB_COLORS);
    return px;
}
static void put12(HDC dc, int x, int y, int w, int h, HDC mdc, HBITMAP mbm, BITMAPINFO *bi, DWORD *px)
{
    HGDIOBJ o; HDC d2; HBITMAP b2 = NULL;
    if (rexsh_dib_emul() && rexsh_dib_rows(dc, x, y, w, h, px, 1)) return;
    if (!mbm) {                                          /* (grab12 took a section's pixels, and now it is none any more) */
        if ((d2 = CreateCompatibleDC(dc)) != NULL && (b2 = rexsh_compat_bitmap(dc, w, h)) != NULL) put12(dc, x, y, w, h, d2, b2, bi, px);
        if (b2) DeleteObject(b2);
        if (d2) DeleteDC(d2);
        return;
    }
    if (!rexsh_bm_put32(mbm, w, h, px)) SetDIBits(mdc, mbm, 0, (UINT)h, px, bi, DIB_RGB_COLORS);
    o = SelectObject(mdc, mbm);
    if (rexsh_dib_emul()) rexsh_dib_pre(mdc);             /* (it may be a section itself: from its pixels into GDI's bitmap) */
    BitBlt(dc, x, y, w, h, mdc, 0, 0, SRCCOPY);
    SelectObject(mdc, o);
}
/* a 32-bit DIB section REXSHIM stands in for (shimapi17.c): the program's
 * own pixels, alpha included.  The system's bitmap behind it holds neither
 * the alpha nor, on a 16-colour display, the colours (measured on NT 3.1:
 * ReactOS's image lists draw 32-bit images through AlphaBlend from such a
 * section - every toolbar image with alpha was drawn as nothing). */
int rexsh_dib_bits(HDC dc, BYTE **bits, int *w, int *h, int *bpp, DWORD *stride, int *topdown);
void rexsh_dib_lp(HDC dc, int *x, int *y, int *w, int *h);
static int src_dib12(HDC src, int sx, int sy, int sw, int sh, int w, int h, DWORD *out)       /* 1; 0: another bitmap; -1: beyond its edges */
{
    BYTE *bits; int bw, bh, bpp, td, x, y; DWORD st;
    if (!rexsh_dib_bits(src, &bits, &bw, &bh, &bpp, &st, &td) || bpp != 32 || !bits) return 0;
    rexsh_dib_lp(src, &sx, &sy, &sw, &sh);
    if (sx < 0 || sy < 0 || sw < 0 || sh < 0 || sx + sw > bw || sy + sh > bh) return -1;        /* not all of it is there: an error, as on Windows */
    if (w == sw && h == sh) {
        for (y = 0; y < h; y++) memcpy(out + y * w, bits + st * (DWORD)(td ? sy + y : bh - 1 - (sy + y)) + 4 * sx, (size_t)w * 4);
        return 1;
    }
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) {
        int ix = sx + x * sw / w, iy = sy + y * sh / h;
        out[y * w + x] = *(const DWORD *)(bits + st * (DWORD)(td ? iy : bh - 1 - iy) + 4 * ix);
    }
    return 1;
}
/* the source's alpha needs its real 32-bpp bits: only a DIB section has them
 * (GetDIBits of Windows NT 4.0 gives them, the bitmap selected or not).  Only
 * the rows that are asked for are read. */
static int src_alpha12(HDC src, int sx, int sy, int sw, int sh, int w, int h, DWORD *out)
{
    HBITMAP b = (HBITMAP)GetCurrentObject(src, OBJ_BITMAP);
    BITMAP bm; BITMAPINFO bi; DWORD *all; int x, y, H, t, e;
    if (!b || !GetObjectA(b, sizeof bm, &bm) || bm.bmBitsPixel != 32) return 0;
    H = bm.bmHeight;
    rexsh_dib_lp(src, &sx, &sy, &sw, &sh);
    t = sy < 0 ? 0 : sy; e = sy + sh > H ? H : sy + sh;
    if (sw <= 0 || t >= e) return 0;
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); bi.bmiHeader.biWidth = bm.bmWidth;
    bi.bmiHeader.biHeight = H; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    all = (DWORD *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)bm.bmWidth * (e - t) * 4);
    if (!all) return 0;
    if (!GetDIBits(src, b, (UINT)(H - e), (UINT)(e - t), all, &bi, DIB_RGB_COLORS)) { free12(all); return 0; }     /* the bottom row first */
    if (w == sw && h == sh && sx >= 0 && sx + sw <= bm.bmWidth) {        /* as large as it is: whole rows (no two divisions for each point) */
        for (y = 0; y < h; y++) if (sy + y >= t && sy + y < e) memcpy(out + (SIZE_T)y * w, all + (SIZE_T)(e - 1 - (sy + y)) * bm.bmWidth + sx, (size_t)w * 4); else memset(out + (SIZE_T)y * w, 0, (size_t)w * 4);
        free12(all);
        return 1;
    }
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) {
        int ix = sx + x * sw / w, iy = sy + y * sh / h;
        out[y * w + x] = (ix >= 0 && iy >= t && ix < bm.bmWidth && iy < e) ? all[(e - 1 - iy) * bm.bmWidth + ix] : 0;
    }
    free12(all);
    return 1;
}
/* Only what can be seen is worked on.  Chrome's updater paints the background of its whole window, 650 x 354 points with an
 * opacity of 30 %, into the bitmap of a bar of 560 x 30, twice for each step the bar moves: all of the source was read and mixed
 * first, and on NT 3.51 the bar took 95 % of the processor - the updater's own service did not answer within NT's minute.
 * Not scaled, both in pixels: the rectangle is cut to the target's clip box before the source is asked for.  0: nothing is to be seen */
static int cut12(HDC d, int *dx, int *dy, int *dw, int *dh, HDC s, int *sx, int *sy, int *sw, int *sh)
{
    RECT c, b; BYTE *bits; int bw, bh, bpp, td, x = *sx, y = *sy, w = *sw, h = *sh; DWORD st;
    if (*dw != *sw || *dh != *sh || GetMapMode(d) != MM_TEXT || GetMapMode(s) != MM_TEXT || GetClipBox(d, &c) < NULLREGION) return 1;
    if (rexsh_dib_bits(s, &bits, &bw, &bh, &bpp, &st, &td)) {      /* (a source that is not all there is an error, seen or not) */
        rexsh_dib_lp(s, &x, &y, &w, &h);
        if (x < 0 || y < 0 || x + w > bw || y + h > bh) return 1;
    }
    SetRect(&b, *dx, *dy, *dx + *dw, *dy + *dh);
    if (!IntersectRect(&c, &c, &b)) return 0;
    *sx += c.left - *dx; *sy += c.top - *dy; *dx = c.left; *dy = c.top; *dw = *sw = c.right - c.left; *dh = *sh = c.bottom - c.top;
    return 1;
}
/* MSIMG32's function where the system has MSIMG32 (Windows 98): never a
 * copy beside the program - ReactOS's MSIMG32, which RetroExtender gives
 * programs, calls GDI32's GdiAlphaBlend, which on a host without it is
 * REXSHIM's own: a loop */
static FARPROC msimg12(const char *fn)
{
    HMODULE m = GetModuleHandleA("MSIMG32.DLL"); char mp[MAX_PATH], sd[MAX_PATH]; UINT n;
    if (!m) return NULL;
    n = GetSystemDirectoryA(sd, MAX_PATH);
    if (!n || n >= MAX_PATH || !GetModuleFileNameA(m, mp, MAX_PATH) || lstrlenA(mp) <= (int)n || (mp[n] != '\\' && mp[n] != '/')) return NULL;
    mp[n] = 0;                                         /* (no CompareStringA: NT 3.1's KERNEL32 has none) */
    if (lstrcmpiA(mp, sd)) return NULL;
    return host12("MSIMG32.DLL", fn);
}
void *rexsh_dib_pre(HDC dc); void rexsh_dib_post(void *d);
/* n pixels of s over d.  Two channels at once; x/255 as (x + x/256 + 128)/256 */
#define RB12 0x00FF00FFUL
static DWORD mul12(DWORD c, DWORD a)                     /* all four channels times a (0..255) */
{
    DWORD l = (c & RB12) * a + 0x00800080UL, h = ((c >> 8) & RB12) * a + 0x00800080UL;
    l = ((l + ((l >> 8) & RB12)) >> 8) & RB12; h = (h + ((h >> 8) & RB12)) & 0xFF00FF00UL;
    return l | h;
}
static DWORD add12(DWORD a, DWORD b)                     /* no channel beyond 255 */
{
    DWORD l = (a & RB12) + (b & RB12), h = ((a >> 8) & RB12) + ((b >> 8) & RB12), c;
    c = l & 0x01000100UL; l = (l | (c - (c >> 8))) & RB12; c = h & 0x01000100UL; h = (h | (c - (c >> 8))) & RB12;
    return l | (h << 8);
}
static DWORD mix12(DWORD s, DWORD a, DWORD d)            /* s times a and d times the rest, divided once: rounded as Windows does */
{
    DWORD b = 255 - a, l = (s & RB12) * a + (d & RB12) * b + 0x00800080UL, h = ((s >> 8) & RB12) * a + ((d >> 8) & RB12) * b + 0x00800080UL;
    return ((l + ((l >> 8) & RB12)) >> 8 & RB12) | ((h + ((h >> 8) & RB12)) & 0xFF00FF00UL);
}
static void blend12(DWORD *d, const DWORD *s, int n, DWORD sca, int premul)
{
    int i;
    if (premul) for (i = 0; i < n; i++) {
        DWORD S = s[i], a;
        if (!S) continue;
        if (sca != 255) S = mul12(S, sca);
        a = S >> 24;
        d[i] = a == 255 ? S : a ? add12(S, mul12(d[i], 255 - a)) : add12(S, d[i]);
    } else for (i = 0; i < n; i++) d[i] = sca == 255 ? s[i] : mix12(s[i], sca, d[i]);
}
/* A display of 16 colours has nothing between a line and what is below it: half transparent teal over the grey of a dialog
 * is nearest to that grey, and the thin lines today's icons are made of were not there (the globe and the "i" of Rufus
 * 4.16, Windows 95 and NT 3.1).  A point at least three eighths there that would come out as what was below it, or as a
 * grey the picture has not, gets the picture's own colour. */
static DWORD near16_12(DWORD c)
{
    static const DWORD C[16] = { 0, 0x800000UL, 0x8000UL, 0x808000UL, 0x80UL, 0x800080UL, 0x8080UL, 0x808080UL, 0xC0C0C0UL, 0xFF0000UL, 0xFF00UL, 0xFFFF00UL, 0xFFUL, 0xFF00FFUL, 0xFFFFUL, 0xFFFFFFUL };
    int i, k = 0; long best = 0x7FFFFFFFL, r, g, b, q;
    for (i = 0; i < 16; i++) {
        r = (long)((c >> 16) & 255) - (long)((C[i] >> 16) & 255); g = (long)((c >> 8) & 255) - (long)((C[i] >> 8) & 255); b = (long)(c & 255) - (long)(C[i] & 255);
        q = r * r + g * g + b * b; if (q < best) { best = q; k = i; }
    }
    return C[k];
}
static int grey12(DWORD c) { return ((c >> 16) & 255) == ((c >> 8) & 255) && ((c >> 8) & 255) == (c & 255); }
/* The colour is chosen here, not left to the driver: Windows 95's VGA driver makes light grey of what is nearest to dark
 * grey (39,126,182 at one half over 192,192,192). */
static void seen12(DWORD *n, const DWORD *was, const DWORD *s, int cnt)      /* s: premultiplied */
{
    int i;
    for (i = 0; i < cnt; i++) {
        DWORD a = s[i] >> 24, c, r, g, b, q;
        if (!s[i]) continue;
        q = near16_12(n[i] & 0xFFFFFFUL);
        if (a >= 0x60) {
            r = ((s[i] >> 16) & 255) * 255 / a; g = ((s[i] >> 8) & 255) * 255 / a; b = (s[i] & 255) * 255 / a;
            c = near16_12(((r > 255 ? 255 : r) << 16) | ((g > 255 ? 255 : g) << 8) | (b > 255 ? 255 : b));
            if (q == near16_12(was[i] & 0xFFFFFFUL) || (grey12(q) && !grey12(c))) q = c;
        }
        n[i] = q;
    }
}
static BOOL WINAPI impl12_GdiAlphaBlend(HDC d, int dx, int dy, int dw, int dh, HDC s, int sx, int sy, int sw, int sh, DWORD bf)
{
    typedef BOOL (WINAPI *P)(HDC, int, int, int, int, HDC, int, int, int, int, DWORD);
    P n = (P)G32("GdiAlphaBlend");
    BYTE sca = (BYTE)(bf >> 16), fmt = (BYTE)(bf >> 24), *bits;
    HDC m1 = NULL, m2 = NULL; HBITMAP b1 = NULL, b2 = NULL; BITMAPINFO i1, i2; RECT c, b; DWORD st;
    DWORD *dp, *sp = NULL; int x, y, w, h, H, td, solid, ok = FALSE; void *p17;
    /* Not Windows 98's own: with a picture that is stored from the top down it reads in front of the first line (Notepad++
     * fell at its start: MSIMG32.DLL+1f0e, the source at the picture's address less 3A18h). */
    if (!n && !(GetVersion() & 0x80000000UL)) n = (P)msimg12("AlphaBlend");
    if (n && !rexsh_dib_emul()) return n(d, dx, dy, dw, dh, s, sx, sy, sw, sh, bf);
    if (dw <= 0 || dh <= 0) return FALSE;
    if (!sca) return TRUE;                               /* nothing to see of it */
    if (!cut12(d, &dx, &dy, &dw, &dh, s, &sx, &sy, &sw, &sh)) return TRUE;
    /* the source's pixels */
    sp = (DWORD *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)dw * dh * 4);
    if (!sp) return FALSE;
    if ((x = src_dib12(s, sx, sy, sw, sh, dw, dh, sp)) < 0) { free12(sp); SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (!x && !src_alpha12(s, sx, sy, sw, sh, dw, dh, sp)) {               /* (32 bits: the pixels themselves, with their alpha) */
        free12(sp); sp = grab_scaled12(s, sx, sy, sw, sh, dw, dh, &m2, &b2, &i2);
        if (b2) DeleteObject(b2);
        if (m2) DeleteDC(m2);
        if (!sp) return FALSE;
    }
    /* what of it is visible: not beyond the clip box, not its empty edges
     * (a highlight or a shadow is mostly empty) */
    SetRect(&b, 0, 0, dw, dh);
    if (GetClipBox(d, &c) >= NULLREGION) {
        OffsetRect(&c, -dx, -dy);
        if (!IntersectRect(&b, &b, &c)) { free12(sp); return TRUE; }
    }
    solid = sca == 255;
    if (fmt & 1) {
        int l = b.right, r = b.left - 1, t = b.bottom, o = b.top - 1;
        for (y = b.top; y < b.bottom; y++) {
            const DWORD *p = sp + y * dw; int any = 0;
            for (x = b.left; x < b.right; x++) {
                if ((p[x] >> 24) != 255) solid = 0;
                if (p[x]) { any = 1; if (x < l) l = x; if (x > r) r = x; }
            }
            if (any) { if (y < t) t = y; o = y; }
        }
        if (r < l) { free12(sp); return TRUE; }
        SetRect(&b, l, t, r + 1, o + 1);
    }
    w = b.right - b.left; h = b.bottom - b.top;
    if (rexsh_dib_direct(d, &c, &bits, &H, &st, &td)) {  /* a 32-bit DIB section: in its own colours */
        int x0 = dx + b.left, y0 = dy + b.top, x1 = dx + b.right, y1 = dy + b.bottom;
        if (x0 < c.left) x0 = c.left;
        if (y0 < c.top) y0 = c.top;
        if (x1 > c.right) x1 = c.right;
        if (y1 > c.bottom) y1 = c.bottom;
        for (y = y0; y < y1 && x1 > x0; y++) blend12((DWORD *)(bits + st * (DWORD)(td ? y : H - 1 - y)) + x0, sp + (y - dy) * dw + (x0 - dx), x1 - x0, sca, fmt & 1);
        free12(sp);
        return TRUE;
    }
    /* another section (24 or 16 bits, or a display's own 256 or 16 colours):
     * in its own pixels too, without a bitmap in between */
    if (rexsh_dib_emul() && (dp = (DWORD *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)w * h * 4)) != NULL) {
        ok = rexsh_dib_rows(d, dx + b.left, dy + b.top, w, h, dp, 0);
        if (ok) {
            for (y = 0; y < h; y++) blend12(dp + y * w, sp + (b.top + y) * dw + b.left, w, sca, fmt & 1);
            rexsh_dib_rows(d, dx + b.left, dy + b.top, w, h, dp, 1);
        }
        free12(dp);
        if (ok) { free12(sp); return TRUE; }
    }
    p17 = rexsh_dib_pre(d);
    if (solid) {                                         /* it covers everything: what is below is not asked for */
        m1 = CreateCompatibleDC(d); b1 = rexsh_compat_bitmap(d, w, h); dp = (DWORD *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)w * h * 4);
        memset(&i1, 0, sizeof i1); i1.bmiHeader.biSize = sizeof i1.bmiHeader; i1.bmiHeader.biWidth = w; i1.bmiHeader.biHeight = -h; i1.bmiHeader.biPlanes = 1; i1.bmiHeader.biBitCount = 32;
        if (!m1 || !b1) { free12(dp); dp = NULL; }
    } else dp = grab12(d, dx + b.left, dy + b.top, w, h, &m1, &b1, &i1);
    if (dp) {
        int few = !solid && (fmt & 1) && sca == 255 && GetDeviceCaps(d, BITSPIXEL) * GetDeviceCaps(d, PLANES) == 4; DWORD *was = few ? (DWORD *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)w * 4) : NULL;
        for (y = 0; y < h; y++) {
            if (was) memcpy(was, dp + y * w, (size_t)w * 4);
            blend12(dp + y * w, sp + (b.top + y) * dw + b.left, w, sca, fmt & 1);
            if (was) seen12(dp + y * w, was, sp + (b.top + y) * dw + b.left, w);
        }
        free12(was);
        put12(d, dx + b.left, dy + b.top, w, h, m1, b1, &i1, dp);
        ok = TRUE;
    }
    rexsh_dib_post(p17);
    free12(dp); free12(sp);
    if (b1) DeleteObject(b1);
    if (m1) DeleteDC(m1);
    return ok;
}
REXAPI BOOL WINAPI rex_AlphaBlend(HDC d, int dx, int dy, int dw, int dh, HDC s, int sx, int sy, int sw, int sh, DWORD bf)
{ return rex_GdiAlphaBlend(d, dx, dy, dw, dh, s, sx, sy, sw, sh, bf); }
static BOOL WINAPI impl12_TransparentBlt(HDC d, int dx, int dy, int dw, int dh, HDC s, int sx, int sy, int sw, int sh, UINT key)
{
    typedef BOOL (WINAPI *P)(HDC, int, int, int, int, HDC, int, int, int, int, UINT);
    P n = (P)msimg12("TransparentBlt");
    HDC m1 = NULL, m2 = NULL; HBITMAP b1 = NULL, b2 = NULL; BITMAPINFO i1, i2;
    DWORD *dp, *sp, k32; int k, tot;
    if (!n) n = (P)G32("GdiTransparentBlt");
    if (n) return n(d, dx, dy, dw, dh, s, sx, sy, sw, sh, key);
    if (dw <= 0 || dh <= 0) return FALSE;
    dp = grab12(d, dx, dy, dw, dh, &m1, &b1, &i1);
    sp = grab_scaled12(s, sx, sy, sw, sh, dw, dh, &m2, &b2, &i2);
    if (m2) { COLORREF q = GetNearestColor(s, key); if (q != CLR_INVALID) key = q; }      /* (a bitmap of the display's: the key as it is stored there) */
    k32 = ((key & 0xFF) << 16) | (key & 0xFF00) | ((key >> 16) & 0xFF);   /* COLORREF -> BGR */
    if (dp && sp) {
        tot = dw * dh;
        for (k = 0; k < tot; k++) if ((sp[k] & 0xFFFFFF) != k32) dp[k] = sp[k];
        put12(d, dx, dy, dw, dh, m1, b1, &i1, dp);
    }
    free12(dp); free12(sp);
    if (b1) DeleteObject(b1);
    if (b2) DeleteObject(b2);
    if (m1) DeleteDC(m1);
    if (m2) DeleteDC(m2);
    return dp && sp;
}

REXAPI DWORD WINAPI rex_GetLayout(HDC dc) { typedef DWORD (WINAPI *P)(HDC); P n = (P)G32("GetLayout"); return n ? n(dc) : 0; }
REXAPI int WINAPI rex_GetTextCharsetInfo(HDC dc, LPVOID sig, DWORD fl)
{
    typedef int (WINAPI *P)(HDC, LPVOID, DWORD);
    P n = (P)G32("GetTextCharsetInfo");
    TEXTMETRICA tm;
    if (n) return n(dc, sig, fl);
    if (sig) memset(sig, 0, 24);
    if (GetTextMetricsA(dc, &tm)) return tm.tmCharSet;
    return DEFAULT_CHARSET;
}
REXAPI BOOL WINAPI rex_TranslateCharsetInfo(DWORD *src, LPVOID cs, DWORD fl)
{
    typedef BOOL (WINAPI *P)(DWORD *, LPVOID, DWORD);
    P n = (P)G32("TranslateCharsetInfo");
    /* CHARSETINFO: UINT ciCharset, UINT ciACP, FONTSIGNATURE fs (24 bytes) */
    static const struct { UINT cs, cp; DWORD fs0; } t[] = {
        { 0, 1252, 1 }, { 238, 1250, 2 }, { 204, 1251, 4 }, { 161, 1253, 8 }, { 162, 1254, 16 },
        { 177, 1255, 32 }, { 178, 1256, 64 }, { 186, 1257, 128 }, { 163, 1258, 256 }, { 222, 874, 0x10000 },
        { 128, 932, 0x20000 }, { 134, 936, 0x40000 }, { 129, 949, 0x80000 }, { 136, 950, 0x100000 },
    };
    UINT *o = (UINT *)cs; int i; DWORD v = (DWORD)(UINT_PTR)src;
    if (n) return n(src, cs, fl);
    if (!o) return FALSE;
    for (i = 0; i < (int)(sizeof t / sizeof t[0]); i++) {
        int hit = (fl == 1 /* TCI_SRCCHARSET */ && t[i].cs == v) || (fl == 2 /* TCI_SRCCODEPAGE */ && t[i].cp == v) ||
                  (fl == 3 /* TCI_SRCFONTSIG */ && src && (src[0] & t[i].fs0));
        if (hit) { memset(o, 0, 32); o[0] = t[i].cs; o[1] = t[i].cp; o[2] = t[i].fs0; return TRUE; }
    }
    return FALSE;
}
REXAPI DWORD WINAPI rex_GdiGetCodePage(HDC dc)
{
    typedef DWORD (WINAPI *P)(HDC);
    P n = (P)G32("GdiGetCodePage");
    UINT cs[8];
    if (n) return n(dc);
    if (rex_TranslateCharsetInfo((DWORD *)(UINT_PTR)rex_GetTextCharsetInfo(dc, NULL, 0), cs, 1)) return cs[1];
    return GetACP();
}
REXAPI LONG WINAPI rex_GdiGetCharDimensions(HDC dc, TEXTMETRICW *tm, LONG *h)
{
    typedef LONG (WINAPI *P)(HDC, TEXTMETRICW *, LONG *);
    P n = (P)G32("GdiGetCharDimensions");
    static const char ab[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";
    SIZE sz; TEXTMETRICA t;
    if (n) return n(dc, tm, h);
    if (!GetTextMetricsA(dc, &t)) return 0;
    if (tm) { memset(tm, 0, sizeof *tm); tm->tmHeight = t.tmHeight; tm->tmAscent = t.tmAscent; tm->tmDescent = t.tmDescent;
              tm->tmAveCharWidth = t.tmAveCharWidth; tm->tmMaxCharWidth = t.tmMaxCharWidth; tm->tmCharSet = t.tmCharSet; }
    if (h) *h = t.tmHeight;
    if (!GetTextExtentPointA(dc, ab, 52, &sz)) return 0;
    return (sz.cx / 26 + 1) / 2;
}
REXAPI BOOL WINAPI rex_GetCharWidthInfo(HDC dc, LPVOID info)
{
    typedef BOOL (WINAPI *P)(HDC, LPVOID);
    P n = (P)G32("GetCharWidthInfo");
    if (n) return n(dc, info);
    if (info) memset(info, 0, 16);       /* lsb, rsb, unused: no overhang data */
    return info != NULL;
}
/* GetGlyphIndices, GetCharWidthI, GetCharABCWidthsI: shimapi18.c */
/* AddFontMemResourceEx: shimapi27.c */
/* EnumFontFamiliesExW over EnumFontFamiliesW: the Ex structures add the
 * script's name and the font's signature, and a font is told once for each of
 * its scripts (shimapi336.c) */
typedef int (CALLBACK *RX12_FEW)(const LOGFONTW *, const TEXTMETRICW *, DWORD, LPARAM);
typedef struct { RX12_FEW fn; LPARAM lp; BYTE charset; } RX12_FE;
int rexsh_font_script(const LOGFONTW *lf, int tt, int *k, BYTE *cs, const char **name, DWORD *sig);
static int CALLBACK fe12(const LOGFONTW *lf, const TEXTMETRICW *tm, DWORD type, LPARAM p)
{
    RX12_FE *c = (RX12_FE *)p;
    BYTE elf[sizeof(LOGFONTW) + 64 * 2 + 32 * 2 + 32 * 2];     /* ENUMLOGFONTEXW */
    BYTE ntm[sizeof(TEXTMETRICW) + 16 + 24 + 8];                /* NEWTEXTMETRICEXW */
    int k = 0, i, r = 1; BYTE cs; const char *name; DWORD sig[6]; WCHAR *s = (WCHAR *)(elf + sizeof(LOGFONTW) + 64 * 2 + 32 * 2);
    while (r && rexsh_font_script(lf, (type & TRUETYPE_FONTTYPE) != 0, &k, &cs, &name, sig)) {
        if (c->charset != DEFAULT_CHARSET && cs != c->charset) continue;
        memset(elf, 0, sizeof elf); memset(ntm, 0, sizeof ntm);
        memcpy(elf, lf, sizeof(LOGFONTW) + 64 * 2 + 32 * 2);       /* ENUMLOGFONTW part */
        memcpy(ntm, tm, sizeof(TEXTMETRICW) + 16);                 /* NEWTEXTMETRICW part */
        ((LOGFONTW *)elf)->lfCharSet = cs; ((TEXTMETRICW *)ntm)->tmCharSet = cs;
        for (i = 0; name[i] && i < 31; i++) s[i] = (WCHAR)name[i];
        memcpy(ntm + sizeof(TEXTMETRICW) + 16, sig, sizeof sig);
        r = c->fn((const LOGFONTW *)elf, (const TEXTMETRICW *)ntm, type, c->lp);
    }
    return r;
}
REXAPI int WINAPI rex_EnumFontFamiliesExW(HDC dc, LOGFONTW *lf, RX12_FEW fn, LPARAM lp, DWORD fl)
{
    typedef int (WINAPI *P)(HDC, LOGFONTW *, RX12_FEW, LPARAM, DWORD);
    P h = (P)G32("EnumFontFamiliesExW");
    RX12_FE c;
    if (h) return h(dc, lf, fn, lp, fl);
    c.fn = fn; c.lp = lp; c.charset = lf ? lf->lfCharSet : DEFAULT_CHARSET;
    return EnumFontFamiliesW(dc, (lf && lf->lfFaceName[0]) ? lf->lfFaceName : NULL, (FONTENUMPROCW)fe12, (LPARAM)&c);
}
REXAPI BOOL WINAPI rex_GetTransform(HDC dc, DWORD t, XFORM *x)
{
    typedef BOOL (WINAPI *P)(HDC, DWORD, XFORM *);
    P h = (P)G32("GetTransform");
    if (h) return h(dc, t, x);
    if (!x) return FALSE;
    x->eM11 = 1.0f; x->eM12 = 0; x->eM21 = 0; x->eM22 = 1.0f; x->eDx = 0; x->eDy = 0;   /* identity */
    return TRUE;
}

/* ======================================================================== */
/*  shell32                                                                 */
/* ======================================================================== */
int rexsh_folder_fallback(int csidl, int create, char *out);   /* shimapi10.c */
REXAPI BOOL WINAPI rex_SHGetSpecialFolderPathW(HWND h, LPWSTR out, int csidl, BOOL create)
{
    typedef BOOL (WINAPI *P)(HWND, LPWSTR, int, BOOL);
    typedef HRESULT (WINAPI *PF)(HWND, int, HANDLE, DWORD, LPWSTR);
    P n = (P)host12("SHELL32.DLL", "SHGetSpecialFolderPathW");
    PF f = (PF)host12("SHELL32.DLL", "SHGetFolderPathW");
    char a[MAX_PATH];
    if (n && n(h, out, csidl, create)) return TRUE;
    if (n && (GetVersion() & 0x80000000UL) == 0 && LOBYTE(LOWORD(GetVersion())) >= 5) return FALSE;      /* (older shells do not know all the numbers) */
    if (f && f(h, csidl | (create ? 0x8000 : 0), NULL, 0, out) == S_OK) return TRUE;
    if (!rexsh_folder_fallback(csidl, create, a)) return FALSE;
    MultiByteToWideChar(CP_ACP, 0, a, -1, out, MAX_PATH);
    return TRUE;
}
REXAPI UINT WINAPI rex_ExtractIconExW(LPCWSTR file, int idx, HICON *large, HICON *sm, UINT n)
{
    typedef UINT (WINAPI *P)(LPCWSTR, int, HICON *, HICON *, UINT);
    typedef HICON (WINAPI *PE)(HINSTANCE, LPCWSTR, UINT);
    P h = (P)host12("SHELL32.DLL", "ExtractIconExW");
    PE ex = (PE)host12("SHELL32.DLL", "ExtractIconW");
    UINT i;
    { static int nt; char a[200]; a[0] = 0;
      if (nt++ < 40) { if (file) WideCharToMultiByte(CP_ACP, 0, file, -1, a, sizeof a, NULL, NULL); rexsh_trace("ExtractIconExW", a, (DWORD)idx, n); } }
    if (h) return h(file, idx, large, sm, n);
    if (!ex) return 0;
    if (idx == -1 && !large && !sm) return (UINT)(UINT_PTR)ex(GetModuleHandleA(NULL), file, (UINT)-1);
    for (i = 0; i < n; i++) {                           /* each in its size (shimapi146.c) */
        int k = idx < -1 ? idx - (int)i : idx + (int)i;
        HICON l = large ? rexsh_extract_icon(file, k, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON)) : NULL, s = sm ? rexsh_extract_icon(file, k, 16, 16) : NULL;
        if ((large && !l) || (sm && !s)) { if (l) DestroyIcon(l); if (s) DestroyIcon(s); break; }
        if (large) large[i] = l;
        if (sm) sm[i] = s;
    }
    if (i || idx < -1) return i;
    for (i = 0; i < n; i++) {
        HICON ic = ex(GetModuleHandleA(NULL), file, (UINT)(idx + (int)i));
        if ((UINT_PTR)ic <= 1) break;
        /* NT 3.x has no small icons: the large one made small (Process
         * Explorer's process list showed no icons, the names moved right) */
        if (sm) sm[i] = (HICON)rex_CopyImage(ic, 1 /* IMAGE_ICON */, 16, 16, 0);
        if (large) large[i] = ic; else DestroyIcon(ic);
    }
    return i;
}
REXAPI void WINAPI rex_SHAddToRecentDocs(UINT f, LPCVOID p) { (void)f; (void)p; }
REXAPI UINT_PTR WINAPI rex_SHAppBarMessage(DWORD m, LPVOID d)
{
    typedef UINT_PTR (WINAPI *P)(DWORD, LPVOID);
    P h = (P)host12("SHELL32.DLL", "SHAppBarMessage");
    (void)m; (void)d;
    return h ? h(m, d) : 0;
}
/* Shell_NotifyIcon: shimapi46.c */
HRESULT rexsh_desktop_folder(void **out);
REXAPI HRESULT WINAPI rex_SHGetDesktopFolder(void **f)
{
    typedef HRESULT (WINAPI *P)(void **);
    P h = (P)host12("SHELL32.DLL", "SHGetDesktopFolder");
    if (h) return h(f);
    return rexsh_desktop_folder(f);                /* no shell namespace before NT 4: shimapi262.c's */
}
/* SHGetFolderLocation: shimapi50.c */
/* SHGetMalloc: an IMalloc over the task allocator (CoTaskMemAlloc), the one
 * REXSHIM's PIDLs and strings come from */
LPVOID WINAPI rex_CoTaskMemAlloc(SIZE_T n);
LPVOID WINAPI rex_CoTaskMemRealloc(LPVOID p, SIZE_T n);
void WINAPI rex_CoTaskMemFree(LPVOID p);
typedef struct { void **vt; } RX12_MALLOC;
static HRESULT WINAPI im_qi(RX12_MALLOC *t, REFIID r, void **o) { (void)r; *o = t; return S_OK; }
static ULONG WINAPI im_ref(RX12_MALLOC *t) { (void)t; return 1; }
static void *WINAPI im_alloc(RX12_MALLOC *t, SIZE_T n) { (void)t; return rex_CoTaskMemAlloc(n); }
static void *WINAPI im_realloc(RX12_MALLOC *t, void *p, SIZE_T n) { (void)t; return rex_CoTaskMemRealloc(p, n); }
static void WINAPI im_free(RX12_MALLOC *t, void *p) { (void)t; if (p) rex_CoTaskMemFree(p); }
static SIZE_T WINAPI im_size(RX12_MALLOC *t, void *p) { (void)t; return p ? HeapSize(GetProcessHeap(), 0, p) : (SIZE_T)-1; }
static int WINAPI im_did(RX12_MALLOC *t, void *p) { (void)t; return p ? 1 : -1; }
static void WINAPI im_min(RX12_MALLOC *t) { (void)t; }
static void *g_imvt[] = { (void *)im_qi, (void *)im_ref, (void *)im_ref, (void *)im_alloc, (void *)im_realloc,
                          (void *)im_free, (void *)im_size, (void *)im_did, (void *)im_min };
static RX12_MALLOC g_im = { g_imvt };
REXAPI HRESULT WINAPI rex_SHGetMalloc(void **m)
{
    typedef HRESULT (WINAPI *P)(void **);
    typedef HRESULT (WINAPI *PC)(DWORD, void **);
    P h = (P)host12("SHELL32.DLL", "SHGetMalloc");
    PC cg = (PC)host12("OLE32.DLL", "CoGetMalloc");
    if (h) return h(m);
    if (!m) return E_INVALIDARG;
    if (cg && cg(1 /* MEMCTX_TASK */, m) == S_OK && *m) return S_OK;   /* the allocator of CoTaskMemAlloc */
    *m = &g_im;
    return S_OK;
}

/* ======================================================================== */
/*  ole32 / oleaut32                                                        */
/* ======================================================================== */
REXAPI HRESULT WINAPI rex_CoSetProxyBlanket(void *p, DWORD a, DWORD b, LPWSTR c, DWORD d, DWORD e, void *f, DWORD g)
{
    typedef HRESULT (WINAPI *P)(void *, DWORD, DWORD, LPWSTR, DWORD, DWORD, void *, DWORD);
    P h = (P)host12("OLE32.DLL", "CoSetProxyBlanket");
    if (h) return h(p, a, b, c, d, e, f, g);
    return S_OK;                                   /* in-process objects: nothing to secure */
}
REXAPI HRESULT WINAPI rex_CoLockObjectExternal(void *u, BOOL l, BOOL r)
{
    typedef HRESULT (WINAPI *P)(void *, BOOL, BOOL);
    P h = (P)host12("OLE32.DLL", "CoLockObjectExternal");
    if (h) return h(u, l, r);
    return S_OK;
}
REXAPI HRESULT WINAPI rex_OleLockRunning(void *u, BOOL l, BOOL r)
{
    typedef HRESULT (WINAPI *P)(void *, BOOL, BOOL);
    P h = (P)host12("OLE32.DLL", "OleLockRunning");
    if (h) return h(u, l, r);
    return S_OK;
}
REXAPI BOOL WINAPI rex_IsAccelerator(HACCEL a, int n, LPMSG m, WORD *cmd)
{
    typedef BOOL (WINAPI *P)(HACCEL, int, LPMSG, WORD *);
    P h = (P)host12("OLE32.DLL", "IsAccelerator");
    if (h) return h(a, n, m, cmd);
    return FALSE;
}
REXAPI HANDLE WINAPI rex_OleCreateMenuDescriptor(HMENU m, LPVOID w)
{
    typedef HANDLE (WINAPI *P)(HMENU, LPVOID);
    P h = (P)host12("OLE32.DLL", "OleCreateMenuDescriptor");
    if (h) return h(m, w);
    return NULL;
}
REXAPI HRESULT WINAPI rex_OleDestroyMenuDescriptor(HANDLE d)
{
    typedef HRESULT (WINAPI *P)(HANDLE);
    P h = (P)host12("OLE32.DLL", "OleDestroyMenuDescriptor");
    if (h) return h(d);
    return S_OK;
}
REXAPI HRESULT WINAPI rex_OleTranslateAccelerator(void *f, void *fi, LPMSG m)
{
    typedef HRESULT (WINAPI *P)(void *, void *, LPMSG);
    P h = (P)host12("OLE32.DLL", "OleTranslateAccelerator");
    if (h) return h(f, fi, m);
    return S_FALSE;
}
REXAPI BSTR WINAPI rex_SysAllocStringByteLen(LPCSTR s, UINT n)
{
    typedef BSTR (WINAPI *P)(LPCSTR, UINT);
    P h = (P)host12("OLEAUT32.DLL", "SysAllocStringByteLen");
    DWORD *b;
    if (h) return h(s, n);
    b = (DWORD *)HeapAlloc(GetProcessHeap(), 0, 4 + n + 2);
    if (!b) return NULL;
    b[0] = n;
    if (s) memcpy(b + 1, s, n); else memset(b + 1, 0, n);
    ((BYTE *)(b + 1))[n] = 0; ((BYTE *)(b + 1))[n + 1] = 0;
    return (BSTR)(b + 1);
}
REXAPI UINT WINAPI rex_SysStringByteLen(BSTR s)
{
    typedef UINT (WINAPI *P)(BSTR);
    P h = (P)host12("OLEAUT32.DLL", "SysStringByteLen");
    if (h) return h(s);
    return s ? ((DWORD *)s)[-1] : 0;
}
REXAPI HRESULT WINAPI rex_VariantCopy(void *d, const void *s)
{
    typedef HRESULT (WINAPI *P)(void *, const void *);
    P h = (P)host12("OLEAUT32.DLL", "VariantCopy");
    USHORT vt;
    if (h) return h(d, s);
    if (!d || !s) return E_INVALIDARG;
    if (d != s) {
        if (*(USHORT *)d == 8 /* VT_BSTR */) {
            BSTR b = *(BSTR *)((BYTE *)d + 8);
            if (b) HeapFree(GetProcessHeap(), 0, (DWORD *)b - 1);
        }
        memcpy(d, s, 16);
    }
    vt = *(const USHORT *)s;
    if (vt == 8) {
        BSTR b = *(BSTR *)((const BYTE *)s + 8);
        *(BSTR *)((BYTE *)d + 8) = b ? rex_SysAllocStringByteLen((LPCSTR)b, ((DWORD *)b)[-1]) : NULL;
    } else if (vt == 13 || vt == 9) {              /* VT_UNKNOWN / VT_DISPATCH: AddRef */
        void **u = *(void ***)((BYTE *)d + 8);
        if (u) ((ULONG (WINAPI *)(void *))(*(void ***)u)[1])(u);
    } else if (vt & 0x6000) {                      /* arrays / byref: not deep-copied */
        return (HRESULT)0x80020008L;               /* DISP_E_BADVARTYPE */
    }
    return S_OK;
}

/* ======================================================================== */
/*  advapi32 / psapi / iphlpapi / powrprof / propsys                        */
/* ======================================================================== */
REXAPI LONG WINAPI rex_RegDeleteKeyExW(HKEY k, LPCWSTR sub, REGSAM sam, DWORD r)
{
    typedef LONG (WINAPI *P)(HKEY, LPCWSTR, REGSAM, DWORD);
    P h = (P)host12("ADVAPI32.DLL", "RegDeleteKeyExW");
    (void)sam; (void)r;
    if (h) return h(k, sub, sam, r);
    return RegDeleteKeyW(k, sub);
}
BOOL rexsh_ace(PACL a, DWORD rev, BYTE type, BYTE flags, DWORD mask, PSID sid);
REXAPI BOOL WINAPI rex_AddAuditAccessAceEx(PACL a, DWORD rev, DWORD fl, DWORD mask, PSID sid, BOOL okay, BOOL bad)
{
    typedef BOOL (WINAPI *P)(PACL, DWORD, DWORD, DWORD, PSID, BOOL, BOOL);
    P h = (P)host12("ADVAPI32.DLL", "AddAuditAccessAceEx");
    if (h) return h(a, rev, fl, mask, sid, okay, bad);
    return rexsh_ace(a, rev, 2, (BYTE)((fl & 0x1F) | (okay ? 0x40 : 0) | (bad ? 0x80 : 0)), mask, sid);     /* SYSTEM_AUDIT_ACE_TYPE */
}
REXAPI BOOL WINAPI rex_AddAccessAllowedAceEx(PACL a, DWORD rev, DWORD fl, DWORD mask, PSID sid)
{
    typedef BOOL (WINAPI *P)(PACL, DWORD, DWORD, DWORD, PSID);
    typedef BOOL (WINAPI *P0)(PACL, DWORD, DWORD, PSID);
    typedef BOOL (WINAPI *PG)(PACL, DWORD, LPVOID *);
    P h = (P)host12("ADVAPI32.DLL", "AddAccessAllowedAceEx");
    P0 o = (P0)host12("ADVAPI32.DLL", "AddAccessAllowedAce");
    PG g = (PG)host12("ADVAPI32.DLL", "GetAce");
    if (h) return h(a, rev, fl, mask, sid);
    if (!o || !g) return rexsh_ace(a, rev, 0, (BYTE)fl, mask, sid);   /* 9x: ADVAPI32 has only stubs (shimapi24.c) */
    if (!o || !o(a, rev, mask, sid)) return FALSE;
    if (fl && g) {                       /* set the inheritance flags of the new (last) ACE */
        BYTE *ace; WORD cnt = *(WORD *)((BYTE *)a + 4);
        if (cnt && g(a, cnt - 1, (LPVOID *)&ace)) ace[1] = (BYTE)fl;
    }
    return TRUE;
}
REXAPI BOOL WINAPI rex_AddAccessDeniedAceEx(PACL a, DWORD rev, DWORD fl, DWORD mask, PSID sid)
{
    typedef BOOL (WINAPI *P)(PACL, DWORD, DWORD, DWORD, PSID);
    typedef BOOL (WINAPI *P0)(PACL, DWORD, DWORD, PSID);
    typedef BOOL (WINAPI *PG)(PACL, DWORD, LPVOID *);
    P h = (P)host12("ADVAPI32.DLL", "AddAccessDeniedAceEx");
    P0 o = (P0)host12("ADVAPI32.DLL", "AddAccessDeniedAce");
    PG g = (PG)host12("ADVAPI32.DLL", "GetAce");
    if (h) return h(a, rev, fl, mask, sid);
    if (!o || !g) return rexsh_ace(a, rev, 1, (BYTE)fl, mask, sid);   /* 9x: ADVAPI32 has only stubs (shimapi24.c) */
    if (!o || !o(a, rev, mask, sid)) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    if (fl && g) {
        BYTE *ace; WORD cnt = *(WORD *)((BYTE *)a + 4);
        if (cnt && g(a, cnt - 1, (LPVOID *)&ace)) ace[1] = (BYTE)fl;
    }
    return TRUE;
}
REXAPI BOOL WINAPI rex_GetCurrentHwProfileA(LPVOID hw)
{
    typedef BOOL (WINAPI *P)(LPVOID);
    P h = (P)host12("ADVAPI32.DLL", "GetCurrentHwProfileA");
    BYTE *b = (BYTE *)hw;
    if (h) return h(hw);
    if (!b) return FALSE;
    /* HW_PROFILE_INFOA: DWORD dwDockInfo; CHAR guid[39]; CHAR name[80] */
    memset(b, 0, 4 + 39 + 80);
    *(DWORD *)b = 4;                               /* DOCKINFO_USER_SUPPLIED */
    memcpy(b + 4, "{00000000-0000-0000-0000-000000000000}", 38);
    memcpy(b + 43, "Profile 1", 9);
    return TRUE;
}
/* psapi's GetProcessMemoryInfo; without PSAPI.DLL from the system's counters (shimapi29.c) */
BOOL rexps_memory_info(HANDLE p, DWORD *pmc, DWORD cb);
BOOL rexps_memory_asked(BOOL (WINAPI *f)(HANDLE, PVOID, DWORD), HANDLE p, DWORD *pmc, DWORD cb);
REXAPI BOOL WINAPI rex_GetProcessMemoryInfo(HANDLE p, DWORD *pmc, DWORD cb)
{
    typedef BOOL (WINAPI *P)(HANDLE, DWORD *, DWORD);
    P h = (P)host12("PSAPI.DLL", "GetProcessMemoryInfo");
    if (!h) h = (P)host12("KERNEL32.DLL", "K32GetProcessMemoryInfo");
    if (h) return rexps_memory_asked((BOOL (WINAPI *)(HANDLE, PVOID, DWORD))h, p, pmc, cb);
    return rexps_memory_info(p, pmc, cb);
}
/* GetIfEntry: shimapi43.c */
REXAPI BOOLEAN WINAPI rex_SetSuspendState(BOOLEAN hib, BOOLEAN force, BOOLEAN wake)
{
    typedef BOOLEAN (WINAPI *P)(BOOLEAN, BOOLEAN, BOOLEAN);
    P h = (P)host12("POWRPROF.DLL", "SetSuspendState");
    (void)hib; (void)force; (void)wake;
    if (h) return h(hib, force, wake);
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}
REXAPI HRESULT WINAPI rex_PropVariantChangeType(void *d, const void *s, DWORD f, USHORT vt)
{ (void)d; (void)s; (void)f; (void)vt; return (HRESULT)0x80004001L; }
REXAPI int WINAPI rex_PropVariantCompareEx(const void *a, const void *b, int u, int f)
{ (void)u; (void)f; return (a && b) ? memcmp(a, b, 16) : 0; }

/* ======================================================================== */
/*  functions programs import by ordinal (rexpe maps them to these names)   */
/* ======================================================================== */
REXAPI HANDLE WINAPI rex_LoadImageW(HINSTANCE hi, LPCWSTR n, UINT t, int cx, int cy, UINT fl);
REXAPI HICON WINAPI rex_LoadIconW(HINSTANCE hi, LPCWSTR n);
/* comctl32 #381 / #380 (Vista): an icon at the system's small / large size */
REXAPI HRESULT WINAPI rex_LoadIconMetric(HINSTANCE hi, LPCWSTR name, int lims, HICON *out)
{
    int cx = rex_GetSystemMetrics(lims ? SM_CXICON : 49 /* SM_CXSMICON */);
    int cy = rex_GetSystemMetrics(lims ? SM_CYICON : 50 /* SM_CYSMICON */);
    if (!out) return E_INVALIDARG;
    if (!cx) { cx = lims ? 32 : 16; cy = cx; }
    *out = (HICON)rex_LoadImageW(hi, name, IMAGE_ICON, cx, cy, 0);   /* (alpha, PNG images) */
    if (!*out) *out = rex_LoadIconW(hi, name);
    return *out ? S_OK : E_FAIL;
}
REXAPI HANDLE WINAPI rex_LoadImageW(HINSTANCE hi, LPCWSTR n, UINT t, int cx, int cy, UINT fl);
REXAPI HICON WINAPI rex_LoadIconW(HINSTANCE hi, LPCWSTR n);
REXAPI HRESULT WINAPI rex_LoadIconWithScaleDown(HINSTANCE hi, LPCWSTR name, int cx, int cy, HICON *out)
{
    if (!out) return E_INVALIDARG;
    *out = (HICON)rex_LoadImageW(hi, name, IMAGE_ICON, cx, cy, 0);   /* shimapi41.c: PNG images too */
    if (!*out) *out = rex_LoadIconW(hi, name);
    return *out ? S_OK : E_FAIL;
}
/* shell32 #100: no shell policies on these systems */
REXAPI DWORD WINAPI rex_SHRestricted(DWORD rest) { (void)rest; return 0; }

/* On a host without CreateDIBSection the drawing shims above take part in
   the DIB section synchronisation of shimapi17.c like the system's own
   drawing functions do. */
void *rexsh_dib_pre(HDC dc); void rexsh_dib_post(void *d);
/* 95, 98, ME: the system's own, with a rectangle it can write to.  One in read-only memory,
 * where compilers put constant data, is refused by 98 (measured: src/test/rodata.c). */
static int rect9x12(const char *fn, HDC dc, LPRECT rc, UINT a, UINT b, UINT adjust, BOOL *r)
{
    typedef BOOL (WINAPI *P)(HDC, LPRECT, UINT, UINT); P f; RECT c;
    if (!(GetVersion() & 0x80000000UL) || !rc) return 0;
    f = (P)GetProcAddress(GetModuleHandleA("USER32.DLL"), fn); if (!f) return 0;
    c = *rc; *r = f(dc, &c, a, b); if (b & adjust) *rc = c;
    return 1;
}
REXAPI BOOL WINAPI rex_DrawEdge(HDC dc, LPRECT rc, UINT edge, UINT fl)
{
    void *p17; BOOL r17;
    if (rect9x12("DrawEdge", dc, rc, edge, fl, 0x2000 /* BF_ADJUST */, &r17)) return r17;
    p17 = rexsh_dib_pre(dc);
    r17 = impl12_DrawEdge(dc, rc, edge, fl);
    rexsh_dib_post(p17);
    return r17;
}
REXAPI BOOL WINAPI rex_DrawFrameControl(HDC dc, LPRECT rc, UINT type, UINT st)
{
    void *p17; BOOL r17;
    if (rect9x12("DrawFrameControl", dc, rc, type, st, 0x2000 /* DFCS_ADJUSTRECT */, &r17)) return r17;
    p17 = rexsh_dib_pre(dc);
    r17 = impl12_DrawFrameControl(dc, rc, type, st);
    rexsh_dib_post(p17);
    return r17;
}
REXAPI BOOL WINAPI rex_DrawStateW(HDC dc, HBRUSH br, RX12_DSP fn, LPARAM l, WPARAM w, int x, int y, int cx, int cy, UINT fl)
{
    void *p17; BOOL r17;
    p17 = rexsh_dib_pre(dc);
    r17 = impl12_DrawStateW(dc, br, fn, l, w, x, y, cx, cy, fl);
    rexsh_dib_post(p17);
    return r17;
}
REXAPI int WINAPI rex_DrawTextExW(HDC dc, LPWSTR s, int n, LPRECT r, UINT f, LPVOID dtp)
{
    void *p17; int r17;
    p17 = rexsh_dib_pre(dc);
    r17 = impl12_DrawTextExW(dc, s, n, r, f, dtp);
    rexsh_dib_post(p17);
    return r17;
}
REXAPI BOOL WINAPI rex_DrawIconEx(HDC dc, int x, int y, HICON ic, int cx, int cy, UINT step, HBRUSH bg, UINT fl)
{
    void *p17; BOOL r17;
    p17 = rexsh_dib_pre(dc);
    r17 = impl12_DrawIconEx(dc, x, y, ic, cx, cy, step, bg, fl);
    rexsh_dib_post(p17);
    return r17;
}
REXAPI BOOL WINAPI rex_GdiAlphaBlend(HDC d, int dx, int dy, int dw, int dh, HDC s, int sx, int sy, int sw, int sh, DWORD bf)
{
    GTR("AlphaBlend", d, s, 10, dx);
    rexsh_dib_pre(s);                                    /* (the target: in there, when GDI draws on it) */
    return impl12_GdiAlphaBlend(d, dx, dy, dw, dh, s, sx, sy, sw, sh, bf);
}
REXAPI BOOL WINAPI rex_TransparentBlt(HDC d, int dx, int dy, int dw, int dh, HDC s, int sx, int sy, int sw, int sh, UINT key)
{
    void *p17; BOOL r17;
    GTR("TransparentBlt", d, s, 10, dx);
    rexsh_dib_pre(s);
    p17 = rexsh_dib_pre(d);
    r17 = impl12_TransparentBlt(d, dx, dy, dw, dh, s, sx, sy, sw, sh, key);
    rexsh_dib_post(p17);
    return r17;
}
