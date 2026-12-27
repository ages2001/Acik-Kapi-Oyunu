// glapp.cpp - a small packaged program (UWP) that draws with OpenGL ES 2 through ANGLE
// by the Retro Driver Consortium (initial development: ages2001)
//
// ANGLE (Google's, in Microsoft's build for UWP: NuGet ANGLE.WindowsStore)
// turns OpenGL ES into Direct3D 11.  Engines like cocos2d-x use it for their
// Windows 10 programs.  This one draws what such an engine draws: sprites with
// a texture and colours, from one buffer, with an engine's usual shader.
// libs: -L$ANGLE/bin/UAP/Win32 -l:libEGL.lib -l:libGLESv2.lib
// with: $ANGLE/bin/UAP/Win32/libEGL.dll $ANGLE/bin/UAP/Win32/libGLESv2.dll
#include <windows.h>
#include <unknwn.h>
#include <cmath>
#include <vector>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.ApplicationModel.Core.h>
#include <winrt/Windows.ApplicationModel.Activation.h>
#include <winrt/Windows.UI.Core.h>
#include <winrt/Windows.UI.ViewManagement.h>
#include "glsprites.h"
using namespace winrt;
using namespace winrt::Windows::ApplicationModel::Core;
using namespace winrt::Windows::ApplicationModel::Activation;
using namespace winrt::Windows::UI::Core;
using namespace winrt::Windows::UI::ViewManagement;

struct App : implements<App, IFrameworkViewSource, IFrameworkView>
{
    CoreWindow m_w{ nullptr }; GlSprites g; bool m_vis = true;
    IFrameworkView CreateView() { return *this; }
    void Initialize(CoreApplicationView const &v) { v.Activated([](CoreApplicationView const &, IActivatedEventArgs const &) { CoreWindow::GetForCurrentThread().Activate(); }); }
    void Load(hstring const &) {} void Uninitialize() {}
    void SetWindow(CoreWindow const &w) { m_w = w; w.VisibilityChanged([this](CoreWindow const &, VisibilityChangedEventArgs const &a) { m_vis = a.Visible(); }); w.PointerPressed([this](CoreWindow const &, PointerEventArgs const &) { g.m_n = g.m_n >= 640 ? 40 : g.m_n * 2; }); }
    void Run()
    {
        try { g.display(); g.surface(m_w); g.current(); g.things(); ApplicationView::GetForCurrentView().Title(to_hstring((const char *)glGetString(0x1F01))); } catch (hresult_error const &e) { MessageBoxW(nullptr, e.message().c_str(), L"GLAPP", MB_ICONERROR); return; }
        auto d = m_w.Dispatcher(); LARGE_INTEGER fq, b, s; QueryPerformanceFrequency(&fq); QueryPerformanceCounter(&s); int n = 0; DWORD t0 = GetTickCount();
        for (;;) { if (!m_vis) { d.ProcessEvents(CoreProcessEventsOption::ProcessOneAndAllPending); continue; } d.ProcessEvents(CoreProcessEventsOption::ProcessAllIfPresent); QueryPerformanceCounter(&b); g.frame((float)((double)(b.QuadPart - s.QuadPart) / fq.QuadPart)); n++; if (GetTickCount() - t0 >= 4000) { wchar_t w[80]; int v = (int)(n * 10000 / (GetTickCount() - t0)); wsprintfW(w, L"%d.%d pictures/s, %d sprites", v / 10, v % 10, g.m_n); ApplicationView::GetForCurrentView().Title(w); n = 0; t0 = GetTickCount(); } }
    }
};
int __stdcall wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) { init_apartment(); CoreApplication::Run(make<App>()); return 0; }
