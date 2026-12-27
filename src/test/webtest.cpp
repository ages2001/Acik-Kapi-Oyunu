// webtest.cpp - Windows.Web.Http of REXWRT.DLL without a package:  WEBTEST http://127.0.0.1:8099
// by the Retro Driver Consortium (initial development: ages2001) (RetroExtender test)
//
// Takes the classes straight from REXWRT.DLL and the texts from REXSHIM.DLL, so
// that it can be run on any Windows (and Wine) beside the two.  Build:
//   tools/mkwebtest.sh CPPWINRT_INCLUDE
#include <windows.h>
#include <stdio.h>
#include "uwp/webchecks.h"
static HRESULT(WINAPI *g_get)(void *, void **);
static int32_t __stdcall factory(void *name, winrt::guid const &iid, void **out) noexcept { ::IUnknown *u = nullptr; *out = nullptr; HRESULT hr = g_get(name, (void **)&u); if (FAILED(hr)) return hr; if (!u) return E_FAIL; hr = u->QueryInterface(reinterpret_cast<GUID const &>(iid), out); u->Release(); return hr; }
int main(int c, char **a)
{
    HMODULE m = LoadLibraryA("REXWRT.DLL"); g_get = m ? (HRESULT(WINAPI *)(void *, void **))GetProcAddress(m, "WrtGetFactory") : nullptr; int bad = 0, good = 0; wchar_t u[300];
    if (!g_get) { printf("REXWRT.DLL: error %lu\n", GetLastError()); return 1; }
    winrt_activation_handler = factory; MultiByteToWideChar(CP_ACP, 0, c > 1 ? a[1] : "http://127.0.0.1:8099", -1, u, 300);
    web::run(u, [&](bool ok, std::wstring const &s) { printf("%s %ls\n", ok ? "ok  " : "FAIL", s.c_str()); fflush(stdout); if (ok) good++; else bad++; });
    printf("%d right, %d wrong\n", good, bad);
    return bad;
}
