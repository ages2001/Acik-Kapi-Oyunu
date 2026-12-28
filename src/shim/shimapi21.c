/*
 * shimapi21.c - RetroExtender missing-API implementations, batch 21
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * What programs written with Delphi / C++Builder and MFC ask of systems
 * that have no OLE 2 at all (NT 3.1) or no Explorer shell (NT 3.x):
 *
 *   oleaut32  SAFEARRAY (create, destroy, bounds, lock, element access,
 *             redim, copy), SysReAllocString(Len), VariantCopyInd,
 *             VariantChangeType(Ex) between the plain types,
 *             VariantTimeToSystemTime
 *   shell32   SHFileOperation (copy, move, rename, delete - folders too,
 *             wildcards, name lists), ExtractIconExA, SHFormatDrive
 *   oledlg    the OLE dialogs: reported as not available
 *
 * Every function first uses the host's own export when it has one.  The
 * arrays and strings made here use the documented layouts, so the few
 * functions a host with an older OLEAUT32 lacks work on that host's objects.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif

static FARPROC p21(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll);
    if (!m) m = rexsh_host_lib(dll);
    return m ? GetProcAddress(m, fn) : NULL;
}
static FARPROC host21(const char *dll, const char *fn)
{   /* the host's export, never REXSHIM's own (which would recurse) */
    FARPROC f = p21(dll, fn);
    HMODULE self = GetModuleHandleA("REXSHIM.DLL");
    MEMORY_BASIC_INFORMATION mi;
    if (f && self && VirtualQuery((LPCVOID)f, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) return NULL;
    return f;
}
#define OA(fn) host21("OLEAUT32.DLL", fn)

/* other batches */
BSTR WINAPI rex_SysAllocStringLen(const OLECHAR *s, UINT n);
BSTR WINAPI rex_SysAllocStringByteLen(LPCSTR s, UINT n);
void WINAPI rex_SysFreeString(BSTR s);
HRESULT WINAPI rex_VariantClear(void *v);
HRESULT WINAPI rex_VariantCopy(void *d, const void *s);

#define E_BADINDEX   ((HRESULT)0x8002000BL)     /* DISP_E_BADINDEX     */
#define E_BADVARTYPE ((HRESULT)0x80020008L)     /* DISP_E_BADVARTYPE   */
#define E_TYPEMISM   ((HRESULT)0x80020005L)     /* DISP_E_TYPEMISMATCH */
#define E_OVERFLOW_  ((HRESULT)0x8002000AL)     /* DISP_E_OVERFLOW     */
#define E_ARRAYLOCK  ((HRESULT)0x8002000DL)     /* DISP_E_ARRAYISLOCKED */

/* ======================================================================== */
/*  SAFEARRAY                                                               */
/* ======================================================================== */
typedef struct { ULONG n; LONG lb; } RX_SAB;                 /* SAFEARRAYBOUND */
typedef struct {
    USHORT dims, feat; ULONG cb, locks; void *data; RX_SAB b[1];   /* b[0] is the LAST dimension */
} RX_SA;
#define SA_HIDDEN 16                 /* bytes before the descriptor: a GUID, or the VARTYPE in the last 4 */
#define FADF_AUTO 0x0001
#define FADF_STATIC 0x0002
#define FADF_EMBEDDED 0x0004
#define FADF_FIXEDSIZE 0x0010
#define FADF_HAVEVARTYPE 0x0080
#define FADF_BSTR 0x0100
#define FADF_UNKNOWN 0x0200
#define FADF_DISPATCH 0x0400
#define FADF_VARIANT 0x0800

static ULONG vt_size21(USHORT vt)
{
    switch (vt) {
    case 2: case 11: case 18: return 2;                       /* I2, BOOL, UI2 */
    case 3: case 4: case 10: case 19: case 22: case 23: return 4;   /* I4, R4, ERROR, UI4, INT, UINT */
    case 5: case 6: case 7: case 20: case 21: return 8;       /* R8, CY, DATE, I8, UI8 */
    case 8: case 9: case 13: return sizeof(void *);           /* BSTR, DISPATCH, UNKNOWN */
    case 12: case 14: return 16;                              /* VARIANT, DECIMAL */
    case 16: case 17: return 1;                               /* I1, UI1 */
    }
    return 0;
}
static USHORT vt_feat21(USHORT vt)
{
    return (USHORT)(vt == 8 ? FADF_BSTR : vt == 13 ? FADF_UNKNOWN : vt == 9 ? FADF_DISPATCH : vt == 12 ? FADF_VARIANT : 0);
}
static ULONG sa_count21(const RX_SA *a)
{
    ULONG n = 1; int i;
    if (!a->dims) return 0;
    for (i = 0; i < a->dims; i++) { if (!a->b[i].n) return 0; n *= a->b[i].n; }
    return n;
}
/* release what `count` elements starting at p own */
static void sa_release21(const RX_SA *a, BYTE *p, ULONG count)
{
    ULONG i;
    if (!p) return;
    if (a->feat & FADF_BSTR) for (i = 0; i < count; i++) { BSTR s = ((BSTR *)p)[i]; if (s) rex_SysFreeString(s); }
    else if (a->feat & (FADF_UNKNOWN | FADF_DISPATCH)) for (i = 0; i < count; i++) {
        void **u = ((void ***)p)[i];
        if (u) ((ULONG (WINAPI *)(void *))(*(void ***)u)[2])(u);
    } else if (a->feat & FADF_VARIANT) for (i = 0; i < count; i++) rex_VariantClear(p + i * 16);
}

REXAPI HRESULT WINAPI rex_SafeArrayAllocDescriptor(UINT dims, RX_SA **out)
{
    typedef HRESULT (WINAPI *P)(UINT, RX_SA **);
    P h = (P)OA("SafeArrayAllocDescriptor");
    BYTE *m; ULONG sz;
    if (h) return h(dims, out);
    if (!out || !dims || dims > 65535) return E_INVALIDARG;
    sz = SA_HIDDEN + (ULONG)sizeof(RX_SA) + (dims - 1) * (ULONG)sizeof(RX_SAB);
    m = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sz);
    if (!m) { *out = NULL; return E_OUTOFMEMORY; }
    *out = (RX_SA *)(m + SA_HIDDEN);
    (*out)->dims = (USHORT)dims;
    return S_OK;
}
REXAPI HRESULT WINAPI rex_SafeArrayAllocDescriptorEx(USHORT vt, UINT dims, RX_SA **out)
{
    typedef HRESULT (WINAPI *P)(USHORT, UINT, RX_SA **);
    P h = (P)OA("SafeArrayAllocDescriptorEx");
    HRESULT hr;
    if (h) return h(vt, dims, out);
    hr = rex_SafeArrayAllocDescriptor(dims, out);
    if (hr >= 0) {
        (*out)->cb = vt_size21(vt);
        (*out)->feat = (USHORT)(vt_feat21(vt) | FADF_HAVEVARTYPE);
        ((DWORD *)*out)[-1] = vt;
    }
    return hr;
}
REXAPI HRESULT WINAPI rex_SafeArrayAllocData(RX_SA *a)
{
    typedef HRESULT (WINAPI *P)(RX_SA *);
    P h = (P)OA("SafeArrayAllocData");
    ULONG n;
    if (h) return h(a);
    if (!a) return E_INVALIDARG;
    n = sa_count21(a) * a->cb;
    a->data = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n ? n : 1);
    return a->data ? S_OK : E_OUTOFMEMORY;
}
REXAPI RX_SA *WINAPI rex_SafeArrayCreate(USHORT vt, UINT dims, RX_SAB *bounds)
{
    typedef RX_SA *(WINAPI *P)(USHORT, UINT, RX_SAB *);
    P h = (P)OA("SafeArrayCreate");
    RX_SA *a; UINT i;
    if (h) return h(vt, dims, bounds);
    if (!bounds || !vt_size21(vt)) return NULL;
    if (rex_SafeArrayAllocDescriptorEx(vt, dims, &a) < 0) return NULL;
    for (i = 0; i < dims; i++) a->b[dims - 1 - i] = bounds[i];           /* stored last dimension first */
    if (rex_SafeArrayAllocData(a) < 0) { HeapFree(GetProcessHeap(), 0, (BYTE *)a - SA_HIDDEN); return NULL; }
    return a;
}
REXAPI RX_SA *WINAPI rex_SafeArrayCreateVector(USHORT vt, LONG lb, ULONG n)
{
    typedef RX_SA *(WINAPI *P)(USHORT, LONG, ULONG);
    P h = (P)OA("SafeArrayCreateVector");
    RX_SAB b;
    if (h) return h(vt, lb, n);
    b.n = n; b.lb = lb;
    return rex_SafeArrayCreate(vt, 1, &b);
}
REXAPI HRESULT WINAPI rex_SafeArrayDestroyData(RX_SA *a)
{
    typedef HRESULT (WINAPI *P)(RX_SA *);
    P h = (P)OA("SafeArrayDestroyData");
    if (h) return h(a);
    if (!a) return S_OK;
    if (a->locks) return E_ARRAYLOCK;
    if (a->data) {
        sa_release21(a, (BYTE *)a->data, sa_count21(a));
        if (!(a->feat & (FADF_AUTO | FADF_STATIC | FADF_EMBEDDED))) { HeapFree(GetProcessHeap(), 0, a->data); a->data = NULL; }
    }
    return S_OK;
}
REXAPI HRESULT WINAPI rex_SafeArrayDestroyDescriptor(RX_SA *a)
{
    typedef HRESULT (WINAPI *P)(RX_SA *);
    P h = (P)OA("SafeArrayDestroyDescriptor");
    if (h) return h(a);
    if (!a) return S_OK;
    if (a->locks) return E_ARRAYLOCK;
    if (!(a->feat & (FADF_AUTO | FADF_EMBEDDED))) HeapFree(GetProcessHeap(), 0, (BYTE *)a - SA_HIDDEN);
    return S_OK;
}
REXAPI HRESULT WINAPI rex_SafeArrayDestroy(RX_SA *a)
{
    typedef HRESULT (WINAPI *P)(RX_SA *);
    P h = (P)OA("SafeArrayDestroy");
    HRESULT hr;
    if (h) return h(a);
    if (!a) return S_OK;
    hr = rex_SafeArrayDestroyData(a);
    return hr < 0 ? hr : rex_SafeArrayDestroyDescriptor(a);
}
REXAPI UINT WINAPI rex_SafeArrayGetDim(RX_SA *a)
{
    typedef UINT (WINAPI *P)(RX_SA *);
    P h = (P)OA("SafeArrayGetDim");
    if (h) return h(a);
    return a ? a->dims : 0;
}
REXAPI UINT WINAPI rex_SafeArrayGetElemsize(RX_SA *a)
{
    typedef UINT (WINAPI *P)(RX_SA *);
    P h = (P)OA("SafeArrayGetElemsize");
    if (h) return h(a);
    return a ? a->cb : 0;
}
REXAPI HRESULT WINAPI rex_SafeArrayGetLBound(RX_SA *a, UINT dim, LONG *out)
{
    typedef HRESULT (WINAPI *P)(RX_SA *, UINT, LONG *);
    P h = (P)OA("SafeArrayGetLBound");
    if (h) return h(a, dim, out);
    if (!a || !out) return E_INVALIDARG;
    if (dim < 1 || dim > a->dims) return E_BADINDEX;
    *out = a->b[a->dims - dim].lb;
    return S_OK;
}
REXAPI HRESULT WINAPI rex_SafeArrayGetUBound(RX_SA *a, UINT dim, LONG *out)
{
    typedef HRESULT (WINAPI *P)(RX_SA *, UINT, LONG *);
    P h = (P)OA("SafeArrayGetUBound");
    if (h) return h(a, dim, out);
    if (!a || !out) return E_INVALIDARG;
    if (dim < 1 || dim > a->dims) return E_BADINDEX;
    *out = a->b[a->dims - dim].lb + (LONG)a->b[a->dims - dim].n - 1;
    return S_OK;
}
REXAPI HRESULT WINAPI rex_SafeArrayLock(RX_SA *a)
{
    typedef HRESULT (WINAPI *P)(RX_SA *);
    P h = (P)OA("SafeArrayLock");
    if (h) return h(a);
    if (!a) return E_INVALIDARG;
    InterlockedIncrement((LONG *)&a->locks);
    return S_OK;
}
REXAPI HRESULT WINAPI rex_SafeArrayUnlock(RX_SA *a)
{
    typedef HRESULT (WINAPI *P)(RX_SA *);
    P h = (P)OA("SafeArrayUnlock");
    if (h) return h(a);
    if (!a) return E_INVALIDARG;
    if (!a->locks) return E_UNEXPECTED;
    InterlockedDecrement((LONG *)&a->locks);
    return S_OK;
}
REXAPI HRESULT WINAPI rex_SafeArrayAccessData(RX_SA *a, void **out)
{
    typedef HRESULT (WINAPI *P)(RX_SA *, void **);
    P h = (P)OA("SafeArrayAccessData");
    if (h) return h(a, out);
    if (!a || !out) return E_INVALIDARG;
    rex_SafeArrayLock(a);
    *out = a->data;
    return S_OK;
}
REXAPI HRESULT WINAPI rex_SafeArrayUnaccessData(RX_SA *a)
{
    typedef HRESULT (WINAPI *P)(RX_SA *);
    P h = (P)OA("SafeArrayUnaccessData");
    if (h) return h(a);
    return rex_SafeArrayUnlock(a);
}
/* the address of an element; idx has the leftmost dimension first */
static HRESULT sa_ptr21(RX_SA *a, const LONG *idx, BYTE **out)
{
    ULONG off = 0, mul = 1; int d;
    if (!a || !idx || !out) return E_INVALIDARG;
    if (!a->data) return E_UNEXPECTED;
    for (d = 0; d < a->dims; d++) {                      /* leftmost index varies fastest */
        const RX_SAB *b = &a->b[a->dims - 1 - d];
        LONG i = idx[d] - b->lb;
        if (i < 0 || (ULONG)i >= b->n) return E_BADINDEX;
        off += (ULONG)i * mul; mul *= b->n;
    }
    *out = (BYTE *)a->data + off * a->cb;
    return S_OK;
}
REXAPI HRESULT WINAPI rex_SafeArrayPtrOfIndex(RX_SA *a, LONG *idx, void **out)
{
    typedef HRESULT (WINAPI *P)(RX_SA *, LONG *, void **);
    P h = (P)OA("SafeArrayPtrOfIndex");
    if (h) return h(a, idx, out);
    return sa_ptr21(a, idx, (BYTE **)out);
}
REXAPI HRESULT WINAPI rex_SafeArrayGetElement(RX_SA *a, LONG *idx, void *out)
{
    typedef HRESULT (WINAPI *P)(RX_SA *, LONG *, void *);
    P h = (P)OA("SafeArrayGetElement");
    BYTE *p; HRESULT hr;
    if (h) return h(a, idx, out);
    if (!out) return E_INVALIDARG;
    hr = sa_ptr21(a, idx, &p);
    if (hr < 0) return hr;
    if (a->feat & FADF_BSTR) {
        BSTR s = *(BSTR *)p;
        *(BSTR *)out = s ? rex_SysAllocStringByteLen((LPCSTR)s, ((DWORD *)s)[-1]) : NULL;
        if (s && !*(BSTR *)out) return E_OUTOFMEMORY;
    } else if (a->feat & (FADF_UNKNOWN | FADF_DISPATCH)) {
        void **u = *(void ***)p;
        if (u) ((ULONG (WINAPI *)(void *))(*(void ***)u)[1])(u);
        *(void **)out = u;
    } else if (a->feat & FADF_VARIANT) {
        memset(out, 0, 16);
        return rex_VariantCopy(out, p);
    } else memcpy(out, p, a->cb);
    return S_OK;
}
REXAPI HRESULT WINAPI rex_SafeArrayPutElement(RX_SA *a, LONG *idx, void *in)
{
    typedef HRESULT (WINAPI *P)(RX_SA *, LONG *, void *);
    P h = (P)OA("SafeArrayPutElement");
    BYTE *p; HRESULT hr;
    if (h) return h(a, idx, in);
    hr = sa_ptr21(a, idx, &p);
    if (hr < 0) return hr;
    if (a->feat & FADF_BSTR) {                           /* `in` IS the BSTR */
        BSTR s = (BSTR)in, c = s ? rex_SysAllocStringByteLen((LPCSTR)s, ((DWORD *)s)[-1]) : NULL;
        if (s && !c) return E_OUTOFMEMORY;
        if (*(BSTR *)p) rex_SysFreeString(*(BSTR *)p);
        *(BSTR *)p = c;
    } else if (a->feat & (FADF_UNKNOWN | FADF_DISPATCH)) {  /* `in` IS the interface */
        void **u = (void **)in, **old = *(void ***)p;
        if (u) ((ULONG (WINAPI *)(void *))(*(void ***)u)[1])(u);
        *(void ***)p = u;
        if (old) ((ULONG (WINAPI *)(void *))(*(void ***)old)[2])(old);
    } else if (a->feat & FADF_VARIANT) {
        if (!in) return E_INVALIDARG;
        return rex_VariantCopy(p, in);                   /* clears what was there */
    } else { if (!in) return E_INVALIDARG; memcpy(p, in, a->cb); }
    return S_OK;
}
REXAPI HRESULT WINAPI rex_SafeArrayRedim(RX_SA *a, RX_SAB *nb)
{
    typedef HRESULT (WINAPI *P)(RX_SA *, RX_SAB *);
    P h = (P)OA("SafeArrayRedim");
    ULONG oldn, newn, per; void *d;
    if (h) return h(a, nb);
    if (!a || !nb || !a->dims) return E_INVALIDARG;
    if (a->locks) return E_ARRAYLOCK;
    if (a->feat & FADF_FIXEDSIZE) return E_INVALIDARG;
    oldn = sa_count21(a);
    per = a->b[0].n ? oldn / a->b[0].n : 0;              /* elements per step of the last dimension */
    if (!per) { int i; per = 1; for (i = 1; i < a->dims; i++) per *= a->b[i].n; }
    newn = per * nb->n;
    if (newn < oldn) sa_release21(a, (BYTE *)a->data + newn * a->cb, oldn - newn);
    if (a->data) d = HeapReAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, a->data, newn * a->cb ? newn * a->cb : 1);
    else d = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, newn * a->cb ? newn * a->cb : 1);
    if (!d) return E_OUTOFMEMORY;
    a->data = d; a->b[0] = *nb;
    return S_OK;
}
REXAPI HRESULT WINAPI rex_SafeArrayCopy(RX_SA *a, RX_SA **out)
{
    typedef HRESULT (WINAPI *P)(RX_SA *, RX_SA **);
    P h = (P)OA("SafeArrayCopy");
    RX_SA *c; ULONG n, i; HRESULT hr;
    if (h) return h(a, out);
    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!a) return S_OK;
    hr = rex_SafeArrayAllocDescriptor(a->dims, &c);
    if (hr < 0) return hr;
    memcpy((BYTE *)c - SA_HIDDEN, (BYTE *)a - SA_HIDDEN, SA_HIDDEN);
    c->feat = (USHORT)(a->feat & ~(FADF_AUTO | FADF_STATIC | FADF_EMBEDDED | FADF_FIXEDSIZE));
    c->cb = a->cb;
    memcpy(c->b, a->b, a->dims * sizeof(RX_SAB));
    hr = rex_SafeArrayAllocData(c);
    if (hr < 0) { HeapFree(GetProcessHeap(), 0, (BYTE *)c - SA_HIDDEN); return hr; }
    n = sa_count21(a);
    if (a->data) {
        if (a->feat & FADF_BSTR) for (i = 0; i < n; i++) {
            BSTR s = ((BSTR *)a->data)[i];
            ((BSTR *)c->data)[i] = s ? rex_SysAllocStringByteLen((LPCSTR)s, ((DWORD *)s)[-1]) : NULL;
        } else if (a->feat & (FADF_UNKNOWN | FADF_DISPATCH)) for (i = 0; i < n; i++) {
            void **u = ((void ***)a->data)[i];
            if (u) ((ULONG (WINAPI *)(void *))(*(void ***)u)[1])(u);
            ((void ***)c->data)[i] = u;
        } else if (a->feat & FADF_VARIANT) for (i = 0; i < n; i++) rex_VariantCopy((BYTE *)c->data + i * 16, (BYTE *)a->data + i * 16);
        else memcpy(c->data, a->data, n * a->cb);
    }
    *out = c;
    return S_OK;
}

/* ======================================================================== */
/*  BSTR, VARIANT                                                           */
/* ======================================================================== */
REXAPI int WINAPI rex_SysReAllocStringLen(BSTR *p, const OLECHAR *s, UINT n)
{
    typedef int (WINAPI *P)(BSTR *, const OLECHAR *, UINT);
    P h = (P)OA("SysReAllocStringLen");
    BSTR b;
    if (h) return h(p, s, n);
    if (!p) return FALSE;
    /* s may be the old string itself (growing or shrinking it in place) */
    b = rex_SysAllocStringLen(NULL, n);
    if (!b) return FALSE;
    if (s) memcpy(b, s, n * sizeof(OLECHAR));
    else if (*p) { UINT old = ((DWORD *)*p)[-1] / sizeof(OLECHAR); memcpy(b, *p, (old < n ? old : n) * sizeof(OLECHAR)); }
    b[n] = 0;
    if (*p) rex_SysFreeString(*p);
    *p = b;
    return TRUE;
}
REXAPI int WINAPI rex_SysReAllocString(BSTR *p, const OLECHAR *s)
{
    typedef int (WINAPI *P)(BSTR *, const OLECHAR *);
    P h = (P)OA("SysReAllocString");
    UINT n = 0;
    if (h) return h(p, s);
    if (!p) return FALSE;
    if (!s) { if (*p) rex_SysFreeString(*p); *p = NULL; return TRUE; }
    while (s[n]) n++;
    return rex_SysReAllocStringLen(p, s, n);
}

#define VT_OF(v) (*(USHORT *)(v))
#define V_AT(v, T) (*(T *)((BYTE *)(v) + 8))
REXAPI HRESULT WINAPI rex_VariantCopyInd(void *d, const void *s)
{
    typedef HRESULT (WINAPI *P)(void *, const void *);
    P h = (P)OA("VariantCopyInd");
    USHORT vt; BYTE tmp[16]; const void *ref;
    if (h) return h(d, s);
    if (!d || !s) return E_INVALIDARG;
    vt = VT_OF(s);
    if (!(vt & 0x4000)) return rex_VariantCopy(d, s);       /* not VT_BYREF */
    ref = V_AT(s, void *);
    if (!ref) return E_INVALIDARG;
    vt &= ~0x4000;
    memset(tmp, 0, sizeof tmp);
    if (vt == 12) return rex_VariantCopyInd(d, ref);         /* a reference to a VARIANT */
    VT_OF(tmp) = vt;
    if (vt & 0x2000) V_AT(tmp, void *) = *(void *const *)ref;          /* array */
    else { ULONG n = vt_size21(vt); if (!n) return E_BADVARTYPE; memcpy(tmp + 8, ref, n); }
    if (d == s) { BYTE keep[16]; memcpy(keep, tmp, 16); memset(d, 0, 16); return rex_VariantCopy(d, keep); }
    return rex_VariantCopy(d, tmp);
}

/* variant time: whole days since 1899-12-30 and the time of day as the
 * fraction (for negative values the fraction still counts forward) */
REXAPI int WINAPI rex_VariantTimeToSystemTime(double t, SYSTEMTIME *st)
{
    typedef int (WINAPI *P)(double, SYSTEMTIME *);
    P h = (P)OA("VariantTimeToSystemTime");
    long days, secs, z, era, doe, yoe, doy, mp, y, m; double frac;
    if (h) return h(t, st);
    if (!st || t < -657434.0 || t >= 2958466.0) return FALSE;
    days = (long)t; frac = t - (double)days; if (frac < 0) frac = -frac;
    secs = (long)(frac * 86400.0 + 0.5);
    if (secs >= 86400L) { secs = 0; days += 1; }
    st->wDayOfWeek = (WORD)(((days % 7) + 7 + 6) % 7);       /* day 0 was a Saturday */
    z = days - 25569L + 719468L;                             /* days since 0000-03-01 */
    era = (z >= 0 ? z : z - 146096L) / 146097L;
    doe = z - era * 146097L;
    yoe = (doe - doe / 1460 + doe / 36524L - doe / 146096L) / 365;
    y = yoe + era * 400;
    doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    mp = (5 * doy + 2) / 153;
    m = mp < 10 ? mp + 3 : mp - 9;
    st->wDay = (WORD)(doy - (153 * mp + 2) / 5 + 1);
    st->wMonth = (WORD)m;
    st->wYear = (WORD)(y + (m <= 2 ? 1 : 0));
    st->wHour = (WORD)(secs / 3600); st->wMinute = (WORD)(secs % 3600 / 60); st->wSecond = (WORD)(secs % 60);
    st->wMilliseconds = 0;
    return TRUE;
}

/* VariantChangeType between the plain types: integers, reals, BOOL, BSTR */
static int num_of21(const void *v, double *d)
{
    switch (VT_OF(v)) {
    case 0: *d = 0; return 1;                               /* VT_EMPTY */
    case 2: *d = V_AT(v, short); return 1;
    case 3: case 22: *d = V_AT(v, long); return 1;
    case 4: *d = V_AT(v, float); return 1;
    case 5: case 7: *d = V_AT(v, double); return 1;
    case 11: *d = V_AT(v, short) ? -1 : 0; return 1;
    case 16: *d = V_AT(v, signed char); return 1;
    case 17: *d = V_AT(v, unsigned char); return 1;
    case 18: *d = V_AT(v, unsigned short); return 1;
    case 19: case 23: *d = V_AT(v, unsigned long); return 1;
    case 6: *d = (double)V_AT(v, LONGLONG) / 10000.0; return 1;       /* CY */
    case 20: *d = (double)V_AT(v, LONGLONG); return 1;
    case 21: *d = (double)(LONGLONG)V_AT(v, ULONGLONG); return 1;
    }
    return 0;
}
static int str_num21(BSTR s, double *out)
{
    double v = 0, sc = 1; int neg = 0, any = 0, i = 0, n = s ? (int)(((DWORD *)s)[-1] / 2) : 0;
    while (i < n && (s[i] == ' ' || s[i] == '\t')) i++;
    if (i < n && (s[i] == '-' || s[i] == '+')) neg = s[i++] == '-';
    for (; i < n && s[i] >= '0' && s[i] <= '9'; i++) { v = v * 10 + (s[i] - '0'); any = 1; }
    if (i < n && (s[i] == '.' || s[i] == ',')) for (i++; i < n && s[i] >= '0' && s[i] <= '9'; i++) { sc /= 10; v += (s[i] - '0') * sc; any = 1; }
    if (any && i < n && (s[i] == 'e' || s[i] == 'E')) {
        int en = 0, e = 0; i++;
        if (i < n && (s[i] == '-' || s[i] == '+')) en = s[i++] == '-';
        for (; i < n && s[i] >= '0' && s[i] <= '9'; i++) e = e * 10 + (s[i] - '0');
        while (e-- > 0) v = en ? v / 10 : v * 10;
    }
    while (i < n && (s[i] == ' ' || s[i] == '\t')) i++;
    if (!any || i < n) return 0;
    *out = neg ? -v : v;
    return 1;
}
static BSTR num_str21(double d, int integer)
{
    WCHAR b[48]; int n = 0, i; char a[48];
    if (integer || (d == (double)(long)d && d > -2147483647.0 && d < 2147483647.0)) wsprintfA(a, "%ld", (long)d);
    else {
        /* up to 15 significant digits, no trailing zeros */
        double x = d < 0 ? -d : d; int e10 = 0, k = 0, digs[17], nd = 15, p;
        if (x != 0) { while (x >= 10) { x /= 10; e10++; } while (x < 1) { x *= 10; e10--; } }
        for (i = 0; i < 16; i++) { int g = (int)x; digs[i] = g; x = (x - g) * 10; }
        if (digs[15] >= 5) { for (i = 14; i >= 0; i--) { if (++digs[i] < 10) break; digs[i] = 0; } if (i < 0) { for (i = 14; i > 0; i--) digs[i] = digs[i - 1]; digs[0] = 1; e10++; } }
        while (nd > 1 && digs[nd - 1] == 0) nd--;
        if (d < 0) a[k++] = '-';
        if (e10 >= -5 && e10 < 15) {
            if (e10 < 0) { a[k++] = '0'; a[k++] = '.'; for (p = -1; p > e10; p--) a[k++] = '0'; for (i = 0; i < nd; i++) a[k++] = (char)('0' + digs[i]); }
            else { for (i = 0; i <= e10 || i < nd; i++) { if (i == e10 + 1) a[k++] = '.'; a[k++] = (char)('0' + (i < nd ? digs[i] : 0)); } }
            a[k] = 0;
        } else {
            a[k++] = (char)('0' + digs[0]);
            if (nd > 1) { a[k++] = '.'; for (i = 1; i < nd; i++) a[k++] = (char)('0' + digs[i]); }
            wsprintfA(a + k, "E%c%02d", e10 < 0 ? '-' : '+', e10 < 0 ? -e10 : e10);
        }
    }
    for (i = 0; a[i]; i++) b[n++] = (WCHAR)(unsigned char)a[i];
    return rex_SysAllocStringLen(b, (UINT)n);
}
REXAPI HRESULT WINAPI rex_VariantChangeTypeEx(void *d, const void *s, LCID lcid, USHORT fl, USHORT vt)
{
    typedef HRESULT (WINAPI *P)(void *, const void *, LCID, USHORT, USHORT);
    P h = (P)OA("VariantChangeTypeEx");
    BYTE out[16]; double v = 0; USHORT svt; int isnum;
    if (h) return h(d, s, lcid, fl, vt);
    (void)lcid; (void)fl;
    if (!d || !s) return E_INVALIDARG;
    svt = VT_OF(s);
    if (svt == vt) return d == s ? S_OK : rex_VariantCopy(d, s);
    if ((svt & 0x6000) || (vt & 0x6000)) return E_TYPEMISM;
    memset(out, 0, sizeof out);
    VT_OF(out) = vt;
    isnum = num_of21(s, &v);
    if (!isnum && svt == 8) { if (!str_num21(V_AT(s, BSTR), &v)) {
        /* "True" / "False" for a BOOL */
        BSTR b = V_AT(s, BSTR); int n = b ? (int)(((DWORD *)b)[-1] / 2) : 0;
        if (vt == 11 && n == 4 && (b[0] | 32) == 't') v = -1;
        else if (vt == 11 && n == 5 && (b[0] | 32) == 'f') v = 0;
        else if (vt != 8) return E_TYPEMISM;
    } isnum = 1; }
    else if (!isnum && svt == 1 /* VT_NULL */) return E_TYPEMISM;
    else if (!isnum) return E_BADVARTYPE;
    switch (vt) {
    case 2:  if (v < -32768.5 || v > 32767.5) return E_OVERFLOW_; V_AT(out, short) = (short)(v < 0 ? v - 0.5 : v + 0.5); break;
    case 3: case 22: if (v < -2147483648.5 || v > 2147483647.5) return E_OVERFLOW_; V_AT(out, long) = (long)(v < 0 ? v - 0.5 : v + 0.5); break;
    case 4:  V_AT(out, float) = (float)v; break;
    case 5: case 7: V_AT(out, double) = v; break;
    case 6:  V_AT(out, LONGLONG) = (LONGLONG)(v * 10000.0 + (v < 0 ? -0.5 : 0.5)); break;
    case 11: V_AT(out, short) = (short)(v != 0 ? -1 : 0); break;
    case 16: if (v < -128.5 || v > 127.5) return E_OVERFLOW_; V_AT(out, signed char) = (signed char)(v < 0 ? v - 0.5 : v + 0.5); break;
    case 17: if (v < -0.5 || v > 255.5) return E_OVERFLOW_; V_AT(out, unsigned char) = (unsigned char)(v + 0.5); break;
    case 18: if (v < -0.5 || v > 65535.5) return E_OVERFLOW_; V_AT(out, unsigned short) = (unsigned short)(v + 0.5); break;
    case 19: case 23: if (v < -0.5 || v > 4294967295.5) return E_OVERFLOW_; V_AT(out, unsigned long) = (unsigned long)(v + 0.5); break;
    case 20: V_AT(out, LONGLONG) = (LONGLONG)(v < 0 ? v - 0.5 : v + 0.5); break;
    case 8:
        if (svt == 11) V_AT(out, BSTR) = rex_SysAllocStringLen(V_AT(s, short) ? L"True" : L"False", V_AT(s, short) ? 4 : 5);
        else V_AT(out, BSTR) = num_str21(v, svt != 4 && svt != 5 && svt != 6 && svt != 7);
        if (!V_AT(out, BSTR)) return E_OUTOFMEMORY;
        break;
    default: return E_BADVARTYPE;
    }
    rex_VariantClear(d);
    memcpy(d, out, 16);
    return S_OK;
}
REXAPI HRESULT WINAPI rex_VariantChangeType(void *d, const void *s, USHORT fl, USHORT vt)
{
    typedef HRESULT (WINAPI *P)(void *, const void *, USHORT, USHORT);
    P h = (P)OA("VariantChangeType");
    if (h) return h(d, s, fl, vt);
    return rex_VariantChangeTypeEx(d, s, 0x0400 /* LOCALE_USER_DEFAULT */, fl, vt);
}

/* ======================================================================== */
/*  shell32: file operations without a shell                                */
/* ======================================================================== */
#pragma pack(push, 1)
typedef struct { HWND hwnd; UINT func; LPCWSTR from, to; WORD flags; BOOL aborted; LPVOID maps; LPCWSTR title; } RX_FOPW;
typedef struct { HWND hwnd; UINT func; LPCSTR from, to; WORD flags; BOOL aborted; LPVOID maps; LPCSTR title; } RX_FOPA;
#pragma pack(pop)
#define FOF_MULTIDEST 0x0001
#define FOF_RENAMECOLL 0x0008
#define FOF_NOCONFIRM 0x0010
#define FOF_WANTMAP 0x0020
#define FOF_FILESONLY 0x0080
#define FOF_NOCONFMKDIR 0x0200
#define FOF_NOERRORUI 0x0400
#define FOF_NORECURSION 0x1000

/* what FOF_WANTMAPPINGHANDLE gives back: the names that had to change */
typedef struct { LPVOID o, n; int co, cn; } NM21;
typedef struct { UINT n; NM21 *m; DWORD magic; } NMS21;
#define NM_MAGIC21 0x4D4E5852UL
typedef struct { HWND hwnd; UINT func; WORD flags; int aborted, yesall; DWORD err; NMS21 *maps; } FO21;

static int wlen21(LPCWSTR s) { int n = 0; while (s[n]) n++; return n; }
static void wcpy21(LPWSTR d, LPCWSTR s, int cap) { int i = 0; while (s[i] && i < cap - 1) { d[i] = s[i]; i++; } d[i] = 0; }
static void wjoin21(LPWSTR d, LPCWSTR dir, LPCWSTR name, int cap)
{
    int n; wcpy21(d, dir, cap); n = wlen21(d);
    if (n && d[n - 1] != '\\' && d[n - 1] != '/' && n < cap - 1) { d[n++] = '\\'; d[n] = 0; }
    wcpy21(d + n, name, cap - n);
}
static LPCWSTR wbase21(LPCWSTR p)
{
    LPCWSTR b = p;
    for (; *p; p++) if ((*p == '\\' || *p == '/' || *p == ':') && p[1]) b = p + 1;
    return b;
}
static int wild21(LPCWSTR p) { for (; *p; p++) if (*p == '*' || *p == '?') return 1; return 0; }
static int isdir21(LPCWSTR p) { DWORD a = GetFileAttributesW(p); return a != 0xFFFFFFFFUL && (a & FILE_ATTRIBUTE_DIRECTORY); }
static int exists21(LPCWSTR p) { return GetFileAttributesW(p) != 0xFFFFFFFFUL; }

/* 1 yes, 0 no (skip), -1 cancel */
static int ask21(FO21 *f, LPCWSTR what, LPCWSTR path)
{
    WCHAR m[MAX_PATH + 96]; int r;
    if ((f->flags & FOF_NOCONFIRM) || f->yesall) return 1;
    wcpy21(m, what, 96); wcpy21(m + wlen21(m), path, MAX_PATH);
    r = MessageBoxW(f->hwnd, m, f->func == 3 ? L"Confirm Delete" : L"Confirm Replace", MB_YESNOCANCEL | MB_ICONQUESTION);
    if (r == IDYES) return 1;
    f->aborted = 1;
    return r == IDNO ? 0 : -1;
}
static int del_tree21(FO21 *f, LPCWSTR path)
{
    if (isdir21(path)) {
        WCHAR pat[MAX_PATH], sub[MAX_PATH]; WIN32_FIND_DATAW fd; HANDLE h;
        wjoin21(pat, path, L"*.*", MAX_PATH);
        h = FindFirstFileW(pat, &fd);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                if (fd.cFileName[0] == '.' && (!fd.cFileName[1] || (fd.cFileName[1] == '.' && !fd.cFileName[2]))) continue;
                wjoin21(sub, path, fd.cFileName, MAX_PATH);
                if (!del_tree21(f, sub)) { FindClose(h); return 0; }
            } while (FindNextFileW(h, &fd));
            FindClose(h);
        }
        if (!RemoveDirectoryW(path)) { f->err = GetLastError(); return 0; }
        return 1;
    }
    SetFileAttributesW(path, FILE_ATTRIBUTE_NORMAL);
    if (!DeleteFileW(path)) { f->err = GetLastError(); return 0; }
    return 1;
}
/* a name that does not exist yet: "Copy of X", "Copy (2) of X", ... */
static void fresh21(LPWSTR dst)
{
    WCHAR dir[MAX_PATH], nm[MAX_PATH], t[MAX_PATH]; int k, n;
    if (!exists21(dst)) return;
    wcpy21(dir, dst, MAX_PATH); n = (int)(wbase21(dir) - dir); wcpy21(nm, dir + n, MAX_PATH); dir[n] = 0;
    for (k = 1; k < 1000; k++) {
        WCHAR pre[32];
        if (k == 1) wcpy21(pre, L"Copy of ", 32); else wsprintfW(pre, L"Copy (%d) of ", k);
        wcpy21(t, dir, MAX_PATH); wcpy21(t + wlen21(t), pre, MAX_PATH - wlen21(t)); wcpy21(t + wlen21(t), nm, MAX_PATH - wlen21(t));
        if (!exists21(t)) { wcpy21(dst, t, MAX_PATH); return; }
    }
}
static LPVOID dup21(LPCWSTR s, int cb) { LPVOID p = HeapAlloc(GetProcessHeap(), 0, cb); if (p) memcpy(p, s, cb); return p; }
static void free_maps21(NMS21 *q)
{
    UINT i;
    if (!q) return;
    for (i = 0; i < q->n; i++) { if (q->m[i].o) HeapFree(GetProcessHeap(), 0, q->m[i].o); if (q->m[i].n) HeapFree(GetProcessHeap(), 0, q->m[i].n); }
    if (q->m) HeapFree(GetProcessHeap(), 0, q->m);
    q->magic = 0; HeapFree(GetProcessHeap(), 0, q);
}
/* a free name instead of one that is taken, kept for the caller when he asked for it */
static void newname21(FO21 *f, LPWSTR dst)
{
    WCHAR old[MAX_PATH]; NM21 *m; int co, cn;
    wcpy21(old, dst, MAX_PATH); fresh21(dst);
    if (!(f->flags & FOF_WANTMAP)) return;
    if (!f->maps) { f->maps = (NMS21 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *f->maps); if (!f->maps) return; f->maps->magic = NM_MAGIC21; }
    m = f->maps->m ? (NM21 *)HeapReAlloc(GetProcessHeap(), 0, f->maps->m, (f->maps->n + 1) * sizeof *m) : (NM21 *)HeapAlloc(GetProcessHeap(), 0, sizeof *m);
    if (!m) return;
    f->maps->m = m; m += f->maps->n; co = wlen21(old); cn = wlen21(dst);
    m->o = dup21(old, (co + 1) * 2); m->n = dup21(dst, (cn + 1) * 2); m->co = co; m->cn = cn; f->maps->n++;
}
/* copy or move one file or folder to the exact name dst.  1 done, 0 failed, 2 skipped, -1 cancelled */
static int put21(FO21 *f, LPCWSTR src, LPWSTR dst, int move)
{
    if (isdir21(src)) {
        WCHAR pat[MAX_PATH], s2[MAX_PATH], d2[MAX_PATH]; WIN32_FIND_DATAW fd; HANDLE h;
        if (move && !exists21(dst) && MoveFileW(src, dst)) return 1;        /* same volume: a rename */
        if (!isdir21(dst) && !CreateDirectoryW(dst, NULL)) { f->err = GetLastError(); return 0; }
        if (!(f->flags & FOF_NORECURSION)) {
            wjoin21(pat, src, L"*.*", MAX_PATH);
            h = FindFirstFileW(pat, &fd);
            if (h != INVALID_HANDLE_VALUE) {
                do {
                    int r;
                    if (fd.cFileName[0] == '.' && (!fd.cFileName[1] || (fd.cFileName[1] == '.' && !fd.cFileName[2]))) continue;
                    wjoin21(s2, src, fd.cFileName, MAX_PATH); wjoin21(d2, dst, fd.cFileName, MAX_PATH);
                    r = put21(f, s2, d2, move);
                    if (r <= 0) { FindClose(h); return r; }
                } while (FindNextFileW(h, &fd));
                FindClose(h);
            }
        }
        if (move && !RemoveDirectoryW(src)) { /* something was skipped: it stays */ }
        return 1;
    }
    if (exists21(dst)) {
        int a;
        if (f->flags & FOF_RENAMECOLL) newname21(f, dst);
        else {
            a = ask21(f, L"Replace the existing file?\n\n", dst);
            if (a <= 0) return a < 0 ? -1 : 2;
            SetFileAttributesW(dst, FILE_ATTRIBUTE_NORMAL);
        }
    }
    if (move) {
        if (exists21(dst)) DeleteFileW(dst);
        if (MoveFileW(src, dst)) return 1;
        if (!CopyFileW(src, dst, FALSE)) { f->err = GetLastError(); return 0; }
        SetFileAttributesW(src, FILE_ATTRIBUTE_NORMAL);
        if (!DeleteFileW(src)) { f->err = GetLastError(); return 0; }
        return 1;
    }
    if (!CopyFileW(src, dst, FALSE)) { f->err = GetLastError(); return 0; }
    return 1;
}
/* every folder of a path */
static void mkdirs21(LPCWSTR p)
{
    WCHAR t[MAX_PATH]; int i;
    wcpy21(t, p, MAX_PATH);
    for (i = 3; t[i]; i++) if (t[i] == '\\' || t[i] == '/') { WCHAR c = t[i]; t[i] = 0; CreateDirectoryW(t, NULL); t[i] = c; }
    CreateDirectoryW(t, NULL);
}
static int one21(FO21 *f, LPCWSTR src, LPCWSTR to, int to_is_dir)
{
    WCHAR dst[MAX_PATH]; int r;
    switch (f->func) {
    case 3: /* FO_DELETE */
        r = ask21(f, isdir21(src) ? L"Remove this folder and all its contents?\n\n" : L"Delete this file?\n\n", src);
        if (r <= 0) return r < 0 ? -1 : 2;
        return del_tree21(f, src);
    case 4: /* FO_RENAME */
        if (!to) return 0;
        if (wbase21(to) == to) {                           /* a bare new name: same folder */
            WCHAR dir[MAX_PATH]; int n; wcpy21(dir, src, MAX_PATH); n = (int)(wbase21(dir) - dir); dir[n] = 0;
            wjoin21(dst, dir, to, MAX_PATH);
        } else wcpy21(dst, to, MAX_PATH);
        if (!MoveFileW(src, dst)) { f->err = GetLastError(); return 0; }
        return 1;
    case 1: case 2: /* FO_MOVE, FO_COPY */
        if (!to) return 0;
        if (to_is_dir) wjoin21(dst, to, wbase21(src), MAX_PATH); else wcpy21(dst, to, MAX_PATH);
        if ((f->flags & FOF_RENAMECOLL) && isdir21(src) && exists21(dst)) newname21(f, dst);      /* a folder beside its copy, not into itself */
        return put21(f, src, dst, f->func == 1);
    }
    f->err = ERROR_INVALID_PARAMETER;
    return 0;
}
static int fop21(RX_FOPW *op)
{
    FO21 f; LPCWSTR s, to; int nsrc = 0, to_dir = 0, res = 1;
    if (!op || !op->from || op->func < 1 || op->func > 4) return ERROR_INVALID_PARAMETER;
    memset(&f, 0, sizeof f);
    f.hwnd = op->hwnd; f.func = op->func; f.flags = op->flags;
    op->aborted = FALSE; op->maps = NULL;
    for (s = op->from; *s; s += wlen21(s) + 1) nsrc++;
    to = (op->func == 3) ? NULL : op->to;
    if (to && (op->func == 1 || op->func == 2) && !(op->flags & FOF_MULTIDEST)) {
        /* the destination is a folder when it is one, when several things go
         * there, or when a wildcard does; else it is the new name */
        to_dir = isdir21(to) || nsrc > 1 || wild21(op->from);
        if (to_dir && !isdir21(to)) mkdirs21(to);
        else if (!to_dir) {                                /* make the folders above the new name */
            WCHAR up[MAX_PATH]; int n; wcpy21(up, to, MAX_PATH); n = (int)(wbase21(up) - up);
            if (n > 3) { up[n - 1] = 0; if (!isdir21(up)) mkdirs21(up); }
        }
    }
    for (s = op->from; *s && res > 0; s += wlen21(s) + 1) {
        LPCWSTR dst = to;
        if (wild21(wbase21(s))) {
            WCHAR dir[MAX_PATH], full[MAX_PATH]; WIN32_FIND_DATAW fd; HANDLE h; int n;
            wcpy21(dir, s, MAX_PATH); n = (int)(wbase21(dir) - dir); dir[n] = 0;
            h = FindFirstFileW(s, &fd);
            if (h == INVALID_HANDLE_VALUE) continue;       /* nothing matches: not an error */
            do {
                if (fd.cFileName[0] == '.' && (!fd.cFileName[1] || (fd.cFileName[1] == '.' && !fd.cFileName[2]))) continue;
                if ((f.flags & FOF_FILESONLY) && (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
                wjoin21(full, dir, fd.cFileName, MAX_PATH);
                res = one21(&f, full, dst, 1);
                if (res == 2) res = 1;
            } while (res > 0 && FindNextFileW(h, &fd));
            FindClose(h);
        } else {
            if (!exists21(s)) { f.err = ERROR_FILE_NOT_FOUND; res = 0; break; }
            res = one21(&f, s, dst, to_dir);
            if (res == 2) res = 1;
        }
        if (to && (op->flags & FOF_MULTIDEST)) { to += wlen21(to) + 1; if (!*to) break; }
    }
    op->aborted = f.aborted ? TRUE : FALSE; op->maps = f.maps;
    if (res == 0) {
        if (!(f.flags & FOF_NOERRORUI)) {
            WCHAR m[160];
            wsprintfW(m, L"The operation could not be completed (error %lu).", f.err);
            MessageBoxW(f.hwnd, m, L"Error", MB_OK | MB_ICONSTOP);
        }
        return f.err ? (int)f.err : ERROR_GEN_FAILURE;
    }
    return res < 0 ? 1223 /* ERROR_CANCELLED */ : 0;
}
REXAPI int WINAPI rex_SHFileOperationW(RX_FOPW *op)
{
    typedef int (WINAPI *P)(RX_FOPW *);
    P h = (P)host21("SHELL32.DLL", "SHFileOperationW");
    if (h) return h(op);
    return fop21(op);
}
REXAPI void WINAPI rex_SHFreeNameMappings(HANDLE h)
{
    typedef void (WINAPI *P)(HANDLE); P f;
    if (h && !IsBadReadPtr(h, sizeof(NMS21)) && ((NMS21 *)h)->magic == NM_MAGIC21) { free_maps21((NMS21 *)h); return; }
    f = (P)host21("SHELL32.DLL", "SHFreeNameMappings"); if (h && f) f(h);
}
/* a double-NUL-terminated ANSI list as a wide one */
static LPWSTR wlist21(LPCSTR a)
{
    int n = 0; LPWSTR w;
    if (!a) return NULL;
    while (a[n] || a[n + 1]) n++;
    n += 2;
    w = (LPWSTR)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (n + 1) * sizeof(WCHAR));
    if (w) MultiByteToWideChar(CP_ACP, 0, a, n, w, n);
    return w;
}
REXAPI int WINAPI rex_SHFileOperationA(RX_FOPA *op)
{
    typedef int (WINAPI *P)(RX_FOPA *);
    P h = (P)host21("SHELL32.DLL", "SHFileOperationA");
    RX_FOPW w; int r;
    if (h) return h(op);
    if (!op) return ERROR_INVALID_PARAMETER;
    memset(&w, 0, sizeof w);
    w.hwnd = op->hwnd; w.func = op->func; w.flags = op->flags;
    w.from = wlist21(op->from); w.to = wlist21(op->to);
    r = fop21(&w);
    op->aborted = w.aborted; op->maps = w.maps;
    if (w.maps) {                                          /* the names in the caller's character set */
        NMS21 *q = (NMS21 *)w.maps; UINT i; int k;
        for (i = 0; i < q->n * 2; i++) {
            NM21 *m = &q->m[i / 2]; LPVOID *v = i & 1 ? &m->n : &m->o; int *c = i & 1 ? &m->cn : &m->co, l; LPSTR a;
            if (!*v) continue;
            l = WideCharToMultiByte(CP_ACP, 0, (LPCWSTR)*v, -1, NULL, 0, NULL, NULL); a = (LPSTR)HeapAlloc(GetProcessHeap(), 0, l + 1);
            k = a ? WideCharToMultiByte(CP_ACP, 0, (LPCWSTR)*v, -1, a, l, NULL, NULL) : 0;
            HeapFree(GetProcessHeap(), 0, *v); *v = a; *c = k ? k - 1 : 0;
        }
    }
    if (w.from) HeapFree(GetProcessHeap(), 0, (LPVOID)w.from);
    if (w.to) HeapFree(GetProcessHeap(), 0, (LPVOID)w.to);
    return r;
}
REXAPI HANDLE WINAPI rex_CopyImage(HANDLE h, UINT type, int cx, int cy, UINT fl);   /* shimapi12.c */
UINT WINAPI rex_ExtractIconExW(LPCWSTR file, int idx, HICON *large, HICON *sm, UINT n);
REXAPI UINT WINAPI rex_ExtractIconExA(LPCSTR file, int idx, HICON *large, HICON *sm, UINT n)
{
    typedef UINT (WINAPI *P)(LPCSTR, int, HICON *, HICON *, UINT);
    P h = (P)host21("SHELL32.DLL", "ExtractIconExA"); WCHAR w[MAX_PATH];
    if (h) return h(file, idx, large, sm, n);
    if (!file || !MultiByteToWideChar(CP_ACP, 0, file, -1, w, MAX_PATH)) return 0;
    return rex_ExtractIconExW(w, idx, large, sm, n);
}
/* formatting belongs to the shell; without one: SHFMT_ERROR */
REXAPI DWORD WINAPI rex_SHFormatDrive(HWND h, UINT drive, UINT id, UINT opt)
{
    typedef DWORD (WINAPI *P)(HWND, UINT, UINT, UINT);
    P r = (P)host21("SHELL32.DLL", "SHFormatDrive");
    if (r) return r(h, drive, id, opt);
    return 0xFFFFFFFFUL;
}

/* ======================================================================== */
/*  oledlg: the OLE dialogs do not exist here                               */
/* ======================================================================== */
#define OLEUI_ERR_DIALOGFAILURE 112
#define OD1(name) REXAPI UINT WINAPI rex_##name(LPVOID p) { typedef UINT (WINAPI *P)(LPVOID); P h = (P)host21("OLEDLG.DLL", #name); return h ? h(p) : OLEUI_ERR_DIALOGFAILURE; }
OD1(OleUIInsertObjectA) OD1(OleUIInsertObjectW) OD1(OleUIPasteSpecialA) OD1(OleUIPasteSpecialW)
OD1(OleUIEditLinksA) OD1(OleUIEditLinksW) OD1(OleUIChangeIconA) OD1(OleUIChangeIconW)
OD1(OleUIConvertA) OD1(OleUIConvertW) OD1(OleUIBusyA) OD1(OleUIBusyW)
OD1(OleUIObjectPropertiesA) OD1(OleUIObjectPropertiesW) OD1(OleUIChangeSourceA) OD1(OleUIChangeSourceW)
REXAPI BOOL WINAPI rex_OleUICanConvertOrActivateAs(LPVOID clsid, BOOL link, WORD fmt)
{ typedef BOOL (WINAPI *P)(LPVOID, BOOL, WORD); P h = (P)host21("OLEDLG.DLL", "OleUICanConvertOrActivateAs"); return h ? h(clsid, link, fmt) : FALSE; }
REXAPI BOOL WINAPI rex_OleUIAddVerbMenuA(LPVOID obj, LPCSTR name, HMENU menu, UINT pos, UINT idmin, UINT idmax, BOOL conv, UINT idconv, HMENU *sub)
{
    typedef BOOL (WINAPI *P)(LPVOID, LPCSTR, HMENU, UINT, UINT, UINT, BOOL, UINT, HMENU *);
    P h = (P)host21("OLEDLG.DLL", "OleUIAddVerbMenuA");
    if (h) return h(obj, name, menu, pos, idmin, idmax, conv, idconv, sub);
    if (sub) *sub = NULL;
    return FALSE;
}
REXAPI BOOL WINAPI rex_OleUIAddVerbMenuW(LPVOID obj, LPCWSTR name, HMENU menu, UINT pos, UINT idmin, UINT idmax, BOOL conv, UINT idconv, HMENU *sub)
{
    typedef BOOL (WINAPI *P)(LPVOID, LPCWSTR, HMENU, UINT, UINT, UINT, BOOL, UINT, HMENU *);
    P h = (P)host21("OLEDLG.DLL", "OleUIAddVerbMenuW");
    if (h) return h(obj, name, menu, pos, idmin, idmax, conv, idconv, sub);
    if (sub) *sub = NULL;
    return FALSE;
}
REXAPI BOOL WINAPI rex_OleUIUpdateLinksA(LPVOID cont, HWND parent, LPSTR title, int n)
{ typedef BOOL (WINAPI *P)(LPVOID, HWND, LPSTR, int); P h = (P)host21("OLEDLG.DLL", "OleUIUpdateLinksA"); return h ? h(cont, parent, title, n) : FALSE; }
REXAPI BOOL WINAPI rex_OleUIUpdateLinksW(LPVOID cont, HWND parent, LPWSTR title, int n)
{ typedef BOOL (WINAPI *P)(LPVOID, HWND, LPWSTR, int); P h = (P)host21("OLEDLG.DLL", "OleUIUpdateLinksW"); return h ? h(cont, parent, title, n) : FALSE; }
