/*
 * wrtobj.c - RetroExtender's Windows Runtime: objects
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Any class of the tables can be made; its interfaces come into being when a
 * program asks for them.  The table of methods of an interface is made once:
 * where a part has a function for a method that function is in it, else a
 * short piece of code that calls wrt_call() with the method's description.
 * With REX_TRACE every call goes through such a piece: it is written down,
 * and the number of bytes the function took from the stack is compared with
 * the tables.
 */
#include "wrt.h"
#include "../common/rexlegacy.h"

static const GUID I_UNK = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID I_INSP = { 0xAF86E2E0, 0xB12D, 0x4C6A, { 0x9C, 0x5A, 0xD7, 0xAA, 0x65, 0x10, 0x1E, 0x90 } };
static const GUID I_AGILE = { 0x94EA2B94, 0xE9CC, 0x49E0, { 0xC0, 0xFF, 0xEE, 0x64, 0xCA, 0x8F, 0x5B, 0x90 } };
static const GUID I_WEAKSRC = { 0x00000038, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID I_WEAK = { 0x00000037, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID I_ACTFAC = { 0x00000035, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static void put(WO *o, const char *key, DWORD hash, BYTE code, const void *v, int size);
static const GUID I_OWN = { 0x52455857, 0x5254, 0x4F42, { 0x4A, 0x45, 0x43, 0x54, 0x20, 0x31, 0x2E, 0x30 } };           /* only here: gives the WO */
#define EQ(a, b) (!memcmp((a), (b), sizeof(GUID)))

/* ---- parameters ------------------------------------------------------------------- */
/* the next one: its code (80h: an out parameter; a, A, r: arrays of *t), 0 at the end */
static int sig_next(const BYTE **pp, const MIF *inst, WT *t)
{
    const BYTE *p = *pp; int c = *p, k; memset(t, 0, sizeof *t);
    if (!c) return 0;
    p++;
    if (c == 'a' || c == 'A' || c == 'r') { t->code = *p++; } else t->code = (BYTE)(c & 0x7F);
    k = t->code;
    if (k == 'T' || k == 'U') {
        if (inst && inst->kind == 3 && k - 'T' < inst->na) {
            const BYTE *a = wm_ls + inst->arg * 4 + 4 * (k - 'T'); t->code = a[0];
            if (a[0] == 'v') { t->size = a[1]; t->type = *(const WORD *)(a + 2); } else t->type = *(const WORD *)(a + 1);
        }
    } else if (k == 'o' || k == 'e') { t->type = *(const WORD *)p; p += 2; } else if (k == 'v') { t->size = *p++; t->type = *(const WORD *)p; p += 2; }
    switch (t->code) { case 'b': t->size = 1; break; case 'h': t->size = 2; break; case 'l': case 'd': t->size = 8; break; case 'g': t->size = 16; break; case 'v': break; default: t->size = 4; }
    *pp = p;
    return c;
}
static int arg_bytes(int c, const WT *t) { return c == 'a' || c == 'A' || c == 'r' ? 8 : c & 0x80 ? 4 : t->size < 4 ? 4 : (t->size + 3) & ~3; }
DWORD wrt_hash(const char *s) { DWORD h = 2166136261UL; for (; *s; s++) h = (h ^ (BYTE)*s) * 16777619UL; return h; }

/* ---- method tables ------------------------------------------------------------------------ */
static void **g_vt;                                          /* by the interface's number: its table, NULL as long as nobody asked */
static BYTE *g_code; static DWORD g_left;
static BYTE *code_room(DWORD n)
{
    BYTE *p;
    if (g_left < n) { DWORD z = n > 0x4000 ? (n + 0xFFF) & ~0xFFFUL : 0x4000; g_code = (BYTE *)VirtualAlloc(NULL, z, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE); g_left = g_code ? z : 0; if (!g_code) return NULL; }
    p = g_code; g_code += n; g_left -= n;
    return p;
}
static HRESULT WINAPI wrt_call(const WTH *h, DWORD *a);
/* nb bytes of arguments to fn; what is left on the stack afterwards goes to *off (0: fn took as much as it should) */
#ifdef __WATCOMC__
static DWORD call_n(void *fn, const DWORD *args, DWORD nb, long *off);
#pragma aux call_n = "push ebx" "push ebp" "mov ebp, esp" "sub esp, ecx" "mov edi, esp" "shr ecx, 2" "cld" "rep movsd" "call eax" "mov ecx, ebp" "sub ecx, esp" "mov esp, ebp" "pop ebp" "pop ebx" "mov [ebx], ecx" parm [eax] [esi] [ecx] [ebx] value [eax] modify exact [eax ecx edx esi edi];
#else
static DWORD call_n(void *fn, const DWORD *args, DWORD nb, long *off)
{ DWORD r; long o; __asm__ __volatile__ ("pushl %%ebp\n\tmovl %%esp, %%ebp\n\tsubl %%ecx, %%esp\n\tmovl %%esp, %%edi\n\tshrl $2, %%ecx\n\tcld\n\trep movsl\n\tcall *%%eax\n\tmovl %%ebp, %%ecx\n\tsubl %%esp, %%ecx\n\tmovl %%ebp, %%esp\n\tpopl %%ebp" : "=a"(r), "=c"(o) : "0"(fn), "S"(args), "1"(nb) : "edx", "edi", "memory", "cc"); *off = o; return r; }
#endif
static HRESULT WINAPI nothing(const WTH *h, DWORD *a) { (void)h; (void)a; return S_OK; }
void *const wrt_nothing = (void *)nothing;

static HRESULT WINAPI f_qi(WF *t, const GUID *iid, void **out); static ULONG WINAPI f_add(WF *t); static ULONG WINAPI f_rel(WF *t);
static HRESULT WINAPI f_iids(WF *t, ULONG *n, GUID **out); static HRESULT WINAPI f_name(WF *t, HS *out); static HRESULT WINAPI f_trust(WF *t, int *out);
static HRESULT WINAPI n_qi(WF *t, const GUID *iid, void **out); static ULONG WINAPI n_add(WF *t); static ULONG WINAPI n_rel(WF *t);
static void *const V_IN[] = { (void *)n_qi, (void *)n_add, (void *)n_rel, (void *)f_iids, (void *)f_name, (void *)f_trust };

/* "Name", "*" for all that are left, or "Name#7": the one with that place in the table of methods, where several have the name */
static int named(const char *w, const char *m, int no)
{
    while (*w && *w == *m) w++, m++;
    if (*w == '#' && !*m) { int n = 0; for (w++; *w; w++) n = n * 10 + *w - '0'; return n == no; }
    return *w == *m || (*w == '*' && !w[1]);
}
static int starts(const char *w, const char *n) { int L = lstrlenA(w); return L > 1 && w[L - 1] == '*' && !strncmp(w, n, L - 1); }
static void find_impl(const char *iface, const char *m, int no, void **fn, BYTE *raw)
{
    int i, k; const WM *w;
    for (i = 0; wrt_ifs[i]; i++) for (k = 0; wrt_ifs[i][k].iface; k++) if (named(wrt_ifs[i][k].iface, iface, -1) || starts(wrt_ifs[i][k].iface, iface))
        for (w = wrt_ifs[i][k].m; w->m; w++) if (named(w->m, m, no)) { *fn = w->f; *raw = (BYTE)wrt_ifs[i][k].raw; return; }
}
static void **make_vt(const MIF *i)
{
    const MIF *d = i->kind == 3 ? wm_if + i->def : i; int n = d->nm, k, base = 6; void **v; WTH *h; BYTE *c; const char *in = NM(d->name);
    v = (void **)wrt_alloc((n + base) * sizeof(void *)); h = (WTH *)wrt_alloc(n * sizeof *h); c = code_room(n * 20 + 4);
    if (!v || !h || !c) return NULL;
    v[0] = (void *)f_qi; v[1] = (void *)f_add; v[2] = (void *)f_rel; v[3] = (void *)f_iids; v[4] = (void *)f_name; v[5] = (void *)f_trust;
    for (k = 0; k < n; k++, h++) {
        const BYTE *s; WT t; int q, nb = 4; const char *mn;
        h->i = d; h->inst = i; h->m = wm_me + d->first + k; h->no = k; mn = NM(h->m->name); s = wm_sig + h->m->sig;
        while ((q = sig_next(&s, i, &t)) != 0) nb += arg_bytes(q, &t);
        h->nb = (WORD)nb; h->key = mn; h->op = 0;
        if (!strncmp(mn, "get_", 4)) h->op = 'g', h->key += 4; else if (!strncmp(mn, "put_", 4)) h->op = 'p', h->key += 4;
        else if (!strncmp(mn, "add_", 4)) h->op = 'a', h->key += 4; else if (!strncmp(mn, "remove_", 7)) h->op = 'r', h->key += 7;
        h->hash = wrt_hash(h->key);
        find_impl(in, mn, k + base, &h->f, &h->raw);
        if (h->f && !h->raw && !wrt_tracing) { v[base + k] = h->f; continue; }
        v[base + k] = c;
        c[0] = 0x8D; c[1] = 0x44; c[2] = 0x24; c[3] = 0x04; c[4] = 0x50; c[5] = 0x68; *(DWORD *)(c + 6) = (DWORD)h; c[10] = 0xE8; *(DWORD *)(c + 11) = (DWORD)(void *)wrt_call - (DWORD)(c + 15); c[15] = 0xC2; *(WORD *)(c + 16) = (WORD)nb;
        c += 20;
    }
    return v;
}
static void *const *vt_of(const MIF *i)
{
    int n = (int)(i - wm_if); void **v;
    wrt_lock();
    if (!g_vt) g_vt = (void **)wrt_alloc(wm_nif * sizeof(void *));
    v = g_vt ? (void **)g_vt[n] : NULL;
    if (g_vt && !v) g_vt[n] = v = make_vt(i);
    wrt_unlock();
    return v;
}

/* ---- making them --------------------------------------------------------------------------- */
int wo_is(WO *o, const char *cls)
{
    const MCL *c = o ? o->c : NULL;
    for (; c; c = c->base == 0xFFFF ? NULL : wm_cl + c->base) if (!strcmp(NM(c->name), cls)) return 1;
    return 0;
}
static HRESULT inits(WO *o, const MCL *c)
{
    int i, k; HRESULT hr;
    if (c->base != 0xFFFF && FAILED(hr = inits(o, wm_cl + c->base))) return hr;
    for (i = 0; wrt_cls[i]; i++) for (k = 0; wrt_cls[i][k].cls; k++) {
        const char *w = wrt_cls[i][k].cls, *n = NM(c->name); int L = lstrlenA(w);
        if (w[L - 1] == '*' ? strncmp(w, n, L - 1) : strcmp(w, n)) continue;
        if (wrt_cls[i][k].bag) o->bag = 1;
        if (wrt_cls[i][k].init && FAILED(hr = wrt_cls[i][k].init(o))) return hr;
    }
    return S_OK;
}
WO *wo_make(const MCL *c, const MIF *extra)
{
    WO *o = (WO *)wrt_alloc(sizeof *o);
    if (!o) return NULL;
    o->ref = 1; o->c = c; o->in.v = V_IN; o->in.o = o;
    if (extra) o->xi[o->nxi++] = extra;
    if (c && FAILED(inits(o, c))) { o->ref = 0; wrt_free(o); return NULL; }
    return o;
}
WO *wo_new(const char *cls)
{
    const MCL *c = wm_class(cls);
    if (!c) { wrt_log("no such class in the tables: %s", cls); return NULL; }
    return wo_make(c, NULL);
}
void wo_ref(WO *o) { if (o->outer) ADDREF(o->outer); else rexl_add(&o->ref, 1); }
typedef struct { void *const *v; LONG ref; WO *o; } WKR;
static void dead(WO *o)
{
    WP *p, *q; WE *e, *g; WF *f, *h;
    if (o->fin) o->fin(o);
    wrt_lock(); if (o->wk) ((WKR *)o->wk)->o = NULL; wrt_unlock();
    for (p = o->p; p; p = q) { q = p->next; if (p->code == 's') hs_del(p->v.s); else if (p->code == 'o' && p->v.u) RELEASE(p->v.u); else if (p->size > 16) wrt_free(p->v.p); wrt_free(p); }
    for (e = o->e; e; e = g) { g = e->next; RELEASE(e->h); wrt_free(e); }
    for (f = o->f; f; f = h) { h = f->next; wrt_free(f); }
    if (o->wk) RELEASE(o->wk);
    wrt_free(o);
}
static ULONG drop(WO *o)
{
    LONG n = rexl_add(&o->ref, -1);
    if (n == 0) { o->ref = 0x40000000; dead(o); }             /* (what dead() calls may take and give back references) */
    return (ULONG)n;
}
void wo_rel(WO *o) { if (!o) return; if (o->outer) RELEASE(o->outer); else drop(o); }
WF *wo_face(WO *o, const MIF *i)
{
    WF *f; void *const *v;
    if (!i) return NULL;
    for (f = o->f; f; f = f->next) if (f->i == i) return f;
    if ((v = vt_of(i)) == NULL) return NULL;
    wrt_lock();
    for (f = o->f; f; f = f->next) if (f->i == i) break;
    if (!f && (f = (WF *)wrt_alloc(sizeof *f)) != NULL) { WF **pp = &o->f; f->v = v; f->o = o; f->i = i; while (*pp) pp = &(*pp)->next; *pp = f; }
    wrt_unlock();
    return f;
}
static const MIF *def_if(WO *o)
{
    if (o->fac) return NULL;
    if (o->nxi && !(o->c && o->c->nif)) return o->xi[0];
    if (o->c && o->c->nif) return wm_if + *(const WORD *)(wm_ls + o->c->ifs);
    return NULL;
}
void *wo_def(WO *o) { const MIF *i = def_if(o); return i ? (void *)wo_face(o, i) : (void *)&o->in; }
HRESULT wo_out(WO *o, void *out)
{
    void *p;
    if (!o) return E_OUTOFMEMORY;
    p = wo_def(o); if (!p) { wo_rel(o); return E_OUTOFMEMORY; }
    *(void **)out = p; return S_OK;
}
HRESULT wo_give(WO *o, void *out) { if (!o) { *(void **)out = NULL; return S_OK; } wo_ref(o); return wo_out(o, out); }

static int has_if(const WO *o, const MIF *i)
{
    const MCL *c; int k, n = (int)(i - wm_if); const WORD *l;
    for (k = 0; k < o->nxi; k++) {
        const MIF *x = o->xi[k]; const char *dn;
        if (x == i) return 1;
        /* a collection can also be gone through */
        if (x->kind == 3 && i->kind == 3 && i->na == 1 && x->na >= 1 && !strcmp(NM(wm_if[i->def].name), "Windows.Foundation.Collections.IIterable`1")) {
            dn = NM(wm_if[x->def].name) + 31;                /* behind "Windows.Foundation.Collections." */
            if ((!strcmp(dn, "IVector`1") || !strcmp(dn, "IVectorView`1") || !strcmp(dn, "IObservableVector`1")) && !memcmp(wm_ls + x->arg * 4, wm_ls + i->arg * 4, 4)) return 1;
        }
    }
    if (!o->c) return 0;
    if (o->fac) { l = (const WORD *)(wm_ls + o->c->facs); for (k = 0; k < o->c->nfac; k++) if (l[2 * k] == n) return l[2 * k + 1]; return 0; }
    for (c = o->c; c; c = c->base == 0xFFFF ? NULL : wm_cl + c->base) { l = (const WORD *)(wm_ls + c->ifs); for (k = 0; k < c->nif; k++) if (l[2 * k] == n) return 1; }
    return 0;
}

/* ---- a reference that does not keep the object ------------------------------------------------- */
static HRESULT WINAPI k_qi(WKR *t, const GUID *r, void **o) { if (!o) return E_POINTER; if (EQ(r, &I_UNK) || EQ(r, &I_WEAK) || EQ(r, &I_AGILE)) { rexl_add(&t->ref, 1); *o = t; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static ULONG WINAPI k_add(WKR *t) { return (ULONG)rexl_add(&t->ref, 1); }
static ULONG WINAPI k_rel(WKR *t) { LONG n = rexl_add(&t->ref, -1); if (!n) wrt_free(t); return (ULONG)n; }
static HRESULT WINAPI k_resolve(WKR *t, const GUID *r, void **out)
{
    WO *o; HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL; wrt_lock(); o = t->o;
    if (o && o->ref > 0 && o->ref < 0x40000000) rexl_add(&o->ref, 1); else o = NULL;
    wrt_unlock();
    if (!o) return S_OK;                                     /* it is gone: NULL and no error */
    hr = o->outer ? QI(o->outer, r, out) : wo_qi(o, r, out); drop(o);        /* an object inside one of the program's: that one is meant */
    return hr;
}
static void *const V_WK[] = { (void *)k_qi, (void *)k_add, (void *)k_rel, (void *)k_resolve };
typedef struct { void *const *v; WO *o; } WKS;               /* IWeakReferenceSource: lives as a property of the object */
static HRESULT WINAPI ks_qi(WKS *t, const GUID *r, void **o) { return wo_qi(t->o, r, o); }
static ULONG WINAPI ks_add(WKS *t) { wo_ref(t->o); return 2; }
static ULONG WINAPI ks_rel(WKS *t) { wo_rel(t->o); return 1; }
static HRESULT WINAPI ks_get(WKS *t, void **out)
{
    WKR *w;
    if (!out) return E_POINTER;
    wrt_lock(); w = (WKR *)t->o->wk;
    if (!w && (w = (WKR *)wrt_alloc(sizeof *w)) != NULL) { w->v = V_WK; w->ref = 1; w->o = t->o; t->o->wk = w; }
    if (w) rexl_add(&w->ref, 1);
    wrt_unlock(); *out = w;
    return w ? S_OK : E_OUTOFMEMORY;
}
void *wo_weak(WO *o) { WKS s; void *w = NULL; s.v = NULL; s.o = o; ks_get(&s, &w); return w; }                        /* for ourselves; ended by wo_weak_end */
WO *wo_weak_get(void *k) { WKR *t = (WKR *)k; WO *o; if (!t) return NULL; wrt_lock(); o = t->o; if (o && o->ref > 0 && o->ref < 0x40000000) rexl_add(&o->ref, 1); else o = NULL; wrt_unlock(); if (o) { wo_ref(o); drop(o); } return o; }          /* with a reference (of the program's object around it, if there is one); NULL: it is gone */
void wo_weak_end(void *k) { if (k) k_rel((WKR *)k); }
static void *const V_WKS[] = { (void *)ks_qi, (void *)ks_add, (void *)ks_rel, (void *)ks_get };

/* ---- interfaces that are not in the tables --------------------------------------------------------- */
HRESULT WINAPI xi_qi(XF *t, const GUID *iid, void **out) { return QI(wo_def(t->o), iid, out); }
ULONG WINAPI xi_add(XF *t) { wo_ref(t->o); return 2; }
ULONG WINAPI xi_rel(XF *t) { wo_rel(t->o); return 1; }
static HRESULT extra(WO *o, const GUID *iid, void **out)
{
    int i, k; WP *p; const MCL *c;
    if (!o->c || o->fac) return E_NOINTERFACE;
    for (i = 0; wrt_xis[i]; i++) for (k = 0; wrt_xis[i][k].cls; k++) {
        const WX *x = &wrt_xis[i][k];
        if (!EQ(iid, &x->iid)) continue;
        for (c = o->c; c; c = c->base == 0xFFFF ? NULL : wm_cl + c->base) if (!strcmp(NM(c->name), x->cls)) break;
        if (!c) continue;
        for (p = o->p; p; p = p->next) if (p->key == x->cls && p->hash == (DWORD)x) break;                /* one for each object, kept with its properties */
        if (!p) { XF f; f.v = x->v; f.o = o; put(o, x->cls, (DWORD)x, 'v', &f, sizeof f); for (p = o->p; p; p = p->next) if (p->key == x->cls && p->hash == (DWORD)x) break; if (!p) return E_OUTOFMEMORY; }
        wo_ref(o); *out = p->v.d;
        return S_OK;
    }
    return E_NOINTERFACE;
}

/* ---- asking for interfaces ------------------------------------------------------------------------- */
HRESULT wo_qi(WO *o, const GUID *iid, void **out)
{
    const MIF *i; WF *f = NULL;
    if (!out) return E_POINTER;
    *out = NULL;
    if (EQ(iid, &I_UNK) || EQ(iid, &I_INSP) || EQ(iid, &I_AGILE)) { if ((*out = wo_def(o)) == NULL) return E_OUTOFMEMORY; wo_ref(o); return S_OK; }
    if (EQ(iid, &I_OWN)) { *out = o; wo_ref(o); return S_OK; }
    if (o->fac && EQ(iid, &I_ACTFAC)) return wrt_factory(o->c, out);          /* asked by one of its statics: the same object to a program */
    if (EQ(iid, &I_WEAKSRC) && !o->fac) {
        WP *p = wrt_prop(o, "*weak"); WKS *s;
        if (!p) { WKS n; n.v = V_WKS; n.o = o; wrt_put(o, "*weak", 'v', &n, sizeof n); p = wrt_prop(o, "*weak"); if (!p) return E_OUTOFMEMORY; }
        s = (WKS *)p->v.d; wo_ref(o); *out = s; return S_OK;
    }
    i = wm_iid(iid);
    if (i && has_if(o, i)) f = wo_face(o, i);
    if (!f && SUCCEEDED(extra(o, iid, out))) return S_OK;
    if (!f) {
        if (wrt_tracing) {
            char b[200]; const GUID *g = iid;
            if (i) wm_ifname(i, b, sizeof b); else wsprintfA(b, "{%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}", g->Data1, g->Data2, g->Data3, g->Data4[0], g->Data4[1], g->Data4[2], g->Data4[3], g->Data4[4], g->Data4[5], g->Data4[6], g->Data4[7]);
            wrt_once(o->c ? NM(o->c->name) : "(an object)", b);
        }
        return E_NOINTERFACE;
    }
    wo_ref(o); *out = f;
    return S_OK;
}
static HRESULT WINAPI f_qi(WF *t, const GUID *iid, void **out) { return t->o->outer ? QI(t->o->outer, iid, out) : wo_qi(t->o, iid, out); }
static ULONG WINAPI f_add(WF *t) { return t->o->outer ? ADDREF(t->o->outer) : (ULONG)rexl_add(&t->o->ref, 1); }
static ULONG WINAPI f_rel(WF *t) { return t->o->outer ? RELEASE(t->o->outer) : drop(t->o); }
static HRESULT WINAPI n_qi(WF *t, const GUID *iid, void **out)
{
    if (!out) return E_POINTER;
    if (EQ(iid, &I_UNK) || EQ(iid, &I_INSP)) { rexl_add(&t->o->ref, 1); *out = t; return S_OK; }
    if (EQ(iid, &I_AGILE)) { *out = NULL; return E_NOINTERFACE; }     /* (the outer object's own affair) */
    return wo_qi(t->o, iid, out);
}
static ULONG WINAPI n_add(WF *t) { return (ULONG)rexl_add(&t->o->ref, 1); }
static ULONG WINAPI n_rel(WF *t) { return drop(t->o); }
static HRESULT WINAPI f_iids(WF *t, ULONG *n, GUID **out)
{
    const MCL *c; int k = 0, pass, m; GUID *g = NULL; const WORD *l;
    if (!n || !out) return E_POINTER;
    *n = 0; *out = NULL;
    for (pass = 0; pass < 2; pass++) {
        for (k = 0; k < t->o->nxi; k++) if (pass) g[k] = t->o->xi[k]->iid;
        if (t->o->fac && t->o->c) { l = (const WORD *)(wm_ls + t->o->c->facs); for (m = 0; m < t->o->c->nfac; m++, k++) if (pass) g[k] = wm_if[l[2 * m]].iid; }
        else for (c = t->o->c; c; c = c->base == 0xFFFF ? NULL : wm_cl + c->base) { l = (const WORD *)(wm_ls + c->ifs); for (m = 0; m < c->nif; m++, k++) if (pass) g[k] = wm_if[l[2 * m]].iid; }
        if (!pass && (g = (GUID *)wrt_com((k + 1) * sizeof(GUID))) == NULL) return E_OUTOFMEMORY;
    }
    *n = (ULONG)k; *out = g;
    return S_OK;
}
static HRESULT WINAPI f_name(WF *t, HS *out)
{
    char b[300]; static LONG in;
    /* the program's class around it says who it is (unless it asks its base itself) */
    if (out && t->o->outer && !t->o->fac && ((void **)*(void **)t)[0] == (void *)f_qi && in < 8) { void *p = NULL; HRESULT hr = E_FAIL; *out = NULL; in++; if (SUCCEEDED(QI(t->o->outer, &I_INSP, &p)) && p) { if (p != (void *)t && ((void **)*(void **)p)[4] != (void *)f_name) hr = ((HRESULT (WINAPI *)(void *, HS *))VT(p)[4])(p, out); RELEASE(p); } in--; if (SUCCEEDED(hr) && *out) return hr; }
    if (!out) return E_POINTER;
    if (t->o->c) { *out = hs_a(NM(t->o->c->name)); return S_OK; }
    if (t->o->nxi) { wm_rtname(t->o->xi[t->o->nxi > 1 && t->o->xi[1]->kind == 3 && !strcmp(NM(t->o->xi[0]->name), "Windows.Foundation.IPropertyValue")], b, sizeof b); *out = hs_a(b); return S_OK; }            /* (a value in a box: IReference<T>) */
    *out = NULL;
    return S_OK;
}
static HRESULT WINAPI f_trust(WF *t, int *out) { (void)t; if (!out) return E_POINTER; *out = 0; return S_OK; }

WO *wo_of(void *p)
{
    void **v;
    if (!p || IsBadReadPtr(p, sizeof(WF))) return NULL;
    v = *(void ***)p;
    return v[0] == (void *)f_qi || v[0] == (void *)n_qi ? ((WF *)p)->o : v[0] == (void *)ks_qi || v[0] == (void *)xi_qi ? ((WKS *)p)->o : NULL;
}
WO *wo_inner(void *p)
{
    WO *o = wo_of(p);
    if (o || !p) return o;
    if (SUCCEEDED(QI(p, &I_OWN, &o)) && o) { wo_rel(o); return o; }
    return NULL;
}
const GUID *wrt_iid(const char *iface) { const MIF *i = wm_iface(iface); return i ? &i->iid : &I_UNK; }
void *wo_over(WO *o, const char *iface)
{
    void *p = NULL; const GUID *g = wrt_iid(iface);
    if (o->outer) { if (SUCCEEDED(QI(o->outer, g, &p))) return p; return NULL; }
    return SUCCEEDED(wo_qi(o, g, &p)) ? p : NULL;
}

/* ---- the object of a class: its factories and statics --------------------------------------------- */
static WO **g_fac;
static WO *fac_of(const MCL *c)
{
    int n = (int)(c - wm_cl); WO *o;
    wrt_lock();
    if (!g_fac) g_fac = (WO **)wrt_alloc(wm_ncl * sizeof(WO *));
    o = g_fac ? g_fac[n] : NULL;
    if (g_fac && !o && (o = (WO *)wrt_alloc(sizeof *o)) != NULL) { o->ref = 1; o->c = c; o->fac = 1; o->in.v = V_IN; o->in.o = o; g_fac[n] = o; }
    wrt_unlock();
    return o;
}
WO *wo_static(const char *cls) { const MCL *c = wm_class(cls); return c ? fac_of(c) : NULL; }
/* IActivationFactory of a class: its only method is ActivateInstance */
typedef struct { void *const *v; WO *o; } AFA;
static HRESULT WINAPI af_qi(AFA *t, const GUID *r, void **o)
{
    if (!o) return E_POINTER;
    if (EQ(r, &I_ACTFAC) || EQ(r, &I_INSP)) { *o = t; return S_OK; }
    return wo_qi(t->o, r, o);
}
static ULONG WINAPI af_ref(AFA *t) { (void)t; return 2; }     /* there is one for each class, as long as the program runs */
static HRESULT WINAPI af_iids(AFA *t, ULONG *n, GUID **g) { return f_iids(&t->o->in, n, g); }
static HRESULT WINAPI af_name(AFA *t, HS *s) { return f_name(&t->o->in, s); }
static HRESULT WINAPI af_trust(AFA *t, int *s) { (void)t; if (!s) return E_POINTER; *s = 0; return S_OK; }
static HRESULT WINAPI af_make(AFA *t, void **out)
{
    const MCL *c = t->o->c; WO *o;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(c->flags & 1)) return E_NOTIMPL;                   /* it has constructors with parameters only */
    if ((o = wo_make(c, NULL)) == NULL) return E_OUTOFMEMORY;
    if (wrt_tracing) wrt_log("new %s", NM(c->name));
    return wo_out(o, out);
}
static void *const V_AF[] = { (void *)af_qi, (void *)af_ref, (void *)af_ref, (void *)af_iids, (void *)af_name, (void *)af_trust, (void *)af_make };
HRESULT wrt_factory(const MCL *c, void **out)
{
    WO *o = fac_of(c); AFA *a;
    if (!o) return E_OUTOFMEMORY;
    wrt_lock();
    if (!o->d && (a = (AFA *)wrt_alloc(sizeof *a)) != NULL) { a->v = V_AF; a->o = o; o->d = a; }
    wrt_unlock();
    *out = o->d;
    return o->d ? S_OK : E_OUTOFMEMORY;
}

/* ---- properties ----------------------------------------------------------------------------------------- */
static WP *prop(WO *o, const char *key, DWORD hash) { WP *p; for (p = o->p; p; p = p->next) if (p->hash == hash && !strcmp(p->key, key)) return p; return NULL; }
WP *wrt_prop(WO *o, const char *key) { return prop(o, key, wrt_hash(key)); }
static void put(WO *o, const char *key, DWORD hash, BYTE code, const void *v, int size)
{
    WP *p, old; int fresh = 0;
    if (code == 's') { HS s = hs_dup(*(HS *)v); wrt_lock(); p = prop(o, key, hash); if (!p) { fresh = 1; p = (WP *)wrt_alloc(sizeof *p); } if (p) { old = *p; p->code = code; p->size = 4; p->src = 0; p->v.s = s; } }
    else {
        void *big = NULL;
        if (code == 'o' && *(IUnknown **)v) ADDREF(*(IUnknown **)v);
        if (size > 16 && (big = wrt_alloc(size)) != NULL) memcpy(big, v, size);
        wrt_lock(); p = prop(o, key, hash); if (!p) { fresh = 1; p = (WP *)wrt_alloc(sizeof *p); }
        if (p) { old = *p; p->code = code; p->size = (BYTE)size; p->src = 0; if (size > 16) p->v.p = big; else memcpy(&p->v, v, size); }
    }
    if (p && fresh) { p->key = key; p->hash = hash; p->next = o->p; o->p = p; }
    wrt_unlock();
    if (p && !fresh) { if (old.code == 's') hs_del(old.v.s); else if (old.code == 'o' && old.v.u) RELEASE(old.v.u); else if (old.size > 16) wrt_free(old.v.p); }
}
void wrt_put(WO *o, const char *key, BYTE code, const void *v, int size) { put(o, key, wrt_hash(key), code, v, size); }
void wrt_put_i(WO *o, const char *key, int v) { wrt_put(o, key, 'i', &v, 4); }
void wrt_put_f(WO *o, const char *key, float v) { wrt_put(o, key, 'f', &v, 4); }
void wrt_put_d(WO *o, const char *key, double v) { wrt_put(o, key, 'd', &v, 8); }
void wrt_put_s(WO *o, const char *key, HS v) { wrt_put(o, key, 's', &v, 4); }
void wrt_put_o(WO *o, const char *key, void *v) { wrt_put(o, key, 'o', &v, 4); }
int wrt_same(WO *o, const char *key, BYTE code, const void *v, int size)              /* it has this value already (numbers, structs, texts): nothing to be told about */
{ WP *p; int r = 0; if (code == 'o') return 0; if ((p = wrt_prop(o, key)) == NULL || p->code != code) return 0; if (code == 's') return hs_same(p->v.s, *(const HS *)v); if (p->size == size) r = !memcmp(size > 16 ? p->v.p : (void *)&p->v, v, size); return r; }
void wrt_put_own(WO *o, const char *key, WO *v) { void *p; if (!v) return; p = wo_def(v); wrt_put(o, key, 'o', &p, 4); wo_rel(v); }
int wrt_get_i(WO *o, const char *key, int def) { WP *p = wrt_prop(o, key); return !p ? def : p->code == 'b' ? (int)*(BYTE *)p->v.d : p->code == 'h' ? (int)*(short *)p->v.d : p->code == 'f' ? (int)p->v.f : p->code == 'd' ? (int)p->v.g : (int)p->v.d[0]; }
double wrt_get_d(WO *o, const char *key, double def) { WP *p = wrt_prop(o, key); return !p ? def : p->code == 'd' ? p->v.g : p->code == 'f' ? (double)p->v.f : (double)(int)p->v.d[0]; }
void *wrt_get_o(WO *o, const char *key) { WP *p = wrt_prop(o, key); return p && p->code == 'o' ? (void *)p->v.u : NULL; }
HS wrt_get_s(WO *o, const char *key) { WP *p = wrt_prop(o, key); return p && p->code == 's' ? p->v.s : NULL; }
int wrt_get(WO *o, const char *key, void *v, int size) { WP *p = wrt_prop(o, key); if (!p || p->size != size) return 0; memcpy(v, size > 16 ? p->v.p : (void *)&p->v, size); return 1; }

/* ---- events ------------------------------------------------------------------------------------------------- */
static LONG g_token;
static WE *next_of(WO *o, const char *ev, DWORD h, LONGLONG after, LONGLONG upto)       /* the handler that was added next after that one, with a reference */
{
    WE *e, *b = NULL;
    for (e = o->e; e; e = e->next) if (e->hash == h && e->id > after && e->id <= upto && (!b || e->id < b->id) && !strcmp(e->key, ev)) b = e;
    return b;
}
void wrt_fire(WO *o, const char *ev, void *sender, void *args)
{
    DWORD h = wrt_hash(ev); LONGLONG at = 0, upto = g_token; WE *e; IUnknown *u; HRESULT hr;          /* (one that is added meanwhile is not told this time) */
    for (;;) {
        wrt_lock(); e = next_of(o, ev, h, at, upto); u = NULL; if (e) { at = e->id; u = e->h; ADDREF(u); } wrt_unlock();
        if (!u) break;
        if (wrt_tracing && strncmp(ev, "Layout", 6) && !strstr(ev, "Pointer")) wrt_log("event %s of %s", ev, o->c ? NM(o->c->name) : "?");
        hr = ((HRESULT (WINAPI *)(void *, void *, void *))VT(u)[3])(u, sender, args);
        if (FAILED(hr) && wrt_tracing) wrt_log("the handler of %s answered %08lX", ev, hr);
        RELEASE(u);
    }
}
void wrt_fire_own(WO *o, const char *ev, void *args) { wrt_fire(o, ev, wo_def(o), args); }
int wrt_has(WO *o, const char *ev) { DWORD h = wrt_hash(ev); int r; wrt_lock(); r = next_of(o, ev, h, 0, 0x7FFFFFFFL) != NULL; wrt_unlock(); return r; }
static HRESULT ev_add(WO *o, const WTH *h, IUnknown *u, LONGLONG *token)
{
    WE *e;
    if (!token) return E_POINTER;
    *token = 0;
    if (!u) return E_INVALIDARG;
    if ((e = (WE *)wrt_alloc(sizeof *e)) == NULL) return E_OUTOFMEMORY;
    ADDREF(u); e->key = h->key; e->hash = h->hash; e->h = u; e->id = rexl_add(&g_token, 1);
    wrt_lock(); e->next = o->e; o->e = e; wrt_unlock();
    *token = e->id;
    return S_OK;
}
LONGLONG wrt_listen(WO *o, const char *ev, void *h) { WTH q; LONGLONG k = 0; memset(&q, 0, sizeof q); q.key = ev; q.hash = wrt_hash(ev); ev_add(o, &q, (IUnknown *)h, &k); return k; }
static HRESULT ev_del(WO *o, const WTH *h, LONGLONG token);
void wrt_unlisten(WO *o, const char *ev, LONGLONG k) { WTH q; memset(&q, 0, sizeof q); q.key = ev; q.hash = wrt_hash(ev); ev_del(o, &q, k); }
static HRESULT ev_del(WO *o, const WTH *h, LONGLONG token)
{
    WE **pp, *e = NULL;
    wrt_lock();
    for (pp = &o->e; *pp; pp = &(*pp)->next) if ((*pp)->id == token && (*pp)->hash == h->hash) { e = *pp; *pp = e->next; break; }
    wrt_unlock();
    if (e) { RELEASE(e->h); wrt_free(e); }
    return S_OK;                                             /* (Windows does not complain about a number it does not know) */
}

/* ---- a call --------------------------------------------------------------------------------------------------- */
static void zero_outs(const WTH *h, DWORD *a)
{
    const BYTE *s = wm_sig + h->m->sig; WT t; int c, k = 1;
    while ((c = sig_next(&s, h->inst, &t)) != 0) {
        if (c & 0x80 && a[k] && !IsBadWritePtr((void *)a[k], t.size)) memset((void *)a[k], 0, t.size);
        if (c == 'r') { if (a[k]) *(DWORD *)a[k] = 0; if (a[k + 1]) *(DWORD *)a[k + 1] = 0; }
        k += arg_bytes(c, &t) / 4;
    }
}
/* the constructor of a class programs build theirs on: (outer object, what it holds of ours, the new object) behind at most a parameter that nobody knows here */
HRESULT wrt_compose(WF *fac, void *out_, void **inner, void *v, WO **made)
{
    WO *f = fac->o, *o; IUnknown *outer = (IUnknown *)out_; void **val = (void **)v;
    if (!val || (outer && !inner)) return E_POINTER;         /* (C++/CX asks without a place for the inner object when there is no outer one) */
    if (inner) *inner = NULL;
    *val = NULL;
    if ((o = wo_make(f->c, NULL)) == NULL) return E_OUTOFMEMORY;
    if (made) *made = o;
    if (wrt_tracing) wrt_log("new %s%s", NM(f->c->name), outer ? ", inside a class of the program's" : "");
    if (!outer) return wo_out(o, val);
    o->outer = outer; *inner = &o->in;                       /* (the one reference is the inner pointer's) */
    *val = wo_def(o); if (!*val) return E_OUTOFMEMORY;
    ADDREF(outer);
    return S_OK;
}
HRESULT wrt_missing(const WTH *h, DWORD *a)
{
    char b[160]; zero_outs(h, a);
    if (wrt_tracing) { wsprintfA(b, "%.90s.%.60s", NM(h->i->name), NM(h->m->name)); wrt_once("not there:", b); }
    return E_NOTIMPL;
}
HRESULT wo_call(WF *f, int slot, const DWORD *args, DWORD nb)
{
    DWORD b[16]; long off = 0;
    if (!f || nb > 60) return E_FAIL;
    b[0] = (DWORD)f; memcpy(b + 1, args, nb);
    return (HRESULT)call_n(f->v[slot], b, nb + 4, &off);
}
int wm_args(const MME *m, const MIF *inst, int k, WT *t) { const BYTE *s = wm_sig + m->sig; int c = 0; for (; k >= 0; k--) if ((c = sig_next(&s, inst, t)) == 0) return 0; return c; }
int wrt_is_tn(const WT *t) { return t->code == 'v' && t->size == 8 && !strcmp(NM(wm_ty[t->type].name), "Windows.UI.Xaml.Interop.TypeName"); }          /* a struct with a text in it: the text is kept and given as one's own */
static HRESULT WINAPI dispatch(const WTH *h, DWORD *a)
{
    WO *o = ((WF *)a[0])->o; WT t; int c; const BYTE *s = wm_sig + h->m->sig; WP *p; char b[160];
    if (h->f && h->raw) { HRESULT hr = ((HRESULT (WINAPI *)(const WTH *, DWORD *))h->f)(h, a); if (hr != WRT_PASS) return hr; }
    if (h->op == 'a') { sig_next(&s, h->inst, &t); return ev_add(o, h, (IUnknown *)a[1], (LONGLONG *)a[2]); }
    if (h->op == 'r') return ev_del(o, h, *(LONGLONG *)(a + 1));
    if (h->op == 'p' && o->bag) {
        c = sig_next(&s, h->inst, &t);
        if (c && c < 0x80 && c != 'a') { int same = o->chg && wrt_same(o, h->key, t.code, a + 1, t.size); if (wrt_is_tn(&t)) { DWORD q[2]; HS was = (p = prop(o, h->key, h->hash)) != NULL && p->size == 8 ? (HS)p->v.d[0] : NULL; q[0] = (DWORD)hs_dup((HS)a[1]); q[1] = a[2]; put(o, h->key, h->hash, 'v', q, 8); hs_del(was); if (o->chg && !same) o->chg(o, h->key); return S_OK; } put(o, h->key, h->hash, t.code, a + 1, t.size); if (o->chg && !same) o->chg(o, h->key); return S_OK; }
    }
    if (h->op == 'g') {
        p = prop(o, h->key, h->hash); c = sig_next(&s, h->inst, &t);
        if (c & 0x80 && (p || o->bag)) {
            if (!a[1]) return E_POINTER;
            if (!p && wrt_default(o, h->key, &t, (void *)a[1])) return S_OK;
            if (!p) { memset((void *)a[1], 0, t.size); wsprintfA(b, "%.60s.%.60s", NM(h->i->name), NM(h->m->name)); wrt_once("never set, given as nothing:", b); return S_OK; }
            if (t.code == 's') { *(HS *)a[1] = hs_dup(p->v.s); return S_OK; }
            if (t.code == 'o') { if ((*(IUnknown **)a[1] = p->v.u) != NULL) ADDREF(p->v.u); return S_OK; }
            if (wrt_is_tn(&t)) { ((DWORD *)a[1])[0] = (DWORD)hs_dup((HS)p->v.d[0]); ((DWORD *)a[1])[1] = p->v.d[1]; return S_OK; }
            if (t.size == 1) { *(BYTE *)a[1] = (BYTE)wrt_get_i(o, h->key, 0); return S_OK; }
            if (t.code == 'd') { *(double *)a[1] = wrt_get_d(o, h->key, 0); return S_OK; }
            if (t.code == 'f') { *(float *)a[1] = (float)wrt_get_d(o, h->key, 0); return S_OK; }
            memcpy((void *)a[1], p->size > 16 ? p->v.p : (void *)&p->v, t.size < p->size || p->size > 16 ? t.size : p->size);
            return S_OK;
        }
    }
    if (o->fac && o->c) {                                    /* a factory: composition without parameters of its own */
        const WORD *l = (const WORD *)(wm_ls + o->c->facs); int k, n = (int)(h->i - wm_if);
        for (k = 0; k < o->c->nfac; k++) if (l[2 * k] == n && l[2 * k + 1] == 4 && h->nb == 16) return wrt_compose((WF *)a[0], (void *)a[1], (void **)a[2], (void *)a[3], NULL);
    }
    return wrt_missing(h, a);
}

/* ---- the same, written down --------------------------------------------------------------------------------------- */
static int show(char *b, int c, const WT *t, const DWORD *v)
{
    char s[80]; WO *o;
    switch (t->code) {
    case 's': hs_to_a(*(HS *)v, s, 60); return wsprintfA(b, "\"%s\"", s);
    case 'b': return wsprintfA(b, "%u", *(BYTE *)v);
    case 'h': return wsprintfA(b, "%u", *(WORD *)v);
    case 'f': { double d = *(float *)v; return wsprintfA(b, "%s%ld.%02ld", d < 0 ? "-" : "", (long)(d < 0 ? -d : d), (long)((d < 0 ? -d : d) * 100) % 100); }
    case 'd': { double d = *(double *)v; if (d > 2e7 || d < -2e7 || d != d) return wsprintfA(b, "(double %08lX%08lX)", v[1], v[0]); return wsprintfA(b, "%s%ld.%02ld", d < 0 ? "-" : "", (long)(d < 0 ? -d : d), (long)((d < 0 ? -d : d) * 100) % 100); }
    case 'l': return v[1] ? wsprintfA(b, "%lX:%08lX", v[1], v[0]) : wsprintfA(b, "%lu", v[0]);
    case 'o': if (!*v) return wsprintfA(b, "NULL"); o = wo_of((void *)*v); return o && o->c ? wsprintfA(b, "%.80s(%08lX)", NM(o->c->name), (DWORD)o) : wsprintfA(b, "%08lX", *v);
    case 'v': if (t->size == 16) { const float *f = (const float *)v; return wsprintfA(b, "{%ld, %ld, %ld, %ld}", (long)f[0], (long)f[1], (long)f[2], (long)f[3]); } return wsprintfA(b, "{%08lX %08lX}", v[0], t->size > 4 ? v[1] : 0);
    case 'g': return wsprintfA(b, "{%08lX...}", v[0]);
    default: (void)c; return wsprintfA(b, "%ld", *v);
    }
}
static HRESULT WINAPI wrt_call(const WTH *h, DWORD *a)
{
    HRESULT hr; long off = 0; char b[1200]; int n, k, c; const BYTE *s; WT t; static LONG depth;
    if (!wrt_tracing) return dispatch(h, a);
    n = wsprintfA(b, "%.90s.%.60s(", NM(h->i->name), NM(h->m->name)); s = wm_sig + h->m->sig; k = 1;
    while ((c = sig_next(&s, h->inst, &t)) != 0 && n < 700) { if (k > 1) { b[n++] = ','; b[n++] = ' '; } if (c == 'a' || c == 'A' || c == 'r') n += wsprintfA(b + n, "[%ld]", a[k]); else if (c & 0x80) b[n++] = '*'; else n += show(b + n, c, &t, a + k); k += arg_bytes(c, &t) / 4; }
    b[n++] = ')'; b[n] = 0;
    if (h->op == 'a' || (h->f && h->op != 'g')) wrt_log("%s ...", b);    /* (a long call: first that it began) */
    rexl_add(&depth, 1);
    if (h->f && !h->raw) hr = (HRESULT)call_n(h->f, a, h->nb, &off); else hr = dispatch(h, a);
    rexl_add(&depth, -1);
    if (off) wrt_log("ERR %s.%s: takes %ld bytes less from the stack than the tables say (%d)", NM(h->i->name), NM(h->m->name), off, h->nb);
    n += wsprintfA(b + n, " = %08lX", hr); s = wm_sig + h->m->sig; k = 1;
    if (SUCCEEDED(hr)) while ((c = sig_next(&s, h->inst, &t)) != 0 && n < 1000) { if (c & 0x80 && a[k]) { b[n++] = ' '; n += show(b + n, c, &t, (DWORD *)a[k]); } k += arg_bytes(c, &t) / 4; }
    wrt_log("%s", b);
    return hr;
}
