#include <windows.h>
#include <GL/gl.h>
#include <stdio.h>
#include <math.h>
#include <float.h>
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM l) { return DefWindowProcA(w, m, a, l); }
static void quad(int a, int b, int c, int d) { glBegin(GL_QUADS); glTexCoord2f(0, 0); glVertex2i(a, b); glTexCoord2f(1, 0); glVertex2i(c, b); glTexCoord2f(1, 1); glVertex2i(c, d); glTexCoord2f(0, 1); glVertex2i(a, d); glEnd(); }
static void row(FILE *f, const char *n, int y) { int x; GLubyte c[4]; fprintf(f, "%s:", n); for (x = 128; x < 152; x += 2) { glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, c); fprintf(f, " %02X%02X%02X", c[0], c[1], c[2]); } fprintf(f, "\n"); fflush(f); }
int WINAPI WinMain(HINSTANCE i, HINSTANCE p0, LPSTR a, int s)
{
    WNDCLASSA c = {0}; PIXELFORMATDESCRIPTOR p = {0}; HWND w; HDC dc; HGLRC rc; int f, x, y; FILE *o = fopen(a, "w"); GLuint t; static DWORD tex[256]; RECT r; unsigned short cw; int k; float vals[] = { 7.6f, 8.1f, -0.4f, 7.5f, 0.0f, -1.5f };
    if (!o) return 1;
    c.lpfnWndProc = proc; c.hInstance = i; c.lpszClassName = "L"; c.style = CS_OWNDC; RegisterClassA(&c); w = CreateWindowA("L", "L", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 10, 10, 240, 240, NULL, NULL, i, NULL); dc = GetDC(w);
    p.nSize = sizeof p; p.nVersion = 1; p.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER; p.cColorBits = 24; p.cDepthBits = 24; f = ChoosePixelFormat(dc, &p); SetPixelFormat(dc, f, &p); rc = wglCreateContext(dc); wglMakeCurrent(dc, rc);
    __asm__ volatile ("fnstcw %0" : "=m" (cw)); GetClientRect(w, &r); fprintf(o, "control word %04x, client %ld x %ld, format %d\n", cw, r.right, r.bottom, f);
    glViewport(0, 0, 200, 200); glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, 200, 0, 200, -10, 10); glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) tex[y * 16 + x] = x < 8 ? 0xFFFF8000UL : 0xFF0080FFUL;
    glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 16, 16, 0, 0x80E1, 0x8367, tex); glEnable(GL_TEXTURE_2D); glColor3f(1, 1, 1);
    for (k = 0; k < 4; k++) {
        static const char *n[] = { "min N mag N", "min N mag L", "min L mag N", "min L mag L" };
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, k & 2 ? GL_LINEAR : GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, k & 1 ? GL_LINEAR : GL_NEAREST);
        glClear(GL_COLOR_BUFFER_BIT); quad(100, 20, 180, 80); row(o, n[k], 50);
    }
    glHint(GL_PERSPECTIVE_CORRECTION_HINT, GL_FASTEST); glClear(GL_COLOR_BUFFER_BIT); quad(100, 20, 180, 80); row(o, "fastest", 50);
    SwapBuffers(dc); fprintf(o, "error %x\nend\n", glGetError()); fclose(o);
    (void)vals; wglMakeCurrent(NULL, NULL); wglDeleteContext(rc);
    return 0;
}
