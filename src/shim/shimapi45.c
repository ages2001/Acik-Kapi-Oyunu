/*
 * shimapi45.c - RetroExtender shim: the Media Foundation platform objects
 *               where the system has no Media Foundation (before Vista)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Media Foundation is Windows Vista.  Programs that use it for hardware
 * decoding or capture start the platform first and then look for transforms
 * and devices: Chromium logs "Failed to start Media Foundation" when
 * MFStartup fails.  REXSHIM gives the platform itself - what a Windows
 * without any codec, transform or capture device installed would have:
 *
 *   MFStartup / MFShutdown        reference counted; MF_E_BAD_STARTUP_VERSION
 *                                 for a version newer than Windows 10's
 *   MFCreateAttributes            IMFAttributes: the whole attribute store
 *                                 (UINT32, UINT64, double, GUID, string, blob,
 *                                 IUnknown; compare, copy, lock, by index)
 *   MFCreateMediaType             IMFMediaType on the same store (major type,
 *                                 compressed, IsEqual, representations
 *                                 unsupported)
 *   MFCreateMemoryBuffer,         IMFMediaBuffer over heap memory (alignment
 *   MFCreateAlignedMemoryBuffer   as asked)
 *   MFCreateSample                IMFSample: attributes, flags, time,
 *                                 duration, buffers, contiguous copy
 *   MFInitMediaTypeFromWaveFormatEx, MFCreateWaveFormatExFromMFMediaType
 *                                 the audio attributes <-> WAVEFORMATEX(TENSIBLE)
 *   MFTEnumEx                     S_OK, no transforms registered
 *   MFEnumDeviceSources           S_OK, no capture devices (the type
 *                                 attribute is checked as Windows does)
 *
 * The rest (DXGI device manager, media sessions, source readers) stays
 * E_NOTIMPL in shimapi37.c: those need Direct3D 11 or real codecs.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI
LPVOID WINAPI rex_CoTaskMemAlloc(SIZE_T n);                    /* shimapi11.c */
void WINAPI rex_CoTaskMemFree(LPVOID p);

#define M45_OK         ((HRESULT)0)
#define M45_FALSE      ((HRESULT)1)
#define M45_NOIFACE    ((HRESULT)0x80004002L)
#define M45_POINTER    ((HRESULT)0x80004003L)
#define M45_INVALID    ((HRESULT)0x80070057L)
#define M45_OOM        ((HRESULT)0x8007000EL)
#define M45_NOTIMPL    ((HRESULT)0x80004001L)
#define M45_SMALL      ((HRESULT)0x8007007AL)                   /* E_NOT_SUFFICIENT_BUFFER */
#define M45_NOTFOUND   ((HRESULT)0xC00D36E6L)                   /* MF_E_ATTRIBUTENOTFOUND */
#define M45_TYPE       ((HRESULT)0xC00D36B4L)                   /* MF_E_INVALIDTYPE */
#define M45_INDEX      ((HRESULT)0xC00D36BDL)                   /* MF_E_INVALIDINDEX */
#define M45_BUFSMALL   ((HRESULT)0xC00D36B1L)                   /* MF_E_BUFFERTOOSMALL */
#define M45_VERSION    ((HRESULT)0xC00D36E3L)                   /* MF_E_BAD_STARTUP_VERSION */
#define M45_NOSAMPLETS ((HRESULT)0xC00D36C9L)                   /* MF_E_NO_SAMPLE_TIMESTAMP */
#define M45_NOSAMPLEDUR ((HRESULT)0xC00D36CAL)                  /* MF_E_NO_SAMPLE_DURATION */
#define M45_FORMAT     ((HRESULT)0xC00D36C4L)                   /* MF_E_INVALIDMEDIATYPE */
#define M45_NOTINIT    ((HRESULT)0xC00D36B0L)                   /* MF_E_NOT_INITIALIZED: unused */

typedef ULONG (WINAPI *P_REF45)(void *);
typedef HRESULT (WINAPI *P_QI45)(void *, const GUID *, void **);
static ULONG addref45(void *u) { return (*(P_REF45 *)((*(void ***)u) + 1))(u); }
static ULONG rel45(void *u) { return (*(P_REF45 *)((*(void ***)u) + 2))(u); }
static HRESULT qi45(void *u, const GUID *iid, void **o) { return (*(P_QI45 *)(*(void ***)u))(u, iid, o); }
static int geq45(const GUID *a, const GUID *b) { return a && b && memcmp(a, b, sizeof(GUID)) == 0; }
#define G45(n, a, b, c, d0, d1, d2, d3, d4, d5, d6, d7) static const GUID n = { a, b, c, { d0, d1, d2, d3, d4, d5, d6, d7 } }
G45(IID_Unk45,  0x00000000, 0x0000, 0x0000, 0xC0,0,0,0,0,0,0,0x46);
G45(IID_Attr45, 0x2cd2d921, 0xc447, 0x44a7, 0xa1,0x3c,0x4a,0xda,0xbf,0xc2,0x47,0xe3);
G45(IID_MT45,   0x44ae0fa8, 0xea31, 0x4109, 0x8d,0x2e,0x4c,0xae,0x49,0x97,0xc5,0x55);
G45(IID_Samp45, 0xc40a00f2, 0xb93a, 0x4d80, 0xae,0x8c,0x5a,0x1c,0x63,0x4f,0x58,0xe4);
G45(IID_Buf45,  0x045fa593, 0x8799, 0x42b8, 0xbc,0x8d,0x89,0x68,0xc6,0x45,0x35,0x07);
G45(MT_MAJOR45, 0x48eba18e, 0xf8c9, 0x4687, 0xbf,0x11,0x0a,0x74,0xc9,0xf9,0x6a,0x8f);
G45(MT_SUB45,   0xf7e34c9a, 0x42e8, 0x4714, 0xb7,0x4b,0xcb,0x29,0xd7,0x2c,0x35,0xe5);
G45(MT_INDEP45, 0xc9173739, 0x5e56, 0x461c, 0xb7,0x13,0x46,0xfb,0x99,0x5c,0xb9,0x5f);
G45(MT_COMPR45, 0x3afd0cee, 0x18f2, 0x4ba5, 0xa1,0x10,0x8b,0xea,0x50,0x2e,0x1f,0x92);
G45(MT_CH45,    0x37e48bf5, 0x645e, 0x4c5b, 0x89,0xde,0xad,0xa9,0xe2,0x9b,0x69,0x6a);
G45(MT_RATE45,  0x5faeeae7, 0x0290, 0x4c31, 0x9e,0x8a,0xc5,0x34,0xf6,0x8d,0x9d,0xba);
G45(MT_AVG45,   0x1aab75c8, 0xcfef, 0x451c, 0xab,0x95,0xac,0x03,0x4b,0x8e,0x17,0x31);
G45(MT_ALIGN45, 0x322de230, 0x9eeb, 0x43bd, 0xab,0x7a,0xff,0x41,0x22,0x51,0x54,0x1d);
G45(MT_BITS45,  0xf2deb57f, 0x40fa, 0x4764, 0xaa,0x33,0xed,0x4f,0x2d,0x1f,0xf6,0x69);
G45(MT_VALID45, 0xd9bf8d6a, 0x9530, 0x4b7c, 0x9d,0xdf,0xff,0x6f,0xd5,0x8b,0xbd,0x06);
G45(MT_MASK45,  0x55fb5765, 0x644a, 0x4caf, 0x84,0x79,0x93,0x89,0x83,0xbb,0x15,0x88);
G45(MT_USER45,  0xb6bc765f, 0x4c3b, 0x40a4, 0xbd,0x51,0x25,0x35,0xb6,0x6f,0xe0,0x9d);
G45(MT_FIXED45, 0xb8ebefaf, 0xb718, 0x4e04, 0xb0,0xa9,0x11,0x67,0x75,0xe3,0x32,0x1b);
G45(MT_AUDIO45, 0x73647561, 0x0000, 0x0010, 0x80,0x00,0x00,0xaa,0x00,0x38,0x9b,0x71);   /* MFMediaType_Audio */
G45(MT_VIDEO45, 0x73646976, 0x0000, 0x0010, 0x80,0x00,0x00,0xaa,0x00,0x38,0x9b,0x71);   /* MFMediaType_Video */
G45(FMT_BASE45, 0x00000000, 0x0000, 0x0010, 0x80,0x00,0x00,0xaa,0x00,0x38,0x9b,0x71);   /* MFAudioFormat_Base */
G45(DEVSRC_TYPE45, 0xc60ac5fe, 0x252a, 0x478f, 0xa0,0xef,0xbc,0x8f,0xa5,0xf7,0xca,0xd3);  /* MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE */

/* ---- PROPVARIANT (16 bytes on x86, 24 on x64) ----------------------------- */
typedef struct {
    WORD vt, r1, r2, r3;
    union { ULONG ul; ULONGLONG ull; double d; GUID *g; WCHAR *s; void *u; struct { ULONG n; BYTE *p; } b; } v;
} M45_PV;
#define VT_UI4_ 19
#define VT_UI8_ 21
#define VT_R8_  5
#define VT_CLSID_ 72
#define VT_LPWSTR_ 31
#define VT_BLOB_ 0x1011                                          /* VT_VECTOR | VT_UI1 */
#define VT_UNK_ 13

typedef struct { GUID key; M45_PV val; } M45_ITEM;
typedef struct M45_ATTR {
    const void *v;
    LONG ref;
    CRITICAL_SECTION cs;
    M45_ITEM *it; UINT32 n, cap;
    int kind;                                                    /* 0 attributes, 1 media type, 2 sample */
    /* IMFSample */
    DWORD sflags; LONGLONG stime, sdur; int hastime, hasdur;
    void *bufs[16]; DWORD nbuf;
} M45_ATTR;

static void pvclear45(M45_PV *p)
{
    switch (p->vt) {
    case VT_CLSID_: rex_CoTaskMemFree(p->v.g); break;
    case VT_LPWSTR_: rex_CoTaskMemFree(p->v.s); break;
    case VT_BLOB_: rex_CoTaskMemFree(p->v.b.p); break;
    case VT_UNK_: if (p->v.u) rel45(p->v.u); break;
    default: break;
    }
    memset(p, 0, sizeof *p);
}
/* a deep copy, as PropVariantCopy makes */
static HRESULT pvcopy45(M45_PV *d, const M45_PV *s)
{
    memset(d, 0, sizeof *d);
    switch (s->vt) {
    case VT_UI4_: case VT_UI8_: case VT_R8_: *d = *s; return M45_OK;
    case VT_CLSID_:
        d->v.g = (GUID *)rex_CoTaskMemAlloc(sizeof(GUID));
        if (!d->v.g) return M45_OOM;
        *d->v.g = *s->v.g; d->vt = VT_CLSID_; return M45_OK;
    case VT_LPWSTR_: {
        UINT32 L = 0;
        while (s->v.s[L]) L++;
        d->v.s = (WCHAR *)rex_CoTaskMemAlloc((L + 1) * sizeof(WCHAR));
        if (!d->v.s) return M45_OOM;
        memcpy(d->v.s, s->v.s, (L + 1) * sizeof(WCHAR)); d->vt = VT_LPWSTR_; return M45_OK; }
    case VT_BLOB_:
        d->v.b.p = (BYTE *)rex_CoTaskMemAlloc(s->v.b.n ? s->v.b.n : 1);
        if (!d->v.b.p) return M45_OOM;
        memcpy(d->v.b.p, s->v.b.p, s->v.b.n); d->v.b.n = s->v.b.n; d->vt = VT_BLOB_; return M45_OK;
    case VT_UNK_:
        *d = *s; if (d->v.u) addref45(d->v.u); return M45_OK;
    default:
        return M45_TYPE;
    }
}
static int pveq45(const M45_PV *a, const M45_PV *b)
{
    if (a->vt != b->vt) return 0;
    switch (a->vt) {
    case VT_UI4_: return a->v.ul == b->v.ul;
    case VT_UI8_: return a->v.ull == b->v.ull;
    case VT_R8_: return a->v.d == b->v.d;
    case VT_CLSID_: return geq45(a->v.g, b->v.g);
    case VT_LPWSTR_: { int i; for (i = 0; a->v.s[i] == b->v.s[i]; i++) if (!a->v.s[i]) return 1; return 0; }
    case VT_BLOB_: return a->v.b.n == b->v.b.n && !memcmp(a->v.b.p, b->v.b.p, a->v.b.n);
    case VT_UNK_: return a->v.u == b->v.u;
    default: return 0;
    }
}

static M45_ITEM *find45(M45_ATTR *a, const GUID *k)
{
    UINT32 i;
    for (i = 0; i < a->n; i++) if (geq45(&a->it[i].key, k)) return &a->it[i];
    return NULL;
}
/* sets (a copy of) v under k; the caller holds the lock */
static HRESULT set45(M45_ATTR *a, const GUID *k, const M45_PV *v)
{
    M45_ITEM *e = find45(a, k); M45_PV nv; HRESULT hr;
    hr = pvcopy45(&nv, v);
    if (hr < 0) return hr;
    if (!e) {
        if (a->n == a->cap) {
            UINT32 nc = a->cap ? a->cap * 2 : 8;
            M45_ITEM *ni = (M45_ITEM *)HeapAlloc(GetProcessHeap(), 0, nc * sizeof *ni);
            if (!ni) { pvclear45(&nv); return M45_OOM; }
            if (a->it) { memcpy(ni, a->it, a->n * sizeof *ni); HeapFree(GetProcessHeap(), 0, a->it); }
            a->it = ni; a->cap = nc;
        }
        e = &a->it[a->n++];
        e->key = *k;
    } else pvclear45(&e->val);
    e->val = nv;
    return M45_OK;
}

#define AT(p) ((M45_ATTR *)(p))
#define LK(a) EnterCriticalSection(&(a)->cs)
#define UL(a) LeaveCriticalSection(&(a)->cs)

static HRESULT WINAPI at_QI(void *p, const GUID *iid, void **out)
{
    M45_ATTR *a = AT(p);
    if (!out) return M45_POINTER;
    if (geq45(iid, &IID_Unk45) || geq45(iid, &IID_Attr45) ||
        (a->kind == 1 && geq45(iid, &IID_MT45)) || (a->kind == 2 && geq45(iid, &IID_Samp45))) {
        InterlockedIncrement(&a->ref); *out = p; return M45_OK;
    }
    *out = NULL;
    return M45_NOIFACE;
}
static ULONG WINAPI at_AddRef(void *p) { return (ULONG)InterlockedIncrement(&AT(p)->ref); }
static ULONG WINAPI at_Release(void *p)
{
    M45_ATTR *a = AT(p); LONG r = InterlockedDecrement(&a->ref);
    if (!r) {
        UINT32 i;
        for (i = 0; i < a->n; i++) pvclear45(&a->it[i].val);
        if (a->it) HeapFree(GetProcessHeap(), 0, a->it);
        for (i = 0; i < a->nbuf; i++) rel45(a->bufs[i]);
        DeleteCriticalSection(&a->cs);
        HeapFree(GetProcessHeap(), 0, a);
    }
    return (ULONG)r;
}
static HRESULT WINAPI at_GetItem(void *p, const GUID *k, M45_PV *v)
{
    M45_ATTR *a = AT(p); M45_ITEM *e; HRESULT hr;
    if (!k) return M45_POINTER;
    LK(a);
    e = find45(a, k);
    hr = !e ? M45_NOTFOUND : v ? pvcopy45(v, &e->val) : M45_OK;
    UL(a);
    return hr;
}
static HRESULT WINAPI at_GetItemType(void *p, const GUID *k, DWORD *t)
{
    M45_ATTR *a = AT(p); M45_ITEM *e;
    if (!k || !t) return M45_POINTER;
    LK(a); e = find45(a, k); if (e) *t = e->val.vt; UL(a);
    return e ? M45_OK : M45_NOTFOUND;
}
static HRESULT WINAPI at_CompareItem(void *p, const GUID *k, const M45_PV *v, BOOL *r)
{
    M45_ATTR *a = AT(p); M45_ITEM *e;
    if (!k || !v || !r) return M45_POINTER;
    LK(a); e = find45(a, k); *r = e && pveq45(&e->val, v); UL(a);
    return M45_OK;
}
typedef HRESULT (WINAPI *P_GETITEM)(void *, const GUID *, M45_PV *);
typedef HRESULT (WINAPI *P_GETCOUNT)(void *, UINT32 *);
typedef HRESULT (WINAPI *P_GETBYIDX)(void *, UINT32, GUID *, M45_PV *);
/* every item of x is in y with the same value */
static int subset45(M45_ATTR *x, void *y)
{
    UINT32 i;
    for (i = 0; i < x->n; i++) {
        M45_PV v; HRESULT hr = (*(P_GETITEM *)((*(void ***)y) + 3))(y, &x->it[i].key, &v);
        int eq;
        if (hr < 0) return 0;
        eq = pveq45(&x->it[i].val, &v);
        pvclear45(&v);
        if (!eq) return 0;
    }
    return 1;
}
static HRESULT WINAPI at_Compare(void *p, void *other, int type, BOOL *r)
{
    M45_ATTR *a = AT(p); UINT32 on = 0;
    if (!other || !r) return M45_POINTER;
    LK(a);
    (*(P_GETCOUNT *)((*(void ***)other) + 30))(other, &on);
    switch (type) {
    case 0: *r = subset45(a, other); break;                      /* MF_ATTRIBUTES_MATCH_OUR_ITEMS */
    case 1: {                                                    /* THEIR_ITEMS: every item of other is ours */
        UINT32 i; *r = TRUE;
        for (i = 0; i < on && *r; i++) {
            GUID k; M45_PV v; M45_ITEM *e;
            if ((*(P_GETBYIDX *)((*(void ***)other) + 31))(other, i, &k, &v) < 0) { *r = FALSE; break; }
            e = find45(a, &k);
            *r = e && pveq45(&e->val, &v);
            pvclear45(&v);
        }
        break; }
    case 2: *r = a->n == on && subset45(a, other); break;        /* ALL_ITEMS */
    case 3: {                                                    /* INTERSECTION: common keys agree */
        UINT32 i; *r = TRUE;
        for (i = 0; i < a->n && *r; i++) {
            M45_PV v;
            if ((*(P_GETITEM *)((*(void ***)other) + 3))(other, &a->it[i].key, &v) < 0) continue;
            *r = pveq45(&a->it[i].val, &v);
            pvclear45(&v);
        }
        break; }
    case 4: {                                                    /* SMALLER: the smaller set within the other */
        if (a->n <= on) *r = subset45(a, other);
        else {
            UINT32 i; *r = TRUE;
            for (i = 0; i < on && *r; i++) {
                GUID k; M45_PV v; M45_ITEM *e;
                if ((*(P_GETBYIDX *)((*(void ***)other) + 31))(other, i, &k, &v) < 0) { *r = FALSE; break; }
                e = find45(a, &k); *r = e && pveq45(&e->val, &v); pvclear45(&v);
            }
        }
        break; }
    default: UL(a); return M45_INVALID;
    }
    UL(a);
    return M45_OK;
}
static HRESULT get45(M45_ATTR *a, const GUID *k, WORD vt, M45_PV *out)
{
    M45_ITEM *e;
    LK(a);
    e = find45(a, k);
    if (!e) { UL(a); return M45_NOTFOUND; }
    if (e->val.vt != vt) { UL(a); return M45_TYPE; }
    *out = e->val;                                               /* shallow: the caller copies under no lock only plain values */
    UL(a);
    return M45_OK;
}
static HRESULT WINAPI at_GetUINT32(void *p, const GUID *k, UINT32 *v)
{ M45_PV x; HRESULT hr; if (!k || !v) return M45_POINTER; hr = get45(AT(p), k, VT_UI4_, &x); if (hr >= 0) *v = x.v.ul; return hr; }
static HRESULT WINAPI at_GetUINT64(void *p, const GUID *k, UINT64 *v)
{ M45_PV x; HRESULT hr; if (!k || !v) return M45_POINTER; hr = get45(AT(p), k, VT_UI8_, &x); if (hr >= 0) *v = x.v.ull; return hr; }
static HRESULT WINAPI at_GetDouble(void *p, const GUID *k, double *v)
{ M45_PV x; HRESULT hr; if (!k || !v) return M45_POINTER; hr = get45(AT(p), k, VT_R8_, &x); if (hr >= 0) *v = x.v.d; return hr; }
static HRESULT WINAPI at_GetGUID(void *p, const GUID *k, GUID *v)
{
    M45_ATTR *a = AT(p); M45_ITEM *e; HRESULT hr = M45_OK;
    if (!k || !v) return M45_POINTER;
    LK(a); e = find45(a, k);
    if (!e) hr = M45_NOTFOUND; else if (e->val.vt != VT_CLSID_) hr = M45_TYPE; else *v = *e->val.v.g;
    UL(a);
    return hr;
}
static HRESULT WINAPI at_GetStringLength(void *p, const GUID *k, UINT32 *L)
{
    M45_ATTR *a = AT(p); M45_ITEM *e; HRESULT hr = M45_OK;
    if (!k || !L) return M45_POINTER;
    LK(a); e = find45(a, k);
    if (!e) hr = M45_NOTFOUND; else if (e->val.vt != VT_LPWSTR_) hr = M45_TYPE;
    else { UINT32 n = 0; while (e->val.v.s[n]) n++; *L = n; }
    UL(a);
    return hr;
}
static HRESULT WINAPI at_GetString(void *p, const GUID *k, WCHAR *buf, UINT32 cch, UINT32 *L)
{
    M45_ATTR *a = AT(p); M45_ITEM *e; HRESULT hr = M45_OK;
    if (!k || !buf) return M45_POINTER;
    LK(a); e = find45(a, k);
    if (!e) hr = M45_NOTFOUND; else if (e->val.vt != VT_LPWSTR_) hr = M45_TYPE;
    else {
        UINT32 n = 0; while (e->val.v.s[n]) n++;
        if (L) *L = n;
        if (n + 1 > cch) hr = M45_SMALL; else memcpy(buf, e->val.v.s, (n + 1) * sizeof(WCHAR));
    }
    UL(a);
    return hr;
}
static HRESULT WINAPI at_GetAllocatedString(void *p, const GUID *k, WCHAR **s, UINT32 *L)
{
    M45_ATTR *a = AT(p); M45_ITEM *e; HRESULT hr = M45_OK;
    if (!k || !s) return M45_POINTER;
    *s = NULL;
    LK(a); e = find45(a, k);
    if (!e) hr = M45_NOTFOUND; else if (e->val.vt != VT_LPWSTR_) hr = M45_TYPE;
    else {
        UINT32 n = 0; while (e->val.v.s[n]) n++;
        *s = (WCHAR *)rex_CoTaskMemAlloc((n + 1) * sizeof(WCHAR));
        if (!*s) hr = M45_OOM; else { memcpy(*s, e->val.v.s, (n + 1) * sizeof(WCHAR)); if (L) *L = n; }
    }
    UL(a);
    return hr;
}
static HRESULT WINAPI at_GetBlobSize(void *p, const GUID *k, UINT32 *n)
{
    M45_ATTR *a = AT(p); M45_ITEM *e; HRESULT hr = M45_OK;
    if (!k || !n) return M45_POINTER;
    LK(a); e = find45(a, k);
    if (!e) hr = M45_NOTFOUND; else if (e->val.vt != VT_BLOB_) hr = M45_TYPE; else *n = e->val.v.b.n;
    UL(a);
    return hr;
}
static HRESULT WINAPI at_GetBlob(void *p, const GUID *k, BYTE *buf, UINT32 cb, UINT32 *n)
{
    M45_ATTR *a = AT(p); M45_ITEM *e; HRESULT hr = M45_OK;
    if (!k || !buf) return M45_POINTER;
    LK(a); e = find45(a, k);
    if (!e) hr = M45_NOTFOUND; else if (e->val.vt != VT_BLOB_) hr = M45_TYPE;
    else if (e->val.v.b.n > cb) hr = M45_SMALL;
    else { memcpy(buf, e->val.v.b.p, e->val.v.b.n); if (n) *n = e->val.v.b.n; }
    UL(a);
    return hr;
}
static HRESULT WINAPI at_GetAllocatedBlob(void *p, const GUID *k, BYTE **buf, UINT32 *n)
{
    M45_ATTR *a = AT(p); M45_ITEM *e; HRESULT hr = M45_OK;
    if (!k || !buf || !n) return M45_POINTER;
    *buf = NULL; *n = 0;
    LK(a); e = find45(a, k);
    if (!e) hr = M45_NOTFOUND; else if (e->val.vt != VT_BLOB_) hr = M45_TYPE;
    else {
        *buf = (BYTE *)rex_CoTaskMemAlloc(e->val.v.b.n ? e->val.v.b.n : 1);
        if (!*buf) hr = M45_OOM; else { memcpy(*buf, e->val.v.b.p, e->val.v.b.n); *n = e->val.v.b.n; }
    }
    UL(a);
    return hr;
}
static HRESULT WINAPI at_GetUnknown(void *p, const GUID *k, const GUID *iid, void **out)
{
    M45_ATTR *a = AT(p); M45_ITEM *e; HRESULT hr;
    if (!k || !out) return M45_POINTER;
    *out = NULL;
    LK(a); e = find45(a, k);
    if (!e) hr = M45_NOTFOUND; else if (e->val.vt != VT_UNK_) hr = M45_TYPE;
    else hr = e->val.v.u ? qi45(e->val.v.u, iid, out) : M45_NOIFACE;
    UL(a);
    return hr;
}
static HRESULT WINAPI at_SetItem(void *p, const GUID *k, const M45_PV *v)
{
    M45_ATTR *a = AT(p); HRESULT hr;
    if (!k || !v) return M45_POINTER;
    LK(a); hr = set45(a, k, v); UL(a);
    return hr;
}
static HRESULT WINAPI at_DeleteItem(void *p, const GUID *k)
{
    M45_ATTR *a = AT(p); M45_ITEM *e;
    if (!k) return M45_POINTER;
    LK(a);
    e = find45(a, k);
    if (e) { pvclear45(&e->val); *e = a->it[--a->n]; }
    UL(a);
    return M45_OK;
}
static HRESULT WINAPI at_DeleteAllItems(void *p)
{
    M45_ATTR *a = AT(p); UINT32 i;
    LK(a); for (i = 0; i < a->n; i++) pvclear45(&a->it[i].val); a->n = 0; UL(a);
    return M45_OK;
}
static HRESULT WINAPI at_SetUINT32(void *p, const GUID *k, UINT32 v) { M45_PV x; memset(&x, 0, sizeof x); x.vt = VT_UI4_; x.v.ul = v; return at_SetItem(p, k, &x); }
static HRESULT WINAPI at_SetUINT64(void *p, const GUID *k, UINT64 v) { M45_PV x; memset(&x, 0, sizeof x); x.vt = VT_UI8_; x.v.ull = v; return at_SetItem(p, k, &x); }
static HRESULT WINAPI at_SetDouble(void *p, const GUID *k, double v) { M45_PV x; memset(&x, 0, sizeof x); x.vt = VT_R8_; x.v.d = v; return at_SetItem(p, k, &x); }
static HRESULT WINAPI at_SetGUID(void *p, const GUID *k, const GUID *v)
{ M45_PV x; GUID g; if (!v) return M45_POINTER; g = *v; memset(&x, 0, sizeof x); x.vt = VT_CLSID_; x.v.g = &g; return at_SetItem(p, k, &x); }
static HRESULT WINAPI at_SetString(void *p, const GUID *k, const WCHAR *v)
{ M45_PV x; if (!v) return M45_POINTER; memset(&x, 0, sizeof x); x.vt = VT_LPWSTR_; x.v.s = (WCHAR *)v; return at_SetItem(p, k, &x); }
static HRESULT WINAPI at_SetBlob(void *p, const GUID *k, const BYTE *v, UINT32 n)
{ M45_PV x; BYTE z = 0; if (!v && n) return M45_POINTER; memset(&x, 0, sizeof x); x.vt = VT_BLOB_; x.v.b.n = n; x.v.b.p = v ? (BYTE *)v : &z; return at_SetItem(p, k, &x); }
static HRESULT WINAPI at_SetUnknown(void *p, const GUID *k, void *u)
{ M45_PV x; memset(&x, 0, sizeof x); x.vt = VT_UNK_; x.v.u = u; return at_SetItem(p, k, &x); }
static HRESULT WINAPI at_LockStore(void *p) { LK(AT(p)); return M45_OK; }
static HRESULT WINAPI at_UnlockStore(void *p) { UL(AT(p)); return M45_OK; }
static HRESULT WINAPI at_GetCount(void *p, UINT32 *n) { M45_ATTR *a = AT(p); if (!n) return M45_POINTER; LK(a); *n = a->n; UL(a); return M45_OK; }
static HRESULT WINAPI at_GetItemByIndex(void *p, UINT32 i, GUID *k, M45_PV *v)
{
    M45_ATTR *a = AT(p); HRESULT hr = M45_OK;
    if (!k) return M45_POINTER;
    LK(a);
    if (i >= a->n) hr = M45_INVALID;
    else { *k = a->it[i].key; if (v) hr = pvcopy45(v, &a->it[i].val); }
    UL(a);
    return hr;
}
static HRESULT WINAPI at_CopyAllItems(void *p, void *dest)
{
    typedef HRESULT (WINAPI *P_DEL)(void *);
    typedef HRESULT (WINAPI *P_SET)(void *, const GUID *, const M45_PV *);
    M45_ATTR *a = AT(p); UINT32 i; HRESULT hr = M45_OK;
    if (!dest) return M45_POINTER;
    LK(a);
    (*(P_DEL *)((*(void ***)dest) + 20))(dest);                  /* DeleteAllItems */
    for (i = 0; i < a->n && hr >= 0; i++) hr = (*(P_SET *)((*(void ***)dest) + 18))(dest, &a->it[i].key, &a->it[i].val);   /* SetItem */
    UL(a);
    return hr;
}
#define ATTR_METHODS \
    (void *)at_QI, (void *)at_AddRef, (void *)at_Release, \
    (void *)at_GetItem, (void *)at_GetItemType, (void *)at_CompareItem, (void *)at_Compare, \
    (void *)at_GetUINT32, (void *)at_GetUINT64, (void *)at_GetDouble, (void *)at_GetGUID, \
    (void *)at_GetStringLength, (void *)at_GetString, (void *)at_GetAllocatedString, \
    (void *)at_GetBlobSize, (void *)at_GetBlob, (void *)at_GetAllocatedBlob, (void *)at_GetUnknown, \
    (void *)at_SetItem, (void *)at_DeleteItem, (void *)at_DeleteAllItems, \
    (void *)at_SetUINT32, (void *)at_SetUINT64, (void *)at_SetDouble, (void *)at_SetGUID, \
    (void *)at_SetString, (void *)at_SetBlob, (void *)at_SetUnknown, \
    (void *)at_LockStore, (void *)at_UnlockStore, (void *)at_GetCount, (void *)at_GetItemByIndex, (void *)at_CopyAllItems
static const void *const at_vt[] = { ATTR_METHODS };

/* ---- IMFMediaType --------------------------------------------------------- */
static HRESULT WINAPI mt_GetMajorType(void *p, GUID *g)
{
    HRESULT hr;
    if (!g) return M45_POINTER;
    hr = at_GetGUID(p, &MT_MAJOR45, g);
    return hr;                                                   /* MF_E_ATTRIBUTENOTFOUND when not set */
}
static HRESULT WINAPI mt_IsCompressedFormat(void *p, BOOL *c)
{
    UINT32 v = 0;
    if (!c) return M45_POINTER;
    *c = at_GetUINT32(p, &MT_INDEP45, &v) >= 0 && v ? FALSE : TRUE;
    return M45_OK;
}
/* the MF_MEDIATYPE_EQUAL_* flags of two media types */
static HRESULT WINAPI mt_IsEqual(void *p, void *other, DWORD *fl)
{
    typedef HRESULT (WINAPI *P_GG)(void *, const GUID *, GUID *);
    M45_ATTR *a = AT(p); GUID m1, m2, s1, s2; DWORD f = 0; UINT32 i;
    if (!other || !fl) return M45_POINTER;
    if (at_GetGUID(p, &MT_MAJOR45, &m1) >= 0 && (*(P_GG *)((*(void ***)other) + 10))(other, &MT_MAJOR45, &m2) >= 0 && geq45(&m1, &m2)) f |= 1;
    if (at_GetGUID(p, &MT_SUB45, &s1) >= 0 && (*(P_GG *)((*(void ***)other) + 10))(other, &MT_SUB45, &s2) >= 0 && geq45(&s1, &s2)) f |= 2;
    {   /* the data: every other attribute, both ways */
        int same = 1; UINT32 on = 0;
        LK(a);
        (*(P_GETCOUNT *)((*(void ***)other) + 30))(other, &on);
        for (i = 0; i < a->n && same; i++) {
            M45_PV v;
            if (geq45(&a->it[i].key, &MT_USER45)) continue;
            if ((*(P_GETITEM *)((*(void ***)other) + 3))(other, &a->it[i].key, &v) < 0) { same = 0; break; }
            same = pveq45(&a->it[i].val, &v); pvclear45(&v);
        }
        for (i = 0; i < on && same; i++) {
            GUID k; M45_PV v;
            if ((*(P_GETBYIDX *)((*(void ***)other) + 31))(other, i, &k, &v) < 0) { same = 0; break; }
            if (!geq45(&k, &MT_USER45) && !find45(a, &k)) same = 0;
            pvclear45(&v);
        }
        if (same) f |= 4;
        {
            M45_ITEM *u = find45(a, &MT_USER45); M45_PV v; HRESULT h2 = (*(P_GETITEM *)((*(void ***)other) + 3))(other, &MT_USER45, &v);
            if ((!u && h2 < 0) || (u && h2 >= 0 && pveq45(&u->val, &v))) f |= 8;
            if (h2 >= 0) pvclear45(&v);
        }
        UL(a);
    }
    *fl = f;
    return f == 15 ? M45_OK : M45_FALSE;
}
static HRESULT WINAPI mt_GetRepresentation(void *p, GUID g, void **r) { (void)p; (void)g; if (r) *r = NULL; return (HRESULT)0xC00D36C7L; }   /* MF_E_UNSUPPORTED_REPRESENTATION */
static HRESULT WINAPI mt_FreeRepresentation(void *p, GUID g, void *r) { (void)p; (void)g; (void)r; return (HRESULT)0xC00D36C7L; }
static const void *const mt_vt[] = { ATTR_METHODS, (void *)mt_GetMajorType, (void *)mt_IsCompressedFormat, (void *)mt_IsEqual, (void *)mt_GetRepresentation, (void *)mt_FreeRepresentation };

/* ---- IMFMediaBuffer ------------------------------------------------------- */
typedef struct { const void *v; LONG ref; BYTE *mem, *data; DWORD max, cur; } M45_BUF;
static HRESULT WINAPI bf_QI(M45_BUF *b, const GUID *iid, void **out)
{
    if (!out) return M45_POINTER;
    if (geq45(iid, &IID_Unk45) || geq45(iid, &IID_Buf45)) { InterlockedIncrement(&b->ref); *out = b; return M45_OK; }
    *out = NULL; return M45_NOIFACE;
}
static ULONG WINAPI bf_AddRef(M45_BUF *b) { return (ULONG)InterlockedIncrement(&b->ref); }
static ULONG WINAPI bf_Release(M45_BUF *b)
{
    LONG r = InterlockedDecrement(&b->ref);
    if (!r) { HeapFree(GetProcessHeap(), 0, b->mem); HeapFree(GetProcessHeap(), 0, b); }
    return (ULONG)r;
}
static HRESULT WINAPI bf_Lock(M45_BUF *b, BYTE **d, DWORD *mx, DWORD *cur)
{
    if (!d) return M45_POINTER;
    *d = b->data; if (mx) *mx = b->max; if (cur) *cur = b->cur;
    return M45_OK;
}
static HRESULT WINAPI bf_Unlock(M45_BUF *b) { (void)b; return M45_OK; }
static HRESULT WINAPI bf_GetCurrentLength(M45_BUF *b, DWORD *n) { if (!n) return M45_POINTER; *n = b->cur; return M45_OK; }
static HRESULT WINAPI bf_SetCurrentLength(M45_BUF *b, DWORD n) { if (n > b->max) return M45_INVALID; b->cur = n; return M45_OK; }
static HRESULT WINAPI bf_GetMaxLength(M45_BUF *b, DWORD *n) { if (!n) return M45_POINTER; *n = b->max; return M45_OK; }
static const void *const bf_vt[] = { (void *)bf_QI, (void *)bf_AddRef, (void *)bf_Release, (void *)bf_Lock, (void *)bf_Unlock, (void *)bf_GetCurrentLength, (void *)bf_SetCurrentLength, (void *)bf_GetMaxLength };
static HRESULT buf_make45(DWORD max, DWORD align, void **out)
{
    M45_BUF *b;
    if (!out) return M45_POINTER;
    *out = NULL;
    b = (M45_BUF *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *b);
    if (!b) return M45_OOM;
    b->mem = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (SIZE_T)max + align + 1);
    if (!b->mem) { HeapFree(GetProcessHeap(), 0, b); return M45_OOM; }
    b->data = (BYTE *)(((ULONG_PTR)b->mem + align) & ~(ULONG_PTR)align);
    b->v = bf_vt; b->ref = 1; b->max = max;
    *out = b;
    return M45_OK;
}

/* ---- IMFSample ------------------------------------------------------------ */
typedef HRESULT (WINAPI *P_LOCK)(void *, BYTE **, DWORD *, DWORD *);
typedef HRESULT (WINAPI *P_UNLK)(void *);
typedef HRESULT (WINAPI *P_LEN)(void *, DWORD *);
typedef HRESULT (WINAPI *P_SLEN)(void *, DWORD);
static HRESULT WINAPI sm_GetSampleFlags(void *p, DWORD *f) { if (!f) return M45_POINTER; *f = AT(p)->sflags; return M45_OK; }
static HRESULT WINAPI sm_SetSampleFlags(void *p, DWORD f) { AT(p)->sflags = f; return M45_OK; }
static HRESULT WINAPI sm_GetSampleTime(void *p, LONGLONG *t) { if (!t) return M45_POINTER; if (!AT(p)->hastime) return M45_NOSAMPLETS; *t = AT(p)->stime; return M45_OK; }
static HRESULT WINAPI sm_SetSampleTime(void *p, LONGLONG t) { AT(p)->stime = t; AT(p)->hastime = 1; return M45_OK; }
static HRESULT WINAPI sm_GetSampleDuration(void *p, LONGLONG *t) { if (!t) return M45_POINTER; if (!AT(p)->hasdur) return M45_NOSAMPLEDUR; *t = AT(p)->sdur; return M45_OK; }
static HRESULT WINAPI sm_SetSampleDuration(void *p, LONGLONG t) { AT(p)->sdur = t; AT(p)->hasdur = 1; return M45_OK; }
static HRESULT WINAPI sm_GetBufferCount(void *p, DWORD *n) { if (!n) return M45_POINTER; *n = AT(p)->nbuf; return M45_OK; }
static HRESULT WINAPI sm_GetBufferByIndex(void *p, DWORD i, void **b)
{
    M45_ATTR *a = AT(p);
    if (!b) return M45_POINTER;
    *b = NULL;
    if (i >= a->nbuf) return M45_INVALID;
    *b = a->bufs[i]; addref45(*b);
    return M45_OK;
}
static HRESULT WINAPI sm_GetTotalLength(void *p, DWORD *n)
{
    M45_ATTR *a = AT(p); DWORD i, t = 0;
    if (!n) return M45_POINTER;
    for (i = 0; i < a->nbuf; i++) { DWORD L = 0; (*(P_LEN *)((*(void ***)a->bufs[i]) + 5))(a->bufs[i], &L); t += L; }
    *n = t;
    return M45_OK;
}
/* the buffers' data, one after the other, into dst (room: max) */
static HRESULT gather45(M45_ATTR *a, BYTE *dst, DWORD max, DWORD *got)
{
    DWORD i, o = 0;
    for (i = 0; i < a->nbuf; i++) {
        BYTE *d; DWORD mx, cur;
        if ((*(P_LOCK *)((*(void ***)a->bufs[i]) + 3))(a->bufs[i], &d, &mx, &cur) < 0) continue;
        if (o + cur > max) { (*(P_UNLK *)((*(void ***)a->bufs[i]) + 4))(a->bufs[i]); return M45_BUFSMALL; }
        memcpy(dst + o, d, cur); o += cur;
        (*(P_UNLK *)((*(void ***)a->bufs[i]) + 4))(a->bufs[i]);
    }
    *got = o;
    return M45_OK;
}
static HRESULT WINAPI sm_ConvertToContiguousBuffer(void *p, void **out)
{
    M45_ATTR *a = AT(p); DWORD total = 0, got = 0, i; void *nb; BYTE *d; HRESULT hr;
    if (!out) return M45_POINTER;
    *out = NULL;
    if (!a->nbuf) return M45_INVALID;
    if (a->nbuf == 1) { *out = a->bufs[0]; addref45(*out); return M45_OK; }
    sm_GetTotalLength(p, &total);
    hr = buf_make45(total, 0, &nb);
    if (hr < 0) return hr;
    bf_Lock((M45_BUF *)nb, &d, NULL, NULL);
    hr = gather45(a, d, total, &got);
    if (hr < 0) { bf_Release((M45_BUF *)nb); return hr; }
    ((M45_BUF *)nb)->cur = got;
    for (i = 0; i < a->nbuf; i++) rel45(a->bufs[i]);
    a->bufs[0] = nb; a->nbuf = 1;                    /* the sample now holds the one buffer */
    bf_AddRef((M45_BUF *)nb);
    *out = nb;
    return M45_OK;
}
static HRESULT WINAPI sm_AddBuffer(void *p, void *b)
{
    M45_ATTR *a = AT(p);
    if (!b) return M45_POINTER;
    if (a->nbuf >= 16) return M45_OOM;
    addref45(b);
    a->bufs[a->nbuf++] = b;
    return M45_OK;
}
static HRESULT WINAPI sm_RemoveBufferByIndex(void *p, DWORD i)
{
    M45_ATTR *a = AT(p);
    if (i >= a->nbuf) return M45_INVALID;
    rel45(a->bufs[i]);
    memmove(&a->bufs[i], &a->bufs[i + 1], (a->nbuf - i - 1) * sizeof a->bufs[0]);
    a->nbuf--;
    return M45_OK;
}
static HRESULT WINAPI sm_RemoveAllBuffers(void *p)
{
    M45_ATTR *a = AT(p);
    while (a->nbuf) { a->nbuf--; rel45(a->bufs[a->nbuf]); }
    return M45_OK;
}
static HRESULT WINAPI sm_CopyToBuffer(void *p, void *dst)
{
    M45_ATTR *a = AT(p); BYTE *d; DWORD mx = 0, cur, got = 0; HRESULT hr;
    if (!dst) return M45_POINTER;
    hr = (*(P_LOCK *)((*(void ***)dst) + 3))(dst, &d, &mx, &cur);
    if (hr < 0) return hr;
    hr = gather45(a, d, mx, &got);
    (*(P_UNLK *)((*(void ***)dst) + 4))(dst);
    if (hr >= 0) (*(P_SLEN *)((*(void ***)dst) + 6))(dst, got);
    return hr;
}
static const void *const sm_vt[] = {
    ATTR_METHODS,
    (void *)sm_GetSampleFlags, (void *)sm_SetSampleFlags, (void *)sm_GetSampleTime, (void *)sm_SetSampleTime,
    (void *)sm_GetSampleDuration, (void *)sm_SetSampleDuration, (void *)sm_GetBufferCount, (void *)sm_GetBufferByIndex,
    (void *)sm_ConvertToContiguousBuffer, (void *)sm_AddBuffer, (void *)sm_RemoveBufferByIndex, (void *)sm_RemoveAllBuffers,
    (void *)sm_GetTotalLength, (void *)sm_CopyToBuffer
};

static HRESULT attr_make45(int kind, UINT32 hint, void **out)
{
    M45_ATTR *a;
    if (!out) return M45_POINTER;
    *out = NULL;
    a = (M45_ATTR *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *a);
    if (!a) return M45_OOM;
    a->v = kind == 1 ? (const void *)mt_vt : kind == 2 ? (const void *)sm_vt : (const void *)at_vt;
    a->ref = 1; a->kind = kind;
    InitializeCriticalSection(&a->cs);
    if (hint) {
        a->it = (M45_ITEM *)HeapAlloc(GetProcessHeap(), 0, (hint < 64 ? hint : 64) * sizeof *a->it);
        if (a->it) a->cap = hint < 64 ? hint : 64;
    }
    *out = a;
    return M45_OK;
}

/* ======================================================================== */
/*  the functions                                                            */
/* ======================================================================== */
typedef HRESULT (WINAPI *P_SU32)(void *, const GUID *, UINT32);
typedef HRESULT (WINAPI *P_GU32)(void *, const GUID *, UINT32 *);
typedef HRESULT (WINAPI *P_SGUID)(void *, const GUID *, const GUID *);
typedef HRESULT (WINAPI *P_GGUID)(void *, const GUID *, GUID *);
typedef HRESULT (WINAPI *P_SBLOB)(void *, const GUID *, const BYTE *, UINT32);
typedef HRESULT (WINAPI *P_GBLOBSZ)(void *, const GUID *, UINT32 *);
typedef HRESULT (WINAPI *P_GBLOB)(void *, const GUID *, BYTE *, UINT32, UINT32 *);
#define VCALL(o, i, T) (*(T *)((*(void ***)(o)) + (i)))

static FARPROC host45(const char *fn)
{
    HMODULE m = GetModuleHandleA("MFPLAT.DLL"), self = GetModuleHandleA("REXSHIM.DLL");
    FARPROC f;
    MEMORY_BASIC_INFORMATION mi;
    if (!m) return NULL;
    f = GetProcAddress(m, fn);
    if (f && self && VirtualQuery((LPCVOID)f, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) f = NULL;
    return f;
}
static LONG volatile g45_started;

REXAPI HRESULT WINAPI rex_MFStartup(ULONG ver, DWORD fl)
{
    typedef HRESULT (WINAPI *P)(ULONG, DWORD);
    P h = (P)host45("MFStartup");
    (void)fl;
    if (h) return h(ver, fl);
    /* MF_VERSION: (MF_SDK_VERSION << 16) | MF_API_VERSION; SDK 1 (Vista) or 2 (7 and later) */
    if ((ver >> 16) != 1 && (ver >> 16) != 2) return M45_VERSION;
    InterlockedIncrement(&g45_started);
    return M45_OK;
}
REXAPI HRESULT WINAPI rex_MFShutdown(void)
{
    typedef HRESULT (WINAPI *P)(void);
    P h = (P)host45("MFShutdown");
    if (h) return h();
    if (g45_started > 0) InterlockedDecrement(&g45_started);
    return M45_OK;
}
REXAPI HRESULT WINAPI rex_MFCreateAttributes(void **out, UINT32 hint)
{
    typedef HRESULT (WINAPI *P)(void **, UINT32);
    P h = (P)host45("MFCreateAttributes");
    if (h) return h(out, hint);
    return attr_make45(0, hint, out);
}
REXAPI HRESULT WINAPI rex_MFCreateMediaType(void **out)
{
    typedef HRESULT (WINAPI *P)(void **);
    P h = (P)host45("MFCreateMediaType");
    if (h) return h(out);
    return attr_make45(1, 8, out);
}
REXAPI HRESULT WINAPI rex_MFCreateSample(void **out)
{
    typedef HRESULT (WINAPI *P)(void **);
    P h = (P)host45("MFCreateSample");
    if (h) return h(out);
    return attr_make45(2, 0, out);
}
REXAPI HRESULT WINAPI rex_MFCreateMemoryBuffer(DWORD max, void **out)
{
    typedef HRESULT (WINAPI *P)(DWORD, void **);
    P h = (P)host45("MFCreateMemoryBuffer");
    if (h) return h(max, out);
    return buf_make45(max, 15, out);
}
REXAPI HRESULT WINAPI rex_MFCreateAlignedMemoryBuffer(DWORD max, DWORD align, void **out)
{
    typedef HRESULT (WINAPI *P)(DWORD, DWORD, void **);
    P h = (P)host45("MFCreateAlignedMemoryBuffer");
    if (h) return h(max, align, out);
    /* align is MF_x_BYTE_ALIGNMENT: one less than a power of two */
    if (align & (align + 1)) return M45_INVALID;
    return buf_make45(max, align < 15 ? 15 : align, out);
}
REXAPI HRESULT WINAPI rex_MFTEnumEx(GUID cat, UINT32 fl, const void *in, const void *outt, void ***act, UINT32 *n)
{
    typedef HRESULT (WINAPI *P)(GUID, UINT32, const void *, const void *, void ***, UINT32 *);
    P h = (P)host45("MFTEnumEx");
    (void)cat; (void)fl; (void)in; (void)outt;
    if (h) return h(cat, fl, in, outt, act, n);
    if (!act || !n) return M45_POINTER;
    *act = NULL; *n = 0;                                         /* no transforms registered */
    return M45_OK;
}
REXAPI HRESULT WINAPI rex_MFEnumDeviceSources(void *attr, void ***act, UINT32 *n)
{
    typedef HRESULT (WINAPI *P)(void *, void ***, UINT32 *);
    HMODULE m = GetModuleHandleA("MF.DLL");
    P h = m ? (P)GetProcAddress(m, "MFEnumDeviceSources") : NULL;
    GUID t;
    if (h) {
        HMODULE self = GetModuleHandleA("REXSHIM.DLL"); MEMORY_BASIC_INFORMATION mi;
        if (self && VirtualQuery((LPCVOID)h, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) h = NULL;
    }
    if (h) return h(attr, act, n);
    if (!attr || !act || !n) return M45_POINTER;
    *act = NULL; *n = 0;
    if (VCALL(attr, 10, P_GGUID)(attr, &DEVSRC_TYPE45, &t) < 0) return M45_INVALID;   /* GetGUID: the device type is required */
    return M45_OK;                                               /* no capture devices */
}

/* WAVEFORMATEX(TENSIBLE) -> the audio attributes */
typedef struct { WAVEFORMATEX f; WORD valid; DWORD mask; GUID sub; } M45_WFX;
REXAPI HRESULT WINAPI rex_MFInitMediaTypeFromWaveFormatEx(void *mt, const WAVEFORMATEX *w, UINT32 size)
{
    typedef HRESULT (WINAPI *P)(void *, const WAVEFORMATEX *, UINT32);
    P h = (P)host45("MFInitMediaTypeFromWaveFormatEx");
    GUID sub = FMT_BASE45; const M45_WFX *x = (const M45_WFX *)w; int ext;
    if (h) return h(mt, w, size);
    if (!mt || !w) return M45_POINTER;
    if (size < sizeof(PCMWAVEFORMAT) || (w->wFormatTag != WAVE_FORMAT_PCM && size < sizeof(WAVEFORMATEX))) return M45_INVALID;
    ext = w->wFormatTag == 0xFFFE && size >= sizeof(M45_WFX) && w->cbSize >= 22;
    VCALL(mt, 20, P_UNLK)(mt);                                   /* DeleteAllItems */
    if (ext) sub = x->sub; else sub.Data1 = w->wFormatTag;
    VCALL(mt, 24, P_SGUID)(mt, &MT_MAJOR45, &MT_AUDIO45);
    VCALL(mt, 24, P_SGUID)(mt, &MT_SUB45, &sub);
    VCALL(mt, 21, P_SU32)(mt, &MT_CH45, w->nChannels);
    VCALL(mt, 21, P_SU32)(mt, &MT_RATE45, w->nSamplesPerSec);
    VCALL(mt, 21, P_SU32)(mt, &MT_AVG45, w->nAvgBytesPerSec);
    VCALL(mt, 21, P_SU32)(mt, &MT_ALIGN45, w->nBlockAlign);
    if (w->wBitsPerSample) VCALL(mt, 21, P_SU32)(mt, &MT_BITS45, w->wBitsPerSample);
    if (ext) {
        VCALL(mt, 21, P_SU32)(mt, &MT_VALID45, x->valid);
        VCALL(mt, 21, P_SU32)(mt, &MT_MASK45, x->mask);
    }
    if (sub.Data1 == 1 || sub.Data1 == 3) {                      /* PCM, IEEE float */
        VCALL(mt, 21, P_SU32)(mt, &MT_INDEP45, 1);
        VCALL(mt, 21, P_SU32)(mt, &MT_FIXED45, 1);
    }
    else if (!ext && w->wFormatTag != WAVE_FORMAT_PCM && w->cbSize && size >= sizeof(WAVEFORMATEX) + w->cbSize)
        VCALL(mt, 26, P_SBLOB)(mt, &MT_USER45, (const BYTE *)(w + 1), w->cbSize);
    return M45_OK;
}
/* the audio attributes -> WAVEFORMATEX, or WAVEFORMATEXTENSIBLE when asked
 * (MFWaveFormatExConvertFlag_ForceExtensible) or needed (more than two
 * channels, valid bits narrower than the container, a channel mask) */
REXAPI HRESULT WINAPI rex_MFCreateWaveFormatExFromMFMediaType(void *mt, WAVEFORMATEX **out, UINT32 *size, UINT32 fl)
{
    typedef HRESULT (WINAPI *P)(void *, WAVEFORMATEX **, UINT32 *, UINT32);
    P h = (P)host45("MFCreateWaveFormatExFromMFMediaType");
    GUID major, sub; UINT32 ch = 0, rate = 0, avg = 0, align = 0, bits = 0, valid = 0, mask = 0, user = 0;
    int ext; UINT32 sz;
    if (h) return h(mt, out, size, fl);
    if (!mt || !out) return M45_POINTER;
    *out = NULL;
    if (VCALL(mt, 10, P_GGUID)(mt, &MT_MAJOR45, &major) < 0 || !geq45(&major, &MT_AUDIO45)) return M45_FORMAT;
    if (VCALL(mt, 10, P_GGUID)(mt, &MT_SUB45, &sub) < 0) return M45_FORMAT;
    VCALL(mt, 7, P_GU32)(mt, &MT_CH45, &ch);
    VCALL(mt, 7, P_GU32)(mt, &MT_RATE45, &rate);
    VCALL(mt, 7, P_GU32)(mt, &MT_AVG45, &avg);
    VCALL(mt, 7, P_GU32)(mt, &MT_ALIGN45, &align);
    VCALL(mt, 7, P_GU32)(mt, &MT_BITS45, &bits);
    VCALL(mt, 7, P_GU32)(mt, &MT_VALID45, &valid);
    VCALL(mt, 7, P_GU32)(mt, &MT_MASK45, &mask);
    if (VCALL(mt, 14, P_GBLOBSZ)(mt, &MT_USER45, &user) < 0) user = 0;
    ext = (fl & 1) || ch > 2 || (valid && valid != bits) || mask;
    if (memcmp(&sub.Data2, &FMT_BASE45.Data2, sizeof(GUID) - 4)) ext = 1;   /* not a wave format tag */
    sz = ext ? sizeof(M45_WFX) : sizeof(WAVEFORMATEX) + user;
    {
        M45_WFX *x = (M45_WFX *)rex_CoTaskMemAlloc(sz);
        if (!x) return M45_OOM;
        memset(x, 0, sz);
        x->f.nChannels = (WORD)ch; x->f.nSamplesPerSec = rate; x->f.nAvgBytesPerSec = avg;
        x->f.nBlockAlign = (WORD)(align ? align : ch * bits / 8); x->f.wBitsPerSample = (WORD)bits;
        if (!avg) x->f.nAvgBytesPerSec = rate * x->f.nBlockAlign;
        if (ext) {
            x->f.wFormatTag = 0xFFFE; x->f.cbSize = 22;
            x->valid = (WORD)(valid ? valid : bits);
            x->mask = mask ? mask : (ch == 1 ? 4 : ch == 2 ? 3 : 0);
            x->sub = sub;
        } else {
            x->f.wFormatTag = (WORD)sub.Data1; x->f.cbSize = (WORD)user;
            if (user) VCALL(mt, 15, P_GBLOB)(mt, &MT_USER45, (BYTE *)(&x->f + 1), user, NULL);
        }
        *out = &x->f;
        if (size) *size = sz;
    }
    return M45_OK;
}
