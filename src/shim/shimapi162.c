/*
 * shimapi162.c - RetroExtender shim, batch 162: regional formats and calendars
 * by ages2001
 *
 * Windows NT 3.1's KERNEL32 has the national language functions GetLocaleInfoW,
 * GetDateFormatW, GetTimeFormatW and a few more; NT 3.5 brought the rest.
 * Here, made from GetLocaleInfoW:
 *
 *   GetNumberFormatA / W, GetCurrencyFormatA / W      rounded, grouped, with the
 *                                        sign and symbol where the locale - or the
 *                                        caller's NUMBERFMT / CURRENCYFMT - says
 *   EnumDateFormats(Ex)A / W, EnumTimeFormatsA / W    the user's own format first,
 *                                        then its usual variations
 *   GetCalendarInfoA / W, EnumCalendarInfo(Ex)A / W   the Gregorian calendars; the
 *                                        others are not in NT 3.1 and say so
 *   SetCalendarInfoA / W                 the two digit year limit
 *   SetLocaleInfoA / W                   the values Control Panel keeps
 *   EnumUILanguagesA / W, EnumSystemCodePagesA / W, EnumSystemLanguageGroupsA / W,
 *   EnumLanguageGroupLocalesA / W
 *
 * Called on NT 3.1 only: every later system has its own (REXPATCH and REXCORE
 * ask the host first).
 */
#define REXAPI
#include <windows.h>
#include <string.h>
#include "rex.h"

int WINAPI rex_GetLocaleInfoW(LCID, LCTYPE, LPWSTR, int);                       /* shimapi33.c */
BOOL WINAPI rex_EnumSystemLocalesW(BOOL (CALLBACK *)(LPWSTR), DWORD);
#define GLI(l, t, b, n) rex_GetLocaleInfoW(l, t, b, n)
#define NOUSER 0x80000000UL

static int wl(const WCHAR *s) { int n = 0; while (s[n]) n++; return n; }
static void wc(WCHAR *d, const WCHAR *s, int cap) { int i; for (i = 0; s[i] && i < cap - 1; i++) d[i] = s[i]; d[i] = 0; }
static int weq(const WCHAR *a, const WCHAR *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
/* the system's own function (Windows NT only: 9x has the W forms by name and nothing behind them) */
static FARPROC own162(const char *n) { return (GetVersion() & 0x80000000UL) ? NULL : GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), n); }
static BOOL bad162(DWORD e) { SetLastError(e); return FALSE; }
static UINT num162(LCID l, LCTYPE t, UINT def) { WCHAR b[16]; UINT v = 0; int i; if (GLI(l, t, b, 16) <= 0 || b[0] < '0' || b[0] > '9') return def; for (i = 0; b[i] >= '0' && b[i] <= '9'; i++) v = v * 10 + (b[i] - '0'); return v; }
/* the characters for the A forms: the code page of the locale's language is the system's here */
static void wa162(const WCHAR *w, char *a, int cap) { a[0] = 0; WideCharToMultiByte(CP_ACP, 0, w, -1, a, cap, NULL, NULL); a[cap - 1] = 0; }

/* ---- numbers ------------------------------------------------------------ */
typedef struct { UINT digits, lzero, group; const WCHAR *dec, *thou; UINT neg, pos; const WCHAR *sym; } NF162;
/* "3;0" -> 3, "3;2;0" -> 32, "3" -> 30, "0" -> 0 */
static UINT group162(LCID l, LCTYPE t)
{
    WCHAR b[24]; UINT v = 0; int i, open = 1;
    if (GLI(l, t, b, 24) <= 0) return 3;
    for (i = 0; b[i]; i++) if (b[i] >= '1' && b[i] <= '9') { v = v * 10 + (b[i] - '0'); open = 1; } else if (b[i] == '0') open = 0;
    return v && open ? v * 10 : v;
}
/* the digits of val by the rules of f, without sign and symbol; its sign in *neg.  0: val is no number */
static int digits162(const WCHAR *val, const NF162 *f, WCHAR *o, int cap, int *neg)
{
    char d[300]; int n = 0, ip, i, k, g, w, carry; const WCHAR *p = val; int seen = 0;
    *neg = 0;
    if (*p == '-') { *neg = 1; p++; }
    d[n++] = 0;                                         /* room for a carry */
    while (*p == '0' && p[1] >= '0' && p[1] <= '9') { p++; seen = 1; }
    for (; *p >= '0' && *p <= '9' && n < 250; p++) { d[n++] = (char)(*p - '0'); seen = 1; }
    ip = n;
    if (*p == '.') for (p++; *p >= '0' && *p <= '9'; p++) { if (n < 290) d[n++] = (char)(*p - '0'); seen = 1; }
    if (*p || (!seen && val[0])) return 0;              /* (nothing at all is a zero) */
    while (n < ip + (int)f->digits + 1 && n < 298) d[n++] = 0;
    carry = d[ip + f->digits] >= 5; n = ip + (int)f->digits;       /* rounded half away from zero */
    for (i = n - 1; carry && i >= 0; i--) { if (++d[i] > 9) d[i] = 0; else carry = 0; }
    i = 0; while (i < ip && !d[i]) i++;
    k = ip - i;                                         /* digits before the point */
    w = 0;
    if (!k && f->lzero) o[w++] = '0';
    for (; i < ip; i++, k--) {
        if (w > cap - 40) return 0;
        o[w++] = (WCHAR)('0' + d[i]);
        g = 0;
        if (k > 1 && f->group) {                        /* is there a group border behind this digit? (k - 1 digits follow) */
            UINT a = f->group; int rep = 1, first, last, m = k - 1; char gs[10]; int gn = 0;
            if (a % 10 == 0) { rep = 0; a /= 10; }
            while (a && gn < 10) { gs[gn++] = (char)(a % 10); a /= 10; }      /* last group first */
            first = gn - 1; last = gs[0];
            while (first >= 0 && m > 0) { m -= gs[first]; if (m == 0) g = 1; first--; }
            if (!g && m > 0 && rep && last) g = m % last == 0;
        }
        if (g) { int j; for (j = 0; f->thou[j]; j++) o[w++] = f->thou[j]; }
    }
    if (f->digits) { int j; for (j = 0; f->dec[j]; j++) o[w++] = f->dec[j]; for (i = ip; i < n && w < cap - 1; i++) o[w++] = (WCHAR)('0' + d[i]); }
    o[w] = 0;
    return w ? w : (o[0] = '0', o[1] = 0, 1);
}
/* pattern: 1 the number, $ the symbol, everything else as it is */
static int put162(const char *pat, const WCHAR *num, const WCHAR *sym, WCHAR *out, int cch)
{
    WCHAR r[512]; int n = 0, i;
    for (; *pat; pat++) {
        const WCHAR *s = *pat == '1' ? num : *pat == '$' ? sym : NULL;
        if (s) for (i = 0; s[i] && n < 510; i++) r[n++] = s[i]; else if (n < 510) r[n++] = (WCHAR)*pat;
    }
    r[n++] = 0;
    if (!cch) return n;
    if (!out || cch < n) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; }
    memcpy(out, r, (size_t)n * sizeof(WCHAR));
    return n;
}
static const char *const g_negnum[] = { "(1)", "-1", "- 1", "1-", "1 -" };
static const char *const g_poscur[] = { "$1", "1$", "$ 1", "1 $" };
static const char *const g_negcur[] = { "($1)", "-$1", "$-1", "$1-", "(1$)", "-1$", "1-$", "1$-", "-1 $", "-$ 1", "1 $-", "$ 1-", "$ -1", "1- $", "($ 1)", "(1 $)" };
REXAPI int WINAPI rex_GetNumberFormatW(LCID l, DWORD fl, LPCWSTR val, const NUMBERFMTW *f, LPWSTR out, int cch)
{
    NF162 x; WCHAR dec[8], thou[8], num[400]; int neg; DWORD u = fl & NOUSER;
    typedef int (WINAPI *P)(LCID, DWORD, LPCWSTR, const NUMBERFMTW *, LPWSTR, int); P h = (P)own162("GetNumberFormatW");
    if (h) return h(l, fl, val, f, out, cch);
    if (!val || cch < 0 || (f && fl)) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    if (f) {
        if (f->NumDigits > 9 || f->LeadingZero > 1 || f->NegativeOrder > 4 || !f->lpDecimalSep || !f->lpThousandSep) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
        x.digits = f->NumDigits; x.lzero = f->LeadingZero; x.group = f->Grouping; x.dec = f->lpDecimalSep; x.thou = f->lpThousandSep; x.neg = f->NegativeOrder;
    } else {
        dec[0] = '.'; dec[1] = 0; thou[0] = ','; thou[1] = 0;
        GLI(l, LOCALE_SDECIMAL | u, dec, 8); GLI(l, LOCALE_STHOUSAND | u, thou, 8);
        x.digits = num162(l, LOCALE_IDIGITS | u, 2); if (x.digits > 9) x.digits = 9;
        x.lzero = num162(l, LOCALE_ILZERO | u, 1); x.group = group162(l, LOCALE_SGROUPING | u); x.dec = dec; x.thou = thou; x.neg = num162(l, 0x1010UL /* LOCALE_INEGNUMBER */ | u, 1); if (x.neg > 4) x.neg = 1;
    }
    if (!digits162(val, &x, num, 400, &neg)) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    return put162(neg ? g_negnum[x.neg] : "1", num, NULL, out, cch);
}
REXAPI int WINAPI rex_GetCurrencyFormatW(LCID l, DWORD fl, LPCWSTR val, const CURRENCYFMTW *f, LPWSTR out, int cch)
{
    NF162 x; WCHAR dec[8], thou[8], sym[16], num[400]; int neg; DWORD u = fl & NOUSER;
    typedef int (WINAPI *P)(LCID, DWORD, LPCWSTR, const CURRENCYFMTW *, LPWSTR, int); P h = (P)own162("GetCurrencyFormatW");
    if (h) return h(l, fl, val, f, out, cch);
    if (!val || cch < 0 || (f && fl)) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    if (f) {
        if (f->NumDigits > 9 || f->LeadingZero > 1 || f->NegativeOrder > 15 || f->PositiveOrder > 3 || !f->lpDecimalSep || !f->lpThousandSep || !f->lpCurrencySymbol) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
        x.digits = f->NumDigits; x.lzero = f->LeadingZero; x.group = f->Grouping; x.dec = f->lpDecimalSep; x.thou = f->lpThousandSep; x.neg = f->NegativeOrder; x.pos = f->PositiveOrder; x.sym = f->lpCurrencySymbol;
    } else {
        dec[0] = '.'; dec[1] = 0; thou[0] = ','; thou[1] = 0; sym[0] = '$'; sym[1] = 0;
        GLI(l, LOCALE_SMONDECIMALSEP | u, dec, 8); GLI(l, LOCALE_SMONTHOUSANDSEP | u, thou, 8); GLI(l, LOCALE_SCURRENCY | u, sym, 16);
        x.digits = num162(l, LOCALE_ICURRDIGITS | u, 2); if (x.digits > 9) x.digits = 9;
        x.lzero = num162(l, LOCALE_ILZERO | u, 1); x.group = group162(l, LOCALE_SMONGROUPING | u); x.dec = dec; x.thou = thou; x.sym = sym;
        x.neg = num162(l, LOCALE_INEGCURR | u, 0); if (x.neg > 15) x.neg = 0;
        x.pos = num162(l, LOCALE_ICURRENCY | u, 0); if (x.pos > 3) x.pos = 0;
    }
    if (!digits162(val, &x, num, 400, &neg)) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    return put162(neg ? g_negcur[x.neg] : g_poscur[x.pos], num, x.sym, out, cch);
}
/* the A forms: the texts of the structure in wide characters, the result back */
static int back162(const WCHAR *w, int r, LPSTR out, int cch) { return r ? WideCharToMultiByte(CP_ACP, 0, w, -1, out, cch, NULL, NULL) : 0; }
REXAPI int WINAPI rex_GetNumberFormatA(LCID l, DWORD fl, LPCSTR val, const NUMBERFMTA *f, LPSTR out, int cch)
{
    WCHAR v[300], w[512], d[16], t[16]; NUMBERFMTW n;
    if (!val || !MultiByteToWideChar(CP_ACP, 0, val, -1, v, 300)) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    if (f) {
        if (!f->lpDecimalSep || !f->lpThousandSep) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
        memcpy(&n, f, sizeof n); n.lpDecimalSep = d; n.lpThousandSep = t; d[0] = t[0] = 0;
        MultiByteToWideChar(CP_ACP, 0, f->lpDecimalSep, -1, d, 16); MultiByteToWideChar(CP_ACP, 0, f->lpThousandSep, -1, t, 16);
    }
    return back162(w, rex_GetNumberFormatW(l, fl & ~0x40000000UL, v, f ? &n : NULL, w, 512), out, cch);
}
REXAPI int WINAPI rex_GetCurrencyFormatA(LCID l, DWORD fl, LPCSTR val, const CURRENCYFMTA *f, LPSTR out, int cch)
{
    WCHAR v[300], w[512], d[16], t[16], s[32]; CURRENCYFMTW n;
    if (!val || !MultiByteToWideChar(CP_ACP, 0, val, -1, v, 300)) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    if (f) {
        if (!f->lpDecimalSep || !f->lpThousandSep || !f->lpCurrencySymbol) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
        memcpy(&n, f, sizeof n); n.lpDecimalSep = d; n.lpThousandSep = t; n.lpCurrencySymbol = s; d[0] = t[0] = s[0] = 0;
        MultiByteToWideChar(CP_ACP, 0, f->lpDecimalSep, -1, d, 16); MultiByteToWideChar(CP_ACP, 0, f->lpThousandSep, -1, t, 16); MultiByteToWideChar(CP_ACP, 0, f->lpCurrencySymbol, -1, s, 32);
    }
    return back162(w, rex_GetCurrencyFormatW(l, fl & ~0x40000000UL, v, f ? &n : NULL, w, 512), out, cch);
}

/* ---- lists of formats --------------------------------------------------- */
#define NL162 24
typedef struct { int n; WCHAR s[NL162][80]; } LIST162;
static void add162(LIST162 *l, const WCHAR *s) { int i; if (!s[0] || l->n >= NL162) return; for (i = 0; i < l->n; i++) if (weq(l->s[i], s)) return; wc(l->s[l->n++], s, 80); }
static void addc162(LIST162 *l, const char *s) { WCHAR w[80]; int i; for (i = 0; s[i] && i < 79; i++) w[i] = (WCHAR)s[i]; w[i] = 0; add162(l, w); }
/* a picture with every run of the letters in set (d and M up to two, y) given another length */
static void runs162(const WCHAR *p, int dm, int y, WCHAR *o)
{
    int n = 0, q = 0, i, k;
    for (i = 0; p[i] && n < 70; ) {
        if (p[i] == '\'') q = !q;
        if (!q && (p[i] == 'd' || p[i] == 'M' || p[i] == 'y')) {
            WCHAR c = p[i]; int r = 0, w;
            while (p[i] == c) { i++; r++; }
            w = c == 'y' ? (y ? y : r) : (r <= 2 && dm ? dm : r);
            for (k = 0; k < w; k++) o[n++] = c;
        } else o[n++] = p[i++];
    }
    o[n] = 0;
}
static void noday162(const WCHAR *p, WCHAR *o)          /* a long date without the name of the day */
{
    int i = 0, n = 0;
    while (p[i]) {
        if (p[i] == 'd' && p[i + 1] == 'd' && p[i + 2] == 'd') { while (p[i] == 'd') i++; while (p[i] == ',' || p[i] == ' ' || p[i] == '.') i++; }
        else o[n++] = p[i++];
    }
    while (n && (o[n - 1] == ' ' || o[n - 1] == ',')) n--;
    o[n] = 0;
}
static int dates162(LCID l, DWORD fl, LIST162 *x)
{
    WCHAR b[80], c[80]; DWORD u = fl & NOUSER; x->n = 0;
    switch (fl & 0xFFFF) {
    case 0: case DATE_SHORTDATE:
        if (GLI(l, LOCALE_SSHORTDATE | u, b, 80) <= 0) return 0;
        add162(x, b);
        runs162(b, 0, 4, c); add162(x, c); runs162(b, 1, 4, c); add162(x, c); runs162(b, 1, 2, c); add162(x, c); runs162(b, 2, 2, c); add162(x, c); runs162(b, 2, 4, c); add162(x, c);
        addc162(x, "yy/MM/dd"); addc162(x, "yyyy-MM-dd"); addc162(x, "dd-MMM-yy");
        return 1;
    case DATE_LONGDATE:
        if (GLI(l, LOCALE_SLONGDATE | u, b, 80) <= 0) return 0;
        add162(x, b); noday162(b, c); add162(x, c); runs162(b, 1, 0, c); add162(x, c); noday162(c, b); add162(x, b);
        addc162(x, "dddd, d MMMM, yyyy"); addc162(x, "d MMMM, yyyy");
        return 1;
    case 8:                                             /* DATE_YEARMONTH */
        addc162(x, "MMMM, yyyy"); addc162(x, "MMMM yyyy");
        return 1;
    }
    SetLastError(ERROR_INVALID_FLAGS);
    return 0;
}
typedef BOOL (CALLBACK *EW)(LPWSTR); typedef BOOL (CALLBACK *EA)(LPSTR); typedef BOOL (CALLBACK *EXW)(LPWSTR, DWORD); typedef BOOL (CALLBACK *EXA)(LPSTR, DWORD);
/* kind: 0 W, 1 A, 2 ExW, 3 ExA (with the calendar) */
static BOOL run162(LIST162 *x, void *f, int kind, DWORD cal)
{
    int i; char a[160];
    if (!f) return bad162(ERROR_INVALID_PARAMETER);
    for (i = 0; i < x->n; i++) {
        BOOL go; WCHAR w[80];
        wc(w, x->s[i], 80);
        if (kind & 1) wa162(w, a, sizeof a);
        go = kind == 0 ? ((EW)f)(w) : kind == 1 ? ((EA)f)(a) : kind == 2 ? ((EXW)f)(w, cal) : ((EXA)f)(a, cal);
        if (!go) break;
    }
    return TRUE;
}
static BOOL edate162(void *f, LCID l, DWORD fl, int kind) { LIST162 x; return dates162(l, fl, &x) ? run162(&x, f, kind, 1) : FALSE; }
REXAPI BOOL WINAPI rex_EnumDateFormatsW(void *f, LCID l, DWORD fl) { return edate162(f, l, fl, 0); }
REXAPI BOOL WINAPI rex_EnumDateFormatsA(void *f, LCID l, DWORD fl) { return edate162(f, l, fl & ~0x40000000UL, 1); }
REXAPI BOOL WINAPI rex_EnumDateFormatsExW(void *f, LCID l, DWORD fl) { return edate162(f, l, fl, 2); }
REXAPI BOOL WINAPI rex_EnumDateFormatsExA(void *f, LCID l, DWORD fl) { return edate162(f, l, fl & ~0x40000000UL, 3); }
static BOOL etime162(void *f, LCID l, DWORD fl, int kind)
{
    LIST162 x; WCHAR b[80], s[8], t[80]; static const char *const p[] = { "h:mm:ss tt", "hh:mm:ss tt", "H:mm:ss", "HH:mm:ss" }; int i, k, n, j;
    x.n = 0;
    if (GLI(l, LOCALE_STIMEFORMAT | (fl & NOUSER), b, 80) <= 0) return FALSE;
    s[0] = ':'; s[1] = 0; GLI(l, LOCALE_STIME | (fl & NOUSER), s, 8);
    add162(&x, b);
    for (i = 0; i < 4; i++) {
        for (k = n = 0; p[i][k]; k++) if (p[i][k] == ':') { for (j = 0; s[j]; j++) t[n++] = s[j]; } else t[n++] = (WCHAR)p[i][k];
        t[n] = 0; add162(&x, t);
    }
    if (fl & 2) for (i = 0; i < x.n; i++) {             /* TIME_NOSECONDS: the seconds and the separator before them */
        WCHAR *q = x.s[i];
        for (k = n = 0; q[k]; k++) if (q[k] == 's') { int sl = wl(s); if (n >= sl && !memcmp(q + n - sl, s, (size_t)sl * 2)) n -= sl; while (q[k + 1] == 's') k++; } else q[n++] = q[k];
        q[n] = 0;
    }
    return run162(&x, f, kind, 0);
}
REXAPI BOOL WINAPI rex_EnumTimeFormatsW(void *f, LCID l, DWORD fl) { return etime162(f, l, fl, 0); }
REXAPI BOOL WINAPI rex_EnumTimeFormatsA(void *f, LCID l, DWORD fl) { return etime162(f, l, fl & ~0x40000000UL, 1); }

/* ---- calendars ---------------------------------------------------------- */
static int gregorian162(DWORD c) { return c == 1 || c == 2 || (c >= 9 && c <= 12); }
static const WCHAR g_tdy[] = { 'C','o','n','t','r','o','l',' ','P','a','n','e','l','\\','I','n','t','e','r','n','a','t','i','o','n','a','l','\\','C','a','l','e','n','d','a','r','s','\\','T','w','o','D','i','g','i','t','Y','e','a','r','M','a','x', 0 };
static DWORD tdy162(int set, DWORD v)
{
    HKEY k; WCHAR n[2], b[16]; DWORD ty, cb = sizeof b, r = 2029, disp; int i;
    n[0] = '1'; n[1] = 0;
    if (set) {
        LONG e = RegCreateKeyExW(HKEY_CURRENT_USER, g_tdy, 0, NULL, 0, KEY_WRITE, NULL, &k, &disp); char a[16];
        if (e) return 0;
        wsprintfA(a, "%lu", v); MultiByteToWideChar(CP_ACP, 0, a, -1, b, 16);
        e = RegSetValueExW(k, n, 0, REG_SZ, (BYTE *)b, (DWORD)(wl(b) + 1) * 2); RegCloseKey(k);
        return e == 0;
    }
    if (RegOpenKeyExW(HKEY_CURRENT_USER, g_tdy, 0, KEY_READ, &k)) return r;
    if (!RegQueryValueExW(k, n, NULL, &ty, (BYTE *)b, &cb) && ty == REG_SZ) { DWORD x = 0; for (i = 0; b[i] >= '0' && b[i] <= '9'; i++) x = x * 10 + (b[i] - '0'); if (x >= 99 && x <= 9999) r = x; }
    RegCloseKey(k);
    return r;
}
/* the text of a calendar value; 0: there is none */
static int cal162(LCID l, DWORD cal, DWORD ty, WCHAR *b, int cap, DWORD *num)
{
    DWORD u = ty & NOUSER, t = ty & 0xFFFF; LCTYPE lt = 0; char a[16];
    *num = 0; b[0] = 0;
    if (!gregorian162(cal)) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    switch (t) {
    case 1: *num = cal; wsprintfA(a, "%lu", cal); MultiByteToWideChar(CP_ACP, 0, a, -1, b, cap); return 1;      /* CAL_ICALINTVALUE */
    case 2: MultiByteToWideChar(CP_ACP, 0, "Gregorian Calendar", -1, b, cap); return 1;                          /* CAL_SCALNAME */
    case 3: case 4: case 0x39: b[0] = 0; return 1;                                                               /* no eras */
    case 5: lt = LOCALE_SSHORTDATE; break;
    case 6: lt = LOCALE_SLONGDATE; break;
    case 0x2F: MultiByteToWideChar(CP_ACP, 0, "MMMM, yyyy", -1, b, cap); return 1;                               /* CAL_SYEARMONTH */
    case 0x38: MultiByteToWideChar(CP_ACP, 0, "MMMM dd", -1, b, cap); return 1;                                  /* CAL_SMONTHDAY */
    case 0x30: *num = tdy162(0, 0); wsprintfA(a, "%lu", *num); MultiByteToWideChar(CP_ACP, 0, a, -1, b, cap); return 1;
    default:
        if (t >= 7 && t <= 0xD) lt = LOCALE_SDAYNAME1 + (t - 7);
        else if (t >= 0xE && t <= 0x14) lt = LOCALE_SABBREVDAYNAME1 + (t - 0xE);
        else if (t >= 0x15 && t <= 0x20) lt = LOCALE_SMONTHNAME1 + (t - 0x15);
        else if (t >= 0x22 && t <= 0x2D) lt = LOCALE_SABBREVMONTHNAME1 + (t - 0x22);
        else if (t == 0x21 || t == 0x2E) return 1;                                                               /* no thirteenth month */
        else if (t >= 0x31 && t <= 0x37) { if (GLI(l, (LOCALE_SABBREVDAYNAME1 + (t - 0x31)) | u, b, cap) <= 0) return 0; b[2] = 0; return 1; }
        else { SetLastError(ERROR_INVALID_FLAGS); return 0; }
    }
    return GLI(l, lt | u, b, cap) > 0;
}
static int ginfo162(LCID l, DWORD cal, DWORD ty, void *data, int cch, LPDWORD val, int wide)
{
    WCHAR b[160]; DWORD n; int k;
    if (cch < 0 || ((ty & 0x20000000UL) && (data || cch || !val)) || (!(ty & 0x20000000UL) && val)) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    if (!cal162(l, cal, ty & ~0x60000000UL, b, 160, &n)) return 0;
    if (ty & 0x20000000UL) {                            /* CAL_RETURN_NUMBER */
        if ((ty & 0xFFFF) != 1 && (ty & 0xFFFF) != 0x30) { SetLastError(ERROR_INVALID_FLAGS); return 0; }
        *val = n; return 2;
    }
    if (!wide) return WideCharToMultiByte(CP_ACP, 0, b, -1, (LPSTR)data, cch, NULL, NULL);
    k = wl(b) + 1;
    if (!cch) return k;
    if (!data || cch < k) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; }
    memcpy(data, b, (size_t)k * 2);
    return k;
}
REXAPI int WINAPI rex_GetCalendarInfoW(LCID l, DWORD cal, DWORD ty, LPWSTR d, int cch, LPDWORD v) { return ginfo162(l, cal, ty, d, cch, v, 1); }
REXAPI int WINAPI rex_GetCalendarInfoA(LCID l, DWORD cal, DWORD ty, LPSTR d, int cch, LPDWORD v) { return ginfo162(l, cal, ty, d, cch, v, 0); }
static BOOL sinfo162(DWORD cal, DWORD ty, DWORD v)
{
    if (!gregorian162(cal) || (ty & 0xFFFF) != 0x30) return bad162(ERROR_INVALID_FLAGS);          /* CAL_ITWODIGITYEARMAX is all that can be set */
    if (v < 99 || v > 9999) return bad162(ERROR_INVALID_PARAMETER);
    return tdy162(1, v) ? TRUE : bad162(ERROR_ACCESS_DENIED);
}
static DWORD dec162(const WCHAR *s) { DWORD v = 0; while (s && *s >= '0' && *s <= '9') v = v * 10 + (*s++ - '0'); return v; }
REXAPI BOOL WINAPI rex_SetCalendarInfoW(LCID l, DWORD cal, DWORD ty, LPCWSTR s) { (void)l; return sinfo162(cal, ty, dec162(s)); }
REXAPI BOOL WINAPI rex_SetCalendarInfoA(LCID l, DWORD cal, DWORD ty, LPCSTR s) { WCHAR w[32]; (void)l; w[0] = 0; if (s) MultiByteToWideChar(CP_ACP, 0, s, -1, w, 32); return sinfo162(cal, ty, dec162(w)); }
static BOOL ecal162(void *f, LCID l, DWORD cal, DWORD ty, int kind)
{
    LIST162 x; WCHAR b[160]; DWORD n;
    if (cal == 0xFFFFFFFFUL) cal = 1;                   /* ENUM_ALL_CALENDARS: this one */
    if (!cal162(l, cal, ty & ~0x60000000UL, b, 160, &n)) return FALSE;
    x.n = 1; wc(x.s[0], b, 80);
    return run162(&x, f, kind, cal);
}
REXAPI BOOL WINAPI rex_EnumCalendarInfoW(void *f, LCID l, DWORD cal, DWORD ty) { return ecal162(f, l, cal, ty, 0); }
REXAPI BOOL WINAPI rex_EnumCalendarInfoA(void *f, LCID l, DWORD cal, DWORD ty) { return ecal162(f, l, cal, ty, 1); }
REXAPI BOOL WINAPI rex_EnumCalendarInfoExW(void *f, LCID l, DWORD cal, DWORD ty) { return ecal162(f, l, cal, ty, 2); }
REXAPI BOOL WINAPI rex_EnumCalendarInfoExA(void *f, LCID l, DWORD cal, DWORD ty) { return ecal162(f, l, cal, ty, 3); }

/* ---- the user's settings ------------------------------------------------ */
/* the names Control Panel writes them under (HKEY_CURRENT_USER\Control Panel\International) */
static const struct { WORD t; const char *n; } g_set[] = {
    { LOCALE_SLIST, "sList" }, { LOCALE_SDECIMAL, "sDecimal" }, { LOCALE_STHOUSAND, "sThousand" }, { LOCALE_IDIGITS, "iDigits" }, { LOCALE_ILZERO, "iLZero" },
    { LOCALE_SCURRENCY, "sCurrency" }, { LOCALE_ICURRDIGITS, "iCurrDigits" }, { LOCALE_ICURRENCY, "iCurrency" }, { LOCALE_INEGCURR, "iNegCurr" },
    { LOCALE_SDATE, "sDate" }, { LOCALE_STIME, "sTime" }, { LOCALE_SSHORTDATE, "sShortDate" }, { LOCALE_SLONGDATE, "sLongDate" }, { LOCALE_STIMEFORMAT, "sTimeFormat" },
    { LOCALE_S1159, "s1159" }, { LOCALE_S2359, "s2359" }, { LOCALE_ITIME, "iTime" }, { LOCALE_ITLZERO, "iTLZero" }, { LOCALE_IDATE, "iDate" }, { LOCALE_IMEASURE, "iMeasure" },
    { LOCALE_SGROUPING, "sGrouping" }, { LOCALE_SMONDECIMALSEP, "sMonDecimalSep" }, { LOCALE_SMONTHOUSANDSEP, "sMonThousandSep" }, { LOCALE_SMONGROUPING, "sMonGrouping" },
    { LOCALE_SPOSITIVESIGN, "sPositiveSign" }, { LOCALE_SNEGATIVESIGN, "sNegativeSign" }, { 0x1010, "iNegNumber" }, { 0x100C, "iFirstDayOfWeek" }, { 0x100D, "iFirstWeekOfYear" }, { 0x1009, "iCalendarType" }, { 0x1014, "NumShape" }, { 0x1003, "sTimeFormat" } };
REXAPI BOOL WINAPI rex_SetLocaleInfoW(LCID l, LCTYPE t, LPCWSTR s)
{
    static const WCHAR key[] = { 'C','o','n','t','r','o','l',' ','P','a','n','e','l','\\','I','n','t','e','r','n','a','t','i','o','n','a','l', 0 };
    HKEY k; WCHAR n[32]; LONG e; int i; const int c = (int)(sizeof g_set / sizeof g_set[0]);
    if (!s) return bad162(ERROR_INVALID_PARAMETER);
    if (l != LOCALE_USER_DEFAULT && l != GetUserDefaultLCID()) return bad162(ERROR_INVALID_PARAMETER);        /* the user's settings are those of his own locale */
    for (i = 0; i < c && g_set[i].t != (t & 0xFFFF); i++) ;
    if (i == c) return bad162(ERROR_INVALID_FLAGS);
    MultiByteToWideChar(CP_ACP, 0, g_set[i].n, -1, n, 32);
    e = RegOpenKeyExW(HKEY_CURRENT_USER, key, 0, KEY_WRITE, &k);
    if (!e) { e = RegSetValueExW(k, n, 0, REG_SZ, (const BYTE *)s, (DWORD)(wl(s) + 1) * 2); RegCloseKey(k); }
    return e ? bad162((DWORD)e) : TRUE;
}
REXAPI BOOL WINAPI rex_SetLocaleInfoA(LCID l, LCTYPE t, LPCSTR s) { WCHAR w[160]; if (!s || !MultiByteToWideChar(CP_ACP, 0, s, -1, w, 160)) return bad162(ERROR_INVALID_PARAMETER); return rex_SetLocaleInfoW(l, t & ~0x40000000UL, w); }

/* ---- languages and code pages ------------------------------------------- */
REXAPI BOOL WINAPI rex_EnumUILanguagesW(BOOL (CALLBACK *f)(LPWSTR, LONG_PTR), DWORD fl, LONG_PTR p)
{
    char a[8]; WCHAR w[8]; (void)fl;
    if (!f) return bad162(ERROR_INVALID_PARAMETER);
    wsprintfA(a, "%04x", (UINT)GetSystemDefaultLangID()); MultiByteToWideChar(CP_ACP, 0, a, -1, w, 8);
    f(w, p); return TRUE;
}
REXAPI BOOL WINAPI rex_EnumUILanguagesA(BOOL (CALLBACK *f)(LPSTR, LONG_PTR), DWORD fl, LONG_PTR p)
{ char a[8]; (void)fl; if (!f) return bad162(ERROR_INVALID_PARAMETER); wsprintfA(a, "%04x", (UINT)GetSystemDefaultLangID()); f(a, p); return TRUE; }
static BOOL ecp162(void *f, int wide)
{
    static const WORD c[] = { 37, 437, 500, 708, 720, 737, 775, 850, 852, 855, 857, 858, 860, 861, 862, 863, 864, 865, 866, 869, 874, 875, 932, 936, 949, 950, 1026,
                              1250, 1251, 1252, 1253, 1254, 1255, 1256, 1257, 1258, 1361, 10000, 10006, 10007, 10029, 10079, 10081, 20127, 20866, 21866, 28591, 28592, 28595, 28597, 28599, 65000, 65001 };
    int i; char a[8]; WCHAR w[8]; BOOL go;
    if (!f) return bad162(ERROR_INVALID_PARAMETER);
    for (i = 0; i < (int)(sizeof c / sizeof c[0]); i++) {
        if (!IsValidCodePage(c[i])) continue;
        wsprintfA(a, "%u", (UINT)c[i]); MultiByteToWideChar(CP_ACP, 0, a, -1, w, 8);
        go = wide ? ((EW)f)(w) : ((EA)f)(a);
        if (!go) break;
    }
    return TRUE;
}
REXAPI BOOL WINAPI rex_EnumSystemCodePagesW(void *f, DWORD fl) { (void)fl; return ecp162(f, 1); }
REXAPI BOOL WINAPI rex_EnumSystemCodePagesA(void *f, DWORD fl) { (void)fl; return ecp162(f, 0); }
static const char *const g_lg[] = { NULL, "Western Europe and United States", "Central Europe", "Baltic", "Greek", "Cyrillic", "Turkish", "Japanese", "Korean", "Traditional Chinese", "Simplified Chinese",
                                    "Thai", "Hebrew", "Arabic", "Vietnamese", "Indic", "Georgian", "Armenian" };
BOOL WINAPI rex_IsValidLanguageGroup(DWORD, DWORD);
static BOOL elg162(void *f, DWORD fl, LONG_PTR p, int wide)
{
    typedef BOOL (CALLBACK *PW)(DWORD, LPWSTR, LPWSTR, DWORD, LONG_PTR); typedef BOOL (CALLBACK *PA)(DWORD, LPSTR, LPSTR, DWORD, LONG_PTR);
    DWORD g; char a[8]; WCHAR w[8], nm[64]; BOOL go;
    if (!f) return bad162(ERROR_INVALID_PARAMETER);
    for (g = 1; g < sizeof g_lg / sizeof g_lg[0]; g++) {
        if (!rex_IsValidLanguageGroup(g, fl ? fl : 1)) continue;
        wsprintfA(a, "%lx", g); MultiByteToWideChar(CP_ACP, 0, a, -1, w, 8); MultiByteToWideChar(CP_ACP, 0, g_lg[g], -1, nm, 64);
        go = wide ? ((PW)f)(g, w, nm, 1, p) : ((PA)f)(g, a, (LPSTR)g_lg[g], 1, p);
        if (!go) break;
    }
    return TRUE;
}
REXAPI BOOL WINAPI rex_EnumSystemLanguageGroupsW(void *f, DWORD fl, LONG_PTR p) { return elg162(f, fl, p, 1); }
REXAPI BOOL WINAPI rex_EnumSystemLanguageGroupsA(void *f, DWORD fl, LONG_PTR p) { return elg162(f, fl, p, 0); }
