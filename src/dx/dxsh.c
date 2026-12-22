/*
 * dxsh.c - RetroExtender DirectX: vertex and pixel shaders
 * by ages2001
 *
 * NOT DONE YET: programs of shaders are refused; what works is a vertex
 * shader of Direct3D 8 that is only a declaration for the fixed functions.
 */
#include "dxd3d.h"
#include "rexlegacy.h"

HRESULT rx_sh_new(RXDEV *d, int ps, const DWORD *fn, const void *vt, RXSH **o)
{
    RXSH *s;
    *o = NULL;
    if (fn) { rx_once(ps ? "a pixel shader" : "a vertex shader"); return D3DERR_INVALIDCALL; }
    s = (RXSH *)rx_obj(sizeof *s, ps ? RXO_PS : RXO_VS, d, vt); if (!s) return E_OUTOFMEMORY;
    s->ps = ps; s->handle = (++d->nsh << 1) | 1; s->next = d->sh; d->sh = s; *o = s;
    return D3D_OK;
}
RXSH *rx_sh_find(RXDEV *d, int ps, DWORD h) { RXSH *s; for (s = d->sh; s; s = s->next) if (s->handle == h && s->ps == ps) return s; return NULL; }
void rx_sh_free(RXSH *s)
{
    RXDEV *d = s->o.dev; RXSH **pp;
    for (pp = &d->sh; *pp; pp = &(*pp)->next) if (*pp == s) { *pp = s->next; break; }
    if (s->decl) rx_release(s->decl);
    rx_free(s->dtok); rx_free(s->fn);
}
