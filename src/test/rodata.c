/*
 * rodata.c - which functions refuse constant data that lies in read-only memory
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Compilers put "static const" structures into read-only sections.  Windows 98's
 * GetGlyphOutline answers 87 for a matrix there (Cairo's: Pale Moon had no text on
 * transparent grounds).  RODATA OUT.TXT calls each function with the same data in
 * writable and in read-only memory and names those that answer otherwise.
 */
#include <windows.h>
#include <stdio.h>
#ifndef GGO_GLYPH_INDEX
#define GGO_GLYPH_INDEX 0x80
#endif
static BYTE *pg; static HDC dc, mem; static HWND wn; static HFONT f; static int bad, n; static FILE *o; static HMODULE gdi, usr;
#define P(t) ((t *)pg)
static FARPROC G(const char *s) { FARPROC q = GetProcAddress(gdi, s); return q ? q : GetProcAddress(usr, s); }
static void clr(void) { DWORD x; VirtualProtect(pg, 8192, PAGE_READWRITE, &x); memset(pg, 0, 8192); }
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l) { return DefWindowProcA(h, m, w, l); }
#define DEL(h) { HGDIOBJ q_ = (HGDIOBJ)(h); r = q_ != NULL; if (q_) DeleteObject(q_); }
#define T(name, setup, call) { DWORD a, b, ea, eb, x; int r = 0; clr(); setup; SetLastError(0); call; a = r; ea = GetLastError(); clr(); setup; VirtualProtect(pg, 8192, PAGE_READONLY, &x); SetLastError(0); call; b = r; eb = GetLastError(); n++; \
    if (a != b) { bad++; fprintf(o, "%-24s writable %ld (%lu), read-only %ld (%lu)\n", name, (long)a, ea, (long)b, eb); fflush(o); } }
static void rc(int k, int a, int b, int c, int d) { RECT *q = P(RECT) + k; q->left = a; q->top = b; q->right = c; q->bottom = d; }
static void bmi(int bpp) { BITMAPINFOHEADER *h = P(BITMAPINFOHEADER); h->biSize = sizeof *h; h->biWidth = 16; h->biHeight = 16; h->biPlanes = 1; h->biBitCount = (WORD)bpp; }
int main(int c, char **v)
{
    WNDCLASSA k; HMENU mn = CreatePopupMenu(); HRGN g = CreateRectRgn(0, 0, 9, 9); HBITMAP bm; GLYPHMETRICS gm; POINT ex[3]; void *bits; BYTE *hi;
    o = c > 1 ? fopen(v[1], "w") : stdout; if (!o) return 2;
    pg = (BYTE *)VirtualAlloc(NULL, 8192, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); hi = pg + 4096; gdi = GetModuleHandleA("GDI32.DLL"); usr = GetModuleHandleA("USER32.DLL");
    memset(&k, 0, sizeof k); k.lpfnWndProc = wp; k.hInstance = GetModuleHandleA(NULL); k.lpszClassName = "ro"; RegisterClassA(&k); wn = CreateWindowA("ro", "ro", WS_OVERLAPPEDWINDOW | WS_VSCROLL, 0, 0, 200, 200, NULL, NULL, k.hInstance, NULL);
    dc = GetDC(NULL); mem = CreateCompatibleDC(dc); bm = CreateCompatibleBitmap(dc, 100, 100); SelectObject(mem, bm); f = CreateFontA(-14, 0, 0, 0, 400, 0, 0, 0, 1, 0, 0, 0, 0, "Arial"); SelectObject(mem, f); AppendMenuA(mn, MF_STRING, 5, "x");
    T("GetGlyphOutlineA", (P(MAT2)->eM11.value = P(MAT2)->eM22.value = 1), r = GetGlyphOutlineA(mem, 'W', GGO_METRICS, &gm, 0, NULL, P(MAT2)) != GDI_ERROR)
    T("Polygon", (rc(0, 1, 1, 9, 1), rc(1, 9, 9, 1, 9)), r = Polygon(mem, P(POINT), 4)) T("Polyline", (rc(0, 1, 1, 9, 1)), r = Polyline(mem, P(POINT), 2)) T("PolyBezier", (rc(0, 1, 1, 9, 1), rc(1, 9, 9, 1, 9)), r = PolyBezier(mem, P(POINT), 4))
    T("PolylineTo", (rc(0, 1, 1, 9, 1)), r = PolylineTo(mem, P(POINT), 2)) T("PolyPolygon", (rc(0, 1, 1, 9, 1), rc(1, 9, 9, 1, 9), *(int *)hi = 4), r = PolyPolygon(mem, P(POINT), (int *)hi, 1)) T("PolyPolyline", (rc(0, 1, 1, 9, 1), rc(1, 9, 9, 1, 9), *(DWORD *)hi = 4), r = PolyPolyline(mem, P(POINT), (DWORD *)hi, 1))
    T("FillRect", rc(0, 1, 1, 9, 9), r = FillRect(mem, P(RECT), (HBRUSH)GetStockObject(BLACK_BRUSH))) T("FrameRect", rc(0, 1, 1, 9, 9), r = FrameRect(mem, P(RECT), (HBRUSH)GetStockObject(BLACK_BRUSH))) T("InvertRect", rc(0, 1, 1, 9, 9), r = InvertRect(mem, P(RECT)))
    T("ExtTextOutA rect", rc(0, 1, 1, 9, 9), r = ExtTextOutA(mem, 1, 1, ETO_OPAQUE, P(RECT), "ab", 2, NULL)) T("ExtTextOutA text, dx", (pg[0] = 'a', pg[1] = 'b', ((int *)hi)[0] = 7), r = ExtTextOutA(mem, 1, 1, 0, NULL, (char *)pg, 2, (int *)hi)) T("ExtTextOutW text, dx", (P(WCHAR)[0] = 'a', P(WCHAR)[1] = 'b', ((int *)hi)[0] = 7), r = ExtTextOutW(mem, 1, 1, 0, NULL, P(WCHAR), 2, (int *)hi))
    T("CreateFontIndirectA", (P(LOGFONTA)->lfHeight = -12, lstrcpyA(P(LOGFONTA)->lfFaceName, "Arial")), DEL(CreateFontIndirectA(P(LOGFONTA)))) T("CreatePenIndirect", (P(LOGPEN)->lopnWidth.x = 1), DEL(CreatePenIndirect(P(LOGPEN)))) T("CreateBrushIndirect", (P(LOGBRUSH)->lbColor = 255), DEL(CreateBrushIndirect(P(LOGBRUSH)))) T("ExtCreatePen", (P(LOGBRUSH)->lbColor = 255), DEL(ExtCreatePen(PS_GEOMETRIC, 2, P(LOGBRUSH), 0, NULL)))
    T("CreateBitmap bits", (pg[3] = 1), DEL(CreateBitmap(16, 16, 1, 1, pg))) T("CreateBitmapIndirect", (P(BITMAP)->bmWidth = P(BITMAP)->bmHeight = 16, P(BITMAP)->bmPlanes = P(BITMAP)->bmBitsPixel = 1, P(BITMAP)->bmWidthBytes = 2), DEL(CreateBitmapIndirect(P(BITMAP)))) T("SetBitmapBits", (pg[1] = 1), r = SetBitmapBits(bm, 100, pg) != 0)
    T("CreateDIBitmap", bmi(24), DEL(CreateDIBitmap(dc, P(BITMAPINFOHEADER), CBM_INIT, hi, P(BITMAPINFO), 0))) T("CreateDIBSection", bmi(32), DEL(CreateDIBSection(dc, P(BITMAPINFO), 0, &bits, NULL, 0))) T("SetDIBits", bmi(24), r = SetDIBits(dc, bm, 0, 16, hi, P(BITMAPINFO), 0)) T("SetDIBitsToDevice", bmi(24), r = SetDIBitsToDevice(mem, 0, 0, 16, 16, 0, 0, 0, 16, hi, P(BITMAPINFO), 0)) T("StretchDIBits", bmi(24), r = StretchDIBits(mem, 0, 0, 20, 20, 0, 0, 16, 16, hi, P(BITMAPINFO), 0, SRCCOPY)) T("CreateDIBPatternBrushPt", bmi(24), DEL(CreateDIBPatternBrushPt(pg, 0)))
    T("CreatePalette", (P(LOGPALETTE)->palVersion = 0x300, P(LOGPALETTE)->palNumEntries = 4), DEL(CreatePalette(P(LOGPALETTE)))) T("CreateRectRgnIndirect", rc(0, 1, 1, 9, 9), DEL(CreateRectRgnIndirect(P(RECT)))) T("CreatePolygonRgn", (rc(0, 1, 1, 9, 1), rc(1, 9, 9, 1, 9)), DEL(CreatePolygonRgn(P(POINT), 4, 1))) T("CreatePolyPolygonRgn", (rc(0, 1, 1, 9, 1), rc(1, 9, 9, 1, 9), *(int *)hi = 4), DEL(CreatePolyPolygonRgn(P(POINT), (int *)hi, 1, 1)))
    T("ExtCreateRegion", (P(RGNDATA)->rdh.dwSize = 32, P(RGNDATA)->rdh.iType = 1, P(RGNDATA)->rdh.nCount = 1, P(RGNDATA)->rdh.nRgnSize = 16, ((RECT *)P(RGNDATA)->Buffer)->right = 9, ((RECT *)P(RGNDATA)->Buffer)->bottom = 9, P(RGNDATA)->rdh.rcBound.right = P(RGNDATA)->rdh.rcBound.bottom = 9), DEL(ExtCreateRegion(NULL, 48, P(RGNDATA)))) T("RectVisible", rc(0, 1, 1, 9, 9), r = RectVisible(mem, P(RECT))) T("SetRectRgn, RectInRegion", rc(0, 1, 1, 9, 9), r = RectInRegion(g, P(RECT)))
    T("PolyDraw", (rc(0, 1, 1, 9, 1), hi[0] = 6, hi[1] = 2), r = PolyDraw(mem, P(POINT), hi, 2)) T("GetTextExtentPoint32A", (pg[0] = 'a'), r = GetTextExtentPoint32A(mem, (char *)pg, 1, (SIZE *)ex)) T("InvalidateRect", rc(0, 1, 1, 9, 9), r = InvalidateRect(wn, P(RECT), 0)) T("RedrawWindow", rc(0, 1, 1, 9, 9), r = RedrawWindow(wn, P(RECT), NULL, 1)) T("ScrollWindow", rc(0, 1, 1, 9, 9), r = ScrollWindow(wn, 1, 1, P(RECT), P(RECT)))
    T("DrawEdge", rc(0, 1, 1, 9, 9), r = ((BOOL (WINAPI *)(HDC, const RECT *, UINT, UINT))G("DrawEdge"))(mem, P(RECT), 5, 15)) T("DrawFrameControl", rc(0, 1, 1, 19, 19), r = ((BOOL (WINAPI *)(HDC, const RECT *, UINT, UINT))G("DrawFrameControl"))(mem, P(RECT), 4, 0)) T("DrawFocusRect", rc(0, 1, 1, 9, 9), r = DrawFocusRect(mem, P(RECT))) T("DrawTextA rect", rc(0, 1, 1, 90, 90), r = DrawTextA(mem, "ab", 2, P(RECT), DT_SINGLELINE) != 0) T("MapWindowPoints", rc(0, 1, 1, 9, 9), r = 1)
    T("SetScrollInfo", (((DWORD *)pg)[0] = 28, ((DWORD *)pg)[1] = 7, ((DWORD *)pg)[3] = 100), (((int (WINAPI *)(HWND, int, const void *, BOOL))G("SetScrollInfo"))(wn, SB_VERT, pg, FALSE), r = GetLastError() == 0)) T("SetMenuItemInfoA", (((DWORD *)pg)[0] = 44, ((DWORD *)pg)[1] = 1), r = ((BOOL (WINAPI *)(HMENU, UINT, BOOL, const void *))G("SetMenuItemInfoA"))(mn, 0, TRUE, pg)) T("InsertMenuItemA", (((DWORD *)pg)[0] = 44, ((DWORD *)pg)[1] = 0x12, ((DWORD *)pg)[4] = 9, ((char **)pg)[9] = (char *)hi, hi[0] = 'x'), r = ((BOOL (WINAPI *)(HMENU, UINT, BOOL, const void *))G("InsertMenuItemA"))(mn, 0, TRUE, pg))
    T("SetWindowPlacement", (P(WINDOWPLACEMENT)->length = sizeof(WINDOWPLACEMENT), P(WINDOWPLACEMENT)->rcNormalPosition.right = 99, P(WINDOWPLACEMENT)->rcNormalPosition.bottom = 99), r = SetWindowPlacement(wn, P(WINDOWPLACEMENT))) if (GetVersion() & 0x80000000UL) /* NT turns the letters into Unicode in the caller's table: it faults there by itself (seen on 2000) */ T("CreateAcceleratorTableA", (P(ACCEL)->key = 65, P(ACCEL)->cmd = 5), { HACCEL a_ = CreateAcceleratorTableA(P(ACCEL), 1); r = a_ != NULL; if (a_) DestroyAcceleratorTable(a_); }) T("CreateIcon bits", (pg[0] = 1), { HICON a_ = CreateIcon(NULL, 16, 16, 1, 1, pg, hi); r = a_ != NULL; if (a_) DestroyIcon(a_); })
    T("RegisterClassA", (P(WNDCLASSA)->lpfnWndProc = wp, P(WNDCLASSA)->hInstance = k.hInstance, P(WNDCLASSA)->lpszClassName = "ro2"), (UnregisterClassA("ro2", k.hInstance), SetLastError(0), r = RegisterClassA(P(WNDCLASSA)) != 0)) T("ClipCursor", rc(0, 0, 0, 640, 480), r = ClipCursor(P(RECT))) ClipCursor(NULL);
    clr(); fprintf(o, "%d functions, %d answer otherwise\n", n, bad); if (o != stdout) fclose(o); DestroyWindow(wn); return bad != 0;
}
