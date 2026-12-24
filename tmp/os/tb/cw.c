#include <windows.h>
#include <stdio.h>
int main(void)
{
    HDC s = GetDC(NULL); HFONT f; int i, w, wa, a = 0, k; SIZE z; FILE *o = fopen("C:\\CW.TXT", "w"); static const WCHAR T[] = { '1', 'C', 'W', 'M', 'i', 0xE9, 0x20AC, 0x411 }; BOOL r, ra; HMODULE g = GetModuleHandle("GDI32.DLL");
    typedef BOOL (WINAPI *P)(HDC, UINT, UINT, LPINT); P p32 = (P)GetProcAddress(g, "GetCharWidth32W"), pw = (P)GetProcAddress(g, "GetCharWidthW"); ABC b;
    for (k = 0; k < 2; k++) {
        f = CreateFont(-16, 0, 0, 0, 400, 0, 0, 0, k ? 204 : 0, 0, 0, 0, 0, "Arial"); SelectObject(s, f);
        for (i = 0; i < 8; i++) {
            w = wa = -1; r = p32 ? p32(s, T[i], T[i], &w) : -9; ra = pw ? pw(s, T[i], T[i], &wa) : -9; GetTextExtentPoint32W(s, T + i, 1, &z); memset(&b, 0, sizeof b); a = GetCharABCWidthsW(s, T[i], T[i], &b);
            fprintf(o, "%04x: GetCharWidth32W %d %d  GetCharWidthW %d %d  extent %ld  ABC %d %d %u %d\n", T[i], r, w, ra, wa, z.cx, a, b.abcA, b.abcB, b.abcC);
        }
    }
    fclose(o); return 0;
}
