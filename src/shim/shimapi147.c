/*
 * shimapi147.c - RetroExtender shim, batch 147: "is this machine connected?"
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The network list manager (Windows Vista) is the COM class programs ask
 * whether there is a network and an Internet connection.  Without it Rufus
 * 4.16 says "Unable to connect to the internet - Class not registered" in its
 * log and looks for no update.  Here the class answers what REXSHIM's
 * InternetGetConnectedState finds (an address of the machine's own other than
 * the loopback, shimapi101.c); lists of networks and connections are refused
 * (E_NOTIMPL): the older systems keep no such lists.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

BOOL WINAPI rex_InternetGetConnectedState(LPDWORD fl, DWORD res);               /* shimapi101.c */

static const GUID CLSID147 = { 0xdcb00c01, 0x570f, 0x4a9b, { 0x8d, 0x69, 0x19, 0x9f, 0xdb, 0xa5, 0x72, 0x3b } };
static const GUID IID147 = { 0xdcb00000, 0x570f, 0x4a9b, { 0x8d, 0x69, 0x19, 0x9f, 0xdb, 0xa5, 0x72, 0x3b } };
static const GUID IUNK147 = { 0, 0, 0, { 0xc0, 0, 0, 0, 0, 0, 0, 0x46 } }, IDISP147 = { 0x00020400, 0, 0, { 0xc0, 0, 0, 0, 0, 0, 0, 0x46 } };
typedef struct { const void *const *v; LONG ref; } NLM147;
typedef short VB147;                                                            /* VARIANT_BOOL */
static int geq147(const GUID *a, const GUID *b) { return !memcmp(a, b, sizeof *a); }

static HRESULT WINAPI qi147(NLM147 *t, const GUID *iid, void **out)
{
    if (!out) return E_POINTER;
    if (iid && (geq147(iid, &IID147) || geq147(iid, &IUNK147) || geq147(iid, &IDISP147))) { InterlockedIncrement(&t->ref); *out = t; return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI add147(NLM147 *t) { return (ULONG)InterlockedIncrement(&t->ref); }
static ULONG WINAPI rel147(NLM147 *t) { LONG r = InterlockedDecrement(&t->ref); if (!r) HeapFree(GetProcessHeap(), 0, t); return (ULONG)r; }
static HRESULT WINAPI tic147(NLM147 *t, UINT *n) { (void)t; if (!n) return E_POINTER; *n = 0; return S_OK; }
static HRESULT WINAPI ti147(NLM147 *t, UINT i, LCID l, void **o) { (void)t; (void)i; (void)l; if (o) *o = NULL; return E_NOTIMPL; }
static HRESULT WINAPI ids147(NLM147 *t, const GUID *r, LPWSTR *n, UINT c, LCID l, LONG *d) { (void)t; (void)r; (void)n; (void)c; (void)l; (void)d; return E_NOTIMPL; }
static HRESULT WINAPI inv147(NLM147 *t, LONG id, const GUID *r, LCID l, WORD f, void *p, void *v, void *e, UINT *a) { (void)t; (void)id; (void)r; (void)l; (void)f; (void)p; (void)v; (void)e; (void)a; return E_NOTIMPL; }
static HRESULT WINAPI nets147(NLM147 *t, int f, void **o) { (void)t; (void)f; if (o) *o = NULL; return E_NOTIMPL; }
static HRESULT WINAPI one147(NLM147 *t, GUID g, void **o) { (void)t; (void)g; if (o) *o = NULL; return E_NOTIMPL; }
static HRESULT WINAPI conns147(NLM147 *t, void **o) { (void)t; if (o) *o = NULL; return E_NOTIMPL; }
static HRESULT WINAPI conn147(NLM147 *t, VB147 *b) { (void)t; if (!b) return E_POINTER; *b = rex_InternetGetConnectedState(NULL, 0) ? -1 : 0; return S_OK; }
static HRESULT WINAPI ity147(NLM147 *t, int *c) { (void)t; if (!c) return E_POINTER; *c = rex_InternetGetConnectedState(NULL, 0) ? 0x40 /* NLM_CONNECTIVITY_IPV4_INTERNET */ : 0; return S_OK; }
static HRESULT WINAPI sim147(NLM147 *t, void *i) { (void)t; (void)i; return E_NOTIMPL; }
static HRESULT WINAPI clr147(NLM147 *t) { (void)t; return E_NOTIMPL; }
static const void *const V147[] = { qi147, add147, rel147, tic147, ti147, ids147, inv147, nets147, one147, conns147, one147, conn147, conn147, ity147, sim147, clr147 };

/* called by REXSHIM's class table (shimapi16.c) */
HRESULT rexsh_nlm_create(const GUID *clsid, const GUID *iid, void **out)
{
    NLM147 *t; HRESULT hr;
    if (!geq147(clsid, &CLSID147)) return (HRESULT)0x80040154L;                 /* REGDB_E_CLASSNOTREG: not this one */
    t = (NLM147 *)HeapAlloc(GetProcessHeap(), 0, sizeof *t);
    if (!t) return E_OUTOFMEMORY;
    t->v = V147; t->ref = 1;
    hr = qi147(t, iid, out);
    rel147(t);
    return hr;
}
