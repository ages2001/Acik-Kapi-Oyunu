/*
 * dxd3d.h - RetroExtender DirectX: Direct3D inside (rasteriser, vertices, objects)
 * by the Retro Driver Consortium (initial development: ages2001)
 */
#ifndef DXD3D_H
#define DXD3D_H
#include <stddef.h>
#include "rexdx.h"
#include <objbase.h>
/* Microsoft's headers of Direct3D 8 and 9 pack their structures to 4 bytes on
 * x86, Open Watcom's do not say so: D3DADAPTER_IDENTIFIER9 had 1104 bytes, and
 * GetAdapterIdentifier wrote four behind the caller's 1100 (measured: Java 8's
 * AWT.DLL, c0000409, a stack cookie). */
#ifndef _WIN64
#pragma pack(push, 4)
#endif
#include <d3d9.h>
#ifndef _WIN64
#pragma pack(pop)
typedef char rx_ident9_size[sizeof(D3DADAPTER_IDENTIFIER9) == 1100 ? 1 : -1];
#endif

/* ---- images ------------------------------------------------------------- */
typedef struct RXLEV {                  /* one image: a texture level, a render target, a depth buffer */
    BYTE *bits; int pitch, w, h; DWORD fmt;
    DWORD *argb; int ap;                /* as A8R8G8B8 for the rasteriser: bits itself, or a converted copy; ap in pixels */
    BYTE dirty, noa, ext, keyed;        /* bits have changed since the last look; the format has no alpha; bits belong to somebody else; a colour key counts */
    DWORD klo, khi, kmask;              /* texels in this range are holes (Direct3D 2 to 7) */
    BYTE *rows;                         /* per row: 1 opaque, 2 empty, 3 both or in between, 0 not looked at yet */
} RXLEV;
#define RX_LEVELS 13
typedef struct RXTEX {                  /* what the rasteriser knows of a texture */
    RXLEV lev[6][RX_LEVELS]; int nlev, nface, keyed, vol; DWORD fmt; const DWORD *pal;      /* vol: a volume with that many slices, one below the other in each level */
} RXTEX;
int  rx_lev_init(RXLEV *l, DWORD fmt, int w, int h);          /* memory for it; 0 = none */
void rx_lev_free(RXLEV *l);
void rx_lev_texels(RXLEV *l, const DWORD *pal);               /* argb is valid afterwards */

/* ---- vertices as the rasteriser takes them ------------------------------ */
typedef struct RXV {
    float x, y, z, q;                   /* screen position; q = 1/w  (dxtnl.c, before the viewport: clip space x y z w) */
    float d[4], s[4];                   /* b g r a 0..255; s[3] is the fog factor 0..255 */
    float t[8][4];
    float sa;                           /* the specular colour's own alpha (s[3] is taken) */
    DWORD dc, sc;                       /* d and s packed (s without fog) */
    DWORD clip;
    int X, Y, Z;                        /* the place on the screen once more: 1/256 pixel, depth 2^-31 (rx_fix_xy) */
    int U, V, F, big;                   /* for dxfix.c: texture coordinates in texels, 16.16, modulo 65536 texels; fog 0..256, 16.16; big: they do not fit (rx_fix_attr) */
} RXV;
#define RXV_F(m) ((int)(offsetof(RXV, m) / sizeof(float)))

/* ---- drawing state, compiled from the device's --------------------------- */
typedef struct RXSTG {                  /* a texture stage */
    int cop, aop; DWORD ca[3], aa[3];   /* arguments 0, 1, 2 */
    int same;                           /* colour and alpha do the same */
    int temp;                           /* the result goes to TEMP */
    int ckey;                           /* texels with alpha 0 are holes: a colour key */
    RXTEX *tex; int set, use;           /* coordinates: t[set] of the vertex; use: some argument is the texture */
    int mag, min, mip, au, av, bias16, top; DWORD border;      /* filters: 1 point 2 linear, mip 0 none; bias in 1/16 level */
    DWORD k;                            /* D3DTSS_CONSTANT */
    float bem[6];                       /* bump environment: matrix 00 01 10 11, luminance scale and offset */
} RXSTG;
typedef struct RXSTC { int func, mask, wmask, ref, fail, zfail, pass; } RXSTC;
#define RX_MAXAT 44
#define RX_FOGAT 43                              /* the place of a fog factor that is looked up (by w or z), not given by the corners */
typedef struct { float v, dx, dy; } RXGR;
/* the usual surface in whole numbers, see dxfix.c */
typedef struct RXFIX {
    int wu, wv, w, h; float fw, fh;             /* for a draw call: repeated along u, v; size of level 0; the same * 65536 */
    int lv, fr, su, sv, bu, bv; const DWORD *ta, *tb; int apa, apb, wa, ha, wb, hb; DWORD na, nb;       /* the level being read and the next one */
    int aff;                                    /* for a triangle: planes, or planes / w */
    int c[RX_MAXAT], dx[RX_MAXAT], dy[RX_MAXAT];                /* a value at pixel (0, 0), per pixel, per line; 16.16 modulo 2^32 */
    __int64 nc[RX_MAXAT], nx[RX_MAXAT], ny[RX_MAXAT]; int sk[RX_MAXAT], eq;     /* with perspective: value / w and (1) 1 / w, each with its own scale */
} RXFIX;
typedef struct RXGEO {                  /* a triangle's shape: corners b and c as seen from a, in 1/256 pixel, turned so that the area is positive */
    int x1, y1, x2, y2, ax, ay, bits, thin; __int64 det;
    int lz, ir, s, sh;                          /* 1 / area, and by how much products are moved */
} RXGEO;
typedef struct RXRS {
    RXLEV *rt, *zb; int rt32, rtnoa; RECT clip;
    int ztest, zwrite, zfunc; float zbias, zslope;
    int stencil, twoside; RXSTC st[2];
    int atest, aref; int blend, sb, db, bop, sba, dba, bopa; DWORD bfac, cwm;     /* blend: 0 none, 1..8, 10 usual cases, 9 general */
    int fog, fogm; DWORD fogc; float fs, fe, fd;               /* fog: 1 factor from the vertex, 2 from w, 3 from z */
    int spec, needs, flat, cull, fill, needa, ptsprite;        /* needs: some step reads the specular colour */
    int proj[8], anyproj;               /* coordinate set divided by its third value at every pixel */
    const void *sm; int easy; RXLEV *rtx[3]; DWORD cwmx[3];                      /* a pixel shader 2.0 or later (dxsm.c) draws everything itself; targets 1 to 3 */
    const void *ps; int asa, raw[8], rawat, setmask, vproj[8];         /* a pixel shader (dxps.c): where the specular alpha and coordinates as plain vectors start; which outputs t[] of a vertex are wanted; those whose last value is the divisor */
    int nst, ckey; RXSTG s[8]; DWORD tf;                       /* ckey: some stage has a colour key */
    int used[8], nused;                 /* texture coordinate sets in use */
    int na, al[RX_MAXAT], ad, as, af, at[8], ta;   /* interpolated values: index of the float in RXV; where diffuse, specular, fog, sets (each; all: ta) start */
    int nact, act[RX_MAXAT], lod;       /* those that change in this triangle; a stage needs the mip level */
    int solid;                          /* the usual surface in space, see dxfix.c */
    int whole, trim;                    /* no projected texture or cube: dxfix.c can do it; "less or equal" without stencil: hidden pixels need no more */
    int fast;                           /* a plain sprite or area, see fastrow(): 1 diffuse, 2 texture, 3 texture x diffuse */
    /* ---- the triangle being drawn */
    float x0, y0, w; int persp, back; RXGR g[RX_MAXAT];
    int dk, sk;                         /* diffuse / specular the same everywhere */
    float P[RX_MAXAT], D[RX_MAXAT];     /* true values at the run's first pixel, and per pixel */
    float ux[8], uy[8];                 /* derivatives of the coordinates down the screen, for the mip level */
    int I[RX_MAXAT], J[RX_MAXAT];       /* what pix() works with: the same in 16.16 - colours 0..255, fog 0..256, coordinates in texels of level 0 */
    float mul[RX_MAXAT];                /* from the one to the other */
    int lv[8], frc[8], lin[8];          /* per stage: mip level, how much of the next one (0..240), filtered? */
    __int64 zc, zx, zy;                 /* depth at pixel (0, 0), per pixel, per line, in 2^-63: what a pixel gets does not depend on how the triangle is cut into runs */
    __int64 Z, dZ; float fz, fdz, fw, fdw;
    RXFIX f;
    /* ---- work space */
    DWORD bufs[24][RXN + 8]; int nb; BYTE m[RXN + 8];
    DWORD kd[RXN], ks[RXN], ktf[RXN], kst[8][RXN], black[RXN]; DWORD kdv, ksv, ktfv, kstv[8]; int kdn, ksn;
} RXRS;
void rx_ras_begin(RXRS *r);                                   /* after the state was filled in: derived values */
int  rx_takestex(int op, const DWORD *a);                     /* does this operation read the stage's texture? */
void rx_tri(RXRS *r, const RXV *a, const RXV *b, const RXV *c);
int  rx_rect(RXRS *r, const RXV *a, const RXV *b, const RXV *c, const RXV *d);                    /* abc and its neighbour as one upright rectangle: 1 done */
void rx_line(RXRS *r, const RXV *a, const RXV *b);
void rx_point(RXRS *r, const RXV *a, float size);
int  rx_fix_begin(RXRS *r);                                   /* before a draw call: may the usual surface go this way? */
void rx_fix_xy(RXV *v); void rx_fix_attr(const RXRS *r, RXV *v);           /* the whole numbers of a corner */
int  rx_fix_tri(RXRS *r, const RXV *a, const RXV *b, const RXV *c, const RXGEO *g);              /* 0: not this one */
void rx_fix_run(RXRS *r, int y, int x, int n);
void rx_lod(RXRS *r, int s, int ux, int vx, int uy, int vy);  /* stage s: by how much its coordinates move along x and y (16.16 texels) */
void rx_pix(RXRS *r, int y, int x, int n);                    /* n pixels from I, J, Z, dZ, lv */
const DWORD *rx_sample(RXRS *r, int s, int n);                /* stage s along the line, in a buffer of its own */
void rx_sample_at(RXRS *r, int s, const int *U, const int *V, DWORD *o, int n);                 /* ... at places of its own (texels of level 0, 16.16) */
DWORD rx_sample_dir(RXRS *r, int s, float x, float y, float z);                                  /* ... of a cube, in that direction */
float rx_fogf(const RXRS *r, float w);                        /* 0 all fog .. 1 none, at depth w */
#define RX_ZSCALE 2147483391.0                                /* depth 1; the upper half of zc, zx, zy, Z, dZ counts these */
extern int rx_counting; extern DWORD rx_drawn;                 /* occlusion queries that are open; pixels drawn while there are any */
/* for dxsm.c */
extern void (*rx_tri_sm)(RXRS *r, const RXV *a, const RXV *b, const RXV *c); extern void (*rx_dot_sm)(RXRS *r, const RXV *v, int x, int y);
void rx_edge(const RXV *a, const RXV *b, int y, int *X, int *dX); void rx_zsetup(RXRS *r, const RXV *a, const RXV *b, const RXV *c); void rx_zone(RXRS *r, float z);
int  rx_cmpf(int f, DWORD a, DWORD b); BYTE rx_sop(int op, BYTE v, int ref); void rx_out32(const RXRS *r, DWORD *d, const DWORD *c, const BYTE *m, int n);
void rx_clear(RXLEV *rt, RXLEV *zb, const RECT *rc, DWORD flags, DWORD color, float z, DWORD st);  /* flags: 1 target 2 depth 4 stencil */

/* ---- the objects of both Direct3D versions ------------------------------- */
/* An interface pointer is a pointer to one of these: vt first.  ref counts
 * what the program holds, iref what the device holds (a texture that is set). */
typedef struct RXDEV RXDEV; typedef struct RXSH RXSH;
typedef struct RXPRIV { struct RXPRIV *next; GUID id; DWORD size, flags; } RXPRIV;     /* the data follows */
typedef struct RXOBJ { const void *vt; long ref, iref; int type; RXDEV *dev; RXPRIV *priv; } RXOBJ;
enum { RXO_D3D, RXO_DEV, RXO_SURF, RXO_TEX, RXO_CUBE, RXO_VB, RXO_IB, RXO_DECL, RXO_VS, RXO_PS, RXO_SBLK, RXO_SWAP, RXO_QUERY };
typedef struct RXT RXT;
typedef struct RXSURF {
    RXOBJ o; RXLEV *l, own; RXOBJ *cont;        /* cont: the texture (or swap chain) it is a part of */
    RXT *tex; int face, level; DWORD usage, pool; int lockable, locked, ronly, ms; RECT lr;
    HDC dc; HBITMAP dcb; void *dcm;
} RXSURF;
typedef struct RXPAL { PALETTEENTRY e[256]; DWORD x[256], seq; } RXPAL;     /* as given, as ARGB, and which version of it (counted over all palettes) */
struct RXT { RXOBJ o; RXTEX x; DWORD usage, pool; int w, h, lod, prio; DWORD agf; RXSURF *surf[6][RX_LEVELS]; };
typedef struct RXBUF { RXOBJ o; BYTE *p; DWORD size, usage, fvf, pool, fmt; int prio, locks; } RXBUF;
typedef struct RXDECL { RXOBJ o; D3DVERTEXELEMENT9 *e; int n; DWORD fvf; } RXDECL;
typedef struct { DWORD idx; int on; D3DLIGHT9 l; } RXLIGHT;
#define RX_LIGHTS 64
#define RX_TEXS 21                              /* samplers 0-15, displacement, vertex 0-3 */
typedef struct RXSTATE {
    DWORD rs[210], tss[8][33], smp[RX_TEXS][14];
    D3DMATRIX xf[10 + 256];                     /* view, projection, texture 0-7, world 0-255 */
    D3DMATERIAL9 mat; D3DVIEWPORT9 vp; RECT sc; float clip[6][4];
    RXT *tex[RX_TEXS]; struct { RXBUF *b; UINT off, stride, freq; } str[16]; RXBUF *ib; UINT ibase;
    RXDECL *decl; DWORD fvf; RXOBJ *vs, *ps; DWORD vsh, psh;
    float vc[256][4], pc[224][4]; int vi[16][4], pi[16][4]; BOOL vb[16], pb[16];
    RXLIGHT lt[RX_LIGHTS]; int nlt;
} RXSTATE;
#define RXXF_VIEW 0
#define RXXF_PROJ 1
#define RXXF_TEX 2
#define RXXF_WORLD 10
typedef struct RXMASK {                         /* what a state block holds */
    BYTE rs[210], tss[8][33], smp[RX_TEXS][14], xf[10 + 256], tex[RX_TEXS], str[16], clip[6], vc[256], pc[224], vi[16], pi[16], vb[16], pb[16];
    BYTE mat, vp, sc, ib, decl, vs, ps, lt;
} RXMASK;
typedef struct RXSBLK { RXOBJ o; RXSTATE s; RXMASK m; } RXSBLK;
typedef struct RXSWAP { RXOBJ o; HWND wnd; int w, h, nbb, full; DWORD fmt, flags, interval, effect; RXSURF *bb[4]; DWORD last; D3DPRESENT_PARAMETERS pp; } RXSWAP;
struct RXDEV {
    RXOBJ o; int ver, type; RXOBJ *d3d; HWND focus; DWORD behave; D3DPRESENT_PARAMETERS pp;
    RXSTATE s; RXSBLK *rec;                     /* rec: Begin/EndStateBlock is recording */
    RXSWAP *sw; RXSURF *rt, *rtx[3], *ds, *autods; RXRS r; int dirty, hard, scene;
    struct RXPAL **pals; int npal, curpal; DWORD palx[256], palseq;  /* texture palettes (0 to 65535); palx: none set */
    BYTE *vbuf; DWORD vbufn;                    /* transformed vertices */
    D3DGAMMARAMP *gamma; int cursor; void *own; /* the front end's */
    RXSH *sh; DWORD nsh;                        /* shaders made for it */
};
/* dxtnl.c */
typedef struct { const BYTE *p[16]; UINT stride[16], left[16]; } RXSRC;       /* left: bytes there from p on */
HRESULT rx_draw(RXDEV *d, int prim, UINT count, const RXSRC *src, const void *idx, int isz, int basev, UINT minv, UINT nv);
UINT rx_prim_verts(int prim, UINT count);
int  rx_minv(const D3DMATRIX *m, D3DMATRIX *o);
void rx_mmul(D3DMATRIX *o, const D3DMATRIX *a, const D3DMATRIX *b);
int  rx_fvf_decl(DWORD fvf, D3DVERTEXELEMENT9 *e);            /* elements without the end mark; e: room for 20 */
UINT rx_fvf_size(DWORD fvf);
/* dxres.c */
void *rx_obj(DWORD size, int type, RXDEV *d, const void *vt);          /* ref 1, holds the device */
ULONG rx_addref(void *o); ULONG rx_release(void *o);
void rx_bind(RXOBJ **slot, RXOBJ *n);
HRESULT rx_setpriv(RXOBJ *o, const GUID *g, const void *v, DWORD n, DWORD fl); HRESULT rx_getpriv(RXOBJ *o, const GUID *g, void *v, DWORD *n); HRESULT rx_freepriv(RXOBJ *o, const GUID *g);
HANDLE rx_monitor(void);             /* the adapter's */
int rx_can_target(DWORD f); int rx_can_texture(DWORD f);
RXDECL *rx_decl(RXDEV *d, const D3DVERTEXELEMENT9 *e, int n, DWORD fvf, const void *vt);
void rx_tss_smp(RXDEV *d, DWORD s, DWORD n, DWORD v);          /* Direct3D 6 to 8: filters and addressing are texture stage states */
RXSURF *rx_surf(RXDEV *d, DWORD fmt, UINT w, UINT h, DWORD usage, DWORD pool, int lockable, const void *vt);
HRESULT rx_vol_new(RXDEV *d, UINT w, UINT h, UINT dp, UINT n, DWORD usage, DWORD fmt, DWORD pool, const void *vt, RXT **out);
HRESULT rx_tex_new(RXDEV *d, int cube, UINT w, UINT h, UINT n, DWORD usage, DWORD fmt, DWORD pool, const void *vt, RXT **out);
RXSURF *rx_tex_surf(RXT *t, int face, UINT lv, const void *vt);
HRESULT rx_lock(RXLEV *l, D3DLOCKED_RECT *o, const RECT *r);
HRESULT rx_surf_lock(RXSURF *s, D3DLOCKED_RECT *o, const RECT *r, DWORD fl); HRESULT rx_surf_unlock(RXSURF *s);
HRESULT rx_surf_getdc(RXSURF *s, HDC *dc); HRESULT rx_surf_reldc(RXSURF *s, HDC dc);
HRESULT rx_blt(RXLEV *d, const RECT *dr, RXLEV *s, const RECT *sr, int filter);
HRESULT rx_tex_update(RXT *s, RXT *d);
RXBUF *rx_buf(RXDEV *d, int type, UINT size, DWORD usage, DWORD fvf, DWORD fmt, DWORD pool, const void *vt);
void rx_state_init(RXDEV *d);
void rx_rs(RXDEV *d, DWORD n, DWORD v); void rx_tss(RXDEV *d, DWORD s, DWORD n, DWORD v); void rx_smp(RXDEV *d, DWORD s, DWORD n, DWORD v); void rx_tex(RXDEV *d, DWORD s, RXT *t);
int rx_xfi(DWORD st); HRESULT rx_xf(RXDEV *d, DWORD st, const D3DMATRIX *m, int mul);
RXLIGHT *rx_light(RXSTATE *s, DWORD ix, int make);
void rx_mask_type(RXMASK *m, int type); void rx_capture(RXDEV *d, RXSBLK *b); void rx_apply(RXDEV *d, RXSBLK *b);
void rx_prepare(RXDEV *d); void rx_stage_tex(RXDEV *d, RXSTG *g, int samp);
HRESULT rx_drawcall(RXDEV *d, int prim, UINT count, UINT start, int basev, int indexed, const void *up, UINT upst, const void *uidx, int uisz);
HRESULT rx_clearcall(RXDEV *d, DWORD n, const D3DRECT *r, DWORD fl, DWORD c, float z, DWORD st);
HRESULT rx_swap_init(RXDEV *d, RXSWAP *s, D3DPRESENT_PARAMETERS *p, HWND focus, const void *svt); void rx_swap_show(RXSWAP *s, const RECT *src, const RECT *dst, HWND w);
void rx_gamma(const RXIMG *m, const D3DGAMMARAMP *g, HWND w, const RECT *src, const RECT *dst);
HRESULT rx_dev_init(RXDEV *d, D3DPRESENT_PARAMETERS *p, const void *swvt, const void *svt); HRESULT rx_dev_reset(RXDEV *d, D3DPRESENT_PARAMETERS *p, const void *svt);
HRESULT rx_palette(RXDEV *d, UINT n); HRESULT rx_setpal(RXDEV *d, UINT n, const PALETTEENTRY *e);
HRESULT rx_front(RXDEV *d, RXSURF *s); void rx_setgamma(RXDEV *d, const D3DGAMMARAMP *g); HRESULT rx_validate(RXDEV *d); HRESULT rx_fvf(RXDEV *d, DWORD f, const void *vt); void rx_state8(RXDEV *d);
/* dxrec.c: a picture for the bench */
extern int rx_recording; void rx_rec_frame(RXDEV *d); void rx_rec_clear(RXDEV *d, const RECT *v, DWORD fl, DWORD c, float z, DWORD st);
void rx_rec_draw(RXDEV *d, int prim, UINT count, const RXSRC *s, const void *idx, int isz, int basev, UINT start);
/* dxsh.c: vertex and pixel shaders */
struct RXSH {
    RXOBJ o; int ps; DWORD handle; DWORD *fn; int nfn;      /* fn: the tokens, nfn DWORDs with the end mark; NULL: a declaration only (Direct3D 8) */
    RXDECL *decl; DWORD *dtok; int ndtok; BYTE reg[32]; float c[96][4]; BYTE cset[96]; void *prog, *sm;         /* Direct3D 8: the declaration belongs to it; reg: input register of its elements; constants set with it */
    RXSH *next;
};
HRESULT rx_sh_new(RXDEV *d, int ps, const DWORD *fn, const void *vt, RXSH **o);
RXSH *rx_sh_find(RXDEV *d, int ps, DWORD handle);
void rx_sh_free(RXSH *s);                                     /* what it has besides itself */
/* dxsm.c: version 2 and 3 */
void *rx_sm_make(const DWORD *fn, int n); void rx_sm_free(void *p); int rx_sm_is(const void *p, int vs); int rx_sm_format(DWORD f); int rx_sm_ready(void); int rx_sm_easy(RXDEV *d); int rx_sm_corners(RXV *o, UINT n); extern int rx_smlevel;     /* rx_smlevel: the shader version offered, 0 11 14 20 30 */
void rx_sm_begin(RXDEV *d); void rx_sm_vbegin(RXDEV *d, const void *p, signed char *reg); float *rx_sm_vinput(int reg, int c); void rx_sm_vrun(const void *p, RXV *o, float *psize, int n, int fixed);
#endif
