/*
 * rexuni2.c - REXUNI.DLL window-system Unicode (*W) layer
 * by ages2001
 *
 * The harder half of a Win9x Unicode layer: the windowing *W APIs.  Strategy
 * is the proven "register as ANSI, thunk the text-bearing messages" approach:
 * a window class registered with RegisterClassW is created as an ANSI class, so
 * the window receives ANSI messages, and the text APIs (Get/SetWindowTextW,
 * WM_SETTEXT/WM_GETTEXT, LoadStringW ...) convert at the boundary.  This is
 * transparent for the ASCII range and degrades gracefully beyond it - the same
 * compromise unicows makes on 9x.  Correct-by-fallback, C89.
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

/* ---- class registration (register as ANSI) ----------------------------- */
/* rexuni5.c: common-control translation and procedure wrapping */
int rexu5_send(HWND h, UINT m, WPARAM wp, LPARAM lp, LRESULT *res);
LRESULT CALLBACK rexu5_wndthunk(HWND h, UINT m, WPARAM wp, LPARAM lp);
void rexu5_register(ATOM a, WNDPROC app);
LPARAM rexu5_cs_original(LPARAM lp);

U ATOM WINAPI rexu_RegisterClassW(const WNDCLASSW *wc)
{
    WNDCLASSA a; char cls[256], menu[256]; ATOM at;
    CopyMemory(&a, wc, sizeof a);       /* same layout up to the string ptrs  */
    a.lpfnWndProc = rexu5_wndthunk;     /* A notifications -> W for the app   */
    a.lpszClassName = NULL; a.lpszMenuName = NULL;
    if (wc->lpszClassName) {
        if (is_intres(wc->lpszClassName)) a.lpszClassName = (LPCSTR)wc->lpszClassName;
        else { w2a(wc->lpszClassName, cls, sizeof cls); a.lpszClassName = cls; }
    }
    if (wc->lpszMenuName) {
        if (is_intres(wc->lpszMenuName)) a.lpszMenuName = (LPCSTR)wc->lpszMenuName;
        else { w2a(wc->lpszMenuName, menu, sizeof menu); a.lpszMenuName = menu; }
    }
    at = RegisterClassA(&a);
    rexu5_register(at, wc->lpfnWndProc);
    return at;
}
U ATOM WINAPI rexu_RegisterClassExW(const WNDCLASSEXW *wc)
{
    WNDCLASSEXA a; char cls[256], menu[256]; ATOM at;
    CopyMemory(&a, wc, sizeof a);
    a.lpfnWndProc = rexu5_wndthunk;
    a.lpszClassName = NULL; a.lpszMenuName = NULL;
    if (wc->lpszClassName) {
        if (is_intres(wc->lpszClassName)) a.lpszClassName = (LPCSTR)wc->lpszClassName;
        else { w2a(wc->lpszClassName, cls, sizeof cls); a.lpszClassName = cls; }
    }
    if (wc->lpszMenuName) {
        if (is_intres(wc->lpszMenuName)) a.lpszMenuName = (LPCSTR)wc->lpszMenuName;
        else { w2a(wc->lpszMenuName, menu, sizeof menu); a.lpszMenuName = menu; }
    }
    {   /* RegisterClassExA is absent on NT 3.1: fall back to RegisterClassA */
        typedef ATOM (WINAPI *PFN)(const WNDCLASSEXA *);
        PFN f = (PFN)rexl_proc("USER32.DLL", "RegisterClassExA");
        WNDCLASSA o;
        if (f) { at = f(&a); rexu5_register(at, wc->lpfnWndProc); return at; }
        o.style = a.style; o.lpfnWndProc = a.lpfnWndProc;
        o.cbClsExtra = a.cbClsExtra; o.cbWndExtra = a.cbWndExtra;
        o.hInstance = a.hInstance; o.hIcon = a.hIcon; o.hCursor = a.hCursor;
        o.hbrBackground = a.hbrBackground; o.lpszMenuName = a.lpszMenuName;
        o.lpszClassName = a.lpszClassName;
        at = RegisterClassA(&o);
        rexu5_register(at, wc->lpfnWndProc);
        return at;
    }
}
U BOOL WINAPI rexu_UnregisterClassW(LPCWSTR cls, HINSTANCE inst)
{ char a[256]; if(is_intres(cls)) return UnregisterClassA((LPCSTR)cls,inst);
  w2a(cls,a,sizeof a); return UnregisterClassA(a,inst); }

U HWND WINAPI rexu_CreateWindowExW(DWORD ex, LPCWSTR cls, LPCWSTR title, DWORD style,
    int x, int y, int w, int h, HWND parent, HMENU menu, HINSTANCE inst, LPVOID param)
{
    char ac[256], at[512]; LPCSTR pc, pt = NULL;
    if (is_intres(cls)) pc = (LPCSTR)cls;
    else { w2a(cls, ac, sizeof ac); pc = ac; }
    if (title) { w2a(title, at, sizeof at); pt = at; }
    return CreateWindowExA(ex, pc, pt, style, x, y, w, h, parent, menu, inst, param);
}

/* ---- window procs ------------------------------------------------------- */
/* Our windows are registered as ANSI, so the system delivers ANSI messages to
 * the application's window procedure.  When that procedure forwards an
 * unhandled message here, it is already ANSI - so DefWindowProcW must NOT
 * convert, it simply forwards to DefWindowProcA.  (Text conversion happens only
 * when the *application* calls a *W entry point with wide data - see
 * rexu_SendMessageW / rexu_SetWindowTextW.) */
U LRESULT WINAPI rexu_DefWindowProcW(HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    if ((m == WM_NCCREATE || m == WM_CREATE) && lp) lp = rexu5_cs_original(lp);
    else if ((m == WM_CHAR || m == WM_SYSCHAR) && wp >= 0x80) {   /* back to ANSI */
        WCHAR u = (WCHAR)wp; char c = 0;
        WideCharToMultiByte(CP_ACP, 0, &u, 1, &c, 1, NULL, NULL);
        wp = (WPARAM)(unsigned char)c;
    }
    return DefWindowProcA(h, m, wp, lp);
}
U LRESULT WINAPI rexu_DefDlgProcW(HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    if ((m == WM_NCCREATE || m == WM_CREATE) && lp) lp = rexu5_cs_original(lp);
    else if ((m == WM_CHAR || m == WM_SYSCHAR) && wp >= 0x80) {   /* back to ANSI */
        WCHAR u = (WCHAR)wp; char c = 0;
        WideCharToMultiByte(CP_ACP, 0, &u, 1, &c, 1, NULL, NULL);
        wp = (WPARAM)(unsigned char)c;
    }
    return DefDlgProcA(h, m, wp, lp);
}
U LRESULT WINAPI rexu_CallWindowProcW(WNDPROC prev, HWND h, UINT m, WPARAM wp, LPARAM lp)
{ return CallWindowProcA(prev, h, m, wp, lp); }

/* ---- messages (thunk the text ones) ------------------------------------ */
static LRESULT msg_w2a_send(HWND h, UINT m, WPARAM wp, LPARAM lp, int post)
{
    LRESULT res;
    if (!post && rexu5_send(h, m, wp, lp, &res)) return res;
    if (m == WM_SETTEXT && lp) {
        char a[1024]; LRESULT r; w2a((LPCWSTR)lp, a, sizeof a);
        r = post ? PostMessageA(h,m,wp,(LPARAM)a) : SendMessageA(h,m,wp,(LPARAM)a);
        return r;
    }
    if (m == WM_GETTEXT && lp && !post) {
        char a[1024]; LRESULT n;
        n = SendMessageA(h, WM_GETTEXT, (WPARAM)sizeof a, (LPARAM)a);
        a2w(a, (LPWSTR)lp, (int)wp);
        return n;
    }
    return post ? PostMessageA(h,m,wp,lp) : SendMessageA(h,m,wp,lp);
}
U LRESULT WINAPI rexu_SendMessageW(HWND h, UINT m, WPARAM wp, LPARAM lp)
{ return msg_w2a_send(h,m,wp,lp,0); }
U BOOL WINAPI rexu_PostMessageW(HWND h, UINT m, WPARAM wp, LPARAM lp)
{ return (BOOL)msg_w2a_send(h,m,wp,lp,1); }
U BOOL WINAPI rexu_GetMessageW(LPMSG msg, HWND h, UINT f1, UINT f2)
{ return GetMessageA(msg,h,f1,f2); }
U BOOL WINAPI rexu_PeekMessageW(LPMSG msg, HWND h, UINT f1, UINT f2, UINT rm)
{ return PeekMessageA(msg,h,f1,f2,rm); }
U LRESULT WINAPI rexu_DispatchMessageW(const MSG *msg)
{ return DispatchMessageA(msg); }
U BOOL WINAPI rexu_PostThreadMessageW(DWORD tid, UINT m, WPARAM wp, LPARAM lp)
{ return PostThreadMessageA(tid,m,wp,lp); }

/* ---- window text -------------------------------------------------------- */
U int WINAPI rexu_GetWindowTextW(HWND h, LPWSTR buf, int cch)
{ char a[1024]; int n=GetWindowTextA(h,a,sizeof a); a2w(a,buf,cch); return (buf&&cch)?lstrlenW(buf):n; }
U BOOL WINAPI rexu_SetWindowTextW(HWND h, LPCWSTR s)
{ char a[1024]; if(s) w2a(s,a,sizeof a); return SetWindowTextA(h, s?a:NULL); }
U int WINAPI rexu_GetWindowTextLengthW(HWND h)
{ return GetWindowTextLengthA(h); }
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
