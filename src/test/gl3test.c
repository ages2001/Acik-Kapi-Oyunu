/*
 * gl3test.c - OpenGL 3.2 core profile: is it there, does it draw right, how fast
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   GL3TEST /T FILE  checks (each draws and reads back), one line each into FILE
 *   GL3TEST /B FILE  milliseconds for a picture of 640 x 400 with the shaders of
 *                    a block game: texture x light map x colour, fog
 *
 * wglCreateContextAttribsARB from an old context, then everything through
 * wglGetProcAddress, as GLFW does it.
 */
#include <windows.h>
#include <GL/gl.h>
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include <math.h>
#define F(r, n, a) typedef r (APIENTRY *P_##n) a; static P_##n n;
#define LIST \
F(GLuint, glCreateShader, (GLenum)) F(void, glShaderSource, (GLuint, GLsizei, const char *const *, const GLint *)) F(void, glCompileShader, (GLuint)) F(void, glGetShaderiv, (GLuint, GLenum, GLint *)) \
F(void, glGetShaderInfoLog, (GLuint, GLsizei, GLsizei *, char *)) F(GLuint, glCreateProgram, (void)) F(void, glAttachShader, (GLuint, GLuint)) F(void, glLinkProgram, (GLuint)) F(void, glGetProgramiv, (GLuint, GLenum, GLint *)) \
F(void, glUseProgram, (GLuint)) F(GLint, glGetUniformLocation, (GLuint, const char *)) F(void, glUniform1i, (GLint, GLint)) F(void, glUniform1f, (GLint, float)) F(void, glUniform4f, (GLint, float, float, float, float)) \
F(void, glUniformMatrix4fv, (GLint, GLsizei, GLboolean, const float *)) F(void, glGenVertexArrays, (GLsizei, GLuint *)) F(void, glBindVertexArray, (GLuint)) F(void, glGenBuffers, (GLsizei, GLuint *)) F(void, glBindBuffer, (GLenum, GLuint)) \
F(void, glBufferData, (GLenum, ptrdiff_t, const void *, GLenum)) F(void, glVertexAttribPointer, (GLuint, GLint, GLenum, GLboolean, GLsizei, const void *)) F(void, glVertexAttribIPointer, (GLuint, GLint, GLenum, GLsizei, const void *)) \
F(void, glEnableVertexAttribArray, (GLuint)) F(void, glBindAttribLocation, (GLuint, GLuint, const char *)) F(void, glActiveTexture, (GLenum)) F(void, glGenFramebuffers, (GLsizei, GLuint *)) F(void, glBindFramebuffer, (GLenum, GLuint)) \
F(void, glFramebufferTexture2D, (GLenum, GLenum, GLenum, GLuint, GLint)) F(GLenum, glCheckFramebufferStatus, (GLenum)) F(void, glBlitFramebuffer, (GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum)) \
F(const GLubyte *, glGetStringi, (GLenum, GLuint)) F(void, glDrawElementsBaseVertex, (GLenum, GLsizei, GLenum, const void *, GLint)) F(void, glGenerateMipmap, (GLenum)) F(void *, glMapBufferRange, (GLenum, ptrdiff_t, ptrdiff_t, GLbitfield)) F(GLboolean, glUnmapBuffer, (GLenum)) \
F(void *, glFenceSync, (GLenum, GLbitfield)) F(GLenum, glClientWaitSync, (void *, GLbitfield, unsigned __int64)) F(void, glDrawArraysInstanced, (GLenum, GLint, GLsizei, GLsizei))
LIST
#undef F
typedef HGLRC (WINAPI *P_CCA)(HDC, HGLRC, const int *);
static HWND g_w; static HDC g_dc; static FILE *g_f; static int g_ok, g_bad;
static void line(const char *n, int ok, const char *d) { if (ok) g_ok++; else g_bad++; fprintf(g_f, "%-34s %s %s\n", n, ok ? "ok  " : "FAIL", d ? d : ""); fflush(g_f); }
static DWORD px(int x, int y) { GLubyte c[4]; glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, c); return ((DWORD)c[0] << 16) | ((DWORD)c[1] << 8) | c[2]; }
static void chk(const char *n, int x, int y, DWORD w) { char b[80]; DWORD p = px(x, y); int i, ok = 1; for (i = 0; i < 24; i += 8) { int d = (int)((p >> i) & 255) - (int)((w >> i) & 255); if (d < -3 || d > 3) ok = 0; } sprintf(b, "%06lX, expected %06lX", p, w); line(n, ok, b); }
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM l) { return m == WM_ERASEBKGND ? 1 : DefWindowProcA(w, m, a, l); }

/* the vertex and fragment shader of Minecraft 1.17's solid blocks, written anew after what they do */
static const char *const VS =
    "#version 150\n"
    "in vec3 pos; in vec4 col; in vec2 uv; in ivec2 lm;\n"
    "uniform sampler2D light; uniform mat4 mv, pr;\n"
    "out float dist; out vec4 vc; out vec2 tc;\n"
    "void main() { vec4 p = mv * vec4(pos, 1.0); gl_Position = pr * p; dist = length(p.xyz); vc = col * texelFetch(light, lm / 16, 0); tc = uv; }\n";
static const char *const FS =
    "#version 150\n"
    "uniform sampler2D tex; uniform vec4 mul, fogc; uniform float fs, fe;\n"
    "in float dist; in vec4 vc; in vec2 tc; out vec4 frag;\n"
    "void main() { vec4 c = texture(tex, tc) * vc * mul; if (c.a < 0.1) discard; float f = dist <= fs ? 0.0 : dist < fe ? smoothstep(fs, fe, dist) : 1.0; frag = vec4(mix(c.rgb, fogc.rgb, f * fogc.a), c.a); }\n";
static GLuint g_p; static GLint u_mv, u_pr, u_mul, u_fogc, u_fs, u_fe;
typedef struct { float x, y, z; GLubyte c[4]; float u, v; short l[2]; } VX;
static GLuint shader(GLenum t, const char *s) { GLuint h = glCreateShader(t); GLint ok = 0; char b[900]; glShaderSource(h, 1, &s, NULL); glCompileShader(h); glGetShaderiv(h, 0x8B81, &ok); b[0] = 0; if (!ok) glGetShaderInfoLog(h, sizeof b, NULL, b); line(t == 0x8B31 ? "vertex shader (GLSL 1.50)" : t == 0x8B30 ? "fragment shader (GLSL 1.50)" : "geometry shader (GLSL 1.50)", ok, b); return h; }
static int program(void)
{
    GLint ok = 0;
    g_p = glCreateProgram(); glAttachShader(g_p, shader(0x8B31, VS)); glAttachShader(g_p, shader(0x8B30, FS));
    glBindAttribLocation(g_p, 0, "pos"); glBindAttribLocation(g_p, 1, "col"); glBindAttribLocation(g_p, 2, "uv"); glBindAttribLocation(g_p, 3, "lm");
    glLinkProgram(g_p); glGetProgramiv(g_p, 0x8B82, &ok); line("program linked", ok, NULL); if (!ok) return 0;
    glUseProgram(g_p); u_mv = glGetUniformLocation(g_p, "mv"); u_pr = glGetUniformLocation(g_p, "pr"); u_mul = glGetUniformLocation(g_p, "mul"); u_fogc = glGetUniformLocation(g_p, "fogc"); u_fs = glGetUniformLocation(g_p, "fs"); u_fe = glGetUniformLocation(g_p, "fe");
    glUniform1i(glGetUniformLocation(g_p, "tex"), 0); glUniform1i(glGetUniformLocation(g_p, "light"), 2);
    return 1;
}
static const float ID[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
static void attribs(void)
{
    glVertexAttribPointer(0, 3, GL_FLOAT, 0, sizeof(VX), (void *)offsetof(VX, x)); glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, 1, sizeof(VX), (void *)offsetof(VX, c));
    glVertexAttribPointer(2, 2, GL_FLOAT, 0, sizeof(VX), (void *)offsetof(VX, u)); glVertexAttribIPointer(3, 2, GL_SHORT, sizeof(VX), (void *)offsetof(VX, l));
    glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2); glEnableVertexAttribArray(3);
}
static void quad(VX *v, float x0, float y0, float x1, float y1, float z, float rep, DWORD c)
{
    int i; static const float q[4][2] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } };
    for (i = 0; i < 4; i++) { v[i].x = q[i][0] ? x1 : x0; v[i].y = q[i][1] ? y1 : y0; v[i].z = z; v[i].u = q[i][0] * rep; v[i].v = q[i][1] * rep; memcpy(v[i].c, &c, 4); v[i].l[0] = 240; v[i].l[1] = 240; }
}
static void textures(void)
{
    static DWORD t[64 * 64], l[256]; GLuint n[2]; int i;
    for (i = 0; i < 4096; i++) t[i] = ((i >> 2) + (i >> 8)) & 1 ? 0xFFFFFFFFUL : 0xFF408020UL;
    for (i = 0; i < 256; i++) { int a = (i & 15) > (i >> 4) ? (i & 15) : i >> 4; l[i] = 0xFF000000UL | (DWORD)(a * 17) * 0x010101UL; }
    glGenTextures(2, n); glActiveTexture(0x84C0); glBindTexture(GL_TEXTURE_2D, n[0]); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, t); glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glActiveTexture(0x84C2); glBindTexture(GL_TEXTURE_2D, n[1]); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 16, 16, 0, GL_RGBA, GL_UNSIGNED_BYTE, l); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glActiveTexture(0x84C0);
}
static void state(int fog) { glUniformMatrix4fv(u_mv, 1, 0, ID); glUniformMatrix4fv(u_pr, 1, 0, ID); glUniform4f(u_mul, 1, 1, 1, 1); glUniform4f(u_fogc, 0.5f, 0.6f, 0.9f, 1); glUniform1f(u_fs, fog ? 0.2f : 100); glUniform1f(u_fe, fog ? 1.5f : 200); }
static void tests(void)
{
    static VX v[24]; static const unsigned short ix[6] = { 0, 1, 2, 2, 3, 0 }; GLuint va, vb, ib, fb, tx; GLenum st; char b[200]; int n = 0, i; void *s;
    glGetIntegerv(0x821D, &n); { const char *e = n > 0 ? (const char *)glGetStringi(GL_EXTENSIONS, 0) : NULL; sprintf(b, "%d extensions, the first %.60s", n, e ? e : "-"); line("extensions one by one", n > 50 && e, b); }
    if (!program()) return;
    textures(); state(0);
    glGenVertexArrays(1, &va); glBindVertexArray(va); glGenBuffers(1, &vb); glBindBuffer(0x8892, vb); glGenBuffers(1, &ib); glBindBuffer(0x8893, ib); glBufferData(0x8893, sizeof ix, ix, 0x88E4);
    quad(v, -1, -1, 0, 1, 0, 0, 0xFFFFFFFFUL); quad(v + 4, 0, -1, 1, 1, 0, 0, 0xFF0000FFUL); quad(v + 8, 0, 0, 1, 1, -0.5f, 0, 0xFFFFFFFFUL); for (i = 0; i < 4; i++) v[i].l[0] = v[i].l[1] = 112;
    glBufferData(0x8892, sizeof v, v, 0x88E4); attribs(); glViewport(0, 0, 640, 400); glEnable(GL_DEPTH_TEST); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    for (i = 0; i < 3; i++) glDrawElementsBaseVertex(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, NULL, i * 4);
    chk("texture x light map", 100, 100, 0x0F3C1E); chk("texture x colour", 500, 100, 0x200000); chk("depth test", 500, 300, 0x208040);
    state(1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT); glDrawElementsBaseVertex(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, NULL, 8); { DWORD p = px(630, 390); sprintf(b, "%06lX", p); line("fog in the shader", (p & 255) > 180 && (p >> 16) > 90 && (p >> 16) < 130, b); } state(0);
    glGenTextures(1, &tx); glBindTexture(GL_TEXTURE_2D, tx); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 320, 200, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glGenFramebuffers(1, &fb); glBindFramebuffer(0x8D40, fb); glFramebufferTexture2D(0x8D40, 0x8CE0, GL_TEXTURE_2D, tx, 0); st = glCheckFramebufferStatus(0x8D40); sprintf(b, "status %04X", st); line("framebuffer object", st == 0x8CD5, b);
    glClearColor(0.2f, 0.4f, 0.6f, 1); glClear(GL_COLOR_BUFFER_BIT); glBindFramebuffer(0x8CA9, 0); glBlitFramebuffer(0, 0, 320, 200, 0, 0, 640, 400, GL_COLOR_BUFFER_BIT, GL_NEAREST); glBindFramebuffer(0x8D40, 0); chk("picture blown up from it", 320, 200, 0x336699);
    { VX *m = (VX *)glMapBufferRange(0x8892, 0, sizeof v, 2 | 8); if (m) { quad(m, -1, -1, 1, 1, 0, 0, 0xFF00FF00UL); glUnmapBuffer(0x8892); } glClear(GL_DEPTH_BUFFER_BIT); glActiveTexture(0x84C0); glBindTexture(GL_TEXTURE_2D, tx); glDrawElementsBaseVertex(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, NULL, 0); if (m) chk("mapped vertices", 320, 200, 0x006600); else line("mapped vertices", 0, "not mapped"); }
    s = glFenceSync(0x9117, 0); i = s ? (int)glClientWaitSync(s, 1, 1000000000) : 0; sprintf(b, "%04X", i); line("fence", i == 0x911A || i == 0x911C, b);
    {   /* a triangle strip out of a geometry shader, the vertex number for its place */
        static const char *const v2 = "#version 150\nvoid main() { gl_Position = vec4(float(gl_VertexID), float(gl_InstanceID), 0.0, 1.0); }\n", *const g2 = "#version 150\nlayout(points) in; layout(triangle_strip, max_vertices = 4) out; out vec4 c; void main() { for (int i = 0; i < 4; i++) { c = vec4(1.0, 0.0, gl_in[0].gl_Position.y, 1.0); gl_Position = vec4(float(i & 1) * 2.0 - 1.0, gl_in[0].gl_Position.y - float(i >> 1), 0.0, 1.0); EmitVertex(); } EndPrimitive(); }\n", *const f2 = "#version 150\nin vec4 c; out vec4 o; void main() { o = c; }\n";
        GLuint p = glCreateProgram(), va2; GLint ok = 0; glAttachShader(p, shader(0x8B31, v2)); glAttachShader(p, shader(0x8DD9, g2)); glAttachShader(p, shader(0x8B30, f2)); glLinkProgram(p); glGetProgramiv(p, 0x8B82, &ok); line("program with a geometry shader", ok, NULL);
        if (ok) { glUseProgram(p); glGenVertexArrays(1, &va2); glBindVertexArray(va2); glDisable(GL_DEPTH_TEST); glDrawArraysInstanced(GL_POINTS, 0, 1, 2); chk("its first instance", 320, 100, 0xFF0000); chk("its second instance", 320, 300, 0xFF00FF); }
    }
    i = glGetError(); sprintf(b, "%04X", i); line("no error left", i == 0, b);
    line("SwapBuffers", SwapBuffers(g_dc), NULL);
    fprintf(g_f, "%d ok, %d failed\n", g_ok, g_bad); fflush(g_f);
}
static double cpu(void) { FILETIME a, b, k, u; if (!GetProcessTimes(GetCurrentProcess(), &a, &b, &k, &u)) return GetTickCount(); return ((double)u.dwHighDateTime * 4294967296.0 + u.dwLowDateTime + (double)k.dwHighDateTime * 4294967296.0 + k.dwLowDateTime) / 10000.0; }
static void bench(const char *n, GLuint first, int quads, double pixels, int swap)
{
    double t0, t; int k = 0, i;
    glFinish(); t0 = cpu();
    do { glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT); for (i = 0; i < quads; i += 512) glDrawElementsBaseVertex(GL_TRIANGLES, (quads - i < 512 ? quads - i : 512) * 6, GL_UNSIGNED_SHORT, NULL, first + i * 4); glFinish(); if (swap) SwapBuffers(g_dc); k++; t = cpu() - t0; } while (t < 4000);
    fprintf(g_f, "%-44s %8.1f ms of processor time, %6.2f million pixels/s\n", n, t / k, pixels * k / t / 1000); fflush(g_f);
}
static void benches(void)
{
    static VX v[8 * 4 + 64 * 40 * 4]; static unsigned short ix[512 * 6]; GLuint va, vb, ib; int i, x, y;
    if (!program()) return;
    textures(); state(1); glGenVertexArrays(1, &va); glBindVertexArray(va); glGenBuffers(1, &vb); glBindBuffer(0x8892, vb); glGenBuffers(1, &ib); glBindBuffer(0x8893, ib);
    for (i = 0; i < 512; i++) { static const int q[6] = { 0, 1, 2, 2, 3, 0 }; for (x = 0; x < 6; x++) ix[i * 6 + x] = (unsigned short)(i * 4 + q[x]); }
    glBufferData(0x8893, sizeof ix, ix, 0x88E4);
    for (i = 0; i < 4; i++) quad(v + i * 4, -1, -1, 1, 1, 0.5f - i * 0.1f, 8, 0xFFE0F0FFUL);
    for (y = 0; y < 40; y++) for (x = 0; x < 64; x++) quad(v + 32 + (y * 64 + x) * 4, x / 32.0f - 1, y / 20.0f - 1, (x + 1) / 32.0f - 1, (y + 1) / 20.0f - 1, 0, 1, 0xFFE0F0FFUL);
    glBufferData(0x8892, sizeof v, v, 0x88E4); attribs(); glViewport(0, 0, 640, 400); glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glClearColor(0.5f, 0.6f, 0.9f, 1);
    bench("clear", 0, 0, 0, 0); bench("clear and show", 0, 0, 0, 1);
    bench("the screen once, block shader", 0, 1, 256000.0, 0); bench("four layers", 0, 4, 1024000.0, 0); bench("2560 squares of 10 x 10", 32, 2560, 256000.0, 0);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); bench("the screen once, blended", 0, 1, 256000.0, 0);
}
int WINAPI WinMain(HINSTANCE i, HINSTANCE p, LPSTR cmd, int sh)
{
    static const int at[] = { 0x2091, 3, 0x2092, 2, 0x9126, 1, 0x2094, 2, 0 }; PIXELFORMATDESCRIPTOR d; HGLRC a, c = NULL; P_CCA cca; char b[300]; const char *s; int pf; RECT r = { 0, 0, 640, 400 }; WNDCLASSA wc;
    (void)p; (void)sh; if (strlen(cmd) < 4) return 2;
    g_f = fopen(cmd + 3, "w"); if (!g_f) return 3;
    memset(&wc, 0, sizeof wc); wc.style = CS_OWNDC; wc.lpfnWndProc = proc; wc.hInstance = i; wc.lpszClassName = "Gl3Test"; RegisterClassA(&wc); AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, 0);
    g_w = CreateWindowA("Gl3Test", "OpenGL 3.2", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, r.right - r.left, r.bottom - r.top, NULL, NULL, i, NULL); g_dc = GetDC(g_w);
    memset(&d, 0, sizeof d); d.nSize = sizeof d; d.nVersion = 1; d.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER; d.cColorBits = 24; d.cAlphaBits = 8; d.cDepthBits = 24; d.cStencilBits = 8;
    pf = ChoosePixelFormat(g_dc, &d); if (!pf || !SetPixelFormat(g_dc, pf, &d)) { line("pixel format", 0, NULL); return 4; }
    a = wglCreateContext(g_dc); if (!a || !wglMakeCurrent(g_dc, a)) { line("first context", 0, NULL); return 5; }
    s = (const char *)glGetString(GL_VERSION); sprintf(b, "%.80s", s ? s : "-"); line("first context", 1, b);
    cca = (P_CCA)wglGetProcAddress("wglCreateContextAttribsARB"); if (cca) c = cca(g_dc, NULL, at); wsprintfA(b, "error %08lX", GetLastError()); line("context of version 3.2, core", c != NULL, c ? NULL : cca ? b : "no wglCreateContextAttribsARB");
    if (!c) { fprintf(g_f, "%d ok, %d failed\n", g_ok, g_bad); fclose(g_f); return 6; }
    wglMakeCurrent(g_dc, c); wglDeleteContext(a);
#define F(r, n, a) n = (P_##n)wglGetProcAddress(#n); if (!n) line(#n, 0, "not there");
    LIST
    s = (const char *)glGetString(GL_VERSION); sprintf(b, "%.60s | %.80s | GLSL %.40s", s ? s : "-", (const char *)glGetString(GL_RENDERER), (const char *)glGetString(0x8B8C)); line("version", s && s[0] >= '3', b);
    if (cmd[1] == 'B') benches(); else tests();
    wglMakeCurrent(NULL, NULL); wglDeleteContext(c); fclose(g_f);
    return g_bad;
}
