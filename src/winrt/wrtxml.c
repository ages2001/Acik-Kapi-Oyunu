/*
 * wrtxml.c - RetroExtender's Windows Runtime: Windows.Data.Xml.Dom, and the templates of tiles, toasts and badges
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * A document is a tree of XN; the objects a program holds are handed out for
 * its nodes when they are asked for (the same one for the same node as long
 * as somebody has it) and keep the whole tree alive.  A node put into another
 * document joins the two trees (top()), so nothing is copied and nothing
 * points into freed memory.  Lists of children, attributes and elements by
 * name are looked up again when the tree has changed since, as Windows' are.
 * XPath 1.0 is all there but id(), lang(), translate() and variables.
 * Not done, and said so: entities of a DTD's own, loading from the network.
 */
#include "wrt.h"
#define XD "Windows.Data.Xml.Dom."
enum { X_ELEM = 1, X_ATTR, X_TEXT, X_CDATA, X_EREF, X_ENT, X_PI, X_COMM, X_DOC, X_DTYPE, X_FRAG };     /* NodeType */
typedef struct XT XT; typedef struct XN XN;
struct XT { LONG ref; XT *into, *more; XN *all; DWORD stamp, counted; };                /* into: joined with that one; more: those joined with this */
struct XN { XN *up, *first, *last, *prev, *next, *attr, *chain; XT *t; XN *doc; WO *w; WCHAR *name, *uri, *val; DWORD ord; BYTE kind, full; };      /* full: <a></a>, not <a/> */
int wrt_from_cp(UINT cp, const BYTE *b, int n, WCHAR *w);      /* wrthttp.c */
HRESULT wrt_slurp(HS path, BYTE **b, DWORD *n); HRESULT wrt_spill(HS path, const void *b, DWORD n);     /* wrtstor.c */

#define XE_CHAR   ((HRESULT)0xC00CE508L)                      /* the numbers Windows' parser gives */
#define XE_TAG    ((HRESULT)0xC00CE56DL)
#define XE_OPEN   ((HRESULT)0xC00CE553L)
#define XE_TWO    ((HRESULT)0xC00CE555L)
#define XE_TOP    ((HRESULT)0xC00CE556L)
#define XE_EMPTY  ((HRESULT)0xC00CE558L)
#define XE_ENT    ((HRESULT)0xC00CE00DL)
#define XE_DTD    ((HRESULT)0xC00CE584L)

/* ---- strings ---------------------------------------------------------------------------------------- */
static WCHAR *wdup(const WCHAR *s, int n) { WCHAR *d; if (n < 0) n = s ? lstrlenW(s) : 0; if ((d = (WCHAR *)wrt_alloc(n * 2 + 2)) != NULL) { if (n) memcpy(d, s, n * 2); d[n] = 0; } return d; }
static WCHAR *wa(const char *s) { int i, n = lstrlenA(s); WCHAR *d = (WCHAR *)wrt_alloc(n * 2 + 2); if (d) for (i = 0; i <= n; i++) d[i] = (WCHAR)(BYTE)s[i]; return d; }
static int wsame(const WCHAR *a, const WCHAR *b) { if (!a || !b) return (!a || !*a) && (!b || !*b); while (*a && *a == *b) { a++; b++; } return *a == *b; }
static int wis(const WCHAR *a, const char *b) { if (!a) return !*b; while (*a && *a == (WCHAR)(BYTE)*b) { a++; b++; } return *a == (WCHAR)(BYTE)*b; }
static int wnis(const WCHAR *a, const char *b, int n) { int i; for (i = 0; i < n; i++) if (a[i] != (WCHAR)(BYTE)b[i]) return 0; return 1; }
static const WCHAR *local(const WCHAR *n) { const WCHAR *p; for (p = n; p && *p; p++) if (*p == ':') return p + 1; return n; }
static int space(WCHAR c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }
static int namech(WCHAR c, int first) { return c >= 0x80 || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || (!first && ((c >= '0' && c <= '9') || c == '-' || c == '.')); }
typedef struct { WCHAR *b; DWORD n, cap; int bad; } XB;
static void xb(XB *o, const WCHAR *s, int n)
{
    if (n < 0) n = s ? lstrlenW(s) : 0;
    if (o->n + n + 1 > o->cap) { DWORD c = (o->n + n + 1) * 2 + 64; WCHAR *d = (WCHAR *)wrt_alloc(c * 2); if (!d) { o->bad = 1; return; } if (o->n) memcpy(d, o->b, o->n * 2); wrt_free(o->b); o->b = d; o->cap = c; }
    if (n) memcpy(o->b + o->n, s, n * 2);
    o->n += n; o->b[o->n] = 0;
}
static void xba(XB *o, const char *s) { WCHAR w[64]; int i; for (i = 0; s[i] && i < 63; i++) w[i] = (WCHAR)(BYTE)s[i]; xb(o, w, i); }
static HS xb_hs(XB *o) { HS h = o->bad ? NULL : hs_new(o->b, (int)o->n); wrt_free(o->b); memset(o, 0, sizeof *o); return h; }

/* ---- the tree --------------------------------------------------------------------------------------------- */
static XT *top(XT *t) { while (t->into) t = t->into; return t; }
static XT *xt_new(void) { XT *t = (XT *)wrt_alloc(sizeof *t); if (t) { memset(t, 0, sizeof *t); t->ref = 1; t->stamp = 1; } return t; }
static void xt_ref(XT *t) { InterlockedIncrement(&top(t)->ref); }
static void xt_rel(XT *t)
{
    XN *n, *k; XT *m; t = top(t); if (InterlockedDecrement(&t->ref) > 0) return;
    for (n = t->all; n; n = k) { k = n->chain; wrt_free(n->name); wrt_free(n->uri); wrt_free(n->val); wrt_free(n); }
    for (; t; t = m) { m = t->more; wrt_free(t); }
}
static void join(XT *a, XT *b)                               /* b's nodes belong to a from now on */
{
    XN *n; XT *m; a = top(a); b = top(b); if (a == b) return;
    if (b->all) { for (n = b->all; n->chain; n = n->chain) ; n->chain = a->all; a->all = b->all; b->all = NULL; }
    for (m = b; m->more; m = m->more) ; m->more = a->more; a->more = b;
    a->ref += b->ref; b->into = a;                           /* (no thread but the program's own uses a document) */
}
static XN *xn_new(XT *t, XN *doc, int kind, WCHAR *name, WCHAR *val)
{
    XN *n = (XN *)wrt_alloc(sizeof *n); if (!n) { wrt_free(name); wrt_free(val); return NULL; }
    memset(n, 0, sizeof *n); t = top(t); n->t = t; n->kind = (BYTE)kind; n->name = name; n->val = val; n->doc = doc ? doc : n; n->chain = t->all; t->all = n;
    return n;
}
static void touch(XN *n) { top(n->t)->stamp++; }
static void cut(XN *n)
{
    XN **a, **b; if (!n->up) return;
    if (n->kind == X_ATTR) { a = &n->up->attr; b = NULL; } else { a = &n->up->first; b = &n->up->last; }
    if (n->prev) n->prev->next = n->next; else *a = n->next;
    if (n->next) n->next->prev = n->prev; else if (b) *b = n->prev;
    n->up = n->prev = n->next = NULL; touch(n);
}
static void hang(XN *up, XN *n, XN *before)
{
    n->up = up; n->next = before;
    if (n->kind == X_ATTR) { XN *l = up->attr; if (!l) { up->attr = n; n->prev = NULL; } else { while (l->next) l = l->next; l->next = n; n->prev = l; } n->next = NULL; }
    else { n->prev = before ? before->prev : up->last; if (n->prev) n->prev->next = n; else up->first = n; if (before) before->prev = n; else up->last = n; }
    touch(up);
}
static void redoc(XN *n, XN *doc) { XN *k; n->doc = doc; for (k = n->attr; k; k = k->next) redoc(k, doc); for (k = n->first; k; k = k->next) redoc(k, doc); }
static XN *next_in(XN *n, XN *base) { if (n->first) return n->first; while (n != base && !n->next) n = n->up; return n == base ? NULL : n->next; }     /* document order */
static XN *attr_of(XN *e, const WCHAR *name) { XN *a; for (a = e->attr; a; a = a->next) if (wsame(a->name, name)) return a; return NULL; }
static XN *attr_ns(XN *e, const WCHAR *uri, const WCHAR *name) { XN *a; for (a = e->attr; a; a = a->next) if (wsame(local(a->name), name) && wsame(a->uri, uri)) return a; return NULL; }
static const WCHAR *ns_of(XN *e, const WCHAR *pre, int n)    /* what a prefix stands for here; NULL: nothing */
{
    static const WCHAR xmlu[] = { 'h','t','t','p',':','/','/','w','w','w','.','w','3','.','o','r','g','/','X','M','L','/','1','9','9','8','/','n','a','m','e','s','p','a','c','e',0 }; XN *a;
    if (n == 3 && wnis(pre, "xml", 3)) return xmlu;
    for (; e; e = e->up) for (a = e->attr; a; a = a->next) if (wnis(a->name, "xmlns", a->name[0] && a->name[1] && a->name[2] && a->name[3] && a->name[4] ? 5 : 1)) {
        if (!n && !a->name[5]) return a->val; if (n && a->name[5] == ':' && lstrlenW(a->name + 6) == n && !memcmp(a->name + 6, pre, n * 2)) return a->val;
    }
    return NULL;
}
static void set_ns(XN *e, XN *n)
{
    const WCHAR *l = local(n->name), *u; int k = (int)(l - n->name); if (k) k--; if (n->kind == X_ATTR && !k) return;
    if (k == 5 && wnis(n->name, "xmlns", 5)) return;
    u = ns_of(e, n->name, k); if (u && *u) n->uri = wdup(u, -1);
}

/* ---- reading --------------------------------------------------------------------------------------------------- */
typedef struct { const WCHAR *p, *e; XT *t; XN *doc; int keep, nodtd; } XP;
static WCHAR *rd_name(XP *x)
{
    const WCHAR *s = x->p; int c = 0;
    if (s >= x->e || !namech(*s, 1)) return NULL;
    while (x->p < x->e && (namech(*x->p, 0) || (*x->p == ':' && !c++ && x->p + 1 < x->e && namech(x->p[1], 1)))) x->p++;
    return wdup(s, (int)(x->p - s));
}
static void ws(XP *x) { while (x->p < x->e && space(*x->p)) x->p++; }
static const WCHAR *upto(XP *x, const char *what) { const WCHAR *p; int n = lstrlenA(what); for (p = x->p; p + n <= x->e; p++) if (wnis(p, what, n)) return p; return NULL; }
static HRESULT rd_ref(XP *x, XB *o)                          /* & ... ; */
{
    const WCHAR *s = ++x->p; int n; DWORD c = 0; WCHAR w[2];
    while (x->p < x->e && *x->p != ';' && x->p - s < 40) x->p++;
    if (x->p >= x->e || *x->p != ';') return XE_CHAR; n = (int)(x->p - s); x->p++;
    if (n > 1 && s[0] == '#') {
        int i = 1, hex = s[1] == 'x'; if (hex) i++; if (i >= n) return XE_CHAR;
        for (; i < n; i++) { WCHAR d = s[i]; if (d >= '0' && d <= '9') d = (WCHAR)(d - '0'); else if (hex && (d | 32) >= 'a' && (d | 32) <= 'f') d = (WCHAR)((d | 32) - 'a' + 10); else return XE_CHAR; c = c * (hex ? 16 : 10) + d; if (c > 0x10FFFF) return XE_CHAR; }
        if (!c) return XE_CHAR;
        if (c >= 0x10000) { w[0] = (WCHAR)(0xD7C0 + (c >> 10)); w[1] = (WCHAR)(0xDC00 + (c & 1023)); xb(o, w, 2); return S_OK; }
    } else if (n == 2 && wnis(s, "lt", 2)) c = '<'; else if (n == 2 && wnis(s, "gt", 2)) c = '>'; else if (n == 3 && wnis(s, "amp", 3)) c = '&'; else if (n == 4 && wnis(s, "quot", 4)) c = '"'; else if (n == 4 && wnis(s, "apos", 4)) c = '\''; else return XE_ENT;
    w[0] = (WCHAR)c; xb(o, w, 1);
    return S_OK;
}
static void line_ends(WCHAR *s) { WCHAR *d = s; for (; *s; s++) { if (*s == '\r') { if (s[1] == '\n') continue; *d++ = '\n'; } else *d++ = *s; } *d = 0; }
static HRESULT rd_attr(XP *x, XN *e)
{
    WCHAR *n = rd_name(x), q; XB v; HRESULT hr = S_OK; XN *a; const WCHAR *s; if (!n) return XE_CHAR;
    memset(&v, 0, sizeof v); xb(&v, n, 0); ws(x); if (x->p >= x->e || *x->p != '=') { wrt_free(n); wrt_free(v.b); return XE_CHAR; } x->p++; ws(x);
    if (x->p >= x->e || (*x->p != '"' && *x->p != '\'')) { wrt_free(n); wrt_free(v.b); return XE_CHAR; } q = *x->p++;
    for (;;) {
        s = x->p; while (x->p < x->e && *x->p != q && *x->p != '&' && *x->p != '<' && !space(*x->p)) x->p++;
        if (x->p > s) xb(&v, s, (int)(x->p - s)); if (x->p >= x->e || *x->p == '<') { hr = XE_CHAR; break; }
        if (*x->p == q) { x->p++; break; }
        if (*x->p == '&') { if (FAILED(hr = rd_ref(x, &v))) break; } else { WCHAR sp = ' '; if (*x->p == '\r' && x->p + 1 < x->e && x->p[1] == '\n') x->p++; x->p++; xb(&v, &sp, 1); }
    }
    if (SUCCEEDED(hr) && attr_of(e, n)) hr = XE_CHAR;
    if (FAILED(hr) || v.bad) { wrt_free(n); wrt_free(v.b); return FAILED(hr) ? hr : E_OUTOFMEMORY; }
    if ((a = xn_new(x->t, x->doc, X_ATTR, n, v.b)) == NULL) return E_OUTOFMEMORY; hang(e, a, NULL);
    return S_OK;
}
static HRESULT rd_all(XP *x)
{
    XN *at = x->doc, *n, *a; WCHAR *name; const WCHAR *s; HRESULT hr; int roots = 0;
    if (x->p < x->e && *x->p == 0xFEFF) x->p++;
    while (x->p < x->e) {
        if (*x->p != '<') {                                  /* text up to the next < */
            XB o; int only = 1; memset(&o, 0, sizeof o); xb(&o, x->p, 0);
            while (x->p < x->e && *x->p != '<') {
                if (*x->p == '&') { only = 0; if (FAILED(hr = rd_ref(x, &o))) { wrt_free(o.b); return hr; } continue; }
                for (s = x->p; x->p < x->e && *x->p != '<' && *x->p != '&'; x->p++) if (!space(*x->p)) { only = 0; if (*x->p < 32) { wrt_free(o.b); return XE_CHAR; } }
                xb(&o, s, (int)(x->p - s));
            }
            if (o.bad) return E_OUTOFMEMORY;
            if (at == x->doc) { wrt_free(o.b); if (!only) return XE_TOP; continue; }
            if (only && !x->keep) { XN *u; int k = 0; for (u = at; u && u->kind == X_ELEM; u = u->up) for (a = u->attr; a; a = a->next) if (wis(a->name, "xml:space")) { k = wis(a->val, "preserve"); u = x->doc; break; } if (!k) { wrt_free(o.b); at->full = 1; continue; } }
            line_ends(o.b); if ((n = xn_new(x->t, x->doc, X_TEXT, NULL, o.b)) == NULL) return E_OUTOFMEMORY; hang(at, n, NULL);
            continue;
        }
        x->p++; if (x->p >= x->e) return XE_CHAR;
        if (*x->p == '/') {
            x->p++; name = rd_name(x); if (!name) return XE_CHAR; ws(x);
            if (at == x->doc || !wsame(name, at->name)) { wrt_free(name); return XE_TAG; } wrt_free(name);
            if (x->p >= x->e || *x->p != '>') return XE_CHAR; x->p++; at->full = 1; at = at->up;
        } else if (*x->p == '?') {
            x->p++; name = rd_name(x); if (!name) return XE_CHAR; ws(x); if ((s = upto(x, "?>")) == NULL) { wrt_free(name); return XE_CHAR; }
            if ((n = xn_new(x->t, x->doc, X_PI, name, wdup(x->p, (int)(s - x->p)))) == NULL) return E_OUTOFMEMORY; hang(at, n, NULL); x->p = s + 2;
        } else if (x->e - x->p >= 3 && wnis(x->p, "!--", 3)) {
            x->p += 3; if ((s = upto(x, "-->")) == NULL) return XE_CHAR; if ((n = xn_new(x->t, x->doc, X_COMM, NULL, wdup(x->p, (int)(s - x->p)))) == NULL) return E_OUTOFMEMORY; line_ends(n->val); hang(at, n, NULL); x->p = s + 3;
        } else if (x->e - x->p >= 8 && wnis(x->p, "![CDATA[", 8)) {
            if (at == x->doc) return XE_TOP; x->p += 8; if ((s = upto(x, "]]>")) == NULL) return XE_CHAR; if ((n = xn_new(x->t, x->doc, X_CDATA, NULL, wdup(x->p, (int)(s - x->p)))) == NULL) return E_OUTOFMEMORY; line_ends(n->val); hang(at, n, NULL); x->p = s + 3;
        } else if (x->e - x->p >= 8 && wnis(x->p, "!DOCTYPE", 8)) {
            int in = 0; WCHAR q = 0; if (x->nodtd) return XE_DTD; if (at != x->doc || roots) return XE_CHAR; x->p += 8; ws(x); name = rd_name(x); if (!name) return XE_CHAR; s = x->p;
            for (; x->p < x->e; x->p++) { if (q) { if (*x->p == q) q = 0; } else if (*x->p == '"' || *x->p == '\'') q = *x->p; else if (*x->p == '[') in++; else if (*x->p == ']') in--; else if (*x->p == '>' && in <= 0) break; }
            if (x->p >= x->e) { wrt_free(name); return XE_CHAR; } if ((n = xn_new(x->t, x->doc, X_DTYPE, name, wdup(s, (int)(x->p - s)))) == NULL) return E_OUTOFMEMORY; hang(at, n, NULL); x->p++;
        } else {
            name = rd_name(x); if (!name) return XE_CHAR; if (at == x->doc && roots++) { wrt_free(name); return XE_TWO; }
            if ((n = xn_new(x->t, x->doc, X_ELEM, name, NULL)) == NULL) return E_OUTOFMEMORY; hang(at, n, NULL);
            for (;;) {
                s = x->p; ws(x); if (x->p >= x->e) return XE_CHAR;
                if (*x->p == '>') { x->p++; at = n; break; }
                if (*x->p == '/') { x->p++; if (x->p >= x->e || *x->p != '>') return XE_CHAR; x->p++; break; }
                if (s == x->p) return XE_CHAR; if (FAILED(hr = rd_attr(x, n))) return hr;
            }
            set_ns(n, n); for (a = n->attr; a; a = a->next) set_ns(n, a);
        }
    }
    return at != x->doc ? XE_OPEN : roots ? S_OK : XE_EMPTY;
}
static HRESULT xload(XN *doc, const WCHAR *s, int n, WO *set)   /* a document read anew; at an error it is empty */
{
    XP x; HRESULT hr; XN *k; x.p = s; x.e = s + n; x.t = top(doc->t); x.doc = doc; x.keep = set ? wrt_get_i(set, "ElementContentWhiteSpace", 0) : 0; x.nodtd = set ? wrt_get_i(set, "ProhibitDtd", 1) : 1;
    while (doc->first) cut(doc->first);
    hr = rd_all(&x); touch(doc);
    if (FAILED(hr)) { while ((k = doc->first) != NULL) cut(k); if (wrt_tracing) wrt_log("REXWRT XmlDocument: error %08lX at letter %ld", hr, (long)(x.p - s)); return wrt_error(hr, "The XML text is not well-formed."); }
    return S_OK;
}

/* ---- writing ------------------------------------------------------------------------------------------------------- */
static void esc(XB *o, const WCHAR *s, int at)
{
    const WCHAR *f = s;
    for (; s && *s; s++) {
        const char *r = *s == '&' ? "&amp;" : *s == '<' ? "&lt;" : *s == '>' ? "&gt;" : at && *s == '"' ? "&quot;" : at && *s == '\n' ? "&#xA;" : at && *s == '\r' ? "&#xD;" : at && *s == '\t' ? "&#x9;" : NULL;
        if (r) { xb(o, f, (int)(s - f)); xba(o, r); f = s + 1; }
    }
    if (f) xb(o, f, (int)(s - f));
}
static void wr(XB *o, XN *n, int enc)                        /* enc: the encoding stays in the XML declaration (a file) */
{
    XN *k;
    switch (n->kind) {
    case X_TEXT: esc(o, n->val, 0); return;
    case X_CDATA: xba(o, "<![CDATA["); xb(o, n->val, -1); xba(o, "]]>"); return;
    case X_COMM: xba(o, "<!--"); xb(o, n->val, -1); xba(o, "-->"); return;
    case X_ATTR: xb(o, n->name, -1); xba(o, "=\""); esc(o, n->val, 1); xba(o, "\""); return;
    case X_EREF: xba(o, "&"); xb(o, n->name, -1); xba(o, ";"); return;
    case X_DTYPE: xba(o, "<!DOCTYPE "); xb(o, n->name, -1); xb(o, n->val, -1); xba(o, ">"); return;
    case X_PI:
        xba(o, "<?"); xb(o, n->name, -1); if (n->val && *n->val) { WCHAR *v = wdup(n->val, -1), *p, *q; xba(o, " "); if (v && !enc && wis(n->name, "xml")) for (p = v; *p; p++) if (wnis(p, "encoding", p[1] && p[2] && p[3] && p[4] && p[5] && p[6] && p[7] ? 8 : 1) && p[1] == 'n') { WCHAR c; for (q = p; *q && *q != '"' && *q != '\''; q++) ; c = *q; if (*q) for (q++; *q && *q != c; q++) ; if (*q) q++; while (p > v && space(p[-1])) p--; lstrcpyW(p, q); break; } if (v) { int e = lstrlenW(v); while (e && space(v[e - 1])) e--; xb(o, v, e); } wrt_free(v); } xba(o, "?>"); return;
    case X_ELEM:
        xba(o, "<"); xb(o, n->name, -1); for (k = n->attr; k; k = k->next) { xba(o, " "); wr(o, k, enc); }
        if (!n->first && !n->full) { xba(o, "/>"); return; }
        xba(o, ">"); for (k = n->first; k; k = k->next) wr(o, k, enc); xba(o, "</"); xb(o, n->name, -1); xba(o, ">"); return;
    default: for (k = n->first; k; k = k->next) { wr(o, k, enc); if (n->kind == X_DOC && k->kind == X_PI && wis(k->name, "xml")) xba(o, "\r\n"); }
    }
}
static void text_of(XB *o, XN *n) { XN *k; if (n->kind == X_TEXT || n->kind == X_CDATA || n->kind == X_ATTR || n->kind == X_COMM || n->kind == X_PI) { xb(o, n->val, -1); return; } for (k = n->first; k; k = k->next) if (k->kind != X_COMM && k->kind != X_PI) text_of(o, k); }

/* ---- the objects for nodes ------------------------------------------------------------------------------------------- */
static void xn_fin(WO *o) { XN *n = (XN *)o->d; if (n) { n->w = NULL; xt_rel(n->t); } }
static XN *xn_of(void *p) { WO *o = p ? wo_inner(p) : NULL; return o && o->fin == xn_fin ? (XN *)o->d : NULL; }
static HRESULT give(XN *n, void **out, int node)             /* node: as IXmlNode, otherwise the class */
{
    static const char *const c[] = { "", "XmlElement", "XmlAttribute", "XmlText", "XmlCDataSection", "XmlEntityReference", "DtdEntity", "XmlProcessingInstruction", "XmlComment", "XmlDocument", "XmlDocumentType", "XmlDocumentFragment" };
    WO *o; HRESULT hr; char b[80]; if (!out) return E_POINTER; *out = NULL; if (!n) return S_OK;
    if ((o = n->w) != NULL) wo_ref(o);
    else { lstrcpyA(b, XD); lstrcatA(b, c[n->kind]); if ((o = wo_new(b)) == NULL) return E_OUTOFMEMORY; if (n->kind == X_DOC && o->d) xn_fin(o); o->d = n; o->fin = xn_fin; n->w = o; xt_ref(n->t); }
    if (!node) return wo_out(o, out);
    hr = wo_qi(o, wrt_iid(XD "IXmlNode"), out); wo_rel(o);
    return hr;
}
static HRESULT doc_init(WO *o)
{
    XT *t = xt_new(); XN *d = t ? xn_new(t, NULL, X_DOC, NULL, NULL) : NULL; if (!d) return E_OUTOFMEMORY;
    d->w = o; o->d = d; o->fin = xn_fin;
    return S_OK;
}
static XN *mk(XN *doc, int kind, HS name, HS val) { UINT n; const WCHAR *w = name ? hs_raw(name, &n) : NULL, *v = val ? hs_raw(val, NULL) : NULL; return xn_new(doc->t, doc, kind, name ? wdup(w, -1) : NULL, val || (kind != X_ELEM && kind != X_FRAG && kind != X_EREF) ? wdup(v, -1) : NULL); }
static int good_name(HS h) { UINT n; const WCHAR *w = hs_raw(h, &n); XP x; WCHAR *r; int ok; x.p = w; x.e = w + n; r = rd_name(&x); ok = r && x.p == x.e; wrt_free(r); return ok; }
static HS insp_s(void *u) { HS s = NULL; if (u && !wrt_unbox(u, PT_STRING, &s)) s = NULL; return s; }

/* ---- lists ---------------------------------------------------------------------------------------------------------------- */
enum { L_KIDS = 1, L_TAG, L_ATTR, L_FIX };
static int put_n(WO *l, XN *n) { void *u; int ok = 0; if (SUCCEEDED(give(n, &u, 1)) && u) { ok = wv_add(l, &u); RELEASE(u); } return ok; }
static void refill(WO *l)
{
    int what = wrt_get_i(l, "*what", 0); XN *b, *k; HS tag; const WCHAR *w; void *u;
    if (what == L_FIX || (u = wrt_get_o(l, "*base")) == NULL || (b = xn_of(u)) == NULL || (DWORD)wrt_get_i(l, "*stamp", 0) == top(b->t)->stamp) return;
    wv_clear(l); wrt_put_i(l, "*stamp", (int)top(b->t)->stamp);
    if (what == L_KIDS) for (k = b->first; k; k = k->next) put_n(l, k);
    if (what == L_ATTR) for (k = b->attr; k; k = k->next) put_n(l, k);
    if (what == L_TAG) { tag = wrt_get_s(l, "*tag"); w = hs_raw(tag, NULL); for (k = b; k; k = next_in(k, b)) if (k != b && k->kind == X_ELEM && (wis(w, "*") || wsame(k->name, w))) put_n(l, k); }
}
static WO *list_new(XN *b, int what, HS tag)
{
    WO *l = wo_new(what == L_ATTR ? XD "XmlNamedNodeMap" : XD "XmlNodeList"); void *u;
    if (!l) return NULL; wrt_put_i(l, "*what", what); if (tag) wrt_put_s(l, "*tag", tag);
    if (SUCCEEDED(give(b, &u, 1)) && u) { wrt_put_o(l, "*base", u); RELEASE(u); }
    refill(l);
    return l;
}
static HRESULT list_out(XN *b, int what, HS tag, void **out) { WO *l; if (!out) return E_POINTER; *out = NULL; l = list_new(b, what, tag); return l ? wo_out(l, out) : E_OUTOFMEMORY; }
static HRESULT WINAPI li_len(WF *t, UINT *n) { if (!n) return E_POINTER; refill(t->o); *n = wv_n(t->o); return S_OK; }
static HRESULT WINAPI li_item(WF *t, UINT i, void **out) { void *u; if (!out) return E_POINTER; *out = NULL; refill(t->o); if (i >= wv_n(t->o)) return S_OK; u = wv_at(t->o, i); ADDREF(u); *out = u; return S_OK; }

/* ---- XPath ------------------------------------------------------------------------------------------------------------------- */
typedef struct QM { struct QM *next; double x; } QM;
typedef struct { int k; double n; const WCHAR *s; XN **v; int c; } QV;          /* k: 0 nodes, 1 number, 2 string, 3 boolean (n) */
typedef struct { const WCHAR *p; QM *mem; HRESULT hr; XN *n; int pos, size; const WCHAR *ns; int skip; } QX;
static void *qa(QX *q, DWORD n) { QM *m = (QM *)wrt_alloc(sizeof *m + n); if (!m) { q->hr = E_OUTOFMEMORY; return NULL; } m->next = q->mem; q->mem = m; return m + 1; }
static void q_or(QX *q, QV *r);
static void qs(QX *q) { while (space(*q->p)) q->p++; }
static int qt(QX *q, const char *s) { int n = lstrlenA(s), i; qs(q); for (i = 0; i < n; i++) if (q->p[i] != (WCHAR)(BYTE)s[i]) return 0; if (namech((WCHAR)(BYTE)s[0], 1) && namech(q->p[n], 0)) return 0; q->p += n; return 1; }
static void qbad(QX *q) { if (SUCCEEDED(q->hr)) q->hr = (HRESULT)0x80070057L; }
static double q_num(const WCHAR *s)
{
    double v = 0, f = 1; int neg = 0, any = 0; while (space(*s)) s++; if (*s == '-') { neg = 1; s++; }
    for (; *s >= '0' && *s <= '9'; s++, any = 1) v = v * 10 + (*s - '0'); if (*s == '.') for (s++; *s >= '0' && *s <= '9'; s++, any = 1) { f /= 10; v += f * (*s - '0'); }
    while (space(*s)) s++; if (*s || !any) { DWORD nan[2]; nan[0] = 0; nan[1] = 0x7FF80000UL; memcpy(&v, nan, 8); return v; }
    return neg ? -v : v;
}
static int isnanv(double v) { DWORD d[2]; memcpy(d, &v, 8); return (d[1] & 0x7FF00000UL) == 0x7FF00000UL && ((d[1] & 0xFFFFF) || d[0]); }
static int isinfv(double v) { DWORD d[2]; memcpy(d, &v, 8); return (d[1] & 0x7FFFFFFFUL) == 0x7FF00000UL && !d[0]; }
static double q_floor(double v) { double w; if (isnanv(v) || isinfv(v) || v > 4e18 || v < -4e18) return v; w = (double)(LONGLONG)v; return w > v ? w - 1 : w; }
static const WCHAR *q_text(QX *q, double v)
{
    WCHAR *b = (WCHAR *)qa(q, 80), t[24]; int n = 0, i = 0; LONGLONG w; if (!b) return NULL;
    if (isnanv(v)) { b[0] = 'N'; b[1] = 'a'; b[2] = 'N'; b[3] = 0; return b; } if (v < 0) { b[n++] = '-'; v = -v; } if (v > 4e18) { static const char inf[] = "Infinity"; for (i = 0; i < 9; i++) b[n++] = (WCHAR)inf[i]; return b; }
    w = (LONGLONG)v; v -= (double)w; if (v > 0.9999999999) { w++; v = 0; } do { t[i++] = (WCHAR)('0' + (int)(w % 10)); w /= 10; } while (w); while (i) b[n++] = t[--i];
    if (v > 1e-10) { b[n++] = '.'; v += 5e-11; for (i = 0; i < 10; i++) { int d; v *= 10; d = (int)v; b[n++] = (WCHAR)('0' + d); v -= d; } while (b[n - 1] == '0') n--; if (b[n - 1] == '.') n--; }
    b[n] = 0; return b;
}
static const WCHAR *q_ntext(QX *q, XN *n) { XB o; WCHAR *r; memset(&o, 0, sizeof o); xb(&o, NULL, 0); text_of(&o, n); r = (WCHAR *)qa(q, o.n * 2 + 2); if (r) { if (o.n) memcpy(r, o.b, o.n * 2); r[o.n] = 0; } wrt_free(o.b); return r; }
static const WCHAR *q_str(QX *q, QV *v) { static const WCHAR no[] = { 0 }, t[] = { 't','r','u','e',0 }, f[] = { 'f','a','l','s','e',0 }; const WCHAR *s = v->k == 2 ? v->s : v->k == 1 ? q_text(q, v->n) : v->k == 3 ? (v->n ? t : f) : v->c ? q_ntext(q, v->v[0]) : no; return s ? s : no; }
static double q_dbl(QX *q, QV *v) { return v->k == 1 || v->k == 3 ? v->n : q_num(q_str(q, v)); }
static int q_bool(QV *v) { return v->k == 0 ? v->c > 0 : v->k == 2 ? v->s && *v->s : v->n != 0 && !isnanv(v->n); }
static void number_all(XN *any) { XT *t = top(any->t); XN *r = any, *n, *a; DWORD o = 1; if (t->counted == t->stamp && any->ord) return; while (r->up) r = r->up; for (n = r; n; n = next_in(n, r)) { n->ord = o++; for (a = n->attr; a; a = a->next) a->ord = o++; } t->counted = t->stamp; }
static void q_add(QX *q, QV *r, int *cap, XN *n) { if (r->c >= *cap) { int c = *cap * 2 + 16; XN **v = (XN **)qa(q, c * sizeof *v); if (!v) return; if (r->c) memcpy(v, r->v, r->c * sizeof *v); r->v = v; *cap = c; } r->v[r->c++] = n; }
static void q_sort(QV *r)                                    /* document order, each node once */
{
    int i, j, g; for (g = r->c / 2; g; g /= 2) for (i = g; i < r->c; i++) { XN *x = r->v[i]; for (j = i; j >= g && r->v[j - g]->ord > x->ord; j -= g) r->v[j] = r->v[j - g]; r->v[j] = x; }
    for (i = j = 0; i < r->c; i++) if (!j || r->v[j - 1] != r->v[i]) r->v[j++] = r->v[i]; r->c = j;
}
typedef struct { int axis, kind; const WCHAR *n; int nl; const WCHAR *uri; int any; } QT;      /* a step; kind: 0 a name, 1 node(), else a NodeType */
enum { A_CHILD, A_DESC, A_DESCSELF, A_SELF, A_PARENT, A_ANC, A_ANCSELF, A_NEXTS, A_PREVS, A_ATTR, A_FOLL, A_PREC };
static int q_fits(QT *s, XN *n)
{
    if (s->kind == 1) return 1; if (s->kind == X_TEXT) return n->kind == X_TEXT || n->kind == X_CDATA; if (s->kind) return n->kind == s->kind && (!s->n || (lstrlenW(n->name) == s->nl && !memcmp(n->name, s->n, s->nl * 2)));
    if (n->kind != (s->axis == A_ATTR ? X_ATTR : X_ELEM)) return 0; if (n->kind == X_ATTR && wnis(n->name, "xmlns", lstrlenW(n->name) >= 5 ? 5 : 1) && lstrlenW(n->name) >= 5) return 0;
    if (s->n && !s->any) { const WCHAR *l = local(n->name); return lstrlenW(l) == s->nl && !memcmp(l, s->n, s->nl * 2) && wsame(n->uri, s->uri); }
    return !s->uri || wsame(n->uri, s->uri);
}
static const WCHAR *q_ns(QX *q, const WCHAR *p, int n)       /* "xmlns:a='...' xmlns:b='...'" */
{
    const WCHAR *s = q->ns, *e; WCHAR *r;
    for (; s && *s; s++) if (wnis(s, "xmlns:", lstrlenW(s) >= 6 ? 6 : 1) && lstrlenW(s) >= 6 && !memcmp(s + 6, p, lstrlenW(s + 6) >= n ? n * 2 : 0) && !namech(s[6 + n], 0)) {
        s += 6 + n; while (*s && *s != '\'' && *s != '"') s++; if (!*s) break; for (e = s + 1; *e && *e != *s; e++) ; if ((r = (WCHAR *)qa(q, (DWORD)(e - s) * 2 + 2)) == NULL) return NULL; memcpy(r, s + 1, (e - s - 1) * 2); r[e - s - 1] = 0; return r;
    }
    q->hr = (HRESULT)0x80004005L; return NULL;                /* a prefix nobody has declared */
}
static void q_walk(QX *q, QT *s, XN *n, QV *r, int *cap)     /* in the axis' own order */
{
    XN *k;
#define TRY(x) { if (q_fits(s, (x))) q_add(q, r, cap, (x)); }
    switch (s->axis) {
    case A_CHILD: for (k = n->first; k; k = k->next) TRY(k) break;
    case A_ATTR: for (k = n->attr; k; k = k->next) TRY(k) break;
    case A_SELF: TRY(n) break;
    case A_DESCSELF: TRY(n)                                  /* fall through */
    case A_DESC: if (n->kind != X_ATTR) for (k = next_in(n, n); k; k = next_in(k, n)) TRY(k) break;
    case A_PARENT: if (n->up) TRY(n->up) break;
    case A_ANCSELF: TRY(n)                                   /* fall through */
    case A_ANC: for (k = n->up; k; k = k->up) TRY(k) break;
    case A_NEXTS: if (n->kind != X_ATTR) for (k = n->next; k; k = k->next) TRY(k) break;
    case A_PREVS: if (n->kind != X_ATTR) for (k = n->prev; k; k = k->prev) TRY(k) break;
    case A_FOLL: { XN *t = n->kind == X_ATTR ? n->up : n, *top_ = t; while (top_->up) top_ = top_->up; if (n->kind != X_ATTR) while (t != top_ && !t->next) t = t->up; k = n->kind == X_ATTR ? next_in(t, top_) : t == top_ ? NULL : t->next; for (; k; k = next_in(k, top_)) TRY(k) break; }
    case A_PREC: { XN *u, *t = n->kind == X_ATTR ? n->up : n; for (u = t; u; u = u->up) for (k = u->prev; k; k = k->prev) { XN *d = k; for (;;) { while (d->last) d = d->last; for (;;) { TRY(d) if (d == k) break; if (d->prev) { d = d->prev; break; } d = d->up; } if (d == k) break; } } break; }
    }
#undef TRY
}
static void q_filter(QX *q, QV *r)                           /* [ ... ] behind r, whose order is the axis' */
{
    const WCHAR *in; int i, j; XN *on = q->n; int op = q->pos, os = q->size; QV v;
    while (SUCCEEDED(q->hr) && qt(q, "[")) {
        in = q->p; q->size = r->c;
        for (i = j = 0; i < r->c || !i; i++) { if (i >= r->c) { q->skip++; q->n = on; } else q->n = r->v[i]; q->p = in; q->pos = i + 1; q_or(q, &v); if (i >= r->c) { q->skip--; break; } if (FAILED(q->hr)) break; if (v.k == 1 ? v.n == q->pos : q_bool(&v)) r->v[j++] = r->v[i]; }
        r->c = j; q->n = on; q->pos = op; q->size = os; if (!qt(q, "]")) qbad(q);
    }
}
static void q_step(QX *q, QV *in, QV *out)
{
    static const struct { const char *n; int a; } ax[] = { { "child", A_CHILD }, { "descendant", A_DESC }, { "descendant-or-self", A_DESCSELF }, { "self", A_SELF }, { "parent", A_PARENT }, { "ancestor", A_ANC }, { "ancestor-or-self", A_ANCSELF }, { "following-sibling", A_NEXTS }, { "preceding-sibling", A_PREVS }, { "attribute", A_ATTR }, { "following", A_FOLL }, { "preceding", A_PREC } };
    QT s; int i, cap = 0; const WCHAR *f, *behind; memset(&s, 0, sizeof s); memset(out, 0, sizeof *out); qs(q);
    if (qt(q, "..")) { s.axis = A_PARENT; s.kind = 1; } else if (*q->p == '.') { q->p++; s.axis = A_SELF; s.kind = 1; }
    else {
        if (qt(q, "@")) s.axis = A_ATTR; else for (i = 0; i < 12; i++) { f = q->p; if (qt(q, ax[i].n) && qt(q, "::")) { s.axis = ax[i].a; break; } q->p = f; }
        qs(q); if (*q->p == '*') { q->p++; }
        else {
            f = q->p; if (!namech(*f, 1)) { qbad(q); return; } while (namech(*q->p, 0)) q->p++; s.n = f; s.nl = (int)(q->p - f);
            if (*q->p == ':' && q->p[1] != ':') { s.uri = q_ns(q, f, s.nl); if (FAILED(q->hr)) return; q->p++; if (*q->p == '*') { q->p++; s.any = 1; } else { f = q->p; if (!namech(*f, 1)) { qbad(q); return; } while (namech(*q->p, 0)) q->p++; s.n = f; s.nl = (int)(q->p - f); } }
            else { const WCHAR *b = q->p; if (qt(q, "(")) { s.kind = s.nl == 4 && wnis(f, "node", 4) ? 1 : s.nl == 4 && wnis(f, "text", 4) ? X_TEXT : s.nl == 7 && wnis(f, "comment", 7) ? X_COMM : s.nl == 22 && wnis(f, "processing-instruction", 22) ? X_PI : 0; s.n = NULL; if (!s.kind) { qbad(q); return; } qs(q); if (s.kind == X_PI && (*q->p == '\'' || *q->p == '"')) { WCHAR c = *q->p++; s.n = q->p; while (*q->p && *q->p != c) q->p++; s.nl = (int)(q->p - s.n); if (*q->p) q->p++; } if (!qt(q, ")")) { qbad(q); return; } } else q->p = b; }
        }
    }
    behind = q->p;
    for (i = 0; i < in->c || !i; i++) { QV r; int c = 0, j; memset(&r, 0, sizeof r); if (i < in->c) q_walk(q, &s, in->v[i], &r, &c); q->p = behind; q_filter(q, &r); if (FAILED(q->hr)) return; for (j = 0; j < r.c; j++) q_add(q, out, &cap, r.v[j]); if (i >= in->c) break; }
    q_sort(out);
}
static void q_path(QX *q, QV *r, int from)                   /* from: r has where it begins (a filter), with / or // before the rest */
{
    QV in, o; int cap = 0, deep; XN *n;
    if (!from) {
        memset(r, 0, sizeof *r); r->k = 0; qs(q);
        if (*q->p == '/') { for (n = q->n; n->up; n = n->up) ; q_add(q, r, &cap, n); if (q->p[1] != '/') { q->p++; qs(q); if (!namech(*q->p, 1) && *q->p != '*' && *q->p != '@' && *q->p != '.') return; goto step; } }
        else { q_add(q, r, &cap, q->n); goto step; }
    }
    while (SUCCEEDED(q->hr)) {
        qs(q); if (*q->p != '/') return; q->p++; deep = *q->p == '/'; if (deep) { q->p++; memset(&o, 0, sizeof o); cap = 0; { QT s; int i; memset(&s, 0, sizeof s); s.axis = A_DESCSELF; s.kind = 1; for (i = 0; i < r->c; i++) q_walk(q, &s, r->v[i], &o, &cap); } q_sort(&o); *r = o; r->k = 0; }
step:   in = *r; q_step(q, &in, r); r->k = 0;
    }
}
static void q_call(QX *q, const WCHAR *f, int n, QV *r)      /* behind the ( */
{
    QV a[3]; int c = 0; WCHAR *b; const WCHAR *s, *t; int i;
#define FN(x) (n == sizeof(x) - 1 && wnis(f, x, sizeof(x) - 1))
    XB more; memset(&more, 0, sizeof more);
    if (!qt(q, ")")) { do { QV v; q_or(q, &v); if (FAILED(q->hr)) { wrt_free(more.b); return; } if (FN("concat")) xb(&more, q_str(q, &v), -1); if (c < 3) a[c] = v; c++; } while (qt(q, ",")); if (!qt(q, ")")) { qbad(q); wrt_free(more.b); return; } }
    memset(r, 0, sizeof *r); r->k = 1;
    if (FN("position")) r->n = q->pos; else if (FN("last")) r->n = q->size;
    else if (FN("true")) { r->k = 3; r->n = 1; } else if (FN("false")) r->k = 3;
    else if (FN("count") && c == 1 && a[0].k == 0) r->n = a[0].c;
    else if (FN("sum") && c == 1 && a[0].k == 0) for (i = 0; i < a[0].c; i++) r->n += q_num(q_ntext(q, a[0].v[i]));
    else if (FN("not") && c == 1) { r->k = 3; r->n = !q_bool(&a[0]); } else if (FN("boolean") && c == 1) { r->k = 3; r->n = q_bool(&a[0]); }
    else if (FN("number")) r->n = c ? q_dbl(q, &a[0]) : q_num(q_ntext(q, q->n));
    else if (FN("floor") && c == 1) r->n = q_floor(q_dbl(q, &a[0])); else if (FN("ceiling") && c == 1) r->n = -q_floor(-q_dbl(q, &a[0])); else if (FN("round") && c == 1) r->n = q_floor(q_dbl(q, &a[0]) + 0.5);
    else if (FN("string")) { r->k = 2; r->s = c ? q_str(q, &a[0]) : q_ntext(q, q->n); }
    else if (FN("string-length")) r->n = lstrlenW(c ? q_str(q, &a[0]) : q_ntext(q, q->n));
    else if (FN("name") || FN("local-name") || FN("namespace-uri")) { XN *x = c ? (a[0].k == 0 && a[0].c ? a[0].v[0] : NULL) : q->n; static const WCHAR no[] = { 0 }; r->k = 2; r->s = !x ? no : n == 4 ? x->name : n == 10 ? local(x->name) : x->uri; if (!r->s) r->s = no; }
    else if (FN("concat")) { r->k = 2; b = (WCHAR *)qa(q, more.n * 2 + 2); if (b) { if (more.n) memcpy(b, more.b, more.n * 2); b[more.n] = 0; } r->s = b; }
    else if ((FN("contains") || FN("starts-with") || FN("substring-before") || FN("substring-after")) && c == 2) {
        int l; s = q_str(q, &a[0]); t = q_str(q, &a[1]); l = lstrlenW(t); for (i = 0; s[i] || !l; i++) { int j = 0; while (j < l && s[i + j] == t[j]) j++; if (j == l) break; if (!s[i]) break; } if (l && !s[i]) i = -1;
        if (FN("contains")) { r->k = 3; r->n = i >= 0; } else if (FN("starts-with")) { r->k = 3; r->n = i == 0; } else { r->k = 2; if (i < 0) i = 0, l = lstrlenW(s) + (n == 16 ? -lstrlenW(s) : 0); if (n == 15) { b = (WCHAR *)qa(q, lstrlenW(s) * 2 + 2); if (b) { memcpy(b, s, lstrlenW(s) * 2 + 2); b[i + (l > 0 ? 0 : 0)] = 0; } r->s = b; } else r->s = s + i + l; }
    }
    else if (FN("substring") && c >= 2) { double from, to; int k = 0; s = q_str(q, &a[0]); from = q_floor(q_dbl(q, &a[1]) + 0.5); to = c > 2 ? from + q_floor(q_dbl(q, &a[2]) + 0.5) : 1e18; b = (WCHAR *)qa(q, lstrlenW(s) * 2 + 2); if (b) { for (i = 0; s[i]; i++) if (i + 1 >= from && i + 1 < to) b[k++] = s[i]; b[k] = 0; } r->k = 2; r->s = b; }
    else if (FN("normalize-space")) { int k = 0; s = c ? q_str(q, &a[0]) : q_ntext(q, q->n); b = (WCHAR *)qa(q, lstrlenW(s) * 2 + 2); if (b) { for (i = 0; s[i]; i++) if (!space(s[i])) b[k++] = s[i]; else if (k && b[k - 1] != ' ') b[k++] = ' '; if (k && b[k - 1] == ' ') k--; b[k] = 0; } r->k = 2; r->s = b; }
    else { char m[40]; for (i = 0; i < n && i < 39; i++) m[i] = (char)f[i]; m[i] = 0; wrt_once("XPath: a function that is not there, or its arguments:", m); qbad(q); }
    wrt_free(more.b);
#undef FN
}
static void q_prim(QX *q, QV *r)
{
    const WCHAR *f = (qs(q), q->p), *e; int n; WCHAR *b; memset(r, 0, sizeof *r);
    if (*f == '(') { q->p++; q_or(q, r); if (!qt(q, ")")) qbad(q); }
    else if (*f == '\'' || *f == '"') { for (e = f + 1; *e && *e != *f; e++) ; if (!*e) { qbad(q); return; } n = (int)(e - f - 1); b = (WCHAR *)qa(q, n * 2 + 2); if (!b) return; memcpy(b, f + 1, n * 2); b[n] = 0; r->k = 2; r->s = b; q->p = e + 1; }
    else if ((*f >= '0' && *f <= '9') || (*f == '.' && f[1] >= '0' && f[1] <= '9')) { WCHAR t[40]; for (n = 0; n < 39 && ((f[n] >= '0' && f[n] <= '9') || f[n] == '.'); n++) t[n] = f[n]; t[n] = 0; r->k = 1; r->n = q_num(t); q->p = f + n; }
    else {
        for (e = f; namech(*e, e == f); e++) ; n = (int)(e - f); while (space(*e)) e++;
        if (n && *e == '(' && !(n == 4 && (wnis(f, "node", 4) || wnis(f, "text", 4))) && !(n == 7 && wnis(f, "comment", 7)) && !(n == 22 && wnis(f, "processing-instruction", 22))) { q->p = e + 1; q_call(q, f, n, r); }
        else { q_path(q, r, 0); return; }
    }
    qs(q); if (r->k == 0 && (*q->p == '[' || *q->p == '/')) { q_filter(q, r); q_path(q, r, 1); }
}
static void q_union(QX *q, QV *r) { QV b; int cap, i; q_prim(q, r); while (SUCCEEDED(q->hr) && qt(q, "|")) { q_prim(q, &b); if (r->k || b.k) { qbad(q); return; } cap = r->c; for (i = 0; i < b.c; i++) q_add(q, r, &cap, b.v[i]); q_sort(r); } }
static void q_neg(QX *q, QV *r) { int m = 0, any = 0; while (qt(q, "-")) { m = !m; any = 1; } q_union(q, r); if (any && SUCCEEDED(q->hr)) { double v = q_dbl(q, r); r->k = 1; r->n = m ? -v : v; } }
static void q_mul(QX *q, QV *r) { QV b; q_neg(q, r); while (SUCCEEDED(q->hr)) { int o = qt(q, "*") ? 1 : qt(q, "div") ? 2 : qt(q, "mod") ? 3 : 0; double x, y; if (!o) return; x = q_dbl(q, r); q_neg(q, &b); if (FAILED(q->hr)) return; y = q_dbl(q, &b); r->k = 1; if (o == 1) r->n = x * y; else if (y == 0) { DWORD d[2]; d[0] = 0; d[1] = x == 0 || o == 3 || isnanv(x) ? 0x7FF80000UL : x > 0 ? 0x7FF00000UL : 0xFFF00000UL; memcpy(&r->n, d, 8); } else if (o == 2) r->n = x / y; else { double t = x / y; t = t < 0 ? -q_floor(-t) : q_floor(t); r->n = x - t * y; } } }
static void q_sum(QX *q, QV *r) { QV b; q_mul(q, r); while (SUCCEEDED(q->hr)) { int o = qt(q, "+") ? 1 : qt(q, "-") ? -1 : 0; double x; if (!o) return; x = q_dbl(q, r); q_mul(q, &b); if (FAILED(q->hr)) return; r->n = x + o * q_dbl(q, &b); r->k = 1; } }
static int q_two(double a, double b, int o) { if (isnanv(a) || isnanv(b)) return o == 1; return o == 0 ? a == b : o == 1 ? a != b : o == 2 ? a <= b : o == 3 ? a < b : o == 4 ? a >= b : a > b; }
static int q_cmp(QX *q, QV *a, QV *b, int o)
{
    int i, j;
    if (a->k == 0 && b->k == 0) { for (i = 0; i < a->c; i++) for (j = 0; j < b->c; j++) { const WCHAR *s = q_ntext(q, a->v[i]), *t = q_ntext(q, b->v[j]); if (!s || !t) return 0; if (o < 2 ? wsame(s, t) == !o : q_two(q_num(s), q_num(t), o)) return 1; } return 0; }
    if (b->k == 0) { static const int r[] = { 0, 1, 4, 5, 2, 3 }; return q_cmp(q, b, a, r[o]); }
    if (a->k == 0) { if (b->k == 3) return q_two(q_bool(a), b->n, o); for (i = 0; i < a->c; i++) { const WCHAR *s = q_ntext(q, a->v[i]); if (!s) return 0; if (b->k == 2 && o < 2 ? wsame(s, b->s) == !o : q_two(q_num(s), q_dbl(q, b), o)) return 1; } return 0; }
    if (o < 2) { if (a->k == 3 || b->k == 3) return (q_bool(a) == q_bool(b)) == !o; if (a->k == 2 && b->k == 2) return wsame(a->s, b->s) == !o; }
    return q_two(q_dbl(q, a), q_dbl(q, b), o);
}
static void q_rel(QX *q, QV *r) { QV b; q_sum(q, r); while (SUCCEEDED(q->hr)) { int o = qt(q, "<=") ? 2 : qt(q, "<") ? 3 : qt(q, ">=") ? 4 : qt(q, ">") ? 5 : 0, v; if (!o) return; q_sum(q, &b); if (FAILED(q->hr)) return; v = q_cmp(q, r, &b, o); r->k = 3; r->n = v; } }
static void q_eq(QX *q, QV *r) { QV b; q_rel(q, r); while (SUCCEEDED(q->hr)) { int o = qt(q, "=") ? 0 : qt(q, "!=") ? 1 : -1, v; if (o < 0) return; q_rel(q, &b); if (FAILED(q->hr)) return; v = q_cmp(q, r, &b, o); r->k = 3; r->n = v; } }
static void q_and(QX *q, QV *r) { QV b; q_eq(q, r); while (SUCCEEDED(q->hr) && qt(q, "and")) { q_eq(q, &b); r->n = q_bool(r) && q_bool(&b); r->k = 3; } }
static void q_or(QX *q, QV *r) { QV b; q_and(q, r); while (SUCCEEDED(q->hr) && qt(q, "or")) { q_and(q, &b); r->n = q_bool(r) || q_bool(&b); r->k = 3; } }
static HRESULT xselect(XN *n, HS path, void *ns, int one, void **out)
{
    QX q; QV r; QM *m; HS h = insp_s(ns); HRESULT hr; WO *l; int i;
    if (!out) return E_POINTER; *out = NULL; memset(&q, 0, sizeof q); q.p = hs_raw(path, NULL); q.n = n; q.pos = q.size = 1; q.ns = h ? hs_raw(h, NULL) : NULL;
    top(n->t)->counted = 0; number_all(n); q_or(&q, &r); qs(&q); hr = q.hr; if (SUCCEEDED(hr) && (*q.p || r.k)) hr = E_INVALIDARG;
    if (FAILED(hr)) { char b[120]; hs_to_a(path, b, sizeof b); if (wrt_tracing) wrt_once("XPath not understood:", b); hr = wrt_error(hr, "The XPath expression is not understood."); }
    else if (one) hr = give(r.c ? r.v[0] : NULL, out, 1);
    else if ((l = list_new(n, L_FIX, NULL)) == NULL) hr = E_OUTOFMEMORY;
    else { for (i = 0; i < r.c; i++) put_n(l, r.v[i]); hr = wo_out(l, out); }
    while ((m = q.mem) != NULL) { q.mem = m->next; wrt_free(m); }
    hs_del(h);
    return hr;
}

/* ---- the methods ------------------------------------------------------------------------------------------------------------------- */
#define ME XN *n = (XN *)t->o->d; if (!n) return E_FAIL; if (!out) return E_POINTER
#define ME0 XN *n = (XN *)t->o->d; if (!n) return E_FAIL
static HRESULT sout(const WCHAR *s, HS *out) { *out = s && *s ? hs_new(s, -1) : NULL; return S_OK; }
static HRESULT osout(const WCHAR *s, void **out, int null) { HS h; HRESULT hr; if (!s || (null && !*s)) { *out = NULL; return S_OK; } h = hs_new(s, -1); hr = wrt_box_s(h, out); hs_del(h); return hr; }
static HRESULT setval(XN *n, HS s) { WCHAR *v = wdup(hs_raw(s, NULL), -1); if (!v) return E_OUTOFMEMORY; wrt_free(n->val); n->val = v; touch(n); return S_OK; }
static HRESULT WINAPI no_val(WF *t, void **out) { ME; return osout(n->kind == X_ELEM || n->kind == X_DOC || n->kind == X_FRAG || n->kind == X_DTYPE ? NULL : n->val ? n->val : L"", out, 0); }
static HRESULT WINAPI no_setval(WF *t, void *u) { HS s; HRESULT hr; ME0; if (n->kind == X_ELEM || n->kind == X_DOC || n->kind == X_FRAG) return E_INVALIDARG; s = insp_s(u); hr = setval(n, s); hs_del(s); return hr; }
static HRESULT WINAPI no_type(WF *t, int *out) { ME; *out = n->kind; return S_OK; }
static HRESULT WINAPI no_name(WF *t, HS *out) { ME; *out = hs_a(""); switch (n->kind) { case X_TEXT: *out = hs_a("#text"); break; case X_CDATA: *out = hs_a("#cdata-section"); break; case X_COMM: *out = hs_a("#comment"); break; case X_DOC: *out = hs_a("#document"); break; case X_FRAG: *out = hs_a("#document-fragment"); break; default: return sout(n->name, out); } return S_OK; }
static HRESULT WINAPI no_up(WF *t, void **out) { ME; return give(n->kind == X_ATTR ? NULL : n->up, out, 1); }
static HRESULT WINAPI no_kids(WF *t, void **out) { ME; return list_out(n, L_KIDS, NULL, out); }
static HRESULT WINAPI no_first(WF *t, void **out) { ME; return give(n->first, out, 1); }
static HRESULT WINAPI no_last(WF *t, void **out) { ME; return give(n->last, out, 1); }
static HRESULT WINAPI no_prev(WF *t, void **out) { ME; return give(n->kind == X_ATTR ? NULL : n->prev, out, 1); }
static HRESULT WINAPI no_next(WF *t, void **out) { ME; return give(n->kind == X_ATTR ? NULL : n->next, out, 1); }
static HRESULT WINAPI no_attrs(WF *t, void **out) { ME; if (n->kind != X_ELEM) { *out = NULL; return S_OK; } return list_out(n, L_ATTR, NULL, out); }
static HRESULT WINAPI no_has(WF *t, BYTE *out) { ME; *out = n->first != NULL; return S_OK; }
static HRESULT WINAPI no_doc(WF *t, void **out) { ME; return give(n->kind == X_DOC ? NULL : n->doc, out, 0); }
static int may_hold(XN *up, XN *n)
{
    XN *k; if (n->kind == X_ATTR || n->kind == X_DOC) return 0; if (up->kind != X_ELEM && up->kind != X_DOC && up->kind != X_FRAG) return 0;
    for (k = up; k; k = k->up) if (k == n) return 0;
    if (up->kind == X_DOC) { if (n->kind == X_TEXT || n->kind == X_CDATA) return 0; if (n->kind == X_ELEM) for (k = up->first; k; k = k->next) if (k->kind == X_ELEM && k != n) return 0; }
    return 1;
}
static HRESULT insert(XN *up, XN *n, XN *before)
{
    XN *k; if (!n || (before && before->up != up)) return E_INVALIDARG;
    if (n->kind == X_FRAG) { for (k = n->first; k; k = k->next) if (!may_hold(up, k)) return E_INVALIDARG; } else if (!may_hold(up, n)) return E_INVALIDARG;
    if (n == before) return S_OK; join(up->t, n->t); if (n->doc != up->doc) redoc(n, up->doc);
    if (n->kind == X_FRAG) while ((k = n->first) != NULL) { cut(k); hang(up, k, before); } else { cut(n); hang(up, n, before); }
    return S_OK;
}
static HRESULT again(void *p, void **out) { if (!out) return S_OK; return QI(p, wrt_iid(XD "IXmlNode"), out); }
static HRESULT WINAPI no_ins(WF *t, void *a, void *b, void **out) { HRESULT hr; ME; *out = NULL; if (b && !xn_of(b)) return E_INVALIDARG; hr = insert(n, xn_of(a), xn_of(b)); return FAILED(hr) ? hr : again(a, out); }
static HRESULT WINAPI no_app(WF *t, void *a, void **out) { HRESULT hr; ME; *out = NULL; hr = insert(n, xn_of(a), NULL); return FAILED(hr) ? hr : again(a, out); }
static HRESULT WINAPI no_rem(WF *t, void *a, void **out) { XN *k = xn_of(a); ME; *out = NULL; if (!k || k->up != n || k->kind == X_ATTR) return E_INVALIDARG; cut(k); return again(a, out); }
static HRESULT WINAPI no_repl(WF *t, void *a, void *old, void **out) { XN *k = xn_of(old), *b; HRESULT hr; ME; *out = NULL; if (!k || k->up != n) return E_INVALIDARG; if (xn_of(a) == k) return again(old, out); b = k->next; if (b && b == xn_of(a)) b = b->next; cut(k); hr = insert(n, xn_of(a), b); if (FAILED(hr)) { hang(n, k, b); return hr; } return again(old, out); }
static XN *copy(XN *n, XN *doc, int deep)
{
    XN *c = xn_new(doc->t, doc, n->kind == X_DOC ? X_FRAG : n->kind, n->name ? wdup(n->name, -1) : NULL, n->val ? wdup(n->val, -1) : NULL), *k, *m; if (!c) return NULL; if (n->uri) c->uri = wdup(n->uri, -1); c->full = (BYTE)(deep && n->full);
    for (k = n->attr; k; k = k->next) if ((m = copy(k, doc, 1)) != NULL) hang(c, m, NULL); if (deep) for (k = n->first; k; k = k->next) if ((m = copy(k, doc, 1)) != NULL) hang(c, m, NULL);
    return c;
}
static HRESULT WINAPI no_clone(WF *t, BYTE deep, void **out)
{
    ME; *out = NULL;
    if (n->kind == X_DOC) { WO *o = wo_new(XD "XmlDocument"); XN *d, *k, *m; HRESULT hr; if (!o) return E_OUTOFMEMORY; d = (XN *)o->d; if (deep) for (k = n->first; k; k = k->next) if ((m = copy(k, d, 1)) != NULL) hang(d, m, NULL); hr = wo_qi(o, wrt_iid(XD "IXmlNode"), out); wo_rel(o); return hr; }
    { XN *c = copy(n, n->doc, deep); return c ? give(c, out, 1) : E_OUTOFMEMORY; }
}
static HRESULT WINAPI no_uri(WF *t, void **out) { ME; return osout(n->uri, out, 1); }
static HRESULT WINAPI no_local(WF *t, void **out) { ME; return osout(n->kind == X_ELEM || n->kind == X_ATTR ? local(n->name) : NULL, out, 1); }
static HRESULT WINAPI no_pre(WF *t, void **out) { HS h; HRESULT hr; const WCHAR *l; ME; *out = NULL; if (n->kind != X_ELEM && n->kind != X_ATTR) return S_OK; l = local(n->name); if (l == n->name) return S_OK; h = hs_new(n->name, (int)(l - n->name - 1)); hr = wrt_box_s(h, out); hs_del(h); return hr; }
static HRESULT WINAPI no_setpre(WF *t, void *u) { HS h; XB o; ME0; if (n->kind != X_ELEM && n->kind != X_ATTR) return E_INVALIDARG; h = insp_s(u); memset(&o, 0, sizeof o); if (h) { xb(&o, hs_raw(h, NULL), -1); xba(&o, ":"); } xb(&o, local(n->name), -1); hs_del(h); if (o.bad) return E_OUTOFMEMORY; wrt_free(n->name); n->name = o.b; touch(n); return S_OK; }
static HRESULT WINAPI no_norm(WF *t)
{
    XN *k, *x; ME0;
    for (k = next_in(n, n); k; k = x) { x = next_in(k, n); if (k->kind != X_TEXT) continue; if (!k->val || !*k->val) { cut(k); continue; } while (k->next && k->next->kind == X_TEXT) { XB o; XN *d = k->next; memset(&o, 0, sizeof o); xb(&o, k->val, -1); xb(&o, d->val, -1); if (o.bad) return E_OUTOFMEMORY; wrt_free(k->val); k->val = o.b; cut(d); } x = next_in(k, n); }
    return S_OK;
}
static HRESULT WINAPI se_xml(WF *t, HS *out) { XB o; ME; memset(&o, 0, sizeof o); wr(&o, n, 0); *out = xb_hs(&o); return S_OK; }
static HRESULT WINAPI se_text(WF *t, HS *out) { XB o; ME; memset(&o, 0, sizeof o); text_of(&o, n); *out = o.n ? xb_hs(&o) : NULL; wrt_free(o.b); return S_OK; }
static HRESULT WINAPI se_settext(WF *t, HS s) { UINT l; XN *k; ME0; if (n->kind == X_DOC) return E_INVALIDARG; if (n->kind != X_ELEM && n->kind != X_FRAG) return setval(n, s); while (n->first) cut(n->first); hs_raw(s, &l); n->full = 1; if (!l) { touch(n); return S_OK; } if ((k = mk(n->doc, X_TEXT, NULL, s)) == NULL) return E_OUTOFMEMORY; hang(n, k, NULL); return S_OK; }
static HRESULT WINAPI sl_one(WF *t, HS p, void **out) { ME; return xselect(n, p, NULL, 1, out); }
static HRESULT WINAPI sl_all(WF *t, HS p, void **out) { ME; return xselect(n, p, NULL, 0, out); }
static HRESULT WINAPI sl_onens(WF *t, HS p, void *ns, void **out) { ME; return xselect(n, p, ns, 1, out); }
static HRESULT WINAPI sl_allns(WF *t, HS p, void *ns, void **out) { ME; return xselect(n, p, ns, 0, out); }
/* the document */
static XN *kid(XN *n, int kind) { XN *k; for (k = n->first; k && k->kind != kind; k = k->next) ; return k; }
static HRESULT made(XN *n, void **out) { return n ? give(n, out, 0) : E_OUTOFMEMORY; }
static HRESULT WINAPI do_type(WF *t, void **out) { ME; return give(kid(n, X_DTYPE), out, 0); }
static HRESULT WINAPI do_root(WF *t, void **out) { ME; return give(kid(n, X_ELEM), out, 0); }
static HRESULT WINAPI do_elem(WF *t, HS s, void **out) { ME; *out = NULL; return good_name(s) ? made(mk(n, X_ELEM, s, NULL), out) : E_INVALIDARG; }
static HRESULT WINAPI do_frag(WF *t, void **out) { ME; return made(mk(n, X_FRAG, NULL, NULL), out); }
static HRESULT WINAPI do_text(WF *t, HS s, void **out) { ME; return made(mk(n, X_TEXT, NULL, s), out); }
static HRESULT WINAPI do_comm(WF *t, HS s, void **out) { ME; return made(mk(n, X_COMM, NULL, s), out); }
static HRESULT WINAPI do_pi(WF *t, HS a, HS b, void **out) { ME; *out = NULL; return good_name(a) ? made(mk(n, X_PI, a, b), out) : E_INVALIDARG; }
static HRESULT WINAPI do_attr(WF *t, HS s, void **out) { ME; *out = NULL; return good_name(s) ? made(mk(n, X_ATTR, s, NULL), out) : E_INVALIDARG; }
static HRESULT WINAPI do_eref(WF *t, HS s, void **out) { ME; *out = NULL; return good_name(s) ? made(mk(n, X_EREF, s, NULL), out) : E_INVALIDARG; }
static HRESULT WINAPI do_tags(WF *t, HS s, void **out) { ME; return list_out(n, L_TAG, s, out); }
static HRESULT WINAPI do_cdata(WF *t, HS s, void **out) { ME; return made(mk(n, X_CDATA, NULL, s), out); }
static HRESULT WINAPI do_uri(WF *t, HS *out) { ME; *out = hs_dup(wrt_get_s(t->o, "*uri")); return S_OK; }
static HRESULT mkns(XN *n, int kind, void *u, HS s, void **out) { XN *k; HS h; *out = NULL; if (!good_name(s)) return E_INVALIDARG; if ((k = mk(n, kind, s, NULL)) == NULL) return E_OUTOFMEMORY; if ((h = insp_s(u)) != NULL) { k->uri = wdup(hs_raw(h, NULL), -1); hs_del(h); } return give(k, out, 0); }
static void declare(XN *e)                                   /* an element of a namespace nobody above it names: it says so itself */
{
    const WCHAR *l = local(e->name), *u; int k = (int)(l - e->name); XB o; XN *a; if (k) k--; u = ns_of(e, e->name, k); if (!e->uri || !*e->uri || (u && wsame(u, e->uri))) return;
    memset(&o, 0, sizeof o); xba(&o, "xmlns"); if (k) { xba(&o, ":"); xb(&o, e->name, k); } if (!o.bad && !attr_of(e, o.b) && (a = xn_new(e->t, e->doc, X_ATTR, o.b, wdup(e->uri, -1))) != NULL) hang(e, a, NULL); else wrt_free(o.b);
}
static HRESULT WINAPI do_attrns(WF *t, void *u, HS s, void **out) { ME; return mkns(n, X_ATTR, u, s, out); }
static HRESULT WINAPI do_elemns(WF *t, void *u, HS s, void **out) { HRESULT hr; ME; hr = mkns(n, X_ELEM, u, s, out); if (SUCCEEDED(hr)) declare(xn_of(*out)); return hr; }
static HRESULT WINAPI do_byid(WF *t, HS s, void **out) { ME; *out = NULL; (void)s; return S_OK; }              /* (needs a DTD that says which attributes are ids; without one Windows finds none either) */
static HRESULT WINAPI do_import(WF *t, void *u, BYTE deep, void **out) { XN *s = xn_of(u), *c; ME; *out = NULL; if (!s || s->kind == X_DOC) return E_INVALIDARG; c = copy(s, n, deep); return c ? give(c, out, 1) : E_OUTOFMEMORY; }
static HRESULT WINAPI io_load2(WF *t, HS s, void *set) { UINT l; const WCHAR *w = hs_raw(s, &l); ME0; return xload(n, w, (int)l, set ? wo_of(set) : NULL); }
static HRESULT WINAPI io_load(WF *t, HS s) { return io_load2(t, s, NULL); }
static HRESULT xbytes(XN *n, const BYTE *b, DWORD c, WO *set)          /* bytes: the mark at their begin or the declaration says what they are */
{
    WCHAR *w = (WCHAR *)wrt_alloc(c * 2 + 4); int k = 0; DWORD i; UINT cp = 0; char h[200], *p; HRESULT hr; if (!w) return E_OUTOFMEMORY;
    if (c >= 2 && ((b[0] == 0xFF && b[1] == 0xFE) || (b[0] == '<' && !b[1]))) { i = b[0] == 0xFF ? 2 : 0; k = (int)((c - i) / 2); memcpy(w, b + i, k * 2); }
    else if (c >= 2 && b[0] == 0xFE && b[1] == 0xFF) for (i = 2; i + 1 < c; i += 2) w[k++] = (WCHAR)(b[i] << 8 | b[i + 1]);
    else {
        i = c >= 3 && b[0] == 0xEF && b[1] == 0xBB && b[2] == 0xBF ? 3 : 0; wrt_ncpy(h, (const char *)b + i, c - i < sizeof h ? (int)(c - i) + 1 : (int)sizeof h);
        if (!i && !strncmp(h, "<?xml", 5) && (p = strstr(h, "?>")) != NULL) { *p = 0; if ((p = strstr(h, "encoding")) != NULL && (p = strpbrk(p, "\"'")) != NULL) { p++; CharLowerA(p); if (!strncmp(p, "windows-", 8)) p += 8; else if (!strncmp(p, "iso-8859-", 9)) { p += 9; cp = 28590; } else p = NULL; if (p) { UINT v = 0; while (*p >= '0' && *p <= '9') v = v * 10 + (*p++ - '0'); cp += v; } } }
        if (cp) { k = wrt_from_cp(cp, b, (int)c, w); if (!k) { wrt_free(w); return (HRESULT)0xC00CE56FL; } } else k = wrt_utf8(b + i, (int)(c - i), w);        /* "Switch from current encoding to specified encoding not supported" */
    }
    hr = xload(n, w, k, set); wrt_free(w);
    return hr;
}
BYTE *wrt_bufbytes(void *u, DWORD *n);
static HRESULT WINAPI io_lbuf2(WF *t, void *buf, void *set) { DWORD c = 0; BYTE *b; ME0; if (!buf) return E_POINTER; b = wrt_bufbytes(buf, &c); return b || !c ? xbytes(n, b, c, set ? wo_of(set) : NULL) : E_INVALIDARG; }
static HRESULT WINAPI io_lbuf(WF *t, void *buf) { return io_lbuf2(t, buf, NULL); }
static HRESULT WINAPI io_save(WF *t, void *file, void **out)
{
    WO *f = file ? wo_of(file) : NULL; HS p = f ? wrt_get_s(f, "Path") : NULL; XB o; BYTE *b; DWORD c; HRESULT hr; XN *d; int wide = 0; ME; *out = NULL; if (!p) return E_INVALIDARG;
    if ((d = kid(n, X_PI)) != NULL && wis(d->name, "xml") && d->val) { char h[120]; int i; for (i = 0; i < 119 && d->val[i]; i++) h[i] = (char)d->val[i]; h[i] = 0; CharLowerA(h); wide = strstr(h, "utf-16") != NULL; }
    memset(&o, 0, sizeof o); if (wide) { WCHAR m = 0xFEFF; xb(&o, &m, 1); } wr(&o, n, 1); if (o.bad) return E_OUTOFMEMORY;
    if (wide) hr = wrt_spill(p, o.b, o.n * 2); else if ((b = (BYTE *)wrt_alloc(o.n * 3 + 1)) == NULL) hr = E_OUTOFMEMORY; else { c = (DWORD)wrt_to8(o.b, (int)o.n, b); hr = wrt_spill(p, b, c); wrt_free(b); }
    wrt_free(o.b);
    return wa_ready(NULL, hr, NULL, out);
}
static HRESULT ds_load(void *file, void *set, void **out)
{
    WO *f = file ? wo_of(file) : NULL, *o; HS p = f ? wrt_get_s(f, "Path") : NULL; BYTE *b = NULL; DWORD c = 0; HRESULT hr; void *u; if (!out) return E_POINTER; *out = NULL; if (!p) return E_INVALIDARG;
    if ((o = wo_new(XD "XmlDocument")) == NULL) return E_OUTOFMEMORY; hr = wrt_slurp(p, &b, &c); if (SUCCEEDED(hr)) hr = xbytes((XN *)o->d, b, c, set ? wo_of(set) : NULL); wrt_free(b); u = wo_def(o);
    hr = wa_ready(XD "XmlDocument", hr, &u, out); wo_rel(o);
    return hr;
}
static HRESULT WINAPI ds_file(WF *t, void *f, void **out) { (void)t; return ds_load(f, NULL, out); }
static HRESULT WINAPI ds_file2(WF *t, void *f, void *set, void **out) { (void)t; return ds_load(f, set, out); }
/* elements, attributes, text */
static HRESULT WINAPI el_get(WF *t, HS s, HS *out) { XN *a; ME; a = attr_of(n, hs_raw(s, NULL)); return sout(a ? a->val : NULL, out); }
static HRESULT WINAPI el_set(WF *t, HS s, HS v) { XN *a; ME0; if ((a = attr_of(n, hs_raw(s, NULL))) != NULL) return setval(a, v); if (!good_name(s)) return E_INVALIDARG; if ((a = mk(n->doc, X_ATTR, s, v)) == NULL) return E_OUTOFMEMORY; hang(n, a, NULL); return S_OK; }
static HRESULT WINAPI el_del(WF *t, HS s) { XN *a; ME0; a = attr_of(n, hs_raw(s, NULL)); if (a) cut(a); return S_OK; }
static HRESULT WINAPI el_node(WF *t, HS s, void **out) { ME; return give(attr_of(n, hs_raw(s, NULL)), out, 0); }
static HRESULT put_attr(XN *n, XN *a, void **out, int node) { XN *o; HRESULT hr; if (out) *out = NULL; if (!a || a->kind != X_ATTR || (a->up && a->up != n)) return E_INVALIDARG; if (a->up == n) return S_OK; join(n->t, a->t); redoc(a, n->doc); o = attr_of(n, a->name); hr = o && out ? give(o, out, node) : S_OK; if (o) cut(o); hang(n, a, NULL); return hr; }
static HRESULT WINAPI el_setnode(WF *t, void *u, void **out) { ME; return put_attr(n, xn_of(u), out, 0); }
static HRESULT WINAPI el_delnode(WF *t, void *u, void **out) { XN *a = xn_of(u); ME; *out = NULL; if (!a || a->up != n || a->kind != X_ATTR) return E_INVALIDARG; cut(a); return give(a, out, 0); }
static HRESULT WINAPI el_setns(WF *t, void *u, HS s, HS v) { XN *a; HS h = insp_s(u); HRESULT hr = S_OK; ME0; a = attr_ns(n, h ? hs_raw(h, NULL) : NULL, local(hs_raw(s, NULL))); if (a) hr = setval(a, v); else if (!good_name(s)) hr = E_INVALIDARG; else if ((a = mk(n->doc, X_ATTR, s, v)) == NULL) hr = E_OUTOFMEMORY; else { if (h) a->uri = wdup(hs_raw(h, NULL), -1); hang(n, a, NULL); } hs_del(h); return hr; }
static HRESULT WINAPI el_getns(WF *t, void *u, HS s, HS *out) { XN *a; HS h = insp_s(u); ME; a = attr_ns(n, h ? hs_raw(h, NULL) : NULL, hs_raw(s, NULL)); hs_del(h); return sout(a ? a->val : NULL, out); }
static HRESULT WINAPI el_delns(WF *t, void *u, HS s) { XN *a; HS h = insp_s(u); ME0; a = attr_ns(n, h ? hs_raw(h, NULL) : NULL, hs_raw(s, NULL)); hs_del(h); if (a) cut(a); return S_OK; }
static HRESULT WINAPI el_nodens(WF *t, void *u, HS s, void **out) { XN *a; HS h = insp_s(u); ME; a = attr_ns(n, h ? hs_raw(h, NULL) : NULL, hs_raw(s, NULL)); hs_del(h); return give(a, out, 0); }
static HRESULT WINAPI at_name(WF *t, HS *out) { ME; return sout(n->name, out); }
static HRESULT WINAPI at_spec(WF *t, BYTE *out) { ME; *out = 1; return S_OK; }
static HRESULT WINAPI at_val(WF *t, HS *out) { ME; return sout(n->val, out); }
static HRESULT WINAPI at_set(WF *t, HS s) { ME0; return setval(n, s); }
static HRESULT WINAPI ch_len(WF *t, UINT *out) { ME; *out = n->val ? lstrlenW(n->val) : 0; return S_OK; }
static HRESULT WINAPI ch_sub(WF *t, UINT at, UINT c, HS *out) { UINT l; ME; *out = NULL; l = lstrlenW(n->val); if (at > l) return E_INVALIDARG; if (c > l - at) c = l - at; if (c) *out = hs_new(n->val + at, (int)c); return S_OK; }
static HRESULT splice(XN *n, UINT at, UINT c, HS s) { XB o; UINT l = lstrlenW(n->val); if (at > l) return E_INVALIDARG; if (c > l - at) c = l - at; memset(&o, 0, sizeof o); xb(&o, n->val, (int)at); if (s) xb(&o, hs_raw(s, NULL), -1); xb(&o, n->val + at + c, -1); if (o.bad) return E_OUTOFMEMORY; wrt_free(n->val); n->val = o.b; touch(n); return S_OK; }
static HRESULT WINAPI ch_app(WF *t, HS s) { ME0; return splice(n, lstrlenW(n->val), 0, s); }
static HRESULT WINAPI ch_ins(WF *t, UINT at, HS s) { ME0; return splice(n, at, 0, s); }
static HRESULT WINAPI ch_del(WF *t, UINT at, UINT c) { ME0; return splice(n, at, c, NULL); }
static HRESULT WINAPI ch_rep(WF *t, UINT at, UINT c, HS s) { ME0; return splice(n, at, c, s); }
static HRESULT WINAPI tx_split(WF *t, UINT at, void **out) { XN *k; void *u; HRESULT hr; ME; *out = NULL; if (at > (UINT)lstrlenW(n->val)) return E_INVALIDARG; k = xn_new(n->t, n->doc, n->kind, NULL, wdup(n->val + at, -1)); if (!k) return E_OUTOFMEMORY; n->val[at] = 0; if (n->up) hang(n->up, k, n->next); hr = give(k, &u, 1); if (FAILED(hr)) return hr; hr = QI(u, wrt_iid(XD "IXmlText"), out); RELEASE(u); return hr; }
/* the attributes as a map */
#define MAP XN *n = xn_of(wrt_get_o(t->o, "*base")); if (!n) return E_FAIL; if (!out) return E_POINTER; *out = NULL
static HRESULT WINAPI ma_get(WF *t, HS s, void **out) { MAP; return give(attr_of(n, hs_raw(s, NULL)), out, 1); }
static HRESULT WINAPI ma_set(WF *t, void *u, void **out) { MAP; return put_attr(n, xn_of(u), out, 1); }
static HRESULT WINAPI ma_del(WF *t, HS s, void **out) { XN *a; MAP; a = attr_of(n, hs_raw(s, NULL)); if (!a) return S_OK; cut(a); return give(a, out, 1); }
static HRESULT WINAPI ma_getns(WF *t, void *u, HS s, void **out) { HS h = insp_s(u); XN *a; MAP; a = attr_ns(n, h ? hs_raw(h, NULL) : NULL, hs_raw(s, NULL)); hs_del(h); return give(a, out, 1); }
static HRESULT WINAPI ma_delns(WF *t, void *u, HS s, void **out) { HS h = insp_s(u); XN *a; MAP; a = attr_ns(n, h ? hs_raw(h, NULL) : NULL, hs_raw(s, NULL)); hs_del(h); if (!a) return S_OK; cut(a); return give(a, out, 1); }
static HRESULT set_init(WO *o) { BYTE y = 1; wrt_put_i(o, "MaxElementDepth", 256); wrt_put(o, "ProhibitDtd", 'b', &y, 1); return S_OK; }

/* ---- the templates of tiles, toasts and badges (Windows' own texts, by their numbers) --------------------------------------------------- */
/* name (behind TileSquare150x150, TileWide310x150 ...), pictures, texts; "The tile template catalog", "The toast template catalog" */
static const struct { char f; const char *n; BYTE i, t; } g_tile[] = {
    { 's', "Image", 1, 0 }, { 's', "Block", 0, 2 }, { 's', "Text01", 0, 4 }, { 's', "Text02", 0, 2 }, { 's', "Text03", 0, 4 }, { 's', "Text04", 0, 1 }, { 's', "PeekImageAndText01", 1, 4 }, { 's', "PeekImageAndText02", 1, 2 }, { 's', "PeekImageAndText03", 1, 4 }, { 's', "PeekImageAndText04", 1, 1 },
    { 'w', "Image", 1, 0 }, { 'w', "ImageCollection", 5, 0 }, { 'w', "ImageAndText01", 1, 1 }, { 'w', "ImageAndText02", 1, 2 }, { 'w', "BlockAndText01", 0, 6 }, { 'w', "BlockAndText02", 0, 3 },
    { 'w', "PeekImageCollection01", 5, 2 }, { 'w', "PeekImageCollection02", 5, 5 }, { 'w', "PeekImageCollection03", 5, 1 }, { 'w', "PeekImageCollection04", 5, 1 }, { 'w', "PeekImageCollection05", 6, 2 }, { 'w', "PeekImageCollection06", 6, 1 }, { 'w', "PeekImageAndText01", 1, 1 }, { 'w', "PeekImageAndText02", 1, 5 },
    { 'w', "PeekImage01", 1, 2 }, { 'w', "PeekImage02", 1, 5 }, { 'w', "PeekImage03", 1, 1 }, { 'w', "PeekImage04", 1, 1 }, { 'w', "PeekImage05", 2, 2 }, { 'w', "PeekImage06", 2, 1 }, { 'w', "SmallImageAndText01", 1, 1 }, { 'w', "SmallImageAndText02", 1, 5 }, { 'w', "SmallImageAndText03", 1, 1 }, { 'w', "SmallImageAndText04", 1, 2 }, { 'w', "SmallImageAndText05", 1, 2 },
    { 'w', "Text01", 0, 5 }, { 'w', "Text02", 0, 9 }, { 'w', "Text03", 0, 1 }, { 'w', "Text04", 0, 1 }, { 'w', "Text05", 0, 5 }, { 'w', "Text06", 0, 10 }, { 'w', "Text07", 0, 9 }, { 'w', "Text08", 0, 10 }, { 'w', "Text09", 0, 2 }, { 'w', "Text10", 0, 9 }, { 'w', "Text11", 0, 10 },
    { 'l', "BlockAndText01", 0, 9 }, { 'l', "BlockAndText02", 1, 7 }, { 'l', "Image", 1, 0 }, { 'l', "ImageAndText01", 1, 1 }, { 'l', "ImageAndText02", 1, 2 }, { 'l', "ImageAndTextOverlay01", 1, 1 }, { 'l', "ImageAndTextOverlay02", 1, 2 }, { 'l', "ImageAndTextOverlay03", 1, 4 }, { 'l', "ImageCollectionAndText01", 5, 1 }, { 'l', "ImageCollectionAndText02", 5, 2 }, { 'l', "ImageCollection", 5, 0 },
    { 'l', "SmallImagesAndTextList01", 3, 9 }, { 'l', "SmallImagesAndTextList02", 3, 3 }, { 'l', "SmallImagesAndTextList03", 3, 6 }, { 'l', "SmallImagesAndTextList04", 3, 6 }, { 'l', "Text01", 0, 10 }, { 'l', "Text02", 0, 19 }, { 'l', "Text03", 0, 11 }, { 'l', "Text04", 0, 22 }, { 'l', "Text05", 0, 19 }, { 'l', "Text06", 0, 22 }, { 'l', "Text07", 0, 19 }, { 'l', "Text08", 0, 22 },
    { 'l', "TextList01", 0, 9 }, { 'l', "TextList02", 0, 3 }, { 'l', "TextList03", 0, 6 }, { 'l', "SmallImageAndText01", 1, 3 }, { 'l', "SmallImagesAndTextList05", 3, 7 }, { 'l', "Text09", 0, 5 }, { 'm', "IconWithBadge", 1, 0 }, { 's', "IconWithBadge", 1, 0 }, { 'w', "IconWithBadgeAndText", 1, 3 }, { 'm', "Image", 1, 0 } };
static const struct { const char *n; BYTE i, t; } g_toast[] = { { "ToastImageAndText01", 1, 1 }, { "ToastImageAndText02", 1, 2 }, { "ToastImageAndText03", 1, 2 }, { "ToastImageAndText04", 1, 3 }, { "ToastText01", 0, 1 }, { "ToastText02", 0, 2 }, { "ToastText03", 0, 2 }, { "ToastText04", 0, 3 } };
static HRESULT WINAPI te_get(WF *t, int k, void **out)
{
    const char *c = t->o->c ? NM(t->o->c->name) : ""; char b[1600]; int i, pics = 0, texts = 0, n; WO *o; HS s; HRESULT hr; if (!out) return E_POINTER; *out = NULL;
    if (strstr(c, "BadgeUpdateManager")) { if (k < 0 || k > 1) return E_INVALIDARG; lstrcpyA(b, "<badge value=\"\"/>"); }
    else if (strstr(c, "TileUpdateManager")) {
        const char *f; if (k < 0 || k >= (int)(sizeof g_tile / sizeof *g_tile)) return E_INVALIDARG; pics = g_tile[k].i; texts = g_tile[k].t; f = g_tile[k].f == 's' ? "Square150x150" : g_tile[k].f == 'w' ? "Wide310x150" : g_tile[k].f == 'm' ? "Square71x71" : "Square310x310";
        wsprintfA(b, "<tile><visual version=\"%d\"><binding template=\"Tile%s%s\"", k >= 75 ? 3 : 2, f, g_tile[k].n); if (k < 46) wsprintfA(b + lstrlenA(b), " fallback=\"Tile%s%s\"", g_tile[k].f == 's' ? "Square" : "Wide", g_tile[k].n); lstrcatA(b, ">");
    } else { if (k < 0 || k > 7) return E_INVALIDARG; pics = g_toast[k].i; texts = g_toast[k].t; wsprintfA(b, "<toast><visual><binding template=\"%s\">", g_toast[k].n); }
    if (b[1] != 'b') { n = lstrlenA(b); for (i = 1; i <= pics; i++) n += wsprintfA(b + n, "<image id=\"%d\" src=\"\"/>", i); for (i = 1; i <= texts; i++) n += wsprintfA(b + n, "<text id=\"%d\"></text>", i); lstrcpyA(b + n, b[2] == 'i' ? "</binding></visual></tile>" : "</binding></visual></toast>"); }
    if ((o = wo_new(XD "XmlDocument")) == NULL) return E_OUTOFMEMORY; s = hs_a(b); { UINT l; const WCHAR *w = hs_raw(s, &l); hr = xload((XN *)o->d, w, (int)l, NULL); } hs_del(s);
    if (FAILED(hr)) { wo_rel(o); return hr; }
    return wo_out(o, out);
}

static const WM M_NO[] = { { "get_NodeValue", (void *)no_val }, { "put_NodeValue", (void *)no_setval }, { "get_NodeType", (void *)no_type }, { "get_NodeName", (void *)no_name }, { "get_ParentNode", (void *)no_up }, { "get_ChildNodes", (void *)no_kids }, { "get_FirstChild", (void *)no_first }, { "get_LastChild", (void *)no_last },
    { "get_PreviousSibling", (void *)no_prev }, { "get_NextSibling", (void *)no_next }, { "get_Attributes", (void *)no_attrs }, { "HasChildNodes", (void *)no_has }, { "get_OwnerDocument", (void *)no_doc }, { "InsertBefore", (void *)no_ins }, { "ReplaceChild", (void *)no_repl }, { "RemoveChild", (void *)no_rem }, { "AppendChild", (void *)no_app },
    { "CloneNode", (void *)no_clone }, { "get_NamespaceUri", (void *)no_uri }, { "get_LocalName", (void *)no_local }, { "get_Prefix", (void *)no_pre }, { "Normalize", (void *)no_norm }, { "put_Prefix", (void *)no_setpre }, { NULL, NULL } };
static const WM M_SE[] = { { "GetXml", (void *)se_xml }, { "get_InnerText", (void *)se_text }, { "put_InnerText", (void *)se_settext }, { NULL, NULL } };
static const WM M_SL[] = { { "SelectSingleNode", (void *)sl_one }, { "SelectNodes", (void *)sl_all }, { "SelectSingleNodeNS", (void *)sl_onens }, { "SelectNodesNS", (void *)sl_allns }, { NULL, NULL } };
static const WM M_DO[] = { { "get_Doctype", (void *)do_type }, { "get_DocumentElement", (void *)do_root }, { "CreateElement", (void *)do_elem }, { "CreateDocumentFragment", (void *)do_frag }, { "CreateTextNode", (void *)do_text }, { "CreateComment", (void *)do_comm }, { "CreateProcessingInstruction", (void *)do_pi }, { "CreateAttribute", (void *)do_attr },
    { "CreateEntityReference", (void *)do_eref }, { "GetElementsByTagName", (void *)do_tags }, { "CreateCDataSection", (void *)do_cdata }, { "get_DocumentUri", (void *)do_uri }, { "CreateAttributeNS", (void *)do_attrns }, { "CreateElementNS", (void *)do_elemns }, { "GetElementById", (void *)do_byid }, { "ImportNode", (void *)do_import }, { NULL, NULL } };
static const WM M_DIO[] = { { "LoadXml#6", (void *)io_load }, { "LoadXml#7", (void *)io_load2 }, { "SaveToFileAsync", (void *)io_save }, { NULL, NULL } };
static const WM M_DIO2[] = { { "LoadXmlFromBuffer#6", (void *)io_lbuf }, { "LoadXmlFromBuffer#7", (void *)io_lbuf2 }, { NULL, NULL } };
static const WM M_DST[] = { { "LoadFromFileAsync#8", (void *)ds_file }, { "LoadFromFileAsync#9", (void *)ds_file2 }, { NULL, NULL } };
static const WM M_EL[] = { { "get_TagName", (void *)at_name }, { "GetAttribute", (void *)el_get }, { "SetAttribute", (void *)el_set }, { "RemoveAttribute", (void *)el_del }, { "GetAttributeNode", (void *)el_node }, { "SetAttributeNode", (void *)el_setnode }, { "RemoveAttributeNode", (void *)el_delnode }, { "GetElementsByTagName", (void *)do_tags },
    { "SetAttributeNS", (void *)el_setns }, { "GetAttributeNS", (void *)el_getns }, { "RemoveAttributeNS", (void *)el_delns }, { "SetAttributeNodeNS", (void *)el_setnode }, { "GetAttributeNodeNS", (void *)el_nodens }, { NULL, NULL } };
static const WM M_AT[] = { { "get_Name", (void *)at_name }, { "get_Specified", (void *)at_spec }, { "get_Value", (void *)at_val }, { "put_Value", (void *)at_set }, { NULL, NULL } };
static const WM M_CH[] = { { "get_Data", (void *)at_val }, { "put_Data", (void *)at_set }, { "get_Length", (void *)ch_len }, { "SubstringData", (void *)ch_sub }, { "AppendData", (void *)ch_app }, { "InsertData", (void *)ch_ins }, { "DeleteData", (void *)ch_del }, { "ReplaceData", (void *)ch_rep }, { NULL, NULL } };
static const WM M_TX[] = { { "SplitText", (void *)tx_split }, { NULL, NULL } };
static const WM M_PI[] = { { "get_Target", (void *)at_name }, { "get_Data", (void *)at_val }, { "put_Data", (void *)at_set }, { NULL, NULL } };
static const WM M_DT[] = { { "get_Name", (void *)at_name }, { NULL, NULL } };
static const WM M_LI[] = { { "get_Length", (void *)li_len }, { "Item", (void *)li_item }, { NULL, NULL } };
static const WM M_MA[] = { { "get_Length", (void *)li_len }, { "Item", (void *)li_item }, { "GetNamedItem", (void *)ma_get }, { "SetNamedItem", (void *)ma_set }, { "RemoveNamedItem", (void *)ma_del }, { "GetNamedItemNS", (void *)ma_getns }, { "RemoveNamedItemNS", (void *)ma_delns }, { "SetNamedItemNS", (void *)ma_set }, { NULL, NULL } };
static const WM M_TE[] = { { "GetTemplateContent", (void *)te_get }, { NULL, NULL } };

const WI wrt_i_xml[] = {
    { XD "IXmlNode", M_NO, 0 }, { XD "IXmlNodeSerializer", M_SE, 0 }, { XD "IXmlNodeSelector", M_SL, 0 }, { XD "IXmlDocument", M_DO, 0 }, { XD "IXmlDocumentIO", M_DIO, 0 }, { XD "IXmlDocumentIO2", M_DIO2, 0 }, { XD "IXmlDocumentStatics", M_DST, 0 },
    { XD "IXmlElement", M_EL, 0 }, { XD "IXmlAttribute", M_AT, 0 }, { XD "IXmlCharacterData", M_CH, 0 }, { XD "IXmlText", M_TX, 0 }, { XD "IXmlProcessingInstruction", M_PI, 0 }, { XD "IXmlDocumentType", M_DT, 0 }, { XD "IXmlNodeList", M_LI, 0 }, { XD "IXmlNamedNodeMap", M_MA, 0 },
    { "Windows.UI.Notifications.ITileUpdateManagerStatics", M_TE, 0 }, { "Windows.UI.Notifications.IToastNotificationManagerStatics", M_TE, 0 }, { "Windows.UI.Notifications.IBadgeUpdateManagerStatics", M_TE, 0 }, { NULL, NULL, 0 } };
const WC wrt_c_xml[] = { { XD "XmlDocument", doc_init, 0 }, { XD "XmlNodeList", wv_init, 0 }, { XD "XmlNamedNodeMap", wv_init, 0 }, { XD "XmlLoadSettings", set_init, 1 }, { NULL, NULL, 0 } };
