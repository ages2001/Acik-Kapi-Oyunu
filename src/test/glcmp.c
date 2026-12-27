/*
 * glcmp.c - GLCMP.EXE: random OpenGL scenes, to compare two rasterisers
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   GLCMP FILE N [FIRST]     N scenes of 160 x 120, each picture (RGBA), depth
 *                            and stencil into FILE, their states into FILE.txt
 *
 * Run once with REX_GL_MESA=1 in the environment (Mesa draws everything) and
 * once without (src/opengl/rextri.c); tools/glcmp.py compares the two files.
 */
#include <windows.h>
#include <GL/gl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define W 160
#define H 120
static unsigned long sd; static int rnd(int n) { sd = sd * 1103515245UL + 12345UL; return (int)((sd >> 16) % (unsigned)n); }
static float fr(float a, float b) { return a + (b - a) * rnd(10001) / 10000.0f; }
#define P(a) pick(a, sizeof a / sizeof a[0])
static GLenum pick(const GLenum *a, int n) { return a[rnd(n)]; }
typedef void (APIENTRY *AT)(GLenum); typedef void (APIENTRY *MT)(GLenum, GLfloat, GLfloat); typedef void (APIENTRY *BS)(GLenum, GLenum, GLenum, GLenum); typedef void (APIENTRY *BE)(GLenum); typedef void (APIENTRY *BC)(GLfloat, GLfloat, GLfloat, GLfloat);
typedef void (APIENTRY *SF)(GLenum, GLenum, GLint, GLuint); typedef void (APIENTRY *SO)(GLenum, GLenum, GLenum, GLenum);
static AT actTex; static MT mtc; static BS bsep; static BE beq; static BC bcol; static SF sfs; static SO sos;
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM l) { return DefWindowProcA(w, m, a, l); }
static char desc[600];
#define D(...) sprintf(desc + strlen(desc), __VA_ARGS__)
static GLuint tx[24]; static int nt;
static void textures(void)
{
    static const GLenum fm[] = { GL_RGBA, GL_RGB, GL_LUMINANCE, GL_ALPHA, GL_INTENSITY, GL_LUMINANCE_ALPHA }; int i, x, y, l; static GLubyte b[64 * 64 * 4];
    for (i = 0; i < 18; i++) {
        int w = i < 12 ? 32 : 24, h = i < 12 ? 32 : 40;
        glGenTextures(1, &tx[i]); glBindTexture(GL_TEXTURE_2D, tx[i]); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        for (l = 0; ; l++) {
            for (y = 0; y < h; y++) for (x = 0; x < w; x++) { GLubyte *p = b + (y * w + x) * 4; int k = ((x * 32 / w / 4) ^ (y * 32 / h / 4)) & 1; p[0] = k ? 255 : x * 255 / w; p[1] = y * 255 / h; p[2] = k ? 40 : 200; p[3] = (x + y) * 255 / (w + h); }
            glTexImage2D(GL_TEXTURE_2D, l, fm[i % 6], w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, b);
            if (w == 1 && h == 1) break; if (w > 1) w /= 2; if (h > 1) h /= 2;
        }
    }
    nt = 18;
}
static void unit(int u)
{
    static const GLenum env[] = { GL_MODULATE, GL_MODULATE, GL_MODULATE, GL_REPLACE, GL_DECAL, GL_BLEND, GL_ADD, 0x8570 }, wr[] = { GL_REPEAT, GL_REPEAT, 0x812F, 0x8370, 0x812D }, mn[] = { GL_NEAREST, GL_LINEAR, GL_NEAREST_MIPMAP_NEAREST, GL_LINEAR_MIPMAP_NEAREST, GL_NEAREST_MIPMAP_LINEAR, GL_LINEAR_MIPMAP_LINEAR }, mg[] = { GL_NEAREST, GL_LINEAR };
    static const GLenum cm[] = { GL_REPLACE, GL_MODULATE, GL_ADD, 0x8574, 0x8575, 0x84E7 }, sr[] = { GL_TEXTURE, 0x8576, 0x8577, 0x8578 }, oc[] = { GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA }, oa[] = { GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA };
    GLenum e = P(env); float c[4]; int i, t = rnd(nt); GLenum f1 = P(mn), f2 = P(mg), w1 = P(wr), w2 = P(wr);
    actTex(0x84C0 + u); glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, tx[t]);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, f1); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, f2); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, w1); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, w2);
    for (i = 0; i < 4; i++) c[i] = fr(0, 1); glTexEnvfv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_COLOR, c); for (i = 0; i < 4; i++) c[i] = fr(0, 1); glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, c);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, e); D(" tex%d %d env %x min %x mag %x wrap %x %x", u, t, e, f1, f2, w1, w2);
    if (e == 0x8570) {
        GLenum a = P(cm), b = P(cm); glTexEnvi(GL_TEXTURE_ENV, 0x8571, a); glTexEnvi(GL_TEXTURE_ENV, 0x8572, b); D(" combine %x %x", a, b);
        for (i = 0; i < 3; i++) { GLenum s = P(sr), o = P(oc), s2 = P(sr), o2 = P(oa); glTexEnvi(GL_TEXTURE_ENV, 0x8580 + i, s); glTexEnvi(GL_TEXTURE_ENV, 0x8590 + i, o); glTexEnvi(GL_TEXTURE_ENV, 0x8588 + i, s2); glTexEnvi(GL_TEXTURE_ENV, 0x8598 + i, o2); D(" %x/%x %x/%x", s, o, s2, o2); }
        glTexEnvi(GL_TEXTURE_ENV, 0x8573, a == GL_MODULATE ? 1 << rnd(3) : 1); glTexEnvi(GL_TEXTURE_ENV, GL_ALPHA_SCALE, b == GL_MODULATE ? 1 << rnd(3) : 1);
    }
}
static void vert(float x, float y, float z, int nu, float s, float t) { int u; glColor4f(fr(0, 1), fr(0, 1), fr(0, 1), fr(0, 1)); glNormal3f(fr(-1, 1), fr(-1, 1), 1); for (u = 0; u < nu; u++) mtc(0x84C0 + u, u ? s * 2 - 0.3f : s, u ? t * 1.5f : t); glVertex3f(x, y, z); }
static void scene(int k)
{
    static const GLenum fn[] = { GL_LESS, GL_LEQUAL, GL_LEQUAL, GL_GREATER, GL_ALWAYS, GL_NOTEQUAL, GL_GEQUAL }, bf[] = { GL_ZERO, GL_ONE, GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_DST_ALPHA, GL_ONE_MINUS_DST_ALPHA, GL_DST_COLOR, GL_ONE_MINUS_DST_COLOR, 0x8001, 0x8002 };
    static const GLenum be[] = { 0x8006, 0x8006, 0x8006, 0x800A, 0x800B, 0x8007, 0x8008 }, so[] = { GL_KEEP, GL_ZERO, GL_REPLACE, GL_INCR, GL_DECR, GL_INVERT, 0x8507, 0x8508 }, pr[] = { GL_TRIANGLES, GL_QUADS, GL_TRIANGLE_STRIP, GL_QUAD_STRIP, GL_TRIANGLE_FAN };
    int i, j, nu, persp, n; sd = k * 7919UL + 17; desc[0] = 0;
    for (i = 3; i >= 0; i--) { actTex(0x84C0 + i); glDisable(GL_TEXTURE_2D); }
    glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glDisable(GL_ALPHA_TEST); glDisable(GL_STENCIL_TEST); glDisable(GL_CULL_FACE); glDisable(GL_FOG); glDisable(GL_SCISSOR_TEST); glDisable(GL_LIGHTING); glDisable(GL_POLYGON_OFFSET_FILL); glDisable(GL_COLOR_MATERIAL);
    glColorMask(1, 1, 1, 1); glDepthMask(1); glStencilMask(255); glShadeModel(GL_SMOOTH); glFrontFace(GL_CCW); glLightModeli(0x81F8, 0x81F9);
    glClearColor(fr(0, 1), fr(0, 1), fr(0, 1), fr(0, 1)); glClearDepth(rnd(3) ? 1 : 0.5); glClearStencil(rnd(4)); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    persp = rnd(3) != 0; glMatrixMode(GL_PROJECTION); glLoadIdentity(); if (persp) glFrustum(-1, 1, -0.75, 0.75, 1, 20); else glOrtho(-1, 1, -0.75, 0.75, -20, 20);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity(); D("scene %d %s", k, persp ? "persp" : "ortho");
    if (rnd(3)) { GLenum f = P(fn); glEnable(GL_DEPTH_TEST); glDepthFunc(f); D(" depth %x", f); if (!rnd(4)) { glDepthMask(0); D(" nomask"); } }
    if (!rnd(3)) { glEnable(GL_ALPHA_TEST); i = rnd(8); glAlphaFunc(GL_NEVER + i, 0.4f); D(" alphatest %d", i); }
    if (rnd(2)) {
        GLenum a = P(bf), b = P(bf), e = P(be); glEnable(GL_BLEND); bcol(0.3f, 0.6f, 0.9f, 0.5f); if (rnd(3)) { a = GL_SRC_ALPHA; b = GL_ONE_MINUS_SRC_ALPHA; e = 0x8006; }
        beq(e); D(" blend %x %x eq %x", a, b, e); if (rnd(3)) glBlendFunc(a, b); else { GLenum c, d; if (rnd(2)) { c = GL_ONE; d = rnd(2) ? GL_ZERO : GL_ONE_MINUS_SRC_ALPHA; } else { c = P(bf); d = P(bf); if (c > 0x8000 || d > 0x8000 || a > 0x8000 || b > 0x8000) { c = a; d = b; } } bsep(a, b, c, d); D(" sep %x %x", c, d); }
    }
    if (!rnd(5)) { i = rnd(16); glColorMask(i & 1, i >> 1 & 1, i >> 2 & 1, i >> 3 & 1); D(" mask %x", i); }
    if (!rnd(4)) { glEnable(GL_SCISSOR_TEST); glScissor(20, 10, 90, 80); D(" scissor"); }
    if (!rnd(3)) { glEnable(GL_CULL_FACE); i = rnd(2); glCullFace(i ? GL_BACK : GL_FRONT); D(" cull %d", i); }
    if (!rnd(3)) { glFrontFace(GL_CW); D(" cw"); }
    if (!rnd(3)) { glShadeModel(GL_FLAT); D(" flat"); }
    if (!rnd(3)) { float c[4] = { 0.7f, 0.8f, 0.9f, 1 }; static const GLenum m[] = { GL_LINEAR, GL_EXP, GL_EXP2 }; GLenum q = P(m); glEnable(GL_FOG); glFogfv(GL_FOG_COLOR, c); glFogi(GL_FOG_MODE, q); glFogf(GL_FOG_DENSITY, 0.2f); glFogf(GL_FOG_START, 2); glFogf(GL_FOG_END, 9); D(" fog %x", q); }
    if (!rnd(4)) {
        GLenum a = P(so), b = P(so), c = P(so); int f = rnd(8), r = rnd(4); glEnable(GL_STENCIL_TEST); D(" stencil %d %x %x %x", f, a, b, c);
        if (rnd(2)) { glStencilFunc(GL_NEVER + f, r, 255); glStencilOp(a, b, c); } else { sfs(GL_FRONT, GL_ALWAYS, r, 255); sfs(GL_BACK, GL_NEVER + f, r, 15); sos(GL_FRONT, a, b, c); sos(GL_BACK, c, a, b); D(" twoside"); }
        if (!rnd(4)) glStencilMask(3);
    }
    if (!rnd(4)) { glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(fr(-2, 2), fr(-4, 4)); D(" offset"); }
    if (!rnd(4)) { float p[4] = { 1, 2, 3, 0 }, s[4] = { 0.8f, 0.6f, 0.9f, 1 }; glEnable(GL_LIGHTING); glEnable(GL_LIGHT0); glEnable(GL_COLOR_MATERIAL); glLightfv(GL_LIGHT0, GL_POSITION, p); glLightfv(GL_LIGHT0, GL_SPECULAR, s); glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, s); glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 8); D(" light"); if (rnd(2)) { glLightModeli(0x81F8, 0x81FA); D(" separate"); } }
    nu = rnd(4); if (nu == 3) nu = 1; for (i = 0; i < nu; i++) unit(i);
    n = 2 + rnd(4);
    for (i = 0; i < n; i++) {
        GLenum m = P(pr); int nv = m == GL_TRIANGLES ? 6 : m == GL_QUADS ? 8 : 6;
        if (!persp && rnd(2)) {                         /* upright rectangles, plain or with one colour */
            float x0 = fr(-1, 0), y0 = fr(-0.7f, 0), x1 = x0 + fr(0.2f, 1), y1 = y0 + fr(0.2f, 0.8f), z = fr(-5, 5); int one = rnd(2); unsigned long s0 = sd; glBegin(GL_QUADS);
            if (one) sd = s0; vert(x0, y0, z, nu, 0, 0); if (one) sd = s0; vert(x1, y0, z, nu, 1, 0); if (one) sd = s0; vert(x1, y1, z, nu, 1, 1); if (one) sd = s0; vert(x0, y1, z, nu, 0, 1); glEnd(); D(" rect%d", one); continue;
        }
        glBegin(m); D(" %d", m);
        for (j = 0; j < nv; j++) { float z = persp ? -fr(1.2f, 9) : fr(-9, 9), sc = persp ? -z : 1; static const float qx[4] = { -0.7f, 0.6f, 0.7f, -0.6f }, qy[4] = { -0.6f, -0.5f, 0.55f, 0.6f }; float x, y; if (m == GL_QUADS) { x = qx[j & 3] * (j < 4 ? 1 : 0.5f); y = qy[j & 3] * (j < 4 ? 1 : 0.6f); z = persp ? -(2 + (j & 2)) : z; sc = persp ? -z : 1; } else { x = fr(-1.1f, 1.1f); y = fr(-0.9f, 0.9f); } vert(x * sc, y * sc, z, nu, fr(-0.5f, 2), fr(-0.5f, 2)); }
        glEnd();
    }
}
int WINAPI WinMain(HINSTANCE i, HINSTANCE p0, LPSTR a, int s)
{
    WNDCLASSA c = {0}; PIXELFORMATDESCRIPTOR p = {0}; HWND w; HDC dc; HGLRC rc; char fn[260]; int n = 0, k, first = 0; FILE *o, *t; static GLubyte px[W * H * 4]; static GLuint z[W * H]; static GLubyte st[W * H]; LARGE_INTEGER f, t0, t1; double sum = 0;
    sscanf(a, "%259s %d %d", fn, &n, &first); o = fopen(fn, "wb"); strcat(fn, ".txt"); t = fopen(fn, "w"); if (!o || !t) return 1;
    c.lpfnWndProc = proc; c.hInstance = i; c.lpszClassName = "L"; c.style = CS_OWNDC; RegisterClassA(&c); w = CreateWindowA("L", "L", WS_POPUP | WS_VISIBLE, 10, 10, W, H, NULL, NULL, i, NULL); dc = GetDC(w);
    p.nSize = sizeof p; p.nVersion = 1; p.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER; p.cColorBits = 32; p.cAlphaBits = 8; p.cDepthBits = 24; p.cStencilBits = 8; k = ChoosePixelFormat(dc, &p); SetPixelFormat(dc, k, &p); rc = wglCreateContext(dc); wglMakeCurrent(dc, rc);
#define G(v, n) *(PROC *)&v = wglGetProcAddress(n)
    G(actTex, "glActiveTexture"); G(mtc, "glMultiTexCoord2f"); G(bsep, "glBlendFuncSeparate"); G(beq, "glBlendEquation"); G(bcol, "glBlendColor"); G(sfs, "glStencilFuncSeparate"); G(sos, "glStencilOpSeparate");
    glViewport(0, 0, W, H); textures(); QueryPerformanceFrequency(&f);
    for (k = first; k < first + n; k++) {
        QueryPerformanceCounter(&t0); scene(k); glFinish(); QueryPerformanceCounter(&t1); sum += (double)(t1.QuadPart - t0.QuadPart);
        glDisable(GL_SCISSOR_TEST); glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, px); glReadPixels(0, 0, W, H, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, z); glReadPixels(0, 0, W, H, GL_STENCIL_INDEX, GL_UNSIGNED_BYTE, st);
        fwrite(px, 1, sizeof px, o); fwrite(z, 1, sizeof z, o); fwrite(st, 1, sizeof st, o); fprintf(t, "%s  error %x\n", desc, glGetError()); if (k % 20 == 0) SwapBuffers(dc);
    }
    fprintf(t, "%.1f ms\n", sum * 1000 / f.QuadPart); fclose(o); fclose(t); wglMakeCurrent(NULL, NULL); wglDeleteContext(rc);
    return 0;
}
