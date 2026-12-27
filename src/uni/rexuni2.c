/*
 * rexuni2.c - REXUNI.DLL batch 2: characters, string and picture resources,
 *             message boxes
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * (Window classes, procedures, messages and window text: rexuni8.c.)
 */
#include <windows.h>
#include "rex.h"
#include "rexlegacy.h"

#define U
#include "unidev.h"
static int w2a(LPCWSTR w, char *a, int acap)
{
    int n = WideCharToMultiByte(CP_ACP, 0, w, -1, a, acap, NULL, NULL);
    if (n > 4 && a[0] == '\\' && a[1] == '\\' && a[2] == '?') { undev(a); n = lstrlenA(a) + 1; }
    return n;
}
static int a2w(const char *a, LPWSTR w, int wcap)
{ return MultiByteToWideChar(CP_ACP, 0, a, -1, w, wcap); }
static int is_intres(const void *p) { return ((ULONG_PTR)p >> 16) == 0; }
/* a numeric resource ID of 8000h or more: REXSETUP lowered it to ID & 7FFFh
 * on Windows 9x (rexpe_low_resids), which cannot load an image with such
 * IDs - looked up under the lowered ID when the original is not found */
static LPCSTR low_resid(const void *n)
{
    ULONG_PTR v = (ULONG_PTR)n;
    return ((v >> 16) == 0 && v >= 0x8000) ? (LPCSTR)(v & 0x7FFF) : NULL;
}

U int WINAPI rexu_GetClassNameW(HWND h, LPWSTR buf, int cch)
{ char a[256]; int n=GetClassNameA(h,a,sizeof a); a2w(a,buf,cch); return n; }

/* ---- characters (case and types: rexuni10.c) ----------------------------- */
U LPWSTR WINAPI rexu_CharNextW(LPCWSTR s){ return (LPWSTR)(*s ? s+1 : s); }
U LPWSTR WINAPI rexu_CharPrevW(LPCWSTR start, LPCWSTR cur){ return (LPWSTR)(cur>start ? cur-1 : start); }

/* ---- resources ---------------------------------------------------------- */
/* A string table is UTF-16 in the file: read there and not through
 * LoadStringA, which gives 1023 characters of the code page at most.  With no
 * length (0) the caller gets a pointer to the string itself (measured on
 * Windows 95: Wine's CRYPT32 in REXNET.DLL copies the names of its
 * certificate attributes that way - it copied from an address that was never
 * set, and Notepad++ ended there). */
U int WINAPI rexu_LoadStringW(HINSTANCE inst, UINT id, LPWSTR buf, int cch)
{
    HRSRC r; const WCHAR *p, *e; int i, n;
    if (!buf) return 0;
    if (HIWORD(id) == 0xFFFF) id = (UINT)-(int)id;
    r = FindResourceA(inst, MAKEINTRESOURCEA((LOWORD(id) >> 4) + 1), (LPCSTR)RT_STRING);
    p = r ? (const WCHAR *)LockResource(LoadResource(inst, r)) : NULL;
    if (!p) return 0;
    e = p + SizeofResource(inst, r) / sizeof(WCHAR);
    for (i = (int)(id & 15); i && p < e; i--) p += *p + 1;
    if (p >= e || (n = *p) == 0 || p + 1 + n > e) { if (cch > 0) buf[0] = 0; return 0; }
    if (!cch) { *(const WCHAR **)buf = p + 1; return n; }
    if (n > cch - 1) n = cch - 1;
    if (n < 0) return 0;
    memcpy(buf, p + 1, (size_t)n * sizeof(WCHAR)); buf[n] = 0;
    return n;
}
U HICON WINAPI rexu_LoadIconW(HINSTANCE inst, LPCWSTR name)
{
    char a[256]; HICON r;
    if (is_intres(name)) {
        r = LoadIconA(inst, (LPCSTR)name);
        if (!r && inst && low_resid(name)) r = LoadIconA(inst, low_resid(name));
        return r;
    }
    w2a(name, a, sizeof a); return LoadIconA(inst, a);
}
U HCURSOR WINAPI rexu_LoadCursorW(HINSTANCE inst, LPCWSTR name)
{
    char a[256]; HCURSOR r;
    if (is_intres(name)) {
        r = LoadCursorA(inst, (LPCSTR)name);
        if (!r && inst && low_resid(name)) r = LoadCursorA(inst, low_resid(name));
        return r;
    }
    w2a(name, a, sizeof a); return LoadCursorA(inst, a);
}
U int WINAPI rexu_MessageBoxExW(HWND h, LPCWSTR t, LPCWSTR c, UINT ty, WORD lang)
{ char ta[2048],ca[256]; if(t)w2a(t,ta,sizeof ta); if(c)w2a(c,ca,sizeof ca);
  return MessageBoxExA(h, t?ta:NULL, c?ca:NULL, ty, lang); }
