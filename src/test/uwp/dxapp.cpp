// dxapp.cpp - a small packaged program (UWP) that draws with Direct3D 11
// by the Retro Driver Consortium (initial development: ages2001)
//
// A cube with a texture (mip levels, depth buffer, one light) over a coloured
// background, and see-through pictures before it.  Feature level 9_3, a swap
// chain for the CoreWindow, as Microsoft's templates for games do it.  The
// title says how many pictures a second.  Arrow keys turn the cube, Esc ends.
// libs: -ld3d11 -ldxgi
#include <windows.h>
#include <unknwn.h>
#include <d3d11_1.h>
#include <dxgi1_2.h>
#include <cmath>
#include <vector>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.ApplicationModel.Core.h>
#include <winrt/Windows.ApplicationModel.Activation.h>
#include <winrt/Windows.UI.Core.h>
#include <winrt/Windows.UI.ViewManagement.h>
#include <winrt/Windows.System.h>
#include "dxapp_sh.h"
using namespace winrt;
using namespace winrt::Windows::ApplicationModel::Core;
using namespace winrt::Windows::ApplicationModel::Activation;
using namespace winrt::Windows::UI::Core;
using namespace winrt::Windows::UI::ViewManagement;

struct V3 { float p[3], n[3], uv[2]; }; struct V2 { float p[2], uv[2]; unsigned char c[4]; }; struct CB { float wvp[4][4], world[4][4], light[4]; };
typedef float M4[4][4];
static void mul(M4 &o, const M4 &a, const M4 &b) { M4 t; for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) { t[i][j] = 0; for (int k = 0; k < 4; k++) t[i][j] += a[i][k] * b[k][j]; } memcpy(o, t, sizeof t); }

struct App : implements<App, IFrameworkViewSource, IFrameworkView>
{
    com_ptr<ID3D11Device> m_d; com_ptr<ID3D11DeviceContext> m_c; com_ptr<IDXGISwapChain1> m_s; com_ptr<ID3D11RenderTargetView> m_rt; com_ptr<ID3D11DepthStencilView> m_ds; com_ptr<ID3D11VertexShader> m_vc, m_vq; com_ptr<ID3D11PixelShader> m_pc, m_pq, m_pf;
    com_ptr<ID3D11InputLayout> m_lc, m_lq; com_ptr<ID3D11Buffer> m_vb, m_ib, m_qb, m_cb; com_ptr<ID3D11ShaderResourceView> m_tex, m_dot; com_ptr<ID3D11SamplerState> m_smp; com_ptr<ID3D11BlendState> m_blend; com_ptr<ID3D11DepthStencilState> m_noz;
    CoreWindow m_w{ nullptr }; UINT m_x = 0, m_y = 0; bool m_new = true, m_vis = true, m_end = false; float m_ax = 0.5f, m_ay = 0.6f, m_va = 0.7f;

    IFrameworkView CreateView() { return *this; }
    void Initialize(CoreApplicationView const &v) { v.Activated([](CoreApplicationView const &, IActivatedEventArgs const &) { CoreWindow::GetForCurrentThread().Activate(); }); }
    void Load(hstring const &) {} void Uninitialize() {}
    void SetWindow(CoreWindow const &w)
    {
        m_w = w; w.SizeChanged([this](CoreWindow const &, WindowSizeChangedEventArgs const &) { m_new = true; }); w.VisibilityChanged([this](CoreWindow const &, VisibilityChangedEventArgs const &a) { m_vis = a.Visible(); });
        w.KeyDown([this](CoreWindow const &, KeyEventArgs const &a) { using K = Windows::System::VirtualKey; switch (a.VirtualKey()) { case K::Left: m_va -= 0.3f; break; case K::Right: m_va += 0.3f; break; case K::Up: m_ax -= 0.1f; break; case K::Down: m_ax += 0.1f; break; case K::Escape: m_end = true; break; default: break; } });
        make();
    }
    void make()
    {
        D3D_FEATURE_LEVEL l[] = { D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0, D3D_FEATURE_LEVEL_9_3, D3D_FEATURE_LEVEL_9_1 }, got;
        check_hresult(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, l, 6, D3D11_SDK_VERSION, m_d.put(), &got, m_c.put()));
        check_hresult(m_d->CreateVertexShader(cube_vs, sizeof cube_vs, nullptr, m_vc.put())); check_hresult(m_d->CreateVertexShader(quad_vs, sizeof quad_vs, nullptr, m_vq.put()));
        check_hresult(m_d->CreatePixelShader(cube_ps, sizeof cube_ps, nullptr, m_pc.put())); check_hresult(m_d->CreatePixelShader(quad_ps, sizeof quad_ps, nullptr, m_pq.put())); check_hresult(m_d->CreatePixelShader(fill_ps, sizeof fill_ps, nullptr, m_pf.put()));
        D3D11_INPUT_ELEMENT_DESC e3[] = { { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 }, { "NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 }, { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0 } };
        D3D11_INPUT_ELEMENT_DESC e2[] = { { "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 }, { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 8, D3D11_INPUT_PER_VERTEX_DATA, 0 }, { "COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 } };
        check_hresult(m_d->CreateInputLayout(e3, 3, cube_vs, sizeof cube_vs, m_lc.put())); check_hresult(m_d->CreateInputLayout(e2, 3, quad_vs, sizeof quad_vs, m_lq.put()));
        std::vector<V3> v; std::vector<unsigned short> ix;
        for (int f = 0; f < 6; f++) { int a = f / 2, s = f & 1 ? -1 : 1, b = (a + 1) % 3, c = (a + 2) % 3; for (int k = 0; k < 4; k++) { V3 q = {}; q.p[a] = (float)s; q.p[b] = k & 1 ? 1.f : -1.f; q.p[c] = k & 2 ? 1.f : -1.f; q.n[a] = (float)s; q.uv[0] = k & 1 ? 1.f : 0.f; q.uv[1] = k & 2 ? 1.f : 0.f; v.push_back(q); } int o = f * 4; if (s > 0) for (int i : { 0, 2, 1, 1, 2, 3 }) ix.push_back((unsigned short)(o + i)); else for (int i : { 0, 1, 2, 1, 3, 2 }) ix.push_back((unsigned short)(o + i)); }
        D3D11_BUFFER_DESC b = { (UINT)(v.size() * sizeof(V3)), D3D11_USAGE_DEFAULT, D3D11_BIND_VERTEX_BUFFER, 0, 0, 0 }; D3D11_SUBRESOURCE_DATA in = { v.data(), 0, 0 }; check_hresult(m_d->CreateBuffer(&b, &in, m_vb.put()));
        b.ByteWidth = (UINT)(ix.size() * 2); b.BindFlags = D3D11_BIND_INDEX_BUFFER; in.pSysMem = ix.data(); check_hresult(m_d->CreateBuffer(&b, &in, m_ib.put()));
        b.ByteWidth = sizeof(CB); b.BindFlags = D3D11_BIND_CONSTANT_BUFFER; check_hresult(m_d->CreateBuffer(&b, nullptr, m_cb.put()));
        b.ByteWidth = 64 * sizeof(V2); b.BindFlags = D3D11_BIND_VERTEX_BUFFER; b.Usage = D3D11_USAGE_DYNAMIC; b.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE; check_hresult(m_d->CreateBuffer(&b, nullptr, m_qb.put()));
        texture(m_tex, 64, true); texture(m_dot, 64, false);
        D3D11_SAMPLER_DESC s = {}; s.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR; s.AddressU = s.AddressV = s.AddressW = D3D11_TEXTURE_ADDRESS_WRAP; s.ComparisonFunc = D3D11_COMPARISON_NEVER; s.MaxLOD = D3D11_FLOAT32_MAX; check_hresult(m_d->CreateSamplerState(&s, m_smp.put()));
        D3D11_BLEND_DESC bl = {}; bl.RenderTarget[0] = { TRUE, D3D11_BLEND_SRC_ALPHA, D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_OP_ADD, D3D11_BLEND_ONE, D3D11_BLEND_ZERO, D3D11_BLEND_OP_ADD, D3D11_COLOR_WRITE_ENABLE_ALL }; check_hresult(m_d->CreateBlendState(&bl, m_blend.put()));
        D3D11_DEPTH_STENCIL_DESC z = {}; z.DepthFunc = D3D11_COMPARISON_LESS; check_hresult(m_d->CreateDepthStencilState(&z, m_noz.put()));
    }
    void texture(com_ptr<ID3D11ShaderResourceView> &out, int n, bool chess)
    {
        std::vector<std::vector<unsigned>> px; std::vector<D3D11_SUBRESOURCE_DATA> in;
        for (int w = n; w; w /= 2) { std::vector<unsigned> p(w * w); for (int y = 0; y < w; y++) for (int x = 0; x < w; x++) { if (chess) { int X = x * n / w, Y = y * n / w; bool edge = X < 3 || Y < 3 || X >= n - 3 || Y >= n - 3; p[y * w + x] = edge ? 0xFF20A0FF : ((X / 8) ^ (Y / 8)) & 1 ? 0xFFF0F0F0 : 0xFFC05020; } else { float dx = (x + .5f) / w * 2 - 1, dy = (y + .5f) / w * 2 - 1, r = std::sqrt(dx * dx + dy * dy), a = r > 1 ? 0 : (1 - r) * 2; if (a > 1) a = 1; p[y * w + x] = 0xFFFFFF | (unsigned)(a * 255) << 24; } } px.push_back(p); }
        int w = n; for (auto &p : px) { in.push_back({ p.data(), (UINT)(w * 4), 0 }); w /= 2; }
        D3D11_TEXTURE2D_DESC d = {}; d.Width = d.Height = (UINT)n; d.MipLevels = (UINT)px.size(); d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE; com_ptr<ID3D11Texture2D> t; check_hresult(m_d->CreateTexture2D(&d, in.data(), t.put())); check_hresult(m_d->CreateShaderResourceView(t.get(), nullptr, out.put()));
    }
    void sized()
    {
        auto r = m_w.Bounds(); m_x = (UINT)r.Width; m_y = (UINT)r.Height; m_new = false; m_rt = nullptr; m_ds = nullptr; m_c->OMSetRenderTargets(0, nullptr, nullptr); m_c->Flush();
        if (m_s) check_hresult(m_s->ResizeBuffers(2, m_x, m_y, DXGI_FORMAT_B8G8R8A8_UNORM, 0));
        else {
            DXGI_SWAP_CHAIN_DESC1 s = {}; s.Width = m_x; s.Height = m_y; s.Format = DXGI_FORMAT_B8G8R8A8_UNORM; s.SampleDesc.Count = 1; s.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; s.BufferCount = 2; s.SwapEffect = (DXGI_SWAP_EFFECT)3; s.Scaling = DXGI_SCALING_NONE;
            com_ptr<IDXGIDevice1> g = m_d.as<IDXGIDevice1>(); com_ptr<IDXGIAdapter> a; check_hresult(g->GetAdapter(a.put())); com_ptr<IDXGIFactory2> f; check_hresult(a->GetParent(__uuidof(IDXGIFactory2), f.put_void())); check_hresult(f->CreateSwapChainForCoreWindow(m_d.get(), (::IUnknown *)winrt::get_abi(m_w), &s, nullptr, m_s.put())); check_hresult(g->SetMaximumFrameLatency(1));
        }
        com_ptr<ID3D11Texture2D> b, z; check_hresult(m_s->GetBuffer(0, __uuidof(ID3D11Texture2D), b.put_void())); check_hresult(m_d->CreateRenderTargetView(b.get(), nullptr, m_rt.put()));
        D3D11_TEXTURE2D_DESC d = {}; d.Width = m_x; d.Height = m_y; d.MipLevels = d.ArraySize = 1; d.Format = DXGI_FORMAT_D24_UNORM_S8_UINT; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_DEPTH_STENCIL; check_hresult(m_d->CreateTexture2D(&d, nullptr, z.put())); check_hresult(m_d->CreateDepthStencilView(z.get(), nullptr, m_ds.put()));
    }
    void quad(V2 *&q, float x0, float y0, float x1, float y1, unsigned top, unsigned bottom) { float p[6][2] = { { x0, y0 }, { x1, y0 }, { x0, y1 }, { x1, y0 }, { x1, y1 }, { x0, y1 } }; for (int i = 0; i < 6; i++, q++) { q->p[0] = p[i][0]; q->p[1] = p[i][1]; q->uv[0] = p[i][0] == x0 ? 0.f : 1.f; q->uv[1] = p[i][1] == y0 ? 0.f : 1.f; unsigned c = p[i][1] == y0 ? top : bottom; memcpy(q->c, &c, 4); } }
    void frame(float t, float dt)
    {
        ID3D11RenderTargetView *rt = m_rt.get(); D3D11_VIEWPORT vp = { 0, 0, (float)m_x, (float)m_y, 0, 1 }; const float black[4] = { 0, 0, 0, 1 }; D3D11_MAPPED_SUBRESOURCE m; m_ay += m_va * dt;
        m_c->OMSetRenderTargets(1, &rt, m_ds.get()); m_c->RSSetViewports(1, &vp); m_c->ClearRenderTargetView(rt, black); m_c->ClearDepthStencilView(m_ds.get(), D3D11_CLEAR_DEPTH, 1, 0);
        check_hresult(m_c->Map(m_qb.get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &m)); V2 *q = (V2 *)m.pData; quad(q, -1, 1, 1, -1, 0xFF803010, 0xFFF0C080);
        for (int i = 0; i < 3; i++) { float a = t * 0.8f + i * 2.1f, x = 0.6f * std::cos(a), y = 0.5f * std::sin(a * 1.3f), s = 0.22f; quad(q, x - s, y + s * m_x / m_y, x + s, y - s * m_x / m_y, i == 0 ? 0xC04040FF : i == 1 ? 0xC040FF40 : 0xC0FF8040, i == 0 ? 0xC04040FF : i == 1 ? 0xC040FF40 : 0xC0FF8040); } m_c->Unmap(m_qb.get(), 0);
        UINT st = sizeof(V2), of = 0; ID3D11Buffer *vb = m_qb.get(), *cb = m_cb.get(); ID3D11ShaderResourceView *sr = m_dot.get(); ID3D11SamplerState *ss = m_smp.get();
        m_c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); m_c->PSSetSamplers(0, 1, &ss); m_c->VSSetConstantBuffers(0, 1, &cb); m_c->PSSetConstantBuffers(0, 1, &cb);
        m_c->OMSetDepthStencilState(m_noz.get(), 0); m_c->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFF); m_c->IASetInputLayout(m_lq.get()); m_c->IASetVertexBuffers(0, 1, &vb, &st, &of); m_c->VSSetShader(m_vq.get(), nullptr, 0); m_c->PSSetShader(m_pf.get(), nullptr, 0); m_c->Draw(6, 0);
        CB k = {}; M4 rx = { { 1, 0, 0, 0 }, { 0, std::cos(m_ax), std::sin(m_ax), 0 }, { 0, -std::sin(m_ax), std::cos(m_ax), 0 }, { 0, 0, 0, 1 } }, ry = { { std::cos(m_ay), 0, -std::sin(m_ay), 0 }, { 0, 1, 0, 0 }, { std::sin(m_ay), 0, std::cos(m_ay), 0 }, { 0, 0, 0, 1 } }, w, vpj; float f = 2.4f, n = 0.1f, fa = 20.f;
        mul(w, ry, rx); w[3][2] = 5; M4 pj = { { f * m_y / m_x, 0, 0, 0 }, { 0, f, 0, 0 }, { 0, 0, fa / (fa - n), 1 }, { 0, 0, -n * fa / (fa - n), 0 } }; mul(vpj, w, pj); for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) { k.wvp[i][j] = vpj[j][i]; k.world[i][j] = w[j][i]; } k.light[0] = 0.4f; k.light[1] = 0.6f; k.light[2] = -0.69f;
        m_c->UpdateSubresource(m_cb.get(), 0, nullptr, &k, 0, 0); m_c->OMSetDepthStencilState(nullptr, 0); st = sizeof(V3); vb = m_vb.get(); sr = m_tex.get(); m_c->PSSetShaderResources(0, 1, &sr); m_c->IASetInputLayout(m_lc.get()); m_c->IASetVertexBuffers(0, 1, &vb, &st, &of); m_c->IASetIndexBuffer(m_ib.get(), DXGI_FORMAT_R16_UINT, 0); m_c->VSSetShader(m_vc.get(), nullptr, 0); m_c->PSSetShader(m_pc.get(), nullptr, 0); m_c->DrawIndexed(36, 0, 0);
        st = sizeof(V2); vb = m_qb.get(); sr = m_dot.get(); m_c->OMSetDepthStencilState(m_noz.get(), 0); m_c->OMSetBlendState(m_blend.get(), nullptr, 0xFFFFFFFF); m_c->PSSetShaderResources(0, 1, &sr); m_c->IASetInputLayout(m_lq.get()); m_c->IASetVertexBuffers(0, 1, &vb, &st, &of); m_c->VSSetShader(m_vq.get(), nullptr, 0); m_c->PSSetShader(m_pq.get(), nullptr, 0); m_c->Draw(18, 6);
        check_hresult(m_s->Present(1, 0));
    }
    void Run()
    {
        auto d = m_w.Dispatcher(); LARGE_INTEGER fq, a, b, s; QueryPerformanceFrequency(&fq); QueryPerformanceCounter(&a); s = a; int n = 0; DWORD t0 = GetTickCount();
        while (!m_end) {
            if (!m_vis) { d.ProcessEvents(CoreProcessEventsOption::ProcessOneAndAllPending); continue; }
            d.ProcessEvents(CoreProcessEventsOption::ProcessAllIfPresent); if (m_new) sized();
            QueryPerformanceCounter(&b); float dt = (float)((double)(b.QuadPart - a.QuadPart) / fq.QuadPart); a = b; frame((float)((double)(b.QuadPart - s.QuadPart) / fq.QuadPart), dt); n++;
            if (GetTickCount() - t0 >= 3000) { wchar_t w[80]; int v = (int)(n * 10000 / (GetTickCount() - t0)); wsprintfW(w, L"%d.%d pictures/s, %d x %d", v / 10, v % 10, m_x, m_y); ApplicationView::GetForCurrentView().Title(w); n = 0; t0 = GetTickCount(); }
        }
    }
};
int __stdcall wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) { init_apartment(); try { CoreApplication::Run(make<App>()); } catch (hresult_error const &e) { wchar_t b[300]; wsprintfW(b, L"%08lX %s", (unsigned long)(int32_t)e.code(), e.message().c_str()); MessageBoxW(nullptr, b, L"DXAPP", MB_ICONERROR); } return 0; }
