// webchecks.h - Windows.Web.Http against tools/webtest.py's little server
// by the Retro Driver Consortium (initial development: ages2001) (RetroExtender test; used by httpapp.cpp and webtest.cpp)
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.Web.Http.h>
#include <winrt/Windows.Web.Http.Headers.h>
#include <winrt/Windows.Web.Http.Filters.h>
#include <string>
#include <thread>
#include <functional>
namespace web {
using namespace winrt; using namespace winrt::Windows::Foundation; using namespace winrt::Windows::Web::Http; using namespace winrt::Windows::Web::Http::Headers; using namespace winrt::Windows::Web::Http::Filters; using namespace winrt::Windows::Storage::Streams;
using Say = std::function<void(bool, std::wstring const &)>;
template <typename F> static void part(Say const &say, wchar_t const *what, F f) { try { f(); } catch (hresult_error const &e) { wchar_t b[32]; wsprintfW(b, L" (%08lX)", (unsigned long)(int32_t)e.code()); say(false, std::wstring(what) + b); } }
template <typename T> static auto wait(T const &op) { int n = 0; while (op.Status() == AsyncStatus::Started && n++ < 3000) Sleep(20); return op.GetResults(); }        // (asked, not told: the window's thread may do this)
static bool has(hstring const &s, wchar_t const *x) { return std::wstring(s.c_str()).find(x) != std::wstring::npos; }
struct Mine : winrt::implements<Mine, IHttpFilter, IClosable>          // a program's own filter in front of the system's
{
    HttpBaseProtocolFilter in; int n = 0;
    IAsyncOperationWithProgress<HttpResponseMessage, HttpProgress> SendRequestAsync(HttpRequestMessage const &r) { n++; r.Headers().Append(L"X-Filter", L"passed"); return in.SendRequestAsync(r); }
    void Close() {}
};
static void run(std::wstring const &base, Say const &say)
{
    auto at = [&](wchar_t const *p) { return Uri(base + p); };
    HttpBaseProtocolFilter flt; flt.UseProxy(false); HttpClient c(flt);
    part(say, L"GetStringAsync", [&] { say(wait(c.GetStringAsync(at(L"/hello"))) == L"Merhaba D\x00FCnya, \x015F\x0131k g\x00FCn!", L"GetStringAsync, UTF-8"); });
    part(say, L"another character set", [&] { hstring s = wait(c.GetStringAsync(at(L"/iso"))); std::wstring m = L"GetStringAsync, ISO-8859-9"; bool ok = s == L"\x011Eg\x0130\x0131\x015E\x015F"; if (!ok) for (wchar_t x : s) { wchar_t b[8]; wsprintfW(b, L" %04X", x); m += b; } say(ok, m); });
    part(say, L"GetAsync", [&] {
        auto r = wait(c.GetAsync(at(L"/hello"))); say(r.StatusCode() == HttpStatusCode::Ok && r.IsSuccessStatusCode() && r.ReasonPhrase() == L"OK" && r.Version() == HttpVersion::Http11, L"GetAsync: status, reason, version");
        say(r.Content().Headers().ContentType().MediaType() == L"text/plain" && r.Content().Headers().ContentType().CharSet() == L"utf-8", L"Content-Type in its pieces");
        say(r.Content().Headers().ContentLength().Value() == 27, L"Content-Length"); say(r.Headers().Lookup(L"x-test") == L"one, two", L"two headers of one name; its letters do not matter"); say(r.Headers().Date() && r.Headers().Date().Value() > clock::now() - std::chrono::hours(48) && r.Headers().Date().Value() < clock::now() + std::chrono::hours(48), L"Date");
        auto b = wait(r.Content().ReadAsBufferAsync()); say(b.Length() == 27, L"ReadAsBufferAsync");
    });
    part(say, L"404", [&] { auto r = wait(c.GetAsync(at(L"/nothing"))); bool thrown = false; try { r.EnsureSuccessStatusCode(); } catch (hresult_error const &e) { thrown = e.code() == hresult(0x80190194); } say(!r.IsSuccessStatusCode() && thrown, L"404: EnsureSuccessStatusCode throws HTTP_E_STATUS_NOT_FOUND"); });
    part(say, L"404 for a text", [&] { bool thrown = false; try { wait(c.GetStringAsync(at(L"/nothing"))); } catch (hresult_error const &e) { thrown = e.code() == hresult(0x80190194); } say(thrown, L"404: GetStringAsync fails with it"); });
    part(say, L"PostAsync", [&] {
        c.DefaultRequestHeaders().UserAgent().ParseAdd(L"RexTest/1.0 (test; one)"); c.DefaultRequestHeaders().Accept().TryParseAdd(L"application/json"); c.DefaultRequestHeaders().Accept().Append(HttpMediaTypeWithQualityHeaderValue(L"text/xml", 0.5)); c.DefaultRequestHeaders().Authorization(HttpCredentialsHeaderValue(L"Bearer", L"abc123"));
        auto r = wait(c.PostAsync(at(L"/echo"), HttpStringContent(L"{\"ad\":\"\x015F\"}", UnicodeEncoding::Utf8, L"application/json"))); hstring s = wait(r.Content().ReadAsStringAsync());
        say(has(s, L"POST /echo"), L"PostAsync: the method"); say(has(s, L"content-type: application/json; charset=utf-8") || has(s, L"content-type: application/json; charset=UTF-8"), L"PostAsync: the content's type"); say(has(s, L"body: {\"ad\":\"\x015F\"}"), L"PostAsync: the body");
        say(has(s, L"user-agent: RexTest/1.0 (test; one)\n"), L"UserAgent.ParseAdd"); say(has(s, L"accept: application/json, text/xml; q=0.5"), L"Accept: two values"); say(has(s, L"authorization: Bearer abc123"), L"Authorization");
        say(c.DefaultRequestHeaders().UserAgent().Size() == 2 && c.DefaultRequestHeaders().UserAgent().ToString() == L"RexTest/1.0 (test; one)", L"UserAgent as a list");
    });
    part(say, L"HttpFormUrlEncodedContent", [&] { auto m = single_threaded_map<hstring, hstring>(); m.Insert(L"a b", L"1&2"); m.Insert(L"t", L"\x011F"); auto r = wait(c.PutAsync(at(L"/echo"), HttpFormUrlEncodedContent(m))); hstring s = wait(r.Content().ReadAsStringAsync()); say(has(s, L"PUT /echo") && has(s, L"a+b=1%262") && has(s, L"t=%C4%9F") && has(s, L"content-type: application/x-www-form-urlencoded"), L"PutAsync with HttpFormUrlEncodedContent"); });
    part(say, L"redirection", [&] { auto r = wait(c.GetAsync(at(L"/redir"))); say(r.StatusCode() == HttpStatusCode::Ok && has(r.RequestMessage().RequestUri().AbsoluteUri(), L"/hello"), L"a redirection is followed"); flt.AllowAutoRedirect(false); r = wait(c.GetAsync(at(L"/redir"))); flt.AllowAutoRedirect(true); say(r.StatusCode() == HttpStatusCode::Found && has(r.Headers().Location().ToString(), L"hello"), L"and is not when the program says no"); });
    part(say, L"cookies", [&] { wait(c.GetAsync(at(L"/setcookie"))); hstring s = wait(c.GetStringAsync(at(L"/echo"))); say(has(s, L"cookie: k=v1; path2=yes\n"), L"cookies come back, only those that fit"); say(flt.CookieManager().GetCookies(at(L"/")).Size() == 2, L"HttpCookieManager.GetCookies"); });
    part(say, L"a large answer", [&] { ULONGLONG last = 0; auto op = c.GetBufferAsync(at(L"/big")); op.Progress([&](auto const &, HttpProgress const &p) { if (p.BytesReceived > last) last = p.BytesReceived; }); auto b = wait(op); bool ok = b.Length() == 300000; for (uint32_t i = 0; ok && i < 300000; i++) ok = b.data()[i] == (uint8_t)(i * 7 + (i >> 8)); say(ok, L"GetBufferAsync: 300000 bytes in pieces of unknown length"); });
    part(say, L"a stream", [&] { auto s = wait(c.GetInputStreamAsync(at(L"/big"))); Buffer b(1000); auto q = wait(s.ReadAsync(b, 1000, InputStreamOptions::None)); say(q.Length() == 1000 && q.data()[999] == (uint8_t)(999 * 7 + 3), L"GetInputStreamAsync"); });
    part(say, L"a filter of the program's", [&] { auto f = make_self<Mine>(); f->in.UseProxy(false); HttpClient d(f.as<IHttpFilter>()); hstring s = wait(d.GetStringAsync(at(L"/echo"))); say(f->n == 1 && has(s, L"x-filter: passed"), L"a filter of the program's own"); });
    part(say, L"SendRequestAsync", [&] { HttpRequestMessage m(HttpMethod(L"OPTIONS"), at(L"/echo")); m.Headers().TryAppendWithoutValidation(L"X-A", L"\x0041"); m.Headers().Insert(L"x-a", L"B"); auto r = wait(c.SendRequestAsync(m)); say(has(wait(r.Content().ReadAsStringAsync()), L"OPTIONS /echo") && m.Headers().Size() >= 1, L"SendRequestAsync with a method of its own"); });
    part(say, L"nobody there", [&] { hresult e = 0; try { wait(c.GetStringAsync(Uri(L"http://127.0.0.1:9/"))); } catch (hresult_error const &x) { e = x.code(); } wchar_t b[80]; wsprintfW(b, L"nobody answers: error %08lX", (unsigned long)(int32_t)e); say(e == hresult(0x80072EFD), b); });
}
}
