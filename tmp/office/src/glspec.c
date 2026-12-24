#include <windows.h>
#include <GL/gl.h>
#include <stdio.h>
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM l) { return DefWindowProcA(w, m, a, l); }
int WINAPI WinMain(HINSTANCE i, HINSTANCE p0, LPSTR a, int s)
{
    WNDCLASSA c = {0}; PIXELFORMATDESCRIPTOR p = {0}; HWND w; HDC dc; HGLRC rc; int k; FILE *o = fopen(a, "w"); GLuint t; DWORD tex[4] = { ~0u, ~0u, ~0u, ~0u }; GLubyte q[4]; float pos[4] = { 0, 0, 1, 0 }, sp[4] = { 0.8f, 0.6f, 0.9f, 1 };
    c.lpfnWndProc = proc; c.hInstance = i; c.lpszClassName = "L"; c.style = CS_OWNDC; RegisterClassA(&c); w = CreateWindowA("L", "L", WS_POPUP | WS_VISIBLE, 10, 10, 100, 100, NULL, NULL, i, NULL); dc = GetDC(w);
    p.nSize = sizeof p; p.nVersion = 1; p.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER; p.cColorBits = 32; p.cDepthBits = 24; k = ChoosePixelFormat(dc, &p); SetPixelFormat(dc, k, &p); rc = wglCreateContext(dc); wglMakeCurrent(dc, rc);
    glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 2, 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, tex); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glEnable(GL_LIGHTING); glEnable(GL_LIGHT0); glEnable(GL_COLOR_MATERIAL); glLightfv(GL_LIGHT0, GL_POSITION, pos); glLightfv(GL_LIGHT0, GL_SPECULAR, sp); glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, sp); glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 8);
    for (k = 0; k < 8; k++) {
        glLightModeli(0x81F8, k & 1 ? 0x81FA : 0x81F9); if (k & 2) glEnable(GL_TEXTURE_2D); else glDisable(GL_TEXTURE_2D); glShadeModel(k & 4 ? GL_FLAT : GL_SMOOTH);
        glClear(GL_COLOR_BUFFER_BIT); glNormal3f(0, 0, 1); glColor3f(0.2f, 0.2f, 0.2f); glBegin(GL_TRIANGLES); glVertex2f(-1, -1); glVertex2f(1, -1); glVertex2f(0, 1); glEnd();
        glReadPixels(50, 40, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, q); fprintf(o, "separate %d texture %d flat %d: %d %d %d %d\n", k & 1, k >> 1 & 1, k >> 2, q[0], q[1], q[2], q[3]);
    }
    fclose(o); return 0;
}
