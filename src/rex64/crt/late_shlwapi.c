/* RetroExtender - REX64: SHLWAPI.DLL for x64: what Wine's sources take from other DLLs, found at the first call or done here
   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0 */
#include <stdarg.h>
#include <initguid.h>
#include <windef.h>
#include <winbase.h>
#include <wingdi.h>
#include <winuser.h>
#include <winnls.h>
#include <winternl.h>
#include <objbase.h>
static FARPROC late(const char *dll, const char *fn) { HMODULE m = LoadLibraryA(dll); return m ? GetProcAddress(m, fn) : NULL; }
#define L1(ret, dll, name, fail, T1) ret WINAPI name(T1 a) { ret (WINAPI *f)(T1) = (void*)late(dll, #name); return f ? f(a) : (fail); }
#define L2(ret, dll, name, fail, T1, T2) ret WINAPI name(T1 a, T2 b) { ret (WINAPI *f)(T1, T2) = (void*)late(dll, #name); return f ? f(a, b) : (fail); }
#define L3(ret, dll, name, fail, T1, T2, T3) ret WINAPI name(T1 a, T2 b, T3 c) { ret (WINAPI *f)(T1, T2, T3) = (void*)late(dll, #name); return f ? f(a, b, c) : (fail); }
#define L4(ret, dll, name, fail, T1, T2, T3, T4) ret WINAPI name(T1 a, T2 b, T3 c, T4 d) { ret (WINAPI *f)(T1, T2, T3, T4) = (void*)late(dll, #name); return f ? f(a, b, c, d) : (fail); }
L2(DWORD, "VERSION.DLL", GetFileVersionInfoSizeW, 0, LPCWSTR, LPDWORD)
L4(BOOL, "VERSION.DLL", GetFileVersionInfoW, FALSE, LPCWSTR, DWORD, DWORD, LPVOID)
L4(BOOL, "VERSION.DLL", VerQueryValueW, FALSE, LPCVOID, LPCWSTR, LPVOID*, PUINT)
L1(BOOL, "COMDLG32.DLL", GetOpenFileNameW, FALSE, void*)
L1(BOOL, "COMDLG32.DLL", GetSaveFileNameW, FALSE, void*)
L1(BOOL, "COMDLG32.DLL", PageSetupDlgW, FALSE, void*)
L1(BOOL, "COMDLG32.DLL", PrintDlgW, FALSE, void*)
L3(BOOL, "WINMM.DLL", PlaySoundW, FALSE, LPCWSTR, HMODULE, DWORD)
DWORD WINAPI WNetGetLastErrorW(LPDWORD e, LPWSTR a, DWORD n, LPWSTR b, DWORD m) { return ERROR_NO_NETWORK; }
L2(DWORD, "MPR.DLL", WNetRestoreConnectionW, ERROR_NO_NETWORK, HWND, LPCWSTR)
HRESULT WINAPI ConvertINetUnicodeToMultiByte(LPDWORD m, DWORD cp, LPCWSTR s, LPINT sn, LPSTR d, LPINT dn) { int n = WideCharToMultiByte(cp, 0, s, sn ? *sn : -1, d, dn ? *dn : 0, 0, 0); if (dn) *dn = n; return n ? S_OK : E_FAIL; }
HRESULT WINAPI CreateFormatEnumerator(UINT n, void *f, void **e) { if (e) *e = 0; return E_NOTIMPL; }
HRESULT WINAPI RegisterFormatEnumerator(void *b, void *e, DWORD r) { return E_NOTIMPL; }
#undef RtlAllocateHeap
#undef RtlFreeHeap
#undef RtlReAllocateHeap
PVOID WINAPI RtlAllocateHeap(HANDLE h, ULONG f, SIZE_T n) { return HeapAlloc(h, f, n); }
BOOLEAN WINAPI RtlFreeHeap(HANDLE h, ULONG f, PVOID p) { return HeapFree(h, f, p); }
PVOID WINAPI RtlReAllocateHeap(HANDLE h, ULONG f, PVOID p, SIZE_T n) { return HeapReAlloc(h, f, p, n); }
BOOLEAN WINAPI RtlCreateUnicodeStringFromAsciiz(PUNICODE_STRING u, LPCSTR s) { int n = MultiByteToWideChar(CP_ACP, 0, s, -1, 0, 0); u->Buffer = HeapAlloc(GetProcessHeap(), 0, n * 2); if (!u->Buffer) return FALSE; MultiByteToWideChar(CP_ACP, 0, s, -1, u->Buffer, n); u->Length = n * 2 - 2; u->MaximumLength = n * 2; return TRUE; }
void WINAPI RtlFreeUnicodeString(PUNICODE_STRING u) { if (u->Buffer) HeapFree(GetProcessHeap(), 0, u->Buffer); u->Buffer = 0; u->Length = u->MaximumLength = 0; }
WCHAR WINAPI RtlDowncaseUnicodeChar(WCHAR c) { return (WCHAR)(ULONG_PTR)CharLowerW((LPWSTR)(ULONG_PTR)c); }
NTSTATUS WINAPI RtlUnicodeToMultiByteN(LPSTR d, DWORD n, LPDWORD r, LPCWSTR s, DWORD sn) { int k = WideCharToMultiByte(CP_ACP, 0, s, sn / 2, 0, 0, 0, 0); char *t = HeapAlloc(GetProcessHeap(), 0, k + 1); int i; if (!t) return 0xC0000017; WideCharToMultiByte(CP_ACP, 0, s, sn / 2, t, k, 0, 0); if (k > (int)n) k = n; for (i = 0; i < k; i++) d[i] = t[i]; HeapFree(GetProcessHeap(), 0, t); if (r) *r = k; return 0; }
NTSTATUS WINAPI RtlUnicodeToMultiByteSize(PULONG r, PCWSTR s, ULONG n) { *r = WideCharToMultiByte(CP_ACP, 0, s, n / 2, 0, 0, 0, 0); return 0; }
BOOL WINAPI SHRegGetBoolUSValueW(LPCWSTR k, LPCWSTR v, BOOL ig, BOOL def) { return def; }       /* (the user's setting is not read: the default counts) */
LSTATUS WINAPI SHRegSetUSValueW(LPCWSTR k, LPCWSTR v, DWORD t, LPVOID d, DWORD n, DWORD f) { return ERROR_CALL_NOT_IMPLEMENTED; }
void *__cdecl realloc(void*, size_t);
size_t __cdecl _msize(void *p); void *__cdecl _recalloc(void *p, size_t n, size_t z) { size_t was = p ? _msize(p) : 0; char *q; n *= z; q = realloc(p, n); if (q && n > was) memset(q + was, 0, n - was); return q; }
double __cdecl round(double x) { double r = (double)(long long)x; if (x - r >= 0.5) r += 1; else if (r - x >= 0.5) r -= 1; return r; }
DEFINE_GUID(IID_IShellService, 0x5836fb00, 0x8187, 0x11cf, 0xa1, 0x2b, 0x00, 0xaa, 0x00, 0x4a, 0xe8, 0x37);
