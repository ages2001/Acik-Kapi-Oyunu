/*
 * picdib.c - the header GetDIBits gives for a DIB section (biBitCount 0, no bits), and the
 *            section's own memory drawn with it, as Mozilla's set-ups do with their pictures
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * PICDIB OUT.TXT [FILE.BMP [SECONDS]]: sections of 1 to 32 bits, then the picture of
 * OleLoadPicturePath (IPicture::get_Handle).  The header has to describe the memory.
 */
#include <windows.h>
#include <stdio.h>
static FILE *o; static int bad; static HBITMAP show[8]; static int ns;
typedef HRESULT (WINAPI *OLP)(LPCWSTR, void *, DWORD, COLORREF, const GUID *, void **);
static const GUID IPic = { 0x7BF80980, 0xBF32, 0x101A, { 0x8B, 0xBB, 0x00, 0xAA, 0x00, 0x30, 0x0C, 0xAB } };
static void hd(const char *t, int r, const BITMAPINFOHEADER *h) { const DWORD *m = (const DWORD *)((const BYTE *)h + 40); fprintf(o, "  %s %d: %ld x %ld, %u planes, %u bits, compression %lu, size %lu, used %lu, then %08lX %08lX %08lX\n", t, r, h->biWidth, h->biHeight, h->biPlanes, h->biBitCount, h->biCompression, h->biSizeImage, h->biClrUsed, m[0], m[1], m[2]); }
static void one(const char *t, HBITMAP h, int want)          /* want: bits of the memory, 0 = as GetObject says */
{
    static DWORD mem[1100 / 4]; BITMAP b; BITMAPINFOHEADER *i = (BITMAPINFOHEADER *)mem; HDC s = GetDC(NULL), d = CreateCompatibleDC(s); HBITMAP n; HGDIOBJ old; int r, ok, w = 150, hh = 195; COLORREF a1, a2, b1, b2;
    memset(mem, 0, sizeof mem); memset(&b, 0, sizeof b); GetObjectA(h, sizeof b, &b); fprintf(o, "%s: GetObject %ld x %ld, %ld bytes a line, %u planes, %u bits, memory %s\n", t, b.bmWidth, b.bmHeight, b.bmWidthBytes, b.bmPlanes, b.bmBitsPixel, b.bmBits ? "there" : "none");
    memcpy(mem, &b, sizeof b); i->biSize = 40; i->biPlanes = 0; i->biBitCount = 0;                        /* (the rest stays as GetObject left it: so the set-up does) */
    r = GetDIBits(d, h, 0, 0, NULL, (BITMAPINFO *)i, 0); hd("first call ", r, i); r = GetDIBits(d, h, 0, 0, NULL, (BITMAPINFO *)i, 0); hd("second call", r, i);
    ok = b.bmBits && i->biBitCount == b.bmBitsPixel && i->biPlanes == 1 && (((i->biWidth * i->biBitCount + 31) & ~31L) >> 3) == ((b.bmWidthBytes + 3) & ~3L); if (want && b.bmBitsPixel != want) ok = 0;
    n = CreateCompatibleBitmap(s, w, hh); old = SelectObject(d, n); PatBlt(d, 0, 0, w, hh, WHITENESS); SetStretchBltMode(d, 4 /* HALFTONE */);
    if (b.bmBits) { r = StretchDIBits(d, 0, 0, w, hh, 0, 0, b.bmWidth, b.bmHeight, b.bmBits, (BITMAPINFO *)i, 0, SRCCOPY); a1 = GetPixel(d, 2, 2); b1 = GetPixel(d, w - 3, hh - 3); }
    else r = -1, a1 = b1 = 0;
    if (want) {      /* the test section: left upper corner red, the rest blue */
        a2 = RGB(255, 0, 0); b2 = RGB(0, 0, 255); if (want == 1) a2 = 0, b2 = 0xFFFFFF; if ((a1 ^ a2) & 0xF0F0F0 || (b1 ^ b2) & 0xF0F0F0) ok = 0;      /* (2000 makes F7 of 31 of 31) */ fprintf(o, "  drawn %d: corner %06lX (wanted %06lX), other end %06lX (wanted %06lX)", r, a1, a2, b1, b2);
    } else {         /* a picture: what the system draws of it (BitBlt) and what comes of its memory, upper and lower half */
        HDC e = CreateCompatibleDC(s); HGDIOBJ eo = SelectObject(e, h); int x, y, same = 0, turned = 0; HDC f = CreateCompatibleDC(s); HBITMAP fb = CreateCompatibleBitmap(s, w, hh); HGDIOBJ fo = SelectObject(f, fb); SetStretchBltMode(f, 4);
        StretchBlt(f, 0, 0, w, hh, e, 0, 0, b.bmWidth, b.bmHeight, SRCCOPY);
        for (y = 4; y < hh; y += 8) for (x = 4; x < w; x += 8) { COLORREF q = GetPixel(d, x, y); same += q == GetPixel(f, x, y); turned += q == GetPixel(f, x, hh - 1 - y); }
        fprintf(o, "  drawn %d, points as the system draws it %d, upside down %d", r, same, turned); if (b.bmBits && turned > same) ok = 0;
        SelectObject(e, eo); SelectObject(f, fo); DeleteObject(fb); DeleteDC(e); DeleteDC(f);
    }
    fprintf(o, "  %s\n", ok ? "ok" : "WRONG"); bad += !ok; fflush(o); SelectObject(d, old); DeleteDC(d); ReleaseDC(NULL, s); if (ns < 8) show[ns++] = n;
}
static void sect(int bits, int comp)
{
    typedef HBITMAP (WINAPI *C)(HDC, const BITMAPINFO *, UINT, void **, HANDLE, DWORD); C c = (C)GetProcAddress(GetModuleHandleA("GDI32.DLL"), "CreateDIBSection"); static DWORD mem[300]; BITMAPINFOHEADER *h = (BITMAPINFOHEADER *)mem; DWORD *q = mem + 10; BYTE *p; int x, y, st; HBITMAP b; HDC d; char t[60];
    if (!c) return;
    memset(mem, 0, sizeof mem); h->biSize = 40; h->biWidth = 102; h->biHeight = 64; h->biPlanes = 1; h->biBitCount = (WORD)bits; h->biCompression = comp;
    if (comp) { q[0] = 0xF800; q[1] = 0x7E0; q[2] = 0x1F; if (bits == 32) q[0] = 0xFF0000, q[1] = 0xFF00, q[2] = 0xFF; } else if (bits == 1) q[1] = 0xFFFFFF; else if (bits <= 8) { q[1] = 0xFF0000; q[2] = 0xFF; }
    d = GetDC(NULL); b = c(d, (BITMAPINFO *)h, 0, (void **)&p, NULL, 0); ReleaseDC(NULL, d); sprintf(t, "section, %d bits%s", bits, comp ? ", masks" : ""); if (!b) { fprintf(o, "%s: none, error %lu\n", t, GetLastError()); bad++; return; }
    st = ((102 * bits + 31) & ~31) >> 3;
    for (y = 0; y < 64; y++) for (x = 0; x < 102; x++) { int red = y >= 32 && x < 51; BYTE *l = p + y * st;
        if (bits == 1) { if (!red) l[x >> 3] |= (BYTE)(0x80 >> (x & 7)); } else if (bits == 4) l[x >> 1] |= (BYTE)((red ? 1 : 2) << (x & 1 ? 0 : 4)); else if (bits == 8) l[x] = (BYTE)(red ? 1 : 2);
        else if (bits == 16) ((WORD *)l)[x] = (WORD)(red ? (comp ? 0xF800 : 0x7C00) : 0x1F); else { l += x * bits / 8; l[0] = (BYTE)(red ? 0 : 255); l[1] = 0; l[2] = (BYTE)(red ? 255 : 0); } }
    one(t, b, bits); DeleteObject(b);
}
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_PAINT) { PAINTSTRUCT ps; HDC d = BeginPaint(h, &ps), c = CreateCompatibleDC(d); int k; for (k = 0; k < ns; k++) { HGDIOBJ s = SelectObject(c, show[k]); BitBlt(d, k % 4 * 156, k / 4 * 200, 150, 195, c, 0, 0, SRCCOPY); SelectObject(c, s); } DeleteDC(c); EndPaint(h, &ps); return 0; }
    if (m == WM_TIMER || m == WM_KEYDOWN) { PostQuitMessage(0); return 0; }
    return DefWindowProcA(h, m, w, l);
}
int main(int c, char **v)
{
    WNDCLASSA k; HWND h; MSG g;
    if (c < 2 || !(o = fopen(v[1], "w"))) return 2;
    sect(1, 0); sect(4, 0); sect(8, 0); sect(16, 0); sect(16, 3); sect(24, 0); sect(32, 0);
    if (c > 2) {
        HMODULE m = LoadLibraryA("OLEAUT32.DLL"), ol = LoadLibraryA("OLE32.DLL"); OLP f = m ? (OLP)GetProcAddress(m, "OleLoadPicturePath") : NULL; FARPROC ci = ol ? GetProcAddress(ol, "CoInitialize") : NULL; WCHAR w[260]; void **pic = NULL; HRESULT r; UINT hb = 0;
        if (ci) ((HRESULT (WINAPI *)(void *))ci)(NULL);
        MultiByteToWideChar(CP_ACP, 0, v[2], -1, w, 260); r = f ? f(w, NULL, 0, 0, &IPic, (void **)&pic) : E_NOTIMPL; fprintf(o, "OleLoadPicturePath %08lX\n", (long)r);
        if (r >= 0 && pic) { r = ((HRESULT (WINAPI *)(void *, UINT *))((void **)*pic)[3])(pic, &hb); fprintf(o, "get_Handle %08lX\n", (long)r); one("the picture", (HBITMAP)hb, 0); } else bad++;
    }
    fprintf(o, "%d wrong\n", bad); fclose(o);
    memset(&k, 0, sizeof k); k.lpfnWndProc = wp; k.hInstance = GetModuleHandleA(NULL); k.lpszClassName = "picdib"; k.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH); RegisterClassA(&k);
    h = CreateWindowA("picdib", "PICDIB", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 636, 430, NULL, NULL, k.hInstance, NULL); SetTimer(h, 1, (c > 3 ? atoi(v[3]) : 4) * 1000, NULL); while (GetMessageA(&g, NULL, 0, 0) > 0) DispatchMessageA(&g);
    return bad != 0;
}
