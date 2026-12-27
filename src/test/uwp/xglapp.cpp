// xglapp.cpp - a packaged program that draws with OpenGL ES into a SwapChainPanel of a XAML page
// by the Retro Driver Consortium (initial development: ages2001)
//
// The way cocos2d-x's Windows 10 programs work: the page's panel gets a swap
// chain through ANGLE when it is loaded, a work item of the thread pool draws
// into it all the time, and another one reads the pointer (CoreIndependent-
// InputSource).  A TextBlock and a Button lie on the picture; the key H takes
// them away and brings them back.
// xaml: xglapp/XglApp.xaml xglapp/GamePage.xaml
// clang: (the headers of XAML take g++ 1.4 GB, clang 0.9)
// libs: -L$ANGLE/bin/UAP/Win32 -l:libEGL.lib -l:libGLESv2.lib
// with: $ANGLE/bin/UAP/Win32/libEGL.dll $ANGLE/bin/UAP/Win32/libGLESv2.dll
#include <windows.h>
#include <unknwn.h>
#include <string>
#include <cmath>
#include <vector>
#undef GetCurrentTime
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.ApplicationModel.Activation.h>
#include <winrt/Windows.System.Threading.h>
#include <winrt/Windows.Graphics.Display.h>
#include <winrt/Windows.UI.Core.h>
#include <winrt/Windows.UI.Input.h>
#include <winrt/Windows.UI.Xaml.h>
#include <winrt/Windows.UI.Xaml.Controls.h>
#include <winrt/Windows.UI.Xaml.Controls.Primitives.h>
#include <winrt/Windows.UI.Xaml.Markup.h>
#include <winrt/Windows.UI.Xaml.Media.h>
#include <winrt/Windows.UI.Xaml.Navigation.h>
#include "GamePage.h"
#include "glsprites.h"
using namespace winrt;
using namespace winrt::Windows::Foundation;
using namespace winrt::Windows::UI::Xaml;
using namespace winrt::Windows::UI::Xaml::Controls;
using namespace winrt::Windows::UI::Xaml::Markup;
using namespace winrt::Windows::UI::Core;
using namespace winrt::Windows::System::Threading;
using winrt::Windows::ApplicationModel::Activation::LaunchActivatedEventArgs;

struct GamePage : PageT<GamePage, IComponentConnector>
{
    SwapChainPanel panel{ nullptr }; TextBlock text{ nullptr }; Button more{ nullptr }; StackPanel line{ nullptr }; GlSprites g; IAsyncAction draws{ nullptr }, reads{ nullptr }; CoreIndependentInputSource in{ nullptr }; volatile bool visible = true; volatile long moves = 0, presses = 0; float dpi = 0;
    GamePage()
    {
        Application::LoadComponent(*this, Uri(L"ms-appx:///GamePage.xaml")); g.display();
        auto w = Window::Current().CoreWindow(); w.VisibilityChanged([this](auto &&, VisibilityChangedEventArgs const &a) { visible = a.Visible(); }); w.KeyDown([this](auto &&, KeyEventArgs const &a) { if (a.VirtualKey() == Windows::System::VirtualKey::H) line.Visibility(line.Visibility() == Visibility::Visible ? Visibility::Collapsed : Visibility::Visible); });
        dpi = Windows::Graphics::Display::DisplayInformation::GetForCurrentView().LogicalDpi();
        Loaded([this](auto &&, auto &&) { try { g.surface(panel); draw(); } catch (hresult_error const &e) { text.Text(e.message()); } });
        reads = ThreadPool::RunAsync([this](IAsyncAction const &) {
            in = panel.CreateCoreIndependentInputSource(CoreInputDeviceTypes::Mouse | CoreInputDeviceTypes::Touch | CoreInputDeviceTypes::Pen);
            in.PointerPressed([this](auto &&, PointerEventArgs const &a) { auto p = a.CurrentPoint().Position(); g.tx = p.X; g.ty = p.Y; presses++; }); in.PointerReleased([this](auto &&, auto &&) { g.tx = -100; }); in.PointerMoved([this](auto &&, PointerEventArgs const &a) { moves++; if (g.tx > -100) { auto p = a.CurrentPoint().Position(); g.tx = p.X; g.ty = p.Y; } });
            in.Dispatcher().ProcessEvents(CoreProcessEventsOption::ProcessUntilQuit);
        }, WorkItemPriority::High, WorkItemOptions::TimeSliced);
    }
    void Connect(int32_t id, IInspectable const &t) { switch (id) { case ID_panel: panel = t.as<SwapChainPanel>(); break; case ID_line: line = t.as<StackPanel>(); break; case ID_text: text = t.as<TextBlock>(); break; case ID_more: more = t.as<Button>(); more.Click([this](auto &&, auto &&) { g.m_n = g.m_n >= 640 ? 40 : g.m_n * 2; }); break; } }
    void draw()
    {
        auto disp = Dispatcher();
        draws = ThreadPool::RunAsync([this, disp](IAsyncAction const &op) {
            try { g.current(); g.things(); } catch (hresult_error const &e) { hstring s = e.message(); disp.RunAsync(CoreDispatcherPriority::High, [this, s] { text.Text(s); }); return; }
            LARGE_INTEGER fq, b, s; QueryPerformanceFrequency(&fq); QueryPerformanceCounter(&s); int n = 0; DWORD t0 = GetTickCount();
            while (op.Status() == AsyncStatus::Started) {
                if (!visible) { Sleep(50); continue; }
                QueryPerformanceCounter(&b); g.frame((float)((double)(b.QuadPart - s.QuadPart) / fq.QuadPart)); n++;
                if (GetTickCount() - t0 >= 3000) { int v = (int)(n * 10000 / (GetTickCount() - t0)); std::wstring l = std::to_wstring(v / 10) + L"." + std::to_wstring(v % 10) + L" pictures/s, " + std::to_wstring(g.m_n) + L" sprites, " + std::to_wstring(g.w) + L" x " + std::to_wstring(g.h) + L", pressed " + std::to_wstring(presses) + L" times"; disp.RunAsync(CoreDispatcherPriority::Normal, [this, l] { text.Text(l); }); n = 0; t0 = GetTickCount(); }
            }
        }, WorkItemPriority::High, WorkItemOptions::TimeSliced);
    }
};
struct App : ApplicationT<App>
{
    App() { Application::LoadComponent(*this, Uri(L"ms-appx:///XglApp.xaml")); Suspending([](auto &&, auto &&) {}); }
    void OnLaunched(LaunchActivatedEventArgs const &e)
    {
        if (e.PrelaunchActivated()) return;
        auto f = Window::Current().Content().try_as<Frame>(); if (!f) { f = Frame(); Window::Current().Content(f); }
        if (!f.Content()) f.Content(make<GamePage>());
        Window::Current().Activate();
    }
};
int __stdcall wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) { init_apartment(); Application::Start([](auto &&) { make<App>(); }); return 0; }
