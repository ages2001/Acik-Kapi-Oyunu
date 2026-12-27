// xamlapp.cpp - a small packaged program with a XAML page: layout, texts, buttons, resources, styles, events, properties of its own
// by the Retro Driver Consortium (initial development: ages2001)
//
// xaml: xamlapp/App.xaml xamlapp/MainPage.xaml
// clang: (the headers of XAML take g++ 1.4 GB, clang 0.9)
// C++/WinRT, built by tools/mkuwpt.sh into XAMLAPP.APPX; the pages are
// compiled by tools/mkxbf.py.  The things Visual Studio's compiler writes for
// a page (IComponentConnector, IXamlMetadataProvider) are written out here.
#include <windows.h>
#include <unknwn.h>
#include <string>
#include <cmath>
#undef GetCurrentTime
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.ApplicationModel.Activation.h>
#include <winrt/Windows.UI.Core.h>
#include <winrt/Windows.UI.Xaml.h>
#include <winrt/Windows.UI.Xaml.Controls.h>
#include <winrt/Windows.UI.Xaml.Controls.Primitives.h>
#include <winrt/Windows.UI.Xaml.Markup.h>
#include <winrt/Windows.UI.Xaml.Media.h>
#include <winrt/Windows.UI.Xaml.Interop.h>
#include <winrt/Windows.UI.Xaml.Navigation.h>
#include "MainPage.h"
using namespace winrt;
using namespace winrt::Windows::Foundation;
using namespace winrt::Windows::UI::Xaml;
using namespace winrt::Windows::UI::Xaml::Controls;
using namespace winrt::Windows::UI::Xaml::Markup;
using winrt::Windows::ApplicationModel::Activation::LaunchActivatedEventArgs;

static int g_ok, g_bad; static std::wstring g_what;
static void say(bool ok, wchar_t const *what) { if (ok) g_ok++; else { g_bad++; g_what += what; g_what += L"; "; } }

struct MainPage : PageT<MainPage, IComponentConnector>
{
    TextBlock title{ nullptr }, status{ nullptr }; Button more{ nullptr }, less{ nullptr }; CheckBox check{ nullptr }; TextBox name{ nullptr }; ProgressBar bar{ nullptr }; Canvas shapes{ nullptr }; Grid root{ nullptr }; int n = 0, changed = 0; std::wstring order;
    static DependencyProperty Level() { static DependencyProperty p = DependencyProperty::Register(L"Level", { L"Int32", Interop::TypeKind::Primitive }, { L"XamlApp.MainPage", Interop::TypeKind::Custom }, PropertyMetadata(box_value(7), [](DependencyObject const &d, DependencyPropertyChangedEventArgs const &e) { (void)d; if (unbox_value<int>(e.OldValue()) == 7 && unbox_value<int>(e.NewValue()) == 9) g_ok++; else g_bad++; })); return p; }
    MainPage() { Application::LoadComponent(*this, Uri(L"ms-appx:///MainPage.xaml")); Loaded([this](auto &&, auto &&) { order += L"L"; loaded(); }); SizeChanged([this](auto &&, SizeChangedEventArgs const &) { order += L"S"; }); }
    void Connect(int32_t id, IInspectable const &t)
    {
        switch (id) {
        case ID_root: root = t.as<Grid>(); break; case ID_title: title = t.as<TextBlock>(); break; case ID_status: status = t.as<TextBlock>(); break; case ID_bar: bar = t.as<ProgressBar>(); break; case ID_shapes: shapes = t.as<Canvas>(); break;
        case ID_more: more = t.as<Button>(); more.Click([this](auto &&, auto &&) { count(1); }); break; case ID_less: less = t.as<Button>(); less.Click([this](auto &&, auto &&) { count(-1); }); break;
        case ID_check: check = t.as<CheckBox>(); check.Checked([this](auto &&, auto &&) { shapes.Visibility(Visibility::Visible); }); check.Unchecked([this](auto &&, auto &&) { shapes.Visibility(Visibility::Collapsed); }); break;
        case ID_name: name = t.as<TextBox>(); name.TextChanged([this](auto &&, auto &&) { title.Text(name.Text().empty() ? L"XAML Test" : L"Hello, " + name.Text()); }); break;
        }
    }
    void count(int d) { n += d; more.Content(box_value(L"Count: " + to_hstring(n))); bar.Value(30 + n * 5); }
    void OnNavigatedTo(Navigation::NavigationEventArgs const &e) { order += L"N"; say(unbox_value_or<hstring>(e.Parameter(), L"") == L"start", L"parameter"); }
    void loaded()
    {
        say(root && title && status && more && less && check && name && bar && shapes, L"Connect"); say(order.find(L'N') < order.find(L'L'), L"order");
        say(title.Text() == L"XAML Test" && title.FontSize() == 26, L"StaticResource"); say(more.FontWeight().Weight == 700 && less.FontWeight().Weight == 400, L"Style"); say(status.FontSize() == 15, L"implicit style");
        auto b = more.Background().try_as<Media::SolidColorBrush>(); say(b && b.Color().R == 0x20 && b.Color().B == 0x80, L"brush"); say(FindName(L"bar").try_as<ProgressBar>() == bar, L"FindName"); say(Grid::GetRow(status) == 2 && Grid::GetRowSpan(status) == 1, L"Grid.Row");
        say(ActualWidth() > 100 && root.ActualWidth() == ActualWidth() && ActualHeight() == Window::Current().Bounds().Height, L"ActualWidth"); say(more.ActualWidth() > 20 && more.ActualHeight() > 10 && more.ActualHeight() < 60, L"button size");
        say(unbox_value<int>(GetValue(Level())) == 7, L"default"); SetValue(Level(), box_value(9)); say(unbox_value<int>(GetValue(Level())) == 9, L"SetValue"); say(unbox_value<double>(bar.GetValue(Primitives::RangeBase::ValueProperty())) == 30, L"GetValue");
        auto tok = bar.RegisterPropertyChangedCallback(Primitives::RangeBase::ValueProperty(), [this](auto &&, auto &&) { changed++; }); bar.Value(40); bar.UnregisterPropertyChangedCallback(Primitives::RangeBase::ValueProperty(), tok); bar.Value(30); say(changed == 1, L"RegisterPropertyChangedCallback");
        auto q = more.TransformToVisual(*this).TransformPoint({ 0, 0 }); say(q.X >= 12 && q.Y > 40, L"TransformToVisual"); say(Media::VisualTreeHelper::GetParent(root).try_as<Page>() == *this, L"GetParent"); say(Frame() && Frame().Content().try_as<Page>() == *this, L"Frame");
        say(unbox_value<hstring>(Application::Current().Resources().Lookup(box_value(L"AppName"))) == L"XAML Test", L"Resources"); say(std::isnan(title.Width()) && title.HorizontalAlignment() == HorizontalAlignment::Stretch, L"defaults");
        Dispatcher().RunAsync(Windows::UI::Core::CoreDispatcherPriority::Low, [this] { status.Text(to_hstring(g_ok) + L" right, " + to_hstring(g_bad) + L" wrong" + (g_bad ? L": " + g_what : L"")); });
    }
};
struct XType : implements<XType, IXamlType>
{
    hstring n; XType(hstring const &s) : n(s) {}
    IXamlType BaseType() { return nullptr; } IXamlMember ContentProperty() { return nullptr; } hstring FullName() { return n; } bool IsArray() { return false; } bool IsCollection() { return false; } bool IsConstructible() { return true; } bool IsDictionary() { return false; } bool IsMarkupExtension() { return false; } bool IsBindable() { return false; }
    IXamlType ItemType() { return nullptr; } IXamlType KeyType() { return nullptr; } Interop::TypeName UnderlyingType() { return { n, Interop::TypeKind::Custom }; } IInspectable ActivateInstance() { return make<MainPage>(); } IInspectable CreateFromString(hstring const &) { return nullptr; } IXamlMember GetMember(hstring const &) { return nullptr; } void AddToVector(IInspectable const &, IInspectable const &) {} void AddToMap(IInspectable const &, IInspectable const &, IInspectable const &) {} void RunInitializer() {}
};
struct App : ApplicationT<App, IXamlMetadataProvider>
{
    App() { Application::LoadComponent(*this, Uri(L"ms-appx:///App.xaml")); }
    void OnLaunched(LaunchActivatedEventArgs const &)
    {
        Frame f; f.Navigate({ L"XamlApp.MainPage", Interop::TypeKind::Custom }, box_value(L"start")); Window::Current().Content(f); Window::Current().Activate();
    }
    IXamlType GetXamlType(Interop::TypeName const &t) { return GetXamlType(t.Name); } IXamlType GetXamlType(hstring const &s) { return s == L"XamlApp.MainPage" ? make<XType>(s) : nullptr; } com_array<XmlnsDefinition> GetXmlnsDefinitions() { return {}; }
};
int __stdcall wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) { init_apartment(); Application::Start([](auto &&) { make<App>(); }); return 0; }
