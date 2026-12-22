/*
 * rexuni2.c - REXUNI.DLL batch 2: characters, string and picture resources,
 *             message boxes
 * by ages2001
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

/* ---- char helpers (ASCII-correct) -------------------------------------- */
U LPWSTR WINAPI rexu_CharUpperW(LPWSTR s)
{
    if (is_intres(s)) { WCHAR c=(WCHAR)(ULONG_PTR)s; if(c>='a'&&c<='z') c-=32; return (LPWSTR)(ULONG_PTR)c; }
    { LPWSTR p=s; for(;*p;p++) if(*p>='a'&&*p<='z') *p-=32; return s; }
}
U LPWSTR WINAPI rexu_CharLowerW(LPWSTR s)
{
    if (is_intres(s)) { WCHAR c=(WCHAR)(ULONG_PTR)s; if(c>='A'&&c<='Z') c+=32; return (LPWSTR)(ULONG_PTR)c; }
    { LPWSTR p=s; for(;*p;p++) if(*p>='A'&&*p<='Z') *p+=32; return s; }
}
U LPWSTR WINAPI rexu_CharNextW(LPCWSTR s){ return (LPWSTR)(*s ? s+1 : s); }
U LPWSTR WINAPI rexu_CharPrevW(LPCWSTR start, LPCWSTR cur){ return (LPWSTR)(cur>start ? cur-1 : start); }

/* ---- resources ---------------------------------------------------------- */
U int WINAPI rexu_LoadStringW(HINSTANCE inst, UINT id, LPWSTR buf, int cch)
{ char a[1024]; int n=LoadStringA(inst,id,a,sizeof a); if(n<=0) return 0; a2w(a,buf,cch); return lstrlenW(buf); }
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
