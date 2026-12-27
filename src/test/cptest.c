/* cptest.c - the one-byte code pages of the system (or of REXCORE) against src/common/rexsbcs.h
 * by the Retro Driver Consortium (initial development: ages2001) (RetroExtender test):  CPTEST [FILE] */
#include <windows.h>
#include <stdio.h>
#include "../common/rexsbcs.h"
int main(int c, char **a)
{
    int i, k, bad = 0, none = 0, n; char all[129]; WCHAR w[130]; char back[130]; BOOL u; CPINFO ci;
    if (c > 1) freopen(a[1], "w", stdout);
    for (k = 0; k < 128; k++) all[k] = (char)(128 + k); all[128] = 0;
    for (i = 0; rexsb_cp[i]; i++) {
        UINT cp = rexsb_cp[i]; int d = 0, e = 0, f = -1;
        if (!IsValidCodePage(cp)) { printf("%5u not there\n", cp); none++; continue; }
        if (!GetCPInfo(cp, &ci) || ci.MaxCharSize != 1) { printf("%5u GetCPInfo\n", cp); bad++; }
        n = MultiByteToWideChar(cp, 0, all, -1, w, 130);
        for (k = 0; k < 128; k++) if (rexsb_up[i][k] && w[k] != rexsb_up[i][k]) { d++; if (f < 0) f = k; }
        u = FALSE; for (k = 0; k < 128; k++) { if (!rexsb_up[i][k]) continue; back[0] = 0; if (WideCharToMultiByte(cp, 0, w + k, 1, back, 2, NULL, NULL) != 1 || back[0] != all[k]) { WCHAR z = 0; MultiByteToWideChar(cp, 0, back, 1, &z, 1); if (z != w[k]) e++; } }
        if (n != 129 || d || e) { bad++; printf("%5u: %d letters, %d others (first %02X: %04X, table %04X), %d do not come back\n", cp, n, d, f + 128, f < 0 ? 0 : w[f], f < 0 ? 0 : rexsb_up[i][f], e); }
    }
    w[0] = 0x4E00; u = FALSE; n = WideCharToMultiByte(1254, 0, w, 1, back, 2, "#", &u); if (n != 1 || back[0] != '#' || !u) { printf("the default letter: %d %02X %d\n", n, back[0] & 255, u); bad++; }
    SetLastError(0); n = MultiByteToWideChar(1254, 0, "abc", 3, w, 2); if (n || GetLastError() != ERROR_INSUFFICIENT_BUFFER) { printf("too small a buffer: %d %lu\n", n, GetLastError()); bad++; }
    printf("%d pages, %d not there, %d wrong\n", i, none, bad);
    return bad;
}
