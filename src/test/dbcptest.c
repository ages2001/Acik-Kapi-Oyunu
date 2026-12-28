/* dbcptest.c - the two-byte code pages of the system (or of REXCORE): the same lines on every system
 * by the Retro Driver Consortium (initial development: ages2001) (RetroExtender test):  DBCPTEST [FILE] */
#include <windows.h>
#include <stdio.h>
static DWORD sum(DWORD h, DWORD v) { return (h ^ v) * 16777619UL; }
int main(int c, char **a)
{
    static const UINT P[] = { 932, 936, 949, 950, 1361 }; int i, k, l, n, m; CPINFO ci; WCHAR w[8]; char s[8]; BOOL u;
    if (c > 1) freopen(a[1], "w", stdout);
    for (i = 0; i < 5; i++) {
        UINT cp = P[i]; DWORD h1 = 2166136261UL, h2 = h1, h3 = h1, h4 = h1;
        if (!IsValidCodePage(cp) || !GetCPInfo(cp, &ci)) { printf("%u not there\n", cp); continue; }
        for (k = 0; k < 256; k++) if (!IsDBCSLeadByteEx(cp, (BYTE)k)) { s[0] = (char)k; w[0] = 0; n = MultiByteToWideChar(cp, 0, s, 1, w, 8); h1 = sum(sum(h1, n), w[0]); }
        for (k = 0; k < 256; k++) if (IsDBCSLeadByteEx(cp, (BYTE)k)) for (l = 1; l < 256; l++) {
            s[0] = (char)k; s[1] = (char)l; w[0] = w[1] = 0; n = MultiByteToWideChar(cp, 0, s, 2, w, 8); h2 = sum(sum(h2, n), w[0]);
            n = MultiByteToWideChar(cp, MB_ERR_INVALID_CHARS, s, 2, w, 8); h3 = sum(h3, n); }
        for (k = 1; k < 65536; k++) { if (k >= 0xD800 && k < 0xE000) continue; w[0] = (WCHAR)k; s[0] = s[1] = 0; u = FALSE; n = WideCharToMultiByte(cp, 0, w, 1, s, 8, "#", &u); h4 = sum(sum(sum(h4, n), (BYTE)s[0] << 8 | (BYTE)s[1]), u); }
        n = MultiByteToWideChar(cp, 0, "PageFromID", -1, w, 0); SetLastError(0); m = MultiByteToWideChar(cp, 0, "abc", 3, w, 2);
        printf("%u: size %u lead %02X-%02X default %02X  one %08lX two %08lX strict %08lX back %08lX  length %d, too small %d %lu\n", cp, ci.MaxCharSize, ci.LeadByte[0], ci.LeadByte[1], ci.DefaultChar[0], h1, h2, h3, h4, n, m, GetLastError());
    }
    return 0;
}
