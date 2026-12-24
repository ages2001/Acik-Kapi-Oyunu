import re
def rd(p): return open(p,'rb').read().decode('latin1')
def wr(p,s): open(p,'wb').write(s.encode('latin1'))
def rep(s,o,n,c=1):
    assert s.count(o)==c,(s.count(o),o[:80]); return s.replace(o,n)
p='src/dx/dxsm.c'; s=rd(p); nl='\r\n' if '\r\n' in s else '\n'; s=s.replace('\r\n','\n')
s=rep(s,"""    WORD c[256]; struct { int c; float v[4]; } *def; int idef[16][4]; int bdef[16]; WORD hasi, hasb;           /* c: the constant in each place from SMR_C on */
} RXSM;""","""    WORD c[256]; struct { int c; float v[4]; } *def; int idef[16][4]; int bdef[16]; WORD hasi, hasb;           /* c: the constant in each place from SMR_C on */
    int easy, ntx; struct { BYTE samp, in, u, v, carg, aarg; } tx[4]; struct { BYTE in, c, nk, zero, k[4], kc[4]; } ch[4];          /* a shader that only multiplies, see easy() */
} RXSM;""")
s=rep(s,"void rx_sm_free(void *q) {","""/* Many pixel shaders do no more than texture x colour of the corners x
 * constant.  dxras.c does that in whole numbers, several times as fast as
 * registers of 64 floating-point numbers (measured: 40 sprites of ANGLE's on
 * NT 3.1, see rx_sm_easy).  Each component of each register is followed as a
 * product: textures, inputs, constants.  At the end: every channel of the
 * result has at most one input, and each texture is taken as it is (r to r,
 * g to g, b to b, a to a) or by its alpha. */
typedef struct { signed char n; BYTE kind[6], num[6], c[6]; } PROD;     /* n: factors; -1 something else, -2 zero.  kind: 0 texture, 1 input, 2 constant */
static const PROD g_odd = { -1 }, g_none = { -2 };
static PROD times(const PROD *a, const PROD *b)
{
    PROD o; int i;
    if (a->n == -1 || b->n == -1) return g_odd;
    if (a->n == -2 || b->n == -2) return g_none;
    if (a->n + b->n > 6) return g_odd;
    o = *a; for (i = 0; i < b->n; i++) { o.kind[o.n] = b->kind[i]; o.num[o.n] = b->num[i]; o.c[o.n++] = b->c[i]; }
    return o;
}
static PROD value(const RXSM *p, PROD (*r)[4], const SMSRC *s, int c)
{
    PROD o; int k; memset(&o, 0, sizeof o); c = s->sw[c] & 3;
    if (s->neg || s->abs || s->rel) return g_odd;
    if (s->reg < 32) return r[s->reg][c];
    o.n = 1; o.c[0] = (BYTE)c;
    if (s->reg >= SMR_IN && s->reg < SMR_IN + 16) { o.kind[0] = 1; o.num[0] = (BYTE)(s->reg - SMR_IN); return o; }
    if (s->reg < SMR_C || s->reg - SMR_C >= p->nc) return g_odd;
    for (k = p->ndef - 1; k >= 0; k--) if (p->def[k].c == p->c[s->reg - SMR_C]) { const float v = p->def[k].v[c]; if (v == 0) return g_none; if (v == 1.0f) { o.n = 0; return o; } break; }
    o.kind[0] = 2; o.num[0] = (BYTE)(s->reg - SMR_C); return o;
}
static void easy(RXSM *p)
{
    PROD (*r)[4], n[4], a, b, *o; int i, k, c, t, seen[4][4];
    if (p->vs || p->p.flow || p->p.kills || p->p.depth || p->pos || p->relc || p->colours != 1 || p->p.n > 24 || (r = (PROD (*)[4])rx_alloc(33 * sizeof *r)) == NULL) return;
    for (i = 0; i < 33; i++) for (c = 0; c < 4; c++) r[i][c] = g_odd;
    o = r[32];
    for (i = 0; i < p->p.n; i++) {
        const SMI *I = &p->ins[i]; PROD *d = I->d < 32 ? r[I->d] : I->d == SMR_OUT ? o : NULL;
        if (!d || I->pred || I->drel) goto no;
        if (I->op == SH_TEX) {
            a = value(p, r, &I->s[0], 0); b = value(p, r, &I->s[0], 1);
            if (I->spec || a.n != 1 || b.n != 1 || a.kind[0] != 1 || b.kind[0] != 1 || a.num[0] != b.num[0] || I->samp >= 16 || p->kind[I->samp] != 1) goto no;
            for (t = 0; t < p->ntx; t++) if (p->tx[t].samp == I->samp && p->tx[t].in == a.num[0] && p->tx[t].u == a.c[0] && p->tx[t].v == b.c[0]) break;
            if (t == p->ntx) { if (t == 4) goto no; p->tx[t].samp = I->samp; p->tx[t].in = a.num[0]; p->tx[t].u = a.c[0]; p->tx[t].v = b.c[0]; p->ntx++; }
            for (c = 0; c < 4; c++) if (I->mask >> c & 1) { memset(&d[c], 0, sizeof d[c]); d[c].n = 1; d[c].num[0] = (BYTE)t; d[c].c[0] = (BYTE)(I->s[1].sw[c] & 3); }
            continue;
        }
        for (c = 0; c < 4; c++) if (I->mask >> c & 1) {
            n[c] = g_odd;
            switch (I->op) {
            case SH_MOV: n[c] = value(p, r, &I->s[0], c); break;
            case SH_MUL: a = value(p, r, &I->s[0], c); b = value(p, r, &I->s[1], c); n[c] = times(&a, &b); break;
            case SH_ADD: a = value(p, r, &I->s[0], c); b = value(p, r, &I->s[1], c); if (a.n == -2) n[c] = b; else if (b.n == -2) n[c] = a; break;
            case SH_MAD: a = value(p, r, &I->s[0], c); b = value(p, r, &I->s[1], c); a = times(&a, &b); b = value(p, r, &I->s[2], c); if (a.n == -2) n[c] = b; else if (b.n == -2) n[c] = a; break;
            default: break;
            }
        }
        for (c = 0; c < 4; c++) if (I->mask >> c & 1) d[c] = n[c];
    }
    memset(seen, 0, sizeof seen); memset(p->ch, 0, sizeof p->ch);
    for (c = 0; c < 4; c++) {
        p->ch[c].in = 255; if (o[c].n == -1) goto no;
        if (o[c].n == -2) { p->ch[c].zero = 1; continue; }
        for (k = 0; k < o[c].n; k++) switch (o[c].kind[k]) {
        case 0: t = o[c].num[k]; if (seen[t][c] || (o[c].c[k] != c && o[c].c[k] != 3)) goto no; seen[t][c] = o[c].c[k] == 3 ? 2 : 1; break;
        case 1: if (p->ch[c].in != 255) goto no; p->ch[c].in = o[c].num[k]; p->ch[c].c = o[c].c[k]; break;
        default: if (p->ch[c].nk == 4) goto no; p->ch[c].k[p->ch[c].nk] = o[c].num[k]; p->ch[c].kc[p->ch[c].nk++] = o[c].c[k]; break;
        }
    }
    for (t = 0; t < p->ntx; t++) {               /* red, green and blue all with the texture's own, or all with its alpha, or all without it; (a channel that is zero anyway follows the others) */
        int w = -1; for (c = 0; c < 3; c++) if (!p->ch[c].zero) { if (w >= 0 && seen[t][c] != w) goto no; w = seen[t][c]; }
        p->tx[t].carg = (BYTE)(w < 0 ? 0 : w); p->tx[t].aarg = (BYTE)(seen[t][3] != 0);
    }
    p->easy = 1;
no: rx_free(r);
}
void rx_sm_free(void *q) {""")
s=rep(s,"""    p->p.i = p->ins; p->p.vs = p->vs; p->p.ver = v;
    return p;""","""    p->p.i = p->ins; p->p.vs = p->vs; p->p.ver = v;
    easy(p); if (rx_tracing && !p->vs) rx_log("pixel shader %X, %d instructions%s", v, p->p.n, (LPSTR)(p->easy ? ", all of them multiplications" : ""));
    return p;""")
s=rep(s,"static int count(const int *m, int n) {","""
/* ---- the shaders that only multiply ------------------------------------------------------------------ */
static struct { const RXSM *p; struct { int slot, c; float k; } ch[4]; int n; struct { int to, from, u, v; } cp[4]; } E;
/* before a drawing call: can the texture stages of dxras.c do what this shader does, with the state as it is?  Then they are set. */
int rx_sm_easy(RXDEV *d)
{
    RXRS *r = &d->r; const RXSM *p = (const RXSM *)((RXSH *)d->s.ps)->sm, *v = NULL; const DWORD *rs = d->s.rs; int i, k, c, used = 0, plain, any = 0; static int off = -1; float f; char b[4];
    if (off < 0) off = GetEnvironmentVariableA("REX_NOEASY", b, sizeof b) != 0;                 /* (to compare the two) */
    if (off || !p || !p->easy || !r->rt || rx_iswide(r->rt->fmt) || rs[D3DRS_SRGBWRITEENABLE] || (r->fog && p->ver < 0x300) || r->ptsprite) return 0;
    if (d->s.vs && rx_sm_is(((RXSH *)d->s.vs)->sm, 1)) v = (const RXSM *)((RXSH *)d->s.vs)->sm;
    E.p = p; E.n = 0;
    for (i = 0; i < p->ntx; i++) { const RXT *x = d->s.tex[p->tx[i].samp]; if (!x || x->x.nface != 1 || x->x.vol || texkind(x->x.fmt) >= 0 || d->s.smp[p->tx[i].samp][D3DSAMP_SRGBTEXTURE]) return 0; }
    /* where an input comes from: the slots of rx_sm_vrun(), or the places a vertex shader 1.x / 2.x and the fixed pipeline fill */
#define INPUT(R, S) { int m_; S = -1; for (m_ = 0; m_ < p->nin; m_++) if (p->in[m_].reg == (R)) { const int u_ = p->in[m_].usage, x_ = p->in[m_].index; if (v) S = outslot(v, u_, x_); else S = u_ == 5 && x_ < 8 ? x_ : u_ == 10 && !x_ ? 8 : 99; break; } if (S < 0 || S > (v ? 7 : 8)) return 0; }
    if (v) for (i = 0; i < v->nout; i++) if (!APART(v->out[i])) { k = outslot(v, v->out[i].usage, v->out[i].index); if (k > 7) return 0; if (k >= 0) used |= 1 << k; }
    for (c = 0; c < 4; c++) {                    /* the colour of the corners, times what is constant */
        E.ch[c].slot = -1; E.ch[c].k = f = 1.0f; if (p->ch[c].zero) { E.ch[c].k = 0; any = 1; continue; }
        for (i = 0; i < p->ch[c].nk; i++) f *= g_side[0]->last[p->ch[c].k[i]][p->ch[c].kc[i]];
        if (!(f >= 0 && f <= 1.0001f)) return 0;
        E.ch[c].k = f; if (f != 1.0f) any = 1;
        if (p->ch[c].in == 255) continue;
        INPUT(p->ch[c].in, k) E.ch[c].slot = k; E.ch[c].c = p->ch[c].c; any |= 2;
        if (r->flat) return 0;                   /* (which corner counts is another matter for coordinates than for colours) */
    }
    plain = 1; for (c = 0; c < 4; c++) if (E.ch[c].slot != 8 || E.ch[c].c != c || E.ch[c].k != 1.0f) plain = 0;
    if (!v && any && !plain) return 0;           /* the corners are not worked on here */
    if (!v && !any && !p->ntx) return 0;
    r->setmask = 0;
    for (i = 0; i < p->ntx; i++) {               /* one stage for each texture */
        RXSTG *g = &r->s[i]; const RXT *x = d->s.tex[p->tx[i].samp]; int set, clash = 0; INPUT(p->tx[i].in, set)
        if (set == 8) return 0;
        for (k = 0; k < i; k++) if (r->s[k].set == set && (r->s[k].tex->lev[0][0].w != x->x.lev[0][0].w || r->s[k].tex->lev[0][0].h != x->x.lev[0][0].h)) clash = 1;
        if (clash || p->tx[i].u != 0 || p->tx[i].v != 1) {
            const int from = set; if (!v) return 0;
            for (set = 7; set >= 0 && used >> set & 1; set--) ;
            if (set < 0) return 0;
            used |= 1 << set; E.cp[E.n].to = set; E.cp[E.n].from = from; E.cp[E.n].u = p->tx[i].u; E.cp[E.n++].v = p->tx[i].v;
        }
        rx_stage_tex(d, g, i, p->tx[i].samp); g->set = set; r->setmask |= 1 << set; g->temp = 0; g->ckey = 0; r->proj[i] = r->vproj[i] = 0; g->k = 0;
        g->cop = p->tx[i].carg ? 4 : 3; g->aop = p->tx[i].aarg ? 4 : 3; g->ca[0] = g->aa[0] = 1; g->ca[1] = p->tx[i].carg == 2 ? 0x22 : 2; g->aa[1] = 2; g->ca[2] = g->aa[2] = i ? 1 : 0;
        if (!i && !any) { if (g->cop == 4) g->cop = 2; if (g->aop == 4) g->aop = 2; }        /* (nothing but the texture) */
        g->same = g->cop == g->aop && g->ca[1] == g->aa[1];
    }
    r->nst = p->ntx; r->fog = 0; return 1;
}
/* the corners rx_sm_vrun() has made, as the stages want them; 0: a colour beyond 0..1 - the shader itself has to do it */
int rx_sm_corners(RXV *o, UINT n)
{
    UINT i; int k, c; static const BYTE at[4] = { 2, 1, 0, 3 };
    for (i = 0; i < n; i++) for (c = 0; c < 4; c++) if (E.ch[c].slot >= 0) { const float v = o[i].t[E.ch[c].slot][E.ch[c].c]; if (!(v >= -0.0001f && v <= 1.0001f)) return 0; }
    for (i = 0; i < n; i++) {
        float w[4]; DWORD dc = 0;
        for (c = 0; c < 4; c++) { float v = E.ch[c].k; if (E.ch[c].slot >= 0) v *= o[i].t[E.ch[c].slot][E.ch[c].c]; v = v < 0 ? 0 : v > 1.0f ? 255.0f : v * 255.0f; w[at[c]] = v; }
        for (c = 0; c < 4; c++) { o[i].d[c] = w[c]; dc |= (DWORD)rx_f2i(w[c]) << (c * 8); }
        o[i].dc = dc; for (k = 0; k < E.n; k++) { const float u = o[i].t[E.cp[k].from][E.cp[k].u], v = o[i].t[E.cp[k].from][E.cp[k].v]; o[i].t[E.cp[k].to][0] = u; o[i].t[E.cp[k].to][1] = v; }
    }
    return 1;
}
static int count(const int *m, int n) {""")
wr(p,s.replace('\n',nl))

p='src/dx/dxres.c'; s=rd(p); nl='\r\n' if '\r\n' in s else '\n'; s=s.replace('\r\n','\n')
old=s[s.index("        g->tex = x ? &x->x : NULL; g->mag = flt("):s.index("        r->proj[i] = r->vproj[i] = (t[D3DTSS_TEXTURETRANSFORMFLAGS]")]
fn="""/* a stage's texture and how it is read: what the sampler of that number says */
void rx_stage_tex(RXDEV *d, RXSTG *g, int samp)
{
    RXT *x = d->s.tex[samp]; const DWORD *q = d->s.smp[samp]; float b;
"""+re.sub(r'(?m)^        ','    ',old)+"}\n"
s=s.replace(old,"        rx_stage_tex(d, g, i);\n")
s=rep(s,"void rx_prepare(RXDEV *d)\n",fn+"void rx_prepare(RXDEV *d)\n")
s=rep(s,"RXSTG *g = &r->s[i]; RXT *x = s->tex[i]; float b;","RXSTG *g = &r->s[i]; RXT *x = s->tex[i];")
s=rep(s,"const DWORD *t = s->tss[i], *q = s->smp[i]; RXSTG","const DWORD *t = s->tss[i]; RXSTG")
s=rep(s,"""    for (i = 0; i < 8 && !r->sm; i++) {""","""    r->easy = NULL; if (r->sm && !d->hard) { rx_sm_consts(d, r->sm); if (rx_sm_easy(d)) { r->easy = r->sm; r->sm = NULL; r->ps = NULL; rx_ras_begin(r); return; } }
    for (i = 0; i < 8 && !r->sm; i++) {""")
wr(p,s.replace('\n',nl))
p='src/dx/dxsm.c'; s=rd(p); s=s.replace("rx_stage_tex(d, g, i, p->tx[i].samp)","rx_stage_tex(d, g, p->tx[i].samp)"); wr(p,s)

p='src/dx/dxtnl.c'; s=rd(p); nl='\r\n' if '\r\n' in s else '\n'; s=s.replace('\r\n','\n')
s=rep(s,"rx_sm_vrun(((RXSH *)d->s.vs)->sm, V + i, psz + i, (int)n, !d->r.sm);\n    }\n","""rx_sm_vrun(((RXSH *)d->s.vs)->sm, V + i, psz + i, (int)n, !d->r.sm && !d->r.easy);
    }
    if (d->r.easy && !rx_sm_corners(V, nv)) { d->hard = 1; rx_prepare(d); d->hard = 0; d->dirty = 1; }           /* (dxsm.c: this call needs the shader itself) */
""")
wr(p,s.replace('\n',nl))
