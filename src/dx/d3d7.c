/*
 * d3d7.c - RetroExtender DirectX: Direct3D 2 to 7, which live on DirectDraw
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * IDirect3D to IDirect3D7 are interfaces of the DirectDraw object, a texture
 * is a surface, and a device draws into a surface - with the rasteriser of
 * Direct3D 8 and 9 (dxras.c, dxtnl.c, dxres.c).  Render states mostly have the
 * same numbers in all versions and are kept as Direct3D 9 knows them; what the
 * old ones had of their own is translated here:
 *   - TEXTUREMAPBLEND, texture filters and addressing as render states,
 *   - filters and addressing as texture stage states (version 6, 7),
 *   - viewport objects with a scale or a clip volume, lights, materials,
 *   - colour keys, a palette for every texture, the depth buffer attached to
 *     the render target,
 *   - vertices named by a number (D3DVT_...) or by D3DFVF_... .
 *
 * Not there, and said so: execute buffers (IDirect3DDevice of version 1),
 * ProcessVertices, LightElements, wrapped texture coordinates, line and area
 * patterns.
 */
#include <math.h>
#include "dxddraw.h"
#include "rexlegacy.h"

void rx_caps(D3DCAPS9 *c);
#define DDE(n) ((HRESULT)(0x88760000UL + (n)))                       /* MAKE_DDHRESULT */
#define ERR_VERTEXTYPE DDE(737)
#define ERR_INBEGIN DDE(770)
#define ERR_NOTINBEGIN DDE(771)
#define ERR_NOVIEWPORTS DDE(772)
#define ERR_VPNOTSET DDE(773)
#define ERR_VPNODEVICE DDE(774)
#define ERR_NOCURVP DDE(775)
#define ERR_FVF DDE(2048)
#define ERR_NOZ DDE(2070)

/* Direct3D's old structures (their header and that of Direct3D 9 exclude each other) */
typedef struct { DWORD size, misc, raster, zcmp, src, dst, acmp, shade, tex, filter, blend, addr, stw, sth; } PRIM;       /* D3DPRIMCAPS */
typedef struct {                                                     /* D3DDEVICEDESC: 172 bytes in DirectX 2 and 3, 204 in 5, 252 in 6 */
    DWORD size, flags, model, dev, tsize, tcaps; BOOL clip; DWORD lsize, lcaps, lmodel, lights; PRIM line, tri; DWORD rbits, zbits, maxbuf, maxv;
    DWORD minw, minh, maxw, maxh, minsw, maxsw, minsh, maxsh;
    DWORD repeat, aspect, aniso; float gb[4], ext; DWORD stencil, fvf, texop; WORD stages, texs;
} DESC;
typedef struct {                                                     /* D3DDEVICEDESC7 */
    DWORD dev; PRIM line, tri; DWORD rbits, zbits, minw, minh, maxw, maxh, repeat, aspect, aniso; float gb[4], ext; DWORD stencil, fvf, texop; WORD stages, texs;
    DWORD lights; float maxrhw; GUID id; WORD planes, blendm; DWORD vtx, res[4];
} DESC7;
typedef struct { DWORD size, type; float col[4], pos[3], dir[3], range, falloff, att[3], theta, phi; DWORD flags; } OLIGHT;      /* D3DLIGHT2; D3DLIGHT ends before flags */
typedef struct { DWORD size; D3DMATERIAL9 m; DWORD tex, ramp; } OMAT;                              /* D3DMATERIAL */
typedef struct { DWORD size, x, y, w, h; float a, b, c, d, minz, maxz; } OVIEW;                     /* D3DVIEWPORT: scale x y, max x y; D3DVIEWPORT2: clip x y width height */
typedef struct { DWORD size, caps, fvf, n; } OVBD;                   /* D3DVERTEXBUFFERDESC */
typedef struct { const BYTE *p; DWORD st; } STRIDE;
typedef struct { STRIDE pos, nrm, dif, spc, tex[8]; } STRIDED;       /* D3DDRAWPRIMITIVESTRIDEDDATA */

typedef struct D7 D7; typedef struct D7VP D7VP; typedef struct D7LT D7LT; typedef struct D7MT D7MT;
struct D7LT { IFC i; long ref; OLIGHT l; D7VP *vp; D7LT *next; };
struct D7MT { IFC i[3]; long ref; OMAT m; D7MT *next; };
struct D7VP { IFC i[3]; long ref; D7 *dev; D7VP *next; D7LT *lt; int set; OVIEW v; D7MT *bg; };      /* set: 1 as D3DVIEWPORT, 2 as D3DVIEWPORT2 */
typedef struct D7VB { IFC i[2]; long ref; OVBD d; UINT st; BYTE *p; int locks; } D7VB;
#define NDC 8
struct D7 {
    IFC i[3]; long ref; int ver; RXDEV *d; DDX *x; IFC *xi; D7 *next; const GUID *id;        /* interfaces: IDirect3DDevice2, 3, 7; xi: the DirectDraw interface it keeps */
    DDSF *rt, *zs; IFC *rti, *held[8];                               /* render target, the depth buffer seen with it; what the device keeps */
    D7VP *vps, *cur; D3DMATRIX proj; int blend; D7MT *mat; DWORD ls[9]; float cs[8];         /* proj: before the viewport's clip volume (version < 7); blend: TEXTUREMAPBLEND rules stage 0 */
    struct { DWORD fvf; RXDECL *d; } dc[NDC]; int ndc;
    struct { int prim; DWORD fvf; UINT st, n, cap, ni, icap; BYTE *v; WORD *ix; const void *src; } im;           /* Begin ... End */
    RXSBLK *sb[64];
};
static D7 *g_dev; static D7MT *g_mat;
#define DV(f) ((D7 *)(f)->o)
#define in rx_dd_in
#define out rx_dd_out
enum { T_DEV2, T_DEV3, T_DEV7, T_VP, T_LT, T_MT1, T_MT, T_VB };
static const void *vt(int which);

/* names (GUIDs) of what can be asked for */
#define G16(n, a, b, c, d, e, f, g, h, i, j, k) static const GUID n = { a, b, c, { d, e, f, g, h, i, j, k } }
G16(id_ramp, 0xF2086B20UL, 0x259F, 0x11CF, 0xA3, 0x1A, 0x00, 0xAA, 0x00, 0xB9, 0x33, 0x56);
G16(id_rgb, 0xA4665C60UL, 0x2673, 0x11CF, 0xA3, 0x1A, 0x00, 0xAA, 0x00, 0xB9, 0x33, 0x56);
G16(id_hal, 0x84E63DE0UL, 0x46AA, 0x11CF, 0x81, 0x6F, 0x00, 0x00, 0xC0, 0x20, 0x15, 0x6E);
G16(id_mmx, 0x881949A1UL, 0xD6F3, 0x11D0, 0x89, 0xAB, 0x00, 0xA0, 0xC9, 0x05, 0x41, 0x29);
G16(id_tnl, 0xF5049E78UL, 0x4861, 0x11D2, 0xA4, 0x07, 0x00, 0xA0, 0xC9, 0x06, 0x29, 0xA8);
static const GUID dev_id[3] = { { 0x93281501UL, 0x8CF8, 0x11D0, { 0x89, 0xAB, 0x00, 0xA0, 0xC9, 0x05, 0x41, 0x29 } }, { 0xB0AB3B60UL, 0x33D7, 0x11D1, { 0xA9, 0x81, 0x00, 0xC0, 0x4F, 0xD7, 0xB1, 0x74 } }, { 0xF5049E79UL, 0x4861, 0x11D2, { 0xA4, 0x07, 0x00, 0xA0, 0xC9, 0x06, 0x29, 0xA8 } } };
static const GUID vp_id[3] = { { 0x4417C146UL, 0x33AD, 0x11CF, { 0x81, 0x6F, 0x00, 0x00, 0xC0, 0x20, 0x15, 0x6E } }, { 0x93281500UL, 0x8CF8, 0x11D0, { 0x89, 0xAB, 0x00, 0xA0, 0xC9, 0x05, 0x41, 0x29 } }, { 0xB0AB3B61UL, 0x33D7, 0x11D1, { 0xA9, 0x81, 0x00, 0xC0, 0x4F, 0xD7, 0xB1, 0x74 } } };
static const GUID mt_id[3] = { { 0x4417C144UL, 0x33AD, 0x11CF, { 0x81, 0x6F, 0x00, 0x00, 0xC0, 0x20, 0x15, 0x6E } }, { 0x93281503UL, 0x8CF8, 0x11D0, { 0x89, 0xAB, 0x00, 0xA0, 0xC9, 0x05, 0x41, 0x29 } }, { 0xCA9C46F4UL, 0xD3C5, 0x11D1, { 0xB7, 0x5A, 0x00, 0x60, 0x08, 0x52, 0xB3, 0x12 } } };
static const GUID lt_id[1] = { { 0x4417C142UL, 0x33AD, 0x11CF, { 0x81, 0x6F, 0x00, 0x00, 0xC0, 0x20, 0x15, 0x6E } } };
static const GUID vb_id[2] = { { 0x7A503555UL, 0x4A83, 0x11D1, { 0xA5, 0xDB, 0x00, 0xA0, 0xC9, 0x03, 0x67, 0xF8 } }, { 0xF5049E7DUL, 0x4861, 0x11D2, { 0xA4, 0x07, 0x00, 0xA0, 0xC9, 0x06, 0x29, 0xA8 } } };
static int is(const GUID *a, const GUID *b) { return !memcmp(a, b, 16); }
/* QueryInterface of the small objects: n interfaces that count together */
static HRESULT ask(IFC *base, long *ref, const GUID *ids, int n, const GUID *g, void **o)
{
    int k;
    if (!o) return DDERR_INVALIDPARAMS;
    *o = NULL;
    for (k = 0; k < n; k++) if (is(g, &ids[k])) break;
    if (is(g, &IID_IUnknown)) k = 0;
    if (k == n) return E_NOINTERFACE;
    rexl_add(ref, 1); *o = &base[k]; return DD_OK;
}
static HRESULT hr(HRESULT h) { return h == D3DERR_INVALIDCALL ? DDERR_INVALIDPARAMS : h; }

/* ---- what the devices can do ------------------------------------------------- */
static void caps7(DESC7 *c, const GUID *id)
{
    D3DCAPS9 k; PRIM *p = &c->tri;
    rx_caps(&k); memset(c, 0, sizeof *c);
    c->dev = (k.DevCaps & 0xFFFFUL) | 1 | (is(id, &id_rgb) ? 0 : 0x80000UL) | (is(id, &id_tnl) ? 0x10000UL : 0);     /* FLOATTLVERTEX, HWRASTERIZATION, HWTRANSFORMANDLIGHT */
    p->size = sizeof *p; p->misc = 0x72; p->raster = (k.RasterCaps & 0x3FFFFFUL) | 0x4020; p->zcmp = p->acmp = 0xFF; p->src = p->dst = 0x1FFF; p->shade = 0xC528A;     /* (raster: with ZBIAS, SUBPIXEL) */
    p->tex = 1 | 4 | 8 | 0x10 | 0x80 | 0x400; p->filter = 0x3F | 0x300 | 0x30000UL | 0x3000000UL; p->blend = 0xCF; p->addr = 0x1F;
    c->line = c->tri;
    c->rbits = DDBD_16 | DDBD_32; c->zbits = DDBD_16 | DDBD_24 | DDBD_32; c->minw = c->minh = 1; c->maxw = c->maxh = 2048; c->repeat = 8192; c->aspect = 2048; c->aniso = 1;
    c->gb[0] = c->gb[1] = -7000.0f; c->gb[2] = c->gb[3] = 7000.0f; c->stencil = 0xFF; c->fvf = 8; c->texop = k.TextureOpCaps & 0xFFFFFFUL; c->stages = 8; c->texs = 8;
    c->lights = 8; c->maxrhw = 1e10f; c->id = *id; c->planes = 6; c->blendm = 4; c->vtx = k.VertexProcessingCaps & 0x3F;
}
static void caps6(DESC *d, const GUID *id)
{
    DESC7 c; caps7(&c, id); memset(d, 0, sizeof *d);
    d->size = sizeof *d; d->flags = 0x7FF; d->model = 2; d->dev = c.dev & 0xFFFFUL; d->tsize = 8; d->tcaps = 1; d->clip = TRUE; d->lsize = 16; d->lcaps = 15; d->lmodel = 1; d->lights = c.lights;
    d->line = c.line; d->tri = c.tri; d->rbits = c.rbits; d->zbits = c.zbits; d->maxv = 65535; memcpy(&d->minw, &c.minw, 16);
    memcpy(&d->repeat, &c.repeat, sizeof(DESC) - offsetof(DESC, repeat));
}
static int put6(DESC *o, const DESC *c)                              /* into a structure of any of the three ages */
{
    DWORD n;
    if (!o) return 1;
    n = o->size; if (n != 172 && n != 204 && n != sizeof(DESC)) return 0;
    memcpy(o, c, n); o->size = n; return 1;
}
typedef HRESULT (WINAPI *DEVCB)(GUID *, LPSTR, LPSTR, DESC *, DESC *, void *);
typedef HRESULT (WINAPI *DEVCB7)(LPSTR, LPSTR, DESC7 *, void *);
static char g_what[] = "RetroExtender Direct3D (software)";          /* (programs keep the pointers they are given: nothing of it on the stack) */
static struct { const GUID *id; char name[20]; } g_devs[3] = { { &id_rgb, "RGB Emulation" }, { &id_hal, "Direct3D HAL" }, { &id_tnl, "Direct3D T&L HAL" } };
static HRESULT WINAPI o_EnumDevices(IFC *me, void *cb, void *ctx)
{
    int k; HRESULT h;
    if (!cb) return DDERR_INVALIDPARAMS;
    for (k = 0; k < (me->ver == 7 ? 3 : 2); k++) {
        if (me->ver == 7) { DESC7 c; caps7(&c, g_devs[k].id); h = ((DEVCB7)cb)(g_what, g_devs[k].name, &c, ctx); }
        else { DESC hw, sw; caps6(&hw, g_devs[k].id); sw = hw; if (k) sw.model = 0; else hw.model = 0; h = ((DEVCB)cb)((GUID *)g_devs[k].id, g_what, g_devs[k].name, &hw, &sw, ctx); }       /* (the other description has no colour model: how programs tell them apart) */
        if (h != DDENUMRET_OK) break;
    }
    return DD_OK;
}
typedef struct { DWORD size, flags; BOOL hw; DWORD model; GUID id; DWORD caps; PRIM prim; } FDS;
typedef struct { DWORD size; GUID id; DESC hw, sw; } FDR;
static HRESULT WINAPI o_FindDevice(IFC *me, FDS *s, FDR *r)
{
    int k = 1; DESC c; DWORD n; (void)me;
    if (!s || !r || s->size != sizeof *s) return DDERR_INVALIDPARAMS;
    if (s->flags & 2) { for (k = 0; k < 2 && !is(&s->id, g_devs[k].id); k++) {} if (k == 2) return DDERR_NOTFOUND; }
    else if ((s->flags & 4) && !s->hw) k = 0;
    if ((s->flags & 1) && s->model == 1) return DDERR_NOTFOUND;      /* no ramp device */
    n = (r->size - 20) / 2; if (r->size < 20 || (n != 172 && n != 204 && n != sizeof(DESC))) return DDERR_INVALIDPARAMS;
    caps6(&c, g_devs[k].id); r->id = *g_devs[k].id; c.size = n; memcpy(&r->hw, &c, n); memcpy((BYTE *)&r->hw + n, &c, n);
    return DD_OK;
}
static const DWORD g_texf[] = { RXF_R5G6B5, RXF_X1R5G5B5, RXF_A1R5G5B5, RXF_A4R4G4B4, RXF_X8R8G8B8, RXF_A8R8G8B8, RXF_P8, RXF_L8, RXF_A8L8, RXF_DXT(1), RXF_DXT(2), RXF_DXT(3), RXF_DXT(4), RXF_DXT(5) };
static HRESULT WINAPI d_EnumTextureFormats(IFC *me, HRESULT (WINAPI *cb)(void *, void *), void *ctx)
{
    int k; DDSURFACEDESC d;
    if (!cb) return DDERR_INVALIDPARAMS;
    for (k = 0; k < (me->ver == 2 ? 7 : (int)(sizeof g_texf / sizeof g_texf[0])); k++) {             /* version 2 gives a DDSURFACEDESC, 3 and 7 the pixel format */
        memset(&d, 0, sizeof d); d.dwSize = sizeof d; d.dwFlags = DDSD_CAPS | DDSD_PIXELFORMAT; d.ddsCaps.dwCaps = DDSCAPS_TEXTURE; rx_pf_out(g_texf[k], &d.ddpfPixelFormat);
        if (cb(me->ver == 2 ? (void *)&d : (void *)&d.ddpfPixelFormat, ctx) != DDENUMRET_OK) break;
    }
    return DD_OK;
}
static HRESULT WINAPI o_EnumZBufferFormats(IFC *me, const GUID *g, HRESULT (WINAPI *cb)(DDPIXELFORMAT *, void *), void *ctx)
{
    static const DWORD f[3] = { RXF_D16, RXF_D24X8, RXF_D24S8 }; int k; DDPIXELFORMAT p; (void)me; (void)g;
    if (!cb) return DDERR_INVALIDPARAMS;
    for (k = 0; k < 3; k++) { rx_pf_out(f[k], &p); if (cb(&p, ctx) != DDENUMRET_OK) break; }
    return DD_OK;
}
static HRESULT WINAPI o_Evict(IFC *me) { (void)me; return DD_OK; }
static HRESULT WINAPI o_Initialize(IFC *me, const GUID *g) { (void)me; (void)g; return DDERR_ALREADYINITIALIZED; }

/* ---- surfaces as the rasteriser sees them -------------------------------------- */
static void level(RXLEV *l, DDSF *s, int key)                        /* its memory may have changed hands (Flip, a lost surface restored) */
{
    const RXFMT *f = rx_fmt(s->fmt); int plain = !f || (f->bits == 32 && f->rs == 16);
    if (l->bits == s->m->p && l->pitch == s->pitch && l->w == s->w && l->h == s->h && l->fmt == s->fmt && l->keyed == key) return;
    rx_lev_free(l); memset(l, 0, sizeof *l);
    l->ext = 1; l->bits = s->m->p; l->pitch = s->pitch; l->w = s->w; l->h = s->h; l->fmt = s->fmt; l->dirty = 1; l->keyed = (BYTE)key; l->noa = (BYTE)(f && !f->an && !key);
    if (plain && !key && !rx_isdxt(s->fmt)) { l->argb = (DWORD *)l->bits; l->ap = l->pitch / 4; }
}
static RXSURF *astarget(DDSF *s)
{
    RXSURF *t = s->ts;
    if (!t && (t = (RXSURF *)rx_alloc(sizeof *t)) != NULL) { t->o.type = RXO_SURF; t->o.ref = 1; t->l = &t->own; s->ts = t; }
    if (t) level(t->l, s, 0);
    return t;
}
static RXT *astexture(DDSF *s)
{
    RXT *t = s->tx;
    if (!t && (t = (RXT *)rx_alloc(sizeof *t)) != NULL) { t->o.type = RXO_TEX; t->o.ref = 1; t->o.vt = s; t->x.nface = t->x.nlev = 1; s->tx = t; }      /* (o.vt: the surface) */
    return t;
}
static void lookat(RXDEV *d, RXT *t)                                 /* a texture that is set: has it changed? */
{
    DDSF *s = (DDSF *)t->o.vt, *q; RXTEX *x = &t->x; int n = 0, key, all = 0; DDPL *p = NULL; DWORD lo = 0, hi = 0, mask = 0;
    if (!s) return;
    key = d->s.rs[41] && s->hask[3] && rx_fmt(s->fmt);
    if (x->fmt != s->fmt || x->keyed != key || x->nlev != s->nmip) d->dirty = 1;
    x->fmt = s->fmt; x->keyed = key; t->w = s->w; t->h = s->h;
    if (s->fmt == RXF_P8) { const DWORD *c = rx_surf_pal(s, &p); DWORD q2 = p ? p->seq : 0; if (x->pal != c || s->pseq != q2) { x->pal = c; s->pseq = q2; all = 1; } }
    if (key) rx_surf_key(s, &lo, &hi, &mask);
    for (q = s; q && n < RX_LEVELS; q = q->mip, n++) {
        RXLEV *l = &x->lev[0][n];
        level(l, q, key);
        if (key && (l->klo != lo || l->khi != hi || l->kmask != mask)) { l->klo = lo; l->khi = hi; l->kmask = mask; l->dirty = 1; }
        if (p && (p->caps & DDPCAPS_ALPHA)) l->noa = 0;
        if (all || q->seen != q->uniq) { q->seen = q->uniq; l->dirty = 1; }
    }
    x->nlev = n;
}
void rx_d3d_gone(DDSF *s)
{
    D7 *t; int k;
    for (t = g_dev; t; t = t->next) {
        for (k = 0; k < 8; k++) if (s->tx && t->d->s.tex[k] == s->tx) { rx_bind((RXOBJ **)&t->d->s.tex[k], NULL); t->d->dirty = 1; }
        if (t->zs == s) { t->zs = NULL; rx_bind((RXOBJ **)&t->d->ds, NULL); t->d->dirty = 1; }
    }
    if (s->tx) {                                                     /* (a state block may still name it: then it is black) */
        for (k = 0; k < RX_LEVELS; k++) { rx_lev_free(&s->tx->x.lev[0][k]); memset(&s->tx->x.lev[0][k], 0, sizeof(RXLEV)); }
        s->tx->x.nlev = 1; s->tx->o.vt = NULL; rx_release(s->tx); s->tx = NULL;
    }
    if (s->ts) { rx_lev_free(s->ts->l); memset(s->ts->l, 0, sizeof(RXLEV)); rx_release(s->ts); s->ts = NULL; }
}
static HRESULT look(D7 *t)                                           /* before drawing: everything the device uses, as it is now */
{
    RXDEV *d = t->d; int k; DDSF *s = t->rt, *z = s->zb; RXT *x;
    if (LOST(s)) return DDERR_SURFACELOST;
    if (s->locks || s->dc) return DDERR_SURFACEBUSY;
    if (z != t->zs) { t->zs = z; rx_bind((RXOBJ **)&d->ds, z ? (RXOBJ *)astarget(z) : NULL); d->dirty = 1; }
    if (d->rt->l->w != s->w || d->rt->l->h != s->h || d->rt->l->fmt != s->fmt) d->dirty = 1;
    level(d->rt->l, s, 0); if (z) level(d->ds->l, z, 0);
    for (k = 0; k < 8 && d->s.tss[k][D3DTSS_COLOROP] > 1; k++) if ((x = d->s.tex[k]) != NULL) lookat(d, x);
    if (t->blend == 2) {                                             /* D3DTBLEND_MODULATE: the texture's alpha if it has one, else the vertex's */
        const RXFMT *f; DWORD op = 3; DDPL *p = NULL; x = d->s.tex[0];
        if (x && x->o.vt) { f = rx_fmt(x->x.fmt); if (rx_isdxt(x->x.fmt) || (f && f->an)) op = 2; else if (x->x.fmt == RXF_P8) { rx_surf_pal((DDSF *)x->o.vt, &p); if (p && (p->caps & DDPCAPS_ALPHA)) op = 2; } }
        if (d->s.tss[0][D3DTSS_ALPHAOP] != op) { d->s.tss[0][D3DTSS_ALPHAOP] = op; d->dirty = 1; }
    }
    return DD_OK;
}

/* ---- the device: life ------------------------------------------------------------ */
static HRESULT WINAPI d_QueryInterface(IFC *me, const GUID *g, void **o)
{
    D7 *t = DV(me); int k;
    if (!o) return DDERR_INVALIDPARAMS;
    *o = NULL;
    if (is(g, &IID_IUnknown)) k = t->ver == 7 ? 2 : t->ver - 2; else for (k = 0; k < 3 && !is(g, &dev_id[k]); k++) {}
    if (k == 3 || (k == 2) != (t->ver == 7)) { rx_log("a Direct3D device has no interface {%08lX-%04X-%04X-...}", g->Data1, g->Data2, g->Data3); return E_NOINTERFACE; }
    rexl_add(&t->ref, 1); *o = &t->i[k]; return DD_OK;
}
static ULONG WINAPI d_AddRef(IFC *me) { return (ULONG)rexl_add(&DV(me)->ref, 1); }
static void vp_off(D7VP *v);
static ULONG WINAPI d_Release(IFC *me)
{
    D7 *t = DV(me), **pp; long n; int k; IFC *xi;
    if (t->ref <= 0) return 0;
    n = rexl_add(&t->ref, -1);
    if (n > 0) return (ULONG)n;
    in();
    for (pp = &g_dev; *pp; pp = &(*pp)->next) if (*pp == t) { *pp = t->next; break; }
    while (t->vps) vp_off(t->vps);
    if (t->d->rec) { RXSBLK *b = t->d->rec; t->d->rec = NULL; rx_release(b); }
    for (k = 0; k < 64; k++) if (t->sb[k]) rx_release(t->sb[k]);
    for (k = 0; k < NDC; k++) if (t->dc[k].d) rx_release(t->dc[k].d);
    rx_free(t->im.v); rx_free(t->im.ix); xi = t->xi;
    rx_release(t->d);
    for (k = 0; k < 8; k++) if (t->held[k]) rx_s_Release(t->held[k]);
    if (t->rti) rx_s_Release(t->rti);
    rx_free(t); out(0);
    rx_x_let(xi);
    return 0;
}
static HRESULT target(D7 *t, IFC *si)                                /* the surface the device draws into; it is kept */
{
    DDSF *s = SURF(si); IFC *old = t->rti; RXSURF *r;
    if (!s) return DDERR_INVALIDPARAMS;
    if (!(s->caps & DDSCAPS_3DDEVICE)) return DDERR_INVALIDCAPS;
    if (!rx_can_target(s->fmt)) return DDERR_INVALIDPIXELFORMAT;     /* (palette pixels: not drawn in three dimensions) */
    r = astarget(s); if (!r) return DDERR_OUTOFMEMORY;
    rx_if_add(si, &s->ref); t->rti = si; t->rt = s; rx_bind((RXOBJ **)&t->d->rt, &r->o);
    t->zs = s->zb; rx_bind((RXOBJ **)&t->d->ds, s->zb ? (RXOBJ *)astarget(s->zb) : NULL); t->d->dirty = 1;
    if (old) rx_s_Release(old);
    return DD_OK;
}
static void blendmode(D7 *t, DWORD v)                                /* TEXTUREMAPBLEND as states of the first stage */
{
    static const BYTE op[9][2] = { { 4, 2 }, { 2, 2 }, { 4, 2 }, { 13, 3 }, { 4, 4 }, { 2, 2 }, { 4, 2 }, { 2, 2 }, { 7, 3 } };      /* colour, alpha; argument 1 texture, 2 what comes in */
    RXDEV *d = t->d;
    if (v > 8) return;
    if (v == 5 || v == 6) rx_once("D3DTBLEND_DECALMASK or MODULATEMASK (no mask)");
    t->blend = (int)v;
    rx_tss(d, 0, D3DTSS_COLOROP, op[v][0]); rx_tss(d, 0, D3DTSS_ALPHAOP, op[v][1]); rx_tss(d, 0, D3DTSS_COLORARG1, 2); rx_tss(d, 0, D3DTSS_ALPHAARG1, 2); rx_tss(d, 0, D3DTSS_COLORARG2, 1); rx_tss(d, 0, D3DTSS_ALPHAARG2, 1);
}
static HRESULT WINAPI o_CreateDevice(IFC *me, const GUID *g, IFC *si, IFC **o, void *outer)      /* outer: version 3 only */
{
    static const DWORD def[][2] = { { 3, 1 }, { 4, 0 }, { 17, 1 }, { 18, 1 }, { 44, 1 }, { 45, 1 } };
    D7 *t; RXDEV *d; int k, ver = me->ver; const GUID *id = NULL; HRESULT h;
    if (outer) return CLASS_E_NOAGGREGATION;
    if (!g || !si || !o) return DDERR_INVALIDPARAMS;
    *o = NULL;
    for (k = 0; k < 3; k++) if (is(g, g_devs[k].id) && (k < 2 || ver == 7)) id = g_devs[k].id;
    if (is(g, &id_mmx)) id = &id_rgb;
    if (!id) { if (is(g, &id_ramp)) rx_once("Direct3D's ramp device (one colour channel)"); return DDERR_INVALIDPARAMS; }
    t = (D7 *)rx_alloc(sizeof *t); d = (RXDEV *)rx_obj(sizeof *d, RXO_DEV, NULL, NULL); if (!t || !d) { rx_free(t); rx_free(d); return DDERR_OUTOFMEMORY; }
    for (k = 0; k < 3; k++) { t->i[k].vt = vt(T_DEV2 + k); t->i[k].o = t; t->i[k].ver = k == 2 ? 7 : k + 2; }
    t->ref = 1; t->ver = ver; t->d = d; t->x = DDO(me); t->id = id; d->ver = ver;
    in(); h = target(t, si);
    if (h != DD_OK) { rx_free(d); rx_free(t); return out(h); }
    rx_state_init(d);
    for (k = 0; k < 8; k++) { d->s.tss[k][12] = d->s.tss[k][13] = d->s.tss[k][14] = d->s.tss[k][16] = d->s.tss[k][17] = d->s.tss[k][18] = d->s.tss[k][21] = 1; if (ver < 7) d->s.tss[k][D3DTSS_COLOROP] = d->s.tss[k][D3DTSS_ALPHAOP] = 1; }
    for (k = 0; k < 6; k++) d->s.rs[def[k][0]] = def[k][1];
    memset(&t->proj, 0, sizeof t->proj); for (k = 0; k < 4; k++) ((float *)&t->proj)[k * 5] = 1.0f;
    if (ver < 7) { d->s.rs[D3DRS_NORMALIZENORMALS] = 1; blendmode(t, 2); d->s.rs[21] = 2; t->ls[8] = 1; }
    if (ver == 2) d->s.rs[D3DRS_SPECULARENABLE] = 1;
    t->xi = me; rx_if_add(me, &t->x->ref); t->next = g_dev; g_dev = t; d->dirty = 1;
    rx_log("Direct3D %d: device on a surface %dx%d format %lu, depth buffer %s", ver, t->rt->w, t->rt->h, t->rt->fmt, t->zs ? "yes" : "no");
    *o = &t->i[ver == 7 ? 2 : ver - 2];
    return out(DD_OK);
}
static HRESULT WINAPI o_CreateDevice2(IFC *me, const GUID *g, IFC *si, IFC **o) { return o_CreateDevice(me, g, si, o, NULL); }
static HRESULT WINAPI d_GetDirect3D(IFC *me, IFC **o) { D7 *t = DV(me); if (!o) return DDERR_INVALIDPARAMS; *o = &t->x->i[me->ver == 7 ? 7 : me->ver + 3]; rx_if_add(*o, &t->x->ref); return DD_OK; }
static HRESULT WINAPI d_SetRenderTarget(IFC *me, IFC *s, DWORD fl) { (void)fl; in(); return out(target(DV(me), s)); }
static HRESULT WINAPI d_GetRenderTarget(IFC *me, IFC **o) { D7 *t = DV(me); if (!o) return DDERR_INVALIDPARAMS; *o = &t->rt->i[me->ver == 7 ? 4 : me->ver == 3 ? 3 : 0]; rx_if_add(*o, &t->rt->ref); return DD_OK; }
static HRESULT WINAPI d_GetCaps(IFC *me, DESC *hw, DESC *sw) { DESC c; if (!hw && !sw) return DDERR_INVALIDPARAMS; caps6(&c, DV(me)->id); return put6(hw, &c) && put6(sw, &c) ? DD_OK : DDERR_INVALIDPARAMS; }
static HRESULT WINAPI d_GetCaps7(IFC *me, DESC7 *c) { if (!c) return DDERR_INVALIDPARAMS; caps7(c, DV(me)->id); return DD_OK; }
static HRESULT WINAPI d_No1(IFC *me, void *a) { (void)me; (void)a; return DDERR_UNSUPPORTED; }
static HRESULT WINAPI d_No2(IFC *me, void *a, void *b) { (void)me; (void)a; (void)b; return DDERR_UNSUPPORTED; }
static HRESULT WINAPI d_BeginScene(IFC *me) { D7 *t = DV(me); if (LOST(t->rt)) return DDERR_SURFACELOST; if (t->d->scene) return DDE(760); t->d->scene = 1; return DD_OK; }
static HRESULT WINAPI d_EndScene(IFC *me) { D7 *t = DV(me); if (!t->d->scene) return DDE(761); t->d->scene = 0; return DD_OK; }

/* ---- states -------------------------------------------------------------------------- */
static DDSF *byhandle(D7 *t, DWORD h) { DDSF *s; for (s = t->x->all; s; s = s->next) if ((DWORD)s == h && (s->caps & DDSCAPS_TEXTURE)) return s; return NULL; }        /* a texture handle is the surface's address */
static HRESULT settex(D7 *t, DWORD n, DDSF *s, IFC *i)               /* i: the interface that is kept (NULL for handles, which keep nothing) */
{
    IFC *old; RXT *x = NULL;
    if (n >= 8) return DDERR_INVALIDPARAMS;
    if (s && !(s->caps & DDSCAPS_TEXTURE)) return DDERR_INVALIDPARAMS;
    if (s && !rx_can_texture(s->fmt)) return DDERR_INVALIDPIXELFORMAT;
    if (s && (x = astexture(s)) == NULL) return DDERR_OUTOFMEMORY;
    if (i && !t->d->rec) rx_if_add(i, &s->ref);
    rx_tex(t->d, n, x);
    if (!t->d->rec) { old = t->held[n]; t->held[n] = i; if (old) rx_s_Release(old); }
    return DD_OK;
}
static void filters(RXDEV *d, DWORD n, DWORD v)                      /* D3DFILTER_... of versions 2 to 6 (render states 17, 18) */
{
    static const BYTE f[7] = { 1, 1, 2, 1, 1, 2, 2 }, mip[7] = { 0, 0, 0, 1, 2, 1, 2 };      /* 1 nearest 2 linear 3 mip nearest 4 mip linear 5 linear mip nearest 6 linear mip linear */
    if (v > 6) return;
    rx_smp(d, 0, n == 17 ? D3DSAMP_MAGFILTER : D3DSAMP_MINFILTER, f[v]);
    if (n == 18) rx_smp(d, 0, D3DSAMP_MIPFILTER, mip[v]);
}
static HRESULT WINAPI d_SetRenderState(IFC *me, DWORD n, DWORD v)
{
    D7 *t = DV(me); RXDEV *d = t->d; HRESULT h = DD_OK;
    if (n >= 210) return DDERR_INVALIDPARAMS;
    in(); rx_rs(d, n, v);
    switch (n) {
    case 1: { DDSF *s = v ? byhandle(t, v) : NULL; if (v && !s) h = DDERR_INVALIDPARAMS; else h = settex(t, 0, s, NULL); break; }
    case 3: rx_smp(d, 0, D3DSAMP_ADDRESSU, v); rx_smp(d, 0, D3DSAMP_ADDRESSV, v); break;
    case 5: case 6: if (v) rx_once("render state WRAPU or WRAPV"); break;
    case 10: if (v & 0xFFFF) rx_once("render state LINEPATTERN"); break;
    case 17: case 18: filters(d, n, v); break;
    case 21: blendmode(t, v); break;
    case 33: case 39: if (v) rx_once("stippled alpha or an area pattern"); break;
    case 43: rx_smp(d, 0, D3DSAMP_BORDERCOLOR, v); break;
    case 44: rx_smp(d, 0, D3DSAMP_ADDRESSU, v); break;
    case 45: rx_smp(d, 0, D3DSAMP_ADDRESSV, v); break;
    case 46: rx_smp(d, 0, D3DSAMP_MIPMAPLODBIAS, v); break;
    default: break;
    }
    return out(h);
}
static HRESULT WINAPI d_GetRenderState(IFC *me, DWORD n, DWORD *v) { if (!v || n >= 210) return DDERR_INVALIDPARAMS; *v = DV(me)->d->s.rs[n]; return DD_OK; }
static HRESULT WINAPI d_SetTextureStageState(IFC *me, DWORD s, DWORD n, DWORD v)
{
    D7 *t = DV(me); RXDEV *d = t->d;
    if (s >= 8 || n < 1 || n >= 33) return DDERR_INVALIDPARAMS;
    in(); rx_tss(d, s, n, v); if (!s && n <= 6) t->blend = 0;
    rx_tss_smp(d, s, n, v);                                          /* what became a sampler state later */
    return out(DD_OK);
}
static HRESULT WINAPI d_GetTextureStageState(IFC *me, DWORD s, DWORD n, DWORD *v) { if (!v || s >= 8 || n < 1 || n >= 33) return DDERR_INVALIDPARAMS; *v = DV(me)->d->s.tss[s][n]; return DD_OK; }
static HRESULT WINAPI d_SetTexture(IFC *me, DWORD n, IFC *i) { in(); return out(settex(DV(me), n, SURF(i), i)); }
static HRESULT WINAPI d_GetTexture(IFC *me, DWORD n, IFC **o)
{
    D7 *t = DV(me); DDSF *s; RXT *x;
    if (!o || n >= 8) return DDERR_INVALIDPARAMS;
    *o = NULL; x = t->d->s.tex[n]; s = x ? (DDSF *)x->o.vt : NULL; if (!s) return DD_OK;
    *o = &s->i[me->ver == 7 ? 4 : 7]; rx_if_add(*o, &s->ref); return DD_OK;
}
static HRESULT WINAPI d_ValidateDevice(IFC *me, DWORD *n)
{
    RXDEV *d = DV(me)->d; int i;
    for (i = 0; i < 8 && d->s.tss[i][D3DTSS_COLOROP] > 1; i++) {
        DWORD a = d->s.tss[i][D3DTSS_COLOROP], b = d->s.tss[i][D3DTSS_ALPHAOP];
        if (a == 17 || a == 22 || a == 23 || a > 24) return DDE(2073);
        if (b == 17 || b == 22 || b == 23 || b > 24) return DDE(2075);
    }
    if (n) *n = 1;
    return DD_OK;
}
/* transforms: 1 to 3 are world, view and projection, 4 to 6 more world matrices, 16 to 23 textures */
static DWORD xfn(DWORD n) { return n == 1 ? 256 : n >= 4 && n <= 6 ? n + 253 : n; }
static void vp_use(D7 *t);
static HRESULT xform(IFC *me, DWORD n, const D3DMATRIX *m, int mul)
{
    D7 *t = DV(me); HRESULT h;
    if (!m || rx_xfi(xfn(n)) < 0) return DDERR_INVALIDPARAMS;
    in();
    if (n == 3 && t->ver < 7) { if (mul) { D3DMATRIX a; rx_mmul(&a, m, &t->proj); t->proj = a; } else t->proj = *m; vp_use(t); return out(DD_OK); }
    h = rx_xf(t->d, xfn(n), m, mul); return out(hr(h));
}
static HRESULT WINAPI d_SetTransform(IFC *me, DWORD n, const D3DMATRIX *m) { return xform(me, n, m, 0); }
static HRESULT WINAPI d_MultiplyTransform(IFC *me, DWORD n, const D3DMATRIX *m) { return xform(me, n, m, 1); }
static HRESULT WINAPI d_GetTransform(IFC *me, DWORD n, D3DMATRIX *m) { D7 *t = DV(me); int i = rx_xfi(xfn(n)); if (!m || i < 0) return DDERR_INVALIDPARAMS; *m = n == 3 && t->ver < 7 ? t->proj : t->d->s.xf[i]; return DD_OK; }
/* light states of versions 2 to 6: 1 material 2 ambient 3 colour model 4 fog mode 5 start 6 end 7 density 8 vertex colours */
static D7MT *mat(DWORD h) { D7MT *m; for (m = g_mat; m; m = m->next) if ((DWORD)m == h) return m; return NULL; }
static HRESULT WINAPI d_SetLightState(IFC *me, DWORD n, DWORD v)
{
    static const BYTE to[9] = { 0, 0, D3DRS_AMBIENT, 0, D3DRS_FOGVERTEXMODE, D3DRS_FOGSTART, D3DRS_FOGEND, D3DRS_FOGDENSITY, D3DRS_COLORVERTEX }; D7 *t = DV(me);
    if (n < 1 || n > 8 || (n == 1 && v && !mat(v))) return DDERR_INVALIDPARAMS;
    in(); t->ls[n] = v;
    if (n == 1) { t->mat = v ? mat(v) : NULL; if (t->mat) t->d->s.mat = t->mat->m.m; } else if (to[n]) rx_rs(t->d, to[n], v);
    return out(DD_OK);
}
static HRESULT WINAPI d_GetLightState(IFC *me, DWORD n, DWORD *v) { if (!v || n < 1 || n > 8) return DDERR_INVALIDPARAMS; *v = DV(me)->ls[n]; return DD_OK; }
static HRESULT WINAPI d_SetClipStatus(IFC *me, const float *c) { if (!c) return DDERR_INVALIDPARAMS; memcpy(DV(me)->cs, c, 32); return DD_OK; }
static HRESULT WINAPI d_GetClipStatus(IFC *me, float *c) { if (!c) return DDERR_INVALIDPARAMS; memcpy(c, DV(me)->cs, 32); return DD_OK; }

/* ---- drawing --------------------------------------------------------------------------- */
#define V_POS(f) ((f) & 0x400E)
static DWORD fvfof(int ver, DWORD v) { return ver > 2 ? v : v == 1 ? 0x112 : v == 2 ? 0x1E2 : v == 3 ? 0x1C4 : 0; }         /* version 2: D3DVT_VERTEX, LVERTEX, TLVERTEX */
static RXDECL *decl(D7 *t, DWORD fvf)
{
    D3DVERTEXELEMENT9 e[24]; int k, n, i; RXDECL *v;
    for (k = 0; k < NDC; k++) if (t->dc[k].d && t->dc[k].fvf == fvf) return t->dc[k].d;
    n = rx_fvf_decl(fvf, e); if (!n || !V_POS(fvf)) return NULL;
    for (k = i = 0; k < n; k++) if (e[k].Usage != 4) e[i++] = e[k];  /* 0x20 is D3DFVF_RESERVED1 here, a gap, not yet a point size */
    v = rx_decl(t->d, e, i, fvf, NULL); if (!v) return NULL;
    k = t->ndc++ % NDC; if (t->dc[k].d) rx_release(t->dc[k].d);
    t->dc[k].fvf = fvf; t->dc[k].d = v; return v;
}
static HRESULT draw(D7 *t, DWORD prim, DWORD fvf, const void *v, UINT st, UINT nv, const WORD *idx, UINT ni, DWORD fl)
{
    RXDEV *d = t->d; HRESULT h; RXDECL *e; UINT n = idx ? ni : nv, lo = prim == 1 ? 1 : prim < 4 ? 2 : 3;
    if (prim < 1 || prim > 6 || !v) return DDERR_INVALIDPARAMS;
    if (n < lo) return DD_OK;
    n = prim == 1 ? n : prim == 2 ? n / 2 : prim == 3 ? n - 1 : prim == 4 ? n / 3 : n - 2;
    in(); e = decl(t, fvf); if (!e) { rx_log("vertex format %lX", fvf); return out(ERR_FVF); }
    h = look(t); if (h != DD_OK) return out(h);
    rx_bind((RXOBJ **)&d->s.decl, &e->o); d->s.fvf = fvf;
    if (t->ver < 7) d->s.rs[D3DRS_LIGHTING] = t->mat && (fvf & D3DFVF_NORMAL) && !(fl & 16);       /* a material is set, the vertices have normals, not D3DDP_DONOTLIGHT */
    h = rx_drawcall(d, (int)prim, n, 0, 0, idx != NULL, v, st, idx, 2);
    t->rt->uniq++; if (t->rt == t->x->front) rx_dd_changed(t->rt, NULL);
    return out(hr(h));
}
static HRESULT WINAPI d_DrawPrimitive(IFC *me, DWORD p, DWORD f, void *v, DWORD n, DWORD fl) { f = fvfof(me->ver, f); return f ? draw(DV(me), p, f, v, rx_fvf_size(f), n, NULL, 0, fl) : ERR_VERTEXTYPE; }
static HRESULT WINAPI d_DrawIndexedPrimitive(IFC *me, DWORD p, DWORD f, void *v, DWORD n, WORD *ix, DWORD ni, DWORD fl) { f = fvfof(me->ver, f); if (!ix) return DDERR_INVALIDPARAMS; return f ? draw(DV(me), p, f, v, rx_fvf_size(f), n, ix, ni, fl) : ERR_VERTEXTYPE; }
static HRESULT strided(D7 *t, DWORD p, DWORD f, const STRIDED *s, DWORD n, const WORD *ix, DWORD ni, DWORD fl)      /* put together as ordinary vertices first */
{
    static const BYTE sz[5] = { 4, 8, 12, 16, 4 }; D3DVERTEXELEMENT9 e[24]; int c = rx_fvf_decl(f, e), k; UINT st = rx_fvf_size(f), i; BYTE *b; HRESULT h;
    if (!s || !c || !n || n > 65536UL) return DDERR_INVALIDPARAMS;
    b = (BYTE *)rx_alloc(n * st); if (!b) return DDERR_OUTOFMEMORY;
    for (k = 0; k < c; k++) {
        const STRIDE *q = e[k].Usage == 3 ? &s->nrm : e[k].Usage == 10 ? (e[k].UsageIndex ? &s->spc : &s->dif) : e[k].Usage == 5 ? &s->tex[e[k].UsageIndex] : &s->pos;
        if (e[k].Usage == 4 || !q->p || e[k].Type > 4) continue;
        for (i = 0; i < n; i++) memcpy(b + i * st + e[k].Offset, q->p + i * q->st, sz[e[k].Type]);
    }
    h = draw(t, p, f, b, st, n, ix, ni, fl); rx_free(b); return h;
}
static HRESULT WINAPI d_DrawPrimitiveStrided(IFC *me, DWORD p, DWORD f, STRIDED *s, DWORD n, DWORD fl) { return strided(DV(me), p, f, s, n, NULL, 0, fl); }
static HRESULT WINAPI d_DrawIndexedPrimitiveStrided(IFC *me, DWORD p, DWORD f, STRIDED *s, DWORD n, WORD *ix, DWORD ni, DWORD fl) { return ix ? strided(DV(me), p, f, s, n, ix, ni, fl) : DDERR_INVALIDPARAMS; }
static HRESULT vbdraw(IFC *me, DWORD p, IFC *b, DWORD at, DWORD n, const WORD *ix, DWORD ni, DWORD fl)
{
    D7VB *v = b ? (D7VB *)b->o : NULL;
    if (!v || at >= v->d.n) return DDERR_INVALIDPARAMS;
    if (v->locks) return DDE(2062);
    if (n > v->d.n - at) return DDERR_INVALIDPARAMS;
    if (ix) { DWORD k; for (k = 0; k < ni; k++) if (ix[k] >= v->d.n - at) return DDERR_INVALIDPARAMS; }
    return draw(DV(me), p, v->d.fvf, v->p + at * v->st, v->st, n, ix, ni, fl);
}
static HRESULT WINAPI d_DrawPrimitiveVB(IFC *me, DWORD p, IFC *b, DWORD at, DWORD n, DWORD fl) { return vbdraw(me, p, b, at, n, NULL, 0, fl); }
static HRESULT WINAPI d_DrawIndexedPrimitiveVB(IFC *me, DWORD p, IFC *b, WORD *ix, DWORD ni, DWORD fl) { return ix && b ? vbdraw(me, p, b, 0, ((D7VB *)b->o)->d.n, ix, ni, fl) : DDERR_INVALIDPARAMS; }
static HRESULT WINAPI d_DrawIndexedPrimitiveVB7(IFC *me, DWORD p, IFC *b, DWORD at, DWORD n, WORD *ix, DWORD ni, DWORD fl) { return ix ? vbdraw(me, p, b, at, n, ix, ni, fl) : DDERR_INVALIDPARAMS; }
/* vertex by vertex */
static HRESULT WINAPI d_Begin(IFC *me, DWORD p, DWORD f, DWORD fl)
{
    D7 *t = DV(me); (void)fl; f = fvfof(me->ver, f);
    if (p < 1 || p > 6 || !f || !rx_fvf_size(f)) return DDERR_INVALIDPARAMS;
    if (t->im.prim) return ERR_INBEGIN;
    t->im.prim = (int)p; t->im.fvf = f; t->im.st = rx_fvf_size(f); t->im.n = t->im.ni = 0; t->im.src = NULL; return DD_OK;
}
static HRESULT WINAPI d_BeginIndexed(IFC *me, DWORD p, DWORD f, void *v, DWORD n, DWORD fl) { HRESULT h; if (!v || !n) return DDERR_INVALIDPARAMS; h = d_Begin(me, p, f, fl); if (h == DD_OK) { DV(me)->im.src = v; DV(me)->im.n = n; } return h; }
static int room(void **p, UINT *cap, UINT need)                      /* bytes */
{
    void *q; UINT c;
    if (need <= *cap) return 1;
    c = need * 2 + 1024; q = rx_alloc(c); if (!q) return 0;
    if (*p) memcpy(q, *p, *cap);
    rx_free(*p); *p = q; *cap = c; return 1;
}
static HRESULT WINAPI d_Vertex(IFC *me, void *v)
{
    D7 *t = DV(me); void *b = t->im.v;
    if (!t->im.prim || t->im.src) return ERR_NOTINBEGIN;
    if (!v) return DDERR_INVALIDPARAMS;
    if (!room(&b, &t->im.cap, (t->im.n + 1) * t->im.st)) return DDERR_OUTOFMEMORY;
    t->im.v = (BYTE *)b; memcpy(t->im.v + t->im.n++ * t->im.st, v, t->im.st); return DD_OK;
}
static HRESULT WINAPI d_Index(IFC *me, WORD i) { D7 *t = DV(me); void *b = t->im.ix; if (!t->im.prim || !t->im.src) return ERR_NOTINBEGIN; if (!room(&b, &t->im.icap, (t->im.ni + 1) * 2)) return DDERR_OUTOFMEMORY; t->im.ix = (WORD *)b; t->im.ix[t->im.ni++] = i; return DD_OK; }
static HRESULT WINAPI d_End(IFC *me, DWORD fl) { D7 *t = DV(me); int p = t->im.prim; if (!p) return ERR_NOTINBEGIN; t->im.prim = 0; if (t->im.src) return t->im.ni ? draw(t, p, t->im.fvf, t->im.src, t->im.st, t->im.n, t->im.ix, t->im.ni, fl) : DD_OK; return t->im.n ? draw(t, p, t->im.fvf, t->im.v, t->im.st, t->im.n, NULL, 0, fl) : DD_OK; }
static HRESULT clear(D7 *t, DWORD n, const D3DRECT *r, DWORD fl, DWORD c, float z, DWORD st)
{
    HRESULT h; in(); h = look(t); if (h != DD_OK) return out(h);
    if ((fl & 6) && !t->d->ds) return out(ERR_NOZ);
    h = rx_clearcall(t->d, n, r, fl, c, z, st); t->rt->uniq++; if (t->rt == t->x->front) rx_dd_changed(t->rt, NULL);
    return out(hr(h));
}
static HRESULT WINAPI d_Clear(IFC *me, DWORD n, D3DRECT *r, DWORD fl, DWORD c, float z, DWORD st) { return clear(DV(me), n, r, fl, c, z, st); }
/* is a sphere to be seen?  D3DVIS_...: 1 cut, 2 outside, of the whole volume and (two bits each) of left, right, top, bottom, front, back */
static HRESULT WINAPI d_ComputeSphereVisibility(IFC *me, const float *c, const float *r, DWORD n, DWORD fl, DWORD *o)
{
    RXDEV *d = DV(me)->d; D3DMATRIX a, m; float p[6][4]; DWORD i; int k, j; (void)fl;
    if (!c || !r || !o || !n) return DDERR_INVALIDPARAMS;
    rx_mmul(&a, &d->s.xf[RXXF_WORLD], &d->s.xf[RXXF_VIEW]); rx_mmul(&m, &a, &d->s.xf[RXXF_PROJ]);
    for (j = 0; j < 4; j++) {
        const float *q = (const float *)&m + j * 4;
        p[0][j] = q[3] + q[0]; p[1][j] = q[3] - q[0]; p[2][j] = q[3] - q[1]; p[3][j] = q[3] + q[1]; p[4][j] = q[2]; p[5][j] = q[3] - q[2];
    }
    for (k = 0; k < 6; k++) { float l = (float)sqrt(p[k][0] * p[k][0] + p[k][1] * p[k][1] + p[k][2] * p[k][2]); if (l > 0) for (j = 0; j < 4; j++) p[k][j] /= l; }
    for (i = 0; i < n; i++, c += 3) for (o[i] = 0, k = 0; k < 6; k++) {
        float e = c[0] * p[k][0] + c[1] * p[k][1] + c[2] * p[k][2] + p[k][3]; DWORD s = e < -r[i] ? 2 : e < r[i] ? 1 : 0;
        o[i] |= s << (2 + k * 2); if (s == 2) o[i] = (o[i] & ~3UL) | 2; else if (s == 1 && !(o[i] & 3)) o[i] |= 1;
    }
    return DD_OK;
}

/* ---- version 7: states as in Direct3D 8 and 9 --------------------------------------------- */
#define ST (d->rec ? &d->rec->s : &d->s)
#define MK(f) if (d->rec) d->rec->m.f = 1; else d->dirty = 1
#define D RXDEV *d = DV(me)->d
static HRESULT WINAPI d_SetViewport(IFC *me, const D3DVIEWPORT9 *v) { D; if (!v || v->X + v->Width > (DWORD)DV(me)->rt->w || v->Y + v->Height > (DWORD)DV(me)->rt->h) return DDERR_INVALIDPARAMS; in(); ST->vp = *v; MK(vp); return out(DD_OK); }
static HRESULT WINAPI d_GetViewport(IFC *me, D3DVIEWPORT9 *v) { if (!v) return DDERR_INVALIDPARAMS; *v = DV(me)->d->s.vp; return DD_OK; }
static HRESULT WINAPI d_SetMaterial(IFC *me, const D3DMATERIAL9 *m) { D; if (!m) return DDERR_INVALIDPARAMS; in(); ST->mat = *m; MK(mat); return out(DD_OK); }
static HRESULT WINAPI d_GetMaterial(IFC *me, D3DMATERIAL9 *m) { if (!m) return DDERR_INVALIDPARAMS; *m = DV(me)->d->s.mat; return DD_OK; }
static HRESULT WINAPI d_SetLight(IFC *me, DWORD i, const D3DLIGHT9 *l) { D; RXLIGHT *q; if (!l || l->Type < 1 || l->Type > 3) return DDERR_INVALIDPARAMS; in(); q = rx_light(ST, i, 1); if (!q) return out(DDERR_OUTOFMEMORY); q->l = *l; MK(lt); return out(DD_OK); }
static HRESULT WINAPI d_GetLight(IFC *me, DWORD i, D3DLIGHT9 *l) { RXLIGHT *q = rx_light(&DV(me)->d->s, i, 0); if (!l || !q) return DDERR_INVALIDPARAMS; *l = q->l; return DD_OK; }
static HRESULT WINAPI d_LightEnable(IFC *me, DWORD i, BOOL b) { D; RXLIGHT *q; in(); q = rx_light(ST, i, 1); if (!q) return out(DDERR_OUTOFMEMORY); q->on = b != 0; MK(lt); return out(DD_OK); }
static HRESULT WINAPI d_GetLightEnable(IFC *me, DWORD i, BOOL *b) { RXLIGHT *q = rx_light(&DV(me)->d->s, i, 0); if (!b || !q) return DDERR_INVALIDPARAMS; *b = q->on; return DD_OK; }
static HRESULT WINAPI d_SetClipPlane(IFC *me, DWORD i, const float *p) { D; if (i >= 6 || !p) return DDERR_INVALIDPARAMS; in(); memcpy(ST->clip[i], p, 16); MK(clip[i]); return out(DD_OK); }
static HRESULT WINAPI d_GetClipPlane(IFC *me, DWORD i, float *p) { if (i >= 6 || !p) return DDERR_INVALIDPARAMS; memcpy(p, DV(me)->d->s.clip[i], 16); return DD_OK; }
static HRESULT WINAPI d_GetInfo(IFC *me, DWORD i, void *p, DWORD n) { (void)me; (void)i; (void)p; (void)n; return S_FALSE; }
static HRESULT WINAPI d_PreLoad(IFC *me, IFC *s) { (void)me; return s ? DD_OK : DDERR_INVALIDPARAMS; }
/* state blocks: a handle is its place in the table, from 1 */
static HRESULT sbnew(D7 *t, RXSBLK *b, DWORD *h) { int k; for (k = 0; k < 64 && t->sb[k]; k++) {} if (k == 64) { rx_release(b); rx_once("more than 64 state blocks"); return DDERR_OUTOFMEMORY; } t->sb[k] = b; *h = (DWORD)k + 1; return DD_OK; }
static RXSBLK *sb(D7 *t, DWORD h) { return h >= 1 && h <= 64 ? t->sb[h - 1] : NULL; }
static HRESULT WINAPI d_BeginStateBlock(IFC *me) { D; if (d->rec) return DDE(2101); d->rec = (RXSBLK *)rx_obj(sizeof *d->rec, RXO_SBLK, d, NULL); return d->rec ? DD_OK : DDERR_OUTOFMEMORY; }
static HRESULT WINAPI d_EndStateBlock(IFC *me, DWORD *h) { D; RXSBLK *b = d->rec; if (!b) return DDE(2102); if (!h) return DDERR_INVALIDPARAMS; d->rec = NULL; return sbnew(DV(me), b, h); }
static HRESULT WINAPI d_CreateStateBlock(IFC *me, DWORD k, DWORD *h)
{
    D; RXSBLK *b;
    if (!h || k < 1 || k > 3) return DDERR_INVALIDPARAMS;
    if (d->rec) return DDE(2101);
    b = (RXSBLK *)rx_obj(sizeof *b, RXO_SBLK, d, NULL); if (!b) return DDERR_OUTOFMEMORY;
    in(); rx_mask_type(&b->m, (int)k); rx_capture(d, b); return out(sbnew(DV(me), b, h));
}
static HRESULT WINAPI d_ApplyStateBlock(IFC *me, DWORD h) { D; RXSBLK *b = sb(DV(me), h); if (d->rec) return DDE(2101); if (!b) return DDE(2100); in(); rx_apply(d, b); return out(DD_OK); }
static HRESULT WINAPI d_CaptureStateBlock(IFC *me, DWORD h) { D; RXSBLK *b = sb(DV(me), h); if (d->rec) return DDE(2101); if (!b) return DDE(2100); in(); rx_capture(d, b); return out(DD_OK); }
static HRESULT WINAPI d_DeleteStateBlock(IFC *me, DWORD h) { D; RXSBLK *b = sb(DV(me), h); if (d->rec) return DDE(2101); if (!b) return DDE(2100); in(); DV(me)->sb[h - 1] = NULL; rx_release(b); return out(DD_OK); }

/* ---- textures ---------------------------------------------------------------------------------- */
static HRESULT copy(DDSF *d, const POINT *p, DDSF *s, const RECT *r)  /* level by level, from the source's level that is as large */
{
    RECT a, b; int k;
    if (!d || !s || d->fmt != s->fmt) return DDERR_INVALIDPARAMS;
    if (r) a = *r; else SetRect(&a, 0, 0, s->w, s->h);
    b = a; OffsetRect(&b, (p ? p->x : 0) - a.left, (p ? p->y : 0) - a.top);
    if (!r && !p) { while (s && (s->w != d->w || s->h != d->h)) s = s->mip; if (!s) return DDERR_INVALIDPARAMS; SetRect(&a, 0, 0, s->w, s->h); b = a; }
    if (d->fmt == RXF_P8 && s->pal && d->pal && s->pal != d->pal) { memcpy(d->pal->e, s->pal->e, sizeof s->pal->e); memcpy(d->pal->rgb, s->pal->rgb, sizeof s->pal->rgb); d->pal->seq++; }
    for (k = 0; d && s; k++, d = d->mip, s = s->mip) {
        RXIMG x, y; x.bits = d->m->p; x.pitch = d->pitch; x.w = d->w; x.h = d->h; x.fmt = d->fmt; x.pal = NULL; y.bits = s->m->p; y.pitch = s->pitch; y.w = s->w; y.h = s->h; y.fmt = s->fmt; y.pal = NULL;
        if (!rx_copy(&x, &b, &y, &a, RX_FLT_POINT)) return k ? DD_OK : DDERR_INVALIDPARAMS;
        d->uniq++;
        a.left >>= 1; a.top >>= 1; a.right = RX_MAX(a.right >> 1, a.left + 1); a.bottom = RX_MAX(a.bottom >> 1, a.top + 1); b.left >>= 1; b.top >>= 1; b.right = b.left + a.right - a.left; b.bottom = b.top + a.bottom - a.top;
        if (d->mip && (b.right > d->mip->w || b.bottom > d->mip->h)) break;
    }
    return DD_OK;
}
static HRESULT WINAPI d_Load(IFC *me, IFC *d, POINT *p, IFC *s, RECT *r, DWORD fl) { (void)me; (void)fl; in(); return out(copy(SURF(d), p, SURF(s), r)); }
static HRESULT WINAPI t_Load(IFC *me, IFC *s)
{
    DDSF *d = SURF(me), *q = SURF(s); HRESULT h;
    if (!q) return DDERR_INVALIDPARAMS;
    if (d == q) return DD_OK;
    in(); h = copy(d, NULL, q, NULL); if (h != DD_OK) return out(DDE(725));
    if (q->hask[3]) { d->hask[3] = 1; d->key[3] = q->key[3]; }
    for (; d; d = d->mip) d->caps &= ~DDSCAPS_ALLOCONLOAD;
    return out(h);
}
static HRESULT WINAPI t_GetHandle(IFC *me, IFC *dev, DWORD *h) { if (!dev || !h) return DDERR_INVALIDPARAMS; *h = (DWORD)SURF(me); return DD_OK; }
static HRESULT WINAPI t_PaletteChanged(IFC *me, DWORD at, DWORD n) { (void)at; (void)n; SURF(me)->uniq++; return DD_OK; }
static HRESULT WINAPI t_Initialize(IFC *me, void *a, void *b) { (void)me; (void)a; (void)b; return DDERR_ALREADYINITIALIZED; }
static HRESULT WINAPI t_Unload(IFC *me) { (void)me; return DDERR_UNSUPPORTED; }

/* ---- lights and materials of versions 2 to 6 ------------------------------------------------------ */
static void lights(D7VP *v)                                          /* those of the viewport in use, as the device's 0, 1, 2 ... */
{
    D7LT *l; RXSTATE *s; int n = 0, k;
    if (!v->dev || v->dev->cur != v) return;
    s = &v->dev->d->s;
    for (k = 0; k < s->nlt; k++) s->lt[k].on = 0;
    for (l = v->lt; l; l = l->next, n++) {
        RXLIGHT *q = rx_light(s, (DWORD)n, 1); const OLIGHT *o = &l->l; D3DLIGHT9 *d;
        if (!q) break;
        d = &q->l; memset(d, 0, sizeof *d); q->on = o->size != sizeof(OLIGHT) || (o->flags & 1);      /* D3DLIGHT_ACTIVE */
        d->Type = (D3DLIGHTTYPE)(o->type == 3 ? 3 : o->type == 2 ? 2 : 1);                             /* a parallel point light (4) and GLSPOT (5) as a point */
        memcpy(&d->Diffuse, o->col, 16);
        if (o->size != sizeof(OLIGHT) || !(o->flags & 2)) d->Specular = d->Diffuse;                    /* D3DLIGHT_NO_SPECULAR */
        memcpy(&d->Position, o->pos, 12); memcpy(&d->Direction, o->dir, 12); d->Range = o->range; d->Falloff = o->falloff; d->Attenuation0 = o->att[0]; d->Attenuation1 = o->att[1]; d->Attenuation2 = o->att[2]; d->Theta = o->theta; d->Phi = o->phi;
    }
}
static HRESULT WINAPI l_QueryInterface(IFC *me, const GUID *g, void **o) { D7LT *l = (D7LT *)me->o; return ask(&l->i, &l->ref, lt_id, 1, g, o); }
static ULONG WINAPI l_AddRef(IFC *me) { return (ULONG)rexl_add(&((D7LT *)me->o)->ref, 1); }
static ULONG WINAPI l_Release(IFC *me) { D7LT *l = (D7LT *)me->o; long n = rexl_add(&l->ref, -1); if (n <= 0) rx_free(l); return n > 0 ? (ULONG)n : 0; }
static HRESULT WINAPI z_Initialize(IFC *me, void *a) { (void)me; (void)a; return DDERR_ALREADYINITIALIZED; }
static HRESULT WINAPI l_SetLight(IFC *me, const OLIGHT *l) { D7LT *t = (D7LT *)me->o; if (!l || (l->size != 76 && l->size != sizeof *l)) return DDERR_INVALIDPARAMS; if (l->type < 1 || l->type > 5) return DDERR_INVALIDPARAMS; in(); memcpy(&t->l, l, l->size); if (t->vp) lights(t->vp); return out(DD_OK); }
static HRESULT WINAPI l_GetLight(IFC *me, OLIGHT *l) { D7LT *t = (D7LT *)me->o; DWORD n; if (!l || ((n = l->size) != 76 && n != sizeof *l)) return DDERR_INVALIDPARAMS; memcpy(l, &t->l, n); l->size = n; return DD_OK; }
static HRESULT WINAPI o_CreateLight(IFC *me, IFC **o, void *u) { D7LT *l; (void)me; if (u) return CLASS_E_NOAGGREGATION; if (!o) return DDERR_INVALIDPARAMS; *o = NULL; l = (D7LT *)rx_alloc(sizeof *l); if (!l) return DDERR_OUTOFMEMORY; l->i.vt = vt(T_LT); l->i.o = l; l->ref = 1; l->l.size = 76; l->l.type = 1; *o = &l->i; return DD_OK; }

static HRESULT WINAPI m_QueryInterface(IFC *me, const GUID *g, void **o) { D7MT *m = (D7MT *)me->o; return ask(m->i, &m->ref, mt_id, 3, g, o); }
static ULONG WINAPI m_AddRef(IFC *me) { return (ULONG)rexl_add(&((D7MT *)me->o)->ref, 1); }
static ULONG WINAPI m_Release(IFC *me)
{
    D7MT *m = (D7MT *)me->o, **pp; long n = rexl_add(&m->ref, -1); D7 *t; D7VP *v;
    if (n > 0) return (ULONG)n;
    in(); for (pp = &g_mat; *pp; pp = &(*pp)->next) if (*pp == m) { *pp = m->next; break; }
    for (t = g_dev; t; t = t->next) { if (t->mat == m) { t->mat = NULL; t->ls[1] = 0; } for (v = t->vps; v; v = v->next) if (v->bg == m) v->bg = NULL; }
    rx_free(m); return (ULONG)out(0);
}
static HRESULT WINAPI m_SetMaterial(IFC *me, const OMAT *m) { D7MT *q = (D7MT *)me->o; D7 *t; if (!m || m->size != sizeof *m) return DDERR_INVALIDPARAMS; in(); q->m = *m; for (t = g_dev; t; t = t->next) if (t->mat == q) t->d->s.mat = m->m; return out(DD_OK); }
static HRESULT WINAPI m_GetMaterial(IFC *me, OMAT *m) { if (!m || m->size != sizeof *m) return DDERR_INVALIDPARAMS; *m = ((D7MT *)me->o)->m; m->size = sizeof *m; return DD_OK; }
static HRESULT WINAPI m_GetHandle(IFC *me, IFC *d, DWORD *h) { if (!d || !h) return DDERR_INVALIDPARAMS; *h = (DWORD)me->o; return DD_OK; }
static HRESULT WINAPI m_Reserve(IFC *me) { (void)me; return DDERR_UNSUPPORTED; }
static HRESULT WINAPI o_CreateMaterial(IFC *me, IFC **o, void *u)
{
    D7MT *m; int k;
    if (u) return CLASS_E_NOAGGREGATION;
    if (!o) return DDERR_INVALIDPARAMS;
    *o = NULL; m = (D7MT *)rx_alloc(sizeof *m); if (!m) return DDERR_OUTOFMEMORY;
    for (k = 0; k < 3; k++) { m->i[k].vt = vt(k ? T_MT : T_MT1); m->i[k].o = m; m->i[k].ver = k + 1; }
    m->ref = 1; m->m.size = sizeof m->m; in(); m->next = g_mat; g_mat = m; *o = &m->i[me->ver - 1]; return out(DD_OK);
}

/* ---- viewports of versions 2 to 6 --------------------------------------------------------------------- */
/* Its rectangle goes to the device; its scale (D3DVIEWPORT) or clip volume
 * (D3DVIEWPORT2) becomes a matrix behind the projection. */
static void vp_use(D7 *t)
{
    D7VP *v = t->cur; RXDEV *d = t->d; D3DMATRIX c; float *m = (float *)&c; const OVIEW *o; D3DVIEWPORT9 *p = &d->s.vp;
    d->dirty = 1;
    if (!v || !v->set) { d->s.xf[RXXF_PROJ] = t->proj; return; }
    o = &v->v; memset(&c, 0, sizeof c); m[0] = m[5] = m[10] = m[15] = 1.0f;
    p->X = o->x; p->Y = o->y; p->Width = o->w; p->Height = o->h; p->MinZ = 0; p->MaxZ = 1.0f;
    if (v->set == 2) {
        if (o->c != 0 && o->d != 0) { m[0] = 2.0f / o->c; m[5] = 2.0f / o->d; m[12] = -2.0f * o->a / o->c - 1.0f; m[13] = -2.0f * o->b / o->d + 1.0f; }
        if (o->maxz != o->minz) { m[10] = 1.0f / (o->maxz - o->minz); m[14] = -o->minz / (o->maxz - o->minz); }
    } else if (o->w && o->h) { m[0] = 2.0f * o->a / o->w; m[5] = 2.0f * o->b / o->h; }
    rx_mmul(&d->s.xf[RXXF_PROJ], &t->proj, &c);
}
#define VP(f) ((D7VP *)(f)->o)
static HRESULT WINAPI v_QueryInterface(IFC *me, const GUID *g, void **o) { D7VP *v = VP(me); return ask(v->i, &v->ref, vp_id, 3, g, o); }
static ULONG WINAPI v_AddRef(IFC *me) { return (ULONG)rexl_add(&VP(me)->ref, 1); }
static ULONG WINAPI v_Release(IFC *me)                               /* (a device it was added to has a reference) */
{
    D7VP *v = VP(me); long n = rexl_add(&v->ref, -1); D7LT *l;
    if (n > 0) return (ULONG)n;
    in(); while ((l = v->lt) != NULL) { v->lt = l->next; l->next = NULL; l->vp = NULL; l_Release(&l->i); }
    rx_free(v); return (ULONG)out(0);
}
static void vp_off(D7VP *v)                                          /* away from its device */
{
    D7 *t = v->dev; D7VP **pp;
    for (pp = &t->vps; *pp; pp = &(*pp)->next) if (*pp == v) { *pp = v->next; break; }
    if (t->cur == v) t->cur = NULL;
    v->dev = NULL; v->next = NULL; v_Release(&v->i[0]);
}
static HRESULT WINAPI o_CreateViewport(IFC *me, IFC **o, void *u)
{
    D7VP *v; int k;
    if (u) return CLASS_E_NOAGGREGATION;
    if (!o) return DDERR_INVALIDPARAMS;
    *o = NULL; v = (D7VP *)rx_alloc(sizeof *v); if (!v) return DDERR_OUTOFMEMORY;
    for (k = 0; k < 3; k++) { v->i[k].vt = vt(T_VP); v->i[k].o = v; v->i[k].ver = k + 1; }
    v->ref = 1; *o = &v->i[me->ver - 1]; return DD_OK;
}
static HRESULT v_set(IFC *me, const OVIEW *o, int kind)
{
    D7VP *v = VP(me); D7 *t = v->dev;
    if (!o || o->size != sizeof *o) return DDERR_INVALIDPARAMS;
    if (t && (o->x + o->w > (DWORD)t->rt->w || o->y + o->h > (DWORD)t->rt->h)) return DDERR_INVALIDPARAMS;
    in(); v->v = *o; v->set = kind; if (t && t->cur == v) vp_use(t);
    return out(DD_OK);
}
static HRESULT v_get(IFC *me, OVIEW *o, int kind)                    /* asked for in the other form: worked out */
{
    D7VP *v = VP(me); OVIEW q = v->v;
    if (!o || o->size != sizeof *o) return DDERR_INVALIDPARAMS;
    if (!v->set) return ERR_VPNOTSET;
    if (v->set == 1 && kind == 2) { if (q.a != 0 && q.b != 0) { float w = q.w / q.a, h = q.h / q.b; q.a = -w / 2; q.b = h / 2; q.c = w; q.d = h; } }
    else if (v->set == 2 && kind == 1) { float w = q.c, h = q.d; q.c = w / 2; q.d = h / 2; q.a = w != 0 ? q.w / w : 1; q.b = h != 0 ? q.h / h : 1; }
    q.size = sizeof q; *o = q; return DD_OK;
}
static HRESULT WINAPI v_GetViewport(IFC *me, OVIEW *o) { return v_get(me, o, 1); }
static HRESULT WINAPI v_SetViewport(IFC *me, OVIEW *o) { return v_set(me, o, 1); }
static HRESULT WINAPI v_GetViewport2(IFC *me, OVIEW *o) { return v_get(me, o, 2); }
static HRESULT WINAPI v_SetViewport2(IFC *me, OVIEW *o) { return v_set(me, o, 2); }
typedef struct { DWORD size; const BYTE *src; DWORD isz; BYTE *dst; DWORD osz; float *h; DWORD clip, all, any; RECT ext; } XDATA;      /* D3DTRANSFORMDATA */
static HRESULT WINAPI v_TransformVertices(IFC *me, DWORD n, XDATA *x, DWORD fl, DWORD *off)
{
    D7VP *v = VP(me), *cur; D7 *t = v->dev; D3DMATRIX a, m; DWORD i, all = 0x3F, any = 0; const float *q = (const float *)&m; const D3DVIEWPORT9 *p;
    if (!x || !x->src || !x->dst || x->isz < 12 || x->osz < 16 || x->size != sizeof *x) return DDERR_INVALIDPARAMS;
    if (!t) return ERR_VPNODEVICE;
    if (!v->set) return ERR_VPNOTSET;
    in(); cur = t->cur; t->cur = v; vp_use(t); p = &t->d->s.vp;
    rx_mmul(&a, &t->d->s.xf[RXXF_WORLD], &t->d->s.xf[RXXF_VIEW]); rx_mmul(&m, &a, &t->d->s.xf[RXXF_PROJ]);
    for (i = 0; i < n; i++) {
        const float *s = (const float *)(x->src + i * x->isz); float *o = (float *)(x->dst + i * x->osz), X, Y, Z, W, r; DWORD c = 0;
        X = s[0] * q[0] + s[1] * q[4] + s[2] * q[8] + q[12]; Y = s[0] * q[1] + s[1] * q[5] + s[2] * q[9] + q[13]; Z = s[0] * q[2] + s[1] * q[6] + s[2] * q[10] + q[14]; W = s[0] * q[3] + s[1] * q[7] + s[2] * q[11] + q[15];
        if (fl & 1) { if (X < -W) c |= 1; if (X > W) c |= 2; if (Y > W) c |= 4; if (Y < -W) c |= 8; if (Z < 0) c |= 16; if (Z > W) c |= 32; }      /* D3DTRANSFORM_CLIPPED */
        if (x->h) { x->h[i * 4] = X; x->h[i * 4 + 1] = Y; x->h[i * 4 + 2] = Z; *(DWORD *)&x->h[i * 4 + 3] = c; }
        all &= c; any |= c; r = W != 0 ? 1.0f / W : 1.0f;
        if (c) continue;                                             /* (left as it was, as on Windows) */
        o[0] = p->X + (1.0f + X * r) * p->Width * 0.5f; o[1] = p->Y + (1.0f - Y * r) * p->Height * 0.5f; o[2] = Z * r; o[3] = r;
    }
    x->all = n ? all : 0; x->any = any; if (off) *off = n && all ? 1 : 0;
    t->cur = cur; vp_use(t); return out(DD_OK);
}
static HRESULT WINAPI v_LightElements(IFC *me, DWORD n, void *l) { (void)me; (void)n; (void)l; rx_once("LightElements"); return DDERR_UNSUPPORTED; }
static HRESULT WINAPI v_SetBackground(IFC *me, DWORD h) { D7MT *m = h ? mat(h) : NULL; if (h && !m) return DDERR_INVALIDPARAMS; VP(me)->bg = m; return DD_OK; }
static HRESULT WINAPI v_GetBackground(IFC *me, DWORD *h, BOOL *b) { D7VP *v = VP(me); if (h) *h = (DWORD)v->bg; if (b) *b = v->bg != NULL; return DD_OK; }
static HRESULT v_clear(D7VP *v, DWORD n, D3DRECT *r, DWORD fl, DWORD c, float z, DWORD st)
{
    D7 *t = v->dev; D7VP *cur; HRESULT h;
    if (!t) return ERR_VPNODEVICE;
    if (!n || !r) return DD_OK;                                      /* (nothing is cleared then, other than in version 7) */
    in(); cur = t->cur; if (cur != v) { t->cur = v; vp_use(t); }
    h = clear(t, n, r, fl, c, z, st);
    if (cur != v) { t->cur = cur; vp_use(t); }
    return out(h);
}
static DWORD argb(const float *f) { int k; DWORD o = 0; static const BYTE at[4] = { 16, 8, 0, 24 }; for (k = 0; k < 4; k++) o |= (DWORD)rx_f2i((f[k] < 0 ? 0 : f[k] > 1 ? 1 : f[k]) * 255.0f) << at[k]; return o; }
static HRESULT WINAPI v_Clear(IFC *me, DWORD n, D3DRECT *r, DWORD fl) { D7VP *v = VP(me); if (fl & 4) return DDERR_INVALIDPARAMS; return v_clear(v, n, r, fl, v->bg ? argb((const float *)&v->bg->m.m.Diffuse) : 0, 1.0f, 0); }
static HRESULT WINAPI v_Clear2(IFC *me, DWORD n, D3DRECT *r, DWORD fl, DWORD c, float z, DWORD st) { return v_clear(VP(me), n, r, fl, c, z, st); }
static HRESULT WINAPI v_AddLight(IFC *me, IFC *i)
{
    D7VP *v = VP(me); D7LT *l = i ? (D7LT *)i->o : NULL, **pp;
    if (!l) return DDERR_INVALIDPARAMS;
    if (l->vp) return DDE(751);
    in(); for (pp = &v->lt; *pp; pp = &(*pp)->next) {}
    *pp = l; l->next = NULL; l->vp = v; l_AddRef(i); lights(v); return out(DD_OK);
}
static HRESULT WINAPI v_DeleteLight(IFC *me, IFC *i)
{
    D7VP *v = VP(me); D7LT *l = i ? (D7LT *)i->o : NULL, **pp;
    if (!l) return DDERR_INVALIDPARAMS;
    if (l->vp != v) return DDE(752);
    in(); for (pp = &v->lt; *pp; pp = &(*pp)->next) if (*pp == l) { *pp = l->next; break; }
    l->next = NULL; l->vp = NULL; lights(v); l_Release(i); return out(DD_OK);
}
static HRESULT WINAPI v_NextLight(IFC *me, IFC *i, IFC **o, DWORD fl)         /* 1 the next, 2 the first, 4 the last */
{
    D7LT *l = VP(me)->lt;
    if (!o) return DDERR_INVALIDPARAMS;
    if (fl == 1) l = i ? ((D7LT *)i->o)->next : NULL; else if (fl == 4) while (l && l->next) l = l->next;
    *o = l ? &l->i : NULL; if (l) l_AddRef(&l->i);
    return l ? DD_OK : DDERR_INVALIDPARAMS;
}
static HRESULT WINAPI d_AddViewport(IFC *me, IFC *i)
{
    D7 *t = DV(me); D7VP *v = i ? VP(i) : NULL;
    if (!v || v->dev) return DDERR_INVALIDPARAMS;
    in(); v->dev = t; v->next = t->vps; t->vps = v; v_AddRef(i); return out(DD_OK);
}
static HRESULT WINAPI d_DeleteViewport(IFC *me, IFC *i) { D7VP *v = i ? VP(i) : NULL; if (!v || v->dev != DV(me)) return DDERR_INVALIDPARAMS; in(); vp_off(v); return out(DD_OK); }
static HRESULT WINAPI d_NextViewport(IFC *me, IFC *i, IFC **o, DWORD fl)
{
    D7VP *v = DV(me)->vps;
    if (!o) return DDERR_INVALIDPARAMS;
    *o = NULL; if (!v) return ERR_NOVIEWPORTS;
    if (fl == 1) v = i ? VP(i)->next : NULL; else if (fl == 4) while (v->next) v = v->next;
    if (v) { *o = &v->i[me->ver - 1]; v_AddRef(*o); }
    return DD_OK;
}
static HRESULT WINAPI d_SetCurrentViewport(IFC *me, IFC *i) { D7 *t = DV(me); D7VP *v = i ? VP(i) : NULL; if (!v || v->dev != t) return DDERR_INVALIDPARAMS; in(); t->cur = v; vp_use(t); lights(v); return out(DD_OK); }
static HRESULT WINAPI d_GetCurrentViewport(IFC *me, IFC **o) { D7 *t = DV(me); if (!o) return DDERR_INVALIDPARAMS; *o = NULL; if (!t->cur) return ERR_NOCURVP; *o = &t->cur->i[me->ver - 1]; v_AddRef(*o); return DD_OK; }

/* ---- vertex buffers --------------------------------------------------------------------------------------- */
#define VB(f) ((D7VB *)(f)->o)
static HRESULT WINAPI b_QueryInterface(IFC *me, const GUID *g, void **o) { D7VB *b = VB(me); return ask(b->i, &b->ref, vb_id, 2, g, o); }
static ULONG WINAPI b_AddRef(IFC *me) { return (ULONG)rexl_add(&VB(me)->ref, 1); }
static ULONG WINAPI b_Release(IFC *me) { D7VB *b = VB(me); long n = rexl_add(&b->ref, -1); if (n > 0) return (ULONG)n; rx_free(b->p); rx_free(b); return 0; }
static HRESULT WINAPI b_Lock(IFC *me, DWORD fl, void **p, DWORD *n) { D7VB *b = VB(me); (void)fl; if (!p) return DDERR_INVALIDPARAMS; b->locks++; *p = b->p; if (n) *n = b->d.n * b->st; return DD_OK; }
static HRESULT WINAPI b_Unlock(IFC *me) { D7VB *b = VB(me); if (!b->locks) return DDE(2063); b->locks--; return DD_OK; }
static HRESULT WINAPI b_ProcessVertices(IFC *me, DWORD op, DWORD at, DWORD n, IFC *s, DWORD from, IFC *dev, DWORD fl) { (void)me; (void)op; (void)at; (void)n; (void)s; (void)from; (void)dev; (void)fl; rx_once("ProcessVertices"); return DDERR_UNSUPPORTED; }
static HRESULT WINAPI b_ProcessVerticesStrided(IFC *me, DWORD op, DWORD at, DWORD n, void *s, DWORD f, IFC *dev, DWORD fl) { (void)me; (void)op; (void)at; (void)n; (void)s; (void)f; (void)dev; (void)fl; rx_once("ProcessVerticesStrided"); return DDERR_UNSUPPORTED; }
static HRESULT WINAPI b_GetDesc(IFC *me, OVBD *d) { if (!d || d->size != sizeof *d) return DDERR_INVALIDPARAMS; *d = VB(me)->d; d->size = sizeof *d; return DD_OK; }
static HRESULT WINAPI b_Optimize(IFC *me, IFC *dev, DWORD fl) { (void)fl; if (!dev) return DDERR_INVALIDPARAMS; VB(me)->d.caps |= 0x80000000UL; return DD_OK; }
static HRESULT vbnew(int ver, const OVBD *d, IFC **o)
{
    D7VB *b; int k; UINT st;
    if (!d || !o) return DDERR_INVALIDPARAMS;
    *o = NULL; if (d->size != sizeof *d || !d->n || d->n > 65536UL * 4 || !V_POS(d->fvf) || (st = rx_fvf_size(d->fvf)) == 0) return DDERR_INVALIDPARAMS;
    b = (D7VB *)rx_alloc(sizeof *b); if (!b) return DDERR_OUTOFMEMORY;
    for (k = 0; k < 2; k++) { b->i[k].vt = vt(T_VB); b->i[k].o = b; b->i[k].ver = k ? 7 : 3; }
    b->ref = 1; b->d = *d; b->st = st; b->p = (BYTE *)rx_alloc(d->n * st + 16); if (!b->p) { rx_free(b); return DDERR_OUTOFMEMORY; }
    *o = &b->i[ver == 7]; return DD_OK;
}
static HRESULT WINAPI o_CreateVertexBuffer(IFC *me, OVBD *d, IFC **o, DWORD fl, void *u) { (void)me; (void)fl; return u ? CLASS_E_NOAGGREGATION : vbnew(3, d, o); }
static HRESULT WINAPI o_CreateVertexBuffer7(IFC *me, OVBD *d, IFC **o, DWORD fl) { (void)me; (void)fl; return vbnew(7, d, o); }

/* ---- the method tables --------------------------------------------------------------------------------------- */
#define V(f) ((const void *)(f))
#define O_HEAD V(rx_x_QueryInterface), V(rx_x_AddRef), V(rx_x_Release)
static const void *const o_vt1[] = { O_HEAD, V(o_Initialize), V(o_EnumDevices), V(o_CreateLight), V(o_CreateMaterial), V(o_CreateViewport), V(o_FindDevice) };
static const void *const o_vt2[] = { O_HEAD, V(o_EnumDevices), V(o_CreateLight), V(o_CreateMaterial), V(o_CreateViewport), V(o_FindDevice), V(o_CreateDevice2) };
static const void *const o_vt3[] = { O_HEAD, V(o_EnumDevices), V(o_CreateLight), V(o_CreateMaterial), V(o_CreateViewport), V(o_FindDevice), V(o_CreateDevice), V(o_CreateVertexBuffer), V(o_EnumZBufferFormats), V(o_Evict) };
static const void *const o_vt7[] = { O_HEAD, V(o_EnumDevices), V(o_CreateDevice2), V(o_CreateVertexBuffer7), V(o_EnumZBufferFormats), V(o_Evict) };
#define T_HEAD V(rx_s_QueryInterface), V(rx_s_AddRef), V(rx_s_Release)
static const void *const t_vt1[] = { T_HEAD, V(t_Initialize), V(t_GetHandle), V(t_PaletteChanged), V(t_Load), V(t_Unload) };
static const void *const t_vt2[] = { T_HEAD, V(t_GetHandle), V(t_PaletteChanged), V(t_Load) };
#define D_HEAD V(d_QueryInterface), V(d_AddRef), V(d_Release)
#define D_VP V(d_AddViewport), V(d_DeleteViewport), V(d_NextViewport), V(d_EnumTextureFormats), V(d_BeginScene), V(d_EndScene), V(d_GetDirect3D), V(d_SetCurrentViewport), V(d_GetCurrentViewport), V(d_SetRenderTarget), V(d_GetRenderTarget), \
    V(d_Begin), V(d_BeginIndexed), V(d_Vertex), V(d_Index), V(d_End), V(d_GetRenderState), V(d_SetRenderState), V(d_GetLightState), V(d_SetLightState), V(d_SetTransform), V(d_GetTransform), V(d_MultiplyTransform), \
    V(d_DrawPrimitive), V(d_DrawIndexedPrimitive), V(d_SetClipStatus), V(d_GetClipStatus)
#define D_TEX V(d_ComputeSphereVisibility), V(d_GetTexture), V(d_SetTexture), V(d_GetTextureStageState), V(d_SetTextureStageState), V(d_ValidateDevice)
static const void *const d_vt2[] = { D_HEAD, V(d_GetCaps), V(d_No2), V(d_No1), D_VP };
static const void *const d_vt3[] = { D_HEAD, V(d_GetCaps), V(d_No1), D_VP, V(d_DrawPrimitiveStrided), V(d_DrawIndexedPrimitiveStrided), V(d_DrawPrimitiveVB), V(d_DrawIndexedPrimitiveVB), D_TEX };
static const void *const d_vt7[] = { D_HEAD, V(d_GetCaps7), V(d_EnumTextureFormats), V(d_BeginScene), V(d_EndScene), V(d_GetDirect3D), V(d_SetRenderTarget), V(d_GetRenderTarget), V(d_Clear), V(d_SetTransform), V(d_GetTransform), V(d_SetViewport), V(d_MultiplyTransform), V(d_GetViewport),
    V(d_SetMaterial), V(d_GetMaterial), V(d_SetLight), V(d_GetLight), V(d_SetRenderState), V(d_GetRenderState), V(d_BeginStateBlock), V(d_EndStateBlock), V(d_PreLoad), V(d_DrawPrimitive), V(d_DrawIndexedPrimitive), V(d_SetClipStatus), V(d_GetClipStatus),
    V(d_DrawPrimitiveStrided), V(d_DrawIndexedPrimitiveStrided), V(d_DrawPrimitiveVB), V(d_DrawIndexedPrimitiveVB7), D_TEX, V(d_ApplyStateBlock), V(d_CaptureStateBlock), V(d_DeleteStateBlock), V(d_CreateStateBlock), V(d_Load), V(d_LightEnable), V(d_GetLightEnable),
    V(d_SetClipPlane), V(d_GetClipPlane), V(d_GetInfo) };
static const void *const v_vt[] = { V(v_QueryInterface), V(v_AddRef), V(v_Release), V(z_Initialize), V(v_GetViewport), V(v_SetViewport), V(v_TransformVertices), V(v_LightElements), V(v_SetBackground), V(v_GetBackground), V(d_No1), V(d_No2), V(v_Clear), V(v_AddLight), V(v_DeleteLight), V(v_NextLight),
    V(v_GetViewport2), V(v_SetViewport2), V(d_No1), V(d_No2), V(v_Clear2) };
static const void *const l_vt[] = { V(l_QueryInterface), V(l_AddRef), V(l_Release), V(z_Initialize), V(l_SetLight), V(l_GetLight) };
static const void *const m_vt1[] = { V(m_QueryInterface), V(m_AddRef), V(m_Release), V(z_Initialize), V(m_SetMaterial), V(m_GetMaterial), V(m_GetHandle), V(m_Reserve), V(m_Reserve) };
static const void *const m_vt[] = { V(m_QueryInterface), V(m_AddRef), V(m_Release), V(m_SetMaterial), V(m_GetMaterial), V(m_GetHandle) };
static const void *const b_vt[] = { V(b_QueryInterface), V(b_AddRef), V(b_Release), V(b_Lock), V(b_Unlock), V(b_ProcessVertices), V(b_GetDesc), V(b_Optimize), V(b_ProcessVerticesStrided) };
const RXTAB rx_tabs_d3[] = { RXTAB_OF(o_vt1, "IDirect3D"), RXTAB_OF(o_vt2, "IDirect3D2"), RXTAB_OF(o_vt3, "IDirect3D3"), RXTAB_OF(o_vt7, "IDirect3D7"), RXTAB_OF(t_vt1, "IDirect3DTexture"), RXTAB_OF(t_vt2, "IDirect3DTexture2"), RXTAB_OF(d_vt2, "IDirect3DDevice2"), RXTAB_OF(d_vt3, "IDirect3DDevice3"), RXTAB_OF(d_vt7, "IDirect3DDevice7"),
    RXTAB_OF(v_vt, "IDirect3DViewport3"), RXTAB_OF(l_vt, "IDirect3DLight"), RXTAB_OF(m_vt1, "IDirect3DMaterial"), RXTAB_OF(m_vt, "IDirect3DMaterial3"), RXTAB_OF(b_vt, "IDirect3DVertexBuffer7"), { NULL, 0, NULL } };
static const void *vt(int w) { return w == T_DEV2 ? d_vt2 : w == T_DEV3 ? d_vt3 : w == T_DEV7 ? d_vt7 : w == T_VP ? v_vt : w == T_LT ? l_vt : w == T_MT1 ? m_vt1 : w == T_MT ? m_vt : b_vt; }
const void *rx_d3d_vt(int w) { return w == 0 ? o_vt1 : w == 1 ? o_vt2 : w == 2 ? o_vt3 : w == 3 ? o_vt7 : w == 4 ? t_vt1 : t_vt2; }
