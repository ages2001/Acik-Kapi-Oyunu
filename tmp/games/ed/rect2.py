p='/home/claude/wt/games/src/dx/dxras.c'
s=open(p).read()
a=s.index('/* Two triangles that make an upright rectangle'); b=s.index('/* one pixel with the values of v */\nstatic void dot(')
s=s[:a]+'''/* Two triangles that make an upright rectangle - each sprite, each tile, each
 * full-screen layer - as one: abc, and its neighbour behind the edge bc, whose
 * third corner is d.  Everything must run evenly from corner to corner. */
int rx_rect(RXRS *r, const RXV *a, const RXV *b, const RXV *c, const RXV *d)
{
    const RXV *q[4], *at[4], *o, *h, *v; int i, k, y, ye, xa, xb, one; float xl, xr, yt, yb, w;
    if (r->fill != 3 || r->anyproj || r->zslope != 0 || a->q != b->q || a->q != c->q || a->q != d->q || a->x == d->x || a->y == d->y) return 0;
    q[0] = a; q[1] = b; q[2] = c; q[3] = d; at[0] = at[1] = at[2] = at[3] = NULL;
    xl = RX_MIN(a->x, d->x); xr = RX_MAX(a->x, d->x); yt = RX_MIN(a->y, d->y); yb = RX_MAX(a->y, d->y);
    for (i = 0; i < 4; i++) {
        if ((q[i]->x != xl && q[i]->x != xr) || (q[i]->y != yt && q[i]->y != yb)) return 0;
        at[(q[i]->x == xr) + 2 * (q[i]->y == yb)] = q[i];
    }
    if (!at[0] || !at[1] || !at[2] || !at[3]) return 0;
    o = at[0]; h = at[1]; v = at[2];             /* the left top corner, the one beside it, the one below it */
    one = a->dc == b->dc && b->dc == c->dc && c->dc == d->dc;
    if ((r->flat && !one) || (r->as >= 0 && !(a->sc == b->sc && b->sc == c->sc && c->sc == d->sc))) return 0;
    r->back = (b->x - a->x) * (c->y - a->y) - (c->x - a->x) * (b->y - a->y) < 0;
    if (r->cull == 2 ? !r->back : r->cull == 3 ? r->back : 0) return 1;
    r->persp = 0; r->w = w = o->q != 0 ? 1.0f / o->q : 1.0f; r->x0 = xl; r->y0 = yt;
    r->dk = r->ad < 0 || one; r->sk = r->as >= 0; r->nact = 0;
    for (k = 0; k < r->na; k++) {
        int j = r->al[k]; float f = ((const float *)o)[j], e = ((const float *)a)[j] + ((const float *)d)[j] - ((const float *)b)[j] - ((const float *)c)[j], m = 1;
        if (k > 1) {
            if ((k >= r->ad && k < r->ad + 4 && r->dk) || (r->as >= 0 && k >= r->as && k < r->as + 3)) continue;
            r->act[r->nact++] = k; m = o->q;
        }
        if (e > 1e-5f || e < -1e-5f) return 0;
        r->g[k].v = f * m; r->g[k].dx = (((const float *)h)[j] - f) * m / (xr - xl); r->g[k].dy = (((const float *)v)[j] - f) * m / (yb - yt);
    }
    constants(r, o->dc, o->sc);
    r->g[0].v += r->zbias;
    xa = (rx_f2i(xl * 65536.0f) + 65535) >> 16; xb = (rx_f2i(xr * 65536.0f) + 65535) >> 16; y = ceili(yt); ye = ceili(yb);
    if (xa < r->clip.left) xa = r->clip.left;
    if (xb > r->clip.right) xb = r->clip.right;
    if (y < r->clip.top) y = r->clip.top;
    if (ye > r->clip.bottom) ye = r->clip.bottom;
    if (xa >= xb) return 1;
    if (!r->dk && r->g[r->ad].dx == 0 && r->g[r->ad + 1].dx == 0 && r->g[r->ad + 2].dx == 0 && r->g[r->ad + 3].dx == 0) {
        /* a colour that only changes from row to row (a sky): one colour for each row */
        float *P = r->P + r->ad, *D = r->D + r->ad; DWORD t;
        for (i = k = 0; i < r->nact; i++) if (r->act[i] < r->ad || r->act[i] > r->ad + 3) r->act[k++] = r->act[i];
        r->nact = k; r->dk = 1; D[0] = D[1] = D[2] = D[3] = 0;
        for (; y < ye; y++) {
            for (i = 0; i < 4; i++) P[i] = (r->g[r->ad + i].v + ((float)y - yt) * r->g[r->ad + i].dy) * w;
            ramp(P, D, &t, 1); constants(r, t, r->ksv);
            span(r, y, xa, xb - xa);
        }
        return 1;
    }
    for (; y < ye; y++) span(r, y, xa, xb - xa);
    return 1;
}
'''+s[b:]
open(p,'w').write(s)
