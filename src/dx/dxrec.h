/*
 * dxrec.h - RetroExtender DirectX: a recorded picture (dxrec.c writes it, src/test/d9play.c plays it)
 * by the Retro Driver Consortium (initial development: ages2001)
 */
#ifndef DXREC_H
#define DXREC_H
#define REC_HEAD 0x31435852UL                    /* "RXC1": width, height, formats of target and depth buffer */
#define REC_CLEAR 2
#define REC_TEX 3
#define REC_DRAW 4
#define REC_END 5
typedef struct { RECT r; DWORD flags, color; float z; DWORD stencil; } RECCLEAR;
typedef struct { DWORD w, h, levels, fmt; } RECTEX;                          /* then each level: pitch, rows, texels */
typedef struct {
    DWORD prim, count, isz, verts, idxn, first; int tex[8];
    DWORD rs[210], tss[8][33], smp[8][14]; D3DMATRIX xf[14];                 /* view, projection, texture 0-7, world 0-3 */
    D3DMATERIAL9 mat; D3DVIEWPORT9 vp; D3DLIGHT9 light[16]; int nlights;
    D3DVERTEXELEMENT9 el[24]; int nel; UINT stride[16];
} RECDRAW;                                       /* then each stream's vertices, then the indices (counted from first) */
#endif
