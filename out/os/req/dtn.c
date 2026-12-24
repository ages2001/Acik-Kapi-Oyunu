/* dtn.c - where does the system's own DrawText put a centred text that is wider than its rectangle? by ages2001 (RetroExtender) */
#include <windows.h>
#include <stdio.h>
int main(void)
{
    HDC sc = GetDC(NULL), dc = CreateCompatibleDC(sc); HBITMAP b = CreateCompatibleBitmap(sc, 120, 40); HFONT f = CreateFontA(-11, 0, 0, 0, 400, 0, 0, 0, 1, 0, 0, 0, 0, "Arial"); SIZE z; int w, k;
    static const UINT fl[] = { DT_CENTER, DT_CENTER | DT_NOCLIP, DT_RIGHT | DT_NOCLIP, DT_CENTER | DT_WORDBREAK | DT_NOCLIP };
    SelectObject(dc, b); SelectObject(dc, f); SetBkMode(dc, TRANSPARENT); GetTextExtentPoint(dc, "Ready", 5, &z); printf("extent %ld x %ld\n", z.cx, z.cy);
    for (k = 0; k < 4; k++) for (w = (int)z.cx + 3; w >= (int)z.cx - 7; w--) {
        RECT q; int x, y, first = -1, last = -1; SetRect(&q, 40, 2, 40 + w, 2 + z.cy);
        PatBlt(dc, 0, 0, 120, 40, WHITENESS); DrawTextA(dc, "Ready", 5, &q, fl[k] | (fl[k] & DT_WORDBREAK ? 0 : DT_SINGLELINE));
        for (x = 0; x < 120; x++) for (y = 0; y < 40; y++) if (GetPixel(dc, x, y) == 0) { if (first < 0) first = x; last = x; }
        printf("flags %3x, width %d (%+d): columns %d-%d (the rectangle begins at 40)\n", fl[k], w, w - (int)z.cx, first, last);
    }
    return 0;
}
