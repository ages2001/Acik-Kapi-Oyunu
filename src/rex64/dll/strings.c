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
EXP int WINAPI MultiByteToWideChar(UINT cp, DWORD f, LPCCH s, int n, LPWSTR d, int dn)
{
    int i; if (!s || !n || dn < 0 || (dn && !d) || !PLAINCP(cp) || n < -1) return RexMultiByteToWideChar(cp, f, s, n, d, dn);
    for (i = 0; n < 0 || i < n; i++) { if ((u8)s[i] >= 0x80) return RexMultiByteToWideChar(cp, f, s, n, d, dn); if (n < 0 && !s[i]) { i++; break; } if (i > 0x7ffffff0) break; }
    n = i; if (!dn) return n; if (dn < n) return RexMultiByteToWideChar(cp, f, s, n, d, dn); for (i = 0; i < n; i++) d[i] = (u8)s[i]; return n;
}
EXP int WINAPI WideCharToMultiByte(UINT cp, DWORD f, LPCWCH s, int n, LPSTR d, int dn, LPCCH def, LPBOOL used)
{
    int i; if (!s || !n || dn < 0 || (dn && !d) || !PLAINCP(cp) || n < -1) return RexWideCharToMultiByte(cp, f, s, n, d, dn, def, used);
    for (i = 0; n < 0 || i < n; i++) { if (s[i] >= 0x80) return RexWideCharToMultiByte(cp, f, s, n, d, dn, def, used); if (n < 0 && !s[i]) { i++; break; } if (i > 0x7ffffff0) break; }
    n = i; if (dn && dn < n) return RexWideCharToMultiByte(cp, f, s, n, d, dn, def, used); if (used) *used = 0; if (!dn) return n; for (i = 0; i < n; i++) d[i] = (char)s[i]; return n;
}
EXP int WINAPI lstrlenA(LPCSTR s) { int n = 0; if (!s) return 0; while (s[n]) n++; return n; }
EXP int WINAPI lstrlenW(LPCWSTR s) { int n = 0; if (!s) return 0; while (s[n]) n++; return n; }
EXP int WINAPI MulDiv(int a, int b, int c) { long long r, q = (long long)a * b; if (!c) return -1; if (c < 0) { c = -c; q = -q; } r = q >= 0 ? (q + c / 2) / c : (q - c / 2) / c; return r > 0x7fffffffLL || r < -0x7fffffffLL ? -1 : (int)r; }
