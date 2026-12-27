/*
 * dxrec.c - RetroExtender DirectX: one picture of a program, for the bench
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * REX_DXREC=<file>: the first picture with more than 1000 triangles (or the
 * one REX_DXRECN=<n> such pictures later) is written there with everything it
 * is drawn from - states, textures, vertices.  D9PLAY.EXE (src/test/d9play.c)
 * draws it again and again: to measure the rasteriser without the game, on
 * any system, and to compare its picture with another Direct3D's.  Such a
 * file holds the game's own pictures: it stays with whoever has the game.
 *
 * The file: blocks of { tag, size, data }.
 */
#include <stdlib.h>
#include "dxd3d.h"
#include "dxrec.h"

int rx_recording = -1;                           /* -1 not looked yet, 0 no, 1 waits for its picture, 2 writes */
static HANDLE g_f; static DWORD g_tris, g_wait; static RXT *g_tex[512]; static int g_ntex;

static void put(const void *p, DWORD n) { DWORD w; WriteFile(g_f, p, n, &w, NULL); }
static void block(DWORD tag, DWORD n) { DWORD h[2]; h[0] = tag; h[1] = n; put(h, 8); }
/* a picture is over (d: whose) */
void rx_rec_frame(RXDEV *d)
{
    char b[MAX_PATH]; DWORD n = g_tris; g_tris = 0;
    if (rx_recording < 0) { rx_recording = GetEnvironmentVariableA("REX_DXREC", b, sizeof b) ? 1 : 0; g_wait = GetEnvironmentVariableA("REX_DXRECN", b, sizeof b) ? (DWORD)atoi(b) : 0; }
    if (rx_recording == 2) { block(REC_END, 0); CloseHandle(g_f); rx_recording = 0; rx_log("the picture is recorded: %lu triangles, %d textures", n, g_ntex); return; }
    if (rx_recording != 1 || n < 1000 || g_wait-- > 0) return;
    if (!GetEnvironmentVariableA("REX_DXREC", b, sizeof b) || (g_f = CreateFileA(b, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL)) == INVALID_HANDLE_VALUE) { rx_recording = 0; return; }
    { DWORD h[4]; h[0] = (DWORD)d->rt->l->w; h[1] = (DWORD)d->rt->l->h; h[2] = d->rt->l->fmt; h[3] = d->ds ? d->ds->l->fmt : 0; block(REC_HEAD, sizeof h); put(h, sizeof h); }
    rx_recording = 2;
}
void rx_rec_clear(RXDEV *d, const RECT *v, DWORD fl, DWORD c, float z, DWORD st)
{
    RECCLEAR q; (void)d; q.r = *v; q.flags = fl; q.color = c; q.z = z; q.stencil = st; block(REC_CLEAR, sizeof q); put(&q, sizeof q);
}
static int texid(RXT *t)
{
    int i, l; DWORD n = 0; RECTEX h;
    if (!t || t->x.nface != 1) return -1;
    for (i = 0; i < g_ntex; i++) if (g_tex[i] == t) return i;
    if (g_ntex == 512) return -1;
    g_tex[g_ntex++] = t;
    for (l = 0; l < t->x.nlev; l++) { const RXLEV *v = &t->x.lev[0][l]; n += 8 + (DWORD)v->pitch * rx_rows(v->fmt, v->h); }
    h.w = t->w; h.h = t->h; h.levels = t->x.nlev; h.fmt = t->x.fmt; block(REC_TEX, sizeof h + n); put(&h, sizeof h);
    for (l = 0; l < t->x.nlev; l++) { const RXLEV *v = &t->x.lev[0][l]; DWORD q[2]; q[0] = (DWORD)v->pitch; q[1] = (DWORD)rx_rows(v->fmt, v->h); put(q, 8); put(v->bits, q[0] * q[1]); }
    return i;
}
void rx_rec_draw(RXDEV *d, int prim, UINT count, const RXSRC *s, const void *idx, int isz, int basev, UINT start)
{
    static RECDRAW h; UINT n = rx_prim_verts(prim, count), lo = 0xFFFFFFFFUL, hi = 0, i, v; int k; const RXSTATE *q = &d->s;
    g_tris += count;
    if (rx_recording != 2) return;
    for (i = 0; i < n; i++) { v = !idx ? start + i : isz == 2 ? ((const WORD *)idx)[i] : ((const DWORD *)idx)[i]; if (v < lo) lo = v; if (v > hi) hi = v; }
    memset(&h, 0, sizeof h);
    h.prim = prim; h.count = count; h.isz = idx ? isz : 0; h.verts = hi - lo + 1; h.idxn = idx ? n : 0; h.first = lo;
    for (k = 0; k < 8; k++) h.tex[k] = texid(q->tex[k]);
    memcpy(h.rs, q->rs, sizeof h.rs); memcpy(h.tss, q->tss, sizeof h.tss); memcpy(h.smp, q->smp, sizeof h.smp); memcpy(h.xf, q->xf, sizeof h.xf); h.mat = q->mat; h.vp = q->vp;
    for (k = 0; k < q->nlt && h.nlights < 16; k++) if (q->lt[k].on) h.light[h.nlights++] = q->lt[k].l;
    h.nel = q->decl->n; for (k = 0; k < h.nel && k < 24; k++) h.el[k] = q->decl->e[k];
    for (k = 0, v = 0; k < 16; k++) if (s->p[k]) { h.stride[k] = s->stride[k]; v += h.verts * s->stride[k]; }
    block(REC_DRAW, sizeof h + v + h.idxn * isz); put(&h, sizeof h);
    for (k = 0; k < 16; k++) if (s->p[k]) put(s->p[k] + (long)((long)lo + basev) * (long)s->stride[k], h.verts * s->stride[k]);
    if (idx) put(idx, h.idxn * isz);
}
