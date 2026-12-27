/*
 * rextri.c - RetroExtender OpenGL (OPENGL32.DLL): triangles through the
 *            rasteriser of REXDX (src/dx/dxras.c)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Mesa's software rasteriser works on every pixel in floating point as soon
 * as a triangle has two textures, or a texture and fog.  dxras.c does the same
 * work with integers, whole runs of pixels at a time.  Here Mesa's state is
 * told to it: whenever Mesa chooses its triangle function anew (a state has
 * changed), this file looks at the state, and when dxras.c can draw all of it,
 * triangles go there.  Everything else stays with Mesa:
 *
 *   fragment programs and shaders, stippled and smooth polygons, logic
 *   operations, occlusion queries, more than one colour buffer, textures that
 *   are not two-dimensional, projected or compared (shadow) textures, the
 *   rarer texture combinations, selection and feedback; points and lines
 *
 * Both draw into the same memory: colours as A8R8G8B8, depth in the upper 24
 * bits and stencil in the lower 8 of a DWORD (Z24_S8).  Textures are kept as
 * A8R8G8B8, too, whatever the program asked for (rxt_texformat).
 *
 * Differences from the letter of OpenGL: fog is computed for the vertices (as
 * GL_FASTEST and the default allow), GL_CLAMP takes the edge texel instead of
 * half the border colour (as the display drivers of its time did).
 *
 * REX_GL_MESA=1 in the environment leaves all triangles to Mesa (for tests).
 */
#include <windows.h>
#include "main/glheader.h"
#include "main/imports.h"
#include "main/context.h"
#include "main/formats.h"
#include "main/macros.h"
#include "main/mtypes.h"
#include "main/texformat.h"
#include "main/state.h"
#include "drivers/common/meta.h"
#include "program/prog_instruction.h"
#include "swrast/swrast.h"
#include "swrast/s_context.h"
#include "swrast/s_renderbuffer.h"
#include "swrast/s_triangle.h"
#include "dxd3d.h"

typedef struct RXTRI {
    RXRS r; RXTEX tex[8]; RXLEV rt, zb; BYTE rows[8][4096];
    swrast_tri_func slow; const struct swrast_renderbuffer *crb, *drb; int fresh;
    RXV v[4]; const SWvertex *held[3]; int nheld;        /* a triangle that may be half of an upright rectangle */
    float zs; int spec, fog, flat, join, ntc, tc[8];
} RXTRI;
void **rxgl_slot(struct gl_context *g);                  /* rexwgl.c: where the context keeps it */
#define T(ctx) ((RXTRI *)*rxgl_slot(ctx))

/* The rasteriser is in this DLL twice (tools/mkgl.sh): as every processor
 * understands it, and with its floating point in SSE2.  Both give the same
 * pictures.  On a real processor they are about as fast; in an emulator, which
 * does the 80-bit numbers of the x87 in software, a run of 16 pixels in
 * perspective takes a fraction of the time (REX_GL_SSE=0: do without). */
/* (Direct3D's pixel shaders: a triangle of OpenGL's has none, RXRS.ps is NULL) */
const DWORD *rx_ps_run(RXRS *r, const void *p, const DWORD *dif, const DWORD *spc, int n, BYTE *kill, int *killed) { *killed = 0; return dif; }
int rx_ps_needs(const void *p, const BYTE **look, const BYTE **set, const BYTE **proj, const BYTE **raw) { return 0; }
void rx_ras_begin_s(RXRS *r); void rx_tri_s(RXRS *r, const RXV *a, const RXV *b, const RXV *c); int rx_rect_s(RXRS *r, const RXV *a, const RXV *b, const RXV *c, const RXV *d);
static void (*p_begin)(RXRS *) = rx_ras_begin; static void (*p_tri)(RXRS *, const RXV *, const RXV *, const RXV *) = rx_tri;
void rx_fix_xy_s(RXV *v); void rx_fix_attr_s(const RXRS *r, RXV *v);
static void (*p_xy)(RXV *) = rx_fix_xy; static void (*p_attr)(const RXRS *, RXV *) = rx_fix_attr;
static int (*p_rect)(RXRS *, const RXV *, const RXV *, const RXV *, const RXV *) = rx_rect;
static void pick(void)
{
    typedef BOOL (WINAPI *P)(DWORD); static const char *const m[2] = { "KERNEL32.DLL", "REXSHIM.DLL" }; static int done; P f = NULL; char b[8]; int i;
    if (done) return;
    done = 1;
    if (GetEnvironmentVariableA("REX_GL_SSE", b, sizeof b) && b[0] == '0') return;
    for (i = 0; i < 2 && !f; i++) { HMODULE h = GetModuleHandleA(m[i]); if (h) f = (P)GetProcAddress(h, "IsProcessorFeaturePresent"); }
    if (!f || !f(10)) return;                            /* PF_XMMI64_INSTRUCTIONS_AVAILABLE: the processor has it and the system keeps its registers */
    p_begin = rx_ras_begin_s; p_tri = rx_tri_s; p_rect = rx_rect_s; p_xy = rx_fix_xy_s; p_attr = rx_fix_attr_s;
}

/* ---- the state ---- */
static int factor(GLenum f, int *o, int *ca)
{
    static const GLenum g[] = { 0, GL_ZERO, GL_ONE, GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_DST_ALPHA, GL_ONE_MINUS_DST_ALPHA,
                                GL_DST_COLOR, GL_ONE_MINUS_DST_COLOR, GL_SRC_ALPHA_SATURATE, 0xFFFFFFFF, 0xFFFFFFFF, GL_CONSTANT_COLOR, GL_ONE_MINUS_CONSTANT_COLOR };
    int i;
    if (f == GL_CONSTANT_ALPHA) { *o = 14; *ca |= 2; return 1; }
    if (f == GL_ONE_MINUS_CONSTANT_ALPHA) { *o = 15; *ca |= 2; return 1; }
    for (i = 1; i < 16; i++) if (g[i] == f) { *o = i; if (i > 13) *ca |= 1; return 1; }
    return 0;
}
static int equation(GLenum e)
{
    switch (e) { case GL_FUNC_ADD: return 1; case GL_FUNC_SUBTRACT: return 2; case GL_FUNC_REVERSE_SUBTRACT: return 3; case GL_MIN: return 4; case GL_MAX: return 5; default: return 0; }
}
static int stencilop(GLenum o)
{
    switch (o) { case GL_KEEP: return 1; case GL_ZERO: return 2; case GL_REPLACE: return 3; case GL_INCR: return 4; case GL_DECR: return 5; case GL_INVERT: return 6; case GL_INCR_WRAP: return 7; case GL_DECR_WRAP: return 8; default: return 1; }
}
static int source(GLenum s, GLenum op, int unit, int alpha, DWORD *o)
{
    DWORD a;
    if (s == GL_TEXTURE || s == (GLenum)(GL_TEXTURE0 + unit)) a = 2;
    else if (s == GL_CONSTANT) a = 6; else if (s == GL_PRIMARY_COLOR) a = 0; else if (s == GL_PREVIOUS) a = 1; else return 0;
    switch (op) {
    case GL_SRC_COLOR: if (alpha) return 0; break;
    case GL_ONE_MINUS_SRC_COLOR: if (alpha) return 0; a |= 0x10; break;
    case GL_SRC_ALPHA: if (!alpha) a |= 0x20; break;
    case GL_ONE_MINUS_SRC_ALPHA: a |= alpha ? 0x10 : 0x30; break;
    default: return 0;
    }
    *o = a; return 1;
}
/* one side (colour or alpha) of a texture combination: the operation and its arguments */
static int combine(GLenum mode, const GLenum *src, const GLenum *opd, int shift, int unit, int alpha, int *op, DWORD *a)
{
    DWORD x = 1, y = 1, z = 1; int n = mode == GL_REPLACE ? 1 : mode == GL_INTERPOLATE ? 3 : 2;
    if (!source(src[0], opd[0], unit, alpha, &x) || (n > 1 && !source(src[1], opd[1], unit, alpha, &y)) || (n > 2 && !source(src[2], opd[2], unit, alpha, &z))) return 0;
    switch (mode) {
    case GL_REPLACE: if (shift) return 0; *op = 2; y = x; break;
    case GL_MODULATE: *op = 4 + shift; break;
    case GL_ADD: if (shift) return 0; *op = 7; break;
    case GL_ADD_SIGNED: if (shift > 1) return 0; *op = 8 + shift; break;
    case GL_SUBTRACT: if (shift) return 0; *op = 10; break;
    case GL_INTERPOLATE:                                 /* 0 by 2, 1 by the rest */
        if (shift) return 0;
        *op = (z & 0x10) || !(alpha || (z & 0x20)) ? 26 : (z & 15) == 2 ? 13 : (z & 15) == 1 ? 16 : (z & 15) == 0 ? 12 : 26;
        break;
    default: return 0;
    }
    a[0] = z; a[1] = x; a[2] = y;
    return 1;
}
static DWORD argb(const GLfloat *c)
{
    DWORD o = 0; int i; static const int sh[4] = { 16, 8, 0, 24 };
    for (i = 0; i < 4; i++) { float f = c[i]; o |= (DWORD)rx_f2i((f < 0 ? 0 : f > 1 ? 1 : f) * 255.0f) << sh[i]; }
    return o;
}
static int wrapmode(GLenum w)
{
    switch (w) { case GL_REPEAT: return 1; case GL_MIRRORED_REPEAT: return 2; case GL_CLAMP: case GL_CLAMP_TO_EDGE: return 3; case GL_CLAMP_TO_BORDER: return 4; default: return 0; }
}
static int texture(struct gl_context *ctx, RXTRI *t, int u, RXSTG *s)
{
    const struct gl_texture_unit *g = &ctx->Texture.Unit[u]; const struct gl_texture_object *o = g->_Current;
    const struct gl_sampler_object *m; RXTEX *x = &t->tex[u]; int i, n; float bias;
    if (g->_ReallyEnabled != TEXTURE_2D_BIT || !o || o->_Swizzle != SWIZZLE_NOOP) return 0;
    m = g->Sampler ? g->Sampler : &o->Sampler;
    s->mag = m->MagFilter == GL_LINEAR ? 2 : 1;
    s->min = m->MinFilter == GL_LINEAR || m->MinFilter == GL_LINEAR_MIPMAP_NEAREST || m->MinFilter == GL_LINEAR_MIPMAP_LINEAR ? 2 : 1;
    s->mip = m->MinFilter == GL_NEAREST || m->MinFilter == GL_LINEAR ? 0 : m->MinFilter == GL_NEAREST_MIPMAP_LINEAR || m->MinFilter == GL_LINEAR_MIPMAP_LINEAR ? 2 : 1;
    s->au = wrapmode(m->WrapS); s->av = wrapmode(m->WrapT); if (!s->au || !s->av) return 0;
    bias = g->LodBias + m->LodBias; bias = bias < -16 ? -16 : bias > 16 ? 16 : bias;
    s->bias16 = rx_f2i(bias * 16.0f);
    n = s->mip ? o->_MaxLevel - o->BaseLevel + 1 : 1;
    if (s->mip && m->MaxLod < n - 1) n = m->MaxLod < 0 ? 1 : (int)(m->MaxLod + 0.5f) + 1;
    if (n > RX_LEVELS) n = RX_LEVELS;
    s->top = s->mip && m->MinLod > 0 ? RX_MIN((int)(m->MinLod + 0.5f), n - 1) : 0;
    for (i = 0; i < n; i++) {
        struct gl_texture_image *im = o->Image[0][o->BaseLevel + i]; struct swrast_texture_image *sw = swrast_texture_image(im); RXLEV *l = &x->lev[0][i];
        if (!im) { n = i; break; }
        if ((im->TexFormat != MESA_FORMAT_ARGB8888 && im->TexFormat != MESA_FORMAT_XRGB8888) || im->Border || !sw->Buffer || im->Height > 4096) return 0;
        l->argb = (DWORD *)sw->Buffer; l->ap = sw->RowStride ? sw->RowStride : im->Width; l->w = im->Width; l->h = im->Height;
        l->fmt = im->TexFormat == MESA_FORMAT_ARGB8888 ? RXF_A8R8G8B8 : RXF_X8R8G8B8; l->noa = (BYTE)(im->TexFormat != MESA_FORMAT_ARGB8888); l->dirty = 0; l->rows = NULL;
    }
    if (!n) return 0;
    {   /* the border colour has the channels of the texture's format */
        GLfloat c[4]; const GLfloat *b = m->BorderColor.f; GLenum f = o->Image[0][o->BaseLevel]->_BaseFormat; int one = f == GL_LUMINANCE || f == GL_LUMINANCE_ALPHA || f == GL_INTENSITY;
        for (i = 0; i < 3; i++) c[i] = f == GL_ALPHA ? 0 : one ? b[0] : f == GL_RED && i ? 0 : f == GL_RG && i > 1 ? 0 : b[i];
        c[3] = f == GL_RGB || f == GL_LUMINANCE || f == GL_RED || f == GL_RG ? 1 : f == GL_INTENSITY ? b[0] : b[3];
        s->border = argb(c);
    }
    x->nlev = n; x->nface = 1; x->fmt = x->lev[0][0].fmt; x->pal = NULL;
    s->tex = x; s->set = u;
    return 1;
}
/* 1: dxras.c draws all of this */
static int compile(struct gl_context *ctx, RXTRI *t)
{
    static const GLbitfield no = LOGIC_OP_BIT | OCCLUSION_BIT | FRAGPROG_BIT | ATIFRAGSHADER_BIT;
    SWcontext *sw = SWRAST_CONTEXT(ctx); struct gl_framebuffer *fb = ctx->DrawBuffer; RXRS *r = &t->r; struct gl_renderbuffer *c = NULL, *d; int i, u, ca = 0;
    if (ctx->RenderMode != GL_RENDER || (sw->_RasterMask & no) || ctx->Polygon.SmoothFlag || ctx->Polygon.StippleFlag || fb->_NumColorDrawBuffers > 1) return 0;
    if (ctx->Polygon.CullFlag && ctx->Polygon.CullFaceMode == GL_FRONT_AND_BACK) return 0;
    /* where to */
    if (fb->_NumColorDrawBuffers) c = fb->_ColorDrawBuffers[0];
    if (c && c->Format != MESA_FORMAT_ARGB8888 && c->Format != MESA_FORMAT_XRGB8888) return 0;
    d = fb->Attachment[BUFFER_DEPTH].Renderbuffer;
    if (ctx->Stencil._Enabled && fb->Attachment[BUFFER_STENCIL].Renderbuffer != d) return 0;
    if (d && d->Format != MESA_FORMAT_Z24_S8 && d->Format != MESA_FORMAT_Z24_X8) { if (ctx->Depth.Test || ctx->Stencil._Enabled) return 0; d = NULL; }
    t->crb = c ? swrast_renderbuffer(c) : NULL; t->drb = d && (ctx->Depth.Test || ctx->Stencil._Enabled) ? swrast_renderbuffer(d) : NULL;
    r->rt = r->zb = NULL;
    if (t->crb) { t->rt.fmt = c->Format == MESA_FORMAT_ARGB8888 ? RXF_A8R8G8B8 : RXF_X8R8G8B8; t->rt.noa = (BYTE)(c->Format != MESA_FORMAT_ARGB8888); t->rt.w = c->Width; t->rt.h = c->Height; r->rt = &t->rt; }
    if (t->drb) { t->zb.fmt = RXF_D24S8; t->zb.w = d->Width; t->zb.h = d->Height; r->zb = &t->zb; }
    t->fresh = 1;
    r->clip.left = fb->_Xmin; r->clip.right = fb->_Xmax; r->clip.top = fb->_Ymin; r->clip.bottom = fb->_Ymax;
    /* depth and stencil */
    r->ztest = t->drb && ctx->Depth.Test; r->zwrite = r->ztest && ctx->Depth.Mask; r->zfunc = r->ztest ? (int)(ctx->Depth.Func - GL_NEVER) + 1 : 8; r->zbias = r->zslope = 0;
    t->zs = fb->_DepthMaxF > 0 ? 1.0f / fb->_DepthMaxF : 0;
    r->stencil = t->drb && ctx->Stencil._Enabled;
    if (r->stencil) {
        r->twoside = ctx->Stencil._TestTwoSide;
        for (i = 0; i < 2; i++) {                        /* dxras.c calls clockwise (seen with y downwards) the back */
            int f = i == (ctx->Polygon.FrontFace == GL_CW) ? 0 : ctx->Stencil._BackFace; RXSTC *s = &r->st[i];
            if (!r->twoside) f = 0;
            s->func = (int)(ctx->Stencil.Function[f] - GL_NEVER) + 1; s->mask = (int)(ctx->Stencil.ValueMask[f] & 255); s->wmask = (int)(ctx->Stencil.WriteMask[f] & 255); s->ref = CLAMP(ctx->Stencil.Ref[f], 0, 255);
            s->fail = stencilop(ctx->Stencil.FailFunc[f]); s->zfail = stencilop(ctx->Stencil.ZFailFunc[f]); s->pass = stencilop(ctx->Stencil.ZPassFunc[f]);
        }
    }
    r->atest = ctx->Color.AlphaEnabled ? (int)(ctx->Color.AlphaFunc - GL_NEVER) + 1 : 0; r->aref = rx_f2i(CLAMP(ctx->Color.AlphaRef, 0, 1) * 255.0f);
    /* blending */
    r->cwm = (ctx->Color.ColorMask[0][0] ? 0xFF0000UL : 0) | (ctx->Color.ColorMask[0][1] ? 0xFF00UL : 0) | (ctx->Color.ColorMask[0][2] ? 0xFFUL : 0) | (ctx->Color.ColorMask[0][3] ? 0xFF000000UL : 0);
    r->blend = c && (ctx->Color.BlendEnabled & 1) != 0; r->bopa = 0;
    if (r->blend) {
        if (!factor(ctx->Color.Blend[0].SrcRGB, &r->sb, &ca) || !factor(ctx->Color.Blend[0].DstRGB, &r->db, &ca) || (r->bop = equation(ctx->Color.Blend[0].EquationRGB)) == 0) return 0;
        if (c->Format == MESA_FORMAT_ARGB8888 && (ctx->Color.Blend[0].SrcA != ctx->Color.Blend[0].SrcRGB || ctx->Color.Blend[0].DstA != ctx->Color.Blend[0].DstRGB || ctx->Color.Blend[0].EquationA != ctx->Color.Blend[0].EquationRGB)) {
            int ig = 0;
            if (!factor(ctx->Color.Blend[0].SrcA, &r->sba, &ig) || !factor(ctx->Color.Blend[0].DstA, &r->dba, &ig) || (r->bopa = equation(ctx->Color.Blend[0].EquationA)) == 0) return 0;
        }
        if (ca == 3) return 0;                           /* constant colour and constant alpha at once: there is one register */
        r->bfac = argb(ctx->Color.BlendColor); if (ca == 2) r->bfac = (r->bfac >> 24) * 0x01010101UL;
    }
    /* textures */
    r->nst = 0; r->tf = 0xFFFFFFFFUL; t->ntc = 0;
    memset(r->proj, 0, sizeof r->proj);
    for (u = 0; u < MAX_TEXTURE_COORD_UNITS; u++) if (ctx->Texture._EnabledUnits & (1u << u)) {
        const struct gl_tex_env_combine_state *e = ctx->Texture.Unit[u]._CurrentCombine; RXSTG *s = &r->s[r->nst]; int k, n;
        if (!ctx->Texture.Unit[u]._ReallyEnabled) continue;
        memset(s, 0, sizeof *s); s->k = argb(ctx->Texture.Unit[u].EnvColor);
        if (!texture(ctx, t, u, s) || !combine(e->ModeRGB, e->SourceRGB, e->OperandRGB, (int)e->ScaleShiftRGB, u, 0, &s->cop, s->ca) ||
            !combine(e->ModeA, e->SourceA, e->OperandA, (int)e->ScaleShiftA, u, 1, &s->aop, s->aa)) return 0;
        /* texture x colour, the texture without alpha: its alpha counts as 1, so both sides do the same */
        if (s->tex->lev[0][0].noa && s->cop == 4 && s->aop == 2 && s->aa[1] == 1 && ((s->ca[1] == 2 && s->ca[2] == 1) || (s->ca[1] == 1 && s->ca[2] == 2))) { s->aop = 4; memcpy(s->aa, s->ca, sizeof s->aa); }
        n = s->cop == 2 ? 1 : 2;
        s->same = s->cop == s->aop;
        for (k = s->cop >= 12 ? 0 : 1; k <= n; k++) if ((s->ca[k] ^ s->aa[k]) & 0x1F) s->same = 0;
        t->tc[t->ntc++] = u;
        if (++r->nst == 8) break;
    }
    /* the rest */
    r->fog = t->fog = sw->_FogEnabled; r->fogm = 0; r->fogc = argb(ctx->Fog.Color);
    if (t->fog && sw->_PreferPixelFog) return 0;
    r->spec = t->spec = _mesa_need_secondary_color(ctx) && !sw->SpecularVertexAdd;
    t->flat = ctx->Light.ShadeModel == GL_FLAT; r->flat = 0;
    r->fill = 3; r->ptsprite = 0; r->cull = 1;
    if (sw->_BackfaceCullSign != 0) r->cull = (sw->_BackfaceCullSign < 0) == (sw->_BackfaceSign > 0) ? 3 : 2;
    /* (outlines are drawn in between; an offset and the colour of the back are found for each half by itself) */
    t->join = ctx->Polygon.FrontMode == GL_FILL && ctx->Polygon.BackMode == GL_FILL && !ctx->Polygon.OffsetFill && !(ctx->Light.Enabled && ctx->Light.Model.TwoSide);
    p_begin(r);
    if (r->fast > 1) { RXLEV *l = &r->s[0].tex->lev[0][0]; int k = r->s[0].set; memset(t->rows[k], 0, l->h); l->rows = t->rows[k]; }
    return 1;
}

/* ---- triangles ---- */
static void flush(RXTRI *t) { if (t->nheld) { t->nheld = 0; p_tri(&t->r, &t->v[0], &t->v[1], &t->v[2]); } }
static int put(const RXTRI *t, const SWvertex *s, RXV *v)        /* 0: a projected texture */
{
    const GLfloat *p = s->attrib[FRAG_ATTRIB_WPOS]; int i;
    v->x = p[0] - 0.5f; v->y = p[1] - 0.5f; v->z = p[2] * t->zs; v->q = p[3];
    v->d[0] = s->color[2]; v->d[1] = s->color[1]; v->d[2] = s->color[0]; v->d[3] = s->color[3];
    v->dc = ((DWORD)s->color[3] << 24) | ((DWORD)s->color[0] << 16) | ((DWORD)s->color[1] << 8) | s->color[2];
    v->sc = 0;
    if (t->fog) { float f = s->attrib[FRAG_ATTRIB_FOGC][0]; v->s[3] = (f < 0 ? 0 : f > 1 ? 1 : f) * 255.0f; }
    if (t->spec) {
        const GLfloat *c = s->attrib[FRAG_ATTRIB_COL1];
        for (i = 0; i < 3; i++) { float f = c[2 - i]; v->s[i] = (f < 0 ? 0 : f > 1 ? 1 : f) * 255.0f; v->sc |= (DWORD)rx_f2i(v->s[i]) << (i * 8); }
    }
    for (i = 0; i < t->ntc; i++) {
        int u = t->tc[i]; const GLfloat *q = s->attrib[FRAG_ATTRIB_TEX0 + u];
        v->t[u][0] = q[0]; v->t[u][1] = q[1];
        if (q[3] != 1.0f) return 0;
    }
    v->clip = 0; p_xy(v); if (v->clip) return 0;                         /* the whole numbers of a corner (dxfix.c); too far away */
    if (t->r.solid) p_attr(&t->r, v);
    return 1;
}
static void one(RXV *v, const RXV *from) { memcpy(v->d, from->d, sizeof v->d); memcpy(v->s, from->s, 3 * sizeof(float)); v->dc = from->dc; v->sc = from->sc; }
static int fresh(RXTRI *t)                               /* the memory of the buffers, as mapped for this drawing */
{
    t->fresh = 0;
    if (t->crb) { t->rt.bits = t->crb->Map; t->rt.pitch = t->crb->RowStride; if (!t->rt.bits) return 0; }
    if (t->drb) { t->zb.bits = t->drb->Map; t->zb.pitch = t->drb->RowStride; if (!t->zb.bits) return 0; }
    return 1;
}
static void triangle(struct gl_context *ctx, const SWvertex *a, const SWvertex *b, const SWvertex *c)
{
    RXTRI *t = T(ctx);
    if (t->fresh && !fresh(t)) { t->slow(ctx, a, b, c); return; }
    if (t->nheld) {
        if (a == t->held[1] && c == t->held[2]) {        /* a b d, b c d: Mesa's way to draw a quad */
            if (!put(t, b, &t->v[3])) { flush(t); t->slow(ctx, a, b, c); return; }
            if (t->flat) one(&t->v[3], &t->v[2]);        /* (both halves end with the vertex that gives the colour) */
            t->nheld = 0;
            if (!p_rect(&t->r, &t->v[0], &t->v[1], &t->v[2], &t->v[3])) { p_tri(&t->r, &t->v[0], &t->v[1], &t->v[2]); p_tri(&t->r, &t->v[1], &t->v[3], &t->v[2]); }
            return;
        }
        flush(t);
    }
    if (!put(t, a, &t->v[0]) || !put(t, b, &t->v[1]) || !put(t, c, &t->v[2])) { t->slow(ctx, a, b, c); return; }
    if (t->flat) { one(&t->v[0], &t->v[2]); one(&t->v[1], &t->v[2]); }
    t->held[0] = a; t->held[1] = b; t->held[2] = c; t->nheld = 1;
    if (!t->join) flush(t);
}
static void choose(struct gl_context *ctx)
{
    SWcontext *sw = SWRAST_CONTEXT(ctx); RXTRI *t = T(ctx);
    if (t) flush(t);
    _swrast_choose_triangle(ctx);
    if (t && compile(ctx, t)) { t->slow = sw->Triangle; sw->Triangle = triangle; }
}
static void start(struct gl_context *ctx) { RXTRI *t = T(ctx); _swrast_span_render_start(ctx); t->fresh = 1; t->nheld = 0; }
static void finish(struct gl_context *ctx) { flush(T(ctx)); _swrast_span_render_finish(ctx); }
/* before points and lines, or triangles of another primitive (tnl's PrimitiveNotify) */
void rxt_prim(struct gl_context *ctx) { RXTRI *t = T(ctx); if (t) flush(t); }

/* after _swrast_CreateContext */
void rxt_init(struct gl_context *ctx)
{
    SWcontext *sw = SWRAST_CONTEXT(ctx); RXTRI *t; char b[8];
    if (GetEnvironmentVariableA("REX_GL_MESA", b, sizeof b) && b[0] == '1') return;
    pick();
    t = (RXTRI *)rx_alloc(sizeof *t);
    if (!t) return;                                      /* Mesa draws them */
    *rxgl_slot(ctx) = t;
    sw->choose_triangle = choose; sw->Driver.SpanRenderStart = start; sw->Driver.SpanRenderFinish = finish;
}
void rxt_free(struct gl_context *ctx) { rx_free(T(ctx)); *rxgl_slot(ctx) = NULL; }

/* ---- a part of the picture into a texture (glCopyTexSubImage2D, glCopyTexImage2D) ----
 * Mesa reads it as floating point numbers and turns them back.  Both are kept
 * the same way here, so the rows are copied.  (Minecraft blurs its title
 * screen this way, seven times 256 x 256 pixels for a frame.) */
void rxt_copytex(struct gl_context *ctx, struct gl_texture_image *im, GLint tx, GLint ty, struct gl_renderbuffer *rb, GLint x, GLint y, GLsizei w, GLsizei h)
{
    int alpha = im->TexFormat == MESA_FORMAT_ARGB8888; GLubyte *s = NULL, *d = NULL; GLint ss, ds; int i, k;
    if (rb && w > 0 && h > 0 && !ctx->_ImageTransferState && im->TexObject->Target == GL_TEXTURE_2D && ((alpha && im->_BaseFormat == GL_RGBA) || (im->TexFormat == MESA_FORMAT_XRGB8888 && im->_BaseFormat == GL_RGB)) &&
        (rb->Format == MESA_FORMAT_ARGB8888 || rb->Format == MESA_FORMAT_XRGB8888)) {
        ctx->Driver.MapRenderbuffer(ctx, rb, x, y, w, h, GL_MAP_READ_BIT, &s, &ss);
        if (s) {
            ctx->Driver.MapTextureImage(ctx, im, 0, tx, ty, w, h, GL_MAP_WRITE_BIT, &d, &ds);
            if (d) {
                for (i = 0; i < h; i++, s += ss, d += ds) {
                    if (alpha && rb->Format == MESA_FORMAT_XRGB8888) for (k = 0; k < w; k++) ((DWORD *)d)[k] = ((const DWORD *)s)[k] | 0xFF000000UL;
                    else memmove(d, s, w * 4);           /* (a texture may be copied onto itself) */
                }
                ctx->Driver.UnmapTextureImage(ctx, im, 0);
            }
            ctx->Driver.UnmapRenderbuffer(ctx, rb);
            if (d) return;
        }
    }
    _mesa_meta_CopyTexSubImage2D(ctx, im, tx, ty, rb, x, y, w, h);
}

/* ---- where textures and buffers are kept ---- */
gl_format rxt_texformat(struct gl_context *ctx, GLint internal, GLenum format, GLenum type)
{
    gl_format f = _mesa_choose_tex_format(ctx, internal, format, type);
    switch (f) {
    case MESA_FORMAT_RGBA8888: case MESA_FORMAT_RGBA8888_REV: case MESA_FORMAT_ARGB8888: case MESA_FORMAT_ARGB8888_REV: case MESA_FORMAT_ARGB4444: case MESA_FORMAT_ARGB4444_REV:
    case MESA_FORMAT_RGBA5551: case MESA_FORMAT_ARGB1555: case MESA_FORMAT_ARGB1555_REV: case MESA_FORMAT_AL44: case MESA_FORMAT_AL88: case MESA_FORMAT_AL88_REV: case MESA_FORMAT_A8:
    case MESA_FORMAT_L8: case MESA_FORMAT_I8:
        return MESA_FORMAT_ARGB8888;
    case MESA_FORMAT_XRGB8888: case MESA_FORMAT_XRGB8888_REV: case MESA_FORMAT_RGBX8888: case MESA_FORMAT_RGBX8888_REV: case MESA_FORMAT_RGB888: case MESA_FORMAT_BGR888: case MESA_FORMAT_RGB565:
    case MESA_FORMAT_RGB565_REV: case MESA_FORMAT_RGB332:
        return MESA_FORMAT_XRGB8888;
    default:                                             /* compressed, sRGB, integer, floating point, depth: Mesa samples them */
        return f;
    }
}
static GLboolean (*g_soft)(struct gl_context *, struct gl_renderbuffer *, GLenum, GLuint, GLuint);
static GLboolean storage(struct gl_context *ctx, struct gl_renderbuffer *rb, GLenum ifmt, GLuint w, GLuint h)
{
    struct swrast_renderbuffer *s = swrast_renderbuffer(rb); gl_format f; GLenum base;            /* (ctx is NULL for a window's buffers) */
    switch (ifmt) {
    case GL_RGB: case GL_R3_G3_B2: case GL_RGB4: case GL_RGB5: case GL_RGB8: case GL_RGB10: case GL_RGB12: case GL_RGB16: f = MESA_FORMAT_XRGB8888; base = GL_RGB; break;
    case GL_RGBA: case GL_RGBA2: case GL_RGBA4: case GL_RGB5_A1: case GL_RGBA8: case GL_RGB10_A2: case GL_RGBA12: f = MESA_FORMAT_ARGB8888; base = GL_RGBA; break;
    case GL_DEPTH_COMPONENT: case GL_DEPTH_COMPONENT16: case GL_DEPTH_COMPONENT24: case GL_DEPTH_COMPONENT32: f = MESA_FORMAT_Z24_X8; base = GL_DEPTH_COMPONENT; break;
    case GL_DEPTH_STENCIL_EXT: case GL_DEPTH24_STENCIL8_EXT: f = MESA_FORMAT_Z24_S8; base = GL_DEPTH_STENCIL_EXT; break;
    default: return g_soft(ctx, rb, ifmt, w, h);
    }
    if (s->Buffer) free(s->Buffer);
    s->Buffer = NULL; s->RowStride = w * 4; rb->Width = rb->Height = 0;
    if (w && h && (s->Buffer = (GLubyte *)calloc(h, w * 4)) == NULL) { _mesa_error(ctx, GL_OUT_OF_MEMORY, "renderbuffer %u x %u", w, h); return GL_FALSE; }
    rb->Format = f; rb->Width = w; rb->Height = h; rb->_BaseFormat = base;
    return GL_TRUE;
}
struct gl_renderbuffer *rxt_renderbuffer(struct gl_context *ctx, GLuint name)
{
    struct gl_renderbuffer *rb = _swrast_new_soft_renderbuffer(ctx, name);
    if (rb) { g_soft = rb->AllocStorage; rb->AllocStorage = storage; }
    return rb;
}
/* the depth and stencil buffer of a window: one for both */
void rxt_window_depth(struct gl_framebuffer *fb, int depth, int stencil)
{
    struct gl_renderbuffer *rb;
    if (!depth && !stencil) return;
    rb = rxt_renderbuffer(NULL, 0);
    if (!rb) return;
    rb->InternalFormat = stencil ? GL_DEPTH24_STENCIL8_EXT : GL_DEPTH_COMPONENT24;
    if (depth) _mesa_add_renderbuffer(fb, BUFFER_DEPTH, rb);
    if (stencil) _mesa_add_renderbuffer(fb, BUFFER_STENCIL, rb);
}
