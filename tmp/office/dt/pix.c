#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef HBITMAP (WINAPI *CDS)(HDC, const BITMAPINFO *, UINT, void **, HANDLE, DWORD);
typedef HGDIOBJ (WINAPI *SEL)(HDC, HGDIOBJ);
typedef BOOL (WINAPI *AB)(HDC, int, int, int, int, HDC, int, int, int, int, DWORD);
static unsigned long sd = 4711; static int rnd(int n) { sd = sd * 1103515245UL + 12345UL; return (int)((sd >> 16) % (unsigned)n); }
static const DWORD tab4[16] = { 0, 0x800000, 0x008000, 0x808000, 0x000080, 0x800080, 0x008080, 0x808080, 0xC0C0C0, 0xFF0000, 0x00FF00, 0xFFFF00, 0x0000FF, 0xFF00FF, 0x00FFFF, 0xFFFFFF };
int main(int c, char **v)
{
    HMODULE g = LoadLibraryA("GDI32.DLL"), m = LoadLibraryA("MSIMG32.DLL"), x = LoadLibraryA("REXSHIM.DLL"); int k, i, j; struct { BITMAPINFOHEADER h; RGBQUAD q[256]; } bi; HDC s = GetDC(NULL), d[2], q[2]; BYTE *db[2]; DWORD *sb[2]; AB ab[2]; int bad = 0;
    for (k = 0; k < 2; k++) {
        CDS cds = (CDS)GetProcAddress(k ? x : g, "CreateDIBSection"); SEL sel = (SEL)GetProcAddress(k ? x : g, "SelectObject"); ab[k] = (AB)GetProcAddress(k ? x : m, "AlphaBlend");
        memset(&bi, 0, sizeof bi); bi.h.biSize = 40; bi.h.biWidth = 64; bi.h.biHeight = -64; bi.h.biPlanes = 1; bi.h.biBitCount = 4; memcpy(bi.q, tab4, sizeof tab4);
        d[k] = CreateCompatibleDC(s); q[k] = CreateCompatibleDC(s); sel(d[k], cds(s, (BITMAPINFO *)&bi, 0, (void **)&db[k], NULL, 0)); bi.h.biBitCount = 32; sel(q[k], cds(s, (BITMAPINFO *)&bi, 0, (void **)&sb[k], NULL, 0));
    }
    for (j = 0; j < 20; j++) {
        BYTE old[32 * 64]; DWORD bf = 0x01000000UL | (DWORD)(j & 1 ? rnd(256) : 255) << 16;
        for (i = 0; i < 32 * 64; i++) old[i] = db[0][i] = db[1][i] = (BYTE)rnd(256);
        for (i = 0; i < 64 * 64; i++) { DWORD a = rnd(256), p = (a << 24) | ((DWORD)(rnd(256) * a / 255) << 16) | ((DWORD)(rnd(256) * a / 255) << 8) | (rnd(256) * a / 255); sb[0][i] = sb[1][i] = p; }
        ab[0](d[0], 0, 0, 64, 64, q[0], 0, 0, 64, 64, bf); GdiFlush(); ab[1](d[1], 0, 0, 64, 64, q[1], 0, 0, 64, 64, bf);
        for (i = 0; i < 64 * 64; i++) { int a = i & 1 ? db[0][i / 2] & 15 : db[0][i / 2] >> 4, b = i & 1 ? db[1][i / 2] & 15 : db[1][i / 2] >> 4, o = i & 1 ? old[i / 2] & 15 : old[i / 2] >> 4; if (a != b && bad++ < 14) printf("blend %08lx pixel %08lx on %06lx: GDI %06lx, REXSHIM %06lx\n", bf, sb[0][i], tab4[o], tab4[a], tab4[b]); }
    }
    printf("%d of %d differ\n", bad, 20 * 64 * 64);
    return 0;
}
