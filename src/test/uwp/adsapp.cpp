// adsapp.cpp - a packaged program with a framework package: Microsoft's advertising library (Microsoft.Advertising.Xaml, NuGet)
// by the Retro Driver Consortium (initial development: ages2001)
//
// Many programs of the Store have that library, made with C++/CX.  Its service
// has ended (2020), so all that can be tested is that its classes are there,
// that they start, and that they tell the program about their failure.  The
// numbers are the ones Microsoft's documentation gives for tests.
// xaml: adsapp/AdsApp.xaml adsapp/AdsPage.xaml
// clang: (the headers of XAML take g++ 1.4 GB, clang 0.9)
// libs: -I$ADS
#include <windows.h>
#include <unknwn.h>
#include <string>
#undef GetCurrentTime
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.ApplicationModel.Activation.h>
#include <winrt/Windows.UI.Core.h>
#include <winrt/Windows.UI.Xaml.h>
#include <winrt/Windows.UI.Xaml.Controls.h>
#include <winrt/Windows.UI.Xaml.Markup.h>
#include <winrt/Windows.UI.Xaml.Media.h>
#include <winrt/Windows.UI.Xaml.Navigation.h>
#include <winrt/Microsoft.Advertising.WinRT.UI.h>
#include "AdsPage.h"
using namespace winrt;
using namespace winrt::Windows::Foundation;
using namespace winrt::Windows::UI::Xaml;
using namespace winrt::Windows::UI::Xaml::Controls;
using namespace winrt::Windows::UI::Xaml::Markup;
using namespace winrt::Microsoft::Advertising::WinRT::UI;
using winrt::Windows::ApplicationModel::Activation::LaunchActivatedEventArgs;

struct AdsPage : PageT<AdsPage, IComponentConnector>
{
    TextBlock text{ nullptr }; Border place{ nullptr }; InterstitialAd ad{ nullptr }; AdControl box{ nullptr }; std::wstring all;
    void say(std::wstring const &s) { all += s + L"\n"; if (Dispatcher().HasThreadAccess()) text.Text(all); else Dispatcher().RunAsync(Windows::UI::Core::CoreDispatcherPriority::Normal, [this] { text.Text(all); }); }
    AdsPage()
    {
        Application::LoadComponent(*this, Uri(L"ms-appx:///AdsPage.xaml"));
        Loaded([this](auto &&, auto &&) {
            try {
                ad = InterstitialAd(); say(L"InterstitialAd made, state " + std::to_wstring((int)ad.State()));
                ad.ErrorOccurred([this](auto &&, AdErrorEventArgs const &e) { say(L"InterstitialAd: error " + std::to_wstring((int)e.ErrorCode()) + L", " + std::wstring(e.ErrorMessage())); }); ad.AdReady([this](auto &&, auto &&) { say(L"InterstitialAd: ready"); });
                ad.RequestAd(AdType::Video, L"d25517cb-12d4-4699-8bdc-52040c712cab", L"test"); say(L"RequestAd called, state " + std::to_wstring((int)ad.State()));
            } catch (hresult_error const &e) { say(L"InterstitialAd: " + std::wstring(e.message()) + L" " + std::to_wstring((unsigned)e.code())); }
            try {
                box = AdControl(); box.ErrorOccurred([this](auto &&, AdErrorEventArgs const &e) { say(L"AdControl: error " + std::to_wstring((int)e.ErrorCode()) + L", " + std::wstring(e.ErrorMessage())); });
                box.ApplicationId(L"3f83fe91-d6be-434d-a0ae-7351c5a997f1"); box.AdUnitId(L"test"); box.Width(300); box.Height(50); place.Child(box); say(L"AdControl made and put in its place");
            } catch (hresult_error const &e) { say(L"AdControl: " + std::wstring(e.message()) + L" " + std::to_wstring((unsigned)e.code())); }
        });
    }
    void Connect(int32_t id, IInspectable const &t) { switch (id) { case ID_text: text = t.as<TextBlock>(); break; case ID_place: place = t.as<Border>(); break; } }
};
struct App : ApplicationT<App>
{
    App() { Application::LoadComponent(*this, Uri(L"ms-appx:///AdsApp.xaml")); }
    void OnLaunched(LaunchActivatedEventArgs const &) { Frame f; f.Content(make<AdsPage>()); Window::Current().Content(f); Window::Current().Activate(); }
};
int __stdcall wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) { init_apartment(); Application::Start([](auto &&) { make<App>(); }); return 0; }
