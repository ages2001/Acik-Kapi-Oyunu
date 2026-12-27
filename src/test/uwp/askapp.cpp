// askapp.cpp - a packaged program (UWP) that asks a question: MessageDialog with three commands
// by the Retro Driver Consortium (initial development: ages2001)
#include <windows.h>
#include <unknwn.h>
#include <inspectable.h>
#include <string>
#include <vector>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.ApplicationModel.Core.h>
#include <winrt/Windows.ApplicationModel.Activation.h>
#include <winrt/Windows.UI.Core.h>
#include <winrt/Windows.UI.Popups.h>
using namespace winrt; using namespace winrt::Windows::Foundation; using namespace winrt::Windows::ApplicationModel::Core; using namespace winrt::Windows::UI::Core; using namespace winrt::Windows::UI::Popups;
struct IWindowInterop : ::IUnknown { virtual HRESULT __stdcall get_WindowHandle(HWND *h) = 0; virtual HRESULT __stdcall put_MessageHandled(unsigned char v) = 0; };
__CRT_UUID_DECL(IWindowInterop, 0x45D64A29, 0xA63E, 0x4CB6, 0xB4, 0x98, 0x57, 0x81, 0xD2, 0x98, 0xCB, 0x4F)
static std::vector<std::wstring> g_l; static HWND g_h; static bool g_dirty = true;
static void say(std::wstring const &s) { g_l.push_back(s); g_dirty = true; }
struct App : implements<App, IFrameworkViewSource, IFrameworkView>
{
    IFrameworkView CreateView() { return *this; }
    void Initialize(CoreApplicationView const &v) { v.Activated([](CoreApplicationView const &, winrt::Windows::ApplicationModel::Activation::IActivatedEventArgs const &) { CoreWindow::GetForCurrentThread().Activate(); }); }
    void Load(hstring const &) {}
    void Uninitialize() {}
    void SetWindow(CoreWindow const &w) { check_hresult(w.as<IWindowInterop>()->get_WindowHandle(&g_h)); w.SizeChanged([](auto const &, auto const &) { g_dirty = true; }); }
    void draw() { RECT r; GetClientRect(g_h, &r); HDC w = GetDC(g_h); HBRUSH b = CreateSolidBrush(RGB(30, 90, 60)); FillRect(w, &r, b); DeleteObject(b); HFONT sm = CreateFontW(-16, 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, L"Arial"); HGDIOBJ f = SelectObject(w, sm); SetBkMode(w, TRANSPARENT); SetTextColor(w, RGB(255, 255, 255)); int y = 12; for (auto const &l : g_l) { TextOutW(w, 14, y, l.c_str(), (int)l.size()); y += 24; } SelectObject(w, f); DeleteObject(sm); ReleaseDC(g_h, w); }
    void Run()
    {
        auto d = CoreWindow::GetForCurrentThread().Dispatcher(); DWORD ui = GetCurrentThreadId(); d.ProcessEvents(CoreProcessEventsOption::ProcessAllIfPresent); draw();
        MessageDialog m(L"This level is not saved yet. Do you want to save it before you leave?", L"Leave the game"); auto h = [ui](IUICommand const &c) { say(L"Handler: \"" + std::wstring(c.Label()) + L"\"" + (GetCurrentThreadId() == ui ? L", on the window's thread" : L", FAIL: on another thread")); };
        m.Commands().Append(UICommand(L"Save", h, box_value(1))); m.Commands().Append(UICommand(L"Do not save", h, box_value(2))); m.Commands().Append(UICommand(L"Go on playing", h, box_value(3))); m.DefaultCommandIndex(0); m.CancelCommandIndex(2);
        auto op = m.ShowAsync(); op.Completed([](IAsyncOperation<IUICommand> const &o, AsyncStatus s) { if (s == AsyncStatus::Completed) say(L"ShowAsync gave: \"" + std::wstring(o.GetResults().Label()) + L"\", Id " + std::to_wstring(unbox_value<int>(o.GetResults().Id()))); else { wchar_t b[60]; wsprintfW(b, L"ShowAsync: error %08lX", (unsigned long)(int32_t)o.ErrorCode()); say(b); } });
        for (;;) { d.ProcessEvents(CoreProcessEventsOption::ProcessAllIfPresent); if (g_dirty) { g_dirty = false; draw(); } Sleep(20); }
    }
};
int __stdcall wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) { init_apartment(); CoreApplication::Run(make<App>()); return 0; }
