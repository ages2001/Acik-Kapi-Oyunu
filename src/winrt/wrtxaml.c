/*
 * wrtxaml.c - RetroExtender's Windows Runtime: XAML - programs, windows, properties, events
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Every class of Windows.UI.Xaml comes from the tables like all others; a
 * property is kept with its object (wrtobj.c), and wrtxlay.c looks there for
 * what it needs.  Here is what makes them more than a list of values:
 *
 *   - values as a page or a program writes them ("Auto,2*", "#FF102030",
 *     "10,0") become what the property's method takes, by its type
 *   - DependencyProperty: GetValue, SetValue, attached properties, properties
 *     the program registers, callbacks
 *   - Application and Window, Frame and its pages, resources
 *   - events that go up the tree, and where they come from: mouse and keys
 *
 * Styles' templates, bindings and animations: see docs/UWP.md for what is
 * done and what is not.
 */
#include <math.h>
#include "wrtxaml.h"
#include "../common/rexlegacy.h"
#include "xacolors.h"
#define WUX "Windows.UI.Xaml."
#define WUC "Windows.UI.Xaml.Controls."
#define WM_LAYOUT (WM_USER + 92)
static double g_nan, g_inf;
static void consts(void) { static const DWORD n[2] = { 0, 0x7FF80000UL }, i[2] = { 0, 0x7FF00000UL }; memcpy(&g_nan, n, 8); memcpy(&g_inf, i, 8); }
static int isnan_(double d) { DWORD w[2]; memcpy(w, &d, 8); return (w[1] & 0x7FF00000UL) == 0x7FF00000UL && ((w[1] & 0xFFFFF) || w[0]); }
static const char *tname(const WT *t) { return NM(wm_ty[t->type].name); }
static const char *tail(const char *s) { const char *b = s; for (; *s; s++) if (*s == '.') b = s + 1; return b; }

/* ---- names that stay ------------------------------------------------------------------------ */
typedef struct KEY { struct KEY *next; DWORD h; char s[1]; } KEY;
static KEY *g_keys[64];
static const char *keep(const char *s)
{
    DWORD h = wrt_hash(s); KEY *k;
    wrt_lock();
    for (k = g_keys[h & 63]; k; k = k->next) if (k->h == h && !strcmp(k->s, s)) break;
    if (!k && (k = (KEY *)wrt_alloc(sizeof *k + lstrlenA(s))) != NULL) { lstrcpyA(k->s, s); k->h = h; k->next = g_keys[h & 63]; g_keys[h & 63] = k; }
    wrt_unlock();
    return k ? k->s : "";
}
const char *xa_key(const char *owner, const char *prop) { char b[200]; if (!owner) return keep(prop); wsprintfA(b, "%.90s.%.100s", tail(owner), prop); return keep(b); }

/* ---- methods by name --------------------------------------------------------------------------- */
typedef struct { const MIF *i; const MME *m; int slot; } MTH;
static int joined(const char *n, const char *a, const char *b) { while (*a) if (*n++ != *a++) return 0; return !strcmp(n, b); }
static int method(const MCL *c, int fac, const char *pre, const char *prop, MTH *r)
{
    static struct { const MCL *c; DWORD h; MTH m; int fac; } cache[128]; DWORD h = wrt_hash(prop) * 31 + (BYTE)pre[0]; int at = (int)((h ^ (DWORD)(c - wm_cl) * 7) & 127), k, q; const MCL *b;
    if (cache[at].c == c && cache[at].h == h && cache[at].fac == fac) { *r = cache[at].m; return r->i != NULL; }
    r->i = NULL;
    for (b = c; b && !r->i; b = b->base == 0xFFFF ? NULL : wm_cl + b->base) {
        const WORD *l = (const WORD *)(wm_ls + (fac ? b->facs : b->ifs)); int n = fac ? b->nfac : b->nif;
        for (k = 0; k < n && !r->i; k++) {
            const MIF *i = wm_if + l[2 * k]; if (i->kind == 3) continue;
            for (q = 0; q < i->nm; q++) if (joined(NM(wm_me[i->first + q].name), pre, prop)) { r->i = i; r->m = wm_me + i->first + q; r->slot = 6 + q; break; }
        }
    }
    wrt_lock(); cache[at].c = c; cache[at].h = h; cache[at].fac = fac; cache[at].m = *r; wrt_unlock();
    return r->i != NULL;
}

/* ---- values ---------------------------------------------------------------------------------------- */
static double wnum(const WCHAR **pp, int *ok)                /* a number; *ok: there was one */
{
    const WCHAR *p = *pp; double v = 0, f = 1; int neg = 0, n = 0, e = 0, en = 0;
    while (*p == ' ' || *p == ',' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    if (*p == '-' || *p == '+') neg = *p++ == '-';
    for (; *p >= '0' && *p <= '9'; p++, n++) v = v * 10 + (*p - '0');
    if (*p == '.') for (p++; *p >= '0' && *p <= '9'; p++, n++) { f /= 10; v += (*p - '0') * f; }
    if (n && (*p == 'e' || *p == 'E') && ((p[1] >= '0' && p[1] <= '9') || p[1] == '-' || p[1] == '+')) { p++; if (*p == '-' || *p == '+') en = *p++ == '-'; for (; *p >= '0' && *p <= '9'; p++) e = e * 10 + (*p - '0'); if (e > 300) e = 300; for (; e; e--) v = en ? v / 10 : v * 10; }
    *ok = n > 0; *pp = p;
    return neg ? -v : v;
}
static int numbers(HS s, float *q, int max) { const WCHAR *p = hs_raw(s, NULL); int n = 0, ok; while (n < max) { double d = wnum(&p, &ok); if (!ok) break; q[n++] = (float)d; } return n; }
static int wsame(const WCHAR *w, UINT n, const char *s) { UINT i; for (i = 0; i < n && s[i]; i++) if ((w[i] | 32) != (WCHAR)((BYTE)s[i] | 32)) return 0; return i == n && !s[i]; }
static int colour(HS s, DWORD *c)
{
    UINT n, i, d; const WCHAR *w = hs_raw(s, &n); DWORD v = 0;
    if (n && w[0] == '#') {
        for (i = 1; i < n; i++) { d = w[i] | 32; d = d >= '0' && d <= '9' ? d - '0' : d >= 'a' && d <= 'f' ? d - 'a' + 10 : 16; if (d > 15) return 0; v = v << 4 | d; }
        if (n == 4) { v = 0xFF000000UL | (v & 0xF00) * 0x1100 | (v & 0xF0) * 0x110 | (v & 0xF) * 0x11; } else if (n == 5) v = (v & 0xF000) * 0x11000UL | (v & 0xF00) * 0x1100 | (v & 0xF0) * 0x110 | (v & 0xF) * 0x11; else if (n == 7) v |= 0xFF000000UL; else if (n != 9) return 0;
        *c = v; return 1;
    }
    for (i = 0; i < sizeof COL / sizeof COL[0]; i++) if (wsame(w, n, COL[i].n)) { *c = COL[i].c; return 1; }
    return 0;
}
static int is_str(IUnknown *u, HS *s) { return wrt_box_kind(u) == PT_STRING && wrt_unbox(u, PT_STRING, s) > 0; }
static int number(const XV *v, double *d)
{
    int ok; const WCHAR *p; BYTE b; HS s;
    switch (v->k) {
    case XK_BOOL: case XK_INT: case XK_ENUM: *d = v->v.i; return 1;
    case XK_FLOAT: *d = v->v.f; return 1;
    case XK_STR: p = hs_raw(v->v.s, NULL); if ((*p | 32) == 'a' || (*p | 32) == 'n') { *d = g_nan; return 1; } if ((*p | 32) == 'i') { *d = g_inf; return 1; } *d = wnum(&p, &ok); return ok;
    case XK_OBJ: if (wrt_unbox(v->v.u, PT_F8, d) > 0) return 1; if (wrt_unbox(v->v.u, PT_BOOL, &b) > 0) { *d = b; return 1; } if (is_str(v->v.u, &s)) { p = hs_raw(s, NULL); *d = wnum(&p, &ok); hs_del(s); return ok; } return 0;
    default: return 0;
    }
}
static WO *brush(DWORD c) { WO *o = wo_new(WUX "Media.SolidColorBrush"); BYTE q[4]; q[0] = (BYTE)(c >> 24); q[1] = (BYTE)(c >> 16); q[2] = (BYTE)(c >> 8); q[3] = (BYTE)c; if (o) wrt_put(o, "Color", 'v', q, 4); return o; }
static WO *uri_of(HS s)                                      /* a page may name a file of the package without "ms-appx:///" */
{
    WO *u = wrt_uri(s); WCHAR w[600]; UINT n, i; const WCHAR *p; HS h; static const char pre[] = "ms-appx:///";
    if (u) return u;
    p = hs_raw(s, &n); if (n > 580) return NULL;
    for (i = 0; pre[i]; i++) w[i] = (WCHAR)pre[i];
    while (n && (*p == '/' || *p == '\\')) p++, n--;
    memcpy(w + i, p, n * 2); h = hs_new(w, (int)(i + n)); u = wrt_uri(h); hs_del(h);
    return u;
}
static HRESULT span_of(HS s, LONGLONG *t)                    /* "0:0:1.5", "Automatic", "Forever": the last two have a kind of their own (1, 2 is a time) */
{
    const WCHAR *p = hs_raw(s, NULL); double v[4]; int n = 0, ok, neg = *p == '-';
    if (neg) p++;
    while (n < 4) { v[n] = wnum(&p, &ok); if (!ok) return E_INVALIDARG; n++; if (*p != ':') break; p++; }
    { double q = n == 1 ? v[0] * 86400.0 : n == 2 ? v[0] * 3600 + v[1] * 60 : v[0] * 3600 + v[1] * 60 + v[2]; *t = (LONGLONG)(q * 10000000.0 + 0.5); if (neg) *t = -*t; }
    return S_OK;
}
static int unref(IUnknown *u, const WT *t, void *out)        /* IReference<struct>: its value */
{
    const MIF *i = wm_gen("Windows.Foundation.IReference`1", tname(t)); void *p = NULL; HRESULT hr;
    if (u && wrt_unbox_t(u, t, out)) return 1; if (!i || !u || FAILED(QI(u, &i->iid, &p)) || !p) return 0;
    hr = ((HRESULT (WINAPI *)(void *, void *))VT(p)[6])(p, out); RELEASE(p);
    return SUCCEEDED(hr);
}
static int word(const char *type, HS s, int *v);
static HRESULT structure(const XV *v, const WT *t, DWORD *out)
{
    const char *n = tail(tname(t)); float q[6]; int k = 0, i; double *g = (double *)out, d; DWORD c;
    if (v->k == XK_OBJ && unref(v->v.u, t, out)) return S_OK;
    if (v->k == XK_OBJ) { HS s; HRESULT hr; XV w; if (!is_str(v->v.u, &s)) { if (!v->v.u || !number(v, &d)) return (HRESULT)0x80004002L; w.k = XK_FLOAT; w.v.f = (float)d; return structure(&w, t, out); } w.k = XK_STR; w.v.s = s; hr = structure(&w, t, out); hs_del(s); return hr; }
    if (!strcmp(n, "Color")) { BYTE *b = (BYTE *)out; if (v->k == XK_COLOR) c = v->v.c; else if (v->k != XK_STR || !colour(v->v.s, &c)) return E_INVALIDARG; b[0] = (BYTE)(c >> 24); b[1] = (BYTE)(c >> 16); b[2] = (BYTE)(c >> 8); b[3] = (BYTE)c; return S_OK; }
    if (v->k == XK_STR) k = numbers(v->v.s, q, 6); else if (v->k == XK_THICK) { memcpy(q, v->v.q, 16); k = 4; } else if (v->k != XK_GRID && number(v, &d)) { q[0] = (float)d; k = 1; }
    if (!strcmp(n, "Thickness") || !strcmp(n, "CornerRadius")) { if (!k) return E_INVALIDARG; if (k == 1) q[1] = q[2] = q[3] = q[0]; else if (k == 2) { q[2] = q[0]; q[3] = q[1]; } for (i = 0; i < 4; i++) g[i] = q[i]; return S_OK; }
    if (!strcmp(n, "GridLength")) {
        if (v->k == XK_GRID) { g[0] = v->v.q[1]; out[2] = (DWORD)(int)v->v.q[0]; } else if (v->k == XK_STR) { UINT m; const WCHAR *w = hs_raw(v->v.s, &m); if (wsame(w, m, "Auto")) { g[0] = 1; out[2] = 0; } else { g[0] = k ? q[0] : 1; out[2] = m && w[m - 1] == '*' ? 2 : 1; } } else { g[0] = q[0]; out[2] = 1; }
        out[3] = 0; return S_OK;
    }
    if ((!strcmp(n, "KeyTime") || !strcmp(n, "TimeSpan") || !strcmp(n, "Duration")) && k == 1 && v->k != XK_STR) { LONGLONG l = (LONGLONG)(d * 1e7); memset(out, 0, t->size); memcpy(out, &l, 8); if (n[0] == 'D') out[2] = 1; return S_OK; }        /* seconds */
    if (!strcmp(n, "KeyTime") || !strcmp(n, "TimeSpan")) { if (v->k != XK_STR) return E_INVALIDARG; return span_of(v->v.s, (LONGLONG *)out); }
    if (!strcmp(n, "Duration")) { UINT m; const WCHAR *w; if (v->k != XK_STR) return E_INVALIDARG; w = hs_raw(v->v.s, &m); memset(out, 0, 16); if (wsame(w, m, "Automatic")) return S_OK; if (wsame(w, m, "Forever")) { out[2] = 2; return S_OK; } out[2] = 1; return span_of(v->v.s, (LONGLONG *)out); }
    if (!strcmp(n, "RepeatBehavior")) { UINT m; const WCHAR *w; if (v->k != XK_STR) return E_INVALIDARG; w = hs_raw(v->v.s, &m); memset(out, 0, 24); g[0] = 1; if (wsame(w, m, "Forever")) { out[4] = 2; return S_OK; } if (m && (w[m - 1] | 32) == 'x') { g[0] = k ? q[0] : 1; return S_OK; } out[4] = 1; return span_of(v->v.s, (LONGLONG *)(out + 2)); }        /* "3x", "Forever", a time */
    if (!strcmp(n, "FontWeight")) { static const struct { const char *n; WORD w; } f[] = { { "Normal", 400 }, { "Bold", 700 }, { "SemiBold", 600 }, { "Light", 300 }, { "SemiLight", 350 }, { "Thin", 100 }, { "ExtraLight", 200 }, { "Medium", 500 }, { "ExtraBold", 800 }, { "Black", 900 } }; UINT m; const WCHAR *w; out[0] = 0; if (v->k != XK_STR) { if (!k) return E_INVALIDARG; *(WORD *)out = (WORD)q[0]; return S_OK; } w = hs_raw(v->v.s, &m); for (i = 0; i < 10; i++) if (wsame(w, m, f[i].n)) { *(WORD *)out = f[i].w; return S_OK; } if (k) { *(WORD *)out = (WORD)q[0]; return S_OK; } return E_INVALIDARG; }
    if (!strcmp(n, "TypeName")) { if (v->k != XK_STR) return E_INVALIDARG; ((HS *)out)[0] = hs_dup(v->v.s); { char b[260]; hs_to_a(v->v.s, b, sizeof b); out[1] = wm_class(b) || wm_iface(b) ? 1 : 2; } return S_OK; }
    if (!strcmp(n, "Point") || !strcmp(n, "Size") || !strcmp(n, "Rect") || !strcmp(n, "Vector2") || !strcmp(n, "Vector3") || !strcmp(n, "Vector4")) { if (k * 4 < t->size) return E_INVALIDARG; memcpy(out, q, t->size); return S_OK; }
    if (!strcmp(n, "Matrix")) { if (k < 6) return E_INVALIDARG; for (i = 0; i < 6; i++) g[i] = q[i]; return S_OK; }
    wrt_once("no way from a text to a", tname(t));
    return E_INVALIDARG;
}
static HRESULT boxed(const XV *v, void **out)                /* as an object, as it is */
{
    BYTE b; WO *o; HRESULT hr; double d;
    switch (v->k) {
    case XK_NULL: *out = NULL; return S_OK;
    case XK_BOOL: b = (BYTE)(v->v.i != 0); return wrt_box(PT_BOOL, &b, out);
    case XK_INT: case XK_ENUM: return wrt_box(PT_I4, &v->v.i, out);
    case XK_FLOAT: d = v->v.f; return wrt_box(PT_F8, &d, out);
    case XK_STR: return wrt_box_s(v->v.s, out);
    case XK_COLOR: if ((o = brush(v->v.c)) == NULL) return E_OUTOFMEMORY; hr = wo_out(o, out); return hr;
    case XK_OBJ: *out = v->v.u; if (v->v.u) ADDREF(v->v.u); return S_OK;
    default: return E_INVALIDARG;
    }
}
static int is_colour(IUnknown *u, DWORD *c)                  /* a Color in a box */
{
    const MIF *i = wm_gen("Windows.Foundation.IReference`1", "Windows.UI.Color"); void *p = NULL; BYTE b[4]; int ok; if (!i || FAILED(QI(u, &i->iid, &p)) || !p) return 0;
    ok = SUCCEEDED(((HRESULT (WINAPI *)(void *, void *))VT(p)[6])(p, b)); RELEASE(p); *c = (DWORD)b[0] << 24 | (DWORD)b[1] << 16 | (DWORD)b[2] << 8 | b[3]; return ok;
}
static HRESULT object(const XV *v, const WT *t, DWORD *out)
{
    const char *n = tname(t); const MTY *y = wm_ty + t->type; HS s = NULL; int own = 0; WO *o = NULL; HRESULT hr; const MIF *i = NULL; DWORD c;
    out[0] = 0;
    if (v->k == XK_NULL || (v->k == XK_OBJ && !v->v.u)) return S_OK;
    if (!*n && y->kind == 0) { i = wm_if + y->num; if (v->k == XK_OBJ && SUCCEEDED(QI(v->v.u, &i->iid, out))) return S_OK; return boxed(v, (void **)out); }          /* IReference<T>, IVector<T> */
    if (!strcmp(n, "Object")) return boxed(v, (void **)out);
    if (v->k == XK_OBJ) {
        i = y->kind == 0 && y->num != 0xFFFF ? wm_if + y->num : y->kind == 1 && y->num != 0xFFFF && wm_cl[y->num].nif ? wm_if + *(const WORD *)(wm_ls + wm_cl[y->num].ifs) : NULL;
        if (!i) return boxed(v, (void **)out);
        if (SUCCEEDED(QI(v->v.u, &i->iid, out))) return S_OK;
        if ((!strcmp(n, WUX "Media.Brush") || !strcmp(n, WUX "Media.SolidColorBrush")) && is_colour(v->v.u, &c)) { if ((o = brush(c)) == NULL) return E_OUTOFMEMORY; return wo_out(o, (void **)out); }
        if (!is_str(v->v.u, &s)) { if (wrt_tracing) { HS h = xa_name(v->v.u); char b[200]; hs_to_a(h, b, 160); hs_del(h); lstrcatA(b, " for "); wrt_ncpy(b + lstrlenA(b), n, 36); wrt_once("a value of another kind:", b); } return E_NOINTERFACE; }
        own = 1;
    } else if (v->k == XK_STR) s = v->v.s;
    if (!strcmp(n, WUX "Media.Brush") || !strcmp(n, WUX "Media.SolidColorBrush")) { if (v->k == XK_COLOR) c = v->v.c; else if (!s || !colour(s, &c)) { hr = E_INVALIDARG; goto end; } o = brush(c); }
    else if (!s) return E_INVALIDARG;
    else if (!strcmp(n, WUX "Media.FontFamily")) { if ((o = wo_new(n)) != NULL) wrt_put_s(o, "Source", s); }
    else if (!strcmp(n, WUX "Media.ImageSource")) { WO *u = uri_of(s); if (u && (o = wo_new(WUX "Media.Imaging.BitmapImage")) != NULL) wrt_put_own(o, "UriSource", u); else wo_rel(u); }
    else if (!strcmp(n, "Windows.Foundation.Uri")) o = uri_of(s);
    else if (!strcmp(n, WUX "Documents.Inline")) { if ((o = wo_new(WUX "Documents.Run")) != NULL) wrt_put_s(o, "Text", s); }
    else if (!strcmp(n, WUX "TargetPropertyPath")) { if ((o = wo_new(n)) != NULL) wrt_put_s(o, "*text", s); }
    else if (!strcmp(n, WUX "PropertyPath")) { if ((o = wo_new(n)) != NULL) wrt_put_s(o, "Path", s); }
    else if (!strcmp(n, WUC "IconElement")) { int e; if (!word(WUC "Symbol", s, &e)) { hr = E_INVALIDARG; goto end; } if ((o = wo_new(WUC "SymbolIcon")) != NULL) wrt_put_i(o, "Symbol", e); }
    else if (!strcmp(n, WUX "Media.Animation.KeySpline")) { float q[4]; if (numbers(s, q, 4) < 4) { hr = E_INVALIDARG; goto end; } if ((o = wo_new(n)) != NULL) { wrt_put(o, "ControlPoint1", 'v', q, 8); wrt_put(o, "ControlPoint2", 'v', q + 2, 8); } }
    else if (!strcmp(n, WUX "Media.Geometry")) { if ((o = wo_new(WUX "Media.PathGeometry")) != NULL) wrt_put_s(o, "*path", s); }
    else if (!strcmp(n, WUX "Media.DoubleCollection") || !strcmp(n, WUX "Media.PointCollection")) {
        const WCHAR *p = hs_raw(s, NULL); int ok, two = n[lstrlenA(n) - 15] == 'P'; double d; FPOINT q; if ((o = wo_new(n)) != NULL) for (;;) { d = wnum(&p, &ok); if (!ok) break; if (!two) { wv_add(o, &d); continue; } q.x = (float)d; q.y = (float)wnum(&p, &ok); if (!ok) break; wv_add(o, &q); }
    }
    else { wrt_once("no way from a text to a", n); hr = E_INVALIDARG; goto end; }
    hr = o ? wo_out(o, out) : E_INVALIDARG;
end:
    if (own) hs_del(s);
    return hr;
}
static int word1(const char *type, const WCHAR *p, UINT n, int *v)
{
    static const BYTE *b, *e, *q; static char last[80]; const BYTE *t; HRSRC r; int k, c;        /* (wrtenum.bin, tools/mkwinrt.py: type, number of names, names with their values) */
    if (!b) { if ((r = FindResourceA(wrt_inst, "XENUMS", RT_RCDATA)) == NULL) return 0; b = (const BYTE *)LockResource(LoadResource(wrt_inst, r)); e = b + SizeofResource(wrt_inst, r); if (memcmp(b, "WREN", 4)) { b = NULL; return 0; } }
    if (!q || strcmp(last, type)) for (q = NULL, t = b + 8; t < e; ) { c = strcmp((const char *)t, type); if (!c) q = t; if (c >= 0) break; t += lstrlenA((const char *)t) + 1; k = *(const WORD *)t; for (t += 2; k--; ) t += lstrlenA((const char *)t) + 5; }
    if (!q) return 0; wrt_ncpy(last, type, sizeof last); t = q + lstrlenA((const char *)q) + 1; k = *(const WORD *)t;
    for (t += 2; k--; t += lstrlenA((const char *)t) + 5) if (wsame(p, n, (const char *)t)) { memcpy(v, t + lstrlenA((const char *)t) + 1, 4); return 1; }
    return 0;
}
static int word(const char *type, HS s, int *v)              /* the value of an enumeration by its name; "A, B": both */
{
    UINT n, i, a; const WCHAR *p = hs_raw(s, &n); int x, any = 0; *v = 0;
    for (a = 0; a < n; a = i + 1) { while (a < n && p[a] == ' ') a++; for (i = a; i < n && p[i] != ','; i++) ; if (!word1(type, p + a, i - a, &x)) return 0; *v |= x; any = 1; }
    return any;
}
HRESULT xa_convert(const XV *v, const WT *t, DWORD *out)
{
    double d; int i; UINT n; const WCHAR *w; float f; LONGLONG l; char b[40];
    memset(out, 0, 32);
    if (v->k == XK_OBJ && t->code != 'o' && t->code != 's') { HS s; XV x; HRESULT hr; if (is_str(v->v.u, &s)) { x.k = XK_STR; x.v.s = s; hr = xa_convert(&x, t, out); hs_del(s); return hr; } }
    switch (t->code) {
    case 'v': return structure(v, t, out);
    case 'o': return object(v, t, out);
    case 's':
        if (v->k == XK_STR) { *(HS *)out = hs_dup(v->v.s); return S_OK; }
        if (v->k == XK_NULL) return S_OK;
        if (v->k == XK_OBJ && is_str(v->v.u, (HS *)out)) return S_OK;
        if (!number(v, &d)) return E_INVALIDARG;
        i = (int)d; if ((double)i == d) wsprintfA(b, "%d", i); else { l = (LONGLONG)(d * 1000); wsprintfA(b, "%d.%03d", (int)(l / 1000), (int)(l < 0 ? -l % 1000 : l % 1000)); }
        *(HS *)out = hs_a(b); return S_OK;
    case 'b': if (v->k == XK_STR) { w = hs_raw(v->v.s, &n); if (wsame(w, n, "true")) { *(BYTE *)out = 1; return S_OK; } if (wsame(w, n, "false")) return S_OK; } break;
    case 'e': if (v->k == XK_STR && word(tname(t), v->v.s, &i)) { out[0] = (DWORD)i; return S_OK; } break;
    }
    if (v->k == XK_OBJ && t->code == 'e' && unref(v->v.u, t, out)) return S_OK;
    if (!number(v, &d)) return E_INVALIDARG;
    switch (t->code) {
    case 'b': *(BYTE *)out = (BYTE)(int)d; break; case 'h': *(short *)out = (short)(int)d; break; case 'f': f = (float)d; memcpy(out, &f, 4); break;
    case 'd': memcpy(out, &d, 8); break; case 'l': l = (LONGLONG)d; memcpy(out, &l, 8); break; default: out[0] = d >= 2147483648.0 ? (DWORD)d : (DWORD)(int)d;
    }
    return S_OK;
}
void xa_leave(const WT *t, DWORD *v) { if (t->code == 's') hs_del(*(HS *)v); else if (t->code == 'o' && *(IUnknown **)v) RELEASE(*(IUnknown **)v); else if (t->code == 'v' && !strcmp(tail(tname(t)), "TypeName")) hs_del(*(HS *)v); }
HRESULT xa_box(const WT *t, const void *v, void **out)
{
    const MIF *i;
    switch (t->code) {
    case 'b': return wrt_box(PT_BOOL, v, out); case 'h': return wrt_box(PT_I2, v, out); case 'e': return wrt_box_t(t, wm_gen("Windows.Foundation.IReference`1", tname(t)), v, out); case 'i': return wrt_box(PT_I4, v, out); case 'f': return wrt_box(PT_F4, v, out); case 'd': return wrt_box(PT_F8, v, out);
    case 'l': return wrt_box(PT_I8, v, out); case 's': return wrt_box(PT_STRING, v, out); case 'g': return wrt_box(PT_GUID, v, out);
    case 'o': if ((*out = *(void *const *)v) != NULL) ADDREF(*out); return S_OK;
    }
    { static const struct { const char *n; int p; } k[] = { { "Point", PT_POINT }, { "Size", PT_SIZE }, { "Rect", PT_RECT }, { "DateTime", PT_DATE }, { "TimeSpan", PT_SPAN } }; int q; for (q = 0; q < 5; q++) if (!strncmp(tname(t), "Windows.Foundation.", 19) && !strcmp(tname(t) + 19, k[q].n)) return wrt_box(k[q].p, v, out); }
    i = wm_gen("Windows.Foundation.IReference`1", tname(t)); return wrt_box_t(t, i, v, out);
}

/* ---- the program's own classes: IXamlMetadataProvider -------------------------------------------------- */
static WO *g_app; static int g_appxaml;                      /* App.xaml has been loaded */
WO *xa_app(void) { return g_app; }
static HS bare(HS h);
static void ready(void *t)                                   /* a class of the program's registers its properties before the first is asked for (IXamlType.RunInitializer, once for each class and those below it) */
{
    static DWORD *seen; static int n, room; HS s = NULL; UINT i, k; const WCHAR *w; DWORD h = 5381; void *b = NULL; int j;
    if (FAILED(((HRESULT (WINAPI *)(void *, HS *))VT(t)[8])(t, &s))) return;
    w = hs_raw(s, &k); for (i = 0; i < k; i++) h = h * 33 + w[i]; j = k > 8 && w[0] == 'W' && w[1] == 'i' && w[7] == '.'; hs_del(s); if (j) return;        /* (Windows. ...) */
    for (j = 0; j < n; j++) if (seen[j] == h) return;
    if (n == room) { DWORD *q = (DWORD *)wrt_alloc((room + 64) * 4); if (!q) return; if (n) memcpy(q, seen, n * 4); if (seen) wrt_free(seen); seen = q; room += 64; } seen[n++] = h;
    if (SUCCEEDED(((HRESULT (WINAPI *)(void *, void **))VT(t)[6])(t, &b)) && b) { ready(b); RELEASE(b); }
    ((HRESULT (WINAPI *)(void *))VT(t)[23])(t);
}
static void *xtype(HS name)                                  /* an IXamlType; NULL */
{
    void *p, *t = NULL; HRESULT hr = 0;
    if (!g_app || !g_app->outer || FAILED(hr = QI(g_app->outer, wrt_iid(WUX "Markup.IXamlMetadataProvider"), &p)) || !p) { wrt_once("the program does not say what types it has:", g_app && g_app->outer ? "IXamlMetadataProvider" : "Application"); return NULL; }
    { UINT n, i; const WCHAR *w = hs_raw(name, &n); for (i = 0; i < n && w[i] != ',' && w[i] != '<'; i++) ; if (i < n && w[i] == ',' && SUCCEEDED(((HRESULT (WINAPI *)(void *, HS, int, void **))VT(p)[6])(p, name, 2, &t)) && t) hr = S_OK; else if (i < n && w[i] == ',') { HS s = hs_new(w, (int)i); hr = ((HRESULT (WINAPI *)(void *, HS, void **))VT(p)[7])(p, s, &t); hs_del(s); } else hr = ((HRESULT (WINAPI *)(void *, HS, void **))VT(p)[7])(p, name, &t); } RELEASE(p);          /* (.NET names a type with its assembly: "App.MainPage, App, Version=1.0.0.0, ...") */
    if (FAILED(hr) || !t) { char m[160]; hs_to_a(name, m, sizeof m); wrt_log("the program knows no type %s: %08lX", m, hr); return NULL; }
    ready(t); return t;
}
HS xa_name(void *obj)                                       /* the class of an object; .NET's objects answer with a class of Windows' and tell their own name another way; a reference */
{
    HS n = NULL; UINT k; const WCHAR *w; void *p = NULL; struct { HS name; int kind; } y; WO *o = wo_inner(obj);
    if (o && !o->outer && o->c) return hs_a(NM(o->c->name)); if (o && (n = wrt_get_s(o, "*cn")) != NULL) return hs_dup(n);
    n = NULL; if (FAILED(((HRESULT (WINAPI *)(void *, HS *))VT(obj)[4])(obj, &n))) n = NULL; w = hs_raw(n, &k);
    if (k && !(k > 8 && w[0] == 'W' && w[1] == 'i' && w[7] == '.')) return n;
    y.name = NULL; if (SUCCEEDED(QI(obj, wrt_iid(WUX "Data.ICustomPropertyProvider"), &p)) && p) { if (SUCCEEDED(((HRESULT (WINAPI *)(void *, void *))VT(p)[9])(p, &y)) && y.name) { hs_del(n); n = bare(y.name); hs_del(y.name); } RELEASE(p); }
    if (o) wrt_put_s(o, "*cn", n); return n;
}
static void *xtype_of(void *obj) { HS n = xa_name(obj); void *t = xtype(n); hs_del(n); return t; }
static void *xmember(void *t, const char *prop) { HS n = hs_a(prop); void *m = NULL; if (FAILED(((HRESULT (WINAPI *)(void *, HS, void **))VT(t)[20])(t, n, &m))) m = NULL; hs_del(n); return m; }
void *xa_make(const char *type)
{
    const MCL *c = wm_class(type); WO *o; void *p = NULL, *t; HS n; HRESULT hr = E_FAIL;
    if (c) { if ((o = wo_make(c, NULL)) == NULL || FAILED(wo_out(o, &p))) return NULL; if (wrt_tracing) wrt_log("new %s", type); return p; }
    n = hs_a(type); t = xtype(n); hs_del(n);
    if (t) { BYTE can = 1; ((HRESULT (WINAPI *)(void *, BYTE *))VT(t)[11])(t, &can); hr = can ? ((HRESULT (WINAPI *)(void *, void **))VT(t)[18])(t, &p) : E_NOTIMPL; RELEASE(t); }        /* (IsConstructible: an enumeration has no ActivateInstance at all) */
    if (FAILED(hr) || !p) { wrt_log("a %s cannot be made: %08lX", type, t ? hr : REGDB_E_CLASSNOTREG); return NULL; }
    return p;
}
void *xa_from(const char *type, HS s)                        /* a value of a type of the program's own from its text (enumerations); NULL */
{ HS n = hs_a(type); void *t = xtype(n), *p = NULL; BYTE can = 1; hs_del(n); if (!t) return NULL; ((HRESULT (WINAPI *)(void *, BYTE *))VT(t)[11])(t, &can); if (!can && FAILED(((HRESULT (WINAPI *)(void *, HS, void **))VT(t)[19])(t, s, &p))) p = NULL; RELEASE(t); return p; }
/* a value for a member of the program's own class: what its type wants */
static HRESULT member_value(void *m, const XV *v, void **out)
{
    void *t = NULL; HS n = NULL; char b[200]; WT w; DWORD q[9]; HRESULT hr; const MIF *i; int k; static const struct { const char *n; char c; BYTE z; } S[] = { { "Double", 'd', 8 }, { "Single", 'f', 4 }, { "Int32", 'i', 4 }, { "UInt32", 'i', 4 }, { "Boolean", 'b', 1 }, { "String", 's', 4 }, { "Int64", 'l', 8 } };
    if (v->k == XK_NULL || (v->k == XK_OBJ && wrt_box_kind(v->v.u) < 0)) return boxed(v, out);
    if (FAILED(((HRESULT (WINAPI *)(void *, void **))VT(m)[11])(m, &t)) || !t) return boxed(v, out);
    ((HRESULT (WINAPI *)(void *, HS *))VT(t)[8])(t, &n); hs_to_a(n, b, sizeof b); hs_del(n); memset(&w, 0, sizeof w);
    for (k = 0; k < 7; k++) if (!strcmp(b, S[k].n)) { w.code = S[k].c; w.size = S[k].z; break; }
    if (!w.code) for (k = 0; k < wm_nty; k++) if (!strcmp(NM(wm_ty[k].name), b)) { w.type = (WORD)k; w.code = wm_ty[k].kind == 2 ? 'e' : wm_ty[k].kind == 3 ? 'v' : 'o'; w.size = 4; if (w.code == 'v' && (i = wm_gen("Windows.Foundation.IReference`1", b)) != NULL) w.size = wm_argtype(i, 0).size; break; }
    if (w.code) { hr = xa_convert(v, &w, q); if (SUCCEEDED(hr)) { hr = xa_box(&w, q, out); xa_leave(&w, q); } }
    else { hr = E_FAIL; if (v->k == XK_STR) hr = ((HRESULT (WINAPI *)(void *, HS, void **))VT(t)[19])(t, v->v.s, out); if (FAILED(hr)) hr = boxed(v, out); }          /* an enumeration of its own: it knows the names */
    RELEASE(t);
    return hr;
}

/* ---- properties ---------------------------------------------------------------------------------------------- */
#define LOW(t) ((DWORD)(((t).size < 4 ? 4 : (t).size) + 3) & ~3UL)
HRESULT xa_set(void *obj, const char *owner, const char *prop, const XV *v)
{
    WO *o = wo_inner(obj); MTH m; WT t; DWORD b[9]; HRESULT hr; const MCL *c; void *x, *y, *q;
    if (!obj) return E_POINTER;
    if (o && owner && wo_is(o, owner) && method(o->c, 0, "put_", prop, &m)) owner = NULL;       /* (Grid.Row of a Grid is still the attached one) */
    if (o && o->c && !owner && method(o->c, 0, "put_", prop, &m)) {
        wm_args(m.m, m.i, 0, &t); if (FAILED(hr = xa_convert(v, &t, b))) return hr;
        hr = wo_call(wo_face(o, m.i), m.slot, b, LOW(t)); xa_leave(&t, b);
        return hr;
    }
    if (o && owner && (c = wm_class(owner)) != NULL && method(c, 1, "Set", prop, &m)) {
        const char *k = xa_key(owner, prop);
        wm_args(m.m, m.i, 1, &t); if (FAILED(hr = xa_convert(v, &t, b))) return hr;
        { int same = o->chg && wrt_same(o, k, t.code, b, t.size); wrt_put(o, k, t.code, b, t.size); xa_leave(&t, b); if (o->chg && !same) o->chg(o, k); }
        return S_OK;
    }
    if (owner) { HS n = hs_a(owner); x = xtype(n); hs_del(n); } else x = xtype_of(obj);
    if (!x) return (HRESULT)0x802B000AL;                     /* XAML's parse error */
    y = xmember(x, prop); RELEASE(x); if (!y) return (HRESULT)0x802B000AL;
    if (SUCCEEDED(hr = member_value(y, v, &q))) { hr = ((HRESULT (WINAPI *)(void *, void *, void *))VT(y)[13])(y, obj, q); if (q) RELEASE(q); }
    RELEASE(y);
    return hr;
}
HRESULT xa_get(void *obj, const char *owner, const char *prop, void **out)
{
    WO *o = wo_inner(obj); MTH m; WT t; DWORD b[9], *p = b; HRESULT hr; const MCL *c; void *x, *y; WP *w;
    *out = NULL; if (!obj) return E_POINTER;
    if (o && owner && wo_is(o, owner) && method(o->c, 0, "get_", prop, &m)) owner = NULL;
    memset(b, 0, sizeof b);
    if (o && o->c && !owner && method(o->c, 0, "get_", prop, &m)) {
        wm_args(m.m, m.i, 0, &t); hr = wo_call(wo_face(o, m.i), m.slot, (DWORD *)&p, 4);
        if (SUCCEEDED(hr)) { hr = xa_box(&t, b, out); xa_leave(&t, b); }
        return hr;
    }
    if (o && owner && (c = wm_class(owner)) != NULL && method(c, 1, "Get", prop, &m)) {
        const char *k = xa_key(owner, prop); wm_args(m.m, m.i, 1, &t);
        if ((w = wrt_prop(o, k)) != NULL) return xa_box(&t, w->size > 16 ? w->v.p : (void *)&w->v, out);
        if (t.code == 'o' || t.code == 's') { wrt_default(o, k, &t, b); hr = xa_box(&t, b, out); return hr; }
        wrt_default(o, prop, &t, b); return xa_box(&t, b, out);
    }
    if (owner) { HS n = hs_a(owner); x = xtype(n); hs_del(n); } else x = xtype_of(obj);
    if (!x) return (HRESULT)0x802B000AL;
    y = xmember(x, prop); RELEASE(x); if (!y) return (HRESULT)0x802B000AL;
    hr = ((HRESULT (WINAPI *)(void *, void *, void **))VT(y)[12])(y, obj, out); RELEASE(y);
    return hr;
}

/* DependencyProperty */
typedef struct DPD { struct DPD *next; WO *o; const char *owner, *name, *key; int own, attached; HS type; IUnknown *def, *cb; } DPD;      /* own: the program has registered it */
static DPD *g_dps;
static DPD *dp_new(const char *owner, const char *name, int own)
{
    DPD *d = (DPD *)wrt_alloc(sizeof *d); char b[40]; static LONG n;
    if (!d || (d->o = wo_new(WUX "DependencyProperty")) == NULL) return NULL;
    d->owner = keep(owner); d->name = keep(name); d->own = own;
    if (own) { wsprintfA(b, "*own%ld.", rexl_add(&n, 1)); { char q[160]; wsprintfA(q, "%s%.100s", b, name); d->key = keep(q); } } else d->key = d->name;
    d->o->d = d; wrt_lock(); d->next = g_dps; g_dps = d; wrt_unlock();
    return d;
}
static DPD *dp_of(void *p) { WO *o = wo_of(p); return o && o->c && !strcmp(NM(o->c->name), WUX "DependencyProperty") ? (DPD *)o->d : NULL; }
WO *xa_prop(const char *owner, const char *name)
{
    DPD *d; const MCL *c; MTH m; char b[120];
    for (c = wm_class(owner); c; c = c->base == 0xFFFF ? NULL : wm_cl + c->base) { wsprintfA(b, "%.100sProperty", name); if (method(c, 1, "get_", b, &m)) { const MCL *q; for (q = c; q; q = q->base == 0xFFFF ? NULL : wm_cl + q->base) { const WORD *l = (const WORD *)(wm_ls + q->facs); int k; for (k = 0; k < q->nfac; k++) if (wm_if + l[2 * k] == m.i) owner = NM(q->name); } break; } }       /* the class that has it first */
    wrt_lock(); for (d = g_dps; d; d = d->next) if (!d->own && !strcmp(d->name, name) && !strcmp(d->owner, owner)) break; wrt_unlock();
    if (!d && (d = dp_new(owner, name, 0)) != NULL) { c = wm_class(owner); d->attached = c && !method(c, 0, "get_", name, &m) && method(c, 1, "Get", name, &m); }
    return d ? d->o : NULL;
}
static void told(WO *o, const char *key, WO *dp)             /* RegisterPropertyChangedCallback */
{
    char b[160]; if (!o->e) return;
    wsprintfA(b, "*cb.%.140s", key); if (wrt_has(o, b)) wrt_fire(o, b, o->outer ? (void *)o->outer : wo_def(o), dp ? wo_def(dp) : NULL);
}
static const char *att(WO *o, DPD *d)                        /* the owner when it is an attached property of this object (ScrollViewer.HorizontalScrollMode of a ListView), or NULL */
{ MTH m; const MCL *c; if (d->own) return NULL; if (d->attached) return d->owner; return !wo_is(o, d->owner) && (c = wm_class(d->owner)) != NULL && method(c, 1, "Set", d->name, &m) ? d->owner : NULL; }
static HRESULT own_default(DPD *d, void **out) { void *p = NULL; *out = NULL; if (d->def) { *out = d->def; ADDREF(d->def); } (void)p; return S_OK; }
static HRESULT dp_get(WO *o, DPD *d, void **out)
{
    void *p; if (!d->own) return xa_get(o->outer ? (void *)o->outer : wo_def(o), att(o, d), d->name, out);
    if (wrt_prop(o, d->key)) { if ((p = wrt_get_o(o, d->key)) != NULL) ADDREF(p); *out = p; return S_OK; }
    return own_default(d, out);
}
static HRESULT dp_put(WO *o, DPD *d, IUnknown *v)
{
    XV x; IUnknown *old = NULL; WO *a; int same;
    if (!d->own) { x.k = v ? XK_OBJ : XK_NULL; x.v.u = v; return xa_set(o->outer ? (void *)o->outer : wo_def(o), att(o, d), d->name, &x); }
    dp_get(o, d, (void **)&old); same = old == v; if (!same && old && v) { HS s, q; double e, f; if (is_str(old, &s)) { if (is_str(v, &q)) { same = hs_same(s, q); hs_del(q); } hs_del(s); } else if (wrt_unbox(old, PT_F8, &e) > 0 && wrt_unbox(v, PT_F8, &f) > 0) same = e == f; }
    wrt_put_o(o, d->key, v);
    if (!same) {
        void *self = o->outer ? (void *)o->outer : wo_def(o);
        if (d->cb && (a = wo_new(WUX "DependencyPropertyChangedEventArgs")) != NULL) { wrt_put_o(a, "OldValue", old); wrt_put_o(a, "NewValue", v); wrt_put_o(a, "Property", wo_def(d->o)); ((HRESULT (WINAPI *)(void *, void *, void *))VT(d->cb)[3])(d->cb, self, wo_def(a)); wo_rel(a); }
        told(o, d->key, d->o); if (o->chg) o->chg(o, d->key);
    }
    if (old) RELEASE(old);
    return S_OK;
}
static HRESULT WINAPI do_get(WF *t, void *p, void **out) { DPD *d = dp_of(p); if (!out) return E_POINTER; *out = NULL; return d ? dp_get(t->o, d, out) : E_INVALIDARG; }
static HRESULT WINAPI do_set(WF *t, void *p, IUnknown *v) { DPD *d = dp_of(p); return d ? dp_put(t->o, d, v) : E_INVALIDARG; }
static void unput(WO *o, const char *key)
{
    WP **pp, *p; wrt_lock(); for (pp = &o->p; (p = *pp) != NULL; pp = &p->next) if (!strcmp(p->key, key)) { *pp = p->next; break; } wrt_unlock();
    if (p) { if (p->code == 's') hs_del(p->v.s); else if (p->code == 'o' && p->v.u) RELEASE(p->v.u); else if (p->size > 16) wrt_free(p->v.p); wrt_free(p); if (o->chg) o->chg(o, key); }
}
static const char *dkey(WO *o, DPD *d) { return att(o, d) ? xa_key(d->owner, d->name) : d->key; }
/* ---- for visual states and bindings (wrtxtpl.c) ---- */
static DPD *own_dp(WO *o, const char *name, DPD *after)      /* properties the program has registered under that name */
{ DPD *d; (void)o; wrt_lock(); for (d = after ? after->next : g_dps; d; d = d->next) if (d->own && !strcmp(d->name, name)) break; wrt_unlock(); return d; }
static DPD *own_for(void *obj, const char *owner, const char *name)            /* the one of the object's class */
{
    WO *o = wo_inner(obj); DPD *d, *any = NULL; HS h = NULL; char c[260]; if (!o || !o->outer) return NULL;
    if (owner) lstrcpyA(c, owner); else { h = xa_name(obj); hs_to_a(h, c, sizeof c); hs_del(h); }
    for (d = own_dp(o, name, NULL); d; d = own_dp(o, name, d)) { if (!strcmp(d->owner, c)) return d; any = d; }
    return any;
}
static const char *key_of(void *obj, const char *owner, const char *prop, DPD **own)
{
    WO *o = wo_inner(obj); MTH m; const MCL *c; *own = NULL; if (!o) return NULL;
    if (o->c && (!owner || wo_is(o, owner)) && method(o->c, 0, "get_", prop, &m)) return keep(prop);
    if (owner && (c = wm_class(owner)) != NULL && method(c, 1, "Get", prop, &m)) return xa_key(owner, prop);
    if ((*own = own_for(obj, owner, prop)) != NULL) return (*own)->key;
    return NULL;
}
const char *xa_dpname(WO *d) { DPD *p = dp_of(wo_def(d)); return p ? p->name : NULL; }
void *xe_me(XE *e) { return e->o->outer ? (void *)e->o->outer : wo_def(e->o); }
static void wp_free(WP *p) { if (p->code == 's') hs_del(p->v.s); else if (p->code == 'o' && p->v.u) RELEASE(p->v.u); else if (p->size > 16) wrt_free(p->v.p); }
XSV *xa_save(void *obj, const char *owner, const char *prop)
{
    WO *o = wo_inner(obj); DPD *d; const char *k = key_of(obj, owner, prop, &d); XSV *s; WP *p; if (!o || !k || (s = (XSV *)wrt_alloc(sizeof *s)) == NULL) return NULL;
    memset(s, 0, sizeof *s); s->o = o; wo_ref(o); s->key = k; s->own = d != NULL; s->dp = d ? d->o : NULL;
    if (d) { if ((s->had = wrt_prop(o, k) != NULL) != 0) dp_get(o, d, &s->old); return s; }
    if ((p = wrt_prop(o, k)) != NULL) { s->had = 1; s->was = *p; if (p->code == 's') s->was.v.s = hs_dup(p->v.s); else if (p->code == 'o') { if (p->v.u) ADDREF(p->v.u); } else if (p->size > 16 && (s->was.v.p = wrt_alloc(p->size)) != NULL) memcpy(s->was.v.p, p->v.p, p->size); }
    return s;
}
static XSV *g_held;                                          /* all that visual states hold now, the latest first */
void xa_hold(XSV *s) { if (s) { s->all = g_held; g_held = s; } }
int xa_under(void *obj, const char *owner, const char *prop, XV *x, HRESULT *hr)
{
    WO *o = wo_inner(obj); DPD *d; const char *k; XSV *h, *f = NULL, *now, *n; if (!o || !g_held) return 0;
    k = key_of(obj, owner, prop, &d); if (!k) return 0; for (h = g_held; h; h = h->all) if (h->o == o && h->key == k) f = h; if (!f) return 0;
    now = xa_save(obj, owner, prop); *hr = xa_set(obj, owner, prop, x); n = xa_save(obj, owner, prop);
    if (n) { if (f->own) { if (f->old) RELEASE(f->old); } else if (f->had) wp_free(&f->was); f->had = n->had; f->was = n->was; f->old = n->old; wo_rel(n->o); wrt_free(n); }
    if (now) xa_back(now); return 1;
}
void xa_back(XSV *s)
{
    XSV **q; WP *p; for (q = &g_held; *q; q = &(*q)->all) if (*q == s) { *q = s->all; break; }
    if (s->own) { if (s->had) dp_put(s->o, dp_of(wo_def(s->dp)), (IUnknown *)s->old); else unput(s->o, s->key); if (s->old) RELEASE(s->old); }
    else if (!s->had) unput(s->o, s->key);
    else { wrt_put(s->o, s->key, s->was.code, s->was.size > 16 ? s->was.v.p : (void *)&s->was.v, s->was.size); if ((p = wrt_prop(s->o, s->key)) != NULL) p->src = s->was.src; wp_free(&s->was); if (s->o->chg) s->o->chg(s->o, s->key); }
    wo_rel(s->o); wrt_free(s);
}
int xa_watch(WO *o, const char *prop, IUnknown *h, const char **key, LONGLONG *tok)
{
    void *me = o->outer ? (void *)o->outer : wo_def(o); DPD *d; const char *k = key_of(me, NULL, prop, &d); char b[160]; if (!k) return 0;
    wsprintfA(b, "*cb.%.140s", k); *key = keep(b); *tok = wrt_listen(o, *key, h); return 1;
}
void xa_type(void *obj, const char *owner, const char *prop, char *b)
{
    WO *o = wo_inner(obj); MTH m; WT t; const MCL *c; DPD *d; int at = -1; b[0] = 0; if (!o) return;
    if (o->c && (!owner || wo_is(o, owner)) && method(o->c, 0, "put_", prop, &m)) at = 0; else if (owner && (c = wm_class(owner)) != NULL && method(c, 1, "Set", prop, &m)) at = 1;
    if (at >= 0) { static const struct { char c; const char *n; } S[] = { { 's', "String" }, { 'b', "Boolean" }, { 'd', "Double" }, { 'f', "Single" }, { 'i', "Int32" }, { 'l', "Int64" } }; int i; wm_args(m.m, m.i, at, &t); for (i = 0; i < 6; i++) if (t.code == S[i].c) { lstrcpyA(b, S[i].n); return; } wrt_ncpy(b, tname(&t), 200); if (!b[0] && wm_ty[t.type].num < wm_nif) wm_rtname(wm_if + wm_ty[t.type].num, b, 200); return; }
    if ((d = own_for(obj, owner, prop)) != NULL && d->type) hs_to_a(d->type, b, 200);
}
HRESULT xa_member(void *obj, const char *prop, int put, void **v)               /* v: a reference (get), none is taken (put) */
{
    WO *o = wo_inner(obj); MTH m; void *t, *y, *p = NULL, *cp = NULL; HRESULT hr = E_FAIL; HS n; XV x; if (!put) *v = NULL;
    if (o && o->c && method(o->c, 0, put ? "put_" : "get_", prop, &m)) { if (!put) return xa_get(obj, NULL, prop, v); x.k = *v ? XK_OBJ : XK_NULL; x.v.u = (IUnknown *)*v; return xa_set(obj, NULL, prop, &x); }
    if ((t = xtype_of(obj)) != NULL) { if ((y = xmember(t, prop)) != NULL) { if (put) { void *q = NULL; x.k = *v ? XK_OBJ : XK_NULL; x.v.u = (IUnknown *)*v; if (SUCCEEDED(hr = member_value(y, &x, &q))) { hr = ((HRESULT (WINAPI *)(void *, void *, void *))VT(y)[13])(y, obj, q); if (q) RELEASE(q); } } else hr = ((HRESULT (WINAPI *)(void *, void *, void **))VT(y)[12])(y, obj, v); RELEASE(y); RELEASE(t); return hr; } RELEASE(t); }
    n = hs_a(prop);
    if (SUCCEEDED(QI(obj, wrt_iid(WUX "Data.ICustomPropertyProvider"), &p)) && p) { if (SUCCEEDED(((HRESULT (WINAPI *)(void *, HS, void **))VT(p)[6])(p, n, &cp)) && cp) { hr = put ? ((HRESULT (WINAPI *)(void *, void *, void *))VT(cp)[9])(cp, obj, *v) : ((HRESULT (WINAPI *)(void *, void *, void **))VT(cp)[8])(cp, obj, v); RELEASE(cp); } RELEASE(p); }
    else { const MIF *i = wm_gen2("Windows.Foundation.Collections.IMap`2", "String", "Object"); if (!put && i && SUCCEEDED(QI(obj, &i->iid, &p)) && p) { hr = ((HRESULT (WINAPI *)(void *, HS, void **))VT(p)[6])(p, n, v); RELEASE(p); } }
    hs_del(n); return hr;
}
static HRESULT WINAPI do_clear(WF *t, void *p) { DPD *d = dp_of(p); if (!d) return E_INVALIDARG; unput(t->o, dkey(t->o, d)); return S_OK; }
static WO *g_unset;
static HRESULT WINAPI ds_unset(WF *t, void **out) { (void)t; if (!out) return E_POINTER; if (!g_unset) g_unset = wo_make(NULL, wm_iface("Windows.Foundation.IStringable")); return wo_give(g_unset, out); }          /* one object that stands for "no value" */
static HRESULT WINAPI do_local(WF *t, void *p, void **out) { DPD *d = dp_of(p); if (!out) return E_POINTER; *out = NULL; if (!d) return E_INVALIDARG; return wrt_prop(t->o, dkey(t->o, d)) ? dp_get(t->o, d, out) : ds_unset(t, out); }
static HRESULT WINAPI do_disp(WF *t, void **out) { CVIEW *v = wc_main(); XE *e = xe_of(t->o); XW *w = e ? xe_win(e) : NULL; if (!out) return E_POINTER; if (w) v = w->v; return wo_give(v ? v->disp : NULL, out); }
static HRESULT WINAPI do_reg(WF *t, void *p, IUnknown *h, LONGLONG *k) { DPD *d = dp_of(p); char b[160]; if (!k) return E_POINTER; *k = 0; if (!d || !h) return E_INVALIDARG; wsprintfA(b, "*cb.%.140s", dkey(t->o, d)); *k = wrt_listen(t->o, keep(b), h); return S_OK; }
static HRESULT WINAPI do_unreg(WF *t, void *p, LONGLONG k) { DPD *d = dp_of(p); char b[160]; if (!d) return E_INVALIDARG; wsprintfA(b, "*cb.%.140s", dkey(t->o, d)); wrt_unlisten(t->o, b, k); return S_OK; }
static const WM M_DO[] = { { "GetValue", (void *)do_get }, { "SetValue", (void *)do_set }, { "ClearValue", (void *)do_clear }, { "ReadLocalValue", (void *)do_local }, { "GetAnimationBaseValue", (void *)do_get }, { "get_Dispatcher", (void *)do_disp }, { NULL, NULL } };
static const WM M_DO2[] = { { "RegisterPropertyChangedCallback", (void *)do_reg }, { "UnregisterPropertyChangedCallback", (void *)do_unreg }, { NULL, NULL } };
typedef struct { HS name; int kind; } TYN;                   /* Windows.UI.Xaml.Interop.TypeName */
static HS bare(HS h)                                         /* .NET's names without the assembly behind the comma; a reference */
{ UINT n, i; const WCHAR *w = hs_raw(h, &n); for (i = 0; i < n && w[i] != ',' && w[i] != '`' && w[i] != '<'; i++) ; return i < n && w[i] == ',' ? hs_new(w, (int)i) : hs_dup(h); }
static HRESULT dreg(HS name, TYN type, TYN owner, void *meta, int att, void **out)
{
    char n[120], w[260]; DPD *d; WO *m = wo_of(meta); IUnknown *q;
    if (!out) return E_POINTER;
    *out = NULL; hs_to_a(name, n, sizeof n); { HS s = bare(owner.name); hs_to_a(s, w, sizeof w); hs_del(s); } if (!n[0]) return E_INVALIDARG;
    if ((d = dp_new(w, n, 1)) == NULL) return E_OUTOFMEMORY;
    d->attached = att; d->type = bare(type.name);
    if (m) { if ((q = (IUnknown *)wrt_get_o(m, "DefaultValue")) != NULL) { ADDREF(q); d->def = q; } if ((q = (IUnknown *)wrt_get_o(m, "*cb")) != NULL) { ADDREF(q); d->cb = q; } wrt_put_o(d->o, "*meta", meta); }
    if (!d->def) { static const struct { const char *n; int p; } z[] = { { "Double", PT_F8 }, { "Int32", PT_I4 }, { "Boolean", PT_BOOL }, { "Single", PT_F4 } }; int i; double zero = 0; for (i = 0; i < 4; i++) if (hs_isa(type.name, z[i].n)) wrt_box(z[i].p, &zero, &d->def); }          /* a number is never nothing */
    return wo_give(d->o, out);
}
static HRESULT WINAPI ds_reg(WF *t, HS n, TYN y, TYN o, void *m, void **out) { (void)t; return dreg(n, y, o, m, 0, out); }
static HRESULT WINAPI ds_rega(WF *t, HS n, TYN y, TYN o, void *m, void **out) { (void)t; return dreg(n, y, o, m, 1, out); }
static const WM M_DPS[] = { { "get_UnsetValue", (void *)ds_unset }, { "Register", (void *)ds_reg }, { "RegisterAttached", (void *)ds_rega }, { NULL, NULL } };
static HRESULT WINAPI dp_meta(WF *t, TYN y, void **out) { void *p = wrt_get_o(t->o, "*meta"); (void)y; if (!out) return E_POINTER; if ((*out = p) != NULL) { ADDREF(p); return S_OK; } return wo_out(wo_new(WUX "PropertyMetadata"), out); }
static const WM M_DP[] = { { "GetMetadata", (void *)dp_meta }, { NULL, NULL } };
static HRESULT meta(void *def, void *cb, void **out) { WO *o = wo_new(WUX "PropertyMetadata"); if (!out) return E_POINTER; *out = NULL; if (!o) return E_OUTOFMEMORY; wrt_put_o(o, "DefaultValue", def); if (cb) wrt_put_o(o, "*cb", cb); return wo_out(o, out); }
static HRESULT WINAPI pm_make(WF *t, void *d, void **out) { (void)t; return meta(d, NULL, out); }
static HRESULT WINAPI pm_make2(WF *t, void *d, void *cb, void **out) { (void)t; return meta(d, cb, out); }
static HRESULT made(void *mk, void *cb, void **out) { void *d = NULL; HRESULT hr; if (!mk) return E_INVALIDARG; ((HRESULT (WINAPI *)(void *, void **))VT(mk)[3])(mk, &d); hr = meta(d, cb, out); if (d) RELEASE(d); return hr; }
static HRESULT WINAPI pm_make3(WF *t, void *mk, void **out) { (void)t; return made(mk, NULL, out); }
static HRESULT WINAPI pm_make4(WF *t, void *mk, void *cb, void **out) { (void)t; return made(mk, cb, out); }
static HRESULT WINAPI pm_new(WF *t, void *def, void *outer, void **inner, void **val) { WO *o; HRESULT hr = wrt_compose(t, outer, inner, val, &o); if (SUCCEEDED(hr)) wrt_put_o(o, "DefaultValue", def); return hr; }
static HRESULT WINAPI pm_new2(WF *t, void *def, void *cb, void *outer, void **inner, void **val) { WO *o; HRESULT hr = wrt_compose(t, outer, inner, val, &o); if (SUCCEEDED(hr)) { wrt_put_o(o, "DefaultValue", def); wrt_put_o(o, "*cb", cb); } return hr; }
static const WM M_PM[] = { { "Create#6", (void *)pm_make }, { "Create#7", (void *)pm_make2 }, { "Create#8", (void *)pm_make3 }, { "Create#9", (void *)pm_make4 }, { NULL, NULL } };
static const WM M_PMF[] = { { "CreateInstanceWithDefaultValue", (void *)pm_new }, { "CreateInstanceWithDefaultValueAndCallback", (void *)pm_new2 }, { NULL, NULL } };

/* the statics of all classes: XProperty, GetX(element), SetX(element, value), XEvent */
#define SELF (((WF *)a[0])->o)
#define PASS ((HRESULT)0xE0520001L)                          /* wrtobj.c goes on as if there were no method */
static HRESULT WINAPI ds_make(const WTH *h, DWORD *a)       /* CreateInstanceWithXAndY(x, y [, outer, inner], out): an object with these properties */
{
    static const struct { const char *i, *p; } N[] = { { "ISurfaceImageSourceFactory", "PixelWidthAndPixelHeightAnd*solid" }, { "IVirtualSurfaceImageSourceFactory", "PixelWidthAndPixelHeightAnd*solid" }, { "IWriteableBitmapFactory", "PixelWidthAndPixelHeight" }, { "IPropertyChangedEventArgsFactory", "PropertyName" }, { "IPropertyPathFactory", "Path" }, { "IStyleFactory", "TargetType" }, { "ISetterFactory", "PropertyAndValue" }, { "IPageStackEntryFactory", "SourcePageTypeAndParameterAndNavigationTransitionInfo" }, { "IInputScopeNameFactory", "NameValue" }, { "INotifyCollectionChangedEventArgsFactory", "ActionAndNewItemsAndOldItemsAndNewStartingIndexAndOldStartingIndex" }, { "IFontFamilyFactory", "Source" }, { "IDataTemplateKeyFactory", "DataType" }, { "ISelectionChangedEventArgsFactory", "RemovedItemsAndAddedItems" } };
    const char *n = NM(h->m->name), *in = tail(NM(h->i->name)), *p; int k, c, np = 0, at = 1, pos[12], comp; WT t[12]; WO *o; HRESULT hr; char b[80];
    if (strncmp(n, "CreateInstance", 14) || strcmp(in + lstrlenA(in) - 7, "Factory")) return PASS;
    for (k = 0; k < 11 && (c = wm_args(h->m, h->inst, k, &t[k])) != 0; k++) { pos[k] = at; at += c & 0x80 ? 1 : (t[k].size + 3) / 4; t[k].code = (BYTE)c; } np = k; if (!np || !(t[np - 1].code & 0x80)) return PASS;
    comp = np >= 3 && (t[np - 2].code & 0x80) && t[np - 3].code == 'o'; if (!a[pos[np - 1]]) return E_POINTER;
    p = !strncmp(n + 14, "With", 4) ? n + 18 : ""; for (k = 0; k < (int)(sizeof N / sizeof N[0]); k++) if (!strcmp(in, N[k].i)) p = N[k].p;
    if (comp) { if (FAILED(hr = wrt_compose((WF *)a[0], (void *)a[pos[np - 3]], (void *)a[pos[np - 2]], (void *)a[pos[np - 1]], &o))) return hr; } else { *(void **)a[pos[np - 1]] = NULL; if ((o = wo_new(NM(SELF->c->name))) == NULL) return E_OUTOFMEMORY; }
    for (k = 0; k < np - (comp ? 3 : 1); k++) {
        const char *e = strstr(p, "And"); int L = e ? (int)(e - p) : lstrlenA(p); if (!L) { wsprintfA(b, "Parameter%d", k); } else { wrt_ncpy(b, p, L + 1 < 80 ? L + 1 : 80); p = e ? e + 3 : p + L; }
        if (t[k].code == 'v' && t[k].size == 8 && !strcmp(tname(&t[k]), WUX "Interop.TypeName")) { DWORD q[2]; q[0] = (DWORD)hs_dup((HS)a[pos[k]]); q[1] = a[pos[k] + 1]; wrt_put(o, keep(b), 'v', q, 8); } else wrt_put(o, keep(b), t[k].code, a + pos[k], t[k].size);
    }
    return comp ? S_OK : wo_out(o, (void *)a[pos[np - 1]]);
}
static HRESULT WINAPI any(const WTH *h, DWORD *a)
{
    const char *n = NM(h->m->name), *cl; int L = lstrlenA(n); char b[120]; WT t; DWORD v[9]; WO *o; void *p; HRESULT hr;
    if (!SELF->fac || !SELF->c) return PASS;
    cl = NM(SELF->c->name); if (n[0] == 'C' && (hr = ds_make(h, a)) != PASS) return hr;
    if (!strncmp(n, "get_", 4) && L > 12 && !strcmp(n + L - 8, "Property")) { if (!a[1]) return E_POINTER; wrt_ncpy(b, n + 4, L - 11); return wo_give(xa_prop(cl, b), (void *)a[1]); }
    if (!strncmp(n, "get_", 4) && L > 9 && !strcmp(n + L - 5, "Event")) {
        const char *k; if (!a[1]) return E_POINTER; wrt_ncpy(b, n + 4, L - 8); k = keep(b);
        if ((p = wrt_get_o(SELF, k)) == NULL) { if ((o = wo_new(WUX "RoutedEvent")) == NULL) return E_OUTOFMEMORY; o->d = (void *)k; wrt_put_own(SELF, k, o); p = wrt_get_o(SELF, k); }
        ADDREF(p); *(void **)a[1] = p; return S_OK;
    }
    if (!strncmp(n, "Get", 3) && h->nb == 12 && wm_args(h->m, h->inst, 0, &t) == 'o' && (o = wo_inner((void *)a[1])) != NULL) {
        const char *k = xa_key(cl, n + 3); WP *w = wrt_prop(o, k);
        if (!(wm_args(h->m, h->inst, 1, &t) & 0x80)) return PASS;
        if (!a[2]) return E_POINTER;
        memset(v, 0, sizeof v); if (!w) { if (!wrt_default(o, t.code == 'o' ? k : n + 3, &t, (void *)a[2])) memset((void *)a[2], 0, t.size); return S_OK; }
        if (t.code == 's') *(HS *)a[2] = hs_dup(w->v.s); else memcpy((void *)a[2], w->size > 16 ? w->v.p : (void *)&w->v, t.size);
        if (t.code == 'o' && *(void **)a[2]) ADDREF(*(void **)a[2]);
        return S_OK;
    }
    if (!strncmp(n, "Set", 3) && h->nb >= 12 && wm_args(h->m, h->inst, 0, &t) == 'o' && (o = wo_inner((void *)a[1])) != NULL && !(wm_args(h->m, h->inst, 1, &t) & 0x80) && !wm_args(h->m, h->inst, 2, &t)) {
        const char *k = xa_key(cl, n + 3); wm_args(h->m, h->inst, 1, &t); { int same = o->chg && wrt_same(o, k, t.code, a + 2, t.size); wrt_put(o, k, t.code, a + 2, t.size); if (o->chg && !same) o->chg(o, k); } return S_OK;
    }
    hr = PASS;
    return hr;
}
static const WM M_ANY[] = { { "*", (void *)any }, { NULL, NULL } };

/* properties nobody has set, and collections that are always there */
static void in_changed(WO *vec, int what, DWORD at) { WVEC *v = wv_of(vec); WO *o = v ? (WO *)v->ctx : NULL; (void)what; (void)at; if (o) xe_changed(o, "Children"); }
static void *system_resource(const char *key);
int wrt_default(WO *o, const char *key, const WT *t, void *out)
{
    static const struct { const char *k; double v; const char *cls; } D[] = {
        { "Width", -1 }, { "Height", -1 }, { "MaxWidth", -2 }, { "MaxHeight", -2 }, { "Opacity", 1 }, { "HorizontalAlignment", 3 }, { "VerticalAlignment", 3 }, { "IsHitTestVisible", 1 }, { "IsTapEnabled", 1 }, { "IsDoubleTapEnabled", 1 }, { "IsRightTapEnabled", 1 }, { "IsHoldingEnabled", 1 },
        { "IsEnabled", 1 }, { "IsTabStop", 1 }, { "TabIndex", 2147483647.0 }, { "FontSize", 14 }, { "FontWeight", 400 }, { "UseLayoutRounding", 1 }, { "HorizontalContentAlignment", 1 }, { "VerticalContentAlignment", 1 }, { "ComputedVerticalScrollBarVisibility", 1 }, { "ComputedHorizontalScrollBarVisibility", 1 }, { "CompositionScaleX", 1 }, { "CompositionScaleY", 1 }, { "RowSpan", 1 }, { "ColumnSpan", 1 }, { "Stretch", 2, WUC "Image" }, { "Stretch", 2, WUC "Viewbox" },
        { "StrokeThickness", 1 }, { "TextWrapping", 1 }, { "TextAlignment", 1 }, { "Maximum", 100, WUC "Slider" }, { "Maximum", 100, WUC "ProgressBar" }, { "Maximum", 1 }, { "LargeChange", 1 }, { "SmallChange", 0.1 }, { "ZoomFactor", 1 }, { "MaxZoomFactor", 10 }, { "MinZoomFactor", 0.1 }, { "SelectedIndex", -3 }, { "CacheSize", 10 },
        { "ScaleX", 1 }, { "ScaleY", 1 }, { "SpeedRatio", 1 }, { "IsPrimaryButtonEnabled", 1 }, { "IsSecondaryButtonEnabled", 1 }, { "StretchDirection", 2 }, { "IsActive", 0 }, { "Volume", 1 }, { "AutoPlay", 1 } };
    int i; double d = 0; float f;
    if (t->code == 'e' && !strcmp(key, "ActualTheme")) return *(int *)out = xa_dark ? 2 : 1, 1; if (t->code == 'e' && o == g_app && !strcmp(key, "RequestedTheme")) return *(int *)out = xa_dark, 1;
    if (!o->c || strncmp(NM(o->c->name), WUX, 15)) return 0;
    if (t->code == 'o' && !strcmp(key, "Foreground") && xe_of(o)) {          /* it comes from above; at the top: the theme's text */
        static void *text; XE *q; void *p = NULL; for (q = xe_of(o)->up; q && !p; q = q->up) p = wrt_get_o(q->o, "Foreground"); if (!p) { if (!text) text = system_resource("DefaultTextForegroundThemeBrush"); p = text; }
        if (p) { ADDREF(p); *(void **)out = p; return 1; }
    }
    if (t->code == 'o') {
        const MTY *y = wm_ty + t->type; const char *n = NM(y->name); WO *c = NULL; int L = lstrlenA(n); const MIF *g;
        if (y->kind == 0 && !*n && y->num != 0xFFFF) { g = wm_if + y->num; if (g->kind == 3) { const char *q = NM(wm_if[g->def].name) + 31; if (!strcmp(q, "IVector`1") || !strcmp(q, "IObservableVector`1")) c = wv_newi(g); else if (!strcmp(q, "IMap`2")) c = wmap_newi(g); } }
        else if (y->kind == 1 && ((L > 10 && !strcmp(n + L - 10, "Collection")) || (L > 10 && !strcmp(n + L - 10, "Dictionary")) || (L > 12 && !strcmp(n + L - 12, "DebugSettings")))) c = wo_new(n);
        if (!c) return 0;
        if (c->fin == wv_fin() && c->d) { WVEC *v = (WVEC *)c->d; v->ctx = o; v->changed = in_changed; }
        wrt_put_own(o, xa_key(NULL, key), c); *(void **)out = wrt_get_o(o, key); if (*(void **)out) ADDREF(*(void **)out);
        return 1;
    }
    for (i = 0; i < (int)(sizeof D / sizeof D[0]); i++) if (!strcmp(D[i].k, key) && (!D[i].cls || wo_is(o, D[i].cls))) { d = D[i].v; break; }
    if (i == (int)(sizeof D / sizeof D[0])) { if (t->code == 's') return *(HS *)out = NULL, 1; memset(out, 0, t->size); return 1; }
    if (d == -1) d = g_nan; else if (d == -2) d = g_inf; else if (d == -3) d = -1;
    switch (t->code) { case 'd': *(double *)out = d; break; case 'f': f = (float)d; *(float *)out = f; break; case 'b': *(BYTE *)out = (BYTE)(int)d; break; case 'i': case 'e': *(int *)out = (int)d; break; case 'h': *(short *)out = (short)(int)d; break; case 'v': memset(out, 0, t->size); if (!strcmp(key, "FontWeight")) *(WORD *)out = 400; break; default: return 0; }
    return 1;
}

/* ---- resources ------------------------------------------------------------------------------------------- */
#define RD WUX "ResourceDictionary"
/* Light and dark.  A theme's brush is handed out once and then used in many places (values of styles, of templates, of visual states).  When
 * the theme changes, the brushes that have been handed out get the look that the other theme's dictionary has under the same name; what a
 * brush had itself is kept beside it. */
int xa_dark;                                                 /* the theme of the program's windows */
typedef struct { void *b, *d, *key; WO *own; char *k; BYTE dark, ck; } THR;          /* b: the brush, d: the dictionary with the themes (both weak), key: boxed; k: a name of the system's own instead */
static THR *g_thr; static int g_nthr, g_cthr;
static void th_copy(WO *to, WO *from)
{
    static const char *const P[] = { "Color", "TintColor", "FallbackColor", "Opacity", "TintOpacity", "TintLuminosityOpacity", "GradientStops" }; int i; WP *p; if (to == from) return;
    for (i = 0; i < 7; i++) if ((p = wrt_prop(from, P[i])) != NULL) wrt_put(to, p->key, p->code, p->size > 16 ? p->v.p : (void *)&p->v, p->size);
    if (to->c != from->c) { if (wrt_prop(to, "Color") && !wrt_prop(from, "Color") && ((p = wrt_prop(from, "FallbackColor")) != NULL || (p = wrt_prop(from, "TintColor")) != NULL)) wrt_put(to, "Color", p->code, &p->v, p->size); if ((p = wrt_prop(from, "Color")) != NULL) { if (wrt_prop(to, "FallbackColor")) wrt_put(to, "FallbackColor", p->code, &p->v, p->size); if (wrt_prop(to, "TintColor")) wrt_put(to, "TintColor", p->code, &p->v, p->size); } }
}
static THR *th_room(void);
static void th_note(void *r, WO *d, void *key, const char *k)
{
    WO *b = wo_inner(r); const char *n; int L; THR *t; if (!b || !b->c) return; n = NM(b->c->name); L = lstrlenA(n); if (L < 5 || strcmp(n + L - 5, "Brush") || wrt_get_i(b, "*theme", 0)) return;
    if ((t = th_room()) == NULL || (t->own = wo_new(n)) == NULL) return; th_copy(t->own, b); wrt_put_i(b, "*theme", 1); t->b = wo_weak(b); if (d) t->d = wo_weak(d); if ((t->key = key) != NULL) ADDREF(key); if (k && (t->k = (char *)wrt_alloc(lstrlenA(k) + 1)) != NULL) lstrcpyA(t->k, k); t->dark = (BYTE)xa_dark; g_nthr++;
}
static THR *th_room(void) { THR *q; if (g_nthr >= g_cthr) { if ((q = (THR *)wrt_alloc((g_cthr + 256) * sizeof *q)) == NULL) return NULL; if (g_nthr) memcpy(q, g_thr, g_nthr * sizeof *q); wrt_free(g_thr); g_thr = q; g_cthr += 256; } q = &g_thr[g_nthr]; memset(q, 0, sizeof *q); return q; }
void xa_theme_key(void *brush, const char *key)              /* its Color is {ThemeResource key}: looked up again when the theme changes */
{
    WO *b = wo_inner(brush); THR *t; if (!b || !wo_is(b, WUX "Media.SolidColorBrush") || (t = th_room()) == NULL || (t->k = (char *)wrt_alloc(lstrlenA(key) + 1)) == NULL) return; lstrcpyA(t->k, key); t->b = wo_weak(b); t->ck = 1; g_nthr++;
}
static void *look(WO *d, void *key, int depth);
static void *th_look(WO *d, void *key, int depth)            /* in the dictionaries for this theme ("Default": for the dark one, and where there is no other) */
{
    static const char *const n[2][2] = { { "Light", "Default" }, { "Dark", "Default" } }; int i; void *r; WO *m = wo_of(wrt_get_o(d, "ThemeDictionaries")); if (!m) return NULL;
    for (i = 0; i < 2; i++) { HS h = hs_a(n[xa_dark][i]); void *b = NULL, **q; WO *x; wrt_box_s(h, &b); hs_del(h); q = (void **)wmap_find(m, &b); RELEASE(b); if (q && (x = wo_inner(*q)) != NULL && (r = look(x, key, depth + 1)) != NULL) return r; }
    return NULL;
}
static void *look(WO *d, void *key, int depth)               /* in a dictionary and what is merged into it; no reference */
{
    void **p = (void **)wmap_find(d, &key), *r; WO *m; int i;
    if (p) return *p;
    if (depth > 8) return NULL;
    if ((r = th_look(d, key, depth)) != NULL) { th_note(r, d, key, NULL); return r; }
    m = wo_of(wrt_get_o(d, "MergedDictionaries")); if (m) for (i = (int)wv_n(m) - 1; i >= 0; i--) { WO *x = wo_inner(wv_at(m, i)); if (x && (r = look(x, key, depth + 1)) != NULL) return r; }          /* the last one wins */
    return NULL;
}
static void *system_resource(const char *key);
HRESULT xa_miss(WO *o, const void *key, void **out) { void *r; if (!o->c || strcmp(NM(o->c->name), RD) || (r = look(o, *(void *const *)key, 0)) == NULL) { HS n = NULL; char b[160]; void *q; if (!o->c || strcmp(NM(o->c->name), RD) || !g_app || wo_of(wrt_get_o(g_app, "Resources")) != o || wrt_unbox(*(void *const *)key, PT_STRING, &n) <= 0) return WE_BOUNDS; hs_to_a(n, b, sizeof b); hs_del(n); if ((q = system_resource(b)) == NULL) return WE_BOUNDS; if (out) *out = q; else RELEASE(q); return S_OK; } if (out) { ADDREF(r); *out = r; } return S_OK; }
static DWORD system_colour(const char *k)                    /* names of the system's own brushes, by what is in them (the light theme); 0: none of these */
{
    static const struct { const char *n; DWORD c; } S[] = { { "Accent", 0xFF0078D7UL }, { "Hyperlink", 0xFF0066B4UL }, { "DisabledForeground", 0x66000000UL }, { "ApplicationPageBackground", 0xFFFFFFFFUL }, { "SystemControlBackground", 0xFFE6E6E6UL }, { "ChromeMediumLow", 0xFFF2F2F2UL }, { "ChromeMedium", 0xFFE6E6E6UL }, { "ChromeLow", 0xFFF2F2F2UL }, { "ChromeHigh", 0xFFCCCCCCUL }, { "ChromeWhite", 0xFFFFFFFFUL }, { "ChromeBlack", 0xFF000000UL }, { "AltHigh", 0xFFFFFFFFUL }, { "AltMedium", 0x99FFFFFFUL }, { "AltLow", 0x33FFFFFFUL },
        { "BaseHigh", 0xFF000000UL }, { "BaseMediumHigh", 0xCC000000UL }, { "BaseMediumLow", 0x66000000UL }, { "BaseMedium", 0x99000000UL }, { "BaseLow", 0x33000000UL }, { "ListLow", 0x19000000UL }, { "ListMedium", 0x33000000UL }, { "Transparent", 0x00FFFFFFUL }, { "Background", 0xFFFFFFFFUL }, { "Foreground", 0xFF000000UL }, { "Border", 0x66000000UL }, { "FocusVisualPrimary", 0xFF000000UL }, { "FocusVisualSecondary", 0x99FFFFFFUL } };
    static const struct { const char *n; DWORD c; } E[] = { { "BaseMediumHigh", 0xCC000000UL }, { "BaseMediumLow", 0x66000000UL }, { "BaseMedium", 0x99000000UL }, { "BaseHigh", 0xFF000000UL }, { "BaseLow", 0x33000000UL }, { "AltMediumHigh", 0xCCFFFFFFUL }, { "AltMediumLow", 0x66FFFFFFUL }, { "AltMedium", 0x99FFFFFFUL }, { "AltHigh", 0xFFFFFFFFUL }, { "ChromeAltLow", 0xFF171717UL }, { "AltLow", 0x33FFFFFFUL },
        { "ChromeBlackHigh", 0xFF000000UL }, { "ChromeBlackMediumLow", 0x66000000UL }, { "ChromeBlackMedium", 0xCC000000UL }, { "ChromeBlackLow", 0x33000000UL }, { "ChromeDisabledHigh", 0xFFCCCCCCUL }, { "ChromeDisabledLow", 0xFF7A7A7AUL }, { "ChromeMediumLow", 0xFFF2F2F2UL }, { "ChromeMedium", 0xFFE6E6E6UL }, { "ChromeHigh", 0xFFCCCCCCUL }, { "ChromeLow", 0xFFF2F2F2UL }, { "ChromeWhite", 0xFFFFFFFFUL }, { "ListLow", 0x19000000UL }, { "ListMedium", 0x33000000UL }, { "Transparent", 0x00FFFFFFUL }, { "AccentLow", 0x660078D7UL }, { "AccentMedium", 0x990078D7UL }, { "AccentHigh", 0xB30078D7UL }, { "Accent", 0xFF0078D7UL } };
    static const struct { const char *n; int c; } W[] = { { "SystemColorButtonFaceColor", COLOR_BTNFACE }, { "SystemColorButtonTextColor", COLOR_BTNTEXT }, { "SystemColorGrayTextColor", COLOR_GRAYTEXT }, { "SystemColorHighlightTextColor", COLOR_HIGHLIGHTTEXT }, { "SystemColorHighlightColor", COLOR_HIGHLIGHT }, { "SystemColorWindowTextColor", COLOR_WINDOWTEXT }, { "SystemColorWindowColor", COLOR_WINDOW }, { "SystemColorActiveCaptionColor", COLOR_ACTIVECAPTION }, { "SystemColorCaptionTextColor", COLOR_CAPTIONTEXT } };
    static const DWORD AC[] = { 0xFF0091F9UL, 0xFF4CC2FFUL, 0xFF99EBFFUL, 0xFF0067C1UL, 0xFF003E93UL, 0xFF001A69UL };          /* (the same as UISettings says, wrtdisp.c) */
    int i, L = lstrlenA(k), m; if (!strncmp(k, "SystemAccentColor", 17)) { if (!k[17]) return 0xFF0078D5UL; i = k[L - 1] - '1'; if (i >= 0 && i < 3) return AC[i + (!strncmp(k + 17, "Dark", 4) ? 3 : 0)]; }
    if (!strncmp(k, "SystemColorHotlight", 19)) return 0xFF0066CDUL; if (!strncmp(k, "SystemColor", 11)) for (i = 0; i < 9; i++) if (!strncmp(k, W[i].n, lstrlenA(W[i].n)) && (!k[lstrlenA(W[i].n)] || !strcmp(k + lstrlenA(W[i].n), "Brush"))) { COLORREF c = GetSysColor(W[i].c); return 0xFF000001UL | (DWORD)GetRValue(c) << 16 | (DWORD)GetGValue(c) << 8 | GetBValue(c); }          /* (what the user has set) */
    if (L > 5 && (!strcmp(k + L - 5, "Brush") || !strcmp(k + L - 5, "Color"))) L -= 5; if (!strncmp(k, "System", 6)) for (i = 0; i < (int)(sizeof E / sizeof E[0]); i++) { m = lstrlenA(E[i].n); if (L >= m && !strncmp(k + L - m, E[i].n, m)) return E[i].c | 1; }           /* (SystemControlHighlightAltBaseHighBrush: BaseHigh) */
    for (i = 0; i < (int)(sizeof S / sizeof S[0]); i++) if (strstr(k, S[i].n)) return S[i].c | 1;
    return 0;
}
void *xa_look(WO *o, const char *key)
{
    HS h; void *b = NULL, *r = NULL; WO *d = o->c && !strcmp(NM(o->c->name), RD) ? o : wo_inner(wrt_get_o(o, "Resources"));
    if (!d) return NULL;
    h = hs_a(key); wrt_box_s(h, &b); hs_del(h); if (!b) return NULL;
    if ((r = look(d, b, 0)) != NULL) ADDREF(r);
    RELEASE(b); return r;
}
static DWORD dark_colour(const char *k, DWORD c)             /* the dark theme's colour, by that of the light one */
{
    static const DWORD P[][2] = { { 0xF2F2F2, 0x2B2B2B }, { 0xF2F2F3, 0x2B2B2B }, { 0xF2F2F1, 0x2B2B2B }, { 0xE6E6E6, 0x1F1F1F }, { 0xCCCCCC, 0x767676 }, { 0xCCCCCD, 0x767676 }, { 0x7A7A7A, 0x858585 }, { 0x171716, 0xF2F2F2 }, { 0x171717, 0xF2F2F2 }, { 0x000000, 0xFFFFFF }, { 0xFFFFFF, 0x000000 }, { 0x0066B4, 0xA6D8FF } }; int i;
    if (!strncmp(k, "SystemAccentColor", 17)) return c; if (strstr(k, "ChromeBlack") || strstr(k, "ChromeWhite") || !strncmp(k, "SystemColor", 11) || !(c >> 24)) return c; if (strstr(k, "ChromeLow")) return 0xFF171717UL;
    for (i = 0; i < 12; i++) if ((c & 0xFFFFFF) == P[i][0]) return (c & 0xFF000000UL) | P[i][1]; return c;
}
/* what every program finds in Windows 10's own resources (generic.xaml) */
static WO *text_style(double size, WORD weight)
{
    WO *s = wo_new(WUX "Style"), *t; void *c = NULL; int i; static const char *const P[] = { "FontSize", "FontWeight", "TextWrapping" }; TYN y; if (!s) return NULL;
    y.name = hs_a(WUC "TextBlock"); y.kind = 1; wrt_put(s, "TargetType", 'v', &y, 8); if (FAILED(xa_get(wo_def(s), NULL, "Setters", &c)) || !c) return s;
    for (i = 0; i < 3; i++) { void *v = NULL; int n = i == 2 ? 2 : 0; if ((t = wo_new(WUX "Setter")) == NULL) break; wrt_put_o(t, "Property", wo_def(xa_prop(WUC "TextBlock", P[i]))); if (i == 0) wrt_box(PT_F8, &size, &v); else if (i == 1) { const MIF *m = wm_gen("Windows.Foundation.IReference`1", "Windows.UI.Text.FontWeight"); WT w; if (m) { w = wm_argtype(m, 0); xa_box(&w, &weight, &v); } } else wrt_box(PT_I4, &n, &v); wrt_put_o(t, "Value", v); if (v) RELEASE(v); xa_append(c, wo_def(t)); wo_rel(t); }
    RELEASE(c); return s;
}
static DWORD part_colour(const char *k)                      /* "TextControlForegroundPointerOver": the newer names, a part of a control and its state; 0: none of these */
{
    static const char *const ST[] = { "PointerOver", "Pressed", "Disabled", "Selected", "Checked", "Focused", "Unchecked", "Indeterminate", "Unselected", "Opened", "Expanded", "ReadOnly", "Highlighted" }; char b[120]; int L, i, z, over = 0, down = 0, off = 0, on = 0, again = 1; wrt_ncpy(b, k, sizeof b); L = lstrlenA(b);
    while (again) { again = 0; for (i = 0; i < 13; i++) { z = lstrlenA(ST[i]); if (L > z && !strcmp(b + L - z, ST[i])) { b[L -= z] = 0; again = 1; if (i == 0) over = 1; else if (i == 1) down = 1; else if (i == 2) off = 1; else if (i == 3 || i == 4 || i == 7) on = 1; break; } } }
#define ENDS(s) (L >= (int)sizeof s - 1 && !strcmp(b + L - (sizeof s - 1), s))
    if (ENDS("Foreground") || ENDS("Glyph") || ENDS("GlyphForeground")) return off ? 0x66000001UL : strstr(b, "Placeholder") ? 0x99000001UL : strstr(b, "Hyperlink") ? 0xFF0066B5UL : 0xFF000001UL;
    if (ENDS("SelectionHighlight") || ENDS("SelectionIndicator") || ENDS("SelectionIndicatorForeground")) return 0xFF0078D7UL;
    if (ENDS("BorderBrush") || ENDS("Border") || ENDS("Stroke")) return strstr(b, "TextControl") || strstr(b, "ComboBox") || strstr(b, "CheckBox") || strstr(b, "RadioButton") || strstr(b, "ToggleSwitch") ? off ? 0x33000001UL : over ? 0xCC000001UL : 0x66000001UL : strstr(b, "Flyout") || strstr(b, "ToolTip") || strstr(b, "DropDown") || strstr(b, "Popup") ? 0xFFCCCCCDUL : 0x00FFFFFFUL;
    if (ENDS("Fill")) return on ? 0xFF0078D7UL : off ? 0x33000001UL : 0x66000001UL;
    if (ENDS("Background")) { if (on) return over ? 0x990078D7UL : down ? 0xB30078D7UL : 0x660078D7UL; if (strstr(b, "Flyout") || strstr(b, "ToolTip") || strstr(b, "DropDown") || strstr(b, "Popup")) return over ? 0x19000001UL : down ? 0x33000001UL : 0xFFF2F2F3UL; if (strstr(b, "TextControl") || strstr(b, "ComboBox")) return off ? 0x33000001UL : 0xFFFFFFFFUL; if (!strncmp(b, "Button", 6) || strstr(b, "ToggleButton") || strstr(b, "RepeatButton")) return down ? 0x66000001UL : 0x33000001UL; return down ? 0x33000001UL : over ? 0x19000001UL : 0x00FFFFFFUL; }
    return 0;
}
static void *system_resource(const char *key)
{
    static const struct { const char *n; char k; double v; } T[] = {          /* d a number, t a Thickness, f a font, s a style for texts (size; + weight / 10000), g a GridLength, v a Visibility */
        { "ContentControlThemeFontFamily", 'f', 0 }, { "SymbolThemeFontFamily", 'f', 1 }, { "PivotHeaderItemFontFamily", 'f', 0 }, { "PivotTitleFontFamily", 'f', 0 }, { "XamlAutoFontFamily", 'f', 0 }, { "ControlContentThemeFontSize", 'd', 15 }, { "ContentControlFontSize", 'd', 20 }, { "TextStyleLargeFontSize", 'd', 18.14 }, { "TextStyleExtraLargeFontSize", 'd', 25.5 }, { "ToolTipContentThemeFontSize", 'd', 12 }, { "PivotTitleFontSize", 'd', 15 }, { "PivotHeaderItemFontSize", 'd', 24 }, { "CaptionTextBlockFontSize", 'd', 12 },
        { "HeaderTextBlockStyle", 's', 46.03 }, { "SubheaderTextBlockStyle", 's', 34.03 }, { "TitleTextBlockStyle", 's', 24.035 }, { "SubtitleTextBlockStyle", 's', 20.04 }, { "BaseTextBlockStyle", 's', 15.06 }, { "BodyTextBlockStyle", 's', 15.04 }, { "CaptionTextBlockStyle", 's', 12.04 }, { "HighContrastStrokeThickness", 'd', 0 }, { "ButtonBorderThemeThickness", 't', 2 }, { "CheckBoxBorderThemeThickness", 'd', 2 }, { "RadioButtonBorderThemeThickness", 'd', 2 }, { "ToggleButtonBorderThemeThickness", 't', 2 }, { "TextControlBorderThemeThickness", 't', 2 }, { "ComboBoxBorderThemeThickness", 't', 2 }, { "ComboBoxDropdownBorderThickness", 't', 1 }, { "FlyoutBorderThemeThickness", 't', 1 }, { "HyperlinkButtonBorderThemeThickness", 't', 2 }, { "MenuFlyoutPresenterBorderThemeThickness", 't', 1 }, { "ToolTipBorderThemeThickness", 't', 1 }, { "SplitViewLeftBorderThemeThickness", 't', 0 }, { "ContentDialogBorderWidth", 't', 1 },
        { "TextControlThemeMinHeight", 'd', 32 }, { "TextControlThemeMinWidth", 'd', 64 }, { "ListViewItemMinHeight", 'd', 44 }, { "ListViewItemMinWidth", 'd', 88 }, { "FlyoutThemeMaxHeight", 'd', 758 }, { "FlyoutThemeMaxWidth", 'd', 456 }, { "FlyoutThemeMinHeight", 'd', 44 }, { "FlyoutThemeMinWidth", 'd', 96 }, { "ComboBoxPopupThemeMinWidth", 'd', 80 }, { "ComboBoxArrowThemeFontSize", 'd', 21 }, { "SplitViewOpenPaneThemeLength", 'd', 320 }, { "SplitViewCompactPaneThemeLength", 'd', 48 }, { "SliderHorizontalHeight", 'd', 44 }, { "ScrollBarSize", 'd', 12 }, { "ContentDialogMinWidth", 'd', 320 }, { "ContentDialogMaxWidth", 'd', 548 }, { "ContentDialogMinHeight", 'd', 184 }, { "ContentDialogMaxHeight", 'd', 756 }, { "ContentDialogButtonMinWidth", 'd', 130 }, { "ContentDialogButtonMaxWidth", 'd', 202 }, { "ContentDialogButtonHeight", 'd', 32 }, { "ContentDialogTitleMaxHeight", 'd', 56 },
        { "ListPickerFlyoutPresenterItemMargin", 't', 0 }, { "ListViewItemDisabledThemeOpacity", 'd', 0.3 }, { "ListViewItemDragThemeOpacity", 'd', 0.8 }, { "AppBarThemeMinHeight", 'd', 48 }, { "AppBarThemeCompactHeight", 'd', 48 }, { "PivotItemMargin", 't', 12 }, { "FlyoutContentThemePadding", 't', 12 } };
    int i; void *r = NULL; WO *o; DWORD c, own; WT t; BYTE q[4]; const MIF *m; double v, th[4]; HS h;
    for (i = 0; i < (int)(sizeof T / sizeof T[0]); i++) if (!strcmp(T[i].n, key)) {
        v = T[i].v;
        switch (T[i].k) {
        case 'd': wrt_box(PT_F8, &v, &r); return r;
        case 't': th[0] = th[1] = th[2] = th[3] = v; if ((m = wm_gen("Windows.Foundation.IReference`1", WUX "Thickness")) != NULL) { t = wm_argtype(m, 0); xa_box(&t, th, &r); } return r;
        case 'f': if ((o = wo_new(WUX "Media.FontFamily")) != NULL) { h = hs_a(v ? "Segoe MDL2 Assets" : "Segoe UI"); wrt_put_s(o, "Source", h); hs_del(h); wo_out(o, &r); } return r;
        default: i = (int)v; if ((o = text_style(i, (WORD)((v - i) * 10000 + 0.5))) != NULL) wo_out(o, &r); return r;
        }
    }
    { int L = lstrlenA(key); if (L > 20 && !strcmp(key + L - 20, "BorderThemeThickness")) { th[0] = th[1] = th[2] = th[3] = 2; if ((m = wm_gen("Windows.Foundation.IReference`1", WUX "Thickness")) != NULL) { t = wm_argtype(m, 0); xa_box(&t, th, &r); } return r; } }
    if (!strstr(key, "Brush") && !strstr(key, "Color") && (c = part_colour(key)) != 0) { own = c & ~1UL; if ((own & 0xFFFFFF) == 0xFFFFFE) own |= 1; if (xa_dark) own = dark_colour(key, own); if ((o = brush(own)) != NULL) { wo_out(o, &r); th_note(r, NULL, NULL, key); } return r; }
    if ((!strstr(key, "Brush") && !strstr(key, "Color")) || (c = system_colour(key)) == 0) return NULL;
    own = c & ~1UL; if ((own & 0xFFFFFF) == 0xFFFFFE) own |= 1; if (xa_dark) own = dark_colour(key, own);
    if (strstr(key, "Brush")) { if ((o = brush(own)) != NULL) { wo_out(o, &r); th_note(r, NULL, NULL, key); } return r; }
    q[0] = (BYTE)(own >> 24); q[1] = (BYTE)(own >> 16); q[2] = (BYTE)(own >> 8); q[3] = (BYTE)own; if ((m = wm_gen("Windows.Foundation.IReference`1", "Windows.UI.Color")) != NULL) { t = wm_argtype(m, 0); xa_box(&t, q, &r); }
    return r;
}
static void th_tell(XE *e) { for (; e; e = e->next) { if (e->o->e && wrt_has(e->o, "ActualThemeChanged")) wrt_fire_own(e->o, "ActualThemeChanged", NULL); if (e->o->e && wrt_has(e->o, "*cb.Foreground")) xe_changed(e->o, "Foreground"); if (e->kid) th_tell(e->kid); } }
static void xa_theme(int dark)                               /* all windows of the program get this one */
{
    int i, j, n = g_nthr; XW *w; if (dark == xa_dark) return; xa_dark = dark; wrt_log("the program's theme: %s", dark ? "dark" : "light");
    for (i = 0; i < n; i++) if (g_thr[i].ck) { THR t = g_thr[i]; WO *b = wo_weak_get(t.b); void *r; DWORD c; BYTE q[4]; if (!b) continue; if ((r = xa_resource(NULL, t.k)) != NULL) { if (is_colour(r, &c)) { q[0] = (BYTE)(c >> 24); q[1] = (BYTE)(c >> 16); q[2] = (BYTE)(c >> 8); q[3] = (BYTE)c; wrt_put(b, "Color", 'v', q, 4); } RELEASE(r); } wo_rel(b); }
    for (i = 0; i < n; i++) {
        THR t = g_thr[i]; WO *b, *d, *f = NULL; void *r = NULL; if (t.ck || (b = wo_weak_get(t.b)) == NULL) continue;
        if (t.dark == dark) f = t.own;
        else if (t.k) { r = system_resource(t.k); if (r) f = wo_inner(r); }
        else if ((d = wo_weak_get(t.d)) != NULL) { if ((r = th_look(d, t.key, 0)) != NULL) ADDREF(r); wo_rel(d); if (r && (f = wo_inner(r)) != NULL && wrt_get_i(f, "*theme", 0)) for (j = 0; j < g_nthr; j++) { WO *q = wo_weak_get(g_thr[j].b); if (!q) continue; wo_rel(q); if (q == f) { f = g_thr[j].own; break; } } }
        if (f) th_copy(b, f); else if (wrt_tracing) { char m[160]; HS h = NULL; m[0] = 0; if (t.k) wrt_ncpy(m, t.k, sizeof m); else if (wrt_unbox(t.key, PT_STRING, &h) > 0) { hs_to_a(h, m, sizeof m); hs_del(h); } wrt_once("a brush that the other theme does not have:", m); } if (r) RELEASE(r); wo_rel(b);
    }
    for (i = j = 0; i < g_nthr; i++) { THR *t = &g_thr[i]; WO *b = wo_weak_get(t->b); if (b) { wo_rel(b); g_thr[j++] = *t; continue; } wo_weak_end(t->b); wo_weak_end(t->d); if (t->key) RELEASE(t->key); wrt_free(t->k); if (t->own) wo_rel(t->own); } g_nthr = j;          /* (those that nobody has any more) */
    for (w = xw_list; w; w = w->next) { if (w->root) th_tell(w->root); xw_dirty(w); }
}
void xa_theme_of(WO *o)                                      /* RequestedTheme: of the Application, or of an element that is all there is in its window */
{
    XE *e = xe_of(o), *q; int v = wrt_get_i(o, "RequestedTheme", 0); if (!e) { if (o == g_app) xa_theme(v == 1); return; }
    if (!xe_win(e)) return; for (q = e; q->up; q = q->up) if (q->up->kid != q || q->next) return; if (!v) v = g_app && wrt_get_i(g_app, "RequestedTheme", 0) == 1 ? 2 : 1; xa_theme(v == 2);
}
void xa_theme_in(XW *w) { XE *e; for (e = w->root; e; e = e->kid && !e->kid->next ? e->kid : NULL) if (wrt_get_i(e->o, "RequestedTheme", 0)) { xa_theme_of(e->o); return; } }          /* a page has come in */
static struct { char u[200]; WO *d; } G[12]; static int g_ng;         /* the generic.xaml of libraries (generic()): what their templates name is looked for there too */
void *xa_resource(WO *from, const char *key)
{
    HS h = hs_a(key); void *b = NULL, *r = NULL; XE *e = from ? xe_of(from) : NULL; WO *d;
    wrt_box_s(h, &b); hs_del(h); if (!b) return NULL;
    if (from && from->c && !strcmp(NM(from->c->name), RD)) r = look(from, b, 0);
    for (; e && !r; e = e->up) if ((d = wo_inner(wrt_get_o(e->o, "Resources"))) != NULL) r = look(d, b, 0);
    if (!r && g_app && (d = wo_inner(wrt_get_o(g_app, "Resources"))) != NULL) r = look(d, b, 0);
    { int i; for (i = 0; i < g_ng && !r; i++) if (G[i].d) r = look(G[i].d, b, 0); }
    RELEASE(b); if (r) { ADDREF(r); return r; }
    if ((r = system_resource(key)) != NULL) return r;
    wrt_once("no such resource:", key);
    return NULL;
}
HRESULT xa_append(void *coll, void *item)
{
    WO *o = wo_inner(coll); const MCL *c; int k; const WORD *l; void *p = NULL, *q = item; const MIF *i; HRESULT hr; WT t;
    if (o && wv_of(o) && o->fin == wv_fin()) {               /* an item as the vector's type says */
        XV v; DWORD b[9]; t = wv_of(o)->t; v.k = item ? XK_OBJ : XK_NULL; v.v.u = (IUnknown *)item; if (FAILED(hr = xa_convert(&v, &t, b))) return hr;
        wv_add(o, b); xa_leave(&t, b); return S_OK;
    }
    (void)c; (void)k; (void)l; (void)q;
    { static const char *const el[] = { "Object", WUX "UIElement", WUX "DependencyObject" }; for (k = 0; k < 3; k++) if ((i = wm_gen("Windows.Foundation.Collections.IVector`1", el[k])) != NULL && SUCCEEDED(QI(coll, &i->iid, &p)) && p) { hr = ((HRESULT (WINAPI *)(void *, void *))VT(p)[13])(p, item); RELEASE(p); return hr; } }
    { void *t2 = xtype_of(coll); if (t2) { hr = ((HRESULT (WINAPI *)(void *, void *, void *))VT(t2)[21])(t2, coll, item); RELEASE(t2); return hr; } }
    return E_NOINTERFACE;
}

/* a Style: its values where the element has none of its own, then those of the style it is based on */
static void dress(WO *o, WO *s, int depth)
{
    WO *v = s ? wo_of(wrt_get_o(s, "Setters")) : NULL, *t; DWORD i; DPD *d, *w; HRESULT hr; const char *key; void *me = o->outer ? (void *)o->outer : wo_def(o); WP *p;
    for (i = 0; v && i < wv_n(v); i++) {
        if ((t = wo_inner(wv_at(v, i))) == NULL || (d = dp_of(wrt_get_o(t, "Property"))) == NULL) continue;
        key = !d->own && !wm_class(d->owner) && (w = own_for(me, NULL, d->name)) != NULL ? w->key : dkey(o, d); if (wrt_prop(o, key)) continue;          /* (a property of the program's own is known by the one it has registered) */
        hr = dp_put(o, d, (IUnknown *)wrt_get_o(t, "Value")); if ((p = wrt_prop(o, key)) != NULL) p->src = 1; if (SUCCEEDED(hr)) told(o, key, wo_inner(wrt_get_o(t, "Property"))); if (FAILED(hr)) { char b[200]; wsprintfA(b, "%.100s: %08lX", d->name, hr); wrt_once("a style sets what cannot be set:", b); }
    }
    if (s && depth < 12) { t = wo_inner(wrt_get_o(s, "BasedOn")); if (t) dress(o, t, depth + 1); }
}
HRESULT xa_page(void *uri, void **out);
static WO *generic(WO *o)                                    /* the style a library's or the program's own Themes/generic.xaml has for this control (DefaultStyleKey) */
{
    static int deep; void *k = wrt_get_o(o, "DefaultStyleKey"), *uri, *p = NULL, *own = NULL; HS h = NULL; char key[300], u[200]; int i; WO *r = NULL, *w; HRESULT hr;
    char lib[100]; lib[0] = 0; if (!k || deep > 3) return NULL;
    if (!is_str(k, &h)) {                                    /* .NET: a type, "Library.Controls.Card, Library.Controls, Version=..." */
        const MIF *f = wm_gen("Windows.Foundation.IReference`1", WUX "Interop.TypeName"); void *b = NULL; struct { HS name; int kind; } y; char *c, *e; y.name = NULL; if (!f || FAILED(QI(k, &f->iid, &b)) || !b) { wrt_once("a DefaultStyleKey that is no name:", o->c ? NM(o->c->name) : "?"); return NULL; }
        hr = ((HRESULT (WINAPI *)(void *, void *))VT(b)[6])(b, &y); RELEASE(b); if (FAILED(hr) || !y.name) return NULL; hs_to_a(y.name, key, 290); hs_del(y.name);
        if ((c = strchr(key, ',')) != NULL) { *c++ = 0; while (*c == ' ') c++; if ((e = strchr(c, ',')) != NULL) *e = 0; wrt_ncpy(lib, c, sizeof lib); } h = hs_a(key);
    }
    hs_to_a(h, u, 180); hs_del(h); wsprintfA(key, "*style:%s", u); uri = wrt_get_o(o, "DefaultStyleResourceUri"); lstrcpyA(u, "ms-appx:///Themes/generic.xaml"); if (lib[0]) wsprintfA(u, "ms-appx:///%s/Themes/generic.xaml", lib);
    if (uri) { HS t = NULL; WO *q = wo_of(uri); if (q && (t = wrt_get_s(q, "RawUri")) == NULL) t = wrt_get_s(q, "AbsoluteUri"); if (t) hs_to_a(t, u, sizeof u); }
    for (i = 0; i < g_ng && strcmp(G[i].u, u); i++) ;
    if (i == g_ng) { if (g_ng == 12) return NULL; g_ng++; lstrcpyA(G[i].u, u); G[i].d = NULL; if (!uri) { h = hs_a(u); if ((w = wrt_uri(h)) != NULL) wo_out(w, &own); hs_del(h); uri = own; } deep++; if (uri && SUCCEEDED(hr = xa_page(uri, &p)) && p) G[i].d = wo_inner(p); else { wrt_once("no looks of controls in", u); if (lib[0]) { h = hs_a("ms-appx:///Themes/generic.xaml"); w = wrt_uri(h); hs_del(h); p = NULL; if (w) { void *g = NULL; wo_out(w, &g); if (g && SUCCEEDED(xa_page(g, &p)) && p) G[i].d = wo_inner(p); if (g) RELEASE(g); } } } deep--; if (own) RELEASE(own); }
    if (G[i].d && (p = xa_look(G[i].d, key)) != NULL) { r = wo_inner(p); RELEASE(p); } return r;
}
static void usual(WO *o)                                     /* what a control looks like when nobody says anything (defaults.xaml) */
{ const MCL *c; WO *s; if (!wo_is(o, WUC "Control")) return; if (o->outer && (s = generic(o)) != NULL) { dress(o, s, 0); if (wo_is(o, WUC "Primitives.ButtonBase")) return; } for (c = o->c; c; c = c->base == 0xFFFF ? NULL : wm_cl + c->base) if ((s = xr_default(NM(c->name))) != NULL) { dress(o, s, 0); return; } }
void xa_redress(XE *e)                                       /* what the old one has set goes */
{
    WO *o = e->o; WP *p; for (;;) { wrt_lock(); for (p = o->p; p && p->src != 1; p = p->next) ; wrt_unlock(); if (!p) break; unput(o, p->key); }
    dress(o, wo_inner(wrt_get_o(o, "Style")), 0); usual(o);
}
void xa_dress(XE *e, int implicit)
{
    WO *o = e->o, *s; char k[300]; void *r = NULL; XE *q;
    if (!implicit) { dress(o, wo_inner(wrt_get_o(o, "Style")), 0); return; }
    if (!o->c) return; if (wrt_get_o(o, "Style")) { usual(o); return; }
    if (o->outer) { char c[260]; HS h = xa_name(o->outer); hs_to_a(h, c, sizeof c); hs_del(h); wsprintfA(k, "*style:%.250s", c); } else
    wsprintfA(k, "*style:%.160s", NM(o->c->name)); for (q = e; q && !r; q = q->up) r = xa_look(q->o, k); if (!r && g_app) r = xa_look(g_app, k);
    if (r) { if ((s = wo_inner(r)) != NULL) dress(o, s, 0); RELEASE(r); }
    usual(o);
}

/* ---- events --------------------------------------------------------------------------------------------------- */
WO *xa_args(const char *cls, void *source) { WO *a = wo_new(cls); if (a) { a->bag = 1; if (source) wrt_put_o(a, "OriginalSource", source); } return a; }
static void *me(XE *e) { return e->o->outer ? (void *)e->o->outer : wo_def(e->o); }
/* the methods a class made from Control may have of its own (OnPointerPressed ...): it is asked first, and goes on to the ones of the class below if it likes */
static WO *g_did[8]; static int g_ndid;                      /* these have been asked already */
static HRESULT WINAPI co_base(const WTH *h, DWORD *a) { XE *e = xe_of(((WF *)a[0])->o); if (e) e->based |= 1UL << (SLOT(h) & 31); return S_OK; }
static const WM M_CO[] = { { "*", (void *)co_base }, { NULL, NULL } };
static int over_slot(const char *ev)
{ static const struct { const char *n; int s; } S[] = { { "PointerEntered", 6 }, { "PointerPressed", 7 }, { "PointerMoved", 8 }, { "PointerReleased", 9 }, { "PointerExited", 10 }, { "PointerCaptureLost", 11 }, { "PointerCanceled", 12 }, { "PointerWheelChanged", 13 }, { "Tapped", 14 }, { "DoubleTapped", 15 }, { "Holding", 16 }, { "RightTapped", 17 }, { "KeyUp", 23 }, { "KeyDown", 24 }, { "GotFocus", 25 }, { "LostFocus", 26 }, { "DragEnter", 27 }, { "DragLeave", 28 }, { "DragOver", 29 }, { "Drop", 30 } }; int i; for (i = 0; i < 20; i++) if (!strcmp(S[i].n, ev)) return S[i].s; return 0; }
static int over_(XE *e, int slot, WO *args)                  /* 1: what the system's own class does is to be done */
{
    void *p = NULL; WO *o = e->o; int r; if (!o->outer || !slot || !wo_is(o, WUC "Control")) return 1; if (FAILED(QI(o->outer, wrt_iid(WUC "IControlOverrides"), &p)) || !p) return 1;
    e->based &= ~(1UL << slot); wo_ref(o); ((HRESULT (WINAPI *)(void *, void *))VT(p)[slot])(p, wo_def(args)); RELEASE(p); e = xe_of(o); r = !e || (e->based >> slot & 1); wo_rel(o); return r;
}
int xa_route(XE *e, const char *ev, WO *args)
{
    char b[80]; WO *r[200], *did[8]; int n = 0, i, k, nd = g_ndid, slot = over_slot(ev); memcpy(did, g_did, sizeof did); g_ndid = 0;                    /* (who is on the way is settled before the first is told: a handler may take the page apart) */
    wsprintfA(b, "*all.%.60s", ev); for (; e && n < 200; e = e->up) if (e->o->e || (slot && e->o->outer)) { r[n++] = e->o; wo_ref(e->o); }
    for (i = 0; i < n; i++) {
        WO *o = r[i]; void *m = o->outer ? (void *)o->outer : wo_def(o); for (k = 0; k < nd && did[k] != o; k++) ; if (slot && o->outer && k == nd && xe_of(o) && !wrt_get_i(args, "Handled", 0)) over_(xe_of(o), slot, args); if (!wrt_get_i(args, "Handled", 0)) wrt_fire(o, ev, m, wo_def(args));
        if (o->e) wrt_fire(o, b, m, wo_def(args));           /* (AddHandler with "handled events too") */
        wo_rel(o);
    }
    return wrt_get_i(args, "Handled", 0);
}
static IUnknown *handler_of(const char *ev, IUnknown *h)     /* a delegate comes as an object: in a box of ours, of the program's runtime, or as it is; a reference */
{
    void *d = NULL, *p = NULL; WO *bx = wo_of(h); const MIF *i; char n[120]; if (bx && (d = wrt_get_o(bx, "Value")) != NULL) { ADDREF(d); return (IUnknown *)d; }
    if (!strncmp(ev, "Pointer", 7)) lstrcpyA(n, WUX "Input.PointerEventHandler"); else if (!strncmp(ev, "Key", 3)) lstrcpyA(n, WUX "Input.KeyEventHandler"); else if (!strncmp(ev, "PreviewKey", 10)) lstrcpyA(n, WUX "Input.KeyEventHandler"); else if (!strncmp(ev, "Drag", 4) || !strcmp(ev, "Drop")) lstrcpyA(n, WUX "DragEventHandler");
    else if (strstr(ev, "Tapped") || !strcmp(ev, "Holding") || !strncmp(ev, "Manip", 5) || !strncmp(ev, "Char", 4)) wsprintfA(n, WUX "Input.%.60sEventHandler", ev); else lstrcpyA(n, WUX "RoutedEventHandler");
    if ((i = wm_gen("Windows.Foundation.IReference`1", n)) != NULL && SUCCEEDED(QI(h, &i->iid, &p)) && p) { if (FAILED(((HRESULT (WINAPI *)(void *, void **))VT(p)[6])(p, &d))) d = NULL; RELEASE(p); if (d) return (IUnknown *)d; } else if (!i) wrt_once("no box is known for", n);
    ADDREF(h); return h;
}
static HRESULT WINAPI ue_addh(WF *t, void *ev, IUnknown *h, BYTE too)
{
    WO *r = wo_of(ev); char b[80]; LONGLONG k; if (!r || !r->d || !h) return E_INVALIDARG;
    wsprintfA(b, too ? "*all.%.60s" : "%.60s", (const char *)r->d); h = handler_of((const char *)r->d, h);
    k = wrt_listen(t->o, keep(b), h); (void)k; RELEASE(h); return S_OK;
}
static HRESULT WINAPI ue_delh(WF *t, void *ev, IUnknown *h) { WO *r = wo_of(ev); WE *e; LONGLONG k = 0; const char *key = NULL; if (!r || !r->d || !h) return E_INVALIDARG; h = handler_of((const char *)r->d, h); wrt_lock(); for (e = t->o->e; e; e = e->next) if (e->h == h) { k = e->id; key = e->key; break; } wrt_unlock(); if (key) wrt_unlisten(t->o, key, k); RELEASE(h); return S_OK; }

/* ---- windows --------------------------------------------------------------------------------------------------------- */
XW *xw_list;
XW *xw_here(void) { XW *w; CVIEW *v = wc_view(); DWORD t = GetCurrentThreadId(); if (v && v->xw && v->h) return (XW *)v->xw; for (w = xw_list; w; w = w->next) if (w->v->tid == t && w->v->h) return w; return NULL; }
DWORD xw_gen = 1;                                            /* counts what may have changed anything: every element is measured again */
void xw_dirty(XW *w) { xw_gen++; xw_post(w); }
void xw_post(XW *w) { if (!w || !w->v->h) return; w->dirty = 1; if (!w->posted) { w->posted = 1; PostMessageA(w->v->h, WM_LAYOUT, 0, 0); } }
void xw_redraw(XW *w) { if (w && w->v->h) { InvalidateRect(w->v->h, NULL, FALSE); isle_redraw(w); } }
#define redraw(w) xw_redraw(w)
static int hook(CVIEW *v, UINT m, WPARAM w, LPARAM l, LRESULT *r)
{
    XW *x = (XW *)v->xw; (void)w; (void)l;
    if (!x) return 0;
    if (m == WM_LAYOUT) { x->posted = 0; if (x->dirty) { xw_layout(x); xw_redraw(x); } if (x->shown) xw_loaded(x); *r = 0; return 1; }
    if (m == WM_ERASEBKGND) { *r = 1; return 1; }
    return 0;
}
void xw_told(XW *w);
static void sized(CVIEW *v) { XW *x = (XW *)v->xw; if (x) { x->w = v->w; x->h = v->hh; xw_layout(x); xw_redraw(x); if (x->shown) xw_loaded(x); xw_told(x); } }
static void painted(CVIEW *v, HDC dc, const RECT *r) { XW *x = (XW *)v->xw; if (x) xw_paint(x, dc, r); }
static int input(CVIEW *v, const char *ev, WO *a);
static void leaving(CVIEW *v, WO *a) { (void)v; if (g_app) { WO *b = xa_args("Windows.ApplicationModel.EnteredBackgroundEventArgs", NULL); if (b) { wrt_fire_own(g_app, "EnteredBackground", wo_def(b)); wo_rel(b); } wrt_fire_own(g_app, "Suspending", wo_def(a)); } }
XW *xw_make(CVIEW *v)
{
    XW *w = (XW *)wrt_alloc(sizeof *w); RECT r;
    if (!w || (w->win = wo_new(WUX "Window")) == NULL) return NULL;
    InitializeCriticalSection(&w->cs); w->v = v; w->win->d = w; w->win->bag = 1; if (v->h) GetClientRect(v->h, &r); else memset(&r, 0, sizeof r); w->w = (float)r.right; w->h = (float)r.bottom;
    v->xw = w; v->xwin = w->win; v->hook = hook; v->sized = sized; v->paint = painted; v->input = input; if (v->ismain) v->suspending = leaving;
    w->next = xw_list; xw_list = w;
    return w;
}
#define XWT ((XW *)t->o->d)
static HRESULT WINAPI wn_cur(WF *t, void **out)              /* an island's thread has one too, without a window and a page (compositor and dispatcher are asked for at it) */
{
    XW *w = xw_here(); CVIEW *v = wc_view(); (void)t; if (!out) return E_POINTER; *out = NULL;
    if (v && (v->prime || !v->h)) { while (v->prime) v = v->prime; w = (XW *)v->xw; if (!w && xa_app()) w = xw_make(v); }
    return w ? wo_give(w->win, out) : S_OK;
}
static HRESULT WINAPI wn_bounds(WF *t, FRECT *r) { WF *f; if (r && !XWT->v->win) { memset(r, 0, sizeof *r); return S_OK; } f = wo_face(XWT->v->win, wm_iface("Windows.UI.Core.ICoreWindow")); if (!r) return E_POINTER; return ((HRESULT (WINAPI *)(void *, void *))VT(f)[7])(f, r); }
static HRESULT WINAPI wn_visible(WF *t, BYTE *b) { if (!b) return E_POINTER; *b = (BYTE)(XWT->v->visible != 0); return S_OK; }
static HRESULT WINAPI wn_core(WF *t, void **out) { if (!out) return E_POINTER; return wo_give(XWT->v->win, out); }
static HRESULT WINAPI wn_disp(WF *t, void **out) { if (!out) return E_POINTER; return wo_give(XWT->v->disp, out); }
static HRESULT WINAPI wn_content(WF *t, void **out) { void *p; if (!out) return E_POINTER; if ((*out = p = wrt_get_o(t->o, "Content")) != NULL) ADDREF(p); return S_OK; }
static void left(XE *e) { XE *k; for (k = e->kid; k; k = k->next) left(k); if (e->loaded) { WO *a = xa_args(WUX "RoutedEventArgs", me(e)); e->loaded = 0; if (a) { wrt_fire(e->o, "Unloaded", me(e), wo_def(a)); wo_rel(a); } } }
static HRESULT WINAPI wn_setcontent(WF *t, void *p)
{
    XW *w = XWT; XE *e = xe_from(p);
    if (p && !e) return E_INVALIDARG;
    xw_content(w, p); return S_OK;
}
void xw_content(XW *w, void *p)
{
    XE *e = p ? xe_from(p) : NULL, *was = w->root; if (e == was) return;
    if (was) { wo_ref(was->o); left(was); } w->root = NULL; w->over = w->hold = w->focus = NULL; wrt_put_o(w->win, "Content", p); w->root = e; if (e) e->up = NULL;
    if (was) wo_rel(was->o);
    xw_dirty(w);
}
static HRESULT WINAPI wn_activate(WF *t)
{
    XW *w = XWT; int first = !w->shown;
    w->shown = 1; w->dirty = 1; if (first) { xw_layout(w); }
    wc_show(w->v); wc_drawn(w->v); if (first && g_app) { WO *b = xa_args("Windows.ApplicationModel.LeavingBackgroundEventArgs", NULL); if (b) { wrt_fire_own(g_app, "LeavingBackground", wo_def(b)); wo_rel(b); } }
    xw_dirty(w); redraw(w);
    return S_OK;
}
static HRESULT WINAPI wn_close(WF *t) { PostMessageA(XWT->v->h, WM_CLOSE, 0, 0); return S_OK; }
static HRESULT WINAPI wn_bar(WF *t, void *e) { wrt_put_o(t->o, "*titlebar", e); return S_OK; }        /* (the window keeps its ordinary title bar) */
static const WM M_WN[] = { { "get_Bounds", (void *)wn_bounds }, { "get_Visible", (void *)wn_visible }, { "get_Content", (void *)wn_content }, { "put_Content", (void *)wn_setcontent }, { "get_CoreWindow", (void *)wn_core }, { "get_Dispatcher", (void *)wn_disp }, { "Activate", (void *)wn_activate }, { "Close", (void *)wn_close }, { NULL, NULL } };
static const WM M_WN2[] = { { "SetTitleBar", (void *)wn_bar }, { NULL, NULL } };
static const WM M_WNS[] = { { "get_Current", (void *)wn_cur }, { NULL, NULL } };

/* ---- Application ------------------------------------------------------------------------------------------------------- */
static void app_changed(WO *o, const char *key) { if (!strcmp(key, "RequestedTheme")) xa_theme_of(o); }
static HRESULT app_init(WO *o) { consts(); if (!g_app) g_app = o; o->chg = app_changed; return S_OK; }
static HRESULT WINAPI ap_cur(WF *t, void **out) { (void)t; if (!out) return E_POINTER; *out = NULL; if (!g_app) return S_OK; if (g_app->outer) return QI(g_app->outer, wrt_iid(WUX "IApplication"), out); return wo_give(g_app, out); }
typedef struct { IUnknown *cb; HRESULT hr; } START;
static void failed(const char *what, HRESULT hr)
{
    char b[300]; WO *a = xa_args(WUX "UnhandledExceptionEventArgs", NULL); HS s;
    wrt_log("%s: %08lX", what, hr);
    if (a) { wsprintfA(b, "%s: %08lX", what, hr); s = hs_a(b); wrt_put_s(a, "Message", s); hs_del(s); wrt_put_i(a, "Exception", (int)hr); if (g_app) wrt_fire_own(g_app, "UnhandledException", wo_def(a)); if (wrt_get_i(a, "Handled", 0)) { wo_rel(a); return; } wo_rel(a); }
    wsprintfA(b, "The program ended with an error of its own (%08lX, %s).", hr, what); MessageBoxA(NULL, b, wrt_package()->display, MB_ICONERROR | MB_OK | MB_SETFOREGROUND); ExitProcess((UINT)hr);
}
static void app_stays(void) { static int done; if (done || !g_app) return; done = 1; if (g_app->outer) ADDREF(g_app->outer); else wo_ref(g_app); }          /* XAML keeps the Application: a .NET program does not, and its object would be collected */
static HRESULT WINAPI ap_load(WF *t, void *comp, void *uri);
static void started(void *p)                                 /* on the thread of the window */
{
    START *s = (START *)p; CVIEW *v = wc_make(1); XW *w; WO *a; void *ov; HRESULT hr; HWND h;
    s->hr = E_FAIL; if (!v || (w = xw_make(v)) == NULL) return;
    a = xa_args(WUX "ApplicationInitializationCallbackParams", NULL); hr = ((HRESULT (WINAPI *)(void *, void *))VT(s->cb)[3])(s->cb, a ? wo_def(a) : NULL); if (a) wo_rel(a);
    if (FAILED(hr)) { failed("start", hr); return; }
    if (!g_app) { wrt_log("the program has made no Application"); return; }
    app_stays();
    if (!g_appxaml && g_app->outer) {                         /* (a program in C++/CX leaves that to the system) */
        HS u = hs_a("ms-appx:///App.xaml"); WO *q = wrt_uri(u); hs_del(u); if (q) { hr = ap_load(NULL, g_app->outer, wo_def(q)); if (FAILED(hr)) wrt_log("App.xaml: %08lX", hr); wo_rel(q); }
    }
    if ((ov = wo_over(g_app, WUX "IApplicationOverrides")) == NULL) return;
    if ((a = xa_args(WUX "WindowCreatedEventArgs", NULL)) != NULL) { wrt_put_o(a, "Window", wo_def(w->win)); ((HRESULT (WINAPI *)(void *, void *))VT(ov)[14])(ov, wo_def(a)); wo_rel(a); }
    if ((a = wc_launch()) != NULL) {
        void *q = NULL; if (SUCCEEDED(wo_qi(a, wrt_iid("Windows.ApplicationModel.Activation.IActivatedEventArgs"), &q))) { wrt_fire_own(v->view, "Activated", q); RELEASE(q); }
        hr = ((HRESULT (WINAPI *)(void *, void *))VT(ov)[7])(ov, wo_def(a)); wo_rel(a); if (FAILED(hr)) failed("OnLaunched", hr);
    }
    RELEASE(ov); s->hr = S_OK;
    wc_loop(v); h = v->h; v->closed = 1; if (h) DestroyWindow(h);
}
static HRESULT WINAPI ap_start(WF *t, IUnknown *cb) { START s; HRESULT hr; (void)t; if (!cb) return E_INVALIDARG; consts(); s.cb = cb; s.hr = E_FAIL; hr = wc_run(started, &s, NULL); return FAILED(hr) ? hr : s.hr; }
static HRESULT page_file(void *uri, const BYTE **b, DWORD *n, HANDLE *map)           /* the compiled page for ms-appx:///App.xaml */
{
    WO *u = wo_of(uri); HS path = NULL, f; WCHAR w[MAX_PATH], r[MAX_PATH]; UINT L, k = 0; const WCHAR *s; int q; char a[MAX_PATH]; HANDLE h;
    *map = NULL; if (!u) return E_INVALIDARG;
    ((HRESULT (WINAPI *)(void *, HS *))VT(uri)[13])(uri, &path); s = hs_raw(path, &L); while (L && *s == '/') s++, L--;
    if (L < 6 || L > MAX_PATH - 8) { hs_del(path); return E_INVALIDARG; }
    memcpy(w, s, L * 2); w[L] = 0; hs_del(path); while (k < L && w[k] != '%') k++;
    for (q = (int)L; q > 0 && w[q] != '.'; q--) ; if (q > 0) { w[q + 1] = 'x'; w[q + 2] = 'b'; w[q + 3] = 'f'; w[q + 4] = 0; }
    q = wrt_pri_file(w, b, n, r); if (q == 1) return S_OK;
    f = hs_new(q == 2 ? r : w, -1); lstrcpyA(a, wrt_package()->dir); lstrcatA(a, "\\"); hs_to_a(f, a + lstrlenA(a), MAX_PATH - lstrlenA(a)); hs_del(f); { char *c; for (c = a; *c; c++) if (*c == '/') *c = '\\'; }
    h = wrt_open(a); if (h == INVALID_HANDLE_VALUE) { wrt_log("the page %s is not there", a); return 0x80070002L; }
    *n = GetFileSize(h, NULL); *map = CreateFileMappingA(h, NULL, PAGE_READONLY, 0, 0, NULL); CloseHandle(h); if (!*map) return E_FAIL;
    *b = (const BYTE *)MapViewOfFile(*map, FILE_MAP_READ, 0, 0, 0);
    return *b ? S_OK : E_FAIL;
}
static HRESULT WINAPI ap_load(WF *t, void *comp, void *uri)
{
    const BYTE *b; DWORD n; HANDLE m; HRESULT hr; (void)t;
    if (!comp) return E_INVALIDARG;
    if (g_app && wo_inner(comp) == g_app) { g_appxaml = 1; app_stays(); }
    if (FAILED(hr = page_file(uri, &b, &n, &m))) return hr;
    hr = xb_load(b, n, comp, NULL); if (m) { UnmapViewOfFile((LPVOID)b); CloseHandle(m); }
    return hr;
}
HRESULT xa_page(void *uri, void **out) { const BYTE *b; DWORD n; HANDLE m; HRESULT hr = page_file(uri, &b, &n, &m); if (SUCCEEDED(hr)) { hr = xb_load(b, n, NULL, out); if (m) { UnmapViewOfFile((LPVOID)b); CloseHandle(m); } } return hr; }
static HRESULT WINAPI ap_load2(WF *t, void *comp, void *uri, int where) { (void)where; return ap_load(t, comp, uri); }
static HRESULT WINAPI ap_exit(WF *t) { (void)t; wrt_log("Application.Exit"); ExitProcess(0); return S_OK; }
static HRESULT WINAPI ok0(WF *t, void *a) { (void)t; (void)a; return S_OK; }         /* what a class does whose method the program has not replaced: nothing */
static HRESULT WINAPI ap_new(WF *t, IUnknown *outer, void **inner, void **val) { HRESULT hr = wrt_compose(t, outer, inner, val, NULL); if (SUCCEEDED(hr)) { if (outer) ADDREF(outer); else ADDREF(*val); } return hr; }          /* it lives as long as the program: who makes it lets go of it at once */
static const WM M_APF[] = { { "CreateInstance", (void *)ap_new }, { NULL, NULL } };
static const WM M_AP[] = { { "Exit", (void *)ap_exit }, { NULL, NULL } };
static const WM M_APS[] = { { "get_Current", (void *)ap_cur }, { "Start", (void *)ap_start }, { "LoadComponent#8", (void *)ap_load }, { "LoadComponent#9", (void *)ap_load2 }, { NULL, NULL } };
static const WM M_APO[] = { { "*", (void *)ok0 }, { NULL, NULL } };
/* ResourceDictionary.Source, XamlReader's cousin: the dictionary of another page */
static HRESULT WINAPI rd_source(WF *t, void *uri)
{
    void *p = NULL; HRESULT hr; WO *d, *m; wrt_put_o(t->o, "Source", uri); if (!uri) return S_OK;
    if (FAILED(hr = xa_page(uri, &p)) || !p) { wrt_log("a dictionary of resources cannot be read: %08lX", hr); return hr; }
    if ((d = wo_inner(p)) != NULL) { void *x = NULL; WT q; if (!wrt_prop(t->o, "MergedDictionaries")) xa_get(wo_def(t->o), NULL, "MergedDictionaries", &x); if (x) RELEASE(x); (void)q; m = wo_of(wrt_get_o(t->o, "MergedDictionaries")); if (m) xa_append(wo_def(m), p); if (wrt_get_o(d, "ThemeDictionaries")) wrt_put_o(t->o, "ThemeDictionaries", wrt_get_o(d, "ThemeDictionaries")); }          /* (what is in it is there as if it stood here: Lookup in its themes) */
    RELEASE(p);
    return S_OK;
}
static const WM M_RD[] = { { "put_Source", (void *)rd_source }, { NULL, NULL } };

/* ---- elements ---------------------------------------------------------------------------------------------------------------- */
static HRESULT WINAPI fe_name(WF *t, HS n, void **out);
static XE *named_(XE *e, HS n) { XE *k, *r; HS q = wrt_get_s(e->o, "Name"); if (q && hs_same(q, n)) return e; for (k = e->kid; k; k = k->next) { if (wrt_prop(k->o, "*names")) { if ((q = wrt_get_s(k->o, "Name")) != NULL && hs_same(q, n)) return k; } else if ((r = named_(k, n)) != NULL) return r; } return NULL; }        /* (what a page inside this one calls its parts is its own affair) */
static HRESULT WINAPI fe_name(WF *t, HS n, void **out)
{
    XE *e = xe_of(t->o); WO *s; void **p; if (!out) return E_POINTER; *out = NULL; if (!e || !n) return S_OK;
    for (; e; e = e->up) if ((s = wo_of(wrt_get_o(e->o, "*names"))) != NULL && (p = (void **)wmap_find(s, &n)) != NULL) { WO *k = wo_of(*p); if (!k) { ADDREF(*p); *out = *p; } else if (k->outer) return QI(k->outer, wrt_iid(WUX "IDependencyObject"), out); else wo_give(k, out); return S_OK; }          /* names of the page */
    { XE *q = xe_of(t->o); while (q && q->up && !wrt_prop(q->o, "*names")) q = q->up; if (q && (s = xb_deferred(q, n)) != NULL) { *out = s->outer ? (void *)s->outer : wo_def(s); ADDREF(*out); } else if ((e = named_(xe_of(t->o), n)) != NULL) { *out = me(e); ADDREF(*out); } }
    return S_OK;
}
static HRESULT WINAPI fe_aw(WF *t, double *d) { XE *e = xe_of(t->o); if (!d) return E_POINTER; *d = e ? e->type == ET_TEXT && e->w > 1 ? e->w - 0.3 : e->w : 0; return S_OK; }          /* (a text is a fraction narrower than the whole pixels it gets: programs compare the two) */
static HRESULT WINAPI fe_ah(WF *t, double *d) { XE *e = xe_of(t->o); if (!d) return E_POINTER; *d = e ? e->h : 0; return S_OK; }
static HRESULT WINAPI fe_parent(WF *t, void **out) { XE *e = xe_of(t->o); if (!out) return E_POINTER; *out = NULL; if (e && e->up) { *out = me(e->up); ADDREF(*out); } return S_OK; }
static HRESULT WINAPI fe_uri(WF *t, void **out) { HS h; (void)t; if (!out) return E_POINTER; h = hs_a("ms-appx:///"); *out = NULL; { WO *u = wrt_uri(h); hs_del(h); return u ? wo_out(u, out) : E_FAIL; } }
static HRESULT WINAPI fe_ctx(WF *t, void **out) { XE *e = xe_of(t->o); void *p = NULL; if (!out) return E_POINTER; for (; e && !p; e = e->up) p = wrt_get_o(e->o, "DataContext"); if (!e && !p) p = wrt_get_o(t->o, "DataContext"); if ((*out = p) != NULL) ADDREF(p); return S_OK; }
static const WM M_FE[] = { { "FindName", (void *)fe_name }, { "get_ActualWidth", (void *)fe_aw }, { "get_ActualHeight", (void *)fe_ah }, { "get_Parent", (void *)fe_parent }, { "get_BaseUri", (void *)fe_uri }, { "get_DataContext", (void *)fe_ctx }, { NULL, NULL } };
#define ROOM(x) if (x > 1e29f) x = 1e30f                      /* "as much as it wants": infinite for programs, INF in wrtxlay.c */
static HRESULT WINAPI fo_meas(WF *t, float w, float h, FSIZE *out) { XE *e = xe_of(t->o); ROOM(w); ROOM(h); if (!out) return E_POINTER; out->w = out->h = 0; if (!e) return S_OK; e->tab = 1; xe_measure(e, w, h); e->tab = 0; out->w = e->uw; out->h = e->uh; return S_OK; }          /* (tab: from inside the program's own method: not to it again) */
static HRESULT WINAPI fo_arr(WF *t, float w, float h, FSIZE *out) { XE *e = xe_of(t->o); if (!out) return E_POINTER; out->w = w; out->h = h; if (e) { e->tab = 1; xe_arrange(e, 0, 0, w, h); e->tab = 0; } return S_OK; }
static HRESULT WINAPI fo_tmpl(WF *t) { (void)t; return S_OK; }
static const WM M_FO[] = { { "MeasureOverride", (void *)fo_meas }, { "ArrangeOverride", (void *)fo_arr }, { "OnApplyTemplate", (void *)fo_tmpl }, { NULL, NULL } };
int xe_custom(XE *e, int arrange, float w, float h, float *rw, float *rh)
{
    void *p; FSIZE s; HRESULT hr; if (!e->o->outer || e->tab) return 0;
    if (!e->nx && e->type != ET_PANEL && e->type != ET_ELEMENT) return 0;             /* only a panel, an icon, or a class known to have some: asking costs time */
    if (FAILED(QI(e->o->outer, wrt_iid(WUX "IFrameworkElementOverrides"), &p)) || !p) return 0;
    if (w > 1e29f) w = (float)g_inf; if (h > 1e29f) h = (float)g_inf;
    hr = ((HRESULT (WINAPI *)(void *, float, float, void *))VT(p)[arrange ? 7 : 6])(p, w, h, &s); RELEASE(p); if (FAILED(hr)) return 0;
    *rw = s.w; *rh = s.h; return 1;
}
static HRESULT WINAPI ue_want(WF *t, FSIZE *s) { XE *e = xe_of(t->o); if (!s) return E_POINTER; s->w = e ? e->dw : 0; s->h = e ? e->dh : 0; return S_OK; }
static HRESULT WINAPI ue_size(WF *t, FSIZE *s) { XE *e = xe_of(t->o); if (!s) return E_POINTER; s->w = e ? e->w : 0; s->h = e ? e->h : 0; return S_OK; }
static HRESULT WINAPI ue_meas(WF *t, float w, float h) { XE *e = xe_of(t->o); ROOM(w); ROOM(h); if (e) { XW *q = xe_win(e); float a = e->dw, b = e->dh; xe_measure(e, w, h); if (e->up && (!q || q->busy != 1) && (e->dw != a || e->dh != b)) xe_mark(e->up, 0, 0); } return S_OK; }
static HRESULT WINAPI ue_arr(WF *t, FRECT r) { XE *e = xe_of(t->o); if (e) xe_arrange(e, r.x, r.y, r.w, r.h); return S_OK; }
static HRESULT WINAPI ue_inva(WF *t) { XE *e = xe_of(t->o); XW *w = e ? xe_win(e) : NULL; if (!w || (w->busy != 1 && w->busy != 2)) { xe_mark(e, 1, 0); xw_post(w); } return S_OK; }       /* (while everything is measured and arranged: it is on its way) */
static HRESULT WINAPI ue_inval(WF *t) { xe_dirty(xe_of(t->o)); return S_OK; }
static HRESULT WINAPI ue_update(WF *t) { XE *e = xe_of(t->o); XW *w = e ? xe_win(e) : NULL; if (w && w->dirty) { xw_layout(w); redraw(w); } return S_OK; }
static HRESULT WINAPI ue_capt(WF *t, void *p, BYTE *ok) { XE *e = xe_of(t->o); XW *w = e ? xe_win(e) : NULL; (void)p; if (!ok) return E_POINTER; *ok = 0; if (w) { w->hold = e; SetCapture(w->v->h); *ok = 1; } return S_OK; }
static WO *g_core;                                           /* what the last thing the pointer did looked like: an event without one of its own takes it from there */
static WO *point_args(XW *w, XE *e, WO *core, const char *cls);
static void drop(XW *w, XE *e) { if (w && w->hold == e) { WO *a = g_core ? point_args(w, e, g_core, WUX "Input.PointerRoutedEventArgs") : xa_args(WUX "Input.PointerRoutedEventArgs", me(e)); w->hold = NULL; if (GetCapture() == w->v->h && !(w->v->keys & (MK_LBUTTON | MK_RBUTTON | MK_MBUTTON))) ReleaseCapture(); if (a) { xa_route(e, "PointerCaptureLost", a); wo_rel(a); } } }
static HRESULT WINAPI ue_rel(WF *t, void *p) { XE *e = xe_of(t->o); (void)p; if (e) drop(xe_win(e), e); return S_OK; }
static HRESULT WINAPI ue_rels(WF *t) { return ue_rel(t, NULL); }
static HRESULT WINAPI ue_trans(WF *t, void *to, void **out)
{
    XE *e = xe_of(t->o), *f = xe_from(to); float x = 0, y = 0, a = 0, b = 0; WO *o; double d;
    if (!out) return E_POINTER;
    *out = NULL; if (!e) return E_FAIL; xe_where(e, &x, &y); if (f) xe_where(f, &a, &b);
    if ((o = wo_new(WUX "Media.TranslateTransform")) == NULL) return E_OUTOFMEMORY;
    d = x - a; wrt_put_d(o, "X", d); d = y - b; wrt_put_d(o, "Y", d);
    { void *q = NULL; HRESULT hr = wo_qi(o, wrt_iid(WUX "Media.IGeneralTransform"), &q); wo_rel(o); *out = q; return hr; }
}
static const WM M_UE[] = { { "get_DesiredSize", (void *)ue_want }, { "get_RenderSize", (void *)ue_size }, { "Measure", (void *)ue_meas }, { "Arrange", (void *)ue_arr }, { "InvalidateMeasure", (void *)ue_inval }, { "InvalidateArrange", (void *)ue_inva }, { "UpdateLayout", (void *)ue_update }, { "CapturePointer", (void *)ue_capt }, { "ReleasePointerCapture", (void *)ue_rel }, { "ReleasePointerCaptures", (void *)ue_rels },
    { "AddHandler", (void *)ue_addh }, { "RemoveHandler", (void *)ue_delh }, { "TransformToVisual", (void *)ue_trans }, { NULL, NULL } };
static HRESULT WINAPI gt_point(WF *t, FPOINT p, FPOINT *out) { if (!out) return E_POINTER; if (!t->o->c || strcmp(NM(t->o->c->name), WUX "Media.TranslateTransform")) return E_NOTIMPL; out->x = p.x + (float)wrt_get_d(t->o, "X", 0); out->y = p.y + (float)wrt_get_d(t->o, "Y", 0); return S_OK; }
static HRESULT WINAPI gt_rect(WF *t, FRECT p, FRECT *out) { if (!out) return E_POINTER; if (!t->o->c || strcmp(NM(t->o->c->name), WUX "Media.TranslateTransform")) return E_NOTIMPL; *out = p; out->x += (float)wrt_get_d(t->o, "X", 0); out->y += (float)wrt_get_d(t->o, "Y", 0); return S_OK; }
static const WM M_GT[] = { { "TransformPoint", (void *)gt_point }, { "TransformBounds", (void *)gt_rect }, { NULL, NULL } };
static int g_bykey;                                           /* the last thing touched was the keyboard */
static HRESULT WINAPI ct_focus(WF *t, int how, BYTE *ok)
{
    XE *e = xe_of(t->o); XW *w = e ? xe_win(e) : NULL; WO *a; XE *was; if (!ok) return E_POINTER; *ok = 0; if (!w || !xe_b(e, "IsEnabled", 1) || !xe_b(e, "IsTabStop", 1)) return S_OK;
    if (w->focus != e) {
        was = w->focus; w->focus = e; if (was && (a = xa_args(WUX "RoutedEventArgs", me(was))) != NULL) { was->focus = 0; wrt_put_i(was->o, "FocusState", 0); xt_looks(was, 1); xa_route(was, "LostFocus", a); wo_rel(a); }
        e->focus = (BYTE)(how == 2 || (how == 3 && g_bykey) ? 2 : 1); wrt_put_i(e->o, "FocusState", how); xt_looks(e, 1); if ((a = xa_args(WUX "RoutedEventArgs", me(e))) != NULL) { xa_route(e, "GotFocus", a); wo_rel(a); } redraw(w);
    }
    *ok = 1; return S_OK;
}
static const WM M_CT[] = { { "Focus", (void *)ct_focus }, { NULL, NULL } };
static HRESULT WINAPI vt_n(WF *t, void *p, int *n) { XE *e = xe_from(p), *k; (void)t; if (!n) return E_POINTER; *n = 0; if (e) for (k = e->kid; k; k = k->next) ++*n; return S_OK; }
static HRESULT WINAPI vt_kid(WF *t, void *p, int n, void **out) { XE *e = xe_from(p), *k; (void)t; if (!out) return E_POINTER; *out = NULL; if (!e) return E_INVALIDARG; for (k = e->kid; k && n > 0; k = k->next) n--; if (!k || n) return WE_BOUNDS; return QI(me(k), wrt_iid(WUX "IDependencyObject"), out); }
static HRESULT WINAPI vt_up(WF *t, void *p, void **out) { XE *e = xe_from(p); (void)t; if (!out) return E_POINTER; *out = NULL; return e && e->up ? QI(me(e->up), wrt_iid(WUX "IDependencyObject"), out) : S_OK; }
static const WM M_VT[] = { { "GetChildrenCount", (void *)vt_n }, { "GetChild", (void *)vt_kid }, { "GetParent", (void *)vt_up }, { NULL, NULL } };

/* ---- Frame and its pages -------------------------------------------------------------------------------------------------------------- */
static WO *nav_args(const char *cls, void *page, void *param, HS type, int mode) { WO *a = xa_args(cls, NULL); TYN y; if (!a) return NULL; y.name = hs_dup(type); y.kind = 2; if (page) wrt_put_o(a, "Content", page); wrt_put_o(a, "Parameter", param); wrt_put(a, "SourcePageType", 'v', &y, 8); wrt_put_i(a, "NavigationMode", mode); return a; }
static void tell_page(void *page, int slot, WO *a) { void *p = NULL; if (page && SUCCEEDED(QI(page, wrt_iid(WUC "IPageOverrides"), &p)) && p) { ((HRESULT (WINAPI *)(void *, void *))VT(p)[slot])(p, wo_def(a)); RELEASE(p); } }
static WO *stack(WO *f, const char *k) { void *x = NULL; if (!wrt_prop(f, k)) xa_get(wo_def(f), NULL, k, &x); if (x) RELEASE(x); return wo_of(wrt_get_o(f, k)); }
static HRESULT go(WO *f, HS type, void *param, int mode, BYTE *ok)             /* mode: 0 a new page, 1 back, 2 forward */
{
    char n[260]; void *page, *old = wrt_get_o(f, "Content"), *q; WO *a, *e, *b; HRESULT hr; XV v; TYN y; int stop; HS was = wrt_get_s(f, "*type");
    if (ok) *ok = 0;
    hs_to_a(type, n, sizeof n); if (!n[0]) return E_INVALIDARG;
    if ((a = nav_args(WUX "Navigation.NavigatingCancelEventArgs", NULL, param, type, mode)) == NULL) return E_OUTOFMEMORY;
    wrt_fire_own(f, "Navigating", wo_def(a)); if (old) tell_page(old, 8, a); stop = wrt_get_i(a, "Cancel", 0); wo_rel(a); if (stop) return S_OK;
    if ((page = xa_make(n)) == NULL) {
        if ((a = nav_args(WUX "Navigation.NavigationFailedEventArgs", NULL, NULL, type, mode)) != NULL) { wrt_put_i(a, "Exception", (int)0x802B000AL); wrt_fire_own(f, "NavigationFailed", wo_def(a)); wo_rel(a); }
        return (HRESULT)0x802B000AL;
    }
    if (old && (b = stack(f, mode == 1 ? "ForwardStack" : "BackStack")) != NULL && (e = xa_args(WUX "Navigation.PageStackEntry", NULL)) != NULL) { y.name = hs_dup(was); y.kind = 2; wrt_put(e, "SourcePageType", 'v', &y, 8); wrt_put_o(e, "Parameter", wrt_get_o(f, "*param")); xa_append(wo_def(b), wo_def(e)); wo_rel(e); if (mode == 0 && (b = wo_of(wrt_get_o(f, "ForwardStack"))) != NULL) wv_clear(b); }
    if (old) ADDREF(old);
    { WO *po = wo_inner(page); if (po) { wrt_put_o(po, "*frame", wo_def(f)); if (mode == 0 && wrt_get_i(po, "NavigationCacheMode", 0)) { } } }
    wrt_put_s(f, "*type", type); wrt_put_o(f, "*param", param); v.k = XK_OBJ; v.v.u = (IUnknown *)page; hr = xa_set(f->outer ? (void *)f->outer : wo_def(f), NULL, "Content", &v);
    a = nav_args(WUX "Navigation.NavigationEventArgs", page, param, type, mode);
    if (a) { if (old) tell_page(old, 6, a); tell_page(page, 7, a); wrt_fire_own(f, "Navigated", wo_def(a)); wo_rel(a); }
    if (old) RELEASE(old); q = page; RELEASE(q); if (ok) *ok = 1;
    return hr;
}
static HRESULT WINAPI fr_nav(WF *t, TYN y, void *param, BYTE *ok) { if (!ok) return E_POINTER; return go(t->o, y.name, param, 0, ok); }
static HRESULT WINAPI fr_nav2(WF *t, TYN y, void *param, void *how, BYTE *ok) { (void)how; return fr_nav(t, y, param, ok); }
static HRESULT along(WO *f, const char *k, int mode) { WO *s = stack(f, k), *e; DWORD n = s ? wv_n(s) : 0; TYN y; HS h; void *p; HRESULT hr; if (!n) return WE_ILLEGAL; e = wo_of(wv_at(s, n - 1)); if (!e || !wrt_get(e, "SourcePageType", &y, 8)) return E_FAIL; h = hs_dup(y.name); if ((p = wrt_get_o(e, "Parameter")) != NULL) ADDREF(p); wv_del(s, n - 1); hr = go(f, h, p, mode, NULL); hs_del(h); if (p) RELEASE(p); return hr; }
static HRESULT WINAPI fr_back(WF *t) { return along(t->o, "BackStack", 1); }
static HRESULT WINAPI fr_fore(WF *t) { return along(t->o, "ForwardStack", 2); }
static HRESULT WINAPI fr_canb(WF *t, BYTE *b) { WO *s = wo_of(wrt_get_o(t->o, "BackStack")); if (!b) return E_POINTER; *b = (BYTE)(s && wv_n(s)); return S_OK; }
static HRESULT WINAPI fr_canf(WF *t, BYTE *b) { WO *s = wo_of(wrt_get_o(t->o, "ForwardStack")); if (!b) return E_POINTER; *b = (BYTE)(s && wv_n(s)); return S_OK; }
static HRESULT WINAPI fr_depth(WF *t, int *n) { WO *s = wo_of(wrt_get_o(t->o, "BackStack")); if (!n) return E_POINTER; *n = s ? (int)wv_n(s) : 0; return S_OK; }
static HRESULT WINAPI fr_type(WF *t, TYN *y) { if (!y) return E_POINTER; y->name = hs_dup(wrt_get_s(t->o, "*type")); y->kind = y->name ? 2 : 0; return S_OK; }
static const WM M_FR[] = { { "Navigate", (void *)fr_nav }, { "GoBack", (void *)fr_back }, { "GoForward", (void *)fr_fore }, { "get_CanGoBack", (void *)fr_canb }, { "get_CanGoForward", (void *)fr_canf }, { "get_BackStackDepth", (void *)fr_depth }, { "get_CurrentSourcePageType", (void *)fr_type }, { "get_SourcePageType", (void *)fr_type }, { NULL, NULL } };
static const WM M_FR2[] = { { "Navigate", (void *)fr_nav2 }, { NULL, NULL } };
static HRESULT WINAPI pg_frame(WF *t, void **out) { void *p = wrt_get_o(t->o, "*frame"); if (!out) return E_POINTER; if ((*out = p) != NULL) ADDREF(p); return S_OK; }
static const WM M_PG[] = { { "get_Frame", (void *)pg_frame }, { NULL, NULL } };

/* ---- SwapChainPanel -------------------------------------------------------------------------------------------------------------------------- */
static HRESULT WINAPI sp_chain(XF *t, IUnknown *chain)       /* ISwapChainPanelNative.SetSwapChain */
{
    typedef int (WINAPI *P)(IUnknown *, HDC, const RECT *, void (__cdecl *)(void *), void *); static P pic; XE *e = xe_of(t->o); HMODULE m;
    if (!e) return E_FAIL;
    if (!pic && (m = LoadLibraryA("REXDX.DLL")) != NULL) pic = (P)GetProcAddress(m, "RexDxgiPicture");
    wrt_put_o(t->o, "*chain", chain); e->swap = chain != NULL; if (chain) { if (!pic || !pic(chain, NULL, NULL, xp_present, e)) { wrt_log("SetSwapChain: not a swap chain of REXDX.DLL's"); return E_INVALIDARG; } wrt_log("a swap chain for a SwapChainPanel of %d x %d", (int)e->w, (int)e->h); }
    xe_dirty(e); redraw(xe_win(e));
    return S_OK;
}
static HRESULT WINAPI sp_handle(XF *t, HANDLE h) { (void)t; (void)h; wrt_once("not there:", "ISwapChainPanelNative2.SetSwapChainHandle"); return E_NOTIMPL; }
/* IWindowPrivate: nobody has written it down, but Microsoft's own programs ask Window for it (islands whose ground is that of the window around them) */
static HRESULT WINAPI wp_iids(XF *t, DWORD *n, void **l) { (void)t; if (!n || !l) return E_POINTER; *n = 0; *l = NULL; return S_OK; }
static HRESULT WINAPI wp_name(XF *t, HS *h) { (void)t; if (!h) return E_POINTER; *h = hs_a(WUX "Window"); return S_OK; }
static HRESULT WINAPI wp_trust(XF *t, int *l) { (void)t; if (!l) return E_POINTER; *l = 0; return S_OK; }
static HRESULT WINAPI wp_get(XF *t, BYTE *b) { if (!b) return E_POINTER; *b = (BYTE)wrt_get_i(t->o, "*transparent", 0); return S_OK; }
static HRESULT WINAPI wp_put(XF *t, BYTE b) { wrt_put_i(t->o, "*transparent", b != 0); return S_OK; }
static void *const V_WPR[] = { (void *)xi_qi, (void *)xi_add, (void *)xi_rel, (void *)wp_iids, (void *)wp_name, (void *)wp_trust, (void *)wp_get, (void *)wp_put };
static void *const V_SP[] = { (void *)xi_qi, (void *)xi_add, (void *)xi_rel, (void *)sp_chain, (void *)sp_handle };
/* CoreIndependentInputSource: the pointer's events on the thread that asked for them */
typedef struct { void *const *v; LONG ref; WO *src, *args; const char *ev; } POST;
static HRESULT WINAPI po_qi(POST *t, const GUID *i, void **o) { (void)i; *o = t; t->ref++; return S_OK; }
static ULONG WINAPI po_add(POST *t) { return (ULONG)rexl_add(&t->ref, 1); }
static ULONG WINAPI po_rel(POST *t) { LONG n = rexl_add(&t->ref, -1); if (!n) { wo_rel(t->src); wo_rel(t->args); wrt_free(t); } return (ULONG)n; }
static HRESULT WINAPI po_run(POST *t) { wrt_fire_own(t->src, t->ev, wo_def(t->args)); return S_OK; }
static void *const V_PO[] = { (void *)po_qi, (void *)po_add, (void *)po_rel, (void *)po_run };
static HRESULT WINAPI sp_input(WF *t, DWORD types, void **out)
{
    CVIEW *v = wc_view(); WO *o; if (!out) return E_POINTER; *out = NULL; if (!v && (v = wc_worker()) == NULL) return E_OUTOFMEMORY;
    if ((o = wo_new("Windows.UI.Core.CoreIndependentInputSource")) == NULL) return E_OUTOFMEMORY;
    o->bag = 1; o->d = v; wrt_put_o(o, "Dispatcher", wo_def(v->disp)); wrt_put_i(o, "IsInputEnabled", 1); wrt_put_i(o, "*types", (int)types); wrt_put_o(t->o, "*input", wo_def(o));
    return wo_out(o, out);
}
static HRESULT WINAPI ci_cursor(WF *t, void *c) { CVIEW *m = wc_main(); WF *f; wrt_put_o(t->o, "PointerCursor", c); if (!m) return S_OK; f = wo_face(m->win, wm_iface("Windows.UI.Core.ICoreWindow")); return ((HRESULT (WINAPI *)(void *, void *))VT(f)[15])(f, c); }
static const WM M_SP[] = { { "CreateCoreIndependentInputSource", (void *)sp_input }, { NULL, NULL } };
static const WM M_CI[] = { { "put_PointerCursor", (void *)ci_cursor }, { NULL, NULL } };
static WO *source_at(XE *e) { return e ? wo_of(wrt_get_o(e->o, "*input")) : NULL; }           /* (what lies on the panel gets its events as usual) */

/* ---- where events come from ---------------------------------------------------------------------------------------------------------------------- */
static WO *point_args(XW *w, XE *e, WO *core, const char *cls)
{
    WO *a = xa_args(cls, me(e)), *p; BYTE one = 1, in; if (!a) return NULL;
    if ((p = xa_args(WUX "Input.Pointer", NULL)) != NULL) { in = (BYTE)((w->v->keys & (MK_LBUTTON | MK_RBUTTON | MK_MBUTTON)) != 0); wrt_put_i(p, "PointerId", 1); wrt_put_i(p, "PointerDeviceType", 2); wrt_put(p, "IsInContact", 'b', &in, 1); wrt_put(p, "IsInRange", 'b', &one, 1); wrt_put_own(a, "Pointer", p); }
    if (core) { wrt_put_i(a, "KeyModifiers", wrt_get_i(core, "KeyModifiers", 0)); wrt_put_o(a, "*pt", wrt_get_o(core, "CurrentPoint")); } wrt_put_i(a, "PointerDeviceType", 2); a->d = w;
    return a;
}
static HRESULT WINAPI pr_point(WF *t, void *to, void **out)
{
    XE *e = xe_from(to); WO *p = wo_of(wrt_get_o(t->o, "*pt")), *q; FPOINT f; float x = 0, y = 0; XW *w = (XW *)t->o->d; if (!out) return E_POINTER; *out = NULL; if (!p || !w) return E_FAIL;
    wrt_get(p, "Position", &f, 8); q = wo_of(wrt_get_o(p, "Properties")); if (e) xe_where(e, &x, &y);
    return wo_out(wc_point((int)(f.x - x), (int)(f.y - y), w->v->keys, q ? wrt_get_i(q, "MouseWheelDelta", 0) : 0, q ? wrt_get_i(q, "IsHorizontalMouseWheel", 0) : 0, q ? wrt_get_i(q, "PointerUpdateKind", 0) : 0), out);
}
static HRESULT WINAPI pr_points(WF *t, void *to, void **out) { void *p = NULL; WO *l; HRESULT hr; if (!out) return E_POINTER; *out = NULL; if (FAILED(hr = pr_point(t, to, &p))) return hr; if ((l = wv_new("Windows.UI.Input.PointerPoint")) == NULL) { RELEASE(p); return E_OUTOFMEMORY; } wv_add(l, &p); RELEASE(p); return wo_out(l, out); }
static HRESULT WINAPI ta_pos(WF *t, void *to, FPOINT *out) { XE *e = xe_from(to); WO *p = wo_of(wrt_get_o(t->o, "*pt")); float x = 0, y = 0; if (!out) return E_POINTER; out->x = out->y = 0; if (p) wrt_get(p, "Position", out, 8); if (e) { xe_where(e, &x, &y); out->x -= x; out->y -= y; } return S_OK; }
static const WM M_PR[] = { { "GetCurrentPoint", (void *)pr_point }, { "GetIntermediatePoints", (void *)pr_points }, { NULL, NULL } };
static const WM M_TA[] = { { "GetPosition", (void *)ta_pos }, { NULL, NULL } };
static int inside(XE *a, XE *e) { for (; e; e = e->up) if (e == a) return 1; return 0; }
static void crossed(XW *w, XE *now, WO *core)                /* PointerExited for those it has left, PointerEntered for those it came to */
{
    XE *e, *was = w->over; WO *a; if (was == now) return;
    w->over = now;
    for (e = was; e && !inside(e, now); e = e->up) { int b = 1; a = point_args(w, e, core, WUX "Input.PointerRoutedEventArgs"); if (a) b = over_(e, 10, a); (void)b; e->hot = 0; xt_looks(e, 1); if (a) { wrt_fire(e->o, "PointerExited", me(e), wo_def(a)); wrt_fire(e->o, "*all.PointerExited", me(e), wo_def(a)); wo_rel(a); } }
    for (e = now; e && !inside(e, was); e = e->up) { int b = 1; a = point_args(w, e, core, WUX "Input.PointerRoutedEventArgs"); if (a) b = over_(e, 6, a); if (b) { e->hot = 1; xt_looks(e, 1); } if (a) { wrt_fire(e->o, "PointerEntered", me(e), wo_def(a)); wrt_fire(e->o, "*all.PointerEntered", me(e), wo_def(a)); wo_rel(a); } }
    redraw(w);
}
static XE *button_of(XE *e) { for (; e; e = e->up) { if (e->type == ET_POPUP) return NULL; if ((e->type >= ET_BUTTON && e->type <= ET_ITEM) || (e->type == ET_ITEMS && wo_is(e->o, WUC "ComboBox"))) return e; } return NULL; }
/* IsChecked or IsOn has another value, by a click or by the program: the events, and the others of a group of radio buttons */
void xe_toggled(XE *e, int sw)
{
    static const char *const EV[] = { "Unchecked", "Checked", "Indeterminate" }; WO *o = e->o, *a; void *r = wrt_get_o(o, "IsChecked"); BYTE b = 0, z = 0; XE *k, *n; int st;
    if (sw) { if (wrt_has(o, "Toggled") && (a = xa_args(WUX "RoutedEventArgs", me(e))) != NULL) { wrt_fire(o, "Toggled", me(e), wo_def(a)); wo_rel(a); } return; }
    if (r) wrt_unbox(r, PT_BOOL, &b); st = r ? b != 0 : 2; if (wrt_get_i(o, "*ck", 0) == st) return; wrt_put_i(o, "*ck", st); wo_ref(o);
    if (st == 1 && e->type == ET_RADIO && e->up) for (k = e->up->kid; k; k = n) { HS g, h; n = k->next; if (k == e || k->type != ET_RADIO || wrt_get_i(k->o, "*ck", 0) == 0) continue; g = wrt_get_s(k->o, "GroupName"); h = wrt_get_s(o, "GroupName"); if ((g || h) && !hs_same(g, h)) continue; wrt_box(PT_BOOL, &z, &r); wrt_put_o(k->o, "IsChecked", r); RELEASE(r); if (k->o->chg) k->o->chg(k->o, "IsChecked"); }
    if (wrt_has(o, EV[st]) && (a = xa_args(WUX "RoutedEventArgs", me(e))) != NULL) { wrt_fire(o, EV[st], me(e), wo_def(a)); wo_rel(a); } wo_rel(o);
}
void xe_click(XE *e)
{
    WO *a, *o = e->o; void *c, *p; BYTE b = 0; int on;
    wo_ref(o);
    if (e->type == ET_ITEMS) { BYTE y = (BYTE)!xe_b(e, "IsDropDownOpen", 0); wrt_put(o, "IsDropDownOpen", 'b', &y, 1); if (o->chg) o->chg(o, "IsDropDownOpen"); wo_rel(o); return; }
    if (e->type == ET_ITEM) { if (!fly_menu(e)) { it_click(e); wo_rel(o); return; } if (wo_is(o, WUC "MenuFlyoutSubItem") || wo_is(o, WUC "MenuFlyoutSeparator")) { wo_rel(o); return; } }
    if (e->type == ET_BUTTON && (dlg_click(e) || it_part(e))) { wo_rel(o); return; }
    if (e->type >= ET_CHECK && e->type <= ET_TOGGLE) {
        void *r = wrt_get_o(o, "IsChecked"); wrt_unbox(r, PT_BOOL, &b); on = e->type == ET_RADIO ? 1 : !b;
        b = (BYTE)on; wrt_box(PT_BOOL, &b, &r); wrt_put_o(o, "IsChecked", r); RELEASE(r); if (o->chg) o->chg(o, "IsChecked");
        if (wo_is(o, WUC "ToggleSwitch")) { wrt_put(o, "IsOn", 'b', &b, 1); if (o->chg) o->chg(o, "IsOn"); }
    }
    if ((a = xa_args(WUX "RoutedEventArgs", me(e))) != NULL) { wrt_fire(o, "Click", me(e), wo_def(a)); wo_rel(a); }
    if (wrt_tracing) { char n[60]; hs_to_a(wrt_get_s(o, "Name"), n, sizeof n); wrt_log("click: %s \"%s\", command %p", o->c ? NM(o->c->name) : "?", n, wrt_get_o(o, "Command")); }
    if ((c = wrt_get_o(o, "Command")) != NULL) { HRESULT hr; p = wrt_get_o(o, "CommandParameter"); b = 0; hr = ((HRESULT (WINAPI *)(void *, void *, BYTE *))VT(c)[8])(c, p, &b); if (wrt_tracing) wrt_log("CanExecute(%s) of the button's command: %08lX %d", p ? "a parameter" : "NULL", hr, b); if (SUCCEEDED(hr) && b) ((HRESULT (WINAPI *)(void *, void *))VT(c)[9])(c, p); }
    if (e->type == ET_BUTTON && (a = wo_inner(wrt_get_o(o, "Flyout"))) != NULL && xe_of(o)) fly_open(a, e, NULL);
    if (wo_is(o, WUC "HyperlinkButton") && (p = wrt_get_o(o, "NavigateUri")) != NULL) wrt_go(p);
    wo_rel(o);
}
static void focus(XE *e) { BYTE ok; WF *f; for (; e; e = e->up) if (wo_is(e->o, WUC "Control") && xe_b(e, "IsTabStop", 1) && xe_b(e, "IsEnabled", 1) && !wo_is(e->o, WUC "UserControl") && !wo_is(e->o, WUC "Frame")) { if ((f = wo_face(e->o, wm_iface(WUC "IControl"))) != NULL) ct_focus(f, g_bykey ? 2 : 1, &ok); return; } }
static int pointer(XW *w, const char *ev, WO *core)
{
    WO *p = wo_of(wrt_get_o(core, "CurrentPoint")), *q, *a; FPOINT f; XE *e, *b; int h = 0, kind; static XE *pressed; static int pk;
    if (!p || !w->root) return 0; if (g_core != core) { wo_ref(core); if (g_core) wo_rel(g_core); g_core = core; }
    wrt_get(p, "Position", &f, 8); q = wo_of(wrt_get_o(p, "Properties")); kind = q ? wrt_get_i(q, "PointerUpdateKind", 0) : 0;
    if (!strcmp(ev, "PointerPressed")) g_bykey = 0;
    e = w->hold ? w->hold : xw_hit(w, f.x, f.y);
    if (!strcmp(ev, "PointerPressed") && !w->hold) { static int eaten; (void)eaten; if (pop_away(w, e) || split_away(w, e)) { redraw(w); return 1; } }
    if ((q = source_at(w->hold ? w->hold : e)) != NULL) {     /* the program reads this panel's pointer itself, on another thread */
        CVIEW *v = (CVIEW *)q->d; POST *o; if (!wrt_has(q, ev)) return 1;
        if ((o = (POST *)wrt_alloc(sizeof *o)) != NULL) { o->v = V_PO; o->ref = 1; o->src = q; wo_ref(q); o->args = core; wo_ref(core); o->ev = keep(ev); wc_post(v, 1, o); po_rel(o); }
        return 1;
    }
    if (!strcmp(ev, "PointerEntered")) { crossed(w, e, core); return 0; }
    if (!strcmp(ev, "PointerExited")) { crossed(w, NULL, core); return 0; }
    if (!strcmp(ev, "PointerCaptureLost")) { if (w->hold) { b = w->hold; w->hold = NULL; b->down = 0; xt_looks(b, 1); if ((a = point_args(w, b, core, WUX "Input.PointerRoutedEventArgs")) != NULL) { xa_route(b, ev, a); wo_rel(a); } } pressed = NULL; return 0; }
    crossed(w, xw_hit(w, f.x, f.y), core);
    if (!e) return 0;
    if (wrt_tracing && strcmp(ev, "PointerMoved")) { XE *t = button_of(e); wrt_log("%s %d,%d kind %d on %s, button %s", ev, (int)f.x, (int)f.y, kind, NM(e->o->c->name), t ? NM(t->o->c->name) : "none"); if (!t && !strcmp(ev, "PointerPressed")) { XE *u; for (u = e; u; u = u->up) { char n[60]; float ux, uy; hs_to_a(wrt_get_s(u->o, "Name"), n, sizeof n); xe_where(u, &ux, &uy); wrt_log("  in %s \"%s\" at %d,%d, %d x %d, kind %d", u->o->c ? NM(u->o->c->name) : "?", n, (int)ux, (int)uy, (int)u->w, (int)u->h, u->type); } } }
    b = w->hold && !strcmp(ev, "PointerReleased") && w->hold->down ? w->hold : button_of(e); g_ndid = 0;
    if (b && b->o->outer && (!strcmp(ev, "PointerReleased") ? b->down : kind == 1 && !strcmp(ev, "PointerPressed")) && (a = point_args(w, e, core, WUX "Input.PointerRoutedEventArgs")) != NULL) {
        if (ev[7] == 'R') { over_(b, 9, a); g_did[g_ndid++] = b->o; }
        else while (b && b->o->outer && xe_b(b, "IsEnabled", 1) && g_ndid < 8) { g_did[g_ndid++] = b->o; if (over_(b, 7, a)) break; b = button_of(b->up); }        /* (one that does not go on to ButtonBase is none at this time: the one around it may be meant) */
        wo_rel(a);
    }
    if (b && !xe_b(b, "IsEnabled", 1)) return 0;
    wo_ref(e->o);
    if (!strcmp(ev, "PointerPressed")) { pressed = e; pk = kind; focus(e); if (e->type == ET_BOX || (e->up && e->up->type == ET_BOX)) xe_changed(e->o, "*caret"); }
    if (b && kind == 1 && !strcmp(ev, "PointerPressed")) { b->down = 1; w->hold = b; xt_looks(b, 1); redraw(w); }
    else if (b && kind == 2 && b->down && !strcmp(ev, "PointerReleased")) { int in = inside(b, xw_hit(w, f.x, f.y)); b->down = 0; if (w->hold == b) w->hold = NULL; xt_looks(b, 1); redraw(w); if (in) xe_click(b); h = 1; }
    if ((a = point_args(w, e, core, WUX "Input.PointerRoutedEventArgs")) != NULL) { if (h || (b && kind == 1)) { BYTE y = 1; wrt_put(a, "Handled", 'b', &y, 1); } h |= xa_route(e, ev, a); wo_rel(a); }
    if (!strcmp(ev, "PointerReleased") && !b && pressed == e && e->type == ET_TEXT) { WO *l = xe_link(e, f.x, f.y), *q; void *u; if (l) { wo_ref(l); if ((q = xa_args(WUX "Documents.HyperlinkClickEventArgs", NULL)) != NULL) { wrt_fire_own(l, "Click", wo_def(q)); wo_rel(q); } if ((u = wrt_get_o(l, "NavigateUri")) != NULL) wrt_go(u); wo_rel(l); } }
    if (!strcmp(ev, "PointerReleased") && pressed && inside(pressed, xw_hit(w, f.x, f.y))) {
        const char *g = pk == 3 ? "RightTapped" : "Tapped"; static DWORD last; static XE *lx; if ((a = point_args(w, e, core, pk == 3 ? WUX "Input.RightTappedRoutedEventArgs" : WUX "Input.TappedRoutedEventArgs")) != NULL) { xa_route(e, g, a); wo_rel(a); }
        if (pk == 1 && lx == e && GetTickCount() - last < GetDoubleClickTime() && (a = point_args(w, e, core, WUX "Input.DoubleTappedRoutedEventArgs")) != NULL) { xa_route(e, "DoubleTapped", a); wo_rel(a); lx = NULL; } else { lx = e; last = GetTickCount(); }
    }
    if (!strcmp(ev, "PointerReleased")) pressed = NULL;
    if (!strcmp(ev, "PointerWheelChanged") && !h) { XE *s; int d = wrt_get_i(wo_of(wrt_get_o(p, "Properties")), "MouseWheelDelta", 0); for (s = e; s; s = s->up) if (s->type == ET_SCROLL && s->my > 0) { s->sy -= d * 0.5f; if (s->sy < 0) s->sy = 0; if (s->sy > s->my) s->sy = s->my; it_more(s); sv_told(s, 0); xe_dirty(s); h = 1; break; } }
    wo_rel(e->o);
    return h;
}
int xe_type(XE *e, int ch, int vk);                          /* wrtxlay.c: a key for a text box; 1: taken */
static XE *next_stop(XE *e, XE *from, int *seen) { XE *k, *r; if (!xe_seen(e)) return NULL; if (*seen && e != from && wo_is(e->o, WUC "Control") && !wo_is(e->o, WUC "UserControl") && !wo_is(e->o, WUC "Frame") && e->type != ET_SCROLL && xe_b(e, "IsTabStop", 1) && xe_b(e, "IsEnabled", 1)) return e; if (e == from) *seen = 1; for (k = e->kid; k; k = k->next) if ((r = next_stop(k, from, seen)) != NULL) return r; return NULL; }
/* FocusManager: who has the keyboard, who would have it next */
static XE *stop_from(XE *root, XE *from, int dir)            /* FocusNavigationDirection: 0 next, 1 previous, 2 up, 3 down, 4 left, 5 right */
{
    XE *k, *last = NULL, *best = NULL; int seen = from == NULL; float x, y, fx = 0, fy = 0; double b = 0; if (!root) return NULL; if (dir == 0) return next_stop(root, from, &seen);
    if (from) { xe_where(from, &fx, &fy); fx += from->w / 2; fy += from->h / 2; }
    for (k = NULL; ; ) { seen = k == NULL; if ((k = next_stop(root, k, &seen)) == NULL) break; if (dir == 1) { if (k == from) return last; last = k; continue; } if (k == from) continue;
        xe_where(k, &x, &y); x += k->w / 2 - fx; y += k->h / 2 - fy; { double along = dir == 2 ? -y : dir == 3 ? y : dir == 4 ? -x : x, off = dir < 4 ? x : y, d; if (along <= 0.5) continue; d = along + 2 * (off < 0 ? -off : off); if (!best || d < b) { best = k; b = d; } } }
    return dir == 1 ? from ? NULL : last : best;
}
void xw_first(XW *w, int last, int restore)                  /* the keyboard comes to this window */
{ XE *e = restore ? w->focus : NULL; if (!e && w->root) e = last ? stop_from(w->root, NULL, 1) : stop_from(w->root, NULL, 0); if (e) { int was = g_bykey; g_bykey = !restore; focus(e); g_bykey = was; } }
static HRESULT WINAPI fman(const WTH *h, DWORD *a)
{
    const char *n = NM(h->m->name); XW *w = xw_here(); XE *e = NULL, *r = w ? w->root : NULL; DWORD *o = a + 1; int c = 0; WT t; while (wm_args(h->m, h->inst, c, &t)) c++;
    if (!strcmp(n, "GetFocusedElement")) { void *p = NULL; o = a + c; if (!*o) return E_POINTER; if (w && w->focus) { p = me(w->focus); ADDREF(p); } *(void **)*o = p; return S_OK; }
    if (!strcmp(n, "TryMoveFocus")) { int d = (int)a[1]; o = a + c; if (!*o) return E_POINTER; e = w ? stop_from(r, w->focus, d) : NULL; if (!e && w && d < 2) e = stop_from(r, NULL, d); *(BYTE *)*o = 0; if (e) { int was = g_bykey; g_bykey = 1; focus(e); g_bykey = was; *(BYTE *)*o = (BYTE)(w->focus == e); } return S_OK; }
    if (!strncmp(n, "Find", 4)) { const char *cls = strstr(n, "FocusableElement") && !strstr(n, "First") && !strstr(n, "Last") ? WUX "IUIElement" : WUX "IDependencyObject"; o = a + (strstr(n, "NextFocusable") && c == 3 ? 6 : c); if (!*o) return E_POINTER; *(void **)*o = NULL;
        if (strstr(n, "First") || strstr(n, "Last")) { XE *q = a[1] ? xe_from((void *)a[1]) : r; e = q ? stop_from(q, NULL, strstr(n, "Last") != NULL) : NULL; } else if (w) e = stop_from(r, w->focus, (int)a[1]); return e ? QI(me(e), wrt_iid(cls), (void **)*o) : S_OK; }
    return WRT_PASS;
}
static const WM M_FMAN[] = { { "*", (void *)fman }, { NULL, NULL } };
static HRESULT WINAPI mh_unload(WF *t, void *o) { (void)t; return xb_unload(o); }
static const WM M_XMH[] = { { "UnloadObject", (void *)mh_unload }, { NULL, NULL } };
static HRESULT WINAPI ue_into(WF *t) { XE *e = xe_of(t->o); if (e) it_into(e); return S_OK; }
static HRESULT WINAPI ue_into2(WF *t, void *opt) { (void)opt; return ue_into(t); }
static const WM M_UE5[] = { { "StartBringIntoView#33", (void *)ue_into }, { "StartBringIntoView#34", (void *)ue_into2 }, { NULL, NULL } };
/* XamlRoot: the window or the island an element is in */
static WO *root_of(XW *w) { if (!w) return NULL; if (!w->xroot && (w->xroot = wo_new(WUX "XamlRoot")) != NULL) w->xroot->d = w; return w->xroot; }
static WO *uictx(XW *w) { if (!w) return NULL; if (!w->uictx) w->uictx = wo_new("Windows.UI.UIContext"); return w->uictx; }
XW *xw_for(WO *o) { WO *r = wo_of(wrt_get_o(o, "XamlRoot")); if (!r) { WO *f = wo_of(wrt_get_o(o, "*fly")); if (f) r = wo_of(wrt_get_o(f, "XamlRoot")); } return r && r->d ? (XW *)r->d : xw_here(); }
static HRESULT WINAPI ue_xroot(WF *t, void **out) { XE *e = xe_of(t->o); WO *r = e ? root_of(xe_win(e)) : NULL; void *p; if (!out) return E_POINTER; *out = NULL; if (r) return wo_give(r, out); if ((p = wrt_get_o(t->o, "XamlRoot")) != NULL) { ADDREF(p); *out = p; } return S_OK; }
static HRESULT WINAPI ue_setxroot(WF *t, void *p) { wrt_put_o(t->o, "XamlRoot", p); return S_OK; }
static HRESULT WINAPI ue_offset(WF *t, float *v) { XE *e = xe_of(t->o); if (!v) return E_POINTER; v[0] = e ? e->x : 0; v[1] = e ? e->y : 0; v[2] = 0; return S_OK; }
static HRESULT WINAPI ue_asize(WF *t, float *v) { XE *e = xe_of(t->o); if (!v) return E_POINTER; v[0] = e ? e->w : 0; v[1] = e ? e->h : 0; return S_OK; }
static HRESULT WINAPI ue_uictx(WF *t, void **out) { XE *e = xe_of(t->o); if (!out) return E_POINTER; *out = NULL; return e ? wo_give(uictx(xe_win(e)), out) : S_OK; }
static const WM M_UE10[] = { { "get_XamlRoot", (void *)ue_xroot }, { "put_XamlRoot", (void *)ue_setxroot }, { "get_ActualOffset", (void *)ue_offset }, { "get_ActualSize", (void *)ue_asize }, { "get_UIContext", (void *)ue_uictx }, { NULL, NULL } };
#define XRW ((XW *)t->o->d)
static HRESULT WINAPI xr_content(WF *t, void **out) { void *p; if (!out) return E_POINTER; *out = NULL; if (XRW && XRW->root && (p = wrt_get_o(XRW->win, "Content")) != NULL) { ADDREF(p); *out = p; } return S_OK; }
static HRESULT WINAPI xr_size(WF *t, FSIZE *s) { if (!s) return E_POINTER; s->w = XRW ? XRW->w : 0; s->h = XRW ? XRW->h : 0; return S_OK; }
static HRESULT WINAPI xr_scale(WF *t, double *d) { (void)t; if (!d) return E_POINTER; *d = 1; return S_OK; }
static HRESULT WINAPI xr_seen(WF *t, BYTE *b) { if (!b) return E_POINTER; *b = (BYTE)(XRW && XRW->v->h && IsWindowVisible(XRW->v->h)); return S_OK; }
static HRESULT WINAPI xr_uictx(WF *t, void **out) { if (!out) return E_POINTER; *out = NULL; return wo_give(uictx(XRW), out); }
static const WM M_XR[] = { { "get_Content", (void *)xr_content }, { "get_Size", (void *)xr_size }, { "get_RasterizationScale", (void *)xr_scale }, { "get_IsHostVisible", (void *)xr_seen }, { "get_UIContext", (void *)xr_uictx }, { NULL, NULL } };
void xw_told(XW *w) { WO *a; if (w && w->xroot && wrt_has(w->xroot, "Changed") && (a = xa_args(WUX "XamlRootChangedEventArgs", NULL)) != NULL) { wrt_fire(w->xroot, "Changed", wo_def(w->xroot), wo_def(a)); wo_rel(a); } }          /* its size, or whether it can be seen */
static int key(XW *w, const char *ev, WO *core)
{
    XE *e = w->focus; WO *a; int vk = wrt_get_i(core, "VirtualKey", 0), h = 0, down = !strcmp(ev, "KeyDown"); DWORD st[5]; memset(st, 0, sizeof st); wrt_get(core, "KeyStatus", st, 12);
    if (!strcmp(ev, "CharacterReceived")) { if (e && e->type == ET_BOX && xe_type(e, wrt_get_i(core, "KeyCode", 0), 0)) { redraw(w); return 1; } return 0; }
    if (!e) e = w->root;
    if (!e) return 0;
    if (down) g_bykey = 1;
    if (down && acc_key(w, w->focus, vk)) { redraw(w); return 1; }
    if ((a = xa_args(WUX "Input.KeyRoutedEventArgs", me(e))) == NULL) return 0;
    wrt_put_i(a, "Key", vk); wrt_put_i(a, "OriginalKey", vk); wrt_put(a, "KeyStatus", 'v', st, 12); h = xa_route(e, ev, a); wo_rel(a);
    if (down && vk == VK_ESCAPE && pop_esc(w)) { redraw(w); return 1; }
    if (h || !w->focus) return h;
    if (down && (e->type == ET_ITEM || e->type == ET_ITEMS) && it_key(e, vk)) { redraw(w); return 1; }
    if (down && e->type == ET_BOX && xe_type(e, 0, vk)) { redraw(w); return 1; }
    if (down && vk == VK_TAB) { int seen = 0; XE *n = next_stop(w->root, e, &seen); if (!n) { seen = 1; n = next_stop(w->root, NULL, &seen); } if (n) focus(n); return 1; }
    if (e->type >= ET_BUTTON && e->type <= ET_TOGGLE && (vk == VK_SPACE || vk == VK_RETURN)) { if (down) { e->down = 1; xt_looks(e, 1); } else if (e->down) { e->down = 0; xt_looks(e, 1); xe_click(e); } redraw(w); return 1; }
    return 0;
}
static int input(CVIEW *v, const char *ev, WO *a) { XW *w = (XW *)v->xw; if (!w) return 0; return !strncmp(ev, "Pointer", 7) ? pointer(w, ev, a) : key(w, ev, a); }

/* ---- what the tables get ---------------------------------------------------------------------------------------------------------------------------- */
static HRESULT x_init(WO *o)                                 /* every object of Windows.UI.Xaml (called for each class it is built on) */
{
    static int seen; if (!seen) { seen = 1; consts(); }
    o->chg = xe_changed;
    if (!o->d && !wo_is(o, WUX "UIElement") && wmap_init(o) != S_OK) wv_init(o);
    return S_OK;
}
static HRESULT ue_init(WO *o) { XE *e; if (o->d) return S_OK; if ((e = (XE *)wrt_alloc(sizeof *e)) == NULL) return E_OUTOFMEMORY; e->o = o; o->d = e; o->fin = (void (*)(WO *))xe_gone; e->type = -1; return S_OK; }
const WI wrt_i_xaml[] = {
    { WUX "IDependencyObject", M_DO, 0 }, { WUX "IDependencyObject2", M_DO2, 0 }, { WUX "IDependencyPropertyStatics", M_DPS, 0 }, { WUX "IDependencyProperty", M_DP, 0 }, { WUX "IPropertyMetadataStatics", M_PM, 0 }, { WUX "IPropertyMetadataFactory", M_PMF, 0 },
    { WUX "IApplicationStatics", M_APS, 0 }, { WUX "IApplication", M_AP, 0 }, { WUX "IApplicationFactory", M_APF, 0 }, { WUX "IApplicationOverrides", M_APO, 0 }, { WUX "IApplicationOverrides2", M_APO, 0 }, { WUX "IWindowStatics", M_WNS, 0 }, { WUX "IWindow", M_WN, 0 }, { WUX "IWindow2", M_WN2, 0 }, { WUX "IResourceDictionary", M_RD, 0 },
    { WUX "IFrameworkElement", M_FE, 0 }, { WUX "IFrameworkElementOverrides", M_FO, 0 }, { WUX "IUIElement", M_UE, 0 }, { WUX "IUIElement5", M_UE5, 0 }, { WUX "IUIElement10", M_UE10, 0 }, { WUX "IXamlRoot", M_XR, 0 }, { WUX "Input.IFocusManagerStatics*", M_FMAN, 1 }, { WUC "IControlOverrides", M_CO, 1 }, { WUX "Markup.IXamlMarkupHelperStatics", M_XMH, 0 }, { WUX "Media.IGeneralTransform", M_GT, 0 }, { WUX "Media.IVisualTreeHelperStatics", M_VT, 0 },
    { WUC "IControl", M_CT, 0 }, { WUC "IFrame", M_FR, 0 }, { WUC "IFrame2", M_FR2, 0 }, { WUC "IPage", M_PG, 0 }, { WUC "IPageOverrides", M_APO, 0 }, { WUC "ISwapChainPanel", M_SP, 0 }, { "Windows.UI.Core.ICorePointerInputSource", M_CI, 0 },
    { WUX "Input.IPointerRoutedEventArgs", M_PR, 0 }, { WUX "Input.ITappedRoutedEventArgs", M_TA, 0 }, { WUX "Input.IRightTappedRoutedEventArgs", M_TA, 0 }, { WUX "Input.IDoubleTappedRoutedEventArgs", M_TA, 0 },
    { WUX "*", M_ANY, 1 }, { NULL, NULL, 0 } };
const WC wrt_c_xaml[] = { { WUX "UIElement", ue_init, 1 }, { WUX "*", x_init, 1 }, { WUX "Application", app_init, 1 }, { NULL, NULL, 0 } };
#define SPN { 0xF92F19D2, 0x3ADE, 0x45A6, { 0xA2, 0x0C, 0xF6, 0xF1, 0xEA, 0x90, 0x55, 0x4B } }
const WX wrt_x_xaml[] = { { WUX "Window", { 0x06636C29, 0x5A17, 0x458D, { 0x8E, 0xA2, 0x24, 0x22, 0xD9, 0x97, 0xA9, 0x22 } }, V_WPR }, { WUC "SwapChainPanel", SPN, V_SP }, { WUC "SwapChainPanel", { 0xD5A2F60C, 0x37B2, 0x44A2, { 0x93, 0x7B, 0x8D, 0x8E, 0xB9, 0x72, 0x68, 0x21 } }, V_SP }, { WUC "SwapChainBackgroundPanel", { 0x43BEBD4E, 0xADD5, 0x4035, { 0x8F, 0x85, 0x56, 0x08, 0xD0, 0x8E, 0x9D, 0xC9 } }, V_SP }, { NULL } };
