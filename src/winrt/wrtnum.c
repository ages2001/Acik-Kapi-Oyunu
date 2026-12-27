/*
 * wrtnum.c - RetroExtender's Windows Runtime: Windows.Globalization.NumberFormatting, fonts of a language
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Numbers as texts the way the user's Windows writes them (GetLocaleInfo:
 * decimal point, grouping, signs, currency), and back.  Digits other than
 * 0 to 9 (NumeralSystem) are kept as a setting and not written.
 */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "wrt.h"
#define NF "Windows.Globalization.NumberFormatting."
#define WGF "Windows.Globalization.Fonts."
static void loc(LCTYPE t, char *b, int cb, const char *def)  /* (Windows NT 3.1 has only the wide one) */
{
    WCHAR w[80]; int n = GetLocaleInfoW(GetUserDefaultLCID(), t, w, 80); if (n > 0) n = WideCharToMultiByte(CP_ACP, 0, w, -1, b, cb, NULL, NULL);
    if (n <= 0 || !b[0]) lstrcpyA(b, def); if (b[0] == '\xA0' && !b[1]) b[0] = ' ';
}
static int digits(double d, char *b, int *point)             /* the fewest digits that give the number back; *point: how many of them stand before the point; their number */
{
    char t[40], *e; int p, n = 0, x; const char *s; d = fabs(d); if (d == 0) { b[0] = '0'; b[1] = 0; *point = 1; return 1; }
    for (p = 14; p < 17; p++) { sprintf(t, "%.*e", p, d); if (strtod(t, NULL) == d) break; }
    if ((e = strchr(t, 'e')) == NULL) { b[0] = 0; *point = 0; return 0; } x = atoi(e + 1); for (s = t; s < e; s++) if (*s >= '0' && *s <= '9') b[n++] = *s;
    while (n > 1 && b[n - 1] == '0') n--; b[n] = 0; *point = x + 1; return n;
}
static int bad(double d) { DWORD w[2]; memcpy(w, &d, 8); if ((w[1] & 0x7FF00000UL) != 0x7FF00000UL) return 0; return (w[1] & 0xFFFFF) || w[0] ? 1 : (long)w[1] < 0 ? 3 : 2; }           /* 1 not a number, 2 without end, 3 the same, negative */
/* ---- rounding ---------------------------------------------------------------------------------------- */
static double rounded(double q, int how)                     /* to a whole number */
{
    double f = floor(q), r = q - f, eps = 1e-9 * (fabs(q) + 1) < 1e-6 ? 1e-9 * (fabs(q) + 1) : 1e-6; int half = fabs(r - 0.5) < eps, neg = q < 0; if (r < eps) return f; if (r > 1 - eps) return f + 1;
    switch (how) { case 1: return f; case 2: return f + 1; case 3: return neg ? f + 1 : f; case 4: return neg ? f : f + 1; case 5: return half ? f : r > 0.5 ? f + 1 : f; case 6: return half ? f + 1 : r > 0.5 ? f + 1 : f; case 7: return half ? neg ? f + 1 : f : r > 0.5 ? f + 1 : f;
    case 9: return half ? fmod(f, 2) == 0 ? f : f + 1 : r > 0.5 ? f + 1 : f; case 10: return half ? fmod(f, 2) == 0 ? f + 1 : f : r > 0.5 ? f + 1 : f; default: return half ? neg ? f : f + 1 : r > 0.5 ? f + 1 : f; }
}
static double round_by(WO *o, double d)
{
    int how = wrt_get_i(o, "RoundingAlgorithm", 8), n; double inc, p; if (bad(d) || d == 0) return d;
    if (!strcmp(NM(o->c->name), NF "IncrementNumberRounder")) { inc = wrt_get_d(o, "Increment", 1); if (inc <= 0) return d; if (inc < 1) { p = floor(1 / inc + 0.5); return rounded(d * p, how) / p; } return rounded(d / inc, how) * inc; }
    n = wrt_get_i(o, "SignificantDigits", 0); if (n <= 0) return d; p = pow(10, n - 1 - floor(log10(fabs(d)))); return rounded(d * p, how) / p;
}
static HRESULT WINAPI nr_i(WF *t, int v, int *out) { if (!out) return E_POINTER; *out = (int)round_by(t->o, v); return S_OK; }
static HRESULT WINAPI nr_u(WF *t, DWORD v, DWORD *out) { if (!out) return E_POINTER; *out = (DWORD)round_by(t->o, v); return S_OK; }
static HRESULT WINAPI nr_l(WF *t, LONGLONG v, LONGLONG *out) { if (!out) return E_POINTER; *out = (LONGLONG)round_by(t->o, (double)v); return S_OK; }
static HRESULT WINAPI nr_f(WF *t, float v, float *out) { if (!out) return E_POINTER; *out = (float)round_by(t->o, v); return S_OK; }
static HRESULT WINAPI nr_d(WF *t, double v, double *out) { if (!out) return E_POINTER; *out = round_by(t->o, v); return S_OK; }
/* ---- writing ------------------------------------------------------------------------------------------- */
static HS made(WO *o, int neg, const char *d, int n, int pt)            /* d: n digits, pt of them before the point */
{
    char b[900], point[8], sep[8], grp[16], sign[8], cur[16], t[20]; int k = 0, i, z, mi = wrt_get_i(o, "IntegerDigits", 1), mf = wrt_get_i(o, "FractionDigits", 0), sig = wrt_get_i(o, "SignificantDigits", 0), f, g = 3, first = 1, left; const char *c = NM(o->c->name); int pct = strstr(c, "Percent") ? 1 : strstr(c, "Permille") ? 2 : strstr(c, "Currency") ? 3 : 0;
    loc(pct == 3 ? LOCALE_SMONDECIMALSEP : LOCALE_SDECIMAL, point, sizeof point, "."); loc(pct == 3 ? LOCALE_SMONTHOUSANDSEP : LOCALE_STHOUSAND, sep, sizeof sep, ","); loc(LOCALE_SGROUPING, grp, sizeof grp, "3;0"); loc(LOCALE_SNEGATIVESIGN, sign, sizeof sign, "-"); g = grp[0] >= '1' && grp[0] <= '9' ? grp[0] - '0' : 3;
    f = n > pt ? n - pt : 0; if (sig && sig - (pt > 0 ? pt : 0) > mf) mf = sig - (pt > 0 ? pt : 0); if (f < mf) f = mf; z = pt > mi ? pt : mi; if (z > 400) z = 400; if (f > 100) f = 100;
    if (neg) { lstrcpyA(b, sign); k = lstrlenA(b); }
    if (pct == 3) { HS cc = wrt_get_s(o, "Currency"); char own[8]; hs_to_a(cc, t, sizeof t); loc(LOCALE_SINTLSYMBOL, own, sizeof own, "USD"); if (!strncmp(own, t, 3)) loc(LOCALE_SCURRENCY, cur, sizeof cur, "$"); else if (!strcmp(t, "USD")) lstrcpyA(cur, "$"); else if (!strcmp(t, "EUR")) lstrcpyA(cur, "\x80"); else wsprintfA(cur, "%.3s ", (LPSTR)t); lstrcpyA(b + k, cur); k += lstrlenA(cur); }
    for (i = z; i > 0; i--) { left = i; if (!first && wrt_get_i(o, "IsGrouped", 0) && left % g == 0) { lstrcpyA(b + k, sep); k += lstrlenA(sep); } first = 0; b[k++] = i > pt || pt - i >= n ? '0' : d[pt - i]; }
    if (f || wrt_get_i(o, "IsDecimalPointAlwaysDisplayed", 0)) { lstrcpyA(b + k, point); k += lstrlenA(point); }
    for (i = 0; i < f; i++) b[k++] = pt + i < 0 || pt + i >= n ? '0' : d[pt + i];
    if (pct == 1) b[k++] = '%'; else if (pct == 2) b[k++] = '\x89'; b[k] = 0; return hs_a(b);
}
static HRESULT write_d(WO *o, double v, HS *out)
{
    static const WCHAR inf[] = { '-', 0x221E, 0 }; char d[40]; int n, pt; WO *r = wo_of(wrt_get_o(o, "NumberRounder")); void *ru = wrt_get_o(o, "NumberRounder"); DWORD w[2]; const char *c = NM(o->c->name); if (!out) return E_POINTER; *out = NULL;
    if (r) v = round_by(r, v); else if (ru) { double q; void *p = NULL; if (SUCCEEDED(QI(ru, wrt_iid(NF "INumberRounder"), &p)) && p) { if (SUCCEEDED(((HRESULT (WINAPI *)(void *, double, double *))VT(p)[11])(p, v, &q))) v = q; RELEASE(p); } }
    if ((n = bad(v)) != 0) { *out = n == 1 ? hs_a("NaN") : hs_new(inf + (n == 2), -1); return S_OK; }
    if (strstr(c, "Currency") && !r) { double p = pow(10, wrt_get_i(o, "FractionDigits", 2)); v = rounded(v * p, 8) / p; }
    memcpy(w, &v, 8); n = digits(v, d, &pt); if (strstr(c, "Percent")) pt += 2; else if (strstr(c, "Permille")) pt += 3;
    *out = made(o, v < 0 || (v == 0 && (long)w[1] < 0 && wrt_get_i(o, "IsZeroSigned", 0)), d, n, pt); return S_OK;
}
static HRESULT write_l(WO *o, ULONGLONG v, int neg, HS *out)
{
    char d[40], r[40]; int n = 0, i, pt; const char *c = NM(o->c->name); if (!out) return E_POINTER; if (wrt_get_o(o, "NumberRounder")) return write_d(o, neg ? -(double)(LONGLONG)v : (double)(LONGLONG)v, out);
    do { r[n++] = (char)('0' + (int)(v % 10)); v /= 10; } while (v); for (i = 0; i < n; i++) d[i] = r[n - 1 - i]; pt = n; if (strstr(c, "Percent")) pt += 2; else if (strstr(c, "Permille")) pt += 3; *out = made(o, neg, d, n, pt); return S_OK;
}
static HRESULT WINAPI nf_i(WF *t, LONGLONG v, HS *out) { return write_l(t->o, v < 0 ? (ULONGLONG)-v : (ULONGLONG)v, v < 0, out); }
static HRESULT WINAPI nf_u(WF *t, ULONGLONG v, HS *out) { return write_l(t->o, v, 0, out); }
static HRESULT WINAPI nf_d(WF *t, double v, HS *out) { return write_d(t->o, v, out); }
/* ---- reading -------------------------------------------------------------------------------------------- */
static int parse(WO *o, HS s, double *v, ULONGLONG *l, int *neg)        /* 0 not a number, 1 a whole one, 2 with a fraction */
{
    char b[400], t[400], point[8], sep[8], sign[8]; const char *p = b, *c = NM(o->c->name); int k = 0, frac = 0, any = 0, L; hs_to_a(s, b, sizeof b); loc(LOCALE_SDECIMAL, point, sizeof point, "."); loc(LOCALE_STHOUSAND, sep, sizeof sep, ","); loc(LOCALE_SNEGATIVESIGN, sign, sizeof sign, "-");
    while (*p == ' ') p++; *neg = 0; *l = 0; L = lstrlenA(sign); if (!strncmp(p, sign, L)) { *neg = 1; p += L; } else if (*p == '-') { *neg = 1; p++; }
    for (; *p; ) { if (*p >= '0' && *p <= '9') { t[k++] = *p; any = 1; if (!frac) *l = *l * 10 + (*p - '0'); p++; } else if (!frac && !strncmp(p, point, lstrlenA(point))) { frac = 1; t[k++] = '.'; p += lstrlenA(point); } else if (!frac && any && !strncmp(p, sep, lstrlenA(sep))) { if (!wrt_get_i(o, "IsGrouped", 0)) return 0; p += lstrlenA(sep); } else break; }
    t[k] = 0; while (*p == ' ') p++; if (strstr(c, "Percent") && *p == '%') p++; else if (strstr(c, "Permille") && *p == '\x89') p++; if (*p || !any) return 0;
    *v = strtod(t, NULL); if (strstr(c, "Percent")) *v /= 100; else if (strstr(c, "Permille")) *v /= 1000; if (*neg) *v = -*v; return frac ? 2 : 1;
}
static HRESULT ref_out(const char *type, int pt, const void *v, void **out) { void *u = NULL; const MIF *i = wm_gen("Windows.Foundation.IReference`1", type); HRESULT hr = wrt_box(pt, v, &u); if (SUCCEEDED(hr) && i) hr = QI(u, &i->iid, out); if (u) RELEASE(u); return hr; }
static HRESULT WINAPI np_i(WF *t, HS s, void **out) { double v; ULONGLONG l; LONGLONG q; int n; if (!out) return E_POINTER; *out = NULL; if (parse(t->o, s, &v, &l, &n) != 1) return S_OK; q = n ? -(LONGLONG)l : (LONGLONG)l; return ref_out("Int64", PT_I8, &q, out); }
static HRESULT WINAPI np_u(WF *t, HS s, void **out) { double v; ULONGLONG l; int n; if (!out) return E_POINTER; *out = NULL; if (parse(t->o, s, &v, &l, &n) != 1 || n) return S_OK; return ref_out("UInt64", PT_U8, &l, out); }
static HRESULT WINAPI np_d(WF *t, HS s, void **out) { double v; ULONGLONG l; int n; if (!out) return E_POINTER; *out = NULL; if (!parse(t->o, s, &v, &l, &n)) return S_OK; return ref_out("Double", PT_F8, &v, out); }
/* ---- the classes ------------------------------------------------------------------------------------------ */
static HRESULT init(WO *o)
{
    char b[40]; HS h; BYTE no = 0; WO *l = wv_view("String"); const char *c = NM(o->c->name); if (strstr(c, "Rounder")) { wrt_put_i(o, "RoundingAlgorithm", 8); if (strstr(c, "Increment")) wrt_put_d(o, "Increment", 1); return S_OK; }
    wrt_language(b); h = hs_a(b); if (l) wv_add(l, &h); wrt_put_own(o, "Languages", l); wrt_put_s(o, "ResolvedLanguage", h); hs_del(h);
    h = hs_a("Latn"); wrt_put_s(o, "NumeralSystem", h); hs_del(h); loc(LOCALE_SISO3166CTRYNAME, b, sizeof b, "US"); h = hs_a(b); wrt_put_s(o, "GeographicRegion", h); wrt_put_s(o, "ResolvedGeographicRegion", h); hs_del(h);
    wrt_put_i(o, "IntegerDigits", 1); wrt_put_i(o, "FractionDigits", strstr(c, "Permille") ? 0 : 2); wrt_put_i(o, "SignificantDigits", 0); wrt_put(o, "IsGrouped", 'b', &no, 1); wrt_put(o, "IsDecimalPointAlwaysDisplayed", 'b', &no, 1); wrt_put(o, "IsZeroSigned", 'b', &no, 1);
    return S_OK;
}
#define RAW(name) static HRESULT WINAPI name(const WTH *h, DWORD *a)
RAW(nf_make)                                                 /* (languages, region), (currency), (currency, languages, region) */
{
    const char *n = NM(h->m->name); int cur = strstr(n, "Currency") != NULL, ctx = strstr(n, "Context") != NULL, at = cur ? ctx ? 4 : 2 : 3; WO *o; HS r = cur ? ctx ? (HS)a[3] : NULL : (HS)a[2]; if (!a[at]) return E_POINTER; *(void **)a[at] = NULL;
    if ((o = wo_new(cur ? NF "CurrencyFormatter" : strstr(n, "Percent") ? NF "PercentFormatter" : strstr(n, "Permille") ? NF "PermilleFormatter" : NF "DecimalFormatter")) == NULL) return E_OUTOFMEMORY; if (cur) wrt_put_s(o, "Currency", (HS)a[1]); if (r) wrt_put_s(o, "GeographicRegion", r);
    return wo_out(o, (void *)a[at]);
}
static HRESULT WINAPI tr_num(WF *t, HS s, HS *out) { (void)t; if (!out) return E_POINTER; *out = hs_dup(s); return S_OK; }
/* LanguageFontGroup: the fonts are those the XAML part draws with */
static HRESULT font_of(WO *g, const char *key) { WO *o = wo_new(WGF "LanguageFont"); HS h; WORD w = strstr(key, "Heading") || strstr(key, "Title") ? 300 : 400; if (!o) return E_OUTOFMEMORY; o->bag = 1; h = hs_a(strstr(key, "Fixed") ? "Courier New" : strstr(key, "Traditional") ? "Times New Roman" : "Segoe UI"); wrt_put_s(o, "FontFamily", h); hs_del(h); wrt_put(o, "FontWeight", 'v', &w, 2); wrt_put_i(o, "FontStretch", 5); wrt_put_i(o, "FontStyle", 0); wrt_put_d(o, "ScaleFactor", 100); wrt_put_own(g, key, o); return S_OK; }
RAW(fg_make) { static const char *const K[] = { "UITextFont", "UIHeadingFont", "UITitleFont", "UICaptionFont", "UINotificationHeadingFont", "TraditionalDocumentFont", "ModernDocumentFont", "DocumentHeadingFont", "FixedWidthTextFont", "DocumentAlternate1Font", "DocumentAlternate2Font" }; WO *g; int i; (void)h; if (!a[2]) return E_POINTER; *(void **)a[2] = NULL; if ((g = wo_new(WGF "LanguageFontGroup")) == NULL) return E_OUTOFMEMORY; g->bag = 1; for (i = 0; i < 11; i++) font_of(g, K[i]); return wo_out(g, (void *)a[2]); }

static HRESULT WINAPI cu_round(WF *t, int how)               /* ApplyRoundingForCurrency: to the smallest coin */
{
    static const char Z[] = "JPY KRW VND CLP ISK UGX XAF XOF XPF PYG RWF KMF GNF DJF BIF VUV", T[] = "KWD BHD OMR JOD TND IQD LYD"; char b[16]; int d; WO *r; double inc; hs_to_a(wrt_get_s(t->o, "Currency"), b, sizeof b); d = b[0] && strstr(Z, b) ? 0 : b[0] && strstr(T, b) ? 3 : 2;
    wrt_put_i(t->o, "FractionDigits", d); if ((r = wo_new(NF "IncrementNumberRounder")) == NULL) return E_OUTOFMEMORY; inc = d == 0 ? 1.0 : d == 3 ? 0.001 : 0.01; wrt_put_d(r, "Increment", inc); wrt_put_i(r, "RoundingAlgorithm", how); wrt_put_own(t->o, "NumberRounder", r); return S_OK;
}
static const WM M_CU2[] = { { "ApplyRoundingForCurrency", (void *)cu_round }, { NULL, NULL } };
static const WM M_NF[] = { { "Format#6", (void *)nf_i }, { "Format#7", (void *)nf_u }, { "Format#8", (void *)nf_d }, { NULL, NULL } };
static const WM M_NF2[] = { { "FormatInt", (void *)nf_i }, { "FormatUInt", (void *)nf_u }, { "FormatDouble", (void *)nf_d }, { NULL, NULL } };
static const WM M_NP[] = { { "ParseInt", (void *)np_i }, { "ParseUInt", (void *)np_u }, { "ParseDouble", (void *)np_d }, { NULL, NULL } };
static const WM M_NR[] = { { "RoundInt32", (void *)nr_i }, { "RoundUInt32", (void *)nr_u }, { "RoundInt64", (void *)nr_l }, { "RoundUInt64", (void *)nr_l }, { "RoundSingle", (void *)nr_f }, { "RoundDouble", (void *)nr_d }, { NULL, NULL } };
static const WM M_MK[] = { { "*", (void *)nf_make }, { NULL, NULL } };
static const WM M_TR[] = { { "TranslateNumerals", (void *)tr_num }, { NULL, NULL } };
static const WM M_FG[] = { { "CreateLanguageFontGroup", (void *)fg_make }, { NULL, NULL } };
const WI wrt_i_num[] = {
    { NF "ICurrencyFormatter2", M_CU2, 0 },
    { NF "INumberFormatter", M_NF, 0 }, { NF "INumberFormatter2", M_NF2, 0 }, { NF "INumberParser", M_NP, 0 }, { NF "INumberRounder", M_NR, 0 }, { NF "IDecimalFormatterFactory", M_MK, 1 }, { NF "IPercentFormatterFactory", M_MK, 1 }, { NF "IPermilleFormatterFactory", M_MK, 1 }, { NF "ICurrencyFormatterFactory", M_MK, 1 }, { NF "INumeralSystemTranslator", M_TR, 0 },
    { WGF "ILanguageFontGroupFactory", M_FG, 1 }, { NULL, NULL, 0 } };
const WC wrt_c_num[] = { { NF "*", init, 1 }, { NULL, NULL, 0 } };
