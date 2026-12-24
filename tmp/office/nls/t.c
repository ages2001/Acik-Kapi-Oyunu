#include "s162.c"
#include <stdio.h>
static int ok, bad;
static void cmp(const char *n, const WCHAR *a, int ra, const WCHAR *b, int rb, const char *in) { if (ra == rb && (!ra || !lstrcmpW(a, b))) ok++; else { bad++; if (bad < 40) printf("%s('%s'): mine %d '%ls', system %d '%ls'\n", n, in, ra, a, rb, b); } }
static BOOL CALLBACK pr(LPWSTR s) { printf(" [%ls]", s); return TRUE; }
static BOOL CALLBACK pra(LPSTR s) { printf(" <%s>", s); return TRUE; }
int main(void)
{
    static const char *v[] = { "0", "1", "-1", "12", "123", "1234", "-1234.5", "1234567.891", "-0.001", "0.005", "0.5", "-0.5", "999.995", "9999999", "123456789012345678901234", ".5", "-.7", "00012", "1.", "abc", "1.2.3", "" };
    static const LCID L[] = { 0x409, 0x407, 0x41F, 0x40C, 0x439, 0x411, 0x807, 0x416 }; int i, k, g, o, d;
    for (k = 0; k < 8; k++) for (i = 0; i < 22; i++) {
        WCHAR w[64], a[200], b[200]; int ra, rb; MultiByteToWideChar(0, 0, v[i], -1, w, 64);
        a[0] = b[0] = 0; ra = rex_GetNumberFormatW(L[k], 0, w, NULL, a, 200); rb = GetNumberFormatW(L[k], 0, w, NULL, b, 200); cmp("num", a, ra, b, rb, v[i]);
        a[0] = b[0] = 0; ra = rex_GetCurrencyFormatW(L[k], 0, w, NULL, a, 200); rb = GetCurrencyFormatW(L[k], 0, w, NULL, b, 200); cmp("cur", a, ra, b, rb, v[i]);
    }
    for (i = 0; i < 19; i++) for (g = 0; g < 6; g++) for (o = 0; o < 16; o++) for (d = 0; d < 4; d++) {
        static const UINT gr[] = { 0, 3, 32, 30, 4, 23 }; WCHAR w[64], a[200], b[200]; int ra, rb; NUMBERFMTW n; CURRENCYFMTW c; MultiByteToWideChar(0, 0, v[i], -1, w, 64);
        n.NumDigits = d; n.LeadingZero = d & 1; n.Grouping = gr[g]; n.lpDecimalSep = L","; n.lpThousandSep = L"."; n.NegativeOrder = o % 5;
        a[0] = b[0] = 0; ra = rex_GetNumberFormatW(0x409, 0, w, &n, a, 200); rb = GetNumberFormatW(0x409, 0, w, &n, b, 200); cmp("num fmt", a, ra, b, rb, v[i]);
        c.NumDigits = d; c.LeadingZero = 1; c.Grouping = gr[g]; c.lpDecimalSep = L"."; c.lpThousandSep = L" "; c.NegativeOrder = o; c.PositiveOrder = o & 3; c.lpCurrencySymbol = L"TL";
        a[0] = b[0] = 0; ra = rex_GetCurrencyFormatW(0x409, 0, w, &c, a, 200); rb = GetCurrencyFormatW(0x409, 0, w, &c, b, 200); cmp("cur fmt", a, ra, b, rb, v[i]);
    }
    printf("%d the same, %d different\n", ok, bad);
    for (k = 0; k < 3; k++) { printf("%04lx short:", L[k]); rex_EnumDateFormatsW(pr, L[k], 1); printf("\n     long:"); rex_EnumDateFormatsW(pr, L[k], 2); printf("\n     time:"); rex_EnumTimeFormatsW(pr, L[k], 0); printf("\n     no s:"); rex_EnumTimeFormatsW(pr, L[k], 2); printf("\n"); }
    printf("days:"); for (i = 7; i <= 0xD; i++) rex_EnumCalendarInfoA(pra, 0x409, 1, i); printf("\nmonths:"); for (i = 0x15; i <= 0x20; i++) rex_EnumCalendarInfoW(pr, 0x41F, 0xFFFFFFFF, i); { DWORD y = 0; int r = rex_GetCalendarInfoW(0x409, 1, 0x20000030, NULL, 0, &y); printf("\ntwo digit max %d %lu\n", r, y); }
    printf("code pages:"); rex_EnumSystemCodePagesA(pra, 1); printf("\n"); return bad != 0;
}
