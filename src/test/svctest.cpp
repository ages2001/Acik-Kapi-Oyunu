// svctest.cpp - classes of REXWRT.DLL that answer questions, without a package:  SVCTEST [FILE]
// by the Retro Driver Consortium (initial development: ages2001) (RetroExtender test; built by tools/mkwebtest.sh CPPWINRT_INCLUDE svctest)
#include <windows.h>
#include <stdio.h>
#include <string>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.Security.Cryptography.h>
#include <winrt/Windows.Security.Cryptography.Core.h>
#include <winrt/Windows.Gaming.Input.h>
#include <winrt/Windows.Devices.Sensors.h>
#include <winrt/Windows.Devices.Enumeration.h>
#include <winrt/Windows.System.Display.h>
#include <winrt/Windows.System.UserProfile.h>
#include <winrt/Windows.ApplicationModel.h>
#include <winrt/Windows.ApplicationModel.Background.h>
#include <winrt/Windows.ApplicationModel.DataTransfer.h>
#include <winrt/Windows.ApplicationModel.Store.h>
#include <winrt/Windows.UI.Notifications.h>
#include <winrt/Windows.UI.ViewManagement.h>
using namespace winrt; using namespace winrt::Windows::Foundation; using namespace winrt::Windows::Security::Cryptography; using namespace winrt::Windows::Security::Cryptography::Core; using namespace winrt::Windows::ApplicationModel::DataTransfer;
static HRESULT(WINAPI *g_get)(void *, void **); static int bad, good;
static int32_t __stdcall factory(void *name, winrt::guid const &iid, void **out) noexcept { ::IUnknown *u = nullptr; *out = nullptr; HRESULT hr = g_get(name, (void **)&u); if (FAILED(hr)) return hr; if (!u) return E_FAIL; hr = u->QueryInterface(reinterpret_cast<GUID const &>(iid), out); u->Release(); return hr; }
static void ck(bool ok, const char *w) { if (ok) good++; else bad++; printf("%s %s\n", ok ? "ok  " : "FAIL", w); fflush(stdout); }
template <typename F> static void part(const char *w, F f) { try { f(); } catch (hresult_error const &e) { bad++; printf("FAIL %s: %08lX\n", w, (unsigned long)(int32_t)e.code()); fflush(stdout); } }
template <typename F> static bool fails(F f) { try { f(); return false; } catch (hresult_error const &) { return true; } }
static hstring hex(winrt::Windows::Storage::Streams::IBuffer const &b) { return CryptographicBuffer::EncodeToHexString(b); }
static auto txt(wchar_t const *s) { return CryptographicBuffer::ConvertStringToBinary(s, BinaryStringEncoding::Utf8); }
int main(int c, char **a)
{
    if (c > 1) freopen(a[1], "w", stdout);
    HMODULE m = LoadLibraryA("REXWRT.DLL"); g_get = m ? (HRESULT(WINAPI *)(void *, void **))GetProcAddress(m, "WrtGetFactory") : nullptr; if (!g_get) { printf("REXWRT.DLL: error %lu\n", GetLastError()); return 1; } winrt_activation_handler = factory;
    part("hashes", [] { ck(hex(HashAlgorithmProvider::OpenAlgorithm(HashAlgorithmNames::Md5()).HashData(txt(L"abc"))) == L"900150983cd24fb0d6963f7d28e17f72", "MD5"); ck(hex(HashAlgorithmProvider::OpenAlgorithm(L"SHA1").HashData(txt(L"abc"))) == L"a9993e364706816aba3e25717850c26c9cd0d89d", "SHA1");
        auto p = HashAlgorithmProvider::OpenAlgorithm(HashAlgorithmNames::Sha256()); auto h = p.CreateHash(); h.Append(txt(L"a")); h.Append(txt(L"bc")); ck(p.HashLength() == 32 && hex(h.GetValueAndReset()) == L"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "SHA256 in two pieces"); ck(hex(h.GetValueAndReset()) == L"e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855", "SHA256 of nothing, after the reset"); ck(fails([] { HashAlgorithmProvider::OpenAlgorithm(L"NOHASH"); }), "an algorithm that does not exist"); });
    part("HMAC", [] { auto p = MacAlgorithmProvider::OpenAlgorithm(MacAlgorithmNames::HmacSha256()); auto k = p.CreateKey(txt(L"key")); auto d = txt(L"The quick brown fox jumps over the lazy dog"); auto s = CryptographicEngine::Sign(k, d); ck(hex(s) == L"f7bc83f430538424b13298e6aa6fb143ef4d59a14946175997479dbc2d1a3cd8", "HMAC_SHA256"); ck(CryptographicEngine::VerifySignature(k, d, s) && !CryptographicEngine::VerifySignature(k, txt(L"other"), s), "VerifySignature"); });
    part("AES", [] { auto p = SymmetricKeyAlgorithmProvider::OpenAlgorithm(SymmetricAlgorithmNames::AesCbc()); auto k = p.CreateSymmetricKey(CryptographicBuffer::DecodeFromHexString(L"2b7e151628aed2a6abf7158809cf4f3c")); auto iv = CryptographicBuffer::DecodeFromHexString(L"000102030405060708090a0b0c0d0e0f"); auto e = CryptographicEngine::Encrypt(k, CryptographicBuffer::DecodeFromHexString(L"6bc1bee22e409f96e93d7e117393172a"), iv); ck(hex(e) == L"7649abac8119b246cee98e9b12e9197d", "AES-128-CBC (NIST's example)");
        auto q = SymmetricKeyAlgorithmProvider::OpenAlgorithm(L"AES_CBC_PKCS7"); auto k2 = q.CreateSymmetricKey(CryptographicBuffer::DecodeFromHexString(L"2b7e151628aed2a6abf7158809cf4f3c")); auto e2 = CryptographicEngine::Encrypt(k2, txt(L"a text of some length"), iv); ck(e2.Length() == 32 && hex(CryptographicEngine::Decrypt(k2, e2, iv)) == hex(txt(L"a text of some length")), "AES_CBC_PKCS7 there and back"); });
    part("controllers", [] { using namespace winrt::Windows::Gaming::Input; auto g = Gamepad::Gamepads(); printf("     %u game controllers\n", g.Size()); for (auto const &p : g) { auto r = p.GetCurrentReading(); printf("     buttons %08lX, left stick %d %%, %d %%\n", (unsigned long)(uint32_t)r.Buttons, (int)(r.LeftThumbstickX * 100), (int)(r.LeftThumbstickY * 100)); } ck(RacingWheel::RacingWheels().Size() == 0, "no wheels"); });
    part("sensors", [] { using namespace winrt::Windows::Devices::Sensors; ck(!Accelerometer::GetDefault() && !Gyrometer::GetDefault() && !LightSensor::GetDefault() && !SimpleOrientationSensor::GetDefault(), "no sensors"); });
    part("DisplayRequest", [] { BOOL before = FALSE, in = TRUE, after = FALSE; SystemParametersInfoA(SPI_GETSCREENSAVEACTIVE, 0, &before, 0); { winrt::Windows::System::Display::DisplayRequest r; r.RequestActive(); SystemParametersInfoA(SPI_GETSCREENSAVEACTIVE, 0, &in, 0); r.RequestRelease(); ck(fails([&] { r.RequestRelease(); }), "RequestRelease once too often"); } SystemParametersInfoA(SPI_GETSCREENSAVEACTIVE, 0, &after, 0); ck((!before || !in) && before == after, "the screen saver waits, and is back afterwards"); });
    part("clipboard", [] { DataPackage p; p.SetText(L"\x015Euras\x0131 pano"); Clipboard::SetContent(p); auto v = Clipboard::GetContent(); ck(v.Contains(StandardDataFormats::Text()) && !v.Contains(StandardDataFormats::Bitmap()), "Contains"); auto t = v.GetTextAsync().GetResults(); ck(t.size() == 11 && t.c_str()[9] == L'n', "a text by way of the clipboard"); Clipboard::Clear(); ck(!Clipboard::GetContent().Contains(StandardDataFormats::Text()), "Clear"); DataPackage q; q.SetUri(Uri(L"http://a.b/")); ck(fails([&] { Clipboard::SetContent(q); }) && q.GetView().GetUriAsync().GetResults().Host() == L"a.b", "an address stays in the package"); });
    part("background", [] { using namespace winrt::Windows::ApplicationModel::Background; ck(BackgroundTaskRegistration::AllTasks().Size() == 0, "AllTasks"); auto s = BackgroundExecutionManager::RequestAccessAsync().GetResults(); ck(s != BackgroundAccessStatus::Unspecified && s != BackgroundAccessStatus::AlwaysAllowed && s != BackgroundAccessStatus::AllowedSubjectToSystemPolicy, "RequestAccessAsync: denied"); });
    part("notifications", [] { using namespace winrt::Windows::UI::Notifications; auto n = ToastNotificationManager::CreateToastNotifier(); ck(n.Setting() == NotificationSetting::DisabledForUser, "ToastNotifier.Setting"); auto u = TileUpdateManager::CreateTileUpdaterForApplication(); u.Clear(); u.EnableNotificationQueue(true); ck(u.Setting() == NotificationSetting::DisabledForUser && u.GetScheduledTileNotifications().Size() == 0, "TileUpdater"); });
    part("Store", [] { using namespace winrt::Windows::ApplicationModel::Store; auto l = CurrentApp::LicenseInformation(); ck(!l.IsActive() && !l.IsTrial() && l.ProductLicenses().Size() == 0, "LicenseInformation: nothing is licensed"); ck(CurrentApp::RequestProductPurchaseAsync(L"x").Status() == AsyncStatus::Error && CurrentApp::GetAppReceiptAsync().Status() == AsyncStatus::Error, "nothing can be bought"); ck(fails([] { CurrentApp::AppId(); }), "AppId"); });
    part("answers", [] { ck(winrt::Windows::System::UserProfile::AdvertisingManager::AdvertisingId().empty(), "AdvertisingId is empty"); ck(!winrt::Windows::ApplicationModel::DesignMode::DesignModeEnabled(), "DesignModeEnabled"); ck(winrt::Windows::Devices::Enumeration::DeviceAccessInformation::CreateFromDeviceClass(winrt::Windows::Devices::Enumeration::DeviceClass::VideoCapture).CurrentStatus() == winrt::Windows::Devices::Enumeration::DeviceAccessStatus::DeniedBySystem, "DeviceAccessInformation"); ck(winrt::Windows::UI::ViewManagement::UIViewSettings::GetForCurrentView().UserInteractionMode() == winrt::Windows::UI::ViewManagement::UserInteractionMode::Mouse, "UserInteractionMode"); });
    printf("%d right, %d wrong\n", good, bad);
    return bad;
}
