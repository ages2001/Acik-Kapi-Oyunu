/*
 * wrtcoll.c - RetroExtender's Windows Runtime: collections, values, operations
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The generic interfaces are done once for all types they are used with: the
 * functions here get the method's description and its arguments as they lie on
 * the stack, and learn the size of an item from the interface's types.
 */
#include "wrt.h"
#include "../common/rexlegacy.h"
#define WFC "Windows.Foundation.Collections."
#define SELF ((WF *)a[0])->o

/* ---- items ------------------------------------------------------------------------ */
static void take(const WT *t, void *d, const void *s)        /* a copy with a reference of its own */
{
    if (t->code == 's') *(HS *)d = hs_dup(*(HS const *)s);
    else { memmove(d, s, t->size); if (t->code == 'o' && *(IUnknown **)d) ADDREF(*(IUnknown **)d); else if (wrt_is_tn(t)) *(HS *)d = hs_dup(*(HS *)d); }
}
static void leave(const WT *t, void *d) { if (t->code == 's' || wrt_is_tn(t)) hs_del(*(HS *)d); else if (t->code == 'o' && *(IUnknown **)d) RELEASE(*(IUnknown **)d); }
#define NOCASE 0xFFFE                                        /* WT.type of a map's texts that are the same in large and small letters (headers) */
static int hs_likely(HS x, HS y)
{
    UINT n, m, i; const WCHAR *a = hs_raw(x, &n), *b = hs_raw(y, &m); if (n != m) return 0;
    for (i = 0; i < n; i++) { WCHAR c = a[i], d = b[i]; if (c >= 'A' && c <= 'Z') c += 32; if (d >= 'A' && d <= 'Z') d += 32; if (c != d) return 0; }
    return 1;
}
static int alike(const WT *t, const void *x, const void *y)
{
    static const GUID unk = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }; IUnknown *p, *q; int r;
    if (t->code == 's' && t->type == NOCASE) return hs_likely(*(HS const *)x, *(HS const *)y);
    if (t->code == 's') return hs_same(*(HS const *)x, *(HS const *)y);
    if (t->code != 'o') return !memcmp(x, y, t->size);
    p = *(IUnknown *const *)x; q = *(IUnknown *const *)y; if (p == q) return 1; if (!p || !q) return 0;
    if (FAILED(QI(p, &unk, &p))) return 0;
    if (FAILED(QI(q, &unk, &q))) { RELEASE(p); return 0; }
    r = p == q;
    if (!r && wrt_box_kind(p) == PT_STRING && wrt_box_kind(q) == PT_STRING) { HS s = NULL, u = NULL; wrt_unbox(p, PT_STRING, &s); wrt_unbox(q, PT_STRING, &u); r = hs_same(s, u); hs_del(s); hs_del(u); }          /* two boxes with the same text: the key of a resource */
    RELEASE(p); RELEASE(q);
    return r;
}

/* ---- vectors ------------------------------------------------------------------------ */
WVEC *wv_of(WO *o) { WVEC *v = o ? (WVEC *)o->d : NULL; return v && v->of ? (WVEC *)v->of->d : v; }
static int room(WVEC *v, DWORD n)
{
    BYTE *b; DWORD c;
    if (n <= v->cap) return 1;
    c = v->cap ? v->cap * 2 : 8; if (c < n) c = n;
    b = v->b ? (BYTE *)HeapReAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, v->b, c * v->z) : (BYTE *)wrt_alloc(c * v->z);
    if (!b) return 0;
    v->b = b; v->cap = c;
    return 1;
}
static void vclear(WVEC *v) { DWORD i, n = v->n; BYTE *b = v->b; v->n = v->cap = 0; v->b = NULL; v->stamp++; for (i = 0; i < n; i++) leave(&v->t, b + i * v->z); wrt_free(b); }
static void vfin(WO *o) { WVEC *v = (WVEC *)o->d; if (!v) return; if (v->of) wo_rel(v->of); else vclear(v); wrt_free(v); o->d = NULL; }
static int vmake(WO *o, const MIF *i)
{
    WVEC *v = (WVEC *)wrt_alloc(sizeof *v);
    if (!v) return 0;
    v->t = wm_argtype(i, 0); v->z = v->t.size; o->d = v; o->fin = vfin; o->ty[0] = v->t;
    return 1;
}
static void note(WO *o, int what, DWORD at)
{
    WVEC *v = (WVEC *)o->d; WO *e; int w = what;
    if (v && v->changed) v->changed(o, what, at);
    if (!wrt_has(o, "VectorChanged")) return;
    if ((e = wo_make(NULL, wm_iface(WFC "IVectorChangedEventArgs"))) == NULL) return;
    wrt_put(e, "CollectionChange", 'i', &w, 4); wrt_put(e, "Index", 'i', &at, 4);
    wrt_fire_own(o, "VectorChanged", wo_def(e)); wo_rel(e);
}
static WO *vnew(const char *def, const char *elem)
{
    const MIF *i = wm_gen(def, elem); WO *o;
    if (!i || (o = wo_make(NULL, i)) == NULL) return NULL;
    if (!vmake(o, i)) { wo_rel(o); return NULL; }
    return o;
}
WO *wv_newi(const MIF *i) { WO *o = wo_make(NULL, i); if (!o) return NULL; if (!vmake(o, i)) { wo_rel(o); return NULL; } return o; }
void (*wv_fin(void))(WO *) { return vfin; }
WO *wv_new(const char *elem) { return vnew(WFC "IVector`1", elem); }
WO *wv_view(const char *elem) { return vnew(WFC "IVectorView`1", elem); }
HRESULT wv_init(WO *o)
{
    const MCL *c; const WORD *l; int k;
    for (c = o->c; c; c = c->base == 0xFFFF ? NULL : wm_cl + c->base) for (l = (const WORD *)(wm_ls + c->ifs), k = 0; k < c->nif; k++) {
        const MIF *i = wm_if + l[2 * k];
        if (i->kind == 3 && (!strcmp(NM(wm_if[i->def].name), WFC "IVector`1") || !strcmp(NM(wm_if[i->def].name), WFC "IVectorView`1"))) return vmake(o, i) ? S_OK : E_OUTOFMEMORY;
    }
    return E_FAIL;
}
DWORD wv_n(WO *o) { WVEC *v = wv_of(o); return v ? v->n : 0; }
void *wv_at(WO *o, DWORD i) { WVEC *v = wv_of(o); return v && i < v->n ? v->z == 4 ? *(void **)(v->b + i * 4) : (void *)(v->b + i * v->z) : NULL; }
static HRESULT insert(WO *o, WVEC *v, DWORD at, const void *item)
{
    if (at > v->n) return WE_BOUNDS;
    if (!room(v, v->n + 1)) return E_OUTOFMEMORY;
    memmove(v->b + (at + 1) * v->z, v->b + at * v->z, (v->n - at) * v->z); take(&v->t, v->b + at * v->z, item); v->n++; v->stamp++;
    note(o, 1, at);
    return S_OK;
}
int wv_add(WO *o, const void *item) { WVEC *v = wv_of(o); return v && SUCCEEDED(insert(o, v, v->n, item)); }
static HRESULT removeat(WO *o, WVEC *v, DWORD at)
{
    BYTE old[64];
    if (at >= v->n) return WE_BOUNDS;
    memcpy(old, v->b + at * v->z, v->z); memmove(v->b + at * v->z, v->b + (at + 1) * v->z, (v->n - at - 1) * v->z); v->n--; v->stamp++;
    note(o, 2, at); leave(&v->t, old);
    return S_OK;
}
void wv_del(WO *o, DWORD i) { WVEC *v = wv_of(o); if (v) removeat(o, v, i); }
void wv_clear(WO *o) { WVEC *v = wv_of(o); if (v) { vclear(v); note(o, 0, 0); } }

#define RAW(name) static HRESULT WINAPI name(const WTH *h, DWORD *a)
#define VEC WVEC *v = wv_of(SELF); if (!v) return E_FAIL
RAW(v_getat) { VEC; (void)h; if (!a[2]) return E_POINTER; if (a[1] >= v->n) { memset((void *)a[2], 0, v->z); return WE_BOUNDS; } take(&v->t, (void *)a[2], v->b + a[1] * v->z); return S_OK; }
RAW(v_size) { VEC; (void)h; if (!a[1]) return E_POINTER; *(DWORD *)a[1] = v->n; return S_OK; }
RAW(v_view)
{
    WO *w; const MIF *i = wm_sib(h->inst, WFC "IVectorView`1", 0, 1); WVEC *v;
    if (!a[1]) return E_POINTER;
    *(void **)a[1] = NULL;
    if (!i || (w = wo_make(NULL, i)) == NULL) return E_OUTOFMEMORY;
    if (!vmake(w, i)) { wo_rel(w); return E_OUTOFMEMORY; }
    v = (WVEC *)w->d; v->of = SELF; wo_ref(v->of);
    return wo_out(w, (void *)a[1]);
}
RAW(v_index)
{
    DWORD i, *pi, k = 1 + (((WVEC *)SELF->d)->z + 3) / 4; BYTE *found; VEC; (void)h;
    pi = (DWORD *)a[k]; found = (BYTE *)a[k + 1]; if (!pi || !found) return E_POINTER;
    *pi = 0; *found = 0;
    for (i = 0; i < v->n; i++) if (alike(&v->t, v->b + i * v->z, a + 1)) { *pi = i; *found = 1; break; }
    return S_OK;
}
RAW(v_setat) { BYTE old[64]; VEC; (void)h; if (a[1] >= v->n) return WE_BOUNDS; memcpy(old, v->b + a[1] * v->z, v->z); take(&v->t, v->b + a[1] * v->z, a + 2); v->stamp++; note(SELF, 3, a[1]); leave(&v->t, old); return S_OK; }
RAW(v_insert) { VEC; (void)h; return insert(SELF, v, a[1], a + 2); }
RAW(v_remove) { VEC; (void)h; return removeat(SELF, v, a[1]); }
RAW(v_append) { VEC; (void)h; return insert(SELF, v, v->n, a + 1); }
RAW(v_pop) { VEC; (void)h; return v->n ? removeat(SELF, v, v->n - 1) : WE_BOUNDS; }
RAW(v_clear) { (void)h; wv_clear(SELF); return S_OK; }
RAW(v_many)
{
    DWORD i, n = a[2]; BYTE *d = (BYTE *)a[3]; VEC; (void)h;
    if (!a[4]) return E_POINTER;
    *(DWORD *)a[4] = 0; if (a[1] > v->n) return WE_BOUNDS;
    for (i = 0; i < n && a[1] + i < v->n; i++) take(&v->t, d + i * v->z, v->b + (a[1] + i) * v->z);
    *(DWORD *)a[4] = i;
    return S_OK;
}
RAW(v_replace)
{
    DWORD i; BYTE *s = (BYTE *)a[2]; WVEC n; VEC; (void)h;
    n = *v; n.b = NULL; n.n = n.cap = 0; if (!room(&n, a[1] ? a[1] : 1)) return E_OUTOFMEMORY;
    for (i = 0; i < a[1]; i++) take(&v->t, n.b + i * v->z, s + i * v->z);
    vclear(v); v->b = n.b; v->cap = n.cap; v->n = a[1]; note(SELF, 0, 0);
    return S_OK;
}
/* going through one: an object with the vector and a place in it */
typedef struct { WO *of; DWORD at, stamp; const MIF *pair; } ITR;
static void ifin(WO *o) { ITR *i = (ITR *)o->d; if (i) { wo_rel(i->of); wrt_free(i); } }
typedef struct { WVEC k, v; void *lz; int quiet; } WMP;       /* lz: what is not made yet of a compiled dictionary */
static int is_map(WO *o); static WO *pair(const MIF *p, WMP *m, DWORD i); static WMP *map_of(WO *o);
RAW(v_first)
{
    ITR *t; WO *o; const MIF *i = wm_sib(h->inst, WFC "IIterator`1", 0, 1);
    if (!a[1]) return E_POINTER;
    *(void **)a[1] = NULL;
    if (!i || (o = wo_make(NULL, i)) == NULL) return E_OUTOFMEMORY;
    if ((t = (ITR *)wrt_alloc(sizeof *t)) == NULL) { wo_rel(o); return E_OUTOFMEMORY; }
    if (is_map(SELF)) { WMP *m = map_of(SELF); if (m && m->lz) xb_lz_all(m->lz); }
    t->of = SELF; wo_ref(t->of); t->stamp = is_map(t->of) ? ((WMP *)t->of->d)->k.stamp : wv_of(t->of) ? wv_of(t->of)->stamp : 0;
    if (is_map(t->of)) { WORD ty = wm_argtype(i, 0).type; t->pair = wm_ty[ty].num != 0xFFFF ? wm_if + wm_ty[ty].num : NULL; }
    o->d = t; o->fin = ifin;
    return wo_out(o, (void *)a[1]);
}
static DWORD it_n(const ITR *t) { return is_map(t->of) ? ((WMP *)t->of->d)->k.n : wv_n(t->of); }
static HRESULT it_get(ITR *t, DWORD at, void *out)
{
    WVEC *v; if (is_map(t->of)) { WMP *m = (WMP *)t->of->d; WO *p = t->pair ? pair(t->pair, m, at) : NULL; return wo_out(p, out); }
    v = wv_of(t->of); take(&v->t, out, v->b + at * v->z);
    return S_OK;
}
RAW(i_cur) { ITR *t = (ITR *)SELF->d; (void)h; if (!a[1]) return E_POINTER; if (t->at >= it_n(t)) { WT q = wm_argtype(h->inst, 0); memset((void *)a[1], 0, q.size); return WE_BOUNDS; } return it_get(t, t->at, (void *)a[1]); }
RAW(i_has) { ITR *t = (ITR *)SELF->d; (void)h; if (!a[1]) return E_POINTER; *(BYTE *)a[1] = (BYTE)(t->at < it_n(t)); return S_OK; }
RAW(i_next)
{
    ITR *t = (ITR *)SELF->d; DWORD s = is_map(t->of) ? ((WMP *)t->of->d)->k.stamp : wv_of(t->of) ? wv_of(t->of)->stamp : 0; (void)h;
    if (!a[1]) return E_POINTER;
    *(BYTE *)a[1] = 0; if (s != t->stamp) return WE_CHANGED;  /* it was changed meanwhile */
    if (t->at < it_n(t)) t->at++;
    *(BYTE *)a[1] = (BYTE)(t->at < it_n(t));
    return S_OK;
}
RAW(i_many) { ITR *t = (ITR *)SELF->d; DWORD i, n = it_n(t); WT q = wm_argtype(h->inst, 0); HRESULT hr; if (!a[3]) return E_POINTER; *(DWORD *)a[3] = 0; for (i = 0; i < a[1] && t->at < n; i++, t->at++) if (FAILED(hr = it_get(t, t->at, (BYTE *)a[2] + i * q.size))) return hr; *(DWORD *)a[3] = i; return S_OK; }

static const WM M_vec[] = { { "GetAt", (void *)v_getat }, { "get_Size", (void *)v_size }, { "GetView", (void *)v_view }, { "IndexOf", (void *)v_index }, { "SetAt", (void *)v_setat }, { "InsertAt", (void *)v_insert }, { "RemoveAt", (void *)v_remove },
    { "Append", (void *)v_append }, { "RemoveAtEnd", (void *)v_pop }, { "Clear", (void *)v_clear }, { "GetMany", (void *)v_many }, { "ReplaceAll", (void *)v_replace }, { NULL, NULL } };
static const WM M_itr[] = { { "get_Current", (void *)i_cur }, { "get_HasCurrent", (void *)i_has }, { "MoveNext", (void *)i_next }, { "GetMany", (void *)i_many }, { NULL, NULL } };
static const WM M_itb[] = { { "First", (void *)v_first }, { NULL, NULL } };

/* ---- maps --------------------------------------------------------------------------------- */
static void mfin(WO *o) { WMP *m = (WMP *)o->d; if (!m) return; if (m->lz) { void *z = m->lz; m->lz = NULL; xb_lz_free(z); } if (m->k.of) wo_rel(m->k.of); else { vclear(&m->k); vclear(&m->v); } wrt_free(m); o->d = NULL; }
static int is_map(WO *o) { return o && o->fin == mfin; }
static WMP *map_of(WO *o) { WMP *m = is_map(o) ? (WMP *)o->d : NULL; return m && m->k.of ? (WMP *)m->k.of->d : m; }
static int mmake(WO *o, const MIF *i)
{
    WMP *m = (WMP *)wrt_alloc(sizeof *m);
    if (!m) return 0;
    m->k.t = wm_argtype(i, 0); m->v.t = wm_argtype(i, 1); m->k.z = m->k.t.size; m->v.z = m->v.t.size; o->ty[0] = m->k.t; o->ty[1] = m->v.t; o->d = m; o->fin = mfin;
    return 1;
}
WO *wmap_new(const char *k, const char *v, int kind)
{
    const MIF *i = wm_gen2(kind == 1 ? WFC "IObservableMap`2" : kind == 2 ? WFC "IMapView`2" : WFC "IMap`2", k, v), *p; WO *o;
    if (!i || (o = wo_make(NULL, i)) == NULL) return NULL;
    if (kind == 1 && (p = wm_sib(i, WFC "IMap`2", 0, 2)) != NULL) o->xi[o->nxi++] = p;
    if ((p = wm_sib(i, WFC "IKeyValuePair`2", 0, 2)) != NULL && (p = wm_over(p, WFC "IIterable`1")) != NULL) o->xi[o->nxi++] = p;
    if (!mmake(o, i)) { wo_rel(o); return NULL; }
    return o;
}
WO *wmap_newi(const MIF *i)
{
    WO *o = wo_make(NULL, i); const MIF *p; if (!o) return NULL;
    if ((p = wm_sib(i, WFC "IKeyValuePair`2", 0, 2)) != NULL && (p = wm_over(p, WFC "IIterable`1")) != NULL) o->xi[o->nxi++] = p;
    if (!mmake(o, i)) { wo_rel(o); return NULL; }
    return o;
}
HRESULT xa_miss(WO *o, const void *key, void **out);          /* wrtxaml.c: a dictionary of resources looks further */
HRESULT wmap_init(WO *o)
{
    const MCL *c; const WORD *l; int k;
    for (c = o->c; c; c = c->base == 0xFFFF ? NULL : wm_cl + c->base) for (l = (const WORD *)(wm_ls + c->ifs), k = 0; k < c->nif; k++) {
        const MIF *i = wm_if + l[2 * k];
        if (i->kind == 3 && (!strcmp(NM(wm_if[i->def].name), WFC "IMap`2") || !strcmp(NM(wm_if[i->def].name), WFC "IMapView`2"))) return mmake(o, i) ? S_OK : E_OUTOFMEMORY;
    }
    return E_FAIL;
}
static long mfind(const WMP *m, const void *key) { DWORD i; for (i = 0; i < m->k.n; i++) if (alike(&m->k.t, m->k.b + i * m->k.z, key)) return (long)i; return -1; }
static long mseek(WMP *m, const void *key) { long i = mfind(m, key); if (i < 0 && m->lz) { xb_lz_get(m->lz, key); i = mfind(m, key); } return i; }
void **wmap_lazy(WO *o, int **quiet) { WMP *m = is_map(o) ? (WMP *)o->d : NULL; if (!m || m->k.of || m->k.z != 4 || m->k.t.type == NOCASE) return NULL; *quiet = &m->quiet; return &m->lz; }
void *wmap_find(WO *o, const void *key) { WMP *m = map_of(o); long i = m ? mseek(m, key) : -1; return i < 0 ? NULL : (void *)(m->v.b + i * m->v.z); }
static void mnote(WO *o, int what, const void *key)
{
    WO *e; WMP *m = (WMP *)o->d; const MIF *i; int k; if (m->quiet) return;
    if (m->k.changed) m->k.changed(o, what, 0);
    if (!wrt_has(o, "MapChanged")) return;
    for (i = NULL, k = 0; k < o->nxi && !i; k++) if (o->xi[k]->na == 2) i = wm_sib(o->xi[k], WFC "IMapChangedEventArgs`1", 0, 1);
    if (!i && o->c) { i = wm_gen(WFC "IMapChangedEventArgs`1", "String"); }
    if (!i || (e = wo_make(NULL, i)) == NULL) return;
    e->bag = 1; wrt_put(e, "CollectionChange", 'i', &what, 4); if (key) wrt_put(e, "Key", m->k.t.code, key, m->k.z);
    wrt_fire_own(o, "MapChanged", wo_def(e)); wo_rel(e);
}
static HRESULT minsert(WO *o, WMP *m, const void *key, const void *val, BYTE *replaced)
{
    long i = mfind(m, key); BYTE old[64];
    if (replaced) *replaced = (BYTE)(i >= 0);
    if (i >= 0) { memcpy(old, m->v.b + i * m->v.z, m->v.z); take(&m->v.t, m->v.b + i * m->v.z, val); leave(&m->v.t, old); mnote(o, 3, key); return S_OK; }
    if (!room(&m->k, m->k.n + 1) || !room(&m->v, m->v.n + 1)) return E_OUTOFMEMORY;
    take(&m->k.t, m->k.b + m->k.n * m->k.z, key); take(&m->v.t, m->v.b + m->v.n * m->v.z, val); m->k.n++; m->v.n++; m->k.stamp++; mnote(o, 1, key);
    return S_OK;
}
int wmap_put(WO *o, const void *key, const void *val) { WMP *m = map_of(o); return m && SUCCEEDED(minsert(o, m, key, val, NULL)); }
void wmap_nocase(WO *o) { WMP *m = map_of(o); if (m) m->k.t.type = NOCASE; }
int wmap_at(WO *o, DWORD i, HS *k, HS *v) { WMP *m = map_of(o); if (!m || i >= m->k.n) return 0; *k = ((HS *)m->k.b)[i]; *v = ((HS *)m->v.b)[i]; return 1; }        /* the i-th pair of texts; no references */
static WO *pair(const MIF *p, WMP *m, DWORD i)
{
    WO *o = wo_make(NULL, p); if (!o) return NULL;
    o->bag = 1; wrt_put(o, "Key", m->k.t.code, m->k.b + i * m->k.z, m->k.z); wrt_put(o, "Value", m->v.t.code, m->v.b + i * m->v.z, m->v.z);
    return o;
}
#define MAP WMP *m = map_of(SELF); if (!m) return E_FAIL; (void)h
#define KW (1 + (((WMP *)SELF->d)->k.z + 3) / 4)
/* (a setting that has never been stored: nothing, and no error - programs ask for null) */
RAW(m_lookup) { long i; DWORD *o = (DWORD *)a[KW]; MAP; if (!o) return E_POINTER; i = mseek(m, a + 1); if (i < 0) { memset(o, 0, m->v.z); if (SELF->c && !strncmp(NM(SELF->c->name), "Windows.Storage.ApplicationData", 31)) return S_OK; return xa_miss(SELF, a + 1, (void **)o); } take(&m->v.t, o, m->v.b + i * m->v.z); return S_OK; }
RAW(m_size) { MAP; if (!a[1]) return E_POINTER; if (m->lz) xb_lz_all(m->lz); *(DWORD *)a[1] = m->k.n; return S_OK; }
RAW(m_has) { BYTE *o = (BYTE *)a[KW]; MAP; if (!o) return E_POINTER; *o = (BYTE)(mseek(m, a + 1) >= 0 || SUCCEEDED(xa_miss(SELF, a + 1, NULL))); return S_OK; }
RAW(m_insert) { DWORD k = KW; MAP; if (m->lz) xb_lz_drop(m->lz, a + 1); return minsert(SELF, m, a + 1, a + k, (BYTE *)a[k + (m->v.z + 3) / 4]); }
static HRESULT mremove(WO *o, WMP *m, const void *key)
{
    BYTE k[64], v[64]; long i = mseek(m, key); if (i < 0) return WE_BOUNDS;
    memcpy(k, m->k.b + i * m->k.z, m->k.z); memcpy(v, m->v.b + i * m->v.z, m->v.z); m->k.n--; m->v.n--; m->k.stamp++;
    memmove(m->k.b + i * m->k.z, m->k.b + (i + 1) * m->k.z, (m->k.n - i) * m->k.z); memmove(m->v.b + i * m->v.z, m->v.b + (i + 1) * m->v.z, (m->v.n - i) * m->v.z);
    mnote(o, 2, k); leave(&m->k.t, k); leave(&m->v.t, v);
    return S_OK;
}
void wmap_del(WO *o, const void *key) { WMP *m = map_of(o); if (m) mremove(o, m, key); }
RAW(m_remove) { MAP; return mremove(SELF, m, a + 1); }
RAW(m_clear) { MAP; if (m->lz) { void *z = m->lz; m->lz = NULL; xb_lz_free(z); } vclear(&m->k); vclear(&m->v); mnote(SELF, 0, NULL); return S_OK; }
RAW(m_view)
{
    const MIF *i = wm_sib(h->inst, WFC "IMapView`2", 0, 2), *p; WO *o; WMP *m;
    if (!a[1]) return E_POINTER;
    *(void **)a[1] = NULL; if (!i || (o = wo_make(NULL, i)) == NULL) return E_OUTOFMEMORY;
    if ((p = wm_sib(i, WFC "IKeyValuePair`2", 0, 2)) != NULL && (p = wm_over(p, WFC "IIterable`1")) != NULL) o->xi[o->nxi++] = p;
    if (!mmake(o, i)) { wo_rel(o); return E_OUTOFMEMORY; }
    m = map_of(SELF); if (m && m->lz) xb_lz_all(m->lz);
    m = (WMP *)o->d; m->k.of = SELF; wo_ref(SELF);
    return wo_out(o, (void *)a[1]);
}
static const WM M_map[] = { { "Lookup", (void *)m_lookup }, { "get_Size", (void *)m_size }, { "HasKey", (void *)m_has }, { "GetView", (void *)m_view }, { "Insert", (void *)m_insert }, { "Remove", (void *)m_remove }, { "Clear", (void *)m_clear }, { NULL, NULL } };

/* ---- values: PropertyValue, IReference<T> --------------------------------------------------- */
static const struct { const char *n, *ref; BYTE code, size; } PV[] = {
    { "Empty", NULL, 0, 0 }, { "UInt8", "UInt8", 'b', 1 }, { "Int16", "Int16", 'h', 2 }, { "UInt16", "UInt16", 'h', 2 }, { "Int32", "Int32", 'i', 4 }, { "UInt32", "UInt32", 'i', 4 }, { "Int64", "Int64", 'l', 8 }, { "UInt64", "UInt64", 'l', 8 },
    { "Single", "Single", 'f', 4 }, { "Double", "Double", 'd', 8 }, { "Char16", "Char16", 'h', 2 }, { "Boolean", "Boolean", 'b', 1 }, { "String", "String", 's', 4 }, { "Inspectable", NULL, 'o', 4 },
    { "DateTime", "Windows.Foundation.DateTime", 'v', 8 }, { "TimeSpan", "Windows.Foundation.TimeSpan", 'v', 8 }, { "Guid", "Guid", 'g', 16 }, { "Point", "Windows.Foundation.Point", 'v', 8 }, { "Size", "Windows.Foundation.Size", 'v', 8 }, { "Rect", "Windows.Foundation.Rect", 'v', 16 } };
#define NPV (int)(sizeof PV / sizeof PV[0])
typedef struct { int pt; DWORD n; WT t; union { BYTE b[32]; int i; LONGLONG l; float f; double d; HS s; BYTE *a; } v; } BOX;        /* pt | 1024: an array of n */
static void bfin(WO *o) { BOX *b = (BOX *)o->d; DWORD i; if (!b) return; if (b->pt & 1024) { for (i = 0; i < b->n; i++) leave(&b->t, b->v.a + i * b->t.size); wrt_free(b->v.a); } else if (b->pt) leave(&b->t, b->v.b); wrt_free(b); }
static HRESULT box(int pt, const void *v, DWORD n, void *out)
{
    WO *o; BOX *b; static const MIF *ref[20][2]; int k = pt & 1023, ar = (pt & 1024) != 0; DWORD i; const MIF *r = NULL;
    if (k >= NPV) return E_INVALIDARG;
    if (PV[k].ref && (r = ref[k][ar]) == NULL) r = ref[k][ar] = wm_gen(ar ? "Windows.Foundation.IReferenceArray`1" : "Windows.Foundation.IReference`1", PV[k].ref);
    if ((o = wo_make(NULL, wm_iface("Windows.Foundation.IPropertyValue"))) == NULL) return E_OUTOFMEMORY;
    if (r) o->xi[o->nxi++] = r;
    if ((b = (BOX *)wrt_alloc(sizeof *b)) == NULL) { wo_rel(o); return E_OUTOFMEMORY; }
    b->pt = pt; b->t.code = PV[k].code; b->t.size = PV[k].size; o->d = b; o->fin = bfin;
    if (ar) { b->v.a = (BYTE *)wrt_alloc(n * b->t.size); if (!b->v.a) { b->pt = 0; wo_rel(o); return E_OUTOFMEMORY; } b->n = n; for (i = 0; i < n; i++) take(&b->t, b->v.a + i * b->t.size, (const BYTE *)v + i * b->t.size); }
    else if (k) take(&b->t, b->v.b, v);
    return wo_out(o, out);
}
HRESULT wrt_box_t(const WT *t, const MIF *ref, const void *v, void *out)             /* an enumeration or a struct (up to 32 bytes) as IPropertyValue ("other type") and IReference<it> */
{
    WO *o; BOX *b; if (t->size > 32) return E_NOTIMPL; if ((o = wo_make(NULL, wm_iface("Windows.Foundation.IPropertyValue"))) == NULL) return E_OUTOFMEMORY; if (ref) o->xi[o->nxi++] = ref;
    if ((b = (BOX *)wrt_alloc(sizeof *b)) == NULL) { wo_rel(o); return E_OUTOFMEMORY; } b->pt = PT_OTHER; b->t = *t; take(t, b->v.b, v); o->d = b; o->fin = bfin; return wo_out(o, out);
}
int wrt_unbox_t(void *u, const WT *t, void *v)               /* 1: it was one of that type */
{ WO *o = wo_of(u); BOX *b; if (!o || o->fin != bfin || (b = (BOX *)o->d)->pt != PT_OTHER || b->t.type != t->type || b->t.size != t->size) return 0; take(t, v, b->v.b); return 1; }
HRESULT wrt_box(int pt, const void *v, void *out) { return box(pt, v, 0, out); }
int wrt_box_items(void *u, DWORD *n, const BYTE **items) { WO *o = wo_of(u); BOX *b; if (!o || o->fin != bfin || !((b = (BOX *)o->d)->pt & 1024)) return 0; *n = b->n; *items = b->v.a; return 1; }
HRESULT wrt_box_array(int pt, const void *items, DWORD n, void *out) { return box(pt | 1024, items, n, out); }
HRESULT wrt_box_s(HS s, void *out) { return box(PT_STRING, &s, 0, out); }
static int number(const BOX *b, int pt, void *v)             /* one number as another: 1 done, 0 not a number, -1 too big */
{
    double d; int neg = 0;
    switch (b->pt) { case PT_U1: d = b->v.b[0]; break; case PT_I2: d = *(short *)b->v.b; break; case PT_U2: d = *(WORD *)b->v.b; break; case PT_I4: d = b->v.i; break; case PT_U4: d = (DWORD)b->v.i; break; case PT_I8: d = (double)b->v.l; break;
    case PT_U8: d = (double)(LONGLONG)(b->v.l & 0x7FFFFFFFFFFFFFFFI64) + (b->v.l < 0 ? 9223372036854775808.0 : 0); break; case PT_F4: d = b->v.f; break; case PT_F8: d = b->v.d; break; case PT_OTHER: if (b->t.code != 'e') return 0; d = b->v.i; break; default: return 0; }
    neg = d < 0;
    switch (pt) {
    case PT_U1: if (neg || d > 255) return -1; *(BYTE *)v = (BYTE)d; return 1; case PT_I2: if (d < -32768.0 || d > 32767) return -1; *(short *)v = (short)d; return 1; case PT_U2: if (neg || d > 65535) return -1; *(WORD *)v = (WORD)d; return 1;
    case PT_I4: if (d < -2147483648.0 || d > 2147483647.0) return -1; *(int *)v = (int)d; return 1; case PT_U4: if (neg || d > 4294967295.0) return -1; *(DWORD *)v = d > 2147483647.0 ? (DWORD)(d - 2147483648.0) + 0x80000000UL : (DWORD)d; return 1;
    case PT_I8: case PT_U8: if (b->pt == PT_I8 || b->pt == PT_U8) *(LONGLONG *)v = b->v.l; else *(LONGLONG *)v = (LONGLONG)d; return 1; case PT_F4: *(float *)v = (float)d; return 1; case PT_F8: *(double *)v = d; return 1;
    }
    return 0;
}
RAW(p_type) { BOX *b = (BOX *)SELF->d; (void)h; if (!a[1]) return E_POINTER; *(int *)a[1] = b->pt; return S_OK; }
RAW(p_isnum) { BOX *b = (BOX *)SELF->d; (void)h; if (!a[1]) return E_POINTER; *(BYTE *)a[1] = (BYTE)(b->pt >= PT_U1 && b->pt <= PT_F8); return S_OK; }
static int pv_name(const char *n, int *ar) { int k, L; for (k = 0; k < NPV; k++) { L = lstrlenA(PV[k].n); if (!strncmp(n, PV[k].n, L) && (!n[L] || !strcmp(n + L, "Array"))) { *ar = n[L] != 0; return k; } } return -1; }
RAW(p_get)                                                   /* GetInt32, GetStringArray ... */
{
    BOX *b = (BOX *)SELF->d; int ar = 0, k = pv_name(NM(h->m->name) + 3, &ar), r; DWORD i; BYTE *p;
    if (k < 0) return E_NOTIMPL;
    if (ar) {
        if (!a[1] || !a[2]) return E_POINTER;
        *(DWORD *)a[1] = 0; *(void **)a[2] = NULL; if (b->pt != (k | 1024)) return 0x80028CA0L;              /* TYPE_E_TYPEMISMATCH */
        if ((p = (BYTE *)wrt_com(b->n * b->t.size + 1)) == NULL) return E_OUTOFMEMORY;
        for (i = 0; i < b->n; i++) take(&b->t, p + i * b->t.size, b->v.a + i * b->t.size);
        *(DWORD *)a[1] = b->n; *(void **)a[2] = p; return S_OK;
    }
    if (!a[1]) return E_POINTER;
    if (b->pt == k) { take(&b->t, (void *)a[1], b->v.b); return S_OK; }
    memset((void *)a[1], 0, PV[k].size); r = number(b, k, (void *)a[1]);
    return r > 0 ? S_OK : r < 0 ? (HRESULT)0x8002000AL : (HRESULT)0x80028CA0L;          /* DISP_E_OVERFLOW */
}
RAW(r_get)                                                   /* IReference::get_Value, IReferenceArray::get_Value */
{
    BOX *b = (BOX *)SELF->d; (void)h;
    if (SELF->fin != bfin) return WRT_PASS;
    if (b->pt & 1024) { BYTE *p; DWORD i; if (!a[1] || !a[2]) return E_POINTER; if ((p = (BYTE *)wrt_com(b->n * b->t.size + 1)) == NULL) return E_OUTOFMEMORY; for (i = 0; i < b->n; i++) take(&b->t, p + i * b->t.size, b->v.a + i * b->t.size); *(DWORD *)a[1] = b->n; *(void **)a[2] = p; return S_OK; }
    if (!a[1]) return E_POINTER;
    take(&b->t, (void *)a[1], b->v.b);
    return S_OK;
}
RAW(p_make)                                                  /* the statics: CreateInt32 (value, new object) ... */
{
    int ar = 0, k = pv_name(NM(h->m->name) + 6, &ar); void **out = (void **)a[h->nb / 4 - 1];
    if (!out) return E_POINTER;
    *out = NULL; if (k < 0) return E_NOTIMPL;
    if (ar) return box(k | 1024, (void *)a[2], a[1], out);
    if (k == PT_OBJECT) { if ((*out = (void *)a[1]) != NULL) ADDREF(*out); return S_OK; }
    return k ? box(k, a + 1, 0, out) : box(0, NULL, 0, out);
}
static const WM M_pv[] = { { "get_Type", (void *)p_type }, { "get_IsNumericScalar", (void *)p_isnum }, { "*", (void *)p_get }, { NULL, NULL } };
static const WM M_pvs[] = { { "*", (void *)p_make }, { NULL, NULL } };
static const WM M_ref[] = { { "get_Value", (void *)r_get }, { NULL, NULL } };
int wrt_box_kind(void *u)
{
    void *p = NULL; int t = -1; WO *o = wo_of(u);
    if (!u) return -1;
    if (o) return o->fin == bfin ? ((BOX *)o->d)->pt : -1;
    if (FAILED(QI(u, wrt_iid("Windows.Foundation.IPropertyValue"), &p)) || !p) return -1;
    if (FAILED(((HRESULT (WINAPI *)(void *, int *))VT(p)[6])(p, &t))) t = -1;
    RELEASE(p);
    return t;
}
int wrt_unbox(void *u, int pt, void *v)
{
    WO *o = wo_of(u); BOX *b, t; void *p = NULL; int r = 0; static const BYTE slot[] = { 0, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 0, 21, 22, 20, 23, 24, 25 };        /* the methods of IPropertyValue */
    if (!u) return 0;
    if (o) { if (o->fin != bfin) return 0; b = (BOX *)o->d; if (b->pt == pt) { take(&b->t, v, b->v.b); return 1; } return number(b, pt, v) > 0; }
    if (pt < 1 || pt >= NPV || !slot[pt] || FAILED(QI(u, wrt_iid("Windows.Foundation.IPropertyValue"), &p)) || !p) return 0;
    memset(&t, 0, sizeof t);
    if (SUCCEEDED(((HRESULT (WINAPI *)(void *, void *))VT(p)[slot[pt]])(p, t.v.b))) { memcpy(v, t.v.b, PV[pt].size); r = 1; }
    RELEASE(p);
    return r;
}

/* ---- operations that take time ------------------------------------------------------------------- */
typedef struct { int status, called, closed; HRESULT hr; WT t; int has; union { BYTE b[16]; void *p; } v; IUnknown *done, *prog; WAFN fn; void *ctx; HANDLE ev; } ASY;
static LONG g_op;
static void afin(WO *o) { ASY *y = (ASY *)o->d; if (!y) return; if (y->has) { if (y->t.size > 16) wrt_free(y->v.p); else leave(&y->t, y->v.b); } if (y->done) RELEASE(y->done); if (y->prog) RELEASE(y->prog); wrt_free(y); }
/* an operation of a given kind; cls: a class of its own (DataReaderLoadOperation), else NULL */
WO *wa_opx(const MIF *i, const char *cls)
{
    WO *o; ASY *y;
    if (!i || (o = wo_make(cls ? wm_class(cls) : NULL, i)) == NULL) return NULL;
    o->xi[o->nxi++] = wm_iface("Windows.Foundation.IAsyncInfo");
    if ((y = (ASY *)wrt_alloc(sizeof *y)) == NULL) { wo_rel(o); return NULL; }
    if (i->kind == 3 && strcmp(NM(wm_if[i->def].name), "Windows.Foundation.IAsyncActionWithProgress`1")) y->t = wm_argtype(i, 0);
    o->d = y; o->fin = afin; wrt_put_i(o, "Id", (int)rexl_add(&g_op, 1));
    return o;
}
WO *wa_op(const char *result) { return wa_opx(result ? wm_gen("Windows.Foundation.IAsyncOperation`1", result) : wm_iface("Windows.Foundation.IAsyncAction"), NULL); }
static void tell(WO *o, ASY *y)                              /* the handler, once, when there is one and it is over */
{
    IUnknown *h = NULL; int st;
    wrt_lock(); if (y->done && y->status && !y->called) { y->called = 1; h = y->done; ADDREF(h); } st = y->status; wrt_unlock();
    if (!h) return;
    ((HRESULT (WINAPI *)(void *, void *, int))VT(h)[3])(h, wo_def(o), st); RELEASE(h);
}
void wa_done(WO *o, HRESULT hr, const void *r)
{
    ASY *y = (ASY *)o->d;
    wrt_lock();
    if (!y->status) {
        if (SUCCEEDED(hr) && y->t.code && r) { if (y->t.size > 16) { y->v.p = wrt_alloc(y->t.size); if (y->v.p) memcpy(y->v.p, r, y->t.size); } else take(&y->t, y->v.b, r); y->has = 1; }
        y->hr = hr; y->status = SUCCEEDED(hr) ? 1 : hr == (HRESULT)0x800704C7L ? 2 : 3;        /* completed; ERROR_CANCELLED; error */
    }
    wrt_unlock();
    tell(o, y);
}
HRESULT wa_ready(const char *result, HRESULT hr, const void *v, void *out)
{
    WO *o; if (!out) return E_POINTER; *(void **)out = NULL;
    if ((o = wa_op(result)) == NULL) return E_OUTOFMEMORY;
    wa_done(o, hr, v);
    return wo_out(o, out);
}
HRESULT wa_readyx(const MIF *i, const char *cls, HRESULT hr, const void *v, void *out)
{
    WO *o; if (!out) return E_POINTER; *(void **)out = NULL;
    if ((o = wa_opx(i, cls)) == NULL) return E_OUTOFMEMORY;
    wa_done(o, hr, v);
    return wo_out(o, out);
}
static DWORD WINAPI a_thread(LPVOID p) { WO *o = (WO *)p; ASY *y = (ASY *)o->d; y->fn(o, y->ctx); wo_rel(o); return 0; }
void *wa_prog(WO *o) { ASY *y = (ASY *)o->d; IUnknown *p; wrt_lock(); p = y->status ? NULL : y->prog; if (p) ADDREF(p); wrt_unlock(); return p; }
static HRESULT run(WO *o, WAFN fn, void *ctx, void *out)
{
    ASY *y; HANDLE t; DWORD id;
    if (!out) return E_POINTER;
    *(void **)out = NULL; if (!o) return E_OUTOFMEMORY;
    y = (ASY *)o->d; y->fn = fn; y->ctx = ctx; wo_ref(o);
    t = CreateThread(NULL, 0x10000, a_thread, o, 0, &id);
    if (t) CloseHandle(t); else { wo_rel(o); wo_rel(o); return E_OUTOFMEMORY; }
    return wo_out(o, out);
}
HRESULT wa_run(const char *result, WAFN fn, void *ctx, void *out) { return run(wa_op(result), fn, ctx, out); }
HRESULT wa_runx(const MIF *i, const char *cls, WAFN fn, void *ctx, void *out) { return run(wa_opx(i, cls), fn, ctx, out); }
RAW(a_setdone)
{
    WO *o = SELF; ASY *y = (ASY *)o->d; IUnknown *n = (IUnknown *)a[1]; (void)h;
    wrt_lock(); if (y->done) { wrt_unlock(); return 0x80000018L; }                       /* E_ILLEGAL_DELEGATE_ASSIGNMENT: only once */
    if (n) ADDREF(n);
    y->done = n; wrt_unlock(); tell(o, y);
    return S_OK;
}
RAW(a_getdone) { ASY *y = (ASY *)SELF->d; (void)h; if (!a[1]) return E_POINTER; if ((*(IUnknown **)a[1] = y->done) != NULL) ADDREF(y->done); return S_OK; }
RAW(a_setprog) { ASY *y = (ASY *)SELF->d; IUnknown *n = (IUnknown *)a[1]; (void)h; if (n) ADDREF(n); if (y->prog) RELEASE(y->prog); y->prog = n; return S_OK; }
RAW(a_getprog) { ASY *y = (ASY *)SELF->d; (void)h; if (!a[1]) return E_POINTER; if ((*(IUnknown **)a[1] = y->prog) != NULL) ADDREF(y->prog); return S_OK; }
RAW(a_results)
{
    ASY *y = (ASY *)SELF->d; (void)h;
    if (!y->status) return WE_ILLEGAL;
    if (y->t.code && !a[1]) return E_POINTER;
    if (y->t.code) memset((void *)a[1], 0, y->t.size);
    if (y->status != 1) return y->hr;
    if (y->has) { if (y->t.size > 16) memcpy((void *)a[1], y->v.p, y->t.size); else take(&y->t, (void *)a[1], y->v.b); }
    return S_OK;
}
RAW(a_status) { ASY *y = (ASY *)SELF->d; (void)h; if (!a[1]) return E_POINTER; *(int *)a[1] = y->status; return S_OK; }
RAW(a_error) { ASY *y = (ASY *)SELF->d; (void)h; if (!a[1]) return E_POINTER; *(HRESULT *)a[1] = y->status == 3 ? y->hr : S_OK; return S_OK; }
RAW(a_cancel) { ASY *y = (ASY *)SELF->d; (void)h; if (!y->status) wa_done(SELF, 0x800704C7L, NULL); return S_OK; }
RAW(a_close) { (void)h; (void)a; return S_OK; }
static const WM M_asy[] = { { "put_Completed", (void *)a_setdone }, { "get_Completed", (void *)a_getdone }, { "put_Progress", (void *)a_setprog }, { "get_Progress", (void *)a_getprog }, { "GetResults", (void *)a_results }, { NULL, NULL } };
static const WM M_ainf[] = { { "get_Status", (void *)a_status }, { "get_ErrorCode", (void *)a_error }, { "Cancel", (void *)a_cancel }, { "Close", (void *)a_close }, { NULL, NULL } };

const WI wrt_i_coll[] = {
    { WFC "IVector`1", M_vec, 1 }, { WFC "IVectorView`1", M_vec, 1 }, { WFC "IIterable`1", M_itb, 1 }, { WFC "IIterator`1", M_itr, 1 }, { WFC "IMap`2", M_map, 1 }, { WFC "IMapView`2", M_map, 1 },
    { "Windows.Foundation.IPropertyValue", M_pv, 1 }, { "Windows.Foundation.IPropertyValueStatics", M_pvs, 1 }, { "Windows.Foundation.IReference`1", M_ref, 1 }, { "Windows.Foundation.IReferenceArray`1", M_ref, 1 },
    { "Windows.Foundation.IAsyncOperation`1", M_asy, 1 }, { "Windows.Foundation.IAsyncOperationWithProgress`2", M_asy, 1 }, { "Windows.Foundation.IAsyncAction", M_asy, 1 }, { "Windows.Foundation.IAsyncActionWithProgress`1", M_asy, 1 }, { "Windows.Foundation.IAsyncInfo", M_ainf, 1 }, { NULL, NULL, 0 } };
const WC wrt_c_coll[] = { { "Windows.Foundation.Collections.PropertySet", wmap_init, 0 }, { "Windows.Foundation.Collections.ValueSet", wmap_init, 0 }, { "Windows.Foundation.Collections.StringMap", wmap_init, 0 }, { NULL, NULL, 0 } };
