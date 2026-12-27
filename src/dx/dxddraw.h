/*
 * dxddraw.h - RetroExtender DirectX: DirectDraw objects, as ddraw.c and d3d7.c share them
 * by the Retro Driver Consortium (initial development: ages2001)
 */
#ifndef DXDDRAW_H
#define DXDDRAW_H
#include "dxd3d.h"
#include <ddraw.h>

typedef struct IFC { const void *vt; void *o; int ver; long ref; } IFC;      /* every version of an interface counts for itself */
typedef struct DMEM { long ref; BYTE *p; int own; } DMEM;          /* pixels; DuplicateSurface shares them */
typedef struct DDX DDX;
typedef struct DDSF DDSF;
typedef struct DDPL { IFC i, *hold; long ref; DWORD caps, seq, rgb[256]; PALETTEENTRY e[256]; } DDPL;      /* hold: the DirectDraw interface (4, 7) that is kept by it; seq: changes */
typedef struct DDCL { IFC i; long ref; HWND w; HRGN rgn, last; int raw; } DDCL;       /* raw: made by CoCreateInstance, not initialized yet */
#define NSF 8                                                       /* interfaces of a surface: 1 2 3 4 7, the gamma control, Direct3D's texture 1 and 2 */
#define NX 8                                                        /* of DirectDraw: 1 2 4 7, and Direct3D 1 2 3 7 */
#define NRING 16
struct DDSF {
    IFC i[NSF], *hold; RXOBJ p; long ref; DDX *x; DDSF *next; int made;      /* ref: interfaces in use; p: private data; made: version of the maker */
    int w, h, pitch; DWORD fmt, caps, caps2, seq; DMEM *m;
    DDSF *root, *ring[NRING]; int nring, expl, first;                /* back buffers in order; expl: attached by the program with interface expl - 1; first: the interface the chain keeps it with */
    DDSF *mtop, *mip, *zb; int nmip, zi;                             /* a mip level: its texture, and the next smaller one; the depth buffer that is attached, by its interface zi */
    DDCOLORKEY key[4]; int hask[4]; DDPL *pal; DDCL *clip;
    int locks, wrote; RECT lr; HDC dc; HBITMAP dcb; void *dcm; DWORD uniq, prio, lod;      /* uniq: changes of the pixels */
    RXT *tx; RXSURF *ts; DWORD seen, pseq;                           /* Direct3D's view of it: as a texture, as a target or depth buffer; the uniq (and the palette's seq) of the last look */
};
struct DDX {
    IFC i[NX]; long ref; DDX *next; HWND w; DWORD coop; int excl, mw, mh; DWORD mfmt, seq;     /* mw: a mode is set */
    DDSF *all, *front; WORD *gamma; RECT dirty; int pend, raw; DWORD shown, used; double flip;
};
#define SURF(f) (f ? (DDSF *)((IFC *)(f))->o : NULL)
#define DDO(f) ((DDX *)(f)->o)
#define LOST(s) ((s)->seq != (s)->x->seq && (((s)->root ? (s)->root->caps : (s)->caps) & DDSCAPS_PRIMARYSURFACE))   /* made for another mode */
/* ddraw.c */
void rx_dd_in(void); HRESULT rx_dd_out(HRESULT h);                   /* the lock all of it runs under */
long rx_if_add(IFC *i, long *used); long rx_if_sub(IFC *i, long *used);
long rx_x_let(IFC *i); ULONG WINAPI rx_s_Release(IFC *me); void rx_dd_changed(DDSF *s, const RECT *r);
HRESULT WINAPI rx_x_QueryInterface(IFC *me, const GUID *g, void **o); ULONG WINAPI rx_x_AddRef(IFC *me); ULONG WINAPI rx_x_Release(IFC *me);
HRESULT WINAPI rx_s_QueryInterface(IFC *me, const GUID *g, void **o); ULONG WINAPI rx_s_AddRef(IFC *me);
void rx_pf_out(DWORD fmt, DDPIXELFORMAT *p);
const DWORD *rx_surf_pal(DDSF *s, DDPL **p); void rx_surf_key(DDSF *s, DWORD *lo, DWORD *hi, DWORD *mask);
/* d3d7.c */
const void *rx_d3d_vt(int which);                                   /* 0-3 Direct3D 1 2 3 7, 4 5 texture 1 2 */
void rx_d3d_gone(DDSF *s);                                           /* the surface goes */
#endif
