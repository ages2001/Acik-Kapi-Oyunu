/* RetroExtender - REX64: COMCTL32.DLL for x64: names Wine's source takes from KERNELBASE and its library of ids
   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0 */
#include <stdarg.h>
#define COBJMACROS
#include <initguid.h>
#include <windef.h>
#include <winbase.h>
#include <objbase.h>
#include <wingdi.h>
#include <winuser.h>
#include <commctrl.h>
#include <shlwapi.h>
#include <commoncontrols.h>
int WINAPI StrCmpIW(const WCHAR *a, const WCHAR *b) { return lstrcmpiW(a, b); }
/* Wine's USER32 asks for each class when a window of it is wanted; here all of them are made at the start */
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID r);
BOOL WINAPI RegisterClassNameW(LPCWSTR name);
BOOL WINAPI RexEntry(HINSTANCE h, DWORD why, LPVOID r)
{
    static const WCHAR *const n[] = { L"SysAnimate32", L"ComboBoxEx32", L"SysDateTimePick32", L"flatsb_class32", L"SysHeader32", L"msctls_hotkey32", L"SysIPAddress32", L"SysListView32", L"SysMonthCal32", L"NativeFontCtl", L"SysPager", L"msctls_progress32",
        L"ReBarWindow32", L"msctls_statusbar32", L"SysTabControl32", L"ToolbarWindow32", L"tooltips_class32", L"msctls_trackbar32", L"SysTreeView32", L"msctls_updown32" }; int i;
    if (!DllMain(h, why, r)) return FALSE;
    if (why == DLL_PROCESS_ATTACH) for (i = 0; i < (int)(sizeof n / sizeof n[0]); i++) RegisterClassNameW(n[i]);
    return TRUE;
}
HRESULT WINAPI DllGetVersion(DLLVERSIONINFO *v)
{
    if (v->cbSize < sizeof *v) return E_INVALIDARG;
    v->dwMajorVersion = 5; v->dwMinorVersion = 81; v->dwBuildNumber = 4704; v->dwPlatformID = 1; return S_OK;
}
HRESULT WINAPI LoadIconWithScaleDown(HINSTANCE in, const WCHAR *name, int cx, int cy, HICON *out)
{
    if (!out) return E_INVALIDARG; *out = (HICON)LoadImageW(in, name, IMAGE_ICON, cx, cy, in ? 0 : LR_SHARED);
    if (!*out && ((ULONG_PTR)name >> 16)) *out = (HICON)LoadImageW(0, name, IMAGE_ICON, cx, cy, LR_LOADFROMFILE);
    return *out ? S_OK : HRESULT_FROM_WIN32(GetLastError() ? GetLastError() : ERROR_RESOURCE_NAME_NOT_FOUND);
}
HRESULT WINAPI LoadIconMetric(HINSTANCE in, const WCHAR *name, int size, HICON *out) { return LoadIconWithScaleDown(in, name, GetSystemMetrics(size ? SM_CXICON : SM_CXSMICON), GetSystemMetrics(size ? SM_CYICON : SM_CYSMICON), out); }
