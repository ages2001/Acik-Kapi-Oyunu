/*
 * shimapi83.c - RetroExtender shim, batch 83: LOCALE_INVARIANT and the
 *               linguistic flags on systems that predate them
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * LOCALE_INVARIANT (0x007F) came with Windows 2000/XP; the custom-locale
 * identifiers (LOCALE_CUSTOM_DEFAULT 0x0C00, LOCALE_CUSTOM_UNSPECIFIED
 * 0x1000, LOCALE_CUSTOM_UI_DEFAULT 0x1400) with Vista, as did the
 * LINGUISTIC_* comparison flags.  Older systems fail CompareString & co.
 * for them.  Delphi's RTL compares class names with CompareStringW under
 * LOCALE_INVARIANT when it believes Windows is newer than XP: Inno Setup's
 * wizard (HxD's installer) stopped with "Class TBitmapImage not found" on
 * NT 3.51, every comparison having failed.
 *
 * Where the system refuses LOCALE_INVARIANT (measured once), REXSHIM's
 * CompareString, LCMapString, GetLocaleInfo and GetStringTypeEx use
 * English (United States), the base of the invariant locale, in its place,
 * the user's locale for the custom ones, and the old flags for the new:
 * LINGUISTIC_IGNORECASE -> NORM_IGNORECASE, LINGUISTIC_IGNOREDIACRITIC ->
 * NORM_IGNORENONSPACE; NORM_LINGUISTIC_CASING, SORT_DIGITSASNUMBERS and
 * LCMAP_LINGUISTIC_CASING are left out.  (rexh_lcid, rexsh_lcid_override)
 */
#define REXAPI
#include <windows.h>
#include "rex.h"
#include "shimhost.h"

int rexsh_noinv(void)
{
    static int r = -1;
    if (r < 0) {
        WCHAR a[2] = { 'a', 0 };
        /* Windows NT only: 9x has no CompareStringW (REXUNI's), measured there apart */
        r = !(GetVersion() & 0x80000000UL) && CompareStringW(0x007F, 0, a, 1, a, 1) == 0;
    }
    return r;
}

LCID rexsh_lcid_map(LCID lc)
{
    WORD l;
    if (!rexsh_noinv()) return lc;
    l = LANGIDFROMLCID(lc);
    if (l == 0x007F) return MAKELCID(0x0409, SORTIDFROMLCID(lc));
    if (l == 0x0C00 || l == 0x1000 || l == 0x1400) return LOCALE_USER_DEFAULT;
    return lc;
}

DWORD rexsh_cmpflags_map(DWORD f)
{
    if (!rexsh_noinv()) return f;
    if (f & 0x10) f = (f & ~0x10UL) | NORM_IGNORECASE;          /* LINGUISTIC_IGNORECASE */
    if (f & 0x20) f = (f & ~0x20UL) | NORM_IGNORENONSPACE;      /* LINGUISTIC_IGNOREDIACRITIC */
    f &= ~(0x08000000UL | 0x00000008UL);                        /* NORM_LINGUISTIC_CASING, SORT_DIGITSASNUMBERS */
    return f;
}

/* Upper and lower case may be written over the source (the documentation allows it and
 * Burn, the WiX set-up engine, does it); NT 3.x answers ERROR_INVALID_PARAMETER for that
 * (measured on NT 3.51 with LCM.EXE).  The source is copied first there. */
int rexsh_map65(LCID l, DWORD fl, LPCWSTR s, int ns, LPWSTR d, int nd);       /* shimapi65.c: a language the system has not got */
REXAPI int WINAPI rex_LCMapStringW(LCID lc, DWORD f, LPCWSTR s, int ns, LPWSTR d, int nd)
{
    LCID l0 = lc; DWORD f0 = f; int r0;
    lc = rexsh_lcid_map(lc);
    if (rexsh_noinv()) f &= ~0x01000000UL;                     /* LCMAP_LINGUISTIC_CASING */
    if (s && s == d && nd > 0 && !(f & 0x00000400UL) && !(GetVersion() & 0x80000000UL)) {
        int n = ns, r; LPWSTR t; DWORD e;
        if (n < 0) { for (n = 0; s[n]; n++) ; n++; }
        t = n ? (LPWSTR)HeapAlloc(GetProcessHeap(), 0, n * sizeof(WCHAR)) : NULL;
        if (t) {
            for (r = 0; r < n; r++) t[r] = s[r];
            r = LCMapStringW(lc, f, t, n, d, nd); e = GetLastError();
            if (!r) { SetLastError(e); r = rexsh_map65(l0, f0, t, n, d, nd); e = GetLastError(); }
            HeapFree(GetProcessHeap(), 0, t);
            if (!r) SetLastError(e);
            return r;
        }
    }
    r0 = LCMapStringW(lc, f, s, ns, d, nd);
    return r0 ? r0 : rexsh_map65(l0, f0, s, ns, d, nd);
}

int rexsh_lcid_override(const char *name)
{
    if (!rexsh_noinv()) return 0;
    return !rexl_ncmp(name, "CompareStringA") || !rexl_ncmp(name, "CompareStringW") ||
           !rexl_ncmp(name, "LCMapStringA") || !rexl_ncmp(name, "LCMapStringW") ||
           !rexl_ncmp(name, "GetLocaleInfoA") || !rexl_ncmp(name, "GetLocaleInfoW") ||
           !rexl_ncmp(name, "GetStringTypeExA") || !rexl_ncmp(name, "GetStringTypeExW");
}
