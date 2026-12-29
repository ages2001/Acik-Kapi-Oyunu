/*
 * wrtdate.c - RetroExtender's Windows Runtime: Windows.Globalization.Calendar, DateTimeFormatting, Language
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Days, months and hours as the user's Windows writes them (GetLocaleInfo).
 * The calendar is the Gregorian one, zones go by their IANA names (wrtzones.h,
 * the rules of today for every year); what is asked for beyond that is refused,
 * not answered wrongly.
 */
#include <stdio.h>
#include <stdlib.h>
#include "wrt.h"
#define WG "Windows.Globalization."
#define WGD "Windows.Globalization.DateTimeFormatting."
#define SEC 10000000L
typedef LONGLONG TK;
#define DAYT ((TK)86400 * SEC)

/* ---- days ---------------------------------------------------------------------------------------- */
static long days_of(int y, int m, int d)                     /* since 1 January 1601 */
{ static const int c[] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 }; long k = y - 1601L; k = k * 365 + (y - 1) / 4 - (y - 1) / 100 + (y - 1) / 400 - 388; return k + c[m - 1] + (m > 2 && ((!(y % 4) && y % 100) || !(y % 400))) + d - 1; }
static int leap(int y) { return (!(y % 4) && y % 100) || !(y % 400); }
static int mdays(int y, int m) { static const BYTE c[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 }; return c[m - 1] + (m == 2 && leap(y)); }
typedef struct { int y, m, d, wd, h, n, s; long ns; } DT;   /* wd: 0 Sunday; ns: 100 nanoseconds */
static void split(TK t, DT *o)
{
    long k, r; int y; TK q = t / DAYT, z = t % DAYT; if (z < 0) { z += DAYT; q--; } k = (long)q; o->wd = (int)(((k + 1) % 7 + 7) % 7); y = (int)(1601 + k / 366); while (days_of(y + 1, 1, 1) <= k) y++; while (days_of(y, 1, 1) > k) y--;
    r = k - days_of(y, 1, 1); for (o->m = 1; r >= mdays(y, o->m); o->m++) r -= mdays(y, o->m); o->y = y; o->d = (int)r + 1; o->ns = (long)(z % SEC); r = (long)(z / SEC); o->h = r / 3600; o->n = r / 60 % 60; o->s = r % 60;
}
static TK join(const DT *t) { return (TK)days_of(t->y, t->m, t->d) * DAYT + (TK)(t->h * 3600L + t->n * 60L + t->s) * SEC + t->ns; }
static TK rule(int y, const SYSTEMTIME *s)                   /* when summer or winter time begins in that year, in local time */
{
    DT t; long k; int w; memset(&t, 0, sizeof t); t.y = y; t.m = s->wMonth; t.d = 1; t.h = s->wHour; t.n = s->wMinute; if (s->wYear) { t.d = s->wDay; return join(&t); }
    k = days_of(y, t.m, 1); w = (int)(((k + 1) % 7 + 7) % 7); t.d = 1 + (s->wDayOfWeek - w + 7) % 7 + (s->wDay - 1) * 7; while (t.d > mdays(y, t.m)) t.d -= 7; return join(&t);
}
static long bias(TK t, int utc, int *dst)                    /* what local time is behind UTC then, in minutes; t: UTC (utc) or local */
{
    TIME_ZONE_INFORMATION z; DT d; TK a, b, x; int on; *dst = 0; memset(&z, 0, sizeof z); if (GetTimeZoneInformation(&z) == 0xFFFFFFFFUL) return 0; if (!z.DaylightDate.wMonth || !z.StandardDate.wMonth) return z.Bias + z.StandardBias;
    x = utc ? t - (TK)(z.Bias + z.StandardBias) * 60 * SEC : t; split(x, &d); a = rule(d.y, &z.DaylightDate); b = rule(d.y, &z.StandardDate); if (utc) b -= (TK)(z.StandardBias - z.DaylightBias) * 60 * SEC;          /* (in standard time) */
    on = a < b ? x >= a && x < b : x >= a || x < b; *dst = on; return z.Bias + (on ? z.DaylightBias : z.StandardBias);
}
/* zones: 0 the computer's own, 1 UTC, from 2 on those of ZN[] */
#include "wrtzones.h"
#define NZN ((int)(sizeof ZN / sizeof ZN[0]))
static TK zrule(int y, int m, int wd, int week, int min) { SYSTEMTIME s; memset(&s, 0, sizeof s); s.wMonth = (WORD)m; s.wDayOfWeek = (WORD)wd; s.wDay = (WORD)week; return rule(y, &s) + (TK)min * 60 * SEC; }
static long zbias(TK t, int utc, int *dst, int zone)
{
    DT d; TK a, b, x; int on, i; if (!zone) return bias(t, utc, dst); *dst = 0; if (zone == 1) return 0; i = ZN[zone - 2].r; if (!ZR[i].m1) return ZR[i].std;
    x = utc ? t - (TK)ZR[i].std * 60 * SEC : t; split(x, &d); a = zrule(d.y, ZR[i].m1, ZR[i].w1, ZR[i].k1, ZR[i].t1); b = zrule(d.y, ZR[i].m2, ZR[i].w2, ZR[i].k2, ZR[i].t2); if (utc) b += (TK)ZR[i].dst * 60 * SEC;
    on = a < b ? x >= a && x < b : x >= a || x < b; *dst = ZR[i].dst < 0 ? on : !on; return ZR[i].std + (on ? ZR[i].dst : 0);          /* (Ireland's "summer time" is the winter's, one hour back) */
}
static TK to_local(TK t, int zone, int *dst) { return t - (TK)zbias(t, 1, dst, zone) * 60 * SEC; }
static TK to_utc(TK t, int zone) { int d; return t + (TK)zbias(t, 0, &d, zone) * 60 * SEC; }
static int own_zone(void)                                    /* the computer's own among ZN[]: by the name Windows has for it, else by its rules; 1: none */
{
    static int got; TIME_ZONE_INFORMATION z; char n[64]; int i, k, r; if (got) return got; memset(&z, 0, sizeof z); if (GetTimeZoneInformation(&z) == 0xFFFFFFFFUL) return got = 1; WideCharToMultiByte(CP_ACP, 0, z.StandardName, -1, n, 63, NULL, NULL); n[63] = 0;
    for (i = 0; i < (int)(sizeof ZW / sizeof ZW[0]); i++) if (!lstrcmpiA(ZW[i].w, n)) for (k = 0; k < NZN; k++) if (!strcmp(ZN[k].n, ZW[i].n)) return got = k + 2;
    for (i = 0; i < (int)(sizeof ZW / sizeof ZW[0]); i++) for (k = 0; k < NZN; k++) if (!strcmp(ZN[k].n, ZW[i].n)) { r = ZN[k].r; if (ZR[r].std == z.Bias + z.StandardBias && (z.DaylightDate.wMonth ? ZR[r].m1 == z.DaylightDate.wMonth && ZR[r].m2 == z.StandardDate.wMonth : !ZR[r].m1)) return got = k + 2; }
    for (k = 0; k < NZN; k++) if (!strncmp(ZN[k].n, "Etc/GMT", 7) && ZR[ZN[k].r].std == z.Bias + z.StandardBias) return got = k + 2;
    return got = 1;
}
static void zone_name(int zone, int dst, int brief, char *b) /* "Pacific Daylight Time", "PDT" */
{
    int w = zone < 2 ? 255 : ZN[zone - 2].w; const char *q, *s; b[0] = 0; if (zone < 2) { lstrcpyA(b, "UTC"); return; } if (brief || w == 255) { lstrcpyA(b, dst && ZR[ZN[zone - 2].r].b[0] ? ZR[ZN[zone - 2].r].b : ZR[ZN[zone - 2].r].a); return; }
    s = ZW[w].w; if (dst && (q = strstr(s, "Standard")) != NULL) { memcpy(b, s, q - s); lstrcpyA(b + (q - s), "Daylight"); lstrcatA(b, q + 8); } else lstrcpyA(b, s);
}
TK wrt_now(void) { FILETIME f; TK t; SYSTEMTIME s; GetSystemTime(&s); SystemTimeToFileTime(&s, &f); memcpy(&t, &f, 8); return t; }

/* ---- texts of the user's Windows ---------------------------------------------------------------------- */
static int li(LCTYPE t, WCHAR *w, int n) { int k = GetLocaleInfoW(GetUserDefaultLCID(), t, w, n); if (k <= 0) { w[0] = 0; return 0; } return k - 1; }
static void name(LCTYPE first, int i, WCHAR *w, int n) { if (!li(first + i, w, n)) w[0] = 0; }          /* LOCALE_SDAYNAME1 is Monday, LOCALE_SMONTHNAME1 January */
static int h24(void) { WCHAR w[8]; li(0x23, w, 8); return w[0] == '1'; }           /* LOCALE_ITIME */
static void half(int pm, WCHAR *w, int n) { if (!li(pm ? 0x29 : 0x28, w, n)) { w[0] = pm ? 'P' : 'A'; w[1] = 'M'; w[2] = 0; } }
typedef struct { WCHAR b[400]; int n; } OUTB;
static void ch(OUTB *o, WCHAR c) { if (o->n < 398) { o->b[o->n++] = c; o->b[o->n] = 0; } }
static void st(OUTB *o, const WCHAR *w) { while (*w) ch(o, *w++); }
static void as(OUTB *o, const char *s) { while (*s) ch(o, (WCHAR)(BYTE)*s++); }
static void nu(OUTB *o, long v, int width) { char b[20]; sprintf(b, "%0*ld", width, v); as(o, b); }
static int run(const WCHAR *p) { int n = 1; while (p[n] == p[0]) n++; return n; }
static void picture(OUTB *o, const WCHAR *p, const DT *t, int k24)          /* "dddd, d MMMM yyyy", "HH:mm:ss tt" ('...' as it is) */
{
    WCHAR w[80]; int n, h; while (*p) {
        n = run(p); w[0] = 0;
        switch (*p) {
        case '\'': for (p++; *p && *p != '\''; p++) ch(o, *p); if (*p) p++; continue;
        case 'd': if (n < 3) nu(o, t->d, n); else { name(n == 3 ? 0x31 : 0x2A, (t->wd + 6) % 7, w, 80); st(o, w); } break;
        case 'M': if (n < 3) nu(o, t->m, n); else { name(n == 3 ? 0x44 : 0x38, t->m - 1, w, 80); st(o, w); } break;
        case 'y': if (n < 3) nu(o, t->y % 100, 2); else nu(o, t->y, 4); break;
        case 'h': case 'H': h = t->h; if (k24 < 0 ? *p == 'h' : !k24) h = (h + 11) % 12 + 1; nu(o, h, n > 2 ? 2 : n); break;
        case 'm': nu(o, t->n, n > 2 ? 2 : n); break; case 's': nu(o, t->s, n > 2 ? 2 : n); break;
        case 't': if (k24 == 1) { while (o->n && o->b[o->n - 1] == ' ') o->b[--o->n] = 0; } else { half(t->h >= 12, w, 80); if (n == 1) w[1] = 0; st(o, w); } break;
        case 'g': break;
        default: ch(o, *p); n = 1;
        }
        p += n;
    }
}

/* ---- Calendar -------------------------------------------------------------------------------------------- */
typedef struct { TK t; int zone, h12; } CALD;                 /* t: local time; zone: 1 UTC */
#define RAW(name) static HRESULT WINAPI name(const WTH *h, DWORD *a)
#define SELF (((WF *)a[0])->o)
static void d_end(WO *o) { wrt_free(o->d); o->d = NULL; }
static HRESULT ca_init(WO *o) { CALD *c = (CALD *)wrt_alloc(sizeof *c); int d; if (!c) return E_OUTOFMEMORY; o->d = c; o->fin = d_end; c->h12 = !h24(); c->t = to_local(wrt_now(), 0, &d); return S_OK; }
static HRESULT outs(DWORD p, const char *s) { if (!p) return E_POINTER; *(HS *)p = hs_a(s); return S_OK; }
static HRESULT outw(DWORD p, const WCHAR *w) { if (!p) return E_POINTER; *(HS *)p = hs_new(w, -1); return S_OK; }
static HRESULT outn(DWORD p, long v, int width) { char b[24]; sprintf(b, "%0*ld", width > 0 && width < 20 ? width : 1, v); return outs(p, b); }
static HRESULT months(CALD *c, long n) { DT t; long k; split(c->t, &t); k = t.y * 12L + t.m - 1 + n; if (k < 1601L * 12 || k >= 10000L * 12) return E_INVALIDARG; t.y = (int)(k / 12); t.m = (int)(k % 12) + 1; if (t.d > mdays(t.y, t.m)) t.d = mdays(t.y, t.m); c->t = join(&t); return S_OK; }
static HRESULT lang_list(DWORD p) { WO *v = wv_view("String"); char b[32]; HS h; if (!p) return E_POINTER; *(void **)p = NULL; if (!v) return E_OUTOFMEMORY; wrt_language(b); h = hs_a(b); wv_add(v, &h); hs_del(h); return wo_out(v, (void *)p); }
static int zone_of(HS s) { if (hs_isa(s, "Etc/UTC") || hs_isa(s, "UTC") || hs_isa(s, "Etc/GMT") || hs_isa(s, "GMT") || hs_isa(s, "Etc/Universal")) return 1; { char b[80]; int i; hs_to_a(s, b, sizeof b); for (i = 0; i < NZN; i++) if (!lstrcmpiA(ZN[i].n, b)) return i + 2; } return -1; }
RAW(ca)
{
    CALD *c = (CALD *)SELF->d, *q; DT t; int s = SLOT(h), k; WCHAR w[80]; WO *o; long n = (long)a[1]; if (!c) return E_FAIL; split(c->t, &t); k = c->h12 ? (t.h + 11) % 12 + 1 : t.h;
#define I(v) do { if (!a[1]) return E_POINTER; *(int *)a[1] = (int)(v); return S_OK; } while (0)
#define PUT(f, lo, hi) do { if (n < (lo) || n > (hi)) return E_INVALIDARG; t.f = (int)n; c->t = join(&t); return S_OK; } while (0)
    switch (s) {
    case 6: if (!a[1]) return E_POINTER; if ((o = wo_new(WG "Calendar")) == NULL) return E_OUTOFMEMORY; memcpy(o->d, c, sizeof *c); return wo_out(o, (void *)a[1]);
    case 7: c->t = 0; return S_OK; case 8: t.y = 9999; t.m = 12; t.d = 31; t.h = 23; t.n = t.s = 59; t.ns = SEC - 1; c->t = join(&t); return S_OK;
    case 9: return lang_list(a[1]); case 10: return outs(a[1], "Latn"); case 11: return hs_isa((HS)a[1], "Latn") ? S_OK : E_NOTIMPL;
    case 12: return outs(a[1], "GregorianCalendar"); case 13: if (hs_isa((HS)a[1], "GregorianCalendar")) return S_OK; { char b[60]; hs_to_a((HS)a[1], b, sizeof b); wrt_once("only the Gregorian calendar is there, not", b); } return E_NOTIMPL;
    case 14: return outs(a[1], c->h12 ? "12HourClock" : "24HourClock"); case 15: if (hs_isa((HS)a[1], "12HourClock")) c->h12 = 1; else if (hs_isa((HS)a[1], "24HourClock")) c->h12 = 0; else return E_INVALIDARG; return S_OK;
    case 16: { TK u = to_utc(c->t, c->zone); if (!a[1]) return E_POINTER; memcpy((void *)a[1], &u, 8); return S_OK; } case 17: { TK u; int d; memcpy(&u, a + 1, 8); c->t = to_local(u, c->zone, &d); return S_OK; } case 18: { int d; c->t = to_local(wrt_now(), c->zone, &d); return S_OK; }
    case 19: case 20: case 21: case 22: I(1); case 23: return n == 1 ? S_OK : E_INVALIDARG; case 24: return n ? E_INVALIDARG : S_OK; case 25: return outs(a[1], "A.D."); case 26: return outs(a[2], "A.D.");
    case 27: I(1601); case 28: I(9999); case 29: I(9999 - 1601 + 1); case 30: I(t.y); case 31: if (n < 1601 || n > 9999) return E_INVALIDARG; t.y = (int)n; if (t.d > mdays(t.y, t.m)) t.d = mdays(t.y, t.m); c->t = join(&t); return S_OK; case 32: return months(c, n * 12);
    case 33: return outn(a[1], t.y, 1); case 34: return outn(a[2], n == 2 ? t.y % 100 : t.y, (int)n); case 35: return outn(a[2], t.y, (int)n);
    case 36: I(1); case 37: case 38: I(12); case 39: I(t.m); case 40: if (n < 1 || n > 12) return E_INVALIDARG; t.m = (int)n; if (t.d > mdays(t.y, t.m)) t.d = mdays(t.y, t.m); c->t = join(&t); return S_OK; case 41: return months(c, n);
    case 42: case 44: name(0x38, t.m - 1, w, 80); return outw(a[1], w); case 43: case 45: name(0x44, t.m - 1, w, 80); return outw(a[2], w); case 46: return outn(a[1], t.m, 1); case 47: return outn(a[2], t.m, (int)n);
    case 48: c->t += (TK)n * 7 * DAYT; return S_OK; case 49: I(1); case 50: case 51: I(mdays(t.y, t.m)); case 52: I(t.d); case 53: PUT(d, 1, mdays(t.y, t.m)); case 54: c->t += (TK)n * DAYT; return S_OK; case 55: return outn(a[1], t.d, 1); case 56: return outn(a[2], t.d, (int)n);
    case 57: I(t.wd); case 58: case 60: name(0x2A, (t.wd + 6) % 7, w, 80); return outw(a[1], w); case 59: case 61: name(0x31, (t.wd + 6) % 7, w, 80); return outw(a[2], w);
    case 62: I(1); case 63: case 64: I(c->h12 ? 2 : 1); case 65: I(c->h12 && t.h >= 12 ? 2 : 1); case 66: if (!c->h12) return n == 1 ? S_OK : E_INVALIDARG; if (n < 1 || n > 2) return E_INVALIDARG; t.h = t.h % 12 + (n == 2 ? 12 : 0); c->t = join(&t); return S_OK; case 67: c->t += (TK)n * (c->h12 ? DAYT / 2 : DAYT); return S_OK;
    case 68: half(t.h >= 12, w, 80); return outw(a[1], c->h12 ? w : L""); case 69: half(t.h >= 12, w, 80); return outw(a[2], c->h12 ? w : L"");
    case 70: I(c->h12 ? 12 : 0); case 71: I(c->h12 ? 11 : 23); case 72: I(c->h12 ? 12 : 24); case 73: I(k); case 74: if (c->h12) { if (n < 1 || n > 12) return E_INVALIDARG; t.h = (int)(n % 12) + (t.h >= 12 ? 12 : 0); c->t = join(&t); return S_OK; } PUT(h, 0, 23);
    case 75: c->t = to_utc(c->t, c->zone) + (TK)n * 3600 * SEC; { int d; c->t = to_local(c->t, c->zone, &d); } return S_OK; case 76: return outn(a[1], k, 1); case 77: return outn(a[2], k, (int)n);
    case 78: I(t.n); case 79: PUT(n, 0, 59); case 80: c->t += (TK)n * 60 * SEC; return S_OK; case 81: return outn(a[1], t.n, 1); case 82: return outn(a[2], t.n, (int)n);
    case 83: I(t.s); case 84: PUT(s, 0, 59); case 85: c->t += (TK)n * SEC; return S_OK; case 86: return outn(a[1], t.s, 1); case 87: return outn(a[2], t.s, (int)n);
    case 88: I(t.ns * 100); case 89: if (n < 0 || n > 999999999L) return E_INVALIDARG; t.ns = n / 100; c->t = join(&t); return S_OK; case 90: c->t += n / 100; return S_OK; case 91: return outn(a[1], t.ns * 100, 1); case 92: return outn(a[2], t.ns * 100, (int)n);
    case 93: if ((o = wo_of((void *)a[1])) == NULL || (q = (CALD *)o->d) == NULL || !a[2]) return E_POINTER; { TK x = to_utc(c->t, c->zone), y = to_utc(q->t, q->zone); *(int *)a[2] = x < y ? -1 : x > y; } return S_OK;
    case 94: { TK x = to_utc(c->t, c->zone), y; memcpy(&y, a + 1, 8); if (!a[3]) return E_POINTER; *(int *)a[3] = x < y ? -1 : x > y; return S_OK; }
    case 95: if ((o = wo_of((void *)a[1])) == NULL || !o->d) return E_POINTER; memcpy(o->d, c, sizeof *c); return S_OK;
    case 96: case 99: I(0); case 97: case 100: I(59); case 98: case 101: I(60); case 102: { char b[32]; wrt_language(b); return outs(a[1], b); } case 103: { int d = 0; zbias(c->t, 0, &d, c->zone); if (!a[1]) return E_POINTER; *(BYTE *)a[1] = (BYTE)d; return S_OK; }
    }
    return wrt_missing(h, a);
}
RAW(cz)
{
    CALD *c = (CALD *)SELF->d; int s = SLOT(h), d, z; TIME_ZONE_INFORMATION i; if (!c) return E_FAIL; memset(&i, 0, sizeof i);
    if (s == 7) { TK u; if ((z = zone_of((HS)a[1])) < 0) { char b[80]; hs_to_a((HS)a[1], b, sizeof b); wrt_once("a time zone that is not known:", b); return E_INVALIDARG; } u = to_utc(c->t, c->zone); c->zone = z; c->t = to_local(u, z, &d); return S_OK; }
    if (s == 6) { z = c->zone ? c->zone : own_zone(); return outs(a[1], z == 1 ? "Etc/UTC" : ZN[z - 2].n); }
    if (c->zone || s == 9) { char b[80]; zbias(c->t, 0, &d, c->zone); zone_name(c->zone ? c->zone : own_zone(), d, s == 9, b); return outs(a[s == 9 ? 2 : 1], b); } GetTimeZoneInformation(&i); bias(c->t, 0, &d); return outw(a[s == 9 ? 2 : 1], d ? i.DaylightName : i.StandardName);
}
RAW(cf)                                                      /* the factories; the languages asked for are not looked at: the user's own */
{
    WO *o = wo_new(WG "Calendar"); CALD *c; int s = SLOT(h), last = s == 6 && h->i && strstr(NM(h->i->name), "Factory2") ? 5 : s == 6 ? 2 : 4; if (!a[last]) return E_POINTER; *(void **)a[last] = NULL; if (!o) return E_OUTOFMEMORY; c = (CALD *)o->d;
    if (last > 2) { UINT n; hs_raw((HS)a[2], &n); if (n && !hs_isa((HS)a[2], "GregorianCalendar")) { wo_rel(o); wrt_once("only the Gregorian calendar is there", ""); return E_NOTIMPL; } if (hs_isa((HS)a[3], "12HourClock")) c->h12 = 1; else if (hs_isa((HS)a[3], "24HourClock")) c->h12 = 0; }
    if (last == 5) { int z = zone_of((HS)a[4]), d; if (z < 0) { wo_rel(o); return E_INVALIDARG; } c->zone = z; c->t = to_local(wrt_now(), z, &d); }
    return wo_out(o, (void *)a[last]);
}
RAW(ci) { static const char *const N[] = { "GregorianCalendar", "HebrewCalendar", "HijriCalendar", "JapaneseCalendar", "JulianCalendar", "KoreanCalendar", "TaiwanCalendar", "ThaiCalendar", "UmAlQuraCalendar" }; int s = SLOT(h) - 6; return s < 9 ? outs(a[1], N[s]) : wrt_missing(h, a); }
RAW(ck) { return outs(a[1], SLOT(h) == 6 ? "12HourClock" : "24HourClock"); }

/* ---- DateTimeFormatter --------------------------------------------------------------------------------------- */
typedef struct { WCHAR pic[200]; int clock; int f[7]; } FMT; /* clock: -1 as the picture says, 0 twelve hours, 1 twenty-four; f: IncludeYear, Month, DayOfWeek, Day, Hour, Minute, Second */
static HRESULT fm_init(WO *o) { FMT *f = (FMT *)wrt_alloc(sizeof *f); if (!f) return E_OUTOFMEMORY; f->clock = -1; o->d = f; o->fin = d_end; return S_OK; }
static void only(WCHAR *p, const char *keep)                 /* takes from a picture what is not wanted, with what stands before it (or after it, at the beginning) */
{
    OUTB o; int i = 0, first = 1; WCHAR lit[80]; int nl = 0; o.n = 0; o.b[0] = 0;
    while (p[i]) {
        int n = run(p + i), k = strchr("dMyhHmstg", (char)p[i]) != NULL && p[i] < 128; char id = (char)p[i];
        if (!k) { if (p[i] == '\'') { do { if (nl < 79) lit[nl++] = p[i]; i++; } while (p[i] && p[i] != '\''); if (p[i] && nl < 79) { lit[nl++] = p[i]; i++; } } else { if (nl < 79) lit[nl++] = p[i]; i++; } continue; }
        if (id == 'd' && n > 2) id = 'w'; if (id == 'H') id = 'h';
        if (strchr(keep, id)) { int j; if (!first) for (j = 0; j < nl; j++) ch(&o, lit[j]); nl = 0; first = 0; for (; n > 0; n--) ch(&o, p[i++]); } else { i += n; if (first) nl = 0; else { while (nl > 1) nl--; } }
    }
    memcpy(p, o.b, (o.n + 1) * 2);
}
static void resize(WCHAR *p, char id, int from, int n)       /* MMMM becomes MMM ... */
{ OUTB o; int i = 0; o.n = 0; o.b[0] = 0; while (p[i]) { int r = run(p + i); if (p[i] == '\'') { do ch(&o, p[i++]); while (p[i] && p[i] != '\''); if (p[i]) ch(&o, p[i++]); continue; } if (p[i] == (WCHAR)id && r >= from) { int j; for (j = 0; j < n; j++) ch(&o, id); i += r; } else for (; r > 0; r--) ch(&o, p[i++]); } memcpy(p, o.b, (o.n + 1) * 2); }
static void make_pic(FMT *f)                                 /* from the parts that are wanted */
{
    char k[12]; int n = 0, date, time; WCHAR d[100], t[100]; OUTB o; date = f->f[0] || f->f[1] || f->f[2] || f->f[3]; time = f->f[4] || f->f[5] || f->f[6]; o.n = 0; o.b[0] = 0; d[0] = t[0] = 0;
    if (date) { if (f->f[0]) k[n++] = 'y'; if (f->f[1]) k[n++] = 'M'; if (f->f[2]) k[n++] = 'w'; if (f->f[3]) k[n++] = 'd'; k[n] = 0; li(f->f[1] == 4 ? 0x1F : 0x20, d, 100); if (f->f[2] && f->f[1] == 4) { memmove(d + 5, d, 90 * 2); memcpy(d, L"dddd ", 10); } else if (f->f[2] && !wcsstr(d, L"ddd")) { memmove(d + 6, d, 90 * 2); memcpy(d, L"dddd, ", 12); } only(d, k); if (f->f[1] == 2) resize(d, 'M', 3, 3); if (f->f[2] == 2) resize(d, 'd', 3, 3); if (f->f[0] == 2) resize(d, 'y', 1, 2); }
    if (time) { n = 0; if (f->f[4]) { k[n++] = 'h'; k[n++] = 't'; } if (f->f[5]) k[n++] = 'm'; if (f->f[6]) k[n++] = 's'; k[n] = 0; li(0x1003, t, 100); only(t, k); if (f->clock == 0 && !wcschr(t, 't')) { int l = lstrlenW(t); t[l] = ' '; t[l + 1] = t[l + 2] = 't'; t[l + 3] = 0; } if (!f->f[4]) { int i; for (i = 0; t[i]; i++) if (t[i] == 't') t[i] = 0; } }
    st(&o, d); if (d[0] && t[0]) ch(&o, ' '); st(&o, t); if (o.n > 198) o.b[198] = 0; memcpy(f->pic, o.b, (lstrlenW(o.b) + 1) * 2);
}
static void lit(OUTB *o, WCHAR c) { if (strchr("dMyhHmstg'", (char)c) && c < 128) { ch(o, '\''); ch(o, c); ch(o, '\''); } else ch(o, c); }
static int pattern(FMT *f, const char *s)                    /* "{month.full} {day.integer}": as a picture; 0: something unknown in it */
{
    OUTB o; o.n = 0; o.b[0] = 0; while (*s) {
        if (*s != '{') { lit(&o, (WCHAR)(BYTE)*s++); continue; }
        { char t[60]; int n = 0, w = 0; for (s++; *s && *s != '}' && n < 59; s++) t[n++] = *s; t[n] = 0; if (*s) s++; { char *q = strchr(t, '('); if (q) w = atoi(q + 1); }
#define T(x) !strncmp(t, x, sizeof x - 1)
        if (T("year.abb")) as(&o, "yy"); else if (T("year")) as(&o, "yyyy"); else if (T("month.integer")) as(&o, w == 2 ? "MM" : "M"); else if (T("month.abb") || T("month.solo.abb")) as(&o, "MMM"); else if (T("month")) as(&o, "MMMM"); else if (T("dayofweek.abb") || T("dayofweek.solo.abb")) as(&o, "ddd"); else if (T("dayofweek")) as(&o, "dddd"); else if (T("day")) as(&o, w == 2 ? "dd" : "d");
        else if (T("hour")) as(&o, f->clock == 1 || (f->clock < 0 && h24()) ? w == 2 ? "HH" : "H" : w == 2 ? "hh" : "h"); else if (T("minute")) as(&o, w == 2 ? "mm" : "m"); else if (T("second")) as(&o, w == 2 ? "ss" : "s"); else if (T("period")) as(&o, "tt"); else if (T("openbrace")) ch(&o, '{'); else if (T("closebrace")) ch(&o, '}'); else if (T("era")) ; else return 0; }
    }
    if (o.n > 198) return 0; memcpy(f->pic, o.b, (o.n + 1) * 2); return 1;
}
static HRESULT templ(FMT *f, HS s)
{
    char b[300], *p, *q; hs_to_a(s, b, sizeof b); if (strchr(b, '{')) return pattern(f, b) ? S_OK : E_INVALIDARG;
    for (p = b; *p; ) { while (*p == ' ') p++; for (q = p; *p && *p != ' '; p++) ; if (*p) *p++ = 0; if (!*q) break;
        if (!strcmp(q, "longdate")) f->f[0] = 3, f->f[1] = 3, f->f[2] = 3, f->f[3] = 1; else if (!strcmp(q, "shortdate")) f->f[0] = 1, f->f[1] = 4, f->f[3] = 1; else if (!strcmp(q, "longtime")) f->f[4] = f->f[5] = f->f[6] = 1; else if (!strcmp(q, "shorttime")) f->f[4] = f->f[5] = 1;
        else if (!strncmp(q, "year", 4)) f->f[0] = strstr(q, "abb") ? 2 : strstr(q, "full") ? 3 : 1; else if (!strncmp(q, "month", 5)) f->f[1] = strstr(q, "abb") ? 2 : strstr(q, "num") ? 4 : strstr(q, "full") ? 3 : 1; else if (!strncmp(q, "dayofweek", 9)) f->f[2] = strstr(q, "abb") ? 2 : strstr(q, "full") ? 3 : 1; else if (!strcmp(q, "day")) f->f[3] = 1;
        else if (!strcmp(q, "hour")) f->f[4] = 1; else if (!strcmp(q, "minute")) f->f[5] = 1; else if (!strcmp(q, "second")) f->f[6] = 1; else if (!strncmp(q, "timezone", 8)) ; else return E_INVALIDARG; }
    make_pic(f); return S_OK;
}
static WO *fm_new(const char *t) { WO *o = wo_new(WGD "DateTimeFormatter"); HS s; if (!o) return NULL; s = hs_a(t); templ((FMT *)o->d, s); wrt_put_s(o, "Template", s); hs_del(s); return o; }
RAW(ff)
{
    static const BYTE last[] = { 2, 3, 6, 5, 4, 9, 12 }; int s = SLOT(h) - 6, i; WO *o; FMT *f; HRESULT hr = S_OK; if (s < 0 || s > 6) return wrt_missing(h, a); if (!a[last[s]]) return E_POINTER; *(void **)a[last[s]] = NULL; if ((o = wo_new(WGD "DateTimeFormatter")) == NULL) return E_OUTOFMEMORY; f = (FMT *)o->d;
    if (s == 2) f->clock = hs_isa((HS)a[5], "24HourClock") ? 1 : hs_isa((HS)a[5], "12HourClock") ? 0 : -1; if (s == 6) f->clock = hs_isa((HS)a[11], "24HourClock") ? 1 : hs_isa((HS)a[11], "12HourClock") ? 0 : -1;
    if (s < 3) { hr = templ(f, (HS)a[1]); wrt_put_s(o, "Template", (HS)a[1]); } else { if (s != 4) for (i = 0; i < 4; i++) f->f[i] = (int)a[1 + (i == 2 ? 3 : i == 3 ? 2 : i)]; if (s == 4) for (i = 0; i < 3; i++) f->f[4 + i] = (int)a[1 + i]; if (s > 4) for (i = 0; i < 3; i++) f->f[4 + i] = (int)a[5 + i]; make_pic(f); }          /* (the order there: year, month, day, day of the week) */
    if (FAILED(hr)) { wo_rel(o); return hr; } return wo_out(o, (void *)a[last[s]]);
}
RAW(fs) { static const char *const N[] = { "longdate", "longtime", "shortdate", "shorttime" }; WO *o; int s = SLOT(h) - 6; if (s < 0 || s > 3) return wrt_missing(h, a); if (!a[1]) return E_POINTER; *(void **)a[1] = NULL; return (o = fm_new(N[s])) != NULL ? wo_out(o, (void *)a[1]) : E_OUTOFMEMORY; }
static HRESULT format(FMT *f, const DWORD *p, HS *out) { TK t; DT d; OUTB o; int x; if (!out) return E_POINTER; memcpy(&t, p, 8); split(to_local(t, 0, &x), &d); o.n = 0; o.b[0] = 0; picture(&o, f->pic, &d, f->clock); { int i, n = 0; for (i = 0; i < o.n; i++) if (o.b[i] != 0x200E) o.b[n++] = o.b[i]; *out = hs_new(o.b, n); } return S_OK; }          /* (marks for "left to right" are left out where all is: Windows Clock takes the first sign behind the hour for the one between hour and minute) */
RAW(fm)
{
    FMT *f = (FMT *)SELF->d; int s = SLOT(h); char b[32]; if (!f) return E_FAIL; if (!a[1]) return E_POINTER;
    switch (s) {
    case 6: return lang_list(a[1]); case 7: case 23: wrt_language(b); return outs(a[1], strchr(b, '-') ? strchr(b, '-') + 1 : "US"); case 8: return outs(a[1], "GregorianCalendar"); case 9: return outs(a[1], (f->clock < 0 ? h24() : f->clock) ? "24HourClock" : "12HourClock"); case 10: return outs(a[1], "Latn"); case 11: return hs_isa((HS)a[1], "Latn") ? S_OK : E_NOTIMPL;
    case 12: { WO *v = wv_view("String"); OUTB o; const WCHAR *p = f->pic; HS x; if (!v) return E_OUTOFMEMORY; o.n = 0; o.b[0] = 0; while (*p) { int n = run(p); if (*p == '\'') { for (p++; *p && *p != '\''; p++) ch(&o, *p); if (*p) p++; continue; } switch (*p) { case 'd': as(&o, n == 1 ? "{day.integer}" : n == 2 ? "{day.integer(2)}" : n == 3 ? "{dayofweek.abbreviated}" : "{dayofweek.full}"); break; case 'M': as(&o, n == 1 ? "{month.integer}" : n == 2 ? "{month.integer(2)}" : n == 3 ? "{month.abbreviated}" : "{month.full}"); break; case 'y': as(&o, n < 3 ? "{year.abbreviated(2)}" : "{year.full}"); break; case 'h': case 'H': as(&o, n == 1 ? "{hour.integer}" : "{hour.integer(2)}"); break; case 'm': as(&o, "{minute.integer(2)}"); break; case 's': as(&o, "{second.integer(2)}"); break; case 't': as(&o, "{period.abbreviated(2)}"); break; default: ch(&o, *p); n = 1; } p += n; } x = hs_new(o.b, o.n); wv_add(v, &x); hs_del(x); return wo_out(v, (void *)a[1]); }
    case 13: *(HS *)a[1] = hs_dup(wrt_get_s(SELF, "Template")); return S_OK; case 14: return format(f, a + 1, (HS *)a[3]);
    case 15: case 16: case 17: case 18: case 19: case 20: case 21: *(int *)a[1] = f->f[s - 15]; return S_OK; case 22: wrt_language(b); return outs(a[1], b);
    }
    return wrt_missing(h, a);
}
RAW(fm2) { FMT *f = (FMT *)SELF->d; TK t; if (!f) return E_FAIL; (void)h; memcpy(&t, a + 1, 8); { int d, z = zone_of((HS)a[3]); if (z < 0) return E_INVALIDARG; t = to_utc(to_local(t, z, &d), 0); } return format(f, (DWORD *)&t, (HS *)a[4]); }

/* ---- Language ----------------------------------------------------------------------------------------------------- */
RAW(lg_make) { WO *o; UINT n; HS s = (HS)a[1]; (void)h; if (!a[2]) return E_POINTER; *(void **)a[2] = NULL; hs_raw(s, &n); if (n < 2) return E_INVALIDARG; if ((o = wo_new(WG "Language")) == NULL) return E_OUTOFMEMORY; o->bag = 1; wrt_put_s(o, "LanguageTag", s); wrt_put_s(o, "DisplayName", s); wrt_put_s(o, "NativeName", s); { HS q = hs_a("Latn"); wrt_put_s(o, "Script", q); hs_del(q); } { WCHAR w[80]; char me[32], b[32]; hs_to_a(s, b, sizeof b); wrt_language(me); if (!strncmp(me, b, 2)) { HS q; li(2, w, 80); q = hs_new(w, -1); wrt_put_s(o, "DisplayName", q); hs_del(q); li(4, w, 80); q = hs_new(w, -1); wrt_put_s(o, "NativeName", q); hs_del(q); } } return wo_out(o, (void *)a[2]); }
RAW(lg_well) { UINT n; const WCHAR *w; int ok = 1; (void)h; if (!a[2]) return E_POINTER; w = hs_raw((HS)a[1], &n); if (n < 2) ok = 0; for (; n; n--, w++) if (!((*w | 32) >= 'a' && (*w | 32) <= 'z') && !(*w >= '0' && *w <= '9') && *w != '-') ok = 0; *(BYTE *)a[2] = (BYTE)ok; return S_OK; }
RAW(lg_im) { char b[32]; (void)h; wrt_language(b); return outs(a[1], b); }

static const WM M_CA[] = { { "*", (void *)ca }, { NULL, NULL } }, M_CZ[] = { { "*", (void *)cz }, { NULL, NULL } }, M_CF[] = { { "*", (void *)cf }, { NULL, NULL } }, M_CI[] = { { "*", (void *)ci }, { NULL, NULL } }, M_CK[] = { { "*", (void *)ck }, { NULL, NULL } }, M_FF[] = { { "*", (void *)ff }, { NULL, NULL } }, M_FS[] = { { "*", (void *)fs }, { NULL, NULL } }, M_FM[] = { { "*", (void *)fm }, { NULL, NULL } }, M_FM2[] = { { "*", (void *)fm2 }, { NULL, NULL } };
static const WM M_LF[] = { { "*", (void *)lg_make }, { NULL, NULL } }, M_LS[] = { { "IsWellFormed", (void *)lg_well }, { "get_CurrentInputMethodLanguageTag", (void *)lg_im }, { NULL, NULL } };
const WI wrt_i_date[] = { { WG "ICalendar", M_CA, 1 }, { WG "ITimeZoneOnCalendar", M_CZ, 1 }, { WG "ICalendarFactory", M_CF, 1 }, { WG "ICalendarFactory2", M_CF, 1 }, { WG "ICalendarIdentifiersStatics*", M_CI, 1 }, { WG "IClockIdentifiersStatics", M_CK, 1 }, { WGD "IDateTimeFormatterFactory", M_FF, 1 }, { WGD "IDateTimeFormatterStatics", M_FS, 1 }, { WGD "IDateTimeFormatter", M_FM, 1 }, { WGD "IDateTimeFormatter2", M_FM2, 1 }, { WG "ILanguageFactory", M_LF, 1 }, { WG "ILanguageStatics", M_LS, 1 }, { NULL, NULL, 0 } };
const WC wrt_c_date[] = { { WG "Calendar", ca_init, 0 }, { WGD "DateTimeFormatter", fm_init, 0 }, { NULL, NULL, 0 } };
