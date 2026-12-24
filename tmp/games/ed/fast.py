def rep(p,a,b,n=1):
    s=open(p).read()
    assert s.count(a)==n,(p,s.count(a),a[:70]); s=s.replace(a,b); open(p,'w').write(s)
R='/home/claude/wt/games/src/dx/'
rep(R+'dxd3d.h','''    BYTE dirty, noa;                    /* the copy is older than bits; the format has no alpha */
''','''    BYTE dirty, noa;                    /* bits have changed since the last look; the format has no alpha */
    BYTE *rows;                         /* per row: 1 opaque, 2 empty, 3 both or in between, 0 not looked at yet */
''')
rep(R+'dxd3d.h','''    int nact, act[RX_MAXAT], lod;       /* those that change in this triangle; a stage needs the mip level */
''','''    int nact, act[RX_MAXAT], lod;       /* those that change in this triangle; a stage needs the mip level */
    int fast;                           /* a plain sprite or area, see fastrow(): 1 diffuse, 2 texture, 3 texture x diffuse */
''')
rep(R+'dxd3d.h','''void rx_tri(RXRS *r, const RXV *a, const RXV *b, const RXV *c);
''','''void rx_tri(RXRS *r, const RXV *a, const RXV *b, const RXV *c);
int  rx_rect(RXRS *r, const RXV *a, const RXV *b, const RXV *c, const RXV *d);                    /* abc and its neighbour as one upright rectangle: 1 done */
''')
rep(R+'dxras.c','''    rx_free(l->bits); l->bits = NULL; l->argb = NULL;
''','''    rx_free(l->bits); rx_free(l->rows); l->bits = l->rows = NULL; l->argb = NULL;
''')
rep(R+'dxras.c','''    if (l->argb == (DWORD *)l->bits || (l->argb && !l->dirty)) return;
''','''    if (l->argb && !l->dirty) return;
    if (l->rows) memset(l->rows, 0, l->h);
    if (l->argb == (DWORD *)l->bits) { l->dirty = 0; return; }
''')
rep(R+'dxras.c','''/* n pixels of the current triangle from (x, y).''','''/* The plain cases, which 2D games are made of: an area in one colour, a
 * picture 1:1, a picture faded or tinted by one colour - put into a 32-bit
 * target as it is or by its alpha (alpha test for "not empty" included).
 * A whole row at once, straight from the texture.  0: not one of them. */
static int rowkind(RXLEV *l, int y)
{
    BYTE k;
    if (l->noa) return 1;
    if (!l->rows && (l->rows = (BYTE *)rx_alloc(l->h)) == NULL) return 3;
    k = l->rows[y];
    if (!k) {
        const DWORD *p = l->argb + y * l->ap; DWORD all = 0xFFFFFFFFUL, any = 0; int i;
        for (i = 0; i < l->w; i++) { all &= p[i]; any |= p[i]; }
        l->rows[y] = k = (BYTE)(all >> 24 == 255 ? 1 : any >> 24 == 0 ? 2 : 3);
    }
    return k;
}
#define OVER(D, S, A) { DWORD a_ = (A), b_, s_ = (S), q_ = (D); a_ += a_ >> 7; b_ = 256 - a_; \\
    (D) = (((s_ & RB) * a_ + (q_ & RB) * b_) >> 8 & RB) | ((((s_ >> 8) & RB) * a_ + ((q_ >> 8) & RB) * b_) & 0xFF00FF00UL); }
static int fastrow(RXRS *r, int y, int x, int n)
{
    DWORD *d = (DWORD *)(r->rt->bits + y * r->rt->pitch) + x, c = r->kdv; int i;
    if (r->fast == 1) {
        DWORD a = c >> 24;
        if (!r->blend || a == 255) for (i = 0; i < n; i++) d[i] = c;
        else if (a) for (i = 0; i < n; i++) OVER(d[i], c, a)
        return 1;
    } else {
        const RXSTG *t = &r->s[0]; RXLEV *l = &t->tex->lev[0][0]; const float *P = r->P + r->at[t->set], *D = r->D + r->at[t->set]; const DWORD *p; int U, V, k;
        if (D[0] * l->w < 0.99999f || D[0] * l->w > 1.00001f || D[1] > 1e-7f || D[1] < -1e-7f) return 0;
        rx_lev_texels(l, t->tex->pal); if (!l->argb) return 0;
        if (P[0] < -1.0f || P[0] > 2.0f || P[1] < -1.0f || P[1] > 2.0f) return 0;
        U = rx_f2i(P[0] * l->w * 65536.0f); V = rx_f2i(P[1] * l->h * 65536.0f);
        if (t->mag == 2) {                       /* filtered: only when it falls on the texels (as fetch() decides) */
            U = U - 0x8000 + 0x80; V = V - 0x8000 + 0x80;
            if ((U & 0xFF00) || (V & 0xFF00)) return 0;
        } else { U += 0x40; V += 0x40; }
        if (U < 0 || V < 0) return 0;
        U >>= 16; V >>= 16;
        if (V >= l->h || U + n > l->w) return 0;
        k = rowkind(l, V); if (k == 2 && r->blend) return 1;
        p = l->argb + V * l->ap + U;
        if (r->fast == 2 || c == 0xFFFFFFFFUL) {
            if (!r->blend || k == 1) {
                if (l->noa && !r->rtnoa) for (i = 0; i < n; i++) d[i] = p[i] | 0xFF000000UL; else memcpy(d, p, n * 4);
            } else for (i = 0; i < n; i++) { DWORD s = p[i], a = s >> 24; if (a == 255) d[i] = s; else if (a) OVER(d[i], s, a) }
            return 1;
        }
        if (!(~c & 0xFFFFFFUL) && r->blend) {    /* faded */
            DWORD ka = (c >> 24) + 1;
            if (ka == 1) return 1;
            if (k == 1) { ka--; for (i = 0; i < n; i++) OVER(d[i], p[i], ka) }
            else for (i = 0; i < n; i++) { DWORD s = p[i], a = (s >> 24) * ka >> 8; if (a) OVER(d[i], (s & 0xFFFFFFUL) | (a << 24), a) }
            return 1;
        }
        {   /* tinted */
            DWORD kr = CH(c, 16) + 1, kg = CH(c, 8) + 1, kb = (c & 0xFF) + 1, ka = (c >> 24) + 1, noa = l->noa ? 0xFF000000UL : 0;
            for (i = 0; i < n; i++) {
                DWORD s = p[i] | noa, a = (s >> 24) * ka >> 8;
                if (!a && r->blend) continue;
                s = ((s & 0xFF0000UL) * kr >> 8 & 0xFF0000UL) | ((s & 0xFF00) * kg >> 8 & 0xFF00) | ((s & 0xFF) * kb >> 8) | (a << 24);
                if (!r->blend || a == 255) d[i] = s; else OVER(d[i], s, a)
            }
        }
        return 1;
    }
}
/* n pixels of the current triangle from (x, y).''')
rep(R+'dxras.c','''        r->fw = w; r->fdw = 0;
        while (n > 0) {
            m = n < RXN ? n : RXN; if (dep) setz(r, z, g[0].dx);
''','''        r->fw = w; r->fdw = 0;
        if (r->fast && r->dk && fastrow(r, y, x, n)) return;
        while (n > 0) {
            m = n < RXN ? n : RXN; if (dep) setz(r, z, g[0].dx);
''')
rep(R+'dxras.c','''/* one pixel with the values of v */
static void dot(''','''/* Two triangles that make an upright rectangle - each sprite, each tile, each
 * full-screen layer - as one: abc, and the one on the other side of the edge
 * bc with d.  Everything must run evenly from corner to corner. */
int rx_rect(RXRS *r, const RXV *a, const RXV *b, const RXV *c, const RXV *d)
{
    const RXV *h, *v, *o; float w, e, iw, ih; int k, y, ye, xa, xb, down = 0, one;       /* o: the left top corner, h beside it, v below it */
    if (r->fill != 3 || r->anyproj || r->cull > 3 || r->zslope != 0) return 0;
    if (a->q != b->q || a->q != c->q || a->q != d->q) return 0;
    if (a->y == b->y && a->x == c->x && d->x == b->x && d->y == c->y) { h = b; v = c; }
    else if (a->x == b->x && a->y == c->y && d->x == c->x && d->y == b->y) { h = c; v = b; }
    else return 0;
    w = h->x - a->x; e = v->y - a->y;
    if (w == 0 || e == 0) return 1;
    r->back = (h == b) ? (w < 0) != (e < 0) : (w < 0) == (e < 0);                         /* (the sign of the determinant, as in rx_tri) */
    if (r->cull == 2 ? !r->back : r->cull == 3 ? r->back : 0) return 1;
    one = a->dc == b->dc && b->dc == c->dc && c->dc == d->dc;
    if (r->flat && !one) return 0;
    if (r->as >= 0 && !(a->sc == b->sc && b->sc == c->sc && c->sc == d->sc)) return 0;
    o = a; if (w < 0) { const RXV *t = o; o = h; h = t; t = v; v = t == b ? d : t == c ? d : b; w = -w; down = 1; }
    (void)down;
    /* now o-h is a horizontal edge from left to right; v is below or above o */
    if (v->x != o->x) return 0;
    if (e < 0) { const RXV *t = o, *u = h; o = v; v = t; h = u == b ? (a->y == u->y ? NULL : a) : NULL; e = -e; h = NULL; (void)u; }
    if (!h) {                                    /* the corner to the right of o */
        const RXV *q[4]; int i; q[0] = a; q[1] = b; q[2] = c; q[3] = d;
        for (i = 0; i < 4; i++) if (q[i]->y == o->y && q[i]->x != o->x) h = q[i];
        if (!h) return 0;
    }
    r->persp = 0; r->w = o->q != 0 ? 1.0f / o->q : 1.0f; r->x0 = o->x; r->y0 = o->y; iw = 1.0f / w; ih = 1.0f / e;
    r->dk = r->ad < 0 || one; r->sk = r->as >= 0;
    r->nact = 0;
    for (k = 0; k < r->na; k++) {
        int i = r->al[k]; float p = ((const float *)o)[i], v1 = ((const float *)h)[i], v2 = ((const float *)v)[i], s = ((const float *)a)[i] + ((const float *)d)[i] - ((const float *)b)[i] - ((const float *)c)[i];
        if (k > 1) {
            if ((k >= r->ad && k < r->ad + 4 && r->dk) || (r->as >= 0 && k >= r->as && k < r->as + 3)) continue;
            r->act[r->nact++] = k;
            if (o->q != 1.0f) { p *= o->q; v1 *= o->q; v2 *= o->q; }
        }
        if (s > 1e-5f || s < -1e-5f) return 0;
        r->g[k].v = p; r->g[k].dx = (v1 - p) * iw; r->g[k].dy = (v2 - p) * ih;
    }
    constants(r, o->dc, o->sc);
    r->g[0].v += r->zbias;
    xa = (rx_f2i(o->x * 65536.0f) + 65535) >> 16; xb = (rx_f2i(h->x * 65536.0f) + 65535) >> 16; y = ceili(o->y); ye = ceili(v->y);
    if (xa < r->clip.left) xa = r->clip.left; if (xb > r->clip.right) xb = r->clip.right;
    if (y < r->clip.top) y = r->clip.top; if (ye > r->clip.bottom) ye = r->clip.bottom;
    if (xa >= xb) return 1;
    if (!r->dk && r->g[r->ad].dx == 0 && r->g[r->ad + 1].dx == 0 && r->g[r->ad + 2].dx == 0 && r->g[r->ad + 3].dx == 0) {
        /* a colour that only changes from row to row (a sky): one colour for each row */
        float *P = r->P + r->ad, *D = r->D + r->ad; int na = 0, i; DWORD q;
        for (i = 0; i < r->nact; i++) if (r->act[i] < r->ad || r->act[i] > r->ad + 3) r->act[na++] = r->act[i];
        r->nact = na; r->dk = 1; memset(D, 0, 16);
        for (; y < ye; y++) {
            for (i = 0; i < 4; i++) P[i] = (r->g[r->ad + i].v + ((float)y - r->y0) * r->g[r->ad + i].dy) * r->w;
            ramp(P, D, &q, 1); constants(r, q, r->ksv);
            span(r, y, xa, xb - xa);
        }
        return 1;
    }
    for (; y < ye; y++) span(r, y, xa, xb - xa);
    return 1;
}
/* one pixel with the values of v */
static void dot(''')
rep(R+'dxras.c','''    r->na = n;
}
void rx_clear(''','''    r->na = n;
    /* the plain cases of fastrow() */
    r->fast = 0;
    if (r->rt32 && r->nst <= 1 && !r->fog && !r->spec && r->as < 0 && r->blend <= 1 && r->cwm == 0xFFFFFFFFUL && !(r->zb && (r->ztest || r->stencil || r->zwrite)) &&
        (!r->atest || r->atest == 8 || (r->blend == 1 && ((r->atest == 7 && r->aref <= 1) || (r->atest == 5 && r->aref == 0))))) {
        const RXSTG *t = &r->s[0]; int a1 = (int)t->ca[1], a2 = (int)t->ca[2], op = r->nst ? t->cop : 3;       /* arguments: 0 diffuse, 1 current (the same in the first stage), 2 texture */
        if (!r->nst) r->fast = 1;
        else if (t->same && !t->temp) {
            if (op == 2 || op == 3) { int a = op == 2 ? a1 : a2; r->fast = a < 2 ? 1 : a == 2 && t->use ? 2 : 0; }
            else if (op == 4 && ((a1 < 2 && a2 == 2) || (a1 == 2 && a2 < 2)) && t->use) r->fast = 3;
        }
        if (r->fast > 1 && (t->tex->nface != 1 || r->lod || t->top || r->anyproj || t->min != t->mag)) r->fast = 0;
    }
}
void rx_clear(''')
rep(R+'dxtnl.c','''        if (!((p->clip | q->clip | w->clip) & 0xFFFF)) { rx_tri(&d->r, p, q, w); continue; }
''','''        if (!((p->clip | q->clip | w->clip) & 0xFFFF)) {
            if (i + 1 < count && prim >= 4 && quad(d, t, prim, i, &d->r, V, psz, done, idx, isz, basev, minv, nv, size, a, b, c)) { i++; continue; }
            rx_tri(&d->r, p, q, w); continue;
        }
''')
rep(R+'dxtnl.c','''HRESULT rx_draw(RXDEV *d, int prim, UINT count,''','''/* triangle i (corners a, b, c) and the next one as one rectangle */
static int same(const RXRS *r, const RXV *a, const RXV *b)
{
    int k; if (a == b) return 1;
    if (a->x != b->x || a->y != b->y || a->dc != b->dc || a->sc != b->sc) return 0;
    for (k = 0; k < r->na; k++) if (((const float *)a)[r->al[k]] != ((const float *)b)[r->al[k]]) return 0;
    return 1;
}
static int quad(RXDEV *d, const TNL *t, int prim, UINT i, RXRS *r, RXV *V, float *psz, BYTE *done, const void *idx, int isz, int basev, UINT minv, UINT nv, float size, UINT a, UINT b, UINT c)
{
    const RXV *v[3], *n[3]; UINT e[3]; int k, j, m[3], free1 = -1, free2 = -1;
    i++;
    if (prim == 4) { e[0] = ix(idx, isz, i * 3) - minv; e[1] = ix(idx, isz, i * 3 + 1) - minv; e[2] = ix(idx, isz, i * 3 + 2) - minv; }
    else if (prim == 5) { e[0] = ix(idx, isz, i) - minv; e[1] = ix(idx, isz, i + 1 + (i & 1)) - minv; e[2] = ix(idx, isz, i + 2 - (i & 1)) - minv; }
    else { e[0] = ix(idx, isz, i + 1) - minv; e[1] = ix(idx, isz, i + 2) - minv; e[2] = ix(idx, isz, 0) - minv; }
    v[0] = &V[a]; v[1] = &V[b]; v[2] = &V[c];
    if (v[0]->x != v[1]->x && v[0]->y != v[1]->y && v[0]->x != v[2]->x && v[0]->y != v[2]->y) return 0;       /* (not upright) */
    for (k = 0; k < 3; k++) { if (e[k] >= nv) return 0; if (!done[e[k]]) one(d, t, V, psz, done, e[k], minv + basev, size, prim); n[k] = &V[e[k]]; if (n[k]->clip & 0xFFFF) return 0; m[k] = 0; }
    for (k = 0; k < 3; k++) {
        for (j = 0; j < 3; j++) if (!m[j] && same(r, v[k], n[j])) { m[j] = 1; break; }
        if (j == 3) { if (free1 >= 0) return 0; free1 = k; }
    }
    if (free1 < 0) return 0;
    for (j = 0; j < 3; j++) if (!m[j]) free2 = j;
    {   /* both must be seen from the same side */
        float d1 = (v[1]->x - v[0]->x) * (v[2]->y - v[0]->y) - (v[2]->x - v[0]->x) * (v[1]->y - v[0]->y), d2 = (n[1]->x - n[0]->x) * (n[2]->y - n[0]->y) - (n[2]->x - n[0]->x) * (n[1]->y - n[0]->y);
        if ((d1 < 0) != (d2 < 0)) return 0;
    }
    return rx_rect(r, v[free1], v[(free1 + 1) % 3], v[(free1 + 2) % 3], n[free2]);
}

HRESULT rx_draw(RXDEV *d, int prim, UINT count,''')
