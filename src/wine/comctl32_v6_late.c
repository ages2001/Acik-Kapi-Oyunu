/*
 * comctl32_v6_late.c - what COMCTL32 6 (Wine) takes from other DLLs, found at the first call
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * UXTHEME is not there before Windows XP: OpenThemeData gives nothing then,
 * and the controls draw themselves the classic way.  WINMM (animations) and
 * OLEACC only come in where a program uses them.
 */
#include <stdarg.h>
#include <windef.h>
#include <winbase.h>
#include <wingdi.h>
#include <winuser.h>
#include <objbase.h>
#include <uxtheme.h>
#include <mmsystem.h>

static FARPROC late(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll);
    if (!m) m = LoadLibraryA(dll);
    return m ? GetProcAddress(m, fn) : NULL;
}
HRESULT WINAPI CloseThemeData(HTHEME a0)
{ HRESULT (WINAPI *f)(HTHEME) = (void *)late("UXTHEME.DLL", "CloseThemeData"); return f ? f(a0) : E_NOTIMPL; }
HRESULT WINAPI DrawThemeBackground(HTHEME a0, HDC a1, int a2, int a3, const RECT* a4, const RECT* a5)
{ HRESULT (WINAPI *f)(HTHEME, HDC, int, int, const RECT*, const RECT*) = (void *)late("UXTHEME.DLL", "DrawThemeBackground"); return f ? f(a0, a1, a2, a3, a4, a5) : E_NOTIMPL; }
HRESULT WINAPI DrawThemeEdge(HTHEME a0, HDC a1, int a2, int a3, const RECT* a4, UINT a5, UINT a6, RECT* a7)
{ HRESULT (WINAPI *f)(HTHEME, HDC, int, int, const RECT*, UINT, UINT, RECT*) = (void *)late("UXTHEME.DLL", "DrawThemeEdge"); return f ? f(a0, a1, a2, a3, a4, a5, a6, a7) : E_NOTIMPL; }
HRESULT WINAPI DrawThemeParentBackground(HWND a0, HDC a1, RECT* a2)
{ HRESULT (WINAPI *f)(HWND, HDC, RECT*) = (void *)late("UXTHEME.DLL", "DrawThemeParentBackground"); return f ? f(a0, a1, a2) : E_NOTIMPL; }
HRESULT WINAPI DrawThemeText(HTHEME a0, HDC a1, int a2, int a3, LPCWSTR a4, int a5, DWORD a6, DWORD a7, const RECT* a8)
{ HRESULT (WINAPI *f)(HTHEME, HDC, int, int, LPCWSTR, int, DWORD, DWORD, const RECT*) = (void *)late("UXTHEME.DLL", "DrawThemeText"); return f ? f(a0, a1, a2, a3, a4, a5, a6, a7, a8) : E_NOTIMPL; }
HRESULT WINAPI DrawThemeTextEx(HTHEME a0, HDC a1, int a2, int a3, LPCWSTR a4, int a5, DWORD a6, RECT* a7, const DTTOPTS* a8)
{ HRESULT (WINAPI *f)(HTHEME, HDC, int, int, LPCWSTR, int, DWORD, RECT*, const DTTOPTS*) = (void *)late("UXTHEME.DLL", "DrawThemeTextEx"); return f ? f(a0, a1, a2, a3, a4, a5, a6, a7, a8) : E_NOTIMPL; }
HRESULT WINAPI EnableThemeDialogTexture(HWND a0, DWORD a1)
{ HRESULT (WINAPI *f)(HWND, DWORD) = (void *)late("UXTHEME.DLL", "EnableThemeDialogTexture"); return f ? f(a0, a1) : E_NOTIMPL; }
HRESULT WINAPI GetThemeBackgroundContentRect(HTHEME a0, HDC a1, int a2, int a3, const RECT* a4, RECT* a5)
{ HRESULT (WINAPI *f)(HTHEME, HDC, int, int, const RECT*, RECT*) = (void *)late("UXTHEME.DLL", "GetThemeBackgroundContentRect"); return f ? f(a0, a1, a2, a3, a4, a5) : E_NOTIMPL; }
HRESULT WINAPI GetThemeBackgroundExtent(HTHEME a0, HDC a1, int a2, int a3, const RECT* a4, RECT* a5)
{ HRESULT (WINAPI *f)(HTHEME, HDC, int, int, const RECT*, RECT*) = (void *)late("UXTHEME.DLL", "GetThemeBackgroundExtent"); return f ? f(a0, a1, a2, a3, a4, a5) : E_NOTIMPL; }
HRESULT WINAPI GetThemeColor(HTHEME a0, int a1, int a2, int a3, COLORREF* a4)
{ HRESULT (WINAPI *f)(HTHEME, int, int, int, COLORREF*) = (void *)late("UXTHEME.DLL", "GetThemeColor"); return f ? f(a0, a1, a2, a3, a4) : E_NOTIMPL; }
HRESULT WINAPI GetThemeFont(HTHEME a0, HDC a1, int a2, int a3, int a4, LOGFONTW* a5)
{ HRESULT (WINAPI *f)(HTHEME, HDC, int, int, int, LOGFONTW*) = (void *)late("UXTHEME.DLL", "GetThemeFont"); return f ? f(a0, a1, a2, a3, a4, a5) : E_NOTIMPL; }
HRESULT WINAPI GetThemeInt(HTHEME a0, int a1, int a2, int a3, int* a4)
{ HRESULT (WINAPI *f)(HTHEME, int, int, int, int*) = (void *)late("UXTHEME.DLL", "GetThemeInt"); return f ? f(a0, a1, a2, a3, a4) : E_NOTIMPL; }
HRESULT WINAPI GetThemeMargins(HTHEME a0, HDC a1, int a2, int a3, int a4, RECT* a5, MARGINS* a6)
{ HRESULT (WINAPI *f)(HTHEME, HDC, int, int, int, RECT*, MARGINS*) = (void *)late("UXTHEME.DLL", "GetThemeMargins"); return f ? f(a0, a1, a2, a3, a4, a5, a6) : E_NOTIMPL; }
HRESULT WINAPI GetThemePartSize(HTHEME a0, HDC a1, int a2, int a3, RECT* a4, THEMESIZE a5, SIZE* a6)
{ HRESULT (WINAPI *f)(HTHEME, HDC, int, int, RECT*, THEMESIZE, SIZE*) = (void *)late("UXTHEME.DLL", "GetThemePartSize"); return f ? f(a0, a1, a2, a3, a4, a5, a6) : E_NOTIMPL; }
HRESULT WINAPI GetThemeTextExtent(HTHEME a0, HDC a1, int a2, int a3, LPCWSTR a4, int a5, DWORD a6, const RECT* a7, RECT* a8)
{ HRESULT (WINAPI *f)(HTHEME, HDC, int, int, LPCWSTR, int, DWORD, const RECT*, RECT*) = (void *)late("UXTHEME.DLL", "GetThemeTextExtent"); return f ? f(a0, a1, a2, a3, a4, a5, a6, a7, a8) : E_NOTIMPL; }
HTHEME WINAPI GetWindowTheme(HWND a0)
{ HTHEME (WINAPI *f)(HWND) = (void *)late("UXTHEME.DLL", "GetWindowTheme"); return f ? f(a0) : NULL; }
BOOL WINAPI IsThemeBackgroundPartiallyTransparent(HTHEME a0, int a1, int a2)
{ BOOL (WINAPI *f)(HTHEME, int, int) = (void *)late("UXTHEME.DLL", "IsThemeBackgroundPartiallyTransparent"); return f ? f(a0, a1, a2) : FALSE; }
BOOL WINAPI IsThemePartDefined(HTHEME a0, int a1, int a2)
{ BOOL (WINAPI *f)(HTHEME, int, int) = (void *)late("UXTHEME.DLL", "IsThemePartDefined"); return f ? f(a0, a1, a2) : FALSE; }
HTHEME WINAPI OpenThemeData(HWND a0, LPCWSTR a1)
{ HTHEME (WINAPI *f)(HWND, LPCWSTR) = (void *)late("UXTHEME.DLL", "OpenThemeData"); return f ? f(a0, a1) : NULL; }
HTHEME WINAPI OpenThemeDataForDpi(HWND a0, LPCWSTR a1, UINT a2)
{ HTHEME (WINAPI *f)(HWND, LPCWSTR, UINT) = (void *)late("UXTHEME.DLL", "OpenThemeDataForDpi"); return f ? f(a0, a1, a2) : NULL; }
LRESULT WINAPI LresultFromObject(REFIID a0, WPARAM a1, LPUNKNOWN a2)
{ LRESULT (WINAPI *f)(REFIID, WPARAM, LPUNKNOWN) = (void *)late("OLEACC.DLL", "LresultFromObject"); return f ? f(a0, a1, a2) : 0; }
MMRESULT WINAPI mmioAscend(HMMIO a0, MMCKINFO* a1, UINT a2)
{ MMRESULT (WINAPI *f)(HMMIO, MMCKINFO*, UINT) = (void *)late("WINMM.DLL", "mmioAscend"); return f ? f(a0, a1, a2) : MMSYSERR_NODRIVER; }
MMRESULT WINAPI mmioClose(HMMIO a0, UINT a1)
{ MMRESULT (WINAPI *f)(HMMIO, UINT) = (void *)late("WINMM.DLL", "mmioClose"); return f ? f(a0, a1) : MMSYSERR_NODRIVER; }
MMRESULT WINAPI mmioDescend(HMMIO a0, MMCKINFO* a1, const MMCKINFO* a2, UINT a3)
{ MMRESULT (WINAPI *f)(HMMIO, MMCKINFO*, const MMCKINFO*, UINT) = (void *)late("WINMM.DLL", "mmioDescend"); return f ? f(a0, a1, a2, a3) : MMSYSERR_NODRIVER; }
HMMIO WINAPI mmioOpenW(LPWSTR a0, MMIOINFO* a1, DWORD a2)
{ HMMIO (WINAPI *f)(LPWSTR, MMIOINFO*, DWORD) = (void *)late("WINMM.DLL", "mmioOpenW"); return f ? f(a0, a1, a2) : NULL; }
LONG WINAPI mmioRead(HMMIO a0, HPSTR a1, LONG a2)
{ LONG (WINAPI *f)(HMMIO, HPSTR, LONG) = (void *)late("WINMM.DLL", "mmioRead"); return f ? f(a0, a1, a2) : -1; }
LONG WINAPI mmioSeek(HMMIO a0, LONG a1, INT a2)
{ LONG (WINAPI *f)(HMMIO, LONG, INT) = (void *)late("WINMM.DLL", "mmioSeek"); return f ? f(a0, a1, a2) : -1; }
