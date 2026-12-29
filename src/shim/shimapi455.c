/*
 * shimapi455.c - REXSHIM batch 455: descriptions of the shell's properties, one and in lists
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   propsys  PSGetPropertyDescription, PSGetPropertyDescriptionByName, PSGetPropertyDescriptionListFromString     (Windows Vista)
 *
 * A program names the properties its files have - "prop:System.Author;System.Title" - and hands the list to a dialog for files.
 * Notepad of Windows 11 did not open its "Save as" when the answer was "not available".  The names and numbers are those of shimapi239.c;
 * a description says the key, the canonical name, the kind of value and a label, and "not available" to the rest (grouping, conditions,
 * lists of values), which Windows reads from its own schema files.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#ifndef REXAPI
#define REXAPI
#endif
#define NOTIMPL55 ((HRESULT)0x80004001L)
#define NOFACE55  ((HRESULT)0x80004002L)
#define NOPROP55  ((HRESULT)0x8002802BL)                               /* TYPE_E_ELEMENTNOTFOUND */
typedef struct { GUID f; DWORD pid; } KEY55;
HRESULT WINAPI rex_PSGetPropertyKeyFromName(LPCWSTR n, KEY55 *key); HRESULT WINAPI rex_PSGetNameFromPropertyKey(const KEY55 *key, WCHAR **out);
void *WINAPI rex_CoTaskMemAlloc(SIZE_T n); void WINAPI rex_CoTaskMemFree(void *p); USHORT rexsh_prop_vt(const KEY55 *key);          /* shimapi239.c */
static const GUID I_UNK55 = { 0, 0, 0, { 0xC0,0,0,0,0,0,0,0x46 } }, I_PD55 = { 0x6F79D558, 0x3E96, 0x4549, { 0xA1,0xD1,0x7D,0x75,0xD2,0x28,0x88,0x14 } },
    I_PDL55 = { 0x1F9FC1D0, 0xC39B, 0x4B26, { 0x81,0x7F,0x01,0x19,0x67,0xD3,0x44,0x0E } };
static int eq55(const GUID *a, const GUID *b) { return !memcmp(a, b, sizeof *a); }

/* ---- one ---- */
typedef struct { const void *const *v; LONG ref; KEY55 k; } PD55;
static HRESULT WINAPI d_qi(PD55 *t, const GUID *i, void **o)
{ if (!o) return E_POINTER; *o = NULL; if (!eq55(i, &I_UNK55) && !eq55(i, &I_PD55)) return NOFACE55; t->ref++; *o = t; return S_OK; }
static ULONG WINAPI d_ar(PD55 *t) { InterlockedIncrement(&t->ref); return (ULONG)t->ref; }
static ULONG WINAPI d_rl(PD55 *t) { LONG r = InterlockedDecrement(&t->ref); if (r) return r > 0 ? (ULONG)t->ref : 0; HeapFree(GetProcessHeap(), 0, t); return 0; }
static HRESULT WINAPI d_key(PD55 *t, KEY55 *k) { if (!k) return E_POINTER; *k = t->k; return S_OK; }
static HRESULT WINAPI d_name(PD55 *t, WCHAR **o) { return o ? rex_PSGetNameFromPropertyKey(&t->k, o) : E_POINTER; }
static HRESULT WINAPI d_vt(PD55 *t, USHORT *vt) { if (!vt) return E_POINTER; *vt = rexsh_prop_vt(&t->k); return S_OK; }
static HRESULT WINAPI d_label(PD55 *t, WCHAR **o)                      /* "System.Document.LastAuthor": "Last Author" */
{
    WCHAR *n = NULL, *p, *w; HRESULT hr; int i, k = 0; if (!o) return E_POINTER; *o = NULL; hr = rex_PSGetNameFromPropertyKey(&t->k, &n); if (hr < 0) return hr;
    for (p = n, i = 0; n[i]; i++) if (n[i] == '.') p = n + i + 1;
    w = (WCHAR *)rex_CoTaskMemAlloc((SIZE_T)(lstrlenW(p) * 2 + 1) * sizeof(WCHAR));
    if (w) { for (i = 0; p[i]; i++) { if (i && p[i] >= 'A' && p[i] <= 'Z' && p[i - 1] >= 'a') w[k++] = ' '; w[k++] = p[i]; } w[k] = 0; }
    rex_CoTaskMemFree(n); *o = w; return w ? S_OK : E_OUTOFMEMORY;
}
static HRESULT WINAPI d_text(PD55 *t, void *o) { (void)t; if (o) *(void **)o = NULL; return NOTIMPL55; }                                        /* one pointer */
static HRESULT WINAPI d_flags(PD55 *t, DWORD mask, DWORD *f) { (void)t; (void)mask; if (!f) return E_POINTER; *f = 0; return S_OK; }              /* PDTF_DEFAULT */
static HRESULT WINAPI d_zero(PD55 *t, DWORD *f) { (void)t; if (!f) return E_POINTER; *f = 0; return S_OK; }                                     /* the default of each */
static HRESULT WINAPI d_width(PD55 *t, UINT *n) { (void)t; if (!n) return E_POINTER; *n = 20; return S_OK; }
static HRESULT WINAPI d_reldesc(PD55 *t, const void *a, const void *b, WCHAR **x, WCHAR **y) { (void)t; (void)a; (void)b; if (x) *x = NULL; if (y) *y = NULL; return NOTIMPL55; }
static HRESULT WINAPI d_sortlab(PD55 *t, BOOL down, WCHAR **o) { (void)t; (void)down; if (o) *o = NULL; return NOTIMPL55; }
static HRESULT WINAPI d_cond(PD55 *t, DWORD *a, DWORD *b) { (void)t; if (!a || !b) return E_POINTER; *a = 0; *b = 1; return S_OK; }              /* PDCOT_NONE, COP_EQUAL */
static HRESULT WINAPI d_iface(PD55 *t, const GUID *i, void **o) { (void)t; (void)i; if (o) *o = NULL; return NOFACE55; }
static HRESULT WINAPI d_value(PD55 *t, void *pv) { (void)t; return pv ? S_FALSE : E_POINTER; }                                                  /* taken as it is */
static HRESULT WINAPI d_show(PD55 *t, const void *pv, DWORD f, WCHAR **o) { (void)t; (void)pv; (void)f; if (o) *o = NULL; return NOTIMPL55; }
static const void *const v_pd[] = { d_qi, d_ar, d_rl, d_key, d_name, d_vt, d_label, d_text, d_flags, d_zero, d_width, d_zero, d_zero, d_zero, d_zero, d_reldesc, d_zero, d_sortlab, d_zero, d_cond, d_iface, d_value, d_show, d_value };
static HRESULT one55(const KEY55 *k, const GUID *i, void **o)
{
    WCHAR *n = NULL; PD55 *t; HRESULT hr; if (!o) return E_POINTER; *o = NULL; if (!k || !i) return E_INVALIDARG;
    hr = rex_PSGetNameFromPropertyKey(k, &n); if (hr < 0) return hr; rex_CoTaskMemFree(n);
    if ((t = (PD55 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *t)) == NULL) return E_OUTOFMEMORY;
    t->v = v_pd; t->ref = 1; t->k = *k; hr = d_qi(t, i, o); d_rl(t); return hr;
}
REXAPI HRESULT WINAPI rex_PSGetPropertyDescription(const KEY55 *k, const GUID *i, void **o)
{ typedef HRESULT (WINAPI *P)(const KEY55 *, const GUID *, void **); P f = (P)rexl_proc("PROPSYS.DLL", "PSGetPropertyDescription"); return f ? f(k, i, o) : one55(k, i, o); }
REXAPI HRESULT WINAPI rex_PSGetPropertyDescriptionByName(LPCWSTR n, const GUID *i, void **o)
{
    typedef HRESULT (WINAPI *P)(LPCWSTR, const GUID *, void **); P f = (P)rexl_proc("PROPSYS.DLL", "PSGetPropertyDescriptionByName"); KEY55 k; HRESULT hr; if (f) return f(n, i, o);
    if (!o) return E_POINTER; *o = NULL; hr = rex_PSGetPropertyKeyFromName(n, &k); return hr < 0 ? hr : one55(&k, i, o);
}

/* ---- a list ---- */
typedef struct { const void *const *v; LONG ref; UINT n; KEY55 k[1]; } PL55;
static HRESULT WINAPI l_qi(PL55 *t, const GUID *i, void **o)
{ if (!o) return E_POINTER; *o = NULL; if (!eq55(i, &I_UNK55) && !eq55(i, &I_PDL55)) return NOFACE55; t->ref++; *o = t; return S_OK; }
static ULONG WINAPI l_ar(PL55 *t) { InterlockedIncrement(&t->ref); return (ULONG)t->ref; }
static ULONG WINAPI l_rl(PL55 *t) { LONG r = InterlockedDecrement(&t->ref); if (r) return r > 0 ? (ULONG)t->ref : 0; HeapFree(GetProcessHeap(), 0, t); return 0; }
static HRESULT WINAPI l_count(PL55 *t, UINT *n) { if (!n) return E_POINTER; *n = t->n; return S_OK; }
static HRESULT WINAPI l_at(PL55 *t, UINT k, const GUID *i, void **o) { if (!o) return E_POINTER; *o = NULL; return k < t->n ? one55(&t->k[k], i, o) : E_INVALIDARG; }
static const void *const v_pl[] = { l_qi, l_ar, l_rl, l_count, l_at };
/* "prop:System.Author;~System.Size;*System.Title": signs before a name say how it is shown */
REXAPI HRESULT WINAPI rex_PSGetPropertyDescriptionListFromString(LPCWSTR s, const GUID *i, void **o)
{
    typedef HRESULT (WINAPI *P)(LPCWSTR, const GUID *, void **); P f = (P)rexl_proc("PROPSYS.DLL", "PSGetPropertyDescriptionListFromString");
    static const char pre[] = "prop:"; PL55 *t; UINT n = 1; int k; LPCWSTR p, q; HRESULT hr; WCHAR w[128];
    if (f) return f(s, i, o);
    if (!o) return E_POINTER; *o = NULL; if (!s || !i) return E_INVALIDARG;
    for (k = 0; pre[k] && (s[k] | 32) == (pre[k] | 32); k++) ; if (!pre[k]) s += k;
    for (p = s; *p; p++) if (*p == ';') n++;
    if ((t = (PL55 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *t + n * sizeof(KEY55))) == NULL) return E_OUTOFMEMORY;
    t->v = v_pl; t->ref = 1;
    for (p = s, hr = S_OK; *p && hr >= 0; p = *q ? q + 1 : q) {
        for (q = p; *q && *q != ';'; q++) ;
        while (p < q && !((*p | 32) >= 'a' && (*p | 32) <= 'z')) p++;
        if (p == q) continue;
        for (k = 0; p + k < q && k < 127; k++) w[k] = p[k];
        w[k] = 0; hr = rex_PSGetPropertyKeyFromName(w, &t->k[t->n]);
        if (hr >= 0) t->n++; else { char a[128]; WideCharToMultiByte(CP_ACP, 0, w, -1, a, sizeof a, NULL, NULL); a[127] = 0; rexsh_trace("a property nobody here knows", a, (DWORD)hr, 0); }
    }
    if (hr >= 0) hr = l_qi(t, i, o);
    l_rl(t); return hr;
}
