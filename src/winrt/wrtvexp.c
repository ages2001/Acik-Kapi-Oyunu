/*
 * wrtvexp.c - RetroExtender's Windows Runtime: Windows.UI.Composition, values that follow others; shapes
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * An expression ("ColorRGB(_theme.Foreground.W, ...)", "_.Progress") is kept
 * with what it refers to and worked out whenever its value is asked for, so a
 * picture is right each time it is drawn.  An animation whose progress is led
 * by an AnimationController is asked for its value at that progress; all
 * others are at their end at once (wrtvis.c).
 *
 * ShapeVisual: containers and sprites with their matrices, geometries of
 * lines, rectangles, ellipses and paths (the path is read out of the
 * program's Direct2D geometry), filled and stroked in one colour, also a part
 * of a line only (TrimStart, TrimEnd).
 */
#include "wrtxaml.h"
#include "wrtcore.h"
#include <math.h>
#define WUV "Windows.UI.Composition."
#define VT(p) (*(void ***)(p))
#define PI 3.14159265358979

/* ---- animations that are kept with the object --------------------------------------------------- */
static const char *akey(HS name, char *b) { char n[80]; hs_to_a(name, n, sizeof n); wsprintfA(b, "*an.%s", n); return xa_key(NULL, b); }
void vx_start(WO *o, HS name, WO *an)                        /* the animation may be used again for something else: a copy as it is now */
{
    char b[100]; WO *s = an->c ? wo_new(NM(an->c->name)) : NULL; WP *p; if (!s) return;
    for (p = an->p; p; p = p->next) if (strcmp(p->key, "*weak")) wrt_put(s, p->key, p->code, p->size > 16 ? p->v.p : (void *)&p->v, p->size);
    { char n[80]; hs_to_a(name, n, sizeof n); if ((p = wrt_prop(o, n)) != NULL && p->size <= 16) wrt_put(s, "*was", p->code, &p->v, p->size); }        /* (as it stood: what is led by a controller has not arrived at its end) */
    wrt_put_i(o, "*anc", 1); wrt_put_own(o, akey(name, b), s);
}
void vx_stop(WO *o, HS name) { char b[100]; const char *k = akey(name, b); if (wrt_get_o(o, k)) wrt_put_o(o, k, NULL); }
void *vx_ctl(WO *o, HS name)                                 /* the AnimationController of a running animation; no reference */
{ char b[100], n[80]; WP *p; WO *an = wo_of(wrt_get_o(o, akey(name, b))); if (!an) return NULL; if ((p = wrt_prop(an, "*was")) != NULL) { hs_to_a(name, n, sizeof n); wrt_put(o, xa_key(NULL, n), p->code, &p->v, p->size); } if (!wrt_get_o(an, "*ctl")) wrt_put_own(an, "*ctl", wo_new(WUV "AnimationController")); return wrt_get_o(an, "*ctl"); }

/* ---- expressions ----------------------------------------------------------------------------------- */
typedef struct { int n; float v[6]; } EV;                    /* 1 a number (or yes / no), 2 .. 4 a vector or colour (a, r, g, b), 6 a Matrix3x2; 0 nothing */
typedef struct { const char *s; WO *an, *me; int bad, depth; } EX;
static void sum(EX *x, EV *r); static void cond(EX *x, EV *r);
static void sp(EX *x) { while (*x->s == ' ' || *x->s == '\t' || *x->s == '\r' || *x->s == '\n') x->s++; }
static int is(EX *x, const char *t) { int n = lstrlenA(t); sp(x); if (strncmp(x->s, t, n)) return 0; x->s += n; return 1; }
static void one(EV *r, double d) { r->n = 1; r->v[0] = (float)d; }
static void m_mul(const float *a, const float *b, float *o)  /* first a, then b */
{ float r[6]; r[0] = a[0] * b[0] + a[1] * b[2]; r[1] = a[0] * b[1] + a[1] * b[3]; r[2] = a[2] * b[0] + a[3] * b[2]; r[3] = a[2] * b[1] + a[3] * b[3]; r[4] = a[4] * b[0] + a[5] * b[2] + b[4]; r[5] = a[4] * b[1] + a[5] * b[3] + b[5]; memcpy(o, r, 24); }
static void op(EV *a, const EV *b, int c)
{
    int i, n = a->n > b->n ? a->n : b->n; if (c == '*' && a->n == 6 && b->n == 6) { m_mul(a->v, b->v, a->v); return; }
    for (i = n - 1; i >= 0; i--) { float p = a->v[a->n == 1 ? 0 : i], q = b->v[b->n == 1 ? 0 : i], r = 0; switch (c) { case '+': r = p + q; break; case '-': r = p - q; break; case '*': r = p * q; break; case '/': r = q ? p / q : 0; break; case '%': r = q ? (float)fmod(p, q) : 0; break; case 'm': r = p < q ? p : q; break; case 'M': r = p > q ? p : q; break; } a->v[i] = r; } a->n = n;
}
static int part(EV *r, const char *w)                        /* .X, .Y ..., .XY, ._11 */
{
    static const char C[] = "XYZW"; EV q; int i, n = lstrlenA(w); const char *p; if (w[0] == '_' && n == 3 && r->n == 6) { i = (w[1] - '1') * 2 + w[2] - '1'; if (i < 0 || i > 5) return 0; one(r, r->v[i]); return 1; }
    if (n < 1 || n > 4) return 0; q.n = n; for (i = 0; i < n; i++) { if (r->n == 4 && n == 1 && (p = strchr("ARGB", w[0])) != NULL) ; else p = strchr(C, w[i] >= 'a' ? w[i] - 32 : w[i]); if (!p || !*p) return 0; { int k = r->n == 4 && n == 1 && strchr("ARGB", w[0]) ? (int)(strchr("ARGB", w[0]) - "ARGB") : (int)(p - C); if (k < 0 || k >= r->n) return 0; q.v[i] = r->v[k]; } } *r = q; return 1;
}
static void func(EX *x, const char *n, EV *r)
{
    static const char *const G[] = { "Vector2", "Vector3", "Vector4", "ColorRGB", "Matrix3x2" }; EV a[6]; int k = 0, i, j; memset(a, 0, sizeof a);
    if (!is(x, ")")) for (;;) { EV q; cond(x, &q); if (k < 6) a[k++] = q; if (is(x, ",")) continue; if (!is(x, ")")) x->bad = 1; break; }
    if (x->bad) return;
    for (i = 0; i < 5; i++) if (!lstrcmpiA(n, G[i])) { r->n = 0; for (j = 0; j < k; j++) { int m; for (m = 0; m < a[j].n && r->n < 6; m++) r->v[r->n++] = a[j].v[m]; } if (r->n == 1 && i < 3) { r->v[1] = r->v[2] = r->v[3] = r->v[0]; r->n = i + 2; } return; }
    if (!lstrcmpiA(n, "Lerp") || !lstrcmpiA(n, "ColorLerp") || !lstrcmpiA(n, "ColorLerpRGB")) { EV d = a[1]; op(&d, &a[0], '-'); op(&d, &a[2], '*'); *r = a[0]; op(r, &d, '+'); return; }
    if (!lstrcmpiA(n, "Clamp")) { *r = a[0]; op(r, &a[1], 'M'); op(r, &a[2], 'm'); return; } if (!lstrcmpiA(n, "Min")) { *r = a[0]; op(r, &a[1], 'm'); return; } if (!lstrcmpiA(n, "Max")) { *r = a[0]; op(r, &a[1], 'M'); return; } if (!lstrcmpiA(n, "Mod")) { *r = a[0]; op(r, &a[1], '%'); return; }
    if (!lstrcmpiA(n, "Matrix3x2.CreateTranslation") || !lstrcmpiA(n, "Matrix3x2.CreateFromTranslation")) { r->n = 6; r->v[0] = r->v[3] = 1; r->v[1] = r->v[2] = 0; r->v[4] = a[0].v[0]; r->v[5] = a[0].v[1]; return; }
    if (!lstrcmpiA(n, "Matrix3x2.CreateScale") || !lstrcmpiA(n, "Matrix3x2.CreateFromScale")) { r->n = 6; r->v[0] = a[0].v[0]; r->v[3] = a[0].n > 1 ? a[0].v[1] : a[0].v[0]; r->v[1] = r->v[2] = 0; r->v[4] = a[1].v[0] * (1 - r->v[0]); r->v[5] = a[1].v[1] * (1 - r->v[3]); return; }
    if (!lstrcmpiA(n, "Matrix3x2.CreateRotation")) { double t = a[0].v[0]; r->n = 6; r->v[0] = r->v[3] = (float)cos(t); r->v[1] = (float)sin(t); r->v[2] = -r->v[1]; r->v[4] = r->v[5] = 0; return; }
    if (!lstrcmpiA(n, "Length")) { double t = 0; for (i = 0; i < a[0].n; i++) t += (double)a[0].v[i] * a[0].v[i]; one(r, sqrt(t)); return; } if (!lstrcmpiA(n, "Pow")) { one(r, a[0].v[0] > 0 ? pow(a[0].v[0], a[1].v[0]) : 0); return; }
    *r = a[0];
#define EACH(name, f) if (!lstrcmpiA(n, name)) { for (i = 0; i < r->n; i++) { double t = r->v[i]; r->v[i] = (float)(f); } return; }
    EACH("Abs", fabs(t)) EACH("Sqrt", t > 0 ? sqrt(t) : 0) EACH("Sin", sin(t)) EACH("Cos", cos(t)) EACH("Tan", tan(t)) EACH("Floor", floor(t)) EACH("Ceil", ceil(t)) EACH("Round", floor(t + 0.5)) EACH("Square", t * t) EACH("ToRadians", t * PI / 180) EACH("ToDegrees", t * 180 / PI)
    x->bad = 1;
}
static void word(EX *x, EV *r)                               /* a name with its dots: a parameter, a property of what one refers to, a function */
{
    char n[160], b[180], *p, *q; int k = 0; WO *o; WP *w; while (((*x->s | 32) >= 'a' && (*x->s | 32) <= 'z') || (*x->s >= '0' && *x->s <= '9') || *x->s == '_' || *x->s == '.' || *x->s == '$') { if (k < 158) n[k++] = *x->s; x->s++; } n[k] = 0;
    if (!k) { x->bad = 1; return; } if (is(x, "(")) { func(x, n, r); return; }
    if (!lstrcmpiA(n, "true")) { one(r, 1); return; } if (!lstrcmpiA(n, "false")) { one(r, 0); return; } if (!lstrcmpiA(n, "Pi")) { one(r, PI); return; }
    if ((p = strchr(n, '.')) != NULL) *p++ = 0; wsprintfA(b, "par.%s", n);
    if ((w = wrt_prop(x->an, b)) != NULL && w->code != 'o') { r->n = w->size / 4; if (r->n > 6) { x->bad = 1; return; } memcpy(r->v, w->size > 16 ? w->v.p : (void *)&w->v, r->n * 4); if (p && !part(r, p)) x->bad = 1; return; }
    if (!strcmp(n, "this")) { o = x->me; if (p && !strncmp(p, "Target.", 7)) p += 7; else if (p && (!strcmp(p, "StartingValue") || !strcmp(p, "CurrentValue") || !strcmp(p, "FinalValue"))) { one(r, 0); return; } } else o = wo_inner(wrt_get_o(x->an, b));
    if (!o || !p) { x->bad = 1; return; } if (!strncmp(p, "Properties.", 11)) p += 11;
    if ((q = strchr(p, '.')) != NULL) *q++ = 0; r->n = vx_val(o, p, r->v, x->depth + 1); if (!r->n) one(r, 0); else if (q && !part(r, q)) x->bad = 1;
}
static void prim(EX *x, EV *r)
{
    r->n = 0; sp(x); if (x->bad || x->depth > 14) { x->bad = 1; return; }
    if (is(x, "-")) { EV z; prim(x, r); one(&z, -1); op(r, &z, '*'); return; } if (*x->s == '!' && x->s[1] != '=') { x->s++; prim(x, r); one(r, !r->v[0]); return; }
    if (is(x, "(")) { cond(x, r); if (!is(x, ")")) x->bad = 1; if (*x->s == '.') { char w[8]; int k = 0; x->s++; while (((*x->s | 32) >= 'a' && (*x->s | 32) <= 'z') || *x->s == '_' || (*x->s >= '0' && *x->s <= '9')) { if (k < 7) w[k++] = *x->s; x->s++; } w[k] = 0; if (!part(r, w)) x->bad = 1; } return; }
    if ((*x->s >= '0' && *x->s <= '9') || *x->s == '.') { char n[40]; int k = 0; while (k < 38 && ((*x->s >= '0' && *x->s <= '9') || *x->s == '.' || ((*x->s | 32) == 'e' && ((x->s[1] >= '0' && x->s[1] <= '9') || x->s[1] == '-' || x->s[1] == '+')) || ((*x->s == '-' || *x->s == '+') && k && (n[k - 1] | 32) == 'e'))) n[k++] = *x->s++; n[k] = 0; one(r, atof(n)); if ((*x->s | 32) == 'f') x->s++; return; }
    word(x, r);
}
static void mul(EX *x, EV *r) { EV b; int c; prim(x, r); for (;;) { sp(x); c = *x->s; if ((c != '*' && c != '/' && c != '%') || x->bad) return; x->s++; prim(x, &b); op(r, &b, c); } }
static void sum(EX *x, EV *r) { EV b; int c; mul(x, r); for (;;) { sp(x); c = *x->s; if ((c != '+' && c != '-') || x->bad) return; x->s++; mul(x, &b); op(r, &b, c); } }
static void cmp(EX *x, EV *r)
{
    EV b; float p; sum(x, r); p = r->v[0]; if (x->bad) return;
    if (is(x, "<=")) { sum(x, &b); one(r, p <= b.v[0]); } else if (is(x, ">=")) { sum(x, &b); one(r, p >= b.v[0]); } else if (is(x, "==")) { sum(x, &b); one(r, p == b.v[0]); } else if (is(x, "!=")) { sum(x, &b); one(r, p != b.v[0]); } else if (is(x, "<")) { sum(x, &b); one(r, p < b.v[0]); } else if (is(x, ">")) { sum(x, &b); one(r, p > b.v[0]); }
}
static void both(EX *x, EV *r) { EV b; cmp(x, r); while (!x->bad) { if (is(x, "&&")) { cmp(x, &b); one(r, r->v[0] && b.v[0]); } else if (is(x, "||")) { both(x, &b); one(r, r->v[0] || b.v[0]); } else return; } }
static void cond(EX *x, EV *r) { EV a, b; both(x, r); if (x->bad || !is(x, "?")) return; cond(x, &a); if (!is(x, ":")) { x->bad = 1; return; } cond(x, &b); *r = r->v[0] ? a : b; }
static int eval(WO *an, WO *me, float *v, int depth)
{
    UINT n, i; const WCHAR *w = hs_raw(wrt_get_s(an, "Expression"), &n); char *t; EX x; EV r; if (!w || !n || (t = (char *)wrt_alloc(n + 1)) == NULL) return 0;
    for (i = 0; i < n; i++) t[i] = (char)w[i]; memset(&x, 0, sizeof x); memset(&r, 0, sizeof r); x.s = t; x.an = an; x.me = me; x.depth = depth; cond(&x, &r); sp(&x); if (*x.s) x.bad = 1;
    if (x.bad) { wrt_once("an expression that is not understood:", t); r.n = 0; } wrt_free(t); if (r.n) memcpy(v, r.v, r.n * 4); return r.n;
}
static float ease(WO *f, float u)                            /* how far on between two key frames: 0 .. 1 */
{
    float p[2], q[2]; double lo = 0, hi = 1, s = u, x; int i; if (!f) return u; if (wo_is(f, WUV "StepEasingFunction")) return 0; if (!wrt_get(f, "ControlPoint1", p, 8) || !wrt_get(f, "ControlPoint2", q, 8)) return u;
    for (i = 0; i < 24; i++) { s = (lo + hi) / 2; x = 3 * (1 - s) * (1 - s) * s * p[0] + 3 * (1 - s) * s * s * q[0] + s * s * s; if (x < u) lo = s; else hi = s; } return (float)(3 * (1 - s) * (1 - s) * s * p[1] + 3 * (1 - s) * s * s * q[1] + s * s * s);
}
static int sample(WO *an, float t, float *v)                 /* the value between two key frames */
{
    int n = wrt_get_i(an, "*kn", 0), i, k = 0, yes = wo_is(an, WUV "BooleanKeyFrameAnimation"); char b[20]; float a[5], c[5]; WP *p; int have = 0; for (i = 0; i < n; i++) { wsprintfA(b, "*kf.%d", i); if ((p = wrt_prop(an, b)) == NULL) break; memcpy(c, p->size > 16 ? p->v.p : (void *)&p->v, p->size); k = p->size / 4 - 1; if (yes && c[0] > t) { if (have) v[0] = a[1]; return have; } if (c[0] >= t) { if (have && c[0] > a[0] && t < c[0]) { float u; int j; wsprintfA(b, "*ke.%d", i); u = ease(wo_of(wrt_get_o(an, b)), (t - a[0]) / (c[0] - a[0])); for (j = 1; j <= k; j++) c[j] = a[j] + (c[j] - a[j]) * u; } memcpy(v, c + 1, k * 4); return k; } memcpy(a, c, sizeof a); have = 1; }
    if (have) memcpy(v, a + 1, k * 4); return have ? k : 0;
}
static int plain(WP *p, const char *name, float *v)
{
    const BYTE *b; int i, k = lstrlenA(name); if (!p) return 0; b = p->size > 16 ? (BYTE *)p->v.p : (BYTE *)&p->v; if (p->code == 'd') { v[0] = (float)p->v.g; return 1; } if (p->code == 'i' || p->code == 'b') { v[0] = (float)(int)p->v.d[0]; return 1; } if (p->code != 'f' && p->code != 'v') return 0;
    if (p->size == 4 && k >= 5 && !strcmp(name + k - 5, "Color")) { for (i = 0; i < 4; i++) v[i] = b[i]; return 4; } k = p->size / 4; if (k > 6) return 0; memcpy(v, b, k * 4); return k;
}
int vx_val(WO *o, const char *name, float *v, int depth)
{
    char b[120]; WO *an, *q; int n = 0, i; float t[6]; if (!o || depth > 14) return 0;
    if (wrt_get_i(o, "*anc", 0)) {
        wsprintfA(b, "*an.%.80s", name);
        if ((an = wo_of(wrt_get_o(o, b))) != NULL) { if (wrt_get_s(an, "Expression")) n = eval(an, o, v, depth + 1); else if ((q = wo_of(wrt_get_o(an, "*ctl"))) != NULL) { t[0] = 0; vx_val(q, "Progress", t, depth + 1); n = sample(an, t[0], v); } if (n) return n; }
    }
    wsprintfA(b, "ps.%.80s", name); n = plain(wrt_prop(o, b), name, v); if (!n) n = plain(wrt_prop(o, name), name, v); if (!n && (q = wo_of(wrt_get_o(o, "Properties"))) != NULL && q != o) n = vx_val(q, name, v, depth + 1);
    if (n > 1 && n < 5 && wrt_get_i(o, "*anc", 0) && !strchr(name, '.')) for (i = 0; i < n; i++) { wsprintfA(b, "*an.%.80s.%c", name, "XYZW"[i]); if (wrt_get_o(o, b)) { wsprintfA(b, "%.80s.%c", name, "XYZW"[i]); if (vx_val(o, b, t, depth + 1) == 1) v[i] = t[0]; } }
    return n;
}

/* ---- shapes --------------------------------------------------------------------------------------------- */
static float num(WO *o, const char *k, double def) { float v[6]; return vx_val(o, k, v, 0) ? v[0] : (float)def; }
static void vec(WO *o, const char *k, float *v, int n, double def) { float t[6]; int i, m = vx_val(o, k, t, 0); for (i = 0; i < n; i++) v[i] = i < m ? t[i] : (float)def; }
static void local(WO *o, const float *size, float *m)        /* what an object's own place, size and turn make of the matrix above it */
{
    float t[6], c[2], s[2], q[2], a; double r; WP *p; if (vx_val(o, "TransformMatrix", t, 0) == 6) m_mul(t, m, m);
    else if ((p = wrt_prop(o, "TransformMatrix")) != NULL && p->size == 64) { const float *f = (const float *)p->v.p; t[0] = f[0]; t[1] = f[1]; t[2] = f[4]; t[3] = f[5]; t[4] = f[12]; t[5] = f[13]; m_mul(t, m, m); }
    vec(o, "CenterPoint", c, 2, 0); vec(o, "Scale", s, 2, 1); vec(o, "Offset", q, 2, 0); a = num(o, "RotationAngleInDegrees", 0); r = a ? a * PI / 180 : num(o, "RotationAngle", 0);
    if (size) { float n[2]; vec(o, "AnchorPoint", n, 2, 0); q[0] -= n[0] * size[0]; q[1] -= n[1] * size[1]; }
    { float cs = (float)cos(r), sn = (float)sin(r), l[6]; l[0] = s[0] * cs; l[1] = s[0] * sn; l[2] = -s[1] * sn; l[3] = s[1] * cs; l[4] = q[0] + c[0] - c[0] * l[0] - c[1] * l[2]; l[5] = q[1] + c[1] - c[0] * l[1] - c[1] * l[3]; m_mul(l, m, m); }
}
static int colour(WO *b, float op, DWORD *c)                 /* a brush: AARRGGBB; of a gradient the first of its colours */
{
    float v[6]; int i; WO *l; if (!b) return 0; if ((l = wo_of(wrt_get_o(b, "ColorStops"))) != NULL && wv_n(l)) b = wo_of(wv_at(l, 0)); if (!b || vx_val(b, "Color", v, 0) != 4) return 0; *c = 0;
    if (op > 1) op = 1; v[0] *= op; for (i = 0; i < 4; i++) { int k = (int)(v[i] + 0.5f); if (k < 0) k = 0; if (k > 255) k = 255; *c = *c << 8 | (DWORD)k; } return *c >> 24 > 3;
}
static COLORREF on(DWORD c, COLORREF u) { int a = (int)(c >> 24), k = 255 - a; return RGB(((c >> 16 & 255) * a + GetRValue(u) * k) / 255, ((c >> 8 & 255) * a + GetGValue(u) * k) / 255, ((c & 255) * a + GetBValue(u) * k) / 255); }
/* the program's Direct2D geometry pours its lines in here */
typedef struct { void *const *v; GEO *g; } SINK;
static HRESULT WINAPI k_qi(SINK *s, const GUID *i, void **o) { (void)i; if (!o) return E_POINTER; *o = s; return S_OK; }
static ULONG WINAPI k_ref(SINK *s) { (void)s; return 1; }
static void WINAPI k_int(SINK *s, int m) { (void)s; (void)m; }
static void WINAPI k_begin(SINK *s, float x, float y, int how) { (void)how; xg_add(s->g, x, y, 0); }
static void WINAPI k_lines(SINK *s, const float *p, UINT n) { for (; n; n--, p += 2) xg_add(s->g, p[0], p[1], 1); }
static void WINAPI k_curves(SINK *s, const float *p, UINT n) { for (n *= 3; n; n--, p += 2) xg_add(s->g, p[0], p[1], 2); }
static void WINAPI k_end(SINK *s, int how) { if (how && s->g->n) s->g->t[s->g->n - 1] |= 8; }
static HRESULT WINAPI k_close(SINK *s) { (void)s; return S_OK; }
static void *const V_K[] = { (void *)k_qi, (void *)k_ref, (void *)k_ref, (void *)k_int, (void *)k_int, (void *)k_begin, (void *)k_lines, (void *)k_curves, (void *)k_end, (void *)k_close };
static const GUID I_G2DI = { 0x0657AF73, 0x53FD, 0x47CF, { 0x84, 0xFF, 0xC8, 0x49, 0x2D, 0x2A, 0x80, 0xA3 } };         /* IGeometrySource2DInterop */
static void path(GEO *g, WO *p)
{
    IUnknown *s = p ? (IUnknown *)wrt_get_o(p, "*src") : NULL, *i = NULL, *d = NULL; SINK k; static const float one6[6] = { 1, 0, 0, 1, 0, 0 }; if (!s || FAILED(QI(s, &I_G2DI, (void **)&i)) || !i) return;
    if (SUCCEEDED(((HRESULT (WINAPI *)(void *, void **))VT(i)[3])(i, (void **)&d)) && d) { k.v = V_K; k.g = g; ((HRESULT (WINAPI *)(void *, int, const float *, float, void *))VT(d)[9])(d, 0, one6, 0.25f, &k); RELEASE(d); } RELEASE(i);
}
static void oval(GEO *g, double x, double y, double rx, double ry) { xg_add(g, (float)(x - rx), (float)y, 0); xg_arc(g, x - rx, y, rx, ry, 0, 0, 1, x + rx, y); xg_arc(g, x + rx, y, rx, ry, 0, 0, 1, x - rx, y); if (g->n) g->t[g->n - 1] |= 8; }
static void geometry(GEO *g, WO *q)
{
    float a[2], b[2], c[2]; if (!q) return;
    if (wo_is(q, WUV "CompositionPathGeometry")) path(g, wo_of(wrt_get_o(q, "Path")));
    else if (wo_is(q, WUV "CompositionEllipseGeometry")) { vec(q, "Center", a, 2, 0); vec(q, "Radius", b, 2, 0); oval(g, a[0], a[1], b[0], b[1]); }
    else if (wo_is(q, WUV "CompositionLineGeometry")) { vec(q, "Start", a, 2, 0); vec(q, "End", b, 2, 0); xg_add(g, a[0], a[1], 0); xg_add(g, b[0], b[1], 1); }
    else { vec(q, "Offset", a, 2, 0); vec(q, "Size", b, 2, 0); vec(q, "CornerRadius", c, 2, 0); if (c[0] > b[0] / 2) c[0] = b[0] / 2; if (c[1] > b[1] / 2) c[1] = b[1] / 2; b[0] += a[0]; b[1] += a[1];
        if (c[0] > 0 && c[1] > 0) { xg_add(g, a[0] + c[0], a[1], 0); xg_add(g, b[0] - c[0], a[1], 1); xg_arc(g, b[0] - c[0], a[1], c[0], c[1], 0, 0, 1, b[0], a[1] + c[1]); xg_add(g, b[0], b[1] - c[1], 1); xg_arc(g, b[0], b[1] - c[1], c[0], c[1], 0, 0, 1, b[0] - c[0], b[1]); xg_add(g, a[0] + c[0], b[1], 1); xg_arc(g, a[0] + c[0], b[1], c[0], c[1], 0, 0, 1, a[0], b[1] - c[1]); xg_add(g, a[0], a[1] + c[1], 1); xg_arc(g, a[0], a[1] + c[1], c[0], c[1], 0, 0, 1, a[0] + c[0], a[1]); if (g->n) g->t[g->n - 1] |= 8; }
        else { xg_add(g, a[0], a[1], 0); xg_add(g, b[0], a[1], 1); xg_add(g, b[0], b[1], 1); xg_add(g, a[0], b[1], 9); } }
}
static void lines(const GEO *g, GEO *o)                      /* curves as short lines */
{
    int i, k; for (i = 0; i < g->n; i++) { int t = g->t[i] & 7; const float *p = g->p + 2 * i; if (t != 2) { xg_add(o, p[0], p[1], t); k = i; } else { for (k = 1; k <= 12; k++) { float u = k / 12.0f, w = 1 - u, a = w * w * w, b = 3 * w * w * u, c = 3 * w * u * u, d = u * u * u; xg_add(o, a * p[-2] + b * p[0] + c * p[2] + d * p[4], a * p[-1] + b * p[1] + c * p[3] + d * p[5], 1); } i += 2; k = i; }
        if (g->t[k] & 8) { int f = o->n - 1; while (f > 0 && (o->t[f] & 7)) f--; xg_add(o, o->p[2 * f], o->p[2 * f + 1], 1); } }
}
static void trim(GEO *g, double a, double b, double off)     /* only from a to b of its length */
{
    GEO l, o; double all = 0, at = 0, d; int i, pass; if (a <= 0 && b >= 1) return; memset(&l, 0, sizeof l); memset(&o, 0, sizeof o); lines(g, &l);
    for (i = 1; i < l.n; i++) if (l.t[i] & 7) all += sqrt((l.p[2 * i] - l.p[2 * i - 2]) * (l.p[2 * i] - l.p[2 * i - 2]) + (l.p[2 * i + 1] - l.p[2 * i - 1]) * (l.p[2 * i + 1] - l.p[2 * i - 1]));
    if (b > a) for (off -= floor(off), a = (a + off) * all, b = (b + off) * all, pass = 0; pass < 2; pass++) for (at = pass * all, i = 1; i < l.n; i++) if (l.t[i] & 7) {
        float x = l.p[2 * i - 2], y = l.p[2 * i - 1], X = l.p[2 * i], Y = l.p[2 * i + 1]; double u, w; d = sqrt((X - x) * (X - x) + (Y - y) * (Y - y)); u = at > a ? at : a; w = at + d < b ? at + d : b;
        if (d > 0 && w > u) { float q = (float)((u - at) / d), r = (float)((w - at) / d); if (!o.n || q > 0 || o.p[2 * o.n - 2] != x || o.p[2 * o.n - 1] != y) xg_add(&o, x + (X - x) * q, y + (Y - y) * q, 0); xg_add(&o, x + (X - x) * r, y + (Y - y) * r, 1); } at += d; }
    xg_free(&l); xg_free(g); *g = o;
}
static void shape(HDC dc, WO *s, const float *up, COLORREF under, float op, int depth)
{
    float m[6]; WO *l, *q; DWORD i, c; if (!s || depth > 20) return; memcpy(m, up, 24); local(s, NULL, m);
    if ((l = wo_of(wrt_get_o(s, "Shapes"))) != NULL) for (i = 0; i < wv_n(l); i++) shape(dc, wo_of(wv_at(l, i)), m, under, op, depth + 1);
    if ((q = wo_of(wrt_get_o(s, "Geometry"))) != NULL) {
        GEO g; HBRUSH b = NULL; HPEN p = NULL; float t = num(s, "StrokeThickness", 1), z = (float)sqrt(fabs(m[0] * m[3] - m[1] * m[2])); memset(&g, 0, sizeof g);
        if (colour(wo_of(wrt_get_o(s, "FillBrush")), op, &c)) b = CreateSolidBrush(on(c, under)); if (t > 0 && colour(wo_of(wrt_get_o(s, "StrokeBrush")), op, &c)) { int w = (int)((wrt_get_i(s, "IsStrokeNonScaling", 0) ? t : t * z) + 0.5f); p = CreatePen(PS_SOLID, w > 1 ? w : 1, on(c, under)); }
        if ((b || p) && z > 0) { geometry(&g, q); trim(&g, num(q, "TrimStart", 0), num(q, "TrimEnd", 1), num(q, "TrimOffset", 0)); xg_pen = wrt_get_i(s, "IsStrokeNonScaling", 0) ? t : t * z; xg_draw(dc, &g, m, b, p, 1); xg_pen = 0; xg_free(&g); } if (b) DeleteObject(b); if (p) DeleteObject(p);
    }
}
static void visual(HDC dc, WO *v, const float *up, COLORREF under, float op, int depth)
{
    float m[6], z[2]; WO *b, *l; DWORD i, c; if (!v || depth > 20 || num(v, "IsVisible", 1) == 0) return; op *= num(v, "Opacity", 1); if (op < 0.02f) return; memcpy(m, up, 24); vec(v, "Size", z, 2, 0); local(v, z, m);
    if ((b = wo_of(wrt_get_o(v, "Brush"))) != NULL && colour(b, op, &c)) { GEO g; HBRUSH h = CreateSolidBrush(on(c, under)); memset(&g, 0, sizeof g); if (h) { xg_add(&g, 0, 0, 0); xg_add(&g, z[0], 0, 1); xg_add(&g, z[0], z[1], 1); xg_add(&g, 0, z[1], 9); xg_draw(dc, &g, m, h, NULL, 0); DeleteObject(h); xg_free(&g); if (c >> 24 == 255) under = on(c, under); } }
    if ((l = wo_of(wrt_get_o(v, "Shapes"))) != NULL && wv_n(l)) {
        WO *w = wo_of(wrt_get_o(v, "ViewBox")); float s[6]; int saved = SaveDC(dc); memcpy(s, m, 24);
        if (z[0] > 0 && z[1] > 0 && !m[1] && !m[2]) IntersectClipRect(dc, (int)floor(m[4]), (int)floor(m[5]), (int)ceil(m[4] + z[0] * m[0]), (int)ceil(m[5] + z[1] * m[3]));
        if (w) { float a[2], o[2], k[2], q[6]; int how = wrt_get_i(w, "Stretch", 2); vec(w, "Size", a, 2, 0); vec(w, "Offset", o, 2, 0); if (a[0] > 0 && a[1] > 0) { k[0] = z[0] / a[0]; k[1] = z[1] / a[1]; if (how == 0) k[0] = k[1] = 1; else if (how == 2) k[0] = k[1] = k[0] < k[1] ? k[0] : k[1]; else if (how == 3) k[0] = k[1] = k[0] > k[1] ? k[0] : k[1];
            q[0] = k[0]; q[3] = k[1]; q[1] = q[2] = 0; q[4] = (z[0] - a[0] * k[0]) * num(w, "HorizontalAlignmentRatio", 0.5) - o[0] * k[0]; q[5] = (z[1] - a[1] * k[1]) * num(w, "VerticalAlignmentRatio", 0.5) - o[1] * k[1]; m_mul(q, s, s); } }
        for (i = 0; i < wv_n(l); i++) shape(dc, wo_of(wv_at(l, i)), s, under, op, 0); RestoreDC(dc, saved);
    }
    if ((l = wo_of(wrt_get_o(v, "Children"))) != NULL && (l = wo_of(wrt_get_o(l, "*list"))) != NULL) for (i = 0; i < wv_n(l); i++) visual(dc, wo_of(wv_at(l, i)), m, under, op, depth + 1);
}
void vx_draw(HDC dc, WO *v, float x, float y, COLORREF under, float z, double op) { float m[6]; m[0] = m[3] = z; m[1] = m[2] = 0; m[4] = x; m[5] = y; visual(dc, v, m, under, (float)op, 0); }
