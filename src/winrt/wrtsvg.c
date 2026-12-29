/*
 * wrtsvg.c - RetroExtender's Windows Runtime: SVG pictures (SvgImageSource)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Read are paths, rectangles, circles, ellipses, lines and polygons, groups,
 * "use", styles (attributes, style="", simple classes), linear and radial
 * gradients and strokes, drawn in the size they are wanted in, with smooth
 * edges.  Not there: texts, filters, masks, clip paths, patterns, pictures in
 * the picture; a group that is partly transparent passes that on to each of
 * its parts.
 */
#include "wrtxaml.h"
#include "wrtcore.h"
#include <math.h>
#define MAXG 160
#define MINF(a, b) ((a) < (b) ? (a) : (b))
#define MAXF(a, b) ((a) > (b) ? (a) : (b))
typedef struct { const char *p, *e; } TX;                    /* a piece of the text */
typedef struct { TX name, in; int open, one; } TAG;          /* in: its attributes; open: <a>, one: <a/> */
typedef struct { TX id; int radial, box, spread, n; float v[5], m[6]; struct { float at; float c[4]; } s[24]; TX of; } GRA;
typedef struct { int kind; float c[4]; const GRA *g; } PAI;  /* 0 nothing, 1 a colour, 2 a gradient */
typedef struct { float m[6]; PAI fill, line; float op, fo, lo, w; int even, cap, join, off; } ST;
typedef struct { const char *txt, *end; GRA *g; int ng; TX css; float *px; int w, h; float *cov; int depth; } SV;

static int sp(int c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
static int is_tx(TX t, const char *s) { int n = lstrlenA(s); return t.e - t.p == n && !memcmp(t.p, s, n); }
static int next(const char **at, const char *end, TAG *t)
{
    const char *p = *at, *q; char in;
    for (;;) {
        while (p < end && *p != '<') p++; if (p >= end) return 0;
        if (end - p > 4 && !memcmp(p, "<!--", 4)) { for (p += 4; p + 3 <= end && memcmp(p, "-->", 3); p++) ; p += 3; continue; }
        if (p + 1 < end && (p[1] == '?' || p[1] == '!')) { while (p < end && *p != '>') p++; continue; } break;
    }
    p++; t->open = 1; t->one = 0; if (p < end && *p == '/') { t->open = 0; p++; } t->name.p = p; while (p < end && !sp(*p) && *p != '>' && *p != '/') p++; t->name.e = p; for (q = t->name.p; q < p; q++) if (*q == ':') t->name.p = q + 1;
    t->in.p = p; for (in = 0; p < end && (in || *p != '>'); p++) if (in) { if (*p == in) in = 0; } else if (*p == '"' || *p == '\'') in = *p; t->in.e = p; if (p > t->in.p && p[-1] == '/') { t->one = 1; t->in.e--; } *at = p < end ? p + 1 : end; return 1;
}
static int attr(TX in, const char *name, TX *v)
{
    const char *p = in.p; int n = lstrlenA(name);
    while (p < in.e) {
        const char *a, *b; char q; while (p < in.e && sp(*p)) p++; a = p; while (p < in.e && *p != '=' && !sp(*p)) p++; b = p; while (p < in.e && sp(*p)) p++; if (p >= in.e || *p != '=') { if (p == a) p++; continue; }
        p++; while (p < in.e && sp(*p)) p++; if (p >= in.e) break; q = *p; if (q != '"' && q != '\'') continue; v->p = ++p; while (p < in.e && *p != q) p++; v->e = p; if (p < in.e) p++; if (b - a == n && !memcmp(a, name, n)) return 1;
    }
    return 0;
}
static int css(TX in, const char *name, TX *v)               /* "a:b;c:d" */
{
    const char *p = in.p; int n = lstrlenA(name);
    while (p < in.e) { const char *a, *b; while (p < in.e && (sp(*p) || *p == ';')) p++; a = p; while (p < in.e && *p != ':' && *p != ';') p++; b = p; while (b > a && sp(b[-1])) b--; if (p >= in.e || *p == ';') continue; p++; while (p < in.e && sp(*p)) p++; v->p = p; while (p < in.e && *p != ';') p++; v->e = p; while (v->e > v->p && sp(v->e[-1])) v->e--; if (b - a == n && !memcmp(a, name, n)) return 1; }
    return 0;
}
static double num(const char **at, const char *end, int *ok)
{
    const char *p = *at; double v = 0, f = 1; int neg = 0, any = 0, x = 0, xn = 0; while (p < end && (sp(*p) || *p == ',')) p++; if (p < end && (*p == '-' || *p == '+')) neg = *p++ == '-';
    while (p < end && *p >= '0' && *p <= '9') { v = v * 10 + *p++ - '0'; any = 1; } if (p < end && *p == '.') { p++; while (p < end && *p >= '0' && *p <= '9') { f /= 10; v += (*p++ - '0') * f; any = 1; } }
    if (any && p + 1 < end && (*p | 32) == 'e' && ((p[1] >= '0' && p[1] <= '9') || ((p[1] == '-' || p[1] == '+') && p + 2 < end && p[2] >= '0' && p[2] <= '9'))) { p++; if (*p == '-' || *p == '+') xn = *p++ == '-'; while (p < end && *p >= '0' && *p <= '9') x = x * 10 + *p++ - '0'; if (x > 60) x = 60; v *= pow(10, xn ? -x : x); }
    if (ok) *ok = any; if (any) *at = p; return neg ? -v : v;
}
static float val(TX in, const char *name, float def)
{ TX t; const char *p; int ok; double v; if (!attr(in, name, &t) && !(attr(in, "style", &t) && css(t, name, &t))) return def; p = t.p; v = num(&p, t.e, &ok); if (!ok) return def; if (p < t.e && *p == '%') v /= 100; return (float)v; }
static void mul(const float *a, const float *b, float *o)    /* first a, then b */
{ float t[6]; t[0] = a[0] * b[0] + a[1] * b[2]; t[1] = a[0] * b[1] + a[1] * b[3]; t[2] = a[2] * b[0] + a[3] * b[2]; t[3] = a[2] * b[1] + a[3] * b[3]; t[4] = a[4] * b[0] + a[5] * b[2] + b[4]; t[5] = a[4] * b[1] + a[5] * b[3] + b[5]; memcpy(o, t, 24); }
static void trans(TX t, float *m)                            /* "translate(..) rotate(..)": the last one is done first */
{
    const char *p = t.p;
    while (p < t.e) {
        const char *a; int n = 0, ok; double v[6]; float q[6]; while (p < t.e && (sp(*p) || *p == ',')) p++; a = p; while (p < t.e && *p != '(') p++; if (p >= t.e) return; p++;
        while (n < 6) { v[n] = num(&p, t.e, &ok); if (!ok) break; n++; } while (p < t.e && *p != ')') p++; if (p < t.e) p++; q[0] = q[3] = 1; q[1] = q[2] = q[4] = q[5] = 0; if (!n) continue;
        if (!memcmp(a, "matrix", 6) && n == 6) { int i; for (i = 0; i < 6; i++) q[i] = (float)v[i]; } else if (!memcmp(a, "trans", 5)) { q[4] = (float)v[0]; q[5] = n > 1 ? (float)v[1] : 0; } else if (!memcmp(a, "scale", 5)) { q[0] = (float)v[0]; q[3] = n > 1 ? (float)v[1] : q[0]; }
        else if (!memcmp(a, "rotate", 6)) { double r = v[0] * 0.017453292519943295, c = cos(r), s = sin(r); q[0] = q[3] = (float)c; q[1] = (float)s; q[2] = (float)-s; if (n > 2) { q[4] = (float)(v[1] - c * v[1] + s * v[2]); q[5] = (float)(v[2] - s * v[1] - c * v[2]); } }
        else if (!memcmp(a, "skewX", 5)) q[2] = (float)tan(v[0] * 0.017453292519943295); else if (!memcmp(a, "skewY", 5)) q[1] = (float)tan(v[0] * 0.017453292519943295);
        mul(q, m, m);
    }
}
static int hex(int c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; }
static int colour(TX t, float *c)
{
    static const struct { const char *n; DWORD v; } N[] = { { "black", 0 }, { "white", 0xFFFFFF }, { "red", 0xFF0000 }, { "green", 0x008000 }, { "blue", 0x0000FF }, { "yellow", 0xFFFF00 }, { "gray", 0x808080 }, { "grey", 0x808080 }, { "silver", 0xC0C0C0 }, { "maroon", 0x800000 }, { "purple", 0x800080 }, { "fuchsia", 0xFF00FF }, { "magenta", 0xFF00FF }, { "lime", 0x00FF00 }, { "olive", 0x808000 }, { "navy", 0x000080 }, { "teal", 0x008080 }, { "aqua", 0x00FFFF }, { "cyan", 0x00FFFF }, { "orange", 0xFFA500 }, { "gold", 0xFFD700 }, { "pink", 0xFFC0CB }, { "brown", 0xA52A2A }, { "lightgray", 0xD3D3D3 }, { "darkgray", 0xA9A9A9 }, { "whitesmoke", 0xF5F5F5 } };
    int i, n = (int)(t.e - t.p); c[3] = 1;
    if (n && *t.p == '#') { int d[8]; for (i = 0; i < n - 1 && i < 8; i++) if ((d[i] = hex(t.p[1 + i])) < 0) return 0; if (n == 4 || n == 5) for (i = 0; i < n - 1; i++) c[i] = d[i] * 17 / 255.0f; else if (n == 7 || n == 9) for (i = 0; i < (n - 1) / 2; i++) c[i] = (d[2 * i] * 16 + d[2 * i + 1]) / 255.0f; else return 0; return 1; }
    if (n > 4 && !memcmp(t.p, "rgb", 3)) { const char *p = t.p; while (p < t.e && *p != '(') p++; if (p < t.e) p++; for (i = 0; i < 4; i++) { int ok; double v = num(&p, t.e, &ok); if (!ok) break; if (p < t.e && *p == '%') { p++; v = i < 3 ? v * 2.55 : v / 100; } c[i] = (float)(i < 3 ? v / 255 : v); } return i >= 3; }
    for (i = 0; i < (int)(sizeof N / sizeof N[0]); i++) if (is_tx(t, N[i].n)) { c[0] = (N[i].v >> 16) / 255.0f; c[1] = (N[i].v >> 8 & 255) / 255.0f; c[2] = (N[i].v & 255) / 255.0f; return 1; }
    c[0] = c[1] = c[2] = 0; return is_tx(t, "currentColor");
}
static const GRA *grad(const SV *s, TX id) { int i; for (i = 0; i < s->ng; i++) if (s->g[i].id.e - s->g[i].id.p == id.e - id.p && !memcmp(s->g[i].id.p, id.p, id.e - id.p)) return &s->g[i]; return NULL; }
static void paint(const SV *s, TX t, PAI *p)
{
    if (is_tx(t, "none") || is_tx(t, "transparent")) { p->kind = 0; return; } if (is_tx(t, "inherit")) return;
    if (t.e - t.p > 5 && !memcmp(t.p, "url(", 4)) { TX id; const char *q = t.p + 4; while (q < t.e && (*q == '\'' || *q == '"' || *q == '#')) q++; id.p = q; while (q < t.e && *q != ')' && *q != '\'' && *q != '"') q++; id.e = q; p->g = grad(s, id); p->kind = p->g && p->g->n ? 2 : 0; if (!p->kind) { TX r; while (q < t.e && *q != ')') q++; r.p = q < t.e ? q + 1 : q; r.e = t.e; while (r.p < r.e && sp(*r.p)) r.p++; if (r.p < r.e && colour(r, p->c)) p->kind = 1; } return; }
    if (colour(t, p->c)) p->kind = 1;
}
static void one(const SV *s, ST *t, const char *k, TX v)
{
    const char *p = v.p;
    if (!strcmp(k, "fill")) paint(s, v, &t->fill); else if (!strcmp(k, "stroke")) paint(s, v, &t->line); else if (!strcmp(k, "opacity")) { double a = num(&p, v.e, NULL); if (p < v.e && *p == '%') a /= 100; t->op *= (float)a; } else if (!strcmp(k, "fill-opacity")) t->fo = (float)num(&p, v.e, NULL); else if (!strcmp(k, "stroke-opacity")) t->lo = (float)num(&p, v.e, NULL);
    else if (!strcmp(k, "stroke-width")) t->w = (float)num(&p, v.e, NULL); else if (!strcmp(k, "fill-rule")) t->even = is_tx(v, "evenodd"); else if (!strcmp(k, "stroke-linecap")) t->cap = is_tx(v, "round") ? 2 : is_tx(v, "square"); else if (!strcmp(k, "stroke-linejoin")) t->join = is_tx(v, "round") ? 2 : is_tx(v, "bevel");
    else if (!strcmp(k, "display")) { if (is_tx(v, "none")) t->off = 1; } else if (!strcmp(k, "visibility")) t->off = is_tx(v, "hidden") || is_tx(v, "collapse");
}
static void style(const SV *s, TX in, ST *t)                 /* what an element says about itself: attributes, then its classes, then style="" */
{
    static const char *const K[] = { "fill", "stroke", "opacity", "fill-opacity", "stroke-opacity", "stroke-width", "fill-rule", "stroke-linecap", "stroke-linejoin", "display", "visibility", NULL }; TX v, st, cl; int i;
    for (i = 0; K[i]; i++) if (attr(in, K[i], &v)) one(s, t, K[i], v);
    if (s->css.p && attr(in, "class", &cl)) { const char *p = cl.p; while (p < cl.e) { const char *a, *q; int n; while (p < cl.e && sp(*p)) p++; a = p; while (p < cl.e && !sp(*p)) p++; n = (int)(p - a); if (n) for (q = s->css.p; q + n < s->css.e; q++) if (*q == '.' && !memcmp(q + 1, a, n) && (sp(q[1 + n]) || q[1 + n] == '{' || q[1 + n] == ',')) { while (q < s->css.e && *q != '{') q++; st.p = q < s->css.e ? q + 1 : q; while (q < s->css.e && *q != '}') q++; st.e = q; for (i = 0; K[i]; i++) if (css(st, K[i], &v)) one(s, t, K[i], v); } } }
    if (attr(in, "style", &st)) for (i = 0; K[i]; i++) if (css(st, K[i], &v)) one(s, t, K[i], v);
    if (attr(in, "transform", &v)) trans(v, t->m);
}

/* ---- the drawing ------------------------------------------------------------------------------------------ */
typedef struct { float x0, y0, x1, y1; } EDG;
typedef struct { EDG *e; int n, cap; } EL;
static void edge(EL *l, float x0, float y0, float x1, float y1)
{ if (l->n >= l->cap) { int c = l->cap * 2 + 256; EDG *e = (EDG *)wrt_alloc(c * sizeof(EDG)); if (!e) return; if (l->n) memcpy(e, l->e, l->n * sizeof(EDG)); wrt_free(l->e); l->e = e; l->cap = c; } l->e[l->n].x0 = x0; l->e[l->n].y0 = y0; l->e[l->n].x1 = x1; l->e[l->n++].y1 = y1; }
static void flat(const GEO *g, const float *m, GEO *o)       /* curves as lines, in the picture's own pixels */
{
    int i; float x = 0, y = 0; for (i = 0; i < g->n; i++) {
        int k = g->t[i] & 3; float a = g->p[2 * i], b = g->p[2 * i + 1], px = a * m[0] + b * m[2] + m[4], py = a * m[1] + b * m[3] + m[5];
        if (k == 2 && i + 2 < g->n) { float c[4]; int j, n; double l; for (j = 0; j < 2; j++) { float u = g->p[2 * (i + 1 + j)], v = g->p[2 * (i + 1 + j) + 1]; c[2 * j] = u * m[0] + v * m[2] + m[4]; c[2 * j + 1] = u * m[1] + v * m[3] + m[5]; } l = fabs(px - x) + fabs(py - y) + fabs(c[0] - px) + fabs(c[1] - py) + fabs(c[2] - c[0]) + fabs(c[3] - c[1]); n = (int)(sqrt(l) * 1.5) + 2; if (n > 80) n = 80;
            for (j = 1; j <= n; j++) { double t = (double)j / n, w = 1 - t; xg_add(o, (float)(w * w * w * x + 3 * w * w * t * px + 3 * w * t * t * c[0] + t * t * t * c[2]), (float)(w * w * w * y + 3 * w * w * t * py + 3 * w * t * t * c[1] + t * t * t * c[3]), j == n ? 1 | (g->t[i + 2] & 8) : 1); } x = c[2]; y = c[3]; i += 2; continue; }
        xg_add(o, px, py, k ? 1 | (g->t[i] & 8) : 0); x = px; y = py;
    }
}
static void fill_of(const GEO *f, EL *l)
{ int i, s = 0; for (i = 0; i < f->n; i++) { if ((f->t[i] & 3) == 0) s = i; else edge(l, f->p[2 * i - 2], f->p[2 * i - 1], f->p[2 * i], f->p[2 * i + 1]); if (i + 1 == f->n || (f->t[i + 1] & 3) == 0) edge(l, f->p[2 * i], f->p[2 * i + 1], f->p[2 * s], f->p[2 * s + 1]); } }
static void poly(EL *l, const float *p, int n) { double a = 0; int i; for (i = 0; i < n; i++) { int j = (i + 1) % n; a += p[2 * i] * p[2 * j + 1] - p[2 * j] * p[2 * i + 1]; } for (i = 0; i < n; i++) { int j = (i + 1) % n; if (a > 0) edge(l, p[2 * i], p[2 * i + 1], p[2 * j], p[2 * j + 1]); else edge(l, p[2 * j], p[2 * j + 1], p[2 * i], p[2 * i + 1]); } }
static void disc(EL *l, float x, float y, float r) { float p[40]; int i, n = r < 2 ? 8 : r < 6 ? 12 : 20; for (i = 0; i < n; i++) { p[2 * i] = x + r * (float)cos(i * 6.2831853 / n); p[2 * i + 1] = y + r * (float)sin(i * 6.2831853 / n); } poly(l, p, n); }
static void stroke_of(const GEO *f, float h, const ST *t, EL *l)
{
    int i, s = 0, e; for (s = 0; s < f->n; s = e) {
        int n, shut; const float *p = f->p + 2 * s; for (e = s + 1; e < f->n && (f->t[e] & 3); e++) ; n = e - s; shut = (f->t[e - 1] & 8) != 0; if (shut && n > 1 && p[0] == p[2 * n - 2] && p[1] == p[2 * n - 1]) n--; if (n == 1) { if (t->cap == 2) disc(l, p[0], p[1], h); continue; }
        for (i = 0; i + (shut ? 0 : 1) < n; i++) {
            const float *a = p + 2 * i, *b = p + 2 * ((i + 1) % n), *c = p + 2 * ((i + 2) % n); float dx = b[0] - a[0], dy = b[1] - a[1], d = (float)sqrt(dx * dx + dy * dy), nx, ny, q[8], ax = 0, ay = 0, bx = 0, by = 0; if (d <= 0) continue; dx /= d; dy /= d; nx = -dy * h; ny = dx * h;
            if (!shut && t->cap == 1) { if (!i) { ax = -dx * h; ay = -dy * h; } if (i == n - 2) { bx = dx * h; by = dy * h; } }
            q[0] = a[0] + ax + nx; q[1] = a[1] + ay + ny; q[2] = b[0] + bx + nx; q[3] = b[1] + by + ny; q[4] = b[0] + bx - nx; q[5] = b[1] + by - ny; q[6] = a[0] + ax - nx; q[7] = a[1] + ay - ny; poly(l, q, 4); if (!shut && t->cap == 2) { if (!i) disc(l, a[0], a[1], h); if (i == n - 2) disc(l, b[0], b[1], h); }
            if (shut || i < n - 2) { float ex = c[0] - b[0], ey = c[1] - b[1], m = (float)sqrt(ex * ex + ey * ey), cr, co, g; if (m <= 0) continue; ex /= m; ey /= m; cr = dx * ey - dy * ex; co = dx * ex + dy * ey; if (fabs(cr) < 1e-4 && co > 0) continue; if (t->join == 2) { disc(l, b[0], b[1], h); continue; } g = cr > 0 ? -1.0f : 1.0f; q[0] = b[0]; q[1] = b[1]; q[2] = b[0] + g * nx; q[3] = b[1] + g * ny; q[6] = b[0] - g * ey * h; q[7] = b[1] + g * ex * h; if (!t->join && 1 + co > 0.125f) { q[4] = b[0] + g * (nx - ey * h) / (1 + co); q[5] = b[1] + g * (ny + ex * h) / (1 + co); poly(l, q, 4); } else { q[4] = q[6]; q[5] = q[7]; poly(l, q, 3); } }
        }
    }
}
static int inv(const float *m, float *o) { float d = m[0] * m[3] - m[1] * m[2], t[6]; if (fabs(d) < 1e-12) return 0; t[0] = m[3] / d; t[1] = -m[1] / d; t[2] = -m[2] / d; t[3] = m[0] / d; t[4] = -(m[4] * t[0] + m[5] * t[2]); t[5] = -(m[4] * t[1] + m[5] * t[3]); memcpy(o, t, 24); return 1; }
static void tint(const PAI *p, const float *v, int x, int y, float *c)          /* the colour at a pixel */
{
    const GRA *g = p->g; float a = x + 0.5f, b = y + 0.5f, u, w, t; int i; if (p->kind == 1) { memcpy(c, p->c, 16); return; }
    u = a * v[0] + b * v[2] + v[4]; w = a * v[1] + b * v[3] + v[5];
    if (g->radial) { float dx = u - g->v[0], dy = w - g->v[1]; t = g->v[2] > 0 ? (float)sqrt(dx * dx + dy * dy) / g->v[2] : 1; } else { float dx = g->v[2] - g->v[0], dy = g->v[3] - g->v[1], l = dx * dx + dy * dy; t = l > 0 ? ((u - g->v[0]) * dx + (w - g->v[1]) * dy) / l : 1; }
    if (g->spread) { t -= (float)floor(g->spread == 1 ? t / 2 : t) * (g->spread == 1 ? 2 : 1); if (g->spread == 1 && t > 1) t = 2 - t; }
    if (t <= g->s[0].at) { memcpy(c, g->s[0].c, 16); return; } for (i = 1; i < g->n; i++) if (t < g->s[i].at) { float f = g->s[i].at - g->s[i - 1].at, k = f > 0 ? (t - g->s[i - 1].at) / f : 1; int j; for (j = 0; j < 4; j++) c[j] = g->s[i - 1].c[j] + (g->s[i].c[j] - g->s[i - 1].c[j]) * k; return; } memcpy(c, g->s[g->n - 1].c, 16);
}
typedef struct { float x; int d; } CR;
static void scan(SV *s, const EL *l, int even, const PAI *p, const float *v, float op)
{
    int y, i, j, k, n, y0 = s->h, y1 = 0; CR *c = (CR *)wrt_alloc((l->n + 1) * sizeof(CR)); if (!c) return;
    for (i = 0; i < l->n; i++) { int a = (int)floor(MINF(l->e[i].y0, l->e[i].y1)), b = (int)ceil(MAXF(l->e[i].y0, l->e[i].y1)); if (a < y0) y0 = a; if (b > y1) y1 = b; } if (y0 < 0) y0 = 0; if (y1 > s->h) y1 = s->h;
    for (y = y0; y < y1; y++) {
        int lo = s->w, hi = 0; memset(s->cov, 0, (s->w + 2) * sizeof(float));
        for (k = 0; k < 5; k++) {
            float at = y + (k + 0.5f) / 5; int w = 0; for (i = n = 0; i < l->n; i++) { const EDG *e = &l->e[i]; if ((e->y0 > at) == (e->y1 > at)) continue; { float x = e->x0 + (e->x1 - e->x0) * (at - e->y0) / (e->y1 - e->y0); for (j = n++; j > 0 && c[j - 1].x > x; j--) c[j] = c[j - 1]; c[j].x = x; c[j].d = e->y1 > e->y0 ? 1 : -1; } }
            for (i = 0; i + 1 < n; i++) { float a = c[i].x, b = c[i + 1].x; int q, z; w += even ? 1 : c[i].d; if (even ? !(w & 1) : !w) continue; if (a < 0) a = 0; if (b > s->w) b = (float)s->w; if (b <= a) continue; q = (int)a; z = (int)b; if (q < lo) lo = q; if (z + 1 > hi) hi = z + 1; if (q == z) s->cov[q] += (b - a) / 5; else { s->cov[q] += (q + 1 - a) / 5; for (j = q + 1; j < z; j++) s->cov[j] += 0.2f; s->cov[z] += (b - z) / 5; } }
        }
        if (hi > s->w) hi = s->w; for (i = lo; i < hi; i++) if (s->cov[i] > 0.002f) { float q[4], a, *o = s->px + ((DWORD)y * s->w + i) * 4; tint(p, v, i, y, q); a = q[3] * op * MINF(s->cov[i], 1); for (j = 0; j < 3; j++) o[j] = q[j] * a + o[j] * (1 - a); o[3] = a + o[3] * (1 - a); }
    }
    wrt_free(c);
}
static void ready(const PAI *p, const ST *t, const GEO *g, float *v)            /* from pixels to where the gradient is described */
{ float m[6]; if (p->kind != 2) return; memcpy(m, p->g->m, 24); if (p->g->box) { float b[6]; b[0] = g->x1 - g->x0; b[1] = b[2] = 0; b[3] = g->y1 - g->y0; b[4] = g->x0; b[5] = g->y0; if (b[0] <= 0) b[0] = 1; if (b[3] <= 0) b[3] = 1; mul(m, b, m); } mul(m, t->m, m); if (!inv(m, v)) { v[0] = v[3] = 1; v[1] = v[2] = v[4] = v[5] = 0; } }
static void shape(SV *s, const ST *t, const GEO *g)
{
    GEO f; EL l; float v[6]; if (!g->n || t->off) return; memset(&f, 0, sizeof f); memset(&l, 0, sizeof l); flat(g, t->m, &f);
    if (t->fill.kind) { fill_of(&f, &l); ready(&t->fill, t, g, v); scan(s, &l, t->even, &t->fill, v, t->op * t->fo); l.n = 0; }
    if (t->line.kind && t->w > 0) { stroke_of(&f, t->w * (float)sqrt(fabs(t->m[0] * t->m[3] - t->m[1] * t->m[2])) / 2, t, &l); ready(&t->line, t, g, v); scan(s, &l, 0, &t->line, v, t->op * t->lo); }
    wrt_free(l.e); xg_free(&f);
}
static void geo(const TAG *t, GEO *g)
{
    TX v; float x, y, w, h, a, b;
    if (is_tx(t->name, "path")) { if (attr(t->in, "d", &v)) xg_svg(g, v.p, (int)(v.e - v.p)); }
    else if (is_tx(t->name, "rect")) {
        x = val(t->in, "x", 0); y = val(t->in, "y", 0); w = val(t->in, "width", 0); h = val(t->in, "height", 0); a = val(t->in, "rx", -1); b = val(t->in, "ry", -1); if (a < 0) a = b; if (b < 0) b = a; if (a < 0) a = b = 0; if (a > w / 2) a = w / 2; if (b > h / 2) b = h / 2; if (w <= 0 || h <= 0) return;
        if (a <= 0 || b <= 0) { xg_add(g, x, y, 0); xg_add(g, x + w, y, 1); xg_add(g, x + w, y + h, 1); xg_add(g, x, y + h, 9); return; }
        xg_add(g, x + a, y, 0); xg_add(g, x + w - a, y, 1); xg_arc(g, x + w - a, y, a, b, 0, 0, 1, x + w, y + b); xg_add(g, x + w, y + h - b, 1); xg_arc(g, x + w, y + h - b, a, b, 0, 0, 1, x + w - a, y + h); xg_add(g, x + a, y + h, 1); xg_arc(g, x + a, y + h, a, b, 0, 0, 1, x, y + h - b); xg_add(g, x, y + b, 1); xg_arc(g, x, y + b, a, b, 0, 0, 1, x + a, y); g->t[g->n - 1] |= 8;
    } else if (is_tx(t->name, "circle") || is_tx(t->name, "ellipse")) {
        x = val(t->in, "cx", 0); y = val(t->in, "cy", 0); a = val(t->in, "rx", val(t->in, "r", 0)); b = val(t->in, "ry", a); if (is_tx(t->name, "circle")) a = b = val(t->in, "r", 0); if (a <= 0 || b <= 0) return; xg_add(g, x - a, y, 0); xg_arc(g, x - a, y, a, b, 0, 0, 1, x + a, y); xg_arc(g, x + a, y, a, b, 0, 0, 1, x - a, y); g->t[g->n - 1] |= 8;
    } else if (is_tx(t->name, "line")) { xg_add(g, val(t->in, "x1", 0), val(t->in, "y1", 0), 0); xg_add(g, val(t->in, "x2", 0), val(t->in, "y2", 0), 1); }
    else if (attr(t->in, "points", &v)) { const char *p = v.p; int n = 0, ok; for (;;) { x = (float)num(&p, v.e, &ok); if (!ok) break; y = (float)num(&p, v.e, &ok); if (!ok) break; xg_add(g, x, y, n++ ? 1 : 0); } if (g->n && is_tx(t->name, "polygon")) g->t[g->n - 1] |= 8; }
}
static int drawn(TX n) { return is_tx(n, "path") || is_tx(n, "rect") || is_tx(n, "circle") || is_tx(n, "ellipse") || is_tx(n, "line") || is_tx(n, "polyline") || is_tx(n, "polygon"); }
static int skipped(TX n) { return is_tx(n, "defs") || is_tx(n, "clipPath") || is_tx(n, "mask") || is_tx(n, "symbol") || is_tx(n, "pattern") || is_tx(n, "marker") || is_tx(n, "metadata") || is_tx(n, "style") || is_tx(n, "text") || is_tx(n, "filter") || is_tx(n, "title") || is_tx(n, "linearGradient") || is_tx(n, "radialGradient") || is_tx(n, "foreignObject"); }
static void walk(SV *s, const char *p, const char *end, const ST *from, int first)     /* first: only the element that begins here */
{
    ST *st; TAG t; int d = 0; if (s->depth > 6 || (st = (ST *)wrt_alloc(40 * sizeof(ST))) == NULL) return; s->depth++; st[0] = *from;
    while (next(&p, end, &t)) {
        if (!t.open) { if (d > 0) d--; if (first && !d) break; continue; }
        if (skipped(t.name) && !(first && !d && is_tx(t.name, "symbol"))) { if (!t.one) { int k = 1; TAG u; while (k && next(&p, end, &u)) if (!u.open) k--; else if (!u.one) k++; } continue; }
        if (d >= 38) break; st[d + 1] = st[d]; style(s, t.in, &st[d + 1]);
        if (drawn(t.name)) { GEO g; memset(&g, 0, sizeof g); geo(&t, &g); shape(s, &st[d + 1], &g); xg_free(&g); }
        else if (is_tx(t.name, "use")) { TX id; if (attr(t.in, "href", &id) || attr(t.in, "xlink:href", &id)) { const char *q = s->txt, *was; TAG u; TX v; if (id.p < id.e && *id.p == '#') id.p++; for (;;) { was = q; if (!next(&q, s->end, &u)) break; if (u.open && attr(u.in, "id", &v) && v.e - v.p == id.e - id.p && !memcmp(v.p, id.p, id.e - id.p)) { ST z = st[d + 1]; float m[6]; m[0] = m[3] = 1; m[1] = m[2] = 0; m[4] = val(t.in, "x", 0); m[5] = val(t.in, "y", 0); mul(m, z.m, z.m); walk(s, was, s->end, &z, 1); break; } } } }
        if (!t.one) d++; else if (first && !d) break;
    }
    s->depth--; wrt_free(st);
}
static void gradients(SV *s)
{
    const char *p = s->txt; TAG t; GRA *g = NULL; int i, k; TX v; static const char *const L[] = { "x1", "y1", "x2", "y2" };
    while (next(&p, s->end, &t)) {
        if (is_tx(t.name, "style") && t.open && !t.one) { s->css.p = p; while (p < s->end && *p != '<') p++; if (p + 9 < s->end && !memcmp(p, "<![CDATA[", 9)) { s->css.p = p + 9; while (p < s->end && *p != ']') p++; } s->css.e = p; continue; }
        if (is_tx(t.name, "linearGradient") || is_tx(t.name, "radialGradient")) {
            if (!t.open) { g = NULL; continue; } if (s->ng >= MAXG) return; g = &s->g[s->ng++]; memset(g, 0, sizeof *g); g->radial = is_tx(t.name, "radialGradient"); g->box = 1; g->m[0] = g->m[3] = 1; attr(t.in, "id", &g->id); if (attr(t.in, "gradientUnits", &v) && is_tx(v, "userSpaceOnUse")) g->box = 0; if (attr(t.in, "gradientTransform", &v)) trans(v, g->m); if (attr(t.in, "spreadMethod", &v)) g->spread = is_tx(v, "reflect") ? 1 : is_tx(v, "repeat") ? 2 : 0;
            if (g->radial) { g->v[0] = val(t.in, "cx", 0.5f); g->v[1] = val(t.in, "cy", 0.5f); g->v[2] = val(t.in, "r", 0.5f); } else for (i = 0; i < 4; i++) g->v[i] = val(t.in, L[i], i == 2 ? 1.0f : 0); if (attr(t.in, "href", &v) || attr(t.in, "xlink:href", &v)) { g->of = v; if (v.p < v.e && *v.p == '#') g->of.p++; } if (t.one) g = NULL; continue;
        }
        if (g && t.open && is_tx(t.name, "stop") && g->n < 24) { i = g->n++; g->s[i].at = val(t.in, "offset", 0); if (attr(t.in, "stop-color", &v) || (attr(t.in, "style", &v) && css(v, "stop-color", &v))) colour(v, g->s[i].c); else g->s[i].c[3] = 1; g->s[i].c[3] *= val(t.in, "stop-opacity", 1); if (i && g->s[i].at < g->s[i - 1].at) g->s[i].at = g->s[i - 1].at; }
    }
    for (k = 0; k < 4; k++) for (i = 0; i < s->ng; i++) if (!s->g[i].n && s->g[i].of.p) { const GRA *o = grad(s, s->g[i].of); if (o && o->n) { s->g[i].n = o->n; memcpy(s->g[i].s, o->s, sizeof o->s); } }
}
static int size(const char *txt, const char *end, float *box, float *w, float *h, TAG *t)
{
    const char *p = txt; TX v; int i, ok; while (next(&p, end, t)) if (t->open && is_tx(t->name, "svg")) break; if (!t->open || !is_tx(t->name, "svg")) return 0;
    box[0] = box[1] = box[2] = box[3] = 0; if (attr(t->in, "viewBox", &v)) { const char *q = v.p; for (i = 0; i < 4; i++) box[i] = (float)num(&q, v.e, &ok); } *w = *h = 0; if (attr(t->in, "width", &v) && v.p < v.e && v.e[-1] != '%') *w = val(t->in, "width", 0); if (attr(t->in, "height", &v) && v.p < v.e && v.e[-1] != '%') *h = val(t->in, "height", 0);
    if (*w <= 0) *w = *h > 0 && box[3] > 0 ? *h * box[2] / box[3] : box[2] > 0 ? box[2] : 300; if (*h <= 0) *h = box[2] > 0 ? *w * box[3] / box[2] : box[3] > 0 ? box[3] : 150; if (box[2] <= 0 || box[3] <= 0) { box[0] = box[1] = 0; box[2] = *w; box[3] = *h; } return 1;
}
int svg_size(const char *txt, DWORD n, int *w, int *h) { float b[4], x, y; TAG t; if (!size(txt, txt + n, b, &x, &y, &t)) return 0; *w = (int)ceil(x); *h = (int)ceil(y); return *w > 0 && *h > 0 && *w < 16384 && *h < 16384; }
BYTE *svg_draw(const char *txt, DWORD n, int w, int h)      /* blue, green, red, alpha (not multiplied); the caller's */
{
    SV s; ST st; float b[4], x, y, k; TAG t; DWORD i; BYTE *o = NULL; memset(&s, 0, sizeof s); if (w <= 0 || h <= 0 || w > 4096 || h > 4096 || !size(txt, txt + n, b, &x, &y, &t)) return NULL; s.txt = txt; s.end = txt + n; s.w = w; s.h = h;
    s.g = (GRA *)wrt_alloc(MAXG * sizeof(GRA)); s.px = (float *)wrt_alloc((DWORD)w * h * 16); s.cov = (float *)wrt_alloc((w + 4) * sizeof(float));
    if (s.g && s.px && s.cov && (o = (BYTE *)wrt_alloc((DWORD)w * h * 4)) != NULL) {
        memset(s.px, 0, (DWORD)w * h * 16); gradients(&s); memset(&st, 0, sizeof st); st.fill.kind = 1; st.fill.c[3] = 1; st.op = st.fo = st.lo = st.w = 1; k = MINF(w / b[2], h / b[3]); st.m[0] = st.m[3] = k; st.m[4] = (w - b[2] * k) / 2 - b[0] * k; st.m[5] = (h - b[3] * k) / 2 - b[1] * k; walk(&s, txt, s.end, &st, 0);
        for (i = 0; i < (DWORD)w * h; i++) { const float *q = s.px + i * 4; float a = q[3]; if (a > 0.001f) { o[4 * i] = (BYTE)(MINF(q[2] / a, 1) * 255 + 0.5f); o[4 * i + 1] = (BYTE)(MINF(q[1] / a, 1) * 255 + 0.5f); o[4 * i + 2] = (BYTE)(MINF(q[0] / a, 1) * 255 + 0.5f); o[4 * i + 3] = (BYTE)(MINF(a, 1) * 255 + 0.5f); } else *(DWORD *)&o[4 * i] = 0; }
    }
    wrt_free(s.g); wrt_free(s.px); wrt_free(s.cov); return o;
}
