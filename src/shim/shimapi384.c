/*
 * shimapi384.c - RetroExtender shim, batch 384: is a server's certificate good?
 *                A second check before Windows Vista
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Programs that bring their own TLS (Steam, Qt, Chromium, .NET's callbacks)
 * ask Windows about the certificate: CertGetCertificateChain.  CRYPT32 of
 * Windows 98 to Server 2003 knows no signature with elliptic curves, and its
 * list of trusted roots ended years ago, so it refuses most servers of today.
 * Measured on XP SP3 with the certificates of Steam's connection servers
 * (Let's Encrypt): "the signature is not valid" (chain status 8) for a good
 * ECDSA signature, "no chain to a trusted root" (10000) for a good RSA one;
 * Steam then says "Could not connect to the Steam network".
 *
 * When the system's answer is one of these - bad signature, unknown root,
 * incomplete chain - the same certificates are checked once more, from the
 * start, by REXNET.DLL: current algorithms, the current list of roots
 * (Mozilla's) together with those of this computer.  Its answer counts, good
 * or bad: a changed certificate, one out of date, one of an unknown issuer
 * stay refused, and so does what the system calls revoked or distrusted, what
 * lies in its store "Disallowed", and everything a program asks with a chain
 * engine of its own (it can have its own list of roots).
 *
 * A program's handles stay the system's: the chain it gets is built here from
 * certificates of the system's CRYPT32, and freed here.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI
typedef ULONG_PTR A;
A WINAPI rexn_CertGetCertificateChain(A, A, A, A, A, A, A, A);        /* shimapi180.c: the system's, else REXNET's */
A WINAPI rexn_CertFreeCertificateChain(A);
A WINAPI rexn_CertDuplicateCertificateChain(A);
HMODULE rexsh_net_module(void); int rexsh_net_own(void) /* shimapi385.c */; int rexsh_oldcrypt(const char *fn); void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

typedef struct { DWORD enc; BYTE *data; DWORD n; void *info; HANDLE store; } CERT;       /* CERT_CONTEXT */
typedef struct { DWORD err, info; } TRUST;
typedef struct { DWORD cb; const CERT *cert; TRUST t; void *rev, *iss, *app; LPCWSTR text; } ELEM;
typedef struct { DWORD cb; TRUST t; DWORD n; ELEM **e; void *list; BOOL fresh; DWORD secs; } SIMPLE;
typedef struct { DWORD cb; TRUST t; DWORD n; SIMPLE **c; DWORD nlow; void *low; BOOL fresh; DWORD secs; } CHAIN;
#define MOST 16                                 /* certificates in one chain */
typedef struct OWN { struct OWN *next; LONG refs; CHAIN ch; SIMPLE s, *ps; ELEM e[MOST], *pe[MOST]; } OWN;

typedef HANDLE (WINAPI *OPEN)(LPCSTR, DWORD, A, DWORD, const void *);
typedef BOOL (WINAPI *CLOSE)(HANDLE, DWORD);
typedef const CERT *(WINAPI *MAKE)(DWORD, const BYTE *, DWORD);
typedef BOOL (WINAPI *DROP)(const CERT *);
typedef BOOL (WINAPI *ADDTO)(HANDLE, const CERT *, DWORD, const CERT **);
typedef const CERT *(WINAPI *ENUM)(HANDLE, const CERT *);
typedef const CERT *(WINAPI *DUP)(const CERT *);
typedef BOOL (WINAPI *CHAINF)(HANDLE, const CERT *, LPFILETIME, HANDLE, void *, DWORD, void *, const CHAIN **);
typedef void (WINAPI *FREEF)(const CHAIN *);
typedef struct { OPEN open; CLOSE close; MAKE make; DROP drop; ADDTO add; ENUM each; DUP dup; CHAINF chain; FREEF free; } LIB;

#define NO_SIGNATURE 0x00000008UL               /* CERT_TRUST_IS_... */
#define NO_ROOT      0x00000020UL
#define NO_CHAIN     0x00010000UL
#define REVOKED      0x00000004UL
#define DISTRUSTED   0x04000000UL
#define ASKS (NO_SIGNATURE | NO_ROOT | NO_CHAIN)

static OWN *g_own; static LONG g_lock;
static void lock384(void) { while (InterlockedExchange(&g_lock, 1)) Sleep(1); }
static void unlock384(void) { InterlockedExchange(&g_lock, 0); }

/* 1: before Windows Vista, and CRYPT32 is the system's (REXNET's needs no second check) */
static int host384(void)
{
    DWORD v = GetVersion(); static int r = -1; char p[MAX_PATH]; UINT n;
    if (r >= 0) return r;
    n = GetSystemDirectoryA(p, MAX_PATH - 16); if (!n || n > MAX_PATH - 16) return 0;
    lstrcpyA(p + n, "\\CRYPT32.DLL");
    return r = LOBYTE(LOWORD(v)) < 6 && GetFileAttributesA(p) != 0xFFFFFFFFUL && !rexsh_oldcrypt("CertOpenStore");
}
static int lib384(LIB *l, HMODULE m)
{
    if (!m) return 0;
    l->open = (OPEN)GetProcAddress(m, "CertOpenStore"); l->close = (CLOSE)GetProcAddress(m, "CertCloseStore"); l->make = (MAKE)GetProcAddress(m, "CertCreateCertificateContext");
    l->drop = (DROP)GetProcAddress(m, "CertFreeCertificateContext"); l->add = (ADDTO)GetProcAddress(m, "CertAddCertificateContextToStore"); l->each = (ENUM)GetProcAddress(m, "CertEnumCertificatesInStore");
    l->dup = (DUP)GetProcAddress(m, "CertDuplicateCertificateContext"); l->chain = (CHAINF)GetProcAddress(m, "CertGetCertificateChain"); l->free = (FREEF)GetProcAddress(m, "CertFreeCertificateChain");
    return l->open && l->close && l->make && l->drop && l->add && l->each && l->dup && l->chain && l->free;
}
/* the system's certificates of a store, into one of REXNET's */
static void take384(const LIB *sys, HANDLE from, const LIB *net, HANDLE to)
{
    const CERT *c = NULL, *k; int n = 0;
    if (!from) return;
    while ((c = sys->each(from, c)) != NULL) {
        if (++n > 256) { sys->drop(c); break; }
        k = net->make(1 /* X509_ASN_ENCODING */, c->data, c->n);
        if (k) { net->add(to, k, 2 /* CERT_STORE_ADD_USE_EXISTING */, NULL); net->drop(k); }
    }
}
/* is a certificate of the chain in this computer's (or user's) list of forbidden ones? */
static int banned384(const LIB *sys, const SIMPLE *s)
{
    HANDLE d = sys->open((LPCSTR)10 /* CERT_STORE_PROV_SYSTEM_W */, 0, 0, 0x0001C000UL /* CURRENT_USER, READONLY, OPEN_EXISTING */, L"Disallowed"); const CERT *c = NULL; DWORD i; int r = 0;
    if (!d) return 0;                                           /* (no such store: nothing is forbidden) */
    while (!r && (c = sys->each(d, c)) != NULL)
        for (i = 0; i < s->n && !r; i++) r = c->n == s->e[i]->cert->n && !memcmp(c->data, s->e[i]->cert->data, c->n);
    if (c) sys->drop(c);
    sys->close(d, 0);
    return r;
}
static void wipe384(const LIB *sys, OWN *o) { DWORD i; for (i = 0; i < o->s.n; i++) if (o->e[i].cert) sys->drop(o->e[i].cert); HeapFree(GetProcessHeap(), 0, o); }
/* REXNET's chain as one of the system's certificates */
static OWN *build384(const LIB *sys, const CERT *leaf, const CHAIN *n)
{
    const SIMPLE *s = n->c[0]; OWN *o; DWORD i;
    if (!s->n || s->n > MOST || (o = (OWN *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *o)) == NULL) return NULL;
    o->refs = 1; o->ps = &o->s;
    o->ch.cb = sizeof(CHAIN); o->ch.t = n->t; o->ch.n = 1; o->ch.c = &o->ps;
    o->s.cb = sizeof(SIMPLE); o->s.t = s->t; o->s.n = s->n; o->s.e = o->pe;
    for (i = 0; i < s->n; i++) {
        o->pe[i] = &o->e[i]; o->e[i].cb = sizeof(ELEM); o->e[i].t = s->e[i]->t;
        o->e[i].cert = i ? sys->make(1, s->e[i]->cert->data, s->e[i]->cert->n) : sys->dup(leaf);
        if (!o->e[i].cert) { wipe384(sys, o); return NULL; }
    }
    return o;
}
/* the certificates checked by REXNET; NULL: it has no better answer than the system */
static OWN *second384(const LIB *sys, const CERT *leaf, LPFILETIME when, HANDLE more, void *para, DWORD flags)
{
    LIB net; HANDLE st; const CERT *l; const CHAIN *c = NULL; OWN *o = NULL;
    if (!lib384(&net, rexsh_net_module())) return NULL;
    st = net.open((LPCSTR)2 /* CERT_STORE_PROV_MEMORY */, 0, 0, 0, NULL); if (!st) return NULL;
    take384(sys, more, &net, st); if (leaf->store != more) take384(sys, leaf->store, &net, st);
    l = net.make(1, leaf->data, leaf->n);
    if (l) {
        if (net.chain(NULL, l, when, st, para, flags, NULL, &c) && c) {
            rexsh_trace("certificate checked again by REXNET", NULL, c->t.err, c->n && c->c[0] ? c->c[0]->n : 0);
            /* (still no chain to a root it trusts: the system's answer says as much) */
            if (c->n == 1 && !(c->t.err & (ASKS | REVOKED | DISTRUSTED)) && !banned384(sys, c->c[0])) o = build384(sys, leaf, c);
            net.free(c);
        }
        net.drop(l);
    }
    net.close(st, 0);
    return o;
}
REXAPI BOOL WINAPI rexd_CertGetCertificateChain(HANDLE engine, const CERT *leaf, LPFILETIME when, HANDLE more, void *para, DWORD flags, void *res, const CHAIN **out)
{
    BOOL r = (BOOL)rexn_CertGetCertificateChain((A)engine, (A)leaf, (A)when, (A)more, (A)para, flags, (A)res, (A)out); LIB sys; OWN *o; DWORD e, st;
    if (!r || !out || !*out || !leaf || (A)engine > 1 /* HCCE_LOCAL_MACHINE */ || !host384() || rexsh_net_own() /* (it was REXNET's) */) return r;
    st = (*out)->t.err;
    if (!(st & ASKS) || (st & (REVOKED | DISTRUSTED))) return r;
    e = GetLastError();
    if (lib384(&sys, GetModuleHandleA("CRYPT32.DLL")) && (o = second384(&sys, leaf, when, more, para, flags)) != NULL) {
        sys.free(*out);
        lock384(); o->next = g_own; g_own = o; unlock384();
        *out = &o->ch;
    }
    SetLastError(e);
    return r;
}
static OWN *mine384(const CHAIN *c) { OWN *o; for (o = g_own; o && &o->ch != c; o = o->next) ; return o; }
REXAPI void WINAPI rexd_CertFreeCertificateChain(const CHAIN *c)
{
    OWN *o, **p; LIB sys; int gone = 0;
    if (c && g_own) {
        lock384(); o = mine384(c);
        if (o && --o->refs == 0) { for (p = &g_own; *p != o; p = &(*p)->next) ; *p = o->next; gone = 1; }
        unlock384();
        if (gone && lib384(&sys, GetModuleHandleA("CRYPT32.DLL"))) wipe384(&sys, o);
        if (o) return;
    }
    rexn_CertFreeCertificateChain((A)c);
}
REXAPI const CHAIN *WINAPI rexd_CertDuplicateCertificateChain(const CHAIN *c)
{
    OWN *o = NULL;
    if (c && g_own) { lock384(); o = mine384(c); if (o) o->refs++; unlock384(); if (o) return c; }
    return (const CHAIN *)rexn_CertDuplicateCertificateChain((A)c);
}
