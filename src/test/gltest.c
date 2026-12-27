/*
 * gltest.c - what the OPENGL32.DLL of this system does
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   GLTEST          a turning, lit and textured cube with text; frames per second in the title
 *   GLTEST /T FILE  checks (each draws and reads back), one line each into FILE, and ends
 *   GLTEST /B FILE  milliseconds for a 320 x 240 picture filled in the ways games do it
 *
 * Imports the pixel format functions from GDI32 as games do: started with
 * REXLDR on Windows NT 3.1 they come from REXSHIM (src/shim/shimapi14.c).
 */
#include <windows.h>
#include <GL/gl.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#ifndef GL_BGRA
#define GL_BGRA 0x80E1
#endif
#define GL_UNSIGNED_INT_8_8_8_8_REV_ 0x8367
static HWND g_w; static HDC g_dc; static HGLRC g_rc; static int g_ok, g_bad; static FILE *g_f; static int g_quit;
static void line(const char *n, int ok, const char *d) { if (ok) g_ok++; else g_bad++; fprintf(g_f, "%-34s %s %s\n", n, ok ? "ok  " : "FAIL", d ? d : ""); fflush(g_f); }
static DWORD px(int x, int y) { GLubyte c[4]; glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, c); return ((DWORD)c[0] << 16) | ((DWORD)c[1] << 8) | c[2]; }
static int is(DWORD a, DWORD b) { int i; for (i = 0; i < 24; i += 8) { int d = (int)((a >> i) & 255) - (int)((b >> i) & 255); if (d < -3 || d > 3) return 0; } return 1; }
static void chk(const char *n, int x, int y, DWORD want) { char b[80]; DWORD p = px(x, y); sprintf(b, "%06lX, expected %06lX", p, want); line(n, is(p, want), b); }
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM l)
{
    if (m == WM_CLOSE || (m == WM_KEYDOWN && a == VK_ESCAPE)) { g_quit = 1; return 0; }
    if (m == WM_ERASEBKGND) return 1;
    return DefWindowProcA(w, m, a, l);
}
static int open_gl(int cx, int cy, int dbl)
{
    WNDCLASSA c; PIXELFORMATDESCRIPTOR p, q; int f; RECT r; HINSTANCE i = GetModuleHandleA(NULL);
    memset(&c, 0, sizeof c); c.lpfnWndProc = proc; c.hInstance = i; c.lpszClassName = "RexGlTest"; c.hCursor = LoadCursorA(NULL, IDC_ARROW); c.style = CS_OWNDC; RegisterClassA(&c);
    SetRect(&r, 0, 0, cx, cy); AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    g_w = CreateWindowA("RexGlTest", "OpenGL", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, 20, 20, r.right - r.left, r.bottom - r.top, NULL, NULL, i, NULL);
    ShowWindow(g_w, SW_SHOW); UpdateWindow(g_w); g_dc = GetDC(g_w);
    memset(&p, 0, sizeof p); p.nSize = sizeof p; p.nVersion = 1; p.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | (dbl ? PFD_DOUBLEBUFFER : 0); p.iPixelType = PFD_TYPE_RGBA; p.cColorBits = 24; p.cDepthBits = 24; p.cStencilBits = 8;
    f = ChoosePixelFormat(g_dc, &p); if (!f) return 1;
    if (!SetPixelFormat(g_dc, f, &p)) return 2;
    if (!DescribePixelFormat(g_dc, f, sizeof q, &q)) return 3;
    g_rc = wglCreateContext(g_dc); if (!g_rc) return 4;
    if (!wglMakeCurrent(g_dc, g_rc)) return 5;
    return 0;
}
static void quad(float x0, float y0, float x1, float y1, float z)
{ glBegin(GL_QUADS); glTexCoord2f(0, 0); glVertex3f(x0, y0, z); glTexCoord2f(1, 0); glVertex3f(x1, y0, z); glTexCoord2f(1, 1); glVertex3f(x1, y1, z); glTexCoord2f(0, 1); glVertex3f(x0, y1, z); glEnd(); }
typedef void (APIENTRY *P_GEN)(GLsizei, GLuint *); typedef void (APIENTRY *P_BIND)(GLenum, GLuint); typedef void (APIENTRY *P_F2D)(GLenum, GLenum, GLenum, GLuint, GLint); typedef GLenum (APIENTRY *P_CFS)(GLenum);
typedef GLuint (APIENTRY *P_CS)(GLenum); typedef void (APIENTRY *P_SS)(GLuint, GLsizei, const char **, const GLint *); typedef void (APIENTRY *P_U)(GLuint); typedef GLuint (APIENTRY *P_CP)(void); typedef void (APIENTRY *P_AT)(GLuint, GLuint);
typedef void (APIENTRY *P_GIV)(GLuint, GLenum, GLint *); typedef GLint (APIENTRY *P_GUL)(GLuint, const char *); typedef void (APIENTRY *P_U4)(GLint, float, float, float, float); typedef void (APIENTRY *P_BD)(GLenum, ptrdiff_t, const void *, GLenum);
typedef void (APIENTRY *P_MT)(GLenum, float, float); typedef void (APIENTRY *P_AT1)(GLenum);
#define G(t, n) t n = (t)wglGetProcAddress(#n)
static void tests(void)
{
    static DWORD tex[16 * 16]; GLuint t, t2, fb, l; int i, x, y; char b[200]; const char *s; RECT r;
    s = (const char *)glGetString(GL_VERSION); sprintf(b, "%.60s | %.60s | %.60s", s ? s : "-", (const char *)glGetString(GL_RENDERER), (const char *)glGetString(GL_VENDOR)); line("version", s != NULL, b);
    s = (const char *)glGetString(GL_EXTENSIONS); for (i = 0, x = 0; s && s[x]; x++) if (s[x] == ' ') i++; sprintf(b, "%d extensions", i); line("extensions", i > 20, b);
    GetClientRect(g_w, &r); glViewport(0, 0, r.right, r.bottom); glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, 200, 0, 200, -10, 10); glMatrixMode(GL_MODELVIEW); glLoadIdentity();
#define X(v) ((v) * r.right / 200)
#define Y(v) ((v) * r.bottom / 200)
    glClearColor(0.2f, 0.4f, 0.6f, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT); chk("clear", 5, 5, 0x336699);
    glColor3f(1, 0, 0); quad(20, 20, 80, 80, 0); chk("coloured quad", X(50), Y(50), 0xFF0000); chk("outside of it", X(90), Y(50), 0x336699);
    glEnable(GL_DEPTH_TEST); glColor3f(0, 1, 0); quad(20, 20, 80, 80, 2); glColor3f(0, 0, 1); quad(20, 20, 80, 80, 1); chk("depth test", X(50), Y(50), 0x00FF00); glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glColor4f(1, 0, 0, 0.5f); quad(20, 20, 80, 80, 0); chk("blending", X(50), Y(50), 0x7F7F00); glDisable(GL_BLEND);
    glEnable(GL_SCISSOR_TEST); glScissor(0, 0, X(50), Y(200)); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT); glDisable(GL_SCISSOR_TEST); chk("scissor inside", X(30), Y(50), 0); chk("scissor outside", X(70), Y(50), 0x7F7F00);
    for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) tex[y * 16 + x] = x < 8 ? 0xFFFF8000UL : 0xFF0080FFUL;
    glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 16, 16, 0, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV_, tex); glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE); glEnable(GL_TEXTURE_2D); glColor3f(1, 1, 1);
    quad(100, 20, 180, 80, 0); chk("texture, left half", X(120), Y(50), 0xFF8000); chk("texture, right half", X(160), Y(50), 0x0080FF);
    glColor3f(0.5f, 0.5f, 0.5f); quad(100, 20, 180, 80, 0); chk("texture times colour", X(120), Y(50), 0x804000); glColor3f(1, 1, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); quad(100, 20, 180, 80, 0); { DWORD p = px(X(140), Y(50)); int g = (p >> 8) & 255; sprintf(b, "%06lX", p); line("linear filter", (p >> 16) > 90 && (p >> 16) < 170 && g > 110 && g < 146, b); }
    glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0.5f); glColor4f(1, 1, 1, 0.25f); glBindTexture(GL_TEXTURE_2D, t); quad(100, 100, 180, 160, 0); chk("alpha test", X(120), Y(130), 0x336699); glDisable(GL_ALPHA_TEST); glColor4f(1, 1, 1, 1);
    glDisable(GL_TEXTURE_2D);
    glClear(GL_STENCIL_BUFFER_BIT); glEnable(GL_STENCIL_TEST); glStencilFunc(GL_ALWAYS, 1, 255); glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE); glColor3f(0, 0, 0); quad(20, 100, 60, 160, 0); glStencilFunc(GL_EQUAL, 1, 255); glColor3f(1, 1, 0); quad(20, 100, 90, 160, 0); chk("stencil inside", X(40), Y(130), 0xFFFF00); chk("stencil outside", X(80), Y(130), 0x336699); glDisable(GL_STENCIL_TEST);
    glEnable(GL_FOG); glFogi(GL_FOG_MODE, GL_LINEAR); glFogf(GL_FOG_START, -5); glFogf(GL_FOG_END, 5); { float c[4] = { 1, 1, 1, 1 }; glFogfv(GL_FOG_COLOR, c); } glColor3f(0, 0, 0); quad(20, 100, 60, 160, 0); { DWORD p = px(X(40), Y(130)); sprintf(b, "%06lX", p); line("fog", (p & 255) > 100 && (p & 255) < 156, b); } glDisable(GL_FOG);
    glEnable(GL_LIGHTING); glEnable(GL_LIGHT0); { float d[4] = { 0, 0, 1, 0 }, c[4] = { 1, 0, 0, 1 }, k[4] = { 0, 0, 0, 1 }; glLightfv(GL_LIGHT0, GL_POSITION, d); glLightfv(GL_LIGHT0, GL_DIFFUSE, c); glLightModelfv(GL_LIGHT_MODEL_AMBIENT, k); } glNormal3f(0, 0, 1); quad(20, 100, 60, 160, 0); { DWORD p = px(X(40), Y(130)); sprintf(b, "%06lX", p); line("lighting", (p >> 16) > 190 && (p & 0xFFFF) == 0, b); } glDisable(GL_LIGHTING);
    { float v[8] = { 20, 100, 60, 100, 60, 160, 20, 160 }; GLubyte c[16]; memset(c, 255, 16); for (i = 0; i < 4; i++) c[i * 4] = 0; glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_COLOR_ARRAY); glVertexPointer(2, GL_FLOAT, 0, v); glColorPointer(4, GL_UNSIGNED_BYTE, 0, c); glDrawArrays(GL_QUADS, 0, 4); glDisableClientState(GL_VERTEX_ARRAY); glDisableClientState(GL_COLOR_ARRAY); chk("vertex arrays", X(40), Y(130), 0x00FFFF); }
    l = glGenLists(1); glNewList(l, GL_COMPILE); glColor3f(1, 0, 1); quad(20, 100, 60, 160, 0); glEndList(); glCallList(l); chk("display list", X(40), Y(130), 0xFF00FF);
    { G(P_GEN, glGenBuffers); G(P_BIND, glBindBuffer); G(P_BD, glBufferData); GLuint o; float v[8] = { 20, 100, 60, 100, 60, 160, 20, 160 }; if (glGenBuffers && glBindBuffer && glBufferData) { glGenBuffers(1, &o); glBindBuffer(0x8892, o); glBufferData(0x8892, sizeof v, v, 0x88E4); glEnableClientState(GL_VERTEX_ARRAY); glVertexPointer(2, GL_FLOAT, 0, NULL); glColor3f(1, 1, 1); glDrawArrays(GL_QUADS, 0, 4); glDisableClientState(GL_VERTEX_ARRAY); glBindBuffer(0x8892, 0); chk("vertex buffer", X(40), Y(130), 0xFFFFFF); } else line("vertex buffer", 0, "no functions"); }
    { G(P_MT, glMultiTexCoord2f); G(P_AT1, glActiveTexture); if (glMultiTexCoord2f && glActiveTexture) { DWORD w = 0xFF808080UL; glGenTextures(1, &t2); glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, t); glActiveTexture(0x84C1); glBindTexture(GL_TEXTURE_2D, t2); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, &w); glEnable(GL_TEXTURE_2D); glColor3f(1, 1, 1); quad(100, 100, 180, 160, 0); glDisable(GL_TEXTURE_2D); glActiveTexture(0x84C0); glDisable(GL_TEXTURE_2D); chk("two textures", X(110), Y(130), 0x804000); } else line("two textures", 0, "no functions"); }
    { G(P_GEN, glGenFramebuffersEXT); G(P_BIND, glBindFramebufferEXT); G(P_F2D, glFramebufferTexture2DEXT); G(P_CFS, glCheckFramebufferStatusEXT);
      if (glGenFramebuffersEXT && glBindFramebufferEXT && glFramebufferTexture2DEXT && glCheckFramebufferStatusEXT) { GLenum st; glGenTextures(1, &t2); glBindTexture(GL_TEXTURE_2D, t2); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL); glGenFramebuffersEXT(1, &fb); glBindFramebufferEXT(0x8D40, fb); glFramebufferTexture2DEXT(0x8D40, 0x8CE0, GL_TEXTURE_2D, t2, 0); st = glCheckFramebufferStatusEXT(0x8D40); glPushAttrib(GL_VIEWPORT_BIT); glViewport(0, 0, 64, 64); glClearColor(0, 0.5f, 0, 1); glClear(GL_COLOR_BUFFER_BIT); glPopAttrib(); glBindFramebufferEXT(0x8D40, 0); glEnable(GL_TEXTURE_2D); glColor3f(1, 1, 1); quad(100, 100, 180, 160, 0); glDisable(GL_TEXTURE_2D); sprintf(b, "status %04X", st); line("framebuffer object", st == 0x8CD5, b); chk("texture drawn into", X(110), Y(130), 0x008000); } else line("framebuffer object", 0, "no functions"); }
    {   /* a part of the picture into a texture: its colours, its alpha, its place; and one of light only, which takes the red */
        static DWORD bk[64]; int bad = 0, ab = 0; DWORD w, d; glGetIntegerv(GL_ALPHA_BITS, &ab); glGenTextures(1, &t2); glBindTexture(GL_TEXTURE_2D, t2); for (i = 0; i < 64; i++) bk[i] = 0xFF00FF00UL;
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 8, 8, 0, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV_, bk); glEnable(GL_SCISSOR_TEST);
        glScissor(10, 10, 3, 4); glClearColor(1, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT); glScissor(13, 10, 3, 4); glClearColor(0, 0, 1, 0.5f); glClear(GL_COLOR_BUFFER_BIT); glDisable(GL_SCISSOR_TEST);
        glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 1, 2, 10, 10, 6, 4); memset(bk, 0, sizeof bk); glGetTexImage(GL_TEXTURE_2D, 0, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV_, bk);
        for (y = 0; y < 8; y++) for (x = 0; x < 8; x++) { w = y < 2 || y > 5 || x < 1 || x > 6 ? 0xFF00FF00UL : x < 4 ? 0xFFFF0000UL : ab ? 0x800000FFUL : 0xFF0000FFUL; d = bk[y * 8 + x]; if ((w ^ d) & 0xFFFFFFUL || (w >> 24) - (d >> 24) + 1 > 2) bad++; }
        sprintf(b, "%d of 64 texels wrong", bad); line("picture copied into a texture", !bad, b);
        glCopyTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, 10, 10, 4, 4, 0); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST); glEnable(GL_TEXTURE_2D); glColor3f(1, 1, 1); quad(100, 100, 180, 160, 0); glDisable(GL_TEXTURE_2D);
        chk("one of light only, red", X(110), Y(130), 0xFFFFFF); chk("one of light only, blue", X(175), Y(130), 0x000000);
    }
    { G(P_CS, glCreateShader); G(P_SS, glShaderSource); G(P_U, glCompileShader); G(P_CP, glCreateProgram); G(P_AT, glAttachShader); G(P_U, glLinkProgram); G(P_U, glUseProgram); G(P_GIV, glGetProgramiv); G(P_GUL, glGetUniformLocation); G(P_U4, glUniform4f);
      if (glCreateShader && glLinkProgram && glUniform4f) { const char *vs = "varying vec2 p; void main() { p = gl_Vertex.xy; gl_Position = ftransform(); }", *fs = "uniform vec4 c; varying vec2 p; void main() { gl_FragColor = p.x < 140.0 ? c : vec4(sin(0.0), 1.0, 0.0, 1.0); }"; GLuint v = glCreateShader(0x8B31), f = glCreateShader(0x8B30), p = glCreateProgram(); GLint ok = 0; glShaderSource(v, 1, &vs, NULL); glShaderSource(f, 1, &fs, NULL); glCompileShader(v); glCompileShader(f); glAttachShader(p, v); glAttachShader(p, f); glLinkProgram(p); glGetProgramiv(p, 0x8B82, &ok); glUseProgram(p); glUniform4f(glGetUniformLocation(p, "c"), 0.5f, 0, 1, 1); quad(100, 100, 180, 160, 0); glUseProgram(0); line("shader program", ok, NULL); chk("its uniform", X(110), Y(130), 0x8000FF); chk("its varying", X(170), Y(130), 0x00FF00); } else line("shader program", 0, "no functions"); }
    { DWORD p; int n = 0; SelectObject(g_dc, GetStockObject(SYSTEM_FONT)); glColor3f(1, 1, 1); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT); line("wglUseFontBitmaps", wglUseFontBitmapsA(g_dc, 32, 96, 1000), NULL); glListBase(1000 - 32); glRasterPos2f(20, 100); glCallLists(5, GL_UNSIGNED_BYTE, "Hello"); for (y = 0; y < 20; y++) for (x = 0; x < 40; x++) { p = px(X(20) + x, Y(100) + y); if (p == 0xFFFFFF) n++; } sprintf(b, "%d white pixels", n); line("text drawn", n > 60 && n < 500, b); }
    glReadBuffer(GL_FRONT); glReadBuffer(GL_BACK);
    i = glGetError(); sprintf(b, "%04X", i); line("no error left", i == 0, b);
    line("SwapBuffers", SwapBuffers(g_dc), NULL); { COLORREF c = GetPixel(g_dc, 2, 2); sprintf(b, "%06lX on the screen", (DWORD)c); line("the window shows it", c == 0, b); }
    line("a function there is not", wglGetProcAddress("glNoSuchFunction") == NULL, NULL);
    fprintf(g_f, "%d ok, %d failed\n", g_ok, g_bad); fflush(g_f);
}
/* one way of filling the window: n layers drawn over each other */
static void bench(const char *n, int layers, void (*f)(int), int swap)
{
    DWORD t0, t; int k = 0, i;
    glFinish(); t0 = GetTickCount();
    do { glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT); for (i = 0; i < layers; i++) f(i); glFinish(); if (swap) SwapBuffers(g_dc); k++; t = GetTickCount() - t0; } while (t < 3000);
    fprintf(g_f, "%-44s %7.1f ms, %6.2f million pixels/s\n", n, (double)t / k, layers ? 320.0 * 240 * layers * k / t / 1000 : 0.0); fflush(g_f);
}
static P_MT g_mt; static P_AT1 g_at;
static void f_none(int i) { (void)i; }
static void f_quad(int i) { quad(0, 0, 200, 200, (float)i); }
static void f_mt(int i) { float z = (float)i; glBegin(GL_QUADS); glColor3f(1, .9f, .8f); g_mt(0x84C1, .1f, .2f); glTexCoord2f(0, 0); glVertex3f(0, 0, z); glColor3f(.8f, .9f, 1); g_mt(0x84C1, .9f, .2f); glTexCoord2f(4, 0); glVertex3f(200, 0, z); g_mt(0x84C1, .9f, .8f); glTexCoord2f(4, 4); glVertex3f(200, 200, z); g_mt(0x84C1, .1f, .8f); glTexCoord2f(0, 4); glVertex3f(0, 200, z); glEnd(); }
static void f_small(int i) { int x, y; (void)i; glBegin(GL_TRIANGLES); for (y = 0; y < 200; y += 5) for (x = 0; x < 200; x += 5) { glTexCoord2f(0, 0); glVertex2i(x, y); glTexCoord2f(1, 0); glVertex2i(x + 5, y); glTexCoord2f(0, 1); glVertex2i(x, y + 5); glTexCoord2f(1, 0); glVertex2i(x + 5, y); glTexCoord2f(1, 1); glVertex2i(x + 5, y + 5); glTexCoord2f(0, 1); glVertex2i(x, y + 5); } glEnd(); }
static void f_far(int i) { glBegin(GL_QUADS); glTexCoord2f(0, 0); glVertex3f(-3, -1, -2); glTexCoord2f(1, 0); glVertex3f(3, -1, -2); glTexCoord2f(1, 1); glVertex3f(3, 6, -9); glTexCoord2f(0, 1); glVertex3f(-3, 6, -9); glEnd(); (void)i; }
static void f_copy(int i) { (void)i; glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, 256, 240); }
static void benches(void)
{
    static DWORD tex[64 * 64]; GLuint t[2]; int i;
    for (i = 0; i < 64 * 64; i++) tex[i] = ((i >> 3) + (i >> 9)) & 1 ? 0xFFFFFFFFUL : 0xFF40A060UL;
    glViewport(0, 0, 320, 240); glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, 200, 0, 200, -100, 100); glMatrixMode(GL_MODELVIEW); glLoadIdentity(); glGenTextures(2, t);
    for (i = 0; i < 2; i++) { glBindTexture(GL_TEXTURE_2D, t[i]); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, i ? GL_LINEAR : GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, i ? GL_LINEAR : GL_NEAREST); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, i ? 16 : 64, i ? 16 : 64, 0, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV_, tex); }
    glBindTexture(GL_TEXTURE_2D, t[0]); g_mt = (P_MT)wglGetProcAddress("glMultiTexCoord2f"); g_at = (P_AT1)wglGetProcAddress("glActiveTexture");
    bench("clear and show", 0, f_none, 1); bench("clear", 0, f_none, 0);
    glColor3f(1, 0.5f, 0); bench("one colour", 4, f_quad, 0);
    glEnable(GL_TEXTURE_2D); glColor3f(1, 1, 1); glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE); bench("texture", 4, f_quad, 0);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE); glColor3f(1, .9f, .8f); bench("texture x colour", 4, f_quad, 0);
    glEnable(GL_DEPTH_TEST); bench("texture x colour, depth", 4, f_quad, 0);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glColor4f(1, 1, 1, .5f); bench("texture x colour, depth, blended", 4, f_quad, 0); glDisable(GL_BLEND);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glColor3f(1, 1, 1); bench("filtered texture, depth", 4, f_quad, 0); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    bench("3200 small textured triangles", 1, f_small, 0);
    glDisable(GL_DEPTH_TEST); glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glFrustum(-1, 1, -.5, .5, 1, 20); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glColor4f(1, 1, 1, .5f); glEnable(GL_BLEND); glColorMask(1, 1, 1, 0); bench("filtered, in perspective, blended", 4, f_far, 0); glColorMask(1, 1, 1, 1); glDisable(GL_BLEND); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
    { GLuint c; glGenTextures(1, &c); glBindTexture(GL_TEXTURE_2D, c); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 256, 256, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL); bench("picture copied into a texture (4 times)", 4, f_copy, 0); glBindTexture(GL_TEXTURE_2D, t[0]); }
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST); glEnable(GL_DEPTH_TEST);
    if (g_mt && g_at) {
        g_at(0x84C1); glBindTexture(GL_TEXTURE_2D, t[1]); glEnable(GL_TEXTURE_2D); g_at(0x84C0); bench("texture x light map x colour, depth", 4, f_mt, 0);
        glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, .1f); glEnable(GL_FOG); glFogi(GL_FOG_MODE, GL_LINEAR); glFogf(GL_FOG_START, 0); glFogf(GL_FOG_END, 50); bench("the same with alpha test and fog", 4, f_mt, 0); bench("the same, shown", 4, f_mt, 1);
    }
}
static void cube(float a)
{
    static const float v[8][3] = { { -1, -1, -1 }, { 1, -1, -1 }, { 1, 1, -1 }, { -1, 1, -1 }, { -1, -1, 1 }, { 1, -1, 1 }, { 1, 1, 1 }, { -1, 1, 1 } }; static const int f[6][4] = { { 4, 5, 6, 7 }, { 1, 0, 3, 2 }, { 5, 1, 2, 6 }, { 0, 4, 7, 3 }, { 7, 6, 2, 3 }, { 0, 1, 5, 4 } }; static const float n[6][3] = { { 0, 0, 1 }, { 0, 0, -1 }, { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 } }; int i;
    glLoadIdentity(); glTranslatef(0, 0, -5); glRotatef(a, 0.3f, 1, 0.2f); glBegin(GL_QUADS);
    for (i = 0; i < 6; i++) { glNormal3fv(n[i]); glTexCoord2f(0, 0); glVertex3fv(v[f[i][0]]); glTexCoord2f(1, 0); glVertex3fv(v[f[i][1]]); glTexCoord2f(1, 1); glVertex3fv(v[f[i][2]]); glTexCoord2f(0, 1); glVertex3fv(v[f[i][3]]); }
    glEnd();
}
int WINAPI WinMain(HINSTANCE i, HINSTANCE p, LPSTR cmd, int sh)
{
    int e, x, y, n = 0; MSG m; static DWORD tex[64 * 64]; GLuint t; DWORD t0; char b[160]; RECT r;
    if (!strncmp(cmd, "/T ", 3)) { g_f = fopen(cmd + 3, "w"); if (!g_f) return 9; e = open_gl(200, 200, 1); sprintf(b, "step %d, error %lu", e, e ? GetLastError() : 0); line("window, pixel format, context", e == 0, b); if (!e) tests(); fclose(g_f); wglMakeCurrent(NULL, NULL); if (g_rc) wglDeleteContext(g_rc); return e || g_bad; }
    if (!strncmp(cmd, "/B ", 3)) { g_f = fopen(cmd + 3, "w"); if (!g_f) return 9; e = open_gl(320, 240, 1); if (!e) benches(); fclose(g_f); return e; }
    e = open_gl(320, 240, 1); if (e) { sprintf(b, "No OpenGL (step %d, error %lu)", e, GetLastError()); MessageBoxA(NULL, b, "GLTEST", MB_ICONSTOP); return e; }
    for (y = 0; y < 64; y++) for (x = 0; x < 64; x++) tex[y * 64 + x] = ((x / 8 + y / 8) & 1) ? 0xFFFFFFFFUL : 0xFFFF9030UL;
    glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 64, 64, 0, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV_, tex); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    SelectObject(g_dc, GetStockObject(SYSTEM_FONT)); wglUseFontBitmapsA(g_dc, 32, 96, 1000); glListBase(1000 - 32); glEnable(GL_DEPTH_TEST); glEnable(GL_LIGHT0); glClearColor(0.1f, 0.2f, 0.4f, 1); t0 = GetTickCount();
    while (!g_quit) {
        while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageA(&m); }
        GetClientRect(g_w, &r); if (r.bottom < 1) { Sleep(50); continue; }
        glViewport(0, 0, r.right, r.bottom); glMatrixMode(GL_PROJECTION); glLoadIdentity(); { double h = 0.5, w = h * r.right / r.bottom; glFrustum(-w, w, -h, h, 1, 100); } glMatrixMode(GL_MODELVIEW);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT); glEnable(GL_TEXTURE_2D); glEnable(GL_LIGHTING); glColor3f(1, 1, 1); cube((GetTickCount() - t0) / 20.0f); glDisable(GL_LIGHTING); glDisable(GL_TEXTURE_2D);
        glLoadIdentity(); glTranslatef(0, 0, -2); glColor3f(1, 1, 0); glRasterPos2f(-0.9f, -0.9f); glCallLists(17, GL_UNSIGNED_BYTE, "OpenGL: Hello NT!");
        SwapBuffers(g_dc);
        if (++n % 20 == 0) { DWORD t1 = GetTickCount(); sprintf(b, "GLTEST %ld x %ld  %lu.%lu frames/s", r.right, r.bottom, 20000UL / (t1 - t0 + 1), 200000UL / (t1 - t0 + 1) % 10); SetWindowTextA(g_w, b); t0 = t1; }
    }
    wglMakeCurrent(NULL, NULL); wglDeleteContext(g_rc); return 0;
}
