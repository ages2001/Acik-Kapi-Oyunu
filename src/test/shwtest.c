/*
 * shwtest.c - SHWTEST.EXE: is a picture that reached the screen in small
 *             steps the same as the picture shown at once?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   SHWTEST OUTDIR [DLL]
 *
 * For several sizes and formats, 1:1 and scaled: 40 frames, each with a few
 * rectangles changed, are presented one after the other and the window's
 * pixels read back; then the same with a new device that gets only the last
 * frame.  Every difference is an error of the incremental output.  The last
 * picture of each case is saved as OUTDIR\SHnn.BMP.
 */
#include <windows.h>
#include <stdio.h>
#include <d3d9.h>

static FILE *f; static DWORD g_rnd; static int rnd(int n) { g_rnd = g_rnd * 1103515245UL + 12345; return (int)((g_rnd >> 16) % (DWORD)n); }
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l) { return DefWindowProcA(h, m, w, l); }
static void pump(void) { MSG q; while (PeekMessageA(&q, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&q); }
static void change(IDirect3DDevice9 *D, int w, int h, int bits, int all)
{
    IDirect3DSurface9 *b = NULL; D3DLOCKED_RECT lr; int i, x, y;
    if (D->lpVtbl->GetBackBuffer(D, 0, 0, D3DBACKBUFFER_TYPE_MONO, &b) || b->lpVtbl->LockRect(b, &lr, NULL, 0)) { fprintf(f, "  the back buffer cannot be locked\n"); return; }
    for (i = all ? -1 : 0; i < 3; i++) {
        int x0 = rnd(w), y0 = rnd(h), x1 = x0 + 1 + rnd(60), y1 = y0 + 1 + rnd(40); DWORD c = (DWORD)rnd(256) << 16 | (DWORD)rnd(256) << 8 | (DWORD)rnd(256);
        if (i < 0) { x0 = y0 = 0; x1 = w; y1 = h; }
        for (y = y0; y < y1 && y < h; y++) for (x = x0; x < x1 && x < w; x++) {
            DWORD v = i < 0 ? ((DWORD)(x * 255 / w) << 16 | (DWORD)(y * 255 / h) << 8 | (DWORD)((x + y) & 255)) : c;
            if (bits == 32) ((DWORD *)((BYTE *)lr.pBits + y * lr.Pitch))[x] = v; else ((WORD *)((BYTE *)lr.pBits + y * lr.Pitch))[x] = (WORD)(((v >> 8) & 0xF800) | ((v >> 5) & 0x7E0) | ((v >> 3) & 0x1F));
        }
    }
    b->lpVtbl->UnlockRect(b); b->lpVtbl->Release(b);
}
static BYTE *grab(HWND w, int cw, int ch)
{
    BITMAPINFO bi; HDC dc = GetDC(w), m = CreateCompatibleDC(dc); HBITMAP b = CreateCompatibleBitmap(dc, cw, ch), o = (HBITMAP)SelectObject(m, b); BYTE *p = (BYTE *)GlobalAlloc(GPTR, ((cw * 3 + 3) & ~3) * ch);
    BitBlt(m, 0, 0, cw, ch, dc, 0, 0, SRCCOPY); SelectObject(m, o);
    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = 40; bi.bmiHeader.biWidth = cw; bi.bmiHeader.biHeight = ch; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 24;
    if (!GetDIBits(m, b, 0, ch, p, &bi, DIB_RGB_COLORS)) fprintf(f, "  GetDIBits failed\n");
    DeleteObject(b); DeleteDC(m); ReleaseDC(w, dc);
    return p;
}
static void save(const char *dir, int n, const BYTE *p, int w, int h)
{
    char q[300]; FILE *o; BITMAPFILEHEADER bf; BITMAPINFOHEADER bi; DWORD z = ((w * 3 + 3) & ~3) * h;
    sprintf(q, "%s\\SH%02d.BMP", dir, n); o = fopen(q, "wb"); if (!o) return;
    memset(&bf, 0, sizeof bf); bf.bfType = 0x4D42; bf.bfOffBits = 54; bf.bfSize = 54 + z; memset(&bi, 0, sizeof bi); bi.biSize = 40; bi.biWidth = w; bi.biHeight = h; bi.biPlanes = 1; bi.biBitCount = 24;
    fwrite(&bf, 14, 1, o); fwrite(&bi, 40, 1, o); fwrite(p, z, 1, o); fclose(o);
}
int main(int ac, char **av)
{
    static const struct { int w, h, bits, cw, ch; } T[] = { { 320, 240, 32, 320, 240 }, { 317, 201, 32, 317, 201 }, { 160, 120, 32, 480, 360 }, { 320, 240, 16, 320, 240 }, { 320, 200, 16, 640, 400 }, { 400, 300, 32, 320, 240 }, { 320, 240, 32, 500, 333 } };
    WNDCLASSA wc; HMODULE m; IDirect3D9 *(WINAPI *mk)(UINT); IDirect3D9 *d; int i, k, bad = 0; char p[300];
    if (ac < 2) return 1;
    sprintf(p, "%s\\SHWTEST.TXT", av[1]); f = fopen(p, "w"); if (!f) return 2;
    m = LoadLibraryA(ac > 2 ? av[2] : "REXDX.DLL"); mk = m ? (IDirect3D9 *(WINAPI *)(UINT))GetProcAddress(m, "Direct3DCreate9") : NULL; if (!mk) { fprintf(f, "no Direct3DCreate9\n"); return 3; }
    memset(&wc, 0, sizeof wc); wc.lpfnWndProc = wp; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = "RexSh"; RegisterClassA(&wc);
    d = mk(32); if (!d) return 4;
    for (i = 0; i < (int)(sizeof T / sizeof T[0]); i++) {
        BYTE *g[2]; DWORD ms = 0; int turn, n = ((T[i].cw * 3 + 3) & ~3) * T[i].ch, j, diff = 0, fx = -1, fy = -1;
        for (turn = 0; turn < 2; turn++) {
            D3DPRESENT_PARAMETERS pp; IDirect3DDevice9 *D = NULL; HRESULT h; DWORD t; HWND w = CreateWindowExA(0, "RexSh", "SHWTEST", WS_POPUP | WS_VISIBLE, 0, 0, T[i].cw, T[i].ch, NULL, NULL, wc.hInstance, NULL);
            memset(&pp, 0, sizeof pp); pp.Windowed = TRUE; pp.SwapEffect = D3DSWAPEFFECT_COPY; pp.BackBufferFormat = T[i].bits == 32 ? D3DFMT_X8R8G8B8 : D3DFMT_R5G6B5; pp.BackBufferWidth = T[i].w; pp.BackBufferHeight = T[i].h; pp.BackBufferCount = 1; pp.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE; pp.Flags = D3DPRESENTFLAG_LOCKABLE_BACKBUFFER;
            h = d->lpVtbl->CreateDevice(d, 0, D3DDEVTYPE_HAL, w, D3DCREATE_SOFTWARE_VERTEXPROCESSING, &pp, &D); if (h) { fprintf(f, "%d: CreateDevice %08lx\n", i, h); g[turn] = NULL; DestroyWindow(w); continue; }
            pump(); g_rnd = 99 + i; t = GetTickCount();
            for (k = 0; k < 40; k++) { change(D, T[i].w, T[i].h, T[i].bits, k == 0); if (!turn || k == 39) D->lpVtbl->Present(D, NULL, NULL, NULL, NULL); }
            if (!turn) ms = GetTickCount() - t;
            GdiFlush(); g[turn] = grab(w, T[i].cw, T[i].ch); D->lpVtbl->Release(D); DestroyWindow(w); pump();
        }
        if (!g[0] || !g[1]) continue;
        for (j = 0; j < n; j++) if (g[0][j] != g[1][j]) { if (!diff) { fx = j % ((T[i].cw * 3 + 3) & ~3) / 3; fy = T[i].ch - 1 - j / ((T[i].cw * 3 + 3) & ~3); } diff++; }
        fprintf(f, "%d: %dx%d %d bits in %dx%d: 40 frames in %lu ms, %d bytes differ", i, T[i].w, T[i].h, T[i].bits, T[i].cw, T[i].ch, ms, diff); if (diff) fprintf(f, " (first at %d,%d)", fx, fy); fprintf(f, "\n"); fflush(f);
        bad += diff != 0; save(av[1], i, g[0], T[i].cw, T[i].ch); GlobalFree(g[0]); GlobalFree(g[1]);
    }
    fprintf(f, "%s\n", bad ? "DIFFERENCES" : "all equal"); fclose(f);
    return bad;
}
