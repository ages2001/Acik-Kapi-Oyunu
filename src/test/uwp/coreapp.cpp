// coreapp.cpp - a small packaged program (UWP): its window, its events, its package, its settings
// by the Retro Driver Consortium (initial development: ages2001)
//
// C++/WinRT, built by tools/mkuwpt.sh into COREAPP.APPX.  It asks the Windows
// Runtime for the things every such program needs and shows the answers in its
// window; a line that is wrong says FAIL.  What it draws goes through the
// window's handle (ICoreWindowInterop) and GDI: no Direct3D in this one.
#include <windows.h>
#include <unknwn.h>
#include <inspectable.h>
#include <string>
#include <vector>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.ApplicationModel.h>
#include <winrt/Windows.ApplicationModel.Core.h>
#include <winrt/Windows.ApplicationModel.Activation.h>
#include <winrt/Windows.UI.Core.h>
#include <winrt/Windows.UI.Input.h>
#include <winrt/Windows.UI.ViewManagement.h>
#include <winrt/Windows.Graphics.Display.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.System.h>
#include <winrt/Windows.System.Profile.h>
#include <winrt/Windows.Foundation.Metadata.h>
#include <winrt/Windows.Security.Cryptography.h>

using namespace winrt;
using namespace winrt::Windows::Foundation;
using namespace winrt::Windows::Foundation::Collections;
using namespace winrt::Windows::ApplicationModel;
using namespace winrt::Windows::ApplicationModel::Core;
using namespace winrt::Windows::ApplicationModel::Activation;
using namespace winrt::Windows::UI::Core;
using namespace winrt::Windows::UI::ViewManagement;
using namespace winrt::Windows::Graphics::Display;
using namespace winrt::Windows::Storage;
using namespace winrt::Windows::Storage::Streams;

struct IWindowInterop : ::IUnknown { virtual HRESULT __stdcall get_WindowHandle(HWND *h) = 0; virtual HRESULT __stdcall put_MessageHandled(unsigned char v) = 0; };
__CRT_UUID_DECL(IWindowInterop, 0x45D64A29, 0xA63E, 0x4CB6, 0xB4, 0x98, 0x57, 0x81, 0xD2, 0x98, 0xCB, 0x4F)

static std::vector<std::wstring> g_lines; static int g_fail, g_ok;
static void say(std::wstring const &s) { g_lines.push_back(s); }
static void check(bool ok, wchar_t const *what) { if (ok) g_ok++; else { g_fail++; say(std::wstring(L"FAIL: ") + what); } }
template <typename F> static void part(wchar_t const *what, F f) { try { f(); } catch (hresult_error const &e) { wchar_t b[32]; wsprintfW(b, L" (%08lX)", (unsigned long)(int32_t)e.code()); g_fail++; say(std::wstring(L"FAIL: ") + what + L": " + std::wstring(e.message().c_str()) + b); } }

struct App : implements<App, IFrameworkViewSource, IFrameworkView>
{
    HWND m_h = nullptr; bool m_dirty = true; std::wstring m_ev = L"no event yet"; int m_moves = 0, m_keys = 0; Point m_at{ 0, 0 }; std::wstring m_typed;

    IFrameworkView CreateView() { return *this; }
    void Initialize(CoreApplicationView const &v) { check(v.IsMain(), L"CoreApplicationView.IsMain"); v.Activated([this](CoreApplicationView const &, IActivatedEventArgs const &a) { check(a.Kind() == ActivationKind::Launch, L"the kind of activation"); m_ev = L"Activated"; CoreWindow::GetForCurrentThread().Activate(); }); }
    void Load(hstring const &e) { say(L"Entry point: " + std::wstring(e.c_str())); }
    void Uninitialize() {}
    void SetWindow(CoreWindow const &w)
    {
        auto in = w.as<IWindowInterop>(); check_hresult(in->get_WindowHandle(&m_h));
        w.SizeChanged([this](CoreWindow const &, WindowSizeChangedEventArgs const &a) { wchar_t b[80]; wsprintfW(b, L"SizeChanged %d x %d", (int)a.Size().Width, (int)a.Size().Height); m_ev = b; m_dirty = true; });
        w.PointerPressed([this](CoreWindow const &, PointerEventArgs const &a) { auto p = a.CurrentPoint(); m_at = p.Position(); m_ev = p.Properties().IsLeftButtonPressed() ? L"PointerPressed (left)" : L"PointerPressed (other)"; m_dirty = true; });
        w.PointerMoved([this](CoreWindow const &, PointerEventArgs const &a) { m_at = a.CurrentPoint().Position(); m_moves++; m_dirty = true; });
        w.KeyDown([this](CoreWindow const &, KeyEventArgs const &a) { wchar_t b[80]; wsprintfW(b, L"KeyDown %d (scan code %d)", (int)a.VirtualKey(), (int)a.KeyStatus().ScanCode); m_ev = b; m_keys++; m_dirty = true; });
        w.CharacterReceived([this](CoreWindow const &, CharacterReceivedEventArgs const &a) { if (a.KeyCode() >= 32) m_typed += (wchar_t)a.KeyCode(); m_dirty = true; });
        w.VisibilityChanged([this](CoreWindow const &, VisibilityChangedEventArgs const &) { m_dirty = true; });
        w.Activated([this](CoreWindow const &, WindowActivatedEventArgs const &) { m_dirty = true; });
        tests();
    }
    void tests()
    {
        part(L"Package", [] { auto p = Package::Current(); say(L"Package: " + std::wstring(p.Id().FullName().c_str())); say(L"Folder: " + std::wstring(p.InstalledLocation().Path().c_str())); check(p.Id().Architecture() == Windows::System::ProcessorArchitecture::X86, L"PackageId.Architecture");
            wchar_t b[300]; UINT32 n = 300; typedef LONG(WINAPI *P)(UINT32 *, PWSTR); P f = (P)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetCurrentPackageFullName"); check(f && f(&n, b) == 0 && p.Id().FullName() == b, L"GetCurrentPackageFullName says the same"); });
        part(L"Settings", [] { auto v = ApplicationData::Current().LocalSettings().Values(); int n = unbox_value_or<int>(v.TryLookup(L"starts"), 0) + 1; v.Insert(L"starts", box_value(n)); v.Insert(L"name", box_value(L"RetroExtender")); check(unbox_value<int>(v.Lookup(L"starts")) == n, L"a setting read back"); check(v.HasKey(L"name") && !v.HasKey(L"nobody"), L"IMap.HasKey"); wchar_t b[60]; wsprintfW(b, L"Started %d time(s), says LocalSettings", n); say(b);
            ApplicationDataCompositeValue c; c.Insert(L"x", box_value(1.5)); v.Insert(L"both", c); check(unbox_value<double>(v.Lookup(L"both").as<ApplicationDataCompositeValue>().Lookup(L"x")) == 1.5, L"a composite setting"); int k = 0; for (auto const &e : v) { (void)e.Key(); k++; } check(k == (int)v.Size(), L"going through the settings"); });
        part(L"Files", [] { auto f = ApplicationData::Current().LocalFolder(); say(L"LocalFolder: " + std::wstring(f.Path().c_str())); auto op = f.CreateFileAsync(L"A long file name.txt", CreationCollisionOption::ReplaceExisting); auto file = op.get(); FileIO::WriteTextAsync(file, L"Merhaba d\u00fcnya").get(); check(FileIO::ReadTextAsync(file).get() == L"Merhaba d\u00fcnya", L"a text written and read"); check(file.Name() == L"A long file name.txt", L"StorageFile.Name");
            auto s = file.OpenAsync(FileAccessMode::Read).get(); check(s.Size() == 14, L"the size of the stream"); DataReader r(s.GetInputStreamAt(0)); check(r.LoadAsync(7).get() == 7, L"DataReader.LoadAsync"); check(r.ReadString(7) == L"Merhaba", L"DataReader.ReadString"); int k = 0; for (auto const &i : f.GetFilesAsync().get()) if (i.Name() == L"A long file name.txt") k++; check(k == 1, L"StorageFolder.GetFilesAsync"); });
        part(L"Uri", [] { Uri u(L"http://user@www.example.com:8080/a/b/c.txt?q=1#f"); check(u.Host() == L"www.example.com" && u.Port() == 8080 && u.Path() == L"/a/b/c.txt" && u.Query() == L"?q=1" && u.Fragment() == L"#f" && u.UserName() == L"user" && u.Extension() == L".txt" && u.Domain() == L"example.com", L"the parts of a Uri"); check(u.CombineUri(L"../d.txt").AbsoluteUri() == L"http://user@www.example.com:8080/a/d.txt", L"Uri.CombineUri"); auto f = StorageFile::GetFileFromApplicationUriAsync(Uri(L"ms-appx:///AppxManifest.xml")).get(); check(f.Name() == L"AppxManifest.xml", L"a file by ms-appx:///"); });
        part(L"Values", [] { auto v = PropertyValue::CreateUInt32(77).as<IPropertyValue>(); check(v.Type() == PropertyType::UInt32 && v.GetInt64() == 77 && v.GetDouble() == 77.0, L"PropertyValue"); PropertySet s; int n = 0; s.MapChanged([&](IObservableMap<hstring, IInspectable> const &, IMapChangedEventArgs<hstring> const &a) { if (a.CollectionChange() == CollectionChange::ItemInserted && a.Key() == L"k") n++; }); s.Insert(L"k", nullptr); check(n == 1 && s.Size() == 1, L"PropertySet.MapChanged"); });
        part(L"Bytes", [] { using namespace winrt::Windows::Security::Cryptography; auto b = CryptographicBuffer::ConvertStringToBinary(L"RetroExtender", BinaryStringEncoding::Utf8); check(CryptographicBuffer::EncodeToBase64String(b) == L"UmV0cm9FeHRlbmRlcg==", L"Base64"); check(CryptographicBuffer::EncodeToHexString(b).size() == 26, L"hexadecimal"); InMemoryRandomAccessStream m; DataWriter w(m); w.WriteInt32(0x01020304); w.WriteString(L"abc"); check(w.StoreAsync().get() == 7 && m.Size() == 7, L"DataWriter into memory"); });
        part(L"Display", [] { auto d = DisplayInformation::GetForCurrentView(); wchar_t b[120]; auto c = CoreWindow::GetForCurrentThread().Bounds(); wsprintfW(b, L"Display: %d dpi, scale %d %%, window %d x %d", (int)d.LogicalDpi(), (int)d.ResolutionScale(), (int)c.Width, (int)c.Height); say(b); auto v = Windows::System::Profile::AnalyticsInfo::VersionInfo(); say(L"Device family: " + std::wstring(v.DeviceFamily().c_str()) + L" " + std::wstring(v.DeviceFamilyVersion().c_str())); check(Metadata::ApiInformation::IsTypePresent(L"Windows.UI.Core.CoreWindow") && !Metadata::ApiInformation::IsTypePresent(L"Windows.No.Such"), L"ApiInformation"); ApplicationView::GetForCurrentView().Title(L"Tests"); });
        part(L"Threads", [this] { auto d = CoreWindow::GetForCurrentThread().Dispatcher(); check(d.HasThreadAccess(), L"HasThreadAccess"); HANDLE t = CreateThread(nullptr, 0, [](void *p) WINAPI -> DWORD { try { auto d = *(CoreDispatcher *)p; init_apartment(); check(!d.HasThreadAccess(), L"HasThreadAccess of another thread"); d.RunAsync(CoreDispatcherPriority::Normal, [] { g_ok++; say(L"RunAsync from another thread: done"); }); } catch (...) { g_fail++; } return 0; }, &d, 0, nullptr); DWORD t0 = GetTickCount(); size_t n = g_lines.size(); while (g_lines.size() == n && GetTickCount() - t0 < 5000) d.ProcessEvents(CoreProcessEventsOption::ProcessAllIfPresent); WaitForSingleObject(t, 5000); CloseHandle(t); check(g_lines.size() > n, L"a task from another thread"); });
        wchar_t b[60]; wsprintfW(b, L"%d checks right, %d wrong", g_ok, g_fail); say(b);
        if (GetEnvironmentVariableW(L"UWPT_LOG", nullptr, 0)) { wchar_t f[MAX_PATH]; GetEnvironmentVariableW(L"UWPT_LOG", f, MAX_PATH); HANDLE h = CreateFileW(f, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); if (h != INVALID_HANDLE_VALUE) { for (auto const &l : g_lines) { auto s = to_string(l) + "\r\n"; DWORD w; WriteFile(h, s.data(), (DWORD)s.size(), &w, nullptr); } CloseHandle(h); } }
    }
    void draw()
    {
        RECT r; GetClientRect(m_h, &r); HDC w = GetDC(m_h), dc = CreateCompatibleDC(w); HBITMAP bm = CreateCompatibleBitmap(w, r.right, r.bottom); HGDIOBJ o = SelectObject(dc, bm);
        for (int y = 0; y < r.bottom; y += 4) { RECT q = { 0, y, r.right, y + 4 }; HBRUSH b = CreateSolidBrush(RGB(0, 40 + 80 * y / (r.bottom + 1), 100 + 120 * y / (r.bottom + 1))); FillRect(dc, &q, b); DeleteObject(b); }
        HFONT big = CreateFontW(-24, 0, 0, 0, 700, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, L"Arial"), sm = CreateFontW(-13, 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, L"Arial"); SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(255, 255, 255));
        HGDIOBJ f = SelectObject(dc, big); TextOutW(dc, 16, 10, L"A UWP program (C++/WinRT)", 25); SelectObject(dc, sm); int y = 48;
        for (auto const &l : g_lines) { SetTextColor(dc, l.compare(0, 4, L"FAIL") ? RGB(255, 255, 255) : RGB(255, 255, 0)); TextOutW(dc, 16, y, l.c_str(), (int)l.size()); y += 18; }
        wchar_t b[200]; SetTextColor(dc, RGB(255, 255, 128)); wsprintfW(b, L"Last event: %s   pointer %d, %d   moves %d   keys %d", m_ev.c_str(), (int)m_at.X, (int)m_at.Y, m_moves, m_keys); TextOutW(dc, 16, y + 8, b, lstrlenW(b)); auto t = L"Typed: " + m_typed; TextOutW(dc, 16, y + 26, t.c_str(), (int)t.size());
        BitBlt(w, 0, 0, r.right, r.bottom, dc, 0, 0, SRCCOPY); SelectObject(dc, f); SelectObject(dc, o); DeleteObject(big); DeleteObject(sm); DeleteObject(bm); DeleteDC(dc); ReleaseDC(m_h, w);
    }
    void Run()
    {
        auto w = CoreWindow::GetForCurrentThread(); auto d = w.Dispatcher();
        for (;;) { d.ProcessEvents(m_dirty ? CoreProcessEventsOption::ProcessAllIfPresent : CoreProcessEventsOption::ProcessOneAndAllPending); if (m_dirty) { m_dirty = false; draw(); } }
    }
};
int __stdcall wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) { init_apartment(); CoreApplication::Run(make<App>()); return 0; }
