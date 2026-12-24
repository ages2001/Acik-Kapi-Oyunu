p='/home/claude/wt/games/src/dx/dxscreen.c'
s=open(p).read()
a=s.index('static void init_palette16(HDC dc)\n'); b=s.index('static void init(HDC dc)\n')
s=s[:a]+'''/* The 16 colours, mixed.  What the eye gets from a pattern is the average of
 * the light, not of the numbers, so the mixing is done on a curve (1.6: half
 * way between the numbers and a monitor's 2.2, because a picture that is scaled
 * once more - a virtual machine's window - is averaged by the numbers).  A
 * colour far from the wanted one costs extra, which keeps the patterns quiet.
 * Windows NT 3.1's VGA driver shows other dark colours than it reports (seen in
 * the screen's own palette registers: "808000" is A8A857, "800000" is A80057). */
static int curve(int v) { return v <= 0 ? 0 : rx_f2i(4080.0 * exp(1.6 * log(v / 255.0))); }
static void init_palette16(HDC dc)
{
    PALETTEENTRY pe[16]; int i, k, n, c, lum[16], q[16][3], lv[16]; long pen[16]; BYTE cell[16][3];
    static const DWORD vga[16] = { 0, 0x800000, 0x008000, 0x808000, 0x000080, 0x800080, 0x008080, 0x808080, 0xC0C0C0, 0xFF0000, 0x00FF00, 0xFFFF00, 0x0000FF, 0xFF00FF, 0x00FFFF, 0xFFFFFF };
    static const DWORD n31[9] = { 0, 0xA80057, 0x00A857, 0xA8A857, 0x0000A8, 0xA857A8, 0x57A8A8, 0x87888F, 0xC0C7C8 };
    S.pat = (BYTE *)rx_alloc(65536); if (!S.pat) return;
    if (GetSystemPaletteEntries(dc, 0, 16, pe) != 16)
        for (i = 0; i < 16; i++) { pe[i].peRed = (BYTE)(vga[i] >> 16); pe[i].peGreen = (BYTE)(vga[i] >> 8); pe[i].peBlue = (BYTE)vga[i]; }
    for (i = 0; i < 16; i++) {
        cell[i][0] = (BYTE)(pe[i].peRed >> 4); cell[i][1] = (BYTE)(pe[i].peGreen >> 4); cell[i][2] = (BYTE)(pe[i].peBlue >> 4);
        if (LOWORD(GetVersion()) == 0x0A03 && i < 9 && (((DWORD)pe[i].peRed << 16) | ((DWORD)pe[i].peGreen << 8) | pe[i].peBlue) == vga[i])
            { pe[i].peRed = (BYTE)(n31[i] >> 16); pe[i].peGreen = (BYTE)(n31[i] >> 8); pe[i].peBlue = (BYTE)n31[i]; }
        q[i][0] = curve(pe[i].peRed); q[i][1] = curve(pe[i].peGreen); q[i][2] = curve(pe[i].peBlue); lv[i] = curve(i * 17);
        lum[i] = q[i][0] * 77 + q[i][1] * 150 + q[i][2] * 29;
    }
    for (c = 0; c < 4096; c++) {
        int r = lv[c >> 8], g = lv[(c >> 4) & 15], b = lv[c & 15], er = 0, eg = 0, eb = 0; BYTE cd[16];
        for (i = 0; i < 16; i++) if (cell[i][0] == c >> 8 && cell[i][1] == ((c >> 4) & 15) && cell[i][2] == (c & 15)) break;
        if (i < 16) { memset(S.pat + c * 16, i, 16); continue; }         /* one of the screen's own colours: pure */
        for (i = 0; i < 16; i++) {
            long dr = (c >> 8) * 17 - pe[i].peRed, dg = ((c >> 4) & 15) * 17 - pe[i].peGreen, db = (c & 15) * 17 - pe[i].peBlue;
            pen[i] = (dr * dr * 3 + dg * dg * 4 + db * db * 2) * 77;
        }
        for (n = 0; n < 16; n++) {
            int best = 0; long bd = 0x7FFFFFFF;
            for (i = 0; i < 16; i++) {
                long dr = r + er - q[i][0], dg = g + eg - q[i][1], db = b + eb - q[i][2], dd = dr * dr * 3 + dg * dg * 4 + db * db * 2 + pen[i];
                if (dd < bd) { bd = dd; best = i; }
            }
            cd[n] = (BYTE)best; er += r - q[best][0]; eg += g - q[best][1]; eb += b - q[best][2];
        }
        for (i = 1; i < 16; i++) { BYTE t = cd[i]; for (k = i; k > 0 && lum[cd[k - 1]] > lum[t]; k--) cd[k] = cd[k - 1]; cd[k] = t; }
        for (i = 0; i < 16; i++) S.pat[c * 16 + i] = cd[g_bay[i]];
    }
}
'''+s[b:]
s=s.replace('''#include "rexdx.h"
#include "rexlegacy.h"

static const BYTE g_bay''','''#include <math.h>
#include "rexdx.h"
#include "rexlegacy.h"

static const BYTE g_bay''')
s=s.replace(''' *    4 bpp   the driver's 16 colours: a 4x4 pattern for each of 4096 colours,
 *            mixed so that its average is the colour (error kept over the 16
 *            places, then ordered by brightness)
''',''' *    4 bpp   the driver's 16 colours: a 4x4 pattern for each of 4096 colours,
 *            mixed so that its light is the colour's (error kept over the 16
 *            places, then ordered by brightness)
''')
open(p,'w').write(s)
