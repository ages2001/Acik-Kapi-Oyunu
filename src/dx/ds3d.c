/*
 * ds3d.c - RetroExtender DirectX: DirectSound's 3D buffers and the listener
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Two loudspeakers and a mixer in software: the place of a sound becomes a
 * volume for the left and the right side and a change of its frequency.
 *   distance   full volume up to the minimum distance, then half of it for each
 *              doubling (rolloff 1): min / (min + rolloff * (d - min)); beyond
 *              the maximum distance no softer, or silent when the buffer was
 *              made with DSBCAPS_MUTE3DATMAXDISTANCE
 *   direction  the side the sound comes from keeps its volume, the other one
 *              falls to nothing straight at the side; above, below, in front
 *              and behind sound alike
 *   cone       the volume outside of the outer angle, between the two angles in
 *              proportion
 *   speed      Doppler effect with 340 m/s, distance and Doppler factors
 * Settings made with DS3D_DEFERRED wait for CommitDeferredSettings.
 *
 * IKsPropertySet (EAX and others ask through it) is there and knows no
 * property.  Head related filters (guid3DAlgorithm) are not there: a buffer
 * that asks for one is made without and says DS_NO_VIRTUALIZATION, as Windows
 * does without the filter's driver.
 */
#include "dxsnd.h"
#include <float.h>
#ifndef DS3DMODE_HEADRELATIVE
#define DS3DMODE_HEADRELATIVE 1
#endif

typedef struct { float x, y, z; } V3;
#define VEC(v) (*(const V3 *)&(v))              /* D3DVECTOR: three floats, whatever the header calls them */
static float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V3 sub(V3 a, V3 b) { a.x -= b.x; a.y -= b.y; a.z -= b.z; return a; }
static V3 cross(V3 a, V3 b) { V3 r; r.x = a.y * b.z - a.z * b.y; r.y = a.z * b.x - a.x * b.z; r.z = a.x * b.y - a.y * b.x; return r; }
static void set3(D3DVECTOR *v, float x, float y, float z) { V3 *p = (V3 *)v; p->x = x; p->y = y; p->z = z; }

void rx_3d_listener(DSDEV *d)
{
    DS3DLISTENER *l = &d->li;
    memset(l, 0, sizeof *l); l->dwSize = sizeof *l; set3(&l->vOrientFront, 0, 0, 1); set3(&l->vOrientTop, 0, 1, 0);
    l->flDistanceFactor = l->flRolloffFactor = l->flDopplerFactor = 1; d->lin = *l;
}
void rx_3d_place(DSBUF *b)
{
    const DS3DBUFFER *q = &b->d3; const DS3DLISTENER *l; V3 to, v0, right; float d, len, s, g = 1;
    b->gl = b->gr = b->pitch = 1;
    if (!(b->flags & DSBCAPS_CTRL3D) || (b->flags & DSBCAPS_PRIMARYBUFFER) || !b->dev || q->dwMode == DS3DMODE_DISABLE) return;
    l = &b->dev->li; v0.x = v0.y = v0.z = 0;
    to = q->dwMode == DS3DMODE_HEADRELATIVE ? VEC(q->vPosition) : sub(VEC(q->vPosition), VEC(l->vPosition));
    d = len = (float)sqrt(dot(to, to));
    if (d > q->flMaxDistance) { if (b->flags & DSBCAPS_MUTE3DATMAXDISTANCE) { b->gl = b->gr = 0; return; } d = q->flMaxDistance; }
    if (d > q->flMinDistance) { float m = q->flMinDistance + l->flRolloffFactor * (d - q->flMinDistance); if (m > 0) g = q->flMinDistance / m; }
    if (len <= 0) { b->gl = b->gr = g; return; }
    to.x /= len; to.y /= len; to.z /= len;                                 /* from the listener to the sound */
    if (q->dwInsideConeAngle < 360 && q->lConeOutsideVolume < 0) {
        V3 o = VEC(q->vConeOrientation); float n = (float)sqrt(dot(o, o)), a, in = q->dwInsideConeAngle * 0.5f, out = q->dwOutsideConeAngle * 0.5f, k;
        if (n > 0) {
            a = -dot(o, to) / n; a = a > 1 ? 1 : a < -1 ? -1 : a; a = (float)acos(a) * 57.29578f;
            k = a <= in ? 0 : a >= out ? 1 : (a - in) / (out - in);
            if (k > 0) g *= (float)exp(q->lConeOutsideVolume * k * 0.00115129254649702);
        }
    }
    if (q->dwMode == DS3DMODE_HEADRELATIVE) { right = v0; right.x = 1; } else right = cross(VEC(l->vOrientTop), VEC(l->vOrientFront));
    s = (float)sqrt(dot(right, right)); s = s > 0 ? dot(right, to) / s : 0; s = s > 1 ? 1 : s < -1 ? -1 : s;
    b->gl = b->gr = g; if (s > 0) b->gl *= (float)sqrt(1 - s * s); else b->gr *= (float)sqrt(1 - s * s);
    if (l->flDopplerFactor > 0) {
        float k = l->flDopplerFactor * l->flDistanceFactor, vs = dot(VEC(q->vVelocity), to) * k, vl = (q->dwMode == DS3DMODE_HEADRELATIVE ? 0 : dot(VEC(l->vVelocity), to)) * k;
        if (vs || vl) { vs = vs < -300 ? -300 : vs; vl = vl < -300 ? -300 : vl; b->pitch = (340 + vl) / (340 + vs); }
    }
}
static void all(DSDEV *d) { DSBUF *b; for (b = rx_snd_first(); b; b = b->next) if (b->dev == d && (b->flags & DSBCAPS_CTRL3D)) rx_snd_levels(b); }

/* ---- the 3D buffer ----------------------------------------------------------------- */
#define B3(T) DSBUF *b = (DSBUF *)((char *)(T) - offsetof(DSBUF, v3))
/* one setting: into what is heard now, or later; what: the statement for DS3DBUFFER *p */
#define SETB(a, what) { DS3DBUFFER *p; rx_snd_in(); if (!b->late) b->d3n = b->d3; p = &b->d3n; what; if ((a) & DS3D_DEFERRED) b->late = 1; else { p = &b->d3; what; rx_snd_levels(b); } rx_snd_out(); return DS_OK; }
static DSAPI q_QI(IDirectSound3DBuffer *T, REFIID r, void **o) { B3(T); return rx_buf_QI(b, r, o); }
static ULONG STDMETHODCALLTYPE q_AddRef(IDirectSound3DBuffer *T) { B3(T); return rx_buf_hold(b, 2); }
static ULONG STDMETHODCALLTYPE q_Release(IDirectSound3DBuffer *T) { B3(T); return rx_buf_let(b, 2); }
static DSAPI q_GetAll(IDirectSound3DBuffer *T, LPDS3DBUFFER p) { B3(T); DWORD n; if (!p || p->dwSize < sizeof *p) return DSERR_INVALIDPARAM; n = p->dwSize; *p = b->d3; p->dwSize = n; return DS_OK; }
static DSAPI q_GetConeAngles(IDirectSound3DBuffer *T, LPDWORD i, LPDWORD o) { B3(T); if (!i || !o) return DSERR_INVALIDPARAM; *i = b->d3.dwInsideConeAngle; *o = b->d3.dwOutsideConeAngle; return DS_OK; }
static DSAPI q_GetConeOrientation(IDirectSound3DBuffer *T, D3DVECTOR *v) { B3(T); if (!v) return DSERR_INVALIDPARAM; *v = b->d3.vConeOrientation; return DS_OK; }
static DSAPI q_GetConeOutsideVolume(IDirectSound3DBuffer *T, LPLONG v) { B3(T); if (!v) return DSERR_INVALIDPARAM; *v = b->d3.lConeOutsideVolume; return DS_OK; }
static DSAPI q_GetMaxDistance(IDirectSound3DBuffer *T, D3DVALUE *v) { B3(T); if (!v) return DSERR_INVALIDPARAM; *v = b->d3.flMaxDistance; return DS_OK; }
static DSAPI q_GetMinDistance(IDirectSound3DBuffer *T, D3DVALUE *v) { B3(T); if (!v) return DSERR_INVALIDPARAM; *v = b->d3.flMinDistance; return DS_OK; }
static DSAPI q_GetMode(IDirectSound3DBuffer *T, LPDWORD v) { B3(T); if (!v) return DSERR_INVALIDPARAM; *v = b->d3.dwMode; return DS_OK; }
static DSAPI q_GetPosition(IDirectSound3DBuffer *T, D3DVECTOR *v) { B3(T); if (!v) return DSERR_INVALIDPARAM; *v = b->d3.vPosition; return DS_OK; }
static DSAPI q_GetVelocity(IDirectSound3DBuffer *T, D3DVECTOR *v) { B3(T); if (!v) return DSERR_INVALIDPARAM; *v = b->d3.vVelocity; return DS_OK; }
static int cone_ok(DWORD i, DWORD o) { return i <= DS3D_MAXCONEANGLE && o <= DS3D_MAXCONEANGLE && i <= o; }
static DSAPI q_SetAll(IDirectSound3DBuffer *T, LPCDS3DBUFFER n, DWORD a)
{
    B3(T);
    if (!n || n->dwSize < sizeof *n || !cone_ok(n->dwInsideConeAngle, n->dwOutsideConeAngle) || n->dwMode > DS3DMODE_DISABLE || n->lConeOutsideVolume > DSBVOLUME_MAX || n->lConeOutsideVolume < DSBVOLUME_MIN || !(n->flMinDistance > 0) || !(n->flMaxDistance >= n->flMinDistance)) return DSERR_INVALIDPARAM;
    SETB(a, *p = *n; p->dwSize = sizeof *p)
}
static DSAPI q_SetConeAngles(IDirectSound3DBuffer *T, DWORD i, DWORD o, DWORD a) { B3(T); if (!cone_ok(i, o)) return DSERR_INVALIDPARAM; SETB(a, p->dwInsideConeAngle = i; p->dwOutsideConeAngle = o) }
static DSAPI q_SetConeOrientation(IDirectSound3DBuffer *T, D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD a) { B3(T); SETB(a, set3(&p->vConeOrientation, x, y, z)) }
static DSAPI q_SetConeOutsideVolume(IDirectSound3DBuffer *T, LONG v, DWORD a) { B3(T); if (v > DSBVOLUME_MAX || v < DSBVOLUME_MIN) return DSERR_INVALIDPARAM; SETB(a, p->lConeOutsideVolume = v) }
static DSAPI q_SetMaxDistance(IDirectSound3DBuffer *T, D3DVALUE v, DWORD a) { B3(T); if (!(v > 0)) return DSERR_INVALIDPARAM; SETB(a, p->flMaxDistance = v; if (p->flMinDistance > v) p->flMinDistance = v) }
static DSAPI q_SetMinDistance(IDirectSound3DBuffer *T, D3DVALUE v, DWORD a) { B3(T); if (!(v > 0)) return DSERR_INVALIDPARAM; SETB(a, p->flMinDistance = v; if (p->flMaxDistance < v) p->flMaxDistance = v) }
static DSAPI q_SetMode(IDirectSound3DBuffer *T, DWORD m, DWORD a) { B3(T); if (m > DS3DMODE_DISABLE) return DSERR_INVALIDPARAM; SETB(a, p->dwMode = m) }
static DSAPI q_SetPosition(IDirectSound3DBuffer *T, D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD a) { B3(T); SETB(a, set3(&p->vPosition, x, y, z)) }
static DSAPI q_SetVelocity(IDirectSound3DBuffer *T, D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD a) { B3(T); SETB(a, set3(&p->vVelocity, x, y, z)) }
static const IDirectSound3DBufferVtbl g_3bvt = { q_QI, q_AddRef, q_Release, q_GetAll, q_GetConeAngles, q_GetConeOrientation, q_GetConeOutsideVolume, q_GetMaxDistance, q_GetMinDistance, q_GetMode, q_GetPosition, q_GetVelocity,
    q_SetAll, q_SetConeAngles, q_SetConeOrientation, q_SetConeOutsideVolume, q_SetMaxDistance, q_SetMinDistance, q_SetMode, q_SetPosition, q_SetVelocity };

/* ---- the listener: an interface of the primary buffer ---------------------------------- */
#define L3(T) DSBUF *b = (DSBUF *)((char *)(T) - offsetof(DSBUF, vl)); DSDEV *d = b->dev
#define SETL(a, what) { DS3DLISTENER *p; if (!d) return DSERR_UNINITIALIZED; rx_snd_in(); if (!d->late) d->lin = d->li; p = &d->lin; what; if ((a) & DS3D_DEFERRED) d->late = 1; else { p = &d->li; what; all(d); } rx_snd_out(); return DS_OK; }
#define GETL(p) if (!(p)) return DSERR_INVALIDPARAM; if (!d) return DSERR_UNINITIALIZED
static DSAPI l_QI(IDirectSound3DListener *T, REFIID r, void **o) { L3(T); (void)d; return rx_buf_QI(b, r, o); }
static ULONG STDMETHODCALLTYPE l_AddRef(IDirectSound3DListener *T) { L3(T); (void)d; return rx_buf_hold(b, 3); }
static ULONG STDMETHODCALLTYPE l_Release(IDirectSound3DListener *T) { L3(T); (void)d; return rx_buf_let(b, 3); }
static DSAPI l_GetAll(IDirectSound3DListener *T, LPDS3DLISTENER p) { L3(T); DWORD n; if (!p || p->dwSize < sizeof *p) return DSERR_INVALIDPARAM; GETL(p); n = p->dwSize; *p = d->li; p->dwSize = n; return DS_OK; }
static DSAPI l_GetDistanceFactor(IDirectSound3DListener *T, D3DVALUE *v) { L3(T); GETL(v); *v = d->li.flDistanceFactor; return DS_OK; }
static DSAPI l_GetDopplerFactor(IDirectSound3DListener *T, D3DVALUE *v) { L3(T); GETL(v); *v = d->li.flDopplerFactor; return DS_OK; }
static DSAPI l_GetOrientation(IDirectSound3DListener *T, D3DVECTOR *f, D3DVECTOR *t) { L3(T); if (!t) return DSERR_INVALIDPARAM; GETL(f); *f = d->li.vOrientFront; *t = d->li.vOrientTop; return DS_OK; }
static DSAPI l_GetPosition(IDirectSound3DListener *T, D3DVECTOR *v) { L3(T); GETL(v); *v = d->li.vPosition; return DS_OK; }
static DSAPI l_GetRolloffFactor(IDirectSound3DListener *T, D3DVALUE *v) { L3(T); GETL(v); *v = d->li.flRolloffFactor; return DS_OK; }
static DSAPI l_GetVelocity(IDirectSound3DListener *T, D3DVECTOR *v) { L3(T); GETL(v); *v = d->li.vVelocity; return DS_OK; }
/* the ears: top made upright to front */
static int upright(float fx, float fy, float fz, float tx, float ty, float tz, V3 *f, V3 *t)
{
    float n, k; f->x = fx; f->y = fy; f->z = fz; t->x = tx; t->y = ty; t->z = tz;
    n = (float)sqrt(dot(*f, *f)); if (!(n > 0)) return 0;
    f->x /= n; f->y /= n; f->z /= n; k = dot(*t, *f); t->x -= k * f->x; t->y -= k * f->y; t->z -= k * f->z;
    n = (float)sqrt(dot(*t, *t)); if (!(n > 1e-6f)) return 0;
    t->x /= n; t->y /= n; t->z /= n; return 1;
}
static int factors_ok(float dist, float roll, float dop) { return dist > 0 && roll >= 0 && roll <= DS3D_MAXROLLOFFFACTOR && dop >= 0 && dop <= DS3D_MAXDOPPLERFACTOR; }
static DSAPI l_SetAll(IDirectSound3DListener *T, LPCDS3DLISTENER n, DWORD a)
{
    L3(T); V3 f, t;
    if (!n || n->dwSize < sizeof *n || !factors_ok(n->flDistanceFactor, n->flRolloffFactor, n->flDopplerFactor)) return DSERR_INVALIDPARAM;
    if (!upright(VEC(n->vOrientFront).x, VEC(n->vOrientFront).y, VEC(n->vOrientFront).z, VEC(n->vOrientTop).x, VEC(n->vOrientTop).y, VEC(n->vOrientTop).z, &f, &t)) return DSERR_INVALIDPARAM;
    SETL(a, *p = *n; p->dwSize = sizeof *p; *(V3 *)&p->vOrientFront = f; *(V3 *)&p->vOrientTop = t)
}
static DSAPI l_SetDistanceFactor(IDirectSound3DListener *T, D3DVALUE v, DWORD a) { L3(T); if (!factors_ok(v, 1, 1)) return DSERR_INVALIDPARAM; SETL(a, p->flDistanceFactor = v) }
static DSAPI l_SetDopplerFactor(IDirectSound3DListener *T, D3DVALUE v, DWORD a) { L3(T); if (!factors_ok(1, 1, v)) return DSERR_INVALIDPARAM; SETL(a, p->flDopplerFactor = v) }
static DSAPI l_SetOrientation(IDirectSound3DListener *T, D3DVALUE fx, D3DVALUE fy, D3DVALUE fz, D3DVALUE tx, D3DVALUE ty, D3DVALUE tz, DWORD a)
{
    L3(T); V3 f, t;
    if (!upright(fx, fy, fz, tx, ty, tz, &f, &t)) return DSERR_INVALIDPARAM;
    SETL(a, *(V3 *)&p->vOrientFront = f; *(V3 *)&p->vOrientTop = t)
}
static DSAPI l_SetPosition(IDirectSound3DListener *T, D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD a) { L3(T); SETL(a, set3(&p->vPosition, x, y, z)) }
static DSAPI l_SetRolloffFactor(IDirectSound3DListener *T, D3DVALUE v, DWORD a) { L3(T); if (!factors_ok(1, v, 1)) return DSERR_INVALIDPARAM; SETL(a, p->flRolloffFactor = v) }
static DSAPI l_SetVelocity(IDirectSound3DListener *T, D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD a) { L3(T); SETL(a, set3(&p->vVelocity, x, y, z)) }
static DSAPI l_Commit(IDirectSound3DListener *T)
{
    DSBUF *q; L3(T);
    if (!d) return DSERR_UNINITIALIZED;
    rx_snd_in();
    if (d->late) { d->li = d->lin; d->late = 0; }
    for (q = rx_snd_first(); q; q = q->next) if (q->dev == d && q->late) { q->d3 = q->d3n; q->late = 0; }
    all(d); rx_snd_out();
    return DS_OK;
}
static const IDirectSound3DListenerVtbl g_3lvt = { l_QI, l_AddRef, l_Release, l_GetAll, l_GetDistanceFactor, l_GetDopplerFactor, l_GetOrientation, l_GetPosition, l_GetRolloffFactor, l_GetVelocity,
    l_SetAll, l_SetDistanceFactor, l_SetDopplerFactor, l_SetOrientation, l_SetPosition, l_SetRolloffFactor, l_SetVelocity, l_Commit };

/* ---- IKsPropertySet: no property ----------------------------------------------------------- */
#define NOPROP 0x80070490L                       /* E_PROP_ID_UNSUPPORTED */
#define K3(T) DSBUF *b = (DSBUF *)((char *)(T) - offsetof(DSBUF, vk))
static DSAPI k_QI(void *T, REFIID r, void **o) { K3(T); return rx_buf_QI(b, r, o); }
static ULONG STDMETHODCALLTYPE k_AddRef(void *T) { K3(T); return rx_buf_hold(b, 4); }
static ULONG STDMETHODCALLTYPE k_Release(void *T) { K3(T); return rx_buf_let(b, 4); }
static DSAPI k_Get(void *T, const GUID *g, DWORD id, void *i, DWORD ni, void *p, DWORD n, DWORD *out) { (void)T; (void)g; (void)id; (void)i; (void)ni; (void)p; (void)n; if (out) *out = 0; return (HRESULT)NOPROP; }
static DSAPI k_Set(void *T, const GUID *g, DWORD id, void *i, DWORD ni, void *p, DWORD n) { (void)T; (void)g; (void)id; (void)i; (void)ni; (void)p; (void)n; return (HRESULT)NOPROP; }
static DSAPI k_Query(void *T, const GUID *g, DWORD id, DWORD *s) { (void)T; (void)g; (void)id; if (s) *s = 0; rx_once("DirectSound: a property set (EAX or the like) was asked for"); return (HRESULT)NOPROP; }
#define V(f) ((const void *)(f))
static const void *const g_kvt[] = { V(k_QI), V(k_AddRef), V(k_Release), V(k_Get), V(k_Set), V(k_Query) };
const RXTAB rx_tabs_d3s[] = { RXTAB_OF(g_3bvt, "IDirectSound3DBuffer"), RXTAB_OF(g_3lvt, "IDirectSound3DListener"), { NULL, 0, NULL } };

void rx_3d_init(DSBUF *b)
{
    DS3DBUFFER *q = &b->d3;
    b->v3 = &g_3bvt; b->vl = &g_3lvt; b->vk = g_kvt; b->gl = b->gr = b->pitch = 1;
    memset(q, 0, sizeof *q); q->dwSize = sizeof *q; q->dwInsideConeAngle = q->dwOutsideConeAngle = DS3D_DEFAULTCONEANGLE; set3(&q->vConeOrientation, 0, 0, 1);
    q->flMinDistance = DS3D_DEFAULTMINDISTANCE; q->flMaxDistance = DS3D_DEFAULTMAXDISTANCE; q->dwMode = DS3DMODE_NORMAL;
}
