def rd(p): return open(p,'rb').read().decode('latin1')
def wr(p,s): open(p,'wb').write(s.encode('latin1'))
def rep(s,o,n,c=1):
    assert s.count(o)==c,(s.count(o),o[:80]); return s.replace(o,n)
p='src/dx/dxsm.c'; s=rd(p)
s=rep(s,"static struct { const RXSM *p; struct { int slot, c; float k; } ch[4]; int n; struct { int to, from, u, v; } cp[4]; } E;","static struct { struct { int slot, c; float k; } ch[4]; int n; struct { int to, from, u, v; } cp[4]; } E;      /* slot: 0..7 coordinates, 8 the diffuse colour (0..255, b g r a) */")
s=rep(s,"/* before a drawing call: can the texture stages of dxras.c do what this shader does, with the state as it is?  Then they are set. */","/* before a drawing call: can the texture stages of dxras.c do what this shader does, with the state as it is?  Then they are set.\n * 2: and the corners have to go through rx_sm_corners() */")
s=rep(s,"    E.p = p; E.n = 0;\n","    E.n = 0;\n")
s=rep(s,"if (S < 0 || S > (v ? 7 : 8)) return 0; }","if (S < 0 || S > (v ? 7 : 8)) return 0; if (S < 8) { set |= 1 << S; used |= 1 << S; } }")
s=rep(s,"used = 0, plain, any = 0; static int off","used = 0, set = 0, plain, any = 0; static int off")
s=rep(s,"""    if (!v && any && !plain) return 0;           /* the corners are not worked on here */
    if (!v && !any && !p->ntx) return 0;
    r->setmask = 0;
    for (i = 0; i < p->ntx; i++) {               /* one stage for each texture */
        RXSTG *g = &r->s[i]; const RXT *x = d->s.tex[p->tx[i].samp]; int set, clash = 0; INPUT(p->tx[i].in, set)
        if (set == 8) return 0;
        for (k = 0; k < i; k++) if (r->s[k].set == set &&""","""    for (i = 0; i < p->ntx; i++) { INPUT(p->tx[i].in, k) if (k == 8) return 0; }
    for (i = 0; i < p->ntx; i++) {               /* one stage for each texture */
        RXSTG *g = &r->s[i]; const RXT *x = d->s.tex[p->tx[i].samp]; int at, clash = 0; INPUT(p->tx[i].in, at)
        for (k = 0; k < i; k++) if (r->s[k].set == at &&""")
s=rep(s,"""            const int from = set; if (!v) return 0;
            for (set = 7; set >= 0 && used >> set & 1; set--) ;
            if (set < 0) return 0;
            used |= 1 << set; E.cp[E.n].to = set;""","""            const int from = at; for (at = 7; at >= 0 && used >> at & 1; at--) ;
            if (at < 0) return 0;
            used |= 1 << at; E.cp[E.n].to = at;""")
s=rep(s,"g->set = set; r->setmask |= 1 << set; g->temp = 0;","g->set = at; g->temp = 0;")
s=rep(s,"    r->nst = p->ntx; r->fog = 0; return 1;\n","    r->nst = p->ntx; r->setmask = set; r->fog = 0; return plain && !E.n ? 1 : 2;\n")
s=rep(s,"/* the corners rx_sm_vrun() has made, as the stages want them;","#define COLOUR(o, c) (E.ch[c].slot == 8 ? (o).d[at[E.ch[c].c]] * (1.0f / 255.0f) : (o).t[E.ch[c].slot][E.ch[c].c])\n/* the corners as a vertex shader has made them, for the stages;")
s=rep(s,"{ const float v = o[i].t[E.ch[c].slot][E.ch[c].c]; if (!(v","{ const float v = COLOUR(o[i], c); if (!(v")
s=rep(s,"v *= o[i].t[E.ch[c].slot][E.ch[c].c];","v *= COLOUR(o[i], c);")
wr(p,s)
p='src/dx/dxd3d.h'; s=rd(p); s=rep(s,"    const void *sm, *easy; RXLEV","    const void *sm; int easy; RXLEV"); wr(p,s)
p='src/dx/dxres.c'; s=rd(p); s=rep(s,"r->easy = NULL; if (r->sm && !d->hard) if (rx_sm_easy(d)) { r->easy = r->sm; r->sm = NULL;","r->easy = r->sm && !d->hard ? rx_sm_easy(d) : 0; if (r->easy) { r->sm = NULL;"); wr(p,s)
p='src/dx/dxtnl.c'; s=rd(p)
s=rep(s,"    if (d->r.easy && !rx_sm_corners(V, nv)) { d->hard = 1;","    if (d->r.easy == 2 && !rx_sm_corners(V, nv)) { d->hard = 1;")
i=s.index("static void looks("); j=s.index("static UINT ix("); print(s[i:j])
s=s.replace("&s, &size, 3); }","&s, &size, 3); if (!t->sm && d->r.easy == 2) rx_sm_corners(&s, 1); }").replace("vertex(d, t, (UINT)((long)(minv + b) + basev), &f, &size, 3);","{ vertex(d, t, (UINT)((long)(minv + b) + basev), &f, &size, 3); if (!t->sm && d->r.easy == 2) rx_sm_corners(&f, 1); }")
s=rep(s,"&s[k], &dummy, 3);\n","&s[k], &dummy, 3);\n            if (!t->sm && d->r.easy == 2) for (k = 0; k < 3; k++) if (!(o[k]->clip & 0xFFFF && !t->rhw)) rx_sm_corners(&s[k], 1);\n")
s=rep(s,"#define VX(k) (ix(idx, isz, (k)) - minv)\n","""#define VX(k) (ix(idx, isz, (k)) - minv)
    if (!t->sm && d->r.easy == 2) {              /* a pixel shader the texture stages do: all corners first, to see whether that is right (dxsm.c) */
        for (i = 0; i < nv; i++) { NEED(i); LOOKS(i); }
        if (!rx_sm_corners(V, nv)) { d->hard = 1; rx_prepare(d); d->hard = 0; d->dirty = 1; }
    }
""")
wr(p,s)
