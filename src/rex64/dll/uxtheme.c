/* RetroExtender - REX64: UXTHEME.DLL for x64 programs: no visual styles - every window draws itself the classic way
   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0 */
#include "rex.h"
typedef HANDLE HTHEME;
EXP HTHEME WINAPI OpenThemeData(HWND h, LPCWSTR c) { (void)h; (void)c; SetLastError(ERROR_NOT_FOUND); return 0; }
EXP HTHEME WINAPI OpenThemeDataEx(HWND h, LPCWSTR c, DWORD f) { (void)f; return OpenThemeData(h, c); }
EXP HTHEME WINAPI OpenThemeDataForDpi(HWND h, LPCWSTR c, UINT d) { (void)d; return OpenThemeData(h, c); }
EXP HRESULT WINAPI CloseThemeData(HTHEME t) { (void)t; return 0x80070006; }
EXP BOOL WINAPI IsThemeActive(void) { return 0; }
EXP BOOL WINAPI IsAppThemed(void) { return 0; }
EXP BOOL WINAPI IsCompositionActive(void) { return 0; }
EXP HTHEME WINAPI GetWindowTheme(HWND h) { (void)h; return 0; }
EXP DWORD WINAPI GetThemeAppProperties(void) { return 0; }
EXP HRESULT WINAPI SetWindowTheme(HWND h, LPCWSTR a, LPCWSTR b) { (void)h; (void)a; (void)b; return 0x80004001; }
EXP HRESULT WINAPI EnableThemeDialogTexture(HWND h, DWORD f) { (void)h; (void)f; return 0x80004001; }
EXP HRESULT WINAPI BufferedPaintInit(void) { return 0x80004001; }
EXP HRESULT WINAPI BufferedPaintUnInit(void) { return 0x80004001; }
EXP HRESULT WINAPI BufferedPaintStopAllAnimations(HWND h) { (void)h; return 0x80004001; }
EXP BOOL WINAPI BufferedPaintRenderAnimation(HWND h, HDC d) { (void)h; (void)d; return 0; }
EXP HANDLE WINAPI BeginBufferedAnimation(HWND h, HDC d, const RECT *r, int f, void *p, void *a, HDC *x, HDC *y) { (void)h; (void)d; (void)r; (void)f; (void)p; (void)a; if (x) *x = 0; if (y) *y = 0; return 0; }
EXP HANDLE WINAPI BeginBufferedPaint(HDC d, const RECT *r, int f, void *p, HDC *x) { (void)d; (void)r; (void)f; (void)p; if (x) *x = 0; return 0; }
EXP HRESULT WINAPI EndBufferedAnimation(HANDLE h, BOOL u) { (void)h; (void)u; return 0x80070006; }
EXP HRESULT WINAPI EndBufferedPaint(HANDLE h, BOOL u) { (void)h; (void)u; return 0x80070006; }
EXP HRESULT WINAPI DrawThemeParentBackground(HWND h, HDC d, const RECT *r) { (void)h; (void)d; (void)r; return 0x80004001; }
EXP BOOL WINAPI IsThemeBackgroundPartiallyTransparent(HTHEME t, int p, int s) { (void)t; (void)p; (void)s; return 0; }
EXP BOOL WINAPI IsThemePartDefined(HTHEME t, int p, int s) { (void)t; (void)p; (void)s; return 0; }
/* dark mode, by number on every Windows 10 - which is what x64 programs are told they run on; some call them without looking (CrystalDiskInfo).
   There is none here: "the user wants it light" */
EXP void *WINAPI OpenNcThemeData(HWND h, LPCWSTR c) { (void)h; (void)c; SetLastError(ERROR_NOT_FOUND); return 0; }
EXP void WINAPI RefreshImmersiveColorPolicyState(void) { }
EXP BOOL WINAPI GetIsImmersiveColorUsingHighContrast(int m) { (void)m; return 0; }
EXP BOOL WINAPI ShouldAppsUseDarkMode(void) { return 0; }
EXP BOOL WINAPI AllowDarkModeForWindow(HWND h, BOOL a) { (void)h; (void)a; return 0; }
EXP int WINAPI SetPreferredAppMode(int m) { static volatile LONG was; return InterlockedExchange(&was, m); }
EXP void WINAPI FlushMenuThemes(void) { }
EXP BOOL WINAPI IsDarkModeAllowedForWindow(HWND h) { (void)h; return 0; }
EXP BOOL WINAPI ShouldSystemUseDarkMode(void) { return 0; }
EXP BOOL WINAPI IsDarkModeAllowedForApp(void) { return 0; }
int WINAPI DllMain(void *h, unsigned why, void *r) { (void)h; (void)why; (void)r; return 1; }
