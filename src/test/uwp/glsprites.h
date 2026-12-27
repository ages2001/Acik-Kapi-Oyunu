// glsprites.h - turning sprites with OpenGL ES 2 through ANGLE, for glapp.cpp and xglapp.cpp
// by the Retro Driver Consortium (initial development: ages2001)
//
// What an engine like cocos2d-x does: a texture, one buffer of corners with
// colours, an engine's usual shader; a display at feature level 10 or 9_3.
typedef void *EGLDisplay, *EGLConfig, *EGLSurface, *EGLContext; typedef int EGLint; typedef unsigned EGLBoolean;
extern "C" {
__declspec(dllimport) EGLDisplay __stdcall eglGetDisplay(void *); __declspec(dllimport) void *__stdcall eglGetProcAddress(const char *); __declspec(dllimport) EGLBoolean __stdcall eglInitialize(EGLDisplay, EGLint *, EGLint *); __declspec(dllimport) EGLBoolean __stdcall eglChooseConfig(EGLDisplay, const EGLint *, EGLConfig *, EGLint, EGLint *);
__declspec(dllimport) EGLSurface __stdcall eglCreateWindowSurface(EGLDisplay, EGLConfig, void *, const EGLint *); __declspec(dllimport) EGLContext __stdcall eglCreateContext(EGLDisplay, EGLConfig, EGLContext, const EGLint *); __declspec(dllimport) EGLBoolean __stdcall eglMakeCurrent(EGLDisplay, EGLSurface, EGLSurface, EGLContext);
__declspec(dllimport) EGLBoolean __stdcall eglSwapBuffers(EGLDisplay, EGLSurface); __declspec(dllimport) EGLint __stdcall eglGetError(void); __declspec(dllimport) EGLBoolean __stdcall eglQuerySurface(EGLDisplay, EGLSurface, EGLint, EGLint *);
#define GLF(r, n, a) __declspec(dllimport) r __stdcall n a;
GLF(unsigned, glCreateShader, (unsigned)) GLF(void, glShaderSource, (unsigned, int, const char *const *, const int *)) GLF(void, glCompileShader, (unsigned)) GLF(void, glGetShaderiv, (unsigned, unsigned, int *)) GLF(void, glGetShaderInfoLog, (unsigned, int, int *, char *)) GLF(unsigned, glCreateProgram, (void)) GLF(void, glAttachShader, (unsigned, unsigned)) GLF(void, glBindAttribLocation, (unsigned, unsigned, const char *)) GLF(void, glLinkProgram, (unsigned)) GLF(void, glGetProgramiv, (unsigned, unsigned, int *)) GLF(void, glGetProgramInfoLog, (unsigned, int, int *, char *)) GLF(void, glUseProgram, (unsigned)) GLF(int, glGetUniformLocation, (unsigned, const char *)) GLF(void, glUniformMatrix4fv, (int, int, unsigned char, const float *)) GLF(void, glUniform1i, (int, int))
GLF(void, glGenTextures, (int, unsigned *)) GLF(void, glBindTexture, (unsigned, unsigned)) GLF(void, glTexParameteri, (unsigned, unsigned, int)) GLF(void, glTexImage2D, (unsigned, int, int, int, int, int, unsigned, unsigned, const void *)) GLF(void, glGenBuffers, (int, unsigned *)) GLF(void, glBindBuffer, (unsigned, unsigned)) GLF(void, glBufferData, (unsigned, ptrdiff_t, const void *, unsigned)) GLF(void, glEnableVertexAttribArray, (unsigned)) GLF(void, glVertexAttribPointer, (unsigned, int, unsigned, unsigned char, int, const void *)) GLF(void, glDrawElements, (unsigned, int, unsigned, const void *))
GLF(void, glViewport, (int, int, int, int)) GLF(void, glClearColor, (float, float, float, float)) GLF(void, glClear, (unsigned)) GLF(void, glEnable, (unsigned)) GLF(void, glBlendFunc, (unsigned, unsigned)) GLF(unsigned, glGetError, (void)) GLF(const unsigned char *, glGetString, (unsigned))
}
struct V { float p[3]; unsigned char c[4]; float t[2]; };
using winrt::to_hstring; using winrt::hresult_error;
static void need(bool ok, const wchar_t *what) { if (!ok) { wchar_t b[1100]; wsprintfW(b, L"%.900s (EGL %X, GL %X)", what, eglGetError(), glGetError()); throw hresult_error(E_FAIL, b); } }
struct GlSprites
{
    EGLDisplay m_d = nullptr; EGLSurface m_s = nullptr; EGLContext m_c = nullptr; EGLConfig cf = nullptr; unsigned m_p = 0, m_tex = 0, m_vb = 0, m_ib = 0; int m_mvp = -1, m_n = 40, w = 0, h = 0; float tx = -100, ty = -100;
    void display()
    {
        typedef EGLDisplay(__stdcall * PGPD)(unsigned, void *, const EGLint *); auto gpd = (PGPD)eglGetProcAddress("eglGetPlatformDisplayEXT"); need(gpd != nullptr, L"eglGetPlatformDisplayEXT");
        const EGLint first[] = { 0x3203, 0x3208, 0x3208 + 0x18 * 0, 1, 0x3038 }; (void)first;
        const EGLint d11[] = { 0x3203 /* PLATFORM_ANGLE_TYPE */, 0x3208 /* D3D11 */, 0x320B /* render to back buffer */, 1, 0x320F /* trim */, 1, 0x3038 }, d93[] = { 0x3203, 0x3208, 0x3204 /* MAX_VERSION_MAJOR */, 9, 0x3205, 3, 0x320B, 1, 0x320F, 1, 0x3038 };
        EGLint a, b; m_d = gpd(0x3202 /* EGL_PLATFORM_ANGLE_ANGLE */, nullptr, d11); if (!m_d || !eglInitialize(m_d, &a, &b)) { m_d = gpd(0x3202, nullptr, d93); need(m_d && eglInitialize(m_d, &a, &b), L"eglInitialize at feature level 9_3"); }
        const EGLint ca[] = { 0x3024, 8, 0x3023, 8, 0x3022, 8, 0x3021, 8, 0x3025, 24, 0x3026, 8, 0x3038 }; EGLint n = 0; need(eglChooseConfig(m_d, ca, &cf, 1, &n) && n, L"eglChooseConfig");
        const EGLint xa[] = { 0x3098, 2, 0x3038 }; m_c = eglCreateContext(m_d, cf, nullptr, xa); need(m_c != nullptr, L"eglCreateContext");
    }
    void surface(winrt::Windows::Foundation::IInspectable const &where)          // a CoreWindow or a SwapChainPanel
    {
        const EGLint back[] = { 0x320C /* EGL_ANGLE_SURFACE_RENDER_TO_BACK_BUFFER */, 1, 0x3038 };
        winrt::Windows::Foundation::Collections::PropertySet ps; ps.Insert(L"EGLNativeWindowTypeProperty", where); m_s = eglCreateWindowSurface(m_d, cf, winrt::get_abi(ps), back); need(m_s != nullptr, L"eglCreateWindowSurface");
    }
    void current() { need(eglMakeCurrent(m_d, m_s, m_s, m_c), L"eglMakeCurrent"); }
    void things()
    {
        const char *vs = "attribute vec4 a_position;\nattribute vec2 a_texCoord;\nattribute vec4 a_color;\n#ifdef GL_ES\nvarying lowp vec4 v_fragmentColor;\nvarying mediump vec2 v_texCoord;\n#endif\nuniform mat4 CC_MVPMatrix;\nvoid main()\n{\n    gl_Position = CC_MVPMatrix * a_position;\n    v_fragmentColor = a_color;\n    v_texCoord = a_texCoord;\n}\n";
        const char *fs = "#ifdef GL_ES\nprecision lowp float;\n#endif\nvarying vec4 v_fragmentColor;\nvarying vec2 v_texCoord;\nuniform sampler2D CC_Texture0;\nvoid main()\n{\n    gl_FragColor = v_fragmentColor * texture2D(CC_Texture0, v_texCoord);\n}\n";
        m_p = glCreateProgram(); const char *sr[] = { vs, fs }; int ok; char log[900];
        for (int i = 0; i < 2; i++) { unsigned s = glCreateShader(i ? 0x8B30 : 0x8B31); glShaderSource(s, 1, &sr[i], nullptr); glCompileShader(s); glGetShaderiv(s, 0x8B81, &ok); if (!ok) { glGetShaderInfoLog(s, 900, nullptr, log); need(false, to_hstring(log).c_str()); } glAttachShader(m_p, s); }
        glBindAttribLocation(m_p, 0, "a_position"); glBindAttribLocation(m_p, 1, "a_color"); glBindAttribLocation(m_p, 2, "a_texCoord"); glLinkProgram(m_p); glGetProgramiv(m_p, 0x8B82, &ok); if (!ok) { glGetProgramInfoLog(m_p, 900, nullptr, log); need(false, to_hstring(log).c_str()); }
        m_mvp = glGetUniformLocation(m_p, "CC_MVPMatrix"); glUseProgram(m_p); glUniform1i(glGetUniformLocation(m_p, "CC_Texture0"), 0);
        std::vector<unsigned> px(64 * 64); for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) { float dx = (x - 31.5f) / 32, dy = (y - 31.5f) / 32, r = std::sqrt(dx * dx + dy * dy); bool in = r < 0.95f, eye = (std::fabs(std::fabs(dx) - 0.33f) < 0.1f && std::fabs(dy + 0.25f) < 0.14f), mouth = r > 0.55f && r < 0.68f && dy > 0.15f; px[y * 64 + x] = !in ? 0 : eye || mouth || r > 0.86f ? 0xFF202020 : 0xFFFFFFFF; }
        glGenTextures(1, &m_tex); glBindTexture(0xDE1, m_tex); glTexParameteri(0xDE1, 0x2801, 0x2601); glTexParameteri(0xDE1, 0x2800, 0x2601); glTexParameteri(0xDE1, 0x2802, 0x812F); glTexParameteri(0xDE1, 0x2803, 0x812F); glTexImage2D(0xDE1, 0, 0x1908, 64, 64, 0, 0x1908, 0x1401, px.data());
        glGenBuffers(1, &m_vb); glGenBuffers(1, &m_ib); std::vector<unsigned short> ix; for (int i = 0; i < 641; i++) for (int k : { 0, 1, 2, 3, 2, 1 }) ix.push_back((unsigned short)(i * 4 + k)); glBindBuffer(0x8893, m_ib); glBufferData(0x8893, ix.size() * 2, ix.data(), 0x88E4); glEnable(0xBE2); glBlendFunc(0x302, 0x303); need(glGetError() == 0, L"making things");
    }
    void frame(float t)
    {
        eglQuerySurface(m_d, m_s, 0x3057, &w); eglQuerySurface(m_d, m_s, 0x3056, &h); glViewport(0, 0, w, h); glClearColor(0.30f, 0.62f, 0.90f, 1); glClear(0x4000); float m[16] = { 2.f / w, 0, 0, 0, 0, 2.f / h, 0, 0, 0, 0, -1, 0, -1, -1, 0, 1 }; glUniformMatrix4fv(m_mvp, 1, 0, m);
        std::vector<V> v; auto quad = [&](float x, float y, float s, float a, unsigned c, float u) { for (int k = 0; k < 4; k++) { float px = k & 1 ? s : -s, py = k & 2 ? s : -s; V q; q.p[0] = x + px * std::cos(a) - py * std::sin(a); q.p[1] = y + px * std::sin(a) + py * std::cos(a); q.p[2] = 0; memcpy(q.c, &c, 4); q.t[0] = k & 1 ? 1.f : u; q.t[1] = k & 2 ? 0.f : 1.f; v.push_back(q); } };
        for (int i = 0; i < m_n; i++) { float r = 20 + (i * 37 % 23), x = std::fmod(i * 97.f + t * (30 + i % 7 * 12), w + 2 * r) - r, y = r + std::fabs(std::sin(t * 1.5f + i)) * (h - 2 * r) * (0.3f + 0.7f * ((i * 61 % 100) / 100.f)); static const unsigned col[] = { 0xFF4060FF, 0xFF40D0FF, 0xFF50E060, 0xFFFF9040, 0xC0FF60E0, 0x90FFFFFF }; quad(x, y, r, -t * (1 + i % 3), col[i % 6], 0); }
        int n = m_n; if (tx > -100) { quad(tx, h - ty, 48, t * 3, 0xFFFFFFFF, 0); n++; }          // where the pointer is pressed
        glBindBuffer(0x8892, m_vb); glBufferData(0x8892, v.size() * sizeof(V), v.data(), 0x88E8); glBindBuffer(0x8893, m_ib); for (int i = 0; i < 3; i++) glEnableVertexAttribArray(i); glVertexAttribPointer(0, 3, 0x1406, 0, sizeof(V), (void *)0); glVertexAttribPointer(1, 4, 0x1401, 1, sizeof(V), (void *)12); glVertexAttribPointer(2, 2, 0x1406, 0, sizeof(V), (void *)16); glDrawElements(4, n * 6, 0x1403, nullptr); eglSwapBuffers(m_d, m_s);
    }
};
