// httpapp.cpp - a packaged program (UWP) that uses the network: Windows.Web.Http.HttpClient
// by the Retro Driver Consortium (initial development: ages2001)
// clang: (compiled by clang)
//
// Asks tools/webtest.py's little server at http://10.0.2.100 (QEMU's guestfwd)
// everything of webchecks.h, then one page of the real Internet over HTTPS by
// way of the proxy of the Internet settings, and shows the answers.
#include <windows.h>
#include <unknwn.h>
#include <inspectable.h>
#include <string>
#include <vector>
#include <mutex>
#include <winrt/Windows.ApplicationModel.Core.h>
#include <winrt/Windows.ApplicationModel.Activation.h>
#include <winrt/Windows.UI.Core.h>
#include "webchecks.h"
using namespace winrt; using namespace winrt::Windows::ApplicationModel::Core; using namespace winrt::Windows::UI::Core;
struct IWindowInterop : ::IUnknown { virtual HRESULT __stdcall get_WindowHandle(HWND *h) = 0; virtual HRESULT __stdcall put_MessageHandled(unsigned char v) = 0; };
__CRT_UUID_DECL(IWindowInterop, 0x45D64A29, 0xA63E, 0x4CB6, 0xB4, 0x98, 0x57, 0x81, 0xD2, 0x98, 0xCB, 0x4F)
static std::vector<std::pair<int, std::wstring>> g_l; static std::mutex g_m; static int g_ok, g_bad; static HWND g_h;
static void say(int kind, std::wstring const &s) { { std::lock_guard<std::mutex> k(g_m); g_l.push_back({ kind, s }); } if (g_h) InvalidateRect(g_h, nullptr, FALSE); }
struct App : implements<App, IFrameworkViewSource, IFrameworkView>
{
    IFrameworkView CreateView() { return *this; }
    void Initialize(CoreApplicationView const &v) { v.Activated([](CoreApplicationView const &, winrt::Windows::ApplicationModel::Activation::IActivatedEventArgs const &) { CoreWindow::GetForCurrentThread().Activate(); }); }
    void Load(hstring const &) {}
    void Uninitialize() {}
    void SetWindow(CoreWindow const &w) { check_hresult(w.as<IWindowInterop>()->get_WindowHandle(&g_h)); w.SizeChanged([this](auto const &, auto const &) { draw(); }); }
    static void work(CoreDispatcher d)
    {
        web::run(L"http://10.0.2.100", [&](bool ok, std::wstring const &s) { if (ok) g_ok++; else g_bad++; say(ok ? 0 : 1, s); d.RunAsync(CoreDispatcherPriority::Normal, [] {}); });
        wchar_t b[200]; wsprintfW(b, L"%d right, %d wrong", g_ok, g_bad); say(2, b);
        try { web::HttpClient c; auto r = web::wait(c.GetAsync(web::Uri(L"https://pypi.org/pypi/six/json"))); auto t = web::wait(r.Content().ReadAsStringAsync()); wsprintfW(b, L"https://pypi.org/pypi/six/json: status %d, %d letters: %.40s ...", (int)r.StatusCode(), (int)t.size(), t.c_str()); say(2, b); } catch (hresult_error const &e) { wsprintfW(b, L"https://pypi.org/pypi/six/json: error %08lX", (unsigned long)(int32_t)e.code()); say(2, b); }
        d.RunAsync(CoreDispatcherPriority::Normal, [] {});
    }
    void draw()
    {
        RECT r; GetClientRect(g_h, &r); HDC w = GetDC(g_h), dc = CreateCompatibleDC(w); HBITMAP bm = CreateCompatibleBitmap(w, r.right, r.bottom); HGDIOBJ o = SelectObject(dc, bm); HBRUSH b = CreateSolidBrush(RGB(16, 60, 90)); FillRect(dc, &r, b); DeleteObject(b);
        HFONT sm = CreateFontW(-11, 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, L"Arial"); HGDIOBJ f = SelectObject(dc, sm); SetBkMode(dc, TRANSPARENT); int y = 4;
        { std::lock_guard<std::mutex> k(g_m); for (auto const &l : g_l) { SetTextColor(dc, l.first == 1 ? RGB(255, 160, 160) : l.first == 2 ? RGB(255, 255, 128) : RGB(255, 255, 255)); auto s = (l.first == 1 ? L"FAIL: " : l.first ? L"" : L"ok:  ") + l.second; TextOutW(dc, 8, y, s.c_str(), (int)s.size()); y += 14; } }
        BitBlt(w, 0, 0, r.right, r.bottom, dc, 0, 0, SRCCOPY); SelectObject(dc, f); SelectObject(dc, o); DeleteObject(sm); DeleteObject(bm); DeleteDC(dc); ReleaseDC(g_h, w); ValidateRect(g_h, nullptr);
    }
    void Run()
    {
        auto d = CoreWindow::GetForCurrentThread().Dispatcher(); std::thread t([d] { init_apartment(); work(d); }); t.detach(); size_t n = ~(size_t)0;
        for (;;) { d.ProcessEvents(CoreProcessEventsOption::ProcessOneAndAllPending); size_t k; { std::lock_guard<std::mutex> q(g_m); k = g_l.size(); } if (k != n) { n = k; draw(); } }
    }
};
int __stdcall wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) { init_apartment(); CoreApplication::Run(make<App>()); return 0; }
