// soundapp.cpp - a packaged program (UWP) with sound, the way games for the Store make it
// by the Retro Driver Consortium (initial development: ages2001)
// with: $SND/a.wav $SND/b.mp3 $SND/c.m4a
// libs: $SND/libxa29.a $SND/libmfx.a -lmfplat -lmfreadwrite -lmfuuid
//
// Reads three files of its package with Media Foundation's source reader, one of
// them through a StorageFile's stream, and plays them with XAudio2 2.9: the WAVE
// file, the MP3 file an octave lower, the AAC file only on the left.
// (SND: a folder with the files - 440 Hz on the left, 660 Hz on the right, three
// seconds - and the import library of XAUDIO2_9.DLL, see tools/mksnd.sh)
#include <windows.h>
#include <unknwn.h>
#include <inspectable.h>
#include <string>
#include <vector>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <xaudio2.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.ApplicationModel.h>
#include <winrt/Windows.ApplicationModel.Core.h>
#include <winrt/Windows.ApplicationModel.Activation.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.UI.Core.h>
using namespace winrt; using namespace winrt::Windows::ApplicationModel::Core; using namespace winrt::Windows::UI::Core;
struct IWindowInterop : ::IUnknown { virtual HRESULT __stdcall get_WindowHandle(HWND *h) = 0; virtual HRESULT __stdcall put_MessageHandled(unsigned char v) = 0; };
__CRT_UUID_DECL(IWindowInterop, 0x45D64A29, 0xA63E, 0x4CB6, 0xB4, 0x98, 0x57, 0x81, 0xD2, 0x98, 0xCB, 0x4F)
extern "C" HRESULT __stdcall MFCreateMFByteStreamOnStreamEx(::IUnknown *, IMFByteStream **);
static std::vector<std::wstring> g_l; static HWND g_h;
static void say(wchar_t const *f, ...) { wchar_t b[300]; va_list v; va_start(v, f); wvsprintfW(b, f, v); va_end(v); g_l.push_back(b); }
struct Sound { WAVEFORMATEX f{}; std::vector<BYTE> d; };
static Sound load(IMFSourceReader *r)
{
    Sound s; com_ptr<IMFMediaType> t, o; check_hresult(MFCreateMediaType(t.put())); t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio); t->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
    check_hresult(r->SetStreamSelection((DWORD)MF_SOURCE_READER_ALL_STREAMS, FALSE)); check_hresult(r->SetStreamSelection((DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, TRUE)); check_hresult(r->SetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, nullptr, t.get())); check_hresult(r->GetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, o.put()));
    WAVEFORMATEX *w; UINT32 n; check_hresult(MFCreateWaveFormatExFromMFMediaType(o.get(), &w, &n)); s.f = *w; s.f.cbSize = 0; CoTaskMemFree(w);
    for (;;) { DWORD fl; com_ptr<IMFSample> q; check_hresult(r->ReadSample((DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, nullptr, &fl, nullptr, q.put())); if (fl & MF_SOURCE_READERF_ENDOFSTREAM) break; com_ptr<IMFMediaBuffer> b; check_hresult(q->ConvertToContiguousBuffer(b.put())); BYTE *p; DWORD k; check_hresult(b->Lock(&p, nullptr, &k)); s.d.insert(s.d.end(), p, p + k); b->Unlock(); }
    return s;
}
struct App : implements<App, IFrameworkViewSource, IFrameworkView>
{
    com_ptr<IXAudio2> m_x; IXAudio2MasteringVoice *m_m = nullptr; Sound m_s[3]; IXAudio2SourceVoice *m_v = nullptr; int m_i = -1; bool m_dirty = true;
    IFrameworkView CreateView() { return *this; }
    void Initialize(CoreApplicationView const &v) { v.Activated([](CoreApplicationView const &, winrt::Windows::ApplicationModel::Activation::IActivatedEventArgs const &) { CoreWindow::GetForCurrentThread().Activate(); }); }
    void Load(hstring const &) {}
    void Uninitialize() {}
    void SetWindow(CoreWindow const &w) { check_hresult(w.as<IWindowInterop>()->get_WindowHandle(&g_h)); w.SizeChanged([this](auto const &, auto const &) { m_dirty = true; }); }
    void start()
    {
        try {
            check_hresult(MFStartup(MF_VERSION)); std::wstring d = winrt::Windows::ApplicationModel::Package::Current().InstalledLocation().Path().c_str(); com_ptr<IMFSourceReader> r;
            check_hresult(MFCreateSourceReaderFromURL((d + L"\\a.wav").c_str(), nullptr, r.put())); m_s[0] = load(r.get()); say(L"a.wav: %u channels, %u Hz, %u bytes", m_s[0].f.nChannels, m_s[0].f.nSamplesPerSec, (unsigned)m_s[0].d.size());
            r = nullptr; check_hresult(MFCreateSourceReaderFromURL((d + L"\\b.mp3").c_str(), nullptr, r.put())); m_s[1] = load(r.get()); say(L"b.mp3: %u channels, %u Hz, %u bytes", m_s[1].f.nChannels, m_s[1].f.nSamplesPerSec, (unsigned)m_s[1].d.size());
            auto op = winrt::Windows::ApplicationModel::Package::Current().InstalledLocation().GetFileAsync(L"c.m4a"); while (op.Status() == winrt::Windows::Foundation::AsyncStatus::Started) Sleep(5); auto os = op.GetResults().OpenReadAsync(); while (os.Status() == winrt::Windows::Foundation::AsyncStatus::Started) Sleep(5); auto st = os.GetResults(); com_ptr<IMFByteStream> bs;
            check_hresult(MFCreateMFByteStreamOnStreamEx((::IUnknown *)get_abi(st), bs.put())); r = nullptr; check_hresult(MFCreateSourceReaderFromByteStream(bs.get(), nullptr, r.put())); m_s[2] = load(r.get()); say(L"c.m4a, by StorageFile.OpenReadAsync: %u channels, %u Hz, %u bytes", m_s[2].f.nChannels, m_s[2].f.nSamplesPerSec, (unsigned)m_s[2].d.size());
        } catch (hresult_error const &e) { say(L"Media Foundation: error %08lX", (unsigned long)(int32_t)e.code()); }
        HRESULT hr = XAudio2Create(m_x.put(), 0, XAUDIO2_DEFAULT_PROCESSOR); say(L"XAudio2Create (XAUDIO2_9.DLL): %08lX", (unsigned long)hr); if (FAILED(hr)) { m_x = nullptr; return; }
        hr = m_x->CreateMasteringVoice(&m_m); say(L"CreateMasteringVoice: %08lX", (unsigned long)hr); if (FAILED(hr)) m_m = nullptr;
    }
    void step()                                              // the next one when the last is over
    {
        if (!m_m) return; XAUDIO2_VOICE_STATE s{}; if (m_v) { m_v->GetState(&s); if (s.BuffersQueued) return; m_v->DestroyVoice(); m_v = nullptr; }
        if (++m_i > 2) { if (m_i == 3) { say(L"All three are over."); m_dirty = true; } return; } Sound &q = m_s[m_i]; if (q.d.empty()) return;
        HRESULT hr = m_x->CreateSourceVoice(&m_v, &q.f); if (FAILED(hr)) { say(L"CreateSourceVoice: %08lX", (unsigned long)hr); m_v = nullptr; m_dirty = true; return; }
        if (m_i == 1) m_v->SetFrequencyRatio(0.5f); if (m_i == 2) { float m[4] = { 1, 0, 0, 0 }; m_v->SetOutputMatrix(nullptr, 2, 2, m); }
        XAUDIO2_BUFFER b{}; b.AudioBytes = (UINT32)q.d.size(); b.pAudioData = q.d.data(); b.Flags = XAUDIO2_END_OF_STREAM; m_v->SubmitSourceBuffer(&b); m_v->Start(0); say(m_i == 0 ? L"playing a.wav" : m_i == 1 ? L"playing b.mp3, an octave lower" : L"playing c.m4a, only its left side"); m_dirty = true;
    }
    void draw()
    {
        RECT r; GetClientRect(g_h, &r); HDC w = GetDC(g_h); HBRUSH b = CreateSolidBrush(RGB(70, 30, 90)); FillRect(w, &r, b); DeleteObject(b); HFONT sm = CreateFontW(-14, 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, L"Arial"); HGDIOBJ f = SelectObject(w, sm); SetBkMode(w, TRANSPARENT); SetTextColor(w, RGB(255, 255, 255)); int y = 10;
        for (auto const &l : g_l) { TextOutW(w, 12, y, l.c_str(), (int)l.size()); y += 20; } SelectObject(w, f); DeleteObject(sm); ReleaseDC(g_h, w);
    }
    void Run()
    {
        auto d = CoreWindow::GetForCurrentThread().Dispatcher(); d.ProcessEvents(CoreProcessEventsOption::ProcessAllIfPresent); start();
        for (;;) { d.ProcessEvents(CoreProcessEventsOption::ProcessAllIfPresent); step(); if (m_dirty) { m_dirty = false; draw(); } Sleep(20); }
    }
};
int __stdcall wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) { init_apartment(); CoreApplication::Run(make<App>()); return 0; }
