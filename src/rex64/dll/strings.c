/*
 * RetroExtender - REX64: small string functions (part of KERNEL32.DLL).
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 *
 * Text of plain ASCII is the same in every ANSI and OEM code page and in
 * UTF-8, so it is converted here; anything else by 32-bit Windows.
 */
int WINAPI RexMultiByteToWideChar(UINT, DWORD, LPCSTR, int, LPWSTR, int); int WINAPI RexWideCharToMultiByte(UINT, DWORD, LPCWSTR, int, LPSTR, int, LPCSTR, LPBOOL);
#define PLAINCP(c) ((c) <= 3 || (c) == 65001 || ((c) >= 1250 && (c) <= 1258) || (c) == 437 || (c) == 850 || (c) == 20127 || ((c) >= 28591 && (c) <= 28605))
/* UTF-8: Windows NT 3.x has none, 2000 and XP take surrogates and do not know the flag for it.  As Windows does it today: each part that is
 * wrong becomes FFFD, or with the flag (8, 80h) nothing is converted */
static int u8bad(DWORD e) { SetLastError(e); return 0; }
static int u8to16(DWORD f, const u8 *s, int n, WCHAR *d, int dn)
{
    int i = 0, k = 0; if (f & ~8u) return u8bad(ERROR_INVALID_FLAGS); if (n < 0) { for (n = 0; s[n]; n++) ; n++; }
    while (i < n) {
        u32 c = s[i++], m, lo = 0x80, hi = 0xBF;
        if (c >= 0x80) {
            if (c >= 0xC2 && c <= 0xDF) { m = 1; c &= 31; } else if (c >= 0xE0 && c <= 0xEF) { m = 2; if (c == 0xE0) lo = 0xA0; if (c == 0xED) hi = 0x9F; c &= 15; } else if (c >= 0xF0 && c <= 0xF4) { m = 3; if (c == 0xF0) lo = 0x90; if (c == 0xF4) hi = 0x8F; c &= 7; } else m = 9;
            if (m != 9) { while (m && i < n && s[i] >= lo && s[i] <= hi) { c = c << 6 | (s[i++] & 63); lo = 0x80; hi = 0xBF; m--; } }
            if (m) { if (f & 8) return u8bad(ERROR_NO_UNICODE_TRANSLATION); c = 0xFFFD; }
        }
        m = c >= 0x10000 ? 2 : 1; if (dn) { if (k + (int)m > dn) return u8bad(ERROR_INSUFFICIENT_BUFFER); if (m == 2) { d[k] = (WCHAR)(0xD7C0 + (c >> 10)); d[k + 1] = (WCHAR)(0xDC00 | (c & 0x3ff)); } else d[k] = (WCHAR)c; } k += m;
    }
    return k;
}
static int u16to8(DWORD f, const WCHAR *s, int n, u8 *d, int dn)
{
    int i = 0, k = 0; if (f & ~0x80u) return u8bad(ERROR_INVALID_FLAGS); if (n < 0) { for (n = 0; s[n]; n++) ; n++; }
    while (i < n) {
        u32 c = s[i++]; int m; if (c >= 0xD800 && c < 0xE000) { if (c < 0xDC00 && i < n && s[i] >= 0xDC00 && s[i] < 0xE000) c = 0x10000 + ((c & 0x3ff) << 10) + (s[i++] & 0x3ff); else { if (f & 0x80) return u8bad(ERROR_NO_UNICODE_TRANSLATION); c = 0xFFFD; } }
        m = c < 0x80 ? 1 : c < 0x800 ? 2 : c < 0x10000 ? 3 : 4;
        if (dn) { if (k + m > dn) return u8bad(ERROR_INSUFFICIENT_BUFFER); switch (m) { case 1: d[k] = (u8)c; break; case 2: d[k] = 0xC0 | c >> 6; d[k + 1] = 0x80 | (c & 63); break; case 3: d[k] = 0xE0 | c >> 12; d[k + 1] = 0x80 | (c >> 6 & 63); d[k + 2] = 0x80 | (c & 63); break; default: d[k] = 0xF0 | c >> 18; d[k + 1] = 0x80 | (c >> 12 & 63); d[k + 2] = 0x80 | (c >> 6 & 63); d[k + 3] = 0x80 | (c & 63); } } k += m;
    }
    return k;
}
EXP int WINAPI MultiByteToWideChar(UINT cp, DWORD f, LPCCH s, int n, LPWSTR d, int dn)
{
    int i; if (cp == 65001) { if (!s || !n || n < -1 || dn < 0 || (dn && !d) || (const void*)s == (const void*)d) return u8bad(ERROR_INVALID_PARAMETER); return u8to16(f, (const u8*)s, n, d, dn); }
    if (!s || !n || dn < 0 || (dn && !d) || !PLAINCP(cp) || n < -1) return RexMultiByteToWideChar(cp, f, s, n, d, dn);
    for (i = 0; n < 0 || i < n; i++) { if ((u8)s[i] >= 0x80) return RexMultiByteToWideChar(cp, f, s, n, d, dn); if (n < 0 && !s[i]) { i++; break; } if (i > 0x7ffffff0) break; }
    n = i; if (!dn) return n; if (dn < n) return RexMultiByteToWideChar(cp, f, s, n, d, dn); for (i = 0; i < n; i++) d[i] = (u8)s[i]; return n;
}
EXP int WINAPI WideCharToMultiByte(UINT cp, DWORD f, LPCWCH s, int n, LPSTR d, int dn, LPCCH def, LPBOOL used)
{
    int i; if (cp == 65001) { if (!s || !n || n < -1 || dn < 0 || (dn && !d) || def || used || (const void*)s == (const void*)d) return u8bad(ERROR_INVALID_PARAMETER); return u16to8(f, s, n, (u8*)d, dn); }
    if (!s || !n || dn < 0 || (dn && !d) || !PLAINCP(cp) || n < -1) return RexWideCharToMultiByte(cp, f, s, n, d, dn, def, used);
    for (i = 0; n < 0 || i < n; i++) { if (s[i] >= 0x80) return RexWideCharToMultiByte(cp, f, s, n, d, dn, def, used); if (n < 0 && !s[i]) { i++; break; } if (i > 0x7ffffff0) break; }
    n = i; if (dn && dn < n) return RexWideCharToMultiByte(cp, f, s, n, d, dn, def, used); if (used) *used = 0; if (!dn) return n; for (i = 0; i < n; i++) d[i] = (char)s[i]; return n;
}
EXP int WINAPI lstrlenA(LPCSTR s) { int n = 0; if (!s) return 0; while (s[n]) n++; return n; }
EXP int WINAPI lstrlenW(LPCWSTR s) { int n = 0; if (!s) return 0; while (s[n]) n++; return n; }
EXP int WINAPI MulDiv(int a, int b, int c) { long long r, q = (long long)a * b; if (!c) return -1; if (c < 0) { c = -c; q = -q; } r = q >= 0 ? (q + c / 2) / c : (q - c / 2) / c; return r > 0x7fffffffLL || r < -0x7fffffffLL ? -1 : (int)r; }
