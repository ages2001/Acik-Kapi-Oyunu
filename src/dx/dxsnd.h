/*
 * dxsnd.h - RetroExtender DirectX: what dsound.c (buffers, mixer) and ds3d.c
 *           (3D buffers and the listener) have in common
 * by the Retro Driver Consortium (initial development: ages2001)
 */
#ifndef DXSND_H
#define DXSND_H
#include <math.h>
#include <stddef.h>
#include "rexdx.h"
#include <mmsystem.h>
#include <mmreg.h>
#include <objbase.h>
#include <dsound.h>
#include "rexlegacy.h"

#define DSAPI HRESULT STDMETHODCALLTYPE
#define NBLK 8                                  /* blocks at most; g_nq of them in use */
typedef struct { LONG ref; BYTE d[4]; } DSMEM;  /* sample memory: duplicates share it */
typedef struct DSBUF {
    const void *vt, *nvt, *v3, *vl, *vk;        /* the buffer; notify, 3D buffer, 3D listener (primary buffer), property set */
    LONG rc[5], alive; struct DSDEV *dev; struct DSBUF *next;       /* references: each interface counts its own, the buffer lives while one is held */
    DSMEM *mem; DWORD flags, size; WAVEFORMATEX wf;
    LONG vol, pan; DWORD freq; int lv, rv;      /* 0..4096 */
    DWORD pos, frac;                            /* mixed up to this frame + frac / 65536 */
    DWORD at[NBLK], heard; int endq;            /* pos behind each block; what was heard; blocks until the end is heard */
    int play, loop;
    DSBPOSITIONNOTIFY *ntf; int nntf;
    DS3DBUFFER d3, d3n; int late;               /* DSBCAPS_CTRL3D: as heard, as set with DS3D_DEFERRED */
    float gl, gr, pitch;                        /* what the place in space does to left, right and frequency */
    struct DSFXE *fx; int nfx, locked; BYTE *fxd; long fxahead;     /* SetFX: the effects; the sound behind them, as long as the buffer; how many frames of it are ready from pos on */
} DSBUF;
typedef struct DSDEV { const void *vt; LONG ref; HWND wnd; DWORD level; int init, v8; DSBUF *prim; DS3DLISTENER li, lin; int late; } DSDEV;

void rx_snd_in(void); void rx_snd_out(void);    /* the mixer's lock */
DSBUF *rx_snd_first(void);
void rx_snd_levels(DSBUF *b);
HRESULT STDMETHODCALLTYPE rx_buf_QI(DSBUF *b, REFIID r, void **o);
ULONG rx_buf_hold(DSBUF *b, int k); ULONG rx_buf_let(DSBUF *b, int k);     /* k: 0 buffer, 1 notify, 2 3D, 3 listener, 4 property set */
void rx_3d_init(DSBUF *b);                      /* tables and default values */
void rx_3d_listener(DSDEV *d);
void rx_3d_place(DSBUF *b);                     /* gl, gr, pitch (lock held) */
#endif
