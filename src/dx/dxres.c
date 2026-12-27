/*
 * dxres.c - RetroExtender DirectX: what Direct3D 8 and 9 share
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Objects and their reference counts, textures, surfaces, buffers, the
 * device's state with state blocks, back buffers and showing them.  The two
 * interfaces (d3d8.c, d3d9.c) are thin layers over this; Direct3D 8's states
 * are kept in Direct3D 9's form.
 */
#include <stdlib.h>
#include "dxd3d.h"
#include "dxsh.h"
#include "rexlegacy.h"

static float asf(DWORD v) { union { DWORD d; float f; } u; u.d = v; return u.f; }
static DWORD asd(float v) { union { DWORD d; float f; } u; u.f = v; return u.d; }

/* ---- objects ----------------------------------------------------------------- */
void *rx_obj(DWORD size, int type, RXDEV *d, const void *vt)
{
    RXOBJ *o = (RXOBJ *)rx_alloc(size);
    if (!o) return NULL;
    o->vt = vt; o->type = type; o->ref = 1; o->dev = d;
    if (d) rexl_add(&d->o.ref, 1);
    return o;
}
static void rx_dev_free(RXDEV *d);
static void state_free(RXSTATE *s)
{
    int i;
    for (i = 0; i < RX_TEXS; i++) rx_bind((RXOBJ **)&s->tex[i], NULL);
    for (i = 0; i < 16; i++) rx_bind((RXOBJ **)&s->str[i].b, NULL);
    rx_bind((RXOBJ **)&s->ib, NULL); rx_bind((RXOBJ **)&s->decl, NULL); rx_bind(&s->vs, NULL); rx_bind(&s->ps, NULL);
}
static void destroy(RXOBJ *o)
{
    int i, k; RXPRIV *p, *q;
    for (p = o->priv; p; p = q) { q = p->next; if (p->flags & D3DSPD_IUNKNOWN) { IUnknown *u = *(IUnknown **)(p + 1); u->lpVtbl->Release(u); } rx_free(p); }
    switch (o->type) {
    case RXO_SURF: { RXSURF *s = (RXSURF *)o; if (s->l == &s->own) rx_lev_free(&s->own); break; }
    case RXO_TEX: case RXO_CUBE: {
        RXT *t = (RXT *)o;
        for (k = 0; k < 6; k++) for (i = 0; i < RX_LEVELS; i++) { if (t->surf[k][i]) destroy(&t->surf[k][i]->o); rx_lev_free(&t->x.lev[k][i]); }
        break; }
    case RXO_VB: case RXO_IB: rx_free(((RXBUF *)o)->p); break;
    case RXO_DECL: rx_free(((RXDECL *)o)->e); break;
    case RXO_VS: case RXO_PS: rx_sh_free((RXSH *)o); break;
    case RXO_SBLK: state_free(&((RXSBLK *)o)->s); break;
    case RXO_SWAP: for (i = 0; i < 4; i++) rx_bind((RXOBJ **)&((RXSWAP *)o)->bb[i], NULL); break;
    default: break;
    }
    rx_free(o);
}
ULONG rx_addref(void *p)
{
    RXOBJ *o = (RXOBJ *)p; long n;
    if (o->type == RXO_SURF && ((RXSURF *)o)->tex) return rx_addref(((RXSURF *)o)->tex);          /* a level lives and dies with its texture */
    n = rexl_add(&o->ref, 1);
    if (n == 1 && o->dev && &o->dev->o != o) rexl_add(&o->dev->o.ref, 1);
    return (ULONG)n;
}
ULONG rx_release(void *p)
{
    RXOBJ *o = (RXOBJ *)p; long n; RXDEV *d;
    if (o->type == RXO_SURF && ((RXSURF *)o)->tex) return rx_release(((RXSURF *)o)->tex);
    if (o->ref <= 0) return 0;
    n = rexl_add(&o->ref, -1);
    if (n) return (ULONG)n;
    if (o->type == RXO_DEV) { rx_dev_free((RXDEV *)o); return 0; }
    d = o->dev;
    if (!o->iref) destroy(o);
    if (d) rx_release(d);
    return 0;
}
/* the device's own references: the object stays while either side holds it
 * (a level of a texture: the texture stays) */
static RXOBJ *holder(RXOBJ *o) { return o->type == RXO_SURF && ((RXSURF *)o)->tex ? &((RXSURF *)o)->tex->o : o; }
void rx_bind(RXOBJ **slot, RXOBJ *n)
{
    RXOBJ *o = *slot;
    if (o == n) return;
    if (n) rexl_add(&holder(n)->iref, 1);
    *slot = n;
    if (!o) return;
    o = holder(o);
    if (!rexl_add(&o->iref, -1) && o->ref <= 0) destroy(o);
}
HRESULT rx_setpriv(RXOBJ *o, const GUID *g, const void *v, DWORD n, DWORD fl)
{
    RXPRIV *p;
    rx_freepriv(o, g);
    if (!v || ((fl & D3DSPD_IUNKNOWN) && n != sizeof(void *))) return D3DERR_INVALIDCALL;
    p = (RXPRIV *)rx_alloc(sizeof *p + n); if (!p) return E_OUTOFMEMORY;
    p->id = *g; p->size = n; p->flags = fl; memcpy(p + 1, (fl & D3DSPD_IUNKNOWN) ? (const void *)&v : v, n);
    if (fl & D3DSPD_IUNKNOWN) { IUnknown *u = (IUnknown *)v; u->lpVtbl->AddRef(u); }
    p->next = o->priv; o->priv = p;
    return D3D_OK;
}
HRESULT rx_getpriv(RXOBJ *o, const GUID *g, void *v, DWORD *n)
{
    RXPRIV *p;
    if (!n) return D3DERR_INVALIDCALL;
    for (p = o->priv; p; p = p->next) if (!memcmp(&p->id, g, sizeof *g)) {
        DWORD have = *n; *n = p->size;
        if (!v) return D3D_OK;
        if (have < p->size) return D3DERR_MOREDATA;
        if (p->flags & D3DSPD_IUNKNOWN) { IUnknown *u = *(IUnknown **)(p + 1); u->lpVtbl->AddRef(u); }
        memcpy(v, p + 1, p->size); return D3D_OK;
    }
    return D3DERR_NOTFOUND;
}
HRESULT rx_freepriv(RXOBJ *o, const GUID *g)
{
    RXPRIV **pp = &o->priv, *p;
    for (; (p = *pp) != NULL; pp = &p->next) if (!memcmp(&p->id, g, sizeof *g)) {
        *pp = p->next; if (p->flags & D3DSPD_IUNKNOWN) { IUnknown *u = *(IUnknown **)(p + 1); u->lpVtbl->Release(u); } rx_free(p); return D3D_OK;
    }
    return D3DERR_NOTFOUND;
}

/* ---- formats --------------------------------------------------------------- */
int rx_can_target(DWORD f) { return (rx_smlevel >= 20 && (f == RXF_A2R10G10B10 || f == RXF_A2B10G10R10 || f == RXF_G16R16 || f == RXF_A16B16G16R16 || (f >= RXF_R16F && f <= RXF_A32B32G32R32F))) || f == RXF_X8R8G8B8 || f == RXF_A8R8G8B8 || f == RXF_R5G6B5 || f == RXF_X1R5G5B5 || f == RXF_A1R5G5B5; }
int rx_can_texture(DWORD f) { return rx_isdxt(f) || (rx_fmt(f) && (rx_smlevel >= 20 || (f != RXF_V8U8 && !rx_iswide(f)))); }

/* ---- surfaces and textures ---------------------------------------------------- */
RXSURF *rx_surf(RXDEV *d, DWORD fmt, UINT w, UINT h, DWORD usage, DWORD pool, int lockable, const void *vt)
{
    RXSURF *s = (RXSURF *)rx_obj(sizeof *s, RXO_SURF, d, vt);
    if (!s) return NULL;
    s->usage = usage; s->pool = pool; s->lockable = lockable; s->l = &s->own;
    if (!rx_lev_init(&s->own, fmt, (int)w, (int)h)) { rx_release(s); return NULL; }
    return s;
}
HRESULT rx_tex_new(RXDEV *d, int cube, UINT w, UINT h, UINT n, DWORD usage, DWORD fmt, DWORD pool, const void *vt, RXT **out)
{
    RXT *t; int f, i, full = 1; UINT a = RX_MAX(w, h);
    *out = NULL;
    if (!w || !h || w > 2048 || h > 2048) return D3DERR_INVALIDCALL;
    if (usage & D3DUSAGE_DEPTHSTENCIL ? !rx_isdepth(fmt) || rx_smlevel < 20 : !rx_can_texture(fmt)) { rx_once("texture format not supported"); if (rx_tracing) rx_log("  format %lX, usage %lX", fmt, usage); return D3DERR_INVALIDCALL; }
    if ((rx_iswide(fmt) || rx_isdepth(fmt)) && !rx_sm_ready()) return E_OUTOFMEMORY;
    if ((usage & D3DUSAGE_RENDERTARGET) && (!rx_can_target(fmt) || pool != D3DPOOL_DEFAULT)) return D3DERR_INVALIDCALL;
    if (usage & D3DUSAGE_DEPTHSTENCIL && (cube || pool != D3DPOOL_DEFAULT)) return D3DERR_INVALIDCALL;
    if (rx_isdxt(fmt) && ((w & 3) || (h & 3)) && w > 3 && h > 3) return D3DERR_INVALIDCALL;
    while (a > 1) { a >>= 1; full++; }
    if (usage & D3DUSAGE_AUTOGENMIPMAP) { if (n > 1) return D3DERR_INVALIDCALL; n = 1; }          /* (CheckDeviceFormat said D3DOK_NOAUTOGEN) */
    if (!n || n > (UINT)full) n = (UINT)full;
    t = (RXT *)rx_obj(sizeof *t, cube ? RXO_CUBE : RXO_TEX, d, vt); if (!t) return E_OUTOFMEMORY;
    t->usage = usage; t->pool = pool; t->w = (int)w; t->h = (int)h; t->x.fmt = fmt; t->x.nlev = (int)n; t->x.nface = cube ? 6 : 1; t->agf = D3DTEXF_LINEAR;
    for (f = 0; f < t->x.nface; f++) for (i = 0; i < (int)n; i++)
        if (!rx_lev_init(&t->x.lev[f][i], fmt, RX_MAX((int)w >> i, 1), RX_MAX((int)h >> i, 1))) { rx_release(t); return D3DERR_OUTOFVIDEOMEMORY; }
    *out = t;
    return D3D_OK;
}
/* a volume: its slices lie one below the other in each level */
HRESULT rx_vol_new(RXDEV *d, UINT w, UINT h, UINT dp, UINT n, DWORD usage, DWORD fmt, DWORD pool, const void *vt, RXT **out)
{
    RXT *t; int i, full = 1; UINT a = RX_MAX(RX_MAX(w, h), dp);
    *out = NULL;
    if (!w || !h || !dp || w > 512 || h > 512 || dp > 512 || !rx_can_texture(fmt) || usage & (D3DUSAGE_RENDERTARGET | D3DUSAGE_DEPTHSTENCIL)) return D3DERR_INVALIDCALL;
    if (rx_iswide(fmt) && !rx_sm_ready()) return E_OUTOFMEMORY;
    while (a > 1) { a >>= 1; full++; }
    if (!n || n > (UINT)full) n = (UINT)full;
    t = (RXT *)rx_obj(sizeof *t, RXO_TEX, d, vt); if (!t) return E_OUTOFMEMORY;
    t->usage = usage; t->pool = pool; t->w = (int)w; t->h = (int)h; t->x.fmt = fmt; t->x.nlev = (int)n; t->x.nface = 1; t->x.vol = (int)dp; t->agf = D3DTEXF_LINEAR;
    for (i = 0; i < (int)n; i++) if (!rx_lev_init(&t->x.lev[0][i], fmt, RX_MAX((int)w >> i, 1), (rx_isdxt(fmt) ? (RX_MAX((int)h >> i, 1) + 3) & ~3 : RX_MAX((int)h >> i, 1)) * RX_MAX((int)dp >> i, 1))) { rx_release(t); return D3DERR_OUTOFVIDEOMEMORY; }
    *out = t;
    return D3D_OK;
}
RXSURF *rx_tex_surf(RXT *t, int face, UINT lv, const void *vt)        /* no reference added */
{
    RXSURF *s;
    if (face >= t->x.nface || lv >= (UINT)t->x.nlev) return NULL;
    s = t->surf[face][lv];
    if (!s) {
        s = (RXSURF *)rx_alloc(sizeof *s); if (!s) return NULL;
        s->o.vt = vt; s->o.type = RXO_SURF; s->o.dev = t->o.dev; s->tex = t; s->cont = &t->o; s->face = face; s->level = (int)lv;
        s->l = &t->x.lev[face][lv]; s->usage = t->usage; s->pool = t->pool; s->lockable = t->pool != D3DPOOL_DEFAULT || (t->usage & D3DUSAGE_DYNAMIC);
        t->surf[face][lv] = s;
    }
    return s;
}
static void image(const RXLEV *l, const DWORD *pal, RXIMG *i) { i->bits = l->bits; i->pitch = l->pitch; i->w = l->w; i->h = l->h; i->fmt = l->fmt; i->pal = pal; }
HRESULT rx_lock(RXLEV *l, D3DLOCKED_RECT *o, const RECT *r)
{
    int x = 0, y = 0;
    if (!o) return D3DERR_INVALIDCALL;
    if (r) {
        x = r->left; y = r->top;
        if (x < 0 || y < 0 || r->right > l->w || r->bottom > l->h || r->right <= x || r->bottom <= y) { o->pBits = NULL; o->Pitch = 0; return D3DERR_INVALIDCALL; }
    }
    o->Pitch = l->pitch;
    if (rx_isdxt(l->fmt)) o->pBits = l->bits + y / 4 * l->pitch + x / 4 * (l->fmt == RXF_DXT(1) ? 8 : 16);
    else { const RXFMT *f = rx_fmt(l->fmt); o->pBits = l->bits + y * l->pitch + x * (f ? f->bits : 32) / 8; }
    return D3D_OK;
}
HRESULT rx_surf_lock(RXSURF *s, D3DLOCKED_RECT *o, const RECT *r, DWORD fl)
{
    HRESULT h;
    if (!s->lockable || s->locked || s->dc || rx_isdepth(s->l->fmt)) { if (o) { o->pBits = NULL; o->Pitch = 0; } return D3DERR_INVALIDCALL; }
    h = rx_lock(s->l, o, r);
    if (h == D3D_OK) { s->locked = 1; s->ronly = (fl & D3DLOCK_READONLY) != 0; }
    return h;
}
HRESULT rx_surf_unlock(RXSURF *s)
{
    if (!s->locked) return D3DERR_INVALIDCALL;
    s->locked = 0; if (!s->ronly) s->l->dirty = 1;
    return D3D_OK;
}
HRESULT rx_surf_getdc(RXSURF *s, HDC *dc)
{
    RXIMG m; DWORD f = s->l->fmt;
    if (!dc) return D3DERR_INVALIDCALL;
    if (s->dc || s->locked || !s->lockable || !(f == RXF_X8R8G8B8 || f == RXF_R5G6B5 || f == RXF_X1R5G5B5 || f == RXF_R8G8B8 || f == RXF_A8R8G8B8)) return D3DERR_INVALIDCALL;
    image(s->l, NULL, &m); s->dc = rx_dc_open(&m, &s->dcb, &s->dcm); *dc = s->dc;
    return s->dc ? D3D_OK : D3DERR_INVALIDCALL;
}
HRESULT rx_surf_reldc(RXSURF *s, HDC dc)
{
    RXIMG m;
    if (!s->dc || dc != s->dc) return D3DERR_INVALIDCALL;
    image(s->l, NULL, &m); rx_dc_close(s->dc, s->dcb, s->dcm, &m, 1); s->dc = NULL; s->l->dirty = 1;
    return D3D_OK;
}
HRESULT rx_blt(RXLEV *d, const RECT *dr, RXLEV *s, const RECT *sr, int filter)
{
    RXIMG a, b;
    image(d, NULL, &a); image(s, NULL, &b);
    if (!rx_copy(&a, dr, &b, sr, filter)) return D3DERR_INVALIDCALL;
    d->dirty = 1;
    return D3D_OK;
}
HRESULT rx_tex_update(RXT *s, RXT *d)
{
    int f, i, k = 0;
    if (s->x.fmt != d->x.fmt || s->x.nface != d->x.nface) return D3DERR_INVALIDCALL;
    while (k < s->x.nlev && (s->x.lev[0][k].w != d->x.lev[0][0].w || s->x.lev[0][k].h != d->x.lev[0][0].h)) k++;
    if (k >= s->x.nlev) return D3DERR_INVALIDCALL;
    for (f = 0; f < d->x.nface; f++) for (i = 0; i < d->x.nlev && i + k < s->x.nlev; i++) {
        RXLEV *a = &d->x.lev[f][i], *b = &s->x.lev[f][i + k];
        memcpy(a->bits, b->bits, a->pitch * rx_rows(a->fmt, a->h)); a->dirty = 1;
    }
    return D3D_OK;
}
RXBUF *rx_buf(RXDEV *d, int type, UINT size, DWORD usage, DWORD fvf, DWORD fmt, DWORD pool, const void *vt)
{
    RXBUF *b = (RXBUF *)rx_obj(sizeof *b, type, d, vt);
    if (!b) return NULL;
    b->size = size; b->usage = usage; b->fvf = fvf; b->fmt = fmt; b->pool = pool; b->p = (BYTE *)rx_alloc(size + 16);
    if (!b->p) { rx_release(b); return NULL; }
    return b;
}

RXDECL *rx_decl(RXDEV *d, const D3DVERTEXELEMENT9 *e, int n, DWORD fvf, const void *vt)
{
    RXDECL *v = (RXDECL *)rx_obj(sizeof *v, RXO_DECL, d, vt); if (!v) return NULL;
    v->e = (D3DVERTEXELEMENT9 *)rx_alloc((n + 1) * sizeof *e); if (!v->e) { rx_release(v); return NULL; }
    memcpy(v->e, e, n * sizeof *e); v->n = n; v->fvf = fvf;
    return v;
}

/* ---- the device's state ------------------------------------------------------- */
static const struct { BYTE n; BYTE f; float v; DWORD d; } g_def[] = {          /* what is not 0 at the start; f: v counts */
    { D3DRS_ZENABLE, 0, 0, 0 }, { D3DRS_FILLMODE, 0, 0, 3 }, { D3DRS_SHADEMODE, 0, 0, 2 }, { D3DRS_ZWRITEENABLE, 0, 0, 1 }, { D3DRS_LASTPIXEL, 0, 0, 1 },
    { D3DRS_SRCBLEND, 0, 0, 2 }, { D3DRS_DESTBLEND, 0, 0, 1 }, { D3DRS_CULLMODE, 0, 0, 3 }, { D3DRS_ZFUNC, 0, 0, 4 }, { D3DRS_ALPHAFUNC, 0, 0, 8 },
    { D3DRS_FOGEND, 1, 1.0f, 0 }, { D3DRS_FOGDENSITY, 1, 1.0f, 0 }, { D3DRS_STENCILFAIL, 0, 0, 1 }, { D3DRS_STENCILZFAIL, 0, 0, 1 }, { D3DRS_STENCILPASS, 0, 0, 1 },
    { D3DRS_STENCILFUNC, 0, 0, 8 }, { D3DRS_STENCILMASK, 0, 0, 0xFFFFFFFFUL }, { D3DRS_STENCILWRITEMASK, 0, 0, 0xFFFFFFFFUL }, { D3DRS_TEXTUREFACTOR, 0, 0, 0xFFFFFFFFUL },
    { D3DRS_CLIPPING, 0, 0, 1 }, { D3DRS_LIGHTING, 0, 0, 1 }, { D3DRS_COLORVERTEX, 0, 0, 1 }, { D3DRS_LOCALVIEWER, 0, 0, 1 }, { D3DRS_DIFFUSEMATERIALSOURCE, 0, 0, 1 },
    { D3DRS_SPECULARMATERIALSOURCE, 0, 0, 2 }, { D3DRS_POINTSIZE, 1, 1.0f, 0 }, { D3DRS_POINTSIZE_MIN, 1, 1.0f, 0 }, { D3DRS_POINTSCALE_A, 1, 1.0f, 0 },
    { D3DRS_MULTISAMPLEANTIALIAS, 0, 0, 1 }, { D3DRS_MULTISAMPLEMASK, 0, 0, 0xFFFFFFFFUL }, { D3DRS_POINTSIZE_MAX, 1, 64.0f, 0 }, { D3DRS_COLORWRITEENABLE, 0, 0, 15 },
    { D3DRS_BLENDOP, 0, 0, 1 }, { D3DRS_POSITIONDEGREE, 0, 0, 3 }, { D3DRS_NORMALDEGREE, 0, 0, 1 }, { D3DRS_MINTESSELLATIONLEVEL, 1, 1.0f, 0 }, { D3DRS_MAXTESSELLATIONLEVEL, 1, 1.0f, 0 },
    { D3DRS_ADAPTIVETESS_Z, 1, 1.0f, 0 }, { D3DRS_CCW_STENCILFAIL, 0, 0, 1 }, { D3DRS_CCW_STENCILZFAIL, 0, 0, 1 }, { D3DRS_CCW_STENCILPASS, 0, 0, 1 }, { D3DRS_CCW_STENCILFUNC, 0, 0, 8 },
    { 190, 0, 0, 15 }, { 191, 0, 0, 15 }, { 192, 0, 0, 15 }, { D3DRS_BLENDFACTOR, 0, 0, 0xFFFFFFFFUL },
    { D3DRS_SRCBLENDALPHA, 0, 0, 2 }, { D3DRS_DESTBLENDALPHA, 0, 0, 1 }, { D3DRS_BLENDOPALPHA, 0, 0, 1 }, { D3DRS_PATCHEDGESTYLE, 0, 0, 0 }
};
void rx_state_init(RXDEV *d)
{
    RXSTATE *s = &d->s; int i, k;
    state_free(s); memset(s, 0, sizeof *s);
    for (i = 0; i < (int)(sizeof g_def / sizeof g_def[0]); i++) s->rs[g_def[i].n] = g_def[i].f ? asd(g_def[i].v) : g_def[i].d;
    s->rs[D3DRS_ZENABLE] = d->ds ? 1 : 0;
    for (i = 0; i < 8; i++) {
        s->tss[i][D3DTSS_COLOROP] = i ? 1 : 4; s->tss[i][D3DTSS_ALPHAOP] = i ? 1 : 2; s->tss[i][D3DTSS_COLORARG1] = s->tss[i][D3DTSS_ALPHAARG1] = 2;
        s->tss[i][D3DTSS_COLORARG2] = s->tss[i][D3DTSS_ALPHAARG2] = 1; s->tss[i][D3DTSS_COLORARG0] = s->tss[i][D3DTSS_ALPHAARG0] = 1;
        s->tss[i][D3DTSS_RESULTARG] = 1; s->tss[i][D3DTSS_TEXCOORDINDEX] = (DWORD)i;
    }
    for (i = 0; i < RX_TEXS; i++) { s->smp[i][D3DSAMP_ADDRESSU] = s->smp[i][D3DSAMP_ADDRESSV] = s->smp[i][D3DSAMP_ADDRESSW] = 1; s->smp[i][D3DSAMP_MAGFILTER] = s->smp[i][D3DSAMP_MINFILTER] = 1; s->smp[i][D3DSAMP_MAXANISOTROPY] = 1; }
    for (i = 0; i < 266; i++) for (k = 0; k < 4; k++) ((float *)&s->xf[i])[k * 5] = 1.0f;
    s->vp.Width = (DWORD)d->rt->l->w; s->vp.Height = (DWORD)d->rt->l->h; s->vp.MaxZ = 1.0f;
    SetRect(&s->sc, 0, 0, d->rt->l->w, d->rt->l->h);
    for (i = 0; i < 16; i++) s->str[i].freq = 1;
    d->dirty = 1;
}
#define ST (d->rec ? &d->rec->s : &d->s)
#define MARK(f) if (d->rec) d->rec->m.f = 1; else d->dirty = 1
void rx_rs(RXDEV *d, DWORD n, DWORD v) { if (n < 210) { ST->rs[n] = v; MARK(rs[n]); } }
void rx_tss(RXDEV *d, DWORD s, DWORD n, DWORD v) { if (s < 8 && n < 33) { ST->tss[s][n] = v; MARK(tss[s][n]); } }
void rx_smp(RXDEV *d, DWORD s, DWORD n, DWORD v) { if (s < RX_TEXS && n < 14) { ST->smp[s][n] = v; MARK(smp[s][n]); } }
void rx_tss_smp(RXDEV *d, DWORD s, DWORD n, DWORD v)
{
    int old = d->ver < 8;                        /* version 6 and 7 have filter numbers of their own: mag 1 point 2 linear 3 and 4 cubic 5 anisotropic, mip 1 none 2 point 3 linear */
    switch (n) {
    case 12: if (old) { rx_smp(d, s, D3DSAMP_ADDRESSU, v); rx_smp(d, s, D3DSAMP_ADDRESSV, v); rx_tss(d, s, 13, v); rx_tss(d, s, 14, v); } break;
    case 13: rx_smp(d, s, D3DSAMP_ADDRESSU, v); break;
    case 14: rx_smp(d, s, D3DSAMP_ADDRESSV, v); break;
    case 15: rx_smp(d, s, D3DSAMP_BORDERCOLOR, v); break;
    case 16: rx_smp(d, s, D3DSAMP_MAGFILTER, old ? (v == 1 ? 1 : 2) : v); break;
    case 17: rx_smp(d, s, D3DSAMP_MINFILTER, old ? (v == 1 ? 1 : 2) : v); break;
    case 18: rx_smp(d, s, D3DSAMP_MIPFILTER, old && v ? v - 1 : v); break;
    case 19: rx_smp(d, s, D3DSAMP_MIPMAPLODBIAS, v); break;
    case 20: rx_smp(d, s, D3DSAMP_MAXMIPLEVEL, v); break;
    case 21: rx_smp(d, s, D3DSAMP_MAXANISOTROPY, v); break;
    case 25: if (!old) rx_smp(d, s, D3DSAMP_ADDRESSW, v); break;
    default: break;
    }
}
void rx_tex(RXDEV *d, DWORD s, RXT *t) { if (s < RX_TEXS) { rx_bind((RXOBJ **)&ST->tex[s], (RXOBJ *)t); MARK(tex[s]); } }
int rx_xfi(DWORD st) { return st == 2 ? RXXF_VIEW : st == 3 ? RXXF_PROJ : st >= 16 && st < 24 ? RXXF_TEX + (int)st - 16 : st >= 256 && st < 512 ? RXXF_WORLD + (int)st - 256 : -1; }
HRESULT rx_xf(RXDEV *d, DWORD st, const D3DMATRIX *m, int mul)
{
    int i = rx_xfi(st);
    if (!m) return D3DERR_INVALIDCALL;
    if (i < 0) return D3D_OK;
    if (mul) { D3DMATRIX t; rx_mmul(&t, m, &d->s.xf[i]); ST->xf[i] = t; } else ST->xf[i] = *m;
    MARK(xf[i]);
    return D3D_OK;
}
RXLIGHT *rx_light(RXSTATE *s, DWORD ix, int make)
{
    int i;
    for (i = 0; i < s->nlt; i++) if (s->lt[i].idx == ix) return &s->lt[i];
    if (!make || s->nlt >= RX_LIGHTS) return NULL;
    memset(&s->lt[i], 0, sizeof s->lt[i]); s->lt[i].idx = ix; s->nlt++;
    s->lt[i].l.Type = D3DLIGHT_DIRECTIONAL; s->lt[i].l.Diffuse.r = s->lt[i].l.Diffuse.g = s->lt[i].l.Diffuse.b = 1.0f; s->lt[i].l.Direction.z = 1.0f;
    return &s->lt[i];
}

/* ---- state blocks --------------------------------------------------------------- */
void rx_mask_type(RXMASK *m, int type)           /* 1 all, 2 pixel state, 3 vertex state */
{
    static const BYTE px[] = { 7, 8, 9, 14, 15, 16, 19, 20, 23, 24, 25, 26, 27, 36, 37, 38, 52, 53, 54, 55, 56, 57, 58, 59, 60, 128, 129, 130, 131, 132, 133, 134, 135, 168, 171, 174, 175, 176,
                               185, 186, 187, 188, 189, 190, 191, 192, 193, 194, 195, 198, 199, 200, 201, 202, 203, 204, 205, 206, 207, 208, 209 };
    static const BYTE vx[] = { 9, 22, 28, 29, 34, 35, 36, 37, 38, 48, 136, 137, 139, 140, 141, 142, 143, 145, 146, 147, 148, 151, 152, 154, 155, 156, 157, 158, 159, 160, 161, 162, 163, 166, 167, 170,
                               172, 173, 178, 179, 180, 181, 182, 183, 184 };
    int i;
    if (type == 1) { memset(m, 1, sizeof *m); return; }
    memset(m, 0, sizeof *m);
    if (type == 2) {
        for (i = 0; i < (int)sizeof px; i++) m->rs[px[i]] = 1;
        memset(m->tss, 1, sizeof m->tss); memset(m->smp, 1, sizeof m->smp); m->ps = 1; memset(m->pc, 1, sizeof m->pc); memset(m->pi, 1, sizeof m->pi); memset(m->pb, 1, sizeof m->pb);
    } else {
        for (i = 0; i < (int)sizeof vx; i++) m->rs[vx[i]] = 1;
        for (i = 0; i < 8; i++) m->tss[i][D3DTSS_TEXCOORDINDEX] = m->tss[i][D3DTSS_TEXTURETRANSFORMFLAGS] = 1;
        m->lt = m->decl = m->vs = 1; memset(m->vc, 1, sizeof m->vc); memset(m->vi, 1, sizeof m->vi); memset(m->vb, 1, sizeof m->vb);
    }
}
static void move(RXSTATE *d, const RXSTATE *s, const RXMASK *m)
{
    int i, k;
#define CPY(f) d->f = s->f
#define CPM(f) memcpy(&d->f, &s->f, sizeof d->f)
    for (i = 0; i < 210; i++) if (m->rs[i]) CPY(rs[i]);
    for (i = 0; i < 8; i++) for (k = 0; k < 33; k++) if (m->tss[i][k]) CPY(tss[i][k]);
    for (i = 0; i < RX_TEXS; i++) { for (k = 0; k < 14; k++) if (m->smp[i][k]) CPY(smp[i][k]); if (m->tex[i]) rx_bind((RXOBJ **)&d->tex[i], (RXOBJ *)s->tex[i]); }
    for (i = 0; i < 266; i++) if (m->xf[i]) CPY(xf[i]);
    if (m->mat) CPY(mat); if (m->vp) CPY(vp); if (m->sc) CPY(sc);
    for (i = 0; i < 6; i++) if (m->clip[i]) CPM(clip[i]);
    for (i = 0; i < 16; i++) {
        if (m->str[i]) { rx_bind((RXOBJ **)&d->str[i].b, (RXOBJ *)s->str[i].b); CPY(str[i].off); CPY(str[i].stride); CPY(str[i].freq); }
        if (m->vi[i]) CPM(vi[i]); if (m->pi[i]) CPM(pi[i]); if (m->vb[i]) CPY(vb[i]); if (m->pb[i]) CPY(pb[i]);
    }
    if (m->ib) { rx_bind((RXOBJ **)&d->ib, (RXOBJ *)s->ib); CPY(ibase); }
    if (m->decl) { rx_bind((RXOBJ **)&d->decl, (RXOBJ *)s->decl); CPY(fvf); }
    if (m->vs) { rx_bind(&d->vs, s->vs); CPY(vsh); } if (m->ps) { rx_bind(&d->ps, s->ps); CPY(psh); }
    for (i = 0; i < 256; i++) if (m->vc[i]) CPM(vc[i]);
    for (i = 0; i < 224; i++) if (m->pc[i]) CPM(pc[i]);
    if (m->lt) { memcpy(d->lt, s->lt, sizeof d->lt); d->nlt = s->nlt; }
}
void rx_capture(RXDEV *d, RXSBLK *b) { move(&b->s, &d->s, &b->m); }
void rx_apply(RXDEV *d, RXSBLK *b) { move(ST, &b->s, &b->m); d->dirty = 1; }

/* ---- the drawing state from it all ------------------------------------------------ */
#define RS(n) (d->s.rs[n])
static int flt(DWORD f) { return f == 2 || f == 3 || f == 6 || f == 7 ? 2 : 1; }
/* a stage's texture and how it is read: what the sampler of that number says */
void rx_stage_tex(RXDEV *d, RXSTG *g, int samp)
{
    RXT *x = d->s.tex[samp]; const DWORD *q = d->s.smp[samp]; float b;
    g->tex = x ? &x->x : NULL; g->mag = flt(q[D3DSAMP_MAGFILTER]); g->min = flt(q[D3DSAMP_MINFILTER]); g->mip = q[D3DSAMP_MIPFILTER] > 1 ? 2 : (int)q[D3DSAMP_MIPFILTER];
    g->au = (int)q[D3DSAMP_ADDRESSU]; g->av = (int)q[D3DSAMP_ADDRESSV]; g->border = q[D3DSAMP_BORDERCOLOR]; b = asf(q[D3DSAMP_MIPMAPLODBIAS]); g->bias16 = b > 15 ? 240 : b < -15 ? -240 : rx_f2i(b * 16.0f);
    g->top = RX_MAX((int)q[D3DSAMP_MAXMIPLEVEL], x ? x->lod : 0);
    g->ckey = x && x->x.keyed;
    if (x && x->x.fmt == RXF_P8 && d->ver >= 8) {   /* (a texture that always comes with its own palette is taken apart once) */
        RXPAL *p = d->curpal < d->npal ? d->pals[d->curpal] : NULL; DWORD v = 0x10000UL + (p ? p->seq : 0);
        x->x.pal = p ? p->x : d->palx; if (x->agf != v) { int f, l; x->agf = v; for (f = 0; f < x->x.nface; f++) for (l = 0; l < x->x.nlev; l++) x->x.lev[f][l].dirty = 1; } }
}
void rx_prepare(RXDEV *d)
{
    RXRS *r = &d->r; const RXSTATE *s = &d->s; int i, k; const D3DVIEWPORT9 *v = &s->vp;
    d->dirty = 0;
    r->rt = d->rt->l; r->zb = d->ds && d->ds->l->w >= d->rt->l->w && d->ds->l->h >= d->rt->l->h ? d->ds->l : NULL;
    r->clip.left = (long)v->X; r->clip.top = (long)v->Y; r->clip.right = RX_MIN((long)(v->X + v->Width), r->rt->w); r->clip.bottom = RX_MIN((long)(v->Y + v->Height), r->rt->h);
    if (RS(D3DRS_SCISSORTESTENABLE)) { r->clip.left = RX_MAX(r->clip.left, s->sc.left); r->clip.top = RX_MAX(r->clip.top, s->sc.top); r->clip.right = RX_MIN(r->clip.right, s->sc.right); r->clip.bottom = RX_MIN(r->clip.bottom, s->sc.bottom); }
    r->ztest = RS(D3DRS_ZENABLE) && r->zb; r->zwrite = r->ztest && RS(D3DRS_ZWRITEENABLE); r->zfunc = (int)RS(D3DRS_ZFUNC); r->zbias = asf(RS(D3DRS_DEPTHBIAS)); r->zslope = asf(RS(D3DRS_SLOPESCALEDEPTHBIAS));
    if (d->ver <= 8 && RS(47)) { r->zbias = (float)RS(47) * (-1.0f / 65536.0f); r->zslope = -(float)RS(47); }       /* D3DRS_ZBIAS, 0 to 16: that much nearer */
    r->stencil = RS(D3DRS_STENCILENABLE) && r->zb && d->ds->l->fmt == RXF_D24S8; r->twoside = RS(D3DRS_TWOSIDEDSTENCILMODE) != 0;
    for (i = 0; i < 2; i++) {
        int b = i ? D3DRS_CCW_STENCILFAIL : D3DRS_STENCILFAIL;
        r->st[i].fail = (int)RS(b); r->st[i].zfail = (int)RS(b + 1); r->st[i].pass = (int)RS(b + 2); r->st[i].func = (int)RS(b + 3);
        r->st[i].ref = (int)(RS(D3DRS_STENCILREF) & 0xFF); r->st[i].mask = (int)(RS(D3DRS_STENCILMASK) & 0xFF); r->st[i].wmask = (int)(RS(D3DRS_STENCILWRITEMASK) & 0xFF);
    }
    r->atest = RS(D3DRS_ALPHATESTENABLE) ? (int)RS(D3DRS_ALPHAFUNC) : 0; r->aref = (int)(RS(D3DRS_ALPHAREF) & 0xFF);
    r->blend = RS(D3DRS_ALPHABLENDENABLE) != 0; r->sb = (int)RS(D3DRS_SRCBLEND); r->db = (int)RS(D3DRS_DESTBLEND); r->bop = (int)RS(D3DRS_BLENDOP); r->bfac = RS(D3DRS_BLENDFACTOR);
    if (RS(D3DRS_SEPARATEALPHABLENDENABLE)) { r->sba = (int)RS(D3DRS_SRCBLENDALPHA); r->dba = (int)RS(D3DRS_DESTBLENDALPHA); r->bopa = (int)RS(D3DRS_BLENDOPALPHA); } else r->bopa = 0;
    k = (int)RS(D3DRS_COLORWRITEENABLE); r->cwm = ((k & 1) ? 0xFF0000UL : 0) | ((k & 2) ? 0xFF00 : 0) | ((k & 4) ? 0xFF : 0) | ((k & 8) ? 0xFF000000UL : 0);
    r->fog = 0; r->fogc = RS(D3DRS_FOGCOLOR);
    if (RS(D3DRS_FOGENABLE)) {
        const float *p = (const float *)&s->xf[RXXF_PROJ];
        r->fogm = (int)RS(D3DRS_FOGTABLEMODE); r->fs = asf(RS(D3DRS_FOGSTART)); r->fe = asf(RS(D3DRS_FOGEND)); r->fd = asf(RS(D3DRS_FOGDENSITY));
        r->fog = !r->fogm ? 1 : p[3] == 0 && p[7] == 0 && p[11] == 0 && p[15] == 1.0f ? 3 : 2;
        if (r->fogm == 3) r->fd = r->fe != r->fs ? 1.0f / (r->fe - r->fs) : 1e10f;
    }
    r->spec = RS(D3DRS_SPECULARENABLE) != 0; r->flat = RS(D3DRS_SHADEMODE) == 1; r->cull = (int)RS(D3DRS_CULLMODE); r->fill = (int)RS(D3DRS_FILLMODE); r->ptsprite = RS(D3DRS_POINTSPRITEENABLE) != 0;
    r->tf = RS(D3DRS_TEXTUREFACTOR); r->sm = s->ps ? ((RXSH *)s->ps)->sm : NULL;
    for (i = 0; i < 3; i++) { k = (int)RS(190 + i /* D3DRS_COLORWRITEENABLE1 to 3 */); r->rtx[i] = r->sm && d->rtx[i] ? d->rtx[i]->l : NULL; r->cwmx[i] = ((k & 1) ? 0xFF0000UL : 0) | ((k & 2) ? 0xFF00 : 0) | ((k & 4) ? 0xFF : 0) | ((k & 8) ? 0xFF000000UL : 0); }
    r->easy = r->sm && !d->hard ? rx_sm_easy(d) : 0; if (r->easy) { r->sm = NULL; r->ps = NULL; rx_ras_begin(r); return; }
    for (i = 0; i < 8 && !r->sm; i++) {
        const DWORD *t = s->tss[i]; RXSTG *g = &r->s[i]; RXT *x = s->tex[i];
        if (s->ps ? i >= 6 : t[D3DTSS_COLOROP] <= 1) break;
        for (k = 0; k < 4; k++) g->bem[k] = asf(t[D3DTSS_BUMPENVMAT00 + k]);
        g->bem[4] = asf(t[D3DTSS_BUMPENVLSCALE]); g->bem[5] = asf(t[D3DTSS_BUMPENVLOFFSET]);
        g->cop = (int)t[D3DTSS_COLOROP]; g->aop = (int)t[D3DTSS_ALPHAOP]; g->ca[0] = t[D3DTSS_COLORARG0]; g->ca[1] = t[D3DTSS_COLORARG1]; g->ca[2] = t[D3DTSS_COLORARG2];
        g->aa[0] = t[D3DTSS_ALPHAARG0]; g->aa[1] = t[D3DTSS_ALPHAARG1]; g->aa[2] = t[D3DTSS_ALPHAARG2]; g->k = t[D3DTSS_CONSTANT]; g->temp = (t[D3DTSS_RESULTARG] & 15) == 5;
        if (!x) {                                /* no texture: what would read it passes on what comes in (measured with Wine, whose tests follow Windows) */
            if (rx_takestex(g->cop, g->ca)) { g->cop = 2; g->ca[1] = 1; }
            if (rx_takestex(g->aop, g->aa)) { g->aop = 2; g->aa[1] = 1; }
        }
        g->same = g->cop == g->aop && g->ca[1] == g->aa[1] && (g->cop == 2 || g->ca[2] == g->aa[2]) && (g->cop < 25 || g->ca[0] == g->aa[0]) && !(g->cop >= 18 && g->cop <= 23);
        rx_stage_tex(d, g, i);
        r->proj[i] = r->vproj[i] = (t[D3DTSS_TEXTURETRANSFORMFLAGS] & D3DTTFF_PROJECTED) != 0 && !(s->ps && SH_VER(((RXSH *)s->ps)->fn[0]) >= 0x104);
        /* two textures of one size at the same coordinates: interpolated once */
        g->set = i;
        if (x && !s->vs && !s->ps && !(t[D3DTSS_TEXCOORDINDEX] >> 16) && !t[D3DTSS_TEXTURETRANSFORMFLAGS])
            for (k = 0; k < i; k++) if (r->s[k].tex && r->s[k].set == k && s->tss[k][D3DTSS_TEXCOORDINDEX] == t[D3DTSS_TEXCOORDINDEX] && !s->tss[k][D3DTSS_TEXTURETRANSFORMFLAGS] && r->s[k].tex->lev[0][0].w == x->x.lev[0][0].w && r->s[k].tex->lev[0][0].h == x->x.lev[0][0].h) { g->set = k; break; }
    }
    r->nst = i; r->ps = NULL; r->setmask = 0;
    if (s->ps && !r->sm) {
        const BYTE *look, *set, *proj, *raw; r->ps = ((RXSH *)s->ps)->prog; rx_ps_begin(r->ps, (const float (*)[4])s->pc); rx_ps_needs(r->ps, &look, &set, &proj, &raw);
        for (i = 0; i < 8; i++) { if (look[i] & 5) r->setmask |= 1 << set[i]; if (raw[i]) r->setmask |= 1 << i; }
    } else for (i = 0; i < r->nst; i++) if (r->s[i].tex && r->s[i].set == i) r->setmask |= 1 << i;
    rx_ras_begin(r);
    if (r->sm) rx_sm_begin(d);
}
/* a draw call: vertices from the streams (up NULL) or from the program's memory */
/* REX_TRACE: where the time goes, a line every five seconds */
static struct { DWORD since, frames, calls, prims, vs, ps; double draw, show, wait; } g_st;
static void stats(void)
{
    DWORD t = GetTickCount(); int k;
    g_st.frames++;
    if (!g_st.since) g_st.since = t;
    if (t - g_st.since < 5000) return;
    k = (int)g_st.frames;
    rx_log("%d frames in %lu ms; per frame: %d ms drawing (%lu calls, %lu of them by vertex and %lu by pixel shaders, %lu primitives), %d ms showing, %d ms waiting", k, t - g_st.since, (int)(g_st.draw / k), g_st.calls / k, g_st.vs / k, g_st.ps / k, g_st.prims / k, (int)(g_st.show / k), (int)(g_st.wait / k));
    memset(&g_st, 0, sizeof g_st); g_st.since = t;
}

/* REX_DXCALLS=<n>: n drawing calls in words (with REX_TRACE), taken while
 * Scroll Lock is on - to see how a program uses the interface */
static int g_calls = -1;
#define FX(v) (int)(v), (int)(((v) < 0 ? -(v) : (v)) * 1000) % 1000
static void tell(RXDEV *d, int prim, UINT count, UINT start, int basev, const RXSRC *s, const void *idx, int isz)
{
    int i, k; const D3DVERTEXELEMENT9 *e = d->s.decl->e; const RXSURF *t = d->rt; UINT n = rx_prim_verts(prim, count);
    g_calls--;
    rx_log("draw: kind %d x %d on %lux%lu f%lu%s; view %lu,%lu %lux%lu; blend %lu: %lu,%lu op %lu; alpha test %lu: %lu,%lu; depth %lu/%lu; cull %lu; colour mask %lX", prim, count, (DWORD)t->l->w, (DWORD)t->l->h, t->l->fmt, t->tex ? " (texture)" : "",
           d->s.vp.X, d->s.vp.Y, d->s.vp.Width, d->s.vp.Height, RS(D3DRS_ALPHABLENDENABLE), RS(D3DRS_SRCBLEND), RS(D3DRS_DESTBLEND), RS(D3DRS_BLENDOP), RS(D3DRS_ALPHATESTENABLE), RS(D3DRS_ALPHAFUNC), RS(D3DRS_ALPHAREF), RS(D3DRS_ZENABLE), RS(D3DRS_ZWRITEENABLE), RS(D3DRS_CULLMODE), RS(D3DRS_COLORWRITEENABLE));
    for (i = 0; i < 8 && d->s.tss[i][1] > 1; i++) {
        const DWORD *q = d->s.tss[i], *m = d->s.smp[i]; const RXT *x = d->s.tex[i];
        rx_log("  stage %d: colour %lu(%lX,%lX) alpha %lu(%lX,%lX) set %lu; texture %dx%d f%lX levels %d use %lX pool %lu; filter %lu/%lu/%lu address %lu,%lu", i, q[1], q[2], q[3], q[4], q[5], q[6], q[11], x ? x->w : 0, x ? x->h : 0, x ? x->x.fmt : 0, x ? x->x.nlev : 0, x ? x->usage : 0, x ? x->pool : 0, m[5], m[6], m[7], m[1], m[2]);
    }
    for (i = 0; i < 6 && i < (int)n; i++) {
        UINT v = idx ? (isz == 4 ? ((const DWORD *)idx)[i] : ((const WORD *)idx)[i]) + basev : start + i; char b[300]; int l = 0; const D3DVERTEXELEMENT9 *q = e; b[0] = 0;
        for (k = 0; k < d->s.decl->n && l < 200; k++, q++) {
            const float *f; if (!s->p[q->Stream]) continue;
            f = (const float *)(s->p[q->Stream] + v * s->stride[q->Stream] + q->Offset);
            if (q->Type == 4) l += wsprintfA(b + l, " u%d %08lX", q->Usage, *(const DWORD *)f);
            else if (q->Type <= 3) { int j; l += wsprintfA(b + l, " u%d", q->Usage); for (j = 0; j <= q->Type; j++) l += wsprintfA(b + l, " %d.%03d", FX(f[j])); }
        }
        rx_log("  vertex %u:%s", v, b);
    }
}

HRESULT rx_drawcall(RXDEV *d, int prim, UINT count, UINT start, int basev, int indexed, const void *up, UINT upst, const void *uidx, int uisz)
{
    double t0 = 0; RXSRC s; int i; const void *idx = NULL; int isz = 2; UINT nv = rx_prim_verts(prim, count); HRESULT h;
    if (!d->s.decl || !d->rt || prim < 1 || prim > 6) return D3DERR_INVALIDCALL;
    memset(&s, 0, sizeof s);
    if (up) { s.p[0] = (const BYTE *)up; s.stride[0] = upst; s.left[0] = 0xFFFFFFFFUL; }
    else for (i = 0; i < 16; i++) if (d->s.str[i].b && d->s.str[i].off < d->s.str[i].b->size) { s.p[i] = d->s.str[i].b->p + d->s.str[i].off; s.stride[i] = d->s.str[i].stride; s.left[i] = d->s.str[i].b->size - d->s.str[i].off; }
    if (indexed) {
        if (uidx) { idx = uidx; isz = uisz; }
        else {
            RXBUF *b = d->s.ib; if (!b) return D3DERR_INVALIDCALL;
            isz = b->fmt == D3DFMT_INDEX32 ? 4 : 2; if ((start + nv) * isz > b->size) return D3DERR_INVALIDCALL;
            idx = b->p + start * isz;
        }
        start = 0;
    }
    if (d->dirty) rx_prepare(d);
    if (d->r.clip.left >= d->r.clip.right || d->r.clip.top >= d->r.clip.bottom) return D3D_OK;
    if (rx_tracing) {
        if (g_calls < 0) { char b[16]; g_calls = GetEnvironmentVariableA("REX_DXCALLS", b, sizeof b) ? atoi(b) : 0; }
        if (g_calls > 0 && (GetKeyState(VK_SCROLL) & 1)) tell(d, prim, count, start, basev, &s, idx, isz);
        t0 = rx_now();
    }
    if (rx_recording) rx_rec_draw(d, prim, count, &s, idx, isz, basev, start);
    /* instancing (3.0): the indexed streams once for every instance, the others one element further each time */
    { UINT inst = 1, k, any = 0; if (indexed && !up) for (i = 0; i < 16; i++) { if ((d->s.str[i].freq >> 30) == 1 && !i) inst = d->s.str[i].freq & 0x3FFFFFFFUL; if ((d->s.str[i].freq >> 30) == 2 && s.p[i]) any = 1; }
      if (!any || inst > 65536UL) h = rx_draw(d, prim, count, &s, idx, isz, basev, start, nv);
      else for (k = 0, h = D3D_OK; k < inst && h == D3D_OK; k++) {
          RXSRC q = s; for (i = 1; i < 16; i++) if ((d->s.str[i].freq >> 30) == 2 && s.p[i]) { const DWORD step = k / RX_MAX(d->s.str[i].freq & 0x3FFFFFFFUL, 1) * s.stride[i]; q.p[i] = s.p[i] + step; q.left[i] = step < s.left[i] ? s.left[i] - step : 0; q.stride[i] = 0; }
          h = rx_draw(d, prim, count, &q, idx, isz, basev, start, nv);
      } }
    if (rx_tracing) { g_st.draw += rx_now() - t0; g_st.calls++; g_st.prims += count; if (d->s.vs) g_st.vs++; if (d->s.ps) g_st.ps++; }
    d->rt->l->dirty = 1; { int k; for (k = 0; k < 3; k++) if (d->rtx[k]) d->rtx[k]->l->dirty = 1; } if (d->ds) d->ds->l->dirty = 1;
    return h;
}
HRESULT rx_clearcall(RXDEV *d, DWORD n, const D3DRECT *r, DWORD fl, DWORD c, float z, DWORD st)
{
    RECT v, q; DWORD i; const D3DVIEWPORT9 *p = &d->s.vp;
    if ((fl & 6) && !d->ds) return D3DERR_INVALIDCALL;
    SetRect(&v, (int)p->X, (int)p->Y, (int)(p->X + p->Width), (int)(p->Y + p->Height));
    if (RS(D3DRS_SCISSORTESTENABLE)) { v.left = RX_MAX(v.left, d->s.sc.left); v.top = RX_MAX(v.top, d->s.sc.top); v.right = RX_MIN(v.right, d->s.sc.right); v.bottom = RX_MIN(v.bottom, d->s.sc.bottom); }
    if (rx_recording == 2 && (!n || !r)) rx_rec_clear(d, &v, fl, c, z, st);
    if (!n || !r) rx_clear(d->rt->l, d->ds ? d->ds->l : NULL, &v, fl, c, z, st);
    else for (i = 0; i < n; i++) {
        q.left = RX_MAX(r[i].x1, v.left); q.top = RX_MAX(r[i].y1, v.top); q.right = RX_MIN(r[i].x2, v.right); q.bottom = RX_MIN(r[i].y2, v.bottom);
        if (q.left < q.right && q.top < q.bottom) rx_clear(d->rt->l, d->ds ? d->ds->l : NULL, &q, fl, c, z, st);
    }
    return D3D_OK;
}

/* ---- back buffers ------------------------------------------------------------------ */
HRESULT rx_swap_init(RXDEV *d, RXSWAP *s, D3DPRESENT_PARAMETERS *p, HWND focus, const void *svt)
{
    RECT c; int i; HWND w = p->hDeviceWindow ? p->hDeviceWindow : focus;
    if (p->BackBufferFormat == D3DFMT_UNKNOWN) p->BackBufferFormat = (D3DFORMAT)(p->Windowed ? rx_screen_fmt() : RXF_X8R8G8B8);
    if (!rx_can_target(p->BackBufferFormat)) return D3DERR_INVALIDCALL;
    if (p->Windowed) {
        if (w) GetClientRect(w, &c); else SetRect(&c, 0, 0, 1, 1);
        if (!p->BackBufferWidth) p->BackBufferWidth = (UINT)RX_MAX(c.right, 1);
        if (!p->BackBufferHeight) p->BackBufferHeight = (UINT)RX_MAX(c.bottom, 1);
    } else if (!p->BackBufferWidth || !p->BackBufferHeight) return D3DERR_INVALIDCALL;
    if (!p->BackBufferCount) p->BackBufferCount = 1;
    if (p->BackBufferCount > 3 || p->BackBufferWidth > 4096 || p->BackBufferHeight > 4096) return D3DERR_INVALIDCALL;
    for (i = 0; i < 4; i++) rx_bind((RXOBJ **)&s->bb[i], NULL);
    s->wnd = w; s->w = (int)p->BackBufferWidth; s->h = (int)p->BackBufferHeight; s->nbb = (int)p->BackBufferCount; s->fmt = p->BackBufferFormat; s->flags = p->Flags; s->effect = p->SwapEffect;
    s->interval = p->PresentationInterval;
    for (i = 0; i < s->nbb; i++) {
        RXSURF *b = rx_surf(d, s->fmt, p->BackBufferWidth, p->BackBufferHeight, D3DUSAGE_RENDERTARGET, D3DPOOL_DEFAULT, (p->Flags & D3DPRESENTFLAG_LOCKABLE_BACKBUFFER) != 0, svt);
        if (!b) return D3DERR_OUTOFVIDEOMEMORY;
        rx_bind((RXOBJ **)&s->bb[i], &b->o); rx_release(b);            /* (the swap chain holds it) */
    }
    if (s->full && p->Windowed) rx_cover(s->wnd, 0);
    s->full = !p->Windowed;
    if (s->full) { rx_cover(s->wnd, 1); rx_view(s->wnd, s->w, s->h, NULL); }
    s->pp = *p;
    return D3D_OK;
}
void rx_swap_show(RXSWAP *s, const RECT *src, const RECT *dst, HWND w)
{
    RXIMG m; RXDEV *d = s->o.dev; double t0 = 0, t1 = 0;
    if (!w) w = s->wnd;
    if (rx_recording) rx_rec_frame(d);
    if (!w || !IsWindow(w) || IsIconic(w)) return;
    if (rx_tracing) t0 = rx_now();
    /* one picture per 1/60 s, as a monitor would allow - programs without a clock of their own rely on it */
    if (s->interval != D3DPRESENT_INTERVAL_IMMEDIATE) {
        DWORD t = GetTickCount(), step = s->interval >= 2 && s->interval <= 4 ? s->interval * 17 : 16;
        while (t - s->last < step && s->last) { Sleep(1); t = GetTickCount(); }
        s->last = t;
    }
    if (rx_tracing) t1 = rx_now();
    image(s->bb[0]->l, NULL, &m);
    if (d->gamma) rx_gamma(&m, d->gamma, w, src, dst); else rx_show(w, &m, src, dst, RXS_STRETCH);
    if (rx_tracing) { g_st.wait += t1 - t0; g_st.show += rx_now() - t1; stats(); }
}
void rx_gamma(const RXIMG *m, const D3DGAMMARAMP *g, HWND w, const RECT *src, const RECT *dst)       /* the picture through the ramp */
{
    RXIMG t = *m; int y, x; BYTE k[3][256];
    for (x = 0; x < 256; x++) { k[0][x] = (BYTE)(g->red[x] >> 8); k[1][x] = (BYTE)(g->green[x] >> 8); k[2][x] = (BYTE)(g->blue[x] >> 8); }
    t.fmt = RXF_X8R8G8B8; t.pitch = m->w * 4; t.bits = (BYTE *)rx_alloc((DWORD)t.pitch * m->h);
    if (!t.bits) { rx_show(w, m, src, dst, RXS_STRETCH); return; }
    for (y = 0; y < m->h; y++) {
        DWORD *q = (DWORD *)(t.bits + y * t.pitch);
        rx_to32(m->fmt, m->bits + y * m->pitch, q, m->w, m->pal);
        for (x = 0; x < m->w; x++) { DWORD v = q[x]; q[x] = ((DWORD)k[0][(v >> 16) & 0xFF] << 16) | ((DWORD)k[1][(v >> 8) & 0xFF] << 8) | k[2][v & 0xFF]; }
    }
    rx_show(w, &t, src, dst, RXS_STRETCH);
    rx_free(t.bits);
}
/* render target 0 and the depth buffer as the device starts with them */
static HRESULT targets(RXDEV *d, const void *svt)
{
    D3DPRESENT_PARAMETERS *p = &d->pp;
    rx_bind((RXOBJ **)&d->rt, &d->sw->bb[0]->o); rx_bind((RXOBJ **)&d->autods, NULL); rx_bind((RXOBJ **)&d->ds, NULL);
    if (p->EnableAutoDepthStencil) {
        RXSURF *z;
        if (!rx_isdepth(p->AutoDepthStencilFormat)) return D3DERR_INVALIDCALL;
        z = rx_surf(d, p->AutoDepthStencilFormat, (UINT)d->sw->w, (UINT)d->sw->h, D3DUSAGE_DEPTHSTENCIL, D3DPOOL_DEFAULT, 0, svt);
        if (!z) return D3DERR_OUTOFVIDEOMEMORY;
        rx_bind((RXOBJ **)&d->autods, &z->o); rx_bind((RXOBJ **)&d->ds, &z->o); rx_release(z);
    }
    rx_state_init(d);
    return D3D_OK;
}
HRESULT rx_dev_init(RXDEV *d, D3DPRESENT_PARAMETERS *p, const void *swvt, const void *svt)
{
    HRESULT h;
    d->sw = (RXSWAP *)rx_obj(sizeof *d->sw, RXO_SWAP, d, swvt); if (!d->sw) return E_OUTOFMEMORY;
    d->sw->o.iref = 1; rx_release(d->sw);
    h = rx_swap_init(d, d->sw, p, d->focus, svt); if (h != D3D_OK) return h;
    d->pp = *p;
    return targets(d, svt);
}
HRESULT rx_dev_reset(RXDEV *d, D3DPRESENT_PARAMETERS *p, const void *svt)
{
    HRESULT h;
    rx_bind((RXOBJ **)&d->rt, NULL); { int k; for (k = 0; k < 3; k++) rx_bind((RXOBJ **)&d->rtx[k], NULL); } rx_bind((RXOBJ **)&d->ds, NULL); rx_bind((RXOBJ **)&d->autods, NULL);
    h = rx_swap_init(d, d->sw, p, d->focus, svt);
    if (h != D3D_OK) { D3DPRESENT_PARAMETERS q = d->pp; rx_swap_init(d, d->sw, &q, d->focus, svt); targets(d, svt); return h; }
    d->pp = *p; d->scene = 0;
    if (d->rec) { RXSBLK *b = d->rec; d->rec = NULL; rx_release(b); }
    return targets(d, svt);
}
/* ---- what the two front ends (d3d8.c, d3d9.c) have in common ------------------------ */
HRESULT rx_front(RXDEV *d, RXSURF *s)        /* the picture on the screen, as a program would photograph it */
{
    RXIMG a, b; RECT r; POINT p = { 0, 0 };
    if (!s || s->l->fmt != RXF_A8R8G8B8 || s->pool != D3DPOOL_SYSTEMMEM) return D3DERR_INVALIDCALL;
    a.bits = s->l->bits; a.pitch = s->l->pitch; a.w = s->l->w; a.h = s->l->h; a.fmt = RXF_X8R8G8B8; a.pal = NULL;
    b.bits = d->sw->bb[0]->l->bits; b.pitch = d->sw->bb[0]->l->pitch; b.w = d->sw->w; b.h = d->sw->h; b.fmt = d->sw->fmt; b.pal = NULL;
    if (d->sw->full) return rx_copy(&a, NULL, &b, NULL, RX_FLT_POINT) ? D3D_OK : D3DERR_INVALIDCALL;
    rx_fill(&a, NULL, 0xFF000000UL); GetClientRect(d->sw->wnd, &r); ClientToScreen(d->sw->wnd, &p); OffsetRect(&r, p.x, p.y);        /* (the window's part of it) */
    rx_copy(&a, &r, &b, NULL, RX_FLT_LINEAR);
    return D3D_OK;
}
void rx_setgamma(RXDEV *d, const D3DGAMMARAMP *g)
{
    int i, same = 1;
    if (!g) return;
    for (i = 0; i < 256; i++) if ((g->red[i] >> 8) != i || (g->green[i] >> 8) != i || (g->blue[i] >> 8) != i) same = 0;
    if (same) { rx_free(d->gamma); d->gamma = NULL; return; }
    if (!d->gamma) d->gamma = (D3DGAMMARAMP *)rx_alloc(sizeof *g);
    if (d->gamma) *d->gamma = *g;
}
HRESULT rx_validate(RXDEV *d)                    /* are the texture stages something that can be drawn? */
{
    int i;
    if (d->s.ps) return D3D_OK;
    for (i = 0; i < 8 && d->s.tss[i][D3DTSS_COLOROP] > 1; i++) {
        DWORD a = d->s.tss[i][D3DTSS_COLOROP], b = d->s.tss[i][D3DTSS_ALPHAOP];
        if (a == 17 || a == 22 || a == 23 || a > 26) return D3DERR_UNSUPPORTEDCOLOROPERATION;
        if (b == 17 || b == 22 || b == 23 || b > 26) return D3DERR_UNSUPPORTEDALPHAOPERATION;
    }
    return D3D_OK;
}
HRESULT rx_setpal(RXDEV *d, UINT n, const PALETTEENTRY *e)
{
    RXPAL *p; int i;
    if (!e || n > 0xFFFF) return D3DERR_INVALIDCALL;
    if ((int)n >= d->npal) {
        int k = ((int)n + 64) & ~63; RXPAL **t = (RXPAL **)rx_alloc(k * sizeof *t); if (!t) return E_OUTOFMEMORY;      /* (rx_alloc: zeroes) */
        if (d->npal) memcpy(t, d->pals, d->npal * sizeof *t);
        rx_free(d->pals); d->pals = t; d->npal = k;
    }
    if (!d->pals[n]) d->pals[n] = (RXPAL *)rx_alloc(sizeof(RXPAL));
    p = d->pals[n]; if (!p) return E_OUTOFMEMORY;
    memcpy(p->e, e, 1024); p->seq = ++d->palseq; if ((int)n == d->curpal) d->dirty = 1;
    for (i = 0; i < 256; i++) p->x[i] = ((DWORD)e[i].peFlags << 24) | ((DWORD)e[i].peRed << 16) | ((DWORD)e[i].peGreen << 8) | e[i].peBlue;
    return D3D_OK;
}
HRESULT rx_fvf(RXDEV *d, DWORD f, const void *vt)  /* a vertex format as the vertex declaration */
{
    D3DVERTEXELEMENT9 e[24]; int n; RXDECL *v; RXSTATE *s = ST;
    if (s->decl && s->fvf == f && s->decl->fvf == f) { MARK(decl); return D3D_OK; }
    n = rx_fvf_decl(f, e); if (!n) return D3DERR_INVALIDCALL;
    v = rx_decl(d, e, n, f, vt); if (!v) return E_OUTOFMEMORY;
    rx_bind((RXOBJ **)&s->decl, &v->o); s->fvf = f; MARK(decl); rx_release(v);
    return D3D_OK;
}
void rx_state8(RXDEV *d)                         /* what Direct3D 8 begins with: filters and addressing among the texture stage states */
{
    int i;
    for (i = 0; i < 8; i++) { DWORD *t = d->s.tss[i]; t[13] = t[14] = t[16] = t[17] = t[21] = t[25] = 1; }
}

static void rx_dev_free(RXDEV *d)
{
    int i;
    d->o.ref = 0x10000000L;                      /* (what goes now does not start this again) */
    if (d->rec) { RXSBLK *b = d->rec; d->rec = NULL; rx_release(b); }
    state_free(&d->s);
    rx_bind((RXOBJ **)&d->rt, NULL); { int k; for (k = 0; k < 3; k++) rx_bind((RXOBJ **)&d->rtx[k], NULL); } rx_bind((RXOBJ **)&d->ds, NULL); rx_bind((RXOBJ **)&d->autods, NULL);
    if (d->sw) { if (d->sw->full) rx_cover(d->sw->wnd, 0); rx_bind((RXOBJ **)&d->sw, NULL); }
    for (i = 0; i < d->npal; i++) rx_free(d->pals[i]);
    rx_free(d->pals);
    rx_free(d->vbuf); rx_free(d->gamma); rx_free(d->own);
    if (d->d3d) rx_release(d->d3d);
    rx_free(d);
}
HRESULT rx_palette(RXDEV *d, UINT n)
{
    if (n >= (UINT)d->npal || !d->pals[n]) return D3DERR_INVALIDCALL;
    if (d->curpal != (int)n) { d->curpal = (int)n; d->dirty = 1; }
    return D3D_OK;
}
