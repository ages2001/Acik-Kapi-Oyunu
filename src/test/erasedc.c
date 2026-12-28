/*
 * erasedc.c - a control has its parent paint the background into a memory DC first (rounded buttons of today's programs)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The control's bitmap is 32 bits deep (CreateDIBSection), the window origin moved, the message sent with SendMessage, as
 * the updater of Google Chrome does it.  Windows NT 3.1 gives a dialog (and a window of the other character set) another
 * DC than the one that was sent, and REXSHIM's DIB sections are known by theirs.  Run it through REXLDR.
 */
#include <windows.h>
#include <stdio.h>
static int bad, way; static HWND top, kid; static HBITMAP pic; static HDC sent; static int other; static DWORD *bits, *pb;
static HBITMAP sec(HDC dc, int w, int h, DWORD **b)
{
    typedef HBITMAP (WINAPI *P)(HDC, const BITMAPINFO *, UINT, void **, HANDLE, DWORD); P f = (P)GetProcAddress(GetModuleHandleA("GDI32.DLL"), "CreateDIBSection"); BITMAPINFO i;
    memset(&i, 0, sizeof i); i.bmiHeader.biSize = 40; i.bmiHeader.biWidth = w; i.bmiHeader.biHeight = -h; i.bmiHeader.biPlanes = 1; i.bmiHeader.biBitCount = 32; return f ? f(dc, &i, 0, (void **)b, NULL, 0) : NULL;
}
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (h == top && m == WM_ERASEBKGND) {
        if (sent && (HDC)w != sent) other++;
        if (!(way & 1)) { HDC p = CreateCompatibleDC((HDC)w); HGDIOBJ o = SelectObject(p, pic); BitBlt((HDC)w, 0, 0, 300, 200, p, 0, 0, SRCCOPY); SelectObject(p, o); DeleteDC(p); }
        else { RECT r; HBRUSH b = CreateSolidBrush(RGB(0xF2, 0xF4, 0xF6)); SetRect(&r, 0, 0, 300, 200); FillRect((HDC)w, &r, b); DeleteObject(b); }
        return 1;
    }
    return DefWindowProcA(h, m, w, l);
}
static BOOL CALLBACK dp(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_ERASEBKGND && h == top) return (BOOL)wp(h, m, w, l); return m == WM_INITDIALOG; }
static void is(const char *t, DWORD c, DWORD want) { c &= 0xFFFFFF; if (c != want) bad++; printf("  %-60s %06lx  %s\n", t, c, c == want ? "right" : "WRONG"); fflush(stdout); }
int main(void)
{
    WNDCLASSA c; HDC dc, m; HBITMAP b; HGDIOBJ o; POINT p, q; int i; static const char *const n[] = { "the parent copies a picture", "the parent fills" };
    memset(&c, 0, sizeof c); c.lpfnWndProc = wp; c.hInstance = GetModuleHandleA(NULL); c.lpszClassName = "RexEraseDc"; RegisterClassA(&c);
    dc = GetDC(NULL); pic = sec(dc, 300, 200, &pb); if (!pic) { printf("no CreateDIBSection\n"); return 1; }
    for (i = 0; i < 300 * 200; i++) pb[i] = 0xF2F4F6UL + (i / 300 >= 100 ? 0x010101UL : 0);
    top = CreateWindowA("RexEraseDc", "erasedc", WS_POPUP | WS_VISIBLE, 10, 10, 300, 200, NULL, NULL, c.hInstance, NULL); kid = CreateWindowA("RexEraseDc", "", WS_CHILD | WS_VISIBLE, 40, 90, 60, 20, top, NULL, c.hInstance, NULL);
    for (way = 0; way < 2; way++) {
        printf("%s\n", n[way]); m = CreateCompatibleDC(dc); b = sec(dc, 60, 20, &bits); o = SelectObject(m, b); p.x = p.y = 0; MapWindowPoints(kid, top, &p, 1);
        OffsetWindowOrgEx(m, p.x, p.y, &q); sent = m; other = 0; SendMessageA(top, WM_ERASEBKGND, (WPARAM)m, 0); SendMessageW(top, WM_ERASEBKGND, (WPARAM)m, 0); sent = NULL; is("other DCs that arrived", other, 0); SetWindowOrgEx(m, q.x, q.y, NULL); GdiFlush();
        is("in the bits, first line", bits[5], 0xF2F4F6UL); is("... last line", bits[19 * 60 + 59], way ? 0xF2F4F6UL : 0xF3F5F7UL);
        i = GetPixel(m, 5, 5); is("GetPixel", (DWORD)i, RGB(0xF2, 0xF4, 0xF6)); SelectObject(m, o); DeleteObject(b); DeleteDC(m);
    }
    /* the way of Google's updater: a dialog, a bitmap like the screen, SendMessageW */
    {   static WORD t[60]; DLGTEMPLATE *d = (DLGTEMPLATE *)t; HDC kd; DWORD v; RECT wr; DestroyWindow(top);
        d->style = WS_POPUP | WS_VISIBLE; d->x = 5; d->y = 5; d->cx = 160; d->cy = 100; top = NULL; top = CreateDialogIndirectParamA(c.hInstance, d, NULL, dp, 0); kid = CreateWindowA("RexEraseDc", "", WS_CHILD | WS_VISIBLE, 40, 90, 60, 20, top, NULL, c.hInstance, NULL);
        for (way = 0; way < 4; way++) {
            if (way == 2) { int (WINAPI *rg)(HWND, HRGN, BOOL) = (int (WINAPI *)(HWND, HRGN, BOOL))GetProcAddress(GetModuleHandleA("USER32.DLL"), "SetWindowRgn"); if (!rg) break; GetWindowRect(top, &wr); rg(top, CreateRoundRectRgn(0, 0, wr.right - wr.left, wr.bottom - wr.top, 20, 20), TRUE); }
            printf("a dialog%s, %s\n", way > 1 ? " with round corners" : "", n[way & 1]); kd = GetDC(kid); m = CreateCompatibleDC(kd); b = CreateCompatibleBitmap(kd, 60, 20); o = SelectObject(m, b); p.x = p.y = 0; MapWindowPoints(kid, top, &p, 1);
            OffsetWindowOrgEx(m, p.x, p.y, &q); sent = m; other = 0; SendMessageW(top, WM_ERASEBKGND, (WPARAM)m, 0); SendMessageA(top, WM_ERASEBKGND, (WPARAM)m, 0); sent = NULL; is("other DCs that arrived", other, 0); SetWindowOrgEx(m, q.x, q.y, NULL); GdiFlush();
            v = GetPixel(m, 5, 5); is("GetPixel", v ? 1 : 0, 1);
            {   HDC g = CreateCompatibleDC(kd); DWORD *gb; HBITMAP big = sec(kd, 240, 80, &gb); HGDIOBJ go = SelectObject(g, big); SetStretchBltMode(g, HALFTONE); StretchBlt(g, 0, 0, 240, 80, m, 0, 0, 60, 20, SRCCOPY); GdiFlush(); is("enlarged into another bitmap", gb[40 * 240 + 100] ? 1 : 0, 1); SelectObject(g, go); DeleteObject(big); DeleteDC(g); }
            SelectObject(m, o); DeleteObject(b); DeleteDC(m); ReleaseDC(kid, kd);
        }
    }
    ReleaseDC(NULL, dc); DestroyWindow(top); printf("%d wrong\n", bad); return bad;
}
