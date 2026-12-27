/*
 * wrtxhlp.c - RetroExtender's Windows Runtime: the small helpers of XAML
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * SizeHelper, RectHelper, PointHelper, ThicknessHelper, CornerRadiusHelper,
 * GridLengthHelper, DurationHelper, KeyTimeHelper, RepeatBehaviorHelper,
 * MatrixHelper, ColorHelper, Colors, FontWeights: structs made and compared.
 */
#include "wrtxaml.h"
#include <math.h>
#define WUX "Windows.UI.Xaml."
#define RAW(name) static HRESULT WINAPI name(const WTH *h, DWORD *a)
#define F(i) (*(float *)&a[i])
#define OUTB(i, v) do { if (!a[i]) return E_POINTER; *(BYTE *)a[i] = (BYTE)(v); return S_OK; } while (0)
static double dbl(const DWORD *p) { double d; memcpy(&d, p, 8); return d; }
static const float g_none[4] = { 1e39f, 1e39f, -1e39f, -1e39f };              /* the empty rectangle: from + to - infinity */
static int none(const float *s) { return s[0] < 0; }
RAW(size)
{
    float *o; switch (SLOT(h)) {
    case 6: if (!a[1]) return E_POINTER; o = (float *)a[1]; o[0] = g_none[2]; o[1] = g_none[3]; return S_OK;
    case 7: if (!a[3]) return E_POINTER; o = (float *)a[3]; o[0] = F(1); o[1] = F(2); return S_OK;
    case 8: OUTB(3, none(&F(1))); case 9: OUTB(5, F(1) == F(3) && F(2) == F(4)); } return wrt_missing(h, a);
}
static void rect(DWORD p, float x, float y, float w, float hh) { float *o = (float *)p; o[0] = x; o[1] = y; o[2] = w; o[3] = hh; }
RAW(recth)
{
    float l, t, r, b, x, y; switch (SLOT(h)) {
    case 6: if (!a[1]) return E_POINTER; memcpy((void *)a[1], g_none, 16); return S_OK; case 7: if (!a[5]) return E_POINTER; memcpy((void *)a[5], a + 1, 16); return S_OK;
    case 8: if (!a[5]) return E_POINTER; l = F(1) < F(3) ? F(1) : F(3); t = F(2) < F(4) ? F(2) : F(4); rect(a[5], l, t, (float)fabs(F(1) - F(3)), (float)fabs(F(2) - F(4))); return S_OK; case 9: if (!a[5]) return E_POINTER; memcpy((void *)a[5], a + 1, 16); return S_OK;
    case 10: OUTB(5, F(3) < 0); case 11: if (!a[5]) return E_POINTER; *(float *)a[5] = F(2) + F(4); return S_OK; case 12: if (!a[5]) return E_POINTER; *(float *)a[5] = F(1); return S_OK; case 13: if (!a[5]) return E_POINTER; *(float *)a[5] = F(1) + F(3); return S_OK; case 14: if (!a[5]) return E_POINTER; *(float *)a[5] = F(2); return S_OK;
    case 15: OUTB(7, F(3) >= 0 && F(5) >= F(1) && F(5) <= F(1) + F(3) && F(6) >= F(2) && F(6) <= F(2) + F(4)); case 16: OUTB(9, !memcmp(a + 1, a + 5, 16));
    case 17: if (!a[9]) return E_POINTER; l = F(1) > F(5) ? F(1) : F(5); t = F(2) > F(6) ? F(2) : F(6); r = F(1) + F(3) < F(5) + F(7) ? F(1) + F(3) : F(5) + F(7); b = F(2) + F(4) < F(6) + F(8) ? F(2) + F(4) : F(6) + F(8); if (r < l || b < t || F(3) < 0 || F(7) < 0) memcpy((void *)a[9], g_none, 16); else rect(a[9], l, t, r - l, b - t); return S_OK;
    case 18: if (!a[7]) return E_POINTER; if (F(3) < 0) { rect(a[7], F(5), F(6), 0, 0); return S_OK; } x = F(5); y = F(6); l = F(1) < x ? F(1) : x; t = F(2) < y ? F(2) : y; r = F(1) + F(3) > x ? F(1) + F(3) : x; b = F(2) + F(4) > y ? F(2) + F(4) : y; rect(a[7], l, t, r - l, b - t); return S_OK;
    case 19: if (!a[9]) return E_POINTER; if (F(3) < 0) { memcpy((void *)a[9], a + 5, 16); return S_OK; } if (F(7) < 0) { memcpy((void *)a[9], a + 1, 16); return S_OK; } l = F(1) < F(5) ? F(1) : F(5); t = F(2) < F(6) ? F(2) : F(6); r = F(1) + F(3) > F(5) + F(7) ? F(1) + F(3) : F(5) + F(7); b = F(2) + F(4) > F(6) + F(8) ? F(2) + F(4) : F(6) + F(8); rect(a[9], l, t, r - l, b - t); return S_OK; }
    return wrt_missing(h, a);
}
RAW(point) { (void)h; if (!a[3]) return E_POINTER; memcpy((void *)a[3], a + 1, 8); return S_OK; }
RAW(four) { int i; if (SLOT(h) == 6) { if (!a[9]) return E_POINTER; memcpy((void *)a[9], a + 1, 32); return S_OK; } if (!a[3]) return E_POINTER; for (i = 0; i < 4; i++) memcpy((BYTE *)a[3] + 8 * i, a + 1, 8); return S_OK; }
typedef struct { double v; int t, z; } GL;
RAW(gridl)
{
    GL g; memset(&g, 0, sizeof g); switch (SLOT(h)) { case 6: g.v = 1; if (!a[1]) return E_POINTER; memcpy((void *)a[1], &g, 16); return S_OK; case 7: g.v = dbl(a + 1); g.t = 1; if (!a[3]) return E_POINTER; memcpy((void *)a[3], &g, 16); return S_OK; case 8: g.v = dbl(a + 1); g.t = (int)a[3]; if (!a[4]) return E_POINTER; memcpy((void *)a[4], &g, 16); return S_OK;
    case 9: OUTB(5, a[3] == 1); case 10: OUTB(5, a[3] == 0); case 11: OUTB(5, a[3] == 2); case 12: OUTB(9, a[3] == a[7] && (a[3] == 0 || dbl(a + 1) == dbl(a + 5))); } return wrt_missing(h, a);
}
typedef struct { LONGLONG s; int t, z; } DU;                 /* 0 automatic, 1 a time, 2 for ever */
RAW(dura)
{
    DU d, x, y; int r; memset(&d, 0, sizeof d); switch (SLOT(h)) { case 6: case 7: d.t = SLOT(h) == 7 ? 2 : 0; if (!a[1]) return E_POINTER; memcpy((void *)a[1], &d, 16); return S_OK; case 9: memcpy(&d.s, a + 1, 8); d.t = 1; if (!a[3]) return E_POINTER; memcpy((void *)a[3], &d, 16); return S_OK; case 10: OUTB(5, a[3] == 1);
    case 8: case 12: memcpy(&x, a + 1, 16); memcpy(&y, a + 5, 16); r = x.t != y.t ? (x.t == 0 || y.t == 2 ? -1 : 1) : x.t == 1 ? x.s < y.s ? -1 : x.s > y.s : 0; if (SLOT(h) == 12) OUTB(9, r == 0); if (!a[9]) return E_POINTER; *(int *)a[9] = r; return S_OK;
    case 11: case 13: memcpy(&x, a + 1, 16); memcpy(&y, a + 5, 16); d.t = x.t == 1 && y.t == 1 ? 1 : x.t == 0 || y.t == 0 ? 0 : 2; if (d.t == 1) d.s = SLOT(h) == 11 ? x.s + y.s : x.s - y.s; if (!a[9]) return E_POINTER; memcpy((void *)a[9], &d, 16); return S_OK; } return wrt_missing(h, a);
}
RAW(keyt) { (void)h; if (!a[3]) return E_POINTER; memcpy((void *)a[3], a + 1, 8); return S_OK; }
typedef struct { double n; LONGLONG d; int t, z; } RB;       /* 0 a count, 1 a time, 2 for ever */
RAW(repeat) { RB r; memset(&r, 0, sizeof r); switch (SLOT(h)) { case 6: r.t = 2; if (!a[1]) return E_POINTER; memcpy((void *)a[1], &r, 24); return S_OK; case 7: r.n = dbl(a + 1); if (!a[3]) return E_POINTER; memcpy((void *)a[3], &r, 24); return S_OK; case 8: memcpy(&r.d, a + 1, 8); r.t = 1; if (!a[3]) return E_POINTER; memcpy((void *)a[3], &r, 24); return S_OK; case 9: OUTB(7, a[5] == 0); case 10: OUTB(7, a[5] == 1); case 11: OUTB(13, !memcmp(a + 1, a + 7, 20)); } return wrt_missing(h, a); }
RAW(matrix)
{
    static const double I[6] = { 1, 0, 0, 1, 0, 0 }; double m[6]; float *o; switch (SLOT(h)) { case 6: if (!a[1]) return E_POINTER; memcpy((void *)a[1], I, 48); return S_OK; case 7: if (!a[13]) return E_POINTER; memcpy((void *)a[13], a + 1, 48); return S_OK; case 8: OUTB(13, !memcmp(a + 1, I, 48));
    case 9: if (!a[15]) return E_POINTER; memcpy(m, a + 1, 48); o = (float *)a[15]; o[0] = (float)(F(13) * m[0] + F(14) * m[2] + m[4]); o[1] = (float)(F(13) * m[1] + F(14) * m[3] + m[5]); return S_OK; } return wrt_missing(h, a);
}
RAW(argb) { BYTE *o = (BYTE *)a[5]; (void)h; if (!o) return E_POINTER; o[0] = (BYTE)a[1]; o[1] = (BYTE)a[2]; o[2] = (BYTE)a[3]; o[3] = (BYTE)a[4]; return S_OK; }
RAW(colname)
{
    static const struct { const char *n; BYTE r, g, b; } N[] = { { "Black", 0, 0, 0 }, { "White", 255, 255, 255 }, { "Gray", 128, 128, 128 }, { "Dark gray", 64, 64, 64 }, { "Light gray", 200, 200, 200 }, { "Red", 232, 17, 35 }, { "Dark red", 128, 0, 0 }, { "Orange", 255, 140, 0 }, { "Gold", 255, 200, 0 }, { "Yellow", 255, 241, 0 }, { "Lime", 180, 220, 20 }, { "Green", 16, 140, 16 }, { "Dark green", 0, 75, 28 }, { "Teal", 0, 128, 128 }, { "Turquoise", 48, 213, 200 }, { "Sky blue", 100, 190, 240 }, { "Blue", 0, 90, 220 }, { "Dark blue", 0, 24, 143 }, { "Indigo", 75, 0, 130 }, { "Purple", 128, 0, 128 }, { "Lavender", 200, 180, 230 }, { "Pink", 255, 150, 190 }, { "Magenta", 230, 0, 126 }, { "Brown", 130, 80, 30 }, { "Tan", 210, 180, 140 } };
    BYTE c[4]; long best = 0x7FFFFFFFL, d; int i, k = 0, x, y, z; (void)h; memcpy(c, a + 1, 4); if (!a[2]) return E_POINTER; for (i = 0; i < (int)(sizeof N / sizeof N[0]); i++) { x = c[1] - N[i].r; y = c[2] - N[i].g; z = c[3] - N[i].b; d = 3L * x * x + 5L * y * y + 2L * z * z; if (d < best) { best = d; k = i; } } *(HS *)a[2] = hs_a(N[k].n); return S_OK;
}
RAW(colours) { const char *n = NM(h->m->name); XV v; DWORD q[9]; const MIF *m = wm_gen("Windows.Foundation.IReference`1", "Windows.UI.Color"); WT t; HRESULT hr; if (strncmp(n, "get_", 4)) return wrt_missing(h, a); if (!a[1]) return E_POINTER; if (!m) return E_FAIL; t = wm_argtype(m, 0); v.k = XK_STR; v.v.s = hs_a(n + 4); hr = xa_convert(&v, &t, q); hs_del(v.v.s); if (SUCCEEDED(hr)) memcpy((void *)a[1], q, 4); return hr; }
RAW(weights) { static const WORD W[] = { 900, 700, 950, 800, 200, 300, 500, 400, 600, 350, 100 }; int s = SLOT(h) - 6; if (s < 0 || s > 10) return wrt_missing(h, a); if (!a[1]) return E_POINTER; *(WORD *)a[1] = W[s]; return S_OK; }

/* ---- VisualTreeHelper ---------------------------------------------------------------------------------------- */
static void under(XE *e, float x, float y, WO *v, int all)   /* topmost first */
{
    XE *k[200]; int n = 0; XE *q; float a = x - e->x, b = y - e->y; void *p; if (!xe_seen(e)) return; if (e->type == ET_SCROLL) { a += e->sx; b += e->sy; } for (q = e->kid; q && n < 200; q = q->next) k[n++] = q; while (n-- > 0) under(k[n], a, b, v, all);
    if (x >= e->x && y >= e->y && x < e->x + e->w && y < e->y + e->h && (all || xe_b(e, "IsHitTestVisible", 1))) { p = xe_me(e); wv_add(v, &p); }
}
RAW(tree)
{
    int s = SLOT(h), i, n; XE *e, *k; WO *v; float x, y; switch (s) {
    case 6: case 7: case 8: case 9: n = s & 1 ? 4 : 2; { int o = 1 + n + 1 + (s > 7); if (!a[o]) return E_POINTER; *(void **)a[o] = NULL; if ((v = wv_new(WUX "UIElement")) == NULL) return E_OUTOFMEMORY; if ((e = xe_from((void *)a[1 + n])) != NULL) { xe_where(e, &x, &y); under(e, F(1) - x + e->x, F(2) - y + e->y, v, s > 7 && a[2 + n]); } return wo_out(v, (void *)a[o]); }
    case 10: if (!a[3]) return E_POINTER; *(void **)a[3] = NULL; e = xe_from((void *)a[1]); for (k = e ? e->kid : NULL, i = 0; k; k = k->next, i++) if (i == (int)a[2]) return QI(xe_me(k), wrt_iid(WUX "IDependencyObject"), (void *)a[3]); return E_INVALIDARG;
    case 11: if (!a[2]) return E_POINTER; e = xe_from((void *)a[1]); for (k = e ? e->kid : NULL, i = 0; k; k = k->next) i++; *(int *)a[2] = i; return S_OK;
    case 12: if (!a[2]) return E_POINTER; *(void **)a[2] = NULL; e = xe_from((void *)a[1]); return e && e->up ? QI(xe_me(e->up), wrt_iid(WUX "IDependencyObject"), (void *)a[2]) : S_OK; case 13: return S_OK; } return wrt_missing(h, a);
}
RAW(linfo)                                                   /* LayoutInformation */
{
    const char *n = NM(h->m->name); XE *e; if (!a[2]) return E_POINTER; if (!strcmp(n, "GetLayoutExceptionElement")) { *(void **)a[2] = NULL; return S_OK; } if ((e = xe_from((void *)a[1])) == NULL) return E_INVALIDARG;
    if (!strcmp(n, "GetLayoutSlot")) memcpy((void *)a[2], e->slot, 16); else { float z[2]; z[0] = e->slot[2]; z[1] = e->slot[3]; memcpy((void *)a[2], z, 8); } return S_OK;
}
RAW(popups) { WO *v = wv_view(WUX "Controls.Primitives.Popup"); XE *p[16]; int n = 0, i; XW *w = xw_here(); (void)h; if (!a[2]) return E_POINTER; *(void **)a[2] = NULL; if (!v) return E_OUTOFMEMORY; if (w) n = pop_all(w, p); for (i = n - 1; i >= 0; i--) { void *q = xe_me(p[i]); wv_add(v, &q); } return wo_out(v, (void *)a[2]); }
#define ALL(n) static const WM M_##n[] = { { "*", (void *)n }, { NULL, NULL } };
ALL(size) ALL(recth) ALL(point) ALL(four) ALL(gridl) ALL(dura) ALL(keyt) ALL(repeat) ALL(matrix) ALL(argb) ALL(colname) ALL(colours) ALL(weights) ALL(tree) ALL(popups) ALL(linfo)
const WI wrt_i_xhlp[] = { { WUX "ISizeHelperStatics", M_size, 1 }, { WUX "IRectHelperStatics", M_recth, 1 }, { WUX "IPointHelperStatics", M_point, 1 }, { WUX "IThicknessHelperStatics", M_four, 1 }, { WUX "ICornerRadiusHelperStatics", M_four, 1 }, { WUX "IGridLengthHelperStatics", M_gridl, 1 }, { WUX "IDurationHelperStatics", M_dura, 1 }, { WUX "Media.Animation.IKeyTimeHelperStatics", M_keyt, 1 }, { WUX "Media.Animation.IRepeatBehaviorHelperStatics", M_repeat, 1 }, { WUX "Media.IMatrixHelperStatics", M_matrix, 1 }, { "Windows.UI.IColorHelperStatics", M_argb, 1 }, { "Windows.UI.IColorHelperStatics2", M_colname, 1 }, { "Windows.UI.IColorsStatics", M_colours, 1 }, { "Windows.UI.Text.IFontWeightsStatics", M_weights, 1 }, { WUX "Media.IVisualTreeHelperStatics", M_tree, 1 }, { WUX "Media.IVisualTreeHelperStatics2", M_popups, 1 }, { WUX "Controls.Primitives.ILayoutInformationStatics*", M_linfo, 1 }, { NULL, NULL, 0 } };
