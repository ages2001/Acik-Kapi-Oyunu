/*
 * wrthttp.c - RetroExtender's Windows Runtime: Windows.Web.Http
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * HttpClient, its requests, answers, contents and headers, on WinHTTP (the
 * system's own, or REXNET.DLL's by way of REXSHIM).  Redirections and cookies
 * are done here, because a program may ask for both.
 *
 * What is not as on Windows 10, and says so in the trace:
 *  - an answer is read to its end before a program gets it, also with
 *    HttpCompletionOption.ResponseHeadersRead (a stream that never ends is
 *    never given out);
 *  - cookies last as long as the program runs;
 *  - packed answers (Content-Encoding) are not asked for and not unpacked;
 *  - errors of a server's certificate are never ignored, also when a program
 *    asks for that (IgnorableServerCertificateErrors);
 *  - the server's certificate is not shown (HttpTransportInformation).
 */
#include "wrt.h"
#include "../common/rexsbcs.h"
#define WH  "Windows.Web.Http."
#define WHH "Windows.Web.Http.Headers."
#define WSS "Windows.Storage.Streams."
#define RAW(name) static HRESULT WINAPI name(const WTH *h, DWORD *a)
#define SELF (((WF *)a[0])->o)
#define MN NM(h->m->name)
#define HR32(e) ((HRESULT)((e) ? (DWORD)(e) | 0x80070000UL : 0x80004005L))

/* ---- texts that grow --------------------------------------------------------------- */
typedef struct { WCHAR *s; int n, cap; } SB;
static int sb_n(SB *b, const WCHAR *s, int n)
{
    if (n < 0) for (n = 0; s[n]; n++) ;
    if (b->n + n + 1 > b->cap) { int c = b->cap * 2 + n + 64; WCHAR *q = (WCHAR *)wrt_alloc(c * 2); if (!q) return 0; if (b->s) memcpy(q, b->s, b->n * 2); wrt_free(b->s); b->s = q; b->cap = c; }
    memcpy(b->s + b->n, s, n * 2); b->n += n; b->s[b->n] = 0;
    return 1;
}
static int sb_a(SB *b, const char *s) { WCHAR c; for (; *s; s++) { c = (BYTE)*s; if (!sb_n(b, &c, 1)) return 0; } return 1; }
static int sb_h(SB *b, HS h) { UINT n; const WCHAR *w = hs_raw(h, &n); return sb_n(b, w, (int)n); }
static HS sb_hs(SB *b) { HS h = b->n ? hs_new(b->s, b->n) : NULL; wrt_free(b->s); memset(b, 0, sizeof *b); return h; }
static WCHAR low(WCHAR c) { return (WCHAR)(c >= 'A' && c <= 'Z' ? c + 32 : c); }
static int same_na(const WCHAR *w, int n, const char *s) { int i; for (i = 0; i < n; i++) if (!s[i] || low(w[i]) != low((BYTE)s[i])) return 0; return !s[i]; }
static int begins(const WCHAR *w, int n, const char *s) { int i; for (i = 0; s[i]; i++) if (i >= n || low(w[i]) != low((BYTE)s[i])) return 0; return 1; }
static HS trimmed(const WCHAR *w, int n) { while (n && (*w == ' ' || *w == '\t')) w++, n--; while (n && (w[n - 1] == ' ' || w[n - 1] == '\t' || w[n - 1] == '\r')) n--; return n ? hs_new(w, n) : NULL; }
static HS unquoted(const WCHAR *w, int n) { while (n && *w == ' ') w++, n--; while (n && w[n - 1] == ' ') n--; if (n > 1 && *w == '"' && w[n - 1] == '"') w++, n -= 2; return n ? hs_new(w, n) : NULL; }
static void own_s(WO *o, const char *k, HS s) { wrt_put_s(o, k, s); hs_del(s); }
static const MIF *result_of(const WTH *h, int k) { WT t; return wm_args(h->m, h->inst, k, &t) ? wm_if + wm_ty[t.type].num : NULL; }         /* the kind of operation a method hands out as its k-th parameter */
static void *out_of(DWORD *a, int k) { return (void *)a[k]; }

/* an IReference<T> with a value: T is one of wrt_box()'s kinds */
static HRESULT box_ref(int pt, const void *v, void *out)
{
    const MIF *i = wm_gen("Windows.Foundation.IReference`1", pt == PT_U8 ? "UInt64" : pt == PT_U4 ? "UInt32" : pt == PT_DATE ? "Windows.Foundation.DateTime" : "Windows.Foundation.TimeSpan"); void *u = NULL; HRESULT hr;
    *(void **)out = NULL; if (!i) return E_NOTIMPL;
    if (FAILED(hr = wrt_box(pt, v, &u))) return hr;
    hr = QI(u, &i->iid, out); RELEASE(u);
    return hr;
}
/* ---- one value of a header: HttpMediaTypeHeaderValue, HttpCredentialsHeaderValue ... ----- */
/* its text is in "*text"; the pieces programs ask for are taken out of it.  A
 * media type is put together again, because its character set can be changed. */
static int cls_has(WO *o, const char *part) { const char *n = o && o->c ? NM(o->c->name) : "", *p; int k = lstrlenA(part); for (p = n; *p; p++) if (!strncmp(p, part, k)) return 1; return 0; }
static void hv_set(WO *o, HS text)
{
    UINT n; const WCHAR *w = hs_raw(text, &n); int i, k = 0, e, first = 1;
    wrt_put_s(o, "*text", text);
    if (cls_has(o, "HttpCredentials") || cls_has(o, "HttpChallenge")) {
        for (i = 0; i < (int)n && w[i] != ' '; i++) ;
        own_s(o, "Scheme", trimmed(w, i)); if (i < (int)n) own_s(o, "Token", trimmed(w + i, (int)n - i));
        return;
    }
    if (cls_has(o, "CookiePair") || cls_has(o, "NameValue") || cls_has(o, "Directive")) { for (i = 0; i < (int)n && w[i] != '='; i++) ; own_s(o, "Name", trimmed(w, i)); if (i < (int)n) own_s(o, "Value", trimmed(w + i + 1, (int)n - i - 1)); return; }
    for (i = 0; ; i = e + 1) {                               /* the piece before the first ';', then name=value */
        int q = 0; for (e = i; e < (int)n && (q || w[e] != ';'); e++) if (w[e] == '"') q = !q;
        if (first) { own_s(o, cls_has(o, "Disposition") ? "DispositionType" : cls_has(o, "MediaType") ? "MediaType" : cls_has(o, "Coding") ? "ContentCoding" : cls_has(o, "Language") ? "LanguageRange" : "*first", trimmed(w + i, e - i)); first = 0; }
        else {
            while (i < e && w[i] == ' ') i++;
            for (k = i; k < e && w[k] != '='; k++) ;
            if (k < e) { if (same_na(w + i, k - i, "charset")) own_s(o, "CharSet", unquoted(w + k + 1, e - k - 1)); else if (same_na(w + i, k - i, "filename")) own_s(o, "FileName", unquoted(w + k + 1, e - k - 1)); else if (same_na(w + i, k - i, "name")) own_s(o, "Name", unquoted(w + k + 1, e - k - 1)); }
        }
        if (e >= (int)n) break;
    }
}
static WO *hv_new(const char *cls, HS text) { WO *o = wo_new(cls); if (o) { o->bag = 1; hv_set(o, text); } return o; }
static HS hv_text(void *u)                                   /* the text of any value a program hands in; a reference of its own */
{
    static const GUID I_STR = { 0x96369F54, 0x8EB6, 0x48F0, { 0xAB, 0xCE, 0xC1, 0xB2, 0x11, 0xE6, 0x27, 0xC3 } };
    WO *o = wo_of(u); void *p = NULL; HS s = NULL;
    if (o && cls_has(o, "HttpMediaTypeHeaderValue")) { SB b; HS c = wrt_get_s(o, "CharSet"); memset(&b, 0, sizeof b); sb_h(&b, wrt_get_s(o, "MediaType")); if (c) { sb_a(&b, "; charset="); sb_h(&b, c); } return sb_hs(&b); }
    if (o && wrt_prop(o, "*text")) return hs_dup(wrt_get_s(o, "*text"));
    if (u && SUCCEEDED(QI(u, &I_STR, &p)) && p) { ((HRESULT (WINAPI *)(void *, HS *))VT(p)[6])(p, &s); RELEASE(p); }
    return s;
}

/* ---- the headers: a map of texts, with a property for each known name ---------------------- */
void wmap_nocase(WO *o); int wmap_at(WO *o, DWORD i, HS *k, HS *v); void wmap_del(WO *o, const void *key);       /* wrtcoll.c */
static HRESULT hd_init(WO *o) { HRESULT hr = wmap_init(o); if (SUCCEEDED(hr)) wmap_nocase(o); return hr; }
static HS hd_get(WO *o, const char *name) { HS k = hs_a(name), *v = (HS *)wmap_find(o, &k); hs_del(k); return v ? *v : NULL; }
static void hd_set(WO *o, const char *name, HS v) { HS k = hs_a(name); if (v) wmap_put(o, &k, &v); else wmap_del(o, &k); hs_del(k); }
static void hd_add(WO *o, HS k, HS v)                         /* a second one of the same name goes behind the first */
{
    HS *was = (HS *)wmap_find(o, &k); UINT n; const WCHAR *w = hs_raw(k, &n); SB b;
    if (!was || !*was) { if (!v) v = hs_new(L"", 0); wmap_put(o, &k, &v); return; }
    memset(&b, 0, sizeof b); sb_h(&b, *was); sb_a(&b, same_na(w, (int)n, "User-Agent") ? " " : same_na(w, (int)n, "Cookie") ? "; " : ", "); sb_h(&b, v); v = sb_hs(&b); wmap_put(o, &k, &v); hs_del(v);
}
static void hd_name(const char *prop, char *b)               /* "IfModifiedSince": "If-Modified-Since" */
{
    int n = 0; const char *p = prop;
    if (!strcmp(p, "WwwAuthenticate")) { lstrcpyA(b, "WWW-Authenticate"); return; }
    for (; *p; p++) { if (p != prop && *p >= 'A' && *p <= 'Z' && !(p[-1] >= 'A' && p[-1] <= 'Z')) b[n++] = '-'; b[n++] = *p; }
    b[n] = 0;
}
/* a header with several values: a vector of them that writes its text back whenever it changes */
static void hc_changed(WO *v, int what, DWORD at)
{
    WO *hd = wo_of(wrt_get_o(v, "*of")); HS name = wrt_get_s(v, "*name"), s; char n[60]; DWORD i; SB b; (void)what; (void)at;
    if (!hd || wrt_get_i(v, "*quiet", 0)) return;
    memset(&b, 0, sizeof b); hs_to_a(name, n, sizeof n);
    for (i = 0; i < wv_n(v); i++) { if (i) sb_a(&b, !lstrcmpiA(n, "User-Agent") ? " " : !lstrcmpiA(n, "Cookie") ? "; " : ", "); s = hv_text(wv_at(v, i)); sb_h(&b, s); hs_del(s); }
    s = sb_hs(&b); hd_set(hd, n, s); hs_del(s);
}
static int hc_parse(WO *v, HS text)
{
    UINT n; const WCHAR *w = hs_raw(text, &n); int i = 0, e, q = 0, par = 0; char item[120]; WO *o; HS s; void *u; char sep = cls_has(v, "ProductInfo") ? ' ' : cls_has(v, "CookiePair") ? ';' : ',';
    lstrcpyA(item, NM(v->c->name)); item[lstrlenA(item) - 10] = 0;                       /* without "Collection" */
    if (cls_has(v, "HttpMethodHeader")) lstrcpyA(item, WH "HttpMethod");
    if (cls_has(v, "HttpLanguageHeader")) lstrcpyA(item, "Windows.Globalization.Language");
    for (; i < (int)n; i = e + 1) {
        for (e = i; e < (int)n && (q || par || w[e] != sep); e++) { if (w[e] == '"') q = !q; else if (w[e] == '(') par++; else if (w[e] == ')' && par) par--; }
        if ((s = trimmed(w + i, e - i)) == NULL) continue;
        o = hv_new(item, s); if (o && cls_has(v, "HttpMethodHeader")) wrt_put_s(o, "Method", s); if (o && cls_has(v, "HttpLanguageHeader")) wrt_put_s(o, "LanguageTag", s); hs_del(s); if (!o) return 0;
        u = wo_def(o); if (u) wv_add(v, &u); wo_rel(o);
    }
    return 1;
}
static WO *hc_new(WO *hd, const char *cls, const char *name)
{
    WO *v = wo_new(cls); HS n; if (!v) return NULL;
    n = hs_a(name); wrt_put_s(v, "*name", n); hs_del(n); wrt_put_i(v, "*quiet", 1); wrt_put_o(v, "*of", wo_def(hd)); hc_parse(v, hd_get(hd, name)); wv_of(v)->changed = hc_changed; wrt_put_i(v, "*quiet", 0);
    return v;
}
static int http_date(HS s, LONGLONG *t)                      /* "Tue, 23 Dec 2025 10:20:30 GMT" */
{
    static const char mon[] = "janfebmaraprmayjunjulaugsepoctnovdec"; char b[64], *p = b; SYSTEMTIME y; FILETIME f; int i;
    hs_to_a(s, b, sizeof b); memset(&y, 0, sizeof y); while (*p && (*p < '0' || *p > '9')) p++;
    while (*p >= '0' && *p <= '9') y.wDay = (WORD)(y.wDay * 10 + *p++ - '0'); while (*p == ' ' || *p == '-') p++;
    for (i = 0; i < 12; i++) if ((p[0] | 32) == mon[3 * i] && p[0] && (p[1] | 32) == mon[3 * i + 1] && p[1] && (p[2] | 32) == mon[3 * i + 2]) y.wMonth = (WORD)(i + 1);
    if (!y.wMonth) return 0; p += 3; while (*p == ' ' || *p == '-') p++;
    while (*p >= '0' && *p <= '9') y.wYear = (WORD)(y.wYear * 10 + *p++ - '0'); if (y.wYear < 100) y.wYear = (WORD)(y.wYear + (y.wYear < 70 ? 2000 : 1900)); while (*p == ' ') p++;
    for (i = 0; i < 3; i++) { WORD v = 0; while (*p >= '0' && *p <= '9') v = (WORD)(v * 10 + *p++ - '0'); if (*p == ':') p++; if (i == 0) y.wHour = v; else if (i == 1) y.wMinute = v; else y.wSecond = v; }
    if (!SystemTimeToFileTime(&y, &f)) return 0;
    *t = (LONGLONG)f.dwHighDateTime << 32 | f.dwLowDateTime;
    return 1;
}
static HS date_text(LONGLONG t)
{
    static const char *const D[] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" }, *const M[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    FILETIME f; SYSTEMTIME y; char b[60]; f.dwLowDateTime = (DWORD)t; f.dwHighDateTime = (DWORD)(t >> 32); if (!FileTimeToSystemTime(&f, &y)) return NULL;
    wsprintfA(b, "%s, %02u %s %04u %02u:%02u:%02u GMT", D[y.wDayOfWeek % 7], y.wDay, M[(y.wMonth + 11) % 12], y.wYear, y.wHour, y.wMinute, y.wSecond);
    return hs_a(b);
}
static DWORD number(HS s) { char b[24]; DWORD v = 0; char *p = b; hs_to_a(s, b, sizeof b); while (*p >= '0' && *p <= '9') v = v * 10 + (*p++ - '0'); return v; }
static WO *joined(HS base, HS rel)                          /* an address that may begin at another one */
{
    void *f = NULL, *g = NULL, *x = NULL; WO *o = wrt_uri(rel);
    if (o || !base) return o;
    if (FAILED(wrt_factory(wm_class("Windows.Foundation.Uri"), &f)) || !f) return NULL;
    if (SUCCEEDED(QI(f, wrt_iid("Windows.Foundation.IUriRuntimeClassFactory"), &g)) && g) { ((HRESULT (WINAPI *)(void *, HS, HS, void **))VT(g)[7])(g, base, rel, &x); RELEASE(g); }
    RELEASE(f);
    return x ? wo_of(x) : NULL;
}
RAW(hd_get_any)                                              /* get_X of the three collections */
{
    char n[80]; HS s; WT t; void **out = (void **)a[1]; const char *ty;
    if (h->op != 'g') return WRT_PASS;
    if (!out) return E_POINTER;
    *out = NULL; hd_name(MN + 4, n); s = hd_get(SELF, n); if (!wm_args(h->m, h->inst, 0, &t)) return WRT_PASS;
    if (t.code == 's') { *(HS *)out = hs_dup(s); return S_OK; }
    ty = wm_ty[t.type].name ? NM(wm_ty[t.type].name) : "";
    if (*ty && lstrlenA(ty) > 10 && !strcmp(ty + lstrlenA(ty) - 10, "Collection")) return wo_out(hc_new(SELF, ty, n), out);
    if (!s) return S_OK;
    if (!strcmp(ty, "Windows.Foundation.Uri")) { WO *u = joined(wrt_get_s(SELF, "*base"), s); return u ? wo_out(u, out) : S_OK; }
    if (strstr(ty, "HeaderValue")) return wo_out(hv_new(ty, s), out);
    if (!strcmp(n, "Content-Length")) { ULONGLONG v = number(s); return box_ref(PT_U8, &v, out); }
    if (!strcmp(n, "Max-Forwards")) { DWORD v = number(s); return box_ref(PT_U4, &v, out); }
    if (!strcmp(n, "Age")) { LONGLONG v = (LONGLONG)number(s) * 10000000; return box_ref(PT_SPAN, &v, out); }
    if (!*ty) { LONGLONG v; return http_date(s, &v) ? box_ref(PT_DATE, &v, out) : S_OK; }
    return WRT_PASS;
}
RAW(hd_put_any)
{
    char n[80], b[24]; WT t; HS s = NULL; void *u = (void *)a[1]; int k; const char *ty;
    if (h->op != 'p') return hd_get_any(h, a);
    hd_name(MN + 4, n); if (!wm_args(h->m, h->inst, 0, &t)) return WRT_PASS;
    if (t.code == 's') { hd_set(SELF, n, (HS)u); return S_OK; }
    ty = wm_ty[t.type].name ? NM(wm_ty[t.type].name) : "";
    if (!u) { hd_set(SELF, n, NULL); return S_OK; }
    if (!*ty) {                                              /* a boxed number or time */
        DWORD v = 0; LONGLONG l = 0; k = wrt_box_kind(u);
        if (k == PT_DATE) { wrt_unbox(u, PT_DATE, &l); s = date_text(l); }
        else if (k == PT_SPAN) { wrt_unbox(u, PT_SPAN, &l); wsprintfA(b, "%lu", (DWORD)(l / 10000000)); s = hs_a(b); }
        else if (wrt_unbox(u, PT_U4, &v)) { wsprintfA(b, "%lu", v); s = hs_a(b); }
        else return E_INVALIDARG;
    } else if (!strcmp(ty, "Windows.Foundation.Uri")) ((HRESULT (WINAPI *)(void *, HS *))VT(u)[6])(u, &s);
    else if (strstr(ty, "HeaderValue")) s = hv_text(u);
    else return WRT_PASS;
    hd_set(SELF, n, s); hs_del(s);
    return S_OK;
}
RAW(hd_append) { (void)h; if (!a[1]) return E_INVALIDARG; hd_add(SELF, (HS)a[1], (HS)a[2]); return S_OK; }
RAW(hd_tryapp) { (void)h; if (!a[3]) return E_POINTER; *(BYTE *)a[3] = (BYTE)(a[1] != 0); if (a[1]) hd_add(SELF, (HS)a[1], (HS)a[2]); return S_OK; }
static const WM M_HD[] = { { "Append", (void *)hd_append }, { "TryAppendWithoutValidation", (void *)hd_tryapp }, { "*", (void *)hd_put_any }, { NULL, NULL } };

/* everything else of the namespace Headers: Parse, TryParse, ParseAdd and the constructors that join their texts */
RAW(hv_any)
{
    const char *m = MN, *c = SELF->c ? NM(SELF->c->name) : ""; HS s = (HS)a[1]; WO *o; void **out;
    if (h->op == 'g' || h->op == 'p' || h->op == 'a' || h->op == 'r') return WRT_PASS;
    if (!strcmp(m, "ParseAdd")) return s && hc_parse(SELF, s) ? S_OK : E_INVALIDARG;
    if (!strcmp(m, "TryParseAdd")) { if (!a[2]) return E_POINTER; *(BYTE *)a[2] = (BYTE)(s && hc_parse(SELF, s)); return S_OK; }
    if (!strcmp(m, "Parse")) { if ((out = (void **)a[2]) == NULL) return E_POINTER; *out = NULL; if (!s) return E_INVALIDARG; return wo_out(hv_new(c, s), out); }
    if (!strcmp(m, "TryParse")) { if ((out = (void **)a[2]) == NULL || !a[3]) return E_POINTER; *out = NULL; *(BYTE *)a[3] = 0; if (!s || (o = hv_new(c, s)) == NULL) return S_OK; *(BYTE *)a[3] = 1; return wo_out(o, out); }
    if (!strncmp(m, "Create", 6)) {
        WT t; int k, at = 1; SB b; double d;
        memset(&b, 0, sizeof b);
        for (k = 0; ; k++) {
            int code = wm_args(h->m, h->inst, k, &t);
            if (!code) { wrt_free(b.s); return WRT_PASS; }
            if (code & 0x80) break;
            if (k) sb_a(&b, strstr(c, "Credentials") || strstr(c, "Challenge") ? " " : strstr(c, "Product") ? "/" : code == 'd' ? "; q=" : "=");
            if (code == 's') { sb_h(&b, (HS)a[at]); at++; }
            else if (code == 'd') { char q[8]; int v; memcpy(&d, a + at, 8); at += 2; v = d <= 0 ? 0 : d >= 1 ? 1000 : (int)(d * 1000 + .5); wsprintfA(q, "%d.%03d", v / 1000, v % 1000); sb_a(&b, q); }
            else { wrt_free(b.s); return WRT_PASS; }
        }
        if ((out = (void **)a[at]) == NULL) { wrt_free(b.s); return E_POINTER; }
        *out = NULL; s = sb_hs(&b); o = hv_new(c, s); hs_del(s);
        return wo_out(o, out);
    }
    return WRT_PASS;
}
static const WM M_HV[] = { { "*", (void *)hv_any }, { NULL, NULL } };
static HRESULT hh_init(WO *o)                                /* of every class of that namespace: a list of values, or one value */
{
    const char *n = o->c ? NM(o->c->name) : ""; int k = lstrlenA(n);
    if (o->d) return S_OK;                                   /* (one of the three maps) */
    if (k > 10 && !strcmp(n + k - 10, "Collection")) return wv_init(o);
    o->bag = 1;
    return S_OK;
}
int wrt_http_text(WO *o, HS *out)                            /* IStringable of the classes here */
{
    if (!o->c || strncmp(NM(o->c->name), WH, sizeof WH - 1)) return 0;
    if (wrt_get_s(o, "*name")) { char n[60]; WO *hd = wo_of(wrt_get_o(o, "*of")); hs_to_a(wrt_get_s(o, "*name"), n, sizeof n); *out = hd ? hs_dup(hd_get(hd, n)) : NULL; return 1; }
    if (cls_has(o, "HttpMediaTypeHeaderValue")) { *out = hv_text(o->f ? (void *)wo_def(o) : NULL); return 1; }
    if (!wrt_prop(o, "*text")) return 0;
    *out = hs_dup(wrt_get_s(o, "*text"));
    return 1;
}

/* ---- methods ----------------------------------------------------------------------------- */
static WO *method(HS name) { WO *o = wo_new(WH "HttpMethod"); if (o) { wrt_put_s(o, "Method", name); wrt_put_s(o, "*text", name); } return o; }
RAW(mt_get) { HS s; HRESULT hr; char b[16]; int i; if (h->op != 'g') return WRT_PASS; if (!a[1]) return E_POINTER; *(void **)a[1] = NULL; wrt_ncpy(b, MN + 4, sizeof b); for (i = 0; b[i]; i++) if (b[i] >= 'a') b[i] -= 32; s = hs_a(b); hr = wo_out(method(s), out_of(a, 1)); hs_del(s); return hr; }
RAW(mt_make) { (void)h; if (!a[2]) return E_POINTER; *(void **)a[2] = NULL; if (!a[1]) return E_INVALIDARG; return wo_out(method((HS)a[1]), out_of(a, 2)); }
static const WM M_MTS[] = { { "*", (void *)mt_get }, { NULL, NULL } };
static const WM M_MTF[] = { { "Create", (void *)mt_make }, { NULL, NULL } };

/* ---- operations of others: waited for (only on threads of our own) ---------------------------- */
static HRESULT op_wait(void *op, int slot, void *res)        /* slot: GetResults, 8 without progress, 10 with it */
{
    void *i = NULL; int st = 0; HRESULT hr;
    if (!op) return E_FAIL;
    if (FAILED(hr = QI(op, wrt_iid("Windows.Foundation.IAsyncInfo"), &i))) return hr;
    while (SUCCEEDED(hr = ((HRESULT (WINAPI *)(void *, int *))VT(i)[7])(i, &st)) && !st) Sleep(5);
    if (SUCCEEDED(hr) && st == 3) { HRESULT e = E_FAIL; ((HRESULT (WINAPI *)(void *, HRESULT *))VT(i)[8])(i, &e); hr = FAILED(e) ? e : E_FAIL; } else if (st == 2) hr = 0x800704C7L;
    RELEASE(i); if (FAILED(hr)) return hr;
    return ((HRESULT (WINAPI *)(void *, void *))VT(op)[slot])(op, res);
}

/* ---- contents ------------------------------------------------------------------------------------- */
typedef struct { BYTE *b; DWORD n; IUnknown *src; CRITICAL_SECTION cs; } CNT;            /* src: a stream that has not been read yet */
static void cfin(WO *o) { CNT *c = (CNT *)o->d; if (!c) return; if (c->src) RELEASE(c->src); wrt_free(c->b); DeleteCriticalSection(&c->cs); wrt_free(c); }
static HRESULT cinit(WO *o) { CNT *c = (CNT *)wrt_alloc(sizeof *c); if (!c) return E_OUTOFMEMORY; InitializeCriticalSection(&c->cs); o->d = c; o->fin = cfin; return S_OK; }
WO *wrt_buffer(const void *p, DWORD n); WO *wrt_memstream(const void *p, DWORD n); BYTE *wrt_bufbytes(void *u, DWORD *n);      /* wrtstor.c */
static WO *headers(WO *o, const char *cls) { WO *h = wo_of(wrt_get_o(o, "Headers")); if (!h && (h = wo_new(cls)) != NULL) wrt_put_own(o, "Headers", h); return h; }
#define CH(o) headers(o, WHH "HttpContentHeaderCollection")
static HRESULT drain(void *stream, BYTE **out, DWORD *n)     /* an IInputStream to its end */
{
    BYTE *b = NULL; DWORD cap = 0; HRESULT hr = S_OK; *out = NULL; *n = 0;
    for (;;) {
        WO *q = wrt_buffer(NULL, 65536); void *op = NULL, *res = NULL; DWORD got = 0; BYTE *p;
        if (!q) { hr = E_OUTOFMEMORY; break; }
        hr = ((HRESULT (WINAPI *)(void *, void *, DWORD, int, void **))VT(stream)[6])(stream, wo_def(q), 65536, 1, &op);
        if (SUCCEEDED(hr)) { hr = op_wait(op, 10, &res); if (op) RELEASE(op); }
        if (SUCCEEDED(hr) && res) {
            p = wrt_bufbytes(res, &got);
            if (got && p) { if (*n + got > cap) { DWORD c = cap * 2 + got + 4096; BYTE *z = (BYTE *)wrt_alloc(c); if (!z) hr = E_OUTOFMEMORY; else { if (b) memcpy(z, b, *n); wrt_free(b); b = z; cap = c; } } if (SUCCEEDED(hr)) { memcpy(b + *n, p, got); *n += got; } }
        }
        if (res) RELEASE(res); wo_rel(q);
        if (FAILED(hr) || !got) break;
    }
    if (FAILED(hr)) { wrt_free(b); *n = 0; return hr; }
    *out = b;
    return S_OK;
}
HRESULT wrt_drain(void *stream, BYTE **out, DWORD *n) { return drain(stream, out, n); }
HRESULT wrt_opwait(void *op, int slot, void *res) { return op_wait(op, slot, res); }
static HRESULT cload(WO *o)                                  /* after it the bytes are there */
{
    CNT *c = (CNT *)o->d; HRESULT hr = S_OK;
    EnterCriticalSection(&c->cs);
    if (c->src) { wrt_free(c->b); c->b = NULL; hr = drain(c->src, &c->b, &c->n); if (SUCCEEDED(hr)) { RELEASE(c->src); c->src = NULL; } }
    LeaveCriticalSection(&c->cs);
    return hr;
}
static HRESULT cbytes(void *u, BYTE **b, DWORD *n)           /* the bytes of any IHttpContent, a copy */
{
    WO *o = wo_of(u), *q = NULL; void *op = NULL, *res = NULL; BYTE *p; HRESULT hr; (void)q;
    *b = NULL; *n = 0; if (!u) return S_OK;
    if (o && o->fin == cfin) { CNT *c = (CNT *)o->d; if (FAILED(hr = cload(o))) return hr; if ((*b = (BYTE *)wrt_alloc(c->n + 1)) == NULL) return E_OUTOFMEMORY; if (c->n) memcpy(*b, c->b, c->n); *n = c->n; return S_OK; }
    hr = ((HRESULT (WINAPI *)(void *, void **))VT(u)[8])(u, &op); if (FAILED(hr)) return hr;             /* the program's own class: ReadAsBufferAsync */
    hr = op_wait(op, 10, &res); if (op) RELEASE(op); if (FAILED(hr) || !res) return hr;
    p = wrt_bufbytes(res, n); if ((*b = (BYTE *)wrt_alloc(*n + 1)) == NULL) hr = E_OUTOFMEMORY; else if (p) memcpy(*b, p, *n);
    RELEASE(res);
    return hr;
}
static UINT charset(WO *content, const BYTE **b, DWORD *n)   /* and steps over the mark at the text's beginning */
{
    static const struct { const char *n; UINT cp; } C[] = { { "utf-8", CP_UTF8 }, { "utf8", CP_UTF8 }, { "utf-16", 1200 }, { "utf-16le", 1200 }, { "utf-16be", 1201 }, { "us-ascii", 1252 }, { "iso-8859-1", 1252 }, { "iso-8859-2", 28592 }, { "iso-8859-9", 1254 }, { "iso-8859-15", 28605 }, { "shift_jis", 932 }, { "gb2312", 936 }, { "gbk", 936 }, { "euc-kr", 949 }, { "big5", 950 }, { "koi8-r", 20866 } };
    HS t = hd_get(CH(content), "Content-Type"), c = NULL; WO *v; UINT cp = CP_UTF8; char s[40]; int i;
    if (*n >= 3 && !memcmp(*b, "\xEF\xBB\xBF", 3)) { *b += 3; *n -= 3; return CP_UTF8; }
    if (*n >= 2 && !memcmp(*b, "\xFF\xFE", 2)) { *b += 2; *n -= 2; return 1200; }
    if (*n >= 2 && !memcmp(*b, "\xFE\xFF", 2)) { *b += 2; *n -= 2; return 1201; }
    if (!t || (v = hv_new(WHH "HttpMediaTypeHeaderValue", t)) == NULL) return cp;
    if ((c = wrt_get_s(v, "CharSet")) != NULL) {
        hs_to_a(c, s, sizeof s);
        for (i = 0; i < sizeof C / sizeof *C; i++) if (!lstrcmpiA(s, C[i].n)) cp = C[i].cp;
        if (begins(hs_raw(c, NULL), lstrlenA(s), "windows-")) { cp = 0; for (i = 8; s[i] >= '0' && s[i] <= '9'; i++) cp = cp * 10 + s[i] - '0'; }
    }
    wo_rel(v);
    return cp;
}
int wrt_from_cp(UINT cp, const BYTE *b, int n, WCHAR *w)     /* also a code page this Windows does not have (Windows NT 3.1 says nothing and takes another one) */
{
    int i, k; if (!IsValidCodePage(cp) && (i = rexsb_find(cp)) >= 0) { for (k = 0; k < n; k++) w[k] = rexsb_to(i, b[k]); return n; }
    return MultiByteToWideChar(cp, 0, (LPCSTR)b, n, w, n);
}
static HRESULT ctext(WO *o, HS *out)
{
    CNT *c = (CNT *)o->d; const BYTE *b = c->b; DWORD n = c->n; UINT cp = charset(o, &b, &n); WCHAR *w; int k, i;
    *out = NULL; if (!n) return S_OK;
    if (cp == 1200 || cp == 1201) {
        n /= 2; if ((w = (WCHAR *)wrt_alloc(n * 2 + 2)) == NULL) return E_OUTOFMEMORY;
        memcpy(w, b, n * 2); if (cp == 1201) for (i = 0; i < (int)n; i++) w[i] = (WCHAR)(w[i] >> 8 | w[i] << 8);
        k = (int)n;
    } else {
        if ((w = (WCHAR *)wrt_alloc(n * 2 + 2)) == NULL) return E_OUTOFMEMORY;
        if (cp == CP_UTF8) k = wrt_utf8(b, (int)n, w);
        else k = wrt_from_cp(cp, b, (int)n, w);
        if (!k) { wrt_free(w); return HR32(1113); }          /* ERROR_NO_UNICODE_TRANSLATION */
    }
    *out = hs_new(w, k); wrt_free(w);
    return S_OK;
}
typedef struct { WO *o; int what; IUnknown *to; } CJ;        /* what: 0 BufferAll, 1 buffer, 2 stream, 3 text, 4 written to a stream */
static HRESULT cres(CJ *j, WO *op)
{
    CNT *c = (CNT *)j->o->d; HRESULT hr = cload(j->o); ULONGLONG n = c->n; WO *q = NULL; void *u = NULL; HS s = NULL;
    if (FAILED(hr)) { wa_done(op, hr, NULL); return hr; }
    switch (j->what) {
    case 0: wa_done(op, S_OK, &n); break;
    case 1: q = wrt_buffer(c->b, c->n); if (!q) hr = E_OUTOFMEMORY; else u = wo_def(q); wa_done(op, hr, &u); break;
    case 2: q = wrt_memstream(c->b, c->n); if (!q) hr = E_OUTOFMEMORY; else hr = wo_qi(q, wrt_iid(WSS "IInputStream"), &u); wa_done(op, hr, &u); if (u) RELEASE(u); break;
    case 3: hr = ctext(j->o, &s); wa_done(op, hr, &s); hs_del(s); break;
    case 4: {
        void *w = NULL; DWORD done = 0; q = wrt_buffer(c->b, c->n);
        hr = q ? ((HRESULT (WINAPI *)(void *, void *, void **))VT(j->to)[6])(j->to, wo_def(q), &w) : E_OUTOFMEMORY; if (SUCCEEDED(hr)) hr = op_wait(w, 10, &done); if (w) RELEASE(w);
        n = done; wa_done(op, hr, &n); break; }
    }
    if (q) wo_rel(q);
    return hr;
}
static void cwork(WO *op, void *p) { CJ *j = (CJ *)p; cres(j, op); if (j->to) RELEASE(j->to); wo_rel(j->o); wrt_free(j); }
HRESULT wa_runx(const MIF *i, const char *cls, WAFN fn, void *ctx, void *out);
static HRESULT cstart(const WTH *h, DWORD *a, int what, int at)
{
    CJ *j; HRESULT hr;
    if (!a[at]) return E_POINTER; *(void **)a[at] = NULL; if (!SELF->d) return HR32(E_FAIL);
    if ((j = (CJ *)wrt_alloc(sizeof *j)) == NULL) return E_OUTOFMEMORY;
    j->o = SELF; wo_ref(j->o); j->what = what; if (what == 4) { j->to = (IUnknown *)a[1]; if (!j->to) { wo_rel(j->o); wrt_free(j); return E_POINTER; } ADDREF(j->to); }
    hr = wa_runx(result_of(h, at - 1), NULL, cwork, j, out_of(a, at));
    if (FAILED(hr)) { if (j->to) RELEASE(j->to); wo_rel(j->o); wrt_free(j); }
    return hr;
}
RAW(ct_all) { return cstart(h, a, 0, 1); }
RAW(ct_buf) { return cstart(h, a, 1, 1); }
RAW(ct_str) { return cstart(h, a, 2, 1); }
RAW(ct_text) { return cstart(h, a, 3, 1); }
RAW(ct_write) { return cstart(h, a, 4, 2); }
RAW(ct_len) { CNT *c = (CNT *)SELF->d; (void)h; if (!a[1] || !a[2]) return E_POINTER; *(ULONGLONG *)a[1] = c && !c->src ? c->n : 0; *(BYTE *)a[2] = (BYTE)(c && !c->src); return S_OK; }
RAW(ct_head) { WO *q; (void)h; if (!a[1]) return E_POINTER; *(void **)a[1] = NULL; q = CH(SELF); return q ? wo_give(q, out_of(a, 1)) : E_OUTOFMEMORY; }
static const WM M_CT[] = { { "get_Headers", (void *)ct_head }, { "BufferAllAsync", (void *)ct_all }, { "ReadAsBufferAsync", (void *)ct_buf }, { "ReadAsInputStreamAsync", (void *)ct_str }, { "ReadAsStringAsync", (void *)ct_text }, { "TryComputeLength", (void *)ct_len }, { "WriteToStreamAsync", (void *)ct_write }, { NULL, NULL } };
static WO *content(const char *cls, BYTE *b, DWORD n, const char *type, const char *cset)         /* takes b over */
{
    WO *o = wo_new(cls), *hd; CNT *c = o ? (CNT *)o->d : NULL; char t[120]; HS s;
    if (!c) { wrt_free(b); if (o) wo_rel(o); return NULL; }
    c->b = b; c->n = n; hd = CH(o);
    if (type && hd) { lstrcpyA(t, type); if (cset) { lstrcatA(t, "; charset="); lstrcatA(t, cset); } s = hs_a(t); hd_set(hd, "Content-Type", s); hs_del(s); }
    return o;
}
static HRESULT from_string(HS s, int enc, const char *type, void *out)
{
    UINT n; const WCHAR *w = hs_raw(s, &n); BYTE *b; DWORD k, i; WO *o;
    if (enc == 0) { k = wrt_to8(w, (int)n, NULL); if ((b = (BYTE *)wrt_alloc(k + 1)) == NULL) return E_OUTOFMEMORY; wrt_to8(w, (int)n, b); }
    else { k = n * 2; if ((b = (BYTE *)wrt_alloc(k + 2)) == NULL) return E_OUTOFMEMORY; memcpy(b, w, k); if (enc == 2) for (i = 0; i < k; i += 2) { BYTE c = b[i]; b[i] = b[i + 1]; b[i + 1] = c; } }
    o = content(WH "HttpStringContent", b, k, type, enc == 0 ? "UTF-8" : enc == 1 ? "UTF-16" : "UTF-16BE"); if (o) wrt_put_s(o, "*text", s);
    return wo_out(o, out);
}
RAW(cf_str)
{
    char t[80]; int three = !strcmp(MN, "CreateFromStringWithEncodingAndMediaType"), two = !strcmp(MN, "CreateFromStringWithEncoding"), at = three ? 4 : two ? 3 : 2;
    if (!a[at]) return E_POINTER; *(void **)a[at] = NULL; lstrcpyA(t, "text/plain"); if (three) hs_to_a((HS)a[3], t, sizeof t);
    return from_string((HS)a[1], three || two ? (int)a[2] : 0, t, out_of(a, at));
}
RAW(cf_buf)
{
    DWORD n = 0, off = 0, len; BYTE *p, *b; int at = !strcmp(MN, "CreateFromBuffer") ? 2 : 4; (void)h;
    if (!a[at]) return E_POINTER; *(void **)a[at] = NULL; if (!a[1]) return E_POINTER; p = wrt_bufbytes((void *)a[1], &n); len = n;
    if (at == 4) { off = a[2]; len = a[3]; if (off > n || len > n - off) return WE_BOUNDS; }
    if ((b = (BYTE *)wrt_alloc(len + 1)) == NULL) return E_OUTOFMEMORY; if (p) memcpy(b, p + off, len);
    return wo_out(content(WH "HttpBufferContent", b, len, NULL, NULL), out_of(a, at));
}
RAW(cf_stream) { WO *o; (void)h; if (!a[2]) return E_POINTER; *(void **)a[2] = NULL; if (!a[1]) return E_POINTER; if ((o = content(WH "HttpStreamContent", NULL, 0, NULL, NULL)) == NULL) return E_OUTOFMEMORY; ((CNT *)o->d)->src = (IUnknown *)a[1]; ADDREF(a[1]); return wo_out(o, out_of(a, 2)); }
static void form(SB *b, HS s)                                /* application/x-www-form-urlencoded */
{
    UINT n; const WCHAR *w = hs_raw(s, &n); int k = wrt_to8(w, (int)n, NULL), i; BYTE *u = (BYTE *)wrt_alloc(k + 1); char c[4]; if (!u) return;
    wrt_to8(w, (int)n, u);
    for (i = 0; i < k; i++) { BYTE x = u[i]; if (x == ' ') sb_a(b, "+"); else if ((x | 32) >= 'a' && (x | 32) <= 'z' || x >= '0' && x <= '9' || x == '-' || x == '_' || x == '.' || x == '*') { c[0] = (char)x; c[1] = 0; sb_a(b, c); } else { wsprintfA(c, "%%%02X", x); sb_a(b, c); } }
    wrt_free(u);
}
RAW(cf_form)
{
    SB b; void *it = NULL, *kv; BYTE more = 0; HRESULT hr; HS s; BYTE *q; int i; (void)h;
    if (!a[2]) return E_POINTER; *(void **)a[2] = NULL; if (!a[1]) return E_POINTER; memset(&b, 0, sizeof b);
    hr = ((HRESULT (WINAPI *)(void *, void **))VT(a[1])[6])((void *)a[1], &it); if (FAILED(hr) || !it) return hr;
    for (hr = ((HRESULT (WINAPI *)(void *, BYTE *))VT(it)[7])(it, &more); SUCCEEDED(hr) && more; hr = ((HRESULT (WINAPI *)(void *, BYTE *))VT(it)[8])(it, &more)) {
        kv = NULL; if (FAILED(hr = ((HRESULT (WINAPI *)(void *, void **))VT(it)[6])(it, &kv)) || !kv) break;
        if (b.n) sb_a(&b, "&");
        s = NULL; ((HRESULT (WINAPI *)(void *, HS *))VT(kv)[6])(kv, &s); form(&b, s); hs_del(s); sb_a(&b, "="); s = NULL; ((HRESULT (WINAPI *)(void *, HS *))VT(kv)[7])(kv, &s); form(&b, s); hs_del(s); RELEASE(kv);
    }
    RELEASE(it); if (FAILED(hr) || (q = (BYTE *)wrt_alloc(b.n + 1)) == NULL) { wrt_free(b.s); return FAILED(hr) ? hr : E_OUTOFMEMORY; }
    for (i = 0; i < b.n; i++) q[i] = (BYTE)b.s[i];
    i = b.n; wrt_free(b.s);
    return wo_out(content(WH "HttpFormUrlEncodedContent", q, (DWORD)i, "application/x-www-form-urlencoded", NULL), out_of(a, 2));
}
static const WM M_CFS[] = { { "*", (void *)cf_str }, { NULL, NULL } };
static const WM M_CFB[] = { { "*", (void *)cf_buf }, { NULL, NULL } };
static const WM M_CFT[] = { { "CreateFromInputStream", (void *)cf_stream }, { NULL, NULL } };
static const WM M_CFF[] = { { "Create", (void *)cf_form }, { NULL, NULL } };

/* ---- requests and answers --------------------------------------------------------------------------- */
static HRESULT rq_init(WO *o)
{
    HS g = hs_a("GET"); WO *m = method(g), *p = wmap_new("String", "Object", 0); hs_del(g); o->bag = 1;
    if (m) wrt_put_own(o, "Method", m); if (p) wrt_put_own(o, "Properties", p);
    return headers(o, WHH "HttpRequestHeaderCollection") ? S_OK : E_OUTOFMEMORY;
}
RAW(rq_make) { WO *o; (void)h; if (!a[3]) return E_POINTER; *(void **)a[3] = NULL; if ((o = wo_new(WH "HttpRequestMessage")) == NULL) return E_OUTOFMEMORY; if (a[1]) wrt_put_o(o, "Method", (void *)a[1]); wrt_put_o(o, "RequestUri", (void *)a[2]); return wo_out(o, out_of(a, 3)); }
static HRESULT rs_init(WO *o) { o->bag = 1; wrt_put_i(o, "StatusCode", 200); wrt_put_i(o, "Version", 2); return headers(o, WHH "HttpResponseHeaderCollection") ? S_OK : E_OUTOFMEMORY; }
RAW(rs_make) { WO *o; (void)h; if (!a[2]) return E_POINTER; *(void **)a[2] = NULL; if ((o = wo_new(WH "HttpResponseMessage")) == NULL) return E_OUTOFMEMORY; wrt_put_i(o, "StatusCode", (int)a[1]); return wo_out(o, out_of(a, 2)); }
static int fine(WO *o) { int s = wrt_get_i(o, "StatusCode", 0); return s >= 200 && s < 300; }
RAW(rs_ok) { (void)h; if (!a[1]) return E_POINTER; *(BYTE *)a[1] = (BYTE)fine(SELF); return S_OK; }
RAW(rs_ensure) { (void)h; if (!a[1]) return E_POINTER; *(void **)a[1] = NULL; if (!fine(SELF)) { char b[80]; wsprintfA(b, "Response status code does not indicate success: %d.", wrt_get_i(SELF, "StatusCode", 0)); return wrt_error((HRESULT)(0x80190000UL + wrt_get_i(SELF, "StatusCode", 0)), b); } return wo_give(SELF, out_of(a, 1)); }
static const WM M_RQF[] = { { "Create", (void *)rq_make }, { NULL, NULL } };
static const WM M_RSF[] = { { "Create", (void *)rs_make }, { NULL, NULL } };
static const WM M_RS[] = { { "get_IsSuccessStatusCode", (void *)rs_ok }, { "EnsureSuccessStatusCode", (void *)rs_ensure }, { NULL, NULL } };

/* ---- cookies --------------------------------------------------------------------------------------------- */
static WO *cookie(HS name, HS dom, HS path) { WO *o = wo_new(WH "HttpCookie"); if (o) { o->bag = 1; wrt_put_s(o, "Name", name); wrt_put_s(o, "Domain", dom); wrt_put_s(o, "Path", path); } return o; }
RAW(ck_make) { (void)h; if (!a[4]) return E_POINTER; *(void **)a[4] = NULL; if (!a[1]) return E_INVALIDARG; return wo_out(cookie((HS)a[1], (HS)a[2], (HS)a[3]), out_of(a, 4)); }
static const WM M_CKF[] = { { "Create", (void *)ck_make }, { NULL, NULL } };
static WO *g_jar;                                            /* a vector of HttpCookie, for the whole program */
static WO *jar(void) { wrt_lock(); if (!g_jar) g_jar = wv_new(WH "HttpCookie"); wrt_unlock(); return g_jar; }
static int hs_ci(HS x, HS y) { UINT n, m, i; const WCHAR *a = hs_raw(x, &n), *b = hs_raw(y, &m); if (n != m) return 0; for (i = 0; i < n; i++) if (low(a[i]) != low(b[i])) return 0; return 1; }
static LONGLONG now(void) { SYSTEMTIME y; FILETIME f; GetSystemTime(&y); SystemTimeToFileTime(&y, &f); return (LONGLONG)f.dwHighDateTime << 32 | f.dwLowDateTime; }
static int ck_past(WO *c) { LONGLONG t = 0; void *u = wrt_get_o(c, "Expires"); return u && wrt_unbox(u, PT_DATE, &t) && t <= now(); }
static int ck_put(WO *c)                                     /* 1: it took the place of another one */
{
    WO *j = jar(); DWORD i; int was = 0; void *u = wo_def(c); if (!j) return 0;
    wrt_lock();
    for (i = 0; i < wv_n(j); i++) { WO *k = wo_of(wv_at(j, i)); if (k && hs_same(wrt_get_s(k, "Name"), wrt_get_s(c, "Name")) && hs_ci(wrt_get_s(k, "Domain"), wrt_get_s(c, "Domain")) && hs_same(wrt_get_s(k, "Path"), wrt_get_s(c, "Path"))) { wv_del(j, i); was = 1; break; } }
    if (!ck_past(c)) wv_add(j, &u);
    wrt_unlock();
    return was;
}
typedef struct { WCHAR host[260]; WCHAR *path; int nh, np, port, tls; } ADR;
static int ck_mine(WO *c, const ADR *u)                      /* the cookie's domain: this host, or one it belongs to */
{
    UINT n, i; const WCHAR *d = hs_raw(wrt_get_s(c, "Domain"), &n); int dot = 0;
    if (n && *d == '.') d++, n--;
    if (!n || (int)n > u->nh) return 0;
    for (i = 0; i < n; i++) { if (low(d[i]) != low(u->host[u->nh - n + i])) return 0; if (d[i] == '.') dot = 1; }
    if ((int)n == u->nh) return 1;
    return dot && u->host[u->nh - n - 1] == '.' && !wrt_get_i(c, "*only", 0);
}
static int ck_fits(WO *c, const ADR *u)                      /* it is sent with this address */
{
    UINT n; const WCHAR *d = hs_raw(wrt_get_s(c, "Path"), &n);
    if (!ck_mine(c, u) || (int)n > u->np || memcmp(d, u->path, n * 2)) return 0;
    if (n && d[n - 1] != '/' && (int)n < u->np && u->path[n] != '/' && u->path[n] != '?') return 0;
    return u->tls || !wrt_get_i(c, "Secure", 0);
}
static void ck_store(const WCHAR *w, int n, const ADR *u)    /* one Set-Cookie line */
{
    int i, e, k, first = 1; WO *c = NULL; HS dom = NULL, path = NULL, name; LONGLONG t; WCHAR root = '/';
    for (i = 0; ; i = e + 1) {
        for (e = i; e < n && w[e] != ';'; e++) ;
        while (i < e && w[i] == ' ') i++;
        for (k = i; k < e && w[k] != '='; k++) ;
        if (first) { if (k >= e || k == i) return; name = trimmed(w + i, k - i); c = cookie(name, NULL, NULL); hs_del(name); if (!c) return; own_s(c, "Value", trimmed(w + k + 1, e - k - 1)); first = 0; }
        else if (same_na(w + i, k - i, "domain") && k < e) { hs_del(dom); dom = trimmed(w + k + 1, e - k - 1); }
        else if (same_na(w + i, k - i, "path") && k < e) { hs_del(path); path = trimmed(w + k + 1, e - k - 1); }
        else if (same_na(w + i, k - i, "secure")) wrt_put_i(c, "Secure", 1);
        else if (same_na(w + i, k - i, "httponly")) wrt_put_i(c, "HttpOnly", 1);
        else if (same_na(w + i, k - i, "expires") && k < e && !wrt_prop(c, "*age")) { HS s = trimmed(w + k + 1, e - k - 1); void *b = NULL; if (http_date(s, &t) && SUCCEEDED(box_ref(PT_DATE, &t, &b))) { wrt_put_o(c, "Expires", b); RELEASE(b); } hs_del(s); }
        else if (same_na(w + i, k - i, "max-age") && k < e) { HS s = trimmed(w + k + 1, e - k - 1); void *b = NULL; t = now() + (LONGLONG)number(s) * 10000000; if (SUCCEEDED(box_ref(PT_DATE, &t, &b))) { wrt_put_o(c, "Expires", b); RELEASE(b); } wrt_put_i(c, "*age", 1); hs_del(s); }
        if (e >= n) break;
    }
    if (!dom) { dom = hs_new(u->host, u->nh); wrt_put_i(c, "*only", 1); }                 /* only for this very host */
    if (!path || hs_raw(path, NULL)[0] != '/') { for (k = 0, i = 0; i < u->np && u->path[i] != '?'; i++) if (u->path[i] == '/') k = i; hs_del(path); path = k ? hs_new(u->path, k) : hs_new(&root, 1); }
    wrt_put_s(c, "Domain", dom); wrt_put_s(c, "Path", path); hs_del(dom); hs_del(path);
    if (ck_mine(c, u)) ck_put(c);                            /* a server speaks for itself and what it belongs to, for nobody else */
    wo_rel(c);
}
static void ck_line(SB *b, const ADR *u)
{
    WO *j = jar(); DWORD i; if (!j) return;
    wrt_lock();
    for (i = 0; i < wv_n(j); i++) { WO *c = wo_of(wv_at(j, i)); if (!c) continue; if (ck_past(c)) { wv_del(j, i--); continue; } if (!ck_fits(c, u)) continue; if (b->n) sb_a(b, "; "); sb_h(b, wrt_get_s(c, "Name")); sb_a(b, "="); sb_h(b, wrt_get_s(c, "Value")); }
    wrt_unlock();
}

/* ---- the way out: WinHTTP ----------------------------------------------------------------------------------- */
static struct {
    LPVOID (WINAPI *open)(LPCWSTR, DWORD, LPCWSTR, LPCWSTR, DWORD); LPVOID (WINAPI *conn)(LPVOID, LPCWSTR, WORD, DWORD); LPVOID (WINAPI *req)(LPVOID, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR *, DWORD);
    BOOL (WINAPI *opt)(LPVOID, DWORD, LPVOID, DWORD); BOOL (WINAPI *add)(LPVOID, LPCWSTR, DWORD, DWORD); BOOL (WINAPI *send)(LPVOID, LPCWSTR, DWORD, LPVOID, DWORD, DWORD, DWORD_PTR); BOOL (WINAPI *recv)(LPVOID, LPVOID);
    BOOL (WINAPI *query)(LPVOID, DWORD, LPCWSTR, LPVOID, LPDWORD, LPDWORD); BOOL (WINAPI *read)(LPVOID, LPVOID, DWORD, LPDWORD); BOOL (WINAPI *close)(LPVOID); BOOL (WINAPI *ie)(void *);
} W;
static LPVOID g_ses[2];                                      /* [1]: straight, without a proxy */
static int wh_get(void)
{
    static const char *const N[] = { "WinHttpOpen", "WinHttpConnect", "WinHttpOpenRequest", "WinHttpSetOption", "WinHttpAddRequestHeaders", "WinHttpSendRequest", "WinHttpReceiveResponse", "WinHttpQueryHeaders", "WinHttpReadData", "WinHttpCloseHandle", "WinHttpGetIEProxyConfigForCurrentUser" }; int i; FARPROC f[11];
    if (W.close) return 1;
    for (i = 0; i < 11; i++) if ((f[i] = wrt_shim(N[i])) == NULL) { wrt_once("Windows.Web.Http: this Windows has no WinHTTP, and REXNET.DLL is not there:", N[i]); return 0; }
    memcpy(&W, f, sizeof f);
    return 1;
}
static LPVOID session(int direct)
{
    struct { BOOL detect; LPWSTR url, proxy, bypass; } ie; LPVOID s;
    if (g_ses[direct]) return g_ses[direct];
    memset(&ie, 0, sizeof ie); if (!direct && !W.ie(&ie)) memset(&ie, 0, sizeof ie);
    s = ie.proxy ? W.open(NULL, 3, ie.proxy, ie.bypass, 0) : W.open(NULL, direct ? 1 : 0, NULL, NULL, 0);          /* the proxy of the Internet settings, else WinHTTP's own setting */
    wrt_lock(); if (g_ses[direct]) { if (s) W.close(s); s = g_ses[direct]; } else g_ses[direct] = s; wrt_unlock();
    return s;
}
static int split(HS u, ADR *r)                               /* http(s)://[user@]host[:port]/path?query */
{
    UINT n; const WCHAR *w = hs_raw(u, &n); int i, e, h; WCHAR slash = '/';
    memset(r, 0, sizeof *r); r->tls = begins(w, (int)n, "https://"); if (!r->tls && !begins(w, (int)n, "http://")) return 0;
    h = r->tls ? 8 : 7; for (e = h; e < (int)n && w[e] != '/' && w[e] != '?' && w[e] != '#'; e++) if (w[e] == '@') h = e + 1;
    for (i = h; i < e && w[i] != ':' && r->nh < 259; i++) { if (w[i] == '[') { for (; i < e && w[i] != ']'; i++) if (w[i] != '[') r->host[r->nh++] = w[i]; continue; } r->host[r->nh++] = w[i]; }
    if (i < e && w[i] == ':') for (i++; i < e; i++) r->port = r->port * 10 + w[i] - '0'; if (!r->port) r->port = r->tls ? 443 : 80;
    for (i = e; i < (int)n && w[i] != '#'; i++) ;
    if ((r->path = (WCHAR *)wrt_alloc((i - e + 2) * 2)) == NULL) return 0;
    if (i == e || w[e] == '?') r->path[r->np++] = slash; memcpy(r->path + r->np, w + e, (i - e) * 2); r->np += i - e; r->path[r->np] = 0;
    return r->nh > 0;
}
void *wa_prog(WO *op);                                       /* wrtcoll.c: whom the operation tells how far it is */
static HS uri_text(void *u) { HS s = NULL; if (u) ((HRESULT (WINAPI *)(void *, HS *))VT(u)[6])(u, &s); return s; }       /* AbsoluteUri */
static int is_content(const WCHAR *w, int n) { return begins(w, n, "Content-") || same_na(w, n, "Expires") || same_na(w, n, "Last-Modified"); }
static void wa_progress(WO *op, int stage, ULONGLONG sent, DWORD tosend, ULONGLONG got, HS total)
{
    void *p = wa_prog(op), *x = NULL, *y = NULL; ULONGLONG v; DWORD b[12];
    if (!p) return;
    if (tosend) { v = tosend; box_ref(PT_U8, &v, &x); } if (total) { v = number(total); box_ref(PT_U8, &v, &y); }
    memset(b, 0, sizeof b); b[0] = (DWORD)wo_def(op); b[1] = (DWORD)stage; memcpy(b + 3, &sent, 8); b[5] = (DWORD)x; memcpy(b + 7, &got, 8); b[9] = (DWORD)y;
    wo_call((WF *)p, 3, b, 11 * 4 + 0); if (x) RELEASE(x); if (y) RELEASE(y); RELEASE(p);
}
static HRESULT http_once(WO *req, const ADR *u, const char *verb, const BYTE *body, DWORD nbody, int direct, int nocookie, int noauth, WO *op, WO **resp)
{
    LPVOID s = session(direct), c = NULL, r = NULL; HRESULT hr = S_OK; WO *hd = headers(req, WHH "HttpRequestHeaderCollection"), *ch, *rs = NULL, *rh; void *ct = wrt_get_o(req, "Content"); DWORD i, n, st = 0, off = 2 | 4 | 1, k = 4, ver = 0; HS a, b; SB l; WCHAR v[16], *raw = NULL; BYTE *d = NULL; DWORD nd = 0, cap = 0;
    if (!s) return HR32(GetLastError());
    if ((c = W.conn(s, u->host, (WORD)u->port, 0)) == NULL) return HR32(GetLastError());
    for (i = 0; verb[i] && i < 15; i++) v[i] = (BYTE)verb[i]; v[i] = 0;
    if ((r = W.req(c, v, u->path, NULL, NULL, NULL, u->tls ? 0x00800000UL : 0)) == NULL) { hr = HR32(GetLastError()); goto out; }
    W.opt(r, 63, &off, 4);                                   /* WINHTTP_OPTION_DISABLE_FEATURE: redirections, authentication, cookies */
    for (n = 0; n < 2; n++) {
        ch = n ? wo_of(ct) ? CH(wo_of(ct)) : NULL : hd; if (n && ct && !ch) { void *z = NULL; ((HRESULT (WINAPI *)(void *, void **))VT(ct)[6])(ct, &z); ch = wo_of(z); if (z) RELEASE(z); }
        for (i = 0; ch && wmap_at(ch, i, &a, &b); i++) {
            UINT na; const WCHAR *w = hs_raw(a, &na); if (same_na(w, (int)na, "Content-Length") || (noauth && same_na(w, (int)na, "Authorization"))) continue;
            memset(&l, 0, sizeof l); sb_h(&l, a); sb_a(&l, ": "); sb_h(&l, b); sb_a(&l, "\r\n"); if (l.s) W.add(r, l.s, (DWORD)l.n, 0x20000000UL | 0x80000000UL); wrt_free(l.s);          /* add, replace */
        }
    }
    if (!nocookie && !hd_get(hd, "Cookie")) { memset(&l, 0, sizeof l); ck_line(&l, u); if (l.n) { SB q; memset(&q, 0, sizeof q); sb_a(&q, "Cookie: "); sb_n(&q, l.s, l.n); sb_a(&q, "\r\n"); W.add(r, q.s, (DWORD)q.n, 0x20000000UL | 0x80000000UL); wrt_free(q.s); } wrt_free(l.s); }
    wa_progress(op, 30, 0, nbody, 0, NULL);                  /* ConnectingToServer */
    if (!W.send(r, NULL, 0, nbody ? (LPVOID)body : NULL, nbody, nbody, 0)) { hr = HR32(GetLastError()); goto out; }
    wa_progress(op, 70, nbody, nbody, 0, NULL);              /* WaitingForResponse */
    if (!W.recv(r, NULL)) { hr = HR32(GetLastError()); goto out; }
    if (!W.query(r, 19 | 0x20000000UL, NULL, &st, &k, NULL)) { hr = HR32(GetLastError()); goto out; }                /* the number of the status */
    if ((rs = wo_new(WH "HttpResponseMessage")) == NULL || (ch = NULL, rh = headers(rs, WHH "HttpResponseHeaderCollection")) == NULL) { hr = E_OUTOFMEMORY; goto out; }
    wrt_put_i(rs, "StatusCode", (int)st); wrt_put_i(rs, "Source", 2);
    { WO *co = content(WH "HttpStreamContent", NULL, 0, NULL, NULL); if (!co) { hr = E_OUTOFMEMORY; goto out; } ch = CH(co); wrt_put_own(rs, "Content", co); wo_ref(ch);
    k = 0; W.query(r, 22, NULL, NULL, &k, NULL); if (k && (raw = (WCHAR *)wrt_alloc(k + 4)) != NULL && W.query(r, 22, NULL, raw, &k, NULL)) {          /* all headers, a line each */
        WCHAR *p = raw, *e; int line = 0;
        for (; *p; p = e, line++) {
            WCHAR *q; for (e = p; *e && *e != '\n'; e++) ; q = e; while (q > p && (q[-1] == '\r' || q[-1] == ' ')) q--; if (*e) e++;
            if (!line) { ver = begins(p, (int)(q - p), "HTTP/1.0") ? 1 : begins(p, (int)(q - p), "HTTP/2") ? 3 : 2; while (p < q && *p != ' ') p++; while (p < q && *p == ' ') p++; while (p < q && *p != ' ') p++; own_s(rs, "ReasonPhrase", trimmed(p, (int)(q - p))); continue; }
            { WCHAR *z = p; HS name, val; while (z < q && *z != ':') z++; if (z >= q) continue; name = trimmed(p, (int)(z - p)); val = trimmed(z + 1, (int)(q - z - 1)); if (name) { if (!nocookie && same_na(p, (int)(z - p), "Set-Cookie")) ck_store(hs_raw(val, NULL), val ? (int)(q - z - 1) - (z[1] == ' ') : 0, u); hd_add(is_content(p, (int)(z - p)) ? ch : rh, name, val); } hs_del(name); hs_del(val); }
        }
    }
    wrt_put_i(rs, "Version", (int)ver); b = hd_get(ch, "Content-Length"); if (hd_get(ch, "Content-Encoding")) wrt_once("Windows.Web.Http: a packed answer nobody asked for is given out as it is", "");
    for (;;) {
        DWORD got = 0; if (nd + 32768 > cap) { DWORD z = cap * 2 + 65536; BYTE *q = (BYTE *)wrt_alloc(z); if (!q) { hr = E_OUTOFMEMORY; break; } if (d) memcpy(q, d, nd); wrt_free(d); d = q; cap = z; }
        if (!W.read(r, d + nd, 32768, &got)) { hr = HR32(GetLastError()); break; }
        if (!got) break; nd += got; wa_progress(op, 90, nbody, nbody, nd, b);
    }
    ((CNT *)co->d)->b = d; ((CNT *)co->d)->n = nd; d = NULL; wo_rel(ch); }
out:
    if (r) W.close(r); if (c) W.close(c); wrt_free(raw); wrt_free(d);
    if (FAILED(hr)) { if (rs) wo_rel(rs); return hr; }
    *resp = rs;
    return S_OK;
}
static HRESULT http_send(WO *req, WO *flt, WO *op, WO **resp)
{
    ADR u; HRESULT hr; BYTE *body = NULL; DWORD nbody = 0; char verb[16]; HS s = uri_text(wrt_get_o(req, "RequestUri")), loc; WO *m = wo_of(wrt_get_o(req, "Method")), *base; int hop, noauth = 0, st, follow = flt ? wrt_get_i(flt, "AllowAutoRedirect", 1) : 1, direct = flt ? !wrt_get_i(flt, "UseProxy", 1) : 0, nocookie = flt ? wrt_get_i(flt, "CookieUsageBehavior", 0) == 1 : 0; WCHAR h0[260];
    *resp = NULL; if (!s) return E_INVALIDARG; if (!wh_get()) { hs_del(s); return HR32(ERROR_NOT_SUPPORTED); }
    if (flt) { WO *v = wo_of(wrt_get_o(flt, "IgnorableServerCertificateErrors")); if (v && wv_n(v)) wrt_once("Windows.Web.Http: errors of a server's certificate are not ignored, though the program asks for it", ""); }
    if (FAILED(hr = cbytes(wrt_get_o(req, "Content"), &body, &nbody))) { hs_del(s); return hr; }
    lstrcpyA(verb, "GET"); if (m) hs_to_a(wrt_get_s(m, "Method"), verb, sizeof verb);
    for (hop = 0; ; hop++) {
        if (!split(s, &u)) { wrt_free(u.path); hr = HR32(12006); break; }                 /* ERROR_WINHTTP_UNRECOGNIZED_SCHEME */
        if (!hop) memcpy(h0, u.host, sizeof h0); else if (memcmp(h0, u.host, (u.nh + 1) * 2)) noauth = 1;          /* what opens one server is not shown to another */
        hr = http_once(req, &u, verb, body, nbody, direct, nocookie, noauth, op, resp); wrt_free(u.path); if (FAILED(hr)) break;
        wrt_put_s(headers(*resp, WHH "HttpResponseHeaderCollection"), "*base", s); st = wrt_get_i(*resp, "StatusCode", 0); loc = hd_get(headers(*resp, WHH "HttpResponseHeaderCollection"), "Location");
        if (!follow || !loc || !(st == 301 || st == 302 || st == 303 || st == 307 || st == 308) || hop >= 10) break;
        if ((base = joined(s, loc)) == NULL) break;
        loc = uri_text(wo_def(base)); wo_rel(base); if (!loc) break;
        if (u.tls && !begins(hs_raw(loc, NULL), 8, "https://")) { hs_del(loc); break; }                /* never from a safe place to an unsafe one */
        hs_del(s); s = loc; wo_rel(*resp); *resp = NULL;
        if (st == 303 || ((st == 301 || st == 302) && !lstrcmpA(verb, "POST"))) { lstrcpyA(verb, "GET"); wrt_free(body); body = NULL; nbody = 0; }
    }
    wrt_free(body);
    if (SUCCEEDED(hr)) { WO *f = wrt_uri(s); if (f && hop) wrt_put_own(req, "RequestUri", f); else if (f) wo_rel(f); wrt_put_o(*resp, "RequestMessage", wo_def(req)); }
    hs_del(s);
    if (wrt_tracing) wrt_log("http: %s, %s %08lx, status %d, %lu bytes", u.tls ? "TLS" : "plain", verb, hr, *resp ? wrt_get_i(*resp, "StatusCode", 0) : 0, *resp && wrt_get_o(*resp, "Content") ? ((CNT *)wo_of(wrt_get_o(*resp, "Content"))->d)->n : 0);
    return hr;
}

/* ---- HttpBaseProtocolFilter, HttpClient ------------------------------------------------------------------------------ */
static HRESULT fl_init(WO *o)
{
    BYTE y = 1; WO *v = wv_new("Windows.Security.Cryptography.Certificates.ChainValidationResult"); o->bag = 1;
    wrt_put(o, "AllowAutoRedirect", 'b', &y, 1); wrt_put(o, "AllowUI", 'b', &y, 1); wrt_put(o, "AutomaticDecompression", 'b', &y, 1); wrt_put(o, "UseProxy", 'b', &y, 1); wrt_put_i(o, "MaxConnectionsPerServer", 6); if (v) wrt_put_own(o, "IgnorableServerCertificateErrors", v);
    v = wo_new(WH "Filters.HttpCacheControl"); if (v) { v->bag = 1; wrt_put_own(o, "CacheControl", v); }
    v = wo_new(WH "HttpCookieManager"); if (v) wrt_put_own(o, "CookieManager", v);
    return S_OK;
}
typedef struct { WO *req; WO *flt; IUnknown *other; int what, tried; } HJ;               /* what: 0 the answer, 1 its text, 2 its bytes, 3 its stream; other: a filter of the program's own; tried: IHttpClient2 */
static void hj_free(HJ *j) { if (j->req) wo_rel(j->req); if (j->flt) wo_rel(j->flt); if (j->other) RELEASE(j->other); wrt_free(j); }
static void hwork(WO *op, void *p)
{
    HJ *j = (HJ *)p; WO *rs = NULL, *q = NULL, *co, *res = NULL; void *u = NULL, *x = NULL; HS s = NULL; HRESULT hr; const void *v = &u;
    if (j->other) { void *o2 = NULL; hr = ((HRESULT (WINAPI *)(void *, void *, void **))VT(j->other)[6])(j->other, wo_def(j->req), &o2); if (SUCCEEDED(hr)) hr = op_wait(o2, 10, &x); if (o2) RELEASE(o2); if (SUCCEEDED(hr) && (rs = wo_of(x)) == NULL) hr = E_FAIL; if (rs) wo_ref(rs); if (x) RELEASE(x); }
    else hr = http_send(j->req, j->flt, op, &rs);
    if (SUCCEEDED(hr) && j->what) {
        CNT *c; co = wo_of(wrt_get_o(rs, "Content")); c = co && co->fin == cfin ? (CNT *)co->d : NULL;
        if (!fine(rs)) hr = (HRESULT)(0x80190000UL + wrt_get_i(rs, "StatusCode", 0));
        else if (c && SUCCEEDED(hr = cload(co))) {
            if (j->what == 1) { hr = ctext(co, &s); v = &s; }
            else { q = j->what == 2 ? wrt_buffer(c->b, c->n) : wrt_memstream(c->b, c->n); if (!q) hr = E_OUTOFMEMORY; else hr = wo_qi(q, wrt_iid(j->what == 2 ? WSS "IBuffer" : WSS "IInputStream"), &u); }
        }
    } else if (SUCCEEDED(hr)) { u = wo_def(rs); if (u) ADDREF(u); }
    if (j->tried) {                                          /* an answer in every case: what came, or what went wrong */
        static const char *const N[] = { "HttpRequestResult", "HttpGetStringResult", "HttpGetBufferResult", "HttpGetInputStreamResult" }; char b[80]; BYTE ok = (BYTE)SUCCEEDED(hr);
        lstrcpyA(b, WH); lstrcatA(b, N[j->what]); res = wo_new(b);
        if (res) { res->bag = 1; wrt_put(res, "ExtendedError", 'v', &hr, 4); wrt_put(res, "Succeeded", 'b', &ok, 1); wrt_put_o(res, "RequestMessage", wo_def(j->req)); if (rs) wrt_put_o(res, "ResponseMessage", wo_def(rs)); if (ok && j->what == 1) wrt_put_s(res, "Value", s); else if (ok && j->what) wrt_put_o(res, "Value", u); if (u) RELEASE(u); u = wo_def(res); v = &u; hr = S_OK; } else hr = E_OUTOFMEMORY;
        wa_done(op, hr, v); if (res) wo_rel(res);
    } else { wa_done(op, hr, v); if (u) RELEASE(u); }
    hs_del(s); if (q) wo_rel(q); if (rs) wo_rel(rs); hj_free(j);
}
static HRESULT hstart(const WTH *h, WO *cl, WO *req, int what, int tried, int k, void *out)               /* takes req over; k: which parameter hands the operation out */
{
    HJ *j = (HJ *)wrt_alloc(sizeof *j); void *f = cl ? wrt_get_o(cl, "*filter") : NULL; WO *d = cl ? wo_of(wrt_get_o(cl, "DefaultRequestHeaders")) : NULL, *hd; DWORD i; HS a, b; HRESULT hr;
    if (!j) { wo_rel(req); return E_OUTOFMEMORY; }
    j->req = req; j->what = what; j->tried = tried;
    if (d && (hd = headers(req, WHH "HttpRequestHeaderCollection")) != NULL) for (i = 0; wmap_at(d, i, &a, &b); i++) if (!wmap_find(hd, &a)) wmap_put(hd, &a, &b);
    if (f) { WO *o = wo_of(f); if (o && o->c && !strcmp(NM(o->c->name), WH "Filters.HttpBaseProtocolFilter")) { j->flt = o; wo_ref(o); } else { j->other = (IUnknown *)f; ADDREF(f); } }
    hr = wa_runx(result_of(h, k), NULL, hwork, j, out); if (FAILED(hr)) hj_free(j);
    return hr;
}
static WO *request(const char *verb, void *uri, void *body)
{
    WO *r = wo_new(WH "HttpRequestMessage"), *m; HS s; if (!r) return NULL;
    s = hs_a(verb); m = method(s); hs_del(s); if (m) wrt_put_own(r, "Method", m); wrt_put_o(r, "RequestUri", uri); if (body) wrt_put_o(r, "Content", body);
    return r;
}
RAW(cl_any)                                                  /* every method of IHttpClient and IHttpClient2 that sends something */
{
    const char *m = MN; int tried = !strncmp(m, "Try", 3), what, k = 0; WT t; WO *r; void *out; const char *verb = "GET"; void *body = NULL;
    if (tried) m += 3;
    if (h->op == 'g') return WRT_PASS;
    while ((what = wm_args(h->m, h->inst, k, &t)) != 0 && !(what & 0x80)) k++;
    if (!what || (out = (void *)a[k + 1]) == NULL) return E_POINTER;
    *(void **)out = NULL; if (!a[1]) return E_POINTER;
    what = !strcmp(m, "GetStringAsync") ? 1 : !strcmp(m, "GetBufferAsync") ? 2 : !strcmp(m, "GetInputStreamAsync") ? 3 : 0;
    if (!strcmp(m, "SendRequestAsync")) { r = wo_of((void *)a[1]); if (!r) return E_INVALIDARG; wo_ref(r); }
    else { if (!strcmp(m, "DeleteAsync")) verb = "DELETE"; else if (!strcmp(m, "PostAsync")) verb = "POST", body = (void *)a[2]; else if (!strcmp(m, "PutAsync")) verb = "PUT", body = (void *)a[2]; else if (strncmp(m, "Get", 3)) return WRT_PASS; if ((r = request(verb, (void *)a[1], body)) == NULL) return E_OUTOFMEMORY; }
    return hstart(h, SELF, r, what, tried, k, out);
}
RAW(fl_send) { WO *r = wo_of((void *)a[1]); HJ *j; HRESULT hr; if (!a[2]) return E_POINTER; *(void **)a[2] = NULL; if (!r) return E_INVALIDARG; if ((j = (HJ *)wrt_alloc(sizeof *j)) == NULL) return E_OUTOFMEMORY; j->req = r; wo_ref(r); j->flt = SELF; wo_ref(SELF); hr = wa_runx(result_of(h, 1), NULL, hwork, j, out_of(a, 2)); if (FAILED(hr)) hj_free(j); return hr; }
static HRESULT cl_init(WO *o) { WO *h = wo_new(WHH "HttpRequestHeaderCollection"); if (!h) return E_OUTOFMEMORY; wrt_put_own(o, "DefaultRequestHeaders", h); return S_OK; }
RAW(cl_make) { WO *o; (void)h; if (!a[2]) return E_POINTER; *(void **)a[2] = NULL; if ((o = wo_new(WH "HttpClient")) == NULL) return E_OUTOFMEMORY; if (a[1]) { void *f = NULL; if (FAILED(QI(a[1], wrt_iid(WH "Filters.IHttpFilter"), &f)) || !f) { wo_rel(o); return E_INVALIDARG; } wrt_put_o(o, "*filter", f); RELEASE(f); } return wo_out(o, out_of(a, 2)); }
static const WM M_CL[] = { { "*", (void *)cl_any }, { NULL, NULL } };
static const WM M_CLF[] = { { "Create", (void *)cl_make }, { NULL, NULL } };
static const WM M_FL[] = { { "SendRequestAsync", (void *)fl_send }, { NULL, NULL } };

/* HttpCookieManager */
RAW(cm_set) { WO *c = wo_of((void *)a[1]); WT t; int at = wm_args(h->m, h->inst, 1, &t) & 0x80 ? 2 : 3; if (!a[at]) return E_POINTER; *(BYTE *)a[at] = 0; if (!c) return E_POINTER; *(BYTE *)a[at] = (BYTE)ck_put(c); return S_OK; }
RAW(cm_del) { WO *c = wo_of((void *)a[1]), *j = jar(); DWORD i; (void)h; if (!c || !j) return E_POINTER; wrt_lock(); for (i = 0; i < wv_n(j); i++) { WO *k = wo_of(wv_at(j, i)); if (hs_same(wrt_get_s(k, "Name"), wrt_get_s(c, "Name")) && hs_ci(wrt_get_s(k, "Domain"), wrt_get_s(c, "Domain")) && hs_same(wrt_get_s(k, "Path"), wrt_get_s(c, "Path"))) { wv_del(j, i); break; } } wrt_unlock(); return S_OK; }
RAW(cm_get)
{
    ADR u; WO *v, *j = jar(); DWORD i; HS s; (void)h;
    if (!a[2]) return E_POINTER; *(void **)a[2] = NULL; if (!a[1]) return E_POINTER; if ((v = wo_new(WH "HttpCookieCollection")) == NULL || !j) return E_OUTOFMEMORY;
    s = uri_text((void *)a[1]);
    if (split(s, &u)) { wrt_lock(); for (i = 0; i < wv_n(j); i++) { void *q = wv_at(j, i); WO *c = wo_of(q); if (!ck_past(c) && ck_fits(c, &u)) wv_add(v, &q); } wrt_unlock(); }
    wrt_free(u.path); hs_del(s);
    return wo_out(v, out_of(a, 2));
}
static const WM M_CM[] = { { "SetCookie", (void *)cm_set }, { "DeleteCookie", (void *)cm_del }, { "GetCookies", (void *)cm_get }, { NULL, NULL } };

const WI wrt_i_http[] = {
    { WHH "IHttpRequestHeaderCollection", M_HD, 1 }, { WHH "IHttpResponseHeaderCollection", M_HD, 1 }, { WHH "IHttpContentHeaderCollection", M_HD, 1 }, { WHH "I*", M_HV, 1 },
    { WH "IHttpMethodStatics", M_MTS, 1 }, { WH "IHttpMethodFactory", M_MTF, 1 }, { WH "IHttpContent", M_CT, 1 }, { WH "IHttpStringContentFactory", M_CFS, 1 }, { WH "IHttpBufferContentFactory", M_CFB, 1 }, { WH "IHttpStreamContentFactory", M_CFT, 1 }, { WH "IHttpFormUrlEncodedContentFactory", M_CFF, 1 },
    { WH "IHttpRequestMessageFactory", M_RQF, 1 }, { WH "IHttpResponseMessageFactory", M_RSF, 1 }, { WH "IHttpResponseMessage", M_RS, 1 }, { WH "IHttpCookieFactory", M_CKF, 1 }, { WH "IHttpCookieManager", M_CM, 1 },
    { WH "IHttpClientFactory", M_CLF, 1 }, { WH "IHttpClient", M_CL, 1 }, { WH "IHttpClient2", M_CL, 1 }, { WH "Filters.IHttpFilter", M_FL, 1 }, { NULL, NULL, 0 } };
const WC wrt_c_http[] = {
    { WHH "HttpRequestHeaderCollection", hd_init, 0 }, { WHH "HttpResponseHeaderCollection", hd_init, 0 }, { WHH "HttpContentHeaderCollection", hd_init, 0 },
    { WHH "*", hh_init, 0 }, { WH "HttpMethod", NULL, 1 }, { WH "HttpStringContent", cinit, 0 }, { WH "HttpBufferContent", cinit, 0 }, { WH "HttpStreamContent", cinit, 0 }, { WH "HttpFormUrlEncodedContent", cinit, 0 },
    { WH "HttpRequestMessage", rq_init, 1 }, { WH "HttpResponseMessage", rs_init, 1 }, { WH "HttpCookieCollection", wv_init, 0 }, { WH "HttpClient", cl_init, 1 }, { WH "Filters.HttpBaseProtocolFilter", fl_init, 1 }, { NULL, NULL, 0 } };
