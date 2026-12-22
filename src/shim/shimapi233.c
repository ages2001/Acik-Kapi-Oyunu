/*
 * shimapi233.c - RetroExtender shim, batch 233: USER32 and GDI32 - desktops by wide names, gamma, screens that turn, small questions
 * by ages2001
 *
 *   user32    OpenDesktopW OpenWindowStationW (Windows NT 3.5; NT 3.1 has the A forms)
 *             SetUserObjectInformationA/W GetGuiResources BlockInput ChangeWindowMessageFilter
 *             GetAutoRotationState Get/SetDisplayAutoRotationPreferences RegisterDeviceNotificationA
 *             GetMouseMovePointsEx MB_GetString
 *   gdi32     Get/SetDeviceGammaRamp (Windows NT 3.5) GdiGradientFill CreateFontIndirectExA/W
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#include "rexfix.h"

#ifndef REXAPI
#define REXAPI
#endif
static BOOL no233(DWORD e) { SetLastError(e); return FALSE; }
static int nine233(void) { return (GetVersion() & 0x80000000UL) != 0; }
#define U233(P, n) P f = (P)rexl_proc("USER32.DLL", n)
#define G233(P, n) P f = (P)rexl_proc("GDI32.DLL", n)

/* ---- desktops and window stations ------------------------------------------ */
/* Windows NT 3.1 has them with fewer arguments: a name and the rights to open one
 * (USER32 76a1bbd6, 76a24536), a name to make a window station; its
 * CreateDesktop wants a structure nobody has described (76a243a6: five words),
 * so no second desktop there.  rexfix.h tells the two forms apart. */
REXAPI HANDLE WINAPI rex_OpenDesktopA(LPCSTR n, DWORD fl, BOOL inh, DWORD acc)
{ typedef HANDLE (WINAPI *P2)(LPCSTR, DWORD); if (!rexfix("OpenDesktopA")) return (HANDLE)OpenDesktopA((LPSTR)n, fl, inh, acc); if (!n) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; } return ((P2)OpenDesktopA)(n, acc); }
REXAPI HANDLE WINAPI rex_OpenWindowStationA(LPCSTR n, BOOL inh, DWORD acc)
{ typedef HANDLE (WINAPI *P2)(LPCSTR, DWORD); if (!rexfix("OpenWindowStationA")) return (HANDLE)OpenWindowStationA((LPSTR)n, inh, acc); if (!n) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; } return ((P2)OpenWindowStationA)(n, acc); }
REXAPI HANDLE WINAPI rex_CreateWindowStationA(LPCSTR n, DWORD fl, DWORD acc, LPSECURITY_ATTRIBUTES sa)
{ if (!rexfix("CreateWindowStationA")) return (HANDLE)CreateWindowStationA((LPSTR)n, fl, acc, sa); SetLastError(ERROR_NOT_SUPPORTED); return NULL; }
REXAPI HANDLE WINAPI rex_CreateDesktopA(LPCSTR n, LPCSTR dev, LPVOID dm, DWORD fl, DWORD acc, LPSECURITY_ATTRIBUTES sa)
{ if (!rexfix("CreateDesktopA")) return (HANDLE)CreateDesktopA((LPSTR)n, (LPSTR)dev, (LPDEVMODEA)dm, fl, acc, sa); SetLastError(n && !dev && !dm ? ERROR_NOT_SUPPORTED : ERROR_INVALID_PARAMETER); return NULL; }
static char *nar233(const WCHAR *w, char *a) { if (!w) return NULL; a[0] = 0; WideCharToMultiByte(CP_ACP, 0, w, -1, a, MAX_PATH, NULL, NULL); a[MAX_PATH - 1] = 0; return a; }
REXAPI HANDLE WINAPI rex_OpenDesktopW(LPCWSTR n, DWORD fl, BOOL inh, DWORD acc)
{ typedef HANDLE (WINAPI *P)(LPCWSTR, DWORD, BOOL, DWORD); U233(P, "OpenDesktopW"); char a[MAX_PATH]; return f && !nine233() ? f(n, fl, inh, acc) : rex_OpenDesktopA(nar233(n, a), fl, inh, acc); }
REXAPI HANDLE WINAPI rex_OpenWindowStationW(LPCWSTR n, BOOL inh, DWORD acc)
{ typedef HANDLE (WINAPI *P)(LPCWSTR, BOOL, DWORD); U233(P, "OpenWindowStationW"); char a[MAX_PATH]; return f && !nine233() ? f(n, inh, acc) : rex_OpenWindowStationA(nar233(n, a), inh, acc); }
/* UOI_FLAGS: may programs started from here have the handle (NT 3.1 made it so
 * or not when it was opened).  UOI_TIMERPROC_EXCEPTION_SUPPRESSION (Windows 8):
 * nothing catches an exception in a timer's function here, so "do not" is so. */
REXAPI BOOL WINAPI rex_SetUserObjectInformationW(HANDLE h, int cls, PVOID p, DWORD n)
{
    typedef BOOL (WINAPI *P)(HANDLE, int, PVOID, DWORD); U233(P, "SetUserObjectInformationW");
    if (cls == 7) { if (n != 4 || !p) return no233(ERROR_INVALID_PARAMETER); if (LOBYTE(LOWORD(GetVersion())) < 6) return *(BOOL *)p ? no233(ERROR_NOT_SUPPORTED) : TRUE; }
    if (f) return f(h, cls, p, n);
    if (!h) return no233(ERROR_INVALID_HANDLE);
    if (cls != 1 || !p || n < 3 * sizeof(DWORD)) return no233(ERROR_INVALID_PARAMETER);
    return *(BOOL *)p ? no233(ERROR_NOT_SUPPORTED) : TRUE;
}
REXAPI BOOL WINAPI rex_SetUserObjectInformationA(HANDLE h, int cls, PVOID p, DWORD n) { return rex_SetUserObjectInformationW(h, cls, p, n); }

/* ---- small questions --------------------------------------------------------- */
/* how many GDI or USER objects a program has: the systems before Windows 98 and 2000 do not count */
REXAPI DWORD WINAPI rex_GetGuiResources(HANDLE h, DWORD what)
{ typedef DWORD (WINAPI *P)(HANDLE, DWORD); U233(P, "GetGuiResources"); DWORD x; if (f) return f(h, what); if (h != GetCurrentProcess() && !GetExitCodeProcess(h, &x)) return 0; return (DWORD)no233(what > 4 || what == 3 ? ERROR_INVALID_PARAMETER : ERROR_NOT_SUPPORTED); }
/* keeping keyboard and mouse from the user needs the input system of Windows 98 and 2000; giving them back is no work */
REXAPI BOOL WINAPI rex_BlockInput(BOOL on) { typedef BOOL (WINAPI *P)(BOOL); U233(P, "BlockInput"); if (f) return f(on); return on ? no233(ERROR_NOT_SUPPORTED) : TRUE; }
/* messages from programs with fewer rights: before Windows Vista every program may send every message, and there are no such programs to keep out */
REXAPI BOOL WINAPI rex_ChangeWindowMessageFilter(UINT m, DWORD how) { (void)m; return how == 1 || how == 2 ? TRUE : no233(ERROR_INVALID_PARAMETER); }
/* a screen that turns itself: there is no sensor */
REXAPI BOOL WINAPI rex_GetAutoRotationState(PDWORD st) { if (!st) return no233(ERROR_INVALID_PARAMETER); *st = 0x10 /* AR_NOSENSOR */; return TRUE; }
static DWORD g_turn233;
REXAPI BOOL WINAPI rex_GetDisplayAutoRotationPreferences(PDWORD o) { if (!o) return no233(ERROR_INVALID_PARAMETER); *o = g_turn233; return TRUE; }
REXAPI BOOL WINAPI rex_SetDisplayAutoRotationPreferences(DWORD o) { if (o & ~0xFUL) return no233(ERROR_INVALID_PARAMETER); g_turn233 = o; return TRUE; }                /* ("which way up I like it") */
HANDLE WINAPI rex_RegisterDeviceNotificationW(HANDLE r, LPVOID flt, DWORD fl);
REXAPI HANDLE WINAPI rex_RegisterDeviceNotificationA(HANDLE r, LPVOID flt, DWORD fl) { typedef HANDLE (WINAPI *P)(HANDLE, LPVOID, DWORD); U233(P, "RegisterDeviceNotificationA"); return f ? f(r, flt, fl) : rex_RegisterDeviceNotificationW(r, flt, fl); }
/* where the mouse was: nothing keeps that here */
typedef struct { int x, y; DWORD t; ULONG_PTR ex; } MMP233;
REXAPI int WINAPI rex_GetMouseMovePointsEx(UINT cb, const MMP233 *in, MMP233 *out, int n, DWORD res)
{ typedef int (WINAPI *P)(UINT, const MMP233 *, MMP233 *, int, DWORD); U233(P, "GetMouseMovePointsEx"); if (f) return f(cb, in, out, n, res); SetLastError(cb != sizeof *in || n < 0 || n > 64 || (res != 1 && res != 2) ? ERROR_INVALID_PARAMETER : !in || (n && !out) ? ERROR_NOACCESS : 1171 /* ERROR_POINT_NOT_FOUND */); return -1; }
/* the words on a message box's buttons, IDOK .. IDCONTINUE - in the system's language when its USER32 has them as strings */
REXAPI LPCWSTR WINAPI rex_MB_GetString(UINT i)
{
    static const WCHAR *const e[11] = { L"OK", L"Cancel", L"&Abort", L"&Retry", L"&Ignore", L"&Yes", L"&No", L"&Close", L"Help", L"&Try Again", L"&Continue" };
    static WCHAR t[11][40]; typedef LPCWSTR (WINAPI *P)(UINT); U233(P, "MB_GetString");
    if (f) return f(i);
    if (i > 10) return NULL;
    if (!t[i][0] && !LoadStringW(GetModuleHandleA("USER32.DLL"), 800 + i, t[i], 40)) return e[i];
    return t[i];
}

/* ---- GDI ---------------------------------------------------------------------- */
/* Gamma tables are a matter of the display driver from Windows NT 3.5 / 95 on; a
 * driver without them says "no", and so does a system without. */
REXAPI BOOL WINAPI rex_GetDeviceGammaRamp(HDC dc, LPVOID r)
{ typedef BOOL (WINAPI *P)(HDC, LPVOID); G233(P, "GetDeviceGammaRamp"); if (f) return f(dc, r); if (!r) return no233(ERROR_INVALID_PARAMETER); return no233(GetObjectType(dc) == OBJ_DC ? ERROR_NOT_SUPPORTED : ERROR_INVALID_HANDLE); }
REXAPI BOOL WINAPI rex_SetDeviceGammaRamp(HDC dc, LPVOID r)
{ typedef BOOL (WINAPI *P)(HDC, LPVOID); G233(P, "SetDeviceGammaRamp"); if (f) return f(dc, r); if (!r) return no233(ERROR_INVALID_PARAMETER); return no233(GetObjectType(dc) == OBJ_DC ? ERROR_NOT_SUPPORTED : ERROR_INVALID_HANDLE); }
BOOL WINAPI rex_GradientFill(HDC dc, PVOID v, ULONG nv, PVOID mesh, ULONG nm, ULONG mode);
REXAPI BOOL WINAPI rex_GdiGradientFill(HDC dc, PVOID v, ULONG nv, PVOID mesh, ULONG nm, ULONG mode)
{ typedef BOOL (WINAPI *P)(HDC, PVOID, ULONG, PVOID, ULONG, ULONG); G233(P, "GdiGradientFill"); return f ? f(dc, v, nv, mesh, nm, mode) : rex_GradientFill(dc, v, nv, mesh, nm, mode); }
/* (the LOGFONT is the first part of the longer structure; its axes are for Multiple Master fonts, which no system has any more) */
REXAPI HFONT WINAPI rex_CreateFontIndirectExW(const void *e) { typedef HFONT (WINAPI *P)(const void *); G233(P, "CreateFontIndirectExW"); if (!e) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; } return f ? f(e) : CreateFontIndirectW((const LOGFONTW *)e); }
REXAPI HFONT WINAPI rex_CreateFontIndirectExA(const void *e) { typedef HFONT (WINAPI *P)(const void *); G233(P, "CreateFontIndirectExA"); if (!e) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; } return f ? f(e) : CreateFontIndirectA((const LOGFONTA *)e); }
